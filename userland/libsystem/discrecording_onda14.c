/*
 * mOS libSystem — DiscRecording.framework: a API C (DR*) e as classes ObjC (DRFSObject, DRFile, DRFolder, DRTrack,
 * DRBurn, DRErase, DRDevice, DRCDTextBlock, DRNotificationCenter, DRMSF, DRMSFFormatter). As classes ObjC SÃO os tipos
 * CF (um DRFolderRef é um DRFolder), como a ponte do DiscRecording do macOS.
 *
 * O mOS não tem gravador de CD/DVD/BD: DRCopyDeviceArray devolve um array vazio, a busca de dispositivo por nome BSD ou
 * caminho do IORegistry devolve NULL, DRBurnCreate/DREraseCreate sem dispositivo devolvem NULL e as operações de
 * dispositivo dão kDRDeviceInvalidErr — o mesmo que o macOS faz num Mac sem gravador (medido no macOS 27).
 *
 * O conteúdo funciona de verdade: arquivos e pastas reais e virtuais, filhos, nomes por sistema de arquivos com as regras
 * do ISO 9660 nível 1 e 2, Joliet, HFS+ e UDF e a resolução de conflito com sufixo _NNN, máscaras de sistema de arquivos,
 * propriedades por sistema de arquivos, links virtuais; trilhas com propriedades, estimativa de tamanho (a do sistema de
 * arquivos usa a tabela de sobrecarga medida no DRFilesystemTrackEstimateOverhead do macOS) e teste de velocidade de
 * produção; trilhas de áudio com a duração do arquivo (AudioFile); CD-Text com a lista de PACKs; DRMSF e o formatador;
 * a central de notificações com observadores e fonte de run loop; refCon com callbacks.
 *
 * Gancho de init: cx_discrecording_init() define as classes (as funções C também chamam, então o uso só por C funciona
 * sem o gancho).
 */
#include "foundation.h"
#include "libc.h"

typedef int OSStatus;
typedef u8 Boolean;
typedef struct { u8 b[80]; } FSRef;
typedef long CFIndex;

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id CFRetain(id o);
void CFRelease(id o);
u8 CFEqual(id a, id b);
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id a, id v);
long CFArrayGetCount(id a);
id CFArrayGetValueAtIndex(id a, long i);
void CFArrayRemoveValueAtIndex(id a, long i);
void CFArraySetValueAtIndex(id a, long i, id v);
id CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
id CFDictionaryCreateMutableCopy(void *alloc, long cap, id d);
id CFDictionaryCreateCopy(void *alloc, id d);
void CFDictionarySetValue(id d, id k, id v);
id CFDictionaryGetValue(id d, id k);
void CFDictionaryRemoveValue(id d, id k);
long CFDictionaryGetCount(id d);
void CFDictionaryGetKeysAndValues(id d, id *k, id *v);
extern const char kCFTypeArrayCallBacks[], kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
long CFStringGetLength(id s);
u16 CFStringGetCharacterAtIndex(id s, CFIndex i);
id CFStringCreateWithCharacters(void *alloc, const u16 *c, CFIndex n);
id CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
id CFStringCreateMutableCopy(void *alloc, CFIndex max, id s);
void CFStringNormalize(id m, long form);
long CFStringCompare(id a, id b, u64 opts);
u8 CFStringGetCString(id s, char *buf, CFIndex n, unsigned enc);
id CFStringCreateWithBytes(void *alloc, const u8 *b, CFIndex n, unsigned enc, u8 bom);
CFIndex CFStringGetBytes(id s, long loc, long len, unsigned enc, u8 lossByte, u8 ext, u8 *buf, CFIndex max, CFIndex *used);
id CFDataCreate(void *alloc, const u8 *b, CFIndex n);
const u8 *CFDataGetBytePtr(id d);
CFIndex CFDataGetLength(id d);
id CFNumberCreate(void *alloc, long type, const void *p);
u8 CFNumberGetValue(id n, long type, void *out);
u8 CFURLGetFileSystemRepresentation(id url, u8 resolve, u8 *buf, long max);
OSStatus FSRefMakePath(const FSRef *ref, u8 *path, u32 max);
OSStatus FSPathMakeRef(const u8 *path, FSRef *ref, Boolean *isDir);
void *CFRunLoopSourceCreate(void *alloc, long order, void *ctx);
void CFRunLoopSourceSignal(void *s);
void *CFRunLoopGetCurrent(void);
void CFRunLoopAddSource(void *rl, void *src, id mode);
void CFRunLoopWakeUp(void *rl);
extern id kCFRunLoopCommonModes;
OSStatus AudioFileOpenURL(id url, i8 perm, u32 hint, void **out);
OSStatus AudioFileGetProperty(void *f, u32 prop, u32 *sz, void *out);
OSStatus AudioFileClose(void *f);
IMP class_getMethodImplementation(cx_class_t *c, SEL s);
typedef struct {
    int32_t st_dev; uint16_t st_mode, st_nlink; uint64_t st_ino; uint32_t st_uid, st_gid; int32_t st_rdev;
    long ts[8];
    int64_t st_size, st_blocks; int32_t st_blksize; uint32_t st_flags, st_gen; int32_t lspare; int64_t qspare[2];
} dr_stat_t;
int stat(const char *p, void *st);
typedef struct { uint64_t d_ino, d_seekoff; uint16_t d_reclen, d_namlen; uint8_t d_type; char d_name[1024]; } dr_dirent_t;
void *opendir(const char *p);
dr_dirent_t *readdir_dr(void *d) __asm__("readdir");
int closedir(void *d);

#define ENC_UTF8 0x08000100u
#define ENC_LATIN1 0x0201u
#define ENC_ASCII 0x0600u
enum { kCFNumberSInt32Type = 3, kCFNumberSInt64Type = 4, kCFNumberFloat32Type = 5, kCFNumberFloat64Type = 6 };

/* ---- erros (DRCoreErrors.h) */
enum {
    kDRInternalErr = (int)0x80020000, kDRDeviceAccessErr = (int)0x80020020, kDRDeviceBusyErr = (int)0x80020021,
    kDRDeviceCommunicationErr = (int)0x80020022, kDRDeviceInvalidErr = (int)0x80020023, kDRDeviceNotReadyErr = (int)0x80020024,
    kDRDeviceNotSupportedErr = (int)0x80020025, kDRMediaBusyErr = (int)0x80020040, kDRMediaNotPresentErr = (int)0x80020041,
    kDRMediaNotWritableErr = (int)0x80020042, kDRMediaNotSupportedErr = (int)0x80020043, kDRMediaNotBlankErr = (int)0x80020044,
    kDRMediaNotErasableErr = (int)0x80020045, kDRMediaInvalidErr = (int)0x80020046, kDRBurnUnderrunErr = (int)0x80020060,
    kDRBurnNotAllowedErr = (int)0x80020061, kDRDataProductionErr = (int)0x80020062, kDRVerificationFailedErr = (int)0x80020063,
    kDRTooManyTracksForDVDErr = (int)0x80020064, kDRBadLayoutErr = (int)0x80020065, kDRUserCanceledErr = (int)0x80020066,
    kDRFunctionNotSupportedErr = (int)0x80020067, kDRSpeedTestAlreadyRunningErr = (int)0x80020068,
    kDRInvalidIndexPointsErr = (int)0x80020069, kDRDoubleLayerL0DataZoneBlocksParamErr = (int)0x8002006A,
    kDRDoubleLayerL0AlreadySpecifiedErr = (int)0x8002006B, kDRAudioFileNotSupportedErr = (int)0x8002006C,
    kDRBurnPowerCalibrationErr = (int)0x8002006D, kDRBurnMediaWriteFailureErr = (int)0x8002006E,
    kDRTrackReusedErr = (int)0x8002006F, kDRFileModifiedDuringBurnErr = (int)0x80020100,
    kDRFileLocationConflictErr = (int)0x80020101, kDRTooManyNameConflictsErr = (int)0x80020102,
    kDRFilesystemsNotSupportedErr = (int)0x80020103, kDRDeviceBurnStrategyNotAvailableErr = (int)0x80020200,
    kDRDeviceCantWriteCDTextErr = (int)0x80020201, kDRDeviceCantWriteIndexPointsErr = (int)0x80020202,
    kDRDeviceCantWriteISRCErr = (int)0x80020203, kDRDeviceCantWriteSCMSErr = (int)0x80020204,
    kDRDevicePreGapLengthNotValidErr = (int)0x80020205,
};
enum { kDRFilesystemMaskISO9660 = 1, kDRFilesystemMaskJoliet = 2, kDRFilesystemMaskUDF = 4, kDRFilesystemMaskHFSPlus = 8,
       kDRFilesystemMaskDefault = (int)0xFFFFFFFF };
enum { kDRLinkTypeHardLink = 1, kDRLinkTypeSymbolicLink = 2, kDRLinkTypeFinderAlias = 3 };
#define FCC(a, b, c, d) ((u32)(a) << 24 | (u32)(b) << 16 | (u32)(c) << 8 | (u32)(d))
enum { kDRFileMessageForkSize = FCC('f', 's', 'i', 'z'), kDRFileMessageRelease = FCC('b', 'y', 'e', ' ') };
enum { kDRTrackMessageProduceData = FCC('p', 'r', 'o', 'd'), kDRTrackMessageEstimateLength = FCC('e', 's', 't', 'i') };
enum { kDRFlagNoMoreData = 1 };
typedef struct { u32 fork, query; u64 size; } DRFileForkSizeInfo;
typedef struct { void *buffer; u32 reqCount, actCount, flags, blockSize; u64 requestedAddress; } DRTrackProductionInfo;
typedef OSStatus (*DRFileProc)(void *ref, id file, u32 msg, void *io);
typedef OSStatus (*DRTrackCallbackProc)(id track, u32 msg, void *io);
typedef const void *(*DRRefConRetainCallback)(const void *r);
typedef void (*DRRefConReleaseCallback)(const void *r);
typedef struct { unsigned long version; DRRefConRetainCallback retain; DRRefConReleaseCallback release; } DRRefConCallbacks;
typedef void (*DRNotificationCallback)(id center, void *observer, id name, id object, id info);

/* ---- chaves que o DiscRecording exporta (discrecording_chaves_sdk.c) */
extern id kDRISO9660, kDRISO9660LevelOne, kDRISO9660LevelTwo, kDRJoliet, kDRHFSPlus, kDRUDF, kDRAllFilesystems;
extern id kDRBlockSizeKey, kDRBlockTypeKey, kDRDataFormKey, kDRTrackModeKey, kDRSessionFormatKey, kDRTrackLengthKey,
    kDRPreGapLengthKey, kDRMaxBurnSpeedKey, kDRVerificationTypeKey, kDRVerificationTypeProduceAgain, kDRVerificationTypeNone;
extern id kDRBurnRequestedSpeedKey, kDRBurnAppendableKey, kDRBurnVerifyDiscKey, kDRBurnCompletionActionKey,
    kDRBurnCompletionActionEject, kDREraseTypeKey, kDREraseTypeQuick, kDRStatusStateKey, kDRStatusStateNone,
    kDRStatusPercentCompleteKey;
extern id kDRCDTextLanguageKey, kDRCDTextCharacterCodeKey, kDRCDTextCFStringEncodingKey, kDRCDTextTitleKey,
    kDRCDTextPerformerKey, kDRCDTextSongwriterKey, kDRCDTextComposerKey, kDRCDTextArrangerKey, kDRCDTextSpecialMessageKey,
    kDRCDTextDiscIdentKey, kDRCDTextGenreKey, kDRCDTextGenreCodeKey, kDRCDTextMCNISRCKey, kDRCDTextTOCKey,
    kDRCDTextTOC2Key, kDRCDTextClosedKey, kDRCDTextSizeKey;
extern id kDRDeviceMediaTypeKey, kDRDeviceMediaClassKey;
extern id DRLinkTypeHardLink, DRLinkTypeSymbolicLink, DRLinkTypeFinderAlias;

/* ---- velocidades (KB/s por 1x; valores do DiscRecording do macOS) */
const float kDRDeviceBurnSpeedCD1x = 176.4f, kDRDeviceBurnSpeedDVD1x = 1385.0f, kDRDeviceBurnSpeedBD1x = 4496.0f,
            kDRDeviceBurnSpeedHDDVD1x = 4568.0f, kDRDeviceBurnSpeedMax = 65535.0f;
const float DRDeviceBurnSpeedCD1x = 176.4f, DRDeviceBurnSpeedDVD1x = 1385.0f, DRDeviceBurnSpeedBD1x = 4496.0f,
            DRDeviceBurnSpeedHDDVD1x = 4568.0f, DRDeviceBurnSpeedMax = 65535.0f;

/* ---- refCon com retain/release de tipo CF */
static const void *rc_retain(const void *r) { return r ? (const void *)CFRetain((id)r) : 0; }
static void rc_release(const void *r) { if (r) CFRelease((id)r); }
const DRRefConCallbacks kDRRefConCFTypeCallbacks = {0, rc_retain, rc_release};

/* ================================================================ classes */
#define DEF(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
DEF(DRFSObject) DEF(DRFile) DEF(DRFolder) DEF(DRTrack) DEF(DRBurn) DEF(DRErase) DEF(DRDevice) DEF(DRCDTextBlock)
DEF(DRNotificationCenter) DEF(DRMSF) DEF(DRMSFFormatter)

enum { K_FILE = 1, K_FOLDER, K_TRACK, K_BURN, K_ERASE, K_DEVICE, K_CDTEXT, K_NC };
enum { FS_L1, FS_L2, FS_JOL, FS_HFS, FS_UDF, NFS };
typedef struct { void *observer; DRNotificationCallback cb; id name, object; id objc_obs; SEL sel; } dr_obs_t;
typedef struct dr {
    int kind;
    void *refcon; const DRRefConCallbacks *rcb;
    /* FS */
    int virt; char *real; id parent; id base; id specific; id props; u32 mask; id children;
    id data; DRFileProc proc; void *procref; id producer; int link; id link_to; id link_fs;
    /* trilha */
    id tprops; DRTrackCallbackProc tcb; id root; char *audio; id tproducer;
    /* gravação/apagamento (só com dispositivo, que o mOS não tem) */
    id device, bprops;
    /* CD-Text */
    id cprops, tracks;
    /* central de notificações */
    dr_obs_t *obs; int nobs, cobs; void *src;
} dr_t;
#define ST(o) (*(dr_t **)((u8 *)(o) + 8))
static id FSKEY[NFS];
static void boot(void);
static dr_t *of(id o, int kind) {
    if (!o) return 0;
    cx_class_t *k = object_getClass(o);
    if (!(cx_is_subclass(k, &DRFSObject_c) || cx_is_subclass(k, &DRTrack_c) || cx_is_subclass(k, &DRBurn_c) ||
          cx_is_subclass(k, &DRErase_c) || cx_is_subclass(k, &DRDevice_c) || cx_is_subclass(k, &DRCDTextBlock_c) ||
          cx_is_subclass(k, &DRNotificationCenter_c))) return 0;
    dr_t *d = ST(o);
    return d && (!kind || d->kind == kind) ? d : 0;
}
static dr_t *fsobj(id o) { dr_t *d = of(o, 0); return d && (d->kind == K_FILE || d->kind == K_FOLDER) ? d : 0; }
static id new_obj(cx_class_t *k, int kind) {
    boot();
    id o = cx_alloc_instance(k);
    dr_t *d = calloc(1, sizeof *d);
    d->kind = kind;
    d->mask = (u32)kDRFilesystemMaskDefault;
    ST(o) = d;
    return o;
}
static id mdict(void) { return CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks); }
static id marr(void) { return CFArrayCreateMutable(0, 0, kCFTypeArrayCallBacks); }
static id num_i(i64 v) { return CFNumberCreate(0, kCFNumberSInt64Type, &v); }
static id num_f(double v) { return CFNumberCreate(0, kCFNumberFloat64Type, &v); }
static i64 get_i(id n, i64 def) { i64 v = def; if (n) CFNumberGetValue(n, kCFNumberSInt64Type, &v); return v; }
static const char *S(id s) { return s && cx_is_str(s) ? cx_cstr(s) : ""; }
static int is(id s, const char *t) { return s && cx_is_str(s) && !strcmp(cx_cstr(s), t); }
static void put(id *slot, id v) { if (v) CFRetain(v); if (*slot) CFRelease(*slot); *slot = v; }
static void setv(id d, id k, id v) { if (v) { CFDictionarySetValue(d, k, v); CFRelease(v); } }

/* ================================================================ refCon (todo DRTypeRef) */
void DRSetRefCon(id ref, void *refcon, const DRRefConCallbacks *cb) {
    dr_t *d = of(ref, 0);
    if (!d) return;
    if (d->rcb && d->rcb->release && d->refcon) d->rcb->release(d->refcon);
    d->rcb = cb;
    d->refcon = cb && cb->retain && refcon ? (void *)cb->retain(refcon) : refcon;
}
void *DRGetRefCon(id ref) { dr_t *d = of(ref, 0); return d ? d->refcon : 0; }

/* versão 9.0.3 final: a mesma NumVersion que o DiscRecording do macOS 27 devolve */
u32 DRGetVersion(void) { return 0x09036005u; }

/* ================================================================ nomes por sistema de arquivos */
static int u16of(id s, u16 *out, int cap) {
    long n = s ? CFStringGetLength(s) : 0;
    if (n > cap) n = cap;
    for (long i = 0; i < n; i++) out[i] = CFStringGetCharacterAtIndex(s, i);
    return (int)n;
}
static id nfd(id s) {
    id m = CFStringCreateMutableCopy(0, 0, s ? s : cx_str(""));
    CFStringNormalize(m, 0);
    return m;
}
/* ponto da extensão (último '.', que não seja o primeiro caractere); -1 sem extensão */
static int ext_dot(const u16 *u, int n) { for (int i = n - 1; i > 0; i--) if (u[i] == '.') return i; return -1; }
static int iso_char(u16 c, int level) {
    if (c >= 'a' && c <= 'z') c = (u16)(c - 32);
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') return c;
    if (level == 2) {
        if (c == ' ') return ' ';
        if (c > 32 && c < 127 && c != '.' && c != '/') return '_';
    }
    return 0;                                                 /* marcas combinantes e outros caracteres caem fora */
}
/* kind: 0 arquivo, 1 pasta, 2 raiz (nome do volume) */
static id sanitize(int fs, id name, int kind) {
    u16 u[512], o[512];
    int n, k = 0;
    if (fs == FS_L1 || fs == FS_L2 || fs == FS_HFS) { id m = nfd(name); n = u16of(m, u, 512); CFRelease(m); }
    else n = u16of(name, u, 512);
    int dot = kind == 0 ? ext_dot(u, n) : -1;
    int bn = dot < 0 ? n : dot;
    if (fs == FS_L1 || fs == FS_L2) {
        int lvl = fs == FS_L1 ? 1 : 2;
        u16 b[512], e[64];
        int nb = 0, ne = 0;
        for (int i = 0; i < bn; i++) { int c = iso_char(u[i], lvl); if (c && !(kind == 2 && c == ' ')) b[nb++] = (u16)c; }
        if (dot >= 0) for (int i = dot + 1; i < n && ne < 60; i++) { int c = iso_char(u[i], lvl); if (c && c != ' ') e[ne++] = (u16)c; }
        if (!nb) b[nb++] = '_';
        int maxb, maxe;
        if (lvl == 1) { maxb = 8; maxe = 3; }
        else if (kind == 0) { maxe = ne > 29 ? 29 : ne; maxb = 30 - (ne ? maxe + 1 : 0); }
        else { maxb = kind == 2 ? 32 : 31; maxe = 0; }
        if (nb > maxb) nb = maxb;
        if (ne > maxe) ne = maxe;
        memcpy(o, b, (size_t)nb * 2); k = nb;
        if (ne) { o[k++] = '.'; memcpy(o + k, e, (size_t)ne * 2); k += ne; }
        return CFStringCreateWithCharacters(0, o, k);
    }
    for (int i = 0; i < n; i++) {
        u16 c = u[i];
        if (c == '/' || (fs == FS_JOL && (c == '*' || c == ':' || c == ';' || c == '?' || c == '\\'))) c = '_';
        o[k++] = c;
    }
    int lim = fs == FS_JOL ? (kind == 2 ? 16 : 64) : 255;
    if (k > lim) {
        if (kind == 0 && dot >= 0 && n - dot < lim) {        /* preserva a extensão */
            int el = n - dot;
            memmove(o + lim - el, o + dot, (size_t)el * 2);
        }
        k = lim;
    }
    return CFStringCreateWithCharacters(0, o, k);
}
static int obj_kind(id o) { dr_t *d = fsobj(o); return !d ? 0 : (d->kind == K_FOLDER ? (d->parent ? 1 : 2) : 0); }
static id base_name(dr_t *d) { return d->base ? d->base : cx_str(""); }
/* nome específico (sem resolver conflito): o que o app definiu ou o nome-base adaptado às regras do sistema */
static id specific(id o, int fs) {
    dr_t *d = fsobj(o);
    id v = d->specific ? CFDictionaryGetValue(d->specific, FSKEY[fs]) : 0;
    if (v) return CFRetain(v);
    return sanitize(fs, base_name(d), obj_kind(o));
}
static int fs_bit(int fs) { return fs <= FS_L2 ? kDRFilesystemMaskISO9660 : fs == FS_JOL ? kDRFilesystemMaskJoliet : fs == FS_HFS ? kDRFilesystemMaskHFSPlus : kDRFilesystemMaskUDF; }
static u32 effective_mask(id o) {
    u32 m = (u32)kDRFilesystemMaskDefault;
    for (dr_t *d = fsobj(o); d; d = d->parent ? fsobj(d->parent) : 0) m &= d->mask;
    return m;
}
/* nome com sufixo _NNN antes da extensão, cortando o nome-base para caber no limite do sistema */
static id with_suffix(int fs, id name, int kind, int num) {
    u16 u[512], o[512];
    int n = u16of(name, u, 500), k;
    int dot = kind == 0 ? ext_dot(u, n) : -1;
    int bn = dot < 0 ? n : dot, el = dot < 0 ? 0 : n - dot;
    char sfx[8];
    snprintf(sfx, sizeof sfx, "_%03d", num);
    int sl = (int)strlen(sfx);
    int lim = fs == FS_L1 ? 8 + (el ? el : 0) : fs == FS_L2 ? (kind == 0 ? 30 : 31) : fs == FS_JOL ? 64 : 255;
    int maxb = (fs == FS_L1 ? 8 : lim - el) - sl;
    if (maxb < 1) maxb = 1;
    if (bn > maxb) bn = maxb;
    memcpy(o, u, (size_t)bn * 2); k = bn;
    for (int i = 0; i < sl; i++) o[k++] = (u16)sfx[i];
    if (el) { memcpy(o + k, u + dot, (size_t)el * 2); k += el; }
    return CFStringCreateWithCharacters(0, o, k);
}
static int name_eq(id a, id b) { return CFStringCompare(a, b, 1) == 0; }   /* kCFCompareCaseInsensitive */
static id mangled(id o, int fs) {
    dr_t *d = fsobj(o);
    dr_t *p = d->parent ? fsobj(d->parent) : 0;
    if (!p || !p->children) return specific(o, fs);
    long n = CFArrayGetCount(p->children);
    id *used = calloc((size_t)n + 1, sizeof *used);
    id mine = 0;
    int nu = 0;
    for (long i = 0; i < n; i++) {
        id c = CFArrayGetValueAtIndex(p->children, i);
        if (!(effective_mask(c) & (u32)fs_bit(fs))) continue;
        id nm = specific(c, fs);
        for (int num = 2, clash = 1; clash && num < 1000;) {
            clash = 0;
            for (int j = 0; j < nu; j++) if (name_eq(used[j], nm)) { clash = 1; break; }
            if (clash) { id s0 = specific(c, fs); CFRelease(nm); nm = with_suffix(fs, s0, obj_kind(c), num++); CFRelease(s0); }
        }
        used[nu++] = nm;
        if (c == o) { mine = CFRetain(nm); break; }
    }
    for (int j = 0; j < nu; j++) CFRelease(used[j]);
    free(used);
    return mine ? mine : specific(o, fs);
}
static int fs_index(id key) {
    for (int i = 0; i < NFS; i++) if (key && CFEqual(key, FSKEY[i])) return i;
    if (key && CFEqual(key, kDRISO9660)) return FS_L2;
    return -1;
}

/* ================================================================ DRFSObject */
Boolean DRFSObjectIsVirtual(id o) { dr_t *d = fsobj(o); return d && d->virt; }
id DRFSObjectCopyRealURL(id o) {
    dr_t *d = fsobj(o);
    if (!d || d->virt || !d->real) return 0;
    id u = MSG(id, (id)cx_class_named("NSURL"), "fileURLWithPath:", cx_str(d->real));
    return u ? CFRetain(u) : 0;
}
void DRFSObjectGetRealFSRef(id o, FSRef *ref) {
    dr_t *d = fsobj(o);
    if (!ref) return;
    memset(ref, 0, sizeof *ref);
    if (d && !d->virt && d->real) FSPathMakeRef((const u8 *)d->real, ref, 0);
}
id DRFSObjectGetParent(id o) { dr_t *d = fsobj(o); return d ? d->parent : 0; }
id DRFSObjectCopyBaseName(id o) { dr_t *d = fsobj(o); return d ? CFRetain(base_name(d)) : 0; }
void DRFSObjectSetBaseName(id o, id name) { dr_t *d = fsobj(o); if (d && name) { id c = MSG0(id, name, "copy"); put(&d->base, c); CFRelease(c); } }
id DRFSObjectCopySpecificName(id o, id fsKey) {
    int fs = fs_index(fsKey);
    if (!fsobj(o) || fs < 0) return 0;
    return specific(o, fs);
}
id DRFSObjectCopySpecificNames(id o) {
    if (!fsobj(o)) return 0;
    id r = mdict();
    for (int i = 0; i < NFS; i++) setv(r, FSKEY[i], specific(o, i));
    return r;
}
void DRFSObjectSetSpecificName(id o, id fsKey, id name) {
    dr_t *d = fsobj(o);
    if (!d || !name) return;
    if (!d->specific) d->specific = mdict();
    if (CFEqual(fsKey, kDRAllFilesystems)) { for (int i = 0; i < NFS; i++) CFDictionarySetValue(d->specific, FSKEY[i], name); return; }
    if (CFEqual(fsKey, kDRISO9660)) { CFDictionarySetValue(d->specific, FSKEY[FS_L1], name); CFDictionarySetValue(d->specific, FSKEY[FS_L2], name); return; }
    if (fs_index(fsKey) >= 0) CFDictionarySetValue(d->specific, fsKey, name);
}
void DRFSObjectSetSpecificNames(id o, id names) {
    if (!fsobj(o) || !names) return;
    long n = CFDictionaryGetCount(names);
    id *k = calloc((size_t)n + 1, sizeof *k), *v = calloc((size_t)n + 1, sizeof *v);
    CFDictionaryGetKeysAndValues(names, k, v);
    for (long i = 0; i < n; i++) DRFSObjectSetSpecificName(o, k[i], v[i]);
    free(k); free(v);
}
id DRFSObjectCopyMangledName(id o, id fsKey) {
    int fs = fs_index(fsKey);
    if (!fsobj(o) || fs < 0) return 0;
    return mangled(o, fs);
}
id DRFSObjectCopyMangledNames(id o) {
    if (!fsobj(o)) return 0;
    id r = mdict();
    u32 m = effective_mask(o);
    for (int i = 0; i < NFS; i++) if (m & (u32)fs_bit(i)) setv(r, FSKEY[i], mangled(o, i));
    return r;
}
static id fs_props(dr_t *d, id fsKey, int create) {
    if (!d->props) { if (!create) return 0; d->props = mdict(); }
    id p = CFDictionaryGetValue(d->props, fsKey);
    if (!p && create) { p = mdict(); CFDictionarySetValue(d->props, fsKey, p); CFRelease(p); }
    return p;
}
id DRFSObjectCopyFilesystemProperty(id o, id fsKey, id key, Boolean coalesce) {
    dr_t *d = fsobj(o);
    if (!d || !fsKey || !key) return 0;
    id p = fs_props(d, fsKey, 0), v = p ? CFDictionaryGetValue(p, key) : 0;
    if (!v && coalesce) {
        int fs = fs_index(fsKey);
        if (fs == FS_L1 || fs == FS_L2) { p = fs_props(d, kDRISO9660, 0); v = p ? CFDictionaryGetValue(p, key) : 0; }
        if (!v) { p = fs_props(d, kDRAllFilesystems, 0); v = p ? CFDictionaryGetValue(p, key) : 0; }
    }
    return v ? CFRetain(v) : 0;
}
static void merge_into(id dst, id src) {
    if (!src) return;
    long n = CFDictionaryGetCount(src);
    id *k = calloc((size_t)n + 1, sizeof *k), *v = calloc((size_t)n + 1, sizeof *v);
    CFDictionaryGetKeysAndValues(src, k, v);
    for (long i = 0; i < n; i++) if (!CFDictionaryGetValue(dst, k[i])) CFDictionarySetValue(dst, k[i], v[i]);
    free(k); free(v);
}
id DRFSObjectCopyFilesystemProperties(id o, id fsKey, Boolean coalesce) {
    dr_t *d = fsobj(o);
    if (!d || !fsKey) return 0;
    id r = mdict();
    merge_into(r, fs_props(d, fsKey, 0));
    if (coalesce) {
        int fs = fs_index(fsKey);
        if (fs == FS_L1 || fs == FS_L2) merge_into(r, fs_props(d, kDRISO9660, 0));
        merge_into(r, fs_props(d, kDRAllFilesystems, 0));
    }
    id c = CFDictionaryCreateCopy(0, r);
    CFRelease(r);
    return c;
}
void DRFSObjectSetFilesystemProperty(id o, id fsKey, id key, id value) {
    dr_t *d = fsobj(o);
    if (!d || !fsKey || !key) return;
    id p = fs_props(d, fsKey, 1);
    if (value) CFDictionarySetValue(p, key, value); else CFDictionaryRemoveValue(p, key);
}
void DRFSObjectSetFilesystemProperties(id o, id fsKey, id props) {
    dr_t *d = fsobj(o);
    if (!d || !fsKey) return;
    if (!d->props) d->props = mdict();
    if (props) { id c = CFDictionaryCreateMutableCopy(0, 0, props); CFDictionarySetValue(d->props, fsKey, c); CFRelease(c); }
    else CFDictionaryRemoveValue(d->props, fsKey);
}
u32 DRFSObjectGetFilesystemMask(id o, u32 *explicitMask, u32 *effectiveMask) {
    dr_t *d = fsobj(o);
    u32 e = d ? effective_mask(o) : 0;
    if (explicitMask) *explicitMask = d ? d->mask : 0;
    if (effectiveMask) *effectiveMask = e;
    return e;
}
void DRFSObjectSetFilesystemMask(id o, u32 m) { dr_t *d = fsobj(o); if (d) d->mask = m; }

/* ================================================================ DRFile / DRFolder */
static void set_real(dr_t *d, const char *path) {
    d->real = strdup(path);
    size_t n = strlen(path);
    while (n > 1 && path[n - 1] == '/') n--;
    size_t s = n;
    while (s > 0 && path[s - 1] != '/') s--;
    char nm[1024];
    snprintf(nm, sizeof nm, "%.*s", (int)(n - s), path + s);
    id b = CFStringCreateWithCString(0, nm, ENC_UTF8);
    put(&d->base, b); CFRelease(b);
}
static int path_kind(const char *p) { dr_stat_t st; if (stat(p, &st)) return 0; return (st.st_mode & 0170000) == 0040000 ? 2 : 1; }
static id file_real(const char *p) {
    if (path_kind(p) != 1) return 0;
    id o = new_obj(&DRFile_c, K_FILE);
    set_real(ST(o), p);
    return o;
}
static id folder_real(const char *p) {
    if (path_kind(p) != 2) return 0;
    id o = new_obj(&DRFolder_c, K_FOLDER);
    set_real(ST(o), p);
    return o;
}
static int url_path(id url, char *out, long n) { return url && CFURLGetFileSystemRepresentation(url, 1, (u8 *)out, n); }
id DRFileCreateReal(const FSRef *ref) { char p[1024]; return ref && FSRefMakePath(ref, (u8 *)p, sizeof p) == 0 ? file_real(p) : 0; }
id DRFileCreateRealWithURL(id url) { char p[1024]; return url_path(url, p, sizeof p) ? file_real(p) : 0; }
static id file_virtual(id name) {
    id o = new_obj(&DRFile_c, K_FILE);
    dr_t *d = ST(o);
    d->virt = 1;
    DRFSObjectSetBaseName(o, name ? name : cx_str(""));
    return o;
}
id DRFileCreateVirtualWithData(id name, void *bytes, u32 len) {
    id o = file_virtual(name);
    ST(o)->data = CFDataCreate(0, bytes, (CFIndex)(bytes ? len : 0));
    return o;
}
id DRFileCreateVirtualWithCallback(id name, DRFileProc proc, void *ref) {
    id o = file_virtual(name);
    ST(o)->proc = proc; ST(o)->procref = ref;
    return o;
}
id DRFileCreateVirtualLink(id original, u32 type, id fsKey) {
    dr_t *s = fsobj(original);
    if (!s || type < kDRLinkTypeHardLink || type > kDRLinkTypeFinderAlias) return 0;
    if (type == kDRLinkTypeHardLink && s->kind != K_FILE) return 0;        /* link físico só para arquivo */
    id o = file_virtual(base_name(s));
    dr_t *d = ST(o);
    d->link = (int)type;
    put(&d->link_to, original);
    put(&d->link_fs, fsKey ? fsKey : kDRAllFilesystems);
    return o;
}
id DRFolderCreateReal(const FSRef *ref) { char p[1024]; return ref && FSRefMakePath(ref, (u8 *)p, sizeof p) == 0 ? folder_real(p) : 0; }
id DRFolderCreateRealWithURL(id url) { char p[1024]; return url_path(url, p, sizeof p) ? folder_real(p) : 0; }
id DRFolderCreateVirtual(id name) {
    id o = new_obj(&DRFolder_c, K_FOLDER);
    ST(o)->virt = 1;
    ST(o)->children = marr();
    DRFSObjectSetBaseName(o, name ? name : cx_str(""));
    return o;
}
void DRFolderAddChild(id parent, id child) {
    dr_t *p = of(parent, K_FOLDER), *c = fsobj(child);
    if (!p || !c || !p->virt || c->parent || child == parent) return;   /* só pasta virtual recebe filho, e o filho não pode ter pai */
    for (id a = parent; a; a = fsobj(a)->parent) if (a == child) return;  /* sem ciclos */
    if (!p->children) p->children = marr();
    CFArrayAppendValue(p->children, child);
    c->parent = parent;                                     /* fraco: o pai guarda o filho */
}
void DRFolderRemoveChild(id parent, id child) {
    dr_t *p = of(parent, K_FOLDER), *c = fsobj(child);
    if (!p || !c || !p->children || c->parent != parent) return;
    for (long i = 0; i < CFArrayGetCount(p->children); i++)
        if (CFArrayGetValueAtIndex(p->children, i) == child) { c->parent = 0; CFArrayRemoveValueAtIndex(p->children, i); break; }
}
/* pasta real: os filhos ficam no disco e a contagem é 0 (como no macOS) até virar virtual */
u32 DRFolderCountChildren(id folder) { dr_t *p = of(folder, K_FOLDER); return p && p->virt && p->children ? (u32)CFArrayGetCount(p->children) : 0; }
id DRFolderCopyChildren(id folder) {
    dr_t *p = of(folder, K_FOLDER);
    if (!p) return 0;
    id r = marr();
    if (p->virt && p->children) for (long i = 0; i < CFArrayGetCount(p->children); i++) CFArrayAppendValue(r, CFArrayGetValueAtIndex(p->children, i));
    return r;
}
void DRFolderConvertRealToVirtual(id folder) {
    dr_t *p = of(folder, K_FOLDER);
    if (!p || p->virt) return;
    p->virt = 1;
    if (!p->children) p->children = marr();
    void *dir = p->real ? opendir(p->real) : 0;
    dr_dirent_t *e;
    while (dir && (e = readdir_dr(dir))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char full[2048];
        snprintf(full, sizeof full, "%s/%s", p->real, e->d_name);
        id c = path_kind(full) == 2 ? folder_real(full) : file_real(full);
        if (c) { DRFolderAddChild(folder, c); CFRelease(c); }
    }
    if (dir) closedir(dir);
}

/* ---- tamanho do conteúdo (para a estimativa da trilha) */
static u64 file_size(id o) {
    dr_t *d = fsobj(o);
    if (!d || d->kind != K_FILE || d->link) return 0;
    if (!d->virt && d->real) { dr_stat_t st; return stat(d->real, &st) ? 0 : (u64)st.st_size; }
    if (d->data) return (u64)CFDataGetLength(d->data);
    if (d->proc) { DRFileForkSizeInfo q = {0, 1, 0}; if (d->proc(d->procref, o, kDRFileMessageForkSize, &q) == 0) return q.size; }
    if (d->producer) return MSG(u64, d->producer, "calculateSizeOfFile:fork:estimating:", o, (u32)0, (BOOL)YES);
    return 0;
}
static u64 disk_blocks(const char *path, u32 bs) {
    int k = path_kind(path);
    if (k == 1) { dr_stat_t st; return stat(path, &st) ? 0 : ((u64)st.st_size + bs - 1) / bs + 1; }
    if (k != 2) return 0;
    u64 n = 0;
    void *dir = opendir(path);
    dr_dirent_t *e;
    while (dir && (e = readdir_dr(dir))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char full[2048];
        snprintf(full, sizeof full, "%s/%s", path, e->d_name);
        n += disk_blocks(full, bs);
    }
    if (dir) closedir(dir);
    return n;
}
/* blocos de dados + um de metadados por arquivo */
static u64 tree_blocks(id o, u32 bs) {
    dr_t *d = fsobj(o);
    if (!d) return 0;
    if (d->kind == K_FILE) return d->link ? 1 : (file_size(o) + bs - 1) / bs + 1;
    if (!d->virt) return d->real ? disk_blocks(d->real, bs) : 0;
    u64 n = 0;
    for (long i = 0; d->children && i < CFArrayGetCount(d->children); i++) n += tree_blocks(CFArrayGetValueAtIndex(d->children, i), bs);
    return n;
}

/* ---- sobrecarga do sistema de arquivos: a curva medida no DRFilesystemTrackEstimateOverhead do macOS (blocos de
 * 2048 bytes), interpolada entre os pontos; cada sistema a mais divide 150 blocos com os outros */
static const double OV_N[] = {0, 1, 100, 300, 1000, 3000, 10000, 30000, 100000, 300000, 1000000, 3000000, 10000000};
static const double OV_ISO[] = {172, 172, 172, 172, 176, 182, 203, 263, 475, 1083, 3211, 9287, 30553};
static const double OV_JOL[] = {177, 177, 177, 178, 185, 203, 256, 408, 943, 2471, 8232, 24336, 80717};
static const double OV_UDF[] = {582, 582, 586, 594, 624, 708, 1002, 1842, 4782, 13182, 42582, 126582, 420582};
static const double OV_HFS[] = {188, 188, 188, 188, 188, 201, 264, 448, 1099, 2950, 9512, 28189, 94383};
static double curve(const double *t, double n) {
    int last = (int)(sizeof OV_N / sizeof OV_N[0]) - 1;
    for (int i = 0; i < last; i++)
        if (n <= OV_N[i + 1]) return t[i] + (t[i + 1] - t[i]) * (n - OV_N[i]) / (OV_N[i + 1] - OV_N[i]);
    return t[last] + (t[last] - t[last - 1]) * (n - OV_N[last]) / (OV_N[last] - OV_N[last - 1]);
}
u64 DRFilesystemTrackEstimateOverhead(u64 numBlocks, u32 blockSize, u32 mask) {
    if (!(mask & 0xF)) mask = 0xF;
    double n = (double)numBlocks * (blockSize ? 2048.0 / blockSize : 1.0);
    double tot = 0;
    int k = 0;
    if (mask & kDRFilesystemMaskJoliet) { tot += curve(OV_JOL, n); k++; }
    else if (mask & kDRFilesystemMaskISO9660) { tot += curve(OV_ISO, n); k++; }
    if (mask & kDRFilesystemMaskUDF) { tot += curve(OV_UDF, n); k++; }
    if (mask & kDRFilesystemMaskHFSPlus) { tot += curve(OV_HFS, n); k++; }
    tot -= 150.0 * (k - 1);
    u64 r = (u64)tot;
    return (double)r < tot ? r + 1 : r;
}

/* ================================================================ DRMSF (um NSNumber com o número de quadros) */
typedef struct { cx_class_t *isa; u32 kind; u32 pad; double d; i64 i; } msf_t;    /* = nsnum_t */
static id msf_new(u32 frames) {
    boot();
    msf_t *m = (msf_t *)cx_alloc_instance(&DRMSF_c);
    m->kind = 0; m->i = frames; m->d = frames;
    return (id)m;
}
static u32 msf_frames(id o) {
    if (!o) return 0;
    if (cx_is_subclass(object_getClass(o), &DRMSF_c)) return (u32)((msf_t *)o)->i;
    return (u32)get_i(o, 0);
}
/* "MM:SS:FF", "MM:SS.FF", "SS:FF" ou só quadros */
static int msf_parse(const char *s, u32 *out) {
    u32 part[3] = {0}, np = 0;
    const char *p = s;
    while (*p == ' ') p++;
    if (!*p) return 0;
    while (*p && np < 3) {
        if (*p < '0' || *p > '9') return 0;
        u32 v = 0;
        while (*p >= '0' && *p <= '9') v = v * 10 + (u32)(*p++ - '0');
        part[np++] = v;
        if (*p == ':' || *p == '.') p++;
        else break;
    }
    while (*p == ' ') p++;
    if (*p) return 0;
    if (np == 1) *out = part[0];
    else if (np == 2) *out = part[0] * 75 + part[1];
    else *out = (part[0] * 60 + part[1]) * 75 + part[2];
    return 1;
}
/* formato: %m minutos, %s segundos, %f quadros, %% (com largura opcional, ex.: %02m) */
static id msf_format(u32 fr, const char *fmt) {
    char out[256];
    size_t k = 0;
    u32 m = fr / (75 * 60), s = (fr / 75) % 60, f = fr % 75;
    for (const char *p = fmt; *p && k < sizeof out - 16; p++) {
        if (*p != '%') { out[k++] = *p; continue; }
        const char *q = p + 1;
        int zero = 0, w = 0;
        if (*q == '0') { zero = 1; q++; }
        while (*q >= '0' && *q <= '9') w = w * 10 + (*q++ - '0');
        u32 v;
        if (*q == 'm') v = m; else if (*q == 's') v = s; else if (*q == 'f') v = f;
        else if (*q == '%') { out[k++] = '%'; p = q; continue; }
        else { out[k++] = '%'; continue; }
        char fmtb[16];
        snprintf(fmtb, sizeof fmtb, zero ? "%%0%du" : "%%%du", w);
        k += (size_t)snprintf(out + k, sizeof out - k, fmtb, v);
        p = q;
    }
    out[k] = 0;
    return cx_str(out);
}

/* ================================================================ DRTrack */
static id track_new(id props, DRTrackCallbackProc cb) {
    id o = new_obj(&DRTrack_c, K_TRACK);
    dr_t *d = ST(o);
    d->tprops = props ? CFDictionaryCreateMutableCopy(0, 0, props) : mdict();
    d->tcb = cb;
    return o;
}
id DRTrackCreate(id props, DRTrackCallbackProc cb) { return track_new(props, cb); }
void DRTrackSetProperties(id t, id props) {
    dr_t *d = of(t, K_TRACK);
    if (!d || !props) return;
    id c = CFDictionaryCreateMutableCopy(0, 0, props);
    put(&d->tprops, c); CFRelease(c);
}
id DRTrackGetProperties(id t) { dr_t *d = of(t, K_TRACK); return d ? d->tprops : 0; }
static u32 track_bs(dr_t *d) { u32 b = (u32)get_i(CFDictionaryGetValue(d->tprops, kDRBlockSizeKey), 2048); return b ? b : 2048; }
u64 DRTrackEstimateLength(id t) {
    dr_t *d = of(t, K_TRACK);
    if (!d) return 0;
    if (d->root) {
        u32 bs = track_bs(d);
        u64 n = tree_blocks(d->root, bs);
        return n + DRFilesystemTrackEstimateOverhead(n, bs, effective_mask(d->root));
    }
    if (d->tcb) { u64 n = 0; if (d->tcb(t, kDRTrackMessageEstimateLength, &n) == 0) return n; }
    if (d->tproducer) return MSG(u64, d->tproducer, "estimateLengthOfTrack:", t);
    return msf_frames(CFDictionaryGetValue(d->tprops, kDRTrackLengthKey));
}
/* lê a fonte dos dados da trilha (arquivos do sistema de arquivos, o arquivo de áudio ou o produtor) */
static u64 read_tree(id o, u8 *buf, u32 cap, u64 want) {
    dr_t *d = fsobj(o);
    u64 got = 0;
    if (!d) return 0;
    if (d->kind == K_FILE) {
        if (!d->virt && d->real) {
            int fd = open(d->real, 0);
            ssize_t r;
            while (fd >= 0 && got < want && (r = read(fd, buf, cap)) > 0) got += (u64)r;
            if (fd >= 0) close(fd);
        } else if (d->data) got = (u64)CFDataGetLength(d->data);
        return got;
    }
    for (long i = 0; d->children && i < CFArrayGetCount(d->children) && got < want; i++) got += read_tree(CFArrayGetValueAtIndex(d->children, i), buf, cap, want - got);
    return got;
}
float DRTrackSpeedTest(id t, u32 ms, u32 bytes) {
    dr_t *d = of(t, K_TRACK);
    if (!d || (!ms && !bytes)) return 0;
    u32 bs = track_bs(d), chunk = bs * 32;
    u8 *buf = malloc(chunk);
    if (!buf) return 0;
    double t0 = cx_now(), lim = ms ? ms / 1000.0 : 1e9;
    u64 total = 0, want = bytes ? bytes : ~0ull;
    if (d->tcb || d->tproducer) {
        DRTrackProductionInfo pi = {buf, chunk, 0, 0, bs, 0};
        while (total < want && cx_now() - t0 < lim) {
            pi.actCount = 0; pi.flags = 0;
            u32 n;
            if (d->tcb) { if (d->tcb(t, kDRTrackMessageProduceData, &pi)) break; n = pi.actCount; }
            else { u32 fl = 0; n = MSG(u32, d->tproducer, "produceDataForTrack:intoBuffer:length:atAddress:blockSize:ioFlags:", t, (char *)buf, chunk, pi.requestedAddress, bs, &fl); pi.flags = fl; }
            if (!n) break;
            total += n;
            pi.requestedAddress += n / bs;
            if (pi.flags & kDRFlagNoMoreData) break;
        }
    } else if (d->root) total = read_tree(d->root, buf, chunk, want);
    else if (d->audio) {
        int fd = open(d->audio, 0);
        ssize_t r;
        while (fd >= 0 && total < want && cx_now() - t0 < lim && (r = read(fd, buf, chunk)) > 0) total += (u64)r;
        if (fd >= 0) close(fd);
    }
    free(buf);
    double dt = cx_now() - t0;
    if (dt < 1e-6) dt = 1e-6;
    return (float)(total / 1024.0 / dt);
}
static void track_std(id p, int audio, u32 frames) {
    setv(p, kDRBlockSizeKey, num_i(audio ? 2352 : 2048));
    setv(p, kDRBlockTypeKey, num_i(audio ? 0 : 8));
    setv(p, kDRDataFormKey, num_i(audio ? 0 : 16));
    setv(p, kDRTrackModeKey, num_i(audio ? 0 : 4));
    setv(p, kDRSessionFormatKey, num_i(0));
    setv(p, kDRMaxBurnSpeedKey, num_f(65535.0));
    setv(p, kDRPreGapLengthKey, msf_new(150));
    setv(p, kDRTrackLengthKey, msf_new(frames));
    CFDictionarySetValue(p, kDRVerificationTypeKey, audio ? kDRVerificationTypeNone : kDRVerificationTypeProduceAgain);
}
id DRFilesystemTrackCreate(id root) {
    if (!of(root, K_FOLDER)) return 0;
    id t = track_new(0, 0);
    dr_t *d = ST(t);
    track_std(d->tprops, 0, 0);
    put(&d->root, root);
    return t;
}
/* áudio: a duração vem do AudioFile; a trilha tem 75 quadros por segundo de 2352 bytes (CD-DA) */
static id audio_track(id url, const char *path) {
    void *af = 0;
    if (AudioFileOpenURL(url, 1, 0, &af) || !af) return 0;
    double dur = 0;
    u32 sz = sizeof dur;
    OSStatus e = AudioFileGetProperty(af, FCC('e', 'd', 'u', 'r'), &sz, &dur);
    AudioFileClose(af);
    if (e || dur <= 0) return 0;
    double fr = dur * 75.0;
    u32 frames = (u32)fr;
    if ((double)frames < fr - 1e-6) frames++;
    id t = track_new(0, 0);
    track_std(ST(t)->tprops, 1, frames);
    ST(t)->audio = strdup(path);
    return t;
}
id DRAudioTrackCreateWithURL(id url) { char p[1024]; return url_path(url, p, sizeof p) ? audio_track(url, p) : 0; }
id DRAudioTrackCreate(const FSRef *ref) {
    char p[1024];
    if (!ref || FSRefMakePath(ref, (u8 *)p, sizeof p)) return 0;
    id u = MSG(id, (id)cx_class_named("NSURL"), "fileURLWithPath:", cx_str(p));
    return audio_track(u, p);
}

/* ================================================================ dispositivos, gravação e apagamento */
/* sem gravador no mOS: nenhum dispositivo existe, então toda referência de dispositivo recebida é inválida */
id DRCopyDeviceArray(void) { boot(); return marr(); }
id DRDeviceCopyDeviceForBSDName(id name) { (void)name; boot(); return 0; }
id DRDeviceCopyDeviceForIORegistryEntryPath(id path) { (void)path; boot(); return 0; }
static int dev_ok(id dv) { dr_t *d = of(dv, K_DEVICE); return d && d->device; }   /* um dispositivo vivo guarda o serviço do IOKit */
Boolean DRDeviceIsValid(id dv) { return dev_ok(dv); }
OSStatus DRDeviceOpenTray(id dv) { return dev_ok(dv) ? kDRDeviceNotSupportedErr : kDRDeviceInvalidErr; }
OSStatus DRDeviceCloseTray(id dv) { return dev_ok(dv) ? kDRDeviceNotSupportedErr : kDRDeviceInvalidErr; }
OSStatus DRDeviceEjectMedia(id dv) { return dev_ok(dv) ? kDRMediaNotPresentErr : kDRDeviceInvalidErr; }
OSStatus DRDeviceAcquireExclusiveAccess(id dv) { return dev_ok(dv) ? kDRDeviceAccessErr : kDRDeviceInvalidErr; }
void DRDeviceReleaseExclusiveAccess(id dv) { (void)dv; }   /* nada a soltar: o acesso exclusivo nunca foi concedido */
void DRDeviceAcquireMediaReservation(id dv) { (void)dv; }  /* a reserva é assíncrona e chega por notificação: sem dispositivo, nenhuma */
void DRDeviceReleaseMediaReservation(id dv) { (void)dv; }
id DRDeviceCopyInfo(id dv) { return dev_ok(dv) ? mdict() : 0; }
id DRDeviceCopyStatus(id dv) { return dev_ok(dv) ? mdict() : 0; }
static float speed_1x(id t) {
    const char *s = S(t);
    if (strstr(s, "HDDVD")) return kDRDeviceBurnSpeedHDDVD1x;
    if (strstr(s, "BD")) return kDRDeviceBurnSpeedBD1x;
    if (strstr(s, "DVD")) return kDRDeviceBurnSpeedDVD1x;
    return kDRDeviceBurnSpeedCD1x;                            /* CD e dispositivo sem mídia: a unidade do CD */
}
float DRDeviceKPSForXFactor(id t, float x) { return x * speed_1x(t); }
float DRDeviceXFactorForKPS(id t, float kps) { return kps / speed_1x(t); }

id DRBurnCreate(id dv) {
    if (!dev_ok(dv)) return 0;
    id b = new_obj(&DRBurn_c, K_BURN);
    put(&ST(b)->device, dv);
    ST(b)->bprops = mdict();
    return b;
}
static int layout_ok(id l, int depth) {
    if (!l) return 0;
    if (of(l, K_TRACK)) return 1;
    if (depth >= 2 || !cx_is_subclass(object_getClass(l), cx_class_named("NSArray"))) return 0;
    long n = CFArrayGetCount(l);
    if (!n) return 0;
    for (long i = 0; i < n; i++) if (!layout_ok(CFArrayGetValueAtIndex(l, i), depth + 1)) return 0;
    return 1;
}
OSStatus DRBurnWriteLayout(id b, id layout) {
    dr_t *d = of(b, K_BURN);
    if (!d) return kDRDeviceInvalidErr;
    if (!layout_ok(layout, 0)) return kDRBadLayoutErr;
    return dev_ok(d->device) ? kDRMediaNotPresentErr : kDRDeviceInvalidErr;
}
void DRBurnAbort(id b) { dr_t *d = of(b, K_BURN); if (d && d->device) put(&d->device, 0); }  /* sem gravação em curso: solta o dispositivo */
static id status_idle(void) {
    id s = mdict();
    CFDictionarySetValue(s, kDRStatusStateKey, kDRStatusStateNone);
    setv(s, kDRStatusPercentCompleteKey, num_f(-1.0));
    return s;
}
id DRBurnCopyStatus(id b) { return of(b, K_BURN) ? status_idle() : 0; }
id DRBurnGetDevice(id b) { dr_t *d = of(b, K_BURN); return d ? d->device : 0; }
void DRBurnSetProperties(id b, id p) { dr_t *d = of(b, K_BURN); if (d && p) { id c = CFDictionaryCreateMutableCopy(0, 0, p); put(&d->bprops, c); CFRelease(c); } }
id DRBurnGetProperties(id b) { dr_t *d = of(b, K_BURN); return d ? d->bprops : 0; }
id DREraseCreate(id dv) {
    if (!dev_ok(dv)) return 0;
    id e = new_obj(&DRErase_c, K_ERASE);
    put(&ST(e)->device, dv);
    ST(e)->bprops = mdict();
    CFDictionarySetValue(ST(e)->bprops, kDREraseTypeKey, kDREraseTypeQuick);
    return e;
}
OSStatus DREraseStart(id e) { dr_t *d = of(e, K_ERASE); if (!d) return kDRDeviceInvalidErr; return dev_ok(d->device) ? kDRMediaNotErasableErr : kDRDeviceInvalidErr; }
id DREraseCopyStatus(id e) { return of(e, K_ERASE) ? status_idle() : 0; }
id DREraseGetDevice(id e) { dr_t *d = of(e, K_ERASE); return d ? d->device : 0; }
void DREraseSetProperties(id e, id p) { dr_t *d = of(e, K_ERASE); if (d && p) { id c = CFDictionaryCreateMutableCopy(0, 0, p); put(&d->bprops, c); CFRelease(c); } }
id DREraseGetProperties(id e) { dr_t *d = of(e, K_ERASE); return d ? d->bprops : 0; }

/* ================================================================ central de notificações */
typedef struct {
    long version; void *info;
    void *retain, *release, *copyDescription, *equal, *hash, *schedule, *cancel;
    void (*perform)(void *info);
} dr_src_ctx;
/* o DiscRecording posta só notificações de dispositivo, gravação e apagamento, e sem gravador nenhuma delas acontece:
 * a fonte do run loop existe (os apps a registram) e o sinal dela não tem fila a esvaziar */
static void nc_perform(void *info) { (void)info; }
static id g_dr_centers;
id DRNotificationCenterCreate(void) {
    id c = new_obj(&DRNotificationCenter_c, K_NC);
    if (!g_dr_centers) g_dr_centers = CFArrayCreateMutable(0, 0, 0);   /* sem retain: a central sai da lista no dealloc */
    CFArrayAppendValue(g_dr_centers, c);
    return c;
}
void *DRNotificationCenterCreateRunLoopSource(id center) {
    dr_t *d = of(center, K_NC);
    if (!d) return 0;
    if (!d->src) {
        dr_src_ctx ctx;
        memset(&ctx, 0, sizeof ctx);
        ctx.info = d;
        ctx.perform = nc_perform;
        d->src = CFRunLoopSourceCreate(0, 0, &ctx);
    }
    return d->src ? (void *)CFRetain((id)d->src) : 0;
}
static void add_obs(id center, dr_obs_t o) {
    dr_t *d = of(center, K_NC);
    if (!d) return;
    if (d->nobs == d->cobs) { d->cobs = d->cobs ? d->cobs * 2 : 8; d->obs = realloc(d->obs, (size_t)d->cobs * sizeof *d->obs); }
    if (o.name) CFRetain(o.name);
    d->obs[d->nobs++] = o;
}
void DRNotificationCenterAddObserver(id center, const void *observer, DRNotificationCallback cb, id name, id object) {
    if (!cb) return;
    dr_obs_t o = {(void *)observer, cb, name, object, 0, 0};
    add_obs(center, o);
}
static void remove_obs(id center, const void *observer, id name, id object) {
    dr_t *d = of(center, K_NC);
    if (!d) return;
    int k = 0;
    for (int i = 0; i < d->nobs; i++) {
        dr_obs_t *o = &d->obs[i];
        const void *who = o->cb ? o->observer : (const void *)o->objc_obs;
        int match = who == observer && (!name || (o->name && CFEqual(o->name, name))) && (!object || o->object == object);
        if (match) { if (o->name) CFRelease(o->name); continue; }
        d->obs[k++] = *o;
    }
    d->nobs = k;
}
void DRNotificationCenterRemoveObserver(id center, const void *observer, id name, id object) { remove_obs(center, observer, name, object); }

/* ================================================================ CD-Text */
static id k_nsenc;                                          /* DRCDTextNSStringEncodingKey: a chave que o macOS põe no bloco */
static u32 nsenc_of(u32 cfenc) { return cfenc == ENC_ASCII ? 1 : 5; }   /* NSASCIIStringEncoding / NSISOLatin1StringEncoding */
static id cdtext_new(id lang, u32 enc) {
    id o = new_obj(&DRCDTextBlock_c, K_CDTEXT);
    dr_t *d = ST(o);
    d->cprops = mdict();
    d->tracks = marr();
    CFDictionarySetValue(d->cprops, kDRCDTextLanguageKey, lang ? lang : cx_str("en"));
    u32 stored = enc == ENC_LATIN1 ? 0x10201u : enc;          /* ISO Latin-1 "modificado" do CD-Text, como o macOS grava */
    setv(d->cprops, kDRCDTextCFStringEncodingKey, num_i(stored));
    setv(d->cprops, kDRCDTextCharacterCodeKey, num_i(enc == ENC_ASCII ? 1 : 0));
    setv(d->cprops, k_nsenc, num_i(nsenc_of(enc)));
    return o;
}
id DRCDTextBlockCreate(id lang, u32 enc) { boot(); return cdtext_new(lang, enc == ENC_ASCII ? ENC_ASCII : ENC_LATIN1); }
id DRCDTextBlockGetProperties(id b) { dr_t *d = of(b, K_CDTEXT); return d ? d->cprops : 0; }
void DRCDTextBlockSetProperties(id b, id p) {
    dr_t *d = of(b, K_CDTEXT);
    if (!d || !p) return;
    id c = CFDictionaryCreateMutableCopy(0, 0, p);
    put(&d->cprops, c); CFRelease(c);
}
id DRCDTextBlockGetTrackDictionaries(id b) { dr_t *d = of(b, K_CDTEXT); return d ? d->tracks : 0; }
void DRCDTextBlockSetTrackDictionaries(id b, id arr) {
    dr_t *d = of(b, K_CDTEXT);
    if (!d || !arr) return;
    id a = marr();
    for (long i = 0; i < CFArrayGetCount(arr); i++) { id m = CFDictionaryCreateMutableCopy(0, 0, CFArrayGetValueAtIndex(arr, i)); CFArrayAppendValue(a, m); CFRelease(m); }
    put(&d->tracks, a); CFRelease(a);
}
id DRCDTextBlockGetValue(id b, CFIndex t, id key) {
    dr_t *d = of(b, K_CDTEXT);
    if (!d || t < 0 || t >= CFArrayGetCount(d->tracks) || !key) return 0;
    return CFDictionaryGetValue(CFArrayGetValueAtIndex(d->tracks, t), key);
}
void DRCDTextBlockSetValue(id b, CFIndex t, id key, id value) {
    dr_t *d = of(b, K_CDTEXT);
    if (!d || t < 0 || t > 99 || !key) return;
    while (CFArrayGetCount(d->tracks) <= t) { id m = mdict(); CFArrayAppendValue(d->tracks, m); CFRelease(m); }
    id m = CFArrayGetValueAtIndex(d->tracks, t);
    if (value) CFDictionarySetValue(m, key, value); else CFDictionaryRemoveValue(m, key);
}
/* os tipos de PACK de texto (Red Book, anexo J) e a chave de cada um */
static id *text_key(u8 type) {
    switch (type) {
    case 0x80: return &kDRCDTextTitleKey;
    case 0x81: return &kDRCDTextPerformerKey;
    case 0x82: return &kDRCDTextSongwriterKey;
    case 0x83: return &kDRCDTextComposerKey;
    case 0x84: return &kDRCDTextArrangerKey;
    case 0x85: return &kDRCDTextSpecialMessageKey;
    case 0x86: return &kDRCDTextDiscIdentKey;
    case 0x8e: return &kDRCDTextMCNISRCKey;
    }
    return 0;
}
static long enc_len(id s, u32 enc) {
    if (!s || !cx_is_str(s)) return 0;
    CFIndex used = 0;
    CFStringGetBytes(s, 0, CFStringGetLength(s), enc, '?', 0, 0, 0, &used);
    return used;
}
/* bytes que não cabem: um bloco tem até 256 PACKs, 3 deles de tamanho, com 12 bytes de texto em cada */
u32 DRCDTextBlockFlatten(id b) {
    dr_t *d = of(b, K_CDTEXT);
    if (!d) return 0;
    u32 enc = (u32)get_i(CFDictionaryGetValue(d->cprops, kDRCDTextCFStringEncodingKey), ENC_LATIN1) & 0xffff;
    long nt = CFArrayGetCount(d->tracks), packs = 0;
    static const u8 types[] = {0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x8e};
    for (unsigned k = 0; k < sizeof types; k++) {
        id key = *text_key(types[k]);
        long bytes = 0, any = 0;
        for (long t = 0; t < nt; t++) {
            id v = CFDictionaryGetValue(CFArrayGetValueAtIndex(d->tracks, t), key);
            if (v) any = 1;
            bytes += enc_len(v, enc) + 1;
        }
        if (any) packs += (bytes + 11) / 12;
    }
    id g = nt ? CFDictionaryGetValue(CFArrayGetValueAtIndex(d->tracks, 0), kDRCDTextGenreKey) : 0;
    id gc = nt ? CFDictionaryGetValue(CFArrayGetValueAtIndex(d->tracks, 0), kDRCDTextGenreCodeKey) : 0;
    if (g || gc) packs += (2 + enc_len(g, enc) + 1 + 11) / 12;
    long cap = 256 - 3;
    return packs > cap ? (u32)((packs - cap) * 12) : 0;
}
/* códigos de idioma do CD-Text (EBU Tech 3264) */
static const struct { u8 code; const char *iso; } LANGS[] = {
    {0x01, "sq"}, {0x02, "br"}, {0x03, "ca"}, {0x04, "hr"}, {0x05, "cy"}, {0x06, "cs"}, {0x07, "da"}, {0x08, "de"},
    {0x09, "en"}, {0x0A, "es"}, {0x0B, "eo"}, {0x0C, "et"}, {0x0D, "eu"}, {0x0E, "fo"}, {0x0F, "fr"}, {0x10, "fy"},
    {0x11, "ga"}, {0x12, "gd"}, {0x13, "gl"}, {0x14, "is"}, {0x15, "it"}, {0x17, "la"}, {0x18, "lv"}, {0x19, "lb"},
    {0x1A, "lt"}, {0x1B, "hu"}, {0x1C, "mt"}, {0x1D, "nl"}, {0x1E, "no"}, {0x1F, "oc"}, {0x20, "pl"}, {0x21, "pt"},
    {0x22, "ro"}, {0x23, "rm"}, {0x24, "sr"}, {0x25, "sk"}, {0x26, "sl"}, {0x27, "fi"}, {0x28, "sv"}, {0x29, "tr"},
    {0x56, "ru"}, {0x65, "ko"}, {0x69, "ja"}, {0x6A, "it"}, {0x75, "zh"}, {0x7F, "es"},
};
static const char *lang_iso(u8 c) { for (unsigned i = 0; i < sizeof LANGS / sizeof LANGS[0]; i++) if (LANGS[i].code == c) return LANGS[i].iso; return "en"; }
id DRCDTextBlockCreateArrayFromPackList(id packs) {
    boot();
    if (!packs) return 0;
    const u8 *p = CFDataGetBytePtr(packs);
    long n = CFDataGetLength(packs);
    if (n % 18 == 4) { p += 4; n -= 4; }                     /* cabeçalho do READ TOC */
    if (n <= 0 || n % 18) return 0;
    long np = n / 18;
    /* tamanho (0x8F): código de caracteres e idioma de cada bloco */
    u8 charcode[8] = {0}, lang[8] = {0}, used[8] = {0};
    for (long i = 0; i < np; i++) {
        const u8 *k = p + i * 18;
        if (k[0] < 0x80 || k[0] > 0x8f) return 0;
        u8 blk = (k[3] >> 4) & 7;
        used[blk] = 1;
        if (k[0] == 0x8f) {
            if (k[1] == 0) charcode[blk] = k[4];
            if (k[1] == 2) memcpy(lang, k + 8, 8);
        }
    }
    id out = marr();
    for (int blk = 0; blk < 8; blk++) {
        if (!used[blk]) continue;
        u32 enc = charcode[blk] == 1 ? ENC_ASCII : ENC_LATIN1;
        id b = cdtext_new(cx_str(lang_iso(lang[blk] ? lang[blk] : 0x09)), enc);
        static const u8 types[] = {0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x8e};
        for (unsigned ti = 0; ti < sizeof types; ti++) {
            u8 *buf = malloc((size_t)np * 12 + 1);
            long len = 0;
            int first = -1;
            for (long i = 0; i < np; i++) {
                const u8 *k = p + i * 18;
                if (k[0] != types[ti] || ((k[3] >> 4) & 7) != blk) continue;
                if (first < 0) first = k[1] & 0x7f;
                memcpy(buf + len, k + 4, 12); len += 12;
            }
            if (first < 0) { free(buf); continue; }
            if (types[ti] == 0x87) {                          /* gênero: código de 2 bytes + texto */
                DRCDTextBlockSetValue(b, 0, kDRCDTextGenreCodeKey, num_i(len >= 2 ? (buf[0] << 8 | buf[1]) : 0));
                long e = 2;
                while (e < len && buf[e]) e++;
                if (e > 2) { id s = CFStringCreateWithBytes(0, buf + 2, e - 2, enc, 0); DRCDTextBlockSetValue(b, 0, kDRCDTextGenreKey, s); CFRelease(s); }
                free(buf);
                continue;
            }
            long s0 = 0;
            int track = first;
            id prev = 0;
            for (long i = 0; i <= len && track <= 99; i++) {
                if (i < len && buf[i]) continue;
                if (i == len && i == s0) break;
                id s;
                if (i - s0 == 1 && buf[s0] == '\t' && prev) s = CFRetain(prev);      /* TAB = o mesmo da faixa anterior */
                else s = CFStringCreateWithBytes(0, buf + s0, i - s0, enc, 0);
                if (s && (i > s0)) DRCDTextBlockSetValue(b, track, *text_key(types[ti]), s);
                if (prev) CFRelease(prev);
                prev = s;
                track++;
                s0 = i + 1;
            }
            if (prev) CFRelease(prev);
            free(buf);
        }
        /* TOC, TOC2, fechado e tamanho: os bytes crus */
        static const u8 raw[] = {0x88, 0x89, 0x8d, 0x8f};
        id *rk[] = {&kDRCDTextTOCKey, &kDRCDTextTOC2Key, &kDRCDTextClosedKey, &kDRCDTextSizeKey};
        for (int r = 0; r < 4; r++) {
            u8 *buf = malloc((size_t)np * 12);
            long len = 0;
            for (long i = 0; i < np; i++) { const u8 *k = p + i * 18; if (k[0] == raw[r] && ((k[3] >> 4) & 7) == blk) { memcpy(buf + len, k + 4, 12); len += 12; } }
            if (len) DRCDTextBlockSetValue(b, 0, *rk[r], CFDataCreate(0, buf, len));
            free(buf);
        }
        CFArrayAppendValue(out, b);
        CFRelease(b);
    }
    if (!CFArrayGetCount(out)) { CFRelease(out); return 0; }
    return out;
}

/* ================================================================ type IDs */
static u64 tid_of(int kind) { return 0x44520000u + (u64)kind; }   /* 'DR' + tipo: IDs fixos do processo */
u64 DRFileGetTypeID(void) { boot(); return tid_of(K_FILE); }
u64 DRFolderGetTypeID(void) { boot(); return tid_of(K_FOLDER); }
u64 DRTrackGetTypeID(void) { boot(); return tid_of(K_TRACK); }
u64 DRBurnGetTypeID(void) { boot(); return tid_of(K_BURN); }
u64 DREraseGetTypeID(void) { boot(); return tid_of(K_ERASE); }
u64 DRDeviceGetTypeID(void) { boot(); return tid_of(K_DEVICE); }
u64 DRCDTextBlockGetTypeID(void) { boot(); return tid_of(K_CDTEXT); }
u64 DRNotificationCenterGetTypeID(void) { boot(); return tid_of(K_NC); }
static u64 m_tid(id s, SEL c) { (void)c; dr_t *d = ST(s); return d ? tid_of(d->kind) : 1; }

/* ================================================================ textos traduzidos */
static const struct { int err; const char *msg; } ERRS[] = {
    {kDRInternalErr, "Ocorreu um erro interno na gravação de discos."},
    {kDRDeviceAccessErr, "Não foi possível acessar a unidade de disco."},
    {kDRDeviceBusyErr, "A unidade de disco está ocupada."},
    {kDRDeviceCommunicationErr, "Falha na comunicação com a unidade de disco."},
    {kDRDeviceInvalidErr, "A unidade de disco não é válida ou foi desconectada."},
    {kDRDeviceNotReadyErr, "A unidade de disco não está disponível agora. Tente de novo mais tarde."},
    {kDRDeviceNotSupportedErr, "Esta unidade de disco não é compatível."},
    {kDRMediaBusyErr, "O disco está ocupado."},
    {kDRMediaNotPresentErr, "Não há disco na unidade."},
    {kDRMediaNotWritableErr, "O disco não é gravável."},
    {kDRMediaNotSupportedErr, "Este tipo de disco não é compatível."},
    {kDRMediaNotBlankErr, "O disco não está vazio."},
    {kDRMediaNotErasableErr, "O disco não pode ser apagado."},
    {kDRMediaInvalidErr, "O disco não é válido."},
    {kDRBurnUnderrunErr, "Os dados não chegaram rápido o bastante para a gravação (buffer underrun)."},
    {kDRBurnNotAllowedErr, "A gravação não é permitida neste disco."},
    {kDRDataProductionErr, "Falha ao produzir os dados a gravar."},
    {kDRVerificationFailedErr, "Os dados gravados não conferem com os originais."},
    {kDRTooManyTracksForDVDErr, "Um DVD aceita uma trilha só."},
    {kDRBadLayoutErr, "O conteúdo a gravar não está organizado corretamente."},
    {kDRUserCanceledErr, "A gravação foi cancelada."},
    {kDRFunctionNotSupportedErr, "A função pedida não é compatível com esta unidade."},
    {kDRSpeedTestAlreadyRunningErr, "Já há um teste de velocidade em andamento nesta trilha."},
    {kDRInvalidIndexPointsErr, "Os pontos de índice da trilha não são válidos."},
    {kDRDoubleLayerL0DataZoneBlocksParamErr, "O tamanho da camada 0 pedido não é válido."},
    {kDRDoubleLayerL0AlreadySpecifiedErr, "O tamanho da camada 0 já foi definido neste disco."},
    {kDRAudioFileNotSupportedErr, "O formato do arquivo de áudio não é compatível."},
    {kDRBurnPowerCalibrationErr, "Falha na calibração de potência do laser."},
    {kDRBurnMediaWriteFailureErr, "Falha ao gravar no disco."},
    {kDRTrackReusedErr, "A mesma trilha foi usada mais de uma vez."},
    {kDRFileModifiedDuringBurnErr, "Um arquivo mudou durante a gravação."},
    {kDRFileLocationConflictErr, "Dois itens ocupam o mesmo lugar no disco."},
    {kDRTooManyNameConflictsErr, "Há nomes em conflito demais numa pasta."},
    {kDRFilesystemsNotSupportedErr, "Os sistemas de arquivos pedidos não são compatíveis."},
    {kDRDeviceBurnStrategyNotAvailableErr, "A estratégia de gravação pedida não está disponível."},
    {kDRDeviceCantWriteCDTextErr, "A unidade não grava CD-Text."},
    {kDRDeviceCantWriteIndexPointsErr, "A unidade não grava pontos de índice."},
    {kDRDeviceCantWriteISRCErr, "A unidade não grava ISRC."},
    {kDRDeviceCantWriteSCMSErr, "A unidade não grava SCMS."},
    {kDRDevicePreGapLengthNotValidErr, "O tamanho do intervalo antes da trilha não é válido."},
};
id DRCopyLocalizedStringForDiscRecordingError(OSStatus e) {
    for (unsigned i = 0; i < sizeof ERRS / sizeof ERRS[0]; i++) if (ERRS[i].err == e) return CFStringCreateWithCString(0, ERRS[i].msg, ENC_UTF8);
    char b[16];
    snprintf(b, sizeof b, "0x%08X", (u32)e);                 /* sem texto: o código em hexadecimal, como no macOS */
    return CFStringCreateWithCString(0, b, ENC_UTF8);
}
/* sense key: o macOS devolve o próprio código em hexadecimal */
id DRCopyLocalizedStringForSenseCode(u8 sense) { char b[8]; snprintf(b, sizeof b, "%02X", sense); return CFStringCreateWithCString(0, b, ENC_UTF8); }
/* ASC/ASCQ (SPC-4, anexo D): os mais comuns em unidades ópticas */
static const struct { u8 asc, ascq; const char *s; } ASCS[] = {
    {0x00, 0x00, "No additional sense information"}, {0x04, 0x00, "Logical unit not ready, cause not reportable"},
    {0x04, 0x01, "Logical unit is in process of becoming ready"}, {0x04, 0x02, "Logical unit not ready, initializing command required"},
    {0x04, 0x07, "Logical unit not ready, operation in progress"}, {0x04, 0x08, "Logical unit not ready, long write in progress"},
    {0x09, 0x00, "Track following error"}, {0x0C, 0x00, "Write error"}, {0x11, 0x00, "Unrecovered read error"},
    {0x15, 0x00, "Random positioning error"}, {0x1A, 0x00, "Parameter list length error"},
    {0x20, 0x00, "Invalid command operation code"}, {0x21, 0x00, "Logical block address out of range"},
    {0x21, 0x02, "Invalid address for write"}, {0x24, 0x00, "Invalid field in CDB"}, {0x26, 0x00, "Invalid field in parameter list"},
    {0x27, 0x00, "Write protected"}, {0x28, 0x00, "Not ready to ready change, medium may have changed"},
    {0x29, 0x00, "Power on, reset, or bus device reset occurred"}, {0x2C, 0x00, "Command sequence error"},
    {0x30, 0x00, "Incompatible medium installed"}, {0x30, 0x01, "Cannot read medium - unknown format"},
    {0x30, 0x02, "Cannot read medium - incompatible format"}, {0x30, 0x05, "Cannot write medium - incompatible format"},
    {0x31, 0x00, "Medium format corrupted"}, {0x3A, 0x00, "Medium not present"}, {0x3A, 0x01, "Medium not present - tray closed"},
    {0x3A, 0x02, "Medium not present - tray open"}, {0x53, 0x02, "Medium removal prevented"},
    {0x57, 0x00, "Unable to recover table-of-contents"}, {0x63, 0x00, "End of user area encountered on this track"},
    {0x64, 0x00, "Illegal mode for this track"}, {0x6F, 0x00, "Copy protection key exchange failure - authentication failure"},
    {0x72, 0x00, "Session fixation error"}, {0x72, 0x03, "Session fixation error - incomplete track in session"},
    {0x73, 0x00, "CD control error"}, {0x73, 0x02, "Power calibration area is full"}, {0x73, 0x03, "Power calibration area error"},
};
id DRCopyLocalizedStringForAdditionalSense(u8 asc, u8 ascq) {
    for (unsigned i = 0; i < sizeof ASCS / sizeof ASCS[0]; i++)
        if (ASCS[i].asc == asc && ASCS[i].ascq == ascq) return CFStringCreateWithCString(0, ASCS[i].s, ENC_UTF8);
    char b[8];
    snprintf(b, sizeof b, "%02X%02X", asc, ascq);
    return CFStringCreateWithCString(0, b, ENC_UTF8);
}
/* nomes de exibição dos valores (tipos de mídia, estados, ações); valor desconhecido = o próprio valor */
static const struct { const char *k, *v; } VALS[] = {
    {"DRDeviceMediaTypeCDROM", "CD-ROM"}, {"DRDeviceMediaTypeCDR", "CD-R"}, {"DRDeviceMediaTypeCDRW", "CD-RW"},
    {"DRDeviceMediaTypeDVDROM", "DVD-ROM"}, {"DRDeviceMediaTypeDVDRAM", "DVD-RAM"}, {"DRDeviceMediaTypeDVDR", "DVD-R"},
    {"DRDeviceMediaTypeDVDRDualLayer", "DVD-R DL"}, {"DRDeviceMediaTypeDVDRW", "DVD-RW"},
    {"DRDeviceMediaTypeDVDRWDualLayer", "DVD-RW DL"}, {"DRDeviceMediaTypeDVDPlusR", "DVD+R"},
    {"DRDeviceMediaTypeDVDPlusRDoubleLayer", "DVD+R DL"}, {"DRDeviceMediaTypeDVDPlusRW", "DVD+RW"},
    {"DRDeviceMediaTypeDVDPlusRWDoubleLayer", "DVD+RW DL"}, {"DRDeviceMediaTypeBDROM", "BD-ROM"},
    {"DRDeviceMediaTypeBDR", "BD-R"}, {"DRDeviceMediaTypeBDRE", "BD-RE"}, {"DRDeviceMediaTypeHDDVDROM", "HD DVD-ROM"},
    {"DRDeviceMediaTypeHDDVDR", "HD DVD-R"}, {"DRDeviceMediaTypeHDDVDRDualLayer", "HD DVD-R DL"},
    {"DRDeviceMediaTypeHDDVDRAM", "HD DVD-RAM"}, {"DRDeviceMediaTypeHDDVDRW", "HD DVD-RW"},
    {"DRDeviceMediaTypeHDDVDRWDualLayer", "HD DVD-RW DL"}, {"DRDeviceMediaTypeUnknown", "Desconhecido"},
    {"DRDeviceMediaClassCD", "CD"}, {"DRDeviceMediaClassDVD", "DVD"}, {"DRDeviceMediaClassBD", "BD"},
    {"DRDeviceMediaClassHDDVD", "HD DVD"}, {"DRDeviceMediaClassUnknown", "Desconhecido"},
    {"DRStatusStateNone", "Nenhum"}, {"DRStatusStatePreparing", "Preparando"}, {"DRStatusStateVerifying", "Verificando"},
    {"DRStatusStateDone", "Concluído"}, {"DRStatusStateFailed", "Falhou"}, {"DRStatusStateSessionOpen", "Abrindo sessão"},
    {"DRStatusStateTrackOpen", "Abrindo trilha"}, {"DRStatusStateTrackWrite", "Gravando trilha"},
    {"DRStatusStateTrackClose", "Fechando trilha"}, {"DRStatusStateSessionClose", "Fechando sessão"},
    {"DRStatusStateFinishing", "Finalizando"}, {"DRStatusStateErasing", "Apagando"},
    {"DRBurnCompletionActionEject", "Ejetar"}, {"DRBurnCompletionActionMount", "Montar"},
    {"DRBurnFailureActionEject", "Ejetar"}, {"DRBurnFailureActionNone", "Nenhuma"},
    {"DREraseTypeQuick", "Rápido"}, {"DREraseTypeComplete", "Completo"},
    {"DRDevicePhysicalInterconnectATAPI", "ATAPI"}, {"DRDevicePhysicalInterconnectFibreChannel", "Fibre Channel"},
    {"DRDevicePhysicalInterconnectFireWire", "FireWire"}, {"DRDevicePhysicalInterconnectSCSI", "SCSI"},
    {"DRDevicePhysicalInterconnectUSB", "USB"}, {"DRDevicePhysicalInterconnectLocationInternal", "Interna"},
    {"DRDevicePhysicalInterconnectLocationExternal", "Externa"}, {"DRDevicePhysicalInterconnectLocationUnknown", "Desconhecida"},
    {"DRISO9660", "ISO 9660"}, {"DRISO9660LevelOne", "ISO 9660 nível 1"}, {"DRISO9660LevelTwo", "ISO 9660 nível 2"},
    {"DRJoliet", "Joliet"}, {"DRHFSPlus", "HFS+"}, {"DRUDF", "UDF"},
};
id DRCopyLocalizedStringForValue(id value) {
    if (!value) return 0;
    const char *s = S(value);
    for (unsigned i = 0; i < sizeof VALS / sizeof VALS[0]; i++) if (!strcmp(VALS[i].k, s)) return CFStringCreateWithCString(0, VALS[i].v, ENC_UTF8);
    return CFRetain(value);
}

/* ================================================================ métodos ObjC */
#define SELF_UNUSED (void)c
static IMP ns_dealloc;
static void m_dealloc(id s, SEL c) {
    dr_t *d = ST(s);
    if (d) {
        if (d->rcb && d->rcb->release && d->refcon) d->rcb->release(d->refcon);
        if (d->proc) d->proc(d->procref, s, kDRFileMessageRelease, 0);
        if (d->children) {
            for (long i = 0; i < CFArrayGetCount(d->children); i++) { dr_t *k = fsobj(CFArrayGetValueAtIndex(d->children, i)); if (k) k->parent = 0; }
            CFRelease(d->children);
        }
        if (d->kind == K_NC && g_dr_centers)
            for (long i = 0; i < CFArrayGetCount(g_dr_centers); i++) if (CFArrayGetValueAtIndex(g_dr_centers, i) == s) { CFArrayRemoveValueAtIndex(g_dr_centers, i); break; }
        id *ids[] = {&d->base, &d->specific, &d->props, &d->data, &d->producer, &d->link_to, &d->link_fs, &d->tprops,
                     &d->root, &d->tproducer, &d->device, &d->bprops, &d->cprops, &d->tracks};
        for (unsigned i = 0; i < sizeof ids / sizeof ids[0]; i++) put(ids[i], 0);
        for (int i = 0; i < d->nobs; i++) if (d->obs[i].name) CFRelease(d->obs[i].name);
        free(d->obs); free(d->real); free(d->audio);
        free(d);
        ST(s) = 0;
    }
    if (ns_dealloc) ((void (*)(id, SEL))ns_dealloc)(s, c);
}
static id ar(id o) { return o ? objc_autorelease(o) : 0; }
/* -init de um objeto criado por +alloc: troca o estado vazio pelo do objeto C pronto */
static id adopt(id self, id made) {
    if (!made) { objc_release(self); return 0; }
    dr_t *d = ST(self);
    ST(self) = ST(made);
    ST(made) = d;                                             /* o objeto temporário leva o estado vazio e morre */
    if (ST(self)->kind == K_NC && g_dr_centers)
        for (long i = 0; i < CFArrayGetCount(g_dr_centers); i++) if (CFArrayGetValueAtIndex(g_dr_centers, i) == made) CFArraySetValueAtIndex(g_dr_centers, i, self);
    objc_release(made);
    return self;
}
static id vstr(id v) { return v ? ar(v) : 0; }
/* DRFSObject */
static BOOL fo_isVirtual(id s, SEL c) { SELF_UNUSED; return DRFSObjectIsVirtual(s); }
static id fo_sourcePath(id s, SEL c) { SELF_UNUSED; dr_t *d = fsobj(s); return d && !d->virt && d->real ? cx_str(d->real) : 0; }
static id fo_parent(id s, SEL c) { SELF_UNUSED; return DRFSObjectGetParent(s); }
static id fo_baseName(id s, SEL c) { SELF_UNUSED; return vstr(DRFSObjectCopyBaseName(s)); }
static void fo_setBaseName(id s, SEL c, id n) { SELF_UNUSED; DRFSObjectSetBaseName(s, n); }
static id fo_specific(id s, SEL c, id fs) { SELF_UNUSED; return vstr(DRFSObjectCopySpecificName(s, fs)); }
static id fo_specifics(id s, SEL c) { SELF_UNUSED; return vstr(DRFSObjectCopySpecificNames(s)); }
static void fo_setSpecific(id s, SEL c, id n, id fs) { SELF_UNUSED; DRFSObjectSetSpecificName(s, fs, n); }
static void fo_setSpecifics(id s, SEL c, id d) { SELF_UNUSED; DRFSObjectSetSpecificNames(s, d); }
static id fo_mangled(id s, SEL c, id fs) { SELF_UNUSED; return vstr(DRFSObjectCopyMangledName(s, fs)); }
static id fo_mangleds(id s, SEL c) { SELF_UNUSED; return vstr(DRFSObjectCopyMangledNames(s)); }
static id fo_prop(id s, SEL c, id k, id fs, BOOL m) { SELF_UNUSED; return vstr(DRFSObjectCopyFilesystemProperty(s, fs, k, (u8)m)); }
static id fo_props(id s, SEL c, id fs, BOOL m) { SELF_UNUSED; return vstr(DRFSObjectCopyFilesystemProperties(s, fs, (u8)m)); }
static void fo_setProp(id s, SEL c, id v, id k, id fs) { SELF_UNUSED; DRFSObjectSetFilesystemProperty(s, fs, k, v); }
static void fo_setProps(id s, SEL c, id p, id fs) { SELF_UNUSED; DRFSObjectSetFilesystemProperties(s, fs, p); }
static u32 fo_explicit(id s, SEL c) { SELF_UNUSED; u32 e = 0; DRFSObjectGetFilesystemMask(s, &e, 0); return e; }
static void fo_setExplicit(id s, SEL c, u32 m) { SELF_UNUSED; DRFSObjectSetFilesystemMask(s, m); }
static u32 fo_effective(id s, SEL c) { SELF_UNUSED; return effective_mask(s); }
/* DRFile */
static id path_url(id path) { return path ? MSG(id, (id)cx_class_named("NSURL"), "fileURLWithPath:", path) : 0; }
static id fi_withPath(id k, SEL c, id p) { (void)k; SELF_UNUSED; return ar(DRFileCreateRealWithURL(path_url(p))); }
static id fi_initPath(id s, SEL c, id p) { SELF_UNUSED; return adopt(s, DRFileCreateRealWithURL(path_url(p))); }
static id data_file(id name, id data) {
    id o = file_virtual(name);
    ST(o)->data = data ? MSG0(id, data, "copy") : CFDataCreate(0, 0, 0);
    return o;
}
static id prod_file(id name, id prod) { id o = file_virtual(name); put(&ST(o)->producer, prod); return o; }
static id fi_vData(id k, SEL c, id n, id d) { (void)k; SELF_UNUSED; return ar(data_file(n, d)); }
static id fi_vProd(id k, SEL c, id n, id p) { (void)k; SELF_UNUSED; return ar(prod_file(n, p)); }
static id fi_initData(id s, SEL c, id n, id d) { SELF_UNUSED; return adopt(s, data_file(n, d)); }
static id fi_initProd(id s, SEL c, id n, id p) { SELF_UNUSED; return adopt(s, prod_file(n, p)); }
static u32 link_of(id t) { return is(t, "DRLinkTypeHardLink") ? 1 : is(t, "DRLinkTypeSymbolicLink") ? 2 : is(t, "DRLinkTypeFinderAlias") ? 3 : 0; }
static id fi_hard(id k, SEL c, id o, id fs) { (void)k; SELF_UNUSED; return ar(DRFileCreateVirtualLink(o, kDRLinkTypeHardLink, fs)); }
static id fi_sym(id k, SEL c, id o, id fs) { (void)k; SELF_UNUSED; return ar(DRFileCreateVirtualLink(o, kDRLinkTypeSymbolicLink, fs)); }
static id fi_alias(id k, SEL c, id o, id fs) { (void)k; SELF_UNUSED; return ar(DRFileCreateVirtualLink(o, kDRLinkTypeFinderAlias, fs)); }
static id fi_initLink(id s, SEL c, id t, id o, id fs) { SELF_UNUSED; return adopt(s, DRFileCreateVirtualLink(o, link_of(t), fs)); }
/* DRFolder */
static id fd_withPath(id k, SEL c, id p) { (void)k; SELF_UNUSED; return ar(DRFolderCreateRealWithURL(path_url(p))); }
static id fd_initPath(id s, SEL c, id p) { SELF_UNUSED; return adopt(s, DRFolderCreateRealWithURL(path_url(p))); }
static id fd_virtual(id k, SEL c, id n) { (void)k; SELF_UNUSED; return ar(DRFolderCreateVirtual(n)); }
static id fd_initName(id s, SEL c, id n) { SELF_UNUSED; return adopt(s, DRFolderCreateVirtual(n)); }
static void fd_makeVirtual(id s, SEL c) { SELF_UNUSED; DRFolderConvertRealToVirtual(s); }
static void fd_add(id s, SEL c, id ch) { SELF_UNUSED; DRFolderAddChild(s, ch); }
static void fd_remove(id s, SEL c, id ch) { SELF_UNUSED; DRFolderRemoveChild(s, ch); }
static u64 fd_count(id s, SEL c) { SELF_UNUSED; return DRFolderCountChildren(s); }
static id fd_children(id s, SEL c) { SELF_UNUSED; return vstr(DRFolderCopyChildren(s)); }
/* DRTrack */
static id tr_initProd(id s, SEL c, id p) { SELF_UNUSED; id t = track_new(0, 0); put(&ST(t)->tproducer, p); return adopt(s, t); }
static id tr_props(id s, SEL c) { SELF_UNUSED; return DRTrackGetProperties(s); }
static void tr_setProps(id s, SEL c, id p) { SELF_UNUSED; DRTrackSetProperties(s, p); }
static float tr_speedInterval(id s, SEL c, double secs) { SELF_UNUSED; return DRTrackSpeedTest(s, (u32)(secs * 1000.0), 0); }
static float tr_speedLength(id s, SEL c, u32 len) { SELF_UNUSED; return DRTrackSpeedTest(s, 0, len); }
static u64 tr_estimate(id s, SEL c) { SELF_UNUSED; return DRTrackEstimateLength(s); }
static id tr_length(id s, SEL c) { SELF_UNUSED; dr_t *d = of(s, K_TRACK); id v = d ? CFDictionaryGetValue(d->tprops, kDRTrackLengthKey) : 0; return v ? v : ar(msf_new(0)); }
static id tr_preGap(id s, SEL c) { SELF_UNUSED; dr_t *d = of(s, K_TRACK); id v = d ? CFDictionaryGetValue(d->tprops, kDRPreGapLengthKey) : 0; return v ? v : ar(msf_new(150)); }
static void tr_setPreGap(id s, SEL c, id m) { SELF_UNUSED; dr_t *d = of(s, K_TRACK); if (d && m) CFDictionarySetValue(d->tprops, kDRPreGapLengthKey, m); }
static id tr_audioLen(id k, SEL c, id len, id prod) {
    (void)k; SELF_UNUSED;
    id t = track_new(0, 0);
    track_std(ST(t)->tprops, 1, msf_frames(len));
    put(&ST(t)->tproducer, prod);
    return ar(t);
}
static id tr_audioFile(id k, SEL c, id path) { (void)k; SELF_UNUSED; return ar(DRAudioTrackCreateWithURL(path_url(path))); }
static id tr_root(id k, SEL c, id root) { (void)k; SELF_UNUSED; return ar(DRFilesystemTrackCreate(root)); }
/* DRBurn: sem dispositivo, +burnForDevice: e -initWithDevice: dão nil (DRBurnCreate devolve NULL) */
static id bu_for(id k, SEL c, id dv) { (void)k; SELF_UNUSED; return ar(DRBurnCreate(dv)); }
static id bu_init(id s, SEL c, id dv) { SELF_UNUSED; return adopt(s, DRBurnCreate(dv)); }
static void bu_write(id s, SEL c, id l) { SELF_UNUSED; DRBurnWriteLayout(s, l); }
static id bu_status(id s, SEL c) { SELF_UNUSED; return vstr(DRBurnCopyStatus(s)); }
static void bu_abort(id s, SEL c) { SELF_UNUSED; DRBurnAbort(s); }
static id bu_props(id s, SEL c) { SELF_UNUSED; return DRBurnGetProperties(s); }
static void bu_setProps(id s, SEL c, id p) { SELF_UNUSED; DRBurnSetProperties(s, p); }
static id bu_device(id s, SEL c) { SELF_UNUSED; return DRBurnGetDevice(s); }
static id bprop(id s, id k) { dr_t *d = of(s, K_BURN); return d && d->bprops ? CFDictionaryGetValue(d->bprops, k) : 0; }
static void bset(id s, id k, id v) { dr_t *d = of(s, K_BURN); if (d && d->bprops && v) CFDictionarySetValue(d->bprops, k, v); }
static float bu_speed(id s, SEL c) { SELF_UNUSED; id v = bprop(s, kDRBurnRequestedSpeedKey); double f = 65535.0; if (v) CFNumberGetValue(v, kCFNumberFloat64Type, &f); return (float)f; }
static void bu_setSpeed(id s, SEL c, float f) { SELF_UNUSED; id v = num_f(f); bset(s, kDRBurnRequestedSpeedKey, v); CFRelease(v); }
static BOOL bflag(id s, id k, BOOL def) { id v = bprop(s, k); return v ? MSG0(BOOL, v, "boolValue") : def; }
static void bsetflag(id s, id k, BOOL b) { extern void *kCFBooleanTrue, *kCFBooleanFalse; bset(s, k, (id)(b ? kCFBooleanTrue : kCFBooleanFalse)); }
static BOOL bu_appendable(id s, SEL c) { SELF_UNUSED; return bflag(s, kDRBurnAppendableKey, NO); }
static void bu_setAppendable(id s, SEL c, BOOL b) { SELF_UNUSED; bsetflag(s, kDRBurnAppendableKey, b); }
static BOOL bu_verify(id s, SEL c) { SELF_UNUSED; return bflag(s, kDRBurnVerifyDiscKey, YES); }
static void bu_setVerify(id s, SEL c, BOOL b) { SELF_UNUSED; bsetflag(s, kDRBurnVerifyDiscKey, b); }
static id bu_completion(id s, SEL c) { SELF_UNUSED; id v = bprop(s, kDRBurnCompletionActionKey); return v ? v : kDRBurnCompletionActionEject; }
static void bu_setCompletion(id s, SEL c, id a) { SELF_UNUSED; bset(s, kDRBurnCompletionActionKey, a); }
/* imagem de disco (.iso, .cdr, .img, .dmg): uma trilha de dados de 2048 bytes por bloco que lê o arquivo */
static OSStatus image_cb(id t, u32 msg, void *io) {
    dr_t *d = of(t, K_TRACK);
    if (!d || !d->audio) return kDRDataProductionErr;
    if (msg == kDRTrackMessageEstimateLength) { dr_stat_t st; if (stat(d->audio, &st)) return kDRDataProductionErr; *(u64 *)io = ((u64)st.st_size + 2047) / 2048; return 0; }
    if (msg != kDRTrackMessageProduceData) return 0;
    DRTrackProductionInfo *pi = io;
    int fd = open(d->audio, 0);
    if (fd < 0) return kDRDataProductionErr;
    off_t at = (off_t)(pi->requestedAddress * pi->blockSize);
    ssize_t r = lseek(fd, at, 0) == at ? read(fd, pi->buffer, pi->reqCount) : -1;
    close(fd);
    if (r < 0) return kDRDataProductionErr;
    if ((u32)r < pi->reqCount) { memset((u8 *)pi->buffer + r, 0, pi->reqCount - (u32)r); pi->flags |= kDRFlagNoMoreData; }
    pi->actCount = pi->reqCount;
    return 0;
}
static id bu_layoutImage(id k, SEL c, id path) {
    (void)k; SELF_UNUSED;
    const char *p = S(path);
    size_t n = strlen(p);
    if (path_kind(p) != 1 || n < 4) return 0;
    const char *e = p + n - 4;
    if (strcasecmp(e, ".iso") && strcasecmp(e, ".cdr") && strcasecmp(e, ".img") && strcasecmp(e, ".dmg")) return 0;
    id t = track_new(0, image_cb);
    dr_t *d = ST(t);
    d->audio = strdup(p);
    u64 blocks = 0;
    image_cb(t, kDRTrackMessageEstimateLength, &blocks);
    track_std(d->tprops, 0, (u32)blocks);
    return ar(t);
}
/* DRErase */
static id er_for(id k, SEL c, id dv) { (void)k; SELF_UNUSED; return ar(DREraseCreate(dv)); }
static id er_init(id s, SEL c, id dv) { SELF_UNUSED; return adopt(s, DREraseCreate(dv)); }
static void er_start(id s, SEL c) { SELF_UNUSED; DREraseStart(s); }
static id er_status(id s, SEL c) { SELF_UNUSED; return vstr(DREraseCopyStatus(s)); }
static id er_props(id s, SEL c) { SELF_UNUSED; return DREraseGetProperties(s); }
static void er_setProps(id s, SEL c, id p) { SELF_UNUSED; DREraseSetProperties(s, p); }
static id er_device(id s, SEL c) { SELF_UNUSED; return DREraseGetDevice(s); }
static id er_type(id s, SEL c) { SELF_UNUSED; dr_t *d = of(s, K_ERASE); id v = d ? CFDictionaryGetValue(d->bprops, kDREraseTypeKey) : 0; return v ? v : kDREraseTypeQuick; }
static void er_setType(id s, SEL c, id t) { SELF_UNUSED; dr_t *d = of(s, K_ERASE); if (d && t) CFDictionarySetValue(d->bprops, kDREraseTypeKey, t); }
/* DRDevice: a lista é vazia; um objeto DRDevice criado por +alloc não tem serviço por baixo e é inválido */
static id dv_devices(id k, SEL c) { (void)k; SELF_UNUSED; return ar(DRCopyDeviceArray()); }
static id dv_bsd(id k, SEL c, id n) { (void)k; SELF_UNUSED; return ar(DRDeviceCopyDeviceForBSDName(n)); }
static id dv_ioreg(id k, SEL c, id p) { (void)k; SELF_UNUSED; return ar(DRDeviceCopyDeviceForIORegistryEntryPath(p)); }
static BOOL dv_valid(id s, SEL c) { SELF_UNUSED; return DRDeviceIsValid(s); }
static id dv_info(id s, SEL c) { SELF_UNUSED; return vstr(DRDeviceCopyInfo(s)); }
static id dv_status(id s, SEL c) { SELF_UNUSED; return vstr(DRDeviceCopyStatus(s)); }
static BOOL dv_open(id s, SEL c) { SELF_UNUSED; return DRDeviceOpenTray(s) == 0; }
static BOOL dv_close(id s, SEL c) { SELF_UNUSED; return DRDeviceCloseTray(s) == 0; }
static BOOL dv_eject(id s, SEL c) { SELF_UNUSED; return DRDeviceEjectMedia(s) == 0; }
static BOOL dv_acquire(id s, SEL c) { SELF_UNUSED; return DRDeviceAcquireExclusiveAccess(s) == 0; }
static void dv_release(id s, SEL c) { SELF_UNUSED; DRDeviceReleaseExclusiveAccess(s); }
static void dv_reserve(id s, SEL c) { SELF_UNUSED; DRDeviceAcquireMediaReservation(s); }
static void dv_unreserve(id s, SEL c) { SELF_UNUSED; DRDeviceReleaseMediaReservation(s); }
static BOOL dv_equal(id s, SEL c, id o) { SELF_UNUSED; return s == o; }
static BOOL dv_no(id s, SEL c) { SELF_UNUSED; return DRDeviceIsValid(s) && 0; }        /* sem dispositivo, nenhuma capacidade nem mídia */
static id dv_nil(id s, SEL c) { SELF_UNUSED; return DRDeviceIsValid(s) ? cx_str("") : 0; }
static id dv_msf0(id s, SEL c) { SELF_UNUSED; return ar(msf_new(0)); }
static id dv_mediaType(id s, SEL c) { SELF_UNUSED; extern id kDRDeviceMediaTypeUnknown; return kDRDeviceMediaTypeUnknown; }
/* DRCDTextBlock */
static id ct_fromPacks(id k, SEL c, id d) { (void)k; SELF_UNUSED; return vstr(DRCDTextBlockCreateArrayFromPackList(d)); }
static u32 cf_of_ns(u64 e) { return e == 1 ? ENC_ASCII : ENC_LATIN1; }
static id ct_with(id k, SEL c, id l, u64 e) { (void)k; SELF_UNUSED; return ar(DRCDTextBlockCreate(l, cf_of_ns(e))); }
static id ct_init(id s, SEL c, id l, u64 e) { SELF_UNUSED; return adopt(s, DRCDTextBlockCreate(l, cf_of_ns(e))); }
static id ct_props(id s, SEL c) { SELF_UNUSED; return DRCDTextBlockGetProperties(s); }
static void ct_setProps(id s, SEL c, id p) { SELF_UNUSED; DRCDTextBlockSetProperties(s, p); }
static id ct_tracks(id s, SEL c) { SELF_UNUSED; return DRCDTextBlockGetTrackDictionaries(s); }
static void ct_setTracks(id s, SEL c, id a) { SELF_UNUSED; DRCDTextBlockSetTrackDictionaries(s, a); }
static id ct_get(id s, SEL c, id k, u64 t) { SELF_UNUSED; return DRCDTextBlockGetValue(s, (CFIndex)t, k); }
static void ct_set(id s, SEL c, id v, id k, u64 t) { SELF_UNUSED; DRCDTextBlockSetValue(s, (CFIndex)t, k, v); }
static u64 ct_flatten(id s, SEL c) { SELF_UNUSED; return DRCDTextBlockFlatten(s); }
static id ct_lang(id s, SEL c) { SELF_UNUSED; dr_t *d = of(s, K_CDTEXT); return d ? CFDictionaryGetValue(d->cprops, kDRCDTextLanguageKey) : 0; }
static u64 ct_enc(id s, SEL c) { SELF_UNUSED; dr_t *d = of(s, K_CDTEXT); return d ? (u64)get_i(CFDictionaryGetValue(d->cprops, k_nsenc), 5) : 0; }
/* DRNotificationCenter: uma por thread que pede, ligada ao run loop corrente */
static id g_rl_center;
static id nc_current(id k, SEL c) {
    (void)k; SELF_UNUSED;
    if (!g_rl_center) {
        g_rl_center = DRNotificationCenterCreate();
        void *src = DRNotificationCenterCreateRunLoopSource(g_rl_center);
        if (src) { CFRunLoopAddSource(CFRunLoopGetCurrent(), src, kCFRunLoopCommonModes); CFRelease((id)src); }
    }
    return g_rl_center;
}
static void nc_addObs(id s, SEL c, id obs, SEL sel, id name, id object) {
    SELF_UNUSED;
    if (!obs || !sel) return;
    dr_obs_t o = {0, 0, name, object, obs, sel};
    add_obs(s, o);
}
static void nc_removeObs(id s, SEL c, id obs, id name, id object) { SELF_UNUSED; remove_obs(s, obs, name, object); }
/* DRMSF */
static id ms_msf(id k, SEL c) { (void)k; SELF_UNUSED; return ar(msf_new(0)); }
static id ms_frames(id k, SEL c, u32 f) { (void)k; SELF_UNUSED; return ar(msf_new(f)); }
static id ms_string(id k, SEL c, id s) { (void)k; SELF_UNUSED; u32 f; return msf_parse(S(s), &f) ? ar(msf_new(f)) : 0; }
static id ms_initFrames(id s, SEL c, u32 f) { SELF_UNUSED; msf_t *m = (msf_t *)s; m->kind = 0; m->i = f; m->d = f; return s; }
static id ms_initString(id s, SEL c, id str) { SELF_UNUSED; u32 f; if (!msf_parse(S(str), &f)) { objc_release(s); return 0; } return ms_initFrames(s, 0, f); }
static u32 ms_min(id s, SEL c) { SELF_UNUSED; return msf_frames(s) / (75 * 60); }
static u32 ms_sec(id s, SEL c) { SELF_UNUSED; return (msf_frames(s) / 75) % 60; }
static u32 ms_fr(id s, SEL c) { SELF_UNUSED; return msf_frames(s) % 75; }
static u32 ms_sectors(id s, SEL c) { SELF_UNUSED; return msf_frames(s); }
static id ms_add(id s, SEL c, id o) { SELF_UNUSED; return ar(msf_new(msf_frames(s) + msf_frames(o))); }
static id ms_sub(id s, SEL c, id o) { SELF_UNUSED; u32 a = msf_frames(s), b = msf_frames(o); return ar(msf_new(a > b ? a - b : 0)); }
static id ms_desc(id s, SEL c) { SELF_UNUSED; return msf_format(msf_frames(s), "%02m:%02s:%02f"); }
static id ms_descFmt(id s, SEL c, id f) { SELF_UNUSED; return msf_format(msf_frames(s), f ? S(f) : "%02m:%02s:%02f"); }
static BOOL ms_eq(id s, SEL c, id o) { SELF_UNUSED; return o && msf_frames(s) == msf_frames(o); }
static id ms_copy(id s, SEL c, void *z) { SELF_UNUSED; (void)z; return objc_retain(s); }   /* imutável */
/* DRMSFFormatter */
typedef struct { id fmt; } mf_t;
static id mf_initFmt(id s, SEL c, id f) {
    SELF_UNUSED;
    mf_t *m = calloc(1, sizeof *m);
    m->fmt = objc_retain(f ? f : cx_str("%02m:%02s:%02f"));
    *(mf_t **)((u8 *)s + 8) = m;
    return s;
}
static mf_t *mf(id s) { mf_t *m = *(mf_t **)((u8 *)s + 8); if (!m) { mf_initFmt(s, 0, 0); m = *(mf_t **)((u8 *)s + 8); } return m; }
static id mf_init(id s, SEL c) { SELF_UNUSED; return mf_initFmt(s, 0, 0); }
static id mf_format(id s, SEL c) { SELF_UNUSED; return mf(s)->fmt; }
static void mf_setFormat(id s, SEL c, id f) { SELF_UNUSED; if (f) { objc_retain(f); objc_release(mf(s)->fmt); mf(s)->fmt = f; } }
static id mf_string(id s, SEL c, id obj) {
    SELF_UNUSED;
    if (!obj || !cx_is_subclass(object_getClass(obj), cx_class_named("NSNumber"))) return 0;
    return msf_format(msf_frames(obj), S(mf(s)->fmt));
}
static BOOL mf_parse(id s, SEL c, id *out, id str, id *err) {
    SELF_UNUSED; (void)s;
    u32 f;
    if (!msf_parse(S(str), &f)) { if (err) *err = cx_str("Não é um tempo MSF válido (mm:ss:qq)."); return NO; }
    if (out) *out = ar(msf_new(f));
    return YES;
}

/* ================================================================ init */
#define M(K, sel, f) cx_add_method(&K##_c, sel, (void *)(f))
#define CM(K, sel, f) cx_add_cmethod(&K##_c, sel, (void *)(f))
static int g_done;
void cx_discrecording_init(void) {
    if (g_done) return;
    g_done = 1;
    cx_class_t *ns = cx_class_named("NSObject");
    ns_dealloc = class_getMethodImplementation(ns, sel_registerName("dealloc"));
    FSKEY[FS_L1] = kDRISO9660LevelOne; FSKEY[FS_L2] = kDRISO9660LevelTwo; FSKEY[FS_JOL] = kDRJoliet;
    FSKEY[FS_HFS] = kDRHFSPlus; FSKEY[FS_UDF] = kDRUDF;
    k_nsenc = objc_retain(cx_str("DRCDTextNSStringEncodingKey"));

    cx_define_class(&DRFSObject_c, &DRFSObject_m, "DRFSObject", ns, 8);
    M(DRFSObject, "dealloc", m_dealloc); M(DRFSObject, "_cfTypeID", m_tid);
    M(DRFSObject, "isVirtual", fo_isVirtual); M(DRFSObject, "sourcePath", fo_sourcePath); M(DRFSObject, "parent", fo_parent);
    M(DRFSObject, "baseName", fo_baseName); M(DRFSObject, "setBaseName:", fo_setBaseName);
    M(DRFSObject, "specificNameForFilesystem:", fo_specific); M(DRFSObject, "specificNames", fo_specifics);
    M(DRFSObject, "setSpecificName:forFilesystem:", fo_setSpecific); M(DRFSObject, "setSpecificNames:", fo_setSpecifics);
    M(DRFSObject, "mangledNameForFilesystem:", fo_mangled); M(DRFSObject, "mangledNames", fo_mangleds);
    M(DRFSObject, "propertyForKey:inFilesystem:mergeWithOtherFilesystems:", fo_prop);
    M(DRFSObject, "propertiesForFilesystem:mergeWithOtherFilesystems:", fo_props);
    M(DRFSObject, "setProperty:forKey:inFilesystem:", fo_setProp); M(DRFSObject, "setProperties:inFilesystem:", fo_setProps);
    M(DRFSObject, "explicitFilesystemMask", fo_explicit); M(DRFSObject, "setExplicitFilesystemMask:", fo_setExplicit);
    M(DRFSObject, "effectiveFilesystemMask", fo_effective);

    cx_define_class(&DRFile_c, &DRFile_m, "DRFile", &DRFSObject_c, 0);
    CM(DRFile, "fileWithPath:", fi_withPath); M(DRFile, "initWithPath:", fi_initPath);
    CM(DRFile, "virtualFileWithName:data:", fi_vData); CM(DRFile, "virtualFileWithName:dataProducer:", fi_vProd);
    M(DRFile, "initWithName:data:", fi_initData); M(DRFile, "initWithName:dataProducer:", fi_initProd);
    CM(DRFile, "hardLinkPointingTo:inFilesystem:", fi_hard); CM(DRFile, "symLinkPointingTo:inFilesystem:", fi_sym);
    CM(DRFile, "finderAliasPointingTo:inFilesystem:", fi_alias);
    M(DRFile, "initWithLinkType:pointingTo:inFilesystem:", fi_initLink);

    cx_define_class(&DRFolder_c, &DRFolder_m, "DRFolder", &DRFSObject_c, 0);
    CM(DRFolder, "folderWithPath:", fd_withPath); M(DRFolder, "initWithPath:", fd_initPath);
    CM(DRFolder, "virtualFolderWithName:", fd_virtual); M(DRFolder, "initWithName:", fd_initName);
    M(DRFolder, "makeVirtual", fd_makeVirtual); M(DRFolder, "addChild:", fd_add); M(DRFolder, "removeChild:", fd_remove);
    M(DRFolder, "count", fd_count); M(DRFolder, "children", fd_children);

    cx_define_class(&DRTrack_c, &DRTrack_m, "DRTrack", ns, 8);
    M(DRTrack, "dealloc", m_dealloc); M(DRTrack, "_cfTypeID", m_tid);
    M(DRTrack, "initWithProducer:", tr_initProd); M(DRTrack, "properties", tr_props); M(DRTrack, "setProperties:", tr_setProps);
    M(DRTrack, "testProductionSpeedForInterval:", tr_speedInterval); M(DRTrack, "testProductionSpeedForLength:", tr_speedLength);
    M(DRTrack, "estimateLength", tr_estimate); M(DRTrack, "length", tr_length); M(DRTrack, "preGap", tr_preGap);
    M(DRTrack, "setPreGap:", tr_setPreGap);
    CM(DRTrack, "trackForAudioOfLength:producer:", tr_audioLen); CM(DRTrack, "trackForAudioFile:", tr_audioFile);
    CM(DRTrack, "trackForRootFolder:", tr_root);

    cx_define_class(&DRBurn_c, &DRBurn_m, "DRBurn", ns, 8);
    M(DRBurn, "dealloc", m_dealloc); M(DRBurn, "_cfTypeID", m_tid);
    CM(DRBurn, "burnForDevice:", bu_for); M(DRBurn, "initWithDevice:", bu_init); M(DRBurn, "writeLayout:", bu_write);
    M(DRBurn, "status", bu_status); M(DRBurn, "abort", bu_abort); M(DRBurn, "properties", bu_props);
    M(DRBurn, "setProperties:", bu_setProps); M(DRBurn, "device", bu_device);
    M(DRBurn, "requestedBurnSpeed", bu_speed); M(DRBurn, "setRequestedBurnSpeed:", bu_setSpeed);
    M(DRBurn, "appendable", bu_appendable); M(DRBurn, "setAppendable:", bu_setAppendable);
    M(DRBurn, "verifyDisc", bu_verify); M(DRBurn, "setVerifyDisc:", bu_setVerify);
    M(DRBurn, "completionAction", bu_completion); M(DRBurn, "setCompletionAction:", bu_setCompletion);
    CM(DRBurn, "layoutForImageFile:", bu_layoutImage);

    cx_define_class(&DRErase_c, &DRErase_m, "DRErase", ns, 8);
    M(DRErase, "dealloc", m_dealloc); M(DRErase, "_cfTypeID", m_tid);
    CM(DRErase, "eraseForDevice:", er_for); M(DRErase, "initWithDevice:", er_init); M(DRErase, "start", er_start);
    M(DRErase, "status", er_status); M(DRErase, "properties", er_props); M(DRErase, "setProperties:", er_setProps);
    M(DRErase, "device", er_device); M(DRErase, "eraseType", er_type); M(DRErase, "setEraseType:", er_setType);

    cx_define_class(&DRDevice_c, &DRDevice_m, "DRDevice", ns, 8);
    M(DRDevice, "dealloc", m_dealloc); M(DRDevice, "_cfTypeID", m_tid);
    CM(DRDevice, "devices", dv_devices); CM(DRDevice, "deviceForBSDName:", dv_bsd);
    CM(DRDevice, "deviceForIORegistryEntryPath:", dv_ioreg);
    M(DRDevice, "isValid", dv_valid); M(DRDevice, "info", dv_info); M(DRDevice, "status", dv_status);
    M(DRDevice, "openTray", dv_open); M(DRDevice, "closeTray", dv_close); M(DRDevice, "ejectMedia", dv_eject);
    M(DRDevice, "acquireExclusiveAccess", dv_acquire); M(DRDevice, "releaseExclusiveAccess", dv_release);
    M(DRDevice, "acquireMediaReservation", dv_reserve); M(DRDevice, "releaseMediaReservation", dv_unreserve);
    M(DRDevice, "isEqualToDevice:", dv_equal);
    static const char *no[] = {"writesCD", "writesDVD", "mediaIsPresent", "mediaIsTransitioning", "mediaIsBusy", "mediaIsBlank",
                               "mediaIsAppendable", "mediaIsOverwritable", "mediaIsErasable", "mediaIsReserved", "trayIsOpen"};
    for (unsigned i = 0; i < sizeof no / sizeof no[0]; i++) M(DRDevice, no[i], dv_no);
    M(DRDevice, "displayName", dv_nil); M(DRDevice, "ioRegistryEntryPath", dv_nil); M(DRDevice, "bsdName", dv_nil);
    M(DRDevice, "mediaType", dv_mediaType);
    M(DRDevice, "mediaSpaceOverwritable", dv_msf0); M(DRDevice, "mediaSpaceUsed", dv_msf0); M(DRDevice, "mediaSpaceFree", dv_msf0);

    cx_define_class(&DRCDTextBlock_c, &DRCDTextBlock_m, "DRCDTextBlock", ns, 8);
    M(DRCDTextBlock, "dealloc", m_dealloc); M(DRCDTextBlock, "_cfTypeID", m_tid);
    CM(DRCDTextBlock, "arrayOfCDTextBlocksFromPacks:", ct_fromPacks);
    CM(DRCDTextBlock, "cdTextBlockWithLanguage:encoding:", ct_with); M(DRCDTextBlock, "initWithLanguage:encoding:", ct_init);
    M(DRCDTextBlock, "properties", ct_props); M(DRCDTextBlock, "setProperties:", ct_setProps);
    M(DRCDTextBlock, "trackDictionaries", ct_tracks); M(DRCDTextBlock, "setTrackDictionaries:", ct_setTracks);
    M(DRCDTextBlock, "objectForKey:ofTrack:", ct_get); M(DRCDTextBlock, "setObject:forKey:ofTrack:", ct_set);
    M(DRCDTextBlock, "flatten", ct_flatten); M(DRCDTextBlock, "language", ct_lang); M(DRCDTextBlock, "encoding", ct_enc);

    cx_define_class(&DRNotificationCenter_c, &DRNotificationCenter_m, "DRNotificationCenter", ns, 8);
    M(DRNotificationCenter, "dealloc", m_dealloc); M(DRNotificationCenter, "_cfTypeID", m_tid);
    CM(DRNotificationCenter, "currentRunLoopCenter", nc_current);
    M(DRNotificationCenter, "addObserver:selector:name:object:", nc_addObs);
    M(DRNotificationCenter, "removeObserver:name:object:", nc_removeObs);

    cx_class_t *num = cx_class_named("NSNumber");
    cx_define_class(&DRMSF_c, &DRMSF_m, "DRMSF", num ? num : ns, 0);
    CM(DRMSF, "msf", ms_msf); CM(DRMSF, "msfWithFrames:", ms_frames); CM(DRMSF, "msfWithString:", ms_string);
    M(DRMSF, "initWithFrames:", ms_initFrames); M(DRMSF, "initWithString:", ms_initString);
    M(DRMSF, "minutes", ms_min); M(DRMSF, "seconds", ms_sec); M(DRMSF, "frames", ms_fr); M(DRMSF, "sectors", ms_sectors);
    M(DRMSF, "msfByAdding:", ms_add); M(DRMSF, "msfBySubtracting:", ms_sub); M(DRMSF, "description", ms_desc);
    M(DRMSF, "descriptionWithFormat:", ms_descFmt); M(DRMSF, "isEqualToMSF:", ms_eq); M(DRMSF, "copyWithZone:", ms_copy);

    cx_class_t *fmt = cx_class_named("NSFormatter");
    cx_define_class(&DRMSFFormatter_c, &DRMSFFormatter_m, "DRMSFFormatter", fmt ? fmt : ns, 8);
    M(DRMSFFormatter, "init", mf_init); M(DRMSFFormatter, "initWithFormat:", mf_initFmt);
    M(DRMSFFormatter, "format", mf_format); M(DRMSFFormatter, "setFormat:", mf_setFormat);
    M(DRMSFFormatter, "stringForObjectValue:", mf_string);
    M(DRMSFFormatter, "getObjectValue:forString:errorDescription:", mf_parse);
}
static void boot(void) { cx_discrecording_init(); }
