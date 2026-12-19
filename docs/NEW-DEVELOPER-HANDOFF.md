# ITEL IT5031 USB-webcam project handoff

## Objective

Make the ITEL IT5031 feature phone expose its built-in camera as a USB webcam
while preserving normal phone operation and U-Disk mode.

## Hardware and firmware

- Phone: itel IT5031, WDS055 / MOCOR 16A.
- SoC: Spreadtrum/Unisoc SC6531E.
- Normal U-Disk identity: `1782:4d01`.
- Boot/download identity: `1782:4d00`.
- Expected experimental UVC identity: `1782:4d80` (not observed).
- Firmware dump: 4 MiB; two local reads agree through the executable region.
- Exact stock PAC: `it5031-WDS055-EnTl-PH-20230919.pac`.
- PAC-matched FDL1: base `0x40004000`, SHA-256
  `a9aacb888652e10770087e183077cfc61b109b326e3a637de3ebcfefde9ec33d`.
- PAC-matched FDL2: base `0x14000000`, SHA-256
  `15ea7b729cafa76e24cd731ea4198b3d0247c54c73e095be093bb1e71a74fb30`.

## What is proven

1. The stock image contains camera capture code and a `PC Camera` UI string.
2. The shipped USB descriptors expose boot/vendor and Mass Storage paths, not
   a validated UVC function.
3. Host UVC reference tests pass: descriptor, control, and stream tests all
   report `PASS`; syntax checks pass.
4. The exact IT5031 FDL1/FDL2 pair was extracted from the official PAC package.
5. FDL1/FDL2 were loaded temporarily into RAM; no NOR flash write, erase,
   repartition, or factory reset was performed.
6. A standalone UVC beacon was uploaded through a custom `ram_exec` path. The
   phone did not enumerate as UVC and remained `1782:4d00`.

## Current technical truth

The project does not yet have working webcam firmware. The beacon is an
experimental ARM payload. The remaining unknowns are SC6531E USB controller
initialization, endpoint/interrupt details, UVC descriptor publication, EP0
Probe/Commit handling, and connection of the real camera frame buffer to MJPEG
payloads.

Do not describe the candidate image or beacon as working firmware.

## Important paths

- Main source checkout: `/media/mint/HDD2/itel-research/itel-it5031-usb-webcam/`
- Local analysis: `/media/mint/HDD2/itel-research/`
- Exact PAC extraction: `/media/mint/HDD2/itel-research/firmware/it5031-pac-extracted-v1/`
- External UVC references: `/media/mint/HDD2/itel-research/external/uvc-references/`
- Public-safe developer bundle:
  `/media/mint/HDD2/itel-research/developer-handoff/itel-it5031-webcam-complete-v3.tar.gz`

## Key source files

- `uvc-reference/uvc/uvc_desc.c` — device-side UVC descriptors.
- `uvc-reference/uvc/uvc_ctrl.c` — Probe/Commit control handling.
- `uvc-reference/uvc/uvc_stream.c` — UVC payload packetization.
- `uvc-reference/hal/sc6531e_usb_hal.c` — unverified SC6531E USB HAL.
- `uvc-reference/ram_load/uvc_beacon.c` — experimental beacon.
- `uvc-reference/ram_load/startup.S` — minimal ARM startup wrapper.
- `phone-kit/load_webcam_v2.sh` — matched FDL1→FDL2 RAM-loader only.
- `phone-kit/load_beacon_e1.sh` — standalone RAM payload experiment.
- `phone-kit/spd_dump-ram-exec.patch` — custom `ram_exec` tool change.

## Rebuild

```sh
cd /media/mint/HDD2/itel-research/itel-it5031-usb-webcam
make -C uvc-reference/host_test clean run syntax-check
make -C fw-webcam -f fw_payload.mk \
  CROSS_COMPILE=/media/mint/HDD2/itel-research/tools/arm-none-eabi-local/sysroot/usr/bin/arm-none-eabi- \
  clean all check
make -f uvc-reference/ram_load/beacon.mk \
  CROSS_COMPILE=/media/mint/HDD2/itel-research/tools/arm-none-eabi-local/sysroot/usr/bin/arm-none-eabi- \
  clean all
```

## Safe hardware test rule

Only use RAM loading while validating new code. The phone must show
`1782:4d00`. Recovery from a failed RAM experiment is unplug USB, remove the
battery briefly, reinsert it, and re-enter boot mode. Never use
`write_part`, `erase_part`, `repartition`, or any flash-image command during
development.

## Recommended next work

1. Trace the FDL/boot handoff and confirm whether the standalone payload entry
   point is accepted on this SC6531E variant.
2. Validate the USB controller base and interrupt gate with a minimal RAM
   USB-device test before UVC logic.
3. Make a minimal vendor-specific RAM endpoint enumerate reliably.
4. Add UVC VC/VS descriptors and verify them with `lsusb -v`.
5. Implement EP0 Probe/Commit and verify host control transactions.
6. Connect a known camera frame source; only then stream MJPEG.
7. Use Linux UVC/libuvc host tools to validate enumeration and frames.

## Public repository

The public-safe work is in draft PR #1:
https://github.com/NurMohammadDuari/itel-it5031-usb-webcam/pull/1

Private raw dumps, NV/IMEI data, unverified full candidate images, and tokens
are intentionally excluded from GitHub.
