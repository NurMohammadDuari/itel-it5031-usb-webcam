# UVC source comparison for IT5031

These projects were reviewed as references. They are mostly host-side UVC
software; none supplies the missing SC6531E device firmware by itself.

| Source | Role | Useful to this project | Not useful for |
|---|---|---|---|
| `atomozero/haiku-uvc-webcam` | Haiku host UVC driver | MJPEG/YUY2 format and control ideas | Phone USB-device firmware |
| `webcamtests.com/drivers/uvc` | Host driver/download listing | Confirms ordinary UVC host drivers | Making a non-UVC phone enumerate |
| Linux `uvc_driver.c` | Linux host UVC driver | Descriptor parsing, controls, streaming expectations | SC6531E device-side USB controller |
| `INNO-MAKER/UVC-Camera-Software` | Host/application examples | Cross-platform capture/testing patterns | Phone firmware |
| `saki4510t/UVCCamera` | Android host library | UVC capture and libusb integration | Creating UVC descriptors in the phone |
| `libuvc/libuvc` | Cross-platform UVC host library | Host validation once `/dev/video0` exists | Device-side UVC implementation |

## Engineering conclusion

These sources validate the host side of the protocol: the phone must expose a
USB Video Class interface, video-streaming descriptors, control requests, and a
bulk/isochronous video endpoint before Linux, Haiku, libuvc, or browser tests
can use it. They do not turn the IT5031 into a webcam. The remaining work is
inside the SC6531E RAM/firmware payload: USB controller initialization, UVC
descriptor publication, Probe/Commit handling, camera-frame acquisition, and
MJPEG packetization.

The IT5031 beacon currently implements only an experimental subset and failed
to enumerate as UVC on the first RAM test. The host projects should be used
after enumeration for descriptor and frame validation, not as firmware patches.
