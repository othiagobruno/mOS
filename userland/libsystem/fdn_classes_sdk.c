/*
 * mOS libSystem — classes do Foundation que faltavam no placar do SDK (símbolos OBJC_CLASS_$_/OBJC_METACLASS_$_
 * pela macro CLS), registradas no boot por
 * cx_fdn_classes_sdk_init (chamada no fim de cx_fdn_classes2_init, fdn_classes2.c):
 *
 *   - NSOrderedCollectionChange / NSOrderedCollectionDifference: a diferença de coleções ordenadas
 *     (inserções e remoções por índice, inverseDifference, differenceByTransformingChangesWithBlock:);
 *   - NSEnergyFormatter (joules, quilojoules, calorias, quilocalorias; uso para alimentos);
 *   - NSTruePredicate / NSFalsePredicate (os predicados constantes de +predicateWithValue:);
 *   - as subclasses concretas de NSTextCheckingResult (data, endereço, link, ortografia...), cada uma com o
 *     resultType do seu tipo, para isKindOfClass: e para quem as cria por nome;
 *   - NSAttributedStringMarkdownParsingOptions / NSAttributedStringMarkdownSourcePosition (com rangeInString:);
 *   - NSMorphology, NSMorphologyPronoun, NSMorphologyCustomPronoun, NSTermOfAddress, NSInflectionRule e
 *     NSInflectionRuleExplicit — os dados da concordância gramatical. O mOS não tem o motor de inflexão do
 *     Foundation: +canInflectLanguage: responde NO para todas as línguas, e o texto sai sem inflexão;
 *   - NSMetadataQueryAttributeValueTuple / NSMetadataQueryResultGroup (agrupamento de resultados do NSMetadataQuery);
 *   - NSGarbageCollector: +defaultCollector é nil, como no macOS com ARC/MRC (o coletor saiu no 10.8).
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void cx_object_free(id o);

static id cls(const char *n) { return (id)cx_class_named(n); }
static id ar(id o) { return o ? objc_autorelease(o) : 0; }
#define CLS(v, Name) cx_class_t v##_c __asm__("OBJC_CLASS_$_" #Name); cx_class_t v##_m __asm__("OBJC_METACLASS_$_" #Name);
static id ret(id o) { return o ? objc_retain(o) : 0; }
static id cpy(id o) { return o ? MSG0(id, o, "copy") : 0; }
static void put(id *slot, id v) { id o = *slot; *slot = v; if (o) objc_release(o); }
#define NOT_FOUND 0x7fffffffffffffffLL

/* registro genérico: 6 objetos e 8 inteiros */
typedef struct { cx_class_t *isa; id o[6]; i64 n[8]; } rec_t;
#define R(s) ((rec_t *)(s))
#define REX (u32)(sizeof(rec_t) - 8)
static void rec_dealloc(id s, SEL c) { (void)c; for (int i = 0; i < 6; i++) put(&R(s)->o[i], 0); cx_object_free(s); }
static id rec_copy(id s, SEL c) {
    (void)c;
    rec_t *n = (rec_t *)cx_alloc_instance(s->isa);
    for (int i = 0; i < 6; i++) n->o[i] = ret(R(s)->o[i]);
    for (int i = 0; i < 8; i++) n->n[i] = R(s)->n[i];
    return (id)n;
}
static id rec_copy_zone(id s, SEL c, void *z) { (void)z; return rec_copy(s, c); }
static id rec_new(cx_class_t *k) { return cx_alloc_instance(k); }
#define GO(i) static id go##i(id s, SEL c) { (void)c; return R(s)->o[i]; } \
              static void so##i(id s, SEL c, id v) { (void)c; put(&R(s)->o[i], cpy(v)); }
#define GN(i) static i64 gn##i(id s, SEL c) { (void)c; return R(s)->n[i]; } \
              static void sn##i(id s, SEL c, i64 v) { (void)c; R(s)->n[i] = v; } \
              static BOOL gb##i(id s, SEL c) { (void)c; return R(s)->n[i] != 0; } \
              static void sb##i(id s, SEL c, BOOL v) { (void)c; R(s)->n[i] = v != 0; }
GO(0) GO(1) GO(2) GO(3) GO(4) GO(5)
GN(0) GN(1) GN(2) GN(3) GN(4) GN(5) GN(6) GN(7)
static void *const GOS[6] = {(void *)go0, (void *)go1, (void *)go2, (void *)go3, (void *)go4, (void *)go5};
static void *const SOS[6] = {(void *)so0, (void *)so1, (void *)so2, (void *)so3, (void *)so4, (void *)so5};
static void *const GNS[8] = {(void *)gn0, (void *)gn1, (void *)gn2, (void *)gn3, (void *)gn4, (void *)gn5, (void *)gn6, (void *)gn7};
static void *const SNS[8] = {(void *)sn0, (void *)sn1, (void *)sn2, (void *)sn3, (void *)sn4, (void *)sn5, (void *)sn6, (void *)sn7};
static void *const GBS[8] = {(void *)gb0, (void *)gb1, (void *)gb2, (void *)gb3, (void *)gb4, (void *)gb5, (void *)gb6, (void *)gb7};
static void *const SBS[8] = {(void *)sb0, (void *)sb1, (void *)sb2, (void *)sb3, (void *)sb4, (void *)sb5, (void *)sb6, (void *)sb7};
static void prop_o(cx_class_t *k, int i, const char *get, const char *set) { cx_add_method(k, get, GOS[i]); if (set) cx_add_method(k, set, SOS[i]); }
static void prop_n(cx_class_t *k, int i, const char *get, const char *set) { cx_add_method(k, get, GNS[i]); if (set) cx_add_method(k, set, SNS[i]); }
static void prop_b(cx_class_t *k, int i, const char *get, const char *set) { cx_add_method(k, get, GBS[i]); if (set) cx_add_method(k, set, SBS[i]); }
static void rec_class(cx_class_t *k, cx_class_t *m, const char *name, cx_class_t *super) {
    cx_define_class(k, m, name, super, REX);
    cx_add_method(k, "dealloc", (void *)rec_dealloc);
    cx_add_method(k, "copy", (void *)rec_copy);
    cx_add_method(k, "copyWithZone:", (void *)rec_copy_zone);
}
static int same(id a, id b) { return a == b || (a && b && MSG(BOOL, a, "isEqual:", b)); }
static BOOL rec_equal(id s, SEL c, id o) {
    (void)c;
    if (o == s) return YES;
    if (!o || o->isa != s->isa) return NO;
    for (int i = 0; i < 6; i++) if (!same(R(s)->o[i], R(o)->o[i])) return NO;
    for (int i = 0; i < 8; i++) if (R(s)->n[i] != R(o)->n[i]) return NO;
    return YES;
}
static u64 rec_hash(id s, SEL c) {
    (void)c;
    u64 h = 1469598103934665603ull;
    for (int i = 0; i < 8; i++) h = (h ^ (u64)R(s)->n[i]) * 1099511628211ull;
    for (int i = 0; i < 6; i++) if (R(s)->o[i]) h ^= MSG0(u64, R(s)->o[i], "hash");
    return h;
}

/* ================================================================ NSOrderedCollectionChange */
CLS(occ, NSOrderedCollectionChange) CLS(ocd, NSOrderedCollectionDifference)
enum { CH_INSERT = 0, CH_REMOVE = 1 };
/* o[0] objeto; n[0] changeType; n[1] index; n[2] associatedIndex */
static id occ_init4(id s, SEL c, id obj, i64 type, u64 idx, u64 assoc) {
    (void)c;
    put(&R(s)->o[0], ret(obj));
    R(s)->n[0] = type; R(s)->n[1] = (i64)idx; R(s)->n[2] = (i64)assoc;
    return s;
}
static id occ_init3(id s, SEL c, id obj, i64 type, u64 idx) { return occ_init4(s, c, obj, type, idx, NOT_FOUND); }
static id occ_make(id obj, i64 type, u64 idx, u64 assoc) { return occ_init4(rec_new(&occ_c), 0, obj, type, idx, assoc); }
static id occ_c4(id k, SEL c, id obj, i64 type, u64 idx, u64 assoc) { (void)k; (void)c; return ar(occ_make(obj, type, idx, assoc)); }
static id occ_c3(id k, SEL c, id obj, i64 type, u64 idx) { (void)k; (void)c; return ar(occ_make(obj, type, idx, NOT_FOUND)); }
static id occ_desc(id s, SEL c) {
    (void)c;
    char b[256];
    snprintf(b, sizeof b, "<NSOrderedCollectionChange %p>{%s %lld%s}", (void *)s, R(s)->n[0] == CH_INSERT ? "insert" : "remove",
             (long long)R(s)->n[1], R(s)->n[2] != NOT_FOUND ? " (associado)" : "");
    return ar(cx_str(b));
}

/* ================================================================ NSOrderedCollectionDifference */
/* o[0] inserções (NSArray de changes, por índice crescente); o[1] remoções (idem) */
static id arr_new(void) { return MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init"); }
static i64 ch_index(id ch) { return R(ch)->n[1]; }
static void sort_by_index(id a) {
    u64 n = MSG0(u64, a, "count");
    for (u64 i = 1; i < n; i++)   /* inserção: listas curtas na prática */
        for (u64 j = i; j > 0; j--) {
            id x = MSG(id, a, "objectAtIndex:", j - 1), y = MSG(id, a, "objectAtIndex:", j);
            if (ch_index(x) <= ch_index(y)) break;
            MSG(void, a, "exchangeObjectAtIndex:withObjectAtIndex:", j - 1, j);
        }
}
static int is_change(id o) { return o && cx_is_subclass(o->isa, &occ_c); }
static id ocd_init_changes(id s, SEL c, id changes) {
    (void)c;
    id ins = arr_new(), rem = arr_new();
    u64 n = changes ? MSG0(u64, changes, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id ch = MSG(id, changes, "objectAtIndex:", i);
        if (!is_change(ch)) continue;
        cx_arr_add(R(ch)->n[0] == CH_INSERT ? ins : rem, ch);
    }
    /* índices repetidos no mesmo lado tornam a diferença inválida: o Foundation devolve nil */
    sort_by_index(ins); sort_by_index(rem);
    for (int side = 0; side < 2; side++) {
        id a = side ? rem : ins;
        u64 m = MSG0(u64, a, "count");
        for (u64 i = 1; i < m; i++)
            if (ch_index(MSG(id, a, "objectAtIndex:", i - 1)) == ch_index(MSG(id, a, "objectAtIndex:", i))) {
                objc_release(ins); objc_release(rem); objc_release(s);
                return 0;
            }
    }
    put(&R(s)->o[0], ins); put(&R(s)->o[1], rem);
    return s;
}
static void add_from_set(id out, id set, id objs, i64 type) {
    if (!set) return;
    u64 k = 0, n = objs ? MSG0(u64, objs, "count") : 0;
    for (u64 i = MSG0(u64, set, "firstIndex"); i != (u64)NOT_FOUND; i = MSG(u64, set, "indexGreaterThanIndex:", i), k++) {
        id ch = occ_make(k < n ? MSG(id, objs, "objectAtIndex:", k) : 0, type, i, NOT_FOUND);
        cx_arr_add(out, ch);
        objc_release(ch);
    }
}
static id ocd_init5(id s, SEL c, id insIdx, id insObjs, id remIdx, id remObjs, id extra) {
    id all = arr_new();
    add_from_set(all, insIdx, insObjs, CH_INSERT);
    add_from_set(all, remIdx, remObjs, CH_REMOVE);
    if (extra) MSG(void, all, "addObjectsFromArray:", extra);
    id r = ocd_init_changes(s, c, all);
    objc_release(all);
    return r;
}
static id ocd_init4(id s, SEL c, id insIdx, id insObjs, id remIdx, id remObjs) { return ocd_init5(s, c, insIdx, insObjs, remIdx, remObjs, 0); }
static BOOL ocd_has(id s, SEL c) { (void)c; return MSG0(u64, R(s)->o[0], "count") || MSG0(u64, R(s)->o[1], "count"); }
static id ocd_all(id s) {
    id a = arr_new();
    MSG(void, a, "addObjectsFromArray:", R(s)->o[1]);
    MSG(void, a, "addObjectsFromArray:", R(s)->o[0]);
    return a;
}
/* inverte: cada inserção vira remoção no mesmo índice e vice-versa */
static id ocd_inverse(id s, SEL c) {
    (void)c;
    id a = ocd_all(s), out = arr_new();
    u64 n = MSG0(u64, a, "count");
    for (u64 i = 0; i < n; i++) {
        id ch = MSG(id, a, "objectAtIndex:", i);
        id inv = occ_make(R(ch)->o[0], R(ch)->n[0] == CH_INSERT ? CH_REMOVE : CH_INSERT, (u64)R(ch)->n[1], (u64)R(ch)->n[2]);
        cx_arr_add(out, inv);
        objc_release(inv);
    }
    id d = ocd_init_changes(rec_new(&ocd_c), 0, out);
    objc_release(a); objc_release(out);
    return ar(d);
}
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
static id ocd_transform(id s, SEL c, id block) {
    (void)c;
    if (!block) return ar(ret(s));
    id (*fn)(id, id) = (id (*)(id, id))((blk_t *)block)->invoke;
    id a = ocd_all(s), out = arr_new();
    u64 n = MSG0(u64, a, "count");
    for (u64 i = 0; i < n; i++) {
        id ch = MSG(id, a, "objectAtIndex:", i);
        id nc = fn(block, ch);
        if (is_change(nc)) cx_arr_add(out, nc);
    }
    id d = ocd_init_changes(rec_new(&ocd_c), 0, out);
    objc_release(a); objc_release(out);
    return ar(d);
}
static id ocd_enum(id s, SEL c) { (void)c; id a = ocd_all(s); id e = MSG0(id, a, "objectEnumerator"); objc_release(a); return e; }
static u64 ocd_fast(id s, SEL c, void *st, id *buf, u64 len) {
    (void)c;
    /* enumera removals e depois insertions, como o Foundation; o array temporário vive no pool */
    id a = ar(ocd_all(s));
    return MSG(u64, a, "countByEnumeratingWithState:objects:count:", st, buf, len);
}

/* ================================================================ NSEnergyFormatter */
CLS(ef, NSEnergyFormatter)
enum { EF_J = 11, EF_KJ = 14, EF_CAL = (7 << 8) + 1, EF_KCAL = (7 << 8) + 2 };
/* o[0] numberFormatter; n[0] unitStyle (1 curto, 2 médio, 3 longo); n[1] forFoodEnergyUse */
static id ef_init(id s, SEL c) {
    (void)c;
    id nf = MSG0(id, MSG0(id, cls("NSNumberFormatter"), "alloc"), "init");
    if (nf) { MSG(void, nf, "setNumberStyle:", (u64)1); MSG(void, nf, "setMaximumFractionDigits:", (u64)1); }
    R(s)->o[0] = nf;
    R(s)->n[0] = 2;
    return s;
}
static const char *ef_unit(i64 unit, int style, int plural) {
    switch (unit) {
    case EF_J: return style == 3 ? (plural ? "joules" : "joule") : "J";
    case EF_KJ: return style == 3 ? (plural ? "quilojoules" : "quilojoule") : "kJ";
    case EF_CAL: return style == 3 ? (plural ? "calorias" : "caloria") : "cal";
    case EF_KCAL: return style == 3 ? (plural ? "quilocalorias" : "quilocaloria") : "kcal";
    }
    return "";
}
static id ef_num(id s, double v) {
    id n = cx_num_d(v);
    id r = R(s)->o[0] ? MSG(id, R(s)->o[0], "stringFromNumber:", n) : 0;
    objc_release(n);
    return r;
}
static id ef_value_unit(id s, SEL c, double v, i64 unit) {
    (void)c;
    id num = ef_num(s, v);
    char b[160];
    int style = (int)R(s)->n[0];
    snprintf(b, sizeof b, "%s%s%s", num ? cx_cstr(num) : "", style == 1 ? "" : " ", ef_unit(unit, style, v != 1.0));
    return ar(cx_str(b));
}
static id ef_unit_string(id s, SEL c, double v, i64 unit) { (void)c; return ar(cx_str(ef_unit(unit, (int)R(s)->n[0], v != 1.0))); }
static i64 ef_pick(id s, double joules, double *v) {
    if (R(s)->n[1]) { *v = joules / 4184.0; return EF_KCAL; }   /* alimentos: quilocaloria */
    double a = joules < 0 ? -joules : joules;
    if (a >= 1000.0) { *v = joules / 1000.0; return EF_KJ; }
    *v = joules;
    return EF_J;
}
static id ef_from_joules(id s, SEL c, double joules) { double v; i64 u = ef_pick(s, joules, &v); return ef_value_unit(s, c, v, u); }
static id ef_unit_from_joules(id s, SEL c, double joules, i64 *used) {
    double v;
    i64 u = ef_pick(s, joules, &v);
    if (used) *used = u;
    return ef_unit_string(s, c, v, u);
}
static id ef_for_obj(id s, SEL c, id o) {
    if (!o || !MSG(BOOL, o, "respondsToSelector:", sel_registerName("doubleValue"))) return 0;
    return ef_from_joules(s, c, MSG0(double, o, "doubleValue"));
}
/* "12,5 kJ", "300 cal"... -> NSNumber em joules */
static BOOL ef_get_obj(id s, SEL c, id *out, id str, id *err) {
    (void)s; (void)c;
    if (err) *err = 0;
    if (out) *out = 0;
    if (!str) return NO;
    const char *t = cx_cstr(str);
    char num[64];
    size_t k = 0;
    for (; *t && k + 1 < sizeof num && ((*t >= '0' && *t <= '9') || *t == ',' || *t == '.' || *t == '-' || *t == ' '); t++)
        if (*t != ' ') num[k++] = *t == ',' ? '.' : *t;
    num[k] = 0;
    if (!k) return NO;
    double v = strtod(num, 0), f;
    if (!strncasecmp(t, "kJ", 2) || !strncasecmp(t, "quilojoule", 10)) f = 1000.0;
    else if (!strncasecmp(t, "kcal", 4) || !strncasecmp(t, "quilocaloria", 12) || !strncmp(t, "Cal", 3)) f = 4184.0;
    else if (!strncasecmp(t, "cal", 3)) f = 4.184;
    else if (!*t || !strncasecmp(t, "J", 1)) f = 1.0;
    else return NO;
    if (out) *out = ar(cx_num_d(v * f));
    return YES;
}

/* ================================================================ predicados constantes */
CLS(tp, NSTruePredicate) CLS(fp, NSFalsePredicate)
static BOOL tp_eval(id s, SEL c, id o) { (void)s; (void)c; (void)o; return YES; }
static BOOL tp_eval2(id s, SEL c, id o, id v) { (void)s; (void)c; (void)o; (void)v; return YES; }
static BOOL fp_eval(id s, SEL c, id o) { (void)s; (void)c; (void)o; return NO; }
static BOOL fp_eval2(id s, SEL c, id o, id v) { (void)s; (void)c; (void)o; (void)v; return NO; }
static id tp_fmt(id s, SEL c) { (void)s; (void)c; return ar(cx_str("TRUEPREDICATE")); }
static id fp_fmt(id s, SEL c) { (void)s; (void)c; return ar(cx_str("FALSEPREDICATE")); }
static id self_copy(id s, SEL c) { (void)c; return ret(s); }
static id self_copy_zone(id s, SEL c, void *z) { (void)c; (void)z; return ret(s); }
static id pred_default(id k, SEL c) {
    (void)c;
    static id t, f;
    id *slot = (cx_class_t *)k == &tp_c ? &t : &f;
    if (!*slot) {
        id o = cx_alloc_instance((cx_class_t *)k);
        if (!__sync_bool_compare_and_swap(slot, 0, o)) objc_release(o);
    }
    return *slot;
}
static id pred_with_subst(id s, SEL c, id vars) { (void)c; (void)vars; return ar(ret(s)); }

/* ================================================================ NSTextCheckingResult concretos */
#define TCR(name, type) CLS(name, name) \
    static u64 name##_type(id s, SEL c) { (void)s; (void)c; return (u64)(type); }
TCR(NSSpellCheckingResult, 1)
TCR(NSOrthographyCheckingResult, 2)
TCR(NSGrammarCheckingResult, 4)
TCR(NSDateCheckingResult, 8)
TCR(NSAddressCheckingResult, 16)
TCR(NSLinkCheckingResult, 32)
TCR(NSQuoteCheckingResult, 64)
TCR(NSDashCheckingResult, 128)
TCR(NSReplacementCheckingResult, 256)
TCR(NSCorrectionCheckingResult, 512)
TCR(NSRegularExpressionCheckingResult, 1024)
TCR(NSPhoneNumberCheckingResult, 2048)
TCR(NSTransitInformationCheckingResult, 4096)
CLS(NSSimpleRegularExpressionCheckingResult, NSSimpleRegularExpressionCheckingResult)
CLS(NSExtendedRegularExpressionCheckingResult, NSExtendedRegularExpressionCheckingResult)
CLS(NSComplexRegularExpressionCheckingResult, NSComplexRegularExpressionCheckingResult)

/* ================================================================ Markdown */
CLS(mpo, NSAttributedStringMarkdownParsingOptions) CLS(msp, NSAttributedStringMarkdownSourcePosition)
/* opções: o[0] languageCode; n[0] allowsExtendedAttributes; n[1] interpretedSyntax; n[2] failurePolicy;
 * n[3] appliesSourcePositionAttributes */
static id mpo_init(id s, SEL c) { (void)c; return s; }   /* padrão: sintaxe completa (0), devolver erro (0) */
/* posição: n[0..3] startLine, startColumn, endLine, endColumn (1-based; coluna em bytes UTF-8, como o cmark) */
static id msp_init(id s, SEL c, i64 sl, i64 sc, i64 el, i64 ec) {
    (void)c;
    R(s)->n[0] = sl; R(s)->n[1] = sc; R(s)->n[2] = el; R(s)->n[3] = ec;
    return s;
}
/* deslocamento UTF-16 do byte da linha/coluna dada; -1 fora do texto */
static i64 utf16_at(const char *t, i64 line, i64 col) {
    i64 l = 1, u16 = 0;
    const unsigned char *p = (const unsigned char *)t;
    while (*p && l < line) { if (*p == '\n') l++; u16 += (*p & 0xC0) != 0x80 ? ((*p >= 0xF0) ? 2 : 1) : 0; p++; }
    if (l != line) return -1;
    for (i64 b = 1; b < col && *p && *p != '\n'; b++, p++) u16 += (*p & 0xC0) != 0x80 ? ((*p >= 0xF0) ? 2 : 1) : 0;
    return u16;
}
typedef struct { u64 location, length; } rng_t;
static rng_t msp_range(id s, SEL c, id str) {
    (void)c;
    rng_t r = {(u64)NOT_FOUND, 0};
    if (!str) return r;
    const char *t = cx_cstr(str);
    i64 a = utf16_at(t, R(s)->n[0], R(s)->n[1]);
    i64 b = utf16_at(t, R(s)->n[2], R(s)->n[3] + 1);   /* endColumn é inclusiva */
    if (a < 0 || b < a) return r;
    r.location = (u64)a; r.length = (u64)(b - a);
    return r;
}

/* ================================================================ morfologia */
CLS(mor, NSMorphology) CLS(mpr, NSMorphologyPronoun) CLS(mcp, NSMorphologyCustomPronoun)
CLS(toa, NSTermOfAddress) CLS(inr, NSInflectionRule) CLS(ine, NSInflectionRuleExplicit)
/* NSMorphology: n[0] grammaticalGender, n[1] partOfSpeech, n[2] number, n[3] grammaticalCase,
 * n[4] determination, n[5] grammaticalPerson, n[6] pronounType, n[7] definiteness; o[0] pronomes por língua */
static BOOL mor_unspecified(id s, SEL c) { (void)c; for (int i = 0; i < 8; i++) if (R(s)->n[i]) return NO; return YES; }
/* o mOS não guarda a forma de tratamento do usuário: a morfologia fica não especificada */
static id mor_user(id k, SEL c) { (void)k; (void)c; return ar(rec_new(&mor_c)); }
static id mor_custom(id s, SEL c, id lang) {
    (void)c;
    return lang && R(s)->o[0] ? MSG(id, R(s)->o[0], "objectForKey:", lang) : 0;
}
static BOOL mor_set_custom(id s, SEL c, id pron, id lang, id *err) {
    (void)c;
    if (err) *err = 0;
    if (!lang) return NO;
    if (!R(s)->o[0]) R(s)->o[0] = MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init");
    if (pron) MSG(void, R(s)->o[0], "setObject:forKey:", pron, lang);
    else MSG(void, R(s)->o[0], "removeObjectForKey:", lang);
    return YES;
}
/* NSMorphologyPronoun: o[0] pronoun, o[1] morphology, o[2] dependentMorphology */
static id mpr_init(id s, SEL c, id p, id m, id dm) {
    (void)c;
    put(&R(s)->o[0], cpy(p)); put(&R(s)->o[1], cpy(m)); put(&R(s)->o[2], cpy(dm));
    return s;
}
/* NSMorphologyCustomPronoun: o[0..4] subject, object, possessive, possessiveAdjective, reflexive */
static BOOL mcp_supported(id k, SEL c, id lang) {
    (void)k; (void)c;
    const char *l = lang ? cx_cstr(lang) : "";
    return l[0] == 'e' && l[1] == 'n' && (!l[2] || l[2] == '-' || l[2] == '_');   /* só o inglês tem pronomes próprios */
}
static id mcp_required(id k, SEL c, id lang) {
    if (!mcp_supported(k, c, lang)) return ar(arr_new());
    static const char *const keys[] = {"subjectForm", "objectForm", "possessiveForm", "possessiveAdjectiveForm", "reflexiveForm"};
    id a = arr_new();
    for (int i = 0; i < 5; i++) { id s = cx_str(keys[i]); cx_arr_add(a, s); objc_release(s); }
    return ar(a);
}
/* NSTermOfAddress: n[0] tipo (0 personalizado, 1 neutro, 2 feminino, 3 masculino); o[0] languageIdentifier; o[1] pronouns */
static id toa_kind(int kind) { id t = rec_new(&toa_c); R(t)->n[0] = kind; return ar(t); }
static id toa_neutral(id k, SEL c) { (void)k; (void)c; return toa_kind(1); }
static id toa_feminine(id k, SEL c) { (void)k; (void)c; return toa_kind(2); }
static id toa_masculine(id k, SEL c) { (void)k; (void)c; return toa_kind(3); }
static id toa_localized(id k, SEL c, id lang, id pronouns) {
    (void)k; (void)c;
    id t = rec_new(&toa_c);
    R(t)->o[0] = cpy(lang); R(t)->o[1] = cpy(pronouns);
    return ar(t);
}
/* NSInflectionRule: sem motor de inflexão (topo do arquivo) */
static id inr_auto(id k, SEL c) {
    (void)k; (void)c;
    static id r;
    if (!r) { id o = rec_new(&inr_c); if (!__sync_bool_compare_and_swap(&r, 0, o)) objc_release(o); }
    return r;
}
static BOOL inr_can(id k, SEL c, id lang) { (void)k; (void)c; (void)lang; return NO; }
static BOOL inr_can_pref(id k, SEL c) { (void)k; (void)c; return NO; }
static id ine_init(id s, SEL c, id m) { (void)c; put(&R(s)->o[0], cpy(m)); return s; }

/* ================================================================ NSMetadataQuery: tuplas e grupos */
CLS(mqt, NSMetadataQueryAttributeValueTuple) CLS(mqg, NSMetadataQueryResultGroup)
/* tupla: o[0] attribute, o[1] value, n[0] count; grupo: o[0] attribute, o[1] value, o[2] subgroups, o[3] results */
static u64 mqg_count(id s, SEL c) { (void)c; return R(s)->o[3] ? MSG0(u64, R(s)->o[3], "count") : 0; }
static id mqg_at(id s, SEL c, u64 i) {
    (void)c;
    if (i >= mqg_count(s, 0)) {
        MSG(void, cls("NSException"), "raise:format:", cx_str("NSRangeException"), cx_str("índice além do fim do grupo"));
        return 0;
    }
    return MSG(id, R(s)->o[3], "objectAtIndex:", i);
}
/* inicializadores internos para quem monta os grupos (o NSMetadataQuery do mOS ainda não agrupa resultados) */
static id mqt_init(id s, SEL c, id attr, id value, u64 count) {
    (void)c;
    put(&R(s)->o[0], cpy(attr)); put(&R(s)->o[1], ret(value)); R(s)->n[0] = (i64)count;
    return s;
}
static id mqg_init(id s, SEL c, id attr, id value, id subgroups, id results) {
    (void)c;
    put(&R(s)->o[0], cpy(attr)); put(&R(s)->o[1], ret(value)); put(&R(s)->o[2], cpy(subgroups)); put(&R(s)->o[3], cpy(results));
    return s;
}

/* ================================================================ NSGarbageCollector */
CLS(gc, NSGarbageCollector)
static id gc_default(id k, SEL c) { (void)k; (void)c; return 0; }   /* sem coletor (topo do arquivo) */

/* ================================================================ registro */
static id k_alloc(id k, SEL c) { (void)c; return cx_alloc_instance((cx_class_t *)k); }

void cx_fdn_classes_sdk_init(void) {
    cx_class_t *ob = cx_class_named("NSObject");
    if (!ob || cx_class_named("NSOrderedCollectionChange") == &occ_c) return;
    cx_class_t *k;
#define M(s, f) cx_add_method(k, s, (void *)(f))
#define CM(s, f) cx_add_cmethod(k, s, (void *)(f))

    k = &occ_c;
    rec_class(k, &occ_m, "NSOrderedCollectionChange", ob);
    CM("alloc", k_alloc);
    CM("changeWithObject:type:index:", occ_c3); CM("changeWithObject:type:index:associatedIndex:", occ_c4);
    M("initWithObject:type:index:", occ_init3); M("initWithObject:type:index:associatedIndex:", occ_init4);
    prop_o(k, 0, "object", 0); prop_n(k, 0, "changeType", 0); prop_n(k, 1, "index", 0); prop_n(k, 2, "associatedIndex", 0);
    M("isEqual:", rec_equal); M("hash", rec_hash); M("description", occ_desc);

    k = &ocd_c;
    rec_class(k, &ocd_m, "NSOrderedCollectionDifference", ob);
    CM("alloc", k_alloc);
    M("initWithChanges:", ocd_init_changes);
    M("initWithInsertIndexes:insertedObjects:removeIndexes:removedObjects:additionalChanges:", ocd_init5);
    M("initWithInsertIndexes:insertedObjects:removeIndexes:removedObjects:", ocd_init4);
    prop_o(k, 0, "insertions", 0); prop_o(k, 1, "removals", 0);
    M("hasChanges", ocd_has); M("inverseDifference", ocd_inverse);
    M("differenceByTransformingChangesWithBlock:", ocd_transform);
    M("objectEnumerator", ocd_enum); M("countByEnumeratingWithState:objects:count:", ocd_fast);
    M("isEqual:", rec_equal); M("hash", rec_hash);

    cx_class_t *fmt = cx_class_named("NSFormatter");
    k = &ef_c;
    rec_class(k, &ef_m, "NSEnergyFormatter", fmt ? fmt : ob);
    CM("alloc", k_alloc);
    M("init", ef_init);
    prop_o(k, 0, "numberFormatter", "setNumberFormatter:");
    prop_n(k, 0, "unitStyle", "setUnitStyle:");
    prop_b(k, 1, "isForFoodEnergyUse", "setForFoodEnergyUse:");
    M("stringFromValue:unit:", ef_value_unit); M("stringFromJoules:", ef_from_joules);
    M("unitStringFromValue:unit:", ef_unit_string); M("unitStringFromJoules:usedUnit:", ef_unit_from_joules);
    M("stringForObjectValue:", ef_for_obj); M("getObjectValue:forString:errorDescription:", ef_get_obj);

    cx_class_t *pred = cx_class_named("NSPredicate");
    if (pred) {
        k = &tp_c;
        cx_define_class(k, &tp_m, "NSTruePredicate", pred, 0);
        CM("defaultInstance", pred_default);
        M("evaluateWithObject:", tp_eval); M("evaluateWithObject:substitutionVariables:", tp_eval2);
        M("predicateFormat", tp_fmt); M("description", tp_fmt);
        M("predicateWithSubstitutionVariables:", pred_with_subst);
        M("copy", self_copy); M("copyWithZone:", self_copy_zone);
        k = &fp_c;
        cx_define_class(k, &fp_m, "NSFalsePredicate", pred, 0);
        CM("defaultInstance", pred_default);
        M("evaluateWithObject:", fp_eval); M("evaluateWithObject:substitutionVariables:", fp_eval2);
        M("predicateFormat", fp_fmt); M("description", fp_fmt);
        M("predicateWithSubstitutionVariables:", pred_with_subst);
        M("copy", self_copy); M("copyWithZone:", self_copy_zone);
    }

    cx_class_t *tcr = cx_class_named("NSTextCheckingResult");
    if (tcr) {
#define DT(name, super) k = &name##_c; cx_define_class(k, &name##_m, #name, super, 0); M("resultType", name##_type);
        DT(NSSpellCheckingResult, tcr) DT(NSOrthographyCheckingResult, tcr) DT(NSGrammarCheckingResult, tcr)
        DT(NSDateCheckingResult, tcr) DT(NSAddressCheckingResult, tcr) DT(NSLinkCheckingResult, tcr)
        DT(NSQuoteCheckingResult, tcr) DT(NSDashCheckingResult, tcr) DT(NSReplacementCheckingResult, tcr)
        DT(NSCorrectionCheckingResult, tcr) DT(NSRegularExpressionCheckingResult, tcr)
        DT(NSPhoneNumberCheckingResult, tcr) DT(NSTransitInformationCheckingResult, tcr)
#undef DT
        /* as três variantes da expressão regular herdam o resultType 1024 */
        cx_define_class(&NSSimpleRegularExpressionCheckingResult_c, &NSSimpleRegularExpressionCheckingResult_m,
                        "NSSimpleRegularExpressionCheckingResult", &NSRegularExpressionCheckingResult_c, 0);
        cx_define_class(&NSExtendedRegularExpressionCheckingResult_c, &NSExtendedRegularExpressionCheckingResult_m,
                        "NSExtendedRegularExpressionCheckingResult", &NSRegularExpressionCheckingResult_c, 0);
        cx_define_class(&NSComplexRegularExpressionCheckingResult_c, &NSComplexRegularExpressionCheckingResult_m,
                        "NSComplexRegularExpressionCheckingResult", &NSRegularExpressionCheckingResult_c, 0);
    }

    k = &mpo_c;
    rec_class(k, &mpo_m, "NSAttributedStringMarkdownParsingOptions", ob);
    CM("alloc", k_alloc); M("init", mpo_init);
    prop_b(k, 0, "allowsExtendedAttributes", "setAllowsExtendedAttributes:");
    prop_n(k, 1, "interpretedSyntax", "setInterpretedSyntax:");
    prop_n(k, 2, "failurePolicy", "setFailurePolicy:");
    prop_o(k, 0, "languageCode", "setLanguageCode:");
    prop_b(k, 3, "appliesSourcePositionAttributes", "setAppliesSourcePositionAttributes:");
    k = &msp_c;
    rec_class(k, &msp_m, "NSAttributedStringMarkdownSourcePosition", ob);
    CM("alloc", k_alloc);
    M("initWithStartLine:startColumn:endLine:endColumn:", msp_init);
    prop_n(k, 0, "startLine", 0); prop_n(k, 1, "startColumn", 0); prop_n(k, 2, "endLine", 0); prop_n(k, 3, "endColumn", 0);
    M("rangeInString:", msp_range); M("isEqual:", rec_equal); M("hash", rec_hash);

    k = &mor_c;
    rec_class(k, &mor_m, "NSMorphology", ob);
    CM("alloc", k_alloc); CM("userMorphology", mor_user);
    prop_n(k, 0, "grammaticalGender", "setGrammaticalGender:");
    prop_n(k, 1, "partOfSpeech", "setPartOfSpeech:");
    prop_n(k, 2, "number", "setNumber:");
    prop_n(k, 3, "grammaticalCase", "setGrammaticalCase:");
    prop_n(k, 4, "determination", "setDetermination:");
    prop_n(k, 5, "grammaticalPerson", "setGrammaticalPerson:");
    prop_n(k, 6, "pronounType", "setPronounType:");
    prop_n(k, 7, "definiteness", "setDefiniteness:");
    M("isUnspecified", mor_unspecified);
    M("customPronounForLanguage:", mor_custom); M("setCustomPronoun:forLanguage:error:", mor_set_custom);
    M("isEqual:", rec_equal); M("hash", rec_hash);
    k = &mpr_c;
    rec_class(k, &mpr_m, "NSMorphologyPronoun", ob);
    CM("alloc", k_alloc);
    M("initWithPronoun:morphology:dependentMorphology:", mpr_init);
    prop_o(k, 0, "pronoun", 0); prop_o(k, 1, "morphology", 0); prop_o(k, 2, "dependentMorphology", 0);
    M("isEqual:", rec_equal); M("hash", rec_hash);
    k = &mcp_c;
    rec_class(k, &mcp_m, "NSMorphologyCustomPronoun", ob);
    CM("alloc", k_alloc); CM("isSupportedForLanguage:", mcp_supported); CM("requiredKeysForLanguage:", mcp_required);
    prop_o(k, 0, "subjectForm", "setSubjectForm:"); prop_o(k, 1, "objectForm", "setObjectForm:");
    prop_o(k, 2, "possessiveForm", "setPossessiveForm:"); prop_o(k, 3, "possessiveAdjectiveForm", "setPossessiveAdjectiveForm:");
    prop_o(k, 4, "reflexiveForm", "setReflexiveForm:");
    M("isEqual:", rec_equal); M("hash", rec_hash);
    k = &toa_c;
    rec_class(k, &toa_m, "NSTermOfAddress", ob);
    CM("neutral", toa_neutral); CM("feminine", toa_feminine); CM("masculine", toa_masculine);
    CM("localizedForLanguageIdentifier:withPronouns:", toa_localized);
    prop_o(k, 0, "languageIdentifier", 0); prop_o(k, 1, "pronouns", 0);
    M("isEqual:", rec_equal); M("hash", rec_hash);
    k = &inr_c;
    rec_class(k, &inr_m, "NSInflectionRule", ob);
    CM("automaticRule", inr_auto); CM("canInflectLanguage:", inr_can); CM("canInflectPreferredLocalization", inr_can_pref);
    k = &ine_c;
    rec_class(k, &ine_m, "NSInflectionRuleExplicit", &inr_c);
    CM("alloc", k_alloc); M("initWithMorphology:", ine_init);
    prop_o(k, 0, "morphology", 0);

    k = &mqt_c;
    rec_class(k, &mqt_m, "NSMetadataQueryAttributeValueTuple", ob);
    CM("alloc", k_alloc); M("_initWithAttribute:value:count:", mqt_init);
    prop_o(k, 0, "attribute", 0); prop_o(k, 1, "value", 0); prop_n(k, 0, "count", 0);
    k = &mqg_c;
    rec_class(k, &mqg_m, "NSMetadataQueryResultGroup", ob);
    CM("alloc", k_alloc); M("_initWithAttribute:value:subgroups:results:", mqg_init);
    prop_o(k, 0, "attribute", 0); prop_o(k, 1, "value", 0); prop_o(k, 2, "subgroups", 0); prop_o(k, 3, "results", 0);
    M("resultCount", mqg_count); M("resultAtIndex:", mqg_at);

    k = &gc_c;
    cx_define_class(k, &gc_m, "NSGarbageCollector", ob, 0);
    CM("defaultCollector", gc_default);
#undef M
#undef CM
}
