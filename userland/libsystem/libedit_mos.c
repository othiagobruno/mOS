/*
 * mOS libSystem — a API nativa do libedit (/usr/lib/libedit.3.dylib, <histedit.h>): history(3), editline(3) e o
 * tokenizador. O bc e outros utilitários do macOS chamam el_init/el_gets/el_set/el_source/history direto, sem a
 * camada de readline (essa fica em readline_mos.c). Implementação própria, sem código do NetBSD; o comportamento
 * segue o libedit do macOS 26, conferido com tools/libedit_hosttest.c (mesmo programa contra os dois).
 *
 *   - history: lista do mais novo (H_FIRST) ao mais velho (H_LAST), números de evento crescentes, tamanho máximo
 *     (0 no começo: a entrada é aceita e sai na hora), única, add/append/del/replace, dados por entrada, os
 *     mesmos códigos e textos de erro, H_LOAD/H_SAVE no formato "_HiStOrY_V2_" com vis(3) (VIS_WHITE).
 *   - editline: o terminal do mOS já edita a linha no modo canônico, então el_gets lê a linha pronta. Num terminal
 *     (entrada e saída tty) mostra o prompt e lê também o que el_push guardou; fora dele (arquivo, pipe) lê do
 *     descritor como o libedit faz em NO_TTY, sem prompt. Teclas (EL_BIND, bind, settc...) são aceitas e não mudam
 *     nada, porque não há editor de linha próprio. el_source/el_parse entendem "prog:comando", edit e history.
 *   - tokenizador: aspas simples e duplas, barra invertida, separadores próprios, cursor do tok_line.
 * As variantes largas (el_w*, history_w*, tok_w*) usam wchar_t de 32 bits; o texto estreito é UTF-8 (byte
 * inválido vira U+DC80+byte e volta igual).
 */
#ifdef MOS_HOST_TEST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <errno.h>
#define LE_ERRNO errno
#else
#include "sys.h"
#include <stdarg.h>
typedef void FILE;
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
size_t strlen(const char *s);
char *strdup(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
int fputs(const char *s, FILE *f);
int fputc(int c, FILE *f);
int fflush(FILE *f);
FILE *fopen(const char *p, const char *m);
int fclose(FILE *f);
char *fgets(char *b, int n, FILE *f);
int fileno(FILE *f);
int isatty(int fd);
long read(int fd, void *b, size_t n);
char *getenv(const char *n);
long strtol(const char *s, char **e, int b);
int snprintf(char *b, size_t n, const char *fmt, ...);
char *rl_filename_completion_function(const char *text, int state);
#define LE_ERRNO cx_errno
#ifndef EINTR
#define EINTR 4
#endif
#endif

typedef int lw_t;                     /* wchar_t do Darwin: 32 bits com sinal */
typedef struct { int num; const void *str; } hev_t;   /* HistEvent e HistEventW têm o mesmo leiaute */

/* ------------------------------------------------------------------ UTF-8 <-> lw_t */
static size_t u8_dec(const unsigned char *s, size_t n, lw_t *out) {
    unsigned c = s[0];
    if (c < 0x80) { *out = (lw_t)c; return 1; }
    int k = c >= 0xF0 && c < 0xF5 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 && c < 0xE0 ? 1 : 0;
    if (!k || k >= (int)n) { *out = 0xDC00 + (lw_t)c; return 1; }
    unsigned v = c & (0x3F >> k);
    for (int i = 1; i <= k; i++) {
        if ((s[i] & 0xC0) != 0x80) { *out = 0xDC00 + (lw_t)c; return 1; }
        v = (v << 6) | (s[i] & 0x3F);
    }
    if ((k == 2 && (v < 0x800 || (v >= 0xD800 && v < 0xE000))) || (k == 3 && (v < 0x10000 || v > 0x10FFFF))) {
        *out = 0xDC00 + (lw_t)c; return 1;
    }
    *out = (lw_t)v;
    return (size_t)k + 1;
}
static size_t u8_enc(lw_t w, char *o) {
    unsigned v = (unsigned)w;
    if (v >= 0xDC80 && v < 0xDD00) { o[0] = (char)(v - 0xDC00); return 1; }
    if (v < 0x80) { o[0] = (char)v; return 1; }
    if (v < 0x800) { o[0] = (char)(0xC0 | (v >> 6)); o[1] = (char)(0x80 | (v & 0x3F)); return 2; }
    if (v < 0x10000) { o[0] = (char)(0xE0 | (v >> 12)); o[1] = (char)(0x80 | ((v >> 6) & 0x3F)); o[2] = (char)(0x80 | (v & 0x3F)); return 3; }
    if (v > 0x10FFFF) { o[0] = '?'; return 1; }
    o[0] = (char)(0xF0 | (v >> 18)); o[1] = (char)(0x80 | ((v >> 12) & 0x3F));
    o[2] = (char)(0x80 | ((v >> 6) & 0x3F)); o[3] = (char)(0x80 | (v & 0x3F));
    return 4;
}
static size_t wlen(const lw_t *w) { size_t n = 0; while (w[n]) n++; return n; }
/* UTF-8 novo (malloc) a partir de n unidades largas */
static char *w2u(const lw_t *w, size_t n) {
    char *o = malloc(n * 4 + 1);
    if (!o) return 0;
    size_t k = 0;
    for (size_t i = 0; i < n; i++) k += u8_enc(w[i], o + k);
    o[k] = 0;
    return o;
}
/* largo novo (malloc) a partir de UTF-8; *pn = unidades */
static lw_t *u2w(const char *s, size_t *pn) {
    size_t n = strlen(s), k = 0;
    lw_t *o = malloc((n + 1) * sizeof *o);
    if (!o) return 0;
    for (size_t i = 0; i < n;) i += u8_dec((const unsigned char *)s + i, n - i, &o[k++]);
    o[k] = 0;
    if (pn) *pn = k;
    return o;
}

/* ================================================================== history(3) */
enum { H_FUNC, H_SETSIZE, H_GETSIZE, H_FIRST, H_LAST, H_PREV, H_NEXT, H_SET, H_CURR, H_ADD, H_ENTER, H_APPEND,
       H_END, H_NEXT_STR, H_PREV_STR, H_NEXT_EVENT, H_PREV_EVENT, H_LOAD, H_SAVE, H_CLEAR, H_SETUNIQUE,
       H_GETUNIQUE, H_DEL, H_NEXT_EVDATA, H_DELDATA, H_REPLACE };
enum { HE_OK, HE_UNKNOWN, HE_MALLOC, HE_FIRST_NOTFOUND, HE_LAST_NOTFOUND, HE_EMPTY_LIST, HE_END_REACHED,
       HE_START_REACHED, HE_CURR_INVALID, HE_NOT_FOUND, HE_HIST_READ, HE_HIST_WRITE, HE_PARAM_MISSING,
       HE_SIZE_NEGATIVE, HE_NOT_ALLOWED, HE_BAD_PARAM, HE_N };
static const char *const he_txt[HE_N] = {
    "OK", "unknown error", "malloc() failed", "first event not found", "last event not found", "empty list",
    "no next event", "no previous event", "current event is invalid", "event not found",
    "can't read history from file", "can't write history", "required parameter(s) not supplied",
    "history size negative", "function not allowed with other history-functions-set the default",
    "bad parameters",
};
static lw_t he_wtxt[HE_N][72];
static const lw_t wempty[1];
static const char cookie[] = "_HiStOrY_V2_";

/* nx anda para o mais velho (H_NEXT), pv para o mais novo (H_PREV); a sentinela fecha o círculo:
 * l.nx é o mais novo (H_FIRST) e l.pv o mais velho (H_LAST) */
typedef struct hent { struct hent *nx, *pv; char *s; lw_t *w; void *data; int num; } hent;
typedef struct hist {
    hent l, *cur;
    int n, max, eventid, uniq, ent, wide;
    char *del_s; lw_t *del_w;          /* texto devolvido por H_DEL/H_DELDATA: vale até a próxima remoção */
} hist;

static void ev_err(hist *h, hev_t *ev, int code) {
    ev->num = code;
    if (!h->wide) { ev->str = he_txt[code]; return; }
    if (!he_wtxt[code][0]) for (int i = 0; he_txt[code][i] && i < 71; i++) he_wtxt[code][i] = (unsigned char)he_txt[code][i];
    ev->str = he_wtxt[code];
}
static void ev_ent(hist *h, hev_t *ev, hent *e) { ev->num = e->num; ev->str = h->wide ? (const void *)e->w : e->s; }
static int ent_text(hist *h, hent *e, char *s) {
    lw_t *w = 0;
    if (h->wide && !(w = u2w(s, 0))) { free(s); return -1; }
    free(e->s); free(e->w);
    e->s = s; e->w = w;
    return 0;
}
static void h_unlink(hist *h, hent *e) {
    if (h->cur == e) { h->cur = e->pv; if (h->cur == &h->l) h->cur = e->nx; }
    e->pv->nx = e->nx; e->nx->pv = e->pv;
    h->n--;
}
static void h_free_ent(hent *e) { free(e->s); free(e->w); free(e); }
static void h_trim(hist *h) { while (h->n > h->max && h->n > 0) { hent *o = h->l.pv; h_unlink(h, o); h_free_ent(o); } }
static void h_keep_deleted(hist *h, hev_t *ev, hent *e) {
    free(h->del_s); free(h->del_w);
    h->del_s = e->s; h->del_w = e->w; e->s = 0; e->w = 0;
    ev->num = e->num;
    ev->str = h->wide ? (const void *)h->del_w : h->del_s;
}

static int h_first(hist *h, hev_t *ev) { h->cur = h->l.nx; if (h->cur == &h->l) { ev_err(h, ev, HE_FIRST_NOTFOUND); return -1; } ev_ent(h, ev, h->cur); return 0; }
static int h_last(hist *h, hev_t *ev) { h->cur = h->l.pv; if (h->cur == &h->l) { ev_err(h, ev, HE_LAST_NOTFOUND); return -1; } ev_ent(h, ev, h->cur); return 0; }
static int h_next(hist *h, hev_t *ev) {
    if (h->cur == &h->l) { ev_err(h, ev, HE_EMPTY_LIST); return -1; }
    if (h->cur->nx == &h->l) { ev_err(h, ev, HE_END_REACHED); return -1; }
    h->cur = h->cur->nx; ev_ent(h, ev, h->cur); return 0;
}
static int h_prev(hist *h, hev_t *ev) {
    if (h->cur == &h->l) { ev_err(h, ev, h->n > 0 ? HE_END_REACHED : HE_EMPTY_LIST); return -1; }
    if (h->cur->pv == &h->l) { ev_err(h, ev, HE_START_REACHED); return -1; }
    h->cur = h->cur->pv; ev_ent(h, ev, h->cur); return 0;
}
static int h_curr(hist *h, hev_t *ev) {
    if (h->cur == &h->l) { ev_err(h, ev, h->n > 0 ? HE_CURR_INVALID : HE_EMPTY_LIST); return -1; }
    ev_ent(h, ev, h->cur); return 0;
}
static int h_set(hist *h, hev_t *ev, int num) {
    if (h->n == 0) { ev_err(h, ev, HE_EMPTY_LIST); return -1; }
    if (h->cur == &h->l || h->cur->num != num)
        for (h->cur = h->l.nx; h->cur != &h->l; h->cur = h->cur->nx) if (h->cur->num == num) break;
    if (h->cur == &h->l) { ev_err(h, ev, HE_NOT_FOUND); return -1; }
    return 0;
}
/* enésima a partir da mais velha (o índice do readline) */
static int h_set_nth(hist *h, hev_t *ev, int n) {
    if (h->n == 0) { ev_err(h, ev, HE_EMPTY_LIST); return -1; }
    for (h->cur = h->l.pv; h->cur != &h->l; h->cur = h->cur->pv) if (n-- <= 0) break;
    if (h->cur == &h->l) { ev_err(h, ev, HE_NOT_FOUND); return -1; }
    return 0;
}
static int h_enter(hist *h, hev_t *ev, const char *s) {
    if (h->uniq && h->l.nx != &h->l && strcmp(h->l.nx->s, s) == 0) return 0;
    hent *e = calloc(1, sizeof *e);
    char *c = e ? strdup(s) : 0;
    if (!c || ent_text(h, e, c) < 0) { free(e); ev_err(h, ev, HE_MALLOC); return -1; }
    e->num = ++h->eventid;
    e->nx = h->l.nx; e->pv = &h->l; h->l.nx->pv = e; h->l.nx = e;
    h->n++;
    h->cur = e;
    ev_ent(h, ev, e);
    int kept_num = e->num;
    h_trim(h);
    /* sempre fica ao menos uma; com máximo 0 a nova já saiu */
    if (h->n == 0) { ev->num = kept_num; ev->str = h->wide ? (const void *)wempty : ""; }
    return 1;
}
static int h_add(hist *h, hev_t *ev, const char *s) {
    if (h->cur == &h->l) return h_enter(h, ev, s);
    size_t a = strlen(h->cur->s), b = strlen(s);
    char *c = malloc(a + b + 1);
    if (!c) { ev_err(h, ev, HE_MALLOC); return -1; }
    memcpy(c, h->cur->s, a); memcpy(c + a, s, b + 1);
    if (ent_text(h, h->cur, c) < 0) { ev_err(h, ev, HE_MALLOC); return -1; }
    ev_ent(h, ev, h->cur);
    return 0;
}
static void h_clear(hist *h) {
    while (h->l.nx != &h->l) { hent *e = h->l.nx; h_unlink(h, e); h_free_ent(e); }
    h->cur = &h->l; h->eventid = 0; h->ent = -1;
}

/* vis(3) com VIS_WHITE, como o H_SAVE do macOS: espaço, tab e \n em octal, barra em octal, controle como \^X;
 * bytes >= 0x80 (UTF-8) passam como estão */
static void vis_put(FILE *f, const char *s) {
    char b[8];
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        unsigned c = *p;
        if (c == ' ' || c == '\t' || c == '\n' || c == '\\' || c == '\r') {
            b[0] = '\\'; b[1] = (char)('0' + ((c >> 6) & 7)); b[2] = (char)('0' + ((c >> 3) & 7)); b[3] = (char)('0' + (c & 7)); b[4] = 0;
            fputs(b, f);
        } else if (c < 0x20 || c == 0x7f) {
            b[0] = '\\'; b[1] = '^'; b[2] = c == 0x7f ? '?' : (char)(c + '@'); b[3] = 0;
            fputs(b, f);
        } else fputc((int)c, f);
    }
}
/* strunvis: \ooo, \^X, \M-x, \M^x, \\ e os escapes de C */
static void unvis_inplace(char *s) {
    char *o = s;
    for (char *p = s; *p;) {
        if (*p != '\\' || !p[1]) { *o++ = *p++; continue; }
        p++;
        unsigned c = (unsigned char)*p;
        if (c >= '0' && c <= '7') {
            unsigned v = 0; int k = 0;
            while (k < 3 && *p >= '0' && *p <= '7') { v = v * 8 + (unsigned)(*p - '0'); p++; k++; }
            *o++ = (char)v;
            continue;
        }
        int meta = 0;
        if (c == 'M' && (p[1] == '-' || p[1] == '^') && p[2]) { meta = 0x80; p++; c = (unsigned char)*p; if (c == '-') { p++; *o++ = (char)(meta | (unsigned char)*p++); continue; } }
        if (c == '^' && p[1]) { p++; unsigned x = (unsigned char)*p++; *o++ = (char)(meta | (x == '?' ? 0x7f : (x & 0x1f))); continue; }
        p++;
        switch (c) {
        case 'n': *o++ = '\n'; break;
        case 't': *o++ = '\t'; break;
        case 'r': *o++ = '\r'; break;
        case 'b': *o++ = '\b'; break;
        case 'a': *o++ = '\a'; break;
        case 'v': *o++ = '\v'; break;
        case 'f': *o++ = '\f'; break;
        case 's': *o++ = ' '; break;
        case 'E': *o++ = 033; break;
        case '\n': break;              /* continuação escondida */
        case '$': break;
        default: *o++ = (char)c; break;
        }
    }
    *o = 0;
}
static int h_load(hist *h, hev_t *ev, const char *fn) {
    FILE *f = fn ? fopen(fn, "r") : 0;
    if (!f) { ev_err(h, ev, HE_HIST_READ); return -1; }
    size_t cap = 1024;
    char *line = malloc(cap);
    int count = -1;
    if (!line) { fclose(f); ev_err(h, ev, HE_MALLOC); return -1; }
    /* linha inteira, por maior que seja */
    #define LE_GETLINE(ok) do { size_t n_ = 0; ok = 0; line[0] = 0; \
        while (fgets(line + n_, (int)(cap - n_), f)) { ok = 1; n_ += strlen(line + n_); \
            if (n_ && line[n_ - 1] == '\n') break; \
            if (n_ + 1 >= cap) { char *nl_ = realloc(line, cap * 2); if (!nl_) break; line = nl_; cap *= 2; } } } while (0)
    int ok;
    LE_GETLINE(ok);
    if (ok && strncmp(line, cookie, sizeof cookie - 1) == 0) {
        hev_t tmp;
        count = 0;
        for (;;) {
            LE_GETLINE(ok);
            if (!ok) break;
            size_t n = strlen(line);
            if (n && line[n - 1] == '\n') line[--n] = 0;
            unvis_inplace(line);
            if (h_enter(h, &tmp, line) == -1) { count = -1; break; }
            count++;
        }
    }
    #undef LE_GETLINE
    free(line);
    fclose(f);
    if (count < 0) { ev_err(h, ev, HE_HIST_READ); return -1; }
    return count;
}
static int h_save(hist *h, hev_t *ev, const char *fn) {
    FILE *f = fn ? fopen(fn, "w") : 0;
    if (!f) { ev_err(h, ev, HE_HIST_WRITE); return -1; }
    fputs(cookie, f); fputs("\n", f);
    int n = 0;
    for (hent *e = h->l.pv; e != &h->l; e = e->pv) { vis_put(f, e->s); fputs("\n", f); n++; }
    fclose(f);
    return n;
}

static hist *h_new(int wide) {
    hist *h = calloc(1, sizeof *h);
    if (!h) return 0;
    h->l.nx = h->l.pv = &h->l;
    h->cur = &h->l;
    h->ent = -1;
    h->wide = wide;
    return h;
}
static void h_end(hist *h) {
    if (!h) return;
    h_clear(h);
    free(h->del_s); free(h->del_w);
    free(h);
}

/* texto do argumento: char* no estreito, wchar_t* no largo (convertido para UTF-8 em *tmp) */
static const char *h_arg(hist *h, va_list *ap, char **tmp) {
    if (!h->wide) return va_arg(*ap, const char *);
    const lw_t *w = va_arg(*ap, const lw_t *);
    if (!w) return 0;
    return *tmp = w2u(w, wlen(w));
}

static int h_dispatch(hist *h, hev_t *ev, int op, va_list *ap) {
    char *tmp = 0;
    const char *s;
    int r = -1, n;
    if (!h || !ev) return -1;
    ev_err(h, ev, HE_OK);
    switch (op) {
    case H_SETSIZE:
        n = va_arg(*ap, int);
        if (n < 0) { ev_err(h, ev, HE_BAD_PARAM); break; }
        h->max = n; h_trim(h); r = 0;
        break;
    case H_GETSIZE: ev->num = h->n; r = 0; break;
    case H_FIRST: r = h_first(h, ev); break;
    case H_LAST: r = h_last(h, ev); break;
    case H_NEXT: r = h_next(h, ev); break;
    case H_PREV: r = h_prev(h, ev); break;
    case H_CURR: r = h_curr(h, ev); break;
    case H_SET: r = h_set(h, ev, va_arg(*ap, int)); break;
    case H_ENTER: case H_ADD: case H_APPEND:
        s = h_arg(h, ap, &tmp);
        if (!s) { ev_err(h, ev, HE_PARAM_MISSING); break; }
        if (op == H_ENTER) r = h_enter(h, ev, s);
        else if (op == H_ADD) r = h_add(h, ev, s);
        else if ((r = h_set(h, ev, h->ent)) != -1) r = h_add(h, ev, s);
        if (r != -1 && op != H_APPEND) h->ent = ev->num;
        break;
    case H_NEXT_STR: case H_PREV_STR: {
        s = h_arg(h, ap, &tmp);
        if (!s) { ev_err(h, ev, HE_PARAM_MISSING); break; }
        size_t len = strlen(s);
        /* H_PREV_STR procura para o mais velho a partir do atual; H_NEXT_STR para o mais novo */
        for (r = h_curr(h, ev); r != -1; r = op == H_PREV_STR ? h_next(h, ev) : h_prev(h, ev))
            if (strncmp(s, h->cur->s, len) == 0) break;
        if (r == -1) ev_err(h, ev, HE_NOT_FOUND);
        else r = 0;
        break;
    }
    case H_NEXT_EVENT: case H_PREV_EVENT:
        n = va_arg(*ap, int);
        for (r = h_curr(h, ev); r != -1; r = op == H_NEXT_EVENT ? h_next(h, ev) : h_prev(h, ev))
            if (ev->num == n) break;
        if (r == -1) ev_err(h, ev, HE_NOT_FOUND);
        break;
    case H_LOAD: r = h_load(h, ev, va_arg(*ap, const char *)); break;
    case H_SAVE: r = h_save(h, ev, va_arg(*ap, const char *)); break;
    case H_CLEAR: h_clear(h); r = 0; break;
    case H_SETUNIQUE: h->uniq = va_arg(*ap, int) != 0; r = 0; break;
    case H_GETUNIQUE: ev->num = h->uniq; r = 0; break;
    case H_DEL:
        n = va_arg(*ap, int);
        if (h_set(h, ev, n) != 0) break;
        { hent *e = h->cur; h_keep_deleted(h, ev, e); h_unlink(h, e); h_free_ent(e); }
        r = 0;
        break;
    case H_NEXT_EVDATA: {
        n = va_arg(*ap, int);
        void **d = va_arg(*ap, void **);
        for (r = h_curr(h, ev); r != -1; r = h_prev(h, ev))
            if (n-- <= 0) { if (d) *d = h->cur->data; r = 0; break; }
        break;
    }
    case H_DELDATA: {
        n = va_arg(*ap, int);
        void **d = va_arg(*ap, void **);
        if (h_set_nth(h, ev, n) != 0) break;
        r = 0;
        if (d == (void **)-1) break;          /* valor mágico: só posiciona */
        hent *e = h->cur;
        if (d) *d = e->data;
        h_keep_deleted(h, ev, e); h_unlink(h, e); h_free_ent(e);
        break;
    }
    case H_REPLACE: {
        s = h_arg(h, ap, &tmp);
        void *d = va_arg(*ap, void *);
        if (!s) break;
        if (h->cur == &h->l) { ev_err(h, ev, HE_NOT_FOUND); break; }
        char *c = strdup(s);
        if (!c || ent_text(h, h->cur, c) < 0) { ev_err(h, ev, HE_MALLOC); break; }
        h->cur->data = d;
        r = 0;
        break;
    }
    case H_END: h_end(h); return 0;
    case H_FUNC:              /* funções próprias de histórico: não há */
    default:
        ev_err(h, ev, HE_UNKNOWN);
        break;
    }
    free(tmp);
    return r;
}

void *history_init(void) { return h_new(0); }
void history_end(void *h) { h_end(h); }
int history(void *h, void *ev, int op, ...) {
    va_list ap; va_start(ap, op);
    int r = h_dispatch(h, ev, op, &ap);
    va_end(ap);
    return r;
}
void *history_winit(void) { return h_new(1); }
void history_wend(void *h) { h_end(h); }
int history_w(void *h, void *ev, int op, ...) {
    va_list ap; va_start(ap, op);
    int r = h_dispatch(h, ev, op, &ap);
    va_end(ap);
    return r;
}

/* ================================================================== tokenizador */
enum { Q_NONE, Q_SINGLE, Q_DOUBLE, Q_ONE, Q_DOUBLEONE };
typedef struct tok {
    int wide;
    lw_t *ifs;
    lw_t *buf; size_t blen, bcap, wstart;
    size_t *woff; int argc, acap;     /* palavras prontas: início em buf (terminadas por 0) */
    int quote, keep;
    void **av;                        /* argv entregue (char** ou wchar_t**), com cópias */
    int avn;
} tok_t;

static int tk_putc(tok_t *t, lw_t c) {
    if (t->blen + 2 > t->bcap) {
        size_t nc = t->bcap ? t->bcap * 2 : 64;
        lw_t *nb = realloc(t->buf, nc * sizeof *nb);
        if (!nb) return -1;
        t->buf = nb; t->bcap = nc;
    }
    t->buf[t->blen++] = c;
    return 0;
}
static int tk_finish(tok_t *t) {
    if (t->blen == t->wstart && !t->keep) return 0;
    if (tk_putc(t, 0) < 0) return -1;
    if (t->argc + 1 >= t->acap) {
        int nc = t->acap ? t->acap * 2 : 8;
        size_t *nw = realloc(t->woff, (size_t)nc * sizeof *nw);
        if (!nw) return -1;
        t->woff = nw; t->acap = nc;
    }
    t->woff[t->argc++] = t->wstart;
    t->wstart = t->blen;
    t->keep = 0;
    return 0;
}
static void tk_free_av(tok_t *t) {
    if (t->av) { for (int i = 0; i < t->avn; i++) free(t->av[i]); free(t->av); }
    t->av = 0; t->avn = 0;
}
static int tk_build(tok_t *t) {
    tk_free_av(t);
    t->av = calloc((size_t)t->argc + 1, sizeof *t->av);
    if (!t->av) return -1;
    t->avn = t->argc;
    for (int i = 0; i < t->argc; i++) {
        const lw_t *w = t->buf + t->woff[i];
        size_t n = wlen(w);
        if (t->wide) {
            lw_t *c = malloc((n + 1) * sizeof *c);
            if (!c) return -1;
            memcpy(c, w, (n + 1) * sizeof *c);
            t->av[i] = c;
        } else {
            char *c = malloc(n + 1);    /* no estreito cada unidade é um byte */
            if (!c) return -1;
            for (size_t k = 0; k <= n; k++) c[k] = (char)w[k];
            t->av[i] = c;
        }
    }
    return 0;
}
static int is_ifs(tok_t *t, lw_t c) { for (const lw_t *p = t->ifs; *p; p++) if (*p == c) return 1; return 0; }

/* núcleo: line[0..n) em unidades; cursor = índice (ou -1) */
static int tk_run(tok_t *t, const lw_t *line, size_t n, long cursor, int *argc, void ***argv, int *cc, int *co) {
    int ccv = -1, cov = -1;
    for (size_t i = 0;; i++) {
        if ((long)i == cursor) { ccv = t->argc; cov = (int)(t->blen - t->wstart); }
        lw_t c = i < n ? line[i] : 0;
        if (c == '\'') {
            switch (t->quote) {
            case Q_NONE: t->quote = Q_SINGLE; t->keep = 1; break;
            case Q_SINGLE: t->quote = Q_NONE; break;
            case Q_ONE: t->quote = Q_NONE; if (tk_putc(t, c)) return -1; break;
            case Q_DOUBLE: if (tk_putc(t, c)) return -1; break;
            case Q_DOUBLEONE: t->quote = Q_DOUBLE; if (tk_putc(t, c)) return -1; break;
            }
        } else if (c == '"') {
            switch (t->quote) {
            case Q_NONE: t->quote = Q_DOUBLE; t->keep = 1; break;
            case Q_DOUBLE: t->quote = Q_NONE; break;
            case Q_ONE: t->quote = Q_NONE; if (tk_putc(t, c)) return -1; break;
            case Q_SINGLE: if (tk_putc(t, c)) return -1; break;
            case Q_DOUBLEONE: t->quote = Q_DOUBLE; if (tk_putc(t, c)) return -1; break;
            }
        } else if (c == '\\') {
            switch (t->quote) {
            case Q_NONE: t->quote = Q_ONE; break;
            case Q_DOUBLE: t->quote = Q_DOUBLEONE; break;
            case Q_ONE: t->quote = Q_NONE; if (tk_putc(t, c)) return -1; break;
            case Q_SINGLE: if (tk_putc(t, c)) return -1; break;
            case Q_DOUBLEONE: t->quote = Q_DOUBLE; if (tk_putc(t, c)) return -1; break;
            }
        } else if (c == '\n' || c == 0) {
            int end = c == 0 && i >= n;
            switch (t->quote) {
            case Q_NONE: goto pronto;
            case Q_SINGLE: if (end) return 1; if (tk_putc(t, c)) return -1; break;
            case Q_DOUBLE: if (end) return 2; if (tk_putc(t, c)) return -1; break;
            case Q_ONE: t->quote = Q_NONE; break;              /* barra antes do fim de linha: some */
            case Q_DOUBLEONE: t->quote = Q_DOUBLE; break;
            }
            if (end && i > n + 2) return -1;
        } else if (is_ifs(t, c)) {
            switch (t->quote) {
            case Q_NONE: if (tk_finish(t)) return -1; break;
            case Q_SINGLE: case Q_DOUBLE: if (tk_putc(t, c)) return -1; break;
            case Q_ONE: t->quote = Q_NONE; if (tk_putc(t, c)) return -1; break;
            case Q_DOUBLEONE: t->quote = Q_DOUBLE; if (tk_putc(t, '\\') || tk_putc(t, c)) return -1; break;
            }
        } else {
            switch (t->quote) {
            case Q_NONE: case Q_SINGLE: case Q_DOUBLE: if (tk_putc(t, c)) return -1; break;
            case Q_ONE: t->quote = Q_NONE; if (tk_putc(t, c)) return -1; break;
            case Q_DOUBLEONE: t->quote = Q_DOUBLE; if (tk_putc(t, '\\') || tk_putc(t, c)) return -1; break;
            }
        }
    }
pronto:
    if (tk_finish(t) || tk_build(t)) return -1;
    if (ccv == -1 && cov == -1 && cursor >= 0) { ccv = t->argc - 1; cov = 0; }
    if (cc) *cc = ccv;
    if (co) *co = cov;
    *argc = t->argc;
    *argv = t->av;
    return 0;
}

static tok_t *tk_new(int wide, const lw_t *ifs) {
    tok_t *t = calloc(1, sizeof *t);
    if (!t) return 0;
    t->wide = wide;
    static const lw_t def[] = { ' ', '\t', '\n', 0 };
    if (!ifs) ifs = def;
    size_t n = wlen(ifs);
    t->ifs = malloc((n + 1) * sizeof *t->ifs);
    if (!t->ifs) { free(t); return 0; }
    memcpy(t->ifs, ifs, (n + 1) * sizeof *t->ifs);
    return t;
}
static void tk_reset(tok_t *t) { t->blen = t->wstart = 0; t->argc = 0; t->quote = Q_NONE; t->keep = 0; }
static void tk_end(tok_t *t) { if (!t) return; tk_free_av(t); free(t->ifs); free(t->buf); free(t->woff); free(t); }

/* estreito: cada byte é uma unidade */
static lw_t *bytes_units(const char *s, size_t n) {
    lw_t *u = malloc((n + 1) * sizeof *u);
    if (!u) return 0;
    for (size_t i = 0; i < n; i++) u[i] = (unsigned char)s[i];
    u[n] = 0;
    return u;
}

typedef struct { const char *buffer, *cursor, *lastchar; } LineInfo;
typedef struct { const lw_t *buffer, *cursor, *lastchar; } LineInfoW;

void *tok_init(const char *ifs) {
    lw_t *u = ifs ? bytes_units(ifs, strlen(ifs)) : 0;
    if (ifs && !u) return 0;
    tok_t *t = tk_new(0, u);
    free(u);
    return t;
}
void *tok_winit(const lw_t *ifs) { return tk_new(1, ifs); }
void tok_end(void *t) { tk_end(t); }
void tok_wend(void *t) { tk_end(t); }
void tok_reset(void *t) { if (t) tk_reset(t); }
void tok_wreset(void *t) { if (t) tk_reset(t); }
int tok_line(void *tv, const LineInfo *li, int *argc, const char ***argv, int *cc, int *co) {
    tok_t *t = tv;
    if (!t || !li) return -1;
    size_t n = (size_t)(li->lastchar - li->buffer);
    lw_t *u = bytes_units(li->buffer, n);
    if (!u) return -1;
    int r = tk_run(t, u, n, li->cursor ? (long)(li->cursor - li->buffer) : -1, argc, (void ***)argv, cc, co);
    free(u);
    return r;
}
int tok_wline(void *tv, const LineInfoW *li, int *argc, const lw_t ***argv, int *cc, int *co) {
    tok_t *t = tv;
    if (!t || !li) return -1;
    return tk_run(t, li->buffer, (size_t)(li->lastchar - li->buffer), li->cursor ? (long)(li->cursor - li->buffer) : -1,
                  argc, (void ***)argv, cc, co);
}
int tok_str(void *t, const char *s, int *argc, const char ***argv) {
    LineInfo li = { s, s + strlen(s), s + strlen(s) };
    return tok_line(t, &li, argc, argv, 0, 0);
}
int tok_wstr(void *t, const lw_t *s, int *argc, const lw_t ***argv) {
    LineInfoW li = { s, s + wlen(s), s + wlen(s) };
    return tok_wline(t, &li, argc, argv, 0, 0);
}

/* ================================================================== editline */
enum { EL_PROMPT, EL_TERMINAL, EL_EDITOR, EL_SIGNAL, EL_BIND, EL_TELLTC, EL_SETTC, EL_ECHOTC, EL_SETTY, EL_ADDFN,
       EL_HIST, EL_EDITMODE, EL_RPROMPT, EL_GETCFN, EL_CLIENTDATA, EL_UNBUFFERED, EL_PREP_TERM, EL_GETTC,
       EL_GETFP, EL_SETFP, EL_REFRESH, EL_PROMPT_ESC, EL_RPROMPT_ESC, EL_RESIZE };
enum { CC_NORM, CC_NEWLINE, CC_EOF, CC_ARGHACK, CC_REFRESH, CC_CURSOR, CC_ERROR, CC_FATAL, CC_REDISPLAY, CC_REFRESH_BEEP };
#define EL_MAXMACRO 10

typedef struct editline el_t;
typedef char *pfn_n(el_t *);
typedef lw_t *pfn_w(el_t *);
typedef int rfn_n(el_t *, char *);
typedef int rfn_w(el_t *, lw_t *);
typedef int hfn_t(void *, void *, int, ...);
typedef struct { char *name, *help; void *fn; } addfn_t;

struct editline {
    char *prog;
    FILE *fin, *fout, *ferr;
    int infd, outfd, errfd;
    void *prompt, *rprompt; int prompt_w, rprompt_w; lw_t pesc, rpesc;
    int editmode, sig, unbuf, vi;
    char *term;
    void *getcfn; int getcfn_w;
    void *cdata;
    hfn_t *histfn; void *histref; int hist_w;
    void *rszfn, *rszarg;
    addfn_t *fns; int nfns;
    lw_t *buf; size_t len, cur, cap;
    lw_t *mac[EL_MAXMACRO]; int nmac; size_t moff;
    char *nb; size_t nbcap;
    LineInfo li; LineInfoW liw;
};

static char *noprompt(el_t *e) { (void)e; return (char *)""; }

static int el_grow(el_t *e, size_t need) {
    if (need + 1 <= e->cap) return 0;
    size_t nc = e->cap ? e->cap : 128;
    while (nc < need + 1) nc *= 2;
    lw_t *nb = realloc(e->buf, nc * sizeof *nb);
    if (!nb) return -1;
    e->buf = nb; e->cap = nc;
    return 0;
}
static int el_is_tty(el_t *e) { return isatty(e->infd) && isatty(e->outfd); }

/* leitor padrão: read(2) no descritor, como o libedit (sem passar pelo buffer do FILE), juntando o UTF-8 */
static int rd_byte(el_t *e, unsigned char *b) {
    long n = read(e->infd, b, 1);
    return n == 1 ? 1 : n == 0 ? 0 : -1;
}
static int rd_char(el_t *e, lw_t *out) {
    if (e->getcfn) {
        if (e->getcfn_w) return ((rfn_w *)e->getcfn)(e, out);
        char c;
        int r = ((rfn_n *)e->getcfn)(e, &c);
        if (r != 1) return r;
        unsigned char s[4] = { (unsigned char)c };
        int k = s[0] >= 0xF0 && s[0] < 0xF5 ? 3 : s[0] >= 0xE0 && s[0] < 0xF0 ? 2 : s[0] >= 0xC2 && s[0] < 0xE0 ? 1 : 0;
        for (int i = 1; i <= k; i++) { if (((rfn_n *)e->getcfn)(e, &c) != 1) { k = i - 1; break; } s[i] = (unsigned char)c; }
        u8_dec(s, (size_t)k + 1, out);
        return 1;
    }
    unsigned char s[4];
    int r = rd_byte(e, &s[0]);
    if (r != 1) return r;
    int k = s[0] >= 0xF0 && s[0] < 0xF5 ? 3 : s[0] >= 0xE0 && s[0] < 0xF0 ? 2 : s[0] >= 0xC2 && s[0] < 0xE0 ? 1 : 0;
    int got = 0;
    for (int i = 1; i <= k; i++) { if (rd_byte(e, &s[i]) != 1) break; got = i; }
    u8_dec(s, (size_t)got + 1, out);
    return 1;
}
/* fila do el_push: a primeira empurrada sai primeiro */
static int mac_pop(el_t *e, lw_t *out) {
    while (e->nmac && !e->mac[0][e->moff]) {
        free(e->mac[0]);
        memmove(e->mac, e->mac + 1, (size_t)(e->nmac - 1) * sizeof e->mac[0]);
        e->nmac--; e->moff = 0;
    }
    if (!e->nmac) return 0;
    *out = e->mac[0][e->moff++];
    return 1;
}
static int el_getw(el_t *e, lw_t *out) {
    if (mac_pop(e, out)) return 1;
    return rd_char(e, out);
}
static void show_prompt(el_t *e, void *fn, int wide, lw_t esc) {
    if (!fn || !e->fout) return;
    char *s;
    if (wide) { lw_t *w = ((pfn_w *)fn)(e); s = w ? w2u(w, wlen(w)) : 0; }
    else { char *p = ((pfn_n *)fn)(e); s = p ? strdup(p) : 0; }
    if (!s) return;
    if (esc) {   /* o caractere de escape só delimita sequências invisíveis: sai da saída */
        char *o = s;
        for (char *p = s; *p; p++) if ((unsigned char)*p != (unsigned)esc) *o++ = *p;
        *o = 0;
    }
    fputs(s, e->fout);
    fflush(e->fout);
    free(s);
}

/* lê uma linha para e->buf; devolve o número de unidades (ou -1) */
static int el_readline(el_t *e) {
    int tty = el_is_tty(e);
    if (!e->unbuf) e->len = 0;
    if (tty && !e->unbuf) show_prompt(e, e->prompt, e->prompt_w, e->pesc);
    int r;
    lw_t c;
    for (;;) {
        r = tty && e->editmode ? el_getw(e, &c) : rd_char(e, &c);
        if (r != 1) break;
        if (el_grow(e, e->len + 1)) { r = -1; break; }
        e->buf[e->len++] = c;
        if (e->unbuf || c == '\n' || c == '\r') break;
    }
    if (r == -1 && LE_ERRNO == EINTR) e->len = 0;
    e->cur = e->len;
    if (el_grow(e, e->len)) return -1;
    e->buf[e->len] = 0;
    if (e->len == 0) return r == -1 ? -1 : 0;
    return (int)e->len;
}
static const char *line_narrow(el_t *e, size_t *bytes, size_t *curb) {
    size_t need = e->len * 4 + 1;
    if (need > e->nbcap) {
        char *nb = realloc(e->nb, need);
        if (!nb) return 0;
        e->nb = nb; e->nbcap = need;
    }
    size_t k = 0, cb = 0;
    for (size_t i = 0; i < e->len; i++) { if (i == e->cur) cb = k; k += u8_enc(e->buf[i], e->nb + k); }
    if (e->cur >= e->len) cb = k;
    e->nb[k] = 0;
    if (bytes) *bytes = k;
    if (curb) *curb = cb;
    return e->nb;
}

void *el_init(const char *prog, FILE *fin, FILE *fout, FILE *ferr) {
    el_t *e = calloc(1, sizeof *e);
    if (!e) return 0;
    e->prog = strdup(prog ? prog : "");
    e->fin = fin; e->fout = fout; e->ferr = ferr;
    e->infd = fin ? fileno(fin) : 0;
    e->outfd = fout ? fileno(fout) : 1;
    e->errfd = ferr ? fileno(ferr) : 2;
    e->prompt = (void *)noprompt; e->rprompt = (void *)noprompt;
    e->editmode = 1;
    if (!e->prog || el_grow(e, 0)) { free(e->prog); free(e); return 0; }
    e->buf[0] = 0;
    return e;
}
void el_end(void *ev) {
    el_t *e = ev;
    if (!e) return;
    for (int i = 0; i < e->nmac; i++) free(e->mac[i]);
    for (int i = 0; i < e->nfns; i++) { free(e->fns[i].name); free(e->fns[i].help); }
    free(e->fns); free(e->buf); free(e->nb); free(e->term); free(e->prog);
    free(e);
}
void el_reset(void *ev) { el_t *e = ev; if (e) { e->len = e->cur = 0; e->buf[0] = 0; } }

const char *el_gets(void *ev, int *count) {
    el_t *e = ev;
    int dummy;
    if (!count) count = &dummy;
    if (!e) { *count = -1; return 0; }
    int n = el_readline(e);
    if (n <= 0) { *count = n; return 0; }
    size_t b;
    const char *s = line_narrow(e, &b, 0);
    *count = s ? (int)b : -1;
    return s;
}
const lw_t *el_wgets(void *ev, int *count) {
    el_t *e = ev;
    int dummy;
    if (!count) count = &dummy;
    if (!e) { *count = -1; return 0; }
    int n = el_readline(e);
    *count = n;
    return n <= 0 ? 0 : e->buf;
}
int el_wgetc(void *ev, lw_t *c) {
    el_t *e = ev;
    if (!e || !c) return -1;
    int r = el_getw(e, c);
    if (r != 1) *c = 0;
    return r;
}
int el_getc(void *ev, char *c) {
    lw_t w = 0;
    int r = el_wgetc(ev, &w);
    if (c) *c = (w >= 0xDC80 && w < 0xDD00) ? (char)(w - 0xDC00) : (char)w;
    return r;
}
void el_wpush(void *ev, const lw_t *s) {
    el_t *e = ev;
    if (!e || !s || e->nmac >= EL_MAXMACRO) return;
    size_t n = wlen(s);
    lw_t *c = malloc((n + 1) * sizeof *c);
    if (!c) return;
    memcpy(c, s, (n + 1) * sizeof *c);
    e->mac[e->nmac++] = c;
}
void el_push(void *ev, const char *s) {
    if (!s) return;
    lw_t *w = u2w(s, 0);
    if (!w) return;
    el_wpush(ev, w);
    free(w);
}
void el_beep(void *ev) {
    el_t *e = ev;
    if (e && e->fout && el_is_tty(e)) { fputs("\a", e->fout); fflush(e->fout); }
}
void el_resize(void *ev) {
    el_t *e = ev;
    if (e && e->rszfn) ((void (*)(el_t *, void *))e->rszfn)(e, e->rszarg);
}
const LineInfo *el_line(void *ev) {
    el_t *e = ev;
    if (!e) return 0;
    size_t b, cb;
    const char *s = line_narrow(e, &b, &cb);
    if (!s) return 0;
    e->li.buffer = s; e->li.cursor = s + cb; e->li.lastchar = s + b;
    return &e->li;
}
const LineInfoW *el_wline(void *ev) {
    el_t *e = ev;
    if (!e) return 0;
    e->liw.buffer = e->buf; e->liw.cursor = e->buf + e->cur; e->liw.lastchar = e->buf + e->len;
    return &e->liw;
}
int el_winsertstr(void *ev, const lw_t *s) {
    el_t *e = ev;
    if (!e || !s) return -1;
    size_t n = wlen(s);
    if (!n || el_grow(e, e->len + n)) return -1;
    memmove(e->buf + e->cur + n, e->buf + e->cur, (e->len - e->cur) * sizeof *e->buf);
    memcpy(e->buf + e->cur, s, n * sizeof *s);
    e->len += n; e->cur += n;
    e->buf[e->len] = 0;
    return 0;
}
int el_insertstr(void *ev, const char *s) {
    if (!s) return -1;
    lw_t *w = u2w(s, 0);
    if (!w) return -1;
    int r = el_winsertstr(ev, w);
    free(w);
    return r;
}
void el_deletestr(void *ev, int n) {
    el_t *e = ev;
    if (!e || n <= 0 || e->cur < (size_t)n) return;
    memmove(e->buf + e->cur - n, e->buf + e->cur, (e->len - e->cur) * sizeof *e->buf);
    e->cur -= (size_t)n; e->len -= (size_t)n;
    e->buf[e->len] = 0;
}

/* strings dos el_set/el_get: char* no estreito, wchar_t* no largo; devolve UTF-8 novo ou 0 */
static char *va_str(va_list *ap, int wide, int *isnull) {
    if (!wide) { const char *s = va_arg(*ap, const char *); *isnull = !s; return s ? strdup(s) : 0; }
    const lw_t *w = va_arg(*ap, const lw_t *);
    *isnull = !w;
    return w ? w2u(w, wlen(w)) : 0;
}
static int el_vset(el_t *e, int op, va_list *ap, int wide) {
    int isnull;
    char *s;
    if (!e) return -1;
    switch (op) {
    case EL_PROMPT: case EL_RPROMPT: case EL_PROMPT_ESC: case EL_RPROMPT_ESC: {
        void *fn = va_arg(*ap, void *);
        lw_t esc = op == EL_PROMPT_ESC || op == EL_RPROMPT_ESC ? (lw_t)va_arg(*ap, int) : 0;
        if (!fn) fn = (void *)noprompt, wide = 0;
        if (op == EL_PROMPT || op == EL_PROMPT_ESC) { e->prompt = fn; e->prompt_w = wide; e->pesc = esc; }
        else { e->rprompt = fn; e->rprompt_w = wide; e->rpesc = esc; }
        return 0;
    }
    case EL_TERMINAL:
        s = va_str(ap, wide, &isnull);
        free(e->term); e->term = s;
        return 0;
    case EL_EDITOR: {
        s = va_str(ap, wide, &isnull);
        int r = -1;
        if (s && strcmp(s, "emacs") == 0) { e->vi = 0; r = 0; }
        else if (s && strcmp(s, "vi") == 0) { e->vi = 1; r = 0; }
        free(s);
        return r;
    }
    case EL_SIGNAL: e->sig = va_arg(*ap, int); return 0;
    case EL_EDITMODE: e->editmode = va_arg(*ap, int) != 0; return 0;
    case EL_UNBUFFERED: e->unbuf = va_arg(*ap, int) != 0; return 0;
    case EL_PREP_TERM: (void)va_arg(*ap, int); return 0;
    case EL_BIND: case EL_TELLTC: case EL_SETTC: case EL_ECHOTC: case EL_SETTY:
        /* lista terminada por NULL; não há editor de teclas para receber */
        for (int i = 0; i < 64; i++) { s = va_str(ap, wide, &isnull); free(s); if (isnull) break; }
        return 0;
    case EL_ADDFN: {
        char *name = va_str(ap, wide, &isnull);
        char *help = va_str(ap, wide, &isnull);
        void *fn = va_arg(*ap, void *);
        addfn_t *nf = name ? realloc(e->fns, (size_t)(e->nfns + 1) * sizeof *nf) : 0;
        if (!nf) { free(name); free(help); return -1; }
        e->fns = nf;
        e->fns[e->nfns].name = name; e->fns[e->nfns].help = help; e->fns[e->nfns].fn = fn;
        e->nfns++;
        return 0;
    }
    case EL_HIST: e->histfn = va_arg(*ap, hfn_t *); e->histref = va_arg(*ap, void *); e->hist_w = wide; return 0;
    case EL_GETCFN: e->getcfn = va_arg(*ap, void *); e->getcfn_w = wide; return 0;
    case EL_CLIENTDATA: e->cdata = va_arg(*ap, void *); return 0;
    case EL_SETFP: {
        int what = va_arg(*ap, int);
        FILE *f = va_arg(*ap, FILE *);
        if (what == 0) { e->fin = f; e->infd = fileno(f); }
        else if (what == 1) { e->fout = f; e->outfd = fileno(f); }
        else if (what == 2) { e->ferr = f; e->errfd = fileno(f); }
        else return -1;
        return 0;
    }
    case EL_REFRESH: return 0;
    case EL_RESIZE: e->rszfn = va_arg(*ap, void *); e->rszarg = va_arg(*ap, void *); return 0;
    default: return -1;
    }
}
static int el_vget(el_t *e, int op, va_list *ap, int wide) {
    if (!e) return -1;
    switch (op) {
    case EL_PROMPT: case EL_RPROMPT: *va_arg(*ap, void **) = op == EL_PROMPT ? e->prompt : e->rprompt; return 0;
    case EL_PROMPT_ESC: case EL_RPROMPT_ESC: {
        void **fp = va_arg(*ap, void **);
        void *cp = va_arg(*ap, void *);
        *fp = op == EL_PROMPT_ESC ? e->prompt : e->rprompt;
        lw_t c = op == EL_PROMPT_ESC ? e->pesc : e->rpesc;
        if (cp) { if (wide) *(lw_t *)cp = c; else *(char *)cp = (char)c; }
        return 0;
    }
    case EL_EDITOR: {
        static const lw_t wemacs[] = { 'e', 'm', 'a', 'c', 's', 0 }, wvi[] = { 'v', 'i', 0 };
        if (wide) *va_arg(*ap, const lw_t **) = e->vi ? wvi : wemacs;
        else *va_arg(*ap, const char **) = e->vi ? "vi" : "emacs";
        return 0;
    }
    case EL_SIGNAL: *va_arg(*ap, int *) = e->sig; return 0;
    case EL_EDITMODE: *va_arg(*ap, int *) = e->editmode; return 0;
    case EL_UNBUFFERED: *va_arg(*ap, int *) = e->unbuf; return 0;
    case EL_TERMINAL: {
        static char termbuf[64];
        const char *t = e->term ? e->term : getenv("TERM");
        if (!t) t = "dumb";
        size_t n = strlen(t);
        if (n >= sizeof termbuf) n = sizeof termbuf - 1;
        memcpy(termbuf, t, n); termbuf[n] = 0;
        *va_arg(*ap, const char **) = termbuf;
        return 0;
    }
    case EL_GETCFN: *va_arg(*ap, void **) = e->getcfn; return 0;
    case EL_CLIENTDATA: *va_arg(*ap, void **) = e->cdata; return 0;
    case EL_GETFP: {
        int what = va_arg(*ap, int);
        FILE **fp = va_arg(*ap, FILE **);
        if (what == 0) *fp = e->fin;
        else if (what == 1) *fp = e->fout;
        else if (what == 2) *fp = e->ferr;
        else return -1;
        return 0;
    }
    case EL_GETTC: {
        int isnull;
        char *name = va_str(ap, wide, &isnull);
        void *val = va_arg(*ap, void *);
        int r = -1;
        if (name && val) {
            if (strcmp(name, "co") == 0) { *(int *)val = 80; r = 0; }
            else if (strcmp(name, "li") == 0) { *(int *)val = 24; r = 0; }
            else if (strcmp(name, "am") == 0 || strcmp(name, "pt") == 0 || strcmp(name, "xn") == 0) { *(int *)val = 1; r = 0; }
        }
        free(name);
        return r;
    }
    default: return -1;
    }
}
int el_set(void *e, int op, ...) { va_list ap; va_start(ap, op); int r = el_vset(e, op, &ap, 0); va_end(ap); return r; }
int el_wset(void *e, int op, ...) { va_list ap; va_start(ap, op); int r = el_vset(e, op, &ap, 1); va_end(ap); return r; }
int el_get(void *e, int op, ...) { va_list ap; va_start(ap, op); int r = el_vget(e, op, &ap, 0); va_end(ap); return r; }
int el_wget(void *e, int op, ...) { va_list ap; va_start(ap, op); int r = el_vget(e, op, &ap, 1); va_end(ap); return r; }

/* comandos do el_parse/.editrc; cada um devolve 0 ou -1, e o el_parse devolve o oposto (como o libedit) */
static int cmd_edit(el_t *e, int argc, char **argv) {
    if (argc != 2) return -1;
    if (strcmp(argv[1], "on") == 0) e->editmode = 1;
    else if (strcmp(argv[1], "off") == 0) e->editmode = 0;
    else return -1;
    return 0;
}
static int cmd_history(el_t *e, int argc, char **argv) {
    hev_t ev;
    if (!e->histfn) return -1;
    if (argc == 1) {      /* lista o histórico do mais velho ao mais novo */
        int r;
        for (r = e->histfn(e->histref, &ev, H_LAST); r != -1; r = e->histfn(e->histref, &ev, H_PREV)) {
            char num[16], *s = e->hist_w ? w2u(ev.str, wlen(ev.str)) : (char *)ev.str;
            snprintf(num, sizeof num, "%d\t", ev.num);
            if (e->fout) { fputs(num, e->fout); fputs(s ? s : "", e->fout); fputs("\n", e->fout); }
            if (e->hist_w) free(s);
        }
        return 0;
    }
    if (argc != 3) return -1;
    int n = (int)strtol(argv[2], 0, 0);
    if (strcmp(argv[1], "size") == 0) return e->histfn(e->histref, &ev, H_SETSIZE, n) == -1 ? -1 : 0;
    if (strcmp(argv[1], "unique") == 0) return e->histfn(e->histref, &ev, H_SETUNIQUE, n) == -1 ? -1 : 0;
    return -1;
}
static int el_parse_u8(el_t *e, int argc, char **argv) {
    if (!e || argc < 1 || !argv || !argv[0]) return -1;
    const char *cmd = argv[0];
    const char *colon = strchr(cmd, ':');
    if (colon) {
        size_t l = (size_t)(colon - cmd);
        if (strlen(e->prog) != l || strncmp(e->prog, cmd, l) != 0) return 0;   /* de outro programa */
        cmd = colon + 1;
    }
    int r;
    if (strcmp(cmd, "bind") == 0 || strcmp(cmd, "setty") == 0 || strcmp(cmd, "telltc") == 0) r = 0;
    else if (strcmp(cmd, "settc") == 0) r = argc == 3 ? 0 : -1;
    else if (strcmp(cmd, "echotc") == 0) r = argc >= 2 ? 0 : -1;
    else if (strcmp(cmd, "edit") == 0) r = cmd_edit(e, argc, argv);
    else if (strcmp(cmd, "history") == 0) r = cmd_history(e, argc, argv);
    else return -1;
    return -r;
}
int el_parse(void *e, int argc, const char **argv) { return el_parse_u8(e, argc, (char **)argv); }
int el_wparse(void *e, int argc, const lw_t **argv) {
    if (argc < 1 || !argv) return -1;
    char **a = calloc((size_t)argc + 1, sizeof *a);
    if (!a) return -1;
    int r = 0;
    for (int i = 0; i < argc; i++) if (!(a[i] = w2u(argv[i], wlen(argv[i])))) { r = -1; break; }
    if (r == 0) r = el_parse_u8(e, argc, a);
    for (int i = 0; i < argc; i++) free(a[i]);
    free(a);
    return r;
}

int el_source(void *ev, const char *fname) {
    el_t *e = ev;
    char pathbuf[1024];
    if (!e) return -1;
    if (!fname) {         /* só ~/.editrc: o libedit do macOS não olha a variável EDITRC */
        const char *home = getenv("HOME");
        if (!home) return -1;
        snprintf(pathbuf, sizeof pathbuf, "%s/.editrc", home);
        fname = pathbuf;
    }
    FILE *f = fopen(fname, "r");
    if (!f) return -1;
    char line[2048];
    int err = 0;
    while (fgets(line, sizeof line, f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\n' || *p == '#' || !*p) continue;
        void *t = tok_init(0);
        int ac = 0;
        const char **av = 0;
        int r = t ? tok_str(t, p, &ac, &av) : -1;
        err = r == 0 && ac > 0 ? el_parse_u8(e, ac, (char **)av) : r == 0 ? 0 : -1;
        tok_end(t);
        if (err == -1) break;
    }
    fclose(f);
    return err;
}

/* completar nome de arquivo na palavra antes do cursor (o readline_mos.c lista o diretório) */
unsigned char _el_fn_complete(void *ev, int ch) {
    (void)ch;
#ifdef MOS_HOST_TEST
    (void)ev;
    return CC_ERROR;
#else
    el_t *e = ev;
    if (!e) return CC_ERROR;
    size_t st = e->cur;
    while (st > 0 && e->buf[st - 1] != ' ' && e->buf[st - 1] != '\t') st--;
    char *word = w2u(e->buf + st, e->cur - st);
    if (!word) return CC_ERROR;
    char *m = rl_filename_completion_function(word, 0);
    char *m2 = m ? rl_filename_completion_function(word, 1) : 0;
    unsigned char r = CC_ERROR;
    if (m && !m2) {
        size_t wl = strlen(word);
        if (strlen(m) >= wl) {
            lw_t *rest = u2w(m + wl, 0);
            if (rest) { if (!rest[0] || el_winsertstr(e, rest) == 0) r = CC_REFRESH; free(rest); }
        }
    } else if (m) r = CC_REFRESH_BEEP;
    free(m);
    if (m2) { free(m2); char *x; for (int i = 2; (x = rl_filename_completion_function(word, i)); i++) free(x); }
    free(word);
    return r;
#endif
}
unsigned char _el_fn_sh_complete(void *ev, int ch) { return _el_fn_complete(ev, ch); }
