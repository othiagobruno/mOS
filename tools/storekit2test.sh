#!/bin/bash
# mOS — StoreKit 2 em Swift (userland/frameworks/StoreKit/StoreKit.swift): o overlay e tools/storekit2test.swift viram
# um executável só, contra o Foundation do host. Uso: bash tools/storekit2test.sh [pasta-de-saída].
# Imprime "storekit2: N ok, 0 falha(s)". macOS (Darwin): o swiftc do Xcode. Linux: o swiftc do PATH, se houver
# (o overlay só usa Foundation); sem swiftc, pulado.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$(mktemp -d)}
mkdir -p "$OUT"
if [ "$(uname -s)" = Darwin ]; then SWIFTC=${SWIFTC_HOST:-$(xcrun --find swiftc 2>/dev/null)}; else SWIFTC=${SWIFTC_HOST:-$(command -v swiftc || true)}; fi
[ -n "$SWIFTC" ] && [ -x "$SWIFTC" ] || { echo "storekit2: sem swiftc no host, pulado"; exit 0; }
SDK=()
[ "$(uname -s)" = Darwin ] && SDK=(-sdk "$(xcrun --show-sdk-path --sdk macosx)")
# o módulo não pode se chamar StoreKit aqui: no macOS ele sombrearia o StoreKit do SDK
"$SWIFTC" "${SDK[@]}" -O -module-name SK2Teste -parse-as-library -Xfrontend -disable-availability-checking \
    "$ROOT/userland/frameworks/StoreKit/StoreKit.swift" "$ROOT/tools/storekit2test.swift" \
    -o "$OUT/storekit2test" 2>"$OUT/swiftc.err" || { grep -E 'error' "$OUT/swiftc.err" | head -20; exit 1; }
"$OUT/storekit2test"
