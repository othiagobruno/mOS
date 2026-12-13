/*
 * mOS libSystem — o "runtime" do CoreFoundation que o SDK exporta fora das coleções: identidade do processo
 * (_CFGetEUID, _CFProcessPath, _CFArgv...), testes de classe (_NSIsNS*), retain/release fora do ObjC
 * (_CFNonObjC*, _CFTryRetain), TSD do CF (_CFGetTSD/_CFSetTSD), pools de autorelease, terminação súbita,
 * log (CFLog, _CFLogvEx, CFShowStr), ordenação (CFQSortArray, CFMergeSortArray, CFSortIndexes), alocadores
 * novos do macOS 15 (CFAllocatorAllocateTyped...), versão do sistema e usuário (CFCopyUserName...).
 *
 * No mOS todo objeto CF é um objeto ObjC (ponte toll-free completa): CFArray = NSArray, CFString = NSString etc.
 * Por isso _CFIsObjC responde sim para qualquer objeto e os _CFNonObjC* fazem o mesmo que CFRetain/CFEqual.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *p);
i32 cx_retain_count(id o);
int cx_is_immortal(id o);
const void *CFRetain(const void *o);
void CFRelease(id o);
u8 CFEqual(id a, id b);
u64 CFHash(id o);
u64 CFGetTypeID(id o);
long CFStringGetLength(id s);
long CFStringGetBytes(id s, long loc, long len, u32 enc, u8 loss, u8 ext, u8 *buf, long max, long *used);
id CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
id CFURLCreateWithFileSystemPath(void *alloc, id path, long style, u8 isDir);
id CFCopyHomeDirectoryURL(void);
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id a, id v);
long CFArrayGetCount(id a);
id CFArrayGetValueAtIndex(id a, long i);
const void *CFDictionaryGetValue(id d, const void *k);
id _CFCopySystemVersionDictionary(void);
void *CFAllocatorCreate(void *alloc, const void *ctx);
void *CFAllocatorAllocate(const void *alloc, long size, unsigned long hint);
void *CFAllocatorReallocate(const void *alloc, void *ptr, long size, unsigned long hint);
void CFAllocatorDeallocate(const void *alloc, void *ptr);
id NSSearchPathForDirectoriesInDomains(u64 dir, u64 mask, BOOL expand);
u32 geteuid(void);
u32 getegid(void);
const char *getprogname(void);
int *_NSGetArgc(void);
char ***_NSGetArgv(void);
int _NSGetExecutablePath(char *buf, u32 *size);
u64 mach_absolute_time(void);
int sysctlbyname(const char *name, void *old, size_t *oldlen, void *newp, size_t newlen);
typedef unsigned int pthread_key_t;
int pthread_key_create(pthread_key_t *k, void (*dtor)(void *));
void *pthread_getspecific(pthread_key_t k);
int pthread_setspecific(pthread_key_t k, const void *v);
struct cfr_passwd { char *pw_name; char *pw_passwd; u32 pw_uid; u32 pw_gid; long pw_change; char *pw_class; char *pw_gecos; char *pw_dir; char *pw_shell; long pw_expire; };
struct cfr_passwd *getpwuid(u32 uid);
struct cfr_passwd *getpwnam(const char *name);
void *malloc_zone_malloc(void *zone, size_t n);
void *malloc_zone_realloc(void *zone, void *p, size_t n);
void malloc_zone_free(void *zone, void *p);
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");

#define CFR_UTF8 0x08000100u
typedef struct { long location, length; } cfr_range_t;

/* ---------------------------------------------------------------- identidade do processo */
u32 _CFGetEUID(void) { return geteuid(); }
u32 _CFGetEGID(void) { return getegid(); }
void _CFGetUGIDs(u32 *euid, u32 *egid) { if (euid) *euid = geteuid(); if (egid) *egid = getegid(); }
const char *_CFGetProgname(void) { const char *p = getprogname(); return p ? p : ""; }
static char cfr_path[1024];
const char *_CFProcessPath(void) {
    if (!cfr_path[0]) {
        u32 n = sizeof cfr_path;
        if (_NSGetExecutablePath(cfr_path, &n) != 0) cfr_path[0] = 0;
    }
    return cfr_path;
}
const char *_CFGetProcessPath(void) { return _CFProcessPath(); }
int _CFArgc(void) { int *p = _NSGetArgc(); return p ? *p : 0; }
char **_CFArgv(void) { char ***p = _NSGetArgv(); return p ? *p : 0; }
const char *__CFgetenv(const char *n) { return getenv(n); }
/* o processo não roda com setuid/sandbox restrito no mOS: o ambiente nunca é "restrito" */
const char *__CFgetenvIfNotRestricted(const char *n) { return getenv(n); }
/* texto que o relatório de falha mostra; o CF grava aqui antes de abortar */
const char *__crashreporter_info__ = 0;

/* ---------------------------------------------------------------- tipos */
static BOOL cfr_kind(const void *o, const char *cls) {
    if (!o || ((u64)o & 7)) return 0;
    cx_class_t *k = cx_class_named(cls);
    return k && cx_is_subclass(object_getClass((id)o), k);
}
u64 CFTypeGetTypeID(void) { return 1; }                 /* _kCFRuntimeIDCFType */
u64 __CFGenericTypeID(const void *cf) { return CFGetTypeID((id)cf); }
u8 _CFIsObjC(u64 tid, const void *obj) { (void)tid; return obj != 0; }
u8 _NSIsNSObject(const void *o) { return cfr_kind(o, "NSObject"); }
u8 _NSIsNSArray(const void *o) { return cfr_kind(o, "NSArray"); }
u8 _NSIsNSDictionary(const void *o) { return cfr_kind(o, "NSDictionary"); }
u8 _NSIsNSSet(const void *o) { return cfr_kind(o, "NSSet"); }
u8 _NSIsNSOrderedSet(const void *o) { return cfr_kind(o, "NSOrderedSet"); }
u8 _NSIsNSString(const void *o) { return o && !((u64)o & 7) && cx_is_str((id)o); }
u8 _NSIsNSCFConstantString(const void *o) { return o && !((u64)o & 7) && *(void **)o == (void *)cx_cfconst_isa; }
u8 _NSIsNSData(const void *o) { return cfr_kind(o, "NSData"); }
u8 _NSIsNSDate(const void *o) { return cfr_kind(o, "NSDate"); }
u8 _NSIsNSNumber(const void *o) { return cfr_kind(o, "NSNumber"); }
u8 _NSIsNSValue(const void *o) { return cfr_kind(o, "NSValue"); }
u8 _NSIsNSURL(const void *o) { return cfr_kind(o, "NSURL"); }
u8 _NSIsNSTimeZone(const void *o) { return cfr_kind(o, "NSTimeZone"); }
u8 _NSIsNSIndexSet(const void *o) { return cfr_kind(o, "NSIndexSet"); }
u8 _NSIsNSAttributedString(const void *o) { return cfr_kind(o, "NSAttributedString"); }
/* mutabilidade: as coleções mutáveis do mOS são subclasses NSMutable* (os CF* com callbacks também) */
u8 _CFArrayIsMutable(const void *o) { return cfr_kind(o, "NSMutableArray"); }
u8 _CFDictionaryIsMutable(const void *o) { return cfr_kind(o, "NSMutableDictionary"); }
u8 _CFSetIsMutable(const void *o) { return cfr_kind(o, "NSMutableSet"); }
u8 _CFCharacterSetIsMutable(const void *o) { return cfr_kind(o, "NSMutableCharacterSet"); }
u8 _CFAttributedStringIsMutable(const void *o) { return cfr_kind(o, "NSMutableAttributedString"); }
u8 __CFStringIsMutable(const void *o) { return cfr_kind(o, "NSMutableString"); }

/* ---------------------------------------------------------------- retain/release */
/* o -dealloc corre com a contagem em 0x3FFFFFFF (objc.c): acima disso o objeto está sendo destruído */
u8 _CFIsDeallocating(const void *o) {
    if (!o || cx_is_immortal((id)o)) return 0;
    return cx_retain_count((id)o) >= 0x3FFF0000;
}
const void *_CFTryRetain(const void *o) {
    if (!o || _CFIsDeallocating(o)) return 0;
    return CFRetain(o);
}
const void *_CFNonObjCRetain(const void *o) { return o ? CFRetain(o) : 0; }
void _CFNonObjCRelease(const void *o) { if (o) CFRelease((id)o); }
u8 _CFNonObjCEqual(const void *a, const void *b) { return a == b || (a && b && CFEqual((id)a, (id)b)); }
u64 _CFNonObjCHash(const void *o) { return o ? CFHash((id)o) : 0; }
long _CFNonObjCStringGetBytes(id s, cfr_range_t r, u32 enc, u8 loss, u8 ext, u8 *buf, long max, long *used) {
    return CFStringGetBytes(s, r.location, r.length, enc, loss, ext, buf, max, used);
}
/* sem coleta de lixo no mOS: nada a tirar do coletor */
const void *CFMakeUncollectable(const void *o) { return o; }
u8 __CFObjCIsCollectable(const void *o) { (void)o; return 0; }

/* ---------------------------------------------------------------- pools de autorelease */
void *_CFAutoreleasePoolPush(void) { return objc_autoreleasePoolPush(); }
void _CFAutoreleasePoolPop(void *p) { objc_autoreleasePoolPop(p); }
const void *_CFAutoreleasePoolAddObject(void *pool, const void *o) { (void)pool; return o ? objc_autorelease((id)o) : 0; }

/* ---------------------------------------------------------------- TSD do CF (70 posições, como no CF) */
enum { CFR_TSD_SLOTS = 70 };
typedef struct { void *v; void (*dtor)(void *); } cfr_tsd_slot;
static pthread_key_t cfr_tsd_key;
static volatile int cfr_tsd_state;   /* 0 = sem chave, 1 = criando, 2 = pronta */
static void cfr_tsd_free(void *p) {
    cfr_tsd_slot *t = p;
    if (!t) return;
    for (int i = 0; i < CFR_TSD_SLOTS; i++) if (t[i].v && t[i].dtor) t[i].dtor(t[i].v);
    free(t);
}
static cfr_tsd_slot *cfr_tsd(int create) {
    if (cfr_tsd_state != 2) {
        if (__sync_bool_compare_and_swap(&cfr_tsd_state, 0, 1)) {
            pthread_key_create(&cfr_tsd_key, cfr_tsd_free);
            __sync_synchronize();
            cfr_tsd_state = 2;
        } else while (cfr_tsd_state != 2) { }
    }
    cfr_tsd_slot *t = pthread_getspecific(cfr_tsd_key);
    if (!t && create) {
        t = calloc(CFR_TSD_SLOTS, sizeof *t);
        if (t) pthread_setspecific(cfr_tsd_key, t);
    }
    return t;
}
void *_CFGetTSDCreateIfNeeded(u32 slot, u8 create) {
    if (slot >= CFR_TSD_SLOTS) return 0;
    cfr_tsd_slot *t = cfr_tsd(create);
    return t ? t[slot].v : 0;
}
void *_CFGetTSD(u32 slot) { return _CFGetTSDCreateIfNeeded(slot, 1); }
/* devolve o valor anterior, como o CF */
void *_CFSetTSD(u32 slot, void *v, void (*dtor)(void *)) {
    if (slot >= CFR_TSD_SLOTS) return 0;
    cfr_tsd_slot *t = cfr_tsd(1);
    if (!t) return 0;
    void *old = t[slot].v;
    t[slot].v = v;
    t[slot].dtor = dtor;
    return old;
}

/* ---------------------------------------------------------------- terminação súbita */
static volatile long cfr_st_count;          /* quantos pediram "não termine de repente" */
static volatile int cfr_st_exit_pending, cfr_st_exit_status;
void _CFSuddenTerminationDisable(void) { __sync_fetch_and_add(&cfr_st_count, 1); }
void _CFSuddenTerminationEnable(void) {
    long n = __sync_sub_and_fetch(&cfr_st_count, 1);
    if (n < 0) { __sync_fetch_and_add(&cfr_st_count, 1); n = 0; }
    if (n == 0 && cfr_st_exit_pending) exit(cfr_st_exit_status);
}
long _CFSuddenTerminationDisablingCount(void) { return cfr_st_count; }
void _CFSuddenTerminationExitIfTerminationEnabled(int status) { if (cfr_st_count == 0) exit(status); }
void _CFSuddenTerminationExitWhenTerminationEnabled(int status) {
    if (cfr_st_count == 0) exit(status);
    cfr_st_exit_status = status;
    cfr_st_exit_pending = 1;
}

/* ---------------------------------------------------------------- log */
extern u8 NSZombieEnabled;
void _CFEnableZombies(void) { NSZombieEnabled = 1; }
static void cfr_write_line(const char *t) {
    if (!t) t = "";
    write(2, t, strlen(t));
    if (!t[0] || t[strlen(t) - 1] != '\n') write(2, "\n", 1);
}
/* CFLog(nível, formato, ...): o nível não filtra (asl/os_log guardam todos); sai no stderr como o NSLog */
void CFLog(int level, id fmt, ...) {
    (void)level;
    if (!fmt) return;
    va_list ap;
    va_start(ap, fmt);
    id s = cx_str_vfmt(fmt, ap);
    va_end(ap);
    cfr_write_line(s ? cx_cstr(s) : "");
}
typedef void (*cfr_logfunc_t)(int lev, const char *message, u64 len, char withBanner);
void _CFLogvEx(cfr_logfunc_t logit, void *copydesc, id opts, int lev, id fmt, va_list ap) {
    (void)copydesc; (void)opts;
    if (!fmt) return;
    id s = cx_str_vfmt(fmt, ap);
    const char *t = s ? cx_cstr(s) : "";
    if (logit) logit(lev, t, strlen(t), 1);
    else cfr_write_line(t);
}
void _CFLogvEx2(cfr_logfunc_t logit, void *copydesc, void *contextdesc, id opts, int lev, id fmt, va_list ap) {
    (void)contextdesc;
    _CFLogvEx(logit, copydesc, opts, lev, fmt, ap);
}
void _CFLogvEx3(cfr_logfunc_t logit, void *copydesc, void *contextdesc, id opts, int lev, id fmt, va_list ap, void *addr) {
    (void)addr;
    _CFLogvEx(logit, copydesc, opts, lev, fmt, ap);
}
/* CFShowStr: descrição interna do CFString, no formato do CF (comprimento e bytes) */
void CFShowStr(id s) {
    char b[160];
    if (!s) { cfr_write_line("(null)"); return; }
    if (!cx_is_str(s)) { cfr_write_line("This is not a string"); return; }
    snprintf(b, sizeof b, "Length %ld\nIsEightBit %d\nHasLengthByte 0\nHasNullByte 1\nInlineContents %d\nAllocator SystemDefault",
             CFStringGetLength(s), 1, *(void **)s == (void *)cx_cfconst_isa ? 0 : 1);
    cfr_write_line(b);
    write(2, "Mutable 0\nContents ", 19);
    cfr_write_line(cx_cstr(s));
}
void _CFPrintForDebugger(const void *o) {
    if (!o) { cfr_write_line("(null)"); return; }
    id d = MSG0(id, (id)o, "description");
    cfr_write_line(d ? cx_cstr(d) : "");
}

/* ---------------------------------------------------------------- ordenação (estável: merge sort) */
typedef long (*cfr_cmp_t)(const void *a, const void *b, void *ctx);
static void cfr_msort(u8 *base, long n, long sz, cfr_cmp_t cmp, void *ctx, u8 *tmp) {
    if (n < 2) return;
    long h = n / 2;
    cfr_msort(base, h, sz, cmp, ctx, tmp);
    cfr_msort(base + h * sz, n - h, sz, cmp, ctx, tmp);
    long i = 0, j = h, k = 0;
    while (i < h && j < n) {
        if (cmp(base + j * sz, base + i * sz, ctx) < 0) memcpy(tmp + k++ * sz, base + j++ * sz, (size_t)sz);
        else memcpy(tmp + k++ * sz, base + i++ * sz, (size_t)sz);
    }
    while (i < h) memcpy(tmp + k++ * sz, base + i++ * sz, (size_t)sz);
    while (j < n) memcpy(tmp + k++ * sz, base + j++ * sz, (size_t)sz);
    memcpy(base, tmp, (size_t)(n * sz));
}
void CFMergeSortArray(void *list, long count, long sz, cfr_cmp_t cmp, void *ctx) {
    if (!list || count < 2 || sz <= 0 || !cmp) return;
    u8 *tmp = malloc((size_t)(count * sz));
    if (!tmp) return;
    cfr_msort(list, count, sz, cmp, ctx, tmp);
    free(tmp);
}
/* o CF usa um quicksort; o merge sort dá a mesma ordem para chaves distintas e é estável nas iguais */
void CFQSortArray(void *list, long count, long sz, cfr_cmp_t cmp, void *ctx) { CFMergeSortArray(list, count, sz, cmp, ctx); }
typedef struct { void *isa; int flags, reserved; long (*invoke)(void *blk, long a, long b); } cfr_idx_block_t;
static long cfr_idx_cmp(const void *a, const void *b, void *ctx) {
    cfr_idx_block_t *blk = ctx;
    return blk->invoke(blk, *(const long *)a, *(const long *)b);
}
/* CFSortIndexes: o buffer recebe 0..count-1 ordenados pelo bloco (kCFSortStable é o comportamento sempre) */
void CFSortIndexes(long *idx, long count, unsigned long opts, void *cmp_block) {
    (void)opts;
    if (!idx || count <= 0) return;
    for (long i = 0; i < count; i++) idx[i] = i;
    if (cmp_block) CFMergeSortArray(idx, count, sizeof(long), cfr_idx_cmp, cmp_block);
}
u8 _CFBytesInASCII(const u8 *b, long n) {
    for (long i = 0; b && i < n; i++) if (b[i] & 0x80) return 0;
    return 1;
}
cfr_range_t __CFRangeMake(long loc, long len) { cfr_range_t r = { loc, len }; return r; }

/* ---------------------------------------------------------------- alocadores (macOS 15) */
/* o descritor de tipo (malloc_type_id_t) só orienta o malloc tipado; aqui o malloc é um só */
void *CFAllocatorAllocateBytes(const void *a, long size, unsigned long hint) { return CFAllocatorAllocate(a, size, hint); }
void *CFAllocatorAllocateTyped(const void *a, long size, u64 desc, unsigned long hint) { (void)desc; return CFAllocatorAllocate(a, size, hint); }
void *CFAllocatorReallocateBytes(const void *a, void *p, long size, unsigned long hint) { return CFAllocatorReallocate(a, p, size, hint); }
void *CFAllocatorReallocateTyped(const void *a, void *p, long size, u64 desc, unsigned long hint) { (void)desc; return CFAllocatorReallocate(a, p, size, hint); }
static void *cfr_zone_alloc(long size, unsigned long hint, void *zone) { (void)hint; return malloc_zone_malloc(zone, (size_t)size); }
static void *cfr_zone_realloc(void *p, long size, unsigned long hint, void *zone) { (void)hint; return malloc_zone_realloc(zone, p, (size_t)size); }
static void cfr_zone_free(void *p, void *zone) { malloc_zone_free(zone, p); }
/* um alocador cujas funções usam a zona de malloc pedida */
void *CFAllocatorCreateWithZone(const void *alloc, void *zone) {
    struct {
        long version; void *info; void *retain, *release, *desc;
        void *(*allocate)(long, unsigned long, void *);
        void *(*reallocate)(void *, long, unsigned long, void *);
        void (*deallocate)(void *, void *);
        void *preferred;
    } ctx = { 0, zone, 0, 0, 0, cfr_zone_alloc, cfr_zone_realloc, cfr_zone_free, 0 };
    if (!zone) return 0;
    return CFAllocatorCreate((void *)alloc, &ctx);
}
/* os alocadores do sistema zeram a memória quando a dica pede (__kCFAllocatorGCScannedMemory etc. não existem aqui) */
u8 __CFAllocatorRespectsHintZeroWhenAllocating(const void *a) { (void)a; return 1; }
typedef void (*cfr_realloc_fail_invoke_t)(void *blk, void *orig, u8 *recovered);
typedef struct { void *isa; int flags, reserved; cfr_realloc_fail_invoke_t invoke; } cfr_fail_block_t;
static void *cfr_safe_realloc(const void *a, void *dst, u64 n, unsigned long hint, cfr_fail_block_t *fail) {
    void *r = CFAllocatorReallocate(a, dst, (long)n, hint);
    if (!r && n) {
        u8 recovered = 0;
        if (fail) fail->invoke(fail, dst, &recovered);
        if (!recovered) {
            static const char msg[] = "CoreFoundation: falta de memória ao realocar\n";
            __crashreporter_info__ = msg;
            write(2, msg, sizeof msg - 1);
            __builtin_trap();
        }
    }
    return r;
}
void *__CFSafelyReallocate(void *dst, u64 n, void *fail) { return cfr_safe_realloc(0, dst, n, 0, fail); }
void *__CFSafelyReallocateTyped(void *dst, u64 n, u64 type, void *fail) { (void)type; return cfr_safe_realloc(0, dst, n, 0, fail); }
void *__CFSafelyReallocateWithAllocator(const void *a, void *dst, u64 n, unsigned long hint, void *fail) {
    return cfr_safe_realloc(a, dst, n, hint, fail);
}
void *__CFSafelyReallocateWithAllocatorTyped(const void *a, void *dst, u64 n, u64 type, unsigned long hint, void *fail) {
    (void)type;
    return cfr_safe_realloc(a, dst, n, hint, fail);
}

/* ---------------------------------------------------------------- sistema e usuário */
double CFGetSystemUptime(void) { return (double)mach_absolute_time() / 1e9; }   /* mach_timebase_info é 1/1 (ns) */
static id cfr_user_name;
id CFGetUserName(void) {
    if (!cfr_user_name) {
        struct cfr_passwd *pw = getpwuid(geteuid());
        const char *n = pw && pw->pw_name ? pw->pw_name : getenv("USER");
        cfr_user_name = CFStringCreateWithCString(0, n ? n : "", CFR_UTF8);
    }
    return cfr_user_name;
}
id CFCopyUserName(void) { id n = CFGetUserName(); return n ? objc_retain(n) : 0; }
id CFCopyHomeDirectoryURLForUser(id user) {
    if (!user) return CFCopyHomeDirectoryURL();
    struct cfr_passwd *pw = getpwnam(cx_cstr(user));
    if (!pw || !pw->pw_dir) return 0;
    id p = CFStringCreateWithCString(0, pw->pw_dir, CFR_UTF8);
    id u = CFURLCreateWithFileSystemPath(0, p, 0, 1);
    objc_release(p);
    return u;
}
/* CFArray de CFURL (diretórios), no lugar dos caminhos do NSSearchPathForDirectoriesInDomains */
id CFCopySearchPathForDirectoriesInDomains(u64 dir, u64 mask, u8 expand) {
    id paths = NSSearchPathForDirectoriesInDomains(dir, mask, expand);
    id out = CFArrayCreateMutable(0, 0, 0);
    long n = paths ? MSG0(long, paths, "count") : 0;
    for (long i = 0; i < n; i++) {
        id u = CFURLCreateWithFileSystemPath(0, MSG(id, paths, "objectAtIndex:", (u64)i), 0, 1);
        if (u) { CFArrayAppendValue(out, u); objc_release(u); }
    }
    return out;
}
/* "Version 14.0 (Build 23A344)", como o CF monta a partir do SystemVersion.plist */
id CFCopySystemVersionString(void) {
    id d = _CFCopySystemVersionDictionary();
    if (!d) return 0;
    id v = (id)CFDictionaryGetValue(d, cx_str("ProductUserVisibleVersion"));
    id b = (id)CFDictionaryGetValue(d, cx_str("ProductBuildVersion"));
    char t[160];
    snprintf(t, sizeof t, "Version %s (Build %s)", v ? cx_cstr(v) : "?", b ? cx_cstr(b) : "?");
    objc_release(d);
    return CFStringCreateWithCString(0, t, CFR_UTF8);
}
typedef struct { long major, minor, patch; } cfr_osver_t;
cfr_osver_t _CFOperatingSystemVersionGetCurrent(void) {
    cfr_osver_t v = { 14, 0, 0 };
    char b[64];
    size_t n = sizeof b - 1;
    if (sysctlbyname("kern.osproductversion", b, &n, 0, 0) == 0 && n < sizeof b) {
        b[n] = 0;
        long part[3] = { 0, 0, 0 };
        int k = 0;
        for (char *p = b; *p && k < 3; p++) {
            if (*p >= '0' && *p <= '9') part[k] = part[k] * 10 + (*p - '0');
            else if (*p == '.') k++;
            else break;
        }
        if (part[0]) { v.major = part[0]; v.minor = part[1]; v.patch = part[2]; }
    }
    return v;
}
u8 _CFOperatingSystemVersionIsAtLeastVersion(cfr_osver_t want) {
    cfr_osver_t cur = _CFOperatingSystemVersionGetCurrent();
    if (cur.major != want.major) return cur.major > want.major;
    if (cur.minor != want.minor) return cur.minor > want.minor;
    return cur.patch >= want.patch;
}
/* o mOS roda os apps com o comportamento do SDK atual: todo teste "ligado no/depois de" responde sim */
u8 _CFExecutableLinkedOnOrAfter(u64 ver) { (void)ver; return 1; }
u8 _CFPlatformExecutableLinkedOnOrAfter(u64 ver) { (void)ver; return 1; }
/* versão da biblioteca com que o executável foi ligado: -1 = não encontrada (o CF devolve -1 nesse caso) */
int _CFGetExecutableLinkedLibraryVersion(id lib) { (void)lib; return -1; }
/* não é Mac Catalyst nem app de iPad: são processos macOS nativos */
u8 _CFMZEnabled(void) { return 0; }
u8 _CFCatalystEnabled(void) { return 0; }

/* ---------------------------------------------------------------- codificação padrão */
static u32 cfr_user_enc = 0, cfr_user_region = 0;           /* kCFStringEncodingMacRoman, região 0 (EUA) */
u32 __CFDefaultEightBitStringEncoding = 0;                 /* a codificação de 8 bits do sistema: MacRoman */
u32 __CFStringComputeEightBitStringEncoding(void) { return __CFDefaultEightBitStringEncoding; }
u32 CFStringFileSystemEncoding(void) { return CFR_UTF8; }
void _CFStringGetUserDefaultEncoding(u32 *script, u32 *region) { if (script) *script = cfr_user_enc; if (region) *region = cfr_user_region; }
void _CFStringGetInstallationEncodingAndRegion(u32 *enc, u32 *region) { if (enc) *enc = 0; if (region) *region = 0; }
void _CFStringSaveUserDefaultEncoding(u32 script, u32 region) { cfr_user_enc = script; cfr_user_region = region; }
