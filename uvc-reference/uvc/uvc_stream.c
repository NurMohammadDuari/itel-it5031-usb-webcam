/* uvc_stream.c - frame pump: 12-byte payload headers, FID/EOF, ZLP.
 *
 * Wire behavior per frame (UVC 1.1 payload model):
 *   packet 1..N-1 : [header, FID = current, EOF = 0] + data
 *   packet N      : [header, FID = current, EOF = 1] + data
 *   ZLP           : queued after the EOF packet completes, and only
 *                   when total wire bytes % 64 == 0, so the host never
 *                   waits for more data and never merges two frames.
 * FID flips when each frame completes. One transfer is in flight per
 * endpoint at a time; the HAL must support that (SC6531E UDC does).
 */
#include "uvc_stream.h"
#include "uvc_desc.h"
#include <string.h>

#define PKT_BUF_LEN (UVC_PAYLOAD_HDR_LEN + UVC_EP_MPS)

/* Slot buffers handed to the HAL. In-flight buffers must stay stable
 * until completion, hence a small static pool (single video function).
 * Slot 2 is reserved for the zero-length packet. */
typedef struct stream_slots {
    uint8_t pkt[2][PKT_BUF_LEN];
    uint8_t zlp[1];                   /* never written; len 0 */
    uint8_t next_slot;
} stream_slots_t;

static stream_slots_t S;

int uvc_stream_init(uvc_stream_t *s, const usb_hal_t *hal, uint8_t ep_addr) {
    if (!s || !hal || !hal->ep_submit_in) return UVC_ERR_PARAM;
    memset(s, 0, sizeof(*s));
    s->hal = hal;
    s->ep_addr = ep_addr;
    S.next_slot = 0;
    return UVC_OK;
}

void uvc_stream_reset(uvc_stream_t *s) {
    if (!s) return;
    s->active = 0;
    s->busy = 0;
    s->zlp_in_flight = 0;
    s->frame_pos = 0;
    s->frame_len = 0;
    s->frame_data = NULL;
    s->wire_bytes = 0;
    s->dropped = 0;
}

int uvc_stream_start(uvc_stream_t *s, const uvc_streaming_control_t *src) {
    if (!s || !src) return UVC_ERR_PARAM;
    if (src->bFormatIndex != uvc_desc_format()->format_index ||
        src->bFrameIndex != uvc_desc_format()->frame_index)
        return UVC_ERR_PARAM;
    s->interval_100ns = src->dwFrameInterval;
    s->active = 1;
    s->fid = 0;
    return UVC_OK;
}

void uvc_stream_stop(uvc_stream_t *s) {
    if (!s) return;
    s->active = 0;
    /* in-flight packet completes harmlessly; frame_done releases it */
}

int uvc_stream_idle(const uvc_stream_t *s) { return s && !s->busy; }

static int wrap_diff(uint32_t now, uint32_t then) {
    return (int32_t)(now - then);
}

static void frame_complete(uvc_stream_t *s) {
    s->busy = 0;
    s->zlp_in_flight = 0;
    s->fid = (uint8_t)(s->fid ? 0 : 1);
    s->frame_data = NULL;
    s->frame_len = 0;
    s->frame_pos = 0;
    s->wire_bytes = 0;
    if (s->frame_done) s->frame_done(s->frame_ctx, s->frame_data);
    s->frame_ctx = NULL;
    s->sent++;
}

static void frame_error(uvc_stream_t *s) {
    s->busy = 0;
    s->zlp_in_flight = 0;
    s->frame_data = NULL;
    s->frame_len = 0;
    s->frame_pos = 0;
    s->wire_bytes = 0;
    s->io_errors++;
    if (s->frame_done) s->frame_done(s->frame_ctx, s->frame_data);
    s->frame_ctx = NULL;
}

static void send_next_packet(uvc_stream_t *s) {
    uint32_t remaining = s->frame_len - s->frame_pos;
    int is_last = remaining <= (UVC_EP_MPS - UVC_PAYLOAD_HDR_LEN);
    uint32_t data = is_last ? remaining : (UVC_EP_MPS - UVC_PAYLOAD_HDR_LEN);

    uint8_t *buf = S.pkt[S.next_slot];
    S.next_slot = (uint8_t)((S.next_slot + 1) % 2);

    memset(buf, 0, UVC_PAYLOAD_HDR_LEN);
    buf[0] = UVC_PAYLOAD_HDR_LEN;
    buf[1] = (uint8_t)((s->fid ? UVC_STREAM_FID : 0)
                       | (is_last ? UVC_STREAM_EOF : 0));
    memcpy(buf + UVC_PAYLOAD_HDR_LEN, s->frame_data + s->frame_pos, data);

    uint16_t plen = (uint16_t)(UVC_PAYLOAD_HDR_LEN + data);
    s->frame_pos += data;
    s->wire_bytes += plen;

    if (s->hal->ep_submit_in(s->ep_addr, buf, plen, s,
                             uvc_stream_xfer_done) != UVC_OK) {
        frame_error(s);
    }
}

void uvc_stream_xfer_done(void *ctx, int status) {
    uvc_stream_t *s = (uvc_stream_t *)ctx;
    if (!s) return;
    if (status < 0) { frame_error(s); return; }

    if (s->zlp_in_flight) { frame_complete(s); return; }

    if (s->frame_pos < s->frame_len) { send_next_packet(s); return; }

    /* Frame fully queued: add a ZLP when the wire bytes were an exact
     * multiple of the packet size (bulk short-packet rule). The flag is
     * set BEFORE the submit because the HAL may complete synchronously. */
    if ((s->wire_bytes % UVC_EP_MPS) == 0) {
        s->zlp_in_flight = 1;
        if (s->hal->ep_submit_in(s->ep_addr, S.zlp, 0, s,
                                 uvc_stream_xfer_done) == UVC_OK) {
            return;
        }
        s->zlp_in_flight = 0;
        /* HAL refused the ZLP: the host would wait for the short packet.
         * Halt the endpoint so the host aborts cleanly instead of
         * hanging on a half frame. */
        if (s->hal->ep_halt) s->hal->ep_halt(s->ep_addr, 1);
        frame_error(s);
        return;
    }
    frame_complete(s);
}

int uvc_stream_submit_frame(uvc_stream_t *s, const uint8_t *jpeg,
                            uint32_t len, void *frame_ctx) {
    if (!s || !jpeg || !len) return UVC_ERR_PARAM;
    if (!s->active) return UVC_ERR_NO_FRAME;
    if (s->busy || s->zlp_in_flight) { s->dropped++; return UVC_ERR_BUSY; }
    if (len > uvc_desc_format()->frame_buffer_size) return UVC_ERR_PARAM;

    /* Frame pacing: honor the negotiated interval when the HAL ticks
     * (checked with wrap-safe 32-bit arithmetic). */
    if (s->hal->now_100ns && s->interval_100ns) {
        uint32_t now = s->hal->now_100ns();
        if (s->last_frame_tick &&
            wrap_diff(now, s->last_frame_tick) <
                (int32_t)(s->interval_100ns / 2)) {
            s->dropped++;                 /* too early: skip to keep rate */
            return UVC_ERR_BUSY;
        }
        s->last_frame_tick = now;
    }

    s->frame_data = jpeg;
    s->frame_len = len;
    s->frame_pos = 0;
    s->wire_bytes = 0;
    s->frame_ctx = frame_ctx;
    s->busy = 1;
    send_next_packet(s);
    return UVC_OK;
}
