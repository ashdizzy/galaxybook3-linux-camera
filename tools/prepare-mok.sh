#!/bin/bash
# Run interactively as the desktop user. Never redirect password prompts.
set -euo pipefail
export LC_ALL=C
stop() { echo "STOP: $*" >&2; exit 1; }
for cmd in sudo mokutil openssl update-secureboot-policy; do
    command -v "$cmd" >/dev/null || stop "$cmd unavailable"
done
dir=/var/lib/shim-signed/mok
cert=$dir/MOK.der
key=$dir/MOK.priv
sudo -v || stop 'sudo unavailable'
pending=$(sudo mokutil --list-new) || stop 'Cannot check pending enrollment'
[[ -z $pending || $pending == 'MokNew is empty' ]] || stop 'Review pending enrollment first'
sudo test ! -e "$cert" && sudo test ! -L "$cert" &&
    sudo test ! -e "$key" && sudo test ! -L "$key" ||
    stop 'Ubuntu key files already exist or cannot be checked'
echo 'Create a local Ubuntu module signing key. Keep the private key on this PC.'
read -r -p 'Type CREATE to generate the key: ' answer
[[ $answer == CREATE ]] || stop 'Cancelled'
sudo update-secureboot-policy --new-key || stop 'Key generation failed'
sudo test -s "$cert" && sudo test -s "$key" || stop 'Incomplete Ubuntu key pair'
sudo openssl x509 -inform DER -in "$cert" -noout -fingerprint -sha1
sudo openssl x509 -inform DER -in "$cert" -noout -fingerprint -sha256
echo 'Save these fingerprints locally for comparison in MokManager.'
echo 'Enrollment lets this key authorize kernel modules beyond this project.'
read -r -p 'Type ENROLL to request enrollment at next boot: ' answer
[[ $answer == ENROLL ]] || stop 'Key created locally. No import requested by this script.'
sudo mokutil --import "$cert" || stop 'Import request failed'
echo 'Request submitted. At reboot verify the fingerprint before confirming Enroll MOK.'
