/*
 * mOS libSystem — Intents: as classes públicas do SDK que faltavam (intenções, respostas, resultados de resolução e os
 * objetos de dados: INCurrencyAmount, INTask, INRideOption, INFlightReservation...), mais o motor comum que também
 * registra as classes públicas do Core Spotlight (os métodos de serviço delas ficam em corespotlight_classes.c).
 *
 * Quase todas essas classes são recipientes de propriedades. Em vez de um arquivo por classe, as tabelas são geradas das
 * assinaturas dos headers do MacOSX.sdk (só nome da classe, superclasse, propriedades com tipo e atributos, e inits e
 * fábricas com os tipos e os nomes dos parâmetros):
 *   intents_tab_classes.inc       classes do Intents (nome, superclasse, propriedades, inits/fábricas)
 *   corespotlight_tab_classes.inc classes do Core Spotlight
 *   intents_tab_common.inc        um trampolim por assinatura de tipos (o IMP recebe os argumentos com o protótipo
 *                                 exato, nas duas arquiteturas), a tabela seletor -> tipos e chaves, e os acessores
 *                                 com getter= ("isCompleted" -> completed)
 * O gerador lê os headers e escreve os três .inc; ele não faz parte do build. Para refazer: um parser dos @interface
 * do Intents.framework e do CoreSpotlight.framework do SDK que produz, por classe, as linhas acima.
 *
 * O comportamento é o do macOS:
 *  - o init e a fábrica gravam cada argumento na propriedade de mesmo nome do parâmetro (os headers usam o nome da
 *    propriedade: initWithAmount:currencyCode: -> amount, currencyCode); o que é cópia (NSString, coleções) é copiado;
 *  - o getter devolve o que foi gravado, com o tipo do header (BOOL, NSInteger/enum, double, NSRange ou objeto); o que
 *    não foi gravado é nil/0, como num objeto recém-criado;
 *  - as classes de dados (NSCopying/NSSecureCoding no header, e as intenções e respostas) copiam, comparam (isEqual: e
 *    hash pelo valor) e se codificam com todas as propriedades;
 *  - os resultados de resolução guardam o tipo ("success", "disambiguation", "confirmationRequired", "unsupported"...)
 *    em _kind, como os de fw_intents_auth.c.
 * Serviço que o mOS não tem: não há Siri nem Atalhos. INPreferences diz "restrito" (o usuário não tem como autorizar)
 * e INVoiceShortcutCenter não tem atalhos de voz. As propriedades moram no mesmo dicionário do objeto que as
 * superclasses de fw_intents_auth.c usam (cx_pb_bag); as subclasses de INPerson (agentes_classes.c) usam a bolsa dele,
 * pelo valueForKey:/setValue:forKey:.
 */
#include "foundation.h"
#include "libc.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
const char *sel_getName(SEL s);
void _Block_release(const void *b);
id cx_pb_bag(id o);
id cx_pb_err(const char *dom, long code, const char *msg);

static id cls(const char *n) { return (id)cx_class_named(n); }

typedef struct { u64 location, length; } inc_range_t;
typedef union { id o; long q; BOOL b; double d; float f; inc_range_t r; } inc_arg_t;
typedef struct { const char *sel; void *imp; } inc_meth_t;                 /* sel com '-' (instância) ou '+' (classe) */
typedef struct { const char *sel, *cls, *types, *keys, *fixed; } inc_desc_t;
typedef struct { cx_class_t *c, *m; const char *name, *super; const char *const *props; const inc_meth_t *meths; int data; } inc_class_t;

static id inc_init(id s, SEL c, inc_arg_t *v, int n);
static id inc_new(id k, SEL c, inc_arg_t *v, int n);
#include "intents_tab_common.inc"
#include "intents_tab_classes.inc"
#include "corespotlight_tab_classes.inc"

/* ---------------------------------------------------------------- armazenamento */
static cx_class_t *g_person, *g_resolution;
static int is_person(id o) {
    cx_class_t *k = o ? object_getClass(o) : 0;
    return g_person && k && cx_is_subclass(k, g_person);
}
static id st_get(id o, const char *key) {
    if (is_person(o)) return MSG(id, o, "valueForKey:", cx_str(key));
    return MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(key));
}
static void st_put(id o, const char *key, id v) {
    if (is_person(o)) { MSG(void, o, "setValue:forKey:", v, cx_str(key)); return; }
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(key));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(key));
}
id cx_inc_get(id o, const char *key) { return st_get(o, key); }
void cx_inc_put(id o, const char *key, id v) { st_put(o, key, v); }

/* chave da propriedade de um acessor: apelido (getter=), "setFooBar:" -> fooBar ("setURL:" -> URL, como o KVC) */
static void acc_key(SEL c, char *out, size_t cap) {
    const char *s = sel_getName(c);
    size_t lo = 0, hi = sizeof INC_ALIAS / sizeof INC_ALIAS[0];
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        int r = strcmp(s, INC_ALIAS[mid].sel);
        if (!r) { snprintf(out, cap, "%s", INC_ALIAS[mid].key); return; }
        if (r < 0) hi = mid; else lo = mid + 1;
    }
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
static id num_b(BOOL b) { return MSG(id, cls("NSNumber"), "numberWithBool:", b); }
static id range_val(inc_range_t r) { return MSG(id, cls("NSValue"), "valueWithRange:", r); }

static id get_o(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); return st_get(s, k); }
static long get_q(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); id v = st_get(s, k); return v ? MSG0(long, v, "longValue") : 0; }
static BOOL get_B(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); id v = st_get(s, k); return v && MSG0(BOOL, v, "boolValue"); }
static double get_d(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); id v = st_get(s, k); return v ? MSG0(double, v, "doubleValue") : 0; }
static float get_f(id s, SEL c) { char k[96]; acc_key(c, k, sizeof k); id v = st_get(s, k); return v ? MSG0(float, v, "floatValue") : 0; }
static inc_range_t get_R(id s, SEL c) {
    char k[96];
    acc_key(c, k, sizeof k);
    id v = st_get(s, k);
    inc_range_t z = {0, 0};
    return v ? MSG0(inc_range_t, v, "rangeValue") : z;
}
static void set_o(id s, SEL c, id v) { char k[96]; acc_key(c, k, sizeof k); st_put(s, k, v); }
static void set_c(id s, SEL c, id v) {
    char k[96];
    acc_key(c, k, sizeof k);
    id cp = v ? MSG0(id, v, "copy") : 0;
    st_put(s, k, cp);
    if (cp) objc_release(cp);
}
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
static void set_R(id s, SEL c, inc_range_t v) { char k[96]; acc_key(c, k, sizeof k); st_put(s, k, range_val(v)); }

/* ---------------------------------------------------------------- inits e fábricas */
static const inc_class_t *find_class(const char *name) {
    for (size_t i = 0; i < sizeof IN_TAB / sizeof IN_TAB[0]; i++) if (!strcmp(IN_TAB[i].name, name)) return &IN_TAB[i];
    for (size_t i = 0; i < sizeof CS_TAB / sizeof CS_TAB[0]; i++) if (!strcmp(CS_TAB[i].name, name)) return &CS_TAB[i];
    return 0;
}
/* descrição do seletor para a classe (ou a primeira superclasse) que o declarou */
static const inc_desc_t *find_desc(cx_class_t *k, const char *sel) {
    size_t n = sizeof INC_DESC / sizeof INC_DESC[0], lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (strcmp(INC_DESC[mid].sel, sel) < 0) lo = mid + 1; else hi = mid;
    }
    if (lo >= n || strcmp(INC_DESC[lo].sel, sel)) return 0;
    if (!INC_DESC[lo].cls) return &INC_DESC[lo];
    for (cx_class_t *w = k; w; w = w->super) {
        const char *wn = cx_class_name(w);
        for (size_t i = lo; i < n && !strcmp(INC_DESC[i].sel, sel); i++)
            if (INC_DESC[i].cls && wn && !strcmp(INC_DESC[i].cls, wn)) return &INC_DESC[i];
    }
    return 0;
}
static int is_copyable_value(id v) {                              /* o que o init copia (como as propriedades copy) */
    static const char *const kinds[] = {"NSString", "NSArray", "NSDictionary", "NSSet", "NSData", "NSAttributedString", "NSOrderedSet", 0};
    cx_class_t *k = object_getClass(v);
    for (int i = 0; kinds[i]; i++) { cx_class_t *b = cx_class_named(kinds[i]); if (b && cx_is_subclass(k, b)) return 1; }
    return 0;
}
static id box(char t, inc_arg_t *a, int *owned) {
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
    case 'R': return range_val(a->r);
    }
    return 0;
}
static id snapshot(id o);
static void restore(id o, id d);
static void store_args(id o, const inc_desc_t *dsc, inc_arg_t *v, int n) {
    const char *k = dsc->keys;
    for (int i = 0; i < n && dsc->types[i]; i++) {
        char key[160];
        size_t m = 0;
        while (*k && *k != ',' && m + 1 < sizeof key) key[m++] = *k++;
        key[m] = 0;
        if (*k == ',') k++;
        if (!strcmp(key, "<copy")) {                             /* init...WithXResolutionResult: herda o resultado */
            if (v[i].o) restore(o, snapshot(v[i].o));
            continue;
        }
        int owned;
        id val = box(dsc->types[i], &v[i], &owned);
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
    if (dsc->fixed) {                                            /* "completed=1,outstanding=0" */
        const char *f = dsc->fixed;
        while (*f) {
            char key[64];
            size_t m = 0;
            while (*f && *f != '=' && m + 1 < sizeof key) key[m++] = *f++;
            key[m] = 0;
            if (*f == '=') f++;
            long val = 0;
            while (*f >= '0' && *f <= '9') val = val * 10 + (*f++ - '0');
            if (*f == ',') f++;
            st_put(o, key, num_b(val != 0));
        }
    }
}
static id inc_init(id s, SEL c, inc_arg_t *v, int n) {
    if (!s) return 0;
    const inc_desc_t *dsc = find_desc(object_getClass(s), sel_getName(c));
    if (dsc) store_args(s, dsc, v, n);
    return s;
}
static id inc_new(id k, SEL c, inc_arg_t *v, int n) {
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    if (!o) return 0;
    const char *sel = sel_getName(c);
    if (g_resolution && cx_is_subclass((cx_class_t *)k, g_resolution)) {
        char kind[64];                                           /* "successWithResolvedX:" -> success */
        size_t i = 0;
        while (sel[i] && sel[i] != ':' && i + 1 < sizeof kind && strncmp(sel + i, "With", 4) && strncmp(sel + i, "For", 3)) { kind[i] = sel[i]; i++; }
        kind[i] = 0;
        st_put(o, "_kind", cx_str(kind));
    }
    const inc_desc_t *dsc = find_desc((cx_class_t *)k, sel);
    if (dsc) store_args(o, dsc, v, n);
    return objc_autorelease(o);
}

/* ---------------------------------------------------------------- cópia, igualdade e codificação */
static void add_prop_keys(id d, id o, const char *const *props) {
    for (int i = 0; props[i]; i++) {
        const char *p = strchr(props[i], ':');
        if (!p) continue;
        char key[96];
        size_t m = 0;
        for (p++; *p && *p != ':' && m + 1 < sizeof key; p++) key[m++] = *p;
        key[m] = 0;
        id v = st_get(o, key);
        if (v) MSG(void, d, "setObject:forKey:", v, cx_str(key));
    }
}
/* todas as propriedades gravadas, num dicionário */
static id snapshot(id o) {
    if (!is_person(o)) return objc_autorelease(MSG0(id, cx_pb_bag(o), "copy"));
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    add_prop_keys(d, o, (const char *const[]){"o:personHandle", "o:nameComponents", "o:displayName", "o:image",
                                              "o:contactIdentifier", "o:customIdentifier", "o:aliases", 0});
    for (cx_class_t *w = object_getClass(o); w; w = w->super) {
        const inc_class_t *e = cx_class_name(w) ? find_class(cx_class_name(w)) : 0;
        if (e) add_prop_keys(d, o, e->props);
    }
    return d;
}
static void restore(id o, id d) {
    if (!d) return;
    id keys = MSG0(id, d, "allKeys");
    u64 n = MSG0(u64, keys, "count");
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        if (cx_is_str(k)) st_put(o, cx_cstr(k), MSG(id, d, "objectForKey:", k));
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
    id d = snapshot(s);
    u64 h = (u64)object_getClass(s) * 31u + MSG0(u64, d, "count");
    id keys = MSG0(id, d, "allKeys");
    u64 n = MSG0(u64, keys, "count");
    for (u64 i = 0; i < n; i++) h ^= MSG0(u64, MSG(id, keys, "objectAtIndex:", i), "hash");
    return h;
}
#define CODER_KEY "mOS.propriedades"
static void d_encode(id s, SEL c, id coder) { (void)c; if (coder) MSG(void, coder, "encodeObject:forKey:", snapshot(s), cx_str(CODER_KEY)); }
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
                : t == 'R' ? (void *)get_R : (void *)get_o;
        cx_add_method(k, getter, g);
        if (ro == 'w') {
            char set[110];
            setter_name(name, set, sizeof set);
            void *st = t == 'q' ? (void *)set_q : t == 'B' ? (void *)set_B : t == 'd' ? (void *)set_d : t == 'f' ? (void *)set_f
                     : t == 'R' ? (void *)set_R : t == 'k' ? (void *)set_k : cp == 'c' ? (void *)set_c : (void *)set_o;
            cx_add_method(k, set, st);
        }
    }
}
static void inc_register(const inc_class_t *tab, size_t n) {
    cx_class_t *ob = cx_class_named("NSObject");
    for (size_t i = 0; i < n; i++) {
        const inc_class_t *e = &tab[i];
        cx_class_t *k = cx_class_named(e->name);
        if (!k) {
            cx_class_t *sup = cx_class_named(e->super);
            k = cx_define_class(e->c, e->m, e->name, sup ? sup : ob, 8);
            if (!k) continue;
        }
        reg_props(k, e->props);
        for (const inc_meth_t *m = e->meths; m->sel; m++) {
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

/* ---------------------------------------------------------------- métodos escritos à mão */
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
#define INVOKE(b, T) ((T)((blk_t *)(b))->invoke)

/* INPreferences: sem Siri no mOS, o app não tem como ser autorizado (INSiriAuthorizationStatusRestricted = 1) */
enum { INSiriAuthorizationStatusRestricted = 1 };
static long pref_status(id k, SEL c) { (void)k; (void)c; return INSiriAuthorizationStatusRestricted; }
static void pref_request(id k, SEL c, void *b) { (void)k; (void)c; if (b) INVOKE(b, void (*)(void *, long))(b, INSiriAuthorizationStatusRestricted); }
/* a língua do usuário (a que a Siri usaria), no formato BCP 47 "pt-BR" */
static id pref_language(id k, SEL c) {
    (void)k; (void)c;
    const char *l = cx_locale_id();
    char b[32];
    size_t i = 0;
    for (; l && l[i] && l[i] != '@' && l[i] != '.' && i + 1 < sizeof b; i++) b[i] = l[i] == '_' ? '-' : l[i];
    b[i] = 0;
    return cx_str(i ? b : "en-US");
}

/* INVoiceShortcutCenter: sem Atalhos no mOS, não há atalho de voz gravado */
static id g_vsc;
static id vsc_shared(id k, SEL c) { (void)c; if (!g_vsc) g_vsc = objc_retain(MSG0(id, MSG0(id, k, "alloc"), "init")); return g_vsc; }
static void vsc_all(id s, SEL c, void *b) { (void)s; (void)c; if (b) INVOKE(b, void (*)(void *, id, id))(b, MSG0(id, cls("NSArray"), "array"), 0); }
static void vsc_one(id s, SEL c, id uuid, void *b) { (void)s; (void)c; (void)uuid; if (b) INVOKE(b, void (*)(void *, id, id))(b, 0, 0); }
static void vsc_suggest(id s, SEL c, id list) { (void)c; id cp = list ? MSG0(id, list, "copy") : 0; st_put(s, "shortcutSuggestions", cp); if (cp) objc_release(cp); }

/* INParameter: classe + caminho de chave, com o índice de cada subcaminho (parâmetro dentro de uma coleção) */
static id par_new(id k, SEL c, id aClass, id keyPath) {
    (void)c;
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    st_put(o, "parameterClass", aClass);
    if (keyPath) { id kp = MSG0(id, keyPath, "copy"); st_put(o, "parameterKeyPath", kp); objc_release(kp); }
    return objc_autorelease(o);
}
static id par_indices(id s, int make) {
    id d = st_get(s, "_indices");
    if (!d && make) { d = MSG0(id, cls("NSMutableDictionary"), "dictionary"); st_put(s, "_indices", d); }
    return d;
}
static void par_set_index(id s, SEL c, u64 idx, id sub) { (void)c; if (sub) MSG(void, par_indices(s, 1), "setObject:forKey:", cx_num_i((i64)idx), sub); }
static u64 par_index(id s, SEL c, id sub) {
    (void)c;
    id d = par_indices(s, 0);
    id v = d && sub ? MSG(id, d, "objectForKey:", sub) : 0;
    return v ? MSG0(u64, v, "unsignedLongLongValue") : (u64)0x7fffffffffffffffull;   /* NSNotFound: subcaminho sem índice */
}
static BOOL eq_obj(id a, id b) { return a == b || (a && b && MSG(BOOL, a, "isEqual:", b)); }
static BOOL par_equal(id s, SEL c, id o) {
    (void)c;
    if (!o) return NO;
    return st_get(s, "parameterClass") == st_get(o, "parameterClass") && eq_obj(st_get(s, "parameterKeyPath"), st_get(o, "parameterKeyPath"))
        && eq_obj(par_indices(s, 0), par_indices(o, 0));
}

/* INCar: potência máxima por tipo de conector */
static void car_set_power(id s, SEL c, id power, id type) {
    (void)c;
    if (!type) return;
    id d = st_get(s, "_maximumPower");
    if (!d) { d = MSG0(id, cls("NSMutableDictionary"), "dictionary"); st_put(s, "_maximumPower", d); }
    if (power) MSG(void, d, "setObject:forKey:", power, type); else MSG(void, d, "removeObjectForKey:", type);
}
static id car_power(id s, SEL c, id type) { (void)c; id d = st_get(s, "_maximumPower"); return d && type ? MSG(id, d, "objectForKey:", type) : 0; }

/* INDateComponentsRange <-> EKRecurrenceRule. INRecurrenceFrequency: Unknown 0, Minute 1, Hourly 2, Daily 3, Weekly 4,
 * Monthly 5, Yearly 6; EKRecurrenceFrequency: Daily 0, Weekly 1, Monthly 2, Yearly 3 (o EventKit não tem minuto nem hora) */
static id dcr_init_ek(id s, SEL c, id ek) {
    (void)c;
    if (!s || !ek) return s;
    st_put(s, "_EKRecurrenceRule", ek);
    id fv = MSG(id, ek, "valueForKey:", cx_str("frequency"));
    long f = fv ? MSG0(long, fv, "longValue") : -1;
    id iv = MSG(id, ek, "valueForKey:", cx_str("interval"));
    long interval = iv ? MSG0(long, iv, "longValue") : 1;
    cx_class_t *rr = cx_class_named("INRecurrenceRule");
    if (rr && f >= 0 && f <= 3) {
        id r = MSG(id, MSG0(id, (id)rr, "alloc"), "initWithInterval:frequency:", (u64)(interval > 0 ? interval : 1), (long)(f + 3));
        st_put(s, "recurrenceRule", r);
        if (r) objc_release(r);
    }
    return s;
}
static id dcr_ek(id s, SEL c) {
    (void)c;
    id ek = st_get(s, "_EKRecurrenceRule");
    if (ek) return ek;
    id r = st_get(s, "recurrenceRule");
    cx_class_t *ekc = cx_class_named("EKRecurrenceRule");
    if (!r || !ekc) return 0;
    long f = MSG0(long, r, "frequency");
    if (f < 3 || f > 6) return 0;                                /* minuto/hora/desconhecida: sem equivalente no EventKit */
    id e = MSG0(id, MSG0(id, (id)ekc, "alloc"), "init");
    MSG(void, e, "setValue:forKey:", cx_num_i(f - 3), cx_str("frequency"));
    MSG(void, e, "setValue:forKey:", cx_num_i((long)MSG0(u64, r, "interval")), cx_str("interval"));
    return objc_autorelease(e);
}

/* INPriceRange entre dois preços: o menor é o mínimo */
static id pr_init_between(id s, SEL c, id a, id b, id currency) {
    (void)c;
    if (!s) return 0;
    id lo = a, hi = b;
    if (a && b && MSG(long, a, "compare:", b) > 0) { lo = b; hi = a; }
    st_put(s, "minimumPrice", lo);
    st_put(s, "maximumPrice", hi);
    if (currency) { id cc = MSG0(id, currency, "copy"); st_put(s, "currencyCode", cc); objc_release(cc); }
    return s;
}

/* INRideDriver com o identificador em texto: vira o INPersonHandle da pessoa */
static id person_handle(id value) {
    cx_class_t *h = cx_class_named("INPersonHandle");
    if (!h || !value) return 0;
    id o = MSG0(id, MSG0(id, (id)h, "alloc"), "init");
    MSG(void, o, "setValue:forKey:", value, cx_str("value"));
    return objc_autorelease(o);
}
static id rd_init_h1(id s, SEL c, id handle, id display, id image, id rating, id phone) {
    (void)c;
    if (!s) return 0;
    st_put(s, "personHandle", person_handle(handle));
    st_put(s, "displayName", display); st_put(s, "image", image); st_put(s, "rating", rating); st_put(s, "phoneNumber", phone);
    return s;
}
static id rd_init_h2(id s, SEL c, id handle, id names, id image, id rating, id phone) {
    (void)c;
    if (!s) return 0;
    st_put(s, "personHandle", person_handle(handle));
    st_put(s, "nameComponents", names); st_put(s, "image", image); st_put(s, "rating", rating); st_put(s, "phoneNumber", phone);
    return s;
}

/* +successesWithResolvedMediaItems: um resultado "success" por item */
static id media_successes(id k, SEL c, id items) {
    (void)c;
    id out = MSG0(id, cls("NSMutableArray"), "array");
    u64 n = items ? MSG0(u64, items, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id item = MSG(id, items, "objectAtIndex:", i);
        id r = MSG(id, k, "successWithResolvedMediaItem:", item);
        if (r) MSG(void, out, "addObject:", r);
    }
    return out;
}

void cx_intents_classes_init(void) {
    static int done;
    if (done++) return;
    g_person = cx_class_named("INPerson");
    g_resolution = cx_class_named("INIntentResolutionResult");
    inc_register(IN_TAB, sizeof IN_TAB / sizeof IN_TAB[0]);
    inc_register(CS_TAB, sizeof CS_TAB / sizeof CS_TAB[0]);
    cx_class_t *k;
    if ((k = cx_class_named("INPreferences"))) {
        cx_add_cmethod(k, "siriAuthorizationStatus", (void *)pref_status);
        cx_add_cmethod(k, "requestSiriAuthorization:", (void *)pref_request);
        cx_add_cmethod(k, "siriLanguageCode", (void *)pref_language);
    }
    if ((k = cx_class_named("INVoiceShortcutCenter"))) {
        cx_add_cmethod(k, "sharedCenter", (void *)vsc_shared);
        cx_add_method(k, "getAllVoiceShortcutsWithCompletion:", (void *)vsc_all);
        cx_add_method(k, "getVoiceShortcutWithIdentifier:completion:", (void *)vsc_one);
        cx_add_method(k, "setShortcutSuggestions:", (void *)vsc_suggest);
    }
    if ((k = cx_class_named("INParameter"))) {
        cx_add_cmethod(k, "parameterForClass:keyPath:", (void *)par_new);
        cx_add_method(k, "setIndex:forSubKeyPath:", (void *)par_set_index);
        cx_add_method(k, "indexForSubKeyPath:", (void *)par_index);
        cx_add_method(k, "isEqualToParameter:", (void *)par_equal);
        cx_add_method(k, "isEqual:", (void *)par_equal);
    }
    if ((k = cx_class_named("INCar"))) {
        cx_add_method(k, "setMaximumPower:forChargingConnectorType:", (void *)car_set_power);
        cx_add_method(k, "maximumPowerForChargingConnectorType:", (void *)car_power);
    }
    if ((k = cx_class_named("INDateComponentsRange"))) {
        cx_add_method(k, "initWithEKRecurrenceRule:", (void *)dcr_init_ek);
        cx_add_method(k, "EKRecurrenceRule", (void *)dcr_ek);
    }
    if ((k = cx_class_named("INPriceRange"))) cx_add_method(k, "initWithRangeBetweenPrice:andPrice:currencyCode:", (void *)pr_init_between);
    if ((k = cx_class_named("INRideDriver"))) {
        cx_add_method(k, "initWithHandle:displayName:image:rating:phoneNumber:", (void *)rd_init_h1);
        cx_add_method(k, "initWithHandle:nameComponents:image:rating:phoneNumber:", (void *)rd_init_h2);
    }
    static const char *const media[] = {"INMediaItemResolutionResult", "INAddMediaMediaItemResolutionResult", "INPlayMediaMediaItemResolutionResult",
                                        "INSearchForMediaMediaItemResolutionResult", "INUpdateMediaAffinityMediaItemResolutionResult", 0};
    for (int i = 0; media[i]; i++) if ((k = cx_class_named(media[i]))) cx_add_cmethod(k, "successesWithResolvedMediaItems:", (void *)media_successes);
    extern void cx_corespotlight_classes_init(void);
    cx_corespotlight_classes_init();
}
