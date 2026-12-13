#!/bin/bash
# Teste de host de userland/libsystem/macho_swap.c contra o libmacho do macOS. Uso: tools/macho_swap_hosttest.sh [dir]
# Só no macOS (as funções de referência são as do sistema); em outro host avisa e sai com 0.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/macho-swap-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "macho_swap_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
SRC="$ROOT/userland/libsystem/macho_swap.c"
clang -O1 -w -c "$SRC" -o "$OUT/pre.o"
R=$(nm -gU "$OUT/pre.o" | awk '$2=="T"{n=substr($3,2); printf " -D%s=mos_%s", n, n}')
clang -O1 -w $R -c "$SRC" -o "$OUT/macho_swap.o"
clang -O1 -o "$OUT/macho_swap_hosttest" "$ROOT/tools/macho_swap_hosttest.c" "$OUT/macho_swap.o" -framework Foundation
"$OUT/macho_swap_hosttest"
