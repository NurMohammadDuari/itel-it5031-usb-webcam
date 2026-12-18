#pragma once
#include <stdint.h>
#include "uvc_device.h"

/* SC6531E/SC6530 controller layout recovered from public fpdoom USB code.
 * This is a porting layer, not a permission to write the phone. */
struct sc6531e_usb {
    uintptr_t base;
    uint8_t enabled;
    int (*setup_handler)(void *ctx, uint8_t bm, uint8_t req,
                         uint16_t value, uint16_t index, uint16_t length);
    void *setup_ctx;
};

int sc6531e_usb_init(struct sc6531e_usb *u, uintptr_t base);
void sc6531e_usb_poll(struct sc6531e_usb *u);
void sc6531e_usb_set_setup_handler(struct sc6531e_usb *u,
    int (*handler)(void *, uint8_t, uint8_t, uint16_t, uint16_t, uint16_t),
    void *ctx);
const struct uvc_hal *sc6531e_usb_hal(void);
