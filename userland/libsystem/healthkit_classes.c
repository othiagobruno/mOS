/*
 * mOS libSystem — HealthKit: as 109 classes públicas do SDK (tipos, amostras, consultas, o HKHealthStore, construtores
 * de treino e de série, estatísticas, receitas de óculos, avaliações, estados de espírito...).
 *
 * Como no Intents (intents_classes.c), quase todas as classes são recipientes de propriedades, então as tabelas são
 * geradas das assinaturas dos headers do MacOSX.sdk (só nome da classe, superclasse, propriedades com tipo e atributos,
 * e inits e fábricas com os tipos e os nomes dos parâmetros):
 *   healthkit_tab_classes.inc  classes (nome, superclasse, propriedades, inits/fábricas)
 *   healthkit_tab_common.inc   um trampolim por assinatura de tipos, a tabela seletor -> tipos, chaves e assinatura do
 *                              bloco de resultado, e uma chamada de bloco por assinatura
 *   healthkit_tab_types.inc    os tipos de objeto (identificador, classe, agregação, unidade canônica, limites de duração)
 * O gerador lê os headers (um parser dos @interface do HealthKit.framework do SDK) e escreve os .inc; ele não faz parte
 * do build. Os valores de healthkit_tab_types.inc foram medidos no HealthKit do macOS (+quantityTypeForIdentifier: e as
 * outras fábricas, -aggregationStyle, -maximumAllowedDuration...).
 *
 * O comportamento é o do macOS num Mac sem dados de saúde (o que o próprio HealthKit do macOS faz, medido):
 *  - +[HKHealthStore isHealthDataAvailable] devolve NO, e tudo o que precisa do banco de saúde termina com o erro
 *    documentado HKErrorHealthDataUnavailable (domínio com.apple.healthkit, código 1, "Health data is unavailable on this
 *    device"): pedidos de autorização, gravar e apagar, características (data de nascimento...), consultas (o bloco de
 *    resultado recebe o erro numa fila de fundo, com "terminou" = YES), entrega em segundo plano, construtores de treino
 *    e de série na hora de gravar, sessões de treino;
 *  - os objetos de dados funcionam de verdade em memória: HKUnit e HKQuantity (healthkit_unit.c, com conversão real),
 *    HKObjectType e subclasses (únicos por identificador, com a unidade canônica e os limites do macOS), HKQuantitySample
 *    (cumulativa ou discreta conforme o tipo, como no macOS), HKCategorySample, HKCorrelation, HKWorkout, HKWorkoutEvent,
 *    HKDevice, HKSource, HKSourceRevision, as avaliações GAD-7/PHQ-9 (pontuação e risco), HKStateOfMind (classe de
 *    valência), os predicados de HKQuery (NSPredicate de verdade)...;
 *  - o init e a fábrica gravam cada argumento na propriedade de mesmo nome do parâmetro (ou na que o header usa); o
 *    getter devolve o que foi gravado, com o tipo do header; as classes de dados copiam, comparam e se codificam com
 *    todas as propriedades; HKObject compara pelo UUID, os tipos pelo identificador.
 * As propriedades moram no dicionário do objeto (cx_pb_bag, o mesmo de fw_intents_auth.c).
 */
#include "foundation.h"
#include "libc.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
const char *sel_getName(SEL s);
void _Block_release(const void *b);
id cx_pb_bag(id o);
void *dispatch_get_global_queue(long prio, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
int sysctlbyname(const char *name, void *old, size_t *oldlen, void *nw, size_t nwlen);
id cx_hk_unit_named(const char *s);
id cx_hk_quantity(id unit, double v);
double cx_hk_quantity_value(id q, id unit);
void cx_healthkit_unit_init(void);

static id cls(const char *n) { return (id)cx_class_named(n); }

typedef struct { long majorVersion, minorVersion, patchVersion; } hk_osv_t;
typedef union { id o; long q; BOOL b; double d; float f; void *p; hk_osv_t v; } hk_arg_t;
typedef struct { const char *sel; void *imp; } hk_meth_t;               /* sel com '-' (instância) ou '+' (classe) */
typedef struct { const char *sel, *cls, *types, *keys, *bsig; int prop; } hk_desc_t;
typedef struct { cx_class_t *c, *m; const char *name, *super; const char *const *props; const hk_meth_t *meths; int data; } hk_class_t;
typedef struct { void *isa; int flags, reserved; void *invoke; } hk_blk_t;
typedef struct { const char *ident, *cls; int agg; const char *unit; int maxr; double maxd; int minr; double mind; int recal, perobj; } hk_type_t;

static id hk_init(id s, SEL c, hk_arg_t *v, int n);
static id hk_new(id k, SEL c, hk_arg_t *v, int n);
#include "healthkit_tab_common.inc"
#include "healthkit_tab_classes.inc"
#include "healthkit_tab_types.inc"

/* ---------------------------------------------------------------- erros */
#define HK_DOMAIN "com.apple.healthkit"
enum { HKErrorHealthDataUnavailable = 1, HKErrorInvalidArgument = 3 };
static id hk_error(long code, const char *msg) {
    id ui = MSG(id, cls("NSDictionary"), "dictionaryWithObject:forKey:", cx_str(msg), cx_str("NSLocalizedDescription"));
    return MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", cx_str(HK_DOMAIN), code, ui);
}
static id err_unavailable(void) { return hk_error(HKErrorHealthDataUnavailable, "Health data is unavailable on this device"); }
static void raise_arg(const char *m) {
    MSG(void, cls("NSException"), "raise:format:", cx_str("NSInvalidArgumentException"), cx_str("%@"), cx_str(m));
}

/* ---------------------------------------------------------------- armazenamento */
static id st_get(id o, const char *key) { return MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(key)); }
static void st_put(id o, const char *key, id v) {
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(key));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(key));
}
static void st_put_copy(id o, const char *key, id v) {
    id cp = v ? MSG0(id, v, "copy") : 0;
    st_put(o, key, cp);
    if (cp) objc_release(cp);
}
static long st_long(id o, const char *key, long dflt) { id v = st_get(o, key); return v ? MSG0(long, v, "longValue") : dflt; }
static double st_double(id o, const char *key, double dflt) { id v = st_get(o, key); return v ? MSG0(double, v, "doubleValue") : dflt; }
static int is_a(id o, const char *name) { cx_class_t *b = cx_class_named(name); return o && b && cx_is_subclass(object_getClass(o), b); }
static id num_b(BOOL b) { return MSG(id, cls("NSNumber"), "numberWithBool:", b); }

/* chave da propriedade de um acessor: apelido (getter=), "setFooBar:" -> fooBar ("setURL:" -> URL, como o KVC) */
static void acc_key(SEL c, char *out, size_t cap) {
    const char *s = sel_getName(c);
    for (size_t i = 0; i < sizeof HK_ALIAS / sizeof HK_ALIAS[0]; i++)
        if (!strcmp(s, HK_ALIAS[i].sel)) { snprintf(out, cap, "%s", HK_ALIAS[i].key); return; }
    size_t n = 0;
    if (!strncmp(s, "set", 3) && s[3] >= 'A' && s[3] <= 'Z') {
        const char *p = s + 3;
        int acronym = p[1] >= 'A' && p[1] <= 'Z';
        out[n++] = acronym ? *p : (char)(*p + 32);
        p++;
        while (*p && *p != ':' && n + 1 < cap) out[n++] = *p++;
    } else {
        while (s[n] && s[n] != ':' && n + 1 < cap) { out[n] = s[n]; n++; }
    }
    out[n] = 0;
}
static id osv_box(hk_osv_t v) {
    id a[3] = {cx_num_i(v.majorVersion), cx_num_i(v.minorVersion), cx_num_i(v.patchVersion)};
    return MSG(id, cls("NSArray"), "arrayWithObjects:count:", a, (u64)3);
}
static hk_osv_t osv_unbox(id a) {
    hk_osv_t r = {0, 0, 0};
    if (!a || MSG0(u64, a, "count") < 3) return r;
    r.majorVersion = MSG0(long, MSG(id, a, "objectAtIndex:", (u64)0), "longValue");
    r.minorVersion = MSG0(long, MSG(id, a, "objectAtIndex:", (u64)1), "longValue");
    r.patchVersion = MSG0(long, MSG(id, a, "objectAtIndex:", (u64)2), "longValue");
    return r;
}
static id get_o(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); return st_get(s, k); }
static long get_q(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); return st_long(s, k, 0); }
static BOOL get_B(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); id v = st_get(s, k); return v && MSG0(BOOL, v, "boolValue"); }
static double get_d(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); return st_double(s, k, 0); }
static float get_f(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); return (float)st_double(s, k, 0); }
static hk_osv_t get_V(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); return osv_unbox(st_get(s, k)); }
static void set_o(id s, SEL c, id v) { char k[96]; acc_key(c, k, sizeof k); st_put(s, k, v); }
static void set_c(id s, SEL c, id v) { char k[96]; acc_key(c, k, sizeof k); st_put_copy(s, k, v); }
static void set_k(id s, SEL c, void *b) {
    char k[96];
    acc_key(c, k, sizeof k);
    id cp = b ? (id)_Block_copy(b) : 0;                          /* o app pode passar um bloco da pilha */
    st_put(s, k, cp);
    if (cp) _Block_release(cp);
}
static void set_q(id s, SEL c, long v) { char k[96]; acc_key(c, k, sizeof k); st_put(s, k, cx_num_i(v)); }
static void set_B(id s, SEL c, BOOL v) { char k[96]; acc_key(c, k, sizeof k); st_put(s, k, num_b(v)); }
static void set_d(id s, SEL c, double v) { char k[96]; acc_key(c, k, sizeof k); st_put(s, k, cx_num_d(v)); }
static void set_f(id s, SEL c, float v) { char k[96]; acc_key(c, k, sizeof k); st_put(s, k, cx_num_d((double)v)); }
static void set_V(id s, SEL c, hk_osv_t v) { char k[96]; acc_key(c, k, sizeof k); st_put(s, k, osv_box(v)); }

/* ---------------------------------------------------------------- inits e fábricas */
static const hk_desc_t *find_desc(cx_class_t *k, const char *sel) {
    size_t n = sizeof HK_DESC / sizeof HK_DESC[0], lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (strcmp(HK_DESC[mid].sel, sel) < 0) lo = mid + 1; else hi = mid;
    }
    if (lo >= n || strcmp(HK_DESC[lo].sel, sel)) return 0;
    if (!HK_DESC[lo].cls) return &HK_DESC[lo];
    for (cx_class_t *w = k; w; w = w->super) {
        const char *wn = cx_class_name(w);
        for (size_t i = lo; i < n && !strcmp(HK_DESC[i].sel, sel); i++)
            if (HK_DESC[i].cls && wn && !strcmp(HK_DESC[i].cls, wn)) return &HK_DESC[i];
    }
    return 0;
}
static int is_copyable_value(id v) {                              /* o que o init copia (como as propriedades copy) */
    static const char *const kinds[] = {"NSString", "NSArray", "NSDictionary", "NSSet", "NSData", "NSDateComponents", "NSOrderedSet", 0};
    cx_class_t *k = object_getClass(v);
    for (int i = 0; kinds[i]; i++) { cx_class_t *b = cx_class_named(kinds[i]); if (b && cx_is_subclass(k, b)) return 1; }
    return 0;
}
static id box(char t, hk_arg_t *a, int *owned) {
    *owned = 0;
    switch (t) {
    case 'o':
        if (a->o && is_copyable_value(a->o)) { *owned = 1; return MSG0(id, a->o, "copy"); }
        return a->o;
    case 'k': if (!a->o) return 0; *owned = 2; return (id)_Block_copy(a->o);
    case 'q': return cx_num_i(a->q);
    case 'B': return num_b(a->b);
    case 'd': return cx_num_d(a->d);
    case 'f': return cx_num_d((double)a->f);
    case 'V': return osv_box(a->v);
    }
    return 0;
}
static void store_args(id o, const hk_desc_t *dsc, hk_arg_t *v, int n) {
    const char *k = dsc->keys;
    for (int i = 0; i < n && dsc->types[i]; i++) {
        char key[200];
        size_t m = 0;
        while (*k && *k != ',' && m + 1 < sizeof key) key[m++] = *k++;
        key[m] = 0;
        if (*k == ',') k++;
        if (!strcmp(key, "!err")) { if (v[i].p) *(id *)v[i].p = 0; continue; }   /* sem erro: *error = nil */
        if (key[0] == '!') continue;
        int owned;
        id val = box(dsc->types[i], &v[i], &owned);
        if (dsc->types[i] == 'k' && val) {                       /* o bloco de resultado da consulta */
            st_put(o, "_hk_handler", val);
            st_put(o, "_hk_bsig", cx_str(dsc->bsig));
        }
        char *p = key;
        for (;;) {                                               /* "a+b": o mesmo valor nas duas */
            char *plus = strchr(p, '+');
            if (plus) *plus = 0;
            st_put(o, p, val);
            if (!plus) break;
            p = plus + 1;
        }
        if (owned == 1) objc_release(val);
        else if (owned == 2) _Block_release(val);
    }
}
static void post_create(id o);
static id hk_init(id s, SEL c, hk_arg_t *v, int n) {
    if (!s) return 0;
    const hk_desc_t *dsc = find_desc(object_getClass(s), sel_getName(c));
    if (dsc) store_args(s, dsc, v, n);
    post_create(s);
    return s;
}
static id hk_new(id k, SEL c, hk_arg_t *v, int n) {
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    if (!o) return 0;
    const hk_desc_t *dsc = find_desc((cx_class_t *)k, sel_getName(c));
    if (dsc) store_args(o, dsc, v, n);
    post_create(o);
    return objc_autorelease(o);
}

/* ---------------------------------------------------------------- cópia, igualdade e codificação */
static id snapshot(id o) { return objc_autorelease(MSG0(id, cx_pb_bag(o), "copy")); }
static void restore(id o, id d) {
    if (!d) return;
    id keys = MSG0(id, d, "allKeys");
    u64 n = MSG0(u64, keys, "count");
    for (u64 i = 0; i < n; i++) {
        id key = MSG(id, keys, "objectAtIndex:", i);
        if (cx_is_str(key)) st_put(o, cx_cstr(key), MSG(id, d, "objectForKey:", key));
    }
}
static id d_copy(id s, SEL c, void *zone) {
    (void)c; (void)zone;
    id n = MSG0(id, MSG0(id, (id)object_getClass(s), "alloc"), "init");
    if (n) restore(n, snapshot(s));
    return n;
}
static BOOL d_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || object_getClass(o) != object_getClass(s)) return NO;
    return MSG(BOOL, snapshot(s), "isEqual:", snapshot(o));
}
static u64 d_hash(id s, SEL c) {
    (void)c;
    id d = cx_pb_bag(s);
    u64 h = (u64)object_getClass(s) * 31u + MSG0(u64, d, "count");
    id keys = MSG0(id, d, "allKeys");
    u64 n = MSG0(u64, keys, "count");
    for (u64 i = 0; i < n; i++) h ^= MSG0(u64, MSG(id, keys, "objectAtIndex:", i), "hash");
    return h;
}
#define CODER_KEY "mOS.propriedades"
static void d_encode(id s, SEL c, id coder) {
    (void)c;
    if (!coder) return;
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");       /* os blocos não se codificam */
    id src = cx_pb_bag(s), keys = MSG0(id, src, "allKeys");
    u64 n = MSG0(u64, keys, "count");
    for (u64 i = 0; i < n; i++) {
        id key = MSG(id, keys, "objectAtIndex:", i), v = MSG(id, src, "objectForKey:", key);
        if (cx_is_str(key) && cx_cstr(key)[0] != '_') MSG(void, d, "setObject:forKey:", v, key);
    }
    MSG(void, coder, "encodeObject:forKey:", d, cx_str(CODER_KEY));
}
static id d_decode(id s, SEL c, id coder) {
    (void)c;
    if (s && coder) restore(s, MSG(id, coder, "decodeObjectForKey:", cx_str(CODER_KEY)));
    return s;
}
static BOOL d_secure(id k, SEL c) { (void)k; (void)c; return YES; }

/* ---------------------------------------------------------------- registro */
static void setter_name(const char *name, char *out, size_t cap) {
    snprintf(out, cap, "set%c%s:", name[0] >= 'a' && name[0] <= 'z' ? name[0] - 32 : name[0], name + 1);
}
static void reg_props(cx_class_t *k, const char *const *props) {
    for (int i = 0; props[i]; i++) {
        const char *e = props[i];                                /* "rco:nome[:getter]" */
        char ro = e[0], cp = e[1], t = e[2], name[96], getter[96];
        const char *p = e + 4;
        size_t m = 0;
        while (*p && *p != ':' && m + 1 < sizeof name) name[m++] = *p++;
        name[m] = 0;
        if (*p == ':') snprintf(getter, sizeof getter, "%s", p + 1); else snprintf(getter, sizeof getter, "%s", name);
        void *g = t == 'q' ? (void *)get_q : t == 'B' ? (void *)get_B : t == 'd' ? (void *)get_d : t == 'f' ? (void *)get_f
                : t == 'V' ? (void *)get_V : (void *)get_o;
        cx_add_method(k, getter, g);
        if (ro == 'w') {
            char set[110];
            setter_name(name, set, sizeof set);
            void *st = t == 'q' ? (void *)set_q : t == 'B' ? (void *)set_B : t == 'd' ? (void *)set_d : t == 'f' ? (void *)set_f
                     : t == 'V' ? (void *)set_V : t == 'k' ? (void *)set_k : cp == 'c' ? (void *)set_c : (void *)set_o;
            cx_add_method(k, set, st);
        }
    }
}
static u32 extra_size(const char *name) {
    if (!strcmp(name, "HKQuantity")) return 16;                  /* unidade e valor (healthkit_unit.c) */
    return 8;
}
static void hk_register(void) {
    cx_class_t *ob = cx_class_named("NSObject");
    for (size_t i = 0; i < sizeof HK_TAB / sizeof HK_TAB[0]; i++) {
        const hk_class_t *e = &HK_TAB[i];
        cx_class_t *k = cx_class_named(e->name);
        if (!k) {
            cx_class_t *sup = cx_class_named(e->super);
            k = cx_define_class(e->c, e->m, e->name, sup ? sup : ob, extra_size(e->name));
            if (!k) continue;
        }
        reg_props(k, e->props);
        for (const hk_meth_t *m = e->meths; m->sel; m++) {
            if (m->sel[0] == '+') cx_add_cmethod(k, m->sel + 1, m->imp);
            else cx_add_method(k, m->sel + 1, m->imp);
        }
        if (e->data) {
            cx_add_method(k, "copyWithZone:", (void *)d_copy);
            cx_add_method(k, "isEqual:", (void *)d_equal);
            cx_add_method(k, "hash", (void *)d_hash);
            cx_add_method(k, "encodeWithCoder:", (void *)d_encode);
            cx_add_method(k, "initWithCoder:", (void *)d_decode);
            cx_add_cmethod(k, "supportsSecureCoding", (void *)d_secure);
        }
    }
}

/* ---------------------------------------------------------------- blocos e filas */
typedef void (*hk_call_fn)(void *b, id q, id e);
typedef struct { void *blk; hk_call_fn fn; id q; int unavailable; } hk_job_t;
static void job_run(void *ctx) {
    hk_job_t *j = ctx;
    id e = j->unavailable ? err_unavailable() : 0;
    j->fn(j->blk, j->q, e);
    _Block_release(j->blk);
    if (j->q) objc_release(j->q);
    free(j);
}
/* chama o bloco numa fila de fundo (o HealthKit chama os blocos de resultado fora da fila principal) */
static void call_later(void *blk, hk_call_fn fn, id q) {
    if (!blk) return;
    hk_job_t *j = calloc(1, sizeof *j);
    j->blk = _Block_copy(blk);
    j->fn = fn;
    j->q = q ? objc_retain(q) : 0;
    j->unavailable = 1;
    dispatch_async_f(dispatch_get_global_queue(0, 0), j, job_run);
}
#define INV(b, ...) ((hk_blk_t *)(b))->invoke
static void cb_BE(void *b, id q, id e) { (void)q; ((void (*)(void *, BOOL, id))INV(b))(b, NO, e); }
static void cb_oE(void *b, id q, id e) { (void)q; ((void (*)(void *, id, id))INV(b))(b, 0, e); }
static void cb_qE(void *b, id q, id e) { (void)q; ((void (*)(void *, long, id))INV(b))(b, 0, e); }
static void cb_BqE(void *b, id q, id e) { (void)q; ((void (*)(void *, BOOL, u64, id))INV(b))(b, NO, 0, e); }
static void cb_ooE(void *b, id q, id e) { (void)q; ((void (*)(void *, id, id, id))INV(b))(b, 0, 0, e); }
static void cb_E(void *b, id q, id e) { (void)q; ((void (*)(void *, id))INV(b))(b, e); }
static hk_call_fn bsig_fn(const char *sig) {
    for (size_t i = 0; sig && i < sizeof HK_BSIG / sizeof HK_BSIG[0]; i++) if (!strcmp(HK_BSIG[i].sig, sig)) return HK_BSIG[i].call;
    return 0;
}

/* ---------------------------------------------------------------- HKObjectType */
static id g_types;                                               /* identificador -> tipo: um objeto por identificador */
static const hk_type_t *type_row(id t) {
    id n = st_get(t, "_hk_row");
    long i = n ? MSG0(long, n, "longValue") : -1;
    return i >= 0 && i < (long)(sizeof HK_TYPES / sizeof HK_TYPES[0]) ? &HK_TYPES[i] : 0;
}
static id type_for(const char *ident, const char *want) {
    if (!ident) return 0;
    for (size_t i = 0; i < sizeof HK_TYPES / sizeof HK_TYPES[0]; i++) {
        const hk_type_t *r = &HK_TYPES[i];
        if (strcmp(r->ident, ident)) continue;
        cx_class_t *k = cx_class_named(r->cls), *w = want ? cx_class_named(want) : 0;
        if (!k || (w && !cx_is_subclass(k, w))) return 0;       /* identificador de outra família: nil, como no macOS */
        if (!g_types) g_types = objc_retain(MSG0(id, cls("NSMutableDictionary"), "dictionary"));
        id key = cx_str(ident), t = MSG(id, g_types, "objectForKey:", key);
        if (t) return t;
        t = MSG0(id, MSG0(id, (id)k, "alloc"), "init");
        st_put(t, "identifier", key);
        st_put(t, "_hk_row", cx_num_i((i64)i));
        MSG(void, g_types, "setObject:forKey:", t, key);
        objc_release(t);
        return t;
    }
    return 0;
}
static const char *id_cstr(id s) { return s && cx_is_str(s) ? cx_cstr(s) : 0; }
#define TYPE_FAC(fn, want) static id fn(id k, SEL c, id ident) { (void)k; (void)c; return type_for(id_cstr(ident), want); }
TYPE_FAC(ot_quantity, "HKQuantityType") TYPE_FAC(ot_category, "HKCategoryType") TYPE_FAC(ot_characteristic, "HKCharacteristicType")
TYPE_FAC(ot_correlation, "HKCorrelationType") TYPE_FAC(ot_document, "HKDocumentType") TYPE_FAC(ot_clinical, "HKClinicalType")
TYPE_FAC(ot_scored, "HKScoredAssessmentType") TYPE_FAC(ot_series, "HKSeriesType")
#define TYPE_ONE(fn, ident) static id fn(id k, SEL c) { (void)k; (void)c; return type_for(ident, 0); }
TYPE_ONE(ot_workout, "HKWorkoutTypeIdentifier") TYPE_ONE(ot_summary, "HKActivitySummaryTypeIdentifier")
TYPE_ONE(ot_audiogram, "HKDataTypeIdentifierAudiogram") TYPE_ONE(ot_ecg, "HKDataTypeIdentifierElectrocardiogram")
TYPE_ONE(ot_dose, "HKMedicationDoseEventTypeIdentifierMedicationDoseEvent") TYPE_ONE(ot_vision, "HKVisionPrescriptionTypeIdentifier")
TYPE_ONE(ot_som, "HKDataTypeStateOfMind") TYPE_ONE(ot_usermed, "HKDataTypeUserAnnotatedMedicationConcept")
TYPE_ONE(ot_route, "HKWorkoutRouteTypeIdentifier") TYPE_ONE(ot_heartbeat, "HKDataTypeIdentifierHeartbeatSeries")
static id ot_identifier(id s, SEL c) { (void)c; return st_get(s, "identifier"); }
static BOOL ot_perobj(id s, SEL c) { (void)c; const hk_type_t *r = type_row(s); return r && r->perobj; }
static BOOL ot_maxr(id s, SEL c) { (void)c; const hk_type_t *r = type_row(s); return r && r->maxr; }
static BOOL ot_minr(id s, SEL c) { (void)c; const hk_type_t *r = type_row(s); return r && r->minr; }
static BOOL ot_recal(id s, SEL c) { (void)c; const hk_type_t *r = type_row(s); return r && r->recal; }
static void not_restricted(id s) {
    char m[200];
    const char *i = id_cstr(st_get(s, "identifier"));
    snprintf(m, sizeof m, "Data type %s is not duration restricted", i ? i : "?");
    raise_arg(m);
}
static double ot_maxd(id s, SEL c) { (void)c; const hk_type_t *r = type_row(s); if (!r || !r->maxr) { not_restricted(s); return 0; } return r->maxd; }
static double ot_mind(id s, SEL c) { (void)c; const hk_type_t *r = type_row(s); if (!r || !r->minr) { not_restricted(s); return 0; } return r->mind; }
static long qt_aggregation(id s, SEL c) { (void)c; const hk_type_t *r = type_row(s); return r && r->agg >= 0 ? r->agg : 0; }
static id qt_canonical(id s, SEL c) { (void)c; const hk_type_t *r = type_row(s); return r && r->unit ? cx_hk_unit_named(r->unit) : 0; }
static BOOL qt_compatible(id s, SEL c, id unit) {
    (void)c;
    id cu = qt_canonical(s, 0);
    return cu && unit && MSG(BOOL, cx_hk_quantity(cu, 0), "isCompatibleWithUnit:", unit);
}
static BOOL ot_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || object_getClass(o) != object_getClass(s)) return NO;
    id a = st_get(s, "identifier"), b = st_get(o, "identifier");
    return a && b && MSG(BOOL, a, "isEqual:", b);
}
static u64 ot_hash(id s, SEL c) { (void)c; id i = st_get(s, "identifier"); return i ? MSG0(u64, i, "hash") : 0; }
static id ot_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }
static void ot_encode(id s, SEL c, id coder) { (void)c; if (coder) MSG(void, coder, "encodeObject:forKey:", st_get(s, "identifier"), cx_str("HKObjectTypeIdentifier")); }
static id ot_decode(id s, SEL c, id coder) {
    (void)c;
    id i = coder ? MSG(id, coder, "decodeObjectForKey:", cx_str("HKObjectTypeIdentifier")) : 0;
    id t = type_for(id_cstr(i), 0);
    if (!t) return s;
    objc_release(s);                                             /* o tipo é único por identificador */
    return objc_retain(t);
}

/* ---------------------------------------------------------------- HKSource, HKSourceRevision, HKDevice */
static id main_bundle(void) { return MSG0(id, cls("NSBundle"), "mainBundle"); }
static id bundle_value(const char *key) { id b = main_bundle(); return b ? MSG(id, b, "objectForInfoDictionaryKey:", cx_str(key)) : 0; }
static id g_default_source;
static id src_default(id k, SEL c) {
    (void)c;
    if (g_default_source) return g_default_source;
    id bid = main_bundle() ? MSG0(id, main_bundle(), "bundleIdentifier") : 0;
    if (!bid) {
        MSG(void, cls("NSException"), "raise:format:", cx_str("NSGenericException"),
            cx_str("Unable to create default source. The bundle identifier of the client is nil"));
        return 0;
    }
    id name = bundle_value("CFBundleDisplayName");
    if (!name) name = bundle_value("CFBundleName");
    if (!name) name = MSG0(id, MSG0(id, cls("NSProcessInfo"), "processInfo"), "processName");
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    st_put_copy(o, "name", name);
    st_put_copy(o, "bundleIdentifier", bid);
    g_default_source = o;
    return o;
}
static id default_source_or_nil(void) {
    if (g_default_source) return g_default_source;
    if (!main_bundle() || !MSG0(id, main_bundle(), "bundleIdentifier")) return 0;
    return src_default(cls("HKSource"), 0);
}
static BOOL src_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !is_a(o, "HKSource")) return NO;
    id a = st_get(s, "bundleIdentifier"), b = st_get(o, "bundleIdentifier");
    return a && b && MSG(BOOL, a, "isEqual:", b);
}
static u64 src_hash(id s, SEL c) { (void)c; id a = st_get(s, "bundleIdentifier"); return a ? MSG0(u64, a, "hash") : 0; }
static id g_local_device;
static id dev_local(id k, SEL c) {
    (void)c;
    if (g_local_device) return g_local_device;
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    st_put(o, "name", cx_str("Mac"));
    st_put(o, "manufacturer", cx_str("Apple Inc."));
    st_put(o, "model", cx_str("Mac"));
    char hw[64];
    size_t n = sizeof hw - 1;
    if (!sysctlbyname("hw.model", hw, &n, 0, 0) && n) { hw[n < sizeof hw ? n : sizeof hw - 1] = 0; st_put(o, "hardwareVersion", cx_str(hw)); }
    hk_osv_t v = {0, 0, 0};
    id pi = MSG0(id, cls("NSProcessInfo"), "processInfo");
    if (pi) v = MSG0(hk_osv_t, pi, "operatingSystemVersion");
    char sv[48];
    if (v.patchVersion) snprintf(sv, sizeof sv, "%ld.%ld.%ld", v.majorVersion, v.minorVersion, v.patchVersion);
    else snprintf(sv, sizeof sv, "%ld.%ld", v.majorVersion, v.minorVersion);
    st_put(o, "softwareVersion", cx_str(sv));
    g_local_device = o;
    return o;
}

/* ---------------------------------------------------------------- HKObject, HKSample */
static id obj_uuid(id s, SEL c) {
    (void)c;
    id u = st_get(s, "UUID");
    if (!u) { u = MSG0(id, cls("NSUUID"), "UUID"); st_put(s, "UUID", u); }
    return u;
}
static id obj_source(id s, SEL c) {
    (void)c;
    id v = st_get(s, "source");
    if (!v && (v = default_source_or_nil())) st_put(s, "source", v);
    return v;
}
static id obj_revision(id s, SEL c) {
    (void)c;
    id v = st_get(s, "sourceRevision");
    if (v) return v;
    id src = obj_source(s, 0);
    if (!src) return 0;
    hk_osv_t osv = {0, 0, 0};
    id pi = MSG0(id, cls("NSProcessInfo"), "processInfo");
    if (pi) osv = MSG0(hk_osv_t, pi, "operatingSystemVersion");
    v = MSG(id, MSG0(id, cls("HKSourceRevision"), "alloc"), "initWithSource:version:productType:operatingSystemVersion:",
            src, bundle_value("CFBundleVersion"), (id)0, osv);
    st_put(s, "sourceRevision", v);
    if (v) objc_release(v);
    return v;
}
static BOOL obj_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !is_a(o, "HKObject")) return NO;
    return MSG(BOOL, obj_uuid(s, 0), "isEqual:", obj_uuid(o, 0));
}
static u64 obj_hash(id s, SEL c) { (void)c; return MSG0(u64, obj_uuid(s, 0), "hash"); }
static id obj_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }   /* HKObject é imutável */

/* o tipo de amostra das classes que não recebem o tipo na fábrica */
static id default_sample_type(id o) {
    static const struct { const char *cls; id (*fn)(id, SEL); } T[] = {
        {"HKWorkout", ot_workout}, {"HKAudiogramSample", ot_audiogram}, {"HKElectrocardiogram", ot_ecg},
        {"HKMedicationDoseEvent", ot_dose}, {"HKVisionPrescription", ot_vision}, {"HKStateOfMind", ot_som},
        {"HKHeartbeatSeriesSample", ot_heartbeat}, {"HKWorkoutRoute", ot_route},
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) if (is_a(o, T[i].cls)) return T[i].fn(0, 0);
    if (is_a(o, "HKGAD7Assessment")) return type_for("HKScoredAssessmentTypeIdentifierGAD7", 0);
    if (is_a(o, "HKPHQ9Assessment")) return type_for("HKScoredAssessmentTypeIdentifierPHQ9", 0);
    if (is_a(o, "HKCDADocumentSample")) return type_for("HKDocumentTypeIdentifierCDA", 0);
    return 0;
}
static id smp_type(id s, SEL c) {
    (void)c;
    id t = st_get(s, "sampleType");
    if (!t && (t = default_sample_type(s))) st_put(s, "sampleType", t);
    return t;
}
static BOOL smp_undetermined(id s, SEL c) {
    (void)c;
    id e = st_get(s, "endDate");
    return e && MSG(BOOL, e, "isEqualToDate:", MSG0(id, cls("NSDate"), "distantFuture"));
}
static double interval(id a, id b) { return a && b ? MSG(double, b, "timeIntervalSinceDate:", a) : 0; }
static void post_create(id o) {
    if (is_a(o, "HKObject") || is_a(o, "HKWorkoutActivity")) {
        if (!st_get(o, "UUID")) st_put(o, "UUID", MSG0(id, cls("NSUUID"), "UUID"));
    }
    if (is_a(o, "HKSample")) {
        id s = st_get(o, "startDate"), e = st_get(o, "endDate");
        if (s && e && MSG(double, e, "timeIntervalSinceDate:", s) < 0) raise_arg("endDate must be greater than or equal to startDate");
        smp_type(o, 0);
    }
}
/* HKWorkout e HKWorkoutActivity: duração gravada ou fim - início */
static double wk_duration(id s, SEL c) {
    (void)c;
    id d = st_get(s, "duration");
    if (d) return MSG0(double, d, "doubleValue");
    return interval(st_get(s, "startDate"), st_get(s, "endDate"));
}
static id wk_stats_for(id s, SEL c, id type) {
    (void)c;
    id all = st_get(s, "allStatistics");
    return all && type ? MSG(id, all, "objectForKey:", type) : 0;
}

/* ---------------------------------------------------------------- HKQuantitySample */
static id qs_make(id k, id type, id qty, id start, id end, id device, id meta) {
    if (!type || !is_a(type, "HKQuantityType")) { raise_arg("quantityType must be an HKQuantityType"); return 0; }
    if (!qty) { raise_arg("quantity must not be nil"); return 0; }
    if (!qt_compatible(type, 0, MSG0(id, qty, "_unit"))) {
        char m[256];
        const char *i = id_cstr(st_get(type, "identifier"));
        id qd = MSG0(id, qty, "description");
        snprintf(m, sizeof m, "Quantity %s is not compatible with type %s", id_cstr(qd) ? id_cstr(qd) : "?", i ? i : "?");
        raise_arg(m);
        return 0;
    }
    const hk_type_t *r = type_row(type);
    /* o macOS devolve a subclasse pelo estilo de agregação do tipo */
    const char *kn = r && r->agg == 0 ? "HKCumulativeQuantitySample" : "HKDiscreteQuantitySample";
    cx_class_t *want = cx_class_named(kn), *given = (cx_class_t *)k;
    cx_class_t *kc = given && given != cx_class_named("HKQuantitySample") && cx_is_subclass(given, cx_class_named("HKQuantitySample")) ? given : want;
    id o = MSG0(id, MSG0(id, (id)kc, "alloc"), "init");
    st_put(o, "quantityType", type);
    st_put(o, "sampleType", type);
    st_put(o, "quantity", qty);
    st_put(o, "startDate", start);
    st_put(o, "endDate", end);
    st_put(o, "device", device);
    st_put_copy(o, "metadata", meta);
    st_put(o, "count", cx_num_i(1));
    if (cx_is_subclass(kc, cx_class_named("HKCumulativeQuantitySample"))) st_put(o, "sumQuantity", qty);
    else {
        st_put(o, "minimumQuantity", qty);
        st_put(o, "averageQuantity", qty);
        st_put(o, "maximumQuantity", qty);
        st_put(o, "mostRecentQuantity", qty);
        if (start && end) {
            id di = MSG(id, MSG0(id, cls("NSDateInterval"), "alloc"), "initWithStartDate:endDate:", start, end);
            st_put(o, "mostRecentQuantityDateInterval", di);
            if (di) objc_release(di);
        }
    }
    post_create(o);
    return objc_autorelease(o);
}
static id qs_new4(id k, SEL c, id t, id q, id s, id e) { (void)c; return qs_make(k, t, q, s, e, 0, 0); }
static id qs_new5(id k, SEL c, id t, id q, id s, id e, id m) { (void)c; return qs_make(k, t, q, s, e, 0, m); }
static id qs_new6(id k, SEL c, id t, id q, id s, id e, id d, id m) { (void)c; return qs_make(k, t, q, s, e, d, m); }
static long qs_count(id s, SEL c) { (void)c; return st_long(s, "count", 1); }

/* ---------------------------------------------------------------- HKCorrelation, avaliações, estado de espírito */
static id corr_objects_for(id s, SEL c, id type) {
    (void)c;
    id out = MSG0(id, cls("NSMutableSet"), "set");
    id all = st_get(s, "objects");
    id arr = all ? MSG0(id, all, "allObjects") : 0;
    u64 n = arr ? MSG0(u64, arr, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id o = MSG(id, arr, "objectAtIndex:", i);
        id t = MSG0(id, o, "sampleType");
        if (t && type && MSG(BOOL, t, "isEqual:", type)) MSG(void, out, "addObject:", o);
    }
    return out;
}
static long sc_score(id s, SEL c) {
    (void)c;
    id v = st_get(s, "score");
    if (v) return MSG0(long, v, "longValue");
    id a = st_get(s, "answers");
    long sum = 0;
    u64 n = a ? MSG0(u64, a, "count") : 0;
    for (u64 i = 0; i < n; i++) sum += MSG0(long, MSG(id, a, "objectAtIndex:", i), "longValue");
    return sum;
}
/* faixas de pontuação documentadas: GAD-7 0-4, 5-9, 10-14, 15-21; PHQ-9 0-4, 5-9, 10-14, 15-19, 20-27 */
static const long GAD7_MIN[] = {0, 5, 10, 15}, GAD7_MAX[] = {4, 9, 14, 21};
static const long PHQ9_MIN[] = {0, 5, 10, 15, 20}, PHQ9_MAX[] = {4, 9, 14, 19, 27};
static long risk_of(long score, const long *mx, int n) { for (int i = 0; i < n; i++) if (score <= mx[i]) return i + 1; return n; }
static long gad7_risk(id s, SEL c) { (void)c; return risk_of(sc_score(s, 0), GAD7_MAX, 4); }
static long phq9_risk(id s, SEL c) { (void)c; return risk_of(sc_score(s, 0), PHQ9_MAX, 5); }
long HKMinimumScoreForGAD7AssessmentRisk(long r) { return r >= 1 && r <= 4 ? GAD7_MIN[r - 1] : 0; }
long HKMaximumScoreForGAD7AssessmentRisk(long r) { return r >= 1 && r <= 4 ? GAD7_MAX[r - 1] : 0; }
long HKMinimumScoreForPHQ9AssessmentRisk(long r) { return r >= 1 && r <= 5 ? PHQ9_MIN[r - 1] : 0; }
long HKMaximumScoreForPHQ9AssessmentRisk(long r) { return r >= 1 && r <= 5 ? PHQ9_MAX[r - 1] : 0; }
/* valência em [-1, 1], sete faixas com os limites em ±1/7, ±3/7, ±5/7 (o limite pertence à faixa de cima) */
static long valence_class(double v) {
    if (!(v >= -1.0 && v <= 1.0)) return 0;
    long k = 1;
    for (int b = -5; b <= 5; b += 2) if (v >= (double)b / 7.0) k++;
    return k;
}
id HKStateOfMindValenceClassificationForValence(double v) { long k = valence_class(v); return k ? cx_num_i(k) : 0; }
static long som_class(id s, SEL c) { (void)c; return valence_class(st_double(s, "valence", 0)); }

/* ---------------------------------------------------------------- HKCDADocumentSample */
static id cda_text(const char *x, size_t n, const char *after, const char *tag) {
    const char *end = x + n, *p = x;
    if (after) {
        size_t al = strlen(after);
        while (p + al <= end && strncmp(p, after, al)) p++;
        if (p + al > end) return 0;
    }
    char open[32], close[32];
    snprintf(open, sizeof open, "<%s", tag);
    snprintf(close, sizeof close, "</%s>", tag);
    size_t ol = strlen(open), cl = strlen(close);
    while (p + ol <= end && (strncmp(p, open, ol) || (p[ol] != '>' && p[ol] != ' '))) p++;
    if (p + ol > end) return 0;
    while (p < end && *p != '>') p++;
    if (p >= end) return 0;
    p++;
    char buf[256];
    size_t m = 0;
    int intag = 0, sp = 0;
    while (p + cl <= end && strncmp(p, close, cl) && m + 1 < sizeof buf) {
        char ch = *p++;
        if (ch == '<') { intag = 1; continue; }
        if (ch == '>') { intag = 0; sp = m > 0; continue; }
        if (intag) continue;
        if (ch == ' ' || ch == '\n' || ch == '\r' || ch == '\t') { sp = m > 0; continue; }
        if (sp && m + 2 < sizeof buf) buf[m++] = ' ';
        sp = 0;
        buf[m++] = ch;
    }
    buf[m] = 0;
    return m ? cx_str(buf) : 0;
}
static id cda_new(id k, SEL c, id data, id start, id end, id meta, id *err) {
    (void)c;
    if (err) *err = 0;
    const char *x = data ? MSG0(const char *, data, "bytes") : 0;
    size_t n = data ? MSG0(u64, data, "length") : 0;
    int ok = 0;
    for (size_t i = 0; x && i + 18 <= n && !ok; i++) ok = !strncmp(x + i, "<ClinicalDocument", 17);
    if (!ok) {
        if (err) *err = hk_error(HKErrorInvalidArgument, "The document is not a valid CDA document");
        return 0;
    }
    id doc = MSG0(id, MSG0(id, cls("HKCDADocument"), "alloc"), "init");
    st_put_copy(doc, "documentData", data);
    st_put(doc, "title", cda_text(x, n, 0, "title"));
    st_put(doc, "patientName", cda_text(x, n, "<patient", "name"));
    st_put(doc, "authorName", cda_text(x, n, "<assignedPerson", "name"));
    st_put(doc, "custodianName", cda_text(x, n, "<representedCustodianOrganization", "name"));
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    st_put(o, "document", doc);
    objc_release(doc);
    st_put(o, "startDate", start);
    st_put(o, "endDate", end);
    st_put_copy(o, "metadata", meta);
    post_create(o);
    return objc_autorelease(o);
}

/* ---------------------------------------------------------------- HKFHIRVersion */
static id fhir_make(id k, long a, long b, long p) {
    id o = MSG0(id, MSG0(id, k ? k : cls("HKFHIRVersion"), "alloc"), "init");
    char s[64];
    snprintf(s, sizeof s, "%ld.%ld.%ld", a, b, p);
    st_put(o, "majorVersion", cx_num_i(a));
    st_put(o, "minorVersion", cx_num_i(b));
    st_put(o, "patchVersion", cx_num_i(p));
    st_put(o, "stringRepresentation", cx_str(s));
    const char *rel = a == 1 && b == 0 && p == 2 ? "DSTU2" : a == 4 && b == 0 && p == 1 ? "R4" : "unknown";
    st_put(o, "FHIRRelease", cx_str(rel));                        /* HKFHIRReleaseDSTU2 / R4 / Unknown (mesmo texto) */
    return objc_autorelease(o);
}
static id fhir_from_string(id k, SEL c, id str, id *err) {
    (void)c;
    if (err) *err = 0;
    const char *s = id_cstr(str);
    long v[3] = {0, 0, 0};
    int parts = 0;
    while (s && *s && parts < 3) {
        if (*s < '0' || *s > '9') break;
        char *e = 0;
        v[parts++] = strtol(s, &e, 10);
        s = e;
        if (*s == '.') s++; else break;
    }
    if (!s || *s || parts != 3) {
        if (err) *err = hk_error(HKErrorInvalidArgument, "Invalid FHIR version string");
        return 0;
    }
    return fhir_make(k, v[0], v[1], v[2]);
}
static id fhir_dstu2(id k, SEL c) { (void)c; return fhir_make(k, 1, 0, 2); }
static id fhir_r4(id k, SEL c) { (void)c; return fhir_make(k, 4, 0, 1); }

/* ---------------------------------------------------------------- HKStatistics, HKStatisticsCollection */
static id stat_src(id s, const char *key, id source) {
    if (!source) return 0;
    id by = st_get(s, "_bySource");                               /* bundle id da fonte -> {chave: quantidade} */
    id bid = MSG0(id, source, "bundleIdentifier");
    id d = by && bid ? MSG(id, by, "objectForKey:", bid) : 0;
    return d ? MSG(id, d, "objectForKey:", cx_str(key)) : 0;
}
#define STAT(fn, key) static id fn(id s, SEL c) { (void)c; return st_get(s, key); } \
    static id fn##_src(id s, SEL c, id src) { (void)c; return stat_src(s, key, src); }
STAT(st_avg, "averageQuantity") STAT(st_min, "minimumQuantity") STAT(st_max, "maximumQuantity")
STAT(st_recent, "mostRecentQuantity") STAT(st_recent_di, "mostRecentQuantityDateInterval") STAT(st_sum, "sumQuantity")
STAT(st_dur, "duration")
static id col_stats(id s, SEL c) { (void)c; id a = st_get(s, "_statistics"); return a ? a : MSG0(id, cls("NSArray"), "array"); }
static int date_in(id d, id st) {
    id a = MSG0(id, st, "startDate"), b = MSG0(id, st, "endDate");
    return a && b && MSG(double, d, "timeIntervalSinceDate:", a) >= 0 && MSG(double, d, "timeIntervalSinceDate:", b) < 0;
}
static id col_for_date(id s, SEL c, id date) {
    (void)c;
    id a = col_stats(s, 0);
    u64 n = MSG0(u64, a, "count");
    for (u64 i = 0; date && i < n; i++) { id st = MSG(id, a, "objectAtIndex:", i); if (date_in(date, st)) return st; }
    return 0;
}
static void col_enum(id s, SEL c, id from, id to, void *blk) {
    (void)c;
    if (!blk) return;
    id a = col_stats(s, 0);
    u64 n = MSG0(u64, a, "count");
    BOOL stop = NO;
    for (u64 i = 0; i < n && !stop; i++) {
        id st = MSG(id, a, "objectAtIndex:", i);
        id sd = MSG0(id, st, "startDate");
        if (from && sd && MSG(double, sd, "timeIntervalSinceDate:", from) < 0) continue;
        if (to && sd && MSG(double, sd, "timeIntervalSinceDate:", to) > 0) continue;
        ((void (*)(void *, id, BOOL *))INV(blk))(blk, st, &stop);
    }
}
static id col_sources(id s, SEL c) {
    (void)c;
    id out = MSG0(id, cls("NSMutableSet"), "set");
    id a = col_stats(s, 0);
    u64 n = MSG0(u64, a, "count");
    for (u64 i = 0; i < n; i++) {
        id srcs = MSG0(id, MSG(id, a, "objectAtIndex:", i), "sources");
        if (srcs) MSG(void, out, "addObjectsFromArray:", srcs);
    }
    return out;
}

/* ---------------------------------------------------------------- HKHealthStore */
static BOOL hs_available(id k, SEL c) { (void)k; (void)c; return NO; }
static BOOL hs_records(id s, SEL c) { (void)s; (void)c; return NO; }
static long hs_status(id s, SEL c, id type) { (void)s; (void)c; (void)type; return 0; }   /* HKAuthorizationStatusNotDetermined */
static id hs_earliest(id s, SEL c) { (void)s; (void)c; return MSG0(id, cls("NSDate"), "distantPast"); }
static void hs_BE_1(id s, SEL c, id a, void *b) { (void)c; (void)a; call_later(b, cb_BE, s); }
static void hs_BE_2(id s, SEL c, id a, id x, void *b) { (void)c; (void)a; (void)x; call_later(b, cb_BE, s); }
static void hs_BE_3(id s, SEL c, id a, id x, id y, void *b) { (void)c; (void)a; (void)x; (void)y; call_later(b, cb_BE, s); }
static void hs_BE_0(id s, SEL c, void *b) { (void)c; call_later(b, cb_BE, s); }
static void hs_BE_q(id s, SEL c, id a, long f, void *b) { (void)c; (void)a; (void)f; call_later(b, cb_BE, s); }
static void hs_qE_2(id s, SEL c, id a, id x, void *b) { (void)c; (void)a; (void)x; call_later(b, cb_qE, s); }
static void hs_oE_1(id s, SEL c, id a, void *b) { (void)c; (void)a; call_later(b, cb_oE, s); }
static void hs_oE_0(id s, SEL c, void *b) { (void)c; call_later(b, cb_oE, s); }
static void hs_BqE_2(id s, SEL c, id a, id x, void *b) { (void)c; (void)a; (void)x; call_later(b, cb_BqE, s); }
static void hs_split(id s, SEL c, id q, id a, id x, void *b) { (void)c; (void)q; (void)a; (void)x; call_later(b, cb_ooE, s); }
static id hs_char(id s, SEL c, id *err) { (void)s; (void)c; if (err) *err = err_unavailable(); return 0; }
/* a consulta: o bloco de resultado (do init ou das propriedades) recebe o erro numa fila de fundo */
static const char *const QUERY_PROPS[] = {"initialResultsHandler", "statisticsUpdateHandler", "updateHandler", 0};
static void hs_execute(id s, SEL c, id q) {
    (void)s; (void)c;
    if (!q) { raise_arg("query must not be nil"); return; }
    if (st_get(q, "_hk_executed")) { raise_arg("Queries cannot be executed more than once"); return; }
    st_put(q, "_hk_executed", num_b(YES));
    st_put(q, "_hk_stopped", 0);
    id b = st_get(q, "_hk_handler");
    hk_call_fn fn = b ? bsig_fn(id_cstr(st_get(q, "_hk_bsig"))) : 0;
    for (int i = 0; !fn && QUERY_PROPS[i]; i++) {
        b = st_get(q, QUERY_PROPS[i]);
        if (!b) continue;
        char set[96];
        setter_name(QUERY_PROPS[i], set, sizeof set);
        const hk_desc_t *d = find_desc(object_getClass(q), set);
        fn = d ? bsig_fn(d->bsig) : 0;
    }
    if (b && fn) call_later(b, fn, q);
}
static void hs_stop(id s, SEL c, id q) { (void)s; (void)c; if (q) st_put(q, "_hk_stopped", num_b(YES)); }
/* sessões de treino pelo store (API antiga): o delegado da sessão recebe o erro */
static void session_fail(id session) {
    id d = session ? st_get(session, "delegate") : 0;
    SEL sel = sel_registerName("workoutSession:didFailWithError:");
    if (d && cx_responds(object_getClass(d), sel)) ((void (*)(id, SEL, id, id))objc_msgSend)(d, sel, session, err_unavailable());
}
static void hs_session(id s, SEL c, id session) { (void)s; (void)c; session_fail(session); }

/* ---------------------------------------------------------------- HKWorkoutSession, construtores */
static id ws_init_err(id s, SEL c, id a, id b, id *err) {
    (void)c; (void)a; (void)b;
    if (err) *err = err_unavailable();
    if (s) objc_release(s);
    return 0;
}
static id ws_init_err2(id s, SEL c, id a, id *err) { return ws_init_err(s, c, a, 0, err); }
static id ws_init_old(id s, SEL c, long type, long loc) {
    (void)c;
    if (!s) return 0;
    st_put(s, "activityType", cx_num_i(type));
    st_put(s, "locationType", cx_num_i(loc));
    return s;
}
static void ws_fail(id s, SEL c) { (void)c; session_fail(s); }
static void ws_fail_date(id s, SEL c, id d) { (void)c; (void)d; session_fail(s); }
static void ws_fail_new_activity(id s, SEL c, id cfg, id d, id m) { (void)c; (void)cfg; (void)d; (void)m; session_fail(s); }
static id ws_builder(id s, SEL c) {
    (void)c;
    id b = st_get(s, "_builder");
    if (b) return b;
    b = MSG(id, MSG0(id, cls("HKLiveWorkoutBuilder"), "alloc"), "initWithHealthStore:configuration:device:",
            (id)0, st_get(s, "workoutConfiguration"), (id)0);
    if (!b) return 0;
    st_put(b, "workoutSession", s);
    st_put(s, "_builder", b);
    objc_release(b);
    return b;
}
static void ws_BE(id s, SEL c, void *b) { (void)c; call_later(b, cb_BE, s); }
static void ws_send(id s, SEL c, id data, void *b) { (void)c; (void)data; call_later(b, cb_BE, s); }
/* HKWorkoutBuilder: o que vai para o banco de saúde falha; o que é só memória (eventos, metadados) fica guardado */
static void wb_add_array(id s, const char *key, id items) {
    if (!items) return;
    id cur = st_get(s, key);
    id m = cur ? MSG0(id, cur, "mutableCopy") : MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    MSG(void, m, "addObjectsFromArray:", items);
    st_put_copy(s, key, m);
    objc_release(m);
}
static void wb_begin(id s, SEL c, id d, void *b) { (void)c; (void)d; call_later(b, cb_BE, s); }
static void wb_add_samples(id s, SEL c, id items, void *b) { (void)c; (void)items; call_later(b, cb_BE, s); }
static void wb_add_events(id s, SEL c, id items, void *b) { (void)c; wb_add_array(s, "workoutEvents", items); call_later(b, cb_BE, s); }
static void wb_add_meta(id s, SEL c, id meta, void *b) {
    (void)c;
    id cur = st_get(s, "metadata");
    id m = cur ? MSG0(id, cur, "mutableCopy") : MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init");
    if (meta) MSG(void, m, "addEntriesFromDictionary:", meta);
    st_put_copy(s, "metadata", m);
    objc_release(m);
    call_later(b, cb_BE, s);
}
static void wb_add_activity(id s, SEL c, id act, void *b) {
    (void)c;
    id one = act ? MSG(id, cls("NSArray"), "arrayWithObject:", act) : 0;
    if (one) wb_add_array(s, "workoutActivities", one);
    call_later(b, cb_BE, s);
}
static void wb_update(id s, SEL c, id uuid, id x, void *b) { (void)c; (void)uuid; (void)x; call_later(b, cb_BE, s); }
static void wb_end(id s, SEL c, id d, void *b) { (void)c; (void)d; call_later(b, cb_BE, s); }
static void wb_finish(id s, SEL c, void *b) { (void)c; call_later(b, cb_oE, s); }
static void wb_discard(id s, SEL c) { (void)c; st_put(s, "_hk_discarded", num_b(YES)); }
static double wb_elapsed(id s, SEL c, id date) {
    (void)c;
    id st = st_get(s, "startDate");
    return st && date ? MSG(double, date, "timeIntervalSinceDate:", st) : 0;
}
static id wb_stats(id s, SEL c, id type) { return wk_stats_for(s, c, type); }
static id wb_series(id s, SEL c, id type) { (void)s; (void)c; (void)type; return 0; }   /* sem banco de saúde, sem série */
static void lds_enable(id s, SEL c, id type, id pred) {
    (void)c; (void)pred;
    if (!type) return;
    id cur = st_get(s, "typesToCollect");
    id m = cur ? MSG0(id, cur, "mutableCopy") : MSG0(id, MSG0(id, cls("NSMutableSet"), "alloc"), "init");
    MSG(void, m, "addObject:", type);
    st_put_copy(s, "typesToCollect", m);
    objc_release(m);
}
static void lds_disable(id s, SEL c, id type) {
    (void)c;
    id cur = st_get(s, "typesToCollect");
    if (!cur || !type) return;
    id m = MSG0(id, cur, "mutableCopy");
    MSG(void, m, "removeObject:", type);
    st_put_copy(s, "typesToCollect", m);
    objc_release(m);
}
/* séries (batimentos, rota, quantidade): os dados entram na memória; gravar falha */
static void sb_add_beat(id s, SEL c, double t, BOOL gap, void *b) { (void)c; (void)t; (void)gap; call_later(b, cb_BE, s); }
static void sb_add_meta(id s, SEL c, id meta, void *b) { wb_add_meta(s, c, meta, b); }
static void sb_finish(id s, SEL c, void *b) { (void)c; call_later(b, cb_oE, s); }
static void sb_route_insert(id s, SEL c, id locs, void *b) { (void)c; wb_add_array(s, "_routeData", locs); call_later(b, cb_BE, s); }
static void sb_route_finish(id s, SEL c, id w, id m, void *b) { (void)c; (void)w; (void)m; call_later(b, cb_oE, s); }
static void sb_discard(id s, SEL c) { (void)c; st_put(s, "_hk_discarded", num_b(YES)); }
static BOOL qsb_insert(id s, SEL c, id q, id when, id *err) {
    (void)c;
    if (err) *err = 0;
    if (!q || !when) { if (err) *err = hk_error(HKErrorInvalidArgument, "Invalid quantity or date"); return NO; }
    id t = st_get(s, "quantityType");
    if (t && !qt_compatible(t, 0, MSG0(id, q, "_unit"))) { if (err) *err = hk_error(HKErrorInvalidArgument, "Quantity is not compatible with the series type"); return NO; }
    id two[2] = {q, when};
    id pair = MSG(id, cls("NSArray"), "arrayWithObjects:count:", two, (u64)2);
    id one = MSG(id, cls("NSArray"), "arrayWithObject:", pair);
    wb_add_array(s, "_series", one);
    return YES;
}
static void qsb_finish2(id s, SEL c, id m, id end, void *b) { (void)c; (void)m; (void)end; call_later(b, cb_oE, s); }
static void qsb_finish1(id s, SEL c, id m, void *b) { (void)c; (void)m; call_later(b, cb_oE, s); }
/* HKAttachmentStore: os anexos moram no banco de saúde */
static void as_add(id s, SEL c, id o, id n, id t, id u, id m, void *b) { (void)c; (void)o; (void)n; (void)t; (void)u; (void)m; call_later(b, cb_oE, s); }
static void as_remove(id s, SEL c, id a, id o, void *b) { (void)c; (void)a; (void)o; call_later(b, cb_BE, s); }
static void as_get(id s, SEL c, id o, void *b) { (void)c; (void)o; call_later(b, cb_oE, s); }
static id as_progress(id s, SEL c, id a, void *b, hk_call_fn fn) {
    (void)c; (void)a;
    call_later(b, fn, s);
    id p = MSG(id, cls("NSProgress"), "progressWithTotalUnitCount:", (i64)0);
    return p;
}
static id as_data(id s, SEL c, id a, void *b) { return as_progress(s, c, a, b, cb_oE); }
static void cb_oYE(void *b, id q, id e) { (void)q; ((void (*)(void *, id, id, BOOL))INV(b))(b, 0, e, YES); }   /* (data, error, done) */
static id as_stream(id s, SEL c, id a, void *b) { return as_progress(s, c, a, b, cb_oYE); }

/* ---------------------------------------------------------------- outros métodos de dados */
static id sum_datecomps(id s, SEL c, id cal) {
    (void)c;
    id dc = st_get(s, "_dateComponents");
    if (!dc) return 0;
    id cp = MSG0(id, dc, "copy");
    if (cal) MSG(void, cp, "setCalendar:", cal);
    return objc_autorelease(cp);
}
static id ecg_lead(id s, SEL c, long lead) {
    (void)c;
    id d = st_get(s, "_leads");
    return d ? MSG(id, d, "objectForKey:", cx_num_i(lead)) : 0;
}

/* ---------------------------------------------------------------- predicados de HKQuery */
static id pred_args(const char *fmt, id *args, u64 n) {
    id arr = MSG(id, cls("NSArray"), "arrayWithObjects:count:", args, n);
    return MSG(id, cls("NSPredicate"), "predicateWithFormat:argumentArray:", cx_str(fmt), arr);
}
static id pred1(const char *fmt, id a) { id v[1] = {a}; return pred_args(fmt, v, a ? 1 : 0); }
static id pred2(const char *fmt, id a, id b) { id v[2] = {a, b}; return pred_args(fmt, v, 2); }
static id pred3(const char *fmt, id a, id b, id c) { id v[3] = {a, b, c}; return pred_args(fmt, v, 3); }
static id and2(id a, id b) {
    if (!a) return b;
    if (!b) return a;
    id v[2] = {a, b};
    id arr = MSG(id, cls("NSArray"), "arrayWithObjects:count:", v, (u64)2);
    return MSG(id, cls("NSCompoundPredicate"), "andPredicateWithSubpredicates:", arr);
}
/* NSPredicateOperatorType -> operador do formato */
static const char *op_str(long op) {
    switch (op) {
    case 0: return "<"; case 1: return "<="; case 2: return ">"; case 3: return ">="; case 4: return "=="; case 5: return "!=";
    case 6: return "MATCHES"; case 7: return "LIKE"; case 8: return "BEGINSWITH"; case 9: return "ENDSWITH"; case 10: return "IN";
    case 99: return "CONTAINS"; case 100: return "BETWEEN";
    }
    return "==";
}
static id pred_op(const char *key, long op, id val) {
    char f[64];
    snprintf(f, sizeof f, "%%K %s %%@", op_str(op));
    return pred2(f, cx_str(key), val);
}
static id pr_meta_key(id k, SEL c, id key) {
    (void)k; (void)c;
    char f[200];
    snprintf(f, sizeof f, "metadata.%s != nil", id_cstr(key) ? id_cstr(key) : "");
    return pred_args(f, 0, 0);
}
static id pr_meta_values(id k, SEL c, id key, id vals) {
    (void)k; (void)c;
    char f[200];
    snprintf(f, sizeof f, "metadata.%s IN %%@", id_cstr(key) ? id_cstr(key) : "");
    return pred1(f, vals);
}
static id pr_meta_op(id k, SEL c, id key, long op, id val) {
    (void)k; (void)c;
    char f[220];
    snprintf(f, sizeof f, "metadata.%s %s %%@", id_cstr(key) ? id_cstr(key) : "", op_str(op));
    return pred1(f, val);
}
static id set_of(id o) { return o ? MSG(id, cls("NSSet"), "setWithObject:", o) : MSG0(id, cls("NSSet"), "set"); }
static id pr_source(id k, SEL c, id s) { (void)k; (void)c; return pred2("%K IN %@", cx_str("source"), set_of(s)); }
static id pr_sources(id k, SEL c, id s) { (void)k; (void)c; return pred2("%K IN %@", cx_str("source"), s); }
static id pr_revisions(id k, SEL c, id s) { (void)k; (void)c; return pred2("%K IN %@", cx_str("sourceRevision"), s); }
static id pr_devices(id k, SEL c, id s) { (void)k; (void)c; return pred2("%K IN %@", cx_str("device"), s); }
static id pr_device_prop(id k, SEL c, id key, id vals) {
    (void)k; (void)c;
    char f[160];
    snprintf(f, sizeof f, "device.%s IN %%@", id_cstr(key) ? id_cstr(key) : "");
    return pred1(f, vals);
}
static id pr_uuid(id k, SEL c, id u) { (void)k; (void)c; return pred2("%K IN %@", cx_str("UUID"), set_of(u)); }
static id pr_uuids(id k, SEL c, id u) { (void)k; (void)c; return pred2("%K IN %@", cx_str("UUID"), u); }
static id pr_no_corr(id k, SEL c) { (void)k; (void)c; return pred_args("correlation == nil", 0, 0); }
static id pr_workout(id k, SEL c, id w) { (void)k; (void)c; return pred2("%K == %@", cx_str("workout"), w); }
static id pr_ecg(id k, SEL c, id e) { (void)k; (void)c; return pred2("%K == %@", cx_str("electrocardiogram"), e); }
static id pr_effort(id k, SEL c, id w, id a) {
    (void)k; (void)c;
    id p = pred2("%K == %@", cx_str("workout"), w);
    return a ? and2(p, pred2("%K == %@", cx_str("workoutActivity"), a)) : p;
}
/* intervalo de datas (HKQueryOptionStrictStartDate = 1, StrictEndDate = 2): sem opção, as amostras que cruzam o
 * intervalo; com StrictStartDate, as que começam nele; com StrictEndDate, as que terminam nele */
static id date_range(const char *sk, const char *ek, id start, id end, long opt) {
    id p = 0;
    if (start) p = and2(p, pred2("%K >= %@", cx_str(opt & 1 ? sk : ek), start));
    if (end) p = and2(p, pred2("%K < %@", cx_str(opt & 2 ? ek : sk), end));
    if (end && (opt & 2) && !(opt & 1)) p = and2(p, pred2("%K < %@", cx_str(sk), end));
    if (start && (opt & 1) && (opt & 2)) p = and2(p, pred2("%K < %@", cx_str(sk), end ? end : MSG0(id, cls("NSDate"), "distantFuture")));
    return p ? p : MSG(id, cls("NSPredicate"), "predicateWithValue:", YES);
}
static id pr_dates(id k, SEL c, id s, id e, long o) { (void)k; (void)c; return date_range("startDate", "endDate", s, e, o); }
static id pr_act_dates(id k, SEL c, id s, id e, long o) { (void)k; (void)c; return date_range("activityStartDate", "activityEndDate", s, e, o); }
static id pr_qty(id k, SEL c, long op, id q) { (void)k; (void)c; return pred_op("quantity", op, q); }
static id pr_cat(id k, SEL c, long op, long v) { (void)k; (void)c; return pred_op("value", op, cx_num_i(v)); }
static id pr_cat_values(id k, SEL c, id vals) { (void)k; (void)c; return pred2("%K IN %@", cx_str("value"), vals); }
static id pr_wk_type(id k, SEL c, long t) { (void)k; (void)c; return pred2("%K == %@", cx_str("workoutType"), cx_num_i(t)); }
static id pr_wk_dur(id k, SEL c, long op, double d) { (void)k; (void)c; return pred_op("duration", op, cx_num_d(d)); }
static id pr_wk_energy(id k, SEL c, long op, id q) { (void)k; (void)c; return pred_op("totalEnergyBurned", op, q); }
static id pr_wk_dist(id k, SEL c, long op, id q) { (void)k; (void)c; return pred_op("totalDistance", op, q); }
static id pr_wk_strokes(id k, SEL c, long op, id q) { (void)k; (void)c; return pred_op("totalSwimmingStrokeCount", op, q); }
static id pr_wk_flights(id k, SEL c, long op, id q) { (void)k; (void)c; return pred_op("totalFlightsClimbed", op, q); }
static id stat_pred(const char *key, long op, id type, id q) {
    char f[96];
    snprintf(f, sizeof f, "%s.%%@ %s %%@", key, op_str(op));
    return pred2(f, type ? MSG0(id, type, "identifier") : cx_str(""), q);
}
static id pr_wk_sum(id k, SEL c, long op, id t, id q) { (void)k; (void)c; return stat_pred("sumQuantity", op, t, q); }
static id pr_wk_minq(id k, SEL c, long op, id t, id q) { (void)k; (void)c; return stat_pred("minimumQuantity", op, t, q); }
static id pr_wk_maxq(id k, SEL c, long op, id t, id q) { (void)k; (void)c; return stat_pred("maximumQuantity", op, t, q); }
static id pr_wk_avgq(id k, SEL c, long op, id t, id q) { (void)k; (void)c; return stat_pred("averageQuantity", op, t, q); }
static id pr_act_type(id k, SEL c, long t) { (void)k; (void)c; return pred2("%K == %@", cx_str("activityType"), cx_num_i(t)); }
static id pr_act_dur(id k, SEL c, long op, double d) { (void)k; (void)c; return pred_op("activityDuration", op, cx_num_d(d)); }
static id pr_act_sum(id k, SEL c, long op, id t, id q) { (void)k; (void)c; return stat_pred("activitySumQuantity", op, t, q); }
static id pr_act_minq(id k, SEL c, long op, id t, id q) { (void)k; (void)c; return stat_pred("activityMinimumQuantity", op, t, q); }
static id pr_act_maxq(id k, SEL c, long op, id t, id q) { (void)k; (void)c; return stat_pred("activityMaximumQuantity", op, t, q); }
static id pr_act_avgq(id k, SEL c, long op, id t, id q) { (void)k; (void)c; return stat_pred("activityAverageQuantity", op, t, q); }
static id pr_wk_act(id k, SEL c, id p) {
    (void)k; (void)c;
    id v[1] = {p ? p : MSG(id, cls("NSPredicate"), "predicateWithValue:", YES)};
    id arr = MSG(id, cls("NSArray"), "arrayWithObjects:count:", v, (u64)1);
    return MSG(id, cls("NSCompoundPredicate"), "andPredicateWithSubpredicates:", arr);
}
static id pr_summary(id k, SEL c, id dc) { (void)k; (void)c; return pred2("%K == %@", cx_str("dateComponents"), dc); }
static id pr_summaries(id k, SEL c, id a, id b) {
    (void)k; (void)c;
    return and2(pred2("%K >= %@", cx_str("dateComponents"), a), pred2("%K <= %@", cx_str("dateComponents"), b));
}
static id pr_fhir_type(id k, SEL c, id t) { (void)k; (void)c; return pred2("%K == %@", cx_str("FHIRResource.resourceType"), t); }
static id pr_fhir_src(id k, SEL c, id s, id t, id i) {
    (void)k; (void)c;
    return and2(pred2("%K IN %@", cx_str("source"), set_of(s)),
                and2(pred2("%K == %@", cx_str("FHIRResource.resourceType"), t), pred2("%K == %@", cx_str("FHIRResource.identifier"), i)));
}
static id pr_ecg_class(id k, SEL c, long v) { (void)k; (void)c; return pred2("%K == %@", cx_str("ecg_public_classification"), cx_num_i(v)); }
static id pr_ecg_sym(id k, SEL c, long v) { (void)k; (void)c; return pred2("%K == %@", cx_str("ecg_symptoms_status"), cx_num_i(v)); }
static id pr_vcr(id k, SEL c, id di) {
    (void)k; (void)c;
    id s = di ? MSG0(id, di, "startDate") : 0, e = di ? MSG0(id, di, "endDate") : 0;
    return and2(s ? pred2("%K >= %@", cx_str("relevantDate"), s) : 0, e ? pred2("%K <= %@", cx_str("relevantDate"), e) : 0);
}
static id pr_som_valence(id k, SEL c, double v, long op) { (void)k; (void)c; return pred_op("valence", op, cx_num_d(v)); }
static id pr_som_kind(id k, SEL c, long v) { (void)k; (void)c; return pred2("%K == %@", cx_str("kind"), cx_num_i(v)); }
static id pr_som_label(id k, SEL c, long v) { (void)k; (void)c; return pred2("%K CONTAINS %@", cx_str("labels"), cx_num_i(v)); }
static id pr_som_assoc(id k, SEL c, long v) { (void)k; (void)c; return pred2("%K CONTAINS %@", cx_str("associations"), cx_num_i(v)); }
static id pr_dose_status(id k, SEL c, long v) { (void)k; (void)c; return pred2("%K == %@", cx_str("status"), cx_num_i(v)); }
static id pr_dose_statuses(id k, SEL c, id v) { (void)k; (void)c; return pred2("%K IN %@", cx_str("status"), v); }
static id pr_dose_date(id k, SEL c, id d) { (void)k; (void)c; return pred2("%K == %@", cx_str("scheduledDate"), d); }
static id pr_dose_dates(id k, SEL c, id d) { (void)k; (void)c; return pred2("%K IN %@", cx_str("scheduledDate"), d); }
static id pr_dose_range(id k, SEL c, id a, id b) {
    (void)k; (void)c;
    return and2(a ? pred2("%K >= %@", cx_str("scheduledDate"), a) : 0, b ? pred2("%K < %@", cx_str("scheduledDate"), b) : 0);
}
static id pr_dose_concept(id k, SEL c, id i) { (void)k; (void)c; return pred2("%K == %@", cx_str("medicationConceptIdentifier"), i); }
static id pr_dose_concepts(id k, SEL c, id i) { (void)k; (void)c; return pred2("%K IN %@", cx_str("medicationConceptIdentifier"), i); }
static id pr_med_archived(id k, SEL c, BOOL v) { (void)k; (void)c; return pred2("%K == %@", cx_str("isArchived"), num_b(v)); }
static id pr_med_schedule(id k, SEL c, BOOL v) { (void)k; (void)c; return pred2("%K == %@", cx_str("hasSchedule"), num_b(v)); }
static const struct { const char *sel; void *imp; } QUERY_PREDS[] = {
    {"predicateForObjectsWithMetadataKey:", pr_meta_key}, {"predicateForObjectsWithMetadataKey:allowedValues:", pr_meta_values},
    {"predicateForObjectsWithMetadataKey:operatorType:value:", pr_meta_op}, {"predicateForObjectsFromSource:", pr_source},
    {"predicateForObjectsFromSources:", pr_sources}, {"predicateForObjectsFromSourceRevisions:", pr_revisions},
    {"predicateForObjectsFromDevices:", pr_devices}, {"predicateForObjectsWithDeviceProperty:allowedValues:", pr_device_prop},
    {"predicateForObjectWithUUID:", pr_uuid}, {"predicateForObjectsWithUUIDs:", pr_uuids},
    {"predicateForObjectsWithNoCorrelation", pr_no_corr}, {"predicateForObjectsFromWorkout:", pr_workout},
    {"predicateForObjectsAssociatedWithElectrocardiogram:", pr_ecg},
    {"predicateForWorkoutEffortSamplesRelatedToWorkout:activity:", pr_effort},
    {"predicateForSamplesWithStartDate:endDate:options:", pr_dates},
    {"predicateForQuantitySamplesWithOperatorType:quantity:", pr_qty},
    {"predicateForCategorySamplesWithOperatorType:value:", pr_cat}, {"predicateForCategorySamplesEqualToValues:", pr_cat_values},
    {"predicateForWorkoutsWithWorkoutActivityType:", pr_wk_type}, {"predicateForWorkoutsWithOperatorType:duration:", pr_wk_dur},
    {"predicateForWorkoutsWithOperatorType:totalEnergyBurned:", pr_wk_energy},
    {"predicateForWorkoutsWithOperatorType:totalDistance:", pr_wk_dist},
    {"predicateForWorkoutsWithOperatorType:totalSwimmingStrokeCount:", pr_wk_strokes},
    {"predicateForWorkoutsWithOperatorType:totalFlightsClimbed:", pr_wk_flights},
    {"predicateForWorkoutsWithOperatorType:quantityType:sumQuantity:", pr_wk_sum},
    {"predicateForWorkoutsWithOperatorType:quantityType:minimumQuantity:", pr_wk_minq},
    {"predicateForWorkoutsWithOperatorType:quantityType:maximumQuantity:", pr_wk_maxq},
    {"predicateForWorkoutsWithOperatorType:quantityType:averageQuantity:", pr_wk_avgq},
    {"predicateForWorkoutActivitiesWithWorkoutActivityType:", pr_act_type},
    {"predicateForWorkoutActivitiesWithOperatorType:duration:", pr_act_dur},
    {"predicateForWorkoutActivitiesWithStartDate:endDate:options:", pr_act_dates},
    {"predicateForWorkoutActivitiesWithOperatorType:quantityType:sumQuantity:", pr_act_sum},
    {"predicateForWorkoutActivitiesWithOperatorType:quantityType:minimumQuantity:", pr_act_minq},
    {"predicateForWorkoutActivitiesWithOperatorType:quantityType:maximumQuantity:", pr_act_maxq},
    {"predicateForWorkoutActivitiesWithOperatorType:quantityType:averageQuantity:", pr_act_avgq},
    {"predicateForWorkoutsWithActivityPredicate:", pr_wk_act}, {"predicateForActivitySummaryWithDateComponents:", pr_summary},
    {"predicateForActivitySummariesBetweenStartDateComponents:endDateComponents:", pr_summaries},
    {"predicateForClinicalRecordsWithFHIRResourceType:", pr_fhir_type},
    {"predicateForClinicalRecordsFromSource:FHIRResourceType:identifier:", pr_fhir_src},
    {"predicateForElectrocardiogramsWithClassification:", pr_ecg_class},
    {"predicateForElectrocardiogramsWithSymptomsStatus:", pr_ecg_sym},
    {"predicateForVerifiableClinicalRecordsWithRelevantDateWithinDateInterval:", pr_vcr},
    {"predicateForStatesOfMindWithValence:operatorType:", pr_som_valence}, {"predicateForStatesOfMindWithKind:", pr_som_kind},
    {"predicateForStatesOfMindWithLabel:", pr_som_label}, {"predicateForStatesOfMindWithAssociation:", pr_som_assoc},
    {"predicateForMedicationDoseEventWithStatus:", pr_dose_status}, {"predicateForMedicationDoseEventWithStatuses:", pr_dose_statuses},
    {"predicateForMedicationDoseEventWithScheduledDate:", pr_dose_date},
    {"predicateForMedicationDoseEventWithScheduledDates:", pr_dose_dates},
    {"predicateForMedicationDoseEventWithScheduledStartDate:endDate:", pr_dose_range},
    {"predicateForMedicationDoseEventWithMedicationConceptIdentifier:", pr_dose_concept},
    {"predicateForMedicationDoseEventWithMedicationConceptIdentifiers:", pr_dose_concepts},
    {"predicateForUserAnnotatedMedicationsWithIsArchived:", pr_med_archived},
    {"predicateForUserAnnotatedMedicationsWithHasSchedule:", pr_med_schedule},
};

/* ---------------------------------------------------------------- funções C */
enum { HKAppleWalkingSteadinessUnsupported = 125 };
/* o macOS não tem a medida de estabilidade da marcha: as três funções respondem como no Mac (erro 125, 0 %) */
BOOL HKAppleWalkingSteadinessClassificationForQuantity(id value, long *out, id *err) {
    (void)value;
    if (out) *out = 0;
    if (err) *err = hk_error(HKAppleWalkingSteadinessUnsupported, "Walking steadiness APIs are not supported on macOS");
    return NO;
}
id HKAppleWalkingSteadinessMinimumQuantityForClassification(long c) { (void)c; return cx_hk_quantity(cx_hk_unit_named("%"), 0); }
id HKAppleWalkingSteadinessMaximumQuantityForClassification(long c) { (void)c; return cx_hk_quantity(cx_hk_unit_named("%"), 0); }
/* distúrbios respiratórios no sono: "elevado" a partir de 11 eventos (limite medido no macOS); negativo -> nil */
id HKAppleSleepingBreathingDisturbancesClassificationForQuantity(id value) {
    id cnt = cx_hk_unit_named("count");
    if (!value || !MSG(BOOL, value, "isCompatibleWithUnit:", cnt)) return 0;
    double v = cx_hk_quantity_value(value, cnt);
    if (v < 0) return 0;
    return cx_num_i(v >= 11 ? 1 : 0);
}
id HKAppleSleepingBreathingDisturbancesMinimumQuantityForClassification(long c) {
    if (c != 0 && c != 1) {
        char m[64];
        snprintf(m, sizeof m, "Invalid classification: %ld", c);
        MSG(void, cls("NSException"), "raise:format:", cx_str("NSInternalInconsistencyException"), cx_str("%@"), cx_str(m));
        return 0;
    }
    return cx_hk_quantity(cx_hk_unit_named("count"), c ? 11 : 0);
}
/* HKCategoryValueSleepAnalysisAsleepUnspecified 1, AsleepCore 3, AsleepDeep 4, AsleepREM 5 */
id HKCategoryValueSleepAnalysisAsleepValues(void) {
    id v[4] = {cx_num_i(1), cx_num_i(3), cx_num_i(4), cx_num_i(5)};
    return MSG(id, cls("NSSet"), "setWithObjects:count:", v, (u64)4);
}

/* ---------------------------------------------------------------- inicialização */
typedef struct { const char *cls, *sel; void *imp; int meta; } hk_hand_t;
void cx_healthkit_init(void) {
    static int done;
    if (done++) return;
    hk_register();
    cx_healthkit_unit_init();
    static const hk_hand_t H[] = {
        /* tipos */
        {"HKObjectType", "quantityTypeForIdentifier:", ot_quantity, 1}, {"HKObjectType", "categoryTypeForIdentifier:", ot_category, 1},
        {"HKObjectType", "characteristicTypeForIdentifier:", ot_characteristic, 1},
        {"HKObjectType", "correlationTypeForIdentifier:", ot_correlation, 1}, {"HKObjectType", "documentTypeForIdentifier:", ot_document, 1},
        {"HKObjectType", "clinicalTypeForIdentifier:", ot_clinical, 1},
        {"HKObjectType", "scoredAssessmentTypeForIdentifier:", ot_scored, 1}, {"HKObjectType", "seriesTypeForIdentifier:", ot_series, 1},
        {"HKObjectType", "workoutType", ot_workout, 1}, {"HKObjectType", "activitySummaryType", ot_summary, 1},
        {"HKObjectType", "audiogramSampleType", ot_audiogram, 1}, {"HKObjectType", "electrocardiogramType", ot_ecg, 1},
        {"HKObjectType", "medicationDoseEventType", ot_dose, 1}, {"HKObjectType", "visionPrescriptionType", ot_vision, 1},
        {"HKObjectType", "stateOfMindType", ot_som, 1}, {"HKObjectType", "userAnnotatedMedicationType", ot_usermed, 1},
        {"HKSeriesType", "workoutRouteType", ot_route, 1}, {"HKSeriesType", "heartbeatSeriesType", ot_heartbeat, 1},
        {"HKObjectType", "identifier", ot_identifier, 0}, {"HKObjectType", "description", ot_identifier, 0},
        {"HKObjectType", "requiresPerObjectAuthorization", ot_perobj, 0}, {"HKObjectType", "isEqual:", ot_equal, 0},
        {"HKObjectType", "hash", ot_hash, 0}, {"HKObjectType", "copyWithZone:", ot_copy, 0},
        {"HKObjectType", "encodeWithCoder:", ot_encode, 0}, {"HKObjectType", "initWithCoder:", ot_decode, 0},
        {"HKSampleType", "isMaximumDurationRestricted", ot_maxr, 0}, {"HKSampleType", "maximumAllowedDuration", ot_maxd, 0},
        {"HKSampleType", "isMinimumDurationRestricted", ot_minr, 0}, {"HKSampleType", "minimumAllowedDuration", ot_mind, 0},
        {"HKSampleType", "allowsRecalibrationForEstimates", ot_recal, 0},
        {"HKQuantityType", "aggregationStyle", qt_aggregation, 0}, {"HKQuantityType", "isCompatibleWithUnit:", qt_compatible, 0},
        {"HKQuantityType", "canonicalUnit", qt_canonical, 0},
        /* objetos e amostras */
        {"HKObject", "UUID", obj_uuid, 0}, {"HKObject", "source", obj_source, 0}, {"HKObject", "sourceRevision", obj_revision, 0},
        {"HKObject", "isEqual:", obj_equal, 0}, {"HKObject", "hash", obj_hash, 0}, {"HKObject", "copyWithZone:", obj_copy, 0},
        {"HKSample", "sampleType", smp_type, 0}, {"HKSample", "hasUndeterminedDuration", smp_undetermined, 0},
        {"HKQuantitySample", "quantitySampleWithType:quantity:startDate:endDate:", qs_new4, 1},
        {"HKQuantitySample", "quantitySampleWithType:quantity:startDate:endDate:metadata:", qs_new5, 1},
        {"HKQuantitySample", "quantitySampleWithType:quantity:startDate:endDate:device:metadata:", qs_new6, 1},
        {"HKQuantitySample", "count", qs_count, 0},
        {"HKWorkout", "duration", wk_duration, 0}, {"HKWorkout", "statisticsForType:", wk_stats_for, 0},
        {"HKWorkoutActivity", "duration", wk_duration, 0}, {"HKWorkoutActivity", "statisticsForType:", wk_stats_for, 0},
        {"HKCorrelation", "objectsForType:", corr_objects_for, 0},
        {"HKScoredAssessment", "score", sc_score, 0}, {"HKGAD7Assessment", "risk", gad7_risk, 0}, {"HKPHQ9Assessment", "risk", phq9_risk, 0},
        {"HKStateOfMind", "valenceClassification", som_class, 0},
        {"HKCDADocumentSample", "CDADocumentSampleWithData:startDate:endDate:metadata:validationError:", cda_new, 1},
        {"HKFHIRVersion", "versionFromVersionString:error:", fhir_from_string, 1},
        {"HKFHIRVersion", "primaryDSTU2Version", fhir_dstu2, 1}, {"HKFHIRVersion", "primaryR4Version", fhir_r4, 1},
        {"HKSource", "defaultSource", src_default, 1}, {"HKSource", "isEqual:", src_equal, 0}, {"HKSource", "hash", src_hash, 0},
        {"HKDevice", "localDevice", dev_local, 1},
        {"HKActivitySummary", "dateComponentsForCalendar:", sum_datecomps, 0},
        {"HKElectrocardiogramVoltageMeasurement", "quantityForLead:", ecg_lead, 0},
        /* estatísticas */
        {"HKStatistics", "averageQuantity", st_avg, 0}, {"HKStatistics", "averageQuantityForSource:", st_avg_src, 0},
        {"HKStatistics", "minimumQuantity", st_min, 0}, {"HKStatistics", "minimumQuantityForSource:", st_min_src, 0},
        {"HKStatistics", "maximumQuantity", st_max, 0}, {"HKStatistics", "maximumQuantityForSource:", st_max_src, 0},
        {"HKStatistics", "mostRecentQuantity", st_recent, 0}, {"HKStatistics", "mostRecentQuantityForSource:", st_recent_src, 0},
        {"HKStatistics", "mostRecentQuantityDateInterval", st_recent_di, 0},
        {"HKStatistics", "mostRecentQuantityDateIntervalForSource:", st_recent_di_src, 0},
        {"HKStatistics", "sumQuantity", st_sum, 0}, {"HKStatistics", "sumQuantityForSource:", st_sum_src, 0},
        {"HKStatistics", "duration", st_dur, 0}, {"HKStatistics", "durationForSource:", st_dur_src, 0},
        {"HKStatisticsCollection", "statistics", col_stats, 0}, {"HKStatisticsCollection", "statisticsForDate:", col_for_date, 0},
        {"HKStatisticsCollection", "enumerateStatisticsFromDate:toDate:withBlock:", col_enum, 0},
        {"HKStatisticsCollection", "sources", col_sources, 0},
        /* banco de saúde */
        {"HKHealthStore", "isHealthDataAvailable", hs_available, 1}, {"HKHealthStore", "supportsHealthRecords", hs_records, 0},
        {"HKHealthStore", "authorizationStatusForType:", hs_status, 0},
        {"HKHealthStore", "requestAuthorizationToShareTypes:readTypes:completion:", hs_BE_2, 0},
        {"HKHealthStore", "requestPerObjectReadAuthorizationForType:predicate:completion:", hs_BE_2, 0},
        {"HKHealthStore", "getRequestStatusForAuthorizationToShareTypes:readTypes:completion:", hs_qE_2, 0},
        {"HKHealthStore", "handleAuthorizationForExtensionWithCompletion:", hs_BE_0, 0},
        {"HKHealthStore", "earliestPermittedSampleDate", hs_earliest, 0},
        {"HKHealthStore", "getEarliestAuthorizedSampleDateForTypes:completion:", hs_oE_1, 0},
        {"HKHealthStore", "saveObject:withCompletion:", hs_BE_1, 0}, {"HKHealthStore", "saveObjects:withCompletion:", hs_BE_1, 0},
        {"HKHealthStore", "deleteObject:withCompletion:", hs_BE_1, 0}, {"HKHealthStore", "deleteObjects:withCompletion:", hs_BE_1, 0},
        {"HKHealthStore", "deleteObjectsOfType:predicate:withCompletion:", hs_BqE_2, 0},
        {"HKHealthStore", "executeQuery:", hs_execute, 0}, {"HKHealthStore", "stopQuery:", hs_stop, 0},
        {"HKHealthStore", "splitTotalEnergy:startDate:endDate:resultsHandler:", hs_split, 0},
        {"HKHealthStore", "dateOfBirthWithError:", hs_char, 0}, {"HKHealthStore", "dateOfBirthComponentsWithError:", hs_char, 0},
        {"HKHealthStore", "biologicalSexWithError:", hs_char, 0}, {"HKHealthStore", "bloodTypeWithError:", hs_char, 0},
        {"HKHealthStore", "fitzpatrickSkinTypeWithError:", hs_char, 0}, {"HKHealthStore", "wheelchairUseWithError:", hs_char, 0},
        {"HKHealthStore", "activityMoveModeWithError:", hs_char, 0},
        {"HKHealthStore", "addSamples:toWorkout:completion:", hs_BE_2, 0},
        {"HKHealthStore", "startWorkoutSession:", hs_session, 0}, {"HKHealthStore", "endWorkoutSession:", hs_session, 0},
        {"HKHealthStore", "pauseWorkoutSession:", hs_session, 0}, {"HKHealthStore", "resumeWorkoutSession:", hs_session, 0},
        {"HKHealthStore", "startWatchAppWithWorkoutConfiguration:completion:", hs_BE_1, 0},
        {"HKHealthStore", "recoverActiveWorkoutSessionWithCompletion:", hs_oE_0, 0},
        {"HKHealthStore", "enableBackgroundDeliveryForType:frequency:withCompletion:", hs_BE_q, 0},
        {"HKHealthStore", "disableBackgroundDeliveryForType:withCompletion:", hs_BE_1, 0},
        {"HKHealthStore", "disableAllBackgroundDeliveryWithCompletion:", hs_BE_0, 0},
        {"HKHealthStore", "preferredUnitsForQuantityTypes:completion:", hs_oE_1, 0},
        {"HKHealthStore", "recalibrateEstimatesForSampleType:atDate:completion:", hs_BE_2, 0},
        {"HKHealthStore", "relateWorkoutEffortSample:withWorkout:activity:completion:", hs_BE_3, 0},
        {"HKHealthStore", "unrelateWorkoutEffortSample:fromWorkout:activity:completion:", hs_BE_3, 0},
        /* sessão e construtores */
        {"HKWorkoutSession", "initWithActivityType:locationType:", ws_init_old, 0},
        {"HKWorkoutSession", "initWithConfiguration:error:", ws_init_err2, 0},
        {"HKWorkoutSession", "initWithHealthStore:configuration:error:", ws_init_err, 0},
        {"HKWorkoutSession", "prepare", ws_fail, 0}, {"HKWorkoutSession", "startActivityWithDate:", ws_fail_date, 0},
        {"HKWorkoutSession", "stopActivityWithDate:", ws_fail_date, 0}, {"HKWorkoutSession", "end", ws_fail, 0},
        {"HKWorkoutSession", "pause", ws_fail, 0}, {"HKWorkoutSession", "resume", ws_fail, 0},
        {"HKWorkoutSession", "associatedWorkoutBuilder", ws_builder, 0},
        {"HKWorkoutSession", "beginNewActivityWithConfiguration:date:metadata:", ws_fail_new_activity, 0},
        {"HKWorkoutSession", "endCurrentActivityOnDate:", ws_fail_date, 0},
        {"HKWorkoutSession", "startMirroringToCompanionDeviceWithCompletion:", ws_BE, 0},
        {"HKWorkoutSession", "stopMirroringToCompanionDeviceWithCompletion:", ws_BE, 0},
        {"HKWorkoutSession", "sendDataToRemoteWorkoutSession:completion:", ws_send, 0},
        {"HKWorkoutBuilder", "beginCollectionWithStartDate:completion:", wb_begin, 0},
        {"HKWorkoutBuilder", "addSamples:completion:", wb_add_samples, 0},
        {"HKWorkoutBuilder", "addWorkoutEvents:completion:", wb_add_events, 0},
        {"HKWorkoutBuilder", "addMetadata:completion:", wb_add_meta, 0},
        {"HKWorkoutBuilder", "addWorkoutActivity:completion:", wb_add_activity, 0},
        {"HKWorkoutBuilder", "updateActivityWithUUID:endDate:completion:", wb_update, 0},
        {"HKWorkoutBuilder", "updateActivityWithUUID:addMedatata:completion:", wb_update, 0},
        {"HKWorkoutBuilder", "endCollectionWithEndDate:completion:", wb_end, 0},
        {"HKWorkoutBuilder", "finishWorkoutWithCompletion:", wb_finish, 0}, {"HKWorkoutBuilder", "discardWorkout", wb_discard, 0},
        {"HKWorkoutBuilder", "elapsedTimeAtDate:", wb_elapsed, 0}, {"HKWorkoutBuilder", "statisticsForType:", wb_stats, 0},
        {"HKWorkoutBuilder", "seriesBuilderForType:", wb_series, 0},
        {"HKLiveWorkoutDataSource", "enableCollectionForType:predicate:", lds_enable, 0},
        {"HKLiveWorkoutDataSource", "disableCollectionForType:", lds_disable, 0},
        {"HKSeriesBuilder", "discard", sb_discard, 0},
        {"HKHeartbeatSeriesBuilder", "addHeartbeatWithTimeIntervalSinceSeriesStartDate:precededByGap:completion:", sb_add_beat, 0},
        {"HKHeartbeatSeriesBuilder", "addMetadata:completion:", sb_add_meta, 0},
        {"HKHeartbeatSeriesBuilder", "finishSeriesWithCompletion:", sb_finish, 0},
        {"HKWorkoutRouteBuilder", "insertRouteData:completion:", sb_route_insert, 0},
        {"HKWorkoutRouteBuilder", "addMetadata:completion:", sb_add_meta, 0},
        {"HKWorkoutRouteBuilder", "finishRouteWithWorkout:metadata:completion:", sb_route_finish, 0},
        {"HKQuantitySeriesSampleBuilder", "insertQuantity:dateInterval:error:", qsb_insert, 0},
        {"HKQuantitySeriesSampleBuilder", "insertQuantity:date:error:", qsb_insert, 0},
        {"HKQuantitySeriesSampleBuilder", "finishSeriesWithMetadata:endDate:completion:", qsb_finish2, 0},
        {"HKQuantitySeriesSampleBuilder", "finishSeriesWithMetadata:completion:", qsb_finish1, 0},
        {"HKQuantitySeriesSampleBuilder", "discard", sb_discard, 0},
        {"HKAttachmentStore", "addAttachmentToObject:name:contentType:URL:metadata:completion:", as_add, 0},
        {"HKAttachmentStore", "removeAttachment:fromObject:completion:", as_remove, 0},
        {"HKAttachmentStore", "getAttachmentsForObject:completion:", as_get, 0},
        {"HKAttachmentStore", "getDataForAttachment:completion:", as_data, 0},
        {"HKAttachmentStore", "streamDataForAttachment:dataHandler:", as_stream, 0},
    };
    for (size_t i = 0; i < sizeof H / sizeof H[0]; i++) {
        cx_class_t *k = cx_class_named(H[i].cls);
        if (!k) continue;
        if (H[i].meta) cx_add_cmethod(k, H[i].sel, H[i].imp); else cx_add_method(k, H[i].sel, H[i].imp);
    }
    cx_class_t *q = cx_class_named("HKQuery");
    for (size_t i = 0; q && i < sizeof QUERY_PREDS / sizeof QUERY_PREDS[0]; i++) cx_add_cmethod(q, QUERY_PREDS[i].sel, QUERY_PREDS[i].imp);
    (void)cb_E;
}
