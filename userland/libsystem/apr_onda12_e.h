/*
 * mOS libSystem — libapr-1, parte de E/S (arquivos, pastas, mmap, shm, rede, poll, threads, processos): estruturas
 * internas compartilhadas pelos arquivos apr_onda12_e_*.c. Código original do mOS, escrito a partir das declarações
 * públicas do APR (apr_onda12.h). Os nomes mos_apr12e_* só servem aos arquivos apr_onda12_e_*.c.
 */
#ifndef MOS_APR_ONDA12_E_H
#define MOS_APR_ONDA12_E_H
#include "apr_onda12.h"

/* do SDK do macOS, fora do tclapr_sis_onda12.h */
#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#endif
#ifndef X_OK
#define X_OK 1
#endif
#ifndef SIOCATMARK
#define SIOCATMARK 0x40047307UL                          /* _IOR('s', 7, int) */
#endif
#ifndef MCAST_JOIN_SOURCE_GROUP
#define MCAST_JOIN_SOURCE_GROUP 82
#define MCAST_LEAVE_SOURCE_GROUP 83
#endif
struct flock { off_t l_start, l_len; pid_t l_pid; short l_type, l_whence; };
struct ip_mreq_source { struct in_addr imr_multiaddr, imr_sourceaddr, imr_interface; };
#pragma pack(push, 4)
struct group_source_req { unsigned gsr_interface; struct sockaddr_storage gsr_group, gsr_source; };
#pragma pack(pop)
extern char **environ;
int posix_spawnattr_init(posix_spawnattr_t *a);
int posix_spawnattr_destroy(posix_spawnattr_t *a);
int posix_spawnattr_setflags(posix_spawnattr_t *a, short f);
int posix_spawnattr_setsigdefault(posix_spawnattr_t *a, const sigset_t *s);
int posix_spawn_file_actions_addchdir_np(posix_spawn_file_actions_t *fa, const char *p);
int posix_spawn_file_actions_addopen(posix_spawn_file_actions_t *fa, int fd, const char *p, int fl, mode_t m);
sem_t *sem_open(const char *n, int fl, ...);
int sem_close(sem_t *s);
int sem_unlink(const char *n);
int sem_wait(sem_t *s);
int sem_trywait(sem_t *s);
int sem_post(sem_t *s);
int fchown(int fd, uid_t u, gid_t g);
int setuid(uid_t u);
int setgid(gid_t g);
int initgroups(const char *n, int g);
#define MOS_SEM_FAILED ((sem_t *)-1)

#define MOS_APR12E_BUFSIZE 4096                           /* APR_FILE_DEFAULT_BUFSIZE */

struct apr_file_t {
    apr_pool_t *pool;
    int filedes;
    char *fname;
    apr_int32_t flags;
    int eof_hit;
    int is_pipe;
    apr_interval_time_t timeout;
    int blocking;                                         /* 1 bloqueante, 0 O_NONBLOCK */
    int ungetchar;                                        /* -1: nenhum */
    int buffered;
    char *buffer;
    apr_size_t bufsize, bufpos, dataRead;
    int direction;                                        /* 0 leitura, 1 escrita */
    apr_off_t filePtr;                                    /* posição do kernel */
    apr_thread_mutex_t *mutex;
    int cleanup_on;                                       /* a limpeza do pool está registrada */
};

struct apr_dir_t { apr_pool_t *pool; char *dirname; DIR *dirstruct; struct dirent *entry; };

struct apr_socket_t {
    apr_pool_t *pool;
    int socketdes;
    int type, protocol;
    apr_sockaddr_t *local_addr, *remote_addr;
    apr_interval_time_t timeout;
    int local_port_unknown, local_interface_unknown, remote_addr_unknown;
    apr_int32_t options;
    apr_int32_t inherit;
};

struct apr_thread_mutex_t { apr_pool_t *pool; pthread_mutex_t mutex; unsigned flags; };

/* utilitários comuns (apr_onda12_e_arq.c) */
apr_status_t mos_apr12e_erro(void);                       /* errno atual */
mode_t mos_apr12e_perms2mode(apr_fileperms_t p);
apr_fileperms_t mos_apr12e_mode2perms(mode_t m);
apr_time_t mos_apr12e_ts(long s, long ns);
void mos_apr12e_finfo(apr_finfo_t *f, const struct stat *st, apr_int32_t wanted, apr_pool_t *p);
apr_status_t mos_apr12e_espera(int fd, int ler, apr_interval_time_t t);  /* poll até o fd ficar pronto */
apr_status_t mos_apr12e_bloqueio(int fd, int bloqueante);
apr_status_t mos_apr12e_arq_novo(apr_file_t **f, int fd, const char *nome, apr_int32_t flags, apr_pool_t *p,
                                 int limpeza);
apr_status_t mos_apr12e_arq_limpa(void *f);
/* threads (apr_onda12_e_thr.c): trylock com recuo até o prazo */
apr_status_t mos_apr12e_trava_ate(pthread_mutex_t *m, apr_interval_time_t timeout);
/* rede (apr_onda12_e_rede.c) */
void mos_apr12e_sa_vars(apr_sockaddr_t *sa, int family, apr_port_t port);
unsigned short mos_apr12e_hs(unsigned short v);           /* htons/ntohs */
#endif
