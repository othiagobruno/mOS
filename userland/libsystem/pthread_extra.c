/*
 * mOS libSystem — libsystem_pthread: os nomes públicos que faltavam (atributos, prioceiling, pshared do rwlock,
 * criação suspensa, introspecção), a codificação de QoS do pthread_priority_t (qos_private.h), a dependência
 * pthread_dependency_* e o caminho do ___chkstk_darwin com o nome antigo.
 *
 * O mutex do mOS (extra.c) é um futex com um só protocolo e uma só política. Os getters de protocolo/política
 * devolvem o que esse mutex de fato faz (PTHREAD_PRIO_NONE, FIRSTFIT); o pthread_mutexattr_t de 16 bytes já usa
 * o opaque todo para tipo e pshared.
 */
#include "sys.h"

typedef unsigned long pthread_t;
void *pthread_self(void);
int pthread_create(pthread_t *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_attr_getstack(const void *a, void **addr, size_t *s);
int pthread_attr_setstack(void *a, void *addr, size_t s);
int pthread_attr_getstacksize(const void *a, size_t *s);
int pthread_cond_broadcast(void *c);
void *pthread_getspecific(unsigned long k);
int pthread_setspecific(unsigned long k, const void *v);
int pthread_main_np(void);
u32 pthread_mach_thread_np(pthread_t t);
void *pthread_get_stackaddr_np(void *t);
size_t pthread_get_stacksize_np(void *t);
int pthread_set_qos_class_self_np(unsigned q, int r);
int pthread_equal(void *a, void *b);
long cx_pthread_tid(void *t);
int cx_futex_wait(volatile int *w, int expected, long ms);
int cx_futex_wake(volatile int *w, int n);
int sched_yield(void);
long sysconf(int name);
void *malloc(size_t n);
void free(void *p);
u32 mach_task_self(void);
int task_threads(u32 task, u32 **list, u32 *count);
int vm_deallocate(u32 task, unsigned long addr, unsigned long size);
int mach_port_deallocate(u32 task, u32 name);
int thread_suspend(u32 t);

#define EINVAL_ 22
#define ENOTSUP_ 45
#define EPERM_ 1

/* ================================================================ pthread_attr_t */
/* o mOS não guarda escopo nem herança no atributo (pthread_attr_setscope/setinheritsched, darwin.c): toda thread é de
 * escopo de sistema e herda o escalonamento, os mesmos padrões do macOS */
int pthread_attr_getscope(const void *a, int *s) { if (!a || !s) return EINVAL_; *s = 1; return 0; }           /* PTHREAD_SCOPE_SYSTEM */
int pthread_attr_getinheritsched(const void *a, int *i) { if (!a || !i) return EINVAL_; *i = 1; return 0; }    /* PTHREAD_INHERIT_SCHED */
int pthread_attr_getstackaddr(const void *a, void **addr) {
    size_t s = 0;
    if (!a || !addr) return EINVAL_;
    return pthread_attr_getstack(a, addr, &s);
}
int pthread_attr_setstackaddr(void *a, void *addr) {
    size_t s = 0;
    if (!a) return EINVAL_;
    pthread_attr_getstacksize(a, &s);
    return pthread_attr_setstack(a, addr, s);
}
/* sem QoS no atributo (pthread_attr_set_qos_class_np não guarda): a thread nasce com a classe não especificada */
int pthread_attr_get_qos_class_np(const void *a, unsigned *q, int *rel) {
    if (!a) return EINVAL_;
    if (q) *q = 0;            /* QOS_CLASS_UNSPECIFIED */
    if (rel) *rel = 0;
    return 0;
}
/* limite de CPU por thread (Mach): o escalonador do mOS não tem esse controle */
int pthread_attr_setcpupercent_np(void *a, int percent, unsigned long refill_ms) {
    (void)refill_ms;
    if (!a || percent < 0 || percent > 100) return EINVAL_;
    return ENOTSUP_;
}

/* ================================================================ mutex: protocolo, política e prioceiling */
int pthread_mutexattr_getprotocol(const void *a, int *p) { if (!a || !p) return EINVAL_; *p = 0; return 0; }       /* PTHREAD_PRIO_NONE */
int pthread_mutexattr_getpolicy_np(const void *a, int *p) { if (!a || !p) return EINVAL_; *p = 3; return 0; }      /* _NP_FIRSTFIT */
int pthread_mutexattr_getprioceiling(const void *a, int *p) { if (!a || !p) return EINVAL_; *p = 0; return 0; }
int pthread_mutexattr_setprioceiling(void *a, int p) {
    if (!a || p < -999 || p > 999) return EINVAL_;   /* a faixa que o libpthread aceita */
    return 0;
}
int pthread_mutex_getprioceiling(const void *m, int *p) { if (!m || !p) return EINVAL_; *p = 0; return 0; }
int pthread_mutex_setprioceiling(void *m, int p, int *old) {
    if (!m || p < -999 || p > 999) return EINVAL_;
    if (old) *old = 0;
    return 0;
}

/* ================================================================ rwlockattr: pshared
 * pthread_rwlockattr_t = {long sig; char opaque[16]}: o int em +8 guarda PTHREAD_PROCESS_SHARED (1) ou PRIVATE (2) */
int pthread_rwlockattr_setpshared(void *a, int p) {
    if (!a || (p != 1 && p != 2)) return EINVAL_;
    ((int *)a)[2] = p;
    return 0;
}
int pthread_rwlockattr_getpshared(const void *a, int *p) {
    if (!a || !p) return EINVAL_;
    int v = ((const int *)a)[2];
    *p = v == 1 ? 1 : 2;
    return 0;
}

/* ================================================================ cond: sinal para uma thread certa
 * O futex da condição (extra.c) não escolhe quem acorda; acordar todas cumpre o contrato (acordar sem sinal é
 * permitido) e a thread pedida acorda junto. */
int pthread_cond_signal_thread_np(void *c, pthread_t t) { (void)t; return pthread_cond_broadcast(c); }

/* ================================================================ criação */
int pthread_create_from_mach_thread(pthread_t *t, const void *attr, void *(*fn)(void *), void *arg) {
    return pthread_create(t, attr, fn, arg);
}
/* criada suspensa: a thread espera a "licença" antes de rodar fn; quem cria suspende a thread no kernel e só então dá
 * a licença. Ela roda quando alguém chamar thread_resume(pthread_mach_thread_np(t)), como no macOS. */
typedef struct { void *(*fn)(void *); void *arg; volatile int licenca; } susp_t;
static void *susp_entrada(void *p) {
    susp_t *s = p;
    while (!__atomic_load_n(&s->licenca, __ATOMIC_ACQUIRE)) cx_futex_wait(&s->licenca, 0, -1);
    void *(*fn)(void *) = s->fn; void *arg = s->arg;
    free(s);
    return fn(arg);
}
int pthread_create_suspended_np(pthread_t *t, const void *attr, void *(*fn)(void *), void *arg) {
    susp_t *s = malloc(sizeof *s);
    if (!s) return 35;   /* EAGAIN */
    s->fn = fn; s->arg = arg; s->licenca = 0;
    int r = pthread_create(t, attr, susp_entrada, s);
    if (r) { free(s); return r; }
    thread_suspend(pthread_mach_thread_np(*t));
    __atomic_store_n(&s->licenca, 1, __ATOMIC_RELEASE);
    cx_futex_wake(&s->licenca, 1);
    return 0;
}

/* ================================================================ introspecção */
/* TSD de outra thread: só a própria thread tem a tabela (GS do mOS); para outra thread devolve NULL / EINVAL */
void *pthread_introspection_getspecific_np(void *t, unsigned long key) {
    return pthread_equal(t, pthread_self()) ? pthread_getspecific(key) : 0;
}
int pthread_introspection_setspecific_np(void *t, unsigned long key, const void *v) {
    return pthread_equal(t, pthread_self()) ? pthread_setspecific(key, v) : EINVAL_;
}
/* o processo já teve outra thread? Pergunta ao kernel quantas threads a task tem; depois de sim, fica sim */
static volatile int ja_teve_threads;
int pthread_is_threaded_np(void) {
    if (ja_teve_threads) return 1;
    u32 *lista = 0, n = 0;
    if (task_threads(mach_task_self(), &lista, &n) == 0 && lista) {
        for (u32 i = 0; i < n; i++) mach_port_deallocate(mach_task_self(), lista[i]);
        vm_deallocate(mach_task_self(), (unsigned long)lista, ((unsigned long)n * 4 + 0xFFF) & ~0xFFFUL);
    }
    if (n > 1 || !pthread_main_np()) ja_teve_threads = 1;
    return ja_teve_threads;
}
int _pthread_is_threaded(void) { return pthread_is_threaded_np(); }
void *_pthread_self(void) { return pthread_self(); }
int _pthread_setspecific_static(unsigned long key, const void *v) { return pthread_setspecific(key, v); }
/* o endereço [a, a+len) está na pilha da thread atual? */
int pthread_current_stack_contains_np(const void *a, size_t len) {
    void *me = pthread_self();
    u64 topo = (u64)pthread_get_stackaddr_np(me), tam = (u64)pthread_get_stacksize_np(me);
    u64 ini = (u64)a, fim = ini + len;
    if (fim < ini) return 0;
    return ini >= topo - tam && fim <= topo;
}
/* a lista de callbacks do pthread_jit_write_with_callback_np fica fechada: o mOS não restringe (extra.c chama o
 * callback direto), então congelar não muda o comportamento */
static volatile int jit_congelado;
void pthread_jit_write_freeze_callbacks_np(void) { jit_congelado = 1; }

/* QoS de outra thread: o macOS só aceita a própria (EPERM nas outras) */
int pthread_set_qos_class_np(void *t, unsigned q, int rel) {
    if (!pthread_equal(t, pthread_self())) return EPERM_;
    return pthread_set_qos_class_self_np(q, rel);
}
/* paralelismo máximo: os processadores lógicos online (_SC_NPROCESSORS_ONLN = 58) */
int pthread_qos_max_parallelism(unsigned q, u64 flags) {
    (void)q; (void)flags;
    long n = sysconf(58);
    return n > 0 ? (int)n : 1;
}
int pthread_time_constraint_max_parallelism(u64 flags) { return pthread_qos_max_parallelism(0, flags); }
void cthread_yield(void) { sched_yield(); }

/* ================================================================ pthread_priority_t (qos_private.h)
 * bits 8..21: a classe em "one-hot" (thread_qos 1..6 no bit 7+qos); bits 0..7: prioridade relativa - 1;
 * bits 24..31: flags. O caminho de prioridade de escalonamento usa o bit 29 e o valor nos 16 bits baixos. */
#define PRIO_QOS_MASK 0x003fff00u
#define PRIO_PRI_MASK 0x000000ffu
#define PRIO_FLAGS_MASK 0xff000000u
#define PRIO_SCHED_PRI_FLAG 0x20000000u
static int qos_de_classe(unsigned c) {
    switch (c) { case 0x21: return 6; case 0x19: return 5; case 0x15: return 4; case 0x11: return 3; case 0x09: return 2; case 0x05: return 1; default: return 0; }
}
static unsigned classe_de_qos(int q) {
    static const unsigned t[7] = {0, 0x05, 0x09, 0x11, 0x15, 0x19, 0x21};
    return q >= 0 && q <= 6 ? t[q] : 0;
}
unsigned long _pthread_qos_class_encode(unsigned c, int rel, unsigned long flags) {
    int q = qos_de_classe(c);
    if (!q) return flags & PRIO_FLAGS_MASK;
    return (1ul << (q - 1 + 8)) | ((u8)(rel - 1)) | (flags & PRIO_FLAGS_MASK);
}
unsigned _pthread_qos_class_decode(unsigned long p, int *rel, unsigned long *flags) {
    u32 qb = (u32)p & PRIO_QOS_MASK;
    int q = qb ? 32 - __builtin_clz(qb) - 8 : 0;
    if (rel) *rel = q ? (int)(i8)(((u32)p & PRIO_PRI_MASK) + 1) : 0;
    if (flags) *flags = p & PRIO_FLAGS_MASK;
    return classe_de_qos(q > 6 ? 6 : q);
}
unsigned long _pthread_qos_class_and_override_encode(unsigned c, int rel, unsigned long flags, unsigned ovr) {
    (void)ovr;   /* o override não cabe no pthread_priority_t; a classe base é a que vale */
    return _pthread_qos_class_encode(c, rel, flags);
}
unsigned _pthread_qos_class_and_override_decode(unsigned long p, int *rel, unsigned long *flags, unsigned *ovr) {
    unsigned c = _pthread_qos_class_decode(p, rel, flags);
    if (ovr) *ovr = c;
    return c;
}
unsigned long _pthread_sched_pri_encode(int pri, unsigned long flags) {
    return ((u32)pri & 0xffffu) | PRIO_SCHED_PRI_FLAG | (flags & PRIO_FLAGS_MASK);
}
int _pthread_sched_pri_decode(unsigned long p, unsigned long *flags) {
    if (flags) *flags = p & PRIO_FLAGS_MASK;
    return (p & PRIO_SCHED_PRI_FLAG) ? (int)(p & 0xffffu) : 0;
}

/* ================================================================ pthread_dependency_t (dependency_private.h)
 * { u32 dono (tid), u32 estado (futex: 0 pendente, 1 cumprida), u64 valor }. Só a thread dona cumpre; quem espera dorme
 * no futex até o valor estar publicado. */
typedef struct { u32 dono; volatile int estado; void *valor; } pdep_t;
void pthread_dependency_init_np(pdep_t *d, void *pth, void *attrs) {
    (void)attrs;
    d->dono = (u32)cx_pthread_tid(pth);
    d->estado = 0;
    d->valor = 0;
}
void pthread_dependency_fulfill_np(pdep_t *d, void *valor) {
    d->valor = valor;
    __atomic_store_n(&d->estado, 1, __ATOMIC_RELEASE);
    cx_futex_wake(&d->estado, 0x7fffffff);
}
void *pthread_dependency_wait_np(pdep_t *d) {
    while (!__atomic_load_n(&d->estado, __ATOMIC_ACQUIRE)) cx_futex_wait(&d->estado, 0, -1);
    return d->valor;
}

/* ================================================================ workqueue do kernel
 * O libdispatch do mOS (dispatch.c) tem os próprios threads; o kernel não oferece workqueue. 0 = nenhum recurso de
 * workqueue suportado, e o pedido de threads volta ENOTSUP, como num kernel sem o suporte. */
int _pthread_workqueue_supported(void) { return 0; }
int _pthread_workqueue_init(void *fn, int off, int flags) { (void)fn; (void)off; (void)flags; return ENOTSUP_; }
int _pthread_workqueue_addthreads(int n, unsigned long prio) { (void)n; (void)prio; return ENOTSUP_; }
int pthread_workqueue_setdispatch_np(void *fn) { (void)fn; return ENOTSUP_; }
int pthread_workqueue_addthreads_np(int queue_prio, int options, int n) { (void)queue_prio; (void)options; (void)n; return ENOTSUP_; }

#if defined(__x86_64__)
/* nome antigo do sondador de pilha: a mesma rotina (rax = tamanho, preserva todos os registradores) */
__asm__(".text\n.globl thread_chkstk_darwin\nthread_chkstk_darwin:\n\tjmp __chkstk_darwin\n");
#endif
