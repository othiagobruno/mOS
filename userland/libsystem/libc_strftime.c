/*
 * mOS libSystem — strftime, strftime_l, wcsftime e wcsftime_l com o LC_TIME do locale (frente runtime C).
 *
 * Segue o strftime da BSD que a libc do macOS usa (stdtime/FreeBSD/strftime.c), conferido contra ela por
 * tools/strftime_hosttest.sh: todas as conversões do POSIX e as da BSD (%C %D %e %G %g %h %k %l %n %R %r %s %t %u
 * %V %v %+), os modificadores %E e %O (só o %OB muda: o nome alternativo do mês, que em russo, polonês, grego... é o
 * nominativo), os de preenchimento '-', '_' e '0', o "?" para dia da semana ou mês fora da faixa, o caractere
 * desconhecido escrito sem o '%', e o 0 de retorno quando o resultado não cabe (com o NUL). Os nomes, o %c/%x/%X/%r,
 * o AM/PM e o %+ vêm do locale da thread (libc_locale.c, dados do macOS em libc_locale_tab.inc); o strftime_l troca
 * o locale da thread durante a chamada. Antes (libc.c) só havia uma dúzia de conversões, sempre em inglês, e o
 * resultado cortado voltava com o tamanho em vez de 0.
 *
 * %Z usa o tm_zone (ou o tzname, se ele for NULL); %z o fuso do processo (UTC no mOS), não o tm_gmtoff, e %s passa
 * por mktime, como no macOS.
 */
#include "sys.h"

typedef struct { int sec, min, hour, mday, mon, year, wday, yday, isdst; long gmtoff; const char *zone; } mac_tm_t;

char *nl_langinfo(int item);
const char *cx_locale_date_fmt(void);
const char *cx_locale_alt_month(int m);
const char *cx_locale_ampm(int i);       /* 0 am, 1 pm, 2 ampm_fmt, como no LC_TIME (o nl_langinfo troca os vazios) */
void *cx_locale_push(void *l);
void cx_locale_pop(void *prev);
long mktime(mac_tm_t *tm);
extern char *tzname[2];
void *malloc(size_t n);
void free(void *p);

/* nl_item do macOS */
enum { D_T_FMT = 1, D_FMT = 2, T_FMT = 3, T_FMT_AMPM = 4, AM_STR = 5, PM_STR = 6, DAY_1 = 7, ABDAY_1 = 14,
       MON_1 = 21, ABMON_1 = 33 };

#define TM_YEAR_BASE 1900
enum { PAD_DEFAULT, PAD_LESS, PAD_SPACE, PAD_ZERO };
/* tabela fmt_padding da BSD: { padrão, '-', '_', '0' } */
enum { PF_2Z, PF_2S, PF_3, PF_4 };
static const char pad_w[4] = { 2, 2, 3, 4 };
static const char pad_z[4] = { 1, 0, 1, 1 };     /* o padrão de cada um: zero ou espaço */

typedef struct { char *p, *lim; } out_t;

static void add(out_t *o, const char *s) {
    while (o->p < o->lim && (*o->p = *s++)) o->p++;
}

/* o _conv da BSD: sprintf(n, fmt_padding[k][pad]) */
static void conv(out_t *o, int n, int k, int pad) {
    char b[24], t[16];
    int w = pad == PAD_LESS ? 0 : pad_w[k];
    int z = pad == PAD_ZERO || (pad == PAD_DEFAULT && pad_z[k]);
    unsigned u = n < 0 ? 0u - (unsigned)n : (unsigned)n;
    int nd = 0;
    do { t[nd++] = (char)('0' + u % 10); u /= 10; } while (u);
    int len = nd + (n < 0), i = 0;
    if (!z) while (len < w) { b[i++] = ' '; len++; }
    if (n < 0) b[i++] = '-';
    if (z) while (len < w) { b[i++] = '0'; len++; }
    while (nd) b[i++] = t[--nd];
    b[i] = 0;
    add(o, b);
}

/* o _yconv da BSD: ano = a + b, sem estouro; convert_top é o século, convert_yy os dois últimos dígitos */
static void yconv(out_t *o, int a, int b, int top, int yy, int pad) {
    const int DIVISOR = 100;
    int lead, trail;
    trail = a % DIVISOR + b % DIVISOR;
    lead = a / DIVISOR + b / DIVISOR + trail / DIVISOR;
    trail %= DIVISOR;
    if (trail < 0 && lead > 0) { trail += DIVISOR; --lead; }
    else if (lead < 0 && trail > 0) { trail -= DIVISOR; ++lead; }
    /* como no macOS, os modificadores '-', '_' e '0' não mexem no ano (o %02d é fixo) */
    (void)pad;
    if (top) {
        if (lead == 0 && trail < 0) add(o, "-0");
        else conv(o, lead, PF_2Z, PAD_DEFAULT);
    }
    if (yy) conv(o, trail < 0 ? -trail : trail, PF_2Z, PAD_DEFAULT);
}

static int isleap_sum(int a, int b) {
    /* isleap(a + b) sem estouro, como a BSD */
    int y = a % 400 + b % 400;
    if (y < 0) y += 400;
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static void fmt(out_t *o, const char *f, const mac_tm_t *t);

static void fmt_one(out_t *o, const char **pf, const mac_tm_t *t) {
    const char *f = *pf;
    int pad = PAD_DEFAULT, alt_o = 0;
label:
    switch (*++f) {
    case '\0':
        --f;
        break;
    case 'A':
        add(o, t->wday < 0 || t->wday >= 7 ? "?" : nl_langinfo(DAY_1 + t->wday));
        *pf = f;
        return;
    case 'a':
        add(o, t->wday < 0 || t->wday >= 7 ? "?" : nl_langinfo(ABDAY_1 + t->wday));
        *pf = f;
        return;
    case 'B':
        add(o, t->mon < 0 || t->mon >= 12 ? "?" : alt_o ? cx_locale_alt_month(t->mon) : nl_langinfo(MON_1 + t->mon));
        *pf = f;
        return;
    case 'b':
    case 'h':
        add(o, t->mon < 0 || t->mon >= 12 ? "?" : nl_langinfo(ABMON_1 + t->mon));
        *pf = f;
        return;
    case 'C':
        yconv(o, t->year, TM_YEAR_BASE, 1, 0, pad);
        *pf = f;
        return;
    case 'c':
        fmt(o, nl_langinfo(D_T_FMT), t);
        *pf = f;
        return;
    case 'D':
        fmt(o, "%m/%d/%y", t);
        *pf = f;
        return;
    case 'd':
        conv(o, t->mday, PF_2Z, pad);
        *pf = f;
        return;
    case 'E':
    case 'O':
        /* modificadores do C99: só o %OB muda alguma coisa */
        if (*f == 'O') alt_o++;
        goto label;
    case 'e':
        conv(o, t->mday, PF_2S, pad);
        *pf = f;
        return;
    case 'F':
        fmt(o, "%Y-%m-%d", t);
        *pf = f;
        return;
    case 'H':
        conv(o, t->hour, PF_2Z, pad);
        *pf = f;
        return;
    case 'I':
        conv(o, t->hour % 12 ? t->hour % 12 : 12, PF_2Z, pad);
        *pf = f;
        return;
    case 'j':
        conv(o, t->yday + 1, PF_3, pad);
        *pf = f;
        return;
    case 'k':
        conv(o, t->hour, PF_2S, pad);
        *pf = f;
        return;
    case 'l':
        conv(o, t->hour % 12 ? t->hour % 12 : 12, PF_2S, pad);
        *pf = f;
        return;
    case 'M':
        conv(o, t->min, PF_2Z, pad);
        *pf = f;
        return;
    case 'm':
        conv(o, t->mon + 1, PF_2Z, pad);
        *pf = f;
        return;
    case 'n':
        add(o, "\n");
        *pf = f;
        return;
    case 'p':
        add(o, cx_locale_ampm(t->hour >= 12));
        *pf = f;
        return;
    case 'R':
        fmt(o, "%H:%M", t);
        *pf = f;
        return;
    case 'r':
        fmt(o, cx_locale_ampm(2), t);
        *pf = f;
        return;
    case 'S':
        conv(o, t->sec, PF_2Z, pad);
        *pf = f;
        return;
    case 's': {
        mac_tm_t c = *t;
        long v = mktime(&c);
        char b[24], r[24];
        int n = 0, i = 0;
        unsigned long u = v < 0 ? 0ul - (unsigned long)v : (unsigned long)v;
        do { r[n++] = (char)('0' + u % 10); u /= 10; } while (u);
        if (v < 0) b[i++] = '-';
        while (n) b[i++] = r[--n];
        b[i] = 0;
        add(o, b);
        *pf = f;
        return;
    }
    case 'T':
        fmt(o, "%H:%M:%S", t);
        *pf = f;
        return;
    case 't':
        add(o, "\t");
        *pf = f;
        return;
    case 'U':
        conv(o, (t->yday + 7 - t->wday) / 7, PF_2Z, pad);
        *pf = f;
        return;
    case 'u':
        conv(o, t->wday == 0 ? 7 : t->wday, PF_2Z, PAD_LESS);
        *pf = f;
        return;
    case 'V':
    case 'G':
    case 'g': {
        /* semana ISO 8601, como a BSD */
        int year = t->year, base = TM_YEAR_BASE, yday = t->yday, wday = t->wday, w;
        for (;;) {
            int len = isleap_sum(year, base) ? 366 : 365;
            int bot = ((yday + 11 - wday) % 7) - 3;
            int top = bot - (len % 7);
            if (top < -3) top += 7;
            top += len;
            if (yday >= top) { ++base; w = 1; break; }
            if (yday >= bot) { w = 1 + ((yday - bot) / 7); break; }
            --base;
            yday += isleap_sum(year, base) ? 366 : 365;
        }
        if (*f == 'V') conv(o, w, PF_2Z, pad);
        else if (*f == 'g') yconv(o, year, base, 0, 1, pad);
        else yconv(o, year, base, 1, 1, pad);
        *pf = f;
        return;
    }
    case 'v':
        fmt(o, "%e-%b-%Y", t);
        *pf = f;
        return;
    case 'W':
        conv(o, (t->yday + 7 - (t->wday ? t->wday - 1 : 6)) / 7, PF_2Z, pad);
        *pf = f;
        return;
    case 'w':
        conv(o, t->wday, PF_2Z, PAD_LESS);
        *pf = f;
        return;
    case 'X':
        fmt(o, nl_langinfo(T_FMT), t);
        *pf = f;
        return;
    case 'x':
        fmt(o, nl_langinfo(D_FMT), t);
        *pf = f;
        return;
    case 'y':
        yconv(o, t->year, TM_YEAR_BASE, 0, 1, pad);
        *pf = f;
        return;
    case 'Y':
        yconv(o, t->year, TM_YEAR_BASE, 1, 1, pad);
        *pf = f;
        return;
    case 'Z':
        if (t->zone) add(o, t->zone);
        else if (t->isdst >= 0) add(o, tzname[t->isdst != 0]);
        *pf = f;
        return;
    case 'z': {
        if (t->isdst < 0) { *pf = f; return; }
        /* como no macOS, o deslocamento vem do fuso do processo (timezone/altzone do tzset), não do tm_gmtoff; o
         * mOS só tem UTC (localtime = gmtime), então é sempre +0000 */
        long diff = 0;
        if (diff < 0) { add(o, "-"); diff = -diff; } else add(o, "+");
        diff /= 60;
        diff = (diff / 60) * 100 + (diff % 60);
        conv(o, (int)diff, PF_4, pad);
        *pf = f;
        return;
    }
    case '+':
        fmt(o, cx_locale_date_fmt(), t);
        *pf = f;
        return;
    case '-':
        if (pad != PAD_DEFAULT) break;
        pad = PAD_LESS;
        goto label;
    case '_':
        if (pad != PAD_DEFAULT) break;
        pad = PAD_SPACE;
        goto label;
    case '0':
        if (pad != PAD_DEFAULT) break;
        pad = PAD_ZERO;
        goto label;
    case '%':
    default:
        break;
    }
    /* caractere desconhecido (ou '%'): sai ele mesmo, sem o '%' */
    if (o->p < o->lim) *o->p++ = *f;
    *pf = f;
}

static void fmt(out_t *o, const char *f, const mac_tm_t *t) {
    for (; *f; ++f) {
        if (*f == '%') { fmt_one(o, &f, t); continue; }
        if (o->p == o->lim) break;
        *o->p++ = *f;
    }
}

size_t strftime(char *s, size_t max, const char *f, const mac_tm_t *t) {
    if (!max) return 0;
    out_t o = { s, s + max };
    fmt(&o, f, t);
    if (o.p == o.lim) return 0;
    *o.p = 0;
    return (size_t)(o.p - s);
}

size_t strftime_l(char *s, size_t max, const char *f, const mac_tm_t *t, void *loc) {
    void *prev = cx_locale_push(loc);
    size_t r = strftime(s, max, f, t);
    cx_locale_pop(prev);
    return r;
}

/* ---------------------------------------------------------------- wcsftime: como o macOS, o formato vira multibyte,
 * passa pelo strftime e o resultado volta a largo; 0 se não couber (o multibyte em max bytes, com o NUL) */
size_t wcstombs(char *d, const int *s, size_t n);
size_t mbstowcs(int *d, const char *s, size_t n);

size_t wcsftime(int *ws, size_t max, const int *wf, const mac_tm_t *t) {
    size_t fl = 0;
    while (wf[fl]) fl++;
    size_t cap = fl * 4 + 1;
    char *f = malloc(cap);
    if (!f) return 0;
    if (wcstombs(f, wf, cap) == (size_t)-1) { free(f); return 0; }
    /* como no macOS, o resultado multibyte tem de caber em max bytes (com o NUL): um texto não ASCII de menos de
     * max caracteres largos pode dar 0 */
    size_t bcap = max ? max : 1;
    char *b = malloc(bcap);
    if (!b) { free(f); return 0; }
    size_t n = strftime(b, bcap, f, t);
    free(f);
    if (!n) b[0] = 0;                   /* vazio de verdade, ou não coube nem em bytes: dá 0 abaixo se max for pequeno */
    size_t w = mbstowcs(0, b, 0);
    if (w == (size_t)-1 || w >= max) { free(b); return 0; }
    mbstowcs(ws, b, max);
    free(b);
    return w;
}

size_t wcsftime_l(int *ws, size_t max, const int *wf, const mac_tm_t *t, void *loc) {
    void *prev = cx_locale_push(loc);
    size_t r = wcsftime(ws, max, wf, t);
    cx_locale_pop(prev);
    return r;
}
