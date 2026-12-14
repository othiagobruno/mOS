#!/bin/bash
# mOS — recursos selados (userland/libsystem/secres_core.inc) contra o SecStaticCodeCheckValidity do macOS.
# Uso: bash tools/secrestest.sh [pasta-de-saída]. Imprime "secres ...: N ok, 0 falha(s)".
# macOS (Darwin): monta um .app assinado ad hoc com recursos, link, .lproj, executável auxiliar e um framework
# aninhado, faz uma variante adulterada para cada regra (arquivo trocado, apagado, acrescentado, link trocado, código
# aninhado trocado ou sem assinatura, CodeResources mexido, dados depois da assinatura, arquivo na raiz do .app) e
# compara o resultado do mOS com o do macOS em três modos (padrão, kSecCSDoNotValidateResources e
# kSecCSStrictValidate|kSecCSCheckNestedCode). Depois faz o mesmo nos apps de /Applications que couberem no tempo
# (MOS_SECRES_APPS=0 desliga), e compara o SecTaskGetCodeSignStatus/SecTaskCopySigningIdentifier de um programa
# assinado de cinco jeitos. Fora do macOS: só os casos de unidade (regex e plist).
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$(mktemp -d)}
mkdir -p "$OUT"
CC=${CC:-cc}
if [ "$(uname -s)" != Darwin ]; then
    "$CC" -O2 -Wall -Wno-unused-function -DMOS_HOST_TEST -DSEM_ORACULO -I"$ROOT/tools" -I"$ROOT/kernel/include" \
        "$ROOT/tools/secrestest.c" "$ROOT/kernel/net/crypto.c" -o "$OUT/secrestest"
    "$OUT/secrestest"
    exit 0
fi
"$CC" -O2 -Wall -Wno-unused-function -DMOS_HOST_TEST -I"$ROOT/tools" -I"$ROOT/kernel/include" \
    "$ROOT/tools/secrestest.c" "$ROOT/tools/secrestest_oraculo.c" "$ROOT/kernel/net/crypto.c" \
    -framework Security -framework CoreFoundation -o "$OUT/secrestest"

F="$OUT/fix"
rm -rf "$F"; mkdir -p "$F"
printf 'int main(void){return 0;}\n' > "$F/m.c"
printf 'int main(void){return 1;}\n' > "$F/m2.c"
printf 'int f(void){return 3;}\n' > "$F/l.c"
A="$F/A.app"
mkdir -p "$A/Contents/MacOS" "$A/Contents/Resources/en.lproj" "$A/Contents/Resources/sub" "$A/Contents/Frameworks"
clang -arch x86_64 -arch arm64 -o "$A/Contents/MacOS/T" "$F/m.c"
clang -arch x86_64 -arch arm64 -o "$A/Contents/MacOS/helper" "$F/m.c"
cat > "$A/Contents/Info.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>CFBundleExecutable</key><string>T</string>
<key>CFBundleIdentifier</key><string>mos.teste.res</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>
P
echo a > "$A/Contents/Resources/a.txt"
echo s > "$A/Contents/Resources/sub/s.txt"
echo loc > "$A/Contents/Resources/en.lproj/L.strings"
ln -s a.txt "$A/Contents/Resources/link"
echo x > "$A/Contents/Resources/.DS_Store"
# framework aninhado com Versions/A, Info.plist binário e um recurso
FW="$A/Contents/Frameworks/X.framework"
mkdir -p "$FW/Versions/A/Resources"
clang -arch x86_64 -arch arm64 -dynamiclib -install_name @rpath/X.framework/Versions/A/X -o "$FW/Versions/A/X" "$F/l.c"
cat > "$FW/Versions/A/Resources/Info.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>CFBundleExecutable</key><string>X</string>
<key>CFBundleIdentifier</key><string>mos.teste.fw</string><key>CFBundlePackageType</key><string>FMWK</string></dict></plist>
P
plutil -convert binary1 "$FW/Versions/A/Resources/Info.plist"
echo r > "$FW/Versions/A/Resources/r.txt"
ln -s A "$FW/Versions/Current"
ln -s Versions/Current/X "$FW/X"
ln -s Versions/Current/Resources "$FW/Resources"
clang -arch x86_64 -dynamiclib -o "$A/Contents/Frameworks/liby.dylib" "$F/l.c"
codesign -f -s - "$A/Contents/MacOS/helper" 2>/dev/null
codesign -f -s - "$A/Contents/Frameworks/liby.dylib" 2>/dev/null
codesign -f -s - "$FW" 2>/dev/null
codesign -f -s - "$A" 2>/dev/null

v() { rm -rf "$F/$1.app"; cp -R "$A" "$F/$1.app"; echo "$F/$1.app/Contents"; }
c=$(v troca);        echo b > "$c/Resources/a.txt"
c=$(v apaga);        rm "$c/Resources/a.txt"
c=$(v acresc);       echo n > "$c/Resources/novo.txt"
c=$(v acresc_sub);   mkdir -p "$c/Resources/sub2"; echo q > "$c/Resources/sub2/q"
c=$(v sem_opc);      rm "$c/Resources/en.lproj/L.strings"
c=$(v opc_troca);    echo z > "$c/Resources/en.lproj/L.strings"
c=$(v opc_acresc);   echo z > "$c/Resources/en.lproj/extra.strings"
c=$(v locversion);   echo z > "$c/Resources/en.lproj/locversion.plist"
c=$(v link);         rm "$c/Resources/link"; ln -s sub "$c/Resources/link"
c=$(v link_arq);     rm "$c/Resources/link"; echo a > "$c/Resources/link"
c=$(v dsstore);      echo y > "$c/Resources/sub/.DS_Store"
c=$(v pkginfo);      echo APPL > "$c/PkgInfo"
c=$(v topo);         echo z > "$c/top.txt"
c=$(v macos_txt);    echo z > "$c/MacOS/notas.txt"
c=$(v vazio);        mkdir "$c/Resources/vazio"
c=$(v raiz);         echo z > "$c/../raiz.txt"
c=$(v aux_cola);     printf 'x' >> "$c/MacOS/helper"
c=$(v aux_pagina);   printf '\x90' | dd of="$c/MacOS/helper" bs=1 seek=1000 conv=notrunc 2>/dev/null
c=$(v aux_outro);    clang -arch x86_64 -o "$c/MacOS/helper" "$F/m2.c"; codesign -f -s - "$c/MacOS/helper" 2>/dev/null
c=$(v aux_nu);       clang -arch x86_64 -o "$c/MacOS/helper" "$F/m2.c"
c=$(v aux_some);     rm "$c/MacOS/helper"
c=$(v dylib_outro);  clang -arch x86_64 -dynamiclib -o "$c/Frameworks/liby.dylib" "$F/m2.c" 2>/dev/null || clang -arch x86_64 -dynamiclib -o "$c/Frameworks/liby.dylib" "$F/l.c" -Wl,-current_version,2; codesign -f -s - "$c/Frameworks/liby.dylib" 2>/dev/null
c=$(v fw_recurso);   echo mexido > "$c/Frameworks/X.framework/Versions/A/Resources/r.txt"
c=$(v fw_acresc);    echo novo > "$c/Frameworks/X.framework/Versions/A/Resources/novo.txt"
c=$(v fw_bundle);    mkdir -p "$c/Frameworks/Y.framework"; echo y > "$c/Frameworks/Y.framework/y"
c=$(v cr_some);      rm "$c/_CodeSignature/CodeResources"
c=$(v cr_mexe);      printf ' ' >> "$c/_CodeSignature/CodeResources"
c=$(v principal);    printf '\x90' | dd of="$c/MacOS/T" bs=1 seek=20000 conv=notrunc 2>/dev/null
c=$(v masreceipt);   mkdir -p "$c/_MASReceipt"; echo r > "$c/_MASReceipt/receipt"

"$OUT/secrestest" "$A" "$F"/*.app "$FW" "$A/Contents/MacOS/helper" /bin/ls /usr/bin/true

# SecTask do próprio processo: um programa que se pergunta o status e o identificador, assinado de vários jeitos
cat > "$F/task.c" <<'C'
#include <Security/Security.h>
#include <dlfcn.h>
#include <stdio.h>
int main(void) {
    uint32_t (*st)(SecTaskRef) = (uint32_t (*)(SecTaskRef))dlsym(RTLD_DEFAULT, "SecTaskGetCodeSignStatus");
    SecTaskRef t = SecTaskCreateFromSelf(0);
    CFStringRef id = SecTaskCopySigningIdentifier(t, 0);
    char b[256] = "(null)";
    if (id) CFStringGetCString(id, b, sizeof b, kCFStringEncodingUTF8);
    printf("%x %s\n", st ? st(t) : 0, b);
    return 0;
}
C
cat > "$F/gta.plist" <<'P'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
P
clang -o "$F/task" "$F/task.c" -framework Security -framework CoreFoundation
for v in linker adhoc runtime gta lv; do
    cp "$F/task" "$F/task_$v"
    case $v in
    adhoc) codesign -f -s - -i mos.t.adhoc "$F/task_$v" 2>/dev/null ;;
    runtime) codesign -f -s - -o runtime -i mos.t.runtime "$F/task_$v" 2>/dev/null ;;
    gta) codesign -f -s - -o runtime --entitlements "$F/gta.plist" -i mos.t.gta "$F/task_$v" 2>/dev/null ;;
    lv) codesign -f -s - -o library,kill,hard -i mos.t.lv "$F/task_$v" 2>/dev/null ;;
    esac
    read -r st id < <("$F/task_$v")
    "$OUT/secrestest" --task "$F/task_$v" "$st" "$id"
done
if [ "${MOS_SECRES_APPS:-1}" = 0 ]; then exit 0; fi
# apps instalados (até 8, os menores primeiro; os do sistema que são links também valem)
APPS=()
while IFS= read -r a; do APPS+=("$a"); done < <(
    for a in /Applications/*.app /System/Applications/Calculator.app /System/Applications/TextEdit.app; do
        [ -d "$a" ] && printf '%s\t%s\n' "$(du -sk "$a" 2>/dev/null | cut -f1)" "$a"
    done | sort -n | head -8 | cut -f2)
if [ ${#APPS[@]} -gt 0 ]; then "$OUT/secrestest" "${APPS[@]}"; fi
