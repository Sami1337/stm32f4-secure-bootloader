#include "version_counter.h"

#include "flash.h"
#include "memory_map.h"

/*
 * The counter is a list in its own flash sector. Raising it adds one record at
 * the end. We never erase the sector: a power cut right after an erase would
 * leave an empty counter, and then every old version could run again.
 *
 * A record holds the version twice, the second time with all bits flipped. If
 * the power fails while a record is written, the two halves do not match, and
 * the record is ignored.
 *
 * The sector has room for 16384 / 8 = 2048 records. With one release per week
 * that is 39 years.
 */
typedef struct {
    uint32_t version;
    uint32_t flipped;
} record_t;

#define RECORDS       ((const record_t *)COUNTER_ADDRESS)
#define RECORD_COUNT  (COUNTER_SIZE / sizeof(record_t))

uint32_t version_counter_read(void)
{
    uint32_t highest = 0;

    for (uint32_t i = 0; i < RECORD_COUNT; i++) {
        bool complete = RECORDS[i].flipped == ~RECORDS[i].version;
        if (complete && RECORDS[i].version > highest) {
            highest = RECORDS[i].version;
        }
    }
    return highest;
}

bool version_counter_raise(uint32_t version)
{
    for (uint32_t i = 0; i < RECORD_COUNT; i++) {
        bool free = RECORDS[i].version == FLASH_ERASED_WORD
                 && RECORDS[i].flipped == FLASH_ERASED_WORD;
        if (free) {
            return flash_write_word((uint32_t)&RECORDS[i].version, version)
                && flash_write_word((uint32_t)&RECORDS[i].flipped, ~version);
        }
    }
    return false;  /* full */
}
