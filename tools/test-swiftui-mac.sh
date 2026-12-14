#!/bin/bash
# macOS: liga userland/tests-swiftobjc/swiftui/main.swift (as asserções do test-swiftui.sh, que só roda no Linux) contra o
# SwiftUI.framework de MOS_SWIFT_OBJC (padrão build/swift/objc) e monta SwiftUITeste.app em MOS_TESTE_OUT.
# Roda na VM: mande o framework e o .app com `tools/mosctl.py enviar` (o binário e o Info.plist), abra com
# `mosctl.py abrir /Aplicativos/SwiftUITeste.app` e leia "swiftui: N/N ok" no serial.
# MOS_ARCH=arm64 monta o app para o tradutor, em uma saída separada.
exec bash "$(dirname "$0")/build-swiftui-test.sh" mac
