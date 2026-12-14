# OSLog do projeto Swift

Protótipo das APIs de log novas (`OSLogMessage`, `OSLogInterpolation`, `OSLogArguments`, `OSLogPrivacy`, formatos de
inteiro, ponto flutuante e string). Copiado de `stdlib/private/OSLog` da tag `swift-6.4.2-RELEASE` (o
`.tools/swift-src` do build). Licença: Apache 2.0 com Runtime Library Exception (`LICENSE.txt`).

O layout dos tipos `@frozen` é o mesmo do overlay `os` do SDK do macOS: os mesmos campos, na mesma ordem. Um app
compilado com o SDK embute esse código (`@_transparent`) e monta sozinho o buffer de argumentos. Por isso a cópia
precisa manter o layout.

- Os 10 arquivos são cópia sem mudança. O `OSLogTestHelper.swift` do protótipo ficou de fora.
- Entram no overlay `os` (`tools/build-libswift-real.sh`), com `userland/sdk/swift-objc/os/OSLogInternal.swift`. Esse
  arquivo, que é do mOS, leva a mensagem pronta ao `_os_log_impl` e ao `_os_signpost_emit_with_name_impl` do libSystem
  (`userland/libsystem/oslog.c`).
