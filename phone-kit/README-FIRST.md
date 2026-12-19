# README-FIRST - IT5031 webcam kit (RAM-load edition)

This kit makes your itel IT5031 show up on a PC as a **USB webcam**.
It does it **without writing anything to the phone's flash** - the webcam
payload is loaded into RAM through the phone's built-in download mode.

**What you get today:** plug in -> PC sees a webcam (test-pattern image) ->
unplug and power cycle -> the phone is your normal phone, 100% unchanged.

**What this is NOT yet:** a permanently flashed webcam mode, and the picture
is the built-in test JPEG, not the phone's camera yet. The camera-image and
permanent-firmware stages need the experiments in RAM-LOAD-RUNBOOK.md to pass
on your phone first (roadmap at the bottom). Nothing in this kit can brick
the phone, because flash is never touched.

---

## Contents

| File | What it is |
|---|---|
| `load_webcam.sh` / `load_webcam.bat` | the one-command loader (Linux / Windows) |
| `verify_flash_backup.sh` | optional first run: reads 4 MiB of flash back and checks the SHA-256 - proves the path, read-only |
| `nor_fdl1.bin` | USB loader stage for SC6531E - prebuilt upstream binary, community-tested (SHA `53a9c699...`) |
| `nor_fdl1-srcbuild.bin` | the same loader built here from source you can audit (`ilyakurdyukov/spreadtrum_flash` `custom_fdl/`, SHA `f4b8db81...`) - fallback |
| `uvc_beacon.bin` | the webcam payload - UVC 1.1 camera function, streams a test JPEG (SHA `0d1af66e...`, byte-reproducible) |
| `linux/spd_dump` | host loader tool, built from `ilyakurdyukov/spreadtrum_flash` |
| `windows/spd_dump.exe` + `windows/libusb-1.0.dll` | host loader for Windows 7+ (from the upstream release) |
| `host_validate.sh` | PC-side acceptance checks (Linux) |
| `RAM-LOAD-RUNBOOK.md` | full experiment runbook: triage table, fact-vs-assumption ledger, E2+ |
| `80-spd-mtk.rules` | Linux udev rule (one-time install) |

All checksums: `CHECKSUMS.txt`. Verify before first use:
`sha256sum -c CHECKSUMS.txt` (Linux) or `certutil -hashfile <file> SHA256` (Windows).

---

## Linux steps

1. One-time udev rule (lets the tool talk to the phone without sudo):
   ```
   sudo cp 80-spd-mtk.rules /etc/udev/rules.d/
   sudo udevadm control --reload-rules && sudo udevadm trigger
   ```
2. One-time: `chmod +x load_webcam.sh linux/spd_dump host_validate.sh`
   (install `libusb-1.0-0` if missing; `v4l2-ctl`/`ffmpeg` for the checks).
3. Recommended first: `./verify_flash_backup.sh`, then connect the phone as
   in step 4 - it must print **MATCH**. (If your phone's firmware was ever
   modified, the hash will differ - that is a stop sign, not an error.)
4. Run `./load_webcam.sh`. While it prints "Waiting for connection":
   - remove the battery, wait 10 s, put it back;
   - **hold the boot key** and plug in the USB cable while holding it.
     The key differs per model - try: center key, call key, `*`, `0`, `9`.
     A wrong key just boots the phone normally (try the next one).
5. The loader will connect, load, and then **lose the device** - that
   disconnect is the **success signal**. The PC now enumerates
   `1782:4D80` as a webcam.
6. Validate: `sh host_validate.sh` (checks lsusb, descriptor bytes,
   uvcvideo binding, and a 30-frame capture that decodes to a
   checkerboard test pattern), or just open any camera app / OBS.

## Windows steps

1. Keep `windows\spd_dump.exe` and `windows\libusb-1.0.dll` together
   (they are, in this kit).
2. Double-click `load_webcam.bat`, then connect the phone as in the
   Linux steps (battery out -> boot key held -> plug USB).
3. After the expected disconnect, open the Windows Camera app or OBS and
   pick "IT5031 PC Camera". If Windows shows the device but no image,
   try `ffmpeg -f dshow -vcodec mjpeg -i video="IT5031 PC Camera" out.mjpeg`.

## Back to a normal phone

Unplug, take the battery out for a few seconds, power on. The RAM payload
is gone; the phone boots its own firmware exactly as before. Nothing was
ever written to it.

---

## Roadmap: from this kit to the permanent webcam firmware

| Stage | What | Status |
|---|---|---|
| E0-lite (this kit) | read-back verification, load path proven | run it on your phone |
| E1 (this kit) | webcam enumeration + test-pattern stream from RAM | run it on your phone |
| W2-W4 | wire the phone's real camera pipeline (JPEG encoder) into the UVC stack, still RAM-loaded | code exists as reference, integration is the main engineering effort |
| W6 | firmware container writer (must round-trip the flash image byte-exact) | gate before anything flashable exists |
| Flash | permanent mode: phone stays a phone; "webcam" becomes a menu entry like U-Disk | only after E1/W2-W4/W6 pass, on a sacrificial device first, with a full backup |

Report every run (spd_dump output + what you saw) back into the project -
each result pins down the remaining assumptions listed in the runbook.
