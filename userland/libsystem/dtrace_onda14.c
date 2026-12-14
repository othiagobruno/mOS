/*
 * mOS libSystem — libdtrace (o consumidor do DTrace: /usr/lib/libdtrace.dylib, header <dtrace.h>).
 *
 * O mOS não tem o dispositivo /dev/dtrace nem provedores de probe no kernel. Por isso:
 *  - dtrace_open/dtrace_vopen sem DTRACE_O_NODEV (e sem vetor) devolvem NULL com o erro que o libdtrace dá quando o
 *    open do dispositivo falha (ENOENT -> EDT_NOENT, EACCES/EPERM -> EDT_NOPERM, outro -> o próprio errno);
 *  - com DTRACE_O_NODEV o handle é real: opções (dtrace_setopt/getopt com os nomes, as unidades e a validação do
 *    libdtrace), erros (EDT_*), handlers, programas e statements, saída formatada (printf/printa/system/freopen),
 *    DOF (dtrace_dof_create, dtrace_getopt_dof), o header de provedores, os tipos intrínsecos do C e do D e a
 *    tradução de descrições de probe e de atributos de estabilidade;
 *  - as operações que conversam com o kernel passam por dt_ioctl: com o vetor de dtrace_vopen elas vão para o
 *    dtv_ioctl do cliente; sem vetor e sem dispositivo falham com EBADF, como o libdtrace sem descritor;
 *  - o compilador D não existe aqui: dtrace_program_strcompile/fcompile aceitam só a unidade vazia (com
 *    DTRACE_C_EMPTY), comentários e as diretivas "#pragma D option"; qualquer cláusula devolve EDT_COMPILER com
 *    a mensagem em dtrace_errmsg. Sem kernel não há símbolos nem CTF de módulos: as buscas por símbolo e módulo
 *    devolvem EDT_NOSYM/EDT_NOMOD/EDT_NOSYMADDR, e os únicos objetos são os contêineres "C" e "D".
 * Os textos das mensagens e as constantes são os do libdtrace do macOS.
 */
#include "sys.h"
#include "libc.h"

int snprintf(char *b, size_t n, const char *fmt, ...);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
int *__error(void);
int ioctl(int fd, unsigned long req, ...);
int fprintf(void *f, const char *fmt, ...);
size_t fwrite(const void *p, size_t sz, size_t n, void *f);
size_t fread(void *p, size_t sz, size_t n, void *f);
int fputs(const char *s, void *f);
int fflush(void *f);
void *freopen(const char *path, const char *mode, void *f);
int fileno(void *f);
int dup(int fd);
int dup2(int a, int b);
int system(const char *cmd);
int access(const char *p, int mode);
int getpid(void);
int getppid(void);
unsigned getuid(void);
unsigned geteuid(void);
unsigned getgid(void);
unsigned getegid(void);
int getpgrp(void);
int getsid(int pid);
int strcasecmp(const char *a, const char *b);
char *strrchr(const char *s, int c);
char *strstr(const char *h, const char *n);
char *strcat(char *d, const char *s);
int isalnum(int c);
int isprint(int c);
unsigned long long strtoull(const char *s, char **end, int base);
long long strtoll(const char *s, char **end, int base);
int sysctlbyname(const char *name, void *old, size_t *oldlen, void *nw, size_t nwlen);
int nanosleep(const void *req, void *rem);
int clock_gettime(int clk, void *ts);
void *dlsym(void *h, const char *name);
char *__cxa_demangle(const char *m, char *buf, size_t *n, int *status);
typedef struct { long sec, nsec; } dt_ts_t;
struct dt_tm { int sec, min, hour, mday, mon, year, wday, yday, isdst; long gmtoff; char *zone; };
struct dt_tm *localtime_r(const long *t, struct dt_tm *out);
size_t strftime(char *s, size_t max, const char *fmt, const struct dt_tm *tm);
typedef struct { char sysname[256], nodename[256], release[256], version[256], machine[256]; } dt_utsname_t;
int uname(dt_utsname_t *u);

#define DT_ERRNO (*__error())
#define E_PERM 1
#define E_NOENT 2
#define E_BADF 9
#define E_NOMEM 12
#define E_ACCES 13
#define E_INVAL 22

/* ============================================================================ tipos (layout de <sys/dtrace.h>) */
typedef u32 dtrace_id_t;
typedef i64 dtrace_optval_t;
typedef u16 dtrace_actkind_t;
typedef i64 dtrace_aggvarid_t;
typedef int dtrace_probespec_t;
typedef u8 dtrace_stability_t;
typedef u8 dtrace_class_t;
typedef long ctf_id_t;
typedef int cpu_type_t;

typedef struct { dtrace_stability_t dtat_name, dtat_data; dtrace_class_t dtat_class; } dtrace_attribute_t;
typedef struct {
    dtrace_id_t dtpd_id;
    char dtpd_provider[64];
    char dtpd_mod[64];
    char dtpd_func[128];
    char dtpd_name[64];
} dtrace_probedesc_t;
typedef struct dtrace_difo dtrace_difo_t;
typedef struct { dtrace_difo_t *dtpdd_difo; void *dtpdd_predicate; } dtrace_preddesc_t;
typedef struct dtrace_actdesc {
    dtrace_difo_t *dtad_difo;
    struct dtrace_actdesc *dtad_next;
    dtrace_actkind_t dtad_kind;
    u32 dtad_ntuple;
    u64 dtad_arg;
    u64 dtad_uarg;
    int dtad_refcnt;
} dtrace_actdesc_t;
typedef struct {
    dtrace_actdesc_t *dted_action;
    dtrace_preddesc_t dted_pred;
    dtrace_probedesc_t dted_probe;
    u64 dted_uarg;
    int dted_refcnt;
    u64 dted_probegen;
} dtrace_ecbdesc_t;
typedef struct {
    dtrace_actkind_t dtrd_action;
    u32 dtrd_size;
    u32 dtrd_offset;
    u16 dtrd_alignment;
    u16 dtrd_format;
    u64 dtrd_arg;
    u64 dtrd_uarg;
} dtrace_recdesc_t;
typedef struct {
    u64 dtst_dyndrops, dtst_dyndrops_rinsing, dtst_dyndrops_dirty, dtst_specdrops, dtst_specdrops_busy,
        dtst_specdrops_unavail, dtst_errors, dtst_filled, dtst_stkstroverflows, dtst_dblerrors;
    char dtst_killed, dtst_exiting, dtst_pad[6];
} dtrace_status_t;

typedef struct dtrace_hdl dtrace_hdl_t;
typedef struct dtrace_prog dtrace_prog_t;
typedef struct {
    dtrace_ecbdesc_t *dtsd_ecbdesc;
    dtrace_actdesc_t *dtsd_action;
    dtrace_actdesc_t *dtsd_action_last;
    void *dtsd_aggdata, *dtsd_fmtdata, *dtsd_strdata;
    void (*dtsd_callback)(void);
    void *dtsd_data;
    dtrace_attribute_t dtsd_descattr, dtsd_stmtattr;
} dtrace_stmtdesc_t;
typedef struct {
    dtrace_attribute_t dpi_descattr, dpi_stmtattr;
    unsigned dpi_aggregates, dpi_recgens, dpi_matches, dpi_speculations;
} dtrace_proginfo_t;
typedef struct {
    dtrace_hdl_t *dtpda_handle;
    void *dtpda_edesc;
    dtrace_probedesc_t *dtpda_pdesc;
    int dtpda_cpu;
    char *dtpda_data;
    int dtpda_flow;
    const char *dtpda_prefix;
    int dtpda_indent;
} dtrace_probedata_t;
typedef struct {
    dtrace_hdl_t *dtbda_handle;
    const char *dtbda_buffered;
    dtrace_probedata_t *dtbda_probe;
    const dtrace_recdesc_t *dtbda_recdesc;
    const void *dtbda_aggdata;
    u32 dtbda_flags;
} dtrace_bufdata_t;
typedef struct {
    int (*dtv_ioctl)(void *, int, void *);
    int (*dtv_lookup_by_addr)(void *, u64, void *, void *);
    int (*dtv_status)(void *, int);
    long (*dtv_sysconf)(void *, int);
} dtrace_vector_t;
typedef struct {
    long st_name; u8 st_info, st_other; u16 st_shndx; u64 st_value; u64 st_size;
#if defined(__aarch64__)
    u32 st_arch_subinfo;
#endif
} dt_gelf_sym_t;
typedef struct { const char *dts_object; const char *dts_name; unsigned long dts_id; } dtrace_syminfo_t;
typedef struct ctf_file ctf_file_t;
typedef struct { const char *dtt_object; ctf_file_t *dtt_ctfp; ctf_id_t dtt_type; unsigned dtt_flags; } dtrace_typeinfo_t;
typedef struct {
    const char *dto_name, *dto_file; int dto_id; unsigned dto_flags;
    u64 dto_text_va, dto_text_size, dto_data_va, dto_data_size, dto_bss_va, dto_bss_size;
} dtrace_objinfo_t;
typedef struct {
    dtrace_attribute_t dtp_attr, dtp_arga; const dtrace_typeinfo_t *dtp_argv; int dtp_argc;
} dtrace_probeinfo_t;

typedef int dtrace_handle_err_f(const void *, void *);
typedef int dtrace_handle_drop_f(const void *, void *);
typedef void dtrace_handle_proc_f(void *, const char *, void *);
typedef int dtrace_handle_buffered_f(const dtrace_bufdata_t *, void *);
typedef int dtrace_handle_setopt_f(const void *, void *);
typedef int dtrace_stmt_f(dtrace_hdl_t *, dtrace_prog_t *, dtrace_stmtdesc_t *, void *);
typedef int dtrace_consume_probe_f(const dtrace_probedata_t *, void *);
typedef int dtrace_consume_rec_f(const dtrace_probedata_t *, const dtrace_recdesc_t *, void *);
typedef int dtrace_aggregate_f(const void *, void *);
typedef int dtrace_aggregate_walk_f(dtrace_hdl_t *, dtrace_aggregate_f *, void *);
typedef int dtrace_aggregate_walk_joined_f(const void **, const int, void *);
typedef int dtrace_probe_f(dtrace_hdl_t *, const dtrace_probedesc_t *, void *);
typedef int dtrace_obj_f(dtrace_hdl_t *, const dtrace_objinfo_t *, void *);

/* constantes de <dtrace.h> e <sys/dtrace.h> */
#define DTRACE_VERSION 3
#define DTRACE_O_NODEV 0x01
#define DTRACE_O_MASK 0x0f
#define DTRACE_C_EMPTY 0x0002
#define DTRACE_C_CTL 0x2000
#define DTRACE_C_MASK 0x3bff
#define DTRACE_D_MASK 0x03
#define DTRACE_PROBESPEC_NONE (-1)
#define DTRACE_PROBESPEC_NAME 3
#define DTRACE_STATUS_NONE 0
#define DTRACE_STATUS_OKAY 1
#define DTRACE_STATUS_EXITED 2
#define DTRACE_STATUS_FILLED 3
#define DTRACE_STATUS_STOPPED 4
#define DTRACE_WORKSTATUS_ERROR (-1)
#define DTRACE_WORKSTATUS_OKAY 0
#define DTRACE_WORKSTATUS_DONE 1
#define DTRACEOPT_UNSET ((dtrace_optval_t)-2)
#define DTRACEOPT_MAX 33
#define DTRACEACT_DIFEXPR 1
#define DTRACEACT_EXIT 2
#define DTRACEACT_PRINTF 3
#define DTRACEACT_PRINTA 4
#define DTRACEACT_SPECULATE 0x601
#define DTRACEACT_CLASS(x) ((x) & 0xff00)
#define DTRACEACT_AGGREGATION 0x0700
#define DTRACE_OBJ_EXEC ((const char *)0L)
#define DTRACE_OBJ_RTLD ((const char *)1L)
#define DTRACE_OBJ_CDEFS ((const char *)2L)
#define DTRACE_OBJ_DDEFS ((const char *)3L)
#define DTRACE_OBJ_EVERY ((const char *)-1L)
#define DTRACE_OBJ_KMODS ((const char *)-2L)
#define DTRACE_OBJ_UMODS ((const char *)-3L)
#define DT_IOC (0x20006400u)          /* _IO('d', 0) no macOS */
#define DTRACEIOC_PROBES (DT_IOC | 2)
#define DTRACEIOC_BUFSNAP (DT_IOC | 4)
#define DTRACEIOC_PROBEMATCH (DT_IOC | 5)
#define DTRACEIOC_ENABLE (DT_IOC | 6)
#define DTRACEIOC_AGGSNAP (DT_IOC | 7)
#define DTRACEIOC_STATUS (DT_IOC | 11)
#define DTRACEIOC_GO (DT_IOC | 12)
#define DTRACEIOC_STOP (DT_IOC | 13)
#define DTRACEIOC_PROCWAITFOR (DT_IOC | 32)
#define DTRACEIOC_SLEEP (DT_IOC | 33)
#define DTRACEIOC_SIGNAL (DT_IOC | 34)

/* ============================================================================ erros EDT_* */
enum {
    EDT_BASE = 1000, EDT_VERSION = 1000, EDT_VERSINVAL, EDT_VERSUNDEF, EDT_VERSREDUCED, EDT_CTF, EDT_COMPILER,
    EDT_NOREG, EDT_NOTUPREG, EDT_NOMEM, EDT_INT2BIG, EDT_STR2BIG, EDT_NOMOD, EDT_NOPROV, EDT_NOPROBE, EDT_NOSYM,
    EDT_NOSYMADDR, EDT_NOTYPE, EDT_NOVAR, EDT_NOAGG, EDT_BADSCOPE, EDT_BADSPEC, EDT_BADSPCV, EDT_BADID,
    EDT_NOTLOADED, EDT_NOCTF, EDT_DATAMODEL, EDT_DIFVERS, EDT_BADAGG, EDT_FIO, EDT_DIFINVAL, EDT_DIFSIZE,
    EDT_DIFFAULT, EDT_BADPROBE, EDT_BADPGLOB, EDT_NOSCOPE, EDT_NODECL, EDT_DMISMATCH, EDT_DOFFSET, EDT_DALIGN,
    EDT_BADOPTNAME, EDT_BADOPTVAL, EDT_BADOPTCTX, EDT_CPPFORK, EDT_CPPEXEC, EDT_CPPENT, EDT_CPPERR, EDT_SYMOFLOW,
    EDT_ACTIVE, EDT_DESTRUCTIVE, EDT_NOANON, EDT_ISANON, EDT_ENDTOOBIG, EDT_NOCONV, EDT_BADCONV, EDT_BADERROR,
    EDT_ERRABORT, EDT_DROPABORT, EDT_DIRABORT, EDT_BADRVAL, EDT_BADNORMAL, EDT_BUFTOOSMALL, EDT_BADTRUNC,
    EDT_BUSY, EDT_NOPERM, EDT_NOENT, EDT_BRICKED, EDT_HARDWIRE, EDT_ELFVERSION, EDT_NOBUFFERED, EDT_UNSTABLE,
    EDT_BADSETOPT, EDT_BADSTACKPC, EDT_BADAGGVAR, EDT_OVERSION, EDT_ENABLING_ERR, EDT_NOPROBES, EDT_SYMBOLICATE,
    EDT_SIP, EDT_BOOTARGS, EDT_OPTUNSUPPORTED, EDT_LOGMOVED, EDT_MAX
};
static const char *const dt_errtab[] = {
    "Client requested version newer than library", "Version is not properly formatted or is too large",
    "Requested version is not supported by compiler", "Requested version conflicts with earlier setting",
    "Unexpected libctf error", "Error in D program compilation", "Insufficient registers to generate code",
    "Insufficient tuple registers to generate code", "Memory allocation failure",
    "Integer constant table limit exceeded", "String constant table limit exceeded", "Unknown module name",
    "Unknown provider name", "No probe matches description", "Unknown symbol name", "No symbol corresponds to address",
    "Unknown type name", "Unknown variable name", "Unknown aggregation name",
    "Improper use of scoping operator in type name", "Overspecified probe description",
    "Undefined macro variable in probe description", "Unknown probe identifier", "Module is no longer loaded",
    "Module does not contain any CTF data", "Module and program data models do not match",
    "Library uses newer DIF version than kernel", "Unknown aggregating action",
    "Error occurred while reading from input stream", "DIF program content is invalid",
    "DIF program exceeds maximum program size", "DIF program contains invalid pointer", "Invalid probe specification",
    "Probe description has too many globbing characters", "Declaration scope stack underflow",
    "Declaration stack underflow", "Data record list does not match statement",
    "Data record offset exceeds buffer boundary", "Data record has inappropriate alignment", "Invalid option name",
    "Invalid value for specified option", "Option cannot be used from within a D program",
    "Failed to fork preprocessor", "Failed to exec preprocessor", "Preprocessor not found",
    "Preprocessor failed to process input program", "Symbol table identifier space exhausted",
    "Operation illegal when tracing is active", "Destructive actions not allowed", "No anonymous tracing state",
    "Can't claim anonymous state and enable probes", "END enablings exceed size of principal buffer",
    "Failed to load type for printf conversion", "Incomplete printf conversion", "Invalid library ERROR action",
    "Abort due to error", "Abort due to drop", "Abort explicitly directed", "Invalid return value from callback",
    "Invalid normalization", "Enabling exceeds size of buffer", "Invalid truncation",
    "DTrace cannot be used when kernel debugger is active", "DTrace requires additional privileges",
    "DTrace device not available on system", "Abort due to systemic unresponsiveness",
    "Failed to load language definitions", "libelf is out-of-date with respect to libdtrace",
    "Attempt to buffer output without handler", "Description matched an unstable set of probes",
    "Invalid setopt() library action", "Invalid stack program counter size", "Invalid aggregation variable identifier",
    "Failed to enable probe", "Client requested deprecated version of library", "Unable to get symbols for pid",
    "Could not symbolicate", "System Integrity Protection is on", "Could not retrieve boot-args",
    "Option value not supported on this OS", "Debug logs moved to system logs",
};

/* ============================================================================ o handle */
#define DT_MAGIC 0x64547248u
typedef struct dt_pfconv { char spec[40]; char conv; u8 star_w, star_p, agg; } dt_pfconv_t;
typedef struct dt_pfargv {
    struct dt_pfargv *next;
    char *text;                       /* o formato original (dtrace_printf_format devolve ele) */
    int printa;
    int nconv;
    struct { const char *lit; size_t litlen; dt_pfconv_t c; } *seg;   /* literal antes da conversão + conversão */
    int nseg;
    const char *tail; size_t taillen;
} dt_pfargv_t;
typedef struct dt_stmt_node { struct dt_stmt_node *next; dtrace_stmtdesc_t *sdp; } dt_stmt_node_t;
struct dtrace_prog {
    dtrace_prog_t *next;
    dt_stmt_node_t *stmts, *last;
    int nstmts;
};
typedef struct dt_dofbuf { struct dt_dofbuf *next; void *p; } dt_dofbuf_t;
struct dtrace_hdl {
    u32 magic;
    int version, oflags, fd, err;
    char errmsg[1024];
    const dtrace_vector_t *vec; void *varg;
    dtrace_optval_t opt[DTRACEOPT_MAX];
    u32 cflags;                       /* DTRACE_C_* ligados por opção */
    u32 dflags;                       /* aggpercpu, droptags, ... */
    u32 dversion;                     /* versão da linguagem pedida (DT_VERSION_NUMBER) */
    int iregs, tregs, tree;
    char *sopt[16];                   /* opções de texto (libdir, cpppath, ...): última atribuição */
    int active, stopped;
    i64 last_switch, last_agg, last_status;
    dtrace_handle_err_f *h_err; void *h_err_arg;
    dtrace_handle_drop_f *h_drop; void *h_drop_arg;
    dtrace_handle_proc_f *h_proc; void *h_proc_arg;
    dtrace_handle_buffered_f *h_buf; void *h_buf_arg;
    dtrace_handle_setopt_f *h_setopt; void *h_setopt_arg;
    dtrace_prog_t *progs;
    dt_pfargv_t *pfs;
    dt_dofbuf_t *dofs;
    int saved_out_fd;                 /* dtrace_freopen: o descritor original da saída */
};

static int dt_set_errno(dtrace_hdl_t *h, int e) { if (h) h->err = e; DT_ERRNO = e; return -1; }
static void *dt_zalloc(dtrace_hdl_t *h, size_t n) {
    void *p = calloc(1, n);
    if (!p) dt_set_errno(h, EDT_NOMEM);
    return p;
}
static i64 dt_now(void) { dt_ts_t t; clock_gettime(0, &t); return (i64)t.sec * 1000000000LL + t.nsec; }

/* o canal com o kernel: o vetor do cliente ou o descritor do dispositivo; sem os dois, EBADF */
static int dt_ioctl(dtrace_hdl_t *h, unsigned cmd, void *arg) {
    if (h->vec && h->vec->dtv_ioctl) return h->vec->dtv_ioctl(h->varg, (int)cmd, arg);
    if (h->fd >= 0) return ioctl(h->fd, cmd, arg);
    DT_ERRNO = E_BADF;
    return -1;
}

const char *const _dtrace_version = "Sun D 1.19";
int _dtrace_disallow_dsym = 0;

/* ============================================================================ abrir e fechar */
static dtrace_hdl_t *dt_open_fail(int *errp, int e) { if (errp) *errp = e; return 0; }

dtrace_hdl_t *dtrace_vopen(int version, int flags, int *errp, const dtrace_vector_t *vec, void *arg) {
    if (version <= 0) return dt_open_fail(errp, E_INVAL);
    if (version > DTRACE_VERSION) return dt_open_fail(errp, EDT_VERSION);
    if (version < DTRACE_VERSION) return dt_open_fail(errp, EDT_OVERSION);
    if (flags & ~DTRACE_O_MASK) return dt_open_fail(errp, E_INVAL);
    int fd = -1;
    if (!vec && !(flags & DTRACE_O_NODEV)) {
        fd = open("/dev/dtrace", 2 /* O_RDWR */);
        if (fd < 0) {
            int e = DT_ERRNO;
            if (e == E_ACCES || e == E_PERM) e = EDT_NOPERM;
            else if (e == E_NOENT) e = EDT_NOENT;
            return dt_open_fail(errp, e);
        }
    }
    dtrace_hdl_t *h = calloc(1, sizeof *h);
    if (!h) { if (fd >= 0) close(fd); return dt_open_fail(errp, EDT_NOMEM); }
    h->magic = DT_MAGIC;
    h->version = version;
    h->oflags = flags;
    h->fd = fd;
    h->vec = vec;
    h->varg = arg;
    for (int i = 0; i < DTRACEOPT_MAX; i++) h->opt[i] = DTRACEOPT_UNSET;
    h->dversion = (1u << 24) | (17u << 12);          /* a última versão da linguagem que a tabela aceita */
    h->iregs = 8;
    h->tregs = 8;
    h->saved_out_fd = -1;
    if (errp) *errp = 0;
    return h;
}
dtrace_hdl_t *dtrace_open(int version, int flags, int *errp) { return dtrace_vopen(version, flags, errp, 0, 0); }

static void dt_stmt_free(dtrace_stmtdesc_t *sdp);
static void dt_prog_free(dtrace_prog_t *p) {
    for (dt_stmt_node_t *n = p->stmts, *nx; n; n = nx) { nx = n->next; dt_stmt_free(n->sdp); free(n); }
    free(p);
}
void dtrace_close(dtrace_hdl_t *h) {
    if (!h || h->magic != DT_MAGIC) return;
    if (h->active && !h->stopped) dt_ioctl(h, DTRACEIOC_STOP, &(int){0});
    for (dtrace_prog_t *p = h->progs, *nx; p; p = nx) { nx = p->next; dt_prog_free(p); }
    for (dt_pfargv_t *f = h->pfs, *nx; f; f = nx) { nx = f->next; free(f->text); free(f->seg); free(f); }
    for (dt_dofbuf_t *d = h->dofs, *nx; d; d = nx) { nx = d->next; free(d->p); free(d); }
    for (int i = 0; i < 16; i++) free(h->sopt[i]);
    if (h->saved_out_fd >= 0) close(h->saved_out_fd);
    if (h->fd >= 0) close(h->fd);
    h->magic = 0;
    free(h);
}

int dtrace_errno(dtrace_hdl_t *h) { return h ? h->err : 0; }
const char *dtrace_errmsg(dtrace_hdl_t *h, int e) {
    if (e == EDT_COMPILER && h && h->errmsg[0]) return h->errmsg;
    if (e >= EDT_BASE && e < EDT_MAX) return dt_errtab[e - EDT_BASE];
    static char unk[48];
    if (e >= EDT_BASE || e < 0) { snprintf(unk, sizeof unk, "Unknown error: %d", e); return unk; }
    return strerror(e);
}

static const char *const dt_faults[] = {
    "unknown fault", "invalid address", "invalid alignment", "illegal operation", "divide-by-zero",
    "out of scratch space", "invalid kernel access", "invalid user access", "tuple stack overflow", "bad stack",
};
const char *dtrace_faultstr(dtrace_hdl_t *h, int f) {
    (void)h;
    if (f >= 0 && f < (int)(sizeof dt_faults / sizeof *dt_faults)) return dt_faults[f];
    if (f == 1000) return "library-level fault";
    return "unknown fault";
}
static const char *const dt_subrs[] = {
    "rand", "mutex_owned", "mutex_owner", "mutex_type_adaptive", "mutex_type_spin", "rw_read_held",
    "rw_write_held", "rw_iswriter", "copyin", "copyinstr", "speculation", "progenyof", "strlen", "copyout",
    "copyoutstr", "alloca", "bcopy", "copyinto", "msgdsize", "msgsize", "getmajor", "getminor", "ddi_pathname",
    "strjoin", "lltostr", "basename", "dirname", "cleanpath", "strchr", "strrchr", "strstr", "strtok", "substr",
    "index", "rindex", "htons", "htonl", "htonll", "ntohs", "ntohl", "ntohll", "inet_ntop", "inet_ntoa",
    "inet_ntoa6",
};
const char *dtrace_subrstr(dtrace_hdl_t *h, int s) {
    (void)h;
    if (s >= 0 && s < (int)(sizeof dt_subrs / sizeof *dt_subrs)) return dt_subrs[s];
    if (s == 201) return "kdebug_trace";
    if (s == 202) return "kdebug_trace_string";
    if (s == 207) return "livedump";
    return "unknown";
}

/* ============================================================================ estabilidade e classes */
static const char *const dt_stab[] = { "Internal", "Private", "Obsolete", "External", "Unstable", "Evolving", "Stable", "Standard" };
static const char *const dt_class[] = { "Unknown", "CPU", "Platform", "Group", "ISA", "Common" };
const char *dtrace_stability_name(dtrace_stability_t s) { return s <= 7 ? dt_stab[s] : 0; }
const char *dtrace_class_name(dtrace_class_t c) { return c <= 5 ? dt_class[c] : 0; }

char *dtrace_attr2str(dtrace_attribute_t a, char *buf, size_t len) {
    const char *n = dtrace_stability_name(a.dtat_name), *d = dtrace_stability_name(a.dtat_data);
    const char *c = dtrace_class_name(a.dtat_class);
    if (!n || !d || !c) return 0;
    snprintf(buf, len, "%s/%s/%s", n, d, c);
    return buf;
}
int dtrace_str2attr(const char *s, dtrace_attribute_t *a) {
    if (!s || !a) return -1;
    a->dtat_name = 7; a->dtat_data = 7; a->dtat_class = 5;          /* Standard/Standard/Common */
    char tok[64];
    int field = 0;
    const char *p = s;
    if (!*p) return 0;
    for (;;) {
        const char *q = strchr(p, '/');
        size_t n = q ? (size_t)(q - p) : strlen(p);
        if (n >= sizeof tok || field > 2) return -1;
        memcpy(tok, p, n); tok[n] = 0;
        int v = -1;
        if (field < 2) { for (int i = 0; i <= 7; i++) if (!strcasecmp(tok, dt_stab[i])) v = i; }
        else { for (int i = 0; i <= 5; i++) if (!strcasecmp(tok, dt_class[i])) v = i; }
        if (v < 0) return -1;
        if (field == 0) a->dtat_name = (u8)v; else if (field == 1) a->dtat_data = (u8)v; else a->dtat_class = (u8)v;
        field++;
        if (!q) return 0;
        p = q + 1;
    }
}

cpu_type_t dtrace_str2arch(const char *s) {
    if (!s) return 0;
    if (!strcmp(s, "x86_64")) return 0x1000007;
    if (!strcmp(s, "i386")) return 7;
    if (!strcmp(s, "arm64")) return 0x100000c;
    if (!strcmp(s, "arm")) return 12;
    return 0;
}

/* ============================================================================ descrições de probe */
char *dtrace_desc2str(const dtrace_probedesc_t *pdp, char *buf, size_t len) {
    if (pdp->dtpd_id != 0) snprintf(buf, len, "%u", pdp->dtpd_id);
    else snprintf(buf, len, "%s:%s:%s:%s", pdp->dtpd_provider, pdp->dtpd_mod, pdp->dtpd_func, pdp->dtpd_name);
    return buf;
}

/* expande as variáveis de macro ($1.., $pid, $target...) no fim de um componente */
static int dt_expand(dtrace_hdl_t *h, const char *s, size_t n, int argc, char *const argv[], char *out, size_t cap) {
    const char *dol = memchr(s, '$', n);
    char val[64];
    size_t pre = n;
    if (dol) {
        pre = (size_t)(dol - s);
        const char *v = dol + 1;
        size_t vn = n - pre - 1;
        char name[32];
        if (vn == 0 || vn >= sizeof name) return dt_set_errno(h, EDT_BADSPCV);
        memcpy(name, v, vn); name[vn] = 0;
        int alldig = 1;
        for (size_t i = 0; i < vn; i++) if (!isdigit((unsigned char)name[i])) alldig = 0;
        if (alldig) {
            long idx = strtol(name, 0, 10);
            if (idx >= argc || !argv || !argv[idx]) return dt_set_errno(h, EDT_BADSPCV);
            snprintf(val, sizeof val, "%s", argv[idx]);
        } else if (!strcmp(name, "pid")) snprintf(val, sizeof val, "%d", getpid());
        else if (!strcmp(name, "ppid")) snprintf(val, sizeof val, "%d", getppid());
        else if (!strcmp(name, "uid")) snprintf(val, sizeof val, "%u", getuid());
        else if (!strcmp(name, "euid")) snprintf(val, sizeof val, "%u", geteuid());
        else if (!strcmp(name, "gid")) snprintf(val, sizeof val, "%u", getgid());
        else if (!strcmp(name, "egid")) snprintf(val, sizeof val, "%u", getegid());
        else if (!strcmp(name, "pgid")) snprintf(val, sizeof val, "%d", getpgrp());
        else if (!strcmp(name, "sid")) snprintf(val, sizeof val, "%d", getsid(0));
        else if (!strcmp(name, "target")) snprintf(val, sizeof val, "%d", 0);   /* sem processo alvo */
        else return dt_set_errno(h, EDT_BADSPCV);
    }
    size_t vl = dol ? strlen(val) : 0;
    if (pre + vl >= cap) return dt_set_errno(h, EDT_BADPROBE);
    memcpy(out, s, pre);
    if (vl) memcpy(out + pre, val, vl);
    out[pre + vl] = 0;
    return 0;
}

int dtrace_xstr2desc(dtrace_hdl_t *h, dtrace_probespec_t spec, const char *s, int argc, char *const argv[],
                     dtrace_probedesc_t *pdp) {
    if (!s || !pdp || spec < DTRACE_PROBESPEC_NONE || spec > DTRACE_PROBESPEC_NAME) return dt_set_errno(h, E_INVAL);
    memset(pdp, 0, sizeof *pdp);
    char *fields[4] = { pdp->dtpd_provider, pdp->dtpd_mod, pdp->dtpd_func, pdp->dtpd_name };
    size_t caps[4] = { sizeof pdp->dtpd_provider, sizeof pdp->dtpd_mod, sizeof pdp->dtpd_func, sizeof pdp->dtpd_name };
    int slot = spec;
    const char *end = s + strlen(s);
    for (;;) {
        const char *start = end;
        while (start > s && start[-1] != ':') start--;
        char tmp[256];
        if (dt_expand(h, start, (size_t)(end - start), argc, argv, tmp, sizeof tmp) != 0) return -1;
        if (slot < 0) return dt_set_errno(h, EDT_BADSPEC);                 /* descrição com campos demais */
        if (strlen(tmp) >= caps[slot]) return dt_set_errno(h, EDT_BADPROBE);
        strcpy(fields[slot], tmp);
        slot--;
        if (start == s) break;
        end = start - 1;
    }
    return 0;
}
int dtrace_str2desc(dtrace_hdl_t *h, dtrace_probespec_t spec, const char *s, dtrace_probedesc_t *pdp) {
    return dtrace_xstr2desc(h, spec, s, 0, 0, pdp);
}

/* ============================================================================ opções */
enum { OK_INT, OK_SIZE, OK_RATE, OK_POLICY, OK_RESIZE, OK_NOTSUP, OK_CFLAG, OK_DFLAG, OK_ANY, OK_STR, OK_VERSION, OK_POSINT };
typedef struct { const char *name; u8 kind; i16 idx; u32 bits; } dt_optdef_t;
/* idx >= 0: opção do runtime (DTRACEOPT_*), lida por dtrace_getopt; idx < 0: opção do compilador/biblioteca */
static const dt_optdef_t dt_opts[] = {
    {"bufsize", OK_SIZE, 0, 0}, {"bufpolicy", OK_POLICY, 1, 0}, {"dynvarsize", OK_SIZE, 2, 0},
    {"aggsize", OK_SIZE, 3, 0}, {"specsize", OK_SIZE, 4, 0}, {"nspec", OK_INT, 5, 0}, {"strsize", OK_SIZE, 6, 0},
    {"cleanrate", OK_RATE, 7, 0}, {"cpu", OK_INT, 8, 0}, {"bufresize", OK_RESIZE, 9, 0}, {"grabanon", OK_INT, 10, 0},
    {"flowindent", OK_INT, 11, 0}, {"quiet", OK_INT, 12, 0}, {"stackframes", OK_INT, 13, 0},
    {"ustackframes", OK_INT, 14, 0}, {"aggrate", OK_RATE, 15, 0}, {"switchrate", OK_RATE, 16, 0},
    {"statusrate", OK_RATE, 17, 0}, {"destructive", OK_INT, 18, 0}, {"stackindent", OK_INT, 19, 0},
    {"rawbytes", OK_INT, 20, 0}, {"jstackframes", OK_NOTSUP, 21, 0}, {"jstackstrsize", OK_NOTSUP, 22, 0},
    {"aggsortkey", OK_INT, 23, 0}, {"aggsortrev", OK_INT, 24, 0}, {"aggsortpos", OK_INT, 25, 0},
    {"aggsortkeypos", OK_INT, 26, 0}, {"agghist", OK_INT, 27, 0}, {"aggpack", OK_INT, 28, 0},
    {"aggzoom", OK_INT, 29, 0}, {"temporal", OK_INT, 30, 0}, {"stacksymbols", OK_INT, 31, 0},
    {"buflimit", OK_INT, 32, 0},
    /* DTRACE_C_* ligados por opção: só sem valor */
    {"argref", OK_CFLAG, -1, 0x0200}, {"cpp", OK_CFLAG, -1, 0x0010}, {"defaultargs", OK_CFLAG, -1, 0x0800},
    {"errtags", OK_CFLAG, -1, 0x0100}, {"knodefs", OK_CFLAG, -1, 0x0020}, {"kdefs", OK_CFLAG, -1, 0x0020},
    {"nolibs", OK_CFLAG, -1, 0x1000}, {"pspec", OK_CFLAG, -1, 0x0080}, {"unodefs", OK_CFLAG, -1, 0x0040},
    {"udefs", OK_CFLAG, -1, 0x0040}, {"verbose", OK_CFLAG, -1, 0x0001}, {"zdefs", OK_CFLAG, -1, 0x0004},
    {"aggpercpu", OK_DFLAG, -1, 0x01}, {"cpphdrs", OK_DFLAG, -1, 0x02}, {"strip", OK_DFLAG, -1, 0x04},
    {"droptags", OK_ANY, -1, 0x08},
    /* texto */
    {"libdir", OK_STR, 0, 0}, {"cpppath", OK_STR, 1, 0}, {"incdir", OK_STR, 2, 0}, {"ctypes", OK_STR, 3, 0},
    {"dtypes", OK_STR, 4, 0}, {"syslibdir", OK_STR, 5, 0}, {"undef", OK_STR, 6, 0}, {"define", OK_STR, 7, 0},
    {"pgmax", OK_STR, 8, 0},
    {"version", OK_VERSION, -1, 0}, {"iregs", OK_POSINT, 0, 0}, {"tregs", OK_POSINT, 1, 0}, {"tree", OK_POSINT, 2, 0},
};
static const dt_optdef_t *dt_optfind(const char *name) {
    for (size_t i = 0; i < sizeof dt_opts / sizeof *dt_opts; i++) if (!strcmp(dt_opts[i].name, name)) return &dt_opts[i];
    return 0;
}

/* inteiro sem sinal, na base que o prefixo indicar (0x, 0), consumido até o fim */
static int dt_parse_u(const char *s, u64 *v, const char **rest) {
    if (!s || !*s || *s == '-' || *s == '+' || isspace((unsigned char)*s)) return -1;
    char *e;
    *v = strtoull(s, &e, 0);
    if (e == s) return -1;
    *rest = e;
    return 0;
}
static int dt_parse_opt(const dt_optdef_t *d, const char *arg, dtrace_optval_t *out) {
    u64 v;
    const char *r;
    switch (d->kind) {
    case OK_INT:
        if (!arg) { *out = 0; return 0; }
        if (dt_parse_u(arg, &v, &r) || *r) return -1;
        *out = (dtrace_optval_t)v;
        return 0;
    case OK_SIZE: {
        if (!arg) { *out = 0; return 0; }
        if (dt_parse_u(arg, &v, &r)) return -1;
        u64 m = 1;
        if (*r) {
            switch (*r) {
            case 'k': case 'K': m = 1ull << 10; break;
            case 'm': case 'M': m = 1ull << 20; break;
            case 'g': case 'G': m = 1ull << 30; break;
            case 't': case 'T': m = 1ull << 40; break;
            default: return -1;
            }
            if (r[1]) return -1;
        }
        *out = (dtrace_optval_t)(v * m);
        return 0;
    }
    case OK_RATE: {
        if (!arg) { *out = 0; return 0; }
        if (dt_parse_u(arg, &v, &r)) return -1;
        static const struct { const char *suf; u64 mul; int hz; } su[] = {
            {"", 1, 0}, {"ns", 1, 0}, {"nsec", 1, 0}, {"us", 1000, 0}, {"usec", 1000, 0}, {"ms", 1000000, 0},
            {"msec", 1000000, 0}, {"s", 1000000000ull, 0}, {"sec", 1000000000ull, 0}, {"m", 60000000000ull, 0},
            {"min", 60000000000ull, 0}, {"h", 3600000000000ull, 0}, {"hour", 3600000000000ull, 0},
            {"d", 86400000000000ull, 0}, {"day", 86400000000000ull, 0}, {"hz", 0, 1},
        };
        for (size_t i = 0; i < sizeof su / sizeof *su; i++) {
            if (strcmp(r, su[i].suf)) continue;
            if (su[i].hz) { if (!v) return -1; *out = (dtrace_optval_t)(1000000000ull / v); }
            else *out = (dtrace_optval_t)(v * su[i].mul);
            return 0;
        }
        return -1;
    }
    case OK_POLICY:
        if (!arg) return -1;
        if (!strcmp(arg, "ring")) { *out = 0; return 0; }
        if (!strcmp(arg, "fill")) { *out = 1; return 0; }
        if (!strcmp(arg, "switch")) { *out = 2; return 0; }
        return -1;
    case OK_RESIZE:
        if (!arg) return -1;
        if (!strcmp(arg, "auto")) { *out = 0; return 0; }
        if (!strcmp(arg, "manual")) { *out = 1; return 0; }
        return -1;
    }
    return -1;
}

/* as versões da linguagem D que o compilador do macOS reconhece */
static const char *const dt_versions[] = {
    "1.0", "1.1", "1.2", "1.2.1", "1.2.2", "1.3", "1.4", "1.4.1", "1.5", "1.6", "1.6.1", "1.6.2", "1.7", "1.8",
    "1.9", "1.10", "1.11", "1.12", "1.12.1", "1.13", "1.14", "1.15", "1.16", "1.17",
};
static int dt_version_num(const char *s, u32 *out) {
    char buf[16];
    if (!strcmp(s, "1")) s = "1.0";
    for (size_t i = 0; i < sizeof dt_versions / sizeof *dt_versions; i++) {
        if (strcmp(s, dt_versions[i])) continue;
        snprintf(buf, sizeof buf, "%s", s);
        char *e;
        unsigned ma = (unsigned)strtoul(buf, &e, 10), mi = 0, mc = 0;
        if (*e == '.') mi = (unsigned)strtoul(e + 1, &e, 10);
        if (*e == '.') mc = (unsigned)strtoul(e + 1, &e, 10);
        *out = (ma << 24) | (mi << 12) | mc;
        return 0;
    }
    return -1;
}

int dtrace_setopt(dtrace_hdl_t *h, const char *opt, const char *arg) {
    if (!h || !opt) return dt_set_errno(h, E_INVAL);
    const dt_optdef_t *d = dt_optfind(opt);
    if (!d) return dt_set_errno(h, EDT_BADOPTNAME);
    dtrace_optval_t v;
    switch (d->kind) {
    case OK_NOTSUP:
        return dt_set_errno(h, EDT_OPTUNSUPPORTED);
    case OK_CFLAG:
        if (arg) return dt_set_errno(h, EDT_BADOPTNAME);
        h->cflags |= d->bits;
        return 0;
    case OK_DFLAG:
        if (arg) return dt_set_errno(h, EDT_BADOPTNAME);
        h->dflags |= d->bits;
        return 0;
    case OK_ANY:
        h->dflags |= d->bits;
        return 0;
    case OK_STR: {
        if (!arg) return dt_set_errno(h, EDT_BADOPTNAME);
        char *c = strdup(arg);
        if (!c) return dt_set_errno(h, EDT_NOMEM);
        free(h->sopt[d->idx]);
        h->sopt[d->idx] = c;
        return 0;
    }
    case OK_VERSION: {
        u32 n;
        if (!arg || dt_version_num(arg, &n)) return dt_set_errno(h, EDT_BADOPTNAME);
        h->dversion = n;
        return 0;
    }
    case OK_POSINT: {
        if (!arg) return dt_set_errno(h, EDT_BADOPTNAME);
        long n = strtol(arg, 0, 0);
        if (n <= 0) return dt_set_errno(h, EDT_BADOPTNAME);
        if (d->idx == 0) h->iregs = (int)n; else if (d->idx == 1) h->tregs = (int)n; else h->tree = (int)n;
        return 0;
    }
    }
    if (dt_parse_opt(d, arg, &v)) return dt_set_errno(h, EDT_BADOPTVAL);
    /* com o rastreamento ativo, só as opções lidas pela própria biblioteca podem mudar */
    if (h->active && (d->kind == OK_SIZE || d->kind == OK_POLICY || d->kind == OK_RESIZE || d->idx == 5 || d->idx == 8))
        return dt_set_errno(h, EDT_ACTIVE);
    h->opt[d->idx] = v;
    return 0;
}
int dtrace_getopt(dtrace_hdl_t *h, const char *opt, dtrace_optval_t *val) {
    if (!h || !opt || !val) return dt_set_errno(h, E_INVAL);
    const dt_optdef_t *d = dt_optfind(opt);
    if (!d || d->kind >= OK_CFLAG) return dt_set_errno(h, EDT_BADOPTNAME);
    *val = h->opt[d->idx];
    return 0;
}

/* ============================================================================ handlers */
int dtrace_handle_err(dtrace_hdl_t *h, dtrace_handle_err_f *f, void *a) {
    if (h->active) return dt_set_errno(h, EDT_ACTIVE);
    h->h_err = f; h->h_err_arg = a; return 0;
}
int dtrace_handle_drop(dtrace_hdl_t *h, dtrace_handle_drop_f *f, void *a) {
    if (h->active) return dt_set_errno(h, EDT_ACTIVE);
    h->h_drop = f; h->h_drop_arg = a; return 0;
}
int dtrace_handle_proc(dtrace_hdl_t *h, dtrace_handle_proc_f *f, void *a) {
    h->h_proc = f; h->h_proc_arg = a; return 0;
}
int dtrace_handle_buffered(dtrace_hdl_t *h, dtrace_handle_buffered_f *f, void *a) {
    if (!f) return dt_set_errno(h, E_INVAL);
    h->h_buf = f; h->h_buf_arg = a; return 0;
}
int dtrace_handle_setopt(dtrace_hdl_t *h, dtrace_handle_setopt_f *f, void *a) {
    if (!f) return dt_set_errno(h, E_INVAL);
    h->h_setopt = f; h->h_setopt_arg = a; return 0;
}

/* ============================================================================ o que precisa do kernel */
int dtrace_ctlfd(dtrace_hdl_t *h) { return h->fd; }

int dtrace_go(dtrace_hdl_t *h) {
    if (h->active) return dt_set_errno(h, E_INVAL);
    int cpu = 0;
    if (dt_ioctl(h, DTRACEIOC_GO, &cpu) == -1) return dt_set_errno(h, DT_ERRNO);
    h->active = 1;
    h->last_switch = h->last_agg = h->last_status = dt_now();
    return 0;
}
int dtrace_stop(dtrace_hdl_t *h) {
    if (h->stopped) return 0;
    int cpu = 0;
    if (dt_ioctl(h, DTRACEIOC_STOP, &cpu) == -1) return dt_set_errno(h, DT_ERRNO);
    h->stopped = 1;
    return 0;
}
int dtrace_status(dtrace_hdl_t *h) {
    if (!h->active) return DTRACE_STATUS_NONE;
    if (h->stopped) return DTRACE_STATUS_STOPPED;
    dtrace_status_t st;
    memset(&st, 0, sizeof st);
    if (dt_ioctl(h, DTRACEIOC_STATUS, &st) == -1) return dt_set_errno(h, DT_ERRNO);
    h->last_status = dt_now();
    if (st.dtst_exiting) { dtrace_stop(h); return DTRACE_STATUS_EXITED; }
    if (st.dtst_filled) { dtrace_stop(h); return DTRACE_STATUS_FILLED; }
    return DTRACE_STATUS_OKAY;
}
int dtrace_signal(dtrace_hdl_t *h) {
    if (dt_ioctl(h, DTRACEIOC_SIGNAL, 0) == -1) return dt_set_errno(h, DT_ERRNO);
    return 0;
}
/* dorme até o próximo prazo (switchrate, aggrate, statusrate; 1 s quando não definidos) */
static i64 dt_rate(dtrace_hdl_t *h, int idx) {
    i64 v = h->opt[idx];
    return v == DTRACEOPT_UNSET || v <= 0 ? 1000000000LL : v;
}
void dtrace_sleep(dtrace_hdl_t *h) {
    i64 now = dt_now();
    if (!h->last_switch) h->last_switch = h->last_agg = h->last_status = now;
    i64 dl = h->last_switch + dt_rate(h, 16);
    i64 a = h->last_agg + dt_rate(h, 15), s = h->last_status + dt_rate(h, 17);
    if (a < dl) dl = a;
    if (s < dl) dl = s;
    if (dl <= now) return;
    u64 arg = (u64)dl;
    if (dt_ioctl(h, DTRACEIOC_SLEEP, &arg) == 0) return;
    dt_ts_t t = { (long)((dl - now) / 1000000000LL), (long)((dl - now) % 1000000000LL) };
    nanosleep(&t, 0);
}
int dtrace_aggregate_snap(dtrace_hdl_t *h) {
    if (!h->active) return dt_set_errno(h, E_INVAL);
    i64 now = dt_now();
    if (now - h->last_agg < dt_rate(h, 15)) return 0;
    if (dt_ioctl(h, DTRACEIOC_AGGSNAP, 0) == -1) return dt_set_errno(h, DT_ERRNO);
    h->last_agg = now;
    return 0;
}
int dtrace_consume(dtrace_hdl_t *h, void *fp, dtrace_consume_probe_f *pf, dtrace_consume_rec_f *rf, void *arg) {
    (void)fp; (void)pf; (void)rf; (void)arg;
    if (!h->active) return dt_set_errno(h, E_INVAL);
    i64 now = dt_now();
    if (now - h->last_switch < dt_rate(h, 16)) return 0;
    if (dt_ioctl(h, DTRACEIOC_BUFSNAP, 0) == -1) return dt_set_errno(h, DT_ERRNO);
    h->last_switch = now;
    return 0;
}
int dtrace_work(dtrace_hdl_t *h, void *fp, dtrace_consume_probe_f *pf, dtrace_consume_rec_f *rf, void *arg) {
    int st = dtrace_status(h);
    if (st == -1) return DTRACE_WORKSTATUS_ERROR;
    if (st == DTRACE_STATUS_NONE) return DTRACE_WORKSTATUS_OKAY;      /* ainda não começou: nada a consumir */
    int done = st != DTRACE_STATUS_OKAY;
    if (!h->stopped && dtrace_aggregate_snap(h) == -1) return DTRACE_WORKSTATUS_ERROR;
    if (!h->stopped && dtrace_consume(h, fp, pf, rf, arg) == -1) return DTRACE_WORKSTATUS_ERROR;
    return done ? DTRACE_WORKSTATUS_DONE : DTRACE_WORKSTATUS_OKAY;
}

typedef struct { dtrace_probedesc_t pd; } dt_match_t;
int dtrace_probe_iter(dtrace_hdl_t *h, const dtrace_probedesc_t *pdp, dtrace_probe_f *f, void *arg) {
    dtrace_probedesc_t d;
    memset(&d, 0, sizeof d);
    if (pdp) d = *pdp;
    int matched = 0;
    for (;;) {
        d.dtpd_id++;
        if (dt_ioctl(h, pdp ? DTRACEIOC_PROBEMATCH : DTRACEIOC_PROBES, &d) == -1) {
            if (DT_ERRNO == 3 /* ESRCH */) break;                 /* não há mais probes */
            return dt_set_errno(h, DT_ERRNO);
        }
        matched++;
        int r = f ? f(h, &d, arg) : 0;
        if (r != 0) return r;
    }
    return matched ? 0 : dt_set_errno(h, EDT_NOPROBE);
}
int dtrace_probe_info(dtrace_hdl_t *h, const dtrace_probedesc_t *pdp, dtrace_probeinfo_t *pip) {
    dtrace_probedesc_t d = *pdp;
    if (dt_ioctl(h, DTRACEIOC_PROBEMATCH, &d) == -1)
        return dt_set_errno(h, DT_ERRNO == 3 ? EDT_NOPROBE : DT_ERRNO);
    memset(pip, 0, sizeof *pip);
    pip->dtp_attr.dtat_name = pip->dtp_attr.dtat_data = 1;     /* Private/Private/Unknown: o mínimo sem provedor */
    pip->dtp_arga = pip->dtp_attr;
    return 0;
}
int dtrace_id2desc(dtrace_hdl_t *h, dtrace_id_t id, dtrace_probedesc_t *pdp) {
    memset(pdp, 0, sizeof *pdp);
    pdp->dtpd_id = id;
    if (dt_ioctl(h, DTRACEIOC_PROBES, pdp) == -1 || pdp->dtpd_id != id)
        return dt_set_errno(h, DT_ERRNO == 3 || DT_ERRNO == E_BADF ? EDT_BADID : DT_ERRNO);
    return 0;
}
/* provedores do kernel por módulo: sem kernel com DTrace, nenhum */
int dtrace_provider_modules(dtrace_hdl_t *h, const char **mods, int nmods) {
    (void)h;
    for (int i = 0; i < nmods && mods; i++) mods[i] = 0;
    return 0;
}

/* processos: o mOS não tem controle de processos (Pcreate/Pgrab) para o DTrace */
struct ps_prochandle { int pid; };
void *dtrace_proc_create(dtrace_hdl_t *h, const char *file, char *const *argv) {
    (void)argv;
    snprintf(h->errmsg, sizeof h->errmsg, "failed to execute %s: process control is not available", file ? file : "");
    dt_set_errno(h, EDT_COMPILER);
    return 0;
}
void *dtrace_proc_grab(dtrace_hdl_t *h, int pid, int flags) {
    (void)flags;
    snprintf(h->errmsg, sizeof h->errmsg, "failed to grab pid %d: process control is not available", pid);
    dt_set_errno(h, EDT_COMPILER);
    return 0;
}
void *dtrace_proc_waitfor(dtrace_hdl_t *h, const char *name) {
    char buf[1024];
    snprintf(buf, sizeof buf, "%s", name ? name : "");
    if (dt_ioctl(h, DTRACEIOC_PROCWAITFOR, buf) == -1) { dt_set_errno(h, DT_ERRNO); return 0; }
    snprintf(h->errmsg, sizeof h->errmsg, "failed to grab process %s: process control is not available", buf);
    dt_set_errno(h, EDT_COMPILER);
    return 0;
}
void dtrace_proc_release(dtrace_hdl_t *h, struct ps_prochandle *P) { (void)h; free(P); }
int kill(int pid, int sig);
void dtrace_proc_continue(dtrace_hdl_t *h, struct ps_prochandle *P) { (void)h; if (P && P->pid > 0) kill(P->pid, 19 /* SIGCONT */); }
int dtrace_proc_state(dtrace_hdl_t *h, struct ps_prochandle *P) {
    (void)P;
    return dt_set_errno(h, E_INVAL);
}
const void *dtrace_proc_status(dtrace_hdl_t *h, struct ps_prochandle *P) {
    (void)P;
    dt_set_errno(h, E_INVAL);
    return 0;
}
int dtrace_proc_lookup_by_addr(dtrace_hdl_t *h, struct ps_prochandle *P, u64 addr, char *buf, size_t n,
                               dt_gelf_sym_t *sym, void *si) {
    (void)P; (void)addr; (void)sym; (void)si;
    if (buf && n) buf[0] = 0;
    return dt_set_errno(h, EDT_NOSYMADDR);
}

/* ============================================================================ statements e programas */
static const dtrace_attribute_t dt_maxattr = { 7, 7, 5 };
static const dtrace_attribute_t dt_defattr = { 6, 6, 5 };
static dtrace_attribute_t dt_attr_min(dtrace_attribute_t a, dtrace_attribute_t b) {
    dtrace_attribute_t r;
    r.dtat_name = a.dtat_name < b.dtat_name ? a.dtat_name : b.dtat_name;
    r.dtat_data = a.dtat_data < b.dtat_data ? a.dtat_data : b.dtat_data;
    r.dtat_class = a.dtat_class < b.dtat_class ? a.dtat_class : b.dtat_class;
    return r;
}

dtrace_stmtdesc_t *dtrace_stmt_create(dtrace_hdl_t *h, dtrace_ecbdesc_t *edp) {
    dtrace_stmtdesc_t *sdp = dt_zalloc(h, sizeof *sdp);
    if (!sdp) return 0;
    if (edp) edp->dted_refcnt++;
    sdp->dtsd_ecbdesc = edp;
    sdp->dtsd_descattr = dt_maxattr;
    sdp->dtsd_stmtattr = dt_maxattr;
    return sdp;
}
dtrace_actdesc_t *dtrace_stmt_action(dtrace_hdl_t *h, dtrace_stmtdesc_t *sdp) {
    dtrace_actdesc_t *a = dt_zalloc(h, sizeof *a);
    if (!a) return 0;
    dtrace_ecbdesc_t *edp = sdp->dtsd_ecbdesc;
    if (sdp->dtsd_action_last) {
        sdp->dtsd_action_last->dtad_next = a;
    } else {
        sdp->dtsd_action = a;
        if (edp) {
            dtrace_actdesc_t *t = edp->dted_action;
            while (t && t->dtad_next) t = t->dtad_next;
            if (t) t->dtad_next = a; else edp->dted_action = a;
        }
    }
    sdp->dtsd_action_last = a;
    a->dtad_refcnt = 1;
    a->dtad_uarg = (u64)(uintptr_t)sdp;
    return a;
}
int dtrace_stmt_add(dtrace_hdl_t *h, dtrace_prog_t *p, dtrace_stmtdesc_t *sdp) {
    dt_stmt_node_t *n = dt_zalloc(h, sizeof *n);
    if (!n) return -1;
    n->sdp = sdp;
    if (p->last) p->last->next = n; else p->stmts = n;
    p->last = n;
    p->nstmts++;
    return 0;
}
int dtrace_stmt_iter(dtrace_hdl_t *h, dtrace_prog_t *p, dtrace_stmt_f *f, void *arg) {
    for (dt_stmt_node_t *n = p->stmts, *nx; n; n = nx) {
        nx = n->next;                                    /* a função pode destruir o statement */
        int r = f(h, p, n->sdp, arg);
        if (r != 0) return r;
    }
    return 0;
}
/* tira do ecbdesc as ações deste statement e solta o que ficou sem referência */
static void dt_stmt_free(dtrace_stmtdesc_t *sdp) {
    if (!sdp) return;
    dtrace_ecbdesc_t *edp = sdp->dtsd_ecbdesc;
    dtrace_actdesc_t *first = sdp->dtsd_action, *last = sdp->dtsd_action_last;
    if (first) {
        if (edp) {
            dtrace_actdesc_t **pp = &edp->dted_action;
            while (*pp && *pp != first) pp = &(*pp)->dtad_next;
            if (*pp == first) *pp = last->dtad_next;
        }
        dtrace_actdesc_t *a = first, *stop = last->dtad_next;
        while (a && a != stop) {
            dtrace_actdesc_t *nx = a->dtad_next;
            if (--a->dtad_refcnt <= 0) free(a);
            a = nx;
        }
    }
    if (edp && --edp->dted_refcnt <= 0) free(edp);
    free(sdp);
}
void dtrace_stmt_destroy(dtrace_hdl_t *h, dtrace_stmtdesc_t *sdp) {
    /* também sai de qualquer programa que o tenha */
    for (dtrace_prog_t *p = h->progs; p; p = p->next) {
        dt_stmt_node_t **pp = &p->stmts, *prev = 0;
        while (*pp) {
            if ((*pp)->sdp == sdp) {
                dt_stmt_node_t *n = *pp;
                *pp = n->next;
                if (p->last == n) p->last = prev;
                p->nstmts--;
                free(n);
                break;
            }
            prev = *pp;
            pp = &(*pp)->next;
        }
    }
    dt_stmt_free(sdp);
}

static dtrace_prog_t *dt_prog_new(dtrace_hdl_t *h) {
    dtrace_prog_t *p = dt_zalloc(h, sizeof *p);
    if (!p) return 0;
    p->next = h->progs;
    h->progs = p;
    return p;
}

/* a parte do compilador D que existe aqui: comentários, espaço e as diretivas "#pragma D option" */
static int dt_pragma(dtrace_hdl_t *h, const char *line, size_t n) {
    char buf[512];
    if (n >= sizeof buf) n = sizeof buf - 1;
    memcpy(buf, line, n); buf[n] = 0;
    char *p = buf + 1;                                   /* depois do '#' */
    while (*p == ' ' || *p == '\t') p++;
    if (strncmp(p, "pragma", 6)) goto bad;
    p += 6;
    while (*p == ' ' || *p == '\t') p++;
    if (*p != 'D' || (p[1] != ' ' && p[1] != '\t')) return 0;     /* pragmas de outros compiladores: ignorados */
    p += 1;
    while (*p == ' ' || *p == '\t') p++;
    char *kw = p;
    while (*p && *p != ' ' && *p != '\t') p++;
    if (*p) *p++ = 0;
    while (*p == ' ' || *p == '\t') p++;
    char *e = p + strlen(p);
    while (e > p && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) *--e = 0;
    if (!strcmp(kw, "option")) {
        if (!*p) { snprintf(h->errmsg, sizeof h->errmsg, "#pragma D option requires an option argument"); return dt_set_errno(h, EDT_COMPILER); }
        char *eq = strchr(p, '=');
        if (eq) *eq++ = 0;
        if (dtrace_setopt(h, p, eq) != 0) {
            int e2 = h->err;
            snprintf(h->errmsg, sizeof h->errmsg, "failed to set option '%s' to '%s': %s", p, eq ? eq : "", dtrace_errmsg(0, e2));
            return dt_set_errno(h, EDT_COMPILER);
        }
        return 0;
    }
    if (!strcmp(kw, "depends_on") || !strcmp(kw, "attributes") || !strcmp(kw, "binding") || !strcmp(kw, "error") ||
        !strcmp(kw, "ident") || !strcmp(kw, "line") || !strcmp(kw, "pragma"))
        return 1;                                        /* aceitas pelo compilador, mas pedem a linguagem inteira */
bad:
    snprintf(h->errmsg, sizeof h->errmsg, "invalid control directive: %s", buf);
    return dt_set_errno(h, EDT_COMPILER);
}
static dtrace_prog_t *dt_compile(dtrace_hdl_t *h, const char *s, unsigned cflags) {
    if (cflags & ~DTRACE_C_MASK) { dt_set_errno(h, E_INVAL); return 0; }
    h->errmsg[0] = 0;
    const char *p = s;
    int bol = 1, needs_d = 0;
    while (*p) {
        if (p[0] == '/' && p[1] == '*') {
            const char *e = strstr(p + 2, "*/");
            if (!e) { snprintf(h->errmsg, sizeof h->errmsg, "end-of-file encountered before matching */"); dt_set_errno(h, EDT_COMPILER); return 0; }
            p = e + 2;
            continue;
        }
        if (p[0] == '/' && p[1] == '/') { while (*p && *p != '\n') p++; continue; }
        if (*p == '\n') { bol = 1; p++; continue; }
        if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\f' || *p == '\v') { p++; continue; }
        if (*p == '#' && bol) {
            const char *e = strchr(p, '\n');
            size_t n = e ? (size_t)(e - p) : strlen(p);
            int r = dt_pragma(h, p, n);
            if (r < 0) return 0;
            if (r > 0) needs_d = 1;
            p += n;
            continue;
        }
        needs_d = 1;
        break;
    }
    if (needs_d && !(cflags & DTRACE_C_CTL)) {
        snprintf(h->errmsg, sizeof h->errmsg, "D program cannot be compiled: the D compiler is not available");
        dt_set_errno(h, EDT_COMPILER);
        return 0;
    }
    if (!(cflags & (DTRACE_C_EMPTY | DTRACE_C_CTL))) {
        snprintf(h->errmsg, sizeof h->errmsg, "empty D program translation unit");
        dt_set_errno(h, EDT_COMPILER);
        return 0;
    }
    return dt_prog_new(h);
}
dtrace_prog_t *dtrace_program_strcompile(dtrace_hdl_t *h, const char *s, dtrace_probespec_t spec, unsigned cflags,
                                         int argc, char *const argv[]) {
    (void)spec; (void)argc; (void)argv;
    if (!s) { dt_set_errno(h, E_INVAL); return 0; }
    return dt_compile(h, s, cflags);
}
static char *dt_read_all(dtrace_hdl_t *h, void *fp) {
    size_t cap = 4096, n = 0;
    char *b = malloc(cap);
    if (!b) { dt_set_errno(h, EDT_NOMEM); return 0; }
    for (;;) {
        if (n + 1024 >= cap) {
            char *nb = realloc(b, cap * 2);
            if (!nb) { free(b); dt_set_errno(h, EDT_NOMEM); return 0; }
            b = nb; cap *= 2;
        }
        size_t r = fread(b + n, 1, cap - n - 1, fp);
        if (r == 0) break;
        n += r;
    }
    b[n] = 0;
    return b;
}
dtrace_prog_t *dtrace_program_fcompile(dtrace_hdl_t *h, void *fp, unsigned cflags, int argc, char *const argv[]) {
    (void)argc; (void)argv;
    if (!fp) { dt_set_errno(h, E_INVAL); return 0; }
    char *s = dt_read_all(h, fp);
    if (!s) return 0;
    dtrace_prog_t *p = dt_compile(h, s, cflags);
    free(s);
    return p;
}

void dtrace_program_info(dtrace_hdl_t *h, dtrace_prog_t *p, dtrace_proginfo_t *pip) {
    (void)h;
    if (!pip) return;
    memset(pip, 0, sizeof *pip);
    pip->dpi_descattr = dt_defattr;
    pip->dpi_stmtattr = dt_defattr;
    if (!p) return;
    for (dt_stmt_node_t *n = p->stmts; n; n = n->next) {
        dtrace_stmtdesc_t *sdp = n->sdp;
        pip->dpi_descattr = dt_attr_min(pip->dpi_descattr, sdp->dtsd_descattr);
        pip->dpi_stmtattr = dt_attr_min(pip->dpi_stmtattr, sdp->dtsd_stmtattr);
        int recgen = 0;
        dtrace_actdesc_t *stop = sdp->dtsd_action_last ? sdp->dtsd_action_last->dtad_next : 0;
        for (dtrace_actdesc_t *a = sdp->dtsd_action; a && a != stop; a = a->dtad_next) {
            if (DTRACEACT_CLASS(a->dtad_kind) == DTRACEACT_AGGREGATION) pip->dpi_aggregates++;
            else if (a->dtad_kind == DTRACEACT_SPECULATE) pip->dpi_speculations++;
            if (a->dtad_kind != 0) recgen = 1;
        }
        if (recgen) pip->dpi_recgens++;
    }
}

/* ============================================================================ DOF */
typedef struct {
    u8 dofh_ident[16]; u32 dofh_flags, dofh_hdrsize, dofh_secsize, dofh_secnum;
    u64 dofh_secoff, dofh_loadsz, dofh_filesz, dofh_pad;
} dof_hdr_t;
typedef struct { u32 dofs_type, dofs_align, dofs_flags, dofs_entsize; u64 dofs_offset, dofs_size; } dof_sec_t;
typedef struct { u32 dofo_option, dofo_strtab; u64 dofo_value; } dof_optdesc_t;
typedef struct { u32 dofe_probes, dofe_pred, dofe_actions, dofe_pad; u64 dofe_uarg; } dof_ecbdesc_t;
typedef struct { u32 dofp_strtab, dofp_provider, dofp_mod, dofp_func, dofp_name, dofp_id; } dof_probedesc_t;
typedef struct { u32 dofa_difo, dofa_strtab, dofa_kind, dofa_ntuple; u64 dofa_arg, dofa_uarg; } dof_actdesc_t;
#define DOF_SECIDX_NONE 0xffffffffu
#define DOF_SECT_COMMENTS 1
#define DOF_SECT_ECBDESC 3
#define DOF_SECT_PROBEDESC 4
#define DOF_SECT_ACTDESC 5
#define DOF_SECT_STRTAB 8
#define DOF_SECT_OPTDESC 14
#define DOF_SECT_UTSNAME 20
#define DOF_SECF_LOAD 1

#define DT_MAXSECS 256
typedef struct {
    struct { u32 type, align, flags, entsize; const void *data; size_t size; } s[DT_MAXSECS];
    int n;
    char *strtab; size_t strlen_, strcap;
} dt_dofb_t;
static int dt_dofb_add(dt_dofb_t *b, u32 type, u32 align, u32 flags, u32 entsize, const void *data, size_t size) {
    if (b->n >= DT_MAXSECS) return -1;
    b->s[b->n].type = type; b->s[b->n].align = align; b->s[b->n].flags = flags; b->s[b->n].entsize = entsize;
    b->s[b->n].data = data; b->s[b->n].size = size;
    return b->n++;
}
static u32 dt_dofb_str(dt_dofb_t *b, const char *s) {
    size_t n = strlen(s) + 1;
    if (!b->strtab) { b->strcap = 256; b->strtab = calloc(1, b->strcap); b->strlen_ = 1; if (!b->strtab) return 0; }
    if (n == 1) return 0;                                /* o índice 0 é a string vazia */
    for (size_t i = 1; i + n <= b->strlen_; i++) if (!memcmp(b->strtab + i, s, n)) return (u32)i;
    if (b->strlen_ + n > b->strcap) {
        size_t nc = (b->strlen_ + n) * 2;
        char *t = realloc(b->strtab, nc);
        if (!t) return 0;
        b->strtab = t; b->strcap = nc;
    }
    memcpy(b->strtab + b->strlen_, s, n);
    u32 r = (u32)b->strlen_;
    b->strlen_ += n;
    return r;
}
/* monta o arquivo: cabeçalho, tabela de seções, as seções carregáveis e depois (alinhado a 8) as demais */
static void *dt_dofb_emit(dt_dofb_t *b) {
    size_t off = sizeof(dof_hdr_t) + (size_t)b->n * sizeof(dof_sec_t);
    size_t offs[DT_MAXSECS];
    size_t loadsz = off;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) { loadsz = off; off = (off + 7) & ~(size_t)7; }
        for (int i = 0; i < b->n; i++) {
            int load = (b->s[i].flags & DOF_SECF_LOAD) != 0;
            if (load != (pass == 0)) continue;
            size_t al = b->s[i].align ? b->s[i].align : 1;
            off = (off + al - 1) & ~(al - 1);
            offs[i] = off;
            off += b->s[i].size;
        }
    }
    size_t filesz = off;
    u8 *out = calloc(1, filesz);
    if (!out) return 0;
    dof_hdr_t *hd = (dof_hdr_t *)out;
    hd->dofh_ident[0] = 0x7f; hd->dofh_ident[1] = 'D'; hd->dofh_ident[2] = 'O'; hd->dofh_ident[3] = 'F';
    hd->dofh_ident[4] = 2;                               /* DOF_MODEL_LP64 */
    hd->dofh_ident[5] = 1;                               /* DOF_ENCODE_LSB */
    hd->dofh_ident[6] = 3;                               /* DOF_VERSION_3 */
    hd->dofh_ident[7] = 2;                               /* DIF_VERSION_2 */
    hd->dofh_ident[8] = 8;                               /* DIF_DIR_NREGS */
    hd->dofh_ident[9] = 8;                               /* DIF_DTR_NREGS */
    hd->dofh_hdrsize = sizeof(dof_hdr_t);
    hd->dofh_secsize = sizeof(dof_sec_t);
    hd->dofh_secnum = (u32)b->n;
    hd->dofh_secoff = sizeof(dof_hdr_t);
    hd->dofh_loadsz = loadsz;
    hd->dofh_filesz = filesz;
    dof_sec_t *sec = (dof_sec_t *)(out + sizeof(dof_hdr_t));
    for (int i = 0; i < b->n; i++) {
        sec[i].dofs_type = b->s[i].type; sec[i].dofs_align = b->s[i].align; sec[i].dofs_flags = b->s[i].flags;
        sec[i].dofs_entsize = b->s[i].entsize; sec[i].dofs_offset = offs[i]; sec[i].dofs_size = b->s[i].size;
        if (b->s[i].size) memcpy(out + offs[i], b->s[i].data, b->s[i].size);
    }
    return out;
}
static void *dt_dof_keep(dtrace_hdl_t *h, void *p) {
    if (!p) { dt_set_errno(h, EDT_NOMEM); return 0; }
    dt_dofbuf_t *d = calloc(1, sizeof *d);
    if (!d) { free(p); dt_set_errno(h, EDT_NOMEM); return 0; }
    d->p = p; d->next = h->dofs; h->dofs = d;
    return p;
}

void *dtrace_dof_create(dtrace_hdl_t *h, dtrace_prog_t *pgp, unsigned flags) {
    if (flags & ~DTRACE_D_MASK) { dt_set_errno(h, E_INVAL); return 0; }
    dt_dofb_t *b = calloc(1, sizeof *b);
    if (!b) { dt_set_errno(h, EDT_NOMEM); return 0; }
    dt_dofb_str(b, "");
    int nst = pgp ? pgp->nstmts : 0;
    dof_probedesc_t *pds = calloc((size_t)nst + 1, sizeof *pds);
    dof_ecbdesc_t *ecbs = calloc((size_t)nst + 1, sizeof *ecbs);
    dof_actdesc_t **acts = calloc((size_t)nst + 1, sizeof *acts);
    void *res = 0;
    if (!pds || !ecbs || !acts) { dt_set_errno(h, EDT_NOMEM); goto out; }
    /* a seção 0 é a tabela de strings: as descrições apontam para ela */
    int strsec = dt_dofb_add(b, DOF_SECT_STRTAB, 1, DOF_SECF_LOAD, 0, 0, 0);
    int i = 0;
    for (dt_stmt_node_t *n = pgp ? pgp->stmts : 0; n; n = n->next, i++) {
        dtrace_ecbdesc_t *edp = n->sdp->dtsd_ecbdesc;
        if (!edp) continue;
        dof_probedesc_t *pd = &pds[i];
        pd->dofp_strtab = (u32)strsec;
        pd->dofp_provider = dt_dofb_str(b, edp->dted_probe.dtpd_provider);
        pd->dofp_mod = dt_dofb_str(b, edp->dted_probe.dtpd_mod);
        pd->dofp_func = dt_dofb_str(b, edp->dted_probe.dtpd_func);
        pd->dofp_name = dt_dofb_str(b, edp->dted_probe.dtpd_name);
        pd->dofp_id = edp->dted_probe.dtpd_id;
        int psec = dt_dofb_add(b, DOF_SECT_PROBEDESC, 4, DOF_SECF_LOAD, 0, pd, sizeof *pd);
        int na = 0;
        dtrace_actdesc_t *stop = n->sdp->dtsd_action_last ? n->sdp->dtsd_action_last->dtad_next : 0;
        for (dtrace_actdesc_t *a = n->sdp->dtsd_action; a && a != stop; a = a->dtad_next) na++;
        int asec = (int)DOF_SECIDX_NONE;
        if (na) {
            acts[i] = calloc((size_t)na, sizeof(dof_actdesc_t));
            if (!acts[i]) { dt_set_errno(h, EDT_NOMEM); goto out; }
            int k = 0;
            for (dtrace_actdesc_t *a = n->sdp->dtsd_action; a && a != stop; a = a->dtad_next, k++) {
                acts[i][k].dofa_difo = DOF_SECIDX_NONE;          /* sem compilador não há DIFO */
                acts[i][k].dofa_strtab = DOF_SECIDX_NONE;
                acts[i][k].dofa_kind = a->dtad_kind;
                acts[i][k].dofa_ntuple = a->dtad_ntuple;
                acts[i][k].dofa_arg = a->dtad_arg;
                acts[i][k].dofa_uarg = a->dtad_uarg;
            }
            asec = dt_dofb_add(b, DOF_SECT_ACTDESC, 8, DOF_SECF_LOAD, sizeof(dof_actdesc_t), acts[i],
                               (size_t)na * sizeof(dof_actdesc_t));
        }
        ecbs[i].dofe_probes = (u32)psec;
        ecbs[i].dofe_pred = DOF_SECIDX_NONE;
        ecbs[i].dofe_actions = (u32)asec;
        ecbs[i].dofe_uarg = edp->dted_uarg;
        dt_dofb_add(b, DOF_SECT_ECBDESC, 8, DOF_SECF_LOAD, 0, &ecbs[i], sizeof ecbs[i]);
    }
    b->s[strsec].data = b->strtab;
    b->s[strsec].size = b->strlen_;
    if (!(flags & 0x01 /* DTRACE_D_STRIP */)) {
        dt_dofb_add(b, DOF_SECT_COMMENTS, 1, 0, 0, _dtrace_version, strlen(_dtrace_version) + 1);
        static dt_utsname_t un;
        uname(&un);
        dt_dofb_add(b, DOF_SECT_UTSNAME, 1, 0, 0, &un, sizeof un);
    }
    res = dt_dof_keep(h, dt_dofb_emit(b));
out:
    if (acts) for (int k = 0; k < nst; k++) free(acts[k]);
    free(acts); free(ecbs); free(pds); free(b->strtab); free(b);
    return res;
}
void dtrace_dof_destroy(dtrace_hdl_t *h, void *dof) {
    for (dt_dofbuf_t **pp = &h->dofs; *pp; pp = &(*pp)->next) {
        if ((*pp)->p != dof) continue;
        dt_dofbuf_t *d = *pp;
        *pp = d->next;
        free(d->p); free(d);
        return;
    }
    free(dof);
}
/* as opções do kernel que estão definidas, em DOF_SECT_OPTDESC */
void *dtrace_getopt_dof(dtrace_hdl_t *h) {
    dof_optdesc_t od[DTRACEOPT_MAX];
    int n = 0;
    for (int i = 0; i < 31; i++) {                     /* as opções que o kernel lê (DTRACEOPT_* < 31) */
        if (h->opt[i] == DTRACEOPT_UNSET) continue;
        od[n].dofo_option = (u32)i;
        od[n].dofo_strtab = DOF_SECIDX_NONE;
        od[n].dofo_value = (u64)h->opt[i];
        n++;
    }
    dt_dofb_t *b = calloc(1, sizeof *b);
    if (!b) { dt_set_errno(h, EDT_NOMEM); return 0; }
    if (n) dt_dofb_add(b, DOF_SECT_OPTDESC, 8, DOF_SECF_LOAD, sizeof(dof_optdesc_t), od, (size_t)n * sizeof *od);
    void *r = dt_dof_keep(h, dt_dofb_emit(b));
    free(b);
    return r;
}
/* o programa da probe ERROR sai do compilador; sem ele não há programa de erro */
void *dtrace_geterr_dof(dtrace_hdl_t *h) { dt_set_errno(h, EDT_BADERROR); return 0; }

int dtrace_program_exec(dtrace_hdl_t *h, dtrace_prog_t *pgp, dtrace_proginfo_t *pip) {
    dtrace_program_info(h, pgp, pip);
    if (h->active) return dt_set_errno(h, EDT_ACTIVE);
    void *dof = dtrace_dof_create(h, pgp, 0x01);
    if (!dof) return -1;
    int r = dt_ioctl(h, DTRACEIOC_ENABLE, dof);
    int e = DT_ERRNO;
    dtrace_dof_destroy(h, dof);
    if (r == -1) return dt_set_errno(h, e == 7 /* E2BIG */ ? EDT_BUFTOOSMALL : e == 1 ? EDT_DESTRUCTIVE : e);
    if (pip) pip->dpi_matches += (unsigned)r;
    return 0;
}

/* o header que o dtrace -h gera; os provedores saem do compilador: sem eles, só a moldura */
int dtrace_program_header(dtrace_hdl_t *h, void *out, const char *fname) {
    char guard[256];
    guard[0] = 0;
    if (fname) {
        const char *b = strrchr(fname, '/');
        b = b ? b + 1 : fname;
        size_t k = 0;
        guard[k++] = '_';
        for (; *b && k + 1 < sizeof guard; b++) guard[k++] = isalnum((unsigned char)*b) ? (char)toupper((unsigned char)*b) : '_';
        guard[k] = 0;
        if (fprintf(out, "#ifndef\t%s\n#define\t%s\n\n", guard, guard) < 0) return dt_set_errno(h, DT_ERRNO);
    }
    if (fprintf(out, "#if !defined(DTRACE_PROBES_DISABLED) || !DTRACE_PROBES_DISABLED\n#include <unistd.h>\n\n"
                     "#endif /* !defined(DTRACE_PROBES_DISABLED) || !DTRACE_PROBES_DISABLED */\n\n"
                     "#ifdef\t__cplusplus\nextern \"C\" {\n#endif\n\n\n#ifdef\t__cplusplus\n}\n#endif\n") < 0)
        return dt_set_errno(h, DT_ERRNO);
    if (fname && fprintf(out, "\n#endif\t/* %s */\n", guard) < 0) return dt_set_errno(h, DT_ERRNO);
    return 0;
}

/* ============================================================================ printf/printa do D */
/* as conversões que o D aceita, por modificador de tamanho */
static int dt_conv_ok(const char *len, char c) {
    if (!*len) return strchr("aAcdeEfgGikopsSTuxXY", c) != 0;
    if (!strcmp(len, "h")) return strchr("diouxX", c) != 0;
    if (!strcmp(len, "l")) return strchr("cdiouxXs", c) != 0;
    if (!strcmp(len, "ll")) return strchr("diouxX", c) != 0;
    if (!strcmp(len, "L")) return strchr("eEfgG", c) != 0;
    return 0;
}
static void *dt_pf_create(dtrace_hdl_t *h, const char *s, int printa) {
    if (!s) { dt_set_errno(h, E_INVAL); return 0; }
    dt_pfargv_t *pf = dt_zalloc(h, sizeof *pf);
    if (!pf) return 0;
    pf->text = strdup(s);
    size_t cap = 8;
    pf->seg = calloc(cap, sizeof *pf->seg);
    if (!pf->text || !pf->seg) goto nomem;
    pf->printa = printa;
    const char *lit = pf->text, *p = pf->text;
    while (*p) {
        if (*p != '%') { p++; continue; }
        if (p[1] == '%') { p += 2; continue; }       /* %% fica no literal e sai como '%' */
        const char *st = p++;
        dt_pfconv_t c;
        memset(&c, 0, sizeof c);
        while (*p && strchr("#-+ 0'@", *p)) { if (*p == '@') c.agg = 1; p++; }
        if (*p == '*') { c.star_w = 1; p++; } else while (isdigit((unsigned char)*p)) p++;
        if (*p == '.') { p++; if (*p == '*') { c.star_p = 1; p++; } else { if (!isdigit((unsigned char)*p)) goto bad; while (isdigit((unsigned char)*p)) p++; } }
        char len[3] = {0};
        if (*p == 'h' || *p == 'L') { len[0] = *p++; }
        else if (*p == 'l') { len[0] = *p++; if (*p == 'l') len[1] = *p++; }
        if (!*p || !dt_conv_ok(len, *p)) goto bad;
        c.conv = *p++;
        size_t sl = (size_t)(p - st);
        if (sl >= sizeof c.spec) goto bad;
        memcpy(c.spec, st, sl);
        if ((size_t)pf->nseg == cap) {
            cap *= 2;
            void *ns = realloc(pf->seg, cap * sizeof *pf->seg);
            if (!ns) goto nomem;
            pf->seg = ns;
        }
        pf->seg[pf->nseg].lit = lit;
        pf->seg[pf->nseg].litlen = (size_t)(st - lit);
        pf->seg[pf->nseg].c = c;
        pf->nseg++;
        lit = p;
    }
    pf->tail = lit;
    pf->taillen = strlen(lit);
    pf->next = h->pfs;
    h->pfs = pf;
    return pf;
bad:
    free(pf->text); free(pf->seg); free(pf);
    h->errmsg[0] = 0;
    dt_set_errno(h, EDT_COMPILER);
    return 0;
nomem:
    free(pf->text); free(pf->seg); free(pf);
    dt_set_errno(h, EDT_NOMEM);
    return 0;
}
void *dtrace_printf_create(dtrace_hdl_t *h, const char *s) { return dt_pf_create(h, s, 0); }
void *dtrace_printa_create(dtrace_hdl_t *h, const char *s) { return dt_pf_create(h, s, 1); }
size_t dtrace_printf_format(dtrace_hdl_t *h, void *fmt, char *s, size_t len) {
    (void)h;
    dt_pfargv_t *pf = fmt;
    size_t n = strlen(pf->text);
    if (s && len) snprintf(s, len, "%s", pf->text);
    return n;
}

/* saída acumulada: vai para o FILE ou, com handler de buffer, para ele */
typedef struct { char *b; size_t n, cap; int err; } dt_out_t;
static void dt_out_put(dt_out_t *o, const char *s, size_t n) {
    if (o->err) return;
    if (o->n + n + 1 > o->cap) {
        size_t nc = (o->n + n + 1) * 2;
        char *t = realloc(o->b, nc);
        if (!t) { o->err = 1; return; }
        o->b = t; o->cap = nc;
    }
    memcpy(o->b + o->n, s, n);
    o->n += n;
    o->b[o->n] = 0;
}
static void dt_out_fmt(dt_out_t *o, const char *fmt, ...) {
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if ((size_t)n < sizeof tmp) { dt_out_put(o, tmp, (size_t)n); return; }
    char *big = malloc((size_t)n + 1);
    if (!big) { o->err = 1; return; }
    va_start(ap, fmt);
    vsnprintf(big, (size_t)n + 1, fmt, ap);
    va_end(ap);
    dt_out_put(o, big, (size_t)n);
    free(big);
}
/* lê um inteiro do registro (1, 2, 4 ou 8 bytes) */
static int dt_rec_int(const dtrace_recdesc_t *r, const void *buf, size_t len, int sgn, i64 *out) {
    if ((size_t)r->dtrd_offset + r->dtrd_size > len) return -1;
    const u8 *p = (const u8 *)buf + r->dtrd_offset;
    switch (r->dtrd_size) {
    case 1: *out = sgn ? (i64)*(const i8 *)p : (i64)*p; return 0;
    case 2: { u16 v; memcpy(&v, p, 2); *out = sgn ? (i64)(i16)v : (i64)v; return 0; }
    case 4: { u32 v; memcpy(&v, p, 4); *out = sgn ? (i64)(i32)v : (i64)v; return 0; }
    case 8: { u64 v; memcpy(&v, p, 8); *out = (i64)v; return 0; }
    }
    return -2;
}
int dtrace_addr2str(dtrace_hdl_t *h, u64 addr, char *str, int n);
/* formata os registros com o formato; devolve quantos registros consumiu */
static int dt_format(dtrace_hdl_t *h, dt_out_t *o, dt_pfargv_t *pf, const dtrace_recdesc_t *recs, unsigned nrecs,
                     const void *buf, size_t len) {
    unsigned ri = 0;
    for (int i = 0; i < pf->nseg; i++) {
        /* literal, com "%%" virando '%' */
        const char *l = pf->seg[i].lit;
        for (size_t k = 0; k < pf->seg[i].litlen; k++) {
            if (l[k] == '%' && k + 1 < pf->seg[i].litlen && l[k + 1] == '%') { dt_out_put(o, "%", 1); k++; continue; }
            dt_out_put(o, &l[k], 1);
        }
        dt_pfconv_t *c = &pf->seg[i].c;
        i64 w = 0, pr = 0;
        if (c->star_w) { if (ri >= nrecs || dt_rec_int(&recs[ri], buf, len, 1, &w)) return dt_set_errno(h, EDT_DMISMATCH); ri++; }
        if (c->star_p) { if (ri >= nrecs || dt_rec_int(&recs[ri], buf, len, 1, &pr)) return dt_set_errno(h, EDT_DMISMATCH); ri++; }
        if (ri >= nrecs) return dt_set_errno(h, EDT_DMISMATCH);
        const dtrace_recdesc_t *r = &recs[ri++];
        if ((size_t)r->dtrd_offset + r->dtrd_size > len) return dt_set_errno(h, EDT_DOFFSET);
        const u8 *data = (const u8 *)buf + r->dtrd_offset;
        /* monta o formato do vsnprintf: flags (sem '@' e "'") + largura/precisão já resolvidas + ll + conversão */
        char f[64];
        size_t fk = 0;
        const char *sp = c->spec + 1;
        f[fk++] = '%';
        while (*sp && strchr("#-+ 0'@", *sp)) { if (*sp != '@' && *sp != '\'') f[fk++] = *sp; sp++; }
        if (c->star_w) fk += (size_t)snprintf(f + fk, sizeof f - fk, "%lld", (long long)w);
        else while (isdigit((unsigned char)*sp)) f[fk++] = *sp++;
        if (*sp == '*') sp++;
        if (*sp == '.') {
            f[fk++] = *sp++;
            if (c->star_p) { fk += (size_t)snprintf(f + fk, sizeof f - fk, "%lld", (long long)pr); sp++; }
            else while (isdigit((unsigned char)*sp)) f[fk++] = *sp++;
        }
        f[fk] = 0;
        char cv = c->conv;
        i64 v = 0;
        switch (cv) {
        case 'd': case 'i': case 'o': case 'u': case 'x': case 'X': case 'c': {
            int sg = cv == 'd' || cv == 'i';
            if (dt_rec_int(r, buf, len, sg, &v)) return dt_set_errno(h, EDT_DMISMATCH);
            if (cv == 'c') { strcat(f, "c"); dt_out_fmt(o, f, (int)v); }
            else { size_t z = strlen(f); f[z] = 'l'; f[z + 1] = 'l'; f[z + 2] = cv; f[z + 3] = 0; dt_out_fmt(o, f, (long long)v); }
            break;
        }
        case 'p':
            if (dt_rec_int(r, buf, len, 0, &v)) return dt_set_errno(h, EDT_DMISMATCH);
            strcat(f, "llx"); dt_out_put(o, "0x", 2); dt_out_fmt(o, f, (unsigned long long)v);
            break;
        case 'e': case 'E': case 'f': case 'g': case 'G': {
            double d;
            if (r->dtrd_size == 8) memcpy(&d, data, 8);
            else if (r->dtrd_size == 4) { float fl; memcpy(&fl, data, 4); d = fl; }
            else return dt_set_errno(h, EDT_DMISMATCH);
            size_t z = strlen(f); f[z] = cv; f[z + 1] = 0;
            dt_out_fmt(o, f, d);
            break;
        }
        case 's': case 'S': {
            size_t n = 0;
            while (n < r->dtrd_size && data[n]) n++;
            char *t = malloc(n * 4 + 1);
            if (!t) return dt_set_errno(h, EDT_NOMEM);
            size_t tk = 0;
            for (size_t k = 0; k < n; k++) {
                u8 ch = data[k];
                if (cv == 'S' && (ch < 0x20 || ch >= 0x7f || ch == '\\')) {
                    const char *esc = ch == '\n' ? "\\n" : ch == '\t' ? "\\t" : ch == '\r' ? "\\r" : ch == '\\' ? "\\\\" : 0;
                    if (esc) { memcpy(t + tk, esc, 2); tk += 2; }
                    else tk += (size_t)snprintf(t + tk, 5, "\\%03o", ch);
                } else t[tk++] = (char)ch;
            }
            t[tk] = 0;
            strcat(f, "s");
            dt_out_fmt(o, f, t);
            free(t);
            break;
        }
        case 'a': case 'A': {
            if (dt_rec_int(r, buf, len, 0, &v)) return dt_set_errno(h, EDT_DMISMATCH);
            char s[256];
            dtrace_addr2str(h, (u64)v, s, sizeof s);
            strcat(f, "s");
            dt_out_fmt(o, f, s);
            break;
        }
        case 'k': {
            /* pilha: um endereço de 64 bits por quadro, até o primeiro zero */
            for (size_t k = 0; k + 8 <= r->dtrd_size; k += 8) {
                u64 pc;
                memcpy(&pc, data + k, 8);
                if (!pc) break;
                char s[256];
                dtrace_addr2str(h, pc, s, sizeof s);
                dt_out_fmt(o, "\n%*s%s", (int)(h->opt[19] == DTRACEOPT_UNSET ? 14 : h->opt[19]), "", s);
            }
            dt_out_put(o, "\n", 1);
            break;
        }
        case 'Y': case 'T': {
            /* tempo de parede em nanossegundos */
            if (dt_rec_int(r, buf, len, 0, &v)) return dt_set_errno(h, EDT_DMISMATCH);
            long sec = (long)(v / 1000000000LL);
            struct dt_tm tm;
            char s[64];
            localtime_r(&sec, &tm);
            strftime(s, sizeof s, cv == 'Y' ? "%Y %b %e %T" : "%T", &tm);
            strcat(f, "s");
            dt_out_fmt(o, f, s);
            break;
        }
        }
    }
    const char *l = pf->tail;
    for (size_t k = 0; k < pf->taillen; k++) {
        if (l[k] == '%' && k + 1 < pf->taillen && l[k + 1] == '%') { dt_out_put(o, "%", 1); k++; continue; }
        dt_out_put(o, &l[k], 1);
    }
    if (o->err) return dt_set_errno(h, EDT_NOMEM);
    return (int)ri;
}
static int dt_out_flush(dtrace_hdl_t *h, dt_out_t *o, void *fp, const dtrace_probedata_t *data, const dtrace_recdesc_t *r) {
    int rv = 0;
    if (h->h_buf) {
        dtrace_bufdata_t bd;
        memset(&bd, 0, sizeof bd);
        bd.dtbda_handle = h;
        bd.dtbda_buffered = o->b ? o->b : "";
        bd.dtbda_probe = (dtrace_probedata_t *)data;
        bd.dtbda_recdesc = r;
        if (h->h_buf(&bd, h->h_buf_arg) != 0) rv = dt_set_errno(h, EDT_DIRABORT);
    } else if (fp) {
        if (o->n && fwrite(o->b, 1, o->n, fp) != o->n) rv = dt_set_errno(h, DT_ERRNO);
    } else rv = dt_set_errno(h, EDT_NOBUFFERED);
    free(o->b);
    return rv;
}
int dtrace_fprintf(dtrace_hdl_t *h, void *fp, void *fmt, const dtrace_probedata_t *data, const dtrace_recdesc_t *recp,
                   unsigned nrecs, const void *buf, size_t len) {
    dt_out_t o = {0};
    int n = dt_format(h, &o, fmt, recp, nrecs, buf, len);
    if (n < 0) { free(o.b); return -1; }
    if (dt_out_flush(h, &o, fp, data, recp) < 0) return -1;
    return n;
}
/* printa: o primeiro registro é a variável de agregação; os dados vêm das agregações capturadas por
 * dtrace_aggregate_snap. Sem dados da variável (nada capturado), não há linha para imprimir. */
int dtrace_fprinta(dtrace_hdl_t *h, void *fp, void *fmt, const dtrace_probedata_t *data, const dtrace_recdesc_t *recp,
                   unsigned nrecs, const void *buf, size_t len) {
    (void)fp; (void)fmt; (void)data;
    if (nrecs < 1) return dt_set_errno(h, EDT_DMISMATCH);
    if ((size_t)recp[0].dtrd_offset + recp[0].dtrd_size > len) return dt_set_errno(h, EDT_DOFFSET);
    i64 varid;
    if (dt_rec_int(&recp[0], buf, len, 1, &varid)) return dt_set_errno(h, EDT_DMISMATCH);
    if (varid <= 0) return dt_set_errno(h, EDT_BADAGGVAR);
    return 1;
}
int dtrace_system(dtrace_hdl_t *h, void *fp, void *fmt, const dtrace_probedata_t *data, const dtrace_recdesc_t *recp,
                  unsigned nrecs, const void *buf, size_t len) {
    (void)data;
    dt_out_t o = {0};
    int n = dt_format(h, &o, fmt, recp, nrecs, buf, len);
    if (n < 0) { free(o.b); return -1; }
    if (fp) fflush(fp);
    if (system(o.b ? o.b : "") == -1) { free(o.b); return dt_set_errno(h, DT_ERRNO); }
    free(o.b);
    return n;
}
/* freopen(): nome vazio volta para a saída original */
int dtrace_freopen(dtrace_hdl_t *h, void *fp, void *fmt, const dtrace_probedata_t *data, const dtrace_recdesc_t *recp,
                   unsigned nrecs, const void *buf, size_t len) {
    (void)data;
    dt_out_t o = {0};
    int n = dt_format(h, &o, fmt, recp, nrecs, buf, len);
    if (n < 0) { free(o.b); return -1; }
    const char *name = o.b ? o.b : "";
    fflush(fp);
    int fd = fileno(fp);
    if (!*name) {
        if (h->saved_out_fd >= 0) { dup2(h->saved_out_fd, fd); close(h->saved_out_fd); h->saved_out_fd = -1; }
    } else {
        if (h->saved_out_fd < 0) h->saved_out_fd = dup(fd);
        int nfd = open(name, 0x1 | 0x200 | 0x8 /* O_WRONLY|O_CREAT|O_APPEND */, 0666);
        if (nfd < 0) { int e = DT_ERRNO; free(o.b); return dt_set_errno(h, e); }
        dup2(nfd, fd);
        close(nfd);
    }
    free(o.b);
    return n;
}

/* ============================================================================ agregações */
/* os dados de agregação vêm do kernel em dtrace_aggregate_snap; a tabela do handle guarda o que foi capturado */
typedef struct { const void *agd; } dt_aggent_t;
static int dt_agg_walk(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *arg, int order) {
    (void)order;
    if (!f) return dt_set_errno(h, E_INVAL);
    /* sem dispositivo nada é capturado: a tabela está vazia e o passeio termina sem chamar a função */
    return 0;
}
int dtrace_aggregate_walk(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 0); }
int dtrace_aggregate_walk_sorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 1); }
int dtrace_aggregate_walk_keysorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 2); }
int dtrace_aggregate_walk_valsorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 3); }
int dtrace_aggregate_walk_keyvarsorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 4); }
int dtrace_aggregate_walk_valvarsorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 5); }
int dtrace_aggregate_walk_keyrevsorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 6); }
int dtrace_aggregate_walk_valrevsorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 7); }
int dtrace_aggregate_walk_keyvarrevsorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 8); }
int dtrace_aggregate_walk_valvarrevsorted(dtrace_hdl_t *h, dtrace_aggregate_f *f, void *a) { return dt_agg_walk(h, f, a, 9); }
int dtrace_aggregate_walk_joined(dtrace_hdl_t *h, dtrace_aggvarid_t *ids, int n, dtrace_aggregate_walk_joined_f *f, void *a) {
    (void)a;
    if (n < 0 || (n > 0 && (!ids || !f))) return dt_set_errno(h, E_INVAL);
    for (int i = 0; i < n; i++) if (ids[i] <= 0) return dt_set_errno(h, EDT_BADAGGVAR);
    return 0;                                            /* nenhuma tupla capturada para juntar */
}
typedef struct { dtrace_hdl_t *h; void *fp; } dt_aggprint_t;
static int dt_agg_print_one(const void *agd, void *arg) { (void)agd; (void)arg; return 0; }
int dtrace_aggregate_print(dtrace_hdl_t *h, void *fp, dtrace_aggregate_walk_f *walk) {
    dt_aggprint_t pa = { h, fp };
    if (!walk) walk = dtrace_aggregate_walk_sorted;
    return walk(h, (dtrace_aggregate_f *)dt_agg_print_one, &pa) == -1 ? -1 : 0;
}
void dtrace_aggregate_clear(dtrace_hdl_t *h) {
    /* zera os valores capturados; sem captura não há valor */
    h->last_agg = 0;
}

/* ============================================================================ objetos, símbolos e tipos */
/* sem CTF do kernel: os contêineres "C" e "D" têm só os tipos intrínsecos da linguagem */
struct ctf_file { const char *name; };
static struct ctf_file dt_ctf_c = { "C" }, dt_ctf_d = { "D" };
static const char *const dt_ctypes[] = {
    "void", "char", "signed char", "unsigned char", "short", "unsigned short", "int", "unsigned int", "long",
    "unsigned long", "long long", "unsigned long long", "float", "double", "long double", "_Bool",
    "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t", "intptr_t",
    "uintptr_t", "size_t", "ssize_t", "string",
};
#define DT_NTYPES ((int)(sizeof dt_ctypes / sizeof *dt_ctypes))
static int dt_type_size(int base) {
    static const u16 sz[] = { 0, 1, 1, 1, 2, 2, 4, 4, 8, 8, 8, 8, 4, 8, 16, 1, 1, 2, 4, 8, 1, 2, 4, 8, 8, 8, 8, 8, 256 };
    return base >= 0 && base < DT_NTYPES ? sz[base] : 0;
}
/* o id guarda o tipo base (bits 0-7) e quantos '*' (bits 8-15); 0 é CTF_ERR */
char *ctf_type_name(ctf_file_t *fp, ctf_id_t id, char *buf, size_t len) {
    if ((fp != &dt_ctf_c && fp != &dt_ctf_d) || id <= 0 || !buf) return 0;
    int base = (int)(id & 0xff) - 1, ptr = (int)((id >> 8) & 0xff);
    if (base < 0 || base >= DT_NTYPES) return 0;
    if (base == DT_NTYPES - 1 && fp != &dt_ctf_d) return 0;        /* "string" só existe no D */
    int n = snprintf(buf, len, "%s%s", dt_ctypes[base], ptr ? " " : "");
    for (int i = 0; i < ptr && n >= 0 && (size_t)n + 1 < len; i++) buf[n++] = '*', buf[n] = 0;
    return buf;
}
static int dt_type_parse(const char *s, ctf_id_t *id) {
    char tmp[128];
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) n--;
    while (n && isspace((unsigned char)*s)) { s++; n--; }
    int ptr = 0;
    while (n && (s[n - 1] == '*' || isspace((unsigned char)s[n - 1]))) { if (s[n - 1] == '*') ptr++; n--; }
    if (!n || n >= sizeof tmp) return -1;
    /* espaços múltiplos viram um só */
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        if (isspace((unsigned char)s[i])) { if (k && tmp[k - 1] != ' ') tmp[k++] = ' '; continue; }
        tmp[k++] = s[i];
    }
    tmp[k] = 0;
    const char *t = tmp;
    if (!strcmp(t, "signed") || !strcmp(t, "signed int")) t = "int";
    else if (!strcmp(t, "unsigned")) t = "unsigned int";
    else if (!strcmp(t, "long int") || !strcmp(t, "signed long")) t = "long";
    else if (!strcmp(t, "unsigned long int")) t = "unsigned long";
    else if (!strcmp(t, "short int") || !strcmp(t, "signed short")) t = "short";
    else if (!strcmp(t, "long long int") || !strcmp(t, "signed long long")) t = "long long";
    for (int i = 0; i < DT_NTYPES; i++) if (!strcmp(t, dt_ctypes[i])) { *id = (ctf_id_t)((i + 1) | (ptr << 8)); return 0; }
    return -1;
}
/* os objetos especiais (DTRACE_OBJ_*) são valores pequenos ou negativos, não strings */
static int dt_objstr(const char *obj) { uintptr_t v = (uintptr_t)obj; return v > 16 && v < (uintptr_t)-16; }
static int dt_is_builtin_obj(const char *obj) {
    return obj == DTRACE_OBJ_EVERY || obj == DTRACE_OBJ_CDEFS || obj == DTRACE_OBJ_DDEFS ||
           (dt_objstr(obj) && (!strcmp(obj, "C") || !strcmp(obj, "D")));
}
int dtrace_lookup_by_type(dtrace_hdl_t *h, const char *obj, const char *name, dtrace_typeinfo_t *tip) {
    if (!name) return dt_set_errno(h, E_INVAL);
    const char *bq = strchr(name, '`');
    char objbuf[64];
    if (bq) {                                            /* "objeto`tipo" */
        size_t n = (size_t)(bq - name);
        if (n >= sizeof objbuf) return dt_set_errno(h, EDT_NOMOD);
        memcpy(objbuf, name, n); objbuf[n] = 0;
        obj = objbuf;
        name = bq + 1;
        if (strchr(name, '`')) return dt_set_errno(h, EDT_BADSCOPE);
    }
    if (!obj) obj = DTRACE_OBJ_EVERY;
    if (obj == DTRACE_OBJ_EXEC || obj == DTRACE_OBJ_RTLD || obj == DTRACE_OBJ_KMODS || obj == DTRACE_OBJ_UMODS ||
        !dt_is_builtin_obj(obj))
        return dt_set_errno(h, obj == DTRACE_OBJ_KMODS || obj == DTRACE_OBJ_UMODS ? EDT_NOTYPE : EDT_NOMOD);
    ctf_id_t id;
    if (dt_type_parse(name, &id)) return dt_set_errno(h, EDT_NOTYPE);
    int d = obj == DTRACE_OBJ_DDEFS || (dt_objstr(obj) && !strcmp(obj, "D"));
    if ((id & 0xff) == DT_NTYPES) {                      /* "string" é tipo do D */
        if (!d && obj != DTRACE_OBJ_EVERY) return dt_set_errno(h, EDT_NOTYPE);
        d = 1;
    }
    if (tip) {
        tip->dtt_object = d ? "D" : "C";
        tip->dtt_ctfp = d ? &dt_ctf_d : &dt_ctf_c;
        tip->dtt_type = id;
        tip->dtt_flags = 0;
    }
    return 0;
}
int dtrace_type_strcompile(dtrace_hdl_t *h, const char *s, dtrace_typeinfo_t *tip) {
    if (!s) return dt_set_errno(h, E_INVAL);
    if (dtrace_lookup_by_type(h, DTRACE_OBJ_EVERY, s, tip) == 0) return 0;
    snprintf(h->errmsg, sizeof h->errmsg, "type name is not defined: %s", s);
    return dt_set_errno(h, EDT_COMPILER);
}
int dtrace_type_fcompile(dtrace_hdl_t *h, void *fp, dtrace_typeinfo_t *tip) {
    if (!fp) return dt_set_errno(h, E_INVAL);
    char *s = dt_read_all(h, fp);
    if (!s) return -1;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ';' || isspace((unsigned char)e[-1]))) *--e = 0;
    int r = dtrace_type_strcompile(h, s, tip);
    free(s);
    return r;
}
int dtrace_symbol_type(dtrace_hdl_t *h, const dt_gelf_sym_t *sym, const dtrace_syminfo_t *sip, dtrace_typeinfo_t *tip) {
    (void)sym; (void)tip;
    /* o tipo de um símbolo vem do CTF do módulo dele; os únicos objetos ("C", "D") não têm símbolos */
    if (!sip || !sip->dts_object) return dt_set_errno(h, EDT_NOMOD);
    if (!strcmp(sip->dts_object, "C") || !strcmp(sip->dts_object, "D")) return dt_set_errno(h, EDT_NOSYM);
    return dt_set_errno(h, EDT_NOMOD);
}
int dtrace_lookup_by_name(dtrace_hdl_t *h, const char *obj, const char *name, dt_gelf_sym_t *sym, dtrace_syminfo_t *sip) {
    (void)sym; (void)sip;
    if (!name) return dt_set_errno(h, E_INVAL);
    if (obj == DTRACE_OBJ_EVERY || obj == DTRACE_OBJ_KMODS || obj == DTRACE_OBJ_UMODS || dt_is_builtin_obj(obj))
        return dt_set_errno(h, EDT_NOSYM);
    return dt_set_errno(h, EDT_NOMOD);
}
int dtrace_lookup_by_addr(dtrace_hdl_t *h, u64 addr, char *aux, size_t auxn, dt_gelf_sym_t *sym, dtrace_syminfo_t *sip) {
    if (h->vec && h->vec->dtv_lookup_by_addr) {
        if (h->vec->dtv_lookup_by_addr(h->varg, addr, sym, sip) == 0) return 0;
    }
    if (aux && auxn) aux[0] = 0;
    return dt_set_errno(h, EDT_NOSYMADDR);
}
int dtrace_addr2str(dtrace_hdl_t *h, u64 addr, char *str, int n) {
    dt_gelf_sym_t sym;
    dtrace_syminfo_t si;
    char aux[256];
    memset(&si, 0, sizeof si);
    if (dtrace_lookup_by_addr(h, addr, aux, sizeof aux, &sym, &si) == 0 && si.dts_object && si.dts_name) {
        if (addr > sym.st_value) return snprintf(str, (size_t)n, "%s`%s+0x%llx", si.dts_object, si.dts_name, (unsigned long long)(addr - sym.st_value));
        return snprintf(str, (size_t)n, "%s`%s", si.dts_object, si.dts_name);
    }
    return snprintf(str, (size_t)n, "0x%llx", (unsigned long long)addr);
}
int dtrace_uaddr2str(dtrace_hdl_t *h, int pid, u64 addr, char *str, int n) {
    (void)pid;
    /* os símbolos de usuário saem do processo agarrado; sem controle de processos, o endereço puro */
    snprintf(h->errmsg, sizeof h->errmsg, "failed to grab pid %d: process control is not available", pid);
    h->err = EDT_COMPILER;
    return snprintf(str, (size_t)n, "0x%llx", (unsigned long long)addr);
}
static void dt_objinfo(const char *name, dtrace_objinfo_t *o) {
    memset(o, 0, sizeof *o);
    o->dto_name = name;
    o->dto_id = -1;
}
int dtrace_object_iter(dtrace_hdl_t *h, dtrace_obj_f *f, void *arg) {
    if (!f) return dt_set_errno(h, E_INVAL);
    dtrace_objinfo_t o;
    static const char *const objs[] = { "C", "D" };
    for (int i = 0; i < 2; i++) {
        dt_objinfo(objs[i], &o);
        int r = f(h, &o, arg);
        if (r != 0) return r;
    }
    return 0;
}
int dtrace_object_info(dtrace_hdl_t *h, const char *obj, dtrace_objinfo_t *o) {
    if (obj == DTRACE_OBJ_CDEFS || (dt_objstr(obj) && !strcmp(obj, "C"))) { dt_objinfo("C", o); return 0; }
    if (obj == DTRACE_OBJ_DDEFS || (dt_objstr(obj) && !strcmp(obj, "D"))) { dt_objinfo("D", o); return 0; }
    return dt_set_errno(h, EDT_NOMOD);
}
/* refaz a lista de módulos: sem módulos de kernel, só os contêineres da linguagem continuam */
void dtrace_update(dtrace_hdl_t *h) {
    h->err = 0;
    h->errmsg[0] = 0;
}

/* imprime um valor com o tipo dado (os intrínsecos do C e do D) */
int dtrace_print(dtrace_hdl_t *h, void *fp, const char *type, char *addr, size_t len) {
    dtrace_typeinfo_t ti;
    if (dtrace_lookup_by_type(h, DTRACE_OBJ_EVERY, type, &ti) != 0) return 0;   /* tipo sem CTF: nada a imprimir */
    int base = (int)(ti.dtt_type & 0xff) - 1, ptr = (int)((ti.dtt_type >> 8) & 0xff);
    if (ptr) {
        u64 v = 0;
        memcpy(&v, addr, len < 8 ? len : 8);
        return fprintf(fp, "0x%llx", (unsigned long long)v) < 0 ? -1 : 0;
    }
    if (!strcmp(dt_ctypes[base], "string")) return fprintf(fp, "\"%.*s\"", (int)strnlen(addr, len), addr) < 0 ? -1 : 0;
    if (base >= 12 && base <= 14) {
        double d = 0;
        if (len >= 8 && dt_type_size(base) == 8) memcpy(&d, addr, 8);
        else if (len >= 4) { float f; memcpy(&f, addr, 4); d = f; }
        return fprintf(fp, "%g", d) < 0 ? -1 : 0;
    }
    int sz = dt_type_size(base);
    if (sz == 0) return 0;
    if ((size_t)sz > len) return dt_set_errno(h, EDT_DOFFSET);
    i64 v = 0;
    int sgn = strncmp(dt_ctypes[base], "unsigned", 8) && strncmp(dt_ctypes[base], "uint", 4) &&
              strcmp(dt_ctypes[base], "size_t") && strcmp(dt_ctypes[base], "_Bool");
    dtrace_recdesc_t r;
    memset(&r, 0, sizeof r);
    r.dtrd_size = (u32)sz;
    dt_rec_int(&r, addr, len, sgn, &v);
    if (base == 1 || base == 2) return fprintf(fp, "'%c'", (int)v) < 0 ? -1 : 0;
    return fprintf(fp, sgn ? "%lld" : "%llu", (long long)v) < 0 ? -1 : 0;
}

/* o caminho do kernel em /System/Library/Kernels, pela configuração de build e pelo alvo */
int dtrace_kernel_path(char *buf, size_t len) {
    char cfg[64] = "", tgt[64] = "", cand[256];
    size_t n = sizeof cfg;
    if (sysctlbyname("kern.osbuildconfig", cfg, &n, 0, 0) != 0) cfg[0] = 0;
    n = sizeof tgt;
    if (sysctlbyname("hw.targettype", tgt, &n, 0, 0) != 0) tgt[0] = 0;
    for (size_t i = 0; tgt[i]; i++) tgt[i] = (char)tolower((unsigned char)tgt[i]);
    const char *base = "/System/Library/Kernels/kernel";
    for (int k = 0; k < 3; k++) {
        if (k == 0 && cfg[0] && tgt[0]) snprintf(cand, sizeof cand, "%s.%s.%s", base, cfg, tgt);
        else if (k == 1 && cfg[0] && strcmp(cfg, "release")) snprintf(cand, sizeof cand, "%s.%s", base, cfg);
        else if (k == 2) snprintf(cand, sizeof cand, "%s", base);
        else continue;
        if (access(cand, 0) == 0) {
            if (strlen(cand) >= len) return -1;
            strcpy(buf, cand);
            return 0;
        }
    }
    return -1;
}

/* C++ pelo __cxa_demangle; Swift pelo swift_demangle do runtime carregado, na forma simplificada */
typedef char *(*dt_swift_demangle_f)(const char *, size_t, char *, size_t *, u32);
static void dt_swift_simplify(char *s) {
    /* tira o " -> T" do topo e os "Modulo." de antes do nome */
    int depth = 0;
    for (char *p = s; *p; p++) {
        if (*p == '(' || *p == '<' || *p == '[') depth++;
        else if (*p == ')' || *p == '>' || *p == ']') depth--;
        else if (depth == 0 && p[0] == ' ' && p[1] == '-' && p[2] == '>') { *p = 0; break; }
    }
    char *paren = strchr(s, '(');
    char *end = paren ? paren : s + strlen(s);
    char *lastdot = 0;
    for (char *p = s; p < end; p++) if (*p == '.') lastdot = p;
    if (lastdot && !strchr(s, ' ')) memmove(s, lastdot + 1, strlen(lastdot + 1) + 1);
}
char *demangleSymbolCString(const char *m) {
    if (!m) return 0;
    const char *c = m;
    if (c[0] == '_' && c[1] == '_' && c[2] == 'Z') c++;
    if (c[0] == '_' && c[1] == 'Z') {
        int st = 0;
        char *r = __cxa_demangle(c, 0, 0, &st);
        return st == 0 ? r : 0;
    }
    const char *s = m[0] == '_' && m[1] == '$' ? m + 1 : m;
    if ((s[0] == '$' && (s[1] == 's' || s[1] == 'S' || s[1] == 'e')) || !strncmp(s, "_T0", 3) || !strncmp(m, "_T0", 3)) {
        dt_swift_demangle_f f = (dt_swift_demangle_f)dlsym((void *)-2 /* RTLD_DEFAULT */, "swift_demangle");
        if (!f) return 0;
        char *r = f(s, strlen(s), 0, 0, 0);
        if (r) dt_swift_simplify(r);
        return r;
    }
    return 0;
}
