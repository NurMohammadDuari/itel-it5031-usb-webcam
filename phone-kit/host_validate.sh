#!/bin/sh
# host_validate.sh - PC-side validation for the IT5031 RAM-load experiments.
# Run this ON THE LINUX PC, not on the phone. Companion to
# ram_load/RAM-LOAD-RUNBOOK.md (experiment E1 acceptance criteria).
# Identity 1782:4D80 is the placeholder PID in uvc/uvc_desc.h (UVC_PID).

PID=1782:4d80
OUT="validate_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$OUT"

echo "[1/5] device enumeration"
lsusb | tee "$OUT/lsusb.txt"
if ! lsusb -d "$PID" >/dev/null 2>&1; then
    echo "FAIL: $PID not present. The beacon is not enumerating."
    echo "  - watch 'dmesg -w' during the load attempt"
    echo "  - capture usbmon around the load (step [5]) and re-run"
    exit 1
fi

echo "[2/5] descriptor dump (bcdUVC, classes, endpoints)"
lsusb -v -d "$PID" >"$OUT/lsusb_v.txt" 2>&1 || true
grep -E 'bcdUVC|bDeviceClass|bInterfaceClass|bEndpointAddress|wMaxPacketSize|idProduct|iProduct' \
    "$OUT/lsusb_v.txt" | tee "$OUT/summary.txt"
# Acceptance: bcdUVC 1.10, bInterfaceClass 0x0E (video), EP 0x83 bulk IN.

echo "[3/5] uvcvideo driver binding"
dmesg | tail -n 40 >"$OUT/dmesg_tail.txt"
grep -iE 'uvc|1782:4d80' "$OUT/dmesg_tail.txt" || true
ls -l /dev/video* 2>/dev/null || echo "no /dev/video* node yet"

echo "[4/5] 30-frame MJPEG capture"
V4L2DEV=$(ls /dev/video* 2>/dev/null | head -n 1)
if [ -n "$V4L2DEV" ]; then
    v4l2-ctl -d "$V4L2DEV" --list-formats-ext | tee "$OUT/formats.txt"
    v4l2-ctl -d "$V4L2DEV" \
        --set-fmt-video=width=320,height=240,pixelformat=MJPG \
        --stream-mmap --stream-count=30 --stream-to="$OUT/cap.mjpeg"
    ffmpeg -y -loglevel warning -f mjpeg -i "$OUT/cap.mjpeg" \
        "$OUT/frame_%03d.jpg"
    ls -l "$OUT" | tail -n 6
    echo "SUCCESS: frames decoded in $OUT/ (frame_001.jpg = test pattern)"
else
    echo "SKIP: no /dev/video node - driver did not bind (see dmesg tail)"
fi

echo "[5/5] usbmon wire capture (manual, bring-up debugging)"
cat <<'EOF'
  sudo modprobe usbmon
  ls /sys/kernel/debug/usb/usbmon        # pick the bus the phone sits on
  sudo tshark -i usbmon1 -w "$OUT/usbmon.pcapng"   # then re-load beacon
  Useful filters: usb.transfer_type == 0x02 (control), 0x03 (bulk)
  Expect: probe/commit controls carrying 34 bytes, then bulk IN packets
          with 12-byte UVC headers, FID toggling 0/1 and EOF on the last
          packet of each frame (compare host_test traces).EOF
