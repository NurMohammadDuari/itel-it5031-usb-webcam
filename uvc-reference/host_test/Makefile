# Host self-test build for the IT5031 UVC reference layer.
# These tests compile the uvc/ layer against the fake HAL/camera and
# validate descriptor bytes, control negotiation and stream packetization.
# They prove nothing about the phone's hardware - see README.md.

CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c99
UVC_DIR  = ../uvc
INC      = -I$(UVC_DIR)

UVC_SRCS = $(UVC_DIR)/uvc_desc.c $(UVC_DIR)/uvc_ctrl.c $(UVC_DIR)/uvc_stream.c
TEST_SRCS = main.c fake_hal.c fake_camera.c test_descriptors.c \
            test_control.c test_stream.c

all: uvc_tests

uvc_tests: $(TEST_SRCS) $(UVC_SRCS) $(UVC_DIR)/uvc.h ../hal/usb_hal.h
	$(CC) $(CFLAGS) $(INC) -o $@ $(TEST_SRCS) $(UVC_SRCS)

# Syntax check of the target-side glue + HAL + RAM-load beacon (not
# linked; SDK symbols are declared extern inside the files themselves).
syntax-check:
	$(CC) -fsyntax-only -std=c99 -Wall -Wextra $(INC) \
	    -DIT5031_TARGET -I. -I../uvc ../board/it5031_glue.c
	$(CC) -fsyntax-only -std=c99 -Wall -Wextra $(INC) \
	    -I. -I../uvc ../hal/sc6531e_usb_hal.c
	$(CC) -fsyntax-only -std=c99 -Wall -Wextra $(INC) \
	    -DIT5031_TARGET -I. -I../uvc -I../ram_load ../ram_load/uvc_beacon.c

run: uvc_tests
	./uvc_tests

clean:
	rm -f uvc_tests

.PHONY: all run clean syntax-check
