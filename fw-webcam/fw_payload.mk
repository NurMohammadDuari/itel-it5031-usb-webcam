# fw_payload.mk - flash-resident webcam payload build.
# Output: fw_payload.bin  (<= 4,124 B budget, linked at 0x003AEBE4)
#         fw_payload.nm   (symbol table used by build_flash_image.py)
#
# The payload executes XIP from NOR at 0x003AEBE4 (the erased run
# 0x3AEBE4-0x3AFC00 before the sparse-record cluster). Mutables live in
# .fwram at 0x043BF800 (zero block).
# Streaming endpoint: EP3 IN (0x83) - the path proven on SC6531E silicon
# by fpdoom/barebox usbio.c; the stock composite slot templates also use
# EP3 IN for their vendor interface (kern 0x04042E40 word dump).

# Use a normal cross-compiler from PATH by default.  The old file contained
# one developer's private absolute path, which made a clean clone fail.
MKDIR   := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
ROOT    := $(abspath $(MKDIR)/..)
CROSS_COMPILE ?= arm-none-eabi-
CC      := $(CROSS_COMPILE)gcc
OBJCOPY := $(CROSS_COMPILE)objcopy
NM      := $(CROSS_COMPILE)nm
SIZE    := $(CROSS_COMPILE)size

CPUFLAGS = -mcpu=arm926ej-s -marm -mno-thumb-interwork -msoft-float
CFLAGS   = -Os -Wall -Wextra -std=c99 -ffreestanding -fno-builtin \
           -fomit-frame-pointer -ffunction-sections -fdata-sections \
           -fno-unwind-tables -fno-asynchronous-unwind-tables \
           $(CPUFLAGS) -DUVC_EP_ADDR=0x83u -I$(ROOT) \
           -I$(ROOT)/uvc-reference/uvc -I$(ROOT)/uvc-reference/hal \
           -I$(ROOT)/uvc-reference/ram_load/include
LDFLAGS  = $(CPUFLAGS) -nostdlib -Wl,--gc-sections \
           -Wl,-T,$(MKDIR)fw_link.ld -Wl,--build-id=none \
           -Wl,-Map,$(MKDIR)fw_payload.map

SRCS = $(MKDIR)fw_webcam.c $(ROOT)/uvc-reference/uvc/uvc_desc.c \
       $(ROOT)/uvc-reference/uvc/uvc_ctrl.c $(ROOT)/uvc-reference/uvc/uvc_stream.c \
	$(ROOT)/uvc-reference/hal/sc6531e_usb_hal.c \
	$(ROOT)/uvc-reference/ram_load/libc_min.c
OBJS = $(SRCS:.c=.o)

.PHONY: all clean check

all: $(MKDIR)fw_payload.bin $(MKDIR)fw_payload.nm

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(MKDIR)fw_payload.elf: $(OBJS) $(MKDIR)fw_link.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJS)
	$(SIZE) $@

$(MKDIR)fw_payload.bin: $(MKDIR)fw_payload.elf
	$(OBJCOPY) -O binary $< $@

$(MKDIR)fw_payload.nm: $(MKDIR)fw_payload.elf
	$(NM) -n $< > $@

check: fw_payload.bin
	@sha256sum $(MKDIR)fw_payload.bin

clean:
	rm -f $(OBJS) $(MKDIR)fw_payload.elf $(MKDIR)fw_payload.bin \
	      $(MKDIR)fw_payload.nm $(MKDIR)fw_payload.map
