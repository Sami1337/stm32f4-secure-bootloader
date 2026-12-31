/*
 * Linker script: puts each part of the program at the right address.
 *
 * One script serves both programs. The Makefile sends it through the C
 * preprocessor first, so #include and #ifdef work here. For the bootloader the
 * Makefile defines BUILD_BOOTLOADER.
 */
#include "memory_map.h"

#ifdef BUILD_BOOTLOADER
#define CODE_ADDRESS  BOOTLOADER_ADDRESS
#define CODE_SIZE     BOOTLOADER_SIZE
#else
/* The app always runs from slot A, right after the image header. */
#define CODE_ADDRESS  (SLOT_A_ADDRESS + HEADER_SIZE)
#define CODE_SIZE     (SLOT_SIZE - HEADER_SIZE)
#endif

MEMORY
{
    FLASH (rx)  : ORIGIN = CODE_ADDRESS, LENGTH = CODE_SIZE
    RAM   (rw)  : ORIGIN = RAM_ADDRESS,  LENGTH = RAM_SIZE
}

ENTRY(Reset_Handler)

SECTIONS
{
    /* Code and constants. The vector table must come first. */
    .text :
    {
        KEEP(*(.vectors))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    /* Globals with a start value: they live in RAM, their values wait in flash. */
    .data :
    {
        _data_start = .;
        *(.data*)
        . = ALIGN(4);
        _data_end = .;
    } > RAM AT > FLASH
    _data_load = LOADADDR(.data);

    /* Globals that start at zero. They take no space in flash. */
    .bss (NOLOAD) :
    {
        _bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _bss_end = .;
    } > RAM

    /* The stack starts at the end of RAM and grows down. */
    _stack_top = ORIGIN(RAM) + LENGTH(RAM);

    /* Tables for C++ exceptions. C does not need them. */
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }
}
