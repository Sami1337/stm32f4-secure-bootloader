/*
 * The version counter. It remembers the highest version that ever ran, so that
 * an old version, even with a perfect signature, cannot come back.
 */
#ifndef VERSION_COUNTER_H
#define VERSION_COUNTER_H

#include <stdbool.h>
#include <stdint.h>

/* The oldest version that may still run. A new chip gives 0. */
uint32_t version_counter_read(void);

/* Returns false if the flash failed or if the counter is full. */
bool version_counter_raise(uint32_t version);

#endif
