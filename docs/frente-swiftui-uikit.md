# Frente SwiftUI, Combine, UIKit/Catalyst e PhotosUI (Ricardo)

Dono: Ricardo (`ricardo/*`). Liderança de Swift: Rodrigo. Este arquivo diz o que está pronto, com teste, e o que falta.

## Levantamento (15 nov. 2026, main `187fef7`)

O caminho que importa é o do **Linux** (`tools/build.sh`, o que o `build-final.sh` roda). Nele:

| Peça | Fonte | No Linux hoje |
|---|---|---|
| UIKit ObjC do Catalyst | `userland/frameworks/UIKit/*.m` | entra (`build-frameworks-objc.sh`) |
| `libswiftUIKit` (overlay Swift) | `userland/sdk/swift-objc/UIKit/*.swift` | **não entra**: só existia `build-swift-uikit-objc.ps1`; os 278 `$s5UIKit…` caem nos stubs de `sys_zerados.c` |
| `SwiftUI.framework` (OpenSwiftUI com interop ObjC) | `tools/build-swiftui-objc.ps1`, `userland/sdk/swift-objc/SwiftUI` | **não entra**: sem porte `.sh`, e os 5 repositórios do OpenSwiftUIProject sem commit fixado. Os apps caem no SwiftUI de C do libSystem (`swiftui_*.c`, ABI própria, não é o layout de metadata do Swift) e nos 46 corpos vazios de `swiftui_imports.c` |
| Combine.framework (OpenCombine como `Combine`) | `tools/build-swift-combine.sh` | entra |
| Combine no Foundation (publishers de Timer, NotificationCenter, URLSession, KVO; `Scheduler` de RunLoop/DispatchQueue/OperationQueue; `TopLevelDecoder` do JSONDecoder) | — | **falta**: 8 `…7Combine…` em `sys_zerados.c` |
| PhotosUI (`PHPickerViewController`, `PHPickerConfiguration`, `PHPickerFilter`, `PHPickerResult`) | — | **falta**: 27 `$s8PhotosUI…` stub, sem framework |

## Plano (ordem de entrega, um PR por etapa)

1. **libswiftUIKit no Linux** — `tools/build-swift-uikit-objc.sh` (porte do `.ps1`, ligação em dois níveis com o libswiftCore real) chamado pelo `build.sh` depois do Foundation. Tirar de `sys_zerados.c` os `$s5UIKit…` que o overlay exporta com o mesmo nome; conferir com `llvm-nm`.
2. **PhotosUI.framework** — classes ObjC (`PHPickerViewController` sobre o `NSOpenPanel` do mOS, filtro por UTType, `NSItemProvider` com o arquivo escolhido, delegate `picker:didFinishPicking:`) + overlay Swift `PhotosUI` com os nomes da Apple (`PHPickerConfiguration`, `PHPickerFilter`, `PHPickerResult`). Teste de host. Tirar os 27 stubs.
3. **Combine × Foundation** — `Timer.publish`, `NotificationCenter.publisher(for:)`, `URLSession.dataTaskPublisher`, `NSObject.publisher(for:)` (KVO), `RunLoop`/`DispatchQueue`/`OperationQueue: Scheduler`, `JSONDecoder: TopLevelDecoder`; no módulo Foundation (nomes mangled da Apple), combinado com o Eduardo. Tirar os 8 stubs.
4. **SwiftUI.framework no Linux** — `tools/build-swiftui-objc.sh`: OpenSwiftUI + Compute + OpenRenderBox + OpenAttributeGraphShims + OpenObservation fixados por commit e SHA-256, mesmas etapas do `.ps1` (Deps, Core, UI, Link), ligação em dois níveis. Depois, os 46 de `swiftui_imports.c` resolvem no framework e o arquivo sai.
5. **SwiftUI completo** — o que o OpenSwiftUI upstream deixa vazio e os apps usam: layout (stacks, grids, `Layout`, `GeometryReader`), navegação (`NavigationStack`/`SplitView`), listas e `ScrollView`, animação e transições, estado (`@State`, `@Binding`, `@Observable`, `@Environment`), gestos e foco, `NSHostingView`/`UIHostingController`, representables. Teste por área.
6. **UIKit Catalyst completo** — o que `docs/uikit-catalyst.md` lista como falta: desenho de `transform` e imagem na janela (com a Mariana/Beatriz no CG/AppKit), `popoverPresentationController`, `UIImage` de assets, `UITextView`, menus de contexto, drag & drop, `UIDocumentPickerViewController`.
6b. **SwiftUI no Catalyst** — o WhatsApp liga `/System/iOSSupport/System/Library/Frameworks/SwiftUI.framework` (e `_Translation_SwiftUI`, fraco): o SwiftUI.framework precisa sair também nesse caminho, com hosting sobre UIKit (`UIHostingController`).
7. **Apps** — WhatsApp (Catalyst + SwiftUI), Postico e Claude no harness; placar com `tools/meta/placar.py`; build final uma vez pela fila.

## Estado

### Estado em 15 dez. 2026

As três suítes passaram nas duas imagens incrementais. Em cada uma, a VM x86_64 executou aplicativos
de uma única arquitetura contra bibliotecas universais. O serial confirmou o tradutor do mOS nos três
processos arm64. Essa rodada usou Swift 6.4.2 e antecedeu os testes novos de altura de linha.

| Aplicativos | SwiftUITeste | SwiftUIRolagemTest | SwiftUICompatTest | Total |
|---|---:|---:|---:|---:|
| x86_64 | 65/65 | 55/55 | 18/18 | 138/138 |
| arm64 pelo tradutor | 65/65 | 55/55 | 18/18 | 138/138 |

A medição estática seguinte já inclui as alterações de ambiente em `headerProminence`, `_appearsActive`
e `lineHeight`. Ela compara cada fatia com a interface pública correspondente do SDK macOS 27.3.
O SDK lista 40 nomes adicionais em SwiftUI desde o 27.2. A comparação usa arm64e do SDK para a fatia arm64.

| Alvo mOS | SwiftUICore | SwiftUI | Conjunto | Faltam | Cobertura |
|---|---:|---:|---:|---:|---:|
| x86_64 | 10.576/10.931 | 10.078/10.828 | 20.654/21.759 | 1.105 | 94,9% |
| arm64 | 10.576/10.925 | 10.078/10.828 | 20.654/21.753 | 1.099 | 94,9% |

Ainda faltam a validação em apps Catalyst e os casos de layout sem janela ou área de rolagem no ambiente.
O [placar geral do SDK](compat-cobertura.md) usa o build de 14 dez. e tem outro denominador.

### Como reproduzir no Mac

Use a mesma versão do frontend para o runtime, os frameworks e os aplicativos. Após trocar o Xcode,
reconstrua os módulos Swift das duas arquiteturas. O frontend precisa dos cabeçalhos Darwin do mOS.
Deixe `SDKROOT` vazio durante a compilação e use `xcrun --sdk macosx` para as ferramentas do host.

```bash
export MOS_SWIFT_BUILD="$PWD/build/swift"
export MOS_ARCH=arm64  # repita com x86_64
objc="$MOS_SWIFT_BUILD/objc"
if [ "$MOS_ARCH" = arm64 ]; then objc="$objc-arm64"; fi
fw="$objc/dylib/System/Library/Frameworks/SwiftUI.framework/Versions/A/SwiftUI"
python3 tools/swiftui-api-publica.py --arch "$MOS_ARCH" --dylib "$fw"
for suite in mac rolagem compat; do
    MOS_TESTE_OUT="$PWD/build/testes/$MOS_ARCH/$suite" bash "tools/test-swiftui-$suite.sh"
done
```

Instale os três `.app` de `build/testes/$MOS_ARCH` em `/Aplicativos` na imagem com os mesmos frameworks.
Com `IMAGEM` apontando para o disco preparado, execute
`python3 tools/test-swiftui-vm.py "$IMAGEM" --arch "$MOS_ARCH" --compat`. O script inicia a VM,
confere a arquitetura e os totais no serial e para a VM ao terminar.

### Histórico de 14 dez. 2026

O framework compilou e ligou em x86_64 e arm64 com Swift 6.4.2. Cada fatia tem 54.852 nomes na árvore de
exportação. A medição abaixo usa a interface pública x86_64 do SDK macOS 27.2, filtrada pela disponibilidade no Mac.

| Módulo | Presentes | Total | Faltam | Cobertura |
|---|---:|---:|---:|---:|
| SwiftUICore | 10.568 | 10.931 | 363 | 96,7% |
| SwiftUI | 10.078 | 10.788 | 710 | 93,4% |
| Conjunto | 20.646 | 21.719 | 1.073 | 95,1% |

O Core ganhou 31 símbolos desde o lote 55. São 23 descritores de propriedades de alinhamentos e materiais,
quatro operações de `Spring` para valores `Animatable` e quatro símbolos de `UnitPoint: Codable`.
Dois destes últimos usam apelidos para a grafia do SDK. Nos [390 imports de apps](swiftui-imports-faltam.tsv),
357 estão presentes em cada arquitetura. Dos 33 restantes, cerca de 25 dependem do overlay UIKit.
O [placar geral](compat-cobertura.md) usa os arquivos `.tbd` inteiros, inclusive nomes internos.

**QEMU/TCG x86_64, dois núcleos e 1.536 MiB.** A imagem incremental reuniu a ESP da frente de compatibilidade,
o kernel, o libSystem e o SwiftUI recompilados. `SwiftUITeste` passou em **65/65** e `SwiftUIRolagemTest` em
**55/55**. Os 11 casos novos da primeira suíte verificam os seguintes comportamentos.

- `containerRelativeFrame` usa o tamanho da janela ou da área de rolagem mais próxima. Os testes cobrem
  colunas com espaçamento, cálculo por eixo e uma página dentro de uma rolagem horizontal.
- `Spring` preserva posição e velocidade iniciais, chega ao destino e tem força zero em equilíbrio.
- `UnitPoint` conserva as duas coordenadas em JSON, inclusive fora do intervalo de zero a um.
- `NSColor` aceita RGB calibrado, preserva o alfa ao converter para cinza e recusa um espaço desconhecido.
  Antes, a ida e volta por `Color` passava mesmo quando faltava o seletor, pois usava a cor de entrada.

### Histórico das etapas

- [x] 1 libswiftUIKit no Linux (15 nov.): `tools/build-swift-uikit-objc.sh` no `build.sh`; ligação em dois níveis (0 `_swift_*` em busca plana); `tools/test-uikit-swift.sh` **28/28** no `build/machotest`; os 278 `$s5UIKit…` saíram de `sys_zerados.c` (o overlay exporta os 278 com o mesmo nome)
- [x] 2 PhotosUI do Catalyst (15 nov.): framework ObjC + `libswiftPhotosUI`, `tools/test-photosui.sh` **18/18**, 27 stubs fora; detalhes em `docs/photosui.md`. Falta o PhotosUI do macOS (AppKit)
- [x] 3 Combine × Foundation (16 nov.): `userland/sdk/swift-objc/Foundation/CombinePublishers.swift` (Timer.publish/TimerPublisher, NotificationCenter.Publisher, URLSession.DataTaskPublisher, KeyValueObservingPublisher, RunLoop e OperationQueue como Scheduler; JSONDecoder: TopLevelDecoder já vinha do swift-foundation); `tools/test-combine-foundation.sh` **17/17**; os 6 stubs `…7Combine…` restantes saíram. O DataTaskPublisher só foi provado no caminho de erro: o fetch real depende do NSURLSession (frente da Patricia)
- [x] 4 SwiftUI.framework no build: `tools/build-swiftui-objc.py` (Deps, Core, UI, Link), chamado pelo `tools/build.sh` (x86_64 e arm64). No macOS o link do zig cai e o script repete com o `clang++` do Xcode
- [ ] 5 SwiftUI completo — em andamento, com 1.105 nomes públicos pendentes em x86_64 e 1.099 em arm64 no SDK 27.3

- [ ] 6 UIKit Catalyst completo
- [ ] 7 Apps e build final

## SwiftUI: lotes 24 a 30 e o FoundationInternationalization (14 dez., na main)

Medido no host com `tools/swiftui-api-publica.py` (API pública só do macOS, contra o `.tbd` do SDK). Cada lote
compilou nas duas arquiteturas (x86_64 e arm64). Nada disto rodou na VM.

| Depois de | SwiftUICore | SwiftUI | Total |
|---|---|---|---|
| lote 23 (`1bbd815c`) | 10195/10931 (93,3%) | 8804/10788 (81,6%) | 87,5% |
| lote 26 (`931519ca`) | 10195 | 9058 (84,0%) | 88,6% |
| lote 28 (`31afa772`) | 10195 | 9335 (86,5%) | 89,9% |
| lote 30 (`3f5cd013`) | 10195 | 9456 (87,7%) | 90,5% |
| FI (`de242761`) | 10219/10931 (93,5%) | 9456/10788 (87,7%) | 19675/21719 (90,6%) |

O que entrou, em resumo:

- **Lote 24** (`a669b1ba`): NSHostingMenu (vazio: ainda não há a ponte de botão para NSMenuItem),
  NSHostingSceneRepresentation, os contextos de documento, DropConfiguration, FindContext e `_SplitViewContainer`.
- **Lote 25** (`97964168`): `userActivity` e `onContinueUserActivity` (registram, mas sem Handoff ninguém recebe),
  `scenePadding`, `_onEnvironmentChange` com o valor antigo, `fileImporter` com cancelamento (volta cancelado: não há
  painel), `focusedValue` observável, `reorderContainer` e as variantes de arrasto.
- **Lote 26** (`931519ca`): NavigationTransition, a fonte de transição casada, NSGestureRecognizerRepresentable (o
  reconhecedor é criado, mas os eventos do mOS ainda não chegam a ele), traços da Touch Bar,
  `accessibilityZoomAction`, `contentToolbar` e os rotores com o construtor.
- **Lote 27** (`7f5a26fe`): rotores e marcas do Slider em tupla, os traços internos que as funções `@inlinable` do SDK
  usam, `.plain` em janela, `.page`/`.form` em apresentação, WindowPlacementContext, a carga tipada da NSUserActivity
  (JSON no userInfo) e `OpenWindowAction.SharingBehavior` (no Core, para o nome mangled casar).
- **Lote 28** (`31afa772`): RemoteImmersiveSpace, CompositorContent (com AnyCompositorContent, o construtor e os
  modificadores), ImmersiveSpaceContent e os estilos de imersão. Não há aparelho remoto: as cenas compilam e se
  declaram, o conteúdo não é desenhado.
- **Lote 29** (`d72be9f0`): as peças internas da família Widget que o código inline do SDK usa
  (LimitedAvailabilityConfiguration/Widget, TupleWidgetConfiguration), as configurações vazias e o
  ControlWidgetTemplate. Sem central de widgets, nada é desenhado.
- **Lote 30** (`3f5cd013`): assinaturas do SDK em tipos comuns. Os inits de WindowGroup com título e com
  `defaultValue`, os de NavigationLink com o destino por valor e com o `Label == Text` no próprio init (é o que entra no
  nome mangled), GridRow `@frozen` com os campos `@usableFromInline`, e os setters estáticos do WindowResizability.
- **FoundationInternationalization** (`de242761`): com a marca `overlays/Foundation.fi` (Foundation compilado com
  `MOS_FI=1`, frente de compatibilidade), o `build-swiftui-objc.py` passa `-D MOS_FI`. As `Extras/FormatStyles.swift`
  saem, menos o `AttributedString.AdaptiveImageGlyph`, e os blocos `canImport(Darwin)` de `View/Text/FormatStyle` ligam:
  SystemFormatStyle.DateReference e os estilos que dependem de fuso, capitalização e frequência. A cadeia passou nas
  duas arquiteturas. Seguem de fora (`FI_FICA_DE_FORA`) o DateOffset e partes do SizeAdaptive, do SafelySerializable,
  do CalendarDependent e do Timer, que pedem o `Date.ComponentsFormatStyle` completo: o swift-foundation de código
  aberto só tem o stub (só `Field`). O caminho sem a marca não foi recompilado depois da mudança.

## SwiftUI: lotes 31 a 38 e o ImageIO (14 dez., na main)

Medido no host com `tools/swiftui-api-publica.py`, depois de regenerar os apelidos a cada lote. Cada lote compilou em
x86_64 e arm64 (rc=0). Nada disto rodou na VM. A medida inclui a família `_ScrollView*` da frente de compatibilidade
(`31b5da9f`).

| | depois do lote 30 + FI | agora |
|---|---|---|
| SwiftUICore | 10219/10931 (93,5%) | **10237/10931 (93,7%)** |
| SwiftUI | 9456/10788 (87,7%) | **9944/10788 (92,2%)** |
| total | 90,6% | **20181/21719 (92,9%)** |

- **Lote 31 e ImageIO** (`da3d71ff`): os inits com `ImageResource` (DeveloperToolsSupport) em Label, Button, Toggle,
  Menu, MenuBarExtra, Picker e ControlGroup. Com `overlays/ImageIO.swiftmodule` presente, o `build-swiftui-objc.py`
  põe `userland/sdk/swift-objc/ImageIO/include` no `-I` e o AsyncImage entra no `canImport(ImageIO)`.
- **Lote 32** (`aa32419e`): o Picker de várias fontes (`sources:`) lê a primeira fonte e grava em todas. Sem fontes,
  mostra só o rótulo, desligado. Entram também os inits com `currentValueLabel` e com `ImageResource`.
- **Lote 33** (`a813c098`): os modificadores de janela das cenas (nível, papel, arrasto pelo fundo, posição e tamanho
  ideal, rótulos da barra) e o `backgroundTask` da cena, além do WindowLayoutRoot. Nenhum deles muda a janela: o window
  server não tem níveis nem papéis. No ambiente entram `writingToolsBehavior` (agora com setter),
  `navigationIndicatorVisibility`, `findContext`, `openDocument` e `defaultAppStorageDefaults` (o store do
  `defaultAppStorage`). Entram ainda os campos antigos do ScrollView (`_contentInsets` e afins) e o `scrollDisabled`
  interno.
- **Lote 34** (`66cfa73e`): os inits do TextField com `selection:`, com `axis:` e com `formatter:` + `prompt:`. O campo
  é de uma linha e não expõe a seleção.
- **Lote 35** (`4bff6452`): `onInsert` (por UTType e por identificador) e `dropDestination` com índice no
  DynamicViewContent. A ação fica num trait, e a List do mOS ainda não aceita soltar entre linhas. Entra também o
  `fileExporter` de ReferenceFileDocument, com um documento ou vários: pergunta uma vez onde salvar e grava os outros
  ao lado, numerados.

- **Grid com o leiaute do SDK** (`9fd89467`): o GridLayout é a raiz variádica do `_tree` (com `Cache`) e repassa o
  grafo ao `_LayoutRoot`. Os quatro modificadores de célula têm os campos do SDK (`count`/`axis` e `AlignmentKey`) e
  `Body = Never`. **Medido no QEMU/TCG** (harness, nome `swiftui`): o `tests-swiftobjc/swiftui` foi montado como .app
  do Mac e deu 43/44, com Grid/GridRow e LazyVGrid ok. A âncora e os eixos sem tamanho foram convertidos depois dessa
  rodada.
- **Lote 37** (`932047f1`): SpatialEventGesture sobre o arrasto do ponteiro (eventos `.pointer` ativos, sem a fase
  `.ended`) e SpatialEventCollection Equatable.
- **Lote 38** (`d24d0768`): `_render(seconds:)`, `_forEachIdentifiedView` e a configuração do renderizador no
  NSHostingController, o `DefaultTextFieldStyle._Body` com nome e `SectionConfiguration.actions` (vazia, no Core). O
  `NSWindow.beginSheet` deixou de usar `Optional.map` para montar o bloco: o swift-frontend 6.4.2 caiu duas vezes
  (SIGSEGV) no thunk de reabstração dele.

- **NavigationStack(path:)** (`00781f3b`): o caso que falhava no 43/44 ("NavigationStack mostra o destino do valor
  empilhado") era o `navigationDestination`. O corpo do modificador registrava o destino como efeito colateral e
  devolvia `content`. Com isso o `Body` era `_ViewModifier_Content`, que o grafo monta só pelo tipo, sem ler o valor do
  corpo, e o registro nunca acontecia. Agora o registro roda numa view de fundo. **QEMU/TCG: swiftui 44/44 ok.** Nenhum
  outro modificador do SwiftUI do mOS tem esse formato. O `tools/test-swiftui-mac.sh` monta o teste como .app do Mac
  para rodar na VM (o `test-swiftui.sh` só roda no Linux).

### Lotes 39 a 41 do Core (14 dez.)

Medido no host com o `tools/swiftui-api-publica.py`: **SwiftUICore 10237 → 10373 (94,9%)**, total **93,5%**
(20317/21719). Cada lote compila em x86_64 e arm64.

| Lote | Commit | O que entrou |
|---|---|---|
| 39 | `4b567ce2` | `_ShapeLineSubtraction` (sem operações booleanas no Path: devolve a primeira forma, ou vazio quando a segunda cobre o retângulo dela) e `_AligningSafeAreaRegionsIgnoringLayout2`, o `ignoresSafeArea(_:edges:alignment:)`, que antes ignorava o alinhamento |
| 40 | `51f90269` | `_LayoutDirectionBehaviorEffect`: o `layoutDirectionBehavior(_:)` antes devolvia a view; agora `.fixed` força a ordem da esquerda para a direita e `.mirrors(in:)` espelha. `_ScrollClipEffect` recorta pela forma |
| 41 | `7da00d48` | `_detached(with:_:)`: `_Detachable`, `_DetachableProperties`, `_DetachedView`, `_DetachedPlaceholder`, `_DetachedKey`, `_EmptyDetached`. O mOS não separa as propriedades de `detachedProperties` |

**QEMU/TCG (harness, nome `swiftui`): swiftui 47/47 ok**, com três casos novos (`layoutDirectionBehavior(.fixed)`,
`_detached` e `ignoresSafeArea(alignment:)`). O caso do `.fixed` não confere se, sem ele, o HStack do mOS inverte
em `rightToLeft`. Fica de fora o `_ImpossibleActor`, porque o Core do mOS compila sem `_Concurrency`. O
`SystemFormatStyle.DateOffset` espera o `Date.ComponentsFormatStyle` completo da frente de compat.

### Lotes 42 a 44 do SwiftUI (14 dez.)

Medido no host: **SwiftUI 9944 → 10009 (92,8%)**, total **93,8%** (20382/21719). x86_64 e arm64 compilam.
**QEMU/TCG: swiftui 47/47 ok** depois dos três lotes (o caso do AppStorage passa com o `UserDefaultLocation` novo).

| Lote | Commit | O que entrou |
|---|---|---|
| 42 | `79b75c95` | `NavigationSplitView` com `preferredCompactColumn` (os três inits), `ContentUnavailableView(_:image:description:)` e `.search`, e os membros `@usableFromInline` do SDK no `UserDefaultLocation` do AppStorage: a classe deixa de ser final, com `wasRead`, `get()`, `set(_:transaction:)`, `update()` e `==` |
| 43 | `8d5443d8` | `EmptyView` como `ToolbarContent`, `CustomizableToolbarContent` e `Commands`; `ScrollDismissesKeyboardMode` Hashable |
| — | `d8b214b5` | `DropProposal(withinApplication:outsideApplication:)`, `operationOutsideApplication` e `debugDescription` |
| 44 | `cde64c7f` | `TableRowContent.itemProvider(_:)` (onDrag em cada linha), `_TypeSelectEquivalentTableRowModifier` (a tabela não tem busca por digitação: o texto fica guardado) e `_DraggingModifier` |

### Lotes 50 e 51, TabView, botões do kit macOS 27 e o teste sobre a versão 27.2 (14 dez.)

Medido no host: SwiftUICore 10526 (96,3%), SwiftUI 10076 (93,4%), total 94,9%. Dos 390 imports dos apps faltam
**72** (eram 170), lido na trie. x86_64 e arm64 compilam. Parte entrou por smart commits do usuário (`b16fd5c3`,
`f4f132b3`).

- Lote 50 (`b309f3f2`): modificadores de lista, formulário, rolagem e busca do SDK, a maioria SPI. Os que não têm
  equivalente no mOS devolvem a view sem mudança. Também `swipeActions` com isPresented e com estilo, `alert` com
  conteúdo auxiliar, `formSheet`, `bar_v1`, `textSizing`, `LazyState2` e `GridItem: Equatable`.
- Lote 51: `BarMagicPocketStyle`, `PresentationKind`, `Solarium.isEnabled` (falso: o mOS desenha sem vidro),
  `.navigationLink`, `VerticalAlignment.firstTextLineCenter` e os descritores de `_BackdropGroupEffect` e afins.
- `TabView` (`617bcff0`): ocupa o espaço todo, com a barra no alto, centralizada, e a página centralizada no resto.
  Antes encolhia ao tamanho do conteúdo, e a página colava na barra.
- Botões com borda no kit de interface do macOS 27 (Figma, página Buttons, tamanho regular, modo claro):
  - medidas: 24 pt de altura, 16 pt de margem lateral, raio 6;
  - padrão: fundo do primário a 8% (16% pressionado, 4% desabilitado);
  - tingido: a cor a 20%;
  - proeminente: `#0088FF`, ou `#FF383C` no destrutivo;
  - o rótulo tem largura fixa, como o `NSButton`. Antes um `HStack` cortava os primeiros rótulos;
  - o exemplo é `userland/samples-swiftui/Botoes`;
  - fica de fora o peso médio da fonte do kit.
- Sobre a imagem 27.2 do build completo da compat (QEMU/TCG, harness `swiftui27`, 1 GiB):
  - Desenho: desenha; o botão vai de 0 a 1 e o toggle leva "Feitas" de 1 a 2;
  - Abas: "Somar" conta e Ajustes troca a aba;
  - Botões: as seis variantes desenham sem corte;
  - com os 512 MiB padrão do harness, o jetsam encerra os apps.
- Harness `swiftui`: swiftui 54/54 e swiftui-rolagem 52/52.

### Lotes 52 a 55, botões no escuro e o link do UIKit (14 dez.)

Placar no host: faltam 33 dos 390 imports dos apps (trie; eram 72 no lote 51). API pública só do macOS: SwiftUICore
96,4%, SwiftUI 93,4%, total 94,9%. Build x86_64 e arm64 rc=0. Na VM (QEMU/TCG, harness `swiftui`): swiftui 54/54 e
swiftui-rolagem 55/55, os dois num processo sem o UIKit. Nenhum app exercitou na VM as APIs novas destes lotes.

- Lote 52: `SceneStorage` com Codable, `FocusedValue.init(_:)` para `Observable`, `Text.Measurements` com o `size(of:in:context:)`
  medido por um StdoutRendererHost.
- Lote 53: `DynamicTableRowContent.onInsert(of:perform:)`, `SharePreview(metadata:)` e o `ShareLink(items:subject:message:preview:onPresentationChanged:)`.
- Lote 54, tipos do UIKit: `ImageRenderer.uiImage`, `DynamicTypeSize`, `LayoutDirection`, `LegibilityWeight` e
  `UserInterfaceSizeClass` com `init(UI…)`, `OpenURLOptions.uiSceneOpenURLOptions` e `originatingProcess`. As classes
  do UIKit ficam com referência fraca (`weak_import` no `AppKit.h` do SDK do SwiftUI; `nm -m`: weak external).
- Lote 55: `StaticIf` e `ViewInputPredicate` públicos por remendos (a restrição do predicado em cada extensão, como no
  SDK), `View.staticIf`, `AttributedString.LineHeight` no CoreText do SwiftUI e `View.lineHeight` (como `lineSpacing`),
  e `Font.resolve(in:)` pelo nome do SDK (o `swiftui-apelidos.py` combina o caso `AcAE` com o `AAE`).
- Botões no modo escuro: proeminente `#0091FF`, destrutivo `#FF4245`, pelo `colorScheme`. O exemplo Botoes tem as
  linhas no escuro e desenhou certo na VM.
- CFSTR do OpenRenderBox: compilado com `-DDEPLOYMENT_RUNTIME_SWIFT=0`; o SwiftUI só pede o
  `___CFConstantStringClassReference` (nm, x86_64 e arm64).
- O UIKit não ligava desde o `6ea982b7` (classe `UISceneOpenURLOptions` duplicada); corrigido no `ea78af0b`. O
  `tools/zig-link.sh` devolvia 0 nesse caso; a coordenação corrigiu no `000acc43`.

Os 33 que faltam: perto de 25 pedem um overlay Swift do UIKit (`_UIHostingView`, `UIHostingConfiguration`,
`UITraitBridgedEnvironmentKey`, `UIHostingSceneDelegate`, `UIGestureRecognizerRepresentable`, `UIHostingController.sizingOptions`);
quatro são conformidades que o Charts e o WeatherAppSupport exportam, não o SwiftUI; e `PathToken`, que não aparece em
nenhum swiftinterface do SDK (macOS nem iOS 27.2), fica de fora até se saber o que é.

### Lote 49 e o reset de eventos no fim do gesto (14 dez.)

Medido no host: SwiftUICore 10523 (96,3%), **SwiftUI 10072 (93,4%)**, total 94,8%. Dos 390 imports dos apps faltam
**170**, lido na trie. x86_64 e arm64 compilam. **QEMU/TCG (harness, nome `swiftui`): swiftui 54/54 ok e
swiftui-rolagem 50/50 ok.** Tudo entrou na main pelo `602f8e45`, um smart commit do usuário.

- `AsyncImage(request:)`, nos três inits do SDK do macOS 27, e `_AsyncImageConditionalContent`. O carregador usa só a URL
  do pedido: cabeçalhos e método ficam de fora.
- `SliderTick` com rótulo (LocalizedStringKey, LocalizedStringResource e String).
- `CommandMenu.body` e `CommandGroup.body` passam a `some Commands`, como no SDK. Antes eram `Never`. O grafo continua no
  `_makeCommands` próprio.
- `MOSEventHost.didUpdate`: no fim de um gesto chama `eventBindingManager.reset(resetForwardedEventDispatchers: false)`,
  como o delegate do `CAHostingLayer`. Sem isso o grafo de gestos ficava na fase failed depois de um clique, e todo
  evento seguinte saía failed. Achado pela frente Applite, que mediu 7 cliques seguidos respondendo. Falta: depois de um
  tempo o `began` ainda pode sair failed, sem reprodução ainda.

### Lote 48, idioma .mac, fittingSize e apelidos do @isolated(any) (14 dez.)

Medido no host: **SwiftUICore 10523 (96,3%)**, **SwiftUI 10056 (93,2%)**, total **94,8%** (20579/21719). Dos 390 imports
dos apps faltam 220, lido na trie. x86_64 e arm64 compilam.
**QEMU/TCG (harness, nome `swiftui`): swiftui 54/54 ok e swiftui-rolagem 50/50 ok.**

| Commit | O que entrou |
|---|---|
| `6bd5bca6` | Lote 48: `EdgeInsets.inset(by:edges:)`, `ScrollPhase.debugDescription`, `GeometryProxy.concentricCornerRadii`/`contentMargins`, os gestos com `inputKinds`, `RectangleCornerRadii[corner:]`, os `hidden`/`contentMarginsRemoved`/`visibilityPriority` do ToolbarContent e outros. O idioma padrão do grafo passa a `.mac` no Core: ele caía em `.nokit`, e os `StaticIf(idiom: .mac)` pegavam o ramo que não é do Mac. `WindowCascadeBehavior` público. Duas regras novas no `swiftui-apelidos.py`: a função async `@isolated(any)` (`…YaYAc…` no SDK, `…Yac…` aqui) e o tipo aninhado numa extensão de outro módulo (`…AcAE…` contra `…AC…`). O caso novo monta o `_TaskModifier2` pelo nome do SDK e confere que a tarefa roda |
| `6d7637dc` | (smart commit do usuário) O `NSHostingView.fittingSize` mede o conteúdo pelo layout do grafo, com a proposta não especificada. Antes ele devolvia o quadro do host. O `sizeThatFits(in:)` também passou a perguntar ao layout. A medida usa um host à parte, sem o `.frame` do host que desenha |

Sobre o ABI do `@isolated(any)`, medido no IR do swiftc do Xcode: o valor da função tem duas palavras, como uma closure
comum. O isolamento fica no contexto, no deslocamento 16, e a função async pula sozinha para o próprio ator.

### Lote 47, TupleContent, texto com estilo e .task do SDK 26.4 (14 dez.)

Medido no host: **SwiftUICore 10504 (96,1%)**, **SwiftUI 10033 (93,0%)**, total **94,6%** (20537/21719). Dos 390
imports que os apps pedem (`docs/swiftui-imports-faltam.tsv`), faltam 331, lido na export trie do binário. O `nm -gU`
não mostra os apelidos, e esse binário usa `LC_DYLD_INFO_ONLY`. x86_64 e arm64 compilam.
**QEMU/TCG (harness, nome `swiftui`): swiftui 52/52 ok**, com dois casos novos: `TupleContent` num HStack, e `Text` com
`foregroundStyle(LinearGradient)` desenhado pelo `ImageRenderer`.

| Commit | O que entrou |
|---|---|
| `93dda1df` | `SymbolVariableValueMode` e `symbolVariableValueMode(_:)`, `LayoutSubview.containerValues` e `GeometryProxy.containerCornerInsets`. O `tools/swiftui-apelidos.py` passa a ler também o tsv dos imports |
| `2f54abb1` | `TupleContent<each Content>`, o resultado do `buildBlock` do SDK do macOS 27, como View, ToolbarContent, CustomizableToolbarContent, Commands e AccessibilityRotorContent. O valor do grafo é convertido com `unsafeBitCast`: uma key path para o `TupleView` abortava com "Pack expansion count type should be a pack" (achado na VM) |
| `1a618a07` | O texto com estilo que não é cor parava o processo em `makeRBDisplayList` (relatado pela frente applite). Agora vai pelo caminho comum, sem RenderBox: o `ShapeStyleRendering.swift` foi para o Replace. O estilo que não é cor fica de fora do desenho |
| `0d1a67cf` | `_TaskModifier2` e `_TaskValueModifier2` (o `.task` com nome e executor do SDK 26.4), que repassam para o `_TaskModifier` do mOS. O `LabelStyle.swift` usa o `OpenSwiftUICore.InterfaceIdiom` qualificado, para a compat declarar a struct pública `InterfaceIdiom` |

Ficam de fora dos imports, por ser SPI ou só do iOS: o hosting do UIKit, o `EditButton`, o `PPTTestCase` e o `StaticIf`.
Também ficam de fora o `View.lineHeight`, que pede o `AttributedString.LineHeight`, e o `Font.resolve`.

### Lotes 45 e 46 do Core e os format styles do FI (14 dez.)

Medido no host: **SwiftUICore 10373 → 10478 (95,9%)**, total **94,3%** (20487/21719). x86_64 e arm64 compilam.
**QEMU/TCG (harness, nome `swiftui`): swiftui 50/50 ok**, com três casos novos (`ArrangementView` no estilo
automático, `.arrangementViewStyle(.overlay)` e `onGeometryChange`). Na última rodada foi enviado também o
`libswiftFoundation` recompilado na frente.

| Lote | Commit | O que entrou |
|---|---|---|
| 45 | `14a24d1a` | `ArrangementView` (`init(primary:secondary:)` e `init(_ configuration:)`), `ArrangementViewStyle`, a configuração com `Primary`/`Secondary` e `arrangementViewStyle(_:)`. `.split` põe as duas lado a lado com um divisor, ou uma sobre a outra só no eixo vertical. `.overlay` empilha, e `.automatic` é o split |
| — | `e26ee94b` | `_GeometryActionModifier2` com os nomes do SDK: o `GeometryActionModifier.swift` vai para o Replace, os `@_silgen_name` passam do módulo `OpenSwiftUI` para o `SwiftUI`, e o init ganha `@preconcurrency`. O `Primary`/`Secondary` do arrangement ganha `_makeViewList`: sem ele, dentro de um HStack o processo parava com SIGILL (achado na VM) |
| 46 | `797ebe54` | `IsLeafTraitKey` e `_OnChangeValuesPack<each V>` |
| — | `2c5648e0` | Com o `Date.ComponentsFormatStyle` completo da compat (`87a77f6d`), seis blocos saem do `FI_FICA_DE_FORA`: `SystemFormatStyle.DateOffset`, os dois do `SafelySerializableDiscreteFormatStyle`, os dois do `SizeAdaptiveFormatStyle` e o do `CalendarDependentFormatStyle`. Os dois do `SystemFormatStyle+Timer` ficam de fora, porque pedem a interpolação com `options:` do `LocalizedStringResource` |

Lacunas conhecidas:
- O `task(name:executorPreference:)` não casa, porque o nosso swift-frontend tira o `@isolated(any)` do nome.
- Faltam as witness tables das conformidades a protocolos do Core.
- O `reorderable` devolve `some DynamicViewContent<Data>`, que pede um tipo associado primário no protocolo do
  OpenSwiftUI.
- As variantes de `WritableDocument` (macOS 26) não existem no mOS.
- O `_TaskModifier2`/`_TaskValueModifier2` têm o mesmo problema do `@isolated(any)`. O `selectionRay`/`pose3D` dos
  eventos espaciais pedem o módulo Spatial.

## SwiftUI: lotes 19 a 23 e o ScrollTargetBehavior do SDK (14 dez., na main)

Medido no host com `tools/swiftui-api-publica.py` (métrica só do macOS), depois de regenerar os apelidos a cada
lote. Cada lote compilou em x86_64 e arm64 (rc=0). Nada disto rodou na VM.

| | depois do lote 18 | agora |
|---|---|---|
| SwiftUICore | 10143/10931 (92,8%) | **10195/10931 (93,3%)** |
| SwiftUI | 8335/10788 (77,3%) | **8804/10788 (81,6%)** |
| total | 85,1% | **87,5%** |

- **Cantos** (`UI/MOSFrenteLote9.swift`): RoundedRectangularShapeCorners com a forma do SDK (os quatro
  `Edge.Corner.Style`, `init(all:)`, `fixed`, `concentric`, o subscript por canto e o `AnimatableData`).
  O UnevenRoundedRectangle passou a usar os quatro raios.
- **Lote 19** (`Core/MOSLote19Core.swift`, `UI/MOSLote19.swift`): `_fixedSize()`, `glassEffectUnion(id:namespace:)`,
  `layoutDirectionBehavior`, `containerShape` com uma RoundedRectangularShape, `multilineTextAlignment(strategy:)` e
  `writingDirection(strategy:)`. As duas últimas não mudam nada no mOS.
- **Lote 20** (`UI/MOSLote20.swift`): ToolbarVerticalBehavior, TabSearchActivation, MenuActionDismissBehavior,
  PaletteSelectionEffect, DismissBehavior (na Transaction), TabBarPlacement no ambiente (`.topBar`) e
  WindowVisibilityToggle (um Button com `openWindow(id:)`).
- **Lote 21** (`UI/MOSLote21.swift`): o protocolo MenuButtonStyle e os cinco estilos antigos (todos desenham um Menu),
  os estilos de ControlGroup `menu`, `compactMenu` e `palette`, PalettePickerStyle (segmentado), ColumnNavigationViewStyle,
  RenameButton e TouchBar (o mOS não tem Touch Bar: o conteúdo não aparece).
- **ScrollTargetBehavior** (`UI/MOSScrollReader.swift`): o protocolo agora tem os requisitos do SDK (`updateTarget`,
  `properties`, `_makeInputs`, `_updateEnvironment`) e os contextos. AnyScrollTargetBehavior é `@frozen`, como no SDK.
  O paging arredonda o alvo para a página (a velocidade decide o lado) e o viewAligned ganha a âncora. A rolagem do mOS
  ainda não consulta o comportamento: o cálculo do alvo existe, mas nenhum caminho de rolagem o chama.
- **Lote 22** (`UI/MOSLote22.swift`): `_PreviewHost` (o anfitrião de prévias do Xcode; guarda o conteúdo e avisa quem
  observa, a lista de prévias fica vazia), ExpansionState, `_SystemShapeStyle` (cinza do sistema por nível),
  `_SymmetricallyScaledText` e os gestos de lápis (`onPencilSqueeze`/`onPencilDoubleTap`, nunca chamados).
- **Lote 23** (`UI/MOSLote23.swift`): DisplayProxy, `_DisclosureIndicator`, ToolbarTitleMenu, DefaultToolbarItem,
  ToolbarItemAxisBehavior com `axisBehavior(_:)`, BorderedTextFieldStyle (`.bordered`), AccessoryBarActionButtonStyle,
  DefaultSettingsLinkLabel com `SettingsLink()`, `_PullDownButton` e SectionIndexLabel.

O que falta no UI: a família `_ScrollView*`/`_PagingView` (com a frente compat), LimitedAvailabilityConfiguration 18,
NSHostingMenu 16, DocumentReadConfiguration e DocumentCreationContext 14 cada, `_SplitViewContainer` 13,
NSHostingSceneRepresentation 13, os rotores de acessibilidade, DropConfiguration e FindContext 11 cada, e os
modificadores de View listados pela métrica. O SystemFormatStyle.DateOffset/DateReference espera o
FoundationInternationalization no overlay do Foundation (frente compat geral).

## SwiftUI: lotes 16 a 18, as estáticas e a métrica só do macOS (14 dez., na main)

Medido no host com `tools/swiftui-api-publica.py`, depois de regenerar os apelidos (1605 pares). Os builds foram em
x86_64. O arm64 compilou os lotes 16 e 17. No 18, o arm64 parou num erro de outro arquivo da frente compat. Nada
disto rodou na VM.

| | API pública antes | agora |
|---|---|---|
| SwiftUICore | 10054/11289 (89,1%) | **10143/10931 (92,8%)** |
| SwiftUI | 8939/12036 (74,3%) | **8335/10788 (77,3%)** |
| total | 81,4% | **85,1%** |

O denominador caiu porque a métrica agora desconta o que o SDK marca `@available(macOS, unavailable)`
(`-unavailable-decl-optimization=complete` no tbd gerado do swiftinterface). Ficam de fora o 3D do visionOS
(Alignment3D, DepthAlignment), o DocumentLaunchView e os estilos só do iOS: um app de Mac não compila uma chamada a
eles.

- **Estáticas em extensão** (`tools/build-swiftui-objc.py`, `_estaticas_publicas`). O swift-frontend 6.4.2 não emite
  o property descriptor (`…vpZMV`) de um `public static let` declarado numa extensão de um tipo do módulo (testado
  num arquivo de 3 linhas: num tipo `@frozen` e `Hashable`, ou não-frozen, o descriptor some). O build troca a forma
  por `public static var X: T { _mosEstatica_X }`, com o valor num `static let` privado ao lado, e o nome fica igual
  ao do SDK. Extensões de tipos NS/CG/CF/AttributeScopes/AttributedString/UTType/URL ficam como estão.
  `MOS_SWIFTUI_ESTATICAS=0` desliga o passo. O Core ganhou 148 nomes (Color.black, Font.body, Edge.Set...).
- **Lote 16** (`UI/MOSLote16.swift`): SensoryFeedback.selection/press/release e FocusedObject, com focusedObject e
  focusedSceneObject. **NSHostingView** ganhou NSUserInterfaceValidations e NSDraggingSource, além de
  `_rendererConfiguration` e `firstTextLineCenter`.
- **Lote 17** (`Core/MOSLote17Core.swift`): Color.ResolvedHDR com o leiaute `@frozen` do SDK (base + headroom),
  ShapeStyle, Animatable, Codable e `resolveHDR(in:)`. O mOS não tem tela HDR: a cor desenha pela base.
- **Lote 18** (`Core/MOSLote18Core.swift`): Font.Resolved (ctFont e os traços lidos do CTFont), as variantes Bool de
  bold/italic/monospaced/smallCaps, `pointSize(_:)`, `scaled(by:)`, `Font.default` e `Font.TextStyle` Codable. Com
  `isActive` falso a fonte fica como está: o mOS não remove um traço aplicado antes. A chave privada do cache de
  CTFont do upstream também se chamava `Resolved` e foi renomeada em `CORE_PATCHES`.

O que mais falta no Core (só macOS): AttributeScopes.SwiftUIAttributes 28 (com a frente compat), RoundedRectangular-
ShapeCorners 27, `_ShapeLineSubtraction` 26, SystemFormatStyle.DateReference/DateOffset 23 cada e 22 nomes de View. No
UI: View 86, `_ScrollViewConfig` 52, `_ScrollableLayoutProxy` 35, `_ScrollViewProxy` 34, `_PreviewHost` 32,
CompositorContent 28 e `_PagingView` 25. Continuam abertas as witness tables (WP) das conformidades a protocolos do Core.

## SwiftUI: a métrica da API pública e os lotes 14 e 15 (14 dez., na main)

O `.tbd` do SDK mistura a API pública com a implementação interna do SwiftUI da Apple. O
`tools/swiftui-api-publica.py` mede só a pública:
1. compila o `.swiftinterface` do SDK;
2. gera o tbd do módulo, ou seja, os símbolos que as declarações públicas produzem;
3. fica com os que o `.tbd` do SDK também tem;
4. compara com a export trie do dylib do mOS.

O cache fica em `build/cache/swiftui-api-publica/<sdk>`. Precisa do Xcode.

| Framework | API pública presente | `.tbd` inteiro |
|---|---:|---:|
| SwiftUI | 8514 / 12036 (70,7%) | 9921 / 21337 (46,5%) |
| SwiftUICore | 10040 / 11289 (88,9%) | 26836 / 46072 (58,2%) |
| Total | 18554 / 23325 (79,5%) | |

O total do `.tbd` passa de 67 mil nomes, mas a API pública tem 23325: cerca de 44 mil nomes são internos da Apple.
O alvo de 100% é a coluna da API pública. Medido no macOS, sobre o build de `build/frentes/swiftui`, compilado em
x86_64 e arm64 (rc=0). Nada disto rodou na VM.

**Lote 14** (`Core/MOSLote14Core.swift`): os modificadores de `View` que ficam no SwiftUICore.
- `ignoresSafeArea(_:edges:alignment:)` repassa para o `ignoresSafeArea(_:edges:)` que já existe.
- `controlSize` com faixa põe no ambiente o tamanho mais próximo que está dentro da faixa. Para isso, `ControlSize`
  ganhou o `Comparable` do SDK.
- `_onBindingChange` chama a ação quando o valor do Binding muda.
- Os de vidro, hover, arranjos de split e de sobreposição, dobradiça e recentralização do mundo devolvem a view.
  - Os `hoverEffect` com `CustomHoverEffect` ficam indisponíveis no macOS, como no SDK.

**Lote 15** (`UI/MOSLote15.swift`): 33 propriedades de `EnvironmentValues`.
- As que têm setter no SDK guardam o valor numa chave de ambiente. São as de indicador e de quique da rolagem,
  alinhamento do título, afinidade da seleção, teclado na rolagem e as de cena e janela.
  - O ScrollView ainda não lê o indicador nem o quique.
- As só de leitura devolvem o valor do macOS: `supportsMultipleWindows` é true, as de abas são false e as de lápis
  são `.ignore`.
- Ficaram de fora:
  - `openDocument`: o init do `OpenDocumentAction` é do MainActor, e o módulo compila sem `_Concurrency`.
  - `labelIconToTitleSpacing`: já existe interno no upstream, e torná-lo público esbarra num import interno.

**Em aberto:** as witness tables (WP) de conformidades a protocolos do SwiftUICore, como `AppStorage:
DynamicProperty`.
- Sem o `@_originallyDefinedIn` que a Apple usa, o IRGen trata a conformidade como resiliente e só emite o descritor
  (Mc).
- A opção `-enable-fragile-resilient-protocol-witnesses` existe no fonte do Swift, mas o swift-frontend 6.4.2 do build
  não a aceita.

## SwiftUI: lote 13 e o que falta do SDK inteiro (14 dez., na main)

Medido na export trie contra os `.tbd` do MacOSX.sdk. O build foi no macOS, com rc=0 em x86_64 (`--from UI`) e em
arm64 (`--from Core`). Nada disso rodou na VM.

| Framework | Nomes do SDK presentes | Pedidos pelo corpus que faltam |
|---|---:|---:|
| SwiftUI | 9814 / 21337 (46,0%, eram 45,0%) | 0 de 4394 |
| SwiftUICore | 26799 / 46072 (58,2%) | (contados no SwiftUI) |

**Lote 13** (`UI/MOSLote13.swift`): modificadores públicos de `View` com as assinaturas do `.swiftinterface`.
- Repassam para o modificador que o mOS já tem:
  - `task(name:executorPreference:...)`. O executor e o nome não mudam onde a tarefa roda no mOS.
  - `onLongPressGesture` e `onTapGesture` com `inputKinds`.
  - `onPasteCommand(of: [String])`: as strings viram UTType.
  - `fileMover` com `onCancellation`. O `onCancellation` ainda não é chamado.
  - `scrollTransition`: a view fica na fase `.identity`, porque o mOS ainda não calcula a fase pela posição na
    rolagem.
- Devolvem a view sem mudança, como no Mac quando a API é de outra plataforma ou de uma barra que o mOS não desenha:
  - teclado virtual e ditado;
  - barras do iOS e minimização das barras;
  - os comportamentos de janela por `WindowInteractionBehavior`;
  - `textContentType`.
- `SearchSuggestionsPlacement` virou público (`UI_PATCHES`), com o `Set` do SDK.

**O que falta do SDK** (31018 nomes, nas contas de antes do lote 13):
- Só cerca de 10 mil são de tipos públicos sem `_`. Os outros cerca de 21 mil são a implementação interna do
  SwiftUI da Apple: `_Glass`, `Solarium`, `FlexInteraction`, `PlatformItem`, `ViewGraphHost`, `DisplayList`... O
  OpenSwiftUI organiza a implementação de outro jeito.
  - Chegar a 100% do `.tbd` exigiria copiar a estrutura interna da Apple. A meta útil é a API pública.
- Na API pública de `View`, 145 modificadores faltavam antes deste lote: 105 do SwiftUI e 40 do SwiftUICore. O lote
  13 cobriu boa parte dos 105.
  - Ficaram os que precisam de tipos que ainda não existem: `HoverEffect`, `ReferenceFileDocument`,
    `WritableDocument`, `TouchBar`, `NavigationTransition`, `MenuButtonStyle`, `IndexViewStyle`...
  - Também ficaram os 40 do Core: `hoverEffect`, `containerShape`, `splitArrangement*`, `writingDirection`...
- A sessão de compatibilidade fica com a família de FetchRequest, NavigationPath, MeshGradient e ImageRenderer
  (`UI/MOSFrenteCompat.swift`). O `CoreData` entrou em `FW_SWIFT` para isso.

## SwiftUI: oitavo lote, os nomes de UIKit (14 dez., na main)

Medido na export trie, com os pedidos de `docs/lacunas/ricardo.md`. Os builds foram no macOS (`--from Core` e
`--from UI`), com rc=0 em x86_64 e em arm64. O UIKit também compilou nas duas arquiteturas. Nada disso rodou na VM.

| Framework | Nomes do SDK presentes | Pedidos pelo corpus que faltam |
|---|---:|---:|
| SwiftUI | 9592 / 21337 (45,0%) | **0 de 4394** (eram 35) |
| SwiftUICore | 26799 / 46072 (58,2%) | (contados no SwiftUI) |

- `_TransformEffect` foi para o Core (Replace/OpenSwiftUICore), como no SwiftUICore do SDK. Assim a witness table
  estática de `ViewModifier` passa a ser exportada.
- Nomes do SwiftUI de iOSSupport (Mac Catalyst): o mOS serve o mesmo `SwiftUI.framework` nos dois caminhos.
  - `Color(uiColor:)`, `Color(_: UIColor)` e `Image(uiImage:)` (`Core/MOSLote12Core.swift`) usam a `CGColor`, a
    `CGImage` e a escala do objeto UIKit, pela ponte ObjC.
  - `keyboardType(_:)` não muda nada, porque no Mac o teclado é o físico.
  - `UIViewRepresentable` e `UIViewRepresentableContext` (`UI/MOSUIKitPonte.swift`) têm as assinaturas do
    `x86_64-apple-ios-macabi.swiftinterface`. Eles usam a mesma ponte do `NSViewRepresentable`. A UIView entra pela
    NSView que o UIKit do mOS dá para ela: `mos_uikit_vista_hospedeira`, que cria uma UIWindow sem NSWindow,
    desenhada por uma `_UIHostingView`.
  - `UIHostingController` é um `UIViewController` cuja view é a `NSHostingView` do mOS, dentro de uma UIView que o
    UIKit põe na janela (`mos_uikit_vista_com_nsview`, em `UIKitCore.m`).
  - Os tipos do UIKit entram só como nomes no `sdk/AppKit/AppKit.h` do build, com `weak_import`. O SwiftUI acha as
    duas funções por `dlsym` e o `UIViewController` só pelo nome mangled. Resultado: o SwiftUI não liga com o UIKit,
    e o `nm -u` não mostra nenhum símbolo `UI*`.
- Falta testar um app Catalyst que use `UIViewRepresentable` ou `UIHostingController`.

**Reteste na VM (QEMU/TCG, harness `--nome swiftui`, 1 GiB).** A imagem saiu do build-rapido sobre a ESP do build
completo de conferência do HEAD 7d963cba, que tem o runtime Swift x86_64 real (`libswiftCoreGraphics` com 391
exports). Os arquivos de diagnóstico da sessão de compatibilidade foram tirados dessa cópia. Só o SwiftUI e o UIKit
deste lote foram mandados a quente; o runtime não.
- Desenho: a janela desenha como no teste anterior. O `Button` foi de 0 para 1, e o `Toggle` da primeira linha do
  `List` levou "Feitas" de 1 para 2.
- Abas: a janela abre. "Somar" levou o contador de 0 para 1, e o clique em "Ajustes" trocou a aba.
  - Na aba Ajustes, o conteúdo fica colado na barra de abas e não centralizado.
- O serial não teve SIGSEGV, appguard nem pânico.

## SwiftUI: sétimo lote e primeiro teste na VM (14 dez., na main)

Medido na export trie, com os pedidos de `docs/lacunas/ricardo.md`. O build foi `--from Core` no macOS, com rc=0 em
x86_64 e em arm64. O arm64 passou com e sem o `Accessibility.swiftmodule` da arquitetura.

| Framework | Nomes do SDK presentes | Pedidos pelo corpus que faltam |
|---|---:|---:|
| SwiftUI | 9592 / 21337 (45,0%) | 35 de 4394 (eram 40) |
| SwiftUICore | 26796 / 46072 (58,2%) | (contados no SwiftUI) |

- `EdgeInsets(_: NSDirectionalEdgeInsets)`. O struct entrou no AppKit.h do build do SwiftUI.
- `AXChartDescriptorRepresentable` passou a usar a classe ObjC do Accessibility, e `AXCustomContent.Importance` agora é
  o `NS_ENUM AXCustomContentImportance` de `Accessibility_mos.h`. Assim os nomes saem `__C.AX...`, como na Apple.
  - Os remendos ficam em `ACCESSIBILITY_PATCHES`, no `tools/build-swiftui-objc.py`, e só valem quando o módulo
    Accessibility da arquitetura já existe. Sem ele, o Core fica com os shims de antes. O build completo arm64
    compilava o SwiftUI antes do Accessibility e caía.
- `accessibilityCustomContent` ganhou as 24 variantes do SDK, tanto no `View` quanto no `ModifiedContent` de
  `AccessibilityAttachmentModifier`.
  - A entrada vai para a `customContentList` do anexo de acessibilidade, e um valor nil apaga a chave.
  - Na Apple, uma entrada nova troca a de mesma chave. Aqui a lista só cresce, porque a chave é interna ao Core.
- Falta 1 nome de macOS: a witness table estática de `_TransformEffect : ViewModifier`. Os outros 34 são só de UIKit.

**Teste na VM (QEMU/TCG, harness `--nome swiftui`, 1 GiB).** O app de teste é
`userland/samples-swiftui/Desenho/DesenhoApp.swift`, compilado com o swiftc do Xcode contra o MacOSX.sdk, como um app
de terceiros. O SwiftUI, o Accessibility, o DeveloperToolsSupport e o app foram mandados a quente. A imagem saiu da
ESP do build completo da cobertura (02:15).
- A janela abre e desenha:
  - `Image(size:renderer:)`: círculo com o traço de um quadrado.
  - `withCGContext`: retângulo verde pintado pelo CGContext.
  - O texto com `textRenderer`.
  - Um `List($tarefas, editActions: .all)` com um `Toggle` por linha.
- Os cliques funcionam em `Button`, `onTapGesture` e `Toggle`:
  - O Toggle de uma linha do `List` escreve no `@State` pelo Binding da linha: "Feitas" foi de 1 para 2.
  - Logo depois do clique, a captura ainda mostra o quadro antigo. Com 3 s de espera, sem outro evento, a tela já está
    atualizada. É o tempo de render no TCG, não um bug.
- Nessa ESP, todo app SwiftUI caía com SIGSEGV em `swift_getWitnessTable`:
  - A causa: o runtime Swift x86_64 tinha saído em stub. A fatia x86_64 do `libswiftCoreGraphics` tinha 6 exports, sem
    o `CGFloat`, contra 394 no build real. O mesmo acontecia com Darwin, Dispatch, `_Concurrency`, os, simd e outros.
  - Segundo a coordenação, o `build-libswift-real.sh` foi trocado no meio do build. O `build.sh` agora roda os scripts
    de uma cópia.
  - O teste usou o runtime de `build-libswift-real.sh` do HEAD, também mandado a quente.
- Com o SwiftUI de antes do `49477766` (Binding `@frozen`), o `Toggle(isOn: $linha)` caía em
  `initializeWithCopy for Binding`. Com o HEAD, não cai mais.
- Não rodou: arm64 na VM, o `beginSheet(content:)`, o `Image: Transferable` e o `#Preview`.

## SwiftUI: sexto lote (14 dez., na main)

Medido na export trie (`tools/macho-alias.py`, `ler_trie`), com os pedidos de `docs/lacunas/ricardo.md`. Compilado
no macOS para x86_64 (`--from Core`, rc=0). Nada deste lote rodou na VM.

| Framework | Nomes do SDK presentes | Pedidos pelo corpus que faltam |
|---|---:|---:|
| SwiftUI | 9564 / 21337 (44,8%) | 40 de 4394 (eram 59) |
| SwiftUICore | 26780 / 46072 (58,1%) | (contados no SwiftUI) |
| DeveloperToolsSupport | — | 0 de 14 (eram 7) |

- `tools/swiftui-apelidos.py` tem mais duas regras. Na primeira, um nome com as mesmas restrições genéricas em outra
  ordem é o mesmo nome. Isso acontece porque o nosso módulo real, o OpenSwiftUICore, ordena antes de `Swift`, e o
  SwiftUICore da Apple ordena depois. Na segunda, um símbolo definido mas oculto ("private external") é exportado com
  o próprio nome, pela tabela de símbolos (`tools/macho-alias.py`, `ocultos`). São 1427 pares.
- `ScrollPosition` completo: alvo por id, borda, ponto, x e y, `isPositionedByUser` e `Equatable`. O modificador
  `scrollPosition(_:anchor:)` ainda não rola.
- `#Preview`: o DeveloperToolsSupport ganhou `Preview`, `PreviewTrait`, `PreviewRegistry` e os builders, e o SwiftUI
  ganhou os inits da `Preview` com corpo de View. O mOS não tem o canvas do Xcode, então nada desenha a prévia.
- Desenho e texto:
  - `TextRenderer` e `View.textRenderer` existem, mas o modificador só repassa a view, porque o mOS não produz
    `Text.Layout`.
  - `GraphicsContext.draw` de `Text.Layout.Run` e `RunSlice` não gravam nada.
  - `withCGContext` usa o CGContext de um NSImage focado e grava o resultado como imagem.
  - `Image(size:label:opaque:colorMode:renderer:)` sai do ImageRenderer, desenhada pelas mesmas views do Canvas.
- Outras APIs:
  - `List(_:editActions:rowContent:)`, com um Binding por linha; apagar e mover ainda não existem.
  - `Image: Transferable`, que exporta PNG pelo NSBitmapImageRep do AppKit do mOS.
  - `NSWindow.beginSheet(content:)` e `endSheet(_:)`.
- Faltam 6 nomes de macOS:
  - 5 usam tipos ObjC que o build troca por shims Swift: `NSDirectionalEdgeInsets`, `AXChartDescriptor` (3 nomes) e
    `AXCustomContentImportance`.
  - 1 é a witness table de `_TransformEffect : ViewModifier`: o compilador emite a tabela instanciada (`WL`/`MK`), e
    não a estática (`WP`).
- Os outros 34 são só de UIKit.

## SwiftUI: quinto lote (14 dez., na main)

A medida mudou: os nomes exportados agora saem da export trie do binário (`tools/macho-alias.py`, `ler_trie`), não do
`nm`, que não lista os apelidos da trie. Os arquivos de `Core/` (e `Core/Abi`, das fatias da compat geral) só entram
com `tools/build-swiftui-objc.py --from Core`; um build só `--from UI` deixava de fora parte do que as fatias
trouxeram. Os pedidos continuam vindo de `docs/lacunas/ricardo.md`.

| Framework | Nomes do SDK presentes | Pedidos pelo corpus que faltam |
|---|---:|---:|
| SwiftUI | 9477 / 21337 (44,4%) | 59 de 4394 (eram 171) |
| SwiftUICore | 26399 / 46072 (57,3%) | (contados no SwiftUI) |
| CoreTransferable | 245 / 256 | 0 |
| Symbols | 609 / 692 | 0 |

O que entrou (compilado no macOS para x86_64, rc=0; o arm64 foi conferido só com a família Tab):

- `tools/swiftui-apelidos.py` também lê os nomes das tabelas de `docs/lacunas/*.md`, e não só do `.tbd`: os nomes
  antigos que os apps pedem (sem o contexto de extensão) ganham apelido para o nome novo;
- `WindowGroup(for:)` em todas as formas (com id, título `Text`, `LocalizedStringKey` e `StringProtocol`), com
  `PresentedWindowContent` genérico e o valor da janela decodificado por `JSONDecoder`;
- WidgetKit no SwiftUI: `Widget`, `WidgetBundle`, `WidgetBundleBuilder` (com pacote de parâmetros), `ControlWidget`,
  `ControlWidgetConfiguration` e o builder deles. Não há host de widgets: o corpo nunca é desenhado;
- ticks do `Slider` (`SliderTickContent`, `SliderTick`, o builder e o `ForEach` deles), `ToolbarSpacer`, `Group` como
  `ToolbarContent`, `ContentUnavailableView.search(text:)`, `Button(role:action:)` com o título do papel,
  `AccessibilityRotorContent` e o builder dele, `RoundedRectangularShape` (retângulo, retângulo arredondado, cápsula e
  círculo), `VisualEffect.colorEffect` (devolve o efeito sem shader), `LocalizedStringResource` interpolado numa
  `LocalizedStringKey`, e uma série de modificadores aceitos sem efeito (`submitLabel`, `toolbarRole`,
  `toolbarBackground`, `scrollEdgeEffectStyle`, `restorationBehavior`...).

Correção da família Tab, testada na VM (QEMU/TCG, `tools/mosctl.py --nome swiftui`, kernel do build
`harness-rapido` com o SwiftUI desta frente trocado na ESP). O app de teste é `userland/samples-swiftui/Abas`,
compilado com o `swiftc` do Xcode contra o MacOSX.sdk como um app de terceiros: 100 imports de SwiftUI, nenhum
ausente.

- a barra saía invertida (Notas, Ajustes, Início): a aba se registrava no `_identifiedView`, e uma `TabSection`
  avalia as abas dela antes de o `buildBlock` de fora pedir a primeira. Agora o registro é no init da `Tab`, que roda
  na ordem da árvore;
- o clique na barra e a troca feita por fora (um botão que muda o `@State`) não trocavam a aba: a `TabView` guardava
  a seleção como `Binding?`, que não é `DynamicProperty`, e lia um valor velho. Agora é um `Binding` projetado para
  `SelectionValue?`;
- medido depois da correção: a barra sai Início, Notas, Ajustes; o clique em Notas e em Início troca a aba; o botão
  leva a Ajustes; o contador em `@SceneStorage` fica entre as trocas. O ícone `note.text` não aparece, porque falta no
  catálogo de símbolos. No TCG, uma captura logo depois do clique ainda mostra o quadro anterior; com alguns segundos
  de espera a tela já mostra a troca, sem precisar de outro evento.

Os 59 que faltam: `ScrollPosition` (o upstream é uma struct vazia), `TextRenderer` e `Text.Layout`,
`GraphicsContext.withCGContext`, `Image(size:label:opaque:colorMode:renderer:)` e `Image: Transferable`, `List` com
`editActions`, `Preview(traits:body:)`, as tabelas de testemunhas de `_TransformEffect` e `AXChartDescriptorRepresentable`,
e os nomes só do UIKit (`UIViewRepresentable`, `UIHostingController`), que o macOS não tem.

## SwiftUI: quarto lote (13 dez., na main)

Mesma medida do terceiro lote (`nm -gU` contra os `.tbd` x86_64 e contra `docs/lacunas/ricardo.md`), agora do
checkout principal com `MOS_SWIFT_BUILD=build/frentes/swiftui/swift`. Só compilado no macOS (x86_64); nada rodou na
VM, então o arrasto e as animações não foram exercitados.

| Framework | Nomes do SDK presentes | Pedidos pelo corpus que faltam |
|---|---:|---:|
| SwiftUI | 9155 / 21337 (42.9%) | 171 de 4394 (eram 611; com as fatias da compat geral) |
| SwiftUICore | 24406 / 46072 (53.0%) | (contados no SwiftUI) |

O que entrou:

- arrastar e soltar (`UI/MOSDragDrop.swift`, f2205833): o `NSHostingView` é destino de arrasto do AppKit do libSystem
  (`appkit_input.c`). Cada view com `onDrop`/`dropDestination` anota o quadro `.global` num registro, e o soltar vai
  para o menor alvo sob o cursor que aceita um tipo do pasteboard. `DropInfo` lê o pasteboard de arrasto e monta
  `NSItemProvider`s; `dropDestination` importa pelas representações `Transferable`. `draggable`/`onDrag` começam um
  `NSDraggingSession` com o item exportado. Também `DropSession`, `DragSession`, `DropOperation.Set`,
  `onDropSessionUpdated` e `onDragSessionUpdated`. A prévia do arrasto não é desenhada;
- keyframes e fases (`Core/MOSKeyframes.swift`, `UI/MOSKeyframeAnimator.swift`): `Keyframes`,
  `KeyframeTrackContent`, `KeyframeTrack`, `Linear`/`Cubic`/`Spring`/`MoveKeyframe`, os dois builders,
  `KeyframeTimeline`, `KeyframeAnimator`, `PhaseAnimator`, `keyframeAnimator` e `phaseAnimator`. Os tipos e os inits
  ficam no módulo Core (por causa do nome mangled); o corpo dos animadores usa `TimelineView(.animation)`. No
  `PhaseAnimator` cada fase dura um passo fixo de 0,35 s, porque o upstream chama a conclusão de `withAnimation` na
  hora, sem esperar a animação;
- tabelas: `TableColumn` ordenável por keypath (`KeyPathComparator`, `String.StandardComparator`) e arrastar e soltar
  nas linhas (`TableRowContent.draggable`, `dropDestination` com `OnInsertTableRowModifier`);
- documentos: `FileDocument`, as configurações de leitura e gravação e os `fileExporter` de documento e de
  `Transferable`. Gravam pelo `NSSavePanel` do libSystem, que hoje sempre cancela, e então vão para `onCancellation`;
- `badge` desenha o rótulo à direita da linha (zero não aparece), mais `BadgeProminence`. `searchable` aceita
  sugestões e há `searchFocused`. Entraram os `alert` sem mensagem;
- estilos: `TabViewStyle`, `NavigationViewStyle` (`.stack` põe o NavigationView numa coluna só), `TextEditorStyle`
  (`.plain` tira o fundo e a borda do editor), `ControlGroupStyle` (o ControlGroup desenha pelo estilo do ambiente);
  botões `.glass`, `.glassProminent` e `.accessoryBar`;
- `WindowDragGesture` move a janela pelo `performWindowDragWithEvent:` do libSystem. `MagnificationGesture` existe e
  não dispara, porque o mOS não recebe pinça. `HelpLink` usa o `NSHelpManager`. `InsetGroupedListStyle` desenha como a
  lista com recuo;
- `ScrollPhase` e `onScrollPhaseChange` (a ScrollView do mOS não informa fases: a ação não é chamada),
  `containerBackground`, `PresentationSizing` (`.fitted`, `fitted`/`sticky` por eixo, `presentationSizing` mede o
  conteúdo), `TextField` com formato e valor opcional, `TextField`/`LabeledContent` com `LocalizedStringResource`;
- build: `MOS_SWIFT_BUILD` no `tools/build.sh` e nos scripts Swift (0626d9b1). O SwiftUI arm64 compila isolado em
  `build/frentes/swiftui`, na ordem runtime → Combine → Foundation → overlays → Symbols/UTI → CoreTransferable →
  SwiftUI. O CoreTransferable arm64 sai antes do
  SwiftUI arm64; sem ele, o `Never` deixava de ser `View` no arm64.

- `Shader`, `Shader.Argument`, `ShaderLibrary` e `ShaderFunction` com a API da Apple (19a81695), em
  `Replace/OpenSwiftUICore/Graphic/Shader/Shader.swift`. O mOS não executa shaders Metal: `colorEffect`,
  `distortionEffect` e `layerEffect` desenham a view como ela é, e `compile(as:)` volta sem erro. Os nomes com
  `RBShader` do RenderBox da Apple ficam de fora.
- `SceneStorage` com o layout `@frozen` e todos os inits da Apple (`UI/MOSFrenteSceneStorage.swift`). O valor dura
  enquanto o processo vive: o mOS ainda não restaura cenas.

- A família `Tab` (66a6ff92, 604e3f73): `TabContent`, `TabContentBuilder` (1 a 6 abas, `if`, `if/else`),
  `Tab` com todos os inits, `TabRole`, `DefaultTabLabel`, `TabSection`, `AnyTabContent`, os modificadores de aba e o
  `TabView` com abas. Cada aba vira a página `content.tabItem { label }` da `TabView` do mOS, que agora liga a seleção
  tipada pelo valor de `Tab(value:)`. Badge, papel, posição, personalização e cabeçalho de seção ficam guardados sem
  efeito: a barra do mOS é uma fila de rótulos, sem barra lateral. Medido no `nm`: 205 dos 225 nomes da família.
  Compila em x86_64 e arm64 (rc=0, 50239 exports no arm64). Faltam três coisas, e nenhuma fecha só no módulo UI:
  `ForEach`/`Group` como `TabContent` e `Tab(systemItem:)`. O `Group` (e o `ForEach`) do core fixa `typealias Body = Never`
  na própria declaração, como o da Apple; testado em 14 dez.: o swiftc 6.4.2 recusa a conformidade (`Group<Content>` não
  conforma a `TabContent`), porque `Never` não é `TabContent` e o `Body` não pode ser `Group`. O `TabItemKind` do
  `Tab(systemItem:)` não está na interface do macOS. O `PresentedWindowContent` virou genérico (134884bb), substituindo
  o esboço do upstream.

Os 379 que faltavam ficaram, a partir de 14 dez., com as fatias da compat geral (`Core/Abi`, `UI/Abi`). Entre eles: `SceneStorage` (é `@frozen`, e o app lê os campos direto, então o layout tem de ser o da
Apple), `WindowGroup(for:)` com `PresentedWindowContent`, `Shader`/`ShaderLibrary` e os efeitos de shader,
`Tab`/`DefaultTabLabel`, `EditActions`, `Edge.Corner`/`ConcentricRectangle`, `dragContainer`/`dragConfiguration`, `UIViewRepresentable` (iOS) e `Color(uiColor:)`.

## SwiftUI: terceiro lote (13 dez., branch `claude/swiftui-completo`)

Medida: `nm -gU` do `SwiftUI.framework` gerado no worktree (o `SwiftUICore` do mOS só reexporta o SwiftUI) contra os
`.tbd` x86_64 do MacOSX.sdk 27.2 (lidos com o `ler_tbd` do `tools/sdk-cobertura.py`) e contra os símbolos que o
corpus pede em `docs/lacunas/ricardo.md`. Só compilado com `tools/build-swiftui-objc.py` no macOS; nenhum app rodou na
VM e os testes de host Swift (`tools/test-swiftui.sh`, `tools/test-frameworks-swift.sh`) não rodaram: dependem do
`build/machotest`, que só existe no Linux. O `docs/compat-cobertura.md` não foi regerado (falta um libSystem do mesmo
build); os números abaixo são desta medida.

| Framework | Nomes do SDK presentes | Antes (placar) | Pedidos pelo corpus que faltam |
|---|---:|---:|---:|
| SwiftUI | 5868 / 21337 (27.5%) | 20.1% | 611 de 4394 (antes 673) |
| SwiftUICore | 24291 / 46072 (52.7%) | 50.7% | (contados no SwiftUI) |
| CoreTransferable | 245 / 256 (95.7%) | 0.8% | 0 de 33 |
| Symbols | 609 / 692 (88.0%) | 2.6% | 0 de 37 |

O que entrou:

- `.task(id:)` e `.task(priority:)` de verdade: o módulo de UI deixou de usar um `Task` síncrono próprio
  (`OpenSwiftUIMOS/App/MOSConcurrency.swift`, que rodava a ação na hora e não cancelava) e passou a compilar com o
  `_Concurrency` real. O `_TaskValueModifier` roda a ação async num `Task`, cancela ao sumir e recomeça quando o `id`
  muda, e os nomes levam `_Concurrency.TaskPriority` como os da Apple. Os 4 nomes pedidos estão exportados;
- `Symbols.framework` (Swift, `userland/frameworks/Symbols`): a API dos efeitos de símbolo com os nomes da Apple. Com
  ele o build liga `OPENSWIFTUI_LINK_SYMBOLS` e o `symbolEffect` do upstream entra; `ContentTransition.symbolEffect`
  foi para o core (no módulo de UI o nome mangled ganhava contexto de extensão). Faltam os nomes de ponte ObjC do
  Symbols e o `rbAnimation`/`rbOptions`;
- `CoreTransferable.framework` (Swift, `userland/frameworks/CoreTransferable`): `Transferable`,
  `TransferRepresentation` e as representações (`DataRepresentation`, `FileRepresentation`, `ProxyRepresentation`,
  `CodableRepresentation`, tupla, condicional, `visibility`, `suggestedFileName`), `TransferableError`, as
  conformidades de `Data`/`String`/`URL`/`AttributedString` e a extensão do `NSItemProvider`. O `Never.body` vai com
  `@_originallyDefinedIn(module: "SwiftUI")`, e o SwiftUI reexporta o CoreTransferable (`LC_REEXPORT_DYLIB`), como na
  Apple. Faltam 12 nomes do `.tbd` (tabelas de testemunha genéricas e um requisito oculto);
- `NSItemProvider` no libSystem (`foundation_more.c`): guarda as representações registradas (dados, arquivo, objeto),
  responde `registeredTypeIdentifiers`/`hasItemConformingToTypeIdentifier:` e carrega dados, arquivo (cópia em
  `/tmp/NSItemProvider`) e `NSString`. Compilado sozinho com o zig freestanding; o libSystem inteiro não foi gerado;
- `ShareLink` (todos os inits do SDK), `SharePreview` e `DefaultShareLinkLabel`. O mOS não tem serviços de
  compartilhamento: o botão exporta cada item pelo `Transferable` e põe o resultado na área de transferência geral
  (texto e URL como texto, o resto pelos dados do primeiro tipo exportável). Assunto, mensagem e prévia ficam guardados
  e não aparecem;
- `refreshable` e `RefreshAction`/`EnvironmentValues.refresh`: a ação vai para o ambiente, como no macOS (sem gesto
  de puxar na lista);
- duplicatas que a main ganhou no Foundation (`ReferenceConvertible`, `IndexSet.integerLessThan`) saíram do
  `SwiftUI/Extras`.

Os 611 que faltam são uma cauda longa (o maior grupo tem 10 nomes): `draggable`/`dropDestination` (agora possíveis,
com o CoreTransferable), `TableColumn`, `searchable` e `searchFocused`, `fileExporter`, `alert` com `presenting:`,
keyframes (`KeyframesBuilder`, `keyframeAnimator`), `containerBackground`, `badge`, `Tab`/`TabBarOnlyTabViewStyle`,
`SceneStorage`, `WindowGroup.init` novos, `onScrollPhaseChange`, os estilos de vidro (`GlassButtonStyle`...),
`LabeledContent`, `HelpLink`, `MagnificationGesture`, `WindowDragGesture`, `WidgetBundleBuilder`.

## SwiftUI: o que entrou em 13 dez. (branch `claude/pend-ricardo`)

Medida: exports do `SwiftUI.framework` gerado no worktree (`nm`) contra os símbolos SwiftUI de `docs/lacunas/ricardo.md`
(machocheck de 17 nov.). Os símbolos que os apps pedem e o framework não exporta caíram de **1256 para 673** (889
no primeiro lote, 673 depois do segundo). Só
compilado com `tools/build-swiftui-objc.py --from Core` no macOS; nenhum app rodou em VM, então nada aqui diz que um
app abre.

Regra de nome que apareceu no caminho: membro de tipo do core (`EnvironmentValues`, `Color`, `Image`, `Binding`, `Text`,
`GraphicsContext`) declarado no módulo de UI ganha contexto de extensão no nome mangled (`...VAAE...`) e não casa com o
da Apple. Esses membros moram em `userland/sdk/swift-objc/SwiftUI/Core/*.swift`.

Implementado (com o comportamento do macOS):

- ambiente: `dismiss`, `isPresented`, `dismissWindow`, `presentationMode`, `isScrollEnabled`, `scenePhase` (sempre
  `.active`), `menuIndicatorVisibility`, `disableAutocorrection`, `defaultMinListRowHeight`, `openWindow`;
  `Color(_:bundle:)`, `Color`/`Image` de recurso do catálogo, `Binding(get:set:)` com `Transaction`, `Color.gradient`;
- rolagem: `ScrollViewReader`/`ScrollViewProxy.scrollTo` (com a âncora da Apple), `scrollIndicators`,
  `contentMargins`, `defaultScrollAnchor`, `scrollPosition(id:)` (só de ida);
- `navigationTitle`/`navigationSubtitle` põem o título/subtítulo no `NSWindow`; `SecureField` (texto mascarado sobre o
  `TextField`); `listRowBackground`, `MutableCollection.move(fromOffsets:toOffset:)`; `onContinuousHover` (sobre
  `onHover`); `AnyShape`; `TabView(selection:content:)` para qualquer tipo (o binding só liga com `Int`);
- `Canvas` e `GraphicsContext`: o contexto grava fill/stroke/texto/imagem com transformação, opacidade e recortes, e o
  Canvas desenha o gravado com as views de forma (cor, estilo, gradientes linear/radial/cônico);
- `AttributeScopes.SwiftUIAttributes` (o build renomeia o escopo do upstream e as chaves `"SwiftUI.Font"`...);
- `Grid` com o armazenamento da Apple (`_LayoutRoot<GridLayout>`), `GridLayout` público, `gridColumnAlignment`,
  `gridCellAnchor`, `gridCellUnsizedAxes` (o layout dos campos dos modificadores `_Grid*Modifier` foi inferido da API);
- cenas: `Window`, `Settings`, `CommandGroup`/`CommandGroupPlacement`/`CommandMenu` e os grupos prontos,
  `WindowStyle`/`WindowToolbarStyle` e os estilos.

Stubs honestos (o app liga, o efeito não acontece): `ColorPicker` (mostra a amostra, sem painel de cores);
`onDrop`/`onDrag`/`DropDelegate` (o window server não entrega arrastos ao SwiftUI); `fileImporter` (o `NSOpenPanel`
do mOS responde Cancelar, então fecha sem chamar `onCompletion`); `LongPressGesture`/`onLongPressGesture` terminam no
toque; `listRowSeparator*`, `scrollBounceBehavior`, `scrollTargetBehavior`/`scrollTargetLayout`,
`accessibilityHidden`, `Text.accessibilityLabel`, `onDeleteCommand`, `onCommand`; no Canvas, filtros, símbolos
(`resolveSymbol` devolve nil), `clipToLayer`, recorte inverso e rotação de texto/imagem; os comandos não entram no menu;
`Settings` não vira janela e `openSettings` não faz nada; `windowStyle`/`windowToolbarStyle` não mudam a janela.

Segundo lote (889 -> 673, mesma medida, mesmo limite: só compilado):

- `Table` com `TableColumnContent`/`TableRowContent` (requisitos na ordem da Apple), `TupleTableColumnContent`
  (@frozen), os builders, `TableColumn` (título, `value:` de `String`, `sortUsing:`, `width`), `alignment(_:)`,
  `TableRow`, `TableForEachContent`, `DynamicTableRowContent`, `TableStyle` (inset/bordered/automatic). O corpo coleta
  colunas (Mirror nas tuplas) e linhas em tempo de execução e desenha cabeçalho, linhas alternadas, seleção simples ou
  múltipla; clicar no cabeçalho de uma coluna com comparador troca a ordem no binding `sortOrder`;
- `DatePicker` (todos os inits de rótulo, título e intervalo), `DatePickerComponents` e `DatePickerStyle` com os
  estilos do macOS: o campo mostra data e hora no fuso local e anda um dia/uma hora dentro do intervalo;
  `DisclosureGroupStyle` e `GroupBoxStyle` (os grupos chamam o estilo do ambiente);
- Core: `_AnchorWritingModifier`/`anchorPreference` (primitivo: a âncora sai da geometria animada da view),
  `_FlipForRTLEffect`, `_ColorMultiplyEffect`, `OffsetShape`/`ScaledShape`/`RotatedShape`/`TransformedShape` e os
  atalhos de `Shape`, `Animation.spring(_:blendDuration:)`, `MenuOrder`, `menuOrder`, `isSearching` (true enquanto o
  campo do `searchable` tem texto), `defaultMinListHeaderHeight`, `textContentType` (só guarda);
- `popover(item:)` nas duas formas de `arrowEdge`, `alert(_: LocalizedStringKey, presenting:...)`,
  `navigationDestination(item:)`, `TextField(..., axis:)` (continua de uma linha), `WindowBackgroundShapeStyle`,
  `NSHostingView`/`Controller.safeAreaRegions` e `sceneBridgingOptions` (guardam o valor), `PresentationDetent`.

Stubs do segundo lote: `swipeActions`, `presentationDetents`, `MenuBarExtra`/`MenuBarExtraStyle` (a cena não cria item
de status), `Gesture.modifiers` (não confere as teclas), `badge`, `navigationBarBackButtonHidden`, `accessibilityInputLabels`/`RespondsToUserInteraction`/
`ScrollAction`; no `DatePicker`, `.graphical`/`.compact`/`.field` desenham o mesmo campo (sem calendário); `Table` sem
`KeyPathComparator` (o Foundation do mOS não tem), sem personalização de colunas, linhas com filhos nem largura
ajustável com o mouse.

Falta (maiores no placar, na medida do segundo lote; o terceiro lote acima fechou `.task(id:)`,
`ContentTransition.symbolEffect`, `ShareLink`/`SharePreview` e `refreshable`): `Text(LocalizedStringResource)` (16,
depende do Foundation), WidgetKit (`Widget`/`WidgetBundle`, 10), `dropDestination`/`draggable`, `containerBackground`,
keyframes (`keyframeAnimator`, `KeyframeTrack`), leitura atrasada de preferência (`overlayPreferenceValue`,
`_PreferenceValue`, `_DelayedPreferenceView`), `TabViewStyle`, `ControlGroupStyle`, `FileDocument`,
`presentationBackground`/`CompactAdaptation`, Charts.

