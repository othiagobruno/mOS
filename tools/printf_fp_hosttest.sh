#!/bin/bash
# Teste de host do %f/%e/%g/%a do stdio.c do libSystem contra o snprintf do macOS, em x86_64 (Rosetta, long double
# de 80 bits) e na arquitetura nativa. Uso: tools/printf_fp_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/printf-fp-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "printf_fp_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
SRC="$ROOT/userland/libsystem/stdio.c"
ARCHS="${MOS_HT_ARCHS:-$(uname -m)}"   # MOS_HT_ARCHS="x86_64 arm64" escolhe as arquiteturas
if [ -z "${MOS_HT_ARCHS:-}" ] && [ "$ARCHS" = arm64 ] && arch -x86_64 /usr/bin/true 2>/dev/null; then ARCHS="x86_64 arm64"; fi
for A in $ARCHS; do
    F=(-arch "$A" -O1 -w -ffreestanding -fno-builtin -I "$ROOT/userland/libsystem")
    clang "${F[@]}" -c "$SRC" -o "$OUT/pre-$A.o"
    # todo símbolo que o stdio.c define vira mos_*: o resto (strlen, frexpl, write...) vem da libc do host
    R=$(nm -gU "$OUT/pre-$A.o" | awk '{n=substr($3,2); printf " -D%s=mos_%s", n, n}')
    clang "${F[@]}" $R -c "$SRC" -o "$OUT/stdio-$A.o"
    clang -arch "$A" -O1 -o "$OUT/printf_fp_hosttest-$A" "$ROOT/tools/printf_fp_hosttest.c" "$OUT/stdio-$A.o" \
        -Wl,-undefined,dynamic_lookup
    arch -"$A" "$OUT/printf_fp_hosttest-$A"
done
