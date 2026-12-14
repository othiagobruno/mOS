/*
 * mOS libSystem — Accessibility.framework (AXSettings.h e AXColorUtilities.h): os ajustes de acessibilidade que um app
 * lê para se adaptar, a abertura dos Ajustes numa seção e o nome falado de uma cor.
 *
 * Ajustes: ficam no domínio de preferências com.apple.Accessibility (o do macOS, onde mora o
 * ApplicationAccessibilityEnabled). As chaves das outras funções são as do mOS (o nome da função sem o "AX"); sem a
 * chave, vale o padrão do macOS medido num Mac (macOS 27.2): imagens animadas ligadas, o resto desligado.
 * AXApplicationAccessibilityEnabled também liga quando um cliente AX já leu este processo (axserver.c).
 *
 * AXOpenSettingsFeature: o macOS 27.2 só abre a seção de estilos de legenda (AXSettingsFeatureCaptionStyles); para as
 * outras devolve NSCocoaErrorDomain 1 ("Settings type not supported"). O mOS faz o mesmo: a seção suportada abre o
 * painel Acessibilidade dos Ajustes (x-apple.systempreferences:com.apple.preference.universalaccess).
 *
 * AXNameFromColor: o nome em português (o idioma do sistema), montado pela tonalidade, pela saturação e pela
 * claridade percebida (L* do CIELAB a partir do sRGB): "vermelho escuro", "amarelo vivo muito claro", "cinza".
 */
#include "foundation.h"
#include "libc.h"

typedef double CGFloat_;
id objc_retain(id o);
void objc_release(id o);
u8 CFPreferencesGetAppBooleanValue(id key, id app, u8 *valid);
int cx_open_target(const char *target, const char *app, int by_ident, int timeout_ms);
int cx_ax_server_tem_cliente(void);
size_t CGColorGetNumberOfComponents(const void *c);
const CGFloat_ *CGColorGetComponents(const void *c);
const void *CGColorGetColorSpace(const void *c);
i32 CGColorSpaceGetModel(const void *s);
double pow(double x, double y);
double cbrt(double x);
void *dispatch_get_main_queue(void);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *_Block_copy(const void *b);
void _Block_release(const void *b);

/* ---------------------------------------------------------------- ajustes */

static u8 ajuste(const char *chave, u8 padrao) {
    u8 ok = 0;
    u8 v = CFPreferencesGetAppBooleanValue(cx_str(chave), cx_str("com.apple.Accessibility"), &ok);
    return ok ? (v ? 1 : 0) : padrao;
}

u8 AXPrefersHorizontalTextLayout(void) { return ajuste("PrefersHorizontalTextLayout", 0); }
u8 AXAnimatedImagesEnabled(void) { return ajuste("AnimatedImagesEnabled", 1); }
/* o Acesso Assistivo é um modo de sessão: o valor não muda durante a vida do processo (AXSettings.h) */
u8 AXAssistiveAccessEnabled(void) {
    static int lido = -1;
    if (lido < 0) lido = ajuste("AssistiveAccessEnabled", 0);
    return (u8)lido;
}
u8 AXPrefersActionSliderAlternative(void) { return ajuste("PrefersActionSliderAlternative", 0); }
u8 AXShowBordersEnabled(void) { return ajuste("ShowBordersEnabled", 0); }
u8 AXReduceHighlightingEffectsEnabled(void) { return ajuste("ReduceHighlightingEffectsEnabled", 0); }
u8 AXApplicationAccessibilityEnabled(void) {
    return ajuste("ApplicationAccessibilityEnabled", 0) || cx_ax_server_tem_cliente() ? 1 : 0;
}

/* ---------------------------------------------------------------- abrir os Ajustes numa seção */

enum { AX_FEATURE_CAPTION_STYLES = 6 };   /* AXSettingsFeature (AXSettings.h): 1 PersonalVoice ... 6 CaptionStyles */

u8 AXOpenSettingsFeatureIsSupported(long feature) { return feature == AX_FEATURE_CAPTION_STYLES; }

typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id); void *desc; } ax_bloco_t;
typedef struct { void *bloco; id erro; } ax_fim_t;

static void ax_fim(void *ctx) {
    ax_fim_t *f = (ax_fim_t *)ctx;
    ax_bloco_t *b = (ax_bloco_t *)f->bloco;
    b->invoke(b, f->erro);
    _Block_release(b);
    if (f->erro) objc_release(f->erro);
    free(f);
}

void AXOpenSettingsFeature(long feature, void *completion) {
    id erro = 0;
    if (!AXOpenSettingsFeatureIsSupported(feature) ||
        cx_open_target("x-apple.systempreferences:com.apple.preference.universalaccess", 0, 0, 5000) != 0) {
        id info = MSG(id, (id)cx_class_named("NSDictionary"), "dictionaryWithObject:forKey:",
                      cx_str("Não foi possível abrir os Ajustes. Esse tipo de ajuste não é suportado."),
                      cx_str("NSLocalizedDescription"));
        erro = objc_retain(MSG(id, (id)cx_class_named("NSError"), "errorWithDomain:code:userInfo:",
                               cx_str("NSCocoaErrorDomain"), (i64)1, info));
    }
    if (!completion) { if (erro) objc_release(erro); return; }
    /* o bloco é chamado depois, na fila principal, como o retorno de uma abertura assíncrona */
    ax_fim_t *f = (ax_fim_t *)malloc(sizeof *f);
    if (!f) { ((ax_bloco_t *)completion)->invoke(completion, erro); if (erro) objc_release(erro); return; }
    f->bloco = _Block_copy(completion);
    f->erro = erro;
    dispatch_async_f(dispatch_get_main_queue(), f, ax_fim);
}

/* ---------------------------------------------------------------- nome falado de uma cor */

static double lin(double c) { return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }
static double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

static const char *nome_tom(double h, double L, double s) {
    /* h em graus; marrom = laranja/vermelho/amarelo escuros; rosa = vermelho/magenta claros e pouco saturados */
    if (h >= 8 && h < 50 && L < 42) return "marrom";
    if ((h >= 330 || h < 12) && L >= 70 && s < 0.6) return "rosa";
    if (h < 12 || h >= 345) return "vermelho";
    if (h < 42) return "laranja";
    if (h < 68) return "amarelo";
    if (h < 160) return "verde";
    if (h < 195) return "ciano";
    if (h < 222) return "azul-celeste";
    if (h < 258) return "azul";
    if (h < 290) return "roxo";
    if (h < 330) return "magenta";
    return "rosa";
}

id AXNameFromColor(const void *color) {
    if (!color) return cx_str("");
    size_t n = CGColorGetNumberOfComponents(color);
    const CGFloat_ *c = CGColorGetComponents(color);
    i32 modelo = CGColorSpaceGetModel(CGColorGetColorSpace(color));
    double r = 0, g = 0, b = 0;
    if (!c || !n) return cx_str("");
    if (modelo == 2 && n >= 4) {          /* CMYK */
        double k = clamp01(c[3]);
        r = (1 - clamp01(c[0])) * (1 - k); g = (1 - clamp01(c[1])) * (1 - k); b = (1 - clamp01(c[2])) * (1 - k);
    } else if (n >= 3) {
        r = clamp01(c[0]); g = clamp01(c[1]); b = clamp01(c[2]);
    } else {                              /* cinza (+ alfa) */
        r = g = b = clamp01(c[0]);
    }
    double mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), d = mx - mn;
    double Y = 0.2126 * lin(r) + 0.7152 * lin(g) + 0.0722 * lin(b);
    double L = Y > 216.0 / 24389.0 ? 116.0 * cbrt(Y) - 16.0 : Y * 24389.0 / 27.0;   /* L* de 0 a 100 */
    char out[96];
    if (d < 0.06) {                       /* sem tonalidade */
        if (L < 8) return cx_str("preto");
        if (L > 97) return cx_str("branco");
        snprintf(out, sizeof out, "cinza%s", L < 22 ? " muito escuro" : L < 40 ? " escuro" : L > 88 ? " muito claro" : L > 80 ? " claro" : "");
        return cx_str(out);
    }
    double h;
    if (mx == r) h = 60.0 * ((g - b) / d); else if (mx == g) h = 60.0 * ((b - r) / d + 2); else h = 60.0 * ((r - g) / d + 4);
    if (h < 0) h += 360;
    double s = mx > 0 ? d / mx : 0;       /* saturação do HSV */
    const char *tom = nome_tom(h, L, s);
    const char *sat = s < 0.3 ? (L >= 60 ? " pastel" : " acinzentado") : (s > 0.9 && mx > 0.9 ? " vivo" : "");
    const char *luz = L < 25 ? " muito escuro" : L < 45 ? " escuro" : L > 92 ? " muito claro" : L > 80 ? " claro" : "";
    if (!strcmp(tom, "marrom") && !strcmp(luz, " escuro")) luz = "";
    snprintf(out, sizeof out, "%s%s%s", tom, sat, luz);
    return cx_str(out);
}
