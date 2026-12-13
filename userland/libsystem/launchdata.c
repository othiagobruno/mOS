/*
 * mOS libSystem — API cliente do launchd (liblaunch): launch_data_* completo, launch_msg ("CheckIn", "GetJob" do
 * próprio job), launch_activate_socket e vproc_* (transações, standby e chaves de consulta). O launchd do mOS é o
 * userland/init.c (docs/servicos.md); ele passa ao job XPC_SERVICE_NAME = Label e MOS_LAUNCHD_MACHSERVICES =
 * os nomes de MachServices separados por ':'. docs/darwin-bsd-mach.md, fase F9.
 */
#include "sys.h"

void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
char *strdup(const char *s);
void *memcpy(void *d, const void *s, size_t n);
char *getenv(const char *n);
int close(int fd);
int dup(int fd);
int bootstrap_check_in(u32 bp, const char *name, u32 *port);
extern u32 bootstrap_port;

enum { LD_DICT = 1, LD_ARRAY, LD_FD, LD_INTEGER, LD_REAL, LD_BOOL, LD_STRING, LD_OPAQUE, LD_ERRNO, LD_MACHPORT };
typedef struct ld {
    int type;
    union {
        i64 i; double r; int b; int fd; u32 port; int err;
        struct { char *s; size_t n; } str;
        struct { void *p; size_t n; } op;
        struct { struct ld **v; char **k; size_t n, cap; } c;   /* dicionário (k usado) e array */
    } u;
} ld_t;

void *launch_data_alloc(int type) {
    if (type < LD_DICT || type > LD_MACHPORT) return 0;
    ld_t *d = calloc(1, sizeof *d);
    if (d) d->type = type;
    return d;
}
int launch_data_get_type(const void *d) { return d ? ((const ld_t *)d)->type : 0; }
void launch_data_free(void *v) {
    ld_t *d = v;
    if (!d) return;
    if (d->type == LD_DICT || d->type == LD_ARRAY) {
        for (size_t i = 0; i < d->u.c.n; i++) { launch_data_free(d->u.c.v[i]); if (d->u.c.k) free(d->u.c.k[i]); }
        free(d->u.c.v); free(d->u.c.k);
    } else if (d->type == LD_STRING) free(d->u.str.s);
    else if (d->type == LD_OPAQUE) free(d->u.op.p);
    free(d);
}
static int grow(ld_t *d, int keys) {
    if (d->u.c.n < d->u.c.cap) return 1;
    size_t nc = d->u.c.cap ? d->u.c.cap * 2 : 8;
    void *v = realloc(d->u.c.v, nc * sizeof *d->u.c.v);
    if (!v) return 0;
    d->u.c.v = v;
    if (keys) { void *k = realloc(d->u.c.k, nc * sizeof *d->u.c.k); if (!k) return 0; d->u.c.k = k; }
    d->u.c.cap = nc;
    return 1;
}
/* dicionário: inserir uma chave que já existe troca o valor (e libera o antigo), como no liblaunch */
int launch_data_dict_insert(void *dv, void *val, const char *key) {
    ld_t *d = dv;
    if (!d || d->type != LD_DICT || !val || !key) return 0;
    for (size_t i = 0; i < d->u.c.n; i++)
        if (!strcmp(d->u.c.k[i], key)) { launch_data_free(d->u.c.v[i]); d->u.c.v[i] = val; return 1; }
    if (!grow(d, 1)) return 0;
    d->u.c.k[d->u.c.n] = strdup(key);
    d->u.c.v[d->u.c.n++] = val;
    return 1;
}
void *launch_data_dict_lookup(const void *dv, const char *key) {
    const ld_t *d = dv;
    if (!d || d->type != LD_DICT || !key) return 0;
    for (size_t i = 0; i < d->u.c.n; i++) if (!strcmp(d->u.c.k[i], key)) return d->u.c.v[i];
    return 0;
}
int launch_data_dict_remove(void *dv, const char *key) {
    ld_t *d = dv;
    if (!d || d->type != LD_DICT || !key) return 0;
    for (size_t i = 0; i < d->u.c.n; i++)
        if (!strcmp(d->u.c.k[i], key)) {
            launch_data_free(d->u.c.v[i]); free(d->u.c.k[i]);
            for (size_t j = i + 1; j < d->u.c.n; j++) { d->u.c.v[j - 1] = d->u.c.v[j]; d->u.c.k[j - 1] = d->u.c.k[j]; }
            d->u.c.n--;
            return 1;
        }
    return 0;
}
void launch_data_dict_iterate(const void *dv, void (*fn)(const void *val, const char *key, void *ctx), void *ctx) {
    const ld_t *d = dv;
    if (!d || d->type != LD_DICT || !fn) return;
    for (size_t i = 0; i < d->u.c.n; i++) fn(d->u.c.v[i], d->u.c.k[i], ctx);
}
size_t launch_data_dict_get_count(const void *dv) { const ld_t *d = dv; return d && d->type == LD_DICT ? d->u.c.n : 0; }
int launch_data_array_set_index(void *av, void *val, size_t idx) {
    ld_t *a = av;
    if (!a || a->type != LD_ARRAY || !val) return 0;
    while (a->u.c.n <= idx) {                   /* buraco: completa com nulos, como o liblaunch ao crescer */
        if (!grow(a, 0)) return 0;
        if (a->u.c.n == idx) break;
        a->u.c.v[a->u.c.n++] = 0;
    }
    if (idx < a->u.c.n) { launch_data_free(a->u.c.v[idx]); a->u.c.v[idx] = val; return 1; }
    a->u.c.v[a->u.c.n++] = val;
    return 1;
}
void *launch_data_array_get_index(const void *av, size_t idx) {
    const ld_t *a = av;
    return a && a->type == LD_ARRAY && idx < a->u.c.n ? a->u.c.v[idx] : 0;
}
size_t launch_data_array_get_count(const void *av) { const ld_t *a = av; return a && a->type == LD_ARRAY ? a->u.c.n : 0; }

#define NEW(T) ld_t *d = launch_data_alloc(T); if (!d) return 0
void *launch_data_new_fd(int fd) { NEW(LD_FD); d->u.fd = fd; return d; }
void *launch_data_new_machport(u32 p) { NEW(LD_MACHPORT); d->u.port = p; return d; }
void *launch_data_new_integer(i64 v) { NEW(LD_INTEGER); d->u.i = v; return d; }
void *launch_data_new_bool(int v) { NEW(LD_BOOL); d->u.b = !!v; return d; }
void *launch_data_new_real(double v) { NEW(LD_REAL); d->u.r = v; return d; }
void *launch_data_new_errno(int e) { NEW(LD_ERRNO); d->u.err = e; return d; }
void *launch_data_new_string(const char *s) {
    if (!s) return 0;
    NEW(LD_STRING);
    d->u.str.n = strlen(s);
    d->u.str.s = strdup(s);
    if (!d->u.str.s) { free(d); return 0; }
    return d;
}
void *launch_data_new_opaque(const void *p, size_t n) {
    NEW(LD_OPAQUE);
    d->u.op.p = calloc(1, n ? n : 1);
    if (!d->u.op.p) { free(d); return 0; }
    if (p && n) memcpy(d->u.op.p, p, n);
    d->u.op.n = n;
    return d;
}
#define SETTER(name, T, field, TY) int name(void *v, TY x) { ld_t *d = v; if (!d) return 0; d->type = T; d->u.field = x; return 1; }
SETTER(launch_data_set_fd, LD_FD, fd, int)
SETTER(launch_data_set_machport, LD_MACHPORT, port, u32)
SETTER(launch_data_set_integer, LD_INTEGER, i, i64)
SETTER(launch_data_set_bool, LD_BOOL, b, int)
SETTER(launch_data_set_real, LD_REAL, r, double)
SETTER(launch_data_set_errno, LD_ERRNO, err, int)
int launch_data_set_string(void *v, const char *s) {
    ld_t *d = v;
    if (!d || !s) return 0;
    char *c = strdup(s);
    if (!c) return 0;
    if (d->type == LD_STRING) free(d->u.str.s);
    d->type = LD_STRING; d->u.str.s = c; d->u.str.n = strlen(c);
    return 1;
}
int launch_data_set_opaque(void *v, const void *p, size_t n) {
    ld_t *d = v;
    if (!d) return 0;
    void *c = calloc(1, n ? n : 1);
    if (!c) return 0;
    if (p && n) memcpy(c, p, n);
    if (d->type == LD_OPAQUE) free(d->u.op.p);
    d->type = LD_OPAQUE; d->u.op.p = c; d->u.op.n = n;
    return 1;
}
int launch_data_get_fd(const void *v) { const ld_t *d = v; return d && d->type == LD_FD ? d->u.fd : -1; }
u32 launch_data_get_machport(const void *v) { const ld_t *d = v; return d && d->type == LD_MACHPORT ? d->u.port : 0; }
i64 launch_data_get_integer(const void *v) { const ld_t *d = v; return d && d->type == LD_INTEGER ? d->u.i : 0; }
int launch_data_get_bool(const void *v) { const ld_t *d = v; return d && d->type == LD_BOOL ? d->u.b : 0; }
double launch_data_get_real(const void *v) { const ld_t *d = v; return d && d->type == LD_REAL ? d->u.r : 0; }
const char *launch_data_get_string(const void *v) { const ld_t *d = v; return d && d->type == LD_STRING ? d->u.str.s : 0; }
void *launch_data_get_opaque(const void *v) { const ld_t *d = v; return d && d->type == LD_OPAQUE ? d->u.op.p : 0; }
size_t launch_data_get_opaque_size(const void *v) { const ld_t *d = v; return d && d->type == LD_OPAQUE ? d->u.op.n : 0; }
int launch_data_get_errno(const void *v) { const ld_t *d = v; return d && d->type == LD_ERRNO ? d->u.err : 0; }
void *launch_data_copy(const void *v) {
    const ld_t *s = v;
    if (!s) return 0;
    switch (s->type) {
    case LD_STRING: return launch_data_new_string(s->u.str.s);
    case LD_OPAQUE: return launch_data_new_opaque(s->u.op.p, s->u.op.n);
    case LD_DICT: case LD_ARRAY: {
        ld_t *d = launch_data_alloc(s->type);
        if (!d) return 0;
        for (size_t i = 0; i < s->u.c.n; i++) {
            void *c = s->u.c.v[i] ? launch_data_copy(s->u.c.v[i]) : 0;
            if (s->type == LD_DICT) launch_data_dict_insert(d, c, s->u.c.k[i]);
            else if (c) launch_data_array_set_index(d, c, i);
        }
        return d;
    }
    default: { ld_t *d = launch_data_alloc(s->type); if (d) d->u = s->u; return d; }
    }
}

/* ---- launch_msg: "CheckIn" devolve o dicionário do job (Label, MachServices com as portas recebidas pelo
 * bootstrap_check_in, ProgramArguments vazio não). Fora do launchd (sem XPC_SERVICE_NAME): erro ESRCH, como o macOS
 * responde a quem não é um job. Outros pedidos ("GetJobs", "SubmitJob", "RemoveJob"...) são do launchctl, que fala
 * o protocolo LC_* do mOS: EPERM, como o launchd da Apple responde a um processo comum sem privilégio. */
#define E_SRCH 3
#define E_PERM 1
#define E_INVAL 22
static ld_t *checkin_cache;
void *launch_msg(const void *req) {
    const ld_t *r = req;
    if (!r) { cx_errno = E_INVAL; return 0; }
    const char *what = r->type == LD_STRING ? r->u.str.s : 0;
    if (r->type == LD_DICT && r->u.c.n) what = r->u.c.k[0];   /* {"GetJob": "label"} e parecidos */
    if (!what) { cx_errno = E_INVAL; return 0; }
    const char *label = getenv("XPC_SERVICE_NAME");
    if (!strcmp(what, "CheckIn")) {
        if (!label || !*label) return launch_data_new_errno(E_SRCH);
        if (checkin_cache) return launch_data_copy(checkin_cache);
        ld_t *job = launch_data_alloc(LD_DICT);
        launch_data_dict_insert(job, launch_data_new_string(label), "Label");
        launch_data_dict_insert(job, launch_data_new_integer(30), "TimeOut");
        launch_data_dict_insert(job, launch_data_new_bool(1), "OnDemand");
        const char *ms = getenv("MOS_LAUNCHD_MACHSERVICES");
        if (ms && *ms) {
            ld_t *svcs = launch_data_alloc(LD_DICT);
            char name[256];
            while (*ms) {
                size_t n = 0;
                while (ms[n] && ms[n] != ':') n++;
                if (n && n < sizeof name) {
                    memcpy(name, ms, n); name[n] = 0;
                    u32 port = 0;
                    if (bootstrap_check_in(bootstrap_port, name, &port) == 0 && port)
                        launch_data_dict_insert(svcs, launch_data_new_machport(port), name);
                }
                ms += n;
                if (*ms == ':') ms++;
            }
            launch_data_dict_insert(job, svcs, "MachServices");
        }
        checkin_cache = job;                    /* o segundo CheckIn devolve as mesmas portas */
        return launch_data_copy(job);
    }
    if (!strcmp(what, "GetJob") && r->type == LD_DICT) {
        const ld_t *who = r->u.c.v[0];
        if (label && who && who->type == LD_STRING && !strcmp(who->u.str.s, label)) {
            ld_t *job = launch_data_alloc(LD_DICT);
            launch_data_dict_insert(job, launch_data_new_string(label), "Label");
            launch_data_dict_insert(job, launch_data_new_integer((i64)SYS0(SYS_GETPID)), "PID");
            return job;
        }
        return launch_data_new_errno(E_SRCH);
    }
    return launch_data_new_errno(E_PERM);
}
int launch_get_fd(void) { return -1; }          /* sem soquete de controle: o mOS fala com o launchd por Mach */

/* launch_activate_socket: o launchd do mOS não abre Sockets do plist; sem a chave no job, o macOS também dá ESRCH */
int launch_activate_socket(const char *name, int **fds, size_t *cnt) {
    if (!name || !fds || !cnt) return E_INVAL;
    *fds = 0; *cnt = 0;
    return getenv("XPC_SERVICE_NAME") ? 2 /* ENOENT: o job não tem esse soquete */ : E_SRCH;
}

/* ---- vproc: transações (o job não é encerrado por ociosidade enquanto há uma aberta) e standby */
static volatile int vp_transactions, vp_standby;
typedef struct { int dummy; } vproc_obj_t;
static vproc_obj_t vp_self = {0};
void *vproc_transaction_begin(void *vp) { (void)vp; __sync_fetch_and_add(&vp_transactions, 1); return &vp_self; }
void vproc_transaction_end(void *vp, void *t) { (void)vp; if (t && vp_transactions > 0) __sync_fetch_and_sub(&vp_transactions, 1); }
size_t vproc_transaction_count(void) { return (size_t)vp_transactions; }
void *vproc_standby_begin(void *vp) { (void)vp; __sync_fetch_and_add(&vp_standby, 1); return &vp_self; }
void vproc_standby_end(void *vp, void *t) { (void)vp; if (t && vp_standby > 0) __sync_fetch_and_sub(&vp_standby, 1); }
void *vproc_retain(void *vp) { return vp; }
void vproc_release(void *vp) { (void)vp; }
/* vproc_swap_integer: VPROC_GSK_IS_MANAGED (14) = está sob o launchd; VPROC_GSK_TRANSACTIONS_ENABLED (17); o resto
 * (limites globais do launchd) só root troca: só leitura com o valor de agora */
void *vproc_swap_integer(void *vp, int key, const i64 *in, i64 *out) {
    (void)vp;
    i64 v = 0;
    switch (key) {
    case 14: v = getenv("XPC_SERVICE_NAME") ? 1 : 0; break;
    case 17: v = 1; break;
    case 21: v = vp_transactions; break;
    default: v = 0; break;
    }
    if (out) *out = v;
    if (in && key != 17) return &vp_self;       /* erro (vproc_err_t não nulo): sem privilégio para trocar */
    return 0;
}
void *vproc_swap_complex(void *vp, int key, void *in, void **out) { (void)vp; (void)key; (void)in; if (out) *out = 0; return &vp_self; }
void *vproc_swap_string(void *vp, int key, const char *in, char **out) { (void)vp; (void)key; (void)in; if (out) *out = 0; return &vp_self; }
void *vproc_get_last_exit_status(int *st) { if (st) *st = 0; return &vp_self; }   /* sem histórico de saída exposto */

/* ================================================================ SPI do liblaunch (vproc_priv.h, bootstrap_priv.h)
 * Sobre o mesmo launchd do mOS: o protocolo LC_* (userland/svcproto.h, cx_launchd_cmd em svcclient.c) para
 * iniciar, listar e parar jobs, e o bootstrap Mach (mach.c) para os nomes. O que o launchd do mOS não tem
 * (subsets, sessões por usuário, encaminhamento de log, limites globais) devolve o erro documentado. */
int cx_launchd_cmd(unsigned op, const char *arg, char *out, unsigned cap);
int cx_launchd_submit(const char *label, const char *program);
int bootstrap_look_up(u32 bp, const char *name, u32 *port);
int kill(int pid, int sig);
void exit(int st);
void *malloc(size_t n);
long write(int fd, const void *b, size_t n);
long read(int fd, void *b, size_t n);
int snprintf(char *b, size_t n, const char *fmt, ...);
int vsnprintf(char *b, size_t n, const char *fmt, __builtin_va_list ap);
int strncmp(const char *a, const char *b, size_t n);
void *memset(void *d, int c, size_t n);
int reboot(int howto);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
#define LCQ_LIST 1u                             /* LC_LIST: "PID\tStatus\tLabel" por linha */
#define LCQ_START 4u                            /* LC_START: s1 = rótulo */
#define BS_NOT_PRIVILEGED 1100
#define BS_UNKNOWN_SERVICE 1102
#define BS_STATUS_ACTIVE 1
#define E_NOENT 2
#define E_NOTSUP 45

/* pid do job `label` na lista do launchd: >0 rodando, 0 carregado e parado, -1 não existe (ou launchd fora) */
static int lc_pid_of(const char *label) {
    if (!label) return -1;
    char *out = malloc(16384);
    if (!out) return -1;
    int found = -1;
    if (cx_launchd_cmd(LCQ_LIST, 0, out, 16384) == 0) {
        for (char *ln = out; *ln && found < 0;) {
            char *end = ln;
            while (*end && *end != '\n') end++;
            char *t1 = ln, *t2 = 0;
            while (t1 < end && *t1 != '\t') t1++;
            if (t1 < end) { t2 = t1 + 1; while (t2 < end && *t2 != '\t') t2++; }
            if (t2 && t2 < end) {
                const char *lab = t2 + 1;
                size_t n = (size_t)(end - lab);
                if (n == strlen(label) && !strncmp(lab, label, n)) {
                    found = 0;
                    for (char *p = ln; p < t1 && *p >= '0' && *p <= '9'; p++) found = found * 10 + (*p - '0');
                }
            }
            ln = *end ? end + 1 : end;
        }
    }
    free(out);
    return found;
}

/* ---- vproc privado: as mesmas contagens de cima */
static void *vp_clean_q, *vp_clean_ctx;
static void (*vp_clean_fn)(void *);
void _vproc_transaction_begin(void) { vproc_transaction_begin(0); }
size_t _vproc_transaction_count(void) { return vproc_transaction_count(); }
void _vproc_transaction_end(void) {
    vproc_transaction_end(0, &vp_self);
    if (vp_transactions == 0 && vp_clean_fn) {      /* ficou limpo: o callback de "saída limpa" */
        if (vp_clean_q) dispatch_async_f(vp_clean_q, vp_clean_ctx, vp_clean_fn);
        else vp_clean_fn(vp_clean_ctx);
    }
}
void _vproc_transaction_set_clean_callback(void *q, void *ctx, void (*fn)(void *)) { vp_clean_q = q; vp_clean_ctx = ctx; vp_clean_fn = fn; }
void _vproc_transactions_enable(void) {}            /* já ligadas: o mOS sempre conta (VPROC_GSK_TRANSACTIONS_ENABLED = 1) */
void _vproc_transaction_try_exit(int status) { if (vp_transactions == 0) exit(status); }
/* contagem de outro processo: o launchd do mOS não a guarda; só a do próprio processo */
void *_vproc_transaction_count_for_pid(int pid, int *count, int *condemned) {
    if (condemned) *condemned = 0;
    if (pid != (int)SYS0(SYS_GETPID)) { if (count) *count = 0; return &vp_self; }
    if (count) *count = vp_transactions;
    return 0;
}
void _vproc_standby_begin(void) { vproc_standby_begin(0); }
void _vproc_standby_end(void) { vproc_standby_end(0, &vp_self); }
size_t _vproc_standby_count(void) { return (size_t)vp_standby; }
/* sem prazo de standby no launchd do mOS (o job não é suspenso): 0 segundos = nenhum */
size_t _vproc_standby_timeout(void) { return 0; }
void *_vproc_get_last_exit_status(int *st) { return vproc_get_last_exit_status(st); }
/* o filho não precisa avisar o launchd do mOS depois do fork (ele acompanha o pid do job, não a árvore) */
void *_vproc_post_fork_ping(void) { return 0; }
int _vproc_pid_is_managed(int pid) {
    if (pid <= 0) return 0;
    if (pid == (int)SYS0(SYS_GETPID)) return getenv("XPC_SERVICE_NAME") != 0;
    char *out = malloc(16384);
    if (!out) return 0;
    int hit = 0;
    if (cx_launchd_cmd(LCQ_LIST, 0, out, 16384) == 0) {
        for (char *ln = out; *ln && !hit;) {
            int p = 0, digits = 0;
            char *q = ln;
            for (; *q >= '0' && *q <= '9'; q++, digits++) p = p * 10 + (*q - '0');
            if (digits && *q == '\t' && p == pid) hit = 1;
            while (*ln && *ln != '\n') ln++;
            if (*ln) ln++;
        }
    }
    free(out);
    return hit;
}
void *_vproc_send_signal_by_label(const char *label, int sig) {
    int pid = lc_pid_of(label);
    if (pid <= 0) return &vp_self;
    return kill(pid, sig) == 0 ? 0 : &vp_self;
}
/* kickstart: o launchd inicia o job; o pid sai da lista. Sem portas de observador no mOS. */
void *_vproc_kickstart_by_label(const char *label, int *out_pid, u32 *out_port, u32 *out_obsrvr, u64 flags) {
    (void)flags;
    if (out_port) *out_port = 0;
    if (out_obsrvr) *out_obsrvr = 0;
    if (out_pid) *out_pid = 0;
    if (!label || cx_launchd_cmd(LCQ_START, label, 0, 0) != 0) return &vp_self;
    int pid = lc_pid_of(label);
    if (out_pid) *out_pid = pid > 0 ? pid : 0;
    return 0;
}
/* vproc de um rótulo: o mOS só tem o objeto do próprio processo; um job que existe devolve ele */
void *vprocmgr_lookup_vproc(const char *label) { return lc_pid_of(label) >= 0 ? &vp_self : 0; }
/* subsets, mudança de sessão, console e o soquete de controle não existem no launchd do mOS */
void *_vproc_grab_subset(u32 bp, u32 *reqport, u32 *rcvright, void **outval, u32 **ports, unsigned *cnt) {
    (void)bp;
    if (reqport) *reqport = 0;
    if (rcvright) *rcvright = 0;
    if (outval) *outval = 0;
    if (ports) *ports = 0;
    if (cnt) *cnt = 0;
    return &vp_self;
}
void *_vprocmgr_move_subset_to_user(unsigned uid, const char *session, u64 flags) { (void)uid; (void)session; (void)flags; return &vp_self; }
void *_vprocmgr_switch_to_session(const char *session, u64 flags) { (void)session; (void)flags; return &vp_self; }
void *_vprocmgr_detach_from_console(u64 flags) { (void)flags; return &vp_self; }
void *_vprocmgr_getsocket(char *sockpath) { if (sockpath) sockpath[0] = 0; return &vp_self; }
void *_vprocmgr_log_drain(void *vp, void *mutex, void (*fn)(void *)) { (void)vp; (void)mutex; (void)fn; return &vp_self; }
void *_vprocmgr_log_forward(u32 mp, void *data, size_t len) { (void)mp; (void)data; (void)len; return &vp_self; }
/* a sessão já existe (a do login gráfico); init não tem o que criar */
void *_vprocmgr_init(const char *session) { (void)session; return 0; }
/* on-demand global: só root troca no launchd */
void *_vproc_set_global_on_demand(int state) { (void)state; return &vp_self; }
/* log do launchd: o mOS não tem o syslog dele; a linha vai para o stderr do job, como o StandardErrorPath */
void _vproc_logv(int pri, int err, const char *msg, __builtin_va_list ap) {
    char b[512];
    int n = vsnprintf(b, sizeof b - 2, msg ? msg : "", ap);
    if (n < 0) return;
    if ((size_t)n > sizeof b - 3) n = (int)sizeof b - 3;
    if (err) n += snprintf(b + n, sizeof b - 1 - (size_t)n, ": errno %d", err);
    if ((size_t)n > sizeof b - 2) n = (int)sizeof b - 2;
    b[n++] = '\n';
    (void)pri;
    write(2, b, (size_t)n);
}
void _vproc_log(int pri, const char *msg, ...) { __builtin_va_list ap; __builtin_va_start(ap, msg); _vproc_logv(pri, 0, msg, ap); __builtin_va_end(ap); }
void _vproc_log_error(int pri, const char *msg, ...) { __builtin_va_list ap; __builtin_va_start(ap, msg); _vproc_logv(pri, cx_errno, msg, ap); __builtin_va_end(ap); }
/* _spawn_via_launchd: submete um job sob demanda com o executável argv[0] e o inicia; devolve o pid */
int _spawn_via_launchd(const char *label, const char *const *argv, const void *attrs, int version) {
    (void)attrs; (void)version;
    if (!label || !argv || !argv[0]) { cx_errno = E_INVAL; return -1; }
    if (cx_launchd_submit(label, argv[0]) != 0 || cx_launchd_cmd(LCQ_START, label, 0, 0) != 0) { cx_errno = E_SRCH; return -1; }
    int pid = lc_pid_of(label);
    if (pid <= 0) { cx_errno = E_SRCH; return -1; }
    return pid;
}

/* ---- bootstrap privado */
int bootstrap_check_in2(u32 bp, const char *name, u32 *port, u64 flags) { (void)flags; return bootstrap_check_in(bp, name, port); }
int bootstrap_check_in3(u32 bp, const char *name, u32 *port, const u8 *instance, u64 flags) { (void)instance; (void)flags; return bootstrap_check_in(bp, name, port); }
int bootstrap_look_up3(u32 bp, const char *name, u32 *port, int pid, const u8 *instance, u64 flags) {
    (void)pid; (void)instance; (void)flags;
    return bootstrap_look_up(bp, name, port);
}
/* um namespace só (o do login): o do usuário é o mesmo */
int bootstrap_look_up_per_user(u32 bp, const char *name, unsigned uid, u32 *port) { (void)uid; return bootstrap_look_up(bp, name, port); }
int bootstrap_get_root(u32 bp, u32 *root) { if (!root) return BS_NOT_PRIVILEGED; *root = bp ? bp : bootstrap_port; return 0; }
int bootstrap_unprivileged(u32 bp, u32 *unpriv) { if (!unpriv) return BS_NOT_PRIVILEGED; *unpriv = bp ? bp : bootstrap_port; return 0; }
int bootstrap_init(void) { return bootstrap_port ? 0 : BS_NOT_PRIVILEGED; }
/* status de um nome: ativo se o bootstrap o resolve */
int bootstrap_status(u32 bp, const char *name, int *status) {
    u32 port = 0;
    if (!status) return BS_NOT_PRIVILEGED;
    if (bootstrap_look_up(bp, name, &port) != 0 || !port) { *status = 0; return BS_UNKNOWN_SERVICE; }
    *status = BS_STATUS_ACTIVE;
    return 0;
}
/* enumerar o namespace e os subsets é privilégio do launchd (o do mOS não exporta a tabela) */
int bootstrap_info(u32 bp, void **names, unsigned *ncnt, void **servers, unsigned *scnt, void **active, unsigned *acnt, u64 flags) {
    (void)bp; (void)flags;
    if (names) *names = 0; if (ncnt) *ncnt = 0;
    if (servers) *servers = 0; if (scnt) *scnt = 0;
    if (active) *active = 0; if (acnt) *acnt = 0;
    return BS_NOT_PRIVILEGED;
}
int bootstrap_lookup_children(u32 bp, u32 **children, void **names, void **props, unsigned *cnt) {
    (void)bp;
    if (children) *children = 0; if (names) *names = 0; if (props) *props = 0; if (cnt) *cnt = 0;
    return BS_NOT_PRIVILEGED;
}

/* ---- reboot pelo launchd: o mOS encaminha para reboot(2), que um processo comum não pode chamar (EPERM) */
void *reboot2(u64 flags) {
    (void)flags;
    return reboot(0) == 0 ? 0 : (void *)&vp_self;   /* não nulo = falhou */
}
int reboot3(u64 flags, ...) {
    (void)flags;
    return reboot(0) == 0 ? 0 : (cx_errno ? cx_errno : E_PERM);
}
int launch_userspace_reboot_with_purpose(int purpose) { (void)purpose; return reboot3(0); }

/* ---- launch_data_pack / unpack: o formato é desta lib (não o do launchd da Apple), mas segue o contrato:
 * a árvore vira bytes contíguos; os descritores vão em fd_where (quem manda os passa por SCM_RIGHTS) e o
 * valor no lugar guarda o índice. Cabeçalho por nó: tipo (u32) + tamanho/valor (u64). */
typedef struct { u8 *p; size_t n, cap; int *fds; size_t fdleft, nfds; int err; } ldpk_t;
static void pk_put(ldpk_t *k, const void *s, size_t n) {
    if (k->err) return;
    if (k->p && k->n + n > k->cap) { k->err = 1; return; }
    if (k->p) memcpy(k->p + k->n, s, n);
    k->n += n;
}
static void pk_u64(ldpk_t *k, u64 v) { pk_put(k, &v, 8); }
static void pk_node(ldpk_t *k, const ld_t *d, int depth) {
    if (depth > 64) { k->err = 1; return; }
    u32 t = d ? (u32)d->type : 0;
    pk_put(k, &t, 4);
    if (!d) return;
    switch (d->type) {
    case LD_DICT: case LD_ARRAY:
        pk_u64(k, d->u.c.n);
        for (size_t i = 0; i < d->u.c.n; i++) {
            if (d->type == LD_DICT) { size_t n = strlen(d->u.c.k[i]) + 1; pk_u64(k, n); pk_put(k, d->u.c.k[i], n); }
            pk_node(k, d->u.c.v[i], depth + 1);
        }
        break;
    case LD_STRING: pk_u64(k, d->u.str.n + 1); pk_put(k, d->u.str.s, d->u.str.n + 1); break;
    case LD_OPAQUE: pk_u64(k, d->u.op.n); pk_put(k, d->u.op.p, d->u.op.n); break;
    case LD_FD:
        if (k->fds) { if (!k->fdleft) { k->err = 1; return; } k->fds[k->nfds] = d->u.fd; k->fdleft--; }
        pk_u64(k, k->nfds++);
        break;
    case LD_INTEGER: pk_u64(k, (u64)d->u.i); break;
    case LD_REAL: { u64 v; memcpy(&v, &d->u.r, 8); pk_u64(k, v); break; }
    case LD_BOOL: pk_u64(k, (u64)d->u.b); break;
    case LD_ERRNO: pk_u64(k, (u64)(i64)d->u.err); break;
    case LD_MACHPORT: pk_u64(k, d->u.port); break;   /* o nome só vale no mesmo processo */
    default: k->err = 1;
    }
}
/* devolve o tamanho usado (0 = não coube / erro); fdslotsleft desconta os descritores gravados */
size_t launch_data_pack(void *d, void *where, size_t len, int *fd_where, size_t *fdslotsleft) {
    ldpk_t k = { where, 0, len, fd_where, fdslotsleft ? *fdslotsleft : 0, 0, 0 };
    if (!d) return 0;
    if (!where) { k.fds = 0; pk_node(&k, d, 0); return k.err ? 0 : k.n; }   /* só mede */
    pk_node(&k, d, 0);
    if (k.err) return 0;
    if (fdslotsleft) *fdslotsleft = k.fdleft;
    return k.n;
}
typedef struct { const u8 *p; size_t n, i; const int *fds; size_t nfds; int err; } ldup_t;
static int up_get(ldup_t *u, void *d, size_t n) {
    if (u->err || u->i + n > u->n) { u->err = 1; return 0; }
    memcpy(d, u->p + u->i, n);
    u->i += n;
    return 1;
}
static u64 up_u64(ldup_t *u) { u64 v = 0; up_get(u, &v, 8); return v; }
static ld_t *up_node(ldup_t *u, int depth) {
    u32 t = 0;
    if (depth > 64 || !up_get(u, &t, 4)) { u->err = 1; return 0; }
    if (!t) return 0;
    ld_t *d = launch_data_alloc((int)t);
    if (!d) { u->err = 1; return 0; }
    switch (t) {
    case LD_DICT: case LD_ARRAY: {
        u64 n = up_u64(u);
        for (u64 i = 0; i < n && !u->err; i++) {
            char *key = 0;
            if (t == LD_DICT) {
                u64 kl = up_u64(u);
                if (u->err || !kl || u->i + kl > u->n || u->p[u->i + kl - 1]) { u->err = 1; break; }
                key = strdup((const char *)u->p + u->i);
                u->i += kl;
            }
            ld_t *v = up_node(u, depth + 1);
            if (t == LD_DICT) { if (v && key) launch_data_dict_insert(d, v, key); else if (v) launch_data_free(v); free(key); }
            else if (v) launch_data_array_set_index(d, v, (size_t)i);
        }
        break;
    }
    case LD_STRING: {
        u64 n = up_u64(u);
        if (u->err || !n || u->i + n > u->n || u->p[u->i + n - 1]) { u->err = 1; break; }
        d->u.str.s = strdup((const char *)u->p + u->i);
        d->u.str.n = (size_t)n - 1;
        u->i += n;
        break;
    }
    case LD_OPAQUE: {
        u64 n = up_u64(u);
        if (u->err || u->i + n > u->n) { u->err = 1; break; }
        d->u.op.p = calloc(1, n ? n : 1);
        if (d->u.op.p && n) memcpy(d->u.op.p, u->p + u->i, n);
        d->u.op.n = (size_t)n;
        u->i += n;
        break;
    }
    case LD_FD: { u64 ix = up_u64(u); d->u.fd = u->fds && ix < u->nfds ? u->fds[ix] : -1; break; }
    case LD_INTEGER: d->u.i = (i64)up_u64(u); break;
    case LD_REAL: { u64 v = up_u64(u); memcpy(&d->u.r, &v, 8); break; }
    case LD_BOOL: d->u.b = up_u64(u) != 0; break;
    case LD_ERRNO: d->u.err = (int)(i64)up_u64(u); break;
    case LD_MACHPORT: d->u.port = (u32)up_u64(u); break;
    default: u->err = 1;
    }
    if (u->err) { launch_data_free(d); return 0; }
    return d;
}
/* data_offset avança para depois do nó lido (vários nós seguidos no mesmo buffer) */
void *launch_data_unpack(void *data, size_t size, int *fds, size_t nfds, size_t *data_offset, size_t *fdoffset) {
    size_t off = data_offset ? *data_offset : 0;
    if (!data || off >= size) return 0;
    ldup_t u = { (const u8 *)data, size, off, fds, nfds, 0 };
    ld_t *d = up_node(&u, 0);
    if (u.err || !d) return 0;
    if (data_offset) *data_offset = u.i;
    if (fdoffset) *fdoffset = nfds;
    return d;
}

/* ---- launchd_fdopen / msg_send / msg_recv: mensagens launch_data num par de descritores (soquete ou pipe),
 * cada uma com o tamanho (u64) na frente. Descritores dentro da mensagem não atravessam (sem SCM_RIGHTS aqui). */
typedef struct { int rfd, wfd; } launchc_t;
void *launchd_fdopen(int rfd, int wfd) {
    if (rfd < 0) return 0;
    launchc_t *l = calloc(1, sizeof *l);
    if (!l) return 0;
    l->rfd = rfd;
    l->wfd = wfd >= 0 ? wfd : rfd;
    return l;
}
int launchd_getfd(void *lh) { return lh ? ((launchc_t *)lh)->rfd : -1; }
void launchd_close(void *lh, int (*closefn)(int)) {
    launchc_t *l = lh;
    if (!l) return;
    if (closefn) { closefn(l->rfd); if (l->wfd != l->rfd) closefn(l->wfd); }
    free(l);
}
static int io_all(int fd, void *b, size_t n, int wr) {
    for (size_t k = 0; k < n;) {
        long r = wr ? write(fd, (u8 *)b + k, n - k) : read(fd, (u8 *)b + k, n - k);
        if (r <= 0) return -1;
        k += (size_t)r;
    }
    return 0;
}
int launchd_msg_send(void *lh, void *d) {
    launchc_t *l = lh;
    if (!l || !d) { cx_errno = E_INVAL; return -1; }
    size_t n = launch_data_pack(d, 0, 0, 0, 0);
    if (!n) { cx_errno = E_INVAL; return -1; }
    u8 *b = malloc(n + 8);
    if (!b) return -1;
    u64 len = n;
    memcpy(b, &len, 8);
    if (launch_data_pack(d, b + 8, n, 0, 0) != n || io_all(l->wfd, b, n + 8, 1) != 0) { free(b); cx_errno = E_INVAL; return -1; }
    free(b);
    return 0;
}
/* lê uma mensagem (bloqueia) e entrega ao callback; quem recebe libera o launch_data */
int launchd_msg_recv(void *lh, void (*cb)(void *d, void *ctx), void *ctx) {
    launchc_t *l = lh;
    if (!l || !cb) { cx_errno = E_INVAL; return -1; }
    u64 len = 0;
    if (io_all(l->rfd, &len, 8, 0) != 0 || !len || len > (64u << 20)) { cx_errno = E_INVAL; return -1; }
    u8 *b = malloc((size_t)len);
    if (!b) return -1;
    if (io_all(l->rfd, b, (size_t)len, 0) != 0) { free(b); return -1; }
    void *d = launch_data_unpack(b, (size_t)len, 0, 0, 0, 0);
    free(b);
    if (!d) { cx_errno = E_INVAL; return -1; }
    cb(d, ctx);
    return 0;
}
