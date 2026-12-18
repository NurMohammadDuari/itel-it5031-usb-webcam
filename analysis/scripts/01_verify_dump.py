#!/usr/bin/env python3
"""
it5031_analysis/01_verify_dump.py
Read-only verification of the IT5031 firmware dumps and container structure.

- Recomputes SHA-256 of both dumps and checks against handoff claims.
- Byte-compares the two reads and verifies the claimed "identical through 0x3B0000".
- Re-derives the container layout (TRAPGAMI / init_table / DRPS / COLB / CAPN)
  directly from the raw dump and verifies the extraction offsets.
- NEVER writes to or modifies the firmware files.

Outputs: findings JSON on stdout (and optionally --json out file).
"""
import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

HANDOFF_HASHES = {
    "it5031-first4m.bin": "14b843ec08023f14c7c7041a7b78151d3b7ce422102077d5b5614e9e458449c7",
    "it5031-second-read.bin": "5d94b1d2c9b20ae873cef93df7fe321dae0c4cd809c17594b933634f0dd0b10d",
}

# Claims from SECOND-DUMP-COMPARISON.md that we re-verify independently.
CLAIM_IDENTICAL_END = 0x3B0000
CLAIM_DIFF_COUNTS = {0x3B0000: 1, 0x3C0000: 207, 0x3D0000: 78229}

# Layout claims from unpack.txt / scan.txt (flash offsets in the 4 MiB dump).
CLAIM = {
    "entry": 0x78DC8,
    "trapgami": 0x434,
    "init_table": 0x5A0,
    "ps_size": 0xA018C,
    "init_copy_src": 0xA018C, "init_copy_len": 0xF510, "init_copy_dst": 0x04047000,
    "init_lz_src": 0xAF69C, "init_lz_dst": 0x042C9D10, "init_lz_len": 0xDBC4,
    "user_dps": 0xB4C44,
    "user_colb": 0x389C6C,
    "user_capn": 0xB4C54, "user_capn_size": 0x25B128, "user_capn_num": 902,
    "rsso_colb": 0x389C80,
    "rsso_capn": 0x310B94, "rsso_capn_size": 0x78D90, "rsso_capn_num": 210,
    "kern_dps": 0x389C94,
    "imag_colb": 0x3A7A3C, "imag_size": 0x1DD95, "imag_out_size": 0x446A0,
}


def sha256(p: Path) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def compare_dumps(a: bytes, b: bytes) -> dict:
    assert len(a) == len(b), "size mismatch"
    diff_offsets = [i for i in range(len(a)) if a[i] != b[i]]
    by_64k = {}
    for off in diff_offsets:
        blk = off & ~0xFFFF
        by_64k[blk] = by_64k.get(blk, 0) + 1
    first_diff = diff_offsets[0] if diff_offsets else None
    ident_prefix = first_diff is None or first_diff >= CLAIM_IDENTICAL_END
    return {
        "total_diff_bytes": len(diff_offsets),
        "first_diff_offset": None if first_diff is None else hex(first_diff),
        "diff_bytes_per_64k_block": {hex(k): v for k, v in sorted(by_64k.items())},
        "claim_identical_below_0x3B0000_holds": ident_prefix,
        "claim_block_counts_match": all(
            by_64k.get(k, 0) == v for k, v in CLAIM_DIFF_COUNTS.items()
        ) and set(by_64k) == set(CLAIM_DIFF_COUNTS),
    }


def u32(b: bytes, off: int) -> int:
    return struct.unpack_from("<I", b, off)[0]


def verify_container(dump: bytes) -> dict:
    r = {}
    r["size_ok"] = len(dump) == 0x400000
    r["entry_claim"] = hex(CLAIM["entry"])
    r["entry_word_at_0x0"] = hex(u32(dump, 0))
    # SC6531E marker
    r["marker_at_0x20"] = dump[0x20:0x40].hex()

    # init_table at 0x5A0: entries of (src, dst, len, fn) starting 0x604 per scan.txt
    it = []
    for i in range(7):
        off = 0x604 + i * 16
        src, dst, ln, fn = struct.unpack_from("<IIII", dump, off)
        it.append({"idx": i, "src": hex(src), "dst": hex(dst), "len": hex(ln), "fn": hex(fn)})
    r["init_table_entries"] = it
    r["init_table_match_claim"] = (
        it[0]["src"] == hex(CLAIM["init_copy_src"]) and it[0]["len"] == hex(CLAIM["init_copy_len"])
        and it[1]["src"] == hex(CLAIM["init_lz_src"]) and it[1]["dst"] == hex(CLAIM["init_lz_dst"])
    )

    # DRPS/COLB/CAPN: verify claimed magic at claimed offsets by reading actual bytes.
    r["magic_at_0xB4C44"] = dump[0xB4C44:0xB4C4C].hex()
    r["magic_at_0xB4C54"] = dump[0xB4C54:0xB4C5C].hex()
    r["magic_at_0x389C6C"] = dump[0x389C6C:0x389C78].hex()
    r["magic_at_0x310B94"] = dump[0x310B94:0x310B9C].hex()
    r["magic_at_0x389C94"] = dump[0x389C94:0x389C9C].hex()
    r["magic_at_0x3A7A3C"] = dump[0x3A7A3C:0x3A7A44].hex()

    # COLB "user" header fields (magic 'COLB', name, offs, size, ?)
    colb_user = dump[0x389C6C:0x389C94]
    r["colb_user_name"] = colb_user[4:8].decode("ascii", "replace")
    r["colb_user_size"] = hex(u32(dump, 0x389C78))
    # CAPN headers
    r["capn_user_word0"] = hex(u32(dump, 0xB4C54))
    r["capn_user_num"] = u32(dump, 0xB4C60)
    r["capn_rsso_num"] = u32(dump, 0x310BA0)

    # init LZ region header at 0xAF69C (first 32 bytes)
    r["init_lz_header_at_0xAF69C"] = dump[0xAF69C:0xAF6BC].hex()
    return r


def verify_extraction_provance(dump: bytes, first4m_dir: Path) -> dict:
    """Check that extracted init regions actually come from the claimed dump offsets."""
    checks = {}
    p = first4m_dir / "init_04047000.bin"
    if p.exists():
        data = p.read_bytes()
        checks["init_04047000"] = {
            "size_claim": CLAIM["init_copy_len"], "size_actual": len(data),
            "bytes_match_dump": dump[CLAIM["init_copy_src"]:CLAIM["init_copy_src"] + len(data)] == data,
        }
    p = first4m_dir / "init_042c9d10.bin"
    if p.exists():
        data = p.read_bytes()
        # This one is LZ-compressed in the dump; raw compare expected to FAIL.
        raw = dump[CLAIM["init_lz_src"]:CLAIM["init_lz_src"] + len(data)]
        checks["init_042c9d10"] = {
            "size_claim": CLAIM["init_lz_len"], "size_actual": len(data),
            "bytes_match_dump_raw": raw == data,
            "lz_header_first16": dump[CLAIM["init_lz_src"]:CLAIM["init_lz_src"] + 16].hex(),
        }
    p = first4m_dir / "ps.bin"
    if p.exists():
        data = p.read_bytes()
        checks["ps.bin"] = {
            "size_claim": CLAIM["ps_size"], "size_actual": len(data),
            "bytes_match_dump": dump[:len(data)] == data,
        }
    return checks


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--dump1", required=True, help="it5031-first4m.bin")
    ap.add_argument("--dump2", required=True, help="it5031-second-read.bin")
    ap.add_argument("--extracted-dir", required=True, help="first4m/ extracted region dir")
    ap.add_argument("--json", help="write findings JSON here (findings only, never firmware)")
    args = ap.parse_args()

    d1, d2 = Path(args.dump1), Path(args.dump2)
    b1, b2 = d1.read_bytes(), d2.read_bytes()

    result = {
        "tool": "01_verify_dump.py",
        "mode": "read-only",
        "dump1": {"path": str(d1), "size": len(b1), "sha256": sha256(d1)},
        "dump2": {"path": str(d2), "size": len(b2), "sha256": sha256(d2)},
        "handoff_hash_match": {
            "dump1": result_hash_ok(d1.name, b1),
            "dump2": result_hash_ok(d2.name, b2),
        },
        "container": verify_container(b1),
        "extraction_provance": verify_extraction_provance(b1, Path(args.extracted_dir)),
        "dump_comparison": compare_dumps(b1, b2),
    }

    text = json.dumps(result, indent=2)
    print(text)
    if args.json:
        Path(args.json).write_text(text + "\n", encoding="utf-8")
    return 0


def result_hash_ok(name: str, data: bytes) -> bool:
    want = HANDOFF_HASHES.get(name)
    if not want:
        return None  # name not in handoff; nothing to check
    return hashlib.sha256(data).hexdigest() == want


if __name__ == "__main__":
    sys.exit(main())
