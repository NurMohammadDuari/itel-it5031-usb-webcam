#!/usr/bin/env python3
"""make_test_jpeg.py - generate ram_load/testframe.h: one small, real JPEG
packed as a C array for the RAM-load beacon (its synthetic MJPEG frame).

Run from the package root:  python3 tools/make_test_jpeg.py
Requires Pillow on the build PC. The generated header is committed so the
package stays turnkey; regenerate only if you change the pattern.
"""
import io
import sys
from PIL import Image, ImageDraw

W, H, Q = 320, 240, 55


def build() -> bytes:
    img = Image.new("RGB", (W, H))
    px = img.load()
    # 8x8 checkerboard over a horizontal gradient: decodes everywhere and
    # makes FID/EOF behavior easy to eyeball on a captured stream.
    for y in range(H):
        for x in range(W):
            v = (x * 255) // (W - 1)
            if ((x // 8) + (y // 8)) % 2:
                v = 255 - v
            px[x, y] = (v, v, v)
    d = ImageDraw.Draw(img)
    d.rectangle([8, 8, 76, 26], fill=(255, 0, 0))
    d.rectangle([8, 30, 76, 48], fill=(0, 255, 0))
    d.rectangle([8, 52, 76, 70], fill=(0, 0, 255))
    buf = io.BytesIO()
    img.save(buf, "JPEG", quality=Q)
    return buf.getvalue()


def main() -> int:
    data = build()
    print(f"JPEG: {W}x{H} q{Q}, {len(data)} bytes", file=sys.stderr)
    lines = []
    for i in range(0, len(data), 16):
        chunk = data[i:i + 16]
        lines.append("    " + " ".join(f"0x{b:02X}," for b in chunk))
    out = (
        "/* testframe.h - GENERATED FILE, do not edit by hand.\n"
        " * Regenerate with: python3 tools/make_test_jpeg.py\n"
        f" * One {W}x{H} JPEG ({len(data)} bytes) used by the RAM-load\n"
        " * beacon as its synthetic MJPEG frame. Valid MJPEG content the\n"
        " * host decoder can actually display. */\n"
        "#ifndef UVC_TESTFRAME_H\n"
        "#define UVC_TESTFRAME_H\n\n"
        "#include <stdint.h>\n\n"
        "const uint8_t UVC_TEST_JPEG[] = {\n"
        + "\n".join(lines) + "\n};\n\n"
        f"const uint32_t UVC_TEST_JPEG_LEN = {len(data)}u;\n\n"
        "#endif /* UVC_TESTFRAME_H */\n"
    )
    with open("ram_load/testframe.h", "w") as f:
        f.write(out)
    print("wrote ram_load/testframe.h", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
