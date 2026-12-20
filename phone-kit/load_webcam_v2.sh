#!/bin/sh
# RAM-only IT5031 loader scaffold.
# This script uses only `fdl` commands; it has no write_flash, write_part,
# erase, repartition, or flash-image operation.
set -eu

KIT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BEACON="$KIT_DIR/../uvc-reference/ram_load/uvc_beacon.bin"
FDL1="${IT5031_FDL1:-$KIT_DIR/it5031-wds055-fdl1.bin}"
EXPECTED_BEACON_SHA="16aedf917746b8b78fa929031bdfcf6f9708ed0ca0fb7cf65e775f6dafdf584c"
FDL2="${IT5031_FDL2:-$KIT_DIR/it5031-wds055-fdl2.bin}"
SPD="$KIT_DIR/linux/spd_dump"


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
6. The loader loads FDL1 then the UVC beacon via ram_exec.

If 1782:4d00 never appears, stop and do not try flash commands.
EOF

exec "$SPD" --wait 300 \
    fdl "$FDL1" 0x40004000 \
    ram_exec "$BEACON" 0x14000000
