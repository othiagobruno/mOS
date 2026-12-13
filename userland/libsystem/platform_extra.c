/*
 * mOS libSystem — libsystem_platform: o que faltava dos átomos legados (OSAtomic*Orig, fila FIFO), as travas os_lock_*
 * e os_once/os_alloc_once, as funções _platform_* de string (o libSystem as chama por dentro; aqui são as de string.c),
 * as variantes _sse_np do x86, o _simple_* (printf mínimo sem malloc, usado em caminhos de erro), o os_log_simple e
 * os nomes de segurança (timingsafe, os_security_config).
 */
#include "sys.h"
#include <stdarg.h>

void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
void *memchr(const void *s, int c, size_t n);
void *memccpy(void *d, const void *s, int c, size_t n);
void bzero(void *s, size_t n);
void memset_pattern4(void *b, const void *p, size_t n);
void memset_pattern8(void *b, const void *p, size_t n);
void memset_pattern16(void *b, const void *p, size_t n);
size_t strlen(const char *s);
size_t strnlen(const char *s, size_t n);
char *strchr(const char *s, int c);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strcpy(char *d, const char *s);
char *strncpy(char *d, const char *s, size_t n);
size_t strlcpy(char *d, const char *s, size_t n);
size_t strlcat(char *d, const char *s, size_t n);
char *strstr(const char *h, const char *n);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
long write(int fd, const void *b, unsigned long n);
int sched_yield(void);
void os_unfair_lock_lock(void *l);
void os_unfair_lock_unlock(void *l);
int os_unfair_lock_trylock(void *l);
void sys_icache_invalidate(void *start, size_t len);
void sys_dcache_flush(void *start, size_t len);
int sigaction(int sig, const void *act, void *oact);
int kill(int pid, int sig);
void syslog(int pri, const char *fmt, ...);
unsigned long long mach_absolute_time(void);
u32 mach_task_self(void);
int semaphore_create(u32 task, u32 *sem, int policy, int value);
int semaphore_signal(u32 sem);
int semaphore_wait(u32 sem);
int semaphore_destroy(u32 task, u32 sem);
const char *getprogname(void);

/* ================================================================ OSAtomic: as variantes que devolvem o valor antigo */
i32 OSAtomicAnd32Orig(u32 m, volatile u32 *p) { return (i32)__atomic_fetch_and(p, m, __ATOMIC_RELAXED); }
i32 OSAtomicAnd32OrigBarrier(u32 m, volatile u32 *p) { return (i32)__atomic_fetch_and(p, m, __ATOMIC_SEQ_CST); }
i32 OSAtomicOr32Orig(u32 m, volatile u32 *p) { return (i32)__atomic_fetch_or(p, m, __ATOMIC_RELAXED); }
i32 OSAtomicOr32OrigBarrier(u32 m, volatile u32 *p) { return (i32)__atomic_fetch_or(p, m, __ATOMIC_SEQ_CST); }
i32 OSAtomicXor32Orig(u32 m, volatile u32 *p) { return (i32)__atomic_fetch_xor(p, m, __ATOMIC_RELAXED); }
i32 OSAtomicXor32OrigBarrier(u32 m, volatile u32 *p) { return (i32)__atomic_fetch_xor(p, m, __ATOMIC_SEQ_CST); }
int OSAtomicCompareAndSwap32(i32 o, i32 n, volatile i32 *p) {
    return __atomic_compare_exchange_n(p, &o, n, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
}

/* ================================================================ OSSpinLock lento e os _os_nospin_lock
 * OSSpinLock é um int32 (0 livre). O caminho lento gira um pouco e depois cede o processador. */
void _OSSpinLockLockSlow(volatile i32 *l) {
    for (unsigned n = 0;; n++) {
        if (!*l && !__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE)) return;
        if (n < 64) __builtin_ia32_pause(); else sched_yield();
    }
}
void _os_nospin_lock_lock(volatile i32 *l) {
    if (!__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE)) return;
    _OSSpinLockLockSlow(l);
}
int _os_nospin_lock_trylock(volatile i32 *l) { return __atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE) == 0; }
void _os_nospin_lock_unlock(volatile i32 *l) { __atomic_store_n(l, 0, __ATOMIC_RELEASE); }
/* spin_lock/_spin_lock (libc antiga, int*): a mesma trava */
void spin_lock(volatile i32 *l) { _os_nospin_lock_lock(l); }
void _spin_lock(volatile i32 *l) { _os_nospin_lock_lock(l); }
int spin_lock_try(volatile i32 *l) { return _os_nospin_lock_trylock(l); }
int _spin_lock_try(volatile i32 *l) { return _os_nospin_lock_trylock(l); }
void spin_unlock(volatile i32 *l) { _os_nospin_lock_unlock(l); }
void _spin_unlock(volatile i32 *l) { _os_nospin_lock_unlock(l); }

/* ================================================================ fila FIFO sem a PFZ
 * OSFifoQueueHead = { void *opaque1 (cabeça), void *opaque2 (cauda), int opaque3 (trava) }. A Apple usa a "preemption
 * free zone" do kernel (variante PFZ) ou uma os_unfair_lock (variante UnfairLock); aqui é a trava de giro do opaque3. */
typedef struct { void *volatile head, *volatile tail; volatile i32 lock; } fifo_t;
#define PROX(e) (*(void **)((char *)(e) + off))
void OSAtomicFifoEnqueue(void *list, void *elem, size_t off) {
    fifo_t *q = list;
    PROX(elem) = 0;
    _os_nospin_lock_lock(&q->lock);
    if (q->tail) PROX(q->tail) = elem; else q->head = elem;
    q->tail = elem;
    _os_nospin_lock_unlock(&q->lock);
}
void *OSAtomicFifoDequeue(void *list, size_t off) {
    fifo_t *q = list;
    _os_nospin_lock_lock(&q->lock);
    void *e = q->head;
    if (e) {
        q->head = PROX(e);
        if (!q->head) q->tail = 0;
        PROX(e) = 0;
    }
    _os_nospin_lock_unlock(&q->lock);
    return e;
}

/* ================================================================ os_lock (os/lock_private.h)
 * Um os_lock_t aponta para uma trava cujo primeiro campo é o tipo (_os_lock_type_*): a palavra seguinte é o estado.
 * Todos os tipos usam a os_unfair_lock (oslock.c) nessa palavra: spin, handoff, nospin, eliding e transactional
 * diferem só na política de espera, e a do mOS (futex) serve para todos. */
typedef struct os_lock_tipo { u32 osl_type; void (*lock)(void *); int (*trylock)(void *); void (*unlock)(void *); } os_lock_tipo_t;
typedef struct { const os_lock_tipo_t *tipo; u32 palavra; u32 pad; } os_lock_base_t;
static void ol_lock(void *l) { os_unfair_lock_lock(&((os_lock_base_t *)l)->palavra); }
static int ol_try(void *l) { return os_unfair_lock_trylock(&((os_lock_base_t *)l)->palavra); }
static void ol_unlock(void *l) { os_unfair_lock_unlock(&((os_lock_base_t *)l)->palavra); }
const os_lock_tipo_t _os_lock_type_spin = {1, ol_lock, ol_try, ol_unlock};
const os_lock_tipo_t _os_lock_type_handoff = {2, ol_lock, ol_try, ol_unlock};
const os_lock_tipo_t _os_lock_type_eliding = {3, ol_lock, ol_try, ol_unlock};
const os_lock_tipo_t _os_lock_type_transactional = {4, ol_lock, ol_try, ol_unlock};
const os_lock_tipo_t _os_lock_type_nospin = {5, ol_lock, ol_try, ol_unlock};
const os_lock_tipo_t _os_lock_type_unfair = {6, ol_lock, ol_try, ol_unlock};
void os_lock_lock(void *l) { const os_lock_tipo_t *t = ((os_lock_base_t *)l)->tipo; (t ? t->lock : ol_lock)(l); }
int os_lock_trylock(void *l) { const os_lock_tipo_t *t = ((os_lock_base_t *)l)->tipo; return (t ? t->trylock : ol_try)(l); }
void os_lock_unlock(void *l) { const os_lock_tipo_t *t = ((os_lock_base_t *)l)->tipo; (t ? t->unlock : ol_unlock)(l); }

/* flags (OS_UNFAIR_LOCK_FLAG_ADAPTIVE_SPIN...) e options só mudam a espera; a trava é a mesma */
void os_unfair_lock_lock_with_flags(void *l, u32 flags) { (void)flags; os_unfair_lock_lock(l); }
int os_unfair_lock_trylock_with_options(void *l, u32 opts) { (void)opts; return os_unfair_lock_trylock(l); }

/* ================================================================ os_once / os_alloc_once */
typedef long os_once_t;
#define ONCE_FEITO (~0l)
#define ONCE_RODANDO 1l
void _os_once(os_once_t *pred, void *ctx, void (*fn)(void *)) {
    if (__atomic_load_n(pred, __ATOMIC_ACQUIRE) == ONCE_FEITO) return;
    long zero = 0;
    if (__atomic_compare_exchange_n(pred, &zero, ONCE_RODANDO, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        fn(ctx);
        __atomic_store_n(pred, ONCE_FEITO, __ATOMIC_RELEASE);
        return;
    }
    while (__atomic_load_n(pred, __ATOMIC_ACQUIRE) != ONCE_FEITO) sched_yield();
}
/* __os_once_reset: volta o predicado ao estado inicial (usado depois de fork) */
void __os_once_reset(os_once_t *pred) { __atomic_store_n(pred, 0, __ATOMIC_RELEASE); }
/* struct _os_alloc_once_s { long once; void *ptr; }: aloca zerado uma vez e chama o inicializador */
typedef struct { os_once_t once; void *ptr; } alloc_once_t;
typedef struct { alloc_once_t *slot; size_t sz; void (*init)(void *); } alloc_once_ctx;
static void alloc_once_fn(void *c_) {
    alloc_once_ctx *c = c_;
    void *p = calloc(1, c->sz ? c->sz : 1);
    if (p && c->init) c->init(p);
    __atomic_store_n(&c->slot->ptr, p, __ATOMIC_RELEASE);
}
void *_os_alloc_once(alloc_once_t *slot, size_t sz, void (*init)(void *)) {
    alloc_once_ctx c = {slot, sz, init};
    _os_once(&slot->once, &c, alloc_once_fn);
    return __atomic_load_n(&slot->ptr, __ATOMIC_ACQUIRE);
}

/* ================================================================ _os_semaphore (semáforo Mach do processo) */
u32 _os_semaphore_create(void) {
    u32 s = 0;
    if (semaphore_create(mach_task_self(), &s, 0 /* SYNC_POLICY_FIFO */, 0) != 0) return 0;
    return s;
}
void _os_semaphore_dispose(u32 s) { if (s) semaphore_destroy(mach_task_self(), s); }
void _os_semaphore_signal(u32 s) { semaphore_signal(s); }
void _os_semaphore_wait(u32 s) { while (semaphore_wait(s) == 14 /* KERN_ABORTED */) {} }

/* ================================================================ _platform_* (string.h por dentro do libSystem) */
void _platform_bzero(void *s, size_t n) { bzero(s, n); }
void *_platform_memccpy(void *d, const void *s, int c, size_t n) { return memccpy(d, s, c, n); }
void *_platform_memchr(const void *s, int c, size_t n) { return memchr(s, c, n); }
int _platform_memcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
void *_platform_memmove(void *d, const void *s, size_t n) { return memmove(d, s, n); }
void *_platform_memset(void *d, int c, size_t n) { return memset(d, c, n); }
void _platform_memset_pattern4(void *b, const void *p, size_t n) { memset_pattern4(b, p, n); }
void _platform_memset_pattern8(void *b, const void *p, size_t n) { memset_pattern8(b, p, n); }
void _platform_memset_pattern16(void *b, const void *p, size_t n) { memset_pattern16(b, p, n); }
/* 0 se os n bytes (n múltiplo de 8, ponteiro alinhado a 8) são todos zero */
unsigned long _platform_memcmp_zero_aligned8(const void *s, size_t n) {
    const u64 *p = s; u64 acc = 0;
    for (size_t i = 0; i < n / 8; i++) acc |= p[i];
    return acc != 0;
}
char *_platform_strchr(const char *s, int c) { return strchr(s, c); }
int _platform_strcmp(const char *a, const char *b) { return strcmp(a, b); }
char *_platform_strcpy(char *d, const char *s) { return strcpy(d, s); }
size_t _platform_strlcat(char *d, const char *s, size_t n) { return strlcat(d, s, n); }
size_t _platform_strlcpy(char *d, const char *s, size_t n) { return strlcpy(d, s, n); }
size_t _platform_strlen(const char *s) { return strlen(s); }
int _platform_strncmp(const char *a, const char *b, size_t n) { return strncmp(a, b, n); }
char *_platform_strncpy(char *d, const char *s, size_t n) { return strncpy(d, s, n); }
size_t _platform_strnlen(const char *s, size_t n) { return strnlen(s, n); }
char *_platform_strstr(const char *h, const char *n) { return strstr(h, n); }

/* string_x86.h: as versões SSE explícitas; no mOS são as mesmas rotinas de string.c */
void *memmove_sse_np(void *d, const void *s, size_t n) { return memmove(d, s, n); }
void *memset_sse_np(void *b, int c, size_t n) { return memset(b, c, n); }
void bzero_sse_np(void *b, size_t n) { bzero(b, n); }
void memset_pattern4_sse_np(void *b, const void *p, size_t n) { memset_pattern4(b, p, n); }
void memset_pattern8_sse_np(void *b, const void *p, size_t n) { memset_pattern8(b, p, n); }
void memset_pattern16_sse_np(void *b, const void *p, size_t n) { memset_pattern16(b, p, n); }

/* ================================================================ libkern/OSCacheControl.h */
int sys_cache_control(int function, void *start, size_t len) {
    switch (function) {
    case 1: sys_icache_invalidate(start, len); return 0;   /* kCacheFunctionPrepareForExecution */
    case 2: sys_dcache_flush(start, len); return 0;        /* kCacheFunctionFlushDcache */
    default: return 45;                                    /* ENOTSUP, como o libkern para função desconhecida */
    }
}

/* setjmp.h: longjmp para um jmp_buf corrompido. O BSD escreve a mensagem e quem chamou aborta. */
void longjmperror(void) {
    static const char m[] = "longjmp botch.\n";
    long r = write(2, m, sizeof m - 1); (void)r;
}

/* __platform_sigaction: a sigaction com o struct __sigaction do kernel do macOS ({handler, sa_tramp, mask, flags}).
 * O mOS entrega o sinal direto no handler (sem trampolim), então o sa_tramp é ignorado. */
typedef struct { void *handler; void *tramp; u32 mask; int flags; } ksigaction_t;
typedef struct { void *handler; u32 mask; int flags; } usigaction_t;
int __platform_sigaction(int sig, const ksigaction_t *act, usigaction_t *oact) {
    usigaction_t a;
    if (act) { a.handler = act->handler; a.mask = act->mask; a.flags = act->flags; }
    return sigaction(sig, act ? &a : 0, oact);
}

/* ================================================================ timingsafe.h e os/security_config.h
 * timingsafe: no x86_64 não há o DIT do arm64; o header documenta que sem recurso suportado é um no-op e o token
 * devolve 0. No arm64 o bit DIT (PSTATE.DIT) é ligado de verdade. */
#if defined(__aarch64__)
u64 timingsafe_enable_if_supported(void) {
    u64 v; __asm__ volatile("mrs %0, dit" : "=r"(v));
    __asm__ volatile("msr dit, #1");
    return v ? 1 : 2;   /* 1: já estava ligado; 2: ligamos agora */
}
void timingsafe_restore_if_supported(u64 tok) { if (tok == 2) __asm__ volatile("msr dit, #0"); }
#else
u64 timingsafe_enable_if_supported(void) { return 0; }
void timingsafe_restore_if_supported(u64 tok) { (void)tok; }
#endif
/* nenhuma configuração de segurança (heap reforçado, TPRO, MTE...) é ligada pelo kernel do mOS */
u64 os_security_config_get(void) { return 0; }
int os_security_config_get_for_proc(int pid, u64 *config) {
    if (pid <= 0 || kill(pid, 0) != 0) { cx_errno = 3; return -1; }   /* ESRCH */
    *config = 0;
    return 0;
}
int os_security_config_get_for_task(u32 task, u64 *config) {
    if (task == 0) { cx_errno = 22; return -1; }
    *config = 0;
    return 0;
}

/* ================================================================ _simple_* (libplatform simple.h)
 * Um "_SIMPLE_STRING" é um buffer que cresce; as funções não dependem do stdio (seguras em caminhos de erro). */
typedef struct { char *buf, *fim, *cap; } sstr_t;
static int ss_reserva(sstr_t *b, size_t mais) {
    size_t usado = (size_t)(b->fim - b->buf), tam = (size_t)(b->cap - b->buf);
    if (usado + mais + 1 <= tam) return 1;
    size_t novo = tam ? tam : 256;
    while (novo < usado + mais + 1) novo *= 2;
    char *n = malloc(novo);
    if (!n) return 0;
    if (b->buf) { memcpy(n, b->buf, usado); free(b->buf); }
    b->buf = n; b->fim = n + usado; b->cap = n + novo; *b->fim = 0;
    return 1;
}
void *_simple_salloc(void) {
    sstr_t *b = calloc(1, sizeof *b);
    if (b && !ss_reserva(b, 0)) { free(b); return 0; }
    return b;
}
void _simple_sfree(void *b_) { sstr_t *b = b_; if (!b) return; free(b->buf); free(b); }
char *_simple_string(void *b_) { sstr_t *b = b_; return b ? b->buf : 0; }
/* depois de escrever direto no buffer: o fim volta para o primeiro NUL */
void _simple_sresize(void *b_) { sstr_t *b = b_; if (b) b->fim = b->buf + strnlen(b->buf, (size_t)(b->cap - b->buf)); }
static int ss_poe(sstr_t *b, const char *s, size_t n, const char *esc) {
    for (size_t i = 0; i < n; i++) {
        int e = esc && s[i] && strchr(esc, s[i]);
        if (!ss_reserva(b, e ? 2 : 1)) return -1;
        if (e) *b->fim++ = '\\';
        *b->fim++ = s[i];
    }
    *b->fim = 0;
    return 0;
}
int _simple_sappend(void *b, const char *s) { return b && s ? ss_poe(b, s, strlen(s), 0) : -1; }
int _simple_esappend(void *b, const char *esc, const char *s) { return b && s ? ss_poe(b, s, strlen(s), esc) : -1; }
int _simple_vesprintf(void *b, const char *esc, const char *fmt, va_list ap) {
    char tmp[1024];
    va_list cp; va_copy(cp, ap);
    int n = vsnprintf(tmp, sizeof tmp, fmt, cp);
    va_end(cp);
    if (n < 0) return -1;
    if ((size_t)n < sizeof tmp) return ss_poe(b, tmp, (size_t)n, esc);
    char *g = malloc((size_t)n + 1);
    if (!g) return -1;
    vsnprintf(g, (size_t)n + 1, fmt, ap);
    int r = ss_poe(b, g, (size_t)n, esc);
    free(g);
    return r;
}
int _simple_vsprintf(void *b, const char *fmt, va_list ap) { return _simple_vesprintf(b, 0, fmt, ap); }
int _simple_sprintf(void *b, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = _simple_vesprintf(b, 0, fmt, ap); va_end(ap); return r; }
int _simple_esprintf(void *b, const char *esc, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = _simple_vesprintf(b, esc, fmt, ap); va_end(ap); return r; }
void _simple_put(void *b_, int fd) {
    sstr_t *b = b_;
    if (b && b->fim > b->buf) { long r = write(fd, b->buf, (unsigned long)(b->fim - b->buf)); (void)r; }
}
void _simple_putline(void *b_, int fd) {
    sstr_t *b = b_;
    if (!b) return;
    if (b->fim == b->buf || b->fim[-1] != '\n') ss_poe(b, "\n", 1, 0);
    _simple_put(b, fd);
}
int _simple_vsnprintf(char *buf, size_t n, const char *fmt, va_list ap) { return vsnprintf(buf, n, fmt, ap); }
int _simple_snprintf(char *buf, size_t n, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsnprintf(buf, n, fmt, ap); va_end(ap); return r; }
void _simple_vdprintf(int fd, const char *fmt, va_list ap) {
    sstr_t b = {0, 0, 0};
    if (_simple_vesprintf(&b, 0, fmt, ap) == 0) _simple_put(&b, fd);
    free(b.buf);
}
void _simple_dprintf(int fd, const char *fmt, ...) { va_list ap; va_start(ap, fmt); _simple_vdprintf(fd, fmt, ap); va_end(ap); }
/* procura VAR=valor num vetor envp (sem o getenv, que pode não estar pronto) */
const char *_simple_getenv(const char *envp[], const char *var) {
    if (!envp || !var) return 0;
    size_t n = strlen(var);
    for (; *envp; envp++) if (!strncmp(*envp, var, n) && (*envp)[n] == '=') return *envp + n + 1;
    return 0;
}
/* ASL simples: a mensagem vira uma lista "[Chave Valor]" e vai para o syslog do mOS com o nível pedido */
void *_simple_asl_msg_new(void) { return _simple_salloc(); }
void _simple_asl_msg_set(void *b, const char *key, const char *val) {
    if (!b || !key) return;
    _simple_sappend(b, " [");
    _simple_esappend(b, "[]\\", key);
    if (val) { _simple_sappend(b, " "); _simple_esappend(b, "[]\\", val); }
    _simple_sappend(b, "]");
}
static int asl_nivel(const char *m) {
    const char *p = m ? strstr(m, "[Level ") : 0;
    return p && p[7] >= '0' && p[7] <= '7' ? p[7] - '0' : 5;
}
void _simple_asl_send(void *b) {
    char *s = _simple_string(b);
    if (s) syslog(asl_nivel(s), "%s", s);
}
int _simple_asl_get_fd(void) { return 2; }   /* sem o socket do syslogd: o destino é o stderr do processo */
void _simple_asl_log_prog(int level, const char *facility, const char *msg, const char *prog) {
    void *b = _simple_asl_msg_new();
    if (!b) return;
    char nv[2] = {(char)('0' + (level & 7)), 0};
    _simple_asl_msg_set(b, "Sender", prog ? prog : getprogname());
    _simple_asl_msg_set(b, "Level", nv);
    if (facility) _simple_asl_msg_set(b, "Facility", facility);
    _simple_asl_msg_set(b, "Message", msg ? msg : "");
    _simple_asl_send(b);
    _simple_sfree(b);
}
void _simple_asl_log(int level, const char *facility, const char *msg) { _simple_asl_log_prog(level, facility, msg, 0); }

/* ================================================================ os_log_simple (os/log_simple_private.h)
 * Tipos: 0 default, 1 info, 2 debug, 16 error, 17 fault (os_log_type_t). A mensagem vai para o syslog do mOS. */
static int simples_prioridade(u8 t) {
    switch (t) { case 1: return 6; case 2: return 7; case 16: return 3; case 17: return 2; default: return 5; }
}
u64 os_log_simple_now(void) { return mach_absolute_time(); }
/* nível do ASL (0 emergência .. 7 debug) para o tipo do os_log */
u8 os_log_simple_type_from_asl(int level) {
    if (level <= 2) return 17;
    if (level == 3) return 16;
    if (level <= 5) return 0;
    if (level == 6) return 1;
    return 2;
}
int _os_log_simple_shim(u8 type, const char *subsystem, const char *message) {
    if (!message) return 22;
    if (subsystem && *subsystem) syslog(simples_prioridade(type), "[%s] %s", subsystem, message);
    else syslog(simples_prioridade(type), "%s", message);
    return 0;
}
int _os_log_simple(u8 type, const char *subsystem, const char *fmt, ...) {
    char m[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(m, sizeof m, fmt ? fmt : "", ap);
    va_end(ap);
    return _os_log_simple_shim(type, subsystem, m);
}
