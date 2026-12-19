# RAM-LOAD-RUNBOOK.md - IT5031 experiments without flash writes

Target: itel IT5031 (Spreadtrum SC6531E, `MOCOR_16A.Itel_W18.19.4_Debug`).
Every experiment in this runbook runs code from **RAM only** through the
boot ROM download mode. **No command here writes, erases or repartitions
flash.** The `write_part` / `erase_part` / `repartition` commands of
`spd_dump` are explicitly out of scope for this phase (W6 gate in
INTEGRATION.md must pass first, and only on a sacrificial device).

Everything below is either (a) verified against the firmware dumps via
anchors A1-A12 (INTEGRATION.md, re-verify with `tools/verify_anchors.py`),
or (b) verified against the upstream tool documentation, or (c) marked
ASSUMPTION - confirm before relying on it.

## 1. What you need

| Item | Where | Status |
|---|---|---|
| Linux PC with `lsusb`, `v4l2-ctl`, `ffmpeg`, `tshark` | PC | standard packages |
| `spd_dump` binary | build from `ilyakurdyukov/spreadtrum_flash`, or the release binary | upstream tool, command list verified |
| `uvc_beacon.bin` (prebuilt) | package root of `it5031-webcam-refcode` (9,616 bytes, SHA-256 `0d1af66e...`) | built with gcc-arm-none-eabi 14.2 (ARM926EJ-S); rebuild with `make -f ram_load/beacon.mk` |
| `nor_fdl1.bin` (SC6531E FDL1) | HDD workspace `/media/mint/HDD2/itel-research/spreadtrum_flash/` | already proven working on this phone during the 4 MiB dumps |
| second-stage FDL image (`nor_fdl.bin` / FDL2 from the original firmware pack) | same workspace | needed only for E0 |

## 2. Ground rules (from the handoff chain)

1. Full-flash readback backup exists for the 4 MiB region
   (`it5031-first4m.bin`, SHA-256 `14b843ec...`; second read
   `it5031-second-read.bin`, `5d94b1d2...`, byte-identical below
   `0x3B0000`). Keep both immutable.
2. First execution of any new USB code is a RAM load. Never a flash write.
3. A broken USB function cannot brick the boot ROM path: the boot ROM
   download mode is **flash-content-independent** (verified upstream and
   consistent with the boot-chain audit), so recovery is always
   unplug-battery, hold boot key, re-enter download mode.
4. Test on a sacrificial device first. The dump contains private device
   data (IMEI, NV) - keep dump files out of any distributed image.

## 3. Enter download mode and talk to the phone

### 3.1 Getting the phone into boot ROM download mode (verified upstream)

1. Remove the battery, wait 3-10 s, put it back. SC6531E devices **can
   boot from USB without a battery**.
2. Hold the phone's **boot key** while it starts. The key varies per model
   (center key, call key, `*`, `0`, `9`, or two-key combos) - ASSUMPTION:
   find it by trying while watching `lsusb`; a wrong key just boots the
   normal firmware (`1782:4D01` U-Disk only after choosing it on screen).
3. On the PC, the phone appears as **`1782:4d00` for a short window**
   (check `dmesg -w` / `journalctl -f`), then drops off the bus into
   charging mode. You must start `spd_dump` inside that window.

Cross-check with the firmware: the boot/FDL identity `1782:4D00` is the
device descriptor baked into the firmware's own boot stage (anchor A9,
`ps.bin 0x81024`, PID bytes `4D00`) - the same identity the upstream tool
expects. The U-Disk identity `1782:4D01` (anchor A10) is what you see
when the phone boots normally instead.

### 3.2 One-time PC setup (verified upstream)

```
# /etc/udev/rules.d/80-spd-mtk.rules
SUBSYSTEMS=="usb", ATTRS{idVendor}=="1782", ATTRS{idProduct}=="4d00", MODE="0666", TAG+="uaccess"
```
then `sudo udevadm control --reload-rules && sudo udevadm trigger`.

### 3.3 The load primitive (verified upstream)

`spd_dump`'s `fdl <file> <address>` command loads an image into phone RAM
at `<address>` **and executes it there**. That is the entire RAM-run
mechanism: FDL1 itself is just such an image. SC6531E load address
verified upstream: **FDL1 -> 0x40004000**. The second stage in the
upstream SC6531E example loads at **0x14000000** - the slot the original
firmware's FDL2 occupies. Our experiments load *our payload* into that
same slot, replacing FDL2 in RAM only.

Documented commands used in this runbook (upstream README):
`fdl`, `read_flash`, `read_part`, `partition_list`, `keep_charge`,
`blk_size`, `power_off`, `disable_transcode`.
NOT used here: `write_part`, `erase_part`, `repartition`.

## 4. Experiment ladder

### E0 - Recon round-trip (known-good, do first)

Proves the load path with the firmware's own FDL2 before any custom code:

```sh
./spd_dump \
  fdl nor_fdl1.bin 0x40004000 \
  fdl nor_fdl.bin 0x14000000 \
  partition_list parts.xml \
  blk_size 0x1000 \
  read_flash 0x80000003 0 0x400000 e0_flash.bin \
  power_off
```

Acceptance:
- `partition_list` succeeds and matches the flash layout seen in the
  analysis;
- `e0_flash.bin` SHA-256 equals `14b843ec...` (the verified dump) -
  byte-exact round trip, read-only.

### E1 - UVC beacon (first run of new code, still no flash write)

The local `spd_dump` build also provides `ram_exec <image> <address>`. It
uploads a standalone RAM payload and sends `EXEC_DATA` without waiting for the
FDL2 version/ACK response. This is required for the beacon, which is not an
FDL2 image. Use `load_beacon_e1.sh`; do not pass the beacon to normal `fdl`.

The beacon binary already exists in the package (`uvc_beacon.bin`, built
for the SC6531E ARM926EJ-S; rebuild with `make -f ram_load/beacon.mk`)
so no cross-compiler setup is required for the first try.

Key facts behind the code (see SOURCES.md):

- The UDC register map is **sourced from fpdoom/barebox `usbio.c`** - USB
  device code that ran on SC6531E silicon in exactly this context (loaded
  into RAM through the same FDL chain, without flash writes).
- In that context the controller sits at bus window **0x90000000**; the
  MOCOR runtime firmware uses 0x20A00000 (anchor A12). The beacon uses
  0x90000000 - confirm with the usbmon capture during E1.
- The streaming endpoint is **EP3 IN (0x83)** - the bulk path usbio.c
  actually exercised (EP2 is its OUT twin; EP1 registers exist in the map
  but were never used there).

Load and run:

```sh
./spd_dump \
  fdl nor_fdl1.bin 0x40004000 \
  fdl uvc_beacon.bin 0x14000000
```

`spd_dump` will lose the device the moment the beacon re-initializes the
USB controller with its own descriptors - **that disconnect is the
expected success signal**, not an error.

Then, on the PC:

```sh
sh ram_load/host_validate.sh
```

Acceptance (all four):
1. `lsusb` shows `1782:4d80`;
2. `lsusb -v` shows `bcdUVC 1.10`, VC+VS interfaces class `0x0E`,
   endpoint `0x83` bulk IN;
3. `uvcvideo` binds (`dmesg`), `/dev/video0` appears;
4. 30-frame capture decodes to the checkerboard test pattern.

Success proves, on real silicon: the UDC register map in the FDL bus
window, the 161-byte descriptor set, the 34-byte probe/commit
negotiation, and MJPEG bulk packetization incl. ZLP - all with zero flash
writes. Remaining unknowns the experiment also settles: the EP0
status-stage bits and the STALL register bit (the two places usbio.c
could not show), and the interrupt-controller gate address.

### E2+ - Real firmware integration

Continue with INTEGRATION.md: W2/W3/W4/W5 inside the real firmware image,
W6 container writer gate, W7 soak test - still via RAM loads first; flash
only after the whole ladder passes repeatedly on a sacrificial device.

## 5. Failure triage

| Symptom | First checks |
|---|---|
| Phone never shows `1782:4d00` | wrong/missed boot key; battery fully out 10 s; watch `dmesg -w`; try without battery |
| `spd_dump` exits before `fdl` completes | the `1782:4d00` window closed - retry, faster; try `--wait` option; check udev rule |
| Beacon loaded, but no enumeration at all | usbmon capture around the load; first suspect the bus-window base (try 0x90000000 vs 0x20A00000), then the interrupt-gate address (rebuild with `SC6531E_IRQ_GATE=0`), then endpoint config order - all one-line changes; re-run (RAM, so zero risk) |
| Enumerates but descriptors look wrong | diff `lsusb -v` bytes against `host_test/test_descriptors` expectations |
| Enumerates, no frames | usbmon: is there a COMMIT (34 B) from the host? does the beacon answer GET_CUR? any STALLs? |
| Frames but host decode errors | capture `cap.mjpeg`, inspect payload headers (12 B, FID/EOF), check ZLP placement |

## 6. Records

Log every run: `spd_dump` output, `dmesg`, `lsusb -v` dump, usbmon pcap,
and the beacon binary's SHA-256. Label files E0/E1 + date. The anchors
(A1-A12) can be re-verified any time with `tools/verify_anchors.py`
against the immutable dumps.

## 7. Fact vs assumption ledger (runbook-specific)

| Claim | Status |
|---|---|
| Boot ROM mode identity `1782:4d00`, brief appearance then charging | FACT (upstream docs) + consistent with A9 |
| SC6531E FDL1 load address `0x40004000`, FDL2 slot `0x14000000` | FACT (upstream docs) |
| `fdl` loads to RAM and executes (no flash) | FACT (upstream docs; FDL1 usage proves the mechanism) |
| SC6531E can boot from USB without battery | FACT (upstream docs) |
| SC6531E UDC register file (offsets, FIFO windows, enable bits) | FACT in the FDL context - sourced from fpdoom/barebox `usbio.c`, silicon-proven; STALL bit and EP0 status-stage bits still UNKNOWN |
| USB controller base `0x90000000` in the FDL context | FACT for fpdoom/barebox phones; ASSUMPTION for this shell until E1's usbmon confirms (MOCOR runtime window is 0x20A00000, A12) |
| Interrupt-controller gate `0x80001004` bit 5 | FACT for fpdoom/barebox phones; ASSUMPTION here (bypass flag `SC6531E_IRQ_GATE=0` exists) |
| Boot key for this specific shell | ASSUMPTION - find by trying |
| Second-stage FDL file name for this phone (`nor_fdl.bin` vs pack variant) | ASSUMPTION - confirm against the firmware pack on the HDD |
| Beacon USB identity `1782:4D80` conflict-free | FACT for the dump (no 4D80 anywhere in 4 MiB, verified absence sweep) + new-host-driver rule |
| `read_flash 0x80000003` = the 4 MiB firmware region on this NOR part | FACT (upstream example) + E0 SHA round-trip confirms |
