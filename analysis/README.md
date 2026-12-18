# Analysis pipeline (read-only, re-runnable)

Everything here ran against the verified 4 MiB dumps of the itel IT5031 and
can be re-run against your own dump. No script writes to the device or
modifies the dump.

## Scripts (run order)

| # | Script | Purpose |
|---|---|---|
| 01 | `01_verify_dump.py` | Hash + sanity-check the 4 MiB dump |
| 02 | `02_unpack_regions.c` | Extract the LZMA/CAPN-compressed firmware regions (kern/ps/user/rsrc/init) |
| 03 | `03_region_map.py` | Map decompressed regions to load addresses |
| 04 | `04_usb_uvc_sweep.py` | **The UVC-absence proof**: sweep all regions for class 0x0E chains, UVC GUIDs, iso endpoints, PID `1782:4D04` bytes |
| 05 | `05_usb_service_analysis.py` | Disassemble the kern USB service around 0xF320; resolve the message table |
| 06 | `06_camera_path_trace.py` | Trace the camera capture path (DCAMERA / MJPG_ENC / IMG mutex) in user.bin |
| 07 | `07_generate_report.py` | Build the final feasibility report PDF |
| 08 | `08_merge_report.py` | Merge cover + body into the final PDF |
| 09 | `09_verify_anchors.py` | Re-verify anchors A1–A12 (kern 0xF320 table, init endpoint registry, config slots, ps.bin PIDs, user.bin camera strings) |

## Findings (machine-readable results)

- `01_verify_dump.json` — dump hash + region verification
- `03_region_map.json` — region → address map
- `04_usb_uvc_sweep.json` — full descriptor/GUID/endpoint sweep results
- `05_usb_service_analysis.json` + `05_console.log` — USB service disassembly
- `06_camera_path_trace.json` — camera pipeline trace
- `09_verify_anchors.json` — anchor verification booleans

## Manifests

`manifests/` holds the per-entry decompression manifests (offsets, sizes,
LZMA props, output hashes) for the rsrc and user CAPN containers — metadata
only, no firmware content.
