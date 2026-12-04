#ifndef KEY_CRC32_H
#define KEY_CRC32_H

#include <stddef.h>
#include <stdint.h>

uint32_t crc32_compute(const uint8_t *data, size_t len);

#endif
