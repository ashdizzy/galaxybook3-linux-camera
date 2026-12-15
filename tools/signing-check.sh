#!/bin/bash
# Read-only Secure Boot inventory. Do not copy or print any key material.
set -u
export LC_ALL=C
kernel=$(uname -r)
echo "960QFG signing check: $kernel"
if [[ -x /lib/modules/$kernel/build/scripts/sign-file ]]; then
    echo 'sign-file available'
else
    echo 'sign-file unavailable'
fi
for tool in mokutil sudo; do
    if ! command -v "$tool" >/dev/null; then
        echo "$tool missing"
        exit 1
    fi
done
mokutil --sb-state || echo 'Secure Boot state unavailable'
if ! sudo -v; then
    echo 'Key checks skipped: sudo unavailable'
    exit 1
fi

check_pair() {
    local label=$1 cert=$2 key=$3 result
    echo "[$label]"
    if sudo test -s "$key"; then
        echo 'Private key file present'
    else
        echo 'Private key file missing, empty or inaccessible'
    fi
    if ! sudo test -s "$cert"; then
        echo 'Certificate missing, empty or inaccessible'
        return
    fi
    result=$(sudo mokutil --test-key "$cert" 2>&1)
    case "$result" in
        *"is not enrolled"*) echo 'Certificate not enrolled' ;;
        *"is already enrolled"*|*"is enrolled"*) echo 'Certificate enrolled' ;;
        *) echo 'Certificate present, enrollment unknown' ;;
    esac
}
check_pair Ubuntu /var/lib/shim-signed/mok/MOK.der /var/lib/shim-signed/mok/MOK.priv
check_pair DKMS /var/lib/dkms/mok.pub /var/lib/dkms/mok.key
