#ifndef KEY_SESSION_H
#define KEY_SESSION_H

#include <stddef.h>
#include <stdint.h>

#include "frame.h"
#include "signer.h"

#define SESSION_REPLAY_SLOTS 64
#define SESSION_CHALLENGE_BYTES 32

typedef enum {
    SESSION_IDLE = 0,
    SESSION_ANSWERED = 1,
    SESSION_REVOKED = 2
} SessionState;

typedef struct {
    SessionState state;
    uint8_t replay_ring[SESSION_REPLAY_SLOTS][SESSION_CHALLENGE_BYTES];
    uint32_t replay_count;
    uint32_t answered;
    uint32_t rejected;
} Session;

typedef enum {
    SESSION_RESULT_OK = 0,
    SESSION_RESULT_BAD_CHALLENGE,
    SESSION_RESULT_REPLAY,
    SESSION_RESULT_REVOKED,
    SESSION_RESULT_STATUS
} SessionResult;

typedef struct {
    uint8_t state;
    uint32_t answered;
    uint32_t rejected;
    int16_t temp_c100;
} SessionStatus;

void session_init(Session *s);

SessionResult session_handle(Session *s,
                             const Frame *in,
                             const uint8_t secret_key[SIGN_SECRET_BYTES],
                             uint8_t signature[SIGN_SIGNATURE_BYTES]);

int session_read_status(const Session *s, SessionStatus *out);

const char *session_state_name(SessionState st);

#endif
