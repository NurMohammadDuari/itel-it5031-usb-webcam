/* fake_camera.c - deterministic fake frames for host tests. */
#include "fake_camera.h"

static int released;

uint32_t fake_camera_make_frame(uint8_t *buf, uint32_t cap, uint32_t len,
                                uint8_t seed) {
    if (!buf || len < 4 || len > cap) return 0;
    buf[0] = 0xFF; buf[1] = 0xD8;                 /* SOI */
    uint32_t x = 0x9E3779B9u ^ seed;
    for (uint32_t i = 2; i < len - 2; ++i) {
        x = x * 1664525u + 1013904223u;
        buf[i] = (uint8_t)(x >> 24);
    }
    buf[len - 2] = 0xFF; buf[len - 1] = 0xD9;     /* EOI */
    return len;
}

void fake_camera_release_cb(void *ctx, const uint8_t *frame) {
    (void)ctx; (void)frame;
    released++;
}

int fake_camera_released(void) { return released; }
void fake_camera_reset_release(void) { released = 0; }
