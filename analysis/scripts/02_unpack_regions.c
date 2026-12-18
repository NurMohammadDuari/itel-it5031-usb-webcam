/*
 * 02_unpack_regions.c — read-only unpacker for the itel IT5031 (SC6531E) dump.
 *
 * Decompression routines are verbatim from the public reference
 * ilyakurdyukov/spreadtrum_flash (fphelper/lzmadec.h and fphelper/main.c):
 *   - decode_lzma with LZMA_SPRD_HACK = 1 (Spreadtrum literal-context variant)
 *   - sprd_lzdec3 / sprd_lzdec2
 * Structure parsing (DRPS/COLB/CAPN) is reimplemented here with strict checks.
 *
 * The tool only READS the firmware dump and WRITES decompressed outputs to
 * explicit output paths given on the command line. It never modifies input.
 *
 * Usage:
 *   02_unpack_regions lzdec3 <dump> <src_off> <dst_size> <out.bin>
 *       (src runs to the next known structure; consumed bytes are reported)
 *   02_unpack_regions colb <dump> <drps_off> <colb_index> <out_prefix>
 *       writes <out_prefix>.bin (concatenated) and, for CAPN,
 *       <out_prefix>_entries/entry_NNNNN.bin + manifest.tsv
 *   02_unpack_regions verify <dump> <drps_off> <colb_index>
 *       parse/verify only, no output files
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>

/* ---------------- verbatim decoder code (reference) ---------------- */

#define RC_READ_BYTE \
        if (src == src_end) goto err; \
        a = *src++;

#define RC_NORMALIZE \
        if (!(range >> 24)) { \
                range <<= 8; RC_READ_BYTE \
                code = code << 8 | a; \
        }

#define RC_BIT(p) \
        RC_NORMALIZE \
        t2 = t0 = *p; t1 = t0 * (range >> 11); \
        bit0 = code < t1; \
        if (bit0) range = t1, t2 -= 2017; \
        else range -= t1, code -= t1; \
        *p = t0 - (t2 >> 5);

#define BIT_TREE \
        value = 1; do { \
                p1 = p3 + value; RC_BIT(p1) \
                value <<= 1; if (!bit0) value++; \
        } while (value < n); \
        value -= n;

#define LZMA_SPRD_HACK 1

static uint32_t decode_lzma(const uint8_t *src, size_t *src_size, uint8_t *dst, size_t *dst_size) {
        const uint8_t *src_end = src + *src_size;
        uint8_t *dst_start = dst, *dst_end = dst + *dst_size;
        uint32_t dict_size = 0, num_probs; uint64_t max_size = 0;

        uint16_t *probs = NULL, *p1, *p3;
        unsigned rep0 = 1, rep1 = 1, rep2 = 1, rep3 = 1;
        uint32_t lc, lp, pb, range = ~0, code = 0, t0, t1, t2;
        uint32_t value = 0, state = 0, bit0, len, a, i, n, k;

        RC_READ_BYTE
        pb = a / 9; lc = a % 9; lp = pb % 5; pb /= 5;
        if (pb > 4) goto err;
        for (i = 0; i < 32; i += 8) { RC_READ_BYTE dict_size |= a << i; }
        for (i = 0; i < 64; i += 8) { RC_READ_BYTE max_size |= (uint64_t)a << i; }
        RC_READ_BYTE if (a) goto err;
        for (i = 0; i < 4; i++) { RC_READ_BYTE code = code << 8 | a; }

        if (dict_size < 0x1000) dict_size = 0x1000;
        num_probs = 1846 + (768 << (lc + lp));

        probs = malloc(num_probs * sizeof(*probs));
        if (!probs) goto err;
        for (i = 0; i < num_probs; i++) probs[i] = 1024;

        while (max_size != (uint64_t)(dst - dst_start)) {
                len = 0;
                k = (dst - dst_start) & ((1 << pb) - 1);
                p3 = probs + state * 16 + k; RC_BIT(p3)
                if (bit0) {
                        uint32_t offset;
                        k = (dst - dst_start) & ((1 << lp) - 1);
                        k = k << lc | value >> (8 - lc);
                        p3 = probs + 1846 + 768 * k;
                        offset = i = 0;
#ifdef LZMA_SPRD_HACK
                        if (!LZMA_SPRD_HACK)
#endif
                        if (state >= 7)
                                offset = 0x100, i = *(dst - rep0);
                        len = value = 1;
                        do {
                                i <<= 1;
                                p1 = p3 + offset + (i & offset) + value; RC_BIT(p1)
                                value <<= 1;
                                if (bit0) offset &= ~i; else value++, offset &= i;
                        } while (value < 256);
                        state -= state < 4 ? state : state > 9 ? 6 : 3;
                        value &= 255;
                        goto copy;

                } else {
                        p1 = probs + 192 + state;
                        state = state < 7 ? 0 : 3;
                        RC_BIT(p1)
                        if (bit0) {
                                rep3 = rep2; rep2 = rep1; rep1 = rep0;
                                p1 = probs + 818;
                        } else {
                                p1 += 12; RC_BIT(p1)
                                if (bit0) {
                                        p3 += 240; RC_BIT(p3)
                                        if (bit0) state |= 9, len = 1;
                                } else {
                                        p1 += 12; RC_BIT(p1)
                                        if (bit0) n = rep1;
                                        else {
                                                p1 += 12; RC_BIT(p1)
                                                if (bit0) n = rep2; else n = rep3, rep3 = rep2;
                                                rep2 = rep1;
                                        }
                                        rep1 = rep0; rep0 = n;
                                }
                                if (!len) p1 = probs + 1332, state |= 8;
                                else state |= 9;
                        }

                        if (!len) {
                                len = 2; n = 8;
                                p3 = p1 + k * 8 + 2; RC_BIT(p1)
                                if (!bit0) {
                                        p1++; len = 10;
                                        p3 += 128; RC_BIT(p1)
                                        if (!bit0) n = 256, p3 = p1 + n + 1, len += 8;
                                }
                                BIT_TREE
                                len += value;
                                if (state < 4) {
                                        state += 7; n = 64;
                                        p3 = probs + 304 + (len < 6 ? len : 5) * n;
                                        BIT_TREE
                                        rep0 = value;
                                        if (rep0 > 3) {
                                                n = (value >> 1) - 1; i = 1 << n;
                                                rep0 = (2 | (value & 1)) << n;
                                                if (n < 6) p3 = probs + 687 + rep0 - value;
                                                else {
                                                        do {
                                                                RC_NORMALIZE
                                                                i >>= 1; range >>= 1;
                                                                if (code >= range)
                                                                        code -= range, rep0 += i;
                                                        } while (i != 16);
                                                        p3 = probs + 802;
                                                }
                                                n = value = 1;
                                                do {
                                                        p1 = p3 + value;
                                                        value <<= 1;
                                                        RC_BIT(p1) if (!bit0) value++, rep0 |= n;
                                                        n <<= 1;
                                                } while (value < i);
                                        }
                                        rep0++;
                                }
                        }
                        if (!rep0) break;
                        if (rep0 > dict_size) goto err;
                        if (rep0 > dst - dst_start) goto err;
                        if (max_size - (dst - dst_start) < len) goto err;
                        do {
                                value = *(dst - rep0);
copy:           if (dst == dst_end) goto err;
                                *dst++ = value;
                        } while (--len);
                }
        }
        RC_NORMALIZE
end:
        *src_size = src_end - src;
        *dst_size = dst - dst_start;
        if (probs) free(probs);
        return code;

err:
        code = ~0;
        goto end;
}

#define END() do { \
        *src_size = src - src_start; \
        return dst - dst_start; \
} while (0)
#define IN(x) do { \
        if (src == src_end) END(); \
        x = *src++; \
} while (0)
#define OUT(x) do { \
        if (dst_start) { \
                if (dst == dst_end) END(); \
                *dst = x; \
        } \
        dst++; \
} while (0)
#define CHECK_DIST(x) do { \
        if ((x) > dst - dst_start) END(); \
} while (0)

static size_t sprd_lzdec3(const uint8_t *src, size_t *src_size, uint8_t *dst, size_t dst_size) {
        const uint8_t *src_end = src + *src_size, *src_start = src;
        uint8_t *dst_end = dst + dst_size, *dst_start = dst;
        do {
                int tmp, code, skip, len, dist;
                IN(code);
                skip = code & 7; // 3 bits
                if (!skip) {
                        IN(skip);
                        if (!skip) END(); // error
                }
                len = code >> 4;
                if (!len) IN(len);
                while (--skip) { IN(tmp); OUT(tmp); }
                if (code & 8) {
                        len++;
                        IN(dist);
                        CHECK_DIST(dist);
                        do OUT(dst[-dist]); while (len--);
                } else {
                        while (len--) OUT(0);
                }
        } while (dst < dst_end);
        END();
}

static size_t sprd_lzdec2(const uint8_t *src, size_t *src_size, uint8_t *dst, size_t dst_size) {
        const uint8_t *src_end = src + *src_size, *src_start = src;
        uint8_t *dst_end = dst + dst_size, *dst_start = dst;
        do {
                int tmp, code, skip, len, dist;
                IN(code);
                skip = code & 3; // 2 bits
                if (!skip) {
                        IN(skip);
                        if (!skip) END(); // error
                }
                len = code >> 4;
                if (!len) IN(len);
                while (--skip) { IN(tmp); OUT(tmp); }
                if (len) {
                        IN(dist);
                        tmp = code >> 2 & 3;
                        if (tmp == 3) IN(tmp);
                        dist |= tmp << 8;
                        len++;
                        CHECK_DIST(dist);
                        do OUT(dst[-dist]); while (len--);
                }
        } while (dst < dst_end);
        END();
}

/* ------------------------- driver ------------------------- */

static uint8_t *load(const char *fn, size_t *n) {
        FILE *f = fopen(fn, "rb");
        if (!f) { fprintf(stderr, "open %s failed\n", fn); exit(2); }
        fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *b = malloc(sz);
        if (!b || fread(b, 1, sz, f) != (size_t)sz) { fprintf(stderr, "read %s failed\n", fn); exit(2); }
        fclose(f); *n = sz; return b;
}

static uint32_t rd32(const uint8_t *b, size_t off) {
        return b[off] | b[off+1] << 8 | b[off+2] << 16 | (uint32_t)b[off+3] << 24;
}

#define FATAL(...) do { fprintf(stderr, "FATAL: " __VA_ARGS__); fprintf(stderr, "\n"); exit(3); } while (0)

static int do_colb(const uint8_t *mem, size_t size, unsigned drps_offs, unsigned index,
                   const char *out_prefix, int write_out) {
        if (size < drps_offs) FATAL("dump smaller than drps_offs");
        size -= drps_offs;
        if (size < 0x10) FATAL("drps header truncated");
        const uint8_t *m = mem + drps_offs;
        if (rd32(m, 0) != 0x53505244) FATAL("no DRPS magic at 0x%x", drps_offs);
        if (rd32(m, 4) != 0) FATAL("DRPS word1 != 0");
        unsigned drps_size = rd32(m, 8);
        unsigned drps_num = rd32(m, 12);
        if (drps_num < 1 || drps_num > 256) FATAL("bad drps_num %u", drps_num);
        if (size < drps_size) FATAL("drps_size overruns dump");
        size -= drps_size;
        if (index >= drps_num) FATAL("index %u >= num %u", index, drps_num);
        if (size < (index + 1) * 0x14) FATAL("COLB dir truncated");

        const uint8_t *dir = m + drps_size;
        unsigned colb_offs = rd32(dir + index * 20, 2 * 4);
        unsigned colb_size = rd32(dir + index * 20, 3 * 4);
        unsigned dst_size  = rd32(dir + index * 20, 4 * 4);
        char name[5]; memcpy(name, dir + index * 20 + 4, 4); name[4] = 0;
        fprintf(stderr, "DRPS@0x%x num=%u COLB[%u] name=%s offs=0x%x size=0x%x out=0x%x\n",
                drps_offs, drps_num, index, name, colb_offs, colb_size, dst_size);

        if (colb_offs < 0x10 || colb_offs > drps_size) FATAL("bad colb_offs");
        if (dst_size < 0x1000 || (dst_size - 1) >> 28) FATAL("bad dst_size 0x%x", dst_size);

        const uint8_t *c = m + colb_offs;
        uint8_t *dst = malloc(dst_size);
        if (!dst) FATAL("malloc dst");

        if (rd32(c, 0) == 0x4e504143) { /* CAPN */
                unsigned data_size = rd32(c, 8);
                unsigned num = rd32(c, 12);
                fprintf(stderr, "CAPN@0x%x (drps 0x%x) p1=0x%x data_size=0x%x num=%u\n",
                        drps_offs + colb_offs, drps_offs, rd32(c, 4), data_size, num);
                if (data_size < 0x10 || num < 1 || num > 0x1000000) FATAL("bad capn header");
                if (colb_size < data_size) FATAL("colb_size < data_size");
                if (colb_size - data_size != num * 4) FATAL("colb_size-data_size != num*4 (%u vs %u)",
                        colb_size - data_size, num * 4);
                const uint8_t *tbl = c + data_size;
                char path[1024];
                FILE *manifest = NULL, *cat = NULL;
                if (write_out) {
                        snprintf(path, sizeof(path), "%s_entries", out_prefix);
                        mkdir(path, 0755);
                        snprintf(path, sizeof(path), "%s_manifest.tsv", out_prefix);
                        manifest = fopen(path, "w");
                        snprintf(path, sizeof(path), "%s.bin", out_prefix);
                        cat = fopen(path, "wb");
                        if (!manifest || !cat) FATAL("cannot open outputs");
                        fprintf(manifest, "entry\tfile_off\tnext_off\tcomp_size\tdec_size\tprops\tdict\tsha256_out\n");
                }
                unsigned offs = rd32(tbl, 0);
                if (offs < 0x10) FATAL("first entry offs < 0x10");
                unsigned long long total_out = 0;
                for (unsigned i = 0; i < num; i++) {
                        unsigned next = (i + 1 < num) ? rd32(tbl, (i + 1) * 4) : data_size;
                        if (next < offs || next > data_size) FATAL("entry %u offsets bad", i);
                        size_t src_size = next - offs;
                        const uint8_t *e = c + offs;
                        unsigned dec_size = rd32(e, 5);
                        if (rd32(e, 9) != 0) FATAL("entry %u size hi != 0", i);
                        if (dec_size > dst_size) FATAL("entry %u dec_size 0x%x > 0x%x", i, dec_size, dst_size);
                        size_t out_n = dec_size;
                        uint32_t rc = decode_lzma(e, &src_size, dst, &out_n);
                        if (rc == ~0u || out_n != dec_size)
                                FATAL("entry %u lzma error rc=0x%x out=%zu/%u", i, rc, out_n, dec_size);
                        total_out += out_n;
                        if (write_out) {
                                snprintf(path, sizeof(path), "%s_entries/entry_%05u.bin", out_prefix, i);
                                FILE *fo = fopen(path, "wb");
                                if (!fo) FATAL("open entry out");
                                fwrite(dst, 1, out_n, fo); fclose(fo);
                                /* sha256 of entry output computed by python side later */
                                fprintf(manifest, "%u\t%u\t%u\t%u\t%u\t%u\t0x%x\t-\n",
                                        i, offs, next, next - offs, dec_size, e[0], rd32(e, 1));
                                fwrite(dst, 1, out_n, cat);
                        }
                        offs = next;
                }
                fprintf(stderr, "CAPN done: %u entries, total decompressed %llu bytes\n", num, total_out);
                if (write_out) { fclose(manifest); fclose(cat); }
        } else {
                /* single LZMA stream (kern/IMAG style) */
                size_t src_size = colb_size, out_n = dst_size;
                uint32_t rc = decode_lzma(c, &src_size, dst, &out_n);
                if (rc == ~0u || out_n != dst_size) FATAL("lzma error rc=0x%x out=%zu/%u", rc, out_n, dst_size);
                fprintf(stderr, "single LZMA: consumed %zu of %u, out %zu\n", src_size, colb_size, out_n);
                if (write_out) {
                        char path[1024];
                        snprintf(path, sizeof(path), "%s.bin", out_prefix);
                        FILE *fo = fopen(path, "wb");
                        if (!fo) FATAL("open out");
                        fwrite(dst, 1, out_n, fo); fclose(fo);
                }
        }
        free(dst);
        return 0;
}

int main(int argc, char **argv) {
        if (argc < 2) { fprintf(stderr, "usage: see source\n"); return 1; }
        if (!strcmp(argv[1], "lzdec3")) {
                if (argc != 6) return 1;
                size_t n; uint8_t *mem = load(argv[2], &n);
                unsigned src_off = strtoul(argv[3], 0, 0);
                unsigned dst_size = strtoul(argv[4], 0, 0);
                if (src_off >= n) FATAL("src_off out of range");
                size_t src_size = n - src_off;
                uint8_t *dst = malloc(dst_size);
                if (!dst) FATAL("malloc");
                size_t got = sprd_lzdec3(mem + src_off, &src_size, dst, dst_size);
                fprintf(stderr, "lzdec3: consumed %zu src bytes, produced %zu dst bytes (want %u)\n",
                        src_size, got, dst_size);
                if (got != dst_size) FATAL("lzdec3 short output");
                FILE *fo = fopen(argv[5], "wb");
                if (!fo) FATAL("open out");
                fwrite(dst, 1, got, fo); fclose(fo);
        } else if (!strcmp(argv[1], "colb")) {
                if (argc != 6) return 1;
                size_t n; uint8_t *mem = load(argv[2], &n);
                unsigned drps_off = strtoul(argv[3], 0, 0);
                unsigned idx = strtoul(argv[4], 0, 0);
                do_colb(mem, n, drps_off, idx, argv[5], 1);
        } else if (!strcmp(argv[1], "verify")) {
                if (argc != 5) return 1;
                size_t n; uint8_t *mem = load(argv[2], &n);
                unsigned drps_off = strtoul(argv[3], 0, 0);
                unsigned idx = strtoul(argv[4], 0, 0);
                do_colb(mem, n, drps_off, idx, "", 0);
        } else {
                fprintf(stderr, "unknown mode\n"); return 1;
        }
        return 0;
}
