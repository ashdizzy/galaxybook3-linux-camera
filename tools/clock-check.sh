#!/bin/bash
# Read-only. No module operations or hardware writes.
export LC_ALL=C
kernel=$(uname -r)
echo "960QFG clock and build check: $kernel $(uname -m)"
build=/lib/modules/$kernel/build
for f in Makefile include/generated/autoconf.h Module.symvers; do
    if [[ -r $build/$f ]]; then echo "$f present"; else echo "$f unavailable"; fi
done
for tool in gcc make; do
    if command -v "$tool" >/dev/null; then "$tool" --version | head -1
    else echo "$tool missing"; fi
done
if command -v mokutil >/dev/null; then mokutil --sb-state; else echo 'Secure Boot unknown (mokutil missing)'; fi
if [[ -r /sys/kernel/security/lockdown ]]; then cat /sys/kernel/security/lockdown; fi
if command -v modinfo >/dev/null; then modinfo -F vermagic ov02c10; fi
echo 'Camera clock entries (kernel-reported rates in Hz)'
if [[ -r /sys/kernel/debug/clk/clk_summary ]]; then
    cat /sys/kernel/debug/clk/clk_summary
elif command -v sudo >/dev/null; then
    sudo cat /sys/kernel/debug/clk/clk_summary
else
    exit 1
fi | awk 'tolower($0) ~ /ovti02c1|ov02c10|int3472|ipu6|camera|camclk/ { print; found=1 }
          END { if (!found) print "[no matching clock entries]" }'
if (( PIPESTATUS[0] )); then echo '[clock summary unavailable]'; fi
