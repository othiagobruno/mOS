#!/usr/bin/env bash
# Teste de host do CoreData.framework do mOS contra o Core Data do macOS (o oráculo).
# Liga tools/coredata_dylib_hosttest.m duas vezes, com -framework CoreData e com os .m de userland/frameworks/CoreData
# + a loja SQLite do libSystem, e compara as saídas. Só roda no macOS (precisa do Core Data de verdade).
# Uso: bash tools/coredata_dylib_hosttest.sh [pasta de saída]
set -euo pipefail
ROOT="${MOS_RAIZ:-$(cd "$(dirname "$0")/.." && pwd)}"
OUT="${1:-$(mktemp -d)}"
if [ "$(uname -s)" != Darwin ]; then
    echo "coredata_dylib_hosttest: pulado (precisa do Core Data do macOS)"
    exit 0
fi
mkdir -p "$OUT/oraculo" "$OUT/mos"
CC="${CC:-clang}"
FW="$ROOT/userland/frameworks/CoreData"
FLAGS=(-fno-objc-arc -O1 -Wno-objc-root-class -Wno-atomic-property-with-user-defined-accessor -Wno-deprecated-declarations)
"$CC" "${FLAGS[@]}" "$ROOT/tools/coredata_dylib_hosttest.m" -framework Foundation -framework CoreData -o "$OUT/oraculo/t"
objs=()
for f in "$FW"/*.m; do
    o="$OUT/mos/$(basename "$f" .m).o"
    "$CC" "${FLAGS[@]}" -c -x objective-c "$f" -o "$o"
    objs+=("$o")
done
"$CC" -O1 -w -c "$ROOT/tools/coredata_dylib_glue.c" -o "$OUT/mos/glue.o"
"$CC" -O1 -w -DCD_HOST -c "$ROOT/userland/libsystem/sqlite3_mos.c" -o "$OUT/mos/sqlite.o"
"$CC" "${FLAGS[@]}" "$ROOT/tools/coredata_dylib_hosttest.m" "${objs[@]}" "$OUT/mos/glue.o" "$OUT/mos/sqlite.o" \
    -framework Foundation -o "$OUT/mos/t"
mkdir -p "$OUT/oraculo/dados" "$OUT/mos/dados"
"$OUT/oraculo/t" "$OUT/oraculo/dados" 2>"$OUT/oraculo/stderr.txt" >"$OUT/oraculo.txt"
"$OUT/mos/t" "$OUT/mos/dados" 2>"$OUT/mos/stderr.txt" >"$OUT/mos.txt"
if ! grep -q "^imagem: .*/mos/t$" "$OUT/mos/stderr.txt"; then
    echo "coredata_dylib_hosttest: FALHA, o binário do mOS usou o Core Data do sistema"; grep '^imagem' "$OUT/mos/stderr.txt" || true
    exit 1
fi
n=$(wc -l <"$OUT/oraculo.txt" | tr -d ' ')
if diff -u "$OUT/oraculo.txt" "$OUT/mos.txt" >"$OUT/diff.txt"; then
    echo "coredata_dylib_hosttest: $n linhas iguais ao Core Data do macOS"
else
    falhas=$(grep -c '^+[^+]' "$OUT/diff.txt" || true)
    echo "coredata_dylib_hosttest: FALHA, $falhas de $n linhas diferem do Core Data do macOS ($OUT/diff.txt)"
    cat "$OUT/diff.txt"
    exit 1
fi
