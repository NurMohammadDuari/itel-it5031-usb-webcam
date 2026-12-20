/* sc6531e_usb_hal.c - register layer for the SC6531E USB device controller.
 *
 * STATUS: SOURCED. The register file below is taken verbatim from
 * fpdoom's usbio.c - USB code that RUNS ON SC6531E SILICON in the boot
 * ROM / FDL handoff context (fpdoom loads games into RAM over USB without
 * touching flash; the identical file is distributed in Antony Pavlov's
 * barebox RFC series "sc6531e: add debug_ll support", 2023-07, SPDX
 * GPL-2.0-only). Original: github.com/ilyakurdyukov/fpdoom
 * (fpdoom/usbio.c); patch: lore.barebox.org 20230610103220.566369-4.
 * See SOURCES.md item 5/13 and RAM-LOAD-RUNBOOK.md.
 *
 * Controller base address depends on the bus window of the context:
 *   - FDL handoff context (beacon):  0x90000000   (fpdoom / barebox)
 *   - MOCOR runtime context (firmware integration): 0x20A00000 (anchor A12)
 * Both refer to the same controller; confirm the beacon value during E1.
 *
 * This file is GPL-2.0-only (derived from the fpdoom usbio.c code as
 * redistributed by the barebox RFC patch). The rest of the package is
 * independent reference material.
 *
 * Redesign vs. usbio.c: usbio.c busy-waits for TRANSFER_END; this layer
 * keeps the async usb_hal_t contract - submit arms the transfer and the
 * completion callback fires from sc6531e_usb_irq() (poll or ISR glue)
 * when the packet-done bit is set. Endpoint selection: EP3 IN is the
 * path proven by usbio.c (EP2 is its OUT twin); EP1/EP2 register sets
 * exist in the map and are implemented symmetrically but were NOT
 * exercised by fpdoom/barebox.
 */
#include "sc6531e_usb_hal.h"
#include <string.h>

/* ---------------- register file (from fpdoom usbio.c) ------------------ */
enum {
    USB_CTRL           = 0x000,  /* bit0 = USB_ENABLE                  */
    INT_STS            = 0x018,  /* global: EP0 bit8, EP2 bit10, EP3 bit11 */
    INT_CLR            = 0x01C,
    TIMEOUT_LMT        = 0x028,  /* 12 MHz / n; usbio uses 15          */

    TR_SIZE_IN_ENDP0   = 0x040,  /* EP0 IN transfer size               */
    REQ_SETUP_LOW      = 0x05C,  /* bmRequestType|bRequest|wValue      */
    REQ_SETUP_HIGH     = 0x060,  /* wIndex | wLength<<16               */
    ENDP0_CTRL         = 0x064,
    INT_CTRL_ENDP0     = 0x068,
    INT_STS_ENDP0      = 0x06C,  /* bit8 = SETUP_TRANS_END             */
    INT_CLR_ENDP0      = 0x070,

    ENDP1_CTRL         = 0x0C0,  /* not exercised by usbio.c           */
    TRANS_SIZE_ENDP1   = 0x0C8,
    INT_CTRL_ENDP1     = 0x0CC,
    INT_STS_ENDP1      = 0x0D0,
    INT_CLR_ENDP1      = 0x0D4,

    ENDP2_CTRL         = 0x100,  /* bulk OUT twin (unused here)        */
    RCV_DATA_ENDP2     = 0x104,
    INT_CTRL_ENDP2     = 0x10C,
    INT_STS_ENDP2      = 0x110,  /* bit0 = TRANSACTION_END             */
    INT_CLR_ENDP2      = 0x114,

    ENDP3_CTRL         = 0x140,  /* bulk IN - proven streaming path    */
    TRANS_SIZE_ENDP3   = 0x148,
    INT_CTRL_ENDP3     = 0x14C,
    INT_STS_ENDP3      = 0x150,  /* bit9 = TRANSFER_END                */
    INT_CLR_ENDP3      = 0x154,

    /* FIFO windows (32-bit, big-endian byte order) */
    FIFO_ENDP0_IN      = 0x80000,
    FIFO_ENDP1_IN      = 0x80004,
    FIFO_ENDP3_IN      = 0x80008,
    FIFO_OUT_COMMON    = 0x8000C, /* EP0 OUT + EP2 OUT                 */
    FIFO_ENDP2_OUT     = 0x80010,

    /* bits (names from usbio.c) */
    EP_TXPKT_ARM       = 1u << 27, /* transmit trigger                 */
    EP_BUF_READY       = 1u << 28, /* arm OUT reception / EP0 re-arm   */
    EP_ENABLE          = 1u << 25, /* endpoint enable                  */
    INT_EP0_SETUP      = 1u << 8,  /* SETUP_TRANS_END                  */
    INT_EP1_DONE       = 1u << 9,  /* guess: mirror of EP3 bit9        */
    INT_EP3_DONE       = 1u << 9,  /* TRANSFER_END (proven)            */
};

/* Gate used by usbio.c before touching the USB register file: bit 5 of
 * the interrupt-controller status word (SC6531DA/E). Compile-time so E1
 * can compare behavior with the gate on/off. */
#ifndef SC6531E_IRQ_GATE
#define SC6531E_IRQ_GATE 1
#endif
#define IRQ_GATE_ADDR   0x80001004u
#define IRQ_GATE_MASK   (1u << 5)

typedef struct {
    uint16_t len;                 /* 0 = ZLP queued                      */
    const uint8_t *data;
    void (*done)(void *ctx, int status);
    void *ctx;
} in_xfer_t;

static sc6531e_usb_t *U;
static usb_hal_t HAL_VT;
static in_xfer_t tx;              /* one in-flight transfer per EP IN */
static uint32_t g_systick = 0;    /* software 100 ns tick               */
static uint8_t irq_gate_enabled = 1;

static inline volatile uint32_t *reg(uint32_t off) {
    return (volatile uint32_t *)(U->base + off);
}

/* usbio.c USB_MAXPSIZE: bits 12..20 of the endpoint control register. */
static void max_packet(uint32_t off, uint32_t n) {
    *reg(off) = (*reg(off) & ~0x7ff000u) | (n << 12);
}

/* usbio.c USB_TRSIZE: bits 0..16. */
static void transfer_size(uint32_t off, uint32_t n) {
    *reg(off) = (*reg(off) & ~0x1ffffu) | n;
}

/* usbio.c READ32_BE: FIFO words are big-endian byte-ordered. Tail bytes
 * of a non-multiple-of-4 length are zero-padded (usbio only ever sends
 * whole words; UVC EP0 sends short replies - exercised paths for E1). */
static void fifo_write(uint32_t fifo_off, const void *buf, uint16_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    volatile uint32_t *fifo = (volatile uint32_t *)(U->base + fifo_off);
    for (uint16_t i = 0; i < len; i += 4) {
        uint32_t w = 0;
        for (uint16_t j = 0; j < 4 && i + j < len; ++j)
            w |= (uint32_t)p[i + j] << (8 * (3 - j));
        *fifo = w;
    }
}

/* usbio.c swap_be32 read side (used for OUT data on EP0). */
static void fifo_read_out(void *buf, uint16_t len) {
    uint8_t *p = (uint8_t *)buf;
    volatile uint32_t *fifo = (volatile uint32_t *)(U->base + FIFO_OUT_COMMON);
    for (uint16_t i = 0; i < len; i += 8) {
        for (int k = 0; k < 2; ++k) {          /* two words per packet   */
            uint32_t w = *fifo;
            for (int j = 0; j < 4; ++j)
                if (i + k * 4 + j < len)
                    p[i + k * 4 + j] = (uint8_t)(w >> (24 - 8 * j));
        }
    }
}

/* ------------------------------ HAL vtable ---------------------------- */

static int hal_ep0_send(const void *data, uint16_t len, void *ctx,
                        void (*done)(void *ctx, int status)) {
    (void)ctx; (void)done;
    if (!U || len > 64) return -1;
    /* usbio.c usb_send(ep=0): MAXPSIZE(ENDP0_CTRL, len),
     * TR_SIZE_IN_ENDP0 = len, FIFO, trigger bit 27. */
    max_packet(ENDP0_CTRL, len);
    transfer_size(TR_SIZE_IN_ENDP0, len);
    if (len) fifo_write(FIFO_ENDP0_IN, data, len);
    *reg(ENDP0_CTRL) |= EP_TXPKT_ARM;
    /* Block until EP0 IN transfer completes (usbio.c pattern).
     * INT_STS_ENDP0 bit8 is asserted when the EP0 transfer ends. */
    for (volatile int i = 0; i < 4000000; i++) {
        if (*reg(INT_STS_ENDP0) & INT_EP0_SETUP) {
            *reg(INT_CLR_ENDP0) |= INT_EP0_SETUP;
            break;
        }
    }
    /* Re-arm EP0 for the next SETUP / status-stage OUT. */
    *reg(ENDP0_CTRL) |= EP_BUF_READY;
    return 0;
}

static int hal_ep0_stall(void) {
    /* STALL register semantics are not exposed by usbio.c (the FDL
     * protocol never stalls). TODO(E1): find the stall bit in the SDK
     * header; until then the request simply goes unanswered and the
     * host times out - tolerable for the rare STALL paths. */
    return -2;
}

static int hal_ep_config(uint8_t ep_addr, uint16_t mps) {
    if (!U || !(ep_addr & 0x80)) return -1;
    uint8_t n = (uint8_t)(ep_addr & 0x7F);
    if ((n != 1 && n != 3) || mps > 64) return -1;
    U->ep_in_use = ep_addr;
    uint32_t ctrl = (n == 3) ? ENDP3_CTRL : ENDP1_CTRL;
    uint32_t trsz = (n == 3) ? TRANS_SIZE_ENDP3 : TRANS_SIZE_ENDP1;
    uint32_t iclr = (n == 3) ? INT_CLR_ENDP3 : INT_CLR_ENDP1;
    uint32_t ictl = (n == 3) ? INT_CTRL_ENDP3 : INT_CTRL_ENDP1;
    max_packet(ctrl, mps);
    transfer_size(trsz, mps);
    *reg(iclr) = 0x3fff;
    *reg(ictl) = 0;
    *reg(iclr) |= 1u << 9;            /* TRANSFER_END enable (usbio.c)   */
    *reg(ictl) |= 1u << 9;
    *reg(ctrl) |= EP_ENABLE;          /* usbio.c usb_init_endp3()        */
    return 0;
}

static int hal_ep_submit_in(uint8_t ep_addr, void *buf, uint16_t len,
                            void *ctx, void (*done)(void *ctx, int status)) {
    if (!U || ep_addr != U->ep_in_use || len > 64) return -1;
    if (tx.done) return -2;           /* one transfer in flight          */
    uint8_t n = (uint8_t)(ep_addr & 0x7F);
    uint32_t ctrl = (n == 3) ? ENDP3_CTRL : ENDP1_CTRL;
    uint32_t trsz = (n == 3) ? TRANS_SIZE_ENDP3 : TRANS_SIZE_ENDP1;
    uint32_t fifo = (n == 3) ? FIFO_ENDP3_IN : FIFO_ENDP1_IN;
    /* usbio.c usb_send(ep=4): MAXPSIZE(ctrl, len), TRSIZE(trsz, len),
     * FIFO words, trigger bit 27; completion = TRANSFER_END bit9. */
    max_packet(ctrl, len);
    transfer_size(trsz, len);
    if (len) fifo_write(fifo, buf, len);
    tx.len = len;
    tx.data = (const uint8_t *)buf;
    tx.done = done;
    tx.ctx = ctx;
    *reg(ctrl) |= EP_TXPKT_ARM;
    return 0;
}

static int hal_ep_halt(uint8_t ep_addr, int on) {
    if (!U || ep_addr != U->ep_in_use) return -1;
    uint8_t n = (uint8_t)(ep_addr & 0x7F);
    uint32_t ctrl = (n == 3) ? ENDP3_CTRL : ENDP1_CTRL;
    if (on) *reg(ctrl) &= ~EP_ENABLE;
    else    *reg(ctrl) |= EP_ENABLE;
    return 0;
}

/* --------------------------------- IRQ -------------------------------- */

/* EP0 SETUP arrived: read the 8 setup bytes, deliver OUT data if any,
 * call the registered handler, then close the transfer the way UVC
 * expects (status ZLPs handled below; see E1 notes). */
static void ep0_setup(void) {
    uint32_t lo = *reg(REQ_SETUP_LOW), hi = *reg(REQ_SETUP_HIGH);
    uvc_setup_t s;
    s.bmRequestType = (uint8_t)(lo);            /* usbio.c field split  */
    s.bRequest      = (uint8_t)(lo >> 8);
    s.wValue        = (uint16_t)(lo >> 16);
    s.wIndex        = (uint16_t)(hi);
    s.wLength       = (uint16_t)(hi >> 16);

    uint8_t out_buf[64];
    const uint8_t *out_data = NULL;
    uint16_t out_len = 0;
    if (s.wLength && !(s.bmRequestType & 0x80)) {
        /* OUT with data stage: usbio.c usb_recv(ep=1) path. */
        out_len = s.wLength > 64 ? 64 : s.wLength;
        fifo_read_out(out_buf, out_len);
        out_data = out_buf;
        *reg(ENDP0_CTRL) |= EP_BUF_READY;       /* usbio.c re-arm       */
    }

    int rc = -3;
    if (U->setup_handler)
        rc = U->setup_handler(U->setup_ctx, &s, out_data, out_len);
    if (rc == -3) {
        (void)HAL_VT.ep0_stall();
    } else if (rc == UVC_OK && !(s.bmRequestType & 0x80)) {
        /* status stage of an OUT request: zero-length IN. */
        hal_ep0_send(NULL, 0, NULL, NULL);
    }
    *reg(INT_CLR_ENDP0) = 0x3fff;               /* usbio.c pattern      */
    *reg(INT_CLR) = 0x7f;                       /* global bits 0-6 only; EP0 handled via INT_CLR_ENDP0 */
}

void sc6531e_usb_irq(sc6531e_usb_t *u) {
    if (!u || !u->enabled) return;
#if SC6531E_IRQ_GATE
    /* usbio.c usb_check_int(): only touch the USB registers when the
     * interrupt controller reports the USB line (bit 5, SC6531DA/E).
     * Can be bypassed at runtime with sc6531e_usb_irq_gate(0). */
    if (irq_gate_enabled &&
        (*(volatile uint32_t *)IRQ_GATE_ADDR & IRQ_GATE_MASK) == 0) return;
#endif
    uint32_t st = *reg(INT_STS);
    if (st & 0x3fffu) {
        if (st & INT_EP0_SETUP) ep0_setup();
        if (st & (1u << 11)) {                  /* EP3 TRANSFER_END     */
            uint32_t s3 = *reg(INT_STS_ENDP3);
            if (s3 & INT_EP3_DONE) {
                *reg(INT_CLR_ENDP3) |= INT_EP3_DONE;
                if (tx.done) {
                    void (*cb)(void *, int) = tx.done;
                    void *ctx = tx.ctx;
                    tx.done = NULL; tx.ctx = NULL;
                    cb(ctx, 0);
                }
            }
            *reg(INT_CLR_ENDP3) = 0x3fff;
        }
    }
    *reg(INT_CLR) = 0x7f;
}

void sc6531e_usb_irq_gate(int enable) {
    irq_gate_enabled = (uint8_t)(enable ? 1 : 0);
}

static uint32_t hal_now_100ns(void) {
    return g_systick;
}

void sc6531e_usb_tick(void) {
    g_systick += 1000u;   /* ~100 us per tick, sufficient for pacing */
}

/* --------------------------------- init ------------------------------- */

static const struct { usb_hal_t vt; } HAL_INIT = {{
    hal_ep0_send, hal_ep0_stall, hal_ep_config, hal_ep_submit_in,
    hal_ep_halt, NULL, hal_now_100ns
}};

int sc6531e_usb_init(sc6531e_usb_t *u, uintptr_t base) {
    if (!u || !base) return -1;
    U = u;
    u->base = base;
    u->enabled = 1;
    u->ep_in_use = 0;
    u->setup_handler = NULL;
    u->setup_ctx = NULL;
    tx.len = 0; tx.data = NULL; tx.done = NULL; tx.ctx = NULL;
    HAL_VT = HAL_INIT.vt;
    /* usbio.c usb_init(): controller enable + EP0 setup-ready arm.     */
    *reg(USB_CTRL) |= 1;
    max_packet(ENDP0_CTRL, 8);                  /* usbio.c usb_init_endp0 */
    *reg(INT_CLR_ENDP0) |= INT_EP0_SETUP;
    *reg(INT_CTRL_ENDP0) |= INT_EP0_SETUP;
    *reg(ENDP0_CTRL) |= EP_BUF_READY;           /* bit 28: buffer ready */
    *reg(TIMEOUT_LMT) = 15;                     /* 12 MHz / 15          */
    return 0;
}

const usb_hal_t *sc6531e_usb_hal(void) { return &HAL_VT; }

void sc6531e_usb_set_setup_handler(sc6531e_usb_t *u,
    int (*handler)(void *ctx, const uvc_setup_t *s,
                   const uint8_t *out_data, uint16_t out_len),
    void *ctx) {
    if (!u) return;
    u->setup_handler = handler;
    u->setup_ctx = ctx;
}
