# Como escrever um app nativo

Um app nativo é um arquivo C em [kernel/apps/](../../../kernel/apps/) que define um `app_t`. Ele roda dentro do
kernel, no núcleo 0, no mesmo laço do desktop: não há processo, não há `main`, não há thread própria. O desktop chama
as funções do app quando algo acontece. Toda chamada passa pela guarda de apps ([guarda-de-apps.md](guarda-de-apps.md)):
um `#GP` ou um laço infinito no seu código fecha só o seu app.

Se o objetivo é fazer um app **do macOS** abrir no mOS, o caminho é outro: [../frameworks/README.md](../frameworks/README.md).

## 1. O ciclo de vida

```mermaid
sequenceDiagram
    participant U as Usuário
    participant D as Desktop (desktop.c)
    participant W as Window server (wm.c)
    participant A as Seu app
    U->>D: clica no Dock, no Launchpad ou na Busca
    D->>A: launch(a)  [app_launch → app_guard_launch]
    A->>W: wm_create(&app, título, x, y, w, h, flags)
    A->>W: w->paint = paint; w->on_close = on_close; w->data = …
    loop cada volta do laço principal
        D->>A: tick(a)  [se running ou always_tick]
    end
    loop cada repintura da janela
        W->>A: paint(w, ui)  [desenha tudo de novo; lê cliques e teclas no ui]
    end
    U->>W: tecla com a janela em foco
    W->>A: on_key(w, e) (se existir), depois paint com ui.key
    U->>D: escolhe um item do menu do app (ou atalho ⌘)
    D->>A: on_menu(a, ação)
    U->>W: botão vermelho ou ⌘W
    W->>A: on_close(w)
    U->>D: ⌘Q ou Encerrar no menu
    D->>A: on_quit(a), depois fecha todas as janelas (on_close de cada uma)
```

| Gancho | Assinatura | Quando é chamado | Obrigatório |
|---|---|---|---|
| `launch` | `void (*)(app_t *)` | ao abrir; se o app já está aberto com janelas, `app_launch` só traz as janelas (exceto Arquivos, Horizonte, Terminal, Editor) | na prática, sim |
| `paint` (na janela) | `void (*)(window_t *, ui_t *)` | a cada repintura daquela janela | sim |
| `tick` | `void (*)(app_t *)` | a cada volta do laço principal, com o app aberto ou com `always_tick` | não |
| `on_key` (na janela) | `void (*)(window_t *, input_event_t *)` | tecla com a janela em foco, antes da interface imediata | não |
| `on_menu` | `void (*)(app_t *, int ação)` | item dos `menus` do app, por clique ou atalho | se houver `menus` |
| `on_close` (na janela) | `void (*)(window_t *)` | a janela vai fechar | se a janela guarda ponteiros |
| `on_close_request` (na janela) | `bool (*)(window_t *)` | antes de fechar; `true` = "eu decido" | raro |
| `on_quit` | `void (*)(app_t *)` | ⌘Q / Encerrar; **não** roda se o app caiu | não |
| `draw_icon` | `void (*)(surface_t *, int x, int y, int tam)` | ícone de reserva (seção 5) | sim |

Detalhes que costumam surpreender:

- **Fechar a última janela não encerra o app.** `app->running` continua ligado (a bolinha do Dock fica) e o `tick`
  continua sendo chamado. Só ⌘Q ou o menu encerram. Por isso o `tick` do exemplo confere `if (!win) return;`.
- O `tick` não é por quadro: o laço acorda por interrupção e chama todos os `tick` a cada volta. Faça o trabalho
  só quando passar o tempo que você quer, medindo com `timer_ticks()` (milissegundos desde o boot).
- Tudo roda no núcleo 0 com o laço do desktop. Um `tick` ou `paint` lento congela a interface inteira; passou de
  10 s, a guarda encerra o app.
- `paint` desenha **tudo**, sempre: a superfície é limpa antes. A origem `(0, 0)` é o canto do conteúdo (abaixo da
  barra de título clássica); `u->cw`, `u->ch` é o tamanho. Para repintar fora de um evento, `wm_invalidate(w)`.
- Os widgets devolvem o resultado na hora (`if (ui_button(…)) …`). O ID é `UI_ID` (o número da linha): dois controles
  na mesma linha de código precisam de IDs diferentes.
- Se você tratar uma tecla em `paint`, marque `u->key_used = true`: isso faz o window server repintar de novo sem o
  evento, para o desenho mostrar o estado novo.
- `ui.text` traz o caractere digitado em UTF-8 só quando não há ⌘ nem ⌃. Apps nativos não recebem tecla solta.
- Atalhos ⌘ escritos nos itens de menu (`"⌘N"`, `"⇧⌘S"`) funcionam sozinhos. Não use os do sistema (⌘Q, ⌘W, ⌘M,
  ⌘H, ⌘Tab, ⌘,, ⌘L, ⌘Espaço, ⌘⇧3/4/5); a lista está em [atalhos-de-teclado.md](atalhos-de-teclado.md).
- Cores sempre do tema (`T.text`, `T.window_bg`, `T.accent`…), para funcionar no claro e no escuro
  ([temas-e-icones.md](temas-e-icones.md)).
- Os textos do app são em português direto no código. O sistema de idiomas só cobre assistente e login
  ([idiomas.md](idiomas.md)).

## 2. Um app real pequeno: Notas Autoadesivas

[kernel/apps/stickies.c](../../../kernel/apps/stickies.c) tem 160 linhas e usa quase todos os ganchos. Os trechos
abaixo são do arquivo.

**Várias janelas, uma por nota.** Cada nota guarda a própria janela e a área de texto; `w->data` aponta para ela:

```c
static void open_window(sticky_t *s) {
    s->w = wm_create(&app_stickies, "", s->x, s->y, s->ww, s->hh, WIN_RESIZABLE | WIN_NO_MINIMIZE | WIN_NO_ZOOM);
    if (!s->w) return;
    s->w->data = s;
    s->w->paint = paint;
    s->w->on_close = on_close;
    s->w->bg = st_bg[s->color];
    s->w->title_bg = st_bar[s->color];
    s->w->min_w = 160;
    s->w->min_h = 100;
}
```

**`paint` reaproveita o motor do Editor de Texto** (`textarea_*`, em [kernel/include/apps.h](../../../kernel/include/apps.h))
e grava quando o texto mudou:

```c
static void paint(window_t *w, ui_t *u) {
    sticky_t *s = w->data;
    gfx_fill(u->s, 0, 0, u->cw, u->ch, st_bg[s->color]);
    textarea_colors(s->ta, 1, RGB(40, 40, 30));
    textarea_paint(w, u, s->ta, rect_make(0, 0, u->cw, u->ch));
    if (textarea_dirty(s->ta, true)) save();
    …
}
```

**`on_close` distingue "fechar a nota" de "encerrar o app"**: no ⌘Q o `on_quit` liga `quitting` antes, e as janelas
fecham sem apagar nada; fechar uma nota sozinha manda o texto para a Lixeira.

```c
static void on_close(window_t *w) {
    sticky_t *s = w->data;
    if (!s) return;
    if (quitting) { s->x = w->x; s->y = w->y; s->ww = w->w; s->hh = w->h; s->w = NULL; return; }
    …
}
static void on_quit(app_t *a) { save(); quitting = true; }
```

**Menus** são tabelas estáticas; o número é a ação que chega em `on_menu`:

```c
enum { M_NEW = 1, M_COLOR0 = 10, M_FLOAT = 20 };
static menu_item_t m_file[] = {{"Nova Nota", "⌘N", M_NEW}};
static menu_item_t m_color[] = {{"Amarelo", "⌘1", M_COLOR0}, {"Azul", "⌘2", M_COLOR0 + 1}, …};
static menu_t menus[] = {{"Arquivo", m_file, 1}, {"Cor", m_color, 6}};
```

**Dados** ficam em `~/Biblioteca/Notas Autoadesivas/notas.tsv`, com as utilidades de
[kernel/apps/kit.h](../../../kernel/apps/kit.h): `kit_lib` (monta o caminho e cria a pasta), `kit_read`, `kit_line`,
`kit_split`, `kit_esc`/`kit_unesc`, `kit_save`.

**A definição** liga tudo:

```c
app_t app_stickies = {.name = "Notas Autoadesivas", .exec = "stickies", .draw_icon = icon, .launch = launch, .on_quit = on_quit,
                      .on_menu = on_menu, .menus = menus, .nmenus = 2};
```

Para um app ainda menor, [kernel/apps/instalador.c](../../../kernel/apps/instalador.c) (23 linhas) só tem `launch` e
ícone; [kernel/apps/sobre.c](../../../kernel/apps/sobre.c) (102 linhas) é uma janela única com abas
(`ui_segmented`).

## 3. Esqueleto mínimo

Um contador com botão, interruptor, tecla, menu e `tick`. **Não está no repositório.** Foi conferido só com
`clang -fsyntax-only` contra `kernel/include` (com as mesmas flags de aviso do kernel); não foi compilado no kernel
nem executado.

```c
/* mOS — Contador: exemplo mínimo de app nativo (janela, botão, tecla, menu, tick). */
#include "apps.h"

extern app_t app_contador;

static window_t *win;
static int valor;
static u64 ultimo;
static bool automatico;

static void paint(window_t *w, ui_t *u) {
    char t[32];
    snprintf(t, sizeof t, "%d", valor);
    ui_label_center(u, rect_make(0, 20, u->cw, 60), t, FONT_BOLD, 44, T.text);
    if (ui_button(u, UI_ID, rect_make(u->cw / 2 - 110, 100, 100, 28), "Somar", true)) valor++;
    if (ui_button(u, UI_ID, rect_make(u->cw / 2 + 10, 100, 100, 28), "Zerar", false)) valor = 0;
    ui_switch(u, UI_ID, 24, 150, &automatico);
    ui_label(u, 80, 152, "Somar sozinho a cada segundo", FONT_REGULAR, FONT_UI, T.text2);
    if (u->key == '+') { valor++; u->key_used = true; }
}

static void on_close(window_t *w) { win = NULL; }

static void launch(app_t *a) {
    if (win) { wm_focus(win); return; }
    win = wm_create(&app_contador, "Contador", -1, -1, 360, 200, WIN_CENTER);
    if (!win) return;
    win->paint = paint;
    win->on_close = on_close;
}

static void tick(app_t *a) {
    if (!automatico || !win) return;
    u64 agora = timer_ticks();
    if (agora - ultimo < 1000) return;
    ultimo = agora;
    valor++;
    wm_invalidate(win);
}

enum { M_ZERAR = 1 };
static menu_item_t m_arquivo[] = {{"Zerar", "⌘R", M_ZERAR}};
static menu_t menus[] = {{"Arquivo", m_arquivo, 1}};

static void on_menu(app_t *a, int act) {
    if (act == M_ZERAR) { valor = 0; if (win) wm_invalidate(win); }
}

static void on_quit(app_t *a) { valor = 0; }

static void icon(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    gfx_round_rect(s, x + 6 * u, y + 6 * u, 52 * u, 52 * u, 12 * u, T.accent);
    text_draw_center(s, font_get(FONT_BOLD), 30 * u, rect_make(x, y, sz, sz), RGB(255, 255, 255), "+1");
}

app_t app_contador = {.name = "Contador", .exec = "contador", .draw_icon = icon, .launch = launch, .tick = tick,
                      .on_menu = on_menu, .on_quit = on_quit, .menus = menus, .nmenus = 1};
```

`wm_create` recebe o tamanho do **conteúdo**; a barra de título é somada. `x = -1` (ou `WIN_CENTER`) centraliza.

## 4. Registrar

1. Ponha o arquivo em `kernel/apps/`. Não precisa mexer no build: `tools/build.sh` (`find kernel -name '*.c'`) e
   `build.ps1` (`Get-ChildItem kernel -Recurse`) compilam todo `.c` de `kernel/`.
2. Declare `extern app_t app_contador;` em [kernel/include/apps.h](../../../kernel/include/apps.h).
3. Acrescente `&app_contador` em `all_apps[]` de [kernel/apps/registry.c](../../../kernel/apps/registry.c). A posição
   na lista é a ordem no Launchpad e, se `.pinned = true`, no Dock de fábrica.
4. Bandeiras opcionais do `app_t`: `.pinned` (Dock de fábrica), `.always_tick` (tick com o app fechado, para alarmes),
   `.badge`/`.badge_label` (selo do Dock), `.attention` (pular no Dock).

## 5. Ícone

O `draw_icon` do app só é usado se o `exec` dele não estiver no catálogo de ícones. Os 48 apps do sistema têm arte
raster em `assets/icones/` e uma entrada na tabela de [kernel/ui/icons_tahoe.c](../../../kernel/ui/icons_tahoe.c);
`tools/verificar-icones.py` exige que catálogo, registro e tabela tenham os mesmos nomes (só letras minúsculas,
`[a-z]+`). Um app novo sem arte funciona com o `draw_icon`, mas faz esse script falhar até ganhar:

- uma entrada em `assets/icones/catalogo.json`;
- `assets/icones/originais/<exec>.png` (arte original; nada da Apple);
- `{"<exec>", i_<exec>}` na tabela de `icons_tahoe.c`, com o desenho vetorial de reserva.

Detalhes do processo de arte em [../../icones.md](../../icones.md).

## 6. Testar

- Compile e rode no QEMU pelo guia de desenvolvimento ([../README.md](../README.md), área `desenvolvimento/`).
- Abra o app pela Busca (⌘Espaço, digite o nome, Enter). No `tools/qemu-test.ps1` isso é
  `key:meta_l+spc;wait:800;type:Contador;key:ret` (exemplo completo em [../../apps-sistema.md](../../apps-sistema.md)).
- O log serial mostra as quedas pegas pela guarda; o app reabre normalmente depois.
- Para testar só lógica, separe-a num `.inc` ou `.c` sem desenho, como `wmlevel.inc` + `tools/wmlevel_host.c` ou
  `statusdock.c` + `statusbar_host.c`, e compile no host.
