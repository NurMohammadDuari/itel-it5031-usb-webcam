# SOURCES.md - upstream cross-checks (GitHub / web)

Every descriptor size, request code and tool fact in this package is
cross-checked against the sources below. "Fetched" = opened and read in
this workspace (2026-12-18); "referenced" = cited for further reading,
not fetched here. The one package change this audit produced is recorded
at the bottom.

## Descriptor and control-layer authorities (fetched)

1. **Linux kernel `include/uapi/linux/usb/video.h`** (torvalds/linux,
   master)
   https://raw.githubusercontent.com/torvalds/linux/master/include/uapi/linux/usb/video.h
   https://github.com/torvalds/linux/blob/master/include/uapi/linux/usb/video.h
   - All `UVC_DT_*` size macros the package uses match byte-for-byte:
     `UVC_DT_HEADER_SIZE(n) = 12+n` (14 with 2 collection interfaces),
     `UVC_DT_CAMERA_TERMINAL_SIZE(n) = 15+n` (18 with 3 control bytes),
     `UVC_DT_PROCESSING_UNIT_SIZE(n) = 10+n` (12), output terminal 9,
     `UVC_DT_INPUT_HEADER_SIZE(n,p) = 13+n*p` (16), MJPEG format 11,
     `UVC_DT_FRAME_MJPEG_SIZE(n) = 26+4n` (30 with 1 interval).
   - Subtype codes: VC_HEADER 0x01, VC_INPUT_TERMINAL 0x02,
     VC_OUTPUT_TERMINAL 0x03, VC_PROCESSING_UNIT 0x05, VS_INPUT_HEADER
     0x01, VS_FORMAT_MJPEG 0x06, VS_FRAME_MJPEG 0x07.
   - Request codes: SET_CUR 0x01, GET_CUR 0x81, GET_MIN 0x82, GET_MAX
     0x83, GET_RES 0x84, GET_LEN 0x85, GET_INFO 0x86, GET_DEF 0x87.
   - Payload header bits: EOH 0x80, ERR 0x40, STI 0x20, RES 0x10,
     SCR 0x08, PTS 0x04, EOF 0x02, FID 0x01.
   - Terminal types: TT_STREAMING 0x0101, ITT_CAMERA 0x0201.
   - The header itself cites the USB Video Class 1.1 spec:
     `http://www.usb.org/developers/devclass_docs/USB_Video_Class_1_1.zip`.
   - Its `struct uvc_streaming_control` (comment "4.3.1.1. Video Probe
     and Commit Controls") is the 34-byte UVC 1.1 layout.

2. **Linux kernel UVC host driver `drivers/media/usb/uvc/uvc_video.c`**
   (torvalds/linux, master)
   https://github.com/torvalds/linux/blob/master/drivers/media/usb/uvc/uvc_video.c
   - Probe/commit wire size selection in `uvc_get_video_ctrl` /
     `uvc_set_video_ctrl`: **26 bytes for devices declaring bcdUVC <
     0x0110, 34 bytes for 1.1, 48 bytes for 1.5.**
   - THIS IS THE PACKAGE FIX: the previous draft answered probe/commit
     with the 26-byte (UVC 1.0) layout while its descriptors declared
     `bcdUVC 0x0110`. A Linux host negotiating a 1.1 device sends 34-byte
     controls; `uvc.h` / `uvc_ctrl.c` / `test_control.c` now implement
     the 34-byte layout and accept 26 as legacy input.

## Gadget-side references (referenced)

3. **Linux kernel UVC gadget** `drivers/usb/gadget/function/f_uvc.c`,
   `uvc_descriptor.c`, `uvc_gadget.c`
   https://github.com/torvalds/linux/tree/master/drivers/usb/gadget/function
   Reference for IAD composition (class 0xEF/0x02/0x01 - same as the
   package's device descriptor), the VC interface's optional interrupt
   status endpoint (omitted here; simple bulk cams work without it), and
   the 48 MHz `dwClockFrequency` convention (the package uses 48 MHz).

4. **Userspace UVC gadget test app** (`uvc-gadget`, Laurent Pinchart)
   http://git.ideasonboard.org/uvc-gadget
   mirror: https://gitlab.freedesktop.org/camera/uvc-gadget
   Referenced by kernel commit messages as the standard gadget-side
   userspace; useful when comparing FID/EOF/ZLP streaming behavior.
   Also: Raspberry Pi community thread on gadget webcam modes -
   https://forums.raspberrypi.com/viewtopic.php?t=148361

## Platform tooling (fetched)

5. **`ilyakurdyukov/spreadtrum_flash`** (the `spd_dump` tool)
   https://github.com/ilyakurdyukov/spreadtrum_flash
   - SC6531E support verified; **FDL1 load address 0x40004000**;
     second-stage FDL slot 0x14000000; boot identity **`1782:4d00`**
     appears briefly on USB, then charging mode; SC6531E can boot from
     USB without battery; boot-key guidance; udev rule for 1782:4d00.
   - Command list (fdl / read_flash / read_part / partition_list /
     keep_charge / blk_size / power_off / disable_transcode / write_part
     ...) - the RAM-load runbook uses only the read-safe subset.
   - Example line for SC6531E:
     `./spd_dump fdl nor_fdl1.bin 0x40004000 fdl nor_fdl.bin 0x14000000 read_flash 0x80000003 0 0x400000 flash.bin`
   - License Unlicense; topics include `sc6531e`.

6. **Alternate dumper fork** `TomKing062/spreadtrum_flash`
   https://github.com/TomKing062/spreadtrum_flash - cross-reference.
   Unisoc boot-chain research (CVE-2022-38691/38692, bootloader unlock)
   https://github.com/TomKing062/CVE-2022-38694_unlock_bootloader -
   background on the boot ROM's trust chain.

7. **`ilyakurdyukov/fpdoom` - usbio.c + init_sc6531e.h (FETCHED; this is
   the register-map authority)**
   https://github.com/ilyakurdyukov/fpdoom
   - Doom for feature phones, loaded into RAM over USB **without
     overwriting the firmware** - the same experiment class as our E1.
   - `fpdoom/usbio.c` contains the complete SC6531E USB device
     controller (UDC) register file **proven on silicon in the FDL
     handoff context**: controller base **0x90000000** in that context
     (the MOCOR runtime window is 0x20A00000, anchor A12); USB_CTRL
     0x00 (bit0 enable), INT_STS/CLR 0x18/0x1c, TIMEOUT_LMT 0x28,
     EP0 setup regs 0x5c/0x60/0x64 (+ int regs 0x68-0x70, bit 8 =
     SETUP_TRANS_END), EP1 0xc0-0xd4, EP2 (bulk OUT) 0x100-0x114, EP3
     (bulk IN) 0x140-0x154 (bit 9 = TRANSFER_END); FIFO windows
     0x80000/4/8 (EP0/EP1/EP3 IN) and 0x8000c/0x80010 (OUT common/EP2);
     FIFO words are big-endian; MPS field = ctrl bits 12..20; transfer
     size = bits 0..16; TX trigger = ctrl bit 27; OUT re-arm = bit 28;
     endpoint enable = bit 25; interrupt-controller gate 0x80001004
     bit 5 (SC6531DA/E); TIMEOUT_LMT = 15.
   - `fpdoom/init_sc6531e.h` documents platform init used in the same
     context: CPU 208 MHz (MEM4(0x8b00004c) = a|3), ADI enable/reset
     (0x8b0010a8, 0x8b001068, 0x8b002068), SRAM 0x20000000, remap
     MEM_REMAP<<28 | 0x04000000.
   - The package's `hal/sc6531e_usb_hal.c` is derived from this code
     (GPL-2.0-only as redistributed by the barebox RFC patch, with
     attribution; async contract instead of busy-wait).

8. **barebox RFC series for SC6531E by Antony Pavlov (FETCHED)**
   https://lore.barebox.org/barebox/20230610103220.566369-1-antonynpavlov@gmail.com
   (raw patches at .../20230610103220.566369-2..5-...; `usbio.c` ships
   in "[RFC 3/4] sc6531e: add debug_ll support" as a verbatim copy of
   fpdoom usbio.c, SPDX GPL-2.0-only)
   - Confirms the SC6531E core is **ARM926EJ-S** (up to 208 MHz) and
     that the USB-in-FDL-context register programming works as shipped
     in fpdoom; independent confirmation of the register map.
   - The Ezzy-4 board patch documents the SoC timer at 0x81003000.

## Specification authorities (referenced)

9. **USB Video Class 1.1 specification** - USB-IF document library
   https://www.usb.org/documents (search "video"); the zip URL cited by
   the kernel header itself (item 1). Sections used: 2.4.3.3 payload
   headers, 3.9.2.x class-specific descriptors, 4.3.1.1 probe/commit.
10. **Linux uvcvideo driver documentation**
    https://www.kernel.org/doc/html/latest/userspace-api/media/drivers/uvcvideo.html
11. **USB 2.0 specification** - https://www.usb.org/documents (bulk
    short-packet / ZLP rules used by the frame pump).

## Analysis-side tooling (from the handoff chain)

12. **REA** - https://github.com/morluto/rea ; **Kuna** decompiler -
    used for the read-only firmware analysis that produced anchors
    A1-A12 (see INTEGRATION.md).
13. Windows driver listing for the legacy "SPRD camera" PID
    `USB\VID_1782&PID_4D04` (drvsky and similar) - noted in
    uvc/uvc_desc.h as an alternative PID choice for Win7-era hosts.
    Not present anywhere in the 4 MiB dump (verified absence).
14. **Prior art (reported, not verified): Monkey Builds, "monkey builds a
    gta phone"** (Servo A50 Pro, MT6261, virtual-COM peripheral for GTA V,
    YouTube December 2026) - video analysis + transcript supplied to this
    project. Summarized and mapped to our plan in RELATED-WORK.md; treated
    as workflow reference only, not as evidence about the IT5031 hardware.

---

## Audit trail of package changes from this cross-check

| Date | Change | Why |
|---|---|---|
| 2026-12-18 | probe/commit 26 -> **34 bytes** (`uvc.h`, `uvc_ctrl.c`, `test_control.c`), legacy 26-byte inputs still accepted | host driver `uvc_video.c` uses 34-byte controls for bcdUVC 1.1 devices |
| 2026-12-18 | `UVC_CLOCK_FREQ` 3 MHz -> **48 MHz** (`uvc_desc.h`) | matches kernel UVC gadget and commodity webcams; inert when PTS/SCR are unused, but avoids host heuristics |
| 2026-12-18 | `hal/sc6531e_usb_hal.c` rewritten from the fpdoom/barebox `usbio.c` register file (GPL-2.0-only with attribution); status UNVERIFIED -> **SOURCED** | usbio.c is silicon-proven SC6531E USB device code for exactly the FDL-context experiment E1 runs |
| 2026-12-18 | beacon streaming endpoint EP1 IN (0x81) -> **EP3 IN (0x83)** for the FDL-context build (`-DUVC_EP_ADDR=0x83u` in `ram_load/beacon.mk`) | EP3 is the bulk path usbio.c actually exercised on silicon |
| 2026-12-18 | added the beacon build harness (`startup.S`, `link.ld`, `libc_min.c`, `include/string.h`, `beacon.mk`) and **built `uvc_beacon.bin`** (9,616 bytes, SHA-256 `0d1af66e...`, ARM926EJ-S) | the first runnable RAM payload; rebuild with `make -f ram_load/beacon.mk` |
| 2026-12-18 | added `ram_load/` (beacon + runbook + validator), `tools/make_test_jpeg.py`, this file | runbook/sourcing gaps flagged in the handoff |
| 2026-12-18 | added `RELATED-WORK.md` (Servo A50 Pro / MT6261 comparable project) and report Section 13; amended W4 (runtime frame-geometry query) and W7 (recovery-path checklist) in INTEGRATION.md | comparable prior art supplied to the handoff chain; lessons: backup discipline, hardware-revision variance, serial-peripheral fallback |
