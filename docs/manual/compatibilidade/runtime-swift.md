# O runtime Swift

**14 dez. 2026** — A imagem incremental x86_64 cobre todos os nomes do [SDK macOS 27.2](../../compat-cobertura.md)
para `libswiftCore` (15.017), `libswiftRuntime` (1.940), `libswift_Concurrency` (1.343) e `libswiftDispatch` (749).
Esses totais medem exportações. Em 15 dez., os [138 testes de SwiftUI por arquitetura](../../frente-swiftui-uikit.md#estado) exercitaram
parte do runtime em x86_64 e arm64 pelo tradutor. A validação de cada API continua pendente.

Um binário Swift de macOS importa símbolos de `/usr/lib/swift/libswiftCore.dylib`, `libswift_Concurrency.dylib`, `libswiftFoundation.dylib` e dos overlays (`libswiftDarwin`, `libswiftDispatch`, `libswiftObjectiveC`...). No mOS há quatro caminhos para atender esses imports, e qual deles vale depende de como a imagem foi gerada.

```mermaid
flowchart TD
    APP["app Swift: LC_LOAD_DYLIB /usr/lib/swift/libswiftCore.dylib"] --> Q{"o arquivo existe em /usr/lib/swift?"}
    Q -->|"sim, real"| R["1. runtime real Swift 6.4.2<br/>(tools/build-libswift-real.sh)"]
    Q -->|"sim, stub"| S["3. stub gerado: cada export é ret<br/>(tools/gen-libswift-stubs.c)"]
    Q -->|não| L["aceito sem arquivo: os imports vão<br/>para o libSystem ou para missing_stub"]
    R --> C["2. runtime em C no libSystem<br/>(refcount, metadados, tarefas)"]
    S --> C
    L --> C
    E["4. Embedded Swift<br/>(userland/sdk/swift)"] -.->|"apps do próprio mOS"| C
```

## 1. O runtime real (Swift 6.4.2)

[tools/build-libswift-real.sh](../../../tools/build-libswift-real.sh) compila, a partir do fonte `swift-6.4.2-RELEASE`, a `libswiftCore` e as demais dylibs como Mach-O x86_64 com alvo `x86_64-apple-macos26` (`MOS_ARCH=arm64` gera a fatia arm64), e grava em `build/swift/objc/dylib/usr/lib/swift`. Precisa do zig 0.17.1, do frontend Swift (6.4.x no Xcode) e do fonte. Antes de reaproveitar o runtime, o script testa se o frontend importa o módulo Swift da arquitetura; `MOS_SWIFT_REBUILD=1` refaz. **Sem a toolchain, ele avisa e sai com 0, e a imagem fica com stubs.**

Por cima vêm [tools/build-swift-foundation-objc.sh](../../../tools/build-swift-foundation-objc.sh) (Foundation Swift), [tools/build-swiftui-objc.py](../../../tools/build-swiftui-objc.py) (SwiftUI.framework) e os overlays em [userland/sdk/swift-objc](../../../userland/sdk/swift-objc) (AVFoundation, Combine, Concurrency, CoreGraphics, Dispatch, Foundation, os, XPC...). O `build.sh` tolera a falha de cada um ("continua o stub").

Detalhes do runtime real:

- O registro de `__swift5_*` (tipos, conformidades, protocolos) é feito pela própria `libswiftCore`, que usa `objc_addLoadImageFunc` do runtime ObjC do mOS para ser avisada de cada imagem.
- O executor global do `_Concurrency` é [mos_executor.cpp](../../../userland/sdk/swift-objc/Concurrency/mos_executor.cpp): 4 threads de trabalho (`kWorkers`) com fila FIFO e uma thread de temporização para `Task.sleep`. Ele **não usa a libdispatch** para os jobs (instala o executor pelos ganchos do `ConcurrencyHooks.def`). O `MainActor` continua sendo a fila principal do dispatch.
- O carregador lista as `libswift*` que conhece em [kernel/include/libswift_image.h](../../../kernel/include/libswift_image.h) (26 em 13/12/2026) e, quando a dependência é a Foundation ou o AppKit, puxa junto `libswiftFoundation.dylib` e `libswiftAppKit.dylib` se existirem.

## 2. O runtime em C dentro do libSystem

Mesmo com o runtime real, parte do que o Swift chama mora no libSystem:

| Arquivo | Conteúdo |
|---|---|
| [swift_refcount.c](../../../userland/libsystem/swift_refcount.c) | Contagem de referência no layout `InlineRefCounts` da Apple (bits de strong, unowned, deiniting, side table, imortal) |
| [swift_rt_grok.c](../../../userland/libsystem/swift_rt_grok.c) | Núcleo do runtime em C (`swift_allocObject` e afins), exportado sem o `_` para o carregador achar |
| [swift_task.c](../../../userland/libsystem/swift_task.c) | Uma fatia do runtime de concorrência do Swift 5.9 (tarefas, `ExecutorRef`), para o caminho sem a `libswift_Concurrency` real |
| [swiftrt.c](../../../userland/libsystem/swiftrt.c) | A parte em C que a biblioteca padrão importa: normalização Unicode (NFC/NFD), caixa, quebra de grafema e de palavra, com as tabelas do próprio Swift (Apache 2.0) |
| [swiftsupport.c](../../../userland/libsystem/swiftsupport.c) | O que o runtime Swift em C++ e a libc++ importam: divisão de 128 bits, variantes `long double` da libm, `wchar_t` de 32 bits, `dladdr` |
| [swiftsect.c](../../../userland/libsystem/swiftsect.c) | Tabela das seções `__swift5_*` já mapeadas; a entrega ao runtime real é por `objc_addLoadImageFunc` |
| [swiftobjc.c](../../../userland/libsystem/swiftobjc.c) | Classes `OS_dispatch_queue`, `OS_os_log` e afins, que o Swift com interop ObjC referencia pelo nome |
| [darwin_swift.c](../../../userland/libsystem/darwin_swift.c) | Símbolos do overlay `Darwin` |
| [fi_thunks.c](../../../userland/libsystem/fi_thunks.c), [fi_swift.c](../../../userland/libsystem/fi_swift.c) | Funções da Foundation Swift exportadas com o nome mangled (`$s10Foundation...`) por `__asm__` |

No `libSystem.mos` de 13/12/2026 há 785 exports `$s...` no x86_64 e 687 no arm64. O grep em `userland/libsystem` acha 92 funções `swift_*` definidas. `swift_conformsToProtocol` não existe em C; sem a `libswiftCore` real, casts dinâmicos para protocolo não funcionam.

## 3. Os stubs

[tools/gen-libswift-stubs.c](../../../tools/gen-libswift-stubs.c) gera `libswift*.dylib` Mach-O em que **cada export é um `ret`** (0xC3) e o binário contém a cadeia `STUB mOS libswift`. A lista de nomes é [tools/libswift-stub-exports.txt](../../../tools/libswift-stub-exports.txt). [tools/stage-libswift.sh](../../../tools/stage-libswift.sh) copia para `ESP/mOS/usr/lib/swift` a cadeia real, se ela existe, e completa com stubs o que faltar, sem sobrescrever.

Os stubs servem para o carregador aceitar o binário e para o `machocheck` medir o resto. Um app Swift de verdade que chama um desses nomes recebe lixo (o `ret` devolve o que estiver em `rax`). O carregador marca as chamadas a exports só com `ret` no relatório ("Swift só com ret"), e o `sdk-cobertura.py` ignora dylibs com a marca.

**Estado na imagem de 13/12/2026 (build do Mac):** as 24 `libswift*.dylib` em `build/esp/mOS/usr/lib/swift` têm a marca de stub (`libswiftCore.dylib` com 27.898 bytes, de 13/12 17:40). Isso bate com [../../compat-geral.md](../../compat-geral.md): "No build do Mac, o Swift cai em stub". Nesta imagem, portanto, apps Swift não rodam além da partida.

## 4. Embedded Swift (apps do próprio mOS)

[userland/sdk/swift](../../../userland/sdk/swift) tem um subconjunto do SwiftUI escrito do zero em Embedded Swift sobre o AppKit do mOS (`SwiftUI/`) e a ponte `MOSBridge/`. É para escrever apps do mOS em Swift sem o runtime completo, não para rodar binários do macOS. [userland/sdk/openswiftui](../../../userland/sdk/openswiftui) é o porte do OpenSwiftUI. O SwiftUI para apps de macOS está em [../frameworks/swiftui-e-uikit.md](../frameworks/swiftui-e-uikit.md).

## Testado onde

| Teste | Onde | Resultado registrado |
|---|---|---|
| `swiftrt_hosttest` (Unicode do `swiftrt.c`) | host | 15/15 ([../../swift-runtime-frente.md](../../swift-runtime-frente.md), 15/11/2026) |
| `swift-rt-grok-teste`, `darwin-swift-teste` | host | imprimem ok, sem placar |
| `fdnprobe` (Foundation Swift real) | QEMU/KVM | FDN-OK 25/25, RX-OK 2/2 ([../../swift-runtime-real.md](../../swift-runtime-real.md), 15/11/2026) |
| `tests-swiftobjc`: swift, nsobject, dispatch, concurrency, foundation, essentials, foundation2, foundation3, combine | `machotest` | 13/13, 18/18, 19/19, 9/9, 23/23, 21/21, 19/19, 35/35, 16/16 ([../../swift-objc-runtime.md](../../swift-objc-runtime.md), 7–8/11/2026) |
| Tabela de `libswift*` do carregador | host | [tools/libswift_image_test.c](../../../tools/libswift_image_test.c): 141/142 em 13/12/2026 (o teste espera 12 entradas, o header tem 26) |

Esses resultados valem para imagens **com** o runtime real. Com stubs, não se aplicam.

## O que não existe ou é parcial

- Runtime real no build do Mac sem a toolchain Swift compatível (vira stub).
- `swift_conformsToProtocol` e casts para protocolo sem a `libswiftCore` real.
- Executor do Concurrency sobre a libdispatch (`dispatch_async_swift_job`).
- Cobertura da API Swift do SDK: 0,1% dos nomes Swift em [../../compat-cobertura.md](../../compat-cobertura.md) (medido sem a cadeia real, 13/12/2026).
