#!/bin/bash
# Exercise the actual probe functions against a small host-side call mock.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
sed -n '/^#define GB3_CHIP_ID/,/^\/\* Deliberately omit/p' driver/gb3_ov02c10.c > "$tmp/probe.inc"
gcc -std=gnu11 -Wall -Wextra -Werror -I"$tmp" tests/probe-paths.c -o "$tmp/probe"
"$tmp/probe"
