#!/bin/bash
# Teste de host da API nativa do libedit do mOS (userland/libsystem/libedit_mos.c). Uso:
#   tools/libedit_hosttest.sh [dir]             compila com MOS_HOST_TEST e compara com tools/libedit_hosttest.esperado
#   tools/libedit_hosttest.sh --oraculo [dir]   (só macOS) roda o mesmo programa contra o /usr/lib/libedit.3.dylib,
#                                               compara com o mOS e regrava o .esperado
# Darwin e Linux: o arquivo do mOS entra compilado para o host com a libc dele (o .c tem o ramo MOS_HOST_TEST).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ORACULO=0
[ "${1:-}" = --oraculo ] && { ORACULO=1; shift; }
OUT=${1:-$ROOT/build/libedit-hosttest}
mkdir -p "$OUT"
# clang primeiro: é o compilador do libSystem de verdade (zig cc). Com o gcc 15 do Ubuntu 26.04 os el_get de
# signal/editmode/fp/prompt saíam sem escrever o valor (v=-5); com o clang 21 o mesmo fonte dá as 223 linhas do macOS
CC=${CC:-$(command -v clang || echo cc)}
command -v "$CC" >/dev/null || CC=gcc
ESP="$ROOT/tools/libedit_hosttest.esperado"
"$CC" -std=gnu11 -O1 -w -DMOS_HOST_TEST "$ROOT/tools/libedit_hosttest.c" "$ROOT/userland/libsystem/libedit_mos.c" \
    -o "$OUT/libedit_mos"
rm -rf "$OUT/d" && mkdir -p "$OUT/d"
"$OUT/libedit_mos" "$OUT/d" > "$OUT/mos.txt"
if [ $ORACULO = 1 ]; then
    [ "$(uname -s)" = Darwin ] || { echo "libedit_hosttest: o oráculo só existe no macOS" >&2; exit 1; }
    "$CC" -w "$ROOT/tools/libedit_hosttest.c" -ledit -o "$OUT/libedit_macos"
    rm -rf "$OUT/d" && mkdir -p "$OUT/d"
    "$OUT/libedit_macos" "$OUT/d" > "$OUT/macos.txt"
    diff -u "$OUT/macos.txt" "$OUT/mos.txt" || { echo "libedit_hosttest: o mOS difere do libedit do macOS" >&2; exit 1; }
    cp "$OUT/macos.txt" "$ESP"
fi
diff -u "$ESP" "$OUT/mos.txt" || { echo "libedit_hosttest: saída diferente de $ESP" >&2; exit 1; }
echo "libedit_hosttest: $(wc -l < "$ESP" | tr -d ' ') linhas iguais ao libedit do macOS"
