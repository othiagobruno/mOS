/*
 * Teste de host do DataDetectorsCore do mOS (userland/libsystem/datadetectors.c): links, e-mails e telefones achados
 * num texto, as faixas em UTF-16, a categoria e o tipo, e o mapeamento para os fragmentos da consulta.
 * O runtime ObjC e o CF entram por shims mínimos aqui embaixo (só o que o arquivo usa).
 *   cc -w -O1 -fno-builtin -DMOS_HOST_TEST -I userland/libsystem -I userland/libsystem/kshim -I kernel/include \
 *      tools/datadetectors_hosttest.c -o /tmp/dd_host && /tmp/dd_host
 */
#include "../userland/libsystem/datadetectors.c"

int printf(const char *f, ...);
void *malloc(size_t n);

/* ------------------------------------------------------------------ shims do runtime e do CF */
typedef struct { cx_class_t *isa; u16 *ch; long n; } hstr_t;
typedef struct { cx_class_t *isa; id *v; long n; } harr_t;
static cx_class_t str_c, arr_c;
static u32 sizes[8]; static cx_class_t *classes[8]; static int ncls;
cx_class_t *cx_define_class(cx_class_t *cls, cx_class_t *meta, const char *name, cx_class_t *super, u32 extra) {
    (void)meta; (void)name; (void)super;
    classes[ncls] = cls; sizes[ncls++] = extra + 8;
    return cls;
}
void cx_add_method(cx_class_t *cls, const char *sel, void *imp) { (void)cls; (void)sel; (void)imp; }
cx_class_t *cx_class_named(const char *name) { (void)name; static cx_class_t ns; return &ns; }
id cx_alloc_instance(cx_class_t *cls) {
    for (int i = 0; i < ncls; i++) if (classes[i] == cls) { id o = calloc(1, sizes[i]); o->isa = cls; return o; }
    return 0;
}
BOOL cx_is_subclass(cx_class_t *cls, cx_class_t *of) { return cls == of; }
cx_class_t *object_getClass(id o) { return o ? o->isa : 0; }
id objc_retain(id o) { return o; }
void objc_release(id o) { (void)o; }
id object_dispose(id o) { free(o); return 0; }
id cx_str(const char *s) { (void)s; return 0; }
const char kCFTypeArrayCallBacks[1];
long CFStringGetLength(id s) { return s && s->isa == &str_c ? ((hstr_t *)s)->n : 0; }
void CFStringGetCharacters(id s, dd_range_t r, u16 *out) { memcpy(out, ((hstr_t *)s)->ch + r.location, (size_t)r.length * 2); }
id CFStringCreateWithCharacters(void *a, const u16 *ch, long n) {
    (void)a;
    hstr_t *s = calloc(1, sizeof *s);
    s->isa = &str_c; s->ch = malloc((size_t)n * 2 + 2); memcpy(s->ch, ch, (size_t)n * 2); s->n = n;
    return (id)s;
}
id CFArrayCreate(void *a, const id *v, long n, const void *cb) {
    (void)a; (void)cb;
    harr_t *r = calloc(1, sizeof *r);
    r->isa = &arr_c; r->v = malloc((size_t)(n ? n : 1) * sizeof(id)); memcpy(r->v, v, (size_t)n * sizeof(id)); r->n = n;
    return (id)r;
}
static id mkstr(const char *u8) {      /* ASCII e Latin-1 em UTF-8 de 2 bytes bastam para o teste */
    u16 b[512]; long n = 0;
    for (const unsigned char *p = (const unsigned char *)u8; *p && n < 511;) {
        if (*p < 0x80) b[n++] = *p++;
        else if ((*p & 0xE0) == 0xC0) { b[n++] = (u16)((p[0] & 0x1F) << 6 | (p[1] & 0x3F)); p += 2; }
        else { b[n++] = (u16)((p[0] & 0x0F) << 12 | (p[1] & 0x3F) << 6 | (p[2] & 0x3F)); p += 3; }
    }
    return CFStringCreateWithCharacters(0, b, n);
}
static void tostr(id s, char *o) { hstr_t *h = (hstr_t *)s; long i; for (i = 0; i < h->n && i < 200; i++) o[i] = h->ch[i] < 0x80 ? (char)h->ch[i] : '?'; o[i] = 0; }

/* ------------------------------------------------------------------ casos */
static int ok, falhas;
static void confere(const char *nome, int cond) { if (cond) ok++; else { falhas++; printf("FALHA %s\n", nome); } }

typedef struct { const char *val; int cat; const char *type; } esp_t;
static void caso(const char *nome, const char *texto, const esp_t *esp, int n) {
    void *sc = DDScannerCreate(0, 0, 0);
    id s = mkstr(texto);
    confere(nome, DDScannerScanQuery(sc, DDScanQueryCreateFromString(0, s, (dd_range_t){0, CFStringGetLength(s)})));
    harr_t *r = (harr_t *)DDScannerCopyResultsWithOptions(sc, 0);
    int bate = r && r->n == n;
    for (int i = 0; bate && i < n; i++) {
        char v[256];
        dd_range_t g = DDResultGetRange(r->v[i]);
        tostr(DDResultGetValue(r->v[i]), v);
        bate = !strcmp(v, esp[i].val) && DDResultGetCategory(r->v[i]) == esp[i].cat &&
               !strcmp(((dd_result_t *)r->v[i])->type, esp[i].type) && g.length == (long)strlen(esp[i].val);
        if (!bate) printf("  %s: [%d] '%s' cat %ld\n", nome, i, v, DDResultGetCategory(r->v[i]));
    }
    if (r && r->n != n) {
        printf("  %s: %ld resultados (esperava %d)\n", nome, r->n, n);
        for (long i = 0; i < r->n; i++) { char v[256]; tostr(DDResultGetValue(r->v[i]), v); printf("    '%s'\n", v); }
    }
    confere(nome, bate);
}

int main(void) {
    caso("url simples", "veja https://example.com/a?b=1 agora", (esp_t[]){{"https://example.com/a?b=1", 1, "HttpURL"}}, 1);
    caso("pontuação final", "Site: http://mos.dev/x.", (esp_t[]){{"http://mos.dev/x", 1, "HttpURL"}}, 1);
    caso("parêntese sem par", "(ver www.exemplo.com.br/pagina)", (esp_t[]){{"www.exemplo.com.br/pagina", 1, "HttpURL"}}, 1);
    caso("parêntese com par", "https://en.wikipedia.org/wiki/C_(linguagem)", (esp_t[]){{"https://en.wikipedia.org/wiki/C_(linguagem)", 1, "HttpURL"}}, 1);
    caso("www sem ponto não", "o www sozinho", (esp_t[]){{0}}, 0);
    caso("e-mail", "escreva para fulano.de-tal@mail.exemplo.org, obrigado", (esp_t[]){{"fulano.de-tal@mail.exemplo.org", 1, "MailtoURL"}}, 1);
    caso("e-mail sem tld", "user@localhost", (esp_t[]){{0}}, 0);
    caso("mailto", "mailto:a@b.co", (esp_t[]){{"mailto:a@b.co", 1, "MailtoURL"}}, 1);
    caso("telefone br", "Ligue (11) 98765-4321 hoje", (esp_t[]){{"(11) 98765-4321", 2, "PhoneNumber"}}, 1);
    caso("telefone internacional", "tel +1 415 555 0123.", (esp_t[]){{"+1 415 555 0123", 2, "PhoneNumber"}}, 1);
    caso("data não é telefone", "em 12.03.2024 e 01-02-2025", (esp_t[]){{0}}, 0);
    caso("número curto não", "temos 1234567 itens", (esp_t[]){{0}}, 0);
    caso("vários", "a@b.com.br ou https://x.org e 0800 123 4567",
         (esp_t[]){{"a@b.com.br", 1, "MailtoURL"}, {"https://x.org", 1, "HttpURL"}, {"0800 123 4567", 2, "PhoneNumber"}}, 3);
    caso("acentos antes", "olá: ftp://arquivos.exemplo.net/pub", (esp_t[]){{"ftp://arquivos.exemplo.net/pub", 1, "FtpURL"}}, 1);

    /* fragmentos: a faixa para URLificação aponta para o fragmento e o deslocamento dentro dele */
    void *q = DDScanQueryCreate(0);
    id f0 = mkstr("texto "), f1 = mkstr("em http://a.com/b fim");
    DDScanQueryAddTextFragment(q, f0, (dd_range_t){0, CFStringGetLength(f0)}, (void *)0x10, 0, 0);
    DDScanQueryAddTextFragment(q, f1, (dd_range_t){0, CFStringGetLength(f1)}, (void *)0x20, 0, 0);
    void *sc = DDScannerCreate(0, 0, 0);
    DDScannerScanQuery(sc, q);
    harr_t *r = (harr_t *)DDScannerCopyResultsWithOptions(sc, 0);
    confere("fragmentos: 1 resultado", r && r->n == 1);
    if (r && r->n == 1) {
        dd_qrange_t qr = DDResultGetQueryRangeForURLification(r->v[0]);
        dd_range_t g = DDResultGetRange(r->v[0]);
        confere("fragmentos: faixa global", g.location == 9 && g.length == 14);
        confere("fragmentos: início no fragmento 1", qr.start.qi == 1 && qr.start.off == 3);
        confere("fragmentos: fim no fragmento 1", qr.end.qi == 1 && qr.end.off == 17);
        confere("fragmentos: metadado", DDScanQueryGetFragmentMetaData(q, 1) == (void *)0x20);
    }
    confere("sizeof DDQueryRange", sizeof(dd_qrange_t) == 16);
    confere("tipo CF", DDResultGetCFTypeID() == DD_RESULT_TYPEID);
    printf("datadetectors: %d ok, %d falha(s)\n", ok, falhas);
    return falhas != 0;
}
