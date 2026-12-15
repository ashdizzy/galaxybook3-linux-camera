#!/bin/bash
# Read only the existing mapping. Do not mount debugfs or change lockdown.
set -u
export LC_ALL=C
echo "960QFG supply map: $(uname -r)"
sudo cat /sys/kernel/debug/regulator/supply_map | awk '
    tolower($0) ~ /ovti02c1|ov02c10|int3472/ { print; count++ }
    END { if (!count) exit 3 }
'
status=("${PIPESTATUS[@]}")
if (( status[0] != 0 )); then
    echo '[supply map unavailable]'
    exit 1
elif (( status[1] == 3 )); then
    echo '[no matching camera entries]'
elif (( status[1] != 0 )); then
    echo '[filter failed]'
    exit 1
fi
