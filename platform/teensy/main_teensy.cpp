#include <Arduino.h>

#include "board_config.h"
#include "hal_teensy.h"

extern "C" {
#include "../../core/frame.h"
#include "../../core/hal.h"
#include "../../core/keyderive.h"
#include "../../core/session.h"
#include "../../core/signer.h"
}

static uint8_t g_secret_key[SIGN_SECRET_BYTES];
static uint8_t g_public_key[SIGN_PUBLIC_BYTES];

static FrameParser g_parser;
static Session g_session;

static void send_frame(uint8_t type, const uint8_t *payload, uint16_t len)
{
    uint8_t tx[FRAME_HEADER_BYTES + FRAME_MAX_PAYLOAD + FRAME_CRC_BYTES];
    size_t n = frame_build(type, payload, len, tx, sizeof(tx));
    if (n > 0) {
        platform.write(tx, n);
    }
}

static void send_hello(void)
{
    uint8_t payload[8 + SIGN_PUBLIC_BYTES];
    put_u64_be(payload, platform.device_uid());
    memcpy(payload + 8, g_public_key, SIGN_PUBLIC_BYTES);
    send_frame(FRAME_TYPE_HELLO, payload, sizeof(payload));
}

static void send_status(void)
{
    SessionStatus st;
    if (session_read_status(&g_session, &st) != 0) {
        return;
    }

    uint8_t payload[11];
    payload[0] = st.state;
    put_u32_be(payload + 1, st.answered);
    put_u32_be(payload + 5, st.rejected);
    payload[9] = (uint8_t)((uint16_t)st.temp_c100 >> 8);
    payload[10] = (uint8_t)(st.temp_c100 & 0xFF);

    send_frame(FRAME_TYPE_STATUS, payload, sizeof(payload));
}

static void handle_frame(const Frame *f)
{
    uint8_t signature[SIGN_SIGNATURE_BYTES];

    SessionResult r = session_handle(&g_session, f, g_secret_key, signature);

    if (r == SESSION_RESULT_STATUS) {
        send_status();
        return;
    }

    if (r != SESSION_RESULT_OK) {
        uint8_t code = (uint8_t)r;
        send_frame(FRAME_TYPE_RESPONSE, &code, 1);
        if (DEBUG_SERIAL) {
            Serial.print("[key] rejected: ");
            Serial.println(session_state_name(g_session.state));
        }
        return;
    }

    send_frame(FRAME_TYPE_RESPONSE, signature, SIGN_SIGNATURE_BYTES);
}

void setup()
{
    Serial.begin(SERIAL_BAUD);

    delay(300);

    uint8_t seed[32];
    platform.device_seed(seed);
    signer_init(g_secret_key, g_public_key, seed);
    memset(seed, 0, sizeof(seed));

    frame_parser_init(&g_parser);
    session_init(&g_session);

    send_hello();

    if (DEBUG_SERIAL) {
        uint64_t uid = platform.device_uid();
        Serial.print("[key] uid=0x");
        Serial.print((uint32_t)(uid >> 32), HEX);
        Serial.println((uint32_t)uid, HEX);

        int16_t t = 0;
        if (platform.read_temperature(&t) == 0) {
            Serial.print("[key] sensor=");
            Serial.print(t / 100);
            Serial.print(".");
            int frac = (t < 0 ? -t : t) % 100;
            if (frac < 10) {
                Serial.print("0");
            }
            Serial.println(frac);
        } else {
            Serial.println("[key] no sensor fitted");
        }
        Serial.println("[key] ready");
    }
}

void loop()
{

    uint8_t buf[64];
    int n = 0;
    while (Serial.available() > 0 && n < (int)sizeof(buf)) {
        buf[n++] = (uint8_t)Serial.read();
    }

    if (n == 0) {
        delay(2);
        return;
    }

    Frame f;
    if (frame_parser_feed(&g_parser, buf, (size_t)n, &f) == 1) {
        handle_frame(&f);
    }
}
