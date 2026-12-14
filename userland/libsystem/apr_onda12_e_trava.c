/*
 * mOS libSystem — libapr-1 (APR 1.x do macOS): travas entre processos (apr_proc_mutex_*), travas globais
 * (apr_global_mutex_* = trava de processo + mutex de thread) e apr_os_proc_mutex_* / apr_os_global_mutex_get.
 * Código original do mOS escrito a partir de apr_proc_mutex.h, apr_global_mutex.h e apr_portable.h.
 * Mecanismos: flock (o padrão do SDK), fcntl, semáforo POSIX e semáforo System V; o pthread entre processos não
 * existe no macOS (APR_HAS_PROC_PTHREAD_SERIALIZE 0) e dá APR_ENOTIMPL.
 */
#include "apr_onda12_e.h"

/* System V, fora do tclapr_sis_onda12.h */
struct sembuf { unsigned short sem_num; short sem_op; short sem_flg; };
union mos_semun { int val; void *buf; unsigned short *array; };
int semget(int key, int nsems, int semflg);
int semop(int semid, struct sembuf *sops, size_t nsops);
int semctl(int semid, int semnum, int cmd, ...);
#define MOS_IPC_PRIVATE 0
#define MOS_IPC_CREAT 001000
#define MOS_IPC_NOWAIT 004000
#define MOS_IPC_RMID 0
#define MOS_SETVAL 8
#define MOS_SEM_UNDO 010000

struct apr_proc_mutex_t {
    apr_pool_t *pool;
    apr_lockmech_e mech;
    char *fname;
    int fd;                                               /* flock / fcntl */
    sem_t *psem;                                          /* posixsem */
    int semid;                                            /* sysvsem */
    int dono_arquivo;                                     /* apaga o arquivo do flock ao limpar */
};
struct apr_global_mutex_t {
    apr_pool_t *pool;
    apr_proc_mutex_t *proc_mutex;
    apr_thread_mutex_t *thread_mutex;
};

static apr_lockmech_e resolve_mech(apr_lockmech_e m) {
    if (m == APR_LOCK_DEFAULT || m == APR_LOCK_DEFAULT_TIMED) return APR_LOCK_FLOCK;
    return m;
}

apr_status_t apr_proc_mutex_cleanup(void *d) {
    apr_proc_mutex_t *m = d;
    apr_status_t rv = APR_SUCCESS;
    switch (m->mech) {
    case APR_LOCK_FLOCK:
    case APR_LOCK_FCNTL:
        if (m->fd >= 0) { if (close(m->fd) != 0) rv = mos_apr12e_erro(); m->fd = -1; }
        if (m->dono_arquivo && m->fname) { unlink(m->fname); m->dono_arquivo = 0; }
        break;
    case APR_LOCK_POSIXSEM:
        if (m->psem) { if (sem_close(m->psem) != 0) rv = mos_apr12e_erro(); m->psem = 0; }
        break;
    case APR_LOCK_SYSVSEM:
        if (m->semid >= 0) {
            union mos_semun u = {0};
            if (semctl(m->semid, 0, MOS_IPC_RMID, u) != 0) rv = mos_apr12e_erro();
            m->semid = -1;
        }
        break;
    default:
        break;
    }
    return rv;
}

static apr_status_t abre_arquivo(apr_proc_mutex_t *m, const char *fname, int cria) {
    if (fname) {
        m->fname = apr_pstrdup(m->pool, fname);
        m->fd = open(fname, O_RDWR | O_CREAT | O_CLOEXEC | (cria ? O_EXCL : 0), 0644);
        if (m->fd < 0 && cria && *__error() == EEXIST) m->fd = open(fname, O_RDWR | O_CLOEXEC, 0644);
    } else {
        m->fname = apr_pstrdup(m->pool, "/tmp/aprXXXXXX");
        m->fd = mkstemp(m->fname);
        if (m->fd >= 0) { int fl = fcntl(m->fd, F_GETFD, 0); if (fl >= 0) fcntl(m->fd, F_SETFD, fl | FD_CLOEXEC); }
    }
    return m->fd < 0 ? mos_apr12e_erro() : APR_SUCCESS;
}

static apr_status_t cria_psem(apr_proc_mutex_t *m, const char *fname) {
    /* nome curto (o macOS limita a 31): só serve para criar; apagado logo depois, o semáforo fica sem nome */
    char nome[32];
    unsigned long h = 5381;
    if (fname) for (const char *s = fname; *s; s++) h = h * 33 + (unsigned char)*s;
    struct timeval tv;
    gettimeofday(&tv, 0);
    for (int tenta = 0; tenta < 8; tenta++) {
        snprintf(nome, sizeof nome, "/ApR.%lx%lx", (h ^ (unsigned long)getpid()) & 0xffffffful,
                 ((unsigned long)tv.tv_usec + (unsigned long)tenta * 7919ul) & 0xfffffful);
        sem_t *s = sem_open(nome, O_CREAT | O_EXCL, 0644, 1);
        if (s != MOS_SEM_FAILED) {
            sem_unlink(nome);
            m->psem = s;
            return APR_SUCCESS;
        }
        if (*__error() != EEXIST) return mos_apr12e_erro();
    }
    return APR_EEXIST;
}

apr_status_t apr_proc_mutex_create(apr_proc_mutex_t **mutex, const char *fname, apr_lockmech_e mech, apr_pool_t *pool) {
    apr_proc_mutex_t *m = apr_pcalloc(pool, sizeof *m);
    m->pool = pool;
    m->mech = resolve_mech(mech);
    m->fd = m->semid = -1;
    apr_status_t rv;
    switch (m->mech) {
    case APR_LOCK_FLOCK:
        rv = abre_arquivo(m, fname, 0);
        m->dono_arquivo = rv == APR_SUCCESS;
        break;
    case APR_LOCK_FCNTL:
        /* o fcntl é por processo: o descritor herdado basta, o arquivo some já */
        rv = abre_arquivo(m, fname, 0);
        if (rv == APR_SUCCESS) unlink(m->fname);
        break;
    case APR_LOCK_POSIXSEM:
        rv = cria_psem(m, fname);
        break;
    case APR_LOCK_SYSVSEM: {
        m->semid = semget(MOS_IPC_PRIVATE, 1, MOS_IPC_CREAT | 0600);
        if (m->semid < 0) { rv = mos_apr12e_erro(); break; }
        union mos_semun u;
        u.val = 1;
        if (semctl(m->semid, 0, MOS_SETVAL, u) < 0) {
            rv = mos_apr12e_erro();
            union mos_semun z = {0};
            semctl(m->semid, 0, MOS_IPC_RMID, z);
            m->semid = -1;
            break;
        }
        rv = APR_SUCCESS;
        break;
    }
    default:
        return APR_ENOTIMPL;                              /* APR_LOCK_PROC_PTHREAD: o macOS não tem */
    }
    if (rv != APR_SUCCESS) { *mutex = 0; return rv; }
    apr_pool_cleanup_register(pool, m, apr_proc_mutex_cleanup, apr_pool_cleanup_null);
    *mutex = m;
    return APR_SUCCESS;
}

apr_status_t apr_proc_mutex_child_init(apr_proc_mutex_t **mutex, const char *fname, apr_pool_t *pool) {
    apr_proc_mutex_t *m = *mutex;
    if (m->mech != APR_LOCK_FLOCK) return APR_SUCCESS;     /* os outros já valem no filho */
    /* o flock é por descrição de arquivo aberto: o filho reabre para ter a sua */
    apr_proc_mutex_t *n = apr_pmemdup(pool, m, sizeof *m);
    n->pool = pool;
    n->dono_arquivo = 0;
    const char *nome = fname ? fname : m->fname;
    if (!nome) return APR_EINVAL;
    n->fname = apr_pstrdup(pool, nome);
    n->fd = open(n->fname, O_RDWR | O_CLOEXEC, 0);
    if (n->fd < 0) return mos_apr12e_erro();
    apr_pool_cleanup_register(pool, n, apr_proc_mutex_cleanup, apr_pool_cleanup_null);
    *mutex = n;
    return APR_SUCCESS;
}

static apr_status_t tenta(apr_proc_mutex_t *m, int espera) {
    int r;
    switch (m->mech) {
    case APR_LOCK_FLOCK:
        do r = flock(m->fd, LOCK_EX | (espera ? 0 : LOCK_NB));
        while (r < 0 && *__error() == EINTR);
        if (r < 0) return *__error() == EAGAIN ? APR_EBUSY : mos_apr12e_erro();
        return APR_SUCCESS;
    case APR_LOCK_FCNTL: {
        struct flock fl;
        memset(&fl, 0, sizeof fl);
        fl.l_type = F_WRLCK;
        fl.l_whence = SEEK_SET;
        do r = fcntl(m->fd, espera ? F_SETLKW : F_SETLK, &fl);
        while (r < 0 && *__error() == EINTR);
        if (r < 0) return (*__error() == EAGAIN || *__error() == EACCES) ? APR_EBUSY : mos_apr12e_erro();
        return APR_SUCCESS;
    }
    case APR_LOCK_POSIXSEM:
        do r = espera ? sem_wait(m->psem) : sem_trywait(m->psem);
        while (r < 0 && *__error() == EINTR);
        if (r < 0) return *__error() == EAGAIN ? APR_EBUSY : mos_apr12e_erro();
        return APR_SUCCESS;
    case APR_LOCK_SYSVSEM: {
        struct sembuf op = {0, -1, (short)(MOS_SEM_UNDO | (espera ? 0 : MOS_IPC_NOWAIT))};
        do r = semop(m->semid, &op, 1);
        while (r < 0 && *__error() == EINTR);
        if (r < 0) return *__error() == EAGAIN ? APR_EBUSY : mos_apr12e_erro();
        return APR_SUCCESS;
    }
    default:
        return APR_ENOTIMPL;
    }
}
apr_status_t apr_proc_mutex_lock(apr_proc_mutex_t *mutex) { return tenta(mutex, 1); }
apr_status_t apr_proc_mutex_trylock(apr_proc_mutex_t *mutex) { return tenta(mutex, 0); }

static apr_time_t agora_us(void) {
    struct timeval tv;
    gettimeofday(&tv, 0);
    return (apr_time_t)tv.tv_sec * APR_USEC_PER_SEC + tv.tv_usec;
}
/* nenhum dos mecanismos tem espera com prazo no macOS: tenta com recuo curto */
apr_status_t apr_proc_mutex_timedlock(apr_proc_mutex_t *mutex, apr_interval_time_t timeout) {
    if (timeout < 0) return tenta(mutex, 1);
    apr_time_t fim = agora_us() + timeout;
    unsigned espera = 100;
    for (;;) {
        apr_status_t rv = tenta(mutex, 0);
        if (rv != APR_EBUSY) return rv;
        apr_time_t resta = fim - agora_us();
        if (resta <= 0) return APR_TIMEUP;
        usleep((unsigned)(resta < espera ? resta : espera));
        if (espera < 10000) espera *= 2;
    }
}
apr_status_t apr_proc_mutex_unlock(apr_proc_mutex_t *mutex) {
    int r;
    switch (mutex->mech) {
    case APR_LOCK_FLOCK:
        do r = flock(mutex->fd, LOCK_UN);
        while (r < 0 && *__error() == EINTR);
        break;
    case APR_LOCK_FCNTL: {
        struct flock fl;
        memset(&fl, 0, sizeof fl);
        fl.l_type = F_UNLCK;
        fl.l_whence = SEEK_SET;
        do r = fcntl(mutex->fd, F_SETLKW, &fl);
        while (r < 0 && *__error() == EINTR);
        break;
    }
    case APR_LOCK_POSIXSEM:
        r = sem_post(mutex->psem);
        break;
    case APR_LOCK_SYSVSEM: {
        struct sembuf op = {0, 1, MOS_SEM_UNDO};
        do r = semop(mutex->semid, &op, 1);
        while (r < 0 && *__error() == EINTR);
        break;
    }
    default:
        return APR_ENOTIMPL;
    }
    return r < 0 ? mos_apr12e_erro() : APR_SUCCESS;
}
apr_status_t apr_proc_mutex_destroy(apr_proc_mutex_t *mutex) {
    apr_pool_cleanup_kill(mutex->pool, mutex, apr_proc_mutex_cleanup);
    return apr_proc_mutex_cleanup(mutex);
}
static const char *nome_mech(apr_lockmech_e m) {
    switch (m) {
    case APR_LOCK_FLOCK: return "flock";
    case APR_LOCK_FCNTL: return "fcntl";
    case APR_LOCK_SYSVSEM: return "sysvsem";
    case APR_LOCK_POSIXSEM: return "posixsem";
    case APR_LOCK_PROC_PTHREAD: return "pthread";
    default: return "flock";
    }
}
const char *apr_proc_mutex_name(apr_proc_mutex_t *mutex) { return nome_mech(mutex->mech); }
const char *apr_proc_mutex_defname(void) { return "flock"; }
apr_lockmech_e apr_proc_mutex_mech(apr_proc_mutex_t *mutex) { return mutex->mech; }
const char *apr_proc_mutex_lockfile(apr_proc_mutex_t *mutex) {
    return (mutex->mech == APR_LOCK_FLOCK || mutex->mech == APR_LOCK_FCNTL) ? mutex->fname : 0;
}
apr_pool_t *apr_proc_mutex_pool_get(const apr_proc_mutex_t *m) { return m->pool; }
apr_status_t apr_proc_mutex_perms_set(void *d, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid) {
    apr_proc_mutex_t *m = d;
    if ((m->mech != APR_LOCK_FLOCK && m->mech != APR_LOCK_FCNTL) || m->fd < 0) return APR_ENOTIMPL;
    if (!(perms & APR_FPROT_GSETID)) gid = (apr_gid_t)-1;
    if (fchown(m->fd, uid, gid) != 0) return mos_apr12e_erro();
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- apr_os_proc_mutex_* */
apr_status_t apr_os_proc_mutex_get_ex(apr_os_proc_mutex_t *ospmutex, apr_proc_mutex_t *pmutex, apr_lockmech_e *mech) {
    memset(ospmutex, 0, sizeof *ospmutex);
    ospmutex->crossproc = pmutex->mech == APR_LOCK_SYSVSEM ? pmutex->semid : pmutex->fd;
    ospmutex->psem_interproc = pmutex->psem;
    if (mech) *mech = pmutex->mech;
    return APR_SUCCESS;
}
apr_status_t apr_os_proc_mutex_get(apr_os_proc_mutex_t *ospmutex, apr_proc_mutex_t *pmutex) {
    return apr_os_proc_mutex_get_ex(ospmutex, pmutex, 0);
}
apr_status_t apr_os_proc_mutex_put_ex(apr_proc_mutex_t **pmutex, apr_os_proc_mutex_t *ospmutex, apr_lockmech_e mech,
                                      int register_cleanup, apr_pool_t *cont) {
    if (!cont) return APR_ENOPOOL;
    apr_lockmech_e m = resolve_mech(mech);
    if (m == APR_LOCK_PROC_PTHREAD) return APR_ENOTIMPL;
    if (!*pmutex) *pmutex = apr_pcalloc(cont, sizeof **pmutex);
    apr_proc_mutex_t *p = *pmutex;
    p->pool = cont;
    p->mech = m;
    p->fd = p->semid = -1;
    p->psem = 0;
    if (m == APR_LOCK_SYSVSEM) p->semid = ospmutex->crossproc;
    else if (m == APR_LOCK_POSIXSEM) p->psem = ospmutex->psem_interproc;
    else p->fd = ospmutex->crossproc;
    if (register_cleanup) apr_pool_cleanup_register(cont, p, apr_proc_mutex_cleanup, apr_pool_cleanup_null);
    return APR_SUCCESS;
}
apr_status_t apr_os_proc_mutex_put(apr_proc_mutex_t **pmutex, apr_os_proc_mutex_t *ospmutex, apr_pool_t *cont) {
    return apr_os_proc_mutex_put_ex(pmutex, ospmutex, APR_LOCK_DEFAULT, 0, cont);
}

/* ---------------------------------------------------------------- trava global */
static apr_status_t global_limpa(void *d) {
    apr_global_mutex_t *g = d;
    apr_status_t rv = APR_SUCCESS;
    if (g->proc_mutex) { rv = apr_proc_mutex_destroy(g->proc_mutex); g->proc_mutex = 0; }
    if (g->thread_mutex) {
        apr_status_t r2 = apr_thread_mutex_destroy(g->thread_mutex);
        if (rv == APR_SUCCESS) rv = r2;
        g->thread_mutex = 0;
    }
    return rv;
}
apr_status_t apr_global_mutex_create(apr_global_mutex_t **mutex, const char *fname, apr_lockmech_e mech,
                                     apr_pool_t *pool) {
    apr_global_mutex_t *g = apr_pcalloc(pool, sizeof *g);
    g->pool = pool;
    apr_status_t rv = apr_proc_mutex_create(&g->proc_mutex, fname, mech, pool);
    if (rv != APR_SUCCESS) return rv;
    rv = apr_thread_mutex_create(&g->thread_mutex,
                                 mech == APR_LOCK_DEFAULT_TIMED ? APR_THREAD_MUTEX_TIMED : APR_THREAD_MUTEX_DEFAULT, pool);
    if (rv != APR_SUCCESS) { apr_proc_mutex_destroy(g->proc_mutex); return rv; }
    apr_pool_cleanup_register(pool, g, global_limpa, apr_pool_cleanup_null);
    *mutex = g;
    return APR_SUCCESS;
}
apr_status_t apr_global_mutex_child_init(apr_global_mutex_t **mutex, const char *fname, apr_pool_t *pool) {
    return apr_proc_mutex_child_init(&(*mutex)->proc_mutex, fname, pool);
}
apr_status_t apr_global_mutex_lock(apr_global_mutex_t *mutex) {
    apr_status_t rv = apr_thread_mutex_lock(mutex->thread_mutex);
    if (rv != APR_SUCCESS) return rv;
    rv = apr_proc_mutex_lock(mutex->proc_mutex);
    if (rv != APR_SUCCESS) apr_thread_mutex_unlock(mutex->thread_mutex);
    return rv;
}
apr_status_t apr_global_mutex_trylock(apr_global_mutex_t *mutex) {
    apr_status_t rv = apr_thread_mutex_trylock(mutex->thread_mutex);
    if (rv != APR_SUCCESS) return rv;
    rv = apr_proc_mutex_trylock(mutex->proc_mutex);
    if (rv != APR_SUCCESS) apr_thread_mutex_unlock(mutex->thread_mutex);
    return rv;
}
apr_status_t apr_global_mutex_timedlock(apr_global_mutex_t *mutex, apr_interval_time_t timeout) {
    apr_time_t ini = agora_us();
    apr_status_t rv = timeout < 0 ? apr_thread_mutex_lock(mutex->thread_mutex)
                                  : mos_apr12e_trava_ate(&mutex->thread_mutex->mutex, timeout);
    if (rv != APR_SUCCESS) return rv;
    apr_interval_time_t resta = timeout < 0 ? -1 : timeout - (agora_us() - ini);
    if (timeout >= 0 && resta < 0) resta = 0;
    rv = apr_proc_mutex_timedlock(mutex->proc_mutex, resta);
    if (rv != APR_SUCCESS) apr_thread_mutex_unlock(mutex->thread_mutex);
    return rv;
}
apr_status_t apr_global_mutex_unlock(apr_global_mutex_t *mutex) {
    apr_status_t rv = apr_proc_mutex_unlock(mutex->proc_mutex);
    apr_status_t r2 = apr_thread_mutex_unlock(mutex->thread_mutex);
    return rv != APR_SUCCESS ? rv : r2;
}
apr_status_t apr_global_mutex_destroy(apr_global_mutex_t *mutex) {
    apr_pool_cleanup_kill(mutex->pool, mutex, global_limpa);
    return global_limpa(mutex);
}
const char *apr_global_mutex_lockfile(apr_global_mutex_t *mutex) { return apr_proc_mutex_lockfile(mutex->proc_mutex); }
apr_lockmech_e apr_global_mutex_mech(apr_global_mutex_t *mutex) { return apr_proc_mutex_mech(mutex->proc_mutex); }
const char *apr_global_mutex_name(apr_global_mutex_t *mutex) { return apr_proc_mutex_name(mutex->proc_mutex); }
apr_pool_t *apr_global_mutex_pool_get(const apr_global_mutex_t *g) { return g->pool; }
apr_status_t apr_global_mutex_perms_set(void *d, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid) {
    apr_global_mutex_t *g = d;
    return apr_proc_mutex_perms_set(g->proc_mutex, perms, uid, gid);
}
apr_status_t apr_os_global_mutex_get(apr_os_global_mutex_t *ospmutex, apr_global_mutex_t *pmutex) {
    ospmutex->pool = pmutex->pool;
    ospmutex->proc_mutex = pmutex->proc_mutex;
    ospmutex->thread_mutex = pmutex->thread_mutex;
    return APR_SUCCESS;
}
