/*
 * mOS libSystem — classes da Foundation que o Electron/VS Code importa e que o mOS ainda não tinha
 * (inventário do tools/machocheck.c). Sem elas o carregador ligava a classe a NSObject e toda mensagem
 * caía no vazio:
 *   NSMutableData (subclasse do NSData do mOS {isa, bytes, len} + capacidade), NSTimeZone (UTC, como o
 *   resto do mOS), NSCalendar/NSDateComponents (gregoriano), NSEnumerator
 *   (sobre um NSMutableArray, com encaminhamento do resto), NSMethodSignature/NSInvocation (no x86 o
 *   SysV com o que passa de 6 inteiros e 8 XMM na pilha, ffi_x64.S; no arm64 o PCS da Apple) e o
 *   typeinfo OBJC_EHTYPE_$_NSException para @catch (NSException *).
 */
#include "foundation.h"
#if !defined(__aarch64__)
#include "ffi_x64.h"
#endif

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
double floor(double x);
id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
const char *NSGetSizeAndAlignment(const char *type, u64 *size, u64 *align);

#define KLASS(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
KLASS(NSMutableData) KLASS(NSEnumerator)
KLASS(NSMethodSignature) KLASS(NSInvocation)
static id cls(const char *n) { return (id)cx_class_named(n); }
typedef struct { long loc, len; } ns_range_t;

/* ================================================================ NSMutableData */
typedef struct { cx_class_t *isa; u8 *bytes; u64 len; u64 cap; } mdata_t;
static void md_reserve(mdata_t *d, u64 n) {
    if (n <= d->cap && d->bytes) return;
    u64 c = d->cap ? d->cap : 16;
    while (c < n) c *= 2;
    u8 *b = realloc(d->bytes, c);
    if (!b) return;
    d->bytes = b;
    d->cap = c;
}
static id md_new(id k, u64 cap) {
    mdata_t *d = (mdata_t *)cx_alloc_instance((cx_class_t *)k);
    md_reserve(d, cap ? cap : 1);
    return (id)d;
}
static id md_data(id k, SEL c) { (void)c; return objc_autorelease(md_new(k, 0)); }
static id md_with_capacity(id k, SEL c, u64 n) { (void)c; return objc_autorelease(md_new(k, n)); }
static id md_with_length(id k, SEL c, u64 n) { (void)c; mdata_t *d = (mdata_t *)md_new(k, n); memset(d->bytes, 0, n); d->len = n; return objc_autorelease((id)d); }
static id md_with_bytes(id k, SEL c, const void *b, u64 n) { (void)c; mdata_t *d = (mdata_t *)md_new(k, n); if (n) memcpy(d->bytes, b, n); d->len = n; return objc_autorelease((id)d); }
static id md_with_data(id k, SEL c, id src) {
    return md_with_bytes(k, c, src ? MSG0(const void *, src, "bytes") : 0, src ? MSG0(u64, src, "length") : 0);
}
static id md_init(id self, SEL c) { (void)c; md_reserve((mdata_t *)self, 1); return self; }
static id md_init_capacity(id self, SEL c, u64 n) { (void)c; md_reserve((mdata_t *)self, n ? n : 1); return self; }
static id md_init_length(id self, SEL c, u64 n) { (void)c; mdata_t *d = (mdata_t *)self; md_reserve(d, n ? n : 1); memset(d->bytes, 0, n); d->len = n; return self; }
static id md_init_bytes(id self, SEL c, const void *b, u64 n) { (void)c; mdata_t *d = (mdata_t *)self; md_reserve(d, n ? n : 1); if (n) memcpy(d->bytes, b, n); d->len = n; return self; }
static id md_init_data(id self, SEL c, id src) { return md_init_bytes(self, c, src ? MSG0(const void *, src, "bytes") : 0, src ? MSG0(u64, src, "length") : 0); }
static void *md_mbytes(id self, SEL c) { (void)c; mdata_t *d = (mdata_t *)self; md_reserve(d, 1); return d->bytes; }
static void md_set_length(id self, SEL c, u64 n) {
    (void)c;
    mdata_t *d = (mdata_t *)self;
    md_reserve(d, n ? n : 1);
    if (n > d->len) memset(d->bytes + d->len, 0, n - d->len);
    d->len = n;
}
static void md_increase(id self, SEL c, u64 n) { md_set_length(self, c, ((mdata_t *)self)->len + n); }
static void md_append_bytes(id self, SEL c, const void *b, u64 n) {
    (void)c;
    mdata_t *d = (mdata_t *)self;
    if (!n) return;
    md_reserve(d, d->len + n);
    memmove(d->bytes + d->len, b, n);
    d->len += n;
}
static void md_append_data(id self, SEL c, id o) { if (o) md_append_bytes(self, c, MSG0(const void *, o, "bytes"), MSG0(u64, o, "length")); }
static void md_set_data(id self, SEL c, id o) { ((mdata_t *)self)->len = 0; md_append_data(self, c, o); }
static void md_replace_len(id self, SEL c, ns_range_t r, const void *b, u64 n) {
    (void)c;
    mdata_t *d = (mdata_t *)self;
    u64 lo = (u64)r.loc, hi = lo + (u64)r.len;
    if (lo > d->len) lo = d->len;
    if (hi > d->len) hi = d->len;
    u64 nl = d->len - (hi - lo) + n;
    md_reserve(d, nl ? nl : 1);
    memmove(d->bytes + lo + n, d->bytes + hi, d->len - hi);
    if (n) memcpy(d->bytes + lo, b, n);
    d->len = nl;
}
static void md_replace(id self, SEL c, ns_range_t r, const void *b) { md_replace_len(self, c, r, b, (u64)r.len); }
static void md_reset(id self, SEL c, ns_range_t r) {
    (void)c;
    mdata_t *d = (mdata_t *)self;
    if ((u64)(r.loc + r.len) > d->len) md_set_length(self, c, (u64)(r.loc + r.len));
    memset(d->bytes + r.loc, 0, (u64)r.len);
}
static id md_copy(id self, SEL c) { (void)c; mdata_t *d = (mdata_t *)self; return objc_retain(MSG(id, cls("NSData"), "dataWithBytes:length:", d->bytes ? d->bytes : (u8 *)"", d->len)); }
static id md_mcopy(id self, SEL c) { (void)c; mdata_t *d = (mdata_t *)self; return objc_retain(md_with_bytes((id)&NSMutableData_c, 0, d->bytes, d->len)); }
static void md_dealloc(id self, SEL c) {
    (void)c;
    free(((mdata_t *)self)->bytes);
    ((mdata_t *)self)->bytes = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) sup(self, sel_registerName("dealloc"));
}

/* NSTimeZone, NSCalendar e NSDateComponents estão em fdn_i18n.c (ICU). */

/* ================================================================ NSEnumerator */
typedef struct { cx_class_t *isa; id items; u64 i; } en_t;
id cx_enumerator_new(id array) {
    en_t *e = (en_t *)cx_alloc_instance(&NSEnumerator_c);
    e->items = array ? objc_retain(MSG0(id, array, "copy")) : 0;
    return objc_autorelease((id)e);
}
static id en_next(id self, SEL c) {
    (void)c;
    en_t *e = (en_t *)self;
    if (!e->items || e->i >= MSG0(u64, e->items, "count")) return 0;
    return MSG(id, e->items, "objectAtIndex:", e->i++);
}
static id en_all(id self, SEL c) {
    (void)c;
    en_t *e = (en_t *)self;
    id a = cx_arr_new(0);
    u64 n = e->items ? MSG0(u64, e->items, "count") : 0;
    for (; e->i < n; e->i++) cx_arr_add(a, MSG(id, e->items, "objectAtIndex:", e->i));
    return objc_autorelease(a);
}
/* fast enumeration: {state, itemsPtr, mutationsPtr, extra[5]} */
typedef struct { u64 state; id *items; u64 *mutations; u64 extra[5]; } fe_state_t;
static u64 en_fast(id self, SEL c, fe_state_t *st, id *buf, u64 len) {
    (void)c;
    u64 k = 0;
    id o;
    while (k < len && (o = en_next(self, 0))) buf[k++] = o;
    st->items = buf;
    st->mutations = &st->extra[0];
    return k;
}

/* ---- NSDirectoryEnumerator: -[NSFileManager enumeratorAtURL:includingPropertiesForKeys:options:errorHandler:] e
 * -enumeratorAtPath:. A árvore é lida inteira na criação (pré-ordem; diretórios antes do conteúdo), como uma lista para o
 * NSEnumerator. Opções: SkipsSubdirectoryDescendants (1), SkipsHiddenFiles (4). -skipDescendants ainda não poda. */
KLASS(NSDirectoryEnumerator)
KLASS(NSCache)
int cx_snprintf(char *buf, unsigned long n, const char *fmt, ...);
static void de_walk(id out, const char *dir, const char *rel, u64 opts, int asurl, int depth) {
    if (depth > 64) return;
    void *d = opendir(dir);
    if (!d) return;
    u8 *e;
    while ((e = readdir(d))) {
        const char *nm = (const char *)e + 21;           /* o nome no dirent do mOS (como o fm_contents) */
        if (!strcmp(nm, ".") || !strcmp(nm, "..")) continue;
        if ((opts & 4) && nm[0] == '.') continue;
        char full[1024], r[1024];
        cx_snprintf(full, sizeof full, "%s/%s", dir, nm);
        cx_snprintf(r, sizeof r, rel[0] ? "%s/%s" : "%s%s", rel, nm);
        cx_arr_add(out, asurl ? MSG(id, cls("NSURL"), "fileURLWithPath:", cx_str(full)) : cx_str(r));
        if (!(opts & 1)) {
            void *sub = opendir(full);
            if (sub) { closedir(sub); de_walk(out, full, r, opts, asurl, depth + 1); }
        }
    }
    closedir(d);
}
static id de_new(const char *root, u64 opts, int asurl) {
    id items = cx_arr_new(0);
    de_walk(items, root, "", opts, asurl, 0);
    en_t *e = (en_t *)cx_alloc_instance(&NSDirectoryEnumerator_c);
    e->items = items;
    return objc_autorelease((id)e);
}
static id fm_enum_url(id self, SEL c, id url, id keys, u64 opts, void *handler) {
    (void)self; (void)c; (void)keys; (void)handler;
    id p = url ? MSG0(id, url, "path") : 0;
    return p ? de_new(cx_cstr(p), opts, 1) : 0;
}
static id fm_enum_path(id self, SEL c, id path) { (void)self; (void)c; return path ? de_new(cx_cstr(path), 0, 0) : 0; }
/* -createDirectoryAtURL:withIntermediateDirectories:attributes:error: (o WhatsApp cria o contêiner na partida) */
static BOOL fm_mkdir_url(id self, SEL c, id url, BOOL inter, id attrs, id *err) {
    (void)c;
    id p = url ? MSG0(id, url, "path") : 0;
    if (!p) { if (err) *err = 0; return NO; }
    return MSG(BOOL, self, "createDirectoryAtPath:withIntermediateDirectories:attributes:error:", p, inter, attrs, err);
}
static void de_skip(id self, SEL c) { (void)self; (void)c; }
static u64 de_level(id self, SEL c) { (void)self; (void)c; return 0; }

/* NSOrderedSet/NSMutableOrderedSet: fdn_orderedset.c */

/* ================================================================ NSMethodSignature / NSInvocation */
#define SIG_MAX 16
typedef struct { cx_class_t *isa; char *types; u32 nargs; const char *arg[SIG_MAX]; const char *ret; u64 retlen; u64 frame; } msig_t;
static const char *skip_quals(const char *t) { while (*t && (*t == 'r' || *t == 'n' || *t == 'N' || *t == 'o' || *t == 'O' || *t == 'R' || *t == 'V')) t++; return t; }
static const char *next_type(const char *t) {
    u64 s, a;
    t = NSGetSizeAndAlignment(t, &s, &a);
    while (*t == '+' || *t == '-' || (*t >= '0' && *t <= '9')) t++;   /* offsets dos tipos antigos */
    return t;
}
static id sig_with_types(id k, SEL c, const char *types) {
    (void)k; (void)c;
    if (!types) return 0;
    msig_t *m = (msig_t *)cx_alloc_instance(&NSMethodSignature_c);
    size_t n = strlen(types);
    m->types = malloc(n + 1);
    memcpy(m->types, types, n + 1);
    const char *t = m->types;
    m->ret = skip_quals(t);
    u64 s, a;
    NSGetSizeAndAlignment(m->ret, &s, &a);
    m->retlen = s;
    t = next_type(t);
    while (*t && m->nargs < SIG_MAX) { m->arg[m->nargs++] = skip_quals(t); t = next_type(t); }
    m->frame = 8ull * m->nargs;
    return objc_autorelease((id)m);
}
static u64 sig_nargs(id self, SEL c) { (void)c; return ((msig_t *)self)->nargs; }
static const char *sig_arg(id self, SEL c, u64 i) { (void)c; msig_t *m = (msig_t *)self; return i < m->nargs ? m->arg[i] : 0; }
static const char *sig_ret(id self, SEL c) { (void)c; return ((msig_t *)self)->ret; }
static u64 sig_retlen(id self, SEL c) { (void)c; return ((msig_t *)self)->retlen; }
static u64 sig_frame(id self, SEL c) { (void)c; return ((msig_t *)self)->frame; }
static BOOL sig_oneway(id self, SEL c) { (void)c; return ((msig_t *)self)->types[0] == 'V'; }

typedef struct { cx_class_t *isa; id sig; u8 args[SIG_MAX][32]; u8 ret[32]; BOOL retained; } inv_t;
static id inv_with_sig(id k, SEL c, id sig) {
    (void)k; (void)c;
    if (!sig) return 0;
    inv_t *v = (inv_t *)cx_alloc_instance(&NSInvocation_c);
    v->sig = objc_retain(sig);
    return objc_autorelease((id)v);
}
static id inv_sig(id self, SEL c) { (void)c; return ((inv_t *)self)->sig; }
static u64 arg_size(inv_t *v, u64 i) {
    msig_t *m = (msig_t *)v->sig;
    u64 s = 8, a;
    if (i < m->nargs) NSGetSizeAndAlignment(m->arg[i], &s, &a);
    return s > 32 ? 32 : s;
}
static void inv_set_arg(id self, SEL c, const void *p, u64 i) { (void)c; inv_t *v = (inv_t *)self; if (i < SIG_MAX && p) memcpy(v->args[i], p, arg_size(v, i)); }
static void inv_get_arg(id self, SEL c, void *p, u64 i) { (void)c; inv_t *v = (inv_t *)self; if (i < SIG_MAX && p) memcpy(p, v->args[i], arg_size(v, i)); }
static void inv_set_target(id self, SEL c, id t) { (void)c; memcpy(((inv_t *)self)->args[0], &t, 8); }
static id inv_target(id self, SEL c) { (void)c; id t; memcpy(&t, ((inv_t *)self)->args[0], 8); return t; }
static void inv_set_sel(id self, SEL c, SEL s) { (void)c; memcpy(((inv_t *)self)->args[1], &s, 8); }
static SEL inv_sel(id self, SEL c) { (void)c; SEL s; memcpy(&s, ((inv_t *)self)->args[1], 8); return s; }
static void inv_get_ret(id self, SEL c, void *p) { (void)c; inv_t *v = (inv_t *)self; if (p) memcpy(p, v->ret, ((msig_t *)v->sig)->retlen > 32 ? 32 : ((msig_t *)v->sig)->retlen); }
static void inv_set_ret(id self, SEL c, const void *p) { (void)c; inv_t *v = (inv_t *)self; if (p) memcpy(v->ret, p, ((msig_t *)v->sig)->retlen > 32 ? 32 : ((msig_t *)v->sig)->retlen); }
static void inv_retain_args(id self, SEL c) { (void)c; ((inv_t *)self)->retained = YES; }
#if defined(__aarch64__)
/* arm64: o PCS da Apple (Darwin): x0..x7 e v0..v7, HFA (até 4 float/double iguais) em registradores FP consecutivos,
 * struct de até 16 bytes em 1-2 registradores x, maior por cópia (ponteiro), retorno indireto em x8, inteiros pequenos
 * estendidos pelo chamador, e na pilha cada argumento com o próprio tamanho/alinhamento (sem as casas de 8 bytes do
 * AAPCS). cx_a64_call (ffi_arm64.S) carrega o quadro, chama e guarda x0/x1 e q0..q3. */
typedef struct {
    u64 x[8], x8, nstack;
    u8 *stack;
    u64 pad;
    u8 v[8][16];
    u64 rx[2];
    u8 rv[4][16];
} cx_a64_frame_t;
_Static_assert(__builtin_offsetof(cx_a64_frame_t, v) == 96 && __builtin_offsetof(cx_a64_frame_t, rx) == 224 &&
               __builtin_offsetof(cx_a64_frame_t, rv) == 240, "quadro de ffi_arm64.S");
void cx_a64_call(void *fn, cx_a64_frame_t *f);
/* HFA: devolve o número de membros (1..4) e o tipo base ('f' ou 'd'), ou 0 */
static int hfa_walk(const char *t, char *base, int *n, const char **end) {
    t = skip_quals(t);
    if (*t == 'f' || *t == 'd' || *t == 'D') {
        char b = *t == 'f' ? 'f' : 'd';
        if (*base && *base != b) return 0;
        *base = b; (*n)++;
        *end = t + 1;
        return *n <= 4;
    }
    if (*t == '[') {
        long cnt = 0; t++;
        while (*t >= '0' && *t <= '9') cnt = cnt * 10 + (*t++ - '0');
        const char *e = t;
        for (long k = 0; k < cnt; k++) if (!hfa_walk(t, base, n, &e)) return 0;
        if (!cnt) { u64 s, a; e = NSGetSizeAndAlignment(t, &s, &a); }
        *end = *e == ']' ? e + 1 : e;
        return 1;
    }
    if (*t == '{') {
        t++;
        while (*t && *t != '=' && *t != '}') t++;
        if (*t != '=') return 0;
        t++;
        while (*t && *t != '}') {
            if (*t == '"') { t++; while (*t && *t != '"') t++; if (*t) t++; continue; }
            const char *e;
            if (!hfa_walk(t, base, n, &e)) return 0;
            t = e;
        }
        *end = *t ? t + 1 : t;
        return 1;
    }
    return 0;
}
static int hfa_of(const char *t, char *base) {
    int n = 0; const char *e; *base = 0;
    return hfa_walk(t, base, &n, &e) && n >= 1 && n <= 4 ? n : 0;
}
static void a64_stack_put(cx_a64_frame_t *f, u64 *sp, const void *p, u64 s, u64 a) {
    if (a < 1) a = 1;
    *sp = (*sp + a - 1) / a * a;
    if (*sp + s <= 1024) memcpy(f->stack + *sp, p, s);
    *sp += s;
}
static void inv_invoke_imp(inv_t *v, IMP imp) {
    msig_t *m = (msig_t *)v->sig;
    cx_a64_frame_t f;
    u8 stk[1024] __attribute__((aligned(16)));
    u8 copies[SIG_MAX][32] __attribute__((aligned(16)));
    u8 bigret[256] __attribute__((aligned(16)));
    memset(&f, 0, sizeof f);
    memset(stk, 0, sizeof stk);
    f.stack = stk;
    u32 ngrn = 0, nsrn = 0;
    u64 sp = 0;
    const char *rt = skip_quals(m->ret);
    char rb = 0;
    int rh = (*rt == '{' || *rt == '(' || *rt == '[') ? hfa_of(rt, &rb) : 0;
    int sret = (*rt == '{' || *rt == '(') && !rh && m->retlen > 16;
    if (sret) f.x8 = (u64)(usize)(m->retlen > sizeof v->ret ? bigret : v->ret);
    for (u32 i = 0; i < m->nargs; i++) {
        const char *t = skip_quals(m->arg[i]);
        u64 s = 8, a = 8;
        NSGetSizeAndAlignment(t, &s, &a);
        if (*t == 'D') s = a = 8;
        const u8 *p = v->args[i];
        if (*t == 'f' || *t == 'd' || *t == 'D') {
            u64 fs = *t == 'f' ? 4 : 8;
            if (nsrn < 8) memcpy(f.v[nsrn++], p, fs);
            else a64_stack_put(&f, &sp, p, fs, fs);
            continue;
        }
        if (*t == '{' || *t == '(' || *t == '[') {
            char b;
            int h = hfa_of(t, &b);
            if (h) {
                u64 es = b == 'f' ? 4 : 8;
                if (nsrn + (u32)h <= 8) { for (int k = 0; k < h; k++) memcpy(f.v[nsrn++], p + (u64)k * es, es); }
                else { nsrn = 8; a64_stack_put(&f, &sp, p, s, es); }
                continue;
            }
            if (s > 16) {                                    /* por cópia: o chamador passa o ponteiro */
                memcpy(copies[i], p, s > 32 ? 32 : s);
                u64 ptr = (u64)(usize)copies[i];
                if (ngrn < 8) f.x[ngrn++] = ptr; else a64_stack_put(&f, &sp, &ptr, 8, 8);
                continue;
            }
            u32 words = (u32)((s + 7) / 8);
            if (a == 16 && (ngrn & 1)) ngrn++;
            if (ngrn + words <= 8) { u64 w[2] = {0, 0}; memcpy(w, p, s); for (u32 k = 0; k < words; k++) f.x[ngrn++] = w[k]; }
            else { ngrn = 8; u64 w[2] = {0, 0}; memcpy(w, p, s); a64_stack_put(&f, &sp, w, words * 8, a > 8 ? a : 8); }
            continue;
        }
        /* inteiros e ponteiros: menores que 32 bits estendidos pelo chamador (com sinal para c e s) */
        u64 val = 0;
        switch (s) {
        case 1: val = (*t == 'c') ? (u64)(u32)(int)*(const signed char *)p : (u64)*p; break;
        case 2: { u16 h; memcpy(&h, p, 2); val = (*t == 's') ? (u64)(u32)(int)(short)h : h; break; }
        case 4: { u32 w; memcpy(&w, p, 4); val = w; break; }
        default: memcpy(&val, p, 8); s = 8; break;
        }
        if (ngrn < 8) f.x[ngrn++] = val;
        else a64_stack_put(&f, &sp, p, s, s);
    }
    f.nstack = (sp + 15) & ~15ULL;
    cx_a64_call((void *)imp, &f);
    if (*rt == 'v' || sret) {
        if (sret && m->retlen > sizeof v->ret) memcpy(v->ret, bigret, sizeof v->ret);
        return;
    }
    if (*rt == 'f') memcpy(v->ret, f.rv[0], 4);
    else if (*rt == 'd' || *rt == 'D') memcpy(v->ret, f.rv[0], 8);
    else if (rh) { u64 es = rb == 'f' ? 4 : 8; for (int k = 0; k < rh && (u64)(k + 1) * es <= sizeof v->ret; k++) memcpy(v->ret + (u64)k * es, f.rv[k], es); }
    else memcpy(v->ret, f.rx, m->retlen < 16 ? m->retlen : 16);
}
#else
static void inv_invoke_imp(inv_t *v, IMP imp) {
    msig_t *m = (msig_t *)v->sig;
    const void *vals[SIG_MAX];
    u8 big[256];
    void *dst = v->ret;
    int spill = m->retlen > sizeof v->ret;
    u32 i;
    if (spill) { memset(big, 0, sizeof big); dst = big; }
    for (i = 0; i < m->nargs && i < SIG_MAX; i++) vals[i] = v->args[i];
    cx_sysv_invoke((void *)imp, m->ret, m->retlen, m->arg, vals, m->nargs, dst);
    if (spill) memcpy(v->ret, big, sizeof v->ret);
}
#endif
static void inv_invoke(id self, SEL c) {
    (void)c;
    inv_t *v = (inv_t *)self;
    id target = inv_target(self, 0);
    SEL s = inv_sel(self, 0);
    if (!target || !s) { memset(v->ret, 0, sizeof v->ret); return; }
    IMP imp = cx_lookup(object_getClass(target), s);
    if (!imp) { memset(v->ret, 0, sizeof v->ret); return; }
    inv_invoke_imp(v, imp);
}
static void inv_invoke_with(id self, SEL c, id target) { inv_set_target(self, c, target); inv_invoke(self, c); }

/* ================================================================ typeinfo de @catch (NSException *) */
extern void *objc_ehtype_vtable[];
struct { void **vtable; const char *name; cx_class_t *cls; } OBJC_EHTYPE_NSException __asm__("OBJC_EHTYPE_$_NSException") = {0, "NSException", 0};

/* ================================================================ registro */
#define IM(k, s, f) cx_add_method(&k##_c, s, (void *)(f))
#define CM_(k, s, f) cx_add_cmethod(&k##_c, s, (void *)(f))
/* -[NSString initWithBytesNoCopy:length:encoding:freeWhenDone:]: copia (o NSString do mOS guarda os próprios bytes) */
static id s_init_nocopy(id self, SEL c, void *b, u64 n, u64 enc, BOOL freeit) {
    (void)c;
    id r = MSG(id, self, "initWithBytes:length:encoding:", (const void *)b, n, enc);
    if (freeit && b) free(b);
    return r;
}
/* -[NSArray initWithObjects:...] (lista terminada em nil) */
static id a_init_objs_va(id self, SEL c, id first, ...) {
    (void)c;
    id buf[256]; u64 n = 0;
    va_list ap; va_start(ap, first);
    for (id o = first; o && n < 256; o = va_arg(ap, id)) buf[n++] = o;
    va_end(ap);
    return MSG(id, self, "initWithObjects:count:", (id *)buf, n);
}
/* contêiner de App Group (Catalyst/sandbox): ~/Library/Group Containers/<grupo>, criado na primeira vez */
id NSHomeDirectory(void);
static id fm_group_container(id self, SEL c, id group) {
    (void)c;
    if (!group) return 0;
    char p[1024];
    cx_snprintf(p, sizeof p, "%s/Library/Group Containers/%s", cx_cstr(NSHomeDirectory()), cx_cstr(group));
    MSG(BOOL, self, "createDirectoryAtPath:withIntermediateDirectories:attributes:error:", cx_str(p), (BOOL)1, (id)0, (id *)0);
    return MSG(id, cls("NSURL"), "fileURLWithPath:", cx_str(p));
}
static id th_ret_addrs(id self, SEL c) { (void)self; (void)c; return MSG0(id, cls("NSArray"), "array"); }
static id th_name(id self, SEL c) { (void)c; return cx_str(MSG0(BOOL, self, "isMainThread") ? "main" : ""); }
static void th_set_name(id self, SEL c, id n) { (void)self; (void)c; (void)n; }
static id pd_with_length(id k, SEL c, u64 n) { (void)k; return md_with_length(cls("NSMutableData"), c, n); }
static id pd_with_capacity(id k, SEL c, u64 n) { (void)k; (void)n; return md_with_length(cls("NSMutableData"), c, 0); }
static BOOL pd_yes(id self, SEL c) { (void)self; (void)c; return 1; }
static BOOL pd_no(id self, SEL c) { (void)self; (void)c; return 0; }
static void pd_noop(id self, SEL c) { (void)self; (void)c; }
/* ---- lacunas da partida do WhatsApp (Catalyst): preferências, locale, bundle, caminhos */
static id s_data_enc(id self, SEL c, u64 enc) {
    (void)c;
    id D = cls("NSData");
    if (enc == 10 || enc == 0x94000100ul || enc == 0x90000100ul) {         /* UTF-16 (Unicode: BOM + nativo; LE; BE) */
        u64 n = MSG0(u64, self, "length"), bom = enc == 10 ? 1 : 0;
        unsigned short *b = malloc((n + bom) * 2 + 2);
        if (!b) return 0;
        if (bom) b[0] = 0xFEFF;
        for (u64 i = 0; i < n; i++) {
            unsigned short ch = MSG(unsigned short, self, "characterAtIndex:", i);
            b[i + bom] = enc == 0x90000100ul ? (unsigned short)((ch >> 8) | (ch << 8)) : ch;
        }
        id r = MSG(id, D, "dataWithBytes:length:", (const void *)b, (n + bom) * 2);
        free(b);
        return r;
    }
    const char *u = MSG0(const char *, self, "UTF8String");
    return MSG(id, D, "dataWithBytes:length:", (const void *)(u ? u : ""), (u64)(u ? strlen(u) : 0));
}
static id s_data_enc_lossy(id self, SEL c, u64 enc, BOOL lossy) { (void)lossy; return s_data_enc(self, c, enc); }
static id s_append_ext(id self, SEL c, id ext) {
    (void)c;
    if (!ext || !MSG0(u64, ext, "length")) return self;
    char b[2048];
    cx_snprintf(b, sizeof b, "%s.%s", cx_cstr(self), cx_cstr(ext));
    return cx_str(b);
}
static id a_adding_array(id self, SEL c, id other) {
    (void)c;
    id m = MSG0(id, self, "mutableCopy");
    if (other) MSG(void, m, "addObjectsFromArray:", other);
    return objc_autorelease(m);
}
static id n_with_ulong(id k, SEL c, u64 v) { (void)c; return MSG(id, k, "numberWithUnsignedLongLong:", v); }
static id d_init_cap(id self, SEL c, u64 n) { (void)c; (void)n; return MSG0(id, self, "init"); }
static void ku_set_class(id self, SEL c, id k, id name) { (void)self; (void)c; (void)k; (void)name; }
static id b_localizations(id self, SEL c) { (void)c; return MSG0(id, self, "preferredLocalizations"); }
id NSSearchPathForDirectoriesInDomains(unsigned long dir, unsigned long mask, unsigned char expand);
static id fm_urls_for_dir(id self, SEL c, u64 dir, u64 mask) {
    (void)self; (void)c;
    id paths = NSSearchPathForDirectoriesInDomains(dir, mask, 1);
    id out = MSG0(id, cls("NSMutableArray"), "array");
    u64 n = paths ? MSG0(u64, paths, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id p = MSG(id, paths, "objectAtIndex:", i);
        id u = MSG(id, cls("NSURL"), "fileURLWithPath:", p);
        MSG(void, out, "addObject:", u);
    }
    return out;
}
static id fm_url_for_dir(id self, SEL c, u64 dir, u64 dom, id near, BOOL create, id *err) {
    (void)near;
    id a = fm_urls_for_dir(self, c, dir, dom ? dom : 1);
    id u = MSG0(u64, a, "count") ? MSG(id, a, "objectAtIndex:", (u64)0) : 0;
    if (u && create) { id up = MSG0(id, u, "path"); MSG(BOOL, self, "createDirectoryAtPath:withIntermediateDirectories:attributes:error:", up, (BOOL)1, (id)0, (id *)0); }
    if (!u && err) *err = 0;
    return u;
}
/* ---- segunda leva da partida do WhatsApp */
/* NSCache: um dicionário com nome e limites (o mOS não descarta nada sozinho) */
typedef struct { void *isa; id dict, name, delegate; u64 count_limit, cost_limit; } fx_cache_t;
static id ca_init(id self, SEL c) { (void)c; fx_cache_t *k = (fx_cache_t *)self; k->dict = objc_retain(MSG0(id, cls("NSMutableDictionary"), "dictionary")); return self; }
static id ca_get(id self, SEL c, id key) { (void)c; fx_cache_t *k = (fx_cache_t *)self; return k->dict && key ? MSG(id, k->dict, "objectForKey:", key) : 0; }
static void ca_set(id self, SEL c, id v, id key) {
    (void)c; fx_cache_t *k = (fx_cache_t *)self;
    if (!k->dict) ca_init(self, c);
    if (!key) return;
    if (v) MSG(void, k->dict, "setObject:forKey:", v, key); else MSG(void, k->dict, "removeObjectForKey:", key);
}
static void ca_set_cost(id self, SEL c, id v, id key, u64 cost) { (void)cost; ca_set(self, c, v, key); }
static void ca_del(id self, SEL c, id key) { (void)c; fx_cache_t *k = (fx_cache_t *)self; if (k->dict && key) MSG(void, k->dict, "removeObjectForKey:", key); }
static void ca_clear(id self, SEL c) { (void)c; fx_cache_t *k = (fx_cache_t *)self; if (k->dict) MSG0(void, k->dict, "removeAllObjects"); }
static id ca_name(id self, SEL c) { (void)c; fx_cache_t *k = (fx_cache_t *)self; return k->name ? k->name : cx_str(""); }
static void ca_set_name(id self, SEL c, id n) { (void)c; fx_cache_t *k = (fx_cache_t *)self; id o = k->name; k->name = n ? MSG0(id, n, "copy") : 0; if (o) objc_release(o); }
static u64 ca_count_limit(id self, SEL c) { (void)c; return ((fx_cache_t *)self)->count_limit; }
static void ca_set_count_limit(id self, SEL c, u64 v) { (void)c; ((fx_cache_t *)self)->count_limit = v; }
static u64 ca_cost_limit(id self, SEL c) { (void)c; return ((fx_cache_t *)self)->cost_limit; }
static void ca_set_cost_limit(id self, SEL c, u64 v) { (void)c; ((fx_cache_t *)self)->cost_limit = v; }
static id ca_delegate(id self, SEL c) { (void)c; return ((fx_cache_t *)self)->delegate; }
static void ca_set_delegate(id self, SEL c, id d) { (void)c; ((fx_cache_t *)self)->delegate = d; }
static BOOL ca_evicts(id self, SEL c) { (void)self; (void)c; return 1; }
static void ca_set_evicts(id self, SEL c, BOOL b) { (void)self; (void)c; (void)b; }
void objc_msgSendSuper(void);
static void ca_dealloc(id self, SEL c) {
    fx_cache_t *k = (fx_cache_t *)self;
    if (k->dict) objc_release(k->dict);
    if (k->name) objc_release(k->name);
    struct { id r; cx_class_t *s; } sup = {self, cx_class_named("NSObject")};
    ((void (*)(void *, SEL))objc_msgSendSuper)(&sup, c);
}
/* NSDate */
static BOOL dt_eq(id self, SEL c, id o) {
    (void)c;
    if (!o) return 0;
    return MSG0(double, self, "timeIntervalSince1970") == MSG0(double, o, "timeIntervalSince1970");
}
static id dt_adding(id self, SEL c, double s) { (void)c; double t = MSG0(double, self, "timeIntervalSince1970") + s; return MSG(id, (id)self->isa, "dateWithTimeIntervalSince1970:", t); }
/* caminhos e arquivos */
static id s_del_ext(id self, SEL c) {
    (void)c;
    const char *s = cx_cstr(self);
    u64 n = strlen(s), dot = n;
    for (u64 i = n; i > 0; i--) { if (s[i - 1] == '/') break; if (s[i - 1] == '.') { dot = i - 1; break; } }
    if (dot == 0 || dot == n || s[dot - 1] == '/') return self;
    char b[2048];
    if (dot >= sizeof b) return self;
    memcpy(b, s, dot); b[dot] = 0;
    return cx_str(b);
}
static BOOL s_write_url(id self, SEL c, id url, BOOL atom, u64 enc, id *err) {
    (void)c;
    id p = url ? MSG0(id, url, "path") : 0;
    if (!p) { if (err) *err = 0; return 0; }
    return MSG(BOOL, self, "writeToFile:atomically:encoding:error:", p, atom, enc, err);
}
static id fm_contents_url(id self, SEL c, id url, id keys, u64 opts, id *err) {
    (void)c; (void)keys;
    id p = url ? MSG0(id, url, "path") : 0;
    if (!p) { if (err) *err = 0; return 0; }
    id names = MSG(id, self, "contentsOfDirectoryAtPath:error:", p, err);
    if (!names) return 0;
    id out = MSG0(id, cls("NSMutableArray"), "array");
    u64 n = MSG0(u64, names, "count");
    for (u64 i = 0; i < n; i++) {
        id nm = MSG(id, names, "objectAtIndex:", i);
        if ((opts & 4) && cx_cstr(nm)[0] == '.') continue;                  /* NSDirectoryEnumerationSkipsHiddenFiles */
        id u = MSG(id, url, "URLByAppendingPathComponent:", nm);
        MSG(void, out, "addObject:", u);
    }
    return out;
}
static void d_get_bytes(id self, SEL c, void *buf, u64 n) {
    (void)c;
    u64 len = MSG0(u64, self, "length");
    const void *b = MSG0(const void *, self, "bytes");
    if (buf && b) memcpy(buf, b, n < len ? n : len);
}
typedef struct { u64 loc, len; } fx_rng_t;
static void d_get_bytes_range(id self, SEL c, void *buf, fx_rng_t r) {
    (void)c;
    u64 len = MSG0(u64, self, "length");
    const u8 *b = MSG0(const u8 *, self, "bytes");
    if (!buf || !b || r.loc >= len) return;
    memcpy(buf, b + r.loc, r.loc + r.len <= len ? r.len : len - r.loc);
}
static id x_init_self3(id self, SEL c, u64 a, u64 b, u64 n) { (void)c; (void)a; (void)b; (void)n; return self; }
static id x_init_self2(id self, SEL c, u64 a, u64 n) { (void)c; (void)a; (void)n; return self; }
static id ht_with_opts(id k, SEL c, u64 o) { (void)c; (void)o; return MSG0(id, k, "weakObjectsHashTable"); }
/* -createFileAtPath:contents:attributes: (o logger do WhatsApp cria o arquivo do dia com ele) e
 * -setAttributes:ofItemAtPath:error: (permissões/datas: aceito sem efeito) */
static BOOL fm_create_file(id self, SEL c, id path, id data, id attrs) {
    (void)self; (void)c; (void)attrs;
    if (!path) return 0;
    if (data) return MSG(BOOL, data, "writeToFile:atomically:", path, (BOOL)1);
    id empty = MSG(id, cls("NSData"), "dataWithBytes:length:", (const void *)"", (u64)0);
    return MSG(BOOL, empty, "writeToFile:atomically:", path, (BOOL)1);
}
static BOOL fm_set_attrs(id self, SEL c, id attrs, id path, id *err) { (void)self; (void)c; (void)attrs; (void)path; if (err) *err = 0; return 1; }
/* -rangeOfString:options: (NSCaseInsensitiveSearch 1, NSBackwardsSearch 4, NSAnchoredSearch 8; o resto é literal) */
typedef struct { u64 loc, len; } fx_range_t;
static unsigned short fx_fold(unsigned short ch) { return ch >= 'A' && ch <= 'Z' ? (unsigned short)(ch + 32) : ch; }
static fx_range_t s_range_opts(id self, SEL c, id pat, u64 opts) {
    (void)c;
    fx_range_t nf = {0x7fffffffffffffffull, 0};
    if (!pat) return nf;
    u64 n = MSG0(u64, self, "length"), m = MSG0(u64, pat, "length");
    if (!m || m > n) return nf;
    unsigned short *h = malloc((n + m) * 2), *p = h + n;
    if (!h) return nf;
    for (u64 i = 0; i < n; i++) h[i] = MSG(unsigned short, self, "characterAtIndex:", i);
    for (u64 i = 0; i < m; i++) p[i] = MSG(unsigned short, pat, "characterAtIndex:", i);
    int ci = opts & 1, back = opts & 4, anch = opts & 8;
    fx_range_t r = nf;
    for (u64 k = 0; k <= n - m; k++) {
        u64 at = back ? n - m - k : k;
        u64 j = 0;
        for (; j < m; j++) { unsigned short a = h[at + j], b = p[j]; if (ci ? fx_fold(a) != fx_fold(b) : a != b) break; }
        if (j == m) { r.loc = at; r.len = m; break; }
        if (anch) break;
    }
    free(h);
    return r;
}
/* -stringByPaddingToLength:withString:startingAtIndex: */
static id s_pad(id self, SEL c, u64 len, id pad, u64 start) {
    (void)c;
    u64 n = MSG0(u64, self, "length");
    if (len <= n) return MSG(id, self, "substringToIndex:", len);
    u64 pn = pad ? MSG0(u64, pad, "length") : 0;
    if (!pn) return self;
    unsigned short *b = malloc(len * 2 + 2);
    if (!b) return self;
    for (u64 i = 0; i < n; i++) b[i] = MSG(unsigned short, self, "characterAtIndex:", i);
    for (u64 i = n, k = start % pn; i < len; i++, k = (k + 1) % pn) b[i] = MSG(unsigned short, pad, "characterAtIndex:", k);
    id r = MSG(id, cls("NSString"), "stringWithCharacters:length:", (const unsigned short *)b, len);
    free(b);
    return r;
}
/* -attributesOfFileSystemForPath:error: com os tamanhos do volume (o WhatsApp lê NSFileSystemFreeSize na partida e
 * registrava "nil-value"); o mOS ainda não informa o espaço real: 64 GiB, 32 GiB livres */
extern id NSFileSystemSize, NSFileSystemFreeSize, NSFileSystemNodes, NSFileSystemFreeNodes, NSFileSystemNumber;
/* -attributesOfFileSystemForPath:error: está em fdn_filemanager.c (statfs de verdade) */
/* NSNumber: os acessores sem sinal que faltavam (o WhatsApp lê o espaço livre com unsignedLongLongValue) */
static u64 n_ull(id self, SEL c) { (void)c; return (u64)MSG0(i64, self, "longLongValue"); }
static unsigned short n_us(id self, SEL c) { (void)c; return (unsigned short)MSG0(i64, self, "longLongValue"); }
static unsigned char n_uc(id self, SEL c) { (void)c; return (unsigned char)MSG0(i64, self, "longLongValue"); }
/* -sortedArrayUsingDescriptors: (ordenação estável, por inserção, com -compareObject:toObject: de cada descritor) */
static i64 sd_cmp(id descs, id a, id b) {
    u64 nd = descs ? MSG0(u64, descs, "count") : 0;
    for (u64 k = 0; k < nd; k++) {
        id d = MSG(id, descs, "objectAtIndex:", k);
        i64 r = MSG(i64, d, "compareObject:toObject:", a, b);
        if (r) return r;
    }
    return 0;
}
static id a_sorted_desc(id self, SEL c, id descs) {
    (void)c;
    id m = MSG0(id, self, "mutableCopy");
    u64 n = MSG0(u64, m, "count");
    id *v = malloc((n + 1) * sizeof *v);
    if (!v) return objc_autorelease(m);
    for (u64 i = 0; i < n; i++) v[i] = MSG(id, m, "objectAtIndex:", i);
    for (u64 i = 1; i < n; i++) {
        id x = v[i]; u64 j = i;
        while (j > 0 && sd_cmp(descs, v[j - 1], x) > 0) { v[j] = v[j - 1]; j--; }
        v[j] = x;
    }
    id out = MSG(id, cls("NSArray"), "arrayWithObjects:count:", (id *)v, n);
    free(v);
    objc_release(m);
    return out;
}
static void ma_sort_desc(id self, SEL c, id descs) {
    id s = a_sorted_desc(self, c, descs);
    MSG(void, self, "setArray:", s);
}
/* classes que sobem depois do cx_foundation_extra_init (nsurl.c, foundation_more.c): chamado por cx_foundation_gaps */
/* ---- lacunas gerais do Foundation achadas pelos apps Swift/Catalyst (o comportamento do macOS, para todos) */
void *class_getInstanceMethod(cx_class_t *c, SEL s);
const char *method_getTypeEncoding(void *m);
void objc_setAssociatedObject(id obj, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id obj, const void *key);
static id lx_data_empty(id cls, SEL c) { (void)c; return MSG(id, cls, "dataWithBytes:length:", (const void *)"", (u64)0); }
static id lx_data_b64(id self, SEL c, id data, u64 opt) {
    (void)c;
    id s = data ? MSG(id, MSG0(id, cx_class_named("NSString"), "alloc"), "initWithData:encoding:", data, (u64)4) : 0;
    id r = s ? MSG(id, self, "initWithBase64EncodedString:options:", s, opt) : 0;
    if (s) objc_release(s);
    return r;
}
static void lx_set_array(id self, SEL c, id other) {
    (void)c;
    if (other == self) return;
    id keep = other ? objc_retain(other) : 0;
    MSG0(void, self, "removeAllObjects");
    if (keep) { MSG(void, self, "addObjectsFromArray:", keep); objc_release(keep); }
}
/* o setter do subscript que o Swift usa no NSMutableDictionary: nil remove a chave */
static void lx_dict_subscript(id self, SEL c, id obj, id key) {
    (void)c;
    if (!key) return;
    if (obj) MSG(void, self, "setObject:forKey:", obj, key); else MSG(void, self, "removeObjectForKey:", key);
}
static id lx_pa_weak(id cls, SEL c) { (void)c; return MSG0(id, cls, "strongObjectsPointerArray"); }
static id lx_pa_init_opts(id self, SEL c, u64 opt) { (void)c; (void)opt; return self; }
/* domínios voláteis de NSUserDefaults: guardados no próprio objeto, nunca no disco */
static char lx_vol_key;
static id lx_vol_dict(id self) {
    id d = objc_getAssociatedObject(self, &lx_vol_key);
    if (!d) { d = MSG0(id, cx_class_named("NSMutableDictionary"), "dictionary"); objc_setAssociatedObject(self, &lx_vol_key, d, 1); }
    return d;
}
static id lx_vol_get(id self, SEL c, id name) {
    (void)c;
    id d = name ? MSG(id, lx_vol_dict(self), "objectForKey:", name) : 0;
    return d ? d : MSG0(id, cx_class_named("NSDictionary"), "dictionary");
}
static void lx_vol_set(id self, SEL c, id dom, id name) { (void)c; if (name && dom) MSG(void, lx_vol_dict(self), "setObject:forKey:", MSG0(id, dom, "copy"), name); }
static void lx_vol_del(id self, SEL c, id name) { (void)c; if (name) MSG(void, lx_vol_dict(self), "removeObjectForKey:", name); }
static id lx_vol_names(id self, SEL c) { (void)c; return MSG0(id, lx_vol_dict(self), "allKeys"); }
/* -[NSURL pathComponents]: os componentes do caminho ("/" primeiro, como no macOS) */
static id lx_url_comps(id self, SEL c) {
    (void)c;
    id p = MSG0(id, self, "path");
    if (!p || !MSG0(u64, p, "length")) return 0;
    return MSG0(id, p, "pathComponents");
}
/* +[NSKeyedArchiver setClassName:forClass:] e companhia: a tabela global de nomes do arquivador */
static id lx_arch_names;
static void lx_arch_set(id cls, SEL c, id name, id k) {
    (void)cls; (void)c;
    if (!k) return;
    if (!lx_arch_names) lx_arch_names = objc_retain(MSG0(id, cx_class_named("NSMutableDictionary"), "dictionary"));
    id key = MSG0(id, k, "description");
    if (name) MSG(void, lx_arch_names, "setObject:forKey:", name, key); else MSG(void, lx_arch_names, "removeObjectForKey:", key);
}
static id lx_arch_get(id cls, SEL c, id k) { (void)cls; (void)c; return k && lx_arch_names ? MSG(id, lx_arch_names, "objectForKey:", MSG0(id, k, "description")) : 0; }
/* +instanceMethodSignatureForSelector: a assinatura a partir dos tipos do método de instância */
static id lx_inst_sig(id cls, SEL c, SEL sel) {
    (void)c;
    void *m = sel ? class_getInstanceMethod((cx_class_t *)cls, sel) : 0;
    const char *t = m ? method_getTypeEncoding(m) : 0;
    return t ? MSG(id, cx_class_named("NSMethodSignature"), "signatureWithObjCTypes:", t) : 0;
}
/* +version / +setVersion: (class_getVersion): 0 até alguém mudar */
static char lx_ver_key;
static i64 lx_version(id cls, SEL c) { (void)c; id n = objc_getAssociatedObject(cls, &lx_ver_key); return n ? MSG0(i64, n, "longLongValue") : 0; }
static void lx_set_version(id cls, SEL c, i64 v) { (void)c; objc_setAssociatedObject(cls, &lx_ver_key, MSG(id, cx_class_named("NSNumber"), "numberWithLongLong:", v), 1); }
static void foundation_lacunas_init(void) {
    cx_class_t *k;
    if ((k = cx_class_named("NSData"))) { cx_add_cmethod(k, "data", (void *)lx_data_empty); cx_add_method(k, "initWithBase64EncodedData:options:", (void *)lx_data_b64); }
    if ((k = cx_class_named("NSMutableArray"))) cx_add_method(k, "setArray:", (void *)lx_set_array);
    if ((k = cx_class_named("NSMutableDictionary"))) cx_add_method(k, "__swift_setObject:forKeyedSubscript:", (void *)lx_dict_subscript);
    if ((k = cx_class_named("NSPointerArray"))) {
        cx_add_cmethod(k, "weakObjectsPointerArray", (void *)lx_pa_weak);
        cx_add_cmethod(k, "pointerArrayWithOptions:", (void *)lx_pa_weak);
        cx_add_method(k, "initWithOptions:", (void *)lx_pa_init_opts);
    }
    if ((k = cx_class_named("NSUserDefaults"))) {
        cx_add_method(k, "volatileDomainForName:", (void *)lx_vol_get); cx_add_method(k, "setVolatileDomain:forName:", (void *)lx_vol_set);
        cx_add_method(k, "removeVolatileDomainForName:", (void *)lx_vol_del); cx_add_method(k, "volatileDomainNames", (void *)lx_vol_names);
    }
    if ((k = cx_class_named("NSURL"))) cx_add_method(k, "pathComponents", (void *)lx_url_comps);
    if ((k = cx_class_named("NSKeyedArchiver"))) {
        cx_add_cmethod(k, "setClassName:forClass:", (void *)lx_arch_set); cx_add_cmethod(k, "classNameForClass:", (void *)lx_arch_get);
    }
    if ((k = cx_class_named("NSObject"))) {
        cx_add_cmethod(k, "instanceMethodSignatureForSelector:", (void *)lx_inst_sig);
        cx_add_cmethod(k, "version", (void *)lx_version); cx_add_cmethod(k, "setVersion:", (void *)lx_set_version);
    }
}

void cx_foundation_extra_late(void) {
    foundation_lacunas_init();
    cx_class_t *ku = cx_class_named("NSKeyedUnarchiver"), *s = cx_class_named("NSString");
    { cx_class_t *nn = cx_class_named("NSNumber"), *aa = cx_class_named("NSArray"), *ma = cx_class_named("NSMutableArray");
      if (nn) { cx_add_method(nn, "unsignedLongLongValue", (void *)n_ull); cx_add_method(nn, "unsignedLongValue", (void *)n_ull);
                cx_add_method(nn, "unsignedShortValue", (void *)n_us); cx_add_method(nn, "unsignedCharValue", (void *)n_uc); }
      if (aa) cx_add_method(aa, "sortedArrayUsingDescriptors:", (void *)a_sorted_desc);
      if (ma) cx_add_method(ma, "sortUsingDescriptors:", (void *)ma_sort_desc); }
    if (ku) { cx_add_cmethod(ku, "setClass:forClassName:", (void *)ku_set_class); cx_add_method(ku, "setClass:forClassName:", (void *)ku_set_class); }
    { cx_class_t *mt = cx_class_named("NSMapTable"), *ht = cx_class_named("NSHashTable");
      if (mt) { cx_add_method(mt, "initWithKeyOptions:valueOptions:capacity:", (void *)x_init_self3); }
      if (ht) { cx_add_method(ht, "initWithOptions:capacity:", (void *)x_init_self2); cx_add_cmethod(ht, "hashTableWithOptions:", (void *)ht_with_opts); } }
    if (s) { cx_add_method(s, "rangeOfString:options:", (void *)s_range_opts); cx_add_method(s, "stringByPaddingToLength:withString:startingAtIndex:", (void *)s_pad); }
}
void cx_foundation_extra_init(void) {
    cx_class_t *ob = cx_class_named("NSObject"), *data = cx_class_named("NSData");
    OBJC_EHTYPE_NSException.vtable = objc_ehtype_vtable + 2;
    { cx_class_t *s = cx_class_named("NSString"), *a = cx_class_named("NSArray");
      if (s) cx_add_method(s, "initWithBytesNoCopy:length:encoding:freeWhenDone:", (void *)s_init_nocopy);
      if (a) cx_add_method(a, "initWithObjects:", (void *)a_init_objs_va);
      cx_class_t *fmc = cx_class_named("NSFileManager"), *thc = cx_class_named("NSThread"), *pdc = cx_class_named("NSPurgeableData");
      if (fmc) cx_add_method(fmc, "containerURLForSecurityApplicationGroupIdentifier:", (void *)fm_group_container);
      if (thc) { cx_add_cmethod(thc, "callStackReturnAddresses", (void *)th_ret_addrs); cx_add_cmethod(thc, "callStackSymbols", (void *)th_ret_addrs);
                 cx_add_method(thc, "name", (void *)th_name); cx_add_method(thc, "setName:", (void *)th_set_name); }
      /* NSPurgeableData: um NSMutableData que nunca é descartado */
      if (pdc) { cx_add_cmethod(pdc, "dataWithLength:", (void *)pd_with_length); cx_add_cmethod(pdc, "dataWithCapacity:", (void *)pd_with_capacity); }
      if (data) { cx_add_method(data, "beginContentAccess", (void *)pd_yes); cx_add_method(data, "endContentAccess", (void *)pd_noop);
                  cx_add_method(data, "discardContentIfPossible", (void *)pd_noop); cx_add_method(data, "isContentDiscarded", (void *)pd_no); }
      { cx_class_t *ns = cx_class_named("NSNumber"), *md = cx_class_named("NSMutableDictionary"),
                   *bu = cx_class_named("NSBundle");
        if (s) { cx_add_method(s, "dataUsingEncoding:", (void *)s_data_enc); cx_add_method(s, "dataUsingEncoding:allowLossyConversion:", (void *)s_data_enc_lossy);
                 cx_add_method(s, "stringByAppendingPathExtension:", (void *)s_append_ext); }
        if (a) cx_add_method(a, "arrayByAddingObjectsFromArray:", (void *)a_adding_array);
        if (ns) cx_add_cmethod(ns, "numberWithUnsignedLong:", (void *)n_with_ulong);
        if (md) cx_add_method(md, "initWithCapacity:", (void *)d_init_cap);
        if (bu) cx_add_method(bu, "localizations", (void *)b_localizations);
        if (fmc) { cx_add_method(fmc, "URLsForDirectory:inDomains:", (void *)fm_urls_for_dir);
                   cx_add_method(fmc, "URLForDirectory:inDomain:appropriateForURL:create:error:", (void *)fm_url_for_dir); } }
      { cx_class_t *dt = cx_class_named("NSDate"), *fm2 = cx_class_named("NSFileManager");
        if (dt) { cx_add_method(dt, "isEqualToDate:", (void *)dt_eq); cx_add_method(dt, "dateByAddingTimeInterval:", (void *)dt_adding); }
        if (s) { cx_add_method(s, "stringByDeletingPathExtension", (void *)s_del_ext); cx_add_method(s, "writeToURL:atomically:encoding:error:", (void *)s_write_url); }
        if (fm2) { cx_add_method(fm2, "contentsOfDirectoryAtURL:includingPropertiesForKeys:options:error:", (void *)fm_contents_url);
                   cx_add_method(fm2, "createFileAtPath:contents:attributes:", (void *)fm_create_file);
                   cx_add_method(fm2, "setAttributes:ofItemAtPath:error:", (void *)fm_set_attrs); }
        if (data) { cx_add_method(data, "getBytes:length:", (void *)d_get_bytes); cx_add_method(data, "getBytes:range:", (void *)d_get_bytes_range); }
        if (ob && !cx_class_named("NSCache")) {
            cx_define_class(&NSCache_c, &NSCache_m, "NSCache", ob, sizeof(fx_cache_t) - 8);
            IM(NSCache, "init", ca_init); IM(NSCache, "objectForKey:", ca_get); IM(NSCache, "setObject:forKey:", ca_set);
            IM(NSCache, "setObject:forKey:cost:", ca_set_cost); IM(NSCache, "removeObjectForKey:", ca_del);
            IM(NSCache, "removeAllObjects", ca_clear); IM(NSCache, "name", ca_name); IM(NSCache, "setName:", ca_set_name);
            IM(NSCache, "countLimit", ca_count_limit); IM(NSCache, "setCountLimit:", ca_set_count_limit);
            IM(NSCache, "totalCostLimit", ca_cost_limit); IM(NSCache, "setTotalCostLimit:", ca_set_cost_limit);
            IM(NSCache, "delegate", ca_delegate); IM(NSCache, "setDelegate:", ca_set_delegate);
            IM(NSCache, "evictsObjectsWithDiscardedContent", ca_evicts); IM(NSCache, "setEvictsObjectsWithDiscardedContent:", ca_set_evicts);
            IM(NSCache, "dealloc", ca_dealloc);
        } }
    }
    OBJC_EHTYPE_NSException.cls = cx_class_named("NSException");
    if (data && !cx_class_named("NSMutableData")) {
        cx_define_class(&NSMutableData_c, &NSMutableData_m, "NSMutableData", data, 8);
        CM_(NSMutableData, "data", md_data); CM_(NSMutableData, "new", md_data);
        CM_(NSMutableData, "dataWithCapacity:", md_with_capacity); CM_(NSMutableData, "dataWithLength:", md_with_length);
        CM_(NSMutableData, "dataWithBytes:length:", md_with_bytes); CM_(NSMutableData, "dataWithData:", md_with_data);
        IM(NSMutableData, "init", md_init); IM(NSMutableData, "initWithCapacity:", md_init_capacity);
        IM(NSMutableData, "initWithLength:", md_init_length); IM(NSMutableData, "initWithBytes:length:", md_init_bytes);
        IM(NSMutableData, "initWithData:", md_init_data); IM(NSMutableData, "mutableBytes", md_mbytes);
        IM(NSMutableData, "setLength:", md_set_length); IM(NSMutableData, "increaseLengthBy:", md_increase);
        IM(NSMutableData, "appendBytes:length:", md_append_bytes); IM(NSMutableData, "appendData:", md_append_data);
        IM(NSMutableData, "setData:", md_set_data); IM(NSMutableData, "replaceBytesInRange:withBytes:", md_replace);
        IM(NSMutableData, "replaceBytesInRange:withBytes:length:", md_replace_len); IM(NSMutableData, "resetBytesInRange:", md_reset);
        IM(NSMutableData, "copy", md_copy); IM(NSMutableData, "mutableCopy", md_mcopy); IM(NSMutableData, "dealloc", md_dealloc);
    }
    if (!cx_class_named("NSEnumerator")) {
        cx_define_class(&NSEnumerator_c, &NSEnumerator_m, "NSEnumerator", ob, 16);
        IM(NSEnumerator, "nextObject", en_next); IM(NSEnumerator, "allObjects", en_all);
        IM(NSEnumerator, "countByEnumeratingWithState:objects:count:", en_fast);
    }
    if (!cx_class_named("NSDirectoryEnumerator")) {
        cx_define_class(&NSDirectoryEnumerator_c, &NSDirectoryEnumerator_m, "NSDirectoryEnumerator", &NSEnumerator_c, 0);
        IM(NSDirectoryEnumerator, "skipDescendants", de_skip); IM(NSDirectoryEnumerator, "level", de_level);
        cx_class_t *fm = cx_class_named("NSFileManager");
        if (fm) {
            cx_add_method(fm, "enumeratorAtURL:includingPropertiesForKeys:options:errorHandler:", (void *)fm_enum_url);
            cx_add_method(fm, "enumeratorAtPath:", (void *)fm_enum_path);
            cx_add_method(fm, "createDirectoryAtURL:withIntermediateDirectories:attributes:error:", (void *)fm_mkdir_url);
        }
    }
    if (!cx_class_named("NSMethodSignature")) {
        cx_define_class(&NSMethodSignature_c, &NSMethodSignature_m, "NSMethodSignature", ob, (u32)(sizeof(msig_t) - 8));
        CM_(NSMethodSignature, "signatureWithObjCTypes:", sig_with_types);
        IM(NSMethodSignature, "numberOfArguments", sig_nargs); IM(NSMethodSignature, "getArgumentTypeAtIndex:", sig_arg);
        IM(NSMethodSignature, "methodReturnType", sig_ret); IM(NSMethodSignature, "methodReturnLength", sig_retlen);
        IM(NSMethodSignature, "frameLength", sig_frame); IM(NSMethodSignature, "isOneway", sig_oneway);
        cx_define_class(&NSInvocation_c, &NSInvocation_m, "NSInvocation", ob, (u32)(sizeof(inv_t) - 8));
        CM_(NSInvocation, "invocationWithMethodSignature:", inv_with_sig);
        IM(NSInvocation, "methodSignature", inv_sig); IM(NSInvocation, "setTarget:", inv_set_target); IM(NSInvocation, "target", inv_target);
        IM(NSInvocation, "setSelector:", inv_set_sel); IM(NSInvocation, "selector", inv_sel);
        IM(NSInvocation, "setArgument:atIndex:", inv_set_arg); IM(NSInvocation, "getArgument:atIndex:", inv_get_arg);
        IM(NSInvocation, "getReturnValue:", inv_get_ret); IM(NSInvocation, "setReturnValue:", inv_set_ret);
        IM(NSInvocation, "retainArguments", inv_retain_args); IM(NSInvocation, "invoke", inv_invoke);
        IM(NSInvocation, "invokeWithTarget:", inv_invoke_with);
    }
}
