#!/bin/bash
# Read-only inventory. No capture, installation or log files.
set -u
export LC_ALL=C
shopt -s nullglob
root=${MEDIA_REPORT_ROOT:-}

run() {
    local output status
    printf '\n$ %s\n' "$*"
    if ! command -v "$1" >/dev/null; then
        echo "[missing tool: $1]"
        return
    fi
    output=$("$@" 2>&1)
    status=$?
    case ${output,,} in
        *permission\ denied*|*operation\ not\ permitted*|*access\ denied*) echo '[permission denied]' ;;
        *no\ such\ file*|*no\ such\ device*|*no\ cameras*|*no\ devices*) echo '[device absent]' ;;
        *) if (( status )); then echo "[failed: $status]"; fi ;;
    esac
    if [[ -z $output && $status == 0 ]]; then
        echo '[no entries]'
    else
        printf '%s\n' "$output" | awk '!/\/home\/|@|[Ss]erial [Nn]umber/'
    fi
}

inventory() {
    local path
    if (( ! $# )); then echo '[no matches]'; fi
    for path in "$@"; do printf '%s\n' "${path#"$root"}"; done
}

camera_errors() {
    if ! command -v dmesg >/dev/null; then
        echo '[missing tool: dmesg]'
        return
    fi
    dmesg 2>&1 | awk '
        {
            line = tolower($0)
            if (line ~ /^dmesg:.*(permission denied|operation not permitted)/) denied=1
            if (line ~ /(ipu6|ov02c10|ovti02c1|int3472|ipu.bridge|ivsc)/ &&
                line ~ /(error|fail|timeout|timed out|not found|defer|probe.*-[0-9]+)/ &&
                line !~ /(serial|uuid|\/home\/|cmdline|command line|@|audit:)/) print
        }
        END {if (denied) print "[permission denied: dmesg]"}
    '
    if (( PIPESTATUS[0] )); then echo '[kernel log unavailable]'; fi
}

kernel=$(uname -r)
printf 'Kernel %s\n' "$kernel"
grep '^PRETTY_NAME=' "$root/etc/os-release" 2>/dev/null
if [[ $kernel == *microsoft* ]]; then echo 'WSL: physical camera access unverified'; fi
run lspci -nnk -d 8086:a75d
echo 'ACPI and I2C bindings'
devices=("$root"/sys/bus/{acpi,i2c}/devices/*{OVTI02C1,INT3472}*)
if (( ! ${#devices[@]} )); then echo '[no matching devices]'; fi
for dev in "${devices[@]}"; do
    binding=$(readlink "$dev/driver") || binding=unbound
    printf '%s driver=%s\n' "${dev##*/}" "${binding##*/}"
done
echo 'Loaded or built-in modules'
inventory "$root"/sys/module/*{ipu6,ov02c10,int3472,ipu_bridge}*
echo 'IPU6 firmware files'
inventory "$root"/lib/firmware/{,intel/,intel/ipu/}*ipu6*.bin*
echo 'Media nodes'
media=("$root"/dev/media*)
if (( ! ${#media[@]} )); then
    echo '[no media devices]'
    command -v media-ctl >/dev/null || echo '[missing tool: media-ctl]'
fi
for node in "${media[@]}"; do run media-ctl -d "$node" -p; done
inventory "$root"/dev/{video,v4l-subdev}[0-9]*
run v4l2-ctl --list-devices
run cam -l
echo 'Camera firmware and probe errors'
camera_errors
