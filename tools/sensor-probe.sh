#!/bin/bash
# Run as the desktop user. Only kernel log and debugfs reads use sudo.
set -u
export LC_ALL=C
shopt -s nullglob
echo "960QFG sensor probe snapshot: $(uname -r)"
for dev in /sys/bus/i2c/devices/i2c-OVTI02C1:00 /sys/bus/platform/devices/INT3472:*; do
    printf '%s: ' "${dev##*/}"
    if [[ ! -d $dev ]]; then
        echo '[device missing or inaccessible]'
    elif [[ ! -x $dev ]]; then
        echo '[permission denied]'
    elif driver=$(readlink "$dev/driver"); then
        echo "driver=${driver##*/}"
    elif [[ -L $dev/driver ]]; then
        echo '[driver link inaccessible]'
    else
        echo '[no driver link]'
    fi
done

camera_lines() {
    awk '
        {
            line=tolower($0)
            if (line ~ /(ovti02c1|ov02c10|int3472|ipu6|ipu.bridge|ivsc|0000:00:05\.0)/ &&
                line !~ /(serial|uuid|\/home\/|cmdline|command line|@|audit:)/) {
                print
                found=1
            }
        }
        END {if (!found) print "[no matching lines in input]"}
    '
}

echo 'Camera messages from this boot'
sudo journalctl -k -b --no-pager -o short-monotonic | camera_lines
if (( PIPESTATUS[0] )); then echo '[kernel journal unavailable]'; fi
echo 'Pending camera probes (if debugfs is already available)'
sudo cat /sys/kernel/debug/devices_deferred | camera_lines
if (( PIPESTATUS[0] )); then echo '[deferred list unavailable]'; fi
