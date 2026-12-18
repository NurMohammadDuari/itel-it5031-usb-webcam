# itel it5031 firmware reverse-engineering handoff

Prepared for the next developer. This is a static-analysis handoff; nothing here has been flashed to the phone.

## Objective

Determine whether the itel it5031 keypad phone can expose its camera as a USB webcam, and if possible develop a reversible firmware change.

## Main evidence

- Firmware dump: `dumps/it5031-first4m.bin`
- Size: 4,194,304 bytes
- SHA-256: `14b843ec08023f14c7c7041a7b78151d3b7ce422102077d5b5614e9e458449c7`
- Platform: Spreadtrum/Unisoc SC6531E
- Code: ARM little-endian Thumb
- Firmware markers: `MOCOR_W09.23_Debug`, `MOCOR_16A.Itel_W18.19.4_Debug`

## Extracted files

`analysis/first4m/` contains the extracted code and resource regions:

- `user.bin` — user image, 3,691,024 bytes
- `kern.bin` — kernel image, 280,224 bytes
- `ps.bin` — processor image, 655,756 bytes
- `rsrc.bin` — resource/UI image, 857,492 bytes
- `init_04047000.bin`, `init_042c9d10.bin` — initialized ARM regions
- `fat_2900.img` — Spreadtrum FAT12 image
- `scan.txt`, `unpack.txt`, `scan_user.txt`, `extract_data.txt` — parser output
- `REA-ANALYSIS-REPORT.md` — current analysis report

## Current conclusion

The firmware contains generic resources for `PC Camera`, `Udisk`, `USB Log`, camera capture, and debug mode. However, the message `Current application doesn't allow to start PC camera!` is stored in `rsrc.bin`, not directly in executable code. No validated USB Video Class descriptor, UVC endpoint, or complete UVC implementation was found in the extracted kernel/processor images.

Therefore, changing the error message or flipping one guessed branch would not create a webcam. The likely limitation is that this product build exposes charging/U-Disk only and does not include the required UVC USB function.

## Confirmed static code facts

- Ghidra analyzed `user.bin` as ARM:LE:32:v7.
- Kuna discovered about 17,970 Thumb functions in `user.bin`.
- Ghidra found U-Disk references in `user.bin` at raw offsets `0x9ac4c` and `0x2ffad8`.
- Kuna decompiled the U-Disk/media routine beginning at `user.bin` offset `0x2ffa1c`.
- The user image contains camera internals including `DCAMERA Queue`, `T_DCAMERA`, `IMG_GET_FRAME_MUTEX`, capture callbacks, and `VideoHandler`.
- The kernel contains USB VBUS/service task strings, but this is not evidence of UVC support.

## Hidden engineering entries

The firmware has a static dial-code table at `user.bin` offset `0x363bf8`, including test, production-info, serial, network-info, chip-test, NV-counting, and monkey-test entries. Treat these as dangerous: some may alter calibration, expose identifiers, or erase settings. Do not test them on the phone without a verified full backup and a documented restore path.

## Tooling already installed

- Ghidra: `/media/mint/HDD2/itel-research/tools/ghidra/ghidra_12.2_PUBLIC`
- JDK 25: `/media/mint/HDD2/itel-research/tools/jdk25`
- JADX MCP JAR: `/media/mint/HDD2/itel-research/tools/jadx/jadx-headless-mcp-0.8.0-all.jar`
- Kuna source: `/media/mint/HDD2/itel-research/kuna`
- Kuna executable: `/media/mint/HDD2/itel-research/kuna/decompiler/target/release/kuna`
- itel-weaver source: `/media/mint/HDD2/itel-research/itel-weaver`
- REA report: `analysis/first4m/REA-ANALYSIS-REPORT.md`

## Safe next steps for the developer

1. Obtain a second complete dump from the same phone and compare hashes/regions.
2. Capture USB descriptors while the phone is in every available USB mode. A real webcam mode must enumerate a USB Video Class interface, not only mass storage.
3. Parse the Spreadtrum resource table to map the PC-camera denial string to its resource ID.
4. Trace the UI/resource call into the user image and identify whether it checks a product feature flag, USB mode, camera state, or unsupported application policy.
5. Independently inspect USB descriptors and endpoint tables in kernel/processor code.
6. Only after identifying a real code gate, create a patch plan containing exact original bytes, replacement bytes, address mapping, checksum rules, and a tested restore procedure.
7. Never flash the phone from this handoff. Test any modified image in emulation or against a sacrificial device only after the original full dump is verified.

## Important limitations

- The extracted dump contains private device data elsewhere in the research directory. Do not publish `scan_data.txt`, `extract_data.txt`, or raw NV/SMS/IMEI material.
- Ghidra warnings about flow into missing memory are expected for extracted raw regions and limit complete control-flow coverage.
- Static strings are evidence of compiled resources, not proof that a feature is reachable on this exact hardware.
- No patch has been generated, and no phone write/flash/unlock/factory reset has been performed.
