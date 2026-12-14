/*
 * mOS libSystem — DriverKit.framework (onda 8): a parte em C dos headers públicos do DriverKit que o MacOSX.sdk traz
 * (IOLib.h e OSCollections.h): memória, log, travas, armazenamento por thread, IOCallOnce, sysctl, números aleatórios
 * e a API C das coleções (OSDictionary, OSArray, OSString, OSData, OSNumber, OSBoolean, OSSerialization).
 *
 * Fica de fora o modelo de objetos C++ do DriverKit (OSObject/IOService com vtable, as metaclasses g*MetaClass e os
 * *_Class): os objetos daqui são opacos e só valem pela API C, que é o que um processo em C usa. A serialização é o
 * formato binário das coleções do IOKit (assinatura 0xd3, um cabeçalho de 32 bits por objeto: tipo nos bits 24-30,
 * tamanho nos bits 0-23, bit 31 no último item de cada coleção). Código original do mOS (MIT).
 */
#include "libc.h"

typedef _Bool bool;
#define true 1
#define false 0
int snprintf(char *b, size_t n, const char *f, ...);

typedef int kern_return_t;
void *calloc(size_t n, size_t m);
void free(void *p);
void *realloc(void *p, size_t n);
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
void arc4random_buf(void *b, size_t n);
int usleep(unsigned us);
u64 mach_absolute_time(void);
int sysctlbyname(const char *name, void *old, size_t *oldlen, void *newp, size_t newlen);
int *__error(void);
void *pthread_self(void);
int pthread_mutex_init(void *m, const void *a);
int pthread_mutex_destroy(void *m);
int pthread_mutex_lock(void *m);
int pthread_mutex_trylock(void *m);
int pthread_mutex_unlock(void *m);
int pthread_mutexattr_init(void *a);
int pthread_mutexattr_settype(void *a, int t);
int pthread_mutexattr_destroy(void *a);
int pthread_rwlock_init(void *l, const void *a);
int pthread_rwlock_destroy(void *l);
int pthread_rwlock_rdlock(void *l);
int pthread_rwlock_wrlock(void *l);
int pthread_rwlock_unlock(void *l);
int pthread_key_create(unsigned long *k, void (*d)(void *));
int pthread_key_delete(unsigned long k);
int pthread_setspecific(unsigned long k, const void *v);
void *pthread_getspecific(unsigned long k);
int backtrace(void **buffer, int size);
void abort(void);
u32 _dyld_image_count(void);
const void *_dyld_get_image_header(u32 i);
u8 *getsectiondata(const void *header, const char *seg, const char *sect, u64 *size);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
#define DK_BLK_FN(b) (((void **)(b))[2])

/* IOReturn (IOReturn.h) */
#define kIOReturnSuccess 0
#define kIOReturnError 0xe00002bc
#define kIOReturnNoMemory 0xe00002bd
#define kIOReturnBadArgument 0xe00002c2
#define kIOReturnNotPermitted 0xe00002e2
#define kIOReturnNotFound 0xe00002f0
#define KERN_RESOURCE_SHORTAGE 6
#define KERN_INVALID_ARGUMENT 4

/* ================================================================ memória, log, tempo */
#if defined(__aarch64__)
u64 IOVMPageSize = 16384;   /* a página do processo ARM64 (docs/pagesize-arm64.md) */
#else
u64 IOVMPageSize = 4096;
#endif
void *IOMallocTyped(size_t n, unsigned long long tipo) { (void)tipo; return malloc(n ? n : 1); }
void *IOMalloc(size_t n) { return malloc(n ? n : 1); }
void *IOMallocZeroTyped(size_t n, unsigned long long tipo) { (void)tipo; return calloc(1, n ? n : 1); }
void *IOMallocZero(size_t n) { return calloc(1, n ? n : 1); }
void IOFree(void *p, size_t n) { (void)n; free(p); }

int IOLogv(const char *fmt, va_list ap) {
    char b[1024];
    int n = vsnprintf(b, sizeof b, fmt, ap);
    if (n < 0) return n;
    size_t k = (size_t)n < sizeof b ? (size_t)n : sizeof b - 1;
    write(2, b, k);
    return n;
}
int IOLog(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = IOLogv(fmt, ap);
    va_end(ap);
    return n;
}
/* "título: " e o conteúdo em hexadecimal, 16 bytes por linha */
void IOLogBuffer(const char *titulo, const void *buf, size_t n) {
    const u8 *p = buf;
    IOLog("%s: %zu bytes\n", titulo ? titulo : "", n);
    for (size_t i = 0; p && i < n; i += 16) {
        char l[80];
        int k = snprintf(l, sizeof l, "%04zx:", i);
        for (size_t j = i; j < i + 16 && j < n && k < (int)sizeof l - 4; j++) k += snprintf(l + k, sizeof l - (size_t)k, " %02x", p[j]);
        IOLog("%s\n", l);
    }
}
void OSReportWithBacktrace(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    IOLogv(fmt, ap);
    va_end(ap);
    IOLog("\n");
    void *pilha[16];
    int n = backtrace(pilha, 16);
    for (int i = 1; i < n; i++) IOLog("  %d %p\n", i, pilha[i]);
}
void IOSleep(u64 ms) {
    while (ms) { u64 f = ms > 1000 ? 1000 : ms; usleep((unsigned)(f * 1000)); ms -= f; }
}
/* IODelay espera ocupado, como no DriverKit (não cede o processador) */
void IODelay(u64 us) {
    u64 fim = mach_absolute_time() + us * 1000;   /* timebase 1/1 no mOS */
    while (mach_absolute_time() < fim) {
#if defined(__x86_64__)
        __asm__ volatile("pause");
#endif
    }
}
void OSSynchronizeIO(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }
void read_random(void *b, size_t n) { if (b && n) arc4random_buf(b, n); }

kern_return_t IOSysCtlByName(const char *nome, void *old, size_t *oldlen, void *newp, size_t newlen) {
    if (!nome) return (kern_return_t)kIOReturnBadArgument;
    if (!sysctlbyname(nome, old, oldlen, newp, newlen)) return kIOReturnSuccess;
    switch (*__error()) {   /* o DriverKit devolve IOReturn (medido: nome inexistente = kIOReturnNotFound) */
    case 2: return (kern_return_t)kIOReturnNotFound;      /* ENOENT */
    case 12: return (kern_return_t)kIOReturnNoMemory;     /* ENOMEM */
    case 1: return (kern_return_t)kIOReturnNotPermitted;  /* EPERM */
    case 22: return (kern_return_t)kIOReturnBadArgument;  /* EINVAL */
    }
    return (kern_return_t)kIOReturnError;
}
/* boot-args: os argumentos de boot do kernel (kern.bootargs), "nome=valor" separados por espaço; "-nome" ou
 * "nome" sozinho valem 1 */
static int bootarg(const char *nome, char *val, size_t cap, int *sozinho) {
    char b[1024];
    size_t n = sizeof b - 1;
    if (!nome || sysctlbyname("kern.bootargs", b, &n, 0, 0)) return 0;
    b[n < sizeof b ? n : sizeof b - 1] = 0;
    size_t ln = strlen(nome);
    for (char *p = b; *p;) {
        while (*p == ' ') p++;
        char *ini = p;
        while (*p && *p != ' ') p++;
        size_t t = (size_t)(p - ini);
        char *q = ini;
        if (*q == '-') q++;
        if ((size_t)(ini + t - q) >= ln && !strncmp(q, nome, ln) && (q + ln == ini + t || q[ln] == '=')) {
            *sozinho = q + ln == ini + t;
            if (!*sozinho) {
                size_t m = (size_t)(ini + t - (q + ln + 1));
                if (m >= cap) m = cap - 1;
                memcpy(val, q + ln + 1, m);
                val[m] = 0;
            }
            return 1;
        }
    }
    return 0;
}
static u64 num_texto(const char *s, int *ok) {
    u64 v = 0;
    int base = 10;
    *ok = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    for (; *s; s++) {
        int d = *s >= '0' && *s <= '9' ? *s - '0' : *s >= 'a' && *s <= 'f' ? *s - 'a' + 10 : *s >= 'A' && *s <= 'F' ? *s - 'A' + 10 : 99;
        if (d >= base) return 0;
        v = v * (u64)base + (u64)d;
        *ok = 1;
    }
    return v;
}
bool IOParseBootArgNumber(const char *nome, void *dest, int max) {
    char v[256];
    int so = 0, ok = 0;
    if (!dest || max <= 0 || !bootarg(nome, v, sizeof v, &so)) return false;
    u64 x = so ? 1 : num_texto(v, &ok);
    if (!so && !ok) return false;
    switch (max) {
    case 1: *(u8 *)dest = (u8)x; break;
    case 2: *(u16 *)dest = (u16)x; break;
    case 4: *(u32 *)dest = (u32)x; break;
    case 8: *(u64 *)dest = x; break;
    default: return false;
    }
    return true;
}
bool IOParseBootArgString(const char *nome, char *dest, int max) {
    char v[256];
    int so = 0;
    if (!dest || max <= 0 || !bootarg(nome, v, sizeof v, &so)) return false;
    size_t n = so ? 0 : strlen(v);
    if (n >= (size_t)max) n = (size_t)max - 1;
    memcpy(dest, v, n);
    dest[n] = 0;
    return true;
}

/* ================================================================ travas */
typedef struct { _Alignas(16) u8 mtx[64]; void *volatile dono; volatile u32 n; } dk_lock_t;
static dk_lock_t *trava_nova(int recursiva) {
    dk_lock_t *l = calloc(1, sizeof *l);
    if (!l) return 0;
    u8 attr[64] = {0};
    pthread_mutexattr_init(attr);
    pthread_mutexattr_settype(attr, recursiva ? 2 : 0);
    pthread_mutex_init(l->mtx, attr);
    pthread_mutexattr_destroy(attr);
    return l;
}
static void trava_livre(dk_lock_t *l) { if (l) { pthread_mutex_destroy(l->mtx); free(l); } }
static void trava(dk_lock_t *l) { pthread_mutex_lock(l->mtx); l->dono = pthread_self(); l->n++; }
static bool trava_tenta(dk_lock_t *l) {
    if (pthread_mutex_trylock(l->mtx)) return false;
    l->dono = pthread_self();
    l->n++;
    return true;
}
static void destrava(dk_lock_t *l) {
    if (l->dono != pthread_self()) return;
    if (!--l->n) l->dono = 0;
    pthread_mutex_unlock(l->mtx);
}
struct IOLock *IOLockAlloc(void) { return (struct IOLock *)trava_nova(0); }
void IOLockFree(struct IOLock *l) { trava_livre((dk_lock_t *)l); }
void IOLockLock(struct IOLock *l) { if (l) trava((dk_lock_t *)l); }
void IOLockUnlock(struct IOLock *l) { if (l) destrava((dk_lock_t *)l); }
bool IOLockTryLock(struct IOLock *l) { return l && trava_tenta((dk_lock_t *)l); }
/* kIOLockAssertOwned = 1, kIOLockAssertNotOwned = 2; a falha encerra o processo, como o assert do DriverKit */
void IOLockAssert(struct IOLock *l, int estado) {
    dk_lock_t *t = (dk_lock_t *)l;
    int meu = t && t->dono == pthread_self();
    if ((estado == 1 && !meu) || (estado == 2 && meu)) {
        IOLog("IOLockAssert: a trava %p %s\n", (void *)l, estado == 1 ? "não é desta thread" : "já é desta thread");
        abort();
    }
}
struct IORecursiveLock *IORecursiveLockAlloc(void) { return (struct IORecursiveLock *)trava_nova(1); }
void IORecursiveLockFree(struct IORecursiveLock *l) { trava_livre((dk_lock_t *)l); }
void IORecursiveLockLock(struct IORecursiveLock *l) { if (l) trava((dk_lock_t *)l); }
bool IORecursiveLockTryLock(struct IORecursiveLock *l) { return l && trava_tenta((dk_lock_t *)l); }
void IORecursiveLockUnlock(struct IORecursiveLock *l) { if (l) destrava((dk_lock_t *)l); }
bool IORecursiveLockHaveLock(struct IORecursiveLock *l) { return l && ((dk_lock_t *)l)->dono == pthread_self(); }
struct IORecursiveConditionLock *IORecursiveConditionLockAlloc(void) { return (struct IORecursiveConditionLock *)trava_nova(1); }
void IORecursiveConditionLockFree(struct IORecursiveConditionLock *l) { trava_livre((dk_lock_t *)l); }
void IORecursiveConditionLockLock(struct IORecursiveConditionLock *l) { if (l) trava((dk_lock_t *)l); }
void IORecursiveConditionLockUnlock(struct IORecursiveConditionLock *l) { if (l) destrava((dk_lock_t *)l); }
bool IORecursiveConditionLockHaveLock(struct IORecursiveConditionLock *l) { return l && ((dk_lock_t *)l)->dono == pthread_self(); }
bool IORecursiveConditionLockTryLock(struct IORecursiveConditionLock *l) { return l && trava_tenta((dk_lock_t *)l); }
typedef struct { _Alignas(16) u8 rw[200]; } dk_rw_t;   /* pthread_rwlock_t do macOS: 200 bytes */
struct IORWLock *IORWLockAlloc(void) {
    dk_rw_t *l = calloc(1, sizeof *l);
    if (l) pthread_rwlock_init(l->rw, 0);
    return (struct IORWLock *)l;
}
void IORWLockFree(struct IORWLock *l) { if (l) { pthread_rwlock_destroy(((dk_rw_t *)l)->rw); free(l); } }
void IORWLockRead(struct IORWLock *l) { if (l) pthread_rwlock_rdlock(((dk_rw_t *)l)->rw); }
void IORWLockWrite(struct IORWLock *l) { if (l) pthread_rwlock_wrlock(((dk_rw_t *)l)->rw); }
void IORWLockUnlock(struct IORWLock *l) { if (l) pthread_rwlock_unlock(((dk_rw_t *)l)->rw); }

/* ================================================================ armazenamento por thread e IOCallOnce */
kern_return_t IOThreadLocalStorageKeyCreate(u64 *chave) {
    unsigned long k;
    if (!chave) return KERN_INVALID_ARGUMENT;
    if (pthread_key_create(&k, 0)) return KERN_RESOURCE_SHORTAGE;
    *chave = k;
    return 0;
}
kern_return_t IOThreadLocalStorageKeyDelete(u64 k) { return pthread_key_delete((unsigned long)k) ? KERN_INVALID_ARGUMENT : 0; }
kern_return_t IOThreadLocalStorageSet(u64 k, const void *v) { return pthread_setspecific((unsigned long)k, v) ? KERN_INVALID_ARGUMENT : 0; }
void *IOThreadLocalStorageGet(u64 k) { return pthread_getspecific((unsigned long)k); }
struct IOCallOnceFlag { long opaque; };
/* opaque: 0 nunca rodou, 1 rodando, 2 pronto */
void IOCallOnce(struct IOCallOnceFlag *f, void *blk) {
    if (!f || !blk) return;
    long z = 0;
    if (__atomic_compare_exchange_n(&f->opaque, &z, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        ((void (*)(void *))DK_BLK_FN(blk))(blk);
        __atomic_store_n(&f->opaque, 2, __ATOMIC_RELEASE);
        return;
    }
    while (__atomic_load_n(&f->opaque, __ATOMIC_ACQUIRE) != 2) usleep(50);
}

/* ================================================================ coleções (OSCollections.h) */
enum { T_DICT = 1, T_ARRAY = 2, T_SET = 3, T_NUMBER = 4, T_SYMBOL = 8, T_STRING = 9, T_DATA = 10, T_BOOL = 11, T_SERIAL = 13 };
typedef struct OSObject {
    u32 magia, tipo;
    volatile int refs;
    u32 n, cap;
    u8 *bytes;                   /* string (com NUL), data, serialização */
    u64 valor;                   /* número, booleano */
    char **chaves;               /* dicionário */
    struct OSObject **itens;     /* dicionário, array */
    void *liberar;               /* bloco OSSerializationFreeBufferHandler */
} OSObject;
#define DK_MAGIA 0x4F534F42u      /* "OSOB" */
static OSObject dk_verdadeiro = {DK_MAGIA, T_BOOL, 1, 0, 0, 0, 1, 0, 0, 0};
static OSObject dk_falso = {DK_MAGIA, T_BOOL, 1, 0, 0, 0, 0, 0, 0, 0};
OSObject *kOSBooleanTrue = &dk_verdadeiro;
OSObject *kOSBooleanFalse = &dk_falso;
static int obj_ok(OSObject *o, u32 t) { return o && o->magia == DK_MAGIA && (!t || o->tipo == t); }
static OSObject *obj_novo(u32 t) {
    OSObject *o = calloc(1, sizeof *o);
    if (o) { o->magia = DK_MAGIA; o->tipo = t; o->refs = 1; }
    return o;
}
const char *OSCollectionTypeName(u64 t) {
    switch (t) {   /* os nomes que o DriverKit do macOS devolve (medido) */
    case T_DICT: return "DICT";
    case T_ARRAY: return "ARRAY";
    case T_SET: return "SET";
    case T_NUMBER: return "NUMBER";
    case T_SYMBOL: return "SYMBOL";
    case T_STRING: return "STRING";
    case T_DATA: return "DATA";
    case T_BOOL: return "BOOLEAN";
    case T_SERIAL: return "SERIALIZATION";
    }
    return "UNKNOWN";
}
u64 OSCollectionTypeID(OSObject *o) { return obj_ok(o, 0) ? o->tipo : 0; }
void OSObjectRetain(OSObject *o) { if (obj_ok(o, 0) && o->tipo != T_BOOL) __atomic_add_fetch(&o->refs, 1, __ATOMIC_RELAXED); }
void OSObjectRelease(OSObject *o) {
    if (!obj_ok(o, 0) || o->tipo == T_BOOL) return;
    if (__atomic_sub_fetch(&o->refs, 1, __ATOMIC_ACQ_REL)) return;
    for (u32 i = 0; i < o->n; i++) {
        if (o->itens) OSObjectRelease(o->itens[i]);
        if (o->chaves) free(o->chaves[i]);
    }
    if (o->tipo == T_SERIAL && o->liberar) {
        ((void (*)(void *, const void *, size_t))DK_BLK_FN(o->liberar))(o->liberar, o->bytes, (size_t)o->valor);
        _Block_release(o->liberar);
    } else free(o->bytes);
    free(o->itens);
    free(o->chaves);
    o->magia = 0;
    free(o);
}
/* OSSTR(): o compilador põe {texto, NULL} na seção __DATA,__osstringinfo; aqui cada uma ganha o seu OSString */
OSObject *OSStringCreate(const char *s, size_t n);
void OSCollectionsInitialize(void) {
    for (u32 i = 0; i < _dyld_image_count(); i++) {
        u64 tam = 0;
        struct { const char *s; OSObject *o; } *v = (void *)getsectiondata(_dyld_get_image_header(i), "__DATA", "__osstringinfo", &tam);
        for (u64 k = 0; v && k < tam / sizeof *v; k++)
            if (v[k].s && !v[k].o) v[k].o = OSStringCreate(v[k].s, strlen(v[k].s));
    }
}
static int cresce(OSObject *o, u32 mais) {
    if (o->n + mais <= o->cap) return 1;
    u32 c = o->cap ? o->cap * 2 : 8;
    while (c < o->n + mais) c *= 2;
    void *it = realloc(o->itens, c * sizeof *o->itens);
    if (!it) return 0;
    o->itens = it;
    if (o->tipo == T_DICT) {
        void *ch = realloc(o->chaves, c * sizeof *o->chaves);
        if (!ch) return 0;
        o->chaves = ch;
    }
    o->cap = c;
    return 1;
}
/* strings e dados */
OSObject *OSStringCreate(const char *s, size_t n) {
    OSObject *o = obj_novo(T_STRING);
    if (!o) return 0;
    o->bytes = malloc(n + 1);
    if (!o->bytes) { free(o); return 0; }
    if (n) memcpy(o->bytes, s, n);
    o->bytes[n] = 0;
    o->valor = n;
    return o;
}
const char *OSStringGetStringPtr(OSObject *o) { return obj_ok(o, T_STRING) || obj_ok(o, T_SYMBOL) ? (const char *)o->bytes : 0; }
size_t OSStringGetLength(OSObject *o) { return obj_ok(o, T_STRING) || obj_ok(o, T_SYMBOL) ? (size_t)o->valor : 0; }
OSObject *OSDataCreate(const void *p, size_t n) {
    OSObject *o = obj_novo(T_DATA);
    if (!o) return 0;
    o->bytes = malloc(n ? n : 1);
    if (!o->bytes) { free(o); return 0; }
    if (p && n) memcpy(o->bytes, p, n);
    else if (n) memset(o->bytes, 0, n);
    o->valor = n;
    o->cap = (u32)(n ? n : 1);
    return o;
}
size_t OSDataGetLength(OSObject *o) { return obj_ok(o, T_DATA) ? (size_t)o->valor : 0; }
const void *OSDataGetBytesPtr(OSObject *o, size_t off, size_t n) {
    if (!obj_ok(o, T_DATA) || off > o->valor || n > o->valor - off) return 0;
    return o->bytes + off;
}
size_t OSDataGetBytes(OSObject *o, void *buf, size_t off, size_t n) {
    if (!obj_ok(o, T_DATA) || !buf || off >= o->valor) return 0;
    if (n > o->valor - off) n = (size_t)(o->valor - off);
    memcpy(buf, o->bytes + off, n);
    return n;
}
bool OSDataAppendBytes(OSObject *o, const void *p, size_t n) {
    if (!obj_ok(o, T_DATA)) return false;
    if (o->valor + n > o->cap) {
        size_t c = o->cap ? o->cap : 16;
        while (c < o->valor + n) c *= 2;
        u8 *b = realloc(o->bytes, c);
        if (!b) return false;
        o->bytes = b;
        o->cap = (u32)c;
    }
    if (p) memcpy(o->bytes + o->valor, p, n);
    else memset(o->bytes + o->valor, 0, n);
    o->valor += n;
    return true;
}
OSObject *OSNumberCreateWithUInt64Value(u64 v) { OSObject *o = obj_novo(T_NUMBER); if (o) o->valor = v; return o; }
u64 OSNumberGetUInt64Value(OSObject *o) { return obj_ok(o, T_NUMBER) ? o->valor : 0; }
/* dicionários */
OSObject *OSDictionaryCreate(void) { return obj_novo(T_DICT); }
u32 OSDictionaryGetCount(OSObject *o) { return obj_ok(o, T_DICT) || obj_ok(o, T_ARRAY) ? o->n : 0; }
static long dict_acha(OSObject *o, const char *k) {
    for (u32 i = 0; i < o->n; i++) if (!strcmp(o->chaves[i], k)) return (long)i;
    return -1;
}
bool OSDictionarySetValue(OSObject *o, const char *k, OSObject *v) {
    if (!obj_ok(o, T_DICT) || !k || !obj_ok(v, 0)) return false;
    long i = dict_acha(o, k);
    OSObjectRetain(v);
    if (i >= 0) { OSObjectRelease(o->itens[i]); o->itens[i] = v; return true; }
    char *c = malloc(strlen(k) + 1);
    if (!c || !cresce(o, 1)) { free(c); OSObjectRelease(v); return false; }
    memcpy(c, k, strlen(k) + 1);
    o->chaves[o->n] = c;
    o->itens[o->n++] = v;
    return true;
}
OSObject *OSDictionaryGetValue(OSObject *o, const char *k) {
    long i = obj_ok(o, T_DICT) && k ? dict_acha(o, k) : -1;
    return i >= 0 ? o->itens[i] : 0;
}
const char *OSDictionaryGetStringValue(OSObject *o, const char *k) { return OSStringGetStringPtr(OSDictionaryGetValue(o, k)); }
u64 OSDictionaryGetUInt64Value(OSObject *o, const char *k) { return OSNumberGetUInt64Value(OSDictionaryGetValue(o, k)); }
void OSDictionarySetStringValue(OSObject *o, const char *k, const char *v) {
    OSObject *s = v ? OSStringCreate(v, strlen(v)) : 0;
    if (s) { OSDictionarySetValue(o, k, s); OSObjectRelease(s); }
}
void OSDictionarySetUInt64Value(OSObject *o, const char *k, u64 v) {
    OSObject *n = OSNumberCreateWithUInt64Value(v);
    if (n) { OSDictionarySetValue(o, k, n); OSObjectRelease(n); }
}
/* o aplicador devolve true para parar */
bool OSDictionaryApply(OSObject *o, void *blk) {
    if (!obj_ok(o, T_DICT) || !blk) return false;
    for (u32 i = 0; i < o->n; i++)
        if (((bool (*)(void *, const char *, OSObject *))DK_BLK_FN(blk))(blk, o->chaves[i], o->itens[i])) break;
    return true;
}
/* arrays */
OSObject *OSArrayCreate(void) { return obj_novo(T_ARRAY); }
u32 OSArrayGetCount(OSObject *o) { return obj_ok(o, T_ARRAY) ? o->n : 0; }
bool OSArrayApply(OSObject *o, void *blk) {
    if (!obj_ok(o, T_ARRAY) || !blk) return false;
    for (u32 i = 0; i < o->n; i++)
        if (((bool (*)(void *, OSObject *))DK_BLK_FN(blk))(blk, o->itens[i])) break;
    return true;
}
/* insere em i (kOSArrayAppend = fim) */
bool OSArraySetValue(OSObject *o, size_t i, OSObject *v) {
    if (!obj_ok(o, T_ARRAY) || !obj_ok(v, 0)) return false;
    if (i == (size_t)-1) i = o->n;
    if (i > o->n || !cresce(o, 1)) return false;
    OSObjectRetain(v);
    memmove(o->itens + i + 1, o->itens + i, (o->n - i) * sizeof *o->itens);
    o->itens[i] = v;
    o->n++;
    return true;
}
bool OSArrayReplaceValue(OSObject *o, size_t i, OSObject *v) {
    if (!obj_ok(o, T_ARRAY) || !obj_ok(v, 0) || i >= o->n) return false;
    OSObjectRetain(v);
    OSObjectRelease(o->itens[i]);
    o->itens[i] = v;
    return true;
}
bool OSArrayAppendValue(OSObject *o, OSObject *v) { return OSArraySetValue(o, (size_t)-1, v); }
OSObject *OSArrayGetValue(OSObject *o, size_t i) { return obj_ok(o, T_ARRAY) && i < o->n ? o->itens[i] : 0; }
const char *OSArrayGetStringValue(OSObject *o, size_t i) { return OSStringGetStringPtr(OSArrayGetValue(o, i)); }
u64 OSArrayGetUInt64Value(OSObject *o, size_t i) { return OSNumberGetUInt64Value(OSArrayGetValue(o, i)); }
static void arr_poe(OSObject *o, size_t i, OSObject *v) {
    if (!v) return;
    if (i < OSArrayGetCount(o)) OSArrayReplaceValue(o, i, v); else OSArraySetValue(o, i, v);
    OSObjectRelease(v);
}
void OSArraySetStringValue(OSObject *o, size_t i, const char *s) { if (s) arr_poe(o, i, OSStringCreate(s, strlen(s))); }
void OSArraySetUInt64Value(OSObject *o, size_t i, u64 v) { arr_poe(o, i, OSNumberCreateWithUInt64Value(v)); }

/* ================================================================ serialização binária */
#define S_ASSINATURA 0x000000d3u
#define S_FIM 0x80000000u
typedef struct { u8 *p; size_t n, cap; int erro; } dk_buf_t;
static void s_put(dk_buf_t *b, const void *p, size_t n) {
    if (b->erro) return;
    if (b->n + n > b->cap) {
        size_t c = b->cap ? b->cap : 64;
        while (c < b->n + n) c *= 2;
        u8 *q = realloc(b->p, c);
        if (!q) { b->erro = 1; return; }
        b->p = q;
        b->cap = c;
    }
    memcpy(b->p + b->n, p, n);
    b->n += n;
}
static void s_u32(dk_buf_t *b, u32 v) { s_put(b, &v, 4); }
static void s_bytes(dk_buf_t *b, const void *p, size_t n) {
    static const u8 zero[4];
    s_put(b, p, n);
    if (n & 3) s_put(b, zero, 4 - (n & 3));
}
static void s_obj(dk_buf_t *b, OSObject *o, u32 fim) {
    if (!obj_ok(o, 0) || o->valor > 0xFFFFFF || o->n > 0xFFFFFF) { b->erro = 1; return; }
    switch (o->tipo) {
    case T_DICT:
        s_u32(b, fim | (u32)T_DICT << 24 | o->n);
        for (u32 i = 0; i < o->n; i++) {
            size_t ln = strlen(o->chaves[i]) + 1;
            s_u32(b, (u32)T_SYMBOL << 24 | (u32)ln);
            s_bytes(b, o->chaves[i], ln);
            s_obj(b, o->itens[i], i + 1 == o->n ? S_FIM : 0);
        }
        break;
    case T_ARRAY:
        s_u32(b, fim | (u32)T_ARRAY << 24 | o->n);
        for (u32 i = 0; i < o->n; i++) s_obj(b, o->itens[i], i + 1 == o->n ? S_FIM : 0);
        break;
    case T_NUMBER: s_u32(b, fim | (u32)T_NUMBER << 24 | 64); s_put(b, &o->valor, 8); break;
    case T_STRING: s_u32(b, fim | (u32)T_STRING << 24 | (u32)o->valor); s_bytes(b, o->bytes, (size_t)o->valor); break;
    case T_SYMBOL: s_u32(b, fim | (u32)T_SYMBOL << 24 | (u32)(o->valor + 1)); s_bytes(b, o->bytes, (size_t)o->valor + 1); break;
    case T_DATA: s_u32(b, fim | (u32)T_DATA << 24 | (u32)o->valor); s_bytes(b, o->bytes, (size_t)o->valor); break;
    case T_BOOL: s_u32(b, fim | (u32)T_BOOL << 24 | (o->valor ? 1u : 0u)); break;
    default: b->erro = 1;
    }
}
OSObject *OSCreateSerializationFromObject(OSObject *o) {
    dk_buf_t b = {0, 0, 0, 0};
    s_u32(&b, S_ASSINATURA);
    s_obj(&b, o, S_FIM);
    if (b.erro) { free(b.p); return 0; }
    OSObject *s = obj_novo(T_SERIAL);
    if (!s) { free(b.p); return 0; }
    s->bytes = b.p;
    s->valor = b.n;
    return s;
}
OSObject *OSCreateSerializationFromBytes(const void *p, size_t n, void *liberar) {
    if (!p || n < 4) return 0;
    OSObject *s = obj_novo(T_SERIAL);
    if (!s) return 0;
    s->bytes = (u8 *)p;
    s->valor = n;
    s->liberar = liberar ? _Block_copy(liberar) : 0;
    if (!s->liberar) {   /* sem quem libere o buffer do chamador: guarda uma cópia */
        s->bytes = malloc(n);
        if (!s->bytes) { free(s); return 0; }
        memcpy(s->bytes, p, n);
    }
    return s;
}
const void *OSSerializationGetBytes(OSObject *s, size_t *n) {
    if (!obj_ok(s, T_SERIAL)) return 0;
    if (n) *n = (size_t)s->valor;
    return s->bytes;
}
typedef struct { const u8 *p; size_t n, i; OSObject **vistos; u32 nv, cv; int prof; } dk_le_t;
static int le_u32(dk_le_t *r, u32 *v) {
    if (r->i + 4 > r->n) return 0;
    memcpy(v, r->p + r->i, 4);
    r->i += 4;
    return 1;
}
static void visto(dk_le_t *r, OSObject *o) {
    if (r->nv == r->cv) {
        u32 c = r->cv ? r->cv * 2 : 16;
        OSObject **q = realloc(r->vistos, c * sizeof *q);
        if (!q) return;
        r->vistos = q;
        r->cv = c;
    }
    r->vistos[r->nv++] = o;
}
static OSObject *le_obj(dk_le_t *r, u32 *fim, char **chave);
static const u8 *le_bytes(dk_le_t *r, size_t n) {
    size_t pad = (n + 3) & ~(size_t)3;
    if (pad < n || r->i + pad > r->n) return 0;
    const u8 *p = r->p + r->i;
    r->i += pad;
    return p;
}
static OSObject *le_obj(dk_le_t *r, u32 *fim, char **chave) {
    u32 h;
    if (++r->prof > 64 || !le_u32(r, &h)) { r->prof--; return 0; }
    *fim = h & S_FIM;
    u32 t = h >> 24 & 0x7f, len = h & 0xFFFFFF;
    OSObject *o = 0;
    const u8 *p;
    switch (t) {
    case T_DICT:
    case T_ARRAY:
    case T_SET:
        o = obj_novo(t == T_DICT ? T_DICT : T_ARRAY);   /* o conjunto vira array: a API C não tem OSSet */
        if (!o) break;
        visto(r, o);
        for (u32 i = 0; i < len; i++) {
            u32 f2 = 0;
            char *k = 0;
            if (t == T_DICT) {
                OSObject *ko = le_obj(r, &f2, &k);
                if (!ko || !k) { OSObjectRelease(ko); free(k); OSObjectRelease(o); o = 0; break; }
                OSObjectRelease(ko);
            }
            OSObject *v = le_obj(r, &f2, 0);
            int ok = v && (t == T_DICT ? OSDictionarySetValue(o, k, v) : OSArrayAppendValue(o, v));
            OSObjectRelease(v);
            free(k);
            if (!ok) { OSObjectRelease(o); o = 0; break; }
            if (f2) break;
        }
        break;
    case T_NUMBER: {
        u64 v = 0;
        if (r->i + 8 > r->n) break;
        memcpy(&v, r->p + r->i, 8);
        r->i += 8;
        if (len < 64) v &= (1ull << len) - 1;
        o = OSNumberCreateWithUInt64Value(v);
        if (o) visto(r, o);
        break;
    }
    case T_SYMBOL:
    case T_STRING:
        if (!(p = le_bytes(r, len))) break;
        if (t == T_SYMBOL && (!len || p[len - 1])) break;
        o = OSStringCreate((const char *)p, t == T_SYMBOL ? len - 1 : len);
        if (o && chave) { *chave = malloc(o->valor + 1); if (*chave) memcpy(*chave, o->bytes, (size_t)o->valor + 1); }
        if (o) visto(r, o);
        break;
    case T_DATA:
        if (!(p = le_bytes(r, len))) break;
        o = OSDataCreate(p, len);
        if (o) visto(r, o);
        break;
    case T_BOOL:
        o = len ? kOSBooleanTrue : kOSBooleanFalse;
        visto(r, o);
        break;
    case 0x0c:   /* referência a um objeto já lido */
        if (len < r->nv) { o = r->vistos[len]; OSObjectRetain(o); }
        break;
    }
    r->prof--;
    return o;
}
OSObject *OSCreateObjectFromSerialization(OSObject *s) {
    if (!obj_ok(s, T_SERIAL)) return 0;
    dk_le_t r = {s->bytes, (size_t)s->valor, 0, 0, 0, 0, 0};
    u32 sig, fim = 0;
    if (!le_u32(&r, &sig) || sig != S_ASSINATURA) return 0;
    OSObject *o = le_obj(&r, &fim, 0);
    free(r.vistos);
    return o;
}
static void log_obj(OSObject *o, int nivel) {
    if (!obj_ok(o, 0)) { IOLog("%*s(null)\n", nivel * 2, ""); return; }
    switch (o->tipo) {
    case T_DICT:
        IOLog("%*s{\n", nivel * 2, "");
        for (u32 i = 0; i < o->n; i++) { IOLog("%*s\"%s\" =\n", nivel * 2 + 2, "", o->chaves[i]); log_obj(o->itens[i], nivel + 2); }
        IOLog("%*s}\n", nivel * 2, "");
        break;
    case T_ARRAY:
        IOLog("%*s(\n", nivel * 2, "");
        for (u32 i = 0; i < o->n; i++) log_obj(o->itens[i], nivel + 1);
        IOLog("%*s)\n", nivel * 2, "");
        break;
    case T_NUMBER: IOLog("%*s%llu\n", nivel * 2, "", (unsigned long long)o->valor); break;
    case T_STRING: case T_SYMBOL: IOLog("%*s\"%s\"\n", nivel * 2, "", (const char *)o->bytes); break;
    case T_DATA: IOLog("%*s<%llu bytes>\n", nivel * 2, "", (unsigned long long)o->valor); break;
    case T_BOOL: IOLog("%*s%s\n", nivel * 2, "", o->valor ? "true" : "false"); break;
    case T_SERIAL: IOLog("%*s<serialização, %llu bytes>\n", nivel * 2, "", (unsigned long long)o->valor); break;
    }
}
void OSObjectLog(OSObject *o) { log_obj(o, 0); }
