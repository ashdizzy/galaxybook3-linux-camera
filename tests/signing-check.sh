#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mokutil() { echo 'SecureBoot enabled'; }
sudo() {
    case "$1" in
        -v) return 0 ;;
        test) [[ $2 == -s && $mode != absent ]] ;;
        mokutil)
            [[ $2 == --test-key ]] || return 1
            echo "REDACT_ME $mode"
            [[ $mode == 'is already enrolled' ]] ;;
    esac
}
check() {
    local mode=$1 output
    output=$(set +e; source tools/signing-check.sh)
    [[ $output == *"$2"* && $output != *REDACT_ME* ]]
    echo "PASS $mode"
}
check 'is already enrolled' 'Certificate enrolled'
check 'is not enrolled' 'Certificate not enrolled'
check 'unexpected output' 'enrollment unknown'
check absent 'Certificate missing'
