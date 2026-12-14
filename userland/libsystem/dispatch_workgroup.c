/*
 * mOS libSystem — os_workgroup e os_eventlink (os/workgroup_*.h do SDK: nomes, assinaturas, tamanhos e assinaturas
 * mágicas; SPI de workgroup_private.h / eventlink_private.h do libdispatch, Apache 2.0). Implementação própria.
 *
 * Workgroup: o macOS usa o grupo para dizer ao escalonador quais threads trabalham juntas por um prazo. O
 * escalonador do mOS não tem esse agrupamento; o que fica de verdade é o contrato observável:
 *   - join/leave por thread (uma thread num grupo por vez: EALREADY; grupo cancelado: EINVAL), com token;
 *   - arena de trabalho com índice por thread (0..max_workers-1), só trocável sem ninguém dentro (EBUSY);
 *   - cancelamento, testcancel, max_parallel_threads (os núcleos);
 *   - intervalo (start/update/finish) com as regras de ordem e prazo; a telemetria pedida volta zerada;
 *   - copy_port/create_with_port dentro do processo (a porta leva ao mesmo grupo). Uma porta de outro processo não
 *     é reconhecida: o grupo criado a partir dela é novo e independente.
 * Eventlink: o par de sinal/espera dentro do processo, sobre futex; as variantes de porta (entre processos) pedem o
 * eventlink do kernel do XNU, que o mOS não tem: NULL / ENOTSUP.
 * Os objetos usam o isa OS_os_workgroup* / OS_os_eventlink e a contagem do dispatch.c (dispatch_retain/release).
 * Não compilado nem rodado nesta onda; só conferido por leitura.
 */
#include "dispatch_plat.h"

#define WG_EPERM 1
#define WG_EBUSY 16
#define WG_EINVAL 22
#define WG_EALREADY 37
#define WG_ENOTSUP 45
#define WG_ETIMEDOUT 60
#define WG_ECANCELED 89
int *__error(void);
/* o isa de cada objeto é a classe do macOS (swiftobjc.c): OS_os_workgroup e as subclasses de intervalo e paralelo, e
 * OS_os_eventlink. O Swift e o ObjC fazem cast e isKindOfClass: por elas. */
extern char OS_os_workgroup_c[] __asm__("OBJC_CLASS_$_OS_os_workgroup");
extern char OS_os_workgroup_interval_c[] __asm__("OBJC_CLASS_$_OS_os_workgroup_interval");
extern char OS_os_workgroup_parallel_c[] __asm__("OBJC_CLASS_$_OS_os_workgroup_parallel");
extern char OS_os_eventlink_c[] __asm__("OBJC_CLASS_$_OS_os_eventlink");
int snprintf(char *b, size_t n, const char *fmt, ...);

/* assinaturas mágicas e tamanhos (workgroup_base.h) */
#define ATTR_SIG_DEFAULT 0x2FA863B4u
#define ATTR_SIG_EMPTY 0x2FA863C4u
#define IDATA_SIG 0x52A74C4Du
#define TOKEN_SIG 0x4A4F494Eu                       /* própria: token preenchido por um join */
#define OS_CLOCK_MACH_ABSOLUTE_TIME 32
enum { WGK = 42, ELK = 43 };                        /* tipos próprios no dp_obj_t */
enum { WG_DEFAULT = 1, WG_PARALLEL = 2, WG_INTERVAL = 3 };

/* os_workgroup_attr_s (4 + 60 bytes): sig e, nos bytes opacos, as escolhas das funções attr_set_* */
typedef struct { u32 sig; u32 flags, interval_type, telemetry, set; u8 pad[44]; } wg_attr_t;
/* os_workgroup_interval_data_s (4 + 56) */
typedef struct { u32 sig; u32 flags, complexity, pad0; void *telemetry; size_t telemetry_size; u8 pad[24]; } wg_idata_t;
/* os_workgroup_join_token_s (4 + 36 no x86_64; 4 + 28 no arm64): cabe sig + ponteiro + tid + índice */
typedef struct { u32 sig; u32 tid; void *wg; u32 index; } wg_token_t;

typedef struct {
    dp_obj_t h;
    char name[64];
    int type;
    unsigned clock;
    u32 flags, interval_type, telemetry;
    u64 workload_hash;
    dp_lock_t lock;
    volatile int canceled;
    int joined;
    u32 next_index;
    void *arena;
    u32 max_workers;
    void (*arena_dtor)(void *);
    unsigned port;
    int started;                                    /* intervalo em curso */
    u64 start, deadline;
} wg_t;

static int is_wg(void *p) { return p && cx_dispatch_is_obj(p) && ((dp_obj_t *)p)->kind == WGK; }

/* ------------------------------------------------------------------ quem está em qual grupo */
#define MB_SLOTS 512
static struct { volatile int tid; wg_t *wg; u32 index; } mb_tab[MB_SLOTS];
static int mb_slot(int tid, int make) {
    unsigned h = (unsigned)tid * 2654435761u % MB_SLOTS;
    for (int n = 0; n < MB_SLOTS; n++, h = (h + 1) % MB_SLOTS) {
        if (mb_tab[h].tid == tid) return (int)h;
        if (mb_tab[h].tid == 0) {
            if (!make) return -1;
            if (__sync_bool_compare_and_swap(&mb_tab[h].tid, 0, tid) || mb_tab[h].tid == tid) return (int)h;
        }
    }
    return -1;
}
static wg_t *mb_current(void) { int i = mb_slot(dp_tid(), 0); return i >= 0 ? mb_tab[i].wg : 0; }

/* ------------------------------------------------------------------ portas do processo -> grupo */
#define PT_SLOTS 64
static struct { unsigned port; wg_t *wg; } pt_tab[PT_SLOTS];
static dp_lock_t pt_lock;
static wg_t *pt_find(unsigned port) {
    wg_t *r = 0;
    dp_lock(&pt_lock);
    for (int i = 0; i < PT_SLOTS; i++) if (pt_tab[i].port == port && pt_tab[i].wg) { r = pt_tab[i].wg; break; }
    dp_unlock(&pt_lock);
    return r;
}
static void pt_drop(wg_t *w) {
    dp_lock(&pt_lock);
    for (int i = 0; i < PT_SLOTS; i++) if (pt_tab[i].wg == w) { pt_tab[i].wg = 0; pt_tab[i].port = 0; }
    dp_unlock(&pt_lock);
}

/* ------------------------------------------------------------------ criação */
static void wg_dispose(dp_obj_t *o) {
    wg_t *w = (wg_t *)o;
    pt_drop(w);
    if (w->arena && w->arena_dtor) w->arena_dtor(w->arena);
}
/* attr NULL = padrão; um attr com assinatura desconhecida (não inicializado) é recusado como no macOS */
static int attr_ok(const void *a) {
    if (!a) return 1;
    u32 s = ((const wg_attr_t *)a)->sig;
    return s == ATTR_SIG_DEFAULT || s == ATTR_SIG_EMPTY;
}
static wg_t *wg_new(const char *name, int type, unsigned clock, const void *attr) {
    if (!attr_ok(attr)) { *__error() = WG_EINVAL; return 0; }
    wg_t *w = calloc(1, sizeof *w);
    if (!w) return 0;
    dp_obj_init(w, type == WG_INTERVAL ? OS_os_workgroup_interval_c : type == WG_PARALLEL ? OS_os_workgroup_parallel_c
                 : OS_os_workgroup_c, WGK, wg_dispose);
    if (name) { size_t n = strlen(name); if (n >= sizeof w->name) n = sizeof w->name - 1; memcpy(w->name, name, n); }
    w->type = type;
    w->clock = clock;
    if (attr) {
        const wg_attr_t *a = attr;
        if (a->set & 1) w->flags = a->flags;
        if (a->set & 2) w->interval_type = a->interval_type;
        if (a->set & 4) w->telemetry = a->telemetry;
    }
    return w;
}
static u64 name_hash(const char *s) {
    u64 h = 1469598103934665603ull;
    while (s && *s) { h ^= (u8)*s++; h *= 1099511628211ull; }
    return h;
}
void *os_workgroup_create(const char *name, const void *attr) { return wg_new(name, WG_DEFAULT, 0, attr); }
void *os_workgroup_parallel_create(const char *name, const void *attr) { return wg_new(name, WG_PARALLEL, 0, attr); }
void *os_workgroup_interval_create(const char *name, unsigned clock, const void *attr) {
    if (clock != OS_CLOCK_MACH_ABSOLUTE_TIME) { *__error() = WG_EINVAL; return 0; }   /* o único relógio aceito */
    return wg_new(name, WG_INTERVAL, clock, attr);
}
/* workload id: identifica o tipo de carga para a política do sistema; aqui fica guardado (hash) no grupo */
void *os_workgroup_create_with_workload_id(const char *name, const char *workload_id, const void *attr) {
    wg_t *w = wg_new(name, WG_DEFAULT, 0, attr);
    if (w) w->workload_hash = name_hash(workload_id);
    return w;
}
void *os_workgroup_interval_create_with_workload_id(const char *name, const char *workload_id, unsigned clock, const void *attr) {
    wg_t *w = os_workgroup_interval_create(name, clock, attr);
    if (w) w->workload_hash = name_hash(workload_id);
    return w;
}
/* cópia: mesmo tipo e relógio, estado próprio (sem membros nem arena), como o create_with_workgroup do macOS */
void *os_workgroup_create_with_workgroup(const char *name, void *wg) {
    if (!is_wg(wg)) { *__error() = WG_EINVAL; return 0; }
    wg_t *o = wg;
    wg_t *w = wg_new(name, o->type, o->clock, 0);
    if (w) { w->flags = o->flags; w->interval_type = o->interval_type; w->workload_hash = o->workload_hash; }
    return w;
}
void *os_workgroup_create_with_workload_id_and_workgroup(const char *name, const char *workload_id, void *wg) {
    wg_t *w = os_workgroup_create_with_workgroup(name, wg);
    if (w) w->workload_hash = name_hash(workload_id);
    return w;
}
/* a porta de um grupo deste processo devolve um grupo novo com as mesmas propriedades; de outro processo o mOS não
 * tem como saber o tipo, e o grupo novo é um grupo padrão */
void *os_workgroup_create_with_port(const char *name, unsigned port) {
    if (!port || port == ~0u) { *__error() = WG_EINVAL; return 0; }
    wg_t *o = pt_find(port);
    if (o) return os_workgroup_create_with_workgroup(name, o);
    return wg_new(name, WG_DEFAULT, 0, 0);
}
void *os_workgroup_create_with_workload_id_and_port(const char *name, const char *workload_id, unsigned port) {
    wg_t *w = os_workgroup_create_with_port(name, port);
    if (w) w->workload_hash = name_hash(workload_id);
    return w;
}

#ifdef MOS_HOST_TEST
static int wg_make_port(unsigned *p) { *p = 0; return WG_ENOTSUP; }
#else
extern unsigned mach_task_self_;
int mach_port_allocate(unsigned task, unsigned right, unsigned *name);
int mach_port_insert_right(unsigned task, unsigned name, unsigned poly, unsigned type);
int mach_port_mod_refs(unsigned task, unsigned name, int right, int delta);
static int wg_make_port(unsigned *p) {
    unsigned n = 0;
    if (mach_port_allocate(mach_task_self_, 1 /* RECEIVE */, &n) != 0 || !n) return WG_ENOTSUP;
    if (mach_port_insert_right(mach_task_self_, n, n, 20 /* MAKE_SEND */) != 0) { mach_port_mod_refs(mach_task_self_, n, 1, -1); return WG_ENOTSUP; }
    *p = n;
    return 0;
}
#endif
/* direito de envio para uma porta que representa o grupo neste processo */
int os_workgroup_copy_port(void *wg, unsigned *port_out) {
    if (port_out) *port_out = 0;
    if (!is_wg(wg) || !port_out) return WG_EINVAL;
    wg_t *w = wg;
    if (w->canceled) return WG_EINVAL;
    dp_lock(&w->lock);
    int r = 0;
    if (!w->port) {
        r = wg_make_port(&w->port);
        if (!r) {
            dp_lock(&pt_lock);
            int i;
            for (i = 0; i < PT_SLOTS && pt_tab[i].wg; i++) {}
            if (i < PT_SLOTS) { pt_tab[i].port = w->port; pt_tab[i].wg = w; }
            dp_unlock(&pt_lock);
        }
    }
    dp_unlock(&w->lock);
    if (r) return r;
#ifndef MOS_HOST_TEST
    mach_port_mod_refs(mach_task_self_, w->port, 0 /* SEND */, 1);   /* um direito a mais para quem pediu */
#endif
    *port_out = w->port;
    return 0;
}

/* ------------------------------------------------------------------ atributos e dados de intervalo */
int os_workgroup_attr_set_flags(void *attr, u32 flags) {
    wg_attr_t *a = attr;
    if (!a || !attr_ok(a)) return WG_EINVAL;
    a->flags = flags; a->set |= 1;
    return 0;
}
int os_workgroup_attr_set_interval_type(void *attr, u32 type) {
    wg_attr_t *a = attr;
    if (!a || !attr_ok(a)) return WG_EINVAL;
    a->interval_type = type; a->set |= 2;
    return 0;
}
int os_workgroup_attr_set_telemetry_flavor(void *attr, u32 flavor) {
    wg_attr_t *a = attr;
    if (!a || !attr_ok(a)) return WG_EINVAL;
    a->telemetry = flavor; a->set |= 4;
    return 0;
}
int os_workgroup_interval_data_set_flags(void *data, u32 flags) {
    wg_idata_t *d = data;
    if (!d || d->sig != IDATA_SIG) return WG_EINVAL;
    d->flags = flags;
    return 0;
}
int os_workgroup_interval_data_set_complexity(void *data, u32 complexity) {
    wg_idata_t *d = data;
    if (!d || d->sig != IDATA_SIG) return WG_EINVAL;
    d->complexity = complexity;
    return 0;
}
/* onde escrever a telemetria do intervalo: o mOS não mede (ciclos, instruções); o finish devolve a estrutura zerada */
int os_workgroup_interval_data_set_telemetry(void *data, void *telemetry, size_t size) {
    wg_idata_t *d = data;
    if (!d || d->sig != IDATA_SIG || (size && !telemetry)) return WG_EINVAL;
    d->telemetry = telemetry; d->telemetry_size = size;
    return 0;
}

/* ------------------------------------------------------------------ membros */
int os_workgroup_join(void *wg, void *token_out) {
    wg_t *w = wg;
    wg_token_t *t = token_out;
    if (!is_wg(w) || !t) return WG_EINVAL;
    if (w->canceled) return WG_EINVAL;
    int tid = dp_tid();
    int i = mb_slot(tid, 1);
    if (i < 0) return WG_EINVAL;
    if (mb_tab[i].wg) return WG_EALREADY;           /* a thread já está num grupo (este ou outro) */
    dp_lock(&w->lock);
    if (w->canceled) { dp_unlock(&w->lock); return WG_EINVAL; }
    w->joined++;
    u32 idx = w->next_index++;
    dp_unlock(&w->lock);
    cx_dispatch_retain(w);
    mb_tab[i].index = idx;
    mb_tab[i].wg = w;
    t->sig = TOKEN_SIG; t->tid = (u32)tid; t->wg = w; t->index = idx;
    return 0;
}
/* sair com o token do mesmo join, na mesma thread; uso errado é bug do cliente, como no macOS */
void os_workgroup_leave(void *wg, void *token) {
    wg_t *w = wg;
    wg_token_t *t = token;
    if (!is_wg(w) || !t || t->sig != TOKEN_SIG || t->wg != w || (int)t->tid != dp_tid()) {
        dp_write_err("BUG IN CLIENT OF LIBDISPATCH: os_workgroup_leave com token inválido ou de outra thread\n");
        abort();
    }
    int i = mb_slot(dp_tid(), 0);
    if (i >= 0 && mb_tab[i].wg == w) mb_tab[i].wg = 0;
    dp_lock(&w->lock);
    w->joined--;
    if (!w->joined) w->next_index = 0;
    dp_unlock(&w->lock);
    t->sig = 0;
    cx_dispatch_release(w);
}
int os_workgroup_set_working_arena(void *wg, void *arena, u32 max_workers, void (*destructor)(void *)) {
    wg_t *w = wg;
    if (!is_wg(w)) return WG_EINVAL;
    dp_lock(&w->lock);
    if (w->joined) { dp_unlock(&w->lock); return WG_EBUSY; }
    void *old = w->arena;
    void (*od)(void *) = w->arena_dtor;
    w->arena = arena; w->max_workers = max_workers; w->arena_dtor = destructor;
    dp_unlock(&w->lock);
    if (old && od) od(old);
    return 0;
}
/* a arena e o índice desta thread (só para membro do grupo; índice fora de max_workers não vale) */
void *os_workgroup_get_working_arena(void *wg, u32 *index_out) {
    wg_t *w = wg;
    if (index_out) *index_out = 0;
    if (!is_wg(w) || mb_current() != w) return 0;
    int i = mb_slot(dp_tid(), 0);
    u32 idx = i >= 0 ? mb_tab[i].index : 0;
    if (w->max_workers && idx >= w->max_workers) return 0;    /* mais threads que a arena comporta */
    if (index_out) *index_out = idx;
    return w->arena;
}
void os_workgroup_cancel(void *wg) { if (is_wg(wg)) ((wg_t *)wg)->canceled = 1; }
_Bool os_workgroup_testcancel(void *wg) { return is_wg(wg) && ((wg_t *)wg)->canceled; }
int os_workgroup_max_parallel_threads(void *wg, void *attr) { (void)attr; return is_wg(wg) ? dp_ncpu() : 0; }

/* ------------------------------------------------------------------ intervalo */
/* start/update/finish valem para grupo de intervalo, chamados por um membro; prazo antes do início é EINVAL */
static int iv_check(wg_t *w) {
    if (!is_wg(w) || w->type != WG_INTERVAL) return WG_EINVAL;
    if (mb_current() != w) return WG_EPERM;
    return 0;
}
int os_workgroup_interval_start(void *wg, u64 start, u64 deadline, void *data) {
    wg_t *w = wg;
    int r = iv_check(w);
    if (r) return r;
    if (data && ((wg_idata_t *)data)->sig != IDATA_SIG) return WG_EINVAL;
    if (deadline < start) return WG_EINVAL;
    dp_lock(&w->lock);
    if (w->canceled) r = WG_ECANCELED;
    else if (w->started) r = WG_EINVAL;
    else { w->started = 1; w->start = start; w->deadline = deadline; }
    dp_unlock(&w->lock);
    return r;
}
int os_workgroup_interval_update(void *wg, u64 deadline, void *data) {
    wg_t *w = wg;
    int r = iv_check(w);
    if (r) return r;
    if (data && ((wg_idata_t *)data)->sig != IDATA_SIG) return WG_EINVAL;
    dp_lock(&w->lock);
    if (!w->started || deadline < w->start) r = WG_EINVAL;
    else w->deadline = deadline;
    dp_unlock(&w->lock);
    return r;
}
int os_workgroup_interval_finish(void *wg, void *data) {
    wg_t *w = wg;
    int r = iv_check(w);
    if (r) return r;
    wg_idata_t *d = data;
    if (d && d->sig != IDATA_SIG) return WG_EINVAL;
    dp_lock(&w->lock);
    if (!w->started) r = WG_EINVAL;
    else w->started = 0;
    dp_unlock(&w->lock);
    if (!r && d && d->telemetry && d->telemetry_size) memset(d->telemetry, 0, d->telemetry_size);
    return r;
}
/* o grupo de intervalo em que a thread atual está, com uma referência; NULL se não houver */
void *os_workgroup_interval_copy_current_4AudioToolbox(void) {
    wg_t *w = mb_current();
    if (!w || w->type != WG_INTERVAL) return 0;
    cx_dispatch_retain(w);
    return w;
}

/* ================================================================== os_eventlink */
typedef struct {
    dp_obj_t h;
    char name[64];
    dp_lock_t lock;
    volatile int seq;                               /* muda a cada sinal: a palavra do futex */
    u64 pending;                                    /* sinais ainda não consumidos */
    u64 gen;                                        /* muda a cada consumo */
    int active, canceled, assoc_tid;
} el_t;
static int is_el(void *p) { return p && cx_dispatch_is_obj(p) && ((dp_obj_t *)p)->kind == ELK; }
void *os_eventlink_create(const char *name) {
    el_t *e = calloc(1, sizeof *e);
    if (!e) return 0;
    dp_obj_init(e, OS_os_eventlink_c, ELK, 0);
    if (name) { size_t n = strlen(name); if (n >= sizeof e->name) n = sizeof e->name - 1; memcpy(e->name, name, n); }
    return e;
}
/* entre processos: o eventlink do XNU (mach_eventlink) não existe no kernel do mOS */
void *os_eventlink_create_with_port(const char *name, unsigned port) { (void)name; (void)port; *__error() = WG_ENOTSUP; return 0; }
void *os_eventlink_create_remote_with_eventlink(const char *name, void *el) { (void)name; (void)el; *__error() = WG_ENOTSUP; return 0; }
int os_eventlink_extract_remote_port(void *el, unsigned *port_out) {
    if (port_out) *port_out = 0;
    return is_el(el) ? WG_ENOTSUP : WG_EINVAL;
}
int os_eventlink_activate(void *p) {
    el_t *e = p;
    if (!is_el(e)) return WG_EINVAL;
    if (e->canceled) return WG_ECANCELED;
    if (e->active) return WG_EINVAL;
    e->active = 1;
    return 0;
}
/* associa a thread atual (a que vai esperar); uma por vez */
int os_eventlink_associate(void *p, u32 options) {
    el_t *e = p;
    (void)options;
    if (!is_el(e)) return WG_EINVAL;
    if (e->canceled) return WG_ECANCELED;
    if (!e->active) return WG_EINVAL;
    if (!__sync_bool_compare_and_swap(&e->assoc_tid, 0, dp_tid())) return WG_EALREADY;
    return 0;
}
int os_eventlink_disassociate(void *p) {
    el_t *e = p;
    if (!is_el(e)) return WG_EINVAL;
    if (e->assoc_tid != dp_tid()) return WG_EINVAL;
    e->assoc_tid = 0;
    return 0;
}
void os_eventlink_cancel(void *p) {
    el_t *e = p;
    if (!is_el(e)) return;
    e->canceled = 1;
    __sync_fetch_and_add(&e->seq, 1);
    dp_wake(&e->seq, 0x7fffffff);
}
int os_eventlink_signal(void *p) {
    el_t *e = p;
    if (!is_el(e)) return WG_EINVAL;
    if (e->canceled) return WG_ECANCELED;
    if (!e->active) return WG_EINVAL;
    dp_lock(&e->lock);
    e->pending++;
    dp_unlock(&e->lock);
    __sync_fetch_and_add(&e->seq, 1);
    dp_wake(&e->seq, 0x7fffffff);
    return 0;
}
/* espera até haver sinal; consome todos os pendentes e diz quantos. deadline em ns do relógio absoluto (no mOS o
 * mach_absolute_time conta ns), ~0 = sem prazo */
/* own: quem chama acabou de pôr um sinal (signal_and_wait) que é para a outra ponta e não conta para ele, enquanto
 * ninguém o consumir (gen igual a own_gen) */
static int el_wait2(el_t *e, u64 deadline, u64 *count_out, int own, u64 own_gen) {
    if (count_out) *count_out = 0;
    if (!is_el(e)) return WG_EINVAL;
    if (!e->active) return WG_EINVAL;
    for (;;) {
        if (e->canceled) return WG_ECANCELED;
        int s = e->seq;
        dp_lock(&e->lock);
        u64 mine = own && e->gen == own_gen && e->pending ? 1 : 0;
        u64 n = e->pending - mine;
        if (n) { e->pending = mine; e->gen++; }
        dp_unlock(&e->lock);
        if (n) { if (count_out) *count_out = n; return 0; }
        long ms = -1;
        if (deadline != ~0ull) {
            u64 now = dp_now_ns();
            if (now >= deadline) return WG_ETIMEDOUT;
            u64 left = (deadline - now + 999999ull) / 1000000ull;
            ms = left > 0x7fffffffull ? 0x7fffffffL : (long)left;
        }
        dp_wait(&e->seq, s, ms);
    }
}
static int el_wait(el_t *e, u64 deadline, u64 *count_out) { return el_wait2(e, deadline, count_out, 0, 0); }
/* sinal para a outra ponta e espera pelo dela */
static int el_signal_wait(el_t *e, u64 deadline, u64 *count_out) {
    if (count_out) *count_out = 0;
    if (!is_el(e)) return WG_EINVAL;
    if (e->canceled) return WG_ECANCELED;
    if (!e->active) return WG_EINVAL;
    dp_lock(&e->lock);
    e->pending++;
    u64 g = e->gen;
    dp_unlock(&e->lock);
    __sync_fetch_and_add(&e->seq, 1);
    dp_wake(&e->seq, 0x7fffffff);
    return el_wait2(e, deadline, count_out, 1, g);
}
static int el_deadline(unsigned clock, u64 timeout, u64 *out) {
    if (clock != OS_CLOCK_MACH_ABSOLUTE_TIME) return WG_EINVAL;
    *out = timeout;
    return 0;
}
int os_eventlink_wait(void *e, u64 *count_out) { return el_wait(e, ~0ull, count_out); }
int os_eventlink_wait_until(void *e, unsigned clock, u64 timeout, u64 *count_out) {
    u64 d;
    int r = el_deadline(clock, timeout, &d);
    if (r) { if (count_out) *count_out = 0; return r; }
    return el_wait(e, d, count_out);
}
int os_eventlink_signal_and_wait(void *e, u64 *count_out) { return el_signal_wait(e, ~0ull, count_out); }
int os_eventlink_signal_and_wait_until(void *e, unsigned clock, u64 timeout, u64 *count_out) {
    u64 d;
    int r = el_deadline(clock, timeout, &d);
    if (r) { if (count_out) *count_out = 0; return r; }
    return el_signal_wait(e, d, count_out);
}
