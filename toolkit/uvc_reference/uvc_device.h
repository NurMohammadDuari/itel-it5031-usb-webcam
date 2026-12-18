#pragma once
#include <stdint.h>
#include <stddef.h>

/* Hardware-specific USB implementation supplied by the port. */
struct uvc_hal {
    int (*ep_config)(uint8_t ep, uint16_t max_packet, uint8_t attributes);
    int (*ep_submit_in)(uint8_t ep, const void *buf, uint16_t len);
    int (*control_reply)(const void *buf, uint16_t len);
    int (*control_stall)(void);
};

struct uvc_device {
    const struct uvc_hal *hal;
    uint8_t frame_id;
    uint8_t streaming;
    uint16_t width;
    uint16_t height;
    uint32_t frame_interval_100ns;
};

int uvc_init(struct uvc_device *d, const struct uvc_hal *hal);
int uvc_control_request(struct uvc_device *d, uint8_t bm_request,
                        uint8_t b_request, uint16_t w_value,
                        uint16_t w_index, uint16_t w_length);
/* Submit one complete MJPEG frame, split into USB payloads by this layer. */
int uvc_submit_mjpeg(struct uvc_device *d, const uint8_t *jpeg, size_t len);
int uvc_handle_setup(void *ctx, uint8_t bm_request, uint8_t b_request,
                    uint16_t w_value, uint16_t w_index, uint16_t w_length);
const uint8_t *uvc_device_descriptor(size_t *len);
const uint8_t *uvc_configuration_descriptor(size_t *len);
