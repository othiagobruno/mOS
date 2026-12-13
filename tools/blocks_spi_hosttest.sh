#!/bin/bash
# Teste de host de userland/libsystem/blocks_spi.c contra o libclosure do macOS. Uso: tools/blocks_spi_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/blocks-spi-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "blocks_spi_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
SRC="$ROOT/userland/libsystem/blocks_spi.c"
R=""
for n in _Block_signature _Block_has_signature Block_size _Block_layout _Block_extended_layout _Block_use_stret \
         _Block_isDeallocating _Block_tryRetain _NSConcreteAutoBlock _NSConcreteFinalizingBlock _NSConcreteWeakBlockVariable; do
    R="$R -D$n=mos_$n"
done
clang -O1 -w $R -c "$SRC" -o "$OUT/blocks_spi.o"
clang -O1 -fblocks -o "$OUT/blocks_spi_hosttest" "$ROOT/tools/blocks_spi_hosttest.c" "$OUT/blocks_spi.o"
"$OUT/blocks_spi_hosttest"
