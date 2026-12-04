#include "keyderive.h"

#include <string.h>

#include "../vendor/monocypher.h"

static const char LABEL[] = "teensy-usb-key/v1";

void derive_seed(uint8_t seed[32], uint64_t uid, const char *pass)
{
    uint8_t msg[sizeof(LABEL) + 8 + 64];
    size_t n = 0;

    memcpy(msg + n, LABEL, sizeof(LABEL) - 1);
    n += sizeof(LABEL) - 1;

    for (int shift = 56; shift >= 0; shift -= 8) {
        msg[n++] = (uint8_t)(uid >> shift);
    }

    size_t pass_len = 0;
    if (pass != NULL) {
        while (pass[pass_len] != '\0' && pass_len < 64) {
            pass_len++;
        }
        memcpy(msg + n, pass, pass_len);
        n += pass_len;
    }

    crypto_blake2b(seed, 32, msg, n);

    crypto_wipe(msg, sizeof(msg));
}
