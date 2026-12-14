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
        /* o mesmo caso pelo cts_shape, que é o que o CTLine do mOS chama (o tracking entra no primeiro glifo de cada
         * caractere, como no coretext_spi.inc) */
        {
            unsigned cps[16];
            const unsigned char *u8 = (const unsigned char *)t->txt;
            for (int i = 0; i < t->n && *u8; i++) {
                unsigned c = *u8++;
                if (c >= 0xE0) { c = (c & 15) << 12 | (u8[0] & 63) << 6 | (u8[1] & 63); u8 += 2; }
                else if (c >= 0xC0) { c = (c & 31) << 6 | (u8[0] & 63); u8 += 1; }
                cps[i] = c;
            }
            unsigned short sg[64]; long scl[64]; int sadv[64], sox[64], soy[64];
            for (int i = 0; i < t->n; i++) { sg[i] = t->in[i]; scl[i] = i; }
            cts_buf_t sb = {sg, scl, sadv, sox, soy, t->n, 64, 0};
            long m = cts_shape(&ft, script, t->liga < 0 ? 1 : t->liga, 0, 0, cps, off, hmtx, l, nhm, &sb);
            double sw = 0;
            int sok = m == t->nout;
            for (long v = 0; v < m; v++) {
                double a = sadv[v] * k + ((v == 0 || scl[v] != scl[v - 1]) ? track[scl[v]] : 0);
                sw += a;
                if (sok && (sg[v] != t->out[v] || scl[v] != t->iout[v] || fabs(a - t->aout[v]) >= 0.0006 || sox[v] || soy[v])) sok = 0;
            }
            if (fabs(sw - t->w) >= 0.002) sok = 0;
            if (!sok) {
                ok = 0;
                printf("  (cts_shape: %ld glifos, largura %.4f)\n", m, sw);
            }
        }
        const char *nome = strrchr(arq, '/') ? strrchr(arq, '/') + 1 : arq;
        if (ok) { oks++; printf("ok   linha %s \"%s\" kern=\"%s\"/%.0f liga=%d\n", nome, t->txt, t->kern, t->kv, t->liga); continue; }
        falhas++;
        printf("FALHA: linha %s \"%s\" kern=\"%s\" liga=%d: %d glifos, largura %.4f (esperado %d, %.4f):", nome, t->txt, t->kern, t->liga, no, w, t->nout, t->w);
        for (int i = 0; i < no; i++) printf(" %u/%.4f/i%ld", og[i], oa[i], oi[i]);
        printf("\n");
    }
    free(f);
}
/* ---------------------------------------------------------------- árabe: junção e shaping completo (cts_shape)
 * junta: para cada caractere c que a Noto Sans Arabic cobre, o CoreText do macOS em "beh c beh" — se o primeiro beh
 * ficou na forma inicial (c junta com o anterior) e se o último ficou na final (c junta com o seguinte). */
static const struct { unsigned c; int jp, jn; } junta_mac[] = {
    {0x0600,0,0}, {0x0601,0,0}, {0x0602,0,0}, {0x0603,0,0}, {0x0604,0,0}, {0x0605,0,0}, {0x0606,0,0}, {0x0607,0,0},
    {0x0608,0,0}, {0x0609,0,0}, {0x060A,0,0}, {0x060B,0,0}, {0x060C,0,0}, {0x060D,0,0}, {0x060E,0,0}, {0x060F,0,0},
    {0x0610,1,1}, {0x0611,1,1}, {0x0612,1,1}, {0x0613,1,1}, {0x0614,1,1}, {0x0615,1,1}, {0x0616,1,1}, {0x0617,1,1},
    {0x0618,1,1}, {0x0619,1,1}, {0x061A,1,1}, {0x061B,0,0}, {0x061C,1,1}, {0x061D,0,0}, {0x061E,0,0}, {0x061F,0,0},
    {0x0620,1,1}, {0x0621,0,0}, {0x0622,1,0}, {0x0623,1,0}, {0x0624,1,0}, {0x0625,1,0}, {0x0626,1,1}, {0x0627,1,0},
    {0x0628,1,1}, {0x0629,1,0}, {0x062A,1,1}, {0x062B,1,1}, {0x062C,1,1}, {0x062D,1,1}, {0x062E,1,1}, {0x062F,1,0},
    {0x0630,1,0}, {0x0631,1,0}, {0x0632,1,0}, {0x0633,1,1}, {0x0634,1,1}, {0x0635,1,1}, {0x0636,1,1}, {0x0637,1,1},
    {0x0638,1,1}, {0x0639,1,1}, {0x063A,1,1}, {0x063B,1,1}, {0x063C,1,1}, {0x063D,1,1}, {0x063E,1,1}, {0x063F,1,1},
    {0x0640,1,1}, {0x0641,1,1}, {0x0642,1,1}, {0x0643,1,1}, {0x0644,1,1}, {0x0645,1,1}, {0x0646,1,1}, {0x0647,1,1},
    {0x0648,1,0}, {0x0649,1,1}, {0x064A,1,1}, {0x064B,1,1}, {0x064C,1,1}, {0x064D,1,1}, {0x064E,1,1}, {0x064F,1,1},
    {0x0650,1,1}, {0x0651,1,1}, {0x0652,1,1}, {0x0653,1,1}, {0x0654,1,1}, {0x0655,1,1}, {0x0656,1,1}, {0x0657,1,1},
    {0x0658,1,1}, {0x0659,1,1}, {0x065A,1,1}, {0x065B,1,1}, {0x065C,1,1}, {0x065D,1,1}, {0x065E,1,1}, {0x065F,1,1},
    {0x0660,0,0}, {0x0661,0,0}, {0x0662,0,0}, {0x0663,0,0}, {0x0664,0,0}, {0x0665,0,0}, {0x0666,0,0}, {0x0667,0,0},
    {0x0668,0,0}, {0x0669,0,0}, {0x066A,0,0}, {0x066B,0,0}, {0x066C,0,0}, {0x066D,0,0}, {0x066E,1,1}, {0x066F,1,1},
    {0x0670,1,1}, {0x0671,1,0}, {0x0672,1,0}, {0x0673,1,0}, {0x0674,0,0}, {0x0675,1,0}, {0x0676,1,0}, {0x0677,1,0},
    {0x0678,1,1}, {0x0679,1,1}, {0x067A,1,1}, {0x067B,1,1}, {0x067C,1,1}, {0x067D,1,1}, {0x067E,1,1}, {0x067F,1,1},
    {0x0680,1,1}, {0x0681,1,1}, {0x0682,1,1}, {0x0683,1,1}, {0x0684,1,1}, {0x0685,1,1}, {0x0686,1,1}, {0x0687,1,1},
    {0x0688,1,0}, {0x0689,1,0}, {0x068A,1,0}, {0x068B,1,0}, {0x068C,1,0}, {0x068D,1,0}, {0x068E,1,0}, {0x068F,1,0},
    {0x0690,1,0}, {0x0691,1,0}, {0x0692,1,0}, {0x0693,1,0}, {0x0694,1,0}, {0x0695,1,0}, {0x0696,1,0}, {0x0697,1,0},
    {0x0698,1,0}, {0x0699,1,0}, {0x069A,1,1}, {0x069B,1,1}, {0x069C,1,1}, {0x069D,1,1}, {0x069E,1,1}, {0x069F,1,1},
    {0x06A0,1,1}, {0x06A1,1,1}, {0x06A2,1,1}, {0x06A3,1,1}, {0x06A4,1,1}, {0x06A5,1,1}, {0x06A6,1,1}, {0x06A7,1,1},
    {0x06A8,1,1}, {0x06A9,1,1}, {0x06AA,1,1}, {0x06AB,1,1}, {0x06AC,1,1}, {0x06AD,1,1}, {0x06AE,1,1}, {0x06AF,1,1},
    {0x06B0,1,1}, {0x06B1,1,1}, {0x06B2,1,1}, {0x06B3,1,1}, {0x06B4,1,1}, {0x06B5,1,1}, {0x06B6,1,1}, {0x06B7,1,1},
    {0x06B8,1,1}, {0x06B9,1,1}, {0x06BA,1,1}, {0x06BB,1,1}, {0x06BC,1,1}, {0x06BD,1,1}, {0x06BE,1,1}, {0x06BF,1,1},
    {0x06C0,1,0}, {0x06C1,1,1}, {0x06C2,1,1}, {0x06C3,1,0}, {0x06C4,1,0}, {0x06C5,1,0}, {0x06C6,1,0}, {0x06C7,1,0},
    {0x06C8,1,0}, {0x06C9,1,0}, {0x06CA,1,0}, {0x06CB,1,0}, {0x06CC,1,1}, {0x06CD,1,0}, {0x06CE,1,1}, {0x06CF,1,0},
    {0x06D0,1,1}, {0x06D1,1,1}, {0x06D2,1,0}, {0x06D3,1,0}, {0x06D4,0,0}, {0x06D5,1,0}, {0x06D6,1,1}, {0x06D7,1,1},
    {0x06D8,1,1}, {0x06D9,1,1}, {0x06DA,1,1}, {0x06DB,1,1}, {0x06DC,1,1}, {0x06DD,0,0}, {0x06DE,0,0}, {0x06DF,1,1},
    {0x06E0,1,1}, {0x06E1,1,1}, {0x06E2,1,1}, {0x06E3,1,1}, {0x06E4,1,1}, {0x06E5,0,0}, {0x06E6,0,0}, {0x06E7,1,1},
    {0x06E8,1,1}, {0x06E9,0,0}, {0x06EA,1,1}, {0x06EB,1,1}, {0x06EC,1,1}, {0x06ED,1,1}, {0x06EE,1,0}, {0x06EF,1,0},
    {0x06F0,0,0}, {0x06F1,0,0}, {0x06F2,0,0}, {0x06F3,0,0}, {0x06F4,0,0}, {0x06F5,0,0}, {0x06F6,0,0}, {0x06F7,0,0},
    {0x06F8,0,0}, {0x06F9,0,0}, {0x06FA,1,1}, {0x06FB,1,1}, {0x06FC,1,1}, {0x06FD,0,0}, {0x06FE,0,0}, {0x06FF,1,1},
    {0x0750,1,1}, {0x0751,1,1}, {0x0752,1,1}, {0x0753,1,1}, {0x0754,1,1}, {0x0755,1,1}, {0x0756,1,1}, {0x0757,1,1},
    {0x0758,1,1}, {0x0759,1,0}, {0x075A,1,0}, {0x075B,1,0}, {0x075C,1,1}, {0x075D,1,1}, {0x075E,1,1}, {0x075F,1,1},
    {0x0760,1,1}, {0x0761,1,1}, {0x0762,1,1}, {0x0763,1,1}, {0x0764,1,1}, {0x0765,1,1}, {0x0766,1,1}, {0x0767,1,1},
    {0x0768,1,1}, {0x0769,1,1}, {0x076A,1,1}, {0x076B,1,0}, {0x076C,1,0}, {0x076D,1,1}, {0x076E,1,1}, {0x076F,1,1},
    {0x0770,1,1}, {0x0771,1,0}, {0x0772,1,1}, {0x0773,1,0}, {0x0774,1,0}, {0x0775,1,1}, {0x0776,1,1}, {0x0777,1,1},
    {0x0778,1,0}, {0x0779,1,0}, {0x077A,1,1}, {0x077B,1,1}, {0x077C,1,1}, {0x077D,1,1}, {0x077E,1,1}, {0x077F,1,1},
    {0x08A0,1,1}, {0x08A1,1,1}, {0x08A2,1,1}, {0x08A3,1,1}, {0x08A4,1,1}, {0x08A5,1,1}, {0x08A6,1,1}, {0x08A7,1,1},
    {0x08A8,1,1}, {0x08A9,1,1}, {0x08AA,1,0}, {0x08AB,1,0}, {0x08AC,1,0}, {0x08AD,0,0}, {0x08AE,1,0}, {0x08AF,1,1},
    {0x08B0,1,1}, {0x08B1,1,0}, {0x08B2,1,0}, {0x08B3,1,1}, {0x08B4,1,1}, {0x08B5,1,1}, {0x08B6,1,1}, {0x08B7,1,1},
    {0x08B8,1,1}, {0x08B9,1,0}, {0x08BA,1,1}, {0x08BB,1,1}, {0x08BC,1,1}, {0x08BD,1,1}, {0x08BE,1,1}, {0x08BF,1,1},
    {0x08C0,1,1}, {0x08C1,1,1}, {0x08C2,1,1}, {0x08C3,1,1}, {0x08C4,1,1}, {0x08C5,1,1}, {0x08C6,1,1}, {0x08C7,1,1},
    {0x08C8,1,1}, {0x08C9,0,0}, {0x08CA,1,1}, {0x08CB,1,1}, {0x08CC,1,1}, {0x08CD,1,1}, {0x08CE,1,1}, {0x08CF,1,1},
    {0x08D0,1,1}, {0x08D1,1,1}, {0x08D2,1,1}, {0x08D3,1,1}, {0x08D4,1,1}, {0x08D5,1,1}, {0x08D6,1,1}, {0x08D7,1,1},
    {0x08D8,1,1}, {0x08D9,1,1}, {0x08DA,1,1}, {0x08DB,1,1}, {0x08DC,1,1}, {0x08DD,1,1}, {0x08DE,1,1}, {0x08DF,1,1},
    {0x08E0,1,1}, {0x08E1,1,1}, {0x08E2,0,0}, {0x08E3,1,1}, {0x08E4,1,1}, {0x08E5,1,1}, {0x08E6,1,1}, {0x08E7,1,1},
    {0x08E8,1,1}, {0x08E9,1,1}, {0x08EA,1,1}, {0x08EB,1,1}, {0x08EC,1,1}, {0x08ED,1,1}, {0x08EE,1,1}, {0x08EF,1,1},
    {0x08F0,1,1}, {0x08F1,1,1}, {0x08F2,1,1}, {0x08F3,1,1}, {0x08F4,1,1}, {0x08F5,1,1}, {0x08F6,1,1}, {0x08F7,1,1},
    {0x08F8,1,1}, {0x08F9,1,1}, {0x08FA,1,1}, {0x08FB,1,1}, {0x08FC,1,1}, {0x08FD,1,1}, {0x08FE,1,1}, {0x08FF,1,1},
    {0x200C,0,0}, {0x200D,1,1}, {0x0020,0,0}, {0xFB50,0,0}, {0xFB51,0,0}
};
static void rodar_junta(void) {
    int bad = 0;
    for (unsigned i = 0; i < sizeof junta_mac / sizeof junta_mac[0]; i++) {
        unsigned cp[3] = {0x628, junta_mac[i].c, 0x628};
        unsigned char fm[3];
        cts_join(cp, 3, fm);
        int jp = fm[0] == CTS_FORM_INIT, jn = fm[2] == CTS_FORM_FINA;
        if (jp != junta_mac[i].jp || jn != junta_mac[i].jn) {
            bad++;
            printf("FALHA: junção U+%04X: mOS %d %d, macOS %d %d\n", junta_mac[i].c, jp, jn, junta_mac[i].jp, junta_mac[i].jn);
        }
    }
    if (bad) falhas++; else oks++;
    printf("%s junção: %d de %d caracteres iguais ao macOS\n", bad ? "FALHA" : "ok  ", (int)(sizeof junta_mac / sizeof junta_mac[0]) - bad,
           (int)(sizeof junta_mac / sizeof junta_mac[0]));
}
/* shaping: o CTLine do macOS com a Noto Sans Arabic no corpo 12 (um run da direita para a esquerda); os glifos na
 * ordem visual com o índice no texto e a posição (x, y). */
typedef struct { unsigned short g; long i; double x, y; } apos_t;
typedef struct { const char *txt; int n; unsigned cp[32]; unsigned short in[32]; int nout; apos_t out[64]; double w; } arab_t;
static const arab_t arab_mac[] = {
    {"ب", 1, {0x0628,}, {606,}, 2, {{316,0,4.9200,-0.2760},{14,0,0.0000,0.0000},}, 11.9160},
    {"ببب", 3, {0x0628,0x0628,0x0628,}, {606,606,606,}, 6, {{316,2,4.6440,-0.2760},{15,2,0.0000,0.0000},{316,1,14.2440,-0.0360},{16,1,13.1160,0.0000},{316,0,17.6040,-0.0360},{19,0,17.2320,0.0000},}, 20.4600},
    {"بـب", 3, {0x0628,0x0640,0x0628,}, {606,111,606,}, 5, {{316,2,4.6440,-0.2760},{15,2,0.0000,0.0000},{111,1,13.1160,0.0000},{316,0,16.7280,-0.0360},{19,0,16.3560,0.0000},}, 19.5840},
    {"بِسْمِ", 6, {0x0628,0x0650,0x0633,0x0652,0x0645,0x0650,}, {606,426,34,378,74,426,}, 7, {{426,5,1.6680,0.0000},{77,4,0.0000,0.0000},{378,3,10.3560,-1.5120},{36,2,6.7440,0.0000},{426,1,16.5240,-2.2920},{316,0,17.3160,-0.0360},{19,0,16.9440,0.0000},}, 20.1720},
    {"لا", 2, {0x0644,0x0627,}, {68,8,}, 2, {{10,1,0.0000,0.0000},{73,0,4.3560,0.0000},}, 6.9840},
    {"لأ", 2, {0x0644,0x0623,}, {68,580,}, 3, {{297,1,-0.0720,0.6000},{10,1,0.0000,0.0000},{73,0,4.3560,0.0000},}, 6.9840},
    {"كتاب", 4, {0x0643,0x062A,0x0627,0x0628,}, {729,607,8,606,}, 6, {{316,3,4.9200,-0.2760},{14,3,0.0000,0.0000},{9,2,11.9160,0.0000},{287,1,16.0560,-2.1600},{18,1,15.4080,0.0000},{61,0,19.8840,0.0000},}, 24.8280},
    {"فيه", 3, {0x0641,0x064A,0x0647,}, {712,794,84,}, 5, {{85,2,0.0000,0.0000},{318,1,6.3000,-0.0600},{18,1,5.8320,0.0000},{282,0,12.0720,0.4560},{53,0,10.3080,0.0000},}, 15.6720},
    {"شمس", 3, {0x0634,0x0645,0x0633,}, {684,74,34,}, 4, {{35,2,0.0000,0.0000},{78,1,15.2280,0.0000},{292,0,25.5960,-1.5720},{37,0,22.1640,0.0000},}, 31.5720},
    {"يوم", 3, {0x064A,0x0648,0x0645,}, {794,98,74,}, 4, {{74,2,0.0000,0.0000},{100,1,5.8080,0.0000},{318,0,11.1360,-0.0600},{21,0,11.4720,0.0000},}, 15.0600},
    {"ههه", 3, {0x0647,0x0647,0x0647,}, {84,84,84,}, 3, {{85,2,0.0000,0.0000},{86,1,5.8320,0.0000},{87,0,11.9160,0.0000},}, 18.8040},
    {"عين", 3, {0x0639,0x064A,0x0646,}, {46,794,761,}, 5, {{282,2,3.0720,-2.0160},{83,2,0.0000,0.0000},{318,1,9.2280,-0.0600},{18,1,8.7600,0.0000},{49,0,13.2360,0.0000},}, 19.2720},
    {"ءا", 2, {0x0621,0x0627,}, {4,8,}, 2, {{8,1,0.0000,0.0000},{4,0,2.8560,0.0000},}, 7.7880},
    {"پچژگ", 4, {0x067E,0x0686,0x0698,0x06AF,}, {614,639,675,738,}, 8, {{304,3,5.6040,0.0000},{62,3,0.0000,0.0000},{292,2,10.2840,-1.3440},{31,2,10.0440,0.0000},{323,1,16.1880,-0.0360},{26,1,14.7960,0.0000},{323,0,22.0560,-0.0960},{21,0,22.4400,0.0000},}, 26.0280},
    {"مرحبا", 5, {0x0645,0x0631,0x062D,0x0628,0x0627,}, {74,30,22,606,8,}, 6, {{9,4,0.0000,0.0000},{316,3,4.6200,-0.0360},{16,3,3.4920,0.0000},{27,2,7.6080,0.0000},{31,1,14.1960,0.0000},{79,0,18.9480,0.0000},}, 25.2480},
    {"السلام عليكم", 12, {0x0627,0x0644,0x0633,0x0644,0x0627,0x0645,0x0020,0x0639,0x0644,0x064A,0x0643,0x0645,}, {8,68,34,68,8,74,3,46,68,794,729,74,}, 13, {{77,11,0.0000,0.0000},{60,10,6.7440,0.0000},{318,9,13.3080,-0.0600},{18,9,12.8400,0.0000},{70,8,17.3160,0.0000},{49,7,20.9160,0.0000},{3,6,26.9520,0.0000},{74,5,30.0720,0.0000},{11,4,35.8800,0.0000},{71,3,40.4280,0.0000},{36,2,43.0680,0.0000},{72,1,53.2680,0.0000},{8,0,56.3880,0.0000},}, 59.2440},
    {"بسم الله الرحمن الرحيم", 22, {0x0628,0x0633,0x0645,0x0020,0x0627,0x0644,0x0644,0x0647,0x0020,0x0627,0x0644,0x0631,0x062D,0x0645,0x0646,0x0020,0x0627,0x0644,0x0631,0x062D,0x064A,0x0645,}, {606,34,74,3,8,68,68,84,3,8,68,30,22,74,761,3,8,68,30,22,794,74,}, 25, {{77,21,0.0000,0.0000},{318,20,7.2120,-0.0600},{18,20,6.7440,0.0000},{27,19,11.2200,0.0000},{31,18,17.8080,0.0000},{72,17,22.5600,0.0000},{8,16,25.6800,0.0000},{3,15,28.5360,0.0000},{282,14,34.7280,-2.0160},{83,14,31.6560,0.0000},{78,13,40.4160,0.0000},{27,12,47.3520,0.0000},{31,11,53.9400,0.0000},{72,10,58.6920,0.0000},{8,9,61.8120,0.0000},{3,8,64.6680,0.0000},{85,7,67.7880,0.0000},{70,6,73.6200,0.0000},{72,5,77.2200,0.0000},{8,4,80.3400,0.0000},{3,3,83.1960,0.0000},{77,2,86.3160,0.0000},{36,1,93.0600,0.0000},{316,0,103.6320,-0.0360},{19,0,103.2600,0.0000},}, 106.4880},
    {"قرآن", 4, {0x0642,0x0631,0x0622,0x0646,}, {722,30,579,761,}, 7, {{282,3,3.0720,-2.0160},{80,3,0.0000,0.0000},{301,2,7.5360,1.5120},{12,2,8.2200,0.0000},{31,1,10.7400,0.0000},{287,0,16.4520,0.4560},{53,0,15.4920,0.0000},}, 20.8560},
    {"اللّٰه", 6, {0x0627,0x0644,0x0644,0x0651,0x0670,0x0647,}, {8,68,68,367,410,84,}, 1, {{233,0,0.0000,0.0000},}, 15.4080},
    {"ی‌ها", 4, {0x06CC,0x200C,0x0647,0x0627,}, {795,167,84,8,}, 4, {{9,3,0.0000,0.0000},{87,2,3.4920,0.0000},{3,1,10.3800,0.0000},{103,0,10.3800,0.0000},}, 19.5000},
};
/* marcas latinas sem forma composta na fonte (o CoreText compõe as outras pelo cmap, o que o mOS não faz): a
 * posição das marcas pelo GPOS mark e mkmk da Inter, num run da esquerda para a direita */
static const arab_t acentos_mac[] = {
    {"q̣́", 3, {0x0071,0x0323,0x0301,}, {849,1775,1770,}, 3, {{849,0,0.0000,0.0000},{1775,1,4.4707,-2.4434},{1770,2,2.2031,0.0000},}, 7.3477},
    {"x̄́y", 4, {0x0078,0x0304,0x0301,0x0079,}, {993,1773,1770,998,}, 4, {{993,0,0.0000,0.0000},{1773,1,0.4102,0.0000},{1770,2,1.8281,2.1855},{998,3,6.5508,0.0000},}, 13.2949},
};
static void rodar_pos(const char *arq, const arab_t *cs, int ncs, unsigned script, int join, int rtl, unsigned short space);
static void rodar_arab(const char *arq) {
    rodar_pos(arq, arab_mac, (int)(sizeof arab_mac / sizeof arab_mac[0]), CTS_TAG('a', 'r', 'a', 'b'), 1, 1, 3);
}
static void rodar_pos(const char *arq, const arab_t *cs, int ncs, unsigned script, int join, int rtl, unsigned short space) {
    long n = 0, l;
    unsigned char *f = ler(arq, &n);
    if (!f) { printf("FALHA: não abriu %s\n", arq); falhas++; return; }
    cts_font_t ft = {0};
    ft.gsub = tab(f, n, "GSUB", &ft.ngsub); ft.gpos = tab(f, n, "GPOS", &ft.ngpos);
    ft.gdef = tab(f, n, "GDEF", &ft.ngdef); ft.kern = tab(f, n, "kern", &ft.nkern);
    const unsigned char *head = tab(f, n, "head", &l), *hhea = tab(f, n, "hhea", &l), *hmtx = tab(f, n, "hmtx", &l);
    long nhmtx = l;
    double k = 12.0 / be16(head + 18);
    unsigned nhm = be16(hhea + 34);
    for (int c = 0; c < ncs; c++) {
        const arab_t *t = &cs[c];
        enum { CAP = 128 };
        unsigned short g[CAP]; long cl[CAP]; int adv[CAP], ox[CAP], oy[CAP];
        for (int i = 0; i < t->n; i++) { g[i] = t->in[i]; cl[i] = i; }
        cts_buf_t b = {g, cl, adv, ox, oy, t->n, CAP, space};
        long m = cts_shape(&ft, script, 1, join, rtl, t->cp, 0, hmtx, nhmtx, nhm, &b);
        /* ordem visual: num run RTL o vetor ao contrário; caneta somando os avanços */
        apos_t got[CAP];
        double x = 0;
        for (long v = 0; v < m; v++) {
            long i = rtl ? m - 1 - v : v;
            got[v].g = g[i]; got[v].i = cl[i]; got[v].x = x + ox[i] * k; got[v].y = oy[i] * k;
            x += adv[i] * k;
        }
        int ok = m == t->nout && fabs(x - t->w) < 0.002;
        for (long v = 0; ok && v < m; v++)
            ok = got[v].g == t->out[v].g && got[v].i == t->out[v].i && fabs(got[v].x - t->out[v].x) < 0.002 && fabs(got[v].y - t->out[v].y) < 0.002;
        if (ok) { oks++; printf("ok   %s \"%s\" (%ld glifos)\n", rtl ? "árabe" : "marcas", t->txt, m); continue; }
        falhas++;
        printf("FALHA: %s \"%s\": %ld glifos, largura %.4f (esperado %d, %.4f)\n  mOS  :", rtl ? "árabe" : "marcas", t->txt, m, x, t->nout, t->w);
        for (long v = 0; v < m; v++) printf(" %u/i%ld/%.3f,%.3f", got[v].g, got[v].i, got[v].x, got[v].y);
        printf("\n  macOS:");
        for (int v = 0; v < t->nout; v++) printf(" %u/i%ld/%.3f,%.3f", t->out[v].g, t->out[v].i, t->out[v].x, t->out[v].y);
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
    rodar_junta();
    rodar_arab(argc > 3 ? argv[3] : "root/mOS/Sistema/Biblioteca/Fontes/NotoSansArabic-Regular.ttf");
    rodar_pos(in, acentos_mac, (int)(sizeof acentos_mac / sizeof acentos_mac[0]), CTS_TAG('l', 'a', 't', 'n'), 0, 0, 0);
    printf("ct_shape: %d ok, %d falha(s)\n", oks, falhas);
    return falhas ? 1 : 0;
}
