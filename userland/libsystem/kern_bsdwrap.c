/*
 * mOS libSystem — libsystem_kernel: os stubs BSD com dois sublinhados (__open, __read_nocancel, __sigaction...).
 *
 * No macOS estes nomes são as entradas cruas das syscalls (Libsyscall): o libc da Apple chama __open, o libpthread
 * chama __bsdthread_create, o malloc chama __mmap. Um app que importa um deles direto pula o libc. Aqui cada um vai
 * para a função pública do libSystem do mOS, que já fala com o kernel pelo int 0x80 (kernel/include/syscall.h) e
 * devolve -1 com errno, que é o contrato dos stubs da Apple (cerror). As variantes _nocancel são as mesmas
 * chamadas: o mOS não tem ponto de cancelamento de pthread dentro das syscalls.
 *
 * O que o kernel do mOS não tem (MAC framework, workqueue do kernel, psynch, shared region, Skywalk) devolve o
 * errno que o XNU devolve quando o recurso não está no kernel: ENOSYS para a MAC framework (CONFIG_MACF ausente),
 * ENOTSUP para o resto. Nenhuma syscall nova no kernel.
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
#define E_TIMEDOUT 60
#define E_NOSYS 78

static long fail(int e) { *__error() = e; return -1; }

/* ---- o que já existe no libSystem (protótipos frouxos: o build usa -Wno-incompatible-library-redeclaration) */
int accept(int, void *, u32 *);
int bind(int, const void *, u32);
int connect(int, const void *, u32);
int listen(int, int);
int getpeername(int, void *, u32 *);
int getsockname(int, void *, u32 *);
int socketpair(int, int, int, int *);
long sendmsg(int, const void *, int);
long sendto(int, const void *, size_t, int, const void *, u32);
long recvfrom(int, void *, size_t, int, void *, u32 *);
long recvmsg(int, void *, int);
int open(const char *, int, ...);
int openat(int, const char *, int, ...);
int close(int);
long read(int, void *, size_t);
long write(int, const void *, size_t);
long readv(int, const void *, int);
long writev(int, const void *, int);
long pread(int, void *, size_t, long);
long pwrite(int, const void *, size_t, long);
long preadv(int, const void *, int, long);
long pwritev(int, const void *, int, long);
long lseek(int, long, int);
void *mmap(void *, size_t, int, int, int, long);
int munmap(void *, size_t);
int mprotect(void *, size_t, int);
int msync(void *, size_t, int);
int fcntl(int, int, ...);
int ioctl(int, unsigned long, ...);
int fsync(int);
int poll(void *, unsigned, int);
int select(int, void *, void *, void *, void *);
int pselect(int, void *, void *, void *, const void *, const void *);
int sigaction(int, const void *, void *);
int sigaltstack(const void *, void *);
int sigsuspend(const u32 *);
int sigwait(const u32 *, int *);
int pthread_sigmask(int, const u32 *, u32 *);
int kill(int, int);
int rename(const char *, const char *);
int renameat(int, const char *, int, const char *);
int renameatx_np(int, const char *, int, const char *, unsigned);
int unlink(const char *);
int unlinkat(int, const char *, int);
int rmdir(const char *);
int mkdir(const char *, unsigned short);
int mkfifo(const char *, unsigned short);
int chmod(const char *, unsigned short);
int fchmod(int, unsigned short);
int fchmodat(int, const char *, unsigned short, int);
int chown(const char *, u32, u32);
int fchown(int, u32, u32);
int lchown(const char *, u32, u32);
int getattrlist(const char *, void *, void *, size_t, unsigned);
int setattrlist(const char *, void *, void *, size_t, unsigned);
int getrlimit(int, void *);
int setrlimit(int, const void *);
int setpriority(int, u32, int);
int setreuid(u32, u32);
int setregid(u32, u32);
int gettimeofday(void *, void *);
int settimeofday(const void *, const void *);
char *getlogin(void);
unsigned short umask(unsigned short);
int execve(const char *, char *const *, char *const *);
int fork(void);
__attribute__((noreturn)) void _exit(int);
int wait4(int, int *, int, void *);
int waitid(int, u32, void *, int);
int sysctl(int *, u32, void *, size_t *, void *, size_t);
int sysctlbyname(const char *, void *, size_t *, void *, size_t);
int pipe(int *);
int gethostuuid(u8 *, const void *);
int pthread_chdir_np(const char *);
int pthread_kill(unsigned long, int);
unsigned long pthread_from_mach_thread_np(u32);
int posix_spawn(int *, const char *, const void *, const void *, char *const *, char *const *);
int stat64(const char *, void *);
int fstat64(int, void *);
int lstat64(const char *, void *);
int stat(const char *, void *);
int fstat(int, void *);
int lstat(const char *, void *);
int aio_suspend(const void *const *, int, const void *);
long ptrace(int, int, void *, int);
int access(const char *, int);
int getpid(void);
u32 getuid(void);
u32 getgid(void);
u32 geteuid(void);
int msgctl(int, int, void *);
int msgget(long, int);
int msgsnd(int, const void *, size_t, int);
long msgrcv(int, void *, size_t, long, int);
int semctl(int, int, int, ...);
int semget(long, int, int);
int semop(int, void *, size_t);
int shmctl(int, int, void *);
void *shmat(int, const void *, int);
int shmdt(const void *);
int shmget(long, size_t, int);
void *sem_open(const char *, int, ...);
int sem_wait(void *);
int shm_open(const char *, int, ...);
int semaphore_signal(u32);
int semaphore_wait(u32);
int semaphore_timedwait(u32, u64);
int pthread_create(unsigned long *, const void *, void *(*)(void *), void *);
u64 mach_absolute_time(void);
int clock_gettime(int, void *);
int nanosleep(const void *, void *);
int proc_pidinfo(int, int, u64, void *, int);
int proc_listpids(u32, u32, void *, int);
int proc_pidfdinfo(int, int, int, void *, int);
int proc_pid_rusage(int, int, void *);
size_t strlen(const char *);
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);

/* ---- rede */
int __accept(int s, void *a, u32 *l) { return accept(s, a, l); }
int __accept_nocancel(int s, void *a, u32 *l) { return accept(s, a, l); }
int __bind(int s, const void *a, u32 l) { return bind(s, a, l); }
int __connect(int s, const void *a, u32 l) { return connect(s, a, l); }
int __connect_nocancel(int s, const void *a, u32 l) { return connect(s, a, l); }
int __listen(int s, int b) { return listen(s, b); }
int __getpeername(int s, void *a, u32 *l) { return getpeername(s, a, l); }
int __getsockname(int s, void *a, u32 *l) { return getsockname(s, a, l); }
int __socketpair(int d, int t, int p, int *sv) { return socketpair(d, t, p, sv); }
long __sendmsg(int s, const void *m, int f) { return sendmsg(s, m, f); }
long __sendmsg_nocancel(int s, const void *m, int f) { return sendmsg(s, m, f); }
long __sendto(int s, const void *b, size_t n, int f, const void *a, u32 l) { return sendto(s, b, n, f, a, l); }
long __sendto_nocancel(int s, const void *b, size_t n, int f, const void *a, u32 l) { return sendto(s, b, n, f, a, l); }
long __recvfrom(int s, void *b, size_t n, int f, void *a, u32 *l) { return recvfrom(s, b, n, f, a, l); }
long __recvfrom_nocancel(int s, void *b, size_t n, int f, void *a, u32 *l) { return recvfrom(s, b, n, f, a, l); }
long __recvmsg(int s, void *m, int f) { return recvmsg(s, m, f); }
long __recvmsg_nocancel(int s, void *m, int f) { return recvmsg(s, m, f); }

/* ---- arquivos */
int __open(const char *p, int fl, int mode) { return open(p, fl, mode); }
int __open_nocancel(const char *p, int fl, int mode) { return open(p, fl, mode); }
int __openat(int d, const char *p, int fl, int mode) { return openat(d, p, fl, mode); }
int __openat_nocancel(int d, const char *p, int fl, int mode) { return openat(d, p, fl, mode); }
/* classe de proteção de dados: o mOS não cifra por arquivo, a classe não muda nada no acesso */
int __open_dprotected_np(const char *p, int fl, int cls, int dpflags, int mode) { (void)cls; (void)dpflags; return open(p, fl, mode); }
int __openat_dprotected_np(int d, const char *p, int fl, int cls, int dpflags, int mode) { (void)cls; (void)dpflags; return openat(d, p, fl, mode); }
int openat_dprotected_np(int d, const char *p, int fl, int cls, int dpflags, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, dpflags);
    int mode = (fl & 0x200) ? __builtin_va_arg(ap, int) : 0;     /* O_CREAT */
    __builtin_va_end(ap);
    (void)cls; (void)dpflags;
    return openat(d, p, fl, mode);
}
/* *_extended: o kauth_filesec (ACL) é opcional; o mOS não tem ACL, então só uid/gid/mode valem. uid/gid -1 = mantém. */
static int apply_owner(const char *p, int fd, u32 uid, u32 gid) {
    if (uid == 0xffffffffu && gid == 0xffffffffu) return 0;
    return p ? chown(p, uid, gid) : fchown(fd, uid, gid);
}
int __open_extended(const char *p, int fl, u32 uid, u32 gid, int mode, void *xsec) {
    (void)xsec;
    int fd = open(p, fl, mode);
    if (fd >= 0 && (fl & 0x200)) apply_owner(0, fd, uid, gid);
    return fd;
}
int __chmod(const char *p, unsigned short m) { return chmod(p, m); }
int __fchmod(int fd, unsigned short m) { return fchmod(fd, m); }
int __fchmodat(int d, const char *p, unsigned short m, int fl) { return fchmodat(d, p, m, fl); }
int __chmod_extended(const char *p, u32 uid, u32 gid, int mode, void *xsec) {
    (void)xsec;
    if (mode != -1 && chmod(p, (unsigned short)mode) < 0) return -1;
    return apply_owner(p, -1, uid, gid);
}
int __fchmod_extended(int fd, u32 uid, u32 gid, int mode, void *xsec) {
    (void)xsec;
    if (mode != -1 && fchmod(fd, (unsigned short)mode) < 0) return -1;
    return apply_owner(0, fd, uid, gid);
}
int __mkdir_extended(const char *p, u32 uid, u32 gid, int mode, void *xsec) {
    (void)xsec;
    if (mkdir(p, (unsigned short)mode) < 0) return -1;
    apply_owner(p, -1, uid, gid);
    return 0;
}
int __mkfifo_extended(const char *p, u32 uid, u32 gid, int mode, void *xsec) {
    (void)xsec;
    if (mkfifo(p, (unsigned short)mode) < 0) return -1;
    apply_owner(p, -1, uid, gid);
    return 0;
}
int __umask_extended(int m, void *xsec) { (void)xsec; return umask((unsigned short)m); }
/* stat*_extended: sem ACL, o tamanho do filesec volta 0 */
static int no_xsec(int r, size_t *xsize) { if (r == 0 && xsize) *xsize = 0; return r; }
int __stat_extended(const char *p, void *st, void *xsec, size_t *xs) { (void)xsec; return no_xsec(stat(p, st), xs); }
int __lstat_extended(const char *p, void *st, void *xsec, size_t *xs) { (void)xsec; return no_xsec(lstat(p, st), xs); }
int __fstat_extended(int fd, void *st, void *xsec, size_t *xs) { (void)xsec; return no_xsec(fstat(fd, st), xs); }
int __stat64_extended(const char *p, void *st, void *xsec, size_t *xs) { (void)xsec; return no_xsec(stat64(p, st), xs); }
int __lstat64_extended(const char *p, void *st, void *xsec, size_t *xs) { (void)xsec; return no_xsec(lstat64(p, st), xs); }
int __fstat64_extended(int fd, void *st, void *xsec, size_t *xs) { (void)xsec; return no_xsec(fstat64(fd, st), xs); }
int __close_nocancel(int fd) { return close(fd); }
long __read_nocancel(int fd, void *b, size_t n) { return read(fd, b, n); }
long __write_nocancel(int fd, const void *b, size_t n) { return write(fd, b, n); }
long __readv_nocancel(int fd, const void *v, int n) { return readv(fd, v, n); }
long __writev_nocancel(int fd, const void *v, int n) { return writev(fd, v, n); }
long __pread_nocancel(int fd, void *b, size_t n, long o) { return pread(fd, b, n, o); }
long __pwrite_nocancel(int fd, const void *b, size_t n, long o) { return pwrite(fd, b, n, o); }
long __preadv_nocancel(int fd, const void *v, int n, long o) { return preadv(fd, v, n, o); }
long __pwritev_nocancel(int fd, const void *v, int n, long o) { return pwritev(fd, v, n, o); }
long __lseek(int fd, long o, int w) { return lseek(fd, o, w); }
int __fsync_nocancel(int fd) { return fsync(fd); }
int __fcntl(int fd, int cmd, long arg) { return fcntl(fd, cmd, arg); }
int __fcntl_nocancel(int fd, int cmd, long arg) { return fcntl(fd, cmd, arg); }
int __ioctl(int fd, unsigned long req, void *arg) { return ioctl(fd, req, arg); }
int __poll_nocancel(void *fds, unsigned n, int ms) { return poll(fds, n, ms); }
int __select(int n, void *r, void *w, void *e, void *tv) { return select(n, r, w, e, tv); }
int __select_nocancel(int n, void *r, void *w, void *e, void *tv) { return select(n, r, w, e, tv); }
int __pselect(int n, void *r, void *w, void *e, const void *ts, const void *m) { return pselect(n, r, w, e, ts, m); }
int __pselect_nocancel(int n, void *r, void *w, void *e, const void *ts, const void *m) { return pselect(n, r, w, e, ts, m); }
int __rename(const char *a, const char *b) { return rename(a, b); }
int __renameat(int da, const char *a, int db, const char *b) { return renameat(da, a, db, b); }
int __renameatx_np(int da, const char *a, int db, const char *b, unsigned fl) { return renameatx_np(da, a, db, b, fl); }
int __unlink(const char *p) { return unlink(p); }
int __unlinkat(int d, const char *p, int fl) { return unlinkat(d, p, fl); }
int __rmdir(const char *p) { return rmdir(p); }
int __lchown(const char *p, u32 u, u32 g) { return lchown(p, u, g); }
/* delete(2)/carbon_delete: a remoção do Carbon (sem a regra de "arquivo ocupado" do HFS clássico) */
int __delete(const char *p) { return unlink(p); }
int __carbon_delete(const char *p) { return unlink(p); }
int __getattrlist(const char *p, void *al, void *b, size_t n, unsigned o) { return getattrlist(p, al, b, n, o); }
int __setattrlist(const char *p, void *al, void *b, size_t n, unsigned o) { return setattrlist(p, al, b, n, o); }
int __aio_suspend_nocancel(const void *const *l, int n, const void *ts) { return aio_suspend(l, n, ts); }

/* copyfile(2) (a syscall, não o copyfile(3) do libc): copia o conteúdo de from para to. mode é o modo do arquivo
 * criado; CPF_OVERWRITE (1) deixa substituir um destino que já existe. */
int __copyfile(const char *from, const char *to, int mode, int flags) {
    int in = open(from, 0, 0);
    if (in < 0) return -1;
    int fl = 0x1 | 0x200 | 0x400 | ((flags & 1) ? 0 : 0x800);   /* O_WRONLY|O_CREAT|O_TRUNC|(O_EXCL sem overwrite) */
    int out = open(to, fl, mode ? mode : 0644);
    if (out < 0) { int e = *__error(); close(in); return (int)fail(e); }
    char buf[16384];
    long n;
    while ((n = read(in, buf, sizeof buf)) > 0) {
        long off = 0;
        while (off < n) {
            long w = write(out, buf + off, (size_t)(n - off));
            if (w <= 0) { int e = *__error(); close(in); close(out); return (int)fail(e ? e : 5); }
            off += w;
        }
    }
    int e = n < 0 ? *__error() : 0;
    close(in);
    close(out);
    return e ? (int)fail(e) : 0;
}

/* accessx_np / __access_extended: a lista começa com os descritores; ad_name_offset aponta o nome a partir do
 * começo do buffer (0 = o mesmo nome do anterior). O resultado de cada um vai em results (0 ou errno). */
typedef struct { u32 ad_name_offset; int ad_flags; int ad_pad[2]; } accessx_desc_t;
int accessx_np(const accessx_desc_t *ads, size_t size, int *results, u32 uid) {
    (void)uid;
    if (!ads || !results || size < sizeof *ads) return (int)fail(E_INVAL);
    size_t n = ads[0].ad_name_offset / sizeof *ads;
    if (n == 0 || n * sizeof *ads > size) return (int)fail(E_INVAL);
    const char *name = 0;
    for (size_t i = 0; i < n; i++) {
        if (ads[i].ad_name_offset) {
            if (ads[i].ad_name_offset >= size) return (int)fail(E_INVAL);
            name = (const char *)ads + ads[i].ad_name_offset;
        }
        if (!name) return (int)fail(E_INVAL);
        /* _READ_OK 1<<9, _WRITE_OK 1<<10, _EXECUTE_OK 1<<11, _DELETE_OK 1<<12 -> R_OK/W_OK/X_OK; o resto é ACL */
        int f = ads[i].ad_flags, m = f & 7;
        if (f & (1 << 9)) m |= 4;
        if (f & ((1 << 10) | (1 << 12))) m |= 2;
        if (f & (1 << 11)) m |= 1;
        results[i] = access(name, m) == 0 ? 0 : *__error();
    }
    return 0;
}
int __access_extended(const accessx_desc_t *ads, size_t size, int *results, u32 uid) { return accessx_np(ads, size, results, uid); }

/* ---- memória */
void *__mmap(void *a, size_t n, int prot, int fl, int fd, long off) { return mmap(a, n, prot, fl, fd, off); }
int __munmap(void *a, size_t n) { return munmap(a, n); }
int __mprotect(void *a, size_t n, int p) { return mprotect(a, n, p); }
int __msync(void *a, size_t n, int f) { return msync(a, n, f); }
int __msync_nocancel(void *a, size_t n, int f) { return msync(a, n, f); }

/* ---- pipes: __pipe() devolve os dois fds em rax e rdx (x0/x1 no arm64), que é o retorno de um __int128 */
unsigned __int128 __pipe(void) {
    int fds[2];
    if (pipe(fds) < 0) return (unsigned __int128)(u64)-1;
    return (unsigned __int128)(u32)fds[0] | ((unsigned __int128)(u32)fds[1] << 64);
}
#define D_O_NONBLOCK 0x4
#define D_O_CLOEXEC 0x1000000
static int fd_flags(int fd, int flags) {
    if ((flags & D_O_CLOEXEC) && fcntl(fd, 2, 1) < 0) return -1;              /* F_SETFD, FD_CLOEXEC */
    if (flags & D_O_NONBLOCK) {
        int fl = fcntl(fd, 3, 0);                                             /* F_GETFL */
        if (fl < 0 || fcntl(fd, 4, fl | D_O_NONBLOCK) < 0) return -1;        /* F_SETFL */
    }
    return 0;
}
int pipe2(int *fds, int flags) {
    if (!fds) return (int)fail(E_FAULT);
    if (flags & ~(D_O_NONBLOCK | D_O_CLOEXEC)) return (int)fail(E_INVAL);
    if (pipe(fds) < 0) return -1;
    if (fd_flags(fds[0], flags) < 0 || fd_flags(fds[1], flags) < 0) {
        int e = *__error();
        close(fds[0]); close(fds[1]);
        return (int)fail(e);
    }
    return 0;
}
int __pipe2(int *fds, int flags) { return pipe2(fds, flags); }
int dup2(int, int);
int dup3(int oldfd, int newfd, int flags) {
    if (oldfd == newfd) return (int)fail(E_INVAL);
    if (flags & ~D_O_CLOEXEC) return (int)fail(E_INVAL);
    int r = dup2(oldfd, newfd);
    if (r >= 0 && (flags & D_O_CLOEXEC)) fcntl(r, 2, 1);
    return r;
}

/* ---- processos e identidade */
int __getpid(void) { return getpid(); }
int __kill(int pid, int sig, int posix) { (void)posix; return kill(pid, sig); }
int __execve(const char *p, char *const *a, char *const *e) { return execve(p, a, e); }
int __mac_execve(const char *p, char *const *a, char *const *e, void *label) { (void)label; return execve(p, a, e); }
__attribute__((noreturn)) void __exit(int code) { _exit(code); }
int __fork(void) { return fork(); }
/* vfork por um wrapper não pode compartilhar a pilha (o filho voltaria pelo quadro do wrapper): é fork, que o POSIX
 * permite no lugar de vfork */
int __vfork(void) { return fork(); }
int __wait4(int pid, int *st, int o, void *ru) { return wait4(pid, st, o, ru); }
int __wait4_nocancel(int pid, int *st, int o, void *ru) { return wait4(pid, st, o, ru); }
int __waitid_nocancel(int t, u32 id, void *info, int o) { return waitid(t, id, info, o); }
int __getrlimit(int r, void *l) { return getrlimit(r, l); }
int __setrlimit(int r, const void *l) { return setrlimit(r, l); }
int __setpriority(int w, u32 who, int p) { return setpriority(w, who, p); }
int __setreuid(u32 r, u32 e) { return setreuid(r, e); }
int __setregid(u32 r, u32 e) { return setregid(r, e); }
int __getlogin(char *buf, u32 len) {
    const char *s = getlogin();
    if (!buf) return (int)fail(E_FAULT);
    if (!s) s = "";
    size_t n = strlen(s);
    if (n + 1 > len) return (int)fail(E_RANGE);
    memcpy(buf, s, n + 1);
    return 0;
}
int __setlogin(const char *name) { (void)name; return (int)fail(geteuid() == 0 ? E_NOTSUP : E_PERM); }
/* identidade por thread (pthread_setugid_np / settid): o kernel do mOS só tem a do processo. Sem identidade
 * assumida, gettid é ESRCH, como no XNU. */
int __gettid(u32 *uid, u32 *gid) { (void)uid; (void)gid; return (int)fail(E_SRCH); }
int __settid(u32 uid, u32 gid) {
    if (uid == 0xffffffffu - 99 && gid == 0xffffffffu - 99) return 0;          /* KAUTH_UID_NONE: volta à do processo */
    return (int)fail(geteuid() == 0 ? E_NOTSUP : E_PERM);
}
int __settid_with_pid(int pid, int assume) { (void)pid; (void)assume; return (int)fail(geteuid() == 0 ? E_NOTSUP : E_PERM); }
int pthread_setugid_np(u32 uid, u32 gid) { return __settid(uid, gid); }
/* grupos suplementares "sgroups" e "wgroups" (Open Directory): o mOS não tem; a lista é vazia */
int __getsgroups(int *setlen, u8 *guids) { (void)guids; if (!setlen) return (int)fail(E_FAULT); *setlen = 0; return 0; }
int __getwgroups(int *setlen, u8 *guids) { (void)guids; if (!setlen) return (int)fail(E_FAULT); *setlen = 0; return 0; }
int __setsgroups(int setlen, const u8 *guids) { (void)guids; return setlen == 0 ? 0 : (int)fail(geteuid() == 0 ? E_NOTSUP : E_PERM); }
int __setwgroups(int setlen, const u8 *guids) { (void)guids; return setlen == 0 ? 0 : (int)fail(geteuid() == 0 ? E_NOTSUP : E_PERM); }
int getsgroups_np(int *setlen, u8 *guids) { return __getsgroups(setlen, guids); }
int getwgroups_np(int *setlen, u8 *guids) { return __getwgroups(setlen, guids); }
int setsgroups_np(int setlen, const u8 *guids) { return __setsgroups(setlen, guids); }
int setwgroups_np(int setlen, const u8 *guids) { return __setwgroups(setlen, guids); }
int __initgroups(u32 n, const u32 *gids, u32 muid) { (void)n; (void)gids; (void)muid; return (int)fail(geteuid() == 0 ? E_NOTSUP : E_PERM); }
int __gethostuuid(u8 *uuid, const void *timeout) { return gethostuuid(uuid, timeout); }
/* identitysvc é o canal do memberd/opendirectoryd com o kernel: não há esse serviço */
int __identitysvc(int op, void *msg) { (void)op; (void)msg; return (int)fail(E_NOTSUP); }
long __ptrace(int req, int pid, void *addr, int data) { return ptrace(req, pid, addr, data); }
int __reboot(int howto, const char *msg) { (void)howto; (void)msg; return (int)fail(geteuid() == 0 ? E_NOTSUP : E_PERM); }

/* posix_spawn(2): o descritor de argumentos do kernel da Apple (_posix_spawn_args_desc) é privado dele; aqui o
 * spawn sai com os atributos e ações padrão */
int __posix_spawn(int *pid, const char *path, const void *argsdesc, char *const *argv, char *const *envp) {
    (void)argsdesc;
    int r = posix_spawn(pid, path, 0, 0, argv, envp);
    return r ? (int)fail(r) : 0;
}

/* ---- tempo */
int __gettimeofday(void *tv, void *tz, u64 *mach_time) {
    int r = gettimeofday(tv, tz);
    if (r == 0 && mach_time) *mach_time = mach_absolute_time();
    return r;
}
int __settimeofday(const void *tv, const void *tz) { return settimeofday(tv, tz); }
/* o commpage do mOS não tem a hora pronta: 0 = preenchido, como o __commpage_gettimeofday da Apple */
int __commpage_gettimeofday(void *tv) { return gettimeofday(tv, 0) == 0 ? 0 : 1; }
/* bridge do T2 (BridgeOS): não há; o XNU devolve 0 sem o par */
u64 __mach_bridge_remote_time(u64 local) { (void)local; return 0; }
u64 __thread_selfid(void) { return (u64)SYS0(SYS_GETTID); }
/* tempo de CPU da thread em ns (thread_selfusage) */
u64 __thread_selfusage(void) {
    struct { long s, ns; } ts = { 0, 0 };
    if (clock_gettime(16, &ts) == 0) return (u64)ts.s * 1000000000ull + (u64)ts.ns;   /* CLOCK_THREAD_CPUTIME_ID */
    return mach_absolute_time();
}

/* ---- sinais */
/* struct __sigaction do kernel: tem o trampolim antes da máscara; o mOS tem o restorer próprio */
typedef struct { void *handler; void *tramp; u32 mask; int flags; } ksigaction_t;
typedef struct { void *handler; u32 mask; int flags; } usigaction_t;
int __sigaction(int sig, const ksigaction_t *nsa, usigaction_t *osa) {
    usigaction_t n;
    if (nsa) { n.handler = nsa->handler; n.mask = nsa->mask; n.flags = nsa->flags; }
    return sigaction(sig, nsa ? &n : 0, osa);
}
int __sigaltstack(const void *ss, void *oss) { return sigaltstack(ss, oss); }
int __sigsuspend(u32 mask) { return sigsuspend(&mask); }
int __sigsuspend_nocancel(u32 mask) { return sigsuspend(&mask); }
int __sigwait(const u32 *set, int *sig) { int r = sigwait(set, sig); return r ? (int)fail(r) : 0; }
int ____sigwait_nocancel(const u32 *set, int *sig) { return __sigwait(set, sig); }
int __pthread_sigmask(int how, const u32 *set, u32 *oset) { int r = pthread_sigmask(how, set, oset); return r ? (int)fail(r) : 0; }
/* __sigreturn é o fim do trampolim de sinal do libc da Apple; no mOS o tratador volta pelo restorer do libSystem
 * (SYS_SIGRETURN). Chamado fora de um tratador, o XNU também recusa com EINVAL. */
int __sigreturn(void *uctx, int infostyle, u64 token) { (void)uctx; (void)infostyle; (void)token; return (int)fail(E_INVAL); }
/* disable_threadsignal: a thread que sai não recebe mais sinais (pthread_exit) — bloqueia todos nela */
int __disable_threadsignal(int value) {
    (void)value;
    u32 all = 0xffffffffu;
    return pthread_sigmask(1, &all, 0) ? (int)fail(E_INVAL) : 0;                 /* SIG_BLOCK */
}
int __pthread_kill(u32 port, int sig) {
    unsigned long t = pthread_from_mach_thread_np(port);
    if (!t) return E_SRCH;
    return pthread_kill(t, sig);
}
/* cancelamento marcado pelo kernel: o mOS não marca threads no kernel (pthread_cancel é do libSystem). Sem marca,
 * __pthread_canceled é EINVAL, como no XNU. */
int __pthread_canceled(int action) { (void)action; return (int)fail(E_INVAL); }
int __pthread_markcancel(u32 port) { (void)port; return (int)fail(E_NOTSUP); }
int __pthread_chdir(const char *p) { return pthread_chdir_np(p); }

/* ---- threads do libpthread da Apple (bsdthread): o pthread do mOS é o do libSystem (SYS_THREAD_CREATE) */
void *__bsdthread_create(void *(*fn)(void *), void *arg, void *stack, void *pthread, u32 flags) {
    (void)stack; (void)pthread; (void)flags;
    unsigned long t = 0;
    int r = pthread_create(&t, 0, fn, arg);
    if (r) { *__error() = r; return (void *)-1; }
    return (void *)t;
}
/* register e ctl configuram o workqueue e o QoS do kernel para o libpthread da Apple: o kernel do mOS não tem */
int __bsdthread_register(void *start, void *wqstart, int size, void *data, u64 off, u64 off2) {
    (void)start; (void)wqstart; (void)size; (void)data; (void)off; (void)off2;
    return (int)fail(E_NOTSUP);
}
int __bsdthread_ctl(u64 cmd, u64 a1, u64 a2, u64 a3) { (void)cmd; (void)a1; (void)a2; (void)a3; return (int)fail(E_NOTSUP); }
__attribute__((noreturn)) void __bsdthread_terminate(void *stack, size_t size, u32 port, u32 sem) {
    (void)stack; (void)size; (void)port;
    if (sem) semaphore_signal(sem);
    for (;;) SYS1(SYS_THREAD_EXIT, 0);
}
int __workq_open(void) { return (int)fail(E_NOTSUP); }
int __workq_kernreturn(int op, void *item, int aff, int prio) { (void)op; (void)item; (void)aff; (void)prio; return (int)fail(E_NOTSUP); }
int __kqueue_workloop_ctl(u64 cmd, u64 opts, void *addr, size_t sz) { (void)cmd; (void)opts; (void)addr; (void)sz; return (int)fail(E_NOTSUP); }
/* psynch: os mutex/cond/rwlock do kernel para o libpthread da Apple. O pthread do mOS usa futex (SYS_FUTEX_*). */
#define PSYNCH_NOTSUP(name, ...) u32 name(__VA_ARGS__) { *__error() = E_NOTSUP; return (u32)-1; }
PSYNCH_NOTSUP(__psynch_mutexwait, void *m, u32 mgen, u32 ugen, u64 tid, u32 flags)
PSYNCH_NOTSUP(__psynch_mutexdrop, void *m, u32 mgen, u32 ugen, u64 tid, u32 flags)
PSYNCH_NOTSUP(__psynch_cvbroad, void *cv, u64 cvlsgen, u64 cvudgen, u32 flags, void *m, u64 mugen, u64 tid)
PSYNCH_NOTSUP(__psynch_cvsignal, void *cv, u64 cvlsgen, u32 cvugen, int thread, void *m, u64 mugen, u64 tid, u32 flags)
PSYNCH_NOTSUP(__psynch_cvwait, void *cv, u64 cvlsgen, u32 cvugen, void *m, u64 mugen, u32 flags, i64 sec, u32 nsec)
PSYNCH_NOTSUP(__psynch_cvclrprepost, void *cv, u32 cvgen, u32 cvugen, u32 cvsgen, u32 prepocnt, u32 preposeq, u32 flags)
PSYNCH_NOTSUP(__psynch_rw_rdlock, void *rw, u32 lgen, u32 ugen, u32 rw_wc, int flags)
PSYNCH_NOTSUP(__psynch_rw_wrlock, void *rw, u32 lgen, u32 ugen, u32 rw_wc, int flags)
PSYNCH_NOTSUP(__psynch_rw_unlock, void *rw, u32 lgen, u32 ugen, u32 rw_wc, int flags)
PSYNCH_NOTSUP(__psynch_rw_unlock2, void *rw, u32 lgen, u32 ugen, u32 rw_wc, int flags)
PSYNCH_NOTSUP(__psynch_rw_longrdlock, void *rw, u32 lgen, u32 ugen, u32 rw_wc, int flags)
PSYNCH_NOTSUP(__psynch_rw_yieldwrlock, void *rw, u32 lgen, u32 ugen, u32 rw_wc, int flags)
PSYNCH_NOTSUP(__psynch_rw_downgrade, void *rw, u32 lgen, u32 ugen, u32 rw_wc, int flags)
PSYNCH_NOTSUP(__psynch_rw_upgrade, void *rw, u32 lgen, u32 ugen, u32 rw_wc, int flags)
#undef PSYNCH_NOTSUP

/* ---- sysctl e proc_info */
int __sysctl(int *name, u32 n, void *old, size_t *oldlen, void *nw, size_t newlen) { return sysctl(name, n, old, oldlen, nw, newlen); }
int __sysctlbyname(const char *name, size_t namelen, void *old, size_t *oldlen, void *nw, size_t newlen) {
    char buf[256];
    if (!name || namelen >= sizeof buf) return (int)fail(E_INVAL);
    memcpy(buf, name, namelen);
    buf[namelen] = 0;
    return sysctlbyname(buf, old, oldlen, nw, newlen);
}
/* proc_info(2): callnum 1 = LISTPIDS, 2 = PIDINFO, 3 = PIDFDINFO, 9 = PIDRUSAGE (os que o libproc do mOS atende) */
int __proc_info(int call, int pid, int flavor, u64 arg, void *buf, int size) {
    switch (call) {
    case 1: return proc_listpids((u32)pid, (u32)arg, buf, size);
    case 2: return proc_pidinfo(pid, flavor, arg, buf, size);
    case 3: return proc_pidfdinfo(pid, (int)arg, flavor, buf, size);
    case 9: return proc_pid_rusage(pid, flavor, buf);
    default: return (int)fail(E_NOTSUP);
    }
}
int __proc_info_extended_id(int call, int pid, u32 flags, u64 ext, int flavor, u64 arg, void *buf, int size) {
    (void)flags; (void)ext;
    return __proc_info(call, pid, flavor, arg, buf, size);
}
int __process_policy(int scope, int action, int policy, int subpolicy, void *attr, int target_pid, u64 target_tid) {
    (void)scope; (void)action; (void)policy; (void)subpolicy; (void)attr; (void)target_pid; (void)target_tid;
    return (int)fail(E_NOTSUP);
}

/* ---- IPC System V e POSIX: as entradas multiplexadas (msgsys/semsys/shmsys) e as diretas */
int __msgctl(int id, int cmd, void *b) { return msgctl(id, cmd, b); }
int __msgsnd_nocancel(int id, const void *p, size_t n, int f) { return msgsnd(id, p, n, f); }
long __msgrcv_nocancel(int id, void *p, size_t n, long t, int f) { return msgrcv(id, p, n, t, f); }
long __msgsys(u32 which, long a2, long a3, long a4, long a5) {
    switch (which) {
    case 0: return msgctl((int)a2, (int)a3, (void *)a4);
    case 1: return msgget(a2, (int)a3);
    case 2: return msgsnd((int)a2, (const void *)a3, (size_t)a4, (int)a5);
    case 3: { long *v = (long *)a5; return v ? msgrcv((int)a2, (void *)a3, (size_t)a4, v[0], (int)v[1]) : fail(E_FAULT); }
    default: return fail(E_INVAL);
    }
}
int __semctl(int id, int num, int cmd, long arg) { return semctl(id, num, cmd, arg); }
long __semsys(u32 which, long a2, long a3, long a4, long a5) {
    switch (which) {
    case 0: return semctl((int)a2, (int)a3, (int)a4, a5);
    case 1: return semget(a2, (int)a3, (int)a4);
    case 2: return semop((int)a2, (void *)a3, (size_t)a4);
    default: return fail(E_INVAL);
    }
}
int __shmctl(int id, int cmd, void *b) { return shmctl(id, cmd, b); }
long __shmsys(u32 which, long a2, long a3, long a4) {
    switch (which) {
    case 0: return (long)shmat((int)a2, (const void *)a3, (int)a4);
    case 1: return shmctl((int)a2, (int)a3, (void *)a4);
    case 2: return shmdt((const void *)a2);
    case 3: return shmget(a2, (size_t)a3, (int)a4);
    default: return fail(E_INVAL);
    }
}
void *__sem_open(const char *name, int fl, int mode, u32 value) { return sem_open(name, fl, mode, value); }
int __sem_wait_nocancel(void *s) { return sem_wait(s); }
int __shm_open(const char *name, int fl, int mode) { return shm_open(name, fl, mode); }
/* semwait_signal: o nanosleep e o pthread_cond da Apple. Sem semáforos é só a espera; com eles, sinaliza o
 * mutex_sem e espera o cond_sem com prazo. Prazo vencido = ETIMEDOUT. */
int __semwait_signal(u32 cond, u32 mutex, int timeout, int relative, i64 sec, i32 nsec) {
    if (mutex) semaphore_signal(mutex);
    if (!cond) {
        if (!timeout) return (int)fail(E_INVAL);
        struct { i64 s; long ns; } ts = { sec, nsec };
        if (!relative) {
            struct { long s; long ns; } now = { 0, 0 };
            clock_gettime(0, &now);
            i64 want = sec * 1000000000ll + nsec, cur = (i64)now.s * 1000000000ll + now.ns;
            i64 d = want > cur ? want - cur : 0;
            ts.s = d / 1000000000ll;
            ts.ns = (long)(d % 1000000000ll);
        }
        nanosleep(&ts, 0);
        return (int)fail(E_TIMEDOUT);
    }
    int kr = timeout ? semaphore_timedwait(cond, (u64)(u32)sec | ((u64)(u32)nsec << 32)) : semaphore_wait(cond);
    if (kr == 0) return 0;
    return (int)fail(kr == 49 ? E_TIMEDOUT : E_INVAL);                         /* KERN_OPERATION_TIMED_OUT */
}
int __semwait_signal_nocancel(u32 cond, u32 mutex, int timeout, int relative, i64 sec, i32 nsec) {
    return __semwait_signal(cond, mutex, timeout, relative, sec, nsec);
}

/* ---- MAC framework (__mac_*): o kernel do mOS não tem políticas MAC; o XNU sem CONFIG_MACF devolve ENOSYS */
#define MAC_ENOSYS(name, ...) int name(__VA_ARGS__) { return (int)fail(E_NOSYS); }
MAC_ENOSYS(__mac_get_fd, int fd, void *label)
MAC_ENOSYS(__mac_get_file, const char *path, void *label)
MAC_ENOSYS(__mac_get_link, const char *path, void *label)
MAC_ENOSYS(__mac_get_mount, const char *path, void *label)
MAC_ENOSYS(__mac_get_pid, int pid, void *label)
MAC_ENOSYS(__mac_get_proc, void *label)
MAC_ENOSYS(__mac_set_fd, int fd, void *label)
MAC_ENOSYS(__mac_set_file, const char *path, void *label)
MAC_ENOSYS(__mac_set_link, const char *path, void *label)
MAC_ENOSYS(__mac_set_proc, void *label)
MAC_ENOSYS(__mac_getfsstat, void *buf, int bufsize, void *mac, int macsize, int flags)
MAC_ENOSYS(__mac_mount, const char *type, const char *path, int flags, void *data, void *label)
MAC_ENOSYS(__sandbox_me, const char *policy, int call, void *arg)
MAC_ENOSYS(__sandbox_msp, const char *policy, int call, void *arg)
#undef MAC_ENOSYS

/* ---- o que só o XNU tem (shared region do dyld, stackshot, telemetria, ledger de coalizão) */
/* sem shared cache: o dyld da Apple trata EINVAL como "não há região" */
int __shared_region_check_np(u64 *start) { if (start) *start = 0; return (int)fail(E_INVAL); }
int __shared_region_map_and_slide_2_np(u32 nfiles, const void *files, u32 nmappings, const void *mappings) {
    (void)nfiles; (void)files; (void)nmappings; (void)mappings;
    return (int)fail(E_NOTSUP);
}
int __map_with_linking_np(const void *regions, u32 count) { (void)regions; (void)count; return (int)fail(E_NOTSUP); }
int __stack_snapshot_with_config(int op, u64 cfg, u64 size) { (void)op; (void)cfg; (void)size; return (int)fail(E_NOTSUP); }
int __microstackshot(void *buf, u32 size, u32 flags) { (void)buf; (void)size; (void)flags; return (int)fail(E_NOTSUP); }
int __telemetry(u64 cmd, u64 deadline, u64 interval, u64 leeway, u64 arg4, u64 arg5) {
    (void)cmd; (void)deadline; (void)interval; (void)leeway; (void)arg4; (void)arg5;
    return (int)fail(E_NOTSUP);
}
int __crossarch_trap(u32 code) { (void)code; return (int)fail(E_NOTSUP); }

/* ---- inicialização do Libsyscall: o libSystem_initializer da Apple passa a tabela de funções do libc. O
 * libSystem do mOS já é um só binário, então só se guarda a tabela (quem consulta é o próprio libkernel). */
static const void *libkernel_fns, *libkernel_late_fns;
static int libkernel_inited, libkernel_boot_tasks;
void __libkernel_init(const void *fns, const char *envp[], const char *apple[], const void *vars) {
    (void)envp; (void)apple; (void)vars;
    libkernel_fns = fns;
    libkernel_inited = 1;
}
void __libkernel_init_late(const void *late) { libkernel_late_fns = late; }
void __libkernel_init_after_boot_tasks(const void *fns) { if (fns) libkernel_fns = fns; libkernel_boot_tasks = 1; }
void __libkernel_platform_init(const void *fns) { if (fns && !libkernel_fns) libkernel_fns = fns; }
void __libkernel_voucher_init(void) { libkernel_inited |= 2; }

/* ---- versão do kernel (a mesma do uname/sysctl do mOS: Darwin 23.0.0) */
const double ___kernelVersionNumber = 10002.0;
#if defined(__aarch64__)
const unsigned char ___kernelVersionString[] = "@(#)VERSION:Darwin Kernel Version 23.0.0: mOS Nucleo; RELEASE_ARM64_T8112";
#else
const unsigned char ___kernelVersionString[] = "@(#)VERSION:Darwin Kernel Version 23.0.0: mOS Nucleo; RELEASE_X86_64";
#endif

/* cerror: o caminho de erro dos stubs da Apple — recebe o errno, grava e devolve -1 */
long cerror(int e) { *__error() = e; return -1; }
long cerror_nocancel(int e) { *__error() = e; return -1; }

/* errno global legado do libsystem_kernel (código de antes do errno por thread). O errno de verdade é o da TSD
 * (__error()); este é só o símbolo exportado com o mesmo nome. */
int errno;
