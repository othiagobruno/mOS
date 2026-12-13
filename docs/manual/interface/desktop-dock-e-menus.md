# Desktop: barra de menus, Dock, menus e painéis do sistema

Tudo o que não é janela de app é desenhado por [kernel/ui/desktop.c](../../../kernel/ui/desktop.c) (cerca de 4 160
linhas): papel de parede, ícones e widgets da mesa, barra de menus, Dock, menus, notificações, Central de Controle,
Central de Notificações, Busca, Launchpad, alternador de apps, diálogos do sistema e o laço principal
(`desktop_run`). O desktop desenha por cima das janelas, numa ordem fixa (seção 7), e recebe os eventos antes delas
(ver [window-server.md](window-server.md), seção 4).

| Recurso | Função principal | Estado | Evidência |
|---|---|---|---|
| Papel de parede procedural, por monitor, com variante noturna | `render_silk`, `desktop_draw_background` | implementado | QEMU |
| Barra de menus com menus do app e do sistema | `draw_menubar`, `open_menu` | implementado | QEMU |
| Itens de status de apps do macOS (`NSStatusItem`) | [kernel/ui/statusdock.c](../../../kernel/ui/statusdock.c) | implementado e testado | host: `userland/tests-appkit/statusbar_host.c` |
| Dock com ampliação, ocultar, reordenar, selos | `dock_layout`, `draw_dock`, `dock_click` | implementado | QEMU; selo no host (`docktile_host.c`, 37/37) |
| Notificações (banner, ações, resposta) e Central de Notificações | `notify*`, `nc_*` | implementado | `un-host` 35/35 no host ([../../interface-i19-i23.md](../../interface-i19-i23.md)) |
| Busca do sistema com calculadora | `spotlight_*`, `desktop_spotlight_query` | implementado | QEMU |
| Central de Controle | `draw_cc`, `cc_tile`, `cc_slider` | implementado | QEMU |
| Launchpad, alternador ⌘Tab, Forçar Encerrar, capturas de tela | `desktop.c` | implementado | QEMU |
| Diálogo de permissão (TCC) | [kernel/ui/tcc_prompt.c](../../../kernel/ui/tcc_prompt.c) | lógica testada; desenho não executado | `tccprompttest.c` 134/134 ([../../tcc-prompt.md](../../tcc-prompt.md)) |
| Ponte `SYS_DESKTOP` para apps do macOS | [kernel/ui/deskbridge.c](../../../kernel/ui/deskbridge.c) | implementado | host (acima) |

## 1. Barra de menus

`draw_menubar` (26 px, `MENUBAR_H`), da esquerda para a direita:

1. o logo, que abre o menu do sistema;
2. o nome do app ativo em negrito, que abre o menu do app;
3. os menus do app (`app_t.menus`, ver [como-escrever-um-app-nativo.md](como-escrever-um-app-nativo.md));
4. "Janela" e "Ajuda", a não ser que o app já tenha menus com esses nomes.

À direita, da direita para a esquerda: relógio (`Qua 1 de abr  9:41`, encurtado abaixo de 1000 e 760 px de largura),
Central de Controle, busca, bateria (se houver), rede, Bluetooth, Foco e depois os itens de status dos apps do macOS
(`sb_layout` em `statusdock.c`, até 32 itens). Clicar no relógio abre a Central de Notificações. A cor do texto
(preto ou branco) segue o brilho do papel de parede atrás da barra.

Menus que o desktop monta sozinho (todos em `open_menu`):

| Menu | Itens |
|---|---|
| Logo | Sobre este mOS · Ajustes do Sistema… · Monitor de Atividade · Forçar Encerrar… ⌥⌘⎋ · Usar Aparência Clara/Escura · Repouso · Reiniciar… · Desligar… · Encerrar Sessão de *nome*… ⇧⌘Q |
| App | Sobre *app* · Preferências… ⌘, (o item abre os Ajustes do Sistema e repassa `ACT_APP_PREFS` ao `on_menu` do app ativo; a tecla ⌘, só abre os Ajustes) · Ocultar *app* ⌘H (minimiza todas as janelas do app) · Encerrar *app* ⌘Q (desabilitado no Arquivos) |
| Janela | Minimizar ⌘M · Zoom · Mover para a Esquerda/Direita da Tela ⌃⌘←/⌃⌘→ · Preencher ⌃⌘↑ · Entrar em Tela Cheia ⌃⌘F · Mission Control ⌃↑ · Mostrar Aba Anterior/Próxima ⌃⇧⇥/⌃⇥ · Mover Aba para Nova Janela · Mesclar Todas as Janelas · Fechar Janela ⌘W · Trazer Tudo para a Frente · lista das janelas do app |
| Ajuda | Ajuda do mOS |
| Wi-Fi, Bluetooth, Foco | estado e redes/aparelhos; Wi-Fi diz "Nenhum adaptador Wi-Fi compatível" quando não há |

Os menus aceitam teclado (setas, Enter, Esc). Um atalho escrito no item (`"⌘N"`, `"⇧⌘S"`, `"⌃⌘F"`…) passa a
funcionar sozinho: `dispatch_menu_shortcut` procura nos menus do app ativo e `shortcut_matches` entende `⌃⌥⇧⌘`,
`⌫ ⇥ ← → ↑ ↓ ⎋` e uma letra ou dígito. Só são despachados atalhos com ⌘.

## 2. Dock

O Dock é desenhado pelo desktop sobre um vidro (`GLASS_CLEAR`), a 6 px da borda de baixo (`DOCK_BOTTOM`).

**Conteúdo, nesta ordem:** apps fixos (ordem do registro, com o Launchpad em 2º, depois a ordem que o usuário
arrastar), apps abertos que não estão fixos, apps de qualquer janela aberta, separador, miniaturas das janelas
minimizadas, Downloads e Lixeira. Fixos de fábrica são os apps com `.pinned = true` em `kernel/apps` (ver
[apps-do-sistema.md](apps-do-sistema.md)).

**Medidas:** espaçamento, margens laterais e verticais proporcionais ao tamanho do ícone (26 %, 22 % e 25 %). Se não
cabe na largura da tela, o Dock encolhe. A ampliação usa um *falloff* de cosseno: até 1,6× o tamanho base num raio de
2,8× o tamanho base (`dock_layout`).

**Clique (`dock_click`):** Launchpad abre o Launchpad; Downloads abre a pasta no Arquivos e zera o selo; Lixeira abre a
Lixeira; app aberto só com janelas minimizadas traz a última de volta; app aberto traz as janelas dele; app fechado
pula e abre (`app_launch`). Arrastar reordena; arrastar para fora remove.

**Menu de contexto:** lista de janelas, Opções > Manter no Dock / Abrir ao Iniciar / Mostrar em Arquivos, Mostrar
Todas as Janelas, Ocultar, Sair (desabilitado no Arquivos) ou Abrir.

**Selo:** número até 999 (`999+` acima disso) ou texto de até 7 caracteres (`app_t.badge`, `badge_label`); a regra
fica em [kernel/ui/dockbadge.h](../../../kernel/ui/dockbadge.h) e é a mesma usada pelo `NSDockTile` dos apps do macOS.

**Preferências gravadas** em `/Sistema/Biblioteca/Preferencias/com.mos.dock.cfg`, uma chave por linha:

| Chave | Significado |
|---|---|
| `size` | tamanho do ícone, 32 a 96 |
| `magnify`, `autohide`, `widgets` | ampliação, ocultar automaticamente, widgets na mesa (0/1) |
| `corners` | quatro dígitos, cantos ↖ ↗ ↙ ↘: 0 nada, 1 Mission Control, 2 Central de Notificações, 3 Launchpad, 4 Mostrar Mesa, 5 Central de Controle, 6 Bloquear Tela |
| `order` | `exec` dos ícones fixos, em ordem (`launchpad` para o Launchpad) |
| `login` | apps abertos ao iniciar a sessão |

O canto ativo dispara depois de ~¼ s com o ponteiro encostado, uma vez por entrada, e nunca na tela de login.

## 3. Notificações

`notify(título, corpo)` é a chamada que qualquer código do kernel usa. Variantes: `notify_tagged` (com processo e
token, para apps do macOS), `notify_tagged_ex` (subtítulo, até 4 ações, resposta), `notify_remove`. O
histórico vai para a Central de Notificações (clique no relógio). Os apps do macOS
chegam aqui por `SYS_DESKTOP` (seção 6). Limites registrados (Não Perturbe, 24 pedidos, retângulo do clique durante
a animação) estão em [../../interface-i19-i23.md](../../interface-i19-i23.md).

## 4. Busca, Launchpad, alternador e Central de Controle

- **Busca** (⌘Espaço): campo no centro da tela; até 6 apps por nome e até 4 arquivos de `vfs_search`; uma expressão
  aritmética mostra o resultado (`= 42`). Apps do macOS podem abri-la já com um texto (`MOS_DESK_SEARCH`).
- **Launchpad** (F4, ⌘L fora de apps do macOS, ícone do Dock ou canto ativo): grade com todos os apps.
- **Alternador** (⌘Tab, ⌘⇧Tab): solta o ⌘ para trocar; Esc cancela.
- **Forçar Encerrar** (⌥⌘Esc ou o item do menu do logo): encerra na hora o app ativo (`app_force_quit`), sem
  lista de escolha; não vale para o Arquivos.
- **Central de Controle** (F3 ou o ícone da barra): blocos Rede, Bluetooth, Escuro, Ampliação, Stage Manager, Foco;
  barras de Som, Tamanho do Dock e "Vidro (transparente → opaco)", que muda `g_glass_level` (ver
  [temas-e-icones.md](temas-e-icones.md)); bolinhas de cor de destaque.
- **Capturas de tela:** ⌘⇧3 grava a tela inteira em Imagens; ⌘⇧4 seleção; ⌘⇧5 painel com opções (Esc cancela,
  Enter confirma).
- **Volume e teclas de mídia:** HUD de volume no centro.

## 5. Diálogos do sistema

`alert_show` (alerta com botões: Enter aciona o último botão, Esc o primeiro), `save_dialog_show`, diálogo de
desligar/reiniciar, tela de pânico (`panic_screen`, "O mOS encontrou um problema e precisa ser reiniciado.") e o
diálogo de permissão do TCC.

O TCC ([kernel/ui/tcc_prompt.c](../../../kernel/ui/tcc_prompt.c), regras em `tcc_prompt_core.inc`) lê os pedidos
pendentes cerca de 4 vezes por segundo e grava a decisão em
`/Users/Visitante/Library/Application Support/com.mos.tcc/decisions.txt`. Esc nega; Enter permite, mas só depois de
250 ms com o diálogo na tela. A lógica tem teste (`tools/tccprompttest.c` 134/134, `tools/tccutiltest.sh` 8/8); o
desenho na VM não foi executado ([../../tcc-prompt.md](../../tcc-prompt.md)).

## 6. `SYS_DESKTOP`: o que os apps do macOS pedem ao desktop

[kernel/ui/deskbridge.c](../../../kernel/ui/deskbridge.c) atende a chamada de sistema `SYS_DESKTOP`
([kernel/include/syscall.h](../../../kernel/include/syscall.h)):

| Operação | Efeito |
|---|---|
| `MOS_DESK_BANNER`, `MOS_DESK_BANNER_EX` | publica notificação (o `_EX` tem subtítulo, ações e resposta) |
| `MOS_DESK_TAKE`, `MOS_DESK_TAKE_EX` | o app busca o clique ou a ação escolhida (fila de 16) |
| `MOS_DESK_REMOVE` | tira notificações do banner e da Central |
| `MOS_DESK_BADGE` | selo do Dock (`compat_gui_set_badge_label`) |
| `MOS_DESK_SEARCH` | abre a Busca com um texto |
| `MOS_DESK_LOCK` | bloqueia a tela (`login_show`) sem fechar os apps |

As janelas desses apps não passam por aqui; elas são de [kernel/compat/guisys.c](../../../kernel/compat/guisys.c)
(ver [window-server.md](window-server.md), seção 6).

## 7. Ordem das sobreposições

`desktop_draw_overlay` desenha, de baixo para cima: Launchpad, Dock, popover de organização de janela, barra de
menus, notificações, Central de Controle, Central de Notificações, diálogo de salvar, menu aberto, alternador de
apps, Busca, painel de captura, tela de login, assistente de primeiro uso, alerta, diálogo do TCC e HUD de volume.
Ou seja: o assistente e a tela de login cobrem tudo menos alertas, TCC e volume.

## 8. O laço principal

`desktop_run` faz, na ordem: `fb_init`, `font_init` e fonte de reserva, tela de progresso, `theme_set(false, 0)`
(claro, azul), `wm_init`, `desktop_init`, `apps_register_all`, `if (!setup_boot()) login_boot();`, o som de início, o
log `Desktop pronto em N ms` e, só em imagem com `/Sistema/Programas/.autoteste`, a medida `bench:`. Depois entra no
laço descrito em [compositor.md](compositor.md), seção 5, que também roda o `tick` dos apps abertos ou com
`always_tick` (pela guarda de apps) e `app_guard_reap`.
