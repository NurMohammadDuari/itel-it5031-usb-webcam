# DELIVERABLES.md — everything this project produced

One page that maps **every artifact** made in the IT5031 → USB webcam project
(December 2026): where it lives, what it is, and whether it is public-safe.

**Legend**
- **REPO** — committed in this repository
- **RELEASE** — attached to the GitHub release [`v1.3`](../../releases/tag/v1.3)
- **PRIVATE** — never published (contains device IMEI/NV data or proprietary code)

---

## 1. Documentation and evidence

| Artifact | Where | What it is |
|---|---|---|
| Feasibility report | REPO `docs/IT5031-USB-Webcam-Feasibility-Report.pdf` + RELEASE | The full paper: firmware map, decompression audit, USB stack analysis, UVC-absence proof, camera pipeline, verdict *not unlockable — implementable from scratch* |
| REA analysis report | REPO `docs/REA-ANALYSIS-REPORT.md` | Region-by-region decompilation findings |
| USB/camera decomp notes | REPO `docs/REA-USB-CAMERA-DECOMP.md` | USB service + camera path walkthrough |
| PC-camera audit | REPO `docs/PC-CAMERA-AUDIT.txt` | Why the "PC Camera" menu string is an orphaned UI text |
| Second-dump comparison | REPO `docs/SECOND-DUMP-COMPARISON.md` | Two independent 4 MiB reads: executable area byte-identical |
| Web research log | REPO `docs/WEB-GITHUB-RESEARCH.md` | Upstream source audit trail |
| Handoff chain | REPO `docs/DEVELOPER-HANDOFF.md`, `docs/CLAUDE-HANDOFF.md` | Session-to-session developer briefs |
| Prior-art analysis | REPO `uvc-reference/RELATED-WORK.md` | Monkey Builds Servo A50 Pro (MT6261) phone-webcam precedent, lessons adopted into W4/W7 |

## 2. Verified facts (machine-readable)

| Artifact | Where | What it is |
|---|---|---|
| Findings JSONs | REPO `analysis/findings/` | Dump verification, region map, UVC sweep, USB service analysis, camera-path trace, anchor verification (A1–A12 all verified) |
| Region manifests | REPO `analysis/manifests/` | Decompressed kern/user/rsrc section tables |
| Ref-code checksums | REPO `checksums/webcam-refcode-checksums.txt` | SHA-256 of all 49 reference-package files (v1.3) |
| Bundle checksums | REPO `checksums/analysis-bundle-sha256.txt` | Analysis bundle manifest |

## 3. Implementation kit (the code)

| Artifact | Where | What it is |
|---|---|---|
| UVC 1.1 reference stack | REPO `uvc-reference/uvc/` | Descriptors (161-byte config, IAD, VC+VS, MJPEG), EP0 class-request engine (34-byte UVC 1.1 probe/commit), bulk frame pump |
| SC6531E USB HAL | REPO `uvc-reference/hal/` | Register layer sourced from silicon-proven fpdoom/barebox `usbio.c` (GPL-2.0-only, attributed) |
| Board glue | REPO `uvc-reference/board/it5031_glue.c` | Wiring plan touching every verified firmware anchor |
| Host self-tests | REPO `uvc-reference/host_test/` | `make run` → ALL TESTS PASSED, clean under ASan/UBSan |
| RAM beacon source | REPO `uvc-reference/ram_load/` | `uvc_beacon.c` + build harness + runbook |
| Integration plan | REPO `uvc-reference/INTEGRATION.md` | W1–W7 work plan with gates |
| Sources audit | REPO `uvc-reference/SOURCES.md` | Upstream cross-check log (linux/video.h, spreadtrum_flash, barebox) |
| Anchor verifier | REPO `uvc-reference/tools/verify_anchors.py` | Re-verifies all anchors against your own dump |
| Python toolkit | REPO `toolkit/` | `it5031-camera` read-only USB identity watcher (`pip install`-able, tested) |

## 4. The runnable phone kit (binaries included)

| Artifact | Where | What it is |
|---|---|---|
| `load_webcam.sh` / `load_webcam.bat` | REPO `phone-kit/` | One command: phone in download mode → PC sees `1782:4D80` UVC webcam with test JPEG. **No flash write** |
| `linux/spd_dump` | REPO `phone-kit/linux/` | Boot ROM download-mode loader (Linux), from ilyakurdyukov/spreadtrum_flash 1.20260403 |
| `windows/spd_dump.exe` + `libusb-1.0.dll` | REPO `phone-kit/windows/` | Same loader for Windows |
| `nor_fdl1.bin`, `nor_fdl1-srcbuild.bin` | REPO `phone-kit/` | FDL1 stage (upstream release + source build) |
| `uvc_beacon.bin` | REPO `phone-kit/` + `uvc-reference/` | 9,616-byte ARM926 RAM payload that enumerates UVC and streams a real JPEG (SHA-256 `0d1af66e…`) |
| `CHECKSUMS.txt` | REPO `phone-kit/` | SHA-256 of every kit file |
| `BUILD-PROVENANCE.md` | REPO `phone-kit/` | Where each binary came from, hashes, build flags |
| `RAM-LOAD-RUNBOOK.md` | REPO `phone-kit/` | Step-by-step session procedure + recovery notes |
| `host_validate.sh` | REPO `phone-kit/` | PC-side sanity check of the kit (no phone needed) |
| `80-spd-mtk.rules` | REPO `phone-kit/` | udev rules so Linux can open the download-mode USB device |
| `verify_flash_backup.sh` | REPO `phone-kit/` | Guard script for the (future) flash path |
| Complete kit zip | RELEASE `it5031-phone-kit.zip` | The whole kit as one download |

## 5. The flashed webcam-mode firmware kit

| Artifact | Where | What it is |
|---|---|---|
| `fw_webcam.c` + linker + mk | REPO `fw-webcam/` | flash-resident payload: trigger, install engine (verify-then-patch), provider wrapper (UVC identity in the patched USB mode), EP3-IN MJPEG pump, probe/commit engine |
| `fw_payload.bin` | REPO `fw-webcam/` | built payload, 2,644 bytes XIP at `0x3AEBE4` |
| `build_flash_image.py` | REPO `tools/` | image builder: redirects one ps.bin call + places the payload in the erased run; enforces outside-edits = 0; self-test rebuilds the dump byte-exact |
| `FW-WEBCAM-MODE.md` | REPO `fw-webcam/` | complete architecture + W7 on-device items |
| `FLASH-RUNBOOK.md` | REPO `fw-webcam/` | flashing + validation ladder + rollback |
| `it5031-webcam-flash.bin` | built from your dump | the flashable image (2,550 bytes differ from stock, all inside two declared ranges) |

## 6. Release assets (GitHub release `v1.3`)

- `IT5031-USB-Webcam-Feasibility-Report.pdf` — the report
- `it5031-phone-kit.zip` — runnable kit
- `it5031-webcam-refcode.zip` — 49-file reference package
- `itel-it5031-usb-webcam.gitbundle` — full git history as a single file

## 7. PRIVATE — never publish these

| Artifact | Why |
|---|---|
| `it5031-first4m.bin`, `it5031-second-read.bin` | Raw 4 MiB flash dumps: contain **IMEI, NV data** and proprietary itel/Spreadtrum firmware |
| `itel5031-handoff-evidence.tar.gz` | Both dumps + extracted regions |
| `kern.bin` / `ps.bin` / `user.bin` / `rsrc.bin` decompressed images | Proprietary firmware code |
| Any dump produced by `verify_flash_backup.sh` | Same reason — keep on your own disk, never in a repo |

Everything else in this repository was written for this project and is
public-safe under the licenses in the README.
