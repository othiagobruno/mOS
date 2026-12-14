#!/bin/bash
# Teste de host de userland/libsystem/libc_wprintf.c contra a libc do macOS. Uso: tools/wprintf_hosttest.sh [dir]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/wprintf-hosttest}
[ "$(uname -s)" = Darwin ] || { echo "wprintf_hosttest: só no macOS, pulado"; exit 0; }
mkdir -p "$OUT"
R=""
for n in swprintf vswprintf fwprintf vfwprintf wprintf vwprintf; do R="$R -D$n=mos_$n"; done
# sys.h é o do libSystem (kshim); snprintf/mbrtowc/wcrtomb/fwrite/__error vêm da libc do host no link
clang -O1 -w -ffreestanding -fno-builtin $R -I "$ROOT/userland/libsystem/kshim" -I "$ROOT/userland/libsystem" \
    -c "$ROOT/userland/libsystem/libc_wprintf.c" -o "$OUT/libc_wprintf.o"
clang -O1 -w -o "$OUT/wprintf_hosttest" "$ROOT/tools/wprintf_hosttest.c" "$OUT/libc_wprintf.o"
"$OUT/wprintf_hosttest"
# segunda volta com o multibyte.c do mOS no lugar do mbrtowc/wcrtomb do host (o snprintf continua o do host)
M=""
for n in mblen mblen_l mbrlen mbrlen_l mbrtowc mbrtowc_l mbsinit mbtowc mbtowc_l wcrtomb wcrtomb_l wctomb wctomb_l; do
    M="$M -D$n=mosmb_$n"
done
clang -O1 -w -ffreestanding -fno-builtin $R $M -I "$ROOT/userland/libsystem/kshim" -I "$ROOT/userland/libsystem" \
    -c "$ROOT/userland/libsystem/libc_wprintf.c" -o "$OUT/libc_wprintf_mb.o"
clang -O1 -w -ffreestanding -fno-builtin $M -I "$ROOT/userland/libsystem/kshim" -I "$ROOT/userland/libsystem" \
    -c "$ROOT/userland/libsystem/multibyte.c" -o "$OUT/multibyte_mos.o"
clang -O1 -w -o "$OUT/wprintf_hosttest_mb" "$ROOT/tools/wprintf_hosttest.c" "$OUT/libc_wprintf_mb.o" "$OUT/multibyte_mos.o"
"$OUT/wprintf_hosttest_mb"
