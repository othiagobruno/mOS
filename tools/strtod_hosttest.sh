#!/bin/bash
# Teste de host de userland/libsystem/strtod_musl.c contra a libc do macOS, em x86_64 (Rosetta, long double de
# 80 bits) e na arquitetura nativa. Uso: tools/strtod_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/strtod-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "strtod_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
R=""
for n in strtof strtod strtold atof wcstof wcstod wcstold; do R="$R -D$n=mos_$n"; done
ARCHS="${MOS_HT_ARCHS:-$(uname -m)}"   # MOS_HT_ARCHS="x86_64 arm64" escolhe as arquiteturas
if [ -z "${MOS_HT_ARCHS:-}" ] && [ "$ARCHS" = arm64 ] && arch -x86_64 /usr/bin/true 2>/dev/null; then ARCHS="x86_64 arm64"; fi
for A in $ARCHS; do
    clang -arch "$A" -O2 -w -ffreestanding $R -I "$ROOT/userland/libsystem" \
        -c "$ROOT/userland/libsystem/strtod_musl.c" -o "$OUT/strtod_musl-$A.o"
    clang -arch "$A" -O2 -o "$OUT/strtod_hosttest-$A" "$ROOT/tools/strtod_hosttest.c" "$OUT/strtod_musl-$A.o"
    arch -"$A" "$OUT/strtod_hosttest-$A"
done
