/*
 * mOS libSystem — Core Spotlight: os métodos de serviço das classes públicas que faltavam. As classes e as propriedades
 * (CSPerson, CSCustomAttributeKey, CSSearchQueryContext, CSSuggestion, CSSearchableIndexDescription...) vêm da tabela
 * gerada dos headers (corespotlight_tab_classes.inc), registrada por intents_classes.c; aqui fica o que não é só
 * guardar e devolver:
 *  - CSSearchQuery procura nos itens que o app indexou no índice padrão (CSSearchableIndex, o índice local do processo):
 *    a consulta usa a sintaxe do Spotlight do mdq_core (title == "*mar*"cd && keywords == "praia"), com os atributos pelo
 *    nome da propriedade do CSSearchableItemAttributeSet ou pelo kMDItem equivalente. Entrega os itens achados no
 *    foundItemsHandler e termina no completionHandler (nil, ou o erro CSSearchQueryErrorDomain do macOS:
 *    InvalidQuery -2002, Cancelled -2003);
 *  - CSLocalizedString escolhe, entre as traduções, a da língua do usuário (depois a língua sem região, inglês e a
 *    primeira) e é essa NSString;
 *  - CSSuggestion compara pelo texto da sugestão; o mOS não gera sugestões com pontuação, então compareByRank: diz que
 *    as duas têm o mesmo peso (NSOrderedSame);
 *  - CSCustomAttributeKey recusa (nil) o nome fora da regra do header e usa os padrões documentados;
 *  - CSImportExtension é a classe-base de extensão de importação: quem implementa é a subclasse. A base não sabe ler
 *    nenhum arquivo e diz isso com o erro do índice (CSIndexErrorCodeUnknownError).
 */
#include "foundation.h"
#include "libc.h"
#include "mdq_core.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
const char *sel_getName(SEL s);
void _Block_release(const void *b);
id cx_pb_err(const char *dom, long code, const char *msg);
double CFAbsoluteTimeGetCurrent(void);
id cx_inc_get(id o, const char *key);
void cx_inc_put(id o, const char *key, id v);

static id cls(const char *n) { return (id)cx_class_named(n); }
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
#define INVOKE(b, T) ((T)((blk_t *)(b))->invoke)

enum { CSIndexErrorCodeUnknownError = -1, CSSearchQueryErrorCodeInvalidQuery = -2002, CSSearchQueryErrorCodeCancelled = -2003 };

/* ---------------------------------------------------------------- CSLocalizedString */
static id pick_localized(id d) {
    if (!d || !MSG0(u64, d, "count")) return 0;
    const char *loc = cx_locale_id();
    char full[32], dash[32], lang[16];
    size_t i = 0;
    for (; loc && loc[i] && loc[i] != '@' && loc[i] != '.' && i + 1 < sizeof full; i++) full[i] = loc[i];
    full[i] = 0;
    for (i = 0; full[i]; i++) dash[i] = full[i] == '_' ? '-' : full[i];
    dash[i] = 0;
    for (i = 0; full[i] && full[i] != '_' && full[i] != '-' && i + 1 < sizeof lang; i++) lang[i] = full[i];
    lang[i] = 0;
    const char *tries[] = {full, dash, lang, "en", 0};
    for (int t = 0; tries[t]; t++) {
        if (!tries[t][0]) continue;
        id v = MSG(id, d, "objectForKey:", cx_str(tries[t]));
        if (v) return v;
    }
    id keys = MSG0(id, d, "allKeys");
    id first = MSG(id, keys, "objectAtIndex:", (u64)0);
    return MSG(id, d, "objectForKey:", first);
}
static id ls_init(id s, SEL c, id strings) {
    (void)c;
    if (!s) return 0;
    id chosen = pick_localized(strings);
    IMP sup = cx_lookup(cx_class_named("NSString"), sel_registerName("initWithString:"));
    if (sup) s = ((id (*)(id, SEL, id))sup)(s, sel_registerName("initWithString:"), chosen ? chosen : cx_str(""));
    if (s && strings) { id cp = MSG0(id, strings, "copy"); cx_inc_put(s, "localizedStrings", cp); objc_release(cp); }
    return s;
}
static id ls_localized(id s, SEL c) { (void)c; return MSG(id, cls("NSString"), "stringWithString:", s); }

/* ---------------------------------------------------------------- CSSearchQuery */
/* o índice local de CSSearchableIndex: mesmo layout das instâncias registradas com ele (itens por identificador) */
typedef struct { void *isa; id items; id name; } cs_index_view_t;
typedef struct { void *isa; id uid, domain, attrs; id expiration; } cs_item_view_t;
typedef struct { void *isa; id type; id props; } cs_attrs_view_t;

/* "kMDItemTitle" -> title; "kMDItemAuthors" -> authorNames (o nome da propriedade no CSSearchableItemAttributeSet) */
static void attr_prop(const char *a, char *out, size_t cap) {
    static const char *const map[][2] = {{"kMDItemAuthors", "authorNames"}, {"kMDItemDescription", "contentDescription"},
                                         {"kMDItemContentCreationDate", "contentCreationDate"},
                                         {"kMDItemContentModificationDate", "contentModificationDate"}, {0, 0}};
    for (int i = 0; map[i][0]; i++) if (!strcmp(a, map[i][0])) { snprintf(out, cap, "%s", map[i][1]); return; }
    if (!strncmp(a, "kMDItem", 7) && a[7]) {
        const char *p = a + 7;
        int acronym = p[1] >= 'A' && p[1] <= 'Z';
        snprintf(out, cap, "%c%s", acronym ? p[0] : (p[0] >= 'A' && p[0] <= 'Z' ? p[0] + 32 : p[0]), p + 1);
        return;
    }
    snprintf(out, cap, "%s", a);
}
static const char *val_str(id v) {
    if (!v) return 0;
    if (cx_is_str(v)) return cx_cstr(v);
    cx_class_t *k = object_getClass(v);
    cx_class_t *dt = cx_class_named("NSDate"), *num = cx_class_named("NSNumber"), *url = cx_class_named("NSURL");
    if (dt && cx_is_subclass(k, dt)) {                            /* datas viram CFAbsoluteTime, como o mdq_core compara */
        char b[48];
        snprintf(b, sizeof b, "%f", MSG0(double, v, "timeIntervalSinceReferenceDate"));
        return cx_cstr(cx_str(b));
    }
    if (num && cx_is_subclass(k, num)) return cx_cstr(MSG0(id, v, "stringValue"));
    if (url && cx_is_subclass(k, url)) return cx_cstr(MSG0(id, v, "absoluteString"));
    return cx_cstr(MSG0(id, v, "description"));
}
static const char *item_get(void *ctx, const char *attr, int i) {
    cs_item_view_t *it = ctx;
    char p[96];
    attr_prop(attr, p, sizeof p);
    if (!strcmp(p, "uniqueIdentifier")) return i == 0 && it->uid ? cx_cstr(it->uid) : 0;
    if (!strcmp(p, "domainIdentifier")) return i == 0 && it->domain ? cx_cstr(it->domain) : 0;
    cs_attrs_view_t *a = (cs_attrs_view_t *)it->attrs;
    if (!a) return 0;
    if (!strcmp(p, "contentType")) return i == 0 && a->type ? cx_cstr(a->type) : 0;
    id v = a->props ? MSG(id, a->props, "objectForKey:", cx_str(p)) : 0;
    if (!v) return 0;
    cx_class_t *arr = cx_class_named("NSArray"), *set = cx_class_named("NSSet");
    if ((arr && cx_is_subclass(object_getClass(v), arr)) || (set && cx_is_subclass(object_getClass(v), set))) {
        id list = arr && cx_is_subclass(object_getClass(v), arr) ? v : MSG0(id, v, "allObjects");
        return (u64)i < MSG0(u64, list, "count") ? val_str(MSG(id, list, "objectAtIndex:", (u64)i)) : 0;
    }
    return i == 0 ? val_str(v) : 0;
}
static id q_err(long code, const char *msg) { return cx_pb_err("CSSearchQueryErrorDomain", code, msg); }
static void q_set_block(id s, const char *key, void *b) { id v = b ? (id)_Block_copy(b) : 0; cx_inc_put(s, key, v); if (v) _Block_release(v); }
static void q_set_found(id s, SEL c, void *b) { (void)c; q_set_block(s, "foundItemsHandler", b); }
static void q_set_done(id s, SEL c, void *b) { (void)c; q_set_block(s, "completionHandler", b); }
static id q_init_ctx(id s, SEL c, id text, id ctx) {
    (void)c;
    if (!s) return 0;
    if (text) { id t = MSG0(id, text, "copy"); cx_inc_put(s, "queryString", t); objc_release(t); }
    if (ctx) { id x = MSG0(id, ctx, "copy"); cx_inc_put(s, "queryContext", x); if (x) objc_release(x); }
    return s;
}
static id q_init_attrs(id s, SEL c, id text, id attrs) {
    (void)c;
    if (!s) return 0;
    if (text) { id t = MSG0(id, text, "copy"); cx_inc_put(s, "queryString", t); objc_release(t); }
    if (attrs) { id a = MSG0(id, attrs, "copy"); cx_inc_put(s, "fetchAttributes", a); objc_release(a); }
    return s;
}
static void q_finish(id s, id err) {
    void *done = cx_inc_get(s, "completionHandler");
    if (done) INVOKE(done, void (*)(void *, id))(done, err);
}
static void q_cancel(id s, SEL c) { (void)c; cx_inc_put(s, "cancelled", MSG(id, cls("NSNumber"), "numberWithBool:", (BOOL)1)); }
static void q_start(id s, SEL c) {
    (void)c;
    id cancelled = cx_inc_get(s, "cancelled");
    if (cancelled && MSG0(BOOL, cancelled, "boolValue")) { q_finish(s, q_err(CSSearchQueryErrorCodeCancelled, "a consulta foi cancelada")); return; }
    id qs = cx_inc_get(s, "queryString");
    char err[128] = {0};
    mdq_node *q = mdq_parse(qs ? cx_cstr(qs) : "", err, (int)sizeof err);
    if (!q) { q_finish(s, q_err(CSSearchQueryErrorCodeInvalidQuery, err[0] ? err : "consulta inválida")); return; }
    /* filtros extras do contexto (filterQueries): todos precisam casar */
    id ctx = cx_inc_get(s, "queryContext");
    id filters = ctx ? MSG0(id, ctx, "filterQueries") : 0;
    u64 nf = filters ? MSG0(u64, filters, "count") : 0;
    mdq_node *fq[16];
    u64 nfq = 0;
    for (u64 i = 0; i < nf && nfq < 16; i++) {
        mdq_node *f = mdq_parse(cx_cstr(MSG(id, filters, "objectAtIndex:", i)), err, (int)sizeof err);
        if (!f) {
            for (u64 j = 0; j < nfq; j++) mdq_free(fq[j]);
            mdq_free(q);
            q_finish(s, q_err(CSSearchQueryErrorCodeInvalidQuery, err[0] ? err : "filtro inválido"));
            return;
        }
        fq[nfq++] = f;
    }
    id tz = MSG0(id, cls("NSTimeZone"), "localTimeZone");     /* $time: o relógio e o fuso, como o mdquery.c */
    mdq_set_clock(CFAbsoluteTimeGetCurrent(), tz ? (long)MSG0(i64, tz, "secondsFromGMT") : 0);
    id found = MSG0(id, cls("NSMutableArray"), "array");
    cx_class_t *ic = cx_class_named("CSSearchableIndex");
    cs_index_view_t *ix = ic ? (cs_index_view_t *)MSG0(id, (id)ic, "defaultSearchableIndex") : 0;
    if (ix && ix->items) {
        id all = MSG0(id, ix->items, "allValues");
        u64 n = MSG0(u64, all, "count");
        for (u64 i = 0; i < n; i++) {
            id it = MSG(id, all, "objectAtIndex:", i);
            int ok = mdq_eval(q, item_get, it);
            for (u64 j = 0; ok && j < nfq; j++) ok = mdq_eval(fq[j], item_get, it);
            if (ok) MSG(void, found, "addObject:", it);
        }
    }
    for (u64 j = 0; j < nfq; j++) mdq_free(fq[j]);
    mdq_free(q);
    u64 count = MSG0(u64, found, "count");
    cx_inc_put(s, "foundItemCount", cx_num_i((i64)count));
    void *h = cx_inc_get(s, "foundItemsHandler");
    if (h && count) INVOKE(h, void (*)(void *, id))(h, found);
    q_finish(s, 0);
}

/* ---------------------------------------------------------------- CSCustomAttributeKey
 * O header pede nome ASCII só com letras, dígitos e '_', e reserva o prefixo "kMD": fora disso o init devolve nil.
 * initWithKeyName: usa os padrões documentados (pesquisável SIM, pesquisável por padrão, único e multivalorado NÃO). */
static id num_b(BOOL b) { return MSG(id, cls("NSNumber"), "numberWithBool:", b); }
static int key_name_ok(id name) {
    const char *n = name && cx_is_str(name) ? cx_cstr(name) : 0;
    if (!n || !n[0] || !strncmp(n, "kMD", 3)) return 0;
    for (; *n; n++)
        if (!((*n >= 'a' && *n <= 'z') || (*n >= 'A' && *n <= 'Z') || (*n >= '0' && *n <= '9') || *n == '_')) return 0;
    return 1;
}
static id cak_init_full(id s, SEL c, id name, BOOL searchable, BOOL byDefault, BOOL unique, BOOL multi) {
    (void)c;
    if (!s) return 0;
    if (!key_name_ok(name)) { objc_release(s); return 0; }
    id n = MSG0(id, name, "copy");
    cx_inc_put(s, "keyName", n);
    objc_release(n);
    cx_inc_put(s, "searchable", num_b(searchable));
    cx_inc_put(s, "searchableByDefault", num_b(byDefault));
    cx_inc_put(s, "unique", num_b(unique));
    cx_inc_put(s, "multiValued", num_b(multi));
    return s;
}
static id cak_init(id s, SEL c, id name) { return cak_init_full(s, c, name, YES, NO, NO, NO); }

/* ---------------------------------------------------------------- CSSuggestion e CSImportExtension */
static long sg_compare(id s, SEL c, id other) {
    (void)c;
    id a = MSG0(id, s, "localizedAttributedSuggestion"), b = other ? MSG0(id, other, "localizedAttributedSuggestion") : 0;
    id sa = a ? MSG0(id, a, "string") : cx_str(""), sb = b ? MSG0(id, b, "string") : cx_str("");
    return MSG(long, sa, "localizedStandardCompare:", sb);
}
static long sg_rank(id s, SEL c, id other) { (void)s; (void)c; (void)other; return 0; }   /* NSOrderedSame: sem pontuação */
static BOOL ie_update(id s, SEL c, id attrs, id url, id *error) {
    (void)s; (void)c; (void)attrs; (void)url;
    if (error) *error = cx_pb_err("CSIndexErrorDomain", CSIndexErrorCodeUnknownError, "a extensão de importação não leu o arquivo");
    return NO;
}

void cx_corespotlight_classes_init(void) {
    cx_class_t *k;
    if ((k = cx_class_named("CSLocalizedString"))) {
        cx_add_method(k, "initWithLocalizedStrings:", (void *)ls_init);
        cx_add_method(k, "localizedString", (void *)ls_localized);
    }
    if ((k = cx_class_named("CSSearchQuery"))) {
        cx_add_method(k, "initWithQueryString:queryContext:", (void *)q_init_ctx);
        cx_add_method(k, "initWithQueryString:attributes:", (void *)q_init_attrs);
        cx_add_method(k, "setFoundItemsHandler:", (void *)q_set_found);
        cx_add_method(k, "setCompletionHandler:", (void *)q_set_done);
        cx_add_method(k, "start", (void *)q_start);
        cx_add_method(k, "cancel", (void *)q_cancel);
    }
    if ((k = cx_class_named("CSCustomAttributeKey"))) {
        cx_add_method(k, "initWithKeyName:", (void *)cak_init);
        cx_add_method(k, "initWithKeyName:searchable:searchableByDefault:unique:multiValued:", (void *)cak_init_full);
    }
    if ((k = cx_class_named("CSSuggestion"))) {
        cx_add_method(k, "compare:", (void *)sg_compare);
        cx_add_method(k, "compareByRank:", (void *)sg_rank);
    }
    if ((k = cx_class_named("CSImportExtension"))) cx_add_method(k, "updateAttributes:forFileAtURL:error:", (void *)ie_update);
}
