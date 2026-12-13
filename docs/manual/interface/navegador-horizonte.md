# Navegador Horizonte e o motor web do kernel

O **Horizonte** é o navegador do sistema. Para o usuário é um app só (Dock, Launchpad, navegador padrão), mas por
trás há dois motores:

1. **Chromium** (snapshot r1717346, o código do Chrome 157), rodando como app do macOS a partir de
   `/Sistema/Biblioteca/Horizonte/Chromium.app` (`HORIZONTE_MOTOR` em
   [kernel/include/launchsvc.h](../../../kernel/include/launchsvc.h)), quando ele está na imagem;
2. o **motor próprio** do kernel: a interface em [kernel/apps/horizonte.c](../../../kernel/apps/horizonte.c) e o
   motor em [kernel/web/](../../../kernel/web/) (cerca de 43 mil linhas: HTML, CSS, layout, imagens, SVG, Canvas e um
   interpretador de JavaScript).

O motor próprio fica de reserva: abre quando o Chromium não está instalado, não inicia ou cai nos primeiros 90 s, e
sempre para as páginas `about:`. O mesmo `kernel/web` também atende os `WKWebView` dos apps do macOS
([kernel/web/webview.c](../../../kernel/web/webview.c), `SYS_WEB`) e o Editor de Script.

| Peça | Estado | Evidência |
|---|---|---|
| Horizonte com motor Chromium | implementado | rodadas 7 a 9 na VM com WHPX, 7 nov. ([../../navegador-chromium.md](../../navegador-chromium.md)): login do Slack renderiza, `slack://` volta ao app, segunda aba pela fila do Launch Services; pendências de memória (3 abas pesadas não cabem em 2048 MB) |
| Motor próprio: HTML, CSS, layout, formulários, abas, histórico | implementado | uso no QEMU; harness de host `tools/web_host.sh` |
| WebP, SVG, iframes, Canvas 2D, Fetch/XHR, Blob, Workers, Streams, observers, `crypto.subtle` | implementado, com teste de host | [../../web-electron-plano.md](../../web-electron-plano.md): `web_host` 248/248 em 16 nov.; Canvas 9 casos/105 verificações (ASan/UBSan limpos) |
| API C do JavaScriptCore sobre o motor | implementado, com teste de host | `tools/jsc_host.sh` 34/34 |
| Vídeo, WebGL | **não existe** no motor próprio | [README](../../../README.md) |

## 1. Como uma URL chega a um motor

```mermaid
flowchart TD
    A["clique num link de app, open no Terminal, Dock, Launchpad, Busca"] --> B["Launch Services (kernel/compat/launchsvc.c)"]
    B --> C{"navegador padrão = Horizonte?"}
    C -->|outro app| X["abre no app escolhido (se falhar, cai no Horizonte)"]
    C -->|sim| D["horizonte_motor_abrir(url)"]
    D --> E{"Chromium.app existe?"}
    E -->|não| L["horizonte_legado_abrir: motor próprio"]
    E -->|sim, aberto| F["serviço Mach com.mos.abrir-url.org.chromium.Chromium → aba nova"]
    E -->|sim, abrindo| G["fila (pend_add) até o serviço existir"]
    E -->|sim, fechado| H["inicia o Chromium com a URL"]
    H --> W{"caiu nos primeiros 90 s (bwatch)?"}
    W -->|sim| L
```

O Dock mostra um ícone só (`apps_shortcut_for` diz que as janelas do processo do motor são do Horizonte), a barra de
menus diz "Horizonte" e o ícone é o do Horizonte. Os argumentos padrão do Chromium (`--no-sandbox --in-process-gpu
--disable-gpu --no-first-run …`) estão em `default_args` de [kernel/apps/registry.c](../../../kernel/apps/registry.c) e
podem ser trocados em `/Sistema/Biblioteca/Preferencias/com.mos.argumentos.cfg`. Como pôr o Chromium na imagem:
`tools/stage-chromium.ps1` ([../../navegador-chromium.md](../../navegador-chromium.md)).

## 2. A interface do motor próprio

`horizonte.c` desenha janelas com até 12 abas (`MAX_TABS`) e 48 entradas de histórico por aba (`HIST`).

- Página inicial `about:inicio` (Favoritos), `about:ajuda` (Ajuda do mOS), `about:blank`, `about:console`.
- Busca pela barra de endereço: `http://lite.duckduckgo.com/lite/?q=` (`SEARCH_URL`).
- Zoom de 0,5× a 3×; JavaScript pode ser desligado (menu Visualizar > Ativar JavaScript); o Console JavaScript abre
  numa aba nova com as mensagens, o número de erros e o *heap* do motor.
- Menus: **Arquivo** (Nova Janela ⌘N, Nova Aba ⌘T, Abrir Local… ⌘L, Fechar Aba ⌘W), **Visualizar** (Recarregar ⌘R,
  Aumentar/Reduzir Zoom ⌘+/⌘−, Tamanho Real ⌘0, Ativar JavaScript, Console JavaScript), **Histórico** (Voltar ⌘[,
  Avançar ⌘], Favoritos ⇧⌘H, Ajuda do mOS), **Favoritos** (Wikipédia, DuckDuckGo Lite, Hacker News, example.com,
  NeverSSL, Exemplo local).
- Na própria janela, com ⌘ ou ⌃: T, N, W, L, R, `[` `]` ou ← →, `+` `-` `0`, Tab (próxima aba).

**Atenção:** ⌘L está no menu como "Abrir Local…", mas o desktop pega ⌘L antes para abrir o Launchpad em todo app que
não é do macOS (`desktop_handle_event_local`). Na prática o ⌘L abre o Launchpad; o menu e o clique na barra de
endereço funcionam.

As páginas são baixadas com o cliente HTTP do kernel (`http_get`/`http_poll`, sem bloquear o laço), inclusive as
folhas de estilo; `file://` lê do VFS.

## 3. O motor `kernel/web`

Pipeline de uma página: `doc_parse` (HTML) → `css_parse` + `css_style_tree` (cascata) → `doc_layout` (caixas, linhas,
tabelas) → `doc_paint` sobre o `ui_t` da janela; `doc_hit` para cliques; `frames_pump` e `doc_pump_images` para
iframes e imagens que chegam depois. A API está em [kernel/include/web.h](../../../kernel/include/web.h) e
[kernel/include/js.h](../../../kernel/include/js.h).

| Arquivo | O que faz |
|---|---|
| `html.c` | tokenizador HTML5 e árvore DOM |
| `css.c` | parser, seletores, cascata, `@media` |
| `layout.c` | caixas, blocos, linhas, tabelas, pintura, *hit test* |
| `image.c` | PNG, JPEG, GIF, BMP, PPM |
| `webp.c` | VP8, VP8L, VP8X, ALPH, ANIM |
| `svg.c` | SVG próprio (formas, caminhos, gradientes, texto, `use`, recorte) |
| `raster.c` | rasterizador vetorial compartilhado |
| `canvas.c`, `canvas_js.c` | Canvas 2D e a ligação com o JavaScript |
| `frame.c` | iframes |
| `webview.c` | `SYS_WEB`, o motor por trás do `WKWebView` dos apps do macOS |
| `costack.c` | corrotinas (diálogos JS bloqueantes sem travar o desktop) |
| `js_parse.c`, `js_interp.c`, `js_core.c` | JavaScript: parser de descida recursiva, interpretador que percorre a árvore, coletor de lixo e valores *NaN-boxed* (`js_int.h`) |
| `js_lib.c`, `js_lib2.c`, `js_num.c`, `js_bigint.c`, `js_typed.c`, `js_regex.c`, `js_gen.c`, `js_module.c` | biblioteca padrão, números, BigInt, typed arrays, expressões regulares (bytecode com *backtracking*), geradores e `async`, módulos ES |
| `js_dom.c` | DOM, `window`, eventos, timers, `localStorage` |
| `web_fetch.c`, `web_url.c`, `web_blob.c` | Fetch/XHR, URL do WHATWG, Blob |
| `web_crypto.c`, `web_rsa.c` | `crypto.subtle` sobre a criptografia do kernel, RSA |
| `web_obs.c`, `web_plat.c`, `web_worker.c`, `web_stream.c`, `web_zlib.c` | Mutation/Resize/Intersection observers, `structuredClone`, `MessageChannel`, Workers, BroadcastChannel, Streams (em JS embutido, `web_stream.js`), Compression Streams |

## 4. Testes do motor

`tools/web_host.sh` compila `kernel/web` (menos `webview.c`) com `kernel/gfx/gfx.c` e `font.c` no host, mais
[tools/web_host.c](../../../tools/web_host.c) e os `tools/web_host_*.c` (webp, svg, iframe, dialog, typed, canvas,
img, blob, fetch, plat, obs, worker, stream, history, frames, xml, zlib), e roda HTML → layout → pixels e
JavaScript sem VM. `XCFLAGS="-fsanitize=address,undefined"` liga os sanitizadores; `WEB_HOST_OUT=<pasta>` grava os
quadros em PPM. O script usa `sed -i` do GNU e foi escrito para Linux. Os números por item e o diário estão em
[../../web-electron-plano.md](../../web-electron-plano.md).
