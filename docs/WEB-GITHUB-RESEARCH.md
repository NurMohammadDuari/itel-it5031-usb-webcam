# Web/GitHub research update

## Repository compatibility

The public `maxmaster55/itel-weaver` project targets the **itel IT9220**, using a **Unisoc UMS9117 Cortex-A7**, 64 MB RAM, and Linux 6.12. It is not a firmware project for the IT5031/SC6531E found in this dump. Its documented Linux and driver work therefore cannot be copied directly to this phone.

Source: https://github.com/maxmaster55/itel-weaver

The project documentation says its confirmed device work is boot, LCD, keypad, and a Linux/WeaverOS environment on the IT9220. It does not provide a SC6531E UVC driver or a webcam implementation.

## REA capabilities and boundary

REA's current firmware documentation supports inspection/extraction and opening verified extracted native children with Ghidra. It explicitly treats proprietary/vendor firmware formats and decompression lineage as potentially partial. REA is an analysis tool; it does not invent missing USB device firmware.

Sources:

- https://github.com/morluto/rea
- https://github.com/morluto/rea/blob/main/docs/firmware-analysis.md
- https://github.com/morluto/rea/blob/main/docs/guides/firmware/firmware-analysis.md

## Important correction: legacy Spreadtrum PC Camera was real

The earlier conclusion that “no UVC descriptors means no PC Camera” was too
narrow. Public Spreadtrum-platform manuals document a real **PC Camera** mode
that enumerated as **SCI USB Camera** after installing the proprietary
`scicamd.inf` driver. Those manuals describe USB 1.1 and Windows 2000/XP
support, not modern class-compliant UVC. Therefore a vendor-specific camera
protocol is a valid investigation path even when standard UVC descriptors are
absent.

Sources:

- [LESIA Spreadtrum Platform Phone User Guide](https://manuals.plus/m/841bc4cc33607b2c3ef40c66621b2daebdd6eaff3e4667d1f09ad1e8905228c2)
- [Universe Spreadtrum user guide](https://fcc.report/FCC-ID/O55182619/4430395.pdf#page=37)

This proves that the generic MOCOR product framework once supported a
proprietary PC-camera mode. It does **not** prove that the IT5031 WDS055 build
contains the camera transport or that a menu-resource string can enable it.

## SC6531E hardware evidence

Public SC6531E material describes a Full-Speed USB 1.1 device controller and camera-related peripherals, but that only establishes hardware capability in principle. It does not establish that this phone's product firmware implements USB Video Class.

Public SC6531E feature-phone specifications commonly list USB-PC connectivity as Mass Storage, alongside a local video recorder—not as a UVC webcam.

Sources:

- https://pdfcoffee.com/sc6531e-spreadtrum-2-pdf-free.html
- https://gsmhosting.com/vbb/f296/anyone-spd-sc6531e-hands-2272964/

## Exact IT5031 evidence

Public firmware indexes list multiple IT5031 WDS055 stock builds, including
2023 and 2024 regional variants. They are useful comparison candidates, but
the pages do not expose verified source code or a documented PC-camera driver:

- [IT5031 stock firmware index](https://firmwarefile.com/itel-it5031/)
- [IT5031 firmware listing](https://firmwaredrive.com/folders/25978)
- [itel declaration identifying IT5031 WDS055/V03](https://www.itel-life.com/fileadmin/assets/img/support/EU_FILE/20231027/it5031__Declaration_of_conformity.pdf)

The local dump audit found `PC Camera`, `Please select USB application`, the
explicit rejection string `Current application doesn't allow to start PC
camera!`, camera capture internals, and USB service code. It found no validated
`scicamd` driver, no validated SCI-camera descriptor set, and no complete
standard UVC descriptor chain in the extracted regions.

## Result

The public GitHub projects reviewed do not provide an IT5031 webcam firmware:
`itel-weaver` targets the unrelated IT9220/UMS9117 platform, `rea` provides
analysis tooling, and `zoomver/Spreadtrum` provides SC6531E dumping/USB-loader
code rather than a PC-camera implementation. The remaining plausible path is
to compare this image with an exact IT5031 build known to expose the legacy SCI
camera mode, or recover the matching `scicamd.inf`/USB capture protocol from an
original support package. A menu-string or single-branch patch is not enough.

No modified firmware was generated because the dump does not yet establish a
complete camera transport, descriptor table, frame format, and safe packaging
boundary. Generating an image without those facts would be a brick-risk
artifact, not a working firmware.

One additional useful result is an old Spreadtrum camera-driver listing that
identifies the legacy camera hardware ID as `USB\\VID_1782&PID_4d04`:
[Spreadtrum SCI phone-camera driver listing](https://www.drvsky.com/driver/sci_usb_camera.htm).
The local dump contains `1782:4d00`-style downloader identifiers in code, but
no validated `1782:4d04` camera identifier. This is a strong discriminating
test for a live device: if the phone ever enumerates as `1782:4d04`, the
proprietary-camera route remains viable; if it only enumerates as charging,
U-Disk, or `1782:4d00` bootloader, installing the old camera driver cannot
create the missing phone-side function.

No modified firmware was generated or flashed.
