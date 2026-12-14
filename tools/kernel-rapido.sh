#!/bin/bash
# mOS — recompila só o kernel (build/BOOTX64.EFI, com o libSystem embutido de kernel/compat/libsystem_blob.S) e o põe
# em build/esp/EFI/BOOT, com as flags do tools/build.sh. Para iterar no kernel sem o build inteiro; não refaz a
# build/mOS.img (o tools/abrir-app-vm.sh monta a dele a partir do build/esp). Uso: tools/kernel-rapido.sh
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
ZIG=${MOS_ZIG:-$ROOT/build/zig-mac/zig}
[ -x "$ZIG" ] || ZIG=$(command -v zig)
mapfile -t KSRC < <(find "$ROOT/kernel" -type f \( -name '*.c' -o -name '*.S' \) | sort)
"$ZIG" cc -target x86_64-uefi-msvc -O2 -g0 -ffreestanding -fno-stack-protector -fno-stack-check -mno-stack-arg-probe \
    -mno-red-zone -fshort-wchar -fno-sanitize=all -fno-strict-aliasing -nostdlib -I"$ROOT/kernel/include" -I"$ROOT" -std=gnu11 \
    -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-sign-compare \
    -Wno-missing-field-initializers -Wno-unused-command-line-argument \
    "${KSRC[@]}" -o "$ROOT/build/BOOTX64.EFI"
mkdir -p "$ROOT/build/esp/EFI/BOOT"
cp -f "$ROOT/build/BOOTX64.EFI" "$ROOT/build/esp/EFI/BOOT/BOOTX64.EFI"
echo "kernel-rapido: build/esp/EFI/BOOT/BOOTX64.EFI ($(stat -c %s "$ROOT/build/BOOTX64.EFI" 2>/dev/null || stat -f %z "$ROOT/build/BOOTX64.EFI") bytes)"
