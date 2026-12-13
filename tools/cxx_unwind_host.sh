#!/bin/sh
# Casos de exceção no host, em -O0 -O1 -O2. x86_64. Não usa QEMU.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
CC=${CC:-clang}
SRC="$ROOT/userland/libsystem/cxx_unwind.c"
TMP=${TMPDIR:-/tmp}/cxx-unwind-host
mkdir -p "$TMP"
if [ "$(uname -s)" = Darwin ]; then
    # macOS: só o _Unwind_Backtrace e o _Unwind_Find_FDE (cxx_unwind_bt.c), em x86_64 pelo Rosetta, com o
    # _dyld_find_unwind_sections do dyld de verdade. -no_compact_unwind deixa o DWARF no __eh_frame. Os casos de
    # throw (cxx_unwind_host.cpp) e o compact (elf.h, seções ELF) só rodam no Linux.
    for O in 0 1 2; do
        clang -arch x86_64 -O"$O" -fno-exceptions -c "$SRC" -o "$TMP/uw.o"
        clang -arch x86_64 -O"$O" "$TMP/uw.o" "$ROOT/tools/cxx_unwind_bt.c" -Wl,-undefined,dynamic_lookup \
            -Wl,-no_compact_unwind -o "$TMP/bt" 2>/dev/null
        arch -x86_64 "$TMP/bt"
    done
    echo "cxx_unwind_host (macOS, só backtrace/Find_FDE): -O0 -O1 -O2 ok"
    exit 0
fi
"$CC" -c "$ROOT/tools/cxx_unwind_ti.c" -o "$TMP/ti.o"
for O in 0 1 2; do
    "$CC" -O"$O" -fno-exceptions -c "$SRC" -o "$TMP/uw.o"
    "$CC"++ -O"$O" -fexceptions -fcxx-exceptions -fomit-frame-pointer \
        "$TMP/uw.o" "$TMP/ti.o" "$ROOT/tools/cxx_unwind_host.cpp" -nostdlib++ -o "$TMP/host" -lc
    "$TMP/host"
    "$CC" -O"$O" "$TMP/uw.o" "$ROOT/tools/cxx_unwind_bt.c" -o "$TMP/bt"
    "$TMP/bt"
    "$CC" -O"$O" -fomit-frame-pointer "$TMP/uw.o" "$ROOT/tools/cxx_unwind_compact_host.c" "$ROOT/tools/cxx_unwind_frames.S" -o "$TMP/compact"
    "$TMP/compact"
done
echo "cxx_unwind_host: -O0 -O1 -O2 ok"
