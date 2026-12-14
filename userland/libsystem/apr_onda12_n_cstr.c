/*
 * mOS libSystem — libapr-1, apr_cstr.h (split, tokenize, comparações sem caixa, conversões com faixa) e
 * apr_fnmatch.h (apr_fnmatch com NOESCAPE/PATHNAME/PERIOD/CASE_BLIND, apr_fnmatch_test e apr_match_glob).
 * Código original do mOS.
 */
#include "apr_onda12_n.h"

/* ================================================================ apr_cstr */
static void corta(const char **ini, const char **fim) {
    while (*ini < *fim && isspace((unsigned char)**ini)) (*ini)++;
    while (*fim > *ini && isspace((unsigned char)(*fim)[-1])) (*fim)--;
}

void apr_cstr_split_append(apr_array_header_t *array, const char *input, const char *sep_chars, int chop_whitespace,
                           apr_pool_t *pool) {
    const char *s = input;
    for (;;) {
        const char *fim = s;
        while (*fim && !strchr(sep_chars, *fim)) fim++;
        const char *a = s, *b = fim;
        if (chop_whitespace) corta(&a, &b);
        if (b > a) *(char **)apr_array_push(array) = apr_pstrmemdup(pool, a, (apr_size_t)(b - a));
        if (!*fim) break;
        s = fim + 1;
    }
}

apr_array_header_t *apr_cstr_split(const char *input, const char *sep_chars, int chop_whitespace, apr_pool_t *pool) {
    apr_array_header_t *a = apr_array_make(pool, 5, sizeof(char *));
    apr_cstr_split_append(a, input, sep_chars, chop_whitespace, pool);
    return a;
}

int apr_cstr_match_glob_list(const char *str, const apr_array_header_t *list) {
    for (int i = 0; i < list->nelts; i++)
        if (apr_fnmatch(((const char **)list->elts)[i], str, 0) == APR_SUCCESS) return 1;
    return 0;
}
int apr_cstr_match_list(const char *str, const apr_array_header_t *list) {
    for (int i = 0; i < list->nelts; i++)
        if (!strcmp(((const char **)list->elts)[i], str)) return 1;
    return 0;
}

char *apr_cstr_tokenize(const char *sep, char **str) {
    char *s = *str;
    if (!s) return NULL;
    while (*s && strchr(sep, *s)) s++;
    if (!*s) { *str = s; return NULL; }
    char *tok = s;
    while (*s && !strchr(sep, *s)) s++;
    if (*s) *s++ = 0;
    *str = s;
    return tok;
}

/* \r\n e \n\r contam como uma quebra só */
int apr_cstr_count_newlines(const char *msg) {
    int n = 0;
    for (const char *p = msg; *p; p++) {
        if (*p != '\n' && *p != '\r') continue;
        n++;
        if ((p[1] == '\n' || p[1] == '\r') && p[1] != *p) p++;
    }
    return n;
}

static int baixa(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int apr_cstr_casecmp(const char *a, const char *b) {
    for (;; a++, b++) {
        int x = baixa((unsigned char)*a), y = baixa((unsigned char)*b);
        if (x != y || !x) return x - y;
    }
}
int apr_cstr_casecmpn(const char *a, const char *b, apr_size_t n) {
    for (; n; n--, a++, b++) {
        int x = baixa((unsigned char)*a), y = baixa((unsigned char)*b);
        if (x != y || !x) return x - y;
    }
    return 0;
}

/* o número tem de ocupar a cadeia toda; fora de [min, max] é APR_ERANGE */
apr_status_t apr_cstr_strtoi64(apr_int64_t *n, const char *str, apr_int64_t minval, apr_int64_t maxval, int base) {
    char *fim;
    errno = 0;
    long long v = strtoll(str, &fim, base);
    if (fim == str || *fim) return APR_EINVAL;
    if (errno == ERANGE || v < minval || v > maxval) return APR_ERANGE;
    if (errno) return errno;
    *n = v;
    return APR_SUCCESS;
}
apr_status_t apr_cstr_strtoui64(apr_uint64_t *n, const char *str, apr_uint64_t minval, apr_uint64_t maxval, int base) {
    char *fim;
    errno = 0;
    unsigned long long v = strtoull(str, &fim, base);
    if (fim == str || *fim) return APR_EINVAL;
    if (errno == ERANGE || v < minval || v > maxval) return APR_ERANGE;
    if (errno) return errno;
    *n = v;
    return APR_SUCCESS;
}
apr_status_t apr_cstr_atoi64(apr_int64_t *n, const char *str) {
    return apr_cstr_strtoi64(n, str, APR_INT64_MIN, APR_INT64_MAX, 10);
}
apr_status_t apr_cstr_atoui64(apr_uint64_t *n, const char *str) {
    return apr_cstr_strtoui64(n, str, 0, APR_UINT64_MAX, 10);
}
apr_status_t apr_cstr_atoi(int *n, const char *str) {
    apr_int64_t v;
    apr_status_t r = apr_cstr_strtoi64(&v, str, APR_INT32_MIN, APR_INT32_MAX, 10);
    if (r == APR_SUCCESS) *n = (int)v;
    return r;
}
apr_status_t apr_cstr_atoui(unsigned int *n, const char *str) {
    apr_uint64_t v;
    apr_status_t r = apr_cstr_strtoui64(&v, str, 0, APR_UINT32_MAX, 10);
    if (r == APR_SUCCESS) *n = (unsigned int)v;
    return r;
}
const char *apr_cstr_skip_prefix(const char *str, const char *prefix) {
    size_t n = strlen(prefix);
    return strncmp(str, prefix, n) ? NULL : str + n;
}

/* ================================================================ apr_fnmatch */
static int fm_c(int c, int flags) { return flags & APR_FNM_CASE_BLIND ? baixa(c) : c; }

/* classe [...]: devolve o fim da classe (depois do ']') ou NULL se não fecha; *casou diz se c pertence */
static const char *fm_classe(const char *p, int c, int flags, int *casou) {
    int neg = 0, ok = 0;
    if (*p == '!' || *p == '^') { neg = 1; p++; }
    int primeiro = 1;
    while (*p && (primeiro || *p != ']')) {
        int a = (unsigned char)*p;
        if (a == '\\' && !(flags & APR_FNM_NOESCAPE) && p[1]) a = (unsigned char)*++p;
        if ((flags & APR_FNM_PATHNAME) && a == '/') return NULL;
        p++;
        int b = a;
        if (*p == '-' && p[1] && p[1] != ']') {
            b = (unsigned char)p[1];
            p += 2;
            if (b == '\\' && !(flags & APR_FNM_NOESCAPE) && *p) b = (unsigned char)*p++;
        }
        int x = fm_c(c, flags), lo = fm_c(a, flags), hi = fm_c(b, flags);
        if (lo <= x && x <= hi) ok = 1;
        primeiro = 0;
    }
    if (*p != ']') return NULL;
    *casou = ok != neg;
    return p + 1;
}

static int fm(const char *p, const char *s, int flags, const char *ini) {
    for (;;) {
        int c = (unsigned char)*s;
        /* um '.' no começo (ou depois de '/', com PATHNAME) só casa com um '.' explícito */
        int ponto = (flags & APR_FNM_PERIOD) && c == '.' &&
                    (s == ini || ((flags & APR_FNM_PATHNAME) && s[-1] == '/'));
        switch (*p) {
        case 0:
            return c == 0;
        case '?':
            if (!c || ponto || ((flags & APR_FNM_PATHNAME) && c == '/')) return 0;
            p++; s++;
            break;
        case '*': {
            while (*p == '*') p++;
            if (ponto) return 0;
            if (!*p) return !(flags & APR_FNM_PATHNAME) || !strchr(s, '/');
            for (const char *t = s;; t++) {
                if (fm(p, t, flags & ~APR_FNM_PERIOD, ini)) return 1;
                if (!*t || ((flags & APR_FNM_PATHNAME) && *t == '/')) return 0;
            }
        }
        case '[': {
            int casou;
            if (!c || ponto || ((flags & APR_FNM_PATHNAME) && c == '/')) return 0;
            const char *q = fm_classe(p + 1, c, flags, &casou);
            if (!q) {                     /* '[' sem fechar: é um caractere comum */
                if (c != '[') return 0;
                p++; s++;
                break;
            }
            if (!casou) return 0;
            p = q; s++;
            break;
        }
        case '\\':
            if (!(flags & APR_FNM_NOESCAPE) && p[1]) p++;
            /* segue como literal */
            if (fm_c((unsigned char)*p, flags) != fm_c(c, flags)) return 0;
            p++; s++;
            break;
        default:
            if (fm_c((unsigned char)*p, flags) != fm_c(c, flags)) return 0;
            p++; s++;
            break;
        }
    }
}

apr_status_t apr_fnmatch(const char *pattern, const char *string, int flags) {
    return fm(pattern, string, flags, string) ? APR_SUCCESS : APR_FNM_NOMATCH;
}

/* há algum curinga sem escape? ('[' só conta se a classe fecha) */
int apr_fnmatch_test(const char *pattern) {
    int abre = 0;
    for (const char *p = pattern; *p; p++) {
        if (*p == '\\' && p[1]) { p++; continue; }
        if (*p == '?' || *p == '*') return 1;
        if (*p == '[') abre = 1;
        else if (*p == ']' && abre) return 1;
    }
    return 0;
}

/* os nomes (sem o diretório) que casam com o padrão depois da última barra */
apr_status_t apr_match_glob(const char *dir_pattern, apr_array_header_t **result, apr_pool_t *p) {
    const char *barra = strrchr(dir_pattern, '/');
    const char *padrao = barra ? barra + 1 : dir_pattern;
    char *dir = barra ? apr_pstrmemdup(p, dir_pattern, (apr_size_t)(barra - dir_pattern)) : apr_pstrdup(p, ".");
    if (barra && barra == dir_pattern) dir = apr_pstrdup(p, "/");
    DIR *d = opendir(dir);
    if (!d) return errno;
    *result = apr_array_make(p, 0, sizeof(char *));
    struct dirent *e;
    while ((e = readdir(d)))
        if (apr_fnmatch(padrao, e->d_name, APR_FNM_PERIOD) == APR_SUCCESS)
            *(const char **)apr_array_push(*result) = apr_pstrdup(p, e->d_name);
    closedir(d);
    return APR_SUCCESS;
}
