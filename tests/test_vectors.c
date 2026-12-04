#include <string.h>

#include "../core/hal.h"
#include "../core/keyderive.h"
#include "../core/signer.h"
#include "tiny_test.h"
#include "vectors_generated.h"

static void build_keys_for(const TestVector *v,
                           uint8_t sk[SIGN_SECRET_BYTES],
                           uint8_t pk[SIGN_PUBLIC_BYTES])
{
    uint8_t seed[32];
    derive_seed(seed, v->uid, v->pass);
    signer_init(sk, pk, seed);
}

TEST(vectors_seed_matches_python)
{
    for (int i = 0; i < TEST_VECTOR_COUNT; i++) {
        const TestVector *v = &TEST_VECTORS[i];
        uint8_t seed[32];
        derive_seed(seed, v->uid, v->pass);
        if (memcmp(seed, v->seed, 32) != 0) {
            TT_PRINTF("\n    vector %d uid=0x%lx: seed differs\n", i,
                   (unsigned long)v->uid);
        }
        CHECK_MEM(seed, v->seed, 32);
    }
}

TEST(vectors_public_key_matches_python)
{
    for (int i = 0; i < TEST_VECTOR_COUNT; i++) {
        const TestVector *v = &TEST_VECTORS[i];
        uint8_t sk[64], pk[32];
        build_keys_for(v, sk, pk);
        if (memcmp(pk, v->public_key, 32) != 0) {
            TT_PRINTF("\n    vector %d uid=0x%lx: public key differs\n", i,
                   (unsigned long)v->uid);
        }
        CHECK_MEM(pk, v->public_key, 32);
    }
}

TEST(vectors_signature_matches_python)
{
    for (int i = 0; i < TEST_VECTOR_COUNT; i++) {
        const TestVector *v = &TEST_VECTORS[i];
        uint8_t sk[64], pk[32];
        build_keys_for(v, sk, pk);

        uint8_t msg[8 + 32];
        put_u64_be(msg, v->uid);
        memcpy(msg + 8, VECTOR_CHALLENGE, 32);

        uint8_t sig[64];
        signer_sign(sig, sk, msg, sizeof(msg));

        if (memcmp(sig, v->signature, 64) != 0) {
            TT_PRINTF("\n    vector %d uid=0x%lx: signature differs\n", i,
                   (unsigned long)v->uid);
            TT_PRINTF("      got     ");
            for (int b = 0; b < 8; b++) TT_PRINTF("%02x", sig[b]);
            TT_PRINTF("...\n      expected ");
            for (int b = 0; b < 8; b++) TT_PRINTF("%02x", v->signature[b]);
            TT_PRINTF("...\n");
        }
        CHECK_MEM(sig, v->signature, 64);
    }
}

TEST(vectors_verify_with_python_public_key)
{

    for (int i = 0; i < TEST_VECTOR_COUNT; i++) {
        const TestVector *v = &TEST_VECTORS[i];

        uint8_t msg[8 + 32];
        put_u64_be(msg, v->uid);
        memcpy(msg + 8, VECTOR_CHALLENGE, 32);

        CHECK_EQ(signer_verify(v->signature, v->public_key, msg, sizeof(msg)), 1);
    }
}

TEST(vectors_reject_signature_for_wrong_uid)
{

    const TestVector *v = &TEST_VECTORS[0];

    uint8_t msg[8 + 32];
    put_u64_be(msg, v->uid ^ 1ULL);
    memcpy(msg + 8, VECTOR_CHALLENGE, 32);

    CHECK_EQ(signer_verify(v->signature, v->public_key, msg, sizeof(msg)), 0);
}

TEST(vectors_reject_signature_for_wrong_challenge)
{
    const TestVector *v = &TEST_VECTORS[0];

    uint8_t msg[8 + 32];
    put_u64_be(msg, v->uid);
    memcpy(msg + 8, VECTOR_CHALLENGE, 32);
    msg[8] ^= 0x01;

    CHECK_EQ(signer_verify(v->signature, v->public_key, msg, sizeof(msg)), 0);
}

TEST(vectors_two_devices_same_passphrase_differ)
{

    uint8_t seed_a[32], seed_b[32];
    derive_seed(seed_a, 0x00000000DEADBEEFULL, "shared-passphrase");
    derive_seed(seed_b, 0x00000000CAFEBABEULL, "shared-passphrase");
    CHECK(memcmp(seed_a, seed_b, 32) != 0);
}
