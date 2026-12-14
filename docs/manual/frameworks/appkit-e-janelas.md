# AppKit e janelas

Em 14 dez. 2026, a [suíte SwiftUI no mOS x86_64](../../frente-swiftui-uikit.md#estado) passou a chamar
`-[NSColor colorUsingColorSpaceName:]` diretamente. O AppKit mantém os componentes em RGB calibrado ou de
dispositivo e calcula um cinza aproximado para os espaços de branco calibrado ou de dispositivo. Preserva o
alfa e devolve `nil` para nomes desconhecidos. Esse caminho não faz gerenciamento de perfis ICC.

Este arquivo descreve o AppKit do mOS: como um app Cocoa sobe (`NSApplication`, run loop), como uma `NSWindow` vira
pixels na tela e como o mouse e o teclado voltam ao app como `NSEvent`. Também cobre menus, `NSStatusItem`, Dock,
nib, `Assets.car`, tabelas, barra de ferramentas, aparência clara e escura, cursor, `NSColorSpace` e a parte de
acessibilidade que fica no AppKit.

Assuntos que ficam em outros arquivos:

- carregador Mach-O, libSystem e runtime Objective-C: [../compatibilidade/README.md](../compatibilidade/README.md);
- o window server e o compositor do kernel: [../interface/window-server.md](../interface/window-server.md) e
  [../interface/compositor.md](../interface/compositor.md);
- barra de menus, Dock e `SYS_DESKTOP` do lado do desktop:
  [../interface/desktop-dock-e-menus.md](../interface/desktop-dock-e-menus.md);
- CoreGraphics, CoreText, ImageIO e CoreAnimation: [graficos-coregraphics-coretext.md](graficos-coregraphics-coretext.md);
- acessibilidade vista de fora e controle por agentes: [computer-use.md](computer-use.md);
- WebKit, Metal/OpenGL, Foundation, SwiftUI/UIKit: [webkit.md](webkit.md), [metal-e-opengl.md](metal-e-opengl.md),
  [foundation.md](foundation.md), [swiftui-e-uikit.md](swiftui-e-uikit.md);
- quais apps de terceiros chegam a quê: [estado-dos-apps.md](estado-dos-apps.md).

O mOS não contém código, ícones, fontes nem imagens da Apple. O AppKit daqui foi escrito do zero a partir do
comportamento público da API. "Mac" e "macOS" são marcas da Apple.

## Como ler as tabelas

- **implementado**: o código existe; o arquivo está citado.
- **testado (host)**: um teste de host em C passou. Salvo indicação, os placares abaixo foram rodados em
  **2026-12-13**, num host macOS arm64 (Apple clang 21), no commit `fed955d2`, com o comando que está no topo de cada
  arquivo de teste. Esses testes **não** estão no [tools/build.sh](../../../tools/build.sh): rodam à mão.
- **testado (QEMU)**: há registro de execução dentro do mOS na VM, com fonte.
- **stub**: a API responde, mas não faz o trabalho. A tabela diz o que ela devolve.
- **não testado**: implementado sem teste de host nem registro na VM.

## 1. Onde está o código

O AppKit é parte do libSystem do mOS, que é um ELF freestanding em [userland/libsystem](../../../userland/libsystem).
As classes são registradas no runtime ObjC do próprio libSystem. Em 2026-12-13 eram 57 arquivos `appkit*.c` com
36.500 linhas, mais 4 `.inc`. O maior é [appkit.c](../../../userland/libsystem/appkit.c), com 7.315 linhas.

| Arquivo | Conteúdo |
|---|---|
| [appkit.c](../../../userland/libsystem/appkit.c) | `NSApplication`, `NSWindow`, `NSView`, laço de eventos, lote de desenho, `NSGraphicsContext` da janela, `NSImage`, `NSScreen`, menus da barra |
| [appkit_evq_core.c](../../../userland/libsystem/appkit_evq_core.c) | fila de eventos de `nextEventMatchingMask:` |
| [appkit_nib.inc](../../../userland/libsystem/appkit_nib.inc), [nibarchive.c](../../../userland/libsystem/nibarchive.c) | carga de nib e storyboard compilados |
| [car_core.c](../../../userland/libsystem/car_core.c), [appkit_catalog.c](../../../userland/libsystem/appkit_catalog.c) | leitura do `Assets.car` |
| [appkit_menupop.c](../../../userland/libsystem/appkit_menupop.c), [appkit_menupop_core.c](../../../userland/libsystem/appkit_menupop_core.c) | menus flutuantes e de contexto |
| [appkit_status.c](../../../userland/libsystem/appkit_status.c), [appkit_extra.c](../../../userland/libsystem/appkit_extra.c) | `NSStatusBar`, `NSStatusItem` |
| [appkit_docktile.c](../../../userland/libsystem/appkit_docktile.c), [appkit_app_more.c](../../../userland/libsystem/appkit_app_more.c) | `NSDockTile`, atenção e ícone no Dock |
| [appkit_table.c](../../../userland/libsystem/appkit_table.c), [appkit_table2.inc](../../../userland/libsystem/appkit_table2.inc), [appkit_postico.c](../../../userland/libsystem/appkit_postico.c) | `NSTableView`, `NSOutlineView`, `NSSplitView` |
| [appkit_toolbar.c](../../../userland/libsystem/appkit_toolbar.c), [appkit_toolbar_core.c](../../../userland/libsystem/appkit_toolbar_core.c) | `NSToolbar` |
| [appkit_appearance.c](../../../userland/libsystem/appkit_appearance.c), [appearance_core.c](../../../userland/libsystem/appearance_core.c) | `NSAppearance`, cores do sistema |
| [appkit_cursor.c](../../../userland/libsystem/appkit_cursor.c), [cursor_core.c](../../../userland/libsystem/cursor_core.c) | `NSCursor` |
| [cgdisplay.c](../../../userland/libsystem/cgdisplay.c) | `NSColorSpace`, `CGDisplay*`, dados da tela |
| [appkit_offscreen.c](../../../userland/libsystem/appkit_offscreen.c), [appkit_gcreplay.c](../../../userland/libsystem/appkit_gcreplay.c) | desenho fora da janela (`lockFocus`, `cacheDisplayInRect:`, PDF) |
| [appkit_ax.c](../../../userland/libsystem/appkit_ax.c) | `AXUIElement` do próprio processo |
| [userland/frameworks/AppKit](../../../userland/frameworks/AppKit) | overlay Swift (`AppKit.swift` e afins) |

Os testes de host ficam em [userland/tests-appkit](../../../userland/tests-appkit) (39 arquivos em 2026-12-13).

## 2. O app sobe: `NSApplicationMain` e o run loop

`NSApplicationMain` cria o `NSApp`, carrega a interface principal (`NSMainNibFile` ou `NSMainStoryboardFile` do
`Info.plist`, ver seção 7) e chama `-run`. O `-run` é `ap_run` em [appkit.c](../../../userland/libsystem/appkit.c)
(linha 4334). Cada volta faz:

1. `pump()` (linha 4064):
   - `sync_menus()` manda os menus ao window server se mudaram;
   - entrega os `NSEvent` de `postEvent:atStart:` e os que um laço de rastreio deixou na fila `g_pend`;
   - lê todos os eventos do kernel com `GUI_POLL` e os despacha;
   - roda os timers (`cx_run_timers`) e verifica `CALayerHost` de outro processo (`cx_ca_poll`);
   - redesenha as janelas sujas (`render_due`, seção 3).
2. `CFRunLoopRunInMode(0, 0, 1)`: fontes e timers do CF e a fila principal do GCD.
3. Dorme até 16 ms (`SYS_SLEEP`) se não houve evento.

Diferenças em relação ao macOS, todas no código de `ap_run`:

- Quando a última janela visível fecha, o app **termina**, a menos que o delegate responda `NO` a
  `applicationShouldTerminateAfterLastWindowClosed:`. No macOS o padrão é não terminar. O comentário do código diz
  por quê: no mOS um app sem janela fica inacessível.
- Se o app nunca abriu janela, não tem delegate nem timers, ele sai com código 1 e escreve no stderr
  `AppKit[mOS]: o app não abriu janelas (interfaces em .nib/.storyboard ainda não são suportadas)`. A frase está
  desatualizada (ver Divergências).

Laços modais (`runModalForWindow:`, sheets, menus flutuantes) usam o mesmo `pump()`. `nextEventMatchingMask:
untilDate:inMode:dequeue:` (`ap_next_event`, linha 4193) lê do kernel e guarda em `g_pend` o que não casa com a
máscara. Assim um laço de rastreio do app (arrastar, `trackMouse:`) não perde eventos. A fila tem teste próprio:
`evq_host.c` 12/12.

## 3. Da `NSWindow` à tela

### O caminho

O mOS **não** compartilha memória de janela entre o app e o window server. O app monta um lote de comandos
vetoriais e o copia para o kernel com uma chamada de sistema. O kernel rasteriza o lote numa superfície que é dele.

```mermaid
flowchart TD
    A["drawRect: de cada NSView<br/>(appkit.c draw_view_tree)"] --> B["lote de comandos GC_*<br/>(put / flush_to, até 512 KiB por lote)"]
    L["CALayer com conteúdo<br/>(quartzcore.c achata em ARGB)"] --> B
    B -->|"int 0x80: GUI_DRAW<br/>cópia por uvm_copy_in"| C["kernel/compat/guisys.c<br/>run_cmds rasteriza com gfx_*"]
    C --> D["superfície back do gwin_t"]
    D -->|"GUI_PRESENT"| E["superfície shown<br/>+ wm_invalidate"]
    E --> F["window server kernel/ui/wm.c<br/>proxy_paint copia shown para a janela"]
    F --> G["wm_compose: fundo, sombras,<br/>vidro, janelas, cursor"]
    G --> H["fb_flush: framebuffer UEFI<br/>ou virtio-gpu"]
```

Passo a passo, com os arquivos:

1. **Quando redesenhar.** `setNeedsDisplay:` marca a view. `render_due` ([appkit.c](../../../userland/libsystem/appkit.c),
   linha 4045) passa pelas janelas visíveis com algo sujo e chama `render_window`. O teto é de **25 quadros por segundo
   por janela** (`now - s->last_render < 0.04`). O comentário explica que, sem o teto, a thread principal do VS Code
   ficava só redesenhando.
2. **O quadro inteiro.** `render_window` (linha 2432) refaz o layout (autoresizing e Auto Layout), emite `GC_CLEAR`
   com a cor de fundo e percorre **toda** a árvore de views (`draw_view_tree`), depois a barra de ferramentas. Não há
   retângulo sujo: cada `drawRect:` recebe os `bounds` inteiros da view.
3. **O lote.** Cada chamada de desenho vira um comando no buffer local (`put`). `flush_to` (linha 315) envia o buffer com
   `GUI_DRAW`, em pedaços de até `GUI_MAX_BATCH` (512 KiB). Os comandos estão em
   [kernel/include/compat_gui.h](../../../kernel/include/compat_gui.h): `GC_CLEAR`, `GC_FILL`, `GC_RRECT`,
   `GC_RRECT_STROKE`, `GC_LINE`, `GC_POLY`, `GC_POLYLINE`, `GC_TEXT`, `GC_CLIP`, `GC_UNCLIP`, `GC_GRAD`, `GC_IMAGE`
   (ARGB), `GC_COMP_FILL` e `GC_COMP_IMAGE` (com modo de composição `NSCompositingOperation`,
   [kernel/include/composite.h](../../../kernel/include/composite.h)).
4. **O kernel rasteriza.** [kernel/compat/guisys.c](../../../kernel/compat/guisys.c) executa o lote na superfície `back`
   da janela com as primitivas de [kernel/gfx/gfx.c](../../../kernel/gfx/gfx.c). Texto (`GC_TEXT`) é desenhado pelo
   kernel com a fonte Inter embutida ([kernel/gfx/font.c](../../../kernel/gfx/font.c)). O app mede antes com
   `GUI_MEASURE`.
5. **Publicar.** `GUI_PRESENT` copia `back` para `shown` e marca a janela suja no window server
   (`guisys.c`, linha 895).
6. **Compor.** O `paint` da janela substituta (`proxy_paint`) copia `shown`. `wm_compose`
   ([kernel/ui/wm.c](../../../kernel/ui/wm.c)) monta os retângulos sujos da tela. `fb_flush` copia para o framebuffer
   ou entrega ao virtio-gpu. Os detalhes estão em [../interface/compositor.md](../interface/compositor.md).

Tudo isso roda na CPU. O comentário de `gfx.c` diz: "O mOS não tem driver de GPU: a 'GPU' é o conjunto de núcleos da
CPU". O kernel divide as linhas entre os núcleos (`par_for`) e usa SSE2.

### Limites do caminho

| Limite | Valor | Fonte |
|---|---|---|
| Janelas de apps do macOS ao mesmo tempo (todos os processos) | 64 (`MAX_GWIN`) | `guisys.c`, linha 18 |
| Tamanho de um lote `GUI_DRAW` | 512 KiB (`GUI_MAX_BATCH`) | `compat_gui.h` |
| Fila de eventos | 256 por **processo** (`QLEN` em `gapp_t`); fila cheia descarta o evento novo | `guisys.c`, linhas 19–58 |
| Quadros por janela | até 25/s | `appkit.c` `render_due` |
| Escala | `backingScaleFactor` = 1.0 sempre | `appkit.c`, linha 5726 |
| Tela | uma tela lógica, id 1, 60 Hz, 96 dpi, sRGB | [cgdisplay.c](../../../userland/libsystem/cgdisplay.c) |

As chamadas de sistema GUI (64 a 79) são roteadas por [kernel/proc/process.c](../../../kernel/proc/process.c) para
`compat_gui_syscall`. Elas rodam com o desktop parado: o kernel atende uma de cada vez.

### O `CGContext` da janela

Dentro de `drawRect:`, `[[NSGraphicsContext currentContext] CGContext]` devolve o próprio `NSGraphicsContext` da
janela (`gc_cg`, linha 822). As funções CG que o AppKit reimplementa para ele viram comandos do lote:

- caminhos (`MoveTo`, `AddLine`, `AddCurve`, `AddRect`, `AddEllipse`), `FillPath`, `StrokePath`, `DrawPath`;
- `FillRect`, `StrokeRect`, `ClearRect`, elipses;
- cor RGB, cinza e `CGColor`, alfa global, largura de linha;
- `SaveGState`/`RestoreGState` e recorte pela caixa do caminho.

Funções que no código exigem um `CGBitmapContext` (`as_kind(c, CGK_BM)` em
[coregraphics.c](../../../userland/libsystem/coregraphics.c)) **não desenham nada** no contexto da janela:

| Chamada no contexto da janela | Efeito |
|---|---|
| `CGContextDrawImage` | nenhum (`coregraphics.c`, linha 1364) |
| `CGContextTranslateCTM`, `CGContextScaleCTM` | nenhum (linhas 1141–1142) |
| `CGContextDrawLinearGradient`, `CGContextDrawRadialGradient` | nenhum ([coregraphics_bm.inc](../../../userland/libsystem/coregraphics_bm.inc), linhas 695–696) |
| `CTFontDrawGlyphs`, `CTLineDraw` | nenhum (só pintam em bitmap ou PDF, ver [graficos-coregraphics-coretext.md](graficos-coregraphics-coretext.md)) |

Para essas operações o caminho que funciona é o do AppKit: `-[NSImage drawInRect:...]` (vira `GC_IMAGE`),
`NSGradient` (`GC_GRAD`), `NSBezierPath` (`GC_POLY`), `-[NSString drawAtPoint:withAttributes:]` (`GC_TEXT`).
Outra opção é desenhar num `CGBitmapContext` e passar a imagem para a janela.

### Camadas (`CALayer`)

Uma view com camada é desenhada assim: [quartzcore.c](../../../userland/libsystem/quartzcore.c) achata a árvore de
`CALayer` num buffer ARGB e o manda como `GC_IMAGE` em faixas, pelo gancho `cx_layer_draw_hook` de `appkit.c`
(linha 332). `drawInContext:` e `drawLayer:inContext:` (com delegate que não é a view hospedeira) recebem um
`CGBitmapContext` sobre um `IOSurface`. Nesse contexto, imagem, gradiente, CTM e texto funcionam. O `drawRect:` da
própria view continua indo pelo lote. Detalhes em
[graficos-coregraphics-coretext.md](graficos-coregraphics-coretext.md).

### Fora da janela

`lockFocus`/`unlockFocus`, `cacheDisplayInRect:toBitmapImageRep:`, `dataWithPDFInsideRect:`,
`+[NSImage imageWithSize:flipped:drawingHandler:]` e `+[NSGraphicsContext graphicsContextWithCGContext:flipped:]`
gravam o mesmo lote ([appkit_offscreen.c](../../../userland/libsystem/appkit_offscreen.c)) e o reproduzem num `CGContext`
de bitmap ou PDF ([appkit_gcreplay.c](../../../userland/libsystem/appkit_gcreplay.c)). Teste: `gcreplay_host.c` 15/15.

## 4. Do mouse e do teclado ao `NSEvent`

```mermaid
flowchart TD
    A["PS/2, USB HID ou virtio-input"] --> B["kernel/ui/wm.c<br/>deliver_mouse / foco do teclado"]
    B --> C["janela substituta do app<br/>(proxy em guisys.c)"]
    C -->|"push: gui_event_t<br/>GEV_MOUSE_DOWN, GEV_KEY_DOWN..."| D["fila do processo<br/>256 eventos"]
    D -->|"GUI_POLL (não bloqueia)"| E["appkit.c pump / deliver"]
    E --> F["NSEvent"]
    F --> G{"o app sobrescreveu<br/>sendEvent:?"}
    G -->|sim| H["sendEvent: do app"]
    G -->|não| I["dispatch: hit-test<br/>ou janela-chave"]
    H --> I
    I --> J["mouseDown:, keyDown:,<br/>scrollWheel:, flagsChanged:..."]
```

O kernel transforma o estado do mouse sobre a janela em eventos (`proxy_paint` em
[guisys.c](../../../kernel/compat/guisys.c)). Uma tecla de modificador vira `GEV_FLAGS` (`push_key`). O formato é
`gui_event_t` em [compat_gui.h](../../../kernel/include/compat_gui.h): tipo, janela, `x`/`y`, botões, cliques, tecla,
modificadores, novo tamanho e até 8 bytes de texto UTF-8.

| Evento do kernel (`GEV_*`) | O que o AppKit faz |
|---|---|
| `MOUSE_DOWN`, `MOUSE_UP`, `MOUSE_MOVE` | hit-test (`win_hit_root`) e `mouseDown:`/`mouseUp:`/`mouseDragged:`/`mouseMoved:`; `mouseEntered:`/`mouseExited:` das tracking areas; gesture recognizers; ⌃clique abre o menu de contexto |
| `RIGHT_DOWN` | `rightMouseDown:` e menu de contexto (`menuForEvent:`) |
| `SCROLL` | `scrollWheel:` |
| `KEY_DOWN`, `KEY_UP` | `keyDown:`/`keyUp:` na janela-chave, com repetição depois de 0,75 s; atalhos de menu; ⌘Q e ⌘W; Return aciona o botão padrão |
| `FLAGS` | `flagsChanged:` ao first responder |
| `RESIZE`, `FOCUS`, `CLOSE`, `QUIT` | novo quadro, janela-chave, `performClose:`, `terminate:` |
| `MENU`, `STATUS` | ação do item de menu escolhido na barra; clique num status item |
| `DRAG_*` | arrastar e soltar entre apps |
| `INPUT_SOURCE` | troca da fonte de entrada (⌃Espaço) |

O código está em `deliver` (linha 4121) e `dispatch` (linha 3831) de
[appkit.c](../../../userland/libsystem/appkit.c). Um sheet aberto bloqueia o mouse na janela mãe. O app que
sobrescreve `-[NSApplication sendEvent:]` recebe o `NSEvent` antes do despacho.

## 5. Menus e barra de menus

A barra de menus é desenhada pelo desktop do mOS, não pelo app. `sync_menus` ([appkit.c](../../../userland/libsystem/appkit.c),
linha 4709) serializa o `mainMenu` e o envia com `GUI_SET_MENU` (até 64 KiB). O formato tem título por menu e, por
item, ação, flags (desabilitado, marcado), rótulo e atalho. O primeiro menu (o do app) não vai: o mOS desenha o dele.
A validação (`validateMenuItem:`) roda a cada 0,4 s. A escolha volta como `GEV_MENU` com o id da ação. As ações
especiais da barra são `GUI_MENU_ABOUT`, `GUI_MENU_PREFS` e `GUI_MENU_HIDE`.

Menus flutuantes (`popUpMenuPositioningItem:`, `popUpContextMenu:withEvent:forView:`, menu de contexto) são do app:
um `NSPanel` sem moldura num laço modal, com submenus em cascata, teclado e delegate
([appkit_menupop.c](../../../userland/libsystem/appkit_menupop.c)). Limite declarado no arquivo: clicar no menu-pai
com um submenu aberto fecha a cascata inteira.

## 6. `NSStatusItem`, Dock e `NSDockTile`

| Recurso | Caminho | Arquivo |
|---|---|---|
| `NSStatusBar`/`NSStatusItem` | o app publica título, imagem e menu com `GUI_DEVICE`/`DEV_STATUS` (`SB_SET`, `SB_REMOVE`); a faixa de status do desktop desenha; o clique volta como `GEV_STATUS`; o menu do item abre no window server e a escolha volta como `GEV_MENU` | [appkit_status.c](../../../userland/libsystem/appkit_status.c) (modelo, até 32 itens), [appkit_extra.c](../../../userland/libsystem/appkit_extra.c), [kernel/ui/statusdock.c](../../../kernel/ui/statusdock.c) |
| Apps só de barra (`LSUIElement`), popover do item | modelo no AppKit | `appkit_status.c` |
| Selo do ícone (`setBadgeLabel:`) | `SYS_DESKTOP` (63), `MOS_DESK_BADGE` | [appkit_docktile.c](../../../userland/libsystem/appkit_docktile.c) |
| `requestUserAttention:`, `setApplicationIconImage:` | `DEV_DOCK` com `DK_ATTENTION` e `DK_ICON` (até 256×256) | [appkit_app_more.c](../../../userland/libsystem/appkit_app_more.c) |
| Visibilidade, ocultação automática e ampliação do Dock (`CoreDock*`) | `DEV_DOCK` (`DK_VISIBLE`, `DK_AUTOHIDE`, `DK_MAGNIFY`) | [appkit_carbon2.c](../../../userland/libsystem/appkit_carbon2.c) |
| `NSDockTile.contentView` | **stub parcial**: a view fica guardada no tile, mas o kernel não a desenha no ícone (comentário "K19" no arquivo) | `appkit_docktile.c` |
| Plug-in `NSDockTilePlugIn` | carregado do bundle | `appkit_docktile.c` |

## 7. Nib, xib e storyboard

[appkit_nib.inc](../../../userland/libsystem/appkit_nib.inc) carrega interfaces **compiladas** no formato NIBArchive
(o parser é [nibarchive.c](../../../userland/libsystem/nibarchive.c)):

- arquivos `.nib` soltos e pastas `.nib` (`keyedobjects.nib` e as variantes `-110000` e `-101300`);
- storyboards compilados `.storyboardc` (o `Info.plist` e um nib por cena);
- `-[NSNib initWithNibData:bundle:]` e nibs embutidos em outro nib (`NSNibFileData`), como os protótipos de células
  de tabela (`NSTableViewArchivedReusableViewsKey`).

A carga faz `alloc` mais `initWithCoder:` com um decodificador próprio (`_CXNibCoder`). Depois liga outlets e ações,
chama `awakeFromNib` e mostra as janelas marcadas como visíveis.

Não suportado: `.xib` em texto (XML de projeto, que não vai no app final) e nib em outro formato que não NIBArchive. O
erro é "só o formato NIBArchive é suportado". Para inspecionar um nib no host existe
[tools/nibdump.c](../../../tools/nibdump.c).

## 8. `Assets.car` e `+[NSImage imageNamed:]`

[car_core.c](../../../userland/libsystem/car_core.c) lê o catálogo compilado: árvore BOM, `FACETKEYS`, `RENDITIONS`,
`KEYFORMAT`, cabeçalho CSI, imagens `MLEC`/`KCBC`, dados `RAWD`, `RLOC`, `KNLI` e `ZZZZPackedAsset`, nos formatos
deepmap2 e deepmap antigo. A descompressão usa `compression_decode_buffer` do libcompression do mOS
([userland/frameworks/libcompression/compression.c](../../../userland/frameworks/libcompression/compression.c)), com
zlib e LZFSE. LZBITMAP não é suportado e devolve 0 bytes.

[appkit_catalog.c](../../../userland/libsystem/appkit_catalog.c) responde `imageNamed:`, `imageForResource:`,
`colorNamed:` e o ícone por `CFBundleIconName`. Escolhe a variante escura conforme a aparência e a escala 2×.

`+[NSImage imageNamed:]` procura nesta ordem: imagens do sistema, recursos do bundle (sem extensão, `.png`,
`@2x.png`, `.jpg`, `.jpeg`, `.gif`, `.bmp`, `.tiff`, `.tif`, `.icns`, `.pdf`) e depois o catálogo. O resultado fica em
cache por nome (um `NSMutableDictionary`). O commit `657e3b07` (22 nov. 2026) adicionou esse cache. Segundo a
mensagem do commit, o Postico decodificava o `Assets.car` a cada `drawRect:` e a janela nunca terminava de pintar.

A decodificação de imagem do AppKit (`decode_into`) usa `.icns` próprio
([appkit_icons.c](../../../userland/libsystem/appkit_icons.c)). Para os outros formatos chama `GUI_DECODE_IMAGE`: o
kernel decodifica com o motor web ([kernel/web/image.c](../../../kernel/web/image.c), PNG, JPEG, GIF, BMP, PPM, WebP,
SVG) e despremultiplica. `-[NSImage initWithData:]` com PDF ou EPS desenha a primeira página via CGPDF
([appkit_more.c](../../../userland/libsystem/appkit_more.c)).

## 9. Tabelas, barra de ferramentas e controles

- `NSTableView` e `NSOutlineView` ([appkit_table.c](../../../userland/libsystem/appkit_table.c),
  [appkit_table2.inc](../../../userland/libsystem/appkit_table2.inc)): fonte de dados e delegate, views por célula e o
  modo antigo baseado em `NSCell`, seleção múltipla, teclado, altura por linha, ordenação, reordenar colunas e
  arrastar linhas.
- `NSToolbar` ([appkit_toolbar.c](../../../userland/libsystem/appkit_toolbar.c)): itens que são views, validação
  junto com os menus e desenho por cima do conteúdo em `render_window`.
- `NSSplitView` e adaptadores de `NSOutlineView`: [appkit_postico.c](../../../userland/libsystem/appkit_postico.c).

## 10. Aparência clara e escura

O tema do sistema vem do kernel por `GUI_DEVICE`/`DEV_THEME`: o bit 0 indica escuro, e o valor traz a cor de destaque
em RGB. [appkit_appearance.c](../../../userland/libsystem/appkit_appearance.c) e
[appearance_core.c](../../../userland/libsystem/appearance_core.c) implementam `NSAppearance` (os oito nomes: Aqua,
DarkAqua, VibrantLight, VibrantDark e as quatro variantes de alto contraste), `effectiveAppearance`, as cores do sistema (`labelColor`, `windowBackgroundColor`...),
`viewDidChangeEffectiveAppearance` e as notificações de troca.

## 11. Cursor

`NSCursor` ([appkit_cursor.c](../../../userland/libsystem/appkit_cursor.c),
[cursor_core.c](../../../userland/libsystem/cursor_core.c)) usa as 22 formas do window server (`GUI_CURSOR_*`) por
`GUI_WIN_FOCUS`/`FOCUS_CURSOR`. As formas que o window server não tem (proibido, atalho, menu de contexto, sumir e
I-beam vertical) são desenhadas pelo AppKit em 32×32 e enviadas como imagem (`FOCUS_CURSOR_IMAGE`).
`initWithImage:hotSpot:` reduz a imagem a 32×32, o limite do kernel. Cursor rects (`addCursorRect:cursor:`) estão implementados. Não há
`cursorUpdate:` em nenhum `appkit*.c` (verificado em 2026-12-13).

## 12. `NSColorSpace`

Em [cgdisplay.c](../../../userland/libsystem/cgdisplay.c). Doze espaços nomeados (sRGB, sRGB estendido, RGB genérico,
RGB do dispositivo, Display P3, Adobe RGB, tons de cinza e CMYK em variantes) envolvem um `CGColorSpace`.
`initWithCGColorSpace:`, `initWithICCProfileData:` e `ICCProfileData` funcionam. A conversão de cor é do ColorSync do
mOS (ver [graficos-coregraphics-coretext.md](graficos-coregraphics-coretext.md)). A tela informa sRGB. A função C
`NSColorSpaceFromDepth` devolve sempre `"NSCalibratedRGBColorSpace"`
([appkit_cfuncs.c](../../../userland/libsystem/appkit_cfuncs.c)).

## 13. Acessibilidade do lado do AppKit

[appkit_ax.c](../../../userland/libsystem/appkit_ax.c) expõe a árvore de views do próprio processo como
`AXUIElement`. Pedidos de outro processo passam pelo TCC (`kTCCServiceAccessibility`). Sem permissão a resposta é
`-25211` (`kAXErrorAPIDisabled`). Com permissão, a chamada vai ao processo dono por XPC (`cx_xpc_peer_call`), e um
elemento que não existe mais devolve `-25204`. O uso por agentes e a visão de fora estão em
[computer-use.md](computer-use.md).

## 14. O que está testado

### Testes de host (rodados em 2026-12-13, host macOS arm64, commit `fed955d2`)

Fonte: [userland/tests-appkit](../../../userland/tests-appkit), comando no topo de cada arquivo.

| Teste | Placar | Cobre |
|---|---|---|
| `table_host.c` | 89/89 | `NSTableView`/`NSOutlineView` |
| `status_host.c` | 48/48 | modelo de `NSStatusItem`, popover, `LSUIElement` |
| `statusbar_host.c` | 81/81 | faixa de status do kernel ([kernel/ui/statusdock.c](../../../kernel/ui/statusdock.c)) |
| `docktile_host.c` | 37/37 | `NSDockTile` |
| `appearance_host.c` | 17/17 | aparência e cores |
| `cursor_host.c` | 28/28 | `NSCursor` |
| `car_host.c` | 7/7 | `Assets.car` |
| `deepmap2_host.c` | 17/17 | descompressão deepmap2 |
| `gcreplay_host.c` | 15/15 | gravação e reprodução do lote |
| `evq_host.c` | 12/12 | fila de `nextEventMatchingMask:` |
| `toolbar_host.c` | 11/11 | `NSToolbar` |
| `menupop_host.c` | 32/32 | menus flutuantes |
| `controls_host.c` | 38/38 | controles |
| `panel_host.c` | 76/76 | painéis |
| `pasteboard_host.c` | 18/18 | área de transferência |
| `document_host.c` | 32/32 | `NSDocument` |
| `print_host.c` | 17/17 | impressão |
| `more_host.c` | 45/45 | diversos |
| `textfit_host.c` | 21/21 | ajuste de texto |
| `public_host.c` | 14/14 | símbolos públicos |
| `bezier_host.c` | 16/16 | `NSBezierPath` |
| `image_host.c` | 9/9 | `NSImage` |
| `icon_host.c` | 7/7 | ícones |
| `gradient_host.c` | 6/6 | `NSGradient` |
| `tk_host.c` | 10/10 | kit de texto |
| `postico_chrome_host.c` | 4/4 | partes usadas pelo Postico |
| `electron_host.c` | 5/5 | partes usadas pelo Electron |

Esses testes exercitam os núcleos de lógica (`*_core.c`) e partes de classes no host. Eles não passam pelo kernel,
pelo window server nem pelo lote `GUI_DRAW`.

### Dentro do mOS

- O commit `657e3b07` (22 nov. 2026) registra que o **Postico abre** pelo `/usr/bin/open` no boot, com
  `build/apps.img`, em `qemu-mac.sh` TCG (autoteste 443 ok, desktop em 1,35 s). A mesma mensagem registra que ChatGPT
  e VS Code caíam com SIGTRAP, Claude com proteção geral, Setapp com falha de segmentação, e que o WhatsApp ainda não
  chegava à janela. O estado atual dos apps fica em [estado-dos-apps.md](estado-dos-apps.md).
- [docs/appkit-plano.md](../../appkit-plano.md) (16 nov. 2026) diz, sobre a sua lista de recursos: "Nada disto rodou
  ainda na VM".
- [docs/checklist-compat.md](../../checklist-compat.md) (6 nov. 2026) diz que os samples Cocoa abrem janela, sem
  placar nem log citado.

Não há, no repositório, um teste automático na VM que abra uma janela AppKit e confira os pixels.

## 15. Resumo: implementado, stub e não testado

| Área | Estado |
|---|---|
| `NSApplication`, run loop, modais | implementado; fila testada no host (12/12) |
| `NSWindow`/`NSView`, desenho pelo lote | implementado; sem teste de pixels na VM; Postico abre (commit `657e3b07`) |
| Contexto CG da janela | parcial: caminhos, cores e retângulos funcionam; imagem, gradiente, CTM e glifos CG não desenham |
| Retina / 2× | não há: escala 1.0 |
| Barra de menus | implementado (um nível de itens por menu no formato `GUI_SET_MENU`); não testado no host |
| Menus flutuantes | implementado; testado no host (32/32) |
| `NSStatusItem` | implementado; testado no host (48/48 e 81/81) |
| `NSDockTile` | selo, atenção e ícone implementados (37/37); `contentView` no ícone é stub |
| Nib e storyboard compilados | implementado; não há teste de host do carregador no `tools/build.sh` |
| `.xib` em texto | não suportado |
| `Assets.car` | implementado; testado no host (7/7 e 17/17); LZBITMAP não suportado |
| Tabelas e barra de ferramentas | implementado; testado no host (89/89 e 11/11) |
| Aparência | implementado; testado no host (17/17) |
| Cursor | implementado; testado no host (28/28) |
| `NSColorSpace` | implementado; `NSColorSpaceFromDepth` devolve nome fixo |
| Acessibilidade local | implementado; ver [computer-use.md](computer-use.md) para testes |

## Divergências encontradas

1. **Placar das tabelas**: [docs/appkit-plano.md](../../appkit-plano.md) registra `table_host` 70/70; em 2026-12-13 o
   teste tem 89 verificações e passa 89/89.
2. **Mensagem de erro do AppKit × código**: `ap_run` ([appkit.c](../../../userland/libsystem/appkit.c), linha 4354)
   diz "interfaces em .nib/.storyboard ainda não são suportadas", mas
   [appkit_nib.inc](../../../userland/libsystem/appkit_nib.inc) carrega nib e storyboard compilados.
3. **`imageWithSize:flipped:drawingHandler:`**: um comentário de
   [appkit_extra.c](../../../userland/libsystem/appkit_extra.c) diz que a imagem fica "sem desenhar", mas
   [appkit_offscreen.c](../../../userland/libsystem/appkit_offscreen.c) roda o bloco e grava o desenho.
4. **Fila de eventos**: [../interface/window-server.md](../interface/window-server.md) fala em "fila de 256 por
   janela". No código, a fila (`q[QLEN]`) fica em `gapp_t`, ou seja, é **por processo**
   ([guisys.c](../../../kernel/compat/guisys.c), linhas 21–28).
5. **Contexto CG da janela**: nenhum documento antigo diz que `CGContextDrawImage`, CTM, gradientes CG e glifos CT não
   desenham no `CGContext` de um `drawRect:`. O [docs/appkit-plano.md](../../appkit-plano.md) só fala da ordem das
   chamadas CG.
6. **libcompression**: [docs/stubs.md](../../stubs.md) diz que `compression_decode_buffer` devolve 0. O
   [compression.c](../../../userland/frameworks/libcompression/compression.c) atual decodifica zlib, LZ4, LZFSE, LZMA
   e Brotli; só LZBITMAP devolve 0.
7. **`NSImage initWithData:`** usa o decodificador do kernel (PNG, JPEG, GIF, BMP, PPM, WebP, SVG) e não o ImageIO do
   libSystem. Por isso TIFF, ICO e CUR, que o ImageIO lê, não abrem por esse caminho. Os documentos antigos não
   mencionam essa diferença.
8. **Terminar ao fechar a última janela**: o mOS termina por padrão; o macOS não. Está no código e num comentário, mas
   não em [docs/appkit-plano.md](../../appkit-plano.md).
