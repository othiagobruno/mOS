#!/bin/bash
# macOS: monta os dois testes desta pasta em MOS_TESTE_OUT (padrão build/swiftobjctest/locale-<arch>):
#  - LocaleTest.app (main.swift): Locale(identifier:) com en_US, en_US de novo (cache) e fr_FR, que abre outro bundle
#    da ICU; imprime "passos: N ..." e "passos: fim". Liga contra o libswiftFoundation de MOS_SWIFT_OBJC (padrão
#    build/swift/objc-arm64), com as mesmas opções do tools/test-foundation-fi.sh.
#  - MmapCmp.app (mmapcmp.c): FNV-1a do read contra o mmap (privado, compartilhado e janelas em 16 KiB) de arquivos
#    grandes; imprime "mmapcmp: N/N ok". Os caminhos vêm do argv (padrão: libicucore e libswiftFoundation).
# MOS_ARCH=arm64 (padrão; na VM roda pelo tradutor a64rt) ou x86_64.
# Na VM (QEMU/TCG, 1,5 GiB: MOS_HARNESS_MEM=1536 no snapshot): mande as dylibs Swift universais (com o
# FoundationInternationalization) para /usr/lib/swift, a libicucore universal para /usr/lib e o .app com
# `tools/mosctl.py --nome N enviar`, abra com `mosctl.py abrir /Aplicativos/X.app` e leia o serial.
# Caso registrado em docs/tradutor-arm64.md ("Locale fr_FR preso").
set -uo pipefail
root=$(cd "$(dirname "$0")/../../.." && pwd)
aqui=$root/userland/tests-swiftobjc/locale-arm64
fe=$(xcrun --find swift-frontend)
arch=${MOS_ARCH:-arm64}
case "$arch" in
    x86_64) st=x86_64-apple-macos26; ct=x86_64-apple-macos14; padrao=$root/build/swift/objc ;;
    arm64) st=arm64-apple-macos26; ct=arm64-apple-macos14; padrao=$root/build/swift/objc-arm64 ;;
    *) echo "locale-arm64: MOS_ARCH ${arch} desconhecida" >&2; exit 2 ;;
esac
objc=${MOS_SWIFT_OBJC:-$padrao}
sw=$objc/dylib/usr/lib/swift
t=${MOS_TESTE_OUT:-$root/build/swiftobjctest/locale-$arch}
mkdir -p "$t"; rm -rf "$t/mc" "$t"/*.app "$t/LocaleTest" "$t/LocaleTest.o" "$t/MmapCmp"
plist() {   # plist <dir Contents> <executável> <bundle id>
    cat > "$1/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>$2</string>
<key>CFBundleIdentifier</key><string>$3</string>
<key>CFBundleName</key><string>$2</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PL
}
"$fe" -frontend -c -target $st -resource-dir /tmp/mos-swift-resdir -module-name LocaleTest \
    -swift-version 5 -O -I "$objc" -I "$objc/overlays" -I "$root/.tools/swift-src/stdlib/public/SwiftShims/swift/shims" -module-cache-path "$t/mc" \
    -Xcc "-isystem$objc/sdk/include" -Xcc -nostdlibinc -Xcc -DMOS_SWIFT_OBJC=1 -Xcc -Wno-nullability-completeness \
    -Xcc -D__CLANG_TGMATH_H "$aqui/main.swift" -o "$t/LocaleTest.o" \
    > "$t/compilacao.txt" 2>&1 || { grep -m25 'error:' "$t/compilacao.txt"; echo "compilação FALHOU"; exit 1; }
libs=()
for b in libswiftCore libswift_Concurrency libswiftCoreFoundation libswiftDispatch libswiftFoundation \
         libswift_StringProcessing libswiftSynchronization; do
    [ -f "$sw/$b.dylib" ] && libs+=("$sw/$b.dylib")
done
xcrun clang -target $ct -o "$t/LocaleTest" "$t/LocaleTest.o" "${libs[@]}" \
    -Wl,-undefined,dynamic_lookup >> "$t/compilacao.txt" 2>&1 || { tail -20 "$t/compilacao.txt"; echo "link FALHOU"; exit 1; }
A=$t/LocaleTest.app/Contents; mkdir -p "$A/MacOS"; cp "$t/LocaleTest" "$A/MacOS/"; plist "$A" LocaleTest local.mos.teste.locale
xcrun clang -target $ct -O2 -Wall -o "$t/MmapCmp" "$aqui/mmapcmp.c" >> "$t/compilacao.txt" 2>&1 || { tail -20 "$t/compilacao.txt"; echo "mmapcmp FALHOU"; exit 1; }
A=$t/MmapCmp.app/Contents; mkdir -p "$A/MacOS"; cp "$t/MmapCmp" "$A/MacOS/"; plist "$A" MmapCmp local.mos.teste.mmapcmp
echo "ok: $t/LocaleTest.app $t/MmapCmp.app"
