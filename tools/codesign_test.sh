#!/bin/sh
# /usr/bin/codesign do mOS (userland/cli-macos/codesign.c + userland/pkg/machosign.c) compilado no host, com o
# codesign do macOS como oráculo: o mesmo Mach-O assinado pelos dois tem de sair igual byte a byte, cada um tem
# de aceitar a assinatura do outro, e a saída do -d tem de bater. Só roda no macOS (precisa de /usr/bin/codesign,
# clang e lipo); em outro sistema avisa e sai com 0.
#   sh tools/codesign_test.sh [quantos binários do /usr/bin entram no corpus (padrão 40)]
set -e
cd "$(dirname "$0")/.."
if [ "$(uname)" != Darwin ] || [ ! -x /usr/bin/codesign ]; then echo "codesign_test: só no macOS (oráculo é o codesign da Apple)"; exit 0; fi
N=${1:-40}
D=$(mktemp -d "${TMPDIR:-/tmp}/cstest.XXXX")
trap 'rm -rf "$D"' EXIT
export ASAN_OPTIONS=detect_leaks=0
clang -std=gnu11 -O1 -g -fsanitize=address,undefined -w -Iuserland/pkg userland/cli-macos/codesign.c -o "$D/mcs"
M="$D/mcs"
set +e   # daqui em diante cada falha é contada, não interrompe
ok=0; fails=0
check() { if [ "$1" = 0 ]; then ok=$((ok + 1)); else fails=$((fails + 1)); echo "FALHA: $2"; fi; }
same() {   # same <rótulo> <arquivo> [opções do -s]: Apple x mOS, byte a byte, e conferência cruzada
    lab=$1; src=$2; shift 2
    rm -rf "$D/a" "$D/b"; mkdir "$D/a" "$D/b"
    cp "$src" "$D/a/$lab"; cp "$src" "$D/b/$lab"
    codesign -s - -f "$@" "$D/a/$lab" 2>/dev/null
    "$M" -s - -f "$@" "$D/b/$lab" 2>/dev/null
    cmp -s "$D/a/$lab" "$D/b/$lab"; check $? "$lab ($*): assinatura diferente da do macOS"
    codesign -v "$D/b/$lab" 2>/dev/null; check $? "$lab: o codesign do macOS recusa a assinatura do mOS"
    "$M" -v "$D/a/$lab" 2>/dev/null; check $? "$lab: o mOS recusa a assinatura do macOS"
}
cat > "$D/a.c" <<'EOF'
int main(void) { return 0; }
EOF
clang -arch x86_64 -o "$D/x86" "$D/a.c"
clang -arch arm64 -o "$D/arm" "$D/a.c"
clang -arch x86_64 -mmacosx-version-min=10.9 -o "$D/old" "$D/a.c" 2>/dev/null
clang -arch x86_64 -Wl,-no_uuid -o "$D/nouuid" "$D/a.c"
clang -arch x86_64 -dynamiclib -o "$D/libt.dylib" "$D/a.c"
lipo -create "$D/x86" "$D/arm" -output "$D/fat"
cat > "$D/ent.plist" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>com.apple.application-identifier</key>
	<string>ABC.com.x &amp; y</string>
	<key>com.apple.security.application-groups</key>
	<array>
		<string>g1</string>
		<string>g2</string>
	</array>
	<key>com.apple.developer.n</key>
	<integer>-300</integer>
	<key>com.apple.security.cs.allow-jit</key>
	<true/>
	<key>com.apple.security.get-task-allow</key>
	<false/>
</dict>
</plist>
EOF
same x86 "$D/x86"
same arm "$D/arm"                       # tinha a assinatura do linker
same old "$D/old"                       # alvo 10.9: CD SHA-1 + SHA-256
same nouuid "$D/nouuid"                 # identificador pelo SHA-1 dos load commands
same libt.dylib "$D/libt.dylib"
same fat "$D/fat"                       # universal: fatias realinhadas a 2^14
same com.mos.ferramenta "$D/x86"        # nome com ponto: sem sufixo
same x86 "$D/x86" -i org.exemplo.id
same x86 "$D/x86" -i semponto
same x86 "$D/x86" -o runtime
same x86 "$D/x86" -o kill,hard,library
same x86 "$D/x86" --entitlements "$D/ent.plist"
same arm "$D/arm" --entitlements "$D/ent.plist" -o runtime
same old "$D/old" --entitlements "$D/ent.plist"
# o que o brew chama: re-assinar preservando entitlements, requisitos, flags e runtime
cp "$D/x86" "$D/pre"; codesign -s - -o runtime --entitlements "$D/ent.plist" "$D/pre"
same pre "$D/pre" --preserve-metadata=entitlements,requirements,flags,runtime
same pre "$D/pre" --preserve-metadata=identifier,entitlements
# a saída do -d (stderr) e do -r- e --entitlements - (stdout), níveis de verbosidade
for f in x86 old fat; do
    cp "$D/$f" "$D/d_$f"; codesign -s - -f -o runtime --entitlements "$D/ent.plist" "$D/d_$f" 2>/dev/null
    for v in -d -dv -dvv -dvvv -dvvvv; do
        codesign $v "$D/d_$f" > "$D/o1" 2>&1; "$M" $v "$D/d_$f" > "$D/o2" 2>&1
        cmp -s "$D/o1" "$D/o2"; check $? "$f $v: saída diferente"; cmp -s "$D/o1" "$D/o2" || diff "$D/o1" "$D/o2" | head -6
    done
    codesign -d -r- "$D/d_$f" > "$D/o1" 2>/dev/null; "$M" -d -r- "$D/d_$f" > "$D/o2" 2>/dev/null
    cmp -s "$D/o1" "$D/o2"; check $? "$f -d -r-: requisito designado diferente"
    codesign -d --entitlements - "$D/d_$f" > "$D/o1" 2>/dev/null; "$M" -d --entitlements - "$D/d_$f" > "$D/o2" 2>/dev/null
    cmp -s "$D/o1" "$D/o2"; check $? "$f --entitlements -: diferente"; cmp -s "$D/o1" "$D/o2" || diff "$D/o1" "$D/o2" | head -6
done
# --remove-signature igual ao do macOS
for f in x86 arm fat; do
    cp "$D/$f" "$D/r1"; codesign -s - -f "$D/r1" 2>/dev/null; cp "$D/r1" "$D/r2"
    codesign --remove-signature "$D/r1"; "$M" --remove-signature "$D/r2"
    cmp -s "$D/r1" "$D/r2"; check $? "$f --remove-signature diferente do macOS"
    codesign -v "$D/r2" 2>/dev/null && r=1 || r=0; check $r "$f: depois de --remove-signature ainda verifica"
done
# recusas: arquivo mexido, sem assinatura, já assinado sem -f, identidade que não é ad-hoc, não-Mach-O
cp "$D/x86" "$D/t"; "$M" -s - "$D/t"; printf 'X' | dd of="$D/t" bs=1 seek=3000 conv=notrunc 2>/dev/null
"$M" -v "$D/t" 2>"$D/e" && r=1 || r=0; check $r "arquivo mexido verificou"
grep -q "invalid signature (code or signature have been modified)" "$D/e"; check $? "mensagem de arquivo mexido: $(cat "$D/e")"
codesign -v "$D/t" 2>/dev/null && r=1 || r=0; check $r "o macOS também recusa o mexido"
cp "$D/x86" "$D/u"; "$M" -v "$D/u" 2>"$D/e" && r=1 || r=0; check $r "sem assinatura verificou"
grep -q "code object is not signed at all" "$D/e"; check $? "mensagem de sem assinatura"
"$M" -s - "$D/old" 2>/dev/null; "$M" -s - "$D/old" 2>"$D/e" && r=1 || r=0; check $r "re-assinar sem -f passou"
grep -q "is already signed" "$D/e"; check $? "mensagem de já assinado"
"$M" -s "Developer ID" -f "$D/old" 2>/dev/null && r=1 || r=0; check $r "identidade que não é ad-hoc passou"
echo texto > "$D/txt"; "$M" -s - "$D/txt" 2>/dev/null && r=1 || r=0; check $r "assinou um arquivo de texto"
# corpus: Mach-O do sistema, sem a assinatura da Apple e assinados ad-hoc pelos dois
n=0
for b in /usr/bin/* /bin/*; do
    [ $n -ge "$N" ] && break
    [ -f "$b" ] || continue
    case "$(head -c 4 "$b" | od -An -tx1 | tr -d ' ')" in cafebabe|cffaedfe) ;; *) continue ;; esac
    cp "$b" "$D/c"; codesign --remove-signature "$D/c" 2>/dev/null || continue
    same "$(basename "$b")" "$D/c"
    n=$((n + 1))
done
echo "codesign: $ok ok, $fails falha(s) ($n binários do sistema no corpus)"
[ "$fails" = 0 ]
