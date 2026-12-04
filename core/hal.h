#ifndef KEY_HAL_H
#define KEY_HAL_H

#include <stddef.h>
#include <stdint.h>

typedef struct Hal {

    uint64_t (*device_uid)(void);

    void (*device_seed)(uint8_t seed[32]);

    int (*read_temperature)(int16_t *temp_c100);

    void (*write)(const uint8_t *buf, size_t len);
} Hal;

extern const Hal platform;

void put_u32_be(uint8_t *dst, uint32_t v);
uint32_t get_u32_be(const uint8_t *src);
void put_u64_be(uint8_t *dst, uint64_t v);
uint64_t get_u64_be(const uint8_t *src);

#endif
