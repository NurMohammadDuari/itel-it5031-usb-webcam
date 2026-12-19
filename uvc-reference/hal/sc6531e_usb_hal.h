/* sc6531e_usb_hal.h - register-level USB device HAL for SC6531E.
 *
 * STATUS: SOURCED (2026-12-18). The register map is now taken from
 * fpdoom's usbio.c - USB device code proven on SC6531E silicon in the
 * boot ROM / FDL handoff context (github.com/ilyakurdyukov/fpdoom, also
 * distributed verbatim in Antony Pavlov's barebox RFC series, SPDX
 * GPL-2.0-only). The implementation file is GPL-2.0-only accordingly;
 * confirm the remaining unknowns (STALL bit, EP0 status-stage bits,
 * controller base in this phone's bus window) during experiment E1.
 *
 * Controller base address is context-dependent:
 *   - FDL handoff context (the beacon):   0x90000000  (fpdoom/barebox)
 *   - MOCOR runtime context (firmware):   0x20A00000  (anchor A12)
 */
#ifndef SC6531E_USB_HAL_H
#define SC6531E_USB_HAL_H

#include "usb_hal.h"
#include "../uvc/uvc.h"

typedef struct sc6531e_usb {
    uintptr_t base;                   /* 0x90000000 (FDL ctx) or 0x20A00000 (MOCOR) */
    uint8_t   enabled;
    uint8_t   ep_in_use;              /* 0x83 (proven) or 0x81               */
    /* EP0 setup entry point (called by the ISR glue / poll loop) */
    int (*setup_handler)(void *ctx, const uvc_setup_t *s,
                         const uint8_t *out_data, uint16_t out_len);
    void *setup_ctx;
} sc6531e_usb_t;

/* Bring up the controller, install the HAL vtable, return the vtable. */
int  sc6531e_usb_init(sc6531e_usb_t *u, uintptr_t base);
const usb_hal_t *sc6531e_usb_hal(void);

/* Polled IRQ entry: call from the platform's USB interrupt (or a fast
 * poll loop during bring-up) - reads status, dispatches EP0 setup and
 * bulk-IN completions. */
void sc6531e_usb_irq(sc6531e_usb_t *u);

/* Bypass or re-enable the interrupt-controller gate (bit 5 of
 * IRQ_GATE_ADDR). Call sc6531e_usb_irq_gate(0) if the gate blocks all
 * USB interrupts on this shell; re-enable with sc6531e_usb_irq_gate(1)
 * once verified. */
void sc6531e_usb_irq_gate(int enable);

/* Advance the software 100 ns tick used for UVC frame pacing. Call from
 * the main poll loop. */
void sc6531e_usb_tick(void);

void sc6531e_usb_set_setup_handler(sc6531e_usb_t *u,
    int (*handler)(void *ctx, const uvc_setup_t *s,
                   const uint8_t *out_data, uint16_t out_len),
    void *ctx);

#endif /* SC6531E_USB_HAL_H */
