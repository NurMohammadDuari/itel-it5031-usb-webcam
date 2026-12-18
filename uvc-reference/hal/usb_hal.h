/* usb_hal.h - hardware contract the UVC layer needs from a USB device HAL.
 *
 * The model is asynchronous: submit returns immediately, completion is
 * reported by callback (from ISR or task context, HAL's choice). No
 * busy-wait polling inside submit - the previous toolkit draft spun on
 * an interrupt status register, which is unsafe under an RTOS.
 */
#ifndef USB_HAL_H
#define USB_HAL_H

#include <stdint.h>

typedef struct usb_hal {
    /* Queue an EP0 IN data stage. Buffer must remain valid until
     * completion callback (copy into HAL/DMA memory if needed). */
    int (*ep0_send)(const void *data, uint16_t len, void *ctx,
                    void (*done)(void *ctx, int status));

    /* Abort a class request: EP0 STALL. */
    int (*ep0_stall)(void);

    /* Configure a non-zero endpoint (ep_addr: bit7 = IN). */
    int (*ep_config)(uint8_t ep_addr, uint16_t max_packet);

    /* Queue one IN transfer (<= max_packet bytes). Completion callback
     * receives ctx and status (0 = ACKed by host, negative = error). */
    int (*ep_submit_in)(uint8_t ep_addr, void *buf, uint16_t len, void *ctx,
                        void (*done)(void *ctx, int status));

    /* Set/clear an endpoint halt (used on streaming abort). */
    int (*ep_halt)(uint8_t ep_addr, int on);

    /* Bus state hooks (may be NULL):
     *  - reset:    USB bus reset seen; UVC layer re-inits stream state
     *  - suspend / resume: power policy                          */
    void (*bus_reset)(void);

    /* Free-running 100 ns tick for frame pacing; NULL disables pacing.
     * Wrap-safe comparison must be used by callers. */
    uint32_t (*now_100ns)(void);
} usb_hal_t;

#endif /* USB_HAL_H */
