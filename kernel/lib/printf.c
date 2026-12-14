/* mOS — vsnprintf, log do kernel (porta serial + buffer circular "dmesg") e panic */
#include "kernel.h"

static void out(char *buf, usize n, usize *pos, char c) {
    if (*pos + 1 < n) buf[*pos] = c;
    (*pos)++;
}

/* expansão decimal exata de um double finito > 0: v = m·2^e é m·5^-e / 10^-e (e < 0) ou m·2^e (e >= 0), um
   inteiro N em base 10^9 com no máximo ~770 dígitos. d[i] tem peso 10^(x - i); d[0] é um '0' de folga para o vai-um */
typedef struct { char d[800]; int n, x; } fp_dec;

static void fp_exact(double v, fp_dec *r) {
    u64 bits;
    memcpy(&bits, &v, 8);
    int be = (int)((bits >> 52) & 0x7ff);
    u64 m = bits & ((1ULL << 52) - 1);
    int e;
    if (be) { m |= 1ULL << 52; e = be - 1075; } else e = -1074;
    u32 lim[100];
    int nl = 0;
    while (m) { lim[nl++] = (u32)(m % 1000000000u); m /= 1000000000u; }
    int k = 0;                                           /* casas decimais de N */
    int rest = e >= 0 ? e : -e;
    while (rest > 0) {
        u64 mul, step;
        if (e >= 0) { step = rest > 29 ? 29 : rest; mul = 1ULL << step; }
        else { step = rest > 13 ? 13 : rest; mul = 1; for (u64 i = 0; i < step; i++) mul *= 5; }
        u64 c = 0;
        for (int i = 0; i < nl; i++) { u64 t = (u64)lim[i] * mul + c; lim[i] = (u32)(t % 1000000000u); c = t / 1000000000u; }
        while (c) { lim[nl++] = (u32)(c % 1000000000u); c /= 1000000000u; }
        rest -= (int)step;
    }
    if (e < 0) k = -e;
    int n = 0;
    r->d[n++] = '0';
    for (int i = nl - 1; i >= 0; i--) {
        char t[9];
        u32 w = lim[i];
        for (int j = 8; j >= 0; j--) { t[j] = (char)('0' + w % 10); w /= 10; }
        int j = 0;
        if (i == nl - 1) while (j < 8 && t[j] == '0') j++;
        for (; j < 9; j++) r->d[n++] = t[j];
    }
    r->n = n;
    r->x = (n - 1) - k;                                  /* o '0' de folga tem peso 10^(dígitos de N - k) */
}

static void fp_strip(fp_dec *r) {
    int z = 0;
    while (z < r->n && r->d[z] == '0') z++;
    if (z == r->n) { r->n = 0; return; }
    if (z) { for (int i = z; i < r->n; i++) r->d[i - z] = r->d[i]; r->n -= z; r->x -= z; }
}

/* arredonda (metade para o par, sobre o valor exato) guardando só os dígitos de peso >= 10^p */
static void fp_round(fp_dec *r, int p) {
    if (r->n && r->d[0] != '0') {                       /* garante a folga para o vai-um */
        for (int i = r->n; i > 0; i--) r->d[i] = r->d[i - 1];
        r->d[0] = '0'; r->n++; r->x++;
    }
    int keep = r->x - p + 1;
    if (keep >= r->n) { fp_strip(r); return; }
    if (keep <= 0) { r->n = 0; return; }
    char nx = r->d[keep];
    bool up = nx > '5';
    if (nx == '5') {
        bool more = false;
        for (int i = keep + 1; i < r->n; i++) if (r->d[i] != '0') { more = true; break; }
        up = more || ((r->d[keep - 1] - '0') & 1);
    }
    r->n = keep;
    if (up) {
        int i = keep - 1;
        while (r->d[i] == '9') r->d[i--] = '0';
        r->d[i]++;
    }
    fp_strip(r);
}

static char fp_at(const fp_dec *r, int pw) { int i = r->x - pw; return (r->n && i >= 0 && i < r->n) ? r->d[i] : '0'; }

/* %f %e %g (C11 7.21.6.1) em out, que cabe 360 caracteres; devolve o comprimento */
static int fmt_double(char *o, double v, char conv, int prec, bool alt, bool plus, bool space) {
    int len = 0;
    bool upper = conv == 'E' || conv == 'G' || conv == 'F';
    char c = (char)(conv | 0x20);
    if (v != v) { const char *t = upper ? "NAN" : "nan"; for (int i = 0; i < 3; i++) o[len++] = t[i]; return len; }
    bool neg = v < 0 || (v == 0 && 1 / v < 0);
    if (neg) v = -v;
    if (neg) o[len++] = '-'; else if (plus) o[len++] = '+'; else if (space) o[len++] = ' ';
    if (v > 1.7976931348623157e308) { const char *t = upper ? "INF" : "inf"; for (int i = 0; i < 3; i++) o[len++] = t[i]; return len; }
    if (prec < 0) prec = 6;
    if (prec > 40) prec = 40;
    bool strip = false;
    fp_dec r;
    if (v != 0) { fp_exact(v, &r); fp_strip(&r); } else { r.n = 0; r.x = 0; }
    if (c == 'g') {
        int P = prec ? prec : 1, X = 0;
        if (r.n) { fp_dec t = r; fp_round(&t, t.x - P + 1); X = t.n ? t.x : 0; }
        if (P > X && X >= -4) { c = 'f'; prec = P - 1 - X; } else { c = 'e'; prec = P - 1; }
        strip = !alt;
    }
    int start = len;
    if (c == 'e') {
        int X = 0;
        if (r.n) { fp_round(&r, r.x - prec); X = r.x; }
        o[len++] = fp_at(&r, X);
        if (prec || alt) o[len++] = '.';
        for (int i = 1; i <= prec; i++) o[len++] = fp_at(&r, X - i);
        if (strip) { while (len > start + 1 && o[len - 1] == '0') len--; if (o[len - 1] == '.') len--; }
        o[len++] = upper ? 'E' : 'e';
        o[len++] = X < 0 ? '-' : '+';
        int ax = X < 0 ? -X : X;
        if (ax >= 100) o[len++] = (char)('0' + ax / 100);
        o[len++] = (char)('0' + ax / 10 % 10);
        o[len++] = (char)('0' + ax % 10);
        return len;
    }
    /* %f: arredonda na casa 10^-prec */
    if (r.n) fp_round(&r, -prec);
    int top = r.n && r.x > 0 ? r.x : 0;
    for (int pw = top; pw >= 0; pw--) o[len++] = fp_at(&r, pw);
    if (prec || alt) o[len++] = '.';
    for (int i = 1; i <= prec; i++) o[len++] = fp_at(&r, -i);
    if (strip) {
        bool dot = false;
        for (int i = start; i < len; i++) if (o[i] == '.') dot = true;
        if (dot) { while (o[len - 1] == '0') len--; if (o[len - 1] == '.') len--; }
    }
    return len;
}

int vsnprintf(char *buf, usize n, const char *fmt, va_list ap) {
    usize pos = 0;
    for (; *fmt; fmt++) {
        if (*fmt != '%') { out(buf, n, &pos, *fmt); continue; }
        fmt++;
        int left = 0, zero = 0, width = 0, prec = -1, lng = 0, plus = 0, alt = 0, space = 0;
        for (;; fmt++) {
            if (*fmt == '-') left = 1;
            else if (*fmt == '0') zero = 1;
            else if (*fmt == '+') plus = 1;
            else if (*fmt == '#') alt = 1;
            else if (*fmt == ' ') space = 1;
            else break;
        }
        if (*fmt == '*') { width = va_arg(ap, int); fmt++; }
        while (isdigit(*fmt)) width = width * 10 + (*fmt++ - '0');
        if (*fmt == '.') {
            fmt++; prec = 0;
            if (*fmt == '*') { prec = va_arg(ap, int); fmt++; }
            while (isdigit(*fmt)) prec = prec * 10 + (*fmt++ - '0');
        }
        while (*fmt == 'l' || *fmt == 'z' || *fmt == 'h') {
            if (*fmt == 'z') lng = 2;
            else if (*fmt == 'l') lng++;
            fmt++;
        }
        char tmp[420];
        int len = 0;
        const char *s = tmp;
        switch (*fmt) {
        case 'c': tmp[0] = (char)va_arg(ap, int); len = 1; break;
        case 's':
            s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            len = (int)strlen(s);
            if (prec >= 0 && len > prec) len = prec;
            break;
        case 'd': case 'i': case 'u': case 'x': case 'X': case 'p': case 'o': {
            u64 v;
            int neg = 0, base = 10;
            if (*fmt == 'p') { v = (u64)va_arg(ap, void *); base = 16; }
            else if (*fmt == 'd' || *fmt == 'i') {
                i64 sv = lng >= 2 ? va_arg(ap, i64) : (lng == 1 && sizeof(long) == 8) ? va_arg(ap, long) : va_arg(ap, int);
                if (sv < 0) { neg = 1; v = (u64)-sv; } else v = (u64)sv;
            } else {
                v = lng >= 2 ? va_arg(ap, u64) : (lng == 1 && sizeof(long) == 8) ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
                if (*fmt == 'x' || *fmt == 'X') base = 16;
                if (*fmt == 'o') base = 8;
            }
            const char *dig = *fmt == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            char r[66];
            int k = 0;
            do { r[k++] = dig[v % base]; v /= base; } while (v);
            while (k < prec) r[k++] = '0';
            if (neg) tmp[len++] = '-'; else if (plus) tmp[len++] = '+';
            if (zero && !left) while (k + len < width) r[k++] = '0';
            while (k) tmp[len++] = r[--k];
            break;
        }
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': {
            double v = va_arg(ap, double);
            len = fmt_double(tmp, v, *fmt, prec, alt, plus, space);
            if (zero && !left && len < width && v == v && !(v > 1.7976931348623157e308 || v < -1.7976931348623157e308)) {
                /* zeros depois do sinal */
                int sg = (tmp[0] == '-' || tmp[0] == '+' || tmp[0] == ' ') ? 1 : 0, pad = width - len;
                for (int i = len - 1; i >= sg; i--) tmp[i + pad] = tmp[i];
                for (int i = 0; i < pad; i++) tmp[sg + i] = '0';
                len += pad;
            }
            break;
        }
        case '%': tmp[0] = '%'; len = 1; break;
        default: tmp[0] = '%'; tmp[1] = *fmt; len = 2; break;
        }
        if (!left) while (len < width--) out(buf, n, &pos, ' ');
        for (int i = 0; i < len; i++) out(buf, n, &pos, s[i]);
        if (left) while (len < width--) out(buf, n, &pos, ' ');
    }
    if (n) buf[pos < n ? pos : n - 1] = 0;
    return (int)pos;
}

int snprintf(char *buf, usize n, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

/* buffer circular do log, exibido pelo app Console */
#define KLOG_SIZE 32768
char klog_buf[KLOG_SIZE];
usize klog_len;

void bootlog_putc(char c);   /* fs/bootlog.c: cópia do log para o \EFI\mOS\boot.log (sem E/S aqui) */
static void klog_put(char c) {
    bootlog_putc(c);
    if (klog_len >= KLOG_SIZE - 1) {
        memmove(klog_buf, klog_buf + KLOG_SIZE / 2, KLOG_SIZE / 2);
        klog_len -= KLOG_SIZE / 2;
    }
    klog_buf[klog_len++] = c;
    klog_buf[klog_len] = 0;
}

void kprintf(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    u64 f = irq_save();
    for (char *p = buf; *p; p++) {
        if (*p == '\n') serial_putc('\r');
        serial_putc(*p);
        klog_put(*p);
    }
    irq_restore(f);
}

extern void panic_screen(const char *msg, int_frame_t *f);

void panic(const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    cli();
    kprintf("\n*** PANIC: %s\n", buf);
    panic_screen(buf, NULL);
    extern void bootlog_panic(void);
    bootlog_panic();                    /* depois da tela: se o disco travar, a mensagem já está visível */
    for (;;) hlt();
}
