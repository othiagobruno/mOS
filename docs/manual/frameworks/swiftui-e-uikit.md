# SwiftUI, UIKit (Catalyst), Combine e os frameworks Swift recentes

Esta página cobre os frameworks de interface e os frameworks Swift que os apps de macOS modernos ligam: o
`SwiftUI.framework` (feito sobre o OpenSwiftUI), o `NSHostingView`, o UIKit do Mac Catalyst, o Combine, os overlays
Swift desses frameworks e os frameworks pequenos de macOS 13 a 26 (TipKit, FoundationModels, Translation,
ExtensionKit/ExtensionFoundation, DeveloperToolsSupport, Accessibility).

O runtime Swift em si (metadados, `swift_*`, retenção, concorrência), a stdlib e o Foundation em Swift são de
[../compatibilidade/README.md](../compatibilidade/README.md). O AppKit sobre o qual tudo isto desenha é de
[appkit-e-janelas.md](appkit-e-janelas.md).

Levantado em 13 dez. 2026 no `main` (`fed955d2`). Nenhum código da Apple: o SwiftUI vem do OpenSwiftUI (MIT), o
Combine do OpenCombine (MIT), e o resto foi escrito a partir da documentação pública e dos nomes mangled que os apps
importam.

## Resumo

| Framework | Código | Teste registrado (onde, placar, data) |
|---|---|---|
| SwiftUI.framework (para binários da Apple) | [userland/sdk/swift-objc/SwiftUI](../../../userland/sdk/swift-objc/SwiftUI) + OpenSwiftUI fixado por commit, montado por [tools/build-swiftui-objc.py](../../../tools/build-swiftui-objc.py) | QEMU/TCG x86_64 em 14 dez. 2026, SwiftUI 65/65 e rolagem 55/55 |
| UIKit do Catalyst | [userland/frameworks/UIKit](../../../userland/frameworks/UIKit) (ObjC, 4.390 linhas) | `tools/test-catalyst.sh`, host Linux: 55/55 em 10 nov. (branch do PR #21) |
| libswiftUIKit | [userland/sdk/swift-objc/UIKit](../../../userland/sdk/swift-objc/UIKit) | `tools/test-uikit-swift.sh`, host Linux: 28/28 em 15 nov. |
| Combine.framework | OpenCombine 0.14.0 + [userland/sdk/swift-objc/Combine](../../../userland/sdk/swift-objc/Combine) | publishers do Foundation: `tools/test-combine-foundation.sh` 17/17 em 16 nov. |
| Combine em C (reserva no libSystem) | `userland/libsystem/combine_*.c` | `tools/combine_host.c`, `tools/combine_link_host.c` (host; sem placar no commit) |
| PhotosUI (Catalyst) | [userland/frameworks/PhotosUI](../../../userland/frameworks/PhotosUI) + overlay | `tools/test-photosui.sh` 18/18 em 15 nov. ([photosui.md](../../photosui.md)) |
| TipKit | [userland/frameworks/TipKit](../../../userland/frameworks/TipKit) | `tools/test-frameworks-swift.sh`: 14/14 em 18 nov. (`052c70bb`, PR #707) |
| FoundationModels | [userland/frameworks/FoundationModels](../../../userland/frameworks/FoundationModels) | 11/11 em 18 nov. (`fc5d1476`) |
| Translation | [userland/frameworks/Translation](../../../userland/frameworks/Translation) | 11/11 em 18 nov. (`fc5d1476`) |
| ExtensionFoundation | [userland/frameworks/ExtensionFoundation](../../../userland/frameworks/ExtensionFoundation) | 11/11 em 18 nov. (`fc5d1476`) |
| ExtensionKit | [userland/frameworks/ExtensionKit](../../../userland/frameworks/ExtensionKit) | só compila (`6574434c`, 11 nov.) |
| DeveloperToolsSupport | [userland/frameworks/DeveloperToolsSupport](../../../userland/frameworks/DeveloperToolsSupport) | só typecheck, x86_64 e arm64 (`3a346568`, 17 nov.) |
| Accessibility (Swift) | [userland/frameworks/Accessibility](../../../userland/frameworks/Accessibility) | só typecheck (`3a346568`) |

A [rodada de 14 dez.](../../frente-swiftui-uikit.md#estado) exercitou o SwiftUI dentro do mOS x86_64.
Os resultados marcados como host usam o carregador sem o kernel. O framework arm64 foi compilado e ligado,
mas as duas suítes ainda precisam rodar pelo tradutor. Em 16 nov. o `SwiftUITest` arm64 saiu com código 127
por faltar `mos_sui_indicator` (`60963c13`).

## Três SwiftUIs no repositório

Há três implementações com o nome SwiftUI, para públicos diferentes. Só a terceira serve aos apps de terceiros.

| Variante | Onde | Para quem | Como desenha |
|---|---|---|---|
| SwiftUI embutido | [userland/sdk/swift/SwiftUI](../../../userland/sdk/swift/SwiftUI) (Embedded Swift, escrito do zero) | os exemplos do próprio mOS em [userland/samples-swift](../../../userland/samples-swift) (`tools/build-swift-apps.ps1`) | reconcilia a árvore com `NSView`s do AppKit do mOS pela ponte C [userland/libsystem/swiftbridge.c](../../../userland/libsystem/swiftbridge.c), porque o Embedded Swift não tem interop com ObjC |
| OpenSwiftUI nativo | [userland/sdk/openswiftui](../../../userland/sdk/openswiftui) | apps compilados no mOS com a stdlib completa sem ObjC ([userland/samples-swiftui](../../../userland/samples-swiftui), `tools/build-swiftui-app.ps1`) | o host `OpenSwiftUIMOS` desenha a DisplayList num canvas do libSystem ([openswiftui-deps.md](../../openswiftui-deps.md)) |
| **SwiftUI.framework** | [userland/sdk/swift-objc/SwiftUI](../../../userland/sdk/swift-objc/SwiftUI) + OpenSwiftUI | **binários da Apple** que ligam `/System/Library/Frameworks/SwiftUI.framework` | o mesmo canvas, dentro de um `NSHostingView` que é subclasse Swift de verdade do `NSView` |

Até 17 nov. havia uma quarta: um SwiftUI em C dentro do libSystem (13 arquivos `swiftui_*.c`). O commit `e699ed93`
tirou esses arquivos. Ficou só o [userland/libsystem/swiftui_geom.c](../../../userland/libsystem/swiftui_geom.c), com
as funções `mos_sui_*` de geometria que o framework chama.

## SwiftUI.framework

### Como é montado

O `tools/build-swiftui-objc.py` baixa os fontes do OpenSwiftUIProject fixados por commit e SHA-256 (`OpenSwiftUI`
`808ef19d`, `Compute` `41ecaef8`, `OpenRenderBox` `f8b4f1f1`, `OpenAttributeGraph` `46f2e1b8`, `OpenCoreGraphics`
`de4866d0`) para `.tools/osui-src`. Depois compila tudo sobre a stdlib **com** interop ObjC (`build/swift/objc`), com
library evolution e `-module-abi-name SwiftUI`. Assim os símbolos saem com o nome mangled da Apple
(`$s7SwiftUI...`), e não `$s11OpenSwiftUI...`. Sai um dylib só, em
`/System/Library/Frameworks/SwiftUI.framework/Versions/A/SwiftUI`, e uma cópia em `/System/iOSSupport/...` para os
apps Catalyst (o FAT da imagem não tem links simbólicos).

No `tools/build.sh` ele roda depois do runtime Swift, do Combine e do Foundation em Swift, e só se o
`Foundation.swiftmodule` existir. Sem a toolchain Swift 6.4.2 em `.tools/`, a imagem sai sem SwiftUI (o build avisa e
segue). Também há uma fatia arm64 (`MOS_ARCH=arm64`). O motor de grafo é o `Compute`, não o `OpenAttributeGraph`, que
no upstream ainda é `// TODO`.

Duas peças do mOS entram no link:

- **`witness_bridge`**: as tabelas de witness (`WP`) que os binários da Apple usam e o OpenSwiftUI não emite saem com o
  nome da Apple e são preenchidas por `swift_getWitnessTable` ao carregar (`e699ed93`).
- **CoreText sobre o libSystem**: o cabeçalho tem a API da Apple e a implementação é a do libSystem (`d4593f2a`).

### `NSHostingView` e o ciclo de vida

[UI/NSHosting.swift](../../../userland/sdk/swift-objc/SwiftUI/UI/NSHosting.swift) define `NSHostingView` e
`NSHostingController` como subclasses Swift do `NSView`/`NSViewController` do AppKit do mOS, com os nomes mangled da
Apple. Por dentro:

```mermaid
flowchart LR
    V["View do app<br/>(body)"] --> G["grafo do OpenSwiftUI<br/>Compute"]
    G --> DL["DisplayList"]
    DL --> C["MOSDisplayListDrawing<br/>canvas do libSystem (mos_canvas)"]
    C --> H["subview do NSHostingView"]
    H --> A["NSWindow do AppKit do mOS"]
    A -->|"mouse, teclado, foco"| E["MOSEvents → grafo"]
    T["timer ~60 Hz<br/>(um só, para todos os hosts)"] --> G
```

- Uma `NSViewRepresentable` vira subview do `NSHostingView`, no frame que o layout deu (`MOSRepresentable.swift`).
- Um app com `@main struct X: App` abre a janela pelo [UI/MOSApp.swift](../../../userland/sdk/swift-objc/SwiftUI/UI/MOSApp.swift),
  que põe a primeira cena num `NSHostingView`. Então redimensionar refaz o layout sem perder estado, como num app AppKit
  com `NSHostingView`. O `@NSApplicationDelegateAdaptor` recebe o que o delegate interno não trata.
- **Não existe `UIHostingController`.** O framework copiado para `/System/iOSSupport` é o mesmo, hospedado no AppKit.

### O que o mOS acrescenta ao OpenSwiftUI

O upstream deixa muita coisa vazia. Os arquivos `MOS*.swift` de [UI/](../../../userland/sdk/swift-objc/SwiftUI/UI)
(4.505 linhas em 13 dez.) preenchem o que os apps usam. Pelas mensagens de commit de 16 a 18 nov.:

- layout: stacks, grades, `GeometryReader`, `aspectRatio`, `ScrollView` centralizado no eixo fixo, `VSplitView`/`HSplitView`;
- estado: `@State`, `@Binding`, `@Observable` (sobre o `libswiftObservation`, com o TLS em `Core/MOSObservationTLS.swift`), `@AppStorage`;
- controles e contêineres: `Picker`, `Form`, `List(selection:)` e os `ListStyle`, `TextEditor` editável, `Menu`, `contextMenu`, `toolbar`;
- navegação e apresentação: `NavigationStack`, `NavigationSplitView`, `sheet`, `alert`;
- recursos: `Color(_:bundle:)`, `Image(_: ImageResource)`, `Color(_: ColorResource)` (via DeveloperToolsSupport), `NSLocalizedString` do `Text`;
- acessibilidade (`accessibilityLabel/Hint/Value/Identifier`), `searchable`, `WindowGroup(id:)`, `NSHostingSizingOptions`.

Isso é o que o código declara. O que tem caso no `userland/tests-swiftobjc/swiftui/main.swift` (49 chamadas a
`check` hoje) são as medidas de layout por sondas `GeometryReader`, o estado, `ForEach`, `ScrollView`, as
representables, `@AppStorage`, preferências e `NavigationStack`. As sondas comparam com os valores que o SwiftUI da
Apple dá para o mesmo código.

### Testar

No Mac, [monte os dois aplicativos e valide o serial na VM](../../frente-swiftui-uikit.md#estado).
A suíte cobre o tamanho relativo à janela e à rolagem, animações de mola, codificação de `UnitPoint` e cores.
A medição da interface pública alcançou 20.646/21.719 nomes. Para os testes de host no Linux, use os comandos abaixo.

```bash
python3 tools/build-swiftui-objc.py        # depois de build-libswift-real.sh, build-swift-combine.sh e build-swift-foundation-objc.sh
bash tools/test-swiftui.sh                 # placar: "swiftui: N/N ok"
MOS_ARCH=arm64 bash tools/test-swiftui.sh  # só compila e liga; roda na VM pelo tradutor (tools/a64rt-teste-vm.sh)
```

## UIKit do Mac Catalyst

Apps Catalyst (o WhatsApp para Mac é um) ligam
`/System/iOSSupport/System/Library/Frameworks/UIKit.framework/Versions/A/UIKit` e
`/System/iOSSupport/usr/lib/swift/libswiftUIKit.dylib`. O mOS monta esse UIKit sobre o AppKit dele
([uikit-catalyst.md](../../uikit-catalyst.md)). O arquivo `install-path` do framework dá o caminho do Catalyst. O
carregador trata `LC_BUILD_VERSION` com plataforma 0 como macCatalyst (`7f7df04d`, 10 nov.).

| Arquivo | O que faz |
|---|---|
| `UIKitCore.m` | `UIApplicationMain`, cena (`UIWindowScene` e o delegate dela, pelo manifesto do Info.plist), `UIWindow` = uma `NSWindow` com uma `NSView` hospedeira que desenha a árvore de `UIView`, `UIViewController`, `UIColor`, `UIFont`, `UIImage`, `UIScreen`, `UIDevice` |
| `UIKitEvents.m` | mouse vira `UITouch`/`UIEvent` na view do `hitTest:`, cadeia de resposta até o delegate, gestos, teclado no primeiro respondedor; mouse sem botão vira `UIHoverGestureRecognizer` |
| `UIKitControls.m` | `UIControl` com alvos/ações e `UIAction`, `UIButton`, `UITextField`, `UISwitch` |
| `UIKitViews.m` | `UIScrollView`, `UITableView` (só as células visíveis), `UICollectionView` com flow layout vertical, `UINavigationController`, Auto Layout por âncoras (reaproveita as restrições do AppKit do mOS, com prioridades) |
| `UIKitContainers.m` | `UITabBarController`, `UISplitViewController` |
| `UIKitModal.m` | apresentação modal (folha 540×620, tela cheia), `UIAlertController` |
| `UIKitAnimation.m` | animações: o modelo muda na hora e só a apresentação interpola `frame`, `alpha`, `backgroundColor` e `contentOffset`; curvas do `CAMediaTimingFunction`, mola, keyframes, `UIViewPropertyAnimator` |
| `UIKitMenus.m` | estado de menus, ações, comandos e itens de barra |
| `UIKitClasses.m`, `UIKitConstants.m`, `UIKitFunctions.m` | ~200 classes na hierarquia da Apple (a maioria só com o comportamento herdado), ~290 constantes, contexto de imagem |

O overlay Swift ([userland/sdk/swift-objc/UIKit](../../../userland/sdk/swift-objc/UIKit)) tem `IndexPath`,
`UIButton.Configuration`, as configurações de lista e célula, os data sources diffable e as registrations. Ele liga em
dois níveis com o `libswiftCore` real e exporta os 278 `$s5UIKit…` que antes caíam em stubs zerados do libSystem.

Limites registrados em [uikit-catalyst.md](../../uikit-catalyst.md): o contexto da janela ignora
`CGContextConcatCTM` e `CGContextDrawImage`, então `transform` e a imagem de uma transição não movem pixel na janela
(o hit-test, o `frame` e o bitmap de `UIGraphics` honram); `popoverPresentationController` é vazio; flip e curl são um
crossfade.

Teste: `userland/tests-catalyst/main.m`, por `tools/test-catalyst.sh` (Linux) ou `tools/test-catalyst.ps1`. Último
placar registrado: `catalyst: 55/55 ok` no branch do PR #21 (10 nov., [testes-linux.md](../../testes-linux.md)). Depois
do placar, o laço do `NSApplication` caiu com SIGSEGV em `cx_lookup` (libSystem). O fonte de hoje tem 62 `CHECK`, e
não achei placar para os 7 a mais.

## Combine

Existem dois Combines, e o carregador usa o primeiro que achar:

1. **`Combine.framework`** em `/System/Library/Frameworks`, feito por [tools/build-swift-combine.sh](../../../tools/build-swift-combine.sh):
   o OpenCombine 0.14.0 (SHA-256 conferido) compilado como o módulo `Combine`, com interop ObjC e library evolution,
   para os nomes mangled serem `$s7Combine…`. O [CombineLatestMerge.swift](../../../userland/sdk/swift-objc/Combine/CombineLatestMerge.swift)
   acrescenta `Publishers.CombineLatest3/4`, `Merge3…8` e `MergeMany`, que o OpenCombine não tem. O carregador lê esse
   framework do disco antes do libSystem.
2. **Combine em C no libSystem** (10 nov.): [combine_rt.c](../../../userland/libsystem/combine_rt.c) implementa
   subjects, `sink`, `assign` e os operadores que o Claude e o ChatGPT importam;
   [combine_meta.c](../../../userland/libsystem/combine_meta.c) e [combine_meta.S](../../../userland/libsystem/combine_meta.S)
   trazem os descritores, metadados e witness tables Swift; [combine_link.c](../../../userland/libsystem/combine_link.c)
   liga os `$s7Combine` importados a esse runtime. É a reserva para quando o framework não está na imagem.

A ponte com o Foundation (`Timer.publish`, `NotificationCenter.Publisher`, `URLSession.DataTaskPublisher`, KVO,
`RunLoop`/`OperationQueue` como `Scheduler`) está em `userland/sdk/swift-objc/Foundation/CombinePublishers.swift`. O
`DataTaskPublisher` só foi provado no caminho de erro ([frente-swiftui-uikit.md](../../frente-swiftui-uikit.md)).

## Overlays Swift

[userland/sdk/swift-objc](../../../userland/sdk/swift-objc) guarda os overlays Swift que o build compila com interop
ObjC: `Combine`, `Concurrency`, `CoreFoundation`, `CoreGraphics`, `Darwin`, `Dispatch`, `Foundation`, `Metal`,
`ObjectiveC`, `Observation`, `os`, `PhotosUI`, `SwiftUI`, `System`, `UIKit` e `UniformTypeIdentifiers`, mais o SDK de
cabeçalhos que o importador clang lê (`sdk/`). Os de runtime e Foundation são de [../compatibilidade/README.md](../compatibilidade/README.md).
Aqui interessam os de interface: `UIKit`, `PhotosUI` e `SwiftUI`.

Três arquivos do libSystem completam o lado C:

- [swiftbridge.c](../../../userland/libsystem/swiftbridge.c) (com `swiftbridge_image.c`, `_input.c`, `_path.c`): a ponte
  C do SwiftUI embutido, que monta objetos do AppKit por `objc_msgSend` com ids opacos;
- [swiftsupport.c](../../../userland/libsystem/swiftsupport.c): o que o runtime Swift completo e a libc++ importam
  (inteiros de 128 bits, libm `long double`, `wchar_t`, `dladdr`). É peça do runtime: veja a área de compatibilidade;
- [swiftui_geom.c](../../../userland/libsystem/swiftui_geom.c): geometria do hosting (`mos_sui_*`).

Frameworks da Apple que existem só para o `LC_LOAD_DYLIB` achar o arquivo (`libswiftAppKit`, `libswiftWebKit`...)
saem como dylibs vazias, também na fatia arm64 (`tools/build.sh`, seção "libswift* sem nenhum símbolo exportado").

## Frameworks Swift recentes

Cada um fica em `userland/frameworks/<Nome>` e é compilado por [tools/build-frameworks-objc.sh](../../../tools/build-frameworks-objc.sh).
Três marcadores controlam a ordem no `tools/build.sh`: `swift-needs` (segunda passada, depois do Foundation em Swift),
`swiftui-needs` (terceira passada, depois do SwiftUI, com as opções do `OpenSwiftUI.rsp`) e `so-por-nome` (só quando
pedido pelo nome). Desde `fc5d1476` o Swift de cada framework liga em dois níveis com `libswiftCore`,
`libswift_Concurrency` e os `libswift<X>` importados. Antes, os `swift_task_*` caíam nos stubs do libSystem e todo
`await` dentro de um framework saltava para lixo. Os testes ficam em `userland/tests-swiftobjc/<nome>/main.swift` e
rodam com `tools/test-frameworks-swift.sh <Nome>`. A lista de símbolos de cada um veio de `docs/lacunas/fernanda.md`, e
o estado da frente está em [frameworks-swift-rodrigo.md](../../frameworks-swift-rodrigo.md).

| Framework | O que faz no mOS | Stub / não existe |
|---|---|---|
| **TipKit** (`052c70bb`, PR #707) | `Tip`, `AnyTip`, `TipView`, `Tips.configure`, regras com closure, `MaxDisplayCount`, `displayFrequency`, invalidação. O estado fica num JSON em `~/Library/Application Support/<bundle id>/TipKit/tips.json` e sobrevive a reinícios. Nenhuma dica aparece antes de `Tips.configure()`. Usa `import OpenSwiftUI` (com `-module-alias` os tipos sairiam como `11OpenSwiftUI` e não ligariam) | o macro `#Rule` com `@Parameter` e eventos; a passada `swiftui-needs` no build do Windows |
| **FoundationModels** | a API de `LanguageModelSession`, `Prompt` e afins | sem modelo de linguagem: `SystemLanguageModel.default.availability` é `.unavailable(.deviceNotEligible)` e a sessão lança `GenerationError.assetsUnavailable` |
| **Translation** | a API de sessão e disponibilidade | sem modelos: `LanguageAvailability` diz `.unsupported` e a sessão lança `TranslationError` |
| **ExtensionFoundation** | `AppExtensionPoint` (Identifier, Bind, Monitor) e `AppExtensionIdentity`. Sem pluginkit, a descoberta lê o disco ([ExtensionFoundation_scan.m](../../../userland/frameworks/ExtensionFoundation/ExtensionFoundation_scan.m)): `.appex` em `Contents/Extensions` e `Contents/PlugIns` do app e dos apps de `/Applications`, `/System/Applications` e `~/Applications`, pelo `EXExtensionPointIdentifier` ou `NSExtensionPointIdentifier`. Toda extensão instalada conta como habilitada | — |
| **ExtensionKit** | `AppExtensionScene`, `PrimitiveAppExtensionScene`, `AppExtensionSceneConfiguration`. Cada conexão do serviço XPC da extensão vai à cena primitiva | a cena pedida por id não chega: o mOS não tem o hospedeiro da Apple |
| **DeveloperToolsSupport** | `ImageResource` e `ColorResource` (`init(name:bundle:)`), que o AppKit (`NSImage/NSColor(resource:)`) e o SwiftUI leem | — |
| **Accessibility** | `AccessibilityNotification.Announcement`, `LayoutChanged`, `ScreenChanged`, `PageScrolled`, entregues aos observadores AX pelo AppKit do libSystem (`cx_ax_announce`, `cx_ax_post_named`) | — |

Outros da área, só para situar: o `PhotosUI` do Catalyst (`PHPickerViewController` com grade própria da biblioteca do
`Photos.framework` do mOS em `~/Imagens`, [photosui.md](../../photosui.md)) e o `QuickLookUI` (só overlay Swift, `libswiftQuickLookUI.dylib`).

## Exemplos

- [userland/samples-swift](../../../userland/samples-swift): `Animacoes`, `Contatos`, `Hosting`, `Tarefas`, no SwiftUI
  embutido. O `Hosting` monta `List`, `ScrollView`, `TabView` e `TextEditor` num `NSHostingView` e escreve
  `HOSTING PASS`/`HOSTING FAIL` no log. Compila com `tools/build-swift-apps.ps1` (Windows).
- [userland/samples-swiftui](../../../userland/samples-swiftui): `Ola` (OpenSwiftUI nativo) e `Cripto` (um teste do
  CryptoKit em Swift). Compila com `tools/build-swiftui-app.ps1` (Windows).

Não achei registro de execução recente desses exemplos.

## Onde os apps estão

O caminho SwiftUI e Catalyst é o do WhatsApp, do Postico e dos módulos nativos do Claude. O estado de cada um, e o que
o `machocheck` ainda acusa, fica em [estado-dos-apps.md](estado-dos-apps.md). O commit `657e3b07` (22 nov.) registra
que o Postico abre pelo `build/apps.img` no build do macOS e que o WhatsApp ainda não chega à janela.

## Divergências encontradas

- **[frente-swiftui-uikit.md](../../frente-swiftui-uikit.md)** diz, no levantamento de 15 nov., que o `SwiftUI.framework`
  "não entra" no build de Linux, que os apps caem no SwiftUI em C do libSystem (`swiftui_*.c`) e nos 46 corpos vazios de
  `swiftui_imports.c`, e deixa o item 4 ("SwiftUI.framework no Linux") desmarcado. Desde 16 nov. o
  `tools/build-swiftui-objc.py` está no `tools/build.sh`, e em 17 nov. (`e699ed93`) os `swiftui_*.c` saíram do
  libSystem; sobra só o `swiftui_geom.c`.
- **[falta-compat.md](../../falta-compat.md) (8 nov.)** pede "`NSHostingView`/`NSHostingController` como subclasses reais
  de `NSView`/`NSViewController`". O `UI/NSHosting.swift` já faz isso.
- **[frameworks-swift-rodrigo.md](../../frameworks-swift-rodrigo.md)** dá o SwiftData como "código escrito" e lista o
  WeatherKit. Não existe `userland/frameworks/SwiftData` nem `userland/frameworks/WeatherKit` no `main`, nem histórico
  deles no git.
- **[uikit-catalyst.md](../../uikit-catalyst.md)** diz, na seção "Onde está", que o framework é compilado por
  `tools/build-frameworks-objc.ps1` e que o teste dá 9/9. Hoje o Linux e o macOS usam o `build-frameworks-objc.sh`, e o
  último placar registrado é 55/55 ([testes-linux.md](../../testes-linux.md)).
- **[frameworks-swift-rodrigo.md](../../frameworks-swift-rodrigo.md)** diz que os testes compilam com `-Onone` até o
  `run_rebase` do carregador aplicar o slide em ponteiros com o bit 63 ligado no x86_64. A correção entrou em
  `b98730c9` (18 nov., "rebase de ponteiro com byte alto marcado também no x86_64"), e o
  `tools/test-frameworks-swift.sh` de hoje compila o teste com `-O` (linha do `swift-frontend`, última mudança em
  `052c70bb`, 18 nov.). O aviso do doc ficou velho.
