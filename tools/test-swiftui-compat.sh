#!/bin/bash
# macOS: liga userland/tests-swiftobjc/swiftui-compat/main.swift (fatias de compatibilidade do SwiftUI) contra o
# SwiftUI.framework de MOS_SWIFT_OBJC (padrão build/swift/objc) e monta SwiftUICompatTest.app em MOS_TESTE_OUT.
# Roda na VM: mande o framework, as dylibs de /usr/lib/swift e o .app com `tools/mosctl.py enviar`, abra com
# `mosctl.py abrir /Aplicativos/SwiftUICompatTest.app` e leia "swiftui-compat: N/N ok" no serial.
set -uo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
fe=$(xcrun --find swift-frontend)
zig=${MOS_ZIG:-$(command -v zig)}
objc=${MOS_SWIFT_OBJC:-$root/build/swift/objc}
dy=$objc/dylib; sw=$dy/usr/lib/swift; sui=$objc/swiftui
fw=$dy/System/Library/Frameworks/SwiftUI.framework/Versions/A/SwiftUI
cmb=$dy/System/Library/Frameworks/Combine.framework/Versions/A/Combine
t=${MOS_TESTE_OUT:-$root/build/swiftobjctest/swiftui-compat}
mkdir -p $t; rm -rf $t/mc $t/SwiftUICompatTest $t/SwiftUICompatTest.o
python3 - "$sui/OpenSwiftUI/OpenSwiftUI.rsp" "$t/t.rsp" "$sui" "$t" "$root/userland/tests-swiftobjc/swiftui-compat/main.swift" <<'EOF'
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
out += ['-c', '-I', sui + '/OpenSwiftUI', '-module-name', 'SwiftUICompatTest', '-module-cache-path', t + '/mc', main, '-o', t + '/SwiftUICompatTest.o']
open(dst, 'w').write('\n'.join(out) + '\n')
EOF
"$fe" -frontend @$t/t.rsp > $t/compilacao.txt 2>&1 || { grep -m25 'error:' $t/compilacao.txt; echo "compilação FALHOU"; exit 1; }
ln -sfn $fw $t/SwiftUI-link.dylib; libs=($t/SwiftUI-link.dylib)
[ -f $cmb ] && { ln -sfn $cmb $t/Combine-link.dylib; libs+=($t/Combine-link.dylib); }
for b in libswiftCore libswift_Concurrency libswiftCoreFoundation libswiftCoreGraphics \
         libswiftDispatch libswiftFoundation libswift_StringProcessing libswiftObservation; do
    [ -f $sw/$b.dylib ] && libs+=($sw/$b.dylib)
done
xcrun clang -target x86_64-apple-macos14 -o $t/SwiftUICompatTest $t/SwiftUICompatTest.o "${libs[@]}" -Wl,-undefined,dynamic_lookup >> $t/compilacao.txt 2>&1 \
  || { tail -20 $t/compilacao.txt; echo "link FALHOU"; exit 1; }
ls -l $t/SwiftUICompatTest
A=$t/SwiftUICompatTest.app/Contents; mkdir -p $A/MacOS; cp $t/SwiftUICompatTest $A/MacOS/
cat > $A/Info.plist <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>SwiftUICompatTest</string>
<key>CFBundleIdentifier</key><string>local.mos.teste.swiftuicompat</string>
<key>CFBundleName</key><string>SwiftUICompatTest</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PL
echo "ok: $t/SwiftUICompatTest.app"
