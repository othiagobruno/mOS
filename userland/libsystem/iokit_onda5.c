/*
 * mOS libSystem — IOKit, onda 5: acesso a recursos por URL (IOCFURLAccess.h), leitura de notificações do IOKit em
 * mensagens Mach (OSGetNotificationFromMessage, OSMessageNotification.h), as travas ev_* (IOSharedLock.h), fontes de
 * energia publicadas pelo processo (IOPSCreatePowerSource, IOPSKeys.h) e a fila circular compartilhada
 * (IOCircularDataQueue*).
 *
 * Fontes de energia: o macOS entrega a fonte ao powerd e ela aparece no IOPSCopyPowerSourcesInfo de todo mundo. O
 * mOS não tem powerd; a fonte fica no processo e entra na lista que iokit_energia.c devolve (cx_iops_lista).
 *
 * Fila circular: quem cria a memória é o driver de kernel, mapeada por IOConnectMapMemory64. O mOS não tem drivers
 * IOKit, então o mapeamento falha (kIOReturnUnsupported, cg_corpus.c) e IOCircularDataQueueCreateWithConnection
 * devolve esse erro, como o macOS devolve o erro do mapeamento. Sobre uma memória mapeada, a fila segue o contrato do
 * header: entradas de tamanho fixo que se sobrescrevem, um cursor por cliente e leitura com verificação de geração
 * (kIOReturnOverrun quando o produtor passou por cima). O layout da memória é deste arquivo (cabeçalho com magia).
 */
#include "iokit_priv.h"

id objc_retain(id o);
int OSSpinLockTry(volatile i32 *l);
void OSSpinLockUnlock(volatile i32 *l);
u32 mach_task_self(void);
int IOConnectMapMemory64(u32 conn, u32 type, u32 task, u64 *addr, u64 *size, u32 opts);
int IOConnectUnmapMemory64(u32 conn, u32 type, u32 task, u64 addr);
id CFDictionaryCreateMutableCopy(void *alloc, long cap, id d);
u64 CFDictionaryGetTypeID(void);
u64 CFArrayGetTypeID(void);

#define kIOReturnBadMessageID IOK_ERR(0x2c6)
#define kIOReturnOverrun      IOK_ERR(0x2e8)

static id cls(const char *n) { return (id)cx_class_named(n); }

/* ================================================================ IOCFURLAccess.h */
/* códigos IOURLError do header (ramo sem HAVE_CFURLACCESS, o que os apps compilam) */
enum { kIOURLUnknownError = -10, kIOURLUnknownSchemeError = -11, kIOURLResourceNotFoundError = -12,
       kIOURLResourceAccessViolationError = -13, kIOURLImproperArgumentsError = -15, kIOURLUnknownPropertyKeyError = -16,
       kIOURLPropertyKeyUnavailableError = -17 };
static const char *const g_url_props[] = {"kIOURLFileExists", "kIOURLFileDirectoryContents", "kIOURLFileLength",
                                          "kIOURLFileLastModificationTime", "kIOURLFilePOSIXMode", "kIOURLFileOwnerID"};
/* valor de uma propriedade de arquivo local (+1); *code recebe o erro quando não há valor */
static id url_prop(id url, id path, const char *p, int *code) {
    id fm = MSG0(id, cls("NSFileManager"), "defaultManager");
    BOOL dir = NO;
    BOOL exists = ((BOOL (*)(id, SEL, id, BOOL *))objc_msgSend)(fm, sel_registerName("fileExistsAtPath:isDirectory:"), path, &dir);
    if (!strcmp(p, "kIOURLFileExists")) return objc_retain(MSG(id, cls("NSNumber"), "numberWithBool:", exists));
    if (!exists) { *code = kIOURLResourceNotFoundError; return 0; }
    if (!strcmp(p, "kIOURLFileDirectoryContents")) {
        if (!dir) { *code = kIOURLPropertyKeyUnavailableError; return 0; }
        id names = MSG(id, fm, "contentsOfDirectoryAtPath:error:", path, (id)0);
        if (!names) { *code = kIOURLResourceAccessViolationError; return 0; }
        id out = MSG0(id, cls("NSMutableArray"), "array");
        for (u64 i = 0, n = MSG0(u64, names, "count"); i < n; i++) {
            id nm = MSG(id, names, "objectAtIndex:", i);
            id u = MSG(id, url, "URLByAppendingPathComponent:", nm);
            if (u) MSG(void, out, "addObject:", u);
        }
        return objc_retain(out);
    }
    const char *k = !strcmp(p, "kIOURLFileLength") ? "NSFileSize" : !strcmp(p, "kIOURLFilePOSIXMode") ? "NSFilePosixPermissions" :
                    !strcmp(p, "kIOURLFileOwnerID") ? "NSFileOwnerAccountID" :
                    !strcmp(p, "kIOURLFileLastModificationTime") ? "NSFileModificationDate" : 0;
    if (!k) { *code = kIOURLUnknownPropertyKeyError; return 0; }
    id at = MSG(id, fm, "attributesOfItemAtPath:error:", path, (id)0);
    id v = at ? MSG(id, at, "objectForKey:", cx_str(k)) : 0;
    if (!v) { *code = at ? kIOURLPropertyKeyUnavailableError : kIOURLResourceAccessViolationError; return 0; }
    return objc_retain(v);
}
/* só file: (o IOKit não fala rede); outro esquema é kIOURLUnknownSchemeError */
static id url_path(id url, int *code) {
    if (!url) { *code = kIOURLImproperArgumentsError; return 0; }
    if (!MSG0(BOOL, url, "isFileURL")) { *code = kIOURLUnknownSchemeError; return 0; }
    id p = MSG0(id, url, "path");
    if (!p) *code = kIOURLUnknownError;
    return p;
}
id IOURLCreatePropertyFromResource(void *alloc, id url, id property, i32 *errorCode) {
    (void)alloc;
    int code = 0;
    if (errorCode) *errorCode = 0;
    id path = url_path(url, &code), v = 0;
    if (path && !property) code = kIOURLImproperArgumentsError;
    if (path && property) v = url_prop(url, path, cx_cstr(property), &code);
    if (errorCode) *errorCode = code;
    return v;
}
u8 IOURLCreateDataAndPropertiesFromResource(void *alloc, id url, id *resourceData, id *properties, id desired, i32 *errorCode) {
    (void)alloc;
    int code = 0;
    if (errorCode) *errorCode = 0;
    if (resourceData) *resourceData = 0;
    if (properties) *properties = 0;
    id path = url_path(url, &code);
    if (!path) { if (errorCode) *errorCode = code; return 0; }
    u8 ok = 1;
    if (properties) {
        id d = iok_dict();
        if (desired && CFGetTypeID(desired) == CFArrayGetTypeID()) {
            for (u64 i = 0, n = MSG0(u64, desired, "count"); i < n; i++) {
                id k = MSG(id, desired, "objectAtIndex:", i);
                int c = 0;
                id v = cx_is_str(k) ? url_prop(url, path, cx_cstr(k), &c) : 0;
                if (v) { MSG(void, d, "setObject:forKey:", v, k); objc_release(v); }
                else if (!code) code = c ? c : kIOURLUnknownPropertyKeyError;
            }
        } else {                                                   /* NULL: todas as que existem para o recurso */
            for (unsigned i = 0; i < sizeof g_url_props / sizeof *g_url_props; i++) {
                int c = 0;
                id v = url_prop(url, path, g_url_props[i], &c);
                if (v) { MSG(void, d, "setObject:forKey:", v, cx_str(g_url_props[i])); objc_release(v); }
            }
        }
        *properties = d;
    }
    if (resourceData) {
        id fm = MSG0(id, cls("NSFileManager"), "defaultManager");
        BOOL dir = NO;
        BOOL exists = ((BOOL (*)(id, SEL, id, BOOL *))objc_msgSend)(fm, sel_registerName("fileExistsAtPath:isDirectory:"), path, &dir);
        if (!exists) { code = kIOURLResourceNotFoundError; ok = 0; }
        else if (dir) *resourceData = objc_retain(MSG0(id, cls("NSData"), "data"));   /* pasta: dado vazio, a lista vai nas propriedades */
        else {
            id dt = MSG(id, cls("NSData"), "dataWithContentsOfFile:", path);
            if (dt) *resourceData = objc_retain(dt);
            else { code = kIOURLResourceAccessViolationError; ok = 0; }
        }
    }
    if (errorCode) *errorCode = code;
    return ok;
}

/* ================================================================ OSGetNotificationFromMessage */
/* mensagem: mach_msg_header_t, o corpo com descritores se for complexa, e o OSNotificationHeader64
 * {size, type, reference[8], content[]}. O type leva nos 2 bits de cima o ajuste do tamanho
 * (kIOKitNoticationTypeSizeAdjShift = 30, máscara 3) e nos 12 de baixo o tipo (kIOKitNoticationTypeMask). */
typedef struct { u32 bits, size, remote, local, voucher; i32 id; } msg_hdr_t;
typedef struct { u32 size, type; u64 reference[8]; u8 content[]; } __attribute__((packed, aligned(4))) os_note64_t;
#define MACH_MSGH_BITS_COMPLEX 0x80000000u
#define kOSNotificationMessageID 53
IOReturn OSGetNotificationFromMessage(void *msg, u32 index, u32 *type, uintptr_t *reference, void **content, size_t *size) {
    msg_hdr_t *h = msg;
    if (!h || index != 0) return kIOReturnBadArgument;          /* só há uma notificação por mensagem */
    if (h->id != kOSNotificationMessageID) return kIOReturnBadMessageID;
    const u8 *p = (const u8 *)(h + 1), *end = (const u8 *)h + h->size;
    if (h->size < sizeof *h) return kIOReturnBadArgument;
    if (h->bits & MACH_MSGH_BITS_COMPLEX) {                     /* pula os descritores: porta = 12 bytes, os outros 16 */
        if (p + 4 > end) return kIOReturnBadArgument;
        u32 n = *(const u32 *)p;
        p += 4;
        for (u32 i = 0; i < n; i++) {
            if (p + 12 > end) return kIOReturnBadArgument;
            p += p[11] == 0 ? 12 : 16;
        }
    }
    const os_note64_t *nh = (const os_note64_t *)p;
    if (p + sizeof *nh > end) return kIOReturnBadArgument;
    u32 adj = (nh->type >> 30) & 3;
    if (nh->size < adj || p + sizeof *nh + (nh->size - adj) > end) return kIOReturnBadArgument;
    if (type) *type = nh->type & 0xFFF;
    if (reference) *reference = (uintptr_t)nh->reference[0];
    if (content) *content = (void *)nh->content;
    if (size) *size = nh->size - adj;
    return kIOReturnSuccess;
}

/* ================================================================ IOSharedLock.h */
/* ev_lock_data_t é um OSSpinLock; as funções exportadas são as mesmas do OSSpinLock (vscode_libc.c) */
u8 ev_try_lock(volatile i32 *l) { return l && OSSpinLockTry(l) ? 1 : 0; }
void ev_unlock(volatile i32 *l) { if (l) OSSpinLockUnlock(l); }

/* ================================================================ fontes de energia publicadas */
#define MAX_PS 16
typedef struct { u32 magic; u32 num; id details; } ps_slot_t;
#define PS_MAGIC 0x49505331u
static ps_slot_t g_iops[MAX_PS];
static volatile i32 g_iops_lock;
static u32 g_iops_seq;
static void ps_lock(void) { while (!OSSpinLockTry(&g_iops_lock)) {} }
static ps_slot_t *ps_of(void *ps) {
    ps_slot_t *s = ps;
    return s >= g_iops && s < g_iops + MAX_PS && s->magic == PS_MAGIC ? s : 0;
}
IOReturn IOPSCreatePowerSource(void **outPS) {
    if (!outPS) return kIOReturnBadArgument;
    *outPS = 0;
    ps_lock();
    for (int i = 0; i < MAX_PS; i++) {
        if (g_iops[i].magic) continue;
        g_iops[i].magic = PS_MAGIC;
        g_iops[i].num = ++g_iops_seq;
        g_iops[i].details = 0;
        *outPS = &g_iops[i];
        OSSpinLockUnlock(&g_iops_lock);
        return kIOReturnSuccess;
    }
    OSSpinLockUnlock(&g_iops_lock);
    return kIOReturnNoResources;
}
/* os detalhes substituem os anteriores; a chave kIOPSPowerSourceIDKey ("Power Source ID") recebe o número da fonte */
IOReturn IOPSSetPowerSourceDetails(void *ps, id details) {
    if (!details || CFGetTypeID(details) != CFDictionaryGetTypeID()) return kIOReturnBadArgument;
    id d = CFDictionaryCreateMutableCopy(0, 0, details);
    if (!d) return kIOReturnNoMemory;
    ps_lock();
    ps_slot_t *s = ps_of(ps);
    if (!s) { OSSpinLockUnlock(&g_iops_lock); objc_release(d); return kIOReturnBadArgument; }
    MSG(void, d, "setObject:forKey:", cx_num_i((i64)s->num), cx_str("Power Source ID"));
    id old = s->details;
    s->details = d;
    OSSpinLockUnlock(&g_iops_lock);
    if (old) objc_release(old);
    return kIOReturnSuccess;
}
IOReturn IOPSReleasePowerSource(void *ps) {
    ps_lock();
    ps_slot_t *s = ps_of(ps);
    if (!s) { OSSpinLockUnlock(&g_iops_lock); return kIOReturnBadArgument; }
    id old = s->details;
    s->magic = 0;
    s->details = 0;
    OSSpinLockUnlock(&g_iops_lock);
    if (old) objc_release(old);
    return kIOReturnSuccess;
}
/* para iokit_energia.c: as descrições publicadas (+1, array novo) e a busca de uma delas (sem +1) */
id cx_iops_lista(void) {
    id a = MSG0(id, cls("NSMutableArray"), "new");
    ps_lock();
    for (int i = 0; i < MAX_PS; i++)
        if (g_iops[i].magic && g_iops[i].details) MSG(void, a, "addObject:", g_iops[i].details);
    OSSpinLockUnlock(&g_iops_lock);
    return a;
}
id cx_iops_descricao(id ps) {
    id r = 0;
    ps_lock();
    for (int i = 0; i < MAX_PS && !r; i++)
        if (g_iops[i].magic && g_iops[i].details && g_iops[i].details == ps) r = ps;
    OSSpinLockUnlock(&g_iops_lock);
    return r;
}

/* ================================================================ IOCircularDataQueue */
enum { kIOCircularDataQueueCreateConsumer = 1, kIOCircularDataQueueCreateProducer = 2 };
#define CDQ_MAGIC 0x31514443u                /* "CDQ1" */
typedef struct { u32 magic, num, entry_size, pad; u64 seq; u8 rsv[40]; } cdq_shared_t;   /* 64 bytes */
typedef struct { u64 gen; u32 size, pad; u8 data[]; } cdq_entry_t;                         /* gen = 2g (pronta) ou 2g+1 (sendo escrita) */
typedef struct { cdq_shared_t *sh; u64 addr, len; u32 options, connect, mem_type; u64 cursor; } cdq_t;

static u64 cdq_stride(const cdq_shared_t *sh) { return (sizeof(cdq_entry_t) + (u64)sh->entry_size + 7) & ~7ull; }
static cdq_entry_t *cdq_entry(cdq_t *q, u64 g) {
    return (cdq_entry_t *)((u8 *)q->sh + sizeof(cdq_shared_t) + ((g - 1) % q->sh->num) * cdq_stride(q->sh));
}
IOReturn IOCircularDataQueueCreateWithConnection(u32 options, u32 connect, u32 memoryType, cdq_t **pQueue) {
    if (!pQueue || !(options & (kIOCircularDataQueueCreateConsumer | kIOCircularDataQueueCreateProducer))) return kIOReturnBadArgument;
    *pQueue = 0;
    u64 addr = 0, len = 0;
    IOReturn r = IOConnectMapMemory64(connect, memoryType, mach_task_self(), &addr, &len, 1 /* kIOMapAnywhere */);
    if (r != kIOReturnSuccess) return r;
    cdq_shared_t *sh = (cdq_shared_t *)(uintptr_t)addr;
    if (len < sizeof *sh || sh->magic != CDQ_MAGIC || !sh->num || !sh->entry_size ||
        sizeof *sh + (u64)sh->num * cdq_stride(sh) > len) {
        IOConnectUnmapMemory64(connect, memoryType, mach_task_self(), addr);
        return kIOReturnBadArgument;
    }
    cdq_t *q = calloc(1, sizeof *q);
    if (!q) { IOConnectUnmapMemory64(connect, memoryType, mach_task_self(), addr); return kIOReturnNoMemory; }
    q->sh = sh; q->addr = addr; q->len = len; q->options = options; q->connect = connect; q->mem_type = memoryType;
    *pQueue = q;
    return kIOReturnSuccess;
}
IOReturn IOCircularDataQueueDestroy(cdq_t **pQueue) {
    if (!pQueue || !*pQueue) return kIOReturnBadArgument;
    cdq_t *q = *pQueue;
    IOConnectUnmapMemory64(q->connect, q->mem_type, mach_task_self(), q->addr);
    free(q);
    *pQueue = 0;
    return kIOReturnSuccess;
}
IOReturn IOCircularDataQueueEnqueue(cdq_t *q, const void *data, size_t n) {
    if (!q || (!data && n)) return kIOReturnBadArgument;
    if (!(q->options & kIOCircularDataQueueCreateProducer)) return kIOReturnNotPermitted;
    if (n > q->sh->entry_size) return kIOReturnNoSpace;
    u64 g = __atomic_load_n(&q->sh->seq, __ATOMIC_RELAXED) + 1;
    cdq_entry_t *e = cdq_entry(q, g);
    __atomic_store_n(&e->gen, 2 * g + 1, __ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    memcpy(e->data, data, n);
    e->size = (u32)n;
    __atomic_store_n(&e->gen, 2 * g, __ATOMIC_RELEASE);
    __atomic_store_n(&q->sh->seq, g, __ATOMIC_RELEASE);
    return kIOReturnSuccess;
}
/* confere a entrada da geração g: kIOReturnUnderrun (não existe ainda), kIOReturnOverrun (sobrescrita/em escrita) */
static IOReturn cdq_check(cdq_t *q, u64 g) {
    u64 seq = __atomic_load_n(&q->sh->seq, __ATOMIC_ACQUIRE);
    if (!g || g > seq) return kIOReturnUnderrun;
    if (seq - g >= q->sh->num) return kIOReturnOverrun;
    if (__atomic_load_n(&cdq_entry(q, g)->gen, __ATOMIC_ACQUIRE) != 2 * g) return kIOReturnOverrun;
    return kIOReturnSuccess;
}
static IOReturn cdq_get(cdq_t *q, u64 g, void **data, size_t *size) {
    if (!q || !data || !size) return kIOReturnBadArgument;
    if (!(q->options & kIOCircularDataQueueCreateConsumer)) return kIOReturnNotPermitted;
    IOReturn r = cdq_check(q, g);
    if (r) return r;
    cdq_entry_t *e = cdq_entry(q, g);
    *data = e->data;
    *size = e->size;
    q->cursor = g;
    return kIOReturnSuccess;
}
/* cópia: *size entra com a capacidade; a geração é conferida depois da cópia (o produtor pode ter passado) */
static IOReturn cdq_copy(cdq_t *q, u64 g, void *data, size_t *size) {
    if (!q || !data || !size) return kIOReturnBadArgument;
    if (!(q->options & kIOCircularDataQueueCreateConsumer)) return kIOReturnNotPermitted;
    IOReturn r = cdq_check(q, g);
    if (r) return r;
    cdq_entry_t *e = cdq_entry(q, g);
    size_t n = e->size;
    if (n > *size) return kIOReturnNoSpace;
    memcpy(data, e->data, n);
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if ((r = cdq_check(q, g))) return r;
    *size = n;
    q->cursor = g;
    return kIOReturnSuccess;
}
static u64 cdq_latest(cdq_t *q) { return q ? __atomic_load_n(&q->sh->seq, __ATOMIC_ACQUIRE) : 0; }
IOReturn IOCircularDataQueueGetLatest(cdq_t *q, void **d, size_t *n) { return cdq_get(q, cdq_latest(q), d, n); }
IOReturn IOCircularDataQueueCopyLatest(cdq_t *q, void *d, size_t *n) { return cdq_copy(q, cdq_latest(q), d, n); }
IOReturn IOCircularDataQueueGetNext(cdq_t *q, void **d, size_t *n) { return cdq_get(q, q ? q->cursor + 1 : 0, d, n); }
IOReturn IOCircularDataQueueCopyNext(cdq_t *q, void *d, size_t *n) { return cdq_copy(q, q ? q->cursor + 1 : 0, d, n); }
IOReturn IOCircularDataQueueGetPrevious(cdq_t *q, void **d, size_t *n) { return cdq_get(q, q && q->cursor ? q->cursor - 1 : 0, d, n); }
IOReturn IOCircularDataQueueCopyPrevious(cdq_t *q, void *d, size_t *n) { return cdq_copy(q, q && q->cursor ? q->cursor - 1 : 0, d, n); }
IOReturn IOCircularDataQueueGetCurrent(cdq_t *q, void **d, size_t *n) { return cdq_get(q, q ? q->cursor : 0, d, n); }
IOReturn IOCircularDataQueueCopyCurrent(cdq_t *q, void *d, size_t *n) { return cdq_copy(q, q ? q->cursor : 0, d, n); }
IOReturn IOCircularDataQueueIsCurrentDataValid(cdq_t *q) { return q ? cdq_check(q, q->cursor) : kIOReturnBadArgument; }
IOReturn IOCircularDataQueueSetCursorLatest(cdq_t *q) {
    if (!q) return kIOReturnBadArgument;
    q->cursor = cdq_latest(q);
    return kIOReturnSuccess;
}
