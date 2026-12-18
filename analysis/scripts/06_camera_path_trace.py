#!/usr/bin/env python3
"""
it5031_analysis/06_camera_path_trace.py
Read-only trace of the camera frame-capture and MJPEG pipeline in user.bin,
plus the USB-application mode resources in rsrc.bin.

Establishes (all verifiable from the decompressed, hash-verified regions):
  * DCAMERA task/queue strings and their CAPN entry attribution
  * IMG frame-mutex machinery (handles stored in init1 RAM 0x042CCFB8+)
  * capture callback semaphore and audio callback semaphore
  * hardware JPEG encoder evidence (JPEG_DEC_ENC_SEMAPHORE, JPEG_CTL/BSM/VLC)
  * MJPG_ENC queue/task for the video recorder
  * recorder format fourcc table (wav/MJPG/h263/mp4v/udisk)
  * USB application UI resources (PC Camera option, denial strings)
  * absence checks (no UVC, no 4D04, no video class) — cross-checked again here

Writes JSON findings. Never modifies inputs.
"""
import argparse
import json
import struct
import sys
from pathlib import Path

USER_STRINGS = {
    "DCAMERA Queue": 0x238574,
    "T_DCAMERA": 0x238584,
    "DCAMERA Timer": 0x2A5518,
    "IMG_GET_FRAME_MUTEX": 0x8BA0,
    "IMG_GET_INFO_MUTEX": 0x8BB4,
    "capture callback semaphore": 0x21A5EC,
    "callback audio semaphore": 0x21A608,
    "JPEG_DEC_ENC_SEMAP": 0x9D024,
    "JPEG_FREE_RES_SEMAP": 0x9D038,
    "JPEG_CTL: polling the vlc is done!": 0x11B894,
    "BSM_DEBUG: polling bsm status": 0x11B5A0,
    "jpg encoder wrapper module": 0x119800,
    "MJPG_ENC queue": 0x119850,
    "MJPG_ENC": 0x119860,
    "encoder, using dsp to encoding": 0x1420F4,
    "SENSOR SYNC MUTEX": 0x2A5920,
    "VideoHandler (MP4 mux)": 0x140364,
    "wavfMJPG (formats)": 0x9AC3C,
    "JPEG Codec": 0x97E92,
}
RSRC_STRINGS = {
    "PC Camera": 0xBB634,
    "Please select USB application": 0xBB5E4,
    "denial: PC camera": 0x5F628,
    "denial: U disk": 0x5F5F4,
}


def load_manifest(prefix: Path):
    man = (prefix.with_name(prefix.name + "_manifest.tsv")).read_text().strip().splitlines()[1:]
    ranges = []
    pos = 0
    for line in man:
        f = line.split("\t")
        dec = int(f[4])
        ranges.append((pos, pos + dec))
        pos += dec
    return ranges


def entry_of(ranges, off):
    for k, (a, b) in enumerate(ranges):
        if a <= off < b:
            return {"entry": k, "start": a, "end": b}
    return None


def needle_for(label: str) -> bytes:
    """Strip analysis-only prefixes ('denial: ', 'x (2)') and table-label suffixes."""
    s = label
    if s.startswith("denial: "):
        s = "Current application doesn't allow to start " + s[len("denial: "):] + "!"
    s = s.split(" (")[0]
    return s.encode("latin1")


def verify_strings(name, data, table):
    out = {}
    for label, off in table.items():
        ok = needle_for(label) in data[off:off + len(label) + 8]
        out[label] = {"offset": hex(off), "verified": bool(ok),
                      "context": data[max(0, off - 8):off + 40].decode("latin1", "replace")}
    return out


def check_absences(workdir: Path):
    """Re-verify no UVC/4D04 evidence across every region."""
    ev = workdir / "evidence" / "first4m"
    dec = workdir / "decompressed"
    regions = {
        "ps.bin": (ev / "ps.bin").read_bytes(),
        "kern.bin": (dec / "kern.bin").read_bytes(),
        "user.bin": (dec / "user.bin").read_bytes(),
        "rsrc.bin": (dec / "rsrc.bin").read_bytes(),
        "init_04047000": (ev / "init_04047000.bin").read_bytes(),
        "init_042c9d10": (dec / "init_042c9d10.mine.bin").read_bytes(),
    }
    dump = (workdir / "evidence" / "it5031-first4m.bin").read_bytes()
    res = {}
    for name, data in regions.items():
        res[name] = {
            "pid_4d04_bytes_82_17_04_4d": data.find(b"\x82\x17\x04\x4d"),
            "interface_class_0x0e_chain_09_04_00_00_xx_0e": len(
                [i for i in range(len(data) - 9)
                 if data[i] == 0x09 and data[i + 1] == 0x04 and data[i + 5] == 0x0E]),
            "string_sci_usb_camera": data.find(b"SCI USB Camera"),
            "string_scicamd": data.find(b"scicamd"),
        }
    res["full_dump"] = {
        "pid_4d04_bytes_82_17_04_4d": dump.find(b"\x82\x17\x04\x4d"),
        "pid_4d00_bytes": len([i for i in range(len(dump) - 3)
                               if dump[i:i + 4] == b"\x82\x17\x00\x4d"]),
        "pid_4d01_bytes": len([i for i in range(len(dump) - 3)
                               if dump[i:i + 4] == b"\x82\x17\x01\x4d"]),
    }
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--json", required=True)
    args = ap.parse_args()
    wd = Path(args.workdir)
    dec = wd / "decompressed"
    ev = wd / "evidence" / "first4m"
    user = (dec / "user.bin").read_bytes()
    rsrc = (dec / "rsrc.bin").read_bytes()
    init1 = (dec / "init_042c9d10.mine.bin").read_bytes()

    uranges = load_manifest(dec / "user")
    rranges = load_manifest(dec / "rsrc")

    res = {"tool": "06_camera_path_trace.py", "mode": "read-only"}

    res["user_strings"] = {}
    for label, off in USER_STRINGS.items():
        n = needle_for(label)
        verified = n in user[off:off + len(n) + 8]
        ent = entry_of(uranges, off)
        res["user_strings"][label] = {
            "offset": hex(off), "verified": verified, "capn_entry": ent,
        }

    res["rsrc_strings"] = {}
    for label, off in RSRC_STRINGS.items():
        n = needle_for(label)
        verified = n in rsrc[off:off + len(n) + 8]
        ent = entry_of(rranges, off)
        res["rsrc_strings"][label] = {
            "offset": hex(off), "verified": verified, "capn_entry": ent,
        }

    # init1 shared-state pointer referenced from user.bin IMG mutex code (pool at 0x8b9c)
    pool = struct.unpack_from("<I", user, 0x8B9C)[0]
    res["img_mutex_pool_word"] = {"file_offset": "0x8B9C", "value": hex(pool),
                                  "in_init1": 0x042C9D10 <= pool < 0x042D78D4,
                                  "init1_file_offset": hex(pool - 0x042C9D10)}

    # disassembly snippet of the mutex-guarded IMG op (evidence of frame ops)
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_LITTLE_ENDIAN
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_LITTLE_ENDIAN)
    md.skipdata = True
    snippet = []
    for ins in md.disasm(user[0x8B7E:0x8B9C], 0x8B7E):
        snippet.append(f"{ins.address:06x}: {ins.mnemonic} {ins.op_str}")
    res["img_op_disasm"] = snippet

    # fourcc / recorder format table
    tbl = user[0x9AC30:0x9AC70]
    res["recorder_format_table"] = {
        "offset": "0x9AC30", "bytes": tbl.hex(),
        "ascii": tbl.decode("latin1", "replace"),
    }

    res["absence_checks"] = check_absences(wd)

    Path(args.json).write_text(json.dumps(res, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: res[k] for k in ("img_mutex_pool_word", "recorder_format_table")},
                     indent=2))
    print("verified user strings:",
          sum(1 for v in res["user_strings"].values() if v["verified"]), "/",
          len(res["user_strings"]))
    print("verified rsrc strings:",
          sum(1 for v in res["rsrc_strings"].values() if v["verified"]), "/",
          len(res["rsrc_strings"]))
    print("absence checks (pid 4d04 occurrences per region):",
          {k: v["pid_4d04_bytes_82_17_04_4d"] for k, v in res["absence_checks"].items()
           if k != "full_dump"}, "full dump:",
          res["absence_checks"]["full_dump"]["pid_4d04_bytes_82_17_04_4d"])
    print("class 0x0E interface chains:",
          {k: v["interface_class_0x0e_chain_09_04_00_00_xx_0e"]
           for k, v in res["absence_checks"].items() if k != "full_dump"})
    return 0


if __name__ == "__main__":
    sys.exit(main())
