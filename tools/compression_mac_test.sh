#!/bin/sh
# Teste de host (só macOS): userland/frameworks/libcompression/compression.c contra o /usr/lib/libcompression.dylib.
# Usa o lz4 e o lzfse vendorizados e a liblzma/brotli do Homebrew (brew install xz brotli).
# Uso: sh tools/compression_mac_test.sh [dir-de-saída]
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/compression-mac-test}
[ "$(uname)" = Darwin ] || { echo "compression_mac_test: só no macOS (pulado)"; exit 0; }
BREW=$(brew --prefix 2>/dev/null || echo /opt/homebrew)
mkdir -p "$OUT"
L="$ROOT/userland/third_party/lzfse"
Z="$ROOT/userland/third_party/lz4"
cc -O1 -g -w -I"$L" -I"$Z" -I"$ROOT/userland/third_party/zlib" -I"$BREW/include" \
    "$ROOT/tools/compression_mac_test.c" "$ROOT/userland/frameworks/libcompression/compression.c" \
    "$Z/lz4.c" "$L"/lzfse_decode.c "$L"/lzfse_decode_base.c "$L"/lzfse_encode.c "$L"/lzfse_encode_base.c \
    "$L"/lzfse_fse.c "$L"/lzvn_decode_base.c "$L"/lzvn_encode_base.c \
    -L"$BREW/lib" -llzma -lbrotlienc -lbrotlidec -o "$OUT/compression_mac_test"
"$OUT/compression_mac_test"
