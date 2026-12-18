/* uvc_desc.h - UVC 1.1 descriptor set for the IT5031 webcam function. */
#ifndef UVC_DESC_H
#define UVC_DESC_H

#include "uvc.h"

/* Identity: VID 0x1782 (Spreadtrum) matches the platform's other USB
 * functions. PID MUST NOT collide with the shipped functions
 * (4D00 boot/FDL, 3D00 alt boot, 3D02 virtual COM, 4D01 U-Disk).
 * Default 0x4D80 is a placeholder; 0x4D04 is the legacy "SPRD camera"
 * PID known from Windows driver listings (drvsky: USB\VID_1782&PID_4D04)
 * and can be used if the old driver is preferred on Win7-era hosts.
 * Replace after checking which host driver should bind. */
#ifndef UVC_VID
#define UVC_VID 0x1782u
#endif
#ifndef UVC_PID
#define UVC_PID 0x4D80u
#endif

/* Endpoint choice: bulk IN on EP1 (physically the same endpoint the
 * U-Disk function uses as EP1 IN - modes are mutually exclusive, so no
 * conflict). Change to 0x83 (EP3 IN) if EP1 must stay reserved. */
#ifndef UVC_EP_ADDR
#define UVC_EP_ADDR 0x81u
#endif
#define UVC_EP_MPS  64u              /* full-speed bulk max packet */

/* String descriptor indices */
#define UVC_STR_LANGID   0
#define UVC_STR_MFR      1
#define UVC_STR_PRODUCT  2
#define UVC_STR_SERIAL   3
#define UVC_STR_FUNCTION 4

/* Terminal / unit IDs (referenced by descriptors and requests) */
#define UVC_TERM_CAMERA  1
#define UVC_UNIT_PROCESS 2
#define UVC_TERM_OUTPUT  3

/* BCD USB / UVC versions */
#define UVC_BCD_USB  0x0200u
#define UVC_BCD_UVC  0x0110u            /* Video Class 1.10 */

/* Clock frequency reported in the VC header (Hz, 32-bit) and echoed in
 * the probe/commit dwClockFrequency field. 48 MHz is the USB full-speed
 * convention used by the Linux UVC gadget and by commodity webcams. */
#define UVC_CLOCK_FREQ 48000000u

/* Format geometry (must match the MJPEG frame descriptor) */
#define UVC_FRAME_W 320u
#define UVC_FRAME_H 240u
#define UVC_FRAME_MAX_BUF (UVC_FRAME_W * UVC_FRAME_H * 2u) /* worst case */

/* Accessors - return pointer to little-endian descriptor bytes. */
const uint8_t *uvc_desc_device(size_t *len);        /* 18 bytes */
const uint8_t *uvc_desc_device_qualifier(size_t *len); /* 10 bytes */
const uint8_t *uvc_desc_configuration(size_t *len); /* 161 bytes */
const uint8_t *uvc_desc_string(uint8_t index, size_t *len); /* index 0..4 */

/* Negotiation facts the control engine and pump must agree on. */
const struct uvc_format_info *uvc_desc_format(void);

#endif /* UVC_DESC_H */
