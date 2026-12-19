# SC653x Windows driver analysis

Source archive:

`/home/mint/Downloads/SC6530 , 6531 , 6610 new usb winXp,7 (32bits) tested driver.zip`

Local extracted copy:

`/media/mint/HDD2/itel-research/drivers/SC653x-win32-fayyaz-ali/`

Archive SHA-256:

`9a8162242836d1aa99c77dbcb84adda2fb43c8eea910e0cc1be98fbb8a1237e3`

## What it supports

- `USB\VID_1782&PID_4D00`: Spreadtrum boot/download COM enumerator;
- older SCI modem, VCOM, diagnostic, and Android USB identities;
- 32-bit Windows XP/7 driver binaries (`Sci*.sys`, `sprd_*.sys`, DPInst).

## What it does not provide

- no USB Video Class (`0x0E`) driver;
- no camera frame transport;
- no firmware patch or hidden webcam switch;
- no Linux driver requirement for this project.

The driver can help a Windows XP/7 32-bit machine recognize the phone's
`1782:4D00` boot identity, but it cannot make the phone enumerate as a webcam.
On this Linux PC, `libusb`/`spd_dump` is the relevant path and the device is
already visible as `1782:4D00`.

## Safety

The old Windows kernel binaries are retained locally for reference only. They
are not installed on this Linux system and are not copied into the public
GitHub repository. The upstream `spreadtrum_flash` project documents the same
`1782:4D00` boot identity and Linux/libusb workflow.
