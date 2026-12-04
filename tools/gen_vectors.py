"""Generate the cross-platform test vectors, then (optionally) check them.

Why this file exists
--------------------
The C code can be perfectly self-consistent and still be wrong. The only way
to know it implements the same thing the computer-side verifier implements is
to compute the answer somewhere else and compare.

So this script derives seeds and signatures with Python's `cryptography`
library - a completely independent Ed25519 implementation - and writes them
into a C header. The test suite then asserts the firmware reproduces those
bytes exactly.

Usage
-----
    python3 tools/gen_vectors.py
    python3 tools/gen_vectors.py --check

The header is checked in on purpose: CI must not need Python's crypto stack to
build the firmware, and a diff on this file is a loud signal that key
derivation changed.
"""

from __future__ import annotations

import argparse
import hashlib
import sys
from pathlib import Path

LABEL = b"teensy-usb-key/v1"

CASES = [
    (0x00000000DEADBEEF, "correct horse battery staple"),
    (0x0000000000000001, ""),
    (0xFFFFFFFFFFFFFFFF, "pässwörd with ünicode"),
]

DOC_UID = 0x00000000DEADBEEF
DOC_PASS = "correct horse battery staple"
DOC_CHALLENGE = bytes(range(32))

def derive_seed(uid: int, passphrase: str) -> bytes:

    pass_bytes = passphrase.encode("utf-8")[:64]
    msg = LABEL + uid.to_bytes(8, "big") + pass_bytes
    return hashlib.blake2b(msg, digest_size=32).digest()

def ed25519_from_seed(seed: bytes):

    from cryptography.hazmat.primitives.asymmetric.ed25519 import (
        Ed25519PrivateKey,
    )
    from cryptography.hazmat.primitives import serialization

    key = Ed25519PrivateKey.from_private_bytes(seed)
    raw_public = key.public_key().public_bytes(
        encoding=serialization.Encoding.Raw,
        format=serialization.PublicFormat.Raw,
    )
    return key, raw_public

def c_array(data: bytes, per_line: int = 12) -> str:

    parts = [f"0x{b:02x}" for b in data]
    lines = []
    for i in range(0, len(parts), per_line):
        lines.append("    " + ", ".join(parts[i : i + per_line]) + ",")
    return "\n".join(lines)

def build_header() -> str:
    out = []
    out.append("#ifndef KEY_VECTORS_GENERATED_H")
    out.append("#define KEY_VECTORS_GENERATED_H")
    out.append("")
    out.append("#include <stdint.h>")
    out.append("")
    out.append("typedef struct {")
    out.append("    uint64_t uid;")
    out.append("    const char *pass;")
    out.append("    uint8_t seed[32];")
    out.append("    uint8_t public_key[32];")
    out.append("    uint8_t signature[64];   /* over uid_be8 || challenge */")
    out.append("} TestVector;")
    out.append("")

    out.append("static const uint8_t VECTOR_CHALLENGE[32] = {")
    out.append(c_array(DOC_CHALLENGE))
    out.append("};")
    out.append("")

    out.append("static const TestVector TEST_VECTORS[] = {")
    for uid, passphrase in CASES:
        seed = derive_seed(uid, passphrase)
        key, public = ed25519_from_seed(seed)
        message = uid.to_bytes(8, "big") + DOC_CHALLENGE
        signature = key.sign(message)

        out.append("  {")
        out.append(f"    .uid = 0x{uid:016X}ULL,")
        out.append(f'    .pass = "{passphrase}",')
        out.append("    .seed = {")
        out.append(c_array(seed))
        out.append("    },")
        out.append("    .public_key = {")
        out.append(c_array(public))
        out.append("    },")
        out.append("    .signature = {")
        out.append(c_array(signature))
        out.append("    },")
        out.append("  },")
    out.append("};")
    out.append("")
    out.append(f"#define TEST_VECTOR_COUNT {len(CASES)}")
    out.append("")
    out.append("#endif")
    out.append("")
    return "\n".join(out)

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check",
        action="store_true",
        help="compare against the checked-in header instead of writing it",
    )
    parser.add_argument(
        "--out",
        default=str(Path(__file__).resolve().parent.parent / "tests" / "vectors_generated.h"),
        help="output path",
    )
    args = parser.parse_args()

    try:
        import cryptography
    except ImportError:
        print(
            "error: needs the `cryptography` package\n"
            "       pip install cryptography",
            file=sys.stderr,
        )
        return 2

    rendered = build_header()
    path = Path(args.out)

    if args.check:
        if not path.exists():
            print(f"error: {path} does not exist", file=sys.stderr)
            return 1
        if path.read_text(encoding="utf-8") != rendered:
            print(
                "error: vectors are stale - run python3 tools/gen_vectors.py",
                file=sys.stderr,
            )
            return 1
        print(f"ok: {path.name} is current ({len(CASES)} vectors)")
        return 0

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(rendered, encoding="utf-8", newline="\n")
    print(f"wrote {path} ({len(CASES)} vectors)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
