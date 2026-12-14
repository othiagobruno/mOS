/*
 * mOS libSystem — libapr-1 (APR 1.x do macOS): threads (apr_thread_*, apr_threadattr_*), chaves (apr_threadkey_*),
 * apr_thread_once, mutex, variável de condição, rwlock, apr_os_thread_* / apr_os_threadkey_* e a thread de sinais
 * (apr_setup_signal_thread, apr_signal_thread). Código original do mOS escrito a partir de apr_thread_proc.h,
 * apr_thread_mutex.h, apr_thread_cond.h, apr_thread_rwlock.h e apr_portable.h, sobre o pthread do libSystem.
 */
#include "apr_onda12_e.h"

struct apr_threadattr_t { apr_pool_t *pool; pthread_attr_t attr; int detached; };
struct apr_thread_t {
    apr_pool_t *pool;                                     /* sub-pool da thread */
    pthread_t td;
    void *data;
    apr_thread_start_t func;
    apr_status_t exitval;
    int detached;
};
struct apr_thread_once_t { pthread_once_t once; };
struct apr_threadkey_t { apr_pool_t *pool; pthread_key_t key; };
struct apr_thread_cond_t { apr_pool_t *pool; pthread_cond_t cond; };
struct apr_thread_rwlock_t { apr_pool_t *pool; pthread_rwlock_t rwlock; };

/* ---------------------------------------------------------------- atributos */
static apr_status_t attr_limpa(void *d) {
    apr_threadattr_t *a = d;
    return pthread_attr_destroy(&a->attr);
}
apr_status_t apr_threadattr_create(apr_threadattr_t **new_attr, apr_pool_t *cont) {
    apr_threadattr_t *a = apr_pcalloc(cont, sizeof *a);
    a->pool = cont;
    int r = pthread_attr_init(&a->attr);
    if (r) return r;
    apr_pool_cleanup_register(cont, a, attr_limpa, apr_pool_cleanup_null);
    *new_attr = a;
    return APR_SUCCESS;
}
apr_status_t apr_threadattr_detach_set(apr_threadattr_t *attr, apr_int32_t on) {
    int r = pthread_attr_setdetachstate(&attr->attr, on ? PTHREAD_CREATE_DETACHED : PTHREAD_CREATE_JOINABLE);
    if (r) return r;
    attr->detached = on != 0;
    return APR_SUCCESS;
}
apr_status_t apr_threadattr_detach_get(apr_threadattr_t *attr) { return attr->detached ? APR_DETACH : APR_NOTDETACH; }
apr_status_t apr_threadattr_stacksize_set(apr_threadattr_t *attr, apr_size_t stacksize) {
    return pthread_attr_setstacksize(&attr->attr, stacksize);
}
apr_status_t apr_threadattr_guardsize_set(apr_threadattr_t *attr, apr_size_t guardsize) {
    return pthread_attr_setguardsize(&attr->attr, guardsize);
}

/* ---------------------------------------------------------------- threads */
static void *partida(void *d) {
    apr_thread_t *t = d;
    void *r = t->func(t, t->data);
    if (t->detached && t->pool) { apr_pool_destroy(t->pool); t->pool = 0; }
    return r;
}
apr_status_t apr_thread_create(apr_thread_t **new_thread, apr_threadattr_t *attr, apr_thread_start_t func, void *data,
                               apr_pool_t *cont) {
    apr_thread_t *t = apr_pcalloc(cont, sizeof *t);
    t->data = data;
    t->func = func;
    t->detached = attr ? attr->detached : 0;
    apr_status_t rv = apr_pool_create_ex(&t->pool, cont, 0, 0);
    if (rv != APR_SUCCESS) return rv;
    int r = pthread_create(&t->td, attr ? &attr->attr : 0, partida, t);
    if (r) { apr_pool_destroy(t->pool); return r; }
    *new_thread = t;
    return APR_SUCCESS;
}
apr_status_t apr_thread_exit(apr_thread_t *thd, apr_status_t retval) {
    thd->exitval = retval;
    if (thd->pool) { apr_pool_destroy(thd->pool); thd->pool = 0; }
    pthread_exit(0);
    return APR_SUCCESS;                                   /* não volta */
}
apr_status_t apr_thread_join(apr_status_t *retval, apr_thread_t *thd) {
    void *r;
    int e = pthread_join(thd->td, &r);
    if (e) return e;
    if (retval) *retval = thd->exitval;
    return APR_SUCCESS;
}
apr_status_t apr_thread_detach(apr_thread_t *thd) {
    int e = pthread_detach(thd->td);
    if (e) return e;
    thd->detached = 1;
    return APR_SUCCESS;
}
void apr_thread_yield(void) { sched_yield(); }
apr_status_t apr_thread_data_get(void **data, const char *key, apr_thread_t *thread) {
    if (!thread->pool) { *data = 0; return APR_ENOTHREAD; }
    return apr_pool_userdata_get(data, key, thread->pool);
}
apr_status_t apr_thread_data_set(void *data, const char *key, apr_status_t (*cleanup)(void *), apr_thread_t *thread) {
    if (!thread->pool) return APR_ENOTHREAD;
    return apr_pool_userdata_set(data, key, cleanup, thread->pool);
}
apr_pool_t *apr_thread_pool_get(const apr_thread_t *t) { return t->pool; }

apr_status_t apr_thread_once_init(apr_thread_once_t **control, apr_pool_t *p) {
    static const pthread_once_t ini = PTHREAD_ONCE_INIT;
    *control = apr_palloc(p, sizeof **control);
    (*control)->once = ini;
    return APR_SUCCESS;
}
apr_status_t apr_thread_once(apr_thread_once_t *control, void (*func)(void)) {
    return pthread_once(&control->once, func);
}

apr_os_thread_t apr_os_thread_current(void) { return pthread_self(); }
int apr_os_thread_equal(apr_os_thread_t tid1, apr_os_thread_t tid2) { return pthread_equal(tid1, tid2); }
apr_status_t apr_os_thread_get(apr_os_thread_t **thethd, apr_thread_t *thd) {
    if (!thd) return APR_ENOTHREAD;
    *thethd = &thd->td;
    return APR_SUCCESS;
}
apr_status_t apr_os_thread_put(apr_thread_t **thd, apr_os_thread_t *thethd, apr_pool_t *cont) {
    if (!cont) return APR_ENOPOOL;
    if (!*thd) {
        *thd = apr_pcalloc(cont, sizeof **thd);
        (*thd)->pool = cont;
    }
    (*thd)->td = *thethd;
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- chaves */
static apr_status_t chave_limpa(void *d) { (void)d; return APR_SUCCESS; }
apr_status_t apr_threadkey_private_create(apr_threadkey_t **key, void (*dest)(void *), apr_pool_t *cont) {
    apr_threadkey_t *k = apr_pcalloc(cont, sizeof *k);
    k->pool = cont;
    int r = pthread_key_create(&k->key, dest);
    if (r) return r;
    *key = k;
    return APR_SUCCESS;
}
apr_status_t apr_threadkey_private_get(void **new_mem, apr_threadkey_t *key) {
    *new_mem = pthread_getspecific(key->key);
    return APR_SUCCESS;
}
apr_status_t apr_threadkey_private_set(void *priv, apr_threadkey_t *key) { return pthread_setspecific(key->key, priv); }
apr_status_t apr_threadkey_private_delete(apr_threadkey_t *key) { return pthread_key_delete(key->key); }
apr_status_t apr_threadkey_data_get(void **data, const char *key, apr_threadkey_t *threadkey) {
    return apr_pool_userdata_get(data, key, threadkey->pool);
}
apr_status_t apr_threadkey_data_set(void *data, const char *key, apr_status_t (*cleanup)(void *),
                                    apr_threadkey_t *threadkey) {
    return apr_pool_userdata_set(data, key, cleanup ? cleanup : chave_limpa, threadkey->pool);
}
apr_status_t apr_os_threadkey_get(apr_os_threadkey_t *thekey, apr_threadkey_t *key) { *thekey = key->key; return APR_SUCCESS; }
apr_status_t apr_os_threadkey_put(apr_threadkey_t **key, apr_os_threadkey_t *thekey, apr_pool_t *cont) {
    if (!cont) return APR_ENOPOOL;
    if (!*key) {
        *key = apr_pcalloc(cont, sizeof **key);
        (*key)->pool = cont;
    }
    (*key)->key = *thekey;
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- mutex */
static apr_status_t mutex_limpa(void *d) {
    apr_thread_mutex_t *m = d;
    return pthread_mutex_destroy(&m->mutex);
}
apr_status_t apr_thread_mutex_create(apr_thread_mutex_t **mutex, unsigned int flags, apr_pool_t *pool) {
    apr_thread_mutex_t *m = apr_pcalloc(pool, sizeof *m);
    m->pool = pool;
    m->flags = flags;
    int r;
    if (flags & APR_THREAD_MUTEX_NESTED) {
        pthread_mutexattr_t a;
        if ((r = pthread_mutexattr_init(&a))) return r;
        r = pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
        if (!r) r = pthread_mutex_init(&m->mutex, &a);
        pthread_mutexattr_destroy(&a);
    } else {
        r = pthread_mutex_init(&m->mutex, 0);
    }
    if (r) return r;
    apr_pool_cleanup_register(pool, m, mutex_limpa, apr_pool_cleanup_null);
    *mutex = m;
    return APR_SUCCESS;
}
apr_status_t apr_thread_mutex_lock(apr_thread_mutex_t *mutex) { return pthread_mutex_lock(&mutex->mutex); }
apr_status_t apr_thread_mutex_trylock(apr_thread_mutex_t *mutex) {
    int r = pthread_mutex_trylock(&mutex->mutex);
    return r == EBUSY ? APR_EBUSY : r;
}
apr_status_t apr_thread_mutex_unlock(apr_thread_mutex_t *mutex) { return pthread_mutex_unlock(&mutex->mutex); }
apr_status_t apr_thread_mutex_destroy(apr_thread_mutex_t *mutex) {
    apr_pool_cleanup_kill(mutex->pool, mutex, mutex_limpa);
    return mutex_limpa(mutex);
}

static apr_time_t agora_us(void) {
    struct timeval tv;
    gettimeofday(&tv, 0);
    return (apr_time_t)tv.tv_sec * APR_USEC_PER_SEC + tv.tv_usec;
}
/* o pthread do macOS não tem pthread_mutex_timedlock: tenta com recuo curto até o prazo */
apr_status_t mos_apr12e_trava_ate(pthread_mutex_t *m, apr_interval_time_t timeout) {
    int r = pthread_mutex_trylock(m);
    if (r != EBUSY) return r;
    if (timeout <= 0) return APR_TIMEUP;
    apr_time_t fim = agora_us() + timeout;
    unsigned espera = 50;
    for (;;) {
        apr_time_t resta = fim - agora_us();
        if (resta <= 0) return APR_TIMEUP;
        usleep((unsigned)(resta < espera ? resta : espera));
        r = pthread_mutex_trylock(m);
        if (r != EBUSY) return r;
        if (espera < 5000) espera *= 2;
    }
}
apr_status_t apr_thread_mutex_timedlock(apr_thread_mutex_t *mutex, apr_interval_time_t timeout) {
    if (!(mutex->flags & APR_THREAD_MUTEX_TIMED)) return APR_ENOTIMPL;   /* como no APR do macOS */
    return mos_apr12e_trava_ate(&mutex->mutex, timeout);
}
apr_pool_t *apr_thread_mutex_pool_get(const apr_thread_mutex_t *m) { return m->pool; }

/* ---------------------------------------------------------------- condição */
static apr_status_t cond_limpa(void *d) {
    apr_thread_cond_t *c = d;
    return pthread_cond_destroy(&c->cond);
}
apr_status_t apr_thread_cond_create(apr_thread_cond_t **cond, apr_pool_t *pool) {
    apr_thread_cond_t *c = apr_pcalloc(pool, sizeof *c);
    c->pool = pool;
    int r = pthread_cond_init(&c->cond, 0);
    if (r) return r;
    apr_pool_cleanup_register(pool, c, cond_limpa, apr_pool_cleanup_null);
    *cond = c;
    return APR_SUCCESS;
}
apr_status_t apr_thread_cond_wait(apr_thread_cond_t *cond, apr_thread_mutex_t *mutex) {
    return pthread_cond_wait(&cond->cond, &mutex->mutex);
}
apr_status_t apr_thread_cond_timedwait(apr_thread_cond_t *cond, apr_thread_mutex_t *mutex, apr_interval_time_t timeout) {
    if (timeout < 0) return apr_thread_cond_wait(cond, mutex);
    struct timespec ts;
    ts.tv_sec = (long)(timeout / APR_USEC_PER_SEC);
    ts.tv_nsec = (long)(timeout % APR_USEC_PER_SEC) * 1000;
    int r = pthread_cond_timedwait_relative_np(&cond->cond, &mutex->mutex, &ts);
    return r == ETIMEDOUT ? APR_TIMEUP : r;
}
apr_status_t apr_thread_cond_signal(apr_thread_cond_t *cond) { return pthread_cond_signal(&cond->cond); }
apr_status_t apr_thread_cond_broadcast(apr_thread_cond_t *cond) { return pthread_cond_broadcast(&cond->cond); }
apr_status_t apr_thread_cond_destroy(apr_thread_cond_t *cond) {
    apr_pool_cleanup_kill(cond->pool, cond, cond_limpa);
    return cond_limpa(cond);
}
apr_pool_t *apr_thread_cond_pool_get(const apr_thread_cond_t *c) { return c->pool; }

/* ---------------------------------------------------------------- rwlock */
static apr_status_t rw_limpa(void *d) {
    apr_thread_rwlock_t *l = d;
    return pthread_rwlock_destroy(&l->rwlock);
}
apr_status_t apr_thread_rwlock_create(apr_thread_rwlock_t **rwlock, apr_pool_t *pool) {
    apr_thread_rwlock_t *l = apr_pcalloc(pool, sizeof *l);
    l->pool = pool;
    int r = pthread_rwlock_init(&l->rwlock, 0);
    if (r) return r;
    apr_pool_cleanup_register(pool, l, rw_limpa, apr_pool_cleanup_null);
    *rwlock = l;
    return APR_SUCCESS;
}
apr_status_t apr_thread_rwlock_rdlock(apr_thread_rwlock_t *rwlock) { return pthread_rwlock_rdlock(&rwlock->rwlock); }
apr_status_t apr_thread_rwlock_wrlock(apr_thread_rwlock_t *rwlock) { return pthread_rwlock_wrlock(&rwlock->rwlock); }
apr_status_t apr_thread_rwlock_tryrdlock(apr_thread_rwlock_t *rwlock) {
    int r = pthread_rwlock_tryrdlock(&rwlock->rwlock);
    return r == EBUSY ? APR_EBUSY : r;
}
apr_status_t apr_thread_rwlock_trywrlock(apr_thread_rwlock_t *rwlock) {
    int r = pthread_rwlock_trywrlock(&rwlock->rwlock);
    return r == EBUSY ? APR_EBUSY : r;
}
apr_status_t apr_thread_rwlock_unlock(apr_thread_rwlock_t *rwlock) { return pthread_rwlock_unlock(&rwlock->rwlock); }
apr_status_t apr_thread_rwlock_destroy(apr_thread_rwlock_t *rwlock) {
    apr_pool_cleanup_kill(rwlock->pool, rwlock, rw_limpa);
    return rw_limpa(rwlock);
}
apr_pool_t *apr_thread_rwlock_pool_get(const apr_thread_rwlock_t *l) { return l->pool; }

/* ---------------------------------------------------------------- thread de sinais */
static void tira_sincronos(sigset_t *s) {
    /* os que o próprio código provoca ficam com quem os provoca */
    static const int sinc[] = {SIGABRT, SIGBUS, SIGEMT, SIGFPE, SIGILL, SIGSEGV, SIGSYS, SIGTRAP, SIGKILL, SIGSTOP};
    for (unsigned i = 0; i < sizeof sinc / sizeof sinc[0]; i++) sigdelset(s, sinc[i]);
}
apr_status_t apr_setup_signal_thread(void) {
    sigset_t s;
    sigfillset(&s);
    tira_sincronos(&s);
    return pthread_sigmask(SIG_BLOCK, &s, 0);
}
apr_status_t apr_signal_thread(int (*signal_handler)(int signum)) {
    sigset_t s;
    sigfillset(&s);
    tira_sincronos(&s);
    for (;;) {
        int sig = 0;
        int r = sigwait(&s, &sig);
        if (r == EINTR) continue;
        if (r) return r;
        if (signal_handler(sig) == 1) return APR_SUCCESS;
    }
}
