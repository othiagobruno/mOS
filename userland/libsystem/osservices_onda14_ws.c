/*
 * mOS libSystem — OSServices: o WebServicesCore (WSMethodInvocation.h, WSProtocolHandler.h, WSTypes.h). API antiga
 * (deprecated desde o 10.8) mas ainda exportada pelo CoreServices do macOS.
 *
 *   - serialização XML-RPC e SOAP (1999 e 2001) com o mesmo texto que o macOS gera: indentação, tipos xsi:type,
 *     datas (CFAbsoluteTime em UTC, sem a fração), base64, arrays SOAP-ENC, nomes anon0.. no XML-RPC e item_N nos
 *     arrays SOAP, conferidos contra o WebServicesCore do macOS 27 num programa de teste no host;
 *   - leitura das respostas e dos pedidos pelo CFXMLTree (cf_onda6_xml.c), com os dicionários do macOS: "/Result",
 *     "/FaultCode", "/FaultString", "/FaultExtra", "/kWSResultIsFault", "/WSMethodName", "/WSMethodParameters",
 *     "/WSMethodParameterOrder", "/WSTextEncoding", "/WSSOAPMethodNamespaceURI". XML inválido vira a mesma falha do
 *     macOS: código errWSTransportError, texto kWSNetworkStreamFaultString e extra {domain -1, error errWSParseError};
 *   - a chamada de rede (WSMethodInvocationInvoke) por POST HTTP com o CFReadStreamCreateForHTTPRequest do mOS
 *     (cfhttp.c): o erro de rede volta como no macOS (FaultExtra com domain/error do CFStreamError, msg "Stream
 *     Error"), kWSMethodInvocationTimeoutValue vira errWSTimeoutError, e kWSHTTPResponseMessage vai no resultado;
 *   - a forma assíncrona (ScheduleWithRunLoop): um fio faz a chamada e uma fonte versão 0 do CFRunLoop entrega o
 *     resultado ao callback no fio do run loop; Unschedule cancela sem chamar o callback, como no header.
 * Diferenças conhecidas, de propósito: WSMethodInvocationCreateFromSerialization do macOS 27 devolve NULL até para o
 * que o próprio CopySerialization gerou; aqui ele refaz a invocação (o contrato documentado). WSGetWSTypeIDFromCFType
 * com NULL derruba o processo no macOS; aqui devolve eWSUnknownType. Dicionário sem kWSRecordType num parâmetro SOAP
 * fica fora da mensagem, como no macOS.
 * Os documentos saem com fim de linha CRLF, como os do macOS.
 * Código próprio. As chaves kWS* públicas estão em osservices_chaves_sdk.c.
 */
#include "foundation.h"
#include "libc.h"

int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
size_t strcspn(const char *s, const char *rej);
id objc_retain(id o);
void objc_release(id o);
id object_dispose(id o);
void os_unfair_lock_lock(void *l);
void os_unfair_lock_unlock(void *l);
int pthread_create(unsigned long *t, void *attr, void *(*fn)(void *), void *arg);
int pthread_detach(unsigned long t);

/* ---- CoreFoundation / CFNetwork usados (libSystem) */
typedef struct { long domain; int error; } ws_serr_t;          /* CFStreamError */
void CFRelease(id o);
id CFRetain(id o);
u64 CFGetTypeID(id o);
u8 CFEqual(id a, id b);
u64 CFStringGetTypeID(void);
u64 CFNumberGetTypeID(void);
u64 CFBooleanGetTypeID(void);
u64 CFDateGetTypeID(void);
u64 CFDataGetTypeID(void);
u64 CFArrayGetTypeID(void);
u64 CFDictionaryGetTypeID(void);
u64 CFNullGetTypeID(void);
u64 CFURLGetTypeID(void);
extern id kCFNull, kCFBooleanTrue, kCFBooleanFalse;
extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[], kCFTypeArrayCallBacks[];
long CFStringGetLength(id s);
u8 CFStringGetCString(id s, char *buf, long size, u32 enc);
id CFStringCreateWithBytes(void *alloc, const u8 *b, long n, u32 enc, u8 ext);
id CFNumberCreate(void *alloc, long type, const void *p);
u8 CFNumberGetValue(id n, long type, void *out);
u8 CFNumberIsFloatType(id n);
u8 CFBooleanGetValue(id b);
id CFDateCreate(void *alloc, double t);
double CFDateGetAbsoluteTime(id d);
id CFDataCreate(void *alloc, const u8 *b, long n);
id CFDataCreateMutable(void *alloc, long cap);
void CFDataAppendBytes(id d, const u8 *b, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id a, id v);
long CFArrayGetCount(id a);
id CFArrayGetValueAtIndex(id a, long i);
id CFArrayCreateCopy(void *alloc, id a);
id CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
id CFDictionaryCreateMutableCopy(void *alloc, long cap, id d);
id CFDictionaryCreateCopy(void *alloc, id d);
void CFDictionarySetValue(id d, id k, id v);
void CFDictionaryRemoveValue(id d, id k);
id CFDictionaryGetValue(id d, id k);
long CFDictionaryGetCount(id d);
void CFDictionaryGetKeysAndValues(id d, id *keys, id *vals);
id CFURLCreateWithString(void *alloc, id s, id base);
id CFURLGetString(id url);
id CFPropertyListCreateData(void *alloc, id plist, long format, unsigned long opt, id *err);
id CFPropertyListCreateWithData(void *alloc, id data, unsigned long opt, long *fmt, id *err);
id CFXMLTreeCreateFromDataWithError(void *alloc, id xmlData, id dataSource, u64 parseOptions, long versionOfNodes, id *errorDict);
id CFXMLTreeGetNode(id tree);
long CFXMLNodeGetTypeCode(id node);
id CFXMLNodeGetString(id node);
const void *CFXMLNodeGetInfoPtr(id node);
long CFTreeGetChildCount(id t);
id CFTreeGetChildAtIndex(id t, long i);
extern const void *kCFXMLTreeErrorDescription, *kCFXMLTreeErrorLineNumber, *kCFXMLTreeErrorLocation, *kCFXMLTreeErrorStatusCode;
id CFHTTPMessageCreateRequest(void *alloc, id method, id url, id version);
id CFHTTPMessageCreateCopy(void *alloc, id msg);
void CFHTTPMessageSetBody(id msg, id data);
void CFHTTPMessageSetHeaderFieldValue(id msg, id name, id value);
id CFReadStreamCreateForHTTPRequest(void *alloc, id request);
u8 CFReadStreamSetProperty(id s, id key, id v);
id CFReadStreamCopyProperty(id s, id key);
u8 CFReadStreamOpen(id s);
long CFReadStreamRead(id s, u8 *buf, long n);
u8 CFReadStreamHasBytesAvailable(id s);
long CFReadStreamGetStatus(id s);
ws_serr_t CFReadStreamGetError(id s);
void CFReadStreamClose(id s);
extern const void *kCFStreamPropertyHTTPResponseHeader, *kCFStreamPropertyHTTPShouldAutoredirect,
                  *kCFStreamPropertyHTTPProxy, *kCFStreamPropertyHTTPProxyHost, *kCFStreamPropertyHTTPProxyPort;
typedef struct {   /* CFRunLoopSourceContext (versão 0) */
    long version; void *info; const void *(*retain)(const void *); void (*release)(const void *);
    void *copyDescription, *equal, *hash;
    void (*schedule)(void *info, void *rl, void *mode); void (*cancel)(void *info, void *rl, void *mode);
    void (*perform)(void *info);
} ws_src_ctx_t;
void *CFRunLoopSourceCreate(void *alloc, long order, ws_src_ctx_t *ctx);
void CFRunLoopSourceSignal(void *s);
void CFRunLoopSourceInvalidate(void *s);
void CFRunLoopAddSource(void *rl, void *s, id mode);
void CFRunLoopRemoveSource(void *rl, void *s, id mode);
void CFRunLoopWakeUp(void *rl);
double CFAbsoluteTimeGetCurrent(void);

/* ---- chaves públicas (osservices_chaves_sdk.c) */
extern const void *kWSMethodInvocationResult, *kWSFaultString, *kWSFaultCode, *kWSFaultExtra, *kWSNetworkStreamFaultString,
    *kWSStreamErrorMessage, *kWSStreamErrorDomain, *kWSStreamErrorError, *kWSHTTPMessage, *kWSHTTPResponseMessage,
    *kWSHTTPExtraHeaders, *kWSHTTPVersion, *kWSHTTPProxy, *kWSHTTPFollowsRedirects, *kWSDebugOutgoingHeaders,
    *kWSDebugOutgoingBody, *kWSDebugIncomingHeaders, *kWSDebugIncomingBody, *kWSSOAPBodyEncodingStyle,
    *kWSSOAPMethodNamespaceURI, *kWSSOAPStyleDoc, *kWSSOAPStyleRPC, *kWSSOAPMessageHeaders, *kWSRecordParameterOrder,
    *kWSRecordNamespaceURI, *kWSRecordType, *kWSMethodInvocationResultParameterName, *kWSMethodInvocationTimeoutValue,
    *kWSXMLRPCProtocol, *kWSSOAP1999Protocol, *kWSSOAP2001Protocol;
#define KS(k) ((id)(k))

/* chaves privadas que o macOS põe nos dicionários (WSProtocolHandler.h define as três primeiras por CFSTR) */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } ws_cfk_t;
#define WK(var, text) static ws_cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; static const void *var = &var##_s;
WK(kMethodName, "/WSMethodName")
WK(kMethodParameters, "/WSMethodParameters")
WK(kMethodParameterOrder, "/WSMethodParameterOrder")
WK(kTextEncoding, "/WSTextEncoding")
WK(kResultIsFault, "/kWSResultIsFault")
WK(kSerMethodName, "MethodName")
WK(kSerParamOrder, "ParamOrder")
WK(kSerParamValues, "ParamValues")
WK(kSerProperties, "Properties")
WK(kSerProtocolType, "ProtocolType")
WK(kSerServiceURL, "ServiceURL")

#define UTF8 0x08000100u
#define CF_EPOCH 978307200LL
enum { errWSInternalError = -65793, errWSTransportError = -65794, errWSParseError = -65795, errWSTimeoutError = -65796 };
enum { eWSUnknownType = 0, eWSNullType, eWSBooleanType, eWSIntegerType, eWSDoubleType, eWSStringType, eWSDateType,
       eWSDataType, eWSArrayType, eWSDictionaryType };
enum { P_XMLRPC = 1, P_SOAP1999, P_SOAP2001 };
enum { NT_ELEM = 2, NT_TEXT = 6, NT_CDATA = 7, NT_ENTREF = 10, NT_WS = 12 };   /* CFXMLNodeTypeCode */
#define TID_INVOCATION 0x57530001
#define TID_HANDLER    0x57530002

/* ======================================================================== utilidades */
typedef struct { char *p; size_t n, cap; int bad; } sb_t;
static void sb_putn(sb_t *b, const char *s, size_t n) {
    if (b->bad) return;
    if (b->n + n + 1 > b->cap) {
        size_t c = b->cap ? b->cap : 1024;
        while (c < b->n + n + 1) c *= 2;
        char *q = realloc(b->p, c);
        if (!q) { b->bad = 1; return; }
        b->p = q; b->cap = c;
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
    b->p[b->n] = 0;
}
static void sb_puts(sb_t *b, const char *s) { sb_putn(b, s, strlen(s)); }
static void sb_fmt(sb_t *b, const char *fmt, ...) {
    char t[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(t, sizeof t, fmt, ap);
    va_end(ap);
    if (n > 0) sb_putn(b, t, (size_t)n < sizeof t ? (size_t)n : sizeof t - 1);
}
static void sb_ind(sb_t *b, int n) { while (n-- > 0) sb_putn(b, " ", 1); }
static id sb_data(sb_t *b) { return b->bad ? 0 : CFDataCreate(0, (const u8 *)(b->p ? b->p : ""), (long)b->n); }

static id str(const char *s) { return CFStringCreateWithBytes(0, (const u8 *)s, (long)strlen(s), UTF8, 0); }
/* texto UTF-8 de um CFString, alocado (vazio para o que não for string) */
static char *utf(id s) {
    if (!s || CFGetTypeID(s) != CFStringGetTypeID()) return strdup("");
    long cap = CFStringGetLength(s) * 4 + 1;
    char *b = malloc((size_t)cap);
    if (b && !CFStringGetCString(s, b, cap, UTF8)) b[0] = 0;
    return b;
}
static id num_i(long long v) { return CFNumberCreate(0, 11, &v); }          /* kCFNumberLongLongType */
static id num_i32(int v) { return CFNumberCreate(0, 3, &v); }               /* kCFNumberSInt32Type */
static id num_d(double v) { return CFNumberCreate(0, 13, &v); }             /* kCFNumberDoubleType */
static id mdict(void) { return CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks); }
static id marr(void) { return CFArrayCreateMutable(0, 0, kCFTypeArrayCallBacks); }
static void dset(id d, const void *k, id v) { if (d && k && v) CFDictionarySetValue(d, (id)k, v); }
static void dset_own(id d, const void *k, id v) { if (v) { dset(d, k, v); CFRelease(v); } }
static void rel(id o) { if (o) CFRelease(o); }
static int is(id o, u64 tid) { return o && CFGetTypeID(o) == tid; }
static int ceq(const char *a, const char *b) { return a && b && !strcmp(a, b); }

/* texto com os escapes do macOS: & < > e tudo fora do ASCII como &#xHHHH; */
static void sb_esc(sb_t *b, const char *s) {
    const u8 *p = (const u8 *)s;
    while (*p) {
        u32 c = *p;
        int n = 1;
        if (c >= 0xf0 && p[1] && p[2] && p[3]) { c = ((c & 7) << 18) | ((p[1] & 63u) << 12) | ((p[2] & 63u) << 6) | (p[3] & 63u); n = 4; }
        else if (c >= 0xe0 && p[1] && p[2]) { c = ((c & 15) << 12) | ((p[1] & 63u) << 6) | (p[2] & 63u); n = 3; }
        else if (c >= 0xc0 && p[1]) { c = ((c & 31) << 6) | (p[1] & 63u); n = 2; }
        if (c == '&') sb_puts(b, "&amp;");
        else if (c == '<') sb_puts(b, "&lt;");
        else if (c == '>') sb_puts(b, "&gt;");
        else if (c >= 0x80) sb_fmt(b, "&#x%04X;", c);
        else sb_putn(b, (const char *)p, 1);
        p += n;
    }
}
static void sb_esc_cf(sb_t *b, id s) { char *t = utf(s); if (t) { sb_esc(b, t); free(t); } }

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void sb_b64(sb_t *b, const u8 *p, long n) {
    for (long i = 0; i < n; i += 3) {
        u32 v = (u32)p[i] << 16 | (i + 1 < n ? (u32)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
        char o[4] = {B64[v >> 18 & 63], B64[v >> 12 & 63], i + 1 < n ? B64[v >> 6 & 63] : '=', i + 2 < n ? B64[v & 63] : '='};
        sb_putn(b, o, 4);
    }
}
static id b64_decode(const char *s) {
    id d = CFDataCreateMutable(0, 0);
    u32 acc = 0;
    int bits = 0;
    for (; *s; s++) {
        const char *q = *s == '=' ? 0 : strchr(B64, *s);
        if (!q || !*s) continue;                       /* espaço, quebra de linha e '=' não contam */
        acc = acc << 6 | (u32)(q - B64);
        bits += 6;
        if (bits >= 8) { bits -= 8; u8 c = (u8)(acc >> bits); CFDataAppendBytes(d, &c, 1); }
    }
    return d;
}

/* data civil (UTC) de segundos Unix; e o contrário */
static void civil(long long t, int *y, int *mo, int *d, int *h, int *mi, int *s) {
    long long days = t / 86400, r = t % 86400;
    if (r < 0) { r += 86400; days--; }
    *h = (int)(r / 3600); *mi = (int)(r / 60 % 60); *s = (int)(r % 60);
    days += 719468;
    long long era = (days >= 0 ? days : days - 146096) / 146097;
    long long doe = days - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *mo = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*mo <= 2));
}
static long long from_civil(int y, int m, int d) {
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (era * 146097 + doe - 719468) * 86400;
}
static void sb_date(sb_t *b, id date, int iso_dashes) {
    double at = CFDateGetAbsoluteTime(date);
    long long t = (long long)at;
    if ((double)t > at) t--;                           /* a fração sai fora, como no macOS */
    int y, mo, d, h, mi, s;
    civil(t + CF_EPOCH, &y, &mo, &d, &h, &mi, &s);
    if (iso_dashes) sb_fmt(b, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, mo, d, h, mi, s);
    else sb_fmt(b, "%04d%02d%02dT%02d:%02d:%02dZ", y, mo, d, h, mi, s);
}
/* "20010102T00:00:00Z", "2001-01-02T00:00:00.5+02:00" */
static id parse_date(const char *s) {
    int v[6] = {0}, k = 0;
    const char *p = s;
    while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') p++;
    int lens[6] = {4, 2, 2, 2, 2, 2};
    for (; k < 6; k++) {
        while (*p == '-' || *p == ':' || *p == 'T' || *p == 't') p++;
        int n = 0, x = 0;
        while (n < lens[k] && *p >= '0' && *p <= '9') { x = x * 10 + (*p++ - '0'); n++; }
        if (!n) break;
        v[k] = x;
    }
    if (k < 3) return 0;
    double frac = 0;
    if (*p == '.') { p++; double f = 0.1; while (*p >= '0' && *p <= '9') { frac += (*p++ - '0') * f; f /= 10; } }
    long long off = 0;
    if (*p == '+' || *p == '-') {
        int sg = *p++ == '-' ? -1 : 1, hh = 0, mm = 0;
        for (int i = 0; i < 2 && *p >= '0' && *p <= '9'; i++) hh = hh * 10 + (*p++ - '0');
        if (*p == ':') p++;
        for (int i = 0; i < 2 && *p >= '0' && *p <= '9'; i++) mm = mm * 10 + (*p++ - '0');
        off = sg * (hh * 3600LL + mm * 60LL);
    }
    long long t = from_civil(v[0], v[1] ? v[1] : 1, v[2] ? v[2] : 1) + v[3] * 3600LL + v[4] * 60LL + v[5] - off;
    return CFDateCreate(0, (double)(t - CF_EPOCH) + frac);
}
static void sb_double(sb_t *b, double d) {
    char t[64];
    snprintf(t, sizeof t, "%.15g", d);
    if (strtod(t, 0) != d) snprintf(t, sizeof t, "%.17g", d);
    sb_puts(b, t);
}

/* ======================================================================== contexto do cliente e overrides */
typedef struct {
    long version; void *info;
    void *(*retain)(void *); void (*release)(void *); id (*copyDescription)(void *);
} ws_ctx_t;                                                    /* WSClientContext */
static void ctx_take(ws_ctx_t *dst, const ws_ctx_t *src) {
    if (src) { *dst = *src; if (dst->retain && dst->info) dst->info = dst->retain(dst->info); }
    else memset(dst, 0, sizeof *dst);
}
static void ctx_drop(ws_ctx_t *c) { if (c->release && c->info) c->release(c->info); memset(c, 0, sizeof *c); }

typedef struct ovr {
    u64 tid; id ns, name; void *proc; ws_ctx_t ctx; struct ovr *next;
} ovr_t;
static void ovr_free(ovr_t *o) {
    while (o) { ovr_t *n = o->next; ctx_drop(&o->ctx); rel(o->ns); rel(o->name); free(o); o = n; }
}

/* o motor: protocolo, estilo e overrides de quem chama (a invocação ou o handler, passado de volta às procs) */
typedef struct {
    int proto, doc;
    ovr_t *ser, *deser;
    id owner;
    id nsuri;           /* kWSSOAPMethodNamespaceURI */
    id headers;         /* kWSSOAPMessageHeaders */
} eng_t;

static int proto_of(id p) {
    if (!p || !is(p, CFStringGetTypeID())) return 0;
    if (CFEqual(p, KS(kWSXMLRPCProtocol))) return P_XMLRPC;
    if (CFEqual(p, KS(kWSSOAP1999Protocol))) return P_SOAP1999;
    if (CFEqual(p, KS(kWSSOAP2001Protocol))) return P_SOAP2001;
    return 0;
}
static id proto_name(int p) {
    return KS(p == P_XMLRPC ? kWSXMLRPCProtocol : p == P_SOAP1999 ? kWSSOAP1999Protocol : kWSSOAP2001Protocol);
}

/* fragmento de um override de serialização (NULL: o serializador padrão) */
static char *ser_override(eng_t *e, id v) {
    for (ovr_t *o = e->ser; o; o = o->next)
        if (o->tid == CFGetTypeID(v)) {
            id (*fn)(id, id, void *) = (id (*)(id, id, void *))o->proc;
            id s = fn(e->owner, v, o->ctx.info);
            if (s) { char *t = utf(s); CFRelease(s); return t; }
        }
    return 0;
}

/* ======================================================================== serialização XML-RPC */
static void x_value(eng_t *e, sb_t *b, id v, int ind);
static void x_content(eng_t *e, sb_t *b, id v, int c) {
    char *ov = ser_override(e, v);
    if (ov) { sb_ind(b, c); sb_puts(b, ov); sb_puts(b, "\r\n"); free(ov); return; }
    sb_ind(b, c);
    if (is(v, CFBooleanGetTypeID())) sb_fmt(b, "<boolean>%d</boolean>\r\n", CFBooleanGetValue(v) ? 1 : 0);
    else if (is(v, CFNumberGetTypeID())) {
        if (CFNumberIsFloatType(v)) { double d = 0; CFNumberGetValue(v, 13, &d); sb_puts(b, "<double>"); sb_double(b, d); sb_puts(b, "</double>\r\n"); }
        else {
            long long i = 0;
            CFNumberGetValue(v, 11, &i);
            if (i >= -2147483648LL && i <= 2147483647LL) sb_fmt(b, "<i4>%lld</i4>\r\n", i);
            else { sb_puts(b, "<double>"); sb_double(b, (double)i); sb_puts(b, "</double>\r\n"); }   /* XML-RPC não tem i8 */
        }
    } else if (is(v, CFStringGetTypeID())) { sb_puts(b, "<string>"); sb_esc_cf(b, v); sb_puts(b, "</string>\r\n"); }
    else if (is(v, CFDateGetTypeID())) { sb_puts(b, "<dateTime.iso8601>"); sb_date(b, v, 0); sb_puts(b, "</dateTime.iso8601>\r\n"); }
    else if (is(v, CFDataGetTypeID())) {
        sb_puts(b, "<base64>\r\n\t\t\t\t");
        sb_b64(b, CFDataGetBytePtr(v), CFDataGetLength(v));
        sb_puts(b, "\r\n");
        sb_ind(b, c);
        sb_puts(b, "</base64>\r\n");
    } else if (is(v, CFArrayGetTypeID())) {
        sb_puts(b, "<array>\r\n");
        sb_ind(b, c + 2); sb_puts(b, "<data>\r\n");
        for (long i = 0; i < CFArrayGetCount(v); i++) x_value(e, b, CFArrayGetValueAtIndex(v, i), c + 4);
        sb_ind(b, c + 2); sb_puts(b, "</data>\r\n");
        sb_ind(b, c); sb_puts(b, "</array>\r\n");
    } else if (is(v, CFDictionaryGetTypeID())) {
        sb_puts(b, "<struct>\r\n");
        id order = CFDictionaryGetValue(v, KS(kWSRecordParameterOrder));
        long n = CFDictionaryGetCount(v);
        id *ks = calloc((size_t)(n ? n : 1), sizeof(id)), *vs = calloc((size_t)(n ? n : 1), sizeof(id));
        if (order && is(order, CFArrayGetTypeID())) {
            n = CFArrayGetCount(order);
            id *k2 = realloc(ks, (size_t)(n ? n : 1) * sizeof(id)), *v2 = realloc(vs, (size_t)(n ? n : 1) * sizeof(id));
            ks = k2; vs = v2;
            for (long i = 0; ks && vs && i < n; i++) { ks[i] = CFArrayGetValueAtIndex(order, i); vs[i] = CFDictionaryGetValue(v, ks[i]); }
        } else if (ks && vs) CFDictionaryGetKeysAndValues(v, ks, vs);
        for (long i = 0; ks && vs && i < n; i++) {
            if (!vs[i] || !is(ks[i], CFStringGetTypeID())) continue;
            char *k = utf(ks[i]);
            if (k && !strncmp(k, "/WSRecord", 9)) { free(k); continue; }     /* as chaves kWSRecord* não são membros */
            sb_ind(b, c + 2); sb_puts(b, "<member>\r\n");
            sb_ind(b, c + 4); sb_puts(b, "<name>"); sb_esc(b, k ? k : ""); sb_puts(b, "</name>\r\n");
            free(k);
            x_value(e, b, vs[i], c + 6);
            sb_ind(b, c + 2); sb_puts(b, "</member>\r\n");
        }
        free(ks); free(vs);
        sb_ind(b, c); sb_puts(b, "</struct>\r\n");
    } else if (v == kCFNull || is(v, CFNullGetTypeID())) sb_puts(b, "<nil/>\r\n");
    else if (is(v, CFURLGetTypeID())) { sb_puts(b, "<string>"); sb_esc_cf(b, CFURLGetString(v)); sb_puts(b, "</string>\r\n"); }
    else sb_puts(b, "<string></string>\r\n");
}
static void x_value(eng_t *e, sb_t *b, id v, int ind) {
    sb_ind(b, ind); sb_puts(b, "<value>\r\n");
    x_content(e, b, v, ind + 2);
    sb_ind(b, ind); sb_puts(b, "</value>\r\n");
}
static const char XHDR[] = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\r\n";

/* ======================================================================== serialização SOAP */
static void s_elem(eng_t *e, sb_t *b, const char *name, id v, int ind);
static void s_open(eng_t *e, sb_t *b, const char *name, const char *type, int ind) {
    sb_ind(b, ind);
    sb_fmt(b, "<%s", name);
    if (type && !e->doc) sb_fmt(b, " xsi:type=\"%s\"", type);
    sb_puts(b, ">");
}
static void s_elem(eng_t *e, sb_t *b, const char *name, id v, int ind) {
    int y2001 = e->proto == P_SOAP2001;
    char *ov = ser_override(e, v);
    if (ov) { sb_ind(b, ind); sb_puts(b, ov); sb_puts(b, "\r\n"); free(ov); return; }
    if (is(v, CFBooleanGetTypeID())) { s_open(e, b, name, "xsd:boolean", ind); sb_puts(b, CFBooleanGetValue(v) ? "true" : "false"); }
    else if (is(v, CFNumberGetTypeID())) {
        if (CFNumberIsFloatType(v)) { double d = 0; CFNumberGetValue(v, 13, &d); s_open(e, b, name, "xsd:double", ind); sb_double(b, d); }
        else {
            long long i = 0;
            CFNumberGetValue(v, 11, &i);
            s_open(e, b, name, i >= -2147483648LL && i <= 2147483647LL ? "xsd:int" : "xsd:long", ind);
            sb_fmt(b, "%lld", i);
        }
    } else if (is(v, CFStringGetTypeID())) { s_open(e, b, name, "xsd:string", ind); sb_esc_cf(b, v); }
    else if (is(v, CFURLGetTypeID())) { s_open(e, b, name, "xsd:string", ind); sb_esc_cf(b, CFURLGetString(v)); }
    else if (is(v, CFDateGetTypeID())) { s_open(e, b, name, y2001 ? "xsd:dateTime" : "xsd:timeInstant", ind); sb_date(b, v, 1); }
    else if (is(v, CFDataGetTypeID())) {
        s_open(e, b, name, y2001 ? "xsd:base64Binary" : "xsd:base64", ind);
        sb_puts(b, "\t\t");
        sb_b64(b, CFDataGetBytePtr(v), CFDataGetLength(v));
    } else if (is(v, CFArrayGetTypeID())) {
        long n = CFArrayGetCount(v);
        sb_ind(b, ind);
        if (e->doc) sb_fmt(b, "<%s>\r\n", name);
        else sb_fmt(b, "<%s SOAP-ENC:arrayType=\"%s[%ld]\" xsi:type=\"SOAP-ENC:Array\">\r\n", name, y2001 ? "xsd:anyType" : "xsd:ur-type", n);
        for (long i = 0; i < n; i++) { char nm[32]; snprintf(nm, sizeof nm, "item_%ld", i); s_elem(e, b, nm, CFArrayGetValueAtIndex(v, i), ind + 2); }
        sb_ind(b, ind); sb_fmt(b, "</%s>\r\n", name);
        return;
    } else if (is(v, CFDictionaryGetTypeID())) {
        /* registro: só com kWSRecordType (sem ele o macOS deixa o parâmetro fora da mensagem) */
        id type = CFDictionaryGetValue(v, KS(kWSRecordType));
        if (!type) return;
        id nsu = CFDictionaryGetValue(v, KS(kWSRecordNamespaceURI));
        char *t = utf(type), *u = utf(nsu);
        sb_ind(b, ind);
        sb_fmt(b, "<%s", name);
        if (!e->doc) { sb_puts(b, " xsi:type=\""); sb_puts(b, *u ? "ns1:" : ""); sb_esc(b, t); sb_puts(b, "\""); }
        if (*u) { sb_puts(b, " xmlns:ns1=\""); sb_esc(b, u); sb_puts(b, "\""); }
        sb_puts(b, ">\r\n");
        free(t); free(u);
        id order = CFDictionaryGetValue(v, KS(kWSRecordParameterOrder));
        long n = order && is(order, CFArrayGetTypeID()) ? CFArrayGetCount(order) : CFDictionaryGetCount(v);
        id *ks = calloc((size_t)(n ? n : 1), sizeof(id)), *vs = calloc((size_t)(n ? n : 1), sizeof(id));
        if (ks && vs) {
            if (order && is(order, CFArrayGetTypeID()))
                for (long i = 0; i < n; i++) { ks[i] = CFArrayGetValueAtIndex(order, i); vs[i] = CFDictionaryGetValue(v, ks[i]); }
            else CFDictionaryGetKeysAndValues(v, ks, vs);
            for (long i = 0; i < n; i++) {
                if (!vs[i] || !is(ks[i], CFStringGetTypeID())) continue;
                char *k = utf(ks[i]);
                if (k && strncmp(k, "/WSRecord", 9)) s_elem(e, b, k, vs[i], ind + 2);
                free(k);
            }
        }
        free(ks); free(vs);
        sb_ind(b, ind); sb_fmt(b, "</%s>\r\n", name);
        return;
    } else if (v == kCFNull || is(v, CFNullGetTypeID())) {
        sb_ind(b, ind);
        sb_fmt(b, "<%s %s/>\r\n", name, y2001 ? "xsi:nil=\"true\"" : "xsi:null=\"1\"");
        return;
    } else s_open(e, b, name, "xsd:string", ind);
    sb_fmt(b, "</%s>\r\n", name);
}
static void s_envelope(eng_t *e, sb_t *b) {
    sb_puts(b, XHDR);
    if (e->proto == P_SOAP2001)
        sb_puts(b, "  <SOAP-ENV:Envelope\r\n    xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\"\r\n"
                   "    xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"\r\n"
                   "    xmlns:SOAP-ENC=\"http://schemas.xmlsoap.org/soap/encoding/\"\r\n");
    else
        sb_puts(b, "  <SOAP-ENV:Envelope\r\n    xmlns:xsd=\"http://www.w3.org/1999/XMLSchema\"\r\n"
                   "    xmlns:xsi=\"http://www.w3.org/1999/XMLSchema-instance\"\r\n");
    if (!e->doc) sb_puts(b, "    SOAP-ENV:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"\r\n");
    sb_puts(b, "    xmlns:SOAP-ENV=\"http://schemas.xmlsoap.org/soap/envelope/\"");
    if (e->proto == P_SOAP1999) sb_puts(b, "\r\n    xmlns:SOAP-ENC=\"http://schemas.xmlsoap.org/soap/encoding/\"");
    sb_puts(b, ">\r\n");
    if (e->headers && is(e->headers, CFArrayGetTypeID()) && CFArrayGetCount(e->headers)) {
        sb_puts(b, "      <SOAP-ENV:Header>\r\n");
        for (long i = 0; i < CFArrayGetCount(e->headers); i++) {
            char *h = utf(CFArrayGetValueAtIndex(e->headers, i));      /* elementos XML prontos, sem escape */
            sb_ind(b, 8); sb_puts(b, h ? h : ""); sb_puts(b, "\r\n");
            free(h);
        }
        sb_puts(b, "      </SOAP-ENV:Header>\r\n");
    }
    sb_puts(b, "      <SOAP-ENV:Body>\r\n");
}

/* documento do pedido (XML-RPC ou SOAP) */
static id req_doc(eng_t *e, id method, id params, id order) {
    sb_t b = {0};
    char *m = utf(method);
    long n = 0;
    id *ks = 0, *vs = 0;
    if (params && is(params, CFDictionaryGetTypeID())) {
        if (order && is(order, CFArrayGetTypeID())) {
            n = CFArrayGetCount(order);
            ks = calloc((size_t)(n ? n : 1), sizeof(id)); vs = calloc((size_t)(n ? n : 1), sizeof(id));
            for (long i = 0; ks && vs && i < n; i++) { ks[i] = CFArrayGetValueAtIndex(order, i); vs[i] = CFDictionaryGetValue(params, ks[i]); }
        } else {
            n = CFDictionaryGetCount(params);
            ks = calloc((size_t)(n ? n : 1), sizeof(id)); vs = calloc((size_t)(n ? n : 1), sizeof(id));
            if (ks && vs) CFDictionaryGetKeysAndValues(params, ks, vs);
        }
        if (!ks || !vs) n = 0;
    }
    if (e->proto == P_XMLRPC) {
        sb_puts(&b, XHDR);
        sb_puts(&b, "  <methodCall>\r\n    <methodName>");
        sb_esc(&b, m);
        sb_puts(&b, "</methodName>\r\n    <params>\r\n");
        for (long i = 0; i < n; i++) {
            if (!vs[i]) continue;
            sb_puts(&b, "      <param>\r\n");
            x_value(e, &b, vs[i], 10);
            sb_puts(&b, "      </param>\r\n");
        }
        sb_puts(&b, "    </params>\r\n  </methodCall>\r\n");
    } else {
        char *uri = e->nsuri ? utf(e->nsuri) : strdup("http://anonuri/");
        s_envelope(e, &b);
        sb_ind(&b, 8);
        if (e->proto == P_SOAP1999) { sb_fmt(&b, "<m:%s xmlns:m=\"", m); sb_esc(&b, uri ? uri : ""); sb_puts(&b, "\">\r\n"); }
        else { sb_fmt(&b, "<%s xmlns=\"", m); sb_esc(&b, uri ? uri : ""); sb_puts(&b, "\">\r\n"); }
        for (long i = 0; i < n; i++) {
            if (!vs[i] || !is(ks[i], CFStringGetTypeID())) continue;
            char *k = utf(ks[i]);
            s_elem(e, &b, k ? k : "param", vs[i], 10);
            free(k);
        }
        sb_ind(&b, 8);
        sb_fmt(&b, e->proto == P_SOAP1999 ? "</m:%s>\r\n" : "</%s>\r\n", m);
        sb_puts(&b, "      </SOAP-ENV:Body>\r\n    </SOAP-ENV:Envelope>\r\n");
        free(uri);
    }
    free(ks); free(vs); free(m);
    id d = sb_data(&b);
    free(b.p);
    return d;
}
static char *ctx_method(id ctx) {
    id m = ctx && is(ctx, CFDictionaryGetTypeID()) ? CFDictionaryGetValue(ctx, KS(kMethodName)) : 0;
    return utf(m);
}
static id reply_doc(eng_t *e, id ctx, id result) {
    sb_t b = {0};
    if (e->proto == P_XMLRPC) {
        sb_puts(&b, XHDR);
        sb_puts(&b, "<methodResponse>\r\n  <params>\r\n    <param>\r\n");
        if (result) x_value(e, &b, result, 6);
        sb_puts(&b, "    </param>\r\n  </params>\r\n</methodResponse>\r\n");
    } else {
        char *m = ctx_method(ctx);
        s_envelope(e, &b);
        sb_ind(&b, 8); sb_fmt(&b, "<%sResponse>\r\n", m);
        if (result) s_elem(e, &b, "Result", result, 10);
        sb_ind(&b, 8); sb_fmt(&b, "</%sResponse>\r\n", m);
        sb_puts(&b, "      </SOAP-ENV:Body>\r\n  </SOAP-ENV:Envelope>\r\n");
        free(m);
    }
    id d = sb_data(&b);
    free(b.p);
    return d;
}
static id fault_doc(eng_t *e, id ctx, id fault) {
    (void)ctx;
    sb_t b = {0};
    id code = fault ? CFDictionaryGetValue(fault, KS(kWSFaultCode)) : 0;
    id fstr = fault ? CFDictionaryGetValue(fault, KS(kWSFaultString)) : 0;
    id extra = fault ? CFDictionaryGetValue(fault, KS(kWSFaultExtra)) : 0;
    if (e->proto == P_XMLRPC) {
        sb_puts(&b, XHDR);
        sb_puts(&b, "<methodResponse>\r\n  <fault>\r\n    <value>\r\n      <struct>\r\n");
        id ic = 0;
        if (code && is(code, CFNumberGetTypeID())) ic = CFRetain(code);
        else ic = num_i32(0);
        sb_puts(&b, "        <member>\r\n          <name>faultCode</name>\r\n");
        x_value(e, &b, ic, 12);
        sb_puts(&b, "        </member>\r\n        <member>\r\n          <name>faultString</name>\r\n");
        id fs = fstr ? CFRetain(fstr) : str("");
        x_value(e, &b, fs, 12);
        sb_puts(&b, "        </member>\r\n");
        rel(ic); rel(fs);
        sb_puts(&b, "      </struct>\r\n    </value>\r\n  </fault>\r\n</methodResponse>\r\n");
    } else {
        s_envelope(e, &b);
        sb_puts(&b, "        <SOAP-ENV:Fault>\r\n          <faultcode>SOAP-ENV:Client</faultcode>\r\n          <faultstring>");
        if (fstr) sb_esc_cf(&b, fstr);
        sb_puts(&b, "</faultstring>\r\n");
        if (extra) {
            if (is(extra, CFStringGetTypeID())) { sb_puts(&b, "          <detail>"); sb_esc_cf(&b, extra); sb_puts(&b, "</detail>\r\n"); }
            else s_elem(e, &b, "detail", extra, 10);
        }
        sb_puts(&b, "        </SOAP-ENV:Fault>\r\n      </SOAP-ENV:Body>\r\n  </SOAP-ENV:Envelope>\r\n");
    }
    id d = sb_data(&b);
    free(b.p);
    return d;
}

/* ======================================================================== leitura (CFXMLTree) */
typedef struct nsx { const char *pfx; char *uri; struct nsx *up; } nsx_t;    /* prefixos xmlns em escopo */
typedef struct { const id *keys; const id *vals; long n; } attrs_t;
typedef struct { id attributes; id attributeOrder; u8 isEmpty; } elem_info_t;  /* CFXMLElementInfo */

static long kids(id t) { return t ? CFTreeGetChildCount(t) : 0; }
static id kid(id t, long i) { return CFTreeGetChildAtIndex(t, i); }
static long ntype(id t) { return CFXMLNodeGetTypeCode(CFXMLTreeGetNode(t)); }
static char *nname(id t) { return utf(CFXMLNodeGetString(CFXMLTreeGetNode(t))); }
static const char *local(const char *n) { const char *c = strchr(n, ':'); return c ? c + 1 : n; }
/* n-ésimo filho elemento */
static id elem_at(id t, long want) {
    long k = 0;
    for (long i = 0; i < kids(t); i++)
        if (ntype(kid(t, i)) == NT_ELEM) { if (k == want) return kid(t, i); k++; }
    return 0;
}
static long elem_count(id t) { long k = 0; for (long i = 0; i < kids(t); i++) if (ntype(kid(t, i)) == NT_ELEM) k++; return k; }
static int lname_is(id t, const char *ln) { char *n = nname(t); int r = n && !strcmp(local(n), ln); free(n); return r; }
static id child_named(id t, const char *ln) {
    for (long i = 0; i < kids(t); i++) { id c = kid(t, i); if (ntype(c) == NT_ELEM && lname_is(c, ln)) return c; }
    return 0;
}
/* &nome; ou &#N; / &#xH; como texto UTF-8 */
static void sb_entity(sb_t *b, const char *n) {
    u32 c = 0;
    if (n[0] == '#') c = (u32)(n[1] == 'x' || n[1] == 'X' ? strtol(n + 2, 0, 16) : strtol(n + 1, 0, 10));
    else if (!strcmp(n, "lt")) c = '<';
    else if (!strcmp(n, "gt")) c = '>';
    else if (!strcmp(n, "amp")) c = '&';
    else if (!strcmp(n, "quot")) c = '"';
    else if (!strcmp(n, "apos")) c = '\'';
    if (!c) { sb_puts(b, "&"); sb_puts(b, n); sb_puts(b, ";"); return; }
    char o[4];
    int k;
    if (c < 0x80) { o[0] = (char)c; k = 1; }
    else if (c < 0x800) { o[0] = (char)(0xc0 | c >> 6); o[1] = (char)(0x80 | (c & 63)); k = 2; }
    else if (c < 0x10000) { o[0] = (char)(0xe0 | c >> 12); o[1] = (char)(0x80 | (c >> 6 & 63)); o[2] = (char)(0x80 | (c & 63)); k = 3; }
    else { o[0] = (char)(0xf0 | c >> 18); o[1] = (char)(0x80 | (c >> 12 & 63)); o[2] = (char)(0x80 | (c >> 6 & 63)); o[3] = (char)(0x80 | (c & 63)); k = 4; }
    sb_putn(b, o, (size_t)k);
}
/* texto de um elemento (texto, CDATA, espaço e referências dos filhos diretos) */
static char *text_of(id t) {
    sb_t b = {0};
    for (long i = 0; i < kids(t); i++) {
        long ty = ntype(kid(t, i));
        if (ty == NT_TEXT || ty == NT_CDATA || ty == NT_WS) { char *s = nname(kid(t, i)); if (s) { sb_puts(&b, s); free(s); } }
        else if (ty == NT_ENTREF) {                            /* referência que o parser deixou como nó */
            char *s = nname(kid(t, i));
            if (s) { sb_entity(&b, s); free(s); }
        }
    }
    if (!b.p) return strdup("");
    return b.p;
}
static char *trimmed(char *s) {
    if (!s) return s;
    char *a = s;
    while (*a == ' ' || *a == '\n' || *a == '\t' || *a == '\r') a++;
    size_t n = strlen(a);
    while (n && (a[n - 1] == ' ' || a[n - 1] == '\n' || a[n - 1] == '\t' || a[n - 1] == '\r')) n--;
    memmove(s, a, n);
    s[n] = 0;
    return s;
}
/* atributo de um elemento pelo nome local (qualquer prefixo); devolve cópia */
static char *attr_local(id t, const char *ln, char **qname) {
    const elem_info_t *ei = CFXMLNodeGetInfoPtr(CFXMLTreeGetNode(t));
    if (!ei || !ei->attributes) return 0;
    long n = CFDictionaryGetCount(ei->attributes);
    id *ks = calloc((size_t)(n ? n : 1), sizeof(id)), *vs = calloc((size_t)(n ? n : 1), sizeof(id));
    char *r = 0;
    if (ks && vs) {
        CFDictionaryGetKeysAndValues(ei->attributes, ks, vs);
        for (long i = 0; i < n && !r; i++) {
            char *k = utf(ks[i]);
            if (k && !strcmp(local(k), ln) && strncmp(k, "xmlns", 5)) { r = utf(vs[i]); if (qname) *qname = strdup(k); }
            free(k);
        }
    }
    free(ks); free(vs);
    return r;
}
/* prefixos xmlns:* declarados neste elemento, empilhados sobre up */
static nsx_t *ns_push(id t, nsx_t *up) {
    const elem_info_t *ei = CFXMLNodeGetInfoPtr(CFXMLTreeGetNode(t));
    if (!ei || !ei->attributes) return up;
    long n = CFDictionaryGetCount(ei->attributes);
    id *ks = calloc((size_t)(n ? n : 1), sizeof(id)), *vs = calloc((size_t)(n ? n : 1), sizeof(id));
    if (ks && vs) {
        CFDictionaryGetKeysAndValues(ei->attributes, ks, vs);
        for (long i = 0; i < n; i++) {
            char *k = utf(ks[i]);
            if (k && (!strcmp(k, "xmlns") || !strncmp(k, "xmlns:", 6))) {
                nsx_t *x = calloc(1, sizeof *x);
                if (x) { x->pfx = strdup(k[5] ? k + 6 : ""); x->uri = utf(vs[i]); x->up = up; up = x; }
            }
            free(k);
        }
    }
    free(ks); free(vs);
    return up;
}
static void ns_pop(nsx_t *to, nsx_t *from) {
    while (from && from != to) { nsx_t *u = from->up; free((void *)from->pfx); free(from->uri); free(from); from = u; }
}
static const char *ns_lookup(nsx_t *s, const char *pfx) {
    for (; s; s = s->up) if (!strcmp(s->pfx, pfx)) return s->uri;
    return 0;
}

typedef struct { eng_t *e; id root; } rd_t;
static id d_override(rd_t *r, id t, const char *tname, const char *tns) {
    for (ovr_t *o = r->e->deser; o; o = o->next) {
        char *on = utf(o->name), *ons = o->ns ? utf(o->ns) : 0;
        int hit = ceq(on, tname) && (!ons || !*ons || ceq(ons, tns ? tns : ""));
        free(on); free(ons);
        if (!hit) continue;
        id (*fn)(id, id, id, void *) = (id (*)(id, id, id, void *))o->proc;
        id v = fn(r->e->owner, r->root, t, o->ctx.info);
        if (v) return v;
    }
    return 0;
}
static id num_from(const char *s, int dbl) {
    if (dbl) return num_d(strtod(s, 0));
    long long v = 0;
    int neg = 0;
    while (*s == ' ' || *s == '\n' || *s == '\t') s++;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    if (neg) v = -v;
    if (v >= -2147483648LL && v <= 2147483647LL) return num_i32((int)v);
    return num_i(v);
}

/* ---- XML-RPC: <value> */
static id x_read(rd_t *r, id val) {
    id t = elem_at(val, 0);
    if (!t) { char *s = text_of(val); id v = str(s); free(s); return v; }   /* <value>texto</value> = string */
    char *n = nname(t);
    id v = d_override(r, t, n, 0);
    if (v) { free(n); return v; }
    char *s = 0;
    if (ceq(n, "i4") || ceq(n, "int") || ceq(n, "i8")) { s = text_of(t); v = num_from(s, 0); }
    else if (ceq(n, "double")) { s = text_of(t); v = num_from(s, 1); }
    else if (ceq(n, "boolean")) { s = trimmed(text_of(t)); v = CFRetain(ceq(s, "1") || ceq(s, "true") ? kCFBooleanTrue : kCFBooleanFalse); }
    else if (ceq(n, "string")) { s = text_of(t); v = str(s); }
    else if (ceq(n, "dateTime.iso8601")) { s = text_of(t); v = parse_date(s); }
    else if (ceq(n, "base64")) { s = text_of(t); v = b64_decode(s); }
    else if (ceq(n, "nil")) v = CFRetain(kCFNull);
    else if (ceq(n, "array")) {
        v = marr();
        id data = child_named(t, "data");
        for (long i = 0; data && i < elem_count(data); i++) {
            id e = elem_at(data, i);
            if (!lname_is(e, "value")) continue;
            id x = x_read(r, e);
            if (x) { CFArrayAppendValue(v, x); CFRelease(x); }
        }
    } else if (ceq(n, "struct")) {
        v = mdict();
        for (long i = 0; i < elem_count(t); i++) {
            id m = elem_at(t, i), nm = child_named(m, "name"), vv = child_named(m, "value");
            if (!nm || !vv) continue;
            char *k = text_of(nm);
            id key = str(k), x = x_read(r, vv);
            if (key && x) CFDictionarySetValue(v, key, x);
            rel(key); rel(x); free(k);
        }
    } else { s = text_of(t); v = str(s); }
    free(s); free(n);
    return v;
}

/* ---- SOAP: um elemento com xsi:type ou estrutura */
static id s_read(rd_t *r, id t, nsx_t *ns) {
    nsx_t *my = ns_push(t, ns);
    char *ty = attr_local(t, "type", 0), *tpfx = 0;
    const char *tl = 0, *tns = 0;
    if (ty) {
        char *c = strchr(ty, ':');
        tl = c ? c + 1 : ty;
        if (c) { *c = 0; tns = ns_lookup(my, ty); }
        else tns = ns_lookup(my, "");
    }
    id v = tl ? d_override(r, t, tl, tns) : 0;
    char *nilv = attr_local(t, "nil", 0), *nullv = attr_local(t, "null", 0);
    char *arrt = attr_local(t, "arrayType", 0);
    char *s = 0;
    if (v) {}
    else if ((nilv && (ceq(nilv, "true") || ceq(nilv, "1"))) || (nullv && (ceq(nullv, "true") || ceq(nullv, "1")))) v = CFRetain(kCFNull);
    else if (tl && (ceq(tl, "int") || ceq(tl, "integer") || ceq(tl, "long") || ceq(tl, "short") || ceq(tl, "byte") ||
                    ceq(tl, "unsignedInt") || ceq(tl, "unsignedLong") || ceq(tl, "unsignedShort") || ceq(tl, "unsignedByte") ||
                    ceq(tl, "nonNegativeInteger") || ceq(tl, "positiveInteger") || ceq(tl, "negativeInteger") || ceq(tl, "nonPositiveInteger"))) {
        s = text_of(t); v = num_from(s, 0);
    } else if (tl && (ceq(tl, "double") || ceq(tl, "float") || ceq(tl, "decimal"))) { s = text_of(t); v = num_from(s, 1); }
    else if (tl && ceq(tl, "boolean")) { s = trimmed(text_of(t)); v = CFRetain(ceq(s, "1") || ceq(s, "true") ? kCFBooleanTrue : kCFBooleanFalse); }
    else if (tl && (ceq(tl, "timeInstant") || ceq(tl, "dateTime") || ceq(tl, "date"))) { s = text_of(t); v = parse_date(s); }
    else if (tl && (ceq(tl, "base64") || ceq(tl, "base64Binary"))) { s = text_of(t); v = b64_decode(s); }
    else if ((tl && ceq(tl, "Array")) || arrt) {
        v = marr();
        for (long i = 0; i < elem_count(t); i++) { id x = s_read(r, elem_at(t, i), my); if (x) { CFArrayAppendValue(v, x); CFRelease(x); } }
    } else if (elem_count(t)) {                                 /* estrutura: um dicionário pelos nomes locais */
        v = mdict();
        for (long i = 0; i < elem_count(t); i++) {
            id c = elem_at(t, i);
            char *k = nname(c);
            id key = str(local(k)), x = s_read(r, c, my);
            if (key && x) CFDictionarySetValue(v, key, x);
            rel(key); rel(x); free(k);
        }
    } else { s = text_of(t); v = str(s); }
    (void)tpfx;
    free(s); free(ty); free(nilv); free(nullv); free(arrt);
    ns_pop(ns, my);
    return v;
}

static id fault_dict(long long code, id fstr, id extra) {
    id d = mdict();
    dset_own(d, kWSFaultCode, num_i(code));
    dset(d, kWSFaultString, fstr);
    dset(d, kWSFaultExtra, extra);
    dset(d, kResultIsFault, kCFBooleanTrue);
    return d;
}
static id stream_fault(long long code, long domain, long long err, const char *msg) {
    id x = mdict();
    dset_own(x, kWSStreamErrorDomain, num_i(domain));
    dset_own(x, kWSStreamErrorError, num_i(err));
    dset_own(x, kWSStreamErrorMessage, str(msg));
    id d = fault_dict(code, KS(kWSNetworkStreamFaultString), x);
    CFRelease(x);
    return d;
}
/* árvore do documento, ou o dicionário de falha de parse do macOS em *fault */
static id parse_tree(id data, id *fault) {
    id err = 0;
    id tree = data && is(data, CFDataGetTypeID()) ? CFXMLTreeCreateFromDataWithError(0, data, 0, 4, 1, &err) : 0;   /* ReplacePhysicalEntities */
    if (tree && elem_count(tree)) { rel(err); return tree; }
    char msg[256] = "invalid XML";
    if (err) {
        id desc = CFDictionaryGetValue(err, (id)kCFXMLTreeErrorDescription);
        long line = 0, loc = 0, st = 0;
        id o;
        if ((o = CFDictionaryGetValue(err, (id)kCFXMLTreeErrorLineNumber))) CFNumberGetValue(o, 11, &line);
        if ((o = CFDictionaryGetValue(err, (id)kCFXMLTreeErrorLocation))) CFNumberGetValue(o, 11, &loc);
        if ((o = CFDictionaryGetValue(err, (id)kCFXMLTreeErrorStatusCode))) CFNumberGetValue(o, 11, &st);
        char *d = utf(desc);
        snprintf(msg, sizeof msg, "%s (line %ld, pos %ld, status %ld)", *d ? d : "invalid XML", line, loc, st);
        free(d);
        CFRelease(err);
    }
    rel(tree);
    *fault = stream_fault(errWSTransportError, -1, errWSParseError, msg);
    return 0;
}
static id doc_root(id tree) { return elem_at(tree, 0); }

/* resposta -> dicionário de resultado (com o alias de kWSMethodInvocationResultParameterName) */
static id reply_dict(eng_t *e, id data, id result_name) {
    id fault = 0, tree = parse_tree(data, &fault);
    if (!tree) return fault;
    rd_t r = {e, tree};
    id root = doc_root(tree), out = 0;
    if (e->proto == P_XMLRPC) {
        id f = root ? child_named(root, "fault") : 0;
        if (f) {
            id fv = child_named(f, "value"), x = fv ? x_read(&r, fv) : 0;
            id code = x && is(x, CFDictionaryGetTypeID()) ? CFDictionaryGetValue(x, cx_str("faultCode")) : 0;
            id fs = x && is(x, CFDictionaryGetTypeID()) ? CFDictionaryGetValue(x, cx_str("faultString")) : 0;
            out = mdict();
            dset(out, kWSFaultCode, code);
            dset(out, kWSFaultString, fs);
            dset(out, kResultIsFault, kCFBooleanTrue);
            rel(x);
        } else {
            id ps = root ? child_named(root, "params") : 0, p = ps ? child_named(ps, "param") : 0, v = p ? child_named(p, "value") : 0;
            out = mdict();
            if (v) { id x = x_read(&r, v); dset_own(out, kWSMethodInvocationResult, x); }
        }
    } else {
        nsx_t *ns = root ? ns_push(root, 0) : 0;
        id body = root ? child_named(root, "Body") : 0;
        nsx_t *nb = body ? ns_push(body, ns) : ns;
        id resp = body ? elem_at(body, 0) : 0;
        out = mdict();
        if (resp && lname_is(resp, "Fault")) {
            id fc = child_named(resp, "faultcode"), fs = child_named(resp, "faultstring"), dt = child_named(resp, "detail");
            char *c = fc ? trimmed(text_of(fc)) : strdup(""), *end = 0;
            long long code = strtol(c, &end, 10);
            if (!*c || (end && *end)) code = -1;                  /* "SOAP-ENV:Client" e afins: -1, como no macOS */
            dset_own(out, kWSFaultCode, num_i(code));
            if (fs) { char *t = text_of(fs); dset_own(out, kWSFaultString, str(t)); free(t); }
            if (dt) dset_own(out, kWSFaultExtra, s_read(&r, dt, nb));
            dset(out, kResultIsFault, kCFBooleanTrue);
            free(c);
        } else if (resp) {
            nsx_t *nr = ns_push(resp, nb);
            id all = mdict();
            for (long i = 0; i < elem_count(resp); i++) {
                id c = elem_at(resp, i);
                char *k = nname(c);
                id key = str(local(k)), x = s_read(&r, c, nr);
                if (key && x) { CFDictionarySetValue(all, key, x); CFDictionarySetValue(out, key, x); }
                rel(key); rel(x); free(k);
            }
            dset(out, kWSMethodInvocationResult, all);
            CFRelease(all);
            ns_pop(nb, nr);
        }
        ns_pop(ns, nb);
        ns_pop(0, ns);
    }
    if (out && result_name && !CFDictionaryGetValue(out, KS(kResultIsFault))) {
        id v = CFDictionaryGetValue(out, result_name);
        if (!v) {
            id all = CFDictionaryGetValue(out, KS(kWSMethodInvocationResult));
            if (all && is(all, CFDictionaryGetTypeID())) v = CFDictionaryGetValue(all, result_name);
        }
        if (v) dset(out, kWSMethodInvocationResult, v);
    }
    CFRelease(tree);
    return out;
}

/* pedido recebido -> {"/WSMethodName", "/WSMethodParameters", "/WSMethodParameterOrder", ...} */
static id request_dict(eng_t *e, id data) {
    id fault = 0, tree = parse_tree(data, &fault);
    if (!tree) return fault;
    rd_t r = {e, tree};
    id root = doc_root(tree), out = mdict(), params = mdict(), order = marr();
    if (e->proto == P_XMLRPC) {
        id mn = root ? child_named(root, "methodName") : 0, ps = root ? child_named(root, "params") : 0;
        if (mn) { char *t = trimmed(text_of(mn)); dset_own(out, kMethodName, str(t)); free(t); }
        long k = 0;
        for (long i = 0; ps && i < elem_count(ps); i++) {
            id p = elem_at(ps, i), v = child_named(p, "value");
            if (!v) continue;
            char nm[32];
            snprintf(nm, sizeof nm, "anon%ld", k++);
            id key = str(nm), x = x_read(&r, v);
            if (key && x) { CFDictionarySetValue(params, key, x); CFArrayAppendValue(order, key); }
            rel(key); rel(x);
        }
        dset_own(out, kTextEncoding, num_i(UTF8));
    } else {
        nsx_t *ns = root ? ns_push(root, 0) : 0;
        id body = root ? child_named(root, "Body") : 0;
        nsx_t *nb = body ? ns_push(body, ns) : ns;
        id m = body ? elem_at(body, 0) : 0;
        if (m) {
            nsx_t *nm = ns_push(m, nb);
            char *n = nname(m);
            const char *c = strchr(n, ':');
            char pfx[64] = "";
            if (c && (size_t)(c - n) < sizeof pfx) { memcpy(pfx, n, (size_t)(c - n)); pfx[c - n] = 0; }
            dset_own(out, kMethodName, str(local(n)));
            const char *uri = ns_lookup(nm, pfx);
            if (uri) dset_own(out, kWSSOAPMethodNamespaceURI, str(uri));
            for (long i = 0; i < elem_count(m); i++) {
                id pe = elem_at(m, i);
                char *k = nname(pe);
                id key = str(local(k)), x = s_read(&r, pe, nm);
                if (key && x) { CFDictionarySetValue(params, key, x); CFArrayAppendValue(order, key); }
                rel(key); rel(x); free(k);
            }
            free(n);
            ns_pop(nb, nm);
        }
        ns_pop(ns, nb);
        ns_pop(0, ns);
    }
    dset(out, kMethodParameters, params);
    dset(out, kMethodParameterOrder, order);
    CFRelease(params); CFRelease(order); CFRelease(tree);
    return out;
}

/* ======================================================================== tipos CF: WSProtocolHandler e WSMethodInvocation */
typedef struct {
    cx_class_t *isa;
    int proto;
    id props;
    ovr_t *ser, *deser;
} wsh_t;
typedef struct {
    cx_class_t *isa;
    int proto;
    id url, method, params, order, props;
    ovr_t *ser, *deser;
    void (*cb)(id inv, void *info, id result);
    ws_ctx_t cbctx;
    /* assíncrono */
    u32 lock;
    void *source, *runloop;
    id runmode;
    int busy, gen;
    id pending;
} wsi_t;
static cx_class_t wsh_c, wsh_m, wsi_c, wsi_m;
static int wsh_ready, wsi_ready;
static u64 wsh_tid(id self, SEL s) { (void)self; (void)s; return TID_HANDLER; }
static u64 wsi_tid(id self, SEL s) { (void)self; (void)s; return TID_INVOCATION; }
static void wsh_dealloc(id self, SEL s) {
    (void)s;
    wsh_t *h = (wsh_t *)self;
    rel(h->props); ovr_free(h->ser); ovr_free(h->deser);
    object_dispose(self);
}
static void wsi_dealloc(id self, SEL s) {
    (void)s;
    wsi_t *v = (wsi_t *)self;
    rel(v->url); rel(v->method); rel(v->params); rel(v->order); rel(v->props); rel(v->runmode); rel(v->pending);
    ovr_free(v->ser); ovr_free(v->deser);
    ctx_drop(&v->cbctx);
    if (v->source) { CFRunLoopSourceInvalidate(v->source); CFRelease((id)v->source); }
    object_dispose(self);
}
static int classes(void) {
    cx_class_t *ns = cx_class_named("NSObject");
    if (!ns) return 0;
    if (!wsh_ready) {
        cx_define_class(&wsh_c, &wsh_m, "__mOSWSProtocolHandler", ns, (u32)(sizeof(wsh_t) - 8));
        cx_add_method(&wsh_c, "_cfTypeID", (void *)wsh_tid);
        cx_add_method(&wsh_c, "dealloc", (void *)wsh_dealloc);
        wsh_ready = 1;
    }
    if (!wsi_ready) {
        cx_define_class(&wsi_c, &wsi_m, "__mOSWSMethodInvocation", ns, (u32)(sizeof(wsi_t) - 8));
        cx_add_method(&wsi_c, "_cfTypeID", (void *)wsi_tid);
        cx_add_method(&wsi_c, "dealloc", (void *)wsi_dealloc);
        wsi_ready = 1;
    }
    return 1;
}
static wsh_t *H(id o) { return o && wsh_ready && object_getClass(o) == &wsh_c ? (wsh_t *)o : 0; }
static wsi_t *I(id o) { return o && wsi_ready && object_getClass(o) == &wsi_c ? (wsi_t *)o : 0; }

static void eng_from_props(eng_t *e, id props) {
    id st = props ? CFDictionaryGetValue(props, KS(kWSSOAPBodyEncodingStyle)) : 0;
    e->doc = st && CFEqual(st, KS(kWSSOAPStyleDoc));
    e->nsuri = props ? CFDictionaryGetValue(props, KS(kWSSOAPMethodNamespaceURI)) : 0;
    e->headers = props ? CFDictionaryGetValue(props, KS(kWSSOAPMessageHeaders)) : 0;
}
static void eng_h(eng_t *e, wsh_t *h) {
    memset(e, 0, sizeof *e);
    e->proto = h->proto; e->ser = h->ser; e->deser = h->deser; e->owner = (id)h;
    eng_from_props(e, h->props);
}
static void eng_i(eng_t *e, wsi_t *v) {
    memset(e, 0, sizeof *e);
    e->proto = v->proto; e->ser = v->ser; e->deser = v->deser; e->owner = (id)v;
    eng_from_props(e, v->props);
}

/* ---- WSTypes.h */
u64 WSGetCFTypeIDFromWSTypeID(int t) {
    switch (t) {
    case eWSNullType: return CFNullGetTypeID();
    case eWSBooleanType: return CFBooleanGetTypeID();
    case eWSIntegerType: case eWSDoubleType: return CFNumberGetTypeID();
    case eWSStringType: return CFStringGetTypeID();
    case eWSDateType: return CFDateGetTypeID();
    case eWSDataType: return CFDataGetTypeID();
    case eWSArrayType: return CFArrayGetTypeID();
    case eWSDictionaryType: return CFDictionaryGetTypeID();
    }
    return 0;                                                  /* eWSUnknownType e fora da faixa */
}
int WSGetWSTypeIDFromCFType(id ref) {
    if (!ref) return eWSUnknownType;
    if (ref == kCFNull || is(ref, CFNullGetTypeID())) return eWSNullType;
    if (is(ref, CFBooleanGetTypeID())) return eWSBooleanType;
    if (is(ref, CFNumberGetTypeID())) return CFNumberIsFloatType(ref) ? eWSDoubleType : eWSIntegerType;
    if (is(ref, CFStringGetTypeID())) return eWSStringType;
    if (is(ref, CFDateGetTypeID())) return eWSDateType;
    if (is(ref, CFDataGetTypeID())) return eWSDataType;
    if (is(ref, CFArrayGetTypeID())) return eWSArrayType;
    if (is(ref, CFDictionaryGetTypeID())) return eWSDictionaryType;
    return eWSUnknownType;
}

/* ---- WSProtocolHandler.h */
u64 WSProtocolHandlerGetTypeID(void) { return TID_HANDLER; }
id WSProtocolHandlerCreate(void *alloc, id protocol) {
    (void)alloc;
    int p = proto_of(protocol);
    if (!p || !classes()) return 0;                            /* protocolo desconhecido: NULL, como no macOS */
    wsh_t *h = (wsh_t *)cx_alloc_instance(&wsh_c);
    if (!h) return 0;
    h->proto = p;
    h->props = mdict();
    return (id)h;
}
id WSProtocolHandlerCopyRequestDictionary(id ref, id data) {
    wsh_t *h = H(ref);
    if (!h) return 0;
    eng_t e; eng_h(&e, h);
    return request_dict(&e, data);
}
id WSProtocolHandlerCopyReplyDictionary(id ref, id methodName, id data) {
    (void)methodName;
    wsh_t *h = H(ref);
    if (!h) return 0;
    eng_t e; eng_h(&e, h);
    return reply_dict(&e, data, 0);
}
id WSProtocolHandlerCopyReplyDocument(id ref, id methodContext, id resultValue) {
    wsh_t *h = H(ref);
    if (!h) return 0;
    eng_t e; eng_h(&e, h);
    return reply_doc(&e, methodContext, resultValue);
}
id WSProtocolHandlerCopyFaultDocument(id ref, id methodContext, id faultDict) {
    wsh_t *h = H(ref);
    if (!h) return 0;
    eng_t e; eng_h(&e, h);
    return fault_doc(&e, methodContext, faultDict);
}
id WSProtocolHandlerCopyRequestDocument(id ref, id methodName, id methodParams, id methodParamOrder, id methodExtras) {
    wsh_t *h = H(ref);
    if (!h || !methodName) return 0;
    eng_t e; eng_h(&e, h);
    if (methodExtras && is(methodExtras, CFDictionaryGetTypeID())) {   /* os extras valem por cima das propriedades */
        id st = CFDictionaryGetValue(methodExtras, KS(kWSSOAPBodyEncodingStyle)), u = CFDictionaryGetValue(methodExtras, KS(kWSSOAPMethodNamespaceURI));
        id hd = CFDictionaryGetValue(methodExtras, KS(kWSSOAPMessageHeaders));
        if (st) e.doc = CFEqual(st, KS(kWSSOAPStyleDoc));
        if (u) e.nsuri = u;
        if (hd) e.headers = hd;
    }
    return req_doc(&e, methodName, methodParams, methodParamOrder);
}
id WSProtocolHandlerCopyProperty(id ref, id name) {
    wsh_t *h = H(ref);
    id v = h && name ? CFDictionaryGetValue(h->props, name) : 0;
    return v ? CFRetain(v) : 0;
}
void WSProtocolHandlerSetProperty(id ref, id name, id value) {
    wsh_t *h = H(ref);
    if (!h || !name) return;
    if (value) CFDictionarySetValue(h->props, name, value);
    else CFDictionaryRemoveValue(h->props, name);
}
static void add_ovr(ovr_t **list, u64 tid, id ns, id name, void *proc, const ws_ctx_t *ctx, int replace_name) {
    for (ovr_t **pp = list; *pp;) {                            /* o mesmo tipo (ou nome) registrado de novo troca o antigo */
        ovr_t *o = *pp;
        int same = replace_name ? (o->name && name && CFEqual(o->name, name) && ((!o->ns && !ns) || (o->ns && ns && CFEqual(o->ns, ns))))
                                : o->tid == tid;
        if (same) { *pp = o->next; o->next = 0; ovr_free(o); } else pp = &o->next;
    }
    if (!proc) return;
    ovr_t *o = calloc(1, sizeof *o);
    if (!o) return;
    o->tid = tid; o->proc = proc;
    o->ns = ns ? CFRetain(ns) : 0; o->name = name ? CFRetain(name) : 0;
    ctx_take(&o->ctx, ctx);
    o->next = *list;
    *list = o;
}
void WSProtocolHandlerSetSerializationOverride(id protocol, u64 objType, void *proc, const ws_ctx_t *context) {
    wsh_t *h = H(protocol);
    if (h) add_ovr(&h->ser, objType, 0, 0, proc, context, 0);
}
void WSProtocolHandlerSetDeserializationOverride(id protocol, id typeNamespace, id typeName, void *proc, const ws_ctx_t *context) {
    wsh_t *h = H(protocol);
    if (h && typeName) add_ovr(&h->deser, 0, typeNamespace, typeName, proc, context, 1);
}

/* ---- WSMethodInvocation.h */
u64 WSMethodInvocationGetTypeID(void) { return TID_INVOCATION; }
id WSMethodInvocationCreate(id url, id methodName, id protocol) {
    int p = proto_of(protocol);
    if (!p || !url || !methodName || !classes()) return 0;
    wsi_t *v = (wsi_t *)cx_alloc_instance(&wsi_c);
    if (!v) return 0;
    v->proto = p;
    v->url = CFRetain(url);
    v->method = CFRetain(methodName);
    v->props = mdict();
    return (id)v;
}
void WSMethodInvocationSetParameters(id inv, id parameters, id parameterOrder) {
    wsi_t *v = I(inv);
    if (!v) return;
    id np = parameters ? CFDictionaryCreateCopy(0, parameters) : 0, no = parameterOrder ? CFArrayCreateCopy(0, parameterOrder) : 0;
    rel(v->params); rel(v->order);
    v->params = np; v->order = no;
}
id WSMethodInvocationCopyParameters(id inv, id *parameterOrder) {
    wsi_t *v = I(inv);
    if (parameterOrder) *parameterOrder = v && v->order ? CFArrayCreateCopy(0, v->order) : 0;
    return v && v->params ? CFDictionaryCreateCopy(0, v->params) : 0;
}
void WSMethodInvocationSetProperty(id inv, id name, id value) {
    wsi_t *v = I(inv);
    if (!v || !name) return;
    os_unfair_lock_lock(&v->lock);
    if (value) CFDictionarySetValue(v->props, name, value);
    else CFDictionaryRemoveValue(v->props, name);
    os_unfair_lock_unlock(&v->lock);
}
id WSMethodInvocationCopyProperty(id inv, id name) {
    wsi_t *v = I(inv);
    if (!v || !name) return 0;
    os_unfair_lock_lock(&v->lock);
    id r = CFDictionaryGetValue(v->props, name);
    if (r) CFRetain(r);
    os_unfair_lock_unlock(&v->lock);
    return r;
}
/* contrato serializado: o plist XML do macOS (MethodName, ParamOrder, ParamValues, Properties, ProtocolType,
 * ServiceURL). Só entram as propriedades que cabem num plist (o CFHTTPMessage do kWSHTTPMessage não). */
static int plistable(id o) {
    if (!o) return 0;
    if (is(o, CFStringGetTypeID()) || is(o, CFNumberGetTypeID()) || is(o, CFBooleanGetTypeID()) || is(o, CFDateGetTypeID()) || is(o, CFDataGetTypeID())) return 1;
    if (is(o, CFArrayGetTypeID())) { for (long i = 0; i < CFArrayGetCount(o); i++) if (!plistable(CFArrayGetValueAtIndex(o, i))) return 0; return 1; }
    if (is(o, CFDictionaryGetTypeID())) {
        long n = CFDictionaryGetCount(o);
        id *ks = calloc((size_t)(n ? n : 1), sizeof(id)), *vs = calloc((size_t)(n ? n : 1), sizeof(id));
        int ok = ks && vs;
        if (ok) { CFDictionaryGetKeysAndValues(o, ks, vs); for (long i = 0; i < n && ok; i++) ok = is(ks[i], CFStringGetTypeID()) && plistable(vs[i]); }
        free(ks); free(vs);
        return ok;
    }
    return 0;
}
id WSMethodInvocationCopySerialization(id inv) {
    wsi_t *v = I(inv);
    if (!v) return 0;
    id d = mdict(), props = mdict();
    dset(d, kSerMethodName, v->method);
    if (v->order) dset(d, kSerParamOrder, v->order);
    if (v->params) dset(d, kSerParamValues, v->params);
    os_unfair_lock_lock(&v->lock);
    long n = CFDictionaryGetCount(v->props);
    id *ks = calloc((size_t)(n ? n : 1), sizeof(id)), *vs = calloc((size_t)(n ? n : 1), sizeof(id));
    if (ks && vs) {
        CFDictionaryGetKeysAndValues(v->props, ks, vs);
        for (long i = 0; i < n; i++) if (is(ks[i], CFStringGetTypeID()) && plistable(vs[i])) CFDictionarySetValue(props, ks[i], vs[i]);
    }
    os_unfair_lock_unlock(&v->lock);
    free(ks); free(vs);
    dset(d, kSerProperties, props);
    dset(d, kSerProtocolType, proto_name(v->proto));
    dset(d, kSerServiceURL, CFURLGetString(v->url));
    id data = CFPropertyListCreateData(0, d, 100, 0, 0);           /* kCFPropertyListXMLFormat_v1_0 */
    CFRelease(d); CFRelease(props);
    return data;
}
id WSMethodInvocationCreateFromSerialization(id contract) {
    if (!contract || !is(contract, CFDataGetTypeID())) return 0;
    id pl = CFPropertyListCreateWithData(0, contract, 0, 0, 0);
    if (!pl || !is(pl, CFDictionaryGetTypeID())) { rel(pl); return 0; }
    id m = CFDictionaryGetValue(pl, KS(kSerMethodName)), pt = CFDictionaryGetValue(pl, KS(kSerProtocolType));
    id us = CFDictionaryGetValue(pl, KS(kSerServiceURL));
    id url = us && is(us, CFStringGetTypeID()) ? CFURLCreateWithString(0, us, 0) : 0;
    id inv = url && m && is(m, CFStringGetTypeID()) ? WSMethodInvocationCreate(url, m, pt) : 0;
    rel(url);
    if (inv) {
        id pv = CFDictionaryGetValue(pl, KS(kSerParamValues)), po = CFDictionaryGetValue(pl, KS(kSerParamOrder));
        if (pv && is(pv, CFDictionaryGetTypeID())) WSMethodInvocationSetParameters(inv, pv, po && is(po, CFArrayGetTypeID()) ? po : 0);
        id pr = CFDictionaryGetValue(pl, KS(kSerProperties));
        if (pr && is(pr, CFDictionaryGetTypeID())) {
            long n = CFDictionaryGetCount(pr);
            id *ks = calloc((size_t)(n ? n : 1), sizeof(id)), *vs = calloc((size_t)(n ? n : 1), sizeof(id));
            if (ks && vs) { CFDictionaryGetKeysAndValues(pr, ks, vs); for (long i = 0; i < n; i++) WSMethodInvocationSetProperty(inv, ks[i], vs[i]); }
            free(ks); free(vs);
        }
    }
    CFRelease(pl);
    return inv;
}
void WSMethodInvocationAddSerializationOverride(id inv, u64 objType, void *proc, const ws_ctx_t *context) {
    wsi_t *v = I(inv);
    if (v) add_ovr(&v->ser, objType, 0, 0, proc, context, 0);
}
void WSMethodInvocationAddDeserializationOverride(id inv, id typeNamespace, id typeName, void *proc, const ws_ctx_t *context) {
    wsi_t *v = I(inv);
    if (v && typeName) add_ovr(&v->deser, 0, typeNamespace, typeName, proc, context, 1);
}
u8 WSMethodResultIsFault(id result) {
    if (!result || !is(result, CFDictionaryGetTypeID())) return 0;
    id f = CFDictionaryGetValue(result, KS(kResultIsFault));
    return f && ((is(f, CFBooleanGetTypeID()) && CFBooleanGetValue(f)) || (is(f, CFNumberGetTypeID()) && ({ long x = 0; CFNumberGetValue(f, 11, &x); x; })));
}

/* ---- a chamada HTTP */
static int truthy(id o) {
    if (!o) return 0;
    if (is(o, CFBooleanGetTypeID())) return CFBooleanGetValue(o);
    if (is(o, CFNumberGetTypeID())) { long x = 0; CFNumberGetValue(o, 11, &x); return x != 0; }
    return 0;
}
static id hdr_string(id msg) {      /* cabeçalhos para o kWSDebug*Headers: o CFHTTPMessage serializado sem o corpo */
    id CFHTTPMessageCopyAllHeaderFields(id m);
    return msg ? CFHTTPMessageCopyAllHeaderFields(msg) : 0;
}
static id invoke_now(wsi_t *v) {
    os_unfair_lock_lock(&v->lock);
    id props = CFDictionaryCreateCopy(0, v->props);
    os_unfair_lock_unlock(&v->lock);
    eng_t e; eng_i(&e, v);
    e.nsuri = CFDictionaryGetValue(props, KS(kWSSOAPMethodNamespaceURI));
    e.headers = CFDictionaryGetValue(props, KS(kWSSOAPMessageHeaders));
    id st = CFDictionaryGetValue(props, KS(kWSSOAPBodyEncodingStyle));
    e.doc = st && CFEqual(st, KS(kWSSOAPStyleDoc));
    id body = req_doc(&e, v->method, v->params, v->order);
    if (!body) { CFRelease(props); return fault_dict(errWSInternalError, KS(kWSNetworkStreamFaultString), 0); }

    id tmpl = CFDictionaryGetValue(props, KS(kWSHTTPMessage)), ver = CFDictionaryGetValue(props, KS(kWSHTTPVersion));
    id post = cx_str("POST"), defver = cx_str("HTTP/1.1");
    id req = tmpl ? CFHTTPMessageCreateCopy(0, tmpl) : CFHTTPMessageCreateRequest(0, post, v->url, ver && is(ver, CFStringGetTypeID()) ? ver : defver);
    CFRelease(post); CFRelease(defver);
    if (!req) { CFRelease(body); CFRelease(props); return stream_fault(errWSTransportError, 1, 22, "Stream Error"); }
    id k1 = cx_str("Content-Type"), v1 = cx_str("text/xml"), k2 = cx_str("User-Agent"), v2 = cx_str("WebServicesCore (mOS)");
    CFHTTPMessageSetHeaderFieldValue(req, k1, v1);
    CFHTTPMessageSetHeaderFieldValue(req, k2, v2);
    rel(k1); rel(v1); rel(k2); rel(v2);
    if (v->proto != P_XMLRPC) {                                  /* SOAP 1.1: SOAPAction com o nome do método */
        char *m = utf(v->method), q[512];
        snprintf(q, sizeof q, "\"%s\"", m);
        id k = cx_str("SOAPAction"), val = str(q);
        CFHTTPMessageSetHeaderFieldValue(req, k, val);
        rel(k); rel(val); free(m);
    }
    id extra = CFDictionaryGetValue(props, KS(kWSHTTPExtraHeaders));
    if (extra && is(extra, CFDictionaryGetTypeID())) {
        long n = CFDictionaryGetCount(extra);
        id *ks = calloc((size_t)(n ? n : 1), sizeof(id)), *vs = calloc((size_t)(n ? n : 1), sizeof(id));
        if (ks && vs) { CFDictionaryGetKeysAndValues(extra, ks, vs); for (long i = 0; i < n; i++) CFHTTPMessageSetHeaderFieldValue(req, ks[i], vs[i]); }
        free(ks); free(vs);
    }
    CFHTTPMessageSetBody(req, body);
    id stream = CFReadStreamCreateForHTTPRequest(0, req);
    if (!stream) { CFRelease(req); CFRelease(body); CFRelease(props); return stream_fault(errWSTransportError, 1, 22, "Stream Error"); }
    CFReadStreamSetProperty(stream, (id)kCFStreamPropertyHTTPShouldAutoredirect, truthy(CFDictionaryGetValue(props, KS(kWSHTTPFollowsRedirects))) ? kCFBooleanTrue : kCFBooleanFalse);
    id px = CFDictionaryGetValue(props, KS(kWSHTTPProxy));
    if (px && is(px, CFURLGetTypeID())) {                        /* CFURL "http://host:porta" -> {HTTPProxy, HTTPPort} */
        char *u = utf(CFURLGetString(px)), *h = strstr(u, "://");
        h = h ? h + 3 : u;
        char host[256];
        size_t hn = strcspn(h, ":/");
        if (hn >= sizeof host) hn = sizeof host - 1;
        memcpy(host, h, hn); host[hn] = 0;
        long port = h[hn] == ':' ? strtol(h + hn + 1, 0, 10) : 80;
        id pd = mdict();
        dset_own(pd, kCFStreamPropertyHTTPProxyHost, str(host));
        dset_own(pd, kCFStreamPropertyHTTPProxyPort, num_i(port));
        CFReadStreamSetProperty(stream, (id)kCFStreamPropertyHTTPProxy, pd);
        CFRelease(pd); free(u);
    }
    double timeout = 0;
    id to = CFDictionaryGetValue(props, KS(kWSMethodInvocationTimeoutValue));
    if (to && is(to, CFNumberGetTypeID())) CFNumberGetValue(to, 13, &timeout);
    id result = 0, got = CFDataCreateMutable(0, 0);
    u8 buf[16384];
    if (!CFReadStreamOpen(stream)) {
        ws_serr_t se = CFReadStreamGetError(stream);
        result = stream_fault(errWSTransportError, se.domain, se.error, "Stream Error");
    } else {
        double deadline = timeout > 0 ? CFAbsoluteTimeGetCurrent() + timeout : 0;
        for (;;) {
            if (deadline) {
                long s = CFReadStreamGetStatus(stream);
                if (s != 5 && s != 7 && !CFReadStreamHasBytesAvailable(stream)) {   /* 5 = AtEnd, 7 = Error */
                    if (CFAbsoluteTimeGetCurrent() >= deadline) { result = stream_fault(errWSTimeoutError, 1, 60, "Stream Error"); break; }
                    usleep(2000);
                    continue;
                }
            }
            long n = CFReadStreamRead(stream, buf, sizeof buf);
            if (n > 0) { CFDataAppendBytes(got, buf, n); continue; }
            if (n < 0) {
                ws_serr_t se = CFReadStreamGetError(stream);
                result = stream_fault(errWSTransportError, se.domain, se.error, "Stream Error");
            }
            break;
        }
    }
    id resp = CFReadStreamCopyProperty(stream, (id)kCFStreamPropertyHTTPResponseHeader);
    CFReadStreamClose(stream);
    CFRelease(stream);
    if (!result) {
        id rn = CFDictionaryGetValue(props, KS(kWSMethodInvocationResultParameterName));
        result = reply_dict(&e, got, rn);
    }
    /* a resposta HTTP (com o corpo) vai no próprio dicionário de resultado, como no macOS 27: a propriedade
     * kWSHTTPResponseMessage da invocação continua NULL (medido no host) */
    id full = resp ? CFHTTPMessageCreateCopy(0, resp) : 0;
    if (full) CFHTTPMessageSetBody(full, got);
    if (result && !is(result, CFDictionaryGetTypeID())) { CFRelease(result); result = 0; }
    if (result) {                                                /* os campos de depuração pedidos */
        id mr = CFDictionaryCreateMutableCopy(0, 0, result);
        CFRelease(result);
        result = mr;
        dset(result, kWSHTTPResponseMessage, full);
        if (truthy(CFDictionaryGetValue(props, KS(kWSDebugOutgoingBody)))) dset_own(result, kWSDebugOutgoingBody, CFStringCreateWithBytes(0, CFDataGetBytePtr(body), CFDataGetLength(body), UTF8, 0));
        if (truthy(CFDictionaryGetValue(props, KS(kWSDebugOutgoingHeaders)))) dset_own(result, kWSDebugOutgoingHeaders, hdr_string(req));
        if (truthy(CFDictionaryGetValue(props, KS(kWSDebugIncomingBody)))) dset_own(result, kWSDebugIncomingBody, CFStringCreateWithBytes(0, CFDataGetBytePtr(got), CFDataGetLength(got), UTF8, 0));
        if (truthy(CFDictionaryGetValue(props, KS(kWSDebugIncomingHeaders)))) dset_own(result, kWSDebugIncomingHeaders, hdr_string(resp));
    }
    rel(full); rel(resp); CFRelease(got); CFRelease(req); CFRelease(body); CFRelease(props);
    return result ? result : fault_dict(errWSInternalError, KS(kWSNetworkStreamFaultString), 0);
}
id WSMethodInvocationInvoke(id inv) {
    wsi_t *v = I(inv);
    if (!v) return 0;
    return invoke_now(v);
}

/* ---- assíncrono: fio de trabalho + fonte do run loop */
void WSMethodInvocationSetCallBack(id inv, void (*cb)(id, void *, id), const ws_ctx_t *context) {
    wsi_t *v = I(inv);
    if (!v) return;
    os_unfair_lock_lock(&v->lock);
    ws_ctx_t old = v->cbctx;
    v->cb = cb;
    ctx_take(&v->cbctx, cb ? context : 0);
    os_unfair_lock_unlock(&v->lock);
    ctx_drop(&old);
}
typedef struct { wsi_t *v; int gen; } job_t;
static void deliver(void *info) {                              /* no fio do run loop */
    wsi_t *v = info;
    os_unfair_lock_lock(&v->lock);
    id r = v->pending;
    v->pending = 0;
    void (*cb)(id, void *, id) = v->cb;
    void *ci = v->cbctx.info;
    os_unfair_lock_unlock(&v->lock);
    if (!r) return;
    if (cb) cb((id)v, ci, r);                                  /* o callback solta o resultado */
    else CFRelease(r);
}
static void *worker(void *arg) {
    job_t *j = arg;
    wsi_t *v = j->v;
    id r = invoke_now(v);
    os_unfair_lock_lock(&v->lock);
    int live = v->gen == j->gen && v->source;
    void *src = v->source, *rl = v->runloop;
    if (live) { rel(v->pending); v->pending = r; r = 0; }
    v->busy = 0;
    os_unfair_lock_unlock(&v->lock);
    if (live) { CFRunLoopSourceSignal(src); CFRunLoopWakeUp(rl); }
    rel(r);                                                    /* desagendada antes de acabar: sem callback */
    CFRelease((id)v);
    free(j);
    return 0;
}
void WSMethodInvocationScheduleWithRunLoop(id inv, void *runLoop, id runLoopMode) {
    wsi_t *v = I(inv);
    if (!v || !runLoop) return;
    os_unfair_lock_lock(&v->lock);
    if (v->busy || v->source) { os_unfair_lock_unlock(&v->lock); return; }   /* já agendada */
    ws_src_ctx_t sc = {0};
    sc.info = v;
    sc.perform = deliver;
    v->source = CFRunLoopSourceCreate(0, 0, &sc);
    v->runloop = runLoop;
    v->runmode = runLoopMode ? CFRetain(runLoopMode) : 0;
    v->busy = 1;
    int gen = ++v->gen;
    void *src = v->source;
    os_unfair_lock_unlock(&v->lock);
    if (!src) { v->busy = 0; return; }
    CFRunLoopAddSource(runLoop, src, runLoopMode);
    job_t *j = calloc(1, sizeof *j);
    unsigned long t;
    if (j) { j->v = v; j->gen = gen; CFRetain((id)v); }
    if (!j || pthread_create(&t, 0, worker, j)) {
        /* sem fio: entrega a falha interna pelo mesmo caminho do run loop */
        if (j) { CFRelease((id)v); free(j); }
        os_unfair_lock_lock(&v->lock);
        v->busy = 0;
        rel(v->pending);
        v->pending = fault_dict(errWSInternalError, KS(kWSNetworkStreamFaultString), 0);
        os_unfair_lock_unlock(&v->lock);
        CFRunLoopSourceSignal(src);
        CFRunLoopWakeUp(runLoop);
        return;
    }
    pthread_detach(t);
}
void WSMethodInvocationUnscheduleFromRunLoop(id inv, void *runLoop, id runLoopMode) {
    wsi_t *v = I(inv);
    if (!v) return;
    os_unfair_lock_lock(&v->lock);
    void *src = v->source, *rl = v->runloop;
    if (!src || (runLoop && rl != runLoop)) { os_unfair_lock_unlock(&v->lock); return; }
    v->source = 0; v->runloop = 0;
    v->gen++;                                                  /* um fio ainda rodando descarta o resultado */
    id pend = v->pending, mode = v->runmode;
    v->pending = 0; v->runmode = 0;
    os_unfair_lock_unlock(&v->lock);
    CFRunLoopRemoveSource(rl, src, runLoopMode ? runLoopMode : mode);
    CFRunLoopSourceInvalidate(src);
    CFRelease((id)src);
    rel(pend); rel(mode);
}
