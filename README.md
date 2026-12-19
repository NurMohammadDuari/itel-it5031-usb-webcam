# itel IT5031 → USB Webcam (UVC): complete reverse-engineering + implementation kit

**Question this project answers:** can the itel IT5031 keypad phone (Spreadtrum
SC6531E, retail ~৳1,299 in Bangladesh) expose its built-in camera as a USB
webcam?

**Answer, proven read-only from two verified 4 MiB flash dumps:**

1. **There is no hidden "PC Camera" mode to unlock.** The firmware contains
   *zero* video-class USB descriptors, zero UVC GUIDs, zero isochronous
   endpoints, and not one byte of the camera PID `1782:4D04` anywhere in 4 MiB.
   The `"PC Camera"` menu text exists in the resource image, but the transport
   it would launch was never built. This is an orphaned UI string, not a
   disabled feature.
2. **The mode can be implemented from scratch.** Every required layer exists
   and is now mapped to verified addresses: USB driver + endpoint registry,
   descriptor-provider switch, application selector, camera capture pipeline
   with a hardware JPEG encoder (`MJPG_ENC`).
3. **This repo ships the implementation starting point**: a self-tested
   UVC 1.1 reference stack (descriptors, control negotiation, MJPEG bulk
   streaming), a silicon-sourced SC6531E USB register layer, a **built
   RAM-load payload** (`uvc_beacon.bin`, loads via boot ROM download mode with
   **no flash write**), the W1–W7 work plan, and every analysis script +
   finding needed to re-verify all of the above.

> **Status: static analysis + host-validated reference code. Nothing here has
> run on the device yet. Nothing was flashed, no firmware was modified.**

---

## 1. Repository map

| Path | What it is |
|---|---|
| [`docs/`](docs/) | The full paper trail: final feasibility report (PDF), REA analysis report, USB/camera decompilation notes, web/GitHub research log, descriptor sweep audit, second-dump comparison, developer handoff chain |
| [`analysis/`](analysis/) | Read-only analysis pipeline: scripts 01–09, machine-readable findings JSONs, decompressed-region manifests. **Re-runnable against your own dump** |
| [`uvc-reference/`](uvc-reference/) | The camera-USB reference package: UVC 1.1 class layer + SC6531E HAL + board glue + host self-tests + RAM-load kit (`uvc_beacon.bin`). Start here if you are implementing |
| [`toolkit/`](toolkit/) | `it5031-camera` Python tool: read-only USB audit that watches what identity the phone actually enumerates as |
| [`phone-kit/`](phone-kit/) | **The runnable kit**: one-command RAM-load webcam loader for Linux + Windows, binaries included (`spd_dump`, `nor_fdl1.bin`, `uvc_beacon.bin`), checksums, safety runbook. Start with `README-FIRST.md` |
| [`fw-webcam/`](fw-webcam/) | **The flashed webcam mode**: flash-resident payload (descriptor provider hook, UVC identity, EP3 pump) + `tools/build_flash_image.py` (two-edit image builder) + `FW-WEBCAM-MODE.md` + `FLASH-RUNBOOK.md` |
| [`checksums/`](checksums/) | SHA-256 manifests for everything produced downstream |
| [`DELIVERABLES.md`](DELIVERABLES.md) | Master inventory: every artifact this project produced, where it lives (repo / release assets / private-only) |

## 2. Device and evidence base

| Item | Value |
|---|---|
| Device | itel IT5031 "Button Phone" (WDS055 family), brand itel |
| SoC | Spreadtrum/Unisoc SC6531E (ARM926EJ-S, MOCOR 16A, `MOCOR_16A.Itel_W18.19.4_Debug`) |
| Market / price | Bangladesh, ৳1,299 |
| Dump | `it5031-first4m.bin`, 4,194,304 bytes, SHA-256 `14b843ec08023f14c7c7041a7b78151d3b7ce422102077d5b5614e9e458449c7` |
| Second read | `it5031-second-read.bin` SHA-256 `5d94b1d2c9b20ae873cef93df7fe321dae0c4cd809c17594b933634f0dd0b10d` — executable area (0–`0x3B0000`) **byte-identical** across both reads |
| Decompressed regions | kern.bin, ps.bin, user.bin, rsrc.bin, init_042c9d10 (all hashed in `analysis/findings/01_verify_dump.json`) |

**The dump itself is NOT in this repo** — it contains private device data
(IMEI, NV) and proprietary itel/Spreadtrum code. Re-run `analysis/scripts/` on
your own dump to reproduce every number below.

## 3. Verified firmware anchors (the map a developer needs)

All core anchors re-verified read-only by
[`analysis/scripts/09_verify_anchors.py`](analysis/scripts/09_verify_anchors.py)
→ [`analysis/findings/09_verify_anchors.json`](analysis/findings/09_verify_anchors.json)
and by `uvc-reference/tools/verify_anchors.py`:

| ID | Address | Meaning |
|----|---------|---------|
| A1 | kern `0xF320` | USB service message table → ptr `0x042CF1BC` + 9 msg IDs |
| A2 | init `0x042CC71C` | Endpoint-name pointer table `ep0`..`ep9` |
| A3 | init `0x042CF1BC` | USB service state block shared with `T_USBSERVICE_HANDLER` |
| A4 | init `0x042D1740`–`0x042D1828` | Six runtime config slots → composite config templates in kern |
| A5 | init `0x042D4930` | USB mode flags |
| A6 | init `0x042CCFB8` | IMG mutex pool (camera buffer hand-off) |
| A7 | kern `0x04015FE4` | Descriptor provider switch (device/config/string cases) |
| A8 | kern `0x0400EB48/68/74` | USB mode probe points |
| A9 | ps.bin `0x81024` | Device descriptor PID **4D00** = boot/FDL download identity |
| A10 | ps.bin `0x89D9C` | Device descriptor PID **4D01** = U-Disk identity |
| A11 | user.bin `0x21A5EC` / `0x119850` / `0x8BA0` | Capture-callback semaphore / `MJPG_ENC` queue / `IMG_GET_FRAME_MUTEX` |
| A12 | `0x20A00000` | USB controller base in the MOCOR runtime |

**Absence proof** (why "implement", not "unlock"): 0 valid interface class
0x0E chains, 0 CS_VIDEO subtypes, 0 bcdUVC, 0 YUY2/MJPEG GUIDs outside
recorder format tables, 0 isochronous endpoints, 0 bytes of `82 17 04 4D` in
4 MiB. Full method and per-region numbers: `docs/` report.

## 4. What the phone does on USB today

| VID:PID | Meaning |
|---|---|
| `1782:4D00` | Boot ROM / FDL download mode — **flash-content-independent, always recoverable** |
| `1782:4D01` | U-Disk (mass storage), the only USB function this firmware ships |
| `1782:4D04` | Legacy Spreadtrum "SCI camera" PID known from Windows driver listings — **absent from this dump** |

This is why plugging the phone in offers only *Charging + U-Disk*.

## 5. The implementation kit (`uvc-reference/`)

A complete UVC 1.1 function stack written against the anchors above:

- **`uvc/`** — portable class layer: 161-byte configuration descriptor
  (IAD + Video Control + Video Streaming alt0/alt1 + bulk IN EP), full EP0
  class-request engine (34-byte UVC 1.1 probe/commit per the Linux host
  driver convention; legacy 26-byte inputs accepted), frame pump with
  12-byte MJPEG payload headers, FID/EOF toggling, ZLP-after-exact-multiple,
  busy-drop pacing. Descriptor byte layouts cross-checked against
  `torvalds/linux include/uapi/linux/usb/video.h` (audit trail in `SOURCES.md`).
- **`hal/`** — async USB HAL contract + SC6531E register layer **sourced from
  the silicon-proven fpdoom/barebox `usbio.c` map** (GPL-2.0-only, attributed).
- **`board/`** — `it5031_glue.c`: the wiring plan touching every anchor.
- **`host_test/`** — `make run` → **ALL TESTS PASSED** (descriptor bytes,
  enumeration, probe/commit incl. clamping and error paths, packetization,
  ZLP, HAL-failure paths); clean under ASan/UBSan.
- **`ram_load/`** — the no-risk experiment path: `uvc_beacon.bin`
  (9,616 bytes, SHA-256 `0d1af66e9be554d1…`) — an ARM926 RAM payload that
  enumerates a UVC device and streams a real embedded JPEG, loaded as the
  FDL2 stage through boot ROM download mode (`spd_dump` + `nor_fdl1.bin`).
  **Zero flash writes.** `RAM-LOAD-RUNBOOK.md` is the step-by-step.

```sh
cd uvc-reference/host_test
make run            # 3 test suites -> ALL TESTS PASSED
make syntax-check   # syntax-checks target-side glue + HAL
```

## 6. Work plan (W1–W7, full detail in `uvc-reference/INTEGRATION.md`)

| Step | Item | Gate |
|---|---|---|
| W1 | Author descriptor set, extend provider at **A7/A8** (raise the 55-byte template cap: video config is 161 bytes) | host tests |
| W2 | Hook EP0 class-request engine into the driver dispatch at **A3** (after the mode check) | host tests |
| W3 | Claim streaming endpoint — proven EP3 IN (`0x83`) in the FDL context; EP1 IN optional later | E1 beacon |
| W4 | Frame pump wiring: IMG mutex pool (**A6**) → capture semaphore (**A11**) → hardware JPEG encode → `uvc_stream_submit_frame()` | soak |
| W5 | Mode plumbing: new service message ID at **A1**, extend the app selector (the "PC Camera" string already exists, rsrc entry 187) | menu shows 3rd option |
| W6 | **CAPN container writer** — byte-exact round-trip of both dumps before ANY flash write | the gate |
| W7 | Validation ladder: host tests → RAM load → enumerate (`lsusb -v`, Wireshark) → 10-min soak → flash only on a sacrificial device with full readback backup | never skip |

**Facts vs. assumptions, honestly labeled.** Anchors A1–A12, the absence
proof, dump hashes, and the descriptor sweeps are **verified facts**
(re-runnable scripts included). The SC6531E UDC register map is
**silicon-sourced** (fpdoom/barebox exercised it on real hardware in the FDL
context) but its EP0 STALL/status-stage details, the MOCOR-context mapping to
`0x20A00000`, EP0 max-packet enforcement, the exact LZMA/CAPN writer
parameters, and message-ID gaps are **open items that must be confirmed on
silicon** — `INTEGRATION.md` §2 lists them all.

## 7. Reproduce the analysis

```sh
# on your own dump (read-only; nothing is written to the device)
python3 analysis/scripts/01_verify_dump.py <dump.bin>
python3 analysis/scripts/04_usb_uvc_sweep.py <dumps/>       # the absence proof
python3 analysis/scripts/09_verify_anchors.py <dumps/>      # anchors A1-A12
```

## 8. Safety rules (non-negotiable)

1. Dump and device stay **read-only** until W6's byte-exact round-trip passes.
2. First execution of any new USB code = **RAM load via boot ROM download
   mode** (`1782:4D00`), never a flash write.
3. Full-flash readback backup before any flash; sacrificial device first.
4. Boot ROM download mode is flash-content-independent — a broken USB
   function cannot brick the recovery path, but a bad write can waste the phone.

## 9. Quick start: run the webcam experiment on the phone (phone-kit/)

One-command RAM-load kit: `phone-kit/load_webcam.sh` (Linux) or
`phone-kit/load_webcam.bat` (Windows) turns the phone into a UVC webcam
(test-pattern stream) for the session via boot ROM download mode - no flash
write, phone stays a normal phone after unplug + power cycle.

**All binaries are committed here**: `phone-kit/linux/spd_dump`,
`phone-kit/windows/spd_dump.exe` + `libusb-1.0.dll`, `nor_fdl1.bin`,
`nor_fdl1-srcbuild.bin`, `uvc_beacon.bin` - verify them against
`phone-kit/CHECKSUMS.txt`, provenance and upstream sources in
`phone-kit/BUILD-PROVENANCE.md`. To rebuild instead: beacon `make -f
uvc-reference/ram_load/beacon.mk`; loader + FDL1 from upstream
ilyakurdyukov/spreadtrum_flash release 1.20260403.

Full safety ladder: `phone-kit/README-FIRST.md`,
`phone-kit/RAM-LOAD-RUNBOOK.md` and
`uvc-reference/ram_load/RAM-LOAD-RUNBOOK.md`. Sanity-check the tooling
first with `phone-kit/host_validate.sh` (PC-side, no phone needed).

## 10. License and content boundaries

- Original analysis scripts, findings, docs, UVC stack, toolkit: **MIT** (see `LICENSE`).
- `uvc-reference/hal/sc6531e_usb_hal.c`: **GPL-2.0-only** — derived from
  [fpdoom](https://github.com/ilyakurdyukov/fpdoom) `usbio.c` as redistributed
  by a barebox RFC patch; attribution in-file and in `SOURCES.md`.
- **No firmware content is redistributed.** No dumps, no decompressed
  firmware images, no IMEI/NV data. Only addresses, structures, hashes and
  our own code.

## 11. Upstream credits

- [torvalds/linux](https://github.com/torvalds/linux) — `include/uapi/linux/usb/video.h`, `drivers/media/usb/uvc/uvc_video.c` (descriptor sizes, probe/commit wire shape)
- [ilyakurdyukov/fpdoom](https://github.com/ilyakurdyukov/fpdoom) + barebox RFC patch — SC6531E UDC register map
- [SPRD-Firmware/spd_dump](https://github.com/SPRD-Firmware/spd_dump) — boot ROM download-mode loader
- REA (retro-analysis toolkit), Ghidra, Kuna decompiler — the analysis toolchain
- USB Video Class 1.1 specification, USB 2.0 specification

## 12. Version history

- **2026-12-19** — **GitHub publication**: complete history pushed to
  `NurMohammadDuari/itel-it5031-usb-webcam`; runnable phone-kit binaries
  (`spd_dump` Linux/Windows, `nor_fdl1`, `uvc_beacon.bin`) committed with
  checksums + provenance; `DELIVERABLES.md` master inventory added;
  release `v1.3` tagged with the zips, git bundle and report PDF.
- **2026-12-19** — **webcam-mode firmware kit (`fw-webcam/` + builder)**:
  flash-resident XIP payload (dispatch-table provider hook, UVC 1.1
  identity PID 4D04, EP3-IN pump, probe/commit engine) at 0x3AEBE4 +
  `tools/build_flash_image.py` (two-edit image, outside-edits = 0
  enforced, self-test = byte-exact); `FW-WEBCAM-MODE.md` + 
  `FLASH-RUNBOOK.md`. W7 on-device items listed in FW-WEBCAM-MODE.md §3.
- **2026-12-18** — final report published; UVC 1.1 wire-layout fix (34-byte
  probe/commit); HAL re-sourced from fpdoom/barebox `usbio.c`; `uvc_beacon.bin`
  built; repo published.
- **2026-12-17** — dump verification, region map, UVC absence sweep, USB
  service analysis, camera-path trace, anchor verification; handoff chain
  written.
