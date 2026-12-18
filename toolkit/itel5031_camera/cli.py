from __future__ import annotations
import argparse, hashlib, json, re, sys, time
from pathlib import Path

CAMERA = (0x1782, 0x4D04)
BOOT = (0x1782, 0x4D00)
TERMS = (b"PC Camera", b"SCI USB Camera", b"scicamd", b"VideoHandler", b"DCAMERA")

def audit(path: Path) -> dict:
    data = path.read_bytes()
    hits = {}
    for term in TERMS:
        hits[term.decode()] = [m.start() for m in re.finditer(re.escape(term), data, re.I)]
    return {"path": str(path), "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
            "strings": {k: [hex(x) for x in v[:50]] for k, v in hits.items()},
            "camera_pid_bytes": [hex(m.start()) for m in re.finditer(b"\\x82\\x17\\x04\\x4d", data)],
            "boot_pid_bytes": [hex(m.start()) for m in re.finditer(b"\\x82\\x17\\x00\\x4d", data)]}

def usb_rows():
    try:
        import usb.core, usb.util
    except ImportError:
        raise SystemExit("Install dependency first: python3 -m pip install -e .")
    rows = []
    for d in usb.core.find(find_all=True) or []:
        role = "legacy-camera" if (d.idVendor, d.idProduct) == CAMERA else "bootloader" if (d.idVendor, d.idProduct) == BOOT else "other"
        row = {"vid": f"{d.idVendor:04x}", "pid": f"{d.idProduct:04x}", "role": role, "interfaces": []}
        for cfg in d:
            for intf in cfg:
                row["interfaces"].append({"number": intf.bInterfaceNumber, "alternate": intf.bAlternateSetting,
                    "class": intf.bInterfaceClass, "subclass": intf.bInterfaceSubClass,
                    "endpoints": [{"address": f"0x{e.bEndpointAddress:02x}", "type": usb.util.endpoint_type(e.bmAttributes), "max_packet": e.wMaxPacketSize} for e in intf]})
        rows.append(row)
    return rows

def watch(seconds: int):
    end, old = time.monotonic() + seconds, None
    while time.monotonic() < end:
        rows = usb_rows(); state = json.dumps(rows, sort_keys=True)
        if state != old:
            print(json.dumps({"event": "usb-state", "devices": rows})); old = state
        time.sleep(.25)

def main(argv=None):
    p = argparse.ArgumentParser(prog="it5031-camera")
    sub = p.add_subparsers(dest="cmd", required=True)
    a = sub.add_parser("audit"); a.add_argument("path", type=Path); a.add_argument("--json", type=Path)
    sub.add_parser("list")
    w = sub.add_parser("watch"); w.add_argument("--seconds", type=int, default=60)
    args = p.parse_args(argv)
    if args.cmd == "audit":
        text = json.dumps(audit(args.path), indent=2); print(text)
        if args.json: args.json.write_text(text + "\n", encoding="utf-8")
    elif args.cmd == "list": print(json.dumps(usb_rows(), indent=2))
    else: watch(args.seconds)

if __name__ == "__main__":
    main()
