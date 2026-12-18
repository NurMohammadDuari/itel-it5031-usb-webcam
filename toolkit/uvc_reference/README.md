# UVC reference layer

This is new portable C reference code for the missing USB Video Class layer.
It is not a flashable IT5031 patch. The `uvc_hal` callbacks must be connected
to a real SC6531E USB device controller, and the camera capture code must supply
valid MJPEG frames. The descriptor values must be validated against the actual
controller and host enumeration.

Before any firmware integration, a developer must identify the SC6531E USB
register/ISR ABI, endpoint memory model, frame-buffer ownership, and the exact
CAPN image packaging/checksum rules. Until then, this code is a porting
reference only and must not be flashed.

`sc6531e_usb_hal.c` fills in the documented SC6531E endpoint-register layer
using the public `fpdoom`/Spreadtrum USB implementation as a reference. It is
still incomplete: EP0 control replies, interrupt integration, cache/DMA rules,
and the camera frame source must be ported and tested on an IT5031-compatible
board before this can be considered executable firmware.

`camera_source.h` is the remaining stock-camera boundary. A developer must
connect its callbacks to the recovered `DCAMERA`/`VideoHandler` frame callback;
the adapter intentionally does not guess camera MMIO or sensor registers.
