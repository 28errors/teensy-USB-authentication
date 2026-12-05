#ifndef KEY_FRAME_H
#define KEY_FRAME_H

#include <stddef.h>
#include <stdint.h>

#define FRAME_MAGIC 0xA5
#define FRAME_HEADER_BYTES 6
#define FRAME_CRC_BYTES 4
#define FRAME_MAX_PAYLOAD 64

typedef enum {
    FRAME_TYPE_CHALLENGE = 1,
    FRAME_TYPE_RESPONSE = 2,
    FRAME_TYPE_HELLO = 3,
    FRAME_TYPE_STATUS = 4
} FrameType;

typedef struct {
    uint8_t type;
    uint16_t payload_len;
    uint8_t payload[FRAME_MAX_PAYLOAD];
} Frame;

typedef struct {
    uint8_t buf[FRAME_HEADER_BYTES + FRAME_MAX_PAYLOAD + FRAME_CRC_BYTES];
    size_t len;

    uint32_t frames_ok;
    uint32_t frames_dropped;
} FrameParser;

void frame_parser_init(FrameParser *p);

int frame_parser_feed(FrameParser *p, const uint8_t *data, size_t len, Frame *out);

size_t frame_build(uint8_t type, const uint8_t *payload, uint16_t payload_len,
                   uint8_t *out, size_t out_cap);

#endif
