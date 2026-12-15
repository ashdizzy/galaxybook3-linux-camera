#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir "$tmp"/{dev,bin,etc}
echo 'PRETTY_NAME="Fixture"' > "$tmp/etc/os-release"
for util in uname awk grep readlink; do ln -s "$(command -v "$util")" "$tmp/bin/"; done
report() {
    output=$(MEDIA_REPORT_ROOT="$tmp" PATH="$tmp/bin" /bin/bash tools/media-report.sh)
}
expect() {
    [[ $output == *"$1"* ]] || { echo "Missing $1"; exit 1; }
}
report
for util in lspci media-ctl v4l2-ctl cam dmesg; do expect "[missing tool: $util]"; done
expect '[no media devices]'
echo 'PASS missing tools'

cat > "$tmp/bin/mock" <<'EOF'
#!/bin/bash
case ${0##*/} in
    media-ctl) echo "graph $*" ;;
    v4l2-ctl) echo "$* No such device" >&2; exit 1 ;;
    cam) echo "$* Permission denied" >&2; exit 1 ;;
    dmesg)
        if [[ -n ${DENY:-} ]]; then echo 'dmesg: Operation not permitted' >&2; exit 1; fi
        echo 'unrelated firmware failed PRIVATE'
        echo 'ov02c10 probe failed /home/PRIVATE'
        echo 'intel_ipu6 firmware loaded PRIVATE'
        echo 'ov02c10 probe failed -517'
        echo 'intel-ipu6 firmware load failed -2'
        ;;
esac
EOF
chmod +x "$tmp/bin/mock"
for util in media-ctl v4l2-ctl cam dmesg; do ln -s mock "$tmp/bin/$util"; done
report
expect '[no media devices]'
expect '[device absent]'
expect '[permission denied]'
expect '--list-devices No such device'
expect '-l Permission denied'
[[ $output != *'graph -d'* ]]
echo 'PASS device absence and permissions'
expect 'ov02c10 probe failed -517'
expect 'intel-ipu6 firmware load failed -2'
[[ $output != *PRIVATE* ]]
echo 'PASS log filtering'
touch "$tmp/dev/media0" "$tmp/dev/media3"
DENY=1 report
for id in 0 3; do expect "graph -d $tmp/dev/media$id -p"; done
expect '[permission denied: dmesg]'
expect '[kernel log unavailable]'
echo 'PASS multiple graphs and restricted dmesg'
