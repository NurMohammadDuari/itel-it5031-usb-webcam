/* test_stream.c - frame pump: headers, FID/EOF, ZLP, pacing, errors. */
#include <stdio.h>
#include <string.h>
#include "../uvc/uvc.h"
#include "../uvc/uvc_stream.h"
#include "../uvc/uvc_desc.h"
#include "fake_hal.h"
#include "fake_camera.h"
#include "t_assert.h"

static fake_hal_t fh;
static uvc_stream_t st;

static void start_stream(void) {
    uvc_streaming_control_t c;
    memset(&c, 0, sizeof(c));
    c.bFormatIndex = 1; c.bFrameIndex = 1;
    c.dwFrameInterval = 666666u;
    c.dwMaxPayloadTransferSize = UVC_EP_MPS;
    EQI(uvc_stream_start(&st, &c), 0);
}

/* Verify every recorded packet of the last frame: <= 64 bytes, header
 * length 12, FID constant per frame, EOF only on the last one. */
static void verify_packets(int start, int count, uint8_t fid) {
    for (int i = 0; i < count; ++i) {
        const fake_record_t *r = &fh.submits[start + i];
        CHECK(r->len <= 64);
        EQI(r->buf[0], UVC_PAYLOAD_HDR_LEN);
        EQI(r->buf[1] & UVC_STREAM_FID, fid);
        if (i < count - 1)
            EQI(r->buf[1] & UVC_STREAM_EOF, 0);
        else
            CHECK((r->buf[1] & UVC_STREAM_EOF) != 0);
    }
}

void test_stream(void) {
    fake_hal_init(&fh, 0);
    fake_camera_reset_release();
    EQI(uvc_stream_init(&st, &fh.vt, 0x81), 0);
    st.frame_done = fake_camera_release_cb;
    EQI(fh.config_mps, 0);                       /* config not yet called */

    /* not started -> NO_FRAME */
    uint8_t frame[512];
    EQI(uvc_stream_submit_frame(&st, frame, 100, NULL), UVC_ERR_NO_FRAME);

    start_stream();

    /* ---- multi-packet frame: 100 bytes -> 52+48 ---- */
    EQI(fake_camera_make_frame(frame, sizeof(frame), 100, 1), 100);
    int s0 = fh.submit_count;
    EQI(uvc_stream_submit_frame(&st, frame, 100, NULL), 0);
    CHECK(!st.busy);
    EQI(fh.submit_count - s0, 2);                /* 2 packets, no ZLP */
    verify_packets(s0, 2, 0);
    EQI(st.sent, 1);
    EQI(fake_camera_released(), 1);
    /* payload conservation: total data bytes == frame length */
    EQI(fh.submits[s0].len - 12 + fh.submits[s0 + 1].len - 12, 100);

    /* ---- FID toggle on next frame ---- */
    EQI(fake_camera_make_frame(frame, sizeof(frame), 60, 2), 60);
    s0 = fh.submit_count;
    EQI(uvc_stream_submit_frame(&st, frame, 60, NULL), 0);
    EQI(fh.submit_count - s0, 2);                /* 52 + 8 */
    verify_packets(s0, 2, 1);

    /* ---- exact-multiple frame -> ZLP after EOF packet ---- */
    EQI(fake_camera_make_frame(frame, sizeof(frame), 52, 3), 52);
    s0 = fh.submit_count;
    EQI(uvc_stream_submit_frame(&st, frame, 52, NULL), 0);
    EQI(fh.submit_count - s0, 2);                /* 64-byte EOF pkt + ZLP */
    EQI(fh.submits[s0].len, 64);                 /* 12 + 52 */
    EQI(fh.submits[s0 + 1].len, 0);              /* ZLP */
    verify_packets(s0, 1, 0);

    /* ---- 128-byte frame: 52+52+24, wire 100 -> no ZLP ---- */
    EQI(fake_camera_make_frame(frame, sizeof(frame), 128, 4), 128);
    s0 = fh.submit_count;
    EQI(uvc_stream_submit_frame(&st, frame, 128, NULL), 0);
    EQI(fh.submit_count - s0, 3);
    verify_packets(s0, 3, 1);
    EQI(fh.submits[s0 + 2].len, 12 + 24);

    /* ---- 104-byte frame: wire = 12+52 + 12+52 = 128 -> ZLP ---- */
    EQI(fake_camera_make_frame(frame, sizeof(frame), 104, 5), 104);
    s0 = fh.submit_count;
    EQI(uvc_stream_submit_frame(&st, frame, 104, NULL), 0);
    EQI(fh.submit_count - s0, 3);
    EQI(fh.submits[s0 + 2].len, 0);

    /* ---- pacing: second frame within half interval is dropped ---- */
    fake_hal_tick(&fh, 1000);                    /* tick before next frame */
    EQI(fake_camera_make_frame(frame, sizeof(frame), 60, 6), 60);
    EQI(uvc_stream_submit_frame(&st, frame, 60, NULL), 0);
    fake_hal_tick(&fh, 1000);                    /* +1 us: far too early */
    EQI(uvc_stream_submit_frame(&st, frame, 60, NULL), UVC_ERR_BUSY);
    EQI(st.dropped, 1);
    fake_hal_tick(&fh, 700000);                  /* past interval */
    EQI(uvc_stream_submit_frame(&st, frame, 60, NULL), 0);

    /* ---- oversize frames are rejected ---- */
    static uint8_t big[200000];
    EQI(uvc_stream_submit_frame(&st, big, (int)UVC_FRAME_MAX_BUF + 1, NULL),
        UVC_ERR_PARAM);

    /* ---- busy drop in manual mode ---- */
    fake_hal_t mh;
    uvc_stream_t mst;
    fake_hal_init(&mh, 1);
    fake_camera_reset_release();
    EQI(uvc_stream_init(&mst, &mh.vt, 0x81), 0);
    mst.frame_done = fake_camera_release_cb;
    uvc_streaming_control_t c;
    memset(&c, 0, sizeof(c));
    c.bFormatIndex = 1; c.bFrameIndex = 1; c.dwFrameInterval = 666666u;
    EQI(uvc_stream_start(&mst, &c), 0);
    EQI(fake_camera_make_frame(frame, sizeof(frame), 100, 7), 100);
    EQI(uvc_stream_submit_frame(&mst, frame, 100, NULL), 0);
    CHECK(mst.busy);
    EQI(uvc_stream_submit_frame(&mst, frame, 100, NULL), UVC_ERR_BUSY);
    EQI(mst.dropped, 1);
    EQI(fake_hal_pump(&mh), 2);                  /* 2 packets complete */
    CHECK(!mst.busy);
    EQI(mst.sent, 1);
    EQI(fake_camera_released(), 1);

    /* ---- HAL failure path ---- */
    fake_hal_t eh;
    uvc_stream_t est;
    fake_hal_init(&eh, 0);
    fake_camera_reset_release();
    EQI(uvc_stream_init(&est, &eh.vt, 0x81), 0);
    est.frame_done = fake_camera_release_cb;
    EQI(uvc_stream_start(&est, &c), 0);
    eh.fail_submit = 1;
    EQI(fake_camera_make_frame(frame, sizeof(frame), 100, 8), 100);
    EQI(uvc_stream_submit_frame(&est, frame, 100, NULL), 0);
    eh.fail_submit = 0;
    EQI(est.io_errors, 1);
    EQI(fake_camera_released(), 1);              /* buffer returned */

    /* ---- reset clears state ---- */
    uvc_stream_reset(&st);
    CHECK(!st.active);
    EQI(st.busy, 0);

    printf("PASS test_stream\n");
}
