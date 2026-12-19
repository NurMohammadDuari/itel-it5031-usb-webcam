#!/bin/sh
# RAM-only IT5031 loader scaffold.
# This script uses only `fdl` commands; it has no write_flash, write_part,
# erase, repartition, or flash-image operation.
set -eu

KIT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BEACON="$KIT_DIR/../uvc-reference/ram_load/uvc_beacon.bin"
FDL1="${IT5031_FDL1:-$KIT_DIR/it5031-wds055-fdl1.bin}"
FDL2="${IT5031_FDL2:-$KIT_DIR/it5031-wds055-fdl2.bin}"
SPD="$KIT_DIR/linux/spd_dump"
EXPECTED_BEACON_SHA="01ef7e988a2e0c5acb912d96b0134777e7ea6e5eb9940909d1420321a1e4c53a"

for path in "$SPD" "$FDL1" "$BEACON"; do
    if [ ! -f "$path" ]; then
        echo "missing: $path" >&2
        exit 1
    fi
done

if [ ! -f "$FDL2" ]; then
    echo "missing exact IT5031 FDL2: $FDL2" >&2
    echo "Set IT5031_FDL2=/path/to/fdl2.bin after extracting it from the matching WDS055 firmware." >&2
    echo "Refusing to send the webcam beacon as FDL2." >&2
    exit 1
fi

actual=$(sha256sum "$BEACON" | awk '{print $1}')
if [ "$actual" != "$EXPECTED_BEACON_SHA" ]; then
    echo "beacon SHA-256 mismatch; refusing to load" >&2
    exit 1
fi

cat <<'EOF'
RAM-only IT5031 webcam experiment

1. This script never writes, erases, repartitions, or flashes NOR.
2. Disconnect the phone.
3. Remove the battery for 10 seconds and put it back.
4. Hold the numeric 1 key while reconnecting USB.
5. Wait for 1782:4d00, the Spreadtrum download identity.
6. The loader will load the matched FDL2 into RAM.

This stage only loads the phone-matched FDL2 into RAM; it does not load the
experimental webcam beacon. If 1782:4d00 never appears, stop and do not try
flash commands.
EOF

exec "$SPD" --wait 300 \
    fdl "$FDL1" 0x40004000 \
    fdl "$FDL2" 0x14000000
