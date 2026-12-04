#include "signer.h"

#include <string.h>

#include "../vendor/monocypher-ed25519.h"

void signer_init(uint8_t secret_key[SIGN_SECRET_BYTES],
                 uint8_t public_key[SIGN_PUBLIC_BYTES],
                 const uint8_t seed[SIGN_SEED_BYTES])
{
    uint8_t local[32];
    memcpy(local, seed, 32);
    crypto_ed25519_key_pair(secret_key, public_key, local);

}

void signer_sign(uint8_t signature[SIGN_SIGNATURE_BYTES],
                 const uint8_t secret_key[SIGN_SECRET_BYTES],
                 const uint8_t *msg, size_t msg_len)
{
    crypto_ed25519_sign(signature, secret_key, msg, msg_len);
}

int signer_verify(const uint8_t signature[SIGN_SIGNATURE_BYTES],
                  const uint8_t public_key[SIGN_PUBLIC_BYTES],
                  const uint8_t *msg, size_t msg_len)
{

    return crypto_ed25519_check(signature, public_key, msg, msg_len) == 0;
}
