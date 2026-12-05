#include "session.h"

#include <string.h>

#include "hal.h"

void session_init(Session *s)
{
    memset(s, 0, sizeof(*s));
    s->state = SESSION_IDLE;
}

static int challenge_seen(const Session *s, const uint8_t *ch)
{
    uint32_t n = s->replay_count;
    if (n > SESSION_REPLAY_SLOTS) {
        n = SESSION_REPLAY_SLOTS;
    }
    for (uint32_t i = 0; i < n; i++) {
        if (memcmp(s->replay_ring[i], ch, SESSION_CHALLENGE_BYTES) == 0) {
            return 1;
        }
    }
    return 0;
}

static void remember_challenge(Session *s, const uint8_t *ch)
{
    uint32_t slot = s->replay_count % SESSION_REPLAY_SLOTS;
    memcpy(s->replay_ring[slot], ch, SESSION_CHALLENGE_BYTES);
    if (s->replay_count < 0xFFFFFFFFu) {
        s->replay_count++;
    }
}

SessionResult session_handle(Session *s,
                             const Frame *in,
                             const uint8_t secret_key[SIGN_SECRET_BYTES],
                             uint8_t signature[SIGN_SIGNATURE_BYTES])
{
    if (s->state == SESSION_REVOKED) {
        s->rejected++;
        return SESSION_RESULT_REVOKED;
    }

    if (in->type == FRAME_TYPE_STATUS) {
        if (in->payload_len != 0) {
            s->state = SESSION_REVOKED;
            s->rejected++;
            return SESSION_RESULT_BAD_CHALLENGE;
        }
        return SESSION_RESULT_STATUS;
    }

    if (in->type != FRAME_TYPE_CHALLENGE ||
        in->payload_len != SESSION_CHALLENGE_BYTES) {
        s->state = SESSION_REVOKED;
        s->rejected++;
        return SESSION_RESULT_BAD_CHALLENGE;
    }

    if (challenge_seen(s, in->payload)) {

        s->state = SESSION_REVOKED;
        s->rejected++;
        return SESSION_RESULT_REPLAY;
    }

    uint64_t uid = platform.device_uid();
    uint8_t msg[SESSION_CHALLENGE_BYTES + 8];
    put_u64_be(msg, uid);
    memcpy(msg + 8, in->payload, SESSION_CHALLENGE_BYTES);

    signer_sign(signature, secret_key, msg, sizeof(msg));

    remember_challenge(s, in->payload);
    s->state = SESSION_ANSWERED;
    s->answered++;
    return SESSION_RESULT_OK;
}

const char *session_state_name(SessionState st)
{
    switch (st) {
    case SESSION_IDLE:
        return "idle";
    case SESSION_ANSWERED:
        return "answered";
    case SESSION_REVOKED:
        return "revoked";
    default:
        return "?";
    }
}

int session_read_status(const Session *s, SessionStatus *out)
{
    if (s == NULL || out == NULL) {
        return -1;
    }

    out->state = (uint8_t)s->state;
    out->answered = s->answered;
    out->rejected = s->rejected;

    int16_t temp = 0;
    if (platform.read_temperature(&temp) != 0) {
        temp = -32768;
    }
    out->temp_c100 = temp;

    return 0;
}
