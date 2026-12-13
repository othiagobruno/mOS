/*
 * mOS libSystem — libsystem_darwin (libdarwin): hash simples, nomes de errno e de sysexits, os_variant_* (o mOS é
 * sempre uma build de cliente: sem conteúdo interno, sem modo de recuperação), argumentos de boot (kern.bootargs),
 * sysctl com buffer alocado, realpath de um descritor e o snprintf que nunca passa do buffer.
 */
#include "sys.h"
#include <stdarg.h>

void *malloc(size_t n);
void *realloc(void *p, size_t n);
void free(void *p);
size_t strlen(const char *s);
int strncmp(const char *a, const char *b, size_t n);
int strcmp(const char *a, const char *b);
char *strchr(const char *s, int c);
size_t strlcpy(char *d, const char *s, size_t n);
char *strerror(int e);
long long strtoll(const char *s, char **end, int base);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
int sysctl(const int *mib, unsigned n, void *old, size_t *oldlen, const void *nw, size_t nwlen);
int sysctlbyname(const char *name, void *old, size_t *oldlen, const void *nw, size_t nwlen);
int fcntl(int fd, int cmd, ...);
int cx_fdprintf(int fd, const char *fmt, ...);
void abort(void);

/* ================================================================ os_simple_hash: FNV-1a de 64 bits */
u64 os_simple_hash_with_seed(const void *buf, size_t len, u64 seed) {
    const u8 *p = buf;
    u64 h = 0xcbf29ce484222325ull ^ seed;
    for (size_t i = 0; i < len; i++) { h ^= p[i]; h *= 0x100000001b3ull; }
    return h;
}
u64 os_simple_hash(const void *buf, size_t len) { return os_simple_hash_with_seed(buf, len, 0); }
u64 os_simple_hash_string_with_seed(const char *s, u64 seed) { return os_simple_hash_with_seed(s, s ? strlen(s) : 0, seed); }
u64 os_simple_hash_string(const char *s) { return os_simple_hash_string_with_seed(s, 0); }

/* ================================================================ errno e sysexits por nome */
static const char *const nomes_errno[] = {
    "0", "EPERM", "ENOENT", "ESRCH", "EINTR", "EIO", "ENXIO", "E2BIG", "ENOEXEC", "EBADF", "ECHILD", "EDEADLK",
    "ENOMEM", "EACCES", "EFAULT", "ENOTBLK", "EBUSY", "EEXIST", "EXDEV", "ENODEV", "ENOTDIR", "EISDIR", "EINVAL",
    "ENFILE", "EMFILE", "ENOTTY", "ETXTBSY", "EFBIG", "ENOSPC", "ESPIPE", "EROFS", "EMLINK", "EPIPE", "EDOM",
    "ERANGE", "EAGAIN", "EINPROGRESS", "EALREADY", "ENOTSOCK", "EDESTADDRREQ", "EMSGSIZE", "EPROTOTYPE",
    "ENOPROTOOPT", "EPROTONOSUPPORT", "ESOCKTNOSUPPORT", "ENOTSUP", "EPFNOSUPPORT", "EAFNOSUPPORT", "EADDRINUSE",
    "EADDRNOTAVAIL", "ENETDOWN", "ENETUNREACH", "ENETRESET", "ECONNABORTED", "ECONNRESET", "ENOBUFS", "EISCONN",
    "ENOTCONN", "ESHUTDOWN", "ETOOMANYREFS", "ETIMEDOUT", "ECONNREFUSED", "ELOOP", "ENAMETOOLONG", "EHOSTDOWN",
    "EHOSTUNREACH", "ENOTEMPTY", "EPROCLIM", "EUSERS", "EDQUOT", "ESTALE", "EREMOTE", "EBADRPC", "ERPCMISMATCH",
    "EPROGUNAVAIL", "EPROGMISMATCH", "EPROCUNAVAIL", "ENOLCK", "ENOSYS", "EFTYPE", "EAUTH", "ENEEDAUTH", "EPWROFF",
    "EDEVERR", "EOVERFLOW", "EBADEXEC", "EBADARCH", "ESHLIBVERS", "EBADMACHO", "ECANCELED", "EIDRM", "ENOMSG",
    "EILSEQ", "ENOATTR", "EBADMSG", "EMULTIHOP", "ENODATA", "ENOLINK", "ENOSR", "ENOSTR", "EPROTO", "ETIME",
    "EOPNOTSUPP", "ENOPOLICY", "ENOTRECOVERABLE", "EOWNERDEAD", "EQFULL", "ENOTCAPABLE",
};
#define N_ERRNO ((int)(sizeof nomes_errno / sizeof *nomes_errno))
static const struct { int cod; const char *nome, *desc; } sysexits[] = {
    {0, "EX_OK", "successful termination"},
    {64, "EX_USAGE", "command line usage error"},
    {65, "EX_DATAERR", "data format error"},
    {66, "EX_NOINPUT", "cannot open input"},
    {67, "EX_NOUSER", "addressee unknown"},
    {68, "EX_NOHOST", "host name unknown"},
    {69, "EX_UNAVAILABLE", "service unavailable"},
    {70, "EX_SOFTWARE", "internal software error"},
    {71, "EX_OSERR", "system error (e.g., can't fork)"},
    {72, "EX_OSFILE", "critical OS file missing"},
    {73, "EX_CANTCREAT", "can't create (user) output file"},
    {74, "EX_IOERR", "input/output error"},
    {75, "EX_TEMPFAIL", "temp failure; user is invited to retry"},
    {76, "EX_PROTOCOL", "remote error in protocol"},
    {77, "EX_NOPERM", "permission denied"},
    {78, "EX_CONFIG", "configuration error"},
};
static int eh_sysexit(int c) { return c == 0 || (c >= 64 && c <= 78); }
static int idx_sysexit(int c) { for (unsigned i = 0; i < sizeof sysexits / sizeof *sysexits; i++) if (sysexits[i].cod == c) return (int)i; return -1; }
/* nome simbólico do errno ("ENOENT"); desconhecido = "[número]" num buffer estático (como o strerror de antes) */
static char num_buf[24];
static const char *como_numero(int c) {
    char t[16]; int n = 0; unsigned v = c < 0 ? (unsigned)-c : (unsigned)c;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    int k = 0; num_buf[k++] = '[';
    if (c < 0) num_buf[k++] = '-';
    while (n) num_buf[k++] = t[--n];
    num_buf[k++] = ']'; num_buf[k] = 0;
    return num_buf;
}
const char *symerror_np(int c) { return c > 0 && c < N_ERRNO ? nomes_errno[c] : como_numero(c); }
/* strerror_np: como o strerror, mas também entende os códigos de sysexits(3) */
const char *strerror_np(int c) {
    int i = c >= 64 && c <= 78 ? idx_sysexit(c) : -1;
    return i >= 0 ? sysexits[i].desc : strerror(c);
}
const char *symexit_np(int c) { int i = idx_sysexit(c); return i >= 0 ? sysexits[i].nome : como_numero(c); }
const char *strexit_np(int c) { int i = idx_sysexit(c); return i >= 0 ? sysexits[i].desc : "unknown exit code"; }
/* errno para o código de sysexits(3) mais próximo (o que libdarwin documenta para sair de uma ferramenta) */
int sysexit_np(int code) {
    if (eh_sysexit(code)) return code;
    switch (code) {
    case 2: case 20: case 21: return 66;            /* ENOENT/ENOTDIR/EISDIR: EX_NOINPUT */
    case 1: case 13: return 77;                     /* EPERM/EACCES: EX_NOPERM */
    case 5: return 74;                              /* EIO: EX_IOERR */
    case 22: case 7: case 63: return 64;            /* EINVAL/E2BIG/ENAMETOOLONG: EX_USAGE */
    case 12: case 35: case 23: case 24: case 28: case 60: return 75;   /* falta de recurso, prazo: EX_TEMPFAIL */
    case 17: case 30: return 73;                    /* EEXIST/EROFS: EX_CANTCREAT */
    case 61: case 64: case 65: case 50: case 51: return 69;            /* rede/host fora: EX_UNAVAILABLE */
    case 79: case 92: case 94: return 65;           /* EFTYPE/EILSEQ/EBADMSG: EX_DATAERR */
    case 45: case 78: return 69;                    /* ENOTSUP/ENOSYS */
    default: return 71;                             /* EX_OSERR */
    }
}

/* ================================================================ os_variant (os/variant_private.h)
 * O mOS é uma build de cliente: não há conteúdo nem diagnóstico interno, nem factory, nem recuperação/darwinOS. */
int os_variant_has_internal_content(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_has_internal_diagnostics(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_has_internal_ui(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_allows_internal_security_policies(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_allows_security_research(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_has_factory_content(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_is_recovery(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_is_darwinos(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_is_basesystem(const char *subsystem) { (void)subsystem; return 0; }
int os_variant_uses_ephemeral_storage(const char *subsystem) { (void)subsystem; return 0; }
/* os_variant_check(subsystem, "HasInternalContent"...): o mesmo que as funções acima, pelo nome */
int os_variant_check(const char *subsystem, const char *variant) {
    (void)subsystem;
    if (!variant) return 0;
    static const char *const sim[] = {"IsCustomerBuild", "Customer", 0};
    for (int i = 0; sim[i]; i++) if (!strcmp(variant, sim[i])) return 1;
    return 0;
}
char *os_variant_copy_description(const char *subsystem) {
    (void)subsystem;
    static const char d[] = "Customer, content=customer, diagnostics=customer, ui=customer, security=customer";
    char *r = malloc(sizeof d);
    if (r) strlcpy(r, d, sizeof d);
    return r;
}
/* Modo de Isolamento (Lockdown Mode) não existe no mOS */
int os_lockdown_mode_enabled(void) { return 0; }
/* modo de boot (ex.: "fvunlock", "diagnostics"): boot normal, sem modo especial */
int os_boot_mode_query(const char **mode) { if (mode) *mode = 0; return 1; }

/* ================================================================ argumentos de boot (kern.bootargs) */
/* acha "nome" ou "nome=valor" numa lista separada por espaços; *val aponta o valor (ou NULL sem "=") */
static int acha_arg(const char *buf, const char *nome, const char **val, size_t *vlen) {
    size_t n = strlen(nome);
    for (const char *p = buf; p && *p;) {
        while (*p == ' ' || *p == '\t') p++;
        const char *ini = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        size_t tam = (size_t)(p - ini);
        if (tam >= n && !strncmp(ini, nome, n) && (tam == n || ini[n] == '=')) {
            if (tam == n) { *val = 0; *vlen = 0; }
            else { *val = ini + n + 1; *vlen = tam - n - 1; }
            return 1;
        }
    }
    return 0;
}
int os_parse_boot_arg_from_buffer_int(const char *buf, const char *nome, i64 *out) {
    const char *v; size_t vl;
    if (!buf || !nome || !acha_arg(buf, nome, &v, &vl)) return 0;
    if (!v) { if (out) *out = 1; return 1; }   /* presença sem valor = 1, como o xnu */
    char t[32]; size_t k = vl < sizeof t - 1 ? vl : sizeof t - 1;
    for (size_t i = 0; i < k; i++) t[i] = v[i];
    t[k] = 0;
    char *fim;
    long long r = strtoll(t, &fim, 0);
    if (fim == t) return 0;
    if (out) *out = r;
    return 1;
}
int os_parse_boot_arg_from_buffer_string(const char *buf, const char *nome, char *out, int max) {
    const char *v; size_t vl;
    if (!buf || !nome || !acha_arg(buf, nome, &v, &vl)) return 0;
    if (out && max > 0) {
        size_t k = v ? (vl < (size_t)max - 1 ? vl : (size_t)max - 1) : 0;
        for (size_t i = 0; i < k; i++) out[i] = v[i];
        out[k] = 0;
    }
    return 1;
}
static int le_bootargs(char *b, size_t cap) {
    size_t n = cap;
    if (sysctlbyname("kern.bootargs", b, &n, 0, 0) != 0) { b[0] = 0; return 0; }
    b[n < cap ? n : cap - 1] = 0;
    return 1;
}
int os_parse_boot_arg_int(const char *nome, i64 *out) {
    char b[1024]; le_bootargs(b, sizeof b);
    return os_parse_boot_arg_from_buffer_int(b, nome, out);
}
int os_parse_boot_arg_string(const char *nome, char *out, int max) {
    char b[1024]; le_bootargs(b, sizeof b);
    return os_parse_boot_arg_from_buffer_string(b, nome, out, max);
}
/* "0x10" / "16" / "1" para inteiro; falha = 0 e retorno falso */
int os_boot_arg_string_to_int(const char *s, i64 *out) {
    if (!s || !*s) return 0;
    char *fim; long long r = strtoll(s, &fim, 0);
    if (*fim) return 0;
    if (out) *out = r;
    return 1;
}

/* ================================================================ sysctl com buffer alocado (errno_t) */
int sysctl_get_data_np(int *mib, unsigned n, void **buf, size_t *len) {
    size_t t = 0;
    if (sysctl(mib, n, 0, &t, 0, 0) != 0) return cx_errno;
    for (int tent = 0; tent < 4; tent++) {
        void *b = malloc(t ? t : 1);
        if (!b) return 12;
        size_t got = t;
        if (sysctl(mib, n, b, &got, 0, 0) == 0) { *buf = b; *len = got; return 0; }
        int e = cx_errno;
        free(b);
        if (e != 12) return e;   /* ENOMEM: o valor cresceu entre as chamadas; tenta com o dobro */
        t = t ? t * 2 : 64;
    }
    return 12;
}
int sysctlbyname_get_data_np(const char *name, void **buf, size_t *len) {
    size_t t = 0;
    if (sysctlbyname(name, 0, &t, 0, 0) != 0) return cx_errno;
    for (int tent = 0; tent < 4; tent++) {
        void *b = malloc(t ? t : 1);
        if (!b) return 12;
        size_t got = t;
        if (sysctlbyname(name, b, &got, 0, 0) == 0) { *buf = b; *len = got; return 0; }
        int e = cx_errno;
        free(b);
        if (e != 12) return e;
        t = t ? t * 2 : 64;
    }
    return 12;
}

/* realpath de um descritor aberto (F_GETPATH = 50); devolve errno_t */
int realpath_np(int fd, char path[1024]) {
    if (fcntl(fd, 50, path) < 0) return cx_errno;
    return 0;
}

/* snprintf que devolve o que coube (nunca mais que len-1), para encadear sem estourar */
size_t zsnprintf_np(char *buf, size_t len, const char *fmt, ...) {
    if (!len) return 0;
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(buf, len, fmt, ap);
    va_end(ap);
    if (n < 0) { buf[0] = 0; return 0; }
    return (size_t)n < len ? (size_t)n : len - 1;
}

/* os_assert_mach: kern_return_t diferente de KERN_SUCCESS é erro fatal com a operação no log */
void os_assert_mach(const char *op, int kr) {
    if (kr == 0) return;
    cx_fdprintf(2, "%s: 0x%x\n", op ? op : "mach", (unsigned)kr);
    abort();
}
