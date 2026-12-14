#!/usr/bin/env bash
# Teste de host do CoreData.framework do mOS contra o Core Data do macOS (o oráculo).
# Liga tools/coredata_dylib_hosttest.m duas vezes, com -framework CoreData e com os .m de userland/frameworks/CoreData
# + a loja SQLite do libSystem, e compara as saídas. Depois faz o mesmo com tools/coredata_swift_hosttest.swift: o
# oráculo usa o overlay Swift do SDK e o do mOS usa userland/frameworks/CoreData/CoreData.swift (-D MOS_HOST_TEST)
# sobre os mesmos objetos. Só roda no macOS (precisa do Core Data de verdade).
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
# as lojas de uma rodada anterior na mesma pasta (o --out do build é reaproveitado) não abrem com o modelo novo
rm -rf "$OUT/oraculo/dados" "$OUT/mos/dados"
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

# parte Swift: o overlay do mOS contra o do macOS
if ! command -v swiftc >/dev/null 2>&1; then
    echo "coredata_dylib_hosttest: parte Swift pulada (sem swiftc)"
    exit 0
fi
rm -rf "$OUT/swift/oraculo-dados" "$OUT/swift/mos-dados"
mkdir -p "$OUT/swift/modulo" "$OUT/swift/oraculo-dados" "$OUT/swift/mos-dados"
swiftc -O "$ROOT/tools/coredata_swift_hosttest.swift" -o "$OUT/swift/oraculo" 2>"$OUT/swift/oraculo.log"
swiftc -O -parse-as-library -module-name CoreData -D MOS_HOST_TEST -import-underlying-module -I "$FW/include" \
    -emit-module -emit-module-path "$OUT/swift/modulo/CoreData.swiftmodule" -c "$FW/CoreData.swift" \
    -o "$OUT/swift/overlay.o" 2>"$OUT/swift/overlay.log"
swiftc -O -I "$OUT/swift/modulo" -I "$FW/include" -c "$ROOT/tools/coredata_swift_hosttest.swift" -o "$OUT/swift/t.o" \
    2>"$OUT/swift/t.log"
swiftc "$OUT/swift/t.o" "$OUT/swift/overlay.o" "${objs[@]}" "$OUT/mos/glue.o" "$OUT/mos/sqlite.o" -framework Foundation \
    -o "$OUT/swift/mos" 2>"$OUT/swift/link.log"
"$OUT/swift/oraculo" "$OUT/swift/oraculo-dados" 2>"$OUT/swift/oraculo.err" >"$OUT/swift/oraculo.txt"
"$OUT/swift/mos" "$OUT/swift/mos-dados" 2>"$OUT/swift/mos.err" >"$OUT/swift/mos.txt"
if ! grep -q "^imagem: .*/swift/mos$" "$OUT/swift/mos.err"; then
    echo "coredata_dylib_hosttest: FALHA, o binário Swift do mOS usou o Core Data do sistema"; grep '^imagem' "$OUT/swift/mos.err" || true
    exit 1
fi
n=$(wc -l <"$OUT/swift/oraculo.txt" | tr -d ' ')
if diff -u "$OUT/swift/oraculo.txt" "$OUT/swift/mos.txt" >"$OUT/swift/diff.txt"; then
    echo "coredata_dylib_hosttest: Swift, $n linhas iguais ao Core Data do macOS"
else
    falhas=$(grep -c '^+[^+]' "$OUT/swift/diff.txt" || true)
    echo "coredata_dylib_hosttest: FALHA, Swift, $falhas de $n linhas diferem do Core Data do macOS ($OUT/swift/diff.txt)"
    cat "$OUT/swift/diff.txt"
    exit 1
fi
