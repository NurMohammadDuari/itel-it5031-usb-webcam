# External UVC source checkouts

The requested repositories were cloned read-only under
`/media/mint/HDD2/itel-research/external/uvc-references/`:

| Project | Commit | Use in this work |
|---|---|---|
| `atomozero/haiku-uvc-webcam` | `6885e78d4927e928f9e9046506eb0c08d91f4882` | Host descriptor/control and MJPEG/YUY2 behavior |
| `INNO-MAKER/UVC-Camera-Software` | `2d759e622f79c1a20d3cfc468a31356223ad3ecd` | Host protocol/capture examples |
| `saki4510t/UVCCamera` | `c9399e63dfab4b6d260d8cbef92182abc6de0ee0` | Android host-side UVC/libusb capture |
| `libuvc/libuvc` | `7955bb1b28c95209d980d481ab02fd66a2234195` | Host UVC descriptor, control, and MJPEG frame validation |

These projects are not phone firmware. They cannot be linked into the
SC6531E image to create a USB device function. Their useful output is the
protocol contract that our small device-side implementation must satisfy:

1. publish a valid VC/VS UVC descriptor tree;
2. answer Probe/Commit controls on EP0;
3. configure a streaming endpoint;
4. emit UVC payload headers and camera frames;
5. validate enumeration and MJPEG frames with a host tool.

The IT5031 beacon implements only an experimental subset of these steps and
has not enumerated as UVC on the real phone.
