# Compositor e primitivas gráficas

O mOS não usa GPU para desenhar a interface. Tudo é feito pela CPU em [kernel/gfx/gfx.c](../../../kernel/gfx/gfx.c)
(primitivas, sombra, vidro, cópia para a tela), com SSE2 e com as linhas divididas entre os núcleos. O window server
([kernel/ui/wm.c](../../../kernel/ui/wm.c), `wm_compose`) decide **o que** recompor a cada quadro; o `gfx.c` decide
**como** pintar.

| Peça | Onde | Estado | Evidência |
|---|---|---|---|
| Superfícies ARGB, retângulos, círculos, cápsulas, gradientes, mistura | [kernel/include/gfx.h](../../../kernel/include/gfx.h), `gfx.c` | implementado | é o que desenha toda tela no QEMU |
| Dano por retângulos e composição por região | `wm.c` `wm_damage`, `wm_compose` | implementado | QEMU (todo boot) |
| Divisão das linhas entre núcleos | `gfx.c` `par_rows` sobre `par_for` de [kernel/arch/smp.c](../../../kernel/arch/smp.c) | implementado | log `bench:` do autoteste (abaixo) |
| Cache de sombra `gfx_shadow_cached` | `gfx.c` | implementado e testado | teste de host `tools/compositor_bench_host.c` |
| Vidro `gfx_glass` com cache | `gfx.c` | implementado e testado | mesmo teste de host |
| Ritmo de quadro pelo HPET no período do monitor | [kernel/ui/desktop.c](../../../kernel/ui/desktop.c) `desktop_run` | implementado | QEMU; vsync real ver [../drivers/video-e-gpu.md](../drivers/video-e-gpu.md) |
| Aceleração por GPU da composição | — | **não existe** | — |

## 1. Superfícies e primitivas

`surface_t` ([gfx.h](../../../kernel/include/gfx.h)) é um bloco de pixels `u32` ARGB com `w`, `h`, `stride` e um
retângulo de recorte (`surface_clip`, `surface_reset_clip`). Cada janela tem a sua (`window_t.surf`), e a tela inteira
é `g_screen`, um *backbuffer* em RAM do tamanho do arranjo de monitores (`fb_init`).

As primitivas principais, todas em `gfx.c`:

- preenchimento e mistura: `gfx_fill`, `gfx_blend` (superfície sobre superfície com alfa global),
  `gfx_blit_scaled` (usado nas animações de abrir/fechar);
- formas com antisserrilhado: `gfx_round_rect`, `gfx_circle`, linhas e caminhos, por um rasterizador de área
  (`raster_line`/`raster_finish`, no estilo do *font-rs*: acumula cobertura por célula e integra por linha);
- desfoque: `blur3` (três passadas de caixa, que aproximam um gaussiano), paralelo por linhas;
- sombra: `gfx_shadow` e `gfx_shadow_cached`;
- vidro: `gfx_glass`, `gfx_specular_rim` (o brilho da borda).

### Divisão entre núcleos

`par_rows` só acorda os outros núcleos quando compensa: `par_worth` exige pelo menos 8 linhas, 20 000 pixels
(`PAR_MIN_PX`) e mais de um núcleo. O grão é `linhas / (núcleos × 4)`, no mínimo 2 linhas. Por baixo está o `par_for`
de [kernel/arch/smp.c](../../../kernel/arch/smp.c): se os APs ainda não subiram, se o paralelismo está desligado
(`par_off`) ou se outro `par_for` já está rodando (`par_lock`), o trabalho inteiro roda serial no núcleo que chamou.
Por isso um `par_for` aninhado não trava, só não paraleliza.

## 2. Sombra em cache

A sombra de uma janela parada é sempre a mesma máscara (só muda a posição). `gfx_shadow_cached` guarda a máscara
com a chave `(w, h, raio, desfoque, alfa, deslocamento)` em até 16 entradas (`SHADOW_CACHE_N`) e 48 MiB
(`SHADOW_CACHE_BYTES`). Para cada linha a entrada guarda onde começa e termina o trecho zerado (`z0`/`z1`), e só o
anel com sombra é misturado; o miolo, coberto pela janela, é pulado.

O `wm_compose` usa a versão em cache só quando a janela está opaca (`alpha == 255`); durante um *fade* o alfa muda a
cada quadro e o cache só giraria, então ele chama `gfx_shadow` direto.

**Testado:** `tools/compositor_bench_host.c` compila o `gfx.c` real no host e confere pixel a pixel que a sombra em
cache é igual à direta em 4 recortes, frio e quente (`ok sombra em cache igual à direta (4 recortes, frio e quente)`).
O [README](../../../README.md) registra, nesse teste, sombras de 4 janelas a 1440×900 em 1 núcleo: ~11 ms direto e
~1,5 ms em cache (gcc/clang/zig no Linux, 15 nov.), e 0 pixels de diferença contra a `main` numa sessão do QEMU com
Lembretes e Calculadora. O `tools/build.sh` roda o teste; o `build.ps1` não (o teste é pulado em host que não é x86,
porque o `gfx.c` usa SSE).

## 3. Vidro

`glass_t` ([gfx.h](../../../kernel/include/gfx.h)) descreve um material: `blur`, `saturation`, `tint`, `refract`,
`bezel`, `rim`, `sheen`, `opacity`, `chroma`. `gfx_glass` lê o que já está pintado atrás do retângulo (mais a margem
`GLASS_REACH`), reduz pela metade, desfoca, satura, aplica a tinta e devolve com borda e brilho (`glass_render`).
Os materiais prontos (barra de menus, Dock, menus, barra lateral, controles, widgets) estão em
[kernel/ui/theme.c](../../../kernel/ui/theme.c), ver [temas-e-icones.md](temas-e-icones.md).

O resultado também tem cache: 8 entradas (`GLASS_CACHE_N`), 32 MiB, chave com um hash de 64 bits do fundo lido, da
geometria e do `glass_t`. Se nada atrás mudou (cursor piscando, digitação, botão sob o mouse), o vidro é só copiado.
Áreas menores que 4096 px ou maiores que 8 MiB não entram no cache.

Como o vidro lê o fundo, uma região suja que toca um vidro precisa cobri-lo inteiro, senão o desfoque leria pixels do
quadro anterior. `expand_for_glass` em `wm.c` faz isso (até 6 iterações, fundindo regiões que se sobrepõem).

**Testado:** o mesmo teste de host confere `ok vidro em cache igual ao calculado` e `ok fundo mudado recalcula o
vidro`, e imprime `bench: vidro 220x600: calculado … ms, em cache … ms`. O README registra ~13 ms calculado e ~0,9 ms
em cache para uma barra lateral de 220×600, sem dizer a máquina.

## 4. O caminho de um quadro

```mermaid
flowchart TD
    A["Algo muda: app chama wm_invalidate, janela move, cursor anda, animação"] --> B["wm_damage(rect): funde com um retângulo sujo existente<br/>se a união desperdiça até 4096 px; até 32 retângulos"]
    B --> C["desktop_run: chegou a hora do quadro na grade do HPET"]
    C --> D["wm_compose"]
    D --> E["repinta janelas com needs_paint (paint_window chama o paint do app)"]
    E --> F["expand_for_glass: região que toca vidro cobre o vidro inteiro"]
    F --> G["para cada retângulo sujo, com recorte nele"]
    G --> G1["fundo: papel de parede, widgets, ícones da mesa"]
    G1 --> G2["prévia de encaixe"]
    G2 --> G3["janelas de baixo para cima: sombra (em cache se opaca),<br/>vidro da barra lateral, mistura da superfície"]
    G3 --> G4["faixa do Stage Manager"]
    G4 --> G5["sobreposições do desktop: Dock, barra de menus, menus,<br/>notificações, Central de Controle, Spotlight, login, assistente…"]
    G5 --> G6["cursor"]
    G6 --> H["fb_flush de cada retângulo"]
    H --> I{"gpu_present aceita?<br/>(virtio-gpu, AMD com buffer duplo)"}
    I -->|sim| J["apresentado pelo driver"]
    I -->|não| K["gpu_vsync_wait e cópia pela CPU para o framebuffer do UEFI<br/>(memcpy se BGR, troca de canais se RGB), em paralelo por linhas"]
```

Detalhes que o diagrama resume, todos em `wm_compose`:

- a janela com foco tem sombra maior (desfoque 40, deslocamento 16) que as outras (desfoque 22, deslocamento 7, mais
  uma sombra de contato de desfoque 3);
- em Mission Control o quadro é diferente: `mc_draw` desenha as miniaturas;
- na troca de Space o quadro novo é composto inteiro e depois deslizado (`space_slide_frame`);
- janelas que só pedem animação (`ui.repaint`, cursor de texto piscando) são repintadas a no máximo ~60 por segundo.

O framebuffer do UEFI mostra só a saída 0 do arranjo (`display_scanout(0)`); vários monitores dependem de um driver
que aceite `gpu_present`. Arranjo, espelhamento e identificação de monitores (`display_*`, até `MAX_DISPLAYS` = 4)
estão em `gfx.c` e são gravados por `layout_save`.

## 5. Ritmo de quadro

O laço principal (`desktop_run` em [kernel/ui/desktop.c](../../../kernel/ui/desktop.c)) lê até 64 eventos de entrada,
atende rede, USB, ACPI, áudio e gravação em disco, roda o `tick` dos apps e então compõe:

- com HPET, numa grade de nanossegundos no período do monitor (`gpu_refresh_hz`: Hz medido pelo vsync da AMD ou da
  Intel, ou pela porta VGA; sem medição, 60 Hz; só vale entre 30 e 240). Se atrasou mais de um período, a grade é
  reiniciada em vez de compor quadros seguidos para "alcançar";
- sem HPET, no mínimo 16 ms entre quadros pelo PIT;
- entre um quadro e outro, `hlt`.

Antes da cópia, `fb_flush` chama `gpu_vsync_wait`. Qual fonte de vsync liga em cada placa, e o que já foi visto
funcionando, está em [../drivers/video-e-gpu.md](../drivers/video-e-gpu.md) seção 3. No QEMU com `-vga std` a medição
da porta VGA reprova e a cópia não espera ([README](../../../README.md), "Ritmo de quadro").

## 6. Números

Só os que têm registro:

| Medida | Valor | Fonte |
|---|---|---|
| Sombras de 4 janelas, 1440×900, 1 núcleo | ~11 ms direto, ~1,5 ms em cache | README, teste de host, 15 nov. |
| Vidro de 220×600 | ~13 ms calculado, ~0,9 ms em cache | README (máquina não registrada) |
| Quadro em tela cheia, 1 núcleo × N núcleos | ~2,3× em 4 núcleos | README, que atribui o número ao log `bench:` do `build.ps1 -Tests` e diz que não foi remedido |

A linha do autoteste no log serial é `bench: quadro em tela cheia WxH: X us com 1 núcleo, Y us com N núcleos`; ela só
sai quando a imagem tem o marcador `/Sistema/Programas/.autoteste`.

Para medir de novo no host, o comando está no topo de
[tools/compositor_bench_host.c](../../../tools/compositor_bench_host.c); a saída inclui
`bench: N quadros 1440x900, 1 núcleo, ms/quadro: fundo …, sombras diretas …, sombras em cache …, vidro …, janelas …`.
