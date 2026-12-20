# Phone-kit binary provenance

The runnable kit ships as binaries (it5031-phone-kit/ + it5031-phone-kit.zip
in the handoff download set). Binaries are not committed to this repo; build
or fetch them exactly as follows.

| File | Provenance | SHA-256 |
|---|---|---|
| `uvc-reference/ram_load/uvc_beacon.bin` | built from `uvc-reference/` via `make -f ram_load/beacon.mk` (gcc-arm-none-eabi 14.2.rel1); byte-reproducible | `16aedf917746b8b78fa929031bdfcf6f9708ed0ca0fb7cf65e775f6dafdf584c` |
| `nor_fdl1.bin` (default) | upstream release 1.20260403 of ilyakurdyukov/spreadtrum_flash (community-tested on SC6531E) | `53a9c699d16b55413907d08b9c9a66899717b29c70b90113c22e2846970e29b1` |
| `nor_fdl1-srcbuild.bin` | built from the same repo's `custom_fdl/` (CHIP=1, arm-none-eabi 14.2, `-I` shim for the missing newlib `string.h`; its `usbio.c` is the register-map source this project's HAL was written from) | `f4b8db81c8087494be76cbb64d21b96f2013d838d92cedd92f0d1be4b7b5d52d` |
| `linux/spd_dump` | built from ilyakurdyukov/spreadtrum_flash master (single-file C, libusb-1.0) | `0bbcf8de70cbc2b4acc7d1759700ecc710456ac78f7640a731070c45cbe6a92c` |
| `windows/spd_dump.exe` + `libusb-1.0.dll` | upstream release 1.20260403 (`spd_dump64.zip`, zip SHA-256 `402ce5b3b06681947655f804fa009990922d2905302b65b9905c00f2ffda056b`) | exe `54cdfc833003728f459db5c611f7d47c610384be45f4fea7ff7042bd67683c34` |

Loader scripts in this directory are byte-identical to the kit copies
(`CHECKSUMS.txt` in the kit manifest covers the whole binary set).
