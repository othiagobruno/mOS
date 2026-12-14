/*
 * mOS libSystem — OSServices: o que faltava de Power.h, KeychainCore.h e da parte mutável do CSIdentity.
 *
 * Power.h (deprecado desde o 10.8, ainda exportado):
 *   Current/Maximum/MinimumProcessorSpeed e GetCPUSpeed leem hw.cpufrequency(_max/_min) e devolvem MHz; sem o sysctl
 *   devolvem 0, como o macOS num Mac com Apple silicon (medido: as quatro dão 0). BatteryCount conta as fontes
 *   "InternalBattery" do IOPSCopyPowerSourcesInfo (iokit_energia.c). A fila de sono (SleepQInstall/Remove) é guardada de
 *   verdade, encadeada por sleepQLink; o mOS não suspende a máquina com processos de usuário rodando (o mesmo motivo
 *   do IORegisterForSystemPower em iokit_registro.c), então nenhum sleepQProc é chamado.
 *
 * KeychainCore.h: cada KC* é a SecKeychain* equivalente (security.c, security_legacy.c, chrome.c). Comportamentos
 *   medidos no macOS 27 e reproduzidos aqui:
 *   - KCNewItem cria um item fora do Keychain (aqui um CFMutableDictionary com os atributos por tag e o segredo);
 *     KCUpdateItem e KCGetKeychain nele dão errKCNoSuchKeychain, KCDeleteItem dá errKCInvalidItemRef;
 *   - KCGetAttribute: 'clas' e 'crtr' voltam como UInt32 da máquina; atributo ausente = errKCNoSuchAttr sem mexer em
 *     actualLength; buffer curto = errKCBufferTooSmall com actualLength preenchido (o mesmo no KCGetData);
 *   - KCGetKeychainName dá o nome do arquivo em Pascal; kcgetkeychainname dá o caminho inteiro em C;
 *   - KCGetIndKeychain é de base 1; fora da lista = errKCInvalidKeychain;
 *   - KCAddCallback repetido = errKCDuplicateCallback; KCRemoveCallback de quem não está = errKCInvalidCallback;
 *   - KCFindFirstItem com atributos e sem 'clas' = errKCNoSuchAttr; KCReleaseSearch(NULL) = errKCInvalidSearchRef;
 *   - versão do Keychain Manager 0x02028000 (o mesmo valor do SecKeychainGetVersion).
 *   Os callbacks registrados recebem os eventos das operações feitas por esta API (apagar, atualizar, trancar, trocar
 *   o padrão). O Keychain do mOS guarda senhas genp/inet, certificados, chaves e identidades: não há item AppleShare
 *   ('ashp'), então KCFindAppleSharePassword não acha nada (errKCItemNotFound, o mesmo do macOS sem esses itens).
 *   Num item já gravado, KCSetAttribute/KCSetData gravam na hora (SecKeychainItemModifyAttributesAndData) e
 *   KCUpdateItem só confere que o item existe.
 *
 * CSIdentity (a consulta está em csidentity.c): a identidade é uma cópia particular que pode ser mudada em memória
 *   (nome completo, e-mail, imagem, apelidos, membros, senha, certificado, habilitada, apagar). O mOS não deixa um
 *   app criar nem mudar contas (SYS_ACCOUNT só lista e confere senha), então CSIdentityCommit de uma identidade com
 *   mudanças falha com kCSIdentityPermissionErr no kCSIdentityErrorDomain; sem mudanças não há o que gravar e dá certo.
 *   O commit assíncrono entrega o mesmo resultado pelo statusUpdated no run loop pedido. A consulta assíncrona roda a
 *   consulta e entrega ResultsAdded + SearchPhaseFinished pelo run loop. Consultas por UUID, por referência persistente
 *   e de membros de grupo usam o filtro de csidentity.c (cx_csidentity_query_filter). As classes __CSIdentity* ganham
 *   _cfTypeID, isEqual:/hash (mesma classe e mesmo UUID, como no macOS) e dealloc (solta o estado em memória):
 *   cx_osservices_onda14_init faz isso no início, e cada função daqui também o garante.
 * Código próprio; tipos e constantes do MacOSX.sdk (Power.h, KeychainCore.h, MacErrors.h, CSIdentity*.h).
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"

typedef int OSStatus;
typedef unsigned char Boolean;

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id CFRetain(id o);
void CFRelease(id o);
u64 CFGetTypeID(id o);
u64 CFStringGetTypeID(void);
u64 CFDictionaryGetTypeID(void);
u8 CFEqual(id a, id b);
long CFArrayGetCount(id a);
id CFArrayGetValueAtIndex(id a, long i);
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);
id CFArrayCreateMutableCopy(void *alloc, long cap, id a);
void CFArrayAppendValue(id a, id v);
void CFArrayRemoveValueAtIndex(id a, long i);
id CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
void CFDictionarySetValue(id d, const void *k, const void *v);
void CFDictionaryRemoveValue(id d, const void *k);
const void *CFDictionaryGetValue(id d, const void *k);
long CFDictionaryGetCount(id d);
void CFDictionaryGetKeysAndValues(id d, const void **k, const void **v);
id CFDataCreate(void *alloc, const u8 *b, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
id CFNumberCreate(void *alloc, long type, const void *p);
u8 CFNumberGetValue(id n, long type, void *p);
id CFStringCreateCopy(void *alloc, id s);
id CFStringCreateWithCString(void *alloc, const char *s, u32 enc);
u8 CFStringGetCString(id s, char *buf, long n, u32 enc);
id CFErrorCreate(void *alloc, id domain, long code, id info);
id CFRunLoopSourceCreate(void *alloc, long order, void *ctx);
void CFRunLoopAddSource(id rl, id src, id mode);
void CFRunLoopRemoveSource(id rl, id src, id mode);
void CFRunLoopSourceSignal(id src);
void CFRunLoopSourceInvalidate(id src);
void CFRunLoopWakeUp(id rl);
id CFRunLoopGetCurrent(void);
extern const char kCFTypeArrayCallBacks[], kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
extern id kCFRunLoopDefaultMode;
int sysctlbyname(const char *n, void *o, size_t *ol, const void *nv, size_t nl);
id IOPSCopyPowerSourcesInfo(void);
id IOPSCopyPowerSourcesList(id blob);
id IOPSGetPowerSourceDescription(id blob, id ps);
IMP cx_lookup(cx_class_t *cls, SEL sel);
void cx_add_method(cx_class_t *cls, const char *sel, void *imp);
SEL sel_registerName(const char *n);

#define kCFStringEncodingUTF8 0x08000100u
#define kCFNumberSInt32Type 3

/* ================================================================ Power.h */
static long cpu_mhz(const char *name) {
    u64 hz = 0;
    size_t n = sizeof hz;
    if (sysctlbyname(name, &hz, &n, 0, 0) != 0 || n == 0) return 0;
    if (n == 4) hz = *(u32 *)&hz;
    return (long)(hz / 1000000u);
}
long GetCPUSpeed(void) { return cpu_mhz("hw.cpufrequency"); }
short CurrentProcessorSpeed(void) { return (short)cpu_mhz("hw.cpufrequency"); }
short MaximumProcessorSpeed(void) { return (short)cpu_mhz("hw.cpufrequency_max"); }
short MinimumProcessorSpeed(void) { return (short)cpu_mhz("hw.cpufrequency_min"); }
/* baterias internas (kIOPSTypeKey "Type" = kIOPSInternalBatteryType "InternalBattery") */
short BatteryCount(void) {
    id blob = IOPSCopyPowerSourcesInfo();
    if (!blob) return 0;
    id list = IOPSCopyPowerSourcesList(blob);
    short n = 0;
    id key = cx_str("Type"), bat = cx_str("InternalBattery");
    for (long i = 0; list && i < CFArrayGetCount(list); i++) {
        id d = IOPSGetPowerSourceDescription(blob, CFArrayGetValueAtIndex(list, i));
        id t = d ? (id)CFDictionaryGetValue(d, key) : 0;
        if (t && CFEqual(t, bat)) n++;
    }
    if (list) CFRelease(list);
    CFRelease(blob);
    return n;
}

typedef struct SleepQRec SleepQRec;
typedef long (*SleepQProcPtr)(long message, SleepQRec *rec);
struct SleepQRec { SleepQRec *sleepQLink; short sleepQType; SleepQProcPtr sleepQProc; short sleepQFlags; };
/* UPP no Mac OS X é o próprio ponteiro de função (Power.h) */
SleepQProcPtr NewSleepQUPP(SleepQProcPtr routine) { return routine; }
void DisposeSleepQUPP(SleepQProcPtr upp) { (void)upp; }   /* nada foi alocado em NewSleepQUPP */
long InvokeSleepQUPP(long message, SleepQRec *rec, SleepQProcPtr upp) { return upp ? upp(message, rec) : 0; }
static SleepQRec *g_sleepq;
static int g_sleepq_lock;
static void sq_lock(void) { while (__atomic_exchange_n(&g_sleepq_lock, 1, __ATOMIC_ACQUIRE)) {} }
static void sq_unlock(void) { __atomic_store_n(&g_sleepq_lock, 0, __ATOMIC_RELEASE); }
void SleepQInstall(SleepQRec *rec) {
    if (!rec) return;
    sq_lock();
    SleepQRec **pp = &g_sleepq;
    while (*pp && *pp != rec) pp = &(*pp)->sleepQLink;
    if (!*pp) { rec->sleepQLink = 0; *pp = rec; }           /* no fim da fila, uma vez só */
    sq_unlock();
}
void SleepQRemove(SleepQRec *rec) {
    if (!rec) return;
    sq_lock();
    for (SleepQRec **pp = &g_sleepq; *pp; pp = &(*pp)->sleepQLink)
        if (*pp == rec) { *pp = rec->sleepQLink; rec->sleepQLink = 0; break; }
    sq_unlock();
}

/* ================================================================ KeychainCore.h */
enum {
    errKCNotAvailable = -25291, errKCNoSuchKeychain = -25294, errKCInvalidKeychain = -25295,
    errKCDuplicateCallback = -25297, errKCInvalidCallback = -25298, errKCItemNotFound = -25300,
    errKCBufferTooSmall = -25301, errKCNoSuchAttr = -25303, errKCInvalidItemRef = -25304,
    errKCInvalidSearchRef = -25305, errKCReadOnlyAttr = -25309, kcParamErr = -50, kcMemFullErr = -108
};
enum { kLockKCEvent = 1, kDeleteKCEvent = 4, kUpdateKCEvent = 5, kDefaultChangedKCEvent = 9 };
#define FCC(a, b, c, d) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(c) << 8) | (u32)(d))
#define TAG_CLAS FCC('c', 'l', 'a', 's')
#define TAG_CRTR FCC('c', 'r', 't', 'r')
#define TAG_SVCE FCC('s', 'v', 'c', 'e')
#define TAG_ACCT FCC('a', 'c', 'c', 't')
#define TAG_SRVR FCC('s', 'r', 'v', 'r')
#define TAG_SDMN FCC('s', 'd', 'm', 'n')
#define TAG_PATH FCC('p', 'a', 't', 'h')
#define TAG_PORT FCC('p', 'o', 'r', 't')
#define TAG_PTCL FCC('p', 't', 'c', 'l')
#define TAG_ATYP FCC('a', 't', 'y', 'p')
#define CLS_GENP FCC('g', 'e', 'n', 'p')
#define CLS_INET FCC('i', 'n', 'e', 't')

typedef struct { u32 tag; u32 length; void *data; } KCAttribute;
typedef struct { u32 count; KCAttribute *attr; } KCAttributeList;
typedef struct { u32 version; id item; i32 processID[2]; i32 event[4]; id keychain; } KCCallbackInfo;
typedef OSStatus (*KCCallbackProcPtr)(u16 event, KCCallbackInfo *info, void *ctx);
typedef struct { u8 b[80]; } FSRef;

OSStatus SecKeychainGetVersion(u32 *v);
OSStatus SecKeychainSetUserInteractionAllowed(Boolean on);
OSStatus SecKeychainGetUserInteractionAllowed(Boolean *on);
OSStatus SecKeychainOpen(const char *path, id *kc);
OSStatus SecKeychainGetPath(id kc, u32 *len, char *path);
OSStatus SecKeychainCopyDefault(id *kc);
OSStatus SecKeychainSetDefault(id kc);
OSStatus SecKeychainGetStatus(id kc, u32 *st);
OSStatus SecKeychainCopySearchList(id *list);
OSStatus SecKeychainLock(id kc);
OSStatus SecKeychainFindGenericPassword(id kc, u32 sl, const char *svc, u32 al, const char *acc, u32 *pl, void **pw, id *item);
OSStatus SecKeychainFindInternetPassword(id kc, u32 srvl, const char *srv, u32 dl, const char *dom, u32 al, const char *acc,
                                         u32 pathl, const char *path, u16 port, u32 proto, u32 auth, u32 *pl, void **pw, id *item);
OSStatus SecKeychainItemFreeContent(void *attrs, void *data);
OSStatus SecKeychainItemCopyContent(id item, u32 *cls, void *attrs, u32 *len, void **data);
OSStatus SecKeychainItemModifyAttributesAndData(id item, const void *attrs, u32 len, const void *data);
OSStatus SecKeychainItemDelete(id item);
OSStatus SecKeychainSearchCreateFromAttributes(id kcs, u32 cls, const void *attrs, id *search);
OSStatus SecKeychainSearchCopyNext(id search, id *item);
OSStatus FSRefMakePath(const FSRef *ref, u8 *path, u32 max);
OSStatus FSPathMakeRef(const u8 *path, FSRef *ref, Boolean *isdir);
short FSNewAlias(const FSRef *from, const FSRef *target, void ***alias);
short FSResolveAlias(const FSRef *from, void **alias, FSRef *target, Boolean *changed);

OSStatus KCGetKeychainManagerVersion(u32 *vers) { u32 v; OSStatus s = SecKeychainGetVersion(&v); if (vers) *vers = v; return s; }
OSStatus KCSetInteractionAllowed(Boolean state) { return SecKeychainSetUserInteractionAllowed(state); }
Boolean KCIsInteractionAllowed(void) { Boolean on = 0; return SecKeychainGetUserInteractionAllowed(&on) == 0 && on; }

/* ---- callbacks: registro próprio, chamado pelas operações desta API */
#define KC_MAXCB 32
static struct { KCCallbackProcPtr fn; u16 mask; void *ctx; } g_kccb[KC_MAXCB];
static int g_kccb_lock;
static void cb_lock(void) { while (__atomic_exchange_n(&g_kccb_lock, 1, __ATOMIC_ACQUIRE)) {} }
static void cb_unlock(void) { __atomic_store_n(&g_kccb_lock, 0, __ATOMIC_RELEASE); }
KCCallbackProcPtr NewKCCallbackUPP(KCCallbackProcPtr routine) { return routine; }
void DisposeKCCallbackUPP(KCCallbackProcPtr upp) { (void)upp; }   /* NewKCCallbackUPP não aloca */
OSStatus InvokeKCCallbackUPP(u16 ev, KCCallbackInfo *info, void *ctx, KCCallbackProcPtr upp) { return upp ? upp(ev, info, ctx) : kcParamErr; }
OSStatus KCAddCallback(KCCallbackProcPtr fn, u16 mask, void *ctx) {
    if (!fn) return errKCInvalidCallback;
    OSStatus st = kcMemFullErr;
    cb_lock();
    int free_i = -1;
    for (int i = 0; i < KC_MAXCB; i++) {
        if (g_kccb[i].fn == fn) { st = errKCDuplicateCallback; free_i = -2; break; }
        if (!g_kccb[i].fn && free_i == -1) free_i = i;
    }
    if (free_i >= 0) { g_kccb[free_i].fn = fn; g_kccb[free_i].mask = mask; g_kccb[free_i].ctx = ctx; st = 0; }
    cb_unlock();
    return st;
}
OSStatus KCRemoveCallback(KCCallbackProcPtr fn) {
    OSStatus st = errKCInvalidCallback;
    cb_lock();
    for (int i = 0; i < KC_MAXCB; i++) if (fn && g_kccb[i].fn == fn) { g_kccb[i].fn = 0; st = 0; break; }
    cb_unlock();
    return st;
}
static void kc_notify(u16 ev, id item, id kc) {
    KCCallbackProcPtr fn[KC_MAXCB];
    void *ctx[KC_MAXCB];
    int n = 0;
    cb_lock();
    for (int i = 0; i < KC_MAXCB; i++) if (g_kccb[i].fn && (g_kccb[i].mask & (1u << ev))) { fn[n] = g_kccb[i].fn; ctx[n] = g_kccb[i].ctx; n++; }
    cb_unlock();
    KCCallbackInfo info;
    memset(&info, 0, sizeof info);
    info.item = item;
    info.keychain = kc;
    for (int i = 0; i < n; i++) fn[i](ev, &info, ctx[i]);
}

/* ---- Keychains: o mOS tem um por usuário (security.c) */
OSStatus KCGetDefaultKeychain(id *kc) { if (!kc) return kcParamErr; *kc = 0; return SecKeychainCopyDefault(kc); }
OSStatus KCSetDefaultKeychain(id kc) {
    if (!kc) return errKCInvalidKeychain;
    OSStatus st = SecKeychainSetDefault(kc);
    if (st == 0) kc_notify(kDefaultChangedKCEvent, 0, kc);
    return st;
}
OSStatus KCReleaseKeychain(id *kc) {
    if (!kc || !*kc) return errKCInvalidKeychain;
    CFRelease(*kc);
    *kc = 0;
    return 0;
}
OSStatus KCGetStatus(id kc, u32 *status) { if (!status) return kcParamErr; return SecKeychainGetStatus(kc, status); }
OSStatus KCLock(id kc) {
    OSStatus st = SecKeychainLock(kc);
    if (st == 0) kc_notify(kLockKCEvent, 0, kc);
    return st;
}
u16 KCCountKeychains(void) {
    id l = 0;
    if (SecKeychainCopySearchList(&l) != 0 || !l) return 0;
    long n = CFArrayGetCount(l);
    CFRelease(l);
    return (u16)n;
}
OSStatus KCGetIndKeychain(u16 index, id *kc) {
    if (!kc) return kcParamErr;
    *kc = 0;
    id l = 0;
    OSStatus st = SecKeychainCopySearchList(&l);
    if (st != 0) return st;
    long n = l ? CFArrayGetCount(l) : 0;
    if (index < 1 || index > n) st = errKCInvalidKeychain;   /* base 1, medido */
    else *kc = CFRetain(CFArrayGetValueAtIndex(l, index - 1));
    if (l) CFRelease(l);
    return st;
}
static OSStatus kc_path(id kc, char *buf, u32 cap) {
    id def = 0;
    if (!kc) { OSStatus s = SecKeychainCopyDefault(&def); if (s != 0) return s; kc = def; }
    u32 len = cap;
    OSStatus st = SecKeychainGetPath(kc, &len, buf);
    if (def) CFRelease(def);
    return st;
}
/* Pascal: só o nome do arquivo (medido: "login.keychain-db") */
OSStatus KCGetKeychainName(id kc, u8 *name) {
    if (!name) return kcParamErr;
    char p[1024];
    OSStatus st = kc_path(kc, p, sizeof p);
    if (st != 0) return st;
    const char *b = strrchr(p, '/');
    b = b ? b + 1 : p;
    size_t n = strlen(b);
    if (n > 255) n = 255;
    name[0] = (u8)n;
    memcpy(name + 1, b, n);
    return 0;
}
/* versão C: o caminho inteiro (medido) */
OSStatus kcgetkeychainname(id kc, char *name) {
    if (!name) return kcParamErr;
    char p[1024];
    OSStatus st = kc_path(kc, p, sizeof p);
    if (st == 0) memcpy(name, p, strlen(p) + 1);
    return st;
}
OSStatus KCMakeKCRefFromFSRef(FSRef *ref, id *kc) {
    if (!ref || !kc) return kcParamErr;
    *kc = 0;
    u8 p[1024];
    OSStatus st = FSRefMakePath(ref, p, sizeof p);
    return st ? st : SecKeychainOpen((const char *)p, kc);
}
OSStatus KCMakeKCRefFromAlias(void **alias, id *kc) {
    if (!alias || !kc) return kcParamErr;
    *kc = 0;
    FSRef r;
    Boolean changed = 0;
    short e = FSResolveAlias(0, alias, &r, &changed);
    return e ? e : KCMakeKCRefFromFSRef(&r, kc);
}
OSStatus KCMakeAliasFromKCRef(id kc, void ***alias) {
    if (!alias) return kcParamErr;
    *alias = 0;
    char p[1024];
    OSStatus st = kc_path(kc, p, sizeof p);
    if (st != 0) return st;
    FSRef r;
    if ((st = FSPathMakeRef((const u8 *)p, &r, 0)) != 0) return st;
    return FSNewAlias(0, &r, alias);
}

/* ---- itens: gravado = a referência CFString do security.c; novo = CFMutableDictionary (tag -> CFData) */
static id g_kc_data_key, g_kc_mark_key;
static void kc_keys(void) {
    if (!g_kc_data_key) { g_kc_data_key = objc_retain(cx_str("mOS-kc-data")); g_kc_mark_key = objc_retain(cx_str("mOS-kc-item")); }
}
static int is_new_item(id it) {
    kc_keys();
    return it && CFGetTypeID(it) == CFDictionaryGetTypeID() && CFDictionaryGetValue(it, g_kc_mark_key);
}
static int is_stored_item(id it) { return it && CFGetTypeID(it) == CFStringGetTypeID(); }
static id tag_key(u32 tag) { i32 t = (i32)tag; return CFNumberCreate(0, kCFNumberSInt32Type, &t); }
static void new_set(id it, u32 tag, const void *b, u32 n) {
    id k = tag_key(tag), v = CFDataCreate(0, b, n);
    CFDictionarySetValue(it, k, v);
    CFRelease(k); CFRelease(v);
}
static id new_get(id it, u32 tag) { id k = tag_key(tag); id v = (id)CFDictionaryGetValue(it, k); CFRelease(k); return v; }
static id new_item(u32 cls) {
    kc_keys();
    id it = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    if (!it) return 0;
    CFDictionarySetValue(it, g_kc_mark_key, g_kc_mark_key);
    new_set(it, TAG_CLAS, &cls, 4);
    return it;
}
static OSStatus put_out(const void *b, u32 n, u32 max, void *out, u32 *actual) {
    if (actual) *actual = n;
    if (!out) return 0;
    if (n > max) return errKCBufferTooSmall;
    memcpy(out, b, n);
    return 0;
}

OSStatus KCNewItem(u32 cls, u32 creator, u32 length, const void *data, id *item) {
    if (!item) return kcParamErr;
    *item = new_item(cls);
    if (!*item) return kcMemFullErr;
    if (creator) new_set(*item, TAG_CRTR, &creator, 4);
    id d = CFDataCreate(0, data, data ? length : 0);
    CFDictionarySetValue(*item, g_kc_data_key, d);
    CFRelease(d);
    return 0;
}
OSStatus KCReleaseItem(id *item) {
    if (!item || !*item) return errKCInvalidItemRef;
    CFRelease(*item);
    *item = 0;
    return 0;
}
OSStatus KCGetAttribute(id item, KCAttribute *attr, u32 *actual) {
    if (!attr) return kcParamErr;
    if (is_new_item(item)) {
        id v = new_get(item, attr->tag);
        if (!v) return errKCNoSuchAttr;
        return put_out(CFDataGetBytePtr(v), (u32)CFDataGetLength(v), attr->length, attr->data, actual);
    }
    if (!is_stored_item(item)) return errKCInvalidItemRef;
    u32 cls = 0;
    KCAttribute a = {attr->tag == TAG_CLAS ? TAG_SVCE : attr->tag, 0, 0};
    KCAttributeList al = {1, &a};
    OSStatus st = SecKeychainItemCopyContent(item, &cls, &al, 0, 0);
    if (st != 0) return st == errKCItemNotFound ? errKCInvalidItemRef : st;
    if (attr->tag == TAG_CLAS) st = put_out(&cls, 4, attr->length, attr->data, actual);
    else if (!a.data) st = errKCNoSuchAttr;
    else st = put_out(a.data, a.length, attr->length, attr->data, actual);
    SecKeychainItemFreeContent(&al, 0);
    return st;
}
OSStatus KCSetAttribute(id item, KCAttribute *attr) {
    if (!attr) return kcParamErr;
    if (is_new_item(item)) { new_set(item, attr->tag, attr->data, attr->data ? attr->length : 0); return 0; }
    if (!is_stored_item(item)) return errKCInvalidItemRef;
    if (attr->tag == TAG_CLAS) return errKCReadOnlyAttr;   /* a classe de um item gravado não muda */
    KCAttributeList al = {1, attr};
    OSStatus st = SecKeychainItemModifyAttributesAndData(item, &al, 0, 0);
    return st == errKCItemNotFound ? errKCInvalidItemRef : st;
}
OSStatus KCSetData(id item, u32 length, const void *data) {
    if (is_new_item(item)) {
        id d = CFDataCreate(0, data, data ? length : 0);
        CFDictionarySetValue(item, g_kc_data_key, d);
        CFRelease(d);
        return 0;
    }
    if (!is_stored_item(item)) return errKCInvalidItemRef;
    OSStatus st = SecKeychainItemModifyAttributesAndData(item, 0, length, data ? data : "");
    return st == errKCItemNotFound ? errKCInvalidItemRef : st;
}
OSStatus KCGetData(id item, u32 max, void *data, u32 *actual) {
    if (is_new_item(item)) {
        id d = (id)CFDictionaryGetValue(item, g_kc_data_key);
        return put_out(d ? CFDataGetBytePtr(d) : (const u8 *)"", d ? (u32)CFDataGetLength(d) : 0, max, data, actual);
    }
    if (!is_stored_item(item)) return errKCInvalidItemRef;
    u32 len = 0;
    void *buf = 0;
    OSStatus st = SecKeychainItemCopyContent(item, 0, 0, &len, &buf);
    if (st != 0) return st == errKCItemNotFound ? errKCInvalidItemRef : st;
    st = put_out(buf, len, max, data, actual);
    SecKeychainItemFreeContent(0, buf);
    return st;
}
static OSStatus stored_exists(id item) {
    u32 cls;
    OSStatus st = SecKeychainItemCopyContent(item, &cls, 0, 0, 0);
    return st == errKCItemNotFound ? errKCInvalidItemRef : st;
}
OSStatus KCGetKeychain(id item, id *kc) {
    if (!kc) return kcParamErr;
    *kc = 0;
    if (is_new_item(item)) return errKCNoSuchKeychain;     /* ainda não está em Keychain nenhum (medido) */
    if (!is_stored_item(item)) return errKCInvalidItemRef;
    OSStatus st = stored_exists(item);
    return st ? st : SecKeychainCopyDefault(kc);
}
OSStatus KCUpdateItem(id item) {
    if (is_new_item(item)) return errKCNoSuchKeychain;      /* medido */
    if (!is_stored_item(item)) return errKCInvalidItemRef;
    OSStatus st = stored_exists(item);
    if (st == 0) kc_notify(kUpdateKCEvent, item, 0);
    return st;
}
OSStatus KCDeleteItem(id item) {
    if (!is_stored_item(item)) return errKCInvalidItemRef;  /* item novo também (medido) */
    OSStatus st = SecKeychainItemDelete(item);
    if (st == 0) kc_notify(kDeleteKCEvent, item, 0);
    return st == errKCItemNotFound ? errKCInvalidItemRef : st;
}
/* a cópia é um item novo com a classe, os atributos conhecidos e o segredo (medido: a cópia não é gravada sozinha) */
OSStatus KCCopyItem(id item, id dest, id *copy) {
    (void)dest;
    if (!copy) return kcParamErr;
    *copy = 0;
    if (is_new_item(item)) {
        id c = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
        if (!c) return kcMemFullErr;
        long n = CFDictionaryGetCount(item);
        const void **k = malloc(sizeof(void *) * (size_t)(n ? n : 1) * 2);
        if (!k) { CFRelease(c); return kcMemFullErr; }
        CFDictionaryGetKeysAndValues(item, k, k + n);
        for (long i = 0; i < n; i++) CFDictionarySetValue(c, k[i], k[n + i]);
        free(k);
        *copy = c;
        return 0;
    }
    if (!is_stored_item(item)) return errKCInvalidItemRef;
    static const u32 tags[] = {TAG_SVCE, TAG_ACCT, FCC('l', 'a', 'b', 'l'), FCC('d', 'e', 's', 'c'), FCC('i', 'c', 'm', 't'),
                               FCC('g', 'e', 'n', 'a'), TAG_SRVR, TAG_SDMN, TAG_PATH, TAG_PORT, TAG_PTCL, TAG_ATYP};
    enum { NT = sizeof tags / sizeof tags[0] };
    KCAttribute a[NT];
    for (int i = 0; i < NT; i++) { a[i].tag = tags[i]; a[i].length = 0; a[i].data = 0; }
    KCAttributeList al = {NT, a};
    u32 cls = 0, len = 0;
    void *data = 0;
    OSStatus st = SecKeychainItemCopyContent(item, &cls, &al, &len, &data);
    if (st != 0) return st == errKCItemNotFound ? errKCInvalidItemRef : st;
    id c = new_item(cls);
    if (c) {
        for (int i = 0; i < NT; i++) if (a[i].data) new_set(c, a[i].tag, a[i].data, a[i].length);
        id d = CFDataCreate(0, data, len);
        CFDictionarySetValue(c, g_kc_data_key, d);
        CFRelease(d);
    }
    SecKeychainItemFreeContent(&al, data);
    if (!c) return kcMemFullErr;
    *copy = c;
    return 0;
}

/* ---- busca */
OSStatus KCFindFirstItem(id kc, const KCAttributeList *attrs, id *search, id *item) {
    if (!search || !item) return kcParamErr;
    *search = 0;
    *item = 0;
    u32 cls = 0;
    u32 n = attrs ? attrs->count : 0;
    KCAttribute *rest = malloc(sizeof(KCAttribute) * (n ? n : 1));
    if (!rest) return kcMemFullErr;
    u32 k = 0;
    for (u32 i = 0; i < n; i++) {
        const KCAttribute *a = &attrs->attr[i];
        if (a->tag == TAG_CLAS && a->data && a->length == 4) memcpy(&cls, a->data, 4);
        else rest[k++] = *a;
    }
    OSStatus st = 0;
    if (k && !cls) st = errKCNoSuchAttr;                    /* sem classe não há atributo de busca (medido) */
    KCAttributeList rl = {k, rest};
    id s = 0;
    if (st == 0) st = SecKeychainSearchCreateFromAttributes(kc, cls, k ? &rl : 0, &s);
    free(rest);
    if (st != 0) return st;
    st = SecKeychainSearchCopyNext(s, item);
    if (st != 0) { CFRelease(s); return st; }
    *search = s;
    return 0;
}
OSStatus KCFindNextItem(id search, id *item) {
    if (!item) return kcParamErr;
    *item = 0;
    if (!search) return errKCInvalidSearchRef;
    return SecKeychainSearchCopyNext(search, item);
}
OSStatus KCReleaseSearch(id *search) {
    if (!search || !*search) return errKCInvalidSearchRef;  /* medido */
    CFRelease(*search);
    *search = 0;
    return 0;
}

/* ---- senhas: os parâmetros de texto são Pascal (KC*) ou C (kc*); NULL não filtra */
static OSStatus give_password(OSStatus st, u32 pl, void *pw, u32 max, void *out, u32 *actual, id *found, id *item) {
    if (st == 0) {
        st = put_out(pw, pl, max, out, actual);
        if (st == 0 && item) *item = *found;
        else if (*found) CFRelease(*found);
    }
    if (pw) SecKeychainItemFreeContent(0, pw);
    return st;
}
static OSStatus find_generic(const char *svc, u32 sl, const char *acc, u32 al, u32 max, void *out, u32 *actual, id *item) {
    if (item) *item = 0;
    u32 pl = 0;
    void *pw = 0;
    id found = 0;
    OSStatus st = SecKeychainFindGenericPassword(0, sl, svc, al, acc, &pl, &pw, &found);
    return give_password(st, pl, pw, max, out, actual, &found, item);
}
static OSStatus find_inet(const char *srv, u32 srvl, const char *dom, u32 dl, const char *acc, u32 al, const char *path, u32 pathl,
                          u16 port, u32 proto, u32 auth, u32 max, void *out, u32 *actual, id *item) {
    if (item) *item = 0;
    u32 pl = 0;
    void *pw = 0;
    id found = 0;
    OSStatus st = SecKeychainFindInternetPassword(0, srvl, srv, dl, dom, al, acc, pathl, path, port, proto, auth, &pl, &pw, &found);
    return give_password(st, pl, pw, max, out, actual, &found, item);
}
#define PS(p) ((p) ? (const char *)(p) + 1 : 0)
#define PL(p) ((p) ? (u32)(p)[0] : 0)
#define CS(s) ((s) ? (u32)strlen(s) : 0)
OSStatus KCFindGenericPassword(const u8 *svc, const u8 *acc, u32 max, void *pw, u32 *actual, id *item) {
    return find_generic(PS(svc), PL(svc), PS(acc), PL(acc), max, pw, actual, item);
}
OSStatus kcfindgenericpassword(const char *svc, const char *acc, u32 max, void *pw, u32 *actual, id *item) {
    return find_generic(svc, CS(svc), acc, CS(acc), max, pw, actual, item);
}
OSStatus KCFindInternetPassword(const u8 *srv, const u8 *dom, const u8 *acc, u16 port, u32 proto, u32 auth, u32 max, void *pw,
                                u32 *actual, id *item) {
    return find_inet(PS(srv), PL(srv), PS(dom), PL(dom), PS(acc), PL(acc), 0, 0, port, proto, auth, max, pw, actual, item);
}
OSStatus kcfindinternetpassword(const char *srv, const char *dom, const char *acc, u16 port, u32 proto, u32 auth, u32 max, void *pw,
                                u32 *actual, id *item) {
    return find_inet(srv, CS(srv), dom, CS(dom), acc, CS(acc), 0, 0, port, proto, auth, max, pw, actual, item);
}
OSStatus KCFindInternetPasswordWithPath(const u8 *srv, const u8 *dom, const u8 *acc, const u8 *path, u16 port, u32 proto, u32 auth,
                                        u32 max, void *pw, u32 *actual, id *item) {
    return find_inet(PS(srv), PL(srv), PS(dom), PL(dom), PS(acc), PL(acc), PS(path), PL(path), port, proto, auth, max, pw, actual, item);
}
OSStatus kcfindinternetpasswordwithpath(const char *srv, const char *dom, const char *acc, const char *path, u16 port, u32 proto,
                                        u32 auth, u32 max, void *pw, u32 *actual, id *item) {
    return find_inet(srv, CS(srv), dom, CS(dom), acc, CS(acc), path, CS(path), port, proto, auth, max, pw, actual, item);
}
/* o Keychain do mOS não guarda itens AppleShare ('ashp'): a busca não acha nada */
static OSStatus find_ashp(u32 *actual, id *item) {
    if (item) *item = 0;
    if (actual) *actual = 0;
    return errKCItemNotFound;
}
OSStatus KCFindAppleSharePassword(void *sig, const u8 *addr, const u8 *srv, const u8 *vol, const u8 *acc, u32 max, void *pw,
                                  u32 *actual, id *item) {
    (void)sig; (void)addr; (void)srv; (void)vol; (void)acc; (void)max; (void)pw;
    return find_ashp(actual, item);
}
OSStatus kcfindapplesharepassword(void *sig, const char *addr, const char *srv, const char *vol, const char *acc, u32 max, void *pw,
                                  u32 *actual, id *item) {
    (void)sig; (void)addr; (void)srv; (void)vol; (void)acc; (void)max; (void)pw;
    return find_ashp(actual, item);
}

/* ================================================================ CSIdentity (parte mutável) */
enum { kCSIdentityClassUser = 1, kCSIdentityClassGroup = 2 };
enum { kCSIdentityFlagHidden = 1 };
enum { kCSIdentityPermissionErr = -3, kCSIdentityCommitCompleted = 1 };
enum { kCSIdentityQueryStringEquals = 1 };
enum { kCSIdentityQueryEventSearchPhaseFinished = 1, kCSIdentityQueryEventResultsAdded = 2 };
#define TID_CSIDENTITY 0x43534944u                         /* 'CSID' */
#define TID_CSQUERY 0x43534951u                            /* 'CSIQ' */
#define TID_CSAUTH 0x43534941u                             /* 'CSIA' */
extern const void *kCSIdentityErrorDomain, *kCSIdentityGeneratePosixName;   /* osservices_chaves_sdk.c */
id CSGetLocalIdentityAuthority(void);
id CSIdentityQueryCreate(void *alloc, long cls, id authority);
u8 CSIdentityQueryExecute(id query, u64 flags, id *error);
id CSIdentityQueryCopyResults(id query);
id CSIdentityGetPosixName(id ident);
long CSIdentityGetClass(id ident);
id CSIdentityGetUUID(id ident);
u8 CSIdentityIsMemberOfGroup(id ident, id group);
id cx_csidentity_query_filter(int cls, int (*filter)(id, void *), void *fctx);   /* csidentity.c */

/* o mesmo layout de ident_t em csidentity.c (o objeto guarda o ponteiro no byte 8) */
typedef struct { int cls; char name[64]; char full[96]; unsigned id; int admin; } csi_t;
#define CSI(o) (*(csi_t **)((u8 *)(o) + 8))

/* estado em memória de cada objeto identidade (o que csidentity.c não guarda) */
typedef struct ext {
    struct ext *next;
    id obj;
    id email, imgurl, imgdata, imgtype, cert, password;
    id aliases, members;
    int disabled, deleted, created, dirty, committing;
    id async_src, async_rl, async_mode;
    void *ctx_info;
    void (*ctx_release)(const void *);
    void (*status_cb)(id, long, id, void *);
} ext_t;
static ext_t *g_ext;
static int g_ext_lock;
static void ext_lock(void) { while (__atomic_exchange_n(&g_ext_lock, 1, __ATOMIC_ACQUIRE)) {} }
static void ext_unlock(void) { __atomic_store_n(&g_ext_lock, 0, __ATOMIC_RELEASE); }
static cx_class_t *g_ident_cls, *g_query_cls, *g_auth_cls;

static void rel(id *p) { if (*p) { CFRelease(*p); *p = 0; } }
static void ext_free(ext_t *e) {
    rel(&e->email); rel(&e->imgurl); rel(&e->imgdata); rel(&e->imgtype); rel(&e->cert); rel(&e->password);
    rel(&e->aliases); rel(&e->members);
    free(e);
}
static int is_ident(id o) { return o && g_ident_cls && object_getClass(o) == g_ident_cls; }
static ext_t *ext_of(id o, int make) {
    ext_lock();
    ext_t *e = g_ext;
    while (e && e->obj != o) e = e->next;
    if (!e && make && (e = calloc(1, sizeof *e))) { e->obj = o; e->next = g_ext; g_ext = e; }
    ext_unlock();
    return e;
}
static u64 m_tid_ident(id s, SEL c) { (void)s; (void)c; return TID_CSIDENTITY; }
static u64 m_tid_query(id s, SEL c) { (void)s; (void)c; return TID_CSQUERY; }
static u64 m_tid_auth(id s, SEL c) { (void)s; (void)c; return TID_CSAUTH; }
/* duas identidades são CFEqual com a mesma classe e o mesmo UUID (CSIdentity.h); o UUID vem da classe e do nome */
static BOOL m_ident_eq(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!is_ident(o)) return NO;
    csi_t *a = CSI(s), *b = CSI(o);
    return a && b && a->cls == b->cls && !strcmp(a->name, b->name);
}
static u64 m_ident_hash(id s, SEL c) {
    (void)c;
    csi_t *a = CSI(s);
    u64 h = 1469598103934665603ull;
    if (a) { for (const char *p = a->name; *p; p++) h = (h ^ (u8)*p) * 1099511628211ull; h ^= (u64)a->cls; }
    return h;
}
static void m_ident_dealloc(id s, SEL c) {
    ext_lock();
    ext_t **pp = &g_ext, *e = 0;
    while (*pp && (*pp)->obj != s) pp = &(*pp)->next;
    if (*pp) { e = *pp; *pp = e->next; }
    ext_unlock();
    if (e) ext_free(e);
    IMP sup = cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
void cx_osservices_onda14_init(void) {
    static int done;
    if (__atomic_load_n(&done, __ATOMIC_ACQUIRE)) return;
    static int busy;
    if (__atomic_exchange_n(&busy, 1, __ATOMIC_ACQ_REL)) { while (!__atomic_load_n(&done, __ATOMIC_ACQUIRE)) {} return; }
    CSGetLocalIdentityAuthority();                         /* define as classes __CSIdentity* (boot de csidentity.c) */
    g_ident_cls = cx_class_named("__CSIdentity");
    g_query_cls = cx_class_named("__CSIdentityQuery");
    g_auth_cls = cx_class_named("__CSIdentityAuthority");
    if (g_ident_cls) {
        cx_add_method(g_ident_cls, "_cfTypeID", (void *)m_tid_ident);
        cx_add_method(g_ident_cls, "isEqual:", (void *)m_ident_eq);
        cx_add_method(g_ident_cls, "hash", (void *)m_ident_hash);
        cx_add_method(g_ident_cls, "dealloc", (void *)m_ident_dealloc);
    }
    if (g_query_cls) cx_add_method(g_query_cls, "_cfTypeID", (void *)m_tid_query);
    if (g_auth_cls) cx_add_method(g_auth_cls, "_cfTypeID", (void *)m_tid_auth);
    __atomic_store_n(&done, 1, __ATOMIC_RELEASE);
}
u64 CSIdentityGetTypeID(void) { cx_osservices_onda14_init(); return TID_CSIDENTITY; }
u64 CSIdentityQueryGetTypeID(void) { cx_osservices_onda14_init(); return TID_CSQUERY; }
u64 CSIdentityAuthorityGetTypeID(void) { cx_osservices_onda14_init(); return TID_CSAUTH; }

static void cstr_of(id s, char *buf, size_t cap) {
    buf[0] = 0;
    if (s && CFGetTypeID(s) == CFStringGetTypeID()) CFStringGetCString(s, buf, (long)cap, kCFStringEncodingUTF8);
}
static id ident_alloc(const csi_t *src) {
    id o = cx_alloc_instance(g_ident_cls);
    csi_t *t = calloc(1, sizeof *t);
    if (!o || !t) { free(t); if (o) objc_release(o); return 0; }
    *t = *src;
    CSI(o) = t;
    return o;
}
/* a identidade nova ainda não tem ID POSIX (medido: -1); o nome POSIX kCSIdentityGeneratePosixName fica como está
 * até o commit, que é quando o macOS gera o nome a partir do nome completo */
id CSIdentityCreate(void *alloc, long cls, id fullName, id posixName, u64 flags, id authority) {
    (void)alloc; (void)authority;
    cx_osservices_onda14_init();
    if ((cls != kCSIdentityClassUser && cls != kCSIdentityClassGroup) || !fullName || !posixName || !g_ident_cls) return 0;
    csi_t t;
    memset(&t, 0, sizeof t);
    t.cls = (int)cls;
    t.id = 0xFFFFFFFFu;
    cstr_of(fullName, t.full, sizeof t.full);
    cstr_of(posixName, t.name, sizeof t.name);
    id o = ident_alloc(&t);
    if (!o) return 0;
    ext_t *e = ext_of(o, 1);
    (void)flags;                                           /* kCSIdentityFlagHidden: CSIdentityIsHidden (csidentity.c) diz 0 para todas */
    if (e) { e->created = 1; e->dirty = 1; }
    return o;
}
static void copy_ref(id *dst, id src) { if (src) *dst = CFRetain(src); }
id CSIdentityCreateCopy(void *alloc, id ident) {
    (void)alloc;
    cx_osservices_onda14_init();
    if (!is_ident(ident) || !CSI(ident)) return 0;
    id o = ident_alloc(CSI(ident));
    if (!o) return 0;
    ext_t *s = ext_of(ident, 0);
    if (s) {
        ext_t *e = ext_of(o, 1);
        if (e) {
            copy_ref(&e->email, s->email); copy_ref(&e->imgurl, s->imgurl); copy_ref(&e->imgdata, s->imgdata);
            copy_ref(&e->imgtype, s->imgtype); copy_ref(&e->cert, s->cert); copy_ref(&e->password, s->password);
            if (s->aliases) e->aliases = CFArrayCreateMutableCopy(0, 0, s->aliases);
            if (s->members) e->members = CFArrayCreateMutableCopy(0, 0, s->members);
            e->disabled = s->disabled; e->deleted = s->deleted; e->created = s->created; e->dirty = s->dirty;
        }
    }
    return o;
}
/* "Get": o objeto continua dono */
#define GETTER(name, field) id name(id ident) { ext_t *e = is_ident(ident) ? ext_of(ident, 0) : 0; return e ? e->field : 0; }
GETTER(CSIdentityGetEmailAddress, email)
GETTER(CSIdentityGetImageURL, imgurl)
GETTER(CSIdentityGetImageData, imgdata)
GETTER(CSIdentityGetImageDataType, imgtype)
GETTER(CSIdentityGetCertificate, cert)
id CSIdentityGetAliases(id ident) {
    if (!is_ident(ident)) return 0;
    ext_t *e = ext_of(ident, 1);
    if (!e) return 0;
    if (!e->aliases) e->aliases = CFArrayCreateMutable(0, 0, kCFTypeArrayCallBacks);
    return e->aliases;
}
static ext_t *dirty_ext(id ident) {
    ext_t *e = is_ident(ident) ? ext_of(ident, 1) : 0;
    if (e) e->dirty = 1;
    return e;
}
static void set_ref(id *dst, id v) { id old = *dst; *dst = v ? CFRetain(v) : 0; if (old) CFRelease(old); }
void CSIdentitySetFullName(id ident, id fullName) {
    if (!fullName || !dirty_ext(ident) || !CSI(ident)) return;
    cstr_of(fullName, CSI(ident)->full, sizeof CSI(ident)->full);
}
void CSIdentitySetEmailAddress(id ident, id email) { ext_t *e = dirty_ext(ident); if (e) set_ref(&e->email, email); }
void CSIdentitySetImageURL(id ident, id url) { ext_t *e = dirty_ext(ident); if (e) set_ref(&e->imgurl, url); }
void CSIdentitySetImageData(id ident, id data, id type) {
    ext_t *e = dirty_ext(ident);
    if (!e) return;
    set_ref(&e->imgdata, data);
    set_ref(&e->imgtype, data ? type : 0);
}
static long find_val(id arr, id v) {
    for (long i = 0; arr && i < CFArrayGetCount(arr); i++) if (CFEqual(CFArrayGetValueAtIndex(arr, i), v)) return i;
    return -1;
}
void CSIdentityAddAlias(id ident, id alias) {
    if (!alias) return;
    ext_t *e = dirty_ext(ident);
    if (!e) return;
    if (!e->aliases) e->aliases = CFArrayCreateMutable(0, 0, kCFTypeArrayCallBacks);
    if (find_val(e->aliases, alias) < 0) CFArrayAppendValue(e->aliases, alias);   /* sem repetir (medido) */
}
void CSIdentityRemoveAlias(id ident, id alias) {
    ext_t *e = alias ? dirty_ext(ident) : 0;
    long i = e ? find_val(e->aliases, alias) : -1;
    if (i >= 0) CFArrayRemoveValueAtIndex(e->aliases, i);
}
void CSIdentityAddMember(id group, id member) {
    if (!is_ident(member) || !is_ident(group) || !CSI(group) || CSI(group)->cls != kCSIdentityClassGroup) return;
    ext_t *e = dirty_ext(group);
    if (!e) return;
    if (!e->members) e->members = CFArrayCreateMutable(0, 0, kCFTypeArrayCallBacks);
    if (find_val(e->members, member) < 0) CFArrayAppendValue(e->members, member);
}
void CSIdentityRemoveMember(id group, id member) {
    if (!is_ident(member) || !is_ident(group) || !CSI(group) || CSI(group)->cls != kCSIdentityClassGroup) return;
    ext_t *e = dirty_ext(group);
    long i = e ? find_val(e->members, member) : -1;
    if (i >= 0) CFArrayRemoveValueAtIndex(e->members, i);
}
static int is_user(id ident) { return is_ident(ident) && CSI(ident) && CSI(ident)->cls == kCSIdentityClassUser; }
void CSIdentitySetIsEnabled(id user, u8 enabled) { if (is_user(user)) { ext_t *e = dirty_ext(user); if (e) e->disabled = !enabled; } }
void CSIdentitySetPassword(id user, id password) {
    if (!is_user(user)) return;
    ext_t *e = dirty_ext(user);
    if (!e) return;
    id c = password ? CFStringCreateCopy(0, password) : 0;
    rel(&e->password);
    e->password = c;
}
void CSIdentitySetCertificate(id user, id cert) { if (is_user(user)) { ext_t *e = dirty_ext(user); if (e) set_ref(&e->cert, cert); } }
void CSIdentityDelete(id ident) { ext_t *e = dirty_ext(ident); if (e) e->deleted = 1; }

static id permission_error(void) { return CFErrorCreate(0, (id)kCSIdentityErrorDomain, kCSIdentityPermissionErr, 0); }
/* o mOS não deixa um app criar, mudar nem apagar contas: com mudanças, kCSIdentityPermissionErr */
u8 CSIdentityCommit(id ident, void *authorization, id *error) {
    (void)authorization;
    if (error) *error = 0;
    if (!is_ident(ident)) return 0;
    ext_t *e = ext_of(ident, 0);
    if (!e || !e->dirty) return 1;                         /* nada a gravar */
    if (error) *error = permission_error();
    return 0;
}
typedef struct { long version; void *info; const void *(*retain)(const void *); void (*release)(const void *);
                 void *copyDescription; void (*statusUpdated)(id, long, id, void *); } csi_client_t;
typedef struct { long version; void *info; void *retain, *release, *copyDescription, *equal, *hash, *schedule, *cancel;
                 void (*perform)(void *); } rl_ctx_t;
static void async_done(ext_t *e) {
    if (e->async_src) {
        CFRunLoopRemoveSource(e->async_rl, e->async_src, e->async_mode);
        CFRunLoopSourceInvalidate(e->async_src);
    }
    rel(&e->async_src); rel(&e->async_rl); rel(&e->async_mode);
    if (e->ctx_release && e->ctx_info) e->ctx_release(e->ctx_info);
    e->ctx_info = 0; e->ctx_release = 0; e->status_cb = 0;
    e->committing = 0;
}
static void commit_perform(void *info) {
    id ident = info;
    ext_t *e = ext_of(ident, 0);
    if (!e || !e->committing) return;
    void (*cb)(id, long, id, void *) = e->status_cb;
    void *ci = e->ctx_info;
    void (*crel)(const void *) = e->ctx_release;
    e->ctx_release = 0;                                    /* a liberação vem depois do callback */
    id err = e->dirty ? permission_error() : 0;
    async_done(e);
    if (cb) cb(ident, err ? 0 : kCSIdentityCommitCompleted, err, ci);
    if (err) CFRelease(err);
    if (crel && ci) crel(ci);
    objc_release(ident);
}
u8 CSIdentityCommitAsynchronously(id ident, const csi_client_t *ctx, id runLoop, id mode, void *authorization) {
    (void)authorization;
    if (!is_ident(ident) || !ctx || !ctx->statusUpdated || !runLoop || !mode) return 0;
    ext_t *e = ext_of(ident, 1);
    if (!e || e->committing) return 0;
    rl_ctx_t rc;
    memset(&rc, 0, sizeof rc);
    rc.info = ident;
    rc.perform = commit_perform;
    id src = CFRunLoopSourceCreate(0, 0, &rc);
    if (!src) return 0;
    objc_retain(ident);                                    /* vivo até o statusUpdated */
    e->committing = 1;
    e->status_cb = ctx->statusUpdated;
    e->ctx_info = ctx->retain ? (void *)ctx->retain(ctx->info) : ctx->info;
    e->ctx_release = ctx->release;
    e->async_src = src;
    e->async_rl = CFRetain(runLoop);
    e->async_mode = CFRetain(mode);
    CFRunLoopAddSource(runLoop, src, mode);
    CFRunLoopSourceSignal(src);
    CFRunLoopWakeUp(runLoop);
    return 1;
}
u8 CSIdentityIsCommitting(id ident) { ext_t *e = is_ident(ident) ? ext_of(ident, 0) : 0; return e && e->committing; }
/* tira o cliente: o commit pendente não chama mais o statusUpdated */
void CSIdentityRemoveClient(id ident) {
    ext_t *e = is_ident(ident) ? ext_of(ident, 0) : 0;
    if (!e || !e->committing) return;
    async_done(e);
    objc_release(ident);
}

/* referência persistente: "mOS-csidentity" \0 classe \0 nome POSIX */
static const char PREF_MAGIC[] = "mOS-csidentity";
id CSIdentityCreatePersistentReference(void *alloc, id ident) {
    (void)alloc;
    if (!is_ident(ident) || !CSI(ident)) return 0;
    csi_t *t = CSI(ident);
    u8 b[sizeof PREF_MAGIC + 2 + sizeof t->name];
    size_t n = sizeof PREF_MAGIC;
    memcpy(b, PREF_MAGIC, n);
    b[n++] = (u8)('0' + t->cls);
    b[n++] = 0;
    size_t l = strlen(t->name);
    memcpy(b + n, t->name, l);
    return CFDataCreate(0, b, (long)(n + l));
}
typedef struct { int cls; char name[64]; id uuid; id group; } qf_t;
static int f_name(id o, void *c) { qf_t *q = c; return CSI(o) && CSI(o)->cls == q->cls && !strcmp(CSI(o)->name, q->name); }
static int f_uuid(id o, void *c) { qf_t *q = c; id u = CSIdentityGetUUID(o); return u && CFEqual(u, q->uuid); }
static int f_member(id o, void *c) { qf_t *q = c; return CSIdentityIsMemberOfGroup(o, q->group); }
/* dado que não é uma referência válida: NULL (medido) */
id CSIdentityQueryCreateForPersistentReference(void *alloc, id ref) {
    (void)alloc;
    cx_osservices_onda14_init();
    long n = ref ? CFDataGetLength(ref) : 0;
    const u8 *b = ref ? CFDataGetBytePtr(ref) : 0;
    size_t m = sizeof PREF_MAGIC;
    if (!b || n < (long)m + 3 || memcmp(b, PREF_MAGIC, m) || b[m + 1] || (b[m] != '1' && b[m] != '2')) return 0;
    size_t l = (size_t)n - m - 2;
    qf_t *q = calloc(1, sizeof *q);                        /* fica com a consulta (csidentity.c não solta query_t) */
    if (!q || l >= sizeof q->name) { free(q); return 0; }
    q->cls = b[m] - '0';
    memcpy(q->name, b + m + 2, l);
    return cx_csidentity_query_filter(q->cls, f_name, q);
}
id CSIdentityQueryCreateForUUID(void *alloc, id uuid, id authority) {
    (void)alloc; (void)authority;
    cx_osservices_onda14_init();
    if (!uuid) return 0;
    qf_t *q = calloc(1, sizeof *q);
    if (!q) return 0;
    q->uuid = CFRetain(uuid);
    return cx_csidentity_query_filter(0, f_uuid, q);
}
/* membros de um grupo: os usuários e grupos que pertencem a ele no banco de contas */
id CSIdentityCreateGroupMembershipQuery(void *alloc, id group) {
    (void)alloc;
    cx_osservices_onda14_init();
    if (!is_ident(group) || !CSI(group) || CSI(group)->cls != kCSIdentityClassGroup) return 0;
    qf_t *q = calloc(1, sizeof *q);
    if (!q) return 0;
    q->group = objc_retain(group);
    return cx_csidentity_query_filter(0, f_member, q);
}

/* consulta assíncrona: roda a consulta e entrega o resultado pelo run loop */
typedef struct { long version; void *info; const void *(*retain)(const void *); void (*release)(const void *);
                 void *copyDescription; void (*receiveEvent)(id, long, id, id, void *); } csq_client_t;
typedef struct { id query, results, src, rl, mode; void *info; void (*release)(const void *); void (*cb)(id, long, id, id, void *); } qasync_t;
static void query_perform(void *p) {
    qasync_t *a = p;
    if (!a->query) return;
    id q = a->query;
    a->query = 0;
    if (a->results && CFArrayGetCount(a->results)) a->cb(q, kCSIdentityQueryEventResultsAdded, a->results, 0, a->info);
    a->cb(q, kCSIdentityQueryEventSearchPhaseFinished, 0, 0, a->info);
    CFRunLoopRemoveSource(a->rl, a->src, a->mode);
    CFRunLoopSourceInvalidate(a->src);
    if (a->release && a->info) a->release(a->info);
    rel(&a->results); rel(&a->rl); rel(&a->mode);
    objc_release(q);
    id src = a->src;
    a->src = 0;
    CFRelease(src);                                        /* a fonte invalidada não chama mais perform */
    free(a);
}
u8 CSIdentityQueryExecuteAsynchronously(id query, u64 flags, const csq_client_t *ctx, id runLoop, id mode) {
    cx_osservices_onda14_init();
    if (!query || !g_query_cls || object_getClass(query) != g_query_cls || !ctx || !ctx->receiveEvent || !runLoop || !mode) return 0;
    if (!CSIdentityQueryExecute(query, flags, 0)) return 0;
    qasync_t *a = calloc(1, sizeof *a);
    if (!a) return 0;
    rl_ctx_t rc;
    memset(&rc, 0, sizeof rc);
    rc.info = a;
    rc.perform = query_perform;
    a->src = CFRunLoopSourceCreate(0, 0, &rc);
    if (!a->src) { free(a); return 0; }
    a->query = objc_retain(query);
    a->results = CSIdentityQueryCopyResults(query);
    a->cb = ctx->receiveEvent;
    a->info = ctx->retain ? (void *)ctx->retain(ctx->info) : ctx->info;
    a->release = ctx->release;
    a->rl = CFRetain(runLoop);
    a->mode = CFRetain(mode);
    CFRunLoopAddSource(runLoop, a->src, mode);
    CFRunLoopSourceSignal(a->src);
    CFRunLoopWakeUp(runLoop);
    return 1;
}
