# Interface: gráficos, window server, desktop e apps do sistema

Esta área cobre tudo o que desenha na tela e conversa com o usuário: o compositor por software
([kernel/gfx/](../../../kernel/gfx/)), o window server e o desktop ([kernel/ui/](../../../kernel/ui/)), os apps nativos
([kernel/apps/](../../../kernel/apps/)) e o motor web do Horizonte ([kernel/web/](../../../kernel/web/)). Tudo isso
roda **dentro do kernel**, no núcleo 0, num único laço (`desktop_run`). A interface segue o estilo do Mac (barra de
menus no topo, Dock, janelas com semáforos, vidro); a arte e o código são originais do projeto.

O lado dos apps do macOS (AppKit, CoreGraphics, CoreText no userland) está em [../frameworks/](../frameworks/README.md);
vídeo, GPU e vsync em [../drivers/video-e-gpu.md](../drivers/video-e-gpu.md).

## Páginas

| Página | Assunto |
|---|---|
| [compositor.md](compositor.md) | superfícies, primitivas, sombra e vidro com cache, dano, caminho do quadro até o framebuffer, ritmo de quadro, números medidos |
| [window-server.md](window-server.md) | janelas, pintura imediata, níveis e foco, caminho de um evento, organização de janelas, janelas dos apps do macOS |
| [desktop-dock-e-menus.md](desktop-dock-e-menus.md) | barra de menus, Dock, notificações, Busca, Central de Controle, diálogos, `SYS_DESKTOP`, ordem das sobreposições |
| [temas-e-icones.md](temas-e-icones.md) | tema claro/escuro, cores de destaque, materiais de vidro, de onde vem cada ícone |
| [texto-e-fontes.md](texto-e-fontes.md) | Inter embutida, rasterizador TrueType/CFF, kerning, cache de glifos, fonte de reserva, `GUI_FONT` |
| [apps-do-sistema.md](apps-do-sistema.md) | os 48 apps registrados, o que cada um faz, onde grava; apps do macOS na mesma lista |
| [como-escrever-um-app-nativo.md](como-escrever-um-app-nativo.md) | ciclo `launch`/`paint`/`tick`/tecla/menu/fechar, um app real pequeno comentado e um esqueleto mínimo |
| [guarda-de-apps.md](guarda-de-apps.md) | como uma exceção ou um laço infinito num app fecha só aquele app |
| [primeiro-boot-e-login.md](primeiro-boot-e-login.md) | assistente de primeiro uso, instalação, tela de login, roteiro de automação no QEMU |
| [navegador-horizonte.md](navegador-horizonte.md) | Horizonte com motor Chromium e o motor próprio `kernel/web` |
| [idiomas.md](idiomas.md) | português/inglês no assistente e no login, layouts de teclado, fontes de entrada CJK |
| [atalhos-de-teclado.md](atalhos-de-teclado.md) | todos os atalhos tratados pelo código; navegação por teclado e o que existe de acessibilidade |

## Visão de conjunto

```mermaid
flowchart LR
    subgraph kernel["kernel (núcleo 0, laço desktop_run)"]
        IN["entrada<br/>dev/input.c, usb_hid.c"] --> WM["window server<br/>ui/wm.c"]
        WM --> DK["desktop<br/>ui/desktop.c, setup.c, login.c"]
        WM --> APPS["apps nativos<br/>apps/*.c (app_t)"]
        APPS --> WEB["motor web<br/>web/*.c"]
        WM --> GFX["compositor e primitivas<br/>gfx/gfx.c, font.c"]
        DK --> GFX
        APPS --> GFX
        G["guarda de apps<br/>ui/appguard.c"] -.protege.-> APPS
        GS["ponte de janelas<br/>compat/guisys.c"] --> WM
        DB["SYS_DESKTOP<br/>ui/deskbridge.c"] --> DK
    end
    MAC["apps do macOS<br/>(processos de usuário)"] -->|GUI_DRAW / GUI_POLL| GS
    MAC -->|notificações, selo, busca| DB
    GFX --> FB["framebuffer UEFI ou gpu_present"]
```

## Estado em resumo

| Parte | Estado | Onde foi verificado |
|---|---|---|
| Compositor por CPU com SSE2 e vários núcleos | implementado | QEMU; teste de host `tools/compositor_bench_host.c` (sombra e vidro em cache iguais ao cálculo direto) |
| Window server, níveis, encaixe, Spaces, Mission Control, abas, Stage Manager | implementado | QEMU; níveis com teste de host `tools/wmlevel_host.c` |
| Barra de menus, Dock, notificações, Busca, Central de Controle | implementado | QEMU; selo e notificações com teste de host ([../../interface-i19-i23.md](../../interface-i19-i23.md)) |
| 48 apps nativos | implementados | QEMU por uso; nenhum tem teste automático da própria interface |
| Guarda de apps | implementado e testado | 15 verificações `MOS_UNIT_TESTS` no QEMU/KVM (README, 15 nov.) |
| Assistente de primeiro uso e login | implementado | QEMU |
| Horizonte + Chromium | implementado | VM com WHPX, 7 nov. ([../../navegador-chromium.md](../../navegador-chromium.md)) |
| Motor web próprio | implementado, sem vídeo nem WebGL | harness de host `tools/web_host.sh` (248/248, 16 nov.) |
| Idiomas além do português no desktop e nos apps | **não existe** | — |
| Leitor de tela e demais recursos de acessibilidade | **não existe** | ver [atalhos-de-teclado.md](atalhos-de-teclado.md), seção 5 |
| Aceleração por GPU da composição | **não existe** | — |
| Guardar aparência escura, cor de destaque e opacidade do vidro entre boots | **não encontrado** | `desktop_run` começa sempre com `theme_set(false, 0)` |

Nada desta área tem registro de execução em hardware real nos documentos lidos; os registros são do QEMU (TCG,
KVM ou WHPX) e de testes de host.

## Para começar a contribuir

1. Leia [window-server.md](window-server.md) seções 1 a 4 e [como-escrever-um-app-nativo.md](como-escrever-um-app-nativo.md).
2. Abra [kernel/apps/stickies.c](../../../kernel/apps/stickies.c) (160 linhas) e o app **Componentes**
   ([kernel/apps/componentes.c](../../../kernel/apps/componentes.c)), que mostra os widgets.
3. Para mexer em desenho, rode o teste de host do compositor (comando no topo de
   [tools/compositor_bench_host.c](../../../tools/compositor_bench_host.c)); para mexer em ordem/foco de janela, o de
   [tools/wmlevel_host.c](../../../tools/wmlevel_host.c).
4. Ícones novos seguem [../../icones.md](../../icones.md); nada de arte da Apple.

## Divergências encontradas

Onde um documento antigo discorda do código, vale o código.

| Documento | Diz | O código mostra |
|---|---|---|
| [README](../../../README.md), tabela "Atalhos" | "Tecla Windows + Espaço, ou Ctrl + Espaço — Busca" | só ⌘Espaço (tecla Windows) abre a Busca; ⌃Espaço troca a fonte de entrada (`compat_ime_cycle` em `desktop.c`). [../../apps-sistema.md](../../apps-sistema.md) já está certo |
| [README](../../../README.md), tabela de testes | guarda de apps "com os 13 casos" | `kernel/ui/appguard.c` tem hoje 15 `CHK` (o número 13 é do registro de 15 nov.) |
| [README](../../../README.md), "O vsync dos chips de display da AMD (DCN) não é lido" | AMD sem vsync | `gpu_vsync_wait` e `gpu_refresh_hz` em [kernel/dev/gpu.c](../../../kernel/dev/gpu.c) têm o caminho `amd->vsync_ok` → `amdgpu_vblank_wait` / `refresh_mhz` (detalhe e estado em [../drivers/video-e-gpu.md](../drivers/video-e-gpu.md)) |
| [../../apps-sistema.md](../../apps-sistema.md), "Fora do escopo" | "Captura de Imagem: o mOS ainda não tem driver de câmera/scanner"; "Automator: coberto pelo Atalhos" | os dois são apps registrados em `all_apps[]` ([kernel/apps/automator.c](../../../kernel/apps/automator.c)): Captura de Imagem importa de cartões e câmeras montados como disco (DCIM em `/Volumes`) ou de pasta; Automator executa fluxos de arquivos. Continua sem driver de câmera (UVC) |
| Pedido desta documentação / nome do arquivo | `deskbridge.c` seria a ponte do window server com as janelas Mach-O | [kernel/ui/deskbridge.c](../../../kernel/ui/deskbridge.c) é a chamada `SYS_DESKTOP` (notificações, selo, Busca, bloqueio). A ponte de janelas é [kernel/compat/guisys.c](../../../kernel/compat/guisys.c) |

Incoerências dentro do próprio código, achadas durante a leitura (não são de documento, mas quem chega tropeça
nelas):

- O Horizonte põe "Abrir Local… ⌘L" no menu Arquivo, mas `desktop_handle_event_local` pega ⌘L antes e abre o
  Launchpad em todo app que não é do macOS. O item do menu funciona pelo clique; a tecla não chega ao Horizonte.
- O canto ativo 6 é chamado "Bloquear Tela" no comentário de `desktop.c`, mas chama `ACT_LOCK` → `login_logout`, que
  **encerra os apps** antes de mostrar o login. Bloquear sem fechar só existe por `MOS_DESK_LOCK`.
- Ajustes > Aparência troca claro/escuro e cor de destaque, mas nada disso é gravado: no boot seguinte volta o claro
  com azul.
