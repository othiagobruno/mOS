#!/bin/bash
# Teste de host do KVO do libSystem (userland/libsystem/kvo.c) contra a Foundation do macOS: o mesmo programa
# (tools/kvo_hosttest.m) roda com o KVO do sistema e com o do kvo.c, e as notificações (ordem, kind, new, old,
# indexes, notificationIsPrior, contexto) têm de ser iguais linha a linha. Só roda no macOS.
#   bash tools/kvo_hosttest.sh <dir-de-saída>
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-${TMPDIR:-/tmp}/kvo-hosttest}"
if [ "$(uname -s)" != "Darwin" ]; then echo "kvo_hosttest: pulado (precisa da Foundation do macOS de oráculo)"; exit 0; fi
mkdir -p "$OUT"
L="$ROOT/userland/libsystem"
ZIG_INC=""
for z in "${ZIG:-}" "${MOS_ZIG:-}" "$(command -v zig 2>/dev/null || true)"; do
    [ -n "$z" ] || continue
    d="$(dirname "$(readlink -f "$z" 2>/dev/null || echo "$z")")/../lib/zig/include"
    [ -d "$d" ] || d="$(dirname "$(readlink -f "$z" 2>/dev/null || echo "$z")")/lib/include"
    if [ -d "$d" ]; then ZIG_INC="$d"; break; fi
done
if [ -z "$ZIG_INC" ]; then echo "kvo_hosttest: pulado (sem o include do zig)"; exit 0; fi
clang -O1 -w -fno-builtin -nostdinc -isystem "$ZIG_INC" -I"$L" -I"$L/kshim" -I"$ROOT/kernel/include" -c "$L/kvo.c" -o "$OUT/kvo.o"
clang -O1 -fobjc-arc -framework Foundation "$ROOT/tools/kvo_hosttest.m" "$ROOT/tools/kvo_hosttest_shims.m" "$OUT/kvo.o" -o "$OUT/kvo_hosttest"
"$OUT/kvo_hosttest" apple > "$OUT/apple.txt"
"$OUT/kvo_hosttest" mos > "$OUT/mos.txt"
total=$(grep -c '^  ' "$OUT/apple.txt" || true)
if diff "$OUT/apple.txt" "$OUT/mos.txt" > "$OUT/diff.txt"; then
    echo "kvo_hosttest: $total/$total notificações iguais às da Foundation do macOS"
else
    echo "kvo_hosttest: o KVO do kvo.c difere do macOS:"
    head -40 "$OUT/diff.txt"
    exit 1
fi
