/* fake_camera.h - synthetic MJPEG frames for host tests. */
#ifndef FAKE_CAMERA_H
#define FAKE_CAMERA_H

#include <stdint.h>

/* Build a fake MJPEG frame: SOI marker + pseudo payload + EOI marker.
 * Length is exact (deterministic PRNG payload). Returns bytes written. */
uint32_t fake_camera_make_frame(uint8_t *buf, uint32_t cap, uint32_t len,
                                uint8_t seed);

/* Release hook accounting: counts buffers "returned" by the pump. */
void fake_camera_release_cb(void *ctx, const uint8_t *frame);
int  fake_camera_released(void);
void fake_camera_reset_release(void);

#endif /* FAKE_CAMERA_H */
