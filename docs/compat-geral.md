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
OUT=build/meta-core
python3 tools/sdk-cobertura.py --libsystem "$OUT/libSystem.mos" --disco "$OUT/atual/esp/mOS" \
    --apps build/apps-dl/Claude.zip --apps build/apps-dl/OpenBot.zip --apps build/apps-dl/VSCode.zip \
    --saida "$OUT/placar.md" --nota "Imagem incremental x86_64 de 14 dez. 2026"
```

- O SDK vem do `xcrun` (ou de `--sdk` / `MOS_SDK` no Linux, apontando para uma pasta MacOSX.sdk).
- O mOS entra pelos exports do `build/libSystem.mos` (ELF) e pelos dylibs Mach-O reais passados em `--disco`
  (`build/esp/mOS`, `build/libcxx`, a saída da cadeia Swift...). Um dylib com o marcador `STUB mOS libswift` fica
  de fora. Um nome que só existe como corpo vazio em `sys_zerados.c`/`swiftui_imports.c` conta como ausente.
- `--apps` aceita pastas e `.zip` e só dá o **peso** (quantos binários distintos importam cada símbolo).
- Roda em ~10 s. O resultado está em [compat-cobertura.md](compat-cobertura.md), gerado pelo script e não editado à mão.

O que o placar **não** mede: os métodos ObjC (o `.tbd` lista classes, não seletores), se a implementação está
certa, e os símbolos privados que os apps não deveriam usar (mas usam, por isso o corpus).

## Onde estamos

Em 14 dez. 2026, o [placar do SDK 27.2](compat-cobertura.md) foi recalculado com o kernel, o libSystem e o
SwiftUI recompilados sobre a ESP de `build/frentes/compat`. A árvore de trabalho partiu de `cf6a3aff` e incluía
mudanças locais. A imagem reaproveitou as demais bibliotecas. Em outra saída, ajuste os caminhos do comando acima.

| Medida | Presentes | Total | Cobertura |
|---|---:|---:|---:|
| SDK x86_64 | 252.452 | 671.995 | 37,6% |
| C e Objective-C | 91.829 | 245.001 | 37,5% |
| Swift | 160.623 | 426.994 | 37,6% |
| Imports do SDK nos 94 binários de Claude, OpenBot e VS Code | 6.802 | 6.802 | 100% |

O carregador do mOS procura os símbolos na árvore de exportação Mach-O. O placar agora lê essa mesma árvore.
Em uma comparação com os mesmos binários, a leitura incluiu 1.680 apelidos que a tabela de símbolos omitia.
O restante da diferença com 13 dez. também reflete a troca de build e de bibliotecas.

A imagem expõe os 15.017 símbolos de `libswiftCore` listados no SDK. No recorte público de SwiftUICore e SwiftUI,
faltam 1.073 símbolos. Esse recorte é do SDK 27.2.

Em 15 dez., a medição com o SDK 27.3 encontrou 20.654/21.759 nomes públicos em x86_64 e 20.654/21.753
em arm64. Na VM, as três suítes passaram em 138/138 verificações por arquitetura. Consulte [a metodologia e os casos exercitados](frente-swiftui-uikit.md#estado).

## Histórico de 13 dez. 2026

### Build depois do merge das frentes

O merge do `claude/pend-integracao` (`c4691fc7`, 132 commits das frentes) tinha 1.113 `ld.lld: error: duplicate
symbol` no link do `libSystem.mos`. A mesma API tinha sido feita no `main` (as "ondas" do SDK, arquivos
`*_sdk.c`/`*_keys.c`) e numa frente. O `ca29dc14` (tira o `accelerate_blas_ref.c`) e o `edc1b4ef` tiraram as
duplicatas. Para não repetir: antes de uma onda nova de API do SDK, procurar o nome no libSystem inteiro, e não só no
arquivo do framework.

Depois disso, o build completo no checkout principal (`tools/build-mac.sh --out build/frentes/cobertura`, no
`a4c7731a`) passou pelos testes de host, pelo `libSystem.mos` x86_64 e arm64, pelo kernel e pelo `verificar-imagem-apps`.
Para chegar lá foi preciso consertar:

- os apelidos Fortran do vForce (`VVSIN`, `vvsin_`), que eram `alias` e o clang não aceita no Mach-O arm64. Viraram
  funções de repasse;
- cinco constantes que ficaram sem declaração no `corewlan.c` e no `colorsync_more.inc` depois do corte das duplicatas;
- no overlay Foundation, `String.StandardComparator`/`Comparator`, `ReferenceConvertible` e `IndexSet.integerLessThan`
  definidos duas vezes (overlay e `SwiftUI/Extras`);
- os testes de host, que gravavam em `/tmp/<teste>` fixo e se pisavam entre sessões (`dd922a52`, agora em
  `<out>/host-tmp`), e o do libarchive, que perdia a pasta de saída relativa depois do `chdir` (`f4f26b2b`).

A parte Swift desse build **não fechou**. O SwiftUI x86_64 e os overlays de AppKit, CloudKit, TipKit e outros pararam
em `cannot load underlying module for 'CoreTransferable'`, e o Foundation/SwiftUI arm64 em `Combine.dylib: file not found`.
O build Swift ainda escreve no `build/swift` compartilhado, e não se sabe o que é concorrência entre sessões e o que é
código. O isolamento (`MOS_SWIFT_BUILD`) está com a frente SwiftUI.

### Placar (`45c39557`, com o merge das frentes)

Registro da época, gerado pelo `tools/sdk-cobertura.py` às 22h de 13 dez. no build de
`98f4c5bf` (worktree `mOS-build-onda1`, `tools/build.sh`): `libSystem.mos` com 70.550 nomes e 100 dylibs reais (a
cadeia Swift, libc++, ICU, libxml2, sqlite, expat, zlib). A ESP desse build não tinha os frameworks de
`userland/frameworks`, então os nomes que só eles exportam não entram. Corpus de peso: os mesmos 3 pacotes Electron (94 binários). O placar conta presença de nome
exportado, não se a função funciona.

| Medida | `ac9eda02` (manhã) | `98f4c5bf` (22h, antes do merge) | `45c39557` (23h13) | `a4c7731a` (23h40) |
|---|---:|---:|---:|---:|
| API x86_64 do SDK inteira | 19.625 / 671.995 (2,9%) | 141.257 / 671.995 (21,0%) | 149.565 (22,3%) | 150.305 (22,4%) |
| ... C e ObjC | 19.353 / 245.001 (7,9%) | 73.707 / 245.001 (30,1%) | 74.796 (30,5%) | 74.675 (30,5%) |
| ... Swift | 272 / 426.994 (0,1%) | 67.550 / 426.994 (15,8%) | 74.769 (17,5%) | 75.630 (17,7%) |
| O que o corpus importa da API do SDK | 4.433 / 6.802 (65,2%) | 6.802 / 6.802 (100%) | 100% | 100% |

O salto do Swift vem da cadeia real dentro do build (S1) e dos overlays ligados (S2). O de C/ObjC vem das três ondas de
API do SDK (`66e18a51`, `3520f846` e as seguintes). A coluna de `45c39557` (23h13, mesmo worktree, 96 dylibs) já tem o merge das frentes. Lá o `SwiftUI.framework` ainda era o
de 21h, sem os dois lotes da frente SwiftUI. Entre as duas medidas sobem Foundation (58% → 69%), AppKit (26,6% → 47,7%,
o Swift de 6% para 36%), Network (3,3% → 15,2%) e AppIntents (0 → 4,6%).

A coluna `a4c7731a` é do build de `build/frentes/cobertura` (`libSystem.mos` com 71.791 nomes, 190 dylibs reais). O C/ObjC
é desse libSystem. O Swift soma as dylibs do `build/swift` compartilhado, e como os overlays não compilaram nesse
build, o AppKit Swift aparece com 0% (era 36,2%) e o SwiftUI com 28,4%, de um `SwiftUI.framework` de outra sessão. Os
números do Swift dessa coluna só servem como ordem de grandeza até o build Swift isolado fechar.

O que a onda 4 da cobertura pôs no `main` (agentes g01–g10). Tudo foi conferido só por compilação ou por teste de
host, nada na VM:

- **LAPACK**: QR/LQ em blocos, TSQR, família RZ, `ggglm`/`gglse`, `getc2`/`gesc2`, `gbbrd` e tridiagonais. São 2.516
  nomes da lista restante (526 rotinas, cada uma em s/d/c/z). Os testes de host contra o Accelerate do Mac batem em
  ~1e-15. Os desvios estão anotados nos cabeçalhos `accelerate_lapackref_x*.h`. Ficaram 675 rotinas: QZ, CSD, GSVD,
  Jacobi, MRRR e as reduções em 2 estágios.
- **HealthKit** (528 nomes), **Vision** (208 nomes públicos), **vDSP** (357), `la_*` (42), **vForce** e ~8.500
  constantes e 949 classes de 120 frameworks pequenos do SDK (`*_consts_sdk.c`, `*_chaves_sdk.c`,
  `classes_sdk_tab.inc`). Os 71 frameworks que só o libSystem atende entraram na lista `libsystem_dylib_ok` do
  `kernel/compat/macho.c`.
- **Swift**: overlay Network com a API clássica inteira (NWConnection, NWListener, protocolos, NWBrowser; 2.108 nomes no
  objeto de teste), Foundation (1.297 nomes: CocoaError/URLError, PersonNameComponents, ByteCountFormatStyle,
  SortDescriptor, Measurement, IndexSet), AppKit (~2.230 declarações, só `swiftc -parse`), SwiftUICore (548 nomes) e
  SwiftUI Table/Gauge/List com filhos (615 nomes, compilados contra a interface real no host). O placar acima ainda não
  conta a maior parte do Swift novo, porque o build Swift não fechou.

O que as ondas 6 a 8 da cobertura puseram no `main` (14 dez., 10 agentes por onda, arquivos `*_onda6*`, `*_onda7*`,
`*_onda8*`). **Nada disso foi medido no placar acima nem rodado na VM.** Cada `.c` passou pela compilação de arquivo
único (x86_64 e arm64) e cada módulo Swift pela compilação do próprio módulo com as flags do build `pend` (rc=0 nos dois
alvos); o link das dylibs e o build completo ficam para o fim das ondas. As contagens são dos agentes: nomes da lista
de ausentes que o objeto compilado exporta.

- **Onda 6** (C e Swift): Carbon/HIToolbox, CF, OpenGL e sincronização em C; vBigNum/vImage e mais LAPACK; ncurses,
  ATS e Tcl; overlays Swift de AppIntents, MusicKit, WeatherKit, Network (protocolos, parâmetros, conexão, listener),
  RealityFoundation e Vision (com as observações no `vision.c`). O `CFRetain`/`CFRelease` passaram a atender os
  objetos CF puros do HIToolbox.
- **Onda 7** (Swift quase todo): RealityFoundation/RealityKit (animação, áudio, partículas, eventos: 5.596 + 133),
  Charts (1.551 de 2.156) e SwiftData (1.643 de 1.889), GroupActivities e ActivityKit, TabularData (1.550 de 1.569) e
  CreateML tabular (1.023 de 3.830, treino na CPU), FoundationModels refeito com a ABI do SDK (1.194 de 4.112), Speech
  (897 de 3.424) e SoundAnalysis, libswiftAccelerate (1.052 de 4.101) e libswiftSpatial (1.620 de 2.050), CoreVideo e
  CoreMedia em C, CloudKit/StoreKit Swift, Contacts com grupos e histórico, CoreHID (3.728 de 3.728), ManagedSettings,
  MetricKit, ExtensionFoundation e o Cocoa Scripting/NSXMLDTD do Foundation em C.
- **Onda 8**: PaperKit (1.095 de 7.889), CoreMedia Swift (`CMSampleBuffer`, `CMBlockBuffer`, `CMBufferQueue`, tags:
  1.094 de 2.478), CoreTelephony Swift (71 de 71) e TelephonyMessagingKit (2.230 de 3.521), CreateMLComponents (3.048
  de 5.185), libswiftARKit (1.668), ImmersiveMediaSupport (878), SensitiveContentAnalysis, WidgetKit (+305) e
  MediaIntents, CoreGraphics e AppKit Swift (+244), DeviceActivity, FinanceKitUI, ImagePlayground e
  `_StoreKit_SwiftUI` (1.711 juntos), as 35 classes públicas do CoreML, Matter (1.541 de 1.554), a API C pública do
  DriverKit (87) e ManagedAppDistribution (195).
- **O que as ondas não cobrem, e por quê**: a maior parte do que sobra nesses frameworks é SPI (sem declaração em header
  público nem no `.swiftinterface`): ~10.700 nomes do CoreTelephony, os 11.637 nomes C do CoreMedia/MediaToolbox, ~5.000
  de Intents/Security/IOKit, a maior parte do PaperKit, do ManagedSettings e do FinanceKitUI. Ficam de fora também o
  que pede peças que o mOS não tem: o módulo Swift do CoreML (MLTensor, MLShapedArray: 1.101 nomes), um overlay do
  CoreVideo (`CVReadOnlyPixelBuffer`), o PencilKit em Swift, o CoreMedia Swift com Foundation, os modelos do CreateML
  que dependem de redes da Apple e o MusicUnderstanding. SwiftUI/SwiftUICore e o overlay Swift do Foundation são de
  outras frentes e não entraram nas ondas.

Leitura:

- **O corpus atual não mede mais nada.** Com 100% do que os 94 binários importam, o corpus de 3 pacotes Electron não
  serve para ordenar os ausentes. A prioridade precisa do corpus amplo (C1, abaixo).
- **O que falta, em nomes da API, por tamanho:**
  - SwiftUICore (22,7 mil ausentes, 50,7%) e SwiftUI (17 mil, 20,1%). A frente SwiftUI fechou 583 dos 1.256 nomes
    SwiftUI que os apps do corpus de 17 nov. pedem. Foi medido só no compilado, e faltam 673
    ([frente-swiftui-uikit.md](frente-swiftui-uikit.md)).
  - Frameworks só Swift sem nada no mOS: AppIntents (18,9 mil; a frente começou os tipos centrais em `965765f1`, fora
    deste placar), MusicKit, WidgetKit, Charts, SwiftData, TabularData, CreateML, WeatherKit, FinanceKit,
    RealityFoundation. O Charts e o AppIntents aparecem nos apps SwiftUI medidos (Usage for Claude, Tailscale).
  - Overlays Swift dos frameworks de C: Network 17%,
    AppKit 36%, CoreMedia 1,8%, CoreGraphics 10,9%, ImageIO 0%, CoreVideo 0%, VideoToolbox 0%.
  - Do lado C/ObjC: Vision (39,6% do C, 2,5% no total), CoreMedia (13,9%), MediaToolbox (1%), HealthKit (5,5%), CoreML (1,7%),
    CoreTelephony e Intents (13,4%) têm quase tudo ausente. AppKit tem 74% do C/ObjC, mas só 289 de 701 classes. Foundation tem 244 de 398 classes. Esses
    números não dizem quantos métodos faltam dentro de cada classe (C2).
  - LAPACK está em 75,4%. WidgetKit (0,1%), Charts (0%) e CoreTransferable (0,8%) seguem quase vazios.
- **Código por app (R)**: não andou. Continuam 34 arquivos com nome de app no `userland/libsystem` (14.474 linhas pelo
  `wc -l` no `c4691fc7`). O `kernel/compat/macho.c` tem 21 linhas que citam apps.

### O que foi rodado de verdade (VM) e o que só compilou

- Na VM (QEMU/TCG do Mac): o runtime Swift (`swiftrtteste`, 30 linhas ok), o Foundation Swift (`FDN-OK 34/34`), o
  `swiftuiteste` e o Postico 2.3.5 abrindo com a janela "Servers". O detalhe está nas subseções da frente S, abaixo.
- Só compilado ou só no host, sem VM: quase tudo o que entrou no merge. Entram aí os dois lotes de SwiftUI, o
  AppIntents, o XPC de sessões, `System`/`os`/`Compression` em Swift, o overlay Network e o `nw_framer`, o libarchive,
  o CoreWLAN e o CloudKit async. Cada frente diz isso na própria doc.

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

Fonte da medição: o `tools/build-libswift-real.sh` e o `tools/build-swift-combine.sh` inteiros, rodados do zero
(`MOS_SWIFT_REBUILD=1`) numa cópia com saída fora do `build/`. Depois, `tools/sdk-cobertura.py --disco <saída>/dylib`
contra os `.tbd` do MacOSX.sdk do Xcode instalado. Os números contam nomes exportados (presença), não comportamento.
O que rodou na VM está na subseção seguinte.

| dylib | nomes do SDK presentes |
|---|---|
| libswiftCore | 15.017 / 15.017 |
| libswift_Concurrency | 1.343 / 1.343 |
| libswiftRuntime | 1.940 / 1.940 |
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
| libswiftDispatch | 749 / 749 no build completo do host em 13 dez. 2026 (`build-libswift-real.sh` e o religamento do `build-swift-combine.sh`, que traz o `Scheduler`); não rodou na VM |

O que entrou para isso:
- **libswiftCore**: as pré-especializações `Ts5` (`userland/sdk/swift-objc/Swift/Prespecializations.swift`), os tipos
  de vetor do runtime, o `CommandLine.cpp` e os stubs `.m`. O `_swift_stdlib_CFStringCreateTaggedPointerString` vem do
  `mos_runtime_stubs.c`.
- **Darwin**: no formato do SDK do macOS 15+, quatro módulos com ABI `Darwin`. Os `_DarwinFoundation1/2/3` ficam em
  `userland/sdk/swift-objc/_DarwinFoundation`, cada um sobre um módulo clang de base próprio. O `tgmath`, as `M_*`, o
  `MachError` e os `TIOC*` vêm dos fontes 6.4.2 e 5.2.5.
- **simd**: o overlay da Apple do fonte 5.2.5 mais o `SIMDMath.swift.gyb`, que é do mOS.
- **Do fonte 6.4.2**: `_Volatile`, `SwiftOnoneSupport`, `Distributed` com o `DistributedActor.cpp`, `_Differentiation`
  (sem `.tbd` no SDK, fora do placar) e o `Runtime` (`RuntimeModule`, backtrace e simbolização, com o
  `get-cpu-context.S`). O `<mach/mach_vm.h>` que o Runtime inclui é do mOS (`userland/sdk/swift-objc/sdk/mach`).
- **libswiftRemoteMirror e libswiftDemangle**: C++ do fonte 6.4.2.
- **Dispatch**: o `Private.swift` do 5.2.5; do mOS, o `DispatchData`, as fontes de dados do usuário, as filas
  `DispatchConcurrentQueue`/`DispatchWorkloop` com `Attributes`, `asyncUnsafe`, o `DispatchQueue` como `TaskExecutor` e
  o `DispatchTimeoutResult` `@frozen`, como no SDK.
- **ObjectiveC**: `objc_enumerateClasses`.
- **libSystem**: a classe `OS_dispatch_queue_serial_executor` (pai das filas seriais e do workloop, como no macOS 14),
  `_dyld_process_info_*` da própria task e `realpath$DARWIN_EXTSN`.

O que falta no Swift:
- **Dispatch: os 10 nomes que faltavam entraram em 13 dez. 2026.** O `DispatchWorkloop.init(label:attributes:
  autoreleaseFrequency:osWorkgroup:)` está no overlay. Para ele compilar, o modulemap passou a listar as partes de
  `os/workgroup.h` no módulo clang `Dispatch`; sem isso o `WorkGroup` não chegava ao Swift. As entradas `fc` dos `init` de
  conveniência e o `makeExclavesNotificationSource` ficam em `userland/sdk/swift-objc/Dispatch/mos_dispatch_compat.c`:
  - A `fc` solta o objeto recebido e segue para a `fC`.
  - O source de exclaves é um DATA_OR que nunca dispara.

  Medido só no host, com uma dylib de teste. Não rodou na VM.
- **os: o `OSLogMessage` passou a ter o layout `@frozen` do SDK em 13 dez. 2026.** O código de um app que usa `Logger`
  é todo inline (`@_transparent`), então o app monta sozinho o buffer de argumentos. O overlay usa agora o protótipo
  do projeto Swift (`userland/third_party/swift-oslog`, Apache 2.0), que tem os mesmos campos na mesma ordem. As
  mudanças do mOS no protótipo estão listadas no README de lá:
  - privacidade `sensitive` e máscaras de e-mail;
  - objetos como `NSObject?`;
  - os formatos estendidos (`OSLogBoolFormat`, `OSLogInt32ExtendedFormat`, `OSLogIntExtendedFormat`,
    `OSLogPointerFormat`) e os inteiros de tamanho fixo.

  O resto, que é do mOS:
  - `OSLogInternal.swift` leva a mensagem pronta ao `_os_log_impl` e ao `_os_signpost_emit_with_name_impl`
    do libSystem.
  - O `OS_os_log` se chama `OSLog` no Swift (`swift_name` no `os/log.h`), porque o compilador só aceita um log dinâmico
    num tipo com esse nome. O nome mangled continua `So9OS_os_logC`.
  - `AnimationFormatString`, `OS_LOG_TYPE_*`, `OSAllocatedUnfairLockFlags`/`Ownership` e a extensão do `WorkGroup`
    (`os/OSWorkGroup.swift`).
  - Em `os/mos_os_compat.c`: os `_swift_os_log*` do `os_log` antigo com `va_list` e as entradas `fc` dos inits de
    conveniência.

  Medido no host, no build completo: dos nomes do `.tbd` faltavam 609 e agora faltam 146. Desses, 142 são `OSMetric*`
  (macOS 26). O `OSMetric` é SPI, sem `.swiftinterface` pública no SDK, então um app de terceiros não chega a ele. Os
  outros 4 são descritores de propriedade, que só um key path usaria. Um cliente compilado contra o
  overlay gera formatos constantes, como `b=%{bool}d e=%{darwin.errno}d p=%{public,uuid_t}.*P n=%{bytes}ld` e
  `quadro %d isAnimation=YES`. 
  Em 13 dez. 2026 rodou no host a cadeia inteira, com `MOS_SWIFT_BUILD=build/frentes/compat/swift`:
  `build-libswift-real.sh`, `build-frameworks-objc.sh`, `build-swift-combine.sh`, `build-swiftui-objc.py` e o TipKit.
  - O SwiftUI compila contra o `OSLog` renomeado: OpenSwiftUICore com 692 fontes e OpenSwiftUI com 491, 0 erros.
  - O SwiftUI.framework, o SwiftUICore.framework e o TipKit ligam.
  - Do `os`, o SwiftUI só importa o `os_log_create`, que é C.

  A fatia arm64 (`MOS_ARCH=arm64`, `build-libswift-real.sh` e `build-swift-combine.sh`) também compila e liga, com o
  mesmo placar: no `libswiftos` faltam 146, os mesmos de SPI e descritores, e no `libswiftDispatch` não falta nenhum.

  **Na VM (QEMU/TCG no Mac, `--smp 4`, 13 dez. 2026).** A ESP foi a do build comum das 23:14, com o `libswiftos` e o
  `libswiftDispatch` deste build (fat x86_64 + arm64) e o autoteste ligado. O `swiftrtteste` ganhou quatro casos, todos
  compilados pelo `swiftc` do Xcode como num app:
  - formatos estendidos e `_checkFormatStringAndBuffer`, conferindo o formato e o tamanho do buffer do layout `@frozen`;
  - `OSSignposter` e `os_signpost(.animationBegin, ..., formato)`;
  - `OSAllocatedUnfairLock.withLock(flags:)` e `precondition(.notOwner)`;
  - `WorkGroupParallel` com join/leave e um `DispatchWorkloop(osWorkgroup:)`.

  Os 4 passam no macOS do host, o que confere o próprio teste, e na VM. O resultado foi `swiftrt: APROVADO` e
  `teste: TODOS OS TESTES OK`. O log ainda não aplica as tags: a linha sai `ext true 2 4096 9 <16 bytes>`, enquanto o
  macOS mostra o errno com texto, os bytes como "4 KB" e o UUID por extenso.

  O `smpteste` deu FALHOU de novo, por "processos não rodaram em paralelo" (aceleração de 0,8x). Na hora o Mac estava
  com carga média de 37 em 18 núcleos, com outros quatro QEMUs ligados. O mesmo operário sozinho levou 2.732 ms
  numa rodada e 320 ms na outra. Com essa carga, a medida não diz nada do mOS; falta repetir com o host livre.

  **SwiftUI e SwiftUICore (só a contagem; o código é da frente de SwiftUI).** Medi os nomes dos `.tbd` do SDK que nem
  o libSystem nem os dylibs deste build exportam, nos dylibs de `build/frentes/compat/swift/objc/dylib`, em 14 dez.
  2026 às 00:05. No SwiftUICore faltam 21.666 de 46.072 (53% presentes), e no SwiftUI faltam 15.309 de 21.337
  (28%). O que mais falta, nos dois, são metadados de tipo (`MV`, `Mc`, `Ma`, `Mn`), getters (`vg`), inits (`fC`) e
  conformidades (`WP`). A conta mede só se o nome é exportado, não se o código roda.
- **Overlays dos frameworks de mídia e de sistema**: ficam com `tools/build-swift-overlays-sdk.sh`.

#### Rodado na VM em 13 dez. 2026 (QEMU/TCG no Mac)

`userland/tests-swiftrt/main.swift` é um Mach-O compilado pelo `swiftc` do Xcode (`-target x86_64-apple-macos26`),
como um app: liga `libswiftCore`, `Darwin` e os três `_DarwinFoundation`, `Dispatch`, `_Concurrency`, `simd`, `Runtime`
e `ObjectiveC`. O `teste` (`userland/teste.c`) o chama no autoteste. No macOS do host (x86_64 sob Rosetta) ele dá
24/24, o que confere o próprio teste.

Na VM, com a ESP de um build completo do `tools/build-mac.sh`, o kernel e o libSystem recompilados com as mudanças
acima e as dylibs Swift da medição, `tools/qemu-mac.sh --sem-janela`:

```
proc: iniciado swiftrtteste (Mach-O, pid 25, 50856 KiB)
swiftrt: APROVADO
  ok  swiftrtteste (Mach-O Swift): Core, Darwin, Dispatch, Concurrency, simd e Runtime
```

As 24 linhas `swiftrt: ok` saíram com `--smp 1` e com `--smp 4`. Depois entrou um caso de `Logger` e `os_log` (25
no total, `--smp 4`). O buffer que o app serializa inline chega ao `_os_log_impl` do libSystem e sai formatado:

```
swiftrtteste[29] swiftrt-log inteiro 42 texto mOS real 3.500000 hex 2a
swiftrtteste[29] swiftrt-log legado 7
swiftrt: APROVADO
```

O `os_log` variádico do overlay só escrevia erro e falha no stderr e jogava fora os outros níveis; agora vai ao log
unificado no nível pedido, como o `Logger`. O carregador ainda registra 74 símbolos ausentes
nesse libSystem: 73 `__simd_*`, que este teste não chama (o `libm_simd.c` que os exporta não estava nesse libSystem),
e o `dyld_stub_binder`.

Duas coisas achadas no caminho:
- Antes da correção do `DispatchTimeoutResult`, o teste caía com SIGSEGV em `DispatchTimeoutResult.==`: o app passava
  o valor em registrador e o overlay esperava um endereço.
- Com o `build/esp` mais antigo da mesma árvore, qualquer Mach-O Swift travava no `macho_load` com `--smp 2` ou mais,
  sem mensagem, e carregava com `--smp 1`. Um Mach-O em C carregava nos dois casos. Com o kernel e a ESP atuais isso não se
  repetiu; a causa não foi investigada.

A fatia arm64 (`MOS_ARCH=arm64 tools/build-libswift-real.sh`, do zero) também fecha com rc=0. O placar arm64 dá
menos (libswiftCore 14.745/15.017, Runtime 1.925/1.940, `_DarwinFoundation1` 95/132) porque o medidor soma os nomes de
todas as arquiteturas do `.tbd`: os ausentes que olhei são do x86_64 (`Float80`, as sobrecargas do `tgmath` com
`Float80`, especializações do unwinder do x86), mas isso não foi conferido arquitetura por arquitetura.

O teste ganhou depois metadados por nome mangled (`_typeByName("Si")`, `"SaySiG"`,
`swift_getTypeByMangledNameInContext("Si")` sem contexto) e `Mirror` de classe e de struct genérica: 30 linhas
`swiftrt: ok` na VM (`--smp 4`).

#### Foundation Swift e SwiftUI na VM (13 dez. 2026, QEMU/TCG, `--smp 4`)

Mesma ESP, com o `Foundation` Swift e o `SwiftUI.framework` (OpenSwiftUI, `tools/build-swiftui-objc.py`) do build
completo:
- **Foundation**: o `tools/fdnprobe/main.swift` compilado pelo `swiftc` do Xcode contra o SDK (não contra o
  `build/swift/objc`) deu `FDN-OK 34/34` na VM.
- **SwiftUI**: `userland/tests-swiftrt/swiftui/main.swift`, um app com `App`, `WindowGroup`, `@StateObject` com
  `@Published`, `@State`, `VStack`/`HStack`/`List`/`Button` e `onAppear`, que sai sozinho. Na VM:

  ```
  swiftui: App.init
  swiftui: onAppear
  precondition failure: Swift metadata failure: "Si", context <<< invalid type >>> (0x0), args 0x0
  swiftui: contagem 2
  swiftui: APROVADO
    ok  swiftuiteste (Mach-O SwiftUI): App, WindowGroup, estado e onAppear
  ```

  Isso prova que o app sobe, monta a cena, chama o `onAppear` e o estado muda. No autoteste não há sessão de usuário,
  então a janela não aparece na tela (o desenho foi conferido à parte, mais abaixo). O `precondition failure` vem do `Metadata.cpp` do Compute
  (o AttributeGraph do OpenSwiftUI), não é fatal e não foi investigado. Na mesma VM, o runtime acha `"Si"` sem contexto,
  então a falha está no metadado que o Compute passa, não na busca.

O que precisou mudar para o app subir:
- **`SceneBuilder`**: no SDK é `struct`, no OpenSwiftUI é `enum`, e o tipo entra no nome mangled (`…SceneBuilderV…`
  contra `…O…`). O `tools/build-swiftui-objc.py` agora troca para `struct` (`UI_PATCHES`). Comparei o tipo de todas as
  declarações públicas dos `.swiftinterface` do SwiftUI e do SwiftUICore com o fonte: dos 496 nomes em comum, só esse
  divergia.
- **Entradas do código inline do SDK** (`@usableFromInline internal`): o `WindowGroup { }` do SDK chama
  `WindowGroup.init(id:title:lazyContent:)`, e o `ForEach(...)` chama `ForEach.create(...)`. O OpenSwiftUI não tem
  nenhum dos dois. Estão em `userland/sdk/swift-objc/SwiftUI/UI/MOSSDKInline.swift` e
  `.../Core/MOSSDKInline.swift`. O `create(_:id:content:)` sem restrição fica no módulo UI porque o SDK o mangla como
  extensão de outro módulo (`…ForEachVAAE6create…`).

Cobertura dos nomes Swift do SDK pelo `SwiftUI.framework`: 4.274 de 21.332 do `SwiftUI.tbd` e 23.335 de 46.062 do
`SwiftUICore.tbd` (presença de nome, medido no framework antes destas mudanças). É a maior lacuna da pilha Swift.

Autoteste inteiro com os dois testes Swift na imagem: uma rodada deu `teste: 1 FALHA(S)` (o `limiteteste`, "a memória
do encerrado voltou", que compara as páginas livres antes e depois do jetsam) e a seguinte deu
`teste: TODOS OS TESTES OK`. Sem os testes Swift, uma rodada deu tudo ok. A relação com os processos Swift não foi
provada nem descartada.

Os dois testes Mach-O Swift não são compilados pelo `tools/build.sh`: saem do `swiftc` do Xcode à mão (comando no topo
de cada `main.swift`) e entram em `/Sistema/Programas`.

#### Desenho da janela SwiftUI numa sessão de usuário (13 dez. 2026, QEMU/TCG, `--smp 4`)

Para ver a janela, a imagem de teste sobe sem autoteste e sem o assistente (`mkimg --test-overlay` com
`com.mos.teste.sem-assistente`), e um `LaunchDaemon` com `RunAtLoad` abre o app na sessão do Visitante. A captura é o
`screendump` do QMP e os cliques são eventos `input-send-event` absolutos (a VM usa `usb-tablet`).
- O app de teste (variante de `swiftuiteste` que fica aberta 90 s) desenhou "Olá, mOS", a contagem, o botão "mais" e as
  três linhas da `List`. Dois cliques no botão levaram a contagem de 2 a 4: ação do `Button`, `@Published` e novo
  desenho funcionam.
- Uma sonda de estilo (textos com `.font(.system(size: 40))`, `.largeTitle`, `.title`, `.headline`, `.bold()`,
  `.foregroundColor(.red)`, `.foregroundStyle(.blue)`, um `Rectangle` e um `HStack` com `Spacer`) mostrou, antes das
  correções, todo texto em 13 pt, regular e preto. O layout já estava certo. Depois das correções abaixo, cada linha sai
  no tamanho, no peso e na cor pedidos.

O que estava errado, todos casos gerais:
- `CFGetTypeID` de um `NSFont` dava 1, então o `CTFont` gravado em `NSFont` nos atributos não era reconhecido como
  `CTFont` (`CTFontGetTypeID()`): o `NSFont` agora devolve o mesmo id (`cfcollections.c`).
- O libSystem não tinha `CTFontDescriptorCreateWithAttributesAndOptions` (o app saía com 127 ao pedir `.title`):
  agora tem (`ct_textstyle.c`).
- O `desc_weight` do CoreText lia o peso numérico antes do traço simbólico, então `.bold()` (peso regular + `.boldTrait`)
  saía regular. O traço de negrito agora vale por cima (`coretext.c`).
- A cor do texto chega como `NDColor` do shim do OpenSwiftUI, que o arquivo de atributos do mOS não enxerga nesta
  variante; ele agora lê os componentes por reflexão e, para um `NSColor`, por `mos_color_rgba` (`swiftbridge.c`).
- O título da janela era fixo em "App". Agora é o `title:` do `WindowGroup` ou o nome do app (`CFBundleDisplayName`,
  `CFBundleName` ou o nome do processo), como no macOS.

Com essas mudanças, o autoteste inteiro (com `swiftrtteste` e `swiftuiteste`) deu `teste: TODOS OS TESTES OK`.

Ainda diferente do macOS na mesma captura: a `List` sai como texto empilhado (sem o estilo de lista do macOS), e a
janela abre em 640×480 fixos em vez do tamanho ideal do conteúdo.

#### Um app de terceiros com SwiftUI: Postico 2.3.5 (13 dez. 2026, QEMU/TCG, `--smp 4`)

Para escolher o app, medi a fatia x86_64 de três apps instalados no Mac de desenvolvimento que ligam o SwiftUI, sem
`SC_Info` nem `LC_ENCRYPTION_INFO` com `cryptid` ≠ 0. A conta compara os imports com a união do que a ESP de teste
exporta: o `libSystem.mos` mais as dylibs Mach-O em `/usr/lib/swift` e `/System/Library/Frameworks`. O `machocheck`
sozinho não serve aqui, porque não olha os overlays Swift.

| App | imports | ausentes | maiores lacunas |
|---|---|---|---|
| Postico 2.3.5 | 2.098 | 12 → 5 | StoreKit 7 (resolvidos), 5 `$INODE64` que o carregador já resolve |
| Usage for Claude | 3.615 | 374 | Charts 130, SwiftUI 98, StoreKit 75, Foundation 31 |
| Tailscale | 2.746 | 418 | AppIntents 246, SwiftUI 100, Charts 40, Foundation 18 |

Os 7 nomes do Postico são do StoreKit 2 (`AppTransaction.refresh()`, `VerificationResult`). Agora há a parte Swift do
StoreKit (`userland/sdk/swift-objc/StoreKit/StoreKit.swift`: `VerificationResult`, `VerificationError`,
`StoreKitError`, `AppTransaction`), ligada pelo `tools/build-swift-overlays-sdk.sh` no mesmo binário do framework que o
`StoreKit.m`, como no macOS. O `tools/build.sh` usa esse binário como a fatia da arquitetura quando ele existe. Sem App
Store no mOS, `AppTransaction.shared` e `refresh()` lançam `StoreKitError.unsupported`: nada aqui fabrica compra ou
recibo.

Na VM, numa sessão do Visitante (mesmo método da sonda SwiftUI, com o `.app` inteiro na imagem), o Postico abriu com a
barra de menus (File, Edit, View, Navigate, Connection, Developer, Window, Help) e a janela "Servers". O app mostrou o
próprio aviso de licença ("The license could not be verified… Postico will launch in Trial Mode"), e um clique em OK
deixou a janela com o item "Untitled Server". Defeitos de desenho na mesma captura: o item da lista sai cortado ao meio,
os três botões no pé da coluna esquerda se sobrepõem, e "App Store Version (…)" sai truncado. Não investiguei se essas
partes são AppKit ou SwiftUI. Também não testei conectar a um servidor.

Mais tarde no mesmo dia, ainda em QEMU/TCG, corrigi o botão pull-down "Manage Servers" do pé da coluna. As mudanças
valem para todo app:
- **Queda ao clicar (SIGSEGV em `abs_rect`).** O app converte o ponto para a `superview` do `contentView`, que é o
  `NSThemeFrame`, e chama `hitTest:` nela. Agora as conversões tratam o `NSThemeFrame` como a janela (`appkit.c`), e
  ele responde ao `hitTest:` repassando ao `contentView` (`nsurl.c`).
- **Menu no meio da janela.** O `GUI_WIN_CREATE` centraliza toda janela nova. Agora a janela sem moldura (menu,
  popover, dica) fica no `contentRect` pedido, como no Cocoa (`w_order_in`, `appkit.c`).
- **Desenho do botão.** O pull-down agora tem bezel arredondado, título no `alignment` da célula (bits 26–28 do
  `NSCellFlags2`, lidos no nib) e seta em chevron (`appkit_controls.c`, `appkit_nib.inc`). O nib também passa
  `NSPullDown`, `NSMenu` e `NSIsHidden`.

Resultado na VM: o menu abre logo abaixo do botão, com Import Servers…, Export All Servers… e Library Preferences…, e
não há queda. Com essas mudanças, o autoteste deu `teste: TODOS OS TESTES OK`, `swiftrt`/`swiftui: APROVADO` e
`teste-sh: OK (13/13 trechos)`. O `smpteste` FALHOU, como já falhava antes. Ainda diferem do Postico no macOS: os
botões + e de chat da barra, a lupa do campo de busca, o destaque da linha selecionada e o tamanho da janela.

Não testado: nada arm64 na VM. Os testes de host do CoreText (`tools/coretext_host.c`, `tools/ctrun_host.c`) não rodaram
depois da mudança no `desc_weight`: só montam no Linux (o `objc_msg.S` é ELF), e o `tools/build.sh` não os chama.

#### Nomes que só diferem pelo contexto de extensão (13 dez. 2026)

A mesma declaração sai com dois nomes mangled conforme o módulo em que a extensão está. A Apple declara, por exemplo,
`EnvironmentValues.dismiss` no módulo do tipo (`…EnvironmentValuesV7dismiss…`). O OpenSwiftUI declara numa extensão do
outro módulo, que também tem o nome ABI `SwiftUI` (`…EnvironmentValuesVAAE7dismiss…`). O mesmo vale ao contrário.
Sem um dos nomes, o app não carrega. Na build da época, 1.069 nomes do `.tbd` do SwiftUI/SwiftUICore do SDK faltavam
só por um `AAE` (158 em que o nosso tem `AAE` e o SDK não, 911 o contrário).

- `tools/swiftui-apelidos.py <SwiftUI> [MacOSX.sdk]` gera `userland/sdk/swift-objc/SwiftUI/apelidos-sdk.txt`. Só entram
  pares em que um nome do `.tbd` que nos falta fica igual a um export nosso ao tirar ou pôr um `AAE`. O arquivo guarda só
  nomes do `.tbd`.
- `tools/macho-alias.py <dylib> <pares>` acrescenta os apelidos na export trie (LC_DYLD_INFO ou LC_DYLD_EXPORTS_TRIE),
  apontando para o mesmo endereço. É a trie que o dyld e o `trie_find` do `kernel/compat/macho.c` leem. O linker do zig
  0.17.1 não tem `-alias_list` e resolve `N_INDR` errado, por isso o passo é pós-link.
- O `tools/build-swiftui-objc.py` aplica a lista no fim do link do SwiftUI.framework.

Medido no host com `dyld_info -exports`: 1.073 apelidos na trie (43.577 exports). Cobertura do `.tbd` do SDK:
SwiftUI 4.396/21.332 e SwiftUICore 24.293/60.223 (o `.tbd` do SwiftUICore conta 60.223 nomes `_$s` nesta leitura). Nomes
do SwiftUI que faltam aos apps: Usage for Claude 98 → 85, Tailscale 100 → 82.

Na mesma rodada:

- `ScrollViewReader`/`ScrollViewProxy` (`SwiftUI/UI/MOSScrollReader.swift`) com o layout `@frozen` do
  `.swiftinterface`. O `.id(...)` mede o quadro da view (patch do `IDView` em `CORE_PATCHES` mais
  `SwiftUI/Core/MOSIDFrames.swift`), e o `scrollTo` rola o menor `ScrollView` do mOS que contém esse quadro. Diferente
  da Apple: os ids de `ForEach` sem `.id` não entram, e a busca vale para a janela inteira.
- `menuIndicator(_:)` e `EnvironmentValues.menuIndicatorVisibility`: o `Menu` do mOS tira a seta com `.hidden`.
- O offset do `ScrollView` passou a ser `@Published` num `ObservableObject` lido por uma view filha. Antes a roda e o
  `scrollTo` mudavam uma classe que o grafo não via.

Na VM (QEMU/TCG, sessão do Visitante): o `Menu` com `.menuIndicator(.hidden)` sai sem a seta, e o outro sai com ela. O
`scrollTo(30, anchor: .top)` achou 40 quadros e levou o offset do slot a 596 (conteúdo 796, viewport 200), medido por
log. A tela não chegou a mostrar a rolagem, por causa do defeito abaixo.

**Defeito (corrigido no fonte em `fd242b2d`, não reexecutado na VM): atualização assíncrona de uma janela com muitas
views derruba o app.** Basta mudar um `@Published` fora
de uma ação de view (por exemplo, num `DispatchQueue.main.asyncAfter`) com duas colunas de 20 `Text` em `ForEach` lado
a lado. O app aborta com `malloc: *** error for object …: pointer being freed was not allocated`. A roda do mouse num
`ScrollView` de 40 linhas também derruba, e às vezes a mensagem é `precondition failure: accessing attribute in a
different namespace`.

Com um backtrace temporário no `free` do libSystem, só na build de rascunho, apareceram os quadros abaixo. Esse
backtrace não foi para o repo.

- O objeto liberado duas vezes é um `Swift._ContiguousArrayStorage<SwiftUI.DisplayList.Item>`.
- A pilha passa por `ShapeStyledDisplayList.updateValue` → `StatefulRule.value.setter` → `IAG::Graph::value_set_internal`
  (Compute, `Graph.cpp:1639`, o `assignWithCopy` do valor antigo).

Não depende das mudanças desta rodada: o caso mínimo não usa `.id`, `ScrollView` nem `Menu`. Casos que não derrubam,
medidos:

- mudança assíncrona de `@State` ou de `@Published` em views pequenas;
- um par de colunas com 3 `Text`;
- uma coluna só com 20.

Uma hipótese medida e descartada: a região de dados do AttributeGraph não cresce nesse caso (nenhuma chamada a
`vm_remap`). A suspeita seguinte é a comparação de valores do Compute (`Comparison/Compare.cpp`, projeção de enum no
lugar). Não confirmei.

Causa achada depois, no `fd242b2d`: o `util::vector` do Compute guardava as entradas num array inline que o compilador
destrói sozinho. Quando o vetor passa da capacidade inline, o `realloc_vector` copia os bytes para o heap com `memcpy`,
e as cópias ficam no buffer inline. No fim, o destrutor implícito destrói essas cópias de novo. Com `util::cf_ptr` (a
pilha de subgrafos do `Subgraph::update`, 32 inline), cada entrada recebe um `CFRelease` a mais. Com mais de 32
subgrafos filhos sujos, um subgrafo em uso chegava a zero. O `COMPUTE_PATCHES` do `tools/build-swiftui-objc.py` põe o
buffer numa union anônima. O caso mínimo (duas colunas de 20 `Text`) e a roda do mouse com 40 linhas **ainda precisam
rodar de novo na VM**.

Autoteste da VM com este SwiftUI (QEMU/TCG, `--smp 4`). Na primeira rodada o `swiftrtteste` parou no caso "fila
concorrente, grupo e fila serial": nenhuma linha por mais de 20 min, apesar do `wait` de 10 s. A segunda rodada passou:
`swiftrt: APROVADO` e `swiftui: APROVADO` (App.init, onAppear, contagem 2). A linha final `teste: TODOS OS TESTES OK`
não foi conferida nessa rodada. O travamento do Dispatch ficou registrado como intermitente, sem causa achada.

#### FoundationInternationalization (14 dez. 2026)

O Foundation Swift do mOS compilava só o FoundationEssentials do swift-foundation (`d53ce9ce`). Os estilos de
formatação, o Locale e o Calendar pela ICU, a leitura de números e o `Date.FormatStyle` vinham de um overlay feito à mão,
parcial. Agora o `tools/build-swift-foundation-objc.sh` compila também o FoundationInternationalization (69 arquivos) e o
`_FoundationInternationalizationData` (tabelas do CLDR em Swift) no mesmo módulo `Foundation`, sobre a libicucore do mOS
(ICU4C 74.2). **Ligado por padrão** (`MOS_FI=0` desliga). O build deixa a marca `overlays/Foundation.fi` quando o FI
entra; com ela o `build-swiftui-objc.py` passa `-D MOS_FI` e tira os estilos das Extras do SwiftUI (`de242761`, a
frente SwiftUI mediu a cadeia em x86_64 e arm64).

Peças:

- `userland/icu-apple/`: as funções que o FI chama e que só a libicucore da Apple tem (`ualoc_canonicalForm`,
  `ualoc_getAppleParent`, `uatmufmt_getTimePattern`/`getListPattern`, `uameasfmt_getUnitsForUsage`,
  `uatimezone_open`/`close`/`getDisplayName`, `udat_patternCharToDateFormatField`, `udtitvfmt_setAttribute`). Escritas
  do zero sobre a API pública do ICU4C, nada da ICU da Apple. O `tools/build-icu.sh` compila o arquivo dentro da libicucore,
  nas duas arquiteturas (as 10 aparecem no `nm` de `build/icu` e de `build/icu-arm64`). Limites: o
  `uameasfmt_getUnitsForUsage` só responde temperatura, e o `udtitvfmt_setAttribute` só aceita `MINIMIZE_NONE`.
- `userland/sdk/swift-objc/_FoundationICU/`: o módulo C com os cabeçalhos da ICU que o FI importa.
- No overlay, o que o FI passa a dar fica em `#if !MOS_FI` (IntegerFormatStyle, Duration e ByteCount, parte do
  `Locale.Language`, os símbolos do Calendar, as caixas por locale da String). Os comparadores e o `SortDescriptor`
  continuam do overlay.
- O `libswiftFoundation` ganha o `LC_LOAD_DYLIB` de `/usr/lib/libicucore.A.dylib`.

Medido:

- Host (Rosetta, contra `build/icu`): `tools/icu_apple_ext_host.cpp`, `icu_apple_ext: 17/17 ok`.
- Exports Swift do `libswiftFoundation` x86_64 que existem no `Foundation.tbd` do MacOSX.sdk: 8758 → 10508 de 19175
  (45,7% → 54,8%), sem nenhum símbolo perdido.
- Tempo só do passo do Foundation, no Mac (a máquina compartilhada com outras sessões): x86_64 84 s → 100 s, arm64
  76 s → 107 s (com FI, rodadas seguidas no x86_64 variaram de 72 s a 133 s). O `build-icu.sh` religa a libicucore em
  ~8 s por arquitetura quando o `mos_apple_ext.cpp` muda. O build completo não foi medido.
- Caminhos do script (x86_64, mesma árvore): sem `MOS_FI`, 319 fontes, sem libicucore e sem a marca, igual ao de antes;
  `MOS_FI=1` com `MOS_ICU_SRC` apontando para uma pasta que não existe, aviso e o mesmo resultado; `MOS_FI=1` com o
  fonte, 392 fontes, libicucore ligada e a marca.
- VM (QEMU/TCG, harness, boot novo, dylibs Swift e libicucore enviadas pelo disco de troca):
  `userland/tests-swiftobjc/foundation-fi` (montado por `tools/test-foundation-fi.sh`) deu `foundation-fi: 23/23 ok`.
  São números, moeda, porcentagem, leitura de números, datas em en_US e pt_BR, ISO 8601, `Duration`, lista, tamanho,
  nomes de idioma e região, `maximalIdentifier`, meses e dia da semana. O mesmo `main.swift`, compilado com o swiftc do
  Xcode e rodado no macOS, deu 23/23 com as mesmas respostas.

- VM arm64 (QEMU/TCG, tradutor a64rt, VM com 1,5 GiB): o mesmo teste montado com `MOS_ARCH=arm64
  tools/test-foundation-fi.sh`, sobre o `libswiftFoundation` e a libicucore universais (`lipo-mos.py`), deu
  `foundation-fi: 23/23 ok` e saída 0 (79775 blocos traduzidos pelo JIT). Com os 512 MiB padrão do harness, o app
  arm64 é recusado ("sem memória para o libSystem arm64").

`Date.ComponentsFormatStyle` completo (14 dez. 2026): `userland/sdk/swift-objc/Foundation/DateComponentsFormatStyle.swift`
toma o lugar do stub do swift-foundation, que só trazia o `Field`. Ele tem:

- `Style`, com os cinco estilos;
- `fields`, `calendar`, `locale` e `isPositive`;
- `format(Range<Date>)` e os estáticos `components(style:fields:)` e `timeDuration`;
- `DiscreteFormatStyle` e `Codable`.

Os campos saem do `Calendar`, cada unidade do `ICUMeasurementNumberFormatter` e a lista do padrão de unidades de tempo;
o `spellOut` usa o `UNUM_SPELLOUT`. No condensado, o `uatmufmt_getListPattern` (`mos_apple_ext.cpp`) passa a juntar
só com espaço, e isso vale também para o `Duration.UnitsFormatStyle`.

Medido:

- No SDK, o tipo tem 95 exports Swift e o `libswiftFoundation` x86_64 agora tem os 95 (antes eram 40).
- O `foundation-fi` ganhou 21 verificações (44 no total) com as respostas do Foundation do macOS: 44/44 no macOS,
  44/44 na VM x86_64 (QEMU/TCG). Elas cobrem os estilos em en_US, pt_BR, de_DE e fr_FR, a faixa vazia, o singular, o
  mês e o ano, o `timeDuration` posicional ("1:02:05"), as fronteiras do `discreteInput` e o Codable.
- ICU no host (`icu_apple_ext_host.cpp`): 18/18.
- arm64: 44/44 na VM (6ed328db, medido pela coordenação com o kernel e o a64rt do HEAD). A trava que vi antes, ao
  criar o segundo `Locale`, vinha de um `a64rt.mos` velho na minha ESP, de antes da correção do `lzcnt` (30106988):
  no Nehalem do TCG o CLZ saía errado e a thread girava no JIT. Não era defeito do Foundation.

O que ficou diferente do macOS:

- O `discreteInput(before:)` do macOS dá 2 ulps antes da fronteira e o do mOS 1. O teste confere o sentido: texto
  diferente, a menos de 1 µs.
- Com a ICU 74.2, o segundo abreviado em pt_BR sai "s"; o macOS 26 dá "seg". É dado do CLDR, e o teste tira o segundo
  desse caso.
- No `DiscreteFormatStyle`, o início da faixa fica fixo e o fim anda. O SDK não documenta qual ponta anda.
- O `isPositive` não muda o texto.

#### Rolagem do macOS 10.15 no SwiftUI (14 dez. 2026)

`_ScrollView` (com `Main` e `_ScrollViewRoot`), `_ScrollViewConfig`, `_ScrollViewGestureProvider`, `_ScrollViewProxy`,
`_ContainedScrollViewKey`, `_scrollable` e `_AligningContentProvider`, `_ScrollableLayout` com
`_ScrollableLayoutProxy`, `_ScrollableLayoutItem` e `_ScrollableLayoutView`, `_PagingView`, `_ScrollViewBoundsModifier`
e o `2`, e no SwiftUICore `_ScrollLayout`, `_ScrollViewAnimationMode` e `Transaction._scrollViewAnimates`
(`UI/MOSFrenteCompat.swift` e `Core/MOSFrenteCompatCore.swift`). Tudo sobre o ScrollView do mOS. Limites: a medida de um
item do `_ScrollableLayout` é o tamanho proposto, o estado do layout recomeça a cada atualização e o
`_ScrollViewProxy.setContentOffset` atualiza a Binding do deslocamento, mas não move a rolagem visível.

Medido:

- Exports da família no `SwiftUI` x86_64 contra o `SwiftUI.tbd` do SDK: 37 → 348 → 355 de 368.
  - O 355 veio com as conformidades internas do macOS: `AligningContentProviderLayout: UnaryLayout` (com o
    `sizeThatFits` e o `placement`), os dois `_ScrollViewBoundsModifier` como `MultiViewModifier` em vez de
    `UnaryViewModifier`, e `_ContainedScrollViewKey: HostPreferenceKey` (SPI).
  - Faltam 13, todos `WP`.
  - O SwiftUI inteiro: 11141 → 11473 (31b5da9f) → 11678 de 20993 exports Swift. O último número inclui o trabalho
    de outras frentes.
- Os `WP` que faltam não são defeito do mOS. O swiftc do Xcode, no host, não emite símbolo `WP` em dois casos, com
  ou sem `-enable-library-evolution`; só emite o `Mc`:
  - uma conformidade genérica cujo tipo associado depende do parâmetro (por exemplo, `body: some View` num tipo
    genérico);
  - uma conformidade a um protocolo resiliente de outro módulo, que é o caso do `PreferenceKey` do Core num tipo da
    camada UI.
  Os clientes chegam a essas tabelas pelo `Mc`. Nos 65 apps deste Mac (`/System/Applications` e `/Applications`),
  nenhum importa `WP` de tipo genérico do SwiftUI. Dos 50 `WP` do SwiftUI que eles importam, faltam 5 no mOS, e
  nenhum por causa do compilador: os tipos inteiros não existem (`GroupedListStyle`, `WheelPickerStyle`,
  `LazyPageTabViewStyle`, `ZoomNavigationTransition`, `BorderlessMenuPickerStyle`).
- Esses 5 tipos entraram depois (`MOSFrenteCompat.swift`), com os estáticos `.grouped`, `.wheel`, `.lazyPage` e
  `.zoom(sourceID:in:)`. Cada um desenha como o equivalente do mOS: lista com recuo, picker inline, menu, a barra
  de abas e a troca de tela sem animação.
  - Os 50 `WP` que os apps importam existem todos agora.
  - Dos 4323 símbolos únicos com prefixo `$s7SwiftUI` que os 65 apps importam, faltam 803 (eram 823). Desses, 413
    são extensões de outros módulos (os frameworks privados dos apps) e não são do SwiftUI. Os **390** que faltam de
    fato estão em [swiftui-imports-faltam.tsv](swiftui-imports-faltam.tsv): 71 de `View`, 38 de
    `EnvironmentValues`, o `UIViewControllerRepresentable` e o `UIHostingConfiguration` do iOSSupport, o
    `LazyLayout_V1` e o `ImageRenderer`.
  - O `swiftui-rolagem` ganhou 5 verificações (o picker em roda, a lista agrupada e as abas em páginas montadas numa
    janela) e deu 25/25 na VM x86_64.
  - **Depois (14 dez., frentes compat e SwiftUI):** faltam **269** dos 390. A conta é feita na export trie do
    SwiftUI (o `nm -gU` não vê os apelidos do `macho-alias`).
    - A frente compat cobriu a sua parte. Ficam de fora só 4 símbolos, que são de iOS: `uiImage`, `_uiImage`,
      `uiSceneOpenURLOptions` e `originatingProcess`.
      - `ImageRenderer(_content:)` e `_scale`/`_isOpaque`/`_colorMode`/`_proposedSize` (f023ced7).
      - `OpenURLOptions` e `onOpenURL` com opções (f023ced7). O `onOpenURL` delega ao de um argumento, que ainda é stub.
      - `InterfaceIdiom` e `EnvironmentValues.interfaceIdiom` (2149a25d). Dá `.mac`.
      - `LazyLayout_V1` com os 13 tipos `_LazyLayout_*_V1` e a raiz `_LazyLayoutRoot_V1` (d3290d27). Eles passam por
        um `Layout` comum, que monta todas as subviews e não é preguiçoso.
    - Nos meus testes do `swiftui-rolagem` (VM, TCG, 2 núcleos, 512 MiB), deu 39/39:
      - uma imagem de 20x10 sai com 40x20 em `_scale` 2;
      - uma pilha `LazyLayout_V1` mede 30x30 e põe as subviews em y 0 e 10.
    - Medido de passagem: no mOS, o `fittingSize` do `NSHostingView` devolve o quadro do host para qualquer view.
      Ele não mede o conteúdo, e um check que confia nele passa sem medir.
- VM (QEMU/TCG, harness, boot novo): `userland/tests-swiftobjc/swiftui-rolagem` (montado por
  `tools/test-swiftui-rolagem.sh`) deu `swiftui-rolagem: 20/20 ok`. Cobre a configuração, a transação, `_scrollable`,
  o layout (100 itens, 15 montados no viewport de 300 pt), as páginas e os limites (nil fora, o viewport dentro).
- Compilou em x86_64 aqui e em arm64 na frente SwiftUI (`--from UI`, rc=0).

#### Carregador: aberturas seguidas de um app grande (14 dez. 2026)

A partir da terceira abertura seguida do mesmo app, o `abrir` do harness respondia "ninguém abre isso". A causa não
era o Launch Services, que só repassa a recusa: era o carregador Mach-O (`kernel/compat/macho.c`). Ele montava cada
imagem num `kcalloc` do tamanho dela, e acima de 256 KiB o `kmalloc` pede páginas físicas contíguas. Depois de alguns
processos a memória fica picada, e um executável Swift de 14 MiB era recusado com 136 MiB livres
(`kmalloc: sem memória para 14782464 bytes`). A montagem direta nas páginas do processo, que já existia só a partir de
16 MiB, passa a valer desde 256 KiB (`MONTA_DIRETO_MIN`). A mudança entrou na main dentro do `e321b815`.

Medido no QEMU/TCG, no harness (512 MiB, ESP sem `.autoteste`), com o `swiftui-rolagem` aberto em sequência:

- sem a mudança: ok, ok, depois recusado da 3ª à 5ª;
- com a mudança: 6/6 e, num boot novo, 5/5, todos `20/20 ok`.

Não foi medido com apps de outro tipo nem com mais de seis aberturas.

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

**Medido em 14 dez. 2026 (QEMU/TCG no Mac, harness `tools/mosctl.py`, VS Code 1.145.3 `darwin-arm64`, só arm64,
pelo tradutor):**

- O carregador recusava o app ("Electron Framework.framework: arquitetura arm64 não suportada (o processo é x86_64)").
  O `ls_cur` global do `macho.c` era trocado no meio do link: ler o framework de 196 MB solta a trava grande, e a
  `SYS_DYLD` de outro processo x86_64 punha a arquitetura dele. Agora `link_add` e `resolve` usam `K->arch` e a
  `SYS_DYLD` devolve o valor anterior (dentro do `1d7bae33`). Depois disso o `Electron Framework` (189 MiB, compartilhado)
  e o `a64rt` carregam e o processo `Code` inicia.
- Com a VM de 512 MiB do harness o framework não é lido ("dfs: sem memória para Electron Framework"); o teste usa
  `boot --mem 4096 --smp 2`.
- **Com o JIT** (padrão) o `Code` morre com SIGTRAP: `brk #0` em `Electron Framework+0xEAC368`, o CHECK do índice de
  balde do PartitionAlloc (tamanho em `[x20+0x10]` passa do limite). **Com o interpretador** (`/Sistema/Biblioteca/a64/
  interpretador` na ESP) o mesmo app passa desse ponto e lê `main.js`, `mainImpl.js` e `locale.pak`: o erro é do JIT.
  O trecho isolado (`tools/a64tests/jit_bucket_clz_ror.c`, `9f0fff6a`) bate nos dois motores no host, então o valor
  errado vem de antes. Repassado à frente do tradutor; não corrigido.
- Na rodada com o interpretador o NVMe da VM expirou um comando ("leitura lba 337048 falhou") e o app caiu sem os
  arquivos. Pendência à parte (kernel/dev).
- Janela do VS Code na tela: **não** nesta rodada.

**Build completo de 14 dez. 2026, 03:20** (macOS, cópia limpa do HEAD `7d963cba` por `git archive`, sem os rascunhos
fora do git): `rc=0`, `verificar-imagem-arm64: 106 biblioteca(s), 0 problema(s)` (com o `lipo-mos --copiar-sem-par`
do `487ef893` as `libswift_DarwinFoundation1/2/3` entram e o `libswiftDarwin` arm64 fecha). Runtime Swift x86_64 real
na ESP (exports da fatia x86_64 por `nm -gU`): `libswiftCore` 16060, `libswift_Concurrency` 1490,
`libswiftCoreGraphics` 391, `libswiftDarwin` 189, `libswift_DarwinFoundation1` 134; todas universais.
Na VM (QEMU/TCG, harness, mesma ESP): `swiftrtteste` deu `swiftrt: APROVADO`. O VS Code arm64 com o JIT (que já
tem a correção do `lzcnt` sob o CPUID, `30106988`) **passa do PartitionAlloc**, sem SIGTRAP. Rodada 1: chega ao
`notifyd` e fica parado mais de 6 min, sem janela. Rodada 2: 16 leituras do disco de apps falham no page cache
(`pcache[diag]: leitura falhou`, `dfs: não foi possível ler resources.pak / v8_context_snapshot.arm64.bin / icudtl`)
e o Chromium cai num CHECK por "Couldn't mmap icu data file". O que segura o VS Code agora é a leitura do disco de
apps (kernel/fs + nvme), não o tradutor nem o Swift.

Rodada 3 (14 dez. 2026, kernel com as correções do NVMe do `27a8be59` via `build-rapido` sobre a mesma ESP,
`boot --frio --mem 4096 --smp 2`): **nenhuma** linha `pcache[diag]`; o disco de apps lê tudo. O `Code` (pid 3) carrega
o `libicucore` duas vezes, passa do `notifyd`, procura `Contents/Resources/app.asar` (ENOENT, que é o normal: o
VS Code traz a pasta `app/`) e tem 9 faltas de escrita (`erro 0x7`) na área de mmap tratadas com o sinal 30, o padrão
das páginas protegidas do V8. Não houve SIGTRAP nem queda. Depois de 30 min (dois `esperar --app Code` de 600 s e
1200 s) o processo segue vivo **sem janela**: a thread 5 ficou "rodando" com 1154 s de CPU e a 15 com 446 s, as duas
no mesmo `rip` 0x40004101f072, que depois se viu que não é código traduzido (ver a rodada 4).

Rodada 4 (14 dez. 2026, noite, frente vscode-spin; QEMU/TCG, harness `--nome vscode-spin`, `boot --frio --mem 4096
--smp 2`, a imagem da rodada 3 em `build/harness/_img/compat-vsc` e o `apps.img` de `build/frentes/compat/out/vm-vscode`):
- O `rip` 0x40004101f072 é `A64RT_BASE + 0x1f072`, dentro do próprio `a64rt.mos`: o `lk(&J.lock)` do despachante do
  JIT. Repetido, seis threads do `Code` giravam em `while (J.flush_active) pause` e uma em `lk(&J.lock)`, enquanto a
  thread que fazia o esvaziamento do JIT (com as duas travas) ficou **pronta e sem CPU** por mais de 4 min. Causa:
  inversão de prioridade num escalonador de prioridade estrita (detalhes em `docs/tradutor-arm64.md`, "Rodada de
  2026-12-14, noite"). Não era laço do app nem erro de tradução.
- Corrigido no `d7c5adfd`: as travas do runtime param de girar depois de 256 `pause` e 64 `SYS_YIELD` e dormem 1 ms.
  Com esse `a64rt.mos` (mandado por `mosctl.py enviar`), nenhuma thread fica nos laços de trava; o `Code` passa do
  ponto da rodada 3, abre o `node-compile-cache` do `app/`, cria memória compartilhada (`make_memory_entry`) e sobe os
  helpers: `--type=gpu-process` (pid 7), que sai com "Exiting GPU process due to errors during initialization" depois
  de 91.917 blocos traduzidos e 5 esvaziamentos do JIT, `--type=utility` (pid 8) e um segundo `gpu-process` (pid 9).
  Ainda **sem janela**: o GPU process sai porque o ANGLE não inicializa Metal nem OpenGL (`metallib (AIR) não
  executável`), e aos ~1113 s o próprio `Code` cai com SIGSEGV em `a64_jit_invalidate`, depois de um `munmap` do guest
  que levou junto um pedaço de uma estrutura do runtime (alocação do runtime e do guest na mesma faixa da área de
  mmap; não isolado, ver `docs/tradutor-arm64.md`).
- Com a ESP e o kernel do build congelado de `357b8921` (a cópia `raiz/build/frentes/pend` feita por `git archive`),
  o kernel cai logo depois de "processo arm64 pelo tradutor", nas duas tentativas. Na 1ª, falta de proteção geral
  dentro do `kfree` chamado de base+0x151530; na 2ª, `kfree: ponteiro inválido 1a021c0 magic 148 (chamado de
  base+0x151530)` e depois falta de proteção geral e falta de página no `kmalloc` da tela de pânico. Base+0x151530 é o
  laço do `link_keep` (`kernel/compat/macho.c`) que solta os nomes de `K->missing` (os seis `DeveloperToolsSupport`
  ausentes). É corrupção do heap do kernel, não isolada (anotada no quadro, linha vscode-spin). Por isso a rodada 4 usou a imagem da rodada 3.
- Causa do pânico (frente linkkeep, 14 dez. 2026): o `3d2b9ad1` pôs `"ELECTRON_ENABLE_LOGGING=1"` no `envs[]` do
  `macho_load_locked` (`kernel/compat/macho.c`), que ficou com 9 entradas, mas o `envc` padrão continuou 8. O
  `uenv = kmalloc(8 * envc)` sai com 64 bytes e o laço `uenv[i]` (até `nenv = ARRAY_LEN(envs)`) grava a 9ª entrada em
  cima do cabeçalho do bloco vizinho do heap; o `kfree` seguinte desse vizinho (o `link_keep`) pega o lixo. O `a61faa18`
  já tinha tirado a variável, mas não estava no `357b8921`. O kernel agora mede o `envc` por `MACHO_ENV_PADRAO`, com um
  `_Static_assert` contra o `ARRAY_LEN(envs)`; uma cópia com uma variável a mais não compila (conferido).
  Medido no QEMU/TCG, harness `--nome linkkeep`, `--smp 2 --mem 4096`, ESP do build de `357b8921` com o kernel do
  `build-rapido` e o `apps.img` de `build/frentes/compat/out/vm-vscode`: com a correção, o VS Code passou de "processo
  arm64 pelo tradutor", fez os dois `dlopen` do `libicucore` e subiu o `notifyd`, sem exceção, nas 2 de 2 tentativas
  (~2,5 min cada; o app não abriu janela nesse tempo, nem era o alvo). Controle: o mesmo kernel com o `envs[]` de 9
  entradas e o `envc` 8 deu `kfree: ponteiro inválido ... magic 4474666977736269` (texto "ibswiftD") e pânico por
  proteção geral, 1 de 1. Smoke do `mosctl` na mesma VM: 49 ok, 1 ok-sem-janela (`captura`) e 1 sem janela
  (`instalador`), não investigado. Não rodado: o build completo e o VS Code até a janela.

**Fatias de compatibilidade do SwiftUI rodadas na VM** (14 dez. 2026). `userland/tests-swiftobjc/swiftui-compat` é
ligado no macOS por `tools/test-swiftui-compat.sh` contra o SwiftUI.framework de um build. Cobre:
- `AttributedTextSelection`: `replaceSelection`, `indices`, `transform(updating:)`;
- `AttributedTextFormatting`: `ValueConstraint`, a tupla e o `if` do `DefinitionBuilder`, e o `constrain` em
  AttributedString e em AttributeContainer;
- `NewDocumentButton`, `DocumentLaunchView` e `searchable` com tokens num `NSHostingView`;
- `DocumentGroup` e `AlertScene` montados.

Execução no QEMU/TCG, na VM do harness (2 núcleos, 512 MiB, boot do snapshot). Antes de abrir o `.app`, foram mandados
com `mosctl.py enviar` o SwiftUI, os frameworks Swift de que ele depende e as 52 dylibs de `/usr/lib/swift` desse
build. O placar foi **`swiftui-compat: 18/18 ok`**, com 25 imagens carregadas. A primeira rodada deu 17/18: o
`transform(updating:)` guardava a faixa pelo deslocamento antigo. Corrigido no `aa332326`, que passou a usar o
rastreio de índices do Foundation.

Um segundo lançamento na mesma VM, depois de reenviar o SwiftUI de 35 MB por cima do que já estava lá, caiu com
SIGSEGV. O carregador registrou 109 símbolos ausentes e só 20 imagens: o SwiftUI não chegou a carregar. A causa não
foi medida. A mensagem do `aa332326` atribui a falha a "70 MiB livres", e isso está errado: os 70 MiB são do boot
novo, o que passou 18/18, e a VM que falhou tinha 140 MiB livres. Num boot novo, com o mesmo envio, o teste passou.
O arm64 compila e não foi executado.

### A. AppKit, Foundation e os frameworks ObjC

1. **A1. Métrica de métodos** (ver C2) antes de mais código, para saber o que falta dentro de cada classe.
2. **A2. Classes ausentes** em ordem de uso: as 465 de AppKit e 186 de Foundation que faltam, depois QuartzCore,
   Metal, Security, CoreImage, CoreML.
3. **A3. Comportamento**: um teste de host ou de VM por classe ou família de API (`userland/tests-appkit` e afins),
   escrito contra a documentação pública, nunca contra um app.

### R. Tirar o código por app

No libSystem há 34 arquivos com nome de app (14.474 linhas medidas com `wc -l` em `c4691fc7`; eram 14.352), além de
21 linhas do `kernel/compat/macho.c` que citam apps (eram 18). Nenhum arquivo saiu até agora:

| Grupo | Arquivos | Linhas |
|---|---|---:|
| OpenBot | `libcxx_openbot.c` (+ 2 `.inc`), `openbot_cm.c`, `openbot_libc.c`, `openbot_vt.c`, `openbot_swift.c`, `openbot_audiotap.c`, `openbot_gap.c` | 4.642 |
| VS Code | `vscode_media.c`, `vscode_libc.c`, `vscode_cf.c`, `vscode_frameworks.c`, `vscode_consts.c`, `vscode_consts2.c`, `vscode_fwclasses.c` | 4.113 |
| WhatsApp | `wa_small_fw.c`, `accelerate_wa.c`, `wa_small_core.c`/`.h`, `wa_icu.c`, `wa_media_consts.c`, `wa_net.c`, `wa_media_funcs.c`, `wa_consts.c`, `wa_small_deliver.c` | 2.622 |
| Postico | `appkit_postico.c`, `postico_cf.c` | 1.385 |
| Electron/Chrome | `electron_compat.c`, `appkit_electron.c`/`.h`, `chrome.c` | 1.167 |
| Slack | `slack_frameworks.c` | 438 |
| Grok | `swift_rt_grok.c` | 107 |

- **R1.** Cada função vai para o arquivo do framework a que o símbolo pertence (o placar diz qual: a coluna
  "Framework" da prioridade, ou o `.tbd` dono). Um arquivo por PR, com o build e os testes de host passando, e sem
  mudar comportamento no movimento.
- **R2.** O que é gambiarra para um app (valor fixo, atalho que pula o comportamento real) vira o comportamento do
  macOS, ou sai.
- **R3.** As exceções de `kernel/compat/macho.c` viram regras do carregador (por formato de binário, não por app).
- **R4.** Quando o último sair, um teste de host falha se aparecer arquivo novo com nome de app em `userland/libsystem`.

### V. A versão do macOS informada aos apps: 27.2 (14 dez. 2026)

Decisão do usuário: o mOS informa a versão do MacOSX.sdk com que compila, e não mais o 14.0. Os números vêm do SDK e do
host do build, medidos. O SDKSettings.json dá 27.2. O SystemVersion.plist do SDK dá ProductBuildVersion 26B118 e
iOSSupportVersion 27.2. O Mac do build roda o macOS 27.2.1 e dá `uname -r` 27.2.0: desde o 26, o Darwin tem o mesmo
número do macOS.

- **Um lugar só:** `userland/libsystem/mos_versao_os.h`. Leem dali:
  - o `#available`: `__isPlatformVersionAtLeast`, `_availability_version_check` e `os_system_version_get_current_version`;
  - o `_swift_stdlib_operatingSystemVersion`;
  - o sysctl: `kern.osproductversion`, `osversion`, `osrelease`, `version` e `iossupportversion`;
  - o `NSProcessInfo`, o SystemVersion do CF e o Gestalt.
- **O bug corrigido:** o `-[NSProcessInfo isOperatingSystemAtLeastVersion:]` dava false para qualquer 14.x acima do
  14.0.0. Agora ele usa a mesma comparação do `#available` (`mos_os_pelo_menos`). O teste de host é o
  `tools/versao_os_host.c`, que roda no `tools/build.sh` e deu 12/12.
- **Medido com o 27.2** (build completo em `build/frentes/compat`, VM QEMU/TCG):

  | Teste | Antes (14.0) | Com 27.2 |
  |---|---|---|
  | smoke dos apps do sistema (2 núcleos, 1 GiB) | 49 ok, 1 ok-sem-janela, 1 sem janela, de 51 | 50 ok e 1 ok-sem-janela (`captura`), de 51; sem appguard, pânico ou SIGSEGV |
  | `swiftui-rolagem` | 39/39 | 50/50 (o teste cresceu) |
  | `swiftui-compat` | 18/18 | 18/18 |
  | Applite x86_64 (`--smp 1`) | abre a janela | abre a janela "Applite" |
  | Desenho e Abas (frente SwiftUI, 1 GiB) | — | abrem e respondem aos cliques; a aba Ajustes continua colada na barra, defeito que já existia |

- **Fila (o que não ficou bom ou não foi medido):**
  - **Applite arm64** (fatia arm64 pelo `preferir-arm64`, `--smp 1`, 1 GiB): o processo sobe pelo tradutor e, em 600 s,
    não abre janela. O serial não mostra sinal, appguard nem pânico. Não há medida do Applite arm64 com o 14.0 para
    comparar, então não dá para dizer se isso vem da versão.
  - ~~O `smoke --terceiros` contava a janela do `statusbar-demo` como do app~~, e ~~o `mosctl abrir --env MOS_ARCH=arm64`
    não forçava a fatia arm64~~. As duas foram corrigidas pelo harness em 10877582 (medido lá, não aqui).
  - **Os ausentes por app com o 27.2** (14 dez.). A lista completa está em
    [ausentes-27-por-app.tsv](ausentes-27-por-app.tsv).
    - Como medi: medida estática, com o `machocheck --disco-todo` contra o `libSystem.mos` (ou o
      `libSystem-arm64.mos`, para os apps só arm64) e todas as dylibs da ESP do build 27.2. A lista que o
      `dyld-registrar` imprime vem do mesmo cálculo, feito na carga a partir dos imports do binário, então não
      precisei rodar cada app na VM.
    - Corpus: os 84 bundles de `/System/Applications`, `/Applications` e as duas `Utilities` deste Mac (macOS
      27.2.1). Os do sistema são só arm64e e foram medidos pela fatia arm64.
    - Resultado: 64828 ausentes somados. Desses, 56180 são de frameworks privados da Apple, fora do SDK (ex.:
      `Calculate.framework`), e não são alvo. Os outros 8648 são públicos (estão no `.tbd` do 27.2), em 6237
      símbolos distintos. 17 bundles não têm nenhum ausente; entre eles estão os de terceiros Applite, Postico,
      ChatGPT e Cursor.
    - **Novos no 27** (no `.tbd` do 27.2 e fora do 26.5): 671 pedidos, em 590 símbolos. Concentram-se no Weather
      (186), no Xcode (167), no Freeform (70) e no Podcasts (44).
    - **Novos no 26** não dá para separar. Não há no host SDK anterior ao 26 (só 26, 26.5, 27 e 27.2), e a anotação
      `API_AVAILABLE(macos(26…))` / `@available(macOS 26` dos headers e swiftinterfaces só marcou 5 símbolos. Isso
      é um piso, não uma medida.
    - O maior ausente público era do arm64: `objc_retain_xN`/`objc_release_xN`, pedidos por 16 apps. Entraram em
      4b29ff3b e deram 4/4 no mOS (processo arm64). A medida acima já conta com eles.
    - A ESP medida é a do build completo das 11:44. Os novos do 27 mais pedidos são
      `PreferenceKey._preferenceValuesEqual` (11 apps) e `DynamicProperty._propertyStorageSize` (9), e entraram
      depois, no lote 53 da frente SwiftUI (e1eb3b6e). Logo atrás vêm `AppIntents.SyncableEntity` (7) e
      `NSColor.quinaryLabel` (5).
  - ~~O build completo terminou com o `verificar-imagem-arm64` reprovado~~: o `_StoreKit_SwiftUI.framework` (b5fb08ee)
    não tinha fatia arm64. Isso foi corrigido em 67305640. O build completo seguinte, de 14 dez., 11:10:22 às 11:44:34,
    deu `verificar-imagem-arm64: 157 biblioteca(s), 0 problema(s)`.
- **Tempo do build completo** (`MOS_BUILD_COMPLETO=1 tools/build-mac.sh --out build/frentes/compat`, Mac do build,
  máquina compartilhada com outras sessões): **34 min 12 s**. O runtime Swift veio do cache `build/cache/swift-rt`. O
  build anterior, de 10:08:52 às 10:44:28, levou 35 min 36 s. O CLAUDE.md fala em ~20 min, que não reproduzi aqui.

### C. Medição

1. **C1. Corpus amplo.** Hoje o peso vem de 3 pacotes Electron, e eles já estão em 100%. O corpus amplo já existe
   para o `machocheck`: `tools/corpus/manifest.json` tem 300 apps com URL e SHA-256, e 294 foram medidos em 17 nov.
   ([compat-gaps.md](compat-gaps.md), [lacunas-por-dono.md](lacunas-por-dono.md)). O `harness.py` baixa, mede e
   apaga cada app, então não há cópia local para o `--apps` do `sdk-cobertura.py`. O próximo passo é o `harness.py`
   guardar os imports de cada binário (só os nomes) e o `sdk-cobertura.py` ler esse arquivo como peso. Um corpus de dezenas de apps gratuitos e de
   código aberto, de tipos diferentes (AppKit puro, SwiftUI, Catalyst, Electron, Qt, Java, jogos, CLIs), com URL e
   SHA-256 fixados como no `tools/stage-apps-oficiais.sh`. Os apps só dão peso.
2. **C2. Métodos ObjC.** Ler os `@interface`/`@property` dos headers do SDK (só os nomes) e comparar com os
   seletores registrados nas classes do libSystem. A saída é uma coluna "métodos" no placar.
3. **C3. O placar no build.** `tools/build.sh` gera o placar quando acha um SDK, para que cada PR mostre o
   antes e o depois.

## Ordem

0. Placar novo num build do HEAD, com os 132 commits das frentes, e o autoteste da VM.
1. S1 (sem o runtime Swift real nada Swift roda de verdade) e C3 (o placar em todo build).
2. R1 em paralelo, arquivo por arquivo: é mecânico e para o crescimento do código por app.
3. S2 + S3, depois S4.
4. C1 + C2, e então A e E guiados pelo placar.

## Fora do escopo (como antes)

FairPlay e apps da Mac App Store, iCloud/APNs/Sign in with Apple/compras, e vídeo com DRM. Sem código, ícones,
fontes ou imagens da Apple: dos SDKs usamos só os nomes da API (`.tbd` e headers).
