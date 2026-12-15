#!/bin/bash
# Monta as suítes de SwiftUI no Mac a partir dos mesmos módulos e opções do framework.
# Uso: MOS_ARCH=arm64 bash tools/build-swiftui-test.sh mac|rolagem|compat
set -euo pipefail
case "${1:-}" in
    mac)     fonte=swiftui;         app=SwiftUITeste;       id=swiftuiteste ;;
    rolagem) fonte=swiftui-rolagem; app=SwiftUIRolagemTest; id=swiftuirolagem ;;
    compat)  fonte=swiftui-compat;  app=SwiftUICompatTest;  id=swiftuicompat ;;
    *) echo "uso: $0 mac|rolagem|compat" >&2; exit 2 ;;
esac
root=$(cd "$(dirname "$0")/.." && pwd)
unset SDKROOT
fe=${SWIFTC:-$(xcrun --sdk macosx --find swift-frontend)}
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
t=${MOS_TESTE_OUT:-$root/build/swiftobjctest/swiftui-$1$sufixo}
mkdir -p "$t"
rm -rf "$t/mc"
python3 - "$sui/OpenSwiftUI/OpenSwiftUI.rsp" "$t/t.rsp" "$sui" "$t" "$root/userland/tests-swiftobjc/$fonte/main.swift" "$arch" "$app" <<'EOF'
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
out += ['-c', '-I', sui + '/OpenSwiftUI', '-module-name', sys.argv[7], '-module-cache-path', t + '/mc', main, '-o', t + '/' + sys.argv[7] + '.o']
if '-target' not in out or out[out.index('-target') + 1].strip('"').split('-')[0] != sys.argv[6]:
    sys.exit('A arquitetura do módulo SwiftUI diverge de MOS_ARCH: ' + src)
open(dst, 'w').write('\n'.join(out) + '\n')
EOF
if ! "$fe" -frontend "@$t/t.rsp" > "$t/compilacao.txt" 2>&1; then
    tail -30 "$t/compilacao.txt" >&2
    exit 1
fi
ln -sfn "$fw" "$t/SwiftUI-link.dylib"
libs=("$t/SwiftUI-link.dylib")
if [ -f "$cmb" ]; then
    ln -sfn "$cmb" "$t/Combine-link.dylib"
    libs+=("$t/Combine-link.dylib")
fi
for b in libswiftCore libswift_Concurrency libswiftCoreFoundation libswiftCoreGraphics \
         libswiftDispatch libswiftFoundation libswift_StringProcessing libswiftObservation; do
    [ -f "$sw/$b.dylib" ] && libs+=("$sw/$b.dylib")
done
xcrun --sdk macosx clang -target "$arch-apple-macos14" -o "$t/$app" "$t/$app.o" "${libs[@]}" -Wl,-undefined,dynamic_lookup >> "$t/compilacao.txt" 2>&1 \
  || { tail -20 "$t/compilacao.txt" >&2; exit 1; }
A=$t/$app.app/Contents
mkdir -p "$A/MacOS"
cp "$t/$app" "$A/MacOS/"
cat > "$A/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>$app</string>
<key>CFBundleIdentifier</key><string>local.mos.teste.$id</string>
<key>CFBundleName</key><string>$app</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PL
echo "ok: $t/$app.app"
