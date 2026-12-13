# Compatibilidade geral: a API do macOS inteira, não app por app

Decisão do Thiago (13 dez. 2026): a camada de compatibilidade serve a **qualquer** app nativo do macOS. O trabalho é
reconstruir os runtimes e os frameworks do sistema por inteiro: o runtime Swift com os overlays, SwiftUI, Combine e
Observation, a superfície Darwin que o Electron/Chromium usa, e AppKit, Foundation e o resto. Não se escreve mais
código para um app em particular.

Este documento substitui a lista de 12 apps de [meta-compat.md](meta-compat.md) como **alvo**. Os 12 apps continuam
como testes de regressão (N0–N4 seguem valendo para eles), mas não decidem mais o que se implementa.

## Regras

1. **Nada com nome de app no código.** Nenhum arquivo, função, `if` por bundle id ou comentário de "para o X
   funcionar" que mude o comportamento. O código vai para o arquivo do framework/API que ele implementa (`appkit_*`,
   `fdn_*`, `cg_*`, `cf_*`...), e o comportamento é o do macOS para todo mundo.
2. **A API é a do SDK.** Os `.tbd` do MacOSX.sdk listam, framework por framework, cada símbolo e cada classe ObjC
   exportados. Usamos só essa lista de nomes, não o código da Apple. É a lista do que falta.
3. **Prioridade pelo uso, não pelo app da vez.** Entre os ausentes, vem primeiro o que mais binários de um corpus
   amplo importam ([prioridade em compat-cobertura.md](compat-cobertura.md#prioridade-ausentes-mais-importados-pelo-corpus)).
4. **O código real quando ele existe e a licença permite.** Swift, swift-foundation, libdispatch, libc++ e ICU são
   open source: a gente compila o original em vez de reescrever em C. Uma reimplementação em C com ABI própria (o
   SwiftUI de `swiftui_*.c`) é provisória, e o objetivo é tirá-la.
5. **Afirme só o que foi medido** (a regra do [CLAUDE.md](../CLAUDE.md)). "Presente" no placar quer dizer que o nome
   está exportado, não que funciona. O "funciona" sai dos testes por framework (host e VM).

## Como medir

```bash
python3 tools/sdk-cobertura.py --disco build/libcxx \
    --apps build/apps-dl/Claude.zip --apps build/apps-dl/VSCode.zip ... \
    --saida docs/compat-cobertura.md --nota "onde e com o quê mediu"
```

- O SDK vem do `xcrun` (ou de `--sdk` / `MOS_SDK` no Linux, apontando para uma pasta MacOSX.sdk).
- O mOS entra pelos exports do `build/libSystem.mos` (ELF) e pelos dylibs Mach-O reais passados em `--disco`
  (`build/esp/mOS`, `build/libcxx`, a saída da cadeia Swift...). Um dylib com o marcador `STUB mOS libswift` fica
  de fora. Um nome que só existe como corpo vazio em `sys_zerados.c`/`swiftui_imports.c` conta como ausente.
- `--apps` aceita pastas e `.zip` e só dá o **peso** (quantos binários distintos importam cada símbolo).
- Roda em ~10 s. O resultado está em [compat-cobertura.md](compat-cobertura.md), gerado pelo script e não editado à mão.

O que o placar **não** mede: os métodos ObjC (o `.tbd` lista classes, não seletores), se a implementação está
certa, e os símbolos privados que os apps não deveriam usar (mas usam, por isso o corpus).

## Onde estamos (13 dez. 2026, build do Mac em `ac9eda02`)

Este build não tinha a cadeia Swift real nem os frameworks de `userland/frameworks` no `build/esp`. Num build
completo, os números de Swift e de CoreImage, por exemplo, sobem. Corpus: 3 pacotes Electron, 94 binários.

| Medida | Presentes / total |
|---|---:|
| API x86_64 do SDK inteira | 19.625 / 671.995 (2,9%) |
| ... C e ObjC | 19.353 / 245.001 (7,9%) |
| ... Swift | 272 / 426.994 (0,1%) |
| O que o corpus importa da API do SDK | 4.433 / 6.802 (65,2%) |

| Framework | API (C/ObjC) | Classes ObjC | Corpus |
|---|---:|---:|---:|
| libc++ | 99,9% | — | 407/407 |
| libsystem_c | 54% | — | 280/281 |
| libobjc | 43% | 2/3 | 99/99 |
| AppKit | 41% | 236/701 | 339/340 |
| CoreFoundation | 40% | 34/41 | 373/378 |
| libdispatch | 40% | 14/25 | 55/55 |
| Foundation | 38% | 212/398 | 134/424 |
| libsystem_kernel | 33% | — | 293/293 |
| Security | 22% | 1/57 | 309/309 |
| IOSurface | 21% | 1/8 | 59/59 |
| CoreGraphics | 19% | 4/8 | 219/236 |
| Metal | 14% | 75/326 | 28/30 |
| QuartzCore | 9% | 33/122 | 33/34 |
| libswiftCore | 0% do Swift | 0/23 | 39/1.010 |
| SwiftUI + SwiftUICore | 0% | 0/10 | 0/578 |

Leitura:

- **O lado C/ObjC que o corpus usa já está quase todo presente.** O que falta para esses apps está no Swift: dos
  1.000 ausentes mais importados pelo corpus, 956 são símbolos Swift (`$s...`, `swift_*`, `__swift_FORCE_LOAD_$_*`).
- **Fora do que o corpus usa, a API está longe do fim**: 8% do C/ObjC e quase nada do Swift. É essa distância que
  separa "os apps que a gente testou" de "qualquer app".
- O lado de AppKit e Foundation precisa de métrica de **métodos**. Uma classe presente com metade dos seletores
  passa no placar e quebra o app (etapa C2).

## Frentes

### S. Swift completo e real

O runtime Swift precisa ser o real, com o layout de metadata e a ABI estável do Swift 5, porque é ele que todo app
Swift chama. Hoje existe uma cadeia que compila o `libswiftCore` real ([swift-runtime-real.md](swift-runtime-real.md)),
mas ela só roda no Linux e o `tools/build-libswift-real.sh` não a refaz. No build do Mac, o Swift cai em stub.

1. **S1. A cadeia Swift dentro do build.** `tools/build.sh` e `tools/build-mac.sh` produzem o `libswiftCore`,
   `_Concurrency`, `_StringProcessing`, `RegexBuilder`, `Synchronization`, `Observation`, `Distributed` e
   `_Builtin_float` do fonte 6.4.2, com o toolchain fixado por SHA-256. Pronto quando `libswiftCore` fica com 100% no
   placar e os `__swift_FORCE_LOAD_$_*` somem da lista de prioridade.
2. **S2. Todos os overlays do SDK.** Para cada `libswift<Framework>.dylib` do SDK (Darwin, ObjectiveC, Dispatch,
   CoreFoundation, Foundation, os, XPC, IOKit, CoreGraphics, CoreAudio, AVFoundation, Metal, simd, Network,
   UniformTypeIdentifiers...), um overlay compilado dos fontes abertos ou escrito em Swift sobre o framework de C do
   mOS. Medida: % de Swift por framework no placar.
3. **S3. Foundation do Swift real.** O [swift-foundation](https://github.com/swiftlang/swift-foundation) (Apache 2.0)
   compilado com o interop ObjC, ponteando para o Foundation ObjC do mOS (`fdn_*`), e não um Foundation paralelo.
   Cobre `URL`, `Data`, `Date`, `JSONDecoder`, `AttributedString`, `FormatStyle` e as pontes `_bridgeToObjectiveC`
   que estão no topo da prioridade.
4. **S4. Combine, Observation e SwiftUI reais.** Combine e Observation com a ABI da Apple. O SwiftUI pelo OpenSwiftUI
   (`tools/build-swiftui-objc.sh`, [frente-swiftui-uikit.md](frente-swiftui-uikit.md)), com `NSHostingView` sobre o
   AppKit do mOS e `UIHostingController` no Catalyst. Pronto quando `swiftui_*.c` e `swiftui_imports.c` saem do
   libSystem.
5. **S5. Swift no arm64.** A mesma cadeia para os processos traduzidos pelo `a64rt` ([tradutor-arm64.md](tradutor-arm64.md)).

#### Medido em 13 dez. 2026 (S1/S2, host Mac)

Fonte da medição: o `tools/build-libswift-real.sh` inteiro, rodado do zero (`MOS_SWIFT_REBUILD=1`) numa cópia com
saída fora do `build/`. Depois, `tools/sdk-cobertura.py --disco <saída>/dylib` contra os `.tbd` do MacOSX.sdk do
Xcode instalado. Os números contam nomes exportados (presença). Nada disto rodou na VM: não se sabe ainda se um app
Swift carrega e anda com estes dylibs.

| dylib | nomes do SDK presentes |
|---|---|
| libswiftCore | 15.017 / 15.017 |
| libswift_Concurrency | 1.343 / 1.343 |
| libswiftSwiftOnoneSupport | 1.365 / 1.365 |
| libswiftsimd | 1.550 / 1.550 (conferido nome a nome; o placar agregado mostrou 1.548) |
| libswiftRemoteMirror | 444 / 444 |
| libswiftDistributed | 274 / 274 |
| libswiftDemangle | 238 / 238 |
| libswiftDarwin | 154 / 154 |
| libswift_DarwinFoundation1 / 2 / 3 | 132 / 132, 16 / 16, 7 / 7 |
| libswiftObjectiveC | 81 / 81 |
| libswift_Builtin_float | 23 / 23 |
| libswift_Volatile | 13 / 13 |
| libswiftDispatch | 619 / 749 |

O que entrou para isso:
- **libswiftCore**: as pré-especializações `Ts5` (`userland/sdk/swift-objc/Swift/Prespecializations.swift`), os tipos
  de vetor do runtime, o `CommandLine.cpp` e os stubs `.m`. O `_swift_stdlib_CFStringCreateTaggedPointerString` vem do
  `mos_runtime_stubs.c`.
- **Darwin**: no formato do SDK do macOS 15+, quatro módulos com ABI `Darwin`. Os `_DarwinFoundation1/2/3` ficam em
  `userland/sdk/swift-objc/_DarwinFoundation`, cada um sobre um módulo clang de base próprio. O `tgmath`, as `M_*`, o
  `MachError` e os `TIOC*` vêm dos fontes 6.4.2 e 5.2.5.
- **simd**: o overlay da Apple do fonte 5.2.5 mais o `SIMDMath.swift.gyb`, que é do mOS.
- **Do fonte 6.4.2**: `_Volatile`, `SwiftOnoneSupport`, `Distributed` com o `DistributedActor.cpp`, e
  `_Differentiation`. Este último não tem `.tbd` no SDK, então não entra no placar.
- **libswiftRemoteMirror e libswiftDemangle**: C++ do fonte 6.4.2.
- **Dispatch**: entrou o `Private.swift` do 5.2.5. O `DispatchData` e as fontes de dados do usuário são do mOS.
- **ObjectiveC**: `objc_enumerateClasses`.

O que falta no Swift:
- **Dispatch, 130 nomes.** 87 são a conformidade `DispatchQueue: Combine.Scheduler`, que no SDK fica no Dispatch e
  importa o Combine. O resto é `DispatchQueue.Attributes` das subclasses, `DispatchWorkloop`, os executores e
  `DispatchIO.init`.
- **libswiftRuntime**: 1.940 nomes, o `RuntimeModule` de backtrace.
- **Overlays com 0% ou perto disso**: os e CoreFoundation estão em parte. Os overlays dos frameworks de mídia e de
  sistema ficam com `tools/build-swift-overlays-sdk.sh`.

### E. Electron/Chromium: a superfície Darwin inteira

O Electron Framework vem dentro de cada app, então ele não precisa ser reconstruído. Precisa estar completo o que ele
pede ao sistema. Quando estiver, todo app Electron (e o Chrome, e qualquer app com CEF) roda, e não só os testados.

1. **E1. Mach e IPC**: ports, `mach_msg` com descritores de port e OOL, bootstrap e `launchd` check-in, o
   `MachPortRendezvous` do Chromium, `task_*`/`thread_*` que o sandbox e o crashpad usam.
2. **E2. Sandbox**: `sandbox_init_with_parameters` e o perfil seatbelt, aceitos e aplicados de forma coerente (o
   renderer precisa subir com o sandbox ligado, como no macOS).
3. **E3. Gráficos**: IOSurface compartilhado entre processos, `CALayerHost`/`CAContext` remoto, Metal pelo ANGLE,
   CoreText e CoreGraphics completos.
4. **E4. Processos e memória**: `posix_spawn` com os atributos do Chromium, `mach_vm_*`, memória compartilhada, as
   proteções de página e o JIT do V8 (`MAP_JIT`, `pthread_jit_write_protect_np`).
5. **E5. Rede, criptografia e o resto**: Security/Keychain, SystemConfiguration, Network, o IOKit de energia e
   display, NSAccessibility.
6. Os arquivos `electron_compat.c`, `appkit_electron.c` e `chrome.c` se desfazem nas frentes acima.

### A. AppKit, Foundation e os frameworks ObjC

1. **A1. Métrica de métodos** (ver C2) antes de mais código, para saber o que falta dentro de cada classe.
2. **A2. Classes ausentes** em ordem de uso: as 465 de AppKit e 186 de Foundation que faltam, depois QuartzCore,
   Metal, Security, CoreImage, CoreML.
3. **A3. Comportamento**: um teste de host ou de VM por classe ou família de API (`userland/tests-appkit` e afins),
   escrito contra a documentação pública, nunca contra um app.

### R. Tirar o código por app

No libSystem há 34 arquivos com nome de app (14.352 linhas medidas com `wc -l`), além de 18 linhas do
`kernel/compat/macho.c` que citam apps:

| Grupo | Arquivos | Linhas |
|---|---|---:|
| OpenBot | `libcxx_openbot.c` (+ 2 `.inc`), `openbot_cm.c`, `openbot_libc.c`, `openbot_vt.c`, `openbot_swift.c`, `openbot_audiotap.c`, `openbot_gap.c` | 4.542 |
| VS Code | `vscode_media.c`, `vscode_libc.c`, `vscode_cf.c`, `vscode_frameworks.c`, `vscode_consts.c`, `vscode_consts2.c`, `vscode_fwclasses.c` | 4.129 |
| WhatsApp | `wa_small_fw.c`, `accelerate_wa.c`, `wa_small_core.c`/`.h`, `wa_icu.c`, `wa_media_consts.c`, `wa_net.c`, `wa_media_funcs.c`, `wa_consts.c`, `wa_small_deliver.c` | 2.568 |
| Postico | `appkit_postico.c`, `postico_cf.c` | 1.353 |
| Electron/Chrome | `electron_compat.c`, `appkit_electron.c`/`.h`, `chrome.c` | 1.210 |
| Slack | `slack_frameworks.c` | 438 |
| Grok | `swift_rt_grok.c` | 107 |

- **R1.** Cada função vai para o arquivo do framework a que o símbolo pertence (o placar diz qual: a coluna
  "Framework" da prioridade, ou o `.tbd` dono). Um arquivo por PR, com o build e os testes de host passando, e sem
  mudar comportamento no movimento.
- **R2.** O que é gambiarra para um app (valor fixo, atalho que pula o comportamento real) vira o comportamento do
  macOS, ou sai.
- **R3.** As exceções de `kernel/compat/macho.c` viram regras do carregador (por formato de binário, não por app).
- **R4.** Quando o último sair, um teste de host falha se aparecer arquivo novo com nome de app em `userland/libsystem`.

### C. Medição

1. **C1. Corpus amplo.** Hoje o peso vem de 3 pacotes Electron. Um corpus de dezenas de apps gratuitos e de
   código aberto, de tipos diferentes (AppKit puro, SwiftUI, Catalyst, Electron, Qt, Java, jogos, CLIs), com URL e
   SHA-256 fixados como no `tools/stage-apps-oficiais.sh`. Os apps só dão peso.
2. **C2. Métodos ObjC.** Ler os `@interface`/`@property` dos headers do SDK (só os nomes) e comparar com os
   seletores registrados nas classes do libSystem. A saída é uma coluna "métodos" no placar.
3. **C3. O placar no build.** `tools/build.sh` gera o placar quando acha um SDK, para que cada PR mostre o
   antes e o depois.

## Ordem

1. S1 (sem o runtime Swift real nada Swift roda de verdade) e C3 (o placar em todo build).
2. R1 em paralelo, arquivo por arquivo: é mecânico e para o crescimento do código por app.
3. S2 + S3, depois S4.
4. C1 + C2, e então A e E guiados pelo placar.

## Fora do escopo (como antes)

FairPlay e apps da Mac App Store, iCloud/APNs/Sign in with Apple/compras, e vídeo com DRM. Sem código, ícones,
fontes ou imagens da Apple: dos SDKs usamos só os nomes da API (`.tbd` e headers).
