#include <stdint.h>

#include "../../core/hal.h"
#include "semihost.h"

static uint64_t qemu_uid(void)
{

    return 0x00000000DEADBEEFULL;
}

static void qemu_seed(uint8_t seed[32])
{

    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)(0x10 + i);
    }
}

static int qemu_temp(int16_t *temp_c100)
{
    *temp_c100 = 2150;
    return 0;
}

static void qemu_write(const uint8_t *buf, size_t len)
{

    char line[128];
    size_t n = (len < sizeof(line) - 1) ? len : sizeof(line) - 1;
    for (size_t i = 0; i < n; i++) {
        line[i] = (char)buf[i];
    }
    line[n] = '\0';
    sh_print(line);
}

const Hal platform = {
    .device_uid = qemu_uid,
    .device_seed = qemu_seed,
    .read_temperature = qemu_temp,
    .write = qemu_write,
};
