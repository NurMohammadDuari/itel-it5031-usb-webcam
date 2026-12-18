/* it5031_glue.c - wiring plan between the UVC layer, the SC6531E USB HAL
 * and the IT5031 camera stack. COMPILES ONLY FOR THE TARGET (this file
 * is syntax-checked with -DIT5031_TARGET but is not linked into the host
 * tests - the real SDK symbols below must come from the MOCOR build).
 *
 * WIRING MAP (work items W1-W7 from the feasibility report, table 7-1):
 *
 *  W1  descriptors: uvc_desc.c provides the static video configuration.
 *      Integration = extend the provider at IT5031_DESC_PROVIDER
 *      (kern 0x04015FE4): add case for a new device-descriptor mode
 *      (new PID) + serve the 161-byte configuration through one of the
 *      runtime slots at IT5031_CONFIG_SLOTS (bump the 0x37 cap).
 *
 *  W2  class requests: the EP0 setup handler below dispatches into
 *      uvc_control_request(). It must be hooked where the USB driver
 *      (init region @0x042C9D10 image) handles non-standard requests -
 *      currently none exist (verified absence), so a hook site has to
 *      be added in the driver's setup dispatch.
 *
 *  W3  endpoint claim: call uvc_stream_init(..., WEBCAM_EP_ADDR) after
 *      hal_ep_config() arms the endpoint; the EP name table at
 *      IT5031_EP_NAME_TABLE shows the controller model ep0..ep9.
 *
 *  W4  frame pump: webcam_frame_ready() below is called by the MJPEG
 *      encode-completion path (MJPG_ENC queue owner, CAPN entry 281 /
 *      user.bin 0x119850). The frame buffer is borrowed under the IMG
 *      mutex pool handles (IT5031_IMG_MUTEX_POOL) and released in the
 *      frame_done callback.
 *
 *  W5  mode plumbing: add a new service message ID to the table at
 *      kern 0xF320 (collision-check against 0x404..0x40A, 0x40E, 0x40F,
 *      0x411) and a mode value that the descriptor provider and the USB
 *      application selector both accept. The UI-side "PC Camera" string
 *      already exists (rsrc.bin entry 187, offset 0xBB634); the menu
 *      currently offers only Charging + U-Disk because the transport
 *      does not exist - adding it is NOT a resource edit.
 *
 *  W6/W7 are outside this code: container rebuild + RAM-load validation
 *  (see INTEGRATION.md). NOTHING HERE HAS BEEN RUN ON THE DEVICE.
 */
#include "it5031_glue.h"

#ifdef IT5031_TARGET

#include "../uvc/uvc.h"
#include "../uvc/uvc_ctrl.h"
#include "../uvc/uvc_stream.h"
#include "../hal/usb_hal.h"

/* ---- SDK symbols the integrator must bind (do NOT guess addresses) ----
 * Signatures below follow the MOCOR conventions recovered during the
 * analysis; confirm them in the SDK headers before linking. */
extern int  COS_SendEvent(void *tcb, uint32_t event, uint32_t flags,
                          uint32_t prio);              /* queue primitives */
extern int  IMG_GetFrameMutex(void);                    /* user.bin 0x8B7E chain */
extern int  IMG_ReleaseFrameMutex(void);
extern int  MJPG_EncodeFrame(const uint8_t *raw, uint8_t *jpeg,
                             uint32_t *len);            /* entry-281 wrapper */
extern void *SEMA_Obtain(uint32_t sem, uint32_t timeout);
extern int   SEMA_Release(uint32_t sem);

static uvc_ctrl_t   g_ctrl;
static uvc_stream_t g_stream;
static const usb_hal_t *g_hal;

/* MJPEG encode completion: called with the finished frame. */
static void on_frame_done(void *ctx, const uint8_t *frame) {
    (void)ctx; (void)frame;
    /* release the IMG buffer back to the pool here (W4) */
    IMG_ReleaseFrameMutex();
}

int webcam_setup(const usb_hal_t *hal) {
    if (!hal) return -1;
    g_hal = hal;
    uvc_control_init(&g_ctrl, hal);
    uvc_stream_init(&g_stream, hal, WEBCAM_EP_ADDR);
    g_stream.frame_done = on_frame_done;
    hal->ep_config(WEBCAM_EP_ADDR, 64);
    return 0;
}

/* Commit arrived on EP0: switch the pump on. */
void webcam_on_commit(const uvc_streaming_control_t *c) {
    uvc_stream_start(&g_stream, c);
}

void webcam_on_stop(void) {
    uvc_stream_stop(&g_stream);
}

/* Call from the MJPEG encoder-completion task context (W4). */
int webcam_frame_ready(const uint8_t *jpeg, uint32_t len) {
    return uvc_stream_submit_frame(&g_stream, jpeg, len, NULL);
}

/* EP0 dispatch hook (W2): install where the USB driver sees setup
 * packets after the video mode is selected. */
int webcam_ep0_dispatch(void *ctx, const uvc_setup_t *s,
                        const uint8_t *out_data, uint16_t out_len) {
    (void)ctx; (void)out_len;
    int rc = uvc_control_request(&g_ctrl, s, out_data);
    if (rc == UVC_OK && g_ctrl.streaming && !g_stream.active)
        uvc_stream_start(&g_stream, &g_ctrl.commit);
    if (rc == UVC_OK && !g_ctrl.streaming && g_stream.active)
        uvc_stream_stop(&g_stream);
    return rc;
}

#endif /* IT5031_TARGET */
