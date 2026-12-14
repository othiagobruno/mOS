/*
 * coremidi_onda14.c: o resto da API C do CoreMIDI (MIDIServices.h, MIDISetup.h, MIDIDriver.h, MIDIThruConnection.h,
 * MIDIMessages.h, MIDIBluetoothConnection.h) sobre o modelo de objetos do coremidi.c.
 *
 * O que vale aqui é o que um processo de app vê no macOS (medido no Mac com o CoreMIDI de verdade):
 *  - MIDISetup* e as portas seriais saíram do macOS: -4 (unimpErr) com as saídas zeradas;
 *  - as funções de driver (MIDIDeviceCreate, listas de dispositivos, monitoração, refCons, run loop de E/S) só valem
 *    dentro do servidor MIDI, que carrega os drivers; num app elas dão -50 / 0 / NULL. O mOS não carrega driver
 *    nenhum, então é o mesmo para todo mundo;
 *  - dispositivos externos (MIDIExternalDeviceCreate + MIDISetupAddExternalDevice), entidades e endpoints deles são
 *    objetos de verdade na tabela do coremidi.c (nome, propriedades, enumeração);
 *  - conexões thru roteiam de fato: uma porta de entrada interna liga as fontes, aplica o mapa de canais, os filtros
 *    e as transformações e manda para os destinos;
 *  - MIDISendSysex / MIDISendUMPSysex(8) mandam em pedaços numa fila do GCD e chamam a conclusão no fim.
 * Diferença conhecida: as conexões thru com dono persistente duram o processo (o macOS guarda no servidor).
 */
#include "sys.h"

typedef i32 OSStatus;
typedef void *id;
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
char *strncpy(char *d, const char *s, size_t n);
id cx_str(const char *s);
const char *cx_cstr(id o);
int pthread_mutex_init(void *m, const void *a);
int pthread_mutex_lock(void *m);
int pthread_mutex_unlock(void *m);
void *dispatch_get_global_queue(long prio, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
const void *CFRetain(const void *o);
void CFRelease(const void *o);
id CFDataCreate(void *alloc, const u8 *bytes, long n);
id CFDataCreateCopy(void *alloc, id d);
long CFDataGetLength(id d);
const u8 *CFDataGetBytePtr(id d);
id CFDictionaryCreateCopy(void *alloc, id d);
unsigned long CFGetTypeID(id o);
unsigned long CFDataGetTypeID(void);
unsigned long CFDictionaryGetTypeID(void);
u8 CFEqual(const void *a, const void *b);

/* coremidi.c */
OSStatus MIDIClientCreate(id name, void *proc, void *ref, u32 *out);
OSStatus MIDIInputPortCreate(u32 c, id name, void *proc, void *ref, u32 *out);
OSStatus MIDIOutputPortCreate(u32 c, id name, u32 *out);
OSStatus MIDIPortDispose(u32 p);
OSStatus MIDIPortConnectSource(u32 p, u32 src, void *connref);
OSStatus MIDISend(u32 port, u32 dest, const void *list);
OSStatus MIDISendEventList(u32 port, u32 dest, const void *list);
void *MIDIPacketListInit(void *list);
void *MIDIPacketListAdd(void *list, unsigned long size, void *cur, u64 time, unsigned long n, const u8 *data);
void *MIDIEventListInit(void *list, i32 proto);
void *MIDIEventListAdd(void *list, size_t size, void *cur, u64 time, size_t words, const u32 *data);
OSStatus MIDIObjectGetIntegerProperty(u32 ref, id key, i32 *v);
OSStatus MIDIObjectSetIntegerProperty(u32 ref, id key, i32 v);
OSStatus MIDIObjectSetStringProperty(u32 ref, id key, id v);
OSStatus MIDIObjectRemoveProperty(u32 ref, id key);
OSStatus MIDIObjectFindByUniqueID(i32 u, u32 *obj, i32 *type);
extern const void *kMIDIPropertyUniqueID, *kMIDIPropertyOffline, *kMIDIPropertyManufacturer, *kMIDIPropertyModel,
    *kMIDIPropertyIsEmbeddedEntity, *kMIDIPropertyProtocolID;

#define kParamErr (-50)
#define kUnimpErr (-4)
#define kMIDIUnknownEndpoint (-10834)
#define kMIDIUnknownProperty (-10835)
#define kMIDIWrongPropertyType (-10836)
#define kMIDIObjectNotFound (-10842)

/* ---- constantes de propriedade (valores lidos do CoreMIDI do Mac) */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } midi14_const_t;
#define MK(var, text) static midi14_const_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;
MK(kMIDIDriverPropertyUsesSerial, "MIDIDriverUsesSerial")
MK(kMIDIPropertyAssociatedEndpoint, "associated endpoint")
MK(kMIDIPropertyCanRoute, "can route")
MK(kMIDIPropertyDriverDeviceEditorApp, "editorApp")
MK(kMIDIPropertyFactoryPatchNameFile, "factoryPatchFile")
MK(kMIDIPropertyIsDrumMachine, "is drum machine")
MK(kMIDIPropertyIsEffectUnit, "is effect unit")
MK(kMIDIPropertyIsMixer, "is mixer")
MK(kMIDIPropertyIsSampler, "is sampler")
MK(kMIDIPropertyMaxReceiveChannels, "max receive channels")
MK(kMIDIPropertyMaxTransmitChannels, "max transmit channels")
MK(kMIDIPropertyNameConfiguration, "nameConfiguration")
MK(kMIDIPropertyNameConfigurationDictionary, "nameConfigurationDictionary")
MK(kMIDIPropertyPanDisruptsStereo, "pan disrupts stereo")
MK(kMIDIPropertyReceivesBankSelectLSB, "receives bank select LSB")
MK(kMIDIPropertyReceivesBankSelectMSB, "receives bank select MSB")
MK(kMIDIPropertyReceivesClock, "receives clock")
MK(kMIDIPropertyReceivesMTC, "receives MTC")
MK(kMIDIPropertyReceivesNotes, "receives notes")
MK(kMIDIPropertyReceivesProgramChanges, "receives program changes")
MK(kMIDIPropertySupportsGeneralMIDI, "supports General MIDI")
MK(kMIDIPropertySupportsMMC, "supports MMC")
MK(kMIDIPropertySupportsShowControl, "supports MSC")
MK(kMIDIPropertyTransmitsBankSelectLSB, "transmits bank select LSB")
MK(kMIDIPropertyTransmitsBankSelectMSB, "transmits bank select MSB")
MK(kMIDIPropertyTransmitsClock, "transmits clock")
MK(kMIDIPropertyTransmitsMTC, "transmits MTC")
MK(kMIDIPropertyTransmitsNotes, "transmits notes")
MK(kMIDIPropertyTransmitsProgramChanges, "transmits program changes")
MK(kMIDIPropertyUserPatchNameFile, "userPatchFile")

static u8 g14_lock[64];
static int g14_lock_ok;
static void l14(void) { if (!g14_lock_ok) { pthread_mutex_init(g14_lock, 0); g14_lock_ok = 1; } pthread_mutex_lock(g14_lock); }
static void u14(void) { pthread_mutex_unlock(g14_lock); }

/* ---- MIDISetup e portas seriais: "No longer supported" no macOS */
OSStatus MIDISetupCreate(u32 *out) { if (out) *out = 0; return kUnimpErr; }
OSStatus MIDISetupDispose(u32 setup) { (void)setup; return kUnimpErr; }
OSStatus MIDISetupInstall(u32 setup) { (void)setup; return kUnimpErr; }
OSStatus MIDISetupGetCurrent(u32 *out) { if (out) *out = 0; return kUnimpErr; }
OSStatus MIDISetupToData(u32 setup, id *out) { (void)setup; if (out) *out = 0; return kUnimpErr; }
OSStatus MIDISetupFromData(id data, u32 *out) { (void)data; if (out) *out = 0; return kUnimpErr; }
OSStatus MIDIGetSerialPortDrivers(id *out) { if (out) *out = 0; return kUnimpErr; }
OSStatus MIDIGetSerialPortOwner(id port, id *out) { (void)port; if (out) *out = 0; return kUnimpErr; }
OSStatus MIDISetSerialPortOwner(id port, id driver) { (void)port; (void)driver; return kUnimpErr; }

/* ---- API de driver: só existe dentro do servidor MIDI, que é quem hospeda os drivers. Num processo de app o macOS
 * recusa (-50), e o mOS não hospeda driver nenhum */
OSStatus MIDIDeviceCreate(void *owner, id name, id manuf, id model, u32 *out) {
    (void)owner; (void)name; (void)manuf; (void)model;
    if (out) *out = 0;
    return kParamErr;
}
OSStatus MIDIDeviceDispose(u32 dev) { (void)dev; return kParamErr; }   /* só os criados por MIDIDeviceCreate */
OSStatus MIDISetupAddDevice(u32 dev) { (void)dev; return kParamErr; }
OSStatus MIDISetupRemoveDevice(u32 dev) { (void)dev; return kParamErr; }
u32 MIDIGetDriverDeviceList(void *driver) { (void)driver; return 0; }
OSStatus MIDIDriverEnableMonitoring(void *driver, u8 enabled) { (void)driver; (void)enabled; return kParamErr; }
void *MIDIGetDriverIORunLoop(void) { return 0; }
OSStatus MIDIEndpointSetRefCons(u32 ep, void *r1, void *r2) { (void)ep; (void)r1; (void)r2; return kParamErr; }
OSStatus MIDIEndpointGetRefCons(u32 ep, void **r1, void **r2) {
    (void)ep;
    if (r1) *r1 = 0;
    if (r2) *r2 = 0;
    return kParamErr;
}
/* listas de dispositivos só são criadas pelo servidor para os drivers: qualquer referência aqui é inválida */
unsigned long MIDIDeviceListGetNumberOfDevices(u32 list) { (void)list; return (unsigned long)(long)kParamErr; }
u32 MIDIDeviceListGetDevice(u32 list, unsigned long i) { (void)list; (void)i; return 0; }
OSStatus MIDIDeviceListAddDevice(u32 list, u32 dev) { (void)list; (void)dev; return kParamErr; }
OSStatus MIDIDeviceListDispose(u32 list) { (void)list; return kParamErr; }

/* ---- Bluetooth: sem periférico MIDI por BLE pareado, não há conexão para ativar nem para desfazer (o macOS também
 * devolve 0 para um UUID desconhecido) */
OSStatus MIDIBluetoothDriverActivateAllConnections(void) { return 0; }
OSStatus MIDIBluetoothDriverDisconnect(id uuid) { return uuid ? 0 : kParamErr; }

/* ---- dispositivos externos, entidades e os endpoints delas: objetos da tabela do coremidi.c (tipo negativo, pai no
 * campo owner), então nome, propriedades, enumeração e MIDIEndpointGetEntity valem para eles. As funções de consulta
 * (MIDIDeviceGetEntity, MIDIEntityGetSource, MIDIGetExternalDevice...) ficam no coremidi.c */
u32 cx_midi_obj_novo(int tipo, u32 pai, id nome);
void cx_midi_obj_fim(u32 ref);
u32 cx_midi_obj_filho(u32 pai, int tipo, unsigned long idx, unsigned long *count);
int cx_midi_obj_tipo(u32 ref, u32 *pai);
int cx_midi_obj_setup(u32 ref, int v);
enum { K_EXT = -1, K_ENT = -2, K_SRC = -3, K_DST = -4, K_THRU = -5 };

OSStatus MIDIExternalDeviceCreate(id name, id manuf, id model, u32 *out) {
    if (!out) return kParamErr;
    *out = 0;
    u32 r = cx_midi_obj_novo(K_EXT, 0, name);
    if (!r) return -108;
    if (manuf) MIDIObjectSetStringProperty(r, (id)kMIDIPropertyManufacturer, manuf);
    if (model) MIDIObjectSetStringProperty(r, (id)kMIDIPropertyModel, model);
    *out = r;
    return 0;
}
OSStatus MIDISetupAddExternalDevice(u32 dev) { return cx_midi_obj_setup(dev, 1) < 0 ? kParamErr : 0; }
/* sair do setup apaga o dispositivo, com as entidades e os endpoints */
OSStatus MIDISetupRemoveExternalDevice(u32 dev) {
    if (cx_midi_obj_setup(dev, -1) != 1) return kParamErr;
    cx_midi_obj_fim(dev);
    return 0;
}
static OSStatus set_endpoints(u32 ent, unsigned long nsrc, unsigned long ndst, i32 proto) {
    for (int pass = 0; pass < 2; pass++) {
        int kind = pass ? K_DST : K_SRC;
        unsigned long want = pass ? ndst : nsrc, have;
        cx_midi_obj_filho(ent, kind, (unsigned long)-1, &have);
        while (have > want) { cx_midi_obj_fim(cx_midi_obj_filho(ent, kind, have - 1, 0)); have--; }
        while (have < want) {
            u32 e = cx_midi_obj_novo(kind, ent, 0);
            if (!e) return -108;
            if (proto) MIDIObjectSetIntegerProperty(e, (id)kMIDIPropertyProtocolID, proto);
            have++;
        }
    }
    return 0;
}
static OSStatus new_entity(u32 dev, id name, i32 proto, u8 embedded, unsigned long nsrc, unsigned long ndst, u32 *out) {
    if (out) *out = 0;
    if (cx_midi_obj_tipo(dev, 0) != K_EXT) return kParamErr;
    u32 e = cx_midi_obj_novo(K_ENT, dev, name);
    if (!e) return -108;
    MIDIObjectSetIntegerProperty(e, (id)kMIDIPropertyIsEmbeddedEntity, embedded ? 1 : 0);
    OSStatus r = set_endpoints(e, nsrc, ndst, proto);
    if (out) *out = e;
    return r;
}
OSStatus MIDIDeviceAddEntity(u32 dev, id name, u8 embedded, unsigned long nsrc, unsigned long ndst, u32 *out) {
    return new_entity(dev, name, 0, embedded, nsrc, ndst, out);
}
OSStatus MIDIDeviceNewEntity(u32 dev, id name, i32 proto, u8 embedded, unsigned long nsrc, unsigned long ndst, u32 *out) {
    if (proto != 1 && proto != 2) { if (out) *out = 0; return kParamErr; }
    return new_entity(dev, name, proto, embedded, nsrc, ndst, out);
}
OSStatus MIDIDeviceRemoveEntity(u32 dev, u32 ent) {
    u32 pai;
    if (cx_midi_obj_tipo(ent, &pai) != K_ENT || pai != dev) return kParamErr;
    cx_midi_obj_fim(ent);
    return 0;
}
OSStatus MIDIEntityAddOrRemoveEndpoints(u32 ent, unsigned long nsrc, unsigned long ndst) {
    return cx_midi_obj_tipo(ent, 0) == K_ENT ? set_endpoints(ent, nsrc, ndst, 0) : kParamErr;
}

/* ---- propriedades CFData e CFDictionary (as inteiras e de texto ficam no coremidi.c) */
typedef struct { u32 ref; char key[48]; int is_dict; id v; } m14prop_t;
static m14prop_t *g14p;
static u32 g14pn;
static int obj_exists(u32 ref) {
    i32 v;
    return MIDIObjectGetIntegerProperty(ref, (id)kMIDIPropertyOffline, &v) != kMIDIObjectNotFound;
}
static m14prop_t *p14_find(u32 ref, const char *k) {
    for (u32 i = 0; i < g14pn; i++) if (g14p[i].ref == ref && !strcmp(g14p[i].key, k)) return &g14p[i];
    return 0;
}
static void p14_del(m14prop_t *p) { CFRelease(p->v); *p = g14p[--g14pn]; }
static OSStatus set_cf(u32 ref, id key, id value, int is_dict) {
    const char *k = key ? cx_cstr(key) : 0;
    if (!k || !value || strlen(k) >= 48 || !obj_exists(ref)) return kParamErr;
    if (CFGetTypeID(value) != (is_dict ? CFDictionaryGetTypeID() : CFDataGetTypeID())) return kParamErr;
    id copy = is_dict ? CFDictionaryCreateCopy(0, value) : CFDataCreateCopy(0, value);
    if (!copy) return -108;
    MIDIObjectRemoveProperty(ref, key);   /* a chave troca de tipo, como no servidor */
    l14();
    m14prop_t *p = p14_find(ref, k);
    if (!p) {
        m14prop_t *n = realloc(g14p, (g14pn + 1) * sizeof *n);
        if (!n) { u14(); CFRelease(copy); return -108; }
        g14p = n;
        p = &g14p[g14pn++];
        p->ref = ref;
        strncpy(p->key, k, sizeof p->key - 1);
        p->key[sizeof p->key - 1] = 0;
    } else CFRelease(p->v);
    p->v = copy;
    p->is_dict = is_dict;
    u14();
    return 0;
}
/* devolve com +1 (regra Copy/Create do CoreMIDI) */
static OSStatus get_cf(u32 ref, id key, id *out, int is_dict) {
    const char *k = key ? cx_cstr(key) : 0;
    if (!k || !out) return kParamErr;
    *out = 0;
    if (!obj_exists(ref)) return kParamErr;
    i32 iv;
    OSStatus base = MIDIObjectGetIntegerProperty(ref, key, &iv);
    int in_base = base == 0 || base == kMIDIWrongPropertyType;   /* a chave existe como inteiro ou texto */
    OSStatus r;
    l14();
    m14prop_t *p = p14_find(ref, k);
    if (p && in_base) { p14_del(p); p = 0; }   /* gravada depois como inteiro/texto: essa vale */
    if (p && p->is_dict == is_dict) { *out = (id)CFRetain(p->v); r = 0; }
    else if (p || in_base) r = kMIDIWrongPropertyType;
    else r = kMIDIUnknownProperty;
    u14();
    return r;
}
OSStatus MIDIObjectSetDataProperty(u32 ref, id key, id data) { return set_cf(ref, key, data, 0); }
OSStatus MIDIObjectGetDataProperty(u32 ref, id key, id *out) { return get_cf(ref, key, out, 0); }
OSStatus MIDIObjectSetDictionaryProperty(u32 ref, id key, id dict) { return set_cf(ref, key, dict, 1); }
OSStatus MIDIObjectGetDictionaryProperty(u32 ref, id key, id *out) { return get_cf(ref, key, out, 1); }

/* ---- cliente interno (envio de SysEx e conexões thru) */
static u32 g14_client, g14_out;
static int io14(void) {
    if (g14_out) return 1;
    if (!g14_client && MIDIClientCreate(cx_str("CoreMIDI"), 0, 0, &g14_client)) return 0;
    return MIDIOutputPortCreate(g14_client, cx_str("saída"), &g14_out) == 0;
}

/* ---- MIDISendSysex: pedaços de até 256 bytes, um pacote por lista, numa fila de fundo */
typedef struct { u32 dest; const u8 *data; u32 bytesToSend; u8 complete; u8 reserved[3]; void (*proc)(void *); void *ref; } sysex_req_t;
typedef struct { u32 dest; u32 *words; u32 wordsToSend; u8 complete; void (*proc)(void *); void *ref; } sysex_ump_t;
static void sysex_run(void *ctx) {
    sysex_req_t *r = ctx;
    u8 buf[4 + 10 + 256 + 8];
    l14();
    int ok = io14();
    u32 out = g14_out;
    u14();
    while (r->bytesToSend && !r->complete) {
        u32 n = r->bytesToSend > 256 ? 256 : r->bytesToSend;
        void *p = MIDIPacketListInit(buf);
        MIDIPacketListAdd(buf, sizeof buf, p, 0, n, r->data);
        if (ok) MIDISend(out, r->dest, buf);
        r->data += n;
        r->bytesToSend -= n;
    }
    r->complete = 1;
    if (r->proc) r->proc(r);
}
OSStatus MIDISendSysex(void *request) {
    sysex_req_t *r = request;
    if (!r || (!r->data && r->bytesToSend)) return kParamErr;
    r->complete = 0;
    dispatch_async_f(dispatch_get_global_queue(0, 0), r, sysex_run);
    return 0;
}
static u32 ump_size(u32 w0) {
    static const u8 sz[16] = {1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4};
    return sz[w0 >> 28];
}
static void ump_run(void *ctx) {
    sysex_ump_t *r = ctx;
    u8 buf[8 + 12 + 64 * 4 + 8];
    l14();
    int ok = io14();
    u32 out = g14_out;
    u14();
    while (r->wordsToSend && !r->complete) {
        u32 n = 0;   /* junta mensagens inteiras até 64 palavras */
        while (n < r->wordsToSend) {
            u32 s = ump_size(r->words[n]);
            if (n + s > r->wordsToSend) s = r->wordsToSend - n;
            if (n + s > 64) break;
            n += s;
        }
        if (!n) n = r->wordsToSend > 64 ? 64 : r->wordsToSend;
        void *p = MIDIEventListInit(buf, 2);
        MIDIEventListAdd(buf, sizeof buf, p, 0, n, r->words);
        if (ok) MIDISendEventList(out, r->dest, buf);
        r->words += n;
        r->wordsToSend -= n;
    }
    r->complete = 1;
    if (r->proc) r->proc(r);
}
OSStatus MIDISendUMPSysex(void *request) {
    sysex_ump_t *r = request;
    if (!r || (!r->words && r->wordsToSend)) return kParamErr;
    r->complete = 0;
    dispatch_async_f(dispatch_get_global_queue(0, 0), r, ump_run);
    return 0;
}
/* as palavras já vêm no formato de dados de 8 bits (tipo 5): o transporte é o mesmo */
OSStatus MIDISendUMPSysex8(void *request) { return MIDISendUMPSysex(request); }

/* ---- MIDIEventListForEachEvent: decodifica cada mensagem UMP para MIDIUniversalMessage (28 bytes) */
typedef struct { u32 type; u8 group; u8 reserved[3]; u8 u[20]; } ump_msg_t;
typedef void (*ump_visitor_t)(void *ctx, u64 ts, ump_msg_t msg);
static void put32(u8 *p, u32 v) { memcpy(p, &v, 4); }
static void put16(u8 *p, u16 v) { memcpy(p, &v, 2); }
static void invalid_msg(ump_msg_t *m, const u32 *w, u32 n, u8 group) {
    memset(m, 0, sizeof *m);
    m->type = 0xFF;
    m->group = group;
    memcpy(m->u, w, 4 * (n > 4 ? 4 : n));
}
static void decode(const u32 *w, u32 n, ump_msg_t *m) {
    u32 w0 = w[0], w1 = n > 1 ? w[1] : 0, mt = w0 >> 28, st = (w0 >> 20) & 0xF;
    u8 grp = (w0 >> 24) & 0xF, b1 = (w0 >> 8) & 0xFF, b2 = w0 & 0xFF;
    memset(m, 0, sizeof *m);
    m->type = mt;
    m->group = grp;
    switch (mt) {
    case 0:   /* utilitárias: sem grupo */
        if (st != 1 && st != 2) { invalid_msg(m, w, n, 0xFF); return; }
        m->group = 0xFF;
        put32(m->u, st);
        put16(m->u + 4, (u16)(w0 & 0xFF));
        return;
    case 1: {
        u8 s = (w0 >> 16) & 0xFF;
        if (s == 0xF1 || s == 0xF3) { put32(m->u, s); m->u[4] = b1 & 0x7F; return; }
        if (s == 0xF2) { put32(m->u, s); put16(m->u + 4, (u16)((b1 & 0x7F) | ((b2 & 0x7F) << 7))); return; }
        invalid_msg(m, w, n, grp);
        return;
    }
    case 2:
        if (st < 8 || st == 0xF) { invalid_msg(m, w, n, grp); return; }
        put32(m->u, st);
        m->u[4] = (w0 >> 16) & 0xF;
        if (st == 0xE) put16(m->u + 8, (u16)((b1 & 0x7F) | ((b2 & 0x7F) << 7)));
        else { m->u[8] = b1 & 0x7F; m->u[9] = st == 0xC || st == 0xD ? 0 : b2 & 0x7F; }
        return;
    case 3:
        if (st > 3) { invalid_msg(m, w, n, grp); return; }
        put32(m->u, st);
        m->u[4] = (w0 >> 16) & 0xF;
        m->u[5] = b1 & 0x7F;
        m->u[6] = b2 & 0x7F;
        for (int i = 0; i < 4; i++) m->u[7 + i] = (w1 >> (24 - 8 * i)) & 0x7F;
        return;
    case 4:
        if (st == 7) { invalid_msg(m, w, n, grp); return; }
        put32(m->u, st);
        m->u[4] = (w0 >> 16) & 0xF;
        switch (st) {
        case 8: case 9:   /* nota: número, tipo de atributo, velocidade de 16 bits, atributo */
            m->u[8] = b1 & 0x7F; m->u[9] = b2; put16(m->u + 10, (u16)(w1 >> 16)); put16(m->u + 12, (u16)w1); break;
        case 0xC:   /* programa: opções, programa, banco de 14 bits */
            m->u[8] = b2; m->u[9] = (w1 >> 24) & 0x7F; put16(m->u + 12, (u16)((w1 & 0x7F) | (((w1 >> 8) & 0x7F) << 7))); break;
        case 0xD: case 0xE: put32(m->u + 8, w1); break;
        case 0xF: m->u[8] = b1 & 0x7F; m->u[9] = b2; break;
        case 0: case 1: case 2: case 3: case 4: case 5:   /* controladores por nota, RPN/NRPN e relativos */
            m->u[8] = b1 & 0x7F; m->u[9] = b2 & 0x7F; put32(m->u + 12, w1); break;
        default:   /* A, B, 6: nota/índice e valor de 32 bits */
            m->u[8] = b1 & 0x7F; put32(m->u + 12, w1); break;
        }
        return;
    case 5: {
        if (st > 3 && st != 8 && st != 9) { invalid_msg(m, w, n, grp); return; }
        u8 raw[16];
        memset(raw, 0, sizeof raw);
        memcpy(raw, w, 4 * (n > 4 ? 4 : n));
        put32(m->u, st);
        m->u[4] = (w0 >> 16) & 0xF;
        m->u[5] = st <= 3 ? b1 : (u8)((w0 >> 16) & 0xFF);
        memcpy(m->u + 6, raw + 3, 13);   /* o mesmo arranjo de bytes que o CoreMIDI do Mac entrega */
        return;
    }
    default:
        invalid_msg(m, w, n, 0xFF);
        return;
    }
}
void MIDIEventListForEachEvent(const void *list, void *visitor, void *ctx) {
    if (!list || !visitor) return;
    const u8 *l = list;
    u32 np;
    memcpy(&np, l + 4, 4);
    const u8 *p = l + 8;
    for (u32 i = 0; i < np; i++) {
        u64 ts;
        u32 wc;
        memcpy(&ts, p, 8);
        memcpy(&wc, p + 8, 4);
        const u32 *w = (const u32 *)(p + 12);
        for (u32 k = 0; k < wc;) {
            u32 s = ump_size(w[k]);
            if (k + s > wc) break;
            ump_msg_t m;
            decode(w + k, s, &m);
            ((ump_visitor_t)visitor)(ctx, ts, m);
            k += s;
        }
        p += 12 + 4 * (uintptr_t)wc;
    }
}

/* ---- MIDIEventPacketSysexBytesForGroup: os bytes de SysEx 7 bits do pacote, com F0/F7 conforme o status */
OSStatus MIDIEventPacketSysexBytesForGroup(const void *pkt, u8 group, id *out) {
    if (!pkt || !out || group > 15) return kParamErr;
    const u8 *p = pkt;
    u32 wc;
    memcpy(&wc, p + 8, 4);
    if (!wc || wc > 64) return kParamErr;
    const u32 *w = (const u32 *)(p + 12);
    u8 bytes[64 / 2 * 6 + 2 * 32];
    u32 nb = 0;
    for (u32 k = 0; k < wc; k += 2) {
        u32 w0 = w[k];
        if (w0 >> 28 != 3 || ((w0 >> 24) & 0xF) != group || k + 2 > wc) return kParamErr;
        u32 st = (w0 >> 20) & 0xF, cnt = (w0 >> 16) & 0xF, w1 = w[k + 1];
        if (cnt > 6) cnt = 6;
        u8 d[6] = {(w0 >> 8) & 0x7F, w0 & 0x7F, (w1 >> 24) & 0x7F, (w1 >> 16) & 0x7F, (w1 >> 8) & 0x7F, w1 & 0x7F};
        if (st == 0 || st == 1) bytes[nb++] = 0xF0;
        for (u32 i = 0; i < cnt; i++) bytes[nb++] = d[i];
        if (st == 0 || st == 3) bytes[nb++] = 0xF7;
    }
    id data = CFDataCreate(0, bytes, nb);
    if (!data) return -108;
    *out = data;
    return 0;
}

/* ---- conexões thru */
typedef struct { u16 transform; i16 param; } xf_t;
typedef struct { u8 ctype, rtype; u16 num; u16 transform; i16 param; } ctlxf_t;
typedef struct { u32 ref; i32 uniq; } thru_ep_t;
typedef struct {
    u32 version, numSources;
    thru_ep_t sources[8];
    u32 numDestinations;
    thru_ep_t destinations[8];
    u8 channelMap[16];
    u8 lowVelocity, highVelocity, lowNote, highNote;
    xf_t noteNumber, velocity, keyPressure, channelPressure, programChange, pitchBend;
    u8 filterOutSysEx, filterOutMTC, filterOutBeatClock, filterOutTuneRequest;
    u8 reserved2[3];
    u8 filterOutAllControls;
    u16 numControlTransforms, numMaps;
    u16 reserved3[4];
} thru_params_t;
_Static_assert(sizeof(thru_params_t) == 204, "MIDIThruConnectionParams");
typedef struct thru {
    u32 ref, port;
    id owner;            /* CFString do dono persistente, ou 0 */
    u8 *params;          /* MIDIThruConnectionParams + controles + mapas */
    u32 size;
    u32 dest[8];
    u32 ndest;
    int in_sysex;
    struct thru *next;
} thru_t;
static thru_t *g14_thru;

void MIDIThruConnectionParamsInitialize(void *p) {
    thru_params_t *t = p;
    if (!t) return;
    memset(t, 0, sizeof *t);
    for (int i = 0; i < 16; i++) t->channelMap[i] = (u8)i;
    t->highNote = 127;
}
static int xform(const xf_t *x, int v, int maxv, const thru_t *c, int *drop) {
    const thru_params_t *tp = (const thru_params_t *)c->params;
    switch (x->transform) {
    case 1: *drop = 1; return v;
    case 8: v += x->param; break;
    case 9: v = (int)(((i64)v * x->param) >> 12); break;
    case 10: if (v < x->param) v = x->param; break;
    case 11: if (v > x->param) v = x->param; break;
    case 12:
        if (x->param >= 0 && x->param < tp->numMaps && v >= 0 && v < 128) {
            const u8 *maps = c->params + sizeof(thru_params_t) + tp->numControlTransforms * sizeof(ctlxf_t);
            v = maps[x->param * 128 + v];
        }
        break;
    default: break;
    }
    if (v < 0) v = 0;
    if (v > maxv) v = maxv;
    return v;
}
static int note_ok(const thru_params_t *t, u8 n) {
    if (t->lowNote <= t->highNote) return n >= t->lowNote && n <= t->highNote;
    return n <= t->highNote || n >= t->lowNote;   /* faixa invertida: tira as notas de dentro */
}
/* uma mensagem (b[0..n)) transformada em o[]; devolve o tamanho ou 0 para descartar */
static u32 thru_msg(thru_t *c, const u8 *b, u32 n, u8 *o) {
    const thru_params_t *t = (const thru_params_t *)c->params;
    u8 s = b[0];
    int drop = 0;
    if (s >= 0xF0) {
        if ((s == 0xF0 || s == 0xF7) && t->filterOutSysEx) return 0;
        if (s == 0xF1 && t->filterOutMTC) return 0;
        if (s >= 0xF8 && s <= 0xFC && t->filterOutBeatClock) return 0;
        if (s == 0xF6 && t->filterOutTuneRequest) return 0;
        memcpy(o, b, n);
        return n;
    }
    u8 ch = t->channelMap[s & 0xF];
    if (ch == 0xFF) return 0;
    u8 hi = s & 0xF0;
    memcpy(o, b, n);
    o[0] = hi | (ch & 0xF);
    if (n < 2) return n;
    switch (hi) {
    case 0x80: case 0x90:
        if (!note_ok(t, b[1])) return 0;
        if (n > 2 && hi == 0x90 && b[2] && t->highVelocity && (b[2] < t->lowVelocity || b[2] > t->highVelocity)) return 0;
        o[1] = (u8)xform(&t->noteNumber, b[1], 127, c, &drop);
        if (n > 2 && hi == 0x90 && b[2]) { int v = xform(&t->velocity, b[2], 127, c, &drop); o[2] = (u8)(v ? v : 1); }
        break;
    case 0xA0:
        if (!note_ok(t, b[1])) return 0;
        o[1] = (u8)xform(&t->noteNumber, b[1], 127, c, &drop);
        if (n > 2) o[2] = (u8)xform(&t->keyPressure, b[2], 127, c, &drop);
        break;
    case 0xB0: {
        if (t->filterOutAllControls) return 0;
        const ctlxf_t *cx = (const ctlxf_t *)(c->params + sizeof(thru_params_t));
        for (u32 i = 0; i < t->numControlTransforms && n > 2; i++) {
            if (cx[i].ctype != 0 || cx[i].num != b[1]) continue;   /* só controles de 7 bits */
            if (cx[i].transform == 2) { o[1] = (u8)(cx[i].param & 0x7F); continue; }
            xf_t x = {cx[i].transform, cx[i].param};
            o[2] = (u8)xform(&x, o[2], 127, c, &drop);
        }
        break;
    }
    case 0xC0: o[1] = (u8)xform(&t->programChange, b[1], 127, c, &drop); break;
    case 0xD0: o[1] = (u8)xform(&t->channelPressure, b[1], 127, c, &drop); break;
    case 0xE0:
        if (n > 2) {
            int v = xform(&t->pitchBend, (b[1] & 0x7F) | (b[2] & 0x7F) << 7, 16383, c, &drop);
            o[1] = v & 0x7F;
            o[2] = (v >> 7) & 0x7F;
        }
        break;
    }
    return drop ? 0 : n;
}
static u32 msg_len(u8 s) {
    if (s < 0xF0) { u8 h = s & 0xF0; return h == 0xC0 || h == 0xD0 ? 2 : 3; }
    if (s == 0xF1 || s == 0xF3) return 2;
    if (s == 0xF2) return 3;
    return 1;
}
static void thru_read(const void *list, void *pref, void *connref) {
    (void)pref;
    l14();
    thru_t *c = g14_thru;
    while (c && c != connref) c = c->next;
    if (!c) { u14(); return; }
    u8 out[4 + 512];
    void *cur = MIDIPacketListInit(out);
    const u8 *l = list;
    u32 np;
    memcpy(&np, l, 4);
    const u8 *p = l + 4;
    const thru_params_t *t = (const thru_params_t *)c->params;
    for (u32 i = 0; i < np && cur; i++) {
        u64 ts;
        u16 len;
        memcpy(&ts, p, 8);
        memcpy(&len, p + 8, 2);
        const u8 *d = p + 10;
        u8 o[256 + 8];
        u32 no = 0;
        for (u32 k = 0; k < len;) {
            if (c->in_sysex || d[k] == 0xF0) {   /* SysEx pode vir em vários pacotes */
                u32 e = k;
                while (e < len && (e == k || d[e] < 0x80 || d[e] == 0xF7)) { if (d[e] == 0xF7) { e++; c->in_sysex = 0; goto fim; } e++; }
                c->in_sysex = 1;
            fim:
                if (!t->filterOutSysEx) { memcpy(o + no, d + k, e - k); no += e - k; }
                k = e;
                continue;
            }
            if (d[k] < 0x80) { k++; continue; }   /* byte de dados solto */
            u32 m = msg_len(d[k]);
            if (k + m > len) m = len - k;
            no += thru_msg(c, d + k, m, o + no);
            k += m;
        }
        if (no) cur = MIDIPacketListAdd(out, sizeof out, cur, ts, no, o);
        p = d + len;
#if defined(__aarch64__)
        p = (const u8 *)(((uintptr_t)p + 3) & ~(uintptr_t)3);
#endif
    }
    u32 dest[8], nd = c->ndest, port = g14_out;
    memcpy(dest, c->dest, sizeof dest);
    u14();
    u32 n_out;
    memcpy(&n_out, out, 4);
    if (n_out) for (u32 i = 0; i < nd; i++) MIDISend(port, dest[i], out);
}
static u32 resolve_ep(thru_ep_t *e) {
    i32 u = 0, type;
    if (e->ref && MIDIObjectGetIntegerProperty(e->ref, (id)kMIDIPropertyUniqueID, &u) == 0) { e->uniq = u; return e->ref; }
    u32 r = 0;
    if (e->uniq && MIDIObjectFindByUniqueID(e->uniq, &r, &type) == 0) { e->ref = r; return r; }
    return 0;
}
static OSStatus thru_apply(thru_t *c, id data) {
    long n = data ? CFDataGetLength(data) : 0;
    if (n < (long)sizeof(thru_params_t)) return kParamErr;
    const thru_params_t *t = (const thru_params_t *)CFDataGetBytePtr(data);
    long need = (long)sizeof(thru_params_t) + t->numControlTransforms * (long)sizeof(ctlxf_t) + t->numMaps * 128L;
    if (n < need || t->numSources > 8 || t->numDestinations > 8) return kParamErr;
    u8 *p = malloc((size_t)need);
    if (!p) return -108;
    memcpy(p, t, (size_t)need);
    thru_params_t *tp = (thru_params_t *)p;
    if (c->port) MIDIPortDispose(c->port);
    c->port = 0;
    if (MIDIInputPortCreate(g14_client, cx_str("thru"), (void *)thru_read, 0, &c->port)) { free(p); return -108; }
    for (u32 i = 0; i < tp->numSources; i++) {
        u32 s = resolve_ep(&tp->sources[i]);
        if (s) MIDIPortConnectSource(c->port, s, c);
    }
    c->ndest = 0;
    for (u32 i = 0; i < tp->numDestinations; i++) {
        u32 d = resolve_ep(&tp->destinations[i]);
        if (d) c->dest[c->ndest++] = d;
    }
    free(c->params);
    c->params = p;
    c->size = (u32)need;
    c->in_sysex = 0;
    return 0;
}
OSStatus MIDIThruConnectionCreate(id owner, id params, u32 *out) {
    if (!out) return kParamErr;
    *out = 0;
    if (!params || CFDataGetLength(params) < (long)sizeof(thru_params_t)) return kParamErr;
    l14();
    if (!io14()) { u14(); return -108; }
    thru_t *c = calloc(1, sizeof *c);
    OSStatus r = c ? 0 : -108;
    if (c) {
        c->next = g14_thru;   /* entra na lista antes de ligar as fontes: o leitor procura por ela */
        g14_thru = c;
        r = thru_apply(c, params);
        if (!r) c->ref = cx_midi_obj_novo(K_THRU, 0, 0);
        if (r || !c->ref) {
            g14_thru = c->next;
            if (c->port) MIDIPortDispose(c->port);
            free(c->params);
            free(c);
            if (!r) r = -108;
        } else {
            c->owner = owner ? (id)CFRetain(owner) : 0;
            *out = c->ref;
        }
    }
    u14();
    return r;
}
static thru_t **thru_find(u32 ref) {
    thru_t **pp = &g14_thru;
    while (*pp && (*pp)->ref != ref) pp = &(*pp)->next;
    return *pp ? pp : 0;
}
OSStatus MIDIThruConnectionDispose(u32 ref) {
    l14();
    thru_t **pp = thru_find(ref);
    if (!pp) { u14(); return kParamErr; }
    thru_t *c = *pp;
    *pp = c->next;
    MIDIPortDispose(c->port);
    cx_midi_obj_fim(c->ref);
    u14();
    if (c->owner) CFRelease(c->owner);
    free(c->params);
    free(c);
    return 0;
}
OSStatus MIDIThruConnectionGetParams(u32 ref, id *out) {
    if (!out) return kParamErr;
    *out = 0;
    l14();
    thru_t **pp = thru_find(ref);
    if (!pp) { u14(); return kParamErr; }
    thru_t *c = *pp;
    thru_params_t *tp = (thru_params_t *)c->params;
    for (u32 i = 0; i < tp->numSources; i++) resolve_ep(&tp->sources[i]);
    for (u32 i = 0; i < tp->numDestinations; i++) resolve_ep(&tp->destinations[i]);
    *out = CFDataCreate(0, c->params, c->size);
    u14();
    return *out ? 0 : -108;
}
OSStatus MIDIThruConnectionSetParams(u32 ref, id params) {
    l14();
    thru_t **pp = thru_find(ref);
    OSStatus r = pp ? thru_apply(*pp, params) : kParamErr;
    u14();
    return r;
}
OSStatus MIDIThruConnectionFind(id owner, id *out) {
    if (!owner || !out) return kParamErr;
    u32 refs[256];
    u32 n = 0;
    l14();
    for (thru_t *c = g14_thru; c && n < 256; c = c->next)
        if (c->owner && CFEqual(c->owner, owner)) refs[n++] = c->ref;
    u14();
    *out = CFDataCreate(0, (const u8 *)refs, (long)n * 4);
    return *out ? 0 : -108;
}
