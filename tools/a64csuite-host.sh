#!/bin/bash
# Suíte diferencial C do tradutor arm64 (tools/a64oracle/csuite/c_*.c) num Mac com Apple Silicon.
#   tools/a64csuite-host.sh [c_fp ...]
# Cada programa compila em quatro formas e todas as saídas têm que ser iguais byte a byte:
#   - arm64 nativo do macOS (clang -arch arm64): o oráculo é o próprio processador;
#   - x86_64 do macOS (clang -arch x86_64, roda no Rosetta 2): a referência do run.ps1 do Windows;
#   - aarch64 freestanding (zig, -mcpu=apple_m2) em -O0/-O2/-O3, no harness tools/a64host.c, com o
#     interpretador e com o JIT.
# Leitura: o arm64 nativo e o x86_64 batem e o a64host difere → bug do tradutor; os nativos diferem entre si →
# o programa não é portável (corrigir o teste).
# Variáveis: MOS_ZIG (zig), A64CSUITE_OUT (pasta de saída; o build/ é de todas as sessões), FBSTAT=1 grava em
# <saída>/<prog>-<O>.fbstat.txt as classes de instrução que o JIT ainda manda ao interpretador.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ZIG=${MOS_ZIG:-$(command -v zig || true)}
[ -n "$ZIG" ] || { echo "zig: defina MOS_ZIG" >&2; exit 1; }
[ "$(uname -s)" = Darwin ] && [ "$(uname -m)" = arm64 ] || { echo "a64csuite-host: precisa de um Mac com Apple Silicon" >&2; exit 1; }
OUT=${A64CSUITE_OUT:-$ROOT/build/a64csuite-host}
mkdir -p "$OUT"
CS=$ROOT/tools/a64oracle/csuite
COMMON=(-ffp-contract=off -fno-math-errno -fno-builtin -fno-sanitize=all -Wall -Wno-unused-function)

HOST=$OUT/a64host
clang -arch x86_64 -O2 -g -mcx16 -Wall -Wno-unused-function -fno-strict-aliasing -DA64_HAVE_JIT -DA64_HOST_TOOL \
    "$ROOT/tools/a64host.c" "$ROOT"/userland/a64/*.c -o "$HOST" -pthread -lm || { echo "a64host: build FALHOU"; exit 1; }

if [ $# -gt 0 ]; then progs=("$@"); else
    progs=(); for f in "$CS"/c_*.c; do b=$(basename "$f"); progs+=("${b%.c}"); done
fi
pass=0; fail=0
for n in "${progs[@]}"; do
    src=$CS/$n.c
    [ -f "$src" ] || { echo "FALHA $n: fonte ausente"; fail=$((fail + 1)); continue; }
    if ! clang -arch arm64 -O2 "${COMMON[@]}" "$src" -o "$OUT/$n-nat-arm64" 2>"$OUT/$n-nat-arm64.cc.txt"; then
        echo "FALHA $n: arm64 nativo não compilou ($(head -1 "$OUT/$n-nat-arm64.cc.txt"))"; fail=$((fail + 1)); continue
    fi
    if ! clang -arch x86_64 -O2 "${COMMON[@]}" "$src" -o "$OUT/$n-nat-x86" 2>"$OUT/$n-nat-x86.cc.txt"; then
        echo "FALHA $n: x86_64 não compilou ($(head -1 "$OUT/$n-nat-x86.cc.txt"))"; fail=$((fail + 1)); continue
    fi
    ref=$("$OUT/$n-nat-arm64"); cr=$?
    rx=$("$OUT/$n-nat-x86"); cx=$?
    if [ $cr -ne 0 ] || [ "$ref" != "$rx" ] || [ $cx -ne 0 ]; then
        echo "FALHA $n: arm64 nativo × x86_64 diferem (saída $cr × $cx): programa não portável"
        diff <(echo "$ref") <(echo "$rx") | head -6; fail=$((fail + 1)); continue
    fi
    linha="$n: nativo $(echo "$ref" | wc -l | tr -d ' ') linhas"
    ok=1
    for o in O0 O2 O3; do
        elf=$OUT/$n-$o.elf
        if ! "$ZIG" cc -target aarch64-freestanding-none -mcpu=apple_m2 -$o -g0 -ffreestanding -nostdlib -static -fno-pic \
            -fno-stack-protector -mno-outline-atomics "${COMMON[@]}" -Wl,--image-base=0x200000000 -Wl,-e,_start \
            "$ROOT/tools/a64tests/crt.S" "$src" -o "$elf" 2>"$OUT/$n-$o.cc.txt"; then
            linha+=" | -$o não compilou"; ok=0; continue
        fi
        oi=$(timeout 300 "$HOST" --argv0 prog "$elf" 2>/dev/null); ci=$?
        if [ "${FBSTAT:-0}" = 1 ]; then
            oj=$(A64JIT_FBSTAT=1 A64JIT_FBSTAT_MAX=${A64JIT_FBSTAT_MAX:-40} timeout 300 "$HOST" --jit --argv0 prog "$elf" 2>"$OUT/$n-$o.fbstat.txt"); cj=$?
        else
            oj=$(timeout 300 "$HOST" --jit --argv0 prog "$elf" 2>/dev/null); cj=$?
        fi
        ri=igual; rj=igual
        { [ $ci -ne 0 ] || [ "$oi" != "$ref" ]; } && { ri="difere($ci)"; ok=0; }
        { [ $cj -ne 0 ] || [ "$oj" != "$ref" ]; } && { rj="difere($cj)"; ok=0; }
        linha+=" | -$o interp $ri, jit $rj"
        if [ "$ri" != igual ]; then diff <(echo "$ref") <(echo "$oi") > "$OUT/$n-$o.interp.diff"; fi
        if [ "$rj" != igual ]; then diff <(echo "$ref") <(echo "$oj") > "$OUT/$n-$o.jit.diff"; fi
    done
    if [ $ok = 1 ]; then echo "ok   $linha"; pass=$((pass + 1)); else echo "FALHA $linha"; fail=$((fail + 1)); fi
done
echo "a64csuite-host: $pass/$((pass + fail)) programas iguais ao arm64 nativo (x86_64, a64host -O0/-O2/-O3 interp e jit)"
[ $fail -eq 0 ]
