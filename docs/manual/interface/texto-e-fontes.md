# Texto e fontes

O kernel tem o próprio leitor e rasterizador de fontes: [kernel/gfx/font.c](../../../kernel/gfx/font.c) (TrueType
`glyf`) mais `kernel/gfx/font_cff.inc` (OpenType CFF). A API de texto está em
[kernel/include/gfx.h](../../../kernel/include/gfx.h). É isso que desenha todo texto do desktop e dos apps nativos.
O texto dos apps do macOS (CoreText, AppKit) vive no userland e pede ao kernel só tabelas e glifos raster
(`GUI_FONT`, seção 5); a parte do userland está em [../../graficos-texto-imagens.md](../../graficos-texto-imagens.md).

| Recurso | Estado | Onde |
|---|---|---|
| Inter em 4 pesos embutida no kernel | implementado | `kernel/arch/assets.S` (`.incbin` de `assets/fonts/Inter-*.ttf`, licença SIL OFL) |
| `cmap` formatos 4 e 12, `hmtx`, contornos `glyf` com glifos compostos | implementado | `font.c` |
| CFF (contornos cúbicos) | implementado | `font_cff.inc` |
| Kerning por pares do `GPOS` | implementado | `gpos_kern`, `kern_cache_lookup` |
| Antisserrilhado em tons de cinza com correção de gama | implementado | `raster_into` (expoente 0,78) |
| Fonte de reserva para CJK, hangul, kana | implementado; depende de o arquivo estar na imagem | `font_load_fallback` |
| *Hinting*, subpixel (LCD), ligaduras, `GSUB`, texto bidirecional, *shaping* complexo | **não existe** no kernel | — |

## 1. Pesos e tamanhos

`font_get(peso)` com `FONT_REGULAR`, `FONT_MEDIUM`, `FONT_SEMIBOLD` ou `FONT_BOLD`. Tamanho é `float` em pixels; os
padrões da interface são `FONT_UI` (13) e `FONT_SMALL` (11). No boot o log diz
`Fontes: Inter (N glifos, M pares de kerning)`.

O kerning é pré-calculado no carregamento para os pares ASCII imprimíveis (95 × 95), ordenado e buscado por busca
binária; fora disso, `gpos_kern` lê o `GPOS` direto.

## 2. Desenhar e medir

| Função | Uso |
|---|---|
| `text_draw(s, f, tam, x, linha_de_base, cor, txt)` | desenha UTF-8; devolve a largura |
| `text_draw_n` | idem, com limite de bytes |
| `text_draw_center(s, f, tam, rect, cor, txt)` | centraliza num retângulo |
| `text_draw_ellipsis(s, f, tam, x, base, largura_máx, cor, txt)` | corta com "…" |
| `text_wrap(s, f, tam, rect, altura_linha, cor, txt, desenhar)` | quebra por palavras; com `desenhar = false` só mede (devolve a altura) |
| `text_width`, `text_width_n` | largura em pixels |
| `text_ascent`, `text_descent` | métricas da face no tamanho |
| `text_index_at(f, tam, txt, px)` | índice do byte sob uma coordenada (cursor de texto) |
| `utf8_decode`, `utf8_encode`, `utf8_prev`, `utf8_next` | utilidades de UTF-8 |

O `y` é a **linha de base**, não o topo. Para centralizar verticalmente numa altura `h`, o código do window server usa
`base = (h - (ascent + descent)) / 2 + ascent`.

## 3. Cache de glifos

Cada glifo é rasterizado uma vez por (código, tamanho × 4, fonte) e guardado numa tabela de 4096 *buckets*
encadeados (`GCACHE`). Não há despejo: o cache só cresce durante a sessão. Tamanhos fracionários diferentes em um
quarto de pixel geram entradas diferentes, então animar o tamanho de um texto enche o cache.

## 4. Fonte de reserva

Quando a Inter não tem o glifo e o código é ≥ 0x80, `fallback_for` usa a fonte de reserva, carregada da primeira
destas que existir: `/System/Library/Fonts/mOS-CJK.ttf`, `/Sistema/Fontes/mOS-CJK.ttf`,
`/System/Library/Fonts/DroidSansFallbackFull.ttf`, `/System/Library/Fonts/DroidSansFallback.ttf`,
`/Library/Fonts/mOS-CJK.ttf`. O log diz `Fontes: fallback <caminho> (N glifos)`. Sem nenhuma delas, o glifo que falta
sai vazio. `font_has_glyph` responde se o texto tem como ser desenhado.

## 5. Fontes dos apps do macOS (`GUI_FONT`)

[kernel/compat/guisys.c](../../../kernel/compat/guisys.c) expõe a mesma máquina aos processos de usuário:

| Operação | Efeito |
|---|---|
| `GF_TABLE` | copia uma tabela da face (até 8 MiB) |
| `GF_CMAP`, `GF_ADVANCE`, `GF_METRICS` | glifo de um código, avanço, métricas |
| `GF_RASTER` | glifo raster já com gama |
| `GF_REGISTER` | registra uma fonte do app (id a partir de `FONT_USER_BASE` = 32, até `FONT_USER_MAX` = 48 fontes e 32 MiB no total) |

O peso `FONT_FALLBACK_WEIGHT` (16) escolhe a fonte de reserva. Uma fonte registrada passa antes por `font_sane`
(`glyph_sane`, `cmap_sane`, limites de cada tabela); uma fonte idêntica já registrada devolve o mesmo id. Nas fontes de
app o kernel não lê o `GPOS`: o kerning delas é feito pelo próprio app.
