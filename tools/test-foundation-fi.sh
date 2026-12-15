#!/bin/bash
# macOS: liga userland/tests-swiftobjc/foundation-fi/main.swift (o FoundationInternationalization do Foundation Swift:
# formatos de número, data, duração, lista e tamanho, leitura de números, Locale/Calendar pela ICU) contra o
# libswiftFoundation de MOS_SWIFT_OBJC (padrão build/swift/objc) e monta FoundationFITest.app em MOS_TESTE_OUT.
# Roda na VM: mande o libswiftFoundation, a libicucore e o .app com `tools/mosctl.py enviar`, abra com
# `mosctl.py abrir /Aplicativos/FoundationFITest.app` e leia "foundation-fi: N/N ok" no serial. O mesmo main.swift
# compilado com o swiftc do Xcode dá as respostas do Foundation do macOS.
set -uo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
unset SDKROOT
fe=${SWIFTC:-$(xcrun --sdk macosx --find swift-frontend)}
# MOS_ARCH=arm64: a fatia arm64 (objc-arm64), que na VM roda pelo tradutor a64rt
case "${MOS_ARCH:-x86_64}" in
    x86_64) st=x86_64-apple-macos26; ct=x86_64-apple-macos14; padrao=${MOS_SWIFT_BUILD:-$root/build/swift}/objc ;;
    arm64) st=arm64-apple-macos26; ct=arm64-apple-macos14; padrao=${MOS_SWIFT_BUILD:-$root/build/swift}/objc-arm64 ;;
    *) echo "test-foundation-fi: MOS_ARCH ${MOS_ARCH} desconhecida" >&2; exit 2 ;;
esac
objc=${MOS_SWIFT_OBJC:-$padrao}
sw=$objc/dylib/usr/lib/swift
t=${MOS_TESTE_OUT:-$root/build/swiftobjctest/foundation-fi-${MOS_ARCH:-x86_64}}
mkdir -p "$t"; rm -rf "$t/mc" "$t/FoundationFITest" "$t/FoundationFITest.o"
# as mesmas opções de importação do build_mod do tools/build-swift-foundation-objc.sh
"$fe" -frontend -c -target $st -resource-dir "$objc/tmp/resdir" -module-name FoundationFITest \
    -swift-version 5 -O -I "$objc" -I "$objc/overlays" -I "$root/.tools/swift-src/stdlib/public/SwiftShims/swift/shims" -module-cache-path "$t/mc" \
    -Xcc "-isystem$objc/sdk/include" -Xcc -nostdlibinc -Xcc -DMOS_SWIFT_OBJC=1 -Xcc -Wno-nullability-completeness \
    -Xcc -D__CLANG_TGMATH_H "$root/userland/tests-swiftobjc/foundation-fi/main.swift" -o "$t/FoundationFITest.o" \
    > "$t/compilacao.txt" 2>&1 || { grep -m25 'error:' "$t/compilacao.txt"; echo "compilação FALHOU"; exit 1; }
libs=()
for b in libswiftCore libswift_Concurrency libswiftCoreFoundation libswiftDispatch libswiftFoundation \
         libswift_StringProcessing libswiftSynchronization; do
    [ -f "$sw/$b.dylib" ] && libs+=("$sw/$b.dylib")
done
xcrun --sdk macosx clang -target $ct -o "$t/FoundationFITest" "$t/FoundationFITest.o" "${libs[@]}" \
    -Wl,-undefined,dynamic_lookup >> "$t/compilacao.txt" 2>&1 || { tail -20 "$t/compilacao.txt"; echo "link FALHOU"; exit 1; }
A=$t/FoundationFITest.app/Contents; mkdir -p "$A/MacOS"; cp "$t/FoundationFITest" "$A/MacOS/"
cat > "$A/Info.plist" <<'PL'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>FoundationFITest</string>
<key>CFBundleIdentifier</key><string>local.mos.teste.foundationfi</string>
<key>CFBundleName</key><string>FoundationFITest</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PL
echo "ok: $t/FoundationFITest.app"
