# FLASH-RUNBOOK.md — flashing the webcam-mode image (READ END TO END)

Target: flash `it5031-webcam-flash.bin` (built by
`tools/build_flash_image.py` from **your** full-backup dump) onto the
itel IT5031. This is the first FLASH WRITE of the whole project. Treat it
accordingly.

## 0. Preconditions (all mandatory, in this order)

1. **Full-flash backup verified.** You already have a full 4 MiB readback
   (the project started from two of them). Verify the backup you are
   about to flash FROM is complete:
   - 4,194,304 bytes exactly;
   - SHA-256 matches your earlier verified dumps
     (`14b843ec…` / `5d94b1d2…`) or a fresh verified readback
     (`phone-kit/verify_flash_backup.sh`).
2. **Recovery path observed once, before the first experiment.** Enter
   boot ROM download mode on purpose: battery out 10 s → hold boot key →
   USB in → PC sees `1782:4D00`. Do this with the STOCK phone. If you
   cannot enter it, stop — do not flash anything.
3. **Sacrificial device.** The first flash goes onto a unit whose loss is
   acceptable. Boot ROM download mode is flash-content-independent, so a
   broken USB function cannot brick the recovery path — but a bad write
   can still waste the phone. Never flash your daily unit first.
4. **The image is built from THIS phone's dump.** The NV/IMEI region is
   copied verbatim from the dump you pass to the builder — flashing an
   image built from another unit's dump would transplant its IMEI/NV.
   The builder output filename must be traceable to the dump.

## 1. Sanity-check the image (2 minutes, do not skip)

```sh
python3 tools/build_flash_image.py --dump <your-dump> \
    --payload fw-webcam/fw_payload.bin --symbols fw-webcam/fw_payload.nm \
    --out /tmp/recheck.bin --json /tmp/recheck.json
cmp /tmp/recheck.bin it5031-webcam-flash.bin && echo IDENTICAL
python3 - <<'EOF'
import json
d = json.load(open('/tmp/recheck.json'))
assert d["bytes_changed_outside_edits"] == 0
assert d["hook_bl"]["match"]
assert d["payload_gap"]["all_ff"]
print("IMAGE OK:", d["out_sha256"])
EOF
```

## 2. Flash (sacrificial device)

Use the same transport as the RAM-load kit (`phone-kit/`, `spd_dump`,
boot ROM download mode), now with a **full-image write + readback**:

1. Battery out 10 s → boot key held → USB in (`1782:4D00`).
2. `phone-kit/linux/spd_dump` (Linux) or `phone-kit/windows/spd_dump.exe`
   (Windows): load `nor_fdl1.bin` as FDL1 (see
   `phone-kit/RAM-LOAD-RUNBOOK.md` for the exact transport flags).
3. Write `it5031-webcam-flash.bin` over the full 4 MiB.
4. **Read back the full 4 MiB immediately** and compare SHA-256 against
   `it5031-webcam-flash-report.json` (`out_sha256`). If it differs —
   STOP, do not boot, re-write.

## 3. Post-flash validation ladder (W7 order)

| Step | Expectation | If it fails |
|---|---|---|
| V1: phone boots normally (no USB) | normal boot, calls, menu — the phone is a phone | unplug → battery out → recovery download mode → re-flash stock backup |
| V2: plug USB, pick **Charging** | stock Charging behavior (stock descriptors — mode word ≠ webcam) | note the stage value you observed; rebuild with correct `-DFW_MODE_VALUE` |
| V3: pick the webcam mode (default: U-Disk slot) | PC enumerates `1782:4D04` "IT5031 PC Camera" (`lsusb -v` shows IAD + VC/VS interfaces) | capture the stage word for the mode you picked and rebuild; re-flash |
| V4: `lsusb -v` descriptor audit | config descriptor = 161 bytes, VC + VS + EP3 IN bulk, strings correct | compare against `uvc-reference/host_test` traces |
| V5: probe/commit trace | host sends GET_CUR/SET_CUR; device stalls them (expected pre-W7) | this is the class-request wiring item — capture the trace, wire `fw_stream_bringup`, re-flash |
| V6: 10-minute unplug soak | phone fully normal afterwards, no reboot loops | full re-flash of stock backup; investigate before retrying |
| V7: payload-region integrity | read flash back, payload region byte-identical (see §4) | NV records grew into the payload — relocate per FW-WEBCAM-MODE.md §3.4 |

## 4. Payload-region integrity check

```sh
python3 - <<'EOF'
import hashlib
img  = open('it5031-webcam-flash.bin','rb').read()
back = open('readback-after-soak.bin','rb').read()
seg  = img[0x3AEBE4:0x3AEBE4+2644]          # payload bytes
print("payload intact:",
      hashlib.sha256(seg).hexdigest() ==
      hashlib.sha256(back[0x3AEBE4:0x3AEBE4+2644]).hexdigest())
EOF
```

## 5. Rollback (always possible)

Re-flash your verified stock backup (step 2 with the stock dump). Boot
ROM download mode does not depend on flash content, so the recovery
transport survives any bad image — the risk is wasted time, not a lost
transport.

## 6. Non-negotiable rules (unchanged from README §8)

1. Nothing flashes without the byte-exact builder report (outside-edits
   = 0).
2. First flash = sacrificial device, verified backup, recovery observed.
3. Full readback verify after every write.
4. The phone stays a phone: every validation step above runs with the
   option to return to 100 % stock.
