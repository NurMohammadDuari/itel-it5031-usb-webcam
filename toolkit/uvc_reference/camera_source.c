#include "camera_source.h"

int uvc_camera_step(struct uvc_device *uvc, struct camera_source *source) {
    const uint8_t *frame = 0; size_t length = 0;
    if (!uvc || !source || !source->get_mjpeg || !source->release) return -1;
    if (!uvc->streaming) return 1;
    int rc = source->get_mjpeg(source->ctx, &frame, &length);
    if (rc || !frame || !length) return rc ? rc : 2;
    rc = uvc_submit_mjpeg(uvc, frame, length);
    source->release(source->ctx, frame);
    return rc;
}
