/*
 * mOS libSystem — funções C da Foundation (NSZone.h, NSObject.h, NSDebug.h, NSRange.h, NSJavaSetup.h) que o SDK
 * publica e o libSystem ainda não exportava:
 *  - memória: NSAllocateMemoryPages/NSDeallocateMemoryPages (páginas anônimas zeradas por mmap),
 *    NSRealMemoryAvailable (o -physicalMemory do NSProcessInfo), NSAllocateCollectable/NSReallocateCollectable e
 *    as variantes Scanned/ObjectArray (sem coletor de lixo: malloc zerado e realloc, como no macOS desde o 10.8);
 *  - zonas: NSCreateZone (descritor próprio, a memória continua no malloc, como na Foundation moderna),
 *    NSRecycleZone, NSSetZoneName (lido de volta por NSZoneName, em corpus2.c), NSZoneReallyFree;
 *  - objetos: NSDeallocateObject, NSCopyObject (cópia bit a bit da instância, sem retain das ivars, como o
 *    original), NSIncrementExtraRefCount/NSDecrementExtraRefCountWasZero/NSExtraRefCount sobre a contagem do
 *    runtime (objc.c), NSClassFromObject, NSIsFreedObject (zumbi do NSZombieEnabled);
 *  - pilha: NSCountFrames, NSFrameAddress, NSReturnAddress (cadeia de rbp, com limite e alinhamento conferidos:
 *    um quadro inválido devolve NULL em vez de cair);
 *  - autorelease: NSPushAutoreleasePool/NSPopAutoreleasePool/NSAutoreleaseObject sobre o pool do runtime;
 *  - NSIntersectsRange, NSStringFromBOOL/NSBOOLFromString;
 *  - Java: a ponte Cocoa-Java saiu no 10.5 e o mOS não tem JVM. As funções que leem o Info.plist respondem pela
 *    chave (NSJavaNeeded, NSJavaPath), as que carregariam a JVM ou classes devolvem nil (e *vm = nil), que é o
 *    que a Foundation fazia quando a JVM não subia.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void cx_object_free(id o);
i32 cx_retain_count(id o);
u64 class_getInstanceSize(cx_class_t *c);
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *m);
void *mmap(void *a, size_t n, int prot, int flags, int fd, long off);
int munmap(void *addr, size_t len);
void *NSDefaultMallocZone(void);
u64 NSRoundUpToMultipleOfPageSize(u64 n);
extern u8 NSZombieEnabled;

static id cls(const char *n) { return (id)cx_class_named(n); }

/* ---------------------------------------------------------------- memória */
void *NSAllocateMemoryPages(u64 bytes) {
    if (!bytes) return 0;
    void *p = mmap(0, NSRoundUpToMultipleOfPageSize(bytes), 3, 0x1002, -1, 0);   /* PROT_READ|WRITE, MAP_ANON|PRIVATE */
    return p == (void *)-1 ? 0 : p;
}
void NSDeallocateMemoryPages(void *ptr, u64 bytes) { if (ptr && bytes) munmap(ptr, NSRoundUpToMultipleOfPageSize(bytes)); }
u64 NSRealMemoryAvailable(void) {
    id pi = MSG0(id, cls("NSProcessInfo"), "processInfo");
    return pi ? MSG0(u64, pi, "physicalMemory") : 0;
}
/* NSScannedOption (1) e NSCollectorDisabledOption (2) só valiam com o coletor de lixo; a memória sai zerada */
void *NSAllocateCollectable(u64 size, u64 options) { (void)options; return calloc(1, size ? size : 1); }
void *NSReallocateCollectable(void *ptr, u64 size, u64 options) { (void)options; return realloc(ptr, size); }
void *NSAllocateScannedUncollectable(u64 size) { return calloc(1, size ? size : 1); }
void *NSReallocateScannedUncollectable(void *ptr, u64 size) { return realloc(ptr, size); }
void *NSAllocateObjectArray(u64 count) { return calloc(count ? count : 1, sizeof(id)); }
void *NSReallocateObjectArray(void *ptr, u64 count) { return realloc(ptr, (count ? count : 1) * sizeof(id)); }
void NSFreeObjectArray(void *ptr) { free(ptr); }
void NSZoneReallyFree(void *zone, void *ptr) { (void)zone; free(ptr); }

/* ---------------------------------------------------------------- zonas */
#define ZONE_MAGIC 0x4E535A4Fu   /* "NSZO" */
typedef struct { void *reserved[8]; u32 magic; u32 can_free; u64 start, gran; id name; } nszone_t;
void *NSCreateZone(u64 startSize, u64 granularity, BOOL canFree) {
    nszone_t *z = calloc(1, sizeof *z);
    if (!z) return 0;
    z->magic = ZONE_MAGIC; z->can_free = canFree; z->start = startSize; z->gran = granularity;
    return z;
}
/* NSRecycleZone: a memória alocada "na zona" já é do malloc (NSZoneMalloc ignora a zona), então só o descritor
 * some; a zona padrão nunca é reciclada */
void NSRecycleZone(void *zone) {
    nszone_t *z = zone;
    if (!z || zone == NSDefaultMallocZone() || z->magic != ZONE_MAGIC) return;
    if (z->name) objc_release(z->name);
    z->magic = 0;
    free(z);
}
void NSSetZoneName(void *zone, id name) {
    nszone_t *z = zone;
    if (!z || z->magic != ZONE_MAGIC) return;
    id c = name ? MSG0(id, name, "copy") : 0;
    if (z->name) objc_release(z->name);
    z->name = c;
}
/* para NSZoneName (corpus2.c): o nome posto por NSSetZoneName, ou 0 (o chamador devolve "default") */
id cx_nszone_name(void *zone) {
    nszone_t *z = zone;
    return z && zone != NSDefaultMallocZone() && z->magic == ZONE_MAGIC ? z->name : 0;
}

/* ---------------------------------------------------------------- objetos */
void NSDeallocateObject(id o) { if (o) cx_object_free(o); }
id NSCopyObject(id o, u64 extraBytes, void *zone) {
    (void)extraBytes; (void)zone;
    if (!o) return 0;
    cx_class_t *k = o->isa;
    id c = cx_alloc_instance(k);
    u64 sz = class_getInstanceSize(k);
    if (c && sz > sizeof(void *)) memcpy((u8 *)c + sizeof(void *), (u8 *)o + sizeof(void *), sz - sizeof(void *));
    return c;
}
void NSIncrementExtraRefCount(id o) { if (o) objc_retain(o); }
/* YES quando não havia referência extra (o chamador vai desalocar); senão tira uma e devolve NO */
BOOL NSDecrementExtraRefCountWasZero(id o) {
    if (!o) return NO;
    if (cx_retain_count(o) <= 1) return YES;
    objc_release(o);
    return NO;
}
u64 NSExtraRefCount(id o) { i32 n = o ? cx_retain_count(o) : 0; return n > 1 ? (u64)(n - 1) : 0; }
cx_class_t *NSClassFromObject(id o) { return o ? o->isa : 0; }
/* com NSZombieEnabled o -dealloc troca a classe por _NSZombie_<classe> */
BOOL NSIsFreedObject(id o) {
    if (!o || !NSZombieEnabled) return NO;
    const char *n = cx_class_name(o->isa);
    return n && !strncmp(n, "_NSZombie_", 10);
}

/* ---------------------------------------------------------------- pilha (cadeia de rbp) */
static void **frame_at(u64 depth) {
    void **fp = (void **)__builtin_frame_address(0);
    fp = fp ? (void **)fp[0] : 0;   /* pula o quadro desta função: o 0 é o de quem chamou NSFrameAddress */
    for (u64 i = 0; fp; i++) {
        if (i == depth) return fp;
        void **next = (void **)fp[0];
        if (!next || ((u64)next & 7) || next <= fp || (u64)(next - fp) > (8u << 20) / sizeof(void *)) return 0;
        fp = next;
    }
    return 0;
}
void *NSFrameAddress(u64 frame) { void **fp = frame_at(frame); return fp ? (void *)fp : 0; }
void *NSReturnAddress(u64 frame) { void **fp = frame_at(frame); return fp ? fp[1] : 0; }
u64 NSCountFrames(void) {
    u64 n = 0;
    while (frame_at(n)) n++;
    return n;
}

/* ---------------------------------------------------------------- autorelease */
void *NSPushAutoreleasePool(u64 capacity) { (void)capacity; return objc_autoreleasePoolPush(); }
void NSPopAutoreleasePool(void *token) { objc_autoreleasePoolPop(token); }
id NSAutoreleaseObject(id o) { return o ? objc_autorelease(o) : 0; }

/* ---------------------------------------------------------------- intervalos e BOOL */
typedef struct { u64 location, length; } nsrange_t;
BOOL NSIntersectsRange(nsrange_t a, nsrange_t b) {
    if (!a.length || !b.length) return NO;
    u64 ea = a.location + a.length, eb = b.location + b.length;
    return a.location < eb && b.location < ea;
}
id NSStringFromBOOL(BOOL b) { return cx_str(b ? "YES" : "NO"); }
BOOL NSBOOLFromString(id s) { return s && cx_is_str(s) ? MSG0(BOOL, s, "boolValue") : NO; }

/* ---------------------------------------------------------------- Java (NSJavaSetup.h) */
static id plist_get(id plist, const char *k) { return plist ? MSG(id, plist, "objectForKey:", cx_str(k)) : 0; }
BOOL NSJavaNeedsVirtualMachine(id plist) { id v = plist_get(plist, "NSJavaNeeded"); return v && MSG0(BOOL, v, "boolValue"); }
BOOL NSJavaProvidesClasses(id plist) {
    id p = plist_get(plist, "NSJavaPath");
    return p && MSG0(u64, p, "count") > 0;
}
BOOL NSJavaNeedsToLoadClasses(id plist) { return NSJavaNeedsVirtualMachine(plist) && NSJavaProvidesClasses(plist); }
/* sem JVM: nada a carregar, nada a devolver */
id NSJavaSetup(id plist) { (void)plist; return 0; }
id NSJavaSetupVirtualMachine(void) { return 0; }
id NSJavaClassesFromPath(id path, id wanted, BOOL usesyscl, id *vm) { (void)path; (void)wanted; (void)usesyscl; if (vm) *vm = 0; return 0; }
id NSJavaClassesForBundle(id bundle, BOOL usesyscl, id *vm) { (void)bundle; (void)usesyscl; if (vm) *vm = 0; return 0; }
id NSJavaObjectNamedInPath(id name, id path) { (void)name; (void)path; return 0; }

/* ---------------------------------------------------------------- Swift */
/* o overlay Swift da Foundation força o carregamento por este símbolo (como os __swift_FORCE_LOAD_$_swiftX) */
char cx_swift_force_load_foundation __asm__("_swift_FORCE_LOAD_$_Foundation") = 0;
