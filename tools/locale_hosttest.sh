#!/bin/bash
# Teste de host de userland/libsystem/libc_locale.c contra a libc do macOS. Uso: tools/locale_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/locale-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "locale_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
R=""
for n in setlocale localeconv nl_langinfo newlocale duplocale freelocale uselocale querylocale localeconv_l \
         nl_langinfo_l cx_locale_radix; do R="$R -D$n=mos_$n"; done
clang -O1 -w -ffreestanding -fno-builtin $R -I "$ROOT/userland/libsystem/kshim" -I "$ROOT/userland/libsystem" \
    -c "$ROOT/userland/libsystem/libc_locale.c" -o "$OUT/libc_locale.o"
clang -O1 -w -o "$OUT/locale_hosttest" "$ROOT/tools/locale_hosttest.c" "$OUT/libc_locale.o"
"$OUT/locale_hosttest"
