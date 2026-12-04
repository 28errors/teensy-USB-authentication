#ifndef KEY_HAL_TEENSY_H
#define KEY_HAL_TEENSY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint64_t teensy_device_uid(void);

int teensy_read_temperature(int16_t *temp_c100);

const char *teensy_transport_name(void);

#ifdef __cplusplus
}
#endif

#endif
