# IT5031 PC-Camera reference code (UVC 1.1 over bulk)

This package contains the **camera-USB reference code** for the itel IT5031
(Spreadtrum SC6531E, `MOCOR_16A.Itel_W18.19.4_Debug`): a complete USB Video
Class 1.1 function layer written against the exact integration points that
the firmware analysis verified inside the phone's flash dumps.

> **What this is NOT:** this is not flashable firmware, and nothing in this
> package has run on the device. It cannot be flashed as-is: the firmware's
> CAPN container writer does not exist yet, and the SC6531E USB register map
> below is unverified. Follow `INTEGRATION.md` - RAM-load testing first,
> flash only after full round-trip validation, sacrificial device first.

## Verdict recap (from the read-only firmware analysis)

The webcam mode is **not unlockable** - it must be **implemented**:

| Question | Answer | Evidence |
|---|---|---|
| Hidden UVC mode in firmware? | **No** | 0 video-class descriptors, 0 UVC GUIDs, 0 iso endpoints across all 5 decompressed regions; byte-exact absence of PID `1782:4D04` in the whole 4 MiB dump |
| Can the PC Camera menu item be forced on? | **No** | The menu state byte routes to storage/UI code (`sub_2942a -> sub_29280 -> sub_20f7c8`); descriptors, endpoints and a frame pump cannot be materialized by a state flip |
| Is implementation feasible? | **Yes** | Every needed layer exists and is mapped: USB driver + EP registry (init region `0x042C9D10`), descriptor provider (kern `0x04015FE4`), camera pipeline with hardware JPEG encoder (`MJPG_ENC`, `DCAMERA`, `IMG_*_MUTEX`) |

## Why the phone shows "Charging + U-Disk" when you plug it in

This matches the firmware exactly. The USB application selector offers only
the two functions that actually exist: **Charging** and **U-Disk**
(mass storage, `1782:4D01`). The `"PC Camera"` text and the
`"Please select USB application"` dialog *do* exist in the resource image
(rsrc.bin entry 187, offsets `0xBB5DB`/`0xBB634`), but they are orphaned UI
strings - the transport they would launch was never built into this product
firmware. Adding the mode is therefore a code project (this package), not a
resource edit or a settings toggle.

## USB identities you will see

| VID:PID | Meaning | Where it comes from |
|---|---|---|
| `1782:4D01` | U-Disk (mass storage) - what you see after selecting U-Disk | `ps.bin 0x89D9C` |
| `1782:4D00` | Boot ROM / FDL download mode. Appears when the phone enters download mode (e.g. `spd_dump`/FDL1 RAM load). It is **independent of the flash content**, which is why any experiment stays recoverable | `ps.bin 0x81024` |
| `1782:4D04` | The legacy Spreadtrum "SCI camera" PID known from Windows driver listings. **Not present anywhere in this dump.** If a host ever shows `4D04`, save a screenshot - but no firmware byte produces it today | driver listings only |

## Package layout

```
uvc/                     class layer (portable, self-tested)
  uvc.h                  shared types, UVC 1.1 request/header constants
  uvc_desc.c/.h          descriptor set: device, qualifier, 161-byte config
                         (IAD + VC + VS alt0/alt1 + bulk IN EP1), strings
  uvc_ctrl.c/.h          EP0 class-request engine: probe/commit (34-byte
                         UVC 1.1; legacy 26-byte inputs accepted),
                         GET_MIN/MAX/RES/DEF/LEN/INFO, VC power/error
  uvc_stream.c/.h        frame pump: 12-byte payload headers, FID/EOF
                         toggle, ZLP after exact-multiple frames, pacing
hal/
  usb_hal.h              async HAL contract (no busy-wait; completion cb)
  sc6531e_usb_hal.c/.h   register layer for the SC6531E UDC - SOURCED
                         from fpdoom/barebox usbio.c (silicon-proven in
                         the FDL context, GPL-2.0-only with attribution);
                         base 0x90000000 (FDL ctx) / 0x20A00000 (MOCOR)
board/
  it5031_glue.c/.h       wiring plan with every verified firmware anchor
host_test/               host self-test suite (gcc, no hardware needed)
  test_descriptors.c     structural validation of all descriptor bytes
  test_control.c         enumeration + full probe/commit negotiation
                         (34-byte UVC 1.1 shape and 26-byte legacy shape)
  test_stream.c          packetization, FID/EOF, ZLP, pacing, error paths
  fake_hal.c/.h          recording HAL, immediate + manual completion
  fake_camera.c/.h       deterministic synthetic MJPEG frames
ram_load/                RAM-only experiment kit (boot ROM download mode)
  RAM-LOAD-RUNBOOK.md    E0 recon + E1 beacon experiments, no flash write
  uvc_beacon.c           RAM-resident UVC payload skeleton (FDL2 slot)
  startup.S/link.ld      ARM926EJ-S startup + linker script (0x14000000)
  libc_min.c, include/   freestanding runtime (memset/memcpy only)
  beacon.mk              cross-build -> uvc_beacon.bin
  uvc_beacon.bin         BUILT PAYLOAD (9,616 bytes) - the thing spd_dump
                         loads; SHA-256 in SOURCES.md
  testframe.h            generated real JPEG (tools/make_test_jpeg.py)
  host_validate.sh       PC-side acceptance checks for E1
tools/
  verify_anchors.py      read-only re-verification of every anchor below
  make_test_jpeg.py      regenerates ram_load/testframe.h (Pillow)
SOURCES.md               upstream GitHub/web cross-check audit trail
INTEGRATION.md           W1-W7 work plan for the developer, with anchors
RELATED-WORK.md          comparable prior art (Servo A50 Pro / MT6261 GTA
                         V peripheral) and the lessons adopted from it
```

## Run the self-tests

```sh
cd host_test
make run            # builds uvc/ + fakes, runs 3 test suites
make syntax-check   # syntax-checks the target-side glue + HAL
```

Current status: **ALL TESTS PASSED** (descriptor bytes, control
negotiation incl. interval clamping and error-code reporting, stream
packetization incl. ZLP cases, busy-drop and HAL-failure paths). Also
clean under `-fsanitize=address,undefined`.

Descriptor byte layouts follow the USB Video Class 1.1 specification as
codified in `linux/include/uapi/linux/usb/video.h` (UVC_DT_* size macros,
fetched from GitHub and verified against this code - see SOURCES.md):
VC header 12+n, camera terminal 15+n, processing unit 10+n, VS input
header 13+np, MJPEG format 11, MJPEG frame 26+4n. Probe/commit wire
length is **34 bytes** for a bcdUVC 1.1 device (the Linux host driver
`drivers/media/usb/uvc/uvc_video.c` negotiates 34 for 1.1, 26 only for
1.0 - the 26-byte shape is accepted as legacy input).

## Identity choices (edit before any real build)

- `UVC_VID 0x1782` (Spreadtrum, matches the platform's other functions)
- `UVC_PID 0x4D80` - placeholder. **Do not** reuse `4D00/3D00/3D02/4D01`
  (shipped functions). `0x4D04` would match the legacy "SPRD camera"
  Windows driver if that is preferred on old hosts.
- `UVC_EP_ADDR 0x81` (bulk IN EP1 - same physical endpoint the U-Disk
  function uses as EP1 IN; the two modes are mutually exclusive).
- 320x240 MJPEG, 15 fps discrete interval - extend `intervals[]` and the
  frame descriptor together when adding modes.

## Safety rules (non-negotiable, from the handoff chain)

1. The phone's dumps and the phone itself are treated as read-only until
   every gate in `INTEGRATION.md` passes.
2. Never build a "patched image" before the CAPN container writer exists
   and round-trips byte-exact against both 4 MiB dumps.
3. First execution of any new USB code is a **RAM load through boot ROM
   download mode (`1782:4D00`)** with your FDL1 (`nor_fdl1.bin` +
   `spd_dump`), never a flash write.
4. Full-flash readback backup before any flash; test on a sacrificial
   device first. A broken USB function can not brick the boot ROM path,
   but a bad write can waste the phone.
5. The dump contains private device data (IMEI, NV) - keep it out of any
   distributed image.

## Version history

- **2026-12-18 (v1.3)** - added `RELATED-WORK.md`: analysis of a directly
  comparable prior-art project (Monkey Builds' Servo A50 Pro / MT6261 GTA V
  peripheral, supplied as a video analysis + transcript) with a
  platform-comparison table, a workflow mapping to our W-plan, the four
  lessons adopted (backup discipline, hardware-revision variance -> runtime
  frame-geometry query in W4, recovery-path-first checklist in W7,
  serial-peripheral fallback branch) and explicit guardrails on what does
  not transfer. INTEGRATION.md W4/W7 amended accordingly.
- **2026-12-18 (v1.2)** - found the silicon-proven SC6531E USB device
  register map in fpdoom/barebox `usbio.c` (GitHub; see SOURCES.md 7-8)
  and rewrote the HAL from it (GPL-2.0-only attribution); switched the
  FDL-context streaming endpoint to the proven EP3 IN (0x83) and the
  controller base to the FDL bus window 0x90000000; wrote the ARM926
  build harness and **built `uvc_beacon.bin`** - the first runnable RAM
  payload. Tests still ALL PASSING.
- **2026-12-18 (v1.1)** - cross-checked every descriptor size against
  `torvalds/linux` `include/uapi/linux/usb/video.h`; fixed probe/commit
  to the 34-byte UVC 1.1 wire layout (26-byte legacy inputs still
  accepted) and aligned `UVC_CLOCK_FREQ` to the 48 MHz convention;
  tests updated and passing. Added `SOURCES.md`, the `ram_load/`
  experiment kit (beacon skeleton, RAM-LOAD-RUNBOOK.md, host validator)
  and `tools/make_test_jpeg.py` (generates the embedded test JPEG).
- **2026-12-17 (v1.0)** - initial package from the firmware-analysis
  handoff chain.
