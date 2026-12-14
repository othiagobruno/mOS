#!/bin/bash
# Teste de host de userland/libsystem/libc_wstdio.c contra a libc do macOS. Uso: tools/wstdio_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/wstdio-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "wstdio_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
R=""
for n in fputwc getwc ungetwc fputws; do R="$R -D$n=mos_$n"; done
# mbrtowc/wcrtomb: os do multibyte.c do mOS (prefixo mosmb_); fgetc/ungetc/fputc/fwrite: os do host
M=""
for n in mblen mblen_l mbrlen mbrlen_l mbrtowc mbrtowc_l mbsinit mbtowc mbtowc_l wcrtomb wcrtomb_l wctomb wctomb_l; do
    M="$M -D$n=mosmb_$n"
done
clang -O1 -w -ffreestanding -fno-builtin $R $M -I "$ROOT/userland/libsystem/kshim" -I "$ROOT/userland/libsystem" \
    -c "$ROOT/userland/libsystem/libc_wstdio.c" -o "$OUT/libc_wstdio.o"
clang -O1 -w -ffreestanding -fno-builtin $M -I "$ROOT/userland/libsystem/kshim" -I "$ROOT/userland/libsystem" \
    -c "$ROOT/userland/libsystem/multibyte.c" -o "$OUT/multibyte_mos.o"
clang -O1 -w -o "$OUT/wstdio_hosttest" "$ROOT/tools/wstdio_hosttest.c" "$OUT/libc_wstdio.o" "$OUT/multibyte_mos.o"
"$OUT/wstdio_hosttest"
