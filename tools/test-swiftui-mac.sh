#!/bin/bash
# macOS: liga userland/tests-swiftobjc/swiftui/main.swift (as asserções do test-swiftui.sh, que só roda no Linux) contra o
# SwiftUI.framework de MOS_SWIFT_OBJC (padrão build/swift/objc) e monta SwiftUITeste.app em MOS_TESTE_OUT.
# Roda na VM: mande o framework e o .app com `tools/mosctl.py enviar` (o binário e o Info.plist), abra com
# `mosctl.py abrir /Aplicativos/SwiftUITeste.app` e leia "swiftui: N/N ok" no serial.
# MOS_ARCH=arm64 monta o app para o tradutor, em uma saída separada.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
fe=$(xcrun --find swift-frontend)
arch=${MOS_ARCH:-x86_64}
case "$arch" in
    x86_64) sufixo= ;;
    arm64) sufixo=-arm64 ;;
    *) echo "Arquitetura desconhecida: $arch" >&2; exit 2 ;;
esac
objc=${MOS_SWIFT_OBJC:-${MOS_SWIFT_BUILD:-$root/build/swift}/objc$sufixo}
dy=$objc/dylib; sw=$dy/usr/lib/swift; sui=$objc/swiftui
fw=$dy/System/Library/Frameworks/SwiftUI.framework/Versions/A/SwiftUI
cmb=$dy/System/Library/Frameworks/Combine.framework/Versions/A/Combine
t=${MOS_TESTE_OUT:-$root/build/swiftobjctest/swiftui-mac$sufixo}
mkdir -p $t; rm -rf $t/mc $t/SwiftUITeste $t/SwiftUITeste.o
python3 - "$sui/OpenSwiftUI/OpenSwiftUI.rsp" "$t/t.rsp" "$sui" "$t" "$root/userland/tests-swiftobjc/swiftui/main.swift" "$arch" <<'EOF'
import sys
src, dst, sui, t, main = sys.argv[1:6]
dwa = {'-emit-module-path', '-o', '-module-name', '-module-abi-name', '-package-name', '-module-cache-path'}
drop = {'-c', '-parse-as-library', '-enable-library-evolution', '-experimental-spi-only-imports', '-typecheck'}
out, skip = [], False
for line in open(src).read().split('\n'):
    x = line.strip()
    if skip: skip = False; continue
    if not x or x in drop or x.strip('"').endswith('.swift'): continue
    if x in dwa: skip = True; continue
    out.append(x)
out += ['-c', '-I', sui + '/OpenSwiftUI', '-module-name', 'SwiftUITeste', '-module-cache-path', t + '/mc', main, '-o', t + '/SwiftUITeste.o']
if '-target' not in out or out[out.index('-target') + 1].strip('"').split('-')[0] != sys.argv[6]:
    sys.exit('A arquitetura do módulo SwiftUI diverge de MOS_ARCH: ' + src)
open(dst, 'w').write('\n'.join(out) + '\n')
EOF
"$fe" -frontend @$t/t.rsp > $t/compilacao.txt 2>&1 || { grep -m25 'error:' $t/compilacao.txt; echo "compilação FALHOU"; exit 1; }
ln -sfn $fw $t/SwiftUI-link.dylib; libs=($t/SwiftUI-link.dylib)
[ -f $cmb ] && { ln -sfn $cmb $t/Combine-link.dylib; libs+=($t/Combine-link.dylib); }
for b in libswiftCore libswift_Concurrency libswiftCoreFoundation libswiftCoreGraphics \
         libswiftDispatch libswiftFoundation libswift_StringProcessing libswiftObservation; do
    [ -f $sw/$b.dylib ] && libs+=($sw/$b.dylib)
done
xcrun clang -target "$arch-apple-macos14" -o $t/SwiftUITeste $t/SwiftUITeste.o "${libs[@]}" -Wl,-undefined,dynamic_lookup >> $t/compilacao.txt 2>&1 \
  || { tail -20 $t/compilacao.txt; echo "link FALHOU"; exit 1; }
ls -l $t/SwiftUITeste
A=$t/SwiftUITeste.app/Contents; mkdir -p $A/MacOS; cp $t/SwiftUITeste $A/MacOS/
cat > $A/Info.plist <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>SwiftUITeste</string>
<key>CFBundleIdentifier</key><string>local.mos.teste.swiftuiteste</string>
<key>CFBundleName</key><string>SwiftUITeste</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PL
echo "ok: $t/SwiftUITeste.app"
