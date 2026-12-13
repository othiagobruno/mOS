#!/bin/bash
# Teste de host do analisador de AttributedString(markdown:) do overlay (userland/sdk/swift-objc/Foundation/Markdown.swift)
# contra o próprio Foundation do macOS: compila só o analisador (_MOSMarkdown/_MOSInline), que usa os mesmos tipos
# públicos (AttributedString, PresentationIntent, InlinePresentationIntent...), e compara run a run com o
# AttributedString(markdown:) da Apple nos casos de tools/markdown_hosttest.swift.
#   bash tools/markdown_hosttest.sh <dir-de-saída>
# Só no macOS (o oráculo é o Foundation do sistema); no Linux sai com aviso.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-${TMPDIR:-/tmp}/markdown-hosttest}"
if [ "$(uname -s)" != "Darwin" ]; then
    echo "markdown_hosttest: só no macOS (o oráculo é o Foundation do sistema); pulado"
    exit 0
fi
mkdir -p "$OUT"
{ echo "import Foundation"; sed -n '/^\/\/ MARK: - analisador/,$p' "$ROOT/userland/sdk/swift-objc/Foundation/Markdown.swift"; } \
    > "$OUT/parser.swift"
cp "$ROOT/tools/markdown_hosttest.swift" "$OUT/main.swift"   # código no topo só vale em main.swift
xcrun swiftc -O -suppress-warnings "$OUT/parser.swift" "$OUT/main.swift" -o "$OUT/markdown_hosttest"
"$OUT/markdown_hosttest" | tee "$OUT/resultado.txt"
grep -q " 0 diferentes" "$OUT/resultado.txt"
