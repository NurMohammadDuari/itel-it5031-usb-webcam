#!/usr/bin/env python3
"""
it5031_analysis/05_usb_service_analysis.py
Read-only disassembly/analysis of the USB service handler chain:
  - kern.bin (RAM 0x04000000): task strings Q_USB / T_USBSERVICE_HANDLER,
    service table at 0xf320 (pointer 0x042CF1BC + message IDs), surrounding code
  - init_042c9d10 (RAM 0x042C9D10): the actual USB driver region; tables at
    file offsets 0x54AC / 0x54B0 / 0x2A0C; MMIO constants; EP0/EP-ctrl code

The script only reads the decompressed artifacts and writes JSON findings.
"""
import argparse
import json
import struct
import sys
from pathlib import Path

from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_LITTLE_ENDIAN

KERN_BASE = 0x04000000
INIT1_BASE = 0x042C9D10


def disasm(md, data, file_off, size, base, label):
    print(f"--- {label} (base {hex(base)}, file {hex(file_off)}) ---")
    out = []
    for ins in md.disasm(data[file_off:file_off + size], base + file_off):
        line = f"{ins.address:08x}: {ins.bytes.hex():<12} {ins.mnemonic} {ins.op_str}"
        print(line)
        out.append({"addr": ins.address, "bytes": ins.bytes.hex(),
                    "mnemonic": ins.mnemonic, "op_str": ins.op_str})
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--json", required=True)
    args = ap.parse_args()
    wd = Path(args.workdir)
    kern = (wd / "decompressed" / "kern.bin").read_bytes()
    init1 = (wd / "decompressed" / "init_042c9d10.mine.bin").read_bytes()
    init0 = (wd / "evidence" / "first4m" / "init_04047000.bin").read_bytes()

    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_LITTLE_ENDIAN)
    md.skipdata = True

    res = {"tool": "05_usb_service_analysis.py", "mode": "read-only",
           "bases": {"kern": hex(KERN_BASE), "init1": hex(INIT1_BASE)}}

    # 1. kern USB service table raw
    tbl = {}
    words = struct.unpack_from("<10I", kern, 0xF320)
    tbl["kern_0xf320"] = [hex(w) for w in words]
    tbl["kern_0xf410_words"] = [hex(w) for w in struct.unpack_from("<5I", kern, 0xF410)]
    res["tables"] = tbl
    print("kern 0xf320 table:", tbl["kern_0xf320"])
    print("kern 0xf410 words:", tbl["kern_0xf410_words"])

    # 2. disassemble kern USB code between the strings and following code
    res["kern_service_code"] = disasm(md, kern, 0xF348, 0xE8, KERN_BASE, "kern USB service code 0x0400F348")

    # 3. init region: table at 0x54AC (RAM 0x042CF1BC)
    print("\ninit1 table @0x54AC (0x042CF1BC):")
    for i in range(0, 0x80, 16):
        row = init1[0x54AC + i:0x54AC + i + 16]
        print(f"{hex(INIT1_BASE + 0x54AC + i)}: {row.hex(' ')}")
    words54 = struct.unpack_from("<32I", init1, 0x54AC)
    res["init1_0x042CF1BC_words"] = [hex(w) for w in words54]
    print("as u32:", [hex(w) for w in words54])

    print("\ninit1 table @0x2A0C (0x042CC71C):")
    for i in range(0, 0x60, 16):
        row = init1[0x2A0C + i:0x2A0C + i + 16]
        print(f"{hex(INIT1_BASE + 0x2A0C + i)}: {row.hex(' ')}")
    res["init1_0x042CC71C_words"] = [hex(w) for w in struct.unpack_from("<24I", init1, 0x2A0C)]

    # 4. find MMIO constants in init regions (USB controller base candidates)
    mmc = {}
    for name, data, base in (("init1", init1, INIT1_BASE), ("init0", init0, 0x04047000)):
        for val, label in ((0x20A00000, "0x20A00000"), (0x20900000, "0x20900000"),
                           (0x20980000, "0x20980000"), (0x20800000, "0x20800000"),
                           (0x20B00000, "0x20B00000"), (0x20D00000, "0x20D00000"),
                           (0x20E00000, "0x20E00000")):
            needle = struct.pack("<I", val)
            hits = []
            idx = 0
            while True:
                i = data.find(needle, idx)
                if i < 0 or i % 2:
                    if i < 0:
                        break
                    idx = i + 1
                    continue
                hits.append(hex(base + i))
                idx = i + 1
            if hits:
                mmc[f"{name}:{label}"] = hits
    res["mmio_constants"] = mmc
    print("\nMMIO constants:", mmc)

    # 5. disassemble init1 around the service table to identify owning code
    res["init1_code_before_table"] = disasm(md, init1, 0x5400, 0xA8, INIT1_BASE,
                                            "init1 code 0x042CF110..0x042CF1B8 (before table)")

    Path(args.json).write_text(json.dumps(res, indent=2) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
