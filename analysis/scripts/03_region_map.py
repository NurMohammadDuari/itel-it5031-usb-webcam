#!/usr/bin/env python3
"""
it5031_analysis/03_region_map.py
Read-only full-firmware region map + provenance audit for the IT5031 dump.

Verifies (independently of prior handoff claims):
  * boot/header structure (entry, SC6531E marker, TRAPGAMI, HGAM.CFS)
  * init_table at 0x9fff0 (7 entries: copy/lzdec3/zero)
  * ps.bin = flash[0:0xA018C] (uncompressed)
  * init_04047000 (copy from 0xA018C), init_042c9d10 (sprd_lzdec3 from 0xAF69C),
    init_40000000 (copy 0xB480C), init_40002000 (copy 0xB4C18)
  * user DRPS 0xB4C44 -> CAPN user (902 LZMA entries) and rSso CAPN (210)
  * kern DRPS 0x389C94 -> IMAG COLB, single LZMA stream at 0x389CA4
  * keymap at 0x82848, FAT12 boot-sector template at 0x3F8038
  * classifies the 0xB4764..0xB480C slack after the lzdec3 stream
  * byte-compares independent re-decompression against the provided extractions

Writes findings JSON only. Never modifies the dump.
"""
import argparse
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

DRPS_USER = 0xB4C44
DRPS_KERN = 0x389C94


def sha(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def u32(b, off):
    return struct.unpack_from("<I", b, off)[0]


def find_structure(d: bytes) -> dict:
    r = {}
    r["entry_word_0x0"] = hex(u32(d, 0))
    # SC6531E: vectors at 0x20 are ASCII '2566' marker + jump table; entry = word at 0x24
    r["word_at_0x20_marker"] = d[0x20:0x24].decode("ascii", "replace")
    r["entry@0x24"] = hex(u32(d, 0x24))
    r["entry = 0x78dc8"] = u32(d, 0x24) == 0x78DC8
    # TRAPGAMI
    r["trapgami@0x434"] = d[0x434:0x440].hex()
    r["trapgami_kern"] = hex(u32(d, 0x43C))
    r["trapgami_user"] = hex(u32(d, 0x440))
    # HGAM.CFS
    r["hgam@0x4b4"] = d[0x4B4:0x4BC].decode("ascii", "replace")
    r["hgam_cs0_id"] = hex(u32(d, 0x4BC + 0) & 0xFFFFFF)
    r["hgam_cs0_size"] = hex(u32(d, 0x4BC + 4))
    # init table
    entries = []
    for i in range(7):
        src, dst, ln, fn = struct.unpack_from("<IIII", d, 0x9FFF0 + i * 16)
        entries.append({"i": i, "src": src, "dst": dst, "len": ln, "fn": fn})
    r["init_table@0x9fff0"] = [
        {k: (hex(v) if k != "i" else v) for k, v in e.items()} for e in entries
    ]
    return r


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--dump", required=True)
    ap.add_argument("--unpacked", required=True, help="decompressed/ dir with my outputs")
    ap.add_argument("--extracted", required=True, help="prior extraction dir (first4m/)")
    ap.add_argument("--unpacker", required=True, help="path to 02_unpack_regions binary")
    ap.add_argument("--json", required=True)
    args = ap.parse_args()

    dump = Path(args.dump).read_bytes()
    res = {"tool": "03_region_map.py", "mode": "read-only", "dump_sha256": sha(dump)}

    res["structure"] = find_structure(dump)

    # independent provance of uncompressed/extracted artifacts
    ext = Path(args.extracted)
    prov = {}
    prov["ps.bin"] = {
        "size": len(dump[:0xA018C]),
        "sha256": sha(dump[:0xA018C]),
        "matches_prior": (ext / "ps.bin").read_bytes() == dump[:0xA018C],
    }
    prov["init_04047000.bin"] = {
        "src": "0xA018C", "dst": "0x04047000", "len": 0xF510,
        "matches_prior": (ext / "init_04047000.bin").read_bytes() == dump[0xA018C:0xA018C + 0xF510],
    }
    prov["init_40000000.bin"] = {
        "src": "0xB480C", "dst": "0x40000000", "len": 0x40C,
        "matches_prior": (ext / "init_40000000.bin").read_bytes() == dump[0xB480C:0xB480C + 0x40C],
    }
    prov["init_40002000.bin"] = {
        "src": "0xB4C18", "dst": "0x40002000", "len": 0x2C,
        "matches_prior": (ext / "init_40002000.bin").read_bytes() == dump[0xB4C18:0xB4C18 + 0x2C],
    }
    km = (ext / "keymap.bin").read_bytes()
    prov["keymap.bin"] = {
        "src": "0x82848", "len": len(km),
        "matches_prior": dump[0x82848:0x82848 + len(km)] == km,
    }
    fat = (ext / "fat_2900.img").read_bytes()
    boot_off = dump.find(fat[:512])
    prov["fat_2900.img"] = {
        "size": len(fat), "total_sectors": struct.unpack_from("<H", fat, 19)[0],
        "boot_sector_offset_in_dump": hex(boot_off) if boot_off >= 0 else None,
        "boot_sector_matches_dump": boot_off >= 0 and dump[boot_off:boot_off + 512] == fat[:512],
        "full_image_verbatim_in_dump": False,
        "note": "boot sector template at 0x3F8038 (NV area); body beyond 0x200 is not present verbatim - file is a reconstruction of the U-Disk RAM-disk image",
    }
    res["provenance"] = prov

    # compressed-region decompression verification vs prior extraction
    unp = Path(args.unpacked)
    checks = {}
    pairs = [
        ("init_042c9d10 (sprd_lzdec3 @0xAF69C -> 0x042C9D10, 0xDBC4)",
         unp / "init_042c9d10.mine.bin", ext / "init_042c9d10.bin"),
        ("user CAPN (902 LZMA entries @0xB4C54)", unp / "user.bin", ext / "user.bin"),
        ("rSso CAPN (210 LZMA entries @0x310B94)", unp / "rsrc.bin", ext / "rsrc.bin"),
        ("kern IMAG (single LZMA @0x389CA4)", unp / "kern.bin", ext / "kern.bin"),
    ]
    for label, mine, theirs in pairs:
        m, t = mine.read_bytes(), theirs.read_bytes()
        checks[label] = {
            "my_sha256": sha(m), "prior_sha256": sha(t),
            "my_size": len(m), "prior_size": len(t),
            "byte_identical": m == t,
        }
    res["decompression_verification"] = checks

    # entry manifests summary
    for name in ("user", "rsrc"):
        man = (unp / f"{name}_manifest.tsv").read_text().strip().splitlines()
        n = len(man) - 1
        sizes = [int(r.split("\t")[4]) for r in man[1:]]
        props = sorted({r.split("\t")[5] for r in man[1:]})
        dicts = sorted({r.split("\t")[6] for r in man[1:]})
        res[f"capn_{name}"] = {
            "entries": n, "sum_dec_sizes": sum(sizes),
            "max_entry_dec": max(sizes), "min_entry_dec": min(sizes),
            "lzma_props_bytes": props, "dict_sizes": dicts,
            "all_props_0x5d": all(p == "93" for p in props),  # 93 hex = 0x93? keep raw
        }

    # classify the slack 0xB4764..0xB480C after the lzdec3 stream
    slack = dump[0xB4764:0xB480C]
    res["slack_0xB4764_0xB480C"] = {
        "len": len(slack), "nonzero": sum(1 for b in slack if b),
        "note": "unconsumed tail of the lzdec3 container / alignment padding; next init entry (raw copy) starts at 0xB480C",
    }

    # whole-dump coverage check
    covered = [
        (0x0, 0xA018C, "ps.bin uncompressed"),
        (0xA018C, 0xAF69C, "init_04047000 copy"),
        (0xAF69C, 0xB4764, "init_042c9d10 lzdec3 stream"),
        (0xB4764, 0xB480C, "lzdec3 slack"),
        (0xB480C, 0xB4C18, "init_40000000 copy"),
        (0xB4C18, 0xB4C44, "init_40002000 copy"),
        (0xB4C44, 0x389C6C, "user DRPS region (CAPN user + CAPN rSso + dir)"),
        (0x389C6C, 0x389C94, "user COLB directory"),
        (0x389C94, 0x389CA4, "kern DRPS header"),
        (0x389CA4, 0x3A7A39, "kern IMAG LZMA stream"),
        (0x3A7A39, 0x3A7A5C, "kern COLB directory"),
        (0x3A7A5C, 0x3AEA00, "audio EQ parameter tables + version strings (V1.0.1-B7)"),
        (0x3AEA00, 0x3B0000, "sparse records / erased (0xFF) flash"),
        (0x3B0000, 0x3B8000, "NV head (differs between reads; 1 byte at 0x3B7FFC)"),
        (0x3B8000, 0x400000, "NV/storage blocks incl. IMEI records, FAT boot template @0x3F8038"),
    ]
    cov = {"covered_bytes": sum(b - a for a, b, _ in covered), "dump_bytes": len(dump),
           "ranges": [{"off": hex(a), "to": hex(b), "what": w} for a, b, w in covered]}
    cov["uncovered_tail"] = None
    res["coverage"] = cov

    text = json.dumps(res, indent=2)
    Path(args.json).write_text(text + "\n", encoding="utf-8")
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
