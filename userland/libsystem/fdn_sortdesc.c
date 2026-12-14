/*
 * mOS libSystem — NSSortDescriptor completo, por cima da classe de foundation_more.c (o símbolo OBJC_CLASS_$_ é de
 * lá; o último cx_add_method de um seletor vale): chave como caminho (valueForKeyPath:, nil = o próprio objeto),
 * seletor de comparação (compare:, caseInsensitiveCompare:, localizedStandardCompare:...) ou bloco comparador,
 * reversedSortDescriptor, isEqual:/hash e a description do macOS, "(chave, ascending, NO, compare:)".
 * nil e NSNull ficam antes de qualquer valor no crescente (conferido no macOS).
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
const char *sel_getName(SEL s);

typedef struct { cx_class_t *isa; id key; SEL sel; void *blk; long asc; } sd_t;
#define SD(o) ((sd_t *)(o))
static id cls(const char *n) { return (id)cx_class_named(n); }
static void *blk_invoke(void *b) { return *(void **)((u8 *)b + 16); }

static id sd_init_all(id s, id key, BOOL asc, SEL sel, void *blk) {
    if (!s) return 0;
    SD(s)->key = key ? MSG0(id, key, "copy") : 0;
    SD(s)->asc = asc ? 1 : 0;
    SD(s)->sel = blk ? 0 : (sel ? sel : sel_registerName("compare:"));
    SD(s)->blk = blk ? _Block_copy(blk) : 0;
    return s;
}
static id i_key_asc(id s, SEL c, id key, BOOL asc) { (void)c; return sd_init_all(s, key, asc, 0, 0); }
static id i_key_asc_sel(id s, SEL c, id key, BOOL asc, SEL sel) { (void)c; return sd_init_all(s, key, asc, sel, 0); }
static id i_key_asc_cmp(id s, SEL c, id key, BOOL asc, void *blk) { (void)c; return sd_init_all(s, key, asc, 0, blk); }
static id new_of(id k) { return MSG0(id, k, "alloc"); }
static id c_key_asc(id k, SEL c, id key, BOOL asc) { (void)c; return objc_autorelease(sd_init_all(new_of(k), key, asc, 0, 0)); }
static id c_key_asc_sel(id k, SEL c, id key, BOOL asc, SEL sel) { (void)c; return objc_autorelease(sd_init_all(new_of(k), key, asc, sel, 0)); }
static id c_key_asc_cmp(id k, SEL c, id key, BOOL asc, void *blk) { (void)c; return objc_autorelease(sd_init_all(new_of(k), key, asc, 0, blk)); }

static id g_key(id s, SEL c) { (void)c; return SD(s)->key; }
static BOOL g_asc(id s, SEL c) { (void)c; return SD(s)->asc ? YES : NO; }
static SEL g_sel(id s, SEL c) { (void)c; return SD(s)->sel; }
static void *g_cmp(id s, SEL c) { (void)c; return SD(s)->blk; }
static void allow(id s, SEL c) { (void)s; (void)c; }

static int is_none(id v) { return !v || v == MSG0(id, cls("NSNull"), "null"); }
static long sd_compare(id s, SEL c, id a, id b) {
    (void)c;
    id k = SD(s)->key;
    id va = k ? (a ? MSG(id, a, "valueForKeyPath:", k) : 0) : a;
    id vb = k ? (b ? MSG(id, b, "valueForKeyPath:", k) : 0) : b;
    long r;
    int na = is_none(va), nb = is_none(vb);
    if (na || nb) r = na && nb ? 0 : na ? -1 : 1;
    else if (SD(s)->blk) r = ((long (*)(void *, id, id))blk_invoke(SD(s)->blk))(SD(s)->blk, va, vb);
    else r = ((long (*)(id, SEL, id))objc_msgSend)(va, SD(s)->sel, vb);
    r = r < 0 ? -1 : r > 0;
    return SD(s)->asc ? r : -r;
}
static id sd_reversed(id s, SEL c) {
    (void)c;
    id o = new_of((id)s->isa);
    return objc_autorelease(sd_init_all(o, SD(s)->key, SD(s)->asc ? NO : YES, SD(s)->sel, SD(s)->blk));
}
static id sd_copy(id s, SEL c) { (void)c; return objc_retain(s); }
static id sd_copy_zone(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }
static BOOL sd_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !cx_is_subclass(o->isa, cx_class_named("NSSortDescriptor"))) return NO;
    sd_t *x = SD(s), *y = SD(o);
    if (x->asc != y->asc || x->sel != y->sel || x->blk != y->blk) return NO;
    if (x->key == y->key) return YES;
    return x->key && y->key && MSG(BOOL, x->key, "isEqualToString:", y->key);
}
static u64 sd_hash(id s, SEL c) { (void)c; return (SD(s)->key ? MSG0(u64, SD(s)->key, "hash") : 0) ^ (u64)SD(s)->asc; }
static id sd_desc(id s, SEL c) {
    (void)c;
    char b[400];
    const char *k = SD(s)->key ? cx_cstr(SD(s)->key) : "";
    if (SD(s)->blk) snprintf(b, sizeof b, "(%s, %s, NO, BLOCK(%p))", k, SD(s)->asc ? "ascending" : "descending", SD(s)->blk);
    else snprintf(b, sizeof b, "(%s, %s, NO, %s)", k, SD(s)->asc ? "ascending" : "descending", SD(s)->sel ? sel_getName(SD(s)->sel) : "compare:");
    return cx_str(b);
}
static IMP obj_dealloc;
static void sd_dealloc(id s, SEL c) {
    if (SD(s)->key) objc_release(SD(s)->key);
    if (SD(s)->blk) _Block_release(SD(s)->blk);
    SD(s)->key = 0; SD(s)->blk = 0;
    if (obj_dealloc) ((void (*)(id, SEL))obj_dealloc)(s, c);
}
static id sd_init(id s, SEL c) { (void)c; return sd_init_all(s, 0, YES, 0, 0); }

void cx_fdn_sortdesc_init(void) {
    cx_class_t *k = cx_class_named("NSSortDescriptor"), *ob = cx_class_named("NSObject");
    if (!k || !ob || cx_instance_size(k) < sizeof(sd_t)) return;
    obj_dealloc = cx_lookup(ob, sel_registerName("dealloc"));
#define M(s, f) cx_add_method(k, s, (void *)(f))
#define CM(s, f) cx_add_cmethod(k, s, (void *)(f))
    CM("sortDescriptorWithKey:ascending:", c_key_asc); CM("sortDescriptorWithKey:ascending:selector:", c_key_asc_sel);
    CM("sortDescriptorWithKey:ascending:comparator:", c_key_asc_cmp);
    M("init", sd_init);
    M("initWithKey:ascending:", i_key_asc); M("initWithKey:ascending:selector:", i_key_asc_sel);
    M("initWithKey:ascending:comparator:", i_key_asc_cmp);
    M("key", g_key); M("ascending", g_asc); M("selector", g_sel); M("comparator", g_cmp); M("allowEvaluation", allow);
    M("compareObject:toObject:", sd_compare); M("reversedSortDescriptor", sd_reversed);
    M("copy", sd_copy); M("copyWithZone:", sd_copy_zone); M("isEqual:", sd_equal); M("hash", sd_hash);
    M("description", sd_desc); M("dealloc", sd_dealloc);
#undef M
#undef CM
}
