#include "flash.h"
#include "stm32f407.h"

/* Writing these two values in this order opens FLASH_CR (RM0090 3.6.1). */
#define KEY1  0x45670123u
#define KEY2  0xCDEF89ABu

/*
 * 2 = program 32 bits at a time. This needs a supply of 2.7 V to 3.6 V
 * (RM0090 3.6.2). The Discovery board gives the chip 3 V.
 */
#define PSIZE_32_BITS  (2u << FLASH_CR_PSIZE_Pos)

#define ALL_ERRORS  (FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR)

static void wait_until_ready(void)
{
    /* DSB: let the last write leave the CPU before we look at the busy bit. */
    __asm volatile("dsb");
    while (FLASH_SR & FLASH_SR_BSY) {
    }
}

/* Wait for the hardware, open FLASH_CR and forget old errors. */
static void begin(void)
{
    wait_until_ready();
    /* Keys sent to an open FLASH_CR count as a wrong sequence, so check first. */
    if (FLASH_CR & FLASH_CR_LOCK) {
        FLASH_KEYR = KEY1;
        FLASH_KEYR = KEY2;
    }
    FLASH_SR = ALL_ERRORS;  /* writing a 1 clears the flag */
}

/* Wait for the result, then lock again so that a runaway pointer cannot write. */
static bool finish(void)
{
    wait_until_ready();
    bool ok = (FLASH_SR & ALL_ERRORS) == 0;
    FLASH_CR = FLASH_CR_LOCK;
    return ok;
}

/* The steps come from RM0090 3.6.3, "Sector Erase". */
bool flash_erase_sector(uint32_t sector)
{
    begin();
    FLASH_CR = PSIZE_32_BITS | FLASH_CR_SER | (sector << FLASH_CR_SNB_Pos);
    FLASH_CR |= FLASH_CR_STRT;
    return finish();
}

/* The steps come from RM0090 3.6.4, "Standard programming". */
bool flash_write_word(uint32_t address, uint32_t value)
{
    volatile uint32_t *word = (volatile uint32_t *)address;

    begin();
    FLASH_CR = PSIZE_32_BITS | FLASH_CR_PG;
    *word = value;
    /* The hardware can say "fine" for a worn out cell, so read the word back. */
    return finish() && *word == value;
}
