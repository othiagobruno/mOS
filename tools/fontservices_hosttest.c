/*
 * Teste de host do FontServices do mOS (userland/libsystem/fontservices.c): faces de um sfnt e de uma coleção 'ttcf'
 * montada aqui com duas fontes do repositório, nome PostScript, tabelas iguais às da fonte original no sfnt de uma
 * face só, e recusa de arquivo truncado ou com deslocamento fora do buffer.
 *   cc -w -O1 -fno-builtin -DMOS_HOST_TEST -I userland/libsystem -I userland/libsystem/kshim -I kernel/include \
 *      tools/fontservices_hosttest.c -o /tmp/fp_host && /tmp/fp_host <raiz do repositório>
 */
#include "../userland/libsystem/fontservices.c"

int printf(const char *f, ...);
/* fopen/fread/fclose já vêm de foundation.h (FILE_) */
int fseek(FILE_ *f, long o, int w);
long ftell(FILE_ *f);

/* ------------------------------------------------------------------ shims do runtime e do CF */
typedef struct { cx_class_t *isa; u8 *b; long n; } hdata_t;
typedef struct { cx_class_t *isa; u16 *ch; long n; } hstr_t;
typedef struct { cx_class_t *isa; id *v; long n; } harr_t;
static cx_class_t data_c, str_c, arr_c;
static u32 isz; static cx_class_t *icls;
cx_class_t *cx_define_class(cx_class_t *cls, cx_class_t *meta, const char *name, cx_class_t *super, u32 extra) {
    (void)meta; (void)name; (void)super; icls = cls; isz = extra + 8; return cls;
}
void cx_add_method(cx_class_t *cls, const char *sel, void *imp) { (void)cls; (void)sel; (void)imp; }
cx_class_t *cx_class_named(const char *name) { (void)name; static cx_class_t ns; return &ns; }
id cx_alloc_instance(cx_class_t *cls) { if (cls != icls) return 0; id o = calloc(1, isz); o->isa = cls; return o; }
BOOL cx_is_subclass(cx_class_t *cls, cx_class_t *of) { return cls == of; }
cx_class_t *object_getClass(id o) { return o ? o->isa : 0; }
static int vivos;
id objc_retain(id o) { return o; }
void objc_release(id o) { (void)o; }
id object_dispose(id o) { free(o); return 0; }
const char kCFTypeArrayCallBacks[1];
id CFDataCreate(void *a, const u8 *b, long n) {
    (void)a;
    hdata_t *d = calloc(1, sizeof *d); d->isa = &data_c; d->b = malloc((size_t)n + 1); memcpy(d->b, b, (size_t)n); d->n = n;
    vivos++;
    return (id)d;
}
const u8 *CFDataGetBytePtr(id d) { return ((hdata_t *)d)->b; }
long CFDataGetLength(id d) { return ((hdata_t *)d)->n; }
id CFStringCreateWithCharacters(void *a, const u16 *ch, long n) {
    (void)a;
    hstr_t *s = calloc(1, sizeof *s); s->isa = &str_c; s->ch = malloc((size_t)n * 2 + 2); memcpy(s->ch, ch, (size_t)n * 2); s->n = n;
    return (id)s;
}
id CFArrayCreate(void *a, const id *v, long n, const void *cb) {
    (void)a; (void)cb;
    harr_t *r = calloc(1, sizeof *r); r->isa = &arr_c; r->v = malloc((size_t)(n ? n : 1) * sizeof(id));
    memcpy(r->v, v, (size_t)n * sizeof(id)); r->n = n;
    return (id)r;
}

/* ------------------------------------------------------------------ apoio */
static int ok, falhas;
static void confere(const char *nome, int c) { if (c) ok++; else { falhas++; printf("FALHA %s\n", nome); } }
static u8 *ler(const char *raiz, const char *rel, long *n) {
    char p[1024];
    snprintf(p, sizeof p, "%s/%s", raiz, rel);
    FILE_ *f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0);
    u8 *b = malloc((size_t)*n);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) { fclose(f); free(b); return 0; }
    fclose(f);
    return b;
}
static int nome_eh(id s, const char *esp) {
    hstr_t *h = (hstr_t *)s;
    if (!h || h->n != (long)strlen(esp)) return 0;
    for (long i = 0; i < h->n; i++) if (h->ch[i] != (u8)esp[i]) return 0;
    return 1;
}
/* cada tabela do sfnt de uma face é byte a byte a da fonte original, achada pela tag */
static int tabelas_iguais(const u8 *orig, long on, id sfnt) {
    const u8 *b = CFDataGetBytePtr(sfnt);
    long n = CFDataGetLength(sfnt);
    u32 nt = rd16(b + 4);
    if (nt != rd16(orig + 4)) return 0;
    for (u32 i = 0; i < nt; i++) {
        const u8 *e = b + 12 + i * 16;
        u32 off = rd32(e + 8), len = rd32(e + 12);
        if ((long)off + len > n || off % 4) return 0;
        int achou = 0;
        for (u32 k = 0; k < nt; k++) {
            const u8 *f = orig + 12 + k * 16;
            if (rd32(f) != rd32(e)) continue;
            achou = rd32(f + 12) == len && (long)rd32(f + 8) + len <= on && !memcmp(orig + rd32(f + 8), b + off, len);
        }
        if (!achou) return 0;
    }
    return 1;
}
/* coleção 'ttcf' com as duas fontes, cada diretório com os deslocamentos absolutos do arquivo novo */
static u8 *monta_ttc(const u8 *a, long an, const u8 *b, long bn, long *on) {
    long cap = 12 + 8 + an + bn + 4096;
    u8 *o = calloc(1, (size_t)cap);
    memcpy(o, "ttcf", 4); wr32(o + 4, 0x00010000u); wr32(o + 8, 2);
    long pos = 20;
    const u8 *src[2] = {a, b};
    long dirpos[2];
    for (int f = 0; f < 2; f++) { u32 nt = rd16(src[f] + 4); dirpos[f] = pos; wr32(o + 12 + f * 4, (u32)pos); pos += 12 + nt * 16; }
    for (int f = 0; f < 2; f++) {
        const u8 *s = src[f];
        u32 nt = rd16(s + 4);
        memcpy(o + dirpos[f], s, 12);
        for (u32 i = 0; i < nt; i++) {
            const u8 *e = s + 12 + i * 16;
            u8 *d = o + dirpos[f] + 12 + i * 16;
            u32 off = rd32(e + 8), len = rd32(e + 12);
            memcpy(d, e, 8); wr32(d + 8, (u32)pos); wr32(d + 12, len);
            memcpy(o + pos, s + off, len);
            pos += (len + 3) & ~3u;
        }
    }
    *on = pos;
    return o;
}

int main(int argc, char **argv) {
    const char *raiz = argc > 1 ? argv[1] : ".";
    long rn = 0, bn = 0, jn = 0;
    u8 *reg = ler(raiz, "assets/fonts/Inter-Regular.ttf", &rn);
    u8 *bold = ler(raiz, "assets/fonts/Inter-Bold.ttf", &bn);
    u8 *jp = ler(raiz, "root/mOS/Sistema/Biblioteca/Fontes/NotoSansJP-Regular.otf", &jn);
    if (!reg || !bold || !jp) { printf("fontservices: fontes do repositório não encontradas em %s\n", raiz); return 1; }

    harr_t *r = (harr_t *)FPFontCreateFontsFromData(CFDataCreate(0, reg, rn));
    confere("ttf: 1 face", r && r->n == 1);
    if (r && r->n == 1) {
        confere("ttf: nome PostScript", nome_eh(FPFontCopyPostScriptName(r->v[0]), "Inter-Regular"));
        confere("ttf: tabelas iguais", tabelas_iguais(reg, rn, FPFontCopySFNTData(r->v[0])));
    }
    r = (harr_t *)FPFontCreateMemorySafeFontsFromData(CFDataCreate(0, jp, jn));
    confere("otf (CFF): 1 face", r && r->n == 1);
    if (r && r->n == 1) {
        confere("otf: versão OTTO", rd32(CFDataGetBytePtr(FPFontCopySFNTData(r->v[0]))) == 0x4F54544Fu);
        confere("otf: nome PostScript", nome_eh(FPFontCopyPostScriptName(r->v[0]), "NotoSansJP-Regular"));
        confere("otf: tabelas iguais", tabelas_iguais(jp, jn, FPFontCopySFNTData(r->v[0])));
    }
    long tn = 0;
    u8 *ttc = monta_ttc(reg, rn, bold, bn, &tn);
    r = (harr_t *)FPFontCreateFontsFromData(CFDataCreate(0, ttc, tn));
    confere("ttc: 2 faces", r && r->n == 2);
    if (r && r->n == 2) {
        confere("ttc: face 0", nome_eh(FPFontCopyPostScriptName(r->v[0]), "Inter-Regular"));
        confere("ttc: face 1", nome_eh(FPFontCopyPostScriptName(r->v[1]), "Inter-Bold"));
        confere("ttc: face 0 separada", tabelas_iguais(reg, rn, FPFontCopySFNTData(r->v[0])));
        confere("ttc: face 1 separada", tabelas_iguais(bold, bn, FPFontCopySFNTData(r->v[1])));
        /* a face separada é um sfnt válido por si: lida de novo, dá uma face com o mesmo nome */
        harr_t *s = (harr_t *)FPFontCreateFontsFromData(FPFontCopySFNTData(r->v[1]));
        confere("ttc: face separada relida", s && s->n == 1 && nome_eh(FPFontCopyPostScriptName(s->v[0]), "Inter-Bold"));
    }
    r = (harr_t *)FPFontCreateFontsFromData(CFDataCreate(0, reg, rn / 2));
    confere("truncada: nenhuma face", r && r->n == 0);
    u8 *mau = malloc((size_t)rn);
    memcpy(mau, reg, (size_t)rn);
    wr32(mau + 12 + 8, (u32)rn + 100);                     /* 1ª tabela começa depois do fim */
    r = (harr_t *)FPFontCreateFontsFromData(CFDataCreate(0, mau, rn));
    confere("deslocamento fora: nenhuma face", r && r->n == 0);
    r = (harr_t *)FPFontCreateFontsFromData(CFDataCreate(0, (const u8 *)"wOFF\0\1\0\0abcdefgh", 16));
    confere("woff: nenhuma face", r && r->n == 0);
    confere("sem dados", ((harr_t *)FPFontCreateFontsFromData(0))->n == 0);
    confere("FPFont inválido", !FPFontCopyPostScriptName((void *)&data_c) && !FPFontCopySFNTData(0));
    (void)vivos;
    printf("fontservices: %d ok, %d falha(s)\n", ok, falhas);
    return falhas != 0;
}
