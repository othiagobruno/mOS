/*
 * mOS libSystem — AudioChannelLayout (CoreAudioTypes/AudioToolbox): as propriedades de layout de canal do
 * AudioFormatGetProperty e o núcleo do AVAudioChannelLayout.
 *
 * Um AudioChannelLayout descreve os canais de três jeitos: por uma tag padrão (kAudioChannelLayoutTag_MPEG_5_1_A...),
 * por um bitmap de alto-falantes (kAudioChannelLayoutTag_UseChannelBitmap) ou por uma lista de descrições
 * (kAudioChannelLayoutTag_UseChannelDescriptions, um rótulo por canal). As propriedades daqui convertem entre os três
 * como o AudioToolbox do macOS:
 *   'cmpl' ChannelLayoutForTag      'cmpb' ChannelLayoutForBitmap   'bmtg' BitmapForLayoutTag
 *   'cmpt' TagForChannelLayout      'nchm' NumberOfChannelsForLayout 'tagc' TagsForNumberOfChannels
 *   'cheq' AreChannelLayoutsEquivalent  'chmp' ChannelMap          'vacl' ValidateChannelLayout
 * A tabela dos layouts padrão (audio_layout_tab.inc) foi medida num macOS (tools/audio_layout_gen.c); os casos de
 * borda (Mono equivale a Center na busca reversa, HOA só com número quadrado de canais, Unknown|N sem rótulos, os
 * códigos de erro de cada caso) também foram medidos lá. O teste de host compara tudo com o AudioToolbox de verdade
 * (tools/audio_layout_test.c). Os nomes ('lonm', 'cnam'...) e as matrizes de mistura ('mmap', 'panm') não estão aqui.
 */
#ifdef MOS_HOST_TEST
#include <stdint.h>
#include <string.h>
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef int32_t i32;
typedef int16_t i16;
typedef int8_t i8;
#else
#include "foundation.h"
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
#endif

#define FCC4(a, b, c, d) ((u32)(a) << 24 | (u32)(b) << 16 | (u32)(c) << 8 | (u32)(d))
#define ERR_UNKNOWN_FMT ((int)FCC4('!', 'f', 'm', 't'))   /* kAudioFormatUnknownFormatError */
#define ERR_UNSUP_DATA ((int)FCC4('f', 'm', 't', '?'))    /* kAudioFormatUnsupportedDataFormatError */
#define ERR_PARAM (-50)                                   /* kAudio_ParamError */

#define TAG_DESCRIPTIONS 0u
#define TAG_BITMAP (1u << 16)
#define TAG_DISCRETE (147u << 16)
#define TAG_HOA_SN3D (190u << 16)
#define TAG_HOA_N3D (191u << 16)
#define TAG_UNKNOWN 0xFFFF0000u
#define LBL_MONO 42u
#define LBL_CENTER 3u
#define LBL_COORDS 100u
#define LBL_DISCRETE0 0x10000u
#define LBL_HOA_SN3D0 0x20000u
#define LBL_HOA_N3D0 0x30000u
#define LBL_UNKNOWN 0xFFFFFFFFu

#include "audio_layout_tab.inc"

/* AudioChannelLayout: 12 bytes de cabeçalho + 20 por AudioChannelDescription {rótulo, flags, 3 floats} */
typedef struct { u32 label, flags; float coords[3]; } acd_t;
typedef struct { u32 tag, bitmap, n; acd_t d[]; } acl_t;
#define ACL_SIZE(n) (12u + 20u * (u32)(n))
#define FLAG_SPHERICAL 2u   /* kAudioChannelFlags_SphericalCoordinates */
#define MAXCH 256           /* canais expandidos por chamada (na pilha); um layout maior é recusado com kAudio_ParamError */

static int tab_find(u32 tag) {
    int lo = 0, hi = (int)(sizeof lay_tab / sizeof *lay_tab) - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (lay_tab[m].tag == tag) return m;
        if (lay_tab[m].tag < tag) lo = m + 1; else hi = m - 1;
    }
    return -1;
}
static int is_square(u32 n) { u32 r = 0; while (r * r < n) r++; return r * r == n; }

static void ch_desc(acd_t *d, const lay_ch_t *c) {
    memset(d, 0, sizeof *d);
    d->label = c->label == 0xFFFF ? LBL_UNKNOWN : c->label;
    if (c->sph) { d->flags = FLAG_SPHERICAL; d->coords[0] = c->az; d->coords[1] = c->el; d->coords[2] = 1; }
}
static void plain_desc(acd_t *d, u32 label) { memset(d, 0, sizeof *d); d->label = label; }

/* uma tag é reconhecida (ChannelLayoutForTag tem tamanho) quando está na tabela ou é de número de canais livre */
static int tag_known(u32 tag) {
    u32 hi = tag & 0xFFFF0000u;
    if (tab_find(tag) >= 0) return 1;
    return hi == TAG_DISCRETE || hi == TAG_HOA_SN3D || hi == TAG_HOA_N3D || hi == TAG_UNKNOWN;
}
static u32 tag_count(u32 tag) { int i = tab_find(tag); return i >= 0 ? lay_tab[i].n : tag & 0xFFFF; }
u32 cx_acl_tag_channels(u32 tag) { return tag_known(tag) ? tag_count(tag) : 0; }

/* expande a tag; devolve o número de canais ou -1 (tag desconhecida). *err = erro do macOS para o Get: HOA com
 * número não quadrado de canais e Unknown|N têm tamanho, mas os rótulos saem zerados e o Get devolve '!fmt'. */
static int tag_descs(u32 tag, acd_t *d, u32 cap, int *err) {
    u32 hi = tag & 0xFFFF0000u, n = tag & 0xFFFF;
    int i = tab_find(tag);
    *err = 0;
    if (i >= 0) {
        for (u32 k = 0; k < lay_tab[i].n && k < cap; k++) ch_desc(&d[k], &lay_labels[lay_tab[i].off + k]);
        return lay_tab[i].n;
    }
    if (hi == TAG_DISCRETE || hi == TAG_HOA_SN3D || hi == TAG_HOA_N3D || hi == TAG_UNKNOWN) {
        u32 base = hi == TAG_DISCRETE ? LBL_DISCRETE0 : hi == TAG_HOA_SN3D ? LBL_HOA_SN3D0 : LBL_HOA_N3D0;
        int vazio = hi == TAG_UNKNOWN || (hi != TAG_DISCRETE && !is_square(n));
        for (u32 k = 0; k < n && k < cap; k++) plain_desc(&d[k], vazio ? 0 : base + k);
        if (vazio) *err = ERR_UNKNOWN_FMT;
        return (int)n;
    }
    *err = ERR_UNKNOWN_FMT;
    return -1;
}
/* bitmap -> canais, como o macOS: rótulos conhecidos sem repetição em ordem crescente (os bits 18..22 repetem
 * rótulos de outros), depois um Unknown por bit reservado (27..31); coordenadas de cada rótulo no bitmap */
static u32 bitmap_descs(u32 bm, acd_t *d, u32 cap) {
    u32 lab[32], n = 0, nu = 0;
    for (int b = 0; b < 32; b++) {
        if (!(bm & (1u << b))) continue;
        if (lay_bits[b].label == 0xFFFF) { nu++; continue; }
        u32 k = 0;
        while (k < n && lab[k] != (u32)b) {
            if (lay_bits[lab[k]].label == lay_bits[b].label) break;
            k++;
        }
        if (k < n) continue;
        u32 j = n++;   /* inserção ordenada pelo rótulo */
        while (j > 0 && lay_bits[lab[j - 1]].label > lay_bits[b].label) { lab[j] = lab[j - 1]; j--; }
        lab[j] = (u32)b;
    }
    for (u32 k = 0; k < n && k < cap; k++) ch_desc(&d[k], &lay_bits[lab[k]]);
    for (u32 k = 0; k < nu; k++) if (n + k < cap) plain_desc(&d[n + k], LBL_UNKNOWN);
    return n + nu;
}

/* canais de um AudioChannelLayout qualquer; -1 = não dá para expandir */
static int acl_descs(const acl_t *l, u32 sz, acd_t *d, u32 cap) {
    int e;
    if (!l || sz < 12) return -1;
    if (l->tag == TAG_DESCRIPTIONS) {
        if (sz < ACL_SIZE(l->n)) return -1;
        for (u32 k = 0; k < l->n && k < cap; k++) d[k] = l->d[k];
        return (int)l->n;
    }
    if (l->tag == TAG_BITMAP) return (int)bitmap_descs(l->bitmap, d, cap);
    int n = tag_descs(l->tag, d, cap, &e);
    return e ? -1 : n;
}

/* número de canais de um AudioChannelLayout (kAudioFormatProperty_NumberOfChannelsForLayout); -1 = tag desconhecida */
int cx_acl_channel_count(const void *acl, u32 sz) {
    const acl_t *l = acl;
    if (!l || sz < 12) return -1;
    if (l->tag == TAG_DESCRIPTIONS) return (int)l->n;
    if (l->tag == TAG_BITMAP) { acd_t d[32]; return (int)bitmap_descs(l->bitmap, d, 32); }   /* rótulos repetidos contam uma vez */
    return tag_known(l->tag) ? (int)tag_count(l->tag) : -1;
}

static int lab_eq(u32 a, u32 b) {
    if (a == b) return 1;
    return (a == LBL_MONO && b == LBL_CENTER) || (a == LBL_CENTER && b == LBL_MONO);   /* medido: [Center] -> Mono */
}
/* tag padrão para uma lista de canais (kAudioFormatProperty_TagForChannelLayout); 0 = nenhuma */
static u32 tag_for_descs(const acd_t *d, u32 n) {
    if (!n) return TAG_DISCRETE;   /* medido: lista vazia -> DiscreteInOrder|0 */
    for (u32 i = 0; i < sizeof lay_tab / sizeof *lay_tab; i++) {
        if (lay_tab[i].n != n) continue;
        u32 k = 0;
        while (k < n && lab_eq(d[k].label, lay_labels[lay_tab[i].off + k].label)) k++;
        if (k == n) return lay_tab[i].tag;
    }
    static const u32 seq[3][2] = {{LBL_DISCRETE0, TAG_DISCRETE}, {LBL_HOA_SN3D0, TAG_HOA_SN3D}, {LBL_HOA_N3D0, TAG_HOA_N3D}};
    for (int s = 0; s < 3; s++) {
        u32 k = 0;
        while (k < n && d[k].label == seq[s][0] + k) k++;
        if (k == n && n <= 0xFFFF && (s == 0 || is_square(n))) return seq[s][1] | n;
    }
    return 0;
}

static int label_valid(u32 l) {
    return l <= 18 || (l >= 33 && l <= 66) || l == LBL_COORDS || (l >= 200 && l <= 209) || l == 301 || l == 302 ||
           l == 304 || l == 305 || l == 400 || l == 500 || (l >= 0x10000 && l < 0x50000) || l == LBL_UNKNOWN;
}

static int put_layout(void *out, u32 *osz, u32 tag, const acd_t *d, u32 n, int set_size) {
    if (!out || !osz || *osz < ACL_SIZE(n)) return ERR_PARAM;
    acl_t *l = out;
    l->tag = tag;
    l->bitmap = 0;
    l->n = n;
    for (u32 k = 0; k < n; k++) l->d[k] = d[k];
    if (set_size) *osz = ACL_SIZE(n);
    return 0;
}

/* Trata as propriedades de layout. Devolve 1 se a propriedade é desta família (o erro vai em *rc), 0 se não é.
 * info != 0: AudioFormatGetPropertyInfo (só o tamanho em *osz). */
int cx_acl_format_property(u32 id, u32 ssz, const void *spec, u32 *osz, void *out, int info, int *rc) {
    acd_t da[MAXCH], db[MAXCH];
    int e = 0;
    *rc = 0;
    switch (id) {
    case FCC4('c', 'm', 'p', 'l'): {   /* ChannelLayoutForTag */
        if (!spec || ssz < 4) { *rc = ERR_PARAM; return 1; }
        u32 tag = *(const u32 *)spec;
        if (tag == TAG_BITMAP || tag == TAG_DESCRIPTIONS) {
            if (info) { if (osz) *osz = ACL_SIZE(0); return 1; }
            *rc = tag == TAG_BITMAP ? ERR_UNSUP_DATA : ERR_UNKNOWN_FMT;
            return 1;
        }
        if (!tag_known(tag)) { *rc = ERR_UNKNOWN_FMT; return 1; }
        u32 n = tag_count(tag);
        if (info) { if (osz) *osz = ACL_SIZE(n); return 1; }
        if (!out || !osz || *osz < ACL_SIZE(n)) { *rc = ERR_PARAM; return 1; }
        acl_t *l = out;   /* direto na saída: Discrete/HOA/Unknown podem ter até 65535 canais */
        l->tag = tag;
        l->bitmap = 0;
        l->n = n;
        tag_descs(tag, l->d, n, &e);
        *osz = ACL_SIZE(n);
        *rc = e;
        return 1;
    }
    case FCC4('c', 'm', 'p', 'b'): {   /* ChannelLayoutForBitmap */
        if (!spec || ssz < 4) { *rc = ERR_PARAM; return 1; }
        u32 n = bitmap_descs(*(const u32 *)spec, da, MAXCH);
        if (info) { if (osz) *osz = ACL_SIZE(n); return 1; }
        *rc = put_layout(out, osz, TAG_DESCRIPTIONS, da, n, 0);   /* medido: o Get não mexe no tamanho */
        return 1;
    }
    case FCC4('b', 'm', 't', 'g'): {   /* BitmapForLayoutTag */
        if (info) { if (osz) *osz = 4; return 1; }
        if (!spec || ssz < 4 || !out || !osz || *osz < 4) { *rc = ERR_PARAM; return 1; }
        int i = tab_find(*(const u32 *)spec);
        if (i < 0 || !lay_tab[i].bitmap) { *rc = ERR_UNSUP_DATA; return 1; }
        *(u32 *)out = lay_tab[i].bitmap;
        *osz = 4;
        return 1;
    }
    case FCC4('n', 'c', 'h', 'm'): {   /* NumberOfChannelsForLayout */
        if (info) { if (osz) *osz = 4; return 1; }
        if (!out || !osz || *osz < 4) { *rc = ERR_PARAM; return 1; }
        int n = cx_acl_channel_count(spec, ssz);
        if (n < 0) { *rc = spec && ssz >= 12 ? ERR_UNKNOWN_FMT : ERR_PARAM; return 1; }
        *(u32 *)out = (u32)n;
        *osz = 4;
        return 1;
    }
    case FCC4('c', 'm', 'p', 't'): {   /* TagForChannelLayout */
        if (info) { if (osz) *osz = 4; return 1; }
        const acl_t *l = spec;
        if (!l || ssz < 12 || !out || !osz || *osz < 4) { *rc = ERR_PARAM; return 1; }
        u32 t = 0;
        if (l->tag != TAG_DESCRIPTIONS && l->tag != TAG_BITMAP) t = tag_known(l->tag) ? l->tag : 0;
        else if (l->tag == TAG_BITMAP) {   /* medido: o bitmap só casa com tag que tem o mesmo bitmap (BitmapForLayoutTag) */
            for (u32 i = 0; i < sizeof lay_tab / sizeof *lay_tab && !t; i++)
                if (lay_tab[i].bitmap && lay_tab[i].bitmap == l->bitmap) t = lay_tab[i].tag;
        } else {
            int n = acl_descs(l, ssz, da, MAXCH);
            if (n < 0 || n > MAXCH) { *rc = ERR_PARAM; return 1; }
            t = tag_for_descs(da, (u32)n);
        }
        if (!t) { *rc = ERR_UNKNOWN_FMT; return 1; }
        *(u32 *)out = t;
        *osz = 4;
        return 1;
    }
    case FCC4('t', 'a', 'g', 'c'): {   /* TagsForNumberOfChannels */
        if (!spec || ssz < 4) { *rc = ERR_PARAM; return 1; }
        u32 want = *(const u32 *)spec, n = 0, cap = !info && out && osz ? *osz / 4 : 0;
        if (want == 0) {   /* medido: para 0 canais o macOS lista as duas famílias HOA */
            if (n < cap) ((u32 *)out)[n] = TAG_HOA_SN3D;
            n++;
            if (n < cap) ((u32 *)out)[n] = TAG_HOA_N3D;
            n++;
        } else {
            for (u32 i = 0; i < sizeof lay_tab / sizeof *lay_tab; i++) {
                if (lay_tab[i].n != want) continue;
                if (n < cap) ((u32 *)out)[n] = lay_tab[i].tag;
                n++;
            }
        }
        if (info) { if (osz) *osz = 4 * n; return 1; }
        if (!out || !osz) { *rc = ERR_PARAM; return 1; }
        *osz = 4 * (n < cap ? n : cap);
        return 1;
    }
    case FCC4('c', 'h', 'e', 'q'):     /* AreChannelLayoutsEquivalent */
    case FCC4('c', 'h', 'm', 'p'): {   /* ChannelMap */
        if (!spec || ssz < 2 * sizeof(void *)) { *rc = ERR_PARAM; return 1; }
        const acl_t *a = ((const acl_t *const *)spec)[0], *b = ((const acl_t *const *)spec)[1];
        /* o tamanho de cada layout não vem junto: o das descrições sai do próprio mNumberChannelDescriptions */
        u32 asz = a ? ACL_SIZE(a->tag == TAG_DESCRIPTIONS ? a->n : 0) : 0, bsz = b ? ACL_SIZE(b->tag == TAG_DESCRIPTIONS ? b->n : 0) : 0;
        int na = acl_descs(a, asz, da, MAXCH), nb = acl_descs(b, bsz, db, MAXCH);
        if (na > MAXCH || nb > MAXCH) { *rc = ERR_PARAM; return 1; }
        if (id == FCC4('c', 'h', 'e', 'q')) {
            if (info) { if (osz) *osz = 4; return 1; }
            if (!out || !osz || *osz < 4) { *rc = ERR_PARAM; return 1; }
            if (na < 0 || nb < 0) { *rc = ERR_UNKNOWN_FMT; return 1; }
            u32 eq = na == nb;
            for (int k = 0; eq && k < na; k++) {
                if (da[k].label != db[k].label) eq = 0;
                else if (da[k].label == LBL_COORDS)
                    eq = da[k].flags == db[k].flags && !memcmp(da[k].coords, db[k].coords, sizeof da[k].coords);
            }
            *(u32 *)out = eq;
            *osz = 4;
            return 1;
        }
        if (na < 0 || nb < 0) { *rc = ERR_UNKNOWN_FMT; return 1; }
        if (info) { if (osz) *osz = 4 * (u32)nb; return 1; }
        if (!out || !osz || *osz < 4 * (u32)nb) { *rc = ERR_PARAM; return 1; }
        /* medido: entrada de um canal vai para todas as saídas;
         * saída de um canal vem do Center (Mono casa com Center) ou, de uma entrada estéreo, do esquerdo; os fones
         * (301/302) casam com L/R; nenhum par (ou saída vazia) -> 'fmt?', com -1 onde não casou */
        int achou = 0;
        for (int o = 0; o < nb; o++) {
            i32 m = -1;
            if (na == 1) m = 0;
            for (int k = 0; m < 0 && k < na; k++) {
                u32 x = da[k].label, y = db[o].label;
                if (x == 301) x = 1; else if (x == 302) x = 2;
                if (y == 301) y = 1; else if (y == 302) y = 2;
                if (lab_eq(x, y)) m = k;
            }
            if (m < 0 && nb == 1 && na == 2 && ((da[0].label == 1 && da[1].label == 2) || (da[0].label == 2 && da[1].label == 1)))
                m = da[0].label == 1 ? 0 : 1;   /* estéreo -> um canal: o esquerdo */
            if (m >= 0) achou = 1;
            ((i32 *)out)[o] = m;
        }
        *osz = 4 * (u32)nb;
        if (!achou && na != 1) *rc = ERR_UNSUP_DATA;   /* entrada de um canal nunca falha, nem para saída vazia */
        return 1;
    }
    case FCC4('v', 'a', 'c', 'l'): {   /* ValidateChannelLayout */
        const acl_t *l = spec;
        if (info) { if (osz) *osz = 0; return 1; }
        if (!l || ssz < 12) { *rc = ERR_PARAM; return 1; }
        if (l->tag == TAG_BITMAP) return 1;
        if (l->tag != TAG_DESCRIPTIONS) { if (!tag_known(l->tag)) *rc = ERR_UNKNOWN_FMT; return 1; }
        if (ssz < ACL_SIZE(l->n)) { *rc = ERR_PARAM; return 1; }
        for (u32 k = 0; k < l->n; k++) if (!label_valid(l->d[k].label)) { *rc = ERR_UNKNOWN_FMT; return 1; }
        return 1;
    }
    }
    return 0;
}
