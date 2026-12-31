/*
 * The bootloader. It runs first after every reset and decides what may run.
 *
 * It keeps no notes about an unfinished update. After every reset it looks at
 * the two slots and at the version counter, and decides again from the start.
 * That makes a power cut harmless. Slot B, the source of the copy, is never
 * changed here. So if the copy in slot A is broken, the next start makes a new
 * one.
 */
#include <stdbool.h>
#include <stdint.h>

#include "board.h"
#include "flash.h"
#include "image.h"
#include "memory_map.h"
#include "stm32f407.h"
#include "version_counter.h"

/* The safe end: red LED on, and no firmware runs until the next reset. */
static void __attribute__((noreturn)) stop(const char *reason)
{
    print("BOOT: STOP, ");
    print(reason);
    print("\r\n");
    red_led_on();
    for (;;) {
        __asm volatile("wfi");  /* sleep, no interrupt will ever wake us */
    }
}

static bool check_slot(const char *name, uint32_t slot, uint32_t minimum_version)
{
    image_status_t status = image_check(slot, minimum_version);

    print("BOOT: slot ");
    print(name);
    if (status == IMAGE_GOOD) {
        print(" is good, version ");
        print_number(image_header(slot)->version);
    } else {
        print(" refused: ");
        print(image_status_text(status));
    }
    print("\r\n");
    return status == IMAGE_GOOD;
}

/* Copy the image from slot B to slot A. Slot B has passed its check already. */
static bool install_update(void)
{
    uint32_t size = HEADER_SIZE + image_header(SLOT_B_ADDRESS)->size;

    if (!flash_erase_sector(SLOT_A_SECTOR)) {
        return false;
    }
    for (uint32_t offset = 0; offset < size; offset += 4) {
        uint32_t word = *(const uint32_t *)(SLOT_B_ADDRESS + offset);
        if (!flash_write_word(SLOT_A_ADDRESS + offset, word)) {
            return false;
        }
    }
    return true;
}

/*
 * Do what the hardware does after a reset, but with the vector table of the app:
 * load its stack pointer, then jump to its Reset_Handler. The bootloader never
 * turned on an interrupt, so there is nothing to turn off first.
 */
static void __attribute__((noreturn)) start_app(void)
{
    const uint32_t *vector_table = (const uint32_t *)(SLOT_A_ADDRESS + HEADER_SIZE);

    print_wait_until_sent();
    SCB_VTOR = (uint32_t)vector_table;  /* from now on, interrupts go to the app */
    __asm volatile(
        "dsb          \n"  /* finish the write to SCB_VTOR */
        "isb          \n"
        "msr msp, %0  \n"  /* the stack of the app */
        "bx  %1       \n"  /* jump, and never come back */
        : : "r"(vector_table[0]), "r"(vector_table[1]));
    __builtin_unreachable();
}

int main(void)
{
    board_init();

    uint32_t oldest_allowed = version_counter_read();
    print("BOOT: start, oldest allowed version is ");
    print_number(oldest_allowed);
    print("\r\n");

    bool slot_a_good = check_slot("A", SLOT_A_ADDRESS, oldest_allowed);

    /*
     * If slot A is good, slot B is interesting only when it is newer. If slot A
     * is bad, any allowed version in slot B will do. The + 1 cannot wrap around
     * to 0, because sign.py never signs version 0xFFFFFFFF.
     */
    uint32_t minimum_for_b = oldest_allowed;
    if (slot_a_good) {
        minimum_for_b = image_header(SLOT_A_ADDRESS)->version + 1;
    }

    if (check_slot("B", SLOT_B_ADDRESS, minimum_for_b)) {
        print("BOOT: copying slot B to slot A\r\n");
        if (!install_update()) {
            print("BOOT: flash error while copying\r\n");
        }
        /* Do not trust the copy. Check it like any other image. */
        slot_a_good = check_slot("A", SLOT_A_ADDRESS, oldest_allowed);
    }

    if (!slot_a_good) {
        stop("no firmware can be trusted");
    }

    uint32_t version = image_header(SLOT_A_ADDRESS)->version;
    if (version > oldest_allowed && !version_counter_raise(version)) {
        stop("the version counter cannot be raised");
    }

    print("BOOT: starting the app\r\n");
    start_app();
}
