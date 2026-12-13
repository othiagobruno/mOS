/*
 * mOS libSystem — a API C do NSHashTable (NSHashTable.h): NSCreateHashTable[WithZone], NSHashGet/Insert/
 * InsertIfAbsent/Remove, contagem, comparação, cópia, enumeração (NSHashEnumerator), NSAllHashTableObjects,
 * NSStringFromHashTable e os conjuntos de callbacks públicos (NSObjectHashCallBacks, NSNonRetainedObject…,
 * NSNonOwnedPointer…, NSOwnedPointer…, NSOwnedObjectIdentity…, NSPointerToStruct…, NSInteger… e o NSInt… antigo).
 * Também os callbacks antigos de NSMapTable NSIntMapKeyCallBacks/NSIntMapValueCallBacks (iguais aos NSInteger…).
 *
 * A tabela C é um objeto (isa __NSCHashTable) com o vetor de ponteiros e os callbacks, como a NSMapTable C de
 * fdn_cfextra.c; NSFreeHashTable é um release. Um NSHashTable de Objective-C (foundation_more.c) também é aceito
 * pelas funções: no macOS a API C e a classe são o mesmo objeto, então aqui as funções caem nos métodos
 * (member:, addObject:, removeObject:, count, allObjects).
 *
 * Semântica do macOS: NSHashInsert substitui um membro igual (soltando o antigo pelo release do callback);
 * NSHashInsertIfAbsent devolve o membro existente ou NULL depois de inserir; NSHashInsertKnownAbsent (em
 * foundation_more.c, que chama cx_nshash_insert_known_absent) lança NSInvalidArgumentException se já existe;
 * NULL não é um membro válido.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
void cx_object_free(id o);

typedef struct {
    u64 (*hash)(void *table, const void *);
    BOOL (*isEqual)(void *table, const void *, const void *);
    void (*retain)(void *table, const void *);
    void (*release)(void *table, void *);
    id (*describe)(void *table, const void *);
} nshash_cb;
/* as mesmas estruturas de NSMapTable de fdn_cfextra.c (NSMapTableKeyCallBacks/NSMapTableValueCallBacks) */
typedef struct {
    u64 (*hash)(void *table, const void *);
    BOOL (*isEqual)(void *table, const void *, const void *);
    void (*retain)(void *table, const void *);
    void (*release)(void *table, void *);
    id (*describe)(void *table, const void *);
    const void *notAKeyMarker;
} nsmapk_cb;
typedef struct {
    void (*retain)(void *table, const void *);
    void (*release)(void *table, void *);
    id (*describe)(void *table, const void *);
} nsmapv_cb;

typedef struct {
    cx_class_t *isa;
    nshash_cb cb;
    const void **items;
    u64 *hs;
    u64 n, cap;
} htab_t;
typedef struct { void *t; u64 i; void *bs; } nshash_enum;   /* NSHashEnumerator: 3 palavras */

static cx_class_t ht_c, ht_m;
static id cls(const char *n) { return (id)cx_class_named(n); }

/* ---------------------------------------------------------------- callbacks */
static u64 cb_ptr_hash(void *t, const void *p) { (void)t; return (u64)p >> 3; }
static BOOL cb_ptr_eq(void *t, const void *a, const void *b) { (void)t; return a == b; }
static u64 cb_int_hash(void *t, const void *p) { (void)t; return (u64)p; }
static u64 cb_obj_hash(void *t, const void *p) { (void)t; return p ? MSG0(u64, (id)p, "hash") : 0; }
static BOOL cb_obj_eq(void *t, const void *a, const void *b) { (void)t; return a == b || (a && b && MSG(BOOL, (id)a, "isEqual:", (id)b)); }
static void cb_obj_ret(void *t, const void *p) { (void)t; if (p) objc_retain((id)p); }
static void cb_obj_rel(void *t, void *p) { (void)t; if (p) objc_release((id)p); }
static void cb_free(void *t, void *p) { (void)t; free(p); }
static id cb_obj_desc(void *t, const void *p) { (void)t; return p ? MSG0(id, (id)p, "description") : cx_str("(null)"); }
static id cb_ptr_desc(void *t, const void *p) { (void)t; char b[32]; snprintf(b, sizeof b, "%p", p); return cx_str(b); }
static id cb_int_desc(void *t, const void *p) { (void)t; char b[32]; snprintf(b, sizeof b, "%ld", (long)p); return cx_str(b); }
/* NSPointerToStructHashCallBacks: ponteiro para struct cujo primeiro campo é um int (hash e igualdade por ele) */
static u64 cb_struct_hash(void *t, const void *p) { (void)t; return p ? (u64)(u32) * (const int *)p : 0; }
static BOOL cb_struct_eq(void *t, const void *a, const void *b) { (void)t; return a == b || (a && b && *(const int *)a == *(const int *)b); }

const nshash_cb NSIntegerHashCallBacks = { cb_int_hash, cb_ptr_eq, 0, 0, cb_int_desc };
const nshash_cb NSIntHashCallBacks = { cb_int_hash, cb_ptr_eq, 0, 0, cb_int_desc };
const nshash_cb NSNonOwnedPointerHashCallBacks = { cb_ptr_hash, cb_ptr_eq, 0, 0, cb_ptr_desc };
const nshash_cb NSNonRetainedObjectHashCallBacks = { cb_obj_hash, cb_obj_eq, 0, 0, cb_obj_desc };
const nshash_cb NSObjectHashCallBacks = { cb_obj_hash, cb_obj_eq, cb_obj_ret, cb_obj_rel, cb_obj_desc };
const nshash_cb NSOwnedObjectIdentityHashCallBacks = { cb_ptr_hash, cb_ptr_eq, cb_obj_ret, cb_obj_rel, cb_obj_desc };
const nshash_cb NSOwnedPointerHashCallBacks = { cb_ptr_hash, cb_ptr_eq, 0, cb_free, cb_ptr_desc };
const nshash_cb NSPointerToStructHashCallBacks = { cb_struct_hash, cb_struct_eq, 0, cb_free, cb_ptr_desc };
/* NSMapTable antigos (NSIntMap…, obsoletos desde o 10.5): os mesmos de NSIntegerMapKeyCallBacks/ValueCallBacks */
const nsmapk_cb NSIntMapKeyCallBacks = { cb_int_hash, cb_ptr_eq, 0, 0, cb_int_desc, 0 };
const nsmapv_cb NSIntMapValueCallBacks = { 0, 0, cb_int_desc };

/* ---------------------------------------------------------------- a tabela */
static void ht_dealloc(id self, SEL c);
static u64 ht_count_m(id self, SEL c) { (void)c; return ((htab_t *)self)->n; }
static void ensure_class(void) {
    static volatile int st;
    if (st == 2) return;
    if (__sync_bool_compare_and_swap(&st, 0, 1)) {
        cx_define_class(&ht_c, &ht_m, "__NSCHashTable", cx_class_named("NSObject"), (u32)(sizeof(htab_t) - 8));
        cx_add_method(&ht_c, "dealloc", (void *)ht_dealloc);
        cx_add_method(&ht_c, "count", (void *)ht_count_m);
        st = 2;
    } else while (st != 2) { }
}
static int is_ht(const void *p) { return p && ht_c.isa && cx_is_subclass(*(cx_class_t **)p, &ht_c); }
static u64 h_of(htab_t *t, const void *p) { return t->cb.hash ? t->cb.hash(t, p) : (u64)p >> 3; }
static int eq_of(htab_t *t, const void *a, const void *b) { return a == b || (t->cb.isEqual && t->cb.isEqual(t, a, b)); }
static long find(htab_t *t, const void *p) {
    u64 h = h_of(t, p);
    for (u64 i = 0; i < t->n; i++) if (t->hs[i] == h && eq_of(t, t->items[i], p)) return (long)i;
    return -1;
}
static void grow(htab_t *t) {
    if (t->n < t->cap) return;
    t->cap = t->cap ? t->cap * 2 : 16;
    t->items = realloc(t->items, t->cap * sizeof(void *));
    t->hs = realloc(t->hs, t->cap * 8);
}
static void add_new(htab_t *t, const void *p) {
    grow(t);
    if (t->cb.retain) t->cb.retain(t, p);
    t->items[t->n] = p; t->hs[t->n] = h_of(t, p); t->n++;
}
static void del_at(htab_t *t, u64 i) {
    const void *p = t->items[i];
    t->n--;
    t->items[i] = t->items[t->n]; t->hs[i] = t->hs[t->n];
    if (t->cb.release) t->cb.release(t, (void *)p);
}
static void raise_arg(const char *why) {
    id e = MSG(id, cls("NSException"), "exceptionWithName:reason:userInfo:", cx_str("NSInvalidArgumentException"), cx_str(why), (id)0);
    MSG0(void, e, "raise");
}

void *NSCreateHashTableWithZone(nshash_cb cb, u64 capacity, void *zone) {
    (void)zone;
    ensure_class();
    htab_t *t = (htab_t *)cx_alloc_instance(&ht_c);
    t->cb = cb;
    if (capacity) { t->cap = capacity; t->items = malloc(capacity * sizeof(void *)); t->hs = malloc(capacity * 8); }
    return t;
}
void *NSCreateHashTable(nshash_cb cb, u64 capacity) { return NSCreateHashTableWithZone(cb, capacity, 0); }
void NSResetHashTable(void *p) {
    if (!p) return;
    if (!is_ht(p)) { MSG0(void, (id)p, "removeAllObjects"); return; }
    htab_t *t = p;
    while (t->n) del_at(t, t->n - 1);
}
void NSFreeHashTable(void *p) { if (p) objc_release((id)p); }
static void ht_dealloc(id self, SEL c) {
    (void)c;
    htab_t *t = (htab_t *)self;
    NSResetHashTable(t);
    free(t->items); free(t->hs);
    cx_object_free(self);
}
u64 NSCountHashTable(void *p) { return !p ? 0 : is_ht(p) ? ((htab_t *)p)->n : MSG0(u64, (id)p, "count"); }
void *NSHashGet(void *p, const void *ptr) {
    if (!p || !ptr) return 0;
    if (!is_ht(p)) return MSG(id, (id)p, "member:", (id)ptr);
    htab_t *t = p;
    long i = find(t, ptr);
    return i >= 0 ? (void *)t->items[i] : 0;
}
void NSHashInsert(void *p, const void *ptr) {
    if (!p) return;
    if (!ptr) raise_arg("*** NSHashInsert(): attempt to insert NULL pointer");
    if (!is_ht(p)) { MSG(void, (id)p, "addObject:", (id)ptr); return; }
    htab_t *t = p;
    long i = find(t, ptr);
    if (i >= 0) {
        const void *old = t->items[i];
        if (old == ptr) return;
        if (t->cb.retain) t->cb.retain(t, ptr);
        t->items[i] = ptr; t->hs[i] = h_of(t, ptr);
        if (t->cb.release) t->cb.release(t, (void *)old);
        return;
    }
    add_new(t, ptr);
}
void *NSHashInsertIfAbsent(void *p, const void *ptr) {
    if (!p) return 0;
    if (!ptr) raise_arg("*** NSHashInsertIfAbsent(): attempt to insert NULL pointer");
    if (!is_ht(p)) {
        id m = MSG(id, (id)p, "member:", (id)ptr);
        if (m) return m;
        MSG(void, (id)p, "addObject:", (id)ptr);
        return 0;
    }
    htab_t *t = p;
    long i = find(t, ptr);
    if (i >= 0) return (void *)t->items[i];
    add_new(t, ptr);
    return 0;
}
/* chamado por NSHashInsertKnownAbsent/NSHashRemove (foundation_more.c) quando a tabela não é a interna dele */
void *cx_nshash_insert_known_absent(void *p, const void *ptr) {
    if (!p) return 0;
    if (!ptr) raise_arg("*** NSHashInsertKnownAbsent(): attempt to insert NULL pointer");
    if (!is_ht(p)) {
        if (MSG(id, (id)p, "member:", (id)ptr)) raise_arg("*** NSHashInsertKnownAbsent(): item not absent");
        MSG(void, (id)p, "addObject:", (id)ptr);
        return (void *)ptr;
    }
    htab_t *t = p;
    if (find(t, ptr) >= 0) raise_arg("*** NSHashInsertKnownAbsent(): item not absent");
    add_new(t, ptr);
    return (void *)ptr;
}
void cx_nshash_remove(void *p, const void *ptr) {
    if (!p || !ptr) return;
    if (!is_ht(p)) { MSG(void, (id)p, "removeObject:", (id)ptr); return; }
    htab_t *t = p;
    long i = find(t, ptr);
    if (i >= 0) del_at(t, (u64)i);
}
BOOL NSCompareHashTables(void *a, void *b) {
    if (a == b) return YES;
    if (!a || !b || NSCountHashTable(a) != NSCountHashTable(b)) return NO;
    if (!is_ht(a)) return MSG(BOOL, (id)a, "isEqualToHashTable:", (id)b);
    htab_t *x = a;
    for (u64 i = 0; i < x->n; i++) if (!NSHashGet(b, x->items[i])) return NO;
    return YES;
}
void *NSCopyHashTableWithZone(void *p, void *zone) {
    if (!p) return 0;
    if (!is_ht(p)) return MSG(id, (id)p, "copyWithZone:", zone);
    htab_t *t = p;
    htab_t *c = NSCreateHashTableWithZone(t->cb, t->n, zone);
    for (u64 i = 0; i < t->n; i++) add_new(c, t->items[i]);
    return c;
}
/* enumeração: a tabela fica retida até NSEndHashTableEnumeration; uma ObjC enumera a cópia de allObjects */
nshash_enum NSEnumerateHashTable(void *p) {
    nshash_enum e = { 0, 0, 0 };
    if (!p) return e;
    if (is_ht(p)) { e.t = objc_retain((id)p); return e; }
    id all = MSG0(id, (id)p, "allObjects");
    e.t = all ? objc_retain(all) : 0;
    e.bs = (void *)1;   /* marca: é um NSArray */
    return e;
}
void *NSNextHashEnumeratorItem(nshash_enum *e) {
    if (!e || !e->t) return 0;
    if (e->bs) {
        id a = (id)e->t;
        if (e->i >= MSG0(u64, a, "count")) return 0;
        return MSG(id, a, "objectAtIndex:", e->i++);
    }
    htab_t *t = e->t;
    return e->i < t->n ? (void *)t->items[e->i++] : 0;
}
void NSEndHashTableEnumeration(nshash_enum *e) { if (e && e->t) { objc_release((id)e->t); e->t = 0; } }
id NSAllHashTableObjects(void *p) {
    if (p && !is_ht(p)) return MSG0(id, (id)p, "allObjects");
    htab_t *t = p;
    id a = MSG0(id, cls("NSMutableArray"), "array");
    for (u64 i = 0; t && i < t->n; i++) MSG(void, a, "addObject:", (id)t->items[i]);
    return a;
}
id NSStringFromHashTable(void *p) {
    if (p && !is_ht(p)) return MSG0(id, (id)p, "description");
    htab_t *t = p;
    id s = MSG0(id, cls("NSMutableString"), "string");
    for (u64 i = 0; t && i < t->n; i++) {
        id d = t->cb.describe ? t->cb.describe(t, t->items[i]) : cb_ptr_desc(t, t->items[i]);
        if (d) MSG(void, s, "appendString:", d);
        MSG(void, s, "appendString:", cx_str(";\n"));
    }
    return s;
}
