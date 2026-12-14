/*
 * mOS libSystem — Matter.framework (onda 8): as ~1500 classes MTR* dos headers públicos, as constantes e as funções C.
 *
 * O mOS não tem a pilha Matter (CHIP): não há controlador, nem fabric, nem sessão com acessório. O comportamento é o
 * de um Mac sem controlador Matter configurado, para todo app que liga o framework:
 *  - as classes de dados (structs, eventos e parâmetros de comando, ~1100) são de verdade: o init põe os valores
 *    padrão das propriedades não nulas (NSNumber 0, NSString vazia, NSData/NSArray vazios, struct nova), os getters e
 *    setters guardam o valor (cópia nas propriedades copy), os apelidos deprecated (groupId -> groupID) leem a mesma
 *    chave, copyWithZone: copia e description tem o formato do framework ("<Classe: campo:valor; >");
 *  - as respostas de comando (MTR*ResponseParams) montam-se de um dicionário de valor de dados de resposta
 *    (initWithResponseValue:error:), campo a campo pela ordem da tag de contexto, ou devolvem o erro do framework;
 *  - MTRBaseCluster* e MTRCluster*: initWithDevice:endpointID:queue: guarda o dispositivo, o endpoint e a fila; ler,
 *    escrever, assinar e invocar comandos responde na fila com o erro de estado inválido (MTRErrorCodeInvalidState),
 *    que é o que o framework devolve quando o controlador do dispositivo não está rodando; nos MTRCluster* a leitura
 *    vem do cache do MTRDevice (vazio) e a escrita vai para ele;
 *  - as funções de nome (MTRClusterNameForID e companhia) devolvem os mesmos nomes do framework do macOS.
 * As classes com comportamento próprio (payload de configuração, dataset Thread, fábrica, controlador, dispositivo,
 * caminhos...) ficam em matter_onda8_classes.c.
 *
 * Os métodos de propriedade e dos clusters não são registrados no início (seriam ~20 mil): +resolveInstanceMethod: /
 * +resolveClassMethod: das classes raiz acha o seletor na tabela (matter_onda8_tab.inc, gerada dos headers do SDK) e
 * acrescenta o IMP genérico na hora. Código original do mOS (MIT).
 */
#include "matter_onda8.h"

#include "matter_onda8_tab.inc"

const mt_dt_t *mt8_devtypes = MT_DEVTYPES;
u64 mt8_ndevtypes = sizeof MT_DEVTYPES / sizeof MT_DEVTYPES[0];

/* ---------------------------------------------------------------- constantes NSString (texto lido do framework) */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } mt_k_t;
#define K(var, text) \
    static mt_k_t var##_k = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_k;
K(MTRArrayValueType, "Array")
K(MTRAttributePathKey, "attributePath")
K(MTRBooleanValueType, "Boolean")
K(MTRCommandPathKey, "commandPath")
K(MTRContextTagKey, "contextTag")
K(MTRDataKey, "data")
K(MTRDataVersionKey, "dataVersion")
K(MTRDeviceControllerRegistrationControllerCompressedFabricIDKey, "MTRDeviceControllerRegistrationControllerCompressedFabricID")
K(MTRDeviceControllerRegistrationControllerContextKey, "MTRDeviceControllerRegistrationControllerContext")
K(MTRDeviceControllerRegistrationControllerIsRunningKey, "MTRDeviceControllerRegistrationControllerIsRunning")
K(MTRDeviceControllerRegistrationControllerNodeIDKey, "MTRDeviceControllerRegistrationControllerNodeID")
K(MTRDeviceControllerRegistrationDeviceInternalStateKey, "MTRDeviceControllerRegistrationDeviceInternalState")
K(MTRDeviceControllerRegistrationNodeIDKey, "MTRDeviceControllerRegistrationNodeID")
K(MTRDeviceControllerRegistrationNodeIDsKey, "MTRDeviceControllerRegistrationNodeIDs")
K(MTRDoubleValueType, "Double")
K(MTRErrorDomain, "MTRErrorDomain")
K(MTRErrorKey, "error")
K(MTREventIsHistoricalKey, "eventIsHistorical")
K(MTREventNumberKey, "eventNumber")
K(MTREventPathKey, "eventPath")
K(MTREventPriorityKey, "eventPriority")
K(MTREventSystemUpTimeKey, "eventSystemUpTime")
K(MTREventTimeTypeKey, "eventTimeType")
K(MTREventTimestampDateKey, "eventTimestampDate")
K(MTRFloatValueType, "Float")
K(MTRInteractionErrorDomain, "MTRInteractionErrorDomain")
K(MTRNullValueType, "Null")
K(MTROctetStringValueType, "OctetString")
K(MTRPreviousDataKey, "previousData")
K(MTRSignedIntegerValueType, "SignedInteger")
K(MTRStructureValueType, "Structure")
K(MTRTypeKey, "type")
K(MTRUTF8StringValueType, "UTF8String")
K(MTRUnsignedIntegerValueType, "UnsignedInteger")
K(MTRValueKey, "value")
K(MTRUnpoweredInitialPhase, "UnpoweredInitialPhase")
K(MTRCommissioningSessionTransportType, "CommissioningSessionTransportType")
#undef K
/* tamanhos do dataset Thread (size_t const) */
const size_t MTRSizeThreadNetworkName = 16;
const size_t MTRSizeThreadExtendedPanId = 8;
const size_t MTRSizeThreadExtendedPANID = 8;
const size_t MTRSizeThreadMasterKey = 16;
const size_t MTRSizeThreadPSKc = 16;
const size_t MTRSizeThreadPANID = 2;

/* ---------------------------------------------------------------- utilitários */
/* cx_class_named percorre todas as classes: guarda as achadas (a chave é o ponteiro do literal) */
id mt8_cls(const char *n) {
    static struct { const char *n; id c; } cache[64];
    unsigned h = (unsigned)(((u64)n >> 3) & 63);
    if (__atomic_load_n(&cache[h].n, __ATOMIC_ACQUIRE) == n) return cache[h].c;
    id c = (id)cx_class_named(n);
    id zero = nil;
    /* a entrada é escrita uma vez só (quem ganha a troca de c escreve n depois), então quem vê n vê o c certo */
    if (c && __atomic_compare_exchange_n(&cache[h].c, &zero, c, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        __atomic_store_n(&cache[h].n, n, __ATOMIC_RELEASE);
    return c;
}
id mt8_str(const char *s) { return cx_str(s ? s : ""); }
id mt8_new(const char *cls) { id k = mt8_cls(cls); return k ? MSG0(id, MSG0(id, k, "alloc"), "init") : nil; }
id mt8_num_u(u64 v) { return MSG(id, mt8_cls("NSNumber"), "numberWithUnsignedLongLong:", (unsigned long long)v); }
id mt8_num_i(i64 v) { return MSG(id, mt8_cls("NSNumber"), "numberWithLongLong:", (long long)v); }
id mt8_num_b(BOOL v) { return MSG(id, mt8_cls("NSNumber"), "numberWithBool:", v); }
u64 mt8_u(id n) { return n ? MSG0(u64, n, "unsignedLongLongValue") : 0; }
i64 mt8_i(id n) { return n ? MSG0(i64, n, "longLongValue") : 0; }
double mt8_d(id n) { return n ? MSG0(double, n, "doubleValue") : 0; }
BOOL mt8_b(id n) { return n ? MSG0(BOOL, n, "boolValue") : NO; }
id mt8_data(const void *p, u64 n) { return MSG(id, mt8_cls("NSData"), "dataWithBytes:length:", p, (unsigned long)n); }

typedef struct { cx_class_t *isa; id bag; } mt_obj_t;
id mt8_bag(id o) {
    if (!o) return nil;
    mt_obj_t *m = (mt_obj_t *)o;
    if (!m->bag) m->bag = MSG0(id, MSG0(id, mt8_cls("NSMutableDictionary"), "alloc"), "init");
    return m->bag;
}
id mt8_get(id o, const char *k) { return o ? MSG(id, mt8_bag(o), "objectForKey:", cx_str(k)) : nil; }
void mt8_put(id o, const char *k, id v) {
    if (!o) return;
    if (v) MSG(void, mt8_bag(o), "setObject:forKey:", v, cx_str(k));
    else MSG(void, mt8_bag(o), "removeObjectForKey:", cx_str(k));
}
void mt8_put_copy(id o, const char *k, id v) {
    id c = v ? MSG(id, v, "copyWithZone:", (void *)0) : nil;
    mt8_put(o, k, c);
    if (c) objc_release(c);
}

id mt8_erro(long codigo, const char *texto) {
    id ui = texto ? MSG(id, mt8_cls("NSDictionary"), "dictionaryWithObject:forKey:", cx_str(texto), cx_str("NSLocalizedDescription")) : nil;
    return MSG(id, mt8_cls("NSError"), "errorWithDomain:code:userInfo:", (id)MTRErrorDomain, codigo, ui);
}
id mt8_erro_ie(long codigo) {
    return MSG(id, mt8_cls("NSError"), "errorWithDomain:code:userInfo:", (id)MTRInteractionErrorDomain, codigo, (id)0);
}
void mt8_set_err(id *out, id e) { if (out) *out = e; }

typedef struct { void *blk; id a, b; int n; } mt_cb_t;
static void mt_cb_run(void *ctx) {
    mt_cb_t *c = ctx;
    if (c->n == 0) ((void (*)(void *))MT_BLK_FN(c->blk))(c->blk);
    else if (c->n == 1) ((void (*)(void *, id))MT_BLK_FN(c->blk))(c->blk, c->a);
    else ((void (*)(void *, id, id))MT_BLK_FN(c->blk))(c->blk, c->a, c->b);
    _Block_release(c->blk);
    if (c->a) objc_release(c->a);
    if (c->b) objc_release(c->b);
    free(c);
}
void mt8_async(id fila, void *blk, int n, id a, id b) {
    if (!blk) return;
    mt_cb_t *c = calloc(1, sizeof *c);
    if (!c) return;
    c->blk = _Block_copy(blk);
    c->n = n;
    c->a = a ? objc_retain(a) : nil;
    c->b = b ? objc_retain(b) : nil;
    dispatch_async_f(fila ? (void *)fila : dispatch_get_global_queue(0, 0), c, mt_cb_run);
}
void mt8_async_0(id fila, void *blk) { mt8_async(fila, blk, 0, nil, nil); }

id mt8_super_init(id s) {
    struct { id r; cx_class_t *s; } sup = {s, cx_class_named("NSObject")};
    return ((id (*)(void *, SEL))objc_msgSendSuper)(&sup, sel_registerName("init"));
}
void mt8_super_dealloc(id s) {
    struct { id r; cx_class_t *s; } sup = {s, cx_class_named("NSObject")};
    ((void (*)(void *, SEL))objc_msgSendSuper)(&sup, sel_registerName("dealloc"));
}

/* ---------------------------------------------------------------- tabela das classes */
const mt_cls_t *mt8_ent_nome(const char *n) {
    size_t lo = 0, hi = sizeof MT_TAB / sizeof MT_TAB[0];
    if (!n) return 0;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        int c = strcmp(MT_TAB[mid].nome, n);
        if (!c) return &MT_TAB[mid];
        if (c < 0) lo = mid + 1; else hi = mid;
    }
    return 0;
}
const mt_cls_t *mt8_ent(cx_class_t *k) { return k ? mt8_ent_nome(cx_class_name(k)) : 0; }

static const char *chave(const mt_prop_t *p) { return p->alias ? p->alias : p->nome; }
static int eh_setter(const char *sel, const char *nome) {
    u64 n = strlen(nome);
    return sel[0] == 's' && sel[1] == 'e' && sel[2] == 't' && sel[3] == (char)toupper((unsigned char)nome[0])
        && !strncmp(sel + 4, nome + 1, n - 1) && sel[3 + n] == ':' && !sel[4 + n];
}
/* a propriedade do seletor, procurando na cadeia de classes; *set diz se é o setter */
static const mt_prop_t *prop_sel(cx_class_t *k, const char *sel, int *set, const mt_cls_t **dono) {
    for (; k; k = k->super) {
        const mt_cls_t *e = mt8_ent(k);
        if (!e) continue;
        for (u32 i = 0; i < e->np; i++) {
            const mt_prop_t *p = &e->p[i];
            if (!strcmp(sel, p->getter ? p->getter : p->nome)) { if (set) *set = 0; if (dono) *dono = e; return p; }
            if (!(p->fl & 1) && eh_setter(sel, p->nome)) { if (set) *set = 1; if (dono) *dono = e; return p; }
        }
    }
    return 0;
}
static const mt_prop_t *me(id s, SEL c) { return s ? prop_sel(object_getClass(s), sel_getName(c), 0, 0) : 0; }

/* getters */
static id g_o(id s, SEL c) { const mt_prop_t *p = me(s, c); return p ? mt8_get(s, chave(p)) : nil; }
static BOOL g_B(id s, SEL c) { const mt_prop_t *p = me(s, c); return p ? mt8_b(mt8_get(s, chave(p))) : NO; }
static i64 g_q(id s, SEL c) { const mt_prop_t *p = me(s, c); return p ? mt8_i(mt8_get(s, chave(p))) : 0; }
static u64 g_Q(id s, SEL c) { const mt_prop_t *p = me(s, c); return p ? mt8_u(mt8_get(s, chave(p))) : 0; }
static double g_d(id s, SEL c) { const mt_prop_t *p = me(s, c); return p ? mt8_d(mt8_get(s, chave(p))) : 0; }
static float g_f(id s, SEL c) { return (float)g_d(s, c); }
/* setters */
static void s_o(id s, SEL c, id v) {
    const mt_prop_t *p = me(s, c);
    if (!p) return;
    if (p->kind == 'c') mt8_put_copy(s, chave(p), v);
    else if (p->kind == 'b') {
        void *b = v ? _Block_copy(v) : 0;
        mt8_put(s, chave(p), (id)b);
        if (b) _Block_release(b);
    } else mt8_put(s, chave(p), v);
}
static void put_num(id s, SEL c, id n) { const mt_prop_t *p = me(s, c); if (p) mt8_put(s, chave(p), n); }
static void s_B(id s, SEL c, BOOL v) { put_num(s, c, mt8_num_b(v ? YES : NO)); }
static void s_q(id s, SEL c, i64 v) { put_num(s, c, mt8_num_i(v)); }
static void s_i(id s, SEL c, int v) { put_num(s, c, mt8_num_i(v)); }
static void s_s(id s, SEL c, short v) { put_num(s, c, mt8_num_i(v)); }
static void s_c(id s, SEL c, signed char v) { put_num(s, c, mt8_num_i(v)); }
static void s_Q(id s, SEL c, u64 v) { put_num(s, c, mt8_num_u(v)); }
static void s_I(id s, SEL c, u32 v) { put_num(s, c, mt8_num_u(v)); }
static void s_S(id s, SEL c, unsigned short v) { put_num(s, c, mt8_num_u(v)); }
static void s_C(id s, SEL c, unsigned char v) { put_num(s, c, mt8_num_u(v)); }
static void s_d(id s, SEL c, double v) { put_num(s, c, cx_num_d(v)); }
static void s_f(id s, SEL c, float v) { put_num(s, c, cx_num_d((double)v)); }

static void *imp_prop(const mt_prop_t *p, int set) {
    switch (p->kind) {
    case 'o': case 'c': case 'w': case 'b': return set ? (void *)s_o : (void *)g_o;
    case 'B': return set ? (void *)s_B : (void *)g_B;
    case 'q': return set ? (void *)s_q : (void *)g_q;
    case 'i': return set ? (void *)s_i : (void *)g_q;
    case 's': return set ? (void *)s_s : (void *)g_q;
    case 'h': return set ? (void *)s_c : (void *)g_q;
    case 'Q': return set ? (void *)s_Q : (void *)g_Q;
    case 'I': return set ? (void *)s_I : (void *)g_Q;
    case 'S': return set ? (void *)s_S : (void *)g_Q;
    case 'C': return set ? (void *)s_C : (void *)g_Q;
    case 'd': return set ? (void *)s_d : (void *)g_d;
    case 'f': return set ? (void *)s_f : (void *)g_f;
    }
    return 0;
}

/* ---------------------------------------------------------------- init genérico (rótulos = propriedades) */
static const mt_init_t *init_sel(cx_class_t *k, const char *sel) {
    for (; k; k = k->super) {
        const mt_cls_t *e = mt8_ent(k);
        for (const mt_init_t *i = e ? e->ini : 0; i && i->sel; i++) if (!strcmp(i->sel, sel)) return i;
    }
    return 0;
}
static const mt_prop_t *prop_nome(cx_class_t *k, const char *nome) {
    for (; k; k = k->super) {
        const mt_cls_t *e = mt8_ent(k);
        for (u32 i = 0; e && i < e->np; i++) if (!strcmp(e->p[i].nome, nome)) return &e->p[i];
    }
    return 0;
}
static id init_gen(id s, SEL c, id a0, id a1, id a2, id a3, id a4, id a5, id a6, id a7) {
    id v[8] = {a0, a1, a2, a3, a4, a5, a6, a7};
    s = MSG0(id, s, "init");
    if (!s) return nil;
    const mt_init_t *i = init_sel(object_getClass(s), sel_getName(c));
    for (u32 k = 0; i && k < i->n && k < 8; k++) {
        const mt_prop_t *p = prop_nome(object_getClass(s), i->k[k]);
        if (p && p->kind == 'c') mt8_put_copy(s, chave(p), v[k]);
        else if (p && p->kind == 'b') { void *b = v[k] ? _Block_copy(v[k]) : 0; mt8_put(s, chave(p), (id)b); if (b) _Block_release(b); }
        else mt8_put(s, p ? chave(p) : i->k[k], v[k]);
    }
    return s;
}

/* ---------------------------------------------------------------- classes de dados */
static id padrao(const char *tipo) {
    if (!tipo || !strcmp(tipo, "NSNumber")) return mt8_num_i(0);
    if (!strcmp(tipo, "NSString")) return cx_str("");
    if (!strcmp(tipo, "NSData")) return MSG0(id, mt8_cls("NSData"), "data");
    if (!strcmp(tipo, "NSArray")) return MSG0(id, mt8_cls("NSArray"), "array");
    if (!strcmp(tipo, "NSDictionary")) return MSG0(id, mt8_cls("NSDictionary"), "dictionary");
    if (!strncmp(tipo, "MTR", 3) && mt8_cls(tipo)) { id o = mt8_new(tipo); return o ? objc_autorelease(o) : nil; }
    return nil;
}
/* a cadeia de entradas da raiz para a folha */
static int cadeia(cx_class_t *k, const mt_cls_t **out, int max) {
    int n = 0;
    for (; k && n < max; k = k->super) { const mt_cls_t *e = mt8_ent(k); if (e) out[n++] = e; }
    for (int i = 0; i < n / 2; i++) { const mt_cls_t *t = out[i]; out[i] = out[n - 1 - i]; out[n - 1 - i] = t; }
    return n;
}
static id dados_init(id s, SEL c) {
    (void)c;
    s = mt8_super_init(s);
    if (!s) return nil;
    const mt_cls_t *ch[8];
    int n = cadeia(object_getClass(s), ch, 8);
    for (int j = 0; j < n; j++)
        for (u32 i = 0; i < ch[j]->np; i++) {
            const mt_prop_t *p = &ch[j]->p[i];
            if ((p->fl & 8) || !(p->fl & 2) || !strchr("ocw", p->kind)) continue;
            mt8_put(s, p->nome, padrao(p->tipo));
        }
    return s;
}
static void obj_dealloc(id s, SEL c) {
    (void)c;
    mt_obj_t *m = (mt_obj_t *)s;
    if (m->bag) { objc_release(m->bag); m->bag = nil; }
    mt8_super_dealloc(s);
}
static id obj_copy(id s, SEL c, void *zona) {
    (void)c; (void)zona;
    id o = MSG0(id, MSG0(id, (id)object_getClass(s), "alloc"), "init");
    if (!o) return nil;
    mt_obj_t *m = (mt_obj_t *)o;
    if (m->bag) objc_release(m->bag);
    m->bag = MSG0(id, mt8_bag(s), "mutableCopy");
    return o;
}
static void desc_valor(char *b, size_t cap, id v) {
    const char *t;
    if (!v) t = "(null)";
    else if (MSG(BOOL, v, "isKindOfClass:", mt8_cls("NSData"))) t = cx_cstr(MSG(id, v, "base64EncodedStringWithOptions:", (unsigned long)0));
    else t = cx_cstr(MSG0(id, v, "description"));
    size_t n = strlen(b);
    snprintf(b + n, cap > n ? cap - n : 0, "%s", t ? t : "");
}
static id dados_desc(id s, SEL c) {
    (void)c;
    enum { CAP = 8192 };
    char *b = malloc(CAP);
    if (!b) return nil;
    const mt_cls_t *ch[8];
    int n = cadeia(object_getClass(s), ch, 8);
    snprintf(b, CAP, "<%s: ", cx_class_name(object_getClass(s)));
    for (int j = 0; j < n; j++)
        for (u32 i = 0; i < ch[j]->np; i++) {
            const mt_prop_t *p = &ch[j]->p[i];
            if (p->fl & 8) continue;
            int rep = 0;
            for (int jj = 0; jj <= j && !rep; jj++)
                for (u32 ii = 0; ii < ch[jj]->np && !rep; ii++)
                    if ((jj < j || ii < i) && !(ch[jj]->p[ii].fl & 8) && !strcmp(ch[jj]->p[ii].nome, p->nome)) rep = 1;
            if (rep) continue;
            size_t k = strlen(b);
            snprintf(b + k, CAP - k, "%s:", p->nome);
            desc_valor(b, CAP, mt8_get(s, p->nome));
            k = strlen(b);
            snprintf(b + k, CAP - k, "; ");
        }
    size_t k = strlen(b);
    snprintf(b + k, CAP - k, ">");
    id r = cx_str(b);
    free(b);
    return r;
}
static BOOL seguro(id k, SEL c) { (void)k; (void)c; return YES; }
static void cod_encode(id s, SEL c, id coder) {
    (void)c;
    id bag = mt8_bag(s), ks = MSG0(id, bag, "allKeys");
    u64 n = MSG0(u64, ks, "count");
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, ks, "objectAtIndex:", (unsigned long)i);
        const char *ck = cx_cstr(k);
        if (ck && ck[0] == '_') continue;
        id v = MSG(id, bag, "objectForKey:", k);
        MSG(void, coder, "encodeObject:forKey:", v, k);
    }
}
static id cod_decode(id s, SEL c, id coder) {
    (void)c;
    s = MSG0(id, s, "init");
    if (!s) return nil;
    for (cx_class_t *k = object_getClass(s); k; k = k->super) {
        const mt_cls_t *e = mt8_ent(k);
        for (u32 i = 0; e && i < e->np; i++) {
            if (e->p[i].fl & 8) continue;
            id v = MSG(id, coder, "decodeObjectForKey:", cx_str(e->p[i].nome));
            if (v) mt8_put(s, e->p[i].nome, v);
        }
    }
    return s;
}

/* ---------------------------------------------------------------- valor de dados -> ObjC (respostas de comando) */
static BOOL eh(id o, const char *cls) { return o && MSG(BOOL, o, "isKindOfClass:", mt8_cls(cls)); }
static BOOL tipo_eh(id dv, const void *k) {
    id t = MSG(id, dv, "objectForKey:", (id)MTRTypeKey);
    return t && MSG(BOOL, t, "isEqualToString:", (id)k);
}
id mt8_dv(const char *tipo, id valor) {
    id d = MSG0(id, mt8_cls("NSMutableDictionary"), "dictionary");
    MSG(void, d, "setObject:forKey:", cx_str(tipo), (id)MTRTypeKey);
    if (valor) MSG(void, d, "setObject:forKey:", valor, (id)MTRValueKey);
    return d;
}
static id preenche_struct(id obj, id campos);
/* converte um valor de dados para o tipo ObjC da propriedade (NSNumber, NSString, NSData, NSArray, struct MTR*) */
id mt8_dv_para_objc(id dv, const char *tipo) {
    if (!eh(dv, "NSDictionary")) return nil;
    id v = MSG(id, dv, "objectForKey:", (id)MTRValueKey);
    if (tipo_eh(dv, MTRNullValueType)) return nil;
    if (tipo_eh(dv, MTRStructureValueType)) {
        if (!tipo || strncmp(tipo, "MTR", 3) || !mt8_cls(tipo)) return dv;
        id o = mt8_new(tipo);
        if (!o) return nil;
        preenche_struct(o, v);
        return objc_autorelease(o);
    }
    if (tipo_eh(dv, MTRArrayValueType)) {
        id r = MSG0(id, mt8_cls("NSMutableArray"), "array");
        u64 n = eh(v, "NSArray") ? MSG0(u64, v, "count") : 0;
        for (u64 i = 0; i < n; i++) {
            id el = MSG(id, v, "objectAtIndex:", (unsigned long)i);
            id d = eh(el, "NSDictionary") ? MSG(id, el, "objectForKey:", (id)MTRDataKey) : nil;
            id x = mt8_dv_para_objc(d, 0);
            if (x) MSG(void, r, "addObject:", x);
        }
        return r;
    }
    return v;   /* inteiros, booleanos, ponto flutuante: NSNumber; UTF8String: NSString; OctetString: NSData */
}
/* os campos de um Structure vêm como [{contextTag, data}]; a tag N é o N-ésimo campo declarado no header */
static id preenche_struct(id obj, id campos) {
    const mt_cls_t *ch[8];
    int n = cadeia(object_getClass(obj), ch, 8);
    u64 nc = eh(campos, "NSArray") ? MSG0(u64, campos, "count") : 0;
    for (u64 i = 0; i < nc; i++) {
        id f = MSG(id, campos, "objectAtIndex:", (unsigned long)i);
        if (!eh(f, "NSDictionary")) continue;
        u64 tag = mt8_u(MSG(id, f, "objectForKey:", (id)MTRContextTagKey));
        id d = MSG(id, f, "objectForKey:", (id)MTRDataKey);
        u64 k = 0;
        for (int j = 0; j < n; j++)
            for (u32 q = 0; q < ch[j]->np; q++) {
                const mt_prop_t *p = &ch[j]->p[q];
                if ((p->fl & 8) || !strcmp(p->nome, "timedInvokeTimeoutMs") || !strcmp(p->nome, "serverSideProcessingTimeout")) continue;
                if (k++ == tag) { mt8_put(obj, p->nome, mt8_dv_para_objc(d, p->tipo)); j = n; break; }
            }
    }
    return obj;
}
static id resp_init(id s, SEL c, id resposta, id *erro) {
    (void)c;
    s = MSG0(id, s, "init");
    if (!s) return nil;
    id e = eh(resposta, "NSDictionary") ? MSG(id, resposta, "objectForKey:", (id)MTRErrorKey) : nil;
    if (e) { mt8_set_err(erro, e); objc_release(s); return nil; }
    id d = eh(resposta, "NSDictionary") ? MSG(id, resposta, "objectForKey:", (id)MTRDataKey) : nil;
    id caminho = eh(resposta, "NSDictionary") ? MSG(id, resposta, "objectForKey:", (id)MTRCommandPathKey) : nil;
    if (!caminho || !eh(d, "NSDictionary") || !tipo_eh(d, MTRStructureValueType)) {
        mt8_set_err(erro, mt8_erro(MT_E_ESQUEMA, "O valor de resposta não é um Structure de comando."));
        objc_release(s);
        return nil;
    }
    preenche_struct(s, MSG(id, d, "objectForKey:", (id)MTRValueKey));
    return s;
}

/* ---------------------------------------------------------------- nomes e ids */
static int cmp_id(u32 a1, u32 b1, u32 a2, u32 b2) { return a1 != a2 ? (a1 < a2 ? -1 : 1) : b1 != b2 ? (b1 < b2 ? -1 : 1) : 0; }
static size_t lb_id(const mt_id_t *t, size_t n, u32 cid, u32 ident) {
    size_t lo = 0, hi = n;
    while (lo < hi) { size_t m = (lo + hi) / 2; if (cmp_id(t[m].cid, t[m].id, cid, ident) < 0) lo = m + 1; else hi = m; }
    return lo;
}
const char *mt8_cluster_nome(u32 cid) {
    for (size_t i = 0; i < sizeof MT_CLUSTERS / sizeof MT_CLUSTERS[0]; i++)
        if (MT_CLUSTERS[i].cid == cid) return MT_CLUSTERS[i].real;
    return 0;
}
static id desconhecido(const char *o_que, u32 v) {
    char b[64];
    snprintf(b, sizeof b, "<Unknown %sID %u>", o_que, v);
    return cx_str(b);
}
id MTRClusterNameForID(u32 cid) {
    const char *n = mt8_cluster_nome(cid);
    return n ? cx_str(n) : desconhecido("cluster", cid);
}
static id nome_em(const mt_id_t *t, size_t n, u32 cid, u32 ident, const char *o_que) {
    if (!mt8_cluster_nome(cid)) return desconhecido("cluster", cid);
    for (size_t i = lb_id(t, n, cid, ident); i < n && t[i].cid == cid && t[i].id == ident; i++)
        if (t[i].real && !t[i].fl) return cx_str(t[i].real);
    return desconhecido(o_que, ident);
}
id MTRAttributeNameForID(u32 cid, u32 aid) { return nome_em(MT_ATTRS, sizeof MT_ATTRS / sizeof MT_ATTRS[0], cid, aid, "attribute"); }
id MTREventNameForID(u32 cid, u32 eid) { return nome_em(MT_EVENTS, sizeof MT_EVENTS / sizeof MT_EVENTS[0], cid, eid, "event"); }
static id nome_cmd(u32 cid, u32 cmd, int resposta) {
    if (!mt8_cluster_nome(cid)) return desconhecido("cluster", cid);
    for (size_t i = 0; i < sizeof MT_CMDS / sizeof MT_CMDS[0]; i++)
        if (MT_CMDS[i].cid == cid && MT_CMDS[i].id == cmd && (resposta ? MT_CMDS[i].resp : MT_CMDS[i].req)) return cx_str(MT_CMDS[i].nome);
    return desconhecido("command", cmd);
}
id MTRRequestCommandNameForID(u32 cid, u32 cmd) { return nome_cmd(cid, cmd, 0); }
id MTRResponseCommandNameForID(u32 cid, u32 cmd) { return nome_cmd(cid, cmd, 1); }

/* id de um atributo/comando pelo nome do seletor (sem diferença de caixa) */
int mt8_attr_id(u32 cid, const char *nome, u64 n, u32 *out) {
    size_t tn = sizeof MT_ATTRS / sizeof MT_ATTRS[0];
    for (size_t i = lb_id(MT_ATTRS, tn, cid, 0); i < tn && MT_ATTRS[i].cid == cid; i++)
        if (strlen(MT_ATTRS[i].nome) == n && !strncasecmp(MT_ATTRS[i].nome, nome, n)) { *out = MT_ATTRS[i].id; return 1; }
    for (size_t i = 0; i < sizeof MT_GLOBAL_ATTRS / sizeof MT_GLOBAL_ATTRS[0]; i++)
        if (strlen(MT_GLOBAL_ATTRS[i].nome) == n && !strncasecmp(MT_GLOBAL_ATTRS[i].nome, nome, n)) { *out = MT_GLOBAL_ATTRS[i].id; return 1; }
    return 0;
}
int mt8_cmd_id(u32 cid, const char *nome, u64 n, u32 *out) {
    for (size_t i = 0; i < sizeof MT_CMDS / sizeof MT_CMDS[0]; i++)
        if (MT_CMDS[i].cid == cid && strlen(MT_CMDS[i].nome) == n && !strncasecmp(MT_CMDS[i].nome, nome, n)) { *out = MT_CMDS[i].id; return 1; }
    return 0;
}

/* ---------------------------------------------------------------- clusters */
/* MTRBaseCluster*: readAttributeFooWithCompletion:, subscribeAttributeFoo..., writeAttributeFoo..., comandos.
 * MTRCluster*: readAttributeFooWithParams: (síncrono), writeAttributeFooWithValue:expectedValueInterval:[params:],
 * comandos com expectedValues:expectedValueInterval:completion:. */
static const char *const SUF[] = {"WithCompletionHandler:", "WithCompletion:", "WithParams:", "WithClusterStateCache:",
                                  "WithAttributeCache:", "WithValue:", "WithMinInterval:", "WithExpectedValues:", 0};
static long corte(const char *s) {
    long best = -1;
    for (int i = 0; SUF[i]; i++) {
        const char *p = strstr(s, SUF[i]);
        if (p && p > s && (best < 0 || p - s < best)) best = p - s;
    }
    return best;
}
static u32 cid_de(cx_class_t *k) {
    for (; k; k = k->super) { const mt_cls_t *e = mt8_ent(k); if (e && e->cid != 0xFFFFFFFFu) return e->cid; }
    return 0xFFFFFFFFu;
}
static int fam_de(cx_class_t *k) {
    for (; k; k = k->super) { const mt_cls_t *e = mt8_ent(k); if (e && (e->fam == 3 || e->fam == 4)) return e->fam; }
    return 0;
}
static int com_resposta(cx_class_t *k, const char *sel) {
    for (; k; k = k->super) {
        const mt_cls_t *e = mt8_ent(k);
        for (const char *const *r = e ? e->resp : 0; r && *r; r++) if (!strcmp(*r, sel)) return 1;
    }
    return 0;
}
static int ndois(const char *s) { int n = 0; for (; *s; s++) n += *s == ':'; return n; }
/* 'r' leitura, 's' assinatura, 'w' escrita, 'c' comando, 'C' leitura do cache (método de classe), 0 = não é do cluster */
static char forma(cx_class_t *k, const char *sel, int classe, u32 *ident) {
    u32 cid = cid_de(k);
    if (cid == 0xFFFFFFFFu) return 0;
    static const char *const pre[] = {"readAttribute", "subscribeAttribute", "writeAttribute"};
    for (int i = 0; i < 3; i++) {
        u64 n = strlen(pre[i]);
        if (strncmp(sel, pre[i], n)) continue;
        long c = corte(sel + n);
        if (c <= 0 || !mt8_attr_id(cid, sel + n, (u64)c, ident)) return 0;
        if (classe) return i == 0 && (strstr(sel, "WithClusterStateCache:") || strstr(sel, "WithAttributeCache:")) ? 'C' : 0;
        if (strstr(sel, "WithClusterStateCache:") || strstr(sel, "WithAttributeCache:")) return 0;
        return "rsw"[i];
    }
    if (classe) return 0;
    long c = corte(sel);
    u64 n = c > 0 ? (u64)c : strlen(sel) - (sel[strlen(sel) - 1] == ':');
    return mt8_cmd_id(cid, sel, n, ident) ? 'c' : 0;
}
static id erro_estado(void) {
    mt8_log(1, "Matter: operação com dispositivo recusada, o controlador não está rodando.");
    return mt8_erro(MT_E_ESTADO, "O controlador Matter deste dispositivo não está rodando (o mOS não tem a pilha Matter).");
}
/* IMP de todos os métodos assíncronos de cluster: o bloco é o último argumento */
static void cl_async(id s, SEL c, void *a0, void *a1, void *a2, void *a3, void *a4, void *a5) {
    void *a[6] = {a0, a1, a2, a3, a4, a5};
    const char *sel = sel_getName(c);
    int n = ndois(sel);
    if (n < 1 || n > 6) return;
    void *blk = a[n - 1];
    u32 ident;
    char f = forma(object_getClass(s), sel, 0, &ident);
    int ar = f == 'w' ? 1 : (f == 'r' || f == 's') ? 2 : com_resposta(object_getClass(s), sel) ? 2 : 1;
    mt8_async(mt8_get(s, "_fila"), blk, ar, ar == 2 ? nil : erro_estado(), ar == 2 ? erro_estado() : nil);
}
/* +readAttributeFooWithClusterStateCache:endpoint:queue:completion: — o cache sem assinatura não tem o atributo */
static void cl_cache(id k, SEL c, id cache, id endpoint, id fila, void *blk) {
    (void)k; (void)c; (void)cache; (void)endpoint;
    mt8_async(fila, blk, 2, nil, erro_estado());
}
/* MTRCluster*: a leitura sai do cache do MTRDevice; a escrita vai para ele */
static id cl_ler(id s, SEL c, id params) {
    u32 aid;
    if (forma(object_getClass(s), sel_getName(c), 0, &aid) != 'r') return nil;
    id dev = mt8_get(s, "device");
    return dev ? MSG(id, dev, "readAttributeWithEndpointID:clusterID:attributeID:params:", mt8_get(s, "endpointID"),
                     mt8_num_u(cid_de(object_getClass(s))), mt8_num_u(aid), params) : nil;
}
static void cl_escrever(id s, SEL c, id valor, id intervalo, id params) {
    u32 aid;
    const char *sel = sel_getName(c);
    if (forma(object_getClass(s), sel, 0, &aid) != 'w') return;
    id dev = mt8_get(s, "device");
    id timeout = ndois(sel) == 3 && params ? MSG0(id, params, "timedWriteTimeout") : nil;
    if (dev)
        MSG(void, dev, "writeAttributeWithEndpointID:clusterID:attributeID:value:expectedValueInterval:timedWriteTimeout:",
            mt8_get(s, "endpointID"), mt8_num_u(cid_de(object_getClass(s))), mt8_num_u(aid), valor, intervalo, timeout);
}

static id cl_init(id s, SEL c, id dev, id endpoint, id fila) {
    (void)c;
    s = mt8_super_init(s);
    if (!s) return nil;
    if (!dev || !endpoint || !fila) { objc_release(s); return nil; }
    mt8_put(s, "device", dev);
    mt8_put_copy(s, "endpointID", endpoint);
    mt8_put(s, "_fila", fila);
    return s;
}
static id cl_init_u16(id s, SEL c, id dev, unsigned short endpoint, id fila) { return cl_init(s, c, dev, mt8_num_u(endpoint), fila); }

/* ---------------------------------------------------------------- resolução dinâmica */
static BOOL resolve_inst(id cls, SEL c, SEL sel) {
    (void)c;
    cx_class_t *k = (cx_class_t *)cls;
    const char *s = sel_getName(sel);
    const mt_cls_t *dono = 0;
    int set = 0;
    const mt_prop_t *p = prop_sel(k, s, &set, &dono);
    if (p) { void *imp = imp_prop(p, set); if (imp) { cx_add_method(dono->c, s, imp); return YES; } }
    const mt_init_t *ini = init_sel(k, s);
    if (ini) { cx_add_method(k, s, (void *)init_gen); return YES; }
    int fam = fam_de(k);
    if (fam) {
        u32 ident;
        char f = forma(k, s, 0, &ident);
        if (!f) return NO;
        if (fam == 4 && f == 'r') cx_add_method(k, s, (void *)cl_ler);
        else if (fam == 4 && f == 'w') cx_add_method(k, s, (void *)cl_escrever);
        else cx_add_method(k, s, (void *)cl_async);
        return YES;
    }
    return NO;
}
static BOOL resolve_classe(id cls, SEL c, SEL sel) {
    (void)c;
    cx_class_t *k = (cx_class_t *)cls;
    u32 ident;
    if (fam_de(k) == 3 && forma(k, sel_getName(sel), 1, &ident) == 'C') { cx_add_cmethod(k, sel_getName(sel), (void *)cl_cache); return YES; }
    return NO;
}

/* ---------------------------------------------------------------- funções C */
/* MTRSetLogCallback: o framework entrega ao bloco as mensagens de log até o nível pedido (MTRLogTypeError = 1,
 * Progress = 2, Detail = 3). As do mOS são as das operações recusadas por falta da pilha Matter (mt8_log). */
static void *mt_log_cb;
static long mt_log_nivel;
void MTRSetLogCallback(long nivel, void *cb) {
    void *novo = cb ? _Block_copy(cb) : 0, *velho = mt_log_cb;
    mt_log_cb = novo;
    mt_log_nivel = nivel;
    if (velho) _Block_release(velho);
}
void mt8_log(long tipo, const char *texto) {
    void *cb = mt_log_cb;
    if (!cb || tipo > mt_log_nivel) return;
    ((void (*)(void *, long, id, id))MT_BLK_FN(cb))(cb, tipo, cx_str("mOS"), cx_str(texto));
}
static id mrp_ocioso, mrp_ativo, mrp_limiar, mrp_extra;
void MTRSetMessageReliabilityParameters(id ocioso, id ativo, id limiar, id adicional) {
    /* os valores do MRP (Message Reliability Protocol) ficam para as sessões futuras; nil volta ao padrão */
    id *v[4] = {&mrp_ocioso, &mrp_ativo, &mrp_limiar, &mrp_extra};
    id n[4] = {ocioso, ativo, limiar, adicional};
    for (int i = 0; i < 4; i++) { if (n[i]) objc_retain(n[i]); if (*v[i]) objc_release(*v[i]); *v[i] = n[i]; }
}
id MTRDeviceControllerStorageClasses(void) {
    static const char *const nomes[] = {"NSNumber", "NSData", "NSArray", "NSDictionary", "NSString", "MTRAttributePath", 0};
    id s = MSG0(id, mt8_cls("NSMutableSet"), "set");
    for (int i = 0; nomes[i]; i++) { id k = mt8_cls(nomes[i]); if (k) MSG(void, s, "addObject:", k); }
    return MSG0(id, s, "copy");
}

/* ---------------------------------------------------------------- registro */
void cx_matter_onda8_classes_init(void);
void cx_matter_onda8_init(void) {
    cx_class_t *ob = cx_class_named("NSObject");
    size_t n = sizeof MT_TAB / sizeof MT_TAB[0];
    /* as superclasses antes das subclasses: repete até todas estarem definidas */
    static unsigned char feito[sizeof MT_TAB / sizeof MT_TAB[0]];
    size_t faltam = n;
    for (int volta = 0; faltam && volta < 8; volta++)
        for (size_t i = 0; i < n; i++) {
            if (feito[i]) continue;
            const mt_cls_t *e = &MT_TAB[i];
            cx_class_t *sup;
            if (!strcmp(e->sup, "NSObject")) sup = ob;
            else { const mt_cls_t *se = mt8_ent_nome(e->sup); if (!se || !feito[se - MT_TAB]) continue; sup = se->c; }
            cx_define_class(e->c, e->m, e->nome, sup, sup == ob ? 8 : 0);
            feito[i] = 1;
            faltam--;
            if (sup == ob) {
                cx_add_cmethod(e->c, "resolveInstanceMethod:", (void *)resolve_inst);
                cx_add_cmethod(e->c, "resolveClassMethod:", (void *)resolve_classe);
                cx_add_method(e->c, "dealloc", (void *)obj_dealloc);
            }
            if (e->fam == 1 || e->fam == 2) {
                if (sup == ob) {
                    cx_add_method(e->c, "init", (void *)dados_init);
                    cx_add_method(e->c, "copyWithZone:", (void *)obj_copy);
                    cx_add_method(e->c, "description", (void *)dados_desc);
                }
                if (e->fam == 2) cx_add_method(e->c, "initWithResponseValue:error:", (void *)resp_init);
            }
            if (e->fl & 2) cx_add_method(e->c, "copyWithZone:", (void *)obj_copy);
            if (e->fl & 1) {
                cx_add_cmethod(e->c, "supportsSecureCoding", (void *)seguro);
                cx_add_method(e->c, "encodeWithCoder:", (void *)cod_encode);
                cx_add_method(e->c, "initWithCoder:", (void *)cod_decode);
            }
        }
    cx_class_t *cl = cx_class_named("MTRCluster");
    if (cl) {
        cx_add_method(cl, "initWithDevice:endpointID:queue:", (void *)cl_init);
        cx_add_method(cl, "initWithDevice:endpoint:queue:", (void *)cl_init_u16);
    }
    cx_matter_onda8_classes_init();
}
