/*
 * mOS libSystem — os tamanhos de mídia da PWG 5101.1 (cups/pwg.h): a tabela com os nomes PWG, legados e de PPD,
 * a busca por nome ou por dimensão (tolerância de 0,5 mm, como no CUPS), os tamanhos personalizados
 * ("custom_..." e "Custom.WxH" do PPD), pwgFormatSizeName e pwgInitSize a partir do media / media-col de um job.
 */
#include "cups_onda13.h"

#include "cups_onda13_midias.inc"

#define N_MIDIAS ((int)(sizeof cups13_midias / sizeof cups13_midias[0]))
#define TOLERANCIA 50                       /* centésimos de milímetro */

/* o CUPS devolve os tamanhos personalizados num registro só, reaproveitado a cada chamada */
static pwg_media_t cups13_midia_pers;
static char cups13_pers_pwg[128], cups13_pers_ppd[64];

/* ---------------------------------------------------------------- formatação */
static void fmt_pol(char *b, size_t n, int v) {
    int mil = (int)(((long long)v * 1000 + 1270) / 2540);
    int i = mil / 1000, f = mil % 1000;
    if (!f) snprintf(b, n, "%d", i);
    else if (f % 100 == 0) snprintf(b, n, "%d.%01d", i, f / 100);
    else if (f % 10 == 0) snprintf(b, n, "%d.%02d", i, f / 10);
    else snprintf(b, n, "%d.%03d", i, f);
}
static void fmt_mm(char *b, size_t n, int v) {
    int i = v / 100, f = v % 100;
    if (!f) snprintf(b, n, "%d", i);
    else if (f % 10 == 0) snprintf(b, n, "%d.%01d", i, f / 10);
    else snprintf(b, n, "%d.%02d", i, f);
}
static int nome_ok(const char *s) {
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_')) return 0;
    }
    return 1;
}
int pwgFormatSizeName(char *kw, size_t kwsize, const char *prefixo, const char *nome, int largura, int comprimento,
                      const char *unidades) {
    if (!kw || kwsize < 32 || largura < 0 || comprimento < 0 ||
        (unidades && strcmp(unidades, "in") && strcmp(unidades, "mm"))) {
        if (kw && kwsize) *kw = 0;
        return 0;
    }
    if ((nome && !nome_ok(nome)) || (prefixo && !nome_ok(prefixo))) { *kw = 0; return 0; }
    if (prefixo && !strcmp(prefixo, "disc")) largura = 4000;   /* discos: largura fixa de 40 mm */
    if (!unidades) unidades = (largura % 635 == 0 && comprimento % 635 == 0) ? "in" : "mm";
    char w[32], l[32], dims[80];
    if (!strcmp(unidades, "in")) { fmt_pol(w, sizeof w, largura); fmt_pol(l, sizeof l, comprimento); }
    else { fmt_mm(w, sizeof w, largura); fmt_mm(l, sizeof l, comprimento); }
    snprintf(dims, sizeof dims, "%sx%s%s", w, l, unidades);
    if (!prefixo) prefixo = !strcmp(unidades, "in") ? "oe" : "om";
    if (!nome) nome = dims;
    int n = snprintf(kw, kwsize, "%s_%s_%s", prefixo, nome, dims);
    if (n < 0 || (size_t)n >= kwsize) { *kw = 0; return 0; }
    return 1;
}

/* preenche o registro personalizado; o nome de PPD é a dimensão sem o "in" */
static pwg_media_t *pers(const char *pwg, int w, int l) {
    snprintf(cups13_pers_pwg, sizeof cups13_pers_pwg, "%s", pwg);
    const char *d = strrchr(cups13_pers_pwg, '_');
    d = d ? d + 1 : cups13_pers_pwg;
    snprintf(cups13_pers_ppd, sizeof cups13_pers_ppd, "%s", d);
    size_t n = strlen(cups13_pers_ppd);
    if (n > 2 && !strcmp(cups13_pers_ppd + n - 2, "in")) cups13_pers_ppd[n - 2] = 0;
    cups13_midia_pers.pwg = cups13_pers_pwg;
    cups13_midia_pers.legacy = 0;
    cups13_midia_pers.ppd = cups13_pers_ppd;
    cups13_midia_pers.width = w;
    cups13_midia_pers.length = l;
    return &cups13_midia_pers;
}

/* ---------------------------------------------------------------- buscas */
pwg_media_t *pwgMediaForSize(int largura, int comprimento) {
    if (largura <= 0 || comprimento <= 0) return 0;
    const pwg_media_t *melhor = 0;
    int dmelhor = 0x7fffffff;
    for (int i = 0; i < N_MIDIAS; i++) {
        int dw = largura - cups13_midias[i].width, dl = comprimento - cups13_midias[i].length;
        if (dw < 0) dw = -dw;
        if (dl < 0) dl = -dl;
        if (dw <= TOLERANCIA && dl <= TOLERANCIA && dw + dl < dmelhor) { melhor = &cups13_midias[i]; dmelhor = dw + dl; }
    }
    if (melhor) return (pwg_media_t *)melhor;
    char kw[128];
    if (!pwgFormatSizeName(kw, sizeof kw, "custom", 0, largura, comprimento, 0)) return 0;
    return pers(kw, largura, comprimento);
}
pwg_media_t *pwgMediaForLegacy(const char *legado) {
    if (!legado) return 0;
    for (int i = 0; i < N_MIDIAS; i++)
        if (cups13_midias[i].legacy && !strcmp(cups13_midias[i].legacy, legado)) return (pwg_media_t *)&cups13_midias[i];
    return 0;
}

/* lê "WxH" com decimais; devolve o ponteiro depois da altura ou NULL */
static const char *le_dims(const char *s, double *w, double *h) {
    char *f;
    *w = strtod(s, &f);
    if (f == s && *s != 'x') return 0;
    if (*f != 'x') return 0;
    s = f + 1;
    *h = strtod(s, &f);
    return f;
}
/* fator da unidade para centésimos de milímetro; 0 se desconhecida */
static double fator(const char *u, double padrao) {
    if (!*u) return padrao;
    if (!strcmp(u, "in")) return 2540.0;
    if (!strcmp(u, "mm")) return 100.0;
    if (!strcmp(u, "cm")) return 1000.0;
    if (!strcmp(u, "m")) return 100000.0;
    if (!strcmp(u, "ft")) return 30480.0;
    if (!strcmp(u, "pt")) return 2540.0 / 72.0;
    return 0;
}
pwg_media_t *pwgMediaForPWG(const char *pwg) {
    if (!pwg) return 0;
    for (int i = 0; i < N_MIDIAS; i++)
        if (!strcmp(cups13_midias[i].pwg, pwg)) return (pwg_media_t *)&cups13_midias[i];
    /* "prefixo_nome_WxHunidade" */
    const char *a = strchr(pwg, '_'), *b = strrchr(pwg, '_');
    if (!a || a == b) return 0;
    double w, h;
    const char *u = le_dims(b + 1, &w, &h);
    if (!u) return 0;
    int pol = !strcmp(u, "in");
    if (!pol && *u && strcmp(u, "mm")) return 0;
    double k = pol ? 2540.0 : 100.0;
    pwg_media_t *m = pers(pwg, (int)(w * k), (int)(h * k));
    if (!pol && !*u) snprintf(cups13_pers_ppd + strlen(cups13_pers_ppd), sizeof cups13_pers_ppd - strlen(cups13_pers_ppd), "mm");
    return m;
}
pwg_media_t *pwgMediaForPPD(const char *ppd) {
    if (!ppd) return 0;
    for (int i = 0; i < N_MIDIAS; i++)
        if (cups13_midias[i].ppd && !strcmp(cups13_midias[i].ppd, ppd)) return (pwg_media_t *)&cups13_midias[i];
    double w = 0, h = 0, k;
    const char *u;
    char kw[128];
    if (!strncmp(ppd, "Custom.", 7)) {
        /* tamanho personalizado do PPD: sem unidade, em pontos */
        if (!(u = le_dims(ppd + 7, &w, &h)) || !(k = fator(u, 2540.0 / 72.0))) return 0;
        int iw = (int)(w * k), ih = (int)(h * k);
        if (!pwgFormatSizeName(kw, sizeof kw, "custom", ppd + 7, iw, ih, 0)) return 0;
        return pers(kw, iw, ih);
    }
    /* "WxH" solto: em polegadas */
    if (!(u = le_dims(ppd, &w, &h)) || u == ppd || !(k = fator(u, 2540.0))) return 0;
    int iw = (int)(w * k), ih = (int)(h * k);
    if (!pwgFormatSizeName(kw, sizeof kw, 0, 0, iw, ih, 0)) return 0;
    return pers(kw, iw, ih);
}

/* ---------------------------------------------------------------- tamanho de um job */
int pwgInitSize(pwg_size_t *t, ipp_t *job, int *margens) {
    if (!t || !job) return 0;
    memset(t, 0, sizeof *t);
    if (margens) *margens = 0;
    ipp_attribute_t *col = ippFindAttribute(job, "media-col", IPP_TAG_BEGIN_COLLECTION);
    if (col) {
        ipp_t *c = ippGetCollection(col, 0);
        ipp_attribute_t *ms = ippFindAttribute(c, "media-size", IPP_TAG_BEGIN_COLLECTION);
        if (ms) {
            ipp_t *s = ippGetCollection(ms, 0);
            ipp_attribute_t *x = ippFindAttribute(s, "x-dimension", IPP_TAG_INTEGER);
            ipp_attribute_t *y = ippFindAttribute(s, "y-dimension", IPP_TAG_INTEGER);
            if (!x || !y) return 0;
            t->width = ippGetInteger(x, 0);
            t->length = ippGetInteger(y, 0);
        } else return 0;                            /* como o CUPS: media-col só vale com media-size */
        ipp_attribute_t *l = ippFindAttribute(c, "media-left-margin", IPP_TAG_INTEGER);
        ipp_attribute_t *b = ippFindAttribute(c, "media-bottom-margin", IPP_TAG_INTEGER);
        ipp_attribute_t *r = ippFindAttribute(c, "media-right-margin", IPP_TAG_INTEGER);
        ipp_attribute_t *tp = ippFindAttribute(c, "media-top-margin", IPP_TAG_INTEGER);
        if (l && b && r && tp) {
            t->left = ippGetInteger(l, 0); t->bottom = ippGetInteger(b, 0);
            t->right = ippGetInteger(r, 0); t->top = ippGetInteger(tp, 0);
            if (margens) *margens = 1;
        }
        return 1;
    }
    /* media (name ou keyword); PageSize e PageRegion só como name, a ordem do CUPS */
    ipp_attribute_t *md = ippFindAttribute(job, "media", IPP_TAG_NAME);
    if (!md) md = ippFindAttribute(job, "media", IPP_TAG_KEYWORD);
    if (!md) md = ippFindAttribute(job, "PageSize", IPP_TAG_NAME);
    if (!md) md = ippFindAttribute(job, "PageRegion", IPP_TAG_NAME);
    if (!md) return 0;
    const char *v = ippGetString(md, 0, 0);
    pwg_media_t *m;
    if (!v || !((m = pwgMediaForPWG(v)) || (m = pwgMediaForLegacy(v)) || (m = pwgMediaForPPD(v)))) return 0;
    t->width = m->width;
    t->length = m->length;
    return 1;
}
