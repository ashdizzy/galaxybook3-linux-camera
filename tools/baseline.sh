#!/bin/sh
# Read only the hardware identifiers and bindings needed for this board.
set -eu
export LC_ALL=C
sys=/sys

if [ "$(uname -s)" != Linux ] || [ ! -d "$sys/bus" ]; then
    echo 'Run on the Galaxy Book booted into Ubuntu with sysfs mounted.' >&2
    exit 1
fi

printf 'Kernel: %s\n' "$(uname -r)"
if [ -r /etc/os-release ]; then
    grep '^PRETTY_NAME=' /etc/os-release || :
fi
if [ -r "$sys/class/dmi/id/product_name" ]; then
    printf 'Model: %s\n' "$(cat "$sys/class/dmi/id/product_name")"
fi

binding() {
    if target=$(readlink "$1/driver"); then
        printf '%s driver=%s\n' "${1##*/}" "${target##*/}"
    else
        printf '%s driver=unbound-or-inaccessible\n' "${1##*/}"
    fi
}

for id in OVTI02C1 INT3472; do
    seen=no
    for bus in acpi i2c platform; do
        for dev in "$sys/bus/$bus/devices/"*"$id":*; do
            [ -d "$dev" ] || continue
            seen=yes
            printf '%s ' "$bus"
            binding "$dev"
        done
    done
    [ "$seen" = yes ] || printf '%s not visible\n' "$id"
done

seen=no
for dev in "$sys"/bus/pci/devices/*; do
    [ -r "$dev/vendor" ] && [ -r "$dev/device" ] || continue
    [ "$(cat "$dev/vendor")" = 0x8086 ] || continue
    [ "$(cat "$dev/device")" = 0xa75d ] || continue
    seen=yes
    printf 'PCI 8086:a75d '
    binding "$dev"
done
[ "$seen" = yes ] || echo 'PCI 8086:a75d not visible'

seen=no
for node in /dev/media* /dev/video* /dev/v4l-subdev*; do
    [ -c "$node" ] || continue
    seen=yes
    printf '%s\n' "$node"
done
[ "$seen" = yes ] || echo 'No media, video or V4L2 subdevice nodes visible'
