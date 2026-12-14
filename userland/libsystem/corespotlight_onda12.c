/*
 * mOS libSystem — Core Spotlight, onda 12: a busca do usuário (CSUserQuery) nos itens que o próprio processo indexou
 * no CSSearchableIndex padrão, com as sugestões, o retorno de uso (userEngaged...) e a ordem por uso; é o que o overlay
 * Swift do CoreSpotlight (userland/sdk/swift-objc/CoreSpotlight: results, responses, suggestions) consome.
 *  - a consulta do usuário é texto livre: cada palavra precisa ser o começo de uma palavra de algum texto do item
 *    (os atributos de texto do CSSearchableItemAttributeSet), sem diferença de maiúsculas nem de acentos; os
 *    filterQueries do contexto usam a sintaxe do Spotlight (mdq_core) e todos precisam casar;
 *  - a última palavra, se não terminar em espaço, gera as sugestões: as palavras dos itens que começam com ela,
 *    com o texto anterior da consulta, pela frequência (e pelo uso das sugestões escolhidas antes). Só há sugestões
 *    com o foundSuggestionsHandler definido, e foundSuggestionCount fica zero sem ele, como diz o header;
 *  - maxResultCount e maxSuggestionCount 0 são sem limite; com enableRankedResults os maxRankedResultCount primeiros
 *    (100 por padrão, como o header) vêm pela ordem de uso registrada pelo userEngaged... (selecionar pesa 2, focar
 *    pesa 1), e o resto pela ordem do texto;
 *  - o cancelamento antes do start termina com CSSearchQueryErrorCodeCancelled (-2003), como o CSSearchQuery;
 *  - +prepare e +prepareProtectionClasses: criam o registro de uso do processo (o mOS não tem modelo semântico para
 *    carregar; disableSemanticSearch é guardado e a busca é sempre a textual).
 * A ordem do CSSearchableItem (compareByRank:) e a do CSSuggestion com pontuação seguem esse registro.
 * Registro: cx_corespotlight_onda12_init, depois do cx_small2_init (fw_small2.c) e do cx_corespotlight_classes_init,
 * porque troca o start/cancel do CSUserQuery de lá.
 */
#include "foundation.h"
#include "libc.h"
#include "mdq_core.h"

void objc_release(id o);
id objc_autorelease(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
id cx_pb_bag(id o);
id cx_pb_err(const char *dom, long code, const char *msg);
double CFAbsoluteTimeGetCurrent(void);

static id cls(const char *n) { return (id)cx_class_named(n); }
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
#define INVOKE(b, T) ((T)((blk_t *)(b))->invoke)

enum { CSSearchQueryErrorCodeInvalidQuery = -2002, CSSearchQueryErrorCodeCancelled = -2003 };
enum { CSUserInteractionSelect = 0, CSUserInteractionFocus = 1 };
enum { CSSuggestionKindCustom = 1 };                 /* sugestão tirada do conteúdo que o app indexou */
#define UQ_MAX_PALAVRAS 32

/* o mesmo layout das instâncias de slack_frameworks.c (índice, item e conjunto de atributos) */
typedef struct { void *isa; id items; id name; } uq_indice_t;
typedef struct { void *isa; id uid, domain, attrs; id expiration; } uq_item_t;
typedef struct { void *isa; id type; id props; } uq_attrs_t;

static id bget(id o, const char *k) { return o ? MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(k)) : 0; }
static void bset(id o, const char *k, id v) {
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(k));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(k));
}
static long bget_l(id o, const char *k, long padrao) { id v = bget(o, k); return v ? MSG0(long, v, "longValue") : padrao; }
static id num_b(BOOL b) { return MSG(id, cls("NSNumber"), "numberWithBool:", b); }
static int eh_classe(id v, const char *nome) {
    cx_class_t *k = cx_class_named(nome);
    return v && k && cx_is_subclass(object_getClass(v), k);
}

/* ---------------------------------------------------------------- registro de uso do processo */
static id g_uso_itens, g_uso_sugestoes, g_protecoes;  /* uid -> peso; texto da sugestão -> peso; classes preparadas */
static void uq_registro(void) {
    if (!g_uso_itens) g_uso_itens = MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init");
    if (!g_uso_sugestoes) g_uso_sugestoes = MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init");
}
static long uq_peso(id dic, id chave) {
    id v = dic && chave ? MSG(id, dic, "objectForKey:", chave) : 0;
    return v ? MSG0(long, v, "longValue") : 0;
}
static void uq_soma(id dic, id chave, long n) {
    if (!dic || !chave) return;
    MSG(void, dic, "setObject:forKey:", cx_num_i(uq_peso(dic, chave) + n), chave);
}

/* ---------------------------------------------------------------- textos do item */
typedef struct { const char *t[64]; int n; } uq_textos_t;
static void uq_junta(uq_textos_t *x, id v) {
    if (!v || x->n >= 64) return;
    if (cx_is_str(v)) { x->t[x->n++] = cx_cstr(v); return; }
    if (eh_classe(v, "NSArray")) {
        u64 n = MSG0(u64, v, "count");
        for (u64 i = 0; i < n && x->n < 64; i++) {
            id e = MSG(id, v, "objectAtIndex:", i);
            if (e && cx_is_str(e)) x->t[x->n++] = cx_cstr(e);
        }
    }
}
/* todos os valores de texto do conjunto de atributos (título, nome, descrição, palavras-chave, conteúdo, autores...) */
static void uq_textos(id item, uq_textos_t *x) {
    x->n = 0;
    uq_attrs_t *a = (uq_attrs_t *)((uq_item_t *)item)->attrs;
    if (!a || !a->props) return;
    id vals = MSG0(id, a->props, "allValues");
    u64 n = MSG0(u64, vals, "count");
    for (u64 i = 0; i < n; i++) uq_junta(x, MSG(id, vals, "objectAtIndex:", i));
}
/* o peso do casamento: no nome ou no título vale mais */
static int uq_pontos(id item, const char *palavra) {
    uq_attrs_t *a = (uq_attrs_t *)((uq_item_t *)item)->attrs;
    static const char *const fortes[] = {"displayName", "title", 0};
    for (int k = 0; a && a->props && fortes[k]; k++) {
        id v = MSG(id, a->props, "objectForKey:", cx_str(fortes[k]));
        if (v && cx_is_str(v) && mdq_match(cx_cstr(v), palavra, 1, 1, 1)) return 2;
    }
    return 1;
}
static int uq_casa(const uq_textos_t *x, const char *palavra) {
    for (int i = 0; i < x->n; i++) if (mdq_match(x->t[i], palavra, 1, 1, 1)) return 1;
    return 0;
}

/* getter do mdq_core para os filterQueries: nome da propriedade ou kMDItem equivalente */
static void uq_prop(const char *a, char *out, size_t cap) {
    if (!strncmp(a, "kMDItem", 7) && a[7]) {
        const char *p = a + 7;
        int sigla = p[1] >= 'A' && p[1] <= 'Z';
        snprintf(out, cap, "%c%s", sigla ? p[0] : (p[0] >= 'A' && p[0] <= 'Z' ? p[0] + 32 : p[0]), p + 1);
        return;
    }
    snprintf(out, cap, "%s", a);
}
static const char *uq_valor(id v) {
    if (!v) return 0;
    if (cx_is_str(v)) return cx_cstr(v);
    if (eh_classe(v, "NSDate")) {
        char b[48];
        snprintf(b, sizeof b, "%f", MSG0(double, v, "timeIntervalSinceReferenceDate"));
        return cx_cstr(cx_str(b));
    }
    if (eh_classe(v, "NSNumber")) return cx_cstr(MSG0(id, v, "stringValue"));
    if (eh_classe(v, "NSURL")) return cx_cstr(MSG0(id, v, "absoluteString"));
    return cx_cstr(MSG0(id, v, "description"));
}
static const char *uq_get(void *ctx, const char *attr, int i) {
    uq_item_t *it = ctx;
    char p[96];
    uq_prop(attr, p, sizeof p);
    if (!strcmp(p, "uniqueIdentifier")) return i == 0 && it->uid ? cx_cstr(it->uid) : 0;
    if (!strcmp(p, "domainIdentifier")) return i == 0 && it->domain ? cx_cstr(it->domain) : 0;
    uq_attrs_t *a = (uq_attrs_t *)it->attrs;
    if (!a) return 0;
    if (!strcmp(p, "contentType")) return i == 0 && a->type ? cx_cstr(a->type) : 0;
    id v = a->props ? MSG(id, a->props, "objectForKey:", cx_str(p)) : 0;
    if (!v) return 0;
    if (eh_classe(v, "NSArray")) return (u64)i < MSG0(u64, v, "count") ? uq_valor(MSG(id, v, "objectAtIndex:", (u64)i)) : 0;
    return i == 0 ? uq_valor(v) : 0;
}

/* ---------------------------------------------------------------- palavras da consulta */
typedef struct { char buf[1024]; const char *p[UQ_MAX_PALAVRAS]; int n; int aberta; size_t inicio_ultima; } uq_consulta_t;
static int separador(unsigned char c) { return c < 0x80 && !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'); }
static void uq_quebra(const char *texto, uq_consulta_t *q) {
    size_t n = strlen(texto);
    if (n >= sizeof q->buf) n = sizeof q->buf - 1;
    memcpy(q->buf, texto, n);
    q->buf[n] = 0;
    q->n = 0;
    q->aberta = n > 0 && !separador((unsigned char)q->buf[n - 1]);   /* a última palavra ainda está sendo digitada */
    q->inicio_ultima = n;
    size_t i = 0;
    while (i < n && q->n < UQ_MAX_PALAVRAS) {
        while (i < n && separador((unsigned char)q->buf[i])) i++;
        if (i >= n) break;
        size_t ini = i;
        while (i < n && !separador((unsigned char)q->buf[i])) i++;
        q->inicio_ultima = ini;
        q->p[q->n++] = q->buf + ini;
        if (i < n) q->buf[i++] = 0;
    }
}

/* ---------------------------------------------------------------- CSUserQuery */
typedef struct { id item; long uso; int pontos; } uq_achado_t;
static int uq_cmp_texto(const uq_achado_t *a, const uq_achado_t *b) {
    if (a->pontos != b->pontos) return b->pontos - a->pontos;
    const char *x = a->item && ((uq_item_t *)a->item)->uid ? cx_cstr(((uq_item_t *)a->item)->uid) : "";
    const char *y = b->item && ((uq_item_t *)b->item)->uid ? cx_cstr(((uq_item_t *)b->item)->uid) : "";
    return strcmp(x, y);
}
static int uq_cmp_uso(const uq_achado_t *a, const uq_achado_t *b) {
    if (a->uso != b->uso) return a->uso < b->uso ? 1 : -1;
    return uq_cmp_texto(a, b);
}
static void uq_ordena(uq_achado_t *v, u64 n, int (*cmp)(const uq_achado_t *, const uq_achado_t *)) {
    for (u64 i = 1; i < n; i++) {                         /* inserção: estável e sem alocar */
        uq_achado_t x = v[i];
        u64 j = i;
        while (j > 0 && cmp(&x, &v[j - 1]) < 0) { v[j] = v[j - 1]; j--; }
        v[j] = x;
    }
}

typedef struct { id texto; long freq; } uq_sug_t;
static void uq_sugere(id s, id ctx, uq_consulta_t *q, uq_achado_t *base, u64 nbase) {
    void *h = bget(s, "foundSuggestionsHandler");
    if (!h) { bset(s, "foundSuggestionCount", cx_num_i(0)); return; }
    id lista = MSG0(id, cls("NSMutableArray"), "array");
    if (q->aberta && q->n > 0) {
        const char *ultima = q->p[q->n - 1];
        char prefixo[1024];
        size_t pl = q->inicio_ultima < sizeof prefixo ? q->inicio_ultima : sizeof prefixo - 1;
        id original = bget(s, "_textoConsulta");
        memcpy(prefixo, original ? cx_cstr(original) : "", pl);
        prefixo[pl] = 0;
        id freq = MSG0(id, cls("NSMutableDictionary"), "dictionary");   /* palavra -> frequência */
        for (u64 i = 0; i < nbase; i++) {
            uq_textos_t x;
            uq_textos(base[i].item, &x);
            for (int t = 0; t < x.n; t++) {
                const char *p = x.t[t];
                while (*p) {
                    while (*p && separador((unsigned char)*p)) p++;
                    const char *ini = p;
                    while (*p && !separador((unsigned char)*p)) p++;
                    size_t l = (size_t)(p - ini);
                    if (!l || l >= 256) continue;
                    char palavra[256];
                    memcpy(palavra, ini, l);
                    palavra[l] = 0;
                    if (strlen(palavra) <= strlen(ultima) || !mdq_match(palavra, ultima, 1, 1, 1)) continue;
                    id k = cx_str(palavra);
                    id v = MSG(id, freq, "objectForKey:", k);
                    MSG(void, freq, "setObject:forKey:", cx_num_i((v ? MSG0(long, v, "longValue") : 0) + 1), k);
                }
            }
        }
        id chaves = MSG0(id, freq, "allKeys");
        u64 n = MSG0(u64, chaves, "count");
        uq_sug_t *v = n ? (uq_sug_t *)malloc(n * sizeof *v) : 0;
        for (u64 i = 0; v && i < n; i++) {
            id k = MSG(id, chaves, "objectAtIndex:", i);
            char junto[1300];
            snprintf(junto, sizeof junto, "%s%s", prefixo, cx_cstr(k));
            id t = cx_str(junto);
            v[i].texto = t;
            v[i].freq = MSG0(long, MSG(id, freq, "objectForKey:", k), "longValue") + 2 * uq_peso(g_uso_sugestoes, t);
        }
        for (u64 i = 1; v && i < n; i++) {                /* mais frequente primeiro; empate pelo texto */
            uq_sug_t x = v[i];
            u64 j = i;
            while (j > 0 && (x.freq > v[j - 1].freq ||
                             (x.freq == v[j - 1].freq && MSG(long, x.texto, "localizedStandardCompare:", v[j - 1].texto) < 0))) {
                v[j] = v[j - 1];
                j--;
            }
            v[j] = x;
        }
        long max = ctx ? bget_l(ctx, "maxSuggestionCount", 0) : 0;
        for (u64 i = 0; v && i < n && (max <= 0 || (long)i < max); i++) {
            id sg = MSG0(id, MSG0(id, cls("CSSuggestion"), "alloc"), "init");
            id at = MSG(id, MSG0(id, cls("NSAttributedString"), "alloc"), "initWithString:", v[i].texto);
            bset(sg, "localizedAttributedSuggestion", at);
            objc_release(at);
            bset(sg, "suggestionKind", cx_num_i(CSSuggestionKindCustom));
            bset(sg, "_pontuacao", cx_num_i(v[i].freq));
            MSG(void, lista, "addObject:", sg);
            objc_release(sg);
        }
        free(v);
    }
    u64 total = MSG0(u64, lista, "count");
    bset(s, "foundSuggestionCount", cx_num_i((i64)total));
    if (total) INVOKE(h, void (*)(void *, id))(h, lista);
}

static void uq_fim(id s, id erro) {
    void *done = bget(s, "completionHandler");
    if (done) INVOKE(done, void (*)(void *, id))(done, erro);
}

static void uq_start(id s, SEL c) {
    (void)c;
    id cancelado = bget(s, "cancelled");
    if (cancelado && MSG0(BOOL, cancelado, "boolValue")) {
        uq_fim(s, cx_pb_err("CSSearchQueryErrorDomain", CSSearchQueryErrorCodeCancelled, "a consulta foi cancelada"));
        return;
    }
    uq_registro();
    id ctx = bget(s, "queryContext");
    id atual = ctx ? bget(ctx, "currentSuggestion") : 0;      /* a sugestão escolhida vira o texto da consulta */
    id at = atual ? bget(atual, "localizedAttributedSuggestion") : 0;
    id texto = at ? MSG0(id, at, "string") : bget(s, "queryString");
    if (!texto) texto = cx_str("");
    bset(s, "_textoConsulta", texto);
    uq_consulta_t q;
    uq_quebra(cx_cstr(texto), &q);

    char erro[128] = {0};
    id filtros = ctx ? MSG0(id, ctx, "filterQueries") : 0;
    u64 nf = filtros ? MSG0(u64, filtros, "count") : 0;
    mdq_node *fq[16];
    u64 nfq = 0;
    for (u64 i = 0; i < nf && nfq < 16; i++) {
        mdq_node *f = mdq_parse(cx_cstr(MSG(id, filtros, "objectAtIndex:", i)), erro, (int)sizeof erro);
        if (!f) {
            for (u64 j = 0; j < nfq; j++) mdq_free(fq[j]);
            uq_fim(s, cx_pb_err("CSSearchQueryErrorDomain", CSSearchQueryErrorCodeInvalidQuery, erro[0] ? erro : "filtro inválido"));
            return;
        }
        fq[nfq++] = f;
    }
    id tz = MSG0(id, cls("NSTimeZone"), "localTimeZone");
    mdq_set_clock(CFAbsoluteTimeGetCurrent(), tz ? (long)MSG0(i64, tz, "secondsFromGMT") : 0);

    cx_class_t *ic = cx_class_named("CSSearchableIndex");
    uq_indice_t *ix = ic ? (uq_indice_t *)MSG0(id, (id)ic, "defaultSearchableIndex") : 0;
    id todos = ix && ix->items ? MSG0(id, ix->items, "allValues") : 0;
    u64 n = todos ? MSG0(u64, todos, "count") : 0;
    uq_achado_t *achados = n ? (uq_achado_t *)malloc(n * sizeof *achados) : 0;   /* casam todas as palavras */
    uq_achado_t *base = n ? (uq_achado_t *)malloc(n * sizeof *base) : 0;         /* casam as anteriores (sugestões) */
    u64 na = 0, nb = 0;
    for (u64 i = 0; achados && base && i < n; i++) {
        id it = MSG(id, todos, "objectAtIndex:", i);
        int ok = 1;
        for (u64 j = 0; ok && j < nfq; j++) ok = mdq_eval(fq[j], uq_get, it);
        if (!ok || q.n == 0) continue;
        uq_textos_t x;
        uq_textos(it, &x);
        int pontos = 0, anteriores = 1;
        for (int w = 0; w < q.n - 1 && anteriores; w++) {
            if (uq_casa(&x, q.p[w])) pontos += uq_pontos(it, q.p[w]);
            else anteriores = 0;
        }
        if (!anteriores) continue;
        long uso = uq_peso(g_uso_itens, ((uq_item_t *)it)->uid);
        base[nb].item = it; base[nb].uso = uso; base[nb].pontos = pontos; nb++;
        if (!uq_casa(&x, q.p[q.n - 1])) continue;
        achados[na].item = it; achados[na].uso = uso; achados[na].pontos = pontos + uq_pontos(it, q.p[q.n - 1]); na++;
    }
    for (u64 j = 0; j < nfq; j++) mdq_free(fq[j]);

    uq_ordena(achados, na, uq_cmp_texto);
    if (ctx && bget_l(ctx, "enableRankedResults", 0)) {
        long nr = bget_l(ctx, "maxRankedResultCount", 100);
        u64 r = nr < 0 ? 0 : (u64)nr < na ? (u64)nr : na;
        uq_ordena(achados, na, uq_cmp_uso);              /* os mais usados vêm primeiro... */
        uq_ordena(achados + r, na - r, uq_cmp_texto);    /* ...e além dos r primeiros volta a ordem do texto */
    }
    long max = ctx ? bget_l(ctx, "maxResultCount", 0) : 0;
    if (max > 0 && (u64)max < na) na = (u64)max;

    id lista = MSG0(id, cls("NSMutableArray"), "array");
    for (u64 i = 0; i < na; i++) MSG(void, lista, "addObject:", achados[i].item);
    bset(s, "foundItems", lista);
    bset(s, "foundItemCount", cx_num_i((i64)na));
    void *h = bget(s, "foundItemsHandler");
    if (h && na) INVOKE(h, void (*)(void *, id))(h, lista);
    uq_sugere(s, ctx, &q, base, nb);
    free(achados);
    free(base);
    uq_fim(s, 0);
}

static void uq_cancel(id s, SEL c) { (void)c; bset(s, "cancelled", num_b(1)); }
static BOOL uq_cancelado(id s, SEL c) { (void)c; id v = bget(s, "cancelled"); return v ? MSG0(BOOL, v, "boolValue") : 0; }
static u64 uq_n_itens(id s, SEL c) { (void)c; return (u64)bget_l(s, "foundItemCount", 0); }
static long uq_n_sugestoes(id s, SEL c) { (void)c; return bget_l(s, "foundSuggestionCount", 0); }
static void *uq_sug_handler(id s, SEL c) { (void)c; return bget(s, "foundSuggestionsHandler"); }
static void uq_set_sug_handler(id s, SEL c, void *b) {
    (void)c;
    id v = b ? (id)_Block_copy(b) : 0;
    bset(s, "foundSuggestionsHandler", v);
    if (v) _Block_release(v);
}
static id uq_protecoes(id s, SEL c) {
    (void)c;
    id v = bget(s, "protectionClasses");
    return v ? v : g_protecoes ? g_protecoes : MSG0(id, cls("NSArray"), "array");
}
static void uq_set_protecoes(id s, SEL c, id v) { (void)c; id cp = v ? MSG0(id, v, "copy") : 0; bset(s, "protectionClasses", cp); if (cp) objc_release(cp); }
static long uq_peso_interacao(long tipo) { return tipo == CSUserInteractionFocus ? 1 : 2; }
static void uq_engajou_item(id s, SEL c, id item, id visiveis, long tipo) {
    (void)s; (void)c; (void)visiveis;
    uq_registro();
    if (item) uq_soma(g_uso_itens, MSG0(id, item, "uniqueIdentifier"), uq_peso_interacao(tipo));
}
static void uq_engajou_sugestao(id s, SEL c, id sg, id visiveis, long tipo) {
    (void)s; (void)c; (void)visiveis;
    uq_registro();
    id at = sg ? bget(sg, "localizedAttributedSuggestion") : 0;
    if (at) uq_soma(g_uso_sugestoes, MSG0(id, at, "string"), uq_peso_interacao(tipo));
}
static void uq_prepara_protecoes(id k, SEL c, id classes) {
    (void)k; (void)c;
    uq_registro();
    id cp = classes ? MSG0(id, classes, "copy") : 0;
    if (g_protecoes) objc_release(g_protecoes);
    g_protecoes = cp;
}
static void uq_prepara(id k, SEL c) { (void)c; uq_prepara_protecoes(k, 0, 0); }

/* ---------------------------------------------------------------- CSUserQueryContext */
static id uc_novo(id k, SEL c) { (void)c; return objc_autorelease(MSG0(id, MSG0(id, k, "alloc"), "init")); }
static id uc_com_sugestao(id k, SEL c, id sg) {
    (void)c;
    id x = MSG0(id, MSG0(id, k, "alloc"), "init");
    if (sg) bset(x, "currentSuggestion", sg);
    return objc_autorelease(x);
}
static long uc_max_ranked(id s, SEL c) { (void)c; return bget_l(s, "maxRankedResultCount", 100); }
static void uc_set_max_ranked(id s, SEL c, long v) { (void)c; bset(s, "maxRankedResultCount", cx_num_i(v)); }
static BOOL uc_sem_semantica(id s, SEL c) { (void)c; return bget_l(s, "disableSemanticSearch", 0) != 0; }
static void uc_set_sem_semantica(id s, SEL c, BOOL v) { (void)c; bset(s, "disableSemanticSearch", num_b(v)); }
static id uc_teclado(id s, SEL c) { (void)c; return bget(s, "keyboardLanguage"); }
static void uc_set_teclado(id s, SEL c, id v) { (void)c; bset(s, "keyboardLanguage", v); }

/* ---------------------------------------------------------------- ordem por uso */
static long it_rank(id s, SEL c, id outro) {
    (void)c;
    long a = uq_peso(g_uso_itens, s ? MSG0(id, s, "uniqueIdentifier") : 0);
    long b = uq_peso(g_uso_itens, outro ? MSG0(id, outro, "uniqueIdentifier") : 0);
    return a > b ? -1 : a < b ? 1 : 0;                 /* NSOrderedAscending: o mais usado vem antes */
}
static long sg_rank(id s, SEL c, id outro) {
    (void)c;
    id pa = bget(s, "_pontuacao"), pb = outro ? bget(outro, "_pontuacao") : 0;
    if (!pa || !pb) return 0;                          /* sem pontuação (sugestão criada pelo app): mesmo peso */
    long a = MSG0(long, pa, "longValue"), b = MSG0(long, pb, "longValue");
    return a > b ? -1 : a < b ? 1 : 0;
}

void cx_corespotlight_onda12_init(void) {
    cx_class_t *k;
    if ((k = cx_class_named("CSUserQuery"))) {
        cx_add_method(k, "start", (void *)uq_start);
        cx_add_method(k, "cancel", (void *)uq_cancel);
        cx_add_method(k, "isCancelled", (void *)uq_cancelado);
        cx_add_method(k, "foundItemCount", (void *)uq_n_itens);
        cx_add_method(k, "foundSuggestionCount", (void *)uq_n_sugestoes);
        cx_add_method(k, "foundSuggestionsHandler", (void *)uq_sug_handler);
        cx_add_method(k, "setFoundSuggestionsHandler:", (void *)uq_set_sug_handler);
        cx_add_method(k, "protectionClasses", (void *)uq_protecoes);
        cx_add_method(k, "setProtectionClasses:", (void *)uq_set_protecoes);
        cx_add_method(k, "userEngagedWithItem:visibleItems:userInteractionType:", (void *)uq_engajou_item);
        cx_add_method(k, "userEngagedWithSuggestion:visibleSuggestions:userInteractionType:", (void *)uq_engajou_sugestao);
        cx_add_cmethod(k, "prepare", (void *)uq_prepara);
        cx_add_cmethod(k, "prepareProtectionClasses:", (void *)uq_prepara_protecoes);
    }
    if ((k = cx_class_named("CSUserQueryContext"))) {
        cx_add_cmethod(k, "userQueryContext", (void *)uc_novo);
        cx_add_cmethod(k, "userQueryContextWithCurrentSuggestion:", (void *)uc_com_sugestao);
        cx_add_method(k, "maxRankedResultCount", (void *)uc_max_ranked);
        cx_add_method(k, "setMaxRankedResultCount:", (void *)uc_set_max_ranked);
        cx_add_method(k, "disableSemanticSearch", (void *)uc_sem_semantica);
        cx_add_method(k, "setDisableSemanticSearch:", (void *)uc_set_sem_semantica);
        cx_add_method(k, "keyboardLanguage", (void *)uc_teclado);
        cx_add_method(k, "setKeyboardLanguage:", (void *)uc_set_teclado);
    }
    if ((k = cx_class_named("CSSearchableItem"))) cx_add_method(k, "compareByRank:", (void *)it_rank);
    if ((k = cx_class_named("CSSuggestion"))) cx_add_method(k, "compareByRank:", (void *)sg_rank);
}
