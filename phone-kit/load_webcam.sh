#!/bin/sh
# load_webcam.sh - one command: turn the IT5031 into a webcam for this session.
#
# Loads (RAM ONLY, no flash write):
#   1. nor_fdl1.bin    -> phone RAM 0x40004000  (USB/flash loader stage)
#   2. uvc_beacon.bin  -> phone RAM 0x14000000  (the UVC webcam payload)
#
# The phone then enumerates on the PC as a USB video class camera
# (1782:4D80) streaming a built-in test JPEG. Unplug + battery out +
# power on = the phone boots its normal firmware, completely unchanged.
#
# Usage:  ./load_webcam.sh
# Start this script FIRST, then connect the phone in download mode
# (see README-FIRST.md). spd_dump waits up to 300 s for the phone.
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR"

if [ ! -x linux/spd_dump ]; then
    echo "ERROR: linux/spd_dump missing or not executable (chmod +x linux/spd_dump)."
    exit 1
fi

cat <<'EOF'
------------------------------------------------------------
 IT5031 -> webcam (RAM load, nothing is written to flash)
------------------------------------------------------------
 1. Remove the battery for 10 s, put it back.
 2. HOLD the boot key (try: center key, call key, *, 0, 9)...
 3. ...and plug in the USB cable while holding it.
    (Keep the script running - it waits up to 300 s.)
 4. When the phone connects, this script loads the webcam payload.
    The tool DISCONNECTING right after is the SUCCESS signal.
 5. Check the camera:  sh host_validate.sh
------------------------------------------------------------
EOF

exec ./linux/spd_dump \
    fdl nor_fdl1.bin 0x40004000 \
    fdl uvc_beacon.bin 0x14000000
