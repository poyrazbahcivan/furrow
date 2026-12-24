# Furrow safety firmware: STM32G071, Cortex-M0+. Compiler: zig cc (bundled clang + lld), installed
# with `pip install ziglang`; no vendor SDK. `make` -> build/furrow-safety.{elf,bin}
ROOT := ../..
ZIG ?= $(ROOT)/.venv/bin/python -m ziglang
export ZIG_GLOBAL_CACHE_DIR ?= $(abspath $(ROOT))/.zig-cache
export ZIG_LOCAL_CACHE_DIR ?= $(abspath $(ROOT))/.zig-cache
TARGET := -target thumb-freestanding-eabi -mcpu=cortex_m0plus
CFLAGS := $(TARGET) -Os -std=c99 -ffreestanding -fno-builtin -ffunction-sections -fdata-sections \
  -Wall -Wextra -Werror -Wno-unused-parameter -I../common/stm32g0/libc -Isrc -I../common -I../common/stm32g0 -I$(ROOT)/core/safety
# PAIRING=local uses the key written by tools/pair.py; the default dev key is for the bench only.
PAIRING ?= dev
SRC := ../common/stm32g0/startup.c src/main.c ../common/stm32g0/hal_stm32g0.c src/safety_app.c src/pairing_$(PAIRING).c ../common/stm32g0/libc/mem.c \
  ../common/sx1262.c ../common/tilt.c $(ROOT)/core/safety/furrow_safety.c $(ROOT)/core/safety/furrow_protocol.c

all: build/furrow-safety.bin

build/furrow-safety.elf: $(SRC) ../common/stm32g0/linker.ld $(wildcard src/*.h ../common/*.h ../common/stm32g0/*.h)
	@mkdir -p build
	$(ZIG) cc $(CFLAGS) -Wl,-T,../common/stm32g0/linker.ld -Wl,-e,Reset_Handler -Wl,--gc-sections -o $@ $(SRC)

build/furrow-safety.bin: build/furrow-safety.elf
	$(ZIG) objcopy -O binary $< $@
	python3 $(ROOT)/tools/patch_crc.py $@

clean:
	rm -rf build
.PHONY: all clean
