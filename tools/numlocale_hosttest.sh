#!/bin/bash
# Teste de host do LC_NUMERIC no printf/strtod/scanf do libSystem (stdio.c, strtod_musl.c, libc_locale.c,
# libc_locale_l.c, libc_wprintf.c) contra a libc do macOS. Uso: tools/numlocale_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/numlocale-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "numlocale_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
LS="$ROOT/userland/libsystem"
SRCS="stdio strtod_musl libc_locale libc_locale_l libc_wprintf multibyte"
ARCHS="${MOS_HT_ARCHS:-$(uname -m)}"   # MOS_HT_ARCHS="x86_64 arm64" escolhe as arquiteturas
for A in $ARCHS; do
    F=(-arch "$A" -O1 -w -ffreestanding -fno-builtin -I "$LS/kshim" -I "$LS")
    for s in $SRCS; do clang "${F[@]}" -c "$LS/$s.c" -o "$OUT/pre-$s-$A.o"; done
    # todo símbolo que esses fontes definem vira mos_*: o resto (strlen, frexpl, write, mbrtowc...) vem do host
    R=$(for s in $SRCS; do nm -gU "$OUT/pre-$s-$A.o"; done | awk '{n=substr($3,2); printf " -D%s=mos_%s", n, n}')
    O=()
    for s in $SRCS; do clang "${F[@]}" $R -c "$LS/$s.c" -o "$OUT/$s-$A.o"; O+=("$OUT/$s-$A.o"); done
    clang -arch "$A" -O1 -w -o "$OUT/numlocale_hosttest-$A" "$ROOT/tools/numlocale_hosttest.c" "${O[@]}" \
        -Wl,-undefined,dynamic_lookup
    arch -"$A" "$OUT/numlocale_hosttest-$A"
done
