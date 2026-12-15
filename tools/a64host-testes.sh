#!/bin/bash
# Testes ELF do tradutor arm64 (tools/a64tests) no harness Linux tools/a64host.c, interpretador × JIT.
#   tools/a64host-testes.sh [nome-do-teste...]
# Compila build/a64host (com JIT) e build/a64tests/*.elf com as mesmas flags do build-a64test.ps1. Para cada teste,
# roda no interpretador, no JIT com a CPU do host e no JIT com A64JIT_CPU=nehalem (os recursos da VM padrão) e exige
# a mesma saída e o mesmo código de saída nos três. Os de FAULT (139) rodam uma quarta vez no JIT com A64HOST_UNWIND=1,
# a falta tratada como no a64rt (a64_jit_unwind). As outras variáveis A64JIT_* passam direto (A64_HOST_TOOL). O código esperado é 0
# (autoverificação), salvo os testes de FAULT (139) e UDF (132) listados em ESPERA abaixo; um teste com a marca
# "a64cmp: nao-comparavel" só precisa bater entre os motores. Os jit_bench_* só rodam com BENCH=1.
# Não é o oráculo QEMU (a64cmp.ps1 no Windows): aqui não há comparação com o ARM de referência.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ZIG=${MOS_ZIG:-$(command -v zig || true)}
[ -n "$ZIG" ] || { echo "zig: defina MOS_ZIG" >&2; exit 1; }
OUT=${A64HOST_OUT:-$ROOT/build/a64tests}   # A64HOST_OUT: saída própria (o build/ é de todas as sessões)
mkdir -p "$OUT"
HOST=$OUT/a64host
if [ "$(uname -s)" = Darwin ]; then
    # macOS: o harness é x86_64 (nativo ou Rosetta 2) com o clang do Xcode, porque o zig não traz o SDK
    # (mach/mach_vm.h). Num processo arm64 o shared cache do dyld cobre os endereços fixos dos testes.
    clang -arch x86_64 -O2 -g -mcx16 -Wall -Wno-unused-function -fno-strict-aliasing -DA64_HAVE_JIT -DA64_HOST_TOOL \
        "$ROOT/tools/a64host.c" "$ROOT"/userland/a64/*.c -o "$HOST" -pthread -lm || { echo "a64host: build FALHOU"; exit 1; }
else
    "$ZIG" cc -target x86_64-linux-gnu -O2 -g -mcx16 -Wall -Wno-unused-function -fno-strict-aliasing -DA64_HAVE_JIT -DA64_HOST_TOOL \
        "$ROOT/tools/a64host.c" "$ROOT"/userland/a64/*.c -o "$HOST" -pthread -lm || { echo "a64host: build FALHOU"; exit 1; }
fi

if [ $# -gt 0 ]; then names=("$@"); else
    names=()
    for f in "$ROOT"/tools/a64tests/*.c "$ROOT"/tools/a64tests/*.S; do
        b=$(basename "$f"); b=${b%.*}
        [ "$b" = crt ] && continue
        [[ $b == jit_bench_* && ${BENCH:-0} != 1 ]] && continue
        names+=("$b")
    done
fi

declare -A ESPERA=(
    [jit_fault_ld1]=139 [jit_fault_ldp]=139 [jit_fault_mid]=139 [jit_fault_pair]=139 [jit_fault_q]=139
    [jit_fault_sub]=139 [jit_ldar]=139 [jit_rcpc2_fault]=139 [jit_sa0]=139 [jit_badpc]=139 [jit_sb_fault]=139
    [jit_pc_ausente]=139
    [regress_br_reg_d65f0160]=139
    [jit_udf_first]=132 [jit_3same_extra_udf]=132 [jit_udf_escalar_shift]=132 [jit_udf_escalar_elem]=132 [jit_udf_flags]=132
    [regress_br_reg_503c5df0]=132 [regress_dp_csel_33e9fc55]=132
)
pass=0; fail=0

# memória do runtime na arena de mmap do guest (userland/a64rt/rtmem.c) com o JIT de verdade: com a correção passa,
# e com a alocação antiga (A64RT_MEM_ANTIGO=1) tem de cair no a64_jit_invalidate, como o VS Code arm64 caiu (saída 3)
if [ $# -eq 0 ] || [[ " $* " == *" a64rt_mem "* ]]; then
    MEMT=$OUT/a64rt_mem_test
    if [ "$(uname -s)" = Darwin ]; then cc_mem=(clang -arch x86_64); else cc_mem=("$ZIG" cc -target x86_64-linux-gnu); fi
    if ! "${cc_mem[@]}" -O2 -g -mcx16 -Wall -Wno-unused-function -fno-strict-aliasing -DA64_HAVE_JIT -DA64_HOST_TOOL \
        "$ROOT/tools/a64rt_mem_test.c" "$ROOT/userland/a64rt/rtmem.c" "$ROOT"/userland/a64/*.c -o "$MEMT" -pthread -lm \
        2>"$OUT/a64rt_mem.cc.txt"; then
        echo "FALHA a64rt_mem: não compilou ($(head -1 "$OUT/a64rt_mem.cc.txt"))"; fail=$((fail + 1))
    else
        om=$(timeout 120 "$MEMT" 2>&1); cm=$?
        oa=$(A64RT_MEM_ANTIGO=1 timeout 120 "$MEMT" 2>&1); ca=$?
        if [ $cm -ne 0 ]; then echo "FALHA a64rt_mem: saída $cm"; echo "$om" | grep -v '^ok ' | tail -5; fail=$((fail + 1))
        elif [ $ca -ne 3 ]; then echo "FALHA a64rt_mem: o modo antigo não reproduziu a queda (saída $ca)"; echo "$oa" | tail -3; fail=$((fail + 1))
        else echo "ok   a64rt_mem ($(echo "$om" | grep -c '^ok ') verificações; modo antigo cai no a64_invalidate)"; pass=$((pass + 1)); fi
    fi
    [ $# -gt 0 ] && names=("${names[@]/a64rt_mem}")
fi

# várias threads no JIT: falta no jc resolvida sem J.lock (hash_find_lf), elo adiado com a trava ocupada, invalidação
# concorrente e SMC com a ordem "escreve, invalida, publica" conferida por chamada (tools/a64jit_mt_host.c). 2 threads
# de leitura (regra de CPU do time) e as duas de estresse.
if [ $# -eq 0 ] || [[ " $* " == *" a64jit_mt "* ]]; then
    MTT=$OUT/a64jit_mt
    if [ "$(uname -s)" = Darwin ]; then cc_mt=(clang -arch x86_64); else cc_mt=("$ZIG" cc -target x86_64-linux-gnu); fi
    if ! "${cc_mt[@]}" -O2 -g -mcx16 -Wall -Wno-unused-function -fno-strict-aliasing -DA64_HAVE_JIT -DA64_HOST_TOOL \
        -I"$ROOT/userland/a64" "$ROOT/tools/a64jit_mt_host.c" "$ROOT"/userland/a64/*.c -o "$MTT" -pthread -lm \
        2>"$OUT/a64jit_mt.cc.txt"; then
        echo "FALHA a64jit_mt: não compilou ($(head -1 "$OUT/a64jit_mt.cc.txt"))"; fail=$((fail + 1))
    else
        om=$(timeout 300 "$MTT" 2 60 1 2>&1); cm=$?
        if [ $cm -ne 0 ]; then echo "FALHA a64jit_mt: saída $cm"; echo "$om" | tail -4; fail=$((fail + 1))
        else echo "ok   a64jit_mt ($(echo "$om" | grep -o 'sem_trava=[0-9]*'), SMC e invalidação concorrentes)"; pass=$((pass + 1)); fi
    fi
    [ $# -gt 0 ] && names=("${names[@]/a64jit_mt}")
fi

# sigaltstack do tratador de sinal do runtime (userland/a64rt/sig.c): falta com o rsp do host inválido ainda chega
# a um tratador SA_ONSTACK, que acha a thread pelo rt_self() a partir da sigaltstack no bloco da pilha do host
if [ $# -eq 0 ] || [[ " $* " == *" a64rt_altstack "* ]]; then
    ALTT=$OUT/a64rt_altstack_test
    if [ "$(uname -s)" = Darwin ]; then cc_alt=(clang -arch x86_64); else cc_alt=("$ZIG" cc -target x86_64-linux-gnu); fi
    if ! "${cc_alt[@]}" -O2 -g -mcx16 -Wall -Wno-unused-function -fno-strict-aliasing \
        "$ROOT/tools/a64rt_altstack_test.c" -o "$ALTT" -pthread 2>"$OUT/a64rt_altstack.cc.txt"; then
        echo "FALHA a64rt_altstack: não compilou ($(head -1 "$OUT/a64rt_altstack.cc.txt"))"; fail=$((fail + 1))
    else
        oa=$(timeout 60 "$ALTT" 2>&1); ca=$?
        if [ $ca -ne 0 ]; then echo "FALHA a64rt_altstack: saída $ca"; echo "$oa" | grep -v '^ok ' | tail -6; fail=$((fail + 1))
        else echo "ok   a64rt_altstack ($(echo "$oa" | grep -c '^ok ') verificações; falta com rsp do host inválido chega ao tratador)"; pass=$((pass + 1)); fi
    fi
    [ $# -gt 0 ] && names=("${names[@]/a64rt_altstack}")
fi

# teto do cache de código do JIT (userland/a64/jit_teto.h): min(máximo, 1/4 da RAM livre), piso de 8 MiB, hash proporcional
if [ $# -eq 0 ] || [[ " $* " == *" a64jit_teto "* ]]; then
    TETOT=$OUT/a64jit_teto_test
    if ! cc -O2 -Wall "$ROOT/tools/a64jit_teto_test.c" -o "$TETOT" 2>"$OUT/a64jit_teto.cc.txt"; then
        echo "FALHA a64jit_teto: não compilou ($(head -1 "$OUT/a64jit_teto.cc.txt"))"; fail=$((fail + 1))
    else
        ot=$("$TETOT" 2>&1); ct=$?
        if [ $ct -ne 0 ]; then echo "FALHA a64jit_teto:"; echo "$ot" | grep FALHA | head -6; fail=$((fail + 1))
        else echo "ok   a64jit_teto ($(echo "$ot" | grep -c '^ok ') verificações: teto, piso e hash)"; pass=$((pass + 1)); fi
    fi
    [ $# -gt 0 ] && names=("${names[@]/a64jit_teto}")
fi

for n in "${names[@]}"; do
    [ -n "$n" ] || continue
    src=$(ls "$ROOT/tools/a64tests/$n".[cS] 2>/dev/null | head -1)
    [ -n "$src" ] || { echo "FALHA $n: fonte ausente"; fail=$((fail + 1)); continue; }
    if [[ $n == regress_* ]]; then lay=(-Wl,-T,"$ROOT/tools/a64oracle/regress.ld" -Wl,-e,_start)
    else lay=(-Wl,--image-base=0x200000000 -Wl,-e,_start); fi
    if ! "$ZIG" cc -target aarch64-freestanding-none -O1 -g0 -ffreestanding -nostdlib -static -fno-pic -fno-stack-protector \
        -mcpu=apple_m2 -I"$ROOT/tools/a64tests" "${lay[@]}" "$ROOT/tools/a64tests/crt.S" "$src" -o "$OUT/$n.elf" 2>"$OUT/$n.cc.txt"; then
        echo "FALHA $n: não compilou ($(head -1 "$OUT/$n.cc.txt"))"; fail=$((fail + 1)); continue
    fi
    oi=$(timeout 120 "$HOST" --argv0 prog "$OUT/$n.elf" 2>&1); ci=$?
    oj=$(timeout 120 "$HOST" --jit --argv0 prog "$OUT/$n.elf" 2>&1); cj=$?
    # a CPU da VM padrão (-cpu Nehalem-v2 do qemu-mac.sh): sem LZCNT, AES, PCLMUL, AVX/FMA/F16C
    on=$(A64JIT_CPU=nehalem timeout 120 "$HOST" --jit --argv0 prog "$OUT/$n.elf" 2>&1); cn=$?
    selfchk=1; grep -q 'a64cmp: nao-comparavel' "$src" && selfchk=0
    esp=${ESPERA[$n]:-0}
    # testes de FAULT: também pelo caminho de falta do a64rt (a64_jit_unwind em vez do longjmp; ver tools/a64host.c)
    ou=$oi; cu=$ci
    if [ "$esp" = 139 ]; then ou=$(A64HOST_UNWIND=1 timeout 120 "$HOST" --jit --argv0 prog "$OUT/$n.elf" 2>&1); cu=$?; fi
    if [ "$oi" != "$oj" ] || [ $ci -ne $cj ]; then
        echo "FALHA $n: JIT ≠ interpretador (saída $ci × $cj)"
        diff <(echo "$oi") <(echo "$oj") | head -8
        fail=$((fail + 1))
    elif [ "$oi" != "$on" ] || [ $ci -ne $cn ]; then
        echo "FALHA $n: JIT com A64JIT_CPU=nehalem ≠ interpretador (saída $ci × $cn)"
        diff <(echo "$oi") <(echo "$on") | head -8
        fail=$((fail + 1))
    elif [ "$oi" != "$ou" ] || [ $ci -ne $cu ]; then
        echo "FALHA $n: JIT com A64HOST_UNWIND=1 ≠ interpretador (saída $ci × $cu)"
        diff <(echo "$oi") <(echo "$ou") | head -8
        fail=$((fail + 1))
    elif [ $n = jit_cache_grande ] && ! A64JIT_STATS=1 A64JIT_LIVRE_MIB=4096 timeout 120 "$HOST" --jit --argv0 prog "$OUT/$n.elf" 2>&1 | grep -q ' esvaziamentos=0 .* cache=262144 KiB hash=18'; then
        echo "FALHA $n: com 4 GiB livres o cache não teve 256 MiB ou esvaziou ($(A64JIT_STATS=1 A64JIT_LIVRE_MIB=4096 timeout 120 "$HOST" --jit --argv0 prog "$OUT/$n.elf" 2>&1 | grep -o 'esvaziamentos=[0-9]*\|cache=.*'))"
        fail=$((fail + 1))
    elif [ $n = jit_cache_grande ] && { op=$(A64JIT_STATS=1 A64JIT_LIVRE_MIB=32 timeout 120 "$HOST" --jit --argv0 prog "$OUT/$n.elf" 2>&1); cp=$?
            [ $cp -ne $ci ] || ! echo "$op" | grep -q ' cache=8192 KiB hash=16' || echo "$op" | grep -q ' esvaziamentos=0 '; }; then
        echo "FALHA $n: com 32 MiB livres o cache não ficou no piso de 8 MiB, não esvaziou ou a saída mudou ($cp; $(echo "$op" | grep -o 'esvaziamentos=[0-9]*\|cache=.*'))"
        fail=$((fail + 1))
    elif [ $selfchk = 1 ] && [ $ci -ne "$esp" ]; then
        echo "FALHA $n: saída $ci, esperada $esp"; echo "$oi" | tail -5; fail=$((fail + 1))
    else
        echo "ok   $n (saída $ci)"; pass=$((pass + 1))
    fi
done
echo "a64host-testes: $pass/$((pass + fail)) ok"
[ $fail -eq 0 ]
