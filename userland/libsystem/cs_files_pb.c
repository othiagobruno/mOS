/*
 * mOS libSystem — o resto do File Manager do CarbonCore (CoreServices/Files.h), por cima de filemgr.c e cs_ls_legacy.c:
 *  - os blocos de parâmetros PB*Sync/PB*Async (FSRefParam, FSForkIOParam, FSCatalogBulkParam, FSVolumeInfoParam,
 *    FSForkCBInfoParam, FSRangeLockParam, FSRefForkIOParam). A versão Async faz o trabalho na hora, grava ioResult e
 *    chama ioCompletion antes de voltar: o Mac OS X também pode completar na hora, e quem usa Async só pode contar com
 *    ioResult e a rotina de conclusão;
 *  - os UPPs (no x86_64 e no arm64 um UPP é o próprio ponteiro de função);
 *  - mover, copiar e substituir (FSMoveObjectSync, FSPathCopyObjectSync, FSReplaceObject...) e o FSFileOperation
 *    assíncrono, que roda numa thread e avisa o cliente pelo run loop em que a operação foi agendada;
 *  - FSFileSecurity (dono, grupo, modo, UUIDs e ACL num objeto CF);
 *  - volumes: FSFlushVolume, FSCopyURLForVolume, IDs de disco e DADisk, desmontar/ejetar síncrono e assíncrono;
 *  - FNSubscribe*, por cima do FSEvents.
 * Montar volume (FSMountLocalVolume*, FSMountServerVolume*, FSVolumeMount) devolve o erro documentado: o mOS monta os
 * discos e imagens no kernel e não tem cliente de compartilhamento de rede (AFP/SMB) para o processo pedir.
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"

typedef i32 OSStatus;
typedef short OSErr;
typedef u8 Boolean;
typedef unsigned long ItemCount;
typedef unsigned long UniCharCount;
typedef unsigned long ByteCount;
typedef int FSIORefNum;                         /* int no LP64 (Files.h) */
typedef short FSVolumeRefNum;
typedef u16 UniChar;
typedef struct { u8 hidden[80]; } FSRef;
typedef struct { u16 length; u16 unicode[255]; } HFSUniStr255;
typedef struct { u8 b[16]; } CFUUIDBytes;

enum {
    noErr = 0, paramErr = -50, ioErr = -36, fnfErr = -43, dupFNErr = -48, nsvErr = -35, fBsyErr = -47, wrPermErr = -61,
    memFullErr = -108, nsDrvErr = -56, wrgVolTypErr = -123, userCanceledErr = -128, diffVolErr = -1303,
    errFSBadFSRef = -1401, errFSOperationNotSupported = -1426, errFSPropertyNotValid = -1428, bdNamErr = -37,
    errFSNameTooLong = -1411, afpAccessDenied = -5000,
};

int snprintf(char *b, size_t n, const char *f, ...);
char *strdup(const char *s);
char *realpath(const char *p, char *out);
int rename(const char *a, const char *b);
char *mkdtemp(char *t);
void sync(void);
int unmount(const char *p, int flags);
int lstat(const char *p, void *st);
int stat(const char *p, void *st);
int statfs(const char *p, void *s);
int chmod(const char *p, unsigned short m);
int chown(const char *p, unsigned u, unsigned g);
long getxattr(const char *p, const char *n, void *v, size_t s, u32 pos, int o);
int setxattr(const char *p, const char *n, const void *v, size_t s, u32 pos, int o);
int copyfile(const char *from, const char *to, void *state, u32 flags);
int cx_remove_tree(const char *p);
void cx_object_free(id o);
int pthread_create(void *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_detach(void *t);
void *opendir(const char *);
void *readdir(void *);
int closedir(void *);
id objc_retain(id o);
void objc_release(id o);
void CFRelease(id o);
id CFRetain(id o);
id CFStringCreateWithCharacters(void *alloc, const u16 *chars, long n);
id CFURLCreateFromFileSystemRepresentation(void *alloc, const u8 *buf, long len, Boolean isDir);
id CFRunLoopGetCurrent(void);
void CFRunLoopAddSource(id rl, id src, id mode);
void CFRunLoopRemoveSource(id rl, id src, id mode);
void CFRunLoopSourceInvalidate(id src);
void CFRunLoopSourceSignal(id src);
void CFRunLoopWakeUp(id rl);
extern const void *kCFRunLoopDefaultMode;
int mbr_uid_to_uuid(u32 uid, u8 *uu);
int mbr_gid_to_uuid(u32 gid, u8 *uu);
int mbr_uuid_to_id(const u8 *uu, u32 *id_, int *type);
void *acl_dup(void *acl);
int acl_free(void *p);
id DASessionCreate(void *alloc);
id DADiskCreateFromBSDName(void *alloc, id session, const char *name);
const char *DADiskGetBSDName(id disk);
void *FSEventStreamCreate(void *alloc, void *cb, void *ctx, id paths, u64 since, double latency, u32 flags);
void FSEventStreamScheduleWithRunLoop(void *s, id rl, id mode);
int FSEventStreamStart(void *s);
void FSEventStreamStop(void *s);
void FSEventStreamInvalidate(void *s);
void FSEventStreamRelease(void *s);

/* filemgr.c / cs_ls_legacy.c */
OSStatus FSPathMakeRef(const u8 *path, FSRef *ref, Boolean *isDir);
OSStatus FSRefMakePath(const FSRef *ref, u8 *path, u32 max);
OSErr FSCompareFSRefs(const FSRef *a, const FSRef *b);
OSErr FSGetCatalogInfo(const FSRef *ref, u32 whichInfo, void *catalogInfo, HFSUniStr255 *outName, void *fsSpec, FSRef *parentRef);
OSErr FSSetCatalogInfo(const FSRef *ref, u32 whichInfo, const void *catalogInfo);
OSErr FSMakeFSRefUnicode(const FSRef *parentRef, UniCharCount n, const UniChar *name, u32 hint, FSRef *newRef);
OSErr FSCreateFileUnicode(const FSRef *parentRef, UniCharCount n, const UniChar *name, u32 whichInfo, const void *ci, FSRef *newRef, void *spec);
OSErr FSCreateDirectoryUnicode(const FSRef *parentRef, UniCharCount n, const UniChar *name, u32 whichInfo, const void *ci, FSRef *newRef,
                               void *spec, u32 *newDirID);
OSErr FSDeleteObject(const FSRef *ref);
OSErr FSUnlinkObject(const FSRef *ref);
OSErr FSRenameUnicode(const FSRef *ref, UniCharCount n, const UniChar *name, u32 hint, FSRef *newRef);
OSErr FSMoveObject(const FSRef *ref, const FSRef *destDirectory, FSRef *newRef);
OSErr FSExchangeObjects(const FSRef *a, const FSRef *b);
OSErr FSOpenFork(const FSRef *ref, UniCharCount n, const UniChar *name, i8 permissions, FSIORefNum *forkRefNum);
OSErr FSReadFork(FSIORefNum r, u16 mode, i64 off, ByteCount n, void *buf, ByteCount *actual);
OSErr FSWriteFork(FSIORefNum r, u16 mode, i64 off, ByteCount n, const void *buf, ByteCount *actual);
OSErr FSGetForkPosition(FSIORefNum r, i64 *pos);
OSErr FSSetForkPosition(FSIORefNum r, u16 mode, i64 off);
OSErr FSGetForkSize(FSIORefNum r, i64 *size);
OSErr FSSetForkSize(FSIORefNum r, u16 mode, i64 off);
OSErr FSAllocateFork(FSIORefNum r, u16 flags, u16 mode, i64 off, u64 n, u64 *actual);
OSErr FSFlushFork(FSIORefNum r);
OSErr FSCloseFork(FSIORefNum r);
OSErr FSCreateFork(const FSRef *ref, UniCharCount n, const UniChar *name);
OSErr FSDeleteFork(const FSRef *ref, UniCharCount n, const UniChar *name);
OSErr FSIterateForks(const FSRef *ref, void *it, HFSUniStr255 *name, i64 *size, u64 *phys);
OSErr FSOpenIterator(const FSRef *container, u32 flags, void **iterator);
OSErr FSCloseIterator(void *iterator);
OSErr FSGetCatalogInfoBulk(void *it, ItemCount max, ItemCount *actual, Boolean *changed, u32 which, void *infos, FSRef *refs, void *specs,
                           HFSUniStr255 *names);
OSErr FSCatalogSearch(void *it, const void *crit, ItemCount max, ItemCount *actual, Boolean *changed, u32 which, void *infos, FSRef *refs,
                      void *specs, HFSUniStr255 *names);
OSErr FSGetForkCBInfo(FSIORefNum desired, FSVolumeRefNum vol, short *iterator, FSIORefNum *actual, void *info, FSRef *ref, HFSUniStr255 *name);
OSStatus FSLockRange(FSIORefNum r, u16 mode, i64 off, u64 n, u64 *start);
OSStatus FSUnlockRange(FSIORefNum r, u16 mode, i64 off, u64 n, u64 *start);
OSStatus FSResolveNodeID(FSVolumeRefNum vol, u32 nodeID, FSRef *newRef);
OSStatus FSCreateFileAndOpenForkUnicode(const FSRef *parent, UniCharCount n, const UniChar *name, u32 which, const void *ci,
                                        UniCharCount fn, const UniChar *fork, i8 perm, FSIORefNum *forkRef, FSRef *newRef);
OSErr FSGetVolumeInfo(FSVolumeRefNum vref, ItemCount idx, FSVolumeRefNum *actual, u32 which, void *info, HFSUniStr255 *name, FSRef *root);
OSStatus FSMoveObjectToTrashSync(const FSRef *src, FSRef *target, u32 opts);
OSStatus FSPathMoveObjectToTrashSync(const char *src, char **target, u32 opts);

/* ======================================================================== blocos de parâmetros (Files.h, pack 2) */
typedef void (*IOCompletionProcPtr)(void *paramBlock);
#pragma pack(push, 2)
#define PB_HDR void *qLink; i16 qType, ioTrap; void *ioCmdAddr; IOCompletionProcPtr ioCompletion; volatile OSErr ioResult
typedef struct { PB_HDR; } pb_hdr_t;
typedef struct {
    PB_HDR;
    const u8 *ioNamePtr;
    FSVolumeRefNum ioVRefNum;
    i16 reserved1;
    u8 reserved2, reserved3;
    const FSRef *ref;
    u32 whichInfo;
    void *catInfo;
    UniCharCount nameLength;
    const UniChar *name;
    u32 ioDirID;
    void *spec;
    FSRef *parentRef, *newRef;
    u32 textEncodingHint;
    HFSUniStr255 *outName;
} FSRefParam;
typedef struct {
    PB_HDR;
    void *reserved1;
    i16 reserved2;
    FSIORefNum forkRefNum;
    u8 reserved3;
    i8 permissions;
    const FSRef *ref;
    u8 *buffer;
    u32 requestCount, actualCount;
    u16 positionMode;
    i64 positionOffset;
    u16 allocationFlags;
    u64 allocationAmount;
    UniCharCount forkNameLength;
    const UniChar *forkName;
    u8 forkIterator[16];                       /* CatPositionRec */
    HFSUniStr255 *outForkName;
} FSForkIOParam;
typedef struct {
    PB_HDR;
    Boolean containerChanged;
    u8 reserved;
    u32 iteratorFlags;
    void *iterator;
    const FSRef *container;
    ItemCount maximumItems, actualItems;
    u32 whichInfo;
    void *catalogInfo;
    FSRef *refs;
    void *specs;
    HFSUniStr255 *names;
    const void *searchParams;
} FSCatalogBulkParam;
typedef struct {
    PB_HDR;
    u8 *ioNamePtr;
    FSVolumeRefNum ioVRefNum;
    u32 volumeIndex, whichInfo;
    void *volumeInfo;
    HFSUniStr255 *volumeName;
    FSRef *ref;
} FSVolumeInfoParam;
typedef struct {
    PB_HDR;
    FSIORefNum desiredRefNum;
    FSVolumeRefNum volumeRefNum;
    FSIORefNum iterator;                        /* Files.h troca os tipos destes dois; o layout segue o SDK */
    FSVolumeRefNum actualRefNum;
    FSRef *ref;
    void *forkInfo;
    HFSUniStr255 *forkName;
} FSForkCBInfoParam;
typedef struct {
    PB_HDR;
    FSIORefNum forkRefNum;
    u64 requestCount;
    u16 positionMode;
    i64 positionOffset;
    u64 rangeStart;
} FSRangeLockParam;
typedef struct {
    PB_HDR;
    const FSRef *parentRef;
    UniCharCount nameLength;
    const UniChar *name;
    u32 whichInfo;
    const void *catInfo;
    UniCharCount forkNameLength;
    const UniChar *forkName;
    i8 permissions;
    u8 reserved1;
    FSIORefNum forkRefNum;
    FSRef *newRef;
} FSRefForkIOParam;
#pragma pack(pop)
_Static_assert(sizeof(FSRefParam) == 120 && sizeof(FSForkIOParam) == 130 && sizeof(FSCatalogBulkParam) == 112, "pb");
_Static_assert(sizeof(FSVolumeInfoParam) == 72 && sizeof(FSForkCBInfoParam) == 66 && sizeof(FSRangeLockParam) == 60, "pb");
_Static_assert(sizeof(FSRefForkIOParam) == 96, "pb");

static OSErr pb_done(void *pb, OSStatus e) { ((pb_hdr_t *)pb)->ioResult = (OSErr)e; return (OSErr)e; }
/* Async: o resultado vai em ioResult e na rotina de conclusão; a chamada em si foi aceita (noErr) */
#define PB_ASYNC(nm, T)                                                                                                  \
    OSErr nm##Async(T *pb) {                                                                                             \
        if (!pb) return paramErr;                                                                                        \
        nm##Sync(pb);                                                                                                    \
        if (pb->ioCompletion) pb->ioCompletion(pb);                                                                      \
        return noErr;                                                                                                    \
    }

/* ---- FSRefParam */
OSErr PBCompareFSRefsSync(FSRefParam *pb) { return pb ? pb_done(pb, FSCompareFSRefs(pb->ref, pb->parentRef)) : paramErr; }
OSErr PBGetCatalogInfoSync(FSRefParam *pb) {
    return pb ? pb_done(pb, FSGetCatalogInfo(pb->ref, pb->whichInfo, pb->catInfo, pb->outName, pb->spec, pb->parentRef)) : paramErr;
}
OSErr PBSetCatalogInfoSync(FSRefParam *pb) { return pb ? pb_done(pb, FSSetCatalogInfo(pb->ref, pb->whichInfo, pb->catInfo)) : paramErr; }
OSErr PBCreateFileUnicodeSync(FSRefParam *pb) {
    return pb ? pb_done(pb, FSCreateFileUnicode(pb->ref, pb->nameLength, pb->name, pb->whichInfo, pb->catInfo, pb->newRef, pb->spec)) : paramErr;
}
/* PBCreateDirectoryUnicode devolve o dirID novo em ioDirID */
OSErr PBCreateDirectoryUnicodeSync(FSRefParam *pb) {
    if (!pb) return paramErr;
    u32 dir = 0;
    OSErr e = FSCreateDirectoryUnicode(pb->ref, pb->nameLength, pb->name, pb->whichInfo, pb->catInfo, pb->newRef, pb->spec, &dir);
    if (!e) pb->ioDirID = dir;
    return pb_done(pb, e);
}
OSErr PBDeleteObjectSync(FSRefParam *pb) { return pb ? pb_done(pb, FSDeleteObject(pb->ref)) : paramErr; }
OSErr PBUnlinkObjectSync(FSRefParam *pb) { return pb ? pb_done(pb, FSUnlinkObject(pb->ref)) : paramErr; }
OSErr PBMoveObjectSync(FSRefParam *pb) { return pb ? pb_done(pb, FSMoveObject(pb->ref, pb->parentRef, pb->newRef)) : paramErr; }
OSErr PBExchangeObjectsSync(FSRefParam *pb) { return pb ? pb_done(pb, FSExchangeObjects(pb->ref, pb->parentRef)) : paramErr; }
OSErr PBRenameUnicodeSync(FSRefParam *pb) {
    return pb ? pb_done(pb, FSRenameUnicode(pb->ref, pb->nameLength, pb->name, pb->textEncodingHint, pb->newRef)) : paramErr;
}
OSErr PBMakeFSRefUnicodeSync(FSRefParam *pb);   /* cs_ls_legacy.c */
OSStatus PBFSResolveNodeIDSync(FSRefParam *pb) { return pb ? pb_done(pb, FSResolveNodeID(pb->ioVRefNum, pb->ioDirID, pb->newRef)) : paramErr; }
OSStatus FSFlushVolume(FSVolumeRefNum vRefNum);
OSStatus PBFlushVolumeSync(FSRefParam *pb) { return pb ? pb_done(pb, FSFlushVolume(pb->ioVRefNum)) : paramErr; }
static OSStatus copy_into(const char *src, const char *dir, const char *name, int overwrite, char *out, size_t cap);
static int hfs_to_utf8(const UniChar *u, UniCharCount n, char *out, size_t cap);
/* PBFSCopyFile: ref = origem, parentRef = pasta de destino, name/nameLength = nome novo (opcional), newRef = cópia */
OSStatus PBFSCopyFileSync(FSRefParam *pb) {
    if (!pb || !pb->ref || !pb->parentRef) return pb ? pb_done(pb, paramErr) : paramErr;
    char s[1024], d[1024], nm[768], out[1200];
    if (FSRefMakePath(pb->ref, (u8 *)s, sizeof s) || FSRefMakePath(pb->parentRef, (u8 *)d, sizeof d)) return pb_done(pb, errFSBadFSRef);
    if (pb->nameLength && hfs_to_utf8(pb->name, pb->nameLength, nm, sizeof nm) <= 0) return pb_done(pb, bdNamErr);
    OSStatus e = copy_into(s, d, pb->nameLength ? nm : 0, 0, out, sizeof out);
    if (!e && pb->newRef) e = FSPathMakeRef((const u8 *)out, pb->newRef, 0);
    return pb_done(pb, e);
}
PB_ASYNC(PBCompareFSRefs, FSRefParam)
PB_ASYNC(PBGetCatalogInfo, FSRefParam)
PB_ASYNC(PBSetCatalogInfo, FSRefParam)
PB_ASYNC(PBCreateFileUnicode, FSRefParam)
PB_ASYNC(PBCreateDirectoryUnicode, FSRefParam)
PB_ASYNC(PBDeleteObject, FSRefParam)
PB_ASYNC(PBUnlinkObject, FSRefParam)
PB_ASYNC(PBMoveObject, FSRefParam)
PB_ASYNC(PBExchangeObjects, FSRefParam)
PB_ASYNC(PBRenameUnicode, FSRefParam)
PB_ASYNC(PBMakeFSRefUnicode, FSRefParam)
PB_ASYNC(PBFSResolveNodeID, FSRefParam)
PB_ASYNC(PBFlushVolume, FSRefParam)
PB_ASYNC(PBFSCopyFile, FSRefParam)

/* ---- FSForkIOParam */
OSErr PBOpenForkSync(FSForkIOParam *pb) {
    return pb ? pb_done(pb, FSOpenFork(pb->ref, pb->forkNameLength, pb->forkName, pb->permissions, &pb->forkRefNum)) : paramErr;
}
OSErr PBReadForkSync(FSForkIOParam *pb) {
    if (!pb) return paramErr;
    ByteCount n = 0;
    OSErr e = FSReadFork(pb->forkRefNum, pb->positionMode, pb->positionOffset, pb->requestCount, pb->buffer, &n);
    pb->actualCount = (u32)n;
    FSGetForkPosition(pb->forkRefNum, &pb->positionOffset);   /* o bloco volta com a posição nova */
    return pb_done(pb, e);
}
OSErr PBWriteForkSync(FSForkIOParam *pb) {
    if (!pb) return paramErr;
    ByteCount n = 0;
    OSErr e = FSWriteFork(pb->forkRefNum, pb->positionMode, pb->positionOffset, pb->requestCount, pb->buffer, &n);
    pb->actualCount = (u32)n;
    FSGetForkPosition(pb->forkRefNum, &pb->positionOffset);
    return pb_done(pb, e);
}
OSErr PBGetForkPositionSync(FSForkIOParam *pb) { return pb ? pb_done(pb, FSGetForkPosition(pb->forkRefNum, &pb->positionOffset)) : paramErr; }
OSErr PBSetForkPositionSync(FSForkIOParam *pb) {
    return pb ? pb_done(pb, FSSetForkPosition(pb->forkRefNum, pb->positionMode, pb->positionOffset)) : paramErr;
}
OSErr PBGetForkSizeSync(FSForkIOParam *pb) { return pb ? pb_done(pb, FSGetForkSize(pb->forkRefNum, &pb->positionOffset)) : paramErr; }
OSErr PBSetForkSizeSync(FSForkIOParam *pb) {
    return pb ? pb_done(pb, FSSetForkSize(pb->forkRefNum, pb->positionMode, pb->positionOffset)) : paramErr;
}
OSErr PBAllocateForkSync(FSForkIOParam *pb) {
    return pb ? pb_done(pb, FSAllocateFork(pb->forkRefNum, pb->allocationFlags, pb->positionMode, pb->positionOffset, pb->requestCount,
                                           &pb->allocationAmount))
              : paramErr;
}
OSErr PBFlushForkSync(FSForkIOParam *pb) { return pb ? pb_done(pb, FSFlushFork(pb->forkRefNum)) : paramErr; }
OSErr PBCloseForkSync(FSForkIOParam *pb) { return pb ? pb_done(pb, FSCloseFork(pb->forkRefNum)) : paramErr; }
OSErr PBCreateForkSync(FSForkIOParam *pb) { return pb ? pb_done(pb, FSCreateFork(pb->ref, pb->forkNameLength, pb->forkName)) : paramErr; }
OSErr PBDeleteForkSync(FSForkIOParam *pb) { return pb ? pb_done(pb, FSDeleteFork(pb->ref, pb->forkNameLength, pb->forkName)) : paramErr; }
/* PBIterateForks: tamanho lógico em positionOffset e físico em allocationAmount (Files.h) */
OSErr PBIterateForksSync(FSForkIOParam *pb) {
    return pb ? pb_done(pb, FSIterateForks(pb->ref, pb->forkIterator, pb->outForkName, &pb->positionOffset, &pb->allocationAmount)) : paramErr;
}
PB_ASYNC(PBOpenFork, FSForkIOParam)
PB_ASYNC(PBReadFork, FSForkIOParam)
PB_ASYNC(PBWriteFork, FSForkIOParam)
PB_ASYNC(PBGetForkPosition, FSForkIOParam)
PB_ASYNC(PBSetForkPosition, FSForkIOParam)
PB_ASYNC(PBGetForkSize, FSForkIOParam)
PB_ASYNC(PBSetForkSize, FSForkIOParam)
PB_ASYNC(PBAllocateFork, FSForkIOParam)
PB_ASYNC(PBFlushFork, FSForkIOParam)
PB_ASYNC(PBCloseFork, FSForkIOParam)
PB_ASYNC(PBCreateFork, FSForkIOParam)
PB_ASYNC(PBDeleteFork, FSForkIOParam)
PB_ASYNC(PBIterateForks, FSForkIOParam)

/* ---- FSCatalogBulkParam */
OSErr PBOpenIteratorSync(FSCatalogBulkParam *pb) { return pb ? pb_done(pb, FSOpenIterator(pb->container, pb->iteratorFlags, &pb->iterator)) : paramErr; }
OSErr PBCloseIteratorSync(FSCatalogBulkParam *pb) { return pb ? pb_done(pb, FSCloseIterator(pb->iterator)) : paramErr; }
OSErr PBGetCatalogInfoBulkSync(FSCatalogBulkParam *pb) {
    return pb ? pb_done(pb, FSGetCatalogInfoBulk(pb->iterator, pb->maximumItems, &pb->actualItems, &pb->containerChanged, pb->whichInfo,
                                                 pb->catalogInfo, pb->refs, pb->specs, pb->names))
              : paramErr;
}
OSErr PBCatalogSearchSync(FSCatalogBulkParam *pb) {
    return pb ? pb_done(pb, FSCatalogSearch(pb->iterator, pb->searchParams, pb->maximumItems, &pb->actualItems, &pb->containerChanged,
                                            pb->whichInfo, pb->catalogInfo, pb->refs, pb->specs, pb->names))
              : paramErr;
}
PB_ASYNC(PBOpenIterator, FSCatalogBulkParam)
PB_ASYNC(PBCloseIterator, FSCatalogBulkParam)
PB_ASYNC(PBGetCatalogInfoBulk, FSCatalogBulkParam)
PB_ASYNC(PBCatalogSearch, FSCatalogBulkParam)

/* ---- FSVolumeInfoParam */
OSErr FSSetVolumeInfo(FSVolumeRefNum volume, u32 whichInfo, const void *info);
OSErr PBGetVolumeInfoSync(FSVolumeInfoParam *pb) {
    if (!pb) return paramErr;
    FSVolumeRefNum act = 0;
    OSErr e = FSGetVolumeInfo(pb->ioVRefNum, pb->volumeIndex, &act, pb->whichInfo, pb->volumeInfo, pb->volumeName, pb->ref);
    if (!e) {
        pb->ioVRefNum = act;
        if (pb->ioNamePtr && pb->volumeName) {                      /* nome Pascal: só o ASCII, como o HFS fazia */
            u16 n = pb->volumeName->length > 27 ? 27 : pb->volumeName->length;
            pb->ioNamePtr[0] = (u8)n;
            for (u16 i = 0; i < n; i++) pb->ioNamePtr[1 + i] = pb->volumeName->unicode[i] < 0x80 ? (u8)pb->volumeName->unicode[i] : '?';
        }
    }
    return pb_done(pb, e);
}
OSErr PBSetVolumeInfoSync(FSVolumeInfoParam *pb) { return pb ? pb_done(pb, FSSetVolumeInfo(pb->ioVRefNum, pb->whichInfo, pb->volumeInfo)) : paramErr; }
PB_ASYNC(PBGetVolumeInfo, FSVolumeInfoParam)
PB_ASYNC(PBSetVolumeInfo, FSVolumeInfoParam)

/* ---- FSForkCBInfoParam, FSRangeLockParam, FSRefForkIOParam */
OSErr PBGetForkCBInfoSync(FSForkCBInfoParam *pb) {
    if (!pb) return paramErr;
    short it = pb->iterator;
    FSIORefNum act = 0;
    OSErr e = FSGetForkCBInfo(pb->desiredRefNum, pb->volumeRefNum, &it, &act, pb->forkInfo, pb->ref, pb->forkName);
    pb->iterator = it;
    pb->actualRefNum = act;
    return pb_done(pb, e);
}
OSStatus PBXLockRangeSync(FSRangeLockParam *pb) {
    return pb ? pb_done(pb, FSLockRange(pb->forkRefNum, pb->positionMode, pb->positionOffset, pb->requestCount, &pb->rangeStart)) : paramErr;
}
OSStatus PBXUnlockRangeSync(FSRangeLockParam *pb) {
    return pb ? pb_done(pb, FSUnlockRange(pb->forkRefNum, pb->positionMode, pb->positionOffset, pb->requestCount, &pb->rangeStart)) : paramErr;
}
OSStatus PBCreateFileAndOpenForkUnicodeSync(FSRefForkIOParam *pb) {
    return pb ? pb_done(pb, FSCreateFileAndOpenForkUnicode(pb->parentRef, pb->nameLength, pb->name, pb->whichInfo, pb->catInfo,
                                                           pb->forkNameLength, pb->forkName, pb->permissions, &pb->forkRefNum, pb->newRef))
              : paramErr;
}
PB_ASYNC(PBGetForkCBInfo, FSForkCBInfoParam)
PB_ASYNC(PBXLockRange, FSRangeLockParam)
PB_ASYNC(PBXUnlockRange, FSRangeLockParam)
PB_ASYNC(PBCreateFileAndOpenForkUnicode, FSRefForkIOParam)

/* ======================================================================== UPPs */
typedef void (*FNSubscriptionProcPtr)(u32 message, u32 flags, void *refcon, void *subscription);
typedef void (*FSVolumeMountProcPtr)(void *op, void *clientData, OSStatus err, FSVolumeRefNum vref);
typedef void (*FSVolumeUnmountProcPtr)(void *op, void *clientData, OSStatus err, FSVolumeRefNum vref, int dissenter);
typedef FSVolumeUnmountProcPtr FSVolumeEjectProcPtr;
IOCompletionProcPtr NewIOCompletionUPP(IOCompletionProcPtr r) { return r; }
void DisposeIOCompletionUPP(IOCompletionProcPtr u) { (void)u; }
void InvokeIOCompletionUPP(void *pb, IOCompletionProcPtr u) { if (u) u(pb); }
FNSubscriptionProcPtr NewFNSubscriptionUPP(FNSubscriptionProcPtr r) { return r; }
void DisposeFNSubscriptionUPP(FNSubscriptionProcPtr u) { (void)u; }
void InvokeFNSubscriptionUPP(u32 message, u32 flags, void *refcon, void *sub, FNSubscriptionProcPtr u) { if (u) u(message, flags, refcon, sub); }
FSVolumeMountProcPtr NewFSVolumeMountUPP(FSVolumeMountProcPtr r) { return r; }
void DisposeFSVolumeMountUPP(FSVolumeMountProcPtr u) { (void)u; }
void InvokeFSVolumeMountUPP(void *op, void *cd, OSStatus err, FSVolumeRefNum v, FSVolumeMountProcPtr u) { if (u) u(op, cd, err, v); }
FSVolumeUnmountProcPtr NewFSVolumeUnmountUPP(FSVolumeUnmountProcPtr r) { return r; }
void DisposeFSVolumeUnmountUPP(FSVolumeUnmountProcPtr u) { (void)u; }
void InvokeFSVolumeUnmountUPP(void *op, void *cd, OSStatus err, FSVolumeRefNum v, int dis, FSVolumeUnmountProcPtr u) { if (u) u(op, cd, err, v, dis); }
FSVolumeEjectProcPtr NewFSVolumeEjectUPP(FSVolumeEjectProcPtr r) { return r; }
void DisposeFSVolumeEjectUPP(FSVolumeEjectProcPtr u) { (void)u; }
void InvokeFSVolumeEjectUPP(void *op, void *cd, OSStatus err, FSVolumeRefNum v, int dis, FSVolumeEjectProcPtr u) { if (u) u(op, cd, err, v, dis); }

/* ======================================================================== nomes e caminhos */
id FSCreateStringFromHFSUniStr(void *alloc, const HFSUniStr255 *s) { return s ? CFStringCreateWithCharacters(alloc, s->unicode, s->length) : 0; }
/* UTF-16 do Carbon -> UTF-8; ':' vira '/' e vice-versa como no filemgr.c */
static int hfs_to_utf8(const UniChar *u, UniCharCount n, char *out, size_t cap) {
    size_t k = 0;
    if (!u) return -1;
    for (UniCharCount i = 0; i < n; i++) {
        u32 c = u[i];
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < n && u[i + 1] >= 0xdc00 && u[i + 1] < 0xe000) { c = 0x10000 + ((c - 0xd800) << 10) + (u[i + 1] - 0xdc00); i++; }
        else if ((c >= 0xd800 && c < 0xe000) || !c) return -1;
        if (c == '/') c = ':';
        else if (c == ':') c = '/';
        if (k + 4 >= cap) return -1;
        if (c < 0x80) out[k++] = (char)c;
        else if (c < 0x800) { out[k++] = (char)(0xc0 | c >> 6); out[k++] = (char)(0x80 | (c & 0x3f)); }
        else if (c < 0x10000) { out[k++] = (char)(0xe0 | c >> 12); out[k++] = (char)(0x80 | ((c >> 6) & 0x3f)); out[k++] = (char)(0x80 | (c & 0x3f)); }
        else { out[k++] = (char)(0xf0 | c >> 18); out[k++] = (char)(0x80 | ((c >> 12) & 0x3f)); out[k++] = (char)(0x80 | ((c >> 6) & 0x3f)); out[k++] = (char)(0x80 | (c & 0x3f)); }
    }
    out[k] = 0;
    return (int)k;
}
static const char *base_of(const char *p) { const char *s = strrchr(p, '/'); return s && s[1] ? s + 1 : p; }
static void parent_dir(const char *p, char *out, size_t cap) {
    strlcpy(out, p, cap);
    char *s = strrchr(out, '/');
    if (!s) strlcpy(out, ".", cap);
    else if (s == out) out[1] = 0;
    else *s = 0;
}
/* struct stat do macOS: st_dev em 0, st_mode em 4, st_uid em 16, st_gid em 20 */
typedef struct { u8 raw[256]; } fst_t;
static u32 fst_dev(const fst_t *s) { u32 v; memcpy(&v, s->raw, 4); return v; }
static u16 fst_mode(const fst_t *s) { u16 v; memcpy(&v, s->raw + 4, 2); return v; }
static u32 fst_uid(const fst_t *s) { u32 v; memcpy(&v, s->raw + 16, 4); return v; }
static u32 fst_gid(const fst_t *s) { u32 v; memcpy(&v, s->raw + 20, 4); return v; }
static OSStatus os_err(void) {
    switch (cx_errno) {
    case 2: return fnfErr;
    case 17: return dupFNErr;
    case 1: case 13: return afpAccessDenied;
    case 30: return -44;                                   /* wPrErr */
    case 16: case 66: return fBsyErr;
    case 28: return -34;                                   /* dskFulErr */
    case 18: return diffVolErr;
    case 63: return errFSNameTooLong;
    default: return ioErr;
    }
}
#define COPYFILE_ALL 0xf
#define COPYFILE_RECURSIVE (1u << 15)
/* copia src para dir/(name ou o nome de src); overwrite apaga o que já houver lá */
static OSStatus copy_into(const char *src, const char *dir, const char *name, int overwrite, char *out, size_t cap) {
    fst_t st;
    if (lstat(src, &st)) return os_err();
    if (snprintf(out, cap, "%s%s%s", dir, dir[0] && dir[strlen(dir) - 1] == '/' ? "" : "/", name ? name : base_of(src)) >= (int)cap) return errFSNameTooLong;
    if (!lstat(out, &st)) {
        if (!overwrite) return dupFNErr;
        cx_remove_tree(out);
    }
    if (copyfile(src, out, 0, COPYFILE_ALL | COPYFILE_RECURSIVE)) return os_err();
    return noErr;
}
/* move src para dir; entre volumes copia e apaga, a menos que noCross (kFSFileOperationDoNotMoveAcrossVolumes) */
static OSStatus move_into(const char *src, const char *dir, const char *name, int overwrite, int noCross, char *out, size_t cap) {
    fst_t st;
    if (lstat(src, &st)) return os_err();
    if (snprintf(out, cap, "%s%s%s", dir, dir[0] && dir[strlen(dir) - 1] == '/' ? "" : "/", name ? name : base_of(src)) >= (int)cap) return errFSNameTooLong;
    if (!lstat(out, &st)) {
        if (!overwrite) return dupFNErr;
        cx_remove_tree(out);
    }
    if (!rename(src, out)) return noErr;
    if (cx_errno != 18) return os_err();                    /* EXDEV: volumes diferentes */
    if (noCross) return diffVolErr;
    if (copyfile(src, out, 0, COPYFILE_ALL | COPYFILE_RECURSIVE)) return os_err();
    cx_remove_tree(src);
    return noErr;
}
static int name_of_str(id s, char *out, size_t cap) {
    if (!s) return 0;
    const char *c = cx_cstr(s);
    if (!c || !*c || strchr(c, '/')) return -1;
    return strlcpy(out, c, cap) < cap ? 1 : -1;
}
#define kFSFileOperationOverwrite 0x01
#define kFSFileOperationDoNotMoveAcrossVolumes 0x04
OSStatus FSMoveObjectSync(const FSRef *source, const FSRef *destDir, id destName, FSRef *target, u32 options) {
    char s[1024], d[1024], nm[768], out[1200];
    if (!source || !destDir) return paramErr;
    if (FSRefMakePath(source, (u8 *)s, sizeof s) || FSRefMakePath(destDir, (u8 *)d, sizeof d)) return errFSBadFSRef;
    int hn = name_of_str(destName, nm, sizeof nm);
    if (hn < 0) return bdNamErr;
    OSStatus e = move_into(s, d, hn ? nm : 0, options & kFSFileOperationOverwrite, options & kFSFileOperationDoNotMoveAcrossVolumes, out, sizeof out);
    if (!e && target) e = FSPathMakeRef((const u8 *)out, target, 0);
    return e;
}
OSStatus FSPathMoveObjectSync(const char *sourcePath, const char *destDirPath, id destName, char **targetPath, u32 options) {
    char nm[768], out[1200];
    if (!sourcePath || !destDirPath) return paramErr;
    int hn = name_of_str(destName, nm, sizeof nm);
    if (hn < 0) return bdNamErr;
    OSStatus e = move_into(sourcePath, destDirPath, hn ? nm : 0, options & kFSFileOperationOverwrite,
                           options & kFSFileOperationDoNotMoveAcrossVolumes, out, sizeof out);
    if (targetPath) *targetPath = e ? 0 : strdup(out);          /* o chamador solta com free() */
    return e;
}
OSStatus FSPathCopyObjectSync(const char *sourcePath, const char *destDirPath, id destName, char **targetPath, u32 options) {
    char nm[768], out[1200];
    if (!sourcePath || !destDirPath) return paramErr;
    int hn = name_of_str(destName, nm, sizeof nm);
    if (hn < 0) return bdNamErr;
    OSStatus e = copy_into(sourcePath, destDirPath, hn ? nm : 0, options & kFSFileOperationOverwrite, out, sizeof out);
    if (targetPath) *targetPath = e ? 0 : strdup(out);
    return e;
}

/* ---- substituição segura (FSReplaceObject) */
#define kFSReplaceObjectReplaceMetadata 0x01
#define kFSReplaceObjectSaveOriginalAsABackup 0x02
#define kFSReplaceObjectReplacePermissionInfo 0x04
#define kFSReplaceObjectPreservePermissionInfo 0x08
#define kFSReplaceObjectDoNotCheckObjectWriteAccess 0x10
#define W_OK_ 2
/* uma pasta temporária no mesmo volume do original: $TMPDIR se for o mesmo volume, senão <raiz do volume>/.TemporaryItems */
OSStatus FSPathGetTemporaryDirectoryForReplaceObject(const char *orig, char *tmpDir, u32 maxPathSize, u32 flags) {
    (void)flags;
    if (!orig || !tmpDir || !maxPathSize) return paramErr;
    fst_t so, st;
    if (lstat(orig, &so)) return os_err();
    char base[1024], t[1100];
    const char *td = getenv("TMPDIR");
    if (!td || !*td) td = "/tmp";
    if (!stat(td, &st) && fst_dev(&st) == fst_dev(&so)) strlcpy(base, td, sizeof base);
    else {
        /* sobe até a raiz do volume (onde o st_dev do pai muda) */
        char cur[1024], up[1024];
        parent_dir(orig, cur, sizeof cur);
        for (int i = 0; i < 64; i++) {
            parent_dir(cur, up, sizeof up);
            if (!strcmp(up, cur) || stat(up, &st) || fst_dev(&st) != fst_dev(&so)) break;
            strlcpy(cur, up, sizeof cur);
        }
        snprintf(base, sizeof base, "%s%s.TemporaryItems", cur, strcmp(cur, "/") ? "/" : "");
        mkdir(base, 01777);
    }
    snprintf(t, sizeof t, "%s%sSubstituir.XXXXXX", base, base[strlen(base) - 1] == '/' ? "" : "/");
    if (!mkdtemp(t)) return os_err();
    if (strlcpy(tmpDir, t, maxPathSize) >= maxPathSize) return errFSNameTooLong;
    return noErr;
}
OSStatus FSGetTemporaryDirectoryForReplaceObject(const FSRef *orig, FSRef *tmpDir, u32 flags) {
    char p[1024], t[1024];
    if (!orig || !tmpDir) return paramErr;
    if (FSRefMakePath(orig, (u8 *)p, sizeof p)) return errFSBadFSRef;
    OSStatus e = FSPathGetTemporaryDirectoryForReplaceObject(p, t, sizeof t, flags);
    return e ? e : FSPathMakeRef((const u8 *)t, tmpDir, 0);
}
OSStatus FSPathReplaceObject(const char *orig, const char *repl, id newName, id temporaryName, const char *tmpDirPath, u32 flags) {
    if (!orig || !repl) return paramErr;
    fst_t so, sr;
    if (lstat(orig, &so) || lstat(repl, &sr)) return os_err();
    if (!(flags & kFSReplaceObjectDoNotCheckObjectWriteAccess) && access(orig, W_OK_)) return afpAccessDenied;
    char nn[768], tn[768], dir[1024], fin[1200], tmpd[1024], bak[1200];
    int hn = name_of_str(newName, nn, sizeof nn), ht = name_of_str(temporaryName, tn, sizeof tn);
    if (hn < 0 || ht < 0) return bdNamErr;
    parent_dir(orig, dir, sizeof dir);
    snprintf(fin, sizeof fin, "%s/%s", strcmp(dir, "/") ? dir : "", hn ? nn : base_of(orig));
    /* metadados: por padrão a substituta herda modo, dono e Finder Info do original */
    if (!(flags & kFSReplaceObjectReplaceMetadata)) {
        if (!(flags & kFSReplaceObjectReplacePermissionInfo)) {
            chmod(repl, (u16)(fst_mode(&so) & 07777));
            chown(repl, fst_uid(&so), fst_gid(&so));
        }
        u8 fi[32];
        long n = getxattr(orig, "com.apple.FinderInfo", fi, sizeof fi, 0, 1);
        if (n == 32) setxattr(repl, "com.apple.FinderInfo", fi, 32, 0, 1);
    } else if (flags & kFSReplaceObjectPreservePermissionInfo) chmod(repl, (u16)(fst_mode(&so) & 07777));
    if (flags & kFSReplaceObjectSaveOriginalAsABackup) {
        /* o original vai para a pasta temporária com temporaryName (ou com o nome original, se houver newName) */
        if (tmpDirPath) strlcpy(tmpd, tmpDirPath, sizeof tmpd);
        else {
            OSStatus e = FSPathGetTemporaryDirectoryForReplaceObject(orig, tmpd, sizeof tmpd, 0);
            if (e) return e;
        }
        snprintf(bak, sizeof bak, "%s/%s", tmpd, ht ? tn : base_of(orig));
        if (rename(orig, bak)) return os_err();
        if (rename(repl, fin)) { OSStatus e = os_err(); rename(bak, orig); return e; }
        return noErr;
    }
    if (rename(repl, fin)) return os_err();                        /* troca atômica no mesmo volume */
    if (hn && strcmp(fin, orig)) cx_remove_tree(orig);            /* com nome novo o original sai */
    return noErr;
}
OSStatus FSReplaceObject(const FSRef *orig, const FSRef *repl, id newName, id temporaryName, const FSRef *tmpDir, u32 flags, FSRef *result) {
    char o[1024], r[1024], t[1024], fin[1200], dir[1024], nn[768];
    if (!orig || !repl) return paramErr;
    if (FSRefMakePath(orig, (u8 *)o, sizeof o) || FSRefMakePath(repl, (u8 *)r, sizeof r)) return errFSBadFSRef;
    if (tmpDir && FSRefMakePath(tmpDir, (u8 *)t, sizeof t)) return errFSBadFSRef;
    int hn = name_of_str(newName, nn, sizeof nn);
    if (hn < 0) return bdNamErr;
    parent_dir(o, dir, sizeof dir);
    snprintf(fin, sizeof fin, "%s/%s", strcmp(dir, "/") ? dir : "", hn ? nn : base_of(o));
    OSStatus e = FSPathReplaceObject(o, r, newName, temporaryName, tmpDir ? t : 0, flags);
    if (!e && result) e = FSPathMakeRef((const u8 *)fin, result, 0);
    return e;
}

/* ======================================================================== constantes de status do FSFileOperation
 * O valor das chaves não é documentado; o cliente compara pelo símbolo. */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } fo_cs_t;
#define FOK(var) static fo_cs_t var##_cs = {cx_cfconst_isa, 0x7c8, #var, sizeof(#var) - 1}; const void *var = &var##_cs;
FOK(kFSOperationTotalBytesKey)
FOK(kFSOperationBytesCompleteKey)
FOK(kFSOperationBytesRemainingKey)
FOK(kFSOperationTotalObjectsKey)
FOK(kFSOperationObjectsCompleteKey)
FOK(kFSOperationObjectsRemainingKey)
FOK(kFSOperationTotalUserVisibleObjectsKey)
FOK(kFSOperationUserVisibleObjectsCompleteKey)
FOK(kFSOperationUserVisibleObjectsRemainingKey)
FOK(kFSOperationThroughputKey)

/* ======================================================================== FSFileOperation */
enum { kFSOperationStageUndefined = 0, kFSOperationStagePreflighting = 1, kFSOperationStageRunning = 2, kFSOperationStageComplete = 3 };
typedef void (*FSFileOperationStatusProcPtr)(id op, const FSRef *item, u32 stage, OSStatus err, id dict, void *info);
typedef void (*FSPathFileOperationStatusProcPtr)(id op, const char *item, u32 stage, OSStatus err, id dict, void *info);
typedef struct { long version; void *info; void *(*retain)(const void *); void (*release)(const void *); void *copyDescription; } fo_client_t;
typedef struct {
    long version; void *info; const void *(*retain)(const void *); void (*release)(const void *); void *copyDescription;
    u8 (*equal)(const void *, const void *); unsigned long (*hash)(const void *);
    void (*schedule)(void *, id, id); void (*cancel)(void *, id, id); void (*perform)(void *);
} rl_src_ctx_t;
id CFRunLoopSourceCreate(void *alloc, long order, rl_src_ctx_t *ctx);
#define FO_TYPEID 0x3F4
#define FO_NRL 4
typedef struct {
    cx_class_t *isa;
    volatile int lock, busy, started, canceled;
    int kind;                                       /* 0 cópia, 1 mover, 2 lixo */
    int path_api;
    char src[1024], dst[1024], name[768], cur[1200];
    u32 flags;
    volatile u32 stage;
    volatile OSStatus err;
    u64 tot_bytes, tot_objs;
    volatile u64 done_bytes, done_objs;
    void *cb;
    fo_client_t ctx;
    id src_rl;                                      /* CFRunLoopSource que entrega os avisos */
    id rls[FO_NRL], modes[FO_NRL];
    int nrl;
} fileop_t;
static cx_class_t fo_c, fo_m;
static u64 fo_tid(id self, SEL s) { (void)self; (void)s; return FO_TYPEID; }
static void fo_lock(fileop_t *o) { while (__atomic_exchange_n(&o->lock, 1, __ATOMIC_ACQUIRE)) { } }
static void fo_unlock(fileop_t *o) { __atomic_store_n(&o->lock, 0, __ATOMIC_RELEASE); }
static void fo_dealloc(id self, SEL s) {
    (void)s;
    fileop_t *o = (fileop_t *)self;
    for (int i = 0; i < o->nrl; i++) { CFRunLoopRemoveSource(o->rls[i], o->src_rl, o->modes[i]); objc_release(o->rls[i]); objc_release(o->modes[i]); }
    if (o->src_rl) { CFRunLoopSourceInvalidate(o->src_rl); CFRelease(o->src_rl); }
    if (o->ctx.release && o->ctx.info) o->ctx.release(o->ctx.info);
    cx_object_free(self);
}
static fileop_t *fo_of(id p) { return p && fo_c.isa && object_getClass(p) == &fo_c ? (fileop_t *)p : 0; }
u64 FSFileOperationGetTypeID(void) { return FO_TYPEID; }
static id fo_status_dict(fileop_t *o) {
    id d = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "dictionary");
    u64 db = o->done_bytes, dob = o->done_objs;
    MSG(void, d, "setObject:forKey:", cx_num_i((long)o->tot_bytes), (id)kFSOperationTotalBytesKey);
    MSG(void, d, "setObject:forKey:", cx_num_i((long)db), (id)kFSOperationBytesCompleteKey);
    MSG(void, d, "setObject:forKey:", cx_num_i((long)(o->tot_bytes - db)), (id)kFSOperationBytesRemainingKey);
    MSG(void, d, "setObject:forKey:", cx_num_i((long)o->tot_objs), (id)kFSOperationTotalObjectsKey);
    MSG(void, d, "setObject:forKey:", cx_num_i((long)dob), (id)kFSOperationObjectsCompleteKey);
    MSG(void, d, "setObject:forKey:", cx_num_i((long)(o->tot_objs - dob)), (id)kFSOperationObjectsRemainingKey);
    MSG(void, d, "setObject:forKey:", cx_num_i((long)o->tot_objs), (id)kFSOperationTotalUserVisibleObjectsKey);
    MSG(void, d, "setObject:forKey:", cx_num_i((long)dob), (id)kFSOperationUserVisibleObjectsCompleteKey);
    MSG(void, d, "setObject:forKey:", cx_num_i((long)(o->tot_objs - dob)), (id)kFSOperationUserVisibleObjectsRemainingKey);
    return d;
}
/* no run loop do cliente: entrega o estágio atual */
static void fo_perform(void *info) {
    fileop_t *o = info;
    if (!o->cb) return;
    fo_lock(o);
    u32 stage = o->stage;
    OSStatus err = o->err;
    char cur[1200];
    strlcpy(cur, o->cur, sizeof cur);
    fo_unlock(o);
    id d = fo_status_dict(o);
    if (o->path_api) ((FSPathFileOperationStatusProcPtr)o->cb)((id)o, cur, stage, err, d, o->ctx.info);
    else {
        FSRef r, *rp = 0;
        if (cur[0] && FSPathMakeRef((const u8 *)cur, &r, 0) == noErr) rp = &r;
        ((FSFileOperationStatusProcPtr)o->cb)((id)o, rp, stage, err, d, o->ctx.info);
    }
    if (stage == kFSOperationStageComplete) objc_release((id)o);     /* a referência que a thread levava */
}
static void fo_signal(fileop_t *o) {
    if (!o->src_rl) return;
    CFRunLoopSourceSignal(o->src_rl);
    for (int i = 0; i < o->nrl; i++) CFRunLoopWakeUp(o->rls[i]);
}
/* conta objetos e bytes da árvore (preflight) */
static void fo_measure(const char *p, u64 *objs, u64 *bytes, int depth) {
    fst_t st;
    if (lstat(p, &st)) return;
    (*objs)++;
    if ((fst_mode(&st) & 0170000) != 0040000 || depth > 64) {
        u64 sz;
        memcpy(&sz, st.raw + 96, 8);                                   /* st_size */
        *bytes += sz;
        return;
    }
    void *d = opendir(p);
    if (!d) return;
    void *e;
    char q[1200];
    while ((e = readdir(d))) {
        const char *n = (const char *)e + 21;                          /* d_name do struct dirent do macOS */
        if (!strcmp(n, ".") || !strcmp(n, "..")) continue;
        snprintf(q, sizeof q, "%s/%s", p, n);
        fo_measure(q, objs, bytes, depth + 1);
    }
    closedir(d);
}
static void *fo_thread(void *arg) {
    fileop_t *o = arg;
    char out[1200];
    OSStatus e = noErr;
    if (!(o->flags & 0x08)) {                                          /* kFSFileOperationSkipPreflight */
        u64 ob = 0, by = 0;
        fo_measure(o->src, &ob, &by, 0);
        fo_lock(o); o->tot_objs = ob; o->tot_bytes = by; o->stage = kFSOperationStagePreflighting; fo_unlock(o);
        fo_signal(o);
    }
    fo_lock(o); o->stage = kFSOperationStageRunning; strlcpy(o->cur, o->src, sizeof o->cur); fo_unlock(o);
    fo_signal(o);
    if (o->canceled) e = userCanceledErr;
    else if (o->kind == 0) e = copy_into(o->src, o->dst, o->name[0] ? o->name : 0, o->flags & 1, out, sizeof out);
    else if (o->kind == 1) e = move_into(o->src, o->dst, o->name[0] ? o->name : 0, o->flags & 1, o->flags & 4, out, sizeof out);
    else {
        char *t = 0;
        e = FSPathMoveObjectToTrashSync(o->src, &t, 0);
        strlcpy(out, t ? t : "", sizeof out);
        free(t);
    }
    fo_lock(o);
    if (!e) { o->done_objs = o->tot_objs; o->done_bytes = o->tot_bytes; strlcpy(o->cur, out, sizeof o->cur); }
    o->err = e;
    o->stage = kFSOperationStageComplete;
    o->busy = 0;
    fo_unlock(o);
    if (o->src_rl && o->cb) fo_signal(o);
    else objc_release((id)o);
    return 0;
}
id FSFileOperationCreate(void *alloc) {
    (void)alloc;
    if (!fo_c.isa) {
        cx_define_class(&fo_c, &fo_m, "__mOSFSFileOperation", cx_class_named("NSObject"), (u32)(sizeof(fileop_t) - 8));
        cx_add_method(&fo_c, "_cfTypeID", (void *)fo_tid);
        cx_add_method(&fo_c, "dealloc", (void *)fo_dealloc);
    }
    fileop_t *o = (fileop_t *)cx_alloc_instance(&fo_c);
    if (!o) return 0;
    rl_src_ctx_t c = {0};
    c.info = o;
    c.perform = fo_perform;
    o->src_rl = CFRunLoopSourceCreate(0, 0, &c);
    return (id)o;
}
OSStatus FSFileOperationScheduleWithRunLoop(id op, id rl, id mode) {
    fileop_t *o = fo_of(op);
    if (!o || !rl || !mode || !o->src_rl) return paramErr;
    if (o->nrl >= FO_NRL) return memFullErr;
    CFRunLoopAddSource(rl, o->src_rl, mode);
    o->rls[o->nrl] = objc_retain(rl);
    o->modes[o->nrl++] = objc_retain(mode);
    return noErr;
}
OSStatus FSFileOperationUnscheduleFromRunLoop(id op, id rl, id mode) {
    fileop_t *o = fo_of(op);
    if (!o || !rl || !mode) return paramErr;
    for (int i = 0; i < o->nrl; i++)
        if (o->rls[i] == rl && MSG(BOOL, o->modes[i], "isEqual:", mode)) {
            CFRunLoopRemoveSource(rl, o->src_rl, mode);
            objc_release(o->rls[i]); objc_release(o->modes[i]);
            o->rls[i] = o->rls[o->nrl - 1]; o->modes[i] = o->modes[o->nrl - 1];
            o->nrl--;
            return noErr;
        }
    return paramErr;
}
static OSStatus fo_start(fileop_t *o, int kind, int path_api, const char *src, const char *dst, id name, u32 flags, void *cb,
                         const fo_client_t *ctx) {
    if (!o || !src) return paramErr;
    if (o->started) return paramErr;                                  /* uma operação por objeto */
    char nm[768];
    int hn = name_of_str(name, nm, sizeof nm);
    if (hn < 0) return bdNamErr;
    o->kind = kind; o->path_api = path_api; o->flags = flags; o->cb = cb;
    strlcpy(o->src, src, sizeof o->src);
    strlcpy(o->dst, dst ? dst : "", sizeof o->dst);
    strlcpy(o->name, hn ? nm : "", sizeof o->name);
    if (ctx) {
        o->ctx = *ctx;
        if (o->ctx.retain && o->ctx.info) o->ctx.info = o->ctx.retain(o->ctx.info);
    }
    o->started = 1; o->busy = 1;
    objc_retain((id)o);                                                /* a thread leva uma referência */
    u64 th;
    if (pthread_create(&th, 0, fo_thread, o)) { o->busy = 0; o->started = 0; objc_release((id)o); return memFullErr; }
    pthread_detach((void *)th);
    return noErr;
}
static int ref_str(const FSRef *r, char *out, size_t cap) { return r && FSRefMakePath(r, (u8 *)out, (u32)cap) == noErr; }
OSStatus FSCopyObjectAsync(id op, const FSRef *source, const FSRef *destDir, id destName, u32 flags, FSFileOperationStatusProcPtr cb,
                           double interval, fo_client_t *ctx) {
    (void)interval;
    char s[1024], d[1024];
    if (!ref_str(source, s, sizeof s) || !ref_str(destDir, d, sizeof d)) return paramErr;
    return fo_start(fo_of(op), 0, 0, s, d, destName, flags, (void *)cb, ctx);
}
OSStatus FSMoveObjectAsync(id op, const FSRef *source, const FSRef *destDir, id destName, u32 flags, FSFileOperationStatusProcPtr cb,
                           double interval, fo_client_t *ctx) {
    (void)interval;
    char s[1024], d[1024];
    if (!ref_str(source, s, sizeof s) || !ref_str(destDir, d, sizeof d)) return paramErr;
    return fo_start(fo_of(op), 1, 0, s, d, destName, flags, (void *)cb, ctx);
}
OSStatus FSMoveObjectToTrashAsync(id op, const FSRef *source, u32 flags, FSFileOperationStatusProcPtr cb, double interval, fo_client_t *ctx) {
    (void)interval;
    char s[1024];
    if (!ref_str(source, s, sizeof s)) return paramErr;
    return fo_start(fo_of(op), 2, 0, s, 0, 0, flags, (void *)cb, ctx);
}
OSStatus FSPathCopyObjectAsync(id op, const char *src, const char *dstDir, id destName, u32 flags, FSPathFileOperationStatusProcPtr cb,
                               double interval, fo_client_t *ctx) {
    (void)interval;
    if (!dstDir) return paramErr;
    return fo_start(fo_of(op), 0, 1, src, dstDir, destName, flags, (void *)cb, ctx);
}
OSStatus FSPathMoveObjectAsync(id op, const char *src, const char *dstDir, id destName, u32 flags, FSPathFileOperationStatusProcPtr cb,
                               double interval, fo_client_t *ctx) {
    (void)interval;
    if (!dstDir) return paramErr;
    return fo_start(fo_of(op), 1, 1, src, dstDir, destName, flags, (void *)cb, ctx);
}
OSStatus FSPathMoveObjectToTrashAsync(id op, const char *src, u32 flags, FSPathFileOperationStatusProcPtr cb, double interval, fo_client_t *ctx) {
    (void)interval;
    return fo_start(fo_of(op), 2, 1, src, 0, 0, flags, (void *)cb, ctx);
}
/* cancelar: o que ainda não começou a copiar não começa; a cópia em curso (um copyfile só) vai até o fim */
OSStatus FSFileOperationCancel(id op) {
    fileop_t *o = fo_of(op);
    if (!o) return paramErr;
    o->canceled = 1;
    return noErr;
}
static OSStatus fo_status(fileop_t *o, char *cur, size_t cap, u32 *stage, OSStatus *error, id *dict, void **info) {
    if (!o) return paramErr;
    fo_lock(o);
    if (cur) strlcpy(cur, o->cur, cap);
    if (stage) *stage = o->stage;
    if (error) *error = o->err;
    fo_unlock(o);
    if (dict) *dict = objc_retain(fo_status_dict(o));               /* regra do Copy: o chamador solta */
    if (info) *info = o->ctx.info;
    return noErr;
}
OSStatus FSFileOperationCopyStatus(id op, FSRef *currentItem, u32 *stage, OSStatus *error, id *dict, void **info) {
    char cur[1200];
    OSStatus e = fo_status(fo_of(op), cur, sizeof cur, stage, error, dict, info);
    if (!e && currentItem && (!cur[0] || FSPathMakeRef((const u8 *)cur, currentItem, 0))) memset(currentItem, 0, sizeof *currentItem);
    return e;
}
OSStatus FSPathFileOperationCopyStatus(id op, char **currentItem, u32 *stage, OSStatus *error, id *dict, void **info) {
    char cur[1200];
    OSStatus e = fo_status(fo_of(op), cur, sizeof cur, stage, error, dict, info);
    if (!e && currentItem) *currentItem = cur[0] ? strdup(cur) : 0;
    return e;
}

/* ======================================================================== FSFileSecurity */
#define FSEC_TYPEID 0x3F5
enum { FS_OWNER = 1, FS_GROUP = 2, FS_MODE = 4, FS_OUUID = 8, FS_GUUID = 16, FS_ACL = 32 };
typedef struct { cx_class_t *isa; u32 set, owner, group; u16 mode; u8 ouuid[16], guuid[16]; void *acl; } fsec_t;
static cx_class_t fsec_c, fsec_m;
static u64 fsec_tid(id self, SEL s) { (void)self; (void)s; return FSEC_TYPEID; }
static void fsec_dealloc(id self, SEL s) { (void)s; fsec_t *f = (fsec_t *)self; if (f->acl) acl_free(f->acl); cx_object_free(self); }
static fsec_t *fsec_of(id p) { return p && fsec_c.isa && object_getClass(p) == &fsec_c ? (fsec_t *)p : 0; }
u64 FSFileSecurityGetTypeID(void) { return FSEC_TYPEID; }
id FSFileSecurityCreate(void *alloc) {
    (void)alloc;
    if (!fsec_c.isa) {
        cx_define_class(&fsec_c, &fsec_m, "__mOSFSFileSecurity", cx_class_named("NSObject"), (u32)(sizeof(fsec_t) - 8));
        cx_add_method(&fsec_c, "_cfTypeID", (void *)fsec_tid);
        cx_add_method(&fsec_c, "dealloc", (void *)fsec_dealloc);
    }
    return cx_alloc_instance(&fsec_c);
}
#pragma pack(push, 2)
typedef struct { u32 userID, groupID; u8 reserved1, userAccess; u16 mode; void *fileSec; } FSPermissionInfo;
#pragma pack(pop)
_Static_assert(sizeof(FSPermissionInfo) == 20, "FSPermissionInfo");
id FSFileSecurityCreateWithFSPermissionInfo(void *alloc, const FSPermissionInfo *pi) {
    id o = FSFileSecurityCreate(alloc);
    fsec_t *f = fsec_of(o);
    if (!f || !pi) return o;
    f->owner = pi->userID; f->group = pi->groupID; f->mode = pi->mode;
    f->set = FS_OWNER | FS_GROUP | FS_MODE;
    fsec_t *src = fsec_of((id)pi->fileSec);                            /* a ACL vem do fileSec do bloco, se houver */
    if (src && (src->set & FS_ACL) && src->acl) { f->acl = acl_dup(src->acl); f->set |= FS_ACL; }
    return o;
}
id FSFileSecurityRefCreateCopy(void *alloc, id fileSec) {
    fsec_t *s = fsec_of(fileSec);
    if (!s) return 0;
    id o = FSFileSecurityCreate(alloc);
    fsec_t *f = fsec_of(o);
    if (!f) return o;
    f->set = s->set; f->owner = s->owner; f->group = s->group; f->mode = s->mode;
    memcpy(f->ouuid, s->ouuid, 16); memcpy(f->guuid, s->guuid, 16);
    if (s->acl) f->acl = acl_dup(s->acl);
    return o;
}
OSStatus FSFileSecurityGetOwner(id fs, u32 *v) { fsec_t *f = fsec_of(fs); if (!f || !v) return paramErr; if (!(f->set & FS_OWNER)) return errFSPropertyNotValid; *v = f->owner; return noErr; }
OSStatus FSFileSecuritySetOwner(id fs, u32 v) { fsec_t *f = fsec_of(fs); if (!f) return paramErr; f->owner = v; f->set |= FS_OWNER; return noErr; }
OSStatus FSFileSecurityGetGroup(id fs, u32 *v) { fsec_t *f = fsec_of(fs); if (!f || !v) return paramErr; if (!(f->set & FS_GROUP)) return errFSPropertyNotValid; *v = f->group; return noErr; }
OSStatus FSFileSecuritySetGroup(id fs, u32 v) { fsec_t *f = fsec_of(fs); if (!f) return paramErr; f->group = v; f->set |= FS_GROUP; return noErr; }
OSStatus FSFileSecurityGetMode(id fs, u16 *v) { fsec_t *f = fsec_of(fs); if (!f || !v) return paramErr; if (!(f->set & FS_MODE)) return errFSPropertyNotValid; *v = f->mode; return noErr; }
OSStatus FSFileSecuritySetMode(id fs, u16 v) { fsec_t *f = fsec_of(fs); if (!f) return paramErr; f->mode = v; f->set |= FS_MODE; return noErr; }
OSStatus FSFileSecurityGetOwnerUUID(id fs, CFUUIDBytes *v) {
    fsec_t *f = fsec_of(fs);
    if (!f || !v) return paramErr;
    if (f->set & FS_OUUID) { memcpy(v->b, f->ouuid, 16); return noErr; }
    return errFSPropertyNotValid;
}
OSStatus FSFileSecuritySetOwnerUUID(id fs, const CFUUIDBytes *v) {
    fsec_t *f = fsec_of(fs);
    if (!f) return paramErr;
    if (!v) { f->set &= ~(u32)FS_OUUID; return noErr; }                 /* NULL apaga a propriedade */
    memcpy(f->ouuid, v->b, 16); f->set |= FS_OUUID;
    return noErr;
}
OSStatus FSFileSecurityGetGroupUUID(id fs, CFUUIDBytes *v) {
    fsec_t *f = fsec_of(fs);
    if (!f || !v) return paramErr;
    if (f->set & FS_GUUID) { memcpy(v->b, f->guuid, 16); return noErr; }
    return errFSPropertyNotValid;
}
OSStatus FSFileSecuritySetGroupUUID(id fs, const CFUUIDBytes *v) {
    fsec_t *f = fsec_of(fs);
    if (!f) return paramErr;
    if (!v) { f->set &= ~(u32)FS_GUUID; return noErr; }
    memcpy(f->guuid, v->b, 16); f->set |= FS_GUUID;
    return noErr;
}
/* Copy: o chamador solta com acl_free */
OSStatus FSFileSecurityCopyAccessControlList(id fs, void **acl) {
    fsec_t *f = fsec_of(fs);
    if (!f || !acl) return paramErr;
    if (!(f->set & FS_ACL) || !f->acl) { *acl = 0; return errFSPropertyNotValid; }
    *acl = acl_dup(f->acl);
    return *acl ? noErr : memFullErr;
}
OSStatus FSFileSecuritySetAccessControlList(id fs, void *acl) {
    fsec_t *f = fsec_of(fs);
    if (!f) return paramErr;
    if (f->acl) { acl_free(f->acl); f->acl = 0; }
    if (!acl) { f->set &= ~(u32)FS_ACL; return noErr; }                 /* NULL tira a ACL */
    f->acl = acl_dup(acl);
    if (!f->acl) return memFullErr;
    f->set |= FS_ACL;
    return noErr;
}

/* ======================================================================== volumes */
/* struct statfs do macOS (64 bits): f_mntonname em 88 e f_mntfromname em 1112 */
typedef struct { u8 b[2168]; } mstatfs_t;
static int vol_root(FSVolumeRefNum vref, char *out, size_t cap) {
    FSRef root;
    if (FSGetVolumeInfo(vref, 0, 0, 0, 0, 0, &root)) return -1;
    return FSRefMakePath(&root, (u8 *)out, (u32)cap) ? -1 : 0;
}
OSStatus FSFlushVolume(FSVolumeRefNum vRefNum) {
    char p[1024];
    if (vol_root(vRefNum, p, sizeof p)) return nsvErr;
    sync();                                                            /* o mOS grava os caches de todos os volumes juntos */
    return noErr;
}
OSStatus FSCopyURLForVolume(FSVolumeRefNum vRefNum, id *url) {
    char p[1024];
    if (!url) return paramErr;
    *url = 0;
    if (vol_root(vRefNum, p, sizeof p)) return nsvErr;
    *url = CFURLCreateFromFileSystemRepresentation(0, (const u8 *)p, (long)strlen(p), 1);
    return *url ? noErr : memFullErr;
}
/* ID do disco = nome BSD do dispositivo (disk0s2), como no macOS */
static int vol_bsd(FSVolumeRefNum vref, char *out, size_t cap) {
    char p[1024];
    mstatfs_t s;
    if (vol_root(vref, p, sizeof p) || statfs(p, &s)) return -1;
    const char *from = (const char *)s.b + 1112;
    if (strncmp(from, "/dev/", 5)) return -1;                         /* imagem ou volume virtual: sem disco BSD */
    return strlcpy(out, from + 5, cap) < cap ? 0 : -1;
}
OSStatus FSCopyDiskIDForVolume(FSVolumeRefNum vRefNum, id *diskID) {
    char b[128];
    if (!diskID) return paramErr;
    *diskID = 0;
    if (vol_bsd(vRefNum, b, sizeof b)) return nsvErr;
    *diskID = objc_retain(cx_str(b));
    return noErr;
}
OSStatus FSCopyDADiskForVolume(FSVolumeRefNum vRefNum, id *disk) {
    char b[128];
    if (!disk) return paramErr;
    *disk = 0;
    if (vol_bsd(vRefNum, b, sizeof b)) return nsvErr;
    id s = DASessionCreate(0);
    *disk = DADiskCreateFromBSDName(0, s, b);
    if (s) CFRelease(s);
    return *disk ? noErr : nsvErr;
}
static OSStatus vol_for_bsd(const char *name, FSVolumeRefNum *v) {
    if (!name || !v) return paramErr;
    if (!strncmp(name, "/dev/", 5)) name += 5;
    for (ItemCount i = 1; i < 64; i++) {
        FSVolumeRefNum act = 0;
        if (FSGetVolumeInfo(0, i, &act, 0, 0, 0, 0)) break;
        char b[128];
        if (!vol_bsd(act, b, sizeof b) && !strcmp(b, name)) { *v = act; return noErr; }
    }
    return nsvErr;
}
OSStatus FSGetVolumeForDiskID(id diskID, FSVolumeRefNum *vRefNum) { return diskID ? vol_for_bsd(cx_cstr(diskID), vRefNum) : paramErr; }
OSStatus FSGetVolumeForDADisk(id disk, FSVolumeRefNum *vRefNum) { return disk ? vol_for_bsd(DADiskGetBSDName(disk), vRefNum) : paramErr; }
/* FSVolumeInfo: só a Finder Info (32 bytes em 92) é gravável aqui; datas e flags do volume ficam com o kernel */
#define kFSVolInfoFinderInfo 0x0800
OSErr FSSetVolumeInfo(FSVolumeRefNum volume, u32 whichInfo, const void *info) {
    char p[1024];
    if (!info) return paramErr;
    if (vol_root(volume, p, sizeof p)) return nsvErr;
    if (whichInfo & ~(u32)kFSVolInfoFinderInfo) return errFSOperationNotSupported;
    if ((whichInfo & kFSVolInfoFinderInfo) && setxattr(p, "com.apple.FinderInfo", (const u8 *)info + 92, 32, 0, 0)) return (OSErr)os_err();
    return noErr;
}
/* VolumeMountInfo só existe para volumes de servidor (AppleShare); o mOS não monta nenhum */
OSStatus FSGetVolumeMountInfoSize(FSVolumeRefNum volume, ByteCount *size) {
    char p[1024];
    if (!size) return paramErr;
    *size = 0;
    return vol_root(volume, p, sizeof p) ? nsvErr : wrgVolTypErr;
}
OSStatus FSGetVolumeMountInfo(FSVolumeRefNum volume, u8 *buffer, ByteCount bufferSize, ByteCount *actualSize) {
    (void)buffer; (void)bufferSize;
    char p[1024];
    if (actualSize) *actualSize = 0;
    return vol_root(volume, p, sizeof p) ? nsvErr : wrgVolTypErr;
}
OSStatus FSVolumeMount(u8 *buffer, FSVolumeRefNum *mountedVolume) { (void)buffer; if (mountedVolume) *mountedVolume = 0; return paramErr; }
/* desmontar: o mesmo caminho do DADiskUnmount (SYS_IMGDETACH); o volume de boot está sempre ocupado */
OSStatus FSUnmountVolumeSync(FSVolumeRefNum vRefNum, u32 flags, int *dissenter) {
    (void)flags;
    char p[1024];
    if (dissenter) *dissenter = 0;
    if (vol_root(vRefNum, p, sizeof p)) return nsvErr;
    if (!strcmp(p, "/")) return fBsyErr;
    if (SYS1(SYS_IMGDETACH, p) < 0) return fBsyErr;
    return noErr;
}
OSStatus FSEjectVolumeSync(FSVolumeRefNum vRefNum, u32 flags, int *dissenter);   /* cs_ls_legacy.c */
/* montar disco local: no mOS o kernel monta discos e imagens sozinho; um disco que o processo vê já está montado */
OSStatus FSMountLocalVolumeSync(id diskID, id mountDir, FSVolumeRefNum *mounted, u32 flags) {
    (void)mountDir; (void)flags;
    if (!diskID) return paramErr;
    FSVolumeRefNum v = 0;
    OSStatus e = FSGetVolumeForDiskID(diskID, &v);
    if (mounted) *mounted = e ? 0 : v;
    return e ? nsDrvErr : noErr;
}
/* volume de servidor (afp://, smb://, nfs://): o mOS não tem cliente desses protocolos */
OSStatus FSMountServerVolumeSync(id url, id mountDir, id user, id password, FSVolumeRefNum *mounted, u32 flags) {
    (void)mountDir; (void)user; (void)password; (void)flags;
    if (mounted) *mounted = 0;
    return url ? errFSOperationNotSupported : paramErr;
}

/* ---- operações de volume assíncronas: o trabalho é síncrono, o aviso vai pelo run loop pedido */
enum { kAsyncMountComplete = 1, kAsyncUnmountComplete = 1, kAsyncEjectComplete = 1, kAsyncInProgress = 0 };
typedef struct {
    u32 magic;
    int kind;                                       /* 1 montar, 2 desmontar, 3 ejetar */
    volatile u32 status;
    OSStatus err;
    FSVolumeRefNum vref;
    int dissenter;
    void *client, *cb;
    id src, rl, mode;
} volop_t;
#define VOLOP_MAGIC 0x766f6c6fu
static volop_t *volop_of(void *p) { volop_t *v = p; return v && v->magic == VOLOP_MAGIC ? v : 0; }
OSStatus FSCreateVolumeOperation(void **volumeOp) {
    if (!volumeOp) return paramErr;
    volop_t *v = calloc(1, sizeof *v);
    if (!v) return memFullErr;
    v->magic = VOLOP_MAGIC;
    *volumeOp = v;
    return noErr;
}
static void volop_unhook(volop_t *v) {
    if (!v->src) return;
    CFRunLoopRemoveSource(v->rl, v->src, v->mode);
    CFRunLoopSourceInvalidate(v->src);
    CFRelease(v->src);
    objc_release(v->rl); objc_release(v->mode);
    v->src = v->rl = v->mode = 0;
}
OSStatus FSDisposeVolumeOperation(void *volumeOp) {
    volop_t *v = volop_of(volumeOp);
    if (!v) return paramErr;
    volop_unhook(v);
    v->magic = 0;
    free(v);
    return noErr;
}
/* a operação já terminou quando a função assíncrona volta: só falta o aviso, que cancelar suprime */
OSStatus FSCancelVolumeOperation(void *volumeOp) {
    volop_t *v = volop_of(volumeOp);
    if (!v) return paramErr;
    v->cb = 0;
    volop_unhook(v);
    return noErr;
}
static void volop_perform(void *info) {
    volop_t *v = info;
    void *cb = v->cb;
    v->cb = 0;
    if (!cb) return;
    if (v->kind == 1) ((FSVolumeMountProcPtr)cb)(v, v->client, v->err, v->vref);
    else ((FSVolumeUnmountProcPtr)cb)(v, v->client, v->err, v->vref, v->dissenter);
}
static OSStatus volop_post(volop_t *v, id rl, id mode) {
    if (!v->cb) return noErr;
    if (!rl) rl = CFRunLoopGetCurrent();
    if (!mode) mode = (id)kCFRunLoopDefaultMode;
    rl_src_ctx_t c = {0};
    c.info = v;
    c.perform = volop_perform;
    volop_unhook(v);
    v->src = CFRunLoopSourceCreate(0, 0, &c);
    if (!v->src) return memFullErr;
    v->rl = objc_retain(rl); v->mode = objc_retain(mode);
    CFRunLoopAddSource(rl, v->src, mode);
    CFRunLoopSourceSignal(v->src);
    CFRunLoopWakeUp(rl);
    return noErr;
}
OSStatus FSUnmountVolumeAsync(FSVolumeRefNum vRefNum, u32 flags, void *volumeOp, void *clientData, FSVolumeUnmountProcPtr cb, id rl, id mode) {
    volop_t *v = volop_of(volumeOp);
    if (!v) return paramErr;
    v->kind = 2; v->client = clientData; v->cb = (void *)cb; v->vref = vRefNum;
    v->err = FSUnmountVolumeSync(vRefNum, flags, &v->dissenter);
    v->status = kAsyncUnmountComplete;
    return volop_post(v, rl, mode);
}
OSStatus FSEjectVolumeAsync(FSVolumeRefNum vRefNum, u32 flags, void *volumeOp, void *clientData, FSVolumeEjectProcPtr cb, id rl, id mode) {
    volop_t *v = volop_of(volumeOp);
    if (!v) return paramErr;
    v->kind = 3; v->client = clientData; v->cb = (void *)cb; v->vref = vRefNum;
    v->err = FSEjectVolumeSync(vRefNum, flags, &v->dissenter);
    v->status = kAsyncEjectComplete;
    return volop_post(v, rl, mode);
}
OSStatus FSMountLocalVolumeAsync(id diskID, id mountDir, void *volumeOp, void *clientData, u32 flags, FSVolumeMountProcPtr cb, id rl, id mode) {
    volop_t *v = volop_of(volumeOp);
    if (!v) return paramErr;
    v->kind = 1; v->client = clientData; v->cb = (void *)cb;
    v->err = FSMountLocalVolumeSync(diskID, mountDir, &v->vref, flags);
    v->status = kAsyncMountComplete;
    return volop_post(v, rl, mode);
}
OSStatus FSMountServerVolumeAsync(id url, id mountDir, id user, id password, void *volumeOp, void *clientData, u32 flags, FSVolumeMountProcPtr cb,
                                  id rl, id mode) {
    volop_t *v = volop_of(volumeOp);
    if (!v) return paramErr;
    v->kind = 1; v->client = clientData; v->cb = (void *)cb;
    v->err = FSMountServerVolumeSync(url, mountDir, user, password, &v->vref, flags);
    v->status = kAsyncMountComplete;
    return volop_post(v, rl, mode);
}
OSStatus FSGetAsyncMountStatus(void *volumeOp, u32 *status, OSStatus *err, FSVolumeRefNum *vref, void **clientData) {
    volop_t *v = volop_of(volumeOp);
    if (!v || v->kind != 1) return paramErr;
    if (status) *status = v->status;
    if (err) *err = v->err;
    if (vref) *vref = v->vref;
    if (clientData) *clientData = v->client;
    return noErr;
}
static OSStatus volop_unmount_status(volop_t *v, int kind, u32 *status, OSStatus *err, FSVolumeRefNum *vref, int *dissenter, void **clientData) {
    if (!v || v->kind != kind) return paramErr;
    if (status) *status = v->status;
    if (err) *err = v->err;
    if (vref) *vref = v->vref;
    if (dissenter) *dissenter = v->dissenter;
    if (clientData) *clientData = v->client;
    return noErr;
}
OSStatus FSGetAsyncUnmountStatus(void *volumeOp, u32 *status, OSStatus *err, FSVolumeRefNum *vref, int *dissenter, void **clientData) {
    return volop_unmount_status(volop_of(volumeOp), 2, status, err, vref, dissenter, clientData);
}
OSStatus FSGetAsyncEjectStatus(void *volumeOp, u32 *status, OSStatus *err, FSVolumeRefNum *vref, int *dissenter, void **clientData) {
    return volop_unmount_status(volop_of(volumeOp), 3, status, err, vref, dissenter, clientData);
}

/* ======================================================================== FNSubscribe (por cima do FSEvents) */
#define kFNDirectoryModifiedMessage 1
typedef struct { long version; void *info; void *retain, *release, *copyDescription; } fse_ctx_t;
typedef struct { u32 magic; void *stream; FNSubscriptionProcPtr cb; void *refcon; char path[1024]; } fnsub_t;
#define FNSUB_MAGIC 0x666e7362u
static void fn_event(void *stream, void *info, unsigned long n, void *paths, const u32 *flags, const u64 *ids) {
    (void)stream; (void)paths; (void)flags; (void)ids;
    fnsub_t *s = info;
    if (n && s && s->magic == FNSUB_MAGIC && s->cb) s->cb(kFNDirectoryModifiedMessage, 0, s->refcon, s);
}
OSStatus FNSubscribeByPath(const u8 *directoryPath, FNSubscriptionProcPtr callback, void *refcon, u32 flags, void **subscription) {
    (void)flags;
    if (!directoryPath || !callback || !subscription) return paramErr;
    *subscription = 0;
    fst_t st;
    if (stat((const char *)directoryPath, &st)) return fnfErr;
    if ((fst_mode(&st) & 0170000) != 0040000) return -1407;           /* errFSNotAFolder */
    fnsub_t *s = calloc(1, sizeof *s);
    if (!s) return memFullErr;
    s->magic = FNSUB_MAGIC; s->cb = callback; s->refcon = refcon;
    strlcpy(s->path, (const char *)directoryPath, sizeof s->path);
    id arr = MSG(id, (id)cx_class_named("NSArray"), "arrayWithObject:", cx_str(s->path));
    fse_ctx_t c = {0, s, 0, 0, 0};
    /* o aviso vem no run loop da thread que assinou, com um atraso curto para juntar mudanças em série */
    s->stream = FSEventStreamCreate(0, (void *)fn_event, &c, arr, 0xFFFFFFFFFFFFFFFFull, 0.3, 0);
    if (!s->stream) { free(s); return memFullErr; }
    FSEventStreamScheduleWithRunLoop(s->stream, CFRunLoopGetCurrent(), (id)kCFRunLoopDefaultMode);
    if (!FSEventStreamStart(s->stream)) { FSEventStreamInvalidate(s->stream); FSEventStreamRelease(s->stream); free(s); return ioErr; }
    *subscription = s;
    return noErr;
}
OSStatus FNSubscribe(const FSRef *directoryRef, FNSubscriptionProcPtr callback, void *refcon, u32 flags, void **subscription) {
    char p[1024];
    if (!directoryRef) return paramErr;
    if (FSRefMakePath(directoryRef, (u8 *)p, sizeof p)) return errFSBadFSRef;
    return FNSubscribeByPath((const u8 *)p, callback, refcon, flags, subscription);
}
OSStatus FNUnsubscribe(void *subscription) {
    fnsub_t *s = subscription;
    if (!s || s->magic != FNSUB_MAGIC) return paramErr;
    FSEventStreamStop(s->stream);
    FSEventStreamInvalidate(s->stream);
    FSEventStreamRelease(s->stream);
    s->magic = 0;
    free(s);
    return noErr;
}
OSStatus FNGetDirectoryForSubscription(void *subscription, FSRef *ref) {
    fnsub_t *s = subscription;
    if (!s || s->magic != FNSUB_MAGIC || !ref) return paramErr;
    return FSPathMakeRef((const u8 *)s->path, ref, 0);
}
