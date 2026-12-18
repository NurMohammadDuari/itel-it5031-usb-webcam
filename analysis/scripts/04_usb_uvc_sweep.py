#!/usr/bin/env python3
"""
it5031_analysis/04_usb_uvc_sweep.py
Read-only USB/UVC/MSC descriptor and string sweep over every verified
decompressed region of the IT5031 dump.

Regions analyzed:
  ps.bin, kern.bin, user.bin, rsrc.bin, init_04047000, init_042c9d10,
  init_40000000, init_40002000 (+ the raw flash tail 0x3A7A5C..0x3B0000).

For user.bin / rsrc.bin hits, the containing CAPN entry index is reported
(entries are <=0x1000 bytes each, LZMA-compressed individually).

Checks:
  1. USB device/config/interface/endpoint descriptor chains (structural parse)
  2. UVC evidence: class 0x0E, VC/VS subclass 0x02/0x03, CS descriptors
     (0x24 subtypes), bcdUVC, MJPG/YUY2 fourcc, UVC GUIDs
  3. MSC evidence: class 0x08/0x06/0x50, SCSI strings
  4. VID 0x1782 inventory + all PID candidates
  5. USB/UVC/camera related strings (ASCII + UTF-16LE)
  6. Standard UVC control codes (SET_CUR 0x01 / GET_CUR 0x81 near class bytes)

Writes a JSON findings file. Never modifies inputs.
"""
import argparse
import json
import struct
import sys
from pathlib import Path


def parse_capn_index(prefix: Path):
    """Return list of (start, end) decompressed byte ranges per entry, in order."""
    man = (prefix.with_name(prefix.name + "_manifest.tsv")).read_text().strip().splitlines()[1:]
    idx, pos = [], 0
    for line in man:
        f = line.split("\t")
        dec = int(f[4])
        idx.append((pos, pos + dec))
        pos += dec
    return idx


def find_region(regions, off):
    for name, data, idx in regions:
        if off < len(data):
            if idx and off >= len(data):
                continue
            return name, idx
        continue
    return None, None


def locate(regions, off):
    """Map an offset in concatenated space to region name + entry index."""
    for name, data, idx in regions:
        if off < len(data):
            if idx is None:
                return name, None
            for i, (a, b) in enumerate(idx):
                if a <= off < b:
                    return name, i
            return name, None
    return None, None


def scan_descriptors(data: bytes):
    """Structural scan for plausible USB descriptor chains.
    Returns list of dicts describing config-desc candidates and their interfaces."""
    out = []
    n = len(data)
    for i in range(n - 9):
        if data[i] == 0x09 and data[i + 1] == 0x02:
            total = data[i + 2] | (data[i + 3] << 8)
            nintf = data[i + 4]
            conf = data[i + 5]
            attrs = data[i + 6]
            if not (8 <= total <= 255) or nintf == 0 or nintf > 8 or conf == 0 or conf > 4:
                continue
            if total + i > n:
                continue
            # walk inside the claimed total length
            ifaces, endpoints, cs_descs, ok = [], [], [], True
            p = i + 9
            cur_intf = None
            while p + 2 <= i + total:
                ln = data[p]
                typ = data[p + 1]
                if ln < 2 or p + ln > i + total:
                    ok = False
                    break
                if typ == 0x04 and ln == 9:
                    cur_intf = {
                        "off": p, "bInterfaceNumber": data[p + 2],
                        "bAlternateSetting": data[p + 3],
                        "bNumEndpoints": data[p + 4],
                        "class": data[p + 5], "subclass": data[p + 6],
                        "protocol": data[p + 7],
                    }
                    ifaces.append(cur_intf)
                    endpoints.append(0)
                elif typ == 0x05 and (ln == 7 or ln == 9):
                    endpoints[-1 if endpoints else 0] = (
                        (endpoints[-1 if endpoints else 0] or 0) + 1 if endpoints else 1)
                elif typ == 0x24:
                    cs_descs.append({"off": p, "subtype": data[p + 2],
                                     "len": ln})
                elif typ in (0x21, 0x22, 0x23, 0x25, 0x26, 0x31, 0x36):
                    pass
                p += ln
            eps_per_intf = [0] * max(1, nintf)
            p = i + 9
            ci = -1
            while p + 2 <= i + total:
                ln = data[p]
                typ = data[p + 1]
                if ln < 2:
                    ok = False
                    break
                if typ == 0x04 and ln == 9:
                    ci += 1
                elif typ == 0x05 and ci >= 0 and ci < len(eps_per_intf):
                    eps_per_intf[ci] += 1
                p += ln
            ifaces_ok = (
                len(ifaces) == nintf
                and all(ifaces[k]["bInterfaceNumber"] == k for k in range(len(ifaces)))
                and all(eps_per_intf[k] == ifaces[k]["bNumEndpoints"] for k in range(min(len(ifaces), nintf)))
            )
            classes = [(x["class"], x["subclass"], x["protocol"]) for x in ifaces]
            interesting = any(
                c in (0x08, 0x0E, 0x02, 0x03, 0x01, 0xFF) or s in (0x02, 0x03) or s == 0x01 and c == 0x0E
                for c, s, _ in classes
            )
            if ifaces and (interesting or len(ifaces) >= 1):
                out.append({
                    "off": i, "total": total, "n_intf": nintf,
                    "intf_ok": ifaces_ok, "classes": classes,
                    "cs_subtypes": [c["subtype"] for c in cs_descs],
                })
    return out


def scan_class_requests(data: bytes):
    """Find UVC-class-request byte signatures used by handlers.
    (bmRequestType 0x21/0xA1 with bRequest 0x01/0x81/0x02/0x82/0x03/0x83/0x04/0x84/0x05/0x85)"""
    hits = []
    n = len(data)
    for i in range(n - 4):
        bm = data[i]
        req = data[i + 1]
        if bm in (0x21, 0xA1) and (req & 0x7F) in (0x01, 0x02, 0x03, 0x04, 0x05):
            hits.append({"off": i, "bm": bm, "bRequest": req,
                         "next4": data[i + 2:i + 6].hex()})
    return hits


def scan_strings(data: bytes):
    terms = [
        b"PC Camera", b"SCI USB Camera", b"scicamd", b"UVC", b"uvc",
        b"USBCG", b"USB Camera", b"webcam", b"WebCam", b"WEBCAM",
        b"DCAMERA", b"VideoHandler", b"IMG_GET_FRAME_MUTEX",
        b"capture callback", b"Video Recorder", b"Camera test",
        b"MJPEG", b"MJPG", b"YUY2", b"JENC", b"JPEG",
        b"udisk", b"Udisk", b"UDisk", b"MSC", b"SCSI", b"BULK",
        b"T_USBSERVICE_HANDLER", b"T_USB_VBUS_HANDLER", b"USB Detect", b"USB VBUS",
        b"Q_USB", b"USB Log", b"select USB application",
    ]
    res = {}
    for t in terms:
        hits = []
        start = 0
        while True:
            i = data.find(t, start)
            if i < 0:
                break
            hits.append(i)
            start = i + 1
            if len(hits) > 200:
                break
        if hits:
            res[t.decode("latin1")] = hits[:200]
    # UTF-16LE variants of key terms
    for t in (b"PC Camera", b"USB", b"Camera"):
        wide = b"".join(bytes([c, 0]) for c in t)
        i = data.find(wide)
        if i >= 0:
            res[f"utf16:{t.decode()}"] = [i]
    return res


def scan_vid_pid(data: bytes):
    """All occurrences of VID 0x1782 (LE 82 17) and following PID byte."""
    out = []
    start = 0
    while True:
        i = data.find(b"\x82\x17", start)
        if i < 0 or i + 3 >= len(data):
            break
        out.append({"off": i, "pid": f"{data[i+2]:02x}{data[i+3]:02x}"})
        start = i + 2
    return out


def scan_uvc_specific(data: bytes):
    """bcdUVC (00 01 / 10 01 following 0x24 0x01), MJPG fourcc, UVC GUIDs."""
    hits = {"bcdUVC_candidates": [], "MJPG_fourcc": [], "YUY2_fourcc": [],
            "uvc_guid": []}
    guid = bytes.fromhex("593259590000100080000000".replace(" ", ""))  # partial YUY2 GUID
    uvc_guid = bytes.fromhex("8465ce1100000010008000000010ec")  # partial? not used
    for i in range(len(data) - 4):
        if data[i] == 0x24 and data[i + 1] == 0x01 and 11 < data[i - 2] if i >= 2 else False:
            pass
    start = 0
    while True:
        i = data.find(b"\x24\x01\x00", start)
        if i < 0:
            break
        if i >= 2 and i + 5 <= len(data) and data[i - 2] >= 0x0D:
            bcd = data[i + 3] | (data[i + 4] << 8)
            if bcd in (0x0100, 0x0101, 0x0110, 0x0115):
                hits["bcdUVC_candidates"].append({"off": i - 2, "bcdUVC": hex(bcd)})
        start = i + 1
    start = 0
    while True:
        i = data.find(b"MJPG", start)
        if i < 0:
            break
        hits["MJPG_fourcc"].append(i)
        start = i + 1
    start = 0
    while True:
        i = data.find(b"YUY2", start)
        if i < 0:
            break
        hits["YUY2_fourcc"].append(i)
        start = i + 1
    # YUY2 GUID 32595559-0000-0010-8000-00aa00389b71 (LE bytes)
    g = bytes.fromhex("5955325900000000100080000000aa0000")  # not exact; use find of known bytes
    known = bytes([0x59, 0x55, 0x32, 0x59, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71])
    j = data.find(known)
    if j >= 0:
        hits["uvc_guid"].append({"off": j, "guid": "YUY2"})
    known_mjpg_guid = bytes([0x4D, 0x4A, 0x50, 0x47])  # 'MJPG' ascii guid prefix
    return hits


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", required=True, help="work dir containing decompressed/ and evidence/")
    ap.add_argument("--json", required=True)
    args = ap.parse_args()
    base = Path(args.base)
    dec = base / "decompressed"
    ev = base / "evidence" / "first4m"

    ps = (ev / "ps.bin").read_bytes()
    kern = (dec / "kern.bin").read_bytes()
    user = (dec / "user.bin").read_bytes()
    rsrc = (dec / "rsrc.bin").read_bytes()
    init0 = (ev / "init_04047000.bin").read_bytes()
    init1 = (dec / "init_042c9d10.mine.bin").read_bytes()
    init2 = (ev / "init_40000000.bin").read_bytes()
    init3 = (ev / "init_40002000.bin").read_bytes()
    tail = (base / "evidence" / "it5031-first4m.bin").read_bytes()[0x3A7A5C:0x3B0000]

    uidx = parse_capn_index(dec / "user")
    ridx = parse_capn_index(dec / "rsrc")

    regions = [
        ("ps.bin", ps, None),
        ("kern.bin", kern, None),
        ("user.bin", user, uidx),
        ("rsrc.bin", rsrc, ridx),
        ("init_04047000", init0, None),
        ("init_042c9d10", init1, None),
        ("init_40000000", init2, None),
        ("init_40002000", init3, None),
        ("flash_tail_eq", tail, None),
    ]

    out = {"tool": "04_usb_uvc_sweep.py", "mode": "read-only", "regions": {}}
    for name, data, idx in regions:
        r = {"size": len(data)}
        r["descriptor_chains"] = scan_descriptors(data)
        r["strings"] = scan_strings(data)
        r["vid_pid"] = scan_vid_pid(data)
        r["uvc_specific"] = scan_uvc_specific(data)
        r["class_request_sigs"] = scan_class_requests(data)
        out["regions"][name] = r

    # annotate descriptor chain hits with CAPN entry
    regmap = {name: (data, idx) for name, data, idx in regions}
    for name in ("user.bin", "rsrc.bin"):
        data, idx = regmap[name]
        idx = uidx if name == "user.bin" else ridx
        chains = out["regions"][name]["descriptor_chains"]
        for c in chains:
            e = None
            for i, (a, b) in enumerate(idx):
                if a <= c["off"] < b:
                    e = i
                    break
            c["capn_entry"] = e

    text = json.dumps(out, indent=2)
    Path(args.json).write_text(text + "\n", encoding="utf-8")

    # console summary
    print("== descriptor chains ==")
    for name, r in out["regions"].items():
        ch = r["descriptor_chains"]
        if ch:
            print(f"{name}: {len(ch)} chains")
            for c in ch[:12]:
                print("   ", {k: c[k] for k in ("off", "total", "n_intf", "intf_ok", "classes", "capn_entry") if k in c})
    print("== key strings ==")
    for name, r in out["regions"].items():
        for k, hits in r["strings"].items():
            if len(hits) and k in ("UVC", "uvc", "SCI USB Camera", "scicamd", "PC Camera",
                                   "USBCG", "T_USBSERVICE_HANDLER", "USB Camera", "webcam",
                                   "MJPEG", "MJPG", "YUY2", "SCSI"):
                print(f"{name}: {k} x{len(hits)} at {[hex(h) for h in hits[:8]]}")
    print("== VID 1782 inventory ==")
    pids = {}
    for name, r in out["regions"].items():
        for v in r["vid_pid"]:
            pids.setdefault(v["pid"], []).append(f"{name}@{hex(v['off'])}")
    for pid, where in sorted(pids.items()):
        print(f"PID {pid}: {len(where)} x  e.g. {where[:6]}")
    print("== UVC-specific ==")
    for name, r in out["regions"].items():
        u = r["uvc_specific"]
        if u["bcdUVC_candidates"] or u["MJPG_fourcc"] or u["YUY2_fourcc"] or u["uvc_guid"]:
            print(name, {k: [x if isinstance(x, int) else (hex(x['off']) if 'off' in x else x) for x in v]
                         for k, v in u.items() if v})
    print("== class request sigs ==")
    for name, r in out["regions"].items():
        n = len(r["class_request_sigs"])
        if n:
            print(f"{name}: {n} bm21/a1 sigs; first 5: {[(hex(s['off']), hex(s['bm']), hex(s['bRequest'])) for s in r['class_request_sigs'][:5]]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
