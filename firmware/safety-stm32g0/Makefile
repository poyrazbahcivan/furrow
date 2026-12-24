# Furrow safety firmware: STM32G071, Cortex-M0+. Compiler: zig cc (bundled clang + lld), installed
# with `pip install ziglang`; no vendor SDK. `make` -> build/furrow-safety.{elf,bin}
ROOT := ../..
ZIG ?= $(ROOT)/.venv/bin/python -m ziglang
export ZIG_GLOBAL_CACHE_DIR ?= $(abspath $(ROOT))/.zig-cache
export ZIG_LOCAL_CACHE_DIR ?= $(abspath $(ROOT))/.zig-cache
TARGET := -target thumb-freestanding-eabi -mcpu=cortex_m0plus
CFLAGS := $(TARGET) -Os -std=c99 -ffreestanding -fno-builtin -ffunction-sections -fdata-sections \
  -Wall -Wextra -Werror -Wno-unused-parameter -Ilibc -Isrc -I../common -I$(ROOT)/core/safety
SRC := src/startup.c src/main.c src/hal_stm32g0.c src/safety_app.c src/pairing_dev.c libc/mem.c \
  ../common/sx1262.c ../common/tilt.c $(ROOT)/core/safety/furrow_safety.c $(ROOT)/core/safety/furrow_protocol.c

all: build/furrow-safety.bin

build/furrow-safety.elf: $(SRC) linker.ld $(wildcard src/*.h ../common/*.h)
	@mkdir -p build
	$(ZIG) cc $(CFLAGS) -Wl,-T,linker.ld -Wl,-e,Reset_Handler -Wl,--gc-sections -o $@ $(SRC)

build/furrow-safety.bin: build/furrow-safety.elf
	$(ZIG) objcopy -O binary $< $@
	python3 $(ROOT)/tools/patch_crc.py $@

clean:
	rm -rf build
.PHONY: all clean
