# INTEGRATION.md - developer work plan (W1-W7)

Target: turn the IT5031 (SC6531E) into a UVC 1.1 webcam **without breaking
the phone**. Everything below was derived read-only from two verified
4 MiB flash dumps (`it5031-first4m.bin` SHA-256 `14b843ec...`,
`it5031-second-read.bin` `5d94b1d2...`, byte-identical below `0x3B0000`).
Anchor re-verification: `tools/verify_anchors.py` ->
`09_verify_anchors.json`, all core anchors TRUE on the decompressed images
(`kern.bin` @0x04000000, `init_042c9d10.mine.bin` @0x042C9D10, user/rsrc
CAPN images, ps.bin XIP@0).

## 0. Verified anchor table

| ID | Anchor | Meaning | Verified by |
|----|--------|---------|-------------|
| A1 | kern 0xF320 | USB service message table: ptr 0x042CF1BC + 9 msg IDs 0x404-0x40A, 0x40E, 0x40F, 0x411 | word dump |
| A2 | init 0x042CC71C | endpoint-name pointer table `ep0`..`ep9` (kernel RAM strings at 0x04044432+4n) | pointer walk |
| A3 | init 0x042CF1BC | USB service state block shared with `T_USBSERVICE_HANDLER` | word dump |
| A4 | init 0x042D1740-0x042D1828 | six runtime config slots; word[8]/word[9] = 0x04042E40 / 0x04042EB0 (composite MSC+vendor templates in kern); UTF-16 product string "…preadtrum_M…"; npx FDL strings | word dump |
| A5 | init 0x042D4930 | USB mode flags (zeroed in flash) | word dump |
| A6 | init 0x042CCFB8 (=file 0x32A8) | IMG mutex pool; user.bin holds the literal at 0x8B9C; accessor at user 0x8B7E | literal match |
| A7 | kern 0x04015FE4 | descriptor provider switch (ARM, `push {r3-r5,lr}` prologue), cases: device/config/string | disasm |
| A8 | kern 0x0400EB48/68/74 | mode probes reading the USB stage word (compare vs 0,1,3) | disasm |
| A9 | ps.bin 0x81024 | device descriptor PID **4D00** (boot/FDL identity) | byte parse |
| A10 | ps.bin 0x89D9C + configs 0x89D5C/0x89D7C | device descriptor PID **4D01** (U-Disk), two 32-byte configs | byte parse |
| A11 | user.bin 0x21A5EC / 0x119850 / 0x8BA0 | "capture callback semaphore" / "MJPG_ENC queue" / "IMG_GET_FRAME_MUTEX" | string match |
| A12 | 0x20A00000 | USB controller base (code refs at init VAs 0x042CAEF0/0x042CC612) | literal match |

Absence proof (why this is an implementation, not an unlock): 0 valid
interface class 0x0E chains, 0 CS_VIDEO subtypes, 0 bcdUVC, 0 YUY2/MJPEG
GUIDs outside recorder format tables, 0 iso endpoints, 0 bytes `82 17 04 4D`
in 4 MiB. The two raw `0x0E` byte hits (ps.bin 0x2BE40, rsrc.bin 0x9E772)
were examined and are coincidental non-USB data.

## 1. Work items

### W1 - descriptor set (this package does the authoring)
`uvc_desc.c` produces the complete 161-byte configuration. Integration =
extend the provider at **A7**:
- new device-descriptor mode (new PID) served by adding a probe return
  value next to **A8**'s stage checks;
- serve the video configuration through a runtime slot at **A4** and raise
  the provider's `0x37` (55-byte) length cap - the video config is 161
  bytes, so the cap is per-template and must be extended carefully;
- add string descriptors (LANGID, "Spreadtrum", "IT5031 PC Camera",
  serial, "PC Camera" - the last one reuses the existing rsrc text).

### W2 - EP0 class-request hook
No class-request handler exists today (verified absence). Hook
`uvc_control_request()` into the USB driver's setup dispatch inside the
init region image (driver base 0x042C9D10, state at **A3**). The hook
must run *after* the mode check so it only sees requests in webcam mode.

### W3 - endpoint claim
The controller exposes ep0..ep9 (**A2**). In the FDL/RAM context the
proven bulk IN path is **EP3 (0x83)** - fpdoom/barebox usbio.c actually
exercised EP3 IN + EP2 OUT on silicon; EP1's registers exist in the map
(0xc0-0xd4) but were never used there. The beacon therefore streams on
EP3 (`-DUVC_EP_ADDR=0x83u`); call `hal->ep_config(0x83, 64)` after mode
switch, before descriptor serving. Inside the MOCOR runtime (W5
integration) EP1 IN (the U-Disk function's endpoint) remains an option
once its register block is validated.

### W4 - frame pump
`uvc_stream.c` is the pump. Camera-side wiring:
1. **First query what the sensor actually delivers at runtime** - the
   declared 320x240 is our descriptor's assumption, and comparable devices
   of this class ship with unit-level hardware revisions (see
   RELATED-WORK.md lesson 2). Read the delivered frame geometry and the
   buffer handles from the runtime objects; enlarge the frame descriptor
   and `uvc_desc_format()` together if the encoder gives larger frames;
2. borrow the preview/capture buffer under the IMG mutex pool (**A6**,
   handles are runtime-created - read them at runtime, never hardcode);
3. wait on the capture callback semaphore (owner code near **A11**
   strings, CAPN entry 538);
4. run the hardware JPEG encode (wrapper module, CAPN entry 281,
   "encoder, using dsp to encoding"); MJPEG output shape already exists
   (recorder format table `wavf MJPG h263 mp4v`, CAPN entry 154);
5. hand the encoded frame to `uvc_stream_submit_frame()`; the release
   callback returns the buffer to the pool.
Timing discipline: single in-flight transfer per endpoint, frames dropped
(not queued) when busy - the pump implements both.

### W5 - mode plumbing
Add a webcam service message ID to the table at **A1** after verifying no
other module claims the value (0x408, 0x40B-0x40D, 0x410 are numeric gaps
but may be used elsewhere - grep the disassembly before choosing). Extend
the USB application selector: the "PC Camera" string already exists
(rsrc entry 187 @0xBB634; denial strings entry 95 @0x5F628) - the menu is
currently limited to Charging + U-Disk because the transport is absent,
NOT because the string is filtered by a flag you can flip.

### W6 - container rebuild (the gate; no flash before this passes)
Write a CAPN/DRPS/COLB writer that:
- re-emits modified entries with the Spreadtrum LZMA1 variant
  (props 0x5A = lc0/lp0/pb2, 16 MiB declared dict),
- reproduces the entry-offset table (COLB size - CAPN data size = 4 bytes
  per entry),
- recalculates any container CRCs present,
and validate it by **byte-exact round-trip** of both dumps: rebuild
without modifications, compare SHA-256 to the originals. The reader half
of this tooling exists in the analysis scripts (01-08); the writer does
not exist yet.

### W7 - validation ladder (in order, never skip)
0. **Confirm the recovery path before the first experiment** (checklist:
   battery-out boot-key entry into download mode observed once, FDL1 +
   `spd_dump` on the workspace, runbook read end-to-end). The comparable
   project in RELATED-WORK.md lost a unit because this step came last;
   here it comes first.
1. Host tests (`host_test/`) - done, all passing.
2. RAM-load the modified image through boot ROM download mode
   (`1782:4D00`, A9) with FDL1 + `spd_dump` on the HDD workspace
   (`/media/mint/HDD2/itel-research/spreadtrum_flash/`). No flash write.
3. Capture enumeration (`lsusb -v`, usbmon/Wireshark) on a Linux PC:
   expect IAD + VC/VS interfaces, probe/commit, then MJPEG packets on
   EP1 IN with FID/EOF toggling (compare against `host_test` traces).
4. Stream soak: 10+ minutes continuous at 15 fps, watch for frame merges
   (missing ZLP), mutex deadlocks with the camera task, encoder drops.
5. Flash only after 2-4 pass repeatedly, on a sacrificial device, with a
   verified full-flash readback backup and a documented recovery path
   (boot ROM download mode is flash-content-independent, so recovery is
   always possible).

### Fallback branch (decision point after E1/W4)
If the UVC frame pump proves too heavy for the RTOS timing or memory
budget, evaluate the **serial-peripheral pivot** before descriptor
alternatives: the firmware's existing `USB_Virtual Com` mode plus a small
host application. The comparable MT6261 project (RELATED-WORK.md) is an
existence proof that this transport works on sibling silicon with a cheap
C#-serial host app.

## 2. Unverified items that MUST be confirmed on silicon

- The SC6531E UDC register map is now SOURCED from fpdoom/barebox
  `usbio.c` (SOURCES.md items 7-8) - silicon-proven in the FDL handoff
  context (base 0x90000000 there; MOCOR runtime uses 0x20A00000, A12).
  Still unknown and exercised by E1: the EP0 STALL bit, the EP0
  status-stage interrupt bits, and whether this shell maps the
  controller to 0x90000000 in the FDL context.
- EP0 max packet size: descriptors say 64; usbio.c programs 8 and its
  descriptors declare 64, suggesting the EP0 MPS field is not enforced
  on this UDC. The HAL programs 64 to match our descriptor; confirm
  during E1.
- Exact LZMA/CAPN writer parameters and CRC/CHECKSUM placement (W6).
- Whether any of the numeric-gap message IDs are already claimed (W5).
- Camera preview resolution the sensor pipeline actually delivers at
  runtime (descriptor declares 320x240; enlarge frame descriptor +
  `uvc_desc_format()` together if the encoder gives larger frames).

## 3. Effort sketch

| Item | Size | Risk |
|------|------|------|
| W1 descriptors | done (code) | low - byte-validated |
| W2 EP0 hook | small | medium - driver dispatch must be located in disasm |
| W3 EP claim | small | low |
| W4 pump + camera glue | medium | highest - RTOS timing, mutex ownership |
| W5 mode plumbing | small | medium - ID collision check |
| W6 container writer | medium | high - correctness gate, must round-trip |
| W7 validation | medium | on-hardware iterations |
