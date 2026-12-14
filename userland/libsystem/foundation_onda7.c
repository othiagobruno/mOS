/*
 * mOS libSystem — classes públicas do Foundation que faltavam (onda 7 da cobertura), com as assinaturas dos headers do
 * SDK: NSKeyValueSharedObservers(Snapshot) e -[NSObject setSharedObservers:] (NSKeyValueSharedObservers.h),
 * NSLocalizedNumberFormatRule, NSMessagePort, NSMessagePortNameServer, NSDistantObjectRequest (NSConnection.h),
 * NSFileProviderService (NSFileManager.h), NSSimpleCString (NSString.h), NSSpellServer, NSURLHandle,
 * NSUserAutomatorTask, NSXPCCoder; e as funções NSRecordAllocationEvent (NSDebug.h) e NXReadNSObjectFromCoder.
 *
 * O estado de cada objeto fica no dicionário do objeto (cx_pb_bag, objeto associado, solto no dealloc pelo runtime), o
 * que deixa as subclasses de NSPort, NSPortNameServer, NSString e NSCoder com o layout da superclasse.
 *
 * O que depende de serviço que o mOS não tem segue o macOS sem o serviço:
 *  - NSMessagePort é uma porta local: a mensagem vai para o delegate da porta (handlePortMessage:) na fila principal;
 *    o servidor de nomes registra as portas do próprio processo (no macOS o registro é do sistema, pelo bootstrap);
 *  - NSFileProviderService: sem provedor de arquivos, o pedido de conexão termina com o erro de conexão XPC inválida;
 *  - NSUserAutomatorTask: sem o runtime do Automator, executar termina com o erro de recurso sem suporte;
 *  - NSSpellServer: o registro do idioma vale para o processo; o dicionário do usuário é o do macOS
 *    (~/Library/Spelling/LocalDictionary) mais as palavras aprendidas do NSSpellChecker, se houver.
 */
#include "foundation.h"
#include "libc.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
id cx_pb_bag(id o);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *dispatch_get_main_queue(void);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
id NSHomeDirectory(void);
typedef const void *xpc_type_t;
xpc_type_t xpc_get_type(void *o);
extern signed char NSKeepAllocationStatistics;

#define DEF(name) cx_class_t name##_c __asm__("OBJC_CLASS_$_" #name); cx_class_t name##_m __asm__("OBJC_METACLASS_$_" #name);
DEF(NSKeyValueSharedObservers) DEF(NSKeyValueSharedObserversSnapshot) DEF(NSLocalizedNumberFormatRule)
DEF(NSMessagePort) DEF(NSMessagePortNameServer) DEF(NSDistantObjectRequest) DEF(NSFileProviderService)
DEF(NSSimpleCString) DEF(NSSpellServer) DEF(NSURLHandle) DEF(NSUserAutomatorTask) DEF(NSXPCCoder)

static id cls(const char *n) { return (id)cx_class_named(n); }
static SEL S(const char *n) { return sel_registerName(n); }
static BOOL responds(id o, const char *sel) { return o && cx_responds(object_getClass(o), S(sel)); }
static BOOL is_kind(id o, const char *k) { cx_class_t *c = cx_class_named(k); return o && c && cx_is_subclass(object_getClass(o), c); }

static id bget(id o, const char *k) { return o ? MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(k)) : 0; }
static void bput(id o, const char *k, id v) {
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(k));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(k));
}
static void bput_copy(id o, const char *k, id v) { id cp = v ? MSG0(id, v, "copy") : 0; bput(o, k, cp); if (cp) objc_release(cp); }
static long bget_l(id o, const char *k, long dflt) { id v = bget(o, k); return v ? MSG0(long, v, "longValue") : dflt; }
static void bput_l(id o, const char *k, long v) { bput(o, k, MSG(id, cls("NSNumber"), "numberWithLong:", v)); }
static id ptr_box(const void *p) { return MSG(id, cls("NSValue"), "valueWithPointer:", p); }
static void *ptr_of(id v) { return v ? MSG0(void *, v, "pointerValue") : 0; }
static void bput_weak(id o, const char *k, id v) { bput(o, k, v ? ptr_box(v) : 0); }
static id bget_weak(id o, const char *k) { return (id)ptr_of(bget(o, k)); }

static id mk_error(const char *dom, long code, const char *msg) {
    id ui = MSG(id, cls("NSDictionary"), "dictionaryWithObject:forKey:", cx_str(msg), cx_str("NSLocalizedDescription"));
    return MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", cx_str(dom), code, ui);
}
static cx_class_t *def7(cx_class_t *k, cx_class_t *m, const char *n, const char *super) {
    if (cx_class_named(n)) return 0;                    /* outra parte do mOS já tem */
    cx_class_t *s = cx_class_named(super);
    cx_define_class(k, m, n, s ? s : cx_class_named("NSObject"), 0);
    return k;
}
static BOOL yes_c(id k, SEL c) { (void)k; (void)c; return YES; }

/* blocos de conclusão (id, NSError) chamados na fila principal */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id, id); } blk2_t;
typedef struct { void *blk; id a, b; } call2_t;
static void call2_run(void *ctx) {
    call2_t *c = ctx;
    ((blk2_t *)c->blk)->invoke(c->blk, c->a, c->b);
    _Block_release(c->blk);
    if (c->a) objc_release(c->a);
    if (c->b) objc_release(c->b);
    free(c);
}
static void call2_main(void *blk, id a, id b) {
    if (!blk) return;
    call2_t *c = malloc(sizeof *c);
    if (!c) return;
    c->blk = _Block_copy(blk);
    c->a = a ? objc_retain(a) : 0;
    c->b = b ? objc_retain(b) : 0;
    dispatch_async_f(dispatch_get_main_queue(), c, call2_run);
}

/* ================================================================ NSKeyValueSharedObservers */
/* cada registro: {observer (ponteiro sem retenção, como no KVO), key, options, context} */
static id kv_entry(id observer, id key, u64 options, void *context) {
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    MSG(void, d, "setObject:forKey:", ptr_box(observer), cx_str("observer"));
    id kc = MSG0(id, key, "copy");
    MSG(void, d, "setObject:forKey:", kc, cx_str("key"));
    objc_release(kc);
    id on = MSG(id, cls("NSNumber"), "numberWithUnsignedLongLong:", (unsigned long long)options);
    MSG(void, d, "setObject:forKey:", on, cx_str("options"));
    MSG(void, d, "setObject:forKey:", ptr_box(context), cx_str("context"));
    return d;
}
static id kvs_init(id s, SEL c, id observable) {
    (void)c;
    if (!s) return 0;
    bput(s, "observableClass", observable);
    bput(s, "entries", MSG0(id, cls("NSMutableArray"), "array"));
    return s;
}
static void kvs_add(id s, SEL c, id observer, id key, u64 options, void *context) {
    (void)c;
    if (!observer || !key) return;
    MSG(void, bget(s, "entries"), "addObject:", kv_entry(observer, key, options, context));
}
static id kvs_snapshot(id s, SEL c) {
    (void)c;
    id snap = cx_alloc_instance(&NSKeyValueSharedObserversSnapshot_c);
    id e = bget(s, "entries");
    id cp = e ? MSG(id, cls("NSArray"), "arrayWithArray:", e) : MSG0(id, cls("NSArray"), "array");
    bput(snap, "entries", cp);
    bput(snap, "observableClass", bget(s, "observableClass"));
    return objc_autorelease(snap);
}
static id kv_unavailable(id s, SEL c) { (void)c; objc_release(s); return 0; }   /* init/new são NS_UNAVAILABLE */
static id kv_new_unavailable(id k, SEL c) { (void)k; (void)c; return 0; }
static const char k_shared_snap = 0;
void objc_setAssociatedObject(id o, const void *k, id v, u64 policy);
id objc_getAssociatedObject(id o, const void *k);
static void kv_apply(id obj, id snap, int add) {
    id e = snap ? bget(snap, "entries") : 0;
    u64 n = e ? MSG0(u64, e, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id d = MSG(id, e, "objectAtIndex:", i);
        id obs = (id)ptr_of(MSG(id, d, "objectForKey:", cx_str("observer")));
        id key = MSG(id, d, "objectForKey:", cx_str("key"));
        void *ctx = ptr_of(MSG(id, d, "objectForKey:", cx_str("context")));
        if (!obs || !key) continue;
        if (add) {
            u64 opts = MSG0(u64, MSG(id, d, "objectForKey:", cx_str("options")), "unsignedLongLongValue");
            MSG(void, obj, "addObserver:forKeyPath:options:context:", obs, key, opts, ctx);
        } else MSG(void, obj, "removeObserver:forKeyPath:context:", obs, key, ctx);
    }
}
/* -[NSObject setSharedObservers:]: troca o conjunto inteiro (nil tira os registros do anterior) */
static void obj_set_shared(id s, SEL c, id snap) {
    (void)c;
    id old = objc_getAssociatedObject(s, &k_shared_snap);
    if (old == snap) return;
    if (old) kv_apply(s, old, 0);
    objc_setAssociatedObject(s, &k_shared_snap, snap, 1 /* RETAIN_NONATOMIC */);
    if (snap) kv_apply(s, snap, 1);
}

/* ================================================================ NSLocalizedNumberFormatRule */
static id g_rule_automatic;
static id rule_automatic(id k, SEL c) {
    (void)k; (void)c;
    if (!g_rule_automatic) g_rule_automatic = cx_alloc_instance(&NSLocalizedNumberFormatRule_c);
    return g_rule_automatic;
}
static id rule_copy(id s, SEL c, void *zone) { (void)c; (void)zone; return objc_retain(s); }   /* imutável */
static void rule_encode(id s, SEL c, id coder) { (void)s; (void)c; if (coder) MSG(void, coder, "encodeObject:forKey:", cx_str("automatic"), cx_str("NSLocalizedNumberFormatRule")); }
static id rule_decode(id s, SEL c, id coder) {
    (void)c;
    id v = coder ? MSG(id, coder, "decodeObjectForKey:", cx_str("NSLocalizedNumberFormatRule")) : 0;
    objc_release(s);
    if (v && !MSG(BOOL, v, "isEqual:", cx_str("automatic"))) return 0;   /* regra desconhecida */
    return objc_retain(rule_automatic(0, 0));
}
static BOOL rule_eq(id s, SEL c, id o) { (void)c; return o == s || is_kind(o, "NSLocalizedNumberFormatRule"); }
static u64 rule_hash(id s, SEL c) { (void)s; (void)c; return 0x4e4c4e46u; }
static id rule_desc(id s, SEL c) { (void)s; (void)c; return cx_str("automatic"); }

/* ================================================================ NSMessagePort / NSMessagePortNameServer */
typedef struct { id port, msg; } deliver_t;
static void mp_deliver(void *ctx) {
    deliver_t *d = ctx;
    id del = MSG0(BOOL, d->port, "isValid") ? MSG0(id, d->port, "delegate") : 0;
    if (del && responds(del, "handlePortMessage:")) MSG(void, del, "handlePortMessage:", d->msg);
    objc_release(d->msg);
    objc_release(d->port);
    free(d);
}
static BOOL mp_send_msgid(id s, SEL c, id date, u32 msgid, id comps, id from, u64 reserved) {
    (void)c; (void)date; (void)reserved;
    if (!MSG0(BOOL, s, "isValid")) return NO;
    id pm = cls("NSPortMessage");
    if (!pm) return NO;
    id m = MSG(id, MSG0(id, pm, "alloc"), "initWithSendPort:receivePort:components:", s, from, comps);
    if (!m) return NO;
    MSG(void, m, "setMsgid:", msgid);
    deliver_t *d = malloc(sizeof *d);
    if (!d) { objc_release(m); return NO; }
    d->port = objc_retain(s);
    d->msg = m;
    dispatch_async_f(dispatch_get_main_queue(), d, mp_deliver);
    return YES;
}
static BOOL mp_send(id s, SEL c, id date, id comps, id from, u64 reserved) { return mp_send_msgid(s, c, date, 0, comps, from, reserved); }

static id g_mp_server, g_mp_names;
static id mps_shared(id k, SEL c) {
    (void)k; (void)c;
    if (!g_mp_server) g_mp_server = cx_alloc_instance(&NSMessagePortNameServer_c);
    return g_mp_server;
}
static id mps_names(void) {
    if (!g_mp_names) g_mp_names = MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init");
    return g_mp_names;
}
static id mps_port_for(id s, SEL c, id name) { (void)s; (void)c; return name ? MSG(id, mps_names(), "objectForKey:", name) : 0; }
static id mps_port_for_host(id s, SEL c, id name, id host) {
    /* porta de mensagem só existe na máquina local: com host, nil */
    if (host && MSG0(u64, host, "length")) return 0;
    return mps_port_for(s, c, name);
}
static BOOL mps_register(id s, SEL c, id port, id name) {
    (void)s; (void)c;
    if (!port || !name || !is_kind(port, "NSMessagePort") || MSG(id, mps_names(), "objectForKey:", name)) return NO;
    MSG(void, mps_names(), "setObject:forKey:", port, name);
    return YES;
}
static BOOL mps_remove(id s, SEL c, id name) {
    (void)s; (void)c;
    if (!name || !MSG(id, mps_names(), "objectForKey:", name)) return NO;
    MSG(void, mps_names(), "removeObjectForKey:", name);
    return YES;
}

/* ================================================================ NSDistantObjectRequest */
static id dor_invocation(id s, SEL c) { (void)c; return bget(s, "invocation"); }
static id dor_connection(id s, SEL c) { (void)c; return bget(s, "connection"); }
static id dor_conversation(id s, SEL c) { (void)c; return bget(s, "conversation"); }
/* a resposta sai uma vez: com exceção, ela é a resposta; sem, o valor de retorno que ficou na invocação */
static void dor_reply(id s, SEL c, id exc) {
    (void)c;
    if (bget_l(s, "replied", 0)) return;
    bput_l(s, "replied", 1);
    bput(s, "replyException", exc);
}

/* ================================================================ NSFileProviderService */
static id fps_name(id s, SEL c) { (void)c; return bget(s, "name"); }
static void fps_get_conn(id s, SEL c, void *handler) {
    (void)s; (void)c;
    call2_main(handler, 0, mk_error("NSCocoaErrorDomain", 4099 /* NSXPCConnectionInvalid */,
                                    "não há provedor de arquivos para atender este serviço"));
}

/* ================================================================ NSSpellServer */
static id ss_delegate(id s, SEL c) { (void)c; return bget_weak(s, "delegate"); }
static void ss_set_delegate(id s, SEL c, id d) { (void)c; bput_weak(s, "delegate", d); }
static BOOL ss_register(id s, SEL c, id lang, id vendor) {
    (void)c;
    if (!lang || !MSG0(u64, lang, "length")) return NO;
    id list = bget(s, "languages");
    if (!list) { list = MSG0(id, cls("NSMutableArray"), "array"); bput(s, "languages", list); }
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    MSG(void, d, "setObject:forKey:", lang, cx_str("language"));
    if (vendor) MSG(void, d, "setObject:forKey:", vendor, cx_str("vendor"));
    MSG(void, list, "addObject:", d);
    return YES;
}
static BOOL ss_in_user_dict(id s, SEL c, id word, BOOL cs) {
    (void)s; (void)c;
    if (!word || !MSG0(u64, word, "length")) return NO;
    id sc = cls("NSSpellChecker");
    id chk = sc && cx_responds(((cx_class_t *)sc)->isa, S("sharedSpellChecker")) ? MSG0(id, sc, "sharedSpellChecker") : 0;
    if (chk && responds(chk, "hasLearnedWord:") && MSG(BOOL, chk, "hasLearnedWord:", word)) return YES;
    id home = NSHomeDirectory();
    if (!home) return NO;
    id path = MSG(id, home, "stringByAppendingPathComponent:", cx_str("Library/Spelling/LocalDictionary"));
    id text = MSG(id, cls("NSString"), "stringWithContentsOfFile:encoding:error:", path, (u64)4 /* UTF-8 */, (id *)0);
    if (!text) return NO;
    id lines = MSG(id, text, "componentsSeparatedByString:", cx_str("\n"));
    u64 n = lines ? MSG0(u64, lines, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id w = MSG(id, lines, "objectAtIndex:", i);
        if (cs ? MSG(BOOL, w, "isEqualToString:", word) : MSG(long, w, "caseInsensitiveCompare:", word) == 0) return YES;
    }
    return NO;
}
static void ss_run(id s, SEL c) { (void)s; (void)c; MSG0(void, MSG0(id, cls("NSRunLoop"), "currentRunLoop"), "run"); }

/* ================================================================ NSURLHandle */
enum { UH_NOT_LOADED = 0, UH_SUCCEEDED = 1, UH_IN_PROGRESS = 2, UH_FAILED = 3 };   /* NSURLHandleStatus */
static id g_uh_classes, g_uh_cache;
static void uh_register(id k, SEL c, id sub) {
    (void)k; (void)c;
    if (!sub) return;
    if (!g_uh_classes) g_uh_classes = MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init");
    MSG(void, g_uh_classes, "addObject:", sub);
}
static BOOL uh_can_init(id k, SEL c, id url) {
    (void)k; (void)c;
    id scheme = url ? MSG0(id, url, "scheme") : 0;
    if (!scheme) return NO;
    id low = MSG0(id, scheme, "lowercaseString");
    return MSG(BOOL, low, "isEqualToString:", cx_str("file")) || MSG(BOOL, low, "isEqualToString:", cx_str("http")) ||
           MSG(BOOL, low, "isEqualToString:", cx_str("https"));
}
/* a última subclasse registrada que aceita a URL ganha; depois a própria NSURLHandle */
static id uh_class_for(id k, SEL c, id url) {
    (void)c;
    u64 n = g_uh_classes ? MSG0(u64, g_uh_classes, "count") : 0;
    for (u64 i = n; i > 0; i--) {
        id sub = MSG(id, g_uh_classes, "objectAtIndex:", i - 1);
        if (MSG(BOOL, sub, "canInitWithURL:", url)) return sub;
    }
    return uh_can_init(k, 0, url) ? (id)&NSURLHandle_c : 0;
}
static id uh_init(id s, SEL c, id url, BOOL cache) {
    (void)c;
    if (!s) return 0;
    if (!url) { objc_release(s); return 0; }
    bput(s, "url", url);
    bput_l(s, "status", UH_NOT_LOADED);
    bput(s, "clients", MSG0(id, cls("NSMutableArray"), "array"));
    if (cache) {
        if (!g_uh_cache) g_uh_cache = MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init");
        MSG(void, g_uh_cache, "setObject:forKey:", s, MSG0(id, url, "absoluteString"));
    }
    return s;
}
static id uh_cached(id k, SEL c, id url) {
    (void)c;
    if (!url) return 0;
    id key = MSG0(id, url, "absoluteString");
    id h = g_uh_cache ? MSG(id, g_uh_cache, "objectForKey:", key) : 0;
    if (h) return h;
    id cl = uh_class_for(k, 0, url);
    if (!cl) return 0;
    h = MSG(id, MSG0(id, cl, "alloc"), "initWithURL:cached:", url, (BOOL)YES);
    return h ? objc_autorelease(h) : 0;
}
static long uh_status(id s, SEL c) { (void)c; return bget_l(s, "status", UH_NOT_LOADED); }
static id uh_reason(id s, SEL c) { (void)c; return bget(s, "failureReason"); }
static void uh_add_client(id s, SEL c, id cl) {
    (void)c;
    id a = bget(s, "clients");
    if (cl && a && !MSG(BOOL, a, "containsObject:", cl)) MSG(void, a, "addObject:", cl);
}
static void uh_remove_client(id s, SEL c, id cl) { (void)c; id a = bget(s, "clients"); if (cl && a) MSG(void, a, "removeObject:", cl); }
static void uh_notify(id s, const char *sel, id arg) {
    id a = bget(s, "clients");
    id cp = a ? MSG(id, cls("NSArray"), "arrayWithArray:", a) : 0;
    u64 n = cp ? MSG0(u64, cp, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id cl = MSG(id, cp, "objectAtIndex:", i);
        if (!responds(cl, sel)) continue;
        if (arg) MSG(void, cl, sel, s, arg); else MSG(void, cl, sel, s);
    }
}
static id uh_load_fg(id s, SEL c) {
    (void)c;
    id url = bget(s, "url");
    id d = url ? MSG(id, cls("NSData"), "dataWithContentsOfURL:", url) : 0;
    if (d) {
        bput(s, "data", MSG(id, cls("NSMutableData"), "dataWithData:", d));
        bput_l(s, "status", UH_SUCCEEDED);
        bput(s, "failureReason", 0);
    } else {
        bput_l(s, "status", UH_FAILED);
        bput(s, "failureReason", cx_str("não foi possível ler o recurso da URL"));
    }
    return d;
}
static id uh_resource_data(id s, SEL c) {
    (void)c;
    if (bget_l(s, "status", 0) == UH_SUCCEEDED) return bget(s, "data");
    return MSG0(id, s, "loadInForeground");
}
static id uh_available(id s, SEL c) { (void)c; return bget(s, "data"); }
static long long uh_expected(id s, SEL c) {
    (void)c;
    id d = bget(s, "data");
    return d && bget_l(s, "status", 0) == UH_SUCCEEDED ? (long long)MSG0(u64, d, "length") : -1;   /* -1: desconhecido */
}
static void uh_flush(id s, SEL c) {
    (void)c;
    bput(s, "data", 0);
    if (bget_l(s, "status", 0) != UH_IN_PROGRESS) bput_l(s, "status", UH_NOT_LOADED);
}
static void uh_begin_bg(id s, SEL c) {
    (void)c;
    bput_l(s, "status", UH_IN_PROGRESS);
    bput(s, "data", MSG0(id, cls("NSMutableData"), "data"));
    uh_notify(s, "URLHandleResourceDidBeginLoading:", 0);
}
static void uh_end_bg(id s, SEL c) { (void)c; bput_l(s, "mOS.fundo", 0); }
static void uh_did_load(id s, SEL c, id bytes, BOOL complete) {
    (void)c;
    id d = bget(s, "data");
    if (!d) { d = MSG0(id, cls("NSMutableData"), "data"); bput(s, "data", d); }
    if (bytes) {
        MSG(void, d, "appendData:", bytes);
        uh_notify(s, "URLHandle:resourceDataDidBecomeAvailable:", bytes);
    }
    if (complete) {
        bput_l(s, "status", UH_SUCCEEDED);
        MSG0(void, s, "endLoadInBackground");
        uh_notify(s, "URLHandleResourceDidFinishLoading:", 0);
    }
}
static void uh_bg_failed(id s, SEL c, id reason) {
    (void)c;
    bput_l(s, "status", UH_FAILED);
    bput_copy(s, "failureReason", reason);
    MSG0(void, s, "endLoadInBackground");
    uh_notify(s, "URLHandle:resourceDidFailLoadingWithReason:", reason);
}
static void uh_bg_run(void *ctx) {
    id s = ctx;
    if (bget_l(s, "status", 0) == UH_IN_PROGRESS && bget_l(s, "mOS.fundo", 0)) {
        id url = bget(s, "url");
        id d = url ? MSG(id, cls("NSData"), "dataWithContentsOfURL:", url) : 0;
        if (d) MSG(void, s, "didLoadBytes:loadComplete:", d, (BOOL)YES);
        else MSG(void, s, "backgroundLoadDidFailWithReason:", cx_str("não foi possível ler o recurso da URL"));
    }
    objc_release(s);
}
static void uh_load_bg(id s, SEL c) {
    (void)c;
    if (bget_l(s, "status", 0) == UH_IN_PROGRESS) return;
    MSG0(void, s, "beginLoadInBackground");
    bput_l(s, "mOS.fundo", 1);
    dispatch_async_f(dispatch_get_main_queue(), objc_retain(s), uh_bg_run);
}
static void uh_cancel_bg(id s, SEL c) {
    (void)c;
    if (bget_l(s, "status", 0) != UH_IN_PROGRESS) return;
    bput_l(s, "status", UH_NOT_LOADED);
    MSG0(void, s, "endLoadInBackground");
    uh_notify(s, "URLHandleResourceDidCancelLoading:", 0);
}
static id uh_prop(id s, SEL c, id key) { (void)c; id p = bget(s, "properties"); return p && key ? MSG(id, p, "objectForKey:", key) : 0; }
static BOOL uh_write_prop(id s, SEL c, id v, id key) {
    (void)c;
    if (!key) return NO;
    id p = bget(s, "properties");
    if (!p) { p = MSG0(id, cls("NSMutableDictionary"), "dictionary"); bput(s, "properties", p); }
    if (v) MSG(void, p, "setObject:forKey:", v, key); else MSG(void, p, "removeObjectForKey:", key);
    return YES;
}
static BOOL uh_write_data(id s, SEL c, id data) {
    (void)c;
    id url = bget(s, "url");
    if (!url || !data || !MSG0(BOOL, url, "isFileURL")) return NO;      /* só URL de arquivo aceita escrita */
    BOOL ok = MSG(BOOL, data, "writeToURL:atomically:", url, (BOOL)YES);
    if (ok) { bput(s, "data", MSG(id, cls("NSMutableData"), "dataWithData:", data)); bput_l(s, "status", UH_SUCCEEDED); }
    return ok;
}

/* ================================================================ NSUserAutomatorTask */
static id uat_init(id s, SEL c, id url, id *err) {
    (void)c;
    if (err) *err = 0;
    if (!s) return 0;
    id fm = MSG0(id, cls("NSFileManager"), "defaultManager");
    id path = url && MSG0(BOOL, url, "isFileURL") ? MSG0(id, url, "path") : 0;
    if (!path || !MSG(BOOL, fm, "fileExistsAtPath:", path)) {
        if (err) *err = mk_error("NSCocoaErrorDomain", 260 /* NSFileReadNoSuchFileError */, "o fluxo de trabalho não existe");
        objc_release(s);
        return 0;
    }
    bput(s, "scriptURL", url);
    return s;
}
static id uat_url(id s, SEL c) { (void)c; return bget(s, "scriptURL"); }
static id uat_vars(id s, SEL c) { (void)c; return bget(s, "variables"); }
static void uat_set_vars(id s, SEL c, id v) { (void)c; bput_copy(s, "variables", v); }
static void uat_exec(id s, SEL c, id input, void *handler) {
    (void)s; (void)c; (void)input;
    call2_main(handler, 0, mk_error("NSCocoaErrorDomain", 3328 /* NSFeatureUnsupportedError */,
                                    "o Automator não está disponível para executar o fluxo de trabalho"));
}
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id); } blk1_t;
static void call1_run(void *ctx) {
    call2_t *c = ctx;
    ((blk1_t *)c->blk)->invoke(c->blk, c->b);
    _Block_release(c->blk);
    if (c->b) objc_release(c->b);
    free(c);
}
/* -[NSUserScriptTask executeWithCompletionHandler:]: o bloco recebe só o erro */
static void uat_exec_plain(id s, SEL c, void *handler) {
    (void)s; (void)c;
    if (!handler) return;
    call2_t *x = malloc(sizeof *x);
    if (!x) return;
    x->blk = _Block_copy(handler);
    x->a = 0;
    x->b = objc_retain(mk_error("NSCocoaErrorDomain", 3328, "o Automator não está disponível para executar o fluxo de trabalho"));
    dispatch_async_f(dispatch_get_main_queue(), x, call1_run);
}

/* ================================================================ NSXPCCoder */
static id xc_store(id s) {
    id d = bget(s, "mOS.valores");
    if (!d) { d = MSG0(id, cls("NSMutableDictionary"), "dictionary"); bput(s, "mOS.valores", d); }
    return d;
}
static id xc_get(id s, id key) { id d = bget(s, "mOS.valores"); return d && key ? MSG(id, d, "objectForKey:", key) : 0; }
static void xc_put(id s, id key, id v) {
    if (!key) return;
    if (v) MSG(void, xc_store(s), "setObject:forKey:", v, key);
    else MSG(void, xc_store(s), "removeObjectForKey:", key);
}
static void xc_encode_xpc(id s, SEL c, void *xo, id key) { (void)c; xc_put(s, key, (id)xo); }   /* objeto XPC do mOS é ObjC */
static void *xc_decode_xpc(id s, SEL c, xpc_type_t type, id key) {
    (void)c;
    id v = xc_get(s, key);
    if (!v) return 0;
    return type && xpc_get_type(v) != type ? 0 : (void *)v;
}
static id xc_user_info(id s, SEL c) { (void)c; return bget(s, "userInfo"); }
static void xc_set_user_info(id s, SEL c, id v) { (void)c; bput(s, "userInfo", v); }
static id xc_connection(id s, SEL c) { (void)c; return bget_weak(s, "connection"); }
static void xc_encode_obj(id s, SEL c, id o, id key) { (void)c; xc_put(s, key, o); }
static id xc_decode_obj(id s, SEL c, id key) { (void)c; return xc_get(s, key); }
static id xc_decode_of_class(id s, SEL c, id k, id key) {
    (void)c;
    id v = xc_get(s, key);
    return v && k && !MSG(BOOL, v, "isKindOfClass:", k) ? 0 : v;
}
static id xc_decode_of_classes(id s, SEL c, id set, id key) {
    (void)c;
    id v = xc_get(s, key);
    if (!v || !set) return v;
    id all = MSG0(id, set, "allObjects");
    u64 n = all ? MSG0(u64, all, "count") : 0;
    for (u64 i = 0; i < n; i++) { id k = MSG(id, all, "objectAtIndex:", i); if (MSG(BOOL, v, "isKindOfClass:", k)) return v; }
    return 0;
}
static void xc_encode_bool(id s, SEL c, BOOL v, id key) { (void)c; xc_put(s, key, MSG(id, cls("NSNumber"), "numberWithBool:", v)); }
static BOOL xc_decode_bool(id s, SEL c, id key) { (void)c; id v = xc_get(s, key); return v ? MSG0(BOOL, v, "boolValue") : NO; }
static void xc_encode_i64(id s, SEL c, long long v, id key) { (void)c; xc_put(s, key, MSG(id, cls("NSNumber"), "numberWithLongLong:", v)); }
static long long xc_decode_i64(id s, SEL c, id key) { (void)c; id v = xc_get(s, key); return v ? MSG0(long long, v, "longLongValue") : 0; }
static void xc_encode_i32(id s, SEL c, int v, id key) { (void)c; xc_put(s, key, MSG(id, cls("NSNumber"), "numberWithInt:", v)); }
static int xc_decode_i32(id s, SEL c, id key) { (void)c; id v = xc_get(s, key); return v ? MSG0(int, v, "intValue") : 0; }
static void xc_encode_dbl(id s, SEL c, double v, id key) { (void)c; xc_put(s, key, MSG(id, cls("NSNumber"), "numberWithDouble:", v)); }
static double xc_decode_dbl(id s, SEL c, id key) { (void)c; id v = xc_get(s, key); return v ? MSG0(double, v, "doubleValue") : 0.0; }
static BOOL xc_contains(id s, SEL c, id key) { (void)c; return xc_get(s, key) != 0; }

/* ================================================================ funções */
/* NSDebug.h: com NSKeepAllocationStatistics, conta os eventos de vida dos objetos por tipo (3 a 7) */
static u64 g_alloc_events[8];
void NSRecordAllocationEvent(int eventType, id object) {
    (void)object;
    if (!NSKeepAllocationStatistics || eventType < 3 || eventType > 7) return;
    __atomic_add_fetch(&g_alloc_events[eventType], 1, __ATOMIC_RELAXED);
}
/* NSCoder.h (compatibilidade com typedstream): o próximo objeto do coder */
id NXReadNSObjectFromCoder(id decoder) { return decoder ? MSG0(id, decoder, "decodeObject") : 0; }

/* ================================================================ registro */
void cx_foundation_onda7_init(void) {
    static int done;
    if (done++) return;
    cx_class_t *k;

    if ((k = def7(&NSKeyValueSharedObserversSnapshot_c, &NSKeyValueSharedObserversSnapshot_m, "NSKeyValueSharedObserversSnapshot", "NSObject"))) {
        cx_add_method(k, "init", (void *)kv_unavailable);
        cx_add_cmethod(k, "new", (void *)kv_new_unavailable);
    }
    if ((k = def7(&NSKeyValueSharedObservers_c, &NSKeyValueSharedObservers_m, "NSKeyValueSharedObservers", "NSObject"))) {
        cx_add_method(k, "initWithObservableClass:", (void *)kvs_init);
        cx_add_method(k, "addSharedObserver:forKey:options:context:", (void *)kvs_add);
        cx_add_method(k, "snapshot", (void *)kvs_snapshot);
        cx_add_method(k, "init", (void *)kv_unavailable);
        cx_add_cmethod(k, "new", (void *)kv_new_unavailable);
    }
    cx_class_t *ob = cx_class_named("NSObject");
    if (ob && !cx_responds(ob, S("setSharedObservers:"))) cx_add_method(ob, "setSharedObservers:", (void *)obj_set_shared);

    if ((k = def7(&NSLocalizedNumberFormatRule_c, &NSLocalizedNumberFormatRule_m, "NSLocalizedNumberFormatRule", "NSObject"))) {
        cx_add_cmethod(k, "automatic", (void *)rule_automatic);
        cx_add_cmethod(k, "supportsSecureCoding", (void *)yes_c);
        cx_add_cmethod(k, "new", (void *)kv_new_unavailable);
        cx_add_method(k, "init", (void *)kv_unavailable);
        cx_add_method(k, "copyWithZone:", (void *)rule_copy);
        cx_add_method(k, "encodeWithCoder:", (void *)rule_encode);
        cx_add_method(k, "initWithCoder:", (void *)rule_decode);
        cx_add_method(k, "isEqual:", (void *)rule_eq);
        cx_add_method(k, "hash", (void *)rule_hash);
        cx_add_method(k, "description", (void *)rule_desc);
    }

    if ((k = def7(&NSMessagePort_c, &NSMessagePort_m, "NSMessagePort", "NSPort"))) {
        cx_add_method(k, "sendBeforeDate:components:from:reserved:", (void *)mp_send);
        cx_add_method(k, "sendBeforeDate:msgid:components:from:reserved:", (void *)mp_send_msgid);
    }
    if ((k = def7(&NSMessagePortNameServer_c, &NSMessagePortNameServer_m, "NSMessagePortNameServer", "NSPortNameServer"))) {
        cx_add_cmethod(k, "sharedInstance", (void *)mps_shared);
        cx_add_method(k, "portForName:", (void *)mps_port_for);
        cx_add_method(k, "portForName:host:", (void *)mps_port_for_host);
        cx_add_method(k, "registerPort:name:", (void *)mps_register);
        cx_add_method(k, "removePortForName:", (void *)mps_remove);
    }
    if ((k = def7(&NSDistantObjectRequest_c, &NSDistantObjectRequest_m, "NSDistantObjectRequest", "NSObject"))) {
        cx_add_method(k, "invocation", (void *)dor_invocation);
        cx_add_method(k, "connection", (void *)dor_connection);
        cx_add_method(k, "conversation", (void *)dor_conversation);
        cx_add_method(k, "replyWithException:", (void *)dor_reply);
    }
    if ((k = def7(&NSFileProviderService_c, &NSFileProviderService_m, "NSFileProviderService", "NSObject"))) {
        cx_add_method(k, "name", (void *)fps_name);
        cx_add_method(k, "getFileProviderConnectionWithCompletionHandler:", (void *)fps_get_conn);
    }
    def7(&NSSimpleCString_c, &NSSimpleCString_m, "NSSimpleCString", "NSString");    /* uma NSString concreta */
    if ((k = def7(&NSSpellServer_c, &NSSpellServer_m, "NSSpellServer", "NSObject"))) {
        cx_add_method(k, "delegate", (void *)ss_delegate);
        cx_add_method(k, "setDelegate:", (void *)ss_set_delegate);
        cx_add_method(k, "registerLanguage:byVendor:", (void *)ss_register);
        cx_add_method(k, "isWordInUserDictionaries:caseSensitive:", (void *)ss_in_user_dict);
        cx_add_method(k, "run", (void *)ss_run);
    }
    if ((k = def7(&NSURLHandle_c, &NSURLHandle_m, "NSURLHandle", "NSObject"))) {
        static const struct { const char *sel; void *fn; } C[] = {
            {"registerURLHandleClass:", (void *)uh_register}, {"URLHandleClassForURL:", (void *)uh_class_for},
            {"canInitWithURL:", (void *)uh_can_init}, {"cachedHandleForURL:", (void *)uh_cached},
        };
        static const struct { const char *sel; void *fn; } I[] = {
            {"initWithURL:cached:", (void *)uh_init}, {"status", (void *)uh_status}, {"failureReason", (void *)uh_reason},
            {"addClient:", (void *)uh_add_client}, {"removeClient:", (void *)uh_remove_client},
            {"loadInBackground", (void *)uh_load_bg}, {"cancelLoadInBackground", (void *)uh_cancel_bg},
            {"resourceData", (void *)uh_resource_data}, {"availableResourceData", (void *)uh_available},
            {"expectedResourceDataSize", (void *)uh_expected}, {"flushCachedData", (void *)uh_flush},
            {"backgroundLoadDidFailWithReason:", (void *)uh_bg_failed}, {"didLoadBytes:loadComplete:", (void *)uh_did_load},
            {"propertyForKey:", (void *)uh_prop}, {"propertyForKeyIfAvailable:", (void *)uh_prop},
            {"writeProperty:forKey:", (void *)uh_write_prop}, {"writeData:", (void *)uh_write_data},
            {"loadInForeground", (void *)uh_load_fg}, {"beginLoadInBackground", (void *)uh_begin_bg},
            {"endLoadInBackground", (void *)uh_end_bg},
        };
        for (size_t i = 0; i < sizeof C / sizeof C[0]; i++) cx_add_cmethod(k, C[i].sel, C[i].fn);
        for (size_t i = 0; i < sizeof I / sizeof I[0]; i++) cx_add_method(k, I[i].sel, I[i].fn);
    }
    if ((k = def7(&NSUserAutomatorTask_c, &NSUserAutomatorTask_m, "NSUserAutomatorTask", "NSUserScriptTask"))) {
        cx_add_method(k, "initWithURL:error:", (void *)uat_init);
        cx_add_method(k, "scriptURL", (void *)uat_url);
        cx_add_method(k, "variables", (void *)uat_vars);
        cx_add_method(k, "setVariables:", (void *)uat_set_vars);
        cx_add_method(k, "executeWithInput:completionHandler:", (void *)uat_exec);
        cx_add_method(k, "executeWithCompletionHandler:", (void *)uat_exec_plain);
    }
    if ((k = def7(&NSXPCCoder_c, &NSXPCCoder_m, "NSXPCCoder", "NSCoder"))) {
        static const struct { const char *sel; void *fn; } I[] = {
            {"encodeXPCObject:forKey:", (void *)xc_encode_xpc}, {"decodeXPCObjectOfType:forKey:", (void *)xc_decode_xpc},
            {"userInfo", (void *)xc_user_info}, {"setUserInfo:", (void *)xc_set_user_info},
            {"connection", (void *)xc_connection},
            {"allowsKeyedCoding", (void *)yes_c}, {"requiresSecureCoding", (void *)yes_c},
            {"encodeObject:forKey:", (void *)xc_encode_obj}, {"decodeObjectForKey:", (void *)xc_decode_obj},
            {"decodeObjectOfClass:forKey:", (void *)xc_decode_of_class},
            {"decodeObjectOfClasses:forKey:", (void *)xc_decode_of_classes},
            {"encodeBool:forKey:", (void *)xc_encode_bool}, {"decodeBoolForKey:", (void *)xc_decode_bool},
            {"encodeInt64:forKey:", (void *)xc_encode_i64}, {"decodeInt64ForKey:", (void *)xc_decode_i64},
            {"encodeInteger:forKey:", (void *)xc_encode_i64}, {"decodeIntegerForKey:", (void *)xc_decode_i64},
            {"encodeInt32:forKey:", (void *)xc_encode_i32}, {"decodeInt32ForKey:", (void *)xc_decode_i32},
            {"encodeInt:forKey:", (void *)xc_encode_i32}, {"decodeIntForKey:", (void *)xc_decode_i32},
            {"encodeDouble:forKey:", (void *)xc_encode_dbl}, {"decodeDoubleForKey:", (void *)xc_decode_dbl},
            {"containsValueForKey:", (void *)xc_contains},
        };
        for (size_t i = 0; i < sizeof I / sizeof I[0]; i++) cx_add_method(k, I[i].sel, I[i].fn);
    }
}
