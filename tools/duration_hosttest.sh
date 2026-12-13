#!/bin/bash
# Teste de host do Duration.UnitsFormatStyle/TimeFormatStyle do overlay (userland/sdk/swift-objc/Foundation/DurationFormat.swift)
# contra o próprio Foundation do macOS: compila o núcleo (_MOSDurFmt) com fdn_fmt_core.c sobre a ICU do host
# (FDN_ICU_HOST) e compara texto a texto nos casos de tools/duration_hosttest.swift.
#   bash tools/duration_hosttest.sh <dir-de-saída>
# Só no macOS (o oráculo é o Foundation do sistema). A ICU vem de ICU_LIB (pasta com libicuuc.so.NN/libicui18n.so.NN,
# o nome que o fdn_icu.c procura; no Mac, links para as .dylib do icu4c do Homebrew).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-${TMPDIR:-/tmp}/duration-hosttest}"
if [ "$(uname -s)" != "Darwin" ]; then
    echo "duration_hosttest: só no macOS (o oráculo é o Foundation do sistema); pulado"
    exit 0
fi
mkdir -p "$OUT"
if [ -z "${ICU_LIB:-}" ]; then
    ICU_LIB="$OUT/icu"; mkdir -p "$ICU_LIB"
    pre="$(brew --prefix icu4c 2>/dev/null || true)"
    uc="$(ls "$pre"/lib/libicuuc.[0-9][0-9].dylib 2>/dev/null | head -1 || true)"
    [ -n "$uc" ] || { echo "duration_hosttest: sem icu4c (brew install icu4c); pulado"; exit 0; }
    v="$(basename "$uc" .dylib)"; v="${v#libicuuc.}"
    ln -sf "$pre/lib/libicuuc.$v.dylib" "$ICU_LIB/libicuuc.so.$v"
    ln -sf "$pre/lib/libicui18n.$v.dylib" "$ICU_LIB/libicui18n.so.$v"
fi
L="$ROOT/userland/libsystem"
for f in fdn_icu fdn_i18n_core fdn_fmt_core; do
    xcrun clang -O1 -w -DFDN_ICU_HOST -I"$L" -c "$L/$f.c" -o "$OUT/$f.o"
done
cat > "$OUT/ponte.h" <<'H'
int fdn_skeleton_format(const char *locale, const char *skeleton, double v, char *out, int cap);
int fdn_list_format(const char *locale, int type, int width, const char *const *items, int n, char *out, int cap);
H
{ echo "import Foundation"; sed -n '/^\/\/ MARK: - núcleo/,$p' "$ROOT/userland/sdk/swift-objc/Foundation/DurationFormat.swift"; } > "$OUT/nucleo.swift"
cp "$ROOT/tools/duration_hosttest.swift" "$OUT/main.swift"
xcrun swiftc -O -suppress-warnings -import-objc-header "$OUT/ponte.h" "$OUT/nucleo.swift" "$OUT/main.swift" \
    "$OUT/fdn_icu.o" "$OUT/fdn_i18n_core.o" "$OUT/fdn_fmt_core.o" -o "$OUT/duration_hosttest"
DYLD_LIBRARY_PATH="$ICU_LIB" "$OUT/duration_hosttest" | tee "$OUT/resultado.txt"
grep -q " 0 diferentes" "$OUT/resultado.txt"
