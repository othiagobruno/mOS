/*
 * mOS libSystem — Component Manager do Carbon (CarbonCore/Components.h).
 *
 * Dois tipos de componente na mesma lista: os que o app registra (RegisterComponent, com a rotina de entrada que
 * recebe ComponentParameters) e as unidades de áudio do sistema (AudioComponent de coreaudio.c). Como no macOS
 * atual, Component e AudioComponent são o mesmo objeto para áudio: OpenAComponent de uma unidade devolve a
 * AudioComponentInstance, que o app passa direto a AudioUnitSetProperty e companhia.
 * Instância de componente registrado: a rotina recebe Open (-1) ao abrir, Close (-2) ao fechar, e o app conversa com
 * ela por CallComponentDispatch. Layout de ComponentParameters no 64 bits: flags u8, paramSize u8, what s16, 4 bytes
 * de preenchimento, params[] de long; a instância vem depois dos parâmetros (params[paramSize / 8]).
 */
#include "foundation.h"
#include "libc.h"

typedef int OSStatus;
typedef short OSErr;
typedef long ComponentResult;
typedef char **Handle;
typedef struct { u32 componentType, componentSubType, componentManufacturer, componentFlags, componentFlagsMask; } cdesc_t;
typedef struct { u8 flags, paramSize; i16 what; u32 padding; long params[]; } cparams_t;
typedef ComponentResult (*croutine_t)(cparams_t *p, Handle storage);
Handle NewHandle(long size);
void DisposeHandle(Handle h);
void SetHandleSize(Handle h, long size);
void *AudioComponentFindNext(void *after, const cdesc_t *d);
OSStatus AudioComponentGetDescription(void *c, cdesc_t *out);
OSStatus AudioComponentCopyName(void *c, id *out);
OSStatus AudioComponentGetVersion(void *c, u32 *v);
OSStatus AudioComponentInstanceNew(void *c, void **out);
OSStatus AudioComponentInstanceDispose(void *u);
void *AudioComponentInstanceGetComponent(void *u);
id objc_retain(id o);
void objc_release(id o);

enum { noErr = 0, paramErr = -50, memFullErr = -108, invalidComponentID = -3000, validInstancesExist = -3001,
       componentNotCaptured = -3002 };
#define badComponentInstance ((ComponentResult)(int)0x80008001)
#define badComponentSelector ((ComponentResult)(int)0x80008002)
enum { kComponentOpenSelect = -1, kComponentCloseSelect = -2, kComponentCanDoSelect = -3, kComponentVersionSelect = -4,
       kComponentRegisterSelect = -5, kComponentTargetSelect = -6, kComponentUnregisterSelect = -7 };
#define cmpWantsRegisterMessage 0x80000000u
#define cmpIsMissing 0x20000000u

typedef struct comp {
    struct comp *next;
    cdesc_t d;
    croutine_t entry;
    u8 name[256], info[256];                                                     /* Str255 */
    long refcon;
    int ninst, captured;
    struct comp *capturer;
    int has_file;                                                                /* veio de um arquivo de recursos */
    u8 file[80];                                                                 /* FSRef do arquivo (ou do bundle) */
    void *bundle;                                                                /* CFBundle do .component, se houver */
    u32 regflags;                                                                /* componentWantsUnregister... ('thng' estendido) */
} comp_t;
typedef struct inst {
    struct inst *next;
    comp_t *c;
    Handle storage;
    long refcon;
    OSErr err;
    void *target;
} inst_t;
static comp_t *g_comps;
static inst_t *g_insts;
static long g_seed = 1;
static struct { u32 type; long seed; } g_tseed[64];                              /* GetComponentTypeModSeed */
static void bump_type(u32 type) {
    int free_at = -1;
    for (int i = 0; i < 64; i++) {
        if (g_tseed[i].type == type && g_tseed[i].seed) { g_tseed[i].seed++; return; }
        if (!g_tseed[i].seed && free_at < 0) free_at = i;
    }
    if (free_at >= 0) { g_tseed[free_at].type = type; g_tseed[free_at].seed = 2; }
}

static comp_t *reg_of(void *c) { for (comp_t *p = g_comps; p; p = p->next) if (p == c) return p; return 0; }
static inst_t *inst_of(void *i) { for (inst_t *p = g_insts; p; p = p->next) if (p == i) return p; return 0; }
static int is_audio(void *c) { for (void *a = AudioComponentFindNext(0, 0); a; a = AudioComponentFindNext(a, 0)) if (a == c) return 1; return 0; }
static int match(const cdesc_t *want, const cdesc_t *have) {
    if (!want) return 1;
    if (want->componentType && want->componentType != have->componentType) return 0;
    if (want->componentSubType && want->componentSubType != have->componentSubType) return 0;
    if (want->componentManufacturer && want->componentManufacturer != have->componentManufacturer) return 0;
    return (have->componentFlags & want->componentFlagsMask) == (want->componentFlags & want->componentFlagsMask);
}
/* chamada à rotina de um componente registrado */
static ComponentResult call(comp_t *c, Handle storage, i16 what, int n, const long *args, void *self) {
    long buf[8 + 2];
    cparams_t *p = (cparams_t *)buf;
    p->flags = 0;
    p->paramSize = (u8)(n * (int)sizeof(long));
    p->what = what;
    p->padding = 0;
    for (int i = 0; i < n; i++) p->params[i] = args[i];
    p->params[n] = (long)self;
    return c->entry(p, storage);
}

/* ---- busca */
void *FindNextComponent(void *prev, const cdesc_t *d) {
    comp_t *start = g_comps;
    void *audio_after = 0;
    if (prev) {
        comp_t *r = reg_of(prev);
        if (r) start = r->next;
        else { start = 0; audio_after = prev; }
    }
    for (comp_t *c = start; c; c = c->next) if (!(c->d.componentFlags & cmpIsMissing) && !c->captured && match(d, &c->d)) return c;
    for (void *a = AudioComponentFindNext(audio_after, 0); a; a = AudioComponentFindNext(a, 0)) {
        cdesc_t ad;
        if (!AudioComponentGetDescription(a, &ad) && match(d, &ad)) return a;
    }
    return 0;
}
long CountComponents(const cdesc_t *d) { long n = 0; for (void *c = FindNextComponent(0, d); c; c = FindNextComponent(c, d)) n++; return n; }
long GetComponentListModSeed(void) { return g_seed; }
static void pstr_to_handle(Handle h, const u8 *s) {
    if (!h) return;
    SetHandleSize(h, (long)s[0] + 1);
    if (*h) memcpy(*h, s, (size_t)s[0] + 1);
}
OSErr GetComponentInfo(void *c, cdesc_t *d, Handle name, Handle info, Handle icon) {
    (void)icon;
    comp_t *r = reg_of(c);
    if (r) {
        if (d) *d = r->d;
        pstr_to_handle(name, r->name);
        pstr_to_handle(info, r->info);
        return noErr;
    }
    if (!is_audio(c)) return invalidComponentID;
    if (d) { AudioComponentGetDescription(c, d); d->componentFlags = 0; d->componentFlagsMask = 0; }
    if (name || info) {
        id s = 0;
        u8 p[256] = {0};
        if (!AudioComponentCopyName(c, &s) && s) {
            const char *u = cx_cstr(s);
            size_t n = strlen(u);
            if (n > 255) n = 255;
            p[0] = (u8)n;
            memcpy(p + 1, u, n);
            objc_release(s);
        }
        pstr_to_handle(name, p);
        pstr_to_handle(info, p);
    }
    return noErr;
}
long GetComponentVersion(void *inst);
long GetComponentRefcon(void *c) { comp_t *r = reg_of(c); return r ? r->refcon : 0; }
void SetComponentRefcon(void *c, long v) { comp_t *r = reg_of(c); if (r) r->refcon = v; }

/* ---- registro */
void *RegisterComponent(const cdesc_t *d, croutine_t entry, short global, Handle name, Handle info, Handle icon) {
    (void)global; (void)icon;
    if (!d || !entry) return 0;
    comp_t *c = calloc(1, sizeof *c);
    if (!c) return 0;
    c->d = *d;
    c->d.componentFlagsMask = 0;
    c->entry = entry;
    if (name && *name) memcpy(c->name, *name, (size_t)(u8)(*name)[0] + 1);
    if (info && *info) memcpy(c->info, *info, (size_t)(u8)(*info)[0] + 1);
    if (d->componentFlags & cmpWantsRegisterMessage) {                          /* o componente pode recusar o registro */
        if (call(c, 0, kComponentRegisterSelect, 0, 0, 0) != 0) { free(c); return 0; }
    }
    comp_t **pp = &g_comps;
    while (*pp) pp = &(*pp)->next;
    *pp = c;
    g_seed++;
    bump_type(c->d.componentType);
    return c;
}
OSErr UnregisterComponent(void *c) {
    comp_t *r = reg_of(c);
    if (!r) return invalidComponentID;
    if (r->ninst) return validInstancesExist;
    if (r->regflags & 2u) call(r, 0, kComponentUnregisterSelect, 0, 0, 0);     /* componentWantsUnregister */
    for (comp_t **pp = &g_comps; *pp; pp = &(*pp)->next) if (*pp == r) { *pp = r->next; break; }
    u32 type = r->d.componentType;
    free(r);
    g_seed++;
    bump_type(type);
    return noErr;
}

/* ---- instâncias */
OSErr OpenAComponent(void *c, void **out) {
    if (!out) return paramErr;
    *out = 0;
    comp_t *r = reg_of(c);
    if (!r) {
        if (!is_audio(c)) return invalidComponentID;
        OSStatus st = AudioComponentInstanceNew(c, out);
        return st ? (OSErr)(st < -32768 || st > 32767 ? invalidComponentID : st) : noErr;
    }
    inst_t *i = calloc(1, sizeof *i);
    if (!i) return memFullErr;
    i->c = r;
    i->next = g_insts; g_insts = i;
    r->ninst++;
    long self = (long)i;
    ComponentResult res = call(r, 0, kComponentOpenSelect, 1, &self, i);
    if (res) {
        call(r, i->storage, kComponentCloseSelect, 1, &self, i);
        for (inst_t **pp = &g_insts; *pp; pp = &(*pp)->next) if (*pp == i) { *pp = i->next; break; }
        r->ninst--;
        free(i);
        return (OSErr)res;
    }
    *out = i;
    return noErr;
}
void *OpenComponent(void *c) { void *i = 0; return OpenAComponent(c, &i) ? 0 : i; }
OSErr CloseComponent(void *ci) {
    inst_t *i = inst_of(ci);
    if (!i) {
        if (ci && AudioComponentInstanceGetComponent(ci)) return AudioComponentInstanceDispose(ci) ? (OSErr)paramErr : noErr;
        return (OSErr)badComponentInstance;
    }
    long self = (long)i;
    call(i->c, i->storage, kComponentCloseSelect, 1, &self, i);
    for (inst_t **pp = &g_insts; *pp; pp = &(*pp)->next) if (*pp == i) { *pp = i->next; break; }
    i->c->ninst--;
    free(i);
    return noErr;
}
OSErr OpenADefaultComponent(u32 type, u32 subtype, void **out) {
    cdesc_t d = {type, subtype, 0, 0, 0};
    void *c = FindNextComponent(0, &d);
    if (!c) { if (out) *out = 0; return invalidComponentID; }
    return OpenAComponent(c, out);
}
void *OpenDefaultComponent(u32 type, u32 subtype) { void *i = 0; return OpenADefaultComponent(type, subtype, &i) ? 0 : i; }
Handle GetComponentInstanceStorage(void *ci) { inst_t *i = inst_of(ci); return i ? i->storage : 0; }
void SetComponentInstanceStorage(void *ci, Handle h) { inst_t *i = inst_of(ci); if (i) i->storage = h; }
OSErr GetComponentInstanceError(void *ci) { inst_t *i = inst_of(ci); if (!i) return (OSErr)badComponentInstance; OSErr e = i->err; i->err = 0; return e; }
void SetComponentInstanceError(void *ci, OSErr e) { inst_t *i = inst_of(ci); if (i) i->err = e; }
long GetComponentInstanceA5(void *ci) { (void)ci; return 0; }
void SetComponentInstanceA5(void *ci, long a5) { (void)ci; (void)a5; }
/* ---- chamadas */
ComponentResult CallComponentDispatch(cparams_t *p) {
    if (!p) return badComponentInstance;
    void *ci = (void *)p->params[(p->paramSize + sizeof(long) - 1) / sizeof(long)];
    inst_t *i = inst_of(ci);
    if (i) return i->c->entry(p, i->storage);
    if (ci && AudioComponentInstanceGetComponent(ci)) {                          /* unidade de áudio: só os seletores gerais */
        u32 v = 0;
        switch (p->what) {
        case kComponentVersionSelect: AudioComponentGetVersion(AudioComponentInstanceGetComponent(ci), &v); return (ComponentResult)v;
        case kComponentCanDoSelect: {
            i16 sel = (i16)p->params[0];
            return sel == kComponentOpenSelect || sel == kComponentCloseSelect || sel == kComponentCanDoSelect || sel == kComponentVersionSelect;
        }
        }
        return badComponentSelector;
    }
    return badComponentInstance;
}
long GetComponentVersion(void *ci) {
    inst_t *i = inst_of(ci);
    if (i) return call(i->c, i->storage, kComponentVersionSelect, 0, 0, i);
    if (ci && AudioComponentInstanceGetComponent(ci)) { u32 v = 0; AudioComponentGetVersion(AudioComponentInstanceGetComponent(ci), &v); return (long)v; }
    return badComponentInstance;
}
long ComponentFunctionImplemented(void *ci, short sel) {
    inst_t *i = inst_of(ci);
    long arg = sel;
    if (i) return call(i->c, i->storage, kComponentCanDoSelect, 1, &arg, i);
    if (ci && AudioComponentInstanceGetComponent(ci))
        return sel == kComponentOpenSelect || sel == kComponentCloseSelect || sel == kComponentCanDoSelect || sel == kComponentVersionSelect;
    return 0;
}
/* um componente delega a outro (o "target") */
ComponentResult DelegateComponentCall(cparams_t *p, void *ci) {
    inst_t *i = inst_of(ci);
    if (!i || !p) return badComponentInstance;
    long *slot = &p->params[(p->paramSize + sizeof(long) - 1) / sizeof(long)];
    long saved = *slot;
    *slot = (long)i;
    ComponentResult r = i->c->entry(p, i->storage);
    *slot = saved;
    return r;
}
ComponentResult ComponentSetTarget(void *ci, void *target) {
    inst_t *i = inst_of(ci);
    if (!i) return badComponentInstance;
    i->target = target;
    long arg = (long)target;
    return call(i->c, i->storage, kComponentTargetSelect, 1, &arg, i);
}
void *CaptureComponent(void *captured, void *capturing) {
    comp_t *a = reg_of(captured), *b = reg_of(capturing);
    if (!a || a->captured) return 0;
    a->captured = 1; a->capturer = b;
    return a;
}
OSErr UncaptureComponent(void *c) {
    comp_t *r = reg_of(c);
    if (!r) return invalidComponentID;
    if (!r->captured) return componentNotCaptured;
    r->captured = 0; r->capturer = 0;
    return noErr;
}
void *ResolveComponentAlias(void *c) { return reg_of(c) || is_audio(c) ? c : 0; }

/* ======================================================================== chamadas por seletor
 * ComponentParameters guarda os argumentos na ordem em que a cola Pascal os empilhava: params[0] é o último
 * argumento e params[n - 1] o primeiro; a instância vem logo depois (params[n]). CallComponentFunction desfaz
 * isso e chama a rotina com os argumentos na ordem normal. No 64 bits cada argumento ocupa um long.
 */
typedef ComponentResult (*cfunc_t)(long, long, long, long, long, long, long, long, long, long, long, long, long, long, long, long, long);
static ComponentResult unpack_call(void *fn, int with_storage, Handle storage, const cparams_t *p) {
    if (!fn || !p) return badComponentSelector;
    long a[17] = {0};
    int n = p->paramSize / (int)sizeof(long), k = 0;
    if (n > 16) n = 16;
    if (with_storage) a[k++] = (long)storage;
    for (int i = n - 1; i >= 0; i--) a[k++] = p->params[i];
    return ((cfunc_t)fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14], a[15], a[16]);
}
ComponentResult CallComponentFunction(cparams_t *params, void *func) { return unpack_call(func, 0, 0, params); }
ComponentResult CallComponentFunctionWithStorage(Handle storage, cparams_t *params, void *func) { return unpack_call(func, 1, storage, params); }
/* o procInfo descreve tamanhos da era 68k/PowerPC; no 64 bits todo argumento já vem num long */
ComponentResult CallComponentFunctionWithStorageProcInfo(Handle storage, cparams_t *params, void *func, u32 funcProcInfo) {
    (void)funcProcInfo;
    return unpack_call(func, 1, storage, params);
}
void *NewComponentFunctionUPP(void *userRoutine, u32 procInfo) { (void)procInfo; return userRoutine; }
void DisposeComponentFunctionUPP(void *userUPP) { (void)userUPP; }
typedef struct { u32 headerSize, recordSize, workFlags; u16 processorCount; u8 unused, isRunning; } mpwork_hdr_t;
typedef ComponentResult (*mpwork_t)(void *globalRefCon, mpwork_hdr_t *header);
typedef OSErr (*missing_t)(void *c, u32 resType, i16 resID, void *refCon, Handle *resource);
mpwork_t NewComponentMPWorkFunctionUPP(mpwork_t r) { return r; }
croutine_t NewComponentRoutineUPP(croutine_t r) { return r; }
missing_t NewGetMissingComponentResourceUPP(missing_t r) { return r; }
void DisposeComponentMPWorkFunctionUPP(mpwork_t u) { (void)u; }
void DisposeComponentRoutineUPP(croutine_t u) { (void)u; }
void DisposeGetMissingComponentResourceUPP(missing_t u) { (void)u; }
ComponentResult InvokeComponentMPWorkFunctionUPP(void *g, mpwork_hdr_t *h, mpwork_t u) { return u ? u(g, h) : badComponentSelector; }
ComponentResult InvokeComponentRoutineUPP(cparams_t *cp, Handle st, croutine_t u) { return u ? u(cp, st) : badComponentSelector; }
OSErr InvokeGetMissingComponentResourceUPP(void *c, u32 t, i16 id, void *rc, Handle *res, missing_t u) { return u ? u(c, t, id, rc, res) : paramErr; }

/* monta ComponentParameters (argumentos na ordem normal em args) e despacha para a instância */
static ComponentResult disp(void *ci, i16 what, int n, const long *args) {
    long buf[2 + 8];
    cparams_t *p = (cparams_t *)buf;
    p->flags = 0;
    p->paramSize = (u8)(n * (int)sizeof(long));
    p->what = what;
    p->padding = 0;
    for (int i = 0; i < n; i++) p->params[n - 1 - i] = args[i];
    p->params[n] = (long)ci;
    return CallComponentDispatch(p);
}
ComponentResult CallComponentOpen(void *ci, void *self) { long a = (long)self; return disp(ci, kComponentOpenSelect, 1, &a); }
ComponentResult CallComponentClose(void *ci, void *self) { long a = (long)self; return disp(ci, kComponentCloseSelect, 1, &a); }
ComponentResult CallComponentCanDo(void *ci, i16 ftnNumber) { long a = ftnNumber; return disp(ci, kComponentCanDoSelect, 1, &a); }
ComponentResult CallComponentVersion(void *ci) { return disp(ci, kComponentVersionSelect, 0, 0); }
ComponentResult CallComponentRegister(void *ci) { return disp(ci, kComponentRegisterSelect, 0, 0); }
ComponentResult CallComponentTarget(void *ci, void *target) { long a = (long)target; return disp(ci, kComponentTargetSelect, 1, &a); }
ComponentResult CallComponentUnregister(void *ci) { return disp(ci, kComponentUnregisterSelect, 0, 0); }
ComponentResult CallComponentGetMPWorkFunction(void *ci, mpwork_t *workFunction, void **refCon) {
    long a[2] = {(long)workFunction, (long)refCon};
    return disp(ci, -8 /* kComponentGetMPWorkFunctionSelect */, 2, a);
}
ComponentResult CallComponentGetPublicResource(void *ci, u32 resourceType, i16 resourceID, Handle *resource) {
    long a[3] = {(long)resourceType, resourceID, (long)resource};
    return disp(ci, -10 /* kComponentGetPublicResourceSelect */, 3, a);
}

/* ======================================================================== contagem, padrão, modo de threads */
long CountComponentInstances(void *c) {
    comp_t *r = reg_of(c);
    return r ? r->ninst : 0;                                                     /* unidades de áudio não contam aqui */
}
long GetComponentTypeModSeed(u32 componentType) {
    for (int i = 0; i < 64; i++) if (g_tseed[i].seed && g_tseed[i].type == componentType) return g_tseed[i].seed;
    return 1;
}
/* o componente passa a ser o primeiro achado para o seu tipo (flags dizem o que mais ele representa) */
OSErr SetDefaultComponent(void *c, i16 flags) {
    (void)flags;
    comp_t *r = reg_of(c);
    if (!r) return invalidComponentID;
    for (comp_t **pp = &g_comps; *pp; pp = &(*pp)->next) if (*pp == r) { *pp = r->next; break; }
    r->next = g_comps;
    g_comps = r;
    g_seed++;
    bump_type(r->d.componentType);
    return noErr;
}
/* kCSAcceptAllComponentsMode = 0, kCSAcceptThreadSafeComponentsOnlyMode = 1; no Mac é por thread, aqui do processo */
static u32 g_thread_mode;
void CSSetComponentsThreadMode(u32 mode) { g_thread_mode = mode; }
u32 CSGetComponentsThreadMode(void) { return g_thread_mode; }

/* ======================================================================== componentes em arquivos de recursos */
typedef int ResFileRefNum;                                         /* = FSIORefNum, int no LP64 (Files.h) */
ResFileRefNum FSOpenResFile(const void *ref, i8 perm);
OSErr FSOpenResourceFile(const void *ref, long forkNameLength, const u16 *forkName, i8 perm, ResFileRefNum *refNum);
OSErr FSGetDataForkName(void *dataForkName);
void CloseResFile(ResFileRefNum refNum);
ResFileRefNum CurResFile(void);
void UseResFile(ResFileRefNum refNum);
OSErr ResError(void);
Handle Get1Resource(u32 type, i16 id);
Handle Get1IndResource(u32 type, i16 index);
i16 Count1Resources(u32 type);
void DetachResource(Handle h);
void ReleaseResource(Handle h);
long GetHandleSize(Handle h);
void *dlsym(void *handle, const char *name);
void *CFURLCreateFromFSRef(void *alloc, const void *ref);
void *CFBundleCreate(void *alloc, void *url);
void *CFBundleGetFunctionPointerForName(void *bundle, void *name);
i32 CFBundleOpenBundleResourceMap(void *bundle);
void *CFStringCreateWithCString(void *alloc, const char *s, u32 enc);
void CFRelease(const void *cf);
enum { resNotFound = -192, resFNotFound = -193, fsRdPerm = 1 };
#define RTLD_DEFAULT ((void *)-2)

static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static u16 be16(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }
static u32 le32(const u8 *p) { return (u32)p[3] << 24 | (u32)p[2] << 16 | (u32)p[1] << 8 | p[0]; }
static u16 le16(const u8 *p) { return (u16)(p[1] << 8 | p[0]); }
/* contexto do registro em curso (RegisterComponentFileRef...): arquivo e bundle a associar aos componentes */
static const u8 *g_reg_file;
static void *g_reg_bundle;

/* abre o arquivo de recursos do componente; sem arquivo (registrado por RegisterComponent) é resFNotFound */
OSErr OpenAComponentResFile(void *c, ResFileRefNum *resRef) {
    if (!resRef) return paramErr;
    *resRef = -1;
    comp_t *r = reg_of(c);
    if (!r) return invalidComponentID;
    if (!r->has_file) return resFNotFound;
    if (r->bundle) {
        /* .component em bundle: o mapa de recursos do bundle (Contents/Resources) */
        ResFileRefNum saved = CurResFile();
        i32 ref = CFBundleOpenBundleResourceMap(r->bundle);
        if (ref < 0) return resFNotFound;
        UseResFile(saved);
        *resRef = (ResFileRefNum)ref;
        return noErr;
    }
    ResFileRefNum ref = FSOpenResFile(r->file, fsRdPerm);
    if (ref == -1) {                                                             /* sem fork de recursos: tenta o de dados (.rsrc) */
        u8 dfn[2 + 510];
        if (!FSGetDataForkName(dfn)) {
            u16 len = *(u16 *)dfn;
            if (FSOpenResourceFile(r->file, len, (const u16 *)(dfn + 2), fsRdPerm, &ref)) ref = -1;
        }
    }
    if (ref == -1) { OSErr e = ResError(); return e ? e : resFNotFound; }
    *resRef = ref;
    return noErr;
}
ResFileRefNum OpenComponentResFile(void *c) { ResFileRefNum r = -1; return OpenAComponentResFile(c, &r) ? (ResFileRefNum)-1 : r; }
OSErr CloseComponentResFile(ResFileRefNum refnum) {
    if (refnum < 0) return resFNotFound;
    CloseResFile(refnum);
    return ResError();
}
/* lê um recurso do arquivo do componente; o Handle devolvido é do chamador (desligado do arquivo) */
OSErr GetComponentResource(void *c, u32 resType, i16 resID, Handle *theResource) {
    if (!theResource) return paramErr;
    *theResource = 0;
    ResFileRefNum ref;
    OSErr e = OpenAComponentResFile(c, &ref);
    if (e) return e;
    ResFileRefNum saved = CurResFile();
    UseResFile(ref);
    Handle h = Get1Resource(resType, resID);
    if (h) DetachResource(h);
    else e = ResError() ? ResError() : resNotFound;
    UseResFile(saved);
    CloseComponentResFile(ref);
    *theResource = h;
    return h ? noErr : e;
}
/* item index (1...) de um 'STR#' (contagem u16 big-endian + strings Pascal) */
static OSErr str_from_list(Handle h, u8 *out, i16 index) {
    out[0] = 0;
    if (!h || !*h) return resNotFound;
    long n = GetHandleSize(h);
    const u8 *p = (const u8 *)*h;
    if (n < 2) return resNotFound;
    int count = be16(p);
    if (index < 1 || index > count) return resNotFound;
    long off = 2;
    for (int i = 1; i < index; i++) { if (off >= n) return resNotFound; off += 1 + p[off]; }
    if (off >= n || off + 1 + p[off] > n) return resNotFound;
    memcpy(out, p + off, (size_t)p[off] + 1);
    return noErr;
}
OSErr GetComponentIndString(void *c, u8 *theString, i16 strListID, i16 index) {
    if (!theString) return paramErr;
    Handle h = 0;
    OSErr e = GetComponentResource(c, 0x53545223u /* 'STR#' */, strListID, &h);
    if (e) { theString[0] = 0; return e; }
    e = str_from_list(h, theString, index);
    DisposeHandle(h);
    return e;
}
/* recurso público: o componente responde a kComponentGetPublicResourceSelect; se não responder, vale o do arquivo */
OSErr GetComponentPublicResource(void *c, u32 resourceType, i16 resourceID, Handle *theResource) {
    if (!theResource) return paramErr;
    *theResource = 0;
    void *ci = 0;
    OSErr e = OpenAComponent(c, &ci);
    if (e) return e;
    ComponentResult r = badComponentSelector;
    if (ComponentFunctionImplemented(ci, -10)) r = CallComponentGetPublicResource(ci, resourceType, resourceID, theResource);
    CloseComponent(ci);
    if (r == 0 && *theResource) return noErr;
    return GetComponentResource(c, resourceType, resourceID, theResource);
}
OSErr GetComponentPublicIndString(void *c, u8 *theString, i16 strListID, i16 index) {
    if (!theString) return paramErr;
    Handle h = 0;
    OSErr e = GetComponentPublicResource(c, 0x53545223u, strListID, &h);
    if (e) { theString[0] = 0; return e; }
    e = str_from_list(h, theString, index);
    DisposeHandle(h);
    return e;
}
/* a lista vai num QTAtomContainer do QuickTime, que o mOS não tem: os componentes que respondem ficam de fora
 * e o resultado é o erro de parâmetro, como sem o QuickTime instalado */
OSErr GetComponentPublicResourceList(u32 resourceType, i16 resourceID, i32 flags, cdesc_t *cd, missing_t missingProc,
                                     void *refCon, void *atomContainerPtr) {
    (void)resourceType; (void)resourceID; (void)flags; (void)cd; (void)missingProc; (void)refCon;
    if (atomContainerPtr) *(void **)atomContainerPtr = 0;
    return paramErr;
}

/* resolve o ponto de entrada de um 'dlle' (nome C da rotina) no bundle do componente ou no processo */
static croutine_t entry_of(const u8 *name, long len) {
    char sym[256];
    long n = 0;
    if (len > 1 && name[0] > 0 && name[0] < 0x20 && (long)name[0] + 1 <= len) {   /* byte de tamanho: string Pascal */
        n = name[0]; memcpy(sym, name + 1, (size_t)n);
    } else while (n < len && n < 255 && name[n]) { sym[n] = (char)name[n]; n++; }
    sym[n] = 0;
    if (!n) return 0;
    void *fn = 0;
    if (g_reg_bundle) {
        void *s = CFStringCreateWithCString(0, sym, 0x08000100u);
        if (s) { fn = CFBundleGetFunctionPointerForName(g_reg_bundle, s); CFRelease(s); }
    }
    if (!fn) fn = dlsym(RTLD_DEFAULT, sym);
    return (croutine_t)fn;
}
static void load_pstr(u32 type, i16 id, u8 *out, int bigend) {
    (void)bigend;
    out[0] = 0;
    if (!type) return;
    Handle h = Get1Resource(type, id);
    if (!h || !*h) return;
    long n = GetHandleSize(h);
    const u8 *p = (const u8 *)*h;
    if (n > 0 && p[0] < n) memcpy(out, p, (size_t)p[0] + 1);
    ReleaseResource(h);
}
/* 'thng': descrição (5 OSType), recursos de código/nome/info/ícone (OSType + id), e na forma estendida versão, flags
 * de registro, família de ícones e a lista de plataformas. Os dados de recurso são big-endian; um Handle já
 * convertido para a ordem da máquina também é aceito (o tipo do recurso de código diz qual é). */
void *RegisterComponentResource(void *cr, i16 global) {
    (void)global;
    Handle h = cr;
    if (!h || !*h) return 0;
    long n = GetHandleSize(h);
    const u8 *p = (const u8 *)*h;
    if (n < 44) return 0;
    int be = be32(p + 20) == 0x646c6c65u /* 'dlle' */ || le32(p + 20) != 0x646c6c65u;
    u32 (*r32)(const u8 *) = be ? be32 : le32;
    u16 (*r16)(const u8 *) = be ? be16 : le16;
    cdesc_t d = {r32(p), r32(p + 4), r32(p + 8), r32(p + 12), 0};
    u32 code_t = r32(p + 20);
    i16 code_id = (i16)r16(p + 24);
    u32 regflags = 0;
    if (n >= 54) regflags = r32(p + 48);
    if (n >= 58 && regflags & 8u /* componentHasMultiplePlatforms */) {
#if defined(__aarch64__)
        const i16 want = 9;                                                      /* platformArm64NativeEntryPoint */
#else
        const i16 want = 8;                                                      /* platformX86_64NativeEntryPoint */
#endif
        u32 cnt = r32(p + 54);
        int found = 0;
        for (u32 i = 0; i < cnt && 58 + (long)(i + 1) * 12 <= n; i++) {
            const u8 *e = p + 58 + i * 12;
            if ((i16)r16(e + 10) == want) { d.componentFlags = r32(e); code_t = r32(e + 4); code_id = (i16)r16(e + 8); found = 1; break; }
        }
        if (!found) return 0;                                                    /* não há código para esta arquitetura */
    }
    if (code_t != 0x646c6c65u) return 0;                                         /* só 'dlle' tem código nativo no Mac OS X */
    Handle code = Get1Resource(code_t, code_id);
    if (!code || !*code) return 0;
    croutine_t entry = entry_of((const u8 *)*code, GetHandleSize(code));
    ReleaseResource(code);
    if (!entry) return 0;
    u8 name[256], info[256];
    load_pstr(r32(p + 26), (i16)r16(p + 30), name, be);
    load_pstr(r32(p + 32), (i16)r16(p + 36), info, be);
    u8 nb[257], ib[257];
    char *np = (char *)nb, *ip = (char *)ib;
    memcpy(nb, name, (size_t)name[0] + 1);
    memcpy(ib, info, (size_t)info[0] + 1);
    comp_t *c = RegisterComponent(&d, entry, global, name[0] ? &np : 0, info[0] ? &ip : 0, 0);
    if (!c) return 0;
    c->regflags = regflags;
    if (g_reg_file) { memcpy(c->file, g_reg_file, 80); c->has_file = 1; c->bundle = g_reg_bundle; }
    return c;
}
/* registra cada 'thng' do arquivo aberto; devolve quantos entraram (ou o erro do Resource Manager) */
static long reg_file(ResFileRefNum ref, i16 global, const cdesc_t *want, u32 nwant) {
    ResFileRefNum saved = CurResFile();
    UseResFile(ref);
    i16 count = Count1Resources(0x74686e67u /* 'thng' */);
    long ok = 0;
    for (i16 i = 1; i <= count; i++) {
        Handle h = Get1IndResource(0x74686e67u, i);
        if (!h) continue;
        int take = 1;
        if (want && nwant && GetHandleSize(h) >= 20) {
            const u8 *p = (const u8 *)*h;
            cdesc_t d = {be32(p), be32(p + 4), be32(p + 8), be32(p + 12), 0};
            take = 0;
            for (u32 k = 0; k < nwant && !take; k++) {
                cdesc_t w = want[k];
                w.componentFlagsMask = 0;                                        /* casa por tipo/subtipo/fabricante */
                take = match(&w, &d);
            }
        }
        if (take && RegisterComponentResource(h, global)) ok++;
        ReleaseResource(h);
    }
    UseResFile(saved);
    return ok;
}
long RegisterComponentResourceFile(i16 resRefNum, i16 global) {
    if (resRefNum < 0) return resFNotFound;
    return reg_file(resRefNum, global, 0, 0);
}
OSErr RegisterComponentFileRefEntries(const void *ref, i16 global, const cdesc_t *toRegister, u32 registerCount) {
    if (!ref) return paramErr;
    void *bundle = 0;
    ResFileRefNum rf = -1;
    void *url = CFURLCreateFromFSRef(0, ref);
    if (url) { bundle = CFBundleCreate(0, url); CFRelease(url); }
    if (bundle) {                                                                /* .component: mapa do bundle */
        ResFileRefNum saved = CurResFile();
        i32 r = CFBundleOpenBundleResourceMap(bundle);
        UseResFile(saved);
        if (r >= 0) rf = (ResFileRefNum)r;
    }
    if (rf == -1) rf = FSOpenResFile(ref, fsRdPerm);
    if (rf == -1) { if (bundle) CFRelease(bundle); OSErr e = ResError(); return e ? e : resFNotFound; }
    const u8 *saved_f = g_reg_file;
    void *saved_b = g_reg_bundle;
    g_reg_file = ref; g_reg_bundle = bundle;
    long n = reg_file(rf, global, toRegister, registerCount);
    g_reg_file = saved_f; g_reg_bundle = saved_b;
    CloseResFile(rf);
    /* o bundle fica vivo enquanto algum componente dele estiver registrado (o código mora nele) */
    if (!n && bundle) CFRelease(bundle);
    return noErr;
}
OSErr RegisterComponentFileRef(const void *ref, i16 global) { return RegisterComponentFileRefEntries(ref, global, 0, 0); }
