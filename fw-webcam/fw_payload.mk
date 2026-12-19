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

ARMTC   ?= /home/z/my-project/work/armtc/sys/usr/bin
CC      = $(ARMTC)/arm-none-eabi-gcc
OBJCOPY = $(ARMTC)/arm-none-eabi-objcopy
NM      = $(ARMTC)/arm-none-eabi-nm
SIZE    = $(ARMTC)/arm-none-eabi-size

CPUFLAGS = -mcpu=arm926ej-s -marm -mno-thumb-interwork -msoft-float
CFLAGS   = -Os -Wall -Wextra -std=c99 -ffreestanding -fno-builtin \
           -fomit-frame-pointer -ffunction-sections -fdata-sections \
           -fno-unwind-tables -fno-asynchronous-unwind-tables \
           $(CPUFLAGS) -DUVC_EP_ADDR=0x83u -I.. -I../uvc-reference/uvc -I../uvc-reference/hal -I../uvc-reference/ram_load/include
LDFLAGS  = $(CPUFLAGS) -nostdlib -Wl,--gc-sections \
           -Wl,-T,fw_link.ld -Wl,--build-id=none -Wl,-Map,fw_payload.map

SRCS = fw_webcam.c ../uvc-reference/uvc/uvc_desc.c ../uvc-reference/uvc/uvc_ctrl.c ../uvc-reference/uvc/uvc_stream.c \
	../uvc-reference/hal/sc6531e_usb_hal.c ../uvc-reference/ram_load/libc_min.c
OBJS = $(SRCS:.c=.o)

.PHONY: all clean check

all: fw_payload.bin fw_payload.nm

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

fw_payload.elf: $(OBJS) fw_link.ld
	$(CC) $(LDFLAGS) -o $@ $(OBJS)
	$(SIZE) $@

fw_payload.bin: fw_payload.elf
	$(OBJCOPY) -O binary $< $@

fw_payload.nm: fw_payload.elf
	$(NM) -n $< > $@

check: fw_payload.bin
	@sha256sum fw_payload.bin

clean:
	rm -f $(OBJS) fw_payload.elf fw_payload.bin fw_payload.nm fw_payload.map
