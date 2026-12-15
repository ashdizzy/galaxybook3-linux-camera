#!/bin/bash
# Compile a temporary copy only. Never sign, install or load the module.
set -euo pipefail
export LC_ALL=C
trap 'echo "BUILD CHECK FAILED (line $LINENO)" >&2' ERR
src=$(cd "$(dirname "$0")/../driver" && pwd)
kernel=$(uname -r)
headers=${KDIR:-/lib/modules/$kernel/build}
echo "Running kernel: $kernel"
echo "Target headers: $headers"
echo 'V4L2 RAW10 build check only. No hardware access.'
work=$(mktemp -d /tmp/gb3-build.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
gcc -std=c11 -Wall -Wextra -Werror "$src/../tests/id-clock.c" -o "$work/id-clock"
"$work/id-clock"
bash "$src/../tests/probe-paths.sh"
cp "$src/Makefile" "$src/gb3_ov02c10.c" "$src/gb3_clock.h" "$src/gb3_regs.h" "$work/"
make -C "$work" KDIR="$headers"
echo "Module version: $(modinfo -F version "$work/gb3_ov02c10.ko")"
magic=$(modinfo -F vermagic "$work/gb3_ov02c10.ko")
echo "vermagic: $magic"
if [[ -z ${KDIR:-} && ${magic%% *} != "$kernel" ]]; then
    echo 'BUILD CHECK FAILED: kernel release mismatch'
    exit 1
fi
echo 'BUILD CHECK PASSED. No module installed or loaded.'
for tool in media-ctl v4l2-ctl cam; do
    command -v "$tool" >/dev/null && echo "$tool available" || echo "$tool missing"
done
