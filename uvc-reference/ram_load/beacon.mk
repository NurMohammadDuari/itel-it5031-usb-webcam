# beacon.mk - cross-build for the IT5031 RAM-load UVC beacon.
# Produces ram_load/uvc_beacon.bin, loaded via spd_dump as the second
# FDL stage (RAM 0x14000000, the FDL2 slot). NO FLASH WRITE is involved
# in loading or running it - see RAM-LOAD-RUNBOOK.md experiment E1.
#
# Toolchain: gcc-arm-none-eabi (Debian: apt install gcc-arm-none-eabi,
# or xPack). Adjust ARMTC below or export PATH instead.
ARMTC   ?= /home/z/my-project/work/armtc/sys/usr/bin
CC       = $(ARMTC)/arm-none-eabi-gcc
OBJCOPY  = $(ARMTC)/arm-none-eabi-objcopy
SIZE     = $(ARMTC)/arm-none-eabi-size

# ARM926EJ-S (barebox/fpdoom), ARM mode, no stdlib, no unwind tables.
CPUFLAGS  = -mcpu=arm926ej-s -marm -mno-thumb-interwork -msoft-float
CFLAGS    = -O2 -Wall -Wextra -std=c99 -ffreestanding -fno-builtin \
	    -fomit-frame-pointer -ffunction-sections -fdata-sections \
	    $(CPUFLAGS) -DUVC_EP_ADDR=0x83u -DIT5031_TARGET -Iram_load/include
LDFLAGS   = $(CPUFLAGS) -nostdlib -Wl,--gc-sections \
	    -Wl,-T,ram_load/link.ld -Wl,--build-id=none

SRCS  = ram_load/startup.S ram_load/libc_min.c \
	uvc/uvc_desc.c uvc/uvc_ctrl.c uvc/uvc_stream.c \
	hal/sc6531e_usb_hal.c ram_load/uvc_beacon.c
OBJS  = $(SRCS:.c=.o)
OBJS  := $(OBJS:.S=.o)

# The streaming endpoint is EP3 IN (0x83) - the path proven by
# fpdoom/barebox usbio.c on SC6531E silicon (EP1 registers exist in the
# map but were never exercised there).

.PHONY: all clean

all: uvc_beacon.bin

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(CPUFLAGS) -c $< -o $@

uvc_beacon.elf: $(OBJS) ram_load/link.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

uvc_beacon.bin: uvc_beacon.elf
	$(SIZE) $<
	$(OBJCOPY) -O binary $< $@
	sha256sum $@

clean:
	rm -f $(OBJS) uvc_beacon.elf uvc_beacon.bin
