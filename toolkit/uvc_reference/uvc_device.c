#include "uvc_device.h"
#include <string.h>

/* Reference-only UVC 1.00 device. Port must replace VID/PID and HAL calls. */
#define UVC_EP 0x84u
#define UVC_PACKET 64u
#define UVC_REQ_SET_CUR 0x01u
#define UVC_REQ_GET_CUR 0x81u
#define UVC_VS_PROBE_CONTROL 0x01u
#define UVC_VS_COMMIT_CONTROL 0x02u
#define UVC_INTF_VIDEO_CONTROL 0u
#define UVC_INTF_VIDEO_STREAM 1u

static uint8_t probe_commit[26] = {
    26, 0, 1, 0, 0x80, 0x02, 0xe0, 0x01, /* 640x480 */
    0, 0x15, 0x16, 0x05, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0
};

static const uint8_t device_desc[] = {
    18, 1, 0x10, 0x01, 0x00, 0x00, 0x00, 64,
    0x82, 0x17, 0x04, 0x4d, 0x00, 0x01, 1, 2, 3, 1
};

/* Full-speed reference descriptors: VC interface + VS interface + bulk IN.
 * The SC6531E port must verify controller limits and replace these IDs. */
static const uint8_t config_desc[] = {
    9, 2, 0x85, 0, 2, 1, 0, 0x80, 50,
    9, 4, UVC_INTF_VIDEO_CONTROL, 0, 0, 0x0e, 1, 0, 0,
    13, 0x24, 1, 0x00, 0x01, 49, 0, 0x00, 0xB7, 0x1B, 0x00, 1, 1,
    18, 0x24, 2, 1, 0x01, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0,
    9, 0x24, 5, 2, 1, 0, 0, 1, 0,
    9, 0x24, 3, 3, 0x01, 0x01, 0, 2, 0,
    9, 4, UVC_INTF_VIDEO_STREAM, 0, 1, 0x0e, 2, 0, 0,
    13, 0x24, 1, 1, 50, 0, 0x84, 0, 3, 0, 0, 0, 0,
    11, 0x24, 6, 1, 1, 0, 0, 0, 1, 1, 0,
    26, 0x24, 7, 1, 0, 0, 0x80, 0x02, 0xE0, 0x01,
    0x00, 0xB7, 0x1B, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x15, 0x16, 0x05, 0x00, 1, 0x15, 0x16, 0x05,
    7, 5, UVC_EP, 2, 0x40, 0, 0
};

int uvc_init(struct uvc_device *d, const struct uvc_hal *hal) {
    if (!d || !hal || !hal->ep_config || !hal->ep_submit_in ||
        !hal->control_reply || !hal->control_stall) return -1;
    memset(d, 0, sizeof(*d)); d->hal = hal; d->width = 640; d->height = 480;
    d->frame_interval_100ns = 333333; /* 30 fps */
    return hal->ep_config(UVC_EP, UVC_PACKET, 2); /* bulk; use iso only if HAL supports it */
}

int uvc_control_request(struct uvc_device *d, uint8_t bm, uint8_t req,
                        uint16_t value, uint16_t index, uint16_t length) {
    if (!d || !d->hal) return -1;
    uint8_t type = (uint8_t)(value >> 8), intf = (uint8_t)index;
    if ((bm & 0x7f) == 0x21 && req == UVC_REQ_SET_CUR &&
        (type == UVC_VS_PROBE_CONTROL || type == UVC_VS_COMMIT_CONTROL) &&
        intf == UVC_INTF_VIDEO_STREAM && length >= sizeof(probe_commit)) {
        /* A real USB ISR must provide the OUT data stage before this copy. */
        d->streaming = (type == UVC_VS_COMMIT_CONTROL);
        return 0;
    }
    if (bm == 0xa1 && req == UVC_REQ_GET_CUR &&
        (type == UVC_VS_PROBE_CONTROL || type == UVC_VS_COMMIT_CONTROL) &&
        intf == UVC_INTF_VIDEO_STREAM) {
        uint16_t n = length < sizeof(probe_commit) ? length : sizeof(probe_commit);
        return d->hal->control_reply(probe_commit, n);
    }
    return d->hal->control_stall();
}

int uvc_submit_mjpeg(struct uvc_device *d, const uint8_t *jpeg, size_t len) {
    if (!d || !d->hal || !d->streaming || !jpeg || !len) return -1;
    uint8_t payload[UVC_PACKET];
    uint8_t header[2] = { 2, (uint8_t)(d->frame_id & 1) };
    size_t pos = 0;
    while (pos < len) {
        size_t n = len - pos; if (n > sizeof(payload) - 2) n = sizeof(payload) - 2;
        memcpy(payload, header, 2); memcpy(payload + 2, jpeg + pos, n);
        int rc = d->hal->ep_submit_in(UVC_EP, payload, (uint16_t)(n + 2));
        if (rc) return rc;
        pos += n;
    }
    d->frame_id ^= 1; return 0;
}

int uvc_handle_setup(void *ctx, uint8_t bm, uint8_t req, uint16_t value,
                     uint16_t index, uint16_t length) {
    struct uvc_device *d = (struct uvc_device *)ctx;
    if (!d || !d->hal) return -1;
    if (bm == 0x80 && req == 6) {
        size_t n = 0; const uint8_t *p = NULL;
        if ((value >> 8) == 1) p = uvc_device_descriptor(&n);
        else if ((value >> 8) == 2) p = uvc_configuration_descriptor(&n);
        else return d->hal->control_stall();
        if (n > length) n = length;
        return d->hal->control_reply(p, (uint16_t)n);
    }
    return uvc_control_request(d, bm, req, value, index, length);
}

const uint8_t *uvc_device_descriptor(size_t *len) { if (len) *len = sizeof(device_desc); return device_desc; }
const uint8_t *uvc_configuration_descriptor(size_t *len) { if (len) *len = sizeof(config_desc); return config_desc; }
