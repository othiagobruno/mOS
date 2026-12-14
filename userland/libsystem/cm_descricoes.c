/*
 * CoreMedia (CMFormatDescriptionBridge.h): ponte entre CMFormatDescription e as descrições de amostra serializadas
 * dos arquivos QuickTime/ISO (ImageDescription, SoundDescription v0/v1/v2, TextDescription 'tx3g' e 'text',
 * TimeCodeDescription, ClosedCaptionDescription, MetadataDescription 'mebx'), nos dois sentidos, e os CMSwap* que
 * trocam a ordem dos bytes dos campos fixos e dos cabeçalhos de átomo.
 *
 * Layouts: QuickTime File Format e ISO/IEC 14496-12. O cabeçalho comum tem 16 bytes: tamanho (u32), formato (u32),
 * 6 bytes reservados e o índice de referência de dados (u16). Tudo em big-endian no arquivo.
 *
 * O que fica de fora (e o erro devolvido): flavors fora da lista do SDK (kCMFormatDescriptionBridgeError_
 * UnsupportedSampleDescriptionFlavor); 'hvcC' não é sintetizado a partir dos parameter sets ao serializar (só sai
 * se a descrição trouxer o átomo); o stringEncoding do nome do compressor só trata bytes como Latin-1/UTF-8.
 */
#include "cm_objs.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
u8 CFEqual(id a, id b);
id CFDataCreate(void *alloc, const u8 *b, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
u8 CFStringGetCString(id s, char *buf, long size, u32 enc);
id CFStringCreateWithBytes(void *alloc, const u8 *b, long n, u32 enc, u8 ext);
int CMVideoFormatDescriptionCreate(void *a, u32 codec, i32 w, i32 h, id ext, void **out);
int CMAudioFormatDescriptionCreate(void *a, const void *asbd, size_t ls, const void *l, size_t cs, const void *c, id ext, void **out);
int CMFormatDescriptionCreate(void *a, u32 media, u32 sub, id ext, void **out);
int CMTimeCodeFormatDescriptionCreate(void *a, u32 type, cm_time_t dur, u32 quanta, u32 flags, id ext, void **out);
cm_time_t CMTimeMake(i64 v, i32 s);
int CMMetadataCreateIdentifierForKeyAndKeySpace(void *a, id key, id keyspace, id *out);
int CMMetadataCreateKeySpaceFromIdentifier(void *a, id ident, id *out);
int CMMetadataCreateKeyFromIdentifierAsCFData(void *a, id ident, id *out);
extern void *kCFBooleanTrue;

enum {
    BR_PARAM = -12712, BR_ALLOC = -12713, BR_SERIAL = -12714, BR_FORMAT = -12715, BR_INCOMPAT = -12716,
    BR_FLAVOR = -12717
};
#define FCC(a, b, c, d) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(c) << 8) | (u32)(d))
#define UTF8 0x08000100u

/* ---------------------------------------------------------------- bytes */
static u16 rd16(const u8 *p) { return (u16)((p[0] << 8) | p[1]); }
static u32 rd32(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
static u64 rd64(const u8 *p) { return ((u64)rd32(p) << 32) | rd32(p + 4); }
static u32 le32(const u8 *p) { return ((u32)p[3] << 24) | ((u32)p[2] << 16) | ((u32)p[1] << 8) | p[0]; }
static void sw16(u8 *p) { u8 t = p[0]; p[0] = p[1]; p[1] = t; }
static void sw32(u8 *p) { u8 t = p[0]; p[0] = p[3]; p[3] = t; t = p[1]; p[1] = p[2]; p[2] = t; }
static void sw64(u8 *p) { for (int i = 0; i < 4; i++) { u8 t = p[i]; p[i] = p[7 - i]; p[7 - i] = t; } }

typedef struct { u8 *p; size_t n, cap; int err; } wb_t;
static void wb_need(wb_t *w, size_t k) {
    if (w->err || w->n + k <= w->cap) return;
    size_t c = w->cap ? w->cap * 2 : 128;
    while (c < w->n + k) c *= 2;
    u8 *q = realloc(w->p, c);
    if (!q) { w->err = 1; return; }
    w->p = q;
    w->cap = c;
}
static void w8(wb_t *w, u32 v) { wb_need(w, 1); if (!w->err) w->p[w->n++] = (u8)v; }
static void w16(wb_t *w, u32 v) { w8(w, v >> 8); w8(w, v); }
static void w32(wb_t *w, u32 v) { w16(w, v >> 16); w16(w, v); }
static void w64(wb_t *w, u64 v) { w32(w, (u32)(v >> 32)); w32(w, (u32)v); }
static void wbytes(wb_t *w, const void *b, size_t k) { wb_need(w, k); if (!w->err && k) { memcpy(w->p + w->n, b, k); w->n += k; } }
static void wpatch32(wb_t *w, size_t at, u32 v) { if (!w->err) { w->p[at] = (u8)(v >> 24); w->p[at + 1] = (u8)(v >> 16); w->p[at + 2] = (u8)(v >> 8); w->p[at + 3] = (u8)v; } }
static size_t atom_open(wb_t *w, u32 type) { size_t at = w->n; w32(w, 0); w32(w, type); return at; }
static void atom_close(wb_t *w, size_t at) { wpatch32(w, at, (u32)(w->n - at)); }
/* cabeçalho comum; o tamanho é corrigido no fim */
static void head(wb_t *w, u32 fmt, u16 dref) { w32(w, 0); w32(w, fmt); w32(w, 0); w16(w, 0); w16(w, dref); }
static int wb_finish(wb_t *w, void **out) {
    if (w->err) { free(w->p); return BR_ALLOC; }
    wpatch32(w, 0, (u32)w->n);
    bb_t *b = cx_cm_bb_new();
    if (!b || cx_cm_bb_grow(b, w->n)) { if (b) objc_release((id)b); free(w->p); return BR_ALLOC; }
    memcpy(b->data, w->p, w->n);
    b->len = w->n;
    free(w->p);
    *out = b;
    return 0;
}

/* ---------------------------------------------------------------- objetos */
static id mdict(void) { return MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new"); }
static id marr(void) { return MSG0(id, (id)cx_class_named("NSMutableArray"), "new"); }
static void dset(id d, const char *k, id v) { if (d && v) MSG(void, d, "setObject:forKey:", v, cx_str(k)); }
static void dsetk(id d, id k, id v) { if (d && v && k) MSG(void, d, "setObject:forKey:", v, k); }
static id dget(id d, const char *k) { return d ? MSG(id, d, "objectForKey:", cx_str(k)) : 0; }
static int dnum(id d, const char *k, i64 *v) {
    id n = dget(d, k);
    if (!n) return 0;
    *v = MSG0(i64, n, "longLongValue");
    return 1;
}
static double dnumf(id d, const char *k, double dflt) {
    id n = dget(d, k);
    return n ? MSG0(double, n, "doubleValue") : dflt;
}
static id data_of(const u8 *p, size_t n) { return CFDataCreate(0, p, (long)n); }
static id fcc_str(u32 t) {
    char s[5] = {(char)(t >> 24), (char)(t >> 16), (char)(t >> 8), (char)t, 0};
    return cx_str(s);
}
static u32 str_fcc(id s) {
    char b[8] = {0};
    if (!s || !CFStringGetCString(s, b, sizeof b, UTF8) || strlen(b) != 4) return 0;
    return FCC((u8)b[0], (u8)b[1], (u8)b[2], (u8)b[3]);
}
static int str_is(id s, const char *c) { return s && c && CFEqual(s, cx_str(c)); }
static fd_t *fd_of(void *d) { return cx_cm_as_fd(d); }
/* dados contíguos de um CMBlockBuffer */
static int bb_bytes(void *bb, const u8 **p, size_t *n) {
    bb_t *b = cx_cm_as_bb(bb);
    if (!b) return BR_PARAM;
    *p = b->data;
    *n = b->len;
    return 0;
}
/* átomos: [tamanho, tipo, conteúdo]; tamanho 0 ou fora do buffer encerra a lista */
typedef void (*atom_fn)(void *ctx, u32 type, const u8 *payload, size_t len);
static void walk_atoms(const u8 *p, size_t n, atom_fn fn, void *ctx) {
    size_t at = 0;
    while (at + 8 <= n) {
        u32 sz = rd32(p + at), ty = rd32(p + at + 4);
        if (sz < 8 || sz > n - at) break;
        fn(ctx, ty, p + at + 8, sz - 8);
        at += sz;
    }
}

/* ---------------------------------------------------------------- cor (ISO/IEC 23091-2) */
static const struct { u16 code; const char *s; } k_prim[] = {
    {1, "ITU_R_709_2"}, {5, "EBU_3213"}, {6, "SMPTE_C"}, {9, "ITU_R_2020"}, {11, "DCI_P3"}, {12, "P3_D65"}, {22, "P22"}};
static const struct { u16 code; const char *s; } k_xfer[] = {
    {1, "ITU_R_709_2"}, {7, "SMPTE_240M_1995"}, {8, "Linear"}, {13, "IEC_sRGB"}, {14, "ITU_R_2020"},
    {16, "SMPTE_ST_2084_PQ"}, {17, "SMPTE_ST_428_1"}, {18, "ITU_R_2100_HLG"}};
static const struct { u16 code; const char *s; } k_mat[] = {
    {1, "ITU_R_709_2"}, {6, "ITU_R_601_4"}, {7, "SMPTE_240M_1995"}, {9, "ITU_R_2020"}};
#define CODE2STR(tab, c) code2str(tab, sizeof tab / sizeof tab[0], c)
#define STR2CODE(tab, s) str2code(tab, sizeof tab / sizeof tab[0], s)
static const char *code2str(const void *tab, size_t n, u16 c) {
    const struct { u16 code; const char *s; } *t = tab;
    for (size_t i = 0; i < n; i++) if (t[i].code == c) return t[i].s;
    return 0;
}
static u16 str2code(const void *tab, size_t n, id s) {
    const struct { u16 code; const char *s; } *t = tab;
    for (size_t i = 0; s && i < n; i++) if (str_is(s, t[i].s)) return t[i].code;
    return 2;                                            /* "não especificado" */
}

/* ================================================================ CMSwap* */
/* to_host = 1: os dados estão em big-endian; os tamanhos são lidos antes da troca. */
static u32 cur32(const u8 *p, int to_host) { return to_host ? rd32(p) : le32(p); }
static void swap_head(u8 *d) { sw32(d); sw32(d + 4); sw16(d + 14); }
typedef enum { A_IMAGE, A_SOUND, A_TEXT, A_TC, A_CC, A_META } akind_t;
static void swap_atoms(u8 *p, size_t n, int to_host, akind_t k, int depth);
static void swap_atom_body(u32 ty, u8 *b, size_t len, int to_host, akind_t k, int depth) {
    switch (k) {
    case A_IMAGE:
        if (ty == FCC('p', 'a', 's', 'p') && len >= 8) { sw32(b); sw32(b + 4); }
        else if (ty == FCC('c', 'l', 'a', 'p') && len >= 32) for (int i = 0; i < 8; i++) sw32(b + 4 * i);
        else if (ty == FCC('g', 'a', 'm', 'a') && len >= 4) sw32(b);
        else if (ty == FCC('c', 'o', 'l', 'r') && len >= 10) {
            u32 ct = cur32(b, to_host);
            sw32(b);
            if (ct == FCC('n', 'c', 'l', 'c') || ct == FCC('n', 'c', 'l', 'x')) { sw16(b + 4); sw16(b + 6); sw16(b + 8); }
        }
        break;
    case A_SOUND:
        if (ty == FCC('w', 'a', 'v', 'e') && depth < 4) swap_atoms(b, len, to_host, k, depth + 1);
        else if (ty == FCC('f', 'r', 'm', 'a') && len >= 4) sw32(b);
        else if (ty == FCC('e', 'n', 'd', 'a') && len >= 2) sw16(b);
        else if (ty == FCC('c', 'h', 'a', 'n') && len >= 16) {
            /* versão/flags, tag, bitmap, número de descrições, cada uma: rótulo, flags, 3 coordenadas float */
            u32 nd = cur32(b + 12, to_host);
            for (int i = 0; i < 4; i++) sw32(b + 4 * i);
            for (u32 i = 0; i < nd && 16 + (size_t)(i + 1) * 20 <= len; i++) for (int j = 0; j < 5; j++) sw32(b + 16 + i * 20 + 4 * j);
        }
        break;
    case A_TEXT:
        if (ty == FCC('f', 't', 'a', 'b') && len >= 2) {
            u16 cnt = to_host ? rd16(b) : (u16)(b[0] | (b[1] << 8));
            sw16(b);
            size_t at = 2;
            for (u16 i = 0; i < cnt && at + 3 <= len; i++) { sw16(b + at); at += 3 + b[at + 2]; }
        }
        break;
    case A_TC:
        if (ty == FCC('n', 'a', 'm', 'e') && len >= 4) { sw16(b); sw16(b + 2); }
        break;
    case A_META:
        if (ty == FCC('k', 'e', 'y', 's') && depth == 0) swap_atoms(b, len, to_host, k, 1);
        else if (depth == 1) swap_atoms(b, len, to_host, k, 2);     /* entrada: o tipo é o id local */
        else if (ty == FCC('k', 'e', 'y', 'd') && len >= 4) sw32(b);
        else if (ty == FCC('d', 't', 'y', 'p') && len >= 4) {
            u32 ns = cur32(b, to_host);
            sw32(b);
            if (ns == 0 && len >= 8) sw32(b + 4);
        }
        break;
    case A_CC:
        break;
    }
}
static void swap_atoms(u8 *p, size_t n, int to_host, akind_t k, int depth) {
    size_t at = 0;
    while (at + 8 <= n) {
        u32 sz = cur32(p + at, to_host), ty = cur32(p + at + 4, to_host);
        if (sz < 8 || sz > n - at) break;
        sw32(p + at);
        sw32(p + at + 4);
        swap_atom_body(ty, p + at + 8, sz - 8, to_host, k, depth);
        at += sz;
    }
}
static int swap_desc(u8 *d, size_t n, int to_host, akind_t k) {
    if (!d || n < 16) return BR_PARAM;
    u32 sz = cur32(d, to_host);
    u32 fmt = cur32(d + 4, to_host);
    if (sz < 16 || sz > n) return BR_SERIAL;
    size_t body = 16;
    swap_head(d);
    switch (k) {
    case A_IMAGE:
        if (sz < 86) return BR_SERIAL;
        sw16(d + 16); sw16(d + 18);
        for (int o = 20; o <= 28; o += 4) sw32(d + o);
        sw16(d + 32); sw16(d + 34);
        for (int o = 36; o <= 44; o += 4) sw32(d + o);
        sw16(d + 48); sw16(d + 82); sw16(d + 84);
        body = 86;
        break;
    case A_SOUND: {
        if (sz < 36) return BR_SERIAL;
        u16 ver = to_host ? rd16(d + 16) : (u16)(d[16] | (d[17] << 8));
        sw16(d + 16); sw16(d + 18); sw32(d + 20);
        if (ver == 2) {
            if (sz < 72) return BR_SERIAL;
            for (int o = 24; o < 32; o += 2) sw16(d + o);
            sw32(d + 32); sw32(d + 36); sw64(d + 40);
            for (int o = 48; o < 72; o += 4) sw32(d + o);
            body = 72;
        } else {
            for (int o = 24; o < 32; o += 2) sw16(d + o);
            sw32(d + 32);
            body = 36;
            if (ver == 1) {
                if (sz < 52) return BR_SERIAL;
                for (int o = 36; o < 52; o += 4) sw32(d + o);
                body = 52;
            }
        }
        break;
    }
    case A_TEXT:
        if (fmt == FCC('t', 'x', '3', 'g')) {
            if (sz < 46) return BR_SERIAL;
            sw32(d + 16);
            for (int o = 26; o < 34; o += 2) sw16(d + o);
            sw16(d + 34); sw16(d + 36); sw16(d + 38);
            body = 46;
        } else {
            /* QuickTime 'text': flags, justificação, cor de fundo, caixa, 8 reservados, fonte, face, 3 reservados,
             * cor do texto, nome (Pascal) */
            if (sz < 59) return BR_SERIAL;
            sw32(d + 16); sw32(d + 20);
            for (int o = 24; o < 38; o += 2) sw16(d + o);
            sw64(d + 38);
            sw16(d + 46); sw16(d + 48); sw16(d + 51);
            for (int o = 53; o < 59; o += 2) sw16(d + o);
            body = sz;                                   /* o nome vai até o fim; não há átomos */
        }
        break;
    case A_TC:
        if (sz < 34) return BR_SERIAL;
        for (int o = 16; o < 32; o += 4) sw32(d + o);
        body = 34;
        break;
    case A_CC:
    case A_META:
        break;
    }
    if (body < sz) swap_atoms(d + body, sz - body, to_host, k, 0);
    return 0;
}
int CMSwapBigEndianImageDescriptionToHost(u8 *d, size_t n) { return swap_desc(d, n, 1, A_IMAGE); }
int CMSwapHostEndianImageDescriptionToBig(u8 *d, size_t n) { return swap_desc(d, n, 0, A_IMAGE); }
int CMSwapBigEndianSoundDescriptionToHost(u8 *d, size_t n) { return swap_desc(d, n, 1, A_SOUND); }
int CMSwapHostEndianSoundDescriptionToBig(u8 *d, size_t n) { return swap_desc(d, n, 0, A_SOUND); }
int CMSwapBigEndianTextDescriptionToHost(u8 *d, size_t n) { return swap_desc(d, n, 1, A_TEXT); }
int CMSwapHostEndianTextDescriptionToBig(u8 *d, size_t n) { return swap_desc(d, n, 0, A_TEXT); }
int CMSwapBigEndianTimeCodeDescriptionToHost(u8 *d, size_t n) { return swap_desc(d, n, 1, A_TC); }
int CMSwapHostEndianTimeCodeDescriptionToBig(u8 *d, size_t n) { return swap_desc(d, n, 0, A_TC); }
int CMSwapBigEndianClosedCaptionDescriptionToHost(u8 *d, size_t n) { return swap_desc(d, n, 1, A_CC); }
int CMSwapHostEndianClosedCaptionDescriptionToBig(u8 *d, size_t n) { return swap_desc(d, n, 0, A_CC); }
int CMSwapBigEndianMetadataDescriptionToHost(u8 *d, size_t n) { return swap_desc(d, n, 1, A_META); }
int CMSwapHostEndianMetadataDescriptionToBig(u8 *d, size_t n) { return swap_desc(d, n, 0, A_META); }

/* validação comum das entradas serializadas */
static int check_desc(const u8 *d, size_t n, size_t min, u32 *sz) {
    if (!d || n < 16) return BR_PARAM;
    *sz = rd32(d);
    if (*sz < min || *sz > n) return BR_SERIAL;
    return 0;
}
/* SampleDescriptionExtensionAtoms: { "tipo": CFData } (CFArray de CFData quando o tipo se repete) */
static void atoms_add(id atoms, u32 ty, const u8 *p, size_t n) {
    id k = fcc_str(ty), v = data_of(p, n), old = MSG(id, atoms, "objectForKey:", k);
    if (!old) { dsetk(atoms, k, v); return; }
    if (cx_is_str(old) || !MSG(BOOL, old, "respondsToSelector:", (SEL)sel_registerName("addObject:"))) {
        id a = marr();
        MSG(void, a, "addObject:", old);
        MSG(void, a, "addObject:", v);
        dsetk(atoms, k, a);
    } else MSG(void, old, "addObject:", v);
}
typedef struct { wb_t *w; } emit_ctx_t;
static void emit_atom_value(wb_t *w, u32 ty, id v) {
    if (!v) return;
    if (MSG(BOOL, v, "respondsToSelector:", (SEL)sel_registerName("bytes"))) {
        size_t at = atom_open(w, ty);
        wbytes(w, CFDataGetBytePtr(v), (size_t)CFDataGetLength(v));
        atom_close(w, at);
        return;
    }
    u64 n = MSG0(u64, v, "count");
    for (u64 i = 0; i < n; i++) emit_atom_value(w, ty, MSG(id, v, "objectAtIndex:", i));
}
/* escreve os átomos guardados, menos os listados em skip */
static void emit_atoms(wb_t *w, id atoms, const u32 *skip, int nskip) {
    id keys = atoms ? MSG0(id, atoms, "allKeys") : 0;
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        u32 ty = str_fcc(k);
        int skipit = !ty;
        for (int j = 0; j < nskip; j++) if (skip[j] == ty) skipit = 1;
        if (!skipit) emit_atom_value(w, ty, MSG(id, atoms, "objectForKey:", k));
    }
}

/* ================================================================ imagem */
static void avcc_sets(fd_t *f, const u8 *p, size_t n) {
    if (n < 7) return;
    int nal = (p[4] & 3) + 1;
    const u8 *sets[64];
    size_t sz[64], k = 0, at = 6;
    for (int pass = 0; pass < 2; pass++) {
        if (at >= n) break;
        u32 cnt = pass ? p[at] : (u32)(p[5] & 0x1F);
        if (pass) at++;
        for (u32 i = 0; i < cnt && at + 2 <= n && k < 64; i++) {
            size_t l = rd16(p + at);
            at += 2;
            if (at + l > n) return;
            sets[k] = p + at; sz[k] = l; k++;
            at += l;
        }
    }
    if (k) cx_cm_fd_store_sets(f, k, sets, sz, nal);
}
static void hvcc_sets(fd_t *f, const u8 *p, size_t n) {
    if (n < 23) return;
    int nal = (p[21] & 3) + 1;
    const u8 *sets[64];
    size_t sz[64], k = 0, at = 23;
    for (u32 a = 0; a < p[22] && at + 3 <= n; a++) {
        u32 cnt = rd16(p + at + 1);
        at += 3;
        for (u32 i = 0; i < cnt && at + 2 <= n && k < 64; i++) {
            size_t l = rd16(p + at);
            at += 2;
            if (at + l > n) return;
            sets[k] = p + at; sz[k] = l; k++;
            at += l;
        }
    }
    if (k) cx_cm_fd_store_sets(f, k, sets, sz, nal);
}
typedef struct { id ext, atoms; const u8 *avcc, *hvcc; size_t avcc_n, hvcc_n; } img_ctx_t;
static id num_ratio(u32 num, u32 den) {
    if (!den) den = 1;
    if (num % den == 0) return cx_num_i((i64)(num / den));
    return cx_num_d((double)(i32)num / (double)den);
}
static void img_atom(void *c, u32 ty, const u8 *b, size_t len) {
    img_ctx_t *x = c;
    atoms_add(x->atoms, ty, b, len);
    if (ty == FCC('p', 'a', 's', 'p') && len >= 8) {
        id d = mdict();
        dset(d, "HorizontalSpacing", cx_num_i(rd32(b)));
        dset(d, "VerticalSpacing", cx_num_i(rd32(b + 4)));
        dset(x->ext, "CVPixelAspectRatio", d);
    } else if (ty == FCC('c', 'l', 'a', 'p') && len >= 32) {
        id d = mdict();
        dset(d, "Width", num_ratio(rd32(b), rd32(b + 4)));
        dset(d, "Height", num_ratio(rd32(b + 8), rd32(b + 12)));
        dset(d, "HorizontalOffset", num_ratio(rd32(b + 16), rd32(b + 20)));
        dset(d, "VerticalOffset", num_ratio(rd32(b + 24), rd32(b + 28)));
        dset(x->ext, "CVCleanAperture", d);
    } else if (ty == FCC('f', 'i', 'e', 'l') && len >= 2) {
        dset(x->ext, "CVFieldCount", cx_num_i(b[0]));
        const char *det = b[1] == 1 ? "TemporalTopFirst" : b[1] == 6 ? "TemporalBottomFirst" :
                          b[1] == 9 ? "SpatialFirstLineEarly" : b[1] == 14 ? "SpatialFirstLineLate" : 0;
        if (b[0] == 2 && det) dset(x->ext, "CVFieldDetail", cx_str(det));
    } else if (ty == FCC('g', 'a', 'm', 'a') && len >= 4) {
        dset(x->ext, "CVImageBufferGammaLevel", cx_num_d(rd32(b) / 65536.0));
    } else if (ty == FCC('c', 'o', 'l', 'r') && len >= 10 &&
               (rd32(b) == FCC('n', 'c', 'l', 'c') || rd32(b) == FCC('n', 'c', 'l', 'x'))) {
        const char *pr = CODE2STR(k_prim, rd16(b + 4)), *tf = CODE2STR(k_xfer, rd16(b + 6)), *mx = CODE2STR(k_mat, rd16(b + 8));
        if (pr) dset(x->ext, "CVImageBufferColorPrimaries", cx_str(pr));
        if (tf) dset(x->ext, "CVImageBufferTransferFunction", cx_str(tf));
        if (mx) dset(x->ext, "CVImageBufferYCbCrMatrix", cx_str(mx));
        if (rd32(b) == FCC('n', 'c', 'l', 'x') && len >= 11 && (b[10] & 0x80)) dset(x->ext, "FullRangeVideo", (id)kCFBooleanTrue);
    } else if (ty == FCC('a', 'v', 'c', 'C')) { x->avcc = b; x->avcc_n = len; }
    else if (ty == FCC('h', 'v', 'c', 'C')) { x->hvcc = b; x->hvcc_n = len; }
}
static int image_from(const u8 *d, size_t n, u32 enc, id flavor, void **out) {
    (void)flavor;
    u32 sz;
    if (!out) return BR_PARAM;
    int rc = check_desc(d, n, 86, &sz);
    if (rc) return rc;
    img_ctx_t x = {mdict(), mdict(), 0, 0, 0, 0};
    if (!x.ext || !x.atoms) return BR_ALLOC;
    dset(x.ext, "Version", cx_num_i(rd16(d + 16)));
    dset(x.ext, "RevisionLevel", cx_num_i(rd16(d + 18)));
    if (rd32(d + 20)) dset(x.ext, "Vendor", fcc_str(rd32(d + 20)));
    dset(x.ext, "TemporalQuality", cx_num_i(rd32(d + 24)));
    dset(x.ext, "SpatialQuality", cx_num_i(rd32(d + 28)));
    u8 nl = d[50] > 31 ? 31 : d[50];
    if (nl) dset(x.ext, "FormatName", CFStringCreateWithBytes(0, d + 51, nl, enc ? enc : UTF8, 0));
    dset(x.ext, "Depth", cx_num_i(rd16(d + 82)));
    dset(x.ext, "VerbatimSampleDescription", data_of(d, sz));
    walk_atoms(d + 86, sz - 86, img_atom, &x);
    if (MSG0(u64, x.atoms, "count")) dset(x.ext, "SampleDescriptionExtensionAtoms", x.atoms);
    rc = CMVideoFormatDescriptionCreate(0, rd32(d + 4), rd16(d + 32), rd16(d + 34), x.ext, out);
    if (rc) return rc;
    fd_t *f = fd_of(*out);
    if (f && x.avcc) avcc_sets(f, x.avcc, x.avcc_n);
    else if (f && x.hvcc) hvcc_sets(f, x.hvcc, x.hvcc_n);
    return 0;
}
int CMVideoFormatDescriptionCreateFromBigEndianImageDescriptionData(void *a, const u8 *d, size_t n, u32 enc, id flavor, void **out) {
    (void)a;
    return image_from(d, n, enc, flavor, out);
}
int CMVideoFormatDescriptionCreateFromBigEndianImageDescriptionBlockBuffer(void *a, void *bb, u32 enc, id flavor, void **out) {
    const u8 *p; size_t n;
    (void)a;
    int rc = bb_bytes(bb, &p, &n);
    return rc ? rc : image_from(p, n, enc, flavor, out);
}
static int image_flavor_ok(id fl) {
    return !fl || str_is(fl, "QuickTimeMovie") || str_is(fl, "ISOFamily") || str_is(fl, "3GPFamily") ||
           str_is(fl, "ISOFamilyWithAppleExtensions");
}
int CMVideoFormatDescriptionCopyAsBigEndianImageDescriptionBlockBuffer(void *a, void *desc, u32 enc, id flavor, void **out) {
    (void)a;
    fd_t *f = fd_of(desc);
    if (!out || !f) return BR_PARAM;
    if (f->media != FCC('v', 'i', 'd', 'e')) return BR_FORMAT;
    if (!image_flavor_ok(flavor)) return BR_FLAVOR;
    wb_t w = {0};
    id verb = dget(f->ext, "VerbatimSampleDescription");
    if (verb && CFDataGetLength(verb) >= 86) {
        wbytes(&w, CFDataGetBytePtr(verb), (size_t)CFDataGetLength(verb));
        return wb_finish(&w, out);
    }
    i64 v;
    head(&w, f->subtype, 0xFFFF);
    w16(&w, dnum(f->ext, "Version", &v) ? (u32)v : 0);
    w16(&w, dnum(f->ext, "RevisionLevel", &v) ? (u32)v : 0);
    w32(&w, str_fcc(dget(f->ext, "Vendor")));
    w32(&w, dnum(f->ext, "TemporalQuality", &v) ? (u32)v : 0x200);
    w32(&w, dnum(f->ext, "SpatialQuality", &v) ? (u32)v : 0x200);
    w16(&w, (u32)f->w);
    w16(&w, (u32)f->h);
    w32(&w, 0x480000);
    w32(&w, 0x480000);
    w32(&w, 0);
    w16(&w, 1);
    /* nome do compressor: Pascal de 31 bytes; sem nome, o fourcc entre aspas */
    char name[32];
    id fn = dget(f->ext, "FormatName");
    if (!fn || !CFStringGetCString(fn, name, sizeof name, enc ? enc : UTF8)) {
        name[0] = '\''; name[1] = (char)(f->subtype >> 24); name[2] = (char)(f->subtype >> 16);
        name[3] = (char)(f->subtype >> 8); name[4] = (char)f->subtype; name[5] = '\''; name[6] = 0;
    }
    size_t nl = strlen(name);
    if (nl > 31) nl = 31;
    u8 pas[32];
    memset(pas, 0, sizeof pas);
    pas[0] = (u8)nl;
    memcpy(pas + 1, name, nl);
    wbytes(&w, pas, 32);
    w16(&w, dnum(f->ext, "Depth", &v) ? (u32)v : 24);
    w16(&w, 0xFFFF);
    /* átomos: os guardados, depois os que as extensões descrevem e ainda não estão lá */
    id atoms = dget(f->ext, "SampleDescriptionExtensionAtoms");
    emit_atoms(&w, atoms, 0, 0);
    int iso = flavor && !str_is(flavor, "QuickTimeMovie");
    id par = dget(f->ext, "CVPixelAspectRatio");
    if (par && !dget(atoms, "pasp")) {
        size_t at = atom_open(&w, FCC('p', 'a', 's', 'p'));
        w32(&w, (u32)dnumf(par, "HorizontalSpacing", 1));
        w32(&w, (u32)dnumf(par, "VerticalSpacing", 1));
        atom_close(&w, at);
    }
    id ca = dget(f->ext, "CVCleanAperture");
    if (ca && !dget(atoms, "clap")) {
        size_t at = atom_open(&w, FCC('c', 'l', 'a', 'p'));
        static const char *const ck[4] = {"Width", "Height", "HorizontalOffset", "VerticalOffset"};
        for (int i = 0; i < 4; i++) {
            double x = dnumf(ca, ck[i], 0);
            i64 xi = (i64)x;
            if ((double)xi == x) { w32(&w, (u32)xi); w32(&w, 1); }
            else { w32(&w, (u32)(i64)(x * 1000.0)); w32(&w, 1000); }
        }
        atom_close(&w, at);
    }
    id pr = dget(f->ext, "CVImageBufferColorPrimaries"), tf = dget(f->ext, "CVImageBufferTransferFunction"),
       mx = dget(f->ext, "CVImageBufferYCbCrMatrix");
    if ((pr || tf || mx) && !dget(atoms, "colr")) {
        size_t at = atom_open(&w, FCC('c', 'o', 'l', 'r'));
        w32(&w, iso ? FCC('n', 'c', 'l', 'x') : FCC('n', 'c', 'l', 'c'));
        w16(&w, STR2CODE(k_prim, pr));
        w16(&w, STR2CODE(k_xfer, tf));
        w16(&w, STR2CODE(k_mat, mx));
        if (iso) { id fr = dget(f->ext, "FullRangeVideo"); w8(&w, fr && MSG0(BOOL, fr, "boolValue") ? 0x80 : 0); }
        atom_close(&w, at);
    }
    i64 fc;
    if (dnum(f->ext, "CVFieldCount", &fc) && !dget(atoms, "fiel")) {
        id det = dget(f->ext, "CVFieldDetail");
        u32 dv = str_is(det, "TemporalTopFirst") ? 1 : str_is(det, "TemporalBottomFirst") ? 6 :
                 str_is(det, "SpatialFirstLineEarly") ? 9 : str_is(det, "SpatialFirstLineLate") ? 14 : 0;
        size_t at = atom_open(&w, FCC('f', 'i', 'e', 'l'));
        w8(&w, (u32)fc);
        w8(&w, dv);
        atom_close(&w, at);
    }
    id gm = dget(f->ext, "CVImageBufferGammaLevel");
    if (gm && !iso && !dget(atoms, "gama")) {
        size_t at = atom_open(&w, FCC('g', 'a', 'm', 'a'));
        w32(&w, (u32)(MSG0(double, gm, "doubleValue") * 65536.0));
        atom_close(&w, at);
    }
    /* avcC a partir dos parameter sets do H.264 (SPS antes dos PPS, como a VideoToolbox entrega) */
    if (!dget(atoms, "avcC") && f->np && f->pset && (f->subtype == FCC('a', 'v', 'c', '1') || f->subtype == FCC('a', 'v', 'c', '3'))) {
        size_t nsps = 0;
        for (size_t i = 0; i < f->np; i++) if (f->psz[i] && (f->pset[f->poff[i]] & 0x1F) == 7) nsps++;
        const u8 *sps0 = 0;
        for (size_t i = 0; i < f->np && !sps0; i++) if (f->psz[i] >= 4 && (f->pset[f->poff[i]] & 0x1F) == 7) sps0 = f->pset + f->poff[i];
        if (sps0) {
            size_t at = atom_open(&w, FCC('a', 'v', 'c', 'C'));
            w8(&w, 1); w8(&w, sps0[1]); w8(&w, sps0[2]); w8(&w, sps0[3]);
            w8(&w, 0xFC | (u32)((f->nal ? f->nal : 4) - 1));
            w8(&w, 0xE0 | (u32)nsps);
            for (int pass = 0; pass < 2; pass++) {
                if (pass) w8(&w, (u32)(f->np - nsps));
                for (size_t i = 0; i < f->np; i++) {
                    int is_sps = f->psz[i] && (f->pset[f->poff[i]] & 0x1F) == 7;
                    if (is_sps == !pass) { w16(&w, (u32)f->psz[i]); wbytes(&w, f->pset + f->poff[i], f->psz[i]); }
                }
            }
            atom_close(&w, at);
        }
    }
    return wb_finish(&w, out);
}

/* ================================================================ som */
typedef struct { double rate; u32 fmt, flags, bpp, fpp, bpf, ch, bits, reserved; } asbd_t;
enum { AF_FLOAT = 1, AF_BIGENDIAN = 2, AF_SIGNED = 4, AF_PACKED = 8, AF_NONINTERLEAVED = 32 };
#define LPCM FCC('l', 'p', 'c', 'm')
typedef struct { u32 frma; int enda; const u8 *cookie; size_t cookie_n; const u8 *chan; size_t chan_n; } snd_ctx_t;
static void snd_atom(void *c, u32 ty, const u8 *b, size_t len);
static void snd_wave(void *c, u32 ty, const u8 *b, size_t len) {
    snd_ctx_t *x = c;
    if (ty == FCC('f', 'r', 'm', 'a') && len >= 4) x->frma = rd32(b);
    else if (ty == FCC('e', 'n', 'd', 'a') && len >= 2) x->enda = rd16(b) != 0;
    else snd_atom(c, ty, b, len);
}
static void snd_atom(void *c, u32 ty, const u8 *b, size_t len) {
    snd_ctx_t *x = c;
    if (ty == FCC('w', 'a', 'v', 'e')) walk_atoms(b, len, snd_wave, c);
    else if ((ty == FCC('e', 's', 'd', 's') || ty == FCC('a', 'l', 'a', 'c')) && len > 4 && !x->cookie) { x->cookie = b + 4; x->cookie_n = len - 4; }
    else if ((ty == FCC('d', 'a', 'c', '3') || ty == FCC('d', 'e', 'c', '3') || ty == FCC('d', 'O', 'p', 's') ||
              ty == FCC('d', 'f', 'L', 'a')) && !x->cookie) { x->cookie = b; x->cookie_n = len; }
    else if (ty == FCC('c', 'h', 'a', 'n') && len > 4) { x->chan = b + 4; x->chan_n = len - 4; }
}
/* fourccs de PCM das descrições v0/v1 */
static int legacy_pcm(u32 f, u16 ss, int enda, asbd_t *a) {
    u32 bits = 0, fl = AF_PACKED;
    switch (f) {
    case FCC('t', 'w', 'o', 's'): case FCC('N', 'O', 'N', 'E'): bits = ss == 8 ? 8 : 16; fl |= AF_SIGNED | (bits > 8 ? AF_BIGENDIAN : 0); break;
    case FCC('s', 'o', 'w', 't'): bits = 16; fl |= AF_SIGNED; break;
    case FCC('r', 'a', 'w', ' '): bits = 8; break;
    case FCC('i', 'n', '2', '4'): bits = 24; fl |= AF_SIGNED | (enda ? 0 : AF_BIGENDIAN); break;
    case FCC('i', 'n', '3', '2'): bits = 32; fl |= AF_SIGNED | (enda ? 0 : AF_BIGENDIAN); break;
    case FCC('f', 'l', '3', '2'): bits = 32; fl |= AF_FLOAT | (enda ? 0 : AF_BIGENDIAN); break;
    case FCC('f', 'l', '6', '4'): bits = 64; fl |= AF_FLOAT | (enda ? 0 : AF_BIGENDIAN); break;
    default: return 0;
    }
    a->fmt = LPCM;
    a->flags = fl;
    a->bits = bits;
    a->bpf = bits / 8 * a->ch;
    a->bpp = a->bpf;
    a->fpp = 1;
    return 1;
}
static int sound_from(const u8 *d, size_t n, id flavor, void **out) {
    u32 sz;
    if (!out) return BR_PARAM;
    if (flavor && !str_is(flavor, "QuickTimeMovie") && !str_is(flavor, "QuickTimeMovieV2") &&
        !str_is(flavor, "ISOFamily") && !str_is(flavor, "3GPFamily")) return BR_FLAVOR;
    int rc = check_desc(d, n, 36, &sz);
    if (rc) return rc;
    asbd_t a;
    memset(&a, 0, sizeof a);
    u32 four = rd32(d + 4);
    u16 ver = rd16(d + 16), ss = 16;
    size_t body;
    u32 spp = 0, bpk = 0, bfr = 0;
    i16 comp = 0;
    if (ver == 2) {
        if (sz < 72) return BR_SERIAL;
        u64 r = rd64(d + 40);
        memcpy(&a.rate, &r, 8);
        a.ch = rd32(d + 48);
        a.bits = rd32(d + 56);
        a.flags = rd32(d + 60);
        bpk = rd32(d + 64);
        spp = rd32(d + 68);
        body = 72;
    } else if (ver <= 1) {
        a.ch = rd16(d + 24);
        ss = rd16(d + 26);
        comp = (i16)rd16(d + 28);
        a.rate = rd32(d + 32) / 65536.0;
        body = 36;
        if (ver == 1) {
            if (sz < 52) return BR_SERIAL;
            spp = rd32(d + 36); bpk = rd32(d + 40); bfr = rd32(d + 44);
            body = 52;
        }
    } else return BR_SERIAL;
    snd_ctx_t x = {0, 0, 0, 0, 0, 0};
    walk_atoms(d + body, sz - body, snd_atom, &x);
    u32 real = x.frma ? x.frma : four;
    if (ver == 2 && real == LPCM) {
        a.fmt = LPCM;
        a.bpp = bpk;
        a.bpf = bpk;
        a.fpp = 1;
    } else if (!legacy_pcm(real, ss, x.enda, &a)) {
        a.fmt = real == FCC('m', 'p', '4', 'a') ? FCC('a', 'a', 'c', ' ') : real;
        if (ver != 2) a.bits = 0;
        a.fpp = spp ? spp : (a.fmt == FCC('a', 'a', 'c', ' ') ? 1024 : 0);
        a.bpp = comp == -2 ? 0 : bpk;
        a.bpf = ver == 1 && comp != -2 ? bfr : 0;
        if (ver != 2) a.flags = 0;
    }
    return CMAudioFormatDescriptionCreate(0, &a, x.chan_n, x.chan, x.cookie_n, x.cookie, 0, out);
}
int CMAudioFormatDescriptionCreateFromBigEndianSoundDescriptionData(void *al, const u8 *d, size_t n, id flavor, void **out) {
    (void)al;
    return sound_from(d, n, flavor, out);
}
int CMAudioFormatDescriptionCreateFromBigEndianSoundDescriptionBlockBuffer(void *al, void *bb, id flavor, void **out) {
    const u8 *p; size_t n;
    (void)al;
    int rc = bb_bytes(bb, &p, &n);
    return rc ? rc : sound_from(p, n, flavor, out);
}
/* fourcc de uma faixa PCM nas descrições v0/v1 do QuickTime; 0 = precisa da v2 */
static u32 pcm_fourcc(const asbd_t *a, int *enda) {
    int fl = (a->flags & AF_FLOAT) != 0, be = (a->flags & AF_BIGENDIAN) != 0;
    *enda = 0;
    if (a->flags & AF_NONINTERLEAVED) return 0;
    if (fl) { *enda = !be; return a->bits == 32 ? FCC('f', 'l', '3', '2') : a->bits == 64 ? FCC('f', 'l', '6', '4') : 0; }
    if (a->bits == 8) return (a->flags & AF_SIGNED) ? FCC('t', 'w', 'o', 's') : FCC('r', 'a', 'w', ' ');
    if (a->bits == 16) return be ? FCC('t', 'w', 'o', 's') : FCC('s', 'o', 'w', 't');
    *enda = !be;
    return a->bits == 24 ? FCC('i', 'n', '2', '4') : a->bits == 32 ? FCC('i', 'n', '3', '2') : 0;
}
static void emit_chan(wb_t *w, fd_t *f) {
    if (!f->layout || f->layout_n < 12) return;
    const u8 *l = f->layout;
    size_t at = atom_open(w, FCC('c', 'h', 'a', 'n'));
    w32(w, 0);
    u32 nd = le32(l + 8);
    w32(w, le32(l)); w32(w, le32(l + 4)); w32(w, nd);
    for (u32 i = 0; i < nd && 12 + (size_t)(i + 1) * 20 <= f->layout_n; i++) for (int j = 0; j < 5; j++) w32(w, le32(l + 12 + i * 20 + 4 * j));
    atom_close(w, at);
}
/* o cookie de AAC/ALAC vai num átomo com versão/flags; os de AC-3, E-AC-3, Opus e FLAC são o próprio conteúdo */
static void emit_cookie(wb_t *w, fd_t *f, u32 fmt) {
    if (!f->cookie || !f->cookie_n) return;
    u32 ty = fmt == FCC('a', 'a', 'c', ' ') ? FCC('e', 's', 'd', 's') : fmt == FCC('a', 'l', 'a', 'c') ? FCC('a', 'l', 'a', 'c') :
             fmt == FCC('a', 'c', '-', '3') ? FCC('d', 'a', 'c', '3') : fmt == FCC('e', 'c', '-', '3') ? FCC('d', 'e', 'c', '3') :
             fmt == FCC('o', 'p', 'u', 's') ? FCC('d', 'O', 'p', 's') : fmt == FCC('f', 'L', 'a', 'C') ? FCC('d', 'f', 'L', 'a') : 0;
    if (!ty) {
        /* cookie de outro codec: entra como está se já for uma lista de átomos */
        if (f->cookie_n >= 8 && rd32(f->cookie) <= f->cookie_n && rd32(f->cookie) >= 8) wbytes(w, f->cookie, f->cookie_n);
        return;
    }
    size_t at = atom_open(w, ty);
    if (ty == FCC('e', 's', 'd', 's') || ty == FCC('a', 'l', 'a', 'c')) w32(w, 0);
    wbytes(w, f->cookie, f->cookie_n);
    atom_close(w, at);
}
static u32 sample_fourcc(u32 fmt) { return fmt == FCC('a', 'a', 'c', ' ') ? FCC('m', 'p', '4', 'a') : fmt; }
int CMAudioFormatDescriptionCopyAsBigEndianSoundDescriptionBlockBuffer(void *al, void *desc, id flavor, void **out) {
    (void)al;
    fd_t *f = fd_of(desc);
    if (!out || !f) return BR_PARAM;
    if (f->media != FCC('s', 'o', 'u', 'n') || !f->has_asbd) return BR_FORMAT;
    asbd_t a;
    memcpy(&a, f->asbd, sizeof a);
    int qt = !flavor || str_is(flavor, "QuickTimeMovie"), v2 = str_is(flavor, "QuickTimeMovieV2");
    int iso = str_is(flavor, "ISOFamily") || str_is(flavor, "3GPFamily");
    if (!qt && !v2 && !iso) return BR_FLAVOR;
    u32 rate16 = a.rate < 65536.0 ? (u32)(a.rate * 65536.0) : 0;
    wb_t w = {0};
    int enda = 0;
    u32 pf = a.fmt == LPCM ? pcm_fourcc(&a, &enda) : 0;
    if (iso) {
        if (a.fmt == LPCM && pf != FCC('s', 'o', 'w', 't') && pf != FCC('t', 'w', 'o', 's')) return BR_INCOMPAT;
        head(&w, a.fmt == LPCM ? pf : sample_fourcc(a.fmt), 0xFFFF);
        w16(&w, 0); w16(&w, 0); w32(&w, 0);
        w16(&w, a.ch); w16(&w, a.fmt == LPCM ? a.bits : 16); w16(&w, 0); w16(&w, 0); w32(&w, rate16);
        emit_cookie(&w, f, a.fmt);
        emit_chan(&w, f);
        return wb_finish(&w, out);
    }
    if (v2 || (a.fmt == LPCM && !pf)) {
        head(&w, a.fmt == LPCM ? LPCM : sample_fourcc(a.fmt), 0xFFFF);
        w16(&w, 2); w16(&w, 0); w32(&w, 0);
        w16(&w, 3); w16(&w, 16); w16(&w, 0xFFFE); w16(&w, 0); w32(&w, 0x10000); w32(&w, 72);
        u64 r;
        memcpy(&r, &a.rate, 8);
        w64(&w, r);
        w32(&w, a.ch); w32(&w, 0x7F000000); w32(&w, a.bits); w32(&w, a.flags); w32(&w, a.bpp); w32(&w, a.fpp);
        emit_cookie(&w, f, a.fmt);
        emit_chan(&w, f);
        return wb_finish(&w, out);
    }
    if (pf == FCC('s', 'o', 'w', 't') || pf == FCC('t', 'w', 'o', 's') || pf == FCC('r', 'a', 'w', ' ')) {
        /* PCM de 8/16 bits: v0, como nos filmes antigos */
        head(&w, pf, 0xFFFF);
        w16(&w, 0); w16(&w, 0); w32(&w, 0);
        w16(&w, a.ch); w16(&w, a.bits); w16(&w, 0); w16(&w, 0); w32(&w, rate16);
        emit_chan(&w, f);
        return wb_finish(&w, out);
    }
    /* v1 com o átomo 'wave' (frma, enda/codec, cookie, terminador) */
    u32 four = a.fmt == LPCM ? pf : sample_fourcc(a.fmt);
    head(&w, four, 0xFFFF);
    w16(&w, 1); w16(&w, 0); w32(&w, 0);
    w16(&w, a.ch); w16(&w, 16); w16(&w, a.fmt == LPCM ? 0xFFFF : 0xFFFE); w16(&w, 0); w32(&w, rate16);
    if (a.fmt == LPCM) { w32(&w, 1); w32(&w, a.bits / 8); w32(&w, a.bpf); w32(&w, 2); }
    else {
        /* VBR: o v1 legado guarda 1 byte por pacote e um "quadro" de 1 byte por canal (o que o CoreMedia escreve) */
        u32 bpk = a.bpp ? a.bpp : 1;
        w32(&w, a.fpp); w32(&w, bpk); w32(&w, bpk * a.ch); w32(&w, 2);
    }
    size_t wave = atom_open(&w, FCC('w', 'a', 'v', 'e'));
    size_t at = atom_open(&w, FCC('f', 'r', 'm', 'a'));
    w32(&w, four);
    atom_close(&w, at);
    if (a.fmt == LPCM) {
        if (enda) { at = atom_open(&w, FCC('e', 'n', 'd', 'a')); w16(&w, 1); atom_close(&w, at); }
    } else {
        if (four == FCC('m', 'p', '4', 'a')) { at = atom_open(&w, FCC('m', 'p', '4', 'a')); w32(&w, 0); atom_close(&w, at); }
        emit_cookie(&w, f, a.fmt);
    }
    w32(&w, 8); w32(&w, 0);                              /* terminador */
    atom_close(&w, wave);
    emit_chan(&w, f);
    return wb_finish(&w, out);
}
/* v0 e v1 de taxa constante usam a tabela de amostras legada (uma entrada por quadro); v2 e VBR (compressionID
 * -2) não; o ISO não usa */
u8 CMDoesBigEndianSoundDescriptionRequireLegacyCBRSampleTableLayout(void *bb, id flavor) {
    const u8 *d; size_t n;
    if (bb_bytes(bb, &d, &n) || n < 36) return 0;
    if (flavor && (str_is(flavor, "ISOFamily") || str_is(flavor, "3GPFamily"))) return 0;
    u16 ver = rd16(d + 16);
    if (ver == 0) return 1;
    if (ver == 1) return (i16)rd16(d + 28) != -2;
    return 0;
}

/* ================================================================ texto */
static id color_dict(const u8 *c, int sixteen) {
    id d = mdict();
    if (sixteen) {
        dset(d, "Red", cx_num_i(rd16(c))); dset(d, "Green", cx_num_i(rd16(c + 2))); dset(d, "Blue", cx_num_i(rd16(c + 4)));
    } else {
        /* tx3g: bytes guardados como SInt8, como no CoreMedia */
        dset(d, "Red", cx_num_i((i8)c[0])); dset(d, "Green", cx_num_i((i8)c[1]));
        dset(d, "Blue", cx_num_i((i8)c[2])); dset(d, "Alpha", cx_num_i((i8)c[3]));
    }
    return d;
}
static id box_dict(const u8 *b) {
    id d = mdict();
    dset(d, "Top", cx_num_i((i16)rd16(b))); dset(d, "Left", cx_num_i((i16)rd16(b + 2)));
    dset(d, "Bottom", cx_num_i((i16)rd16(b + 4))); dset(d, "Right", cx_num_i((i16)rd16(b + 6)));
    return d;
}
static void dec_str(char *o, unsigned v) {
    char t[8];
    int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v);
    for (int i = 0; i < k; i++) o[i] = t[k - 1 - i];
    o[k] = 0;
}
typedef struct { id ext; } txt_ctx_t;
static void txt_atom(void *c, u32 ty, const u8 *b, size_t len) {
    txt_ctx_t *x = c;
    if (ty != FCC('f', 't', 'a', 'b') || len < 2) return;
    id tab = mdict();
    u16 cnt = rd16(b);
    size_t at = 2;
    for (u16 i = 0; i < cnt && at + 3 <= len; i++) {
        u16 fid = rd16(b + at);
        u8 nl = b[at + 2];
        if (at + 3 + nl > len) break;
        char k[8];
        dec_str(k, fid);
        dset(tab, k, CFStringCreateWithBytes(0, b + at + 3, nl, UTF8, 0));
        at += 3 + nl;
    }
    dset(x->ext, "FontTable", tab);
}
static int text_from(const u8 *d, size_t n, id flavor, u32 media, void **out) {
    (void)flavor;
    u32 sz;
    if (!out) return BR_PARAM;
    int rc = check_desc(d, n, 16, &sz);
    if (rc) return rc;
    u32 four = rd32(d + 4);
    id ext = mdict();
    if (four == FCC('t', 'x', '3', 'g')) {
        if (sz < 46) return BR_SERIAL;
        dset(ext, "DisplayFlags", cx_num_i(rd32(d + 16)));
        dset(ext, "HorizontalJustification", cx_num_i((i8)d[20]));
        dset(ext, "VerticalJustification", cx_num_i((i8)d[21]));
        dset(ext, "BackgroundColor", color_dict(d + 22, 0));
        dset(ext, "DefaultTextBox", box_dict(d + 26));
        id st = mdict();
        dset(st, "StartChar", cx_num_i(rd16(d + 34)));
        dset(st, "EndChar", cx_num_i(rd16(d + 36)));
        dset(st, "Font", cx_num_i(rd16(d + 38)));
        dset(st, "FontFace", cx_num_i(d[40]));
        dset(st, "FontSize", cx_num_i(d[41]));
        dset(st, "ForegroundColor", color_dict(d + 42, 0));
        dset(ext, "DefaultStyle", st);
        txt_ctx_t x = {ext};
        walk_atoms(d + 46, sz - 46, txt_atom, &x);
    } else if (four == FCC('t', 'e', 'x', 't')) {
        if (sz < 59) return BR_SERIAL;
        dset(ext, "DisplayFlags", cx_num_i(rd32(d + 16)));
        dset(ext, "TextJustification", cx_num_i((i32)rd32(d + 20)));
        dset(ext, "BackgroundColor", color_dict(d + 24, 1));
        dset(ext, "DefaultTextBox", box_dict(d + 30));
        id st = mdict();
        dset(st, "Font", cx_num_i(rd16(d + 46)));
        dset(st, "FontFace", cx_num_i(rd16(d + 48)));
        dset(st, "ForegroundColor", color_dict(d + 53, 1));
        dset(ext, "DefaultStyle", st);
        if (sz > 59 && d[59] && 60 + (size_t)d[59] <= sz) dset(ext, "DefaultFontName", CFStringCreateWithBytes(0, d + 60, d[59], UTF8, 0));
    } else return BR_INCOMPAT;
    return CMFormatDescriptionCreate(0, media ? media : FCC('t', 'e', 'x', 't'), four, ext, out);
}
int CMTextFormatDescriptionCreateFromBigEndianTextDescriptionData(void *a, const u8 *d, size_t n, id flavor, u32 media, void **out) {
    (void)a;
    return text_from(d, n, flavor, media, out);
}
int CMTextFormatDescriptionCreateFromBigEndianTextDescriptionBlockBuffer(void *a, void *bb, id flavor, u32 media, void **out) {
    const u8 *p; size_t n;
    (void)a;
    int rc = bb_bytes(bb, &p, &n);
    return rc ? rc : text_from(p, n, flavor, media, out);
}
static void w_color(wb_t *w, id c, int sixteen) {
    static const char *const k[4] = {"Red", "Green", "Blue", "Alpha"};
    for (int i = 0; i < (sixteen ? 3 : 4); i++) {
        double v = dnumf(c, k[i], i == 3 ? -1 : 0);
        if (sixteen) w16(w, (u32)(i64)v); else w8(w, (u32)(i64)v);
    }
}
static void w_box(wb_t *w, id b) {
    w16(w, (u32)(i64)dnumf(b, "Top", 0)); w16(w, (u32)(i64)dnumf(b, "Left", 0));
    w16(w, (u32)(i64)dnumf(b, "Bottom", 0)); w16(w, (u32)(i64)dnumf(b, "Right", 0));
}
int CMTextFormatDescriptionCopyAsBigEndianTextDescriptionBlockBuffer(void *a, void *desc, id flavor, void **out) {
    (void)a; (void)flavor;
    fd_t *f = fd_of(desc);
    if (!out || !f) return BR_PARAM;
    if (f->media != FCC('t', 'e', 'x', 't') && f->media != FCC('s', 'b', 't', 'l')) return BR_FORMAT;
    wb_t w = {0};
    id st = dget(f->ext, "DefaultStyle");
    head(&w, f->subtype, 1);
    if (f->subtype == FCC('t', 'x', '3', 'g')) {
        w32(&w, (u32)(i64)dnumf(f->ext, "DisplayFlags", 0));
        w8(&w, (u32)(i64)dnumf(f->ext, "HorizontalJustification", 0));
        w8(&w, (u32)(i64)dnumf(f->ext, "VerticalJustification", 0));
        w_color(&w, dget(f->ext, "BackgroundColor"), 0);
        w_box(&w, dget(f->ext, "DefaultTextBox"));
        w16(&w, (u32)(i64)dnumf(st, "StartChar", 0));
        w16(&w, (u32)(i64)dnumf(st, "EndChar", 0));
        w16(&w, (u32)(i64)dnumf(st, "Font", 1));
        w8(&w, (u32)(i64)dnumf(st, "FontFace", 0));
        w8(&w, (u32)(i64)dnumf(st, "FontSize", 18));
        w_color(&w, dget(st, "ForegroundColor"), 0);
        id tab = dget(f->ext, "FontTable");
        id keys = tab ? MSG0(id, tab, "allKeys") : 0;
        u64 nk = keys ? MSG0(u64, keys, "count") : 0;
        if (nk) {
            size_t at = atom_open(&w, FCC('f', 't', 'a', 'b'));
            w16(&w, (u32)nk);
            for (u64 i = 0; i < nk; i++) {
                id k = MSG(id, keys, "objectAtIndex:", i);
                char nm[256];
                if (!CFStringGetCString(MSG(id, tab, "objectForKey:", k), nm, sizeof nm, UTF8)) nm[0] = 0;
                size_t nl = strlen(nm);
                w16(&w, (u32)MSG0(i64, k, "longLongValue"));
                w8(&w, (u32)nl);
                wbytes(&w, nm, nl);
            }
            atom_close(&w, at);
        }
    } else if (f->subtype == FCC('t', 'e', 'x', 't')) {
        w32(&w, (u32)(i64)dnumf(f->ext, "DisplayFlags", 0));
        w32(&w, (u32)(i64)dnumf(f->ext, "TextJustification", 0));
        w_color(&w, dget(f->ext, "BackgroundColor"), 1);
        w_box(&w, dget(f->ext, "DefaultTextBox"));
        w64(&w, 0);
        w16(&w, (u32)(i64)dnumf(st, "Font", 0));
        w16(&w, (u32)(i64)dnumf(st, "FontFace", 0));
        w8(&w, 0); w16(&w, 0);
        w_color(&w, dget(st, "ForegroundColor"), 1);
        char nm[256];
        id fn = dget(f->ext, "DefaultFontName");
        if (!fn || !CFStringGetCString(fn, nm, sizeof nm, UTF8)) nm[0] = 0;
        size_t nl = strlen(nm);
        w8(&w, (u32)nl);
        wbytes(&w, nm, nl);
    } else { free(w.p); return BR_INCOMPAT; }
    return wb_finish(&w, out);
}

/* ================================================================ timecode */
typedef struct { id ext; } tc_ctx_t;
static void tc_atom(void *c, u32 ty, const u8 *b, size_t len) {
    tc_ctx_t *x = c;
    if (ty != FCC('n', 'a', 'm', 'e') || len < 4) return;
    size_t sl = rd16(b);
    if (4 + sl > len) return;
    id d = mdict();
    dset(d, "TimeCode_SourceReferenceName_Value", CFStringCreateWithBytes(0, b + 4, (long)sl, UTF8, 0));
    dset(d, "TimeCode_SourceReferenceName_LangCode", cx_num_i(rd16(b + 2)));
    dset(x->ext, "TimeCode_SourceReferenceName", d);
}
static int tc_from(const u8 *d, size_t n, id flavor, void **out) {
    (void)flavor;
    u32 sz;
    if (!out) return BR_PARAM;
    int rc = check_desc(d, n, 34, &sz);
    if (rc) return rc;
    u32 ts = rd32(d + 24), fdur = rd32(d + 28);
    if (!ts) return BR_SERIAL;
    tc_ctx_t x = {mdict()};
    walk_atoms(d + 34, sz - 34, tc_atom, &x);
    return CMTimeCodeFormatDescriptionCreate(0, rd32(d + 4), CMTimeMake(fdur, (i32)ts), d[32], rd32(d + 20), x.ext, out);
}
int CMTimeCodeFormatDescriptionCreateFromBigEndianTimeCodeDescriptionData(void *a, const u8 *d, size_t n, id flavor, void **out) {
    (void)a;
    return tc_from(d, n, flavor, out);
}
int CMTimeCodeFormatDescriptionCreateFromBigEndianTimeCodeDescriptionBlockBuffer(void *a, void *bb, id flavor, void **out) {
    const u8 *p; size_t n;
    (void)a;
    int rc = bb_bytes(bb, &p, &n);
    return rc ? rc : tc_from(p, n, flavor, out);
}
int CMTimeCodeFormatDescriptionCopyAsBigEndianTimeCodeDescriptionBlockBuffer(void *a, void *desc, id flavor, void **out) {
    (void)a; (void)flavor;
    fd_t *f = fd_of(desc);
    if (!out || !f) return BR_PARAM;
    if (f->media != FCC('t', 'm', 'c', 'd')) return BR_FORMAT;
    wb_t w = {0};
    head(&w, f->subtype, 0xFFFF);
    w32(&w, 0);
    w32(&w, f->tc_flags);
    w32(&w, (u32)f->tc_dur.timescale);
    w32(&w, (u32)f->tc_dur.value);
    w8(&w, f->tc_quanta);
    w8(&w, 0);
    id nm = dget(f->ext, "TimeCode_SourceReferenceName");
    id v = dget(nm, "TimeCode_SourceReferenceName_Value");
    char s[256];
    if (v && CFStringGetCString(v, s, sizeof s, UTF8)) {
        size_t at = atom_open(&w, FCC('n', 'a', 'm', 'e'));
        size_t sl = strlen(s);
        w16(&w, (u32)sl);
        w16(&w, (u32)(i64)dnumf(nm, "TimeCode_SourceReferenceName_LangCode", 0));
        wbytes(&w, s, sl);
        atom_close(&w, at);
    }
    return wb_finish(&w, out);
}

/* ================================================================ closed caption */
typedef struct { id atoms; } cc_ctx_t;
static void cc_atom(void *c, u32 ty, const u8 *b, size_t len) { atoms_add(((cc_ctx_t *)c)->atoms, ty, b, len); }
static int cc_from(const u8 *d, size_t n, id flavor, void **out) {
    (void)flavor;
    u32 sz;
    if (!out) return BR_PARAM;
    int rc = check_desc(d, n, 16, &sz);
    if (rc) return rc;
    id ext = mdict();
    cc_ctx_t x = {mdict()};
    walk_atoms(d + 16, sz - 16, cc_atom, &x);
    if (MSG0(u64, x.atoms, "count")) dset(ext, "SampleDescriptionExtensionAtoms", x.atoms);
    return CMFormatDescriptionCreate(0, FCC('c', 'l', 'c', 'p'), rd32(d + 4), ext, out);
}
int CMClosedCaptionFormatDescriptionCreateFromBigEndianClosedCaptionDescriptionData(void *a, const u8 *d, size_t n, id flavor, void **out) {
    (void)a;
    return cc_from(d, n, flavor, out);
}
int CMClosedCaptionFormatDescriptionCreateFromBigEndianClosedCaptionDescriptionBlockBuffer(void *a, void *bb, id flavor, void **out) {
    const u8 *p; size_t n;
    (void)a;
    int rc = bb_bytes(bb, &p, &n);
    return rc ? rc : cc_from(p, n, flavor, out);
}
int CMClosedCaptionFormatDescriptionCopyAsBigEndianClosedCaptionDescriptionBlockBuffer(void *a, void *desc, id flavor, void **out) {
    (void)a; (void)flavor;
    fd_t *f = fd_of(desc);
    if (!out || !f) return BR_PARAM;
    if (f->media != FCC('c', 'l', 'c', 'p')) return BR_FORMAT;
    wb_t w = {0};
    head(&w, f->subtype, 0xFFFF);
    emit_atoms(&w, dget(f->ext, "SampleDescriptionExtensionAtoms"), 0, 0);
    return wb_finish(&w, out);
}

/* ================================================================ metadados ('mebx') */
/* tipos "well-known" do QuickTime (namespace 0 do 'dtyp') e os UTIs do CMMetadata */
static const struct { u32 code; const char *uti; } k_wk[] = {
    {0, "com.apple.metadata.datatype.raw-data"}, {1, "com.apple.metadata.datatype.UTF-8"},
    {2, "com.apple.metadata.datatype.UTF-16"}, {13, "com.apple.metadata.datatype.JPEG"},
    {14, "com.apple.metadata.datatype.PNG"}, {27, "com.apple.metadata.datatype.BMP"},
    {21, "com.apple.metadata.datatype.int8"}, {22, "com.apple.metadata.datatype.uint8"},
    {23, "com.apple.metadata.datatype.float32"}, {24, "com.apple.metadata.datatype.float64"},
    {65, "com.apple.metadata.datatype.int8"}, {66, "com.apple.metadata.datatype.int16"},
    {67, "com.apple.metadata.datatype.int32"}, {74, "com.apple.metadata.datatype.int64"},
    {75, "com.apple.metadata.datatype.uint8"}, {76, "com.apple.metadata.datatype.uint16"},
    {77, "com.apple.metadata.datatype.uint32"}, {78, "com.apple.metadata.datatype.uint64"},
    {70, "com.apple.metadata.datatype.point-float32"}, {71, "com.apple.metadata.datatype.dimensions-float32"},
    {72, "com.apple.metadata.datatype.rectangle-float32"}, {79, "com.apple.metadata.affine-transform-float64"}};
typedef struct { id specs, table; } meta_ctx_t;
typedef struct { u32 ns; const u8 *key; size_t key_n; u32 dns; const u8 *dt; size_t dt_n; } meta_ent_t;
static void meta_inner(void *c, u32 ty, const u8 *b, size_t len) {
    meta_ent_t *e = c;
    if (ty == FCC('k', 'e', 'y', 'd') && len >= 4) { e->ns = rd32(b); e->key = b + 4; e->key_n = len - 4; }
    else if (ty == FCC('d', 't', 'y', 'p') && len >= 4) { e->dns = rd32(b); e->dt = b + 4; e->dt_n = len - 4; }
}
static void meta_entry(void *c, u32 local, const u8 *b, size_t len) {
    meta_ctx_t *x = c;
    meta_ent_t e = {0, 0, 0, 0, 0, 0};
    walk_atoms(b, len, meta_inner, &e);
    if (!e.key) return;
    id k = mdict();
    dset(k, "MetadataKeyLocalID", cx_num_i(local));
    dset(k, "MetadataKeyNamespace", cx_num_i(e.ns));
    dset(k, "MetadataKeyValue", data_of(e.key, e.key_n));
    dset(k, "MetadataKeyDataTypeNameSpace", cx_num_i(e.dns));
    if (e.dt) dset(k, "MetadataKeyDataType", data_of(e.dt, e.dt_n));
    /* identificador e UTI para o CMMetadataFormatDescriptionGetIdentifiers */
    id keyobj = data_of(e.key, e.key_n);
    id ident = 0;
    if (!CMMetadataCreateIdentifierForKeyAndKeySpace(0, keyobj, fcc_str(e.ns), &ident) && ident) dset(k, "MetadataIdentifier", ident);
    const char *uti = 0;
    if (e.dt && e.dns == 0 && e.dt_n >= 4) {
        for (size_t i = 0; i < sizeof k_wk / sizeof k_wk[0]; i++) if (k_wk[i].code == rd32(e.dt)) uti = k_wk[i].uti;
        if (uti) dset(k, "MetadataDataType", cx_str(uti));
    } else if (e.dt && e.dns == 1) dset(k, "MetadataDataType", CFStringCreateWithBytes(0, e.dt, (long)e.dt_n, UTF8, 0));
    MSG(void, x->specs, "addObject:", k);
    dsetk(x->table, cx_num_i(local), k);
}
static void meta_top(void *c, u32 ty, const u8 *b, size_t len) {
    if (ty == FCC('k', 'e', 'y', 's')) walk_atoms(b, len, meta_entry, c);
}
static int meta_from(const u8 *d, size_t n, id flavor, void **out) {
    (void)flavor;
    u32 sz;
    if (!out) return BR_PARAM;
    int rc = check_desc(d, n, 16, &sz);
    if (rc) return rc;
    if (rd32(d + 4) != FCC('m', 'e', 'b', 'x')) return BR_INCOMPAT;
    meta_ctx_t x = {marr(), mdict()};
    walk_atoms(d + 16, sz - 16, meta_top, &x);
    fd_t *f = cx_cm_fd_new(FCC('m', 'e', 't', 'a'), FCC('m', 'e', 'b', 'x'));
    if (!f) return BR_ALLOC;
    f->specs = objc_retain(x.specs);
    if (f->ext) dset(f->ext, "MetadataKeyTable", x.table);
    *out = f;
    return 0;
}
int CMMetadataFormatDescriptionCreateFromBigEndianMetadataDescriptionData(void *a, const u8 *d, size_t n, id flavor, void **out) {
    (void)a;
    return meta_from(d, n, flavor, out);
}
int CMMetadataFormatDescriptionCreateFromBigEndianMetadataDescriptionBlockBuffer(void *a, void *bb, id flavor, void **out) {
    const u8 *p; size_t n;
    (void)a;
    int rc = bb_bytes(bb, &p, &n);
    return rc ? rc : meta_from(p, n, flavor, out);
}
/* cada especificação vira uma entrada de 'keys'; sem MetadataKeyLocalID, o id local é a posição + 1 */
int CMMetadataFormatDescriptionCopyAsBigEndianMetadataDescriptionBlockBuffer(void *a, void *desc, id flavor, void **out) {
    (void)a; (void)flavor;
    fd_t *f = fd_of(desc);
    if (!out || !f) return BR_PARAM;
    if (f->media != FCC('m', 'e', 't', 'a')) return BR_FORMAT;
    wb_t w = {0};
    head(&w, FCC('m', 'e', 'b', 'x'), 0xFFFF);
    u64 n = f->specs ? MSG0(u64, f->specs, "count") : 0;
    size_t keys = atom_open(&w, FCC('k', 'e', 'y', 's'));
    for (u64 i = 0; i < n; i++) {
        id s = MSG(id, f->specs, "objectAtIndex:", i);
        if (!s || cx_is_str(s)) continue;
        i64 local = (i64)i + 1, ns = 0, dns = 1;
        dnum(s, "MetadataKeyLocalID", &local);
        id val = dget(s, "MetadataKeyValue"), dt = dget(s, "MetadataKeyDataType");
        id ident = dget(s, "MetadataIdentifier");
        id ksdata = 0;
        if (!dnum(s, "MetadataKeyNamespace", &ns) && ident) {
            id ks = 0;
            if (!CMMetadataCreateKeySpaceFromIdentifier(0, ident, &ks)) ns = str_fcc(ks);
        }
        if (!val && ident && CMMetadataCreateKeyFromIdentifierAsCFData(0, ident, &ksdata)) ksdata = 0;
        if (!val) val = ksdata;
        if (!val || !MSG(BOOL, val, "respondsToSelector:", (SEL)sel_registerName("bytes"))) continue;
        size_t ent = atom_open(&w, (u32)local);
        size_t at = atom_open(&w, FCC('k', 'e', 'y', 'd'));
        w32(&w, (u32)ns);
        wbytes(&w, CFDataGetBytePtr(val), (size_t)CFDataGetLength(val));
        atom_close(&w, at);
        at = atom_open(&w, FCC('d', 't', 'y', 'p'));
        if (dt && MSG(BOOL, dt, "respondsToSelector:", (SEL)sel_registerName("bytes"))) {
            dnum(s, "MetadataKeyDataTypeNameSpace", &dns);
            w32(&w, (u32)dns);
            wbytes(&w, CFDataGetBytePtr(dt), (size_t)CFDataGetLength(dt));
        } else {
            id uti = dget(s, "MetadataDataType");
            char u[256];
            if (!uti || !CFStringGetCString(uti, u, sizeof u, UTF8)) {
                static const char raw[] = "com.apple.metadata.datatype.raw-data";
                memcpy(u, raw, sizeof raw);
            }
            w32(&w, 1);
            wbytes(&w, u, strlen(u));
        }
        atom_close(&w, at);
        atom_close(&w, ent);
    }
    atom_close(&w, keys);
    return wb_finish(&w, out);
}
