#!/bin/bash
# Teste de host de userland/libsystem/getopt_bsd.c contra a libc do macOS. Uso: tools/getopt_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/getopt-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "getopt_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
R=""
for n in getopt getopt_long getopt_long_only optarg optind opterr optopt optreset; do R="$R -D$n=mos_$n"; done
# sys.h é o do libSystem (kshim); o resto vem da libc do host na hora do link (fprintf, __stderrp, getprogname...)
clang -O1 -w -ffreestanding $R -I "$ROOT/userland/libsystem/kshim" -I "$ROOT/userland/libsystem" \
    -c "$ROOT/userland/libsystem/getopt_bsd.c" -o "$OUT/getopt_bsd.o"
clang -O1 -o "$OUT/getopt_hosttest" "$ROOT/tools/getopt_hosttest.c" "$OUT/getopt_bsd.o"
"$OUT/getopt_hosttest"
