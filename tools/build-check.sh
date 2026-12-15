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
echo 'Identification module only. This build still requires 19.2 MHz at probe.'
work=$(mktemp -d /tmp/gb3-build.XXXXXXXX)
trap 'rm -rf -- "$work"' EXIT
cp "$src/Makefile" "$src/gb3_ov02c10.c" "$work/"
make -C "$work" KDIR="$headers"
magic=$(modinfo -F vermagic "$work/gb3_ov02c10.ko")
echo "vermagic: $magic"
if [[ -z ${KDIR:-} && ${magic%% *} != "$kernel" ]]; then
    echo 'BUILD CHECK FAILED: kernel release mismatch'
    exit 1
fi
echo 'BUILD CHECK PASSED. No module installed or loaded.'
