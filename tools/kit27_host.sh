#!/usr/bin/env bash
# Controles do mOS nas posições das seções de exemplo do kit macOS 27 (Figma), para comparar com as capturas.
#   ZIG=zig bash tools/kit27_host.sh <dir-de-saída>
# Gera <dir>/glifos.png e <dir>/controles.png. O gfx.c usa SSE: no Mac arm64 compila
# para x86_64-macos e roda pelo Rosetta; no Linux x86_64 compila para o próprio host.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:?uso: glifos_host.sh <dir>}"
ZIG="${ZIG:-${MOS_ZIG:-zig}}"
mkdir -p "$OUT"
case "$(uname -s)-$(uname -m)" in
    Darwin-*) TGT="-target x86_64-macos"; SYM="_" ; SEC="__TEXT,__const" ;;
    Linux-x86_64) TGT=""; SYM=""; SEC=".rodata" ;;
    *) echo "glifos_host: pulado (host $(uname -s)-$(uname -m))"; exit 0 ;;
esac
cat > "$OUT/fontes.S" <<EOF
    .section $SEC
EOF
for w in regular:Regular medium:Medium semibold:SemiBold bold:Bold; do
    n="${w%%:*}"; f="${w##*:}"
    cat >> "$OUT/fontes.S" <<EOF
    .p2align 4
    .globl ${SYM}font_${n}_ttf, ${SYM}font_${n}_ttf_end
${SYM}font_${n}_ttf:
    .incbin "$ROOT/assets/fonts/Inter-$f.ttf"
${SYM}font_${n}_ttf_end:
EOF
done
CF="-I$ROOT/tools -O2 -ffreestanding -fno-builtin -fshort-wchar -I$ROOT/kernel/include -I$ROOT -std=gnu11 -w"
objs=()
for f in kernel/gfx/gfx.c tools/glifos_host_font.c kernel/ui/glifos.c kernel/ui/icons.c kernel/ui/widgets.c kernel/ui/theme.c; do
    o="$OUT/$(basename "$f" .c).o"
    "$ZIG" cc $TGT $CF -c "$ROOT/$f" -o "$o"
    objs+=("$o")
done
"$ZIG" cc $TGT -c "$OUT/fontes.S" -o "$OUT/fontes.o"
"$ZIG" cc $TGT $CF -c "$ROOT/tools/kit27_host.c" -o "$OUT/kit27_host.o"
"$ZIG" cc $TGT -O2 -w -c "$ROOT/tools/glifos_host_stubs.c" -o "$OUT/stubs.o"
"$ZIG" cc $TGT "$OUT/kit27_host.o" "${objs[@]}" "$OUT/fontes.o" "$OUT/stubs.o" -lm -o "$OUT/kit27_host"
"$OUT/kit27_host" "$OUT"
