/* uvc_stream.h - MJPEG frame pump over the bulk IN endpoint. */
#ifndef UVC_STREAM_H
#define UVC_STREAM_H

#include "uvc.h"
#include "../hal/usb_hal.h"

typedef struct uvc_stream {
    const usb_hal_t *hal;
    uint8_t  ep_addr;
    uint8_t  active;              /* host committed + alt1 selected */
    uint8_t  fid;                 /* frame identifier toggle */
    uint8_t  busy;                /* a frame is being transmitted */
    uint8_t  zlp_in_flight;       /* final ZLP queued, not yet done */
    uint32_t frame_pos;           /* bytes of frame payload already sent */
    uint32_t frame_len;           /* total payload bytes of current frame */
    const uint8_t *frame_data;    /* current frame (owned by camera source) */
    uint32_t wire_bytes;          /* header+payload bytes sent this frame */
    uint32_t interval_100ns;      /* negotiated dwFrameInterval */
    uint32_t last_frame_tick;     /* pacing gate */
    uint32_t dropped;             /* frames skipped while busy */
    uint32_t sent;                /* frames fully transmitted */
    uint32_t io_errors;           /* HAL submit failures */
    void (*frame_done)(void *ctx, const uint8_t *frame);
    void *frame_ctx;              /* release hook for the camera source */
} uvc_stream_t;

int uvc_stream_init(uvc_stream_t *s, const usb_hal_t *hal, uint8_t ep_addr);
void uvc_stream_reset(uvc_stream_t *s);

/* Activate after a COMMIT control succeeded (negotiated control = src).
 * Deactivate on alt-setting 0 / streaming stop. */
int uvc_stream_start(uvc_stream_t *s, const uvc_streaming_control_t *src);
void uvc_stream_stop(uvc_stream_t *s);

/* Submit one complete MJPEG frame. Ownership rule:
 *   - frame must remain valid until frame_done(ctx, frame) fires,
 *   - UVC_OK        : accepted (pump owns it now),
 *   - UVC_ERR_BUSY  : previous frame still transmitting -> skip/drop,
 *   - other         : rejected (return the buffer immediately).       */
int uvc_stream_submit_frame(uvc_stream_t *s, const uint8_t *jpeg,
                            uint32_t len, void *frame_ctx);

/* Called from the HAL completion callback path. ctx is opaque. */
void uvc_stream_xfer_done(void *ctx, int status);

/* TRUE when no transfer is queued (safe to power down). */
int uvc_stream_idle(const uvc_stream_t *s);

#endif /* UVC_STREAM_H */
