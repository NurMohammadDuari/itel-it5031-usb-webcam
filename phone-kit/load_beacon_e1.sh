#!/bin/sh
# E1 RAM-only standalone UVC beacon experiment.
# Unlike `fdl`, `ram_exec` does not expect the standalone beacon to answer an
# FDL2 version/ACK handshake. It only uploads to RAM and sends EXEC_DATA.
# There is no write_flash, write_part, erase, repartition, or flash operation.
set -eu

KIT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SPD="$KIT_DIR/linux/spd_dump"
FDL1="${IT5031_FDL1:-$KIT_DIR/it5031-wds055-fdl1.bin}"
BEACON="$KIT_DIR/../uvc-reference/ram_load/uvc_beacon.bin"
EXPECTED_BEACON_SHA="16aedf917746b8b78fa929031bdfcf6f9708ed0ca0fb7cf65e775f6dafdf584c"


for path in "$SPD" "$FDL1" "$BEACON"; do
    [ -f "$path" ] || { echo "missing: $path" >&2; exit 1; }
done

actual=$(sha256sum "$BEACON" | awk '{print $1}')
[ "$actual" = "$EXPECTED_BEACON_SHA" ] || {
    echo "beacon SHA-256 mismatch; refusing to load" >&2
    exit 1
}

echo "RAM-only E1: uploading standalone UVC beacon; no NOR write is possible."
echo "Expected failure recovery: unplug USB, remove/reinsert battery, re-enter 1782:4d00."
exec "$SPD" --wait 300 \
    fdl "$FDL1" 0x40004000 \
    ram_exec "$BEACON" 0x14000000
