/*
 * mOS libSystem — libapr-1, formatação e cadeias: apr_vformatter (printf com as extensões %pA %pI %pT %pt %pm %pp
 * %pB %pF %pS), apr_snprintf / apr_vsnprintf / apr_psprintf, números em texto, apr_strfsize, apr_strnatcmp,
 * apr_strtok, apr_cpystrn, apr_collapse_spaces e apr_tokenize_to_argv. Código original do mOS.
 */
#include "apr_onda12_n.h"

/* ================================================================ apr_vformatter */
typedef struct {
    int (*flush)(apr_vformatter_buff_t *);
    apr_vformatter_buff_t *b;
    int conta;
    int erro;
} saida_t;

/* com curpos NULL só conta (é como o apr_snprintf com tamanho 0 mede o resultado) */
static void poe(saida_t *s, char c) {
    if (s->erro) return;
    apr_vformatter_buff_t *b = s->b;
    if (b->curpos) {
        if (b->curpos >= b->endpos) {
            if (!s->flush || s->flush(b)) { s->erro = 1; return; }
        }
        *b->curpos++ = c;
    }
    s->conta++;
}
static void poe_n(saida_t *s, const char *p, size_t n) { while (n-- && !s->erro) poe(s, *p++); }

/* campo com largura e alinhamento; zero preenche depois do sinal/prefixo */
static void campo(saida_t *s, const char *pre, const char *corpo, size_t n, int larg, int esq, int zero) {
    size_t lp = strlen(pre);
    int falta = larg - (int)(lp + n);
    if (falta < 0) falta = 0;
    if (!esq && !zero) while (falta--) poe(s, ' ');
    poe_n(s, pre, lp);
    if (!esq && zero) while (falta-- > 0) poe(s, '0');
    poe_n(s, corpo, n);
    if (esq) while (falta--) poe(s, ' ');
}

static int inteiro(char *buf, unsigned long long v, int base, int maiusc, int prec) {
    const char *dg = maiusc ? "0123456789ABCDEF" : "0123456789abcdef";
    char t[72];
    int n = 0;
    do { t[n++] = dg[v % (unsigned)base]; v /= (unsigned)base; } while (v);
    /* "%.0d" de zero imprime "0", como na libapr do macOS (o printf do C não imprimiria nada) */
    int k = 0;
    while (prec > n && k < 64) { buf[k++] = '0'; prec--; }
    while (n) buf[k++] = t[--n];
    buf[k] = 0;
    return k;
}


int apr_vformatter(int (*flush_func)(apr_vformatter_buff_t *b), apr_vformatter_buff_t *c, const char *fmt, va_list ap) {
    saida_t s = {flush_func, c, 0, 0};
    char buf[512];
    for (; *fmt && !s.erro; fmt++) {
        if (*fmt != '%') { poe(&s, *fmt); continue; }
        const char *ini = fmt++;
        int esq = 0, mais = 0, espaco = 0, alt = 0, zero = 0, larg = 0, prec = -1;
        for (;; fmt++) {
            if (*fmt == '-') esq = 1;
            else if (*fmt == '+') mais = 1;
            else if (*fmt == ' ') espaco = 1;
            else if (*fmt == '#') alt = 1;
            else if (*fmt == '0') zero = 1;
            else break;
        }
        if (*fmt == '*') { larg = va_arg(ap, int); if (larg < 0) { esq = 1; larg = -larg; } fmt++; }
        else while (*fmt >= '0' && *fmt <= '9') larg = larg * 10 + (*fmt++ - '0');
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            if (*fmt == '*') { prec = va_arg(ap, int); fmt++; if (prec < 0) prec = -1; }
            else while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
        }
        if (esq) zero = 0;
        /* tamanho: h, l, ll, q (64 bits), z, j, t, L */
        int tam = 0;                       /* 0 int, 1 long, 2 long long, -1 short, -2 char, 3 size_t */
        if (*fmt == 'q') { tam = 2; fmt++; }
        else if (*fmt == 'l') { tam = 1; fmt++; if (*fmt == 'l') { tam = 2; fmt++; } }
        else if (*fmt == 'h') { tam = -1; fmt++; if (*fmt == 'h') { tam = -2; fmt++; } }
        else if (*fmt == 'z' || *fmt == 'j' || *fmt == 't') { tam = 3; fmt++; }
        else if (*fmt == 'L') fmt++;
        if (!*fmt) { poe_n(&s, ini, (size_t)(fmt - ini)); break; }
        char cv = *fmt;
        switch (cv) {
        case 'd': case 'i': {
            long long v = tam == 2 ? va_arg(ap, long long) : tam == 1 || tam == 3 ? va_arg(ap, long) : va_arg(ap, int);
            if (tam == -1) v = (short)v;
            if (tam == -2) v = (signed char)v;
            unsigned long long m = v < 0 ? (unsigned long long)(-(v + 1)) + 1 : (unsigned long long)v;
            int n = inteiro(buf, m, 10, 0, prec);
            const char *pre = v < 0 ? "-" : mais ? "+" : espaco ? " " : "";
            campo(&s, pre, buf, (size_t)n, larg, esq, zero && prec < 0);
            break;
        }
        case 'u': case 'o': case 'x': case 'X': {
            unsigned long long v = tam == 2 ? va_arg(ap, unsigned long long) : tam == 1 || tam == 3 ? va_arg(ap, unsigned long)
                                                                                                     : va_arg(ap, unsigned);
            if (tam == -1) v = (unsigned short)v;
            if (tam == -2) v = (unsigned char)v;
            int base = cv == 'u' ? 10 : cv == 'o' ? 8 : 16;
            int n = inteiro(buf, v, base, cv == 'X', prec);
            const char *pre = "";
            if (alt && v) pre = cv == 'x' ? "0x" : cv == 'X' ? "0X" : "";
            if (alt && cv == 'o' && buf[0] != '0') pre = "0";
            campo(&s, pre, buf, (size_t)n, larg, esq, zero && prec < 0);
            break;
        }
        case 'c': {
            char ch = (char)va_arg(ap, int);
            campo(&s, "", &ch, 1, larg, esq, 0);
            break;
        }
        case 's': {
            const char *p = va_arg(ap, const char *);
            if (!p) p = "(null)";
            size_t n = prec >= 0 ? strnlen(p, (size_t)prec) : strlen(p);
            campo(&s, "", p, n, larg, esq, 0);
            break;
        }
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': {
            double v = va_arg(ap, double);
            char spec[32];
            int k = 0;
            spec[k++] = '%';
            if (mais) spec[k++] = '+';
            if (espaco) spec[k++] = ' ';
            if (alt) spec[k++] = '#';
            spec[k++] = '.';
            int pr = prec < 0 ? 6 : prec > 300 ? 300 : prec;
            k += snprintf(spec + k, sizeof spec - (size_t)k, "%d", pr);
            spec[k++] = cv;
            spec[k] = 0;
            int n = snprintf(buf, sizeof buf, spec, v);
            if (n < 0) n = 0;
            if (n >= (int)sizeof buf) n = (int)sizeof buf - 1;
            /* o sinal fica fora do campo de zeros */
            const char *corpo = buf;
            char pre[2] = {0, 0};
            if (zero && (buf[0] == '-' || buf[0] == '+' || buf[0] == ' ')) { pre[0] = buf[0]; corpo++; n--; }
            campo(&s, pre, corpo, (size_t)n, larg, esq, zero);
            break;
        }
        case 'n': {
            if (tam == 2) *va_arg(ap, long long *) = s.conta;
            else if (tam == 1 || tam == 3) *va_arg(ap, long *) = s.conta;
            else if (tam == -1) *va_arg(ap, short *) = (short)s.conta;
            else *va_arg(ap, int *) = s.conta;
            break;
        }
        case 'p': {
            char ext = fmt[1];
            void *ptr = va_arg(ap, void *);
            if (ext == 'A' || ext == 'I' || ext == 'T' || ext == 't' || ext == 'm' || ext == 'p' || ext == 'B' ||
                ext == 'F' || ext == 'S')
                fmt++;
            int n = 0;
            switch (ext) {
            case 'p': n = inteiro(buf, (unsigned long long)(uintptr_t)ptr, 16, 0, -1); break;
            case 'A': {
                const unsigned char *a = ptr;
                if (a) n = snprintf(buf, sizeof buf, "%u.%u.%u.%u", a[0], a[1], a[2], a[3]);
                else n = snprintf(buf, sizeof buf, "(null)");
                break;
            }
            case 'I': {
                apr_sockaddr_t *sa = ptr;
                if (!sa) { n = snprintf(buf, sizeof buf, "(null)"); break; }
                char ip[64];
                if (sa->family == AF_INET6) {
                    inet_ntop(AF_INET6, &sa->sa.sin6.sin6_addr, ip, sizeof ip);
                    n = snprintf(buf, sizeof buf, "[%s]:%u", ip, (unsigned)sa->port);
                } else if (sa->family == AF_INET) {
                    inet_ntop(AF_INET, &sa->sa.sin.sin_addr, ip, sizeof ip);
                    n = snprintf(buf, sizeof buf, "%s:%u", ip, (unsigned)sa->port);
                } else if (sa->family == AF_UNIX) {
                    n = snprintf(buf, sizeof buf, "%s", sa->sa.unx.sun_path);
                } else n = snprintf(buf, sizeof buf, "?");
                break;
            }
            case 'T': case 't': {
                unsigned long long id = ptr ? (unsigned long long)(uintptr_t)*(pthread_t *)ptr : 0;
                n = inteiro(buf, id, ext == 'T' ? 10 : 16, 0, -1);
                break;
            }
            case 'm': {
                if (ptr) apr_strerror(*(apr_status_t *)ptr, buf, sizeof buf);
                else snprintf(buf, sizeof buf, "(null)");
                n = (int)strlen(buf);
                break;
            }
            case 'B': case 'F': case 'S': {
                apr_off_t v = 0;
                if (ptr) v = ext == 'B' ? (apr_off_t) * (apr_uint32_t *)ptr : ext == 'F' ? *(apr_off_t *)ptr
                                                                                          : (apr_off_t) * (apr_size_t *)ptr;
                n = (int)mos_apr12n_strfsize(v, buf);
                break;
            }
            default:
                /* o %p sem extensão não é aceito pelo APR: o argumento é consumido e sai o aviso */
                n = snprintf(buf, sizeof buf, "bogus %%p");
                break;
            }
            if (n < 0) n = 0;
            campo(&s, "", buf, (size_t)n, larg, esq, 0);
            break;
        }
        case '%': poe(&s, '%'); break;
        default:
            /* conversão desconhecida: sai como veio */
            poe(&s, '%');
            poe(&s, cv);
            break;
        }
    }
    return s.erro ? -1 : s.conta;
}

/* ================================================================ snprintf e psprintf */
static int sn_flush(apr_vformatter_buff_t *b) { (void)b; return -1; }     /* não há para onde esvaziar */

int apr_vsnprintf(char *buf, apr_size_t len, const char *format, va_list ap) {
    apr_vformatter_buff_t b;
    if (len == 0) { b.curpos = NULL; b.endpos = NULL; }
    else { b.curpos = buf; b.endpos = buf + len - 1; }
    int r = apr_vformatter(sn_flush, &b, format, ap);
    if (len) *b.curpos = 0;
    return r == -1 ? (int)len - 1 : r;
}
int apr_snprintf(char *buf, apr_size_t len, const char *format, ...) {
    va_list ap;
    va_start(ap, format);
    int r = apr_vsnprintf(buf, len, format, ap);
    va_end(ap);
    return r;
}
char *apr_pvsprintf(apr_pool_t *p, const char *fmt, va_list ap) {
    va_list c;
    va_copy(c, ap);
    apr_vformatter_buff_t b = {NULL, NULL};
    int n = apr_vformatter(NULL, &b, fmt, c);
    va_end(c);
    if (n < 0) return NULL;
    char *r = apr_palloc(p, (apr_size_t)n + 1);
    if (!r) return NULL;
    b.curpos = r;
    b.endpos = r + n;
    apr_vformatter(NULL, &b, fmt, ap);
    r[n] = 0;
    return r;
}
char *apr_psprintf(apr_pool_t *p, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char *r = apr_pvsprintf(p, fmt, ap);
    va_end(ap);
    return r;
}

/* ================================================================ números */
char *apr_itoa(apr_pool_t *p, int n) { return apr_psprintf(p, "%d", n); }
char *apr_ltoa(apr_pool_t *p, long n) { return apr_psprintf(p, "%ld", n); }
char *apr_off_t_toa(apr_pool_t *p, apr_off_t n) { return apr_psprintf(p, "%" APR_OFF_T_FMT, (long long)n); }

apr_int64_t apr_strtoi64(const char *buf, char **end, int base) {
    errno = 0;
    return strtoll(buf, end, base);
}
apr_int64_t apr_atoi64(const char *buf) { return apr_strtoi64(buf, NULL, 10); }
apr_status_t apr_strtoff(apr_off_t *offset, const char *buf, char **end, int base) {
    errno = 0;
    *offset = strtoll(buf, end, base);
    return errno;
}

/* tamanho em 4 colunas: "123 ", "1.2K", " 12M"... (até 973 sem unidade; um decimal abaixo de 9,5) */
apr_size_t mos_apr12n_strfsize(apr_off_t size, char *buf) {
    static const char unid[] = "KMGTPE";
    if (size < 0) { memcpy(buf, "  - ", 5); return 4; }
    if (size < 973) { int n = apr_snprintf(buf, 5, "%3d ", (int)size); return n < 0 ? 0 : (apr_size_t)n; }
    int u = 0;
    for (;;) {
        int resto = (int)(size & 1023);
        size >>= 10;
        if (size >= 973) { u++; continue; }
        if (size < 9 || (size == 9 && resto < 973)) {
            int dec = (resto * 5 + 256) / 512;
            if (dec >= 10) { size++; dec = 0; }
            return (apr_size_t)apr_snprintf(buf, 5, "%d.%d%c", (int)size, dec, unid[u]);
        }
        if (resto >= 512) size++;
        return (apr_size_t)apr_snprintf(buf, 5, "%3d%c", (int)size, unid[u]);
    }
}
char *apr_strfsize(apr_off_t size, char *buf) {
    mos_apr12n_strfsize(size, buf);
    return buf;
}

/* ================================================================ cadeias */
char *apr_cpystrn(char *dst, const char *src, apr_size_t dst_size) {
    if (!dst_size) return dst;
    char *d = dst, *fim = dst + dst_size - 1;
    for (; d < fim; d++, src++) if (!(*d = *src)) return d;
    *d = 0;
    return d;
}

char *apr_collapse_spaces(char *dest, const char *src) {
    char *d = dest;
    for (; *src; src++) if (!isspace((unsigned char)*src)) *d++ = *src;
    *d = 0;
    return dest;
}

char *apr_strtok(char *str, const char *sep, char **last) {
    if (!str) str = *last;
    if (!str) return NULL;
    while (*str && strchr(sep, *str)) str++;
    if (!*str) { *last = str; return NULL; }
    char *tok = str;
    while (*str && !strchr(sep, *str)) str++;
    if (*str) *str++ = 0;
    *last = str;
    return tok;
}

/* comparação "natural": trechos de dígitos comparados como números; com zero à esquerda, como fração */
static int nat_dir(const char *a, const char *b) {
    int vies = 0;
    for (;; a++, b++) {
        int da = isdigit((unsigned char)*a), db = isdigit((unsigned char)*b);
        if (!da && !db) return vies;
        if (!da) return -1;
        if (!db) return 1;
        if (*a < *b) { if (!vies) vies = -1; }
        else if (*a > *b) { if (!vies) vies = 1; }
    }
}
static int nat_esq(const char *a, const char *b) {
    for (;; a++, b++) {
        int da = isdigit((unsigned char)*a), db = isdigit((unsigned char)*b);
        if (!da && !db) return 0;
        if (!da) return -1;
        if (!db) return 1;
        if (*a < *b) return -1;
        if (*a > *b) return 1;
    }
}
static int nat(const char *a, const char *b, int caixa) {
    size_t ia = 0, ib = 0;
    for (;;) {
        unsigned char ca = (unsigned char)a[ia], cb = (unsigned char)b[ib];
        while (isspace(ca)) ca = (unsigned char)a[++ia];
        while (isspace(cb)) cb = (unsigned char)b[++ib];
        if (isdigit(ca) && isdigit(cb)) {
            int r = (ca == '0' || cb == '0') ? nat_esq(a + ia, b + ib) : nat_dir(a + ia, b + ib);
            if (r) return r;
        }
        if (!ca && !cb) return 0;
        if (caixa) { ca = (unsigned char)toupper(ca); cb = (unsigned char)toupper(cb); }
        if (ca < cb) return -1;
        if (ca > cb) return 1;
        ia++; ib++;
    }
}
int apr_strnatcmp(char const *a, char const *b) { return nat(a, b, 0); }
int apr_strnatcasecmp(char const *a, char const *b) { return nat(a, b, 1); }

/* separa por espaços, com "..." e '...' e a barra invertida tirando o efeito de aspas e da própria barra */
apr_status_t apr_tokenize_to_argv(const char *arg_str, char ***argv_out, apr_pool_t *token_context) {
    const char *s = arg_str;
    int n = 0;
    char **v;
    /* duas passadas: conta, depois copia */
    for (int passo = 0; passo < 2; passo++) {
        s = arg_str;
        int k = 0;
        if (passo) {
            v = apr_palloc(token_context, (size_t)(n + 1) * sizeof(char *));
            if (!v) return APR_ENOMEM;
        }
        for (;;) {
            while (*s == ' ' || *s == '\t') s++;
            if (!*s) break;
            char aspa = 0;
            if (*s == '"' || *s == '\'') aspa = *s++;
            const char *ini = s;
            while (*s) {
                if (*s == '\\' && (s[1] == '"' || s[1] == '\'' || s[1] == '\\')) { s += 2; continue; }
                if (aspa ? *s == aspa : (*s == ' ' || *s == '\t')) break;
                s++;
            }
            if (passo) {
                char *t = apr_palloc(token_context, (size_t)(s - ini) + 1), *d = t;
                for (const char *q = ini; q < s; q++) {
                    if (*q == '\\' && q + 1 < s && (q[1] == '"' || q[1] == '\'' || q[1] == '\\')) q++;
                    *d++ = *q;
                }
                *d = 0;
                v[k] = t;
            }
            k++;
            if (*s) s++;               /* pula a aspa ou o espaço que fechou o argumento */
        }
        if (passo) { v[k] = NULL; *argv_out = v; }
        else n = k;
    }
    return APR_SUCCESS;
}
