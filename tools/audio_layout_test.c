/* Host: propriedades de AudioChannelLayout do libSystem (userland/libsystem/audio_layout.c).
 *   cc -O1 -w -DMOS_HOST_TEST tools/audio_layout_test.c userland/libsystem/audio_layout.c -o /tmp/alt [-framework AudioToolbox]
 * No macOS, compara cada resposta (código de erro, tamanho e conteúdo) com o AudioToolbox de verdade: todas as tags
 * (hi 0..4095, 0..64 canais), bitmaps, listas de descrições, busca reversa, equivalência, mapa de canais e validação.
 * Fora do macOS, confere só as invariantes (número de canais da tag, ida e volta tag -> rótulos -> tag).
 * → "audio_layout: N/N ok". */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#endif

int cx_acl_format_property(uint32_t id, uint32_t ssz, const void *spec, uint32_t *osz, void *out, int info, int *rc);
int cx_acl_channel_count(const void *acl, uint32_t sz);

static long ok, tot;
static int falhas_mostradas;
static void chk(int c, const char *m, uint32_t a, uint32_t b) {
    tot++;
    if (c) { ok++; return; }
    if (falhas_mostradas++ < 40) printf("FALHA: %s (0x%08X 0x%08X)\n", m, a, b);
}
#define P(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

/* chamada do mOS no formato do AudioFormatGetProperty[Info] */
static int mos_get(uint32_t id, uint32_t ssz, const void *spec, uint32_t *osz, void *out) {
    int rc = 0;
    if (!cx_acl_format_property(id, ssz, spec, osz, out, 0, &rc)) return -9999;
    return rc;
}
static int mos_info(uint32_t id, uint32_t ssz, const void *spec, uint32_t *osz) {
    int rc = 0;
    if (!cx_acl_format_property(id, ssz, spec, osz, 0, 1, &rc)) return -9999;
    return rc;
}

#ifdef __APPLE__
/* compara Info e Get de uma propriedade cuja saída é um buffer de até 'cap' bytes */
static void cmp_prop(uint32_t id, uint32_t ssz, const void *spec, uint32_t cap, const char *m) {
    uint32_t s1 = 0, s2 = 0;
    int r1 = mos_info(id, ssz, spec, &s1), r2 = (int)AudioFormatGetPropertyInfo(id, ssz, spec, &s2);
    chk(r1 == r2, m, (uint32_t)r1, (uint32_t)r2);
    if (!r1 && !r2) chk(s1 == s2, m, s1, s2);
    if (r2) return;
    if (cap < s2) cap = s2;
    uint8_t *a = calloc(1, cap + 16), *b = calloc(1, cap + 16);
    uint32_t o1 = cap, o2 = cap;
    r1 = mos_get(id, ssz, spec, &o1, a);
    r2 = (int)AudioFormatGetProperty(id, ssz, spec, &o2, b);
    chk(r1 == r2, m, (uint32_t)r1, (uint32_t)r2);
    if (!r1 && !r2) { chk(o1 == o2, m, o1, o2); chk(!memcmp(a, b, o2), m, *(uint32_t *)a, *(uint32_t *)b); }
    free(a);
    free(b);
}
typedef struct { uint32_t tag, bm, n; AudioChannelDescription d[64]; } lay_t;
static uint32_t lsize(const lay_t *l) { return 12 + 20 * (l->tag == 0 ? l->n : 0); }
#endif

int main(void) {
    char m[128];
#ifdef __APPLE__
    /* ChannelLayoutForTag, BitmapForLayoutTag e, pela tag, NumberOfChannels/TagForChannelLayout/Validate */
    for (uint32_t hi = 0; hi < 4096; hi++)
        for (uint32_t n = 0; n <= 64; n++) {
            uint32_t tag = hi << 16 | n;
            snprintf(m, sizeof m, "cmpl %u|%u", hi, n);
            cmp_prop(P('c', 'm', 'p', 'l'), 4, &tag, 0, m);
            snprintf(m, sizeof m, "bmtg %u|%u", hi, n);
            cmp_prop(P('b', 'm', 't', 'g'), 4, &tag, 4, m);
            lay_t l = {tag, 0, 0};
            snprintf(m, sizeof m, "nchm %u|%u", hi, n);
            if (hi) cmp_prop(P('n', 'c', 'h', 'm'), 12, &l, 4, m);
            snprintf(m, sizeof m, "cmpt %u|%u", hi, n);
            if (hi > 1) cmp_prop(P('c', 'm', 'p', 't'), 12, &l, 4, m);
            snprintf(m, sizeof m, "vacl %u|%u", hi, n);
            if (hi > 1) chk(mos_get(P('v', 'a', 'c', 'l'), 12, &l, 0, 0) == (int)AudioFormatGetProperty('vacl', 12, &l, 0, 0), m, hi, n);
        }
    /* tags de canais livres com muitos canais */
    uint32_t grandes[] = {147u << 16 | 200, 190u << 16 | 100, 191u << 16 | 121, 190u << 16 | 120, 0xFFFF0000u | 300};
    for (unsigned i = 0; i < sizeof grandes / 4; i++) { snprintf(m, sizeof m, "cmpl grande %u", i); cmp_prop('cmpl', 4, &grandes[i], 0, m); }
    /* ChannelLayoutForBitmap e, por bitmap, a busca reversa e o número de canais */
    srand(7);
    for (int i = 0; i < 3000; i++) {
        uint32_t bm = i < 32 ? 1u << i : i < 600 ? (uint32_t)(i - 32) : (uint32_t)rand() ^ ((uint32_t)rand() << 16);
        if (i >= 600 && (i & 1)) bm &= 0x07FFFFFF;
        snprintf(m, sizeof m, "cmpb 0x%X", bm);
        cmp_prop('cmpb', 4, &bm, 0, m);
        lay_t l = {1u << 16, bm, 0};
        snprintf(m, sizeof m, "cmpt bm 0x%X", bm);
        cmp_prop('cmpt', 12, &l, 4, m);
        snprintf(m, sizeof m, "nchm bm 0x%X", bm);
        cmp_prop('nchm', 12, &l, 4, m);
    }
    /* descrições: a expansão de cada tag, em ordem, invertida e com um rótulo trocado */
    lay_t base[400];
    int nb = 0;
    for (uint32_t hi = 100; hi < 4096 && nb < 380; hi++)
        for (uint32_t n = 0; n <= 16; n++) {
            uint32_t tag = hi << 16 | n, sz = sizeof(lay_t);
            if (AudioFormatGetProperty('cmpl', 4, &tag, &sz, &base[nb])) continue;
            base[nb].tag = 0;
            nb++;
        }
    for (int i = 0; i < nb; i++) {
        lay_t l = base[i];
        for (int v = 0; v < 4; v++) {
            if (v == 1) for (uint32_t k = 0; k < l.n / 2; k++) { AudioChannelDescription t = l.d[k]; l.d[k] = l.d[l.n - 1 - k]; l.d[l.n - 1 - k] = t; }
            if (v == 2 && l.n) l.d[0].mChannelLabel = (uint32_t)rand() % 520;
            if (v == 3 && l.n) l.d[l.n - 1].mChannelLabel = 42;
            snprintf(m, sizeof m, "cmpt desc %d/%d", i, v);
            cmp_prop('cmpt', lsize(&l), &l, 4, m);
            snprintf(m, sizeof m, "nchm desc %d/%d", i, v);
            cmp_prop('nchm', lsize(&l), &l, 4, m);
            snprintf(m, sizeof m, "vacl desc %d/%d", i, v);
            chk(mos_get('vacl', lsize(&l), &l, 0, 0) == (int)AudioFormatGetProperty('vacl', lsize(&l), &l, 0, 0), m, i, v);
        }
    }
    /* um canal com cada rótulo de 0 a 70000 (validação e busca reversa) */
    for (uint32_t lab = 0; lab < 70000; lab += lab < 1000 ? 1 : 97) {
        lay_t l = {0, 0, 1};
        l.d[0].mChannelLabel = lab;
        snprintf(m, sizeof m, "vacl rótulo %u", lab);
        chk(mos_get('vacl', 32, &l, 0, 0) == (int)AudioFormatGetProperty('vacl', 32, &l, 0, 0), m, lab, 0);
        snprintf(m, sizeof m, "cmpt rótulo %u", lab);
        cmp_prop('cmpt', 32, &l, 4, m);
    }
    {   /* sequências Discrete/HOA em descrições */
        uint32_t bases[3] = {0x10000, 0x20000, 0x30000};
        for (int b = 0; b < 3; b++)
            for (uint32_t n = 1; n <= 40; n++) {
                lay_t l = {0, 0, n};
                for (uint32_t k = 0; k < n; k++) l.d[k].mChannelLabel = bases[b] + k;
                snprintf(m, sizeof m, "cmpt seq %d/%u", b, n);
                cmp_prop('cmpt', lsize(&l), &l, 4, m);
            }
    }
    /* TagsForNumberOfChannels */
    for (uint32_t c = 0; c <= 70; c++) { snprintf(m, sizeof m, "tagc %u", c); cmp_prop('tagc', 4, &c, 0, m); }
    /* equivalência e mapa de canais entre pares de layouts (tag, bitmap e descrições) */
    lay_t pares[60];
    int np = 0;
    uint32_t tags[] = {kAudioChannelLayoutTag_Mono, kAudioChannelLayoutTag_Stereo, kAudioChannelLayoutTag_MPEG_5_1_A,
                       kAudioChannelLayoutTag_AAC_5_1, kAudioChannelLayoutTag_MPEG_7_1_A, kAudioChannelLayoutTag_Quadraphonic,
                       kAudioChannelLayoutTag_ITU_2_2, kAudioChannelLayoutTag_DiscreteInOrder | 2, kAudioChannelLayoutTag_AC3_3_0,
                       kAudioChannelLayoutTag_Ambisonic_B_Format, kAudioChannelLayoutTag_StereoHeadphones, kAudioChannelLayoutTag_MPEG_3_0_A};
    for (unsigned i = 0; i < sizeof tags / 4; i++) { memset(&pares[np], 0, sizeof pares[np]); pares[np++].tag = tags[i]; }
    uint32_t bms[] = {3, 7, 63, 4, 6, 0x33};
    for (unsigned i = 0; i < sizeof bms / 4; i++) { memset(&pares[np], 0, sizeof pares[np]); pares[np].tag = 1u << 16; pares[np++].bm = bms[i]; }
    for (int i = 0; i < nb && np < 60; i += 7) pares[np++] = base[i];
    for (int i = 0; i < np; i++)
        for (int j = 0; j < np; j++) {
            const void *pp[2] = {&pares[i], &pares[j]};
            snprintf(m, sizeof m, "cheq %d,%d", i, j);
            cmp_prop('cheq', sizeof pp, pp, 4, m);
            snprintf(m, sizeof m, "chmp %d,%d", i, j);
            cmp_prop('chmp', sizeof pp, pp, 0, m);
        }
#else
    /* sem o AudioToolbox: invariantes */
    for (uint32_t hi = 100; hi < 4096; hi++)
        for (uint32_t n = 1; n <= 24; n++) {
            uint32_t tag = hi << 16 | n, sz = 0;
            if (mos_info('cmpl', 4, &tag, &sz)) continue;
            uint8_t buf[12 + 20 * 64];
            uint32_t o = sizeof buf;
            if (mos_get('cmpl', 4, &tag, &o, buf)) continue;
            snprintf(m, sizeof m, "canais da tag %u|%u", hi, n);
            chk(((uint32_t *)buf)[2] == n, m, ((uint32_t *)buf)[2], n);
            ((uint32_t *)buf)[0] = 0;
            uint32_t back = 0, bo = 4;
            chk(!mos_get('cmpt', o, buf, &bo, &back) && (back & 0xFFFF) == n, m, back, n);
        }
#endif
    printf("audio_layout: %ld/%ld ok\n", ok, tot);
    return ok == tot ? 0 : 1;
}
