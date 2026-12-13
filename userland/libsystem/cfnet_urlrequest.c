/*
 * mOS libSystem — a camada CF do sistema de URL do CFNetwork (CFURLRequest.h, CFURLResponse.h, CFHTTPCookieStorage.h,
 * CFURLCache.h e as SPI _CFURLStorageSession / _CFNetwork* que motores web usam). No macOS esses tipos CF ficam por
 * baixo do NSURLRequest, NSURLResponse, NSHTTPCookieStorage e NSURLCache; no mOS a implementação é a do lado ObjC
 * (foundation_more.c, nsurlsession.c), então o CFURLRequestRef é o próprio NSURLRequest (e assim por diante) e estas
 * funções mandam a mensagem equivalente. O que não tem equivalente:
 *   - prioridade do pedido, propriedades de protocolo e o MIME trocado à mão ficam num objeto associado;
 *   - CFHTTPCookieStorageCreateFromFile não lê o arquivo (o formato do mOS não é o binarycookies): devolve um
 *     depósito privado, em memória, com a cópia dos cookies do depósito de origem se houver;
 *   - a sessão de armazenamento (_CFURLStorageSession) é um par depósito privado + cache em memória;
 *   - o cache nunca vira arquivo mapeado, então o bloco de "virou arquivo" não roda;
 *   - não há contexto de certificado SSL na resposta nem diretório de cache em disco (NULL).
 */
#include "foundation.h"
#include "libc.h"
#include "mnet.h"

id objc_retain(id o);
void objc_release(id o);
void objc_setAssociatedObject(id o, const void *k, id v, u64 policy);
id objc_getAssociatedObject(id o, const void *k);
id CFHTTPMessageCreateResponse(void *alloc, long status, id desc, id version);
void CFHTTPMessageSetHeaderFieldValue(id msg, id name, id value);
extern const void *kCFHTTPVersion1_1;
#define ASSOC_RETAIN 1

static id cls(const char *n) { return (id)(void *)cx_class_named(n); }
static const char *cs(id o) { return o && cx_is_str(o) ? cx_cstr(o) : 0; }
static id retain(id o) { return o ? objc_retain(o) : 0; }
static int responds(id o, const char *sel) { return o && MSG(BOOL, o, "respondsToSelector:", sel_registerName(sel)); }
static id num(long v) { return MSG(id, cls("NSNumber"), "numberWithLong:", v); }

/* ---------------------------------------------------------------- CFURLRequest */
static char k_priority, k_protoprops, k_mime, k_http;
id CFURLRequestCreateMutableCopy(void *alloc, id req) { (void)alloc; return req ? MSG0(id, req, "mutableCopy") : 0; }
/* CFURLRequestPriority: 0 é o padrão quando ninguém pediu outra */
long CFURLRequestGetRequestPriority(id req) {
    id n = req ? objc_getAssociatedObject(req, &k_priority) : 0;
    return n ? MSG0(long, n, "longValue") : 0;
}
void CFURLRequestSetRequestPriority(id req, long p) { if (req) objc_setAssociatedObject(req, &k_priority, num(p), ASSOC_RETAIN); }
void CFURLRequestSetHTTPRequestBody(id req, id data) { if (responds(req, "setHTTPBody:")) MSG(void, req, "setHTTPBody:", data); }
void CFURLRequestSetHTTPRequestBodyStream(id req, id stream) { if (responds(req, "setHTTPBodyStream:")) MSG(void, req, "setHTTPBodyStream:", stream); }
void CFURLRequestSetShouldPipelineHTTP(id req, unsigned char pipeline, unsigned char pipeline_post) {
    (void)pipeline_post;
    if (responds(req, "setHTTPShouldUsePipelining:")) MSG(void, req, "setHTTPShouldUsePipelining:", (BOOL)(pipeline != 0));
}
/* as propriedades de protocolo vão para o NSURLProtocol (propertyForKey:inRequest: as lê) */
void _CFURLRequestSetProtocolProperty(id req, id key, id value) {
    if (!req || !key) return;
    id proto = cls("NSURLProtocol");
    if (value && proto && responds(req, "setHTTPMethod:")) { MSG(void, proto, "setProperty:forKey:inRequest:", value, key, req); return; }
    id d = objc_getAssociatedObject(req, &k_protoprops);
    if (!d) { d = MSG0(id, cls("NSMutableDictionary"), "dictionary"); objc_setAssociatedObject(req, &k_protoprops, d, ASSOC_RETAIN); }
    if (value) MSG(void, d, "setObject:forKey:", value, key); else MSG(void, d, "removeObjectForKey:", key);
}
/* o mOS tem um depósito de cookies e um cache por sessão de URL, não por pedido */
void _CFURLRequestSetStorageSession(id req, id session) { (void)req; (void)session; }

/* ---------------------------------------------------------------- CFURLResponse */
id CFURLResponseGetURL(id resp) { return responds(resp, "URL") ? MSG0(id, resp, "URL") : 0; }
id CFURLResponseGetMIMEType(id resp) {
    if (!resp) return 0;
    id m = objc_getAssociatedObject(resp, &k_mime);
    return m ? m : responds(resp, "MIMEType") ? MSG0(id, resp, "MIMEType") : 0;
}
void CFURLResponseSetMIMEType(id resp, id mime) { if (resp) objc_setAssociatedObject(resp, &k_mime, mime ? MSG0(id, mime, "copy") : 0, ASSOC_RETAIN); }
/* a mensagem HTTP da resposta (status, versão 1.1 e os cabeçalhos), feita uma vez e guardada com a resposta */
id CFURLResponseGetHTTPResponse(id resp) {
    if (!responds(resp, "statusCode")) return 0;
    id m = objc_getAssociatedObject(resp, &k_http);
    if (m) return m;
    m = CFHTTPMessageCreateResponse(0, MSG0(long, resp, "statusCode"), 0, (id)kCFHTTPVersion1_1);
    if (!m) return 0;
    id h = responds(resp, "allHeaderFields") ? MSG0(id, resp, "allHeaderFields") : 0;
    id keys = h ? MSG0(id, h, "allKeys") : 0;
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        CFHTTPMessageSetHeaderFieldValue(m, k, MSG(id, h, "objectForKey:", k));
    }
    objc_setAssociatedObject(resp, &k_http, m, ASSOC_RETAIN);
    objc_release(m);
    return m;
}
void *_CFURLResponseGetSSLCertificateContext(id resp) { (void)resp; return 0; }

/* ---------------------------------------------------------------- CFHTTPCookieStorage */
static id cookie_shared(void) { return MSG0(id, cls("NSHTTPCookieStorage"), "sharedHTTPCookieStorage"); }
/* depósito privado em memória: o mesmo de uma sessão efêmera */
static id cookie_private(void) {
    id cfg = MSG0(id, cls("NSURLSessionConfiguration"), "ephemeralSessionConfiguration");
    return cfg ? MSG0(id, cfg, "HTTPCookieStorage") : 0;
}
id _CFHTTPCookieStorageGetDefault(void *alloc) { (void)alloc; return cookie_shared(); }
id CFHTTPCookieStorageCopyCookies(id st) { return st ? retain(MSG0(id, st, "cookies")) : 0; }
id CFHTTPCookieStorageCreateFromFile(void *alloc, id url, id from) {
    (void)alloc; (void)url;
    id st = cookie_private();
    if (!st) return 0;
    id src = from ? MSG0(id, from, "cookies") : 0;
    u64 n = src ? MSG0(u64, src, "count") : 0;
    for (u64 i = 0; i < n; i++) { id ck = MSG(id, src, "objectAtIndex:", i); MSG(void, st, "setCookie:", ck); }
    return retain(st);
}
/* a identidade só distingue o depósito compartilhado; qualquer outro volta como um privado novo */
id CFHTTPCookieStorageCreateIdentifyingData(void *alloc, id st) {
    (void)alloc;
    const char *t = st && st == cookie_shared() ? "mos-cookies:shared" : "mos-cookies:private";
    return retain(MSG(id, cls("NSData"), "dataWithBytes:length:", t, (u64)strlen(t)));
}
id CFHTTPCookieStorageCreateFromIdentifyingData(void *alloc, id data) {
    (void)alloc;
    const char *p = data ? MSG0(const char *, data, "bytes") : 0;
    u64 n = data ? MSG0(u64, data, "length") : 0;
    if (p && n == 18 && !memcmp(p, "mos-cookies:shared", 18)) return retain(cookie_shared());
    return retain(cookie_private());
}
void CFHTTPCookieStorageDeleteCookie(id st, id cookie) { if (st && cookie) MSG(void, st, "deleteCookie:", cookie); }
void CFHTTPCookieStorageDeleteAllCookies(id st) {
    id all = st ? MSG0(id, st, "cookies") : 0;
    u64 n = all ? MSG0(u64, all, "count") : 0;
    for (u64 i = 0; i < n; i++) { id ck = MSG(id, all, "objectAtIndex:", i); MSG(void, st, "deleteCookie:", ck); }
}
long CFHTTPCookieStorageGetCookieAcceptPolicy(id st) { return st ? MSG0(long, st, "cookieAcceptPolicy") : 0; }
void CFHTTPCookieStorageSetCookieAcceptPolicy(id st, long p) { if (st) MSG(void, st, "setCookieAcceptPolicy:", (u64)p); }
/* a notificação de mudança sai pelo NSNotificationCenter; o run loop não muda nada */
void CFHTTPCookieStorageScheduleWithRunLoop(id st, id rl, id mode) { (void)st; (void)rl; (void)mode; }
void CFHTTPCookieStorageUnscheduleFromRunLoop(id st, id rl, id mode) { (void)st; (void)rl; (void)mode; }

/* ---------------------------------------------------------------- CFURLCache */
id CFURLCacheCopySharedURLCache(void) { return retain(MSG0(id, cls("NSURLCache"), "sharedURLCache")); }
id CFURLCacheCopyResponseForRequest(id cache, id req) { return cache && req ? retain(MSG(id, cache, "cachedResponseForRequest:", req)) : 0; }
long CFURLCacheMemoryCapacity(id cache) { return cache ? MSG0(long, cache, "memoryCapacity") : 0; }
long CFURLCacheDiskCapacity(id cache) { return cache ? MSG0(long, cache, "diskCapacity") : 0; }
void CFURLCacheSetMemoryCapacity(id cache, long v) { if (cache) MSG(void, cache, "setMemoryCapacity:", (u64)(v < 0 ? 0 : v)); }
void CFURLCacheSetDiskCapacity(id cache, long v) { if (cache) MSG(void, cache, "setDiskCapacity:", (u64)(v < 0 ? 0 : v)); }
void *_CFURLCacheCopyCacheDirectory(id cache) { (void)cache; return 0; }
id _CFCachedURLResponseGetMemMappedData(id cached) { return responds(cached, "data") ? MSG0(id, cached, "data") : 0; }
void _CFCachedURLResponseSetBecameFileBackedCallBackBlock(id cached, void *block, void *queue) { (void)cached; (void)block; (void)queue; }

/* ---------------------------------------------------------------- _CFURLStorageSession: depósito privado + cache */
static char k_st_cookies, k_st_cache;
id _CFURLStorageSessionCreate(void *alloc, id ident, id props) {
    (void)alloc; (void)ident; (void)props;
    id s = MSG0(id, MSG0(id, cls("NSObject"), "alloc"), "init");
    if (!s) return 0;
    objc_setAssociatedObject(s, &k_st_cookies, cookie_private(), ASSOC_RETAIN);
    id cache = MSG(id, MSG0(id, cls("NSURLCache"), "alloc"), "initWithMemoryCapacity:diskCapacity:diskPath:", (u64)(4u << 20), (u64)0, (id)0);
    objc_setAssociatedObject(s, &k_st_cache, cache, ASSOC_RETAIN);
    if (cache) objc_release(cache);
    return s;
}
id _CFURLStorageSessionCopyCookieStorage(void *alloc, id s) { (void)alloc; return s ? retain(objc_getAssociatedObject(s, &k_st_cookies)) : 0; }
id _CFURLStorageSessionCopyCache(void *alloc, id s) { (void)alloc; return s ? retain(objc_getAssociatedObject(s, &k_st_cache)) : 0; }
void _CFURLStorageSessionDisableCache(id s) {
    id cache = s ? objc_getAssociatedObject(s, &k_st_cache) : 0;
    if (!cache) return;
    MSG0(void, cache, "removeAllCachedResponses");
    MSG(void, cache, "setMemoryCapacity:", (u64)0);
    MSG(void, cache, "setDiskCapacity:", (u64)0);
}

/* ---------------------------------------------------------------- _CFNetwork* */
static id g_ats;
static unsigned g_ats_lock;
void os_unfair_lock_lock(void *l);
void os_unfair_lock_unlock(void *l);
/* o dicionário de ATS fica guardado e volta igual: o mOS não aplica a política do ATS */
unsigned char _CFNetworkSetATSContext(id ctx) {
    os_unfair_lock_lock(&g_ats_lock);
    id o = g_ats; g_ats = retain(ctx);
    os_unfair_lock_unlock(&g_ats_lock);
    if (o) objc_release(o);
    return 1;
}
id _CFNetworkCopyATSContext(void) {
    os_unfair_lock_lock(&g_ats_lock);
    id v = retain(g_ats);
    os_unfair_lock_unlock(&g_ats_lock);
    return v;
}
/* limites do cache de conexões HTTP (WebKit: total e por host); o transporte do mOS tem os próprios */
static long g_conn_limits[8] = {0, 6, 6, 6, 6, 6, 6, 6};
long _CFNetworkHTTPConnectionCacheGetLimit(int which) { return which >= 0 && which < 8 ? g_conn_limits[which] : 0; }
void _CFNetworkHTTPConnectionCacheSetLimit(int which, long v) { if (which >= 0 && which < 8) g_conn_limits[which] = v; }
/* o mOS não tem a lista HSTS pré-carregada nem guarda os cabeçalhos Strict-Transport-Security por sessão */
unsigned char _CFNetworkIsKnownHSTSHostWithSession(id url, id session) { (void)url; (void)session; return 0; }
void _CFURLConnectionSetFrameworkStubs(const void *stubs) { (void)stubs; }
/* domínio de topo = sufixo público conhecido (a Public Suffix List do mnet_cookie.c) */
unsigned char _CFHostIsDomainTopLevel(id domain) {
    const char *d = cs(domain);
    if (!d || !*d) return 0;
    if (*d == '.') d++;
    return mnet_public_suffix(d) ? 1 : 0;
}
