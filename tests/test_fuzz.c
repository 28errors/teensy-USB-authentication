#include <string.h>

#include "../core/session.h"
#include "../core/signer.h"
#include "tiny_test.h"

static uint32_t rng_state;

static void rng_seed(uint32_t s)
{
    rng_state = (s == 0) ? 0x9E3779B9u : s;
}

static uint32_t rng_next(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

TEST(fuzz_parser_never_accepts_garbage)
{
    const int ITERATIONS = 1000;
    int accepted = 0;

    rng_seed(0x12345678u);

    for (int iter = 0; iter < ITERATIONS; iter++) {

        uint8_t buf[96];
        size_t len = (size_t)(rng_next() % sizeof(buf));
        for (size_t i = 0; i < len; i++) {
            buf[i] = (uint8_t)(rng_next() & 0xFF);
        }

        if ((iter & 1) && len >= 6) {
            buf[0] = FRAME_MAGIC;
            buf[1] = (uint8_t)(rng_next() & 0xFF);
            uint16_t claim = (uint16_t)(rng_next() % 128);
            buf[2] = (uint8_t)(claim >> 8);
            buf[3] = (uint8_t)(claim);
        }

        FrameParser p;
        frame_parser_init(&p);
        Frame out;
        if (frame_parser_feed(&p, buf, len, &out) == 1) {
            accepted++;

            CHECK(out.payload_len <= FRAME_MAX_PAYLOAD);
        }
    }

    TT_PRINTF("    (accepted %d of %d random inputs)\n", accepted, ITERATIONS);
    CHECK(accepted < ITERATIONS / 100);
}

TEST(fuzz_session_never_trusts_garbage)
{
    const int ITERATIONS = 1000;
    int ok = 0;

    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)(0x40 + i);
    }
    signer_init(sk, pk, seed);

    rng_seed(0xC0FFEEu);

    Session s;
    session_init(&s);
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    for (int iter = 0; iter < ITERATIONS; iter++) {
        Frame f;
        f.type = (uint8_t)(rng_next() & 0xFF);
        uint16_t len = (uint16_t)(rng_next() % (FRAME_MAX_PAYLOAD + 8));
        if (len > FRAME_MAX_PAYLOAD) {
            len = FRAME_MAX_PAYLOAD;
        }
        f.payload_len = len;
        for (uint16_t i = 0; i < len; i++) {
            f.payload[i] = (uint8_t)(rng_next() & 0xFF);
        }

        session_init(&s);
        if (session_handle(&s, &f, sk, sig) == SESSION_RESULT_OK) {
            ok++;

            CHECK_EQ(f.type, FRAME_TYPE_CHALLENGE);
            CHECK_EQ(f.payload_len, SESSION_CHALLENGE_BYTES);
        }
    }

    TT_PRINTF("    (garbage accepted as a challenge %d times)\n", ok);
    CHECK(ok < ITERATIONS / 100);
}

TEST(fuzz_truncated_frames_stay_silent)
{

    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)(0x80 ^ i);
    }
    signer_init(sk, pk, seed);

    uint8_t payload[32];
    for (int i = 0; i < 32; i++) {
        payload[i] = (uint8_t)i;
    }
    uint8_t wire[128];
    size_t n = frame_build(FRAME_TYPE_CHALLENGE, payload, 32, wire, sizeof(wire));
    CHECK(n > 0);

    for (size_t cut = 0; cut < n; cut++) {
        FrameParser p;
        frame_parser_init(&p);
        Frame out;
        int got = frame_parser_feed(&p, wire, cut, &out);
        CHECK_EQ(got, 0);
        CHECK_EQ(p.frames_ok, 0);
    }

    FrameParser p;
    frame_parser_init(&p);
    Frame out;
    CHECK_EQ(frame_parser_feed(&p, wire, n, &out), 1);
    CHECK_EQ(out.payload_len, 32);
}
