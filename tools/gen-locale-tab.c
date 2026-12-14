/*
 * mOS — gera userland/libsystem/libc_locale_tab.inc: as convenções de cada locale UTF-8 (LC_NUMERIC, LC_MONETARY,
 * LC_TIME e LC_MESSAGES) que o libc_locale.c serve. Roda no macOS, que é o oráculo: os dados de lá vêm da árvore de
 * locales da BSD (share/{numericdef,monetdef,timedef,msgdef}, licença BSD), gerada do CLDR (licença Unicode). São
 * nomes de mês e de dia, formatos de data e separadores, não código. Do arquivo LC_TIME de cada locale vêm ainda o
 * date_fmt (%+ do strftime), os nomes alternativos de mês (%OB) e o am/pm/ampm_fmt crus (o nl_langinfo troca os
 * vazios pelos do "C"; o strftime não), que o nl_langinfo não mostra.
 *   clang -O1 -o /tmp/gen tools/gen-locale-tab.c && /tmp/gen > userland/libsystem/libc_locale_tab.inc
 * O teste tools/locale_hosttest.sh confere a tabela e a lógica de setlocale/newlocale contra o macOS.
 */
#include <dirent.h>
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void lit(const char *s) {
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '"' || *p == '\\') printf("\\%c", *p);
        else if (*p >= 0x20 && *p < 0x7f) putchar(*p);
        else printf("\\%03o", *p);
    }
    putchar('"');
}

static int cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void entry(const char *name, const char *loc, int bare) {
    if (!setlocale(LC_ALL, loc)) { fprintf(stderr, "sem %s\n", loc); exit(1); }
    struct lconv *l = localeconv();
    printf("    { ");
    lit(name);
    printf(", %d,\n      { ", bare);
    const char *s[10] = { l->decimal_point, l->thousands_sep, l->grouping, l->int_curr_symbol, l->currency_symbol,
                          l->mon_decimal_point, l->mon_thousands_sep, l->mon_grouping, l->positive_sign, l->negative_sign };
    for (int i = 0; i < 10; i++) { lit(s[i]); printf(i < 9 ? ", " : " },\n      { "); }
    const char c[14] = { l->int_frac_digits, l->frac_digits, l->p_cs_precedes, l->p_sep_by_space, l->n_cs_precedes,
                         l->n_sep_by_space, l->p_sign_posn, l->n_sign_posn, l->int_p_cs_precedes, l->int_n_cs_precedes,
                         l->int_p_sep_by_space, l->int_n_sep_by_space, l->int_p_sign_posn, l->int_n_sign_posn };
    for (int i = 0; i < 14; i++) printf("%d%s", c[i], i < 13 ? ", " : " },\n      {");
    for (int i = 1; i <= 57; i++) {
        printf(i % 4 == 1 ? "\n        " : " ");
        lit(nl_langinfo(i));
        printf(",");
    }
    /* o que o nl_langinfo não mostra e o strftime usa: date_fmt (%+) e alt_month (%OB), lidos do arquivo LC_TIME do
     * locale (58 linhas, na ordem do struct lc_time_T da BSD); o "C" é o do timelocal.c */
    const char *df = "%a %b %e %H:%M:%S %Z %Y", *alt[12];
    /* am, pm e ampm_fmt como estão no arquivo: vazios em muitos locales, e aí o nl_langinfo devolve os do "C" mas o
     * strftime escreve vazio */
    const char *am = nl_langinfo(AM_STR), *pm = nl_langinfo(PM_STR), *ampm = nl_langinfo(T_FMT_AMPM);
    static char linhas[58][256];
    for (int i = 0; i < 12; i++) alt[i] = nl_langinfo(MON_1 + i);
    if (strcmp(name, "C")) {
        char p[128];
        snprintf(p, sizeof p, "/usr/share/locale/%s/LC_TIME", loc);
        FILE *f = fopen(p, "r");
        int n = 0;
        if (f) {
            while (n < 58 && fgets(linhas[n], sizeof linhas[n], f)) { linhas[n][strcspn(linhas[n], "\n")] = 0; n++; }
            fclose(f);
        }
        /* confere o alinhamento com o nl_langinfo antes de confiar no arquivo */
        if (n != 58 || strcmp(linhas[12], nl_langinfo(MON_1)) || strcmp(linhas[40], nl_langinfo(D_T_FMT)) ||
            strcmp(linhas[56], nl_langinfo(D_MD_ORDER))) { fprintf(stderr, "LC_TIME de %s fora do esperado\n", loc); exit(1); }
        df = linhas[43];
        am = linhas[41]; pm = linhas[42]; ampm = linhas[57];
        for (int i = 0; i < 12; i++) alt[i] = linhas[44 + i];
    }
    printf(" },\n        ");
    lit(df);
    printf(", ");
    lit(am); printf(", "); lit(pm); printf(", "); lit(ampm);
    printf(", {");
    for (int i = 0; i < 12; i++) { printf(i % 4 == 0 ? "\n        " : " "); lit(alt[i]); printf(","); }
    printf(" } },\n");
}

int main(void) {
    char *names[512]; int n = 0;
    DIR *d = opendir("/usr/share/locale");
    if (!d) return 1;
    struct dirent *e;
    while ((e = readdir(d))) {
        size_t k = strlen(e->d_name);
        if (k < 7 || strcmp(e->d_name + k - 6, ".UTF-8") || !strcmp(e->d_name, "C.UTF-8")) continue;
        names[n++] = strndup(e->d_name, k - 6);
    }
    closedir(d);
    qsort(names, (size_t)n, sizeof *names, cmp);
    printf("/* Gerado por tools/gen-locale-tab.c no macOS (oráculo). Não edite à mão. %d locales + C. */\n", n);
    printf("static const cx_locdata_t cx_locdata[] = {\n");
    entry("C", "C", 1);
    for (int i = 0; i < n; i++) {
        char loc[64], bare[96];
        snprintf(loc, sizeof loc, "%s.UTF-8", names[i]);
        snprintf(bare, sizeof bare, "/usr/share/locale/%s/LC_CTYPE", names[i]);
        struct stat st;
        entry(names[i], loc, stat(bare, &st) == 0);
    }
    printf("};\n");
    return 0;
}
