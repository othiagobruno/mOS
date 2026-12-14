#!/bin/bash
# Teste de host de userland/libsystem/libc_strftime.c (com libc_locale.c) contra a libc do macOS.
# Uso: tools/strftime_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/strftime-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "strftime_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
LS="$ROOT/userland/libsystem"
SRCS="libc_strftime libc_locale multibyte"
F=(-O1 -w -ffreestanding -fno-builtin -I "$LS/kshim" -I "$LS")
for s in $SRCS; do clang "${F[@]}" -c "$LS/$s.c" -o "$OUT/pre-$s.o"; done
R=$(for s in $SRCS; do nm -gU "$OUT/pre-$s.o"; done | awk '{n=substr($3,2); printf " -D%s=mos_%s", n, n}')
O=()
for s in $SRCS; do clang "${F[@]}" $R -c "$LS/$s.c" -o "$OUT/$s.o"; O+=("$OUT/$s.o"); done
# mktime e tzname vêm do host (TZ=UTC no teste)
clang -O1 -w -o "$OUT/strftime_hosttest" "$ROOT/tools/strftime_hosttest.c" "${O[@]}" -Wl,-undefined,dynamic_lookup
"$OUT/strftime_hosttest"
