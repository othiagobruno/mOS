/*
 * mOS libSystem — HIToolbox (onda 6): o resto do HITheme e do Appearance Manager.
 *   cores do tema (GetThemeBrushAsColor, GetThemeTextColor, HIThemeGetTextColorForThemeBrush), sombra do texto,
 *   desenho (poço genérico, alça, cabeçalho, delimitadores das barras de rolagem, segmento, marca de escala), geometria
 *   (trilha da barra de rolagem, formas das abas e do painel, partes, valor ao vivo e posição relativa do polegar,
 *   acerto nas regiões da moldura da janela), cursores do tema, fundo da janela e TruncateThemeText.
 *
 * O desenho segue o tema do mOS de appkit_carbon2.c (sem setas nas barras de rolagem, polegar e trilha de
 * cc_track_thumb/cc_track_hit de carbon_core.c). As structs vêm de HITheme.h e Appearance.h, que usam
 * #pragma pack(push, 2): ficam entre H6_PACK_BEGIN / H6_PACK_END.
 */
#include "hitoolbox_onda6.h"

typedef id HIShapeRef_;
HIShapeRef_ HIShapeCreateWithRect(const h6_R *r);
void CGContextSaveGState(void *c);
void CGContextRestoreGState(void *c);
void CGContextFillRect(void *c, h6_R r);
void CGContextStrokeRectWithWidth(void *c, h6_R r, double w);
void CGContextSetRGBFillColor(void *c, double r, double g, double b, double a);
void CGContextSetRGBStrokeColor(void *c, double r, double g, double b, double a);
void CGContextFillEllipseInRect(void *c, h6_R r);
void CGContextMoveToPoint(void *c, double x, double y);
void CGContextAddLineToPoint(void *c, double x, double y);
void CGContextStrokePath(void *c);
void CGContextBeginPath(void *c);
void CGContextSetLineWidth(void *c, double w);
extern id NSFontAttributeName;

/* erros do Appearance Manager (MacErrors.h) */
#define t6_themeInvalidBrushErr (-30560)
#define t6_themeBadTextColorErr (-30563)
#define t6_themeBadCursorIndexErr (-30565)
#define t6_themeNoAppropriateBrushErr (-30568)
#define t6_errInvalidWindowRef (-5600)

typedef struct { u16 red, green, blue; } t6_RGBColor;

H6_PACK_BEGIN
/* HIThemeButtonDrawInfo: version @0, state @4, kind u16 @8, value u16 @10, adornment u16 @12, animation @14 */
typedef struct { u32 version, state; u16 kind, value, adornment; union { struct { double start, current; } time; u32 index; } anim; } t6_button_info;
typedef struct { u32 version, state; } t6_state_info;                    /* Grabber e TickMark */
typedef struct { u32 version, state, kind; } t6_header_info;
/* HIThemeScrollBarDelimitersDrawInfo: windowType u16 @8, attributes @10 */
typedef struct { u32 version, state; u16 window_type; u32 attributes; } t6_delim_info;
/* HIThemeSegmentDrawInfo: value u16 @8, size @10, kind @14, position @18, adornment @22 */
typedef struct { u32 version, state; u16 value; u32 size, kind, position, adornment; } t6_segment_info;
/* HIScrollBarTrackInfo: enableState @4, pressState @5, viewsize @6 */
typedef struct { u32 version; u8 enable, press; double viewsize; } t6_sbtrack_info;
/* HIThemeTabDrawInfo: style u16 @4, direction u16 @6, size @8, adornment @12, kind @16, position @20 */
typedef struct { u32 version; u16 style, direction; u32 size, adornment, kind, position; } t6_tab_info;
/* HIThemeWindowDrawInfo: windowType u16 @8, attributes @10, titleHeight @14, titleWidth @22 */
typedef struct { u32 version, state; u16 window_type; u32 attributes; double title_height, title_width; } t6_window_info;
/* HIThemeTrackDrawInfo: kind u16 @4, bounds @6, min @38, max @42, value @46, reserved @50, attributes u16 @54,
 * enableState @56, filler1 @57, trackInfo @58 (scrollbar: viewsize SInt32, pressState; slider: thumbDir,
 * pressState; progress: phase) */
typedef struct {
    u32 version; u16 kind; h6_R bounds; i32 min, max, value; u32 reserved; u16 attributes; u8 enable, filler;
    union { struct { i32 viewsize; u8 press; } scroll; struct { u8 dir, press; } slider; struct { u8 phase; } progress; } info;
} t6_track_info;
H6_PACK_END

static h6_R t6_r(double x, double y, double w, double h) { h6_R r = {x, y, w, h}; return r; }
static void t6_fill(void *c, h6_R r, double g, double a) { CGContextSetRGBFillColor(c, g, g, g, a); CGContextFillRect(c, r); }
static void t6_frame(void *c, h6_R r, double g) { CGContextSetRGBStrokeColor(c, g, g, g, 1); CGContextStrokeRectWithWidth(c, r, 1); }
static void t6_line(void *c, double x0, double y0, double x1, double y1, double g) {
    CGContextSetRGBStrokeColor(c, g, g, g, 1); CGContextSetLineWidth(c, 1);
    CGContextBeginPath(c); CGContextMoveToPoint(c, x0, y0); CGContextAddLineToPoint(c, x1, y1); CGContextStrokePath(c);
}
/* ThemeDrawState: 0 inativo, 1 ativo, 2 pressionado, 6 rollover, 7 indisponível, 8 indisponível inativo */
static int t6_dim(u32 state) { return state == 0 || state == 7 || state == 8; }

/* ================================================================ cores */
/* ThemeBrush → RGB do tema do mOS (claro). Os fundos de janela/diálogo/alerta ativos e inativos têm a mesma cor. */
static int t6_brush_rgb(i16 brush, double *r, double *g, double *b) {
    double v = 0.93;
    if (brush < -5 || brush == 0 || brush > 58) return 0;
    switch (brush) {
    case -1: v = 0; break;                                         /* kThemeBrushBlack */
    case -2: v = 1; break;                                         /* kThemeBrushWhite */
    case -3: *r = 0.70; *g = 0.84; *b = 1.0; return 1;             /* kThemeBrushPrimaryHighlightColor */
    case -4: v = 0.86; break;                                      /* kThemeBrushSecondaryHighlightColor */
    case -5: *r = 0.0; *g = 0.40; *b = 0.86; return 1;             /* kThemeBrushAlternatePrimaryHighlightColor */
    case 9: v = 0.96; break;                                       /* coluna de ordenação da lista */
    case 10: case 11: case 15: case 16: case 56: v = 1; break;     /* lista, rótulo de ícone, documento, Finder, linha ímpar */
    case 57: v = 0.96; break;                                      /* linha par da lista */
    case 12: case 58: v = 0.85; break;                             /* separador e divisor de coluna da lista */
    case 13: v = 0.30; break;                                      /* setas giratórias */
    case 14: case 19: *r = 0.25; *g = 0.55; *b = 1.0; return 1;    /* realce de arrastar e de foco */
    case 17: v = 0.60; break;                                      /* delimitador da barra de rolagem ativo */
    case 18: v = 0.75; break;                                      /* inativo */
    case 20: case 21: v = 0.10; break;                             /* seta de pop-up ativa e pressionada */
    case 22: v = 0.55; break;                                      /* seta de pop-up inativa */
    case 23: *r = 1.0; *g = 0.95; *b = 0.55; return 1;             /* coachmark do Apple Guide */
    case 24: *r = 0.0; *g = 0.40; *b = 0.86; return 1;             /* rótulo de ícone selecionado */
    case 26: v = 1; break;                                         /* área ativa */
    case 27: v = 0.62; break; case 28: v = 0.78; break;            /* moldura do botão ativa / inativa */
    case 29: v = 0.97; break; case 30: v = 0.95; break; case 31: v = 0.78; break;   /* face: ativa, inativa, pressionada */
    case 32: case 36: case 40: case 45: case 47: v = 0.55; break;  /* sombras escuras e bisel escuro */
    case 33: case 37: case 41: v = 0.80; break;                    /* realces escuros */
    case 34: case 38: case 42: v = 0.75; break;                    /* sombras claras */
    case 35: case 39: case 43: case 44: case 46: v = 1; break;     /* realces claros e bisel claro */
    case 48: v = 0.97; break;                                      /* janela de notificação */
    case 52: v = 0.90; break;                                      /* barra de ferramentas */
    case 54: v = 0.965; break;                                     /* menu */
    case 55: *r = 0.0; *g = 0.40; *b = 0.86; return 1;             /* item de menu selecionado */
    default: break;                                                /* fundos de janela, folha, gaveta, área estática */
    }
    *r = *g = *b = v;
    return 1;
}
static u16 t6_c16(double v) { return (u16)(v <= 0 ? 0 : v >= 1 ? 65535 : v * 65535.0 + 0.5); }
OSStatus GetThemeBrushAsColor(i16 inBrush, i16 inDepth, Boolean inColorDev, t6_RGBColor *outColor) {
    (void)inDepth; (void)inColorDev;
    double r, g, b;
    if (!outColor) return paramErr;
    if (!t6_brush_rgb(inBrush, &r, &g, &b)) return t6_themeInvalidBrushErr;
    outColor->red = t6_c16(r); outColor->green = t6_c16(g); outColor->blue = t6_c16(b);
    return noErr;
}
/* ThemeTextColor: -1 preto, -2 branco, 1..48; variantes inativas e indisponíveis em cinza, selecionadas em branco */
static int t6_text_gray(i16 color, double *g) {
    if (color == -1) { *g = 0; return 1; }
    if (color == -2) { *g = 1; return 1; }
    if (color < 1 || color > 48) return 0;
    switch (color) {
    case 2: case 4: case 6: case 8: case 10: case 13: case 16: case 19: case 24: case 26: case 28: case 30:
    case 33: case 36: case 38: case 42: case 43: case 46: *g = 0.55; return 1;
    case 32: case 35: case 44: *g = 1; return 1;
    case 48: *g = 0.35; return 1;                                  /* detalhe do sistema */
    default: *g = 0; return 1;
    }
}
OSStatus GetThemeTextColor(i16 inColor, i16 inDepth, Boolean inColorDev, t6_RGBColor *outColor) {
    (void)inDepth; (void)inColorDev;
    double g;
    if (!outColor) return paramErr;
    if (!t6_text_gray(inColor, &g)) return t6_themeBadTextColorErr;
    outColor->red = outColor->green = outColor->blue = t6_c16(g);
    return noErr;
}
/* só os fundos de diálogo, alerta, diálogo sem modo e notificação têm cor de texto correspondente (HITheme.h) */
OSStatus HIThemeGetTextColorForThemeBrush(i16 inBrush, Boolean inWindowIsActive, i16 *outColor) {
    if (!outColor) return paramErr;
    if (inBrush >= 1 && inBrush <= 6) {
        i16 active = (i16)(inBrush - ((inBrush - 1) & 1));        /* 1, 3 ou 5: a cor ativa do par */
        *outColor = inWindowIsActive ? active : (i16)(active + 1);
        return noErr;
    }
    if (inBrush == 48) { *outColor = 47; return noErr; }           /* kThemeTextColorNotification */
    return t6_themeNoAppropriateBrushErr;
}
/* o tema do mOS desenha texto sem sombra: a margem é zero para todas as fontes */
OSStatus GetThemeTextShadowOutset(u16 inFontID, u32 inState, h6_Rect *outOutset) {
    (void)inFontID; (void)inState;
    if (!outOutset) return paramErr;
    outOutset->top = outOutset->left = outOutset->bottom = outOutset->right = 0;
    return noErr;
}

/* ================================================================ desenho */
OSStatus HIThemeDrawGenericWell(const h6_R *inRect, const t6_button_info *inDrawInfo, void *inContext, u32 inOrientation) {
    (void)inOrientation;
    if (!inRect || !inDrawInfo || !inContext) return paramErr;
    h6_R r = *inRect;
    u32 st = inDrawInfo->state;
    double a = t6_dim(st) ? 0.5 : 1;
    t6_fill(inContext, r, st == 2 ? 0.80 : 0.92, a);
    t6_frame(inContext, r, 0.62);
    if (inDrawInfo->adornment & 1) {                               /* kThemeAdornmentDefault: o centro do poço */
        h6_R in = t6_r(r.x + 4, r.y + 4, r.w > 8 ? r.w - 8 : 0, r.h > 8 ? r.h - 8 : 0);
        t6_fill(inContext, in, 1, a);
        t6_frame(inContext, in, 0.70);
    }
    if (inDrawInfo->adornment & 4) {                               /* kThemeAdornmentFocus */
        CGContextSetRGBStrokeColor(inContext, 0.25, 0.55, 1.0, 1);
        CGContextStrokeRectWithWidth(inContext, t6_r(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 2);
    }
    return noErr;
}
/* alça: três ranhuras ao longo do lado maior, no meio do retângulo */
OSStatus HIThemeDrawGrabber(const h6_R *inRect, const t6_state_info *inDrawInfo, void *inContext, u32 inOrientation) {
    (void)inOrientation;
    if (!inRect || !inDrawInfo || !inContext) return paramErr;
    h6_R r = *inRect;
    double g = t6_dim(inDrawInfo->state) ? 0.75 : 0.50;
    double cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    for (int i = -1; i <= 1; i++) {
        if (r.w >= r.h) t6_line(inContext, cx + i * 3, r.y + 2, cx + i * 3, r.y + r.h - 2, g);
        else t6_line(inContext, r.x + 2, cy + i * 3, r.x + r.w - 2, cy + i * 3, g);
    }
    return noErr;
}
/* cabeçalho: kHIThemeHeaderKindWindow 0 (faixa da janela) e kHIThemeHeaderKindList 1 (cabeçalho de lista) */
OSStatus HIThemeDrawHeader(const h6_R *inRect, const t6_header_info *inDrawInfo, void *inContext, u32 inOrientation) {
    if (!inRect || !inDrawInfo || !inContext) return paramErr;
    h6_R r = *inRect;
    double a = t6_dim(inDrawInfo->state) ? 0.6 : 1;
    t6_fill(inContext, r, inDrawInfo->kind == 1 ? 0.95 : 0.91, a);
    double bottom = inOrientation == 1 ? r.y + 0.5 : r.y + r.h - 0.5;    /* kHIThemeOrientationInverted: y para cima */
    t6_line(inContext, r.x, bottom, r.x + r.w, bottom, 0.75);
    return noErr;
}
/* linhas que separam as áreas das barras de rolagem (15 pontos, GetThemeMetric kThemeMetricScrollBarWidth) do
 * conteúdo; só nas janelas com alça de redimensionar, como no Carbon */
OSStatus HIThemeDrawScrollBarDelimiters(const h6_R *inContRect, const t6_delim_info *inDrawInfo, void *inContext, u32 inOrientation) {
    if (!inContRect || !inDrawInfo || !inContext) return paramErr;
    if (!(inDrawInfo->attributes & 1)) return noErr;               /* sem kThemeWindowHasGrow não há delimitadores */
    h6_R r = *inContRect;
    double g = t6_dim(inDrawInfo->state) ? 0.75 : 0.60;
    double sb = 15;
    double x = r.x + r.w - sb - 0.5;
    double y = inOrientation == 1 ? r.y + sb + 0.5 : r.y + r.h - sb - 0.5;
    t6_line(inContext, x, r.y, x, r.y + r.h, g);
    t6_line(inContext, r.x, y, r.x + r.w, y, g);
    return noErr;
}
OSStatus HIThemeDrawSegment(const h6_R *inBounds, const t6_segment_info *inDrawInfo, void *inContext, u32 inOrientation) {
    (void)inOrientation;
    if (!inBounds || !inDrawInfo || !inContext) return paramErr;
    h6_R r = *inBounds;
    u32 st = inDrawInfo->state;
    double a = t6_dim(st) ? 0.5 : 1;
    int on = inDrawInfo->value == 1, mixed = inDrawInfo->value == 2;
    double face = inDrawInfo->kind == 1 ? 0.88 : 0.97;            /* kHIThemeSegmentKindTextured é mais escuro */
    if (st == 2) face -= 0.15;
    if (on) { CGContextSetRGBFillColor(inContext, 0.0, 0.40, 0.86, a); CGContextFillRect(inContext, r); }
    else t6_fill(inContext, r, mixed ? face - 0.08 : face, a);
    /* borda de cima e de baixo sempre; as laterais só nas pontas (First 0, Last 2, Only 3) e nos separadores */
    t6_line(inContext, r.x, r.y + 0.5, r.x + r.w, r.y + 0.5, 0.62);
    t6_line(inContext, r.x, r.y + r.h - 0.5, r.x + r.w, r.y + r.h - 0.5, 0.62);
    u32 pos = inDrawInfo->position, ad = inDrawInfo->adornment;
    if (pos == 0 || pos == 3 || (ad & (1u << 3))) t6_line(inContext, r.x + 0.5, r.y, r.x + 0.5, r.y + r.h, 0.62);
    if (pos == 2 || pos == 3 || (ad & (1u << 4))) t6_line(inContext, r.x + r.w - 0.5, r.y, r.x + r.w - 0.5, r.y + r.h, 0.62);
    if (ad & (1u << 2)) {                                          /* kHIThemeSegmentAdornmentFocus */
        CGContextSetRGBStrokeColor(inContext, 0.25, 0.55, 1.0, 1);
        CGContextStrokeRectWithWidth(inContext, t6_r(r.x - 1, r.y - 1, r.w + 2, r.h + 2), 2);
    }
    return noErr;
}
OSStatus HIThemeDrawTickMark(const h6_R *inBounds, const t6_state_info *inDrawInfo, void *inContext, u32 inOrientation) {
    (void)inOrientation;
    if (!inBounds || !inDrawInfo || !inContext) return paramErr;
    t6_fill(inContext, *inBounds, t6_dim(inDrawInfo->state) ? 0.70 : 0.45, 1);
    return noErr;
}

/* ================================================================ geometria */
/* o tema do mOS não tem setas na barra de rolagem: a trilha é o retângulo inteiro (o mesmo que
 * HIThemeHitTestScrollBarArrows de appkit_carbon2.c devolve) */
OSStatus HIThemeGetScrollBarTrackRect(const h6_R *inBounds, const t6_sbtrack_info *inTrackInfo, Boolean inIsHoriz, h6_R *outTrackBounds) {
    (void)inTrackInfo; (void)inIsHoriz;
    if (!inBounds || !outTrackBounds) return paramErr;
    *outTrackBounds = *inBounds;
    return noErr;
}
OSStatus HIThemeGetTabShape(const h6_R *inRect, const t6_tab_info *inDrawInfo, HIShapeRef_ *outShape) {
    if (!inRect || !inDrawInfo || !outShape) return paramErr;
    *outShape = HIShapeCreateWithRect(inRect);
    return *outShape ? noErr : h6_memFullErr;
}
/* a aba desenha no retângulo todo (o tema do mOS não tem aba com cantos fora do retângulo) */
OSStatus HIThemeGetTabDrawShape(const h6_R *inRect, const t6_tab_info *inDrawInfo, HIShapeRef_ *outShape) {
    return HIThemeGetTabShape(inRect, inDrawInfo, outShape);
}
/* altura das abas: kHIThemeTabSizeNormal 0, Small 1, Mini 3 */
static double t6_tab_h(u32 size) { return size == 3 ? 17 : size == 1 ? 20 : 23; }
/* tira `cut` do lado das abas (kThemeTabNorth 0, South 1, East 2, West 3) */
static h6_R t6_cut(h6_R r, u16 dir, double cut) {
    if (cut > (dir >= 2 ? r.w : r.h)) cut = dir >= 2 ? r.w : r.h;
    switch (dir) {
    case 1: r.h -= cut; break;
    case 2: r.w -= cut; break;
    case 3: r.x += cut; r.w -= cut; break;
    default: r.y += cut; r.h -= cut; break;
    }
    return r;
}
/* o painel começa no meio das abas (elas cobrem a borda dele) */
OSStatus HIThemeGetTabPaneDrawShape(const h6_R *inRect, u16 inDirection, u32 inTabSize, HIShapeRef_ *outShape) {
    if (!inRect || !outShape || inDirection > 3) return paramErr;
    h6_R r = t6_cut(*inRect, inDirection, t6_tab_h(inTabSize) / 2);
    *outShape = HIShapeCreateWithRect(&r);
    return *outShape ? noErr : h6_memFullErr;
}
/* o conteúdo fica abaixo das abas e dentro da borda de 1 ponto do painel */
OSStatus HIThemeGetTabPaneContentShape(const h6_R *inRect, u16 inDirection, u32 inTabSize, HIShapeRef_ *outShape) {
    if (!inRect || !outShape || inDirection > 3) return paramErr;
    h6_R r = t6_cut(*inRect, inDirection, t6_tab_h(inTabSize));
    r.x += 1; r.y += 1; r.w = r.w > 2 ? r.w - 2 : 0; r.h = r.h > 2 ? r.h - 2 : 0;
    *outShape = HIShapeCreateWithRect(&r);
    return *outShape ? noErr : h6_memFullErr;
}

/* trilhas: ThemeTrackKind → 0 barra de rolagem (0, 1, 9), 1 slider (2, 6, 10), 2 progresso/indeterminado/relevância */
static int t6_track_class(const t6_track_info *t) {
    switch (t->kind) {
    case 0: case 1: case 9: return 0;
    case 2: case 6: case 10: return 1;
    default: return 2;
    }
}
static int t6_horiz(const t6_track_info *t) { return (t->attributes & 1) != 0; }   /* kThemeTrackHorizontal */
static double t6_tlen(const t6_track_info *t) { return t6_horiz(t) ? t->bounds.w : t->bounds.h; }
static cc_thumb t6_thumb(const t6_track_info *t) {
    int k = t6_track_class(t);
    return cc_track_thumb(k, t6_tlen(t), t->min, t->max, t->value, k == 0 ? t->info.scroll.viewsize : 0);
}
/* posição relativa do polegar: deslocamento em pontos desde o começo da trilha, entre 0 e (trilha - polegar) */
static double t6_clamp_rel(const t6_track_info *t, double rel) {
    cc_thumb th = t6_thumb(t);
    double free_len = t6_tlen(t) - th.len;
    if (free_len < 0) free_len = 0;
    if (rel < 0) rel = 0;
    if (rel > free_len) rel = free_len;
    return rel;
}
OSStatus HIThemeGetTrackParts(const t6_track_info *inDrawInfo, u32 *outNumberOfParts, u32 inMaxParts, i16 *ioPartsBuffer) {
    if (!inDrawInfo || !outNumberOfParts) return paramErr;
    /* polegar (kControlIndicatorPart 129) e as páginas (22, 23); o progresso não tem partes clicáveis */
    static const i16 parts[3] = {129, 22, 23};
    u32 n = t6_track_class(inDrawInfo) == 2 ? 0 : 3;
    *outNumberOfParts = n;
    if (ioPartsBuffer)
        for (u32 i = 0; i < n && i < inMaxParts; i++) ioPartsBuffer[i] = parts[i];
    return noErr;
}
OSStatus HIThemeGetTrackLiveValue(const t6_track_info *inDrawInfo, double inRelativePosition, i32 *outValue) {
    if (!inDrawInfo || !outValue) return paramErr;
    const t6_track_info *t = inDrawInfo;
    cc_thumb th = t6_thumb(t);
    double free_len = t6_tlen(t) - th.len;
    double rel = t6_clamp_rel(t, inRelativePosition);
    double range = (double)t->max - (double)t->min;
    double v = free_len > 0 && range > 0 ? t->min + rel / free_len * range : t->min;
    v = v < 0 ? v - 0.5 : v + 0.5;
    i32 out = (i32)v;
    if (out < t->min) out = t->min;
    if (out > t->max) out = t->max;
    *outValue = out;
    return noErr;
}
OSStatus HIThemeGetTrackThumbPositionFromBounds(const t6_track_info *inDrawInfo, const h6_R *inThumbBounds, double *outRelativePosition) {
    if (!inDrawInfo || !inThumbBounds || !outRelativePosition) return paramErr;
    const t6_track_info *t = inDrawInfo;
    double off = t6_horiz(t) ? inThumbBounds->x - t->bounds.x : inThumbBounds->y - t->bounds.y;
    *outRelativePosition = t6_clamp_rel(t, off);
    return noErr;
}
OSStatus HIThemeGetTrackThumbPositionFromOffset(const t6_track_info *inDrawInfo, const h6_P *inThumbOffset, double *outRelativePosition) {
    if (!inDrawInfo || !inThumbOffset || !outRelativePosition) return paramErr;
    const t6_track_info *t = inDrawInfo;
    /* o deslocamento é relativo à posição atual do polegar */
    double cur = t6_thumb(t).pos;
    *outRelativePosition = t6_clamp_rel(t, cur + (t6_horiz(t) ? inThumbOffset->x : inThumbOffset->y));
    return noErr;
}

/* regiões da moldura no tema do mOS (a mesma geometria de HIThemeDrawWindowFrame em appkit_carbon2.c): barra de
 * título acima do conteúdo, botões de 12 pontos a 8, 28 e 48 do canto esquerdo (fechar, minimizar, zoom), botão da
 * barra de ferramentas à direita, alça de redimensionar de 15 pontos no canto de baixo à direita do conteúdo */
static double t6_title_h(const t6_window_info *w) {
    switch (w->window_type) {
    case 1: case 3: case 5: case 10: case 11: return 0;            /* diálogo, alerta, simples, folha e gaveta: sem título */
    case 8: case 9: return w->title_height > 0 ? w->title_height : 16;   /* utilitárias */
    default: return w->title_height > 0 ? w->title_height : 22;
    }
}
static int t6_in(h6_R r, const h6_P *p) { return p->x >= r.x && p->x < r.x + r.w && p->y >= r.y && p->y < r.y + r.h; }
Boolean HIThemeGetWindowRegionHit(const h6_R *inContRect, const t6_window_info *inDrawInfo, const h6_P *inPoint, u16 *outRegionHit) {
    if (!inContRect || !inDrawInfo || !inPoint || !outRegionHit) return 0;
    h6_R c = *inContRect;
    double th = t6_title_h(inDrawInfo);
    u32 at = inDrawInfo->attributes;
    if (t6_in(c, inPoint)) {
        if ((at & 1) && t6_in(t6_r(c.x + c.w - 15, c.y + c.h - 15, 15, 15), inPoint)) *outRegionHit = 6;   /* kWindowGrowRgn */
        else *outRegionHit = 33;                                                                       /* kWindowContentRgn */
        return 1;
    }
    h6_R bar = t6_r(c.x, c.y - th, c.w, th);
    if (th <= 0 || !t6_in(bar, inPoint)) return 0;
    double by = bar.y + (th - 12) / 2;
    if ((at & (1u << 5)) && t6_in(t6_r(c.x + 8, by, 12, 12), inPoint)) { *outRegionHit = 2; return 1; }    /* fechar */
    if ((at & (1u << 6)) && t6_in(t6_r(c.x + 28, by, 12, 12), inPoint)) { *outRegionHit = 7; return 1; }   /* minimizar */
    if ((at & (3u << 3)) && t6_in(t6_r(c.x + 48, by, 12, 12), inPoint)) { *outRegionHit = 3; return 1; }   /* zoom */
    if ((at & (1u << 11)) && t6_in(t6_r(c.x + c.w - 26, bar.y + (th - 10) / 2, 18, 10), inPoint)) { *outRegionHit = 41; return 1; }
    *outRegionHit = 5;                                                                                 /* kWindowDragRgn */
    return 1;
}

/* ================================================================ cursores e fundo */
static const char *t6_cursor_sel(u32 c) {
    switch (c) {
    case 0: return "arrowCursor";
    case 1: return "dragCopyCursor";
    case 2: return "dragLinkCursor";
    case 3: return "contextualMenuCursor";
    case 4: return "IBeamCursor";
    case 5: case 6: return "crosshairCursor";                     /* cruz e mais */
    case 7: case 14: return "arrowCursor";                         /* relógio e giratório: o mOS mostra a seta */
    case 8: return "closedHandCursor";
    case 9: return "openHandCursor";
    case 10: case 11: case 12: case 13: return "pointingHandCursor";   /* mão apontando e mãos que contam */
    case 15: return "resizeLeftCursor";
    case 16: return "resizeRightCursor";
    case 17: return "resizeLeftRightCursor";
    case 18: return "operationNotAllowedCursor";
    case 19: return "resizeUpCursor";
    case 20: return "resizeDownCursor";
    case 21: return "resizeUpDownCursor";
    case 22: return "disappearingItemCursor";
    default: return 0;
    }
}
OSStatus SetThemeCursor(u32 inCursor) {
    const char *s = t6_cursor_sel(inCursor);
    if (!s) return t6_themeBadCursorIndexErr;
    cx_class_t *k = h6_cls("NSCursor");
    id cur = k ? MSG0(id, (id)k, s) : 0;
    if (cur) MSG0(void, cur, "set");
    return noErr;
}
/* os quadros da animação (relógio, mãos que contam, giratório) não existem no mOS: o passo mostra o mesmo cursor */
OSStatus SetAnimatedThemeCursor(u32 inCursor, u32 inAnimationStep) {
    (void)inAnimationStep;
    return SetThemeCursor(inCursor);
}
OSStatus SetThemeWindowBackground(void *inWindow, i16 inBrush, Boolean inUpdate) {
    if (!inWindow || !h6_is_window(inWindow)) return t6_errInvalidWindowRef;
    double r, g, b;
    if (!t6_brush_rgb(inBrush, &r, &g, &b)) return t6_themeInvalidBrushErr;
    cx_class_t *k = h6_cls("NSColor");
    id col = k ? MSG(id, (id)k, "colorWithRed:green:blue:alpha:", r, g, b, 1.0) : 0;
    if (col) MSG(void, (id)inWindow, "setBackgroundColor:", col);
    if (inUpdate) {
        id cv = MSG0(id, (id)inWindow, "contentView");
        if (cv) MSG(void, cv, "setNeedsDisplay:", (BOOL)YES);
    }
    return noErr;
}

/* ================================================================ TruncateThemeText */
/* ThemeFontID → fonte do sistema (o mesmo mapa de theme_font em appkit_carbon2.c: pequenas 11, rótulos 9) */
static id t6_theme_font(u16 f) {
    double sz = f == 1 || f == 2 ? 11 : f == 109 ? 9 : 13;
    BOOL bold = f == 2 || f == 4 || f == 107;
    cx_class_t *k = h6_cls("NSFont");
    return k ? MSG(id, (id)k, bold ? "boldSystemFontOfSize:" : "systemFontOfSize:", sz) : 0;
}
static double t6_width(id s, id attrs) {
    h6_S z = ((h6_S (*)(id, SEL, id))objc_msgSend)(s, sel_registerName("sizeWithAttributes:"), attrs);
    return z.w;
}
/* k caracteres mantidos: no fim (truncEnd 0) ou metade de cada lado (truncMiddle 0x4000), com a reticência */
static id t6_cut_text(id s, u64 len, u64 k, int middle, id ell) {
    if (!middle) {
        id pre = MSG(id, s, "substringToIndex:", k);
        return MSG(id, pre, "stringByAppendingString:", ell);
    }
    u64 head = (k + 1) / 2, tail = k / 2;
    id pre = MSG(id, s, "substringToIndex:", head);
    id a = MSG(id, pre, "stringByAppendingString:", ell);
    id fim = MSG(id, s, "substringFromIndex:", (u64)(len - tail));
    return MSG(id, a, "stringByAppendingString:", fim);
}
OSStatus TruncateThemeText(id inString, u16 inFontID, u32 inState, i16 inPixelWidthLimit, i16 inTruncWhere, Boolean *outTruncated) {
    (void)inState;
    if (outTruncated) *outTruncated = 0;
    if (!inString) return paramErr;
    id font = t6_theme_font(inFontID);
    cx_class_t *dk = h6_cls("NSDictionary");
    id attrs = font && dk ? MSG(id, (id)dk, "dictionaryWithObject:forKey:", font, NSFontAttributeName) : 0;
    double limit = inPixelWidthLimit;
    if (t6_width(inString, attrs) <= limit) return noErr;
    u64 len = MSG0(u64, inString, "length");
    int middle = (u16)inTruncWhere == 0x4000;
    id ell = cx_str("\xe2\x80\xa6");                               /* U+2026 reticências */
    /* busca binária do maior número de caracteres que cabe junto com a reticência */
    u64 lo = 0, hi = len ? len - 1 : 0;
    while (lo < hi) {
        u64 mid = (lo + hi + 1) / 2;
        if (t6_width(t6_cut_text(inString, len, mid, middle, ell), attrs) <= limit) lo = mid;
        else hi = mid - 1;
    }
    id out = t6_cut_text(inString, len, lo, middle, ell);
    MSG(void, inString, "setString:", out);
    if (outTruncated) *outTruncated = 1;
    return noErr;
}
