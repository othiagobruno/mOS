/*
 * mOS libSystem — libsystem_kernel: os posix_spawnattr_*_np/_ext que faltavam.
 *
 * O posix_spawnattr_t do mOS é um ponteiro para o bloco de extra.c (magic + flags), e o SYS_SPAWNVEC só leva as
 * flags. Os atributos estendidos ficam numa tabela daqui, ligada ao bloco (a chave é o ponteiro de dentro do
 * posix_spawnattr_t): o setter confere o atributo (posix_spawnattr_getflags devolve 0 só para um bloco válido),
 * grava o valor e o getter devolve o que foi gravado. O kernel do mOS não aplica nenhum deles ao filho (persona,
 * uid/gid, jetsam, limites de recursos, política de crash, região compartilhada, arquitetura preferida...): o
 * spawn segue com as flags, como já acontecia com setpgroup/setsigmask em extra.c.
 * Os getters de pgroup/sigdefault/sigmask devolvem o que o kernel aplica: grupo 0 (o do pai) e conjuntos vazios.
 *
 * Risco conhecido: posix_spawnattr_destroy (extra.c) não avisa esta tabela; uma entrada só some quando a tabela
 * enche (a mais antiga é reciclada) ou quando cx_spawnattr_np_forget é chamada. Um bloco novo no mesmo endereço de um
 * destruído herdaria os valores velhos; o relatório da onda pede a chamada no destroy.
 * Não compilado nem rodado nesta onda.
 */
#include "sys.h"

#define E_INVAL 22
#define E_NOMEM 12
#define E_NOTSUP 45

void *malloc(size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
size_t strlen(const char *);
int posix_spawnattr_getflags(const void *, short *);

enum {
    K_PTRAUTH_A, K_DARWIN_ROLE, K_QOS_CLAMP, K_SR_CONFIG, K_SR_NS, K_ARCHPREF_N, K_CPUMON_PCT, K_CPUMON_INT,
    K_PCONTROL, K_PROCTYPE, K_4K, K_ALT_ROSETTA, K_CONCLAVE_MEM, K_CRASH_DEADLINE, K_CRASH_BEH, K_CRASH_CNT_TO,
    K_CRASH_CNT_MAX, K_FDLIM_SOFT, K_FDLIM_HARD, K_GID, K_IMPWATCH, K_JETSAM_TTR, K_KQWL_SOFT, K_KQWL_HARD,
    K_LAUNCH_TYPE, K_MAX_ADDR, K_PERSONA_GID, K_PERSONA_ID, K_PERSONA_FLAGS, K_PERSONA_UID, K_PLATFORM,
    K_PLATFORM_FLAGS, K_PORTLIM_SOFT, K_PORTLIM_HARD, K_PTRAUTH_PORT, K_REGPORTS_N, K_TASK_SEC, K_TELEMETRY,
    K_THRLIM_SOFT, K_THRLIM_HARD, K_UID, K_SANITIZERS, K_SECSHIMS, K_VENV, K_AUDIT_PORT, K_COALITION,
    K_COALITION_ROLE, K_DATALESS, K_JETSAM_FLAGS, K_JETSAM_PRIO, K_JETSAM_ACTIVE, K_JETSAM_INACTIVE, K_NOSMT,
    K_GROUPS_N, K_PERSONA_GROUPS_N, K_N
};
#define NGRP 16
#define NARCH 4
typedef struct {
    void *key;                       /* o bloco de extra.c */
    u64 seq;
    u64 v[K_N];
    u32 set[(K_N + 31) / 32];
    int arch[NARCH], subarch[NARCH];
    u32 groups[NGRP], pgroups[NGRP];
    u32 regports[3];
    char conclave[64];
    char login[256];
    char *root_path;
    void *macpolicy; size_t macpolicy_len;
} sx_t;
#define NSX 32
static sx_t g_sx[NSX];
static u64 g_seq;
static volatile int g_lk;
static void lk(void) { while (__atomic_exchange_n(&g_lk, 1, __ATOMIC_ACQUIRE)) ; }
static void ulk(void) { __atomic_store_n(&g_lk, 0, __ATOMIC_RELEASE); }

static void *keyof(const void *attr) {
    short f;
    if (!attr || posix_spawnattr_getflags(attr, &f) != 0) return 0;
    return *(void *const *)attr;
}
static void sx_clear(sx_t *s) { free(s->root_path); free(s->macpolicy); memset(s, 0, sizeof *s); }
/* acha (ou cria, com make) a entrada do atributo; devolve com a trava tomada */
static sx_t *sx_get(const void *attr, int make) {
    void *k = keyof(attr);
    if (!k) return 0;
    lk();
    sx_t *old = &g_sx[0];
    for (int i = 0; i < NSX; i++) {
        if (g_sx[i].key == k) return &g_sx[i];
        if (g_sx[i].seq < old->seq) old = &g_sx[i];
    }
    if (!make) { ulk(); return 0; }
    sx_t *s = 0;
    for (int i = 0; i < NSX && !s; i++) if (!g_sx[i].key) s = &g_sx[i];
    if (!s) { s = old; sx_clear(s); }
    s->key = k;
    s->seq = ++g_seq;
    return s;
}
void cx_spawnattr_np_forget(void *attr_block) {
    lk();
    for (int i = 0; i < NSX; i++) if (g_sx[i].key && g_sx[i].key == attr_block) sx_clear(&g_sx[i]);
    ulk();
}
static int put(void *attr, int k, u64 v) {
    sx_t *s = sx_get(attr, 1);
    if (!s) return E_INVAL;
    s->v[k] = v;
    s->set[k / 32] |= 1u << (k % 32);
    ulk();
    return 0;
}
static int get(const void *attr, int k, u64 *v, u64 dflt) {
    if (!v) return E_INVAL;
    if (!keyof(attr)) return E_INVAL;
    sx_t *s = sx_get(attr, 0);
    *v = s && (s->set[k / 32] & (1u << (k % 32))) ? s->v[k] : dflt;
    if (s) ulk();
    return 0;
}
#define SET1(name, K, T) int name(void *a, T x) { return put(a, K, (u64)x); }
#define SET2(name, K1, K2, T1, T2) int name(void *a, T1 x, T2 y) { int r = put(a, K1, (u64)x); return r ? r : put(a, K2, (u64)y); }
#define GET1(name, K, T, D) int name(const void *a, T *x) { u64 v; int r = get(a, K, &v, (u64)(D)); if (!r) *x = (T)v; return r; }

SET1(posix_spawnattr_disable_ptr_auth_a_keys_np, K_PTRAUTH_A, u32)
SET1(posix_spawnattr_set_darwin_role_np, K_DARWIN_ROLE, u64)
GET1(posix_spawnattr_get_darwin_role_np, K_DARWIN_ROLE, u64, 0)
SET1(posix_spawnattr_set_qos_clamp_np, K_QOS_CLAMP, u64)
GET1(posix_spawnattr_get_qos_clamp_np, K_QOS_CLAMP, u64, 0)
SET1(posix_spawnattr_set_shared_region_config_np, K_SR_CONFIG, u64)
GET1(posix_spawnattr_get_shared_region_config_np, K_SR_CONFIG, u64, 0)
SET1(posix_spawnattr_set_shared_region_namespace_np, K_SR_NS, u64)
GET1(posix_spawnattr_get_shared_region_namespace_np, K_SR_NS, u64, 0)
SET1(posix_spawnattr_setpcontrol_np, K_PCONTROL, int)
GET1(posix_spawnattr_getpcontrol_np, K_PCONTROL, int, 0)
SET1(posix_spawnattr_setprocesstype_np, K_PROCTYPE, int)
GET1(posix_spawnattr_getprocesstype_np, K_PROCTYPE, int, 0)
SET1(posix_spawnattr_set_4k_page_size_np, K_4K, int)
SET1(posix_spawnattr_set_alt_rosetta_np, K_ALT_ROSETTA, u32)
SET1(posix_spawnattr_set_conclavememlimit_ext, K_CONCLAVE_MEM, u32)
SET1(posix_spawnattr_set_crash_behavior_deadline_np, K_CRASH_DEADLINE, u64)
SET1(posix_spawnattr_set_crash_behavior_np, K_CRASH_BEH, u32)
SET2(posix_spawnattr_set_crash_count_np, K_CRASH_CNT_TO, K_CRASH_CNT_MAX, u32, u32)
SET2(posix_spawnattr_set_filedesclimit_ext, K_FDLIM_SOFT, K_FDLIM_HARD, u32, u32)
SET2(posix_spawnattr_set_kqworklooplimit_ext, K_KQWL_SOFT, K_KQWL_HARD, u32, u32)
SET2(posix_spawnattr_set_portlimits_ext, K_PORTLIM_SOFT, K_PORTLIM_HARD, u32, u32)
SET2(posix_spawnattr_set_threadlimit_ext, K_THRLIM_SOFT, K_THRLIM_HARD, u32, u32)
SET1(posix_spawnattr_set_gid_np, K_GID, u32)
SET1(posix_spawnattr_set_uid_np, K_UID, u32)
SET1(posix_spawnattr_set_importancewatch_port_np, K_IMPWATCH, u32)
SET1(posix_spawnattr_set_jetsam_ttr_np, K_JETSAM_TTR, u32)
SET1(posix_spawnattr_set_launch_type_np, K_LAUNCH_TYPE, u8)
SET1(posix_spawnattr_set_max_addr_np, K_MAX_ADDR, u64)
SET1(posix_spawnattr_set_persona_gid_np, K_PERSONA_GID, u32)
SET1(posix_spawnattr_set_persona_uid_np, K_PERSONA_UID, u32)
SET2(posix_spawnattr_set_persona_np, K_PERSONA_ID, K_PERSONA_FLAGS, u32, u32)
SET2(posix_spawnattr_set_platform_np, K_PLATFORM, K_PLATFORM_FLAGS, int, u32)
SET1(posix_spawnattr_set_ptrauth_task_port_np, K_PTRAUTH_PORT, u32)
SET1(posix_spawnattr_set_task_security_policy_np, K_TASK_SEC, u32)
SET1(posix_spawnattr_set_telemetry_np, K_TELEMETRY, u64)
SET1(posix_spawnattr_set_use_sanitizers_np, K_SANITIZERS, u32)
SET1(posix_spawnattr_set_use_sec_transition_shims_np, K_SECSHIMS, u32)
SET1(posix_spawnattr_set_virtual_env_np, K_VENV, u64)
SET1(posix_spawnattr_setauditsessionport_np, K_AUDIT_PORT, u32)
SET2(posix_spawnattr_setcoalition_np, K_COALITION, K_COALITION_ROLE, u64, int)
SET1(posix_spawnattr_setdataless_iopolicy_np, K_DATALESS, int)
SET1(posix_spawnattr_setnosmt_np, K_NOSMT, int)
#undef SET1
#undef SET2
#undef GET1
int posix_spawnattr_setjetsam_ext(void *a, short flags, int prio, int active_mb, int inactive_mb) {
    int r = put(a, K_JETSAM_FLAGS, (u64)(unsigned short)flags);
    if (!r) r = put(a, K_JETSAM_PRIO, (u64)(unsigned)prio);
    if (!r) r = put(a, K_JETSAM_ACTIVE, (u64)(unsigned)active_mb);
    if (!r) r = put(a, K_JETSAM_INACTIVE, (u64)(unsigned)inactive_mb);
    return r;
}
/* monitor de CPU (percent, intervalo em segundos); o "default" é o do sistema: 50% em 180 s no XNU */
int posix_spawnattr_setcpumonitor(void *a, u64 pct, u64 interval) { int r = put(a, K_CPUMON_PCT, pct); return r ? r : put(a, K_CPUMON_INT, interval); }
int posix_spawnattr_setcpumonitor_default(void *a) { return posix_spawnattr_setcpumonitor(a, 0xff /* PROC_POLICY_CPUMON_DEFAULTS */, 0); }
int posix_spawnattr_getcpumonitor(const void *a, u64 *pct, u64 *interval) {
    u64 p, i;
    int r = get(a, K_CPUMON_PCT, &p, 0);
    if (!r) r = get(a, K_CPUMON_INT, &i, 0);
    if (r) return r;
    if (pct) *pct = p;
    if (interval) *interval = i;
    return 0;
}
/* arquitetura preferida: lista de cpu_type (binpref) e de cpu_type+subtype (archpref) */
static int arch_set(void *a, size_t n, const int *types, const int *subs, size_t *ocount) {
    if (!types && n) return E_INVAL;
    sx_t *s = sx_get(a, 1);
    if (!s) return E_INVAL;
    size_t c = n < NARCH ? n : NARCH;
    for (size_t i = 0; i < c; i++) { s->arch[i] = types[i]; s->subarch[i] = subs ? subs[i] : -1; }
    s->v[K_ARCHPREF_N] = c;
    s->set[K_ARCHPREF_N / 32] |= 1u << (K_ARCHPREF_N % 32);
    ulk();
    if (ocount) *ocount = c;
    return 0;
}
static int arch_get(const void *a, size_t n, int *types, int *subs, size_t *ocount) {
    if (!keyof(a)) return E_INVAL;
    sx_t *s = sx_get(a, 0);
    size_t c = 0;
    if (s) {
        c = (size_t)s->v[K_ARCHPREF_N];
        if (c > n) c = n;
        for (size_t i = 0; i < c; i++) { if (types) types[i] = s->arch[i]; if (subs) subs[i] = s->subarch[i]; }
        ulk();
    }
    if (ocount) *ocount = c;
    return 0;
}
int posix_spawnattr_setarchpref_np(void *a, size_t n, const int *t, const int *st, size_t *oc) { return arch_set(a, n, t, st, oc); }
int posix_spawnattr_getarchpref_np(const void *a, size_t n, int *t, int *st, size_t *oc) { return arch_get(a, n, t, st, oc); }
int posix_spawnattr_getbinpref_np(const void *a, size_t n, int *t, size_t *oc) { return arch_get(a, n, t, 0, oc); }
/* grupos suplementares (do filho e da persona) */
static int groups_set(void *a, int which, int n, const u32 *g, u32 uid) {
    if (n < 0 || n > NGRP || (n && !g)) return E_INVAL;
    sx_t *s = sx_get(a, 1);
    if (!s) return E_INVAL;
    u32 *dst = which ? s->pgroups : s->groups;
    for (int i = 0; i < n; i++) dst[i] = g[i];
    int k = which ? K_PERSONA_GROUPS_N : K_GROUPS_N;
    s->v[k] = (u64)n;
    s->set[k / 32] |= 1u << (k % 32);
    if (!which) { s->v[K_UID] = uid; s->set[K_UID / 32] |= 1u << (K_UID % 32); }
    ulk();
    return 0;
}
int posix_spawnattr_set_groups_np(void *a, int n, const u32 *g, u32 gmuid) { return groups_set(a, 0, n, g, gmuid); }
int posix_spawnattr_set_persona_groups_np(void *a, int n, const u32 *g, u32 gmuid) { return groups_set(a, 1, n, g, gmuid); }
int posix_spawnattr_set_login_np(void *a, const char *login) {
    if (!login || strlen(login) >= sizeof g_sx[0].login) return E_INVAL;
    sx_t *s = sx_get(a, 1);
    if (!s) return E_INVAL;
    memcpy(s->login, login, strlen(login) + 1);
    ulk();
    return 0;
}
int posix_spawnattr_set_conclave_id_np(void *a, const char *id) {
    if (!id || strlen(id) >= 64) return E_INVAL;
    sx_t *s = sx_get(a, 1);
    if (!s) return E_INVAL;
    memcpy(s->conclave, id, strlen(id) + 1);
    ulk();
    return 0;
}
int posix_spawnattr_set_subsystem_root_path_np(void *a, const char *path) {
    sx_t *s = sx_get(a, 1);
    if (!s) return E_INVAL;
    char *c = 0;
    if (path) {
        size_t l = strlen(path);
        c = malloc(l + 1);
        if (!c) { ulk(); return E_NOMEM; }
        memcpy(c, path, l + 1);
    }
    free(s->root_path);
    s->root_path = c;
    ulk();
    return 0;
}
int posix_spawnattr_set_registered_ports_np(void *a, const u32 *ports, u32 cnt) {
    if (cnt > 3 || (cnt && !ports)) return E_INVAL;
    sx_t *s = sx_get(a, 1);
    if (!s) return E_INVAL;
    memset(s->regports, 0, sizeof s->regports);
    for (u32 i = 0; i < cnt; i++) s->regports[i] = ports[i];
    s->v[K_REGPORTS_N] = cnt;
    ulk();
    return 0;
}
/* política MAC por módulo: o mOS não tem módulos MAC; o blob é guardado para o getter */
int posix_spawnattr_setmacpolicyinfo_np(void *a, const char *policy, void *data, size_t len) {
    if (!policy || (len && !data)) return E_INVAL;
    sx_t *s = sx_get(a, 1);
    if (!s) return E_INVAL;
    void *c = 0;
    if (len) { c = malloc(len); if (!c) { ulk(); return E_NOMEM; } memcpy(c, data, len); }
    free(s->macpolicy);
    s->macpolicy = c;
    s->macpolicy_len = len;
    ulk();
    return 0;
}
int posix_spawnattr_getmacpolicyinfo_np(const void *a, const char *policy, void **data, size_t *len) {
    if (!policy) return E_INVAL;
    if (!keyof(a)) return E_INVAL;
    sx_t *s = sx_get(a, 0);
    int r = 2;   /* ENOENT: nenhum dado para a política */
    if (s) {
        if (s->macpolicy) { if (data) *data = s->macpolicy; if (len) *len = s->macpolicy_len; r = 0; }
        ulk();
    }
    return r;
}
/* o que o SYS_SPAWNVEC aplica: grupo do pai, sinais herdados, máscara herdada (os setters de extra.c não guardam) */
int posix_spawnattr_getpgroup(const void *a, int *g) { if (!g || !keyof(a)) return E_INVAL; *g = 0; return 0; }
int posix_spawnattr_getsigdefault(const void *a, u32 *set) { if (!set || !keyof(a)) return E_INVAL; *set = 0; return 0; }
int posix_spawnattr_getsigmask(const void *a, u32 *set) { if (!set || !keyof(a)) return E_INVAL; *set = 0; return 0; }
