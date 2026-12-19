#!/bin/sh
# verify_flash_backup.sh - OPTIONAL first run (recommended).
# Proves the load path read-only: reads the first 4 MiB of the phone's
# flash back over USB and compares SHA-256 against the verified dump.
# NOTHING is written to flash.
#
# Expected SHA-256 (it5031-first4m.bin from the handoff):
#   14b843ec08023f14c7c7041a7b78151d3b7ce422102077d5b5614e9e458449c7
#
# Usage:  ./verify_flash_backup.sh     (start first, then connect the phone)
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$DIR"
EXPECT=14b843ec08023f14c7c7041a7b78151d3b7ce422102077d5b5614e9e458449c7

cat <<'EOF'
------------------------------------------------------------
 E0-lite: read-back verification (read-only)
------------------------------------------------------------
 Start this script, then connect the phone in download mode
 (battery out 10 s -> back in, hold boot key, plug USB).
------------------------------------------------------------
EOF

./linux/spd_dump \
    fdl nor_fdl1.bin 0x40004000 \
    read_flash 0x80000003 0 0x400000 readback.bin \
    power_off

GOT=$(sha256sum readback.bin | cut -d' ' -f1)
echo "read-back SHA-256: $GOT"
echo "expected SHA-256 : $EXPECT"
if [ "$GOT" = "$EXPECT" ]; then
    echo "MATCH - load path proven, flash content intact. Safe to run load_webcam.sh"
else
    echo "MISMATCH - do NOT proceed; capture spd_dump output and report it."
    exit 1
fi
