/*
 * mOS libSystem — FontServices.framework (privado): o leitor de fontes "memory safe" que o WebKit usa para fontes
 * baixadas (FPFontCreateFontsFromData, FPFontCreateMemorySafeFontsFromData, FPFontCopyPostScriptName,
 * FPFontCopySFNTData).
 *
 * Aceita sfnt TrueType (0x00010000 e 'true'), CFF ('OTTO') e coleções ('ttcf'). Cada face vira um FPFont com o seu
 * próprio sfnt: numa coleção o diretório de tabelas é refeito com os deslocamentos novos, então FPFontCopySFNTData
 * devolve um arquivo de uma face só, que o CTFontManagerCreateFontDescriptorFromData e o CGFont leem.
 * Toda tabela é conferida contra o tamanho do buffer antes de ser copiada: fonte truncada, deslocamento fora do
 * arquivo ou diretório com mais tabelas do que cabem dá array vazio, nunca leitura fora do buffer. As duas
 * funções de criação fazem a mesma verificação (não há um leitor "inseguro" separado). WOFF/WOFF2 não são
 * descompactados aqui: o array sai vazio.
 * Teste de host: tools/fontservices_hosttest.c.
 */
#include "foundation.h"
#include "libc.h"

void *calloc(size_t n, size_t s);
void *malloc(size_t n);
void free(void *p);
id objc_retain(id o);
void objc_release(id o);
id object_dispose(id o);
id CFDataCreate(void *alloc, const u8 *b, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
id CFStringCreateWithCharacters(void *alloc, const u16 *ch, long n);
id CFArrayCreate(void *alloc, const id *vals, long n, const void *cb);
extern const char kCFTypeArrayCallBacks[];

#define FP_FONT_TYPEID 0x4D3
#define FP_MAX_FACES 64
#define FP_MAX_TABLES 128

typedef struct { cx_class_t *isa; id sfnt; id psname; } fp_font_t;
cx_class_t FPFontMOS_c __asm__("OBJC_CLASS_$_FPFontMOS"), FPFontMOS_m __asm__("OBJC_METACLASS_$_FPFontMOS");
static int fp_ready;
static u64 fp_tid(id s, SEL c) { (void)s; (void)c; return FP_FONT_TYPEID; }
static void fp_dealloc(id self, SEL c) {
    (void)c;
    fp_font_t *f = (fp_font_t *)self;
    objc_release(f->sfnt); objc_release(f->psname);
    object_dispose(self);
}
static int fp_init(void) {
    if (fp_ready) return 1;
    cx_class_t *ns = cx_class_named("NSObject");
    if (!ns) return 0;
    cx_define_class(&FPFontMOS_c, &FPFontMOS_m, "FPFontMOS", ns, (u32)(sizeof(fp_font_t) - sizeof(void *)));
    cx_add_method(&FPFontMOS_c, "_cfTypeID", (void *)fp_tid);
    cx_add_method(&FPFontMOS_c, "dealloc", (void *)fp_dealloc);
    fp_ready = 1;
    return 1;
}
static fp_font_t *fp_of(const void *p) { return p && fp_ready && cx_is_subclass(object_getClass((id)p), &FPFontMOS_c) ? (fp_font_t *)p : 0; }
u64 FPFontGetTypeID(void) { return FP_FONT_TYPEID; }

static u32 rd32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static u32 rd16(const u8 *p) { return (u32)p[0] << 8 | p[1]; }
static void wr32(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }
static void wr16(u8 *p, u32 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static int sfnt_version_ok(u32 v) { return v == 0x00010000u || v == 0x74727565u || v == 0x4F54544Fu; }   /* 'true' 'OTTO' */

/* confere o diretório de uma face em [dir] e devolve o número de tabelas, ou 0 */
static u32 face_check(const u8 *b, u64 n, u64 dir) {
    if (dir > n || n - dir < 12 || !sfnt_version_ok(rd32(b + dir))) return 0;
    u32 nt = rd16(b + dir + 4);
    if (!nt || nt > FP_MAX_TABLES || n - dir - 12 < (u64)nt * 16) return 0;
    for (u32 i = 0; i < nt; i++) {
        const u8 *e = b + dir + 12 + i * 16;
        u64 off = rd32(e + 8), len = rd32(e + 12);
        if (off > n || len > n - off) return 0;
    }
    return nt;
}

/* nameID 6 (PostScript): Windows Unicode (3,1 ou 3,10) em UTF-16BE, senão Macintosh Roman (1,0) */
static id face_psname(const u8 *b, u64 n, u64 dir, u32 nt) {
    for (u32 i = 0; i < nt; i++) {
        const u8 *e = b + dir + 12 + i * 16;
        if (rd32(e) != 0x6E616D65u) continue;               /* 'name' */
        u64 off = rd32(e + 8), len = rd32(e + 12);
        const u8 *t = b + off;
        if (len < 6) return 0;
        u32 cnt = rd16(t + 2), so = rd16(t + 4);
        if (6 + (u64)cnt * 12 > len || so > len) return 0;
        int best = -1, bestpri = 0;
        for (u32 k = 0; k < cnt; k++) {
            const u8 *r = t + 6 + k * 12;
            u32 pid = rd16(r), eid = rd16(r + 2), nid = rd16(r + 6);
            if (nid != 6) continue;
            int pri = pid == 3 && (eid == 1 || eid == 10) ? 3 : pid == 0 ? 2 : pid == 1 && eid == 0 ? 1 : 0;
            if (pri > bestpri) { bestpri = pri; best = (int)k; }
        }
        if (best < 0) return 0;
        const u8 *r = t + 6 + best * 12;
        u64 sl = rd16(r + 8), sof = rd16(r + 10);
        if (so + sof > len || sl > len - so - sof) return 0;
        const u8 *s = t + so + sof;
        u16 ch[128];
        long m = 0;
        if (bestpri >= 2) for (u64 k = 0; k + 1 < sl && m < 127; k += 2) ch[m++] = (u16)rd16(s + k);
        else for (u64 k = 0; k < sl && m < 127; k++) ch[m++] = s[k] < 0x80 ? s[k] : '?';
        return m ? CFStringCreateWithCharacters(0, ch, m) : 0;
    }
    return 0;
}

/* sfnt de uma face só: diretório refeito, tabelas alinhadas em 4, deslocamentos novos */
static id face_sfnt(const u8 *b, u64 dir, u32 nt) {
    u64 total = 12 + (u64)nt * 16;
    for (u32 i = 0; i < nt; i++) total += ((u64)rd32(b + dir + 12 + i * 16 + 12) + 3) & ~3ull;
    if (total > 0x7FFFFFFFull) return 0;
    u8 *o = calloc(1, (size_t)total);
    if (!o) return 0;
    memcpy(o, b + dir, 12);
    u32 es = 1, lg = 0;
    while (es * 2 <= nt) { es *= 2; lg++; }
    wr16(o + 4, nt); wr16(o + 6, es * 16); wr16(o + 8, lg); wr16(o + 10, nt * 16 - es * 16);
    u64 pos = 12 + (u64)nt * 16;
    for (u32 i = 0; i < nt; i++) {
        const u8 *e = b + dir + 12 + i * 16;
        u8 *d = o + 12 + i * 16;
        u32 off = rd32(e + 8), len = rd32(e + 12);
        memcpy(d, e, 8);                                    /* tag e checksum */
        wr32(d + 8, (u32)pos); wr32(d + 12, len);
        memcpy(o + pos, b + off, len);
        pos += ((u64)len + 3) & ~3ull;
    }
    id data = CFDataCreate(0, o, (long)total);
    free(o);
    return data;
}

static id fonts_from(id data) {
    id faces[FP_MAX_FACES];
    long nf = 0;
    const u8 *b = data ? CFDataGetBytePtr(data) : 0;
    long sl = data ? CFDataGetLength(data) : 0;
    u64 n = sl > 0 ? (u64)sl : 0;
    u64 dirs[FP_MAX_FACES];
    long nd = 0;
    if (b && n >= 12 && fp_init()) {
        if (rd32(b) == 0x74746366u) {                       /* 'ttcf' */
            u32 c = n >= 16 ? rd32(b + 8) : 0;
            if (c <= FP_MAX_FACES && n >= 12 + (u64)c * 4)
                for (u32 i = 0; i < c; i++) dirs[nd++] = rd32(b + 12 + i * 4);
        } else dirs[nd++] = 0;
    }
    for (long i = 0; i < nd; i++) {
        u32 nt = face_check(b, n, dirs[i]);
        if (!nt) {                                          /* uma face ruim invalida o arquivo inteiro */
            for (long k = 0; k < nf; k++) objc_release(faces[k]);
            nf = 0;
            break;
        }
        fp_font_t *f = (fp_font_t *)cx_alloc_instance(&FPFontMOS_c);
        if (!f) break;
        f->sfnt = face_sfnt(b, dirs[i], nt);
        f->psname = face_psname(b, n, dirs[i], nt);
        if (!f->sfnt) { objc_release((id)f); continue; }
        faces[nf++] = (id)f;
    }
    id arr = CFArrayCreate(0, faces, nf, kCFTypeArrayCallBacks);
    for (long i = 0; i < nf; i++) objc_release(faces[i]);
    return arr;
}
id FPFontCreateFontsFromData(id data) { return fonts_from(data); }
id FPFontCreateMemorySafeFontsFromData(id data) { return fonts_from(data); }
id FPFontCopyPostScriptName(void *font) { fp_font_t *f = fp_of(font); return f && f->psname ? objc_retain(f->psname) : 0; }
id FPFontCopySFNTData(void *font) { fp_font_t *f = fp_of(font); return f && f->sfnt ? objc_retain(f->sfnt) : 0; }
