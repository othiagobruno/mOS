#!/bin/bash
# macOS: monta o caso mínimo do rendezvous Mach + handshake do canal Mojo (rzv.c) em MOS_TESTE_OUT
# (padrão build/swiftobjctest/rendezvous), um Rzv-<arch>.app por arquitetura (arm64 e x86_64; MOS_ARCHS muda a lista).
# No host: build/swiftobjctest/rendezvous/Rzv-arm64.app/Contents/MacOS/Rzv (RZV_ORDEM=antes para o handshake antes
# do rendezvous). Na VM: `tools/mosctl.py --nome N enviar` o .app, `mosctl.py abrir [--env RZV_ORDEM=antes] <.app>`
# e leia as linhas "rzv:" no serial ("rzv: PASS" no fim). O arm64 roda pelo tradutor a64rt.
# Caso registrado em docs/tradutor-arm64.md ("Rendezvous Mach e canal Mojo").
set -euo pipefail
root=$(cd "$(dirname "$0")/../../.." && pwd)
aqui=$root/userland/tests-swiftobjc/rendezvous
t=${MOS_TESTE_OUT:-$root/build/swiftobjctest/rendezvous}
mkdir -p "$t"
for arch in ${MOS_ARCHS:-arm64 x86_64}; do
    A=$t/Rzv-$arch.app/Contents
    rm -rf "$t/Rzv-$arch.app"; mkdir -p "$A/MacOS"
    xcrun clang -target $arch-apple-macos14 -O2 -Wall -Wno-multichar -o "$A/MacOS/Rzv" "$aqui/rzv.c" -lbsm
    cat > "$A/Info.plist" <<PL
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Rzv</string>
<key>CFBundleIdentifier</key><string>local.mos.teste.rzv-$arch</string>
<key>CFBundleName</key><string>Rzv</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PL
    echo "ok: $t/Rzv-$arch.app"
done
