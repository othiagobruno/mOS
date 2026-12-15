# UIKit do Mac Catalyst no mOS

Apps Catalyst (o WhatsApp para Mac é um) ligam o UIKit pelo caminho do Catalyst,
`/System/iOSSupport/System/Library/Frameworks/UIKit.framework/Versions/A/UIKit`, e a camada Swift dele
(`/System/iOSSupport/usr/lib/swift/libswiftUIKit.dylib`). O mOS monta esse framework sobre o AppKit que já tem.

## Onde está

- `userland/frameworks/UIKit/`, compilado por `tools/build-frameworks-objc.ps1` (o arquivo `install-path` dá o caminho do
  Catalyst e uma cópia em `UIKit.framework/UIKit`, porque o VFS não tem links simbólicos).
  - `UIKitConstants.m`: as ~290 constantes que os apps importam (notificações, chaves, identificadores de menu,
    estilos e pesos de fonte, traços de acessibilidade, `UIEdgeInsetsZero`...), com os tipos e valores do SDK da Apple.
  - `UIKitClasses.m`: ~200 classes com a hierarquia da Apple (`UIButton : UIControl : UIView : UIResponder`,
    `UIImagePickerController : UINavigationController`...), para subclasses e casts dos apps. A maioria ainda só tem o
    comportamento herdado.
  - `UIKitCore.m`: o que leva um app até a tela:
    - `UIApplicationMain` → `UIApplication` + delegate (`application:didFinishLaunchingWithOptions:`);
    - cena: `application:configurationForConnectingSceneSession:options:` ou o `UIApplicationSceneManifest` do Info.plist →
      `UIWindowScene` + delegate da cena (`scene:willConnectToSession:options:`, `sceneDidBecomeActive:`);
    - `UIWindow.makeKeyAndVisible` → uma `NSWindow` do AppKit do mOS, cujo conteúdo é uma NSView hospedeira que desenha a
      árvore de `UIView` (fundo, `-drawRect:` de subclasses e o texto do `UILabel`);
    - `UIView` (hierarquia, frame/bounds/center, conversão de coordenadas, `hitTest:`), `UIViewController` (view
      preguiçosa, `viewDidLoad`, filhos), `UIColor` (cores fixas e as do sistema no tema claro), `UIFont`
      (tamanhos dos estilos de texto do Catalyst), `UIImage` sobre `CGImage`, `UIScreen`, `UIDevice` (idioma Mac),
      `UITraitCollection`;
    - o laço de eventos é o `NSApplication` do mOS.
  - `UIKitFunctions.m`: contexto de imagem (`UIGraphicsBeginImageContextWithOptions`...), consultas de acessibilidade
    (tudo desligado), categorias de tamanho de texto, `CGRectFromString`, `NSStringFromCGAffineTransform`.
- Teste: `tools/test-catalyst.ps1` compila `userland/tests-catalyst/main.m` (app com delegate de cena) contra o framework
  e roda no harness: **9/9**, e o quadro sai com os retângulos das views e o texto do `UILabel`.

## Estado (7 nov. 2026)

- WhatsApp: os 571 símbolos do UIKit.framework resolvem (ausentes distintos 4.265 → **3.694**; importações sem
  implementação 24.990 → 7.030).
- Ainda não: eventos de mouse/teclado entregues às `UIView` (o `hitTest:` existe, falta ligá-lo aos eventos da
  NSView hospedeira), Auto Layout, animações (os blocos rodam na hora), alpha parcial (falta `CGContextSetAlpha` no CG
  do libSystem), controles (`UIButton`, `UITextField`, `UITableView`, `UICollectionView`... são só a hierarquia),
  navegação e apresentação modal, `UIImage` de arquivos/assets, PNG/JPEG de saída.
- Próximo: a camada Swift (`libswiftUIKit`, 382 símbolos no WhatsApp), que precisa de um módulo clang UIKit com os
  nomes da Apple para o overlay compilar.

## libswiftUIKit (overlay Swift)

- Módulo clang `UIKit` (`userland/sdk/swift-objc/sdk/UIKit/UIKit.h` + entrada no `module.modulemap`), no formato do SDK
  da Apple: typedefs com wrapper Swift (`UIWindowLevel`, `UIContentSizeCategory`, `UIAccessibilityTraits`,
  `UIMenuIdentifier`, `UIActionIdentifier`), os `NS_ENUM`/`NS_OPTIONS` de menus, botões, eventos de controle e teclas,
  e as classes que o overlay estende. Os nomes mangled levam o nome C deles (`So13UIWindowLevela`, `So0A6EventsV`...).
- Overlay `userland/sdk/swift-objc/UIKit/*.swift`, compilado por `tools/build-swift-uikit-objc.ps1` como módulo `UIKit`
  (interop, library evolution) e ligado em `/System/iOSSupport/usr/lib/swift/libswiftUIKit.dylib`. O `UIKit.o` fica em
  `overlays/uikit`, fora do link estático dos outros testes.
  - `UIKit.swift`: `IndexPath(row:section:)`/`item`, `UIContentSizeCategory` (comparação, `isAccessibilityCategory`),
    `_UIKitNumericRawRepresentable` e `UIWindowLevel` (aritmética), `UIAccessibilityTraits: OptionSet`,
    `NSDiffableDataSourceSnapshot` e `NSDiffableDataSourceSectionSnapshot` (Swift puro).
  - `Menus.swift`: os inits Swift de `UIAction`, `UIMenu`, `UICommand`, `UIKeyCommand`, `UIBarButtonItem`,
    `UIButton(type:primaryAction:)`; `UIControl.enumerateEventHandlers`; `UISheetPresentationController.preferredCornerRadius`;
    `UIFocusEnvironment.contains`; `UIConfigurationColorTransformer`/`UIConfigurationTextAttributesTransformer`; os
    protocolos `UIContentConfiguration`/`UIContentView`/`UIConfigurationState`.
- No framework, `UIKitMenus.m` dá estado de verdade a menus, ações, comandos, itens de barra e `UIButton`, e o
  `UIControl` guarda alvos+ações e `UIAction` (`sendActionsForControlEvents:` dispara).
- Teste: `tools/test-uikit-swift.ps1` (`userland/tests-swiftobjc/uikit`) → **16/16**.
- WhatsApp: libswiftUIKit 278 → 232 → **206** distintos (282 importações); total 3.694 → **3.622**. Falta:
  `UIButton.Configuration` (35), as configurações de lista/célula/fundo (`UIListContentConfiguration`,
  `UIBackgroundConfiguration`, `UICellAccessory`, `UICellConfigurationState`), os data sources "diffable" (classes
  genéricas), as registrations de célula, `UIPointerStyle`/`UIPointerEffect` e `AttributeScopes.UIKitAttributes`.

## libswiftUIKit completa, entrada e controles (7 nov. 2026)

- **Terceira leva do overlay** (`Configurations.swift`, `DataSources.swift`): `UIButton.Configuration` (+ `UIButton.configuration`
  e `init(configuration:primaryAction:)`), `UIListContentConfiguration`, `UIBackgroundConfiguration`,
  `UICellConfigurationState` (com a ponte para a classe ObjC), `UICellAccessory`, `UICollectionLayoutListConfiguration`,
  `UIListSeparatorConfiguration`, `NSCollectionLayoutSection.list`, os acessores de configuração das células,
  `UITableViewDiffableDataSource`/`UICollectionViewDiffableDataSource` (respondem como `UITableViewDataSource`),
  `UICollectionView.CellRegistration`/`SupplementaryRegistration` + `dequeueConfigured…`, `UIPointerEffect`/`UIPointerShape`/
  `UIPointerStyle`, `AttributeScopes.UIKitAttributes`, `UIFocusSystem.focusSystem(for:)`, `UITextDirection.layout`,
  `UILayoutPriority`. No Foundation, a ponte `IndexPath ↔ NSIndexPath`.
- **WhatsApp: libswiftUIKit 0 ausentes**; total **3.413**. Teste `uikit` **26/26**.
- **Entrada** (`UIKitEvents.m`): a NSView hospedeira traduz mouse em `UITouch`/`UIEvent` na view do `hitTest:`;
  `touchesBegan/Moved/Ended` sobem pela cadeia de resposta (view → view controller → superview → janela → `UIApplication`
  → delegate); gestos de toque, arrastar e toque longo acompanham o toque; o teclado vai para o primeiro respondedor
  (`insertText:`/`deleteBackward`).
- **Controles** (`UIKitControls.m`): `UIControl` com alvos/ações e `UIAction` (TouchDown, TouchUpInside,
  PrimaryActionTriggered); `UIButton` desenha o título; `UITextField` edita pelo teclado (delegate, EditingChanged,
  `UITextFieldTextDidChangeNotification`); `UISwitch` alterna e manda ValueChanged.
- **libSystem:** `CGContextSetAlpha` no CoreGraphics (alfa global do contexto nas cores de preenchimento e traço); a
  `UIView` o usa para `alpha < 1` (ainda sem multiplicar pelo alfa dos ancestrais).
- Teste `catalyst` **15/15** (cliques, gesto, cadeia de resposta, teclado, interruptor).

## Layout, rolagem, tabelas, coleções e navegação (7 nov. 2026)

- **`UIKitViews.m`** (novo): `UIScrollView` (`contentOffset` = origem dos bounds, limitado a `contentSize` +
  `contentInset`; roda do mouse pela NSView hospedeira e arrasto do toque; `scrollViewDidScroll:`), `UITableView`
  (alturas por linha/delegate, cria só as células na área visível e solta as que saem, seleção por toque com
  `didSelectRowAtIndexPath:`, `scrollToRowAtIndexPath:`), `UITableViewCell` (estilos com `textLabel`/`detailTextLabel`),
  `UICollectionView` com `UICollectionViewFlowLayout` (itens em linhas que quebram pela largura; só rolagem vertical) e
  `UICollectionViewListCell`, `UINavigationController` (pilha, `UINavigationBar` com título e "‹ Voltar" que faz pop,
  `navigationItem`/`navigationController`), `UILayoutGuide` (área segura, margens).
- **Auto Layout:** as âncoras do UIKit reaproveitam as classes de restrição do AppKit do mOS (`cx_layout_anchor`,
  `cx_layout_constraints`, `cx_layout_constraint_info` no `appkit.c`); a `UIWindow` resolve as restrições ativas das
  views com `translatesAutoresizingMaskIntoConstraints = NO` por propagação de igualdades (bordas, centro, largura,
  altura, multiplicador/constante, limites `>=`/`<=` constantes) antes do `layoutSubviews`. Sem prioridades nem
  desigualdades entre views.
- **Overlay Swift:** os data sources diffable respondem pelos seletores do protocolo ObjC
  (`numberOfSectionsInCollectionView:`, `collectionView:cellForItemAtIndexPath:`…), então a `UICollectionView`/`UITableView`
  do mOS desenha as células do `cellProvider`.
- **Foundation do libSystem:** `-[NSMutableDictionary setDictionary:]` e `+[NSSet setWithObject:]` (faltavam: o
  conjunto de toques chegava vazio e o cache de células da tabela nunca ficava guardado).
- Testes: `catalyst` **23/23** (Auto Layout por âncoras, tabela com só as células visíveis, roda do mouse e limite da
  rolagem, seleção por toque, push/pop com a barra), `uikit` **28/28** (coleção real alimentada pelo diffable).
- (Modais, animações e prioridades: seção seguinte.)

## Modais, alertas, animações e prioridades do Auto Layout (7 nov. 2026)

- **`UIKitModal.m`:** `presentViewController:animated:completion:` põe a view do controlador num contêiner sobre a
  janela (fundo escurecido; folha centralizada de 540×620 no estilo padrão do Catalyst, tela inteira em
  `FullScreen`/`OverFullScreen`), sempre sobre o topo da pilha de apresentações; `dismissViewControllerAnimated:` fecha o
  apresentado (vale chamado no apresentador ou no apresentado), com `viewWill/DidAppear`/`Disappear` e o completion.
  `presentedViewController`/`presentingViewController`/`modalPresentationStyle` ficam em objetos associados (nenhum ivar
  novo no `UIViewController`). `UIAlertController`/`UIAlertAction`: título, mensagem, campos de texto
  (`addTextFieldWithConfigurationHandler:`), botões lado a lado (até dois) ou empilhados (folha de ações); tocar chama o
  handler e fecha.
- **`UIKitAnimation.m`:** o bloco muda o modelo na hora (como no UIKit) e só a apresentação anda: o mOS fotografa as
  views das janelas antes e depois do bloco (com o Auto Layout resolvido dos dois lados, então animar a constante de uma
  restrição + `layoutIfNeeded` funciona) e anima `frame`, `alpha` e `backgroundColor`. A NSView hospedeira desenha com os
  valores interpolados e devolve o modelo logo depois. Curvas: pontos de controle do `CAMediaTimingFunction` do
  CoreAnimation do libSystem (easeInOut, easeIn, easeOut, linear), cúbicas próprias e mola amortecida (`dampingRatio`).
  API: `animateWithDuration:` (todas as variantes, com atraso e opções), `usingSpringWithDamping:`,
  `animateKeyframesWithDuration:` + `addKeyframeWithRelativeStartTime:`, `transitionWithView:`, `performWithoutAnimation:`,
  `UIViewPropertyAnimator` (pausar, `fractionComplete`, inverter, `stopAnimation:`, `finishAnimationAtPosition:`,
  `pausesOnCompletion`, `runningPropertyAnimatorWithDuration:`), `UICubicTimingParameters`, `UISpringTimingParameters`.
  Relógio a 60 Hz por `NSTimer`; `+[UIView _mosAdvanceAnimationClock:]` adianta o relógio nos testes.
- **Prioridades no Auto Layout:** as igualdades são resolvidas da maior para a menor prioridade (uma obrigatória fixa o
  atributo antes das opcionais), e os limites `>=`/`<=`, constantes ou relativos a outra view, ajustam bordas, centro,
  largura e altura sem vencer igualdades de prioridade maior.
- Teste `catalyst`: a suíte anterior (prioridades, folha modal, alerta com handler, `animate` no meio da curva e no fim,
  mola que passa do alvo, `UIViewPropertyAnimator` com fração manual e parada no meio) mais `transform`, `contentOffset`
  animado e `transitionWithView:` com imagem. O comando continua `tools/test-catalyst.ps1` (harness Windows).
- **`transform`:** `UIView` guarda um `CATransform3D` (o `CGAffineTransform` é a parte afim) em volta do centro. `bounds`
  e `center` ficam no modelo; `frame` com transform identidade é o retângulo exato, e com outra matriz é a caixa
  alinhada aos eixos. `convertPoint:`/`hitTest:` aplicam a matriz. O layer (`CALayer` desta view) espelha `transform`.
  No contexto bitmap o CTM recebe a parte afim, então escala, rotação no plano e translação saem no pixel. Perspectiva
  e rotação em X/Y entram na caixa e no hit-test com divisão por w; a inversa e o CTM usam só a parte afim.
- **`contentOffset` animado:** `setContentOffset:animated:` (e `scrollRectToVisible:animated:`) anda 0,25 s na curva
  linear, com o mesmo teto de antes. O modelo vai ao fim na hora; `_mosPresentationContentOffset` é o valor desenhado.
  `animateWithDuration:` também interpola o offset. `animated:NO` continua imediato.
- **Transição com imagem:** `transitionWithView:` com opção de transição (cross dissolve, flip, curl) fotografa a view
  antes e depois do bloco e, num contexto bitmap, cruza os dois bitmaps. Flip e curl são esse crossfade, sem malha 3D.
  Sem o bit de transição, o comportamento antigo (só propriedades) permanece.
- **Alfa dos ancestrais:** o preenchimento usa o produto do alfa da view com o dos ancestrais.
- O contexto da janela do AppKit ainda ignora `CGContextConcatCTM` e `CGContextDrawImage` (isso está em `appkit.c` /
  no caminho não-bitmap de `coregraphics.c`, fora deste trabalho). Na janela, transform e a imagem da transição não
  movem pixel; hit-test, `frame` e o bitmap (`UIGraphics`) honram. `popoverPresentationController` continua vazio.

## Linux (15 nov. 2026)

- `tools/build-swift-uikit-objc.sh` (porte do `.ps1`, chamado pelo `tools/build.sh` depois do Foundation): compila o overlay e
  liga `/System/iOSSupport/usr/lib/swift/libswiftUIKit.dylib` contra o libswiftCore/libswiftFoundation reais (dois níveis;
  `llvm-objdump-21 --macho --bind --lazy-bind` dá 0 `_swift_*` em busca plana).
- `tools/test-uikit-swift.sh` liga `userland/tests-swiftobjc/uikit/main.swift` como binário da Apple (dylibs) e roda no
  `build/machotest` com `build/swift/objc/dylib` como raiz: **uikit 28/28**.
- Os 278 `$s5UIKit…` de `sys_zerados.c` saíram: o `libswiftUIKit.dylib` exporta todos com o mesmo nome.

## Linux, Ubuntu 26.04 e zig 0.17.1 (15 dez. 2026)

- `tools/test-catalyst.sh` não compilava mais o `main.m`: com ARC, o clang recusa mensagem a `id` cujo seletor nenhum
  `@interface` visível declara (abas, split, `userInterfaceIdiom`, `addGestureRecognizer:`). O `UIKitMOS.h` declara
  agora `-[UIDevice userInterfaceIdiom]` e `UIView (MOSGestures)`; o teste declara os seletores de `UITabBarController`/
  `UISplitViewController` numa categoria própria.
- O teste do `UIHoverGestureRecognizer` passava o alvo sem referência forte (o reconhecedor não retém o alvo, como no
  UIKit): com ARC o alvo era liberado e o ponteiro caía em `cx_lookup` com memória já liberada. Agora o alvo fica numa
  variável local.
- `transitionWithView:` com crossfade montava a imagem intermediária como ARGB, mas o snapshot vem do contexto do
  `UIGraphics` (RGBA premultiplicado): o vermelho do início saía azul (o meio, 128/128, não mostrava). A imagem nova
  leva o `CGImageGetBitmapInfo` do snapshot.
- O teste do alfa dos ancestrais esperava pixel não premultiplicado; o contexto é premultiplicado, como no UIKit. A
  verificação agora é R ≈ A ≈ 128.
- Medido no host (machotest + `build/libSystem.mos` do build de 15 dez.): **catalyst 61/61**, script sai 0. Depois do
  placar o processo ainda cai no laço com SIGSEGV em `cx_lookup` (objeto cujo isa é texto de um caminho:
  memória reaproveitada), o mesmo sintoma já anotado em `docs/testes-linux.md`. Não isolado.

## Popover (15 dez. 2026)

- `UIKitModal.m`: `UIPopoverPresentationController` (subclasse de `UIPresentationController`). Como no UIKit,
  `popoverPresentationController` só devolve o controlador quando `modalPresentationStyle == UIModalPresentationPopover`
  (7); `presentationController` devolve o mesmo objeto. Guarda `sourceView`, `sourceRect` (sem ele, os bounds da
  `sourceView`), `barButtonItem`/`sourceItem` (âncora pela `customView`), `permittedArrowDirections`, `passthroughViews`,
  `backgroundColor`, `popoverLayoutMargins`, `canOverlapSourceViewRect` e o delegate.
- Ao apresentar: `prepareForPopoverPresentation:`, a view vai para o primeiro lado permitido que couber (embaixo, em
  cima, à direita, à esquerda; senão o de mais espaço), a 8 pt da âncora, centrada nela e presa a 8 pt das bordas da
  janela; `arrowDirection` diz o lado. O tamanho é o `preferredContentSize` (padrão 320×320). A janela não escurece.
- Toque fora fecha: respeita `isModalInPresentation`, `presentationControllerShouldDismiss:` e
  `popoverPresentationControllerShouldDismissPopover:`; depois `presentationControllerWillDismiss:`/`DidDismiss:` e
  `popoverPresentationControllerDidDismissPopover:`. Toque dentro do popover não fecha.
- `preferredContentSize` do `UIViewController` passou a guardar o valor (antes devolvia sempre zero; a folha modal
  também o usa).
- Sem seta desenhada nem animação. `passthroughViews` é guardado, mas o toque fora nessas views ainda fecha o popover.
- Medido no host (machotest): **catalyst 67/67** (6 casos novos de popover).

## UITextView (15 dez. 2026)

- `UIKitText.m` (novo; a classe saiu da lista vazia do `UIKitClasses.m`): `UITextView : UIScrollView` com texto de
  várias linhas. Quebra por palavra na largura menos o `textContainerInset` (padrão 8/0/8/0), `"\n"` abre linha,
  `contentSize` acompanha o texto, `sizeThatFits:` dá a altura para a largura, `scrollRangeToVisible:`.
- Edição: toque o torna primeiro respondedor (se `editable`); o teclado (`insertText:`/`deleteBackward`) troca a
  `selectedRange`; Return insere `"\n"`; depois de cada mudança rola até o cursor. Delegate:
  `textViewShouldBeginEditing:`, `textViewDidBeginEditing:`, `textView:shouldChangeTextInRange:replacementText:`,
  `textViewDidChangeSelection:`, `textViewDidChange:`, `textViewShouldEndEditing:`, `textViewDidEndEditing:`, e as três
  notificações `UITextViewTextDid…`. `setText:` não chama o delegate (como no UIKit).
- Desenho: só as linhas visíveis e o cursor na cor de destaque. A medida é a mesma aproximação do `UILabel`
  (0,55 do corpo por caractere). Fora: texto com atributos (o `attributedText` vira texto simples), seleção desenhada,
  clique posicionando o cursor, `textStorage`/`layoutManager` (nil).
- Medido no host (machotest): **catalyst 73/73** (6 casos novos).

## UIDocumentPickerViewController (15 dez. 2026)

- `UIKitDocumentPicker.m` (novo; a classe saiu da lista vazia do `UIKitClasses.m`). Como no Catalyst, apresentar o
  seletor abre o painel de arquivos do Mac: o `presentViewController:` chama `-_mosPresentFrom:`, que monta um
  `NSOpenPanel` do libSystem (`appkit_panel.c`) e o abre com `beginWithCompletionHandler:`; nada entra na janela UIKit.
- Abrir: `initForOpeningContentTypes:(asCopy:)` (UTType → `allowedContentTypes`) e `initWithDocumentTypes:inMode:`
  (UTI → `allowedFileTypes`), `allowsMultipleSelection`, `directoryURL`. Com `asCopy`/modo Import, cada arquivo é
  copiado para uma pasta nova no `NSTemporaryDirectory()`.
- Exportar/mover: `initForExportingURLs:(asCopy:)`, `initWithURL(s):inMode:`; o painel escolhe a pasta (só pastas,
  "Nova pasta" ligada) e os arquivos são copiados ou movidos para lá.
- Delegate: `documentPicker:didPickDocumentsAtURLs:` (ou o antigo `didPickDocumentAtURL:`, um por URL) e
  `documentPickerWasCancelled:`; o seletor sai da pilha de apresentação antes do delegate.
- Medido no host (machotest): **catalyst 78/78** (5 casos: painel configurado, pilha de apresentação, escolha,
  cancelar, exportar com cópia em disco). O painel aberto de verdade (clique no OK) não foi exercitado: no machotest
  ele só roda no laço depois do placar. Não medido na VM.

## Menus de contexto (15 dez. 2026)

- `UIKitContextMenu.m` (novo; as duas classes saíram da lista vazia do `UIKitClasses.m`): `UIContextMenuConfiguration`
  (`configurationWithIdentifier:previewProvider:actionProvider:`) e `UIContextMenuInteraction` (`initWithDelegate:`,
  `view`, `locationInView:`, `dismissMenu`). `-[UIView addInteraction:]`/`removeInteraction:`/`interactions` passaram a
  guardar as interações (antes não guardavam nada) e chamam `willMoveToView:`/`didMoveToView:` de qualquer `UIInteraction`.
- Clique secundário (`rightMouseDown:` da NSView hospedeira): sobe do `hitTest:` até a primeira view com a interação,
  pede a configuração ao delegate no ponto da view, roda o `actionProvider` e mostra o `UIMenu` como `NSMenu`
  (`popUpContextMenu:withEvent:forView:` do libSystem). `UIMenu` filho vira submenu ou, com `DisplayInline`, seção
  entre separadores; `UIAction` desligada fica cinza, escondida não entra, `state` vira marca. Escolher uma `UIAction`
  chama o handler (com a view como `sender`); um `UICommand` manda a ação pela cadeia de resposta a partir da view.
  Avisos `willDisplayMenuForConfiguration:` e `willEndForConfiguration:`. Sem interação no caminho, continua um toque.
- `UIKitMenus.m`: `+[UICommand commandWithTitle:image:action:propertyList:(alternates:)]`, os construtores ObjC do SDK
  (faltavam: a mensagem caía no vazio).
- Medido no host (machotest): **catalyst 83/83** (5 casos novos, montando o `NSMenu` sem abrir o menu na tela). Fora:
  prévia (`previewProvider`), menus de contexto de `UITableView`/`UICollectionView` pelo delegate, e o menu aberto na
  VM.
