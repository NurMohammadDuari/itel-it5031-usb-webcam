/* it5031_glue.h - integration points of the webcam function into the
 * IT5031 firmware. Every address below was re-verified from the
 * decompressed images in analysis pass 09 (work/findings/
 * 09_verify_anchors.json). See INTEGRATION.md for the work-item plan. */
#ifndef IT5031_GLUE_H
#define IT5031_GLUE_H

#include <stdint.h>

/* ---------------------------------------------------- verified anchors */
/* A2  init region @0x042CC71C: pointer table "ep0".."ep9" (kernel RAM).
 *     The video function claims one IN endpoint through this registry. */
#define IT5031_EP_NAME_TABLE      0x042CC71Cu

/* A3  init region @0x042CF1BC: USB service state block shared with the
 *     kernel task T_USBSERVICE_HANDLER (kern 0xF308, message table at
 *     kern 0xF320: pointer 0x042CF1BC + msg IDs 0x404..0x40A, 0x40E,
 *     0x40F, 0x411). A new mode/message ID must not collide with those. */
#define IT5031_USB_SERVICE_STATE  0x042CF1BCu

/* A4  init region @0x042D1740..0x042D1828: six runtime configuration
 *     slots; word[8]/word[9] hold the composite templates 0x04042E40 /
 *     0x04042EB0 (kern). A video configuration slot is added here. */
#define IT5031_CONFIG_SLOTS       0x042D1740u

/* A5  init region @0x042D4930: USB mode flags. */
#define IT5031_USB_MODE_FLAGS     0x042D4930u

/* A6  init region @0x042CCFB8: IMG mutex pool (IMG_GET_FRAME_MUTEX /
 *     IMG_GET_INFO_MUTEX handles; user accessor at user.bin 0x8B7E).
 *     The frame pump borrows buffers under these handles. */
#define IT5031_IMG_MUTEX_POOL     0x042CCFB8u

/* A7  kern 0x04015FE4: descriptor provider switch (ARM). Types served:
 *     1 device (PIDs 4D00/3D00/3D02 via probes 0x0400EB48/68/74),
 *     2 configuration (templates or runtime slots, max 0x37 bytes),
 *     3 string. The video descriptor set must be served here (W1/W5). */
#define IT5031_DESC_PROVIDER      0x04015FE4u

/* A8  kern mode probes - read the USB state word, return stage. */
#define IT5031_MODE_PROBE_1       0x0400EB48u
#define IT5031_MODE_PROBE_2       0x0400EB68u
#define IT5031_MODE_PROBE_3       0x0400EB74u

/* A9  ps.bin 0x81024: device descriptor PID 4D00 (boot/FDL identity).
 *     ps.bin 0x89D9C: device descriptor PID 4D01 (U-Disk) with the two
 *     32-byte configs at 0x89D5C/0x89D7C. Reference material only. */
#define IT5031_PS_DEV_DESC_4D00   0x00081024u
#define IT5031_PS_DEV_DESC_4D01   0x00089D9Cu

/* A12 init-region MMIO refs to the USB controller base 0x20A00000:
 *     verified code references at VAs 0x042CAEF0 / 0x042CC612 and a
 *     third ref to 0x20800000 / 0x20D00000 elsewhere (pass 05 data). */
#define IT5031_USB_CONTROLLER     0x20A00000u

/* ------------------------------------------------- camera-side anchors */
/* user.bin strings (verified): locate the capture callback and encoder
 * queue owners when porting the pump to the SDK build.
 *   "capture callback semaphore"  user.bin 0x21A5EC  (CAPN entry 538)
 *   "MJPG_ENC queue"              user.bin 0x119850  (CAPN entry 281)
 *   "IMG_GET_FRAME_MUTEX"         user.bin 0x008BA0  (CAPN entry 8)    */
#define IT5031_USER_SEM_STRING    0x0021A5ECu
#define IT5031_USER_MJPG_QUEUE    0x00119850u
#define IT5031_USER_IMG_MUTEX_STR 0x00008BA0u

/* The video function requests one bulk IN endpoint; EP1 IN is the same
 * physical endpoint the U-Disk function uses (modes are exclusive). */
#define WEBCAM_EP_ADDR  0x81u

#endif /* IT5031_GLUE_H */
