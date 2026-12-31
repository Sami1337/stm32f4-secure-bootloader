/*
 * A small app, so that the bootloader has something to start. It prints its
 * version, blinks the green LED and counts the blinks.
 *
 * It looks simple, but it works only if the start was done right:
 *   The LED blinks from an interrupt. That needs SCB_VTOR to point to the vector
 *   table of the app. Forgetting this is a classic bootloader bug.
 *   The count needs startup.c to fill the global variables in RAM.
 */
#include "board.h"
#include "stm32f407.h"

/* The Makefile sets APP_VERSION, so one file gives version 1, 2, 3 and so on. */
#ifndef APP_VERSION
#error "Build with make, it sets APP_VERSION"
#endif

/* The CPU runs at 16 MHz, so 8000000 ticks take half a second. */
#define HALF_A_SECOND  8000000u

/*
 * The interrupt changes this variable while main() reads it. Without volatile
 * the compiler could keep an old copy in a CPU register and never look again.
 */
static volatile uint32_t blinks;

static uint32_t next_report = 4;

void SysTick_Handler(void)
{
    green_led_toggle();
    blinks++;
}

int main(void)
{
    board_init();

    print("APP: version ");
    print_number(APP_VERSION);
    print(" is running\r\n");

    STK_LOAD = HALF_A_SECOND - 1;  /* it counts down to 0, so 0 is a tick too */
    STK_VAL = 0;
    STK_CTRL = STK_CTRL_CLKSOURCE | STK_CTRL_TICKINT | STK_CTRL_ENABLE;

    for (;;) {
        __asm volatile("wfi");  /* sleep until the next interrupt */
        if (blinks == next_report) {
            print("APP: ");
            print_number(blinks);
            print(" blinks\r\n");
            next_report += 4;
        }
    }
}
