/*
 * mOS libSystem — libsystem_c, utilidades do BSD e chamadas legadas que faltavam:
 *   sys_errlist/sys_signame/psignal/strsignal_r; a64l/l64a, imaxabs, strtonum, getsubopt, getbsize, fflagstostr,
 *   setmode/getmode; hsearch, lsearch, insque/remque, radixsort/sradixsort, stringlist (sl_*);
 *   /etc/ttys (getttyent...), /etc/shells (getusershell...), ttyslot; sinais do BSD/XSI antigos (sigblock, sigvec,
 *   sigset, sighold...); quick_exit; conversões de time_t (_time_to_int...), timelocal/timeoff, posix2time;
 *   ualarm, ulimit, brk, gets, getw/putw, setbuffer, getwd, ecvt, a família mk*temp*at_np, execvP, sockatmark,
 *   sethostid/setlogin, sranddev, compat_mode; *_unlocked, ftrylockfile, fwide, _cleanup, fparseln, opendev.
 * Código próprio.
 */
#include "sys.h"
#include <stdarg.h>

typedef void FILE_;
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
size_t strlen(const char *s);
char *strdup(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
size_t strlcpy(char *d, const char *s, size_t n);
size_t strlcat(char *d, const char *s, size_t n);
char *strerror(int e);
char *strsignal(int s);
int snprintf(char *b, size_t n, const char *fmt, ...);
long long strtoll(const char *s, char **e, int b);
long strtol(const char *s, char **e, int b);
char *getenv(const char *n);
int setenv(const char *n, const char *v, int o);
int unsetenv(const char *n);
long write(int fd, const void *b, size_t n);
int close(int fd);
int dup(int fd);
int dup2(int a, int b);
int open(const char *p, int f, ...);
int openat(int d, const char *p, int f, ...);
int fcntl(int fd, int cmd, ...);
int ioctl(int fd, unsigned long req, ...);
int fsync(int fd);
int access(const char *p, int m);
int execve(const char *p, char *const a[], char *const e[]);
extern char **environ;
int sigprocmask(int how, const u32 *set, u32 *old);
int sigsuspend(const u32 *set);
int sigaction(int s, const void *act, void *old);
void (*signal(int s, void (*h)(int)))(int);
int setitimer(int which, const void *nv, void *ov);
int getrlimit(int r, void *rl);
int setrlimit(int r, const void *rl);
int getuid(void);
int sysctlbyname(const char *n, void *o, size_t *ol, const void *nw, size_t nl);
long time(long *t);
long mktime(void *tm);
long timegm(void *tm);
void tzset(void);
int fgetc(FILE_ *f);
int fputc(int c, FILE_ *f);
int getchar(void);
size_t fread(void *p, size_t s, size_t n, FILE_ *f);
size_t fwrite(const void *p, size_t s, size_t n, FILE_ *f);
int fflush(FILE_ *f);
int setvbuf(FILE_ *f, char *b, int mode, size_t n);
void clearerr(FILE_ *f);
int feof(FILE_ *f);
int ferror(FILE_ *f);
int fileno(FILE_ *f);
void *fopen(const char *p, const char *m);
char *fgets(char *b, int n, void *f);
int fclose(void *f);
char *getcwd(char *b, size_t n);
int mkstemps(char *t, int suf);
char *mkdtemp(char *t);
int mkdirat(int d, const char *p, u32 m);
char *ttyname(int fd);
int isatty(int fd);
void srand(unsigned s);
u32 arc4random(void);
void qsort(void *b, size_t n, size_t s, int (*c)(const void *, const void *));
__attribute__((noreturn)) void _exit(int c);
__attribute__((noreturn)) void exit(int c);
int cx_fdprintf(int fd, const char *fmt, ...);
extern void *__stdinp;

/* ================================================================ erros e sinais por texto */
const char *const sys_errlist[] = {
    "Undefined error: 0", "Operation not permitted", "No such file or directory", "No such process",
    "Interrupted system call", "Input/output error", "Device not configured", "Argument list too long",
    "Exec format error", "Bad file descriptor", "No child processes", "Resource deadlock avoided",
    "Cannot allocate memory", "Permission denied", "Bad address", "Block device required", "Resource busy",
    "File exists", "Cross-device link", "Operation not supported by device", "Not a directory", "Is a directory",
    "Invalid argument", "Too many open files in system", "Too many open files", "Inappropriate ioctl for device",
    "Text file busy", "File too large", "No space left on device", "Illegal seek", "Read-only file system",
    "Too many links", "Broken pipe", "Numerical argument out of domain", "Result too large",
    "Resource temporarily unavailable", "Operation now in progress", "Operation already in progress",
    "Socket operation on non-socket", "Destination address required", "Message too long",
    "Protocol wrong type for socket", "Protocol not available", "Protocol not supported",
    "Socket type not supported", "Operation not supported", "Protocol family not supported",
    "Address family not supported by protocol family", "Address already in use", "Can't assign requested address",
    "Network is down", "Network is unreachable", "Network dropped connection on reset",
    "Software caused connection abort", "Connection reset by peer", "No buffer space available",
    "Socket is already connected", "Socket is not connected", "Can't send after socket shutdown",
    "Too many references: can't splice", "Operation timed out", "Connection refused",
    "Too many levels of symbolic links", "File name too long", "Host is down", "No route to host",
    "Directory not empty", "Too many processes", "Too many users", "Disc quota exceeded", "Stale NFS file handle",
    "Too many levels of remote in path", "RPC struct is bad", "RPC version wrong", "RPC prog. not avail",
    "Program version wrong", "Bad procedure for program", "No locks available", "Function not implemented",
    "Inappropriate file type or format", "Authentication error", "Need authenticator", "Device power is off",
    "Device error", "Value too large to be stored in data type", "Bad executable (or shared library)",
    "Bad CPU type in executable", "Shared library version mismatch", "Malformed Mach-o file", "Operation canceled",
    "Identifier removed", "No message of desired type", "Illegal byte sequence", "Attribute not found",
    "Bad message", "EMULTIHOP (Reserved)", "No message available on STREAM", "ENOLINK (Reserved)",
    "No STREAM resources", "Not a STREAM", "Protocol error", "STREAM ioctl timeout",
    "Operation not supported on socket", "Policy not found", "State not recoverable", "Previous owner died",
    "Interface output queue is full",
};
const char *const sys_signame[32] = {
    "Signal 0", "hup", "int", "quit", "ill", "trap", "abrt", "emt", "fpe", "kill", "bus", "segv", "sys", "pipe",
    "alrm", "term", "urg", "stop", "tstp", "cont", "chld", "ttin", "ttou", "io", "xcpu", "xfsz", "vtalrm", "prof",
    "winch", "info", "usr1", "usr2",
};
void psignal(int sig, const char *s) {
    const char *m = sig > 0 && sig < 32 ? strsignal(sig) : "Unknown signal";
    if (s && *s) cx_fdprintf(2, "%s: %s\n", s, m);
    else cx_fdprintf(2, "%s\n", m);
}
int strsignal_r(int sig, char *buf, size_t len) {
    if (sig > 0 && sig < 32) { strlcpy(buf, strsignal(sig), len); return 0; }
    snprintf(buf, len, "Unknown signal: %d", sig);
    return CX_EINVAL;
}

/* ================================================================ números e texto */
/* base 64 do a64l: "./0-9A-Za-z", dígito menos significativo primeiro, até 6 caracteres */
static int v64(int c) {
    if (c == '.') return 0;
    if (c == '/') return 1;
    if (c >= '0' && c <= '9') return c - '0' + 2;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 12;
    if (c >= 'a' && c <= 'z') return c - 'a' + 38;
    return -1;
}
long a64l(const char *s) {
    u32 v = 0;
    for (int i = 0; s && i < 6 && s[i]; i++) {
        int d = v64((unsigned char)s[i]);
        if (d < 0) break;
        v |= (u32)d << (6 * i);
    }
    return (long)(i32)v;
}
char *l64a(long v) {
    static char b[7];
    static const char dig[] = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    u32 x = (u32)v;
    int i = 0;
    while (x && i < 6) { b[i++] = dig[x & 63]; x >>= 6; }
    b[i] = 0;
    return b;
}
long long imaxabs(long long v) { return v < 0 ? -v : v; }
long long strtonum(const char *s, long long min, long long max, const char **errstr) {
    const char *e = 0;
    long long r = 0;
    if (min > max) e = "invalid";
    else {
        char *fim;
        int salvo = cx_errno;
        cx_errno = 0;
        r = strtoll(s, &fim, 10);
        if (s == fim || *fim) e = "invalid";
        else if ((r == (long long)(~0ull >> 1) && cx_errno == CX_ERANGE) || r > max) e = "too large";
        else if ((r == -(long long)(~0ull >> 1) - 1 && cx_errno == CX_ERANGE) || r < min) e = "too small";
        cx_errno = salvo;
    }
    if (errstr) *errstr = e;
    if (e) { cx_errno = !strcmp(e, "invalid") ? CX_EINVAL : CX_ERANGE; return 0; }
    return r;
}
/* getsubopt: "nome=valor,nome2" contra a lista tokens; suboptarg aponta o nome lido */
char *suboptarg;
int getsubopt(char **op, char *const *tokens, char **valp) {
    char *p = *op;
    *valp = 0;
    suboptarg = 0;
    if (!p) return -1;
    while (*p == ',' || *p == ' ' || *p == '\t') p++;
    if (!*p) { *op = p; return -1; }
    char *ini = p;
    while (*p && *p != ',' && *p != '=' && *p != ' ' && *p != '\t') p++;
    if (*p == '=') {
        *p++ = 0;
        *valp = p;
        while (*p && *p != ',' && *p != ' ' && *p != '\t') p++;
    }
    if (*p) *p++ = 0;
    *op = p;
    suboptarg = ini;
    for (int i = 0; tokens[i]; i++) if (!strcmp(ini, tokens[i])) return i;
    return -1;
}
/* BLOCKSIZE ("512", "1k", "1m", "1g"); entre 512 e 1 GB, padrão 512 */
char *getbsize(int *headerlenp, long *blocksizep) {
    static char cab[32];
    long n = 512, mult = 1, max = 1L << 30;
    const char *f = "", *e = getenv("BLOCKSIZE");
    if (e && *e) {
        char *fim;
        n = strtol(e, &fim, 10);
        if (n <= 0) n = 1;
        switch (*fim) {
        case 'G': case 'g': mult = 1L << 30; f = "G"; break;
        case 'M': case 'm': mult = 1L << 20; f = "M"; break;
        case 'K': case 'k': mult = 1L << 10; f = "K"; break;
        default: f = ""; break;
        }
        if (n * mult > max) { n = 1; mult = 1L << 30; f = "G"; }
        if (n * mult < 512) { n = 512; mult = 1; f = ""; }
    }
    *headerlenp = snprintf(cab, sizeof cab, "%ld%s-blocks", n, f);
    *blocksizep = n * mult;
    return cab;
}
/* nomes do chflags(1), na ordem do ls -lO */
static const struct { u32 bit; const char *nome; } fflags[] = {
    {0x00010000, "arch"}, {0x00000008, "opaque"}, {0x00000001, "nodump"}, {0x00040000, "sappnd"},
    {0x00020000, "schg"}, {0x00080000, "restricted"}, {0x00100000, "sunlnk"}, {0x00000004, "uappnd"},
    {0x00000002, "uchg"}, {0x00008000, "hidden"}, {0x00000020, "compressed"}, {0x00000040, "tracked"},
    {0x00000080, "dataless"},
};
char *fflagstostr(unsigned long flags) {
    char *s = malloc(256);
    if (!s) return 0;
    s[0] = 0;
    for (unsigned i = 0; i < sizeof fflags / sizeof *fflags; i++) if (flags & fflags[i].bit) {
        if (s[0]) strlcat(s, ",", 256);
        strlcat(s, fflags[i].nome, 256);
    }
    return s;
}

/* setmode/getmode: modo do chmod(1) em octal ou simbólico ("u+x,go-w", "a=rX"), aplicado a um modo base */
typedef struct { u8 quem, op, fixo; u32 bits; u8 copia_de; } modo_op_t;   /* fixo: X (só se dir ou já tem x) */
void *setmode(const char *s) {
    if (!s || !*s) { cx_errno = CX_EINVAL; return 0; }
    modo_op_t *v = calloc(64, sizeof *v);
    if (!v) return 0;
    int n = 0;
    if (*s >= '0' && *s <= '7') {
        char *fim;
        long m = strtol(s, &fim, 8);
        if (*fim || m < 0 || m > 07777) { free(v); cx_errno = CX_EINVAL; return 0; }
        v[0].op = '='; v[0].quem = 7; v[0].bits = (u32)m; v[0].copia_de = 0xff;   /* octal: substitui tudo */
        v[1].op = 0;
        return v;
    }
    u32 mascara = 0;
    { extern u32 umask(u32); mascara = umask(0); umask(mascara); }
    const char *p = s;
    while (*p) {
        u8 quem = 0;
        for (;; p++) {
            if (*p == 'u') quem |= 4; else if (*p == 'g') quem |= 2; else if (*p == 'o') quem |= 1; else if (*p == 'a') quem |= 7;
            else break;
        }
        int sem_quem = !quem;
        if (sem_quem) quem = 7;
        if (*p != '+' && *p != '-' && *p != '=') { free(v); cx_errno = CX_EINVAL; return 0; }
        while (*p == '+' || *p == '-' || *p == '=') {
            u8 op = (u8)*p++;
            u32 bits = 0; u8 fixo = 0, copia = 0;
            for (;; p++) {
                if (*p == 'r') bits |= 0444; else if (*p == 'w') bits |= 0222; else if (*p == 'x') bits |= 0111;
                else if (*p == 'X') fixo = 1; else if (*p == 's') bits |= 06000; else if (*p == 't') bits |= 01000;
                else if (*p == 'u') copia = 4; else if (*p == 'g') copia = 2; else if (*p == 'o') copia = 1;
                else break;
            }
            if (n >= 62) { free(v); cx_errno = CX_EINVAL; return 0; }
            u32 alvo = (quem & 4 ? 04700 : 0) | (quem & 2 ? 02070 : 0) | (quem & 1 ? 01007 : 0);
            u32 b = bits & alvo;
            if (sem_quem && op != '-') b &= ~mascara;   /* sem u/g/o/a: o umask filtra o que se acrescenta */
            v[n].quem = quem; v[n].op = op; v[n].bits = b; v[n].fixo = fixo; v[n].copia_de = copia;
            n++;
        }
        if (*p == ',') p++;
        else if (*p) { free(v); cx_errno = CX_EINVAL; return 0; }
    }
    v[n].op = 0;
    return v;
}
u32 getmode(const void *set, u32 modo) {
    const modo_op_t *v = set;
    for (; v && v->op; v++) {
        u32 b = v->bits;
        u32 alvo = (v->quem & 4 ? 04700 : 0) | (v->quem & 2 ? 02070 : 0) | (v->quem & 1 ? 01007 : 0);
        if (v->copia_de == 0xff) { modo = (modo & ~07777u) | b; continue; }
        if (v->copia_de) {
            u32 src = v->copia_de == 4 ? (modo >> 6) & 7 : v->copia_de == 2 ? (modo >> 3) & 7 : modo & 7;
            b |= (src * 0111) & alvo & 0777;
        }
        if (v->fixo && ((modo & 0170000) == 0040000 || (modo & 0111))) b |= 0111 & alvo;
        if (v->op == '+') modo |= b;
        else if (v->op == '-') modo &= ~b;
        else modo = (modo & ~alvo) | b;
    }
    return modo;
}

/* ================================================================ busca: hsearch, lsearch, filas */
typedef struct { char *key; void *data; } ENTRY_;
static ENTRY_ *ht;
static size_t ht_n, ht_cheio;
int hcreate(size_t n) {
    if (ht) return 0;
    size_t c = 16;
    while (c < n + n / 3 + 1 && c < ((size_t)1 << 30)) c <<= 1;
    ht = calloc(c, sizeof *ht);
    if (!ht) return 0;
    ht_n = c; ht_cheio = 0;
    return 1;
}
void hdestroy(void) { free(ht); ht = 0; ht_n = ht_cheio = 0; }
static size_t hfn(const char *s) { size_t h = 5381; while (*s) h = h * 33 + (unsigned char)*s++; return h; }
/* action: FIND 0, ENTER 1; a tabela não cresce (como o hsearch do POSIX) */
ENTRY_ *hsearch(ENTRY_ item, int action) {
    if (!ht) { cx_errno = CX_ESRCH; return 0; }
    for (size_t i = hfn(item.key) & (ht_n - 1), k = 0; k < ht_n; i = (i + 1) & (ht_n - 1), k++) {
        if (!ht[i].key) {
            if (action != 1) { cx_errno = CX_ESRCH; return 0; }
            if (ht_cheio + 1 >= ht_n) { cx_errno = CX_ENOMEM; return 0; }
            ht[i] = item; ht_cheio++;
            return &ht[i];
        }
        if (!strcmp(ht[i].key, item.key)) return &ht[i];
    }
    cx_errno = action == 1 ? CX_ENOMEM : CX_ESRCH;
    return 0;
}
void *lsearch(const void *key, void *base, size_t *n, size_t w, int (*cmp)(const void *, const void *)) {
    char *p = base;
    for (size_t i = 0; i < *n; i++) if (!cmp(key, p + i * w)) return p + i * w;
    memcpy(p + *n * w, key, w);
    (*n)++;
    return p + (*n - 1) * w;
}
struct qelem_ { struct qelem_ *q_forw, *q_back; };
void insque(void *e, void *pred) {
    struct qelem_ *el = e, *p = pred;
    if (!p) { el->q_forw = el->q_back = 0; return; }
    el->q_forw = p->q_forw; el->q_back = p;
    if (p->q_forw) p->q_forw->q_back = el;
    p->q_forw = el;
}
void remque(void *e) {
    struct qelem_ *el = e;
    if (el->q_forw) el->q_forw->q_back = el->q_back;
    if (el->q_back) el->q_back->q_forw = el->q_forw;
}
/* radixsort/sradixsort: ordenam ponteiros para strings terminadas em endbyte, com a tabela de pesos opcional.
 * Ordenação por intercalação (estável nas duas; o resultado é o de um radix sort MSD) */
static const u8 *rs_tab;
static u32 rs_fim;
static int rs_cmp(const u8 *a, const u8 *b) {
    for (;; a++, b++) {
        u32 ca = rs_tab ? rs_tab[*a] : *a, cb = rs_tab ? rs_tab[*b] : *b;
        int fa = *a == rs_fim, fb = *b == rs_fim;
        if (fa || fb) return fa && fb ? 0 : fa ? -1 : 1;
        if (ca != cb) return ca < cb ? -1 : 1;
    }
}
static void rs_merge(const u8 **v, const u8 **t, int n) {
    if (n < 2) return;
    int m = n / 2;
    rs_merge(v, t, m); rs_merge(v + m, t, n - m);
    int i = 0, j = m, k = 0;
    while (i < m && j < n) t[k++] = rs_cmp(v[j], v[i]) < 0 ? v[j++] : v[i++];
    while (i < m) t[k++] = v[i++];
    while (j < n) t[k++] = v[j++];
    memcpy(v, t, (size_t)n * sizeof *v);
}
static int rs_comum(const u8 **base, int n, const u8 *tab, u32 fim) {
    if (n < 0) { cx_errno = CX_EINVAL; return -1; }
    const u8 **t = malloc((size_t)(n ? n : 1) * sizeof *t);
    if (!t) return -1;
    rs_tab = tab; rs_fim = fim;   /* o fim é comparado pelo byte bruto, antes da tabela */
    rs_merge(base, t, n);
    free(t);
    return 0;
}
int radixsort(const u8 **base, int n, const u8 *tab, u32 endbyte) { return rs_comum(base, n, tab, endbyte); }
int sradixsort(const u8 **base, int n, const u8 *tab, u32 endbyte) { return rs_comum(base, n, tab, endbyte); }
/* stringlist (<stringlist.h>) */
typedef struct { char **sl_str; size_t sl_max, sl_cur; } StringList;
StringList *sl_init(void) {
    StringList *s = malloc(sizeof *s);
    if (!s) return 0;
    s->sl_cur = 0; s->sl_max = 20;
    s->sl_str = malloc(s->sl_max * sizeof(char *));
    if (!s->sl_str) { free(s); return 0; }
    return s;
}
int sl_add(StringList *s, char *n) {
    if (s->sl_cur == s->sl_max) {
        char **ns = realloc(s->sl_str, (s->sl_max + 20) * sizeof(char *));
        if (!ns) return -1;
        s->sl_str = ns; s->sl_max += 20;
    }
    s->sl_str[s->sl_cur++] = n;
    return 0;
}
void sl_free(StringList *s, int all) {
    if (!s) return;
    if (all) for (size_t i = 0; i < s->sl_cur; i++) free(s->sl_str[i]);
    free(s->sl_str);
    free(s);
}
char *sl_find(StringList *s, const char *n) {
    for (size_t i = 0; i < s->sl_cur; i++) if (!strcmp(s->sl_str[i], n)) return s->sl_str[i];
    return 0;
}

/* ================================================================ /etc/ttys e /etc/shells */
struct ttyent { char *ty_name, *ty_getty, *ty_type; int ty_status; char *ty_window, *ty_comment, *ty_group; };
static void *tty_f;
static struct ttyent tty_e;
static char tty_l[1024];
int setttyent(void) { if (tty_f) fclose(tty_f); tty_f = fopen("/etc/ttys", "r"); return tty_f ? 1 : 0; }
int endttyent(void) { if (tty_f) fclose(tty_f); tty_f = 0; return 1; }
/* campo: palavra ou "texto entre aspas" */
static char *campo_tty(char **pp) {
    char *p = *pp;
    while (*p == ' ' || *p == '\t') p++;
    if (!*p || *p == '#' || *p == '\n') { *pp = p; return 0; }
    char *ini;
    if (*p == '"') { ini = ++p; while (*p && *p != '"') p++; }
    else { ini = p; while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '#') p++; }
    if (*p == '#') { *p = 0; *pp = p; return ini; }
    if (*p) *p++ = 0;
    *pp = p;
    return ini;
}
struct ttyent *getttyent(void) {
    if (!tty_f && !setttyent()) return 0;
    while (fgets(tty_l, sizeof tty_l, tty_f)) {
        char *p = tty_l, *nome = campo_tty(&p);
        if (!nome) continue;
        memset(&tty_e, 0, sizeof tty_e);
        tty_e.ty_name = nome;
        tty_e.ty_getty = campo_tty(&p);
        tty_e.ty_type = campo_tty(&p);
        char *f;
        while ((f = campo_tty(&p))) {
            if (!strcmp(f, "on")) tty_e.ty_status |= 1;            /* TTY_ON */
            else if (!strcmp(f, "off")) tty_e.ty_status &= ~1;
            else if (!strcmp(f, "secure")) tty_e.ty_status |= 2;   /* TTY_SECURE */
            else if (!strncmp(f, "window=", 7)) tty_e.ty_window = f + 7;
            else if (!strncmp(f, "group=", 6)) tty_e.ty_group = f + 6;
        }
        char *c = strchr(p, '#');
        if (c) { c++; while (*c == ' ' || *c == '\t') c++; char *nl = strchr(c, '\n'); if (nl) *nl = 0; tty_e.ty_comment = c; }
        if (!tty_e.ty_group) tty_e.ty_group = "none";
        return &tty_e;
    }
    return 0;
}
struct ttyent *getttynam(const char *nome) {
    struct ttyent *t;
    setttyent();
    while ((t = getttyent()) && strcmp(t->ty_name, nome)) {}
    endttyent();
    return t;
}
/* posição (1, 2...) do terminal do processo em /etc/ttys; 0 sem terminal ou sem entrada */
int ttyslot(void) {
    for (int fd = 0; fd < 3; fd++) {
        char *n = isatty(fd) ? ttyname(fd) : 0;
        if (!n) continue;
        const char *b = strrchr(n, '/');
        b = b ? b + 1 : n;
        struct ttyent *t;
        int slot = 1;
        setttyent();
        while ((t = getttyent())) { if (!strcmp(t->ty_name, b)) { endttyent(); return slot; } slot++; }
        endttyent();
        return 0;
    }
    return 0;
}
static char **shells;
static int shell_i;
static char *shell_buf;
void endusershell(void) { free(shells); free(shell_buf); shells = 0; shell_buf = 0; shell_i = 0; }
void setusershell(void) {
    endusershell();
    static const char *const padrao[] = {"/bin/sh", "/bin/csh", 0};
    void *f = fopen("/etc/shells", "r");
    int n = 0, cap = 16;
    shells = malloc((size_t)cap * sizeof *shells);
    shell_buf = malloc(4096);
    if (!shells || !shell_buf) { endusershell(); return; }
    size_t usado = 0;
    char l[1024];
    while (f && fgets(l, sizeof l, f)) {
        char *p = l;
        while (*p == ' ' || *p == '\t') p++;
        if (*p != '/') continue;
        char *e = p;
        while (*e && *e != ' ' && *e != '\t' && *e != '\n' && *e != '#') e++;
        *e = 0;
        size_t t = (size_t)(e - p) + 1;
        if (usado + t > 4096 || n + 1 >= cap) break;
        memcpy(shell_buf + usado, p, t);
        shells[n++] = shell_buf + usado;
        usado += t;
    }
    if (f) fclose(f);
    if (!n) for (; padrao[n]; n++) shells[n] = (char *)padrao[n];
    shells[n] = 0;
    shell_i = 0;
}
char *getusershell(void) {
    if (!shells) setusershell();
    if (!shells || !shells[shell_i]) return 0;
    return shells[shell_i++];
}

/* ================================================================ sinais (4.2BSD e XSI antigos) */
typedef struct { void (*h)(int); u32 mask; int flags; } sigact_t;
int sigblock(int mask) { u32 n = (u32)mask, o = 0; sigprocmask(1, &n, &o); return (int)o; }
int sigsetmask(int mask) { u32 n = (u32)mask, o = 0; sigprocmask(3, &n, &o); return (int)o; }
struct sigvec_ { void (*sv_handler)(int); int sv_mask, sv_flags; };
/* SV_ONSTACK 1, SV_INTERRUPT 2 (não reiniciar: o contrário de SA_RESTART), SV_RESETHAND 4 */
int sigvec(int sig, struct sigvec_ *nv, struct sigvec_ *ov) {
    sigact_t a, o;
    if (nv) {
        a.h = nv->sv_handler; a.mask = (u32)nv->sv_mask;
        a.flags = (nv->sv_flags & 1) | (nv->sv_flags & 4) | (nv->sv_flags & 2 ? 0 : 2);
    }
    if (sigaction(sig, nv ? &a : 0, &o) != 0) return -1;
    if (ov) { ov->sv_handler = o.h; ov->sv_mask = (int)o.mask; ov->sv_flags = (o.flags & 5) | (o.flags & 2 ? 0 : 2); }
    return 0;
}
static int um_sinal(int how, int sig) {
    if (sig <= 0 || sig >= 32) { cx_errno = CX_EINVAL; return -1; }
    u32 m = 1u << (sig - 1);
    return sigprocmask(how, &m, 0);
}
int sighold(int sig) { return um_sinal(1, sig); }
int sigrelse(int sig) { return um_sinal(2, sig); }
int sigignore(int sig) {
    sigact_t a = {(void (*)(int))1, 0, 0};
    if (sig <= 0 || sig >= 32) { cx_errno = CX_EINVAL; return -1; }
    return sigaction(sig, &a, 0);
}
/* sigpause(sig) do XSI: tira sig da máscara e espera um sinal; volta com a máscara de antes */
int sigpause(int sig) {
    u32 atual = 0;
    if (sig <= 0 || sig >= 32) { cx_errno = CX_EINVAL; return -1; }
    sigprocmask(1, 0, &atual);
    atual &= ~(1u << (sig - 1));
    return sigsuspend(&atual);
}
#define SIG_HOLD_ ((void (*)(int))5)
void (*sigset(int sig, void (*disp)(int)))(int) {
    if (sig <= 0 || sig >= 32) { cx_errno = CX_EINVAL; return (void (*)(int))-1; }
    u32 m = 1u << (sig - 1), velha = 0;
    sigprocmask(1, 0, &velha);
    int estava = (velha & m) != 0;
    sigact_t o;
    if (disp == SIG_HOLD_) {
        if (sigaction(sig, 0, &o) != 0) return (void (*)(int))-1;
        sigprocmask(1, &m, 0);
        return estava ? SIG_HOLD_ : o.h;
    }
    sigact_t a = {disp, 0, 0};
    if (sigaction(sig, &a, &o) != 0) return (void (*)(int))-1;
    sigprocmask(2, &m, 0);
    return estava ? SIG_HOLD_ : o.h;
}
void (*bsd_signal(int sig, void (*h)(int)))(int) { return signal(sig, h); }

/* ================================================================ quick_exit */
static void (*qe_fn[32])(void);
static int qe_n;
int at_quick_exit(void (*f)(void)) {
    if (qe_n >= 32) return -1;
    qe_fn[qe_n++] = f;
    return 0;
}
__attribute__((noreturn)) void quick_exit(int code) {
    while (qe_n > 0) qe_fn[--qe_n]();
    _exit(code);
}

/* ================================================================ tempo */
int _time_to_int(long t) { return (int)t; }
long _int_to_time(int t) { return t; }
long _time_to_long(long t) { return t; }
long _long_to_time(long t) { return t; }
i32 _time_to_time32(long t) { return (i32)t; }
long _time32_to_time(i32 t) { return t; }
i64 _time_to_time64(long t) { return t; }
long _time64_to_time(i64 t) { return (long)t; }
long timelocal(void *tm) { return mktime(tm); }
/* tm em UTC deslocado de off segundos */
long timeoff(void *tm, long off) { return timegm(tm) - off; }
/* a base de fusos do mOS não tem segundos intercalados: o tempo POSIX e o "right" coincidem */
long time2posix(long t) { return t; }
long posix2time(long t) { return t; }
/* fuso do sistema, ignorando TZ (que fica no ambiente como estava) */
void tzsetwall(void) {
    const char *tz = getenv("TZ");
    char salvo[256];
    int tinha = tz != 0;
    if (tinha) { strlcpy(salvo, tz, sizeof salvo); unsetenv("TZ"); }
    tzset();
    if (tinha) setenv("TZ", salvo, 1);
}

/* ================================================================ chamadas legadas */
/* ualarm: ITIMER_REAL em microssegundos; devolve o que faltava do anterior */
unsigned ualarm(unsigned usecs, unsigned interval) {
    struct { long s; int us; int pad; } nv[2], ov[2];
    memset(ov, 0, sizeof ov);
    nv[0].s = interval / 1000000; nv[0].us = (int)(interval % 1000000); nv[0].pad = 0;
    nv[1].s = usecs / 1000000; nv[1].us = (int)(usecs % 1000000); nv[1].pad = 0;
    if (setitimer(0, nv, ov) != 0) return (unsigned)-1;
    return (unsigned)(ov[1].s * 1000000 + ov[1].us);
}
/* UL_GETFSIZE 1 / UL_SETFSIZE 2, em blocos de 512 (RLIMIT_FSIZE = 1) */
long ulimit(int cmd, ...) {
    struct { u64 cur, max; } rl;
    if (cmd == 1) {
        if (getrlimit(1, &rl) != 0) return -1;
        return rl.cur == ~0ull ? (long)(~0ull >> 1) : (long)(rl.cur / 512);
    }
    if (cmd == 2) {
        va_list ap; va_start(ap, cmd);
        long n = va_arg(ap, long);
        va_end(ap);
        if (getrlimit(1, &rl) != 0) return -1;
        rl.cur = (u64)n * 512;
        if (setrlimit(1, &rl) != 0) return -1;
        return n;
    }
    cx_errno = CX_EINVAL;
    return -1;
}
/* o heap do mOS não é um segmento contíguo ajustável: brk falha como no macOS sem o segmento de dados */
void *brk(const void *addr) { (void)addr; cx_errno = CX_ENOMEM; return (void *)-1; }
char *gets(char *s) {
    int c, n = 0;
    while ((c = getchar()) != -1 && c != '\n') s[n++] = (char)c;
    if (c == -1 && n == 0) return 0;
    s[n] = 0;
    return s;
}
int getw(FILE_ *f) { int v; return fread(&v, sizeof v, 1, f) == 1 ? v : -1; }
int putw(int w, FILE_ *f) { return fwrite(&w, sizeof w, 1, f) == 1 ? 0 : -1; }
void setbuffer(FILE_ *f, char *b, int n) { setvbuf(f, b, b ? 0 /* _IOFBF */ : 2 /* _IONBF */, (size_t)n); }
char *getwd(char *b) {
    if (getcwd(b, 1024)) return b;
    strlcpy(b, strerror(cx_errno), 1024);
    return 0;
}
/* ecvt: ndigit dígitos significativos, sem ponto; decpt = posição do ponto, sign = negativo */
char *ecvt(double v, int nd, int *decpt, int *sign) {
    static char b[352];
    char t[400];
    if (nd < 1) nd = 1;
    if (nd > 340) nd = 340;
    *sign = v < 0 || (v == 0 && 1 / v < 0);
    if (v < 0) v = -v;
    if (v == 0) { memset(b, '0', (size_t)nd); b[nd] = 0; *decpt = 1; return b; }
    snprintf(t, sizeof t, "%.*e", nd - 1, v);
    int k = 0;
    for (char *p = t; *p && *p != 'e'; p++) if (*p >= '0' && *p <= '9') b[k++] = *p;
    b[k] = 0;
    char *e = strchr(t, 'e');
    *decpt = (e ? (int)strtol(e + 1, 0, 10) : 0) + 1;
    return b;
}
/* mk*temp com O_* extras (O_CLOEXEC etc.) e as versões relativas a um descritor de diretório */
int mkostemps(char *t, int suf, int flags) {
    int fd = mkstemps(t, suf);
    if (fd >= 0 && (flags & 0x1000000 /* O_CLOEXEC */)) fcntl(fd, 2, 1);   /* F_SETFD FD_CLOEXEC */
    if (fd >= 0 && (flags & 0x8 /* O_APPEND */)) fcntl(fd, 4, 0x8);        /* F_SETFL */
    return fd;
}
static int prefixa(int dfd, const char *t, char *out, size_t n) {
    if (t[0] == '/' || dfd == -2 /* AT_FDCWD */) { strlcpy(out, t, n); return 0; }
    char dir[1024];
    if (fcntl(dfd, 50 /* F_GETPATH */, dir) < 0) return -1;
    snprintf(out, n, "%s/%s", dir, t);
    return 0;
}
static void devolve(char *t, const char *cheio) {
    size_t lt = strlen(t), lc = strlen(cheio);
    memcpy(t, cheio + lc - lt, lt);   /* só a parte trocada (os X) volta para o modelo do chamador */
}
int mkostempsat_np(int dfd, char *t, int suf, int flags) {
    char c[1024];
    if (prefixa(dfd, t, c, sizeof c) != 0) return -1;
    int fd = mkostemps(c, suf, flags);
    if (fd >= 0) devolve(t, c);
    return fd;
}
int mkstempsat_np(int dfd, char *t, int suf) { return mkostempsat_np(dfd, t, suf, 0); }
char *mkdtempat_np(int dfd, char *t) {
    char c[1024];
    if (prefixa(dfd, t, c, sizeof c) != 0 || !mkdtemp(c)) return 0;
    devolve(t, c);
    return t;
}
/* cria os diretórios que faltam no caminho (como mkdir -p); EEXIST no último = sucesso só se for diretório */
int mkpathat_np(int dfd, const char *path, u32 mode) {
    char b[1024];
    if (!path || !*path) return CX_ENOENT;
    if (strlcpy(b, path, sizeof b) >= sizeof b) return 63 /* ENAMETOOLONG */;
    for (char *p = b + 1; ; p++) {
        if (*p == '/' || !*p) {
            char c = *p;
            *p = 0;
            if (mkdirat(dfd, b, mode) != 0 && cx_errno != CX_EEXIST) return cx_errno;
            *p = c;
            if (!c) break;
        }
    }
    return 0;
}
/* classe de proteção de dados não existe no mOS: o arquivo é criado sem ela */
int mkstemp_dprotected_np(char *t, int dpclass, int dpflags) { (void)dpclass; (void)dpflags; return mkstemps(t, 0); }
/* execvP: procura file em search_path (lista com ':'); sem '/' no nome */
int execvP(const char *file, const char *search, char *const argv[]) {
    if (!file || !*file) { cx_errno = CX_ENOENT; return -1; }
    if (strchr(file, '/')) return execve(file, argv, environ);
    int erro = CX_ENOENT;
    const char *p = search ? search : "/usr/bin:/bin";
    while (1) {
        const char *f = strchr(p, ':');
        size_t n = f ? (size_t)(f - p) : strlen(p);
        char cam[1024];
        if (n == 0) snprintf(cam, sizeof cam, "%s", file);
        else snprintf(cam, sizeof cam, "%.*s/%s", (int)n, p, file);
        execve(cam, argv, environ);
        if (cx_errno == CX_EACCES) erro = CX_EACCES;
        else if (cx_errno != CX_ENOENT && cx_errno != CX_ENOTDIR) { erro = cx_errno; break; }
        if (!f) break;
        p = f + 1;
    }
    cx_errno = erro;
    return -1;
}
/* SIOCATMARK = _IOR('s', 7, int) */
int sockatmark(int fd) { int m = 0; return ioctl(fd, 0x40047307ul, &m) < 0 ? -1 : m != 0; }
/* kern.hostid; só o root troca */
void sethostid(long id) {
    i32 v = (i32)id;
    if (getuid() != 0) { cx_errno = CX_EPERM; return; }
    sysctlbyname("kern.hostid", 0, 0, &v, sizeof v);
}
/* o nome de login da sessão não é trocável no mOS fora do root; o root também não tem sessões separadas */
int setlogin(const char *name) {
    (void)name;
    cx_errno = getuid() != 0 ? CX_EPERM : 45 /* ENOTSUP */;
    return -1;
}
void sranddev(void) { srand(arc4random()); }
/* compat(5): COMMAND_MODE escolhe entre "legacy" e "unix2003" (o padrão) */
int compat_mode(const char *function, const char *mode) {
    (void)function;
    const char *cm = getenv("COMMAND_MODE");
    int legado = cm && (!strcmp(cm, "legacy") || !strcmp(cm, "LEGACY"));
    if (!mode) return 0;
    if (!strcmp(mode, "legacy")) return legado;
    if (!strcmp(mode, "unix2003") || !strcmp(mode, "UNIX2003")) return !legado;
    if (!strcmp(mode, "bootstrap")) return 0;
    if (!strcmp(mode, "error")) { cx_fdprintf(2, "compat_mode: modo inválido\n"); return 0; }
    return 0;
}

/* ================================================================ stdio */
/* o FILE do mOS não tem trava própria (flockfile é vazio, stdio.c): as versões _unlocked são as normais */
void clearerr_unlocked(FILE_ *f) { clearerr(f); }
int feof_unlocked(FILE_ *f) { return feof(f); }
int ferror_unlocked(FILE_ *f) { return ferror(f); }
int fileno_unlocked(FILE_ *f) { return fileno(f); }
/* sem trava a disputar, a tentativa sempre consegue (0), coerente com flockfile/funlockfile do mOS */
int ftrylockfile(FILE_ *f) { return f ? 0 : -1; }
/* orientação do fluxo (fwide): guardada por FILE numa tabela pequena; uma vez fixada não muda */
static struct { FILE_ *f; int o; } orient[64];
int fwide(FILE_ *f, int modo) {
    int livre = -1;
    for (int i = 0; i < 64; i++) {
        if (orient[i].f == f) return orient[i].o;
        if (!orient[i].f && livre < 0) livre = i;
    }
    if (!modo) return 0;
    int o = modo > 0 ? 1 : -1;
    if (livre >= 0) { orient[livre].f = f; orient[livre].o = o; }
    return o;
}
void _cleanup(void) { fflush(0); }
void (*__cleanup)(void) = _cleanup;
/* fparseln: junta linhas com o caractere de continuação, tira comentários; delim = {escape, continuação, comentário} */
char *fparseln(FILE_ *fp, size_t *size, size_t *lineno, const char delim[3], int flags) {
    char esc = delim ? delim[0] : '\\', cont = delim ? delim[1] : '\\', com = delim ? delim[2] : '#';
    size_t cap = 128, n = 0;
    char *b = malloc(cap);
    if (!b) return 0;
    int c, lido = 0;
    for (;;) {
        int fim_linha = 0;
        while ((c = fgetc(fp)) != -1) {
            lido = 1;
            if (c == '\n') { fim_linha = 1; break; }
            if (n + 3 > cap) { char *nb = realloc(b, cap * 2); if (!nb) { free(b); return 0; } b = nb; cap *= 2; }
            b[n++] = (char)c;
        }
        if (lineno && (fim_linha || n)) (*lineno)++;
        /* comentário: corta no primeiro com que não esteja escapado */
        if (com) for (size_t i = 0; i < n; i++) {
            if (esc && b[i] == esc && i + 1 < n) { i++; continue; }
            if (b[i] == com) { n = i; break; }
        }
        if (cont && n && b[n - 1] == cont && !(esc && n >= 2 && b[n - 2] == esc && esc != cont) && fim_linha) { n--; continue; }
        break;
    }
    if (!lido) { free(b); return 0; }
    b[n] = 0;
    /* tira os escapes (FPARSELN_UNESCALL 0x0f liga todos) */
    if (esc && (flags & 0x0f) != 0x0f) {
        size_t k = 0;
        for (size_t i = 0; i < n; i++) {
            if (b[i] == esc && i + 1 < n && (b[i + 1] == esc || b[i + 1] == com || b[i + 1] == cont)) { b[k++] = b[++i]; continue; }
            b[k++] = b[i];
        }
        n = k; b[n] = 0;
    }
    if (size) *size = n;
    return b;
}
/* opendev: "disk0" vira /dev/disk0 (ou /dev/rdisk0 com OPENDEV_PART|OPENDEV_BLCK ausente) */
int opendev(char *path, int oflags, int dflags, char **realpath) {
    static char nome[1024];
    if (strchr(path, '/')) { strlcpy(nome, path, sizeof nome); if (realpath) *realpath = nome; return open(path, oflags); }
    int bloco = dflags & 0x02;   /* OPENDEV_BLCK: dispositivo de bloco; senão, o de caractere ("r") */
    snprintf(nome, sizeof nome, "/dev/%s%s", bloco ? "" : "r", path);
    int fd = open(nome, oflags);
    if (fd < 0 && !bloco) { snprintf(nome, sizeof nome, "/dev/%s", path); fd = open(nome, oflags); }
    if (realpath) *realpath = nome;
    return fd;
}
