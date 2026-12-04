#include <string.h>

#include "../core/crc32.h"
#include "../core/frame.h"
#include "tiny_test.h"

static void hex_dump(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        TT_PRINTF("%02x", p[i]);
    }
    TT_PRINTF("\n");
}

TEST(crc32_known_vectors)
{

    const uint8_t *msg = (const uint8_t *)"123456789";
    CHECK_EQ(crc32_compute(msg, 9), 0xCBF43926u);

    CHECK_EQ(crc32_compute((const uint8_t *)"", 0), 0x00000000u);
}

TEST(frame_roundtrip)
{
    uint8_t payload[5] = {1, 2, 3, 4, 5};
    uint8_t wire[64];
    size_t n = frame_build(FRAME_TYPE_CHALLENGE, payload, 5, wire, sizeof(wire));
    CHECK_EQ(n, FRAME_HEADER_BYTES + 5 + FRAME_CRC_BYTES);

    FrameParser p;
    frame_parser_init(&p);
    Frame out;
    int got = frame_parser_feed(&p, wire, n, &out);
    CHECK_EQ(got, 1);
    CHECK_EQ(out.type, FRAME_TYPE_CHALLENGE);
    CHECK_EQ(out.payload_len, 5);
    CHECK_MEM(out.payload, payload, 5);
    CHECK_EQ(p.frames_ok, 1);
    CHECK_EQ(p.frames_dropped, 0);
}

TEST(frame_tolerates_garbage_prefix)
{

    uint8_t payload[3] = {9, 9, 9};
    uint8_t wire[64];
    size_t n = frame_build(FRAME_TYPE_CHALLENGE, payload, 3, wire, sizeof(wire));

    uint8_t noisy[80];
    size_t off = 0;
    const uint8_t junk[7] = {0x00, 0xFF, 0x13, 0xA5, 0x00, 0x00, 0x99};
    memcpy(noisy, junk, sizeof(junk));
    off += sizeof(junk);
    memcpy(noisy + off, wire, n);
    off += n;

    FrameParser p;
    frame_parser_init(&p);
    Frame out;
    int got = frame_parser_feed(&p, noisy, off, &out);
    CHECK_EQ(got, 1);
    CHECK_EQ(out.type, FRAME_TYPE_CHALLENGE);
    CHECK_EQ(out.payload_len, 3);
}

TEST(frame_detects_corrupt_checksum)
{
    uint8_t payload[4] = {1, 2, 3, 4};
    uint8_t wire[64];
    size_t n = frame_build(FRAME_TYPE_CHALLENGE, payload, 4, wire, sizeof(wire));

    wire[FRAME_HEADER_BYTES] ^= 0x01;

    FrameParser p;
    frame_parser_init(&p);
    Frame out;
    int got = frame_parser_feed(&p, wire, n, &out);
    CHECK_EQ(got, 0);
    CHECK_EQ(p.frames_ok, 0);
    CHECK(p.frames_dropped > 0);
}

TEST(frame_rejects_oversize_length)
{

    uint8_t hdr[8] = {FRAME_MAGIC, FRAME_TYPE_CHALLENGE, 0xFF, 0xFF, 0, 0, 0, 0};
    FrameParser p;
    frame_parser_init(&p);
    Frame out;
    int got = frame_parser_feed(&p, hdr, sizeof(hdr), &out);
    CHECK_EQ(got, 0);
    CHECK(p.frames_dropped > 0);
}

TEST(frame_split_across_reads)
{

    uint8_t payload[8] = {0xAA, 0xBB, 0xCC, 0xDD, 1, 2, 3, 4};
    uint8_t wire[64];
    size_t n = frame_build(FRAME_TYPE_CHALLENGE, payload, 8, wire, sizeof(wire));

    FrameParser p;
    frame_parser_init(&p);
    Frame out;
    int got = 0;
    size_t thirds = n / 3;

    got = frame_parser_feed(&p, wire, thirds, &out);
    CHECK_EQ(got, 0);
    got = frame_parser_feed(&p, wire + thirds, thirds, &out);
    CHECK_EQ(got, 0);
    got = frame_parser_feed(&p, wire + 2 * thirds, n - 2 * thirds, &out);
    CHECK_EQ(got, 1);
    CHECK_MEM(out.payload, payload, 8);
}

TEST(frame_two_frames_in_one_read)
{
    uint8_t r1[2] = {1, 1};
    uint8_t r2[2] = {2, 2};
    uint8_t wire[128];
    size_t a = frame_build(FRAME_TYPE_CHALLENGE, r1, 2, wire, sizeof(wire));
    size_t b = frame_build(FRAME_TYPE_RESPONSE, r2, 2, wire + a, sizeof(wire) - a);

    FrameParser p;
    frame_parser_init(&p);
    Frame out;

    int got = frame_parser_feed(&p, wire, a + b, &out);
    CHECK_EQ(got, 1);
    CHECK_EQ(out.type, FRAME_TYPE_CHALLENGE);

    got = frame_parser_feed(&p, (const uint8_t *)"", 0, &out);
    CHECK_EQ(got, 1);
    CHECK_EQ(out.type, FRAME_TYPE_RESPONSE);
    CHECK_EQ(p.frames_ok, 2);
}

TEST(frame_build_rejects_overflow)
{
    uint8_t small[4];
    uint8_t payload[8] = {0};
    CHECK_EQ(frame_build(FRAME_TYPE_CHALLENGE, payload, 8, small, sizeof(small)), 0);
    CHECK_EQ(frame_build(FRAME_TYPE_CHALLENGE, payload, FRAME_MAX_PAYLOAD + 1,
                         small, sizeof(small)),
             0);
}

TEST(frame_dump_one_for_the_docs)
{

    uint8_t payload[2] = {0xDE, 0xAD};
    uint8_t wire[32];
    size_t n = frame_build(FRAME_TYPE_CHALLENGE, payload, 2, wire, sizeof(wire));
    TT_PRINTF("\n    example frame: ");
    hex_dump(wire, n);
    CHECK(n > 0);
}
