#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
sudo() {
    [[ $* == 'cat /sys/kernel/debug/regulator/supply_map' ]] || return 2
    case "$mode" in
        denied) return 1 ;;
        mapped) printf 'INT3472:01-avdd -> i2c-OVTI02C1:00.%s\n' AVDD avdd ;;
    esac
    echo 'unrelated -> PRIVATE'
}
for mode in mapped empty denied; do
    rc=0
    out=$(set +e; source tools/supply-map.sh) || rc=$?
    [[ $out != *PRIVATE* ]]
    case "$mode" in
        mapped) [[ $rc == 0 && $out == *OVTI02C1:00.AVDD*OVTI02C1:00.avdd* ]] ;;
        empty) [[ $rc == 0 && $out == *'no matching'* ]] ;;
        denied) [[ $rc == 1 && $out == *unavailable* && $out != *'no matching'* ]] ;;
    esac
    echo "PASS $mode"
done
