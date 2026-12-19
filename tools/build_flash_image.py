#!/usr/bin/env python3
"""build_flash_image.py - produce the IT5031 webcam-mode firmware image.

The ONLY bytes that differ from the stock dump:

  1. ps.bin @0xF96C   one ARM `bl` word: the runtime CAPN entry reader's
                      LZMA-decoder call now calls fw_hook_entry directly
                      (0x3AEBE4 is 3.8 MB away - inside the ARM bl range
                      of +/- 32 MB, so no veneer is needed).
  2. 0x3AEBE4..       the payload image (<= 4,124 bytes), built by
                      fw-webcam/fw_payload.mk, inside the erased run
                      0x3AEBE4-0x3AFC00 of the 0x3A0000-0x3B0000 NOR
                      block. A full-image flash erases the whole block
                      and rewrites it from this image, so the sparse
                      record clusters in the same block are preserved
                      byte-for-byte (the builder enforces this).

Everything else - ps.bin code, the lzdec3 init region, both CAPN
containers, the kern LZMA stream, EQ tables, NV/IMEI blocks - is copied
byte-for-byte from the stock dump. In particular NO container headers,
offset tables or compressed streams are re-encoded, which makes the
integrity argument simple and machine-checkable:

  self-test (--no-patch): output must equal the input exactly
  build check           : every byte outside the three edit ranges must
                          be identical to the stock dump

Usage:
  python3 tools/build_flash_image.py --dump <stock4M.bin> \
      --payload fw-webcam/fw_payload.bin \
      --symbols fw-webcam/fw_payload.nm \
      --out it5031-webcam-flash.bin [--json report.json] [--no-patch]
"""

import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

PS_SIZE      = 0xA018C          # ps.bin region end in flash
HOOK_BL_OFF  = 0xF96C           # `bl 0x2D11C` inside the CAPN reader
LZMA_DEC     = 0x0002D11C       # original call target
PAYLOAD_BASE = 0x003AEBE4       # fw_link.ld FLASH origin
PAYLOAD_MAX  = 0x101C           # linker budget (4,124 bytes)
GAP_START    = 0x3AEBE4         # erased run start
GAP_END      = 0x3AFC00         # sparse-record cluster start

def sha(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()

def encode_bl(pc_off: int, target: int) -> int:
    imm = (target - (pc_off + 8)) // 4
    assert -(1 << 23) <= imm < (1 << 23), "bl out of range"
    return 0xEB000000 | (imm & 0x00FFFFFF)

def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--dump", required=True)
    ap.add_argument("--payload", required=True)
    ap.add_argument("--symbols", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--json", default=None)
    ap.add_argument("--no-patch", action="store_true",
                    help="identity rebuild (self test)")
    args = ap.parse_args()

    dump = Path(args.dump).read_bytes()
    if len(dump) != 4 * 1024 * 1024:
        print("FATAL: dump is not 4 MiB", file=sys.stderr)
        return 2
    res = {"tool": "build_flash_image.py", "dump_sha256": sha(dump)}

    # ---- stock expectations (abort on any mismatch) --------------------
    bl_word = struct.unpack_from("<I", dump, HOOK_BL_OFF)[0]
    expect_bl = encode_bl(HOOK_BL_OFF, LZMA_DEC)
    res["hook_bl"] = {
        "offset": hex(HOOK_BL_OFF), "found": hex(bl_word),
        "expected": hex(expect_bl), "match": bl_word == expect_bl,
    }
    if not res["hook_bl"]["match"]:
        print("FATAL: bl word at 0xF96C does not call 0x2D11C - "
              "unexpected firmware", file=sys.stderr)
        return 2

    gap = dump[GAP_START:GAP_END]
    gap_all_ff = all(x == 0xFF for x in gap)
    res["payload_gap"] = {
        "range": [hex(GAP_START), hex(GAP_END)],
        "all_ff": gap_all_ff, "size": len(gap),
    }
    if not gap_all_ff:
        print("FATAL: 0x3AEBE4-0x3AFC00 is not erased - unexpected "
              "firmware layout", file=sys.stderr)
        return 2

    if args.no_patch:
        Path(args.out).write_bytes(dump)
        res["mode"] = "no-patch identity rebuild"
        res["out_sha256"] = sha(dump)
        res["identical"] = True
        print(json.dumps(res, indent=2))
        return 0

    # ---- payload + symbols ---------------------------------------------
    payload = Path(args.payload).read_bytes()
    if len(payload) > PAYLOAD_MAX:
        print(f"FATAL: payload {len(payload)} > budget {PAYLOAD_MAX}",
              file=sys.stderr)
        return 2
    syms = {}
    for line in Path(args.symbols).read_text().splitlines():
        parts = line.split()
        if len(parts) == 3:
            syms[parts[2]] = int(parts[0], 16)
    for need in ("fw_hook_entry", "fw_provider_entry"):
        if need not in syms:
            print(f"FATAL: symbol {need} missing", file=sys.stderr)
            return 2
    hook_addr = syms["fw_hook_entry"]
    prov_addr = syms["fw_provider_entry"]
    res["payload"] = {
        "bytes": len(payload), "sha256": sha(payload),
        "hook_entry": hex(hook_addr), "provider_entry": hex(prov_addr),
        "xip_base_ok": hook_addr == PAYLOAD_BASE,
    }
    if hook_addr != PAYLOAD_BASE or prov_addr & 1:
        print("FATAL: payload linked at wrong address / wrong state",
              file=sys.stderr)
        return 2

    # ---- build ----------------------------------------------------------
    out = bytearray(dump)

    # 1. redirect the reader's decoder call straight to the payload
    out[HOOK_BL_OFF:HOOK_BL_OFF + 4] = struct.pack(
        "<I", encode_bl(HOOK_BL_OFF, hook_addr))
    # 2. the payload image in the erased run
    out[PAYLOAD_BASE:PAYLOAD_BASE + len(payload)] = payload

    # ---- verification: only the declared edit ranges may differ ------------
    edits = [
        (HOOK_BL_OFF, HOOK_BL_OFF + 4, "hook bl"),
        (PAYLOAD_BASE, PAYLOAD_BASE + len(payload), "payload"),
    ]
    diffs = sum(1 for i in range(len(dump)) if out[i] != dump[i])
    covered = bytearray(len(dump))
    for a, b, _ in edits:
        for i in range(a, b):
            covered[i] = 1
    outside = sum(
        1 for i in range(len(dump))
        if out[i] != dump[i] and not covered[i]
    )
    res["edits"] = [
        {"range": [hex(a), hex(b)], "what": w} for a, b, w in edits
    ]
    res["bytes_changed"] = diffs
    res["bytes_changed_outside_edits"] = outside
    res["out_sha256"] = sha(bytes(out))
    if outside != 0:
        print("FATAL: bytes changed outside the declared edit ranges",
              file=sys.stderr)
        return 2

    Path(args.out).write_bytes(bytes(out))

    if args.json:
        Path(args.json).write_text(json.dumps(res, indent=2) + "\n")
    print(json.dumps(res, indent=2))
    return 0

if __name__ == "__main__":
    sys.exit(main())
