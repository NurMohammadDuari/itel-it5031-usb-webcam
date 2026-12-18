# itel it5031 firmware static-analysis report

## Scope and safety

This report covers the local dump only. No firmware was flashed, no phone storage was modified, and no hidden code was activated. The dump contains private device data; it must not be uploaded publicly.

Primary artifact:

- `dumps/it5031-first4m.bin`
- Size: 4,194,304 bytes
- SHA-256: `14b843ec08023f14c7c7041a7b78151d3b7ce422102077d5b5614e9e458449c7`

## Identified platform

Observed from the existing firmware parser output and static strings:

- Unisoc/Spreadtrum SC6531E family
- ARM little-endian Thumb code; REA's architecture scan found 10,505 Thumb prologue/return signatures across the dump
- Firmware marker: `MOCOR_W09.23_Debug`
- Platform string: `MOCOR_16A.Itel_W18.19.4_Debug`
- The dump contains a Spreadtrum boot block and a 4 MiB flash layout
- REA architecture Evidence ID: `ev_ae2e678a6ac2e2d40251b1a3dbfef7793d4a26c6e323f6ca5f175e095b22bfac`

The image is not a normal ELF or U-Boot image. It is a vendor firmware container with separate code/data/resource regions, so a single automatic disassembly of the whole file would be misleading.

## Extracted regions

The existing extraction produced these useful regions under `analysis/first4m/`:

- `init_04047000.bin`: 62,736 bytes; ARM Thumb code at load address `0x04047000`
- `init_042c9d10.bin`: 56,260 bytes; ARM Thumb code/data at load address `0x042c9d10`
- `init_40000000.bin`: 1,036 bytes
- `init_40002000.bin`: 44 bytes
- `ps.bin`: 655,756 bytes; ARM code/processor image
- `kern.bin`: 280,224 bytes; ARM/Thumb kernel image
- `user.bin`: 3,691,024 bytes; ARM/Thumb user image
- `rsrc.bin`: 857,492 bytes; resource strings and UI assets
- `fat_2900.img`: Spreadtrum FAT12 image

Kuna analysis discovered approximately 460 functions in `init_04047000.bin`, 4,461 in `ps.bin`, 738 in `kern.bin`, and 17,970 in `user.bin` using raw-image ARM/Thumb analysis. These counts are static discoveries, not proof that every candidate is reachable at runtime.

## Confirmed feature paths

The resource image contains real UI/resource text for:

- `PC Camera`
- `Please select USB application`
- `Udisk is on` / `Udisk is off`
- `USB Log`
- `Debug mode`
- `Video Recorder`
- `Camera test`
- `Switch Camera (0)`
- `Fore camera lens` / `Rear camera lens`
- `Capture`
- `Current application doesn't allow to start PC camera!`
- `Current application doesn't allow to start U disk!`
- `Camera switched off by the other`
- `Restore factory settings`
- `Password`, `Change password`, and phone-password prompts

The user image additionally contains implementation strings such as `DCAMERA Queue`, `T_DCAMERA`, `IMG_GET_FRAME_MUTEX`, `capture callback semaphore`, `VideoHandler`, `MOCOR_W09.23_Debug`, and the U-Disk source path `MS_MMI/source/mmi_app/app/udisk/c/mmi_sd.c`.

Ghidra cross-reference analysis of `user.bin` found:

- U-Disk string at raw offset `0x9ac4c`, referenced from function `FUN_0009a8f4`
- U-Disk string at raw offset `0x2ffad8`, referenced from function `FUN_002ffa1c`

Kuna decompilation of `sub_2ffa1c` shows extension/media selection, storage setup, file-name handling, and success/failure cleanup. This is a genuine storage/media code path, not only unused UI text.

## Hidden/service codes found in the dump

The firmware contains a dial-code table at raw user-image offset `0x363bf8`. The table labels include tests, phone information, serial information, network information, chip test, NV counting, and monkey test. Examples recovered from the table include:

- `#*8378#0#` — tests menu
- `*#87#`, `*#80#`, `*#*#90#*#*` — tests start entries
- `*#73#` — production information
- `*#88#` and `#*8378#4#` — phone information
- `####2222#` — serial entry
- `####1040#` — network information
- `#*8378#5#` — chip test
- `#*786646468#` — NV counting
- `#*8378#8#` — monkey test

These are static table entries. They are not guaranteed to work on every software variant, and test/NV/factory entries may alter calibration, erase settings, or expose personal identifiers. Do not enter them casually; test them only after a full verified backup and only if the goal is read-only information.

## PC-camera conclusion

The firmware includes a PC Camera USB application/resource path and camera capture internals, but it also includes the explicit resource string `Current application doesn't allow to start PC camera!`. Public Spreadtrum manuals additionally show that some MOCOR phones implemented PC Camera as a proprietary **SCI USB Camera** function using `scicamd.inf`, rather than standard UVC. Static evidence therefore supports:

1. The SC6531E platform firmware was built with a PC-camera mode in its generic product framework.
2. This particular itel build may disable or reject that mode at the UI/application policy layer.
3. The dump does not prove that the it5031 exposes either standard UVC or the older proprietary SCI camera interface over its normal charging/U-Disk USB connection.
4. Enabling it would require identifying and safely patching the correct policy/check and then having a tested flashing/restore path. That has not been attempted.

## Deeper gate check

The exact sentence `Current application doesn't allow to start PC camera!` is in `rsrc.bin` at offset `0x5f748` (decimal `390696`), not in `user.bin`. REA/Ghidra's raw analysis of `user.bin` therefore cannot use that text as a direct code xref; the UI obtains it through the vendor resource system. The nearby resource text also contains the parallel U-Disk denial sentence, so these two messages are generic application-policy messages rather than proof that the camera USB driver is present.

The processor image has only a short printable fragment containing `UVC` at offset `0x95f34`, surrounded by high-entropy bytes. It is not a validated USB Video Class descriptor or a decoded UVC implementation. The kernel image exposes USB VBUS/service task strings, but no validated UVC descriptor/class string or `scicamd`/`SCI USB Camera` implementation was found in the extracted blobs. This is consistent with a firmware build that includes a generic PC-camera menu/resource but does not ship a usable camera transport for this model; it is not proof against an undiscovered vendor-specific path in compressed or unextracted data.

Public manuals are important comparison evidence: the [LESIA Spreadtrum guide](https://manuals.plus/m/841bc4cc33607b2c3ef40c66621b2daebdd6eaff3e4667d1f09ad1e8905228c2) documents “SCI USB Camera” and `scicamd.inf`. That makes the next valid step a firmware comparison/protocol recovery, not replacing the PC Camera resource string.

Consequently, no byte patch is currently justified. A safe patch requires a code-level gate with a known address and original instruction bytes, plus verification that the USB stack has UVC descriptors/endpoints. Replacing the resource message would only hide the error and would not create a webcam interface. The local `userimg_image.py` patch builder also requires an exact partition image, exact original bytes, and a validated image layout before it will produce an image; the extracted `user.bin` is not by itself a flashable patched partition.

## Entropy and extraction limitations

REA measured whole-file entropy `7.7476`. High-entropy runs include offsets `0xB4000`–`0x2F0000` and `0x312000`–`0x3A8000`; entropy alone cannot distinguish compression from encryption. REA's Binwalk provider was not configured, so no Binwalk signature claim is made.

Ghidra's raw-image analysis produced expected out-of-slice flow warnings because the extracted user image references other memory regions. Those warnings limit exact control-flow/xref coverage; they do not invalidate the confirmed strings or the functions that decompiled cleanly.

## Current safe status

- Static analysis completed on the HDD dump.
- Ghidra project: `analysis/ghidra-user/`
- Kuna source/build: `/media/mint/HDD2/itel-research/kuna/`
- No phone write, flash, unlock, NV edit, or factory reset performed.

## REA targeted decompilation update

REA/Kuna targeted decompilation is documented in
`REA-USB-CAMERA-DECOMP.md`. The important result is that `sub_20ec88()` only
writes an internal state word, while `sub_2942a()` dispatches states 3 and 4
through storage/UI routines. The analyzed chain does not contain a camera
frame transport or USB camera endpoint setup. Forcing those states would not
create a webcam and is not a justified firmware patch.

