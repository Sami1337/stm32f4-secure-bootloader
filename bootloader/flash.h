/*
 * Erase and program the internal flash.
 *
 * Two rules of flash memory shape this whole project:
 *   1. Erasing sets every bit of a sector to 1. Programming can only turn a 1
 *      into a 0. So a word must be erased before it can get a new value.
 *   2. Both take time, so the power can fail in the middle of either one.
 */
#ifndef FLASH_H
#define FLASH_H

#include <stdbool.h>
#include <stdint.h>

#define FLASH_ERASED_WORD  0xFFFFFFFFu

/* Both return true only if the hardware reported no error. */
bool flash_erase_sector(uint32_t sector);
bool flash_write_word(uint32_t address, uint32_t value);

#endif
