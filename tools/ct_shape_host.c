/* Host: substituição GSUB e kerning do ct_shape.c contra a saída do CoreText do macOS 27
 * (CTFontTransformGlyphsWithLanguage com as opções padrão, corpo 12) nas fontes da árvore (Inter e JetBrains Mono).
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
int main(int argc, char **argv) {
    const char *in = argc > 1 ? argv[1] : "assets/fonts/Inter-Regular.ttf";
    const char *jb = argc > 2 ? argv[2] : "root/mOS/Sistema/Biblioteca/Fontes/JetBrainsMono-Regular.ttf";
    rodar(in, inter, (int)(sizeof inter / sizeof inter[0]));
    rodar(jb, jbm, (int)(sizeof jbm / sizeof jbm[0]));
    printf("ct_shape: %d ok, %d falha(s)\n", oks, falhas);
    return falhas ? 1 : 0;
}
