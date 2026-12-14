/*
 * mOS libSystem — IOKit energia: asserções do IOPMLib, eventos agendados, ajustes de sono, carga do sistema e
 * fontes de energia (IOPowerSources).
 *
 * O que é real:
 *   - asserções (IOPMAssertionCreate*, Retain/Release, SetProperty, CopyProperties, CopyAssertionsByProcess/ByType,
 *     CopyAssertionsStatus): uma tabela do processo com tipo, nome, nível, tempo limite e ação de tempo esgotado,
 *     como o powerd guarda. O mOS não tem sono ocioso, então elas não mudam o comportamento da máquina; servem
 *     para o app consultar e soltar o que criou;
 *   - carga do sistema (IOGetSystemLoadAdvisory): a carga média do kernel (vm.loadavg) dividida pelos núcleos;
 *   - sono: o mOS não dorme (IOPMrootDomain com IOSleepSupported falso no registro), então IOPMSleepEnabled é falso
 *     e os tempos de sono (IOPMGetAggressiveness) são 0, "nunca";
 *   - fontes de energia: o kernel lê a bateria só para a barra de menus e não a publica por syscall, então o
 *     processo vê o que o cg_corpus.c já responde: ligado na tomada, sem bateria nem UPS.
 *
 * Agendar ligar/acordar (IOPMSchedulePowerEvent) pede o RTC de despertar que o mOS não programa: o macOS recusa a
 * quem não é root (kIOReturnNotPrivileged) e aqui o root recebe kIOReturnUnsupported.
 */
#include "iokit_priv.h"

int getpid(void);
int geteuid(void);
int getloadavg(double avg[], int nelem);
int sysctlbyname(const char *name, void *old, size_t *oldlen, void *newp, size_t newlen);
double CFAbsoluteTimeGetCurrent(void);
void *CFRunLoopSourceCreate(void *alloc, long order, void *ctx);
int snprintf(char *b, size_t n, const char *fmt, ...);

typedef u32 IOPMAssertionID;
#define IOPM_NULL_ASSERTION 0u
#define IOPM_LEVEL_ON 255u

/* ================================================================ asserções */
#define MAX_ASSERT 64
typedef struct {
    IOPMAssertionID aid;    /* 0 = vaga livre */
    int refs;
    id props;               /* NSMutableDictionary com as chaves kIOPMAssertion*Key */
    double created, deadline;   /* CFAbsoluteTime; deadline 0 = sem tempo limite */
} assert_t;
static assert_t g_as[MAX_ASSERT];
static IOPMAssertionID g_next = 0x10001;
static volatile int g_lock;
static void lk(void) { while (__sync_lock_test_and_set(&g_lock, 1)) { } }
static void ulk(void) { __sync_lock_release(&g_lock); }

static id dget(id d, const char *k) { return d ? MSG(id, d, "objectForKey:", cx_str(k)) : 0; }
static void dset(id d, const char *k, id v) { if (d && v) MSG(void, d, "setObject:forKey:", v, cx_str(k)); }
static long arr_count(id a) { return a ? (long)MSG0(u64, a, "count") : 0; }

static const char *const k_types[] = {
    "PreventUserIdleSystemSleep", "PreventUserIdleDisplaySleep", "PreventSystemSleep", "NoIdleSleepAssertion",
    "NoDisplaySleepAssertion", "UserIsActive", "NetworkClientActive", "BackgroundTask", "ApplePushServiceTask",
    "InteractivePushServiceTask", "PreventDiskIdle", "DenySystemSleep", "ExternalMedia",
};

/* tempo esgotado: a ação padrão (kIOPMAssertionTimeoutActionRelease) solta a asserção; TurnOff baixa o nível;
 * Log só registra. Chamado com o lock. */
static void expire_locked(void) {
    double now = CFAbsoluteTimeGetCurrent();
    for (int i = 0; i < MAX_ASSERT; i++) {
        assert_t *a = &g_as[i];
        if (!a->aid || !a->deadline || now < a->deadline) continue;
        id act = dget(a->props, "TimeoutAction");
        const char *s = act ? cx_cstr(act) : 0;
        a->deadline = 0;
        dset(a->props, "AssertTimedOutWhen", MSG(id, (id)cx_class_named("NSDate"), "dateWithTimeIntervalSinceReferenceDate:", now));
        if (s && !strcmp(s, "TimeoutActionTurnOff")) { dset(a->props, "AssertLevel", iok_num(0)); continue; }
        if (s && !strcmp(s, "TimeoutActionLog")) continue;
        objc_release(a->props);
        memset(a, 0, sizeof *a);
    }
}
static assert_t *find_locked(IOPMAssertionID aid) {
    if (!aid) return 0;
    for (int i = 0; i < MAX_ASSERT; i++) if (g_as[i].aid == aid) return &g_as[i];
    return 0;
}
static int known_type(const char *t) {
    if (!t) return 0;
    for (unsigned i = 0; i < sizeof k_types / sizeof k_types[0]; i++) if (!strcmp(t, k_types[i])) return 1;
    /* nomes antigos (IOPMAssertionCreate, 10.5) */
    return !strcmp(t, "NoIdleSleepAssertion") || !strcmp(t, "NoDisplaySleepAssertion");
}
/* cria a partir do dicionário de propriedades (kIOPMAssertionTypeKey é obrigatória) */
static IOReturn create_from(id props, IOPMAssertionID *out) {
    if (!out) return kIOReturnBadArgument;
    *out = IOPM_NULL_ASSERTION;
    id type = dget(props, "AssertType");
    if (!type || !cx_is_str(type)) return kIOReturnBadArgument;
    if (!known_type(cx_cstr(type))) return kIOReturnUnsupported;
    id p = MSG0(id, props, "mutableCopy");
    if (!p) return kIOReturnNoMemory;
    if (!dget(p, "AssertLevel")) dset(p, "AssertLevel", iok_num(IOPM_LEVEL_ON));
    if (!dget(p, "AssertName")) dset(p, "AssertName", iok_str(""));
    dset(p, "AssertPID", iok_num(getpid()));
    double now = CFAbsoluteTimeGetCurrent();
    dset(p, "AssertStartWhen", MSG(id, (id)cx_class_named("NSDate"), "dateWithTimeIntervalSinceReferenceDate:", now));
    int ok;
    i64 tmo = iok_int_of(dget(p, "TimeoutSeconds"), &ok);
    lk();
    expire_locked();
    assert_t *slot = 0;
    for (int i = 0; i < MAX_ASSERT; i++) if (!g_as[i].aid) { slot = &g_as[i]; break; }
    if (!slot) { ulk(); objc_release(p); return kIOReturnNoMemory; }
    slot->aid = g_next++;
    if (!g_next) g_next = 0x10001;
    slot->refs = 1;
    slot->props = p;
    slot->created = now;
    slot->deadline = ok && tmo > 0 ? now + (double)tmo : 0;
    dset(p, "AssertionId", iok_num(slot->aid));
    *out = slot->aid;
    ulk();
    return kIOReturnSuccess;
}

IOReturn IOPMAssertionCreateWithProperties(id props, IOPMAssertionID *out) {
    if (!out) return kIOReturnBadArgument;
    if (!props || CFGetTypeID(props) != 18) { *out = IOPM_NULL_ASSERTION; return kIOReturnBadArgument; }
    return create_from(props, out);
}
IOReturn IOPMAssertionCreateWithDescription(id type, id name, id details, id human, id loc, double timeout,
                                            id action, IOPMAssertionID *out) {
    if (!out) return kIOReturnBadArgument;
    id d = iok_dict();
    dset(d, "AssertType", type);
    dset(d, "AssertName", name);
    dset(d, "Details", details);
    dset(d, "HumanReadableReason", human);
    dset(d, "BundlePath", loc);
    if (timeout > 0) dset(d, "TimeoutSeconds", iok_num((i64)timeout));
    dset(d, "TimeoutAction", action);
    IOReturn r = create_from(d, out);
    objc_release(d);
    return r;
}
/* level é IOPMAssertionLevel (u32): 0 = desligada, 255 = ligada */
IOReturn IOPMAssertionCreateWithName(id type, u32 level, id name, IOPMAssertionID *out) {
    if (!out) return kIOReturnBadArgument;
    if (level != 0 && level != IOPM_LEVEL_ON) { *out = IOPM_NULL_ASSERTION; return kIOReturnBadArgument; }
    id d = iok_dict();
    dset(d, "AssertType", type);
    dset(d, "AssertName", name);
    dset(d, "AssertLevel", iok_num(level));
    IOReturn r = create_from(d, out);
    objc_release(d);
    return r;
}
/* a forma de 10.5, sem nome */
IOReturn IOPMAssertionCreate(id type, u32 level, IOPMAssertionID *out) {
    return IOPMAssertionCreateWithName(type, level, cx_str("IOPMAssertionCreate"), out);
}
/* atividade de rede: tipo NetworkClientActive, como o macOS */
IOReturn IOPMDeclareNetworkClientActivity(id name, IOPMAssertionID *out) {
    return IOPMAssertionCreateWithName(cx_str("NetworkClientActive"), IOPM_LEVEL_ON, name, out);
}
void IOPMAssertionRetain(IOPMAssertionID aid) {
    lk();
    assert_t *a = find_locked(aid);
    if (a) a->refs++;
    ulk();
}
IOReturn IOPMAssertionRelease(IOPMAssertionID aid) {
    lk();
    assert_t *a = find_locked(aid);
    if (!a) { ulk(); return kIOReturnNotFound; }
    if (--a->refs <= 0) {
        objc_release(a->props);
        memset(a, 0, sizeof *a);
    }
    ulk();
    return kIOReturnSuccess;
}
IOReturn IOPMAssertionSetProperty(IOPMAssertionID aid, id key, id value) {
    if (!key) return kIOReturnBadArgument;
    lk();
    expire_locked();
    assert_t *a = find_locked(aid);
    if (!a) { ulk(); return kIOReturnNotFound; }
    const char *k = cx_cstr(key);
    if (k && (!strcmp(k, "AssertType") || !strcmp(k, "AssertPID") || !strcmp(k, "AssertionId"))) { ulk(); return kIOReturnNotPermitted; }
    if (value) MSG(void, a->props, "setObject:forKey:", value, key);
    else MSG(void, a->props, "removeObjectForKey:", key);
    if (k && !strcmp(k, "TimeoutSeconds")) {
        int ok;
        i64 t = iok_int_of(value, &ok);
        a->deadline = ok && t > 0 ? CFAbsoluteTimeGetCurrent() + (double)t : 0;
    }
    ulk();
    return kIOReturnSuccess;
}
id IOPMAssertionCopyProperties(IOPMAssertionID aid) {
    lk();
    expire_locked();
    assert_t *a = find_locked(aid);
    id r = a ? MSG0(id, a->props, "copy") : 0;
    ulk();
    return r;
}
/* cópia das asserções vivas (com o lock) */
static id snapshot_locked(const char *only_type) {
    id arr = cx_arr_new(0);
    for (int i = 0; i < MAX_ASSERT; i++) {
        if (!g_as[i].aid) continue;
        if (only_type) {
            id t = dget(g_as[i].props, "AssertType");
            if (!t || strcmp(cx_cstr(t), only_type)) continue;
        }
        id c = MSG0(id, g_as[i].props, "copy");
        cx_arr_add(arr, c);
        objc_release(c);
    }
    return arr;
}
/* { pid: [propriedades...] }: só este processo é visível (o mOS não publica as asserções dos outros) */
IOReturn IOPMCopyAssertionsByProcess(id *out) {
    if (!out) return kIOReturnBadArgument;
    lk();
    expire_locked();
    id arr = snapshot_locked(0);
    ulk();
    id d = iok_dict();
    if (arr_count(arr)) MSG(void, d, "setObject:forKey:", arr, iok_num(getpid()));
    objc_release(arr);
    *out = d;
    return kIOReturnSuccess;
}
IOReturn IOPMCopyAssertionsByProcessWithAllocator(id *out, void *alloc) { (void)alloc; return IOPMCopyAssertionsByProcess(out); }
IOReturn IOPMCopyAssertionsByType(id type, id *out) {
    if (!out) return kIOReturnBadArgument;
    *out = 0;
    if (!type || !cx_is_str(type)) return kIOReturnBadArgument;
    lk();
    expire_locked();
    id arr = snapshot_locked(cx_cstr(type));
    ulk();
    if (!arr_count(arr)) { objc_release(arr); return kIOReturnSuccess; }
    *out = arr;
    return kIOReturnSuccess;
}
/* { tipo: 0 | 255 } para cada tipo conhecido: ligado se alguma asserção daquele tipo está com nível 255 */
IOReturn IOPMCopyAssertionsStatus(id *out) {
    if (!out) return kIOReturnBadArgument;
    id d = iok_dict();
    for (unsigned t = 0; t < sizeof k_types / sizeof k_types[0]; t++) dset(d, k_types[t], iok_num(0));
    lk();
    expire_locked();
    for (int i = 0; i < MAX_ASSERT; i++) {
        if (!g_as[i].aid) continue;
        int ok;
        if (iok_int_of(dget(g_as[i].props, "AssertLevel"), &ok) != IOPM_LEVEL_ON) continue;
        id t = dget(g_as[i].props, "AssertType");
        if (t) MSG(void, d, "setObject:forKey:", iok_num(IOPM_LEVEL_ON), t);
    }
    ulk();
    *out = d;
    return kIOReturnSuccess;
}

/* ================================================================ eventos agendados */
static IOReturn need_root(void) { return geteuid() ? kIOReturnNotPrivileged : kIOReturnUnsupported; }
IOReturn IOPMSchedulePowerEvent(id when, id my_id, id type) {
    (void)my_id;
    if (!when || !type) return kIOReturnBadArgument;
    return need_root();
}
/* nada foi agendado (SchedulePowerEvent nunca aceita), então não há o que cancelar */
IOReturn IOPMCancelScheduledPowerEvent(id when, id my_id, id type) {
    (void)my_id;
    if (!when || !type) return kIOReturnBadArgument;
    return kIOReturnNotFound;
}
id IOPMCopyScheduledPowerEvents(void) { return 0; }      /* NULL: nenhum evento */

/* ================================================================ sono e ajustes */
/* o mOS não dorme sozinho: os tempos (kPMMinutesToSleep, ToDim, ToSpinDown) são 0 = nunca */
IOReturn IOPMGetAggressiveness(u32 fb, unsigned long type, unsigned long *aggr) {
    (void)fb; (void)type;
    if (!aggr) return kIOReturnBadArgument;
    *aggr = 0;
    return kIOReturnSuccess;
}
IOReturn IOPMSetAggressiveness(u32 fb, unsigned long type, unsigned long aggr) { (void)fb; (void)type; (void)aggr; return need_root(); }
int IOPMSleepEnabled(void) { return 0; }
/* sem sensores térmicos expostos ao userland: nível normal (kIOPMThermalLevelNormal) */
IOReturn IOPMGetThermalWarningLevel(u32 *level) {
    if (!level) return kIOReturnBadArgument;
    *level = 0;
    return kIOReturnSuccess;
}
/* IOPMCopyBatteryInfo: no macOS atual devolve kIOReturnUnsupported em toda máquina (a interface antiga de PMU);
 * aqui não há bateria de todo jeito */
IOReturn IOPMCopyBatteryInfo(u32 main_port, id *info) {
    (void)main_port;
    if (info) *info = 0;
    return kIOReturnUnsupported;
}

/* Preferências de energia (IOPMLibPrivate). O formato é o do IOPMCopyPMPreferences: um dicionário por fonte de
 * energia. A máquina só tem "AC Power" (sem bateria nem UPS) e não dorme sozinha: os temporizadores são 0
 * (nunca), como IOPMGetAggressiveness responde, e acordar pela rede ou pelo botão não existe. */
static void pm_set_num(id d, const char *k, i64 v) { id n = iok_num(v); dset(d, k, n); objc_release(n); }
id IOPMCopyActivePMPreferences(void) {
    id ac = iok_dict();
    pm_set_num(ac, "System Sleep Timer", 0);
    pm_set_num(ac, "Display Sleep Timer", 0);
    pm_set_num(ac, "Disk Sleep Timer", 0);
    pm_set_num(ac, "Wake On LAN", 0);
    pm_set_num(ac, "Wake On AC Change", 0);
    pm_set_num(ac, "Automatic Restart On Power Loss", 0);
    pm_set_num(ac, "Sleep On Power Button", 0);
    pm_set_num(ac, "Hibernate Mode", 0);
    pm_set_num(ac, "PrioritizeNetworkReachabilityOverSleep", 0);
    pm_set_num(ac, "TTYSPreventSleep", 1);
    id all = iok_dict();
    dset(all, "AC Power", ac);
    objc_release(ac);
    return all;
}
/* ajustes do sistema inteiro: o sono está desligado (IOPMSleepEnabled é falso) */
id IOPMCopySystemPowerSettings(void) {
    id d = iok_dict();
    id yes = iok_bool(1);
    dset(d, "SleepDisabled", yes);
    objc_release(yes);
    return d;
}
/* gravar pede root no macOS; o root recebe kIOReturnUnsupported porque o mOS não guarda esses ajustes */
IOReturn IOPMSetSystemPowerSetting(id key, id value) {
    if (!key || !value) return kIOReturnBadArgument;
    return need_root();
}

/* ================================================================ IOPMConnection (sono e despertar) */
/* O cliente recebe o aviso antes de dormir e depois de acordar, com um token para confirmar. O processo do mOS não
 * recebe esses eventos (o repouso é decidido no kernel, kernel/dev/pm.c), então o handler nunca é chamado e as
 * capacidades são as de máquina acordada: CPU, vídeo, áudio, rede e disco (kIOPMCapability*). */
#define IOPM_CAP_FULL 0x1Fu
typedef struct { u32 magic; u32 interests; id name; void *handler, *param, *queue; } pmconn_t;
#define PMCONN_MAGIC 0x504d434eu
void *malloc(size_t n);
void free(void *p);
IOReturn IOPMConnectionCreate(id name, u32 interests, void **out) {
    if (!out) return kIOReturnBadArgument;
    *out = 0;
    pmconn_t *c = malloc(sizeof *c);
    if (!c) return kIOReturnNoMemory;
    memset(c, 0, sizeof *c);
    c->magic = PMCONN_MAGIC;
    c->interests = interests;
    c->name = name ? objc_retain(name) : 0;
    *out = c;
    return kIOReturnSuccess;
}
static pmconn_t *pmconn(void *p) { pmconn_t *c = p; return c && c->magic == PMCONN_MAGIC ? c : 0; }
IOReturn IOPMConnectionSetNotification(void *conn, void *param, void *handler) {
    pmconn_t *c = pmconn(conn);
    if (!c) return kIOReturnBadArgument;
    c->param = param;
    c->handler = handler;
    return kIOReturnSuccess;
}
IOReturn IOPMConnectionSetDispatchQueue(void *conn, void *queue) {
    pmconn_t *c = pmconn(conn);
    if (!c) return kIOReturnBadArgument;
    c->queue = queue;
    return kIOReturnSuccess;
}
IOReturn IOPMConnectionScheduleWithRunLoop(void *conn, void *rl, id mode) { (void)rl; (void)mode; return pmconn(conn) ? kIOReturnSuccess : kIOReturnBadArgument; }
IOReturn IOPMConnectionUnscheduleFromRunLoop(void *conn, void *rl, id mode) { (void)rl; (void)mode; return pmconn(conn) ? kIOReturnSuccess : kIOReturnBadArgument; }
/* nenhum evento foi entregue, então nenhum token está pendente */
IOReturn IOPMConnectionAcknowledgeEvent(void *conn, u32 token) { (void)token; return pmconn(conn) ? kIOReturnSuccess : kIOReturnBadArgument; }
IOReturn IOPMConnectionAcknowledgeEventWithOptions(void *conn, u32 token, id opts) { (void)opts; return IOPMConnectionAcknowledgeEvent(conn, token); }
IOReturn IOPMConnectionRelease(void *conn) {
    pmconn_t *c = pmconn(conn);
    if (!c) return kIOReturnBadArgument;
    if (c->name) objc_release(c->name);
    c->magic = 0;
    free(c);
    return kIOReturnSuccess;
}
u32 IOPMConnectionGetSystemCapabilities(void) { return IOPM_CAP_FULL; }

/* ================================================================ carga do sistema */
/* IOSystemLoadAdvisoryLevel: 1 = ruim, 2 = ok, 3 = ótima. A parte do usuário vem da carga média por núcleo;
 * bateria (na tomada) e temperatura (sem aviso) ficam em ótima */
enum { LOAD_BAD = 1, LOAD_OK = 2, LOAD_GREAT = 3 };
static int user_level(void) {
    double avg[1];
    int ncpu = 1;
    size_t len = sizeof ncpu;
    if (sysctlbyname("hw.ncpu", &ncpu, &len, 0, 0) != 0 || ncpu < 1) ncpu = 1;
    if (getloadavg(avg, 1) != 1) return LOAD_OK;
    double per = avg[0] / (double)ncpu;
    return per < 0.5 ? LOAD_GREAT : per < 1.0 ? LOAD_OK : LOAD_BAD;
}
int IOGetSystemLoadAdvisory(void) { return user_level(); }
id IOCopySystemLoadAdvisoryDetailed(void) {
    int u = user_level();
    id d = iok_dict();
    dset(d, "UserLevel", iok_num(u));
    dset(d, "BatteryLevel", iok_num(LOAD_GREAT));
    dset(d, "ThermalLevel", iok_num(LOAD_GREAT));
    dset(d, "CombinedLevel", iok_num(u));
    return d;
}

/* ================================================================ fontes de energia */
/* O instantâneo (IOPSCopyPowerSourcesInfo) é um dicionário com a fonte que alimenta a máquina e a lista de
 * fontes: as que o próprio processo publicou com IOPSCreatePowerSource (iokit_onda5.c), e nenhuma outra, como um
 * Mac de mesa sem UPS. IOPSGetProvidingPowerSourceType (cg_corpus.c) aceita qualquer instantâneo e diz "AC Power". */
id cx_iops_lista(void);
id cx_iops_descricao(id ps);
id IOPSCopyPowerSourcesInfo(void) {
    id d = iok_dict();
    dset(d, "Providing Power Source", iok_str("AC Power"));
    id l = cx_iops_lista();
    dset(d, "List", l);
    objc_release(l);
    return d;
}
id IOPSCopyPowerSourcesList(id blob) {
    (void)blob;
    return cx_iops_lista();
}
/* cada item da lista é a própria descrição da fonte */
id IOPSGetPowerSourceDescription(id blob, id ps) { (void)blob; return cx_iops_descricao(ps); }
/* a fonte nunca muda (sem bateria nem UPS), então o callback não é chamado; a fonte é real para o app poder
 * pôr e tirar do run loop */
typedef struct {
    long version; void *info;
    void *retain, *release, *copyDescription, *equal, *hash;
    void *schedule, *cancel;
    void (*perform)(void *info);
} ps_src_ctx_t;
static void ps_perform(void *info) { (void)info; }
void *IOPSNotificationCreateRunLoopSource(void *cb, void *ctx) {
    if (!cb) return 0;
    ps_src_ctx_t c;
    memset(&c, 0, sizeof c);
    c.info = ctx;
    c.perform = ps_perform;
    return CFRunLoopSourceCreate(0, 0, &c);
}
