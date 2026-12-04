#include "frame.h"

#include <string.h>

#include "crc32.h"
#include "hal.h"

#define FRAME_MAX_TOTAL \
    (FRAME_HEADER_BYTES + FRAME_MAX_PAYLOAD + FRAME_CRC_BYTES)

_Static_assert(FRAME_MAX_TOTAL <= 128, "frame buffer under 128 bytes");

void frame_parser_init(FrameParser *p)
{
    p->len = 0;
    p->frames_ok = 0;
    p->frames_dropped = 0;
}

static void drop_prefix(FrameParser *p, size_t n)
{
    if (n >= p->len) {
        p->len = 0;
        return;
    }
    memmove(p->buf, p->buf + n, p->len - n);
    p->len -= n;
}

static int try_extract(FrameParser *p, Frame *out)
{
    if (p->len < FRAME_HEADER_BYTES) {
        return 0;
    }

    if (p->buf[0] != FRAME_MAGIC) {

        drop_prefix(p, 1);
        p->frames_dropped++;
        return -1;
    }

    uint16_t payload_len = (uint16_t)((p->buf[2] << 8) | p->buf[3]);
    if (payload_len > FRAME_MAX_PAYLOAD) {

        drop_prefix(p, 1);
        p->frames_dropped++;
        return -1;
    }
    if (p->buf[4] != 0 || p->buf[5] != 0) {
        drop_prefix(p, 1);
        p->frames_dropped++;
        return -1;
    }

    size_t total = (size_t)FRAME_HEADER_BYTES + payload_len + FRAME_CRC_BYTES;
    if (p->len < total) {
        return 0;
    }

    uint32_t want = get_u32_be(p->buf + total - FRAME_CRC_BYTES);
    uint32_t got = crc32_compute(p->buf, total - FRAME_CRC_BYTES);
    if (want != got) {

        drop_prefix(p, 1);
        p->frames_dropped++;
        return -1;
    }

    out->type = p->buf[1];
    out->payload_len = payload_len;
    memcpy(out->payload, p->buf + FRAME_HEADER_BYTES, payload_len);

    drop_prefix(p, total);
    p->frames_ok++;
    return 1;
}

int frame_parser_feed(FrameParser *p, const uint8_t *data, size_t len, Frame *out)
{
    for (size_t i = 0; i < len; i++) {
        if (p->len >= sizeof(p->buf)) {

            p->len = 0;
            p->frames_dropped++;
        }
        p->buf[p->len++] = data[i];
    }

    for (;;) {
        int r = try_extract(p, out);
        if (r == 1) {
            return 1;
        }
        if (r == 0) {
            return 0;
        }
        if (p->len < FRAME_HEADER_BYTES) {
            return 0;
        }
    }
}

size_t frame_build(uint8_t type, const uint8_t *payload, uint16_t payload_len,
                   uint8_t *out, size_t out_cap)
{
    if (payload_len > FRAME_MAX_PAYLOAD) {
        return 0;
    }
    size_t total = (size_t)FRAME_HEADER_BYTES + payload_len + FRAME_CRC_BYTES;
    if (out_cap < total) {
        return 0;
    }

    out[0] = FRAME_MAGIC;
    out[1] = type;
    out[2] = (uint8_t)(payload_len >> 8);
    out[3] = (uint8_t)(payload_len);
    out[4] = 0;
    out[5] = 0;
    if (payload_len > 0 && payload != NULL) {
        memcpy(out + FRAME_HEADER_BYTES, payload, payload_len);
    }
    put_u32_be(out + FRAME_HEADER_BYTES + payload_len,
               crc32_compute(out, FRAME_HEADER_BYTES + payload_len));
    return total;
}
