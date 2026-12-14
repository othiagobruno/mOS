/*
 * mOS libSystem — VideoSubscriberAccount (onda 14): os métodos do VSUserAccountManager que o overlay Swift
 * (userland/sdk/swift-objc/VideoSubscriberAccount) e os apps ObjC chamam. A fachada das classes (VSUserAccount,
 * VSUserAccountManager, VSAppleSubscription, VSAutoSignInToken) é a genérica de classes_sdk_tab.c; os métodos daqui a
 * completam (o cx_add_method mais novo é o que vale).
 *
 * Medido no Mac (macOS 27.2, app sem a permissão de conta de assinante):
 *  - um VSUserAccount novo tem isFromCurrentDevice NO e deviceCategory Other (1), e o resto nil/NO;
 *  - as consultas e a gravação dependem do videosubscriptionsd; sem a permissão a conexão cai e todas terminam com
 *    NSCocoaErrorDomain 4097.
 *
 * O que muda no mOS: não há o videosubscriptionsd nem a sincronização pelo iCloud. As contas que o app registra com
 * updateUserAccount:completion: ficam nas preferências do próprio app (NSUserDefaults, chave
 * mOS.VideoSubscriberAccount.contas), uma por identifier (o mesmo identifier substitui a anterior), e voltam em
 * queryUserAccountsWithOptions:completion: com isFromCurrentDevice YES e deviceCategory Other (o Mac não é móvel).
 * Sem outro aparelho, VSUserAccountQueryAllDevices devolve as mesmas contas. O token de login automático nunca foi
 * autorizado pelo usuário: a consulta devolve um VSAutoSignInToken com authorization NotDetermined (0) e value nil,
 * e apagar termina sem erro. Os blocos rodam fora da thread principal, como os do serviço.
 *
 * Gancho: cx_videosubscriberaccount_onda14_init(), depois do cx_sdk_tab_classes_init (as classes vêm de lá).
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
void _Block_release(const void *b);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *dispatch_get_global_queue(long prio, unsigned long flags);
id objc_getAssociatedObject(id o, const void *key);
void objc_setAssociatedObject(id o, const void *key, id v, long policy);

static id cls(const char *n) { return (id)cx_class_named(n); }

/* ---------------------------------------------------------------- blocos e entrega assíncrona */
typedef struct { void *isa; int flags, res; void *invoke; } vsa_blk_t;
typedef struct { vsa_blk_t *b; id a, e; int dois; } vsa_call_t;
static void vsa_call_run(void *ctx) {
    vsa_call_t *k = ctx;
    if (k->dois) ((void (*)(void *, id, id))k->b->invoke)(k->b, k->a, k->e);
    else ((void (*)(void *, id))k->b->invoke)(k->b, k->e);
    _Block_release(k->b);
    if (k->a) objc_release(k->a);
    if (k->e) objc_release(k->e);
    free(k);
}
static void vsa_entrega(void *blk, int dois, id a, id e) {
    vsa_blk_t *b = blk;
    if (!b || !b->invoke) return;
    vsa_call_t *k = malloc(sizeof *k);
    if (!k) return;
    k->b = (vsa_blk_t *)_Block_copy(b);
    k->a = a ? objc_retain(a) : 0;
    k->e = e ? objc_retain(e) : 0;
    k->dois = dois;
    dispatch_async_f(dispatch_get_global_queue(0, 0), k, vsa_call_run);
}

/* ---------------------------------------------------------------- trava simples do registro */
static volatile int vsa_trava;
static void trava(void) { while (__atomic_exchange_n(&vsa_trava, 1, __ATOMIC_ACQUIRE)) { } }
static void destrava(void) { __atomic_store_n(&vsa_trava, 0, __ATOMIC_RELEASE); }

/* ---------------------------------------------------------------- conta <-> dicionário das preferências */
static const char CHAVE[] = "mOS.VideoSubscriberAccount.contas";
static char k_do_aparelho;    /* objeto associado: a conta saiu do registro deste aparelho */

static id defaults(void) { return MSG0(id, cls("NSUserDefaults"), "standardUserDefaults"); }
static void poe(id d, const char *k, id v) { if (v) MSG(void, d, "setObject:forKey:", v, cx_str(k)); }
static id pega(id d, const char *k) { return MSG(id, d, "objectForKey:", cx_str(k)); }
static BOOL eh(id o, const char *k) { return o && MSG(BOOL, o, "isKindOfClass:", cls(k)); }

/* as propriedades de objeto do VSUserAccount guardadas como estão (todas são de plist) */
static const char *const OBJ_GET[] = {"accountProviderIdentifier", "identifier", "subscriptionBillingCycleEndDate",
                                      "tierIdentifiers", "billingIdentifier", "authenticationData", 0};
static const char *const OBJ_SET[] = {"setAccountProviderIdentifier:", "setIdentifier:",
                                      "setSubscriptionBillingCycleEndDate:", "setTierIdentifiers:",
                                      "setBillingIdentifier:", "setAuthenticationData:", 0};

static id conta_para_dict(id c) {
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    for (int i = 0; OBJ_GET[i]; i++) poe(d, OBJ_GET[i], MSG0(id, c, OBJ_GET[i]));
    id url = MSG0(id, c, "updateURL");
    if (url) poe(d, "updateURL", MSG0(id, url, "absoluteString"));
    poe(d, "accountType", cx_num_i(MSG0(long, c, "accountType")));
    poe(d, "requiresSystemTrust", cx_num_i(MSG0(BOOL, c, "requiresSystemTrust") ? 1 : 0));
    poe(d, "signedOut", cx_num_i(MSG0(BOOL, c, "isSignedOut") ? 1 : 0));
    id as = MSG0(id, c, "appleSubscription");
    if (as) {
        id s = MSG0(id, cls("NSMutableDictionary"), "dictionary");
        poe(s, "customerID", MSG0(id, as, "customerID"));
        poe(s, "productCodes", MSG0(id, as, "productCodes"));
        poe(d, "appleSubscription", s);
    }
    return d;
}

/* nova conta (+1) a partir do dicionário guardado */
static id dict_para_conta(id d) {
    id us = pega(d, "updateURL");
    id url = eh(us, "NSString") ? MSG(id, cls("NSURL"), "URLWithString:", us) : 0;
    id nr = pega(d, "accountType");
    long tipo = nr ? MSG0(long, nr, "longValue") : 0;
    id c = MSG(id, MSG0(id, cls("VSUserAccount"), "alloc"), "initWithAccountType:updateURL:", tipo, url);
    if (!c) return 0;
    for (int i = 0; OBJ_GET[i]; i++) {
        id v = pega(d, OBJ_GET[i]);
        if (v) MSG(void, c, OBJ_SET[i], v);
    }
    id n = pega(d, "requiresSystemTrust");
    MSG(void, c, "setRequiresSystemTrust:", (BOOL)(n && MSG0(long, n, "longValue")));
    n = pega(d, "signedOut");
    MSG(void, c, "setSignedOut:", (BOOL)(n && MSG0(long, n, "longValue")));
    id s = pega(d, "appleSubscription");
    if (eh(s, "NSDictionary")) {
        id cid = pega(s, "customerID"), pc = pega(s, "productCodes");
        if (!pc) pc = MSG0(id, cls("NSArray"), "array");
        id as = MSG(id, MSG0(id, cls("VSAppleSubscription"), "alloc"), "initWithCustomerID:productCodes:",
                    cid ? cid : cx_str(""), pc);
        if (as) { MSG(void, c, "setAppleSubscription:", as); objc_release(as); }
    }
    objc_setAssociatedObject(c, &k_do_aparelho, cx_num_i(1), 1 /* RETAIN_NONATOMIC */);
    return c;
}

static id lista_guardada(void) {
    id l = MSG(id, defaults(), "arrayForKey:", cx_str(CHAVE));
    return l ? l : MSG0(id, cls("NSArray"), "array");
}

static BOOL mesmo_id(id a, id b) {
    if (!a && !b) return YES;
    if (!a || !b) return NO;
    return MSG(BOOL, a, "isEqual:", b);
}

/* ---------------------------------------------------------------- VSUserAccountManager */
static id g_compartilhado;
static id mgr_shared(id self, SEL c) {
    trava();
    if (!g_compartilhado) g_compartilhado = MSG0(id, MSG0(id, cls("VSUserAccountManager"), "alloc"), "init");
    destrava();
    return g_compartilhado;
}

static void mgr_update(id self, SEL c, id conta, void *blk) {
    if (!conta) {
        /* nil não é uma conta: o sistema recusa o pedido */
        vsa_entrega(blk, 0, 0, MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", cx_str("VSErrorDomain"),
                                   (long)6 /* VSErrorCodeRejected */, (id)0));
        return;
    }
    id nova = conta_para_dict(conta);
    trava();
    id antes = lista_guardada();
    id l = MSG0(id, cls("NSMutableArray"), "array");
    BOOL trocou = NO;
    long n = MSG0(long, antes, "count");
    for (long i = 0; i < n; i++) {
        id d = MSG(id, antes, "objectAtIndex:", i);
        if (eh(d, "NSDictionary") && mesmo_id(pega(d, "identifier"), pega(nova, "identifier"))) {
            if (!trocou) MSG(void, l, "addObject:", nova);
            trocou = YES;
        } else {
            MSG(void, l, "addObject:", d);
        }
    }
    if (!trocou) MSG(void, l, "addObject:", nova);
    MSG(void, defaults(), "setObject:forKey:", l, cx_str(CHAVE));
    destrava();
    vsa_entrega(blk, 0, 0, 0);
}

static void mgr_query(id self, SEL c, long opcoes, void *blk) {
    (void)opcoes;   /* sem outro aparelho, AllDevices devolve as mesmas contas */
    trava();
    id l = lista_guardada();
    id r = MSG0(id, cls("NSMutableArray"), "array");
    long n = MSG0(long, l, "count");
    for (long i = 0; i < n; i++) {
        id d = MSG(id, l, "objectAtIndex:", i);
        if (!eh(d, "NSDictionary")) continue;
        id conta = dict_para_conta(d);
        if (conta) { MSG(void, r, "addObject:", conta); objc_release(conta); }
    }
    destrava();
    vsa_entrega(blk, 1, r, 0);
}

static void mgr_query_token(id self, SEL c, void *blk) {
    /* o usuário nunca autorizou o login automático: NotDetermined, sem valor */
    id t = MSG0(id, MSG0(id, cls("VSAutoSignInToken"), "alloc"), "init");
    vsa_entrega(blk, 1, t, 0);
    if (t) objc_release(t);
}

static void mgr_delete_token(id self, SEL c, void *blk) { vsa_entrega(blk, 0, 0, 0); }

/* ---------------------------------------------------------------- VSUserAccount: o que vem do sistema */
static BOOL conta_do_aparelho(id self, SEL c) { return objc_getAssociatedObject(self, &k_do_aparelho) ? YES : NO; }
static long conta_categoria(id self, SEL c) { return 1; /* VSOriginatingDeviceCategoryOther: o Mac */ }

static void m_add(const char *k, const char *sel, void *imp) { cx_class_t *x = cx_class_named(k); if (x) cx_add_method(x, sel, imp); }
static void c_add(const char *k, const char *sel, void *imp) { cx_class_t *x = cx_class_named(k); if (x) cx_add_cmethod(x, sel, imp); }

void cx_videosubscriberaccount_onda14_init(void) {
    static int feito;
    if (feito++) return;
    c_add("VSUserAccountManager", "sharedUserAccountManager", (void *)mgr_shared);
    m_add("VSUserAccountManager", "updateUserAccount:completion:", (void *)mgr_update);
    m_add("VSUserAccountManager", "queryUserAccountsWithOptions:completion:", (void *)mgr_query);
    m_add("VSUserAccountManager", "queryAutoSignInTokenWithCompletionHandler:", (void *)mgr_query_token);
    m_add("VSUserAccountManager", "deleteAutoSignInTokenWithCompletionHandler:", (void *)mgr_delete_token);
    m_add("VSUserAccount", "isFromCurrentDevice", (void *)conta_do_aparelho);
    m_add("VSUserAccount", "fromCurrentDevice", (void *)conta_do_aparelho);
    m_add("VSUserAccount", "deviceCategory", (void *)conta_categoria);
}
