#ifndef KEY_KEYDERIVE_H
#define KEY_KEYDERIVE_H

#include <stddef.h>
#include <stdint.h>

void derive_seed(uint8_t seed[32], uint64_t uid, const char *pass);

#endif
