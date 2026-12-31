/*
 * Where everything lives in flash and in RAM.
 *
 * These numbers exist only here. The C code includes this file, and the linker
 * script includes it too, so the two can never disagree. That is why there are
 * only plain #define lines: a linker script cannot read C types.
 *
 * Flash of the STM32F407VG (RM0090, chapter 3, table 5). A sector is the
 * smallest piece of flash that can be erased.
 *
 *   sector 0     0x08000000    16 KB   bootloader
 *   sector 1     0x08004000    16 KB   bootloader
 *   sector 2     0x08008000    16 KB   version counter
 *   sector 3     0x0800C000    16 KB   free
 *   sector 4     0x08010000    64 KB   free, see the note
 *   sector 5     0x08020000   128 KB   free, see the note
 *   sector 6     0x08040000   128 KB   slot A: the firmware that runs
 *   sector 7     0x08060000   128 KB   slot B: the new firmware that waits
 *   sector 8 to 11            512 KB   free
 *
 * Note: sectors 4 and 5 stay free on purpose. Renode 1.17.1 erases only the
 * first 16 KB of sector 4 and the first 64 KB of sector 5. The real chip erases
 * all of them. Every sector we use behaves the same in both.
 */
#ifndef MEMORY_MAP_H
#define MEMORY_MAP_H

#define BOOTLOADER_ADDRESS  0x08000000
#define BOOTLOADER_SIZE     0x00008000  /* 32 KB */

#define COUNTER_ADDRESS     0x08008000
#define COUNTER_SIZE        0x00004000  /* 16 KB */

#define SLOT_A_ADDRESS      0x08040000
#define SLOT_A_SECTOR       6
#define SLOT_B_ADDRESS      0x08060000
#define SLOT_SIZE           0x00020000  /* 128 KB, exactly one sector */

/*
 * Every image starts with a 512 byte header. The firmware comes after it.
 * Why 512: the firmware starts with its vector table, and on this chip the
 * address of a vector table must be a multiple of 512 (PM0214, section 4.4.4).
 */
#define HEADER_SIZE         0x200

#define RAM_ADDRESS         0x20000000
#define RAM_SIZE            0x00020000  /* 128 KB: SRAM1 (112 KB) + SRAM2 (16 KB) */

#endif
