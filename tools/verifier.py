"""verifier.py - the computer side of the handshake.

This is the half a real product would ship: it talks to the key over USB
serial, sends a random challenge, and decides whether to trust the device.

Two safety properties this file is responsible for:

  * The challenge must be random. Use `secrets`, not `random`.
  * The public key must be pinned. If you accept whatever key the device
    offers you on connect, an attacker just answers with their own key and
    the signature is meaningless.

Run it
------
    python tools/verifier.py --port COM5

    python tools/verifier.py --port COM5 --show-key

    python tools/verifier.py --self-test

Requires pyserial:  pip install pyserial
"""

from __future__ import annotations

import argparse
import os
import secrets
import sys
import time

MAGIC = 0xA5
HEADER_BYTES = 6
CRC_BYTES = 4
MAX_PAYLOAD = 64

TYPE_CHALLENGE = 1
TYPE_RESPONSE = 2
TYPE_HELLO = 3
TYPE_STATUS = 4

CHALLENGE_BYTES = 32
PUBLIC_KEY_BYTES = 32
SIGNATURE_BYTES = 64

RESULT_NAMES = {
    0: "ok",
    1: "malformed challenge",
    2: "replayed challenge",
    3: "session revoked",
}

def crc32(data: bytes) -> int:

    import binascii

    return binascii.crc32(data) & 0xFFFFFFFF

def build_frame(frame_type: int, payload: bytes) -> bytes:
    if len(payload) > MAX_PAYLOAD:
        raise ValueError(f"payload too large: {len(payload)}")
    header = bytes([MAGIC, frame_type]) + len(payload).to_bytes(2, "big") + b"\x00\x00"
    body = header + payload
    return body + crc32(body).to_bytes(4, "big")

def parse_frames(buf: bytes):

    frames = []
    i = 0
    n = len(buf)

    while i + HEADER_BYTES <= n:
        if buf[i] != MAGIC:
            i += 1
            continue

        payload_len = int.from_bytes(buf[i + 2 : i + 4], "big")
        if payload_len > MAX_PAYLOAD:
            i += 1
            continue

        total = HEADER_BYTES + payload_len + CRC_BYTES
        if i + total > n:
            break

        body = buf[i : i + HEADER_BYTES + payload_len]
        want = int.from_bytes(buf[i + total - CRC_BYTES : i + total], "big")
        if crc32(body) != want:
            i += 1
            continue

        frames.append((buf[i + 1], body[HEADER_BYTES:]))
        i += total

    return frames, buf[i:]

def derive_seed(uid: int, passphrase: str) -> bytes:

    import hashlib

    label = b"teensy-usb-key/v1"
    msg = label + uid.to_bytes(8, "big") + passphrase.encode("utf-8")[:64]
    return hashlib.blake2b(msg, digest_size=32).digest()

def public_key_from_seed(seed: bytes) -> bytes:
    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

    key = Ed25519PrivateKey.from_private_bytes(seed)
    return key.public_key().public_bytes(
        encoding=serialization.Encoding.Raw,
        format=serialization.PublicFormat.Raw,
    )

def verify_signature(signature: bytes, public_key: bytes, message: bytes) -> bool:
    from cryptography.exceptions import InvalidSignature
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey

    try:
        Ed25519PublicKey.from_public_bytes(public_key).verify(signature, message)
        return True
    except InvalidSignature:
        return False

class Verifier:

    def __init__(self, expected_public_key: bytes | None = None):
        self.expected_public_key = expected_public_key
        self.device_uid: int | None = None
        self.device_public_key: bytes | None = None
        self.used_challenges: set[bytes] = set()
        self.trusted = False

    def handle_hello(self, payload: bytes) -> bool:
        if len(payload) != 8 + PUBLIC_KEY_BYTES:
            print(f"  bad HELLO length: {len(payload)}")
            return False

        self.device_uid = int.from_bytes(payload[:8], "big")
        self.device_public_key = payload[8:]

        print(f"  device uid  0x{self.device_uid:016x}")
        print(f"  public key  {self.device_public_key.hex()}")

        if self.expected_public_key is not None:
            if self.device_public_key != self.expected_public_key:
                print("  REJECT: public key does not match the pinned key")
                print("          (this is a different device, or it was reflashed")
                print("           with a different passphrase)")
                return False
            print("  public key matches the pinned one")
        else:
            print("  no pinned key set - trusting on first use (TOFU).")
            print("  Pin this value with --expect-key on future runs.")
        return True

    def make_challenge(self) -> bytes:

        while True:
            challenge = secrets.token_bytes(CHALLENGE_BYTES)
            if challenge not in self.used_challenges:
                self.used_challenges.add(challenge)
                return challenge

    def check_response(self, challenge: bytes, signature: bytes) -> bool:
        if self.device_public_key is None:
            print("  no public key yet - HELLO never arrived")
            return False
        if len(signature) != SIGNATURE_BYTES:
            print(f"  bad signature length: {len(signature)}")
            self.trusted = False
            return False

        message = self.device_uid.to_bytes(8, "big") + challenge

        if verify_signature(signature, self.device_public_key, message):
            self.trusted = True
            return True

        self.trusted = False
        return False

    def explain_reject(self, payload: bytes) -> str:
        if not payload:
            return "empty rejection frame"
        code = payload[0]
        return RESULT_NAMES.get(code, f"unknown code {code}")

class SerialTransport:

    def __init__(self, port: str, baud: int = 115200, timeout: float = 2.0):
        try:
            import serial
        except ImportError:
            raise SystemExit(
                "pyserial is not installed.  pip install pyserial"
            ) from None

        self.ser = serial.Serial(port, baud, timeout=timeout)
        self.buf = b""
        time.sleep(0.3)
        self._drain()

    def _drain(self) -> None:
        self.buf = b""

    def send(self, frame: bytes) -> None:
        self.ser.write(frame)
        self.ser.flush()

    def read_frame(self, timeout: float = 2.0):
        deadline = time.time() + timeout
        while time.time() < deadline:
            chunk = self.ser.read(64)
            if chunk:
                self.buf += chunk
            frames, self.buf = parse_frames(self.buf)
            if frames:
                return frames[0]
        return None

    def close(self) -> None:
        self.ser.close()

def run_against_serial(args) -> int:
    expected = bytes.fromhex(args.expect_key) if args.expect_key else None
    verifier = Verifier(expected_public_key=expected)

    print(f"opening {args.port} ...")
    transport = SerialTransport(args.port, args.baud)

    try:
        print("waiting for HELLO ...")
        hello = transport.read_frame(timeout=5.0)
        if hello is None:
            print("no HELLO. Is the firmware flashed, and is this the right port?")
            return 1

        frame_type, payload = hello
        if frame_type != TYPE_HELLO:
            print(f"expected HELLO (3), got type {frame_type}")
            return 1

        if not verifier.handle_hello(payload):
            return 1

        if args.show_key and expected is None:
            print()
            print("  To pin this device on future runs, pass:")
            print(f"    --expect-key {verifier.device_public_key.hex()}")
            print()
            if args.show_key and not args.also_test:
                return 0

        if args.status:
            transport.send(build_frame(TYPE_STATUS, b""))
            reply = transport.read_frame(timeout=3.0)
            if reply is None:
                print("no status reply")
                return 1
            ftype, st = reply
            if ftype != TYPE_STATUS or len(st) != 11:
                print(f"unexpected status reply: type {ftype}, {len(st)} bytes")
                return 1
            state_code = st[0]
            answered = int.from_bytes(st[1:5], "big")
            rejected = int.from_bytes(st[5:9], "big")
            temp = int.from_bytes(st[9:11], "big", signed=True)
            names = {0: "idle", 1: "answered", 2: "revoked"}
            print(f"  state    {names.get(state_code, state_code)}")
            print(f"  answered {answered}")
            print(f"  rejected {rejected}")
            if temp == -32768:
                print("  sensor   none fitted")
            else:
                print(f"  sensor   {temp / 100:.2f} C")
            return 0

        rounds = args.rounds
        failures = 0

        for i in range(rounds):
            if i > 0:
                time.sleep(0.05)

            challenge = verifier.make_challenge()
            transport.send(build_frame(TYPE_CHALLENGE, challenge))

            reply = transport.read_frame(timeout=3.0)
            if reply is None:
                print(f"  round {i + 1}: no response (timeout)")
                failures += 1
                break

            reply_type, reply_payload = reply
            if reply_type != TYPE_RESPONSE:
                print(f"  round {i + 1}: unexpected type {reply_type}")
                failures += 1
                continue

            if len(reply_payload) != SIGNATURE_BYTES:
                print(f"  round {i + 1}: key refused - {verifier.explain_reject(reply_payload)}")
                failures += 1
                continue

            if verifier.check_response(challenge, reply_payload):
                print(f"  round {i + 1}: signature valid")
            else:
                print(f"  round {i + 1}: SIGNATURE INVALID - do not trust this device")
                failures += 1

        print()
        if failures == 0 and verifier.trusted:
            print(f"RESULT: verified ({rounds} challenge{'s' if rounds != 1 else ''})")
            return 0
        print(f"RESULT: FAILED ({failures} problem{'s' if failures != 1 else ''})")
        return 1

    finally:
        transport.close()

def run_self_test() -> int:

    print("self-test: no hardware, using a software key pair")

    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

    uid = 0x00000000DEADBEEF
    passphrase = "correct horse battery staple"
    seed = derive_seed(uid, passphrase)
    private = Ed25519PrivateKey.from_private_bytes(seed)
    public = private.public_key().public_bytes(
        encoding=serialization.Encoding.Raw,
        format=serialization.PublicFormat.Raw,
    )

    verifier = Verifier(expected_public_key=public)
    hello_payload = uid.to_bytes(8, "big") + public
    if not verifier.handle_hello(hello_payload):
        print("FAIL: hello rejected")
        return 1

    failures = 0

    challenge = verifier.make_challenge()
    signature = private.sign(uid.to_bytes(8, "big") + challenge)
    if verifier.check_response(challenge, signature):
        print("  valid signature accepted")
    else:
        print("  FAIL: valid signature rejected")
        failures += 1

    other = secrets.token_bytes(CHALLENGE_BYTES)
    if not verifier.check_response(other, signature):
        print("  signature for another challenge rejected")
    else:
        print("  FAIL: signature verified against the wrong challenge")
        failures += 1

    challenge = verifier.make_challenge()
    good = bytearray(private.sign(uid.to_bytes(8, "big") + challenge))
    good[0] ^= 0x01
    if not verifier.check_response(challenge, bytes(good)):
        print("  tampered signature rejected")
    else:
        print("  FAIL: tampered signature accepted")
        failures += 1

    seen = {verifier.make_challenge() for _ in range(200)}
    if len(seen) == 200:
        print("  challenges are unique")
    else:
        print(f"  FAIL: only {len(seen)} unique challenges in 200 draws")
        failures += 1

    frame = build_frame(TYPE_CHALLENGE, b"\x01\x02\x03")
    parsed, leftover = parse_frames(frame)
    if parsed == [(TYPE_CHALLENGE, b"\x01\x02\x03")] and leftover == b"":
        print("  frame round-trips")
    else:
        print("  FAIL: frame did not round-trip")
        failures += 1

    broken = bytearray(frame)
    broken[HEADER_BYTES] ^= 0xFF
    parsed, _ = parse_frames(bytes(broken))
    if parsed == []:
        print("  corrupted frame rejected")
    else:
        print("  FAIL: corrupted frame accepted")
        failures += 1

    print()
    if failures == 0:
        print("RESULT: self-test passed")
        return 0
    print(f"RESULT: self-test failed ({failures})")
    return 1

def main(argv=None) -> int:
    parser = argparse.ArgumentParser(
        description="Verify a Teensy USB security key.",
        epilog="No hardware?  python tools/verifier.py --self-test",
    )
    parser.add_argument("--port", help="serial port, e.g. COM5 or /dev/ttyACM0")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument(
        "--show-key",
        action="store_true",
        help="print the device's public key so you can pin it",
    )
    parser.add_argument(
        "--expect-key",
        metavar="HEX",
        help="pinned public key (64 hex chars). Refuse any other device.",
    )
    parser.add_argument(
        "--status", action="store_true", help="ask the key for its counters instead of verifying"
    )
    parser.add_argument(
        "--rounds", type=int, default=1, help="how many challenges to send"
    )
    parser.add_argument(
        "--also-test",
        action="store_true",
        help="with --show-key, keep going and verify after printing the key",
    )
    parser.add_argument(
        "--self-test", action="store_true", help="run with no hardware attached"
    )
    args = parser.parse_args(argv)

    if args.self_test:
        return run_self_test()

    if not args.port:
        parser.error("--port is required unless you pass --self-test")

    if args.expect_key:
        try:
            key = bytes.fromhex(args.expect_key)
        except ValueError:
            parser.error("--expect-key must be hex")
        if len(key) != PUBLIC_KEY_BYTES:
            parser.error(f"--expect-key must be {PUBLIC_KEY_BYTES} bytes of hex")

    try:
        import cryptography
    except ImportError:
        print("needs the cryptography package:  pip install cryptography", file=sys.stderr)
        return 2

    return run_against_serial(args)

if __name__ == "__main__":
    raise SystemExit(main())
