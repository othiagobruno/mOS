#!/bin/bash
# Teste de host de userland/libsystem/int128_fp.c. Uso: tools/int128_fp_hosttest.sh [dir]
# Linux x86_64: cc direto. macOS: clang -arch x86_64 e roda pelo Rosetta (o long double do teste é o x87).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/int128-fp-hosttest}
mkdir -p "$OUT"
R=""
for n in fixdfti fixsfti fixxfti fixunsdfti fixunssfti fixunsxfti floattisf floatuntisf floattixf; do R="$R -D__$n=mos_$n"; done
case "$(uname -s)" in
Darwin) CC=(clang -arch x86_64); RUN=(arch -x86_64) ;;
*) CC=(${CC:-cc}); RUN=() ;;
esac
"${CC[@]}" -O1 -w -fno-builtin $R -c "$ROOT/userland/libsystem/int128_fp.c" -o "$OUT/int128_fp.o"
"${CC[@]}" -O1 -o "$OUT/int128_fp_hosttest" "$ROOT/tools/int128_fp_hosttest.c" "$OUT/int128_fp.o"
"${RUN[@]}" "$OUT/int128_fp_hosttest"
