/*
 * mOS — teste de host de userland/libsystem/libc_locale.c contra a libc do macOS (o oráculo).
 * As funções do mOS entram com prefixo mos_ (tools/locale_hosttest.sh); o cx_tsd do teste é uma tabela por thread.
 * Para cada nome (os 82 locales UTF-8, os sem sufixo, C/POSIX/C.UTF-8 e nomes inválidos) compara o retorno do
 * setlocale, todos os campos do localeconv e nl_langinfo(0..57); depois nomes compostos, as variáveis de ambiente,
 * newlocale/duplocale/uselocale/querylocale/localeconv_l/nl_langinfo_l, uselocale em outra thread e um sorteio de
 * setlocale por categoria.
 */
#include <dirent.h>
#include <errno.h>
#include <langinfo.h>
#include <locale.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xlocale.h>

char *mos_setlocale(int, const char *);
struct lconv *mos_localeconv(void);
char *mos_nl_langinfo(int);
void *mos_newlocale(int, const char *, void *);
void *mos_duplocale(void *);
int mos_freelocale(void *);
void *mos_uselocale(void *);
const char *mos_querylocale(int, void *);
struct lconv *mos_localeconv_l(void *);
char *mos_nl_langinfo_l(int, void *);

void **cx_tsd(void) { static __thread void *t[16]; return t; }

static long total, fails;
#define CK(cond, ...) do { total++; if (!(cond)) { fails++; if (fails < 50) { printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static int seq(const char *a, const char *b) { return (!a && !b) || (a && b && !strcmp(a, b)); }
#define S(x) ((x) ? (x) : "NULL")

static void cmp_lconv(const char *tag, struct lconv *a, struct lconv *b) {
    const char *sa[10] = { a->decimal_point, a->thousands_sep, a->grouping, a->int_curr_symbol, a->currency_symbol,
                           a->mon_decimal_point, a->mon_thousands_sep, a->mon_grouping, a->positive_sign, a->negative_sign };
    const char *sb[10] = { b->decimal_point, b->thousands_sep, b->grouping, b->int_curr_symbol, b->currency_symbol,
                           b->mon_decimal_point, b->mon_thousands_sep, b->mon_grouping, b->positive_sign, b->negative_sign };
    for (int i = 0; i < 10; i++) CK(seq(sa[i], sb[i]), "%s lconv campo %d: mos [%s] macOS [%s]", tag, i, S(sa[i]), S(sb[i]));
    const char *ca = &a->int_frac_digits, *cb = &b->int_frac_digits;
    for (int i = 0; i < 14; i++) CK(ca[i] == cb[i], "%s lconv char %d: mos %d macOS %d", tag, i, ca[i], cb[i]);
}

/* nome sem sufixo: o macOS usa outra codificação (ISO8859-1 etc.); só os campos ASCII são comparáveis */
static int ascii(const char *s) { for (; *s; s++) if ((unsigned char)*s >= 0x80) return 0; return 1; }

static void por_nome(const char *name) {
    errno = 0; char *ra = mos_setlocale(LC_ALL, name); char *rb = setlocale(LC_ALL, name);
    CK(seq(ra, rb), "setlocale(LC_ALL, \"%s\"): mos %s macOS %s", name, S(ra), S(rb));
    if (!ra || !rb) { mos_setlocale(LC_ALL, "C"); setlocale(LC_ALL, "C"); return; }
    int bare = !strchr(name, '.') && strcmp(name, "C") && strcmp(name, "POSIX");
    if (!bare) {
        cmp_lconv(name, mos_localeconv(), localeconv());
        for (int it = -1; it <= 60; it++) {
            const char *a = mos_nl_langinfo(it), *b = nl_langinfo(it);
            CK(seq(a, b), "%s nl_langinfo(%d): mos [%s] macOS [%s]", name, it, S(a), S(b));
        }
    } else {
        for (int it = 1; it <= 60; it++) {
            const char *a = mos_nl_langinfo(it), *b = nl_langinfo(it);
            if (ascii(b)) CK(seq(a, b), "%s nl_langinfo(%d): mos [%s] macOS [%s]", name, it, S(a), S(b));
        }
        CK(!strcmp(mos_nl_langinfo(CODESET), "UTF-8"), "%s CODESET do mOS deve ser UTF-8", name);
    }
}

static void *thr(void *arg) {
    (void)arg;
    void *de = mos_newlocale(LC_ALL_MASK, "de_DE.UTF-8", 0);
    mos_uselocale(de);
    int ok = !strcmp(mos_localeconv()->decimal_point, ",") && !strcmp(mos_nl_langinfo(MON_1), "Januar");
    mos_uselocale(LC_GLOBAL_LOCALE);
    mos_freelocale(de);
    return (void *)(long)ok;
}

static unsigned long long rng = 0x243F6A8885A308D3ull;
static unsigned long long rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

int main(void) {
    /* começo: "C" */
    CK(seq(mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0)), "nome inicial: mos %s macOS %s", mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0));
    cmp_lconv("inicial", mos_localeconv(), localeconv());

    /* todos os nomes */
    char *names[600]; int n = 0;
    DIR *d = opendir("/usr/share/locale"); struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        names[n++] = strdup(e->d_name);
        size_t k = strlen(e->d_name);
        if (k > 6 && !strcmp(e->d_name + k - 6, ".UTF-8")) names[n++] = strndup(e->d_name, k - 6);
    }
    closedir(d);
    static const char *extra[] = { "C", "POSIX", "C.UTF-8", "en_US.utf8", "en", "xx_YY.UTF-8", "UTF-8", "../C",
                                   "pt_BR.UTF-8pt_BR.UTF-8pt_BR.UTF-8pt", "pt_br.UTF-8", "pt_BR.UTF-8 ", 0 };
    for (int i = 0; extra[i]; i++) names[n++] = strdup(extra[i]);
    long fixo0 = total;
    for (int i = 0; i < n; i++) {
        size_t k = strlen(names[i]);
        /* outras codificações: o mOS recusa (só UTF-8); confere só que dá NULL */
        if (strchr(names[i], '.') && !(k > 6 && !strcmp(names[i] + k - 6, ".UTF-8")) && setlocale(LC_ALL, names[i])) {
            setlocale(LC_ALL, "C");
            CK(mos_setlocale(LC_ALL, names[i]) == 0, "%s: o mOS deve recusar outra codificação", names[i]);
            continue;
        }
        por_nome(names[i]);
    }
    long por_nomes = total - fixo0;

    /* composto */
    mos_setlocale(LC_ALL, "C"); setlocale(LC_ALL, "C");
    mos_setlocale(LC_CTYPE, "pt_BR.UTF-8"); setlocale(LC_CTYPE, "pt_BR.UTF-8");
    mos_setlocale(LC_TIME, "de_DE.UTF-8"); setlocale(LC_TIME, "de_DE.UTF-8");
    CK(seq(mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0)), "composto: mos %s macOS %s", mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0));
    static const char *comps[] = { "C/pt_BR.UTF-8/C/fr_FR.UTF-8/C/C", "C/pt_BR.UTF-8/C", "C/xx/C/C/C/C",
        "pt_BR.UTF-8/pt_BR.UTF-8/pt_BR.UTF-8/pt_BR.UTF-8/pt_BR.UTF-8/pt_BR.UTF-8", "C/C/C/C/C/C/C", "C//C", "C/",
        "/C", "de_DE.UTF-8/ja_JP.UTF-8", 0 };
    for (int i = 0; comps[i]; i++) {
        char *a = mos_setlocale(LC_ALL, comps[i]), *b = setlocale(LC_ALL, comps[i]);
        CK(seq(a, b), "setlocale(LC_ALL, \"%s\"): mos %s macOS %s", comps[i], S(a), S(b));
        CK(seq(mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0)), "depois de \"%s\": mos %s macOS %s", comps[i], mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0));
        cmp_lconv(comps[i], mos_localeconv(), localeconv());
    }
    CK(seq(mos_setlocale(LC_NUMERIC, "C/C/C/C/C/C"), setlocale(LC_NUMERIC, "C/C/C/C/C/C")), "categoria com composto");
    errno = 0; char *bad = mos_setlocale(99, "C"); int be = errno;
    CK(!bad && be == EINVAL, "categoria inválida: %s errno %d", S(bad), be);

    /* ambiente */
    struct { const char *all, *lang, *num, *tim; } envs[] = {
        { "", "fr_FR.UTF-8", "de_DE.UTF-8", 0 }, { "xx_YY", "fr_FR.UTF-8", 0, 0 }, { 0, 0, 0, 0 },
        { 0, "C", 0, "ja_JP.UTF-8" }, { "pt_BR.UTF-8", "fr_FR.UTF-8", "de_DE.UTF-8", 0 }, { 0, "", "", "" },
        { 0, "pt_BR", 0, 0 }, { 0, "en_US.utf8", 0, 0 }, { 0, "C.UTF-8", "pt_PT.UTF-8", 0 } };
    for (int i = 0; i < (int)(sizeof envs / sizeof envs[0]); i++) {
        mos_setlocale(LC_ALL, "C"); setlocale(LC_ALL, "C");
#define SETE(k, v) do { if (v) setenv(k, v, 1); else unsetenv(k); } while (0)
        SETE("LC_ALL", envs[i].all); SETE("LANG", envs[i].lang); SETE("LC_NUMERIC", envs[i].num); SETE("LC_TIME", envs[i].tim);
        char *a = mos_setlocale(LC_ALL, ""), *b = setlocale(LC_ALL, "");
        CK(seq(a, b), "ambiente %d: mos %s macOS %s", i, S(a), S(b));
        CK(seq(mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0)), "ambiente %d depois: mos %s macOS %s", i, mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0));
        a = mos_setlocale(LC_NUMERIC, ""); b = setlocale(LC_NUMERIC, "");
        CK(seq(a, b), "ambiente %d LC_NUMERIC: mos %s macOS %s", i, S(a), S(b));
        /* newlocale com "" segue o mesmo ambiente */
        void *ma = mos_newlocale(LC_ALL_MASK, "", 0); locale_t mb = newlocale(LC_ALL_MASK, "", 0);
        CK(!ma == !mb, "newlocale(\"\") ambiente %d: mos %p macOS %p", i, ma, (void *)mb);
        if (ma && mb) for (int bit = 0; bit < 6; bit++)
            CK(seq(mos_querylocale(1 << bit, ma), querylocale(1 << bit, mb)), "querylocale(%d) ambiente %d: mos %s macOS %s", 1 << bit, i, mos_querylocale(1 << bit, ma), querylocale(1 << bit, mb));
        if (ma) mos_freelocale(ma);
        if (mb) freelocale(mb);
    }
    unsetenv("LC_ALL"); unsetenv("LANG"); unsetenv("LC_NUMERIC"); unsetenv("LC_TIME");

    /* xlocale */
    mos_setlocale(LC_ALL, "pt_BR.UTF-8"); setlocale(LC_ALL, "pt_BR.UTF-8");
    {
        void *a = mos_newlocale(LC_NUMERIC_MASK, "de_DE.UTF-8", 0); locale_t b = newlocale(LC_NUMERIC_MASK, "de_DE.UTF-8", 0);
        for (int bit = 0; bit < 7; bit++)
            CK(seq(mos_querylocale(1 << bit, a), querylocale(1 << bit, b)), "querylocale(%d): mos %s macOS %s", 1 << bit, mos_querylocale(1 << bit, a), querylocale(1 << bit, b));
        CK(seq(mos_querylocale(0, a), querylocale(0, b)), "querylocale(0)");
        CK(seq(mos_querylocale(LC_ALL_MASK, a), querylocale(LC_ALL_MASK, b)), "querylocale(LC_ALL_MASK)");
        cmp_lconv("localeconv_l de", mos_localeconv_l(a), localeconv_l(b));
        cmp_lconv("localeconv_l NULL", mos_localeconv_l(0), localeconv_l(0));
        cmp_lconv("localeconv_l global", mos_localeconv_l(LC_GLOBAL_LOCALE), localeconv_l(LC_GLOBAL_LOCALE));
        for (int it = 0; it <= 57; it++) {
            CK(seq(mos_nl_langinfo_l(it, a), nl_langinfo_l(it, b)), "nl_langinfo_l(%d, de): mos [%s] macOS [%s]", it, mos_nl_langinfo_l(it, a), nl_langinfo_l(it, b));
            CK(seq(mos_nl_langinfo_l(it, 0), nl_langinfo_l(it, 0)), "nl_langinfo_l(%d, NULL): mos [%s] macOS [%s]", it, mos_nl_langinfo_l(it, 0), nl_langinfo_l(it, 0));
        }
        void *a2 = mos_newlocale(LC_TIME_MASK, "fr_FR.UTF-8", a); locale_t b2 = newlocale(LC_TIME_MASK, "fr_FR.UTF-8", b);
        for (int bit = 0; bit < 6; bit++)
            CK(seq(mos_querylocale(1 << bit, a2), querylocale(1 << bit, b2)), "newlocale com base, querylocale(%d)", 1 << bit);
        void *a3 = mos_newlocale(LC_ALL_MASK, "xx", 0); locale_t b3 = newlocale(LC_ALL_MASK, "xx", 0);
        CK(!a3 && !b3, "newlocale nome ruim");
        void *a4 = mos_newlocale(LC_ALL_MASK, 0, 0); locale_t b4 = newlocale(LC_ALL_MASK, 0, 0);
        CK(seq(mos_querylocale(LC_NUMERIC_MASK, a4), querylocale(LC_NUMERIC_MASK, b4)), "newlocale nome NULL");
        void *a5 = mos_newlocale(LC_TIME_MASK, "ja_JP.UTF-8", LC_GLOBAL_LOCALE); locale_t b5 = newlocale(LC_TIME_MASK, "ja_JP.UTF-8", LC_GLOBAL_LOCALE);
        for (int bit = 0; bit < 6; bit++)
            CK(seq(mos_querylocale(1 << bit, a5), querylocale(1 << bit, b5)), "newlocale base global, querylocale(%d): mos %s macOS %s", 1 << bit, mos_querylocale(1 << bit, a5), querylocale(1 << bit, b5));
        void *d1 = mos_duplocale(0); locale_t e1 = duplocale(0);
        CK(seq(mos_querylocale(LC_NUMERIC_MASK, d1), querylocale(LC_NUMERIC_MASK, e1)), "duplocale(NULL)");
        void *d2 = mos_duplocale(LC_GLOBAL_LOCALE); locale_t e2 = duplocale(LC_GLOBAL_LOCALE);
        CK(seq(mos_querylocale(LC_NUMERIC_MASK, d2), querylocale(LC_NUMERIC_MASK, e2)), "duplocale(global)");
        /* uselocale */
        CK(mos_uselocale(0) == LC_GLOBAL_LOCALE && uselocale(0) == LC_GLOBAL_LOCALE, "uselocale(NULL) no começo");
        void *pa = mos_uselocale(a2); locale_t pb = uselocale(b2);
        CK(pa == LC_GLOBAL_LOCALE && pb == LC_GLOBAL_LOCALE, "uselocale devolve o anterior");
        CK(mos_uselocale(0) == a2 && uselocale(0) == b2, "uselocale(NULL) devolve o atual");
        cmp_lconv("localeconv sob uselocale", mos_localeconv(), localeconv());
        for (int it = 0; it <= 57; it++)
            CK(seq(mos_nl_langinfo(it), nl_langinfo(it)), "nl_langinfo(%d) sob uselocale: mos [%s] macOS [%s]", it, mos_nl_langinfo(it), nl_langinfo(it));
        CK(seq(mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0)), "setlocale(NULL) sob uselocale é o global");
        CK(seq(mos_querylocale(LC_TIME_MASK, 0), querylocale(LC_TIME_MASK, 0)), "querylocale(NULL) sob uselocale: mos %s macOS %s", mos_querylocale(LC_TIME_MASK, 0), querylocale(LC_TIME_MASK, 0));
        pthread_t t; void *ok = 0;
        pthread_create(&t, 0, thr, 0); pthread_join(t, &ok);
        CK(ok != 0, "uselocale na outra thread");
        CK(mos_uselocale(0) == a2, "a outra thread não mexeu na desta");
        mos_uselocale(LC_GLOBAL_LOCALE); uselocale(LC_GLOBAL_LOCALE);
        CK(mos_uselocale(0) == LC_GLOBAL_LOCALE, "volta ao global");
        mos_freelocale(a2); freelocale(b2); mos_freelocale(a4); freelocale(b4); mos_freelocale(a5); freelocale(b5);
        mos_freelocale(d1); freelocale(e1); mos_freelocale(d2); freelocale(e2);
    }

    /* sorteio: setlocale por categoria com nomes válidos e inválidos */
    static const char *pool[] = { "C", "POSIX", "C.UTF-8", "pt_BR.UTF-8", "en_US.UTF-8", "de_DE.UTF-8", "ja_JP.UTF-8",
                                  "fr_CA.UTF-8", "ru_RU.UTF-8", "xx.UTF-8", "pt_BR", "zh_TW.UTF-8", "", 0 };
    int np = 0; while (pool[np]) np++;
    setenv("LANG", "es_ES.UTF-8", 1);
    long s0 = total;
    for (int it = 0; it < 30000; it++) {
        int cat = (int)(rnd() % 7);
        const char *nm = pool[rnd() % (unsigned)np];
        char *a = mos_setlocale(cat, nm), *b = setlocale(cat, nm);
        CK(seq(a, b), "sorteio %d: setlocale(%d, \"%s\"): mos %s macOS %s", it, cat, nm, S(a), S(b));
        CK(seq(mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0)), "sorteio %d: nome: mos %s macOS %s", it, mos_setlocale(LC_ALL, 0), setlocale(LC_ALL, 0));
        if (it % 16 == 0) cmp_lconv("sorteio", mos_localeconv(), localeconv());
        int li = (int)(rnd() % 58);
        if (li) CK(seq(mos_nl_langinfo(li), nl_langinfo(li)), "sorteio nl_langinfo(%d): mos [%s] macOS [%s]", li, mos_nl_langinfo(li), nl_langinfo(li));
    }
    printf("locale_hosttest: %ld/%ld ok (%d nomes: %ld; sorteio: %ld)\n", total - fails, total, n, por_nomes, total - s0);
    return fails ? 1 : 0;
}
