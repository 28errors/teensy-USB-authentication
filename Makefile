CC      ?= cc
ARM_CC  ?= arm-none-eabi-gcc
QEMU    ?= qemu-system-arm

WARN     = -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion
CORE_SRC = core/crc32.c core/endian.c core/frame.c core/keyderive.c \
           core/session.c core/signer.c
VENDOR   = vendor/monocypher.c vendor/monocypher-ed25519.c

HOST_CFLAGS  = -std=c11 -O1 -g $(WARN) -I. -Ivendor \
               -fsanitize=address,undefined -fno-omit-frame-pointer
HOST_LDFLAGS = -fsanitize=address,undefined

HOST_SRC = $(CORE_SRC) $(VENDOR) \
           platform/host/host_platform.c \
           tests/test_main.c tests/test_frame.c tests/test_session.c \
           tests/test_crypto.c tests/test_vectors.c tests/test_fuzz.c

ARM_CFLAGS = -mcpu=cortex-m7 -mthumb -mfloat-abi=soft -O2 -g \
             $(WARN) -I. -Ivendor -ffreestanding -DTT_QEMU=1 \
             -T ld/mps2-an500.ld -nostartfiles \
             --specs=rdimon.specs

QEMU_SRC = $(CORE_SRC) $(VENDOR) \
           platform/qemu/qemu_platform.c \
           platform/qemu/semihost.c \
           startup/startup_mps2.c \
           tests/test_main.c tests/test_frame.c tests/test_session.c \
           tests/test_crypto.c tests/test_vectors.c tests/test_fuzz.c

.PHONY: all test-host test-qemu demo clean check-layering

all: test-host

check-layering:
	@sh tools/check-layering.sh

build/host_tests: $(HOST_SRC) $(wildcard core/*.h tests/*.h)
	@mkdir -p build
	$(CC) $(HOST_CFLAGS) $(HOST_SRC) -o $@ $(HOST_LDFLAGS)

test-host: build/host_tests
	@./build/host_tests; \
	rc=$$?; \
	if [ $$rc -eq 0 ]; then echo "HOST: all tests passed"; \
	else echo "HOST: $$rc failures"; fi; \
	exit $$rc

demo: build/host_tests
	@./build/host_tests 2>/dev/null | grep -E "example frame|running|checks" || true

build/firmware.elf: $(QEMU_SRC) $(wildcard core/*.h) ld/mps2-an500.ld
	@mkdir -p build
	$(ARM_CC) $(ARM_CFLAGS) $(QEMU_SRC) -o $@ -lrdimon -lm

test-qemu: build/firmware.elf
	@echo "running on emulated Cortex-M7 (mps2-an500)..."
	@$(QEMU) -M mps2-an500 -cpu cortex-m7 -nographic \
		-semihosting-config enable=on,target=native \
		-kernel build/firmware.elf; \
	rc=$$?; \
	if [ $$rc -eq 0 ]; then echo "QEMU: all tests passed"; \
	else echo "QEMU: $$rc failures"; fi; \
	exit $$rc

clean:
	rm -rf build
