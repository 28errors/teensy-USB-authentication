#ifndef KEY_SIGNER_H
#define KEY_SIGNER_H

#include <stddef.h>
#include <stdint.h>

#define SIGN_SEED_BYTES 32
#define SIGN_PUBLIC_BYTES 32
#define SIGN_SECRET_BYTES 64
#define SIGN_SIGNATURE_BYTES 64

void signer_init(uint8_t secret_key[SIGN_SECRET_BYTES],
                 uint8_t public_key[SIGN_PUBLIC_BYTES],
                 const uint8_t seed[SIGN_SEED_BYTES]);

void signer_sign(uint8_t signature[SIGN_SIGNATURE_BYTES],
                 const uint8_t secret_key[SIGN_SECRET_BYTES],
                 const uint8_t *msg, size_t msg_len);

int signer_verify(const uint8_t signature[SIGN_SIGNATURE_BYTES],
                  const uint8_t public_key[SIGN_PUBLIC_BYTES],
                  const uint8_t *msg, size_t msg_len);

#endif
