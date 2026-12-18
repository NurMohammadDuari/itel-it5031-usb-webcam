/* uvc.h - shared types and constants for the IT5031 UVC reference layer.
 *
 * Reference implementation for the itel IT5031 (Spreadtrum SC6531E,
 * MOCOR_16A.Itel_W18.19.4_Debug). NOT flashable firmware. See README.md.
 *
 * Descriptor layouts follow the USB Video Class 1.1 specification as
 * codified in linux/include/uapi/linux/usb/video.h (UVC_DT_* size macros).
 * Streaming uses UVC 1.1 probe/commit controls with a 34-byte payload
 * (26-byte UVC 1.0 legacy inputs are also accepted; see uvc_ctrl.c).
 * Sources cross-checked against upstream, see SOURCES.md.
 */
#ifndef UVC_H
#define UVC_H

#include <stdint.h>
#include <stddef.h>

/* ---------------------------------------------------------------- status */
#define UVC_OK            0
#define UVC_ERR_PARAM    (-1)
#define UVC_ERR_BUSY     (-2)
#define UVC_ERR_STALL    (-3)   /* request must be STALLed */
#define UVC_ERR_NO_FRAME (-4)
#define UVC_ERR_IO       (-5)

/* ------------------------------------------------- USB setup (host->dev) */
typedef struct uvc_setup {
    uint8_t  bmRequestType;
    uint8_t  bRequest;
    uint16_t wValue;
    uint16_t wIndex;
    uint16_t wLength;
} uvc_setup_t;

/* ------------------------------------------- UVC class request codes 1.1 */
#define UVC_SET_CUR  0x01
#define UVC_GET_CUR  0x81
#define UVC_GET_MIN  0x82
#define UVC_GET_MAX  0x83
#define UVC_GET_RES  0x84
#define UVC_GET_LEN  0x85
#define UVC_GET_INFO 0x86
#define UVC_GET_DEF  0x87

#define UVC_VC_VIDEO_POWER_MODE      0x01
#define UVC_VC_REQUEST_ERROR_CODE    0x02
#define UVC_VS_PROBE_CONTROL         0x01
#define UVC_VS_COMMIT_CONTROL        0x02

/* ------------------------------------------------ payload header (2.4.3) */
#define UVC_STREAM_EOH  (1u << 7)
#define UVC_STREAM_ERR  (1u << 6)
#define UVC_STREAM_STI  (1u << 5)
#define UVC_STREAM_RES  (1u << 4)
#define UVC_STREAM_SCR  (1u << 3)
#define UVC_STREAM_PTS  (1u << 2)
#define UVC_STREAM_EOF  (1u << 1)
#define UVC_STREAM_FID  (1u << 0)

/* Payload header size: 12 bytes is the safe bulk-cam default (FID/EOF
 * only, PTS/SCR bits clear). A 2-byte header is also legal per 2.4.3.3;
 * switch with UVC_PAYLOAD_HDR_LEN if HAL byte budget is tight. */
#ifndef UVC_PAYLOAD_HDR_LEN
#define UVC_PAYLOAD_HDR_LEN 12u
#endif

/* ------------------------------------------------- probe/commit control */
/* UVC 1.1 streaming control, wire length 34 bytes (spec 4.3.1.1, byte
 * layout as implemented by linux/drivers/media/usb/uvc/uvc_video.c: a
 * device that declares bcdUVC >= 0x0110 is negotiated with 34-byte
 * probe/commit controls; 26 bytes is the UVC 1.0 wire length and is
 * still accepted as a legacy input). Field map (byte offsets):
 *   bmHint(0-1) bFormatIndex(2) bFrameIndex(3) dwFrameInterval(4-7)
 *   wKeyFrameRate(8-9) wPFrameRate(10-11) wCompQuality(12-13)
 *   wCompWindowSize(14-15) wDelay(16-17)
 *   dwMaxVideoFrameSize(18-21) dwMaxPayloadTransferSize(22-25)
 *   dwClockFrequency(26-29) bmFramingInfo(30) bPreferedVersion(31)
 *   bMinVersion(32) bMaxVersion(33) */
#define UVC_STREAMING_CONTROL_LEN        34u  /* UVC 1.1 wire length */
#define UVC_STREAMING_CONTROL_LEN_LEGACY 26u  /* UVC 1.0 wire length */

typedef struct uvc_streaming_control {
    uint16_t bmHint;
    uint8_t  bFormatIndex;
    uint8_t  bFrameIndex;
    uint32_t dwFrameInterval;          /* 100 ns units */
    uint16_t wKeyFrameRate;
    uint16_t wPFrameRate;
    uint16_t wCompQuality;
    uint16_t wCompWindowSize;
    uint16_t wDelay;
    uint32_t dwMaxVideoFrameSize;
    uint32_t dwMaxPayloadTransferSize;
    uint32_t dwClockFrequency;         /* same value as the VC header */
    uint8_t  bmFramingInfo;            /* 0: no dynamic rate changes */
    uint8_t  bPreferedVersion;
    uint8_t  bMinVersion;
    uint8_t  bMaxVersion;
} __attribute__((packed)) uvc_streaming_control_t;

/* ------------------------------------------------------------ descriptor */
typedef struct uvc_format_info {
    uint8_t  format_index;             /* 1-based, matches descriptors */
    uint8_t  frame_index;              /* 1-based */
    uint16_t width;
    uint16_t height;
    uint32_t frame_buffer_size;        /* dwMaxVideoFrameSize we report */
    uint32_t intervals[4];             /* 100 ns units, discrete list */
    uint8_t  interval_count;
} uvc_format_info_t;

#endif /* UVC_H */
