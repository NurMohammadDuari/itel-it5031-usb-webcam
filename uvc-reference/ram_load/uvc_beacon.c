/* uvc_beacon.c - RAM-resident UVC "beacon" payload for the IT5031.
 *
 * PURPOSE: the first-hardware milestone (INTEGRATION.md W7 step 2 =
 * experiment E1 in RAM-LOAD-RUNBOOK.md). It is loaded through boot ROM
 * download mode (1782:4D00) with spd_dump as the second FDL stage - the
 * same RAM slot the firmware's own FDL2 uses (0x14000000 on SC6531E) -
 * and then runs purely from RAM. NO FLASH WRITE IS INVOLVED anywhere in
 * this experiment; recovery is a battery replug.
 *
 * The beacon re-initializes the USB controller with the UVC descriptor
 * set and streams a synthetic MJPEG frame in a loop, which validates:
 *   1. the SC6531E UDC register map in ../hal/sc6531e_usb_hal.c
 *      (UNVERIFIED - this experiment is exactly the vehicle that
 *      verifies it; controller base 0x20A00000 is verified, A12),
 *   2. the 161-byte UVC descriptor set against real host drivers,
 *   3. the 34-byte UVC 1.1 probe/commit negotiation end to end,
 *   4. MJPEG bulk packetization (FID/EOF/ZLP) under usbmon.
 *
 * STATUS: SKELETON - never run on the device. Startup code (vector
 * table at 0x14000000, C runtime init, stack setup) must come from the
 * platform SDK or a minimal startup stub the integrator writes; this
 * file provides the payload main loop and glue only. It is syntax-
 * checked for the target via host_test/Makefile (-DIT5031_TARGET).
 */
#include "../uvc/uvc.h"
#include "../uvc/uvc_ctrl.h"
#include "../uvc/uvc_stream.h"
#include "../uvc/uvc_desc.h"
#include "../hal/usb_hal.h"
#include "../hal/sc6531e_usb_hal.h"

#ifdef IT5031_TARGET

/* Generated real JPEG frame (tools/make_test_jpeg.py). If the file is
 * missing after a clean checkout, run that generator first; a beacon
 * without it would stream an empty (SOI/EOI-only) JPEG. */
#include "testframe.h"

static sc6531e_usb_t g_usb;
static uvc_ctrl_t    g_ctrl;
static uvc_stream_t  g_stream;
static const usb_hal_t *g_hal;

/* EP0 setup dispatch: same shape as the glue's webcam_ep0_dispatch(),
 * minus the RTOS bits the beacon does not have. */
static int beacon_ep0(void *ctx, const uvc_setup_t *s,
                      const uint8_t *out_data, uint16_t out_len) {
    (void)ctx;
    int rc = uvc_control_request(&g_ctrl, s,
                                 (out_data && out_len) ? out_data : NULL);
    if (rc != UVC_OK) return rc;
    if (g_ctrl.streaming && !g_stream.active)
        uvc_stream_start(&g_stream, &g_ctrl.commit);
    if (!g_ctrl.streaming && g_stream.active)
        uvc_stream_stop(&g_stream);
    return rc;
}

/* Payload entry. Rename/wrap to the SDK's C entry convention (e.g. main()
 * after the startup stub has set up stacks and zeroed .bss). */
int beacon_main(void) {
    /* Bring up the UDC. Base = 0x90000000, the bus window fpdoom and
     * barebox use for the same controller in the boot ROM / FDL
     * handoff context (the MOCOR runtime maps it at 0x20A00000,
     * anchor A12 - see hal/sc6531e_usb_hal.h). Register map is
     * SOURCED from fpdoom/barebox; the few unknowns (STALL bit,
     * status-stage details) are exercised by this experiment. */
    if (sc6531e_usb_init(&g_usb, 0x90000000u) != UVC_OK) return 1;
    g_hal = sc6531e_usb_hal();

    /* Bypass the interrupt-controller gate until verified on this shell.
     * Re-enable with sc6531e_usb_irq_gate(1) if the gate works. */
    sc6531e_usb_irq_gate(0);

    uvc_control_init(&g_ctrl, g_hal);
    uvc_stream_init(&g_stream, g_hal, UVC_EP_ADDR);
    sc6531e_usb_set_setup_handler(&g_usb, beacon_ep0, NULL);

    /* Claim EP1 IN bulk (same physical endpoint the U-Disk function
     * uses; modes are mutually exclusive). */
    if (g_hal->ep_config(UVC_EP_ADDR, UVC_EP_MPS) != UVC_OK) return 2;

    /* Polled bring-up loop: serve setup packets and stream the test
     * frame whenever the host has committed. On a working port this
     * becomes an ISR + task split (see board/it5031_glue.c for the
     * RTOS-shaped version). */
    for (;;) {
        sc6531e_usb_tick();
        sc6531e_usb_irq(&g_usb);
        if (g_stream.active && uvc_stream_idle(&g_stream)) {
            (void)uvc_stream_submit_frame(&g_stream, UVC_TEST_JPEG,
                                          UVC_TEST_JPEG_LEN, NULL);
        }
        /* Cooperative yield: prevent the poll loop from starving the
         * USB controller between IRQ passes. */
        for (volatile int i = 0; i < 1000; i++)
            __asm volatile ("nop");
    }
    return 0;                                     /* unreachable */
}

#endif /* IT5031_TARGET */
