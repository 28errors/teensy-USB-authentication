# USB Security Key

A Teensy that proves it's really itself.

Your computer asks it a question. The key signs the question using a
hardware secret tied to that specific chip. The computer checks the answer, and if it
matches, it trusts the key. It will save the answer and send it again later and it
won't work, because the next question is different.

It runs on a real Teensy, in an QEMU ARM emulator on my laptop, and on the PC
itself, all from the same code.

## Try it on your own Teensy

You don't need to wire anything up. The key talks over the USB cable it's
already plugged into.

```bash
pip install platformio pyserial cryptography
pio run -e teensy41 -t upload
python tools/verifier.py --port COM5
```

On Mac or Linux the port is something like `/dev/ttyACM0`.

You should get this:

```
opening COM5 ...
  device uid  0x00000000deadbeef
  public key  da77aab7...59e066
  round 1: signature valid

RESULT: verified (1 challenge)
```

Copy that public key and paste it back in:

```bash
python tools/verifier.py --port COM5 --expect-key da77aab7...59e066
```

Now a different Teensy gets rejected, and so does yours if you reflash it with
a different passphrase. That's the whole point, so it's worth doing once.

If you want to know what the key has been up to without reflashing it, ask it:

```bash
python tools/verifier.py --port COM5 --status
```

```
  state    answered
  answered 3
  rejected 0
  sensor   none fitted
```

That works even after the session is revoked, which is handy when you're
working out why something stopped answering.

## If you don't have a Teensy

Two of the three things it runs on don't need hardware.

```bash
make test-host                       # on your PC
make test-qemu                       # in an ARM emulator
python tools/verifier.py --self-test # just the logic
```

For the emulator you'll need `arm-none-eabi-gcc` and `qemu-system-arm`:

```bash
sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi qemu-system-arm
```

## How it works

```
  computer                              key
     |                                   |
     |  <----- hello, here's my key ------|   (when you plug it in)
     |                                   |
     |  ---- question: 32 random bytes -->|
     |                                   |  signs (id + question)
     |  <----------- answer -------------|
     |                                   |
  check the answer with the key I pinned
```

The reason to put this on separate hardware: whatever you're protecting can't
be trusted to check itself. Anyone with admin on the machine can patch a
software check out. They can't patch a chip.

## What's tested

39 tests, 466 checks. They run twice, once on my PC with memory checkers on,
and once inside QEMU on an emulated Cortex-M7.

- the checksum matches the standard value
- messages split into pieces, or several at once, still parse
- garbage, bad checksums, and oversized messages get rejected
- sending the same question twice kills the session, and it stays dead
- asking for status doesn't use up a challenge or change the state
- Ed25519 gives the same bytes every time, so tests can compare exactly
- 1,000 malformed messages, none accepted
- the C code and Python produce the exact same signatures

That last one is the important one. Everything else only proves the C code
agrees with itself.

## Layout

```
core/        the actual logic, no hardware in here
platform/    teensy, qemu, and pc versions of the four things it needs
tests/       39 tests, shared by the PC and the emulator
tools/       verifier.py, and the script that makes the test vectors
vendor/      Monocypher (Ed25519), unmodified
```

`core/` doesn't include a single Arduino header. That's the rule that lets it
run in three places, and `make check-layering` fails the build if I break it.

## Adding a sensor

Any BME280 breakout with its own pull-up resistors, about $12. Set
`HAVE_I2C_SENSOR` to 1 in `platform/teensy/board_config.h`, then:

| sensor | Teensy |
|---|---|
| Vin | 3V3 |
| GND | GND |
| SCK | 19 |
| SDI | 18 |

The boot message changes from `no sensor fitted` to a temperature.

## If something's not working

**Nothing on the port.** Wrong port, usually. Windows: Device Manager, under
Ports. Linux: `ls /dev/ttyACM*`.

**"no HELLO".** The board isn't running the firmware, or something else has
the port open. Press the button on the Teensy and watch the serial output at
115200.

**Signature invalid.** The pinned key doesn't match this board. Run without
`--expect-key` and compare what you get.

## Licence

MIT. Monocypher is CC0/BSD-2, see `vendor/README.md`.
