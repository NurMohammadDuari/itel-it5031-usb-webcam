/* test_control.c - enumeration + UVC class-request negotiation.
 *
 * Wire shapes exercised:
 *   - UVC 1.1 (bcdUVC 0x0110): 34-byte probe/commit, as sent by
 *     linux/drivers/media/usb/uvc/uvc_video.c for 1.1 devices.
 *   - legacy UVC 1.0: 26-byte probe/commit, accepted and echoed short.
 */
#include <stdio.h>
#include <string.h>
#include "../uvc/uvc.h"
#include "../uvc/uvc_ctrl.h"
#include "../uvc/uvc_desc.h"
#include "fake_hal.h"
#include "t_assert.h"

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static fake_hal_t fh;
static uvc_ctrl_t ctl;

static int do_req(uint8_t bm, uint8_t req, uint16_t val, uint16_t idx,
                  uint16_t len, const uint8_t *out) {
    uvc_setup_t s = { bm, req, val, idx, len };
    return uvc_control_request(&ctl, &s, out);
}

/* Build a streaming control buffer in the UVC wire layout:
 * bmHint(0-1) bFormatIndex(2) bFrameIndex(3) dwFrameInterval(4-7)
 * wKeyFrameRate(8-9) wPFrameRate(10-11) wCompQuality(12-13)
 * wCompWindowSize(14-15) wDelay(16-17) dwMaxVideoFrameSize(18-21)
 * dwMaxPayloadTransferSize(22-25) dwClockFrequency(26-29)
 * bmFramingInfo(30) bPreferedVersion(31) bMinVersion(32) bMaxVersion(33).
 * wire_len: 34 = UVC 1.1, 26 = legacy UVC 1.0. */
static uint32_t make_ctrl(uint8_t *buf, uint32_t interval, uint16_t wire_len) {
    memset(buf, 0, wire_len);
    buf[2] = 1;                                    /* bFormatIndex */
    buf[3] = 1;                                    /* bFrameIndex */
    buf[4] = (uint8_t)interval; buf[5] = (uint8_t)(interval >> 8);
    buf[6] = (uint8_t)(interval >> 16); buf[7] = (uint8_t)(interval >> 24);
    if (wire_len >= 34) {
        uint32_t cf = UVC_CLOCK_FREQ;
        buf[26] = (uint8_t)cf; buf[27] = (uint8_t)(cf >> 8);
        buf[28] = (uint8_t)(cf >> 16); buf[29] = (uint8_t)(cf >> 24);
    }
    return wire_len;
}

void test_control(void) {
    fake_hal_init(&fh, 0);
    EQI(uvc_control_init(&ctl, &fh.vt), 0);

    /* ---- enumeration ---- */
    EQI(do_req(0x80, 0x06, 0x0100, 0, 64, NULL), 0);       /* device */
    CHECK(fh.reply_count >= 1);
    EQI(fh.replies[0].len, 18);

    EQI(do_req(0x80, 0x06, 0x0200, 0, 9, NULL), 0);        /* config 9 B */
    EQI(fh.replies[fh.reply_count - 1].len, 9);
    EQI(do_req(0x80, 0x06, 0x0200, 0, 255, NULL), 0);      /* full 161 B */
    EQI(fh.replies[fh.reply_count - 1].len, 161);
    EQI(do_req(0x80, 0x06, 0x0600, 0, 64, NULL), 0);       /* qualifier */
    EQI(fh.replies[fh.reply_count - 1].len, 10);
    EQI(do_req(0x80, 0x06, 0x0300, 0x0409, 64, NULL), 0);  /* LANGID */
    EQI(fh.replies[fh.reply_count - 1].len, 4);
    EQI(do_req(0x80, 0x06, 0x0302, 0x0409, 64, NULL), 0);  /* product */
    CHECK(fh.replies[fh.reply_count - 1].len > 2 * 5);
    EQI(do_req(0x80, 0x06, 0x0500, 0x0409, 64, NULL), -3); /* absent */
    /* the class layer reports STALL by return value; the HAL stall
     * callback is invoked by the platform dispatch layer instead */

    EQI(do_req(0x00, 0x09, 0x0001, 0, 0, NULL), 0);        /* SET_CONFIG */
    EQI(do_req(0x01, 0x0B, 0x0001, 0x0001, 0, NULL), 0);   /* SET_INTERFACE */

    /* ---- VS probe / commit negotiation, UVC 1.1 wire shape (34 B) ---- */
    uint8_t buf[UVC_STREAMING_CONTROL_LEN];
    EQI((int)sizeof(uvc_streaming_control_t), UVC_STREAMING_CONTROL_LEN);
    EQI((int)make_ctrl(buf, 666666u, 34), 34);
    EQI(do_req(0x21, UVC_SET_CUR, 0x0100, 0x0001, 34, buf), 0);   /* probe */
    EQI(do_req(0xA1, UVC_GET_CUR, 0x0100, 0x0001, 34, NULL), 0);
    const fake_record_t *r = &fh.replies[fh.reply_count - 1];
    EQI(r->len, 34);
    EQI(r->buf[2], 1); EQI(r->buf[3], 1);
    EQI(rd32(r->buf + 4), 666666u);
    EQI(rd32(r->buf + 18), (int)UVC_FRAME_MAX_BUF);   /* dwMaxVideoFrameSize */
    EQI(rd32(r->buf + 22), UVC_EP_MPS);               /* dwMaxPayloadTrSize */
    EQI(rd32(r->buf + 26), (int)UVC_CLOCK_FREQ);      /* dwClockFrequency */
    EQI(r->buf[30], 0);                               /* bmFramingInfo */
    EQI(r->buf[31], 0); EQI(r->buf[32], 0); EQI(r->buf[33], 0);

    EQI(do_req(0xA1, UVC_GET_LEN, 0x0100, 0x0001, 2, NULL), 0);
    EQI(fh.replies[fh.reply_count - 1].len, 2);
    EQI(rd16(fh.replies[fh.reply_count - 1].buf), 34);

    EQI(do_req(0xA1, UVC_GET_INFO, 0x0100, 0x0001, 1, NULL), 0);
    EQI(fh.replies[fh.reply_count - 1].buf[0], 0x03); /* GET + SET */

    EQI(do_req(0xA1, UVC_GET_MIN, 0x0100, 0x0001, 34, NULL), 0);
    EQI(do_req(0xA1, UVC_GET_MAX, 0x0100, 0x0001, 34, NULL), 0);
    EQI(do_req(0xA1, UVC_GET_RES, 0x0100, 0x0001, 34, NULL), 0);
    EQI(do_req(0xA1, UVC_GET_DEF, 0x0100, 0x0001, 34, NULL), 0);

    /* commit switches streaming on (34-byte shape) */
    CHECK(ctl.streaming == 0);
    EQI(do_req(0x21, UVC_SET_CUR, 0x0200, 0x0001, 34, buf), 0);
    CHECK(ctl.streaming == 1);
    EQI(do_req(0xA1, UVC_GET_CUR, 0x0200, 0x0001, 34, NULL), 0);
    r = &fh.replies[fh.reply_count - 1];
    EQI(rd32(r->buf + 4), 666666u);
    EQI(rd32(r->buf + 26), (int)UVC_CLOCK_FREQ);

    /* host asks for 30 fps; device must clamp to the declared interval */
    (void)make_ctrl(buf, 333333u, 34);
    EQI(do_req(0x21, UVC_SET_CUR, 0x0100, 0x0001, 34, buf), 0);
    EQI(do_req(0xA1, UVC_GET_CUR, 0x0100, 0x0001, 34, NULL), 0);
    EQI(rd32(fh.replies[fh.reply_count - 1].buf + 4), 666666u);

    /* ---- legacy UVC 1.0 host shape (26 B) ---- */
    (void)make_ctrl(buf, 666666u, 26);
    EQI(do_req(0x21, UVC_SET_CUR, 0x0100, 0x0001, 26, buf), 0);
    EQI(do_req(0xA1, UVC_GET_CUR, 0x0100, 0x0001, 26, NULL), 0);
    r = &fh.replies[fh.reply_count - 1];
    EQI(r->len, 26);                       /* clamped to wLength */
    EQI(rd32(r->buf + 4), 666666u);
    EQI(rd32(r->buf + 18), (int)UVC_FRAME_MAX_BUF);
    EQI(rd32(r->buf + 22), UVC_EP_MPS);
    EQI(do_req(0xA1, UVC_GET_DEF, 0x0100, 0x0001, 26, NULL), 0);
    EQI(fh.replies[fh.reply_count - 1].len, 26);

    /* ---- VC interface requests ---- */
    uint8_t pmode = 1;
    EQI(do_req(0x21, UVC_SET_CUR, 0x0100, 0x0000, 1, &pmode), 0);
    EQI(do_req(0xA1, UVC_GET_CUR, 0x0100, 0x0000, 1, NULL), 0);
    EQI(fh.replies[fh.reply_count - 1].buf[0], 1);

    /* short SET_CUR -> error code 6 recorded, readable once */
    (void)make_ctrl(buf, 666666u, 34);
    EQI(do_req(0x21, UVC_SET_CUR, 0x0100, 0x0001, 8, buf), -3);
    EQI(do_req(0xA1, UVC_GET_CUR, 0x0200, 0x0000, 1, NULL), 0);
    EQI(fh.replies[fh.reply_count - 1].buf[0], 6);
    EQI(do_req(0xA1, UVC_GET_CUR, 0x0200, 0x0000, 1, NULL), 0);
    EQI(fh.replies[fh.reply_count - 1].buf[0], 0);

    /* wrong interface and unknown request -> STALL */
    EQI(do_req(0x21, UVC_SET_CUR, 0x0100, 0x0002, 34, buf), -3);
    EQI(do_req(0xA1, 0x77, 0x0100, 0x0001, 34, NULL), -3);
    EQI(do_req(0x80, 0x0A, 0x0000, 0, 0, NULL), -3);  /* unknown standard */

    /* bus reset clears streaming */
    uvc_control_reset(&ctl);
    CHECK(ctl.streaming == 0);

    printf("PASS test_control\n");
}
