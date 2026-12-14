/*
 * mOS libSystem — Cocoa Scripting do Foundation (onda 7 da cobertura): os testes de "whose" (NSScriptWhoseTest,
 * NSLogicalTest, NSSpecifierTest), os especificadores que faltavam (NSMiddleSpecifier, NSRandomSpecifier,
 * NSRelativeSpecifier, NSWhoseSpecifier), a descrição de comando (NSScriptCommandDescription) e os comandos da suíte
 * padrão que faltavam (NSCloseCommand, NSCountCommand, NSExistsCommand, NSGetCommand, NSQuitCommand, NSSetCommand),
 * com as assinaturas de NSScriptObjectSpecifiers.h, NSScriptWhoseTests.h, NSScriptCommandDescription.h e
 * NSScriptStandardSuiteCommands.h.
 *
 * NSScriptObjectSpecifier é uma fachada sem métodos em classes_corpus.c. As subclasses daqui precisam dos métodos
 * herdados (container, chave, avaliação), então, se a classe base ainda não os tiver, eles entram nela (só os que
 * faltam): a avaliação genérica da base é a do NSPropertySpecifier (valueForKey: no container) para essa classe, e nil
 * (abstrata, como no Foundation) para as outras subclasses que não têm avaliação própria. Sem container, a avaliação
 * começa no objeto de topo do macOS, o NSApp.
 *
 * O NSScriptCommand de foundation_more.c guarda só o parâmetro direto. Os comandos daqui têm o estado do comando do
 * macOS (especificador dos receptores, argumentos, descrição, número de erro) no dicionário do objeto (cx_pb_bag) e a
 * implementação padrão de cada comando: get devolve os receptores avaliados, set grava pelo KVC, count conta, exists
 * diz se o objeto existe, close manda handleCloseScriptCommand: aos receptores e quit encerra o NSApp.
 * Não há Apple Events no mOS: descriptor e +objectSpecifierWithDescriptor: respondem nil.
 */
#include "foundation.h"
#include "libc.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
id cx_pb_bag(id o);
u32 arc4random_uniform(u32 n);

#define DEF(name) cx_class_t name##_c __asm__("OBJC_CLASS_$_" #name); cx_class_t name##_m __asm__("OBJC_METACLASS_$_" #name);
DEF(NSScriptWhoseTest) DEF(NSLogicalTest) DEF(NSSpecifierTest) DEF(NSMiddleSpecifier) DEF(NSRandomSpecifier)
DEF(NSRelativeSpecifier) DEF(NSWhoseSpecifier) DEF(NSScriptCommandDescription) DEF(NSCloseCommand) DEF(NSCountCommand)
DEF(NSExistsCommand) DEF(NSGetCommand) DEF(NSQuitCommand) DEF(NSSetCommand)

/* NSScriptObjectSpecifiers.h / NSScriptCommand.h */
enum { SPEC_NO_ERR = 0, SPEC_NO_TOP = 1, SPEC_CONTAINER_ERR = 2, SPEC_UNKNOWN_KEY = 3, SPEC_INVALID_INDEX = 4 };
enum { SUB_INDEX = 0, SUB_EVERY = 1, SUB_MIDDLE = 2, SUB_RANDOM = 3, SUB_NONE = 4 };      /* NSWhoseSubelementIdentifier */
enum { REL_AFTER = 0, REL_BEFORE = 1 };                                                      /* NSRelativePosition */
enum { CMD_NO_ERR = 0, CMD_RECEIVER_EVAL = 1, CMD_ARG_EVAL = 3, CMD_CANT_HANDLE = 4, CMD_ARGS_MISSING = 5,
       CMD_UNKNOWN_KEY = 7 };
enum { SAVE_YES = 0, SAVE_NO = 1, SAVE_ASK = 2 };                                            /* NSSaveOptions */

static id cls(const char *n) { return (id)cx_class_named(n); }
static SEL S(const char *n) { return sel_registerName(n); }
static BOOL responds(id o, const char *sel) { return o && cx_responds(object_getClass(o), S(sel)); }
static BOOL is_kind(id o, const char *k) { cx_class_t *c = cx_class_named(k); return o && c && cx_is_subclass(object_getClass(o), c); }
static BOOL is_array(id o) { return is_kind(o, "NSArray"); }

/* ---------------------------------------------------------------- dicionário do objeto */
static id bget(id o, const char *k) { return o ? MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(k)) : 0; }
static void bput(id o, const char *k, id v) {
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(k));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(k));
}
static long bget_l(id o, const char *k, long dflt) { id v = bget(o, k); return v ? MSG0(long, v, "longValue") : dflt; }
static void bput_l(id o, const char *k, long v) { bput(o, k, MSG(id, cls("NSNumber"), "numberWithLong:", v)); }
static id num_b(BOOL b) { return MSG(id, cls("NSNumber"), "numberWithBool:", b); }
static id num_l(long v) { return MSG(id, cls("NSNumber"), "numberWithLong:", v); }
/* referência fraca (childSpecifier é assign no header): o ponteiro sem retenção */
static void bput_weak(id o, const char *k, id v) { bput(o, k, v ? MSG(id, cls("NSValue"), "valueWithPointer:", (void *)v) : 0); }
static id bget_weak(id o, const char *k) { id v = bget(o, k); return v ? (id)MSG0(void *, v, "pointerValue") : 0; }

/* NSCoding pelo dicionário: os valores que não são objetos de propriedade vão como NSNumber */
#define CODER_KEY "mOS.propriedades"
static void c_encode(id s, SEL c, id coder) { (void)c; if (coder) MSG(void, coder, "encodeObject:forKey:", cx_pb_bag(s), cx_str(CODER_KEY)); }
static id c_decode(id s, SEL c, id coder) {
    (void)c;
    if (!s || !coder) return s;
    id d = MSG(id, coder, "decodeObjectForKey:", cx_str(CODER_KEY));
    if (d && is_kind(d, "NSDictionary")) MSG(void, cx_pb_bag(s), "addEntriesFromDictionary:", d);
    return s;
}

static id top_level(void) {
    id app = cls("NSApplication");
    return app ? MSG0(id, app, "sharedApplication") : 0;
}

/* objeto sendo testado pelo whose em andamento (os especificadores com containerIsObjectBeingTested partem dele) */
static id g_tested;

/* ================================================================ NSScriptObjectSpecifier (métodos da base) */
static id sp_init3(id s, SEL c, id cd, id container, id key) {
    (void)c;
    if (!s) return 0;
    bput(s, "containerClassDescription", cd);
    if (container) { bput(s, "containerSpecifier", container); bput_weak(container, "childSpecifier", s); }
    id k = key ? MSG0(id, key, "copy") : 0;
    bput(s, "key", k);
    if (k) objc_release(k);
    return s;
}
static id sp_init2(id s, SEL c, id container, id key) {
    (void)c;
    id cd = container ? bget(container, "keyClassDescription") : 0;
    return sp_init3(s, 0, cd, container, key);
}
static id sp_container(id s, SEL c) { (void)c; return bget(s, "containerSpecifier"); }
static void sp_set_container(id s, SEL c, id v) { (void)c; bput(s, "containerSpecifier", v); if (v) bput_weak(v, "childSpecifier", s); }
static id sp_child(id s, SEL c) { (void)c; return bget_weak(s, "childSpecifier"); }
static void sp_set_child(id s, SEL c, id v) { (void)c; bput_weak(s, "childSpecifier", v); }
static id sp_key(id s, SEL c) { (void)c; return bget(s, "key"); }
static void sp_set_key(id s, SEL c, id v) { (void)c; id k = v ? MSG0(id, v, "copy") : 0; bput(s, "key", k); if (k) objc_release(k); }
static id sp_ccd(id s, SEL c) { (void)c; return bget(s, "containerClassDescription"); }
static void sp_set_ccd(id s, SEL c, id v) { (void)c; bput(s, "containerClassDescription", v); }
static id sp_kcd(id s, SEL c) {
    (void)c;
    id cd = bget(s, "containerClassDescription"), k = bget(s, "key");
    return cd && k && responds(cd, "classDescriptionForKey:") ? MSG(id, cd, "classDescriptionForKey:", k) : 0;
}
static BOOL sp_tested(id s, SEL c) { (void)c; return (BOOL)bget_l(s, "containerIsObjectBeingTested", 0); }
static void sp_set_tested(id s, SEL c, BOOL v) { (void)c; bput_l(s, "containerIsObjectBeingTested", v); }
static BOOL sp_range(id s, SEL c) { (void)c; return (BOOL)bget_l(s, "containerIsRangeContainerObject", 0); }
static void sp_set_range(id s, SEL c, BOOL v) { (void)c; bput_l(s, "containerIsRangeContainerObject", v); }
static long sp_err(id s, SEL c) { (void)c; return bget_l(s, "evaluationErrorNumber", SPEC_NO_ERR); }
static void sp_set_err(id s, SEL c, long v) { (void)c; bput_l(s, "evaluationErrorNumber", v); }
/* o especificador da cadeia em que a avaliação falhou: o primeiro, de cima para baixo, com erro */
static id sp_err_spec(id s, SEL c) {
    (void)c;
    id cont = bget(s, "containerSpecifier");
    if (cont) { id e = MSG0(id, cont, "evaluationErrorSpecifier"); if (e) return e; }
    return bget_l(s, "evaluationErrorNumber", 0) ? s : 0;
}
static id sp_descriptor(id s, SEL c) { (void)s; (void)c; return 0; }        /* sem Apple Events no mOS */
static id sp_with_descriptor(id k, SEL c, id d) { (void)k; (void)c; (void)d; return 0; }

/* os elementos da chave no container: array, objeto único ou nil */
static id elements_of(id s, id container) {
    id k = bget(s, "key");
    if (!container || !k) return 0;
    return MSG(id, container, "valueForKey:", k);
}

/* índices escolhidos por cada subclasse dentro de n elementos; -1 = todos */
typedef long (*pick_fn)(id s, id elems, u64 n, long *out, long cap);

static long pick_middle(id s, id elems, u64 n, long *out, long cap) {
    (void)s; (void)elems;
    if (!n || cap < 1) return 0;
    out[0] = (long)((n - 1) / 2);                 /* "middle item" de 4 elementos é o segundo, como no AppleScript */
    return 1;
}
static long pick_random(id s, id elems, u64 n, long *out, long cap) {
    (void)s; (void)elems;
    if (!n || cap < 1) return 0;
    out[0] = (long)arc4random_uniform((u32)n);
    return 1;
}
static long pick_relative(id s, id elems, u64 n, long *out, long cap) {
    id base = bget(s, "baseSpecifier");
    if (!base || cap < 1) { bput_l(s, "evaluationErrorNumber", SPEC_CONTAINER_ERR); return 0; }
    /* o especificador de base é avaliado no mesmo container */
    id cont = bget(s, "mOS.containerAtual");
    id b = MSG(id, base, "objectsByEvaluatingWithContainers:", cont);
    if (is_array(b)) b = MSG0(u64, b, "count") ? MSG(id, b, "objectAtIndex:", (u64)0) : 0;
    if (!b) { bput_l(s, "evaluationErrorNumber", SPEC_CONTAINER_ERR); return 0; }
    u64 i = MSG(u64, elems, "indexOfObjectIdenticalTo:", b);
    if (i >= n) i = MSG(u64, elems, "indexOfObject:", b);
    if (i >= n) { bput_l(s, "evaluationErrorNumber", SPEC_INVALID_INDEX); return 0; }
    long r = bget_l(s, "relativePosition", REL_AFTER) == REL_BEFORE ? (long)i - 1 : (long)i + 1;
    if (r < 0 || (u64)r >= n) { bput_l(s, "evaluationErrorNumber", SPEC_INVALID_INDEX); return 0; }
    out[0] = r;
    return 1;
}
/* índice de um identificador (índice negativo conta do fim, como no AppleScript) em m casamentos */
static long sub_index(long ident, long idx, long m) {
    switch (ident) {
    case SUB_INDEX: { long i = idx < 0 ? m + idx : idx; return i >= 0 && i < m ? i : -1; }
    case SUB_MIDDLE: return m ? (m - 1) / 2 : -1;
    case SUB_RANDOM: return m ? (long)arc4random_uniform((u32)m) : -1;
    default: return -1;
    }
}
static long pick_whose(id s, id elems, u64 n, long *out, long cap) {
    id test = bget(s, "test");
    if (!test) return 0;
    long *hit = n ? malloc(n * sizeof(long)) : 0;
    long m = 0;
    id saved = g_tested;
    for (u64 i = 0; i < n; i++) {
        g_tested = MSG(id, elems, "objectAtIndex:", i);
        if (MSG0(BOOL, test, "isTrue")) hit[m++] = (long)i;
    }
    g_tested = saved;
    long st = bget_l(s, "startSubelementIdentifier", SUB_EVERY), si = bget_l(s, "startSubelementIndex", 0);
    long en = bget_l(s, "endSubelementIdentifier", SUB_NONE), ei = bget_l(s, "endSubelementIndex", 0);
    long k = 0;
    if (st == SUB_EVERY) {
        for (long i = 0; i < m && k < cap; i++) out[k++] = hit[i];
    } else if (en == SUB_NONE) {
        long a = sub_index(st, si, m);
        if (a >= 0 && cap > 0) out[k++] = hit[a];
        else bput_l(s, "evaluationErrorNumber", SPEC_INVALID_INDEX);
    } else {                                           /* faixa: do primeiro identificador ao segundo */
        long a = sub_index(st, si, m), b = en == SUB_EVERY ? m - 1 : sub_index(en, ei, m);
        if (a < 0 || b < 0) bput_l(s, "evaluationErrorNumber", SPEC_INVALID_INDEX);
        else { if (a > b) { long t = a; a = b; b = t; } for (long i = a; i <= b && k < cap; i++) out[k++] = hit[i]; }
    }
    free(hit);
    return k;
}

static pick_fn pick_of(id s) {
    cx_class_t *k = object_getClass(s);
    if (cx_is_subclass(k, &NSMiddleSpecifier_c)) return pick_middle;
    if (cx_is_subclass(k, &NSRandomSpecifier_c)) return pick_random;
    if (cx_is_subclass(k, &NSRelativeSpecifier_c)) return pick_relative;
    if (cx_is_subclass(k, &NSWhoseSpecifier_c)) return pick_whose;
    return 0;
}
/* o whose com "every" (ou faixa) dá array mesmo com um casamento; os outros dão o objeto */
static BOOL gives_array(id s) {
    if (!is_kind(s, "NSWhoseSpecifier")) return NO;
    return bget_l(s, "startSubelementIdentifier", SUB_EVERY) == SUB_EVERY || bget_l(s, "endSubelementIdentifier", SUB_NONE) != SUB_NONE;
}

/* avaliação num container só */
static id eval_one(id s, id container) {
    pick_fn f = pick_of(s);
    if (!f) {
        /* base: NSPropertySpecifier é o valor da chave; as subclasses sem avaliação própria ficam abstratas */
        if (is_kind(s, "NSPropertySpecifier")) return elements_of(s, container);
        return 0;
    }
    id elems = elements_of(s, container);
    if (!elems) { bput_l(s, "evaluationErrorNumber", SPEC_UNKNOWN_KEY); return 0; }
    if (!is_array(elems)) {                             /* um objeto só: é o meio, o aleatório; o whose o testa */
        if (f == pick_whose) {
            id saved = g_tested; g_tested = elems;
            id t = bget(s, "test");
            BOOL ok = t && MSG0(BOOL, t, "isTrue");
            g_tested = saved;
            if (!ok) return gives_array(s) ? MSG0(id, cls("NSArray"), "array") : 0;
            return gives_array(s) ? MSG(id, cls("NSArray"), "arrayWithObject:", elems) : elems;
        }
        return f == pick_relative ? 0 : elems;
    }
    u64 n = MSG0(u64, elems, "count");
    long cap = n ? (long)n : 1, *idx = malloc((u64)cap * sizeof(long));
    bput(s, "mOS.containerAtual", container);
    long k = f(s, elems, n, idx, cap);
    bput(s, "mOS.containerAtual", 0);
    id r;
    if (gives_array(s)) {
        r = MSG0(id, cls("NSMutableArray"), "array");
        for (long i = 0; i < k; i++) { id e = MSG(id, elems, "objectAtIndex:", (u64)idx[i]); MSG(void, r, "addObject:", e); }
    } else r = k > 0 ? MSG(id, elems, "objectAtIndex:", (u64)idx[0]) : 0;
    free(idx);
    return r;
}
static id sp_eval_with(id s, SEL c, id containers) {
    (void)c;
    if (!is_array(containers)) return eval_one(s, containers);
    id out = MSG0(id, cls("NSMutableArray"), "array");
    u64 n = MSG0(u64, containers, "count");
    for (u64 i = 0; i < n; i++) {
        id r = eval_one(s, MSG(id, containers, "objectAtIndex:", i));
        if (!r) continue;
        if (is_array(r)) MSG(void, out, "addObjectsFromArray:", r);
        else MSG(void, out, "addObject:", r);
    }
    return out;
}
static id sp_eval(id s, SEL c) {
    (void)c;
    id cont = bget(s, "containerSpecifier"), containers;
    bput_l(s, "evaluationErrorNumber", SPEC_NO_ERR);
    if (cont) containers = MSG0(id, cont, "objectsByEvaluatingSpecifier");
    else if (bget_l(s, "containerIsObjectBeingTested", 0)) containers = g_tested;
    else {
        containers = top_level();
        if (!containers) { bput_l(s, "evaluationErrorNumber", SPEC_NO_TOP); return 0; }
    }
    if (!containers) { bput_l(s, "evaluationErrorNumber", SPEC_CONTAINER_ERR); return 0; }
    return MSG(id, s, "objectsByEvaluatingWithContainers:", containers);
}
/* -indicesOfObjectsByEvaluatingWithContainer:count:: o buffer é do especificador (NS_RETURNS_INNER_POINTER);
 * count -1 = todos os elementos, sem buffer */
static long *sp_indices(id s, SEL c, id container, long *count) {
    (void)c;
    pick_fn f = pick_of(s);
    id elems = elements_of(s, container);
    if (!f || !elems || !is_array(elems)) { if (count) *count = f || !elems ? 0 : -1; return 0; }
    u64 n = MSG0(u64, elems, "count");
    id buf = MSG(id, cls("NSMutableData"), "dataWithLength:", (u64)((n ? n : 1) * sizeof(long)));
    bput(s, "mOS.indices", buf);
    long *idx = MSG0(long *, buf, "mutableBytes");
    bput(s, "mOS.containerAtual", container);
    long k = f(s, elems, n, idx, n ? (long)n : 1);
    bput(s, "mOS.containerAtual", 0);
    if (count) *count = k;
    return k > 0 ? idx : 0;
}

static void spec_base_methods(cx_class_t *b) {
    static const struct { const char *sel; void *fn; } T[] = {
        {"initWithContainerSpecifier:key:", (void *)sp_init2},
        {"initWithContainerClassDescription:containerSpecifier:key:", (void *)sp_init3},
        {"initWithCoder:", (void *)c_decode}, {"encodeWithCoder:", (void *)c_encode},
        {"containerSpecifier", (void *)sp_container}, {"setContainerSpecifier:", (void *)sp_set_container},
        {"childSpecifier", (void *)sp_child}, {"setChildSpecifier:", (void *)sp_set_child},
        {"key", (void *)sp_key}, {"setKey:", (void *)sp_set_key},
        {"containerClassDescription", (void *)sp_ccd}, {"setContainerClassDescription:", (void *)sp_set_ccd},
        {"keyClassDescription", (void *)sp_kcd},
        {"containerIsObjectBeingTested", (void *)sp_tested}, {"setContainerIsObjectBeingTested:", (void *)sp_set_tested},
        {"containerIsRangeContainerObject", (void *)sp_range}, {"setContainerIsRangeContainerObject:", (void *)sp_set_range},
        {"evaluationErrorNumber", (void *)sp_err}, {"setEvaluationErrorNumber:", (void *)sp_set_err},
        {"evaluationErrorSpecifier", (void *)sp_err_spec}, {"descriptor", (void *)sp_descriptor},
        {"objectsByEvaluatingSpecifier", (void *)sp_eval}, {"objectsByEvaluatingWithContainers:", (void *)sp_eval_with},
        {"indicesOfObjectsByEvaluatingWithContainer:count:", (void *)sp_indices},
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++)
        if (!cx_responds(b, S(T[i].sel))) cx_add_method(b, T[i].sel, T[i].fn);
    if (!cx_responds(b->isa, S("objectSpecifierWithDescriptor:"))) cx_add_cmethod(b, "objectSpecifierWithDescriptor:", (void *)sp_with_descriptor);
}

/* ---------------------------------------------------------------- NSRelativeSpecifier, NSWhoseSpecifier */
static id rel_init(id s, SEL c, id cd, id container, id key, long pos, id base) {
    (void)c;
    s = sp_init3(s, 0, cd, container, key);
    if (s) { bput_l(s, "relativePosition", pos); bput(s, "baseSpecifier", base); }
    return s;
}
static long rel_pos(id s, SEL c) { (void)c; return bget_l(s, "relativePosition", REL_AFTER); }
static void rel_set_pos(id s, SEL c, long v) { (void)c; bput_l(s, "relativePosition", v); }
static id rel_base(id s, SEL c) { (void)c; return bget(s, "baseSpecifier"); }
static void rel_set_base(id s, SEL c, id v) { (void)c; bput(s, "baseSpecifier", v); }

static id whose_init(id s, SEL c, id cd, id container, id key, id test) {
    (void)c;
    s = sp_init3(s, 0, cd, container, key);
    if (s) {
        bput(s, "test", test);
        bput_l(s, "startSubelementIdentifier", SUB_EVERY); bput_l(s, "startSubelementIndex", 0);
        bput_l(s, "endSubelementIdentifier", SUB_NONE); bput_l(s, "endSubelementIndex", 0);
    }
    return s;
}
static id whose_test(id s, SEL c) { (void)c; return bget(s, "test"); }
static void whose_set_test(id s, SEL c, id v) { (void)c; bput(s, "test", v); }
static long whose_sid(id s, SEL c) { (void)c; return bget_l(s, "startSubelementIdentifier", SUB_EVERY); }
static void whose_set_sid(id s, SEL c, long v) { (void)c; bput_l(s, "startSubelementIdentifier", v); }
static long whose_six(id s, SEL c) { (void)c; return bget_l(s, "startSubelementIndex", 0); }
static void whose_set_six(id s, SEL c, long v) { (void)c; bput_l(s, "startSubelementIndex", v); }
static long whose_eid(id s, SEL c) { (void)c; return bget_l(s, "endSubelementIdentifier", SUB_NONE); }
static void whose_set_eid(id s, SEL c, long v) { (void)c; bput_l(s, "endSubelementIdentifier", v); }
static long whose_eix(id s, SEL c) { (void)c; return bget_l(s, "endSubelementIndex", 0); }
static void whose_set_eix(id s, SEL c, long v) { (void)c; bput_l(s, "endSubelementIndex", v); }

/* ================================================================ testes do whose */
static BOOL wt_false(id s, SEL c) { (void)s; (void)c; return NO; }      /* NSScriptWhoseTest é abstrata */

enum { LOG_AND = 1, LOG_OR = 2, LOG_NOT = 3 };
static id lt_init(id s, long op, id tests) {
    if (!s) return 0;
    bput_l(s, "operator", op);
    id cp = tests ? MSG0(id, tests, "copy") : 0;
    bput(s, "subTests", cp);
    if (cp) objc_release(cp);
    return s;
}
static id lt_and(id s, SEL c, id tests) { (void)c; return lt_init(s, LOG_AND, tests); }
static id lt_or(id s, SEL c, id tests) { (void)c; return lt_init(s, LOG_OR, tests); }
static id lt_not(id s, SEL c, id test) { (void)c; return lt_init(s, LOG_NOT, test ? MSG(id, cls("NSArray"), "arrayWithObject:", test) : 0); }
static BOOL lt_true(id s, SEL c) {
    (void)c;
    long op = bget_l(s, "operator", LOG_AND);
    id t = bget(s, "subTests");
    u64 n = t ? MSG0(u64, t, "count") : 0;
    if (op == LOG_NOT) return n ? !MSG0(BOOL, MSG(id, t, "objectAtIndex:", (u64)0), "isTrue") : NO;
    for (u64 i = 0; i < n; i++) {
        BOOL r = MSG0(BOOL, MSG(id, t, "objectAtIndex:", i), "isTrue");
        if (op == LOG_OR && r) return YES;
        if (op == LOG_AND && !r) return NO;
    }
    return op == LOG_AND ? n > 0 : NO;
}

/* NSTestComparisonOperation */
enum { CMP_EQ, CMP_LE, CMP_LT, CMP_GE, CMP_GT, CMP_BEGINS, CMP_ENDS, CMP_CONTAINS };
static BOOL compare_values(id a, long op, id b) {
    /* os métodos de NSScriptingComparisonMethods têm a vez, como no Foundation */
    static const char *const scripting[] = {"scriptingIsEqualTo:", "scriptingIsLessThanOrEqualTo:", "scriptingIsLessThan:",
        "scriptingIsGreaterThanOrEqualTo:", "scriptingIsGreaterThan:", "scriptingBeginsWith:", "scriptingEndsWith:",
        "scriptingContains:"};
    if (op < CMP_EQ || op > CMP_CONTAINS) return NO;
    if (a && responds(a, scripting[op])) return MSG(BOOL, a, scripting[op], b);
    switch (op) {
    case CMP_EQ:
        return a == b || (a && b && MSG(BOOL, a, "isEqual:", b));
    case CMP_LE: case CMP_LT: case CMP_GE: case CMP_GT: {
        if (!a || !b || !responds(a, "compare:")) return NO;
        long r = MSG(long, a, "compare:", b);
        return op == CMP_LE ? r <= 0 : op == CMP_LT ? r < 0 : op == CMP_GE ? r >= 0 : r > 0;
    }
    case CMP_BEGINS: case CMP_ENDS:
        if (!a || !b) return NO;
        if (cx_is_str(a) && cx_is_str(b)) return MSG(BOOL, a, op == CMP_BEGINS ? "hasPrefix:" : "hasSuffix:", b);
        if (is_array(a)) {
            id e = MSG0(id, a, op == CMP_BEGINS ? "firstObject" : "lastObject");
            return e && MSG(BOOL, e, "isEqual:", b);
        }
        return NO;
    default:                                          /* CMP_CONTAINS */
        if (!a || !b) return NO;
        if (cx_is_str(a) && cx_is_str(b)) return MSG(BOOL, a, "containsString:", b);
        if (is_array(a) || is_kind(a, "NSSet")) return MSG(BOOL, a, "containsObject:", b);
        return NO;
    }
}
static id st_init(id s, SEL c, id obj1, u64 op, id obj2) {
    (void)c;
    if (!s) return 0;
    bput(s, "object1", obj1);
    bput_l(s, "comparisonOperator", (long)op);
    bput(s, "object2", obj2);
    return s;
}
static id st_value(id spec) {
    if (!spec) return g_tested;                         /* sem especificador: o próprio objeto testado */
    if (!is_kind(spec, "NSScriptObjectSpecifier")) return spec;
    return MSG0(id, spec, "objectsByEvaluatingSpecifier");
}
static BOOL st_true(id s, SEL c) {
    (void)c;
    id a = st_value(bget(s, "object1"));
    id o2 = bget(s, "object2");
    id b = o2 && is_kind(o2, "NSScriptObjectSpecifier") ? MSG0(id, o2, "objectsByEvaluatingSpecifier") : o2;
    return compare_values(a, bget_l(s, "comparisonOperator", CMP_EQ), b);
}

/* ================================================================ NSScriptCommandDescription */
static u32 fourcc(id s) {
    if (!s) return 0;
    if (!cx_is_str(s)) return MSG0(u32, s, "unsignedIntValue");
    const char *t = cx_cstr(s);
    size_t n = t ? strlen(t) : 0;
    u32 v = 0;
    for (size_t i = 0; i < 4; i++) v = v << 8 | (u8)(i < n ? t[i] : ' ');     /* código curto completa com espaço */
    return v;
}
static id dict_get(id d, const char *k) { return d && is_kind(d, "NSDictionary") ? MSG(id, d, "objectForKey:", cx_str(k)) : 0; }
static id cd_init(id s, SEL c, id suite, id name, id decl) {
    (void)c;
    if (!s) return 0;
    if (!suite || !name) { objc_release(s); return 0; }
    id sc = MSG0(id, suite, "copy"), nc = MSG0(id, name, "copy");
    bput(s, "suiteName", sc); bput(s, "commandName", nc);
    objc_release(sc); objc_release(nc);
    if (decl) { id dc = MSG0(id, decl, "copy"); bput(s, "declaration", dc); objc_release(dc); }
    return s;
}
static id cd_suite(id s, SEL c) { (void)c; return bget(s, "suiteName"); }
static id cd_name(id s, SEL c) { (void)c; return bget(s, "commandName"); }
static u32 cd_class_code(id s, SEL c) { (void)c; return fourcc(dict_get(bget(s, "declaration"), "AppleEventClassCode")); }
static u32 cd_code(id s, SEL c) { (void)c; return fourcc(dict_get(bget(s, "declaration"), "AppleEventCode")); }
static id cd_class_name(id s, SEL c) {
    (void)c;
    id v = dict_get(bget(s, "declaration"), "CommandClass");
    return v ? v : cx_str("NSScriptCommand");
}
static id cd_return_type(id s, SEL c) { (void)c; return dict_get(bget(s, "declaration"), "Type"); }
static u32 cd_return_code(id s, SEL c) { (void)c; return fourcc(dict_get(bget(s, "declaration"), "ResultAppleEventCode")); }
static id cd_args(id s) { return dict_get(bget(s, "declaration"), "Arguments"); }
static id cd_arg_names(id s, SEL c) {
    (void)c;
    id a = cd_args(s);
    return a ? MSG0(id, a, "allKeys") : MSG0(id, cls("NSArray"), "array");
}
static id cd_arg(id s, id name) { id a = cd_args(s); return a && name ? MSG(id, a, "objectForKey:", name) : 0; }
static id cd_arg_type(id s, SEL c, id name) { (void)c; return dict_get(cd_arg(s, name), "Type"); }
static u32 cd_arg_code(id s, SEL c, id name) { (void)c; return fourcc(dict_get(cd_arg(s, name), "AppleEventCode")); }
static BOOL cd_arg_optional(id s, SEL c, id name) {
    (void)c;
    id v = dict_get(cd_arg(s, name), "Optional");
    return v ? MSG0(BOOL, v, "boolValue") : NO;
}
static id cd_create(id s, SEL c) {
    (void)c;
    id name = cd_class_name(s, 0);
    id k = cls(cx_cstr(name));
    if (!k) k = cls("NSScriptCommand");
    if (!k) return 0;
    id o = MSG0(id, k, "alloc");
    if (responds(o, "initWithCommandDescription:")) return MSG(id, o, "initWithCommandDescription:", s);
    o = MSG0(id, o, "init");
    if (o) bput(o, "commandDescription", s);
    return o;
}
static id cd_create_zone(id s, SEL c, void *zone) { (void)zone; return cd_create(s, c); }

/* ================================================================ comandos da suíte padrão */
static id cmd_init_desc(id s, SEL c, id desc) { (void)c; if (s) bput(s, "commandDescription", desc); return s; }
static id cmd_desc(id s, SEL c) { (void)c; return bget(s, "commandDescription"); }
static id cmd_recv_spec(id s, SEL c) { (void)c; return bget(s, "receiversSpecifier"); }
static void cmd_set_recv_spec(id s, SEL c, id v) { (void)c; bput(s, "receiversSpecifier", v); }
/* NSSetCommand: o especificador dado é a chave; os receptores são o container dele */
static void set_set_recv_spec(id s, SEL c, id v) {
    (void)c;
    bput(s, "keySpecifier", v);
    bput(s, "receiversSpecifier", v ? MSG0(id, v, "containerSpecifier") : 0);
}
static id cmd_key_spec(id s, SEL c) { (void)c; return bget(s, "keySpecifier"); }
static id cmd_direct(id s, SEL c) { (void)c; return bget(s, "directParameter"); }
static void cmd_set_direct(id s, SEL c, id v) {
    (void)c;
    bput(s, "directParameter", v);
    if (v && is_kind(v, "NSScriptObjectSpecifier")) MSG(void, s, "setReceiversSpecifier:", v);
}
static id cmd_args(id s, SEL c) { (void)c; return bget(s, "arguments"); }
static void cmd_set_args(id s, SEL c, id v) { (void)c; id cp = v ? MSG0(id, v, "copy") : 0; bput(s, "arguments", cp); if (cp) objc_release(cp); }
static long cmd_err(id s, SEL c) { (void)c; return bget_l(s, "scriptErrorNumber", CMD_NO_ERR); }
static void cmd_set_err(id s, SEL c, long v) { (void)c; bput_l(s, "scriptErrorNumber", v); }
static id cmd_err_str(id s, SEL c) { (void)c; return bget(s, "scriptErrorString"); }
static void cmd_set_err_str(id s, SEL c, id v) { (void)c; bput(s, "scriptErrorString", v); }
static id cmd_nil(id s, SEL c) { (void)s; (void)c; return 0; }          /* descritores de erro e appleEvent: sem AE */

static id cmd_eval_recv(id s, SEL c) {
    (void)c;
    id spec = bget(s, "receiversSpecifier");
    if (spec) {
        id r = MSG0(id, spec, "objectsByEvaluatingSpecifier");
        if (!r && MSG0(long, spec, "evaluationErrorNumber")) bput_l(s, "scriptErrorNumber", CMD_RECEIVER_EVAL);
        return r;
    }
    id d = bget(s, "directParameter");
    return d ? d : (bget(s, "keySpecifier") ? top_level() : 0);   /* set sem container: o objeto de topo */
}
static id cmd_eval_args(id s, SEL c) {
    (void)c;
    id args = bget(s, "arguments"), desc = bget(s, "commandDescription");
    id out = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    if (desc) {                                         /* os obrigatórios da descrição precisam estar presentes */
        id names = MSG0(id, desc, "argumentNames");
        u64 n = names ? MSG0(u64, names, "count") : 0;
        for (u64 i = 0; i < n; i++) {
            id nm = MSG(id, names, "objectAtIndex:", i);
            if (!MSG(BOOL, desc, "isOptionalArgumentWithName:", nm) && !(args && MSG(id, args, "objectForKey:", nm))) {
                bput_l(s, "scriptErrorNumber", CMD_ARGS_MISSING);
                return 0;
            }
        }
    }
    id keys = args ? MSG0(id, args, "allKeys") : 0;
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i), v = MSG(id, args, "objectForKey:", k);
        if (v && is_kind(v, "NSScriptObjectSpecifier")) {
            id e = MSG0(id, v, "objectsByEvaluatingSpecifier");
            if (!e) { bput_l(s, "scriptErrorNumber", CMD_ARG_EVAL); return 0; }
            v = e;
        }
        if (v) MSG(void, out, "setObject:forKey:", v, k);
    }
    return out;
}
static BOOL cmd_well_formed(id s, SEL c) {
    (void)c;
    id desc = bget(s, "commandDescription"), args = bget(s, "arguments");
    if (!desc) return YES;
    id names = MSG0(id, desc, "argumentNames");
    u64 n = names ? MSG0(u64, names, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id nm = MSG(id, names, "objectAtIndex:", i);
        if (!MSG(BOOL, desc, "isOptionalArgumentWithName:", nm) && !(args && MSG(id, args, "objectForKey:", nm))) return NO;
    }
    return YES;
}
static id cmd_execute(id s, SEL c) {
    (void)c;
    bput_l(s, "scriptErrorNumber", CMD_NO_ERR);
    return MSG0(id, s, "performDefaultImplementation");
}
static void cmd_suspend(id s, SEL c) { (void)c; bput_l(s, "mOS.suspenso", 1); }
static void cmd_resume(id s, SEL c, id result) { (void)c; bput_l(s, "mOS.suspenso", 0); bput(s, "mOS.resultado", result); }

/* receptores como lista (nil -> vazia) */
static id recv_list(id s) {
    id r = MSG0(id, s, "evaluatedReceivers");
    if (!r) return MSG0(id, cls("NSArray"), "array");
    return is_array(r) ? r : MSG(id, cls("NSArray"), "arrayWithObject:", r);
}
static id get_perform(id s, SEL c) { (void)c; return MSG0(id, s, "evaluatedReceivers"); }
static id count_perform(id s, SEL c) {
    (void)c;
    id r = MSG0(id, s, "evaluatedReceivers");
    long n = !r ? 0 : is_array(r) ? (long)MSG0(u64, r, "count") : 1;
    return num_l(n);
}
static id exists_perform(id s, SEL c) {
    (void)c;
    id r = MSG0(id, s, "evaluatedReceivers");
    BOOL e = r && (!is_array(r) || MSG0(u64, r, "count") > 0);
    bput_l(s, "scriptErrorNumber", CMD_NO_ERR);         /* objeto que não existe é a resposta "false", não erro */
    return num_b(e);
}
static id set_perform(id s, SEL c) {
    (void)c;
    id ks = bget(s, "keySpecifier"), args = MSG0(id, s, "evaluatedArguments");
    if (!ks || !args) { if (!args) bput_l(s, "scriptErrorNumber", CMD_ARG_EVAL); return 0; }
    id key = MSG0(id, ks, "key"), value = MSG(id, args, "objectForKey:", cx_str("Value"));
    id recv = recv_list(s);
    u64 n = MSG0(u64, recv, "count");
    if (!key || !n) { bput_l(s, "scriptErrorNumber", CMD_RECEIVER_EVAL); return 0; }
    const char *k = cx_cstr(key);
    char setter[160];
    snprintf(setter, sizeof setter, "set%c%s:", k[0] >= 'a' && k[0] <= 'z' ? k[0] - 32 : k[0], k[0] ? k + 1 : "");
    for (u64 i = 0; i < n; i++) {
        id o = MSG(id, recv, "objectAtIndex:", i);
        /* sem setter o KVC do macOS lança NSUndefinedKeyException; o Cocoa Scripting a traduz neste erro */
        if (!responds(o, setter) && !responds(o, "setValue:forUndefinedKey:")) { bput_l(s, "scriptErrorNumber", CMD_UNKNOWN_KEY); return 0; }
        if (responds(o, "coerceValue:forKey:")) value = MSG(id, o, "coerceValue:forKey:", value, key);
        MSG(void, o, "setValue:forKey:", value, key);
    }
    return 0;
}
static long save_options(id s, SEL c) {
    (void)c;
    id args = MSG0(id, s, "evaluatedArguments");
    id v = args ? MSG(id, args, "objectForKey:", cx_str("SaveOptions")) : 0;
    if (!v) return SAVE_ASK;
    u32 code = fourcc(v);
    if (code == 0x79657320u /* 'yes ' */ || code == SAVE_YES) return SAVE_YES;
    if (code == 0x6E6F2020u /* 'no  ' */ || code == SAVE_NO) return SAVE_NO;
    return SAVE_ASK;
}
static id close_perform(id s, SEL c) {
    (void)c;
    id recv = recv_list(s);
    u64 n = MSG0(u64, recv, "count");
    for (u64 i = 0; i < n; i++) {
        id o = MSG(id, recv, "objectAtIndex:", i);
        if (responds(o, "handleCloseScriptCommand:")) MSG(id, o, "handleCloseScriptCommand:", s);
        else { bput_l(s, "scriptErrorNumber", CMD_CANT_HANDLE); return 0; }
    }
    return 0;
}
static id quit_perform(id s, SEL c) {
    (void)c;
    id app = top_level();
    if (!app) { bput_l(s, "scriptErrorNumber", CMD_CANT_HANDLE); return 0; }
    if (responds(app, "handleQuitScriptCommand:")) return MSG(id, app, "handleQuitScriptCommand:", s);
    MSG(void, app, "terminate:", s);
    return 0;
}

static void cmd_methods(cx_class_t *k, void *perform) {
    static const struct { const char *sel; void *fn; } T[] = {
        {"initWithCommandDescription:", (void *)cmd_init_desc}, {"commandDescription", (void *)cmd_desc},
        {"receiversSpecifier", (void *)cmd_recv_spec}, {"setReceiversSpecifier:", (void *)cmd_set_recv_spec},
        {"directParameter", (void *)cmd_direct}, {"setDirectParameter:", (void *)cmd_set_direct},
        {"arguments", (void *)cmd_args}, {"setArguments:", (void *)cmd_set_args},
        {"evaluatedReceivers", (void *)cmd_eval_recv}, {"evaluatedArguments", (void *)cmd_eval_args},
        {"isWellFormed", (void *)cmd_well_formed}, {"executeCommand", (void *)cmd_execute},
        {"scriptErrorNumber", (void *)cmd_err}, {"setScriptErrorNumber:", (void *)cmd_set_err},
        {"scriptErrorString", (void *)cmd_err_str}, {"setScriptErrorString:", (void *)cmd_set_err_str},
        {"scriptErrorOffendingObjectDescriptor", (void *)cmd_nil}, {"scriptErrorExpectedTypeDescriptor", (void *)cmd_nil},
        {"appleEvent", (void *)cmd_nil}, {"suspendExecution", (void *)cmd_suspend},
        {"resumeExecutionWithResult:", (void *)cmd_resume},
        {"initWithCoder:", (void *)c_decode}, {"encodeWithCoder:", (void *)c_encode},
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) cx_add_method(k, T[i].sel, T[i].fn);
    cx_add_method(k, "performDefaultImplementation", perform);
}

/* ================================================================ registro */
static cx_class_t *def7(cx_class_t *k, cx_class_t *m, const char *n, const char *super) {
    cx_class_t *e = cx_class_named(n);
    if (e) return 0;                                    /* outra parte do mOS já tem */
    cx_class_t *s = cx_class_named(super);
    cx_define_class(k, m, n, s ? s : cx_class_named("NSObject"), 0);
    return k;
}

void cx_foundation_onda7_script_init(void) {
    static int done;
    if (done++) return;
    cx_class_t *k;

    /* base dos especificadores (fachada de classes_corpus.c) e as subclasses que faltavam */
    cx_class_t *spec = cx_class_named("NSScriptObjectSpecifier");
    if (spec) spec_base_methods(spec);
    const char *ssuper = spec ? "NSScriptObjectSpecifier" : "NSObject";
    def7(&NSMiddleSpecifier_c, &NSMiddleSpecifier_m, "NSMiddleSpecifier", ssuper);
    def7(&NSRandomSpecifier_c, &NSRandomSpecifier_m, "NSRandomSpecifier", ssuper);
    if ((k = def7(&NSRelativeSpecifier_c, &NSRelativeSpecifier_m, "NSRelativeSpecifier", ssuper))) {
        cx_add_method(k, "initWithContainerClassDescription:containerSpecifier:key:relativePosition:baseSpecifier:", (void *)rel_init);
        cx_add_method(k, "relativePosition", (void *)rel_pos); cx_add_method(k, "setRelativePosition:", (void *)rel_set_pos);
        cx_add_method(k, "baseSpecifier", (void *)rel_base); cx_add_method(k, "setBaseSpecifier:", (void *)rel_set_base);
    }
    if ((k = def7(&NSWhoseSpecifier_c, &NSWhoseSpecifier_m, "NSWhoseSpecifier", ssuper))) {
        cx_add_method(k, "initWithContainerClassDescription:containerSpecifier:key:test:", (void *)whose_init);
        cx_add_method(k, "test", (void *)whose_test); cx_add_method(k, "setTest:", (void *)whose_set_test);
        cx_add_method(k, "startSubelementIdentifier", (void *)whose_sid); cx_add_method(k, "setStartSubelementIdentifier:", (void *)whose_set_sid);
        cx_add_method(k, "startSubelementIndex", (void *)whose_six); cx_add_method(k, "setStartSubelementIndex:", (void *)whose_set_six);
        cx_add_method(k, "endSubelementIdentifier", (void *)whose_eid); cx_add_method(k, "setEndSubelementIdentifier:", (void *)whose_set_eid);
        cx_add_method(k, "endSubelementIndex", (void *)whose_eix); cx_add_method(k, "setEndSubelementIndex:", (void *)whose_set_eix);
    }

    /* testes */
    if ((k = def7(&NSScriptWhoseTest_c, &NSScriptWhoseTest_m, "NSScriptWhoseTest", "NSObject"))) {
        cx_add_method(k, "isTrue", (void *)wt_false);
        cx_add_method(k, "initWithCoder:", (void *)c_decode); cx_add_method(k, "encodeWithCoder:", (void *)c_encode);
    }
    if ((k = def7(&NSLogicalTest_c, &NSLogicalTest_m, "NSLogicalTest", "NSScriptWhoseTest"))) {
        cx_add_method(k, "initAndTestWithTests:", (void *)lt_and);
        cx_add_method(k, "initOrTestWithTests:", (void *)lt_or);
        cx_add_method(k, "initNotTestWithTest:", (void *)lt_not);
        cx_add_method(k, "isTrue", (void *)lt_true);
    }
    if ((k = def7(&NSSpecifierTest_c, &NSSpecifierTest_m, "NSSpecifierTest", "NSScriptWhoseTest"))) {
        cx_add_method(k, "initWithObjectSpecifier:comparisonOperator:testObject:", (void *)st_init);
        cx_add_method(k, "isTrue", (void *)st_true);
    }

    /* descrição de comando */
    if ((k = def7(&NSScriptCommandDescription_c, &NSScriptCommandDescription_m, "NSScriptCommandDescription", "NSObject"))) {
        static const struct { const char *sel; void *fn; } T[] = {
            {"initWithSuiteName:commandName:dictionary:", (void *)cd_init},
            {"initWithCoder:", (void *)c_decode}, {"encodeWithCoder:", (void *)c_encode},
            {"suiteName", (void *)cd_suite}, {"commandName", (void *)cd_name},
            {"appleEventClassCode", (void *)cd_class_code}, {"appleEventCode", (void *)cd_code},
            {"commandClassName", (void *)cd_class_name}, {"returnType", (void *)cd_return_type},
            {"appleEventCodeForReturnType", (void *)cd_return_code}, {"argumentNames", (void *)cd_arg_names},
            {"typeForArgumentWithName:", (void *)cd_arg_type}, {"appleEventCodeForArgumentWithName:", (void *)cd_arg_code},
            {"isOptionalArgumentWithName:", (void *)cd_arg_optional},
            {"createCommandInstance", (void *)cd_create}, {"createCommandInstanceWithZone:", (void *)cd_create_zone},
        };
        for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) cx_add_method(k, T[i].sel, T[i].fn);
    }

    /* comandos: herdam de NSScriptCommand (foundation_more.c) */
    if ((k = def7(&NSCloseCommand_c, &NSCloseCommand_m, "NSCloseCommand", "NSScriptCommand"))) {
        cmd_methods(k, (void *)close_perform);
        cx_add_method(k, "saveOptions", (void *)save_options);
    }
    if ((k = def7(&NSCountCommand_c, &NSCountCommand_m, "NSCountCommand", "NSScriptCommand"))) cmd_methods(k, (void *)count_perform);
    if ((k = def7(&NSExistsCommand_c, &NSExistsCommand_m, "NSExistsCommand", "NSScriptCommand"))) cmd_methods(k, (void *)exists_perform);
    if ((k = def7(&NSGetCommand_c, &NSGetCommand_m, "NSGetCommand", "NSScriptCommand"))) cmd_methods(k, (void *)get_perform);
    if ((k = def7(&NSQuitCommand_c, &NSQuitCommand_m, "NSQuitCommand", "NSScriptCommand"))) {
        cmd_methods(k, (void *)quit_perform);
        cx_add_method(k, "saveOptions", (void *)save_options);
    }
    if ((k = def7(&NSSetCommand_c, &NSSetCommand_m, "NSSetCommand", "NSScriptCommand"))) {
        cmd_methods(k, (void *)set_perform);
        cx_add_method(k, "setReceiversSpecifier:", (void *)set_set_recv_spec);
        cx_add_method(k, "keySpecifier", (void *)cmd_key_spec);
    }
}
