/* uvc_ctrl.c - EP0 class-request engine (UVC 1.1, control length 34;
 *             legacy 26-byte UVC 1.0 inputs are also accepted).
 *
 * Handles:
 *   - standard GET_DESCRIPTOR (device / config / qualifier / strings)
 *   - VS probe + commit (SET_CUR/GET_CUR/GET_MIN/MAX/RES/DEF/LEN/INFO)
 *   - VC power mode + request error code
 * Everything else is STALLed.
 */
#include "uvc_ctrl.h"
#include "uvc_desc.h"
#include <string.h>

#define USB_REQ_RCPT_IFACE   0x01u
#define USB_TYPE_CLASS       0x20u   /* bmRequestType & 0x60 == 0x20 */
#define USB_DIR_OUT          0x00u
#define USB_DIR_IN           0x80u

#define SETUP(bm, req) ((bm) == (req))
#define IS_CLASS_IFACE(bm) (((bm) & 0x7C) == 0x20 && ((bm) & 0x03) == 0x01)

static uint8_t get_info_byte(int settable) {
    /* bit0: GET supported, bit1: SET supported */
    return (uint8_t)(0x01 | (settable ? 0x02 : 0x00));
}

static void load_default_control(uvc_streaming_control_t *p) {
    const struct uvc_format_info *f = uvc_desc_format();
    memset(p, 0, sizeof(*p));
    p->bFormatIndex = f->format_index;
    p->bFrameIndex = f->frame_index;
    p->dwFrameInterval = f->intervals[0];
    p->dwMaxVideoFrameSize = f->frame_buffer_size;
    p->dwMaxPayloadTransferSize = UVC_EP_MPS;
    p->dwClockFrequency = UVC_CLOCK_FREQ;
}

static int clamp_control(uvc_streaming_control_t *p) {
    const struct uvc_format_info *f = uvc_desc_format();
    if (p->bFormatIndex != f->format_index) p->bFormatIndex = f->format_index;
    if (p->bFrameIndex != f->frame_index) p->bFrameIndex = f->frame_index;
    /* Accept the declared discrete interval closest to the request. */
    uint32_t best = f->intervals[0];
    for (uint8_t i = 0; i < f->interval_count; ++i) {
        if (p->dwFrameInterval == f->intervals[i]) { best = f->intervals[i]; break; }
    }
    p->dwFrameInterval = best;
    p->dwMaxVideoFrameSize = f->frame_buffer_size;
    p->dwMaxPayloadTransferSize = UVC_EP_MPS;
    p->dwClockFrequency = UVC_CLOCK_FREQ;
    return UVC_OK;
}

static int reply(uvc_ctrl_t *c, const void *data, uint16_t len) {
    return c->hal->ep0_send(data, len, c, NULL);
}

int uvc_control_init(uvc_ctrl_t *c, const usb_hal_t *hal) {
    if (!c || !hal || !hal->ep0_send || !hal->ep0_stall) return UVC_ERR_PARAM;
    memset(c, 0, sizeof(*c));
    c->hal = hal;
    load_default_control(&c->probe);
    load_default_control(&c->commit);
    return UVC_OK;
}

void uvc_control_reset(uvc_ctrl_t *c) {
    if (!c) return;
    c->streaming = 0;
    c->phase_out_pending = 0;
    load_default_control(&c->probe);
    load_default_control(&c->commit);
}

int uvc_control_out_data(uvc_ctrl_t *c, const uint8_t *data, uint16_t len) {
    if (!c || !data) return UVC_ERR_PARAM;
    if (!c->phase_out_pending) return UVC_ERR_STALL;
    c->phase_out_pending = 0;
    /* Accept UVC 1.1 (34) and legacy UVC 1.0 (26) wire lengths; bytes
     * beyond the wire length are zeroed for legacy inputs. */
    if (len < UVC_STREAMING_CONTROL_LEN_LEGACY) {
        c->error_code = 6;
        return UVC_ERR_STALL;
    }
    uint16_t n = len < sizeof(uvc_streaming_control_t)
               ? len : (uint16_t)sizeof(uvc_streaming_control_t);
    memset(&c->probe, 0, sizeof(c->probe));
    memcpy(&c->probe, data, n);
    if (c->phase_out_cs == UVC_VS_COMMIT_CONTROL) {
        clamp_control(&c->probe);
        c->commit = c->probe;
        c->streaming = 1;
    } else {
        clamp_control(&c->probe);
    }
    return UVC_OK;
}

static int get_streaming_control(uvc_ctrl_t *c, const uvc_setup_t *s) {
    /* GET_LEN is answered in bytes; other GETs clamp to wLength so both
     * the 34-byte (UVC 1.1) and 26-byte (legacy) host shapes work. */
    if (s->bRequest == UVC_GET_LEN) {
        uint16_t n = UVC_STREAMING_CONTROL_LEN;
        return reply(c, &n, 2);
    }
    if (s->bRequest == UVC_GET_INFO) {
        uint8_t info = get_info_byte(1);
        return reply(c, &info, 1);
    }
    uint16_t n = s->wLength < UVC_STREAMING_CONTROL_LEN
               ? s->wLength : UVC_STREAMING_CONTROL_LEN;
    const uvc_streaming_control_t *src =
        (s->wValue >> 8) == UVC_VS_COMMIT_CONTROL ? &c->commit : &c->probe;
    switch (s->bRequest) {
    case UVC_GET_CUR: break;
    case UVC_GET_MIN: case UVC_GET_DEF: case UVC_GET_RES: {
        uvc_streaming_control_t v;
        if (s->bRequest == UVC_GET_DEF) { load_default_control(&v); }
        else { v = *src;
               if (s->bRequest == UVC_GET_MIN) v.dwFrameInterval = 666666u;
               else                            v.dwFrameInterval = 666666u; }
        return reply(c, &v, n);
    }
    case UVC_GET_MAX: {
        uvc_streaming_control_t v = *src;
        v.dwFrameInterval = 666666u;
        return reply(c, &v, n);
    }
    default:
        return UVC_ERR_STALL;
    }
    return reply(c, src, n);
}

int uvc_control_request(uvc_ctrl_t *c, const uvc_setup_t *s,
                        const uint8_t *out_data) {
    if (!c || !s) return UVC_ERR_PARAM;

    /* ---- standard requests ---- */
    if ((s->bmRequestType & 0x60) == 0x00) {   /* standard */
        if (s->bmRequestType == 0x80 && s->bRequest == 0x06) { /* GET_DESC */
            uint8_t type = (uint8_t)(s->wValue >> 8);
            uint8_t idx  = (uint8_t)(s->wValue & 0xFF);
            size_t len = 0; const uint8_t *p = NULL;
            switch (type) {
            case 0x01: p = uvc_desc_device(&len); break;
            case 0x02: p = uvc_desc_configuration(&len); break;
            case 0x06: p = uvc_desc_device_qualifier(&len); break;
            case 0x03: p = uvc_desc_string(idx, &len); break;
            default: return UVC_ERR_STALL;
            }
            if (!p) return UVC_ERR_STALL;
            uint16_t n = (uint16_t)len;
            if (n > s->wLength) n = s->wLength;
            return reply(c, p, n);
        }
        if (s->bmRequestType == 0x00 && s->bRequest == 0x09) { /* SET_CONFIG */
            return UVC_OK;                       /* single config */
        }
        if (s->bmRequestType == 0x01 && s->bRequest == 0x0B) { /* SET_INTERFACE */
            /* alt 0 = idle, alt 1 = streaming path selected by commit */
            return UVC_OK;
        }
        if (s->bmRequestType == 0x80 && s->bRequest == 0x08) { /* GET_STATUS */
            static const uint16_t st = 0;
            return reply(c, &st, 2);
        }
        if (s->bmRequestType == 0x00 && s->bRequest == 0x05) { /* SET_ADDRESS */
            /* USB device controller auto-handles address change; ACK with ZLP status stage IN */
            return UVC_OK;
        }
        return UVC_ERR_STALL;
    }

    /* ---- class requests to an interface ---- */
    if (IS_CLASS_IFACE(s->bmRequestType)) {
        uint8_t cs = (uint8_t)(s->wValue >> 8);
        uint8_t intf = (uint8_t)(s->wIndex & 0xFF);

        if (intf == 0) {   /* VideoControl interface */
            if (cs == UVC_VC_VIDEO_POWER_MODE && s->bRequest == UVC_SET_CUR) {
                c->phase_out_pending = 0;
                c->power_mode = out_data ? out_data[0] : 0;
                return UVC_OK;
            }
            if (cs == UVC_VC_VIDEO_POWER_MODE && s->bRequest == UVC_GET_CUR) {
                return reply(c, &c->power_mode, 1);
            }
            if (cs == UVC_VC_REQUEST_ERROR_CODE && s->bRequest == UVC_GET_CUR) {
                uint8_t e = c->error_code; c->error_code = 0;
                return reply(c, &e, 1);
            }
            return UVC_ERR_STALL;
        }
        if (intf == 1) {   /* VideoStreaming interface */
            if (cs != UVC_VS_PROBE_CONTROL && cs != UVC_VS_COMMIT_CONTROL)
                return UVC_ERR_STALL;
            if ((s->bmRequestType & 0x80) != 0) {        /* IN request */
                /* LEN/INFO have their own short lengths: answer before
                 * the wLength gate below. */
                if (s->bRequest == UVC_GET_LEN || s->bRequest == UVC_GET_INFO)
                    return get_streaming_control(c, s);
                if (s->wLength < UVC_STREAMING_CONTROL_LEN_LEGACY) {
                    c->error_code = 6;
                    return UVC_ERR_STALL;
                }
                return get_streaming_control(c, s);
            }
            /* OUT request: data stage carries the control (34 bytes, or
             * a legacy 26). If the HAL already delivered the payload,
             * apply now; otherwise
             * arm the phase and let uvc_control_out_data() apply it. */
            if (out_data) {
                c->phase_out_pending = 1;
                c->phase_out_cs = cs;
                return uvc_control_out_data(c, out_data, s->wLength);
            }
            c->phase_out_pending = 1;
            c->phase_out_cs = cs;
            return UVC_OK;
        }
    }
    return UVC_ERR_STALL;
}
