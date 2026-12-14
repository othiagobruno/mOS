/*
 * mOS — /bin/sh e /usr/bin/sh (Mach-O): shell POSIX para os scripts que apps e instaladores rodam (o lançador
 * "#!/bin/sh" de uma CLI dentro do bundle, "sh -c" do Node/Electron, scripts de pós-instalação). Código original.
 *   sh [-eux] [-c comando [nome [arg...]] | script [arg...]]      sem script nem -c: lê o script da entrada padrão
 * Gramática: listas (; & e quebra de linha), && e ||, pipelines (|, !), if/elif/else, while/until, for, case,
 * { }, ( ), funções, redirecionamentos (< > >> <> >& <& << <<- com descritor), atribuições e exec.
 * Expansões: aspas ' " \, $var ${var} ${var:-x} ${var-x} ${var:=x} ${var:+x} ${var:?x} ${#var} ${var#p} ${var##p}
 * ${var%p} ${var%%p}, $@ $* $# $? $$ $! $- $0..$9, $(...) e `...`, $((aritmética)), ~ e glob (* ? [).
 * Embutidos: : true false echo printf cd pwd exit export unset set shift exec test [ command type eval . source
 * return local read trap umask wait break continue readlink dirname basename sleep kill getopts (sem getopts).
 * set -e, -u, -x, -f e -o pipefail. Sem modo interativo nem controle de jobs (o Terminal do mOS tem o seu).
 */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <glob.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;

/* ------------------------------------------------------------------ utilidades */
static void *xmalloc(size_t n) { void *p = malloc(n ? n : 1); if (!p) { write(2, "sh: sem memória\n", 17); _exit(2); } return p; }
static void *xrealloc(void *p, size_t n) { p = realloc(p, n ? n : 1); if (!p) { write(2, "sh: sem memória\n", 17); _exit(2); } return p; }
static char *xstrdup(const char *s) { size_t n = strlen(s); char *r = xmalloc(n + 1); memcpy(r, s, n + 1); return r; }
static char *xstrndup(const char *s, size_t n) { char *r = xmalloc(n + 1); memcpy(r, s, n); r[n] = 0; return r; }

typedef struct { char *s; size_t n, cap; } sbuf;
static void sb_putc(sbuf *b, char c) { if (b->n + 2 > b->cap) { b->cap = b->cap ? b->cap * 2 : 64; b->s = xrealloc(b->s, b->cap); } b->s[b->n++] = c; b->s[b->n] = 0; }
static void sb_puts(sbuf *b, const char *s) { while (*s) sb_putc(b, *s++); }
static char *sb_take(sbuf *b) { if (!b->s) return xstrdup(""); char *r = b->s; b->s = NULL; b->n = b->cap = 0; return r; }

typedef struct { char **v; int n, cap; } vec;
static void vec_push(vec *a, char *s) { if (a->n + 2 > a->cap) { a->cap = a->cap ? a->cap * 2 : 8; a->v = xrealloc(a->v, sizeof(char *) * a->cap); } a->v[a->n++] = s; a->v[a->n] = NULL; }

static const char *progname = "sh";
static void errmsg(const char *fmt, ...) {
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    int k = snprintf(b, sizeof b, "%s: ", progname);
    vsnprintf(b + k, sizeof b - k, fmt, ap);
    va_end(ap);
    size_t n = strlen(b);
    if (n < sizeof b - 1) b[n++] = '\n';
    write(2, b, n);
}

/* ------------------------------------------------------------------ variáveis */
typedef struct var { char *name, *val; int exp; struct var *next; } var;
static var *vars;
static var *var_find(const char *n) { for (var *v = vars; v; v = v->next) if (!strcmp(v->name, n)) return v; return NULL; }
static const char *getvar(const char *n) { var *v = var_find(n); return v ? v->val : NULL; }
static void setvar(const char *n, const char *val, int exp) {
    var *v = var_find(n);
    if (!v) { v = xmalloc(sizeof *v); v->name = xstrdup(n); v->val = NULL; v->exp = 0; v->next = vars; vars = v; }
    if (val) { free(v->val); v->val = xstrdup(val); }
    if (exp) v->exp = 1;
}
static void unsetvar(const char *n) {
    for (var **pp = &vars; *pp; pp = &(*pp)->next)
        if (!strcmp((*pp)->name, n)) { var *v = *pp; *pp = v->next; free(v->name); free(v->val); free(v); return; }
}
static int valid_name(const char *s, size_t n) {
    if (!n || !(isalpha((unsigned char)s[0]) || s[0] == '_')) return 0;
    for (size_t i = 1; i < n; i++) if (!(isalnum((unsigned char)s[i]) || s[i] == '_')) return 0;
    return 1;
}
static char **build_env(vec *extra) {
    vec e = {0};
    for (var *v = vars; v; v = v->next) {
        if (!v->exp || !v->val) continue;
        int dup = 0;
        if (extra) for (int i = 0; i < extra->n; i++) { const char *q = strchr(extra->v[i], '='); if (q && (size_t)(q - extra->v[i]) == strlen(v->name) && !strncmp(extra->v[i], v->name, q - extra->v[i])) dup = 1; }
        if (dup) continue;
        size_t a = strlen(v->name), b = strlen(v->val);
        char *s = xmalloc(a + b + 2);
        memcpy(s, v->name, a); s[a] = '='; memcpy(s + a + 1, v->val, b + 1);
        vec_push(&e, s);
    }
    if (extra) for (int i = 0; i < extra->n; i++) vec_push(&e, xstrdup(extra->v[i]));
    if (!e.v) vec_push(&e, NULL), e.n = 0;
    return e.v;
}

/* estado */
static int opt_e, opt_u, opt_x, opt_f, opt_pipefail;
static int last_status, subst_ran, subst_st, cond_depth, loop_depth, brk_levels, cont_levels, returning, in_func;
static pid_t last_bg;
static char **posv; static int posc;   /* $1.. */
static char *arg0;
static char self_path[PATH_MAX];

/* ------------------------------------------------------------------ árvore */
enum { N_CMD, N_PIPE, N_AND, N_OR, N_SEQ, N_BG, N_NOT, N_IF, N_WHILE, N_UNTIL, N_FOR, N_CASE, N_GROUP, N_SUB, N_FUNC };
enum { R_IN, R_OUT, R_APP, R_DUPOUT, R_DUPIN, R_RW, R_HERE, R_CLOB };
typedef struct redir { int fd, op, quoted; char *word; struct redir *next; } redir;
typedef struct node node;
struct node {
    int t;
    node *a, *b, *c;            /* filhos: condição/corpo/senão; esquerda/direita */
    vec words, assigns;         /* N_CMD; N_FOR: palavras do in (words), has_in */
    int has_in;
    redir *r;
    char *name;                 /* N_FOR variável; N_FUNC nome; N_CASE palavra */
    node **list; int n;         /* N_PIPE, N_SEQ */
    vec *pats; node **bodies; int ncase;   /* N_CASE */
};
static node *nnew(int t) { node *x = xmalloc(sizeof *x); memset(x, 0, sizeof *x); x->t = t; return x; }
static void nlist_push(node *x, node *c) { x->list = xrealloc(x->list, sizeof(node *) * (x->n + 1)); x->list[x->n++] = c; }

typedef struct func { char *name; node *body; struct func *next; } func;
static func *funcs;
static func *func_find(const char *n) { for (func *f = funcs; f; f = f->next) if (!strcmp(f->name, n)) return f; return NULL; }

/* ------------------------------------------------------------------ análise */
static char *src; static size_t pos, srclen; static int perr;
static void syntax(const char *what) { if (!perr) errmsg("erro de sintaxe: %s", what); perr = 1; }

static void skip_blanks(void) {
    for (;;) {
        char c = src[pos];
        if (c == ' ' || c == '\t' || c == '\r') pos++;
        else if (c == '\\' && src[pos + 1] == '\n') pos += 2;
        else if (c == '#') { while (src[pos] && src[pos] != '\n') pos++; }
        else break;
    }
}
static int is_meta(char c) { return c == 0 || c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ';' || c == '&' || c == '|' || c == '(' || c == ')' || c == '<' || c == '>'; }

/* pula até o fecho de $(...) respeitando aspas e parênteses aninhados; devolve a posição depois do ')' */
static size_t skip_paren(size_t i) {
    int depth = 1;
    while (src[i] && depth) {
        char c = src[i];
        if (c == '\\' && src[i + 1]) { i += 2; continue; }
        if (c == '\'') { i++; while (src[i] && src[i] != '\'') i++; if (src[i]) i++; continue; }
        if (c == '"') { i++; while (src[i] && src[i] != '"') { if (src[i] == '\\' && src[i + 1]) i++; i++; } if (src[i]) i++; continue; }
        if (c == '`') { i++; while (src[i] && src[i] != '`') { if (src[i] == '\\' && src[i + 1]) i++; i++; } if (src[i]) i++; continue; }
        if (c == '(') depth++;
        else if (c == ')') depth--;
        i++;
    }
    return i;
}
static size_t skip_brace(size_t i) {
    int depth = 1;
    while (src[i] && depth) {
        char c = src[i];
        if (c == '\\' && src[i + 1]) { i += 2; continue; }
        if (c == '\'') { i++; while (src[i] && src[i] != '\'') i++; if (src[i]) i++; continue; }
        if (c == '"') { i++; while (src[i] && src[i] != '"') { if (src[i] == '\\' && src[i + 1]) i++; i++; } if (src[i]) i++; continue; }
        if (c == '$' && src[i + 1] == '{') { i = skip_brace(i + 2); continue; }
        if (c == '$' && src[i + 1] == '(') { i = skip_paren(i + 2); continue; }
        if (c == '{') depth++;
        else if (c == '}') depth--;
        i++;
    }
    return i;
}

/* palavra crua (com aspas), ou NULL se não há palavra aqui */
static char *read_word(void) {
    skip_blanks();
    size_t st = pos;
    while (!is_meta(src[pos])) {
        char c = src[pos];
        if (c == '\\') { pos += src[pos + 1] ? 2 : 1; continue; }
        if (c == '\'') { pos++; while (src[pos] && src[pos] != '\'') pos++; if (!src[pos]) { syntax("aspas simples sem fecho"); return NULL; } pos++; continue; }
        if (c == '"') {
            pos++;
            while (src[pos] && src[pos] != '"') {
                if (src[pos] == '\\' && src[pos + 1]) { pos += 2; continue; }
                if (src[pos] == '$' && src[pos + 1] == '(') { pos = skip_paren(pos + 2); continue; }
                if (src[pos] == '$' && src[pos + 1] == '{') { pos = skip_brace(pos + 2); continue; }
                if (src[pos] == '`') { pos++; while (src[pos] && src[pos] != '`') { if (src[pos] == '\\' && src[pos + 1]) pos++; pos++; } if (src[pos]) pos++; continue; }
                pos++;
            }
            if (!src[pos]) { syntax("aspas duplas sem fecho"); return NULL; }
            pos++;
            continue;
        }
        if (c == '`') { pos++; while (src[pos] && src[pos] != '`') { if (src[pos] == '\\' && src[pos + 1]) pos++; pos++; } if (src[pos]) pos++; continue; }
        if (c == '$' && src[pos + 1] == '(') { pos = skip_paren(pos + 2); continue; }
        if (c == '$' && src[pos + 1] == '{') { pos = skip_brace(pos + 2); continue; }
        pos++;
    }
    if (pos == st) return NULL;
    return xstrndup(src + st, pos - st);
}
static int peek_word_is(const char *w) {
    size_t save = pos; int pe = perr;
    char *x = read_word();
    int r = x && !strcmp(x, w);
    free(x);
    pos = save; perr = pe;
    return r;
}
static int peek_reserved(void) {
    static const char *const rw[] = {"then", "else", "elif", "fi", "do", "done", "esac", "}", "in", NULL};
    size_t save = pos; int pe = perr;
    char *x = read_word();
    int r = 0;
    if (x) for (int i = 0; rw[i]; i++) if (!strcmp(x, rw[i])) r = 1;
    free(x);
    pos = save; perr = pe;
    return r;
}
static void expect_word(const char *w) {
    skip_blanks();
    while (src[pos] == '\n' || src[pos] == ';') { if (src[pos] == ';' && src[pos + 1] == ';') break; pos++; skip_blanks(); }
    char *x = read_word();
    if (!x || strcmp(x, w)) { char m[64]; snprintf(m, sizeof m, "esperava '%s'", w); syntax(m); }
    free(x);
}
static void linebreak(void) { for (;;) { skip_blanks(); if (src[pos] == '\n') pos++; else break; } }

/* <<DELIM: o corpo são as linhas depois da linha atual; saem do texto do script */
static char *take_heredoc(const char *delim, int strip) {
    size_t eol = pos;
    while (src[eol] && src[eol] != '\n') eol++;
    if (!src[eol]) return xstrdup("");
    size_t i = eol + 1, start = i;
    sbuf b = {0};
    for (;;) {
        size_t ls = i;
        while (src[i] && src[i] != '\n') i++;
        size_t le = i;
        size_t s2 = ls;
        if (strip) while (s2 < le && src[s2] == '\t') s2++;
        if (le - s2 == strlen(delim) && !strncmp(src + s2, delim, le - s2)) { if (src[i]) i++; break; }
        for (size_t k = s2; k < le; k++) sb_putc(&b, src[k]);
        sb_putc(&b, '\n');
        if (!src[i]) break;
        i++;
    }
    memmove(src + start, src + i, srclen - i + 1);
    srclen -= i - start;
    return sb_take(&b);
}

static node *parse_list(int stop_paren);
static node *parse_command(void);

static int parse_redir(redir **rl) {
    skip_blanks();
    size_t save = pos;
    int fd = -1;
    if (isdigit((unsigned char)src[pos])) {
        size_t k = pos; int v = 0;
        while (isdigit((unsigned char)src[k])) v = v * 10 + (src[k++] - '0');
        if (src[k] == '<' || src[k] == '>') { fd = v; pos = k; } else return 0;
    }
    char c = src[pos];
    if (c != '<' && c != '>') { pos = save; return 0; }
    int op;
    if (c == '<') {
        if (src[pos + 1] == '<') { op = R_HERE; pos += 2; }
        else if (src[pos + 1] == '&') { op = R_DUPIN; pos += 2; }
        else if (src[pos + 1] == '>') { op = R_RW; pos += 2; }
        else { op = R_IN; pos++; }
        if (fd < 0) fd = 0;
    } else {
        if (src[pos + 1] == '>') { op = R_APP; pos += 2; }
        else if (src[pos + 1] == '&') { op = R_DUPOUT; pos += 2; }
        else if (src[pos + 1] == '|') { op = R_CLOB; pos += 2; }
        else { op = R_OUT; pos++; }
        if (fd < 0) fd = 1;
    }
    int strip = 0;
    if (op == R_HERE && src[pos] == '-') { strip = 1; pos++; }
    char *w = read_word();
    if (!w) { syntax("redirecionamento sem alvo"); return 1; }
    redir *r = xmalloc(sizeof *r);
    memset(r, 0, sizeof *r);
    r->fd = fd; r->op = op; r->word = w;
    if (op == R_HERE) {
        /* o delimitador perde as aspas; com aspas o corpo não é expandido */
        sbuf d = {0};
        for (char *p = w; *p; p++) {
            if (*p == '\'' || *p == '"') { r->quoted = 1; continue; }
            if (*p == '\\' && p[1]) { r->quoted = 1; p++; }
            sb_putc(&d, *p);
        }
        char *delim = sb_take(&d);
        r->word = take_heredoc(delim, strip);
        free(delim); free(w);
    }
    redir **pp = rl;
    while (*pp) pp = &(*pp)->next;
    *pp = r;
    return 1;
}
static void parse_redirs(redir **rl) { while (parse_redir(rl)) if (perr) return; }

static node *parse_compound_body(const char *endw) {
    node *b = parse_list(0);
    expect_word(endw);
    return b;
}

static node *parse_if(void) {
    node *x = nnew(N_IF);
    x->a = parse_list(0);
    expect_word("then");
    x->b = parse_list(0);
    skip_blanks();
    if (peek_word_is("elif")) { free(read_word()); x->c = parse_if(); return x; }
    if (peek_word_is("else")) { free(read_word()); x->c = parse_list(0); }
    expect_word("fi");
    return x;
}

static node *parse_case(void) {
    node *x = nnew(N_CASE);
    x->name = read_word();
    if (!x->name) { syntax("case sem palavra"); return x; }
    linebreak();
    expect_word("in");
    for (;;) {
        linebreak();
        if (peek_word_is("esac")) { free(read_word()); break; }
        if (perr || !src[pos]) { syntax("case sem esac"); break; }
        skip_blanks();
        if (src[pos] == '(') pos++;
        vec pats = {0};
        for (;;) {
            char *p = read_word();
            if (!p) { syntax("padrão do case"); return x; }
            vec_push(&pats, p);
            skip_blanks();
            if (src[pos] == '|') { pos++; continue; }
            if (src[pos] == ')') { pos++; break; }
            syntax("esperava ')' no case");
            return x;
        }
        node *body = parse_list(0);
        x->pats = xrealloc(x->pats, sizeof(vec) * (x->ncase + 1));
        x->bodies = xrealloc(x->bodies, sizeof(node *) * (x->ncase + 1));
        x->pats[x->ncase] = pats;
        x->bodies[x->ncase] = body;
        x->ncase++;
        skip_blanks();
        if (src[pos] == ';' && src[pos + 1] == ';') pos += 2;
    }
    return x;
}

static node *parse_command(void) {
    skip_blanks();
    node *x = NULL;
    if (src[pos] == '(') {
        pos++;
        x = nnew(N_SUB);
        x->a = parse_list(1);
        skip_blanks();
        if (src[pos] != ')') syntax("esperava ')'"); else pos++;
    } else if (peek_word_is("{")) {
        free(read_word());
        x = nnew(N_GROUP);
        x->a = parse_compound_body("}");
    } else if (peek_word_is("if")) {
        free(read_word());
        x = parse_if();
    } else if (peek_word_is("while") || peek_word_is("until")) {
        char *w = read_word();
        x = nnew(!strcmp(w, "while") ? N_WHILE : N_UNTIL);
        free(w);
        x->a = parse_list(0);
        expect_word("do");
        x->b = parse_compound_body("done");
    } else if (peek_word_is("for")) {
        free(read_word());
        x = nnew(N_FOR);
        x->name = read_word();
        if (!x->name) { syntax("for sem variável"); return x; }
        skip_blanks();
        while (src[pos] == '\n') { pos++; skip_blanks(); }
        if (peek_word_is("in")) {
            free(read_word());
            x->has_in = 1;
            for (;;) {
                skip_blanks();
                if (src[pos] == ';' || src[pos] == '\n' || !src[pos]) break;
                char *w = read_word();
                if (!w) break;
                vec_push(&x->words, w);
            }
        }
        skip_blanks();
        if (src[pos] == ';') pos++;
        linebreak();
        expect_word("do");
        x->b = parse_compound_body("done");
    } else if (peek_word_is("case")) {
        free(read_word());
        x = parse_case();
    }
    if (x) { parse_redirs(&x->r); return x; }

    /* comando simples (ou definição de função) */
    x = nnew(N_CMD);
    for (;;) {
        if (perr) return x;
        if (parse_redir(&x->r)) continue;
        skip_blanks();
        if (is_meta(src[pos])) {
            if (src[pos] == '(' && x->words.n == 1 && x->assigns.n == 0 && valid_name(x->words.v[0], strlen(x->words.v[0]))) {
                pos++;
                skip_blanks();
                if (src[pos] != ')') { syntax("esperava ')' na função"); return x; }
                pos++;
                linebreak();
                node *f = nnew(N_FUNC);
                f->name = x->words.v[0];
                f->a = parse_command();
                return f;
            }
            break;
        }
        char *w = read_word();
        if (!w) break;
        char *eq = strchr(w, '=');
        if (x->words.n == 0 && eq && valid_name(w, eq - w)) vec_push(&x->assigns, w);
        else vec_push(&x->words, w);
    }
    if (!x->words.n && !x->assigns.n && !x->r) syntax("comando vazio");
    return x;
}

static node *parse_pipeline(void) {
    skip_blanks();
    int neg = 0;
    while (peek_word_is("!")) { free(read_word()); neg ^= 1; }
    node *first = parse_command();
    node *p = NULL;
    for (;;) {
        skip_blanks();
        if (src[pos] == '|' && src[pos + 1] != '|') {
            pos++;
            linebreak();
            if (!p) { p = nnew(N_PIPE); nlist_push(p, first); }
            nlist_push(p, parse_command());
            if (perr) break;
        } else break;
    }
    node *r = p ? p : first;
    if (neg) { node *n = nnew(N_NOT); n->a = r; r = n; }
    return r;
}

static node *parse_andor(void) {
    node *l = parse_pipeline();
    for (;;) {
        if (perr) return l;
        skip_blanks();
        if (src[pos] == '&' && src[pos + 1] == '&') { pos += 2; linebreak(); node *x = nnew(N_AND); x->a = l; x->b = parse_pipeline(); l = x; }
        else if (src[pos] == '|' && src[pos + 1] == '|') { pos += 2; linebreak(); node *x = nnew(N_OR); x->a = l; x->b = parse_pipeline(); l = x; }
        else return l;
    }
}

static node *parse_list(int stop_paren) {
    node *seq = nnew(N_SEQ);
    for (;;) {
        if (perr) break;
        skip_blanks();
        char c = src[pos];
        if (c == '\n' || (c == ';' && src[pos + 1] != ';')) { pos++; continue; }
        if (!c) break;
        if (c == ')' ) break;
        if (c == ';' && src[pos + 1] == ';') break;
        if (peek_reserved()) break;
        node *x = parse_andor();
        skip_blanks();
        if (src[pos] == '&' && src[pos + 1] != '&') { pos++; node *bg = nnew(N_BG); bg->a = x; x = bg; }
        nlist_push(seq, x);
    }
    (void)stop_paren;
    return seq;
}

static node *parse_string(const char *text, int *ok) {
    char *s0 = src; size_t p0 = pos, l0 = srclen; int e0 = perr;
    srclen = strlen(text);
    src = xmalloc(srclen + 2);
    memcpy(src, text, srclen + 1);
    src[srclen + 1] = 0;
    pos = 0; perr = 0;
    node *n = parse_list(0);
    skip_blanks();
    if (!perr && src[pos]) { char m[64]; snprintf(m, sizeof m, "inesperado perto de '%.10s'", src + pos); syntax(m); }
    *ok = !perr;
    src = s0; pos = p0; srclen = l0; perr = e0;   /* o texto antigo fica (as palavras apontam para cópias próprias) */
    return n;
}

/* ------------------------------------------------------------------ execução: declarações */
static int run(node *x);
static int run_string(const char *text);
static char *cmd_subst(const char *text);
static void sh_exit(int st) __attribute__((noreturn));
static void sh_exit(int st) { fflush(stdout); exit(st & 0xff); }

/* ------------------------------------------------------------------ aritmética $(( )) */
static const char *ap;
static long long ar_expr(void);
static void ar_ws(void) { while (*ap == ' ' || *ap == '\t' || *ap == '\n') ap++; }
static long long ar_prim(void) {
    ar_ws();
    if (*ap == '(') { ap++; long long v = ar_expr(); ar_ws(); if (*ap == ')') ap++; return v; }
    if (*ap == '-') { ap++; return -ar_prim(); }
    if (*ap == '+') { ap++; return ar_prim(); }
    if (*ap == '!') { ap++; return !ar_prim(); }
    if (*ap == '~') { ap++; return ~ar_prim(); }
    if (isdigit((unsigned char)*ap)) return strtoll(ap, (char **)&ap, 0);
    if (isalpha((unsigned char)*ap) || *ap == '_') {
        const char *s = ap;
        while (isalnum((unsigned char)*ap) || *ap == '_') ap++;
        char n[128]; snprintf(n, sizeof n, "%.*s", (int)(ap - s), s);
        const char *v = getvar(n);
        return v ? strtoll(v, NULL, 0) : 0;
    }
    return 0;
}
static long long ar_mul(void) { long long v = ar_prim(); for (;;) { ar_ws(); if (*ap == '*') { ap++; v *= ar_prim(); } else if (*ap == '/') { ap++; long long d = ar_prim(); v = d ? v / d : 0; } else if (*ap == '%') { ap++; long long d = ar_prim(); v = d ? v % d : 0; } else return v; } }
static long long ar_add(void) { long long v = ar_mul(); for (;;) { ar_ws(); if (*ap == '+') { ap++; v += ar_mul(); } else if (*ap == '-') { ap++; v -= ar_mul(); } else return v; } }
static long long ar_shift(void) { long long v = ar_add(); for (;;) { ar_ws(); if (ap[0] == '<' && ap[1] == '<') { ap += 2; v <<= ar_add(); } else if (ap[0] == '>' && ap[1] == '>') { ap += 2; v >>= ar_add(); } else return v; } }
static long long ar_rel(void) { long long v = ar_shift(); for (;;) { ar_ws(); if (ap[0] == '<' && ap[1] == '=') { ap += 2; v = v <= ar_shift(); } else if (ap[0] == '>' && ap[1] == '=') { ap += 2; v = v >= ar_shift(); } else if (*ap == '<') { ap++; v = v < ar_shift(); } else if (*ap == '>') { ap++; v = v > ar_shift(); } else return v; } }
static long long ar_eq(void) { long long v = ar_rel(); for (;;) { ar_ws(); if (ap[0] == '=' && ap[1] == '=') { ap += 2; v = v == ar_rel(); } else if (ap[0] == '!' && ap[1] == '=') { ap += 2; v = v != ar_rel(); } else return v; } }
static long long ar_band(void) { long long v = ar_eq(); for (;;) { ar_ws(); if (*ap == '&' && ap[1] != '&') { ap++; v &= ar_eq(); } else return v; } }
static long long ar_xor(void) { long long v = ar_band(); for (;;) { ar_ws(); if (*ap == '^') { ap++; v ^= ar_band(); } else return v; } }
static long long ar_bor(void) { long long v = ar_xor(); for (;;) { ar_ws(); if (*ap == '|' && ap[1] != '|') { ap++; v |= ar_xor(); } else return v; } }
static long long ar_land(void) { long long v = ar_bor(); for (;;) { ar_ws(); if (ap[0] == '&' && ap[1] == '&') { ap += 2; long long r = ar_bor(); v = v && r; } else return v; } }
static long long ar_expr(void) {
    long long v = ar_land();
    for (;;) {
        ar_ws();
        if (ap[0] == '|' && ap[1] == '|') { ap += 2; long long r = ar_land(); v = v || r; }
        else if (*ap == '?') { ap++; long long a = ar_expr(); ar_ws(); if (*ap == ':') ap++; long long b = ar_expr(); v = v ? a : b; }
        else return v;
    }
}

/* ------------------------------------------------------------------ expansão */
typedef struct {
    vec fields;
    sbuf cur;
    int have;         /* o campo atual existe (mesmo vazio, por aspas) */
    int split;        /* separa campos e faz glob */
    int globchars;    /* * ? [ fora de aspas no campo atual */
} xp;

static void xp_end(xp *e) {
    if (!e->have && !e->cur.n) return;
    char *s = sb_take(&e->cur);
    if (e->split && e->globchars && !opt_f) {
        glob_t g;
        if (glob(s, 0, NULL, &g) == 0 && g.gl_pathc) {
            for (size_t i = 0; i < g.gl_pathc; i++) vec_push(&e->fields, xstrdup(g.gl_pathv[i]));
            globfree(&g);
            free(s);
            e->have = 0; e->globchars = 0;
            return;
        }
    }
    vec_push(&e->fields, s);
    e->have = 0; e->globchars = 0;
}
static int ifs_char(char c) { const char *ifs = getvar("IFS"); if (!ifs) ifs = " \t\n"; return c && strchr(ifs, c) != NULL; }
/* texto vindo de expansão: fora de aspas, com split, é separado nos IFS */
static void xp_add_exp(xp *e, const char *s, int quoted) {
    if (quoted || !e->split) { sb_puts(&e->cur, s); if (quoted) e->have = 1; return; }
    for (; *s; s++) {
        if (ifs_char(*s)) { xp_end(e); continue; }
        sb_putc(&e->cur, *s);
        e->have = 1;
    }
}

static char *special_param(char c) {
    char b[64];
    switch (c) {
    case '?': snprintf(b, sizeof b, "%d", last_status); return xstrdup(b);
    case '$': snprintf(b, sizeof b, "%d", (int)getpid()); return xstrdup(b);
    case '!': if (!last_bg) return xstrdup(""); snprintf(b, sizeof b, "%d", (int)last_bg); return xstrdup(b);
    case '#': snprintf(b, sizeof b, "%d", posc); return xstrdup(b);
    case '-': { int k = 0; if (opt_e) b[k++] = 'e'; if (opt_u) b[k++] = 'u'; if (opt_x) b[k++] = 'x'; if (opt_f) b[k++] = 'f'; b[k] = 0; return xstrdup(b); }
    case '0': return xstrdup(arg0 ? arg0 : "sh");
    }
    return NULL;
}
static char *param_value(const char *name, int *isset) {
    *isset = 1;
    if (!name[1] || isdigit((unsigned char)name[0])) {
        if (isdigit((unsigned char)name[0])) {
            int k = atoi(name);
            if (k == 0) return xstrdup(arg0 ? arg0 : "sh");
            if (k <= posc) return xstrdup(posv[k - 1]);
            *isset = 0;
            return xstrdup("");
        }
        char *s = special_param(name[0]);
        if (s) return s;
    }
    if (!strcmp(name, "@") || !strcmp(name, "*")) {
        sbuf b = {0};
        for (int i = 0; i < posc; i++) { if (i) sb_putc(&b, ' '); sb_puts(&b, posv[i]); }
        if (!posc) *isset = 0;
        return sb_take(&b);
    }
    const char *v = getvar(name);
    if (!v) { *isset = 0; return xstrdup(""); }
    return xstrdup(v);
}
static char *expand_str(const char *w, int heredoc);

/* ${...}: o texto entre as chaves */
static char *brace_param(const char *in, int quoted) {
    (void)quoted;
    if (in[0] == '#' && in[1]) {   /* ${#var} */
        int isset; char *v = param_value(in + 1, &isset);
        char b[32]; snprintf(b, sizeof b, "%zu", strlen(v)); free(v);
        return xstrdup(b);
    }
    size_t n = 0;
    if (isalpha((unsigned char)in[0]) || in[0] == '_') while (isalnum((unsigned char)in[n]) || in[n] == '_') n++;
    else if (isdigit((unsigned char)in[0])) while (isdigit((unsigned char)in[n])) n++;
    else if (in[0]) n = 1;
    char name[256]; snprintf(name, sizeof name, "%.*s", (int)n, in);
    const char *op = in + n;
    int isset;
    char *val = param_value(name, &isset);
    if (!*op) {
        if (!isset && opt_u && strcmp(name, "@") && strcmp(name, "*")) { errmsg("%s: parâmetro não definido", name); sh_exit(2); }
        return val;
    }
    int colon = 0;
    if (*op == ':') { colon = 1; op++; }
    char o = *op++;
    int empty = !isset || (colon && !*val);
    if (o == '-' || o == '=' || o == '?' || o == '+') {
        if (o == '+') { free(val); return empty ? xstrdup("") : expand_str(op, 0); }
        if (!empty) return val;
        free(val);
        char *w = expand_str(op, 0);
        if (o == '=') setvar(name, w, 0);
        if (o == '?') { errmsg("%s: %s", name, *w ? w : "parâmetro vazio ou não definido"); sh_exit(2); }
        return w;
    }
    if (o == '#' || o == '%') {
        int longest = 0;
        if (*op == o) { longest = 1; op++; }
        char *pat = expand_str(op, 0);
        size_t L = strlen(val);
        char *res = NULL;
        if (o == '#') {
            if (longest) { for (size_t k = L + 1; k-- > 0;) { char c = val[k]; val[k] = 0; int m = !fnmatch(pat, val, 0); val[k] = c; if (m) { res = xstrdup(val + k); break; } } }
            else { for (size_t k = 0; k <= L; k++) { char c = val[k]; val[k] = 0; int m = !fnmatch(pat, val, 0); val[k] = c; if (m) { res = xstrdup(val + k); break; } } }
        } else {
            if (longest) { for (size_t k = 0; k <= L; k++) if (!fnmatch(pat, val + k, 0)) { res = xstrndup(val, k); break; } }
            else { for (size_t k = L + 1; k-- > 0;) if (!fnmatch(pat, val + k, 0)) { res = xstrndup(val, k); break; } }
        }
        free(pat);
        if (!res) return val;
        free(val);
        return res;
    }
    return val;
}

/* expande a palavra crua w em e (campos) */
static void expand_into(xp *e, const char *w) {
    int dq = 0;
    const char *p = w;
    if (*p == '~' && !dq) {
        const char *q = p + 1;
        while (*q && *q != '/') q++;
        if (q == p + 1) { const char *h = getvar("HOME"); sb_puts(&e->cur, h ? h : ""); e->have = 1; p = q; }
    }
    while (*p) {
        char c = *p;
        if (!dq && c == '\'') {
            p++;
            while (*p && *p != '\'') sb_putc(&e->cur, *p++);
            if (*p) p++;
            e->have = 1;
            continue;
        }
        if (c == '"') { dq = !dq; e->have = 1; p++; continue; }
        if (c == '\\') {
            if (!p[1]) { sb_putc(&e->cur, '\\'); p++; continue; }
            if (dq && !strchr("$`\"\\\n", p[1])) { sb_putc(&e->cur, '\\'); p++; continue; }
            if (p[1] != '\n') sb_putc(&e->cur, p[1]);
            e->have = 1;
            p += 2;
            continue;
        }
        if (c == '`') {
            sbuf cmd = {0};
            p++;
            while (*p && *p != '`') {
                if (*p == '\\' && (p[1] == '`' || p[1] == '\\' || p[1] == '$')) { sb_putc(&cmd, p[1]); p += 2; continue; }
                sb_putc(&cmd, *p++);
            }
            if (*p) p++;
            char *t = sb_take(&cmd);
            char *out = cmd_subst(t);
            free(t);
            xp_add_exp(e, out, dq);
            free(out);
            continue;
        }
        if (c == '$') {
            if (p[1] == '(' && p[2] == '(') {
                /* $(( ... )) */
                const char *s = p + 3; int depth = 2; const char *q = s;
                while (*q && depth) { if (*q == '(') depth++; else if (*q == ')') depth--; q++; }
                char *inner = xstrndup(s, (q - s) >= 2 ? (size_t)(q - s - 2) : 0);
                char *ex = expand_str(inner, 1);
                ap = ex;
                long long v = ar_expr();
                char b[32]; snprintf(b, sizeof b, "%lld", v);
                xp_add_exp(e, b, dq);
                free(inner); free(ex);
                p = q;
                continue;
            }
            if (p[1] == '(') {
                const char *s = p + 2;
                char *s0 = src; size_t p0 = pos;
                src = (char *)w; pos = (size_t)(s - w);
                size_t end = skip_paren(pos);
                src = s0; pos = p0;
                const char *q = w + end;
                char *t = xstrndup(s, (size_t)(q - s) - 1);
                char *out = cmd_subst(t);
                free(t);
                xp_add_exp(e, out, dq);
                free(out);
                p = q;
                continue;
            }
            if (p[1] == '{') {
                const char *s = p + 2;
                char *s0 = src; size_t p0 = pos;
                src = (char *)w; pos = (size_t)(s - w);
                size_t end = skip_brace(pos);
                src = s0; pos = p0;
                const char *q = w + end;
                char *inner = xstrndup(s, (size_t)(q - s) - 1);
                if ((!strcmp(inner, "@")) && dq) {
                    for (int i = 0; i < posc; i++) { if (i) xp_end(e); sb_puts(&e->cur, posv[i]); e->have = 1; }
                } else {
                    char *v = brace_param(inner, dq);
                    xp_add_exp(e, v, dq);
                    free(v);
                }
                free(inner);
                p = q;
                continue;
            }
            if (p[1] == '@' || p[1] == '*') {
                if (p[1] == '@' && dq) {
                    for (int i = 0; i < posc; i++) { if (i) xp_end(e); sb_puts(&e->cur, posv[i]); e->have = 1; }
                } else if (!dq && e->split) {
                    for (int i = 0; i < posc; i++) { xp_add_exp(e, posv[i], 0); xp_end(e); }
                } else {
                    int isset; char *v = param_value("*", &isset);
                    xp_add_exp(e, v, dq); free(v);
                }
                p += 2;
                continue;
            }
            if (p[1] && strchr("?$!#-0123456789", p[1])) {
                char n[2] = {p[1], 0};
                int isset; char *v = param_value(n, &isset);
                if (!isset && opt_u && isdigit((unsigned char)p[1])) { errmsg("$%c: parâmetro não definido", p[1]); sh_exit(2); }
                xp_add_exp(e, v, dq); free(v);
                p += 2;
                continue;
            }
            if (isalpha((unsigned char)p[1]) || p[1] == '_') {
                const char *s = p + 1, *q = s;
                while (isalnum((unsigned char)*q) || *q == '_') q++;
                char n[256]; snprintf(n, sizeof n, "%.*s", (int)(q - s), s);
                const char *v = getvar(n);
                if (!v && opt_u) { errmsg("%s: parâmetro não definido", n); sh_exit(2); }
                xp_add_exp(e, v ? v : "", dq);
                p = q;
                continue;
            }
            sb_putc(&e->cur, '$');
            e->have = 1;
            p++;
            continue;
        }
        if (!dq && (c == '*' || c == '?' || c == '[')) e->globchars = 1;
        sb_putc(&e->cur, c);
        e->have = 1;
        p++;
    }
}
/* palavra -> campos (com split e glob) */
static void expand_word(const char *w, vec *out) {
    xp e; memset(&e, 0, sizeof e); e.split = 1;
    expand_into(&e, w);
    xp_end(&e);
    for (int i = 0; i < e.fields.n; i++) vec_push(out, e.fields.v[i]);
    free(e.fields.v);
}
/* palavra -> uma string (atribuição, case, redirecionamento, heredoc) */
static char *expand_str(const char *w, int heredoc) {
    xp e; memset(&e, 0, sizeof e); e.split = 0;
    if (heredoc) {
        /* no heredoc só $, ` e \ têm efeito; as aspas ficam */
        sbuf b = {0};
        for (const char *p = w; *p; p++) {
            if (*p == '"' || *p == '\'') { sb_putc(&b, '\\'); }
            sb_putc(&b, *p);
        }
        char *t = sb_take(&b);
        expand_into(&e, t);
        free(t);
    } else expand_into(&e, w);
    char *r = sb_take(&e.cur);
    for (int i = 0; i < e.fields.n; i++) free(e.fields.v[i]);
    free(e.fields.v);
    return r;
}

/* ------------------------------------------------------------------ redirecionamentos */
typedef struct { int fd, saved; } fdsave;
typedef struct { fdsave s[16]; int n; } fdsaves;
static void save_fd(fdsaves *sv, int fd) {
    if (!sv || sv->n >= 16) return;
    for (int i = 0; i < sv->n; i++) if (sv->s[i].fd == fd) return;
    int d = fcntl(fd, F_DUPFD_CLOEXEC, 10);
    sv->s[sv->n].fd = fd; sv->s[sv->n].saved = d; sv->n++;
}
static void restore_fds(fdsaves *sv) {
    for (int i = sv->n; i-- > 0;) {
        if (sv->s[i].saved >= 0) { dup2(sv->s[i].saved, sv->s[i].fd); close(sv->s[i].saved); }
        else close(sv->s[i].fd);
    }
    sv->n = 0;
}
static int apply_redirs(redir *r, fdsaves *sv) {
    for (; r; r = r->next) {
        if (r->op == R_HERE) {
            char *body = r->quoted ? xstrdup(r->word) : expand_str(r->word, 1);
            int pp[2];
            if (pipe(pp) < 0) { errmsg("pipe: %s", strerror(errno)); free(body); return 1; }
            size_t L = strlen(body);
            if (L <= 16384) { write(pp[1], body, L); close(pp[1]); }
            else {
                pid_t k = fork();
                if (k == 0) { close(pp[0]); write(pp[1], body, L); _exit(0); }
                close(pp[1]);
            }
            free(body);
            save_fd(sv, r->fd);
            dup2(pp[0], r->fd);
            close(pp[0]);
            continue;
        }
        char *w = expand_str(r->word, 0);
        if (r->op == R_DUPOUT || r->op == R_DUPIN) {
            save_fd(sv, r->fd);
            if (!strcmp(w, "-")) close(r->fd);
            else if (dup2(atoi(w), r->fd) < 0) { errmsg("%s: descritor inválido", w); free(w); return 1; }
            free(w);
            continue;
        }
        int fl = r->op == R_IN ? O_RDONLY : r->op == R_RW ? O_RDWR | O_CREAT : r->op == R_APP ? O_WRONLY | O_CREAT | O_APPEND : O_WRONLY | O_CREAT | O_TRUNC;
        int fd = open(w, fl | O_CLOEXEC, 0666);
        if (fd < 0) { errmsg("%s: %s", w, strerror(errno)); free(w); return 1; }
        free(w);
        save_fd(sv, r->fd);
        if (fd != r->fd) { dup2(fd, r->fd); close(fd); }
        else fcntl(fd, F_SETFD, 0);
    }
    return 0;
}

/* ------------------------------------------------------------------ busca e exec */
static int find_in_path(const char *cmd, char *out, size_t cap) {
    if (strchr(cmd, '/')) { snprintf(out, cap, "%s", cmd); return access(out, F_OK) == 0; }
    const char *path = getvar("PATH");
    if (!path || !*path) path = "/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin:/Sistema/Programas";
    const char *s = path;
    for (;;) {
        const char *e = strchr(s, ':');
        size_t n = e ? (size_t)(e - s) : strlen(s);
        snprintf(out, cap, "%.*s%s%s", (int)n, s, n ? "/" : "", cmd);
        struct stat st;
        if (stat(out, &st) == 0 && S_ISREG(st.st_mode)) return 1;
        if (!e) break;
        s = e + 1;
    }
    return 0;
}
/* no filho (ou no exec): não volta */
static void do_exec(char **argv, vec *assigns) __attribute__((noreturn));
static void do_exec(char **argv, vec *assigns) {
    char path[PATH_MAX];
    char **env = build_env(assigns);
    if (!find_in_path(argv[0], path, sizeof path)) { errmsg("%s: comando não encontrado", argv[0]); _exit(127); }
    execve(path, argv, env);
    int er = errno;
    if (er == ENOEXEC) {
        /* script sem #!: roda com este shell */
        int n = 0; while (argv[n]) n++;
        char **nv = xmalloc(sizeof(char *) * (n + 2));
        nv[0] = "sh"; nv[1] = path;
        for (int i = 1; i <= n; i++) nv[i + 1] = argv[i];
        execve(self_path[0] ? self_path : "/bin/sh", nv, env);
    }
    errmsg("%s: %s", argv[0], strerror(er));
    _exit(er == ENOENT ? 127 : 126);
}

static int wait_status(pid_t pid) {
    int st = 0;
    while (waitpid(pid, &st, 0) < 0) if (errno != EINTR) return 127;
    if (WIFEXITED(st)) return WEXITSTATUS(st);
    if (WIFSIGNALED(st)) return 128 + WTERMSIG(st);
    return 1;
}

/* ------------------------------------------------------------------ embutidos */
static int b_test(int argc, char **argv);
static int is_builtin(const char *n);
static int run_builtin(int argc, char **argv, vec *assigns);

static int test_unary(const char *op, const char *a) {
    struct stat st;
    switch (op[1]) {
    case 'n': return *a != 0;
    case 'z': return *a == 0;
    case 'e': return stat(a, &st) == 0;
    case 'f': return stat(a, &st) == 0 && S_ISREG(st.st_mode);
    case 'd': return stat(a, &st) == 0 && S_ISDIR(st.st_mode);
    case 'L': case 'h': return lstat(a, &st) == 0 && S_ISLNK(st.st_mode);
    case 'x': return access(a, X_OK) == 0;
    case 'r': return access(a, R_OK) == 0;
    case 'w': return access(a, W_OK) == 0;
    case 's': return stat(a, &st) == 0 && st.st_size > 0;
    case 'b': return stat(a, &st) == 0 && S_ISBLK(st.st_mode);
    case 'c': return stat(a, &st) == 0 && S_ISCHR(st.st_mode);
    case 'p': return stat(a, &st) == 0 && S_ISFIFO(st.st_mode);
    case 'S': return stat(a, &st) == 0 && S_ISSOCK(st.st_mode);
    case 't': return isatty(atoi(a));
    }
    return -1;
}
static int is_unary_op(const char *s) { return s[0] == '-' && s[1] && !s[2] && strchr("nzefdLhxrwsbcpSt", s[1]); }
static int test_binary(const char *a, const char *op, const char *b) {
    if (!strcmp(op, "=") || !strcmp(op, "==")) return !strcmp(a, b);
    if (!strcmp(op, "!=")) return strcmp(a, b) != 0;
    if (!strcmp(op, "<")) return strcmp(a, b) < 0;
    if (!strcmp(op, ">")) return strcmp(a, b) > 0;
    long long x = strtoll(a, NULL, 10), y = strtoll(b, NULL, 10);
    if (!strcmp(op, "-eq")) return x == y;
    if (!strcmp(op, "-ne")) return x != y;
    if (!strcmp(op, "-lt")) return x < y;
    if (!strcmp(op, "-le")) return x <= y;
    if (!strcmp(op, "-gt")) return x > y;
    if (!strcmp(op, "-ge")) return x >= y;
    struct stat sa, sb2;
    if (!strcmp(op, "-nt")) return stat(a, &sa) == 0 && (stat(b, &sb2) != 0 || sa.st_mtime > sb2.st_mtime);
    if (!strcmp(op, "-ot")) return stat(b, &sb2) == 0 && (stat(a, &sa) != 0 || sa.st_mtime < sb2.st_mtime);
    if (!strcmp(op, "-ef")) return stat(a, &sa) == 0 && stat(b, &sb2) == 0 && sa.st_dev == sb2.st_dev && sa.st_ino == sb2.st_ino;
    return -1;
}
/* avaliação recursiva com ! -a -o e ( ) */
static char **tv; static int tc, ti;
static int t_or(void);
static int t_prim(void) {
    if (ti >= tc) return 0;
    if (!strcmp(tv[ti], "!")) { ti++; return !t_prim(); }
    if (!strcmp(tv[ti], "(") ) { ti++; int r = t_or(); if (ti < tc && !strcmp(tv[ti], ")")) ti++; return r; }
    if (ti + 2 < tc + 0 && ti + 2 <= tc - 1) {
        int r = test_binary(tv[ti], tv[ti + 1], tv[ti + 2]);
        if (r >= 0) { ti += 3; return r; }
    }
    if (ti + 1 < tc && is_unary_op(tv[ti])) { int r = test_unary(tv[ti], tv[ti + 1]); ti += 2; return r > 0; }
    return *tv[ti++] != 0;
}
static int t_and(void) { int r = t_prim(); while (ti < tc && !strcmp(tv[ti], "-a")) { ti++; int s = t_prim(); r = r && s; } return r; }
static int t_or(void) { int r = t_and(); while (ti < tc && !strcmp(tv[ti], "-o")) { ti++; int s = t_and(); r = r || s; } return r; }
static int b_test(int argc, char **argv) {
    int n = argc - 1;
    char **a = argv + 1;
    if (!strcmp(argv[0], "[")) {
        if (!n || strcmp(a[n - 1], "]")) { errmsg("[: falta o ']'"); return 2; }
        n--;
    }
    switch (n) {   /* os casos de POSIX por número de argumentos */
    case 0: return 1;
    case 1: return *a[0] ? 0 : 1;
    case 2:
        if (!strcmp(a[0], "!")) return *a[1] ? 1 : 0;
        if (is_unary_op(a[0])) return test_unary(a[0], a[1]) > 0 ? 0 : 1;
        break;
    case 3: {
        int r = test_binary(a[0], a[1], a[2]);
        if (r >= 0) return !r;
        if (!strcmp(a[0], "!")) { char *b2[3] = {"test", a[1], a[2]}; return !b_test(3, b2); }
        break;
    }
    }
    tv = a; tc = n; ti = 0;
    return t_or() ? 0 : 1;
}

static void print_escaped(const char *s, sbuf *o, int *stop) {
    for (; *s; s++) {
        if (*s != '\\' || !s[1]) { sb_putc(o, *s); continue; }
        s++;
        switch (*s) {
        case 'n': sb_putc(o, '\n'); break;
        case 't': sb_putc(o, '\t'); break;
        case 'r': sb_putc(o, '\r'); break;
        case 'a': sb_putc(o, '\a'); break;
        case 'b': sb_putc(o, '\b'); break;
        case 'f': sb_putc(o, '\f'); break;
        case 'v': sb_putc(o, '\v'); break;
        case 'e': sb_putc(o, 27); break;
        case '\\': sb_putc(o, '\\'); break;
        case 'c': if (stop) *stop = 1; return;
        case '0': { int v = 0, k = 0; while (k < 3 && s[1] >= '0' && s[1] <= '7') { v = v * 8 + (*++s - '0'); k++; } sb_putc(o, (char)v); break; }
        default: sb_putc(o, '\\'); sb_putc(o, *s);
        }
    }
}
static int b_printf(int argc, char **argv) {
    if (argc < 2) { errmsg("printf: uso: printf formato [arg...]"); return 2; }
    const char *fmt = argv[1];
    int ai = 2;
    sbuf o = {0};
    do {
        for (const char *f = fmt; *f; f++) {
            if (*f == '\\') {
                char tmp[8] = {0}; int k = 0;
                tmp[k++] = *f; if (f[1]) tmp[k++] = *++f;
                if (tmp[1] == '0') while (k < 5 && f[1] >= '0' && f[1] <= '7') tmp[k++] = *++f;
                print_escaped(tmp, &o, NULL);
                continue;
            }
            if (*f != '%') { sb_putc(&o, *f); continue; }
            if (f[1] == '%') { sb_putc(&o, '%'); f++; continue; }
            char spec[32]; int k = 0;
            spec[k++] = '%';
            f++;
            while (*f && strchr("-+ #0123456789.", *f) && k < 28) spec[k++] = *f++;
            char conv = *f;
            if (!conv) break;
            const char *arg = ai < argc ? argv[ai++] : NULL;
            char buf[4096];
            if (conv == 's' || conv == 'b') {
                char *t = NULL;
                if (conv == 'b') { sbuf e = {0}; print_escaped(arg ? arg : "", &e, NULL); t = sb_take(&e); }
                spec[k++] = 's'; spec[k] = 0;
                snprintf(buf, sizeof buf, spec, t ? t : (arg ? arg : ""));
                free(t);
            } else if (strchr("diouxXc", conv)) {
                long long v = 0;
                if (arg) { if (arg[0] == '\'' || arg[0] == '"') v = (unsigned char)arg[1]; else v = strtoll(arg, NULL, 0); }
                if (conv == 'c') { spec[k++] = 'c'; spec[k] = 0; snprintf(buf, sizeof buf, spec, arg && *arg ? arg[0] : 0); }
                else { spec[k++] = 'l'; spec[k++] = 'l'; spec[k++] = conv; spec[k] = 0; snprintf(buf, sizeof buf, spec, v); }
            } else if (strchr("feEgG", conv)) {
                spec[k++] = conv; spec[k] = 0;
                snprintf(buf, sizeof buf, spec, arg ? strtod(arg, NULL) : 0.0);
            } else { buf[0] = '%'; buf[1] = conv; buf[2] = 0; }
            sb_puts(&o, buf);
        }
    } while (ai < argc && ai > 2);
    if (o.n) fwrite(o.s, 1, o.n, stdout);
    free(o.s);
    fflush(stdout);
    return 0;
}

static int b_cd(int argc, char **argv) {
    int i = 1, phys = 0;
    for (; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
        if (!strcmp(argv[i], "--")) { i++; break; }
        if (!strcmp(argv[i], "-P")) phys = 1;
        else if (!strcmp(argv[i], "-L")) phys = 0;
        else break;
    }
    (void)phys;
    const char *d = i < argc ? argv[i] : getvar("HOME");
    int print = 0;
    if (d && !strcmp(d, "-")) { d = getvar("OLDPWD"); print = 1; }
    if (!d || !*d) { errmsg("cd: sem pasta"); return 1; }
    char old[PATH_MAX];
    if (!getcwd(old, sizeof old)) old[0] = 0;
    if (chdir(d) < 0) { errmsg("cd: %s: %s", d, strerror(errno)); return 1; }
    char now[PATH_MAX];
    if (getcwd(now, sizeof now)) { setvar("PWD", now, 0); if (print) printf("%s\n", now); }
    if (old[0]) setvar("OLDPWD", old, 0);
    return 0;
}

static int b_readlink(int argc, char **argv) {
    int i = 1, canon = 0, nonl = 0, st = 0;
    for (; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
        if (!strcmp(argv[i], "--")) { i++; break; }
        for (const char *o = argv[i] + 1; *o; o++) { if (*o == 'f' || *o == 'e' || *o == 'm') canon = 1; else if (*o == 'n') nonl = 1; }
    }
    for (; i < argc; i++) {
        char b[PATH_MAX];
        if (canon) {
            if (!realpath(argv[i], b)) { st = 1; continue; }
        } else {
            ssize_t n = readlink(argv[i], b, sizeof b - 1);
            if (n < 0) { st = 1; continue; }
            b[n] = 0;
        }
        fputs(b, stdout);
        if (!nonl) fputc('\n', stdout);
    }
    fflush(stdout);
    return st;
}
static void dirname_of(const char *p, char *out, size_t cap) {
    size_t n = strlen(p);
    while (n > 1 && p[n - 1] == '/') n--;
    while (n && p[n - 1] != '/') n--;
    if (!n) { snprintf(out, cap, "."); return; }
    while (n > 1 && p[n - 1] == '/') n--;
    snprintf(out, cap, "%.*s", (int)n, p);
}
static int b_dirname(int argc, char **argv) {
    int i = 1;
    if (i < argc && !strcmp(argv[i], "--")) i++;
    if (i >= argc) { errmsg("dirname: falta o caminho"); return 1; }
    for (; i < argc; i++) { char b[PATH_MAX]; dirname_of(argv[i], b, sizeof b); printf("%s\n", b); }
    fflush(stdout);
    return 0;
}
static int b_basename(int argc, char **argv) {
    int i = 1;
    if (i < argc && !strcmp(argv[i], "--")) i++;
    if (i >= argc) { errmsg("basename: falta o caminho"); return 1; }
    const char *p = argv[i];
    size_t n = strlen(p);
    while (n > 1 && p[n - 1] == '/') n--;
    size_t s = n;
    while (s && p[s - 1] != '/') s--;
    char b[PATH_MAX];
    snprintf(b, sizeof b, "%.*s", (int)(n - s), p + s);
    if (!b[0] && n) snprintf(b, sizeof b, "/");
    if (i + 1 < argc) { size_t L = strlen(b), k = strlen(argv[i + 1]); if (k < L && !strcmp(b + L - k, argv[i + 1])) b[L - k] = 0; }
    printf("%s\n", b);
    fflush(stdout);
    return 0;
}

static int b_read(int argc, char **argv) {
    int i = 1, raw = 0;
    for (; i < argc && argv[i][0] == '-'; i++) { if (!strcmp(argv[i], "-r")) raw = 1; else if (!strcmp(argv[i], "--")) { i++; break; } }
    sbuf line = {0};
    char c;
    int got = 0, eof = 1;
    while (read(0, &c, 1) == 1) {
        got = 1;
        if (c == '\n') { eof = 0; break; }
        if (c == '\\' && !raw) { if (read(0, &c, 1) == 1 && c != '\n') sb_putc(&line, c); continue; }
        sb_putc(&line, c);
    }
    char *s = sb_take(&line);
    if (i >= argc) { setvar("REPLY", s, 0); free(s); return got ? 0 : 1; }
    char *p = s;
    for (; i < argc; i++) {
        while (*p && ifs_char(*p)) p++;
        if (i == argc - 1) {
            size_t n = strlen(p);
            while (n && ifs_char(p[n - 1])) n--;
            p[n] = 0;
            setvar(argv[i], p, 0);
            p += n;
        } else {
            char *q = p;
            while (*q && !ifs_char(*q)) q++;
            char save = *q; *q = 0;
            setvar(argv[i], p, 0);
            *q = save; p = q;
        }
    }
    free(s);
    return (got && !eof) || got ? 0 : 1;
}

static const char *const builtins[] = {":", "true", "false", "echo", "printf", "cd", "pwd", "exit", "export", "unset",
    "set", "shift", "exec", "test", "[", "command", "type", "eval", ".", "source", "return", "local", "read", "trap",
    "umask", "wait", "break", "continue", "readlink", "dirname", "basename", "sleep", "kill", "readonly", NULL};
static int is_builtin(const char *n) { for (int i = 0; builtins[i]; i++) if (!strcmp(n, builtins[i])) return 1; return 0; }

static int set_opt(char c, int on) {
    switch (c) {
    case 'e': opt_e = on; return 1;
    case 'u': opt_u = on; return 1;
    case 'x': opt_x = on; return 1;
    case 'f': opt_f = on; return 1;
    case 'a': case 'b': case 'C': case 'h': case 'm': case 'n': case 'v': return 1;
    }
    return 0;
}

static int call_function(func *f, int argc, char **argv) {
    char **sv = posv; int sc = posc;
    posv = argv + 1; posc = argc - 1;
    in_func++;
    int st = run(f->body);
    in_func--;
    if (returning) { returning = 0; st = last_status; }
    posv = sv; posc = sc;
    return st;
}

static int run_builtin(int argc, char **argv, vec *assigns) {
    const char *n = argv[0];
    (void)assigns;
    if (!strcmp(n, ":") || !strcmp(n, "true")) return 0;
    if (!strcmp(n, "false")) return 1;
    if (!strcmp(n, "echo")) {
        int i = 1, nl = 1;
        while (i < argc && !strcmp(argv[i], "-n")) { nl = 0; i++; }
        for (int k = i; k < argc; k++) { if (k > i) fputc(' ', stdout); fputs(argv[k], stdout); }
        if (nl) fputc('\n', stdout);
        fflush(stdout);
        return 0;
    }
    if (!strcmp(n, "printf")) return b_printf(argc, argv);
    if (!strcmp(n, "cd")) return b_cd(argc, argv);
    if (!strcmp(n, "pwd")) { char b[PATH_MAX]; if (!getcwd(b, sizeof b)) { errmsg("pwd: %s", strerror(errno)); return 1; } printf("%s\n", b); fflush(stdout); return 0; }
    if (!strcmp(n, "exit")) sh_exit(argc > 1 ? atoi(argv[1]) : last_status);
    if (!strcmp(n, "export") || !strcmp(n, "readonly") || !strcmp(n, "local")) {
        int exp = !strcmp(n, "export");
        for (int i = 1; i < argc; i++) {
            if (argv[i][0] == '-') continue;
            char *eq = strchr(argv[i], '=');
            if (eq) { *eq = 0; setvar(argv[i], eq + 1, exp); *eq = '='; }
            else if (exp) setvar(argv[i], NULL, 1);
            else if (!getvar(argv[i])) setvar(argv[i], "", 0);
        }
        if (argc == 1 && exp) for (var *v = vars; v; v = v->next) if (v->exp && v->val) printf("export %s='%s'\n", v->name, v->val);
        fflush(stdout);
        return 0;
    }
    if (!strcmp(n, "unset")) {
        int fn = 0;
        for (int i = 1; i < argc; i++) {
            if (!strcmp(argv[i], "-f")) { fn = 1; continue; }
            if (!strcmp(argv[i], "-v")) { fn = 0; continue; }
            if (fn) { for (func **pp = &funcs; *pp; pp = &(*pp)->next) if (!strcmp((*pp)->name, argv[i])) { *pp = (*pp)->next; break; } }
            else unsetvar(argv[i]);
        }
        return 0;
    }
    if (!strcmp(n, "set")) {
        int i = 1;
        for (; i < argc; i++) {
            const char *a = argv[i];
            if (!strcmp(a, "--")) { i++; goto setpos; }
            if ((a[0] == '-' || a[0] == '+') && a[1] == 'o') {
                int on = a[0] == '-';
                if (i + 1 < argc) {
                    const char *o = argv[++i];
                    if (!strcmp(o, "errexit")) opt_e = on; else if (!strcmp(o, "nounset")) opt_u = on;
                    else if (!strcmp(o, "xtrace")) opt_x = on; else if (!strcmp(o, "noglob")) opt_f = on;
                    else if (!strcmp(o, "pipefail")) opt_pipefail = on;
                }
                continue;
            }
            if ((a[0] == '-' || a[0] == '+') && a[1]) { for (const char *o = a + 1; *o; o++) set_opt(*o, a[0] == '-'); continue; }
            break;
        }
        if (i < argc) {
        setpos:
            posc = argc - i;
            posv = xmalloc(sizeof(char *) * (posc + 1));
            for (int k = 0; k < posc; k++) posv[k] = xstrdup(argv[i + k]);
            posv[posc] = NULL;
        } else if (argc == 1) {
            for (var *v = vars; v; v = v->next) if (v->val) printf("%s='%s'\n", v->name, v->val);
            fflush(stdout);
        }
        return 0;
    }
    if (!strcmp(n, "shift")) {
        int k = argc > 1 ? atoi(argv[1]) : 1;
        if (k > posc) { errmsg("shift: contagem grande demais"); return 1; }
        posv += k; posc -= k;
        return 0;
    }
    if (!strcmp(n, "test") || !strcmp(n, "[")) return b_test(argc, argv);
    if (!strcmp(n, "command") || !strcmp(n, "type")) {
        int i = 1, v = !strcmp(n, "type") ? 2 : 0;
        for (; i < argc && argv[i][0] == '-'; i++) { if (!strcmp(argv[i], "-v")) v = 1; else if (!strcmp(argv[i], "-V")) v = 2; else if (!strcmp(argv[i], "--")) { i++; break; } }
        if (i >= argc) return 0;
        if (v) {
            int st = 0;
            for (; i < argc; i++) {
                char p[PATH_MAX];
                if (func_find(argv[i])) printf(v == 2 ? "%s é uma função\n" : "%s\n", argv[i]);
                else if (is_builtin(argv[i])) printf(v == 2 ? "%s é um embutido do shell\n" : "%s\n", argv[i]);
                else if (find_in_path(argv[i], p, sizeof p)) printf(v == 2 ? "%s é %s\n" : "%s\n", v == 2 ? argv[i] : p, p);
                else { if (v == 2) errmsg("%s: não encontrado", argv[i]); st = 1; }
            }
            fflush(stdout);
            return st;
        }
        /* command cmd args: sem funções */
        if (is_builtin(argv[i])) return run_builtin(argc - i, argv + i, assigns);
        fflush(stdout);
        pid_t k = fork();
        if (k == 0) do_exec(argv + i, assigns);
        return wait_status(k);
    }
    if (!strcmp(n, "eval")) {
        sbuf b = {0};
        for (int i = 1; i < argc; i++) { if (i > 1) sb_putc(&b, ' '); sb_puts(&b, argv[i]); }
        char *t = sb_take(&b);
        int st = run_string(t);
        free(t);
        return st;
    }
    if (!strcmp(n, ".") || !strcmp(n, "source")) {
        if (argc < 2) { errmsg("%s: falta o arquivo", n); return 2; }
        char p[PATH_MAX];
        if (!find_in_path(argv[1], p, sizeof p)) snprintf(p, sizeof p, "%s", argv[1]);
        FILE *f = fopen(p, "r");
        if (!f) { errmsg("%s: %s", argv[1], strerror(errno)); return 1; }
        sbuf b = {0}; int c;
        while ((c = fgetc(f)) != EOF) sb_putc(&b, (char)c);
        fclose(f);
        char *t = sb_take(&b);
        int st = run_string(t);
        free(t);
        return st;
    }
    if (!strcmp(n, "return")) { last_status = argc > 1 ? atoi(argv[1]) : last_status; returning = 1; return last_status; }
    if (!strcmp(n, "read")) return b_read(argc, argv);
    if (!strcmp(n, "trap")) return 0;
    if (!strcmp(n, "umask")) {
        if (argc > 1) umask((mode_t)strtol(argv[1], NULL, 8));
        else { mode_t m = umask(0); umask(m); printf("%04o\n", (unsigned)m); fflush(stdout); }
        return 0;
    }
    if (!strcmp(n, "wait")) {
        int st = 0;
        if (argc > 1) for (int i = 1; i < argc; i++) st = wait_status((pid_t)atoi(argv[i]));
        else { int s; while (wait(&s) > 0) {} }
        return st;
    }
    if (!strcmp(n, "break") || !strcmp(n, "continue")) {
        int k = argc > 1 ? atoi(argv[1]) : 1;
        if (k < 1) k = 1;
        if (k > loop_depth) k = loop_depth;
        if (!loop_depth) return 0;
        if (n[0] == 'b') brk_levels = k; else cont_levels = k;
        return 0;
    }
    if (!strcmp(n, "readlink")) return b_readlink(argc, argv);
    if (!strcmp(n, "dirname")) return b_dirname(argc, argv);
    if (!strcmp(n, "basename")) return b_basename(argc, argv);
    if (!strcmp(n, "sleep")) {
        double s = argc > 1 ? strtod(argv[1], NULL) : 0;
        struct timespec ts = {(time_t)s, (long)((s - (time_t)s) * 1e9)};
        nanosleep(&ts, NULL);
        return 0;
    }
    if (!strcmp(n, "kill")) {
        int sig = SIGTERM, i = 1, st = 0;
        if (i < argc && argv[i][0] == '-') {
            const char *s = argv[i] + 1;
            if (!strcmp(s, "s") && i + 1 < argc) s = argv[++i];
            if (isdigit((unsigned char)*s)) sig = atoi(s);
            else if (!strcmp(s, "KILL")) sig = SIGKILL; else if (!strcmp(s, "TERM")) sig = SIGTERM; else if (!strcmp(s, "INT")) sig = SIGINT;
            else if (!strcmp(s, "HUP")) sig = SIGHUP; else if (!strcmp(s, "QUIT")) sig = SIGQUIT; else if (!strcmp(s, "USR1")) sig = SIGUSR1; else if (!strcmp(s, "USR2")) sig = SIGUSR2;
            i++;
        }
        for (; i < argc; i++) if (kill((pid_t)atoi(argv[i]), sig) < 0) { errmsg("kill: %s: %s", argv[i], strerror(errno)); st = 1; }
        return st;
    }
    return 127;
}

/* ------------------------------------------------------------------ execução */
static void xtrace(char **argv, vec *assigns) {
    sbuf b = {0};
    const char *ps4 = getvar("PS4");
    sb_puts(&b, ps4 ? ps4 : "+ ");
    for (int i = 0; assigns && i < assigns->n; i++) { sb_puts(&b, assigns->v[i]); sb_putc(&b, ' '); }
    for (int i = 0; argv[i]; i++) { if (i) sb_putc(&b, ' '); sb_puts(&b, argv[i]); }
    sb_putc(&b, '\n');
    write(2, b.s, b.n);
    free(b.s);
}

static int run_simple(node *x) {
    vec argv = {0}, asg = {0};
    int subst_status = -1;
    for (int i = 0; i < x->assigns.n; i++) {
        char *w = x->assigns.v[i];
        char *eq = strchr(w, '=');
        subst_ran = 0;
        char *v = expand_str(eq + 1, 0);
        if (subst_ran) subst_status = subst_st;
        size_t nl = (size_t)(eq - w);
        char *s = xmalloc(nl + strlen(v) + 2);
        memcpy(s, w, nl); s[nl] = '='; strcpy(s + nl + 1, v);
        free(v);
        vec_push(&asg, s);
    }
    for (int i = 0; i < x->words.n; i++) {
        subst_ran = 0;
        expand_word(x->words.v[i], &argv);
        if (subst_ran) subst_status = subst_st;
    }
    if (opt_x && (argv.n || asg.n)) xtrace(argv.v ? argv.v : (char *[]){NULL}, &asg);

    if (!argv.n) {
        for (int i = 0; i < asg.n; i++) { char *eq = strchr(asg.v[i], '='); *eq = 0; setvar(asg.v[i], eq + 1, 0); *eq = '='; }
        int st = subst_status >= 0 ? subst_status : 0;
        if (x->r) { fdsaves sv = {0}; if (apply_redirs(x->r, &sv)) st = 1; restore_fds(&sv); }
        return st;
    }
    const char *cmd = argv.v[0];
    if (!strcmp(cmd, "exec")) {
        fdsaves dummy = {0};
        if (apply_redirs(x->r, &dummy)) return 1;
        if (argv.n == 1) return 0;   /* redirecionamentos permanentes */
        fflush(stdout);
        do_exec(argv.v + 1, &asg);
    }
    func *f = func_find(cmd);
    if (f || is_builtin(cmd)) {
        fdsaves sv = {0};
        int st;
        if (apply_redirs(x->r, &sv)) { restore_fds(&sv); return 1; }
        if (f) {
            /* atribuições na frente de uma função valem durante ela */
            for (int i = 0; i < asg.n; i++) { char *eq = strchr(asg.v[i], '='); *eq = 0; setvar(asg.v[i], eq + 1, 0); *eq = '='; }
            st = call_function(f, argv.n, argv.v);
        } else {
            for (int i = 0; i < asg.n; i++) { char *eq = strchr(asg.v[i], '='); *eq = 0; setvar(asg.v[i], eq + 1, 0); *eq = '='; }
            st = run_builtin(argv.n, argv.v, &asg);
        }
        fflush(stdout);
        restore_fds(&sv);
        return st;
    }
    fflush(stdout);
    pid_t k = fork();
    if (k < 0) { errmsg("fork: %s", strerror(errno)); return 2; }
    if (k == 0) {
        if (apply_redirs(x->r, NULL)) _exit(1);
        do_exec(argv.v, &asg);
    }
    return wait_status(k);
}

static int with_redirs(node *x, int (*fn)(node *)) {
    if (!x->r) return fn(x);
    fdsaves sv = {0};
    if (apply_redirs(x->r, &sv)) { restore_fds(&sv); return 1; }
    int st = fn(x);
    fflush(stdout);
    restore_fds(&sv);
    return st;
}

static int run_cond(node *x) { cond_depth++; int st = run(x); cond_depth--; return st; }

static int run_body(node *x);
static int run_loop(node *x) {
    int st = 0;
    loop_depth++;
    if (x->t == N_FOR) {
        vec items = {0};
        if (x->has_in) for (int i = 0; i < x->words.n; i++) expand_word(x->words.v[i], &items);
        else for (int i = 0; i < posc; i++) vec_push(&items, xstrdup(posv[i]));
        for (int i = 0; i < items.n; i++) {
            setvar(x->name, items.v[i], 0);
            st = run(x->b);
            if (brk_levels) { brk_levels--; break; }
            if (cont_levels) { if (--cont_levels) break; continue; }
            if (returning) break;
        }
    } else {
        for (;;) {
            int c = run_cond(x->a);
            if (brk_levels) { brk_levels--; break; }
            if ((x->t == N_WHILE) ? c != 0 : c == 0) break;
            st = run(x->b);
            if (brk_levels) { brk_levels--; break; }
            if (cont_levels) { if (--cont_levels) break; continue; }
            if (returning) break;
        }
    }
    loop_depth--;
    return st;
}
static int run_body(node *x) {
    switch (x->t) {
    case N_IF: {
        int c = run_cond(x->a);
        if (c == 0) return run(x->b);
        if (x->c) return run(x->c);
        return 0;
    }
    case N_WHILE: case N_UNTIL: case N_FOR: return run_loop(x);
    case N_CASE: {
        char *w = expand_str(x->name, 0);
        int st = 0;
        for (int i = 0; i < x->ncase; i++) {
            for (int k = 0; k < x->pats[i].n; k++) {
                char *p = expand_str(x->pats[i].v[k], 0);
                int m = !fnmatch(p, w, 0);
                free(p);
                if (m) { free(w); return x->bodies[i] ? run(x->bodies[i]) : 0; }
            }
        }
        free(w);
        return st;
    }
    case N_GROUP: return run(x->a);
    case N_SUB: {
        fflush(stdout);
        pid_t k = fork();
        if (k == 0) { int st = run(x->a); sh_exit(st); }
        return wait_status(k);
    }
    }
    return 0;
}

static int run_pipe(node *x) {
    int n = x->n;
    pid_t *pids = xmalloc(sizeof(pid_t) * n);
    int in = -1;
    fflush(stdout);
    for (int i = 0; i < n; i++) {
        int pp[2] = {-1, -1};
        if (i < n - 1 && pipe(pp) < 0) { errmsg("pipe: %s", strerror(errno)); return 2; }
        pid_t k = fork();
        if (k == 0) {
            if (in >= 0) { dup2(in, 0); close(in); }
            if (pp[1] >= 0) { dup2(pp[1], 1); close(pp[1]); close(pp[0]); }
            int st = run(x->list[i]);
            sh_exit(st);
        }
        pids[i] = k;
        if (in >= 0) close(in);
        if (pp[1] >= 0) close(pp[1]);
        in = pp[0];
    }
    int st = 0, any = 0;
    for (int i = 0; i < n; i++) {
        int s = wait_status(pids[i]);
        if (i == n - 1) st = s;
        if (s) any = s;
    }
    free(pids);
    if (opt_pipefail && !st && any) st = any;
    return st;
}

static int run(node *x) {
    if (!x) return 0;
    int st = 0;
    switch (x->t) {
    case N_SEQ:
        for (int i = 0; i < x->n; i++) {
            st = run(x->list[i]);
            if (brk_levels || cont_levels || returning) break;
        }
        return x->n ? st : last_status;   /* lista vazia não muda o $? */
    case N_AND: {
        int a = run_cond(x->a);
        if (a != 0) { last_status = a; return a; }
        return run(x->b);
    }
    case N_OR: {
        int a = run_cond(x->a);
        if (a == 0) { last_status = 0; return 0; }
        return run(x->b);
    }
    case N_NOT:
        cond_depth++;
        st = run(x->a);
        cond_depth--;
        last_status = !st;
        return last_status;
    case N_BG: {
        fflush(stdout);
        pid_t k = fork();
        if (k == 0) { int s = run(x->a); sh_exit(s); }
        last_bg = k;
        last_status = 0;
        return 0;
    }
    case N_FUNC: {
        func *f = func_find(x->name);
        if (!f) { f = xmalloc(sizeof *f); f->name = xstrdup(x->name); f->next = funcs; funcs = f; }
        f->body = x->a;
        last_status = 0;
        return 0;
    }
    case N_CMD: st = run_simple(x); break;
    case N_PIPE: st = run_pipe(x); break;
    default: st = with_redirs(x, run_body); break;
    }
    last_status = st;
    if (opt_e && st && !cond_depth && (x->t == N_CMD || x->t == N_PIPE || x->t == N_SUB) && !returning) sh_exit(st);
    return st;
}

static int run_string(const char *text) {
    int ok;
    node *n = parse_string(text, &ok);
    if (!ok) { last_status = 2; return 2; }
    return run(n);
}

/* $(...): roda num filho e devolve a saída sem as quebras de linha do fim; $? fica com o status dele */
static char *cmd_subst(const char *text) {
    int pp[2];
    if (pipe(pp) < 0) { errmsg("pipe: %s", strerror(errno)); return xstrdup(""); }
    fflush(stdout);
    pid_t k = fork();
    if (k < 0) { close(pp[0]); close(pp[1]); errmsg("fork: %s", strerror(errno)); return xstrdup(""); }
    if (k == 0) {
        close(pp[0]);
        dup2(pp[1], 1);
        close(pp[1]);
        int st = run_string(text);
        sh_exit(st);
    }
    close(pp[1]);
    sbuf b = {0};
    char buf[4096];
    for (;;) {
        ssize_t n = read(pp[0], buf, sizeof buf);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        for (ssize_t i = 0; i < n; i++) sb_putc(&b, buf[i]);
    }
    close(pp[0]);
    subst_st = wait_status(k);
    subst_ran = 1;
    char *r = sb_take(&b);
    size_t L = strlen(r);
    while (L && r[L - 1] == '\n') r[--L] = 0;
    return r;
}

/* ------------------------------------------------------------------ main */
int main(int argc, char **argv) {
    progname = "sh";
    if (argv[0] && strchr(argv[0], '/') && realpath(argv[0], self_path)) {}
    else snprintf(self_path, sizeof self_path, "/bin/sh");
    for (char **e = environ; e && *e; e++) {
        char *eq = strchr(*e, '=');
        if (!eq) continue;
        char *n = xstrndup(*e, (size_t)(eq - *e));
        setvar(n, eq + 1, 1);
        free(n);
    }
    if (!getvar("IFS")) setvar("IFS", " \t\n", 0);
    if (!getvar("PATH")) setvar("PATH", "/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin:/Sistema/Programas", 1);
    { char b[PATH_MAX]; if (getcwd(b, sizeof b)) setvar("PWD", b, 1); }

    int i = 1;
    const char *cmdstr = NULL;
    int read_stdin = 0;
    for (; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--")) { i++; break; }
        if ((a[0] != '-' && a[0] != '+') || !a[1]) break;
        if (a[1] == 'o' && !a[2] && i + 1 < argc) {
            const char *o = argv[++i]; int on = a[0] == '-';
            if (!strcmp(o, "errexit")) opt_e = on; else if (!strcmp(o, "nounset")) opt_u = on;
            else if (!strcmp(o, "pipefail")) opt_pipefail = on; else if (!strcmp(o, "xtrace")) opt_x = on;
            continue;
        }
        for (const char *o = a + 1; *o; o++) {
            if (*o == 'c' && a[0] == '-') cmdstr = "";
            else if (*o == 's') read_stdin = 1;
            else if (*o == 'i' || *o == 'l') {}
            else set_opt(*o, a[0] == '-');
        }
    }
    char *text = NULL;
    if (cmdstr) {
        if (i >= argc) { errmsg("-c: falta o comando"); return 2; }
        text = xstrdup(argv[i++]);
        arg0 = i < argc ? argv[i++] : argv[0];
    } else if (i < argc && !read_stdin) {
        const char *script = argv[i++];
        FILE *f = fopen(script, "r");
        if (!f) { errmsg("%s: %s", script, strerror(errno)); return 127; }
        sbuf b = {0}; int c;
        while ((c = fgetc(f)) != EOF) sb_putc(&b, (char)c);
        fclose(f);
        text = sb_take(&b);
        arg0 = (char *)script;
        progname = script;
    } else {
        sbuf b = {0}; char buf[4096]; ssize_t n;
        while ((n = read(0, buf, sizeof buf)) > 0) for (ssize_t k = 0; k < n; k++) sb_putc(&b, buf[k]);
        text = sb_take(&b);
        arg0 = argv[0];
    }
    posc = argc - i;
    posv = xmalloc(sizeof(char *) * (posc + 1));
    for (int k = 0; k < posc; k++) posv[k] = argv[i + k];
    posv[posc] = NULL;
    signal(SIGPIPE, SIG_DFL);
    int st = run_string(text);
    sh_exit(st);
}
