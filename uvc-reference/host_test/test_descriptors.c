/* test_descriptors.c - structural validation of the UVC descriptor set.
 *
 * Offsets below were derived from the descriptor boundary layout:
 *   cfg 0-8 | IAD 9-16 | VC intf 17-25 | VC hdr 26-39 | cam term 40-57 |
 *   PU 58-69 | OT 70-78 | VS alt0 79-87 | VS in-hdr 88-103 |
 *   MJPEG fmt 104-114 | MJPEG frame 115-144 | VS alt1 145-153 |
 *   EP 154-160, total 161.
 */
#include <stdio.h>
#include <string.h>
#include "../uvc/uvc.h"
#include "../uvc/uvc_desc.h"
#include "t_assert.h"

static uint16_t rd16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void test_descriptors(void) {
    size_t n = 0;
    const uint8_t *d = uvc_desc_device(&n);
    EQI(n, 18);
    EQI(d[0], 18); EQI(d[1], 0x01);
    EQI(rd16(d + 2), 0x0200);
    EQI(d[4], 0xEF); EQI(d[5], 0x02); EQI(d[6], 0x01);  /* IAD composite */
    EQI(d[7], 0x40);                                     /* EP0 MPS */
    EQI(rd16(d + 8), UVC_VID);
    EQI(rd16(d + 10), UVC_PID);
    EQI(rd16(d + 12), 0x0100);                           /* bcdDevice */
    EQI(d[14], UVC_STR_MFR); EQI(d[15], UVC_STR_PRODUCT);
    EQI(d[16], UVC_STR_SERIAL); EQI(d[17], 1);

    const uint8_t *q = uvc_desc_device_qualifier(&n);
    EQI(n, 10); EQI(q[0], 10); EQI(q[1], 0x06);
    EQI(q[4], 0xEF); EQI(q[7], 0x40);

    const uint8_t *c = uvc_desc_configuration(&n);
    /* Every bLength chain must sum exactly to wTotalLength. */
    EQI(rd16(c + 2), (int)n);
    uint32_t sum = 0; uint16_t off = 0;
    while (off < n) { sum += c[off]; off += c[off]; }
    EQI((int)sum, (int)n);
    EQI((int)off, (int)n);

    /* Configuration header. */
    EQI(c[0], 9); EQI(c[1], 0x02);
    EQI(c[4], 2);            /* bNumInterfaces */
    EQI(c[5], 1);            /* bConfigurationValue */
    EQI(c[7], 0x80);         /* bus powered */

    /* IAD */
    EQI(c[9], 8); EQI(c[10], 0x0B);
    EQI(c[11], 0); EQI(c[12], 2);
    EQI(c[13], 0x0E); EQI(c[14], 0x03);

    /* VC interface */
    EQI(c[17], 9); EQI(c[18], 0x04);
    EQI(c[19], 0); EQI(c[20], 0); EQI(c[21], 0);   /* intf 0, alt 0, 0 ep */
    EQI(c[22], 0x0E); EQI(c[23], 0x01); EQI(c[24], 0x00);

    /* VC class-specific header (26) */
    EQI(c[26], 14); EQI(c[27], 0x24); EQI(c[28], 0x01);
    EQI(rd16(c + 29), UVC_BCD_UVC);
    uint16_t vc_cs = rd16(c + 31);
    EQI(vc_cs, 14 + 18 + 12 + 9);                  /* wTotalLength */
    EQI(rd32(c + 33), UVC_CLOCK_FREQ);
    EQI(c[37], 2);                                  /* bInCollection */
    EQI(c[38], 0); EQI(c[39], 1);                   /* VC, VS */

    /* Camera terminal (40) */
    EQI(c[40], 18); EQI(c[41], 0x24); EQI(c[42], 0x02);
    EQI(c[43], UVC_TERM_CAMERA);
    EQI(rd16(c + 44), 0x0201);
    EQI(c[54], 3);                                  /* bControlSize */

    /* Processing unit (58) */
    EQI(c[58], 12); EQI(c[59], 0x24); EQI(c[60], 0x05);
    EQI(c[61], UVC_UNIT_PROCESS);
    EQI(c[62], UVC_TERM_CAMERA);                    /* bSourceID */
    EQI(c[65], 2);                                  /* bControlSize */

    /* Output terminal (70) */
    EQI(c[70], 9); EQI(c[71], 0x24); EQI(c[72], 0x03);
    EQI(c[73], UVC_TERM_OUTPUT);
    EQI(rd16(c + 74), 0x0100);                      /* TT_STREAMING */
    EQI(c[77], UVC_UNIT_PROCESS);                   /* bSourceID */

    /* VS interface alt 0 (79) */
    EQI(c[79], 9); EQI(c[80], 0x04);
    EQI(c[81], 1); EQI(c[82], 0);                   /* intf 1, alt 0 */
    EQI(c[83], 0);                                  /* 0 endpoints */
    EQI(c[84], 0x0E); EQI(c[85], 0x02);

    /* VS input header (88) */
    EQI(c[88], 16); EQI(c[89], 0x24); EQI(c[90], 0x01);
    EQI(c[91], 1);                                  /* bNumFormats */
    uint16_t vs_cs = rd16(c + 92);
    EQI(vs_cs, 16 + 11 + 30);
    EQI(c[94], UVC_EP_ADDR);
    EQI(c[95], 0);                                  /* bmInfo */
    EQI(c[96], UVC_TERM_OUTPUT);                    /* bTerminalLink */
    EQI(c[100], 3);                                 /* bControlSize */

    /* MJPEG format (104) */
    EQI(c[104], 11); EQI(c[105], 0x24); EQI(c[106], 0x06);
    EQI(c[107], 1);                                 /* bFormatIndex */
    EQI(c[108], 1);                                 /* bNumFrameDescriptors */

    /* MJPEG frame (115) */
    EQI(c[115], 30); EQI(c[116], 0x24); EQI(c[117], 0x07);
    EQI(c[118], 1);                                 /* bFrameIndex */
    EQI(rd16(c + 120), UVC_FRAME_W);
    EQI(rd16(c + 122), UVC_FRAME_H);
    EQI(rd32(c + 124), 2304000u);                   /* dwMinBitRate */
    EQI(rd32(c + 128), 6000000u);                   /* dwMaxBitRate */
    EQI(rd32(c + 132), UVC_FRAME_MAX_BUF);
    EQI(rd32(c + 136), 666666u);                    /* default interval */
    EQI(c[140], 1);                                 /* bFrameIntervalType */
    EQI(rd32(c + 141), 666666u);

    /* VS interface alt 1 (145) + endpoint (154) */
    EQI(c[145], 9); EQI(c[146], 0x04);
    EQI(c[147], 1); EQI(c[148], 1);                 /* intf 1, alt 1 */
    EQI(c[149], 1);                                 /* 1 endpoint */
    EQI(c[154], 7); EQI(c[155], 0x05);
    EQI(c[156], UVC_EP_ADDR); EQI(c[157], 0x02);
    EQI(rd16(c + 158), UVC_EP_MPS);

    /* Strings */
    const uint8_t *s0 = uvc_desc_string(0, &n);
    EQI(n, 4); EQI(rd16(s0 + 2), 0x0409);
    const uint8_t *sp = uvc_desc_string(UVC_STR_PRODUCT, &n);
    EQI(sp[0], n);                                  /* bLength == size */
    EQI(n, 2 + 2 * 16);                             /* "IT5031 PC Camera" */
    const uint8_t *sm = uvc_desc_string(UVC_STR_MFR, &n);
    EQI(sm[0], n); EQI(n, 2 + 2 * 10);
    const uint8_t *ss = uvc_desc_string(UVC_STR_SERIAL, &n);
    EQI(ss[0], n); EQI(n, 2 + 2 * 12);
    const uint8_t *sf = uvc_desc_string(UVC_STR_FUNCTION, &n);
    EQI(sf[0], n); EQI(n, 2 + 2 * 9);
    EQI(uvc_desc_string(9, &n) == NULL, 1);

    /* Negotiation facts */
    const struct uvc_format_info *f = uvc_desc_format();
    EQI(f->width, UVC_FRAME_W);
    EQI(f->height, UVC_FRAME_H);
    EQI((int)f->frame_buffer_size, (int)UVC_FRAME_MAX_BUF);
    EQI(f->interval_count, 1);
    EQI((int)f->intervals[0], 666666);

    printf("PASS test_descriptors\n");
}
