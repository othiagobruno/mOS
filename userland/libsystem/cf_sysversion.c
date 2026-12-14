/*
 * mOS libSystem — versão do sistema no CoreFoundation (SPI _CFCopySystemVersionDictionary e chaves _kCFSystemVersion*).
 *
 * No macOS o dicionário vem do /System/Library/CoreServices/SystemVersion.plist. O mOS não tem esse arquivo: o
 * dicionário sai dos mesmos valores do sysctl (kern.osproductversion e kern.osversion, sysctl.c), os que o
 * NSProcessInfo e o #available do Swift já usam. Assim todo caminho que pergunta a versão recebe a mesma resposta.
 *
 * Chaves do dicionário (as do SystemVersion.plist): ProductName ("macOS"), ProductVersion, ProductUserVisibleVersion
 * e ProductBuildVersion. ProductVersionExtra (resposta rápida de segurança) só existe quando há uma, e aqui não há.
 * ProductCopyright fica de fora: o mOS não tem o texto de copyright da Apple.
 * _CFCopySystemVersionDictionaryValue devolve uma cópia (+1) do valor ou NULL. _CFCopyServerVersionDictionary devolve
 * NULL, como num Mac sem o macOS Server.
 */
#include "foundation.h"
#include "mos_versao_os.h"

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } cfsv_cf_t;
#define CFCONST(var, text) \
    static cfsv_cf_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_s;

CFCONST(_kCFSystemVersionProductNameKey, "ProductName")
CFCONST(_kCFSystemVersionProductCopyrightKey, "ProductCopyright")
CFCONST(_kCFSystemVersionProductVersionKey, "ProductVersion")
CFCONST(_kCFSystemVersionProductVersionExtraKey, "ProductVersionExtra")
CFCONST(_kCFSystemVersionProductUserVisibleVersionKey, "ProductUserVisibleVersion")
CFCONST(_kCFSystemVersionBuildVersionKey, "ProductBuildVersion")
/* rótulos ("Version 14.0 (Build 23A344)"): o CF devolve as palavras, não os valores */
CFCONST(_kCFSystemVersionProductVersionStringKey, "Version")
CFCONST(_kCFSystemVersionBuildStringKey, "Build")
/* chave da versão curta ("14.0") nos dicionários de versão que o CF monta para quem pergunta a versão do sistema */
CFCONST(_kCFSystemVersionShortVersionStringKey, "ShortVersionString")

extern const char kCFTypeDictionaryKeyCallBacks[];
extern const char kCFTypeDictionaryValueCallBacks[];
id CFDictionaryCreateMutable(void *alloc, long cap, const void *k, const void *v);
void CFDictionarySetValue(id d, id k, id v);
const void *CFDictionaryGetValue(id d, const void *k);
id CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
const void *CFRetain(const void *o);
void CFRelease(id o);
int sysctlbyname(const char *name, void *old, size_t *oldlen, void *newp, size_t newlen);

#define CFSV_UTF8 0x08000100u

static void cfsv_put(id d, const void *key, const char *val) {
    if (!val || !val[0]) return;
    id s = CFStringCreateWithCString(0, val, CFSV_UTF8);
    if (!s) return;
    CFDictionarySetValue(d, (id)key, s);
    CFRelease(s);
}

static void cfsv_sysctl(const char *name, char *out, size_t cap, const char *def) {
    size_t n = cap - 1;
    out[0] = 0;
    if (sysctlbyname(name, out, &n, 0, 0) == 0 && n > 0 && n < cap) out[n] = 0;
    else out[0] = 0;
    if (!out[0]) {
        size_t i = 0;
        for (; def[i] && i < cap - 1; i++) out[i] = def[i];
        out[i] = 0;
    }
}

/* +1, como no CF (o chamador faz CFRelease) */
id _CFCopySystemVersionDictionary(void) {
    char ver[64], build[64];
    cfsv_sysctl("kern.osproductversion", ver, sizeof ver, MOS_OS_PRODUTO);
    cfsv_sysctl("kern.osversion", build, sizeof build, MOS_OS_BUILD);
    id d = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    if (!d) return 0;
    cfsv_put(d, _kCFSystemVersionProductNameKey, "macOS");
    cfsv_put(d, _kCFSystemVersionProductVersionKey, ver);
    cfsv_put(d, _kCFSystemVersionProductUserVisibleVersionKey, ver);
    cfsv_put(d, _kCFSystemVersionBuildVersionKey, build);
    return d;
}

id _CFCopySystemVersionDictionaryValue(const void *key) {
    if (!key) return 0;
    id d = _CFCopySystemVersionDictionary();
    if (!d) return 0;
    const void *v = CFDictionaryGetValue(d, key);
    if (v) CFRetain(v);
    CFRelease(d);
    return (id)v;
}

id _CFCopyServerVersionDictionary(void) { return 0; }
