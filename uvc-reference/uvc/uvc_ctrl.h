/* uvc_ctrl.h - EP0 class-request engine + UVC control/state ownership. */
#ifndef UVC_CTRL_H
#define UVC_CTRL_H

#include "uvc.h"
#include "../hal/usb_hal.h"

typedef struct uvc_ctrl {
    const usb_hal_t *hal;
    uvc_streaming_control_t probe;   /* last SET_CUR(PROBE) */
    uvc_streaming_control_t commit;  /* last SET_CUR(COMMIT) */
    uint8_t  streaming;              /* commit active */
    uint8_t  power_mode;             /* VC power mode (0/1) */
    uint8_t  error_code;             /* last error, cleared on read */
    uint8_t  phase_out_pending;      /* OUT data stage expected */
    uint8_t  phase_out_cs;           /* CS of that OUT stage */
} uvc_ctrl_t;

/* Call from the device's EP0 setup handler. Returns:
 *   UVC_OK        - reply queued via hal->ep0_send / handled
 *   UVC_ERR_STALL - caller must STALL the request
 *   negative      - other error (caller logs)                    */
int uvc_control_request(uvc_ctrl_t *c, const uvc_setup_t *s,
                        const uint8_t *out_data /* data stage for OUT, may
                                                   be NULL if HAL delivers
                                                   later; see *_data() */);

/* For controllers that deliver the OUT data stage asynchronously, call
 * this when the data arrives (phase_out_pending == 1). */
int uvc_control_out_data(uvc_ctrl_t *c, const uint8_t *data, uint16_t len);

/* Bus reset: clear streaming state (host will re-probe). */
void uvc_control_reset(uvc_ctrl_t *c);

/* Initialize negotiation defaults from the descriptor set. */
int uvc_control_init(uvc_ctrl_t *c, const usb_hal_t *hal);

#endif /* UVC_CTRL_H */
