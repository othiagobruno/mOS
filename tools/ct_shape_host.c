/* Host: substituição GSUB e kerning do ct_shape.c contra a saída do CoreText do macOS 27
 * (CTFontTransformGlyphsWithLanguage com as opções padrão, corpo 12) nas fontes da árvore (Inter e JetBrains Mono).
 * A segunda parte ("linha") confere o cts_line, que o CTLine do mOS usa, contra o CTLineCreateWithAttributedString do
 * macOS: glifos, avanços e índices de cada run depois das ligaduras (os componentes somem) e do kerning, com
 * kCTKernAttributeName (0 desliga o par, outro valor soma ao avanço) e kCTLigatureAttributeName.
 * Os valores esperados foram medidos chamando o CoreText no host; aqui só entram o ct_shape.c e as tabelas das fontes.
 *   cc -std=c11 -O1 -Wall -DCT_SHAPE_HOST -Iuserland/libsystem tools/ct_shape_host.c userland/libsystem/ct_shape.c \
 *      -o /tmp/ct_shape_host && /tmp/ct_shape_host assets/fonts/Inter-Regular.ttf \
 *      root/mOS/Sistema/Biblioteca/Fontes/JetBrainsMono-Regular.ttf
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ct_shape.h"

typedef struct { const char *txt; int n; unsigned short in[8]; double ain[8]; unsigned short out[8]; double aout[8]; } caso_t;

/* Inter-Regular.ttf, upem 2048 */
static const caso_t inter[] = {
    {"AV", 2, {2,456,}, {8.2793,8.2793,}, {2,456,}, {7.4590,8.2793,}},
    {"ffi", 3, {647,647,689,}, {4.4414,4.4414,2.9062,}, {647,647,689,}, {3.9727,4.4414,2.9062,}},
    {"office", 6, {790,647,647,689,586,614,}, {7.1953,4.4414,4.4414,2.9062,6.8555,6.9961,}, {790,647,647,689,586,614,}, {7.1953,3.9727,4.4414,2.9062,6.8555,6.9961,}},
    {"WAVE", 4, {459,2,456,95,}, {11.8242,8.2793,8.2793,7.2129,}, {459,2,456,95,}, {11.1445,7.4590,8.2793,7.2129,}},
    {"To", 2, {411,790,}, {7.7461,7.1953,}, {411,790,}, {6.8086,7.1953,}},
    {"->", 2, {1459,1517,}, {5.5195,7.9395,}, {1805,65535,}, {11.4492,0.0000,}},
    {"LT", 2, {281,411,}, {6.7852,7.7461,}, {281,411,}, {5.6309,7.7461,}},
    {"Ya", 2, {472,507,}, {8.1445,6.7383,}, {472,507,}, {7.2949,6.7383,}},
    {"1/2", 3, {1342,1455,1343,}, {4.8809,4.3242,7.3184,}, {1342,1455,1343,}, {4.8809,4.3242,7.3184,}},
    {"fi", 2, {647,689,}, {4.4414,2.9062,}, {647,689,}, {4.4414,2.9062,}},
    {"P.", 2, {375,1502,}, {7.6641,3.4570,}, {375,1502,}, {7.2598,3.4570,}},
    {"Te", 2, {411,614,}, {7.7461,6.9961,}, {411,614,}, {6.8086,6.9961,}},
    {"-->", 3, {1459,1459,1517,}, {5.5195,5.5195,7.9395,}, {1806,65535,65535,}, {16.0898,0.0000,0.0000,}},
    {"x->y", 4, {993,1459,1517,998,}, {6.5508,5.5195,7.9395,6.7441,}, {993,1805,65535,998,}, {6.2812,11.4492,0.0000,6.7441,}},
};
/* JetBrainsMono-Regular.ttf, upem 1000: ligaduras por 'calt' encadeado, sem mudar a contagem */
static const caso_t jbm[] = {
    {"->", 2, {855,1051,}, {7.2000,7.2000,}, {1742,881,}, {7.2000,7.2000,}},
    {"==", 2, {1049,1049,}, {7.2000,7.2000,}, {1742,1571,}, {7.2000,7.2000,}},
    {"!=", 2, {814,1049,}, {7.2000,7.2000,}, {1742,912,}, {7.2000,7.2000,}},
    {"www", 3, {362,362,362,}, {7.2000,7.2000,7.2000,}, {362,362,362,}, {7.2000,7.2000,7.2000,}},
    {"a->b", 4, {189,855,1051,214,}, {7.2000,7.2000,7.2000,7.2000,}, {189,1742,881,214,}, {7.2000,7.2000,7.2000,7.2000,}},
    {"<=>", 3, {1052,1049,1051,}, {7.2000,7.2000,7.2000,}, {1742,1742,1611,}, {7.2000,7.2000,7.2000,}},
    {"===", 3, {1049,1049,1049,}, {7.2000,7.2000,7.2000,}, {1742,1742,1572,}, {7.2000,7.2000,7.2000,}},
    {"//", 2, {829,829,}, {7.2000,7.2000,}, {1742,939,}, {7.2000,7.2000,}},
    {"fi", 2, {244,255,}, {7.2000,7.2000,}, {244,255,}, {7.2000,7.2000,}},
};

static unsigned char *ler(const char *p, long *n) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc((size_t)*n);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) { fclose(f); free(b); return 0; }
    fclose(f);
    return b;
}
static unsigned be16(const unsigned char *p) { return (unsigned)p[0] << 8 | p[1]; }
static unsigned be32(const unsigned char *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
static const unsigned char *tab(const unsigned char *f, long n, const char *tag, long *len) {
    unsigned nt = be16(f + 4);
    for (unsigned i = 0; i < nt && 12 + 16 * (long)(i + 1) <= n; i++) {
        const unsigned char *r = f + 12 + 16 * i;
        if (!memcmp(r, tag, 4)) { *len = be32(r + 12); return f + be32(r + 8); }
    }
    *len = 0;
    return 0;
}
static int falhas, oks;
static void rodar(const char *arq, const caso_t *cs, int ncs) {
    long n = 0, l;
    unsigned char *f = ler(arq, &n);
    if (!f) { printf("FALHA: não abriu %s\n", arq); falhas++; return; }
    cts_font_t ft = {0};
    ft.gsub = tab(f, n, "GSUB", &ft.ngsub); ft.gpos = tab(f, n, "GPOS", &ft.ngpos);
    ft.gdef = tab(f, n, "GDEF", &ft.ngdef); ft.kern = tab(f, n, "kern", &ft.nkern);
    const unsigned char *head = tab(f, n, "head", &l), *hhea = tab(f, n, "hhea", &l), *hmtx = tab(f, n, "hmtx", &l);
    double upem = be16(head + 18);
    unsigned nhm = be16(hhea + 34);
    static const unsigned feats[] = {CTS_TAG('c','c','m','p'), CTS_TAG('l','o','c','l'), CTS_TAG('r','l','i','g'), CTS_TAG('l','i','g','a'),
                                     CTS_TAG('c','l','i','g'), CTS_TAG('c','a','l','t'), CTS_TAG('r','c','l','t')};
    for (int c = 0; c < ncs; c++) {
        unsigned short g[8];
        int dx[8] = {0};
        double adv[8];
        memcpy(g, cs[c].in, sizeof g);
        cts_substitute(&ft, 0, feats, 7, g, cs[c].n);
        for (int i = 0; i < cs[c].n; i++) {
            if (g[i] == CTS_DELETED) adv[i] = 0;
            else if (g[i] != cs[c].in[i]) adv[i] = be16(hmtx + 4 * (g[i] < nhm ? g[i] : nhm - 1)) * 12.0 / upem;
            else adv[i] = cs[c].ain[i];
        }
        cts_kern(&ft, 0, g, cs[c].n, dx);
        int ok = 1;
        for (int i = 0; i < cs[c].n; i++) {
            adv[i] += dx[i] * 12.0 / upem;
            if (g[i] != cs[c].out[i] || fabs(adv[i] - cs[c].aout[i]) > 0.0006) ok = 0;
        }
        if (ok) { oks++; printf("ok   %s \"%s\"\n", strrchr(arq, '/') ? strrchr(arq, '/') + 1 : arq, cs[c].txt); continue; }
        falhas++;
        printf("FALHA: %s \"%s\":", arq, cs[c].txt);
        for (int i = 0; i < cs[c].n; i++) printf(" %u/%.4f (esperado %u/%.4f)", g[i], adv[i], cs[c].out[i], cs[c].aout[i]);
        printf("\n");
    }
    free(f);
}
/* ---------------------------------------------------------------- linha: cts_line contra o CTLine do macOS
 * kern: por caractere, 'k' = kCTKernAttributeName = kv nesse caractere; liga = kCTLigatureAttributeName (-1 = ausente).
 * Saída do macOS: os glifos de todos os runs, na ordem, com avanço e índice no texto. */
typedef struct {
    const char *txt; int n; const char *kern; double kv; int liga;
    unsigned short in[16]; int nout; unsigned short out[16]; double aout[16]; long iout[16]; double w;
} linha_t;
static const linha_t linha_inter[] = {
    {"AV", 2, "", 0.0, -1, {2,456,}, 2, {2,456,}, {7.4590,8.2793,}, {0,1,}, 15.7383},
    {"WAVE", 4, "", 0.0, -1, {459,2,456,95,}, 4, {459,2,456,95,}, {11.1445,7.4590,8.2793,7.2129,}, {0,1,2,3,}, 34.0957},
    {"office", 6, "", 0.0, -1, {790,647,647,689,586,614,}, 6, {790,647,647,689,586,614,}, {7.1953,3.9727,4.4414,2.9062,6.8555,6.9961,}, {0,1,2,3,4,5,}, 32.3672},
    {"To", 2, "", 0.0, -1, {411,790,}, 2, {411,790,}, {6.8086,7.1953,}, {0,1,}, 14.0039},
    {"-->", 3, "", 0.0, -1, {1459,1459,1517,}, 1, {1806,}, {16.0898,}, {0,}, 16.0898},
    {"x->y", 4, "", 0.0, -1, {993,1459,1517,998,}, 3, {993,1805,998,}, {6.2812,11.4492,6.7441,}, {0,1,3,}, 24.4746},
    {"Type --> x", 10, "", 0.0, -1, {411,998,843,614,1777,1459,1459,1517,1777,993,}, 8, {411,998,843,614,1777,1806,1777,993,}, {6.9961,6.7441,7.3477,6.9961,3.3750,16.0898,3.3750,6.5508,}, {0,1,2,3,4,5,8,9,}, 57.4746},
    {"AVA", 3, "", 0.0, -1, {2,456,2,}, 3, {2,456,2,}, {7.4590,7.4590,8.2793,}, {0,1,2,}, 23.1973},
    {"A V", 3, "", 0.0, -1, {2,1777,456,}, 3, {2,1777,456,}, {8.2793,3.3750,8.2793,}, {0,1,2,}, 19.9336},
    {"LTAV.", 5, "", 0.0, -1, {281,411,2,456,1502,}, 5, {281,411,2,456,1502,}, {5.6309,6.7266,7.4590,7.1250,3.4570,}, {0,1,2,3,4,}, 30.3984},
    {"AV", 2, "k.", 0.0, -1, {2,456,}, 2, {2,456,}, {8.2793,8.2793,}, {0,1,}, 16.5586},
    {"AV", 2, ".k", 0.0, -1, {2,456,}, 2, {2,456,}, {8.2793,8.2793,}, {0,1,}, 16.5586},
    {"AVA", 3, ".k.", 0.0, -1, {2,456,2,}, 3, {2,456,2,}, {8.2793,8.2793,8.2793,}, {0,1,2,}, 24.8379},
    {"AVA", 3, "k..", 0.0, -1, {2,456,2,}, 3, {2,456,2,}, {8.2793,7.4590,8.2793,}, {0,1,2,}, 24.0176},
    {"x->y", 4, ".k..", 0.0, -1, {993,1459,1517,998,}, 3, {993,1805,998,}, {6.5508,11.4492,6.7441,}, {0,1,3,}, 24.7441},
    {"AV", 2, "kk", 2.0, -1, {2,456,}, 2, {2,456,}, {9.4590,10.2793,}, {0,1,}, 19.7383},
    {"x->y", 4, "kkkk", 2.0, -1, {993,1459,1517,998,}, 3, {993,1805,998,}, {8.2812,13.4492,8.7441,}, {0,1,3,}, 30.4746},
    {"WAVE", 4, "kkkk", -1.0, -1, {459,2,456,95,}, 4, {459,2,456,95,}, {10.1445,6.4590,7.2793,6.2129,}, {0,1,2,3,}, 30.0957},
    {"x->y", 4, "", 0.0, 0, {993,1459,1517,998,}, 3, {993,1805,998,}, {6.2812,11.4492,6.7441,}, {0,1,3,}, 24.4746},
    {"x->y", 4, "", 0.0, 2, {993,1459,1517,998,}, 3, {993,1805,998,}, {6.2812,11.4492,6.7441,}, {0,1,3,}, 24.4746},
    {"ΑΥΛΑ", 4, "", 0.0, -1, {33,484,60,33,}, 4, {33,484,60,33,}, {7.3945,7.2598,8.4551,8.2793,}, {0,1,2,3,}, 31.3887},
    {"ГАЛЯ", 4, "", 0.0, -1, {2429,48,1078,1099,}, 4, {2429,48,1078,1099,}, {5.9238,8.2793,8.9766,7.7227,}, {0,1,2,3,}, 30.9023},
    {"Yes, AWAY", 9, "", 0.0, -1, {472,614,871,1501,1777,2,459,2,472,}, 9, {472,614,871,1501,1777,2,459,2,472,}, {7.2246,6.9961,6.3340,3.4570,3.3750,7.5996,11.1445,7.3945,8.1445,}, {0,1,2,3,4,5,6,7,8,}, 61.6699},
};
static const linha_t linha_jbm[] = {
    {"a->b", 4, "", 0.0, -1, {189,855,1051,214,}, 4, {189,1742,881,214,}, {7.2000,7.2000,7.2000,7.2000,}, {0,1,2,3,}, 28.8000},
    {"!==", 3, "", 0.0, -1, {814,1049,1049,}, 3, {1742,1742,913,}, {7.2000,7.2000,7.2000,}, {0,1,2,}, 21.6000},
    {"www", 3, "", 0.0, -1, {362,362,362,}, 3, {362,362,362,}, {7.2000,7.2000,7.2000,}, {0,1,2,}, 21.6000},
    {"x => y", 6, "", 0.0, -1, {367,958,1049,1051,958,368,}, 6, {367,958,1742,1574,958,368,}, {7.2000,7.2000,7.2000,7.2000,7.2000,7.2000,}, {0,1,2,3,4,5,}, 43.2000},
    {"->", 2, "kk", 1.0, -1, {855,1051,}, 2, {1742,881,}, {8.2000,8.2000,}, {0,1,}, 16.4000},
};
static void rodar_linha(const char *arq, const linha_t *cs, int ncs) {
    long n = 0, l;
    unsigned char *f = ler(arq, &n);
    if (!f) { printf("FALHA: não abriu %s\n", arq); falhas++; return; }
    cts_font_t ft = {0};
    ft.gsub = tab(f, n, "GSUB", &ft.ngsub); ft.gpos = tab(f, n, "GPOS", &ft.ngpos);
    ft.gdef = tab(f, n, "GDEF", &ft.ngdef); ft.kern = tab(f, n, "kern", &ft.nkern);
    const unsigned char *head = tab(f, n, "head", &l), *hhea = tab(f, n, "hhea", &l), *hmtx = tab(f, n, "hmtx", &l);
    double upem = be16(head + 18), k = 12.0 / upem;
    unsigned nhm = be16(hhea + 34);
    for (int c = 0; c < ncs; c++) {
        const linha_t *t = &cs[c];
        unsigned short g[16];
        int dx[16] = {0};
        unsigned char off[16] = {0};
        double track[16], adv[16];
        /* o script que o coretext_spi.inc tira do primeiro caractere com script (grego e cirílico nos casos) */
        unsigned char b0 = (unsigned char)t->txt[0];
        unsigned script = (b0 == 0xCE || b0 == 0xCF) ? CTS_TAG('g', 'r', 'e', 'k') : (b0 == 0xD0 || b0 == 0xD1) ? CTS_TAG('c', 'y', 'r', 'l') : 0;
        for (int i = 0; i < t->n; i++) {
            int has = t->kern[0] && t->kern[i] == 'k';
            track[i] = has ? t->kv : 0;
            off[i] = has && t->kv == 0;
            g[i] = t->in[i];
            adv[i] = be16(hmtx + 4 * (g[i] < nhm ? g[i] : nhm - 1)) * k + track[i];
        }
        cts_line(&ft, script, t->liga < 0 ? 1 : t->liga, g, t->n, off, dx);
        unsigned short og[16]; double oa[16]; long oi[16]; int no = 0;
        double w = 0;
        for (int i = 0; i < t->n; i++) {
            if (g[i] == CTS_DELETED) continue;
            if (g[i] != t->in[i]) adv[i] = be16(hmtx + 4 * (g[i] < nhm ? g[i] : nhm - 1)) * k + track[i];
            adv[i] += dx[i] * k;
            og[no] = g[i]; oa[no] = adv[i]; oi[no] = i; no++;
            w += adv[i];
        }
        int ok = no == t->nout && fabs(w - t->w) < 0.002;
        for (int i = 0; ok && i < no; i++) ok = og[i] == t->out[i] && oi[i] == t->iout[i] && fabs(oa[i] - t->aout[i]) < 0.0006;
        const char *nome = strrchr(arq, '/') ? strrchr(arq, '/') + 1 : arq;
        if (ok) { oks++; printf("ok   linha %s \"%s\" kern=\"%s\"/%.0f liga=%d\n", nome, t->txt, t->kern, t->kv, t->liga); continue; }
        falhas++;
        printf("FALHA: linha %s \"%s\" kern=\"%s\" liga=%d: %d glifos, largura %.4f (esperado %d, %.4f):", nome, t->txt, t->kern, t->liga, no, w, t->nout, t->w);
        for (int i = 0; i < no; i++) printf(" %u/%.4f/i%ld", og[i], oa[i], oi[i]);
        printf("\n");
    }
    free(f);
}
int main(int argc, char **argv) {
    const char *in = argc > 1 ? argv[1] : "assets/fonts/Inter-Regular.ttf";
    const char *jb = argc > 2 ? argv[2] : "root/mOS/Sistema/Biblioteca/Fontes/JetBrainsMono-Regular.ttf";
    rodar(in, inter, (int)(sizeof inter / sizeof inter[0]));
    rodar(jb, jbm, (int)(sizeof jbm / sizeof jbm[0]));
    rodar_linha(in, linha_inter, (int)(sizeof linha_inter / sizeof linha_inter[0]));
    rodar_linha(jb, linha_jbm, (int)(sizeof linha_jbm / sizeof linha_jbm[0]));
    printf("ct_shape: %d ok, %d falha(s)\n", oks, falhas);
    return falhas ? 1 : 0;
}
