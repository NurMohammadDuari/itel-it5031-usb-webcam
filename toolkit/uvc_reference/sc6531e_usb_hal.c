#include "sc6531e_usb_hal.h"
#include <string.h>

/* These offsets match the SC6531E endpoint controller used by the public
 * Spreadtrum feature-phone USB implementation. Verify against IT5031 silicon
 * before execution. */
enum { USB_CTRL=0x00, TIMEOUT_LMT=0x28, TR_SIZE_IN_ENDP0=0x40,
       ENDP0_CTRL=0x64,
       INT_CTRL_ENDP0=0x68, INT_CLR_ENDP0=0x70, ENDP3_CTRL=0x140,
       TRANS_SIZE_ENDP3=0x148, INT_CTRL_ENDP3=0x14c,
       INT_CLR_ENDP3=0x154, INT_STS_ENDP3=0x150, FIFO_ENDP0=0x80000,
       FIFO_ENDP3=0x80008 };

static struct sc6531e_usb *active;
static inline volatile uint32_t *reg(uint32_t off) {
    return (volatile uint32_t *)(active->base + off);
}
static void max_packet(uint32_t off, uint32_t n) {
    uint32_t v = *reg(off); *reg(off) = (v & ~0x7ff000u) | (n << 12);
}
static void transfer_size(uint32_t off, uint32_t n) {
    uint32_t v = *reg(off); *reg(off) = (v & ~0x1ffffu) | n;
}

static int ep_config(uint8_t ep, uint16_t packet, uint8_t attributes) {
    (void)attributes;
    if (!active || ep != 0x84 || packet > 64) return -1;
    max_packet(ENDP3_CTRL, packet); transfer_size(TRANS_SIZE_ENDP3, packet);
    *reg(INT_CLR_ENDP3) = 0x3fff; *reg(INT_CTRL_ENDP3) = 0;
    *reg(INT_CTRL_ENDP3) |= 1u << 9; *reg(ENDP3_CTRL) |= 1u << 25;
    return 0;
}

static int ep_submit_in(uint8_t ep, const void *buf, uint16_t len) {
    if (!active || ep != 0x84 || len > 64) return -1;
    const uint8_t *p = (const uint8_t *)buf;
    volatile uint32_t *fifo = (volatile uint32_t *)(active->base + FIFO_ENDP3);
    for (uint16_t i = 0; i < len; i += 4) {
        uint32_t w = 0;
        for (uint16_t j = 0; j < 4 && i + j < len; ++j)
            w |= (uint32_t)p[i + j] << (8 * (3 - j));
        *fifo = w;
    }
    transfer_size(TRANS_SIZE_ENDP3, len); *reg(ENDP3_CTRL) |= 1u << 27;
    while ((*reg(INT_STS_ENDP3) & (1u << 9)) == 0) { }
    *reg(INT_CLR_ENDP3) |= 1u << 9;
    return 0;
}

static int control_reply(const void *buf, uint16_t len) {
    if (!active || len > 64) return -1;
    const uint8_t *p = (const uint8_t *)buf;
    volatile uint32_t *fifo = (volatile uint32_t *)(active->base + FIFO_ENDP0);
    for (uint16_t i = 0; i < len; i += 4) {
        uint32_t w = 0;
        for (uint16_t j = 0; j < 4 && i + j < len; ++j)
            w |= (uint32_t)p[i + j] << (8 * (3 - j));
        *fifo = w;
    }
    transfer_size(TR_SIZE_IN_ENDP0, len); *reg(ENDP0_CTRL) |= 1u << 27;
    return 0;
}
static int control_stall(void) { return -2; }
static const struct uvc_hal hal = { ep_config, ep_submit_in, control_reply, control_stall };

int sc6531e_usb_init(struct sc6531e_usb *u, uintptr_t base) {
    if (!u || !base) return -1;
    u->base = base; u->enabled = 1; u->setup_handler = 0; u->setup_ctx = 0; active = u;
    *reg(USB_CTRL) |= 1; max_packet(ENDP0_CTRL, 8);
    *reg(INT_CLR_ENDP0) |= 1u << 8; *reg(INT_CTRL_ENDP0) |= 1u << 8;
    *reg(ENDP0_CTRL) |= 1u << 28; *reg(TIMEOUT_LMT) = 15;
    return 0;
}
void sc6531e_usb_set_setup_handler(struct sc6531e_usb *u,
    int (*handler)(void *, uint8_t, uint8_t, uint16_t, uint16_t, uint16_t),
    void *ctx) {
    if (!u) return;
    u->setup_handler = handler; u->setup_ctx = ctx;
}

void sc6531e_usb_poll(struct sc6531e_usb *u) {
    if (!u || !u->enabled || !u->setup_handler) return;
    uint32_t mask = *reg(0x18);
    if (mask & (1u << 8)) {
        uint32_t lo = *reg(0x5c), hi = *reg(0x60);
        uint8_t bm = (uint8_t)lo, req = (uint8_t)(lo >> 8);
        uint16_t value = (uint16_t)(lo >> 16), index = (uint16_t)hi;
        uint16_t length = (uint16_t)(hi >> 16);
        (void)u->setup_handler(u->setup_ctx, bm, req, value, index, length);
        *reg(INT_CLR_ENDP0) = 0x3fff;
    }
    if (mask & (1u << 11)) *reg(INT_CLR_ENDP3) = 0x3fff;
}
const struct uvc_hal *sc6531e_usb_hal(void) { return &hal; }
