/*
 * mOS libSystem — locale de verdade (frente runtime C): setlocale por categoria, localeconv, nl_langinfo e os objetos
 * do xlocale (newlocale/duplocale/freelocale/uselocale/querylocale, localeconv_l, nl_langinfo_l).
 *
 * Antes: setlocale ignorava a categoria e começava em "pt_BR.UTF-8" (o macOS começa em "C"), localeconv() já vinha
 * com a vírgula decimal sem ninguém ter chamado setlocale (e uma biblioteca que troca o '.' pelo decimal_point antes
 * do strtod lia "1.5" como 1), newlocale aceitava qualquer nome e devolvia sempre o mesmo objeto, uselocale não fazia
 * nada e nl_langinfo tinha os textos do "C" em inglês para todo locale.
 *
 * Os dados (separadores, moeda, nomes de mês e de dia, formatos de data, sim/não) são os dos 82 locales UTF-8 do
 * macOS, em libc_locale_tab.inc (gerado por tools/gen-locale-tab.c). O comportamento segue a libc do macOS, conferido
 * por tools/locale_hosttest.sh:
 *   - o processo começa em "C"; setlocale(cat, "") lê LC_ALL, depois LC_<categoria>, depois LANG (vazio não conta);
 *   - nomes aceitos: "C", "POSIX", "C.UTF-8", "ll_CC.UTF-8" e "ll_CC" quando o macOS tem o diretório sem codificação;
 *     nome desconhecido (ou ".utf8", "en", outra codificação) devolve NULL e não muda nada;
 *   - setlocale(LC_ALL, NULL) com categorias diferentes dá "COLLATE/CTYPE/MONETARY/NUMERIC/TIME/MESSAGES", e esse
 *     texto é aceito de volta (com menos de seis partes a última se repete);
 *   - uselocale por thread (slot 10 do TSD, o __PTK_LIBC_LOCALE_KEY do macOS); localeconv/nl_langinfo seguem o locale
 *     da thread; o argumento NULL de localeconv_l/nl_langinfo_l é o "C" e o de querylocale é o locale da thread.
 * Diferenças assumidas: o mOS só tem UTF-8, então "pt_BR" sem sufixo decodifica UTF-8 (no macOS é ISO8859-1) e
 * CODESET dele é "UTF-8"; outras codificações ("pt_BR.ISO8859-1") são recusadas. No "C", CODESET é "US-ASCII", como
 * no macOS. O printf/scanf/strtod (stdio.c, strtod_musl.c) usam o LC_NUMERIC da thread e o strftime
 * (libc_strftime.c) o LC_TIME; as variantes _l passam por cx_locale_push/cx_locale_pop.
 */
#include "sys.h"

void *malloc(size_t n);
void free(void *p);
char *getenv(const char *name);
void **cx_tsd(void);

#define L_EINVAL 22
#define L_ENOENT 2
#define L_ENOMEM 12

/* LC_* do macOS: LC_ALL 0, COLLATE 1, CTYPE 2, MONETARY 3, NUMERIC 4, TIME 5, MESSAGES 6 */
enum { C_ALL, C_COLLATE, C_CTYPE, C_MONETARY, C_NUMERIC, C_TIME, C_MESSAGES, C_N };
/* LC_*_MASK: bit 0 COLLATE, 1 CTYPE, 2 MESSAGES, 3 MONETARY, 4 NUMERIC, 5 TIME */
static const int mask_cat[6] = { C_COLLATE, C_CTYPE, C_MESSAGES, C_MONETARY, C_NUMERIC, C_TIME };
static const char *const cat_env[C_N] = { "LC_ALL", "LC_COLLATE", "LC_CTYPE", "LC_MONETARY", "LC_NUMERIC", "LC_TIME",
                                          "LC_MESSAGES" };

typedef struct {
    const char *name;
    int bare;                   /* o macOS aceita o nome sem ".UTF-8" */
    const char *s[10];          /* decimal_point ... negative_sign, na ordem do struct lconv */
    char c[14];                 /* int_frac_digits ... int_n_sign_posn */
    const char *li[57];         /* nl_langinfo(1..57) */
    const char *date_fmt;       /* %+ do strftime */
    const char *am, *pm, *ampm; /* %p e %r do strftime, crus (podem ser vazios; o nl_langinfo dá os do "C") */
    const char *alt_month[12];  /* %OB do strftime */
} cx_locdata_t;

#include "libc_locale_tab.inc"

#define NLOC ((int)(sizeof cx_locdata / sizeof cx_locdata[0]))
#define NAME_MAX_ 32            /* o ENCODING_LEN + nome do macOS: nome maior que isto não existe */

/* struct lconv do macOS (x86_64 e arm64): 10 ponteiros e 14 char */
typedef struct {
    char *decimal_point, *thousands_sep, *grouping, *int_curr_symbol, *currency_symbol, *mon_decimal_point,
         *mon_thousands_sep, *mon_grouping, *positive_sign, *negative_sign;
    char int_frac_digits, frac_digits, p_cs_precedes, p_sep_by_space, n_cs_precedes, n_sep_by_space,
         p_sign_posn, n_sign_posn, int_p_cs_precedes, int_n_cs_precedes, int_p_sep_by_space,
         int_n_sep_by_space, int_p_sign_posn, int_n_sign_posn;
} mac_lconv_t;

typedef struct cx_locale {
    const cx_locdata_t *d[C_N];     /* dados por categoria (d[0] sem uso) */
    char name[C_N][NAME_MAX_];      /* nome por categoria, como o usuário escreveu */
    mac_lconv_t lc;                 /* localeconv deste objeto */
    char crncy[40];                 /* CRNCYSTR */
    char all[C_N * NAME_MAX_];      /* setlocale(LC_ALL, NULL) */
} cx_locale_t;

static cx_locale_t g_loc;           /* o global (setlocale) */
static cx_locale_t c_loc;           /* o "C" fixo: NULL em localeconv_l/nl_langinfo_l/duplocale */
static int inited;
#define LC_GLOBAL ((cx_locale_t *)-1L)
#define TSD_LOCALE 10               /* __PTK_LIBC_LOCALE_KEY */

static size_t l_strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static int l_streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void l_strcpy(char *d, const char *s) { while ((*d++ = *s++)) {} }

static void rebuild(cx_locale_t *L) {
    const cx_locdata_t *n = L->d[C_NUMERIC], *m = L->d[C_MONETARY];
    L->lc.decimal_point = (char *)n->s[0];
    L->lc.thousands_sep = (char *)n->s[1];
    L->lc.grouping = (char *)n->s[2];
    L->lc.int_curr_symbol = (char *)m->s[3];
    L->lc.currency_symbol = (char *)m->s[4];
    L->lc.mon_decimal_point = (char *)m->s[5];
    L->lc.mon_thousands_sep = (char *)m->s[6];
    L->lc.mon_grouping = (char *)m->s[7];
    L->lc.positive_sign = (char *)m->s[8];
    L->lc.negative_sign = (char *)m->s[9];
    char *c = &L->lc.int_frac_digits;
    for (int i = 0; i < 14; i++) c[i] = m->c[i];
}

static void set_cat(cx_locale_t *L, int cat, const cx_locdata_t *d, const char *name) {
    L->d[cat] = d;
    l_strcpy(L->name[cat], name);
}

static void init_c(cx_locale_t *L) {
    for (int c = 1; c < C_N; c++) set_cat(L, c, &cx_locdata[0], "C");
    rebuild(L);
}
static void ensure(void) {
    if (inited) return;
    init_c(&g_loc);
    init_c(&c_loc);
    inited = 1;
}

static int l_lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int l_strieq(const char *a, const char *b) {
    while (*a && l_lower((unsigned char)*a) == l_lower((unsigned char)*b)) { a++; b++; }
    return !*a && !*b;
}

/* nome -> dados; NULL se o macOS não tem esse locale (ou se é outra codificação que não UTF-8). Como lá os locales
 * são diretórios num volume que não diferencia caixa, "pt_br.utf-8" vale; "C" e "POSIX" só assim, em maiúsculas. */
static const cx_locdata_t *lookup(const char *name) {
    size_t n = l_strlen(name);
    if (!n || n >= NAME_MAX_) return 0;
    for (size_t i = 0; i < n; i++) if (name[i] == '/') return 0;
    if (l_streq(name, "C") || l_streq(name, "POSIX")) return &cx_locdata[0];
    char base[NAME_MAX_];
    size_t k = 0;
    while (k < n && name[k] != '.') { base[k] = (char)l_lower((unsigned char)name[k]); k++; }
    base[k] = 0;
    int bare = k == n;
    if (!bare && !l_strieq(name + k, ".UTF-8")) return 0;
    if (name[0] == 'C' && k == 1) return bare ? 0 : &cx_locdata[0];   /* "C.UTF-8" (o "c.utf-8" o macOS recusa) */
    /* busca binária sem caixa: a tabela vem em ordem de strcmp, e sem caixa a ordem dos nomes ll_CC é a mesma */
    int lo = 1, hi = NLOC - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        const char *a = cx_locdata[mid].name, *b = base;
        while (*a && l_lower((unsigned char)*a) == *b) { a++; b++; }
        int c = (unsigned char)*b - l_lower((unsigned char)*a);
        if (!c) return bare && !cx_locdata[mid].bare ? 0 : &cx_locdata[mid];
        if (c < 0) hi = mid - 1; else lo = mid + 1;
    }
    return 0;
}

/* nome efetivo de setlocale(cat, ""): LC_ALL, depois LC_<cat>, depois LANG; vazio não conta; nada = "C" */
static const char *env_name(int cat) {
    const char *v = getenv("LC_ALL");
    if (!v || !*v) v = getenv(cat_env[cat]);
    if (!v || !*v) v = getenv("LANG");
    if (!v || !*v) v = "C";
    return v;
}

static const char *all_name(cx_locale_t *L) {
    int same = 1;
    for (int c = 2; c < C_N; c++) if (!l_streq(L->name[c], L->name[1])) same = 0;
    if (same) return L->name[1];
    char *o = L->all;
    for (int c = 1; c < C_N; c++) {
        if (c > 1) *o++ = '/';
        for (const char *p = L->name[c]; *p; ) *o++ = *p++;
    }
    *o = 0;
    return L->all;
}

static cx_locale_t *cur(void) {
    ensure();
    cx_locale_t *t = (cx_locale_t *)cx_tsd()[TSD_LOCALE];
    return t ? t : &g_loc;
}

/* aplica nomes por categoria (todos ou nada); names[c] para c em 1..6, 0 = não mexe */
static int apply(cx_locale_t *L, const char *names[C_N]) {
    const cx_locdata_t *d[C_N];
    for (int c = 1; c < C_N; c++) {
        if (!names[c]) continue;
        d[c] = lookup(names[c]);
        if (!d[c]) return -1;
    }
    for (int c = 1; c < C_N; c++) if (names[c]) set_cat(L, c, d[c], names[c]);
    rebuild(L);
    return 0;
}

/* ---------------------------------------------------------------- setlocale / localeconv / nl_langinfo */
char *setlocale(int cat, const char *loc) {
    ensure();
    if (cat < 0 || cat >= C_N) { cx_errno = L_EINVAL; return 0; }
    if (!loc) return (char *)(cat == C_ALL ? all_name(&g_loc) : g_loc.name[cat]);
    const char *names[C_N] = { 0 };
    char parts[C_N][NAME_MAX_];
    if (!*loc) {
        for (int c = 1; c < C_N; c++) if (cat == C_ALL || cat == c) names[c] = env_name(c);
        for (int c = 1; c < C_N; c++) if (names[c] && l_strlen(names[c]) >= NAME_MAX_) { cx_errno = L_ENOENT; return 0; }
    } else {
        int slash = 0;
        for (const char *p = loc; *p; p++) if (*p == '/') slash = 1;
        if (slash && cat == C_ALL) {
            /* "a/b/c/d/e/f": uma parte por categoria; faltando, a última se repete */
            const char *p = loc; int c = 1;
            while (c < C_N && *p) {
                size_t k = 0;
                while (p[k] && p[k] != '/') k++;
                if (!k || k >= NAME_MAX_) { cx_errno = L_ENOENT; return 0; }
                for (size_t i = 0; i < k; i++) parts[c][i] = p[i];
                parts[c][k] = 0;
                names[c] = parts[c];
                c++;
                p += k;
                if (*p == '/') { p++; if (!*p && c < C_N) { cx_errno = L_ENOENT; return 0; } }
            }
            /* mais de seis partes: o macOS ignora o resto */
            for (; c < C_N; c++) names[c] = names[c - 1];
        } else {
            for (int c = 1; c < C_N; c++) if (cat == C_ALL || cat == c) names[c] = loc;
        }
    }
    if (apply(&g_loc, names) < 0) { cx_errno = L_ENOENT; return 0; }
    return (char *)(cat == C_ALL ? all_name(&g_loc) : g_loc.name[cat]);
}

static mac_lconv_t *lconv_of(cx_locale_t *L) { return &L->lc; }
mac_lconv_t *localeconv(void) { return lconv_of(cur()); }

/* nl_item do macOS: CODESET 0, 1..49 LC_TIME (D_T_FMT ... ALT_DIGITS), RADIXCHAR 50 e THOUSEP 51 (LC_NUMERIC),
 * YESEXPR 52, NOEXPR 53, YESSTR 54, NOSTR 55 (LC_MESSAGES), CRNCYSTR 56 (LC_MONETARY), D_MD_ORDER 57 (LC_TIME) */
static char *langinfo_of(cx_locale_t *L, int item) {
    if (item == 0) {
        /* como o macOS: a codificação como foi escrita no nome ("pt_BR.utf-8" dá "utf-8"); "C"/"POSIX", US-ASCII.
         * Sem sufixo o mOS decodifica UTF-8 (o macOS usaria a ISO8859 do diretório) e diz isso */
        const char *n = L->name[C_CTYPE];
        if (l_streq(n, "C") || l_streq(n, "POSIX")) return "US-ASCII";
        while (*n && *n != '.') n++;
        return *n ? (char *)n + 1 : "UTF-8";
    }
    if (item < 1 || item > 57) return "";
    int cat = item <= 49 || item == 57 ? C_TIME : item <= 51 ? C_NUMERIC : item <= 55 ? C_MESSAGES : C_MONETARY;
    if (item == 56) {
        /* como o nl_langinfo da BSD: sinal + símbolo ("-R$" antes, "+€" depois, "." no lugar da vírgula), só quando
         * p_cs_precedes == n_cs_precedes; senão vazio */
        const cx_locdata_t *m = L->d[C_MONETARY];
        const char *sym = m->s[4];
        char p = m->c[2], psn = 0;
        if (!*sym || p != m->c[4]) return "";
        if (p == 127) { if (l_streq(sym, m->s[5])) psn = '.'; }
        else psn = p ? '-' : '+';
        if (!psn) return "";
        size_t k = l_strlen(sym);
        if (k > sizeof L->crncy - 2) k = sizeof L->crncy - 2;
        L->crncy[0] = psn;
        for (size_t i = 0; i < k; i++) L->crncy[1 + i] = sym[i];
        L->crncy[1 + k] = 0;
        return L->crncy;
    }
    return (char *)L->d[cat]->li[item - 1];
}
char *nl_langinfo(int item) { return langinfo_of(cur(), item); }

/* ---------------------------------------------------------------- xlocale */
static cx_locale_t *norm(cx_locale_t *l, int null_is_c) {
    ensure();
    if (l == LC_GLOBAL) return &g_loc;
    if (!l) return null_is_c ? &c_loc : cur();
    return l;
}

cx_locale_t *newlocale(int mask, const char *name, cx_locale_t *base) {
    ensure();
    cx_locale_t *L = malloc(sizeof *L);
    if (!L) { cx_errno = L_ENOMEM; return 0; }
    /* base NULL: o macOS parte do locale atual da thread (não do "C") */
    cx_locale_t *from = base == LC_GLOBAL ? &g_loc : base ? base : cur();
    for (int c = 1; c < C_N; c++) set_cat(L, c, from->d[c], from->name[c]);
    const char *names[C_N] = { 0 };
    if (!name) name = "C";
    for (int b = 0; b < 6; b++) {
        if (!(mask & (1 << b))) continue;
        int c = mask_cat[b];
        names[c] = *name ? name : env_name(c);
        if (l_strlen(names[c]) >= NAME_MAX_) { free(L); cx_errno = L_ENOENT; return 0; }
    }
    if (apply(L, names) < 0) { free(L); cx_errno = L_ENOENT; return 0; }
    /* como o macOS: "POSIX"/"C.UTF-8" só ficam com o nome em COLLATE e CTYPE; nas outras categorias viram "C" */
    for (int c = 1; c < C_N; c++)
        if (names[c] && c != C_COLLATE && c != C_CTYPE && L->d[c] == &cx_locdata[0]) l_strcpy(L->name[c], "C");
    /* o base não é liberado: se o chamador ainda der freelocale nele, liberar aqui viraria free duplo */
    return L;
}
cx_locale_t *duplocale(cx_locale_t *l) {
    cx_locale_t *from = norm(l, 0);              /* NULL = o locale atual da thread, como no macOS */
    cx_locale_t *L = malloc(sizeof *L);
    if (!L) { cx_errno = L_ENOMEM; return 0; }
    for (int c = 1; c < C_N; c++) set_cat(L, c, from->d[c], from->name[c]);
    rebuild(L);
    return L;
}
int freelocale(cx_locale_t *l) {
    if (!l || l == LC_GLOBAL || l == &g_loc || l == &c_loc) { cx_errno = L_EINVAL; return -1; }
    void **tsd = cx_tsd();
    if (tsd[TSD_LOCALE] == l) tsd[TSD_LOCALE] = 0;
    free(l);
    return 0;
}
cx_locale_t *uselocale(cx_locale_t *l) {
    ensure();
    void **tsd = cx_tsd();
    cx_locale_t *prev = tsd[TSD_LOCALE] ? (cx_locale_t *)tsd[TSD_LOCALE] : LC_GLOBAL;
    if (l) tsd[TSD_LOCALE] = l == LC_GLOBAL ? 0 : l;
    return prev;
}
const char *querylocale(int mask, cx_locale_t *l) {
    cx_locale_t *L = norm(l, 0);
    for (int b = 0; b < 6; b++) if (mask & (1 << b)) return L->name[mask_cat[b]];
    return 0;
}
mac_lconv_t *localeconv_l(cx_locale_t *l) { return lconv_of(norm(l, 1)); }
char *nl_langinfo_l(int item, cx_locale_t *l) { return langinfo_of(norm(l, 1), item); }

/* para o resto do libSystem: dados do locale da thread */
const char *cx_locale_radix(void) { return cur()->d[C_NUMERIC]->s[0]; }

/* As variantes _l (printf_l, strtod_l, strftime_l, scanf_l...; libc_locale_l.c) trocam o locale da thread pelo do
 * argumento durante a chamada, normalizado como o NORMALIZE_LOCALE do macOS (NULL = "C", LC_GLOBAL_LOCALE = o
 * global), e devolvem o que estava. É só o slot do TSD: vale para a thread e não mexe no setlocale. */
void *cx_locale_push(void *l) {
    cx_locale_t *L = norm((cx_locale_t *)l, 1);
    void **tsd = cx_tsd();
    void *prev = tsd[TSD_LOCALE];
    tsd[TSD_LOCALE] = L == &g_loc ? 0 : L;
    return prev;
}
void cx_locale_pop(void *prev) { cx_tsd()[TSD_LOCALE] = prev; }

/* LC_TIME do locale da thread para o strftime: o nl_langinfo mais o que ele não mostra */
const char *cx_locale_date_fmt(void) { return cur()->d[C_TIME]->date_fmt; }
const char *cx_locale_ampm(int i) { const cx_locdata_t *d = cur()->d[C_TIME]; return i == 0 ? d->am : i == 1 ? d->pm : d->ampm; }
const char *cx_locale_alt_month(int m) { return m >= 0 && m < 12 ? cur()->d[C_TIME]->alt_month[m] : "?"; }
