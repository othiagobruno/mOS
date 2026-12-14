/*
 * mOS libSystem — Security, onda 5: transforms próprios (SecCustomTransform.h).
 *
 * SecTransformRegister guarda o nome e a função de criação; SecTransformCreate cria um SecTransformRef do tipo
 * T_CUSTOM de sectransform.c, chama a função do app e roda o bloco de instância, que instala as ações com
 * SecTransformSet{Attribute,Data,Transform}Action. O objeto é o mesmo dos transforms do sistema: entra em grupo
 * (SecTransformConnectTransforms), recebe SecTransformSetAttribute e roda com SecTransformExecute/ExecuteAsync.
 *
 * Execução (síncrona, como o resto de sectransform.c): os valores ligados chegam, roda CanExecute (o padrão confere
 * os atributos obrigatórios), StartingExecution, entrega os atributos adiados, passa o INPUT ao ProcessData e depois
 * NULL (fim do fluxo). O que o bloco devolve, e o que ele grava em OUTPUT com SecTransformCustomSetAttribute, é a
 * saída; SecTransformNoData() não produz nada. Várias saídas CFData viram uma só, concatenada. Pushback guarda um
 * valor que volta ao atributo quando outro atributo muda. Metadados por atributo: obrigatório, adiado, fluxo,
 * ciclo, externalizar, saída obrigatória; HasInbound/HasOutbound vêm das ligações do grupo.
 *
 * Depende dos ganchos T_CUSTOM em sectransform.c (cx_sectr_new_custom, cx_sectr_attrs_of, cx_sectr_has_inbound e as
 * chamadas para cx_sectr_custom_*). Enquanto eles não estão lá, o arquivo não compila nada (MOS_SECTR_GANCHOS).
 */
#ifdef MOS_SECTR_GANCHOS
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
u64 CFGetTypeID(id o);
u64 CFErrorGetTypeID(void);
u64 CFDictionaryGetTypeID(void);
u64 CFDataGetTypeID(void);
u8 CFEqual(id a, id b);
id CFErrorCreate(void *alloc, id domain, long code, id info);
void _Block_release(const void *b);
int OSSpinLockTry(volatile i32 *l);
void OSSpinLockUnlock(volatile i32 *l);
extern void *kCFBooleanTrue, *kCFBooleanFalse;
extern const void *kSecTransformInputAttributeName, *kSecTransformOutputAttributeName, *kSecTransformTransformName,
    *kSecTransformErrorDomain, *kSecTransformActionCanExecute, *kSecTransformActionStartingExecution,
    *kSecTransformActionFinalize, *kSecTransformActionExternalizeExtraData, *kSecTransformActionProcessData,
    *kSecTransformActionInternalizeExtraData, *kSecTransformActionAttributeNotification,
    *kSecTransformActionAttributeValidation;

/* sectransform.c */
id cx_sectr_new_custom(void *c);
id cx_sectr_attrs_of(id o);
int cx_sectr_has_inbound(id o, id attr);

#define K_(v) ((id)(v))
enum { kSecTransformErrorInvalidOperation = 2, kSecTransformErrorNotInitializedCorrectly = 3, kSecTransformErrorInvalidType = 8,
       kSecTransformErrorNameAlreadyRegistered = 11, kSecTransformErrorUnsupportedAttribute = 12,
       kSecTransformErrorMissingParameter = 14, kSecTransformInvalidArgument = 21 };
enum { M_VALUE, M_NAME, M_REF, M_REQUIRED, M_REQ_OUTBOUND, M_DEFERRED, M_STREAM, M_CANCYCLE, M_EXTERNALIZE,
       M_HAS_OUTBOUND, M_HAS_INBOUND };   /* SecTransformMetaAttributeType */

static id cls(const char *n) { return (id)cx_class_named(n); }
static id mkerr(long code, const char *msg) {
    id info = msg ? MSG(id, cls("NSDictionary"), "dictionaryWithObject:forKey:", cx_str(msg), cx_str("NSLocalizedDescription")) : 0;
    return CFErrorCreate(0, K_(kSecTransformErrorDomain), code, info);
}
static int is_err(id v) { return v && CFGetTypeID(v) == CFErrorGetTypeID(); }
static int eqk(id a, const void *k) { return a && CFEqual(a, K_(k)); }

/* blocos: invoke no deslocamento 16 (ABI de blocos da Apple, x86_64 e arm64) */
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
static id call0(void *b) { return ((id (*)(void *))((blk_t *)b)->invoke)(b); }
static id call1(void *b, id x) { return ((id (*)(void *, id))((blk_t *)b)->invoke)(b, x); }
static id call2(void *b, id a, id v) { return ((id (*)(void *, id, id))((blk_t *)b)->invoke)(b, a, v); }
static void set_blk(void **slot, void *b) {
    void *old = *slot;
    *slot = b ? _Block_copy(b) : 0;
    if (old) _Block_release(old);
}

/* ================================================================ estado de um transform próprio */
typedef struct meta {
    id name;
    u8 req, req_out, deferred, stream, cycle, ext, has_out;
    void *notify, *validate;
    id push; u64 push_gen; int pushed;
    struct meta *next;
} meta_t;
#define CUST_MAGIC 0x43535452u
typedef struct {
    u32 magic;
    id obj, type;                    /* o SecTransformRef (sem +1: ele é o dono deste estado) e o nome registrado */
    void *instance;
    void *process, *gen_notify, *gen_validate;
    void *can_exec, *starting, *finalize, *externalize, *internalize;
    meta_t *metas;
    int executing;
    id outputs;                      /* durante a execução */
    id last;                         /* último resultado (+1), devolvido sem +1 a sectransform.c */
    u64 gen;
} cust_t;

static cust_t *cust_of(const void *ref) { cust_t *c = (cust_t *)ref; return c && c->magic == CUST_MAGIC ? c : 0; }
static id attrs(cust_t *c) { return cx_sectr_attrs_of(c->obj); }
static meta_t *meta(cust_t *c, id name, int create) {
    if (!name) return 0;
    for (meta_t *m = c->metas; m; m = m->next) if (CFEqual(m->name, name)) return m;
    if (!create) return 0;
    meta_t *m = calloc(1, sizeof *m);
    if (!m) return 0;
    m->name = objc_retain(MSG0(id, name, "copy"));
    m->ext = 1;
    if (eqk(name, kSecTransformInputAttributeName)) { m->req = 1; m->deferred = 1; m->stream = 1; }
    if (eqk(name, kSecTransformOutputAttributeName)) { m->req_out = 1; m->stream = 1; }
    m->next = c->metas;
    c->metas = m;
    return m;
}
static void store(cust_t *c, id name, id v) {
    if (v) MSG(void, attrs(c), "setObject:forKey:", v, name);
    else MSG(void, attrs(c), "removeObjectForKey:", name);
}
static id g_nodata;
static id nodata(void) {
    if (!g_nodata) g_nodata = MSG0(id, cls("NSObject"), "new");
    return g_nodata;
}
static void emit(cust_t *c, id v) {
    if (!v || v == nodata()) return;
    if (c->executing && c->outputs) MSG(void, c->outputs, "addObject:", v);
    else store(c, K_(kSecTransformOutputAttributeName), v);
}

static int deliver(cust_t *c, meta_t *m, id value, id *err, int depth);
/* um valor devolvido por pushback volta quando outro atributo mudou depois dele */
static int run_pushbacks(cust_t *c, id *err, int depth) {
    if (depth > 32) return 1;
    for (meta_t *m = c->metas; m; m = m->next) {
        if (!m->pushed || m->push_gen == c->gen || eqk(m->name, kSecTransformInputAttributeName)) continue;
        id v = m->push;
        m->pushed = 0;
        m->push = 0;
        int ok = deliver(c, m, v, err, depth + 1);
        if (v) objc_release(v);
        if (!ok) return 0;
    }
    return 1;
}
/* INPUT: passa pelo ProcessData (ou pela notificação do atributo INPUT); sem ação, copia para OUTPUT */
static int feed(cust_t *c, id value, id *err) {
    meta_t *in = meta(c, K_(kSecTransformInputAttributeName), 1);
    for (int round = 0; round < 64; round++) {
        id r;
        if (in && in->notify) r = call2(in->notify, in->name, value);
        else if (c->process) r = call1(c->process, value);
        else r = value;
        if (is_err(r)) { if (err) *err = r; return 0; }
        emit(c, r);
        if (!in || !in->pushed || in->push_gen == c->gen) return 1;
        value = in->push;                                   /* o pushback do INPUT volta depois que algo mudou */
        in->pushed = 0;
        in->push = 0;
        if (value) MSG0(id, value, "autorelease");
    }
    return 1;
}
static int deliver(cust_t *c, meta_t *m, id value, id *err, int depth) {
    if (eqk(m->name, kSecTransformInputAttributeName)) return feed(c, value, err);
    void *nb = m->notify ? m->notify : c->gen_notify;
    if (nb) {
        id r = call2(nb, m->name, value);
        if (is_err(r)) { if (err) *err = r; return 0; }
        value = r;
    }
    if (eqk(m->name, kSecTransformOutputAttributeName)) emit(c, value);
    else store(c, m->name, value);
    c->gen++;
    return run_pushbacks(c, err, depth);
}
static int validate(cust_t *c, meta_t *m, id value, id *err) {
    void *vb = m->validate ? m->validate : c->gen_validate;
    if (!vb) return 1;
    id r = call2(vb, m->name, value);
    if (is_err(r)) { if (err) *err = r; return 0; }
    return 1;
}

/* ================================================================ ganchos chamados por sectransform.c */
u8 cx_sectr_custom_set(void *cp, id key, id value, id *err) {
    cust_t *c = cust_of(cp);
    if (!c || !key) { if (err) *err = mkerr(kSecTransformInvalidArgument, "Invalid transform or attribute"); return 0; }
    if (eqk(key, kSecTransformTransformName)) { store(c, key, value); return 1; }
    meta_t *m = meta(c, key, 1);
    if (!m) return 0;
    if (!validate(c, m, value, err)) return 0;
    if (m->deferred && !c->executing) { store(c, m->name, value); return 1; }   /* entregue no Execute */
    return deliver(c, m, value, err, 0) ? 1 : 0;
}
void cx_sectr_custom_outbound(void *cp, id attr) {
    cust_t *c = cust_of(cp);
    meta_t *m = c ? meta(c, attr, 1) : 0;
    if (m) m->has_out = 1;
}
static id finish(cust_t *c, id out) {
    c->executing = 0;
    if (c->outputs) { objc_release(c->outputs); c->outputs = 0; }
    if (c->last) objc_release(c->last);
    c->last = out ? objc_retain(out) : 0;
    return c->last;
}
id cx_sectr_custom_run(void *cp, id run, id *err) {
    cust_t *c = cust_of(cp);
    if (!c) { if (err) *err = mkerr(kSecTransformInvalidArgument, "Not a custom transform"); return 0; }
    if (c->executing) { if (err) *err = mkerr(kSecTransformErrorInvalidOperation, "Transform is already executing"); return 0; }
    c->executing = 1;
    c->outputs = objc_retain(MSG0(id, cls("NSMutableArray"), "array"));
    id input = 0;
    /* valores das ligações: o INPUT fica para o fim, os outros entram como um SetAttribute */
    id keys = run ? MSG0(id, run, "allKeys") : 0;
    for (u64 i = 0, n = keys ? MSG0(u64, keys, "count") : 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i), v = MSG(id, run, "objectForKey:", k);
        if (eqk(k, kSecTransformInputAttributeName)) { input = v; continue; }
        meta_t *m = meta(c, k, 1);
        if (!m || !validate(c, m, v, err) || !deliver(c, m, v, err, 0)) return finish(c, 0);
    }
    if (!input) input = MSG(id, attrs(c), "objectForKey:", K_(kSecTransformInputAttributeName));
    /* pode rodar? */
    if (c->can_exec) {
        id r = call0(c->can_exec);
        if (is_err(r)) { if (err) *err = r; return finish(c, 0); }
    } else {
        for (meta_t *m = c->metas; m; m = m->next) {
            if (!m->req) continue;
            int has = eqk(m->name, kSecTransformInputAttributeName) ? input != 0 :
                      MSG(id, attrs(c), "objectForKey:", m->name) != 0 || cx_sectr_has_inbound(c->obj, m->name);
            if (!has) {
                char b[200];
                snprintf(b, sizeof b, "The required attribute %s has no value", cx_cstr(m->name));
                if (err) *err = mkerr(kSecTransformErrorMissingParameter, b);
                return finish(c, 0);
            }
        }
    }
    if (c->starting) {
        id r = call0(c->starting);
        if (is_err(r)) { if (err) *err = r; return finish(c, 0); }
    }
    /* atributos adiados (fora o INPUT) recebem a notificação agora */
    for (meta_t *m = c->metas; m; m = m->next) {
        if (!m->deferred || eqk(m->name, kSecTransformInputAttributeName)) continue;
        id v = MSG(id, attrs(c), "objectForKey:", m->name);
        if (v && !deliver(c, m, v, err, 0)) return finish(c, 0);
    }
    if (input && !feed(c, input, err)) return finish(c, 0);
    meta_t *in = meta(c, K_(kSecTransformInputAttributeName), 0);
    if (in && in->pushed) {                                  /* o que ficou de pushback entra antes do fim do fluxo */
        id v = in->push;
        in->pushed = 0;
        in->push = 0;
        int ok = feed(c, v, err);
        if (v) objc_release(v);
        if (!ok) return finish(c, 0);
    }
    if (!feed(c, 0, err)) return finish(c, 0);               /* NULL: fim do fluxo */
    /* resultado: uma saída como veio; várias CFData concatenadas; outras misturas num CFArray */
    u64 n = MSG0(u64, c->outputs, "count");
    id out;
    if (n == 0) out = MSG0(id, cls("NSData"), "data");
    else if (n == 1) out = MSG(id, c->outputs, "objectAtIndex:", (u64)0);
    else {
        int all = 1;
        for (u64 i = 0; i < n && all; i++) {
            id o = MSG(id, c->outputs, "objectAtIndex:", i);
            all = CFGetTypeID(o) == CFDataGetTypeID();
        }
        if (all) {
            out = MSG0(id, cls("NSMutableData"), "data");
            for (u64 i = 0; i < n; i++) {
                id o = MSG(id, c->outputs, "objectAtIndex:", i);
                MSG(void, out, "appendData:", o);
            }
        } else out = MSG0(id, c->outputs, "copy");
    }
    store(c, K_(kSecTransformOutputAttributeName), out);
    return finish(c, out);
}
void cx_sectr_custom_free(void *cp) {
    cust_t *c = cust_of(cp);
    if (!c) return;
    if (c->finalize) call0(c->finalize);
    void **blks[] = {&c->instance, &c->process, &c->gen_notify, &c->gen_validate, &c->can_exec, &c->starting,
                     &c->finalize, &c->externalize, &c->internalize};
    for (unsigned i = 0; i < sizeof blks / sizeof *blks; i++) set_blk(blks[i], 0);
    for (meta_t *m = c->metas, *nx; m; m = nx) {
        nx = m->next;
        set_blk(&m->notify, 0);
        set_blk(&m->validate, 0);
        if (m->push) objc_release(m->push);
        objc_release(m->name);
        free(m);
    }
    if (c->last) objc_release(c->last);
    if (c->outputs) objc_release(c->outputs);
    if (c->type) objc_release(c->type);
    c->magic = 0;
    free(c);
}
/* externalizar: TYPE é o nome registrado, saem só os atributos com Externalize, e EXTRA é o que o bloco
 * ExternalizeExtraData devolve */
void cx_sectr_custom_ext(void *cp, id d, id a) {
    cust_t *c = cust_of(cp);
    if (!c) return;
    MSG(void, d, "setObject:forKey:", c->type, cx_str("TYPE"));
    for (meta_t *m = c->metas; m; m = m->next) if (!m->ext) MSG(void, a, "removeObjectForKey:", m->name);
    if (c->externalize) {
        id r = call0(c->externalize);
        if (r && !is_err(r) && CFGetTypeID(r) == CFDictionaryGetTypeID()) MSG(void, d, "setObject:forKey:", r, cx_str("EXTRA"));
    }
}
static id create(id name, id *error, cust_t **out);
id cx_sectr_custom_from_ext(id type, id a, id d, id *err) {
    cust_t *c = 0;
    id o = create(type, err, &c);
    if (!o) return 0;
    id keys = a ? MSG0(id, a, "allKeys") : 0;
    for (u64 i = 0, n = keys ? MSG0(u64, keys, "count") : 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i), v = MSG(id, a, "objectForKey:", k);
        if (eqk(k, kSecTransformTransformName)) { store(c, k, v); continue; }
        if (!cx_sectr_custom_set(c, k, v, err)) { objc_release(o); return 0; }
    }
    id extra = MSG(id, d, "objectForKey:", cx_str("EXTRA"));
    if (c->internalize && extra) {
        id r = call1(c->internalize, extra);
        if (is_err(r)) { if (err) *err = r; objc_release(o); return 0; }
    }
    return o;
}

/* ================================================================ registro e criação */
#define MAX_REG 128
static struct { id name; void *fp; } g_reg[MAX_REG];
static int g_nreg;
static volatile i32 g_reg_lock;
static unsigned g_seq;
typedef void *(*create_fp)(id name, id transform, const void *ref);

u8 SecTransformRegister(id name, create_fp fp, id *error) {
    if (error) *error = 0;
    if (!name || !cx_is_str(name) || !fp) { if (error) *error = mkerr(kSecTransformInvalidArgument, "A name and a create function are required"); return 0; }
    while (!OSSpinLockTry(&g_reg_lock)) {}
    for (int i = 0; i < g_nreg; i++) {
        if (CFEqual(g_reg[i].name, name)) {
            OSSpinLockUnlock(&g_reg_lock);
            if (error) *error = mkerr(kSecTransformErrorNameAlreadyRegistered, "A transform with this name is already registered");
            return 0;
        }
    }
    if (g_nreg >= MAX_REG) { OSSpinLockUnlock(&g_reg_lock); if (error) *error = mkerr(kSecTransformErrorInvalidOperation, "Too many custom transforms"); return 0; }
    g_reg[g_nreg].name = objc_retain(MSG0(id, name, "copy"));
    g_reg[g_nreg].fp = (void *)fp;
    g_nreg++;
    OSSpinLockUnlock(&g_reg_lock);
    return 1;
}
static id create(id name, id *error, cust_t **out) {
    if (error) *error = 0;
    create_fp fp = 0;
    while (!OSSpinLockTry(&g_reg_lock)) {}
    for (int i = 0; name && i < g_nreg && !fp; i++) if (CFEqual(g_reg[i].name, name)) fp = (create_fp)g_reg[i].fp;
    OSSpinLockUnlock(&g_reg_lock);
    if (!fp) { if (error) *error = mkerr(kSecTransformErrorInvalidType, "No transform is registered with this name"); return 0; }
    cust_t *c = calloc(1, sizeof *c);
    if (!c) return 0;
    c->magic = CUST_MAGIC;
    c->type = objc_retain(MSG0(id, name, "copy"));
    id o = cx_sectr_new_custom(c);
    if (!o) { objc_release(c->type); free(c); return 0; }
    c->obj = o;
    char b[256];
    snprintf(b, sizeof b, "%s_%u", cx_cstr(name), ++g_seq);
    store(c, K_(kSecTransformTransformName), cx_str(b));
    meta(c, K_(kSecTransformInputAttributeName), 1);
    meta(c, K_(kSecTransformOutputAttributeName), 1);
    void *ib = fp(name, o, c);
    if (!ib) { if (error) *error = mkerr(kSecTransformErrorNotInitializedCorrectly, "The create function returned no instance block"); objc_release(o); return 0; }
    c->instance = ib;                                         /* já vem com Block_copy, como o header pede */
    id r = call0(ib);
    if (is_err(r)) { if (error) *error = r; objc_release(o); return 0; }
    *out = c;
    return o;
}
id SecTransformCreate(id name, id *error) { cust_t *c; return create(name, error, &c); }
id SecTransformNoData(void) { return nodata(); }

/* ================================================================ ações */
static id bad_ref(void) { return mkerr(kSecTransformInvalidArgument, "Invalid SecTransformImplementationRef"); }
id SecTransformSetAttributeAction(const void *ref, id action, id attribute, void *block) {
    cust_t *c = cust_of(ref);
    if (!c) return bad_ref();
    if (!block) return mkerr(kSecTransformInvalidArgument, "A block is required");
    meta_t *m = attribute ? meta(c, attribute, 1) : 0;
    meta_t *in = meta(c, K_(kSecTransformInputAttributeName), 1);
    if (eqk(action, kSecTransformActionProcessData)) {     /* caso especial: notificação do INPUT */
        set_blk(&in->notify, block);
        set_blk(&c->process, 0);
    } else if (eqk(action, kSecTransformActionAttributeNotification)) {
        if (m) {
            set_blk(&m->notify, block);
            if (m == in) set_blk(&c->process, 0);
        } else set_blk(&c->gen_notify, block);
    } else if (eqk(action, kSecTransformActionAttributeValidation)) {
        if (m) set_blk(&m->validate, block);
        else set_blk(&c->gen_validate, block);
    } else return mkerr(kSecTransformErrorInvalidOperation, "Not an attribute action");
    return 0;
}
id SecTransformSetDataAction(const void *ref, id action, void *block) {
    cust_t *c = cust_of(ref);
    if (!c) return bad_ref();
    if (!block) return mkerr(kSecTransformInvalidArgument, "A block is required");
    if (eqk(action, kSecTransformActionProcessData)) {
        set_blk(&c->process, block);
        meta_t *in = meta(c, K_(kSecTransformInputAttributeName), 1);
        if (in) set_blk(&in->notify, 0);
    } else if (eqk(action, kSecTransformActionInternalizeExtraData)) set_blk(&c->internalize, block);
    else return mkerr(kSecTransformErrorInvalidOperation, "Not a data action");
    return 0;
}
id SecTransformSetTransformAction(const void *ref, id action, void *block) {
    cust_t *c = cust_of(ref);
    if (!c) return bad_ref();
    if (!block) return mkerr(kSecTransformInvalidArgument, "A block is required");
    void **slot = eqk(action, kSecTransformActionCanExecute) ? &c->can_exec :
                  eqk(action, kSecTransformActionStartingExecution) ? &c->starting :
                  eqk(action, kSecTransformActionFinalize) ? &c->finalize :
                  eqk(action, kSecTransformActionExternalizeExtraData) ? &c->externalize : 0;
    if (!slot) return mkerr(kSecTransformErrorInvalidOperation, "Not a transform action");
    set_blk(slot, block);
    return 0;
}

/* ================================================================ atributos vistos de dentro */
static id boolv(int v) { return (id)(v ? kCFBooleanTrue : kCFBooleanFalse); }
static int truth(id v) { return v && (v == (id)kCFBooleanTrue || (v != (id)kCFBooleanFalse && MSG0(long, v, "integerValue") != 0)); }
/* o nome com o erro de digitação é o símbolo do SDK (SecTransformCustomGetAttribute é __asm__ para ele) */
id SecTranformCustomGetAttribute(const void *ref, id attribute, long type) {
    cust_t *c = cust_of(ref);
    meta_t *m = c ? meta(c, attribute, 1) : 0;
    if (!m) return 0;
    switch (type) {
    case M_VALUE: return MSG(id, attrs(c), "objectForKey:", m->name);
    case M_NAME: case M_REF: return m->name;                /* a referência de atributo é o próprio nome */
    case M_REQUIRED: return boolv(m->req);
    case M_REQ_OUTBOUND: return boolv(m->req_out);
    case M_DEFERRED: return boolv(m->deferred);
    case M_STREAM: return boolv(m->stream);
    case M_CANCYCLE: return boolv(m->cycle);
    case M_EXTERNALIZE: return boolv(m->ext);
    case M_HAS_OUTBOUND: return boolv(m->has_out);
    case M_HAS_INBOUND: return boolv(cx_sectr_has_inbound(c->obj, m->name));
    }
    return 0;
}
id SecTransformCustomSetAttribute(const void *ref, id attribute, long type, id value) {
    cust_t *c = cust_of(ref);
    if (!c) return bad_ref();
    meta_t *m = meta(c, attribute, 1);
    if (!m) return mkerr(kSecTransformInvalidArgument, "An attribute is required");
    switch (type) {
    case M_VALUE: {
        if (eqk(m->name, kSecTransformOutputAttributeName)) emit(c, value);   /* durante a execução é saída */
        else store(c, m->name, value);
        c->gen++;
        id e = 0;
        if (!run_pushbacks(c, &e, 0)) return e;
        return 0;
    }
    case M_REQUIRED: m->req = (u8)truth(value); return 0;
    case M_REQ_OUTBOUND: m->req_out = (u8)truth(value); return 0;
    case M_DEFERRED: m->deferred = (u8)truth(value); return 0;
    case M_STREAM: m->stream = (u8)truth(value); return 0;
    case M_CANCYCLE: m->cycle = (u8)truth(value); return 0;
    case M_EXTERNALIZE: m->ext = (u8)truth(value); return 0;
    }
    return mkerr(kSecTransformErrorUnsupportedAttribute, "This metadata is read only");   /* Name, Ref, Has* */
}
id SecTransformPushbackAttribute(const void *ref, id attribute, id value) {
    cust_t *c = cust_of(ref);
    if (!c) return bad_ref();
    meta_t *m = meta(c, attribute, 1);
    if (!m) return mkerr(kSecTransformInvalidArgument, "An attribute is required");
    if (m->push) objc_release(m->push);
    m->push = value ? objc_retain(value) : 0;
    m->pushed = 1;
    m->push_gen = c->gen;
    return 0;
}
#endif /* MOS_SECTR_GANCHOS */
