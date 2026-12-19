# FW-WEBCAM-MODE.md — the flashed webcam mode, end to end

This directory + `tools/build_flash_image.py` produce **the firmware image
that gives the IT5031 a webcam mode** (and keeps it a normal phone in every
other respect). This document is the complete map: what changes, what runs,
what is proven, and what must be confirmed on the device (W7).

## 1. What the flashed image changes

Exactly **two edit ranges** on a stock 4 MiB dump (enforced byte-for-byte
by the builder, which refuses to write anything else):

| # | Flash range | Stock content | Webcam-mode content |
|---|---|---|---|
| 1 | `0x00F96C-0x00F970` | `bl 0x2D11C` — the runtime CAPN entry reader's LZMA-decoder call | `bl 0x3AEBE4` — same call, via our trigger |
| 2 | `0x3AEBE4-0x3AF638` | erased NOR (all `0xFF`, verified) | `fw_payload.bin` (2,644 bytes, XIP) |

`0x3AEBE4-0x3AFC00` is the erased run between the sparse-record cluster at
`0x3AFC00` and the EQ-table region; the payload is linked to run **in place**
from the NOR mirror (the SC6531E memory-maps CS0 at `0x00000000` — the same
way `ps.bin` itself executes). No container header, no COLB/CAPN offset
table and no compressed stream is re-encoded: the kern/user/rsrc images,
the init region and the NV/IMEI blocks are copied byte-for-byte from *your*
dump. The builder's `--no-patch` self-test rebuilds the input exactly
(SHA-256 equality asserted).

**Why this hook point.** The CAPN entry reader (function ending at
`0xF974` in ps.bin, the single caller of the LZMA decoder `0x2D11C`) runs
when the RTOS reads resource entries — i.e. **after** kern/user/rsrc are
decompressed into RAM. Our trigger preserves the decoder ABI (`r0-r3`,
`r12`, `lr`), runs `fw_tick()` and tail-jumps to the original decoder, so
every read behaves exactly as shipped.

## 2. What the payload does

`fw-webcam/fw_webcam.c` (ARM926EJ-S, ARM state, `-Os`, 2,644 bytes):

1. **Install (once).** On the first trigger calls it verifies
   `kern 0x04015FE4 == 0xE92D4038` (the A7 provider anchor) and dispatch
   table entry `[2]` at `kern 0x0400E470 == 0x04015FE4` (the
   `T_COM_MAINHANDLER` ops table that the EP0 dispatcher uses), then
   rewrites **one word**: entry `[2]` → `fw_provider_entry`. Any mismatch
   arms the abort flag and the phone stays 100 % stock.
2. **Provider wrapper.** When the USB mode word (init RAM halfword
   `0x042CF18C` — the exact value the A8 probes compare) equals
   `fw_mode_value` (default `1`), the wrapper serves the **full UVC 1.1
   descriptor set** from flash constants (device 18 B with VID `0x1782` /
   PID `0x4D04`, the 161-byte video configuration, strings) through the
   **stock EP0 reply helper** `kern 0x4008770(r0=data, r1=len)` — the same
   helper the stock provider tail-calls, so the reply path is untouched
   firmware code. Every other mode tail-jumps to the untouched stock
   provider.
3. **State.** All mutable state lives in `.fwram` at `0x043BF800` (the end
   of the 64 KiB block the init table zeroes before any code runs). The
   whole state cell must read virgin-zero on first use or the payload
   disarms itself.
4. **Stream path (compiled, wired by `fw_stream_bringup()`).** The UVC 1.1
   probe/commit engine (`uvc_ctrl`), the EP3-IN bulk MJPEG pump
   (`uvc_stream`, FID/EOF/ZLP discipline), the SC6531E register HAL
   (base `0x20A00000`, anchor A12) and a 529-byte test JPEG. The pump kick
   runs on every trigger call; frames leave only while the host has
   committed.

## 3. What is proven vs what needs the device

**Proven statically (this repo, re-runnable):**

- the hook chain bytes (reader function bounds, single LZMA caller, bl
  encoding) — `analysis/scripts/`, `tools/build_flash_image.py` checks;
- the dispatch table layout and provider ABI (disassembly in the
  analysis findings; the provider tail `mov r1, r4; b 0x4008770` shows
  the reply contract our wrapper reuses);
- the payload compiles clean for ARM926EJ-S and its .fwram fits the zero
  block; the built image differs from the stock dump in exactly the two
  declared ranges (2,550 bytes), for **both** reference dumps;
- the UVC descriptor bytes (161 B config, 34-byte UVC 1.1 probe/commit)
  pass the host test suite (`uvc-reference/host_test`, ALL TESTS PASSED).

**W7 on-device items (in order, never skipped):**

1. **Mode-value confirmation.** Default `fw_mode_value = 1` assumes the
   stage word `1` is the U-Disk selection. Verify on device: boot stock,
   plug USB, select each mode, and compare enumeration identities; or
   trace the stage word. If the mapping differs, rebuild with
   `-DFW_MODE_VALUE=<n>` — a one-line change, re-flash.
2. **First flash on a sacrificial device only**, with a verified full
   readback backup (`phone-kit/verify_flash_backup.sh`) and the boot-ROM
   download-mode recovery path confirmed (battery-out 10 s → boot key →
   USB; `1782:4D00` is flash-content-independent, so recovery is always
   possible).
3. **Class-request wiring.** The MOCOR EP0 dispatcher routes class
   requests (UVC probe/commit) through paths that are *not* statically
   identifiable from the dump (its register map differs from usbio.c).
   With the descriptor layer flashed, the phone enumerates as a UVC
   camera; hosts will report the camera but cannot start the stream until
   this hook is wired. Trace the dispatcher on device (W7 step: EP0
   traffic capture with the payload installed), patch `fw_stream_bringup`
   + the class handler in, re-flash. The pump + engine code is already
   compiled into the payload for exactly this step.
4. **NV growth watch.** The payload occupies erased NOR that a "sparse
   record" cluster (`0x3AFC00`) might grow into. After a soak period,
   read the flash back and compare the payload region (the builder's
   SHA-256 of the payload makes this a 10-second check). If the region is
   touched, move `fw_link.ld` to the deeper erased run
   (`0x3AFD00-0x3AFFF8`, 760 B — too small) or the second-dump slack, and
   re-evaluate.

## 4. Build + flash procedure (short form)

```sh
# build the payload (arm-none-eabi gcc, see fw_payload.mk header)
cd fw-webcam && make -f fw_payload.mk

# build the flash image from YOUR full-backup dump
python3 tools/build_flash_image.py \
    --dump  it5031-first4m.bin \
    --payload fw-webcam/fw_payload.bin \
    --symbols fw-webcam/fw_payload.nm \
    --out   it5031-webcam-flash.bin \
    --json  it5031-webcam-flash-report.json

# verify the report: bytes_changed_outside_edits MUST be 0
```

Flashing uses the same transport as the RAM-load kit
(`phone-kit/`, `spd_dump` via boot ROM download mode `1782:4D00`), with
the full-image write + full readback verification. **Read
`FLASH-RUNBOOK.md` end-to-end before touching a device.** The pre-flash
backup, the sacrificial-device rule and the boot-ROM recovery check are
non-negotiable (README §8 safety rules).

## 5. Files

| File | What it is |
|---|---|
| `fw_webcam.c` | the payload (trigger, install engine, provider wrapper, pump, W7 stream path) |
| `fw_link.ld` | XIP link script: FLASH `0x003AEBE4`, `.fwram` `0x043BF800` |
| `fw_payload.mk` | build (arm-none-eabi, `-Os`, no stdlib) |
| `fw_payload.bin` | built payload (2,644 B, SHA-256 in the build report) |
| `fw_payload.nm` | symbol table consumed by `tools/build_flash_image.py` |
| `testframe_small.inc/.bin` | 529-byte 128×96 test JPEG (MJPEG frame) |
| `tools/build_flash_image.py` | the two-edit image builder + verifier |
