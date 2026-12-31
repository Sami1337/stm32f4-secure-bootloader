/*
 * The format of a signed firmware image, and the check that decides about it.
 *
 *   offset   bytes   content
 *   0        64      Ed25519 signature of every byte that follows
 *   64       4       magic number: "this is one of our images"
 *   68       4       version: goes up with every release
 *   72       4       size of the firmware in bytes
 *   76       436     filler, always 0xFF
 *   512      size    the firmware
 *
 * tools/sign.py writes this format. If you change it here, change it there.
 */
#ifndef IMAGE_H
#define IMAGE_H

#include <stdint.h>

#define SIGNATURE_SIZE  64
#define IMAGE_MAGIC     0x31574653u  /* the letters "SFW1", signed firmware format 1 */

typedef struct {
    uint8_t  signature[SIGNATURE_SIZE];
    uint32_t magic;
    uint32_t version;
    uint32_t size;
} image_header_t;

/* The build fails if the compiler ever puts gaps between these fields. */
_Static_assert(sizeof(image_header_t) == 76, "the header must match tools/sign.py");

typedef enum {
    IMAGE_GOOD,
    IMAGE_NOT_FOUND,
    IMAGE_IMPOSSIBLE_SIZE,
    IMAGE_TOO_OLD,
    IMAGE_WRONG_SIGNATURE,
} image_status_t;

/* The header at the start of a slot. Do not trust it before image_check(). */
static inline const image_header_t *image_header(uint32_t slot)
{
    return (const image_header_t *)slot;
}

/* Check the image in a slot. Versions below minimum_version are refused. */
image_status_t image_check(uint32_t slot, uint32_t minimum_version);

const char *image_status_text(image_status_t status);

#endif
