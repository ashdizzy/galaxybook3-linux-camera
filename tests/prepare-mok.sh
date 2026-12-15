#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
mock=$(mktemp -d)
trap 'rm -rf -- "$mock"' EXIT
cat > "$mock/sudo" <<'EOF'
#!/bin/bash
case "$*" in
    -v) ;;
    'mokutil --list-new') echo "$PENDING" ;;
    'test !'*) [[ $EXISTS == no ]] ;;
    'test -s'*) ;;
    'update-secureboot-policy --new-key') echo GENERATED ;;
    'openssl x509 '*) echo FINGERPRINT ;;
    'mokutil --import /var/lib/shim-signed/mok/MOK.der') echo IMPORTED ;;
    *) exit 2 ;;
esac
EOF
chmod +x "$mock/sudo"
for cmd in mokutil openssl update-secureboot-policy; do ln -s sudo "$mock/$cmd"; done
check() {
    local result status=0
    result=$(PATH="$mock" PENDING="$1" EXISTS="$2" /bin/bash tools/prepare-mok.sh <<< "$3" 2>&1) || status=$?
    [[ $status == "$4" && $result == *"$5"* && $result != *"$6"* ]]
    echo "PASS $5"
}
check pending no CREATE 1 'Review pending' GENERATED
check '' yes CREATE 1 'already exist' GENERATED
check '' no NO 1 'Cancelled' GENERATED
check '' no $'CREATE\nNO' 1 GENERATED IMPORTED
check 'MokNew is empty' no $'CREATE\nENROLL' 0 IMPORTED STOP
