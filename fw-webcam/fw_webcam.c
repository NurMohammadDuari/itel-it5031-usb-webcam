/* fw_webcam.c - flash-resident webcam-mode payload for the IT5031.
 *
 * Firmware-side implementation of the W1-W3 descriptor layer
 * (INTEGRATION.md). Linked at 0x003AEBE4, executed IN PLACE from the NOR
 * flash mirror (SC6531E maps CS0 at 0x00000000; ps.bin proves XIP). The
 * payload occupies the erased run 0x3AEBE4-0x3AFC00 before the
 * sparse-record cluster at 0x3AFC00 - no firmware container is
 * re-encoded (see tools/build_flash_image.py for the only bytes that
 * change).
 *
 * HOOK CHAIN (one hook, everything else stays stock):
 *
 *   1. tools/build_flash_image.py rewrites ONE call in ps.bin: the
 *      `bl 0x2D11C` at 0xF96C (the runtime CAPN entry reader - the
 *      single caller of the LZMA decoder) now calls fw_hook_entry
 *      through an 8-byte ARM veneer placed in free flash inside ps.bin.
 *   2. fw_hook_entry preserves r0-r3/r12/lr, runs fw_tick(), then
 *      tail-jumps to the ORIGINAL decoder: boot and every resource
 *      read behave exactly as shipped.
 *   3. The first trigger call happens when the RTOS reads its first
 *      CAPN resource entry, i.e. after kern/user/rsrc are decompressed.
 *      fw_tick() -> fw_install_try() verifies every expected word and
 *      then rewrites ONE word: dispatch-table entry [2] at kern
 *      0x0400E470 (T_COM_MAINHANDLER ops) -> fw_provider_entry.
 *   4. From then on, whenever the USB mode word (init RAM 0x042CF18C,
 *      the value A8's probes test) equals fw_mode_value, the stock EP0
 *      dispatcher serves the full UVC 1.1 descriptor set from this
 *      payload through the SAME reply helper the stock provider uses
 *      (kern 0x4008770, r0=data, r1=length). Every other mode tail-jumps
 *      to the untouched stock provider. The phone is a normal phone -
 *      only the USB identity of one selectable mode changes.
 *
 * FAIL-SAFE RULES:
 *   - a patch is applied only if EVERY expected word matched first;
 *   - any mismatch sets state.abort; nothing else is ever touched;
 *   - ALL payload state (.fwram) lives at the end of the entry-5 zero
 *     block (0x043BF800, 64 KiB zeroed by the init table) and must read
 *     virgin-zero on first use - otherwise the payload disarms itself.
 *
 * COMPLETE HERE: device/config/string serving (PID 0x4D04), mode gating,
 * install engine, test MJPEG frame, EP3-IN pump + UVC 1.1 probe/commit
 * engine (compiled; brought up by fw_stream_bringup()).
 * NEEDS THE DEVICE (W7 step 5): the class-request hook site inside the
 * MOCOR EP0 dispatcher (its register map differs from usbio.c, so the
 * SETUP dispatch is not statically identifiable from the dump; the
 * handler + pump are ready and the wiring is documented).
 *
 * SPDX-License-Identifier: MIT
 */

#include "../uvc-reference/uvc/uvc.h"
#include "../uvc-reference/uvc/uvc_ctrl.h"
#include "../uvc-reference/uvc/uvc_stream.h"
#include "../uvc-reference/uvc/uvc_desc.h"
#include "../uvc-reference/hal/usb_hal.h"
#include "../uvc-reference/hal/sc6531e_usb_hal.h"

/* ------------- stock code/data (verified read-only facts) ------------- */

#ifndef FW_MODE_VALUE
#define FW_MODE_VALUE 1          /* stage word that becomes the webcam  */
#endif
#define A7_SIG         0x04015FE4u   /* stock provider entry            */
#define A7_SIG_WORD    0xE92D4038u   /* push {r3,r4,r5,lr}              */
#define OPS_PROVIDER   0x0400E470u   /* dispatch table entry [2]        */
#define STOCK_PROVIDER 0x04015FE4u
#define EP0_SEND       0x04008770u   /* r0=data, r1=len EP0 sender      */
#define LZMA_DEC       0x0002D11Cu   /* ps.bin LZMA decoder (hook tail) */
#define MODE_STATE     0x042CF18Cu   /* halfword stage/mode (A8 source) */

/* asm-stringified constants (GAS operands render C values unreliably) */
#define STR2(x) #x
#define STR(x) STR2(x)

typedef unsigned int u32;

static inline void w32(u32 a, u32 v) { *(volatile u32 *)a = v; }
static inline u32  r32(u32 a)        { return *(volatile u32 *)a; }
static inline u32  rh16(u32 a)       { return *(volatile unsigned short *)a; }

/* ---------------- ALL runtime state lives in .fwram ------------------- */
/* Linker places .fwram (NOLOAD) at 0x043BF800 - inside the 64 KiB block
 * the init table's entry 5 zeroes before any code runs. Everything must
 * be virgin-zero on first use or the payload disarms itself.             */

struct fw_state {
    u32 magic;      /* 'WCM1' once installed                        */
    u32 installed;  /* 1 = dispatch table patched                   */
    u32 abort;      /* 1 = a verify failed; never patch anything    */
    u32 calls;      /* trigger call counter (diagnostics)           */
    u32 mode_value; /* stage word that activates the webcam         */
    u32 dev_ptr;    /* flash ptr: 18-byte device descriptor         */
    u32 cfg_ptr;    /* flash ptr: 161-byte configuration descriptor */
    u32 str_len;    /* scratch: string length for the asm wrapper   */
    u32 reserved[4];
};

#define FWRAM __attribute__((section(".fwram"), used))

static FWRAM struct fw_state fw_state;
static FWRAM sc6531e_usb_t g_usb;
static FWRAM uvc_ctrl_t    g_ctrl;
static FWRAM uvc_stream_t  g_stream;
static FWRAM const usb_hal_t *g_hal;
static FWRAM u32 g_stream_ready;

static const unsigned char test_jpeg[] = {
#include "testframe_small.inc"
};
#define TEST_JPEG_LEN ((int)sizeof(test_jpeg))

/* ---------------- provider wrapper (dispatch table entry [2]) --------- */
/* ABI = stock provider: r0 arg, r1 = (type<<8)|index, r2 arg, r3 = len.
 * Our mode  -> ep0_send(min(r3, desc_len), our flash descriptor)
 * other mode-> tail-call the untouched stock provider.                  */

__attribute__((naked, noinline, used, section(".text.fwprov")))
void fw_provider_entry(void) {
    __asm volatile (
        ".arm\n"
        "push {r4, r5, lr}\n"
        "mov  r4, r3\n"                    /* requested length          */
        "ldr  r5, =" STR(MODE_STATE) "\n"
        "ldrh r5, [r5]\n"
        "ldr  r3, =fw_state\n"
        "ldr  r3, [r3, #16]\n"             /* fw_state.mode_value       */
        "cmp  r5, r3\n"
        "bne  fw_stock_path\n"
        "mov  r5, r1, lsl #16\n"
        "and  r5, r5, #0x0000FF00\n"
        "mov  r5, r5, lsr #8\n"            /* r5 = descriptor type      */
        "cmp  r5, #1\n"
        "beq  fw_serve_device\n"
        "cmp  r5, #2\n"
        "beq  fw_serve_config\n"
        "cmp  r5, #3\n"
        "beq  fw_serve_string\n"
        "b    fw_stock_path\n"
    "fw_serve_device:\n"
        "ldr  r0, =fw_state\n"
        "ldr  r0, [r0, #20]\n"             /* fw_state.dev_ptr          */
        "mov  r1, #18\n"
        "cmp  r4, r1\n"
        "movlo r1, r4\n"
        "b    fw_send_reply\n"
    "fw_serve_config:\n"
        "ldr  r0, =fw_state\n"
        "ldr  r0, [r0, #24]\n"             /* fw_state.cfg_ptr          */
        "mov  r1, #161\n"
        "cmp  r4, r1\n"
        "movlo r1, r4\n"
        "b    fw_send_reply\n"
    "fw_serve_string:\n"
        "and  r0, r1, #0xFF\n"
        "mov  r1, r4\n"
        "bl   fw_string_lookup\n"          /* r0 = ptr, str_len set     */
        "cmp  r0, #0\n"
        "beq  fw_stock_path2\n"
        "ldr  r1, =fw_state\n"
        "ldr  r1, [r1, #28]\n"             /* fw_state.str_len          */
        "b    fw_send_reply\n"
    "fw_stock_path2:\n"
    "fw_stock_path:\n"
        "pop  {r4, r5, lr}\n"
        "ldr  pc, [pc, #-4]\n"
        ".word " STR(STOCK_PROVIDER) "\n"
    "fw_send_reply:\n"
        "pop  {r4, r5, lr}\n"
        "ldr  pc, [pc, #-4]\n"
        ".word " STR(EP0_SEND) "\n"
        ".ltorg\n"
        :
        : );
}

/* string lookup: r0 = index, r1 = requested cap.
 * returns r0 = flash ptr (0 = unknown -> stock path); sets str_len. */
__attribute__((used, noinline))
u32 fw_string_lookup(u32 index, u32 cap) {
    size_t len = 0;
    const uint8_t *p = uvc_desc_string((uint8_t)(index & 0xFF), &len);
    if (!p) return 0;
    fw_state.str_len = (cap < (u32)len) ? cap : (u32)len;
    return (u32)p;
}

/* ---------------- install engine (runs from the LZMA trigger) --------- */

static void fw_install_try(void) {
    struct fw_state *S = &fw_state;
    if (S->abort || S->installed) return;

    /* whole state cell must be virgin-zero */
    const u32 *w = (const u32 *)S;
    for (int i = 0; i < (int)(sizeof(*S) / 4); i++)
        if (w[i] != 0) { S->abort = 1; return; }

    /* kern must be decompressed and match the A7 anchor signature;
     * until then this is a no-op and we retry on the next call. */
    if (r32(A7_SIG) != A7_SIG_WORD) return;

    /* dispatch entry [2] must still hold the stock provider */
    if (r32(OPS_PROVIDER) != STOCK_PROVIDER) { S->abort = 1; return; }

    /* resolve descriptor pointers (flash constants) */
    size_t dl = 0, cl = 0;
    const uint8_t *dev = uvc_desc_device(&dl);
    const uint8_t *cfg = uvc_desc_configuration(&cl);
    if (!dev || !cfg || dl != 18 || cl != 161) { S->abort = 1; return; }

    S->mode_value = FW_MODE_VALUE;
    S->dev_ptr = (u32)dev;
    S->cfg_ptr = (u32)cfg;

    /* the one-word patch: the dispatcher now calls our wrapper */
    w32(OPS_PROVIDER, (u32)fw_provider_entry);
    S->magic = 0x314D4357u; /* 'WCM1' */
    S->installed = 1;
}

/* ---------------- W7 stream path (compiled; wired on device) ---------- */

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

/* Kick: submits the next test frame whenever the transfer is idle and
 * the UVC host has committed. Without the W7 class wiring nothing sets
 * streaming, so this is a no-op until then. */
static void fw_pump_kick(void) {
    if (!g_stream_ready || !g_stream.active) return;
    if (uvc_stream_idle(&g_stream))
        (void)uvc_stream_submit_frame(&g_stream, test_jpeg,
                                      TEST_JPEG_LEN, NULL);
}

/* W7 entry: bring up the UDC on EP3 IN at the MOCOR base (A12). */
void fw_stream_bringup(void) {
    if (g_stream_ready) return;
    if (sc6531e_usb_init(&g_usb, 0x20A00000u) != UVC_OK) return;
    g_hal = sc6531e_usb_hal();
    uvc_control_init(&g_ctrl, g_hal);
    uvc_stream_init(&g_stream, g_hal, UVC_EP_ADDR);
    sc6531e_usb_set_setup_handler(&g_usb, beacon_ep0, NULL);
    if (g_hal->ep_config(UVC_EP_ADDR, UVC_EP_MPS) != UVC_OK) return;
    g_stream_ready = 1;
}

/* ---------------- the trigger (called from the ps.bin patch) ---------- */

__attribute__((noinline, used))
void fw_tick(void) {
    fw_state.calls++;
    fw_install_try();
    fw_pump_kick();
}

/* naked entry: preserve the LZMA call ABI (r0-r3 args, r12, lr), run the
 * tick, then tail-jump to the ORIGINAL decoder with the original args. */
__attribute__((naked, noinline, used, section(".text.fwhook")))
void fw_hook_entry(void) {
    __asm volatile (
        ".arm\n"
        "push {r0, r1, r2, r3, r12, lr}\n"
        "bl   fw_tick\n"
        "pop  {r0, r1, r2, r3, r12, lr}\n"
        "ldr  pc, [pc, #-4]\n"
        ".word " STR(LZMA_DEC) "\n"
        );
}
