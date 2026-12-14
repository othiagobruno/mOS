/* mOS — Planilha: motor de dados e de fórmulas, sem interface.
 *
 * A grade guarda o conteúdo cru de cada célula (o que o usuário digitou) e o valor calculado. Entrada em pt-BR:
 * vírgula decimal (o ponto também vale), "R$", "50%", datas dd/mm/aaaa, VERDADEIRO/FALSO. Fórmulas começam com "=",
 * têm os operadores + - * / ^ & = <> < > <= >= e % pós-fixo, referências A1, $A$1, intervalos A1:B10 e funções com
 * nomes em português e em inglês. O separador de argumentos é ";". A "," também separa argumentos quando não há
 * ambiguidade: numa fórmula sem nenhum ";", dentro de uma função, e fora de um número ("=SOMA(A1,B2)"). Entre dois
 * dígitos ("=INT(-2,5)") a vírgula é sempre decimal, como no Excel e no Numbers em pt-BR.
 *
 * O recálculo é completo: lê as referências de cada fórmula, ordena por dependência numa busca em profundidade
 * iterativa (sem recursão, então uma cadeia de 500 células não estoura a pilha do kernel) e marca #CIRC! nas
 * fórmulas que formam um ciclo. Quem depende de uma célula com erro recebe o erro.
 *
 * Também ficam aqui: formatação dos números em pt-BR, ajuste de referências ao copiar e ao inserir/apagar linhas e
 * colunas, ordenação, CSV (RFC 4180, ";" ou ","), o formato nativo .planilha e o texto TSV da área de transferência.
 * O teste de host (tools/planilha_host.c) inclui este arquivo com -DMOS_HOST_TEST. */
#pragma once

#ifdef MOS_HOST_TEST
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define PL_ALLOC(n)        malloc(n)
#define PL_CALLOC(n, s)    calloc(n, s)
#define PL_REALLOC(p, n)   realloc(p, n)
#define PL_FREE(p)         free(p)
#else
#define PL_ALLOC(n)        kmalloc(n)
#define PL_CALLOC(n, s)    kcalloc(n, s)
#define PL_REALLOC(p, n)   krealloc(p, n)
#define PL_FREE(p)         kfree(p)
#endif

typedef long long pl_i64;

#define PL_ROWS   500          /* tamanho padrão de uma planilha nova */
#define PL_COLS   52
#define PL_MAXR   100000
#define PL_MAXC   702          /* A..ZZ */
#define PL_COLW   90           /* largura padrão da coluna, em pontos */

/* tipos de valor */
enum { PLV_EMPTY, PLV_NUM, PLV_STR, PLV_BOOL, PLV_ERR, PLV_RANGE };
/* erros */
enum { PLE_NONE, PLE_DIV0, PLE_NAME, PLE_VALUE, PLE_REF, PLE_NA, PLE_CIRC, PLE_NUM, PLE_SYNTAX, PLE_KINDS };
static const char *const pl_err_txt[PLE_KINDS] = {"", "#DIV/0!", "#NOME?", "#VALOR!", "#REF!", "#N/D", "#CIRC!", "#NÚM!", "#ERRO!"};
/* formatos numéricos (PLF_DATAHORA só aparece como dica do AGORA) */
enum { PLF_AUTO, PLF_NUM, PLF_MOEDA, PLF_PCT, PLF_DATA, PLF_DATAHORA, PLF_KINDS };
/* alinhamento */
enum { PLA_AUTO, PLA_ESQ, PLA_CENTRO, PLA_DIR };

typedef struct {
    char *src;                 /* conteúdo cru (NULL = vazia; a célula pode existir só com formatação) */
    char *str;                 /* texto calculado de uma fórmula (PLV_STR); literal de texto usa src */
    double num;
    unsigned char vt, err;     /* tipo e erro do valor calculado */
    unsigned char fmt, align, bold, hint;   /* hint: formato sugerido pela fórmula (HOJE → data) */
    unsigned fill;             /* cor de preenchimento 0xFFRRGGBB (0 = nenhuma) */
} pl_cell_t;

typedef struct {
    int nr, nc;
    pl_cell_t **c;             /* nr * nc ponteiros, linha a linha */
    int *colw;                 /* nc larguras */
    double (*now)(void);       /* agora, como número de série (dias desde 30/12/1899, fração = hora) */
} pl_sheet_t;

/* ============================================================ utilidades */
#define pl_isdig(ch) ((ch) >= '0' && (ch) <= '9')
#define pl_isalpha(ch) (((ch) >= 'a' && (ch) <= 'z') || ((ch) >= 'A' && (ch) <= 'Z'))
static int pl_idchar(unsigned char ch) { return pl_isdig(ch) || pl_isalpha(ch) || ch == '_' || ch == '.' || ch >= 0x80; }
static int pl_upc(int ch) { return ch >= 'a' && ch <= 'z' ? ch - 32 : ch; }

static char *pl_strdup_n(const char *s, int n) {
    char *d = PL_ALLOC(n + 1);
    if (!d) return NULL;
    memcpy(d, s, n);
    d[n] = 0;
    return d;
}
static char *pl_strdup(const char *s) { return s ? pl_strdup_n(s, (int)strlen(s)) : NULL; }

typedef struct { char *p; int len, cap; } pl_buf_t;
static int pl_bgrow(pl_buf_t *b, int n) {
    if (b->len + n + 1 <= b->cap) return 1;
    int nc = b->cap ? b->cap * 2 : 256;
    while (nc < b->len + n + 1) nc *= 2;
    char *q = PL_REALLOC(b->p, nc);
    if (!q) return 0;
    b->p = q;
    b->cap = nc;
    return 1;
}
static void pl_bput(pl_buf_t *b, const char *s, int n) {
    if (n <= 0 || !pl_bgrow(b, n)) return;
    memcpy(b->p + b->len, s, n);
    b->len += n;
    b->p[b->len] = 0;
}
static void pl_bputs(pl_buf_t *b, const char *s) { if (s) pl_bput(b, s, (int)strlen(s)); }
static void pl_bputc(pl_buf_t *b, char ch) { pl_bput(b, &ch, 1); }
static void pl_binit(pl_buf_t *b) { if (pl_bgrow(b, 1)) b->p[b->len] = 0; }
static void pl_bint(pl_buf_t *b, pl_i64 v) {
    char t[24];
    int k = 0;
    unsigned long long u = v < 0 ? (unsigned long long)(-v) : (unsigned long long)v;
    do { t[k++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) t[k++] = '-';
    while (k) pl_bputc(b, t[--k]);
}
static int pl_atoi(const char *s) {
    int neg = 0, v = 0;
    while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    while (pl_isdig(*s)) v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}
static unsigned pl_atou(const char *s) {
    unsigned v = 0;
    while (pl_isdig(*s)) v = v * 10 + (unsigned)(*s++ - '0');
    return v;
}

/* UTF-8: número de caracteres e deslocamento do k-ésimo */
static int pl_u8len(const char *s, int n) { int k = 0; for (int i = 0; i < n; i++) if (((unsigned char)s[i] & 0xC0) != 0x80) k++; return k; }
static int pl_u8adv(const char *s, int n, int k) {
    int i = 0;
    while (i < n && k > 0) { i++; while (i < n && ((unsigned char)s[i] & 0xC0) == 0x80) i++; k--; }
    return i;
}
/* maiúsculas/minúsculas em ASCII e Latin-1 (UTF-8 C3 xx) */
static void pl_case(char *s, int n, int upper) {
    for (int i = 0; i < n; i++) {
        unsigned char b = (unsigned char)s[i];
        if (b == 0xC3 && i + 1 < n) {
            unsigned char d = (unsigned char)s[i + 1];
            if (upper && d >= 0xA0 && d <= 0xBE && d != 0xB7) s[i + 1] = (char)(d - 0x20);
            if (!upper && d >= 0x80 && d <= 0x9E && d != 0x97) s[i + 1] = (char)(d + 0x20);
            i++;
        } else if (upper && b >= 'a' && b <= 'z') s[i] = (char)(b - 32);
        else if (!upper && b >= 'A' && b <= 'Z') s[i] = (char)(b + 32);
    }
}
/* letra acentuada (segundo byte de C3 xx) sem acento, maiúscula; 0 se não é letra acentuada */
static char pl_deaccent(unsigned char d) {
    if (d >= 0xA0) d = (unsigned char)(d - 0x20);
    if (d >= 0x80 && d <= 0x85) return 'A';
    if (d == 0x87) return 'C';
    if (d >= 0x88 && d <= 0x8B) return 'E';
    if (d >= 0x8C && d <= 0x8F) return 'I';
    if (d == 0x91) return 'N';
    if (d >= 0x92 && d <= 0x96) return 'O';
    if (d >= 0x99 && d <= 0x9C) return 'U';
    return 0;
}
/* nome normalizado: maiúsculas, sem acento ("média" → "MEDIA") */
static void pl_normname(const char *s, int n, char *out, int cap) {
    int k = 0;
    for (int i = 0; i < n && k < cap - 1; i++) {
        unsigned char b = (unsigned char)s[i];
        if (b == 0xC3 && i + 1 < n) {
            char m = pl_deaccent((unsigned char)s[i + 1]);
            if (m) { out[k++] = m; i++; continue; }
        }
        out[k++] = (char)pl_upc(b);
    }
    out[k] = 0;
}
/* comparação de texto sem diferenciar maiúsculas (ASCII e Latin-1) */
static int pl_strcmp_ci(const char *a, int na, const char *b, int nb) {
    int i = 0, j = 0;
    while (i < na && j < nb) {
        unsigned ca = (unsigned char)a[i], cb = (unsigned char)b[j];
        if (ca == 0xC3 && i + 1 < na) { unsigned d = (unsigned char)a[++i]; if (d >= 0x80 && d <= 0x9E && d != 0x97) d += 0x20; ca = 0xC300 | d; }
        else if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb == 0xC3 && j + 1 < nb) { unsigned d = (unsigned char)b[++j]; if (d >= 0x80 && d <= 0x9E && d != 0x97) d += 0x20; cb = 0xC300 | d; }
        else if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return ca < cb ? -1 : 1;
        i++; j++;
    }
    if (i < na) return 1;
    if (j < nb) return -1;
    return 0;
}

/* ============================================================ matemática em double (sem libm) */
static double pl_fabs(double x) { return x < 0 ? -x : x; }
static double pl_floor(double x) {
    if (x != x || x >= 9e18 || x <= -9e18) return x;
    double t = (double)(pl_i64)x;
    return t > x ? t - 1 : t;
}
static double pl_pow10(int k) {
    double r = 1, b = 10;
    int n = k < 0 ? -k : k;
    while (n) { if (n & 1) r *= b; b *= b; n >>= 1; }
    return k < 0 ? 1 / r : r;
}
static double pl_sqrt(double x) {
    if (x <= 0) return 0;
    double m = 1;
    while (x > 1e4) { x /= 1e4; m *= 1e2; }
    while (x < 1e-4) { x *= 1e4; m /= 1e2; }
    double r = x > 1 ? x : 1;
    for (int i = 0; i < 60; i++) { double n = 0.5 * (r + x / r); if (n == r) break; r = n; }
    return r * m;
}
static double pl_exp(double x) {
    if (x > 709) return 1e308 * 10;
    if (x < -745) return 0;
    int k = (int)(x / 0.6931471805599453);
    double r = x - k * 0.6931471805599453, t = 1, s = 1;
    for (int i = 1; i < 30; i++) { t *= r / i; s += t; }
    while (k > 0) { s *= 2; k--; }
    while (k < 0) { s /= 2; k++; }
    return s;
}
static double pl_log(double x) {
    int k = 0;
    while (x > 2) { x /= 2; k++; }
    while (x < 0.5) { x *= 2; k--; }
    double y = (x - 1) / (x + 1), y2 = y * y, t = y, s = 0;
    for (int i = 1; i < 80; i += 2) { s += t / i; t *= y2; }
    return 2 * s + k * 0.6931471805599453;
}
/* potência; devolve o erro (0 = ok) */
static int pl_powe(double b, double e, double *out) {
    if (b == 0) {
        if (e < 0) return PLE_DIV0;
        *out = e == 0 ? 1 : 0;
        return 0;
    }
    if (e == pl_floor(e) && pl_fabs(e) < 1e9) {
        double r = 1, x = b;
        pl_i64 n = (pl_i64)(e < 0 ? -e : e);
        while (n) { if (n & 1) r *= x; x *= x; n >>= 1; }
        *out = e < 0 ? 1 / r : r;
    } else {
        if (b < 0) return PLE_NUM;
        *out = pl_exp(e * pl_log(b));
    }
    if (*out != *out || *out > 1.7e308 || *out < -1.7e308) return PLE_NUM;
    return 0;
}

/* ============================================================ datas (número de série: 1 = 31/12/1899, como no Excel depois de 1/3/1900) */
static pl_i64 pl_days(int y, int m, int d) {   /* dias desde 1/1/1970 */
    y -= m <= 2;
    pl_i64 era = (y >= 0 ? y : y - 399) / 400;
    pl_i64 yoe = y - era * 400;
    pl_i64 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    pl_i64 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static void pl_from_days(pl_i64 z, int *y, int *m, int *d) {
    z += 719468;
    pl_i64 era = (z >= 0 ? z : z - 146096) / 146097;
    pl_i64 doe = z - era * 146097;
    pl_i64 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    pl_i64 yy = yoe + era * 400;
    pl_i64 doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    pl_i64 mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yy + (*m <= 2));
}
#define PL_SERIAL_1970 25569
static int pl_dim(int y, int m) {
    static const int dd[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return (m == 2 && ((y % 4 == 0 && y % 100) || y % 400 == 0)) ? 29 : dd[m - 1];
}
static double pl_serial(int y, int m, int d) { return (double)(pl_days(y, m, d) + PL_SERIAL_1970); }

/* ============================================================ nomes de células */
static int pl_col_name(int c, char *out) {
    char t[8];
    int k = 0;
    c++;
    while (c > 0 && k < 7) { int r = (c - 1) % 26; t[k++] = (char)('A' + r); c = (c - 1) / 26; }
    for (int i = 0; i < k; i++) out[i] = t[k - 1 - i];
    out[k] = 0;
    return k;
}
static void pl_cell_name(int r, int c, char *out, int n) {
    char t[24];
    int k = pl_col_name(c, t);
    int v = r + 1, j = 0;
    char d[12];
    do { d[j++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (j) t[k++] = d[--j];
    t[k] = 0;
    int l = k < n - 1 ? k : n - 1;
    memcpy(out, t, l);
    out[l] = 0;
}
/* referência em s: [$]COL[$]LIN, sem caractere de identificador nem "(" logo depois; devolve o tamanho (0 = não é) */
static int pl_ref_at(const char *s, int *r, int *c, int *ar, int *ac) {
    const char *p = s;
    int absc = 0, absr = 0, col = 0, nl = 0, nd = 0;
    long row = 0;
    if (*p == '$') { absc = 1; p++; }
    while (pl_isalpha(*p)) { if (++nl > 3) return 0; col = col * 26 + (pl_upc(*p) - 'A' + 1); p++; }
    if (!nl) return 0;
    if (*p == '$') { absr = 1; p++; }
    if (!pl_isdig(*p)) return 0;
    while (pl_isdig(*p)) { row = row * 10 + (*p - '0'); p++; if (++nd > 7) return 0; }
    if (row < 1 || pl_idchar((unsigned char)*p) || *p == '(' || *p == '$') return 0;
    *r = (int)row - 1;
    *c = col - 1;
    if (ar) *ar = absr;
    if (ac) *ac = absc;
    return (int)(p - s);
}
static void pl_put_ref(pl_buf_t *b, int r, int c, int ar, int ac) {
    char t[8];
    if (ac) pl_bputc(b, '$');
    pl_col_name(c, t);
    pl_bputs(b, t);
    if (ar) pl_bputc(b, '$');
    pl_bint(b, r + 1);
}

/* ============================================================ grade */
static pl_sheet_t *pl_new(int nr, int nc) {
    pl_sheet_t *sh = PL_CALLOC(1, sizeof(pl_sheet_t));
    if (!sh) return NULL;
    sh->nr = nr; sh->nc = nc;
    sh->c = PL_CALLOC((unsigned)(nr * nc), sizeof(pl_cell_t *));
    sh->colw = PL_ALLOC(sizeof(int) * nc);
    if (!sh->c || !sh->colw) { PL_FREE(sh->c); PL_FREE(sh->colw); PL_FREE(sh); return NULL; }
    for (int i = 0; i < nc; i++) sh->colw[i] = PL_COLW;
    return sh;
}
static void pl_cell_free(pl_cell_t *cl) {
    if (!cl) return;
    PL_FREE(cl->src);
    PL_FREE(cl->str);
    PL_FREE(cl);
}
static void pl_clear(pl_sheet_t *sh) {
    for (int i = 0; i < sh->nr * sh->nc; i++) { pl_cell_free(sh->c[i]); sh->c[i] = NULL; }
    for (int i = 0; i < sh->nc; i++) sh->colw[i] = PL_COLW;
}
static void pl_free(pl_sheet_t *sh) {
    if (!sh) return;
    pl_clear(sh);
    PL_FREE(sh->c);
    PL_FREE(sh->colw);
    PL_FREE(sh);
}
static pl_cell_t *pl_get(pl_sheet_t *sh, int r, int c) {
    if (r < 0 || c < 0 || r >= sh->nr || c >= sh->nc) return NULL;
    return sh->c[r * sh->nc + c];
}
static pl_cell_t *pl_at(pl_sheet_t *sh, int r, int c) {
    if (r < 0 || c < 0 || r >= sh->nr || c >= sh->nc) return NULL;
    pl_cell_t **pp = &sh->c[r * sh->nc + c];
    if (!*pp) *pp = PL_CALLOC(1, sizeof(pl_cell_t));
    return *pp;
}
/* muda o tamanho da grade (as células fora do novo tamanho são apagadas) */
static int pl_resize(pl_sheet_t *sh, int nr, int nc) {
    if (nr < 1) nr = 1;
    if (nc < 1) nc = 1;
    if (nr > PL_MAXR) nr = PL_MAXR;
    if (nc > PL_MAXC) nc = PL_MAXC;
    if (nr == sh->nr && nc == sh->nc) return 1;
    pl_cell_t **n = PL_CALLOC((unsigned)(nr * nc), sizeof(pl_cell_t *));
    int *w = PL_ALLOC(sizeof(int) * nc);
    if (!n || !w) { PL_FREE(n); PL_FREE(w); return 0; }
    for (int r = 0; r < sh->nr; r++)
        for (int c = 0; c < sh->nc; c++) {
            pl_cell_t *cl = sh->c[r * sh->nc + c];
            if (r < nr && c < nc) n[r * nc + c] = cl;
            else pl_cell_free(cl);
        }
    for (int c = 0; c < nc; c++) w[c] = c < sh->nc ? sh->colw[c] : PL_COLW;
    PL_FREE(sh->c);
    PL_FREE(sh->colw);
    sh->c = n; sh->colw = w; sh->nr = nr; sh->nc = nc;
    return 1;
}
/* maior linha/coluna com conteúdo (-1 se a planilha está vazia) */
static void pl_extent(pl_sheet_t *sh, int *mr, int *mc) {
    *mr = -1; *mc = -1;
    for (int r = 0; r < sh->nr; r++)
        for (int c = 0; c < sh->nc; c++) {
            pl_cell_t *cl = sh->c[r * sh->nc + c];
            if (cl && cl->src) { if (r > *mr) *mr = r; if (c > *mc) *mc = c; }
        }
}
static int pl_is_formula(const char *s) { return s && s[0] == '=' && s[1]; }
/* texto de um literal (o apóstrofo inicial força texto e não aparece) */
static const char *pl_cell_text(pl_cell_t *cl) {
    if (cl->str) return cl->str;
    if (!cl->src) return "";
    return cl->src[0] == '\'' ? cl->src + 1 : cl->src;
}

/* ============================================================ números e datas digitados */
/* número em pt-BR ou com ponto decimal: "1.234,56", "1,5", "3.25", "-R$ 10,00", "50%", "1E3".
 * Uma vírgula: decimal, e os pontos antes dela separam milhares (grupos de 3). Sem vírgula: um ponto só é decimal;
 * vários pontos separam milhares. fmt recebe a dica (PLF_PCT, PLF_MOEDA ou PLF_AUTO). Devolve 1 se o texto todo é número. */
static int pl_parse_number(const char *s, double *out, int *fmt) {
    const char *p = s;
    int neg = 0, money = 0, pct = 0;
    if (fmt) *fmt = PLF_AUTO;
    while (*p == ' ') p++;
    if (*p == '-' || *p == '+') { neg = *p == '-'; p++; while (*p == ' ') p++; }
    if (p[0] == 'R' && p[1] == '$') { money = 1; p += 2; while (*p == ' ') p++; if (!neg && (*p == '-' || *p == '+')) { neg = *p == '-'; p++; } }
    const char *a = p;
    int ncomma = 0, ndot = 0, nd = 0;
    while (pl_isdig(*p) || *p == '.' || *p == ',') { if (*p == ',') ncomma++; else if (*p == '.') ndot++; else nd++; p++; }
    const char *e = p;
    if (!nd || ncomma > 1) return 0;
    int expo = 0;
    if ((*p == 'e' || *p == 'E') && !money) {
        const char *q = p + 1;
        int en = 0, ev = 0, any = 0;
        if (*q == '-' || *q == '+') { en = *q == '-'; q++; }
        while (pl_isdig(*q)) { if (ev < 10000) ev = ev * 10 + (*q - '0'); q++; any = 1; }
        if (!any) return 0;
        expo = en ? -ev : ev;
        p = q;
    }
    while (*p == ' ') p++;
    if (*p == '%') { pct = 1; p++; while (*p == ' ') p++; }
    if (*p) return 0;
    /* separadores */
    char dec = 0;
    if (ncomma == 1) dec = ',';
    else if (ndot == 1) dec = '.';
    /* valida os grupos de milhar: antes do decimal, cada separador de milhar seguido de exatamente 3 dígitos */
    char thou = dec == ',' ? '.' : (ndot > 1 ? '.' : 0);
    pl_i64 mant = 0;
    int scale = 0, seen_dec = 0, group = -1, first = 1, lead = 0;
    for (const char *q = a; q < e; q++) {
        if (*q == dec && dec) {
            if (seen_dec) return 0;
            if (group >= 0 && group != 3) return 0;
            seen_dec = 1;
            continue;
        }
        if (thou && *q == thou) {
            if (seen_dec) return 0;
            if (first && !lead) return 0;           /* ".123" sem dígito antes do milhar */
            if (group >= 0 && group != 3) return 0;
            if (group < 0 && lead > 3) return 0;
            group = 0;
            continue;
        }
        if (*q == '.' || *q == ',') return 0;
        first = 0;
        if (!seen_dec) { if (group >= 0) group++; else lead++; }
        if (mant < 100000000000000000LL) { mant = mant * 10 + (*q - '0'); if (seen_dec) scale--; }
        else if (!seen_dec) scale++;
    }
    if (group >= 0 && group != 3) return 0;
    int tot = scale + expo;
    double v = tot < 0 ? (double)mant / pl_pow10(-tot) : (double)mant * pl_pow10(tot);
    if (pct) v /= 100;
    if (neg) v = -v;
    if (fmt) *fmt = pct ? PLF_PCT : money ? PLF_MOEDA : PLF_AUTO;
    *out = v;
    return 1;
}
/* data dd/mm/aaaa ou dd/mm/aa (ano de 2 dígitos: < 50 é 20xx), com hora opcional hh:mm */
static int pl_parse_date(const char *s, double *out) {
    const char *p = s;
    int v[3] = {0, 0, 0}, nd[3] = {0, 0, 0};
    while (*p == ' ') p++;
    for (int i = 0; i < 3; i++) {
        while (pl_isdig(*p) && nd[i] < 5) { v[i] = v[i] * 10 + (*p - '0'); nd[i]++; p++; }
        if (!nd[i]) return 0;
        if (i < 2) { if (*p != '/') return 0; p++; }
    }
    if (nd[0] > 2 || nd[1] > 2 || (nd[2] != 2 && nd[2] != 4)) return 0;
    int d = v[0], m = v[1], y = v[2];
    if (nd[2] == 2) y += y < 50 ? 2000 : 1900;
    if (m < 1 || m > 12 || d < 1 || d > pl_dim(y, m)) return 0;
    double fr = 0;
    while (*p == ' ') p++;
    if (pl_isdig(*p)) {
        int hh = 0, mm = 0;
        while (pl_isdig(*p)) hh = hh * 10 + (*p++ - '0');
        if (*p != ':') return 0;
        p++;
        if (!pl_isdig(*p)) return 0;
        while (pl_isdig(*p)) mm = mm * 10 + (*p++ - '0');
        if (hh > 23 || mm > 59) return 0;
        fr = (hh * 60 + mm) / 1440.0;
    }
    while (*p == ' ') p++;
    if (*p) return 0;
    *out = pl_serial(y, m, d) + fr;
    return 1;
}

/* ============================================================ formatação em pt-BR */
static void pl_fmt_general(double v, char *out, int n);
/* número com dec casas (trim tira zeros à direita; group separa milhares com ".") */
static void pl_fmt_fixed(double v, int dec, int trim, int group, char *out, int n) {
    char t[64];
    int k = 0;
    if (n <= 0) return;
    if (v != v || v > 1.7e308 || v < -1.7e308) { snprintf(out, n, "%s", pl_err_txt[PLE_NUM]); return; }
    int neg = v < 0;
    double a = pl_fabs(v);
    if (a >= 1e15) { pl_fmt_general(v, out, n); return; }
    if (dec > 15) dec = 15;
    while (dec > 0 && a * pl_pow10(dec) > 9e17) dec--;
    pl_i64 sc = 1;
    for (int i = 0; i < dec; i++) sc *= 10;
    double tt = a * (double)sc;
    pl_i64 x = (pl_i64)(tt + 0.5 + tt * 1e-15);
    pl_i64 ip = x / sc, fp = x % sc;
    if (neg && x) t[k++] = '-';
    char dg[24];
    int nd = 0;
    do { dg[nd++] = (char)('0' + ip % 10); ip /= 10; } while (ip);
    for (int i = nd - 1; i >= 0; i--) {
        t[k++] = dg[i];
        if (group && i && i % 3 == 0) t[k++] = '.';
    }
    if (dec > 0) {
        char fd[20];
        for (int i = dec - 1; i >= 0; i--) { fd[i] = (char)('0' + fp % 10); fp /= 10; }
        int fl = dec;
        if (trim) while (fl > 0 && fd[fl - 1] == '0') fl--;
        if (fl) { t[k++] = ','; for (int i = 0; i < fl; i++) t[k++] = fd[i]; }
    }
    t[k] = 0;
    int l = k < n - 1 ? k : n - 1;
    memcpy(out, t, l);
    out[l] = 0;
}
/* formato Automático: até 10 caracteres de precisão; muito grande ou muito pequeno vira 1,23457E+20 */
static void pl_fmt_general(double v, char *out, int n) {
    double a = pl_fabs(v);
    if (v != v || a > 1.7e308) { snprintf(out, n, "%s", pl_err_txt[PLE_NUM]); return; }
    if (a == 0) { snprintf(out, n, "0"); return; }
    if (a >= 1e15 || a < 1e-9) {
        int e = 0;
        double m = a;
        while (m >= 10) { m /= 10; e++; }
        while (m < 1) { m *= 10; e--; }
        if (m * 1e5 + 0.5 >= 1e6) { m /= 10; e++; }
        char mt[40];
        pl_fmt_fixed(v < 0 ? -m : m, 5, 1, 0, mt, sizeof mt);
        snprintf(out, n, "%sE%c%02d", mt, e < 0 ? '-' : '+', e < 0 ? -e : e);
        return;
    }
    int k = a < 1 ? 0 : 1;
    for (double t = pl_floor(a); t >= 10; t /= 10) k++;
    int dec = 10 - k;
    if (dec < 0) dec = 0;
    pl_fmt_fixed(v, dec, 1, 0, out, n);
}
static void pl_fmt_date(double v, int with_time, char *out, int n) {
    double fl = pl_floor(v);
    int y, m, d;
    pl_from_days((pl_i64)fl - PL_SERIAL_1970, &y, &m, &d);
    if (with_time) {
        int mins = (int)((v - fl) * 1440 + 0.5);
        if (mins >= 1440) mins = 1439;
        snprintf(out, n, "%02d/%02d/%04d %02d:%02d", d, m, y, mins / 60, mins % 60);
    } else snprintf(out, n, "%02d/%02d/%04d", d, m, y);
}
static void pl_fmt_value(double v, int fmt, char *out, int n) {
    char t[64];
    switch (fmt) {
    case PLF_NUM: pl_fmt_fixed(v, 2, 0, 1, out, n); break;
    case PLF_MOEDA:
        pl_fmt_fixed(pl_fabs(v), 2, 0, 1, t, sizeof t);
        snprintf(out, n, "%sR$ %s", v < 0 && strcmp(t, "0,00") ? "-" : "", t);
        break;
    case PLF_PCT: pl_fmt_fixed(v * 100, 2, 1, 1, t, sizeof t); snprintf(out, n, "%s%%", t); break;
    case PLF_DATA: pl_fmt_date(v, 0, out, n); break;
    case PLF_DATAHORA: pl_fmt_date(v, 1, out, n); break;
    default: pl_fmt_general(v, out, n); break;
    }
}

/* ============================================================ valores e avaliação */
typedef struct { unsigned char t, e, hint; double n; const char *s; int sn; int r0, c0, r1, c1; } pl_val_t;

static char pl_arena[65536];   /* textos temporários de uma avaliação (zerado a cada fórmula) */
static int pl_arena_n;
static const char *pl_astr(const char *s, int n) {
    if (n < 0 || pl_arena_n + n + 1 > (int)sizeof pl_arena) return NULL;
    char *d = pl_arena + pl_arena_n;
    if (n) memcpy(d, s, n);
    d[n] = 0;
    pl_arena_n += n + 1;
    return d;
}

static pl_val_t pl_verr(int e) { pl_val_t v; memset(&v, 0, sizeof v); v.t = PLV_ERR; v.e = (unsigned char)e; return v; }
static pl_val_t pl_vnum(double n) { pl_val_t v; memset(&v, 0, sizeof v); v.t = PLV_NUM; v.n = n; return v; }
static pl_val_t pl_vbool(int b) { pl_val_t v; memset(&v, 0, sizeof v); v.t = PLV_BOOL; v.n = b ? 1 : 0; return v; }
static pl_val_t pl_vempty(void) { pl_val_t v; memset(&v, 0, sizeof v); return v; }
static pl_val_t pl_vstr(const char *s, int n) {
    if (!s) return pl_verr(PLE_VALUE);
    pl_val_t v; memset(&v, 0, sizeof v); v.t = PLV_STR; v.s = s; v.sn = n; return v;
}
static pl_val_t pl_vstr_copy(const char *s, int n) { return pl_vstr(pl_astr(s, n), n); }

static pl_val_t pl_cellv(pl_sheet_t *sh, int r, int c) {
    pl_cell_t *cl = pl_get(sh, r, c);
    if (!cl || !cl->src) return pl_vempty();
    switch (cl->vt) {
    case PLV_NUM: {
        pl_val_t v = pl_vnum(cl->num);
        v.hint = (unsigned char)(cl->fmt == PLF_DATA || cl->fmt == PLF_DATAHORA ? cl->fmt : cl->fmt == PLF_AUTO ? cl->hint : 0);
        return v;
    }
    case PLV_BOOL: return pl_vbool(cl->num != 0);
    case PLV_ERR: return pl_verr(cl->err);
    case PLV_STR: { const char *t = pl_cell_text(cl); return pl_vstr(t, (int)strlen(t)); }
    default: return pl_vempty();
    }
}
static pl_val_t pl_scalar(pl_sheet_t *sh, pl_val_t v) {
    if (v.t != PLV_RANGE) return v;
    if (v.r0 == v.r1 && v.c0 == v.c1) return pl_cellv(sh, v.r0, v.c0);
    return pl_verr(PLE_VALUE);
}
static int pl_tonum(pl_sheet_t *sh, pl_val_t v, double *out) {
    v = pl_scalar(sh, v);
    switch (v.t) {
    case PLV_NUM: case PLV_BOOL: *out = v.n; return 0;
    case PLV_EMPTY: *out = 0; return 0;
    case PLV_ERR: return v.e;
    case PLV_STR: {
        int f;
        char tmp[96];
        if (v.sn < (int)sizeof tmp) {
            memcpy(tmp, v.s, v.sn);
            tmp[v.sn] = 0;
            if (pl_parse_number(tmp, out, &f) || pl_parse_date(tmp, out)) return 0;
        }
        return PLE_VALUE;
    }
    }
    return PLE_VALUE;
}
static int pl_tostr(pl_sheet_t *sh, pl_val_t v, const char **s, int *n) {
    v = pl_scalar(sh, v);
    char t[64];
    switch (v.t) {
    case PLV_STR: *s = v.s; *n = v.sn; return 0;
    case PLV_EMPTY: *s = ""; *n = 0; return 0;
    case PLV_ERR: return v.e;
    case PLV_BOOL: *s = v.n ? "VERDADEIRO" : "FALSO"; *n = (int)strlen(*s); return 0;
    case PLV_NUM:
        if (v.hint == PLF_DATA || v.hint == PLF_DATAHORA) pl_fmt_date(v.n, v.hint == PLF_DATAHORA, t, sizeof t);
        else pl_fmt_general(v.n, t, sizeof t);
        *n = (int)strlen(t);
        *s = pl_astr(t, *n);
        return *s ? 0 : PLE_VALUE;
    }
    return PLE_VALUE;
}
static int pl_word_bool(const char *s, int n, int *b) {
    char t[16];
    if (n <= 0 || n > 12) return 0;
    pl_normname(s, n, t, sizeof t);
    if (!strcmp(t, "VERDADEIRO") || !strcmp(t, "TRUE")) { *b = 1; return 1; }
    if (!strcmp(t, "FALSO") || !strcmp(t, "FALSE")) { *b = 0; return 1; }
    return 0;
}
static int pl_tobool(pl_sheet_t *sh, pl_val_t v, int *b) {
    v = pl_scalar(sh, v);
    switch (v.t) {
    case PLV_NUM: case PLV_BOOL: *b = v.n != 0; return 0;
    case PLV_EMPTY: *b = 0; return 0;
    case PLV_ERR: return v.e;
    case PLV_STR: return pl_word_bool(v.s, v.sn, b) ? 0 : PLE_VALUE;
    }
    return PLE_VALUE;
}
/* compara dois escalares: números < textos < lógicos; vazio vale 0, "" ou FALSO conforme o outro lado */
static int pl_compare(pl_val_t a, pl_val_t b, int *res) {
    if (a.t == PLV_ERR) return a.e;
    if (b.t == PLV_ERR) return b.e;
    if (a.t == PLV_EMPTY && b.t == PLV_EMPTY) { *res = 0; return 0; }
    if (a.t == PLV_EMPTY) { a = b.t == PLV_STR ? pl_vstr("", 0) : b.t == PLV_BOOL ? pl_vbool(0) : pl_vnum(0); }
    if (b.t == PLV_EMPTY) { b = a.t == PLV_STR ? pl_vstr("", 0) : a.t == PLV_BOOL ? pl_vbool(0) : pl_vnum(0); }
    int ra = a.t == PLV_NUM ? 0 : a.t == PLV_STR ? 1 : 2, rb = b.t == PLV_NUM ? 0 : b.t == PLV_STR ? 1 : 2;
    if (ra != rb) { *res = ra < rb ? -1 : 1; return 0; }
    if (a.t == PLV_STR) { *res = pl_strcmp_ci(a.s, a.sn, b.s, b.sn); return 0; }
    *res = a.n < b.n ? -1 : a.n > b.n ? 1 : 0;
    return 0;
}

/* ---------------------------------------------------------------- critérios (SOMASE, CONT.SE) */
enum { PLO_EQ, PLO_NE, PLO_LT, PLO_LE, PLO_GT, PLO_GE };
typedef struct { int op, kind; /* 0 número, 1 texto, 2 lógico, 3 vazio */ double n; const char *s; int sn; } pl_crit_t;
static int pl_crit_make(pl_sheet_t *sh, pl_val_t v, pl_crit_t *c) {
    v = pl_scalar(sh, v);
    memset(c, 0, sizeof *c);
    if (v.t == PLV_ERR) return v.e;
    if (v.t == PLV_NUM) { c->n = v.n; return 0; }
    if (v.t == PLV_BOOL) { c->kind = 2; c->n = v.n; return 0; }
    if (v.t == PLV_EMPTY) { c->kind = 3; return 0; }
    const char *s = v.s;
    int n = v.sn;
    if (n >= 2 && s[0] == '<' && s[1] == '>') { c->op = PLO_NE; s += 2; n -= 2; }
    else if (n >= 2 && s[0] == '<' && s[1] == '=') { c->op = PLO_LE; s += 2; n -= 2; }
    else if (n >= 2 && s[0] == '>' && s[1] == '=') { c->op = PLO_GE; s += 2; n -= 2; }
    else if (n >= 1 && s[0] == '<') { c->op = PLO_LT; s++; n--; }
    else if (n >= 1 && s[0] == '>') { c->op = PLO_GT; s++; n--; }
    else if (n >= 1 && s[0] == '=') { c->op = PLO_EQ; s++; n--; }
    char tmp[96];
    int b;
    if (n == 0) { c->kind = 3; return 0; }
    if (n < (int)sizeof tmp) {
        memcpy(tmp, s, n);
        tmp[n] = 0;
        int f;
        if (pl_parse_number(tmp, &c->n, &f) || pl_parse_date(tmp, &c->n)) { c->kind = 0; return 0; }
    }
    if (pl_word_bool(s, n, &b)) { c->kind = 2; c->n = b; return 0; }
    c->kind = 1; c->s = s; c->sn = n;
    return 0;
}
/* curinga * e ? (o ~ escapa), sem diferenciar maiúsculas */
static int pl_glob(const char *p, int pn, const char *s, int sn) {
    char pb[256], sb[256];
    if (pn > 255 || sn > 255) return pl_strcmp_ci(p, pn, s, sn) == 0;
    memcpy(pb, p, pn); memcpy(sb, s, sn);
    pl_case(pb, pn, 0); pl_case(sb, sn, 0);
    int i = 0, j = 0, star = -1, mark = 0;
    while (j < sn) {
        if (i < pn && pb[i] == '~' && i + 1 < pn && pb[i + 1] == sb[j]) { i += 2; j++; continue; }
        if (i < pn && pb[i] == '?') { i++; j++; while (j < sn && ((unsigned char)sb[j] & 0xC0) == 0x80) j++; continue; }
        if (i < pn && pb[i] == '*') { star = i++; mark = j; continue; }
        if (i < pn && pb[i] == sb[j]) { i++; j++; continue; }
        if (star >= 0) { i = star + 1; j = ++mark; continue; }
        return 0;
    }
    while (i < pn && pb[i] == '*') i++;
    return i == pn;
}
static int pl_crit_match(const pl_crit_t *c, pl_val_t v) {
    int r;
    switch (c->kind) {
    case 3: {
        int empty = v.t == PLV_EMPTY || (v.t == PLV_STR && v.sn == 0);
        return c->op == PLO_NE ? !empty : c->op == PLO_EQ ? empty : 0;
    }
    case 0:
        if (v.t != PLV_NUM) return c->op == PLO_NE;
        r = v.n < c->n ? -1 : v.n > c->n ? 1 : 0;
        break;
    case 2:
        if (v.t != PLV_BOOL) return c->op == PLO_NE;
        r = v.n < c->n ? -1 : v.n > c->n ? 1 : 0;
        break;
    default:
        if (v.t != PLV_STR) return c->op == PLO_NE;
        if (c->op == PLO_EQ) return pl_glob(c->s, c->sn, v.s, v.sn);
        if (c->op == PLO_NE) return !pl_glob(c->s, c->sn, v.s, v.sn);
        r = pl_strcmp_ci(v.s, v.sn, c->s, c->sn);
        break;
    }
    switch (c->op) {
    case PLO_EQ: return r == 0;
    case PLO_NE: return r != 0;
    case PLO_LT: return r < 0;
    case PLO_LE: return r <= 0;
    case PLO_GT: return r > 0;
    default: return r >= 0;
    }
}

/* ---------------------------------------------------------------- analisador */
typedef struct { pl_sheet_t *sh; const char *p; int semi, depth, bad; } pl_ps_t;
static void pl_ws(pl_ps_t *ps) { while (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\n' || *ps->p == '\r') ps->p++; }
static pl_val_t pl_expr(pl_ps_t *ps);

/* a fórmula tem ";" fora de texto? (então "," é decimal) */
static int pl_has_semi(const char *s) {
    int q = 0;
    for (; *s; s++) { if (*s == '"') q = !q; else if (*s == ';' && !q) return 1; }
    return 0;
}

enum {
    PLF_SOMA = 1, PLF_MEDIA, PLF_MIN, PLF_MAX, PLF_CONTNUM, PLF_CONTVAL, PLF_SE, PLF_E, PLF_OU, PLF_NAO, PLF_ARRED, PLF_ABS,
    PLF_RAIZ, PLF_POT, PLF_INT, PLF_MOD, PLF_HOJE, PLF_AGORA, PLF_CONCAT, PLF_MAIUS, PLF_MINUS, PLF_LEN, PLF_ESQ, PLF_DIR,
    PLF_SOMASE, PLF_CONTSE, PLF_PROCV
};
static const struct { const char *name; int id; } pl_funcs[] = {
    {"SOMA", PLF_SOMA}, {"SUM", PLF_SOMA}, {"MEDIA", PLF_MEDIA}, {"AVERAGE", PLF_MEDIA}, {"MIN", PLF_MIN}, {"MAX", PLF_MAX},
    {"CONT.NUM", PLF_CONTNUM}, {"COUNT", PLF_CONTNUM}, {"CONT.VALORES", PLF_CONTVAL}, {"COUNTA", PLF_CONTVAL},
    {"SE", PLF_SE}, {"IF", PLF_SE}, {"E", PLF_E}, {"AND", PLF_E}, {"OU", PLF_OU}, {"OR", PLF_OU}, {"NAO", PLF_NAO},
    {"NOT", PLF_NAO}, {"ARRED", PLF_ARRED}, {"ROUND", PLF_ARRED}, {"ABS", PLF_ABS}, {"RAIZ", PLF_RAIZ}, {"SQRT", PLF_RAIZ},
    {"POTENCIA", PLF_POT}, {"POWER", PLF_POT}, {"INT", PLF_INT}, {"MOD", PLF_MOD}, {"HOJE", PLF_HOJE}, {"TODAY", PLF_HOJE},
    {"AGORA", PLF_AGORA}, {"NOW", PLF_AGORA}, {"CONCATENAR", PLF_CONCAT}, {"CONCAT", PLF_CONCAT}, {"CONCATENATE", PLF_CONCAT},
    {"MAIUSCULA", PLF_MAIUS}, {"UPPER", PLF_MAIUS}, {"MINUSCULA", PLF_MINUS}, {"LOWER", PLF_MINUS},
    {"NUM.CARACT", PLF_LEN}, {"LEN", PLF_LEN}, {"ESQUERDA", PLF_ESQ}, {"LEFT", PLF_ESQ}, {"DIREITA", PLF_DIR},
    {"RIGHT", PLF_DIR}, {"SOMASE", PLF_SOMASE}, {"SUMIF", PLF_SOMASE}, {"CONT.SE", PLF_CONTSE}, {"COUNTIF", PLF_CONTSE},
    {"PROCV", PLF_PROCV}, {"VLOOKUP", PLF_PROCV},
};
#define PL_MAXARG 64

typedef struct { double sum, mn, mx; int cnt, cnta, err; } pl_agg_t;
static void pl_agg_one(pl_agg_t *a, pl_val_t v, int inrange, int strict) {
    if (v.t != PLV_EMPTY) a->cnta++;
    double x;
    switch (v.t) {
    case PLV_NUM: x = v.n; break;
    case PLV_BOOL: if (inrange) return; x = v.n; break;
    case PLV_ERR: if (!a->err) a->err = v.e; return;
    case PLV_STR: {
        if (inrange) return;
        int f;
        char tmp[96];
        if (v.sn < (int)sizeof tmp) { memcpy(tmp, v.s, v.sn); tmp[v.sn] = 0; if (pl_parse_number(tmp, &x, &f) || pl_parse_date(tmp, &x)) break; }
        if (strict && !a->err) a->err = PLE_VALUE;
        return;
    }
    default: return;
    }
    if (!a->cnt || x < a->mn) a->mn = x;
    if (!a->cnt || x > a->mx) a->mx = x;
    a->sum += x;
    a->cnt++;
}
static void pl_agg(pl_sheet_t *sh, pl_val_t *args, int na, pl_agg_t *a, int strict) {
    memset(a, 0, sizeof *a);
    for (int i = 0; i < na; i++) {
        if (args[i].t == PLV_RANGE) {
            for (int r = args[i].r0; r <= args[i].r1; r++)
                for (int c = args[i].c0; c <= args[i].c1; c++) pl_agg_one(a, pl_cellv(sh, r, c), 1, strict);
        } else pl_agg_one(a, args[i], 0, strict);
    }
}
static pl_val_t pl_numres(double x) {
    if (x != x || x > 1.7e308 || x < -1.7e308) return pl_verr(PLE_NUM);
    return pl_vnum(x);
}

static pl_val_t pl_call(pl_ps_t *ps, int id, pl_val_t *a, int na) {
    pl_sheet_t *sh = ps->sh;
    pl_agg_t g;
    double x, y;
    int e, b;
    switch (id) {
    case PLF_SOMA: pl_agg(sh, a, na, &g, 1); return g.err ? pl_verr(g.err) : pl_numres(g.sum);
    case PLF_MEDIA: pl_agg(sh, a, na, &g, 1); return g.err ? pl_verr(g.err) : !g.cnt ? pl_verr(PLE_DIV0) : pl_numres(g.sum / g.cnt);
    case PLF_MIN: pl_agg(sh, a, na, &g, 1); return g.err ? pl_verr(g.err) : pl_vnum(g.cnt ? g.mn : 0);
    case PLF_MAX: pl_agg(sh, a, na, &g, 1); return g.err ? pl_verr(g.err) : pl_vnum(g.cnt ? g.mx : 0);
    case PLF_CONTNUM: pl_agg(sh, a, na, &g, 0); return pl_vnum(g.cnt);
    case PLF_CONTVAL: pl_agg(sh, a, na, &g, 0); return pl_vnum(g.cnta);
    case PLF_SE: {
        if (na < 2 || na > 3) return pl_verr(PLE_VALUE);
        if ((e = pl_tobool(sh, a[0], &b))) return pl_verr(e);
        if (b) return pl_scalar(sh, a[1].t == PLV_EMPTY ? pl_vnum(0) : a[1]);
        return na == 3 ? pl_scalar(sh, a[2].t == PLV_EMPTY ? pl_vnum(0) : a[2]) : pl_vbool(0);
    }
    case PLF_E: case PLF_OU: {
        int any = 0, res = id == PLF_E;
        for (int i = 0; i < na; i++) {
            if (a[i].t == PLV_RANGE) {
                for (int r = a[i].r0; r <= a[i].r1; r++)
                    for (int c = a[i].c0; c <= a[i].c1; c++) {
                        pl_val_t v = pl_cellv(sh, r, c);
                        if (v.t == PLV_ERR) return v;
                        if (v.t != PLV_NUM && v.t != PLV_BOOL) continue;
                        any = 1;
                        if (id == PLF_E) res = res && v.n != 0; else res = res || v.n != 0;
                    }
            } else {
                if ((e = pl_tobool(sh, a[i], &b))) return pl_verr(e);
                any = 1;
                if (id == PLF_E) res = res && b; else res = res || b;
            }
        }
        return any ? pl_vbool(res) : pl_verr(PLE_VALUE);
    }
    case PLF_NAO:
        if (na != 1) return pl_verr(PLE_VALUE);
        if ((e = pl_tobool(sh, a[0], &b))) return pl_verr(e);
        return pl_vbool(!b);
    case PLF_ARRED: {
        if (na < 1 || na > 2) return pl_verr(PLE_VALUE);
        if ((e = pl_tonum(sh, a[0], &x))) return pl_verr(e);
        y = 0;
        if (na == 2 && (e = pl_tonum(sh, a[1], &y))) return pl_verr(e);
        int d = (int)(y < 0 ? -pl_floor(-y) : pl_floor(y));
        if (d > 15) d = 15;
        if (d < -15) d = -15;
        double m = pl_pow10(d), t = pl_fabs(x) * m, f = pl_floor(t);
        if (t - f >= 0.5 - 1e-9 * (f > 1 ? f : 1)) f += 1;
        f /= m;
        return pl_vnum(x < 0 ? -f : f);
    }
    case PLF_ABS: if (na != 1) return pl_verr(PLE_VALUE); if ((e = pl_tonum(sh, a[0], &x))) return pl_verr(e); return pl_vnum(pl_fabs(x));
    case PLF_RAIZ:
        if (na != 1) return pl_verr(PLE_VALUE);
        if ((e = pl_tonum(sh, a[0], &x))) return pl_verr(e);
        if (x < 0) return pl_verr(PLE_NUM);
        return pl_vnum(pl_sqrt(x));
    case PLF_POT:
        if (na != 2) return pl_verr(PLE_VALUE);
        if ((e = pl_tonum(sh, a[0], &x)) || (e = pl_tonum(sh, a[1], &y))) return pl_verr(e);
        if ((e = pl_powe(x, y, &x))) return pl_verr(e);
        return pl_vnum(x);
    case PLF_INT: if (na != 1) return pl_verr(PLE_VALUE); if ((e = pl_tonum(sh, a[0], &x))) return pl_verr(e); return pl_vnum(pl_floor(x));
    case PLF_MOD:
        if (na != 2) return pl_verr(PLE_VALUE);
        if ((e = pl_tonum(sh, a[0], &x)) || (e = pl_tonum(sh, a[1], &y))) return pl_verr(e);
        if (y == 0) return pl_verr(PLE_DIV0);
        return pl_numres(x - y * pl_floor(x / y));
    case PLF_HOJE: case PLF_AGORA: {
        if (na) return pl_verr(PLE_VALUE);
        double t = sh->now ? sh->now() : 0;
        pl_val_t v = pl_vnum(id == PLF_HOJE ? pl_floor(t) : t);
        v.hint = id == PLF_HOJE ? PLF_DATA : PLF_DATAHORA;
        return v;
    }
    case PLF_CONCAT: {
        pl_buf_t bb = {0};
        const char *s;
        int n;
        for (int i = 0; i < na; i++) {
            if (a[i].t == PLV_RANGE) {
                for (int r = a[i].r0; r <= a[i].r1; r++)
                    for (int c = a[i].c0; c <= a[i].c1; c++) {
                        if ((e = pl_tostr(sh, pl_cellv(sh, r, c), &s, &n))) { PL_FREE(bb.p); return pl_verr(e); }
                        pl_bput(&bb, s, n);
                    }
            } else {
                if ((e = pl_tostr(sh, a[i], &s, &n))) { PL_FREE(bb.p); return pl_verr(e); }
                pl_bput(&bb, s, n);
            }
        }
        pl_val_t v = pl_vstr_copy(bb.p ? bb.p : "", bb.len);
        PL_FREE(bb.p);
        return v;
    }
    case PLF_MAIUS: case PLF_MINUS: {
        const char *s;
        int n;
        if (na != 1) return pl_verr(PLE_VALUE);
        if ((e = pl_tostr(sh, a[0], &s, &n))) return pl_verr(e);
        const char *d = pl_astr(s, n);
        if (!d) return pl_verr(PLE_VALUE);
        pl_case((char *)d, n, id == PLF_MAIUS);
        return pl_vstr(d, n);
    }
    case PLF_LEN: {
        const char *s;
        int n;
        if (na != 1) return pl_verr(PLE_VALUE);
        if ((e = pl_tostr(sh, a[0], &s, &n))) return pl_verr(e);
        return pl_vnum(pl_u8len(s, n));
    }
    case PLF_ESQ: case PLF_DIR: {
        const char *s;
        int n;
        if (na < 1 || na > 2) return pl_verr(PLE_VALUE);
        if ((e = pl_tostr(sh, a[0], &s, &n))) return pl_verr(e);
        x = 1;
        if (na == 2 && (e = pl_tonum(sh, a[1], &x))) return pl_verr(e);
        if (x < 0) return pl_verr(PLE_VALUE);
        int k = x > 1e6 ? 1000000 : (int)x, len = pl_u8len(s, n);
        if (k > len) k = len;
        if (id == PLF_ESQ) return pl_vstr(s, pl_u8adv(s, n, k));
        int off = pl_u8adv(s, n, len - k);
        return pl_vstr(s + off, n - off);
    }
    case PLF_SOMASE: case PLF_CONTSE: {
        int want = id == PLF_SOMASE ? 3 : 2;
        if (na < 2 || na > want) return pl_verr(PLE_VALUE);
        if (a[0].t != PLV_RANGE) return pl_verr(PLE_VALUE);
        pl_crit_t cr;
        if ((e = pl_crit_make(sh, a[1], &cr))) return pl_verr(e);
        int sr = a[0].r0, sc = a[0].c0;
        if (na == 3) { if (a[2].t != PLV_RANGE) return pl_verr(PLE_VALUE); sr = a[2].r0; sc = a[2].c0; }
        double sum = 0;
        int cnt = 0;
        for (int r = a[0].r0; r <= a[0].r1; r++)
            for (int c = a[0].c0; c <= a[0].c1; c++) {
                if (!pl_crit_match(&cr, pl_cellv(sh, r, c))) continue;
                cnt++;
                if (id == PLF_SOMASE) {
                    pl_val_t v = pl_cellv(sh, sr + (r - a[0].r0), sc + (c - a[0].c0));
                    if (v.t == PLV_ERR) return v;
                    if (v.t == PLV_NUM) sum += v.n;
                }
            }
        return id == PLF_SOMASE ? pl_numres(sum) : pl_vnum(cnt);
    }
    case PLF_PROCV: {
        if (na < 3 || na > 4) return pl_verr(PLE_VALUE);
        pl_val_t key = pl_scalar(sh, a[0]);
        if (key.t == PLV_ERR) return key;
        if (a[1].t != PLV_RANGE) return pl_verr(PLE_VALUE);
        if ((e = pl_tonum(sh, a[2], &x))) return pl_verr(e);
        int col = (int)pl_floor(x);
        if (col < 1) return pl_verr(PLE_VALUE);
        if (col > a[1].c1 - a[1].c0 + 1) return pl_verr(PLE_REF);
        int approx = 1;
        if (na == 4 && (e = pl_tobool(sh, a[3], &approx))) return pl_verr(e);
        int hit = -1, res;
        for (int r = a[1].r0; r <= a[1].r1; r++) {
            pl_val_t v = pl_cellv(sh, r, a[1].c0);
            if (v.t == PLV_EMPTY && approx) continue;
            if (v.t == PLV_ERR) continue;
            if (!approx) {
                if (v.t == PLV_STR && key.t == PLV_STR) { if (pl_glob(key.s, key.sn, v.s, v.sn)) { hit = r; break; } continue; }
                if (!pl_compare(v, key, &res) && !res && v.t == (key.t == PLV_EMPTY ? PLV_NUM : key.t)) { hit = r; break; }
            } else {
                int rv = v.t == PLV_NUM ? 0 : v.t == PLV_STR ? 1 : 2, rk = key.t == PLV_NUM || key.t == PLV_EMPTY ? 0 : key.t == PLV_STR ? 1 : 2;
                if (rv != rk) continue;
                if (pl_compare(v, key, &res)) continue;
                if (res <= 0) hit = r;
                else break;
            }
        }
        if (hit < 0) return pl_verr(PLE_NA);
        pl_val_t v = pl_cellv(sh, hit, a[1].c0 + col - 1);
        return v.t == PLV_EMPTY ? pl_vnum(0) : v;
    }
    }
    return pl_verr(PLE_NAME);
}

static pl_val_t pl_primary(pl_ps_t *ps) {
    pl_ws(ps);
    const char *p = ps->p;
    unsigned char ch = (unsigned char)*p;
    if (ch == '(') {
        ps->p++;
        pl_val_t v = pl_expr(ps);
        pl_ws(ps);
        if (*ps->p == ')') ps->p++;
        else if (*ps->p) ps->bad = 1;
        return v;
    }
    int comma_dec = ps->semi || ps->depth == 0;
    if (pl_isdig(ch) || ((ch == '.' || (ch == ',' && comma_dec)) && pl_isdig(p[1]))) {
        pl_i64 mant = 0;
        int nd = 0, scale = 0;
        while (pl_isdig(*p)) { if (nd < 18) { mant = mant * 10 + (*p - '0'); nd++; } else scale++; p++; }
        if ((*p == '.' || *p == ',') && pl_isdig(p[1])) {     /* "1,5": vírgula entre dígitos é sempre decimal */
            p++;
            while (pl_isdig(*p)) { if (nd < 18) { mant = mant * 10 + (*p - '0'); nd++; scale--; } p++; }
        }
        if ((*p == 'e' || *p == 'E') && (pl_isdig(p[1]) || ((p[1] == '+' || p[1] == '-') && pl_isdig(p[2])))) {
            p++;
            int en = 0, ev = 0;
            if (*p == '+' || *p == '-') { en = *p == '-'; p++; }
            while (pl_isdig(*p)) { if (ev < 10000) ev = ev * 10 + (*p - '0'); p++; }
            scale += en ? -ev : ev;
        }
        ps->p = p;
        return pl_numres(scale < 0 ? (double)mant / pl_pow10(-scale) : (double)mant * pl_pow10(scale));
    }
    if (ch == '"') {
        pl_buf_t b = {0};
        p++;
        for (;;) {
            if (!*p) { ps->bad = 1; break; }
            if (*p == '"') { if (p[1] == '"') { pl_bputc(&b, '"'); p += 2; continue; } p++; break; }
            pl_bputc(&b, *p++);
        }
        ps->p = p;
        pl_val_t v = pl_vstr_copy(b.p ? b.p : "", b.len);
        PL_FREE(b.p);
        return v;
    }
    if (ch == '#') {
        for (int e = 1; e < PLE_KINDS; e++) {
            int l = (int)strlen(pl_err_txt[e]);
            if (!strncmp(p, pl_err_txt[e], l)) { ps->p = p + l; return pl_verr(e); }
        }
        ps->bad = 1;
        return pl_verr(PLE_SYNTAX);
    }
    if (ch == '$' || pl_isalpha(ch) || ch == '_' || ch >= 0x80) {
        int r0, c0, r1, c1, n = pl_ref_at(p, &r0, &c0, NULL, NULL);
        if (n) {
            p += n;
            r1 = r0; c1 = c0;
            if (*p == ':') {
                int m = pl_ref_at(p + 1, &r1, &c1, NULL, NULL);
                if (m) p += 1 + m;
                else { ps->p = p; ps->bad = 1; return pl_verr(PLE_SYNTAX); }
            }
            ps->p = p;
            if (r0 > r1) { int t = r0; r0 = r1; r1 = t; }
            if (c0 > c1) { int t = c0; c0 = c1; c1 = t; }
            if (r1 >= ps->sh->nr || c1 >= ps->sh->nc) return pl_verr(PLE_REF);
            pl_val_t v = pl_vempty();
            v.t = PLV_RANGE; v.r0 = r0; v.c0 = c0; v.r1 = r1; v.c1 = c1;
            return v;
        }
        const char *s = p;
        while (pl_idchar((unsigned char)*p)) p++;
        int len = (int)(p - s);
        char nm[40];
        pl_normname(s, len, nm, sizeof nm);
        ps->p = p;
        pl_ws(ps);
        if (*ps->p == '(') {
            ps->p++;
            ps->depth++;
            pl_val_t args[PL_MAXARG];
            int na = 0;
            pl_ws(ps);
            if (*ps->p == ')') ps->p++;
            else
                for (;;) {
                    pl_ws(ps);
                    pl_val_t v;
                    if (*ps->p == ';' || *ps->p == ')' || (*ps->p == ',' && !ps->semi)) v = pl_vempty();
                    else v = pl_expr(ps);
                    if (na < PL_MAXARG) args[na++] = v;
                    else ps->bad = 1;
                    pl_ws(ps);
                    if (*ps->p == ';' || (*ps->p == ',' && !ps->semi)) { ps->p++; continue; }
                    if (*ps->p == ')') { ps->p++; break; }
                    if (!*ps->p) break;   /* parêntese que faltou no fim: fechado sozinho */
                    ps->bad = 1;
                    break;
                }
            ps->depth--;
            int id = 0;
            for (unsigned i = 0; i < sizeof pl_funcs / sizeof pl_funcs[0]; i++)
                if (!strcmp(nm, pl_funcs[i].name)) { id = pl_funcs[i].id; break; }
            if (!id) return pl_verr(PLE_NAME);
            return pl_call(ps, id, args, na);
        }
        int b;
        if (pl_word_bool(s, len, &b)) return pl_vbool(b);
        return pl_verr(PLE_NAME);
    }
    ps->bad = 1;
    return pl_verr(PLE_SYNTAX);
}
static pl_val_t pl_postfix(pl_ps_t *ps) {
    pl_val_t v = pl_primary(ps);
    for (;;) {
        pl_ws(ps);
        if (*ps->p != '%') return v;
        ps->p++;
        double x;
        int e = pl_tonum(ps->sh, v, &x);
        v = e ? pl_verr(e) : pl_vnum(x / 100);
    }
}
static pl_val_t pl_unary(pl_ps_t *ps) {
    pl_ws(ps);
    if (*ps->p == '-' || *ps->p == '+') {
        int neg = *ps->p == '-';
        ps->p++;
        pl_val_t v = pl_unary(ps);
        double x;
        int e = pl_tonum(ps->sh, v, &x);
        if (e) return pl_verr(e);
        pl_val_t r = pl_vnum(neg ? -x : x);
        r.hint = pl_scalar(ps->sh, v).hint;
        return r;
    }
    return pl_postfix(ps);
}
static pl_val_t pl_pow(pl_ps_t *ps) {
    pl_val_t a = pl_unary(ps);
    for (;;) {
        pl_ws(ps);
        if (*ps->p != '^') return a;
        ps->p++;
        pl_val_t b = pl_unary(ps);
        double x, y;
        int e = pl_tonum(ps->sh, a, &x);
        if (!e) e = pl_tonum(ps->sh, b, &y);
        if (!e) e = pl_powe(x, y, &x);
        a = e ? pl_verr(e) : pl_vnum(x);
    }
}
static pl_val_t pl_mul(pl_ps_t *ps) {
    pl_val_t a = pl_pow(ps);
    for (;;) {
        pl_ws(ps);
        char op = *ps->p;
        if (op != '*' && op != '/') return a;
        ps->p++;
        pl_val_t b = pl_pow(ps);
        double x, y;
        int e = pl_tonum(ps->sh, a, &x);
        if (!e) e = pl_tonum(ps->sh, b, &y);
        if (!e && op == '/' && y == 0) e = PLE_DIV0;
        a = e ? pl_verr(e) : pl_numres(op == '*' ? x * y : x / y);
    }
}
static pl_val_t pl_add(pl_ps_t *ps) {
    pl_val_t a = pl_mul(ps);
    for (;;) {
        pl_ws(ps);
        char op = *ps->p;
        if (op != '+' && op != '-') return a;
        ps->p++;
        pl_val_t b = pl_mul(ps);
        double x, y;
        int e = pl_tonum(ps->sh, a, &x);
        if (!e) e = pl_tonum(ps->sh, b, &y);
        if (e) { a = pl_verr(e); continue; }
        int ha = pl_scalar(ps->sh, a).hint, hb = pl_scalar(ps->sh, b).hint;
        a = pl_numres(op == '+' ? x + y : x - y);
        /* data ± dias continua data; data - data vira número */
        a.hint = (unsigned char)(ha && !hb ? ha : !ha && hb && op == '+' ? hb : 0);
    }
}
static pl_val_t pl_cat(pl_ps_t *ps) {
    pl_val_t a = pl_add(ps);
    for (;;) {
        pl_ws(ps);
        if (*ps->p != '&') return a;
        ps->p++;
        pl_val_t b = pl_add(ps);
        const char *s1, *s2;
        int n1, n2, e = pl_tostr(ps->sh, a, &s1, &n1);
        if (!e) e = pl_tostr(ps->sh, b, &s2, &n2);
        if (e) { a = pl_verr(e); continue; }
        int base = pl_arena_n;
        const char *d = pl_astr(s1, n1);
        if (d) { pl_arena_n--; if (!pl_astr(s2, n2)) { pl_arena_n = base; d = NULL; } }
        a = d ? pl_vstr(d, n1 + n2) : pl_verr(PLE_VALUE);
    }
}
static pl_val_t pl_expr(pl_ps_t *ps) {
    pl_val_t a = pl_cat(ps);
    for (;;) {
        pl_ws(ps);
        const char *p = ps->p;
        int op;
        if (p[0] == '<' && p[1] == '>') { op = PLO_NE; ps->p += 2; }
        else if (p[0] == '<' && p[1] == '=') { op = PLO_LE; ps->p += 2; }
        else if (p[0] == '>' && p[1] == '=') { op = PLO_GE; ps->p += 2; }
        else if (p[0] == '<') { op = PLO_LT; ps->p++; }
        else if (p[0] == '>') { op = PLO_GT; ps->p++; }
        else if (p[0] == '=') { op = PLO_EQ; ps->p++; }
        else return a;
        pl_val_t b = pl_cat(ps);
        int r, e = pl_compare(pl_scalar(ps->sh, a), pl_scalar(ps->sh, b), &r);
        if (e) { a = pl_verr(e); continue; }
        a = pl_vbool(op == PLO_EQ ? r == 0 : op == PLO_NE ? r != 0 : op == PLO_LT ? r < 0 : op == PLO_LE ? r <= 0 : op == PLO_GT ? r > 0 : r >= 0);
    }
}

/* avalia o texto de uma fórmula (com o "=") e devolve um escalar */
static pl_val_t pl_eval(pl_sheet_t *sh, const char *src) {
    pl_ps_t ps = {sh, src + 1, pl_has_semi(src), 0, 0};
    pl_val_t v = pl_expr(&ps);
    pl_ws(&ps);
    if (*ps.p) ps.bad = 1;
    if (ps.bad) return pl_verr(PLE_SYNTAX);
    v = pl_scalar(sh, v);
    if (v.t == PLV_EMPTY) v = pl_vnum(0);
    return v;
}

/* valor de um literal (sem "="); devolve a dica de formato */
static int pl_literal(pl_cell_t *cl) {
    PL_FREE(cl->str);
    cl->str = NULL;
    cl->hint = 0;
    cl->err = 0;
    const char *s = cl->src;
    int f = PLF_AUTO, b;
    double v;
    if (!s) { cl->vt = PLV_EMPTY; return 0; }
    if (s[0] == '\'') { cl->vt = PLV_STR; return 0; }
    if (pl_parse_number(s, &v, &f)) { cl->vt = PLV_NUM; cl->num = v; return f; }
    if (pl_parse_date(s, &v)) { cl->vt = PLV_NUM; cl->num = v; cl->hint = PLF_DATA; return PLF_DATA; }
    if (pl_word_bool(s, (int)strlen(s), &b)) { cl->vt = PLV_BOOL; cl->num = b; return 0; }
    if (s[0] == '#') for (int e = 1; e < PLE_KINDS; e++) if (!strcmp(s, pl_err_txt[e])) { cl->vt = PLV_ERR; cl->err = (unsigned char)e; return 0; }
    cl->vt = PLV_STR;
    return 0;
}

/* muda o conteúdo cru de uma célula (sem recalcular). Uma entrada com "%", "R$" ou data muda o formato Automático. */
static void pl_set(pl_sheet_t *sh, int r, int c, const char *src) {
    pl_cell_t *cl = pl_get(sh, r, c);
    if (!src || !*src) {
        if (!cl) return;
        PL_FREE(cl->src); PL_FREE(cl->str);
        cl->src = cl->str = NULL;
        cl->vt = PLV_EMPTY;
        if (!cl->fmt && !cl->align && !cl->bold && !cl->fill) { pl_cell_free(cl); sh->c[r * sh->nc + c] = NULL; }
        return;
    }
    cl = pl_at(sh, r, c);
    if (!cl) return;
    char *d = pl_strdup(src);
    if (!d) return;
    PL_FREE(cl->src);
    cl->src = d;
    if (pl_is_formula(d)) { PL_FREE(cl->str); cl->str = NULL; cl->vt = PLV_EMPTY; return; }
    int f = pl_literal(cl);
    if (cl->fmt == PLF_AUTO && f) cl->fmt = (unsigned char)(f == PLF_DATA ? PLF_DATA : f);
}

/* ---------------------------------------------------------------- recálculo */
typedef struct { int r0, c0, r1, c1; } pl_rng_t;

/* chama fn para cada referência ou intervalo da fórmula (fora de textos) */
typedef void (*pl_ref_fn)(void *ctx, int r0, int c0, int r1, int c1);
static void pl_scan_refs(const char *s, pl_ref_fn fn, void *ctx) {
    for (int i = 0; s[i];) {
        unsigned char ch = (unsigned char)s[i];
        if (ch == '"') { i++; while (s[i] && s[i] != '"') i++; if (s[i]) i++; continue; }
        if ((ch == '$' || pl_isalpha(ch)) && (i == 0 || (!pl_idchar((unsigned char)s[i - 1]) && s[i - 1] != '$'))) {
            int r0, c0, r1, c1, n = pl_ref_at(s + i, &r0, &c0, NULL, NULL);
            if (n) {
                i += n;
                r1 = r0; c1 = c0;
                if (s[i] == ':') { int m = pl_ref_at(s + i + 1, &r1, &c1, NULL, NULL); if (m) i += 1 + m; }
                fn(ctx, r0 < r1 ? r0 : r1, c0 < c1 ? c0 : c1, r0 < r1 ? r1 : r0, c0 < c1 ? c1 : c0);
                continue;
            }
        }
        if (pl_idchar(ch)) { while (s[i] && (pl_idchar((unsigned char)s[i]) || s[i] == '$')) i++; continue; }
        i++;
    }
}
typedef struct { pl_rng_t *v; int n, cap, nr, nc; } pl_deps_t;
static void pl_dep_add(void *ctx, int r0, int c0, int r1, int c1) {
    pl_deps_t *d = ctx;
    if (r0 >= d->nr || c0 >= d->nc) return;
    if (r1 >= d->nr) r1 = d->nr - 1;
    if (c1 >= d->nc) c1 = d->nc - 1;
    if (d->n == d->cap) {
        int nc = d->cap ? d->cap * 2 : 64;
        pl_rng_t *q = PL_REALLOC(d->v, sizeof(pl_rng_t) * nc);
        if (!q) return;
        d->v = q; d->cap = nc;
    }
    d->v[d->n].r0 = r0; d->v[d->n].c0 = c0; d->v[d->n].r1 = r1; d->v[d->n].c1 = c1;
    d->n++;
}
static void pl_store(pl_cell_t *cl, pl_val_t v) {
    PL_FREE(cl->str);
    cl->str = NULL;
    cl->vt = v.t;
    cl->err = v.e;
    cl->num = v.n;
    cl->hint = v.hint;
    if (v.t == PLV_STR) {
        cl->str = pl_strdup_n(v.s, v.sn);
        if (!cl->str) { cl->vt = PLV_ERR; cl->err = PLE_VALUE; }
    }
}
/* recalcula todas as fórmulas, na ordem das dependências; ciclo → #CIRC! */
static int pl_recalc(pl_sheet_t *sh) {
    int N = sh->nr * sh->nc, nf = 0;
    int *fid = PL_ALLOC(sizeof(int) * N);
    if (!fid) return 0;
    for (int i = 0; i < N; i++) {
        fid[i] = -1;
        pl_cell_t *cl = sh->c[i];
        if (!cl || !cl->src) continue;
        if (pl_is_formula(cl->src)) fid[i] = nf++;
        else pl_literal(cl);
    }
    if (!nf) { PL_FREE(fid); return 1; }
    int *fl = PL_ALLOC(sizeof(int) * nf), *dstart = PL_ALLOC(sizeof(int) * (nf + 1)), *order = PL_ALLOC(sizeof(int) * nf);
    int *spos = PL_ALLOC(sizeof(int) * nf);
    unsigned char *st = PL_CALLOC(nf, 1), *circ = PL_CALLOC(nf, 1);
    struct pl_frame { int f, di, r, c; } *stk = PL_ALLOC(sizeof(struct pl_frame) * nf);
    pl_deps_t dp = {0};
    dp.nr = sh->nr; dp.nc = sh->nc;
    int ok = fl && dstart && order && spos && st && circ && stk;
    if (ok) {
        for (int i = 0; i < N; i++) if (fid[i] >= 0) fl[fid[i]] = i;
        for (int f = 0; f < nf; f++) { dstart[f] = dp.n; pl_scan_refs(sh->c[fl[f]]->src, pl_dep_add, &dp); }
        dstart[nf] = dp.n;
        int no = 0;
        for (int f0 = 0; f0 < nf; f0++) {
            if (st[f0]) continue;
            int sp = 0;
            stk[sp].f = f0; stk[sp].di = dstart[f0]; stk[sp].r = -1; stk[sp].c = 0;
            st[f0] = 1; spos[f0] = sp; sp++;
            while (sp > 0) {
                struct pl_frame *fr = &stk[sp - 1];
                int g = -1;
                while (fr->di < dstart[fr->f + 1]) {
                    pl_rng_t *R = &dp.v[fr->di];
                    if (fr->r < 0) { fr->r = R->r0; fr->c = R->c0; }
                    else if (++fr->c > R->c1) { fr->c = R->c0; fr->r++; }
                    if (fr->r > R->r1) { fr->di++; fr->r = -1; continue; }
                    int id = fid[fr->r * sh->nc + fr->c];
                    if (id >= 0) { g = id; break; }
                }
                if (g < 0) { st[fr->f] = 2; order[no++] = fr->f; sp--; continue; }
                if (st[g] == 0) {
                    stk[sp].f = g; stk[sp].di = dstart[g]; stk[sp].r = -1; stk[sp].c = 0;
                    st[g] = 1; spos[g] = sp; sp++;
                } else if (st[g] == 1) {
                    for (int k = spos[g]; k < sp; k++) circ[stk[k].f] = 1;
                }
            }
        }
        for (int k = 0; k < no; k++) {
            int f = order[k];
            pl_cell_t *cl = sh->c[fl[f]];
            pl_arena_n = 0;
            pl_store(cl, circ[f] ? pl_verr(PLE_CIRC) : pl_eval(sh, cl->src));
        }
    }
    PL_FREE(fid); PL_FREE(fl); PL_FREE(dstart); PL_FREE(order); PL_FREE(spos); PL_FREE(st); PL_FREE(circ); PL_FREE(stk); PL_FREE(dp.v);
    return ok;
}

/* texto exibido da célula; devolve o alinhamento natural (números à direita, texto à esquerda, lógicos e erros ao centro) */
static int pl_display(pl_sheet_t *sh, int r, int c, char *out, int n) {
    pl_cell_t *cl = pl_get(sh, r, c);
    out[0] = 0;
    if (!cl || !cl->src) return PLA_ESQ;
    switch (cl->vt) {
    case PLV_NUM: pl_fmt_value(cl->num, cl->fmt != PLF_AUTO ? cl->fmt : cl->hint, out, n); return PLA_DIR;
    case PLV_BOOL: snprintf(out, n, "%s", cl->num != 0 ? "VERDADEIRO" : "FALSO"); return PLA_CENTRO;
    case PLV_ERR: snprintf(out, n, "%s", pl_err_txt[cl->err < PLE_KINDS ? cl->err : PLE_VALUE]); return PLA_CENTRO;
    case PLV_STR: snprintf(out, n, "%s", pl_cell_text(cl)); return PLA_ESQ;
    }
    return PLA_ESQ;
}

/* ============================================================ reescrita de referências */
typedef int (*pl_xform_fn)(void *ctx, int *r0, int *c0, int *r1, int *c1, const int *abs4, int range);
/* reescreve as referências do texto; uma referência que sai da grade vira #REF! (o intervalo inteiro) */
static char *pl_rewrite(const char *s, pl_xform_fn fn, void *ctx) {
    pl_buf_t b = {0};
    pl_binit(&b);
    for (int i = 0; s[i];) {
        unsigned char ch = (unsigned char)s[i];
        if (ch == '"') {
            int j = i + 1;
            while (s[j] && s[j] != '"') j++;
            if (s[j]) j++;
            pl_bput(&b, s + i, j - i);
            i = j;
            continue;
        }
        if ((ch == '$' || pl_isalpha(ch)) && (i == 0 || (!pl_idchar((unsigned char)s[i - 1]) && s[i - 1] != '$'))) {
            int r0, c0, r1, c1, a[4] = {0, 0, 0, 0};
            int n = pl_ref_at(s + i, &r0, &c0, &a[0], &a[1]);
            if (n) {
                int j = i + n, range = 0;
                r1 = r0; c1 = c0;
                if (s[j] == ':') { int m = pl_ref_at(s + j + 1, &r1, &c1, &a[2], &a[3]); if (m) { j += 1 + m; range = 1; } }
                if (fn(ctx, &r0, &c0, &r1, &c1, a, range)) {
                    pl_put_ref(&b, r0, c0, a[0], a[1]);
                    if (range) { pl_bputc(&b, ':'); pl_put_ref(&b, r1, c1, a[2], a[3]); }
                } else pl_bputs(&b, pl_err_txt[PLE_REF]);
                i = j;
                continue;
            }
        }
        if (pl_idchar(ch)) {
            int j = i;
            while (s[j] && (pl_idchar((unsigned char)s[j]) || s[j] == '$')) j++;
            pl_bput(&b, s + i, j - i);
            i = j;
            continue;
        }
        pl_bputc(&b, (char)ch);
        i++;
    }
    return b.p;
}
typedef struct { int dr, dc, nr, nc; } pl_shift_t;
static int pl_xshift(void *ctx, int *r0, int *c0, int *r1, int *c1, const int *a, int range) {
    pl_shift_t *t = ctx;
    if (!a[0]) *r0 += t->dr;
    if (!a[1]) *c0 += t->dc;
    if (!a[2]) *r1 += t->dr;
    if (!a[3]) *c1 += t->dc;
    if (!range) { *r1 = *r0; *c1 = *c0; }
    return *r0 >= 0 && *c0 >= 0 && *r1 >= 0 && *c1 >= 0 && *r0 < t->nr && *r1 < t->nr && *c0 < t->nc && *c1 < t->nc;
}
/* fórmula copiada de (r, c) para (r + dr, c + dc): referências relativas andam junto (kfree/free no retorno) */
static char *pl_shift_refs(const char *src, int dr, int dc, int nr, int nc) {
    pl_shift_t t = {dr, dc, nr, nc};
    return pl_rewrite(src, pl_xshift, &t);
}
typedef struct { int axis, at, cnt; } pl_struct_t;
static int pl_xstruct(void *ctx, int *r0, int *c0, int *r1, int *c1, const int *a, int range) {
    pl_struct_t *t = ctx;
    (void)a;
    int *p0 = t->axis ? c0 : r0, *p1 = t->axis ? c1 : r1;
    if (!range) {
        if (t->cnt > 0) { if (*p0 >= t->at) *p0 += t->cnt; }
        else {
            int n = -t->cnt;
            if (*p0 >= t->at + n) *p0 -= n;
            else if (*p0 >= t->at) return 0;
        }
        *r1 = *r0; *c1 = *c0;
        return 1;
    }
    int *lo = *p0 <= *p1 ? p0 : p1, *hi = *p0 <= *p1 ? p1 : p0;
    if (t->cnt > 0) {
        if (*lo >= t->at) *lo += t->cnt;
        if (*hi >= t->at) *hi += t->cnt;
        return 1;
    }
    int n = -t->cnt, d0 = t->at, d1 = t->at + n;
    int nl = *lo >= d1 ? *lo - n : *lo >= d0 ? d0 : *lo;
    int nh = *hi >= d1 ? *hi - n : *hi >= d0 ? d0 - 1 : *hi;
    if (nh < nl) return 0;
    *lo = nl; *hi = nh;
    return 1;
}
/* referências depois de inserir (cnt > 0) ou apagar (cnt < 0) linhas (axis 0) ou colunas (axis 1) em at */
static char *pl_struct_refs(const char *src, int axis, int at, int cnt) {
    pl_struct_t t = {axis, at, cnt};
    return pl_rewrite(src, pl_xstruct, &t);
}
static void pl_fix_all(pl_sheet_t *sh, int axis, int at, int cnt) {
    for (int i = 0; i < sh->nr * sh->nc; i++) {
        pl_cell_t *cl = sh->c[i];
        if (!cl || !pl_is_formula(cl->src)) continue;
        char *n = pl_struct_refs(cl->src, axis, at, cnt);
        if (n) { PL_FREE(cl->src); cl->src = n; }
    }
}
/* insere cnt linhas (axis 0) ou colunas (axis 1) antes de at; a grade cresce */
static int pl_insert(pl_sheet_t *sh, int axis, int at, int cnt) {
    if (cnt <= 0) return 0;
    int onr = sh->nr, onc = sh->nc;
    if (!pl_resize(sh, onr + (axis ? 0 : cnt), onc + (axis ? cnt : 0))) return 0;
    if (axis == 0) {
        cnt = sh->nr - onr;
        for (int r = sh->nr - 1; r >= at + cnt; r--)
            for (int c = 0; c < sh->nc; c++) { sh->c[r * sh->nc + c] = sh->c[(r - cnt) * sh->nc + c]; sh->c[(r - cnt) * sh->nc + c] = NULL; }
    } else {
        cnt = sh->nc - onc;
        for (int r = 0; r < sh->nr; r++)
            for (int c = sh->nc - 1; c >= at + cnt; c--) { sh->c[r * sh->nc + c] = sh->c[r * sh->nc + c - cnt]; sh->c[r * sh->nc + c - cnt] = NULL; }
        for (int c = sh->nc - 1; c >= at + cnt; c--) sh->colw[c] = sh->colw[c - cnt];
        for (int c = at; c < at + cnt && c < sh->nc; c++) sh->colw[c] = PL_COLW;
    }
    if (cnt > 0) pl_fix_all(sh, axis, at, cnt);
    return 1;
}
/* apaga cnt linhas/colunas a partir de at; a grade mantém o tamanho (entram vazias no fim) */
static int pl_delete(pl_sheet_t *sh, int axis, int at, int cnt) {
    int lim = axis ? sh->nc : sh->nr;
    if (at < 0 || at >= lim || cnt <= 0) return 0;
    if (at + cnt > lim) cnt = lim - at;
    if (axis == 0) {
        for (int r = at; r < at + cnt; r++) for (int c = 0; c < sh->nc; c++) { pl_cell_free(sh->c[r * sh->nc + c]); sh->c[r * sh->nc + c] = NULL; }
        for (int r = at; r < sh->nr; r++)
            for (int c = 0; c < sh->nc; c++) {
                int from = r + cnt;
                sh->c[r * sh->nc + c] = from < sh->nr ? sh->c[from * sh->nc + c] : NULL;
                if (from < sh->nr) sh->c[from * sh->nc + c] = NULL;
            }
    } else {
        for (int r = 0; r < sh->nr; r++) {
            for (int c = at; c < at + cnt; c++) { pl_cell_free(sh->c[r * sh->nc + c]); sh->c[r * sh->nc + c] = NULL; }
            for (int c = at; c < sh->nc; c++) {
                int from = c + cnt;
                sh->c[r * sh->nc + c] = from < sh->nc ? sh->c[r * sh->nc + from] : NULL;
                if (from < sh->nc) sh->c[r * sh->nc + from] = NULL;
            }
        }
        for (int c = at; c < sh->nc; c++) sh->colw[c] = c + cnt < sh->nc ? sh->colw[c + cnt] : PL_COLW;
    }
    pl_fix_all(sh, axis, at, -cnt);
    return 1;
}

/* ============================================================ copiar, colar, preencher, ordenar */
typedef struct { int h, w, r0, c0; pl_cell_t *cells; } pl_clip_t;
static void pl_clip_free(pl_clip_t *k) {
    if (!k) return;
    for (int i = 0; i < k->h * k->w; i++) PL_FREE(k->cells[i].src);
    PL_FREE(k->cells);
    PL_FREE(k);
}
static pl_clip_t *pl_clip_copy(pl_sheet_t *sh, int r0, int c0, int r1, int c1) {
    pl_clip_t *k = PL_CALLOC(1, sizeof(pl_clip_t));
    if (!k) return NULL;
    k->h = r1 - r0 + 1; k->w = c1 - c0 + 1; k->r0 = r0; k->c0 = c0;
    k->cells = PL_CALLOC((unsigned)(k->h * k->w), sizeof(pl_cell_t));
    if (!k->cells) { PL_FREE(k); return NULL; }
    for (int i = 0; i < k->h; i++)
        for (int j = 0; j < k->w; j++) {
            pl_cell_t *s = pl_get(sh, r0 + i, c0 + j), *d = &k->cells[i * k->w + j];
            if (!s) continue;
            d->src = pl_strdup(s->src);
            d->fmt = s->fmt; d->align = s->align; d->bold = s->bold; d->fill = s->fill;
        }
    return k;
}
/* põe uma célula (conteúdo e formatação) em (r, c); fórmula com referências deslocadas por (dr, dc) */
static void pl_put_cell(pl_sheet_t *sh, int r, int c, const pl_cell_t *s, int dr, int dc) {
    if (r < 0 || c < 0 || r >= sh->nr || c >= sh->nc) return;
    char *src = NULL;
    if (s->src) src = pl_is_formula(s->src) ? pl_shift_refs(s->src, dr, dc, sh->nr, sh->nc) : pl_strdup(s->src);
    pl_cell_t *d = pl_at(sh, r, c);
    if (!d) { PL_FREE(src); return; }
    d->fmt = s->fmt; d->align = s->align; d->bold = s->bold; d->fill = s->fill;
    pl_set(sh, r, c, src);      /* sem conteúdo nem formatação, a célula some */
    PL_FREE(src);
}
static void pl_clip_paste(pl_sheet_t *sh, const pl_clip_t *k, int r, int c) {
    for (int i = 0; i < k->h; i++)
        for (int j = 0; j < k->w; j++) pl_put_cell(sh, r + i, c + j, &k->cells[i * k->w + j], r - k->r0, c - k->c0);
}
/* ⌘D: a primeira linha da seleção desce para as outras (seleção de uma linha só: copia a de cima) */
static void pl_fill_down(pl_sheet_t *sh, int r0, int c0, int r1, int c1) {
    int from = r0, t0 = r0 + 1;
    if (r0 == r1) { if (r0 == 0) return; from = r0 - 1; t0 = r0; }
    for (int c = c0; c <= c1; c++) {
        pl_cell_t *s = pl_get(sh, from, c), empty;
        memset(&empty, 0, sizeof empty);
        if (!s) s = &empty;
        pl_cell_t cp = *s;
        cp.src = pl_strdup(s->src);
        for (int r = t0; r <= r1; r++) pl_put_cell(sh, r, c, &cp, r - from, 0);
        PL_FREE(cp.src);
    }
}
/* ordena as linhas r0..r1 (colunas c0..c1) pela coluna key; vazias ficam no fim. Estável. */
static int pl_sort_cmp(pl_sheet_t *sh, int ra, int rb, int key, int desc) {
    pl_val_t a = pl_cellv(sh, ra, key), b = pl_cellv(sh, rb, key);
    int ea = a.t == PLV_EMPTY, eb = b.t == PLV_EMPTY;
    if (ea || eb) return ea - eb;
    if (a.t == PLV_ERR || b.t == PLV_ERR) return (a.t == PLV_ERR) - (b.t == PLV_ERR);
    int r = 0;
    pl_compare(a, b, &r);
    return desc ? -r : r;
}
static void pl_sort(pl_sheet_t *sh, int r0, int c0, int r1, int c1, int key, int desc) {
    int n = r1 - r0 + 1, w = c1 - c0 + 1;
    if (n < 2 || key < 0 || key >= sh->nc) return;
    int *idx = PL_ALLOC(sizeof(int) * n), *tmp = PL_ALLOC(sizeof(int) * n);
    pl_cell_t **old = PL_ALLOC(sizeof(pl_cell_t *) * n * w);
    if (!idx || !tmp || !old) { PL_FREE(idx); PL_FREE(tmp); PL_FREE(old); return; }
    for (int i = 0; i < n; i++) idx[i] = r0 + i;
    /* merge sort de baixo para cima */
    for (int width = 1; width < n; width *= 2) {
        for (int lo = 0; lo < n; lo += 2 * width) {
            int mid = lo + width < n ? lo + width : n, hi = lo + 2 * width < n ? lo + 2 * width : n, i = lo, j = mid, k = lo;
            while (i < mid && j < hi) tmp[k++] = pl_sort_cmp(sh, idx[j], idx[i], key, desc) < 0 ? idx[j++] : idx[i++];
            while (i < mid) tmp[k++] = idx[i++];
            while (j < hi) tmp[k++] = idx[j++];
        }
        int *t = idx; idx = tmp; tmp = t;
    }
    for (int i = 0; i < n; i++) for (int j = 0; j < w; j++) { old[i * w + j] = sh->c[(r0 + i) * sh->nc + c0 + j]; }
    for (int i = 0; i < n; i++) {
        int from = idx[i] - r0;
        for (int j = 0; j < w; j++) {
            pl_cell_t *cl = old[from * w + j];
            sh->c[(r0 + i) * sh->nc + c0 + j] = cl;
            if (cl && pl_is_formula(cl->src) && from != i) {
                char *s = pl_shift_refs(cl->src, i - from, 0, sh->nr, sh->nc);
                if (s) { PL_FREE(cl->src); cl->src = s; }
            }
        }
    }
    PL_FREE(idx); PL_FREE(tmp); PL_FREE(old);
}

/* ============================================================ texto: CSV, TSV, formato nativo */
/* um campo CSV a partir de *pp; devolve 0 = vem outro campo, 1 = fim da linha, 2 = fim do texto */
static int pl_csv_field(const char **pp, const char *end, char sep, pl_buf_t *out) {
    const char *p = *pp;
    out->len = 0;
    if (out->p) out->p[0] = 0;
    int r = 2;
    if (p < end && *p == '"') {
        p++;
        while (p < end) {
            if (*p == '"') { if (p + 1 < end && p[1] == '"') { pl_bputc(out, '"'); p += 2; continue; } p++; break; }
            pl_bputc(out, *p++);
        }
        while (p < end && *p != sep && *p != '\n' && *p != '\r') pl_bputc(out, *p++);   /* texto depois da aspa: tolera */
    } else
        while (p < end && *p != sep && *p != '\n' && *p != '\r') pl_bputc(out, *p++);
    if (p < end && *p == sep) { p++; r = 0; }
    else if (p < end && (*p == '\r' || *p == '\n')) { if (*p == '\r' && p + 1 < end && p[1] == '\n') p++; p++; r = 1; }
    *pp = p;
    return r;
}
static char pl_csv_detect(const char *s, int n) {
    int q = 0, semi = 0, comma = 0, tab = 0;
    for (int i = 0; i < n; i++) {
        if (s[i] == '"') q = !q;
        else if (!q && (s[i] == '\n' || s[i] == '\r')) break;
        else if (!q && s[i] == ';') semi++;
        else if (!q && s[i] == ',') comma++;
        else if (!q && s[i] == '\t') tab++;
    }
    if (tab > semi && tab > comma) return '\t';
    if (semi >= comma && semi) return ';';
    if (comma) return ',';
    return ';';
}
/* lê texto separado (sep 0 = detectar) a partir de (r0, c0), cada campo como se fosse digitado; devolve as linhas lidas */
static int pl_read_delim(pl_sheet_t *sh, const char *buf, int len, char sep, int r0, int c0, int *wout) {
    const char *p = buf, *end = buf + len;
    if (len >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
    if (!sep) sep = pl_csv_detect(p, (int)(end - p));
    pl_buf_t f = {0};
    int r = r0, c = c0, w = 0;
    while (p < end) {
        int k = pl_csv_field(&p, end, sep, &f);
        if (r >= sh->nr || c >= sh->nc) {
            int nr = sh->nr, nc = sh->nc;
            while (r >= nr) nr += 500;
            while (c >= nc) nc += 26;
            pl_resize(sh, nr, nc);
        }
        if (r < sh->nr && c < sh->nc) pl_set(sh, r, c, f.len ? f.p : NULL);
        if (c - c0 + 1 > w) w = c - c0 + 1;
        if (k == 0) c++;
        else { r++; c = c0; if (k == 2) break; }
    }
    PL_FREE(f.p);
    if (wout) *wout = w;
    return r - r0 + (c > c0 ? 1 : 0);
}
static int pl_load_csv(pl_sheet_t *sh, const char *buf, int len) {
    pl_clear(sh);
    if (sh->nr < PL_ROWS || sh->nc < PL_COLS) pl_resize(sh, sh->nr < PL_ROWS ? PL_ROWS : sh->nr, sh->nc < PL_COLS ? PL_COLS : sh->nc);
    pl_read_delim(sh, buf, len, 0, 0, 0, NULL);
    pl_recalc(sh);
    return 1;
}
static void pl_put_field(pl_buf_t *b, const char *t, char sep) {
    int q = 0, n = (int)strlen(t);
    for (int i = 0; i < n; i++) if (t[i] == sep || t[i] == '"' || t[i] == '\n' || t[i] == '\r') q = 1;
    if (n && (t[0] == ' ' || t[n - 1] == ' ')) q = 1;
    if (!q) { pl_bput(b, t, n); return; }
    pl_bputc(b, '"');
    for (int i = 0; i < n; i++) { if (t[i] == '"') pl_bputc(b, '"'); pl_bputc(b, t[i]); }
    pl_bputc(b, '"');
}
/* texto exibido de um intervalo, separado por sep, linhas com eol (CSV: "\r\n"; área de transferência: "\n") */
static char *pl_range_text(pl_sheet_t *sh, int r0, int c0, int r1, int c1, char sep, const char *eol, int *len) {
    pl_buf_t b = {0};
    char t[512];
    pl_binit(&b);
    for (int r = r0; r <= r1; r++) {
        for (int c = c0; c <= c1; c++) {
            if (c > c0) pl_bputc(&b, sep);
            pl_display(sh, r, c, t, sizeof t);
            pl_cell_t *cl = pl_get(sh, r, c);
            if (cl && cl->vt == PLV_STR) {
                const char *full = pl_cell_text(cl);   /* texto longo: inteiro, não o recorte de 512 bytes */
                if (full[0] == '=' || full[0] == '\'') { pl_bputc(&b, '\''); }
                pl_put_field(&b, full, sep);
            } else pl_put_field(&b, t, sep);
        }
        if (r < r1 || eol[0] == '\r') pl_bputs(&b, eol);
    }
    if (len) *len = b.len;
    return b.p;
}
static char *pl_save_csv(pl_sheet_t *sh, char sep, int *len) {
    int mr, mc;
    pl_extent(sh, &mr, &mc);
    if (mr < 0) { if (len) *len = 0; return pl_strdup(""); }
    return pl_range_text(sh, 0, 0, mr, mc, sep, "\r\n", len);
}
static void pl_esc(pl_buf_t *b, const char *s) {
    for (; s && *s; s++) {
        if (*s == '\n') pl_bputs(b, "\\n");
        else if (*s == '\t') pl_bputs(b, "\\t");
        else if (*s == '\r') pl_bputs(b, "\\r");
        else if (*s == '\\') pl_bputs(b, "\\\\");
        else pl_bputc(b, *s);
    }
}
static void pl_unesc(char *s) {
    char *o = s;
    for (; *s; s++) {
        if (*s == '\\' && s[1]) { s++; *o++ = *s == 'n' ? '\n' : *s == 't' ? '\t' : *s == 'r' ? '\r' : *s; }
        else *o++ = *s;
    }
    *o = 0;
}
/* formato nativo (.planilha): texto UTF-8, uma linha por registro, campos com \t */
static char *pl_save_native(pl_sheet_t *sh, int *len) {
    pl_buf_t b = {0};
    pl_bputs(&b, "# mOS Planilha 1\nT\t");
    pl_bint(&b, sh->nr); pl_bputc(&b, '\t'); pl_bint(&b, sh->nc); pl_bputc(&b, '\n');
    for (int c = 0; c < sh->nc; c++)
        if (sh->colw[c] != PL_COLW) { pl_bputs(&b, "W\t"); pl_bint(&b, c); pl_bputc(&b, '\t'); pl_bint(&b, sh->colw[c]); pl_bputc(&b, '\n'); }
    for (int r = 0; r < sh->nr; r++)
        for (int c = 0; c < sh->nc; c++) {
            pl_cell_t *cl = sh->c[r * sh->nc + c];
            if (!cl) continue;
            pl_bputs(&b, "C\t");
            pl_bint(&b, r); pl_bputc(&b, '\t'); pl_bint(&b, c); pl_bputc(&b, '\t');
            pl_bint(&b, cl->fmt); pl_bputc(&b, '\t'); pl_bint(&b, cl->align); pl_bputc(&b, '\t');
            pl_bint(&b, cl->bold); pl_bputc(&b, '\t'); pl_bint(&b, (pl_i64)cl->fill); pl_bputc(&b, '\t');
            pl_bputs(&b, cl->src ? "=" : "-");     /* marca: tem conteúdo ou só formatação */
            pl_esc(&b, cl->src);
            pl_bputc(&b, '\n');
        }
    if (len) *len = b.len;
    return b.p;
}
static int pl_is_native(const char *buf, int len) { return len >= 14 && !strncmp(buf, "# mOS Planilha", 14); }
static int pl_load_native(pl_sheet_t *sh, const char *buf, int len) {
    if (!pl_is_native(buf, len)) return 0;
    char *t = pl_strdup_n(buf, len);
    if (!t) return 0;
    pl_clear(sh);
    char *cur = t;
    while (*cur) {
        char *ln = cur, *nl = strchr(cur, '\n');
        if (nl) { *nl = 0; cur = nl + 1; } else cur += strlen(cur);
        char *f[8];
        int n = 0;
        f[n++] = ln;
        for (char *q = ln; *q && n < 8; q++) if (*q == '\t') { *q = 0; f[n++] = q + 1; }
        if (ln[0] == 'T' && n >= 3) {
            int nr = pl_atoi(f[1]), nc = pl_atoi(f[2]);
            pl_resize(sh, nr < 1 ? PL_ROWS : nr, nc < 1 ? PL_COLS : nc);
        } else if (ln[0] == 'W' && n >= 3) {
            int c = pl_atoi(f[1]), w = pl_atoi(f[2]);
            if (c >= 0 && c < sh->nc && w >= 16 && w <= 2000) sh->colw[c] = w;
        } else if (ln[0] == 'C' && n >= 8) {
            int r = pl_atoi(f[1]), c = pl_atoi(f[2]);
            pl_cell_t *cl = pl_at(sh, r, c);
            if (!cl) continue;
            int fm = pl_atoi(f[3]), al = pl_atoi(f[4]);
            cl->fmt = (unsigned char)(fm >= 0 && fm < PLF_KINDS ? fm : 0);
            cl->align = (unsigned char)(al >= 0 && al <= PLA_DIR ? al : 0);
            cl->bold = (unsigned char)(pl_atoi(f[5]) != 0);
            cl->fill = pl_atou(f[6]);
            if (f[7][0] == '=') {
                pl_unesc(f[7] + 1);
                int fmt = cl->fmt;
                pl_set(sh, r, c, f[7] + 1);
                if ((cl = pl_get(sh, r, c))) cl->fmt = (unsigned char)fmt;
            }
        }
    }
    PL_FREE(t);
    pl_recalc(sh);
    return 1;
}
