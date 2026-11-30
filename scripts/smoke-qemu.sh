#!/usr/bin/env sh
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR="$ROOT_DIR/build"
ESP_IMG="$BUILD_DIR/esp.img"
SERIAL_LOG="$BUILD_DIR/qemu-serial.log"
QEMU_BIN=${QEMU:-qemu-system-x86_64}

if [ ! -f "$BUILD_DIR/BOOTX64.EFI" ] || [ ! -f "$BUILD_DIR/kernel.elf" ]; then
    echo "error: run make FANSTIK_ENABLE_SCHED_SELFTEST=1 all first" >&2
    exit 1
fi
if ! command -v "$QEMU_BIN" >/dev/null 2>&1; then
    echo "error: qemu-system-x86_64 not found" >&2
    exit 1
fi

find_first_file() {
    for candidate in "$@"; do
        if [ -n "$candidate" ] && [ -f "$candidate" ]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

if [ -z "${OVMF_CODE:-}" ]; then
    OVMF_CODE=$(find_first_file \
        /usr/share/OVMF/OVMF_CODE_4M.fd \
        /usr/share/OVMF/OVMF_CODE.fd \
        /usr/share/edk2/x64/OVMF_CODE.4m.fd \
        /usr/share/edk2/x64/OVMF_CODE.fd \
        /usr/share/qemu/OVMF_CODE.fd || true)
fi
if [ -z "${OVMF_VARS:-}" ]; then
    OVMF_VARS=$(find_first_file \
        /usr/share/OVMF/OVMF_VARS_4M.fd \
        /usr/share/OVMF/OVMF_VARS.fd \
        /usr/share/edk2/x64/OVMF_VARS.4m.fd \
        /usr/share/edk2/x64/OVMF_VARS.fd \
        /usr/share/qemu/OVMF_VARS.fd || true)
fi

if [ -z "${OVMF_CODE:-}" ] || [ ! -f "$OVMF_CODE" ]; then
    echo "error: set OVMF_CODE to an OVMF firmware code image" >&2
    exit 1
fi
if [ -z "${OVMF_VARS:-}" ] || [ ! -f "$OVMF_VARS" ]; then
    echo "error: set OVMF_VARS to an OVMF variable-store template" >&2
    exit 1
fi

python3 "$ROOT_DIR/scripts/make_esp.py" "$ESP_IMG" \
    "$BUILD_DIR/BOOTX64.EFI" "$BUILD_DIR/kernel.elf"
cp "$OVMF_VARS" "$BUILD_DIR/OVMF_VARS_SMOKE.fd"
rm -f "$SERIAL_LOG"

set +e
timeout 30s "$QEMU_BIN" \
    -machine q35 -cpu max -m 256M \
    -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
    -drive if=pflash,format=raw,file="$BUILD_DIR/OVMF_VARS_SMOKE.fd" \
    -drive format=raw,file="$ESP_IMG" \
    -serial "file:$SERIAL_LOG" -display none -monitor none -net none \
    -no-reboot
qemu_status=$?
set -e

if [ "$qemu_status" -ne 0 ] && [ "$qemu_status" -ne 124 ]; then
    echo "error: QEMU exited with status $qemu_status" >&2
    cat "$SERIAL_LOG" 2>/dev/null || true
    exit 1
fi

for expected in \
    "Fanstik-OS kernel entry reached." \
    "Boot information validated." \
    "PMM initialized." \
    "VMM initialized." \
    "[sched-test] timer preemption test armed." \
    "[sched-test] timer worker started." \
    "[sched-test] peer ran after timer preemption." \
    "[sched-test] timer-preempted worker resumed."
do
    if ! grep -Fq "$expected" "$SERIAL_LOG"; then
        echo "error: expected serial output not found: $expected" >&2
        cat "$SERIAL_LOG" 2>/dev/null || true
        exit 1
    fi
done

echo "QEMU UEFI/kernel/scheduler smoke test: passed"
cat "$SERIAL_LOG"
