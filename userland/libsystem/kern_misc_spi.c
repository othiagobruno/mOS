/*
 * mOS libSystem — libsystem_kernel: o resto das SPI BSD que faltavam (onda 2 de cobertura do SDK).
 *
 * Regra de cada grupo (o kernel do mOS fala só pela int 0x80, kernel/include/syscall.h; nada de syscall nova aqui):
 *   - o que dá para fazer com as funções e syscalls que existem é feito de verdade: memorystatus (SYS_VMCTL),
 *     abort/terminate com motivo, iopolicy, getdirentries de 32 bits, getfh/fhopen, fchflagsat/ffsctl/fsctlat,
 *     ntp_gettime, auditoria de leitura (getauid/getaudit_addr), stackshot_config_*, work_interval_instance_*,
 *     port_obj_*, as capacidades da CPU (cpuid), kdebug desligado (os eventos são descartados, como no XNU sem
 *     trace ativo) e o resto das contas puras;
 *   - o que precisa de um subsistema que o kernel não tem (coalizões, personas, SFI, NECP, snapshots de FS, kexts,
 *     ledgers, ambientes virtuais, Exclaves...) devolve -1 com errno = ENOTSUP (45) ou ENOSYS (78) quando o XNU
 *     também devolve ENOSYS para o subsistema desligado (auditoria, NFS);
 *   - o que no XNU exige root (mount, reboot, settimeofday-like, swap) devolve EPERM, que é o que um processo comum
 *     recebe no macOS.
 * Não compilado nem rodado nesta onda; só conferido por leitura.
 */
#include "sys.h"

#define E_PERM 1
#define E_NOENT 2
#define E_SRCH 3
#define E_BADF 9
#define E_NOMEM 12
#define E_FAULT 14
#define E_INVAL 22
#define E_RANGE 34
#define E_NOTSUP 45
#define E_NOSYS 78
#define KERN_NOT_SUPPORTED 46
#define AT_FDCWD (-2)
#define AT_SYMLINK_NOFOLLOW 0x20

void *calloc(size_t, size_t);
void *malloc(size_t);
void *realloc(void *, size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
char *strncpy(char *, const char *, size_t);
int open(const char *, int, ...);
int openat(int, const char *, int, ...);
int close(int);
long write(int, const void *, size_t);
long writev(int, const void *, int);
long pwrite(int, const void *, size_t, long);
int ftruncate(int, long);
int kqueue(void);
int socket(int, int, int);
int getpid(void);
int kill(int, int);
int getuid(void);
int getgid(void);
int getsid(int);
int umask(int);
int chflags(const char *, unsigned);
int lchflags(const char *, unsigned);
int fsctl(const char *, unsigned long, void *, unsigned);
int statfs(const char *, void *);
int fstatfs(int, void *);
int unmount(const char *, int);
long readlink(const char *, char *, size_t);
int rename(const char *, const char *);
int renamex_np(const char *, const char *, unsigned);
int clock_gettime(int, void *);
int getiopolicy_np(int, int);
int setiopolicy_np(int, int, int);
long __getdirentries64(int, void *, size_t, long *);
long fsgetpath(char *, size_t, void *, u64);
int fileport_makefd(u32);
int posix_spawn_file_actions_adddup2(void *, int, int);
int thread_switch(u32, int, u32);
int gethostuuid(u8 *, const void *);
int host_page_size(u32, uintptr_t *);
u64 mach_absolute_time(void);
int vdprintf(int, const char *, __builtin_va_list);
int vsnprintf(char *, size_t, const char *, __builtin_va_list);
void abort(void);
void _exit(int);
int cx_futex_wait(volatile int *w, int expected, long ms);

static long fail(int e) { *__error() = e; return -1; }
static int fdpath(int fd, char *buf, size_t n) { return cx_syscall(SYS_FDPATH, fd, (long)buf, (long)n, 0, 0) < 0 ? -1 : 0; }
/* caminho relativo a um fd de diretório (AT_FDCWD = o próprio caminho) */
static int atpath(int fd, const char *p, char *out, size_t n) {
    if (!p) return -1;
    size_t pl = strlen(p);
    if (p[0] == '/' || fd == AT_FDCWD) { if (pl >= n) return -1; memcpy(out, p, pl + 1); return 0; }
    if (fdpath(fd, out, n) < 0) return -1;
    size_t l = strlen(out);
    if (l + 1 + pl >= n) return -1;
    out[l] = '/';
    memcpy(out + l + 1, p, pl + 1);
    return 0;
}

/* ======================================================================== motivos de término (os_reason) */
#define SIGKILL_ 9
#define SIGABRT_ 6
static void reason_print(const char *what, u32 ns, u64 code, const char *str) {
    char b[512];
    int n = 0;
    const char *hx = "0123456789abcdef";
    const char *parts[] = { what, ": namespace ", 0 };
    for (int i = 0; parts[i]; i++) for (const char *s = parts[i]; *s && n < 400; s++) b[n++] = *s;
    char num[24]; int k = 0; u32 v = ns; do { num[k++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (k) b[n++] = num[--k];
    b[n++] = ' '; b[n++] = 'c'; b[n++] = 'o'; b[n++] = 'd'; b[n++] = 'e'; b[n++] = ' '; b[n++] = '0'; b[n++] = 'x';
    for (int i = 60; i >= 0; i -= 4) b[n++] = hx[(code >> i) & 15];
    if (str) { b[n++] = ':'; b[n++] = ' '; for (const char *s = str; *s && n < 500; s++) b[n++] = *s; }
    b[n++] = '\n';
    write(2, b, (size_t)n);
}
/* o kernel do mOS não guarda o payload do motivo: ele vai para o stderr e o processo morre como o XNU faria */
void __abort_with_payload(u32 ns, u64 code, void *payload, u32 size, const char *reason, u64 flags) {
    reason_print("abort_with_payload", ns, code, reason);
    kill(getpid(), SIGABRT_);
    _exit(134);
}
int __terminate_with_payload(int pid, u32 ns, u64 code, void *payload, u32 size, const char *reason, u64 flags) {
    if (pid <= 0) return (int)fail(E_INVAL);
    if (pid == getpid()) { reason_print("terminate_with_payload", ns, code, reason); _exit(137); }
    return kill(pid, SIGKILL_);
}
int terminate_with_payload(int pid, u32 ns, u64 code, void *payload, u32 size, const char *reason, u64 flags) {
    return __terminate_with_payload(pid, ns, code, payload, size, reason, flags);
}
int terminate_with_reason(int pid, u32 ns, u64 code, const char *reason, u64 flags) {
    return __terminate_with_payload(pid, ns, code, 0, 0, reason, flags);
}
/* falha não fatal: só registra (o XNU gera um relatório de crash sem matar o processo) */
int os_fault_with_payload(u32 ns, u64 code, void *payload, u32 size, const char *reason, u64 flags) {
    reason_print("os_fault_with_payload", ns, code, reason);
    return 0;
}
/* panic do libsystem_kernel (o "panic" de espaço de usuário): imprime e aborta */
static int g_panic_port;
void panic_init(int port) { g_panic_port = port; }
void panic(const char *fmt, ...) {
    char b[512];
    __builtin_va_list ap; __builtin_va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt ? fmt : "", ap);
    __builtin_va_end(ap);
    write(2, "panic: ", 7);
    if (n > 0) write(2, b, (size_t)(n < (int)sizeof b ? n : (int)sizeof b - 1));
    write(2, "\n", 1);
    abort();
}
void panic_with_data(const u8 *uuid, void *addr, u32 len, u32 flags, const char *fmt, ...) {
    char b[512];
    __builtin_va_list ap; __builtin_va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt ? fmt : "", ap);
    __builtin_va_end(ap);
    write(2, "panic: ", 7);
    if (n > 0) write(2, b, (size_t)(n < (int)sizeof b ? n : (int)sizeof b - 1));
    write(2, "\n", 1);
    abort();
}
/* função que o libsystem_kernel usa para imprimir no stderr; o libc pode trocá-la */
static int vprintf_stderr_default(const char *fmt, __builtin_va_list ap) { return vdprintf(2, fmt, ap); }
int (*vprintf_stderr_func)(const char *, __builtin_va_list) = vprintf_stderr_default;

/* ======================================================================== memorystatus (SYS_VMCTL) */
#define MSC_GET_PRIORITY_LIST 1
#define MSC_SET_PRIORITY_PROPERTIES 2
#define MSC_GET_JETSAM_LEVEL_ 3
#define MSC_SET_JETSAM_HIGH_WATER_MARK 5
#define MSC_SET_JETSAM_TASK_LIMIT 6
#define MSC_SET_MEMLIMIT_PROPERTIES 7
#define MSC_GET_MEMLIMIT_PROPERTIES 8
#define MSC_SET_PROCESS_IS_MANAGED 17
#define MSC_GET_PROCESS_IS_MANAGED 18
#define MSC_GET_PROCESS_IS_FREEZABLE 19
static int vmstats(mos_vmstats_t *s) { memset(s, 0, sizeof *s); return cx_syscall(SYS_VMCTL, MOS_VM_STATS, (long)s, 0, 0, 0) < 0 ? -1 : 0; }
static int ret_errno(long r) { if (r < 0) return (int)fail((int)-r); return (int)r; }
static int g_managed;
int memorystatus_control(u32 cmd, int pid, u32 flags, void *buf, size_t size) {
    if (pid == 0 && cmd != MSC_GET_PRIORITY_LIST) pid = getpid();
    switch (cmd) {
    case MSC_SET_PRIORITY_PROPERTIES: {
        /* memorystatus_priority_properties_t { int32 priority; uint64 user_data; } */
        if (!buf || size < 4) return (int)fail(E_INVAL);
        int prio = *(int *)buf;
        if (prio < 0) prio = 0;
        if (prio > 210) prio = 210;
        return ret_errno(cx_syscall(SYS_VMCTL, MOS_VM_SETJPRIO, pid, prio, 0, 0));
    }
    case MSC_SET_JETSAM_HIGH_WATER_MARK:
    case MSC_SET_JETSAM_TASK_LIMIT:
        return ret_errno(cx_syscall(SYS_VMCTL, MOS_VM_SETLIMIT, pid, (int)flags < 0 ? 0 : (long)flags, 0, 0));
    case MSC_SET_MEMLIMIT_PROPERTIES: {
        /* memorystatus_memlimit_properties_t { int32 active; u32 active_attr; int32 inactive; u32 inactive_attr; }: o mOS tem um só limite */
        if (!buf || size < 4) return (int)fail(E_INVAL);
        int mb = *(int *)buf;
        return ret_errno(cx_syscall(SYS_VMCTL, MOS_VM_SETLIMIT, pid, mb < 0 ? 0 : mb, 0, 0));
    }
    case MSC_GET_PROCESS_IS_MANAGED: return pid == getpid() ? g_managed : 0;
    case MSC_SET_PROCESS_IS_MANAGED: if (pid == getpid()) g_managed = flags ? 1 : 0; return 0;
    case MSC_GET_PROCESS_IS_FREEZABLE: return 0;   /* sem freezer no mOS */
    default: return (int)fail(E_NOTSUP);           /* listas de prioridade, snapshots, freezer: o kernel não expõe */
    }
}
/* nível = % de memória disponível (o kernel já calcula memorystatus_level) */
int memorystatus_get_level(u32 *level) {
    if (!level) return (int)fail(E_FAULT);
    mos_vmstats_t s;
    if (vmstats(&s) < 0) return (int)fail(E_NOTSUP);
    *level = s.memorystatus_level ? s.memorystatus_level : (u32)(s.total_pages ? s.free_pages * 100 / s.total_pages : 0);
    return 0;
}
u64 __memorystatus_available_memory(void) {
    mos_vmstats_t s;
    if (vmstats(&s) < 0) return 0;
    return s.free_pages * (s.page_size ? s.page_size : 4096);
}
/* vm_pressure_monitor: sem espera devolve o estado atual; esperar exigiria notificação do kernel */
int vm_pressure_monitor(int wait, int nsecs, u32 *pages_reclaimed) {
    if (pages_reclaimed) *pages_reclaimed = 0;
    if (wait) return (int)fail(E_NOTSUP);
    mos_vmstats_t s;
    if (vmstats(&s) < 0) return (int)fail(E_NOTSUP);
    return 0;
}

/* ======================================================================== iopolicy */
/* struct _iopol_param_t { int iop_scope; int iop_iotype; int iop_policy; } */
int __iopolicysys(int cmd, void *param) {
    int *p = param;
    if (!p) return (int)fail(E_FAULT);
    if (cmd == 1 /* IOPOL_CMD_GET */) { int r = getiopolicy_np(p[1], p[0]); if (r < 0) return -1; p[2] = r; return 0; }
    if (cmd == 2 /* IOPOL_CMD_SET */) return setiopolicy_np(p[1], p[0], p[2]);
    return (int)fail(E_INVAL);
}
/* enable/disable iopolicy (a forma antiga do iopolicy de "rapid aging"): liga/desliga IOPOL_TYPE_VFS_ATIME_UPDATES */
int enableiopolicy_np(int type, int scope) { return setiopolicy_np(type, scope, 0); }
int disableiopolicy_np(int type, int scope) { return setiopolicy_np(type, scope, 1); }

/* ======================================================================== kdebug (rastreamento desligado) */
/* sem kdebug no kernel do mOS: kdebug_is_enabled é 0 e os eventos são descartados com sucesso, como no XNU sem trace */
int kdebug_is_enabled(u32 code) { return 0; }
int kdebug_using_continuous_time(void) { return 0; }
u64 kdebug_timestamp(void) { return mach_absolute_time(); }
u64 kdebug_timestamp_from_absolute(u64 t) { return t; }
u64 kdebug_timestamp_from_continuous(u64 t) { return t; }   /* o mOS não suspende: contínuo == absoluto */
int kdebug_trace(u32 code, u64 a1, u64 a2, u64 a3, u64 a4) { return 0; }
int __kdebug_trace(u32 code, u64 a1, u64 a2, u64 a3, u64 a4) { return 0; }
int __kdebug_trace64(u32 code, u64 a1, u64 a2, u64 a3, u64 a4) { return 0; }
int kdebug_signpost(u32 code, uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t a4) { return 0; }
int kdebug_signpost_start(u32 code, uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t a4) { return 0; }
int kdebug_signpost_end(u32 code, uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t a4) { return 0; }
/* string id: sem trace ativo o XNU não aloca ids; 0 é "nenhum" */
u64 kdebug_trace_string(u32 code, u64 str_id, const char *str) { return 0; }
u64 __kdebug_trace_string(u32 code, u64 str_id, const char *str) { return 0; }
/* typefilter: o mapa compartilhado de filtros só existe com kdebug; sem ele não há o que mapear */
void *kdebug_typefilter(void) { return 0; }
int __kdebug_typefilter(void **addr, size_t *size) { if (addr) *addr = 0; if (size) *size = 0; return (int)fail(E_NOTSUP); }
/* __log_data fica de fora: no ELF do libSystem o nome colide com a tabela __log_data do log() da libm (musl) */
int log_data_as_kernel(u32 tag, u32 flags, void *buf, u32 size) { return (int)fail(E_NOTSUP); }
int __oslog_coproc_reg(void *uuid, char *path, size_t len) { return (int)fail(E_NOTSUP); }
int __oslog_coproc(void *buf, u64 size, u32 type, const char *uuid, u64 ts, u32 off, int stream) { return (int)fail(E_NOTSUP); }
int os_log_coprocessor_register_as_kernel(void *uuid, char *path, size_t len) { return (int)fail(E_NOTSUP); }
int os_log_coprocessor_as_kernel(void *buf, u64 size, u32 type, const char *uuid, u64 ts, u32 off, int stream) { return (int)fail(E_NOTSUP); }
int __record_system_event(u32 type, u32 subsystem, const char *event, const char *payload) { return (int)fail(E_NOTSUP); }
int record_system_event_as_kernel(u32 type, u32 subsystem, const char *event, const char *payload) { return (int)fail(E_NOTSUP); }
int etap_trace_thread(u32 thread, int on) { return KERN_NOT_SUPPORTED; }
int grab_pgo_data(void *uuid, int flags, void *buf, long size) { return (int)fail(E_NOTSUP); }

/* ======================================================================== subsistemas que o kernel do mOS não tem */
#define NOTSUP_INT(name, ...) int name(__VA_ARGS__) { return (int)fail(E_NOTSUP); }
/* coalizões (jetsam/recursos agrupados) */
NOTSUP_INT(__coalition, u32 op, u64 *cid, u32 flags)
NOTSUP_INT(__coalition_info, u32 flavor, u64 *cid, void *buf, size_t *sz)
NOTSUP_INT(__coalition_ledger, u32 op, u64 *cid, void *buf, size_t *sz)
NOTSUP_INT(coalition_create, u64 *cid, u32 flags)
NOTSUP_INT(coalition_terminate, u64 cid, u32 flags)
NOTSUP_INT(coalition_reap, u64 cid, u32 flags)
NOTSUP_INT(coalition_info_set_name, u64 cid, const char *name, size_t sz)
NOTSUP_INT(coalition_info_set_efficiency, u64 cid, u64 flags)
NOTSUP_INT(coalition_info_debug_info, u64 cid, void *buf, size_t sz)
NOTSUP_INT(coalition_ledger_set_logical_writes_limit, u64 cid, long limit)
NOTSUP_INT(coalition_policy_set, u64 cid, int flavor, u32 value)
NOTSUP_INT(coalition_policy_get, u64 cid, int flavor)
int coalition_info_pid_list(u64 cid, int *pids, size_t *n) { if (n) *n = 0; return (int)fail(E_NOTSUP); }
/* personas */
NOTSUP_INT(__persona, u32 op, u32 flags, void *info, u32 *id, size_t *idlen, char *path)
NOTSUP_INT(kpersona_alloc, void *info, u32 *id)
NOTSUP_INT(kpersona_palloc, void *info, u32 *id, const char *path)
NOTSUP_INT(kpersona_dealloc, u32 id)
NOTSUP_INT(kpersona_get, u32 *id)
NOTSUP_INT(kpersona_getpath, u32 id, char *path)
NOTSUP_INT(kpersona_info, u32 id, void *info)
NOTSUP_INT(kpersona_pidinfo, int pid, void *info)
NOTSUP_INT(kpersona_pidinfo_audit_token, void *token, void *info)
int kpersona_find(const char *name, u32 uid, u32 *id, size_t *n) { if (n) *n = 0; return (int)fail(E_NOTSUP); }
int kpersona_find_by_type(int type, u32 *id, size_t *n) { if (n) *n = 0; return (int)fail(E_NOTSUP); }
/* SFI (selective forced idle) */
NOTSUP_INT(__sfi_ctl, u32 op, u32 cls, u64 t, u64 *out)
NOTSUP_INT(__sfi_pidctl, u32 op, int pid, u32 flags, u32 *out)
NOTSUP_INT(sfi_set_class_offtime, u32 cls, u64 t)
NOTSUP_INT(sfi_get_class_offtime, u32 cls, u64 *t)
NOTSUP_INT(system_set_sfi_window, u64 t)
NOTSUP_INT(system_get_sfi_window, u64 *t)
NOTSUP_INT(sfi_process_set_flags, int pid, u32 flags)
NOTSUP_INT(sfi_process_get_flags, int pid, u32 *flags)
/* NECP / agentes de rede / QoS de rede */
NOTSUP_INT(necp_open, int flags)
NOTSUP_INT(necp_client_action, int fd, u32 action, u8 *id, size_t idlen, u8 *buf, size_t len)
NOTSUP_INT(necp_session_open, int flags)
NOTSUP_INT(necp_session_action, int fd, u32 action, u8 *in, size_t inlen, u8 *out, size_t outlen)
NOTSUP_INT(necp_match_policy, u8 *params, size_t len, void *result)
NOTSUP_INT(netagent_trigger, u8 *uuid, size_t len)
NOTSUP_INT(net_qos_guideline, void *param, u32 size)
NOTSUP_INT(peeloff, int s, u32 assoc)
NOTSUP_INT(pid_shutdown_sockets, int pid, int level)
NOTSUP_INT(pid_shutdown_networking, int pid, int level)
NOTSUP_INT(tracker_action, int action, char *buf, size_t len)
/* snapshots de FS (APFS); o FS de escrita do mOS é FAT, sem snapshots */
NOTSUP_INT(__fs_snapshot, u32 op, int dfd, const char *n1, const char *n2, void *data, u32 flags)
NOTSUP_INT(fs_snapshot_create, int dfd, const char *name, u32 flags)
NOTSUP_INT(fs_snapshot_delete, int dfd, const char *name, u32 flags)
NOTSUP_INT(fs_snapshot_list, int dfd, void *alist, void *buf, size_t sz, u32 flags)
NOTSUP_INT(fs_snapshot_rename, int dfd, const char *old, const char *nw, u32 flags)
NOTSUP_INT(fs_snapshot_revert, int dfd, const char *name, u32 flags)
NOTSUP_INT(fs_snapshot_root, int dfd, const char *name, u32 flags)
NOTSUP_INT(fs_snapshot_mount, int dfd, const char *dir, const char *name, u32 flags)
NOTSUP_INT(graftdmg, int dmg_fd, const char *mount_dir, u32 type, void *args)
NOTSUP_INT(ungraftdmg, const char *mount_dir, u64 flags)
NOTSUP_INT(undelete, const char *path)
NOTSUP_INT(revoke, const char *path)
NOTSUP_INT(openbyid_np, void *fsid, void *objid, int flags)
NOTSUP_INT(mremap_encrypted, void *addr, size_t len, u32 cryptid, u32 cputype, u32 cpusubtype)
NOTSUP_INT(quota, int cmd, int uid, int arg, void *addr)
NOTSUP_INT(setquota, const char *special, const char *file)
NOTSUP_INT(pivot_root, const char *new_rootfs, const char *old_rootfs)
NOTSUP_INT(virtual_env_create, void *conf, size_t sz)
NOTSUP_INT(virtual_env_get_current, void *info, size_t sz)
NOTSUP_INT(virtual_env_get_info, u64 id, void *info, size_t sz)
NOTSUP_INT(ledger, int cmd, void *a1, void *a2, void *a3)
NOTSUP_INT(kas_info, int selector, void *value, size_t *size)
NOTSUP_INT(i386_get_ldt, int start, void *descs, int num)
NOTSUP_INT(i386_set_ldt, int start, const void *descs, int num)
NOTSUP_INT(objc_bp_assist_cfg_np, u64 adr, u64 ctl)
NOTSUP_INT(register_uexc_handler, void *handler)
NOTSUP_INT(usrctl, u32 flags)
NOTSUP_INT(debug_syscall_reject, u64 packed)
NOTSUP_INT(debug_syscall_reject_config, u64 packed, u64 flags)
NOTSUP_INT(__debug_syscall_reject, u64 packed)
NOTSUP_INT(__debug_syscall_reject_config, u64 packed, u64 flags)
NOTSUP_INT(pid_hibernate, int pid)
NOTSUP_INT(vfs_purge, void)
NOTSUP_INT(__work_interval_ctl, u32 op, u64 id, void *arg, size_t len)
NOTSUP_INT(kevent_id, u64 id, const void *changes, int nchanges, void *events, int nevents, void *data_out, size_t *data_avail, u32 flags)
NOTSUP_INT(aio_readv, void *aiocbp)
NOTSUP_INT(aio_writev, void *aiocbp)
/* recursos por processo do jetsam/CPU monitor (proc_*): o kernel do mOS não tem monitor de CPU nem de wakeups */
NOTSUP_INT(proc_set_cpumon_params_fatal, int pid, int pct, int interval)
NOTSUP_INT(proc_set_wakemon_defaults, int pid)
NOTSUP_INT(proc_set_delayidlesleep, void)
NOTSUP_INT(proc_clear_delayidlesleep, void)
NOTSUP_INT(proc_set_owner_vmpressure, void)
NOTSUP_INT(proc_disable_apptype, int pid, int type)
NOTSUP_INT(proc_enable_apptype, int pid, int type)
NOTSUP_INT(proc_signal_delegate, void *token, int sig)
NOTSUP_INT(proc_terminate_delegate, void *token, int *sig)
NOTSUP_INT(proc_terminate_all_rsr, int sig)
NOTSUP_INT(proc_trace_log, int pid, u64 uniqueid)
NOTSUP_INT(proc_importance_assertion_begin_with_msg, void *msg, void *trailer, u64 *assertion_token)
NOTSUP_INT(proc_importance_assertion_complete, u64 assertion_token)
NOTSUP_INT(system_override, u64 timeout, u64 flags)
NOTSUP_INT(os_sme_engine_attr_read, int attr, void *buf, size_t sz)
#undef NOTSUP_INT
/* "limpar" o que nunca foi armado dá certo: não há monitor ativo a desligar */
int proc_clear_cpulimits(int pid) { return pid > 0 ? 0 : (int)fail(E_SRCH); }
int proc_clear_vmpressure(int pid) { return pid > 0 ? 0 : (int)fail(E_SRCH); }
int proc_resume_cpumon(int pid) { return (int)fail(E_NOTSUP); }
int os_sme_engine_attr_count(void) { return 0; }   /* SME é ARM; nenhum atributo */
/* kexts: não há extensões de kernel carregáveis */
int kmod_create(u32 host, uintptr_t info, int *id) { if (id) *id = 0; return KERN_NOT_SUPPORTED; }
int kmod_destroy(u32 host, int id) { return KERN_NOT_SUPPORTED; }
int kmod_control(u32 host, int id, int flavor, void **data, u32 *cnt) { if (cnt) *cnt = 0; return KERN_NOT_SUPPORTED; }
int kmod_get_info(u32 host, void **info, u32 *cnt) { if (info) *info = 0; if (cnt) *cnt = 0; return KERN_NOT_SUPPORTED; }
int kext_request(u32 host, u32 flags, void *req, u32 reqcnt, void **resp, u32 *respcnt, void **log, u32 *logcnt, int *op_result) {
    if (resp) *resp = 0; if (respcnt) *respcnt = 0; if (log) *log = 0; if (logcnt) *logcnt = 0; if (op_result) *op_result = KERN_NOT_SUPPORTED;
    return KERN_NOT_SUPPORTED;
}
/* SIP: o mOS não tem System Integrity Protection; csr_check (op 0) diz "permitido" e a configuração ativa é a desligada */
#define CSR_ALLOW_ALL 0x7ffu
int __csrctl(u32 op, void *buf, size_t sz) {
    if (op == 0 /* CSR_SYSCALL_CHECK */) return 0;
    if (op == 1 /* CSR_SYSCALL_GET_ACTIVE_CONFIG */) {
        if (!buf || sz < 4) return (int)fail(E_INVAL);
        *(u32 *)buf = CSR_ALLOW_ALL;
        return 0;
    }
    return (int)fail(E_INVAL);
}

/* ======================================================================== contadores e tokens */
static volatile u64 g_remove_counter;
u64 __get_remove_counter(void) { return __atomic_load_n(&g_remove_counter, __ATOMIC_RELAXED); }
u64 __inc_remove_counter(void) { return __atomic_add_fetch(&g_remove_counter, 1, __ATOMIC_RELAXED); }
/* tokens de assertion de boost (dados): o mOS não tem boosts de importância; os tokens ficam nulos */
u64 important_boost_assertion_token = 0;
u64 normal_boost_assertion_token = 0;
u64 non_boost_assertion_token = 0;
u64 denap_boost_assertion_token = 0;
int system_version_compat_mode = 0;   /* 0 = versão real (sem o modo "10.16") */
int _os_xbs_chrooted = 0;
static int g_privexec;
int setprivexec(int flag) { int o = g_privexec; g_privexec = flag; return o; }
/* callback de gethostuuid (o configd registra um; aqui fica guardado e o gethostuuid daqui o ignora) */
static void *g_hostuuid_cb;
int _register_gethostuuid_callback(void *cb) {
    if (g_hostuuid_cb) return (int)fail(16 /* EBUSY */);
    g_hostuuid_cb = cb;
    return 0;
}
int _getprivatesystemidentifier(u8 *uuid, const void *timeout) { return gethostuuid(uuid, timeout); }
int _host_page_size(u32 host, uintptr_t *out) { return host_page_size(host, out); }
int syscall_thread_switch(u32 thread, int option, u32 timeout) { return thread_switch(thread, option, timeout); }
/* socket_delegate: o socket é criado normalmente; o mOS não atribui o tráfego a outro processo */
int socket_delegate(int domain, int type, int proto, int pid) { return socket(domain, type, proto); }

/* ======================================================================== CPU (commpage _cpu_capabilities) */
#define kHasMMX 0x00000001u
#define kHasSSE 0x00000002u
#define kHasSSE2 0x00000004u
#define kHasSSE3 0x00000008u
#define kCache64 0x00000020u
#define kHasSupplementalSSE3 0x00000100u
#define k64Bit 0x00000200u
#define kHasSSE4_1 0x00000400u
#define kHasSSE4_2 0x00000800u
#define kHasAES 0x00001000u
#define kUP 0x00008000u
#define kNumCPUsShift 16
#define kHasAVX1_0 0x01000000u
#define kHasRDRAND 0x02000000u
#define kHasF16C 0x04000000u
#define kHasENFSTRG 0x08000000u
#define kHasFMA 0x10000000u
#define kHasAVX2_0 0x20000000u
#define kHasBMI1 0x40000000u
#define kHasBMI2 0x80000000u
int _cpu_capabilities = 0;
int _cpu_has_altivec = 0;
long sysconf(int);
void _init_cpu_capabilities(void) {
    u32 caps = k64Bit | kCache64;
#if defined(__x86_64__)
    u32 a, b, c, d;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    if (d & (1u << 23)) caps |= kHasMMX;
    if (d & (1u << 25)) caps |= kHasSSE;
    if (d & (1u << 26)) caps |= kHasSSE2;
    if (c & (1u << 0)) caps |= kHasSSE3;
    if (c & (1u << 9)) caps |= kHasSupplementalSSE3;
    if (c & (1u << 19)) caps |= kHasSSE4_1;
    if (c & (1u << 20)) caps |= kHasSSE4_2;
    if (c & (1u << 25)) caps |= kHasAES;
    if (c & (1u << 12)) caps |= kHasFMA;
    if (c & (1u << 28)) caps |= kHasAVX1_0;
    if (c & (1u << 29)) caps |= kHasF16C;
    if (c & (1u << 30)) caps |= kHasRDRAND;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7), "c"(0));
    if (b & (1u << 3)) caps |= kHasBMI1;
    if (b & (1u << 5)) caps |= kHasAVX2_0;
    if (b & (1u << 8)) caps |= kHasBMI2;
    if (b & (1u << 9)) caps |= kHasENFSTRG;
#endif
    long n = sysconf(58 /* _SC_NPROCESSORS_ONLN */);
    if (n <= 0) n = 1;
    if (n == 1) caps |= kUP;
    caps |= ((u32)(n > 255 ? 255 : n)) << kNumCPUsShift;
    _cpu_capabilities = (int)caps;
}
int _get_cpu_capabilities(void) { if (!_cpu_capabilities) _init_cpu_capabilities(); return _cpu_capabilities; }
/* base do TSD da thread: no mOS o kernel fixa o FS/GS na criação da thread e não há syscall para trocá-lo */
int _thread_set_tsd_base(void *tsd) { return (int)fail(E_NOTSUP); }

/* tabela de erros do mach_error (struct error_system { int max_sub; const char *bad_sub; const void *subsystem; }) */
struct mos_err_system { int max_sub; const char *bad_sub; const void *subsystem; };
struct mos_err_system _mach_errors[64] = {
    [0] = { -1, "(os/?) unknown subsystem", 0 },  [1] = { -1, "(ipc/?) unknown subsystem", 0 },
    [2] = { -1, "(server/?) unknown subsystem", 0 }, [3] = { -1, "(mach/?) unknown subsystem", 0 },
    [4] = { -1, "(unix/?) unknown subsystem", 0 }, [0x38] = { -1, "(iokit/?) unknown subsystem", 0 },
};
/* subsistema MIG de exc (exc.defs): 2401..2403 */
struct { void *server; int start, end; u32 maxsize; uintptr_t reserved; char routine[3][40]; } internal_catch_exc_subsystem = { 0, 2401, 2404, 0x1000, 0, {{0}} };

/* tabela de objetos por porta (port_obj.h): kalloc de entradas { void *pos_value; int pos_type; } */
void *port_obj_table = 0;
int port_obj_table_size = 0;
void port_obj_init(int maxsize) {
    if (maxsize <= 0) return;
    void *t = calloc((size_t)maxsize, 16);
    if (!t) return;
    port_obj_table = t;
    port_obj_table_size = maxsize;
}

/* ======================================================================== arquivos */
int fchflagsat(int fd, const char *path, unsigned flags, int at) {
    char p[1024];
    if (atpath(fd, path, p, sizeof p) < 0) return (int)fail(E_NOENT);
    return (at & AT_SYMLINK_NOFOLLOW) ? lchflags(p, flags) : chflags(p, flags);
}
int ffsctl(int fd, unsigned long cmd, void *data, unsigned opts) {
    char p[1024];
    if (fdpath(fd, p, sizeof p) < 0) return (int)fail(E_BADF);
    return fsctl(p, cmd, data, opts);
}
int fsctlat(int fd, const char *path, unsigned long cmd, void *data, unsigned opts) {
    char p[1024];
    if (atpath(fd, path, p, sizeof p) < 0) return (int)fail(E_NOENT);
    return fsctl(p, cmd, data, opts);
}
long freadlink(int fd, char *buf, size_t n) {
    char p[1024];
    if (fdpath(fd, p, sizeof p) < 0) return fail(E_BADF);
    return readlink(p, buf, n);
}
long fsgetpath_ext(char *buf, size_t n, void *fsid, u64 objid, u32 opts) { return fsgetpath(buf, n, fsid, objid); }
int statfs_ext(const char *path, void *buf, int flags) { return statfs(path, buf); }
int fstatfs_ext(int fd, void *buf, int flags) { return fstatfs(fd, buf); }
int rename_ext(const char *from, const char *to, unsigned flags) { return flags ? renamex_np(from, to, flags) : rename(from, to); }
int getumask(void) { int m = umask(0); umask(m); return m; }
int funmount(int fd, int flags) {
    char p[1024];
    if (fdpath(fd, p, sizeof p) < 0) return (int)fail(E_BADF);
    return unmount(p, flags);
}
/* montar exige root no XNU; o mOS monta os volumes no boot e não tem syscall de montagem */
int mount(const char *type, const char *dir, int flags, void *data) { return (int)fail(E_PERM); }
int fmount(const char *type, int fd, int flags, void *data) { return (int)fail(E_PERM); }
int swapon(const char *path) { return (int)fail(E_PERM); }
int nfssvc(int flags, void *argp) { return (int)fail(E_NOSYS); }
int nfsclnt(int flags, void *argp) { return (int)fail(E_NOSYS); }
int reboot(int howto) { return (int)fail(E_PERM); }
int reboot_np(int howto, const char *msg) { return (int)fail(E_PERM); }
/* "handle" de arquivo: o caminho absoluto dentro do fhandle_t { u32 fh_len; u8 fh_data[128]; } */
typedef struct { u32 len; char data[128]; } mos_fhandle_t;
int getfh(const char *path, mos_fhandle_t *fh) {
    if (!path || !fh) return (int)fail(E_FAULT);
    size_t l = strlen(path);
    if (l >= sizeof fh->data) return (int)fail(E_RANGE);
    memset(fh, 0, sizeof *fh);
    memcpy(fh->data, path, l);
    fh->len = (u32)l + 1;
    return 0;
}
int fhopen(const mos_fhandle_t *fh, int flags) {
    if (!fh || !fh->len || fh->len > sizeof fh->data || fh->data[fh->len - 1]) return (int)fail(E_INVAL);
    return open(fh->data, flags);
}
/* getdirentries: a struct dirent antiga de 32 bits (d_ino u32, d_reclen u16, d_type u8, d_namlen u8, d_name[256]) */
long getdirentries(int fd, char *buf, size_t n, long *basep) {
    if (!buf) return fail(E_FAULT);
    size_t cap = n < 4096 ? 4096 : n;
    u8 *tmp = malloc(cap * 4 + 4096);
    if (!tmp) return fail(E_NOMEM);
    long base = 0;
    long got = __getdirentries64(fd, tmp, cap * 4, &base);
    if (got <= 0) { free(tmp); if (basep) *basep = base; return got; }
    size_t out = 0;
    for (long off = 0; off < got;) {
        u8 *e = tmp + off;
        u16 rl; memcpy(&rl, e + 16, 2);
        u16 nl; memcpy(&nl, e + 18, 2);
        if (!rl) break;
        if (nl > 255) nl = 255;
        size_t need = (8 + (size_t)nl + 1 + 3) & ~(size_t)3;
        if (out + need > n) break;        /* o resto fica para a próxima: o offset avança só até aqui */
        u64 ino; memcpy(&ino, e, 8);
        u32 i32 = (u32)ino;
        u8 *d = (u8 *)buf + out;
        memcpy(d, &i32, 4);
        u16 r16 = (u16)need; memcpy(d + 4, &r16, 2);
        d[6] = e[20];
        d[7] = (u8)nl;
        memcpy(d + 8, e + 21, nl);
        d[8 + nl] = 0;
        out += need;
        off += rl;
    }
    free(tmp);
    if (basep) *basep = base;
    return (long)out;
}
/* abertura "autenticada": o fd de autenticação seria a assinatura de código do arquivo; o mOS não confere */
int openat_authenticated_np(int fd, const char *path, int flags, int authfd) { return openat(fd, path, flags); }
/* guardas de fd: o mOS não guarda a guarda (guarded_close_np e change_fdguard_np em vscode_libc.c também não);
 * as variantes guardadas fazem a operação comum */
int guarded_open_np(const char *path, const u64 *guard, u32 gflags, int flags, ...) {
    __builtin_va_list ap; __builtin_va_start(ap, flags); int mode = __builtin_va_arg(ap, int); __builtin_va_end(ap);
    if (!guard || !gflags) return (int)fail(E_INVAL);
    return open(path, flags, mode);
}
int __guarded_open_np(const char *path, const u64 *guard, u32 gflags, int flags, int mode) {
    if (!guard || !gflags) return (int)fail(E_INVAL);
    return open(path, flags, mode);
}
int open_dprotected_np(const char *, int, int, int, ...);
int guarded_open_dprotected_np(const char *path, const u64 *guard, u32 gflags, int flags, int cls, int dpflags, ...) {
    __builtin_va_list ap; __builtin_va_start(ap, dpflags); int mode = __builtin_va_arg(ap, int); __builtin_va_end(ap);
    if (!guard || !gflags) return (int)fail(E_INVAL);
    return open_dprotected_np(path, flags, cls, dpflags, mode);
}
int __guarded_open_dprotected_np(const char *path, const u64 *guard, u32 gflags, int flags, int cls, int dpflags, int mode) {
    if (!guard || !gflags) return (int)fail(E_INVAL);
    return open_dprotected_np(path, flags, cls, dpflags, mode);
}
int guarded_kqueue_np(const u64 *guard, u32 gflags) { if (!guard || !gflags) return (int)fail(E_INVAL); return kqueue(); }
long guarded_write_np(int fd, const u64 *guard, const void *buf, size_t n) { return write(fd, buf, n); }
long guarded_pwrite_np(int fd, const u64 *guard, const void *buf, size_t n, long off) { return pwrite(fd, buf, n, off); }
long guarded_writev_np(int fd, const u64 *guard, const void *iov, int cnt) { return writev(fd, iov, cnt); }
int guarded_ftruncate_np(int fd, const u64 *guard, long len) { return ftruncate(fd, len); }
/* minherit: o fork do mOS copia o espaço (VM_INHERIT_COPY, o padrão); compartilhar ou omitir não é suportado */
int minherit(void *addr, size_t len, int inherit) {
    if (inherit < 0 || inherit > 2) return (int)fail(E_INVAL);
    return inherit == 1 /* VM_INHERIT_COPY */ ? 0 : (int)fail(E_NOTSUP);
}
/* file actions: dup2 de um fileport (o fd temporário fica aberto no pai até o processo sair) */
int posix_spawn_file_actions_add_fileportdup2_np(void *fa, u32 fileport, int newfd) {
    int fd = fileport_makefd(fileport);
    if (fd < 0) return 9;   /* EBADF */
    return posix_spawn_file_actions_adddup2(fa, fd, newfd);
}

/* ======================================================================== tempo */
/* ajustar o relógio exige root no XNU; ler o ajuste pendente é livre (sempre 0: o mOS não ajusta aos poucos) */
int adjtime(const void *delta, void *old) {
    if (old) memset(old, 0, 16);
    return delta ? (int)fail(E_PERM) : 0;
}
/* struct ntptimeval { struct timespec time; long maxerror; long esterror; long tai; int time_state; } */
int ntp_gettime(void *tv) {
    if (!tv) return (int)fail(E_FAULT);
    struct { long s, ns; } ts;
    clock_gettime(0 /* CLOCK_REALTIME */, &ts);
    long *p = tv;
    p[0] = ts.s; p[1] = ts.ns; p[2] = 0; p[3] = 0; p[4] = 0;
    *(int *)(p + 5) = 0;    /* TIME_OK */
    return 0;               /* TIME_OK */
}
/* struct timex: modes em primeiro (u32); modes 0 = só leitura */
int ntp_adjtime(void *tx) {
    if (!tx) return (int)fail(E_FAULT);
    u32 modes = *(u32 *)tx;
    if (modes) return (int)fail(E_PERM);
    memset((u8 *)tx + 4, 0, 4);  /* o resto fica como o chamador deixou; offset 0 */
    return 0;                    /* TIME_OK */
}

/* ======================================================================== auditoria (BSM) */
/* o mOS não tem o subsistema de auditoria: ler a identidade devolve a do usuário; gravar/configurar falham como no XNU
 * sem CONFIG_AUDIT (ENOSYS) ou sem privilégio (EPERM) */
int getauid(u32 *auid) { if (!auid) return (int)fail(E_FAULT); *auid = (u32)getuid(); return 0; }
int setauid(const u32 *auid) { return (int)fail(E_PERM); }
/* struct auditinfo { au_id_t ai_auid; au_mask_t ai_mask {u32 success, failure}; au_tid_t ai_termid {dev_t port; u32 machine}; au_asid_t ai_asid; } */
int getaudit(void *ai) {
    if (!ai) return (int)fail(E_FAULT);
    u32 *p = ai;
    memset(p, 0, 24);
    p[0] = (u32)getuid();
    p[5] = (u32)getsid(0);
    return 0;
}
int setaudit(const void *ai) { return (int)fail(E_PERM); }
/* struct auditinfo_addr { auid; mask[2]; termid { port; type; addr[4] }; asid; u64 flags } */
int getaudit_addr(void *aia, int len) {
    if (!aia) return (int)fail(E_FAULT);
    if (len < 48) return (int)fail(E_INVAL);
    u32 *p = aia;
    memset(p, 0, (size_t)len);
    p[0] = (u32)getuid();
    p[4] = 4;               /* AU_IPv4 */
    p[9] = (u32)getsid(0);
    return 0;
}
int setaudit_addr(const void *aia, int len) { return (int)fail(E_PERM); }
int audit(const void *record, int len) { return (int)fail(E_NOSYS); }
int auditon(int cmd, void *data, int len) { return (int)fail(E_NOSYS); }
int auditctl(const char *path) { return (int)fail(E_NOSYS); }
u32 audit_session_self(void) { return 0; }   /* MACH_PORT_NULL: sem porta de sessão de auditoria */
int audit_session_join(u32 port) { return (int)fail(E_INVAL); }
int audit_session_port(int asid, u32 *port) { if (port) *port = 0; return (int)fail(E_NOSYS); }

/* ======================================================================== stackshot (config real, captura não) */
typedef struct { int pid; u64 flags; u64 delta; u32 size_hint; u32 pagetable_mask; void *buf; u32 bufsize; } ss_cfg_t;
void *stackshot_config_create(void) { ss_cfg_t *c = calloc(1, sizeof *c); if (c) c->pid = -1; return c; }
int stackshot_config_set_pid(void *c, int pid) { if (!c) return E_INVAL; ((ss_cfg_t *)c)->pid = pid; return 0; }
int stackshot_config_set_flags(void *c, u64 f) { if (!c) return E_INVAL; ((ss_cfg_t *)c)->flags = f; return 0; }
int stackshot_config_set_delta_timestamp(void *c, u64 t) { if (!c) return E_INVAL; ((ss_cfg_t *)c)->delta = t; return 0; }
int stackshot_config_set_size_hint(void *c, u32 s) { if (!c) return E_INVAL; ((ss_cfg_t *)c)->size_hint = s; return 0; }
int stackshot_config_set_pagetable_mask(void *c, u32 m) { if (!c) return E_INVAL; ((ss_cfg_t *)c)->pagetable_mask = m; return 0; }
void *stackshot_config_get_stackshot_buffer(void *c) { return c ? ((ss_cfg_t *)c)->buf : 0; }
u32 stackshot_config_get_stackshot_size(void *c) { return c ? ((ss_cfg_t *)c)->bufsize : 0; }
int stackshot_config_dealloc_buffer(void *c) {
    if (!c) return E_INVAL;
    ss_cfg_t *s = c;
    free(s->buf); s->buf = 0; s->bufsize = 0;
    return 0;
}
int stackshot_config_dealloc(void *c) { if (!c) return E_INVAL; stackshot_config_dealloc_buffer(c); free(c); return 0; }
/* a captura em kcdata pede o kernel parar as threads e montar o retrato; o mOS não tem essa syscall */
int stackshot_capture_with_config(void *c) { return c ? E_NOTSUP : E_INVAL; }

/* ======================================================================== work intervals */
/* o objeto e as instâncias são daqui; avisar o escalonador (start/update/finish/join) precisa do kernel (ENOTSUP) */
typedef struct { u64 id; u32 flags; u32 port; } wi_t;
typedef struct { wi_t *wi; u64 id, start, deadline, finish, complexity; } wii_t;
int work_interval_create(wi_t **out, u32 flags) { if (out) *out = 0; return (int)fail(E_NOTSUP); }
int work_interval_destroy(wi_t *wi) { if (!wi) return (int)fail(E_INVAL); free(wi); return 0; }
int work_interval_copy_port(wi_t *wi, u32 *port) { if (port) *port = 0; return (int)fail(wi ? E_NOTSUP : E_INVAL); }
int work_interval_get_flags_from_port(u32 port, u32 *flags) { if (flags) *flags = 0; return (int)fail(E_INVAL); }
int work_interval_join(wi_t *wi) { return (int)fail(wi ? E_NOTSUP : E_INVAL); }
int work_interval_join_port(u32 port) { return (int)fail(E_INVAL); }
int work_interval_leave(void) { return 0; }   /* nenhuma thread está num work interval: sair não tem efeito */
int work_interval_notify(wi_t *wi, u64 start, u64 finish, u64 deadline, u64 next_start, u32 flags) { return (int)fail(wi ? E_NOTSUP : E_INVAL); }
int work_interval_notify_simple(wi_t *wi, u64 start, u64 deadline, u64 next_start) { return (int)fail(wi ? E_NOTSUP : E_INVAL); }
wii_t *work_interval_instance_alloc(wi_t *wi) { wii_t *i = calloc(1, sizeof *i); if (i) i->wi = wi; return i; }
void work_interval_instance_free(wii_t *i) { free(i); }
void work_interval_instance_clear(wii_t *i) { if (i) { wi_t *w = i->wi; memset(i, 0, sizeof *i); i->wi = w; } }
void work_interval_instance_set_start(wii_t *i, u64 t) { if (i) i->start = t; }
void work_interval_instance_set_deadline(wii_t *i, u64 t) { if (i) i->deadline = t; }
void work_interval_instance_set_finish(wii_t *i, u64 t) { if (i) i->finish = t; }
void work_interval_instance_set_complexity(wii_t *i, u64 c) { if (i) i->complexity = c; }
u64 work_interval_instance_get_id(wii_t *i) { return i ? i->id : 0; }
u64 work_interval_instance_get_start(wii_t *i) { return i ? i->start : 0; }
u64 work_interval_instance_get_deadline(wii_t *i) { return i ? i->deadline : 0; }
u64 work_interval_instance_get_finish(wii_t *i) { return i ? i->finish : 0; }
u64 work_interval_instance_get_complexity(wii_t *i) { return i ? i->complexity : 0; }
int work_interval_instance_get_telemetry_data(wii_t *i, void *data, size_t sz) { if (data && sz) memset(data, 0, sz); return (int)fail(i ? E_NOTSUP : E_INVAL); }
int work_interval_instance_start(wii_t *i) {
    if (!i || !i->wi || !i->start || i->deadline < i->start) return (int)fail(E_INVAL);
    return (int)fail(E_NOTSUP);
}
int work_interval_instance_update(wii_t *i) {
    if (!i || !i->wi || !i->start || i->deadline < i->start) return (int)fail(E_INVAL);
    return (int)fail(E_NOTSUP);
}
int work_interval_instance_finish(wii_t *i) {
    if (!i || !i->wi || !i->start || i->finish < i->start) return (int)fail(E_INVAL);
    return (int)fail(E_NOTSUP);
}

/* ======================================================================== intervalos de VM (mach_vm_range_create) */
int mach_vm_range_create(u32 task, int flavor, void *recipes, u32 count) { return KERN_NOT_SUPPORTED; }

/* tabela das chaves do os_alloc_once (OS_ALLOC_ONCE_KEY_MAX = 100): a macro inline lê o ptr direto daqui e, se for
 * nulo, chama _os_alloc_once (platform_extra.c) com o endereço da entrada */
struct { long once; void *ptr; } _os_alloc_once_table[100];
