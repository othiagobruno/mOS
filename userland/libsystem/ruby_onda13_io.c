/*
 * mOS libSystem — Ruby.framework (onda 13): entrada e saída. IO com buffer próprio sobre os descritores do
 * libSystem (rb_io_t com o layout do 2.6), STDIN/STDOUT/STDERR, ARGF, File, File::Stat, FileTest, Dir com glob
 * (chaves, ** e as flags do Ruby), os métodos de impressão do Kernel (puts, print, p, printf, putc, warn, gets),
 * processos (spawn/system/`/exec/fork/popen por posix_spawnp e fork, Process e Process::Status, $?), os
 * conjuntos de descritores (rb_fd_*), espera por descritor sem segurar o GVL e as funções públicas rb_io_*,
 * rb_file_*, rb_cloexec_*, rb_find_file*, rb_glob, ruby_glob. Código original do mOS.
 */
#include "ruby_onda13.h"

int rb_scan_args(int argc, const VALUE *argv, const char *fmt, ...);
int rb_get_kwargs(VALUE keyword_hash, const ID *table, int required, int optional, VALUE *values);
void rb_exit(int status) __attribute__((noreturn));
VALUE rb_str_conv_enc(VALUE str, rb_encoding *from, rb_encoding *to);
VALUE rb_syserr_new(int e, const char *msg);
void rb_sys_fail_str(VALUE msg) __attribute__((noreturn));
VALUE rb_reg_match_pre(VALUE m);
VALUE rb_thread_create(VALUE (*fn)(void *), void *arg);
void rb_define_virtual_variable(const char *name, VALUE (*getter)(), void (*setter)());
void rb13_check_ints(void);
void *rb_thread_call_without_gvl(void *(*func)(void *), void *data1, void (*ubf)(void *), void *data2);
VALUE rb_struct_define_under(VALUE outer, const char *name, ...);
VALUE rb_get_path(VALUE obj);
static void *usleep_nogvl(void *us) { usleep((unsigned)(uintptr_t)us); return NULL; }
static int ascii_ncaseeq(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int x = (unsigned char)a[i], y = (unsigned char)b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
        if (!x) return 1;
    }
    return 1;
}

/* libc do Darwin que o cabeçalho comum não traz */
typedef struct { int fd; short events, revents; } rb13_pollfd_t;
int poll(rb13_pollfd_t *fds, unsigned n, int timeout);
void *fdopen(int fd, const char *mode);
int fflush(void *f);
int fork(void);
void _exit(int s) __attribute__((noreturn));
int execve(const char *p, char *const argv[], char *const envp[]);
int execvp(const char *p, char *const argv[]);
int posix_spawn_file_actions_init(void *fa);
int posix_spawn_file_actions_destroy(void *fa);
int posix_spawn_file_actions_adddup2(void *fa, int fd, int newfd);
int posix_spawn_file_actions_addclose(void *fa, int fd);
int posix_spawn_file_actions_addopen(void *fa, int fd, const char *path, int oflag, unsigned short mode);
int posix_spawn_file_actions_addchdir_np(void *fa, const char *path);
int fnmatch(const char *pat, const char *s, int flags);
int chmod(const char *p, unsigned short m);
int fchmod(int fd, unsigned short m);
int symlink(const char *a, const char *b);
int link(const char *a, const char *b);
long readlink(const char *p, char *b, size_t n);
int truncate(const char *p, long n);
int ftruncate(int fd, long n);
int fsync(int fd);
unsigned short umask(unsigned short m);
int getppid(void);
int getpgrp(void);
int setsid(void);
unsigned getuid(void), geteuid(void), getgid(void), getegid(void);
int utimes(const char *p, const struct rb13_timeval tv[2]);
int flock(int fd, int op);
int mkfifo(const char *p, unsigned short m);
void *getpwnam(const char *n);
void *getpwuid(unsigned u);
int lchown(const char *p, unsigned u, unsigned g);
int chown(const char *p, unsigned u, unsigned g);
struct rb13_tms { unsigned long tms_utime, tms_stime, tms_cutime, tms_cstime; };
unsigned long times(struct rb13_tms *t);
long sysconf(int n);
struct rb13_rusage { struct rb13_timeval ru_utime, ru_stime; long rest[14]; };
int getrusage(int who, struct rb13_rusage *r);
int ioctl(int fd, unsigned long req, ...);

/* constantes do Darwin */
#define RB13_O_RDONLY 0x0000
#define RB13_O_WRONLY 0x0001
#define RB13_O_RDWR 0x0002
#define RB13_O_ACCMODE 0x0003
#define RB13_O_NONBLOCK 0x0004
#define RB13_O_APPEND 0x0008
#define RB13_O_SYNC 0x0080
#define RB13_O_NOFOLLOW 0x0100
#define RB13_O_CREAT 0x0200
#define RB13_O_TRUNC 0x0400
#define RB13_O_EXCL 0x0800
#define RB13_O_NOCTTY 0x20000
#define RB13_O_DIRECTORY 0x100000
#define RB13_O_CLOEXEC 0x1000000
#define RB13_F_DUPFD 0
#define RB13_F_GETFD 1
#define RB13_F_SETFD 2
#define RB13_F_GETFL 3
#define RB13_F_SETFL 4
#define RB13_F_DUPFD_CLOEXEC 67
#define RB13_FD_CLOEXEC 1
#define RB13_EINTR 4
#define RB13_EBADF 9
#define RB13_ECHILD 10
#define RB13_ENOENT 2
#define RB13_EAGAIN 35
#define RB13_EINPROGRESS 36
#define RB13_EINVAL 22
#define RB13_ENOTDIR 20
#define RB13_S_IFMT 0170000
#define RB13_S_IFIFO 0010000
#define RB13_S_IFCHR 0020000
#define RB13_S_IFDIR 0040000
#define RB13_S_IFBLK 0060000
#define RB13_S_IFREG 0100000
#define RB13_S_IFLNK 0120000
#define RB13_S_IFSOCK 0140000
#define RB13_POLLIN 0x1
#define RB13_POLLPRI 0x2
#define RB13_POLLOUT 0x4
#define RB13_POLLERR 0x8
#define RB13_POLLHUP 0x10
#define RB13_POLLNVAL 0x20
#define FMODE_NOCLOSE (1 << 16)      /* descritor emprestado (STDIN/STDOUT/STDERR, autoclose = false) */
#define FMODE_DUPLEX_R (1 << 17)

VALUE rb_cIO, rb_cFile, rb_cDir, rb_cStat, rb_mFileTest, rb_mProcess, rb_mWaitReadable, rb_mWaitWritable;
VALUE rb_stdin, rb_stdout, rb_stderr;
static VALUE orig_stdout, orig_stderr, orig_stdin;
static VALUE cProcessStatus, cProcessTms, mFileConstants, eEAGAINWaitReadable, eEAGAINWaitWritable, eEINPROGRESSWaitWritable;
static VALUE argf, argf_cur, argf_filename;
static int argf_started;
static VALUE last_status = Qnil;
static int max_fd = 2;
static ID id_write, id_to_path, id_to_io, id_readpartial, id_to_open, id_exception;

/* ------------------------------------------------------------------ escrita bruta */
void rb13_io_write_fd(int fd, const char *p, long n) {
    while (n > 0) {
        long w = write(fd, p, (size_t)n);
        if (w < 0) {
            if (rb13_errno == RB13_EINTR) continue;
            return;
        }
        p += w;
        n -= w;
    }
}

/* ------------------------------------------------------------------ rb_io_t */
static rb_io_t *fptr_new(void) {
    rb_io_t *f = rb13_xcalloc(1, sizeof *f);
    f->fd = -1;
    f->pathv = Qnil;
    f->tied_io_for_writing = 0;
    f->encs.ecopts = Qnil;
    f->writeconv_asciicompat = Qnil;
    f->writeconv_pre_ecopts = Qnil;
    f->write_lock = Qnil;
    return f;
}
static void wbuf_flush_raw(rb_io_t *f) {
    if (f->wbuf.len <= 0 || f->fd < 0) { f->wbuf.len = 0; f->wbuf.off = 0; return; }
    const char *p = f->wbuf.ptr + f->wbuf.off;
    long n = f->wbuf.len;
    f->wbuf.len = 0;
    f->wbuf.off = 0;
    rb13_io_write_fd(f->fd, p, n);
}
void rb13_mark_io(rb_io_t *f) {
    rb_gc_mark(f->pathv);
    if (f->tied_io_for_writing) rb_gc_mark(f->tied_io_for_writing);
    rb_gc_mark(f->encs.ecopts);
    rb_gc_mark(f->writeconv_asciicompat);
    rb_gc_mark(f->writeconv_pre_ecopts);
    rb_gc_mark(f->write_lock);
}
static void fptr_close_fd(rb_io_t *f) {
    if (f->fd < 0) return;
    wbuf_flush_raw(f);
    if (!(f->mode & FMODE_NOCLOSE) && f->fd > 2) close(f->fd);
    else if (!(f->mode & FMODE_NOCLOSE) && f->fd <= 2) close(f->fd);
    f->fd = -1;
}
int rb_io_fptr_finalize(rb_io_t *f) {
    if (!f) return 0;
    if (f->finalize) f->finalize(f, 1);
    else fptr_close_fd(f);
    if (f->stdio_file) f->stdio_file = NULL;
    if (f->wbuf.ptr) ruby_xfree(f->wbuf.ptr);
    if (f->rbuf.ptr) ruby_xfree(f->rbuf.ptr);
    if (f->cbuf.ptr) ruby_xfree(f->cbuf.ptr);
    ruby_xfree(f);
    return 1;
}
void rb13_io_fptr_free(rb_io_t *f) { rb_io_fptr_finalize(f); }

static VALUE io_alloc(VALUE klass) {
    VALUE o = rb13_newobj(klass, T_FILE);
    RFILE(o)->fptr = NULL;
    return o;
}
rb_io_t *rb_io_make_open_file(VALUE obj) {
    rb_io_t *old = RFILE(obj)->fptr;
    if (old) {
        RFILE(obj)->fptr = NULL;
        rb_io_fptr_finalize(old);
    }
    rb_io_t *f = fptr_new();
    RFILE(obj)->fptr = f;
    return f;
}
VALUE rb_io_get_io(VALUE io) { return rb_convert_type(io, T_FILE, "IO", "to_io"); }
VALUE rb_io_check_io(VALUE io) { return rb_check_convert_type(io, T_FILE, "IO", "to_io"); }
VALUE rb_io_taint_check(VALUE io) { rb_check_frozen(io); return io; }
void rb_io_check_initialized(rb_io_t *f) {
    if (!f) rb_raise(rb_eIOError, "uninitialized stream");
}
void rb_io_check_closed(rb_io_t *f) {
    rb_io_check_initialized(f);
    if (f->fd < 0) rb_raise(rb_eIOError, "closed stream");
}
static rb_io_t *get_fptr(VALUE io) {
    if (SPECIAL_CONST_P(io) || BUILTIN_TYPE(io) != T_FILE) io = rb_io_get_io(io);
    rb_io_t *f = RFILE(io)->fptr;
    rb_io_check_initialized(f);
    return f;
}
static rb_io_t *get_open_fptr(VALUE io) {
    rb_io_t *f = get_fptr(io);
    rb_io_check_closed(f);
    return f;
}
static VALUE write_io_of(VALUE io) {
    rb_io_t *f = get_fptr(io);
    return f->tied_io_for_writing ? f->tied_io_for_writing : io;
}
VALUE rb_io_get_write_io(VALUE io) {
    io = rb_io_get_io(io);
    rb_io_t *f = RFILE(io)->fptr;
    return f && f->tied_io_for_writing ? f->tied_io_for_writing : io;
}
VALUE rb_io_set_write_io(VALUE io, VALUE w) {
    io = rb_io_get_io(io);
    rb_io_t *f = get_fptr(io);
    VALUE old = f->tied_io_for_writing ? f->tied_io_for_writing : Qnil;
    f->tied_io_for_writing = NIL_P(w) ? 0 : rb_io_get_io(w);
    return old;
}
void rb_io_check_readable(rb_io_t *f) {
    rb_io_check_closed(f);
    if (!(f->mode & FMODE_READABLE)) rb_raise(rb_eIOError, "not opened for reading");
    if (f->wbuf.len) wbuf_flush_raw(f);
}
void rb_io_check_char_readable(rb_io_t *f) { rb_io_check_readable(f); }
void rb_io_check_byte_readable(rb_io_t *f) {
    rb_io_check_char_readable(f);
    if (f->cbuf.len) rb_raise(rb_eIOError, "byte oriented read for character buffered IO");
}
void rb_io_check_writable(rb_io_t *f) {
    rb_io_check_closed(f);
    if (!(f->mode & FMODE_WRITABLE)) rb_raise(rb_eIOError, "not opened for writing");
    if (f->rbuf.len && !(f->mode & FMODE_DUPLEX)) {
        /* volta o ponteiro do arquivo para onde o programa leu */
        lseek(f->fd, -(long)f->rbuf.len, 1);
        f->rbuf.len = 0;
        f->rbuf.off = 0;
    }
}
void rb_io_synchronized(rb_io_t *f) { f->mode |= FMODE_SYNC; }
void rb_io_set_nonblock(rb_io_t *f) {
    int fl = fcntl(f->fd, RB13_F_GETFL);
    if (fl == -1) rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    if (!(fl & RB13_O_NONBLOCK) && fcntl(f->fd, RB13_F_SETFL, fl | RB13_O_NONBLOCK) == -1)
        rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
}
int rb_io_read_pending(rb_io_t *f) { return f->rbuf.len > 0 || f->cbuf.len > 0; }

/* ------------------------------------------------------------------ modos */
int rb_io_modestr_fmode(const char *m) {
    int fm = 0;
    const char *p = m;
    switch (*p++) {
    case 'r': fm |= FMODE_READABLE; break;
    case 'w': fm |= FMODE_WRITABLE | FMODE_CREATE | FMODE_TRUNC; break;
    case 'a': fm |= FMODE_WRITABLE | FMODE_APPEND | FMODE_CREATE; break;
    default: rb_raise(rb_eArgError, "invalid access mode %s", m);
    }
    for (; *p; p++) {
        switch (*p) {
        case 'b': fm |= FMODE_BINMODE; break;
        case 't': fm |= FMODE_TEXTMODE; break;
        case '+': fm |= FMODE_READWRITE; break;
        case 'x':
            if (m[0] != 'w') rb_raise(rb_eArgError, "invalid access mode %s", m);
            fm |= FMODE_EXCL;
            break;
        case ':': goto done;
        default: rb_raise(rb_eArgError, "invalid access mode %s", m);
        }
    }
done:
    if ((fm & FMODE_BINMODE) && (fm & FMODE_TEXTMODE)) rb_raise(rb_eArgError, "invalid access mode %s", m);
    return fm;
}
static int fmode_to_oflags(int fm) {
    int o = 0;
    switch (fm & FMODE_READWRITE) {
    case FMODE_READABLE: o = RB13_O_RDONLY; break;
    case FMODE_WRITABLE: o = RB13_O_WRONLY; break;
    case FMODE_READWRITE: o = RB13_O_RDWR; break;
    }
    if (fm & FMODE_APPEND) o |= RB13_O_APPEND;
    if (fm & FMODE_TRUNC) o |= RB13_O_TRUNC;
    if (fm & FMODE_CREATE) o |= RB13_O_CREAT;
    if (fm & FMODE_EXCL) o |= RB13_O_EXCL;
    return o;
}
int rb_io_modestr_oflags(const char *m) { return fmode_to_oflags(rb_io_modestr_fmode(m)); }
int rb_io_oflags_fmode(int o) {
    int fm = 0;
    switch (o & RB13_O_ACCMODE) {
    case RB13_O_RDONLY: fm = FMODE_READABLE; break;
    case RB13_O_WRONLY: fm = FMODE_WRITABLE; break;
    case RB13_O_RDWR: fm = FMODE_READWRITE; break;
    }
    if (o & RB13_O_APPEND) fm |= FMODE_APPEND;
    if (o & RB13_O_TRUNC) fm |= FMODE_TRUNC;
    if (o & RB13_O_CREAT) fm |= FMODE_CREATE;
    if (o & RB13_O_EXCL) fm |= FMODE_EXCL;
    return fm;
}
static const char *fmode_str(int fm) {
    switch (fm & (FMODE_READWRITE | FMODE_APPEND | FMODE_TRUNC)) {
    case FMODE_READABLE: return "r";
    case FMODE_WRITABLE | FMODE_TRUNC: case FMODE_WRITABLE: return "w";
    case FMODE_WRITABLE | FMODE_APPEND: return "a";
    case FMODE_READWRITE: return "r+";
    case FMODE_READWRITE | FMODE_TRUNC: return "w+";
    default: return (fm & FMODE_APPEND) ? "a+" : "r+";
    }
}
static void parse_enc_str(const char *s, rb_encoding **e1, rb_encoding **e2) {
    const char *colon = strchr(s, ':');
    char buf[64];
    if (colon) {
        long n = colon - s;
        if (n >= (long)sizeof buf) n = (long)sizeof buf - 1;
        memcpy(buf, s, (size_t)n);
        buf[n] = 0;
        s = colon + 1;
    } else {
        strncpy(buf, s, sizeof buf - 1);
        buf[sizeof buf - 1] = 0;
        s = NULL;
    }
    const char *ext = buf;
    if (ascii_ncaseeq(ext, "bom|", 4)) ext += 4;
    if (*ext && strcmp(ext, "-")) {
        rb_encoding *e = rb_enc_find(ext);
        if (!e) rb_warn("Unsupported encoding: %s ignored", ext);
        else *e1 = e;
    }
    if (s && *s && strcmp(s, "-")) {
        rb_encoding *e = rb_enc_find(s);
        if (!e) rb_warn("Unsupported encoding: %s ignored", s);
        else *e2 = e;
    }
}
int rb_io_extract_encoding_option(VALUE opt, rb_encoding **enc_p, rb_encoding **enc2_p, int *fmode_p) {
    if (NIL_P(opt) || !HASH_P(opt)) return 0;
    int found = 0;
    rb_encoding *e1 = NULL, *e2 = NULL;
    VALUE v = rb_hash_lookup2(opt, ID2SYM(rb_intern("encoding")), Qundef);
    if (v != Qundef && !NIL_P(v)) {
        found = 1;
        if (STRING_P(v)) parse_enc_str(RSTRING_PTR(rb13_str_cstr(v)), &e1, &e2);
        else e1 = rb_to_encoding(v);
    }
    v = rb_hash_lookup2(opt, ID2SYM(rb_intern("external_encoding")), Qundef);
    if (v != Qundef && !NIL_P(v)) { found = 1; e1 = rb_to_encoding(v); }
    v = rb_hash_lookup2(opt, ID2SYM(rb_intern("internal_encoding")), Qundef);
    if (v != Qundef && !NIL_P(v)) { found = 1; e2 = rb_to_encoding(v); }
    if (found) {
        if (enc_p) *enc_p = e1;
        if (enc2_p) *enc2_p = e2 == e1 ? NULL : e2;
        if (fmode_p && e1 == rb_ascii8bit_encoding()) *fmode_p |= FMODE_BINMODE;
    }
    return found;
}

/* ------------------------------------------------------------------ espera por descritor */
static int closed_fds[16];
static int nclosed_fds;
static long closed_serial;
void rb_thread_fd_close(int fd) {
    closed_fds[nclosed_fds++ % 16] = fd;
    closed_serial++;
}
typedef struct { rb13_pollfd_t pfd; int timeout; int r; } pollarg;
static void *poll_nogvl(void *a) {
    pollarg *p = a;
    p->r = poll(&p->pfd, 1, p->timeout);
    return NULL;
}
/* espera fd com eventos; timeout_ms < 0 = sem limite. Solta o GVL em fatias para aceitar interrupções. */
static int wait_fd(int fd, int events, long timeout_ms) {
    long waited = 0;
    long serial = closed_serial;
    for (;;) {
        pollarg p;
        p.pfd.fd = fd;
        p.pfd.events = (short)events;
        p.pfd.revents = 0;
        p.timeout = (timeout_ms < 0 || timeout_ms - waited > 100) ? 100 : (int)(timeout_ms - waited);
        rb_thread_call_without_gvl(poll_nogvl, &p, NULL, NULL);
        if (p.r < 0) {
            if (rb13_errno == RB13_EINTR) { rb13_check_ints(); continue; }
            return -1;
        }
        if (p.r > 0) return p.pfd.revents;
        if (serial != closed_serial) {
            for (int i = 0; i < 16 && i < nclosed_fds; i++)
                if (closed_fds[i] == fd) rb_raise(rb_eIOError, "stream closed in another thread");
            serial = closed_serial;
        }
        rb13_check_ints();
        waited += p.timeout;
        if (timeout_ms >= 0 && waited >= timeout_ms) return 0;
    }
}
int rb_wait_for_single_fd(int fd, int events, struct rb13_timeval *tv) {
    long ms = tv ? tv->tv_sec * 1000 + tv->tv_usec / 1000 : -1;
    int pe = 0;
    if (events & 1) pe |= RB13_POLLIN;
    if (events & 2) pe |= RB13_POLLPRI;
    if (events & 4) pe |= RB13_POLLOUT;
    int r = wait_fd(fd, pe, ms);
    if (r <= 0) return r;
    int out = 0;
    if (r & (RB13_POLLIN | RB13_POLLHUP | RB13_POLLERR)) out |= events & 1;
    if (r & RB13_POLLPRI) out |= events & 2;
    if (r & (RB13_POLLOUT | RB13_POLLERR)) out |= events & 4;
    if (r & RB13_POLLNVAL) { rb13_errno = RB13_EBADF; return -1; }
    return out;
}
int rb_thread_wait_fd(int fd) { return wait_fd(fd, RB13_POLLIN, -1) >= 0; }
int rb_thread_fd_writable(int fd) { wait_fd(fd, RB13_POLLOUT, -1); return 1; }
int rb_io_wait_readable(int fd) {
    int e = rb13_errno;
    if (e == RB13_EINTR) { rb13_check_ints(); return 1; }
    if (e == RB13_EAGAIN) { rb_thread_wait_fd(fd); return 1; }
    return 0;
}
int rb_io_wait_writable(int fd) {
    int e = rb13_errno;
    if (e == RB13_EINTR) { rb13_check_ints(); return 1; }
    if (e == RB13_EAGAIN) { rb_thread_fd_writable(fd); return 1; }
    return 0;
}
void rb_io_read_check(rb_io_t *f) {
    if (!rb_io_read_pending(f)) rb_thread_wait_fd(f->fd);
}
void rb_readwrite_syserr_fail(int writable, int n, const char *mesg) {
    if (n == RB13_EAGAIN) {
        VALUE k = writable ? eEAGAINWaitWritable : eEAGAINWaitReadable;
        VALUE a[1] = {mesg ? rb_str_new_cstr(mesg) : Qnil};
        rb_exc_raise(rb_class_new_instance(mesg ? 1 : 0, a, k));
    }
    if (n == RB13_EINPROGRESS && writable) {
        VALUE a[1] = {mesg ? rb_str_new_cstr(mesg) : Qnil};
        rb_exc_raise(rb_class_new_instance(mesg ? 1 : 0, a, eEINPROGRESSWaitWritable));
    }
    rb_syserr_fail(n, mesg);
}
void rb_readwrite_sys_fail(int writable, const char *mesg) { rb_readwrite_syserr_fail(writable, rb13_errno, mesg); }
void rb_eof_error(void) { rb_raise(rb_eEOFError, "end of file reached"); }

/* ------------------------------------------------------------------ fd_set */
typedef struct { int maxfd; void *fdset; } rb_fdset_t;
#define FDSET_BYTES(n) ((size_t)((((n) + 1023) / 1024) * 128))
void rb_fd_init(rb_fdset_t *s) {
    s->maxfd = 0;
    s->fdset = calloc(1, FDSET_BYTES(1024));
}
void rb_fd_term(rb_fdset_t *s) {
    if (s->fdset) free(s->fdset);
    s->fdset = NULL;
    s->maxfd = 0;
}
void rb_fd_zero(rb_fdset_t *s) {
    if (s->fdset) memset(s->fdset, 0, FDSET_BYTES(s->maxfd > 1024 ? s->maxfd : 1024));
}
static void fd_resize(int n, rb_fdset_t *s) {
    size_t m = FDSET_BYTES(n + 1), o = FDSET_BYTES(s->maxfd > 1024 ? s->maxfd : 1024);
    if (m < FDSET_BYTES(1024)) m = FDSET_BYTES(1024);
    if (o < FDSET_BYTES(1024)) o = FDSET_BYTES(1024);
    if (m > o) {
        s->fdset = realloc(s->fdset, m);
        memset((char *)s->fdset + o, 0, m - o);
    }
    if (n >= s->maxfd) s->maxfd = n + 1;
}
void rb_fd_set(int fd, rb_fdset_t *s) {
    fd_resize(fd, s);
    ((uint32_t *)s->fdset)[fd / 32] |= 1u << (fd % 32);
}
void rb_fd_clr(int fd, rb_fdset_t *s) {
    if (fd < 0 || fd >= s->maxfd) return;
    ((uint32_t *)s->fdset)[fd / 32] &= ~(1u << (fd % 32));
}
int rb_fd_isset(int fd, const rb_fdset_t *s) {
    if (fd < 0 || fd >= s->maxfd) return 0;
    return (((const uint32_t *)s->fdset)[fd / 32] >> (fd % 32)) & 1;
}
void rb_fd_copy(rb_fdset_t *dst, const void *src, int max) {
    size_t sz = FDSET_BYTES(max);
    if (sz < FDSET_BYTES(1024)) sz = FDSET_BYTES(1024);
    dst->fdset = realloc(dst->fdset, sz);
    memset(dst->fdset, 0, sz);
    memcpy(dst->fdset, src, FDSET_BYTES(max) > 128 ? (size_t)((max + 7) / 8) : (size_t)((max + 7) / 8));
    dst->maxfd = max;
}
void rb_fd_dup(rb_fdset_t *dst, const rb_fdset_t *src) {
    size_t sz = FDSET_BYTES(src->maxfd > 1024 ? src->maxfd : 1024);
    dst->fdset = realloc(dst->fdset, sz);
    memcpy(dst->fdset, src->fdset, sz);
    dst->maxfd = src->maxfd;
}
int rb_fd_select(int n, rb_fdset_t *r, rb_fdset_t *w, rb_fdset_t *e, struct rb13_timeval *tv) {
    if (r) fd_resize(n - 1, r);
    if (w) fd_resize(n - 1, w);
    if (e) fd_resize(n - 1, e);
    return select(n, r ? r->fdset : NULL, w ? w->fdset : NULL, e ? e->fdset : NULL, tv);
}
typedef struct { int n; rb_fdset_t *r, *w, *e; struct rb13_timeval *tv; int ret, err; } selarg;
static void *select_nogvl(void *a) {
    selarg *s = a;
    s->ret = select(s->n, s->r ? s->r->fdset : NULL, s->w ? s->w->fdset : NULL, s->e ? s->e->fdset : NULL, s->tv);
    s->err = rb13_errno;
    return NULL;
}
int rb_thread_fd_select(int n, rb_fdset_t *r, rb_fdset_t *w, rb_fdset_t *e, struct rb13_timeval *tv) {
    if (!r && !w && !e) {
        if (!tv) { for (;;) { rb13_check_ints(); rb_thread_call_without_gvl(usleep_nogvl, (void *)(uintptr_t)100000, NULL, NULL); } }
        long us = tv->tv_sec * 1000000L + tv->tv_usec;
        while (us > 0) {
            long s = us > 100000 ? 100000 : us;
            rb_thread_call_without_gvl(usleep_nogvl, (void *)(uintptr_t)s, NULL, NULL);
            us -= s;
            rb13_check_ints();
        }
        return 0;
    }
    if (r) fd_resize(n - 1, r);
    if (w) fd_resize(n - 1, w);
    if (e) fd_resize(n - 1, e);
    selarg s = {n, r, w, e, tv, 0, 0};
    rb_thread_call_without_gvl(select_nogvl, &s, NULL, NULL);
    rb13_errno = s.err;
    return s.ret;
}

/* ------------------------------------------------------------------ descritores com close-on-exec */
void rb_update_max_fd(int fd) { if (fd > max_fd) max_fd = fd; }
int rb_reserved_fd_p(int fd) {
    /* este runtime não tem thread de temporizador nem pipes internos: nenhum descritor é reservado */
    (void)fd;
    return 0;
}
void rb_fd_fix_cloexec(int fd) {
    if (fd <= 2) return;
    int fl = fcntl(fd, RB13_F_GETFD);
    if (fl != -1 && !(fl & RB13_FD_CLOEXEC)) fcntl(fd, RB13_F_SETFD, fl | RB13_FD_CLOEXEC);
    rb_update_max_fd(fd);
}
int rb_cloexec_open(const char *path, int flags, unsigned short mode) {
    int fd = open(path, flags | RB13_O_CLOEXEC, mode);
    if (fd >= 0) rb_fd_fix_cloexec(fd);
    return fd;
}
int rb_cloexec_dup(int fd) {
    int r = fcntl(fd, RB13_F_DUPFD_CLOEXEC, 3);
    if (r >= 0) rb_update_max_fd(r);
    return r;
}
int rb_cloexec_dup2(int a, int b) {
    if (a == b) return b;
    int r = dup2(a, b);
    if (r >= 0) rb_fd_fix_cloexec(r);
    return r;
}
int rb_cloexec_fcntl_dupfd(int fd, int minfd) {
    int r = fcntl(fd, RB13_F_DUPFD_CLOEXEC, minfd);
    if (r >= 0) rb_update_max_fd(r);
    return r;
}
int rb_cloexec_pipe(int fds[2]) {
    int r = pipe(fds);
    if (r == 0) { rb_fd_fix_cloexec(fds[0]); rb_fd_fix_cloexec(fds[1]); }
    return r;
}
int rb_pipe(int *fds) { return rb_cloexec_pipe(fds); }
void rb_close_before_exec(int lowfd, int maxhint, VALUE noclose) {
    int hi = maxhint > max_fd ? maxhint : max_fd;
    for (int fd = lowfd; fd <= hi; fd++) {
        if (!NIL_P(noclose) && noclose && HASH_P(noclose) && rb_hash_lookup2(noclose, INT2FIX(fd), Qundef) != Qundef) continue;
        int fl = fcntl(fd, RB13_F_GETFD);
        if (fl != -1 && !(fl & RB13_FD_CLOEXEC)) fcntl(fd, RB13_F_SETFD, fl | RB13_FD_CLOEXEC);
    }
}
int eaccess(const char *path, int mode) {
    /* o mOS não separa uid real de efetivo nos processos de usuário: access(2) já responde pelo efetivo */
    return access(path, mode);
}

/* ------------------------------------------------------------------ criação de IO */
static VALUE prep_io(int fd, int fmode, VALUE klass, const char *path) {
    VALUE io = io_alloc(klass);
    rb_io_t *f = rb_io_make_open_file(io);
    f->fd = fd;
    f->mode = fmode;
    if (isatty(fd)) f->mode |= FMODE_TTY | FMODE_DUPLEX;
    if (path) f->pathv = rb_str_freeze(rb_str_new_cstr(path));
    rb_update_max_fd(fd);
    return io;
}
VALUE rb_io_fdopen(int fd, int oflags, const char *path) { return prep_io(fd, rb_io_oflags_fmode(oflags), rb_cIO, path); }
static VALUE file_open_path(VALUE klass, VALUE path, int fmode, int perm) {
    path = rb_get_path(path);
    int fd = rb_cloexec_open(RSTRING_PTR(rb13_str_cstr(path)), fmode_to_oflags(fmode), (unsigned short)perm);
    if (fd < 0) rb_sys_fail_str(path);
    VALUE io = prep_io(fd, fmode, klass, NULL);
    RFILE(io)->fptr->pathv = rb_str_freeze(rb_str_dup(path));
    return io;
}
VALUE rb_file_open_str(VALUE fname, const char *modestr) {
    return file_open_path(rb_cFile, fname, rb_io_modestr_fmode(modestr), 0666);
}
VALUE rb_file_open(const char *fname, const char *modestr) { return rb_file_open_str(rb_str_new_cstr(fname), modestr); }
void *rb_fdopen(int fd, const char *modestr) {
    void *fp = fdopen(fd, modestr);
    if (!fp) rb_sys_fail(NULL);
    return fp;
}
void *rb_io_stdio_file(rb_io_t *f) {
    if (!f->stdio_file) {
        wbuf_flush_raw(f);
        f->stdio_file = rb_fdopen(f->fd, fmode_str(f->mode));
    }
    return f->stdio_file;
}

/* ------------------------------------------------------------------ codificações do IO */
static rb_encoding *io_read_enc(rb_io_t *f) {
    if (f->mode & FMODE_BINMODE && !f->encs.enc) return rb_ascii8bit_encoding();
    return f->encs.enc ? f->encs.enc : rb_default_external_encoding();
}
static VALUE io_enc_str(rb_io_t *f, VALUE s) {
    rb_encoding *e = io_read_enc(f);
    rb_enc_associate(s, e);
    if (f->encs.enc2 && f->encs.enc2 != e) s = rb_str_conv_enc(s, e, f->encs.enc2);
    return s;
}

/* ------------------------------------------------------------------ escrita */
static long io_binwrite(rb_io_t *f, const char *p, long n) {
    if (n <= 0) return 0;
    if ((f->mode & FMODE_SYNC) || (f->mode & FMODE_TTY) || n >= 8192) {
        wbuf_flush_raw(f);
        const char *q = p;
        long left = n;
        while (left > 0) {
            long w = write(f->fd, q, (size_t)left);
            if (w < 0) {
                if (rb13_errno == RB13_EINTR) continue;
                if (rb13_errno == RB13_EAGAIN) { wait_fd(f->fd, RB13_POLLOUT, -1); continue; }
                rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
            }
            q += w;
            left -= w;
        }
        return n;
    }
    if (!f->wbuf.ptr) {
        f->wbuf.capa = 8192;
        f->wbuf.ptr = ruby_xmalloc(8192);
    }
    if (f->wbuf.len + n > f->wbuf.capa) wbuf_flush_raw(f);
    memcpy(f->wbuf.ptr + f->wbuf.len, p, (size_t)n);
    f->wbuf.len += (int)n;
    return n;
}
static long io_write_str(VALUE io, VALUE str) {
    io = write_io_of(io);
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_writable(f);
    if (!STRING_P(str)) str = rb_obj_as_string(str);
    if (f->encs.enc && !(f->mode & FMODE_BINMODE)) {
        rb_encoding *se = rb_enc_get(str);
        if (se != f->encs.enc && se != rb_ascii8bit_encoding() && !rb13_str_asciionly(str))
            str = rb_str_conv_enc(str, se, f->encs.enc);
    }
    return io_binwrite(f, RSTRING_PTR(str), RSTRING_LEN(str));
}
long rb_io_bufwrite(VALUE io, const void *buf, size_t n) {
    io = write_io_of(io);
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_writable(f);
    return io_binwrite(f, buf, (long)n);
}
VALUE rb_io_write(VALUE io, VALUE str) { return rb_funcallv(io, id_write, 1, &str); }
VALUE rb13_io_write(VALUE io, VALUE str) { return rb_io_write(io, str); }
VALUE rb_io_addstr(VALUE io, VALUE str) { rb_io_write(io, str); return io; }
VALUE rb_io_flush(VALUE io) {
    if (SPECIAL_CONST_P(io) || BUILTIN_TYPE(io) != T_FILE) return rb_funcall(io, rb13_id_flush, 0);
    io = write_io_of(io);
    rb_io_t *f = get_open_fptr(io);
    if (f->mode & FMODE_WRITABLE) wbuf_flush_raw(f);
    return io;
}
static VALUE io_write_m(int argc, const VALUE *argv, VALUE io) {
    long total = 0;
    for (int i = 0; i < argc; i++) total += io_write_str(io, argv[i]);
    return LONG2NUM(total);
}
static VALUE io_syswrite(VALUE io, VALUE str) {
    io = write_io_of(io);
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_writable(f);
    if (f->wbuf.len) rb_warn("syswrite for buffered IO");
    str = rb_obj_as_string(str);
    long w = write(f->fd, RSTRING_PTR(str), (size_t)RSTRING_LEN(str));
    if (w < 0) rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    return LONG2NUM(w);
}
static VALUE io_write_nonblock(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 2);
    int noexc = argc > 1 && HASH_P(argv[1]) && rb_hash_lookup2(argv[1], ID2SYM(id_exception), Qtrue) == Qfalse;
    io = write_io_of(io);
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_writable(f);
    wbuf_flush_raw(f);
    VALUE str = rb_obj_as_string(argv[0]);
    int fl = fcntl(f->fd, RB13_F_GETFL);
    if (fl != -1 && !(fl & RB13_O_NONBLOCK)) fcntl(f->fd, RB13_F_SETFL, fl | RB13_O_NONBLOCK);
    long w = write(f->fd, RSTRING_PTR(str), (size_t)RSTRING_LEN(str));
    if (w < 0) {
        if (rb13_errno == RB13_EAGAIN && noexc) return ID2SYM(rb_intern("wait_writable"));
        rb_readwrite_sys_fail(1, "write would block");
    }
    return LONG2NUM(w);
}
static VALUE io_addstr_m(VALUE io, VALUE s) { rb_io_write(io, s); return io; }
static int puts_ary(VALUE out, VALUE ary, int recur);
static VALUE puts_ary_i(VALUE ary, VALUE out, int recur) {
    if (recur) {
        VALUE s = rb_str_new_cstr("[...]");
        VALUE a[1] = {s};
        rb_io_puts(1, a, out);
        return Qtrue;
    }
    for (long i = 0; i < RARRAY_LEN(ary); i++) {
        VALUE x = RARRAY_AREF(ary, i);
        rb_io_puts(1, &x, out);
    }
    return Qtrue;
}
static int puts_ary(VALUE out, VALUE ary, int recur) { (void)recur; rb_exec_recursive(puts_ary_i, ary, out); return 1; }
VALUE rb_io_puts(int argc, const VALUE *argv, VALUE out) {
    static VALUE nl;
    if (!nl) { nl = rb_str_freeze(rb_str_new_cstr("\n")); rb_gc_register_mark_object(nl); }
    if (argc == 0) { rb_io_write(out, nl); return Qnil; }
    for (int i = 0; i < argc; i++) {
        VALUE line = argv[i];
        if (!STRING_P(line)) {
            VALUE a = rb_check_array_type(line);
            if (!NIL_P(a)) { puts_ary(out, a, 0); continue; }
            line = rb_obj_as_string(line);
        }
        if (RSTRING_LEN(line) == 0 || RSTRING_PTR(line)[RSTRING_LEN(line) - 1] != '\n') {
            if (!SPECIAL_CONST_P(out) && BUILTIN_TYPE(out) == T_FILE && rb_method_basic_definition_p(RBASIC(out)->klass, id_write)) {
                io_write_str(out, line);
                io_write_str(out, nl);
            } else {
                VALUE two[2] = {line, nl};
                rb_funcallv(out, id_write, 2, two);
            }
        } else rb_io_write(out, line);
    }
    return Qnil;
}
VALUE rb_io_print(int argc, const VALUE *argv, VALUE out) {
    extern VALUE rb_output_fs, rb_output_rs;
    VALUE ll;
    if (argc == 0) { ll = rb_lastline_get(); argc = 1; argv = &ll; }
    for (int i = 0; i < argc; i++) {
        if (i > 0 && !NIL_P(rb_output_fs)) rb_io_write(out, rb_output_fs);
        rb_io_write(out, argv[i]);
    }
    if (!NIL_P(rb_output_rs)) rb_io_write(out, rb_output_rs);
    return Qnil;
}
VALUE rb_io_printf(int argc, const VALUE *argv, VALUE out) {
    rb_io_write(out, rb_f_sprintf(argc, argv));
    return Qnil;
}
static VALUE io_putc(VALUE io, VALUE ch) {
    VALUE s;
    if (STRING_P(ch)) s = rb_str_substr(ch, 0, 1);
    else { char c = (char)NUM2INT(ch); s = rb_str_new(&c, 1); }
    rb_io_write(io, s);
    return ch;
}
static VALUE io_print_m(int argc, const VALUE *argv, VALUE io) { return rb_io_print(argc, argv, io); }
static VALUE io_puts_m(int argc, const VALUE *argv, VALUE io) { return rb_io_puts(argc, argv, io); }
static VALUE io_printf_m(int argc, const VALUE *argv, VALUE io) { return rb_io_printf(argc, argv, io); }

/* ------------------------------------------------------------------ leitura */
typedef struct { int fd; char *buf; long n; long r; int err; } readarg;
static void *read_nogvl(void *a) {
    readarg *r = a;
    r->r = read(r->fd, r->buf, (size_t)r->n);
    r->err = rb13_errno;
    return NULL;
}
static long io_sysread_raw(rb_io_t *f, char *buf, long n) {
    for (;;) {
        if (!(f->mode & FMODE_TTY) || f->fd != 0) {
            /* descritores comuns: lê direto; pipes e terminais esperam sem o GVL */
        }
        if (wait_fd(f->fd, RB13_POLLIN, -1) < 0 && rb13_errno == RB13_EBADF) rb_sys_fail(NULL);
        readarg r = {f->fd, buf, n, 0, 0};
        rb_thread_call_without_gvl(read_nogvl, &r, NULL, NULL);
        if (r.r < 0) {
            rb13_errno = r.err;
            if (r.err == RB13_EINTR) { rb13_check_ints(); continue; }
            if (r.err == RB13_EAGAIN) continue;
            rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
        }
        return r.r;
    }
}
static long io_fill(rb_io_t *f) {
    if (f->rbuf.len > 0) return f->rbuf.len;
    if (!f->rbuf.ptr) {
        f->rbuf.capa = 16384;
        f->rbuf.ptr = ruby_xmalloc(16384);
    }
    if (f->fd == 0 || (f->mode & FMODE_TTY)) {
        /* antes de ler do terminal, o que está no buffer de STDOUT vai para a tela */
        if (!NIL_P(orig_stdout) && orig_stdout && RFILE(orig_stdout)->fptr) wbuf_flush_raw(RFILE(orig_stdout)->fptr);
    }
    f->rbuf.off = 0;
    long r = io_sysread_raw(f, f->rbuf.ptr, f->rbuf.capa);
    f->rbuf.len = (int)r;
    return r;
}
static long io_bufread(rb_io_t *f, char *dst, long n) {
    long got = 0;
    while (got < n) {
        if (f->rbuf.len == 0 && io_fill(f) == 0) break;
        long k = f->rbuf.len < n - got ? f->rbuf.len : n - got;
        memcpy(dst + got, f->rbuf.ptr + f->rbuf.off, (size_t)k);
        f->rbuf.off += (int)k;
        f->rbuf.len -= (int)k;
        got += k;
    }
    return got;
}
static VALUE read_all(rb_io_t *f) {
    VALUE s = rb_str_buf_new(0);
    for (;;) {
        if (f->rbuf.len == 0 && io_fill(f) == 0) break;
        rb_str_cat(s, f->rbuf.ptr + f->rbuf.off, f->rbuf.len);
        f->rbuf.off = 0;
        f->rbuf.len = 0;
    }
    return s;
}
static int io_getc_byte(rb_io_t *f) {
    if (f->rbuf.len == 0 && io_fill(f) == 0) return -1;
    unsigned char c = (unsigned char)f->rbuf.ptr[f->rbuf.off];
    f->rbuf.off++;
    f->rbuf.len--;
    return c;
}
static void io_unread(rb_io_t *f, const char *p, long n) {
    if (n <= 0) return;
    if (!f->rbuf.ptr) {
        f->rbuf.capa = 16384 > n ? 16384 : (int)n;
        f->rbuf.ptr = ruby_xmalloc((size_t)f->rbuf.capa);
        f->rbuf.off = f->rbuf.capa;
        f->rbuf.len = 0;
    }
    if (f->rbuf.off >= n) {
        f->rbuf.off -= (int)n;
        memcpy(f->rbuf.ptr + f->rbuf.off, p, (size_t)n);
        f->rbuf.len += (int)n;
        return;
    }
    long total = f->rbuf.len + n;
    char *nb = ruby_xmalloc((size_t)(total > f->rbuf.capa ? total : f->rbuf.capa));
    memcpy(nb, p, (size_t)n);
    memcpy(nb + n, f->rbuf.ptr + f->rbuf.off, (size_t)f->rbuf.len);
    ruby_xfree(f->rbuf.ptr);
    f->rbuf.ptr = nb;
    f->rbuf.capa = (int)(total > f->rbuf.capa ? total : f->rbuf.capa);
    f->rbuf.off = 0;
    f->rbuf.len = (int)total;
}
/* uma linha; rs Qnil = tudo; rs "" = parágrafo; limit < 0 = sem limite */
static VALUE io_getline(rb_io_t *f, VALUE rs, long limit, int chomp) {
    rb_io_check_char_readable(f);
    if (limit == 0) return rb_str_new(0, 0);
    VALUE s = Qnil;
    if (NIL_P(rs)) {
        if (limit < 0) {
            s = read_all(f);
            if (RSTRING_LEN(s) == 0) return Qnil;
        } else {
            char *tmp = alloca((size_t)limit);
            long n = io_bufread(f, tmp, limit);
            if (n == 0) return Qnil;
            s = rb_str_new(tmp, n);
        }
        f->lineno++;
        return io_enc_str(f, s);
    }
    rs = rb13_str_cstr(rb_String(rs));
    const char *sep = RSTRING_PTR(rs);
    long seplen = RSTRING_LEN(rs);
    int para = 0;
    if (seplen == 0) {
        para = 1;
        sep = "\n\n";
        seplen = 2;
        int c;
        while ((c = io_getc_byte(f)) == '\n') {}
        if (c < 0) return Qnil;
        char cc = (char)c;
        io_unread(f, &cc, 1);
    }
    s = rb_str_buf_new(80);
    int found = 0;
    for (;;) {
        if (f->rbuf.len == 0 && io_fill(f) == 0) break;
        const char *p = f->rbuf.ptr + f->rbuf.off;
        long avail = f->rbuf.len;
        if (limit >= 0 && avail > limit - RSTRING_LEN(s)) avail = limit - RSTRING_LEN(s);
        const char *hit = memchr(p, sep[seplen - 1], (size_t)avail);
        long take = hit ? (hit - p) + 1 : avail;
        rb_str_cat(s, p, take);
        f->rbuf.off += (int)take;
        f->rbuf.len -= (int)take;
        if (hit && RSTRING_LEN(s) >= seplen && !memcmp(RSTRING_PTR(s) + RSTRING_LEN(s) - seplen, sep, (size_t)seplen)) {
            found = 1;
            break;
        }
        if (limit >= 0 && RSTRING_LEN(s) >= limit) {
            /* completa o caractere multibyte cortado pelo limite */
            rb_encoding *e = io_read_enc(f);
            if (e == rb_utf8_encoding()) {
                const unsigned char *st = (const unsigned char *)RSTRING_PTR(s);
                long L = RSTRING_LEN(s), k = L - 1;
                while (k > 0 && (st[k] & 0xC0) == 0x80) k--;
                int need = st[k] >= 0xF0 ? 4 : st[k] >= 0xE0 ? 3 : st[k] >= 0xC0 ? 2 : 1;
                for (long have = L - k; have < need; have++) {
                    int c = io_getc_byte(f);
                    if (c < 0) break;
                    char cc = (char)c;
                    rb_str_cat(s, &cc, 1);
                }
            }
            break;
        }
    }
    if (RSTRING_LEN(s) == 0) return Qnil;
    if (para && found) {
        int c;
        while ((c = io_getc_byte(f)) == '\n') {}
        if (c >= 0) { char cc = (char)c; io_unread(f, &cc, 1); }
    }
    if (chomp && found) {
        long L = RSTRING_LEN(s) - seplen;
        if (seplen == 1 && sep[0] == '\n' && L > 0 && RSTRING_PTR(s)[L - 1] == '\r') L--;
        rb_str_set_len(s, L);
    }
    f->lineno++;
    return io_enc_str(f, s);
}
typedef struct { VALUE rs; long limit; int chomp; } lineargs;
static void parse_line_args(int argc, const VALUE *argv, lineargs *la) {
    extern VALUE rb_rs;
    la->rs = rb_rs;
    la->limit = -1;
    la->chomp = 0;
    if (argc > 0 && HASH_P(argv[argc - 1])) {
        VALUE c = rb_hash_lookup2(argv[argc - 1], ID2SYM(rb_intern("chomp")), Qundef);
        if (c != Qundef) la->chomp = RTEST(c);
        argc--;
    }
    if (argc == 1) {
        if (NIL_P(argv[0])) la->rs = Qnil;
        else {
            VALUE s = rb_check_string_type(argv[0]);
            if (!NIL_P(s)) la->rs = s;
            else la->limit = NUM2LONG(argv[0]);
        }
    } else if (argc >= 2) {
        la->rs = NIL_P(argv[0]) ? Qnil : rb_String(argv[0]);
        if (!NIL_P(argv[1])) la->limit = NUM2LONG(argv[1]);
    }
}
VALUE rb_io_gets(VALUE io) {
    extern VALUE rb_rs;
    VALUE l = io_getline(get_open_fptr(io), rb_rs, -1, 0);
    rb_lastline_set(l);
    return l;
}
static VALUE io_gets_m(int argc, const VALUE *argv, VALUE io) {
    lineargs la;
    parse_line_args(argc, argv, &la);
    VALUE l = io_getline(get_open_fptr(io), la.rs, la.limit, la.chomp);
    rb_lastline_set(l);
    return l;
}
static VALUE io_readline(int argc, const VALUE *argv, VALUE io) {
    VALUE l = io_gets_m(argc, argv, io);
    if (NIL_P(l)) rb_eof_error();
    return l;
}
static VALUE io_readlines(int argc, const VALUE *argv, VALUE io) {
    lineargs la;
    parse_line_args(argc, argv, &la);
    VALUE a = rb_ary_new();
    VALUE l;
    while (!NIL_P(l = io_getline(get_open_fptr(io), la.rs, la.limit, la.chomp))) rb_ary_push(a, l);
    return a;
}
static VALUE io_each_line(int argc, const VALUE *argv, VALUE io) {
    RETURN_ENUMERATOR(io, argc, argv);
    lineargs la;
    parse_line_args(argc, argv, &la);
    VALUE l;
    while (!NIL_P(l = io_getline(get_open_fptr(io), la.rs, la.limit, la.chomp))) rb_yield(l);
    return io;
}
VALUE rb_io_getbyte(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_byte_readable(f);
    int c = io_getc_byte(f);
    return c < 0 ? Qnil : INT2FIX(c);
}
static VALUE io_readbyte(VALUE io) {
    VALUE c = rb_io_getbyte(io);
    if (NIL_P(c)) rb_eof_error();
    return c;
}
static VALUE io_getc(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_char_readable(f);
    int c = io_getc_byte(f);
    if (c < 0) return Qnil;
    char buf[8];
    buf[0] = (char)c;
    int n = 1;
    rb_encoding *e = io_read_enc(f);
    if (e == rb_utf8_encoding() && c >= 0xC0) {
        int need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        while (n < need) {
            int d = io_getc_byte(f);
            if (d < 0) break;
            if ((d & 0xC0) != 0x80) { char dd = (char)d; io_unread(f, &dd, 1); break; }
            buf[n++] = (char)d;
        }
    }
    return io_enc_str(f, rb_str_new(buf, n));
}
static VALUE io_readchar(VALUE io) {
    VALUE c = io_getc(io);
    if (NIL_P(c)) rb_eof_error();
    return c;
}
static VALUE io_each_byte(VALUE io) {
    RETURN_ENUMERATOR(io, 0, NULL);
    VALUE c;
    while (!NIL_P(c = rb_io_getbyte(io))) rb_yield(c);
    return io;
}
static VALUE io_each_char(VALUE io) {
    RETURN_ENUMERATOR(io, 0, NULL);
    VALUE c;
    while (!NIL_P(c = io_getc(io))) rb_yield(c);
    return io;
}
VALUE rb_io_ungetbyte(VALUE io, VALUE b) {
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_byte_readable(f);
    if (NIL_P(b)) return Qnil;
    if (FIXNUM_P(b)) { char c = (char)FIX2LONG(b); io_unread(f, &c, 1); }
    else { b = rb_String(b); io_unread(f, RSTRING_PTR(b), RSTRING_LEN(b)); }
    return Qnil;
}
VALUE rb_io_ungetc(VALUE io, VALUE c) {
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_char_readable(f);
    if (NIL_P(c)) return Qnil;
    if (INTEGER_P(c)) {
        char buf[8];
        int n = rb13_utf8_encode((unsigned)NUM2LONG(c), buf);
        io_unread(f, buf, n);
    } else {
        c = rb_String(c);
        io_unread(f, RSTRING_PTR(c), RSTRING_LEN(c));
    }
    return Qnil;
}
static VALUE io_read(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 0, 2);
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_char_readable(f);
    VALUE buf = argc > 1 && !NIL_P(argv[1]) ? argv[1] : Qnil;
    if (argc == 0 || NIL_P(argv[0])) {
        VALUE s = io_enc_str(f, read_all(f));
        if (!NIL_P(buf)) { rb_str_replace(buf, s); return buf; }
        return s;
    }
    long len = NUM2LONG(argv[0]);
    if (len < 0) rb_raise(rb_eArgError, "negative length %ld given", len);
    if (len == 0) return NIL_P(buf) ? rb_str_new(0, 0) : (rb_str_set_len(buf, 0), buf);
    VALUE s = rb_str_buf_new(len);
    long n = io_bufread(f, RSTRING_PTR(s), len);
    rb_str_set_len(s, n);
    if (n == 0) { if (!NIL_P(buf)) rb_str_set_len(buf, 0); return Qnil; }
    rb_enc_associate(s, rb_ascii8bit_encoding());
    if (!NIL_P(buf)) { rb_str_replace(buf, s); return buf; }
    return s;
}
static VALUE io_readpartial(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 2);
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_byte_readable(f);
    long len = NUM2LONG(argv[0]);
    if (len < 0) rb_raise(rb_eArgError, "negative length %ld given", len);
    VALUE s;
    if (f->rbuf.len == 0 && io_fill(f) == 0) rb_eof_error();
    long k = f->rbuf.len < len ? f->rbuf.len : len;
    s = rb_str_new(f->rbuf.ptr + f->rbuf.off, k);
    f->rbuf.off += (int)k;
    f->rbuf.len -= (int)k;
    rb_enc_associate(s, rb_ascii8bit_encoding());
    if (argc > 1 && !NIL_P(argv[1])) { rb_str_replace(argv[1], s); return argv[1]; }
    return s;
}
static VALUE io_read_nonblock(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 3);
    int noexc = argc > 1 && HASH_P(argv[argc - 1]) && rb_hash_lookup2(argv[argc - 1], ID2SYM(id_exception), Qtrue) == Qfalse;
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_byte_readable(f);
    long len = NUM2LONG(argv[0]);
    if (f->rbuf.len > 0) return io_readpartial(1, argv, io);
    rb_io_set_nonblock(f);
    VALUE s = rb_str_buf_new(len);
    long r = read(f->fd, RSTRING_PTR(s), (size_t)len);
    if (r < 0) {
        if (rb13_errno == RB13_EAGAIN && noexc) return ID2SYM(rb_intern("wait_readable"));
        rb_readwrite_sys_fail(0, "read would block");
    }
    if (r == 0) { if (noexc) return Qnil; rb_eof_error(); }
    rb_str_set_len(s, r);
    rb_enc_associate(s, rb_ascii8bit_encoding());
    return s;
}
static VALUE io_sysread(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 2);
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_byte_readable(f);
    if (f->rbuf.len) rb_raise(rb_eIOError, "sysread for buffered IO");
    long len = NUM2LONG(argv[0]);
    VALUE s = rb_str_buf_new(len);
    long r = io_sysread_raw(f, RSTRING_PTR(s), len);
    if (r == 0 && len > 0) rb_eof_error();
    rb_str_set_len(s, r);
    rb_enc_associate(s, rb_ascii8bit_encoding());
    return s;
}
VALUE rb_io_eof(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    rb_io_check_char_readable(f);
    if (f->rbuf.len > 0) return Qfalse;
    return io_fill(f) == 0 ? Qtrue : Qfalse;
}

/* ------------------------------------------------------------------ fechamento e estado */
static void popen_wait(rb_io_t *f);
VALUE rb_io_close(VALUE io) {
    if (SPECIAL_CONST_P(io) || BUILTIN_TYPE(io) != T_FILE) return rb_funcall(io, rb13_id_close, 0);
    rb_io_t *f = RFILE(io)->fptr;
    if (!f || f->fd < 0) return Qnil;
    if (f->tied_io_for_writing) {
        VALUE w = f->tied_io_for_writing;
        f->tied_io_for_writing = 0;
        rb_io_close(w);
    }
    int fd = f->fd;
    fptr_close_fd(f);
    rb_thread_fd_close(fd);
    if (f->pid) popen_wait(f);
    return Qnil;
}
static VALUE io_close_m(VALUE io) {
    rb_io_t *f = get_fptr(io);
    if (f->fd < 0) return Qnil;
    return rb_io_close(io);
}
static VALUE io_closed_p(VALUE io) {
    rb_io_t *f = get_fptr(io);
    if (f->tied_io_for_writing && RFILE(f->tied_io_for_writing)->fptr && RFILE(f->tied_io_for_writing)->fptr->fd >= 0) return Qfalse;
    return RB_BOOL(f->fd < 0);
}
static VALUE io_close_read(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    if (f->tied_io_for_writing) {
        VALUE w = f->tied_io_for_writing;
        f->tied_io_for_writing = 0;
        int fd = f->fd;
        fptr_close_fd(f);
        rb_thread_fd_close(fd);
        RFILE(io)->fptr = RFILE(w)->fptr;
        RFILE(w)->fptr = fptr_new();
        RFILE(io)->fptr->pid = f->pid;
        f->pid = 0;
        return Qnil;
    }
    if ((f->mode & FMODE_READWRITE) == FMODE_READWRITE) rb_raise(rb_eIOError, "closing non-duplex IO for reading");
    if (!(f->mode & FMODE_WRITABLE)) return rb_io_close(io);
    rb_raise(rb_eIOError, "closing non-duplex IO for reading");
}
static VALUE io_close_write(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    if (f->tied_io_for_writing) {
        VALUE w = f->tied_io_for_writing;
        f->tied_io_for_writing = 0;
        rb_io_close(w);
        return Qnil;
    }
    if (!(f->mode & FMODE_READABLE)) return rb_io_close(io);
    if ((f->mode & FMODE_READWRITE) == FMODE_READWRITE) rb_raise(rb_eIOError, "closing non-duplex IO for writing");
    return Qnil;
}
static VALUE io_fileno(VALUE io) { return INT2FIX(get_open_fptr(io)->fd); }
static VALUE io_isatty(VALUE io) { return RB_BOOL(isatty(get_open_fptr(io)->fd)); }
static VALUE io_sync(VALUE io) { return RB_BOOL(get_open_fptr(write_io_of(io))->mode & FMODE_SYNC); }
static VALUE io_set_sync(VALUE io, VALUE v) {
    rb_io_t *f = get_open_fptr(write_io_of(io));
    if (RTEST(v)) { f->mode |= FMODE_SYNC; wbuf_flush_raw(f); }
    else f->mode &= ~FMODE_SYNC;
    return v;
}
static VALUE io_fsync(VALUE io) {
    rb_io_t *f = get_open_fptr(write_io_of(io));
    wbuf_flush_raw(f);
    if (fsync(f->fd) < 0) rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    return INT2FIX(0);
}
static VALUE io_tell(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    wbuf_flush_raw(f);
    long p = lseek(f->fd, 0, 1);
    if (p < 0) rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    return LONG2NUM(p - f->rbuf.len);
}
static VALUE io_seek_to(VALUE io, long off, int whence) {
    rb_io_t *f = get_open_fptr(io);
    wbuf_flush_raw(f);
    if (whence == 1) off -= f->rbuf.len;
    f->rbuf.len = 0;
    f->rbuf.off = 0;
    if (lseek(f->fd, off, whence) < 0) rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    return INT2FIX(0);
}
static VALUE io_seek(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 2);
    int wh = 0;
    if (argc > 1) {
        if (SYMBOL_P(argv[1])) {
            const char *s = rb_id2name(rb_sym2id(argv[1]));
            wh = !strcmp(s, "CUR") ? 1 : !strcmp(s, "END") ? 2 : 0;
        } else wh = NUM2INT(argv[1]);
    }
    return io_seek_to(io, NUM2LONG(argv[0]), wh);
}
static VALUE io_set_pos(VALUE io, VALUE p) { io_seek_to(io, NUM2LONG(p), 0); return p; }
static VALUE io_rewind(VALUE io) {
    io_seek_to(io, 0, 0);
    get_open_fptr(io)->lineno = 0;
    return INT2FIX(0);
}
static VALUE io_lineno(VALUE io) { return INT2FIX(get_open_fptr(io)->lineno); }
static VALUE io_set_lineno(VALUE io, VALUE n) { get_open_fptr(io)->lineno = NUM2INT(n); return n; }
VALUE rb_io_binmode(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    f->mode |= FMODE_BINMODE;
    f->mode &= ~FMODE_TEXTMODE;
    return io;
}
VALUE rb_io_ascii8bit_binmode(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    f->mode |= FMODE_BINMODE;
    f->mode &= ~FMODE_TEXTMODE;
    f->encs.enc = rb_ascii8bit_encoding();
    f->encs.enc2 = NULL;
    return io;
}
static VALUE io_binmode_p(VALUE io) { return RB_BOOL(get_open_fptr(io)->mode & FMODE_BINMODE); }
static VALUE io_ext_enc(VALUE io) {
    rb_io_t *f = get_fptr(io);
    if (f->encs.enc) return rb_enc_from_encoding(f->encs.enc);
    if (f->mode & FMODE_WRITABLE && !(f->mode & FMODE_READABLE)) return Qnil;
    return rb_enc_from_encoding(io_read_enc(f));
}
static VALUE io_int_enc(VALUE io) {
    rb_io_t *f = get_fptr(io);
    return f->encs.enc2 ? rb_enc_from_encoding(f->encs.enc2) : Qnil;
}
static VALUE io_set_encoding(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 3);
    rb_io_t *f = get_fptr(io);
    rb_encoding *e1 = NULL, *e2 = NULL;
    if (NIL_P(argv[0])) { f->encs.enc = NULL; f->encs.enc2 = NULL; return io; }
    if (STRING_P(argv[0]) && argc == 1) parse_enc_str(RSTRING_PTR(rb13_str_cstr(argv[0])), &e1, &e2);
    else {
        e1 = rb_to_encoding(argv[0]);
        if (argc > 1 && !HASH_P(argv[1]) && !NIL_P(argv[1])) e2 = rb_to_encoding(argv[1]);
    }
    f->encs.enc = e1;
    f->encs.enc2 = e2 == e1 ? NULL : e2;
    return io;
}
static VALUE io_to_io(VALUE io) { return io; }
static VALUE io_pid(VALUE io) {
    rb_io_t *f = get_fptr(io);
    return f->pid ? INT2FIX(f->pid) : Qnil;
}
static VALUE io_autoclose_p(VALUE io) { return RB_BOOL(!(get_open_fptr(io)->mode & FMODE_NOCLOSE)); }
static VALUE io_set_autoclose(VALUE io, VALUE v) {
    rb_io_t *f = get_open_fptr(io);
    if (RTEST(v)) f->mode &= ~FMODE_NOCLOSE;
    else f->mode |= FMODE_NOCLOSE;
    return v;
}
static VALUE io_inspect(VALUE io) {
    rb_io_t *f = RFILE(io)->fptr;
    VALUE s = rb_sprintf("#<%s:", rb_obj_classname(io));
    if (!f) { rb_str_cat_cstr(s, "(uninitialized)>"); return s; }
    if (!NIL_P(f->pathv)) rb_str_append(s, f->pathv);
    else rb_str_catf(s, "fd %d", f->fd);
    if (f->fd < 0) rb_str_cat_cstr(s, " (closed)");
    rb_str_cat_cstr(s, ">");
    return s;
}
static VALUE io_fcntl(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 2);
    rb_io_t *f = get_open_fptr(io);
    long arg = argc > 1 ? (argv[1] == Qtrue ? 1 : argv[1] == Qfalse || NIL_P(argv[1]) ? 0 : NUM2LONG(argv[1])) : 0;
    int r = fcntl(f->fd, NUM2INT(argv[0]), arg);
    if (r < 0) rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    return INT2NUM(r);
}
static VALUE io_ioctl(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 2);
    rb_io_t *f = get_open_fptr(io);
    long arg = argc > 1 && !NIL_P(argv[1]) && !STRING_P(argv[1]) ? NUM2LONG(argv[1]) : 0;
    void *p = argc > 1 && STRING_P(argv[1]) ? (void *)RSTRING_PTR(argv[1]) : (void *)arg;
    int r = ioctl(f->fd, (unsigned long)NUM2LONG(argv[0]), p);
    if (r < 0) rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    return INT2NUM(r);
}
static VALUE stat_from(rb13_stat_t *st);
static VALUE io_stat(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    rb13_stat_t st;
    wbuf_flush_raw(f);
    if (fstat(f->fd, &st) < 0) rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    return stat_from(&st);
}
static VALUE io_reopen(int argc, const VALUE *argv, VALUE io) {
    rb13_check_arity(argc, 1, 2);
    rb_io_t *f = get_fptr(io);
    VALUE other = rb_io_check_io(argv[0]);
    if (!NIL_P(other)) {
        rb_io_t *o = get_open_fptr(other);
        wbuf_flush_raw(o);
        if (f->fd >= 0) wbuf_flush_raw(f);
        int nfd = f->fd >= 0 ? dup2(o->fd, f->fd) : dup(o->fd);
        if (nfd < 0) rb_sys_fail(NULL);
        f->fd = nfd;
        f->mode = (o->mode & ~FMODE_NOCLOSE) | (f->mode & FMODE_NOCLOSE);
        f->pathv = o->pathv;
        f->rbuf.len = 0;
        return io;
    }
    VALUE path = rb_get_path(argv[0]);
    int fm = argc > 1 ? (STRING_P(argv[1]) ? rb_io_modestr_fmode(RSTRING_PTR(rb13_str_cstr(argv[1]))) : rb_io_oflags_fmode(NUM2INT(argv[1])))
                      : (f->mode ? f->mode & (FMODE_READWRITE | FMODE_APPEND) : FMODE_READABLE);
    if (argc == 1 && (fm & FMODE_WRITABLE) && !(fm & FMODE_APPEND)) fm |= FMODE_CREATE | FMODE_TRUNC;
    int nfd = rb_cloexec_open(RSTRING_PTR(rb13_str_cstr(path)), fmode_to_oflags(fm), 0666);
    if (nfd < 0) rb_sys_fail_str(path);
    if (f->fd >= 0) {
        wbuf_flush_raw(f);
        if (dup2(nfd, f->fd) < 0) rb_sys_fail_str(path);
        close(nfd);
    } else f->fd = nfd;
    f->mode = fm | (f->mode & FMODE_NOCLOSE);
    f->pathv = rb_str_freeze(rb_str_dup(path));
    f->rbuf.len = 0;
    return io;
}

/* ------------------------------------------------------------------ IO.new / IO.open / IO.pipe */
static int parse_mode_arg(VALUE vmode, VALUE opt, int *oflags_out) {
    int fm;
    if (NIL_P(vmode) && HASH_P(opt)) {
        VALUE m = rb_hash_lookup2(opt, ID2SYM(rb_intern("mode")), Qnil);
        vmode = m;
    }
    if (NIL_P(vmode)) fm = FMODE_READABLE;
    else if (FIXNUM_P(vmode)) fm = rb_io_oflags_fmode((int)FIX2LONG(vmode));
    else {
        VALUE s = rb_String(vmode);
        const char *m = RSTRING_PTR(rb13_str_cstr(s));
        fm = rb_io_modestr_fmode(m);
        if (oflags_out) *oflags_out = fmode_to_oflags(fm);
        return fm;
    }
    if (oflags_out) *oflags_out = FIXNUM_P(vmode) ? (int)FIX2LONG(vmode) : fmode_to_oflags(fm);
    if (HASH_P(opt)) {
        if (RTEST(rb_hash_lookup2(opt, ID2SYM(rb_intern("binmode")), Qfalse))) fm |= FMODE_BINMODE;
        if (RTEST(rb_hash_lookup2(opt, ID2SYM(rb_intern("textmode")), Qfalse))) fm |= FMODE_TEXTMODE;
    }
    return fm;
}
static void apply_mode_encoding(rb_io_t *f, VALUE vmode, VALUE opt) {
    if (STRING_P(vmode)) {
        const char *m = RSTRING_PTR(rb13_str_cstr(vmode));
        const char *colon = strchr(m, ':');
        if (colon) parse_enc_str(colon + 1, &f->encs.enc, &f->encs.enc2);
    }
    if (HASH_P(opt)) {
        rb_encoding *e1 = NULL, *e2 = NULL;
        int fm = f->mode;
        if (rb_io_extract_encoding_option(opt, &e1, &e2, &fm)) {
            f->encs.enc = e1;
            f->encs.enc2 = e2;
            f->mode = fm;
        }
        if (RTEST(rb_hash_lookup2(opt, ID2SYM(rb_intern("binmode")), Qfalse))) f->mode |= FMODE_BINMODE;
        if (rb_hash_lookup2(opt, ID2SYM(rb_intern("autoclose")), Qtrue) == Qfalse) f->mode |= FMODE_NOCLOSE;
    }
    if ((f->mode & FMODE_BINMODE) && !f->encs.enc) f->encs.enc = rb_ascii8bit_encoding();
}
static VALUE io_initialize(int argc, const VALUE *argv, VALUE io) {
    VALUE opt = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opt = argv[argc - 1]; argc--; }
    rb13_check_arity(argc, 1, 2);
    int fd = NUM2INT(argv[0]);
    if (fcntl(fd, RB13_F_GETFL) < 0) rb_sys_fail(NULL);
    VALUE vmode = argc > 1 ? argv[1] : Qnil;
    int fm = parse_mode_arg(vmode, opt, NULL);
    rb_io_t *f = rb_io_make_open_file(io);
    f->fd = fd;
    f->mode = fm;
    if (isatty(fd)) f->mode |= FMODE_TTY | FMODE_DUPLEX;
    apply_mode_encoding(f, vmode, opt);
    rb_update_max_fd(fd);
    return io;
}
static VALUE io_s_open(int argc, const VALUE *argv, VALUE klass) {
    VALUE io = rb_class_new_instance(argc, argv, klass);
    if (rb_block_given_p()) return rb_ensure(rb_yield, io, rb_io_close, io);
    return io;
}
static VALUE io_s_for_fd(int argc, const VALUE *argv, VALUE klass) { return rb_class_new_instance(argc, argv, klass); }
static VALUE io_s_sysopen(int argc, const VALUE *argv, VALUE klass) {
    (void)klass;
    rb13_check_arity(argc, 1, 3);
    VALUE path = rb_get_path(argv[0]);
    int of = RB13_O_RDONLY;
    if (argc > 1 && !NIL_P(argv[1])) parse_mode_arg(argv[1], Qnil, &of);
    int perm = argc > 2 && !NIL_P(argv[2]) ? NUM2INT(argv[2]) : 0666;
    int fd = rb_cloexec_open(RSTRING_PTR(rb13_str_cstr(path)), of, (unsigned short)perm);
    if (fd < 0) rb_sys_fail_str(path);
    return INT2FIX(fd);
}
static VALUE pipe_close_pair(VALUE pair) {
    for (long i = 0; i < RARRAY_LEN(pair); i++) {
        VALUE x = RARRAY_AREF(pair, i);
        if (RFILE(x)->fptr && RFILE(x)->fptr->fd >= 0) rb_io_close(x);
    }
    return Qnil;
}
static VALUE io_s_pipe(int argc, const VALUE *argv, VALUE klass) {
    (void)argc; (void)argv;
    int fds[2];
    if (rb_pipe(fds) < 0) rb_sys_fail(NULL);
    VALUE r = prep_io(fds[0], FMODE_READABLE, klass, NULL);
    VALUE w = prep_io(fds[1], FMODE_WRITABLE | FMODE_SYNC, klass, NULL);
    if (argc > 0 && !HASH_P(argv[0]) && !NIL_P(argv[0])) {
        rb_encoding *e1 = NULL, *e2 = NULL;
        if (STRING_P(argv[0])) parse_enc_str(RSTRING_PTR(rb13_str_cstr(argv[0])), &e1, &e2);
        else e1 = rb_to_encoding(argv[0]);
        RFILE(r)->fptr->encs.enc = e1;
        RFILE(r)->fptr->encs.enc2 = e2;
    }
    VALUE pair = rb_assoc_new(r, w);
    if (rb_block_given_p()) return rb_ensure(rb_yield, pair, pipe_close_pair, pair);
    return pair;
}
static VALUE io_s_try_convert(VALUE klass, VALUE o) { (void)klass; return rb_io_check_io(o); }

/* ------------------------------------------------------------------ caminhos */
VALUE rb_get_path_no_checksafe(VALUE obj) {
    if (STRING_P(obj)) return obj;
    VALUE p = rb_check_funcall(obj, id_to_path, 0, NULL);
    if (p != Qundef) obj = p;
    obj = rb_convert_type(obj, T_STRING, "String", "to_str");
    if (memchr(RSTRING_PTR(obj), 0, (size_t)RSTRING_LEN(obj))) rb_raise(rb_eArgError, "path name contains null byte");
    return obj;
}
VALUE rb_get_path(VALUE obj) { return rb_get_path_no_checksafe(obj); }
int rb_is_absolute_path(const char *p) { return p && p[0] == '/'; }
char *ruby_getcwd(void) {
    size_t n = 1024;
    char *b = ruby_xmalloc(n);
    while (!getcwd(b, n)) {
        if (rb13_errno != 34 /* ERANGE */) { ruby_xfree(b); rb_sys_fail("getcwd"); }
        n *= 2;
        b = ruby_xrealloc(b, n);
    }
    return b;
}
VALUE rb_dir_getwd(void) {
    char *c = ruby_getcwd();
    VALUE s = rb_str_new_cstr(c);
    ruby_xfree(c);
    rb_enc_associate(s, rb_filesystem_encoding());
    return s;
}
static VALUE normalize_path(const char *p, long n) {
    VALUE parts = rb_ary_new();
    long i = 0;
    while (i < n) {
        while (i < n && p[i] == '/') i++;
        long j = i;
        while (j < n && p[j] != '/') j++;
        if (j > i) {
            long len = j - i;
            if (len == 1 && p[i] == '.') {}
            else if (len == 2 && p[i] == '.' && p[i + 1] == '.') { if (RARRAY_LEN(parts)) rb_ary_pop(parts); }
            else rb_ary_push(parts, rb_str_new(p + i, len));
        }
        i = j;
    }
    VALUE out = rb_str_new(0, 0);
    for (long k = 0; k < RARRAY_LEN(parts); k++) { rb_str_cat(out, "/", 1); rb_str_append(out, RARRAY_AREF(parts, k)); }
    if (RSTRING_LEN(out) == 0) rb_str_cat(out, "/", 1);
    return out;
}
static VALUE home_of(const char *user, long n) {
    if (n == 0) {
        const char *h = getenv("HOME");
        if (!h) rb_raise(rb_eArgError, "couldn't find login name -- expanding `~'");
        return rb_str_new_cstr(h);
    }
    char name[256];
    if (n >= (long)sizeof name) n = (long)sizeof name - 1;
    memcpy(name, user, (size_t)n);
    name[n] = 0;
    void *pw = getpwnam(name);
    if (!pw) rb_raise(rb_eArgError, "user %s doesn't exist", name);
    /* struct passwd do Darwin: pw_name, pw_passwd, pw_uid, pw_gid, pw_change, pw_class, pw_gecos, pw_dir */
    struct { char *name, *passwd; unsigned uid, gid; long change; char *klass, *gecos, *dir; } *p = pw;
    return rb_str_new_cstr(p->dir);
}
static VALUE expand_path(VALUE fname, VALUE dname, int expand_tilde) {
    fname = rb_get_path(fname);
    const char *p = RSTRING_PTR(rb13_str_cstr(fname));
    long n = RSTRING_LEN(fname);
    VALUE full;
    if (expand_tilde && p[0] == '~') {
        long k = 1;
        while (k < n && p[k] != '/') k++;
        VALUE h = home_of(p + 1, k - 1);
        if (RSTRING_PTR(h)[0] != '/') rb_raise(rb_eArgError, "non-absolute home");
        full = rb_str_dup(h);
        rb_str_cat(full, p + k, n - k);
    } else if (p[0] == '/') full = fname;
    else {
        VALUE base;
        if (NIL_P(dname)) base = rb_dir_getwd();
        else base = expand_path(dname, Qnil, expand_tilde);
        full = rb_str_dup(base);
        rb_str_cat(full, "/", 1);
        rb_str_append(full, fname);
    }
    VALUE r = normalize_path(RSTRING_PTR(full), RSTRING_LEN(full));
    rb_enc_associate(r, rb_enc_get(fname) == rb_usascii_encoding() ? rb_filesystem_encoding() : rb_enc_get(fname));
    return r;
}
VALUE rb_file_expand_path(VALUE fname, VALUE dname) { return expand_path(fname, dname, 1); }
VALUE rb_file_absolute_path(VALUE fname, VALUE dname) { return expand_path(fname, dname, 0); }
VALUE rb_file_s_expand_path(int argc, const VALUE *argv) {
    rb13_check_arity(argc, 1, 2);
    return rb_file_expand_path(argv[0], argc > 1 ? argv[1] : Qnil);
}
VALUE rb_file_s_absolute_path(int argc, const VALUE *argv) {
    rb13_check_arity(argc, 1, 2);
    return rb_file_absolute_path(argv[0], argc > 1 ? argv[1] : Qnil);
}
static VALUE file_s_expand_path(int argc, const VALUE *argv, VALUE k) { (void)k; return rb_file_s_expand_path(argc, argv); }
static VALUE file_s_absolute_path(int argc, const VALUE *argv, VALUE k) { (void)k; return rb_file_s_absolute_path(argc, argv); }
static VALUE file_s_absolute_path_p(VALUE k, VALUE f) { (void)k; f = rb_get_path(f); return RB_BOOL(RSTRING_LEN(f) && RSTRING_PTR(f)[0] == '/'); }
static VALUE file_dirname_n(VALUE fname, long levels) {
    fname = rb_get_path(fname);
    const char *p = RSTRING_PTR(fname);
    long n = RSTRING_LEN(fname);
    for (long l = 0; l < levels; l++) {
        while (n > 1 && p[n - 1] == '/') n--;
        while (n > 0 && p[n - 1] != '/') n--;
        while (n > 1 && p[n - 1] == '/') n--;
        if (n == 0) return rb_usascii_str_new_cstr(".");
    }
    VALUE r = rb_str_new(p, n);
    rb_enc_associate(r, rb_enc_get(fname));
    return r;
}
VALUE rb_file_dirname(VALUE fname) { return file_dirname_n(fname, 1); }
static VALUE file_s_dirname(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 2);
    long lv = argc > 1 ? NUM2LONG(argv[1]) : 1;
    if (lv < 0) rb_raise(rb_eArgError, "negative level: %ld", lv);
    if (lv == 0) return rb_str_dup(rb_get_path(argv[0]));
    return file_dirname_n(argv[0], lv);
}
static VALUE file_s_basename(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 2);
    VALUE fname = rb_get_path(argv[0]);
    const char *p = RSTRING_PTR(fname);
    long n = RSTRING_LEN(fname);
    while (n > 1 && p[n - 1] == '/') n--;
    long b = n;
    while (b > 0 && p[b - 1] != '/') b--;
    if (n == 1 && p[0] == '/') b = 0;
    long len = n - b;
    if (argc > 1) {
        VALUE suf = rb_String(argv[1]);
        const char *s = RSTRING_PTR(suf);
        long sl = RSTRING_LEN(suf);
        if (sl == 2 && s[0] == '.' && s[1] == '*') {
            long d = len - 1;
            while (d > 0 && p[b + d] != '.') d--;
            if (d > 0) len = d;
        } else if (sl < len && !memcmp(p + b + len - sl, s, (size_t)sl)) len -= sl;
    }
    VALUE r = rb_str_new(p + b, len);
    rb_enc_associate(r, rb_enc_get(fname));
    return r;
}
static VALUE file_s_extname(VALUE k, VALUE fname) {
    (void)k;
    fname = rb_get_path(fname);
    const char *p = RSTRING_PTR(fname);
    long n = RSTRING_LEN(fname);
    while (n > 1 && p[n - 1] == '/') n--;
    long b = n;
    while (b > 0 && p[b - 1] != '/') b--;
    long s = b;
    while (s < n && p[s] == '.') s++;
    long dot = -1;
    for (long i = s; i < n; i++) if (p[i] == '.') dot = i;
    if (dot < 0 || dot == n - 1) return rb_str_new(0, 0);
    return rb_str_new(p + dot, n - dot);
}
static void join_into(VALUE out, VALUE a, int *first);
static VALUE join_i(VALUE ary, VALUE outp, int recur) {
    if (recur) rb_raise(rb_eArgError, "recursive array");
    VALUE *pair = (VALUE *)outp;
    int first = (int)FIX2LONG(pair[1]);
    for (long i = 0; i < RARRAY_LEN(ary); i++) join_into(pair[0], RARRAY_AREF(ary, i), &first);
    pair[1] = INT2FIX(first);
    return Qnil;
}
static void join_into(VALUE out, VALUE a, int *first) {
    VALUE ary = rb_check_array_type(a);
    if (!NIL_P(ary)) {
        VALUE pair[2] = {out, INT2FIX(*first)};
        rb_exec_recursive(join_i, ary, (VALUE)pair);
        *first = (int)FIX2LONG(pair[1]);
        return;
    }
    VALUE s = rb_get_path(a);
    if (!*first) {
        long L = RSTRING_LEN(out);
        int ends = L > 0 && RSTRING_PTR(out)[L - 1] == '/';
        int starts = RSTRING_LEN(s) > 0 && RSTRING_PTR(s)[0] == '/';
        if (ends && starts) {
            long k = 0;
            while (k < RSTRING_LEN(s) && RSTRING_PTR(s)[k] == '/') k++;
            rb_str_cat(out, RSTRING_PTR(s) + k, RSTRING_LEN(s) - k);
        } else {
            if (!ends && !starts) rb_str_cat(out, "/", 1);
            rb_str_append(out, s);
        }
    } else rb_str_append(out, s);
    *first = 0;
}
static VALUE file_s_join(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    VALUE out = rb_str_new(0, 0);
    int first = 1;
    for (int i = 0; i < argc; i++) join_into(out, argv[i], &first);
    return out;
}
static VALUE file_s_split(VALUE k, VALUE f) {
    VALUE a[1] = {f};
    return rb_assoc_new(file_s_dirname(1, a, k), file_s_basename(1, a, k));
}
static VALUE file_s_realpath(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 2);
    VALUE p = rb_file_absolute_path(argv[0], argc > 1 ? argv[1] : Qnil);
    char buf[4096];
    if (!realpath(RSTRING_PTR(rb13_str_cstr(p)), buf)) rb_sys_fail_str(p);
    return rb_str_new_cstr(buf);
}
static VALUE file_s_realdirpath(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 2);
    VALUE p = rb_file_absolute_path(argv[0], argc > 1 ? argv[1] : Qnil);
    char buf[4096];
    if (realpath(RSTRING_PTR(rb13_str_cstr(p)), buf)) return rb_str_new_cstr(buf);
    VALUE d = rb_file_dirname(p);
    if (!realpath(RSTRING_PTR(rb13_str_cstr(d)), buf)) rb_sys_fail_str(d);
    VALUE r = rb_str_new_cstr(buf);
    VALUE a[1] = {p};
    VALUE b = file_s_basename(1, a, Qnil);
    if (strcmp(buf, "/")) rb_str_cat(r, "/", 1);
    rb_str_append(r, b);
    return r;
}

/* ------------------------------------------------------------------ File::Stat */
static size_t stat_size(const void *p) { (void)p; return sizeof(rb13_stat_t); }
static const rb_data_type_t stat_type = {"stat", {NULL, RUBY_DEFAULT_FREE, stat_size, {0, 0}}, NULL, NULL, 0};
static VALUE stat_from(rb13_stat_t *st) {
    rb13_stat_t *c = ruby_xmalloc(sizeof *c);
    memcpy(c, st, sizeof *c);
    return rb_data_typed_object_wrap(rb_cStat, c, &stat_type);
}
VALUE rb_stat_new(const rb13_stat_t *st) {
    if (!st) return rb_data_typed_object_wrap(rb_cStat, NULL, &stat_type);
    return stat_from((rb13_stat_t *)st);
}
static rb13_stat_t *get_stat(VALUE s) {
    rb13_stat_t *p = rb_check_typeddata(s, &stat_type);
    if (!p) rb_raise(rb_eTypeError, "uninitialized File::Stat");
    return p;
}
static VALUE stat_alloc(VALUE klass) { return rb_data_typed_object_wrap(klass, NULL, &stat_type); }
static VALUE stat_initialize(VALUE self, VALUE path) {
    path = rb_get_path(path);
    rb13_stat_t st;
    if (stat(RSTRING_PTR(rb13_str_cstr(path)), &st) < 0) rb_sys_fail_str(path);
    rb13_stat_t *c = ruby_xmalloc(sizeof *c);
    memcpy(c, &st, sizeof *c);
    if (DATA_PTR(self)) ruby_xfree(DATA_PTR(self));
    DATA_PTR(self) = c;
    return self;
}
static VALUE stat_init_copy(VALUE self, VALUE orig) {
    rb13_stat_t *o = get_stat(orig);
    rb13_stat_t *c = ruby_xmalloc(sizeof *c);
    memcpy(c, o, sizeof *c);
    DATA_PTR(self) = c;
    return self;
}
static VALUE ts_to_time(struct rb13_timespec ts);
static VALUE stat_mtime(VALUE s) { return ts_to_time(get_stat(s)->st_mtimespec); }
static VALUE stat_atime(VALUE s) { return ts_to_time(get_stat(s)->st_atimespec); }
static VALUE stat_ctime(VALUE s) { return ts_to_time(get_stat(s)->st_ctimespec); }
static VALUE stat_birthtime(VALUE s) { return ts_to_time(get_stat(s)->st_birthtimespec); }
static VALUE stat_size_m(VALUE s) { return LONG2NUM(get_stat(s)->st_size); }
static VALUE stat_size_p(VALUE s) { long n = get_stat(s)->st_size; return n ? LONG2NUM(n) : Qnil; }
static VALUE stat_zero_p(VALUE s) { return RB_BOOL(get_stat(s)->st_size == 0); }
static VALUE stat_mode(VALUE s) { return INT2FIX(get_stat(s)->st_mode); }
static VALUE stat_uid(VALUE s) { return LONG2NUM(get_stat(s)->st_uid); }
static VALUE stat_gid(VALUE s) { return LONG2NUM(get_stat(s)->st_gid); }
static VALUE stat_ino(VALUE s) { return rb_ull2inum(get_stat(s)->st_ino); }
static VALUE stat_dev(VALUE s) { return LONG2NUM(get_stat(s)->st_dev); }
static VALUE stat_rdev(VALUE s) { return LONG2NUM(get_stat(s)->st_rdev); }
static VALUE stat_nlink(VALUE s) { return INT2FIX(get_stat(s)->st_nlink); }
static VALUE stat_blksize(VALUE s) { return LONG2NUM(get_stat(s)->st_blksize); }
static VALUE stat_blocks(VALUE s) { return LONG2NUM(get_stat(s)->st_blocks); }
static int fmt_of(VALUE s) { return get_stat(s)->st_mode & RB13_S_IFMT; }
static VALUE stat_file_p(VALUE s) { return RB_BOOL(fmt_of(s) == RB13_S_IFREG); }
static VALUE stat_dir_p(VALUE s) { return RB_BOOL(fmt_of(s) == RB13_S_IFDIR); }
static VALUE stat_symlink_p(VALUE s) { return RB_BOOL(fmt_of(s) == RB13_S_IFLNK); }
static VALUE stat_pipe_p(VALUE s) { return RB_BOOL(fmt_of(s) == RB13_S_IFIFO); }
static VALUE stat_socket_p(VALUE s) { return RB_BOOL(fmt_of(s) == RB13_S_IFSOCK); }
static VALUE stat_chardev_p(VALUE s) { return RB_BOOL(fmt_of(s) == RB13_S_IFCHR); }
static VALUE stat_blockdev_p(VALUE s) { return RB_BOOL(fmt_of(s) == RB13_S_IFBLK); }
static const char *ftype_of(int mode) {
    switch (mode & RB13_S_IFMT) {
    case RB13_S_IFREG: return "file";
    case RB13_S_IFDIR: return "directory";
    case RB13_S_IFCHR: return "characterSpecial";
    case RB13_S_IFBLK: return "blockSpecial";
    case RB13_S_IFIFO: return "fifo";
    case RB13_S_IFLNK: return "link";
    case RB13_S_IFSOCK: return "socket";
    default: return "unknown";
    }
}
static VALUE stat_ftype(VALUE s) { return rb_usascii_str_new_cstr(ftype_of(get_stat(s)->st_mode)); }
static int mode_access(rb13_stat_t *st, int bit) {
    unsigned uid = geteuid(), gid = getegid();
    if (uid == 0) return bit != 1 || (st->st_mode & 0111) || (st->st_mode & RB13_S_IFMT) == RB13_S_IFDIR;
    if (st->st_uid == uid) return (st->st_mode & (bit << 6)) != 0;
    if (st->st_gid == gid) return (st->st_mode & (bit << 3)) != 0;
    return (st->st_mode & bit) != 0;
}
static VALUE stat_readable_p(VALUE s) { return RB_BOOL(mode_access(get_stat(s), 4)); }
static VALUE stat_writable_p(VALUE s) { return RB_BOOL(mode_access(get_stat(s), 2)); }
static VALUE stat_executable_p(VALUE s) { return RB_BOOL(mode_access(get_stat(s), 1)); }
static VALUE stat_owned_p(VALUE s) { return RB_BOOL(get_stat(s)->st_uid == geteuid()); }
static VALUE stat_setuid_p(VALUE s) { return RB_BOOL(get_stat(s)->st_mode & 04000); }
static VALUE stat_setgid_p(VALUE s) { return RB_BOOL(get_stat(s)->st_mode & 02000); }
static VALUE stat_sticky_p(VALUE s) { return RB_BOOL(get_stat(s)->st_mode & 01000); }
static VALUE stat_cmp(VALUE s, VALUE o) {
    if (!rb_typeddata_is_kind_of(o, &stat_type)) return Qnil;
    struct rb13_timespec a = get_stat(s)->st_mtimespec, b = get_stat(o)->st_mtimespec;
    if (a.tv_sec != b.tv_sec) return INT2FIX(a.tv_sec < b.tv_sec ? -1 : 1);
    if (a.tv_nsec != b.tv_nsec) return INT2FIX(a.tv_nsec < b.tv_nsec ? -1 : 1);
    return INT2FIX(0);
}
static VALUE stat_inspect(VALUE s) {
    rb13_stat_t *st = get_stat(s);
    return rb_sprintf("#<File::Stat dev=0x%x, ino=%llu, mode=0%o, nlink=%u, uid=%u, gid=%u, size=%lld>", st->st_dev,
                      (unsigned long long)st->st_ino, st->st_mode, st->st_nlink, st->st_uid, st->st_gid, (long long)st->st_size);
}

/* ------------------------------------------------------------------ FileTest / File.* */
static int do_stat(VALUE path, rb13_stat_t *st, int link) {
    VALUE io = rb_io_check_io(path);
    if (!NIL_P(io)) return fstat(get_open_fptr(io)->fd, st) == 0;
    path = rb_get_path(path);
    const char *p = RSTRING_PTR(rb13_str_cstr(path));
    return (link ? lstat(p, st) : stat(p, st)) == 0;
}
static VALUE ft_exist(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0)); }
static VALUE ft_file(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0) && (st.st_mode & RB13_S_IFMT) == RB13_S_IFREG); }
static VALUE ft_dir(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0) && (st.st_mode & RB13_S_IFMT) == RB13_S_IFDIR); }
VALUE rb_file_directory_p(VALUE obj, VALUE fname) { return ft_dir(obj, fname); }
static VALUE ft_symlink(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 1) && (st.st_mode & RB13_S_IFMT) == RB13_S_IFLNK); }
static VALUE ft_pipe(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0) && (st.st_mode & RB13_S_IFMT) == RB13_S_IFIFO); }
static VALUE ft_socket(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0) && (st.st_mode & RB13_S_IFMT) == RB13_S_IFSOCK); }
static VALUE ft_chardev(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0) && (st.st_mode & RB13_S_IFMT) == RB13_S_IFCHR); }
static VALUE ft_blockdev(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0) && (st.st_mode & RB13_S_IFMT) == RB13_S_IFBLK); }
static VALUE ft_size_p(VALUE k, VALUE f) { (void)k; rb13_stat_t st; if (!do_stat(f, &st, 0) || st.st_size == 0) return Qnil; return LONG2NUM(st.st_size); }
static VALUE ft_zero(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0) && st.st_size == 0); }
static VALUE ft_size(VALUE k, VALUE f) {
    (void)k;
    rb13_stat_t st;
    if (!do_stat(f, &st, 0)) rb_sys_fail_str(rb_get_path(f));
    return LONG2NUM(st.st_size);
}
static VALUE ft_access(VALUE f, int m) {
    f = rb_get_path(f);
    return RB_BOOL(eaccess(RSTRING_PTR(rb13_str_cstr(f)), m) == 0);
}
static VALUE ft_readable(VALUE k, VALUE f) { (void)k; return ft_access(f, 4); }
static VALUE ft_writable(VALUE k, VALUE f) { (void)k; return ft_access(f, 2); }
static VALUE ft_executable(VALUE k, VALUE f) { (void)k; return ft_access(f, 1); }
static VALUE ft_owned(VALUE k, VALUE f) { (void)k; rb13_stat_t st; return RB_BOOL(do_stat(f, &st, 0) && st.st_uid == geteuid()); }
static VALUE ft_identical(VALUE k, VALUE a, VALUE b) {
    (void)k;
    rb13_stat_t s1, s2;
    if (!do_stat(a, &s1, 0) || !do_stat(b, &s2, 0)) return Qfalse;
    return RB_BOOL(s1.st_dev == s2.st_dev && s1.st_ino == s2.st_ino);
}
static VALUE ft_world_readable(VALUE k, VALUE f) { (void)k; rb13_stat_t st; if (!do_stat(f, &st, 0) || !(st.st_mode & 04)) return Qnil; return INT2FIX(st.st_mode & 0777); }
static VALUE ft_world_writable(VALUE k, VALUE f) { (void)k; rb13_stat_t st; if (!do_stat(f, &st, 0) || !(st.st_mode & 02)) return Qnil; return INT2FIX(st.st_mode & 0777); }
static VALUE file_s_stat(VALUE k, VALUE f) {
    (void)k;
    rb13_stat_t st;
    if (!do_stat(f, &st, 0)) rb_sys_fail_str(rb_get_path(f));
    return stat_from(&st);
}
static VALUE file_s_lstat(VALUE k, VALUE f) {
    (void)k;
    rb13_stat_t st;
    if (!do_stat(f, &st, 1)) rb_sys_fail_str(rb_get_path(f));
    return stat_from(&st);
}
static VALUE file_s_ftype(VALUE k, VALUE f) {
    (void)k;
    rb13_stat_t st;
    if (!do_stat(f, &st, 1)) rb_sys_fail_str(rb_get_path(f));
    return rb_usascii_str_new_cstr(ftype_of(st.st_mode));
}
static VALUE file_s_mtime(VALUE k, VALUE f) { (void)k; rb13_stat_t st; if (!do_stat(f, &st, 0)) rb_sys_fail_str(rb_get_path(f)); return ts_to_time(st.st_mtimespec); }
static VALUE file_s_atime(VALUE k, VALUE f) { (void)k; rb13_stat_t st; if (!do_stat(f, &st, 0)) rb_sys_fail_str(rb_get_path(f)); return ts_to_time(st.st_atimespec); }
static VALUE file_s_ctime(VALUE k, VALUE f) { (void)k; rb13_stat_t st; if (!do_stat(f, &st, 0)) rb_sys_fail_str(rb_get_path(f)); return ts_to_time(st.st_ctimespec); }
static VALUE file_s_birthtime(VALUE k, VALUE f) { (void)k; rb13_stat_t st; if (!do_stat(f, &st, 0)) rb_sys_fail_str(rb_get_path(f)); return ts_to_time(st.st_birthtimespec); }
static VALUE file_s_unlink(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    for (int i = 0; i < argc; i++) {
        VALUE p = rb_get_path(argv[i]);
        if (unlink(RSTRING_PTR(rb13_str_cstr(p))) < 0) rb_sys_fail_str(p);
    }
    return INT2FIX(argc);
}
static VALUE file_s_rename(VALUE k, VALUE a, VALUE b) {
    (void)k;
    a = rb_get_path(a);
    b = rb_get_path(b);
    if (rename(RSTRING_PTR(rb13_str_cstr(a)), RSTRING_PTR(rb13_str_cstr(b))) < 0)
        rb_sys_fail_str(rb_sprintf("(%s, %s)", RSTRING_PTR(a), RSTRING_PTR(b)));
    return INT2FIX(0);
}
static VALUE file_s_symlink(VALUE k, VALUE a, VALUE b) {
    (void)k;
    a = rb_get_path(a);
    b = rb_get_path(b);
    if (symlink(RSTRING_PTR(rb13_str_cstr(a)), RSTRING_PTR(rb13_str_cstr(b))) < 0)
        rb_sys_fail_str(rb_sprintf("(%s, %s)", RSTRING_PTR(a), RSTRING_PTR(b)));
    return INT2FIX(0);
}
static VALUE file_s_link(VALUE k, VALUE a, VALUE b) {
    (void)k;
    a = rb_get_path(a);
    b = rb_get_path(b);
    if (link(RSTRING_PTR(rb13_str_cstr(a)), RSTRING_PTR(rb13_str_cstr(b))) < 0)
        rb_sys_fail_str(rb_sprintf("(%s, %s)", RSTRING_PTR(a), RSTRING_PTR(b)));
    return INT2FIX(0);
}
static VALUE file_s_readlink(VALUE k, VALUE p) {
    (void)k;
    p = rb_get_path(p);
    char buf[4096];
    long n = readlink(RSTRING_PTR(rb13_str_cstr(p)), buf, sizeof buf);
    if (n < 0) rb_sys_fail_str(p);
    return rb_str_new(buf, n);
}
static VALUE file_s_chmod(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, -1);
    int m = NUM2INT(argv[0]);
    for (int i = 1; i < argc; i++) {
        VALUE p = rb_get_path(argv[i]);
        if (chmod(RSTRING_PTR(rb13_str_cstr(p)), (unsigned short)m) < 0) rb_sys_fail_str(p);
    }
    return INT2FIX(argc - 1);
}
static VALUE file_s_chown(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 2, -1);
    unsigned u = NIL_P(argv[0]) ? (unsigned)-1 : (unsigned)NUM2LONG(argv[0]);
    unsigned g = NIL_P(argv[1]) ? (unsigned)-1 : (unsigned)NUM2LONG(argv[1]);
    for (int i = 2; i < argc; i++) {
        VALUE p = rb_get_path(argv[i]);
        if (chown(RSTRING_PTR(rb13_str_cstr(p)), u, g) < 0) rb_sys_fail_str(p);
    }
    return INT2FIX(argc - 2);
}
double rb_num2dbl(VALUE v);
static struct rb13_timeval time_arg_tv(VALUE t);
static VALUE file_s_utime(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 2, -1);
    struct rb13_timeval tv[2];
    int now = NIL_P(argv[0]) && NIL_P(argv[1]);
    if (!now) { tv[0] = time_arg_tv(argv[0]); tv[1] = time_arg_tv(argv[1]); }
    for (int i = 2; i < argc; i++) {
        VALUE p = rb_get_path(argv[i]);
        if (utimes(RSTRING_PTR(rb13_str_cstr(p)), now ? NULL : tv) < 0) rb_sys_fail_str(p);
    }
    return INT2FIX(argc - 2);
}
static VALUE file_s_truncate(VALUE k, VALUE p, VALUE n) {
    (void)k;
    p = rb_get_path(p);
    if (truncate(RSTRING_PTR(rb13_str_cstr(p)), NUM2LONG(n)) < 0) rb_sys_fail_str(p);
    return INT2FIX(0);
}
static VALUE file_s_mkfifo(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 2);
    VALUE p = rb_get_path(argv[0]);
    if (mkfifo(RSTRING_PTR(rb13_str_cstr(p)), (unsigned short)(argc > 1 ? NUM2INT(argv[1]) : 0666)) < 0) rb_sys_fail_str(p);
    return INT2FIX(0);
}
static VALUE file_s_umask(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 0, 1);
    unsigned short old;
    if (argc == 0) { old = umask(0); umask(old); }
    else old = umask((unsigned short)NUM2INT(argv[0]));
    return INT2FIX(old);
}
#define RB_FNM_NOESCAPE 1
#define RB_FNM_PATHNAME 2
#define RB_FNM_DOTMATCH 4
#define RB_FNM_CASEFOLD 8
#define RB_FNM_EXTGLOB 16
static VALUE brace_expand(const char *pat);
static int fnmatch_ruby(const char *pat, const char *s, int flags) {
    int lf = 0;
    if (flags & RB_FNM_NOESCAPE) lf |= 1;
    if (flags & RB_FNM_PATHNAME) lf |= 2;
    if (!(flags & RB_FNM_DOTMATCH)) lf |= 4;
    if (flags & RB_FNM_CASEFOLD) lf |= 16;
    if ((flags & RB_FNM_PATHNAME) && strstr(pat, "**/")) {
        /* "**" com PATHNAME casa zero ou mais diretórios */
        const char *ss = strstr(pat, "**/");
        long pre = ss - pat;
        char *head = alloca((size_t)pre + 1);
        memcpy(head, pat, (size_t)pre);
        head[pre] = 0;
        const char *rest = ss + 3;
        long hl = (long)strlen(head);
        if (hl && strncmp(s, head, (size_t)hl) && fnmatch(head, s, lf & ~2)) return 0;
        const char *t = s + hl;
        for (;;) {
            if (fnmatch_ruby(rest, t, flags)) return 1;
            const char *sl = strchr(t, '/');
            if (!sl) return 0;
            if (!(flags & RB_FNM_DOTMATCH) && *t == '.') return 0;
            t = sl + 1;
        }
    }
    return fnmatch(pat, s, lf) == 0;
}
static VALUE file_s_fnmatch(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 2, 3);
    VALUE pat = rb_String(argv[0]);
    VALUE path = rb_get_path(argv[1]);
    int flags = argc > 2 ? NUM2INT(argv[2]) : 0;
    const char *s = RSTRING_PTR(rb13_str_cstr(path));
    if (flags & RB_FNM_EXTGLOB) {
        VALUE alts = brace_expand(RSTRING_PTR(rb13_str_cstr(pat)));
        for (long i = 0; i < RARRAY_LEN(alts); i++)
            if (fnmatch_ruby(RSTRING_PTR(RARRAY_AREF(alts, i)), s, flags)) return Qtrue;
        return Qfalse;
    }
    return RB_BOOL(fnmatch_ruby(RSTRING_PTR(rb13_str_cstr(pat)), s, flags));
}
static VALUE file_initialize(int argc, const VALUE *argv, VALUE io) {
    VALUE opt = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opt = argv[argc - 1]; argc--; }
    rb13_check_arity(argc, 1, 3);
    if (FIXNUM_P(argv[0])) return io_initialize(argc, argv, io);
    VALUE path = rb_get_path(argv[0]);
    VALUE vmode = argc > 1 ? argv[1] : Qnil;
    int oflags = 0;
    int fm = parse_mode_arg(vmode, opt, &oflags);
    if (NIL_P(vmode) && HASH_P(opt)) vmode = rb_hash_lookup2(opt, ID2SYM(rb_intern("mode")), Qnil);
    int perm = argc > 2 && !NIL_P(argv[2]) ? NUM2INT(argv[2]) : 0666;
    if (HASH_P(opt) && !NIL_P(rb_hash_lookup2(opt, ID2SYM(rb_intern("perm")), Qnil)))
        perm = NUM2INT(rb_hash_lookup2(opt, ID2SYM(rb_intern("perm")), Qnil));
    if (HASH_P(opt) && !NIL_P(rb_hash_lookup2(opt, ID2SYM(rb_intern("flags")), Qnil)))
        oflags |= NUM2INT(rb_hash_lookup2(opt, ID2SYM(rb_intern("flags")), Qnil));
    int fd = rb_cloexec_open(RSTRING_PTR(rb13_str_cstr(path)), oflags, (unsigned short)perm);
    if (fd < 0) rb_sys_fail_str(path);
    rb_io_t *f = rb_io_make_open_file(io);
    f->fd = fd;
    f->mode = fm | rb_io_oflags_fmode(oflags & ~RB13_O_ACCMODE);
    f->pathv = rb_str_freeze(rb_str_dup(path));
    if (isatty(fd)) f->mode |= FMODE_TTY | FMODE_DUPLEX;
    apply_mode_encoding(f, vmode, opt);
    return io;
}
static VALUE file_path(VALUE io) {
    rb_io_t *f = get_fptr(io);
    return NIL_P(f->pathv) ? Qnil : rb_str_dup(f->pathv);
}
static VALUE file_size(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    wbuf_flush_raw(f);
    rb13_stat_t st;
    if (fstat(f->fd, &st) < 0) rb_sys_fail(NULL);
    return LONG2NUM(st.st_size);
}
static VALUE file_truncate(VALUE io, VALUE n) {
    rb_io_t *f = get_open_fptr(io);
    wbuf_flush_raw(f);
    if (ftruncate(f->fd, NUM2LONG(n)) < 0) rb_sys_fail(NULL);
    return INT2FIX(0);
}
static VALUE file_flock(VALUE io, VALUE op) {
    rb_io_t *f = get_open_fptr(io);
    wbuf_flush_raw(f);
    int o = NUM2INT(op);
    for (;;) {
        if (flock(f->fd, o) == 0) return INT2FIX(0);
        int e = rb13_errno;
        if (e == RB13_EAGAIN && (o & 4)) return Qfalse;
        if (e == RB13_EINTR || e == RB13_EAGAIN) { rb13_check_ints(); usleep(10000); continue; }
        rb_sys_fail(NIL_P(f->pathv) ? NULL : RSTRING_PTR(f->pathv));
    }
}
static VALUE file_chmod(VALUE io, VALUE m) {
    rb_io_t *f = get_open_fptr(io);
    if (fchmod(f->fd, (unsigned short)NUM2INT(m)) < 0) rb_sys_fail(NULL);
    return INT2FIX(0);
}
static VALUE file_mtime(VALUE io) { rb13_stat_t st; if (fstat(get_open_fptr(io)->fd, &st) < 0) rb_sys_fail(NULL); return ts_to_time(st.st_mtimespec); }
static VALUE file_atime(VALUE io) { rb13_stat_t st; if (fstat(get_open_fptr(io)->fd, &st) < 0) rb_sys_fail(NULL); return ts_to_time(st.st_atimespec); }
static VALUE file_ctime(VALUE io) { rb13_stat_t st; if (fstat(get_open_fptr(io)->fd, &st) < 0) rb_sys_fail(NULL); return ts_to_time(st.st_ctimespec); }
static VALUE file_lstat(VALUE io) {
    rb_io_t *f = get_open_fptr(io);
    rb13_stat_t st;
    if (NIL_P(f->pathv) || lstat(RSTRING_PTR(f->pathv), &st) < 0) rb_sys_fail(NULL);
    return stat_from(&st);
}

/* ------------------------------------------------------------------ IO.read / write / readlines / foreach */
static VALUE open_for(VALUE path, const char *mode, VALUE opt) {
    VALUE p = rb_check_funcall(path, id_to_path, 0, NULL);
    if (STRING_P(path) && RSTRING_LEN(path) > 0 && RSTRING_PTR(path)[0] == '|') {
        VALUE cmd = rb_str_substr(path, 1, RSTRING_LEN(path) - 1);
        VALUE args[2] = {cmd, rb_str_new_cstr(mode)};
        return rb_funcallv(rb_cIO, rb_intern("popen"), 2, args);
    }
    (void)p;
    VALUE args[3];
    int n = 0;
    args[n++] = path;
    VALUE m = HASH_P(opt) ? rb_hash_lookup2(opt, ID2SYM(rb_intern("mode")), Qnil) : Qnil;
    args[n++] = NIL_P(m) ? rb_str_new_cstr(mode) : m;
    if (HASH_P(opt)) args[n++] = opt;
    return rb_class_new_instance(n, args, rb_cFile);
}
typedef struct { VALUE io; int argc; const VALUE *argv; long off; } rdarg;
static VALUE s_read_body(VALUE a) {
    rdarg *r = (rdarg *)a;
    if (r->off > 0) io_seek_to(r->io, r->off, 0);
    return io_read(r->argc, r->argv, r->io);
}
static VALUE io_s_read(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    VALUE opt = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opt = argv[argc - 1]; argc--; }
    rb13_check_arity(argc, 1, 3);
    VALUE io = open_for(argv[0], "r", opt);
    VALUE len = argc > 1 ? argv[1] : Qnil;
    rdarg r = {io, NIL_P(len) ? 0 : 1, &argv[1], argc > 2 ? NUM2LONG(argv[2]) : 0};
    return rb_ensure(s_read_body, (VALUE)&r, rb_io_close, io);
}
static VALUE io_s_binread(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 3);
    VALUE io = open_for(argv[0], "rb", Qnil);
    rdarg r = {io, argc > 1 && !NIL_P(argv[1]) ? 1 : 0, &argv[1], argc > 2 ? NUM2LONG(argv[2]) : 0};
    VALUE s = rb_ensure(s_read_body, (VALUE)&r, rb_io_close, io);
    if (STRING_P(s)) rb_enc_associate(s, rb_ascii8bit_encoding());
    return s;
}
typedef struct { VALUE io, str; long off; } wrarg;
static VALUE s_write_body(VALUE a) {
    wrarg *w = (wrarg *)a;
    if (w->off >= 0) io_seek_to(w->io, w->off, 0);
    return LONG2NUM(io_write_str(w->io, w->str));
}
static VALUE s_write(int argc, const VALUE *argv, int bin) {
    VALUE opt = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opt = argv[argc - 1]; argc--; }
    rb13_check_arity(argc, 2, 3);
    long off = argc > 2 && !NIL_P(argv[2]) ? NUM2LONG(argv[2]) : -1;
    VALUE io;
    if (off >= 0) {
        VALUE path = rb_get_path(argv[0]);
        int fd = rb_cloexec_open(RSTRING_PTR(rb13_str_cstr(path)), RB13_O_WRONLY | RB13_O_CREAT, 0666);
        if (fd < 0) rb_sys_fail_str(path);
        io = prep_io(fd, FMODE_WRITABLE | (bin ? FMODE_BINMODE : 0), rb_cFile, RSTRING_PTR(path));
    } else io = open_for(argv[0], bin ? "wb" : "w", opt);
    wrarg w = {io, argv[1], off};
    return rb_ensure(s_write_body, (VALUE)&w, rb_io_close, io);
}
static VALUE io_s_write(int argc, const VALUE *argv, VALUE k) { (void)k; return s_write(argc, argv, 0); }
static VALUE io_s_binwrite(int argc, const VALUE *argv, VALUE k) { (void)k; return s_write(argc, argv, 1); }
typedef struct { VALUE io; int argc; const VALUE *argv; int each; } rlarg;
static VALUE s_lines_body(VALUE a) {
    rlarg *r = (rlarg *)a;
    if (r->each) return io_each_line(r->argc, r->argv, r->io);
    return io_readlines(r->argc, r->argv, r->io);
}
static VALUE io_s_readlines(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 4);
    VALUE opt = argc > 1 && HASH_P(argv[argc - 1]) ? argv[argc - 1] : Qnil;
    VALUE io = open_for(argv[0], "r", opt);
    rlarg r = {io, argc - 1, argv + 1, 0};
    return rb_ensure(s_lines_body, (VALUE)&r, rb_io_close, io);
}
static VALUE io_s_foreach(int argc, const VALUE *argv, VALUE k) {
    RETURN_ENUMERATOR(k, argc, argv);
    rb13_check_arity(argc, 1, 4);
    VALUE opt = argc > 1 && HASH_P(argv[argc - 1]) ? argv[argc - 1] : Qnil;
    VALUE io = open_for(argv[0], "r", opt);
    rlarg r = {io, argc - 1, argv + 1, 1};
    rb_ensure(s_lines_body, (VALUE)&r, rb_io_close, io);
    return Qnil;
}
static VALUE io_s_copy_stream(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 2, 4);
    VALUE src = argv[0], dst = argv[1];
    int close_src = 0, close_dst = 0;
    if (NIL_P(rb_io_check_io(src)) && !rb_respond_to(src, rb_intern("read")) && !rb_respond_to(src, id_readpartial)) {
        src = open_for(src, "rb", Qnil);
        close_src = 1;
    }
    if (NIL_P(rb_io_check_io(dst)) && !rb_respond_to(dst, id_write)) {
        dst = open_for(dst, "wb", Qnil);
        close_dst = 1;
    }
    long limit = argc > 2 && !NIL_P(argv[2]) ? NUM2LONG(argv[2]) : -1;
    if (argc > 3 && !NIL_P(argv[3])) io_seek_to(src, NUM2LONG(argv[3]), 0);
    long total = 0;
    for (;;) {
        long want = limit < 0 ? 16384 : (limit - total < 16384 ? limit - total : 16384);
        if (want <= 0) break;
        VALUE n = LONG2NUM(want);
        VALUE chunk = rb_funcall(src, rb_intern("read"), 1, n);
        if (NIL_P(chunk) || RSTRING_LEN(chunk) == 0) break;
        rb_io_write(dst, chunk);
        total += RSTRING_LEN(chunk);
    }
    if (close_src) rb_io_close(src);
    if (close_dst) rb_io_close(dst);
    return LONG2NUM(total);
}
static VALUE io_s_select(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 4);
    VALUE sets[3] = {argc > 0 ? argv[0] : Qnil, argc > 1 ? argv[1] : Qnil, argc > 2 ? argv[2] : Qnil};
    struct rb13_timeval tv, *tvp = NULL;
    if (argc > 3 && !NIL_P(argv[3])) {
        double t = NUM2DBL(argv[3]);
        if (t < 0) rb_raise(rb_eArgError, "time interval must not be negative");
        tv.tv_sec = (long)t;
        tv.tv_usec = (int)((t - (double)tv.tv_sec) * 1e6);
        tvp = &tv;
    }
    rb_fdset_t fs[3];
    int maxfd = -1, any_pending = 0;
    for (int i = 0; i < 3; i++) {
        rb_fd_init(&fs[i]);
        if (NIL_P(sets[i])) continue;
        VALUE a = rb_convert_type(sets[i], T_ARRAY, "Array", "to_ary");
        sets[i] = a;
        for (long j = 0; j < RARRAY_LEN(a); j++) {
            VALUE io = rb_io_get_io(RARRAY_AREF(a, j));
            if (i == 1) io = write_io_of(io);
            rb_io_t *f = get_open_fptr(io);
            if (i == 0 && f->rbuf.len) any_pending = 1;
            if (i == 1) wbuf_flush_raw(f);
            rb_fd_set(f->fd, &fs[i]);
            if (f->fd > maxfd) maxfd = f->fd;
        }
    }
    struct rb13_timeval zero = {0, 0};
    int n = rb_thread_fd_select(maxfd + 1, &fs[0], &fs[1], &fs[2], any_pending ? &zero : tvp);
    if (n < 0) { for (int i = 0; i < 3; i++) rb_fd_term(&fs[i]); rb_sys_fail(NULL); }
    if (n == 0 && !any_pending) { for (int i = 0; i < 3; i++) rb_fd_term(&fs[i]); return Qnil; }
    VALUE res = rb_ary_new();
    for (int i = 0; i < 3; i++) {
        VALUE out = rb_ary_new();
        if (!NIL_P(sets[i])) {
            for (long j = 0; j < RARRAY_LEN(sets[i]); j++) {
                VALUE obj = RARRAY_AREF(sets[i], j);
                VALUE io = rb_io_get_io(obj);
                if (i == 1) io = write_io_of(io);
                rb_io_t *f = RFILE(io)->fptr;
                if (rb_fd_isset(f->fd, &fs[i]) || (i == 0 && f->rbuf.len)) rb_ary_push(out, obj);
            }
        }
        rb_ary_push(res, out);
        rb_fd_term(&fs[i]);
    }
    return res;
}

/* ------------------------------------------------------------------ processos */
static VALUE status_new(int pid, int status) {
    VALUE s = rb_obj_alloc(cProcessStatus);
    rb_ivar_set(s, rb_intern("@pid"), INT2FIX(pid));
    rb_ivar_set(s, rb_intern("@status"), INT2FIX(status));
    return s;
}
void rb_last_status_set(int status, int pid) { last_status = status_new(pid, status); }
VALUE rb_last_status_get(void) { return last_status; }
static void last_status_clear(void) { last_status = Qnil; }
static int st_of(VALUE s) { return (int)FIX2LONG(rb_ivar_get(s, rb_intern("@status"))); }
static VALUE pst_pid(VALUE s) { return rb_ivar_get(s, rb_intern("@pid")); }
static VALUE pst_to_i(VALUE s) { return INT2FIX(st_of(s)); }
#define WSTAT_EXITED(s) (((s) & 0x7f) == 0)
#define WSTAT_EXITSTATUS(s) (((s) >> 8) & 0xff)
#define WSTAT_SIGNALED(s) (((s) & 0x7f) != 0x7f && ((s) & 0x7f) != 0)
#define WSTAT_TERMSIG(s) ((s) & 0x7f)
#define WSTAT_STOPPED(s) (((s) & 0x7f) == 0x7f)
static VALUE pst_exited(VALUE s) { return RB_BOOL(WSTAT_EXITED(st_of(s))); }
static VALUE pst_exitstatus(VALUE s) { int v = st_of(s); return WSTAT_EXITED(v) ? INT2FIX(WSTAT_EXITSTATUS(v)) : Qnil; }
static VALUE pst_success(VALUE s) { int v = st_of(s); if (!WSTAT_EXITED(v)) return Qnil; return RB_BOOL(WSTAT_EXITSTATUS(v) == 0); }
static VALUE pst_signaled(VALUE s) { return RB_BOOL(WSTAT_SIGNALED(st_of(s))); }
static VALUE pst_termsig(VALUE s) { int v = st_of(s); return WSTAT_SIGNALED(v) ? INT2FIX(WSTAT_TERMSIG(v)) : Qnil; }
static VALUE pst_stopped(VALUE s) { return RB_BOOL(WSTAT_STOPPED(st_of(s))); }
static VALUE pst_stopsig(VALUE s) { int v = st_of(s); return WSTAT_STOPPED(v) ? INT2FIX((v >> 8) & 0xff) : Qnil; }
static VALUE pst_coredump(VALUE s) { return RB_BOOL(st_of(s) & 0x80); }
static VALUE pst_eq(VALUE s, VALUE o) {
    if (!SPECIAL_CONST_P(o) && rb_obj_is_kind_of(o, cProcessStatus)) return RB_BOOL(st_of(s) == st_of(o));
    return rb_equal(INT2FIX(st_of(s)), o);
}
static VALUE pst_and(VALUE s, VALUE m) { return INT2FIX(st_of(s) & NUM2INT(m)); }
static VALUE pst_rshift(VALUE s, VALUE m) { return INT2FIX(st_of(s) >> NUM2INT(m)); }
const char *ruby_signal_name(int no);
static VALUE pst_to_s(VALUE s) {
    int v = st_of(s);
    VALUE r = rb_sprintf("pid %ld", FIX2LONG(pst_pid(s)));
    if (WSTAT_STOPPED(v)) rb_str_catf(r, " stopped SIG%s (signal %d)", ruby_signal_name((v >> 8) & 0xff), (v >> 8) & 0xff);
    else if (WSTAT_SIGNALED(v)) rb_str_catf(r, " SIG%s (signal %d)", ruby_signal_name(WSTAT_TERMSIG(v)), WSTAT_TERMSIG(v));
    else rb_str_catf(r, " exit %d", WSTAT_EXITSTATUS(v));
    if (v & 0x80) rb_str_cat_cstr(r, " (core dumped)");
    return r;
}
static VALUE pst_inspect(VALUE s) {
    VALUE r = rb_str_new_cstr("#<Process::Status: ");
    rb_str_append(r, pst_to_s(s));
    rb_str_cat_cstr(r, ">");
    return r;
}
typedef struct { int pid, *st, fl, r, err; } waitarg;
static void *wait_nogvl(void *a) {
    waitarg *w = a;
    w->r = waitpid(w->pid, w->st, w->fl);
    w->err = rb13_errno;
    return NULL;
}
int rb_waitpid(int pid, int *status, int flags) {
    int st = 0;
    waitarg w = {pid, &st, flags, 0, 0};
    for (;;) {
        rb_thread_call_without_gvl(wait_nogvl, &w, NULL, NULL);
        if (w.r < 0 && w.err == RB13_EINTR) { rb13_check_ints(); continue; }
        break;
    }
    rb13_errno = w.err;
    if (status) *status = st;
    if (w.r > 0) rb_last_status_set(st, w.r);
    else if (w.r < 0 || (w.r == 0 && (flags & 1))) last_status_clear();
    return w.r;
}
void rb_syswait(int pid) { int st; rb_waitpid(pid, &st, 0); }
static void popen_wait(rb_io_t *f) {
    int st;
    rb_waitpid(f->pid, &st, 0);
    f->pid = 0;
}
static int has_meta(const char *s) {
    for (; *s; s++) if (strchr("*?{}[]<>()~&|\\$;'`\"\n#=%", *s)) return 1;
    return 0;
}
typedef struct {
    VALUE env;        /* Array "K=V" */
    VALUE argv;       /* Array de String */
    VALUE prog;
    int redir_from[16], redir_to[16], nredir;
    VALUE open_path[16];
    int open_fd[16], open_flags[16], nopen;
    VALUE chdir;
    int unsetenv_others;
    int pgroup;
} spawnspec;
static int fd_of_redirect(VALUE v) {
    if (FIXNUM_P(v)) return (int)FIX2LONG(v);
    if (SYMBOL_P(v)) {
        const char *s = rb_id2name(rb_sym2id(v));
        if (!strcmp(s, "in")) return 0;
        if (!strcmp(s, "out")) return 1;
        if (!strcmp(s, "err")) return 2;
        rb_raise(rb_eArgError, "wrong exec redirect symbol: %s", s);
    }
    VALUE io = rb_io_check_io(v);
    if (!NIL_P(io)) {
        rb_io_t *f = get_open_fptr(write_io_of(io));
        wbuf_flush_raw(f);
        return f->fd;
    }
    return -1;
}
static int spawn_opt_i(VALUE key, VALUE val, VALUE arg) {
    spawnspec *sp = (spawnspec *)arg;
    if (SYMBOL_P(key)) {
        const char *k = rb_id2name(rb_sym2id(key));
        if (!strcmp(k, "chdir")) { sp->chdir = rb_get_path(val); return ST_CONTINUE; }
        if (!strcmp(k, "unsetenv_others")) { sp->unsetenv_others = RTEST(val); return ST_CONTINUE; }
        if (!strcmp(k, "pgroup")) { sp->pgroup = RTEST(val); return ST_CONTINUE; }
        if (!strcmp(k, "close_others") || !strcmp(k, "umask") || !strcmp(k, "new_pgroup") || !strcmp(k, "rlimit_core") ||
            !strcmp(k, "exception"))
            return ST_CONTINUE;
        if (strcmp(k, "in") && strcmp(k, "out") && strcmp(k, "err")) rb_raise(rb_eArgError, "wrong exec option symbol: %s", k);
    }
    VALUE keys = rb_check_array_type(key);
    long nk = NIL_P(keys) ? 1 : RARRAY_LEN(keys);
    for (long i = 0; i < nk; i++) {
        int child = fd_of_redirect(NIL_P(keys) ? key : RARRAY_AREF(keys, i));
        if (child < 0) rb_raise(rb_eArgError, "wrong exec option");
        int parent = fd_of_redirect(val);
        if (parent >= 0) {
            if (sp->nredir < 16) { sp->redir_from[sp->nredir] = parent; sp->redir_to[sp->nredir++] = child; }
            continue;
        }
        if (SYMBOL_P(val) && !strcmp(rb_id2name(rb_sym2id(val)), "close")) {
            if (sp->nredir < 16) { sp->redir_from[sp->nredir] = -1; sp->redir_to[sp->nredir++] = child; }
            continue;
        }
        VALUE path, mode = Qnil;
        VALUE a = rb_check_array_type(val);
        if (!NIL_P(a)) {
            path = rb_get_path(RARRAY_AREF(a, 0));
            if (RARRAY_LEN(a) > 1) mode = RARRAY_AREF(a, 1);
        } else path = rb_get_path(val);
        int fl;
        if (NIL_P(mode)) fl = child == 0 ? RB13_O_RDONLY : RB13_O_WRONLY | RB13_O_CREAT | RB13_O_TRUNC;
        else if (FIXNUM_P(mode)) fl = (int)FIX2LONG(mode);
        else fl = rb_io_modestr_oflags(RSTRING_PTR(rb13_str_cstr(rb_String(mode))));
        if (sp->nopen < 16) {
            sp->open_path[sp->nopen] = path;
            sp->open_fd[sp->nopen] = child;
            sp->open_flags[sp->nopen++] = fl;
        }
    }
    return ST_CONTINUE;
}
static int env_merge_i(VALUE k, VALUE v, VALUE ary) {
    k = rb_String(k);
    VALUE prefix = rb_str_dup(k);
    rb_str_cat(prefix, "=", 1);
    for (long i = RARRAY_LEN(ary) - 1; i >= 0; i--) {
        VALUE e = RARRAY_AREF(ary, i);
        if (RSTRING_LEN(e) >= RSTRING_LEN(prefix) && !memcmp(RSTRING_PTR(e), RSTRING_PTR(prefix), (size_t)RSTRING_LEN(prefix)))
            rb_ary_delete_at(ary, i);
    }
    if (!NIL_P(v)) {
        rb_str_append(prefix, rb_String(v));
        rb_ary_push(ary, prefix);
    }
    return ST_CONTINUE;
}
static void spawn_parse(int argc, const VALUE *argv, spawnspec *sp) {
    memset(sp, 0, sizeof *sp);
    sp->env = Qnil;
    sp->chdir = Qnil;
    VALUE envh = Qnil, opt = Qnil;
    if (argc > 0 && HASH_P(argv[0])) { envh = argv[0]; argc--; argv++; }
    if (argc > 0 && HASH_P(argv[argc - 1])) { opt = argv[argc - 1]; argc--; }
    if (argc < 1) rb_raise(rb_eArgError, "wrong number of arguments (given 0, expected 1+)");
    sp->argv = rb_ary_new();
    VALUE first = argv[0];
    VALUE pair = rb_check_array_type(first);
    if (argc == 1 && NIL_P(pair)) {
        VALUE cmd = rb_String(first);
        const char *c = RSTRING_PTR(rb13_str_cstr(cmd));
        if (has_meta(c)) {
            sp->prog = rb_str_new_cstr("/bin/sh");
            rb_ary_push(sp->argv, rb_str_new_cstr("sh"));
            rb_ary_push(sp->argv, rb_str_new_cstr("-c"));
            rb_ary_push(sp->argv, cmd);
        } else {
            VALUE words = rb_str_split(cmd, " ");
            for (long i = 0; i < RARRAY_LEN(words); i++)
                if (RSTRING_LEN(RARRAY_AREF(words, i))) rb_ary_push(sp->argv, RARRAY_AREF(words, i));
            if (RARRAY_LEN(sp->argv) == 0) rb_raise(rb_eArgError, "empty command");
            sp->prog = RARRAY_AREF(sp->argv, 0);
        }
    } else {
        if (!NIL_P(pair)) {
            sp->prog = rb_String(RARRAY_AREF(pair, 0));
            rb_ary_push(sp->argv, rb_String(RARRAY_AREF(pair, 1)));
        } else {
            sp->prog = rb_String(first);
            rb_ary_push(sp->argv, sp->prog);
        }
        for (int i = 1; i < argc; i++) rb_ary_push(sp->argv, rb_String(argv[i]));
    }
    if (!NIL_P(envh) || !NIL_P(opt)) {
        sp->env = rb_ary_new();
        if (!NIL_P(opt)) rb_hash_foreach(opt, spawn_opt_i, (VALUE)sp);
        if (!sp->unsetenv_others) for (char **e = environ; e && *e; e++) rb_ary_push(sp->env, rb_str_new_cstr(*e));
        if (!NIL_P(envh)) rb_hash_foreach(envh, env_merge_i, sp->env);
    }
}
static char **cstr_vec(VALUE ary) {
    long n = RARRAY_LEN(ary);
    char **v = ruby_xmalloc(sizeof(char *) * (size_t)(n + 1));
    for (long i = 0; i < n; i++) v[i] = RSTRING_PTR(rb13_str_cstr(RARRAY_AREF(ary, i)));
    v[n] = NULL;
    return v;
}
/* devolve o pid ou -1 com errno */
static int do_spawn(spawnspec *sp, int extra_from, int extra_to, int extra2_from, int extra2_to, int close1, int close2) {
    char fa[256];
    memset(fa, 0, sizeof fa);
    posix_spawn_file_actions_init(fa);
    for (int i = 0; i < sp->nopen; i++)
        posix_spawn_file_actions_addopen(fa, sp->open_fd[i], RSTRING_PTR(rb13_str_cstr(sp->open_path[i])), sp->open_flags[i], 0644);
    for (int i = 0; i < sp->nredir; i++) {
        if (sp->redir_from[i] < 0) posix_spawn_file_actions_addclose(fa, sp->redir_to[i]);
        else posix_spawn_file_actions_adddup2(fa, sp->redir_from[i], sp->redir_to[i]);
    }
    if (extra_from >= 0) posix_spawn_file_actions_adddup2(fa, extra_from, extra_to);
    if (extra2_from >= 0) posix_spawn_file_actions_adddup2(fa, extra2_from, extra2_to);
    if (close1 >= 0) posix_spawn_file_actions_addclose(fa, close1);
    if (close2 >= 0) posix_spawn_file_actions_addclose(fa, close2);
    if (!NIL_P(sp->chdir)) posix_spawn_file_actions_addchdir_np(fa, RSTRING_PTR(rb13_str_cstr(sp->chdir)));
    char **av = cstr_vec(sp->argv);
    char **ev = NIL_P(sp->env) ? environ : cstr_vec(sp->env);
    int pid = -1;
    if (!NIL_P(orig_stdout) && RFILE(orig_stdout)->fptr) wbuf_flush_raw(RFILE(orig_stdout)->fptr);
    if (!NIL_P(orig_stderr) && RFILE(orig_stderr)->fptr) wbuf_flush_raw(RFILE(orig_stderr)->fptr);
    int r = posix_spawnp(&pid, RSTRING_PTR(rb13_str_cstr(sp->prog)), fa, NULL, av, ev);
    posix_spawn_file_actions_destroy(fa);
    ruby_xfree(av);
    if (ev != environ) ruby_xfree(ev);
    if (r != 0) { rb13_errno = r; return -1; }
    rb_update_max_fd(pid > 0 ? 0 : 0);
    return pid;
}
int rb_spawn_err(int argc, const VALUE *argv, char *errmsg, size_t errlen) {
    spawnspec sp;
    spawn_parse(argc, argv, &sp);
    int pid = do_spawn(&sp, -1, -1, -1, -1, -1, -1);
    if (pid < 0 && errmsg && errlen) snprintf(errmsg, errlen, "%s", RSTRING_PTR(sp.prog));
    return pid;
}
int rb_spawn(int argc, const VALUE *argv) { return rb_spawn_err(argc, argv, NULL, 0); }
static VALUE f_spawn(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    spawnspec sp;
    spawn_parse(argc, argv, &sp);
    int pid = do_spawn(&sp, -1, -1, -1, -1, -1, -1);
    if (pid < 0) rb_sys_fail_str(sp.prog);
    return INT2FIX(pid);
}
static VALUE f_system(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    int exc = 0;
    if (argc > 0 && HASH_P(argv[argc - 1])) exc = RTEST(rb_hash_lookup2(argv[argc - 1], ID2SYM(id_exception), Qfalse));
    spawnspec sp;
    spawn_parse(argc, argv, &sp);
    int pid = do_spawn(&sp, -1, -1, -1, -1, -1, -1);
    if (pid < 0) {
        int e = rb13_errno;
        rb_last_status_set(127 << 8, 0);
        if (exc) rb_syserr_fail(e, RSTRING_PTR(sp.prog));
        return Qnil;
    }
    int st;
    rb_waitpid(pid, &st, 0);
    int ok = WSTAT_EXITED(st) && WSTAT_EXITSTATUS(st) == 0;
    if (!ok && exc) rb_raise(rb_eRuntimeError, "Command failed with %s: %s", RSTRING_PTR(pst_to_s(last_status)), RSTRING_PTR(sp.prog));
    if (WSTAT_EXITED(st) && WSTAT_EXITSTATUS(st) == 127 && sp.argv != Qnil) {}
    return RB_BOOL(ok);
}
static VALUE f_backquote(VALUE self, VALUE cmd) {
    (void)self;
    cmd = rb_String(cmd);
    int fds[2];
    if (rb_pipe(fds) < 0) rb_sys_fail(NULL);
    spawnspec sp;
    VALUE a[1] = {cmd};
    spawn_parse(1, a, &sp);
    int pid = do_spawn(&sp, fds[1], 1, -1, -1, fds[0], -1);
    close(fds[1]);
    if (pid < 0) { int e = rb13_errno; close(fds[0]); rb_syserr_fail(e, RSTRING_PTR(cmd)); }
    VALUE io = prep_io(fds[0], FMODE_READABLE, rb_cIO, NULL);
    VALUE out = read_all(RFILE(io)->fptr);
    rb_io_close(io);
    int st;
    rb_waitpid(pid, &st, 0);
    rb_enc_associate(out, rb_default_external_encoding());
    return out;
}
static VALUE io_s_popen(int argc, const VALUE *argv, VALUE klass) {
    VALUE opt = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opt = argv[argc - 1]; argc--; }
    VALUE envh = Qnil;
    if (argc > 0 && HASH_P(argv[0])) { envh = argv[0]; argc--; argv++; }
    rb13_check_arity(argc, 1, 2);
    VALUE cmd = argv[0];
    VALUE vmode = argc > 1 ? argv[1] : Qnil;
    int fm = parse_mode_arg(vmode, opt, NULL);
    VALUE cmdargs[3];
    int nc = 0;
    if (!NIL_P(envh)) cmdargs[nc++] = envh;
    VALUE ary = rb_check_array_type(cmd);
    VALUE sopt = Qnil;
    if (!NIL_P(ary) && RARRAY_LEN(ary) > 0 && HASH_P(RARRAY_AREF(ary, RARRAY_LEN(ary) - 1))) {
        sopt = RARRAY_AREF(ary, RARRAY_LEN(ary) - 1);
        ary = rb_ary_subseq(ary, 0, RARRAY_LEN(ary) - 1);
    }
    if (!NIL_P(ary) && RARRAY_LEN(ary) > 0 && HASH_P(RARRAY_AREF(ary, 0))) {
        if (nc == 0) cmdargs[nc++] = RARRAY_AREF(ary, 0);
        ary = rb_ary_subseq(ary, 1, RARRAY_LEN(ary) - 1);
    }
    VALUE total = rb_ary_new_from_values(nc, cmdargs);
    if (!NIL_P(ary)) rb_ary_cat(total, RARRAY_PTR(ary), RARRAY_LEN(ary));
    else {
        VALUE c = rb_String(cmd);
        if (RSTRING_LEN(c) == 1 && RSTRING_PTR(c)[0] == '-') rb_raise(rb_eNotImpError, "fork() function is unimplemented on this machine");
        rb_ary_push(total, c);
    }
    if (!NIL_P(sopt)) rb_ary_push(total, sopt);
    spawnspec sp;
    spawn_parse((int)RARRAY_LEN(total), RARRAY_PTR(total), &sp);
    int rp[2] = {-1, -1}, wp[2] = {-1, -1};
    if ((fm & FMODE_READABLE) && rb_pipe(rp) < 0) rb_sys_fail(NULL);
    if ((fm & FMODE_WRITABLE) && rb_pipe(wp) < 0) rb_sys_fail(NULL);
    int pid = do_spawn(&sp, rp[1], 1, wp[0], 0, rp[0], wp[1]);
    if (rp[1] >= 0) close(rp[1]);
    if (wp[0] >= 0) close(wp[0]);
    if (pid < 0) {
        int e = rb13_errno;
        if (rp[0] >= 0) close(rp[0]);
        if (wp[1] >= 0) close(wp[1]);
        rb_syserr_fail(e, RSTRING_PTR(sp.prog));
    }
    VALUE io;
    if ((fm & FMODE_READWRITE) == FMODE_READWRITE) {
        io = prep_io(rp[0], FMODE_READABLE | FMODE_DUPLEX, klass, NULL);
        VALUE w = prep_io(wp[1], FMODE_WRITABLE | FMODE_SYNC, klass, NULL);
        RFILE(io)->fptr->tied_io_for_writing = w;
    } else if (fm & FMODE_READABLE) io = prep_io(rp[0], FMODE_READABLE, klass, NULL);
    else io = prep_io(wp[1], FMODE_WRITABLE | FMODE_SYNC, klass, NULL);
    RFILE(io)->fptr->pid = pid;
    apply_mode_encoding(RFILE(io)->fptr, vmode, opt);
    if (rb_block_given_p()) return rb_ensure(rb_yield, io, rb_io_close, io);
    return io;
}
int rb_proc_exec(const char *cmd) {
    char *av[4] = {"sh", "-c", (char *)cmd, NULL};
    if (!NIL_P(orig_stdout) && RFILE(orig_stdout)->fptr) wbuf_flush_raw(RFILE(orig_stdout)->fptr);
    if (!has_meta(cmd)) {
        VALUE words = rb_str_split(rb_str_new_cstr(cmd), " ");
        VALUE av2 = rb_ary_new();
        for (long i = 0; i < RARRAY_LEN(words); i++) if (RSTRING_LEN(RARRAY_AREF(words, i))) rb_ary_push(av2, RARRAY_AREF(words, i));
        if (RARRAY_LEN(av2) == 0) { rb13_errno = RB13_ENOENT; return -1; }
        char **v = cstr_vec(av2);
        execvp(v[0], v);
        ruby_xfree(v);
        return -1;
    }
    execve("/bin/sh", av, environ);
    return -1;
}
VALUE rb_f_exec(int argc, const VALUE *argv) {
    spawnspec sp;
    spawn_parse(argc, argv, &sp);
    if (!NIL_P(orig_stdout) && RFILE(orig_stdout)->fptr) wbuf_flush_raw(RFILE(orig_stdout)->fptr);
    if (!NIL_P(orig_stderr) && RFILE(orig_stderr)->fptr) wbuf_flush_raw(RFILE(orig_stderr)->fptr);
    for (int i = 0; i < sp.nopen; i++) {
        int fd = open(RSTRING_PTR(rb13_str_cstr(sp.open_path[i])), sp.open_flags[i], 0644);
        if (fd < 0) rb_sys_fail_str(sp.open_path[i]);
        if (fd != sp.open_fd[i]) { dup2(fd, sp.open_fd[i]); close(fd); }
    }
    for (int i = 0; i < sp.nredir; i++) {
        if (sp.redir_from[i] < 0) close(sp.redir_to[i]);
        else dup2(sp.redir_from[i], sp.redir_to[i]);
    }
    if (!NIL_P(sp.chdir) && chdir(RSTRING_PTR(rb13_str_cstr(sp.chdir))) < 0) rb_sys_fail_str(sp.chdir);
    char **av = cstr_vec(sp.argv);
    char **ev = NIL_P(sp.env) ? environ : cstr_vec(sp.env);
    const char *prog = RSTRING_PTR(rb13_str_cstr(sp.prog));
    if (strchr(prog, '/')) execve(prog, av, ev);
    else {
        if (ev != environ) environ = ev;
        execvp(prog, av);
    }
    int e = rb13_errno;
    ruby_xfree(av);
    rb_syserr_fail(e, prog);
}
static VALUE f_exec(int argc, const VALUE *argv, VALUE self) { (void)self; return rb_f_exec(argc, argv); }
static VALUE f_fork(VALUE self) {
    (void)self;
    if (!NIL_P(orig_stdout) && RFILE(orig_stdout)->fptr) wbuf_flush_raw(RFILE(orig_stdout)->fptr);
    if (!NIL_P(orig_stderr) && RFILE(orig_stderr)->fptr) wbuf_flush_raw(RFILE(orig_stderr)->fptr);
    int pid = fork();
    if (pid < 0) rb_sys_fail("fork(2)");
    if (pid == 0) {
        extern void rb_thread_atfork(void);
        rb_thread_atfork();
        if (rb_block_given_p()) {
            int st = 0;
            rb_protect(rb_yield, Qundef, &st);
            extern int ruby_cleanup(int ex);
            _exit(ruby_cleanup(st));
        }
        return Qnil;
    }
    return INT2FIX(pid);
}
static VALUE proc_wait(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 2);
    int pid = argc > 0 && !NIL_P(argv[0]) ? NUM2INT(argv[0]) : -1;
    int fl = argc > 1 && !NIL_P(argv[1]) ? NUM2INT(argv[1]) : 0;
    int st;
    int r = rb_waitpid(pid, &st, fl);
    if (r < 0) rb_sys_fail(NULL);
    if (r == 0) return Qnil;
    return INT2FIX(r);
}
static VALUE proc_wait2(int argc, const VALUE *argv, VALUE self) {
    VALUE pid = proc_wait(argc, argv, self);
    if (NIL_P(pid)) return Qnil;
    return rb_assoc_new(pid, last_status);
}
static VALUE proc_waitall(VALUE self) {
    (void)self;
    VALUE res = rb_ary_new();
    for (;;) {
        int st;
        int r = rb_waitpid(-1, &st, 0);
        if (r < 0) {
            if (rb13_errno == RB13_ECHILD) break;
            rb_sys_fail(NULL);
        }
        rb_ary_push(res, rb_assoc_new(INT2FIX(r), last_status));
    }
    return res;
}
static VALUE detach_body(void *arg) {
    int pid = (int)(intptr_t)arg;
    int st;
    rb_waitpid(pid, &st, 0);
    return last_status;
}
VALUE rb_detach_process(int pid) { return rb_thread_create(detach_body, (void *)(intptr_t)pid); }
static VALUE proc_detach(VALUE self, VALUE pid) { (void)self; return rb_detach_process(NUM2INT(pid)); }
static int signo_of(VALUE sig) {
    if (FIXNUM_P(sig)) return (int)FIX2LONG(sig);
    extern int rb13_signo(const char *name);
    const char *s = SYMBOL_P(sig) ? rb_id2name(rb_sym2id(sig)) : RSTRING_PTR(rb13_str_cstr(rb_String(sig)));
    int neg = 0;
    if (*s == '-') { neg = 1; s++; }
    if (!strncmp(s, "SIG", 3)) s += 3;
    int n = rb13_signo(s);
    if (n < 0) rb_raise(rb_eArgError, "unsupported signal `SIG%s'", s);
    return neg ? -n : n;
}
VALUE rb_f_kill(int argc, const VALUE *argv) {
    rb13_check_arity(argc, 2, -1);
    int sig = signo_of(argv[0]);
    for (int i = 1; i < argc; i++) {
        int pid = NUM2INT(argv[i]);
        int r = sig < 0 ? kill(-pid, -sig) : kill(pid, sig);
        if (r < 0) rb_sys_fail(NULL);
    }
    return INT2FIX(argc - 1);
}
static VALUE proc_kill(int argc, const VALUE *argv, VALUE self) { (void)self; return rb_f_kill(argc, argv); }
static VALUE proc_pid(VALUE self) { (void)self; return INT2FIX(getpid()); }
static VALUE proc_ppid(VALUE self) { (void)self; return INT2FIX(getppid()); }
static VALUE proc_uid(VALUE self) { (void)self; return LONG2NUM(getuid()); }
static VALUE proc_euid(VALUE self) { (void)self; return LONG2NUM(geteuid()); }
static VALUE proc_gid(VALUE self) { (void)self; return LONG2NUM(getgid()); }
static VALUE proc_egid(VALUE self) { (void)self; return LONG2NUM(getegid()); }
static VALUE proc_getpgrp(VALUE self) { (void)self; return INT2FIX(getpgrp()); }
static VALUE proc_setsid(VALUE self) {
    (void)self;
    int r = setsid();
    if (r < 0) rb_sys_fail(NULL);
    return INT2FIX(r);
}
static VALUE proc_last_status(VALUE self) { (void)self; return last_status; }
VALUE rb_proc_times(VALUE obj) {
    (void)obj;
    struct rb13_rusage self_u, child_u;
    memset(&self_u, 0, sizeof self_u);
    memset(&child_u, 0, sizeof child_u);
    getrusage(0, &self_u);
    getrusage(-1, &child_u);
#define TV2D(t) ((double)(t).tv_sec + (double)(t).tv_usec / 1e6)
    return rb_struct_new(cProcessTms, DBL2NUM(TV2D(self_u.ru_utime)), DBL2NUM(TV2D(self_u.ru_stime)),
                         DBL2NUM(TV2D(child_u.ru_utime)), DBL2NUM(TV2D(child_u.ru_stime)));
#undef TV2D
}
static VALUE proc_times_m(VALUE self) { return rb_proc_times(self); }
static VALUE proc_clock_gettime(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 2);
    int clk = NUM2INT(argv[0]);
    struct rb13_timespec ts;
    if (clock_gettime(clk, &ts) < 0) rb_sys_fail("clock_gettime");
    const char *unit = argc > 1 ? rb_id2name(rb_sym2id(argv[1])) : "float_second";
    if (!strcmp(unit, "float_second")) return DBL2NUM((double)ts.tv_sec + (double)ts.tv_nsec / 1e9);
    if (!strcmp(unit, "float_millisecond")) return DBL2NUM((double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6);
    if (!strcmp(unit, "float_microsecond")) return DBL2NUM((double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3);
    if (!strcmp(unit, "second")) return LONG2NUM(ts.tv_sec);
    if (!strcmp(unit, "millisecond")) return LONG2NUM(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
    if (!strcmp(unit, "microsecond")) return LONG2NUM(ts.tv_sec * 1000000 + ts.tv_nsec / 1000);
    if (!strcmp(unit, "nanosecond")) return rb_ll2inum((long long)ts.tv_sec * 1000000000LL + ts.tv_nsec);
    rb_raise(rb_eArgError, "unexpected unit: %s", unit);
}
static VALUE proc_clock_getres(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 2);
    extern int clock_getres(int, struct rb13_timespec *);
    struct rb13_timespec ts;
    if (clock_getres(NUM2INT(argv[0]), &ts) < 0) rb_sys_fail("clock_getres");
    return DBL2NUM((double)ts.tv_sec + (double)ts.tv_nsec / 1e9);
}

/* ------------------------------------------------------------------ Dir */
typedef struct { void *dir; VALUE path; } dirdata;
static void dir_mark(void *p) { rb_gc_mark(((dirdata *)p)->path); }
static void dir_free(void *p) {
    dirdata *d = p;
    if (d->dir) closedir(d->dir);
    ruby_xfree(d);
}
static size_t dir_size(const void *p) { (void)p; return sizeof(dirdata); }
static const rb_data_type_t dir_type = {"dir", {dir_mark, dir_free, dir_size, {0, 0}}, NULL, NULL, 0};
static VALUE dir_alloc(VALUE k) {
    dirdata *d = ruby_xcalloc(1, sizeof *d);
    d->path = Qnil;
    return rb_data_typed_object_wrap(k, d, &dir_type);
}
static dirdata *get_dir(VALUE self) {
    dirdata *d = rb_check_typeddata(self, &dir_type);
    if (!d->dir) rb_raise(rb_eIOError, "closed directory");
    return d;
}
static VALUE dir_initialize(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 1, 2);
    dirdata *d = rb_check_typeddata(self, &dir_type);
    VALUE path = rb_get_path(argv[0]);
    if (d->dir) closedir(d->dir);
    d->dir = opendir(RSTRING_PTR(rb13_str_cstr(path)));
    if (!d->dir) rb_sys_fail_str(path);
    d->path = rb_str_freeze(rb_str_dup(path));
    return self;
}
static VALUE dir_close(VALUE self) {
    dirdata *d = rb_check_typeddata(self, &dir_type);
    if (d->dir) { closedir(d->dir); d->dir = NULL; }
    return Qnil;
}
static VALUE dir_s_open(int argc, const VALUE *argv, VALUE k) {
    VALUE d = rb_class_new_instance(argc, argv, k);
    if (rb_block_given_p()) return rb_ensure(rb_yield, d, dir_close, d);
    return d;
}
static VALUE dir_read(VALUE self) {
    rb13_dirent_t *e = readdir(get_dir(self)->dir);
    if (!e) return Qnil;
    VALUE s = rb_str_new(e->d_name, e->d_namlen);
    rb_enc_associate(s, rb_filesystem_encoding());
    return s;
}
static VALUE dir_each(VALUE self) {
    RETURN_ENUMERATOR(self, 0, NULL);
    VALUE s;
    while (!NIL_P(s = dir_read(self))) rb_yield(s);
    return self;
}
static VALUE dir_entries_of(VALUE self, int children) {
    VALUE a = rb_ary_new();
    VALUE s;
    while (!NIL_P(s = dir_read(self))) {
        if (children && (!strcmp(RSTRING_PTR(s), ".") || !strcmp(RSTRING_PTR(s), ".."))) continue;
        rb_ary_push(a, s);
    }
    return a;
}
static VALUE dir_children_m(VALUE self) { return dir_entries_of(self, 1); }
static VALUE dir_each_child_m(VALUE self) {
    RETURN_ENUMERATOR(self, 0, NULL);
    VALUE a = dir_entries_of(self, 1);
    for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(RARRAY_AREF(a, i));
    return self;
}
static VALUE dir_path(VALUE self) { return ((dirdata *)rb_check_typeddata(self, &dir_type))->path; }
static VALUE dir_inspect(VALUE self) { return rb_sprintf("#<%s:%s>", rb_obj_classname(self), RSTRING_PTR(rb13_str_cstr(rb_String(dir_path(self))))); }
static VALUE dir_rewind(VALUE self) {
    dirdata *d = get_dir(self);
    closedir(d->dir);
    d->dir = opendir(RSTRING_PTR(d->path));
    if (!d->dir) rb_sys_fail_str(d->path);
    return self;
}
static VALUE dir_s_entries_gen(VALUE path, int children) {
    VALUE a[1] = {path};
    VALUE d = rb_class_new_instance(1, a, rb_cDir);
    VALUE r = dir_entries_of(d, children);
    dir_close(d);
    return r;
}
static VALUE dir_s_entries(int argc, const VALUE *argv, VALUE k) { (void)k; rb13_check_arity(argc, 1, 2); return dir_s_entries_gen(argv[0], 0); }
static VALUE dir_s_children(int argc, const VALUE *argv, VALUE k) { (void)k; rb13_check_arity(argc, 1, 2); return dir_s_entries_gen(argv[0], 1); }
static VALUE dir_s_foreach(int argc, const VALUE *argv, VALUE k) {
    RETURN_ENUMERATOR(k, argc, argv);
    rb13_check_arity(argc, 1, 2);
    VALUE a = dir_s_entries_gen(argv[0], 0);
    for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(RARRAY_AREF(a, i));
    return Qnil;
}
static VALUE dir_s_each_child(int argc, const VALUE *argv, VALUE k) {
    RETURN_ENUMERATOR(k, argc, argv);
    rb13_check_arity(argc, 1, 2);
    VALUE a = dir_s_entries_gen(argv[0], 1);
    for (long i = 0; i < RARRAY_LEN(a); i++) rb_yield(RARRAY_AREF(a, i));
    return Qnil;
}
static VALUE dir_s_pwd(VALUE k) { (void)k; return rb_dir_getwd(); }
static VALUE chdir_back(VALUE old) {
    if (chdir(RSTRING_PTR(old)) < 0) rb_sys_fail_str(old);
    return Qnil;
}
static VALUE chdir_yield(VALUE path) { return rb_yield(path); }
static VALUE dir_s_chdir(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 0, 1);
    VALUE path;
    if (argc == 0) {
        const char *h = getenv("HOME");
        if (!h) rb_raise(rb_eArgError, "HOME/LOGDIR not set");
        path = rb_str_new_cstr(h);
    } else path = rb_get_path(argv[0]);
    if (rb_block_given_p()) {
        VALUE old = rb13_str_cstr(rb_dir_getwd());
        if (chdir(RSTRING_PTR(rb13_str_cstr(path))) < 0) rb_sys_fail_str(path);
        return rb_ensure(chdir_yield, path, chdir_back, old);
    }
    if (chdir(RSTRING_PTR(rb13_str_cstr(path))) < 0) rb_sys_fail_str(path);
    return INT2FIX(0);
}
static VALUE dir_s_mkdir(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 1, 2);
    VALUE path = rb_get_path(argv[0]);
    int m = argc > 1 ? NUM2INT(argv[1]) : 0777;
    if (mkdir(RSTRING_PTR(rb13_str_cstr(path)), (unsigned short)m) < 0) rb_sys_fail_str(path);
    return INT2FIX(0);
}
static VALUE dir_s_rmdir(VALUE k, VALUE p) {
    (void)k;
    p = rb_get_path(p);
    if (rmdir(RSTRING_PTR(rb13_str_cstr(p))) < 0) rb_sys_fail_str(p);
    return INT2FIX(0);
}
static VALUE dir_s_exist(VALUE k, VALUE p) { return ft_dir(k, p); }
static VALUE dir_s_empty(VALUE k, VALUE p) {
    (void)k;
    p = rb_get_path(p);
    void *d = opendir(RSTRING_PTR(rb13_str_cstr(p)));
    if (!d) return Qfalse;
    rb13_dirent_t *e;
    int empty = 1;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        empty = 0;
        break;
    }
    closedir(d);
    return RB_BOOL(empty);
}
static VALUE dir_s_home(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    rb13_check_arity(argc, 0, 1);
    if (argc == 0 || NIL_P(argv[0])) return home_of("", 0);
    VALUE u = rb_String(argv[0]);
    return home_of(RSTRING_PTR(u), RSTRING_LEN(u));
}

/* ------------------------------------------------------------------ glob */
static VALUE brace_expand(const char *pat) {
    VALUE out = rb_ary_new();
    const char *lb = NULL;
    int depth = 0;
    for (const char *p = pat; *p; p++) {
        if (*p == '\\' && p[1]) { p++; continue; }
        if (*p == '{') { if (depth++ == 0) lb = p; }
        else if (*p == '}' && depth > 0 && --depth == 0) {
            const char *rb_ = p;
            VALUE pre = rb_str_new(pat, lb - pat);
            const char *s = lb + 1;
            int d = 0;
            for (const char *q = lb + 1; q <= rb_; q++) {
                if (*q == '\\' && q[1]) { q++; continue; }
                if (*q == '{') d++;
                else if (*q == '}' && d > 0) d--;
                else if ((*q == ',' && d == 0) || q == rb_) {
                    VALUE alt = rb_str_dup(pre);
                    rb_str_cat(alt, s, q - s);
                    rb_str_cat_cstr(alt, rb_ + 1);
                    VALUE sub = brace_expand(RSTRING_PTR(rb13_str_cstr(alt)));
                    rb_ary_cat(out, RARRAY_PTR(sub), RARRAY_LEN(sub));
                    s = q + 1;
                }
            }
            return out;
        }
    }
    rb_ary_push(out, rb_str_new_cstr(pat));
    return out;
}
static int has_magic(const char *s, long n) {
    for (long i = 0; i < n; i++) if (s[i] == '*' || s[i] == '?' || s[i] == '[' || s[i] == '\\') return 1;
    return 0;
}
typedef struct { int (*func)(const char *, VALUE, void *); VALUE arg; int flags; int stop; VALUE base; } globctx;
static void glob_emit(globctx *g, VALUE path) {
    if (g->stop) return;
    int r = g->func(RSTRING_PTR(rb13_str_cstr(path)), g->arg, NULL);
    if (r) g->stop = r;
}
static int path_exists(const char *p, int dir_only) {
    rb13_stat_t st;
    if (lstat(p, &st) < 0) return 0;
    if (dir_only) {
        if (stat(p, &st) < 0) return 0;
        return (st.st_mode & RB13_S_IFMT) == RB13_S_IFDIR;
    }
    return 1;
}
/* prefix: caminho já resolvido ("" = relativo); comps: componentes restantes */
static void glob_rec(globctx *g, VALUE prefix, VALUE comps, long idx) {
    if (g->stop) return;
    long n = RARRAY_LEN(comps);
    if (idx >= n) {
        const char *pp = RSTRING_LEN(prefix) ? RSTRING_PTR(rb13_str_cstr(prefix)) : ".";
        VALUE full = prefix;
        if (!NIL_P(g->base) && RSTRING_PTR(prefix)[0] != '/') {
            full = rb_str_dup(g->base);
            rb_str_cat(full, "/", 1);
            rb_str_append(full, prefix);
            pp = RSTRING_PTR(rb13_str_cstr(full));
        }
        if (path_exists(pp, 0)) glob_emit(g, prefix);
        return;
    }
    VALUE comp = RARRAY_AREF(comps, idx);
    const char *c = RSTRING_PTR(rb13_str_cstr(comp));
    int last = idx == n - 1;
    if (RSTRING_LEN(comp) == 0) {
        /* barra final: só diretórios */
        VALUE p = rb_str_dup(prefix);
        rb_str_cat(p, "/", 1);
        const char *chk = RSTRING_PTR(rb13_str_cstr(prefix));
        VALUE fullp = prefix;
        if (!NIL_P(g->base) && chk[0] != '/') { fullp = rb_str_dup(g->base); rb_str_cat(fullp, "/", 1); rb_str_append(fullp, prefix); chk = RSTRING_PTR(rb13_str_cstr(fullp)); }
        if (path_exists(chk, 1)) glob_emit(g, p);
        return;
    }
    if (!strcmp(c, "**")) {
        glob_rec(g, prefix, comps, idx + 1);
        const char *dp = RSTRING_LEN(prefix) ? RSTRING_PTR(prefix) : ".";
        VALUE fulld = Qnil;
        if (!NIL_P(g->base) && dp[0] != '/') {
            fulld = rb_str_dup(g->base);
            if (RSTRING_LEN(prefix)) { rb_str_cat(fulld, "/", 1); rb_str_append(fulld, prefix); }
            dp = RSTRING_PTR(rb13_str_cstr(fulld));
        }
        void *d = opendir(dp);
        if (!d) return;
        VALUE names = rb_ary_new();
        rb13_dirent_t *e;
        while ((e = readdir(d))) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            if (e->d_name[0] == '.' && !(g->flags & RB_FNM_DOTMATCH)) continue;
            rb_ary_push(names, rb_str_new(e->d_name, e->d_namlen));
        }
        closedir(d);
        rb_ary_sort_bang(names);
        for (long i = 0; i < RARRAY_LEN(names) && !g->stop; i++) {
            VALUE p = RSTRING_LEN(prefix) ? rb_str_dup(prefix) : rb_str_new(0, 0);
            if (RSTRING_LEN(p) && RSTRING_PTR(p)[RSTRING_LEN(p) - 1] != '/') rb_str_cat(p, "/", 1);
            rb_str_append(p, RARRAY_AREF(names, i));
            rb13_stat_t st;
            const char *chk = RSTRING_PTR(rb13_str_cstr(p));
            VALUE fullp = Qnil;
            if (!NIL_P(g->base) && chk[0] != '/') { fullp = rb_str_dup(g->base); rb_str_cat(fullp, "/", 1); rb_str_append(fullp, p); chk = RSTRING_PTR(rb13_str_cstr(fullp)); }
            if (lstat(chk, &st) == 0 && (st.st_mode & RB13_S_IFMT) == RB13_S_IFDIR) glob_rec(g, p, comps, idx);
        }
        return;
    }
    if (!has_magic(c, RSTRING_LEN(comp))) {
        VALUE p = RSTRING_LEN(prefix) ? rb_str_dup(prefix) : rb_str_new(0, 0);
        if (RSTRING_LEN(p) && RSTRING_PTR(p)[RSTRING_LEN(p) - 1] != '/') rb_str_cat(p, "/", 1);
        rb_str_append(p, comp);
        if (!last) {
            const char *chk = RSTRING_PTR(rb13_str_cstr(p));
            VALUE fullp = Qnil;
            if (!NIL_P(g->base) && chk[0] != '/') { fullp = rb_str_dup(g->base); rb_str_cat(fullp, "/", 1); rb_str_append(fullp, p); chk = RSTRING_PTR(rb13_str_cstr(fullp)); }
            if (!path_exists(chk, 1)) return;
        }
        glob_rec(g, p, comps, idx + 1);
        return;
    }
    const char *dp = RSTRING_LEN(prefix) ? RSTRING_PTR(rb13_str_cstr(prefix)) : ".";
    VALUE fulld = Qnil;
    if (!NIL_P(g->base) && dp[0] != '/') {
        fulld = rb_str_dup(g->base);
        if (RSTRING_LEN(prefix)) { rb_str_cat(fulld, "/", 1); rb_str_append(fulld, prefix); }
        dp = RSTRING_PTR(rb13_str_cstr(fulld));
    }
    void *d = opendir(dp);
    if (!d) return;
    VALUE names = rb_ary_new();
    rb13_dirent_t *e;
    int lf = 0;
    if (g->flags & RB_FNM_NOESCAPE) lf |= 1;
    if (!(g->flags & RB_FNM_DOTMATCH)) lf |= 4;
    if (g->flags & RB_FNM_CASEFOLD) lf |= 16;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) {
            if (c[0] != '.') continue;
        }
        if (fnmatch(c, e->d_name, lf) == 0) rb_ary_push(names, rb_str_new(e->d_name, e->d_namlen));
    }
    closedir(d);
    rb_ary_sort_bang(names);
    for (long i = 0; i < RARRAY_LEN(names) && !g->stop; i++) {
        VALUE p = RSTRING_LEN(prefix) ? rb_str_dup(prefix) : rb_str_new(0, 0);
        if (RSTRING_LEN(p) && RSTRING_PTR(p)[RSTRING_LEN(p) - 1] != '/') rb_str_cat(p, "/", 1);
        rb_str_append(p, RARRAY_AREF(names, i));
        if (!last) {
            const char *chk = RSTRING_PTR(rb13_str_cstr(p));
            VALUE fullp = Qnil;
            if (!NIL_P(g->base) && chk[0] != '/') { fullp = rb_str_dup(g->base); rb_str_cat(fullp, "/", 1); rb_str_append(fullp, p); chk = RSTRING_PTR(rb13_str_cstr(fullp)); }
            if (!path_exists(chk, 1)) continue;
        }
        glob_rec(g, p, comps, idx + 1);
    }
}
static int glob_one(const char *pat, int flags, int (*func)(const char *, VALUE, void *), VALUE arg, VALUE base) {
    globctx g = {func, arg, flags, 0, base};
    VALUE comps = rb_ary_new();
    const char *p = pat;
    VALUE prefix = rb_str_new(0, 0);
    if (*p == '/') { rb_str_cat(prefix, "/", 1); while (*p == '/') p++; }
    else if (*p == '~' && !(flags & RB_FNM_NOESCAPE)) {
        const char *sl = strchr(p, '/');
        long k = sl ? sl - p : (long)strlen(p);
        prefix = home_of(p + 1, k - 1);
        p += k;
        while (*p == '/') p++;
    }
    const char *s = p;
    for (;; p++) {
        if (*p == '/' || !*p) {
            if (p > s || !*p) rb_ary_push(comps, rb_str_new(s, p - s));
            if (!*p) break;
            while (p[1] == '/') p++;
            s = p + 1;
        }
    }
    if (RARRAY_LEN(comps) && RSTRING_LEN(RARRAY_AREF(comps, RARRAY_LEN(comps) - 1)) == 0 && RARRAY_LEN(comps) == 1) {
        glob_emit(&g, prefix);
        return g.stop;
    }
    glob_rec(&g, prefix, comps, 0);
    return g.stop;
}
int ruby_glob(const char *path, int flags, int (*func)(const char *, VALUE, void *), VALUE arg) {
    return glob_one(path, flags & ~RB_FNM_EXTGLOB, func, arg, Qnil);
}
int ruby_brace_glob(const char *path, int flags, int (*func)(const char *, VALUE, void *), VALUE arg) {
    VALUE alts = brace_expand(path);
    for (long i = 0; i < RARRAY_LEN(alts); i++) {
        int r = glob_one(RSTRING_PTR(RARRAY_AREF(alts, i)), flags, func, arg, Qnil);
        if (r) return r;
    }
    return 0;
}
typedef struct { void (*func)(const char *, VALUE, void *); VALUE arg; } rbglob;
static int rb_glob_i(const char *p, VALUE a, void *enc) {
    rbglob *g = (rbglob *)a;
    g->func(p, g->arg, enc);
    return 0;
}
void rb_glob(const char *path, void (*func)(const char *, VALUE, void *), VALUE arg) {
    rbglob g = {func, arg};
    ruby_brace_glob(path, 0, rb_glob_i, (VALUE)&g);
}
static int glob_push_i(const char *p, VALUE ary, void *enc) {
    (void)enc;
    VALUE s = rb_str_new_cstr(p);
    rb_enc_associate(s, rb_filesystem_encoding());
    rb_ary_push(ary, s);
    return 0;
}
static VALUE dir_s_glob(int argc, const VALUE *argv, VALUE k) {
    (void)k;
    VALUE opt = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opt = argv[argc - 1]; argc--; }
    rb13_check_arity(argc, 1, 2);
    int flags = argc > 1 && !NIL_P(argv[1]) ? NUM2INT(argv[1]) : 0;
    VALUE base = Qnil;
    if (HASH_P(opt)) {
        VALUE b = rb_hash_lookup2(opt, ID2SYM(rb_intern("base")), Qnil);
        if (!NIL_P(b)) base = rb_get_path(b);
        VALUE f = rb_hash_lookup2(opt, ID2SYM(rb_intern("flags")), Qnil);
        if (!NIL_P(f)) flags = NUM2INT(f);
    }
    VALUE pats = rb_check_array_type(argv[0]);
    if (NIL_P(pats)) {
        VALUE s = rb_get_path(argv[0]);
        pats = rb_ary_new();
        /* "a\0b" separa padrões na API antiga */
        rb_ary_push(pats, s);
    }
    VALUE res = rb_ary_new();
    for (long i = 0; i < RARRAY_LEN(pats); i++) {
        VALUE pat = rb_get_path(RARRAY_AREF(pats, i));
        VALUE alts = brace_expand(RSTRING_PTR(rb13_str_cstr(pat)));
        for (long j = 0; j < RARRAY_LEN(alts); j++)
            glob_one(RSTRING_PTR(RARRAY_AREF(alts, j)), flags, glob_push_i, res, base);
    }
    if (rb_block_given_p()) {
        for (long i = 0; i < RARRAY_LEN(res); i++) rb_yield(RARRAY_AREF(res, i));
        return Qnil;
    }
    return res;
}
static VALUE dir_s_aref(int argc, const VALUE *argv, VALUE k) {
    VALUE opt = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) { opt = argv[argc - 1]; argc--; }
    VALUE ary = rb_ary_new_from_values(argc, argv);
    VALUE a[2] = {ary, opt};
    return dir_s_glob(NIL_P(opt) ? 1 : 2, a, k);
}

/* ------------------------------------------------------------------ busca em $LOAD_PATH */
static int file_readable(VALUE p) {
    rb13_stat_t st;
    const char *s = RSTRING_PTR(rb13_str_cstr(p));
    return stat(s, &st) == 0 && (st.st_mode & RB13_S_IFMT) != RB13_S_IFDIR && access(s, 4) == 0;
}
VALUE rb_find_file_safe(VALUE path, int safe) {
    (void)safe;
    path = rb_get_path(path);
    const char *p = RSTRING_PTR(rb13_str_cstr(path));
    if (p[0] == '~' || p[0] == '/' || !strncmp(p, "./", 2) || !strncmp(p, "../", 3)) {
        VALUE f = rb_file_expand_path(path, Qnil);
        return file_readable(f) ? f : 0;
    }
    for (long i = 0; rb13_load_path && i < RARRAY_LEN(rb13_load_path); i++) {
        VALUE dir = rb_file_expand_path(rb_get_path(RARRAY_AREF(rb13_load_path, i)), Qnil);
        VALUE f = rb_file_expand_path(path, dir);
        if (file_readable(f)) return f;
    }
    return 0;
}
VALUE rb_find_file(VALUE path) { return rb_find_file_safe(path, 0); }
int rb_find_file_ext_safe(VALUE *filep, const char *const *ext, int safe) {
    (void)safe;
    VALUE fname = rb_get_path(*filep);
    const char *f = RSTRING_PTR(rb13_str_cstr(fname));
    int absolute = f[0] == '~' || f[0] == '/' || !strncmp(f, "./", 2) || !strncmp(f, "../", 3);
    for (int j = 0; ext[j]; j++) {
        VALUE cand = rb_str_dup(fname);
        rb_str_cat_cstr(cand, ext[j]);
        if (absolute) {
            VALUE full = rb_file_expand_path(cand, Qnil);
            if (file_readable(full)) { *filep = full; return j + 1; }
            continue;
        }
        for (long i = 0; rb13_load_path && i < RARRAY_LEN(rb13_load_path); i++) {
            VALUE dir = rb_file_expand_path(rb_get_path(RARRAY_AREF(rb13_load_path, i)), Qnil);
            VALUE full = rb_file_expand_path(cand, dir);
            if (file_readable(full)) { *filep = full; return j + 1; }
        }
    }
    return 0;
}
int rb_find_file_ext(VALUE *filep, const char *const *ext) { return rb_find_file_ext_safe(filep, ext, 0); }

/* ------------------------------------------------------------------ ARGF */
extern VALUE rb13_argv_ary(void);
static VALUE argf_next(void) {
    VALUE av = rb13_argv_ary();
    if (!NIL_P(argf_cur) && argf_cur) {
        rb_io_t *f = RFILE(argf_cur)->fptr;
        if (f && f->fd >= 0 && (f->rbuf.len > 0 || io_fill(f) > 0)) return argf_cur;
        if (argf_cur != rb_stdin && argf_cur != orig_stdin) rb_io_close(argf_cur);
        argf_cur = Qnil;
        if (!argf_started) return Qnil;
    }
    if (RARRAY_LEN(av) > 0) {
        argf_started = 1;
        VALUE name = rb_ary_shift(av);
        argf_filename = name;
        if (RSTRING_LEN(name) == 1 && RSTRING_PTR(name)[0] == '-') argf_cur = rb_stdin;
        else argf_cur = rb_file_open_str(name, "r");
        return argf_cur;
    }
    if (!argf_started) {
        argf_started = 1;
        argf_filename = rb_str_new_cstr("-");
        argf_cur = rb_stdin;
        return argf_cur;
    }
    return Qnil;
}
static VALUE argf_gets_m(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    for (;;) {
        VALUE io = argf_next();
        if (NIL_P(io)) { rb_lastline_set(Qnil); return Qnil; }
        VALUE l = rb_funcallv(io, rb13_id_gets, argc, argv);
        if (!NIL_P(l)) { rb_lastline_set(l); return l; }
        if (io == rb_stdin && RARRAY_LEN(rb13_argv_ary()) == 0) { rb_lastline_set(Qnil); return Qnil; }
        if (io != rb_stdin) rb_io_close(io);
        argf_cur = Qnil;
    }
}
VALUE rb_gets(void) { return argf_gets_m(0, NULL, argf); }
static VALUE argf_readline_m(int argc, const VALUE *argv, VALUE self) {
    VALUE l = argf_gets_m(argc, argv, self);
    if (NIL_P(l)) rb_eof_error();
    return l;
}
static VALUE argf_readlines_m(int argc, const VALUE *argv, VALUE self) {
    VALUE a = rb_ary_new(), l;
    while (!NIL_P(l = argf_gets_m(argc, argv, self))) rb_ary_push(a, l);
    return a;
}
static VALUE argf_each_line_m(int argc, const VALUE *argv, VALUE self) {
    RETURN_ENUMERATOR(self, argc, argv);
    VALUE l;
    while (!NIL_P(l = argf_gets_m(argc, argv, self))) rb_yield(l);
    return self;
}
static VALUE argf_read_m(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    VALUE out = rb_str_new(0, 0);
    for (;;) {
        VALUE io = argf_next();
        if (NIL_P(io)) break;
        VALUE s = rb_funcallv(io, rb_intern("read"), argc, argv);
        if (!NIL_P(s)) rb_str_append(out, s);
        if (io != rb_stdin) rb_io_close(io);
        argf_cur = Qnil;
        if (io == rb_stdin || RARRAY_LEN(rb13_argv_ary()) == 0) break;
    }
    return out;
}
static VALUE argf_eof_m(VALUE self) {
    (void)self;
    if (NIL_P(argf_cur) || !argf_cur) { if (NIL_P(argf_next())) return Qtrue; }
    return rb_io_eof(argf_cur);
}
static VALUE argf_filename_m(VALUE self) { (void)self; if (!argf_started) argf_next(); return argf_filename; }
static VALUE argf_file_m(VALUE self) { (void)self; if (!argf_started) argf_next(); return argf_cur; }
static VALUE argf_argv_m(VALUE self) { (void)self; return rb13_argv_ary(); }
static VALUE argf_to_s_m(VALUE self) { (void)self; return rb_str_new_cstr("ARGF"); }
static VALUE argf_lineno_m(VALUE self) {
    (void)self;
    if (NIL_P(argf_cur) || !argf_cur) return INT2FIX(0);
    return INT2FIX(RFILE(argf_cur)->fptr ? RFILE(argf_cur)->fptr->lineno : 0);
}
static VALUE argf_skip_m(VALUE self) {
    if (!NIL_P(argf_cur) && argf_cur && argf_cur != rb_stdin) { rb_io_close(argf_cur); argf_cur = Qnil; }
    return self;
}

/* ------------------------------------------------------------------ Kernel */
static VALUE f_puts(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    if (rb_stdout == orig_stdout) return rb_io_puts(argc, argv, rb_stdout);
    return rb_funcallv(rb_stdout, rb13_id_puts, argc, argv);
}
static VALUE f_print(int argc, const VALUE *argv, VALUE self) { (void)self; return rb_io_print(argc, argv, rb_stdout); }
static VALUE f_printf(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    if (argc == 0) return Qnil;
    VALUE out = rb_stdout;
    if (!STRING_P(argv[0])) { out = argv[0]; argc--; argv++; }
    rb_io_write(out, rb_f_sprintf(argc, argv));
    return Qnil;
}
static VALUE f_putc(VALUE self, VALUE ch) {
    (void)self;
    if (rb_stdout == orig_stdout) return io_putc(rb_stdout, ch);
    return rb_funcall(rb_stdout, rb_intern("putc"), 1, ch);
}
void rb_p(VALUE obj) {
    VALUE s = rb_inspect(obj);
    rb_str_cat(s, "\n", 1);
    if (rb_stdout == orig_stdout && RFILE(rb_stdout)->fptr && RFILE(rb_stdout)->fptr->fd >= 0) {
        io_write_str(rb_stdout, s);
        if (RFILE(rb_stdout)->fptr->mode & FMODE_TTY) wbuf_flush_raw(RFILE(rb_stdout)->fptr);
    } else rb_io_write(rb_stdout, s);
}
static VALUE f_p(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    for (int i = 0; i < argc; i++) rb_p(argv[i]);
    if (argc == 0) return Qnil;
    if (argc == 1) return argv[0];
    return rb_ary_new_from_values(argc, argv);
}
static VALUE f_gets(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    if (rb_stdin != orig_stdin && !rb13_argv_ary()) return rb_funcallv(rb_stdin, rb13_id_gets, argc, argv);
    return argf_gets_m(argc, argv, argf);
}
static VALUE f_readline(int argc, const VALUE *argv, VALUE self) { return argf_readline_m(argc, argv, self); }
static VALUE f_readlines(int argc, const VALUE *argv, VALUE self) { return argf_readlines_m(argc, argv, self); }
static VALUE f_open(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 4);
    VALUE f = argv[0];
    if (!STRING_P(f) && rb_respond_to(f, id_to_open)) {
        VALUE r = rb_funcallv(f, id_to_open, argc - 1, argv + 1);
        if (rb_block_given_p()) return rb_yield(r);
        return r;
    }
    VALUE p = STRING_P(f) ? f : rb_check_funcall(f, id_to_path, 0, NULL);
    if (p != Qundef && STRING_P(p) && RSTRING_LEN(p) > 0 && RSTRING_PTR(p)[0] == '|') {
        VALUE args[2] = {rb_str_substr(p, 1, RSTRING_LEN(p) - 1), argc > 1 ? argv[1] : rb_str_new_cstr("r")};
        VALUE io = io_s_popen(2, args, rb_cIO);
        if (rb_block_given_p()) return rb_ensure(rb_yield, io, rb_io_close, io);
        return io;
    }
    return io_s_open(argc, argv, rb_cFile);
}
static VALUE f_warn(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    if (NIL_P(*rb_ruby_verbose_ptr())) return Qnil;
    VALUE uplevel = Qnil;
    if (argc > 0 && HASH_P(argv[argc - 1])) {
        uplevel = rb_hash_lookup2(argv[argc - 1], ID2SYM(rb_intern("uplevel")), Qnil);
        argc--;
    }
    if (argc == 0) return Qnil;
    VALUE out = rb_str_new(0, 0);
    if (!NIL_P(uplevel)) {
        long lv = NUM2LONG(uplevel);
        if (lv < 0) rb_raise(rb_eArgError, "negative level (%ld)", lv);
        VALUE bt = rb13_backtrace_ary((int)lv + 1);
        if (RARRAY_LEN(bt) > 0) {
            VALUE loc = RARRAY_AREF(bt, 0);
            const char *s = RSTRING_PTR(rb13_str_cstr(loc));
            const char *in = strstr(s, ":in ");
            if (in) rb_str_cat(out, s, in - s);
            else rb_str_append(out, loc);
            rb_str_cat_cstr(out, ": warning: ");
        } else rb_str_cat_cstr(out, "warning: ");
    }
    VALUE sio = rb_str_new(0, 0);
    for (int i = 0; i < argc; i++) {
        VALUE line = argv[i];
        VALUE a = rb_check_array_type(line);
        if (!NIL_P(a)) {
            for (long j = 0; j < RARRAY_LEN(a); j++) {
                VALUE x = rb_obj_as_string(RARRAY_AREF(a, j));
                rb_str_append(sio, x);
                if (!RSTRING_LEN(x) || RSTRING_PTR(x)[RSTRING_LEN(x) - 1] != '\n') rb_str_cat(sio, "\n", 1);
            }
            continue;
        }
        line = rb_obj_as_string(line);
        rb_str_append(sio, line);
        if (!RSTRING_LEN(line) || RSTRING_PTR(line)[RSTRING_LEN(line) - 1] != '\n') rb_str_cat(sio, "\n", 1);
    }
    rb_str_append(out, sio);
    rb_io_write(rb_stderr, out);
    return Qnil;
}
void rb_write_error2(const char *mesg, long len) {
    if (rb_stderr == orig_stderr || NIL_P(rb_stderr) || !rb_stderr) rb13_io_write_fd(2, mesg, len);
    else rb_io_write(rb_stderr, rb_str_new(mesg, len));
}
void rb_write_error(const char *mesg) { rb_write_error2(mesg, (long)strlen(mesg)); }
VALUE rb_f_exit(int argc, const VALUE *argv) {
    rb13_check_arity(argc, 0, 1);
    int st = 0;
    if (argc == 1) {
        if (argv[0] == Qtrue) st = 0;
        else if (argv[0] == Qfalse) st = 1;
        else st = NUM2INT(argv[0]);
    }
    rb_exit(st);
}
VALUE rb_f_abort(int argc, const VALUE *argv) {
    rb13_check_arity(argc, 0, 1);
    if (argc == 0) {
        VALUE e = rb13_th->errinfo;
        if (!NIL_P(e) && e) rb13_error_print(e);
        rb_exit(1);
    }
    VALUE msg = rb_String(argv[0]);
    VALUE m = rb_str_dup(msg);
    rb_str_cat(m, "\n", 1);
    rb_write_error2(RSTRING_PTR(m), RSTRING_LEN(m));
    VALUE a[2] = {INT2FIX(1), msg};
    rb_exc_raise(rb_class_new_instance(2, a, rb_eSystemExit));
}
static VALUE f_exit(int argc, const VALUE *argv, VALUE self) { (void)self; return rb_f_exit(argc, argv); }
static VALUE f_abort(int argc, const VALUE *argv, VALUE self) { (void)self; return rb_f_abort(argc, argv); }
static VALUE f_exit_bang(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 1);
    int st = argc == 0 || argv[0] == Qfalse ? (argc ? 1 : 1) : argv[0] == Qtrue ? 0 : NUM2INT(argv[0]);
    if (argc == 0) st = 1;
    _exit(st);
}
static VALUE f_select(int argc, const VALUE *argv, VALUE self) { return io_s_select(argc, argv, self); }
static VALUE f_syscall(int argc, const VALUE *argv, VALUE self) {
    (void)argc; (void)argv; (void)self;
    rb_raise(rb_eNotImpError, "syscall() function is unimplemented on this machine");
}

/* ------------------------------------------------------------------ variáveis globais de IO */
static void stdout_setter(VALUE v, ID id, VALUE *var) {
    if (!rb_respond_to(v, id_write)) rb_raise(rb_eTypeError, "%s must have write method, %s given", rb_id2name(id), rb_obj_classname(v));
    *var = v;
}
static VALUE stdin_getter(ID id, VALUE *var) { (void)id; return *var; }
static void stdin_setter(VALUE v, ID id, VALUE *var) { (void)id; *var = v; }

/* ------------------------------------------------------------------ tempo (para File.mtime e utime) */
static VALUE ts_to_time(struct rb13_timespec ts) {
    extern VALUE rb_time_nano_new(long sec, long nsec);
    return rb_time_nano_new(ts.tv_sec, ts.tv_nsec);
}
static struct rb13_timeval time_arg_tv(VALUE t) {
    struct rb13_timeval tv;
    extern struct rb13_timeval rb_time_timeval(VALUE t);
    tv = rb_time_timeval(t);
    return tv;
}

/* ------------------------------------------------------------------ inicialização */
static void def_ft(VALUE m, const char *name, VALUE (*f)(), int n) {
    rb_define_module_function(m, name, f, n);
    rb_define_singleton_method(rb_cFile, name, f, n);
}
static void file_const(const char *n, long v) { rb_define_const(mFileConstants, n, LONG2NUM(v)); }
void rb13_init_io(void) {
    id_write = rb_intern("write");
    id_to_path = rb_intern("to_path");
    id_to_io = rb_intern("to_io");
    id_readpartial = rb_intern("readpartial");
    id_to_open = rb_intern("to_open");
    id_exception = rb_intern("exception");
    rb_gc_register_address(&last_status);
    rb_gc_register_address(&argf_cur);
    rb_gc_register_address(&argf_filename);
    argf_cur = Qnil;
    argf_filename = Qnil;

    rb_cIO = rb_define_class("IO", rb_cObject);
    rb_include_module(rb_cIO, rb_mEnumerable);
    rb_mWaitReadable = rb_define_module_under(rb_cIO, "WaitReadable");
    rb_mWaitWritable = rb_define_module_under(rb_cIO, "WaitWritable");
    VALUE eagain = rb_const_get(rb_mErrno, rb_intern("EAGAIN"));
    eEAGAINWaitReadable = rb_define_class_under(rb_cIO, "EAGAINWaitReadable", eagain);
    rb_include_module(eEAGAINWaitReadable, rb_mWaitReadable);
    eEAGAINWaitWritable = rb_define_class_under(rb_cIO, "EAGAINWaitWritable", eagain);
    rb_include_module(eEAGAINWaitWritable, rb_mWaitWritable);
    rb_define_const(rb_cIO, "EWOULDBLOCKWaitReadable", eEAGAINWaitReadable);
    rb_define_const(rb_cIO, "EWOULDBLOCKWaitWritable", eEAGAINWaitWritable);
    VALUE einprog = rb_const_defined(rb_mErrno, rb_intern("EINPROGRESS")) ? rb_const_get(rb_mErrno, rb_intern("EINPROGRESS")) : rb_eSystemCallError;
    eEINPROGRESSWaitWritable = rb_define_class_under(rb_cIO, "EINPROGRESSWaitWritable", einprog);
    rb_include_module(eEINPROGRESSWaitWritable, rb_mWaitWritable);
    rb_define_alloc_func(rb_cIO, io_alloc);
    rb_define_method(rb_cIO, "initialize", (VALUE(*)())io_initialize, -1);
    rb_define_singleton_method(rb_cIO, "open", (VALUE(*)())io_s_open, -1);
    rb_define_singleton_method(rb_cIO, "for_fd", (VALUE(*)())io_s_for_fd, -1);
    rb_define_singleton_method(rb_cIO, "sysopen", (VALUE(*)())io_s_sysopen, -1);
    rb_define_singleton_method(rb_cIO, "pipe", (VALUE(*)())io_s_pipe, -1);
    rb_define_singleton_method(rb_cIO, "popen", (VALUE(*)())io_s_popen, -1);
    rb_define_singleton_method(rb_cIO, "read", (VALUE(*)())io_s_read, -1);
    rb_define_singleton_method(rb_cIO, "binread", (VALUE(*)())io_s_binread, -1);
    rb_define_singleton_method(rb_cIO, "write", (VALUE(*)())io_s_write, -1);
    rb_define_singleton_method(rb_cIO, "binwrite", (VALUE(*)())io_s_binwrite, -1);
    rb_define_singleton_method(rb_cIO, "readlines", (VALUE(*)())io_s_readlines, -1);
    rb_define_singleton_method(rb_cIO, "foreach", (VALUE(*)())io_s_foreach, -1);
    rb_define_singleton_method(rb_cIO, "copy_stream", (VALUE(*)())io_s_copy_stream, -1);
    rb_define_singleton_method(rb_cIO, "select", (VALUE(*)())io_s_select, -1);
    rb_define_singleton_method(rb_cIO, "try_convert", (VALUE(*)())io_s_try_convert, 1);
    rb_define_method(rb_cIO, "write", (VALUE(*)())io_write_m, -1);
    rb_define_method(rb_cIO, "syswrite", (VALUE(*)())io_syswrite, 1);
    rb_define_method(rb_cIO, "write_nonblock", (VALUE(*)())io_write_nonblock, -1);
    rb_define_method(rb_cIO, "<<", (VALUE(*)())io_addstr_m, 1);
    rb_define_method(rb_cIO, "print", (VALUE(*)())io_print_m, -1);
    rb_define_method(rb_cIO, "puts", (VALUE(*)())io_puts_m, -1);
    rb_define_method(rb_cIO, "printf", (VALUE(*)())io_printf_m, -1);
    rb_define_method(rb_cIO, "putc", (VALUE(*)())io_putc, 1);
    rb_define_method(rb_cIO, "flush", (VALUE(*)())rb_io_flush, 0);
    rb_define_method(rb_cIO, "read", (VALUE(*)())io_read, -1);
    rb_define_method(rb_cIO, "readpartial", (VALUE(*)())io_readpartial, -1);
    rb_define_method(rb_cIO, "read_nonblock", (VALUE(*)())io_read_nonblock, -1);
    rb_define_method(rb_cIO, "sysread", (VALUE(*)())io_sysread, -1);
    rb_define_method(rb_cIO, "gets", (VALUE(*)())io_gets_m, -1);
    rb_define_method(rb_cIO, "readline", (VALUE(*)())io_readline, -1);
    rb_define_method(rb_cIO, "readlines", (VALUE(*)())io_readlines, -1);
    rb_define_method(rb_cIO, "each_line", (VALUE(*)())io_each_line, -1);
    rb_define_method(rb_cIO, "each", (VALUE(*)())io_each_line, -1);
    rb_define_method(rb_cIO, "each_byte", (VALUE(*)())io_each_byte, 0);
    rb_define_method(rb_cIO, "each_char", (VALUE(*)())io_each_char, 0);
    rb_define_method(rb_cIO, "getbyte", (VALUE(*)())rb_io_getbyte, 0);
    rb_define_method(rb_cIO, "readbyte", (VALUE(*)())io_readbyte, 0);
    rb_define_method(rb_cIO, "getc", (VALUE(*)())io_getc, 0);
    rb_define_method(rb_cIO, "readchar", (VALUE(*)())io_readchar, 0);
    rb_define_method(rb_cIO, "ungetbyte", (VALUE(*)())rb_io_ungetbyte, 1);
    rb_define_method(rb_cIO, "ungetc", (VALUE(*)())rb_io_ungetc, 1);
    rb_define_method(rb_cIO, "eof", (VALUE(*)())rb_io_eof, 0);
    rb_define_method(rb_cIO, "eof?", (VALUE(*)())rb_io_eof, 0);
    rb_define_method(rb_cIO, "close", (VALUE(*)())io_close_m, 0);
    rb_define_method(rb_cIO, "closed?", (VALUE(*)())io_closed_p, 0);
    rb_define_method(rb_cIO, "close_read", (VALUE(*)())io_close_read, 0);
    rb_define_method(rb_cIO, "close_write", (VALUE(*)())io_close_write, 0);
    rb_define_method(rb_cIO, "fileno", (VALUE(*)())io_fileno, 0);
    rb_define_method(rb_cIO, "to_i", (VALUE(*)())io_fileno, 0);
    rb_define_method(rb_cIO, "isatty", (VALUE(*)())io_isatty, 0);
    rb_define_method(rb_cIO, "tty?", (VALUE(*)())io_isatty, 0);
    rb_define_method(rb_cIO, "sync", (VALUE(*)())io_sync, 0);
    rb_define_method(rb_cIO, "sync=", (VALUE(*)())io_set_sync, 1);
    rb_define_method(rb_cIO, "fsync", (VALUE(*)())io_fsync, 0);
    rb_define_method(rb_cIO, "fdatasync", (VALUE(*)())io_fsync, 0);
    rb_define_method(rb_cIO, "pos", (VALUE(*)())io_tell, 0);
    rb_define_method(rb_cIO, "tell", (VALUE(*)())io_tell, 0);
    rb_define_method(rb_cIO, "pos=", (VALUE(*)())io_set_pos, 1);
    rb_define_method(rb_cIO, "seek", (VALUE(*)())io_seek, -1);
    rb_define_method(rb_cIO, "rewind", (VALUE(*)())io_rewind, 0);
    rb_define_method(rb_cIO, "lineno", (VALUE(*)())io_lineno, 0);
    rb_define_method(rb_cIO, "lineno=", (VALUE(*)())io_set_lineno, 1);
    rb_define_method(rb_cIO, "binmode", (VALUE(*)())rb_io_ascii8bit_binmode, 0);
    rb_define_method(rb_cIO, "binmode?", (VALUE(*)())io_binmode_p, 0);
    rb_define_method(rb_cIO, "external_encoding", (VALUE(*)())io_ext_enc, 0);
    rb_define_method(rb_cIO, "internal_encoding", (VALUE(*)())io_int_enc, 0);
    rb_define_method(rb_cIO, "set_encoding", (VALUE(*)())io_set_encoding, -1);
    rb_define_method(rb_cIO, "to_io", (VALUE(*)())io_to_io, 0);
    rb_define_method(rb_cIO, "pid", (VALUE(*)())io_pid, 0);
    rb_define_method(rb_cIO, "autoclose?", (VALUE(*)())io_autoclose_p, 0);
    rb_define_method(rb_cIO, "autoclose=", (VALUE(*)())io_set_autoclose, 1);
    rb_define_method(rb_cIO, "inspect", (VALUE(*)())io_inspect, 0);
    rb_define_method(rb_cIO, "fcntl", (VALUE(*)())io_fcntl, -1);
    rb_define_method(rb_cIO, "ioctl", (VALUE(*)())io_ioctl, -1);
    rb_define_method(rb_cIO, "stat", (VALUE(*)())io_stat, 0);
    rb_define_method(rb_cIO, "reopen", (VALUE(*)())io_reopen, -1);
    rb_define_const(rb_cIO, "SEEK_SET", INT2FIX(0));
    rb_define_const(rb_cIO, "SEEK_CUR", INT2FIX(1));
    rb_define_const(rb_cIO, "SEEK_END", INT2FIX(2));

    rb_cFile = rb_define_class("File", rb_cIO);
    rb_mFileTest = rb_define_module("FileTest");
    mFileConstants = rb_define_module_under(rb_cFile, "Constants");
    rb_include_module(rb_cIO, mFileConstants);
    file_const("RDONLY", RB13_O_RDONLY); file_const("WRONLY", RB13_O_WRONLY); file_const("RDWR", RB13_O_RDWR);
    file_const("APPEND", RB13_O_APPEND); file_const("CREAT", RB13_O_CREAT); file_const("EXCL", RB13_O_EXCL);
    file_const("NONBLOCK", RB13_O_NONBLOCK); file_const("TRUNC", RB13_O_TRUNC); file_const("NOCTTY", RB13_O_NOCTTY);
    file_const("SYNC", RB13_O_SYNC); file_const("NOFOLLOW", RB13_O_NOFOLLOW); file_const("DIRECTORY", RB13_O_DIRECTORY);
    file_const("SHARE_DELETE", 0); file_const("BINARY", 0);
    file_const("LOCK_SH", 1); file_const("LOCK_EX", 2); file_const("LOCK_NB", 4); file_const("LOCK_UN", 8);
    file_const("FNM_NOESCAPE", RB_FNM_NOESCAPE); file_const("FNM_PATHNAME", RB_FNM_PATHNAME);
    file_const("FNM_DOTMATCH", RB_FNM_DOTMATCH); file_const("FNM_CASEFOLD", RB_FNM_CASEFOLD);
    file_const("FNM_EXTGLOB", RB_FNM_EXTGLOB); file_const("FNM_SYSCASE", 0); file_const("FNM_SHORTNAME", 0);
    rb_define_const(mFileConstants, "NULL", rb_str_freeze(rb_str_new_cstr("/dev/null")));
    rb_define_const(rb_cFile, "SEPARATOR", rb_str_freeze(rb_str_new_cstr("/")));
    rb_define_const(rb_cFile, "Separator", rb_const_get(rb_cFile, rb_intern("SEPARATOR")));
    rb_define_const(rb_cFile, "ALT_SEPARATOR", Qnil);
    rb_define_const(rb_cFile, "PATH_SEPARATOR", rb_str_freeze(rb_str_new_cstr(":")));
    rb_define_method(rb_cFile, "initialize", (VALUE(*)())file_initialize, -1);
    rb_define_method(rb_cFile, "path", (VALUE(*)())file_path, 0);
    rb_define_method(rb_cFile, "to_path", (VALUE(*)())file_path, 0);
    rb_define_method(rb_cFile, "size", (VALUE(*)())file_size, 0);
    rb_define_method(rb_cFile, "truncate", (VALUE(*)())file_truncate, 1);
    rb_define_method(rb_cFile, "flock", (VALUE(*)())file_flock, 1);
    rb_define_method(rb_cFile, "chmod", (VALUE(*)())file_chmod, 1);
    rb_define_method(rb_cFile, "mtime", (VALUE(*)())file_mtime, 0);
    rb_define_method(rb_cFile, "atime", (VALUE(*)())file_atime, 0);
    rb_define_method(rb_cFile, "ctime", (VALUE(*)())file_ctime, 0);
    rb_define_method(rb_cFile, "lstat", (VALUE(*)())file_lstat, 0);
    rb_define_singleton_method(rb_cFile, "expand_path", (VALUE(*)())file_s_expand_path, -1);
    rb_define_singleton_method(rb_cFile, "absolute_path", (VALUE(*)())file_s_absolute_path, -1);
    rb_define_singleton_method(rb_cFile, "absolute_path?", (VALUE(*)())file_s_absolute_path_p, 1);
    rb_define_singleton_method(rb_cFile, "realpath", (VALUE(*)())file_s_realpath, -1);
    rb_define_singleton_method(rb_cFile, "realdirpath", (VALUE(*)())file_s_realdirpath, -1);
    rb_define_singleton_method(rb_cFile, "dirname", (VALUE(*)())file_s_dirname, -1);
    rb_define_singleton_method(rb_cFile, "basename", (VALUE(*)())file_s_basename, -1);
    rb_define_singleton_method(rb_cFile, "extname", (VALUE(*)())file_s_extname, 1);
    rb_define_singleton_method(rb_cFile, "join", (VALUE(*)())file_s_join, -1);
    rb_define_singleton_method(rb_cFile, "split", (VALUE(*)())file_s_split, 1);
    rb_define_singleton_method(rb_cFile, "stat", (VALUE(*)())file_s_stat, 1);
    rb_define_singleton_method(rb_cFile, "lstat", (VALUE(*)())file_s_lstat, 1);
    rb_define_singleton_method(rb_cFile, "ftype", (VALUE(*)())file_s_ftype, 1);
    rb_define_singleton_method(rb_cFile, "mtime", (VALUE(*)())file_s_mtime, 1);
    rb_define_singleton_method(rb_cFile, "atime", (VALUE(*)())file_s_atime, 1);
    rb_define_singleton_method(rb_cFile, "ctime", (VALUE(*)())file_s_ctime, 1);
    rb_define_singleton_method(rb_cFile, "birthtime", (VALUE(*)())file_s_birthtime, 1);
    rb_define_singleton_method(rb_cFile, "delete", (VALUE(*)())file_s_unlink, -1);
    rb_define_singleton_method(rb_cFile, "unlink", (VALUE(*)())file_s_unlink, -1);
    rb_define_singleton_method(rb_cFile, "rename", (VALUE(*)())file_s_rename, 2);
    rb_define_singleton_method(rb_cFile, "symlink", (VALUE(*)())file_s_symlink, 2);
    rb_define_singleton_method(rb_cFile, "link", (VALUE(*)())file_s_link, 2);
    rb_define_singleton_method(rb_cFile, "readlink", (VALUE(*)())file_s_readlink, 1);
    rb_define_singleton_method(rb_cFile, "chmod", (VALUE(*)())file_s_chmod, -1);
    rb_define_singleton_method(rb_cFile, "lchmod", (VALUE(*)())file_s_chmod, -1);
    rb_define_singleton_method(rb_cFile, "chown", (VALUE(*)())file_s_chown, -1);
    rb_define_singleton_method(rb_cFile, "utime", (VALUE(*)())file_s_utime, -1);
    rb_define_singleton_method(rb_cFile, "truncate", (VALUE(*)())file_s_truncate, 2);
    rb_define_singleton_method(rb_cFile, "mkfifo", (VALUE(*)())file_s_mkfifo, -1);
    rb_define_singleton_method(rb_cFile, "umask", (VALUE(*)())file_s_umask, -1);
    rb_define_singleton_method(rb_cFile, "fnmatch", (VALUE(*)())file_s_fnmatch, -1);
    rb_define_singleton_method(rb_cFile, "fnmatch?", (VALUE(*)())file_s_fnmatch, -1);
    def_ft(rb_mFileTest, "exist?", (VALUE(*)())ft_exist, 1);
    def_ft(rb_mFileTest, "exists?", (VALUE(*)())ft_exist, 1);
    def_ft(rb_mFileTest, "file?", (VALUE(*)())ft_file, 1);
    def_ft(rb_mFileTest, "directory?", (VALUE(*)())ft_dir, 1);
    def_ft(rb_mFileTest, "symlink?", (VALUE(*)())ft_symlink, 1);
    def_ft(rb_mFileTest, "pipe?", (VALUE(*)())ft_pipe, 1);
    def_ft(rb_mFileTest, "socket?", (VALUE(*)())ft_socket, 1);
    def_ft(rb_mFileTest, "chardev?", (VALUE(*)())ft_chardev, 1);
    def_ft(rb_mFileTest, "blockdev?", (VALUE(*)())ft_blockdev, 1);
    def_ft(rb_mFileTest, "size?", (VALUE(*)())ft_size_p, 1);
    def_ft(rb_mFileTest, "size", (VALUE(*)())ft_size, 1);
    def_ft(rb_mFileTest, "zero?", (VALUE(*)())ft_zero, 1);
    def_ft(rb_mFileTest, "empty?", (VALUE(*)())ft_zero, 1);
    def_ft(rb_mFileTest, "readable?", (VALUE(*)())ft_readable, 1);
    def_ft(rb_mFileTest, "readable_real?", (VALUE(*)())ft_readable, 1);
    def_ft(rb_mFileTest, "writable?", (VALUE(*)())ft_writable, 1);
    def_ft(rb_mFileTest, "writable_real?", (VALUE(*)())ft_writable, 1);
    def_ft(rb_mFileTest, "executable?", (VALUE(*)())ft_executable, 1);
    def_ft(rb_mFileTest, "executable_real?", (VALUE(*)())ft_executable, 1);
    def_ft(rb_mFileTest, "owned?", (VALUE(*)())ft_owned, 1);
    def_ft(rb_mFileTest, "identical?", (VALUE(*)())ft_identical, 2);
    def_ft(rb_mFileTest, "world_readable?", (VALUE(*)())ft_world_readable, 1);
    def_ft(rb_mFileTest, "world_writable?", (VALUE(*)())ft_world_writable, 1);

    rb_cStat = rb_define_class_under(rb_cFile, "Stat", rb_cObject);
    rb_include_module(rb_cStat, rb_mComparable);
    rb_define_alloc_func(rb_cStat, stat_alloc);
    rb_define_method(rb_cStat, "initialize", (VALUE(*)())stat_initialize, 1);
    rb_define_method(rb_cStat, "initialize_copy", (VALUE(*)())stat_init_copy, 1);
    rb_define_method(rb_cStat, "<=>", (VALUE(*)())stat_cmp, 1);
    rb_define_method(rb_cStat, "mtime", (VALUE(*)())stat_mtime, 0);
    rb_define_method(rb_cStat, "atime", (VALUE(*)())stat_atime, 0);
    rb_define_method(rb_cStat, "ctime", (VALUE(*)())stat_ctime, 0);
    rb_define_method(rb_cStat, "birthtime", (VALUE(*)())stat_birthtime, 0);
    rb_define_method(rb_cStat, "size", (VALUE(*)())stat_size_m, 0);
    rb_define_method(rb_cStat, "size?", (VALUE(*)())stat_size_p, 0);
    rb_define_method(rb_cStat, "zero?", (VALUE(*)())stat_zero_p, 0);
    rb_define_method(rb_cStat, "mode", (VALUE(*)())stat_mode, 0);
    rb_define_method(rb_cStat, "uid", (VALUE(*)())stat_uid, 0);
    rb_define_method(rb_cStat, "gid", (VALUE(*)())stat_gid, 0);
    rb_define_method(rb_cStat, "ino", (VALUE(*)())stat_ino, 0);
    rb_define_method(rb_cStat, "dev", (VALUE(*)())stat_dev, 0);
    rb_define_method(rb_cStat, "rdev", (VALUE(*)())stat_rdev, 0);
    rb_define_method(rb_cStat, "nlink", (VALUE(*)())stat_nlink, 0);
    rb_define_method(rb_cStat, "blksize", (VALUE(*)())stat_blksize, 0);
    rb_define_method(rb_cStat, "blocks", (VALUE(*)())stat_blocks, 0);
    rb_define_method(rb_cStat, "file?", (VALUE(*)())stat_file_p, 0);
    rb_define_method(rb_cStat, "directory?", (VALUE(*)())stat_dir_p, 0);
    rb_define_method(rb_cStat, "symlink?", (VALUE(*)())stat_symlink_p, 0);
    rb_define_method(rb_cStat, "pipe?", (VALUE(*)())stat_pipe_p, 0);
    rb_define_method(rb_cStat, "socket?", (VALUE(*)())stat_socket_p, 0);
    rb_define_method(rb_cStat, "chardev?", (VALUE(*)())stat_chardev_p, 0);
    rb_define_method(rb_cStat, "blockdev?", (VALUE(*)())stat_blockdev_p, 0);
    rb_define_method(rb_cStat, "ftype", (VALUE(*)())stat_ftype, 0);
    rb_define_method(rb_cStat, "readable?", (VALUE(*)())stat_readable_p, 0);
    rb_define_method(rb_cStat, "writable?", (VALUE(*)())stat_writable_p, 0);
    rb_define_method(rb_cStat, "executable?", (VALUE(*)())stat_executable_p, 0);
    rb_define_method(rb_cStat, "owned?", (VALUE(*)())stat_owned_p, 0);
    rb_define_method(rb_cStat, "setuid?", (VALUE(*)())stat_setuid_p, 0);
    rb_define_method(rb_cStat, "setgid?", (VALUE(*)())stat_setgid_p, 0);
    rb_define_method(rb_cStat, "sticky?", (VALUE(*)())stat_sticky_p, 0);
    rb_define_method(rb_cStat, "inspect", (VALUE(*)())stat_inspect, 0);

    rb_cDir = rb_define_class("Dir", rb_cObject);
    rb_include_module(rb_cDir, rb_mEnumerable);
    rb_define_alloc_func(rb_cDir, dir_alloc);
    rb_define_method(rb_cDir, "initialize", (VALUE(*)())dir_initialize, -1);
    rb_define_method(rb_cDir, "read", (VALUE(*)())dir_read, 0);
    rb_define_method(rb_cDir, "each", (VALUE(*)())dir_each, 0);
    rb_define_method(rb_cDir, "children", (VALUE(*)())dir_children_m, 0);
    rb_define_method(rb_cDir, "each_child", (VALUE(*)())dir_each_child_m, 0);
    rb_define_method(rb_cDir, "close", (VALUE(*)())dir_close, 0);
    rb_define_method(rb_cDir, "path", (VALUE(*)())dir_path, 0);
    rb_define_method(rb_cDir, "to_path", (VALUE(*)())dir_path, 0);
    rb_define_method(rb_cDir, "inspect", (VALUE(*)())dir_inspect, 0);
    rb_define_method(rb_cDir, "rewind", (VALUE(*)())dir_rewind, 0);
    rb_define_singleton_method(rb_cDir, "open", (VALUE(*)())dir_s_open, -1);
    rb_define_singleton_method(rb_cDir, "entries", (VALUE(*)())dir_s_entries, -1);
    rb_define_singleton_method(rb_cDir, "children", (VALUE(*)())dir_s_children, -1);
    rb_define_singleton_method(rb_cDir, "foreach", (VALUE(*)())dir_s_foreach, -1);
    rb_define_singleton_method(rb_cDir, "each_child", (VALUE(*)())dir_s_each_child, -1);
    rb_define_singleton_method(rb_cDir, "pwd", (VALUE(*)())dir_s_pwd, 0);
    rb_define_singleton_method(rb_cDir, "getwd", (VALUE(*)())dir_s_pwd, 0);
    rb_define_singleton_method(rb_cDir, "chdir", (VALUE(*)())dir_s_chdir, -1);
    rb_define_singleton_method(rb_cDir, "mkdir", (VALUE(*)())dir_s_mkdir, -1);
    rb_define_singleton_method(rb_cDir, "rmdir", (VALUE(*)())dir_s_rmdir, 1);
    rb_define_singleton_method(rb_cDir, "delete", (VALUE(*)())dir_s_rmdir, 1);
    rb_define_singleton_method(rb_cDir, "unlink", (VALUE(*)())dir_s_rmdir, 1);
    rb_define_singleton_method(rb_cDir, "exist?", (VALUE(*)())dir_s_exist, 1);
    rb_define_singleton_method(rb_cDir, "exists?", (VALUE(*)())dir_s_exist, 1);
    rb_define_singleton_method(rb_cDir, "empty?", (VALUE(*)())dir_s_empty, 1);
    rb_define_singleton_method(rb_cDir, "home", (VALUE(*)())dir_s_home, -1);
    rb_define_singleton_method(rb_cDir, "glob", (VALUE(*)())dir_s_glob, -1);
    rb_define_singleton_method(rb_cDir, "[]", (VALUE(*)())dir_s_aref, -1);

    /* processos */
    rb_mProcess = rb_define_module("Process");
    cProcessStatus = rb_define_class_under(rb_mProcess, "Status", rb_cObject);
    rb_undef_method(rb_singleton_class(cProcessStatus), "new");   /* como o process.c: sem new, o alocador fica */
    rb_define_method(cProcessStatus, "pid", (VALUE(*)())pst_pid, 0);
    rb_define_method(cProcessStatus, "to_i", (VALUE(*)())pst_to_i, 0);
    rb_define_method(cProcessStatus, "exited?", (VALUE(*)())pst_exited, 0);
    rb_define_method(cProcessStatus, "exitstatus", (VALUE(*)())pst_exitstatus, 0);
    rb_define_method(cProcessStatus, "success?", (VALUE(*)())pst_success, 0);
    rb_define_method(cProcessStatus, "signaled?", (VALUE(*)())pst_signaled, 0);
    rb_define_method(cProcessStatus, "termsig", (VALUE(*)())pst_termsig, 0);
    rb_define_method(cProcessStatus, "stopped?", (VALUE(*)())pst_stopped, 0);
    rb_define_method(cProcessStatus, "stopsig", (VALUE(*)())pst_stopsig, 0);
    rb_define_method(cProcessStatus, "coredump?", (VALUE(*)())pst_coredump, 0);
    rb_define_method(cProcessStatus, "==", (VALUE(*)())pst_eq, 1);
    rb_define_method(cProcessStatus, "&", (VALUE(*)())pst_and, 1);
    rb_define_method(cProcessStatus, ">>", (VALUE(*)())pst_rshift, 1);
    rb_define_method(cProcessStatus, "to_s", (VALUE(*)())pst_to_s, 0);
    rb_define_method(cProcessStatus, "inspect", (VALUE(*)())pst_inspect, 0);
    cProcessTms = rb_struct_define_under(rb_mProcess, "Tms", "utime", "stime", "cutime", "cstime", NULL);
    rb_define_module_function(rb_mProcess, "pid", (VALUE(*)())proc_pid, 0);
    rb_define_module_function(rb_mProcess, "ppid", (VALUE(*)())proc_ppid, 0);
    rb_define_module_function(rb_mProcess, "uid", (VALUE(*)())proc_uid, 0);
    rb_define_module_function(rb_mProcess, "euid", (VALUE(*)())proc_euid, 0);
    rb_define_module_function(rb_mProcess, "gid", (VALUE(*)())proc_gid, 0);
    rb_define_module_function(rb_mProcess, "egid", (VALUE(*)())proc_egid, 0);
    rb_define_module_function(rb_mProcess, "getpgrp", (VALUE(*)())proc_getpgrp, 0);
    rb_define_module_function(rb_mProcess, "setsid", (VALUE(*)())proc_setsid, 0);
    rb_define_module_function(rb_mProcess, "wait", (VALUE(*)())proc_wait, -1);
    rb_define_module_function(rb_mProcess, "waitpid", (VALUE(*)())proc_wait, -1);
    rb_define_module_function(rb_mProcess, "wait2", (VALUE(*)())proc_wait2, -1);
    rb_define_module_function(rb_mProcess, "waitpid2", (VALUE(*)())proc_wait2, -1);
    rb_define_module_function(rb_mProcess, "waitall", (VALUE(*)())proc_waitall, 0);
    rb_define_module_function(rb_mProcess, "detach", (VALUE(*)())proc_detach, 1);
    rb_define_module_function(rb_mProcess, "kill", (VALUE(*)())proc_kill, -1);
    rb_define_module_function(rb_mProcess, "spawn", (VALUE(*)())f_spawn, -1);
    rb_define_module_function(rb_mProcess, "exec", (VALUE(*)())f_exec, -1);
    rb_define_module_function(rb_mProcess, "fork", (VALUE(*)())f_fork, 0);
    rb_define_module_function(rb_mProcess, "exit", (VALUE(*)())f_exit, -1);
    rb_define_module_function(rb_mProcess, "exit!", (VALUE(*)())f_exit_bang, -1);
    rb_define_module_function(rb_mProcess, "abort", (VALUE(*)())f_abort, -1);
    rb_define_module_function(rb_mProcess, "last_status", (VALUE(*)())proc_last_status, 0);
    rb_define_module_function(rb_mProcess, "times", (VALUE(*)())proc_times_m, 0);
    rb_define_module_function(rb_mProcess, "clock_gettime", (VALUE(*)())proc_clock_gettime, -1);
    rb_define_module_function(rb_mProcess, "clock_getres", (VALUE(*)())proc_clock_getres, -1);
    rb_define_const(rb_mProcess, "WNOHANG", INT2FIX(1));
    rb_define_const(rb_mProcess, "WUNTRACED", INT2FIX(2));
    rb_define_const(rb_mProcess, "CLOCK_REALTIME", INT2FIX(0));
    rb_define_const(rb_mProcess, "CLOCK_MONOTONIC", INT2FIX(6));
    rb_define_const(rb_mProcess, "CLOCK_MONOTONIC_RAW", INT2FIX(4));
    rb_define_const(rb_mProcess, "CLOCK_UPTIME_RAW", INT2FIX(8));
    rb_define_const(rb_mProcess, "CLOCK_PROCESS_CPUTIME_ID", INT2FIX(12));
    rb_define_const(rb_mProcess, "CLOCK_THREAD_CPUTIME_ID", INT2FIX(16));
    rb_define_virtual_variable("$?", (VALUE(*)())proc_last_status, 0);

    /* Kernel */
    rb_define_global_function("puts", (VALUE(*)())f_puts, -1);
    rb_define_global_function("print", (VALUE(*)())f_print, -1);
    rb_define_global_function("printf", (VALUE(*)())f_printf, -1);
    rb_define_global_function("putc", (VALUE(*)())f_putc, 1);
    rb_define_global_function("p", (VALUE(*)())f_p, -1);
    rb_define_global_function("pp", (VALUE(*)())f_p, -1);
    rb_define_global_function("gets", (VALUE(*)())f_gets, -1);
    rb_define_global_function("readline", (VALUE(*)())f_readline, -1);
    rb_define_global_function("readlines", (VALUE(*)())f_readlines, -1);
    rb_define_global_function("open", (VALUE(*)())f_open, -1);
    rb_define_global_function("warn", (VALUE(*)())f_warn, -1);
    rb_define_global_function("`", (VALUE(*)())f_backquote, 1);
    rb_define_global_function("system", (VALUE(*)())f_system, -1);
    rb_define_global_function("spawn", (VALUE(*)())f_spawn, -1);
    rb_define_global_function("exec", (VALUE(*)())f_exec, -1);
    rb_define_global_function("fork", (VALUE(*)())f_fork, 0);
    rb_define_global_function("exit", (VALUE(*)())f_exit, -1);
    rb_define_global_function("exit!", (VALUE(*)())f_exit_bang, -1);
    rb_define_global_function("abort", (VALUE(*)())f_abort, -1);
    rb_define_global_function("select", (VALUE(*)())f_select, -1);
    rb_define_global_function("syscall", (VALUE(*)())f_syscall, -1);

    /* fluxos padrão */
    orig_stdin = rb_stdin = prep_io(0, FMODE_READABLE | FMODE_NOCLOSE, rb_cIO, "<STDIN>");
    orig_stdout = rb_stdout = prep_io(1, FMODE_WRITABLE | FMODE_NOCLOSE, rb_cIO, "<STDOUT>");
    orig_stderr = rb_stderr = prep_io(2, FMODE_WRITABLE | FMODE_SYNC | FMODE_NOCLOSE, rb_cIO, "<STDERR>");
    rb_gc_register_address(&rb_stdin);
    rb_gc_register_address(&rb_stdout);
    rb_gc_register_address(&rb_stderr);
    rb_gc_register_address(&orig_stdin);
    rb_gc_register_address(&orig_stdout);
    rb_gc_register_address(&orig_stderr);
    rb_define_hooked_variable("$stdin", &rb_stdin, (VALUE(*)())stdin_getter, (void (*)())stdin_setter);
    rb_define_hooked_variable("$stdout", &rb_stdout, 0, (void (*)())stdout_setter);
    rb_define_hooked_variable("$stderr", &rb_stderr, 0, (void (*)())stdout_setter);
    rb_define_hooked_variable("$>", &rb_stdout, 0, (void (*)())stdout_setter);
    rb_define_global_const("STDIN", rb_stdin);
    rb_define_global_const("STDOUT", rb_stdout);
    rb_define_global_const("STDERR", rb_stderr);

    argf = rb_obj_alloc(rb_cObject);
    rb_gc_register_address(&argf);
    rb_extend_object(argf, rb_mEnumerable);
    rb_define_singleton_method(argf, "gets", (VALUE(*)())argf_gets_m, -1);
    rb_define_singleton_method(argf, "readline", (VALUE(*)())argf_readline_m, -1);
    rb_define_singleton_method(argf, "readlines", (VALUE(*)())argf_readlines_m, -1);
    rb_define_singleton_method(argf, "to_a", (VALUE(*)())argf_readlines_m, -1);
    rb_define_singleton_method(argf, "each_line", (VALUE(*)())argf_each_line_m, -1);
    rb_define_singleton_method(argf, "each", (VALUE(*)())argf_each_line_m, -1);
    rb_define_singleton_method(argf, "read", (VALUE(*)())argf_read_m, -1);
    rb_define_singleton_method(argf, "eof?", (VALUE(*)())argf_eof_m, 0);
    rb_define_singleton_method(argf, "eof", (VALUE(*)())argf_eof_m, 0);
    rb_define_singleton_method(argf, "filename", (VALUE(*)())argf_filename_m, 0);
    rb_define_singleton_method(argf, "path", (VALUE(*)())argf_filename_m, 0);
    rb_define_singleton_method(argf, "file", (VALUE(*)())argf_file_m, 0);
    rb_define_singleton_method(argf, "argv", (VALUE(*)())argf_argv_m, 0);
    rb_define_singleton_method(argf, "lineno", (VALUE(*)())argf_lineno_m, 0);
    rb_define_singleton_method(argf, "skip", (VALUE(*)())argf_skip_m, 0);
    rb_define_singleton_method(argf, "to_s", (VALUE(*)())argf_to_s_m, 0);
    rb_define_singleton_method(argf, "inspect", (VALUE(*)())argf_to_s_m, 0);
    rb_define_global_const("ARGF", argf);
}
/* esvazia os buffers de saída (fim do programa) */
void rb13_io_flush_all(void) {
    if (rb_stdout && !NIL_P(rb_stdout) && !SPECIAL_CONST_P(rb_stdout) && BUILTIN_TYPE(rb_stdout) == T_FILE && RFILE(rb_stdout)->fptr)
        wbuf_flush_raw(RFILE(rb_stdout)->fptr);
    if (orig_stdout && RFILE(orig_stdout)->fptr) wbuf_flush_raw(RFILE(orig_stdout)->fptr);
    if (orig_stderr && RFILE(orig_stderr)->fptr) wbuf_flush_raw(RFILE(orig_stderr)->fptr);
}
