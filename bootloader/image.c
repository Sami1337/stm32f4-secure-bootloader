#include "image.h"

#include "memory_map.h"
#include "monocypher-ed25519.h"
#include "public_key.h"  /* made by the build from your private key */

/*
 * The cheap checks come first and the slow signature check comes last.
 *
 * Until the signature is checked, an attacker may have written every number in
 * the header. So the early checks may only refuse an image. None of them can
 * accept one. The size check is special: we must know the size to know how many
 * bytes to check, so a crazy size has to be stopped before anybody uses it.
 */
image_status_t image_check(uint32_t slot, uint32_t minimum_version)
{
    const image_header_t *header = image_header(slot);

    if (header->magic != IMAGE_MAGIC) {
        return IMAGE_NOT_FOUND;
    }
    if (header->size == 0 || header->size > SLOT_SIZE - HEADER_SIZE) {
        return IMAGE_IMPOSSIBLE_SIZE;
    }
    if (header->version < minimum_version) {
        return IMAGE_TOO_OLD;
    }

    /*
     * The signature covers everything after itself: the numbers of the header,
     * the filler and the firmware. Flash can be read like normal memory, so the
     * library reads the image where it is. No copy in RAM is needed.
     */
    const uint8_t *signed_bytes = (const uint8_t *)slot + SIGNATURE_SIZE;
    uint32_t signed_size = HEADER_SIZE - SIGNATURE_SIZE + header->size;

    if (crypto_ed25519_check(header->signature, PUBLIC_KEY, signed_bytes, signed_size) != 0) {
        return IMAGE_WRONG_SIGNATURE;
    }
    return IMAGE_GOOD;
}

const char *image_status_text(image_status_t status)
{
    switch (status) {
    case IMAGE_GOOD:            return "good";
    case IMAGE_NOT_FOUND:       return "no image here";
    case IMAGE_IMPOSSIBLE_SIZE: return "impossible size";
    case IMAGE_TOO_OLD:         return "version is not new enough";
    case IMAGE_WRONG_SIGNATURE: return "wrong signature";
    }
    return "unknown status";
}
