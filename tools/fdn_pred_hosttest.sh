#!/bin/bash
# Teste de host do núcleo do NSPredicate/NSExpression e do KVC de coleção (userland/libsystem/fdn_pred_core.c e
# fdn_kvc_core.c): roda os casos de tools/fdn_pred_casos.txt no núcleo (tools/fdn_pred_test.c) e compara linha
# a linha com a saída da Foundation do macOS. No macOS a saída esperada é gerada na hora pelo oráculo
# (tools/fdn_pred_oraculo.m) e tem de bater com a guardada em tools/fdn_pred_esperado.txt; fora do macOS o
# teste compara com a guardada.
#   bash tools/fdn_pred_hosttest.sh <dir-de-saída>
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-${TMPDIR:-/tmp}/fdn-pred-hosttest}"
CC="${CC:-cc}"
mkdir -p "$OUT"
CASOS="$ROOT/tools/fdn_pred_casos.txt"
ESPERADO="$ROOT/tools/fdn_pred_esperado.txt"
$CC -O1 -DMOS_HOST_TEST -I "$ROOT/userland/libsystem" "$ROOT/tools/fdn_pred_test.c" \
    "$ROOT/userland/libsystem/fdn_pred_core.c" "$ROOT/userland/libsystem/fdn_kvc_core.c" \
    "$ROOT/userland/libsystem/fdn_decimal_core.c" -lm -o "$OUT/fdn_pred_test"
"$OUT/fdn_pred_test" "$CASOS" > "$OUT/mos.txt"
if [ "$(uname -s)" = "Darwin" ] && command -v clang >/dev/null; then
    clang -fobjc-arc -framework Foundation "$ROOT/tools/fdn_pred_oraculo.m" -o "$OUT/oraculo"
    "$OUT/oraculo" "$CASOS" > "$OUT/macos.txt" 2>/dev/null
    if ! diff -q "$OUT/macos.txt" "$ESPERADO" >/dev/null; then
        echo "fdn_pred_hosttest: a saída do macOS mudou em relação a tools/fdn_pred_esperado.txt:"
        diff "$ESPERADO" "$OUT/macos.txt" | head -20
        exit 1
    fi
fi
total=$(wc -l < "$ESPERADO" | tr -d ' ')
if diff "$ESPERADO" "$OUT/mos.txt" > "$OUT/diff.txt"; then
    echo "fdn_pred_hosttest: $total/$total casos iguais ao macOS"
else
    dif=$(grep -c '^<' "$OUT/diff.txt" || true)
    echo "fdn_pred_hosttest: $dif de $total casos diferentes do macOS:"
    head -40 "$OUT/diff.txt"
    exit 1
fi
