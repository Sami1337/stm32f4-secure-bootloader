/*
 * The first code after reset. The bootloader and the app both use this file.
 *
 * How a Cortex-M4 starts (PM0214, section 2.3.4):
 *   1. It loads word 0 of the vector table into the stack pointer.
 *   2. It loads word 1 of the vector table and jumps there: Reset_Handler.
 * So the vector table must be the very first thing in the program. The linker
 * script puts the section ".vectors" there.
 */
#include <stdint.h>

/*
 * These names come from the linker script. They are only addresses, there is no
 * variable behind them. An array without a size tells the compiler just that:
 * something starts here, and nobody knows how long it is.
 */
extern uint32_t _stack_top[];
extern const uint32_t _data_load[];
extern uint32_t _data_start[], _data_end[];
extern uint32_t _bss_start[], _bss_end[];

int main(void);

void Reset_Handler(void)
{
    /* Globals with a start value: flash holds the values, copy them to RAM. */
    const uint32_t *from = _data_load;
    for (uint32_t *to = _data_start; to < _data_end; to++) {
        *to = *from++;
    }

    /* All other globals: C promises that they start at zero. */
    for (uint32_t *to = _bss_start; to < _bss_end; to++) {
        *to = 0;
    }

    main();
    for (;;) {
    }
}

/* A crash ends here. Standing still is safe: no unchecked code can run. */
void Fault_Handler(void)
{
    for (;;) {
    }
}

/*
 * "weak" means: use this only if nobody else writes a function with this name.
 * The app has its own SysTick_Handler. The bootloader has none.
 */
void SysTick_Handler(void) __attribute__((weak, alias("Fault_Handler")));

typedef void (*handler_t)(void);

/*
 * The 16 entries of the Cortex-M4 core. The chip has 82 more entries for its
 * peripherals, but we use no peripheral interrupt, so we leave them out.
 */
__attribute__((section(".vectors"), used))
static const handler_t vector_table[16] = {
    (handler_t)_stack_top,   /*  0: first value of the stack pointer */
    Reset_Handler,           /*  1: reset */
    Fault_Handler,           /*  2: NMI */
    Fault_Handler,           /*  3: hard fault */
    Fault_Handler,           /*  4: memory management fault */
    Fault_Handler,           /*  5: bus fault */
    Fault_Handler,           /*  6: usage fault */
    0, 0, 0, 0,              /*  7 to 10: reserved */
    Fault_Handler,           /* 11: SVCall */
    Fault_Handler,           /* 12: debug monitor */
    0,                       /* 13: reserved */
    Fault_Handler,           /* 14: PendSV */
    SysTick_Handler,         /* 15: SysTick */
};
