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

- [x] 1 libswiftUIKit no Linux (15 nov.): `tools/build-swift-uikit-objc.sh` no `build.sh`; ligação em dois níveis (0 `_swift_*` em busca plana); `tools/test-uikit-swift.sh` **28/28** no `build/machotest`; os 278 `$s5UIKit…` saíram de `sys_zerados.c` (o overlay exporta os 278 com o mesmo nome)
- [x] 2 PhotosUI do Catalyst (15 nov.): framework ObjC + `libswiftPhotosUI`, `tools/test-photosui.sh` **18/18**, 27 stubs fora; detalhes em `docs/photosui.md`. Falta o PhotosUI do macOS (AppKit)
- [x] 3 Combine × Foundation (16 nov.): `userland/sdk/swift-objc/Foundation/CombinePublishers.swift` (Timer.publish/TimerPublisher, NotificationCenter.Publisher, URLSession.DataTaskPublisher, KeyValueObservingPublisher, RunLoop e OperationQueue como Scheduler; JSONDecoder: TopLevelDecoder já vinha do swift-foundation); `tools/test-combine-foundation.sh` **17/17**; os 6 stubs `…7Combine…` restantes saíram. O DataTaskPublisher só foi provado no caminho de erro: o fetch real depende do NSURLSession (frente da Patricia)
- [x] 4 SwiftUI.framework no build: `tools/build-swiftui-objc.py` (Deps, Core, UI, Link), chamado pelo `tools/build.sh` (x86_64 e arm64). No macOS o link do zig cai e o script repete com o `clang++` do Xcode
- [ ] 5 SwiftUI completo — em andamento (13 dez., branch `claude/pend-ricardo`), ver a seção abaixo

- [ ] 6 UIKit Catalyst completo
- [ ] 7 Apps e build final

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
de status), `Gesture.modifiers` (não confere as teclas), `containerRelativeFrame` (ocupa o espaço proposto; não divide
por `count`/`span`), `badge`, `navigationBarBackButtonHidden`, `accessibilityInputLabels`/`RespondsToUserInteraction`/
`ScrollAction`; no `DatePicker`, `.graphical`/`.compact`/`.field` desenham o mesmo campo (sem calendário); `Table` sem
`KeyPathComparator` (o Foundation do mOS não tem), sem personalização de colunas, linhas com filhos nem largura
ajustável com o mouse.

Falta (maiores no placar): `_TaskValueModifier` (`.task(id:)`, 18 apps: a ação async some no build),
`Text(LocalizedStringResource)` (16, depende do Foundation), `ContentTransition.symbolEffect` (14), WidgetKit
(`Widget`/`WidgetBundle`, 10), `ShareLink`/`SharePreview` e `dropDestination`/`draggable` (dependem de
`CoreTransferable`), `containerBackground`, keyframes (`keyframeAnimator`, `KeyframeTrack`), leitura atrasada de
preferência (`overlayPreferenceValue`, `_PreferenceValue`, `_DelayedPreferenceView`), `TabViewStyle`,
`ControlGroupStyle`, `FileDocument`, `refreshable`, `presentationBackground`/`CompactAdaptation`, Charts.

