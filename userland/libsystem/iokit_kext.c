/*
 * mOS libSystem — KextManager (IOKit/kext/KextManager.h).
 *
 * O mOS não carrega extensões de kernel: o kernel é um binário só e os drivers entram na compilação. Não há kext
 * instalado para achar nem como carregar um. As respostas seguem o que o macOS devolve nesses casos:
 *   - achar o bundle de um identificador: NULL (kext não encontrado);
 *   - carregar: kOSKextReturnNotPrivileged para quem não é root (o kextd exige root) e kOSKextReturnUnsupported
 *     para o root;
 *   - descarregar: kOSKextReturnNotFound, porque nenhum kext está carregado.
 * KextManagerCopyLoadedKextInfo (corpus2.c) devolve o dicionário vazio dos carregados.
 *
 * OSKext (IOKit/kext/OSKext.h, a API do kextutil/kextload): os objetos são de verdade. OSKextCreate e
 * OSKextCreateKextsFromURL leem o Info.plist do bundle .kext (e dos plug-ins em Contents/PlugIns), guardam o
 * identificador, as versões (CFBundleVersion/OSBundleCompatibleVersion, no formato OSKextVersion do libkern), as
 * dependências (OSBundleLibraries) e as personalidades (IOKitPersonalities). As consultas, a validação do Info.plist
 * e a resolução de dependências entre os kexts abertos funcionam. O que exige o kernel responde como um kernel sem
 * extensões: nada carregado (IsLoaded/IsStarted falsos, CopyLoadedKextInfo vazio), carregar/iniciar devolve
 * kOSKextReturnNotPrivileged ou kOSKextReturnUnsupported, mandar personalidades ao kernel kOSKextReturnUnsupported.
 * O mOS não confere assinatura de código: OSKextIsAuthentic/Authenticate respondem "não autêntico".
 */
#include "iokit_priv.h"

int geteuid(void);

typedef int OSReturn;
/* libkern_kext_err(code) = sys_libkern (err_system 0x37) | sub_libkern_kext (err_sub 2) | code */
#define OSKEXT_ERR(code) ((OSReturn)((0x37u << 26) | (2u << 14) | (u32)(code)))
#define kOSKextReturnNotPrivileged   OSKEXT_ERR(0x4)
#define kOSKextReturnInvalidArgument OSKEXT_ERR(0x5)
#define kOSKextReturnNotFound        OSKEXT_ERR(0x6)
#define kOSKextReturnUnsupported     OSKEXT_ERR(0x9)
#define kOSKextReturnNotLoaded       OSKEXT_ERR(0x16)

id KextManagerCreateURLForBundleIdentifier(void *alloc, id kext_id) {
    (void)alloc; (void)kext_id;
    return 0;
}
static OSReturn load_result(void) { return geteuid() ? kOSKextReturnNotPrivileged : kOSKextReturnUnsupported; }
OSReturn KextManagerLoadKextWithIdentifier(id kext_id, id dependency_urls) {
    (void)dependency_urls;
    if (!kext_id || !cx_is_str(kext_id)) return kOSKextReturnInvalidArgument;
    return load_result();
}
OSReturn KextManagerLoadKextWithURL(id kext_url, id dependency_urls) {
    (void)dependency_urls;
    if (!kext_url) return kOSKextReturnInvalidArgument;
    return load_result();
}
OSReturn KextManagerUnloadKextWithIdentifier(id kext_id) {
    if (!kext_id || !cx_is_str(kext_id)) return kOSKextReturnInvalidArgument;
    return kOSKextReturnNotFound;
}

int vsnprintf(char *b, size_t n, const char *fmt, __builtin_va_list ap);
void objc_setAssociatedObject(id o, const void *k, id v, u64 policy);
id objc_getAssociatedObject(id o, const void *k);
id OSKextGetKextWithIdentifier(id ident);
/* CFString de um literal, criado uma vez e guardado (as chaves do Info.plist e os caminhos fixos) */
static id S(const char *lit) {
    static struct { const char *p; id s; } tab[48];
    for (int i = 0; i < 48; i++) {
        if (tab[i].p == lit) return tab[i].s;
        if (!tab[i].p) { tab[i].p = lit; tab[i].s = cx_str(lit); return tab[i].s; }
    }
    return cx_str(lit);                               /* não acontece: há menos literais que posições */
}

/* ================================================================ OSKextVersion (libkern/OSKextLib.h)
 * MMMMM.mm.rr[s nnn]: maior até 99999, menor e revisão até 99, estágio d (desenvolvimento), a (alfa), b (beta),
 * f/fc (candidato) com nível até 255; sem estágio = final. Valor = maior*1e8 + menor*1e6 + rev*1e4 + estágio*1e3 +
 * nível; -1 = inválida. */
typedef long long OSKextVersion;
enum { VS_INVALID = 0, VS_DEVEL = 1, VS_ALPHA = 3, VS_BETA = 5, VS_CAND = 7, VS_RELEASE = 9 };
OSKextVersion OSKextParseVersionString(const char *s) {
    if (!s) return -1;
    long long part[3] = {0, 0, 0}, lim[3] = {99999, 99, 99};
    int np = 0;
    while (*s == ' ' || *s == '\t') s++;
    for (; np < 3; np++) {
        if (*s < '0' || *s > '9') { if (!np) return -1; break; }
        long long v = 0;
        int nd = 0;
        while (*s >= '0' && *s <= '9') { v = v * 10 + (*s++ - '0'); if (++nd > 5) return -1; }
        if (v > lim[np]) return -1;
        part[np] = v;
        if (*s != '.') { np++; break; }
        s++;
    }
    int stage = VS_RELEASE;
    long long level = 0;
    if (*s == 'd') stage = VS_DEVEL;
    else if (*s == 'a') stage = VS_ALPHA;
    else if (*s == 'b') stage = VS_BETA;
    else if (*s == 'f') stage = VS_CAND;
    if (stage != VS_RELEASE) {
        s++;
        if (stage == VS_CAND && *s == 'c') s++;
        if (*s < '0' || *s > '9') return -1;
        while (*s >= '0' && *s <= '9') { level = level * 10 + (*s++ - '0'); if (level > 255) return -1; }
        if (!level && stage != VS_DEVEL) return -1;          /* "a0", "b0", "fc0" não existem */
    }
    while (*s == ' ' || *s == '\t') s++;
    if (*s) return -1;
    return part[0] * 100000000LL + part[1] * 1000000LL + part[2] * 10000LL + stage * 1000LL + level;
}
OSKextVersion OSKextParseVersionCFString(id s) { return s && cx_is_str(s) ? OSKextParseVersionString(cx_cstr(s)) : -1; }
/* buffer de pelo menos kOSKextVersionMaxLength (20) bytes */
u8 OSKextVersionGetString(OSKextVersion v, char *buf, size_t n) {
    if (!buf || n < 20) return 0;
    if (v < 0) { snprintf(buf, n, "(invalid)"); return 1; }
    long long major = v / 100000000LL, minor = v / 1000000LL % 100, rev = v / 10000LL % 100;
    int stage = (int)(v / 1000 % 10), level = (int)(v % 1000);
    int k = snprintf(buf, n, "%lld.%lld", major, minor);
    if (rev) k += snprintf(buf + k, n - (size_t)k, ".%lld", rev);
    const char *st = stage == VS_DEVEL ? "d" : stage == VS_ALPHA ? "a" : stage == VS_BETA ? "b" : stage == VS_CAND ? "fc" : 0;
    if (st) snprintf(buf + k, n - (size_t)k, "%s%d", st, level);
    return 1;
}

/* ================================================================ objetos OSKext */
typedef struct { id url, info, path; OSKextVersion vers, compat; int plugin; id container; } kext_t;
static cx_class_t OSKext_c, OSKext_m;
static int kext_ready;
static id g_all;                                    /* NSMutableArray de todos os kexts abertos */
static void *kiv(id o) { return (u8 *)o + sizeof(void *); }
enum { TID_OSKEXT = 0x2D0 };
static u64 kext_tid(id s, SEL c) { (void)s; (void)c; return TID_OSKEXT; }
static void kext_init(void) {
    if (kext_ready) return;
    cx_class_t *ns = cx_class_named("NSObject");
    if (!ns) return;
    cx_define_class(&OSKext_c, &OSKext_m, "__OSKext", ns, (u32)sizeof(kext_t));
    cx_add_method(&OSKext_c, "_cfTypeID", (void *)kext_tid);
    g_all = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    kext_ready = 1;
}
u64 OSKextGetTypeID(void) { return TID_OSKEXT; }
static int is_kext(id k) { return k && kext_ready && object_getClass(k) == &OSKext_c; }
static kext_t *KX(id k) { return (kext_t *)kiv(k); }
static id info_get(id k, const char *key) {
    id d = is_kext(k) ? KX(k)->info : 0;
    return d ? MSG(id, d, "objectForKey:", S(key)) : 0;
}
static int info_bool(id k, const char *key) {
    id v = info_get(k, key);
    if (!v) return 0;
    if (cx_is_str(v)) { const char *s = cx_cstr(v); return s && (!strcmp(s, "Yes") || !strcmp(s, "YES") || !strcmp(s, "true")); }
    int ok;
    return (int)iok_int_of(v, &ok);
}
static id path_of_url(id url) { return url ? MSG0(id, url, "path") : 0; }
static id kext_open(id url, int plugin, id container) {
    id path = path_of_url(url);
    if (!path) return 0;
    for (u64 i = 0; i < MSG0(u64, g_all, "count"); i++) {      /* o mesmo bundle devolve o mesmo objeto */
        id k = MSG(id, g_all, "objectAtIndex:", i);
        if (MSG(BOOL, KX(k)->path, "isEqualToString:", path)) return objc_retain(k);
    }
    id b = MSG(id, (id)cx_class_named("NSBundle"), "bundleWithPath:", path);
    id info = b ? MSG0(id, b, "infoDictionary") : 0;
    if (!info || !MSG0(u64, info, "count")) return 0;
    id k = cx_alloc_instance(&OSKext_c);
    if (!k) return 0;
    kext_t *x = KX(k);
    x->url = objc_retain(url);
    x->path = objc_retain(path);
    x->info = MSG0(id, info, "mutableCopy");   /* +1 da cópia */
    x->vers = OSKextParseVersionCFString(MSG(id, info, "objectForKey:", S("CFBundleVersion")));
    id cv = MSG(id, info, "objectForKey:", S("OSBundleCompatibleVersion"));
    x->compat = cv ? OSKextParseVersionCFString(cv) : -1;
    x->plugin = plugin;
    x->container = container;                       /* não retido: o contêiner vive em g_all */
    MSG(void, g_all, "addObject:", k);
    return k;
}
static id fm(void) { return MSG0(id, (id)cx_class_named("NSFileManager"), "defaultManager"); }
static int has_suffix(const char *s, const char *suf) {
    size_t a = s ? strlen(s) : 0, b = strlen(suf);
    return a >= b && !strcmp(s + a - b, suf);
}
static id url_for_path(id path) { return MSG(id, (id)cx_class_named("NSURL"), "fileURLWithPath:", path); }
/* o kext e os plug-ins dele (Contents/PlugIns ou PlugIns, um nível) */
static void kext_open_with_plugins(id url, id out) {
    id k = kext_open(url, 0, 0);
    if (!k) return;
    MSG(void, out, "addObject:", k);
    const char *dirs[] = {"Contents/PlugIns", "PlugIns"};
    for (int d = 0; d < 2; d++) {
        id pdir = MSG(id, KX(k)->path, "stringByAppendingPathComponent:", S(dirs[d]));
        id names = MSG(id, fm(), "contentsOfDirectoryAtPath:error:", pdir, (id)0);
        u64 n = names ? MSG0(u64, names, "count") : 0;
        for (u64 i = 0; i < n; i++) {
            id nm = MSG(id, names, "objectAtIndex:", i);
            if (!has_suffix(cx_cstr(nm), ".kext")) continue;
            id pk = kext_open(url_for_path(MSG(id, pdir, "stringByAppendingPathComponent:", nm)), 1, k);
            if (pk) { MSG(void, out, "addObject:", pk); objc_release(pk); }
        }
    }
    objc_release(k);
}
id OSKextCreate(void *alloc, id url) {
    (void)alloc;
    kext_init();
    return kext_ready && url ? kext_open(url, 0, 0) : 0;
}
/* um .kext ou uma pasta de .kext (como /Library/Extensions) */
id OSKextCreateKextsFromURL(void *alloc, id url) {
    (void)alloc;
    kext_init();
    id path = kext_ready ? path_of_url(url) : 0;
    if (!path) return 0;
    id out = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    if (has_suffix(cx_cstr(path), ".kext")) kext_open_with_plugins(url, out);
    else {
        id names = MSG(id, fm(), "contentsOfDirectoryAtPath:error:", path, (id)0);
        u64 n = names ? MSG0(u64, names, "count") : 0;
        for (u64 i = 0; i < n; i++) {
            id nm = MSG(id, names, "objectAtIndex:", i);
            if (has_suffix(cx_cstr(nm), ".kext")) kext_open_with_plugins(url_for_path(MSG(id, path, "stringByAppendingPathComponent:", nm)), out);
        }
    }
    return out;
}
id OSKextCreateKextsFromURLs(void *alloc, id urls) {
    kext_init();
    id out = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    u64 n = urls ? MSG0(u64, urls, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id a = OSKextCreateKextsFromURL(alloc, MSG(id, urls, "objectAtIndex:", i));
        if (a) { MSG(void, out, "addObjectsFromArray:", a); objc_release(a); }
    }
    return out;
}
/* procurar pelo identificador nas pastas de extensões do sistema: o mOS não tem nenhuma instalada */
id OSKextCreateWithIdentifier(void *alloc, id ident) {
    (void)alloc;
    kext_init();
    id k = OSKextGetKextWithIdentifier(ident);
    return k ? objc_retain(k) : 0;
}
id OSKextGetAllKexts(void) { kext_init(); return g_all; }
id OSKextGetKextWithURL(id url) {
    id path = path_of_url(url);
    for (u64 i = 0; path && kext_ready && i < MSG0(u64, g_all, "count"); i++) {
        id k = MSG(id, g_all, "objectAtIndex:", i);
        if (MSG(BOOL, KX(k)->path, "isEqualToString:", path)) return k;
    }
    return 0;
}
id OSKextGetIdentifier(id k) { return info_get(k, "CFBundleIdentifier"); }
static int same_id(id k, id ident) { id i = OSKextGetIdentifier(k); return i && ident && MSG(BOOL, i, "isEqual:", ident); }
id OSKextCopyKextsWithIdentifier(id ident) {
    kext_init();
    id out = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    for (u64 i = 0; ident && i < MSG0(u64, g_all, "count"); i++) {
        id k = MSG(id, g_all, "objectAtIndex:", i);
        if (same_id(k, ident)) MSG(void, out, "addObject:", k);
    }
    return out;
}
id OSKextCopyKextsWithIdentifiers(id idents) {
    kext_init();
    id out = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    u64 n = idents ? MSG0(u64, idents, "count") : 0;
    for (u64 j = 0; j < n; j++) {
        id a = OSKextCopyKextsWithIdentifier(MSG(id, idents, "objectAtIndex:", j));
        if (a) { MSG(void, out, "addObjectsFromArray:", a); objc_release(a); }
    }
    return out;
}
/* com várias versões abertas, a de versão mais alta */
id OSKextGetKextWithIdentifier(id ident) {
    id best = 0;
    for (u64 i = 0; ident && kext_ready && i < MSG0(u64, g_all, "count"); i++) {
        id k = MSG(id, g_all, "objectAtIndex:", i);
        if (same_id(k, ident) && (!best || KX(k)->vers > KX(best)->vers)) best = k;
    }
    return best;
}
id OSKextGetKextWithIdentifierAndVersion(id ident, OSKextVersion v) {
    for (u64 i = 0; ident && kext_ready && i < MSG0(u64, g_all, "count"); i++) {
        id k = MSG(id, g_all, "objectAtIndex:", i);
        if (same_id(k, ident) && KX(k)->vers == v) return k;
    }
    return 0;
}
id OSKextGetURL(id k) { return is_kext(k) ? KX(k)->url : 0; }
id OSKextGetValueForInfoDictionaryKey(id k, id key) { return is_kext(k) && key ? MSG(id, KX(k)->info, "objectForKey:", key) : 0; }
id OSKextCopyInfoDictionary(id k) { return is_kext(k) ? MSG0(id, KX(k)->info, "mutableCopy") : 0; }
/* relê o Info.plist do disco na próxima consulta (aqui, já) */
void OSKextFlushInfoDictionary(id k) {
    id list = is_kext(k) ? 0 : g_all;
    u64 n = list ? MSG0(u64, list, "count") : 1;
    for (u64 i = 0; kext_ready && i < n; i++) {
        id x = list ? MSG(id, list, "objectAtIndex:", i) : k;
        if (!is_kext(x)) continue;
        id b = MSG(id, (id)cx_class_named("NSBundle"), "bundleWithPath:", KX(x)->path);
        id info = b ? MSG0(id, b, "infoDictionary") : 0;
        if (!info) continue;
        objc_release(KX(x)->info);
        KX(x)->info = MSG0(id, info, "mutableCopy");   /* +1 da cópia */
    }
}
OSKextVersion OSKextGetVersion(id k) { return is_kext(k) ? KX(k)->vers : -1; }
OSKextVersion OSKextGetCompatibleVersion(id k) { return is_kext(k) ? KX(k)->compat : -1; }
/* compatível: a versão pedida está entre a compatível declarada e a atual */
u8 OSKextIsCompatibleWithVersion(id k, OSKextVersion v) {
    return is_kext(k) && KX(k)->compat > 0 && v >= KX(k)->compat && v <= KX(k)->vers;
}
id OSKextGetCompatibleKextWithIdentifier(id ident, OSKextVersion v) {
    id best = 0;
    for (u64 i = 0; ident && kext_ready && i < MSG0(u64, g_all, "count"); i++) {
        id k = MSG(id, g_all, "objectAtIndex:", i);
        if (same_id(k, ident) && OSKextIsCompatibleWithVersion(k, v) && (!best || KX(k)->vers > KX(best)->vers)) best = k;
    }
    return best;
}
u8 OSKextIsKernelComponent(id k) { return (u8)info_bool(k, "OSKernelResource"); }
u8 OSKextIsInterface(id k) { return (u8)info_bool(k, "OSBundleIsInterface"); }
u8 OSKextIsLibrary(id k) { return is_kext(k) && KX(k)->compat > 0; }
u8 OSKextDeclaresExecutable(id k) { return info_get(k, "CFBundleExecutable") != 0; }
u8 OSKextIsPlugin(id k) { return is_kext(k) && KX(k)->plugin; }
id OSKextCopyContainerForPluginKext(id k) { return is_kext(k) && KX(k)->container ? objc_retain(KX(k)->container) : 0; }
id OSKextCopyExecutableName(id k) { id e = info_get(k, "CFBundleExecutable"); return e ? objc_retain(e) : 0; }
/* Contents/MacOS/<executável> no formato de bundle novo, <executável> na raiz no antigo */
id OSKextGetExecutableURL(id k) {
    id e = info_get(k, "CFBundleExecutable");
    if (!e) return 0;
    id dir = MSG(id, KX(k)->path, "stringByAppendingPathComponent:", S("Contents/MacOS"));
    id p = MSG(id, dir, "stringByAppendingPathComponent:", e);
    if (!MSG(BOOL, fm(), "fileExistsAtPath:", p)) p = MSG(id, KX(k)->path, "stringByAppendingPathComponent:", e);
    return url_for_path(p);
}
/* validade do Info.plist: identificador, versão bem formada, tipo KEXT, compatível <= atual */
u8 OSKextIsValid(id k) {
    if (!is_kext(k)) return 0;
    id t = info_get(k, "CFBundlePackageType");
    if (!OSKextGetIdentifier(k) || KX(k)->vers < 0) return 0;
    if (t && cx_is_str(t) && strcmp(cx_cstr(t), "KEXT")) return 0;
    if (info_get(k, "OSBundleCompatibleVersion") && (KX(k)->compat < 0 || KX(k)->compat > KX(k)->vers)) return 0;
    return 1;
}
u8 OSKextValidate(id k) { return OSKextIsValid(k); }
/* sem verificação de assinatura no mOS */
u8 OSKextIsAuthentic(id k) { (void)k; return 0; }
u8 OSKextAuthenticate(id k) { (void)k; return 0; }
u8 OSKextIsSigned(id k) {
    if (!is_kext(k)) return 0;
    id p = MSG(id, KX(k)->path, "stringByAppendingPathComponent:", S("Contents/_CodeSignature/CodeResources"));
    return MSG(BOOL, fm(), "fileExistsAtPath:", p);
}
/* dependências declaradas (OSBundleLibraries: identificador -> versão), resolvidas entre os kexts abertos */
id OSKextCopyDeclaredDependencies(id k, u8 need_all) {
    id libs = info_get(k, "OSBundleLibraries");
    id out = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    id keys = libs ? MSG0(id, libs, "allKeys") : 0;
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id ident = MSG(id, keys, "objectAtIndex:", i);
        OSKextVersion want = OSKextParseVersionCFString(MSG(id, libs, "objectForKey:", ident));
        id dep = OSKextGetCompatibleKextWithIdentifier(ident, want);
        if (dep) MSG(void, out, "addObject:", dep);
        else if (need_all) { objc_release(out); return 0; }
    }
    return out;
}
u8 OSKextResolveDependencies(id k) {
    id d = OSKextCopyDeclaredDependencies(k, 1);
    if (d) objc_release(d);
    return d != 0;
}
u8 OSKextValidateDependencies(id k) { return OSKextResolveDependencies(k); }
u8 OSKextAuthenticateDependencies(id k) { (void)k; return 0; }
void OSKextFlushDependencies(id k) { (void)k; }        /* nada em cache: cada consulta resolve de novo */
u8 OSKextDependsOnKext(id k, id lib, u8 direct) {
    (void)direct;
    id d = OSKextCopyDeclaredDependencies(k, 0);
    u8 r = d && lib && MSG(BOOL, d, "containsObject:", lib);
    if (d) objc_release(d);
    return r;
}
id OSKextCopyPersonalitiesArray(id k) {
    id p = info_get(k, "IOKitPersonalities");
    return p ? objc_retain(MSG0(id, p, "allValues")) : objc_retain(MSG0(id, (id)cx_class_named("NSArray"), "array"));
}
id OSKextCopyPersonalitiesOfKexts(id kexts) {
    id out = objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    u64 n = kexts ? MSG0(u64, kexts, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id a = OSKextCopyPersonalitiesArray(MSG(id, kexts, "objectAtIndex:", i));
        if (a) { MSG(void, out, "addObjectsFromArray:", a); objc_release(a); }
    }
    return out;
}
/* o que depende do kernel: nenhum kext carregado no mOS */
u8 OSKextIsLoaded(id k) { (void)k; return 0; }
u8 OSKextIsStarted(id k) { (void)k; return 0; }
u8 OSKextIsLoadable(id k) { (void)k; return 0; }
u8 OSKextOtherVersionIsLoaded(id k, u8 *same_uuid) { (void)k; if (same_uuid) *same_uuid = 0; return 0; }
u64 OSKextGetLoadAddress(id k) { (void)k; return 0; }
id OSKextCopyLoadedKextInfo(id idents, id keys) { (void)idents; (void)keys; return iok_dict(); }
OSReturn OSKextReadLoadedKextInfo(id kexts, u8 flush) { (void)kexts; (void)flush; return 0; }   /* sucesso: nada a marcar */
void OSKextFlushLoadInfo(id k, u8 flush_deps) { (void)k; (void)flush_deps; }
OSReturn OSKextLoad(id k) { return is_kext(k) ? load_result() : kOSKextReturnInvalidArgument; }
OSReturn OSKextStart(id k) { return is_kext(k) ? load_result() : kOSKextReturnInvalidArgument; }
OSReturn OSKextStop(id k) { return is_kext(k) ? kOSKextReturnNotLoaded : kOSKextReturnInvalidArgument; }
OSReturn OSKextUnload(id k, u8 personalities_too) { (void)personalities_too; return is_kext(k) ? kOSKextReturnNotLoaded : kOSKextReturnInvalidArgument; }
OSReturn OSKextUnloadKextWithIdentifier(id ident, u8 personalities_too) {
    (void)personalities_too;
    return ident && cx_is_str(ident) ? kOSKextReturnNotLoaded : kOSKextReturnInvalidArgument;
}
OSReturn OSKextSendPersonalitiesToKernel(id personalities) { (void)personalities; return geteuid() ? kOSKextReturnNotPrivileged : kOSKextReturnUnsupported; }
OSReturn OSKextSendKextPersonalitiesToKernel(id k, id names) { (void)k; (void)names; return OSKextSendPersonalitiesToKernel(0); }
OSReturn OSKextSendPersonalitiesOfKextsToKernel(id kexts, u8 reset) { (void)kexts; (void)reset; return OSKextSendPersonalitiesToKernel(0); }
OSReturn OSKextRemoveKextPersonalitiesFromKernel(id k) { (void)k; return OSKextSendPersonalitiesToKernel(0); }
OSReturn OSKextRemovePersonalitiesForIdentifierFromKernel(id ident) { (void)ident; return OSKextSendPersonalitiesToKernel(0); }
/* as pastas de extensões do sistema, as mesmas do macOS */
id OSKextGetSystemExtensionsFolderURLs(void) {
    static id urls;
    if (!urls) {
        id a = MSG0(id, (id)cx_class_named("NSMutableArray"), "array");
        MSG(void, a, "addObject:", url_for_path(S("/System/Library/Extensions")));
        MSG(void, a, "addObject:", url_for_path(S("/Library/Extensions")));
        urls = objc_retain(a);
    }
    return urls;
}

/* ================================================================ log (OSKextLogSpec) */
typedef void (*kext_log_fn)(id kext, u32 spec, const char *fmt, ...);
static kext_log_fn g_log_fn;
static u32 g_log_filter_user = 0x00000ff2, g_log_filter_kernel = 0x00000ff2;   /* kOSKextLogWarningLevel | todos */
static int g_records_diag;
static u8 g_uses_caches = 1, g_safe_boot;
void OSKextSetLogOutputFunction(kext_log_fn fn) { g_log_fn = fn; }
void OSKextSetLogFilter(u32 filter, u8 kernel) { if (kernel) g_log_filter_kernel = filter; else g_log_filter_user = filter; }
u32 OSKextGetLogFilter(u8 kernel) { return kernel ? g_log_filter_kernel : g_log_filter_user; }
/* nível (bits 0-3) até o do filtro; e ao menos um bit de área em comum (bits 4-11) */
static int log_passes(u32 spec) {
    u32 f = g_log_filter_user;
    return (spec & 0xf) <= (f & 0xf) && (!(spec & 0xff0) || (spec & f & 0xff0));
}
void OSKextVLog(id k, u32 spec, const char *fmt, __builtin_va_list ap) {
    (void)k;
    if (!fmt || !log_passes(spec)) return;
    char b[1024];
    vsnprintf(b, sizeof b, fmt, ap);
    if (g_log_fn) { g_log_fn(k, spec, "%s", b); return; }
    size_t n = strlen(b);
    write(2, b, n);
    if (!n || b[n - 1] != '\n') write(2, "\n", 1);
}
void OSKextLog(id k, u32 spec, const char *fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    OSKextVLog(k, spec, fmt, ap);
    __builtin_va_end(ap);
}
void OSKextVLogCFString(id k, u32 spec, id fmt, __builtin_va_list ap) {
    if (fmt && cx_is_str(fmt)) OSKextVLog(k, spec, cx_cstr(fmt), ap);
}
void OSKextLogCFString(id k, u32 spec, id fmt, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    OSKextVLogCFString(k, spec, fmt, ap);
    __builtin_va_end(ap);
}
static const char k_log_enabled;
void OSKextSetLoggingEnabled(id k, u8 on) {
    if (!is_kext(k)) return;
    id v = on ? iok_bool(1) : 0;
    objc_setAssociatedObject(k, &k_log_enabled, v, 1);
    if (v) objc_release(v);
}
u8 OSKextIsLoggingEnabled(id k) { return is_kext(k) && objc_getAssociatedObject(k, &k_log_enabled) != 0; }
u8 OSKextHasLogOrDebugFlags(id k) { return OSKextIsLoggingEnabled(k) || info_bool(k, "OSBundleEnableKextLogging"); }
void OSKextSetRecordsDiagnostics(u32 flags) { g_records_diag = (int)flags; }
u32 OSKextGetRecordsDiagnostics(void) { return (u32)g_records_diag; }
/* diagnósticos: só os de validação que este arquivo confere (Info.plist) */
id OSKextCopyDiagnostics(id k, u32 types) {
    (void)types;
    id d = iok_dict();
    if (is_kext(k) && !OSKextIsValid(k)) {
        id v = iok_dict();
        id t = iok_bool(1);
        MSG(void, v, "setObject:forKey:", t, S("Info dictionary missing required property/value"));
        objc_release(t);
        MSG(void, d, "setObject:forKey:", v, S("Validation Failures"));
        objc_release(v);
    }
    return d;
}
void OSKextFlushDiagnostics(id k, u32 types) { (void)k; (void)types; }
void OSKextLogDiagnostics(id k, u32 types) {
    id d = OSKextCopyDiagnostics(k, types);
    if (d && MSG0(u64, d, "count")) OSKextLog(k, 0x2, "%s: o Info.plist é inválido", cx_cstr(OSKextGetIdentifier(k)) ? cx_cstr(OSKextGetIdentifier(k)) : "?");
    if (d) objc_release(d);
}
void OSKextSetUsesCaches(u8 on) { g_uses_caches = on; }
u8 OSKextGetUsesCaches(void) { return g_uses_caches; }
void OSKextSetSimulatedSafeBoot(u8 on) { g_safe_boot = on; }
u8 OSKextGetSimulatedSafeBoot(void) { return g_safe_boot; }
u8 OSKextGetActualSafeBoot(void) { return 0; }                /* o mOS não tem modo seguro de boot */
/* em modo seguro só carrega o que declara OSBundleRequired (qualquer valor menos "Safe Boot" explícito vale) */
u8 OSKextIsLoadableInSafeBoot(id k) { return info_get(k, "OSBundleRequired") != 0; }
u8 OSKextDependenciesAreLoadableInSafeBoot(id k) {
    id d = OSKextCopyDeclaredDependencies(k, 1);
    u8 ok = d != 0;
    for (u64 i = 0; d && ok && i < MSG0(u64, d, "count"); i++) ok = OSKextIsLoadableInSafeBoot(MSG(id, d, "objectAtIndex:", i));
    if (d) objc_release(d);
    return ok;
}
