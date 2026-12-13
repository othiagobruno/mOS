# Runtime arm64 completo: plano e estado (frente 16, Sergio)

Meta: um app macOS só-arm64 roda de ponta a ponta no mOS. O processo traduzido é inteiro arm64 (`docs/tradutor-arm64.md`,
"Por que o processo inteiro é arm64"): a "ponte" para os frameworks não é um thunk arm64→x86_64 por função (sem a
assinatura não há conversão correta de variádicos, HFA, `x8`, blocks e callbacks), é **cada biblioteca que o mOS instala
ter fatia arm64 com a ABI da Apple**. O carregador (`kernel/compat/macho.c`, `pick_slice`) escolhe a fatia do processo.

Divisão combinada com a Paula (carregador `macho.c`, `a64/`, `a64rt/`, coordenação ARM64) e a Carolina (ISA e JIT):
o que segue é desta frente.

## Levantamento (15 nov. 2026, `origin/main` 6a8ed98)

O que já existe e não é desta frente refazer: `a64rt` (processo, threads, sinais, `MAP_JIT`), página guest de 16 KiB
(`docs/pagesize-arm64.md`), fat/fat64 e arm64e no carregador, `tools/build-libsystem-arm64.sh` no `tools/build.sh`
(Paula, 7183fc9), testes `tools/a64rt-testes.sh` (machotest) e `tools/a64rt-teste-vm.sh` (VM).

`tools/verificar-imagem-arm64.py --relatorio` na ESP Linux mais recente do clone principal (`build/linux-a64/esp`):
**55 bibliotecas Mach-O do sistema, 53 sem fatia arm64**. Só o libSystem arm64 e o a64rt estavam certos.

| Grupo | Sem fatia arm64 hoje | Onde é gerado no Linux |
|---|---|---|
| `/usr/lib` | `libc++.1.dylib`, `libz.1.dylib`, `libcurl.4.dylib`, `libxml2.2.dylib` (e `libsqlite3.dylib`, `libcompression.dylib`, `libicucore.A.dylib` nem entram no build Linux com as duas fatias) | `build-libcxx.sh`, `build-libz.sh`, `build-sqlite.sh`, `build-libcurl.sh`, `build-libxml2.sh` |
| Swift `/usr/lib/swift` | as 31 `libswift*.dylib` | `build-libswift-real.sh`, `stage-libswift.sh` |
| Frameworks ObjC/Swift | AudioToolbox, CloudKit, Collaboration, Combine, CoreData, CoreImage, CryptoKit, ExtensionFoundation, ExtensionKit, FinderSync, ImageIO, NaturalLanguage, QuickLookUI, SecurityInterface, ServiceManagement, WebKit, UIKit (iOSSupport) | `build-frameworks-objc.sh`, `build-swift-combine.sh`, `build-coreimage.sh`, `build-cryptokit-macho.sh`, WebKit direto no `build.sh` |
| libSystem arm64 | fontes com a convenção Swift do x86 escrita à mão fora do arm64 (`X86_SWIFTCC` em `build-libsystem-arm64.sh`: `swiftui_*.c`, `string_fdn.c`, `foundation_swift_data.c`, `combine_link.c`, `combine_meta.c`, `combine_meta.S`) | — |

Achados no carregador, repassados à Paula (dona do `macho.c`): num universal com arm64 **e** arm64e, `pick_slice` fica
com a última fatia da tabela; deveria preferir arm64 puro. **Corrigido em 2026-12-13** (`kernel/compat/macho.c`,
`pick_slice`): a fatia arm64 pura ganha da arm64e (`cpusubtype & 0xFFFFFF == 2`) em qualquer ordem da tabela, e o
nome "arm64e" entra na lista de arquiteturas do aviso. Verificado só compilando o `macho.c` com as flags do kernel
(`zig cc -target x86_64-uefi-msvc`, sem aviso); não rodou na VM.

## Plano

1. **Ferramentas** (feito neste PR): `tools/lipo-mos.py` (o `lipo-mos.ps1` para o Linux: cria, `--info`, `--archs`,
   `--thin`; fatia arm64 alinhada a 16 KiB), `tools/verificar-imagem-arm64.py` (falha se uma biblioteca do sistema
   não tem arm64 ou se uma dependência da fatia arm64 não resolve) e o teste `tools/arm64-imagem-teste.sh`.
2. **`/usr/lib` universal no build Linux**: `-Arch`/`ARCH` arm64 nos scripts `.sh` e lipo com o `lipo-mos.py`;
   libsqlite3, libcompression e ICU com as duas fatias.
3. **Swift arm64 no Linux**: as `libswift*` com fatia arm64 (o `tools/build-swift-arm64.ps1` faz no Windows) e
   Combine/SwiftUI/UIKit.
4. **Frameworks**: fatia arm64 de cada framework da tabela, pelo mesmo script que gera o x86_64.
### Convenção Swift: o que o compilador real diz (15 nov.)

Conferido com `.tools/swift-6.4.2/usr/bin/swift-frontend -emit-ir -parse-stdlib` para x86_64 e arm64 (mesmo IR,
só muda o registrador): método não-mutating de struct/enum leva `self` expandido nos **últimos argumentos normais**
(1 ou 2 palavras, sem `swiftself`); método de classe, `mutating` e witness genérico levam `self` (ou o ponteiro) em
`swiftself` (r13 / x20); init e `static` não têm `self`. Erro em `swifterror` (r12 / x21), resultado indireto em
rax / x8, retorno até 4 palavras em rax..r8 / x0..x3. No libSystem arm64 as entradas novas usam
`__attribute__((swiftcall))` + `swift_context`/`swift_error_result` (testado no triplo `arm64-apple-macos11-elf`:
self em x20, erro em x21, retorno de 4 palavras em x0..x3), não asm à mão.

Achado repassado ao Eduardo (dono): várias pontes x86 de `string_fdn.c`/`foundation_swift_data.c` leem r13/r14
onde o Swift passa a String/Data em rdi/rsi (`String(format:)`, `data(using:)`, `_bridgeToObjectiveC`), e o
`String(format:)` só trata um número e um texto. Por isso o arm64 **não** copia essas pontes: os símbolos
`$sSS10Foundation…`/`$s10Foundation4Data…` do processo arm64 vêm do Swift Foundation real arm64 (item 3,
combinando com a Fernanda o `build-libswift-real.sh` com `MOS_ARCH=arm64`). Os `swiftui_*.c` e `combine_*`
seguem a mesma decisão depois de conferir contra o SwiftUI/Combine arm64 (Ricardo).

5. **Convenção Swift arm64 no libSystem**: os fontes de `X86_SWIFTCC` com a versão arm64 (self `x20`, erro `x21`,
   resultado indireto `x8`, retorno `x0..x3`, `d0..d3`) e fora da lista nos dois scripts (`.sh` e `.ps1`).
6. **`tools/build.sh`**: `verificar-imagem-arm64.py` sem `--relatorio` no fim, para a imagem não sair sem as fatias.
7. **Build final** (uma vez, pela fila): ESP com 0 problemas no verificador; `tools/a64rt-teste-vm.sh` com binário arm64
   real.

## Testes

```
tools/arm64-imagem-teste.sh                                   # lipo + verificador, dylibs reais do zig
python3 -I tools/verificar-imagem-arm64.py --relatorio <esp>  # lacunas de uma ESP
```

## Estado

| Item | Estado |
|---|---|
| 1. Ferramentas | pronto, `tools/arm64-imagem-teste.sh`: 11 verificações ok |
| 2. `/usr/lib` universal | pronto no `tools/build.sh`: libc++, libz, libsqlite3, libcurl e libxml2 com x86_64 + arm64 (`MOS_ARCH=arm64` nos scripts). As quatro fatias arm64 novas compilaram neste Linux; libicucore (`tools/build-icu.sh`, `MOS_ARCH=arm64`, 445 fontes compilados aqui) também universal; libcompression fica com o libSystem |
| 3. Swift arm64 | runtime pronto: `build-libswift-real.sh` com `MOS_ARCH=arm64` compilou aqui a stdlib, 89 fontes do runtime C++ e as 19 dylibs (Core 8,9 MB, _Concurrency, Dispatch, Darwin, ObjectiveC, os, Metal, overlays), com as checagens do script. `build-swift-foundation-objc.sh` e `build-swift-combine.sh` aceitam `MOS_ARCH=arm64`; o `tools/build.sh` roda as três e junta na ESP |
| 4. Frameworks arm64 | parte ObjC/C pronta no `tools/build.sh` (`MOS_ARCH=arm64` no `build-frameworks-objc.sh` e no `build-coreimage.sh`, `lipo-mos.py --arvore` na ESP): 19 frameworks compilaram em arm64 aqui (AudioToolbox, CloudKit, Collaboration, CoreData, CoreImage, FinderSync, NaturalLanguage, Photos, PhotosUI, QuickLookUI, SecurityInterface, ServiceManagement, StoreKit, UIKit, Virtualization, WebKit...). Falta o que é Swift: ExtensionFoundation, ExtensionKit, overlays de CoreData/NaturalLanguage, Combine e CryptoKit (dependem do item 3) |
| 5. swiftcc arm64 no libSystem | parcial (conferido em 2026-12-13 no `tools/build-libsystem-arm64.sh`): o `X86_SWIFTCC` só tem `combine_link.c`, `combine_meta.c` e `combine_meta.S`. O resto do SwiftUI saiu do libSystem (vem do SwiftUI.framework real) e o `swiftui_geom.c` é C puro. O Combine arm64 vem do `build-swift-combine.sh` com `MOS_ARCH=arm64` (item 3), então esses três ficam fora do libSystem arm64 de propósito |
| 6. Verificador no build | pronto: o `tools/build.sh` roda `verificar-imagem-arm64.py` sem `--relatorio` no fim e para o build se reprovar (conferido no script em 2026-12-13) |
| 7. Build final | a fazer |
