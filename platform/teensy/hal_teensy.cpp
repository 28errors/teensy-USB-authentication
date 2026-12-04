#include <Arduino.h>
#include <Wire.h>

#include "board_config.h"
#include "hal_teensy.h"

extern "C" {
#include "../../core/hal.h"
#include "../../core/keyderive.h"
}

#define IMXRT_OCOTP_BASE 0x401F4000u
#define OCOTP_UID_LOW 0x0610u
#define OCOTP_UID_HIGH 0x0620u

extern "C" uint64_t teensy_device_uid(void)
{
    volatile uint32_t *uid_low =
        (volatile uint32_t *)(IMXRT_OCOTP_BASE + OCOTP_UID_LOW);
    volatile uint32_t *uid_high =
        (volatile uint32_t *)(IMXRT_OCOTP_BASE + OCOTP_UID_HIGH);

    uint32_t lo = *uid_low;
    uint32_t hi = *uid_high;

    if (lo == 0u && hi == 0u) {
        uint32_t fallback = (uint32_t)millis() ^ 0xA5A5A5A5u;
        return 0x0000FFFF00000000ULL | (uint64_t)fallback;
    }
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

static void teensy_seed(uint8_t seed[32])
{
    derive_seed(seed, teensy_device_uid(), KEY_PASSPHRASE);
}

extern "C" int teensy_read_temperature(int16_t *temp_c100)
{
#if HAVE_I2C_SENSOR
    const uint8_t addr = I2C_SENSOR_ADDR;

    Wire.beginTransmission(addr);
    Wire.write((uint8_t)0x88);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(addr, (uint8_t)2) != 2) {
        *temp_c100 = NO_SENSOR_TEMP_C100;
        return -1;
    }
    uint16_t dig_T1 = (uint16_t)(Wire.read() | (Wire.read() << 8));

    Wire.beginTransmission(addr);
    Wire.write((uint8_t)0xFA);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(addr, (uint8_t)3) != 3) {
        *temp_c100 = NO_SENSOR_TEMP_C100;
        return -1;
    }
    uint32_t raw = ((uint32_t)Wire.read() << 12) | ((uint32_t)Wire.read() << 4) |
                   ((uint32_t)Wire.read() >> 4);

    int32_t var1 = (int32_t)(((int32_t)raw / 8) - ((int32_t)dig_T1 * 2));
    *temp_c100 = (int16_t)((var1 * 5 + 128) / 256);
    return 0;
#else
    (void)temp_c100;
    *temp_c100 = NO_SENSOR_TEMP_C100;
    return -1;
#endif
}

extern "C" const char *teensy_transport_name(void)
{
    return "USB serial (CDC)";
}

static void teensy_write(const uint8_t *buf, size_t len)
{
    Serial.write(buf, len);
}

extern "C" const Hal platform = {
     teensy_device_uid,
     teensy_seed,
     teensy_read_temperature,
     teensy_write,
};
