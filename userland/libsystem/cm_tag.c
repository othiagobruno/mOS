/*
 * CoreMedia (CMTag.h, CMTagCollection.h, CMTaggedBufferGroup.h): CMTag, CMTagCollection (imutável e mutável) e
 * CMTaggedBufferGroup, mais o formato de descrição 'tbgr' e o sample buffer de um grupo.
 *
 * Comportamento medido no CoreMedia do macOS e repetido aqui: a coleção fica ordenada (categoria, tipo do valor,
 * valor) e sem repetição; as descrições usam "{category:'vlay' value:5 <int64>}"; o dicionário tem as chaves
 * category/flags/value (flags = tipo do valor; Float64 vai como os bits); os dados serializados são o átomo 'tgco'
 * ('tgin' versão 0 + "tag coll", 'tgli' com a contagem e 16 bytes por tag, tudo big-endian).
 */
#include "cm_objs.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
u8 CFEqual(id a, id b);
id CFDataCreate(void *alloc, const u8 *b, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
void cx_objc_boot(u64 a, u64 b);
int CMSampleBufferCreate(void *a, void *db, u8 ready, void *cb, void *ref, void *fd, long ns, long nt, const void *t, long nsz, const size_t *sz, void **out);
int CMFormatDescriptionEqual(void *a, void *b);

typedef struct { u32 category; u32 dataType; u64 value; } cm_tag_t;
enum { DT_INVALID = 0, DT_SINT64 = 2, DT_FLOAT64 = 3, DT_OSTYPE = 5, DT_FLAGS = 7 };
enum { TAG_PARAM = -15730, TC_PARAM = -15740, TC_ALLOC = -15741, TC_DICT = -15744, TC_DATA = -15745,
       TC_NOTFOUND = -15746, TC_VERSION = -15747, TC_SMALL = -15748, TBG_PARAM = -15780, TBG_ALLOC = -15781,
       FD_PARAM = -12710 };
static const cm_tag_t k_invalid = {0, 0, 0};

/* ================================================================ CMTag */
cm_tag_t CMTagMakeWithSInt64Value(u32 cat, i64 v) { cm_tag_t t = {cat, DT_SINT64, (u64)v}; return t; }
cm_tag_t CMTagMakeWithFloat64Value(u32 cat, double v) { cm_tag_t t = {cat, DT_FLOAT64, 0}; memcpy(&t.value, &v, 8); return t; }
cm_tag_t CMTagMakeWithOSTypeValue(u32 cat, u32 v) { cm_tag_t t = {cat, DT_OSTYPE, v}; return t; }
cm_tag_t CMTagMakeWithFlagsValue(u32 cat, u64 v) { cm_tag_t t = {cat, DT_FLAGS, v}; return t; }
/* os getters devolvem o valor guardado sem conferir o tipo, como no CoreMedia */
i64 CMTagGetSInt64Value(cm_tag_t t) { return (i64)t.value; }
double CMTagGetFloat64Value(cm_tag_t t) { double d; memcpy(&d, &t.value, 8); return d; }
u32 CMTagGetOSTypeValue(cm_tag_t t) { return (u32)t.value; }
u64 CMTagGetFlagsValue(cm_tag_t t) { return t.value; }
u32 CMTagGetValueDataType(cm_tag_t t) { return t.dataType; }
u8 CMTagHasSInt64Value(cm_tag_t t) { return t.dataType == DT_SINT64; }
u8 CMTagHasFloat64Value(cm_tag_t t) { return t.dataType == DT_FLOAT64; }
u8 CMTagHasOSTypeValue(cm_tag_t t) { return t.dataType == DT_OSTYPE; }
u8 CMTagHasFlagsValue(cm_tag_t t) { return t.dataType == DT_FLAGS; }
u8 CMTagEqualToTag(cm_tag_t a, cm_tag_t b) { return a.category == b.category && a.dataType == b.dataType && a.value == b.value; }
/* ordem: categoria, tipo do valor, valor (os inteiros com sinal comparam com sinal; Float64 como double) */
long CMTagCompare(cm_tag_t a, cm_tag_t b) {
    if (a.category != b.category) return a.category < b.category ? -1 : 1;
    if (a.dataType != b.dataType) return a.dataType < b.dataType ? -1 : 1;
    if (a.value == b.value) return 0;
    if (a.dataType == DT_SINT64) return (i64)a.value < (i64)b.value ? -1 : 1;
    if (a.dataType == DT_FLOAT64) {
        double x = CMTagGetFloat64Value(a), y = CMTagGetFloat64Value(b);
        if (x != y) return x < y ? -1 : 1;
    }
    return a.value < b.value ? -1 : 1;
}
u64 CMTagHash(cm_tag_t t) {
    /* FNV-1a dos 16 bytes */
    u64 h = 0xcbf29ce484222325ull;
    const u8 *p = (const u8 *)&t;
    for (int i = 0; i < 16; i++) { h ^= p[i]; h *= 0x100000001b3ull; }
    return h;
}

/* descrição: "{category:'vlay' value:5 <int64>}"; a tag inválida sai "{category:''{INVALID}" */
typedef struct { char *p; size_t n, cap; } sb_txt_t;
static void tput(sb_txt_t *b, const char *s) {
    size_t k = strlen(s);
    if (b->n + k + 1 > b->cap) {
        size_t c = b->cap ? b->cap * 2 : 128;
        while (c < b->n + k + 1) c *= 2;
        char *q = realloc(b->p, c);
        if (!q) return;
        b->p = q;
        b->cap = c;
    }
    memcpy(b->p + b->n, s, k + 1);
    b->n += k;
}
static void fcc4(char *o, u32 v) {
    for (int i = 0; i < 4; i++) o[i] = (char)(v >> (24 - 8 * i));
    o[4] = 0;
}
static void put_u64(char *o, u64 v, int hex) {
    char t[24];
    int k = 0;
    do { u32 d = (u32)(v % (hex ? 16 : 10)); t[k++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= hex ? 16 : 10; } while (v);
    for (int i = 0; i < k; i++) o[i] = t[k - 1 - i];
    o[k] = 0;
}
static void put_f2(char *o, double d) {
    /* duas casas, como "%.2f" */
    int neg = d < 0;
    if (neg) d = -d;
    u64 c = (u64)(d * 100.0 + 0.5);
    char ip[24];
    put_u64(ip, c / 100, 0);
    size_t k = 0;
    if (neg) o[k++] = '-';
    memcpy(o + k, ip, strlen(ip));
    k += strlen(ip);
    o[k++] = '.';
    o[k++] = (char)('0' + (int)(c / 10 % 10));
    o[k++] = (char)('0' + (int)(c % 10));
    o[k] = 0;
}
static void tag_text(sb_txt_t *b, cm_tag_t t) {
    char c[8], v[48];
    fcc4(c, t.category);
    if (t.category == 0 && t.dataType == DT_INVALID) { tput(b, "{category:''{INVALID}"); return; }
    tput(b, "{category:'");
    tput(b, c);
    tput(b, "' value:");
    switch (t.dataType) {
    case DT_SINT64:
        if ((i64)t.value < 0) { v[0] = '-'; put_u64(v + 1, (u64)0 - t.value, 0); } else put_u64(v, t.value, 0);
        tput(b, v); tput(b, " <int64>}");
        break;
    case DT_FLOAT64: put_f2(v, CMTagGetFloat64Value(t)); tput(b, v); tput(b, " <Flt64>}"); break;
    case DT_OSTYPE: fcc4(v + 1, (u32)t.value); v[0] = '\''; v[5] = '\''; v[6] = 0; tput(b, v); tput(b, " <OSType>}"); break;
    case DT_FLAGS: v[0] = '0'; v[1] = 'x'; put_u64(v + 2, t.value, 1); tput(b, v); tput(b, " <flags>}"); break;
    default: put_u64(v, t.value, 0); tput(b, v); tput(b, " <?>}"); break;
    }
}
id CMTagCopyDescription(void *a, cm_tag_t t) {
    (void)a;
    sb_txt_t b = {0, 0, 0};
    tag_text(&b, t);
    id s = b.p ? objc_retain(cx_str(b.p)) : 0;
    free(b.p);
    return s;
}
static id mdict(void) { return MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new"); }
static void dset(id d, const char *k, id v) { if (d && v) MSG(void, d, "setObject:forKey:", v, cx_str(k)); }
static id dget(id d, const char *k) { return d ? MSG(id, d, "objectForKey:", cx_str(k)) : 0; }
static id tag_dict(cm_tag_t t) {
    id d = mdict();
    dset(d, "category", cx_num_i(t.category));
    dset(d, "flags", cx_num_i(t.dataType));
    dset(d, "value", cx_num_i((i64)t.value));
    return d;
}
id CMTagCopyAsDictionary(cm_tag_t t, void *a) { (void)a; return tag_dict(t); }
static int tag_from_dict(id d, cm_tag_t *t) {
    id c = dget(d, "category"), f = dget(d, "flags"), v = dget(d, "value");
    if (!c || !f || !v) return 0;
    t->category = (u32)MSG0(i64, c, "longLongValue");
    t->dataType = (u32)MSG0(i64, f, "longLongValue");
    t->value = (u64)MSG0(i64, v, "longLongValue");
    return 1;
}
cm_tag_t CMTagMakeFromDictionary(id d) {
    cm_tag_t t;
    return d && tag_from_dict(d, &t) ? t : k_invalid;
}

/* ================================================================ objetos */
typedef struct { cx_class_t *isa; u32 kind; int mut; cm_tag_t *tags; long n, cap; volatile int lock; } tc_t;
typedef struct { cx_class_t *isa; u32 kind; long n; id *colls; id *bufs; } tbg_t;
enum { KIND_TC = 0x54430001, KIND_TBG = 0x54420001 };
static cx_class_t TC_c, TC_m, MTC_c, MTC_m, TBG_c, TBG_m;
static int tag_ready;
id CMTagCollectionCopyDescription(void *a, void *tc);
static id tc_desc(id s, SEL c) { (void)c; id d = CMTagCollectionCopyDescription(0, s); if (d) objc_release(d); return d; }
static void tc_dealloc(id s, SEL c) {
    free(((tc_t *)s)->tags);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static u64 tc_tid(id s, SEL c) { (void)s; (void)c; return 0x434D4109; }
static u64 tbg_tid(id s, SEL c) { (void)s; (void)c; return 0x434D410A; }
static tc_t *as_tc(void *p);
static BOOL tc_isequal(id s, SEL c, id o) {
    (void)c;
    tc_t *x = as_tc(s), *y = as_tc(o);
    if (!x || !y || x->n != y->n) return 0;
    for (long i = 0; i < x->n; i++) if (!CMTagEqualToTag(x->tags[i], y->tags[i])) return 0;
    return 1;
}
static u64 tc_hash(id s, SEL c) {
    (void)c;
    tc_t *x = as_tc(s);
    u64 h = 0;
    for (long i = 0; x && i < x->n; i++) h = h * 31 + CMTagHash(x->tags[i]);
    return h;
}
static void tbg_dealloc(id s, SEL c) {
    tbg_t *g = (tbg_t *)s;
    for (long i = 0; i < g->n; i++) { objc_release(g->colls[i]); objc_release(g->bufs[i]); }
    free(g->colls);
    free(g->bufs);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static void tag_ensure(void) {
    if (tag_ready) return;
    cx_objc_boot(0, 0);
    cx_class_t *ob = cx_class_named("NSObject");
    if (!ob) return;
    cx_define_class(&TC_c, &TC_m, "CMTagCollection", ob, (u32)(sizeof(tc_t) - sizeof(void *)));
    cx_define_class(&MTC_c, &MTC_m, "CMMutableTagCollection", &TC_c, 0);
    cx_add_method(&TC_c, "dealloc", (void *)tc_dealloc);
    cx_add_method(&TC_c, "_cfTypeID", (void *)tc_tid);
    cx_add_method(&TC_c, "description", (void *)tc_desc);
    cx_add_method(&TC_c, "isEqual:", (void *)tc_isequal);
    cx_add_method(&TC_c, "hash", (void *)tc_hash);
    cx_define_class(&TBG_c, &TBG_m, "CMTaggedBufferGroup", ob, (u32)(sizeof(tbg_t) - sizeof(void *)));
    cx_add_method(&TBG_c, "dealloc", (void *)tbg_dealloc);
    cx_add_method(&TBG_c, "_cfTypeID", (void *)tbg_tid);
    tag_ready = 1;
}
static tc_t *as_tc(void *p) {
    if (!p || ((u64)p & 7)) return 0;
    cx_class_t *k = *(cx_class_t **)p;
    return (k == &TC_c || k == &MTC_c) && ((tc_t *)p)->kind == KIND_TC ? (tc_t *)p : 0;
}
static tbg_t *as_tbg(void *p) {
    if (!p || ((u64)p & 7)) return 0;
    return *(cx_class_t **)p == &TBG_c && ((tbg_t *)p)->kind == KIND_TBG ? (tbg_t *)p : 0;
}
static tc_t *tc_new(int mut, long cap) {
    tag_ensure();
    tc_t *t = (tc_t *)cx_alloc_instance(mut ? &MTC_c : &TC_c);
    if (!t) return 0;
    t->kind = KIND_TC;
    t->mut = mut;
    if (cap > 0) { t->tags = malloc((size_t)cap * sizeof(cm_tag_t)); t->cap = t->tags ? cap : 0; }
    return t;
}
static void tlock(tc_t *t) { while (__atomic_exchange_n(&t->lock, 1, __ATOMIC_ACQUIRE)) {} }
static void tunlock(tc_t *t) { __atomic_store_n(&t->lock, 0, __ATOMIC_RELEASE); }
/* busca binária: posição de t ou onde entraria */
static long tc_find(tc_t *c, cm_tag_t t, int *found) {
    long lo = 0, hi = c->n;
    while (lo < hi) {
        long m = (lo + hi) / 2;
        long r = CMTagCompare(c->tags[m], t);
        if (r == 0) { *found = 1; return m; }
        if (r < 0) lo = m + 1; else hi = m;
    }
    *found = 0;
    return lo;
}
static int tc_insert(tc_t *c, cm_tag_t t) {
    int f;
    long at = tc_find(c, t, &f);
    if (f) return 0;
    if (c->n == c->cap) {
        long nc = c->cap ? c->cap * 2 : 8;
        cm_tag_t *q = realloc(c->tags, (size_t)nc * sizeof *q);
        if (!q) return TC_ALLOC;
        c->tags = q;
        c->cap = nc;
    }
    for (long i = c->n; i > at; i--) c->tags[i] = c->tags[i - 1];
    c->tags[at] = t;
    c->n++;
    return 0;
}
static int tc_contains(tc_t *c, cm_tag_t t) { int f; tc_find(c, t, &f); return f; }

/* ================================================================ CMTagCollection */
u64 CMTagCollectionGetTypeID(void) { return 0x434D4109; }
static int make(const cm_tag_t *tags, long n, int mut, void **out) {
    if (!out || n < 0 || (n && !tags)) return TC_PARAM;
    tc_t *c = tc_new(mut, n);
    if (!c) return TC_ALLOC;
    for (long i = 0; i < n; i++) if (tc_insert(c, tags[i])) { objc_release((id)c); return TC_ALLOC; }
    *out = c;
    return 0;
}
int CMTagCollectionCreate(void *a, const cm_tag_t *tags, long n, void **out) { (void)a; return make(tags, n, 0, out); }
int CMTagCollectionCreateMutable(void *a, long cap, void **out) {
    (void)a;
    if (!out || cap < 0) return TC_PARAM;
    tc_t *c = tc_new(1, cap);
    if (!c) return TC_ALLOC;
    *out = c;
    return 0;
}
int CMTagCollectionCreateCopy(void *tc, void *a, void **out) {
    (void)a;
    tc_t *c = as_tc(tc);
    if (!c) return TC_PARAM;
    return make(c->tags, c->n, 0, out);
}
int CMTagCollectionCreateMutableCopy(void *tc, void *a, void **out) {
    (void)a;
    tc_t *c = as_tc(tc);
    if (!c) return TC_PARAM;
    return make(c->tags, c->n, 1, out);
}
long CMTagCollectionGetCount(void *tc) { tc_t *c = as_tc(tc); return c ? c->n : 0; }
u8 CMTagCollectionIsEmpty(void *tc) { tc_t *c = as_tc(tc); return !c || c->n == 0; }
u8 CMTagCollectionContainsTag(void *tc, cm_tag_t t) { tc_t *c = as_tc(tc); return c && tc_contains(c, t); }
u8 CMTagCollectionContainsCategory(void *tc, u32 cat) {
    tc_t *c = as_tc(tc);
    for (long i = 0; c && i < c->n; i++) if (c->tags[i].category == cat) return 1;
    return 0;
}
long CMTagCollectionGetCountOfCategory(void *tc, u32 cat) {
    tc_t *c = as_tc(tc);
    long k = 0;
    for (long i = 0; c && i < c->n; i++) if (c->tags[i].category == cat) k++;
    return k;
}
u8 CMTagCollectionContainsSpecifiedTags(void *tc, const cm_tag_t *tags, long n) {
    tc_t *c = as_tc(tc);
    if (!c || (n && !tags)) return 0;
    for (long i = 0; i < n; i++) if (!tc_contains(c, tags[i])) return 0;
    return 1;
}
u8 CMTagCollectionContainsTagsOfCollection(void *tc, void *other) {
    tc_t *o = as_tc(other);
    return o && CMTagCollectionContainsSpecifiedTags(tc, o->tags, o->n);
}
/* copia até cap tags; se faltar espaço, copia o que cabe e devolve kCMTagCollectionError_ExhaustedBufferSize */
typedef u8 (*tag_filter_t)(cm_tag_t t, void *ctx);
static int get_tags(tc_t *c, cm_tag_t *buf, long cap, long *copied, int (*pick)(cm_tag_t, const void *), const void *pc,
                    tag_filter_t f, void *ctx) {
    long k = 0;
    int full = 0;
    for (long i = 0; i < c->n; i++) {
        cm_tag_t t = c->tags[i];
        if (pick && !pick(t, pc)) continue;
        if (f && !f(t, ctx)) continue;
        if (k >= cap) { full = 1; break; }
        buf[k++] = t;
    }
    if (copied) *copied = k;
    return full ? TC_SMALL : 0;
}
int CMTagCollectionGetTags(void *tc, cm_tag_t *buf, long cap, long *copied) {
    tc_t *c = as_tc(tc);
    if (!c || !buf || cap < 0) return TC_PARAM;
    return get_tags(c, buf, cap, copied, 0, 0, 0, 0);
}
static int pick_cat(cm_tag_t t, const void *p) { return t.category == *(const u32 *)p; }
int CMTagCollectionGetTagsWithCategory(void *tc, u32 cat, cm_tag_t *buf, long cap, long *copied) {
    tc_t *c = as_tc(tc);
    if (!c || !buf || cap < 0) return TC_PARAM;
    return get_tags(c, buf, cap, copied, pick_cat, &cat, 0, 0);
}
int CMTagCollectionGetTagsWithFilterFunction(void *tc, cm_tag_t *buf, long cap, long *copied, tag_filter_t f, void *ctx) {
    tc_t *c = as_tc(tc);
    if (!c || !buf || cap < 0 || !f) return TC_PARAM;
    return get_tags(c, buf, cap, copied, 0, 0, f, ctx);
}
long CMTagCollectionCountTagsWithFilterFunction(void *tc, tag_filter_t f, void *ctx) {
    tc_t *c = as_tc(tc);
    long k = 0;
    for (long i = 0; c && f && i < c->n; i++) if (f(c->tags[i], ctx)) k++;
    return k;
}
void CMTagCollectionApply(void *tc, void (*fn)(cm_tag_t t, void *ctx), void *ctx) {
    tc_t *c = as_tc(tc);
    for (long i = 0; c && fn && i < c->n; i++) fn(c->tags[i], ctx);
}
cm_tag_t CMTagCollectionApplyUntil(void *tc, tag_filter_t f, void *ctx) {
    tc_t *c = as_tc(tc);
    for (long i = 0; c && f && i < c->n; i++) if (f(c->tags[i], ctx)) return c->tags[i];
    return k_invalid;
}
int CMTagCollectionCopyTagsOfCategories(void *a, void *tc, const u32 *cats, long n, void **out) {
    (void)a;
    tc_t *c = as_tc(tc);
    if (!c || !out || n < 0 || (n && !cats)) return TC_PARAM;
    tc_t *r = tc_new(1, c->n);
    if (!r) return TC_ALLOC;
    for (long i = 0; i < c->n; i++)
        for (long j = 0; j < n; j++) if (c->tags[i].category == cats[j]) { tc_insert(r, c->tags[i]); break; }
    *out = r;
    return 0;
}
/* conjuntos: o resultado é mutável, como no CoreMedia */
enum { OP_UNION, OP_INTER, OP_DIFF, OP_XOR };
static int setop(void *x, void *y, int op, void **out) {
    tc_t *a = as_tc(x), *b = as_tc(y);
    if (!a || !b || !out) return TC_PARAM;
    tc_t *r = tc_new(1, a->n + b->n);
    if (!r) return TC_ALLOC;
    for (long i = 0; i < a->n; i++) {
        int inb = tc_contains(b, a->tags[i]);
        if (op == OP_UNION || (op == OP_INTER && inb) || ((op == OP_DIFF || op == OP_XOR) && !inb)) tc_insert(r, a->tags[i]);
    }
    for (long i = 0; i < b->n; i++) {
        int ina = tc_contains(a, b->tags[i]);
        if (op == OP_UNION || (op == OP_XOR && !ina)) tc_insert(r, b->tags[i]);
    }
    *out = r;
    return 0;
}
int CMTagCollectionCreateUnion(void *a, void *b, void **out) { return setop(a, b, OP_UNION, out); }
int CMTagCollectionCreateIntersection(void *a, void *b, void **out) { return setop(a, b, OP_INTER, out); }
int CMTagCollectionCreateDifference(void *a, void *b, void **out) { return setop(a, b, OP_DIFF, out); }
int CMTagCollectionCreateExclusiveOr(void *a, void *b, void **out) { return setop(a, b, OP_XOR, out); }
/* mutação: só na coleção mutável (kCMTagCollectionError_ParamErr na imutável) */
static tc_t *as_mut(void *tc) { tc_t *c = as_tc(tc); return c && c->mut ? c : 0; }
int CMTagCollectionAddTag(void *tc, cm_tag_t t) {
    tc_t *c = as_mut(tc);
    if (!c) return TC_PARAM;
    tlock(c);
    int rc = tc_insert(c, t);
    tunlock(c);
    return rc;
}
int CMTagCollectionAddTagsFromArray(void *tc, const cm_tag_t *tags, long n) {
    tc_t *c = as_mut(tc);
    if (!c || n < 0 || (n && !tags)) return TC_PARAM;
    tlock(c);
    int rc = 0;
    for (long i = 0; i < n && !rc; i++) rc = tc_insert(c, tags[i]);
    tunlock(c);
    return rc;
}
int CMTagCollectionAddTagsFromCollection(void *tc, void *other) {
    tc_t *o = as_tc(other);
    if (!o) return TC_PARAM;
    return CMTagCollectionAddTagsFromArray(tc, o->tags, o->n);
}
int CMTagCollectionRemoveTag(void *tc, cm_tag_t t) {
    tc_t *c = as_mut(tc);
    if (!c) return TC_PARAM;
    tlock(c);
    int f;
    long at = tc_find(c, t, &f);
    if (f) { for (long i = at; i + 1 < c->n; i++) c->tags[i] = c->tags[i + 1]; c->n--; }
    tunlock(c);
    return f ? 0 : TC_NOTFOUND;
}
int CMTagCollectionRemoveAllTags(void *tc) {
    tc_t *c = as_mut(tc);
    if (!c) return TC_PARAM;
    c->n = 0;
    return 0;
}
int CMTagCollectionRemoveAllTagsOfCategory(void *tc, u32 cat) {
    tc_t *c = as_mut(tc);
    if (!c) return TC_PARAM;
    tlock(c);
    long k = 0;
    for (long i = 0; i < c->n; i++) if (c->tags[i].category != cat) c->tags[k++] = c->tags[i];
    c->n = k;
    tunlock(c);
    return 0;
}
id CMTagCollectionCopyDescription(void *a, void *tc) {
    (void)a;
    tc_t *c = as_tc(tc);
    if (!c) return 0;
    sb_txt_t b = {0, 0, 0};
    tput(&b, c->mut ? "CMMutableTagCollection{\n" : "CMTagCollection{\n");
    for (long i = 0; i < c->n; i++) { tag_text(&b, c->tags[i]); tput(&b, "\n"); }
    tput(&b, "}");
    id s = b.p ? objc_retain(cx_str(b.p)) : 0;
    free(b.p);
    return s;
}
id CMTagCollectionCopyAsDictionary(void *tc, void *a) {
    (void)a;
    tc_t *c = as_tc(tc);
    if (!c) return 0;
    id arr = MSG0(id, (id)cx_class_named("NSMutableArray"), "new"), d = mdict();
    for (long i = 0; arr && i < c->n; i++) MSG(void, arr, "addObject:", tag_dict(c->tags[i]));
    dset(d, "tags", arr);
    return d;
}
int CMTagCollectionCreateFromDictionary(id dict, void *a, void **out) {
    (void)a;
    if (!dict || !out) return TC_PARAM;
    id arr = dget(dict, "tags");
    if (!arr) return TC_DICT;
    u64 n = MSG0(u64, arr, "count");
    tc_t *c = tc_new(0, (long)n);
    if (!c) return TC_ALLOC;
    for (u64 i = 0; i < n; i++) {
        cm_tag_t t;
        if (!tag_from_dict(MSG(id, arr, "objectAtIndex:", i), &t)) { objc_release((id)c); return TC_DICT; }
        tc_insert(c, t);
    }
    *out = c;
    return 0;
}
static void be32(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }
static u32 rd32(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
id CMTagCollectionCopyAsData(void *tc, void *a) {
    (void)a;
    tc_t *c = as_tc(tc);
    if (!c) return 0;
    size_t n = 8 + 20 + 16 + (size_t)c->n * 16;
    u8 *p = malloc(n);
    if (!p) return 0;
    be32(p, (u32)n); memcpy(p + 4, "tgco", 4);
    be32(p + 8, 20); memcpy(p + 12, "tgin", 4); be32(p + 16, 0); memcpy(p + 20, "tag coll", 8);
    be32(p + 28, 16 + (u32)c->n * 16); memcpy(p + 32, "tgli", 4); be32(p + 36, 0); be32(p + 40, (u32)c->n);
    for (long i = 0; i < c->n; i++) {
        u8 *e = p + 44 + i * 16;
        be32(e, c->tags[i].category); be32(e + 4, c->tags[i].dataType);
        be32(e + 8, (u32)(c->tags[i].value >> 32)); be32(e + 12, (u32)c->tags[i].value);
    }
    id d = CFDataCreate(0, p, (long)n);
    free(p);
    return d;
}
int CMTagCollectionCreateFromData(id data, void *a, void **out) {
    (void)a;
    if (!data || !out) return TC_PARAM;
    const u8 *p = CFDataGetBytePtr(data);
    size_t n = (size_t)CFDataGetLength(data);
    if (n < 8 || rd32(p) > n || rd32(p) < 8 || memcmp(p + 4, "tgco", 4)) return TC_DATA;
    size_t end = rd32(p), at = 8;
    const u8 *list = 0;
    size_t list_n = 0;
    while (at + 8 <= end) {
        u32 sz = rd32(p + at);
        if (sz < 8 || sz > end - at) return TC_DATA;
        if (!memcmp(p + at + 4, "tgin", 4) && sz >= 12 && rd32(p + at + 8) != 0) return TC_VERSION;
        if (!memcmp(p + at + 4, "tgli", 4)) { list = p + at + 8; list_n = sz - 8; }
        at += sz;
    }
    if (!list || list_n < 8) return TC_DATA;
    u32 cnt = rd32(list + 4);
    if ((size_t)cnt * 16 > list_n - 8) return TC_DATA;
    tc_t *c = tc_new(0, cnt);
    if (!c) return TC_ALLOC;
    for (u32 i = 0; i < cnt; i++) {
        const u8 *e = list + 8 + i * 16;
        cm_tag_t t = {rd32(e), rd32(e + 4), ((u64)rd32(e + 8) << 32) | rd32(e + 12)};
        tc_insert(c, t);
    }
    *out = c;
    return 0;
}

/* ================================================================ CMTaggedBufferGroup */
u64 CMTaggedBufferGroupGetTypeID(void) { return 0x434D410A; }
static int is_sb(id o) { return cx_cm_as_sb(o) != 0; }
static tbg_t *tbg_new(long n) {
    tag_ensure();
    tbg_t *g = (tbg_t *)cx_alloc_instance(&TBG_c);
    if (!g) return 0;
    g->kind = KIND_TBG;
    g->colls = calloc((size_t)(n ? n : 1), sizeof(id));
    g->bufs = calloc((size_t)(n ? n : 1), sizeof(id));
    if (!g->colls || !g->bufs) { objc_release((id)g); return 0; }
    return g;
}
/* cada buffer é um CVPixelBuffer ou um CMSampleBuffer, com a sua coleção de tags na mesma posição */
int CMTaggedBufferGroupCreate(void *a, id colls, id bufs, void **out) {
    (void)a;
    if (!colls || !bufs || !out) return TBG_PARAM;
    u64 n = MSG0(u64, colls, "count");
    if (!n || n != MSG0(u64, bufs, "count")) return TBG_PARAM;
    for (u64 i = 0; i < n; i++) if (!as_tc(MSG(id, colls, "objectAtIndex:", i)) || !MSG(id, bufs, "objectAtIndex:", i)) return TBG_PARAM;
    tbg_t *g = tbg_new((long)n);
    if (!g) return TBG_ALLOC;
    for (u64 i = 0; i < n; i++) {
        g->colls[i] = objc_retain(MSG(id, colls, "objectAtIndex:", i));
        g->bufs[i] = objc_retain(MSG(id, bufs, "objectAtIndex:", i));
        g->n++;
    }
    *out = g;
    return 0;
}
int CMTaggedBufferGroupCreateCombined(void *a, id groups, void **out) {
    (void)a;
    if (!groups || !out) return TBG_PARAM;
    u64 ng = MSG0(u64, groups, "count");
    long total = 0;
    for (u64 i = 0; i < ng; i++) {
        tbg_t *g = as_tbg(MSG(id, groups, "objectAtIndex:", i));
        if (!g) return TBG_PARAM;
        total += g->n;
    }
    if (!total) return TBG_PARAM;
    tbg_t *r = tbg_new(total);
    if (!r) return TBG_ALLOC;
    for (u64 i = 0; i < ng; i++) {
        tbg_t *g = as_tbg(MSG(id, groups, "objectAtIndex:", i));
        for (long j = 0; j < g->n; j++) {
            r->colls[r->n] = objc_retain(g->colls[j]);
            r->bufs[r->n] = objc_retain(g->bufs[j]);
            r->n++;
        }
    }
    *out = r;
    return 0;
}
long CMTaggedBufferGroupGetCount(void *grp) { tbg_t *g = as_tbg(grp); return g ? g->n : 0; }
void *CMTaggedBufferGroupGetTagCollectionAtIndex(void *grp, long i) {
    tbg_t *g = as_tbg(grp);
    return g && i >= 0 && i < g->n ? g->colls[i] : 0;
}
void *CMTaggedBufferGroupGetCVPixelBufferAtIndex(void *grp, long i) {
    tbg_t *g = as_tbg(grp);
    return g && i >= 0 && i < g->n && !is_sb(g->bufs[i]) ? g->bufs[i] : 0;
}
void *CMTaggedBufferGroupGetCMSampleBufferAtIndex(void *grp, long i) {
    tbg_t *g = as_tbg(grp);
    return g && i >= 0 && i < g->n && is_sb(g->bufs[i]) ? g->bufs[i] : 0;
}
/* a busca só aceita uma correspondência: com zero ou mais de uma devolve NULL (o índice da última vista) */
static void *find_one(tbg_t *g, const cm_tag_t *tags, long nt, int want_sb, long *index) {
    long hit = -1, cnt = 0;
    for (long i = 0; g && i < g->n; i++) {
        if (!CMTagCollectionContainsSpecifiedTags(g->colls[i], tags, nt)) continue;
        cnt++;
        hit = i;
    }
    if (index && hit >= 0) *index = hit;
    if (cnt != 1 || is_sb(g->bufs[hit]) != want_sb) return 0;
    return g->bufs[hit];
}
void *CMTaggedBufferGroupGetCVPixelBufferForTag(void *grp, cm_tag_t t, long *index) { return find_one(as_tbg(grp), &t, 1, 0, index); }
void *CMTaggedBufferGroupGetCMSampleBufferForTag(void *grp, cm_tag_t t, long *index) { return find_one(as_tbg(grp), &t, 1, 1, index); }
void *CMTaggedBufferGroupGetCVPixelBufferForTagCollection(void *grp, void *tc, long *index) {
    tc_t *c = as_tc(tc);
    return c ? find_one(as_tbg(grp), c->tags, c->n, 0, index) : 0;
}
void *CMTaggedBufferGroupGetCMSampleBufferForTagCollection(void *grp, void *tc, long *index) {
    tc_t *c = as_tc(tc);
    return c ? find_one(as_tbg(grp), c->tags, c->n, 1, index) : 0;
}
long CMTaggedBufferGroupGetNumberOfMatchesForTagCollection(void *grp, void *tc) {
    tbg_t *g = as_tbg(grp);
    tc_t *c = as_tc(tc);
    long k = 0;
    for (long i = 0; g && c && i < g->n; i++) if (CMTagCollectionContainsSpecifiedTags(g->colls[i], c->tags, c->n)) k++;
    return k;
}

/* formato 'tbgr': guarda as coleções do grupo em ordem; casa com outro grupo de mesmas coleções e mesmo tipo de
 * buffer em cada posição */
#define TBGR 0x74626772u
int CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroupWithExtensions(void *a, void *grp, id ext, void **out) {
    (void)a;
    tbg_t *g = as_tbg(grp);
    if (!g || !out) return TBG_PARAM;
    fd_t *f = cx_cm_fd_new(TBGR, TBGR);
    if (!f) return TBG_ALLOC;
    id arr = MSG0(id, (id)cx_class_named("NSMutableArray"), "new");
    for (long i = 0; arr && i < g->n; i++) {
        MSG(void, arr, "addObject:", g->colls[i]);
        MSG(void, arr, "addObject:", cx_num_i(is_sb(g->bufs[i])));
    }
    f->tags = arr;
    if (ext && f->ext) MSG(void, f->ext, "addEntriesFromDictionary:", ext);
    *out = f;
    return 0;
}
int CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(void *a, void *grp, void **out) {
    return CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroupWithExtensions(a, grp, 0, out);
}
u8 CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(void *desc, void *grp) {
    fd_t *f = cx_cm_as_fd(desc);
    tbg_t *g = as_tbg(grp);
    if (!f || !g || f->media != TBGR || !f->tags) return 0;
    if ((long)MSG0(u64, f->tags, "count") != 2 * g->n) return 0;
    for (long i = 0; i < g->n; i++) {
        if (!tc_isequal(MSG(id, f->tags, "objectAtIndex:", (u64)(2 * i)), 0, g->colls[i])) return 0;
        if (MSG0(i64, MSG(id, f->tags, "objectAtIndex:", (u64)(2 * i + 1)), "longLongValue") != is_sb(g->bufs[i])) return 0;
    }
    return 1;
}
/* um sample buffer de uma amostra que leva o grupo (sem bloco de dados nem image buffer) */
int CMSampleBufferCreateForTaggedBufferGroup(void *a, void *grp, cm_time_t pts, cm_time_t dur, void *desc, void **out) {
    (void)a;
    tbg_t *g = as_tbg(grp);
    if (!g || !out || !desc) return -12731;              /* kCMSampleBufferError_RequiredParameterMissing */
    if (!CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(desc, grp)) return -12743; /* InvalidMediaFormat */
    cm_timing_t t = {dur, pts, {0, 0, 0, 0}};
    int rc = CMSampleBufferCreate(0, 0, 1, 0, 0, desc, 1, 1, &t, 0, 0, out);
    if (rc) return rc;
    sb_t *s = cx_cm_as_sb(*out);
    if (s) s->tbg = objc_retain((id)g);
    return 0;
}
void *CMSampleBufferGetTaggedBufferGroup(void *sbuf) {
    sb_t *s = cx_cm_as_sb(sbuf);
    return s ? (void *)s->tbg : 0;
}
/* coleções de tags de uma descrição de vídeo: para vídeo estéreo (HasLeftStereoEyeView / HasRightStereoEyeView),
 * uma coleção por olho com o tipo de mídia, o olho e o id da camada; sem visão estéreo, kCMFormatDescriptionError_
 * InvalidParameter, como o CoreMedia faz com uma descrição de vídeo comum */
int CMVideoFormatDescriptionCopyTagCollectionArray(void *desc, id *out) {
    fd_t *f = cx_cm_as_fd(desc);
    if (!f || !out) return FD_PARAM;
    *out = 0;
    if (f->media != 0x76696465 /* vide */ || !f->ext) return FD_PARAM;
    id l = dget(f->ext, "HasLeftStereoEyeView"), r = dget(f->ext, "HasRightStereoEyeView");
    int hl = l && MSG0(BOOL, l, "boolValue"), hr = r && MSG0(BOOL, r, "boolValue");
    if (!hl && !hr) return FD_PARAM;
    id arr = MSG0(id, (id)cx_class_named("NSMutableArray"), "new");
    if (!arr) return -12711;
    i64 layer = 0;
    for (int eye = 0; eye < 2; eye++) {
        if (!(eye ? hr : hl)) continue;
        cm_tag_t tags[3] = {CMTagMakeWithOSTypeValue(0x6D646961 /* mdia */, 0x76696465),
                            CMTagMakeWithFlagsValue(0x65796573 /* eyes */, eye ? 2 : 1),
                            CMTagMakeWithSInt64Value(0x766C6179 /* vlay */, layer++)};
        void *c = 0;
        if (CMTagCollectionCreate(0, tags, 3, &c)) { objc_release(arr); return -12711; }
        MSG(void, arr, "addObject:", (id)c);
        objc_release((id)c);
    }
    *out = arr;
    return 0;
}
