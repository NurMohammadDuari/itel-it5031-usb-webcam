/* uvc_desc.c - UVC 1.1 descriptor set (full-speed, bulk IN streaming).
 *
 * Layout follows linux/include/uapi/linux/usb/video.h size macros, which
 * mirror the USB Video Class 1.1 spec:
 *   VC header                UVC_DT_HEADER_SIZE(n)          = 12 + n   -> 14
 *   Camera terminal          UVC_DT_CAMERA_TERMINAL_SIZE(3) = 15 + 3   -> 18
 *   Processing unit          UVC_DT_PROCESSING_UNIT_SIZE(2) = 10 + 2   -> 12
 *   Output terminal          UVC_DT_OUTPUT_TERMINAL_SIZE               -> 9
 *   VS input header          UVC_DT_INPUT_HEADER_SIZE(1,3)  = 13 + 3   -> 16
 *   VS format MJPEG          UVC_DT_FORMAT_MJPEG_SIZE                  -> 11
 *   VS frame MJPEG(1)        UVC_DT_FRAME_MJPEG_SIZE(1)     = 26 + 4   -> 30
 *   Standard endpoint        7
 *
 * Configuration total: 9 + 8(IAD) + 9 + 14 + 18 + 12 + 9
 *                    + 9 + 16 + 11 + 30 + 9 + 7 = 161 bytes.
 */
#include "uvc_desc.h"
#include <string.h>

/* 18 bytes: idVendor/idProduct little-endian. */
static const uint8_t dev_desc[18] = {
    0x12,       /* bLength */
    0x01,       /* bDescriptorType: DEVICE */
    0x00, 0x02, /* bcdUSB 2.00 */
    0xEF,       /* bDeviceClass: Misc (IAD composite) */
    0x02,       /* bDeviceSubClass: common */
    0x01,       /* bDeviceProtocol: IAD */
    0x40,       /* bMaxPacketSize0: 64 (verify controller EP0 support) */
    (uint8_t)(UVC_VID & 0xFF), (uint8_t)(UVC_VID >> 8),
    (uint8_t)(UVC_PID & 0xFF), (uint8_t)(UVC_PID >> 8),
    0x00, 0x01, /* bcdDevice 1.00 */
    UVC_STR_MFR, UVC_STR_PRODUCT, UVC_STR_SERIAL,
    0x01        /* bNumConfigurations */
};

/* 10 bytes: FS-only device; host may still ask for the qualifier. */
static const uint8_t dev_qual[10] = {
    0x0A, 0x06, 0x00, 0x02, 0xEF, 0x02, 0x01, 0x40, 0x01, 0x00
};

/* Class-specific VC descriptors: header + camera IT + PU + OT = 53. */
#define VC_CS_TOTAL  (14 + 18 + 12 + 9)
/* Class-specific VS descriptors: input header + format + frame = 57. */
#define VS_CS_TOTAL  (16 + 11 + 30)
/* wTotalLength for the whole configuration. */
#define CFG_TOTAL    (9 + 8 + 9 + VC_CS_TOTAL + 9 + VS_CS_TOTAL + 9 + 7)

/* wIndex of the VS interface (bInterfaceNumber) - interface 1. */
#define VS_INTF_NUM  0x01

static const uint8_t cfg_desc[CFG_TOTAL] = {
    /* ---- Configuration descriptor (9) ---- */
    0x09, 0x02,
    (uint8_t)(CFG_TOTAL & 0xFF), (uint8_t)(CFG_TOTAL >> 8),
    0x02,       /* bNumInterfaces: VC + VS */
    0x01,       /* bConfigurationValue */
    0x00,       /* iConfiguration */
    0x80,       /* bmAttributes: bus powered */
    0xFA,       /* bMaxPower: 500 mA (phone charges from VBUS) */

    /* ---- IAD (8): binds VC+VS as one video function ---- */
    0x08, 0x0B, 0x00, 0x02,
    0x0E, 0x03, 0x00,       /* class VIDEO, subclass Collection, proto 0 */
    UVC_STR_FUNCTION,

    /* ---- VC interface, alt 0 (9) ---- */
    0x09, 0x04, 0x00, 0x00, 0x00, 0x0E, 0x01, 0x00, 0x00,

    /* ---- VC header (14 = UVC_DT_HEADER_SIZE(2)) ---- */
    0x0E, 0x24, 0x01,
    (uint8_t)(UVC_BCD_UVC & 0xFF), (uint8_t)(UVC_BCD_UVC >> 8),
    (uint8_t)(VC_CS_TOTAL & 0xFF), (uint8_t)(VC_CS_TOTAL >> 8),
    (uint8_t)(UVC_CLOCK_FREQ & 0xFF), (uint8_t)((UVC_CLOCK_FREQ >> 8) & 0xFF),
    (uint8_t)((UVC_CLOCK_FREQ >> 16) & 0xFF), (uint8_t)(UVC_CLOCK_FREQ >> 24),
    0x02,                   /* bInCollection */
    0x00, 0x01,             /* baInterfaceNr: VC=0, VS=1 */

    /* ---- Camera input terminal (18 = 15 + bControlSize 3) ---- */
    0x12, 0x24, 0x02,
    UVC_TERM_CAMERA,
    0x01, 0x02,             /* wTerminalType ITT_CAMERA */
    0x00,                   /* bAssocTerminal */
    0x00,                   /* iTerminal */
    0x00, 0x00,             /* wObjectiveFocalLengthMin */
    0x00, 0x00,             /* wObjectiveFocalLengthMax */
    0x00, 0x00,             /* wOcularFocalLength */
    0x03,                   /* bControlSize */
    0x00, 0x00, 0x00,       /* bmControls: none (keep simple) */

    /* ---- Processing unit (12 = 10 + bControlSize 2) ---- */
    0x0C, 0x24, 0x05,
    UVC_UNIT_PROCESS,
    UVC_TERM_CAMERA,        /* bSourceID */
    0x00, 0x00,             /* wMaxMultiplier */
    0x02,                   /* bControlSize */
    0x00, 0x00,             /* bmControls: none */
    0x00,                   /* iProcessing */
    0x00,                   /* bmVideoStandards */

    /* ---- Output terminal (9): streaming sink ---- */
    0x09, 0x24, 0x03,
    UVC_TERM_OUTPUT,
    0x00, 0x01,             /* wTerminalType TT_STREAMING */
    0x00,                   /* bAssocTerminal */
    UVC_UNIT_PROCESS,       /* bSourceID */
    0x00,                   /* iTerminal */

    /* ---- VS interface, alt 0: zero-bandwidth (9) ---- */
    0x09, 0x04, VS_INTF_NUM, 0x00, 0x00, 0x0E, 0x02, 0x00, 0x00,

    /* ---- VS input header (16 = 13 + 1 format * 3 control bytes) ---- */
    0x10, 0x24, 0x01,
    0x01,                   /* bNumFormats */
    (uint8_t)(VS_CS_TOTAL & 0xFF), (uint8_t)(VS_CS_TOTAL >> 8),
    UVC_EP_ADDR,            /* bEndpointAddress */
    0x00,                   /* bmInfo: no dynamic frame rate cap */
    UVC_TERM_OUTPUT,        /* bTerminalLink */
    0x00,                   /* bStillCaptureMethod: none */
    0x00,                   /* bTriggerSupport */
    0x00,                   /* bTriggerUsage */
    0x03,                   /* bControlSize */
    0x00, 0x00, 0x00,       /* bmaControls[1][3] */

    /* ---- VS format MJPEG (11) ---- */
    0x0B, 0x24, 0x06,
    0x01,                   /* bFormatIndex */
    0x01,                   /* bNumFrameDescriptors */
    0x00,                   /* bmFlags: fixed-size samples off */
    0x01,                   /* bDefaultFrameIndex */
    0x00, 0x00,             /* bAspectRatioX/Y */
    0x00,                   /* bmInterlaceFlags */
    0x00,                   /* bCopyProtect */

    /* ---- VS frame MJPEG, 1 discrete interval (30 = 26 + 4) ---- */
    0x1E, 0x24, 0x07,
    0x01,                   /* bFrameIndex */
    0x01,                   /* bmCapabilities: dynamic interval */
    (uint8_t)(UVC_FRAME_W & 0xFF), (uint8_t)(UVC_FRAME_W >> 8),
    (uint8_t)(UVC_FRAME_H & 0xFF), (uint8_t)(UVC_FRAME_H >> 8),
    0x00, 0x28, 0x23, 0x00, /* dwMinBitRate  2 304 000 bit/s (288 KB/s) */
    0x80, 0x8D, 0x5B, 0x00, /* dwMaxBitRate  6 000 000 bit/s */
    (uint8_t)(UVC_FRAME_MAX_BUF & 0xFF),
    (uint8_t)((UVC_FRAME_MAX_BUF >> 8) & 0xFF),
    (uint8_t)((UVC_FRAME_MAX_BUF >> 16) & 0xFF),
    (uint8_t)(UVC_FRAME_MAX_BUF >> 24),
    0x2A, 0x2C, 0x0A, 0x00, /* dwDefaultFrameInterval 666 666 (15 fps) */
    0x01,                   /* bFrameIntervalType: 1 discrete */
    0x2A, 0x2C, 0x0A, 0x00, /* dwFrameInterval[0] 666 666 (15 fps) */

    /* ---- VS interface, alt 1: streaming (9) ---- */
    0x09, 0x04, VS_INTF_NUM, 0x01, 0x01, 0x0E, 0x02, 0x00, 0x00,

    /* ---- Standard bulk IN endpoint (7) ---- */
    0x07, 0x05, UVC_EP_ADDR, 0x02,
    (uint8_t)(UVC_EP_MPS & 0xFF), (uint8_t)(UVC_EP_MPS >> 8),
    0x00                    /* bInterval: ignored for bulk */
};

/* String index 0: LANGID 0x0409 (English US). */
static const uint8_t str_langid[4] = { 0x04, 0x03, 0x09, 0x04 };

/* UTF-16LE strings, length = 2 + 2*chars. */
static const uint8_t str_mfr[] = {
    0x16, 0x03, 'S',0, 'p',0, 'r',0, 'e',0, 'a',0, 'd',0, 't',0, 'r',0, 'u',0, 'm',0
};
static const uint8_t str_product[] = {
    0x22, 0x03, 'I',0, 'T',0, '5',0, '0',0, '3',0, '1',0, ' ',0,
                'P',0, 'C',0, ' ',0, 'C',0, 'a',0, 'm',0, 'e',0, 'r',0, 'a',0
};
static const uint8_t str_serial[] = {
    0x1A, 0x03, '0',0, '0',0, '0',0, '0',0, '0',0, '0',0, '0',0,
                '0',0, '0',0, '0',0, '0',0, '0',0
};
static const uint8_t str_function[] = {
    0x14, 0x03, 'P',0, 'C',0, ' ',0, 'C',0, 'a',0, 'm',0, 'e',0, 'r',0, 'a',0
};

static const struct uvc_format_info fmt_info = {
    .format_index = 1,
    .frame_index = 1,
    .width = UVC_FRAME_W,
    .height = UVC_FRAME_H,
    .frame_buffer_size = UVC_FRAME_MAX_BUF,
    .intervals = { 666666u },          /* 15 fps; extend list + descriptor */
    .interval_count = 1,
};

const uint8_t *uvc_desc_device(size_t *len) {
    if (len) *len = sizeof(dev_desc);
    return dev_desc;
}

const uint8_t *uvc_desc_device_qualifier(size_t *len) {
    if (len) *len = sizeof(dev_qual);
    return dev_qual;
}

const uint8_t *uvc_desc_configuration(size_t *len) {
    if (len) *len = sizeof(cfg_desc);
    return cfg_desc;
}

const uint8_t *uvc_desc_string(uint8_t index, size_t *len) {
    switch (index) {
    case 0: if (len) *len = sizeof(str_langid); return str_langid;
    case UVC_STR_MFR:      if (len) *len = sizeof(str_mfr);      return str_mfr;
    case UVC_STR_PRODUCT:  if (len) *len = sizeof(str_product);  return str_product;
    case UVC_STR_SERIAL:   if (len) *len = sizeof(str_serial);   return str_serial;
    case UVC_STR_FUNCTION: if (len) *len = sizeof(str_function); return str_function;
    default: return NULL;
    }
}

const struct uvc_format_info *uvc_desc_format(void) { return &fmt_info; }
