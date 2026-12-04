#include <string.h>

#include "../core/hal.h"
#include "../core/keyderive.h"
#include "../core/signer.h"
#include "tiny_test.h"

struct test_vector {
    uint64_t uid;
    const char *pass;
    uint8_t public_key[32];
};

TEST(derive_seed_is_deterministic)
{
    uint8_t a[32], b[32];
    derive_seed(a, 0x1122334455667788ULL, "hunter2");
    derive_seed(b, 0x1122334455667788ULL, "hunter2");
    CHECK_MEM(a, b, 32);
}

TEST(derive_seed_depends_on_uid)
{
    uint8_t a[32], b[32];
    derive_seed(a, 0x0000000000000001ULL, "same-pass");
    derive_seed(b, 0x0000000000000002ULL, "same-pass");
    CHECK(memcmp(a, b, 32) != 0);
}

TEST(derive_seed_depends_on_passphrase)
{
    uint8_t a[32], b[32];
    derive_seed(a, 0xABCDEF0123456789ULL, "password-one");
    derive_seed(b, 0xABCDEF0123456789ULL, "password-two");
    CHECK(memcmp(a, b, 32) != 0);
}

TEST(derive_seed_handles_empty_passphrase)
{
    uint8_t a[32];
    derive_seed(a, 0x0000000000000000ULL, "");

    uint8_t zero[32] = {0};
    CHECK(memcmp(a, zero, 32) != 0);

    derive_seed(a, 0x0000000000000000ULL, NULL);
    CHECK(memcmp(a, zero, 32) != 0);
}

TEST(signer_is_deterministic)
{
    uint8_t seed[32];
    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)(0x42 + i);
    }
    uint8_t sk1[64], pk1[32], sk2[64], pk2[32];
    signer_init(sk1, pk1, seed);
    signer_init(sk2, pk2, seed);

    CHECK_MEM(pk1, pk2, 32);
    CHECK_MEM(sk1, sk2, 64);

    const uint8_t msg[] = "the quick brown fox";
    uint8_t s1[64], s2[64];
    signer_sign(s1, sk1, msg, sizeof(msg) - 1);
    signer_sign(s2, sk2, msg, sizeof(msg) - 1);

    CHECK_MEM(s1, s2, 64);
}

TEST(signer_roundtrip)
{
    uint8_t seed[32];
    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)i;
    }
    uint8_t sk[64], pk[32];
    signer_init(sk, pk, seed);

    const uint8_t msg[] = "challenge-and-uid-go-here";
    uint8_t sig[64];
    signer_sign(sig, sk, msg, sizeof(msg) - 1);

    CHECK_EQ(signer_verify(sig, pk, msg, sizeof(msg) - 1), 1);
}

TEST(signer_rejects_tampered_message)
{
    uint8_t seed[32];
    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)(i + 1);
    }
    uint8_t sk[64], pk[32];
    signer_init(sk, pk, seed);

    uint8_t msg[16];
    for (int i = 0; i < 16; i++) {
        msg[i] = (uint8_t)i;
    }
    uint8_t sig[64];
    signer_sign(sig, sk, msg, 16);

    msg[15] ^= 0x01;
    CHECK_EQ(signer_verify(sig, pk, msg, 16), 0);
}

TEST(signer_rejects_tampered_signature)
{
    uint8_t seed[32];
    for (int i = 0; i < 32; i++) {
        seed[i] = (uint8_t)(0xF0 ^ i);
    }
    uint8_t sk[64], pk[32];
    signer_init(sk, pk, seed);

    const uint8_t msg[] = "hello";
    uint8_t sig[64];
    signer_sign(sig, sk, msg, 5);

    for (int bit = 0; bit < 8; bit++) {
        int byte = bit * 8;
        sig[byte] ^= (uint8_t)(1u << (bit % 8));
        CHECK_EQ(signer_verify(sig, pk, msg, 5), 0);
        sig[byte] ^= (uint8_t)(1u << (bit % 8));
    }

    CHECK_EQ(signer_verify(sig, pk, msg, 5), 1);
}

TEST(signer_rejects_wrong_key)
{
    uint8_t seed_a[32], seed_b[32];
    for (int i = 0; i < 32; i++) {
        seed_a[i] = (uint8_t)i;
        seed_b[i] = (uint8_t)(i ^ 0xFF);
    }
    uint8_t sk_a[64], pk_a[32], sk_b[64], pk_b[32];
    signer_init(sk_a, pk_a, seed_a);
    signer_init(sk_b, pk_b, seed_b);

    const uint8_t msg[] = "signed-by-a";
    uint8_t sig[64];
    signer_sign(sig, sk_a, msg, 11);

    CHECK_EQ(signer_verify(sig, pk_a, msg, 11), 1);

    CHECK_EQ(signer_verify(sig, pk_b, msg, 11), 0);
}
