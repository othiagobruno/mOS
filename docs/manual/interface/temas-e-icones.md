# Temas, vidro e ícones

## 1. Tema claro e escuro

Todas as cores da interface vêm de uma estrutura global, `theme_t T` ([kernel/include/ui.h](../../../kernel/include/ui.h)),
preenchida por `theme_set(dark, accent)` em [kernel/ui/theme.c](../../../kernel/ui/theme.c). Um app nunca deve usar
cor fixa para texto ou fundo comum: use `T.text`, `T.text2`, `T.text3`, `T.window_bg`, `T.content_bg`,
`T.separator`, `T.accent`, `T.selection`, `T.sidebar_bg`, `T.field_bg`, `T.control_top`… e o app troca de
aparência junto com o sistema.

| Item | Estado | Onde |
|---|---|---|
| Aparência clara e escura | implementado | `theme_set`; trocada pelo menu do logo, Central de Controle (bloco Escuro), Ajustes > Aparência, Atalhos, Terminal, Componentes |
| 8 cores de destaque | implementado | `g_accent_colors`: Azul, Roxo, Rosa, Vermelho, Laranja, Amarelo, Verde, Grafite |
| Guardar aparência e destaque entre boots | **não encontrado** | `desktop_run` sempre começa com `theme_set(false, 0)` (claro, azul); o arquivo de preferências do sistema só guarda idioma e teclado ([idiomas.md](idiomas.md)) |
| Ícones do Dock com variante escura | implementado | cache de `icon_for` separa por tema |

Os tokens do modo claro são sobrescritos no fim de `theme_set` por um segundo bloco ("janelas brancas, controles
planos"): a janela é branca (`T.window_bg = RGB(255,255,255)`), não cinza. Quem lê só o primeiro bloco se engana.

Métricas fixas, em [ui.h](../../../kernel/include/ui.h): barra de menus 26 px (`MENUBAR_H`), barra de título 28 px
(`TITLEBAR_H`), barra de ferramentas 44 px (`TOOLBAR_H`), raio da janela 10 (`WIN_RADIUS`), dos menus 12, dos controles
7, texto da interface 13 pt (`FONT_UI`), texto pequeno 11 pt (`FONT_SMALL`).

## 2. Vidro

Os materiais de vidro são `G[GLASS_KINDS]`, também preenchidos em `theme_set`, com valores diferentes no claro e no
escuro. O que cada campo faz está em [compositor.md](compositor.md), seção 3.

| Material | Usado em | Desfoque | Saturação | Observação |
|---|---|---|---|---|
| `GLASS_REGULAR` | menus, notificações, Central de Controle, popovers; também Jogos, Livros, Mapas, QuickTime, Xadrez | 18 | 330 % | aberração cromática 0,8 |
| `GLASS_CLEAR` | Dock, tela de login | 10 | 360 % | o mais transparente; aberração 1,2 |
| `GLASS_THICK` | Busca, alternador ⌘Tab, diálogo do TCC | 22 | 300 % | aberração 0,5 |
| `GLASS_SIDEBAR` | barra lateral de janela clássica | 20 | 300 % | quase opaco, sem aberração (não suja o texto) |
| `GLASS_CONTROL` | controles em vidro (desktop, Mapas, Freeform) | 8 | 360 % | — |
| `GLASS_WIDGET` | widgets da mesa | 12 | 320 % | fumê nos dois modos, texto sempre branco |

`g_glass_level` (0 a 100, padrão 50) escala o alfa da tinta de todos os materiais: acima de 50 aproxima de opaco
(equivale a "reduzir transparência"), abaixo de 50 deixa mais transparente. A barra "Vidro (transparente → opaco)" da
Central de Controle muda esse valor e chama `theme_set` de novo. Também não é gravado em disco.

Ajudantes: `glass_panel` (sombra + vidro + linha fina), `glass_capsule_fill` (botão "de vidro" sem desfoque, só
preenchimento e brilho de borda).

## 3. Ícones

### De onde vem o ícone de um app

`icon_for(app, tamanho)` em [kernel/ui/icons.c](../../../kernel/ui/icons.c) devolve uma superfície pronta, com cache de
256 entradas por app, tamanho (8 a 256) e tema. Calendário e Relógio têm chave de tempo: o ícone muda com o dia (e o
minuto, no Relógio). A ordem de procura é:

1. ícone posto em tempo de execução por um app do macOS (`setApplicationIconImage:`);
2. ícone do bundle (`.icns`) de um app do macOS, se o mOS conseguir ler (`macho_bundle_icon`); o motor Chromium do
   Horizonte usa o ícone do Horizonte;
3. `tahoe_icon` em [kernel/ui/icons_tahoe.c](../../../kernel/ui/icons_tahoe.c): para os `exec` que estão na tabela,
   carrega `/Sistema/Biblioteca/Icones/<exec>-<px>.png` com o menor tamanho ≥ o pedido (16 a 256; Calendário e
   Relógio usam `-base` e desenham dia/hora por cima). Se o PNG faltar, desenha o vetor de reserva da mesma tabela;
4. `app_t.draw_icon`, o desenho vetorial do próprio app.

Ícones que não são quadrados arredondados (redondos, recortados) são reduzidos sobre uma placa clara ou escura.

### A arte

Os 48 apps registrados têm arte raster original em `assets/icones/originais/` e nomes em
`assets/icones/catalogo.json`. Os PNGs em vários tamanhos (`assets/icones/png/`, 16 a 1024 e @2x) **não estão no
git**: são gerados com `python3 tools/exportar-icones.py`. Só os tamanhos pequenos vão para a imagem do sistema. O
processo, os testes e o histórico (o git foi reescrito para tirar os PNGs) estão em [../../icones.md](../../icones.md).
Pela regra do projeto, nenhuma arte da Apple entra no repositório.

Glifos monocromáticos (logo, pasta, documento, disco, Lixeira, ícones da barra) são vetoriais, em `icons.c`.

### Verificações

| Teste | O que confere | Onde roda |
|---|---|---|
| `tools/verificar-icones.py` | catálogo = registro (`all_apps` em `registry.c`) = tabela de `icons_tahoe.c`; originais e bases dinâmicas; variantes PNG | à mão (precisa de Pillow e de `assets/icones/png/` gerado) |
| `tools/test-icones-png.c`, `tools/test-icones-dinamicos.c` | decodificação e ícones de Calendário/Relógio | à mão; ver [../../icones.md](../../icones.md) |

Consequência para quem cria um app novo: se o `exec` não entrar no catálogo, nos originais e na tabela de
`icons_tahoe.c`, o app funciona com o `draw_icon` próprio, mas `verificar-icones.py` falha. Ver
[como-escrever-um-app-nativo.md](como-escrever-um-app-nativo.md).
