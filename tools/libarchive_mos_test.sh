#!/bin/bash
# Teste de host de userland/libsystem/libarchive_mos.c. Uso: tools/libarchive_mos_test.sh [dir]
# Linux: objeto ELF x86_64 freestanding, símbolos com prefixo mos_ (objcopy), stat/readdir/chflags trocados por shims
# no formato do macOS. macOS: o mesmo com o alvo do host (Mach-O), llvm-objcopy e -dead_strip, e a matriz roda também
# contra o /usr/lib/libarchive.2.dylib. lz4 vem de userland/third_party/lz4; liblzma do host se houver (senão xz/lzma
# são pulados).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/libarchive-mos-test}
# absoluto: o teste faz chdir para extrair e abre os arquivos pelo caminho de OUT (com --out relativo do build falhava)
mkdir -p "$OUT" && OUT=$(cd "$OUT" && pwd)
ZIG=${ZIG:-$(command -v zig)}
# lib/include ao lado do binário (tarball do zig) ou lib/zig/include (Homebrew)
ZD=$(dirname "$(readlink -f "$ZIG")")
INC=
for c in "$ZD/lib/include" "$ZD/../lib/include" "$ZD/../lib/zig/include"; do [ -d "$c" ] && { INC=$c; break; }; done
[ -n "$INC" ] || { echo "libarchive_mos_test: sem lib/include do zig perto de $ZD" >&2; exit 1; }
mkdir -p "$OUT"
EXTRA=()
if [ "$(uname)" = Darwin ]; then
    TGT=$(uname -m | sed 's/arm64/aarch64/')-macos
    NM=$(command -v llvm-nm || echo /opt/homebrew/opt/llvm/bin/llvm-nm)
    OBJCOPY=$(command -v llvm-objcopy || echo /opt/homebrew/opt/llvm/bin/llvm-objcopy)
    PFX=_
    GC=-Wl,-dead_strip
    BREW=$(brew --prefix 2>/dev/null || echo /opt/homebrew)
    EXTRA+=(-L"$BREW/lib")
else
    TGT=x86_64-freestanding-none
    NM=$(command -v llvm-nm || command -v llvm-nm-21 || command -v nm)
    OBJCOPY=objcopy
    PFX=
    GC=-Wl,--gc-sections
fi
"$ZIG" cc -target "$TGT" -O1 -g0 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib -fpie -w \
    -ffunction-sections -fdata-sections -I"$ROOT/userland/libsystem/kshim" -isystem "$INC" \
    -c "$ROOT/userland/libsystem/libarchive_mos.c" -o "$OUT/libarchive_mos.o"
"$NM" --defined-only -g "$OUT/libarchive_mos.o" | awk -v p="$PFX" '{s=$NF; print s" "p"mos_"substr(s, length(p)+1)}' > "$OUT/redef.txt"
if [ "$(uname)" != Darwin ]; then
    # o objeto lê struct stat e dirent no layout do macOS: no Linux vão para os shims do teste
    printf '%s\n' "stat mos_stat_mac" "lstat mos_lstat_mac" "fstat mos_fstat_mac" "readdir mos_readdir_mac" \
        "lchflags mos_lchflags_mac" "fchflags mos_fchflags_mac" >> "$OUT/redef.txt"
fi
"$OBJCOPY" --redefine-syms="$OUT/redef.txt" "$OUT/libarchive_mos.o" "$OUT/libarchive_mos_mos.o"
CRYPTO=(); [ "$(uname)" = Darwin ] || CRYPTO=(-lcrypto)   # SHA-1/MD5 do xar (os CC_* do teste)
# liblzma do host (xz e lzma); sem ela o teste usa stubs e pula essas combinações
LZMA=(-llzma)
echo 'int main(void){return 0;}' | cc -x c - "${EXTRA[@]}" -llzma -o "$OUT/lzma-probe" 2>/dev/null || LZMA=(-DSEM_LZMA)
Z="$ROOT/userland/third_party/lz4"
cc -O1 -w -ffunction-sections $GC -I"$Z" -o "$OUT/libarchive_mos_test" "$ROOT/tools/libarchive_mos_test.c" \
    "$OUT/libarchive_mos_mos.o" "$Z/lz4.c" "$Z/lz4hc.c" "$Z/lz4frame.c" "$Z/xxhash.c" "${EXTRA[@]}" "${LZMA[@]}" -lm -lz -lbz2 ${CRYPTO[@]+"${CRYPTO[@]}"}
"$OUT/libarchive_mos_test" "$OUT"
