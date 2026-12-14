#!/bin/sh
# ditto do mOS (userland/cli-macos/ditto.c) compilado no host, com o ditto do macOS como oráculo: cópia de pastas e
# arquivos (modo, datas, links), várias origens, --bom (com Bom do mkbom da Apple e do mOS), -c -k (o .zip do mOS
# extraído pelo ditto e pelo unzip da Apple) e -x -k (o .zip do ditto da Apple, com e sem --keepParent e
# --sequesterRsrc, extraído pelo mOS). A árvore de destino é comparada por caminho, tipo, modo, tamanho, conteúdo,
# alvo do link e mtime (em segundos). Só no macOS; em outro sistema avisa e sai com 0.
#   sh tools/ditto_test.sh
set -e
cd "$(dirname "$0")/.."
if [ "$(uname)" != Darwin ] || [ ! -x /usr/bin/ditto ]; then echo "ditto_test: só no macOS (oráculo é o ditto da Apple)"; exit 0; fi
D=$(mktemp -d "${TMPDIR:-/tmp}/dittotest.XXXX")
trap 'chmod -R u+w "$D" 2>/dev/null; rm -rf "$D"' EXIT
export ASAN_OPTIONS=detect_leaks=0
clang -std=gnu11 -O1 -g -fsanitize=address,undefined -w -Iuserland/pkg userland/cli-macos/ditto.c -o "$D/mditto"
clang -std=gnu11 -O1 -w -Iuserland/pkg userland/cli-macos/mkbom.c -o "$D/mmkbom"
set +e
ok=0; fails=0
check() { if [ "$1" = 0 ]; then ok=$((ok + 1)); else fails=$((fails + 1)); echo "FALHA: $2"; fi; }
cat > "$D/arvore.py" <<'EOF'
import os, sys, hashlib, stat
r = sys.argv[1]; mt = len(sys.argv) < 3
for base, ds, fs in os.walk(r):
    ds.sort()
    for n in sorted(ds + fs):
        p = os.path.join(base, n); st = os.lstat(p); rel = os.path.relpath(p, r)
        l = [rel, oct(st.st_mode)]
        if stat.S_ISLNK(st.st_mode): l.append(os.readlink(p))
        elif stat.S_ISREG(st.st_mode): l += [str(st.st_size), hashlib.sha256(open(p, 'rb').read()).hexdigest()[:16]]
        if mt and stat.S_ISREG(st.st_mode): l.append(str(int(st.st_mtime)))   # link: data da cópia, nos dois
        print('\t'.join(l))
EOF
same() {   # same <dir A> <dir B> <rótulo> [sem-mtime]
    python3 "$D/arvore.py" "$1" $4 > "$D/t1"; python3 "$D/arvore.py" "$2" $4 > "$D/t2"
    cmp -s "$D/t1" "$D/t2"; r=$?; check $r "$3"
    [ $r = 0 ] || diff "$D/t1" "$D/t2" | head -6
}
S="$D/src"; mkdir -p "$S/d/e" "$S/a" "$S/vazia" "$S/esp aço"
echo hello > "$S/a.txt"; printf xyz > "$S/d/b"; chmod 600 "$S/d/b"; ln -s a.txt "$S/lnk"; ln -s /não/existe "$S/d/quebrado"
touch "$S/a/y" "$S/esp aço/ç"; chmod 4755 "$S/d/e"; chmod 700 "$S/a"; touch -t 202001020304 "$S/a.txt"
head -c 300000 /dev/urandom > "$S/aleatorio"; yes 'linha repetida para comprimir bem' | head -n 20000 > "$S/texto"
cp /bin/ls "$S/d/e/exec"; chmod 755 "$S/d/e/exec"
# 1) cópias
for a in A M; do [ $a = A ] && T=ditto || T="$D/mditto"; $T "$S" "$D/c$a"; done; same "$D/cA" "$D/cM" "pasta inteira"
mkdir -p "$D/exA" "$D/exM"; echo velho > "$D/exA/a.txt"; echo velho > "$D/exM/a.txt"; mkdir "$D/exA/extra" "$D/exM/extra"
ditto "$S" "$D/exA"; "$D/mditto" "$S" "$D/exM"; same "$D/exA" "$D/exM" "pasta sobre destino existente"
ditto "$S/a.txt" "$D/fA"; "$D/mditto" "$S/a.txt" "$D/fM"; cmp -s "$D/fA" "$D/fM"; check $? "arquivo para arquivo"
mkdir "$D/inA" "$D/inM"; ditto "$S/a.txt" "$S/d/b" "$D/inA"; "$D/mditto" "$S/a.txt" "$S/d/b" "$D/inM"; same "$D/inA" "$D/inM" "dois arquivos numa pasta"
ditto "$S/d" "$S/a" "$D/jA"; "$D/mditto" "$S/d" "$S/a" "$D/jM"; same "$D/jA" "$D/jM" "duas pastas juntas"
ditto "$S/a.txt" "$D/fundo/x/a.txt"; "$D/mditto" "$S/a.txt" "$D/fundoM/x/a.txt"; same "$D/fundo" "$D/fundoM" "arquivo num caminho com pastas a criar"
# 2) --bom
( cd "$S" && printf '.\n./d\n./d/b\n./lnk\n./a.txt\n./esp aço\n' ) > "$D/lista"
mkbom -s -i "$D/lista" "$D/A.bom"; "$D/mmkbom" -s -i "$D/lista" "$D/M.bom"
ditto --bom "$D/A.bom" "$S" "$D/bA"; "$D/mditto" --bom "$D/A.bom" "$S" "$D/bM"; same "$D/bA" "$D/bM" "--bom com Bom da Apple"
"$D/mditto" --bom "$D/M.bom" "$S" "$D/bM2"; same "$D/bA" "$D/bM2" "--bom com Bom do mOS"
mkbom "$S/d" "$D/D.bom"; ditto --bom "$D/D.bom" "$S" "$D/b3A"; "$D/mditto" --bom "$D/D.bom" "$S" "$D/b3M"; same "$D/b3A" "$D/b3M" "--bom de outra árvore"
# 3) zip do mOS lido pela Apple
"$D/mditto" -c -k "$S" "$D/m.zip"; check $? "ditto -c -k"
unzip -tq "$D/m.zip" > /dev/null 2>&1; check $? "unzip -t no zip do mOS"
ditto -c -k --norsrc "$S" "$D/ref.zip"; ditto -x -k "$D/ref.zip" "$D/ref"
ditto -x -k "$D/m.zip" "$D/zA"; same "$D/ref" "$D/zA" "ditto da Apple extrai o zip do mOS"
"$D/mditto" -x -k "$D/m.zip" "$D/zM"; same "$D/ref" "$D/zM" "o mOS extrai o próprio zip"
"$D/mditto" -c -k --keepParent "$S/d" "$D/mk.zip"; ditto -x -k "$D/mk.zip" "$D/zkA"; same "$D/zkA/d" "$D/ref/d" "--keepParent"
# 4) zip da Apple lido pelo mOS
for o in "" "--keepParent" "--sequesterRsrc --keepParent" "--norsrc"; do
    rm -rf "$D/a.zip" "$D/xA" "$D/xM"
    ditto -c -k $o "$S" "$D/a.zip"; ditto -x -k "$D/a.zip" "$D/xA"; "$D/mditto" -x -k "$D/a.zip" "$D/xM"
    same "$D/xA" "$D/xM" "-x -k de zip da Apple ($o)"
done
( cd "$D" && rm -f z.zip && cd "$S" && zip -qry "$D/z.zip" . ); rm -rf "$D/xA" "$D/xM"
ditto -x -k "$D/z.zip" "$D/xA"; "$D/mditto" -x -k "$D/z.zip" "$D/xM"; same "$D/xA" "$D/xM" "-x -k de zip do zip(1)"
# 4b) árvores reais nos dois sentidos (deflate do mOS e inflate do kernel em arquivos grandes)
SDK=$(xcrun --show-sdk-path 2>/dev/null)
for t in /usr/share/zsh "$SDK/usr/include/sys" /usr/lib/dyld; do
    [ -e "$t" ] || continue
    rm -rf "$D/r1" "$D/r2" "$D/r3" "$D/rm.zip" "$D/ra.zip"
    "$D/mditto" -c -k --keepParent "$t" "$D/rm.zip"; ditto -x -k "$D/rm.zip" "$D/r1"
    ditto -c -k --norsrc --keepParent "$t" "$D/ra.zip"; ditto -x -k "$D/ra.zip" "$D/r2"; "$D/mditto" -x -k "$D/ra.zip" "$D/r3"
    same "$D/r2" "$D/r1" "zip do mOS de $t"; same "$D/r2" "$D/r3" "o mOS extrai o zip da Apple de $t"
done
# 5) recusas
"$D/mditto" -x -k "$S/a.txt" "$D/nada" 2>/dev/null; [ $? != 0 ]; check $? "-x -k de arquivo que não é zip deu 0"
"$D/mditto" "$D/nao-existe" "$D/nada" 2>/dev/null; [ $? != 0 ]; check $? "origem ausente deu 0"
"$D/mditto" -c "$S" "$D/x.cpio" 2>/dev/null; [ $? != 0 ]; check $? "cpio (não suportado) deu 0"
echo "ditto: $ok ok, $fails falha(s)"
[ "$fails" = 0 ]
