# Window server

O window server é [kernel/ui/wm.c](../../../kernel/ui/wm.c). Ele guarda a lista de janelas, decide a ordem, o foco e
o que está sujo, repinta as janelas chamando o app e entrega os eventos de mouse e teclado. Roda no núcleo 0, dentro
do kernel, no mesmo laço do desktop (`desktop_run`). Não há processo separado nem protocolo de rede: um app nativo é
código do kernel que recebe ponteiros de função.

| Recurso | Onde | Estado | Evidência |
|---|---|---|---|
| Janelas com superfície própria, até 48 (`MAX_WIN`) | `wm.c` `wm_create` | implementado | QEMU |
| Interface imediata (`ui_t`) com repintura em dois passes | `wm.c` `paint_window`, [kernel/ui/widgets.c](../../../kernel/ui/widgets.c) | implementado | QEMU |
| Níveis de janela (`NSWindowLevel`) e janelas donas | [kernel/ui/wmlevel.inc](../../../kernel/ui/wmlevel.inc) | implementado e testado | teste de host `tools/wmlevel_host.c` (rodado pelo `tools/build.sh`) |
| Mover, redimensionar, encaixe nas bordas, zoom, minimizar (genie) | `wm.c` | implementado | QEMU |
| Mission Control, Spaces de tela cheia, abas, Stage Manager | `wm.c` | implementado | QEMU (sem registro de teste automático) |
| Janelas de apps do macOS (processo de usuário) | [kernel/compat/guisys.c](../../../kernel/compat/guisys.c) | implementado | ver [../frameworks/README.md](../frameworks/README.md) |
| Várias janelas em vários monitores | `wm_displays_changed`, `display_*` em `gfx.c` | implementado; janela nova abre sempre no monitor 0 | sem registro em hardware |

## 1. A janela

`window_t` ([kernel/include/ui.h](../../../kernel/include/ui.h)) tem posição e tamanho **do quadro inteiro** (com a
barra de título), uma superfície `surf`, as bandeiras e os ganchos do app:

| Campo | Para que serve |
|---|---|
| `paint(w, ui)` | desenha o conteúdo; chamado sempre que a janela é repintada |
| `on_key(w, e)` | opcional; recebe a tecla antes da interface imediata (ver seção 4) |
| `on_close(w)` | a janela está sendo fechada; liberar o que for dela |
| `on_close_request(w)` | opcional; devolver `true` quer dizer "eu decido" (apps do macOS usam para `windowShouldClose:`) |
| `data` | ponteiro livre do app |
| `toolbar_h`, `sidebar_w` | cabeçalho unificado e barra lateral |
| `bg`, `title_bg` | cor do conteúdo e da barra de título (0 = do tema) |
| `min_w`, `min_h`, `max_w`, `max_h` | limites de redimensionamento |
| `level`, `owner` | nível e janela dona (seção 3) |
| `tab_group` | janelas com o mesmo grupo dividem um quadro com abas |

Bandeiras de `wm_create`: `WIN_RESIZABLE`, `WIN_NO_TITLE`, `WIN_UNIFIED`, `WIN_DIALOG`, `WIN_NO_MINIMIZE`,
`WIN_NO_ZOOM`, `WIN_DARK_CHROME`, `WIN_TRANSPARENT`, `WIN_CENTER`, `WIN_FULLSIZE`.

Ao criar (`wm_create`): o tamanho pedido é o do conteúdo (a barra de título de 28 px, `TITLEBAR_H`, é somada); a
janela é limitada ao monitor principal; com `x < 0` ou `WIN_CENTER` ela é centralizada, com cascata de 24×22 px entre
janelas sem `WIN_CENTER`; nunca fica por baixo da barra de menus; o mínimo padrão é 260×140; `app->running` liga e
`app->windows` sobe.

Dois desenhos de cabeçalho convivem. A janela **unificada** (`toolbar_h > 0`) não tem linha de título separada: o
cabeçalho tem 52 px, com semáforos, título em negrito 15 e controles centralizados em `y = 26`; os apps usam
`toolbar_h = TOOLBAR_H` (44). A janela **clássica** tem a barra de 28 px com o título centralizado.

`wm_close` primeiro pergunta a `on_close_request`; se ninguém segurar, chama `on_close` (pela guarda de apps) e
começa a animação de fechar.

## 2. Pintura imediata

Não existe árvore de widgets. A cada repintura `paint_window`:

1. limpa a superfície, pinta o corpo arredondado e o cabeçalho na cor do tema;
2. prepara o `ui_t` da janela: superfície, origem no topo do conteúdo, `cw`/`ch`, mouse em coordenadas do conteúdo,
   tecla e texto deste quadro;
3. chama `w->paint(w, ui)` **pela guarda de apps** (`app_guard_paint`); se o app cair, a janela fecha no próximo
   `app_guard_reap`;
4. faz a navegação por Tab e desenha o anel de foco (`ui_focus_navigate`, `ui_focus_draw`);
5. desenha a sobreposição adiada (`overlay_fn`: popover) também pela guarda, e a dica de ferramenta;
6. **se o quadro consumiu um evento** (clique, tecla usada, botão solto), repinta tudo de novo sem os eventos
   transitórios, para que o desenho reflita o estado novo (um *switch* que acabou de mudar aparece mudado);
7. desenha separador, abas, semáforos, borda e recorta os cantos.

Os widgets (`ui_button`, `ui_switch`, `ui_slider`, `ui_textfield`, `ui_popup`, `ui_scroll`, `ui_tabview`,
`ui_calendar`, `ui_sheet`… são cerca de 60 funções `ui_*` públicas em [kernel/ui/widgets.c](../../../kernel/ui/widgets.c)) devolvem
o resultado na hora: `if (ui_button(u, UI_ID, r, "OK")) …`. `UI_ID` é o número da linha, então dois controles na
mesma linha precisam de IDs diferentes.

Para pedir repintura fora de um evento, o app chama `wm_invalidate(w)` (marca `needs_paint`). Um controle que anima
liga `u->repaint`; essas janelas são repintadas a no máximo ~60 por segundo.

## 3. Ordem e foco

`wins[]` vai do fundo (`0`) ao topo. `wm_focus` põe a janela no topo, marca-a como *key*, sobe junto as janelas de
que ela é dona e reordena por nível.

As regras estão em [kernel/ui/wmlevel.inc](../../../kernel/ui/wmlevel.inc), sem estado global, para poderem ser
testadas fora do kernel:

- `wl_eff_level`: o nível efetivo é o da janela ou o maior entre as donas (até 8 níveis de dono);
- `wl_restack`: ordenação estável por nível efetivo; dentro do mesmo nível a ordem não muda;
- `wl_focused`: de cima para baixo, a primeira janela utilizável que seja a *key* ou de nível normal (≤ 0). Uma
  janela com nível só fica em foco se foi focada. Se só houver janelas com nível, a mais alta.

O teste [tools/wmlevel_host.c](../../../tools/wmlevel_host.c) (comando no topo do arquivo) simula `wm_focus` sobre
esse código.

## 4. Caminho de um evento

```mermaid
flowchart TD
    A["Drivers: PS/2 (kernel/dev/input.c), USB HID, tablet USB"] --> B["fila de input_event_t"]
    B --> C["desktop_run lê até 64 eventos por volta"]
    C --> D["wm_handle_event"]
    D --> M{"mouse?"}
    M -->|sim| M1["aceleração (passo > 6 vira ×1,5) ou posição absoluta do tablet;<br/>display_clamp entre monitores"]
    M1 --> M2{"arrasto em andamento<br/>(mover, redimensionar, conteúdo)?"}
    M2 -->|sim| M3["window server trata; encaixe nas bordas ao soltar"]
    M2 -->|não| M4["desktop_handle_event: Dock, barra de menus, menus,<br/>notificações, assistente, login…"]
    M4 -->|não consumiu| M5["janela sob o cursor: semáforos, bordas, título,<br/>senão o conteúdo: ui.mx/my/pressed e paint_window"]
    M -->|tecla| K1["atalhos do window server: ⌃↑/F9, ⌃←/⌃→, ⌃Tab, ⌃⌘F, ⌃⌘←/→/↑/↓"]
    K1 -->|não era| K2["desktop_handle_event: assistente, login, alertas,<br/>Busca, Launchpad, menus, atalhos ⌘"]
    K2 -->|não consumiu| K3["janela em foco: on_key pela guarda"]
    K3 --> K4["ui.key / ui.mods / ui.text e paint_window"]
    D --> U{"tecla solta?"}
    U -->|sim| U1["só para apps do macOS: compat_gui_key_up"]
```

Pontos que pegam quem chega:

- `on_key`, quando existe, roda **e depois** a tecla também vai para a interface imediata (`ui.key`) com uma
  repintura. Só se o `on_key` derrubar o app a entrega para ali.
- `ui.text` só recebe o caractere quando não há ⌘ nem ⌃ apertados.
- Os apps nativos não recebem "tecla solta"; só os do macOS (`keyUp:`, GCKeyboard).
- O clique na barra de ferramentas que não acerta um controle vira arrasto da janela; clique duplo no título amplia.
- Botão verde: clique = tela cheia; ⌥-clique = ampliar; parado sobre ele por 600 ms, abre o popover de organização
  (`desktop_tile_popover`).

## 5. Organização de janelas

| Recurso | Função | Como chegar |
|---|---|---|
| Encaixe (metades, quartos, preencher) | `wm_tile` com zonas 1..10 | arrastar até a borda ou canto; ⌃⌘←, ⌃⌘→, ⌃⌘↑; ⌃⌘↓ volta ao tamanho anterior |
| Ampliar | `wm_zoom` | ⌥-clique no verde, clique duplo no título, menu Janela > Zoom |
| Minimizar (animação genie) | `wm_minimize` | amarelo, ⌘M |
| Tela cheia (Space próprio) | `wm_fullscreen` | verde, ⌃⌘F |
| Spaces | `wm_space_step` | ⌃←, ⌃→ (troca deslizando) |
| Mission Control | `wm_toggle_mission_control` | ⌃↑ ou F9; dentro, Esc sai e Enter foca a janela sob o mouse |
| Abas | `wm_new_tab`, `wm_tab_step`, `wm_merge_tabs`, `wm_tab_detach` | ⌃Tab, ⌃⇧Tab; menu Janela |
| Stage Manager | `wm_toggle_stage_manager` | Central de Controle |

## 6. Janelas de apps do macOS

Um app Mach-O é um processo de usuário; ele não pode receber ponteiros de função do kernel. A ponte é
[kernel/compat/guisys.c](../../../kernel/compat/guisys.c):

- para cada processo há um `app_t` substituto, e para cada janela um `window_t` comum no window server com uma
  superfície de trás no kernel (até 64 janelas, `MAX_GWIN`);
- o app desenha por lotes (`GUI_DRAW`) e publica com `GUI_PRESENT`; o `paint` da janela substituta só copia a última
  superfície publicada;
- mouse e teclado viram eventos numa fila de 256 por janela, que o processo lê com `GUI_POLL`.

O lado do userland (AppKit e afins) está em [../frameworks/README.md](../frameworks/README.md). Notificações, selo do
Dock, Busca e bloqueio de tela pedidos por esses apps passam por outra chamada, `SYS_DESKTOP`, em
[kernel/ui/deskbridge.c](../../../kernel/ui/deskbridge.c) (ver [desktop-dock-e-menus.md](desktop-dock-e-menus.md)).

## 7. Cursor

Os cursores (seta, mão, texto, redimensionar, etc.) são desenhados por vetor a 32 px em `wm.c` e guardados em
superfícies. Apps do macOS podem definir uma imagem própria (`wm_set_cursor_image`). O cursor entra por último no
quadro (ver [compositor.md](compositor.md)).
