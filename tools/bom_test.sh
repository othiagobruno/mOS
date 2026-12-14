#!/bin/sh
# lsbom e mkbom do mOS (userland/cli-macos/{lsbom,mkbom}.c + userland/pkg/bom.c) compilados no host, com o lsbom, o
# mkbom e o ditto do macOS como oráculo:
#   - o lsbom do mOS lista os recibos do próprio sistema (/var/db/receipts, /Library/Apple/System/Library/Receipts)
#     igual ao lsbom da Apple, com várias opções;
#   - o Bom que o mkbom do mOS grava é lido pelo lsbom da Apple com a mesma saída do Bom do mkbom da Apple, e o
#     ditto --bom da Apple copia com ele;
#   - mkbom -i (lista no formato do lsbom, e -s só caminhos) e as mensagens de erro.
# Só roda no macOS; em outro sistema avisa e sai com 0.
#   sh tools/bom_test.sh
set -e
cd "$(dirname "$0")/.."
if [ "$(uname)" != Darwin ] || [ ! -x /usr/bin/lsbom ]; then echo "bom_test: só no macOS (oráculo é o lsbom da Apple)"; exit 0; fi
D=$(mktemp -d "${TMPDIR:-/tmp}/bomtest.XXXX")
trap 'rm -rf "$D"' EXIT
export ASAN_OPTIONS=detect_leaks=0
for t in lsbom mkbom; do clang -std=gnu11 -O1 -g -fsanitize=address,undefined -w -Iuserland/pkg userland/cli-macos/$t.c -o "$D/m$t"; done
set +e
ok=0; fails=0
check() { if [ "$1" = 0 ]; then ok=$((ok + 1)); else fails=$((fails + 1)); echo "FALHA: $2"; fi; }
OPTS='|-s|-fls|-d|-f|-l|-x|-m|-p MUGsTfcl|-p Fmugt/|-p fl|--arch x86_64|--arch arm64'
lsopts() {   # lsopts <lsbom A> <lsbom B> <bom A> <bom B> <rótulo>
    IFS='|'; set -f
    for o in $OPTS; do
        IFS=' '
        $1 $o "$3" > "$D/o1" 2>&1; $2 $o "$4" > "$D/o2" 2>&1
        cmp -s "$D/o1" "$D/o2"; r=$?; check $r "$5 [$o]"
        [ $r = 0 ] || diff "$D/o1" "$D/o2" | head -4
        IFS='|'
    done
    IFS=' '; set +f
}
# 1) recibos do sistema
n=0
for b in /var/db/receipts/*.bom /Library/Apple/System/Library/Receipts/*.bom; do
    [ -f "$b" ] || continue
    lsopts lsbom "$D/mlsbom" "$b" "$b" "lsbom de $(basename "$b")"
    n=$((n + 1))
done
# 2) árvores de teste e do sistema: Bom do mkbom do mOS lido pelo lsbom da Apple
S="$D/src"; mkdir -p "$S/d/e" "$S/a" "$S/a-x" "$S/esp aço"
echo hello > "$S/a.txt"; printf xyz > "$S/d/b"; chmod 600 "$S/d/b"; ln -s a.txt "$S/lnk"; ln -s /não/existe "$S/d/quebrado"
touch "$S/a/y" "$S/a-x/z" "$S/esp aço/ç"; chmod 4755 "$S/d/e"; touch -t 202001020304 "$S/a.txt"
mkdir -p "$D/grande/sub"
i=1; while [ $i -le 1300 ]; do echo $i > "$D/grande/f$i"; i=$((i + 1)); done
SDK=$(xcrun --show-sdk-path 2>/dev/null)
for dir in "$S" "$D/grande" /usr/share/zsh "$SDK/usr/include/sys"; do
    [ -d "$dir" ] || continue
    for s in "" -s; do
        mkbom $s "$dir" "$D/A.bom"; "$D/mmkbom" $s "$dir" "$D/M.bom"; check $? "mkbom $s $dir"
        lsopts lsbom lsbom "$D/A.bom" "$D/M.bom" "lsbom da Apple no Bom do mOS ($dir $s)"
        lsbom "$D/M.bom" > "$D/o1"; "$D/mlsbom" "$D/M.bom" > "$D/o2"; cmp -s "$D/o1" "$D/o2"; check $? "lsbom do mOS no Bom do mOS ($dir $s)"
    done
done
# 3) ditto --bom da Apple com o Bom do mOS (o que o brew faz: mkbom -s -i lista e ditto --bom)
( cd "$S" && find . -name a -prune -o -print ) > "$D/lista"
"$D/mmkbom" -s -i "$D/lista" "$D/L.bom"; check $? "mkbom -s -i"
mkbom -s -i "$D/lista" "$D/LA.bom"
lsopts lsbom lsbom "$D/LA.bom" "$D/L.bom" "mkbom -s -i"
rm -rf "$D/copia"; ditto --bom "$D/L.bom" "$S" "$D/copia"; check $? "ditto --bom com o Bom do mOS"
[ -f "$D/copia/d/b" ] && [ ! -e "$D/copia/a" ] && [ -d "$D/copia/a-x" ]; check $? "ditto copiou só o que o Bom lista"
# 4) mkbom -i no formato do lsbom (o da saída do próprio lsbom), e recusas
lsbom "$D/A.bom" > /dev/null
mkbom "$S" "$D/A.bom"; lsbom "$D/A.bom" > "$D/fmt"
mkbom -i "$D/fmt" "$D/IA.bom"; "$D/mmkbom" -i "$D/fmt" "$D/IM.bom"; check $? "mkbom -i formato lsbom"
lsopts lsbom lsbom "$D/IA.bom" "$D/IM.bom" "mkbom -i"
printf './zz\n.\n./zz/q\n' > "$D/l4"
mkbom -s -i "$D/l4" "$D/ea.bom" 2> "$D/e1"; "$D/mmkbom" -s -i "$D/l4" "$D/em.bom" 2> "$D/e2"
cmp -s "$D/e1" "$D/e2"; check $? "mensagens de pai ausente: $(diff "$D/e1" "$D/e2" | head -3)"
lsbom "$D/ea.bom" > "$D/o1"; lsbom "$D/em.bom" > "$D/o2"; cmp -s "$D/o1" "$D/o2"; check $? "Bom com linhas recusadas"
printf '.\t40755\t501/0\n./x\t100644\t501/0\t3\n./y\n' > "$D/l5"
mkbom -i "$D/l5" "$D/ea.bom" 2> "$D/e1"; "$D/mmkbom" -i "$D/l5" "$D/em.bom" 2> "$D/e2"
cmp -s "$D/e1" "$D/e2"; check $? "mensagens de campos: $(diff "$D/e1" "$D/e2" | head -3)"
"$D/mlsbom" "$D/nada.bom" 2>/dev/null; [ $? != 0 ]; check $? "lsbom de arquivo ausente deu 0"
echo "bom: $ok ok, $fails falha(s) ($n recibos do sistema)"
[ "$fails" = 0 ]
