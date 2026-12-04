#include <stdio.h>
#include <string.h>

#include "../../core/hal.h"

static uint64_t host_uid(void)
{

    return 0x00000000DEADBEEFULL;
}

static void host_seed(uint8_t seed[32])
{

    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)(0x10 + i);
    }
}

static int host_temp(int16_t *temp_c100)
{
    *temp_c100 = 2150;
    return 0;
}

static void host_write(const uint8_t *buf, size_t len)
{
    fwrite(buf, 1, len, stdout);
    fflush(stdout);
}

const Hal platform = {
    .device_uid = host_uid,
    .device_seed = host_seed,
    .read_temperature = host_temp,
    .write = host_write,
};
