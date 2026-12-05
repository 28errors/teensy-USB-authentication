#include <string.h>

#include "../core/session.h"
#include "../core/signer.h"
#include "tiny_test.h"

static void test_seed(uint8_t seed[32])
{
    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)(i * 7 + 3);
    }
}

static void make_challenge(Frame *f, uint8_t value)
{
    f->type = FRAME_TYPE_CHALLENGE;
    f->payload_len = SESSION_CHALLENGE_BYTES;
    for (int i = 0; i < SESSION_CHALLENGE_BYTES; i++) {
        f->payload[i] = (uint8_t)(value + i);
    }
}

TEST(session_answers_first_challenge)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);
    CHECK_EQ(s.state, SESSION_IDLE);

    Frame f;
    make_challenge(&f, 1);

    uint8_t sig[SIGN_SIGNATURE_BYTES];
    SessionResult r = session_handle(&s, &f, sk, sig);
    CHECK_EQ(r, SESSION_RESULT_OK);
    CHECK_EQ(s.state, SESSION_ANSWERED);
    CHECK_EQ(s.answered, 1);
}

TEST(session_rejects_replay)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);

    Frame f;
    make_challenge(&f, 7);
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_OK);

    SessionResult r = session_handle(&s, &f, sk, sig);
    CHECK_EQ(r, SESSION_RESULT_REPLAY);
    CHECK_EQ(s.state, SESSION_REVOKED);
    CHECK_EQ(s.rejected, 1);
}

TEST(session_stays_revoked)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);

    Frame f;
    make_challenge(&f, 3);
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    f.payload_len = 5;
    CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_BAD_CHALLENGE);
    CHECK_EQ(s.state, SESSION_REVOKED);

    make_challenge(&f, 42);
    CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_REVOKED);
    CHECK_EQ(s.state, SESSION_REVOKED);
    CHECK_EQ(s.answered, 0);
}

TEST(session_rejects_wrong_length)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);
    Frame f;
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    f.type = FRAME_TYPE_CHALLENGE;
    f.payload_len = 31;
    CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_BAD_CHALLENGE);

    session_init(&s);

    f.payload_len = 33;
    CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_BAD_CHALLENGE);

    session_init(&s);

    f.payload_len = 0;
    CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_BAD_CHALLENGE);
}

TEST(session_rejects_wrong_frame_type)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);
    Frame f;
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    f.type = FRAME_TYPE_RESPONSE;
    f.payload_len = SESSION_CHALLENGE_BYTES;
    CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_BAD_CHALLENGE);
}

TEST(session_accepts_distinct_challenges)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    uint8_t first_sig[SIGN_SIGNATURE_BYTES];
    for (int i = 0; i < 100; i++) {
        Frame f;
        make_challenge(&f, (uint8_t)i);
        CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_OK);
        if (i == 0) {
            memcpy(first_sig, sig, sizeof(sig));
        } else {
            CHECK(memcmp(first_sig, sig, sizeof(sig)) != 0);
        }
    }
    CHECK_EQ(s.answered, 100);
    CHECK_EQ(s.state, SESSION_ANSWERED);
}

TEST(session_replay_ring_wraps)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    for (int i = 0; i < SESSION_REPLAY_SLOTS + 10; i++) {
        Frame f;
        make_challenge(&f, (uint8_t)i);
        CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_OK);
    }
    CHECK_EQ(s.state, SESSION_ANSWERED);
    CHECK_EQ(s.replay_count, (uint32_t)(SESSION_REPLAY_SLOTS + 10));
}

TEST(session_status_does_not_consume_challenge)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    SessionStatus st;
    CHECK_EQ(session_read_status(&s, &st), 0);
    CHECK_EQ(st.state, SESSION_IDLE);
    CHECK_EQ(st.answered, 0);
    CHECK_EQ(st.rejected, 0);

    Frame probe;
    probe.type = FRAME_TYPE_STATUS;
    probe.payload_len = 0;
    CHECK_EQ(session_handle(&s, &probe, sk, sig), SESSION_RESULT_STATUS);
    CHECK_EQ(s.state, SESSION_IDLE);
    CHECK_EQ(s.answered, 0);
    CHECK_EQ(s.rejected, 0);

    Frame f;
    make_challenge(&f, 99);
    CHECK_EQ(session_handle(&s, &f, sk, sig), SESSION_RESULT_OK);

    CHECK_EQ(session_read_status(&s, &st), 0);
    CHECK_EQ(st.state, SESSION_ANSWERED);
    CHECK_EQ(st.answered, 1);
}

TEST(session_status_with_payload_is_rejected)
{
    uint8_t seed[32], sk[SIGN_SECRET_BYTES], pk[SIGN_PUBLIC_BYTES];
    test_seed(seed);
    signer_init(sk, pk, seed);

    Session s;
    session_init(&s);
    uint8_t sig[SIGN_SIGNATURE_BYTES];

    Frame probe;
    probe.type = FRAME_TYPE_STATUS;
    probe.payload_len = 3;
    CHECK_EQ(session_handle(&s, &probe, sk, sig), SESSION_RESULT_BAD_CHALLENGE);
    CHECK_EQ(s.state, SESSION_REVOKED);
}

TEST(session_status_null_args)
{
    SessionStatus st;
    Session s;
    session_init(&s);

    CHECK_EQ(session_read_status(NULL, &st), -1);
    CHECK_EQ(session_read_status(&s, NULL), -1);
}
