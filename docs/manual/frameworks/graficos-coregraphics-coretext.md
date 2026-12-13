# Gráficos: CoreGraphics, CoreText, ImageIO, CoreAnimation e afins

Este arquivo cobre a pilha 2D do mOS:

- CoreGraphics (Quartz 2D) e PDF;
- ColorSync;
- CoreText e fontes;
- ImageIO;
- QuartzCore/CoreAnimation;
- IOSurface e CoreVideo;
- PDFKit, CoreImage e QuickLook.

Também explica como o `drawRect:` de uma `NSView` vira pixels.

Assuntos que ficam em outros arquivos:

- o lado AppKit (janela, lote de desenho, eventos): [appkit-e-janelas.md](appkit-e-janelas.md);
- Metal, OpenGL, `CAMetalLayer` e `CVMetalTextureCache`: [metal-e-opengl.md](metal-e-opengl.md);
- o compositor do kernel: [../interface/compositor.md](../interface/compositor.md);
- o carregador e o runtime ObjC: [../compatibilidade/README.md](../compatibilidade/README.md);
- o estado dos apps de terceiros: [estado-dos-apps.md](estado-dos-apps.md).

O mOS não contém código, fontes, ícones nem imagens da Apple. As fontes que acompanham o sistema são a Inter e a
JetBrains Mono, as duas sob a licença SIL OFL, e a família Noto Sans, também OFL. "Mac" e "macOS" são marcas da Apple.

## Como ler este arquivo

- **implementado**: o código existe (arquivo citado).
- **testado (host)**: um teste de host passou. Há dois tipos de registro:
  - **rodado em 2026-12-13**: rodei de novo num host macOS arm64 (Apple clang 21), no commit `fed955d2`, com o
    comando do topo do arquivo de teste;
  - **registrado**: o placar está em [docs/graficos-texto-imagens.md](../../graficos-texto-imagens.md), com os PRs de
    15 e 16 nov. 2026. Esses testes usam PIL, poppler ou LittleCMS como referência. Essas ferramentas não estavam no
    host em 2026-12-13, então não foram reexecutados.
- **stub**: a API responde mas não faz o trabalho; a tabela diz o que ela devolve.
- **não testado**: implementado sem teste de host e sem registro na VM.

O próprio [docs/graficos-texto-imagens.md](../../graficos-texto-imagens.md) diz: "nada disso rodou dentro do mOS".
Este arquivo não encontrou registro posterior de teste desta pilha dentro da VM. A exceção é indireta: o Postico abre
no QEMU, segundo o commit `657e3b07` (ver [appkit-e-janelas.md](appkit-e-janelas.md)).

## 1. Tudo é CPU

O mOS não tem driver de GPU para desenho 2D. O comentário de [kernel/gfx/gfx.c](../../../kernel/gfx/gfx.c) diz que
"a 'GPU' é o conjunto de núcleos da CPU". O kernel divide as linhas entre os núcleos (`par_for`, em
[kernel/arch/smp.c](../../../kernel/arch/smp.c)) e usa SSE2. No userland, CoreGraphics, CoreText, ImageIO, CoreAnimation e CoreImage são
código C ou ObjC que escreve em buffers ARGB na memória do processo. Nada disso usa Metal nem OpenGL.

## 2. Como o `drawRect:` vira pixels

Uma `NSView` pode chegar à tela por três caminhos:

```mermaid
flowchart LR
    subgraph app["processo do app (libSystem)"]
        V["drawRect: da NSView<br/>NSBezierPath, NSImage, NSString,<br/>CGContext da janela"] --> LOTE["lote GC_*<br/>(appkit.c)"]
        CA["CALayer / CAShapeLayer / CATextLayer<br/>drawInContext: / drawLayer:inContext:"] --> BM["CGBitmapContext<br/>sobre IOSurface"]
        BM --> ACH["quartzcore.c achata a<br/>árvore em ARGB"]
        ACH -->|"GC_IMAGE em faixas"| LOTE
        OFF["lockFocus, cacheDisplayInRect:,<br/>dataWithPDFInsideRect:"] --> REP["appkit_gcreplay.c<br/>reproduz o lote num CGContext"]
    end
    LOTE -->|"GUI_DRAW + GUI_PRESENT"| K["kernel: guisys.c rasteriza<br/>com gfx_* e a Inter do kernel"]
    K --> WM["wm.c compõe e<br/>fb_flush"]
```

1. **O lote vetorial.** Para o `drawRect:` comum, o AppKit não usa o rasterizador do CoreGraphics. Cada chamada vira
   um comando no lote: `GC_FILL`, `GC_POLY`, `GC_TEXT`, `GC_IMAGE`, `GC_GRAD`... O kernel rasteriza o lote em
   [kernel/compat/guisys.c](../../../kernel/compat/guisys.c). O texto também é do kernel: o app mede com
   `GUI_MEASURE` e manda `GC_TEXT`, e o kernel desenha com a Inter de
   [kernel/gfx/font.c](../../../kernel/gfx/font.c). Detalhes, limites e o diagrama completo estão em
   [appkit-e-janelas.md](appkit-e-janelas.md), seção 3.
2. **Camadas.** Uma view com `CALayer` tem a árvore achatada em ARGB por
   [quartzcore.c](../../../userland/libsystem/quartzcore.c). O resultado vai no mesmo lote como `GC_IMAGE`. O conteúdo
   desenhado por `drawInContext:` usa um `CGBitmapContext` de verdade, com todo o CoreGraphics.
3. **Fora da tela.** `lockFocus` e afins gravam o lote e o reproduzem num `CGContext` de bitmap ou PDF
   ([appkit_gcreplay.c](../../../userland/libsystem/appkit_gcreplay.c)).

**Consequência prática.** O `CGContext` que um `drawRect:` recebe é o contexto da janela, não um `CGBitmapContext`.
Nesse contexto, caminhos, cores, retângulos e recorte funcionam. `CGContextDrawImage`, `CGContextTranslateCTM`,
`CGContextScaleCTM`, `CGContextDrawLinearGradient`, `CGContextDrawRadialGradient`, `CTLineDraw` e `CTFontDrawGlyphs`
não desenham nada nele, porque exigem `CGK_BM` em [coregraphics.c](../../../userland/libsystem/coregraphics.c).
Quem precisa disso desenha num `CGBitmapContext` e passa a imagem para a janela, ou usa as classes do AppKit
(`NSImage`, `NSGradient`, `NSAttributedString`).

## 3. CoreGraphics

### Arquivos

Contagem de 2026-12-13, todos em [userland/libsystem](../../../userland/libsystem):

| Grupo | Arquivos | Linhas |
|---|---|---|
| Núcleo CG: `coregraphics.c`, `coregraphics_*.inc`, `cg_*.c/.inc/.h`, `cgimage_crop.c`, `cgevent.c`, `cgtap.c`, `cgdisplay.c`, `cgdisplaystream.c`, `gradient_core.c`, `bezier_core.c` | 19 | 8.818 |
| PDF: `cgpdf*.c`, `pdf_*.c`, `pdf_*.inc` | 12 | 6.474 |
| ColorSync e CMS: `colorsync.c`, `colorsync_cf.inc`, `cms.c`, `cms_core.inc` | 4 | 2.277 |

### O que está implementado

| Parte | Arquivo | Notas |
|---|---|---|
| Geometria, `CGAffineTransform`, `CGPath` (objeto ObjC) | [coregraphics.c](../../../userland/libsystem/coregraphics.c) | |
| `CGBitmapContext` | `coregraphics.c` (`CGBitmapContextCreate`), [cg_pixel.inc](../../../userland/libsystem/cg_pixel.inc) | só-alfa, cinza 8 e 16, cinza+alfa, RGB 32 bpp nas 8 combinações, RGB 555, RGBA 16 bpc, RGBA float, CMYK 8 |
| `CGImage` | `coregraphics.c`, `cg_pixel.inc`, [cgimage_crop.c](../../../userland/libsystem/cgimage_crop.c) | 1/2/4/5/8/16 bits e float 32; cinza, RGB, CMYK e indexado; `decode`; máscaras; recorte |
| Rasterização de caminho, traço, tracejado | [cg_raster.c](../../../userland/libsystem/cg_raster.c), [coregraphics_bm.inc](../../../userland/libsystem/coregraphics_bm.inc) | regras não nula e par-ímpar, antisserrilhado |
| Os 28 `CGBlendMode`, com a numeração da Apple | [cg_blend.h](../../../userland/libsystem/cg_blend.h) | |
| Gradientes, `CGShading`, `CGFunction`, gradiente cônico | `coregraphics_bm.inc`, [gradient_core.c](../../../userland/libsystem/gradient_core.c) | |
| Sombra, `ClipToMask`, padrões, camadas de transparência, `CGLayer` | `coregraphics_bm.inc` | |
| Texto no `CGContext` (`ShowGlyphs*`, `ShowText*`, 8 modos de desenho de texto) | [cg_more.inc](../../../userland/libsystem/cg_more.inc) | contornos do CoreText |
| Operações booleanas de `CGPath` (união, interseção...) | [cg_pathbool.c](../../../userland/libsystem/cg_pathbool.c) | |
| `CGDataProvider`, `CGDataConsumer` | `coregraphics.c`, [cg_consumer.c](../../../userland/libsystem/cg_consumer.c) | |
| Leitor de PDF e API `CGPDF*` | [cgpdf.c](../../../userland/libsystem/cgpdf.c), [pdf_core.c](../../../userland/libsystem/pdf_core.c), `pdf_*.inc` | xref clássica e em stream, incremental, reparo; filtros Flate, LZW, ASCIIHex, ASCII85, RunLength; cifra padrão R2 a R6 (RC4 e AES) |
| Desenho de página PDF (`CGContextDrawPDFPage`) | [cgpdf_draw.c](../../../userland/libsystem/cgpdf_draw.c) | fontes TrueType, CFF e Type3, imagens, shadings, grupos e blend |
| `CGPDFContext` (gravar PDF) e regravação | [coregraphics_pdf.inc](../../../userland/libsystem/coregraphics_pdf.inc), [pdf_write.c](../../../userland/libsystem/pdf_write.c) | texto como fonte embutida, PDF/A-2B, cifra RC4 |
| Tela: `CGDisplay*`, `CGMainDisplayID` | [cgdisplay.c](../../../userland/libsystem/cgdisplay.c) | uma tela, id 1, 60 Hz, 96 dpi, sRGB |
| `CGEvent`, event taps, `CGDisplayStream` | [cgevent.c](../../../userland/libsystem/cgevent.c), [cgtap.c](../../../userland/libsystem/cgtap.c), [cgdisplaystream.c](../../../userland/libsystem/cgdisplaystream.c) | uso por agentes em [computer-use.md](computer-use.md) |

Limites registrados em [docs/graficos-texto-imagens.md](../../graficos-texto-imagens.md):

- `CGFontCreateCopyWithVariations` devolve os mesmos contornos (o kernel desenha a instância padrão);
- `CGFontCanCreatePostScriptSubset` responde não;
- a intenção de renderização não muda os pixels.

[docs/stubs.md](../../stubs.md) lista 19 stubs do overlay Swift de CoreGraphics e 2 em `cgdisplay.c`.

### ColorSync e gestão de cor

[colorsync.c](../../../userland/libsystem/colorsync.c) e [cms.c](../../../userland/libsystem/cms.c) leem perfis
ICC v2 e v4 e gravam perfis ICC v2. Fazem conversão por matriz e curva e por tabela (A2B0/1/2, interpolação tetraédrica). Trazem
perfis próprios: sRGB, Display P3, Adobe RGB, BT.709/2020/2100 PQ e HLG, ACEScg, ROMM, Lab, cinza e CMYK genérico.
Esses perfis são gerados pelo código do mOS, não copiados da Apple. Os espaços de cor do CG e o `NSColorSpace` (ver
[appkit-e-janelas.md](appkit-e-janelas.md), seção 12) usam esse código. A tela sempre informa sRGB.

## 4. CoreText e fontes

### Fontes

| Fonte | Onde | Uso |
|---|---|---|
| Inter Regular, Medium, SemiBold, Bold (OFL) | embutida no kernel a partir de [assets/fonts](../../../assets/fonts) | fonte do sistema: texto do lote `GC_TEXT`, tabelas e raster do CoreText por `GUI_FONT`; só latim, grego e cirílico |
| JetBrains Mono (OFL) | [root/mOS/Sistema/Biblioteca/Fontes](../../../root/mOS/Sistema/Biblioteca/Fontes) | atende pedidos de Menlo e afins pelo CoreText ([fontmono.c](../../../userland/libsystem/fontmono.c)); o texto nativo do AppKit (lote) continua na Inter |
| Noto Sans Arabic, Hebrew (`.ttf`) e SC, JP, KR (`.otf`) (OFL) | mesma pasta | reserva (fallback) para árabe, hebraico e CJK: [coretext.c](../../../userland/libsystem/coretext.c) as registra no kernel (`GF_REGISTER`) na primeira vez que faltam; para Han, a ordem segue o idioma (ja → JP, ko → KR, resto → SC) |

O rasterizador do kernel ([kernel/gfx/font.c](../../../kernel/gfx/font.c)) lê TrueType (`glyf`) e OpenType CFF. Uma
fonte registrada pode ter até 8 MiB e recebe um id entre 32 e 79
([compat_gui.h](../../../kernel/include/compat_gui.h)). A maior Noto, a SC, tem 8.331.336 bytes, ou seja, cabe.

### API

| Parte | Arquivo | Notas |
|---|---|---|
| `CTFont` | [coretext.c](../../../userland/libsystem/coretext.c) | é o mesmo objeto que o `NSFont` do AppKit, como no macOS; tabelas sfnt e glifos vêm do kernel (`GUI_FONT`) |
| Métricas e contornos (`CTFontCreatePathForGlyph`) | [ct_outline.c](../../../userland/libsystem/ct_outline.c) | métricas tiradas das tabelas `hhea`, `OS/2`, `post` e `head` |
| Quebra UAX #14, grafemas UAX #29, bidi UAX #9 | [ct_layout.c](../../../userland/libsystem/ct_layout.c) | pela ICU do mOS (libicucore); sem ICU, regras simplificadas |
| `CTLine`, `CTRun`, `CTTypesetter` | `coretext.c` | |
| `CTFramesetter`, `CTFrame`, `CTParagraphStyle` (18 especificadores), tabulações, `CTRunDelegate`, ruby | [coretext_frame.inc](../../../userland/libsystem/coretext_frame.inc) | |
| Nomes, descritores, coleções, gerenciador de fontes | [coretext_fonts.inc](../../../userland/libsystem/coretext_fonts.inc) | |
| Estilos de texto | [ct_textstyle.c](../../../userland/libsystem/ct_textstyle.c) | |
| `CTFontDrawGlyphs`, `CTLineDraw` | `coretext.c` | pintam em `CGBitmapContext` e em PDF; **no contexto da janela não pintam** (seção 2) |

Sem o kernel (no host de teste), o CoreText cai num modelo simples: o glifo é o código do caractere e o avanço é
0,55 em. É o que o cabeçalho de `coretext.c` descreve.

## 5. ImageIO

[imageio.c](../../../userland/libsystem/imageio.c) e os `iio_*` (12 arquivos, 5.231 linhas em 2026-12-13) implementam
`CGImageSource`, `CGImageDestination`, `CGImageMetadata` e XMP
([iio_xmp.c](../../../userland/libsystem/iio_xmp.c), [imageio_meta.inc](../../../userland/libsystem/imageio_meta.inc)).
As listas de tipos estão em [iio_core.inc](../../../userland/libsystem/iio_core.inc), linhas 168–171:

| Formato | Lê | Grava |
|---|---|---|
| PNG (`public.png`) | sim, inclusive APNG | sim, com várias imagens (APNG) |
| JPEG (`public.jpeg`) | sim | sim |
| GIF (`com.compuserve.gif`) | sim, animado | sim, com várias imagens |
| TIFF (`public.tiff`) | sim | sim, com várias imagens |
| BMP (`com.microsoft.bmp`) | sim | sim |
| ICO e CUR (`com.microsoft.ico`, `.cur`) | sim | não |
| WebP (`org.webmproject.webp`) | sim (sem perda, com perda, animado); usa [kernel/web/webp.c](../../../kernel/web/webp.c) por [iio_webp.c](../../../userland/libsystem/iio_webp.c) | não |
| HEIC/HEIF, AVIF, JPEG 2000 | não | não |

HEIC e AVIF estavam planejados como "passo 3" em [docs/graficos-texto-imagens.md](../../graficos-texto-imagens.md),
mas esse passo não foi feito (o passo 3 que entrou foi o de CGContext). `mos_img_decode` (em `iio_core.inc`) é a
porta de entrada que CoreGraphics, PDF, CoreImage e AVFoundation usam. Ela decodifica todos os formatos de leitura
da tabela.

Fora do ImageIO, o AppKit e o kernel têm outro decodificador: `GUI_DECODE_IMAGE` usa o motor web
([kernel/web/image.c](../../../kernel/web/image.c): PNG, JPEG, GIF, BMP, PPM, WebP, SVG). É ele que atende
`NSImage` (ver [appkit-e-janelas.md](appkit-e-janelas.md), seção 8).

## 6. QuartzCore e CoreAnimation

| Arquivo | Linhas (2026-12-13) | Conteúdo |
|---|---|---|
| [quartzcore.c](../../../userland/libsystem/quartzcore.c) | 1.704 | `CALayer`, composição em software, `CATransaction`, `CAContext`/`CALayerHost`, transform 3D, réplicas, emissor, `CARenderer` |
| [coreanimation.c](../../../userland/libsystem/coreanimation.c) | 1.552 | animações explícitas, `CAShapeLayer`, `CAGradientLayer`, `CATextLayer`, `CATiledLayer`, `CADisplayLink`, `NSValue` com structs |
| [caemit.c](../../../userland/libsystem/caemit.c) | 106 | simulação de partículas do `CAEmitterLayer` |
| [caconstraint.c](../../../userland/libsystem/caconstraint.c) | 163 | `CAConstraintLayoutManager` |
| [catransform_inv.c](../../../userland/libsystem/catransform_inv.c) | 30 | `CATransform3DInvert` |

Os cinco arquivos somam 3.555 linhas.

### O que funciona

- **Composição.** `quartzcore.c` achata a árvore no buffer da área visível da view. Suporta bounds, position,
  anchorPoint, `transform` e `sublayerTransform`, `geometryFlipped`, ordem por `zPosition`, hidden, opacity,
  `masksToBounds`, fundo, borda, cantos, sombra e máscara. O `contents` pode ser `IOSurface`, `CGImage` ou `NSImage`,
  com `contentsRect`, `contentsScale` e `contentsGravity`.
- **Transform 3D com perspectiva.** O pixel da tela volta ao plano do layer pela inversa da homografia
  (`quartzcore.c`, linha 915). A perspectiva (`m34`) do pai vale para os filhos.
- **`CAReplicatorLayer`.** Desenha `instanceCount` réplicas com `instanceTransform`, mais o tom e o alfa por instância
  (linha 945).
- **`CAEmitterLayer`.** Partículas simuladas em `caemit.c`, inclusive o modo aditivo (linha 985).
- **`CATiledLayer`.** Desenha bloco por bloco, pelo `tileSize` em pixels (`coreanimation.c`, linha 1246).
- **Animações explícitas.** `addAnimation:forKey:` anima de verdade: um animador a 60 Hz calcula o valor a cada quadro
  e o aplica pelo setter. Funciona com `CABasicAnimation`, `CASpringAnimation`, `CAKeyframeAnimation` (inclusive por
  caminho), `CAAnimationGroup` e `CATransition`, com duração, `beginTime`, `speed`, repetição, autoreverse,
  `fillMode` e os delegates.
- **Layers desenhados.** `CAShapeLayer`, `CAGradientLayer` (axial, radial, cônico) e `CATextLayer` são desenhados num
  `IOSurface` BGRA pré-multiplicado, que vira o `contents`.
- **Entre processos.** Um layer publicado num `CAContext` é mostrado por um `CALayerHost` em outro processo. O dono
  achata a árvore em memória compartilhada (`MACH_VM_CA_*`), e o host redesenha quando a geração muda. É o caminho do
  processo de GPU do Chromium.
- **`CARenderer`.** Desenha a árvore num buffer ARGB (`quartzcore.c`, linha 1253).

### O que não funciona

| Recurso | Estado |
|---|---|
| Animações implícitas | **não há**. `actionForKey:` e `defaultActionForKey:` devolvem `nil` e `presentationLayer` devolve o próprio layer (`quartzcore.c`, linhas 526–528). Toda mudança de propriedade vale na hora, como com `setDisableActions:YES` |
| `CAMetalLayer` | em `quartzcore.c`, `nextDrawable` e `device` devolvem `nil`; [metal.c](../../../userland/libsystem/metal.c) redefine a classe quando o Metal do mOS está presente (ver [metal-e-opengl.md](metal-e-opengl.md)) |
| Composição em GPU | não há; tudo é CPU, dentro do quadro do AppKit (até 25 quadros por segundo por janela) |

## 7. IOSurface

[iosurface.c](../../../userland/libsystem/iosurface.c) (488 linhas) implementa o `IOSurface` como um objeto ObjC da
classe `IOSurface`, com ponte gratuita para `IOSurfaceRef`. Os pixels ficam num bloco mapeado com `mmap`, e há um ID
global (`IOSurfaceGetID`/`IOSurfaceLookup`), planos e lock/unlock. Para passar entre processos, há duas formas:

- uma porta Mach sobre uma entrada de memória (`IOSurfaceCreateMachPort`, `mach_make_memory_entry_64`);
- um objeto XPC com a porta e o id (`IOSurfaceCreateXPCObject`/`IOSurfaceLookupFromXPCObject`, linhas 347–365).

Um `IOSurfaceUnlock` de escrita marca a view hospedeira para redesenho.

## 8. CoreVideo

[corevideo.c](../../../userland/libsystem/corevideo.c) (765 linhas) tem:

- `CVDisplayLink`: uma thread do libSystem chama o callback a cada ~16,7 ms (60 Hz). Não há
  `CVDisplayLinkTranslateTime` em nenhum arquivo do libSystem (verificado em 2026-12-13);
- `CVPixelBuffer` sobre `IOSurface`, inclusive planar, e `CVPixelBufferPool`;
- `CVOpenGLTextureCache`;
- os stubs de "sem OpenGL" (CGL) que fazem o Chromium escolher a composição por software.

`CVMetalTextureCache` está em [metal.c](../../../userland/libsystem/metal.c).

## 9. PDFKit

[pdfkit.c](../../../userland/libsystem/pdfkit.c), [pdfkit_view.c](../../../userland/libsystem/pdfkit_view.c) e
[pdfkit_text.inc](../../../userland/libsystem/pdfkit_text.inc) (2.738 linhas) implementam:

- `PDFDocument`: abrir, páginas, cifra e permissões, atributos, outline, busca, seleções e regravação;
- `PDFPage`: caixas, rotação, rótulos, anotações, texto, seleção e miniatura;
- `PDFSelection`, `PDFAnnotation` (com aparência das novas), `PDFOutline`, `PDFDestination`, `PDFAction` e
  `PDFBorder`;
- `PDFView` e `PDFThumbnailView`.

As páginas são desenhadas pelo CoreGraphics. Segundo [docs/graficos-texto-imagens.md](../../graficos-texto-imagens.md),
`PDFView` e `PDFThumbnailView` "só foram compilados": não há teste que os rode.

## 10. CoreImage

O CoreImage é um Mach-O separado, em [userland/frameworks/CoreImage](../../../userland/frameworks/CoreImage):
`CoreImage.m` (1.252 linhas), `coreimage_cpu.c`, `qrgen.c` e `qrread.c`. Ele é compilado por
[tools/build-coreimage.sh](../../../tools/build-coreimage.sh), chamado pelo `tools/build.sh` para x86_64 e arm64, e
gravado em `/System/Library/Frameworks/CoreImage.framework`. Quando o arquivo existe, o carregador o prefere à
fachada vazia do libSystem.

| Recurso | Estado |
|---|---|
| `CIImage` de `CGImage`, de bytes (pelo `mos_img_decode` do ImageIO), de `CVPixelBuffer`, de buffer | implementado |
| Filtros | **49 nomes** na tabela de `CoreImage.m` (contados em 2026-12-13: 58 entradas menos 9 categorias). Inclui blur gaussiano e box, ajustes de cor, matriz, composições W3C e Porter-Duff, máscaras, geradores, gradientes, Lanczos, nitidez e pixellate |
| `CIContext createCGImage:fromRect:`, `render:toBitmap:...` | implementado, em CPU |
| QR code: gerar (`CIQRCodeGenerator`) e ler (`CIDetectorTypeQRCode`) | implementado (`qrgen.c`, `qrread.c`) |
| `CIDetector` de rosto, retângulo e texto | **não há detector**: não devolve achados |
| `CIKernel`, Metal | não há |
| `kCIImageColorSpace` com valor não nulo | a imagem é recusada (não há conversão de espaço) |

## 11. QuickLook

[quicklook_fw.c](../../../userland/libsystem/quicklook_fw.c) (1.239 linhas) cobre QuickLookUI, a API C do QuickLook e
QuickLookThumbnailing. A pré-visualização tenta, nesta ordem:

1. a extensão do app (`.appex` com `com.apple.quicklook.preview`, `QLPreviewProvider`);
2. um gerador antigo `.qlgenerator` pelo CFPlugIn;
3. os tipos que o próprio mOS trata: imagem, PDF (`PDFView`), texto e código, RTF, HTML (`WKWebView`), áudio e
   vídeo;
4. o ícone grande com os dados do arquivo.

As miniaturas seguem a mesma ordem. `QLPreviewPanel` é um `NSPanel` de verdade e `QLPreviewView` é uma `NSView`. O
overlay Swift fica em [userland/frameworks/QuickLookUI](../../../userland/frameworks/QuickLookUI). Não há teste de
host do QuickLook.

## 12. Testes

### Rodados em 2026-12-13 (host macOS arm64, commit `fed955d2`)

| Teste | Resultado | Cobre |
|---|---|---|
| [tools/caemit_host.c](../../../tools/caemit_host.c) | 11/11 | partículas do `CAEmitterLayer` |
| [tools/cg_raster_test.c](../../../tools/cg_raster_test.c) | terminou sem falhas | rasterização de caminho |
| [tools/imageio_cf_host.c](../../../tools/imageio_cf_host.c) | terminou sem falhas | `CGImageSource`/`Destination`, metadados, XMP |
| [tools/colorsync_host.c](../../../tools/colorsync_host.c) `self` | terminou sem falhas | perfis ICC e conversão |
| [tools/test-coreimage.c](../../../tools/test-coreimage.c) | "tudo ok" | CoreImage em CPU |
| [tools/ct_layout_host.c](../../../tools/ct_layout_host.c), modo simples (`CT_LAYOUT_NOICU=1`) | 0 falhas | quebra e bidi sem ICU |
| `ct_layout_host.c`, modo completo | 1 falha (`bidi: embedding RLE/PDF`): o host não tinha a ICU, e o teste caiu nas regras simplificadas | — |

Não rodaram no host arm64 `tools/coretext_host.c` e `tools/ctrun_host.c`: o `objc_msg.S` deles é assembly x86 que o
assembler do Apple clang recusou. `tools/cg_context_test.c` não foi religado nesta revisão.

O [tools/agentes_host.c](../../../tools/agentes_host.c), que o `tools/build.sh` roda a cada build, inclui
`catransform_inv.c`.

### Registrados (15–16 nov. 2026, [docs/graficos-texto-imagens.md](../../graficos-texto-imagens.md))

| Teste | Placar | Referência externa |
|---|---|---|
| `tools/cg_context_test.c` | 83/83 | — |
| `tools/imageio_host.py` | 46 casos | PIL |
| `tools/colorsync_host.py` | 15 perfis, pior diferença 1,23/255; `self` 11/11 | LittleCMS |
| `tools/pdf_host.py` | 92/92 | — |
| `tools/cgpdf_draw_host.py` | 17/17 | poppler |
| `tools/cgpdf_write_host.py` | 21/21 | poppler, `pdftotext`, `pdfinfo` |
| `tools/pdf_write_host.py` | 12/12 | poppler |
| `tools/ct_outline_host.py` | 19/19 glifos | FreeType |
| `tools/cg_pathbool_host.c` | 17/17 | — |
| `tools/coretext_host.c` | 32/32, mais 10 casos de ruby | — |
| `tools/pdfkit_host.py` | 43 + 4 | poppler |

Nenhum desses testes está no `tools/build.sh`. Todos rodam à mão.

## 13. Resumo

| Framework | Estado |
|---|---|
| CoreGraphics | completo em `CGBitmapContext` e PDF, testado no host; o contexto de janela do `drawRect:` só aceita caminhos, cores e retângulos |
| ColorSync | lê ICC v2/v4 e grava v2, com perfis próprios; testado no host contra o LittleCMS |
| CoreText | layout, frame, bidi e fontes completos, testados no host; texto da janela vai pelo kernel (Inter); fallback Noto para árabe, hebraico e CJK |
| ImageIO | lê 8 formatos e grava 5; sem HEIC, AVIF e JPEG 2000 |
| QuartzCore | composição em CPU com 3D, réplicas, partículas e tiles; animações explícitas a 60 Hz; sem animações implícitas |
| IOSurface | implementado, inclusive entre processos (Mach e XPC); sem teste de host |
| CoreVideo | `CVDisplayLink` a 60 Hz e `CVPixelBuffer` sobre `IOSurface`; sem `CVDisplayLinkTranslateTime` |
| PDFKit | modelo testado no host; `PDFView` só compilado |
| CoreImage | 49 filtros em CPU e QR; detectores de rosto, retângulo e texto vazios; sem `CIKernel` |
| QuickLook | painel, view, extensões e geradores; sem teste |

## Divergências encontradas

1. **Cabeçalho de `coreanimation.c` × `quartzcore.c`.** O cabeçalho de
   [coreanimation.c](../../../userland/libsystem/coreanimation.c) diz que, em `CAReplicatorLayer`, `CATiledLayer` e
   `CAEmitterLayer`, "réplicas e partículas não são geradas". Mas [quartzcore.c](../../../userland/libsystem/quartzcore.c)
   desenha as réplicas (linha 945) e as partículas (linha 985, com `caemit.c`), e o `CATiledLayer` desenha por bloco.
2. **Cabeçalho de `quartzcore.c`.** Ele diz "Sem animações", mas `coreanimation.c` faz animações explícitas a 60 Hz.
   O correto é: sem animações **implícitas**.
3. **[docs/opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md).** O documento diz que faltam:
   - transform 3D com perspectiva, réplicas, partículas, tiles e `CARenderer`;
   - `IOSurfaceCreateXPCObject`/`LookupFromXPCObject` ("hoje 0");
   - `IOSurfaceCreateMachPort`.

   Todos estão implementados no código atual. Continua faltando `CVDisplayLinkTranslateTime`.
4. **Cabeçalho de `CoreImage.m` e `coreimage_cpu.h`.** O cabeçalho fala em 45 filtros; a tabela tem 49 nomes. Ele
   diz que "o ImageIO do mOS só decodifica PNG e JPEG", e `coreimage_cpu.h` diz que `mos_img_decode` devolve nada
   "se não for esses tipos". Na verdade `mos_img_decode` chama `iio_decode`, que lê os 8 formatos. O cabeçalho também
   diz que não há formatos half ou float, mas `kCIFormatRGBAh` existe no código.
5. **Fonte CJK.** [docs/checklist-compat.md](../../checklist-compat.md) descreve o fallback CJK do kernel por
   `/System/Library/Fonts/mOS-CJK.ttf` e diz que, sem esse arquivo, o kernel desenha quadrados. O kernel
   ([kernel/gfx/font.c](../../../kernel/gfx/font.c), linhas 438–440) ainda procura `mOS-CJK.ttf` e
   `DroidSansFallback*.ttf`, mas nenhum dos dois está em [root/](../../../root). A imagem traz as Noto Sans em
   `/Sistema/Biblioteca/Fontes`, e só o CoreText as usa. Na prática, o texto do lote do AppKit (`GC_TEXT`), desenhado
   pelo kernel, fica sem fallback CJK na imagem atual. Essa conclusão vem da leitura do código, não de um teste. Os
   documentos antigos não registram essa diferença.
6. **HEIC/AVIF.** [docs/graficos-texto-imagens.md](../../graficos-texto-imagens.md) os lista como "passo 3", mas o
   passo 3 que entrou foi outro (CGContext/CGImage/CGFont), e o ImageIO não lê esses formatos.
7. **[docs/stubs.md](../../stubs.md) × libcompression.** O documento diz que `compression_decode_buffer` devolve 0.
   O [compression.c](../../../userland/frameworks/libcompression/compression.c) decodifica zlib, LZ4, LZFSE, LZMA e
   Brotli, e o `Assets.car` depende disso.
8. **Dois decodificadores de imagem.** `NSImage` usa o do kernel (`GUI_DECODE_IMAGE`, sem TIFF, ICO e CUR, com SVG e
   PPM). O ImageIO usa o próprio. Nenhum documento antigo registra essa diferença.
9. **Contexto de janela do CG.** Os documentos antigos descrevem o CoreGraphics como completo. Isso vale para
   `CGBitmapContext` e PDF; no `CGContext` que um `drawRect:` recebe, imagem, CTM, gradientes e glifos não desenham
   (seção 2).
