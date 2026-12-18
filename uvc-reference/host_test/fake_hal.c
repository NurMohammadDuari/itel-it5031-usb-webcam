/* fake_hal.c - host-test implementation of usb_hal_t. */
#include "fake_hal.h"
#include <string.h>

typedef struct fake_pending {
    void *ctx;
    void (*done)(void *ctx, int status);
    int status;
} fake_pending_t;

static fake_pending_t PEND[FAKE_MAX_RECORDS];
static int pend_head, pend_tail;

static void record(fake_record_t *recs, int *count, const void *buf,
                   uint16_t len, uint8_t ep) {
    if (*count >= FAKE_MAX_RECORDS) return;
    fake_record_t *r = &recs[(*count)++];
    uint16_t n = len < 64 ? len : 64;
    memset(r->buf, 0, sizeof(r->buf));
    if (len) memcpy(r->buf, buf, n);
    r->len = len;
    r->ep = ep;
}

static void complete_or_queue(const usb_hal_t *vt, void *ctx,
                              void (*done)(void *, int)) {
    fake_hal_t *h = (fake_hal_t *)vt;
    if (h->manual_mode) {
        if (pend_tail < FAKE_MAX_RECORDS) {
            PEND[pend_tail].ctx = ctx;
            PEND[pend_tail].done = done;
            PEND[pend_tail].status = 0;
            pend_tail++;
        }
    } else if (done) {
        done(ctx, 0);
    }
}

static int fh_ep0_send(const void *data, uint16_t len, void *ctx,
                       void (*done)(void *, int)) {
    extern fake_hal_t *g_fake_hal;
    fake_hal_t *h = g_fake_hal;
    (void)ctx; (void)done;
    if (!h || len > FAKE_MAX_REPLY) return -1;
    record(h->replies, &h->reply_count, data, len, 0);
    return 0;
}

static int fh_ep0_stall(void) {
    /* stall has no context: use a module-static back-pointer */
    extern fake_hal_t *g_fake_hal;
    if (g_fake_hal) g_fake_hal->stall_count++;
    return -2;
}

static int fh_ep_config(uint8_t ep_addr, uint16_t max_packet) {
    extern fake_hal_t *g_fake_hal;
    fake_hal_t *h = g_fake_hal;
    if (!h) return -1;
    h->config_calls++;
    h->config_ep = ep_addr;
    h->config_mps = max_packet;
    return 0;
}

static int fh_ep_submit_in(uint8_t ep_addr, void *buf, uint16_t len,
                           void *ctx, void (*done)(void *, int)) {
    extern fake_hal_t *g_fake_hal;
    fake_hal_t *h = g_fake_hal;
    if (!h || h->fail_submit) return -5;
    record(h->submits, &h->submit_count, buf, len, ep_addr);
    complete_or_queue(&h->vt, ctx, done);
    return 0;
}

static int fh_ep_halt(uint8_t ep_addr, int on) {
    extern fake_hal_t *g_fake_hal;
    fake_hal_t *h = g_fake_hal;
    if (!h) return -1;
    (void)ep_addr;
    h->halt_calls++;
    h->halt_state = on;
    return 0;
}

static uint32_t fh_now(void) {
    extern fake_hal_t *g_fake_hal;
    return g_fake_hal ? g_fake_hal->tick_100ns : 0;
}

fake_hal_t *g_fake_hal;

void fake_hal_init(fake_hal_t *h, int manual_mode) {
    memset(h, 0, sizeof(*h));
    h->vt.ep0_send = fh_ep0_send;
    h->vt.ep0_stall = fh_ep0_stall;
    h->vt.ep_config = fh_ep_config;
    h->vt.ep_submit_in = fh_ep_submit_in;
    h->vt.ep_halt = fh_ep_halt;
    h->vt.now_100ns = fh_now;
    h->manual_mode = manual_mode;
    g_fake_hal = h;
    pend_head = pend_tail = 0;
}

int fake_hal_pump(fake_hal_t *h) {
    (void)h;
    int n = 0;
    while (pend_head < pend_tail) {
        fake_pending_t p = PEND[pend_head++];
        p.done(p.ctx, p.status);
        n++;
    }
    pend_head = pend_tail = 0;
    return n;
}

void fake_hal_tick(fake_hal_t *h, uint32_t delta) { h->tick_100ns += delta; }
