# Computer use: eventos sintéticos, captura de tela, janelas e acessibilidade

"Computer use" é o conjunto de APIs que um agente usa para ver a tela e agir sobre outros apps: injetar teclado e mouse (Quartz Event Services, `CGEvent*`), capturar pixels (`CGDisplayCreateImage`, `CGWindowListCreateImage`, ScreenCaptureKit), listar janelas (`CGWindowListCopyWindowInfo`) e ler ou acionar a interface de outro processo pela acessibilidade (`AXUIElement*`). No mOS, os consumidores conhecidos são os helpers de três apps: o `CUGrokBotService` do Grok Bot, o `claude-native-binding.node` do Claude Desktop e o `Codex Computer Use.app` do ChatGPT desktop. Nenhum deles foi executado de ponta a ponta no mOS (ver [Testes](#testes)).

Tudo fica em C dentro do libSystem ([userland/libsystem](../../../userland/libsystem)), com o window server do kernel do outro lado da syscall `GUI_DEVICE`. Não há GPU: a captura copia o backbuffer que o compositor desenhou na CPU. O carregador Mach-O, o libSystem como binário e a interface XNU estão em [../compatibilidade/README.md](../compatibilidade/README.md). O TCC em detalhe está em [rede-e-seguranca.md](rede-e-seguranca.md). O AppKit que monta a árvore AX local está em [appkit-e-janelas.md](appkit-e-janelas.md). O que cada app faz hoje está em [estado-dos-apps.md](estado-dos-apps.md).

## Resumo

| API | Código | Estado |
|---|---|---|
| `CGEventCreate*`, `CGEventPost`, `CGWarpMouseCursorPosition` | [cgevent.c](../../../userland/libsystem/cgevent.c) | Implementado. Fila global do kernel (`DEV_INPUT_POST`). Exige `kTCCServiceAccessibility` |
| `CGEventPostToPid` | [cgevent.c](../../../userland/libsystem/cgevent.c), [cgpid.c](../../../userland/libsystem/cgpid.c) | Implementado. Fila do processo alvo (`DEV_INPUT_TO_PID`), sem mudar foco nem cursor |
| `CGEventTapCreate` e afins | [cgtap.c](../../../userland/libsystem/cgtap.c) | Parcial. Só vê eventos sintéticos postados por processos do mOS, não o teclado e o mouse de hardware |
| `CGDisplayCreateImage`, `CGDisplayCreateImageForRect`, `CGWindowListCreateImage` | [cgevent.c](../../../userland/libsystem/cgevent.c) (seção de captura) | Implementado. Exige `kTCCServiceScreenCapture` |
| `CGWindowListCopyWindowInfo`, `CGWindowListCreate`, `CGWindowListCreateDescriptionFromArray` | [vscode_frameworks.c](../../../userland/libsystem/vscode_frameworks.c), [computeruse_win.c](../../../userland/libsystem/computeruse_win.c) | Implementado. Até 48 janelas. Sem gravação de tela, a lista com nomes vem vazia |
| `CGDisplayStream*` | [cgdisplaystream.c](../../../userland/libsystem/cgdisplaystream.c), [screencap_prod.c](../../../userland/libsystem/screencap_prod.c) | Implementado. Captura contínua numa thread. Sem `CFRunLoopSource` |
| `CGMainDisplayID`, `CGDisplayBounds`, modos | [cgdisplay.c](../../../userland/libsystem/cgdisplay.c), [cg_corpus.c](../../../userland/libsystem/cg_corpus.c) | Uma tela só (id 1), 60 Hz, 96 dpi |
| ScreenCaptureKit (`SCShareableContent`, `SCContentFilter`, `SCStream`, `SCScreenshotManager`) | [screencapturekit.c](../../../userland/libsystem/screencapturekit.c), [sck_core.c](../../../userland/libsystem/sck_core.c), [kernel/compat/sccapture.c](../../../kernel/compat/sccapture.c) | Implementado, com filtros, vídeo contínuo e áudio do sistema. Testado só no host |
| AX do próprio processo | [appkit_ax.c](../../../userland/libsystem/appkit_ax.c) | Implementado sobre as `NSView`/`NSWindow` reais |
| AX de outro processo | [axremote.c](../../../userland/libsystem/axremote.c), [axserver.c](../../../userland/libsystem/axserver.c), [axproto.c](../../../userland/libsystem/axproto.c), [axunix.c](../../../userland/libsystem/axunix.c), [axtransport.c](../../../userland/libsystem/axtransport.c) | Implementado por IPC (xpc-mach com reserva AF_UNIX). Protocolo testado no host; os dois apps reais na VM, não |
| `AXObserver*` | [axobserver.c](../../../userland/libsystem/axobserver.c) | Implementado. Avisos reais do AppKit; outro pid por `AX_OP_SUB` |
| `AXIsProcessTrusted(WithOptions)`, `CGPreflight/RequestScreenCaptureAccess` | [slack_frameworks.c](../../../userland/libsystem/slack_frameworks.c), [vscode_frameworks.c](../../../userland/libsystem/vscode_frameworks.c), [cgevent.c](../../../userland/libsystem/cgevent.c) | Implementado sobre o TCC local ([tcc.c](../../../userland/libsystem/tcc.c)) |

As datas: a primeira versão de captura, lista, eventos e AX local é de 10 nov. 2026 (`c54e5abe`). O AX entre processos e o `CGEventPostToPid` dirigido entraram no mesmo dia, em `0dbb6cd1`, `2b807d0d`, `b9c0a6c2` e `3a330fbf`. A captura contínua é `c1afd74b` (10 nov.). O ScreenCaptureKit com filtros, escala, formatos e áudio é `5ccb5d69` (16 nov.).

## Visão geral do caminho

```mermaid
flowchart LR
    subgraph app["Processo do agente (Mach-O)"]
        A1["CGEventPost / PostToPid"]
        A2["CGDisplayCreateImage<br/>SCScreenshotManager / SCStream"]
        A3["CGWindowListCopyWindowInfo<br/>SCShareableContent"]
        A4["AXUIElementCopyAttributeValue<br/>(pid de outro app)"]
    end
    T{{"TCC local<br/>tcc.c: decisions.txt"}}
    A1 --> T
    A2 --> T
    A3 --> T
    A4 --> T
    T -- "int 0x80, GUI_DEVICE (79)" --> K["kernel/compat/guisys.c<br/>despacho de DEV_*"]
    K --> G["kernel/dev/gamepad.c<br/>DEV_INPUT_POST, DEV_SCREEN_CAPTURE, DEV_WINDOW_LIST"]
    K --> S["kernel/compat/sccapture.c<br/>DEV_SCREEN_COMPOSE, DEV_WINDOW_CAPTURE, DEV_AUDIO_SYSTEM"]
    K --> P["input_to_pid()<br/>DEV_INPUT_TO_PID"]
    G --> C["Compositor e window server<br/>g_screen, wm.c"]
    S --> C
    P --> C
    T -. "AF_UNIX /tmp/mos-ax/&lt;pid&gt;<br/>ou Mach com.mos.xpc.peer.&lt;pid&gt;" .-> B["Processo alvo<br/>axserver.c + appkit_ax.c"]
```

A syscall é `GUI_DEVICE` (número 79, [kernel/include/compat_gui.h](../../../kernel/include/compat_gui.h)). O primeiro argumento escolhe a operação `DEV_*`. O despacho fica em `guisys.c`, no `case GUI_DEVICE`. `DEV_INPUT_TO_PID`, `DEV_FOCUS_PID` e `DEV_FRONT_PID` são resolvidos ali mesmo. As três operações do ScreenCaptureKit vão para `sc_capture_syscall` em `sccapture.c`. As outras (entre elas `DEV_INPUT_POST`, `DEV_SCREEN_CAPTURE` e `DEV_WINDOW_LIST`) vão para `gamepad_syscall` em [kernel/dev/gamepad.c](../../../kernel/dev/gamepad.c), que também cuida de controles de jogo e áudio.

| Operação | Nº | Argumentos (b, c, d) | Kernel |
|---|---|---|---|
| `DEV_INPUT_POST` | 3 | tipo \| botões<<8 \| mods<<16 \| roda<<32, tecla, x \| y<<32 | `gamepad.c`: `input_push` na fila global, a mesma do hardware |
| `DEV_SCREEN_CAPTURE` | 4 | x \| y<<32, w \| h<<32, buffer | `gamepad.c`: copia de `g_screen` em ARGB. w = 0 é a tela toda, buffer 0 só mede |
| `DEV_WINDOW_LIST` | 20 | índice, `gui_cgwindow_t *` | `guisys.c` (`compat_gui_cgwindow`): uma janela por índice, da frente para o fundo |
| `DEV_INPUT_TO_PID` | 24 | tipo CG \| botões \| mods \| roda, tecla \| pid<<32, x \| y<<32 | `guisys.c` (`input_to_pid`): evento na janela daquele pid |
| `DEV_FOCUS_PID` / `DEV_FRONT_PID` | 25 / 26 | pid / nada | foca a janela da frente do pid / devolve o pid da janela em foco |
| `DEV_SCREEN_COMPOSE` | 32 | `gui_sc_compose_t *`, buffer | `sccapture.c`: compõe a tela de novo só com as janelas do filtro |
| `DEV_WINDOW_CAPTURE` | 33 | número da janela, buffer | `sccapture.c`: a superfície da janela, mesmo coberta |
| `DEV_AUDIO_SYSTEM` | 34 | amostras, quadros, `u64 *posição` | `sccapture.c`: a mistura de áudio do sistema (i16, estéreo, 48 kHz) |

## Permissão (TCC)

O portão é o TCC local do libSystem, [tcc.c](../../../userland/libsystem/tcc.c). Ele lê `NSHomeDirectory()/Library/Application Support/com.mos.tcc/decisions.txt`, e o diálogo é desenhado pela Interface ([docs/tcc-prompt.md](../../tcc-prompt.md)). O funcionamento do TCC está em [rede-e-seguranca.md](rede-e-seguranca.md). O que importa aqui:

| Sem a concessão | Efeito (no código) |
|---|---|
| `kTCCServiceScreenCapture` | `CGDisplayCreateImage*` e `CGWindowListCreateImage` devolvem `NULL`. `CGWindowListCopyWindowInfo` e `CGWindowListCreateDescriptionFromArray` devolvem um array vazio. `SCShareableContent` traz o display e nenhuma janela nem app, e o bloco recebe o erro -3801. `SCStream startCapture…` e `SCScreenshotManager` recebem -3801. `CGDisplayStream` não lê o dispositivo |
| `kTCCServiceAccessibility` | `CGEventPost` e `CGEventPostToPid` não entregam nada. `CGEventTapCreate` devolve `NULL`. Toda função `AXUIElement*` e `AXObserver*` devolve -25211 (`kAXErrorAPIDisabled`) |
| `kTCCServiceMicrophone` | `SCStream` com `captureMicrophone` recebe -3801 |

`CGWindowListCreate` (só os números das janelas) não pede permissão, como no macOS ([vscode_frameworks.c](../../../userland/libsystem/vscode_frameworks.c)). `AXIsProcessTrustedWithOptions` com `AXTrustedCheckOptionPrompt` chama `cx_tcc_request`, que grava `pending` para o diálogo.

**O kernel não confere o TCC.** `DEV_SCREEN_CAPTURE`, `DEV_WINDOW_LIST`, `DEV_INPUT_POST` e os outros respondem a qualquer processo que faça a syscall. O próprio `compat_gui.h` diz que "a permissão de gravar a tela fica no userland (TCC)", e `kernel/dev/gamepad.c` e `kernel/compat/sccapture.c` não têm nenhuma referência ao TCC. Portanto o TCC protege contra um app que usa a API pública, não contra código que chama `int 0x80` direto. Quem for endurecer isso precisa levar a checagem para o kernel.

## Captura de tela

### Uma imagem: CGDisplay, CGWindowList e SCScreenshotManager

`capture()` em [cgevent.c](../../../userland/libsystem/cgevent.c) faz duas chamadas `DEV_SCREEN_CAPTURE`: a primeira mede (o kernel já recorta o retângulo à tela), a segunda copia. O resultado vira um `CGImage` de 32 bits (`kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little`). Os pixels vêm de `g_screen`, o backbuffer do compositor, com todos os monitores num espaço só. `CGWindowListCreateImage` com um id de janela procura a janela em `DEV_WINDOW_LIST` e captura o retângulo dela **na tela composta**, ou seja, com o que estiver por cima. Os parâmetros `listOption` e `imageOption` são ignorados.

O `SCScreenshotManager` ([screencapturekit.c](../../../userland/libsystem/screencapturekit.c)) usa o mesmo `grab()` do `SCStream` e escolhe o dispositivo pelo filtro:

```mermaid
sequenceDiagram
    participant App as App (Swift/ObjC)
    participant SCK as screencapturekit.c
    participant TCC as tcc.c
    participant K as kernel: guisys.c
    participant Cap as gamepad.c / sccapture.c
    participant WS as compositor (g_screen, superfícies das janelas)
    App->>SCK: captureImageWithFilter:configuration:completionHandler:
    SCK->>TCC: cx_tcc_preflight("kTCCServiceScreenCapture")
    alt negado
        SCK-->>App: bloco(nil, NSError -3801)
    else concedido
        alt filtro de uma janela
            SCK->>K: int 0x80 GUI_DEVICE, DEV_WINDOW_CAPTURE (mede, depois copia)
        else display sem filtro e com cursor
            SCK->>K: GUI_DEVICE, DEV_SCREEN_CAPTURE
        else display com inclusão ou exclusão
            SCK->>K: GUI_DEVICE, DEV_SCREEN_COMPOSE (gui_sc_compose_t)
        end
        K->>Cap: sc_capture_syscall / gamepad_syscall
        Cap->>WS: lê o backbuffer ou recompõe as janelas
        Cap-->>SCK: pixels ARGB, w | h << 32
        SCK->>SCK: escala, sourceRect/destinationRect, formato (avcap_conv.c)
        SCK-->>App: bloco(CGImage ou CMSampleBuffer, nil)
    end
```

A recomposição de `DEV_SCREEN_COMPOSE` ([kernel/compat/sccapture.c](../../../kernel/compat/sccapture.c)) usa as peças públicas do compositor: fundo, superfícies das janelas de trás para a frente, barra de menus e Dock, e o cursor (`wm_cursor_image`). Sombras e o vidro da barra lateral ficam de fora, diz o cabeçalho do arquivo. A captura "plana" (display sem lista e com cursor) usa `DEV_SCREEN_CAPTURE` e mantém as sombras.

### Vídeo contínuo: SCStream e CGDisplayStream

- **`SCStream`.** `startCaptureWithCompletionHandler:` cria uma thread. A cada 4 ms ela olha o relógio. Quando o intervalo vence (o `minimumFrameInterval`, ou 16 667 µs se for zero), ela captura com `grab()`. O quadro só é entregue se a imagem mudou (hash). Ele sai como `CMSampleBuffer` com `CVPixelBuffer` e as chaves `SCStreamFrameInfo*`. Cada saída recebe na sua fila, com no máximo `queueDepth` quadros pendentes. Os formatos são `BGRA`, `420v`, `420f` e `l10r` (conversão em [avcap_conv.c](../../../userland/libsystem/avcap_conv.c)). `updateConfiguration:` e `updateContentFilter:` valem com o stream rodando. Quando a janela capturada fecha, o delegate recebe `stream:didStopWithError:` com o código -3815 (o comentário no código diz "valor não confirmado"). Com `capturesAudio`, a mistura do sistema chega por `DEV_AUDIO_SYSTEM` em Float32 não intercalado. Com `captureMicrophone`, o microfone chega por `avf_copy_capture`, o mesmo caminho do AVFoundation ([midia.md](midia.md)). Erros: -3808 se já está rodando, -3809 se não está, -3802 se a thread não sobe.
- **`CGDisplayStream`** ([cgdisplaystream.c](../../../userland/libsystem/cgdisplaystream.c)). Fica em cima de `cx_cap_start` ([screencap_prod.c](../../../userland/libsystem/screencap_prod.c), [screencap_core.inc](../../../userland/libsystem/screencap_core.inc)): uma thread lê `DEV_SCREEN_CAPTURE` no intervalo de `kCGDisplayStreamMinimumFrameTime` (60 Hz por padrão) e chama o bloco com um `IOSurface`. `CGDisplayStreamGetRunLoopSource` devolve `NULL` de propósito, porque não há `CFRunLoopSource`. Qualquer formato pedido sai em BGRA. O relógio do kernel anda em milissegundos, e o intervalo mínimo efetivo acompanha esse passo.

Cada quadro é uma cópia completa da área pelo `uvm_copy_out`, na CPU. Não há medida de custo nem de quadros por segundo no QEMU.

### SCShareableContent e SCContentFilter

`SCShareableContent` traz um `SCDisplay` (a tela composta), as `SCWindow` de `DEV_WINDOW_LIST` (da frente para o fundo, com `isActive` na primeira janela normal de um processo) e um `SCRunningApplication` por pid (nome, pid, `bundleIdentifier` tirado do `.app`). As variantes `excludingDesktopWindows:onScreenWindowsOnly…` filtram de verdade, inclusive acima e abaixo de uma janela âncora, e `getCurrentProcessShareableContent…` filtra pelo pid. Os construtores de `SCContentFilter` estão todos lá: display com janelas ou apps incluídos ou excluídos (com exceções), e janela independente. A resolução do filtro em lista de janelas é o [sck_core.c](../../../userland/libsystem/sck_core.c). `SCContentSharingPicker` e `SCRecordingOutput` não existem no código.

## Lista de janelas e displays

`DEV_WINDOW_LIST` preenche um `gui_cgwindow_t` ([compat_gui.h](../../../kernel/include/compat_gui.h)): número, pid, layer (3 para janela filha, a de `addChildWindow:`, senão 0), onscreen (visível, não minimizada, não escondida em aba), x, y, w, h (origem no canto superior esquerdo do compositor), dono, título e o caminho do bundle. `CGWindowListCopyWindowInfo` transforma isso em `kCGWindowNumber`, `kCGWindowOwnerPID`, `kCGWindowOwnerName`, `kCGWindowName`, `kCGWindowBounds`, `kCGWindowLayer`, `kCGWindowIsOnscreen` e `kCGWindowSharingState` (sempre 1, leitura). As opções `OnScreenOnly`, `AboveWindow`, `BelowWindow` e `IncludingWindow` são aplicadas em `cg_window_select`. O teto é de 48 janelas por chamada (64 no ScreenCaptureKit).

**Os apps do próprio desktop aparecem com pid 0.** Calculadora, Notas e os outros rodam no ring 0, dentro do kernel, e não são processos (`compat_gui_pid_of` devolve 0 para eles). Eles entram na lista e na captura, mas não têm árvore AX e `CGEventPostToPid` não os alcança.

`CGMainDisplayID` é 1 e `CGGetActiveDisplayList` devolve uma tela só. O tamanho vem de `GUI_SCREEN`, com 24 px somados para a barra de menus, como o `NSScreen.frame` ([cgdisplay.c](../../../userland/libsystem/cgdisplay.c)). Não há HDR nem rotação, e a tela é sempre 60 Hz e 96 dpi.

## Eventos sintéticos

```mermaid
flowchart TD
    E["CGEventCreateKeyboardEvent / MouseEvent / ScrollWheelEvent2<br/>CGEventKeyboardSetUnicodeString"] --> Q{"CGEventPost ou<br/>CGEventPostToPid?"}
    Q -- "Post (taps 0, 1 e 2 são a mesma fila)" --> TAP["tap local (cgtap.c): pode trocar ou engolir"]
    TAP --> FAN["fan-out para os taps dos outros processos<br/>AF_UNIX /tmp/mos-cgevent/&lt;pid&gt; (só avisa)"]
    TAP --> IN["DEV_INPUT_POST: input_push na fila global"]
    IN --> FOC["tecla para a janela em foco,<br/>clique para o que está sob o cursor"]
    Q -- "PostToPid" --> PID["cgpid.c monta os pacotes<br/>(tap local só se o alvo é este processo)"]
    PID --> TP["DEV_INPUT_TO_PID: input_to_pid"]
    TP --> WIN["janela da frente do pid (tecla)<br/>ou janela do pid sob o ponto (mouse)<br/>sem mudar foco nem cursor"]
```

- **Tipos.** Teclado (10/11), botões esquerdo, direito e outro (1 a 7, 25 a 27, com arrasto), movimento e rolagem (22, de pixels para linhas, com o sinal invertido para o do kernel). O código de tecla virtual do Mac vira a tecla do mOS em `mos_key`. Os modificadores vêm dos bits 17 a 20 das flags.
- **Texto** (`CGEventKeyboardSetUnicodeString`). Cada caractere vira descida e subida de tecla. Só Latin-1 entra: um caractere acima de U+00FF é descartado sem erro, tanto no `CGEventPost` quanto no `CGEventPostToPid`.
- **`CGEventPostToPSN`** é um `CGEventPost` (o PSN é ignorado).
- **`CGWarpMouseCursorPosition`** injeta um `EV_MOUSE_ABS` na fila global.
- **Taps** ([cgtap.c](../../../userland/libsystem/cgtap.c)). O tap do próprio processo vê o evento antes da fila e pode trocá-lo ou engoli-lo. Os outros processos com tap recebem um pacote de 32 bytes em `/tmp/mos-cgevent/<pid>` (a lista de pids fica em `/tmp/mos-cgevent/pids`), e esse pacote só acorda o callback deles: não volta para a fila do kernel, então um tap de outro processo não consegue bloquear o evento. **O teclado e o mouse de hardware não passam por nenhum tap**: `cx_cgtap_offer` só é chamado a partir de `cgevent.c`. Um monitor de teclado global feito com `CGEventTap` não vê o que o usuário digita.

## Acessibilidade (AX)

### No próprio processo

[appkit_ax.c](../../../userland/libsystem/appkit_ax.c) anda na árvore real de `NSApplication`/`NSWindow`/`NSView`. Os atributos tratados em `cx_ax_copy` são: `AXRole`, `AXRoleDescription`, `AXTitle`, `AXValue`, `AXPosition`, `AXSize`, `AXChildren`, `AXParent`, `AXEnabled`, `AXFocused`, `AXWindow`, `AXWindows`, `AXMainWindow`, `AXFocusedWindow`, `AXFocusedUIElement` e, no system-wide, `AXFocusedApplication`. Os papéis incluem `AXCheckBox`, `AXRadioButton`, `AXSlider`, `AXIncrementor`, `AXProgressIndicator` e `AXLevelIndicator`, além dos básicos. A única ação é `AXPress`. `AXUIElementSetAttributeValue` aceita `AXValue` e `AXFocused`. Os atributos parametrizados de texto são `AXStringForRange`, `AXBoundsForRange` e `AXRangeForPosition`. Não aparecem no código, por exemplo, `AXDescription`, `AXSubrole`, `AXHelp`, `AXIdentifier` e `AXSelectedText`: um agente que dependa deles recebe -25205.

### Entre processos

O README da raiz ainda diz que a leitura AX de outro processo devolve -25204 e que "não há transporte entre processos". Isso valia até 10 nov. 2026: o README é do commit `3bb31634` (13:54 UTC daquele dia), e os commits do AX remoto (`2b807d0d`, `b9c0a6c2`, `3a330fbf`) vieram depois e não são ancestrais dele. O que o código faz hoje:

```mermaid
sequenceDiagram
    participant Ag as Agente: appkit_ax.c
    participant R as axremote.c (cx_ax_call)
    participant X as xpc-mach (cx_xpc_peer_call)
    participant U as af-unix (axunix.c)
    participant Srv as Alvo: axserver.c
    participant Tree as Alvo: appkit_ax.c (árvore local)
    Ag->>Ag: AXUIElementCreateApplication(pid) e TCC de acessibilidade
    Ag->>R: ax_msg {op COPY, kind, id, "AXChildren", loc}
    R->>X: transporte vinculado
    alt Mach respondeu
        X->>Srv: com.mos.xpc.peer.<pid>
    else 60 (prazo) ou 61 (ninguém escutando)
        R->>U: reserva: SOCK_DGRAM em /tmp/mos-ax/<pid>
        U->>Srv: datagrama
    end
    Srv->>Tree: cx_ax_find(kind, id) e cx_ax_copy
    Tree-->>Srv: valor
    Srv-->>R: AX_OP_REPLY pelo mesmo fio (12 filhos ou 95 bytes por página, total em len)
    R->>R: pede de novo com loc = o que já tem até completar
    R-->>Ag: CFArray de elementos remotos, ou -25204 se nenhum fio respondeu
```

- **Servidor.** Todo app AppKit do libSystem sobe o servidor na inicialização (`cx_ax_server_start` em [appkit_input.c](../../../userland/libsystem/appkit_input.c)). Ele escuta no xpc-mach (`com.mos.xpc.peer.<pid>`, de [xpc.c](../../../userland/libsystem/xpc.c)) **e** no AF_UNIX (`/tmp/mos-ax/<pid>`), e responde pelo fio por onde o pedido chegou. Um app que não passa pelo AppKit do libSystem (um binário só com CoreFoundation, por exemplo) não tem servidor, e a leitura dele dá -25204.
- **Protocolo** ([axproto.h](../../../userland/libsystem/axproto.h)). Um `ax_msg` little-endian, sem ponteiros, com a marca `AXM1`. As operações são `COPY`, `PARAM`, `SET`, `PRESS`, `NOTE`, `SUB`, `REPLY`, `SETTABLE` e `AT`. Cabem 12 filhos e 95 bytes de texto por mensagem. O cliente junta as páginas até 512 filhos e 64 KiB de texto ([axremote.h](../../../userland/libsystem/axremote.h)). Um elemento único (`AXFocusedUIElement`, `AXParent`...) vai com `loc = -1`.
- **System-wide.** `AXFocusedUIElement` pergunta ao processo da frente (`DEV_FRONT_PID`). `AXUIElementCopyElementAtPosition` acha o dono da janela sob o ponto em `DEV_WINDOW_LIST` e manda `AX_OP_AT` para ele.
- **Token remoto.** `_AXUIElementCreateWithRemoteToken` aceita só o formato próprio do mOS `mAX1` + pid + número da janela, em 12 bytes ([ax_token.h](../../../userland/libsystem/ax_token.h)). Com o número da janela, título e geometria saem de `DEV_WINDOW_LIST` sem IPC. Um token no formato da Apple não vira elemento.
- **Observador** ([axobserver.c](../../../userland/libsystem/axobserver.c)). Ele emite `AXValueChanged`, `AXFocusedUIElementChanged`, `AXWindowCreated`, `AXUIElementDestroyed` e `AXFocusedWindowChanged` a partir das mudanças do AppKit. Para outro pid, a assinatura vai como `AX_OP_SUB`, e o servidor guarda até 32 assinaturas. O retorno é 0 com permissão e -25211 sem ela. O -25208 que o README cita não existe mais (`0dbb6cd1`).

| Código | Quando sai |
|---|---|
| -25211 | sem `kTCCServiceAccessibility` |
| -25204 | nenhum transporte respondeu (o alvo não tem servidor, morreu, ou o fio deu prazo) |
| -25205 | atributo sem valor ou não tratado |
| -25202 | id de elemento que o servidor não conhece |
| -25201 | argumento inválido ou mensagem mal formada |

A espera do AF_UNIX é de 2 s (`AXU_WAIT_MS`), e as chamadas são serializadas (uma espera por vez, senão duas threads trocavam as respostas).

## Os helpers dos apps

| App | Helper | O que se sabe | Fonte |
|---|---|---|---|
| Grok Bot | `Grok Bot Computer Use.app/Contents/MacOS/CUGrokBotService` (Swift) | De 79 imports ausentes para 0 no `machocheck` (7 nov.). Na VM (8 nov.), o `cgevent-teste` clicou no Dock por `CGEventPost`, a Calculadora abriu e `CGDisplayCreateImage` devolveu 1440 × 900. Esse teste não é o helper. O helper subindo pelo app, depois do login, não foi visto | [docs/compat-agentes.md](../../compat-agentes.md), seção "Computer Use do Grok Bot"; [docs/pendencias-apps-agentes.md](../../pendencias-apps-agentes.md) |
| Claude Desktop | `claude-native-binding.node` | Usa `AXUIElementCreateSystemWide` (comentário em `vscode_frameworks.c`). Nenhuma execução registrada | [docs/compat-apps.md](../../compat-apps.md), seção "Computer use" |
| ChatGPT desktop 26.1103 | `Codex Computer Use.app` (Swift, com SwiftProtobuf) e o authorization plugin `CodexComputerUseAuthorizationPlugin` | Classes que o helper referencia estão em [agentes_classes.c](../../../userland/libsystem/agentes_classes.c) (`fe7c765a`, 10 nov.). O app está bloqueado antes, no Chromium 157 | [docs/compat-apps.md](../../compat-apps.md) |
| cua-driver | — | 11 imports de captura e AX fechados em `3b3e5dee` | [userland/tests-appkit/cuadriver_host.c](../../../userland/tests-appkit/cuadriver_host.c) |

O roteiro de clique da VM é [tools/testdata/cgevent/cgevent-teste.c](../../../tools/testdata/cgevent/cgevent-teste.c), rodado como serviço do launchd com `Argumentos=x y xf yf espera RRGGBB`: ele espera a cor do alvo na tela e clica. A rodada de 8 nov. é anterior ao portão de TCC na entrada sintética (`6b0fb67e`, 10 nov.). Hoje o mesmo programa só clica com `kTCCServiceAccessibility` concedido em `decisions.txt`.

## Testes

Nenhum teste deste conjunto roda na VM. Todos são de host. As linhas "rodado nesta revisão" foram executadas em 2026-12-13 no macOS arm64, com o `cc` do Xcode, compilando em um diretório temporário fora do repositório.

| Teste | O que exercita | Onde roda | Placar | Fonte |
|---|---|---|---|---|
| [userland/tests-appkit/computeruse_host.c](../../../userland/tests-appkit/computeruse_host.c) + `computeruse_core.c` | Dois processos (fork e memória compartilhada): captura de pixels, geometria da lista, clique, digitação e `AXValue`. **É um modelo**: os nomes `CGEventPost`, `CGWindowListCreateImage` etc. chamam o `computeruse_core.c`, não o `cgevent.c`, o `screencapturekit.c` nem o `appkit_ax.c` | host, fora do `tools/build.sh` | `computer-use: 30/30 ok` | PR #20 (README); rodado nesta revisão, 30/30 |
| `userland/tests-appkit/computeruse_remote.c` | Três processos no mesmo modelo: `PostToPid` sem mudar o foco, `AXValueChanged` observado, árvore pelo `ax_msg` real (`axproto.c`, `axtransport.c`) num par de sockets | host | `computer-use remoto: 25/25 ok, 1 pendente` (o pendente é o `cx_xpc_peer_call` de verdade, que não liga fora do kernel) | rodado nesta revisão |
| [tools/axremote_host.c](../../../tools/axremote_host.c) | `axremote.c`, `axunix.c` e `axproto.c` reais, dois processos: reserva AF_UNIX quando o xpc-mach dá 61, 40 filhos, 500 bytes, elemento único, servidor antigo, duas threads, dono da janela num ponto | host, no `tools/build.sh` | 15/15 ok | rodado nesta revisão |
| [tools/cgpid_host.c](../../../tools/cgpid_host.c) | `cgpid.c` real: taps só no próprio alvo, pid em todo pacote, texto, Shift, rolagem zero | host, no `tools/build.sh` | 19/19 ok | rodado nesta revisão |
| [tools/cgtap_host.c](../../../tools/cgtap_host.c) | `cgtap.c` real: o tap local engole, outro processo recebe o pacote | host | `cgtap host ok` | rodado nesta revisão |
| [tools/axunix_host.c](../../../tools/axunix_host.c) | AF_UNIX `/tmp/mos-ax/<pid>`, pai pede o role ao filho | host | imprime `axunix host ok` | não rodado nesta revisão |
| [tools/sck_test.sh](../../../tools/sck_test.sh) (`sck_core_test.c` + `sck_host_test.c`) | `screencapturekit.c`, `sck_core.c` e `avcap_conv.c` reais com um compositor falso atrás do `GUI_DEVICE` | host Linux x86_64 (o trampolim de `objc_msgSend` é assembly x86 e símbolos ELF), fora do `tools/build.sh` | 24/24, segundo a mensagem de `5ccb5d69` (16 nov.) | nesta revisão só `sck_core: ok`; o `sck_host_test` não liga no macOS |
| [userland/tests-appkit/cuadriver_host.c](../../../userland/tests-appkit/cuadriver_host.c) | token `mAX1` e mistura de pixel do `cg_blend.h` | host | rodado nesta revisão: **7/11 FALHA**. Os 3 casos do token passam. Falham 4 de mistura (copy, multiply duas vezes, screen), porque o teste ainda usa a numeração antiga dos modos (1 copy, 2 multiply, 3 screen), e `eb766449` (15 nov.) passou o `cg_blend.h` para a do `CGBlendMode` | — |
| [tools/tcctest.c](../../../tools/tcctest.c), [tools/tccprompttest.c](../../../tools/tccprompttest.c), [tools/tccutiltest.sh](../../../tools/tccutiltest.sh) | arquivo de decisões, diálogo, `tccutil` | host | 18/18 (PR #8), 134/134 e 8/8, segundo os docs | [README](../../../README.md), [docs/tcc-prompt.md](../../tcc-prompt.md); não rodados nesta revisão |

**Não testado:** nenhuma das APIs acima com um app real na VM depois de 10 nov. O transporte xpc-mach do AX entre dois processos de verdade também não foi testado (no host ele fica PENDENTE). O mesmo vale para o `SCStream` e o `CGDisplayStream` no kernel real, para o desempenho da captura contínua e para o computer use com login no Grok Bot, no Claude Desktop ou no ChatGPT.

## O que falta

- O TCC é conferido no kernel? Não: a checagem está só no libSystem (ver [Permissão](#permissão-tcc)).
- `CGEventTap` não vê a entrada de hardware.
- Texto fora do Latin-1 não é entregue por `CGEventKeyboardSetUnicodeString`.
- Os atributos AX `AXDescription`, `AXSubrole`, `AXSelectedText`, `AXIdentifier` e afins não existem, e `AXPress` é a única ação.
- Os apps do desktop (ring 0) não têm árvore AX nem recebem `CGEventPostToPid`.
- O `cuadriver_host.c` precisa da numeração nova de blend.
- O `computeruse_host.c` testa um modelo. Um teste que ligue o `cgevent.c` e o `appkit_ax.c` reais (ou um teste Mach-O na VM) ainda não existe.

## Divergências encontradas

1. **README da raiz, seção "Computer use"** (escrita em `3bb31634`, 10 nov. 2026, e nunca mais tocada):
   - "AX de outro processo: a leitura devolve -25204. Não há transporte entre processos". **Divergente.** Há transporte xpc-mach com reserva AF_UNIX, servidor em todo app AppKit e paginação (`axremote.c`, `axserver.c`, `axunix.c`, commits `2b807d0d`, `b9c0a6c2` e `3a330fbf`, todos depois do README). -25204 hoje só sai quando nenhum fio responde.
   - "`SCStream` e `CGDisplayStream`: não há vídeo contínuo". **Divergente.** Os dois capturam continuamente numa thread (`c1afd74b`, `5ccb5d69`).
   - "`SCShareableContent` com janela âncora não filtra a lista". **Divergente.** O filtro acima e abaixo da âncora está em `screencapturekit.c` (`5ccb5d69`).
   - "`AXObserver` e atributo parametrizado: -25208 com permissão". **Divergente.** O observador devolve 0 e entrega avisos, e os atributos parametrizados de texto respondem (`0dbb6cd1`). O próprio `axobserver.c` diz "Não há -25208".
   - "`CGEventPostToPid` ignora o pid". **Divergente.** Ele entrega na fila do pid por `DEV_INPUT_TO_PID` (`0dbb6cd1`, `3a330fbf`).
   - A seção não menciona que `CGEventPost` exige `kTCCServiceAccessibility` (`6b0fb67e`).
2. **[docs/compat-apps.md](../../compat-apps.md), "Computer use"**, diz que o `SCStream` entrega um quadro, "não há quadro seguinte nem áudio" e "`CGDisplayStream` continua ausente". **Divergente** pelos mesmos commits.
3. **[docs/compat-agentes.md](../../compat-agentes.md), "Computer Use do Grok Bot" (7 nov.)**, diz "`AXIsProcessTrusted` continua 0", "`SCScreenshotManager` ainda não existe" e "`CGPreflightScreenCaptureAccess` responde 1: o mOS não tem permissão de gravação de tela". **Desatualizado**: hoje os três dependem do TCC local. O registro vale como histórico da data.
4. **[docs/pendencias-apps-agentes.md](../../pendencias-apps-agentes.md)** diz que o AX "responde 'sem permissão' de propósito: o mOS ainda não tem a árvore de acessibilidade". **Divergente**: a árvore local e a remota existem, atrás do TCC.
5. **O placar `computer-use: 30/30 ok`** é citado como teste de computer use, mas o `computeruse_host.c` exercita o modelo `computeruse_core.c`, não o código do libSystem. O próprio cabeçalho do arquivo diz isso. O placar continua reproduzível (30/30 nesta revisão).
6. **`cuadriver_host.c`** falha hoje (7/11) pela numeração de blend que mudou em `eb766449`. Ele não está no `tools/build.sh`, então o build não acusa.
