# ITEL IT5031 PC-CAMERA FIRMWARE HANDOFF

## Goal

Investigate whether the itel IT5031 keypad phone can expose its built-in camera
over USB as a PC camera, preferably through the legacy Spreadtrum SCI camera
path or a standard UVC function.

## Device and evidence

- Model: itel IT5031, WDS055 family
- SoC: Spreadtrum/Unisoc SC6531E family
- USB boot identity: `1782:4d00`
- USB U-Disk identity: `1782:4d01`, Mass Storage/SCSI/Bulk-Only
- Expected legacy SCI camera identity from public driver research: `1782:4d04`
- Existing dump: `/media/mint/HDD2/itel-research/dumps/it5031-first4m.bin`
- Second read: `/media/mint/HDD2/itel-research/dumps/it5031-second-read.bin`

## Important result

The phone currently offers only Charging and U-Disk in its USB selector. The
U-Disk descriptor is Mass Storage class 0x08, subclass 0x06, protocol 0x50.
Neither the normal phone connection nor the firmware code analysis has shown a
camera USB endpoint.

The two 4 MiB reads differ only in the tail data area. Bytes `0x000000–0x3affff`
are identical; changes are localized from `0x3b0000` onward. The executable
regions used in the USB/camera investigation are therefore stable.

## Firmware evidence

`rsrc.bin` contains:

- `PC Camera`
- `Please select USB application`
- `Current application doesn't allow to start PC camera!`
- `Udisk is on` / `Udisk is off`
- `USB Log`

`user.bin` contains:

- `VideoHandler`
- `DCAMERA Queue`
- `T_DCAMERA`
- `IMG_GET_FRAME_MUTEX`
- `capture callback semaphore`

REA/Kuna decompilation found:

- `sub_20ec88(a0)` only writes an internal state word.
- `sub_2942a()` dispatches internal states 3 and 4 into storage/UI/state code.
- The analyzed chain does not contain a camera frame transport or USB-video
  endpoint setup.
- `kern.bin` exposes USB VBUS/service task strings and an external handler table.
- `ps.bin` has no defined `UVC` string inventory.

## Public research

Some older Spreadtrum/MOCOR phones did support a proprietary PC Camera mode
using `SCI USB Camera` and `scicamd.inf`, rather than modern UVC. Relevant
references:

- https://manuals.plus/m/841bc4cc33607b2c3ef40c66621b2daebdd6eaff3e4667d1f09ad1e8905228c2
- https://www.drvsky.com/driver/sci_usb_camera.htm
- https://github.com/ilyakurdyukov/fpdoom/blob/main/usbio.c
- https://github.com/ilyakurdyukov/spreadtrum_flash
- https://www.cajunbot.com/wiki/images/8/85/USB_Video_Class_1.1.pdf

## Code already produced

`it5031-camera-toolkit/` contains:

- USB identity/descriptor probe
- USB reconnect watcher
- Firmware string/PID audit
- UVC reference descriptors and Probe/Commit handling
- SC6531E USB register/FIFO HAL based on public source
- EP0 setup-packet polling and descriptor replies
- MJPEG payload packetization
- Camera-source adapter for the unrecovered DCAMERA frame callback

The reference code compiles with GCC, but it is not a flashable firmware image.

## What remains

1. Recover the actual IT5031 camera frame callback and buffer format.
2. Verify whether the product build contains the legacy SCI camera transport.
3. Complete UVC SET_CUR data-stage handling and USB reset/configuration handling.
4. Integrate the USB HAL into the actual MOCOR task/interrupt ABI.
5. Rebuild the vendor container with correct compression, checksums, and layout.
6. Validate in RAM or on a sacrificial board before considering any flash.

Do not patch only the `PC Camera` resource or force state 3/4. That does not
create a USB camera transport.

## Safety

Do not flash, erase, write NV data, or modify the original dump. The raw dump
contains private device/NV data and should not be uploaded publicly without
redaction. The current device has not been flashed or modified.
