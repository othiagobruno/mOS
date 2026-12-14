#!/usr/bin/env bash
# mOS — build rápido: recompila só o kernel (~5 s) sobre uma ESP já pronta e monta a imagem de teste do harness.
# O build completo (tools/build-mac.sh, ~20 min) recompila o runtime Swift inteiro duas vezes; quem mexeu só no
# kernel (kernel/**) não precisa dele.
#   tools/build-rapido.sh [--out build/frentes/<frente>] [--base build] [--sem-imagem]
# --base: pasta de um build completo já feito (padrão: o próprio --out se ele tem esp/, senão build/) (a ESP dele vira um clone APFS em <out>/esp, instantâneo e sem ocupar
# espaço); --sem-imagem: não roda o mosctl preparar. Depois: tools/mosctl.py snapshot e boot --nome <frente>.
# Mudou o libSystem, um framework, o Swift ou um programa de userland? Aí é o build completo.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=$ROOT/build/frentes/rapido
BASE=
IMAGEM=1
while [ $# -gt 0 ]; do
    case "$1" in
        --out) OUT=$2; shift 2 ;;
        --base) BASE=$2; shift 2 ;;
        --sem-imagem) IMAGEM=0; shift ;;
        *) echo "uso: tools/build-rapido.sh [--out DIR] [--base DIR] [--sem-imagem]" >&2; exit 2 ;;
    esac
done
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
# sem --base: a ESP da própria frente, se ela já tem uma (build completo com --out); senão a do build/ comum
if [ -z "$BASE" ]; then if [ -d "$OUT/esp/mOS" ]; then BASE=$OUT; else BASE=$ROOT/build; fi; fi
BASE=$(cd "$BASE" && pwd)
ZIG=${MOS_ZIG:-$(command -v zig || true)}
[ -n "$ZIG" ] || { echo "build-rapido: sem zig (MOS_ZIG ou PATH)" >&2; exit 1; }
[ -d "$BASE/esp/mOS" ] || { echo "build-rapido: $BASE/esp não existe; rode um build completo uma vez" >&2; exit 1; }

t0=$(date +%s)
# a ESP: clone da base (cp -c no APFS: cópia por referência, instantânea); refeito quando a base é mais nova
if [ "$BASE" != "$OUT" ] && { [ ! -d "$OUT/esp/mOS" ] || [ "$BASE/esp/mOS" -nt "$OUT/.esp-base" ]; }; then
    rm -rf "$OUT/esp"
    if [ "$(uname -s)" = Darwin ]; then /bin/cp -c -R "$BASE/esp" "$OUT/esp"; else cp -a --reflink=auto "$BASE/esp" "$OUT/esp"; fi
    touch "$OUT/.esp-base"
fi
[ -x "$OUT/mkimg" ] || cc -O2 "$ROOT/tools/mkimg.c" -o "$OUT/mkimg"

echo "==> kernel"
KSRC=()
while IFS= read -r f; do KSRC+=("$f"); done < <(find "$ROOT/kernel" -type f \( -name '*.c' -o -name '*.S' \) | sort)
# mesmas opções do tools/build.sh (seção "kernel")
"$ZIG" cc -target x86_64-uefi-msvc -O2 -g0 -ffreestanding -fno-stack-protector -fno-stack-check -mno-stack-arg-probe \
    -mno-red-zone -fshort-wchar -fno-sanitize=all -fno-strict-aliasing -nostdlib -I"$ROOT/kernel/include" -I"$ROOT" -std=gnu11 \
    -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-sign-compare \
    -Wno-missing-field-initializers -Wno-unused-command-line-argument \
    "${KSRC[@]}" -o "$OUT/BOOTX64.EFI"
cp "$OUT/BOOTX64.EFI" "$OUT/esp/EFI/BOOT/BOOTX64.EFI"
echo "kernel: $(( $(date +%s) - t0 )) s"

if [ "$IMAGEM" = 1 ]; then
    # a imagem é do nome (frente): MOS_HARNESS_NOME, ou o nome da pasta do --out; o boot usa o mesmo nome
    NOME=${MOS_HARNESS_NOME:-$(basename "$OUT")}
    python3 "$ROOT/tools/mosctl.py" --nome "$NOME" preparar --out "$OUT"
    echo "build-rapido: agora tools/mosctl.py --nome $NOME snapshot (uma vez por kernel novo) e --nome $NOME boot"
fi
echo "build-rapido: pronto em $(( $(date +%s) - t0 )) s ($OUT)"
