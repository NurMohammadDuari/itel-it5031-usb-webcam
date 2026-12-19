# beacon.mk - cross-build for the IT5031 RAM-load UVC beacon.
# Produces ram_load/uvc_beacon.bin, loaded via spd_dump as the second
# FDL stage (RAM 0x14000000, the FDL2 slot). NO FLASH WRITE is involved
# in loading or running it - see RAM-LOAD-RUNBOOK.md experiment E1.
#
# Toolchain: gcc-arm-none-eabi (Debian: apt install gcc-arm-none-eabi,
# or xPack). Adjust ARMTC below or export PATH instead.
# Use a normal cross-compiler from PATH by default.  The old file contained
# one developer's private absolute path and only worked from the repository
# root.  MKDIR makes this file safe to invoke from any directory.
MKDIR    := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
ROOT     := $(abspath $(MKDIR)/..)
CROSS_COMPILE ?= arm-none-eabi-
CC       := $(CROSS_COMPILE)gcc
OBJCOPY  := $(CROSS_COMPILE)objcopy
SIZE     := $(CROSS_COMPILE)size

# ARM926EJ-S (barebox/fpdoom), ARM mode, no stdlib, no unwind tables.
CPUFLAGS  = -mcpu=arm926ej-s -marm -mno-thumb-interwork -msoft-float
CFLAGS    = -O2 -Wall -Wextra -std=c99 -ffreestanding -fno-builtin \
	    -fomit-frame-pointer -ffunction-sections -fdata-sections \
	    $(CPUFLAGS) -DUVC_EP_ADDR=0x83u -DIT5031_TARGET
LDFLAGS   = $(CPUFLAGS) -nostdlib -Wl,--gc-sections \
	    -Wl,-T,$(MKDIR)link.ld -Wl,--build-id=none

SRCS  = $(MKDIR)startup.S $(MKDIR)libc_min.c \
	$(ROOT)/uvc/uvc_desc.c $(ROOT)/uvc/uvc_ctrl.c $(ROOT)/uvc/uvc_stream.c \
	$(ROOT)/hal/sc6531e_usb_hal.c $(MKDIR)uvc_beacon.c
OBJS  = $(SRCS:.c=.o)
OBJS  := $(OBJS:.S=.o)

CFLAGS += -I$(MKDIR)include -I$(ROOT)/uvc -I$(ROOT)/hal

# The streaming endpoint is EP3 IN (0x83) - the path proven by
# fpdoom/barebox usbio.c on SC6531E silicon (EP1 registers exist in the
# map but were never exercised there).

.PHONY: all clean

all: $(MKDIR)uvc_beacon.bin

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(CPUFLAGS) -c $< -o $@

$(MKDIR)uvc_beacon.elf: $(OBJS) $(MKDIR)link.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

$(MKDIR)uvc_beacon.bin: $(MKDIR)uvc_beacon.elf
	$(SIZE) $<
	$(OBJCOPY) -O binary $< $@
	sha256sum $@

clean:
	rm -f $(OBJS) $(MKDIR)uvc_beacon.elf $(MKDIR)uvc_beacon.bin
