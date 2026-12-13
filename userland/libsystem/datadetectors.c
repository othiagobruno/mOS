/*
 * mOS libSystem — DataDetectorsCore.framework (privado): o scanner que o WebKit e o AppKit usam para achar links,
 * e-mails e telefones num texto (DDScannerCreate, DDScanQuery*, DDScannerScanQuery, DDScannerCopyResultsWithOptions,
 * DDResult*).
 *
 * O que detecta (regras próprias, não os modelos da Apple):
 *   - links: http://, https://, ftp://, file://, mailto:, tel: e o "www." sem esquema; o fim tira a pontuação final
 *     e o ")" sem par, como o Safari faz ao sublinhar;
 *   - e-mails: local@domínio.tld (o domínio precisa de ponto e de TLD com 2+ letras);
 *   - telefones: 7 a 15 dígitos com separadores " ", "-", ".", "(", ")" e um "+" no começo; não aceita datas
 *     (dd/mm/aaaa) nem um número colado em letras.
 * Endereços postais, datas e eventos de calendário não são detectados (o resultado sai vazio, não inventado).
 *
 * Categorias: DDResultCategoryLink 1, PhoneNumber 2 (o enum do SPI do WebKit). Tipos: "HttpURL", "FtpURL",
 * "FileURL", "MailtoURL" (inclusive e-mail sem esquema), "TelURL" e "PhoneNumber".
 * Os resultados são objetos CF (CFRetain/CFRelease/CFGetTypeID) com DDResultGetCFTypeID próprio.
 * Teste de host: tools/datadetectors_hosttest.c.
 */
#include "foundation.h"
#include "libc.h"

void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
id objc_retain(id o);
void objc_release(id o);
id object_dispose(id o);

typedef struct { long location, length; } dd_range_t;
long CFStringGetLength(id s);
void CFStringGetCharacters(id s, dd_range_t r, u16 *out);
id CFStringCreateWithCharacters(void *alloc, const u16 *ch, long n);
id CFArrayCreate(void *alloc, const id *vals, long n, const void *cb);
extern const char kCFTypeArrayCallBacks[];

enum { DD_CAT_UNKNOWN = 0, DD_CAT_LINK = 1, DD_CAT_PHONE = 2 };
#define DD_RESULT_TYPEID 0x4D0
#define DD_SCANNER_TYPEID 0x4D1
#define DD_QUERY_TYPEID 0x4D2

/* ------------------------------------------------------------------ classes CF */
typedef struct { i32 qi, off; } dd_qoff_t;            /* DDQueryOffset: CFIndex queryIndex:32, offset:32 */
typedef struct {
    cx_class_t *isa;
    long loc, len;                                    /* faixa no texto da consulta (UTF-16) */
    int cat;
    const char *type;
    id value;                                         /* o trecho achado (CFString) */
    dd_qoff_t qs, qe;                                 /* DDResultGetQueryRangeForURLification */
} dd_result_t;
typedef struct { long start; void *meta; } dd_frag_t;
typedef struct {
    cx_class_t *isa;
    u16 *text; long n, cap;
    dd_frag_t *frag; long nfrag, capfrag;
} dd_query_t;
typedef struct {
    cx_class_t *isa;
    long type, options;
    id results;                                       /* CFArray da última varredura */
} dd_scanner_t;

cx_class_t DDResultMOS_c __asm__("OBJC_CLASS_$_DDResultMOS"), DDResultMOS_m __asm__("OBJC_METACLASS_$_DDResultMOS");
cx_class_t DDScannerMOS_c __asm__("OBJC_CLASS_$_DDScannerMOS"), DDScannerMOS_m __asm__("OBJC_METACLASS_$_DDScannerMOS");
cx_class_t DDScanQueryMOS_c __asm__("OBJC_CLASS_$_DDScanQueryMOS"), DDScanQueryMOS_m __asm__("OBJC_METACLASS_$_DDScanQueryMOS");
static int dd_ready;

static u64 res_tid(id s, SEL c) { (void)s; (void)c; return DD_RESULT_TYPEID; }
static u64 scn_tid(id s, SEL c) { (void)s; (void)c; return DD_SCANNER_TYPEID; }
static u64 qry_tid(id s, SEL c) { (void)s; (void)c; return DD_QUERY_TYPEID; }
static void res_dealloc(id self, SEL c) { (void)c; objc_release(((dd_result_t *)self)->value); object_dispose(self); }
static void scn_dealloc(id self, SEL c) { (void)c; objc_release(((dd_scanner_t *)self)->results); object_dispose(self); }
static void qry_dealloc(id self, SEL c) {
    (void)c;
    dd_query_t *q = (dd_query_t *)self;
    free(q->text); free(q->frag);
    object_dispose(self);
}
static id res_desc(id self, SEL c) {
    (void)c;
    dd_result_t *r = (dd_result_t *)self;
    char b[96];
    snprintf(b, sizeof b, "<DDResult %s {%ld, %ld}>", r->type, r->loc, r->len);
    return cx_str(b);
}
static int dd_init(void) {
    if (dd_ready) return 1;
    cx_class_t *ns = cx_class_named("NSObject");
    if (!ns) return 0;
    cx_define_class(&DDResultMOS_c, &DDResultMOS_m, "DDResultMOS", ns, (u32)(sizeof(dd_result_t) - sizeof(void *)));
    cx_add_method(&DDResultMOS_c, "_cfTypeID", (void *)res_tid);
    cx_add_method(&DDResultMOS_c, "dealloc", (void *)res_dealloc);
    cx_add_method(&DDResultMOS_c, "description", (void *)res_desc);
    cx_define_class(&DDScannerMOS_c, &DDScannerMOS_m, "DDScannerMOS", ns, (u32)(sizeof(dd_scanner_t) - sizeof(void *)));
    cx_add_method(&DDScannerMOS_c, "_cfTypeID", (void *)scn_tid);
    cx_add_method(&DDScannerMOS_c, "dealloc", (void *)scn_dealloc);
    cx_define_class(&DDScanQueryMOS_c, &DDScanQueryMOS_m, "DDScanQueryMOS", ns, (u32)(sizeof(dd_query_t) - sizeof(void *)));
    cx_add_method(&DDScanQueryMOS_c, "_cfTypeID", (void *)qry_tid);
    cx_add_method(&DDScanQueryMOS_c, "dealloc", (void *)qry_dealloc);
    dd_ready = 1;
    return 1;
}
static void *dd_of(const void *p, cx_class_t *c) { return p && dd_ready && cx_is_subclass(object_getClass((id)p), c) ? (void *)p : 0; }

u64 DDResultGetCFTypeID(void) { return DD_RESULT_TYPEID; }
u64 DDScannerGetCFTypeID(void) { return DD_SCANNER_TYPEID; }
u64 DDScanQueryGetCFTypeID(void) { return DD_QUERY_TYPEID; }

/* ------------------------------------------------------------------ consulta */
static int q_reserve(dd_query_t *q, long extra) {
    if (q->n + extra <= q->cap) return 1;
    long nc = q->cap ? q->cap * 2 : 256;
    while (nc < q->n + extra) nc *= 2;
    u16 *t = realloc(q->text, (size_t)nc * sizeof(u16));
    if (!t) return 0;
    q->text = t; q->cap = nc;
    return 1;
}
static void q_append(dd_query_t *q, const u16 *s, long n) { if (n > 0 && q_reserve(q, n)) { memcpy(q->text + q->n, s, (size_t)n * 2); q->n += n; } }
static void q_frag(dd_query_t *q, void *meta) {
    if (q->nfrag == q->capfrag) {
        long nc = q->capfrag ? q->capfrag * 2 : 8;
        dd_frag_t *f = realloc(q->frag, (size_t)nc * sizeof *f);
        if (!f) return;
        q->frag = f; q->capfrag = nc;
    }
    q->frag[q->nfrag].start = q->n;
    q->frag[q->nfrag].meta = meta;
    q->nfrag++;
}
static void q_append_str(dd_query_t *q, id s, dd_range_t r) {
    long len = s ? CFStringGetLength(s) : 0;
    if (r.location < 0 || r.location > len) return;
    if (r.length < 0 || r.location + r.length > len) r.length = len - r.location;
    if (r.length <= 0 || !q_reserve(q, r.length)) return;
    CFStringGetCharacters(s, r, q->text + q->n);
    q->n += r.length;
}
void *DDScanQueryCreate(void *alloc) {
    (void)alloc;
    if (!dd_init()) return 0;
    return cx_alloc_instance(&DDScanQueryMOS_c);
}
void *DDScanQueryCreateFromString(void *alloc, id str, dd_range_t r) {
    dd_query_t *q = DDScanQueryCreate(alloc);
    if (!q) return 0;
    q_frag(q, 0);
    q_append_str(q, str, r);
    return q;
}
/* mode e coalescência: o texto entra como está (o scanner daqui não junta palavras quebradas) */
void DDScanQueryAddTextFragment(void *query, id str, dd_range_t r, void *meta, int mode, int coalescing) {
    (void)mode; (void)coalescing;
    dd_query_t *q = dd_of(query, &DDScanQueryMOS_c);
    if (!q) return;
    q_frag(q, meta);
    q_append_str(q, str, r);
}
void DDScanQueryAddSeparator(void *query, int coalescing) {
    (void)coalescing;
    dd_query_t *q = dd_of(query, &DDScanQueryMOS_c);
    static const u16 sp = ' ';
    if (q) q_append(q, &sp, 1);
}
void DDScanQueryAddLineBreak(void *query) {
    dd_query_t *q = dd_of(query, &DDScanQueryMOS_c);
    static const u16 nl = '\n';
    if (q) q_append(q, &nl, 1);
}
long DDScanQueryGetNumberOfFragments(void *query) { dd_query_t *q = dd_of(query, &DDScanQueryMOS_c); return q ? q->nfrag : 0; }
void *DDScanQueryGetFragmentMetaData(void *query, long i) {
    dd_query_t *q = dd_of(query, &DDScanQueryMOS_c);
    return q && i >= 0 && i < q->nfrag ? q->frag[i].meta : 0;
}

/* ------------------------------------------------------------------ regras */
static int is_alpha(u16 c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c != 0xD7 && c != 0xF7 && c < 0x2000); }
static int is_digit(u16 c) { return c >= '0' && c <= '9'; }
static int is_alnum(u16 c) { return is_alpha(c) || is_digit(c); }
static int is_space(u16 c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0xA0 || c == 0x2028 || c == 0x2029 || c == 0x3000; }
static u16 lower(u16 c) { return c >= 'A' && c <= 'Z' ? (u16)(c + 32) : c; }
static int starts_ci(const u16 *t, long n, long i, const char *p) {
    for (long k = 0; p[k]; k++) if (i + k >= n || lower(t[i + k]) != (u16)p[k]) return 0;
    return 1;
}
/* caractere que pode continuar uma URL (RFC 3986 mais o que não é ASCII, como o Safari aceita) */
static int url_char(u16 c) {
    if (is_space(c) || c < 0x21) return 0;
    if (c == '<' || c == '>' || c == '"' || c == '`' || c == '{' || c == '}' || c == '|' || c == '\\' || c == '^') return 0;
    if (c == 0x201C || c == 0x201D || c == 0x2018 || c == 0x2019 || c == 0xAB || c == 0xBB) return 0;   /* aspas tipográficas */
    return 1;
}
/* fim da URL: tira a pontuação de frase e o ")" ou "]" sem par */
static long url_trim(const u16 *t, long s, long e) {
    for (;;) {
        if (e <= s) return e;
        u16 c = t[e - 1];
        if (c == '.' || c == ',' || c == ';' || c == ':' || c == '!' || c == '?' || c == '\'' || c == '*') { e--; continue; }
        if (c == ')' || c == ']') {
            u16 o = c == ')' ? '(' : '[';
            long bal = 0;
            for (long k = s; k < e; k++) { if (t[k] == o) bal++; else if (t[k] == c) bal--; }
            if (bal < 0) { e--; continue; }
        }
        return e;
    }
}
static int host_ok(const u16 *t, long s, long e) {
    /* pelo menos um ponto entre rótulos alfanuméricos, ou localhost */
    long dots = 0, lab = 0;
    for (long k = s; k < e; k++) {
        u16 c = t[k];
        if (c == '.') { if (!lab) return 0; dots++; lab = 0; }
        else if (is_alnum(c) || c == '-') lab++;
        else break;
    }
    return dots > 0 && lab > 0;
}

typedef struct { long s, e; int cat; const char *type; } dd_hit_t;

static long match_url(const u16 *t, long n, long i, dd_hit_t *h) {
    static const struct { const char *p; const char *type; int host; } sch[] = {
        {"https://", "HttpURL", 1}, {"http://", "HttpURL", 1}, {"ftp://", "FtpURL", 1}, {"file://", "FileURL", 0},
        {"mailto:", "MailtoURL", 0}, {"tel:", "TelURL", 0}, {"www.", "HttpURL", 1},
    };
    if (i > 0 && (is_alnum(t[i - 1]) || t[i - 1] == '@' || t[i - 1] == '.' || t[i - 1] == '/')) return 0;
    for (u32 k = 0; k < sizeof sch / sizeof *sch; k++) {
        long pl = (long)strlen(sch[k].p);
        if (!starts_ci(t, n, i, sch[k].p)) continue;
        long e = i + pl;
        while (e < n && url_char(t[e])) e++;
        e = url_trim(t, i, e);
        long body = k == 6 ? i : i + pl;           /* www.: o host começa no próprio www */
        if (e <= i + pl) return 0;
        if (sch[k].host && !host_ok(t, body, e)) return 0;
        h->s = i; h->e = e; h->cat = sch[k].p[0] == 't' ? DD_CAT_PHONE : DD_CAT_LINK; h->type = sch[k].type;
        return e;
    }
    return 0;
}
static int local_char(u16 c) { return is_alnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-'; }
static long match_email(const u16 *t, long n, long at, dd_hit_t *h) {
    long s = at;
    while (s > 0 && local_char(t[s - 1])) s--;
    while (s < at && t[s] == '.') s++;
    if (s == at) return 0;
    long e = at + 1, lastdot = -1, lab = 0;
    while (e < n && (is_alnum(t[e]) || t[e] == '-' || t[e] == '.')) {
        if (t[e] == '.') { if (!lab) break; lastdot = e; lab = 0; } else lab++;
        e++;
    }
    while (e > at + 1 && (t[e - 1] == '.' || t[e - 1] == '-')) e--;
    if (lastdot < 0 || lastdot >= e - 2) return 0;          /* TLD com 2+ caracteres */
    for (long k = lastdot + 1; k < e; k++) if (!is_alpha(t[k])) return 0;
    h->s = s; h->e = e; h->cat = DD_CAT_LINK; h->type = "MailtoURL";
    return e;
}
static long match_phone(const u16 *t, long n, long i, dd_hit_t *h) {
    if (i > 0 && (is_alnum(t[i - 1]) || t[i - 1] == '/' || t[i - 1] == '.' || t[i - 1] == ',' || t[i - 1] == '-')) return 0;
    long e = i, digits = 0, last = i, groups = 0, open = 0;
    if (t[e] == '+') e++;
    while (e < n) {
        u16 c = t[e];
        if (is_digit(c)) { long g = e; while (e < n && is_digit(t[e])) { e++; digits++; } (void)g; groups++; last = e; continue; }
        if (c == '(' && !open) { open = 1; e++; continue; }
        if (c == ')' && open) { open = 0; e++; continue; }
        if ((c == ' ' || c == '-' || c == '.' || c == 0xA0) && e + 1 < n && (is_digit(t[e + 1]) || t[e + 1] == '(')) { e++; continue; }
        break;
    }
    if (open || digits < 7 || digits > 15) return 0;
    if (last < n && (is_alpha(t[last]) || t[last] == '/' || t[last] == '@')) return 0;
    if (t[i] != '+' && t[i] != '(' && !is_digit(t[i])) return 0;
    /* data ou hora: dd.mm.aaaa / dd-mm-aaaa com três grupos, o último de 2 ou 4 dígitos, sem espaço */
    if (groups == 3 && digits <= 8) {
        int sp = 0;
        for (long k = i; k < last; k++) if (t[k] == ' ' || t[k] == '(') sp = 1;
        if (!sp) return 0;
    }
    if (groups == 1 && digits < 8 && t[i] != '+') return 0;  /* número solto curto: contagem, não telefone */
    h->s = i; h->e = last; h->cat = DD_CAT_PHONE; h->type = "PhoneNumber";
    return last;
}

static dd_qoff_t q_offset(const dd_query_t *q, long pos) {
    dd_qoff_t o = {0, (i32)pos};
    for (long k = q->nfrag - 1; k >= 0; k--)
        if (q->frag[k].start <= pos) { o.qi = (i32)k; o.off = (i32)(pos - q->frag[k].start); break; }
    return o;
}

static id dd_result_new(const dd_query_t *q, const dd_hit_t *h) {
    dd_result_t *r = (dd_result_t *)cx_alloc_instance(&DDResultMOS_c);
    if (!r) return 0;
    r->loc = h->s; r->len = h->e - h->s; r->cat = h->cat; r->type = h->type;
    r->value = CFStringCreateWithCharacters(0, q->text + h->s, h->e - h->s);
    r->qs = q_offset(q, h->s);
    r->qe = q_offset(q, h->e);
    return (id)r;
}

/* ------------------------------------------------------------------ scanner */
void *DDScannerCreate(long type, long options, id *err) {
    if (err) *err = 0;
    if (!dd_init()) return 0;
    dd_scanner_t *s = (dd_scanner_t *)cx_alloc_instance(&DDScannerMOS_c);
    if (s) { s->type = type; s->options = options; }
    return s;
}
void *DDScannerCreateWithType(long type, long options, id *err) { return DDScannerCreate(type, options, err); }
void DDScannerSetOptions(void *scanner, long options) { dd_scanner_t *s = dd_of(scanner, &DDScannerMOS_c); if (s) s->options = options; }

#define DD_OPT_STOP_AT_FIRST 1
unsigned char DDScannerScanQuery(void *scanner, void *query) {
    dd_scanner_t *s = dd_of(scanner, &DDScannerMOS_c);
    dd_query_t *q = dd_of(query, &DDScanQueryMOS_c);
    if (!s || !q) return 0;
    objc_release(s->results);
    s->results = 0;
    long cap = 16, nr = 0;
    id *v = calloc((size_t)cap, sizeof(id));
    if (!v) return 0;
    const u16 *t = q->text;
    long n = q->n;
    for (long i = 0; i < n;) {
        dd_hit_t h;
        long e = 0;
        if (is_alpha(t[i])) e = match_url(t, n, i, &h);
        if (!e && (is_digit(t[i]) || t[i] == '+' || t[i] == '(')) e = match_phone(t, n, i, &h);
        if (!e) {
            /* e-mail: a partir do "@". Sem "@" no fim da sequência, ninguém começa no meio dela (link e telefone
             * pedem um separador antes), então ela inteira é pulada: o laço fica linear num texto sem espaços. */
            long k = i;
            while (k < n && local_char(t[k])) k++;
            if (k < n && t[k] == '@' && k > i) e = match_email(t, n, k, &h);
            if (e && h.s < i) e = 0;
            if (!e && k > i + 1 && (k >= n || t[k] != '@')) { i = k; continue; }
        }
        if (!e) { i++; continue; }
        if (nr == cap) {
            id *nv = realloc(v, (size_t)(cap *= 2) * sizeof(id));
            if (!nv) break;
            v = nv;
        }
        v[nr] = dd_result_new(q, &h);
        if (v[nr]) nr++;
        i = e;
        if (s->options & DD_OPT_STOP_AT_FIRST) break;
    }
    s->results = CFArrayCreate(0, v, nr, kCFTypeArrayCallBacks);
    for (long k = 0; k < nr; k++) objc_release(v[k]);
    free(v);
    return 1;
}
unsigned char DDScannerScanString(void *scanner, id str) {
    void *q = DDScanQueryCreateFromString(0, str, (dd_range_t){0, str ? CFStringGetLength(str) : 0});
    unsigned char ok = DDScannerScanQuery(scanner, q);
    objc_release((id)q);
    return ok;
}
/* as opções de cópia (sem sobreposição, juntar assinaturas) já valem: o scanner não gera resultados sobrepostos */
id DDScannerCopyResultsWithOptions(void *scanner, long options) {
    (void)options;
    dd_scanner_t *s = dd_of(scanner, &DDScannerMOS_c);
    if (!s) return 0;
    return s->results ? objc_retain(s->results) : CFArrayCreate(0, 0, 0, kCFTypeArrayCallBacks);
}
id DDScannerCopyResults(void *scanner) { return DDScannerCopyResultsWithOptions(scanner, 0); }

/* ------------------------------------------------------------------ resultado */
dd_range_t DDResultGetRange(void *res) {
    dd_result_t *r = dd_of(res, &DDResultMOS_c);
    return r ? (dd_range_t){r->loc, r->len} : (dd_range_t){-1, 0};   /* kCFNotFound */
}
id DDResultGetType(void *res) { dd_result_t *r = dd_of(res, &DDResultMOS_c); return r ? cx_str(r->type) : 0; }
long DDResultGetCategory(void *res) { dd_result_t *r = dd_of(res, &DDResultMOS_c); return r ? r->cat : DD_CAT_UNKNOWN; }
id DDResultGetValue(void *res) { dd_result_t *r = dd_of(res, &DDResultMOS_c); return r ? r->value : 0; }
id DDResultGetMatchedString(void *res) { return DDResultGetValue(res); }
id DDResultGetSubResults(void *res) { (void)res; return 0; }
unsigned char DDResultHasProperties(void *res, long props) { (void)res; (void)props; return 0; }
/* DDQueryRange = { start, end }, 8 bytes cada: 16 bytes inteiros, voltam em rax:rdx (x0:x1 no arm64) */
typedef struct { dd_qoff_t start, end; } dd_qrange_t;
dd_qrange_t DDResultGetQueryRangeForURLification(void *res) {
    dd_result_t *r = dd_of(res, &DDResultMOS_c);
    dd_qrange_t z = {{0, 0}, {0, 0}};
    if (r) { z.start = r->qs; z.end = r->qe; }
    return z;
}
void DDResultDisableURLSchemeChecking(void) {}
/* data passada: o scanner daqui não acha datas, então nenhum resultado é de data */
unsigned char DDResultIsPastDate(void *res, id ref, id tz) { (void)res; (void)ref; (void)tz; return 0; }
