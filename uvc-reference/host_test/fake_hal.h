/* fake_hal.h - host-test HAL: records traffic, optional manual pump. */
#ifndef FAKE_HAL_H
#define FAKE_HAL_H

#include "../hal/usb_hal.h"
#include <stdint.h>

#define FAKE_MAX_RECORDS 512
#define FAKE_MAX_REPLY   256

typedef struct fake_record {
    uint8_t  buf[64];
    uint16_t len;
    uint8_t  ep;
} fake_record_t;

typedef struct fake_hal {
    usb_hal_t vt;
    fake_record_t submits[FAKE_MAX_RECORDS]; int submit_count;
    fake_record_t replies[FAKE_MAX_RECORDS]; int reply_count;
    int stall_count;
    int config_calls; uint8_t config_ep; uint16_t config_mps;
    int halt_calls;  int halt_state;
    int fail_submit;                       /* when 1, submit returns error */
    int manual_mode;                       /* 1: completions need pump()  */
    uint32_t tick_100ns;                   /* fake clock                  */
} fake_hal_t;

void fake_hal_init(fake_hal_t *h, int manual_mode);
/* Drain pending completions (manual mode). Returns number drained. */
int fake_hal_pump(fake_hal_t *h);
/* Advance fake clock by 100 ns units. */
void fake_hal_tick(fake_hal_t *h, uint32_t delta);

#endif /* FAKE_HAL_H */
