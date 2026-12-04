#include "hal.h"

void put_u32_be(uint8_t *dst, uint32_t v)
{
    dst[0] = (uint8_t)(v >> 24);
    dst[1] = (uint8_t)(v >> 16);
    dst[2] = (uint8_t)(v >> 8);
    dst[3] = (uint8_t)(v);
}

uint32_t get_u32_be(const uint8_t *src)
{
    return ((uint32_t)src[0] << 24) | ((uint32_t)src[1] << 16) |
           ((uint32_t)src[2] << 8) | (uint32_t)src[3];
}

void put_u64_be(uint8_t *dst, uint64_t v)
{
    put_u32_be(dst, (uint32_t)(v >> 32));
    put_u32_be(dst + 4, (uint32_t)v);
}

uint64_t get_u64_be(const uint8_t *src)
{
    return ((uint64_t)get_u32_be(src) << 32) | (uint64_t)get_u32_be(src + 4);
}
