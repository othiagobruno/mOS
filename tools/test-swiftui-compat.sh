#!/bin/bash
# macOS: liga userland/tests-swiftobjc/swiftui-compat/main.swift (fatias de compatibilidade do SwiftUI) contra o
# SwiftUI.framework de MOS_SWIFT_OBJC (padrão build/swift/objc) e monta SwiftUICompatTest.app em MOS_TESTE_OUT.
# Roda na VM: mande o framework, as dylibs de /usr/lib/swift e o .app com `tools/mosctl.py enviar`, abra com
# `mosctl.py abrir /Aplicativos/SwiftUICompatTest.app` e leia "swiftui-compat: N/N ok" no serial.
# MOS_ARCH=arm64 monta o app para o tradutor, em uma saída separada.
exec bash "$(dirname "$0")/build-swiftui-test.sh" compat
