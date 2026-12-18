#pragma once
#include <stddef.h>
#include <stdint.h>
#include "uvc_device.h"

/* Adapter boundary for the stock DCAMERA/VideoHandler path. The real port
 * must fill a JPEG buffer from the sensor callback; no guessed MMIO is used. */
struct camera_source {
    int (*start)(void *ctx, uint16_t width, uint16_t height);
    int (*get_mjpeg)(void *ctx, const uint8_t **data, size_t *length);
    void (*release)(void *ctx, const uint8_t *data);
    void *ctx;
};

int uvc_camera_step(struct uvc_device *uvc, struct camera_source *source);
