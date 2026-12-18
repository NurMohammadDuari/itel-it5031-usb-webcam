# RELATED-WORK.md - a comparable project: Servo A50 Pro (MT6261) as a GTA V peripheral

**Fact basis:** this file summarizes a third-party project that the IT5031 project
owner supplied to the handoff chain as a video analysis + full timestamped
transcript (December 2026): the YouTube channel **Monkey Builds**, video
"monkey builds a gta phone", covering a **Servo A50 Pro** flip phone turned into
a real-time controller and display mirror for Trevor's in-game phone in
*Grand Theft Auto V*. Every fact cited below comes from that supplied analysis;
nothing has been independently re-verified (no unit, no dump). It is treated as
**prior art / workflow reference**, not as evidence about our device.

## 1. Why this project matters to the IT5031 plan

It is the closest public analogue we have: a **same-class budget 2G feature
phone** (~GBP 20 device, single-core ~260 MHz MediaTek **MT6261**, **4 MB RAM /
4 MB storage**, Nucleus PLUS / MAUI) whose stock firmware was reverse-engineered
and extended with **custom C firmware and a PC-side host application**. The
IT5031 is the Spreadtrum twin of that product category (SC6531E, MOCOR 16A,
same memory class). The project demonstrates end-to-end that the workflow our
handoff prescribes - identify chip, dump before touching anything, analyze in
Ghidra, write the missing transport, ship a host-side validator - is practical
on this hardware class.

### Platform comparison

| | Servo A50 Pro (Monkey Builds) | itel IT5031 (this project) |
|---|---|---|
| SoC | MediaTek MT6261, single-core 260 MHz | Spreadtrum SC6531E (ARM926EJ-S class) |
| Memory | 4 MB RAM / 4 MB flash | same class (4 MiB flash dump verified) |
| OS | Nucleus PLUS / MAUI | MOCOR 16A (`MOCOR_16A.Itel_W18.19.4_Debug`) |
| Display | 300x240 LCD, GC9307 **or** GC9309 controller depending on unit | not the focus of our analysis |
| Goal | phone as USB-serial peripheral for a game mod | phone as **USB UVC webcam** |
| Transport used | vendor **virtual COM** (AT-style serial, `COM8`) | vendor COM exists; UVC **must be built** (our verdict) |
| Firmware approach | **full flash replacement** (custom firmware written from scratch) | **read-only until gates pass**; RAM-load first (our constraint) |

### Workflow mapping (their step -> our analogue)

| Monkey Builds step | IT5031 handoff analogue | Status here |
|---|---|---|
| AT-command probe over USB COM confirms MT6261 (`identify.py`) | boot ROM download mode `1782:4D00` + `spd_dump`/FDL1 identifies the platform | entry point verified (anchor A9) |
| Public dumper (Ilya Kurdyukov `mtk_dump.c`) ported to Python for a **backup** | `spd_dump` FDL read-back; two verified 4 MiB dumps, SHA-256 recorded | done |
| Ghidra on the dump (found the GC9309 controller swap) | Ghidra + scripts 01-09 on the SC6531E images | done |
| Custom firmware written from scratch in C | UVC 1.1 reference package (`uvc/`, `hal/`, `board/`) - not flashed, RAM-load kit provided | code + beacon built |
| PC side in C# (`Script Hook V .NET`, `System.IO.Ports.SerialPort`) | PC-side validator `host_validate.sh` (lsusb, uvcvideo bind, 30-frame decode) | scripted |
| Bricked an earlier unit experimenting on the boot screen **without a backup** | safety rules: backup first, sacrificial device, boot-ROM path is flash-content-independent | enforced in INTEGRATION.md W7 |

## 2. What transfers (lessons adopted into the plan)

1. **Backup discipline is not optional.** The video's most concrete cautionary
   tale: an earlier unit was lost to a boot-screen experiment with no backup.
   Our W7 ladder already mandates full-flash read-back backups and
   sacrificial-device-first; this project is the demonstration of what the
   first mistake costs. Note the asymmetry in our favor: our recovery path
   (boot ROM download mode, `1782:4D00`) is flash-content-independent, and the
   RAM-load runbook documents it **before** the first experiment - which is the
   ordering the video learned the hard way.
2. **Hardware revisions bite.** Two units of the *same model bought weeks
   apart* had different LCD controllers (GC9307, 3 wires / 1 data line vs
   GC9309, 4 wires / 2 data lines); only a runtime panel-ID query
   (`00 93 09`) exposed it. Direct consequence adopted for the IT5031 camera
   path: **never hardcode what the hardware reports** - read the sensor's
   actual preview resolution and the IMG mutex handles at runtime (already an
   open item in INTEGRATION.md section 2), and treat any single-unit
   observation as one data point.
3. **Start from silicon-proven public code.** The video reuses a public
   MT6261 dumper instead of writing one; this package's SC6531E UDC register
   layer is likewise sourced from fpdoom/barebox `usbio.c` (see SOURCES.md).
   For any remaining unknown (EP0 STALL bit, status-stage IRQ bits), keep
   searching public Spreadtrum/FDL code before experimenting on the device.
4. **The host side is a real deliverable.** The video ships a PC application
   (C# serial) as a first-class component; our equivalent is `host_validate.sh`
   plus usbmon captures. Budget effort for it.
5. **AI-assisted porting is normal practice here.** The video is explicit
   about using AI to port C to Python and for boilerplate/UI. The handoff
   materials are structured for exactly that: verified anchors, sizes, and
   runbooks in machine-checkable form (`tools/verify_anchors.py`,
   `09_verify_anchors.json`).

## 3. What does NOT transfer (guardrails)

- **Transport:** the video uses vendor **serial COM**, not USB video. It is
  therefore *not* evidence that UVC works on this class of device - it
  confirms only that vendor-COM peripherals work. Our core finding stands:
  the IT5031 firmware contains zero video-class USB code, so the webcam
  transport must be built (this package). Conversely, if the UVC frame pump
  ever proves too heavy for the RTOS timing budget (W4 risk), the video is an
  existence proof that the **fallback pivot - "IT5031 as a serial PC
  peripheral" using the firmware's existing `USB_Virtual Com` mode - is
  viable on sibling silicon** with a cheap host app.
- **Flash replacement:** Monkey Builds replaces the entire firmware in flash.
  That is outside this project's read-only constraint and outside the W7
  gate ordering. Do not copy that step; our CAPN container writer (W6) does
  not exist yet and nothing here is flashable.
- **Display work:** their LCD driver saga (GC9307 vs GC9309) is specific to
  their panel; the lesson (runtime ID queries, expect unit variance)
  transfers, the code does not.
- **Scale of claim:** all facts here derive from one supplied video analysis;
  the video itself announces plans to open-source ("one big commit"). If the
  repository appears, re-verify the cited details against the actual code
  before promoting any statement in this file from "reported" to "verified".

## 4. Resulting amendments to INTEGRATION.md

- **W4:** add a first step - query the camera pipeline's delivered frame
  geometry at runtime before submitting frames; do not assume the declared
  320x240 (unit/revision variance, lesson 2).
- **W7:** keep "document the recovery path before the first experiment" as an
  explicit checklist item (lesson 1); the RAM-LOAD-RUNBOOK.md already
  satisfies it - verify it at each revision.
- **New fallback branch (post-W7 decision point):** if E1/W4 fails on silicon
  and the cause is the frame pump's timing or memory budget, evaluate the
  serial-peripheral pivot (existing `USB_Virtual Com` mode + a small host
  app, pattern per lesson 4) before sinking more time into descriptor
  alternatives.

*Sources: Monkey Builds, "monkey builds a gta phone" (Servo A50 Pro / GTA V,
YouTube, December 2026) - video analysis and transcript supplied by the IT5031
project owner; all details as reported there, no independent verification.*
