/*
 * mOS libSystem — Ruby.framework (onda 13): analisador léxico e sintático do Ruby, escrito à mão (descida recursiva
 * com precedência de operadores). Gera a árvore de ruby_onda13_node.h com as variáveis locais já resolvidas em
 * (índice, profundidade). Cobre: literais (inteiros com _, 0x/0b/0o, float, r/i, ?c, strings '…' "…" com
 * interpolação e escapes, %q %Q %w %W %i %I %r %s %x, heredocs <<ID <<-ID <<~ID, símbolos e :"…", regexps com
 * opções), arrays, hashes (=>, rótulo:, "str":, **), intervalos, todos os operadores com a precedência do Ruby,
 * atribuição simples, composta (+=, ||=, &&=...) e múltipla (com * e aninhada), chamadas com e sem parênteses
 * (comandos), &. , blocos {} e do…end com parâmetros completos (|a, (b, c), *r, k: 1, **o, &b; x|), lambdas ->,
 * if/unless/while/until (também como modificadores), case/when, for, begin/rescue/else/ensure/retry, def (com
 * singleton e nomes de operador), class/module/class <<, yield, super, return/break/next/redo, defined?, alias,
 * undef, BEGIN/END, __FILE__/__LINE__/__ENCODING__/__END__, =begin…=end e o comentário frozen_string_literal.
 * Fora: casamento de padrões (case/in, 2.7), flip-flop, numeração _1 e a sintaxe posterior ao 2.6.
 */
#include "ruby_onda13_node.h"

ID rb_intern2(const char *p, long n);
VALUE rb_rational_new(VALUE n, VALUE d);
VALUE rb_complex_new(VALUE r, VALUE i);

/* ------------------------------------------------------------------ tokens */
enum {
    TK_EOF = 0, TK_NL, TK_SEMI, TK_INT, TK_FLOAT, TK_STR, TK_XSTR, TK_SYM, TK_DSYM, TK_REGEX, TK_WORDS, TK_IDENT, TK_FID, TK_CONST,
    TK_IVAR, TK_GVAR, TK_CVAR, TK_NTHREF, TK_BACKREF, TK_LABEL, TK_STRLABEL, TK_KW, TK_LPAREN, TK_LPAREN_ARG, TK_LPAREN_CALL,
    TK_RPAREN, TK_LBRACK, TK_LBRACK_IDX, TK_RBRACK, TK_LBRACE, TK_LBRACE_BLK, TK_RBRACE, TK_COMMA, TK_DOT, TK_ANDDOT, TK_COLON2,
    TK_COLON3, TK_COLON, TK_QMARK, TK_OP, TK_ASSIGN, TK_OPASGN, TK_ARROW, TK_LAMBDA, TK_STAR, TK_DSTAR, TK_AMPER, TK_UMINUS,
    TK_UMINUS_NUM, TK_UPLUS, TK_NOT, TK_TILDE, TK_DOT2, TK_DOT3, TK_ANDAND, TK_OROR, TK_CHAR, TK_PIPE
};
enum {
    K_IF = 1, K_UNLESS, K_WHILE, K_UNTIL, K_FOR, K_IN, K_DO, K_END, K_DEF, K_CLASS, K_MODULE, K_BEGIN, K_RESCUE,
    K_ENSURE, K_ELSE, K_ELSIF, K_THEN, K_CASE, K_WHEN, K_RETURN, K_BREAK, K_NEXT, K_REDO, K_RETRY, K_YIELD, K_SUPER,
    K_SELF, K_NIL, K_TRUE, K_FALSE, K_AND, K_OR, K_NOT, K_DEFINED, K_ALIAS, K_UNDEF, K_UBEGIN, K_UEND, K_FILE,
    K_LINE, K_ENCODING
};
static const struct { const char *s; int k; } kwtab[] = {
    {"if", K_IF}, {"unless", K_UNLESS}, {"while", K_WHILE}, {"until", K_UNTIL}, {"for", K_FOR}, {"in", K_IN},
    {"do", K_DO}, {"end", K_END}, {"def", K_DEF}, {"class", K_CLASS}, {"module", K_MODULE}, {"begin", K_BEGIN},
    {"rescue", K_RESCUE}, {"ensure", K_ENSURE}, {"else", K_ELSE}, {"elsif", K_ELSIF}, {"then", K_THEN},
    {"case", K_CASE}, {"when", K_WHEN}, {"return", K_RETURN}, {"break", K_BREAK}, {"next", K_NEXT}, {"redo", K_REDO},
    {"retry", K_RETRY}, {"yield", K_YIELD}, {"super", K_SUPER}, {"self", K_SELF}, {"nil", K_NIL}, {"true", K_TRUE},
    {"false", K_FALSE}, {"and", K_AND}, {"or", K_OR}, {"not", K_NOT}, {"defined?", K_DEFINED}, {"alias", K_ALIAS},
    {"undef", K_UNDEF}, {"BEGIN", K_UBEGIN}, {"END", K_UEND}, {"__FILE__", K_FILE}, {"__LINE__", K_LINE},
    {"__ENCODING__", K_ENCODING}, {0, 0}};
enum { S_BEG, S_END, S_ARG, S_MID, S_DOT, S_FNAME };

typedef struct pscope { struct pscope *up; ID *ids; int n, cap; int block; } pscope;
typedef struct parser {
    const char *src, *p, *e, *file;
    int line;
    const char *hd_resume;
    int hd_lines;
    /* token atual */
    int t, kw;
    VALUE tv;
    ID tid;
    rnode *tn;
    int tline, space;
    long ti;
    int state, last_t, last_lvar;
    pscope *sc;
    int in_args, no_do, paren, tern_paren, in_def, ctx_loop, in_rescue, in_class;
    int frozen;
    int no_asgn;
    rb13_jmpbuf *jb;
    VALUE err;
    struct parser *parent;
} parser;

static void perr(parser *p, const char *fmt, ...) __attribute__((noreturn));
static void perr(parser *p, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_sprintf("%s:%d: ", p->file, p->tline ? p->tline : p->line);
    rb_str_append(m, rb_vsprintf(fmt, ap));
    va_end(ap);
    parser *r = p;
    while (r->parent) r = r->parent;
    r->err = m;
    _longjmp(*r->jb, 1);
}
static rnode *nn(parser *p, int type) {
    rnode *n = calloc(1, sizeof *n);
    if (!n) perr(p, "out of memory");
    n->type = (unsigned short)type;
    n->line = p->tline ? p->tline : p->line;
    n->v = Qnil;
    n->file = p->file;
    return n;
}
static VALUE keep(VALUE v) { if (!SPECIAL_CONST_P(v)) rb_gc_register_mark_object(v); return v; }
static rnode *lit(parser *p, VALUE v) { rnode *n = nn(p, N_LIT); n->v = keep(v); return n; }
static rnode *append(rnode *list, rnode *x) {
    if (!list) return x;
    rnode *l = list;
    while (l->next) l = l->next;
    l->next = x;
    return list;
}

/* ------------------------------------------------------------------ escopos */
static void scope_push(parser *p, int block) {
    pscope *s = calloc(1, sizeof *s);
    s->up = p->sc;
    s->block = block;
    p->sc = s;
}
static void scope_pop(parser *p) { p->sc = p->sc->up; }
static int scope_add(parser *p, ID id) {
    pscope *s = p->sc;
    for (int i = 0; i < s->n; i++) if (s->ids[i] == id) return i;
    if (s->n >= s->cap) { s->cap = s->cap ? s->cap * 2 : 8; s->ids = realloc(s->ids, sizeof(ID) * (size_t)s->cap); }
    s->ids[s->n] = id;
    return s->n++;
}
static int lvar_find(parser *p, ID id, int *depth) {
    int d = 0;
    for (pscope *s = p->sc; s; s = s->up, d++) {
        for (int i = 0; i < s->n; i++) if (s->ids[i] == id) { if (depth) *depth = d; return i; }
        if (!s->block) break;
    }
    return -1;
}
static VALUE scope_names(pscope *s) {
    VALUE a = rb_ary_new_capa(s->n);
    for (int i = 0; i < s->n; i++) rb_ary_push(a, rb_id2sym(s->ids[i]));
    return keep(a);
}
static rnode *lvar_node(parser *p, ID id, int idx, int depth) {
    rnode *n = nn(p, N_LVAR);
    n->id = id;
    n->n = idx;
    n->m = depth;
    return n;
}
static rnode *lasgn_node(parser *p, ID id) {
    int d;
    int i = lvar_find(p, id, &d);
    if (i < 0) { i = scope_add(p, id); d = 0; }
    rnode *n = nn(p, N_LASGN);
    n->id = id;
    n->n = i;
    n->m = d;
    return n;
}

/* ------------------------------------------------------------------ lexer */
static int is_ident_start(int c) { return c == '_' || (unsigned)((c | 0x20) - 'a') < 26 || c >= 0x80; }
static int is_ident_char(int c) { return is_ident_start(c) || (c >= '0' && c <= '9'); }
static int pc(parser *p, int off) { return p->p + off < p->e ? (unsigned char)p->p[off] : -1; }
static void newline_seen(parser *p) {
    p->line++;
    if (p->hd_resume) {
        p->p = p->hd_resume;
        p->line += p->hd_lines;
        p->hd_resume = NULL;
        p->hd_lines = 0;
    }
}
/* acha o fim de um literal; devolve o ponteiro para o terminador */
static const char *skip_interp(parser *p, const char *s, const char *e) {
    /* s logo depois de "#{" */
    int depth = 0;
    while (s < e) {
        char c = *s;
        if (c == '\\') { s += 2; continue; }
        if (c == '{') depth++;
        else if (c == '}') { if (depth == 0) return s; depth--; }
        else if (c == '"' || c == '\'' || c == '`') {
            char q = c;
            s++;
            while (s < e && *s != q) {
                if (*s == '\\') s++;
                else if (q != '\'' && *s == '#' && s + 1 < e && s[1] == '{') { s = skip_interp(p, s + 2, e); if (s >= e) break; }
                s++;
            }
        }
        s++;
    }
    perr(p, "unterminated string meets end of file");
}
static const char *find_end(parser *p, const char *s, const char *e, int open, int term, int interp) {
    int depth = 0;
    while (s < e) {
        char c = *s;
        if (c == '\\' && s + 1 < e) { s += 2; continue; }
        if (interp && c == '#' && s + 1 < e && s[1] == '{') { s = skip_interp(p, s + 2, e) + 1; continue; }
        if (open != term && c == open) depth++;
        else if (c == term) { if (depth == 0) return s; depth--; }
        s++;
    }
    perr(p, "unterminated %s meets end of file", term == '/' ? "regexp" : "string");
}
static int count_nl(const char *s, const char *e) { int n = 0; for (; s < e; s++) n += *s == '\n'; return n; }
static rnode *parse_sub(parser *p, const char *s, const char *e, int line);
static unsigned hexval(const char **pp, const char *e, int max) {
    unsigned v = 0;
    int n = 0;
    while (*pp < e && n < max) {
        char c = **pp;
        int d = c >= '0' && c <= '9' ? c - '0' : (c | 0x20) >= 'a' && (c | 0x20) <= 'f' ? (c | 0x20) - 'a' + 10 : -1;
        if (d < 0) break;
        v = v * 16 + (unsigned)d;
        (*pp)++;
        n++;
    }
    return v;
}
/* um escape de string com aspas duplas; acrescenta em buf */
static void read_escape(parser *p, const char **pp, const char *e, VALUE buf) {
    const char *s = *pp;
    char c = *s++;
    char ch;
    switch (c) {
    case 'n': ch = '\n'; break;
    case 't': ch = '\t'; break;
    case 's': ch = ' '; break;
    case 'r': ch = '\r'; break;
    case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': {
        unsigned v = (unsigned)(c - '0');
        for (int i = 0; i < 2 && s < e && *s >= '0' && *s <= '7'; i++) v = v * 8 + (unsigned)(*s++ - '0');
        ch = (char)v;
        break;
    }
    case 'e': ch = 27; break;
    case 'a': ch = 7; break;
    case 'b': ch = 8; break;
    case 'f': ch = 12; break;
    case 'v': ch = 11; break;
    case 'x': {
        const char *q = s;
        ch = (char)hexval(&s, e, 2);
        if (s == q) perr(p, "invalid hex escape");
        break;
    }
    case 'u': {
        if (s < e && *s == '{') {
            s++;
            for (;;) {
                while (s < e && (*s == ' ' || *s == '\t')) s++;
                if (s < e && *s == '}') { s++; break; }
                const char *q = s;
                unsigned v = hexval(&s, e, 8);
                if (s == q) perr(p, "invalid Unicode escape");
                char b[8];
                int n = rb13_utf8_encode(v, b);
                rb_str_cat(buf, b, n);
            }
            *pp = s;
            return;
        }
        const char *q = s;
        unsigned v = hexval(&s, e, 4);
        if (s - q != 4) perr(p, "invalid Unicode escape");
        char b[8];
        int n = rb13_utf8_encode(v, b);
        rb_str_cat(buf, b, n);
        *pp = s;
        return;
    }
    case 'c': ch = s < e ? (char)(*s++ & 0x1f) : 0; break;
    case 'C':
        if (s < e && *s == '-') s++;
        ch = s < e ? (char)(*s++ & 0x1f) : 0;
        break;
    case 'M':
        if (s < e && *s == '-') s++;
        if (s < e && *s == '\\') { VALUE t = rb_str_new(0, 0); s++; read_escape(p, &s, e, t); ch = (char)(RSTRING_PTR(t)[0] | 0x80); }
        else ch = s < e ? (char)(*s++ | 0x80) : 0;
        break;
    case '\n': *pp = s; return;   /* continuação de linha */
    default: ch = c; break;
    }
    rb_str_cat(buf, &ch, 1);
    *pp = s;
}
static VALUE finish_str(parser *p, VALUE s) {
    (void)p;
    if (rb13_str_asciionly(s)) rb13_enc_set_idx(s, ENCI_UTF8);
    else rb13_enc_set_idx(s, ENCI_UTF8);
    return s;
}
/* corpo de string em [s, e): interp/escapes conforme o tipo. mode 0 aspas simples, 1 duplas, 2 regexp */
static rnode *str_body(parser *p, const char *s, const char *e, int mode, int term, int line) {
    rnode *parts = NULL;
    VALUE buf = rb_str_new(0, 0);
    int dyn = 0;
    while (s < e) {
        char c = *s;
        if (c == '\\' && s + 1 < e) {
            if (mode == 0) {
                if (s[1] == '\\' || s[1] == term) { rb_str_cat(buf, s + 1, 1); s += 2; }
                else { rb_str_cat(buf, s, 1); s++; }
                continue;
            }
            if (mode == 2) {
                if (s[1] == term && term == '/') { rb_str_cat(buf, "/", 1); s += 2; continue; }
                if (s[1] == '\n') { s += 2; continue; }
                rb_str_cat(buf, s, 2);
                s += 2;
                continue;
            }
            s++;
            read_escape(p, &s, e, buf);
            continue;
        }
        if (mode && c == '#' && s + 1 < e && (s[1] == '{' || s[1] == '@' || s[1] == '$')) {
            rnode *code = NULL;
            if (s[1] == '{') {
                const char *b = s + 2, *x = skip_interp(p, b, e);
                code = parse_sub(p, b, x, line + count_nl(p->src, p->src));
                s = x + 1;
            } else {
                const char *b = s + 1, *x = b + 1;
                if (*b == '@' && x < e && *x == '@') x++;
                if (x >= e || !(is_ident_start((unsigned char)*x) || (*b == '$' && (*x == '!' || *x == '~')))) { rb_str_cat(buf, s, 1); s++; continue; }
                while (x < e && is_ident_char((unsigned char)*x)) x++;
                code = parse_sub(p, b, x, line);
                s = x;
            }
            if (RSTRING_LEN(buf)) { rnode *t = nn(p, N_STR); t->v = keep(finish_str(p, buf)); parts = append(parts, t); buf = rb_str_new(0, 0); }
            rnode *ev = nn(p, N_SEQ);
            ev->a = code;
            parts = append(parts, ev);
            dyn = 1;
            continue;
        }
        rb_str_cat(buf, s, 1);
        s++;
    }
    if (!dyn) {
        rnode *t = nn(p, N_STR);
        RBASIC(buf)->flags |= FL_FREEZE;
        t->v = keep(finish_str(p, buf));
        t->n = p->frozen;
        return t;
    }
    if (RSTRING_LEN(buf)) { rnode *t = nn(p, N_STR); t->v = keep(finish_str(p, buf)); parts = append(parts, t); }
    rnode *d = nn(p, N_DSTR);
    d->a = parts;
    return d;
}
static int close_of(int c) { return c == '(' ? ')' : c == '[' ? ']' : c == '{' ? '}' : c == '<' ? '>' : c; }
static rnode *words(parser *p, const char *s, const char *e, int interp, int sym) {
    rnode *list = NULL;
    while (s < e) {
        while (s < e && (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')) s++;
        if (s >= e) break;
        const char *b = s;
        while (s < e && !(*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r')) {
            if (*s == '\\' && s + 1 < e) s++;
            else if (interp && *s == '#' && s + 1 < e && s[1] == '{') { s = skip_interp(p, s + 2, e); }
            s++;
        }
        rnode *w;
        if (!interp) {
            /* só \<espaço> e \\ */
            VALUE buf = rb_str_new(0, 0);
            for (const char *q = b; q < s; q++) {
                if (*q == '\\' && q + 1 < s && (q[1] == ' ' || q[1] == '\\' || q[1] == '\n' || q[1] == '\t')) q++;
                rb_str_cat(buf, q, 1);
            }
            RBASIC(buf)->flags |= FL_FREEZE;
            w = nn(p, N_STR);
            w->v = keep(finish_str(p, buf));
            w->n = p->frozen;
        } else w = str_body(p, b, s, 1, 0, p->line);
        if (sym) {
            if (w->type == N_STR) { rnode *l = lit(p, rb_str_intern(w->v)); w = l; }
            else w->type = N_DSYM;
        }
        list = append(list, w);
    }
    rnode *a = nn(p, N_ARRAY);
    a->a = list;
    return a;
}
static int reg_opts(parser *p, int *once) {
    int o = 0;
    *once = 0;
    while (p->p < p->e && is_ident_char((unsigned char)*p->p)) {
        char c = *p->p++;
        if (c == 'i') o |= 1;
        else if (c == 'x') o |= 2;
        else if (c == 'm') o |= 4;
        else if (c == 'o') *once = 1;
        else if (c == 'n') o |= 32;
        else if (c == 'u' || c == 'e' || c == 's') o |= 16;
        else perr(p, "unknown regexp option - %c", c);
    }
    return o;
}
static VALUE reg_new_protect(VALUE arg) {
    VALUE *a = (VALUE *)arg;
    return rb_reg_new_str(a[0], (int)FIX2LONG(a[1]));
}
static rnode *regex_node(parser *p, rnode *body, int opts, int once) {
    if (body->type == N_STR) {
        VALUE a[2] = {body->v, INT2FIX(opts)};
        int st = 0;
        VALUE re = rb_protect(reg_new_protect, (VALUE)a, &st);
        if (st) {
            VALUE e = rb_errinfo();
            rb_set_errinfo(Qnil);
            perr(p, "%s", RSTRING_PTR(rb13_str_cstr(rb_obj_as_string(e))));
        }
        RBASIC(re)->flags |= FL_FREEZE;
        rnode *n = nn(p, N_REGEX);
        n->v = keep(re);
        return n;
    }
    rnode *n = nn(p, N_DREGEX);
    n->a = body->a;
    n->n = opts;
    n->m = once;
    return n;
}
static rnode *heredoc(parser *p) {
    /* p->p logo depois de "<<" */
    int squiggly = 0, dash = 0, mode = 1;
    if (*p->p == '~') { squiggly = 1; p->p++; }
    else if (*p->p == '-') { dash = 1; p->p++; }
    char q = *p->p;
    const char *id, *ide;
    if (q == '\'' || q == '"' || q == '`') {
        p->p++;
        id = p->p;
        while (p->p < p->e && *p->p != q && *p->p != '\n') p->p++;
        ide = p->p;
        if (p->p < p->e && *p->p == q) p->p++;
        mode = q == '\'' ? 0 : 1;
    } else {
        id = p->p;
        while (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++;
        ide = p->p;
    }
    long idlen = (long)(ide - id);
    const char *body = p->hd_resume;
    if (!body) {
        body = memchr(p->p, '\n', (size_t)(p->e - p->p));
        body = body ? body + 1 : p->e;
    }
    /* lê linhas até o terminador */
    const char *s = body, *bend = NULL, *after = NULL;
    int lines = 0;
    while (s < p->e) {
        const char *le = memchr(s, '\n', (size_t)(p->e - s));
        const char *lend = le ? le : p->e;
        const char *t = s;
        if (squiggly || dash) while (t < lend && (*t == ' ' || *t == '\t')) t++;
        const char *te = lend;
        if (te > t && te[-1] == '\r') te--;
        lines++;
        if (te - t == idlen && !memcmp(t, id, (size_t)idlen)) { bend = s; after = le ? le + 1 : p->e; break; }
        s = le ? le + 1 : p->e;
    }
    if (!bend) perr(p, "can't find string \"%.*s\" anywhere before EOF", (int)idlen, id);
    VALUE raw = rb_str_new(body, (long)(bend - body));
    if (squiggly) {
        /* tira a menor indentação das linhas não vazias */
        long minind = -1;
        const char *r = RSTRING_PTR(raw), *re = r + RSTRING_LEN(raw);
        for (const char *l = r; l < re;) {
            const char *x = l;
            long ind = 0;
            while (x < re && (*x == ' ' || *x == '\t')) { ind += *x == '\t' ? 8 - (ind % 8) : 1; x++; }
            if (x < re && *x != '\n' && (minind < 0 || ind < minind)) minind = ind;
            const char *nl = memchr(x, '\n', (size_t)(re - x));
            l = nl ? nl + 1 : re;
        }
        if (minind > 0) {
            VALUE out = rb_str_new(0, 0);
            for (const char *l = r; l < re;) {
                long ind = 0;
                const char *x = l;
                while (x < re && ind < minind && (*x == ' ' || *x == '\t')) { ind += *x == '\t' ? 8 - (ind % 8) : 1; x++; }
                const char *nl = memchr(x, '\n', (size_t)(re - x));
                const char *le2 = nl ? nl + 1 : re;
                rb_str_cat(out, x, (long)(le2 - x));
                l = le2;
            }
            raw = out;
        }
    }
    p->hd_resume = after;
    p->hd_lines += lines;
    rnode *n = str_body(p, RSTRING_PTR(raw), RSTRING_PTR(raw) + RSTRING_LEN(raw), mode, 0, p->line + 1);
    if (q == '`') { if (n->type == N_STR) n->type = N_XSTR; else n->type = N_DXSTR; }
    return n;
}
static int kw_lookup(const char *s, long n) {
    for (int i = 0; kwtab[i].s; i++) if ((long)strlen(kwtab[i].s) == n && !memcmp(kwtab[i].s, s, (size_t)n)) return kwtab[i].k;
    return 0;
}
static ID op_id(const char *s) { return rb_intern(s); }
static void set_tok(parser *p, int t) { p->t = t; }
static void lex_number(parser *p) {
    const char *s = p->p;
    char buf[512];
    int n = 0, base = 10, isf = 0;
    if (*s == '0' && s + 1 < p->e && (s[1] | 0x20) == 'x') { base = 16; s += 2; }
    else if (*s == '0' && s + 1 < p->e && (s[1] | 0x20) == 'b') { base = 2; s += 2; }
    else if (*s == '0' && s + 1 < p->e && (s[1] | 0x20) == 'o') { base = 8; s += 2; }
    else if (*s == '0' && s + 1 < p->e && (s[1] | 0x20) == 'd') { base = 10; s += 2; }
    else if (*s == '0' && s + 1 < p->e && s[1] >= '0' && s[1] <= '7') { base = 8; s += 1; }
    while (s < p->e && n < 500) {
        char c = *s;
        if (c == '_') { s++; continue; }
        int ok = base == 16 ? ((c >= '0' && c <= '9') || ((c | 0x20) >= 'a' && (c | 0x20) <= 'f')) : (c >= '0' && c < '0' + (base > 10 ? 10 : base));
        if (ok) { buf[n++] = c; s++; continue; }
        if (base == 10 && c == '.' && s + 1 < p->e && s[1] >= '0' && s[1] <= '9' && !isf) { isf = 1; buf[n++] = c; s++; continue; }
        if (base == 10 && (c | 0x20) == 'e' && s + 1 < p->e && ((s[1] >= '0' && s[1] <= '9') || ((s[1] == '-' || s[1] == '+') && s + 2 < p->e && s[2] >= '0' && s[2] <= '9'))) {
            isf = 2;
            buf[n++] = c; s++;
            if (*s == '-' || *s == '+') buf[n++] = *s++;
            continue;
        }
        break;
    }
    buf[n] = 0;
    p->p = s;
    VALUE v;
    int rat = 0, imag = 0;
    if (p->p < p->e && *p->p == 'r' && !(p->p + 1 < p->e && is_ident_char((unsigned char)p->p[1])) && isf != 2) { rat = 1; p->p++; }
    if (p->p < p->e && *p->p == 'i' && !(p->p + 1 < p->e && is_ident_char((unsigned char)p->p[1]))) { imag = 1; p->p++; }
    if (isf && !rat) v = DBL2NUM(strtod(buf, NULL));
    else if (isf && rat) {
        /* 1.25r = 125/100 */
        char ib[512];
        int k = 0;
        long den = 1;
        int after = 0;
        for (int i = 0; buf[i]; i++) { if (buf[i] == '.') { after = 1; continue; } ib[k++] = buf[i]; if (after) den *= 10; }
        ib[k] = 0;
        v = rb_rational_new(rb_cstr_to_inum(ib, 10, 0), LONG2NUM(den));
    } else {
        v = rb_cstr_to_inum(buf, base, 0);
        if (rat) v = rb_rational_new(v, INT2FIX(1));
    }
    if (imag) v = rb_complex_new(INT2FIX(0), v);
    p->tv = v;
    set_tok(p, isf && !rat && !imag ? TK_FLOAT : TK_INT);
}
static int lex0(parser *p);
static int next_nonspace_is_dot(parser *p) {
    const char *s = p->p;
    for (;;) {
        while (s < p->e && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) s++;
        if (s < p->e && *s == '#') { while (s < p->e && *s != '\n') s++; continue; }
        break;
    }
    if (s + 1 < p->e && s[0] == '.' && s[1] != '.') return 1;
    if (s + 1 < p->e && s[0] == '&' && s[1] == '.') return 1;
    return 0;
}
static void next(parser *p) {
    int prev_state = p->state;
    int t = lex0(p);
    p->last_t = t;
    (void)prev_state;
}
/* estado depois do token */
static void after(parser *p, int st) { p->state = st; }
static int lex0(parser *p) {
    int prev = p->state;
    int space = 0;
    p->tn = NULL;
    p->kw = 0;
    p->last_lvar = 0;
again:
    while (p->p < p->e) {
        char c = *p->p;
        if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v') { p->p++; space = 1; continue; }
        if (c == '\\' && p->p + 1 < p->e && p->p[1] == '\n') { p->p += 2; newline_seen(p); space = 1; continue; }
        if (c == '#') {
            const char *s = p->p;
            while (p->p < p->e && *p->p != '\n') p->p++;
            if (p->line <= 3 || p->frozen == 0) {
                const char *f = s;
                long n = (long)(p->p - s);
                for (long i = 0; i + 21 < n; i++)
                    if (!memcmp(f + i, "frozen_string_literal", 21)) {
                        const char *v = f + i + 21;
                        while (v < p->p && (*v == ':' || *v == ' ')) v++;
                        if (p->p - v >= 4 && !memcmp(v, "true", 4)) p->frozen = 1;
                        break;
                    }
            }
            continue;
        }
        if (c == '\n') {
            if (prev == S_BEG || prev == S_DOT || prev == S_FNAME || next_nonspace_is_dot(p)) {
                p->p++;
                newline_seen(p);
                space = 1;
                if (p->p < p->e && *p->p == '=' && p->e - p->p >= 6 && !memcmp(p->p, "=begin", 6)) goto comment;
                if (p->p + 7 <= p->e && !memcmp(p->p, "__END__", 7) && (p->p + 7 == p->e || p->p[7] == '\n' || p->p[7] == '\r')) { p->p = p->e; }
                continue;
            }
            p->tline = p->line;
            p->p++;
            newline_seen(p);
            if (p->p < p->e && *p->p == '=' && p->e - p->p >= 6 && !memcmp(p->p, "=begin", 6)) {
            comment:;
                const char *x = p->p;
                for (;;) {
                    const char *nl = memchr(x, '\n', (size_t)(p->e - x));
                    if (!nl) { p->p = p->e; break; }
                    x = nl + 1;
                    p->line++;
                    if (p->e - x >= 4 && !memcmp(x, "=end", 4)) {
                        const char *nl2 = memchr(x, '\n', (size_t)(p->e - x));
                        p->p = nl2 ? nl2 + 1 : p->e;
                        if (nl2) p->line++;
                        break;
                    }
                }
                if (p->t == TK_NL || prev == S_BEG) goto again;
            }
            if (p->p + 7 <= p->e && !memcmp(p->p, "__END__", 7) && (p->p + 7 == p->e || p->p[7] == '\n' || p->p[7] == '\r')) p->p = p->e;
            after(p, S_BEG);
            p->space = space;
            set_tok(p, TK_NL);
            return TK_NL;
        }
        break;
    }
    p->space = space;
    p->tline = p->line;
    if (p->p >= p->e) { set_tok(p, TK_EOF); return TK_EOF; }
    if (p->p == p->src && p->e - p->p >= 6 && !memcmp(p->p, "=begin", 6)) goto comment;
    const char *s = p->p;
    unsigned char c = (unsigned char)*s;
    int beg = prev == S_BEG || prev == S_MID || (prev == S_ARG && space && pc(p, 1) != ' ' && pc(p, 1) != '\t' && pc(p, 1) != '=');
    int beg_strict = prev == S_BEG || prev == S_MID;
    /* nomes de método depois de def e de . */
    if (prev == S_FNAME || prev == S_DOT) {
        static const char *ops[] = {"[]=", "[]", "<=>", "===", "==", "=~", "!=", "!~", "**", "+@", "-@", "<<", ">>", "<=",
                                    ">=", "+", "-", "*", "/", "%", "<", ">", "!", "~", "&", "|", "^", "`", 0};
        if (!is_ident_start(c) && c != '@' && c != '$' && !(c == '(' && prev == S_DOT)) {
            for (int i = 0; ops[i]; i++) {
                size_t l = strlen(ops[i]);
                if ((size_t)(p->e - s) >= l && !memcmp(s, ops[i], l)) {
                    if (prev == S_DOT && (!strcmp(ops[i], "[]=") || !strcmp(ops[i], "[]") || !strcmp(ops[i], "+@") || !strcmp(ops[i], "-@"))) continue;
                    p->p += l;
                    p->tid = rb_intern(ops[i]);
                    set_tok(p, TK_IDENT);
                    after(p, prev == S_FNAME ? S_ARG : S_ARG);
                    if (prev == S_FNAME) p->state = S_END;
                    return TK_IDENT;
                }
            }
        }
        if (is_ident_start(c)) {
            const char *b = s;
            while (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++;
            int t = (b[0] >= 'A' && b[0] <= 'Z') ? TK_CONST : TK_IDENT;
            if (p->p < p->e && (*p->p == '?' || *p->p == '!') && !(p->p + 1 < p->e && p->p[1] == '=')) { p->p++; t = TK_FID; }
            else if (prev == S_FNAME && p->p < p->e && *p->p == '=' && !(p->p + 1 < p->e && (p->p[1] == '=' || p->p[1] == '~' || p->p[1] == '>')) &&
                     !(p->p + 1 < p->e && p->p[1] == '(' && 0)) {
                /* def x= */
                const char *q = p->p + 1;
                if (q >= p->e || *q == '(' || *q == ' ' || *q == '\n' || is_ident_start((unsigned char)*q)) { p->p++; t = TK_IDENT; }
            }
            p->tid = rb_intern2(b, (long)(p->p - b));
            if (prev == S_FNAME && p->p < p->e && *p->p == '.') {
                /* def self.x / def obj.x */
                long n = (long)(p->p - b);
                if (n == 4 && !memcmp(b, "self", 4)) { set_tok(p, TK_KW); p->kw = K_SELF; p->state = S_FNAME; return TK_KW; }
                set_tok(p, t);
                p->state = S_FNAME;
                return t;
            }
            set_tok(p, t);
            after(p, prev == S_FNAME ? S_END : S_ARG);
            return t;
        }
        if (prev == S_FNAME && c == '.') { p->p++; set_tok(p, TK_DOT); after(p, S_FNAME); return TK_DOT; }
    }
    if (c >= '0' && c <= '9') { lex_number(p); after(p, S_END); return p->t; }
    if (is_ident_start(c)) {
        const char *b = s;
        while (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++;
        int t = (b[0] >= 'A' && b[0] <= 'Z') ? TK_CONST : TK_IDENT;
        if (p->p < p->e && (*p->p == '?' || *p->p == '!') && !(p->p + 1 < p->e && (p->p[1] == '=' && !(p->p + 2 < p->e && p->p[2] == '=')))) {
            /* defined? / foo? / foo! (mas não foo != x) */
            if (!(*p->p == '?' && p->p + 1 < p->e && p->p[1] == ':' && 0)) { p->p++; t = t == TK_CONST ? TK_FID : TK_FID; }
        }
        long n = (long)(p->p - b);
        /* rótulo: nome: (não ::) */
        if (prev != S_END && p->p < p->e && *p->p == ':' && !(p->p + 1 < p->e && p->p[1] == ':') &&
            !(p->tern_paren >= 0 && p->tern_paren == p->paren && prev != S_BEG)) {
            p->p++;
            p->tid = rb_intern2(b, n);
            set_tok(p, TK_LABEL);
            after(p, S_BEG);
            return TK_LABEL;
        }
        int k = t != TK_FID || (n == 8 && !memcmp(b, "defined?", 8)) ? kw_lookup(b, n) : 0;
        if (k) {
            p->kw = k;
            set_tok(p, TK_KW);
            switch (k) {
            case K_END: case K_SELF: case K_NIL: case K_TRUE: case K_FALSE: case K_FILE: case K_LINE: case K_ENCODING: case K_REDO: case K_RETRY:
                after(p, S_END); break;
            case K_RETURN: case K_BREAK: case K_NEXT: case K_RESCUE: after(p, S_MID); break;
            case K_DEF: after(p, S_FNAME); break;
            case K_ALIAS: case K_UNDEF: after(p, S_FNAME); break;
            case K_YIELD: case K_SUPER: case K_DEFINED: after(p, S_ARG); break;
            default: after(p, S_BEG);
            }
            return TK_KW;
        }
        p->tid = rb_intern2(b, n);
        set_tok(p, t);
        if (t == TK_IDENT && lvar_find(p, p->tid, NULL) >= 0) { p->last_lvar = 1; after(p, S_END); }
        else if (t == TK_CONST) after(p, S_ARG);
        else after(p, S_ARG);
        return t;
    }
    p->p++;
    switch (c) {
    case '"': case '`': {
        const char *e = find_end(p, p->p, p->e, c, c, 1);
        int l0 = p->line;
        rnode *n = str_body(p, p->p, e, 1, c, p->line);
        p->line += count_nl(p->p, e);
        p->p = e + 1;
        if (c == '`') { n->type = n->type == N_STR ? N_XSTR : N_DXSTR; p->tn = n; set_tok(p, TK_XSTR); after(p, S_END); return TK_XSTR; }
        p->tn = n;
        (void)l0;
        if (prev != S_END && p->p < p->e && *p->p == ':' && !(p->p + 1 < p->e && p->p[1] == ':') && p->tern_paren != p->paren) {
            p->p++;
            set_tok(p, TK_STRLABEL);
            after(p, S_BEG);
            return TK_STRLABEL;
        }
        set_tok(p, TK_STR);
        after(p, S_END);
        return TK_STR;
    }
    case '\'': {
        const char *e = find_end(p, p->p, p->e, '\'', '\'', 0);
        rnode *n = str_body(p, p->p, e, 0, '\'', p->line);
        p->line += count_nl(p->p, e);
        p->p = e + 1;
        p->tn = n;
        if (prev != S_END && p->p < p->e && *p->p == ':' && !(p->p + 1 < p->e && p->p[1] == ':') && p->tern_paren != p->paren) {
            p->p++;
            set_tok(p, TK_STRLABEL);
            after(p, S_BEG);
            return TK_STRLABEL;
        }
        set_tok(p, TK_STR);
        after(p, S_END);
        return TK_STR;
    }
    case '@': {
        const char *b = s;
        int cv = p->p < p->e && *p->p == '@';
        if (cv) p->p++;
        if (p->p >= p->e || !is_ident_start((unsigned char)*p->p)) perr(p, "`%c' without identifiers is not allowed as an instance variable name", '@');
        while (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++;
        p->tid = rb_intern2(b, (long)(p->p - b));
        set_tok(p, cv ? TK_CVAR : TK_IVAR);
        after(p, S_END);
        return p->t;
    }
    case '$': {
        const char *b = s;
        if (p->p < p->e && is_ident_start((unsigned char)*p->p)) {
            while (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++;
        } else if (p->p < p->e && *p->p >= '1' && *p->p <= '9') {
            long v = 0;
            while (p->p < p->e && *p->p >= '0' && *p->p <= '9') v = v * 10 + (*p->p++ - '0');
            p->ti = v;
            set_tok(p, TK_NTHREF);
            after(p, S_END);
            return TK_NTHREF;
        } else if (p->p < p->e && (*p->p == '&' || *p->p == '`' || *p->p == '\'' || *p->p == '+')) {
            p->ti = *p->p++;
            set_tok(p, TK_BACKREF);
            after(p, S_END);
            return TK_BACKREF;
        } else if (p->p < p->e && *p->p == '-') {
            p->p++;
            if (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++;
        } else if (p->p < p->e && strchr("~*$?!@/\\;,.=:<>\"0_", *p->p)) {
            p->p++;
        } else perr(p, "`$' without identifiers is not allowed as a global variable name");
        p->tid = rb_intern2(b, (long)(p->p - b));
        set_tok(p, TK_GVAR);
        after(p, S_END);
        return TK_GVAR;
    }
    case ':':
        if (p->p < p->e && *p->p == ':') {
            p->p++;
            if (beg_strict || (prev == S_ARG && space)) { set_tok(p, TK_COLON3); after(p, S_BEG); return TK_COLON3; }
            set_tok(p, TK_COLON2);
            after(p, S_DOT);
            return TK_COLON2;
        }
        if (prev != S_END && p->p < p->e && (*p->p == '"' || *p->p == '\'')) {
            char q = *p->p++;
            const char *e = find_end(p, p->p, p->e, q, q, q == '"');
            rnode *n = str_body(p, p->p, e, q == '"', q, p->line);
            p->p = e + 1;
            if (n->type == N_STR) { p->tv = rb_str_intern(n->v); set_tok(p, TK_SYM); }
            else { n->type = N_DSYM; p->tn = n; set_tok(p, TK_DSYM); }
            after(p, S_END);
            return p->t;
        }
        if (prev != S_END && p->p < p->e && (is_ident_start((unsigned char)*p->p) || *p->p == '@' || *p->p == '$' || strchr("+-*/%<>=!~&|^[`", *p->p))) {
            const char *b = p->p;
            if (*b == '@') { p->p++; if (p->p < p->e && *p->p == '@') p->p++; while (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++; }
            else if (*b == '$') { p->p++; if (p->p < p->e && is_ident_char((unsigned char)*p->p)) while (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++; else p->p++; }
            else if (is_ident_start((unsigned char)*b)) {
                while (p->p < p->e && is_ident_char((unsigned char)*p->p)) p->p++;
                if (p->p < p->e && (*p->p == '?' || *p->p == '!' || (*p->p == '=' && !(p->p + 1 < p->e && (p->p[1] == '=' || p->p[1] == '~' || p->p[1] == '>'))))) p->p++;
            } else {
                static const char *ops[] = {"[]=", "[]", "<=>", "===", "==", "=~", "!=", "!~", "**", "+@", "-@", "<<", ">>", "<=", ">=", "+", "-", "*", "/", "%", "<", ">", "!", "~", "&", "|", "^", "`", 0};
                int found = 0;
                for (int i = 0; ops[i]; i++) {
                    size_t l = strlen(ops[i]);
                    if ((size_t)(p->e - b) >= l && !memcmp(b, ops[i], l)) { p->p = b + l; found = 1; break; }
                }
                if (!found) { set_tok(p, TK_COLON); after(p, S_BEG); return TK_COLON; }
            }
            p->tv = rb_id2sym(rb_intern2(b, (long)(p->p - b)));
            set_tok(p, TK_SYM);
            after(p, S_END);
            return TK_SYM;
        }
        set_tok(p, TK_COLON);
        after(p, S_BEG);
        return TK_COLON;
    case '?':
        if (prev != S_END && p->p < p->e && !(*p->p == ' ' || *p->p == '\t' || *p->p == '\n' || *p->p == '\r') &&
            !(is_ident_char((unsigned char)*p->p) && p->p + 1 < p->e && is_ident_char((unsigned char)p->p[1]))) {
            VALUE buf = rb_str_new(0, 0);
            if (*p->p == '\\') { p->p++; read_escape(p, &p->p, p->e, buf); }
            else { int l = rb13_mbclen(p->p, p->e, rb_utf8_encoding()); rb_str_cat(buf, p->p, l); p->p += l; }
            rnode *n = nn(p, N_STR);
            RBASIC(buf)->flags |= FL_FREEZE;
            n->v = keep(finish_str(p, buf));
            n->n = p->frozen;
            p->tn = n;
            set_tok(p, TK_STR);
            after(p, S_END);
            return TK_STR;
        }
        set_tok(p, TK_QMARK);
        after(p, S_BEG);
        return TK_QMARK;
    case '(':
        p->paren++;
        if (prev == S_BEG || prev == S_MID) set_tok(p, TK_LPAREN);
        else if (!space && (p->last_t == TK_IDENT || p->last_t == TK_FID || p->last_t == TK_CONST || p->last_t == TK_DOT || p->last_t == TK_ANDDOT || p->last_t == TK_RPAREN || (p->last_t == TK_KW && (p->kw == 0)) || prev == S_END || prev == S_ARG)) set_tok(p, TK_LPAREN_CALL);
        else if (prev == S_ARG && space) set_tok(p, TK_LPAREN_ARG);
        else set_tok(p, TK_LPAREN);
        after(p, S_BEG);
        return p->t;
    case ')': p->paren--; set_tok(p, TK_RPAREN); after(p, S_END); return TK_RPAREN;
    case '[':
        p->paren++;
        if (prev == S_END && !space) set_tok(p, TK_LBRACK_IDX);
        else if (prev == S_END && space && p->last_lvar) set_tok(p, TK_LBRACK_IDX);
        else if (prev == S_END && space) set_tok(p, TK_LBRACK_IDX);
        else if (prev == S_ARG && !space) set_tok(p, TK_LBRACK_IDX);
        else set_tok(p, TK_LBRACK);
        after(p, S_BEG);
        return p->t;
    case ']': p->paren--; set_tok(p, TK_RBRACK); after(p, S_END); return TK_RBRACK;
    case '{':
        p->paren++;
        if (p->last_t == TK_LAMBDA || (p->last_t == TK_IDENT && prev == S_ARG) || p->last_t == TK_FID || p->last_t == TK_RPAREN ||
            (p->last_t == TK_CONST && !space) || (p->last_t == TK_KW && p->kw == 0 && 0))
            set_tok(p, TK_LBRACE_BLK);
        else set_tok(p, TK_LBRACE);
        after(p, S_BEG);
        return p->t;
    case '}': p->paren--; set_tok(p, TK_RBRACE); after(p, S_END); return TK_RBRACE;
    case ',': set_tok(p, TK_COMMA); after(p, S_BEG); return TK_COMMA;
    case ';': set_tok(p, TK_SEMI); after(p, S_BEG); return TK_SEMI;
    case '.':
        if (p->p < p->e && *p->p == '.') {
            p->p++;
            if (p->p < p->e && *p->p == '.') { p->p++; set_tok(p, TK_DOT3); }
            else set_tok(p, TK_DOT2);
            after(p, S_BEG);
            return p->t;
        }
        set_tok(p, TK_DOT);
        after(p, S_DOT);
        return TK_DOT;
    case '=':
        if (p->p < p->e && *p->p == '=') {
            p->p++;
            if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("==="); }
            else p->tid = op_id("==");
            set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
        }
        if (p->p < p->e && *p->p == '~') { p->p++; p->tid = op_id("=~"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP; }
        if (p->p < p->e && *p->p == '>') { p->p++; set_tok(p, TK_ARROW); after(p, S_BEG); return TK_ARROW; }
        set_tok(p, TK_ASSIGN);
        after(p, S_BEG);
        return TK_ASSIGN;
    case '!':
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("!="); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP; }
        if (p->p < p->e && *p->p == '~') { p->p++; p->tid = op_id("!~"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP; }
        set_tok(p, TK_NOT);
        after(p, S_BEG);
        return TK_NOT;
    case '~': set_tok(p, TK_TILDE); after(p, S_BEG); return TK_TILDE;
    case '<':
        if (p->p < p->e && *p->p == '<' && beg && p->p + 1 < p->e &&
            (p->p[1] == '~' || p->p[1] == '-' || p->p[1] == '"' || p->p[1] == '\'' || p->p[1] == '`' || is_ident_start((unsigned char)p->p[1]))) {
            if (p->p[1] == '-' || p->p[1] == '~') {
                if (p->p + 2 < p->e && (is_ident_start((unsigned char)p->p[2]) || p->p[2] == '"' || p->p[2] == '\'' || p->p[2] == '`')) goto hd;
            } else goto hd;
        }
        if (0) {
        hd:
            p->p++;
            p->tn = heredoc(p);
            set_tok(p, p->tn->type == N_XSTR || p->tn->type == N_DXSTR ? TK_XSTR : TK_STR);
            after(p, S_END);
            return p->t;
        }
        if (p->p < p->e && *p->p == '=') {
            p->p++;
            if (p->p < p->e && *p->p == '>') { p->p++; p->tid = op_id("<=>"); }
            else p->tid = op_id("<=");
            set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
        }
        if (p->p < p->e && *p->p == '<') {
            p->p++;
            if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("<<"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
            p->tid = op_id("<<"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
        }
        p->tid = op_id("<"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
    case '>':
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id(">="); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP; }
        if (p->p < p->e && *p->p == '>') {
            p->p++;
            if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id(">>"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
            p->tid = op_id(">>"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
        }
        p->tid = op_id(">"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
    case '+': case '-':
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id(c == '+' ? "+" : "-"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
        if (c == '-' && p->p < p->e && *p->p == '>') { p->p++; set_tok(p, TK_LAMBDA); after(p, S_ARG); p->state = S_END; return TK_LAMBDA; }
        if (beg) {
            if (p->p < p->e && *p->p >= '0' && *p->p <= '9') {
                if (c == '+') { lex_number(p); after(p, S_END); return p->t; }
                set_tok(p, TK_UMINUS_NUM);
                after(p, S_BEG);
                return TK_UMINUS_NUM;
            }
            set_tok(p, c == '+' ? TK_UPLUS : TK_UMINUS);
            after(p, S_BEG);
            return p->t;
        }
        p->tid = op_id(c == '+' ? "+" : "-");
        set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
    case '*':
        if (p->p < p->e && *p->p == '*') {
            p->p++;
            if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("**"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
            if (beg) { set_tok(p, TK_DSTAR); after(p, S_BEG); return TK_DSTAR; }
            p->tid = op_id("**"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
        }
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("*"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
        if (beg) { set_tok(p, TK_STAR); after(p, S_BEG); return TK_STAR; }
        p->tid = op_id("*"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
    case '/':
        if (beg) {
            const char *e = find_end(p, p->p, p->e, '/', '/', 1);
            rnode *body = str_body(p, p->p, e, 2, '/', p->line);
            p->line += count_nl(p->p, e);
            p->p = e + 1;
            int once;
            int o = reg_opts(p, &once);
            p->tn = regex_node(p, body, o, once);
            set_tok(p, TK_REGEX);
            after(p, S_END);
            return TK_REGEX;
        }
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("/"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
        p->tid = op_id("/"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
    case '%': {
        if (beg && p->p < p->e) {
            char k = *p->p;
            char open;
            int interp = 1, kind = 0;   /* 0 string, 1 words, 2 symbols, 3 regexp, 4 symbol, 5 xstr */
            if (strchr("qQwWiIrsx", k) && p->p + 1 < p->e && !is_ident_char((unsigned char)p->p[1])) {
                p->p++;
                open = *p->p++;
                interp = k == 'Q' || k == 'W' || k == 'I' || k == 'r' || k == 'x';
                kind = (k == 'w' || k == 'W') ? 1 : (k == 'i' || k == 'I') ? 2 : k == 'r' ? 3 : k == 's' ? 4 : k == 'x' ? 5 : 0;
            } else if (!is_ident_char((unsigned char)k) && k != ' ' && k != '\n' && k != '=') {
                open = *p->p++;
            } else if (k == '=' && prev == S_BEG) {
                open = *p->p++;
            } else goto pct_op;
            char term = (char)close_of(open);
            const char *e = find_end(p, p->p, p->e, open, term, interp);
            const char *b = p->p;
            int nl = count_nl(b, e);
            p->p = e + 1;
            rnode *n;
            if (kind == 1 || kind == 2) { n = words(p, b, e, interp, kind == 2); p->tn = n; set_tok(p, TK_WORDS); }
            else if (kind == 3) {
                rnode *body = str_body(p, b, e, 2, term, p->line);
                int once;
                int o = reg_opts(p, &once);
                p->tn = regex_node(p, body, o, once);
                set_tok(p, TK_REGEX);
            } else if (kind == 4) {
                n = str_body(p, b, e, 0, term, p->line);
                p->tv = rb_str_intern(n->v);
                set_tok(p, TK_SYM);
            } else {
                n = str_body(p, b, e, interp, term, p->line);
                if (kind == 5) { n->type = n->type == N_STR ? N_XSTR : N_DXSTR; p->tn = n; set_tok(p, TK_XSTR); }
                else { p->tn = n; set_tok(p, TK_STR); }
            }
            p->line += nl;
            after(p, S_END);
            return p->t;
        }
    pct_op:
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("%"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
        p->tid = op_id("%"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
    }
    case '&':
        if (p->p < p->e && *p->p == '&') {
            p->p++;
            if (p->p < p->e && *p->p == '=') { p->p++; p->tid = 0; p->ti = 2; set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
            set_tok(p, TK_ANDAND); after(p, S_BEG); return TK_ANDAND;
        }
        if (p->p < p->e && *p->p == '.') { p->p++; set_tok(p, TK_ANDDOT); after(p, S_DOT); return TK_ANDDOT; }
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("&"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
        if (beg) { set_tok(p, TK_AMPER); after(p, S_BEG); return TK_AMPER; }
        p->tid = op_id("&"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
    case '|':
        if (p->p < p->e && *p->p == '|') {
            p->p++;
            if (p->p < p->e && *p->p == '=') { p->p++; p->tid = 0; p->ti = 1; set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
            set_tok(p, TK_OROR); after(p, S_BEG); return TK_OROR;
        }
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("|"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
        p->tid = op_id("|"); set_tok(p, TK_PIPE); after(p, S_BEG); return TK_PIPE;
    case '^':
        if (p->p < p->e && *p->p == '=') { p->p++; p->tid = op_id("^"); set_tok(p, TK_OPASGN); after(p, S_BEG); return TK_OPASGN; }
        p->tid = op_id("^"); set_tok(p, TK_OP); after(p, S_BEG); return TK_OP;
    }
    perr(p, "Invalid char `\\x%02X' in expression", c);
}

/* ------------------------------------------------------------------ utilidades do parser */
static int is_kw(parser *p, int k) { return p->t == TK_KW && p->kw == k; }
static void skip_nl(parser *p) { while (p->t == TK_NL) next(p); }
static void skip_terms(parser *p) { while (p->t == TK_NL || p->t == TK_SEMI) next(p); }
static const char *tok_desc(parser *p) {
    static char b[64];
    switch (p->t) {
    case TK_EOF: return "end-of-input";
    case TK_NL: return "'\\n'";
    case TK_KW: for (int i = 0; kwtab[i].s; i++) if (kwtab[i].k == p->kw) { snprintf(b, sizeof b, "keyword_%s", kwtab[i].s); return b; } return "keyword";
    case TK_RPAREN: return "')'";
    case TK_RBRACK: return "']'";
    case TK_RBRACE: return "'}'";
    case TK_COMMA: return "','";
    case TK_IDENT: case TK_FID: case TK_CONST: snprintf(b, sizeof b, "'%s'", rb_id2name(p->tid)); return b;
    case TK_INT: return "integer literal";
    case TK_STR: return "string literal";
    case TK_ASSIGN: return "'='";
    case TK_ARROW: return "=>";
    case TK_PIPE: return "'|'";
    case TK_OP: snprintf(b, sizeof b, "'%s'", rb_id2name(p->tid)); return b;
    }
    return "token";
}
static void unexpected(parser *p) __attribute__((noreturn));
static void unexpected(parser *p) { perr(p, "syntax error, unexpected %s", tok_desc(p)); }
static void expect(parser *p, int t, const char *what) {
    if (p->t != t) perr(p, "syntax error, unexpected %s, expecting %s", tok_desc(p), what);
    next(p);
}
static void expect_kw(parser *p, int k, const char *what) {
    if (!is_kw(p, k)) perr(p, "syntax error, unexpected %s, expecting %s", tok_desc(p), what);
    next(p);
}

static rnode *parse_stmts(parser *p);
static rnode *parse_stmt(parser *p);
static rnode *parse_expr(parser *p);
static rnode *parse_arg(parser *p);
static rnode *parse_primary(parser *p);
static rnode *parse_body_stmt(parser *p);
static rnode *parse_call_args_paren(parser *p, int close);
static rnode *parse_command_args(parser *p);
static rnode *parse_block(parser *p, int brace);
static rargs *parse_params(parser *p, int block, int close);
static rnode *to_lhs(parser *p, rnode *n);

static rnode *seq(parser *p, rnode *list) {
    if (!list) return nn(p, N_NIL);
    if (!list->next) return list;
    rnode *s = nn(p, N_SEQ);
    s->a = list;
    s->line = list->line;
    return s;
}
static int stmts_end(parser *p) {
    if (p->t == TK_EOF || p->t == TK_RPAREN || p->t == TK_RBRACE || p->t == TK_RBRACK) return 1;
    if (p->t == TK_KW && (p->kw == K_END || p->kw == K_ELSE || p->kw == K_ELSIF || p->kw == K_WHEN || p->kw == K_RESCUE ||
                         p->kw == K_ENSURE || p->kw == K_IN || p->kw == K_THEN)) return 1;
    return 0;
}
static rnode *parse_stmts(parser *p) {
    int save_args = p->in_args, save_nodo = p->no_do, save_tern = p->tern_paren;
    p->in_args = 0;
    p->no_do = 0;
    p->tern_paren = -1;
    rnode *list = NULL;
    skip_terms(p);
    while (!stmts_end(p)) {
        rnode *s = parse_stmt(p);
        list = append(list, s);
        if (p->t == TK_NL || p->t == TK_SEMI) skip_terms(p);
        else if (!stmts_end(p)) unexpected(p);
    }
    p->in_args = save_args;
    p->no_do = save_nodo;
    p->tern_paren = save_tern;
    return seq(p, list);
}
static rnode *cond_of(parser *p, rnode *c) {
    /* regexp literal sozinho numa condição casa com $_ */
    if (c && c->type == N_REGEX) {
        rnode *m = nn(p, N_CALL);
        m->a = c;
        m->id = rb_intern("=~");
        m->b = nn(p, N_GVAR);
        m->b->id = rb_intern("$_");
        return m;
    }
    return c;
}
static rnode *masgn_rest(parser *p, rnode *first);
static rnode *parse_mrhs(parser *p) {
    /* lado direito de atribuição múltipla ou a = 1, 2 */
    rnode *list = NULL;
    int splat = 0;
    for (;;) {
        rnode *x;
        if (p->t == TK_STAR) { next(p); x = nn(p, N_SPLAT); x->a = parse_arg(p); splat = 1; }
        else x = parse_arg(p);
        list = append(list, x);
        if (p->t != TK_COMMA) break;
        next(p);
        skip_nl(p);
    }
    if (!list->next && !splat) return list;
    rnode *a = nn(p, N_ARRAY);
    a->a = list;
    return a;
}
static rnode *parse_stmt(parser *p) {
    rnode *n;
    int line = p->tline;
    if (is_kw(p, K_ALIAS)) {
        next(p);
        n = nn(p, N_ALIAS);
        if (p->t == TK_GVAR || p->t == TK_BACKREF || p->t == TK_NTHREF) {
            n->type = N_VALIAS;
            n->id = p->tid;
            next(p);
            if (p->t != TK_GVAR && p->t != TK_BACKREF && p->t != TK_NTHREF) unexpected(p);
            n->m = (long)(p->t == TK_GVAR ? p->tid : rb_intern(p->t == TK_BACKREF ? "$~" : "$~"));
            next(p);
            return n;
        }
        ID a, b;
        if (p->t == TK_SYM) a = rb_sym2id(p->tv);
        else if (p->t == TK_IDENT || p->t == TK_CONST || p->t == TK_FID) a = p->tid;
        else if (p->t == TK_KW) a = rb_intern(kwtab[p->kw - 1].s);
        else unexpected(p);
        p->state = S_FNAME;
        next(p);
        if (p->t == TK_SYM) b = rb_sym2id(p->tv);
        else if (p->t == TK_IDENT || p->t == TK_CONST || p->t == TK_FID) b = p->tid;
        else if (p->t == TK_KW) b = rb_intern(kwtab[p->kw - 1].s);
        else unexpected(p);
        next(p);
        n->id = a;
        n->m = (long)b;
        return n;
    }
    if (is_kw(p, K_UNDEF)) {
        next(p);
        n = nn(p, N_UNDEF);
        for (;;) {
            ID id;
            if (p->t == TK_SYM) id = rb_sym2id(p->tv);
            else if (p->t == TK_IDENT || p->t == TK_CONST || p->t == TK_FID) id = p->tid;
            else if (p->t == TK_KW) id = rb_intern(kwtab[p->kw - 1].s);
            else unexpected(p);
            n->b = append(n->b, lit(p, rb_id2sym(id)));
            next(p);
            if (p->t != TK_COMMA) break;
            p->state = S_FNAME;
            next(p);
        }
        return n;
    }
    if (is_kw(p, K_UBEGIN) || is_kw(p, K_UEND)) {
        int is_end = p->kw == K_UEND;
        next(p);
        if (p->t != TK_LBRACE && p->t != TK_LBRACE_BLK) perr(p, "syntax error, unexpected %s, expecting '{'", tok_desc(p));
        next(p);
        if (is_end) {
            scope_push(p, 1);
            rnode *body = parse_stmts(p);
            expect(p, TK_RBRACE, "'}'");
            rnode *it = nn(p, N_ITER);
            it->a = body;
            it->n = p->sc->n;
            it->v = scope_names(p->sc);
            scope_pop(p);
            n = nn(p, N_POSTEXE);
            n->a = it;
            return n;
        }
        rnode *body = parse_stmts(p);
        expect(p, TK_RBRACE, "'}'");
        return body;
    }
    if (p->t == TK_STAR && p->in_args == 0) {
        n = masgn_rest(p, NULL);
    } else {
        n = parse_expr(p);
        if (p->t == TK_COMMA && p->in_args == 0 && n && (n->type == N_LVAR || n->type == N_IVAR || n->type == N_GVAR ||
                                                       n->type == N_CVAR || n->type == N_CONST || n->type == N_COLON2 ||
                                                       (n->type == N_CALL && !n->c && (n->n & (CF_VCALL)) ) ||
                                                       (n->type == N_CALL && n->a && !n->c && (!n->b || n->id == rb_intern("[]"))) ||
                                                       n->type == N_SPLAT))
            n = masgn_rest(p, n);
    }
    /* modificadores */
    for (;;) {
        if (is_kw(p, K_IF) || is_kw(p, K_UNLESS)) {
            int un = p->kw == K_UNLESS;
            next(p);
            rnode *c = cond_of(p, parse_expr(p));
            rnode *i = nn(p, N_IF);
            i->a = c;
            if (un) i->c = n; else i->b = n;
            n = i;
        } else if (is_kw(p, K_WHILE) || is_kw(p, K_UNTIL)) {
            int un = p->kw == K_UNTIL;
            next(p);
            rnode *c = cond_of(p, parse_expr(p));
            rnode *w = nn(p, N_WHILE);
            w->a = c;
            w->b = n;
            w->n = (un ? 1 : 0) | (n->type == N_BEGIN && !n->b && !n->d ? 2 : 0);
            n = w;
        } else if (is_kw(p, K_RESCUE)) {
            next(p);
            rnode *r = nn(p, N_RESBODY);
            r->c = parse_expr(p);
            rnode *b = nn(p, N_BEGIN);
            /* a = x rescue y: o resgate fica no lado direito */
            if (n->type == N_LASGN || n->type == N_IASGN || n->type == N_GASGN || n->type == N_CVASGN || n->type == N_CDECL) {
                b->a = n->a;
                b->b = r;
                n->a = b;
            } else if (n->type == N_OPASGN) {
                b->a = n->b;
                b->b = r;
                n->b = b;
            } else {
                b->a = n;
                b->b = r;
                n = b;
            }
        } else break;
    }
    if (n) n->line = line;
    return n;
}
static rnode *parse_mlhs_item(parser *p) {
    if (p->t == TK_STAR) {
        next(p);
        rnode *s = nn(p, N_SPLAT);
        if (p->t != TK_COMMA && p->t != TK_ASSIGN && p->t != TK_RPAREN && p->t != TK_PIPE && !is_kw(p, K_IN)) {
            p->no_asgn++;
            s->a = to_lhs(p, parse_primary(p));
            p->no_asgn--;
        }
        return s;
    }
    if (p->t == TK_LPAREN) {
        next(p);
        rnode *first = parse_mlhs_item(p);
        rnode *m = nn(p, N_MASGN);
        rnode *list = NULL;
        int post = 0;
        for (rnode *it = first;;) {
            if (it->type == N_SPLAT) { m->b = it; post = 1; }
            else if (post) m->c = append(m->c, it);
            else m->a = append(m->a, it);
            if (p->t != TK_COMMA) break;
            next(p);
            if (p->t == TK_RPAREN) break;
            it = parse_mlhs_item(p);
        }
        (void)list;
        expect(p, TK_RPAREN, "')'");
        return m;
    }
    p->no_asgn++;
    rnode *x = parse_primary(p);
    p->no_asgn--;
    return to_lhs(p, x);
}
static rnode *masgn_rest(parser *p, rnode *first) {
    rnode *m = nn(p, N_MASGN);
    int post = 0;
    rnode *it = first ? (first->type == N_SPLAT ? first : to_lhs(p, first)) : parse_mlhs_item(p);
    if (first && first->type == N_SPLAT && first->a) first->a = to_lhs(p, first->a);
    for (;;) {
        if (it->type == N_SPLAT) { if (post) perr(p, "syntax error, unexpected *"); m->b = it; post = 1; }
        else if (post) m->c = append(m->c, it);
        else m->a = append(m->a, it);
        if (p->t != TK_COMMA) break;
        next(p);
        if (p->t == TK_ASSIGN) break;   /* a, = x */
        it = parse_mlhs_item(p);
    }
    if (p->t == TK_KW && p->kw == K_IN) return m;   /* for a, b in */
    expect(p, TK_ASSIGN, "'='");
    skip_nl(p);
    rnode *rhs = parse_mrhs(p);
    if (rhs->type != N_ARRAY && rhs->type != N_SPLAT && p->t != TK_COMMA) {
        /* comando no lado direito */
    }
    m->d = rhs;
    return m;
}
static rnode *parse_not(parser *p) {
    if (is_kw(p, K_NOT)) {
        next(p);
        rnode *n = nn(p, N_NOT);
        n->a = parse_not(p);
        return n;
    }
    return parse_arg(p);
}
static rnode *parse_expr(parser *p) {
    rnode *l = parse_not(p);
    for (;;) {
        if (is_kw(p, K_AND) || is_kw(p, K_OR)) {
            int t = p->kw == K_AND ? N_AND : N_OR;
            next(p);
            skip_nl(p);
            rnode *n = nn(p, t);
            n->a = l;
            n->b = parse_not(p);
            l = n;
        } else return l;
    }
}

/* ------------------------------------------------------------------ operadores */
static int binop_prec(parser *p, int *right) {
    *right = 0;
    switch (p->t) {
    case TK_OROR: return 4;
    case TK_ANDAND: return 5;
    case TK_DOT2: case TK_DOT3: return 3;
    case TK_PIPE: return 9;
    case TK_OP: {
        const char *s = rb_id2name(p->tid);
        if (!strcmp(s, "**")) { *right = 1; return 16; }
        if (!strcmp(s, "*") || !strcmp(s, "/") || !strcmp(s, "%")) return 14;
        if (!strcmp(s, "+") || !strcmp(s, "-")) return 13;
        if (!strcmp(s, "<<") || !strcmp(s, ">>")) return 12;
        if (!strcmp(s, "&")) return 11;
        if (!strcmp(s, "|") || !strcmp(s, "^")) return 9;
        if (!strcmp(s, "<") || !strcmp(s, "<=") || !strcmp(s, ">") || !strcmp(s, ">=")) return 8;
        if (!strcmp(s, "==") || !strcmp(s, "!=") || !strcmp(s, "=~") || !strcmp(s, "!~") || !strcmp(s, "===") || !strcmp(s, "<=>")) return 7;
        return 0;
    }
    }
    return 0;
}
static rnode *call2(parser *p, rnode *recv, ID mid, rnode *arg) {
    rnode *n = nn(p, N_CALL);
    n->a = recv;
    n->id = mid;
    n->b = arg;
    return n;
}
static rnode *match2(parser *p, rnode *re, rnode *val) {
    /* /(?<x>..)/ =~ s define as locais x */
    rnode *n = nn(p, N_MATCH2);
    n->a = re;
    n->b = val;
    VALUE names = rb_funcall(re->v, rb_intern("names"), 0);
    for (long i = 0; i < RARRAY_LEN(names); i++) {
        VALUE s = RARRAY_PTR(names)[i];
        const char *q = RSTRING_PTR(s);
        if (!(q[0] == '_' || (q[0] >= 'a' && q[0] <= 'z') || (unsigned char)q[0] >= 0x80)) continue;
        rnode *t = lasgn_node(p, rb_intern2(q, RSTRING_LEN(s)));
        t->v = keep(s);
        n->c = append(n->c, t);
    }
    return n;
}
static rnode *parse_unary(parser *p);
static rnode *parse_binary(parser *p, int minprec) {
    rnode *l = parse_unary(p);
    for (;;) {
        int right;
        int prec = binop_prec(p, &right);
        if (!prec || prec < minprec) return l;
        int t = p->t;
        ID op = p->tid;
        next(p);
        skip_nl(p);
        if (t == TK_DOT2 || t == TK_DOT3) {
            rnode *n = nn(p, t == TK_DOT2 ? N_DOT2 : N_DOT3);
            n->a = l;
            /* intervalo sem fim (2.6): a.. */
            if (p->t == TK_NL || p->t == TK_RPAREN || p->t == TK_RBRACK || p->t == TK_COMMA || p->t == TK_EOF || is_kw(p, K_THEN) || p->t == TK_SEMI) n->b = NULL;
            else n->b = parse_binary(p, prec + 1);
            if (l->type == N_LIT && (!n->b || n->b->type == N_LIT) && FIXNUM_P(l->v) && (!n->b || FIXNUM_P(n->b->v)))
                return lit(p, rb_range_new(l->v, n->b ? n->b->v : Qnil, t == TK_DOT3));
            l = n;
            continue;
        }
        rnode *r = parse_binary(p, right ? prec : prec + 1);
        if (t == TK_OROR || t == TK_ANDAND) {
            rnode *n = nn(p, t == TK_OROR ? N_OR : N_AND);
            n->a = l;
            n->b = r;
            l = n;
            continue;
        }
        const char *s = rb_id2name(op);
        if (!strcmp(s, "!=")) { l = call2(p, l, op, r); continue; }
        if (!strcmp(s, "=~") && l->type == N_REGEX) { l = match2(p, l, r); continue; }
        if (!strcmp(s, "!~")) { l = call2(p, l, op, r); continue; }
        l = call2(p, l, op, r);
    }
}
static rnode *parse_ternary(parser *p) {
    rnode *c = parse_binary(p, 3);
    if (p->t != TK_QMARK) return c;
    next(p);
    skip_nl(p);
    int st = p->tern_paren;
    p->tern_paren = p->paren;
    rnode *a = parse_arg(p);
    skip_nl(p);
    if (p->t == TK_LABEL) {
        /* a ? b :c lido como rótulo b: */
        perr(p, "syntax error, unexpected label");
    }
    p->tern_paren = st;
    expect(p, TK_COLON, "':'");
    skip_nl(p);
    rnode *b = parse_arg(p);
    rnode *n = nn(p, N_IF);
    n->a = cond_of(p, c);
    n->b = a;
    n->c = b;
    return n;
}
static rnode *parse_arg(parser *p) {
    if (is_kw(p, K_NOT)) {
        next(p);
        rnode *n = nn(p, N_NOT);
        n->a = parse_arg(p);
        return n;
    }
    if (is_kw(p, K_DEFINED) && p->state != S_DOT) {
        next(p);
        rnode *n = nn(p, N_DEFINED);
        if (p->t == TK_LPAREN_CALL || p->t == TK_LPAREN || p->t == TK_LPAREN_ARG) {
            next(p);
            skip_nl(p);
            n->a = parse_expr(p);
            skip_nl(p);
            expect(p, TK_RPAREN, "')'");
        } else n->a = parse_arg(p);
        return n;
    }
    return parse_ternary(p);
}
static rnode *parse_pow_operand(parser *p);
static rnode *parse_unary(parser *p) {
    switch (p->t) {
    case TK_NOT: {
        next(p);
        rnode *x = parse_unary(p);
        if (x->type == N_REGEX) x = cond_of(p, x);
        return call2(p, x, rb_intern("!"), NULL);
    }
    case TK_TILDE: next(p); return call2(p, parse_unary(p), rb_intern("~"), NULL);
    case TK_UPLUS: next(p); return call2(p, parse_unary(p), rb_intern("+@"), NULL);
    case TK_UMINUS: {
        next(p);
        rnode *x = parse_unary(p);
        if (x->type == N_LIT && (FIXNUM_P(x->v) || FLOAT_P(x->v))) return lit(p, rb_funcall(x->v, rb_intern("-@"), 0));
        return call2(p, x, rb_intern("-@"), NULL);
    }
    case TK_UMINUS_NUM: {
        next(p);
        VALUE v = p->tv;
        if (p->t != TK_INT && p->t != TK_FLOAT) unexpected(p);
        next(p);
        rnode *num = lit(p, rb_funcall(v, rb_intern("-@"), 0));
        if (p->t == TK_OP && !strcmp(rb_id2name(p->tid), "**")) {
            next(p);
            skip_nl(p);
            rnode *r = parse_binary(p, 16);
            return call2(p, call2(p, lit(p, v), rb_intern("**"), r), rb_intern("-@"), NULL);
        }
        return num;
    }
    case TK_AMPER: case TK_STAR: case TK_DSTAR:
        unexpected(p);
    }
    return parse_pow_operand(p);
}
static rnode *parse_pow_operand(parser *p) {
    rnode *x = parse_primary(p);
    return x;
}

/* ------------------------------------------------------------------ atribuições */
static int assignable(rnode *n) {
    if (!n) return 0;
    switch (n->type) {
    case N_LVAR: case N_IVAR: case N_GVAR: case N_CVAR: case N_CONST: case N_COLON2: case N_COLON3: return 1;
    case N_CALL: return !n->c && ((n->n & CF_VCALL) || (n->a && (!n->b || n->id == rb_intern("[]"))));
    }
    return 0;
}
static rnode *to_lhs(parser *p, rnode *n) {
    rnode *t;
    switch (n->type) {
    case N_LVAR:
        t = nn(p, N_LASGN);
        t->id = n->id; t->n = n->n; t->m = n->m;
        return t;
    case N_LASGN: case N_IASGN: case N_GASGN: case N_CVASGN: case N_CDECL: case N_ATTRASGN: case N_MASGN: case N_SPLAT:
        return n;
    case N_IVAR: t = nn(p, N_IASGN); t->id = n->id; return t;
    case N_GVAR: t = nn(p, N_GASGN); t->id = n->id; return t;
    case N_CVAR: t = nn(p, N_CVASGN); t->id = n->id; return t;
    case N_CONST:
        if (p->in_def) perr(p, "dynamic constant assignment");
        t = nn(p, N_CDECL); t->id = n->id; return t;
    case N_COLON2:
        if (p->in_def) perr(p, "dynamic constant assignment");
        t = nn(p, N_CDECL); t->id = n->id; t->b = n->a; return t;
    case N_COLON3:
        if (p->in_def) perr(p, "dynamic constant assignment");
        t = nn(p, N_CDECL); t->id = n->id; t->b = n; return t;
    case N_CALL:
        if ((n->n & CF_VCALL) && !n->a && !n->b) return lasgn_node(p, n->id);
        if (n->a && !n->c) {
            t = nn(p, N_ATTRASGN);
            t->a = n->a;
            t->b = n->b;
            t->n = n->n | ((n->a->type == N_SELF) ? CF_SELF : 0);
            if (n->id == rb_intern("[]")) t->id = rb_intern("[]=");
            else {
                char buf[256];
                snprintf(buf, sizeof buf, "%s=", rb_id2name(n->id));
                t->id = rb_intern(buf);
            }
            return t;
        }
        break;
    }
    perr(p, "syntax error, unexpected '=', can't assign");
}
static rnode *parse_assign_rhs(parser *p) {
    skip_nl(p);
    if (p->t == TK_STAR && p->in_args == 0) return parse_mrhs(p);
    rnode *r = parse_arg(p);
    if (is_kw(p, K_RESCUE) && p->in_args == 0 && 0) return r;
    if (p->t == TK_COMMA && p->in_args == 0) {
        rnode *a = nn(p, N_ARRAY);
        a->a = r;
        while (p->t == TK_COMMA) {
            next(p);
            skip_nl(p);
            rnode *x;
            if (p->t == TK_STAR) { next(p); x = nn(p, N_SPLAT); x->a = parse_arg(p); }
            else x = parse_arg(p);
            append(a->a, x);
        }
        return a;
    }
    return r;
}
static rnode *maybe_assign(parser *p, rnode *n) {
    if (p->no_asgn) return n;
    if (p->t == TK_ASSIGN && assignable(n)) {
        rnode *t = to_lhs(p, n);
        next(p);
        rnode *v = parse_assign_rhs(p);
        if (t->type == N_ATTRASGN) t->c = v;
        else t->a = v;
        return t;
    }
    if (p->t == TK_OPASGN && assignable(n)) {
        ID op = p->tid;
        long kind = op ? 0 : p->ti;   /* 1 ||=, 2 &&= */
        rnode *t = to_lhs(p, n);
        next(p);
        rnode *o = nn(p, N_OPASGN);
        o->a = t;
        o->id = op;
        o->n = kind;
        o->b = parse_assign_rhs(p);
        return o;
    }
    return n;
}

/* ------------------------------------------------------------------ argumentos de chamada */
static int can_start_arg(parser *p) {
    if (!p->space) return 0;
    switch (p->t) {
    case TK_INT: case TK_FLOAT: case TK_STR: case TK_XSTR: case TK_SYM: case TK_DSYM: case TK_REGEX: case TK_WORDS:
    case TK_IDENT: case TK_FID: case TK_CONST: case TK_IVAR: case TK_GVAR: case TK_CVAR: case TK_NTHREF: case TK_BACKREF:
    case TK_LBRACK: case TK_LPAREN_ARG: case TK_UMINUS_NUM: case TK_UMINUS: case TK_STAR: case TK_DSTAR: case TK_AMPER:
    case TK_LABEL: case TK_STRLABEL: case TK_LAMBDA: case TK_COLON3: case TK_NOT: case TK_TILDE: case TK_LPAREN: case TK_LBRACE:
        return p->t != TK_LBRACE;
    case TK_KW:
        switch (p->kw) {
        case K_NIL: case K_TRUE: case K_FALSE: case K_SELF: case K_NOT: case K_DEFINED: case K_FILE: case K_LINE:
        case K_ENCODING: case K_CASE: case K_IF: case K_UNLESS: case K_WHILE: case K_BEGIN: case K_DEF: case K_YIELD:
        case K_SUPER:
            return p->kw != K_IF && p->kw != K_UNLESS && p->kw != K_WHILE;
        }
        return 0;
    }
    return 0;
}
/* um argumento ou par de hash; acumula pares soltos em *hash */
static rnode *parse_one_arg(parser *p, rnode **hash, int *seen_block) {
    if (p->t == TK_STAR) { next(p); rnode *s = nn(p, N_SPLAT); s->a = parse_arg(p); return s; }
    if (p->t == TK_AMPER) {
        next(p);
        rnode *b = nn(p, N_BLOCK_PASS);
        b->a = parse_arg(p);
        *seen_block = 1;
        return b;
    }
    if (p->t == TK_DSTAR) {
        next(p);
        rnode *d = nn(p, N_DSPLAT);
        d->a = parse_arg(p);
        if (!*hash) { *hash = nn(p, N_HASH); (*hash)->n = 1; }
        (*hash)->a = append((*hash)->a, d);
        return NULL;
    }
    if (p->t == TK_LABEL) {
        ID k = p->tid;
        next(p);
        skip_nl(p);
        rnode *v = parse_arg(p);
        if (!*hash) { *hash = nn(p, N_HASH); (*hash)->n = 1; }
        (*hash)->a = append((*hash)->a, lit(p, rb_id2sym(k)));
        (*hash)->a = append((*hash)->a, v);
        return NULL;
    }
    if (p->t == TK_STRLABEL) {
        rnode *k = p->tn;
        next(p);
        skip_nl(p);
        rnode *v = parse_arg(p);
        if (k->type == N_STR) k = lit(p, rb_str_intern(k->v));
        else k->type = N_DSYM;
        if (!*hash) { *hash = nn(p, N_HASH); (*hash)->n = 1; }
        (*hash)->a = append((*hash)->a, k);
        (*hash)->a = append((*hash)->a, v);
        return NULL;
    }
    rnode *a = parse_arg(p);
    if (p->t == TK_ARROW) {
        next(p);
        skip_nl(p);
        rnode *v = parse_arg(p);
        if (!*hash) { *hash = nn(p, N_HASH); (*hash)->n = 1; }
        (*hash)->a = append((*hash)->a, a);
        (*hash)->a = append((*hash)->a, v);
        return NULL;
    }
    if (*hash) perr(p, "syntax error, unexpected argument after keyword arguments");
    return a;
}
static rnode *parse_call_args_paren(parser *p, int close) {
    /* depois de '(' */
    rnode *list = NULL, *hash = NULL, *blk = NULL;
    int seen_block = 0;
    p->in_args++;
    int nodo = p->no_do;
    p->no_do = 0;
    skip_nl(p);
    while (p->t != close) {
        rnode *a = parse_one_arg(p, &hash, &seen_block);
        if (a && a->type == N_BLOCK_PASS) blk = a;
        else if (a) {
            if (seen_block) perr(p, "syntax error, block argument should not be given");
            list = append(list, a);
        }
        skip_nl(p);
        if (p->t != TK_COMMA) break;
        next(p);
        skip_nl(p);
    }
    p->no_do = nodo;
    p->in_args--;
    if (p->t != close) perr(p, "syntax error, unexpected %s, expecting ')'", tok_desc(p));
    next(p);
    if (hash) list = append(list, hash);
    if (blk) list = append(list, blk);
    return list ? list : NULL;
}
static rnode *parse_command_args(parser *p) {
    rnode *list = NULL, *hash = NULL, *blk = NULL;
    int seen_block = 0;
    p->in_args++;
    p->no_do++;
    for (;;) {
        rnode *a = parse_one_arg(p, &hash, &seen_block);
        if (a && a->type == N_BLOCK_PASS) blk = a;
        else if (a) list = append(list, a);
        if (p->t != TK_COMMA) break;
        next(p);
        skip_nl(p);
    }
    p->no_do--;
    p->in_args--;
    if (hash) list = append(list, hash);
    if (blk) list = append(list, blk);
    return list;
}
static void attach_block(parser *p, rnode *call) {
    if (p->t == TK_LBRACE_BLK) {
        next(p);
        call->c = parse_block(p, 1);
    } else if (is_kw(p, K_DO) && p->no_do == 0) {
        next(p);
        call->c = parse_block(p, 0);
    } else return;
    for (rnode *a = call->b; a; a = a->next)
        if (a->type == N_BLOCK_PASS) perr(p, "both block arg and actual block given");
}
static rnode *finish_call(parser *p, rnode *call, int allow_cmd) {
    if (p->t == TK_LPAREN_CALL) {
        next(p);
        call->b = parse_call_args_paren(p, TK_RPAREN);
        call->n &= ~CF_VCALL;
    } else if (allow_cmd && can_start_arg(p) && !p->no_asgn) {
        call->b = parse_command_args(p);
        call->n &= ~CF_VCALL;
        if (is_kw(p, K_DO) && p->no_do == 0) { next(p); call->c = parse_block(p, 0); }
        return call;
    }
    attach_block(p, call);
    if (call->c) call->n &= ~CF_VCALL;
    return call;
}

/* ------------------------------------------------------------------ parâmetros */
static rparam *param_push(rparam **arr, int *n) {
    *arr = realloc(*arr, sizeof(rparam) * (size_t)(*n + 1));
    memset(&(*arr)[*n], 0, sizeof(rparam));
    return &(*arr)[(*n)++];
}
static rnode *parse_param_masgn(parser *p) {
    /* depois de '(' em parâmetros */
    rnode *m = nn(p, N_MASGN);
    int post = 0;
    for (;;) {
        rnode *it;
        if (p->t == TK_STAR) {
            next(p);
            it = nn(p, N_SPLAT);
            if (p->t == TK_IDENT) { it->a = lasgn_node(p, p->tid); next(p); }
            m->b = it;
            post = 1;
        } else if (p->t == TK_LPAREN || p->t == TK_LPAREN_ARG || p->t == TK_LPAREN_CALL) {
            next(p);
            it = parse_param_masgn(p);
            if (post) m->c = append(m->c, it); else m->a = append(m->a, it);
        } else if (p->t == TK_IDENT) {
            it = lasgn_node(p, p->tid);
            next(p);
            if (post) m->c = append(m->c, it); else m->a = append(m->a, it);
        } else unexpected(p);
        if (p->t != TK_COMMA) break;
        next(p);
    }
    expect(p, TK_RPAREN, "')'");
    return m;
}
static rargs *parse_params(parser *p, int block, int close) {
    rargs *a = calloc(1, sizeof *a);
    a->rest = a->kwrest = a->block = -1;
    int after_rest = 0;
    p->in_args++;
    for (;;) {
        skip_nl(p);
        if (p->t == close || (close == TK_NL && (p->t == TK_SEMI || p->t == TK_EOF))) break;
        if (block && p->t == TK_SEMI) break;
        if (p->t == TK_STAR) {
            next(p);
            if (p->t == TK_IDENT) { a->rest = scope_add(p, p->tid); next(p); }
            else { a->rest = scope_add(p, rb_intern("*")); a->rest_anon = 1; }
            after_rest = 1;
        } else if (p->t == TK_DSTAR) {
            next(p);
            if (p->t == TK_IDENT) { a->kwrest = scope_add(p, p->tid); next(p); }
            else if (is_kw(p, K_NIL)) { a->kwrest = -3; next(p); }
            else { a->kwrest = scope_add(p, rb_intern("**")); a->kwrest_anon = 1; }
        } else if (p->t == TK_AMPER) {
            next(p);
            if (p->t != TK_IDENT) unexpected(p);
            a->block = scope_add(p, p->tid);
            next(p);
        } else if (p->t == TK_LABEL) {
            ID k = p->tid;
            next(p);
            rparam *r = param_push(&a->kw, &a->nkw);
            r->name = k;
            r->idx = scope_add(p, k);
            if (p->t != TK_COMMA && p->t != close && p->t != TK_NL && !(block && p->t == TK_SEMI) && p->t != TK_PIPE) r->dflt = parse_arg(p);
        } else if (p->t == TK_LPAREN || p->t == TK_LPAREN_ARG || p->t == TK_LPAREN_CALL) {
            next(p);
            rparam *r = after_rest ? param_push(&a->post, &a->npost) : param_push(&a->pre, &a->npre);
            r->idx = -1;
            r->masgn = parse_param_masgn(p);
        } else if (p->t == TK_IDENT) {
            ID id = p->tid;
            next(p);
            int idx = scope_add(p, id);
            if (p->t == TK_ASSIGN) {
                next(p);
                rparam *r = param_push(&a->opt, &a->nopt);
                r->idx = idx;
                r->name = id;
                r->dflt = parse_arg(p);
            } else {
                rparam *r = (after_rest || a->nopt) && (after_rest || 1) && (after_rest || a->nopt) ? param_push(&a->post, &a->npost) : param_push(&a->pre, &a->npre);
                if (!after_rest && !a->nopt) { /* pre */ }
                r->idx = idx;
                r->name = id;
            }
        } else unexpected(p);
        if (p->t != TK_COMMA) break;
        next(p);
        if (block && p->t == TK_PIPE) { a->excessed_comma = 1; break; }
    }
    p->in_args--;
    return a;
}
static rnode *parse_block(parser *p, int brace) {
    /* depois de '{' ou 'do' */
    rnode *it = nn(p, N_ITER);
    scope_push(p, 1);
    int save_loop = p->ctx_loop;
    p->ctx_loop = 2;
    skip_nl(p);
    if (p->t == TK_OROR) { next(p); it->x = calloc(1, sizeof(rargs)); ((rargs *)it->x)->rest = ((rargs *)it->x)->kwrest = ((rargs *)it->x)->block = -1; }
    else if (p->t == TK_PIPE) {
        next(p);
        it->x = parse_params(p, 1, TK_PIPE);
        if (p->t == TK_SEMI) {
            next(p);
            while (p->t == TK_IDENT) { scope_add(p, p->tid); next(p); if (p->t != TK_COMMA) break; next(p); }
        }
        expect(p, TK_PIPE, "'|'");
    }
    rnode *body = brace ? parse_stmts(p) : parse_body_stmt(p);
    if (brace) expect(p, TK_RBRACE, "'}'");
    else expect_kw(p, K_END, "'end'");
    it->a = body;
    it->n = p->sc->n;
    it->v = scope_names(p->sc);
    scope_pop(p);
    p->ctx_loop = save_loop;
    return it;
}
static rnode *parse_lambda(parser *p) {
    /* depois de -> */
    rnode *it = nn(p, N_ITER);
    it->m = ITER_LAMBDA;
    scope_push(p, 1);
    int save_loop = p->ctx_loop;
    p->ctx_loop = 2;
    if (p->t == TK_LPAREN || p->t == TK_LPAREN_ARG || p->t == TK_LPAREN_CALL) {
        next(p);
        it->x = parse_params(p, 0, TK_RPAREN);
        expect(p, TK_RPAREN, "')'");
    } else if (p->t == TK_IDENT || p->t == TK_STAR || p->t == TK_AMPER || p->t == TK_LABEL || p->t == TK_DSTAR) {
        it->x = parse_params(p, 0, TK_LBRACE_BLK);
    }
    rnode *body;
    if (p->t == TK_LBRACE_BLK || p->t == TK_LBRACE) { next(p); body = parse_stmts(p); expect(p, TK_RBRACE, "'}'"); }
    else if (is_kw(p, K_DO)) { next(p); body = parse_body_stmt(p); expect_kw(p, K_END, "'end'"); }
    else unexpected(p);
    it->a = body;
    it->n = p->sc->n;
    it->v = scope_names(p->sc);
    scope_pop(p);
    p->ctx_loop = save_loop;
    rnode *l = nn(p, N_LAMBDA);
    l->a = it;
    return l;
}

/* ------------------------------------------------------------------ construções */
static void then_or_term(parser *p) {
    if (is_kw(p, K_THEN)) { next(p); return; }
    if (p->t == TK_NL || p->t == TK_SEMI) { skip_terms(p); if (is_kw(p, K_THEN)) next(p); return; }
    if (p->t == TK_COLON) { next(p); return; }
    unexpected(p);
}
static rnode *parse_if_rest(parser *p, int unless) {
    rnode *n = nn(p, N_IF);
    n->a = cond_of(p, parse_expr(p));
    then_or_term(p);
    rnode *body = parse_stmts(p);
    if (unless) n->c = body; else n->b = body;
    if (!unless && is_kw(p, K_ELSIF)) {
        next(p);
        n->c = parse_if_rest(p, 0);
        return n;
    }
    if (is_kw(p, K_ELSE)) {
        next(p);
        rnode *e = parse_stmts(p);
        if (unless) n->b = e; else n->c = e;
    }
    expect_kw(p, K_END, "'end'");
    return n;
}
static rnode *parse_body_stmt(parser *p) {
    rnode *body = parse_stmts(p);
    if (!is_kw(p, K_RESCUE) && !is_kw(p, K_ENSURE) && !is_kw(p, K_ELSE)) return body;
    rnode *b = nn(p, N_BEGIN);
    b->a = body;
    int save = p->in_rescue;
    while (is_kw(p, K_RESCUE)) {
        next(p);
        rnode *r = nn(p, N_RESBODY);
        while (p->t != TK_NL && p->t != TK_SEMI && !is_kw(p, K_THEN) && p->t != TK_ARROW) {
            if (p->t == TK_STAR) { next(p); rnode *s = nn(p, N_SPLAT); s->a = parse_arg(p); r->a = append(r->a, s); }
            else r->a = append(r->a, parse_arg(p));
            if (p->t != TK_COMMA) break;
            next(p);
            skip_nl(p);
        }
        if (p->t == TK_ARROW) {
            next(p);
            p->no_asgn++;
            r->b = to_lhs(p, parse_primary(p));
            p->no_asgn--;
        }
        then_or_term(p);
        p->in_rescue = 1;
        r->c = parse_stmts(p);
        p->in_rescue = save;
        b->b = append(b->b, r);
    }
    if (is_kw(p, K_ELSE)) { next(p); b->c = parse_stmts(p); }
    if (is_kw(p, K_ENSURE)) { next(p); b->d = parse_stmts(p); }
    return b;
}
static rnode *parse_cpath(parser *p) {
    rnode *n;
    if (p->t == TK_COLON3) {
        next(p);
        if (p->t != TK_CONST) unexpected(p);
        n = nn(p, N_COLON3);
        n->id = p->tid;
        next(p);
    } else {
        if (p->t != TK_CONST) perr(p, "class/module name must be CONSTANT");
        n = nn(p, N_CONST);
        n->id = p->tid;
        next(p);
    }
    while (p->t == TK_COLON2) {
        next(p);
        if (p->t != TK_CONST) unexpected(p);
        rnode *c = nn(p, N_COLON2);
        c->a = n;
        c->id = p->tid;
        n = c;
        next(p);
    }
    return n;
}
static rnode *scope_node(parser *p, rnode *body, rargs *args) {
    rnode *s = nn(p, N_SCOPE);
    s->a = body;
    s->x = args;
    s->n = p->sc->n;
    s->v = scope_names(p->sc);
    return s;
}
static rnode *parse_def(parser *p) {
    /* depois de def */
    rnode *n = nn(p, N_DEF);
    rnode *singleton = NULL;
    if (is_kw(p, K_SELF) && p->state == S_FNAME) {
        next(p);
        expect(p, TK_DOT, "'.'");
        singleton = nn(p, N_SELF);
    } else if ((p->t == TK_IDENT || p->t == TK_CONST) && p->state == S_FNAME) {
        ID obj = p->tid;
        int t = p->t;
        next(p);
        expect(p, TK_DOT, "'.'");
        if (t == TK_CONST) { singleton = nn(p, N_CONST); singleton->id = obj; }
        else {
            int d;
            int i = lvar_find(p, obj, &d);
            if (i >= 0) singleton = lvar_node(p, obj, i, d);
            else { singleton = nn(p, N_CALL); singleton->id = obj; singleton->n = CF_FCALL | CF_VCALL; }
        }
    }
    ID name;
    if (p->t == TK_IDENT || p->t == TK_CONST || p->t == TK_FID) name = p->tid;
    else if (p->t == TK_KW) name = rb_intern(kwtab[p->kw - 1].s);
    else unexpected(p);
    p->state = S_END;
    next(p);
    if (singleton) { n->type = N_DEFS; n->b = singleton; }
    n->id = name;
    scope_push(p, 0);
    int save_def = p->in_def, save_loop = p->ctx_loop, save_resc = p->in_rescue;
    p->in_def = 1;
    p->ctx_loop = 0;
    p->in_rescue = 0;
    rargs *args;
    if (p->t == TK_LPAREN_CALL || p->t == TK_LPAREN || p->t == TK_LPAREN_ARG) {
        next(p);
        args = parse_params(p, 0, TK_RPAREN);
        expect(p, TK_RPAREN, "')'");
    } else if (p->t == TK_NL || p->t == TK_SEMI) {
        args = parse_params(p, 0, TK_NL);
    } else {
        args = parse_params(p, 0, TK_NL);
    }
    rnode *body = parse_body_stmt(p);
    expect_kw(p, K_END, "'end'");
    n->a = scope_node(p, body, args);
    scope_pop(p);
    p->in_def = save_def;
    p->ctx_loop = save_loop;
    p->in_rescue = save_resc;
    return n;
}
static rnode *parse_class(parser *p, int module) {
    rnode *n;
    if (!module && p->t == TK_OP && p->tid == rb_intern("<<")) {
        next(p);
        n = nn(p, N_SCLASS);
        n->a = parse_expr(p);
        skip_terms(p);
    } else {
        if (p->in_def) perr(p, module ? "module definition in method body" : "class definition in method body");
        n = nn(p, module ? N_MODULE : N_CLASS);
        n->a = parse_cpath(p);
        if (!module && p->t == TK_OP && p->tid == rb_intern("<")) {
            next(p);
            n->b = parse_expr(p);
        }
        skip_terms(p);
    }
    scope_push(p, 0);
    int save_def = p->in_def, save_loop = p->ctx_loop;
    p->in_def = 0;
    p->ctx_loop = 0;
    rnode *body = parse_body_stmt(p);
    expect_kw(p, K_END, "'end'");
    n->c = scope_node(p, body, NULL);
    scope_pop(p);
    p->in_def = save_def;
    p->ctx_loop = save_loop;
    return n;
}
static rnode *parse_case(parser *p) {
    rnode *n = nn(p, N_CASE);
    if (p->t != TK_NL && p->t != TK_SEMI) n->a = parse_expr(p);
    skip_terms(p);
    if (is_kw(p, K_IN)) perr(p, "pattern matching (case/in) is not supported");
    while (is_kw(p, K_WHEN)) {
        next(p);
        rnode *w = nn(p, N_WHEN);
        p->in_args++;
        for (;;) {
            if (p->t == TK_STAR) { next(p); rnode *s = nn(p, N_SPLAT); s->a = parse_arg(p); w->a = append(w->a, s); }
            else w->a = append(w->a, parse_arg(p));
            if (p->t != TK_COMMA) break;
            next(p);
            skip_nl(p);
        }
        p->in_args--;
        then_or_term(p);
        w->b = parse_stmts(p);
        n->b = append(n->b, w);
    }
    if (!n->b) perr(p, "syntax error, unexpected %s, expecting keyword_when", tok_desc(p));
    if (is_kw(p, K_ELSE)) { next(p); n->c = parse_stmts(p); }
    expect_kw(p, K_END, "'end'");
    return n;
}
static rnode *parse_while(parser *p, int until) {
    rnode *n = nn(p, N_WHILE);
    p->no_do++;
    n->a = cond_of(p, parse_expr(p));
    p->no_do--;
    if (is_kw(p, K_DO)) next(p);
    else skip_terms(p);
    int save = p->ctx_loop;
    p->ctx_loop = 1;
    n->b = parse_stmts(p);
    p->ctx_loop = save;
    expect_kw(p, K_END, "'end'");
    n->n = until ? 1 : 0;
    return n;
}
static rnode *parse_for(parser *p) {
    rnode *n = nn(p, N_FOR);
    rnode *first = parse_mlhs_item(p);
    if (p->t == TK_COMMA) {
        rnode *m = nn(p, N_MASGN);
        m->a = first;
        while (p->t == TK_COMMA) { next(p); rnode *x = parse_mlhs_item(p); if (x->type == N_SPLAT) m->b = x; else if (m->b) m->c = append(m->c, x); else m->a = append(m->a, x); }
        first = m;
    }
    n->a = first;
    expect_kw(p, K_IN, "keyword_in");
    p->no_do++;
    n->b = parse_expr(p);
    p->no_do--;
    if (is_kw(p, K_DO)) next(p);
    else skip_terms(p);
    int save = p->ctx_loop;
    p->ctx_loop = 1;
    rnode *it = nn(p, N_ITER);
    it->m = ITER_FOR;
    it->b = first;
    it->a = parse_stmts(p);
    p->ctx_loop = save;
    expect_kw(p, K_END, "'end'");
    n->c = it;
    return n;
}
static rnode *jump_args(parser *p) {
    if (p->t == TK_NL || p->t == TK_SEMI || p->t == TK_EOF || stmts_end(p) || (p->t == TK_KW && (p->kw == K_IF || p->kw == K_UNLESS ||
        p->kw == K_WHILE || p->kw == K_UNTIL || p->kw == K_AND || p->kw == K_OR || p->kw == K_RESCUE)) || p->t == TK_RBRACE)
        return NULL;
    p->in_args++;
    rnode *list = NULL;
    int splat = 0;
    for (;;) {
        rnode *x;
        if (p->t == TK_STAR) { next(p); x = nn(p, N_SPLAT); x->a = parse_arg(p); splat = 1; }
        else x = parse_arg(p);
        list = append(list, x);
        if (p->t != TK_COMMA) break;
        next(p);
    }
    p->in_args--;
    if (!list->next && !splat) return list;
    rnode *a = nn(p, N_ARRAY);
    a->a = list;
    return a;
}
static rnode *hash_literal(parser *p) {
    /* depois de '{' */
    rnode *h = nn(p, N_HASH);
    p->in_args++;
    int nodo = p->no_do;
    p->no_do = 0;
    skip_nl(p);
    while (p->t != TK_RBRACE) {
        if (p->t == TK_DSTAR) {
            next(p);
            rnode *d = nn(p, N_DSPLAT);
            d->a = parse_arg(p);
            h->a = append(h->a, d);
        } else if (p->t == TK_LABEL) {
            ID k = p->tid;
            next(p);
            skip_nl(p);
            h->a = append(h->a, lit(p, rb_id2sym(k)));
            h->a = append(h->a, parse_arg(p));
        } else if (p->t == TK_STRLABEL) {
            rnode *k = p->tn;
            next(p);
            skip_nl(p);
            if (k->type == N_STR) k = lit(p, rb_str_intern(k->v)); else k->type = N_DSYM;
            h->a = append(h->a, k);
            h->a = append(h->a, parse_arg(p));
        } else {
            rnode *k = parse_arg(p);
            skip_nl(p);
            expect(p, TK_ARROW, "=>");
            skip_nl(p);
            h->a = append(h->a, k);
            h->a = append(h->a, parse_arg(p));
        }
        skip_nl(p);
        if (p->t != TK_COMMA) break;
        next(p);
        skip_nl(p);
    }
    p->no_do = nodo;
    p->in_args--;
    expect(p, TK_RBRACE, "'}'");
    return h;
}
static rnode *array_literal(parser *p) {
    rnode *a = nn(p, N_ARRAY);
    p->in_args++;
    int nodo = p->no_do;
    p->no_do = 0;
    skip_nl(p);
    rnode *hash = NULL;
    while (p->t != TK_RBRACK) {
        int sb = 0;
        rnode *x = parse_one_arg(p, &hash, &sb);
        if (x) {
            if (x->type == N_BLOCK_PASS) perr(p, "block argument should not be given");
            a->a = append(a->a, x);
        }
        skip_nl(p);
        if (p->t != TK_COMMA) break;
        next(p);
        skip_nl(p);
    }
    if (hash) { hash->n = 0; a->a = append(a->a, hash); }
    p->no_do = nodo;
    p->in_args--;
    expect(p, TK_RBRACK, "']'");
    return a;
}
static rnode *str_concat(parser *p, rnode *a) {
    /* "a" "b" */
    while (p->t == TK_STR && p->tn) {
        rnode *b = p->tn;
        next(p);
        if (a->type == N_STR && b->type == N_STR) {
            VALUE s = rb_str_dup(a->v);
            rb_str_append(s, b->v);
            RBASIC(s)->flags |= FL_FREEZE;
            rnode *n = nn(p, N_STR);
            n->v = keep(s);
            n->n = p->frozen;
            a = n;
            continue;
        }
        rnode *d = nn(p, N_DSTR);
        d->a = a->type == N_DSTR ? a->a : a;
        if (a->type != N_DSTR) a->next = NULL;
        d->a = append(d->a, b->type == N_DSTR ? b->a : b);
        a = d;
    }
    return a;
}
static rnode *parse_primary0(parser *p) {
    rnode *n;
    switch (p->t) {
    case TK_INT: case TK_FLOAT: n = lit(p, p->tv); next(p); return n;
    case TK_SYM: n = lit(p, p->tv); next(p); return n;
    case TK_DSYM: n = p->tn; next(p); return n;
    case TK_STR: n = p->tn; next(p); return str_concat(p, n);
    case TK_XSTR: n = p->tn; next(p); return n;
    case TK_REGEX: n = p->tn; next(p); return n;
    case TK_WORDS: n = p->tn; next(p); return n;
    case TK_IVAR: n = nn(p, N_IVAR); n->id = p->tid; next(p); return n;
    case TK_GVAR: n = nn(p, N_GVAR); n->id = p->tid; next(p); return n;
    case TK_CVAR: n = nn(p, N_CVAR); n->id = p->tid; next(p); return n;
    case TK_NTHREF: n = nn(p, N_NTH_REF); n->n = p->ti; next(p); return n;
    case TK_BACKREF: n = nn(p, N_BACK_REF); n->n = p->ti; next(p); return n;
    case TK_LBRACK: next(p); return array_literal(p);
    case TK_LBRACE: next(p); return hash_literal(p);
    case TK_LBRACE_BLK: next(p); return hash_literal(p);
    case TK_LAMBDA: next(p); return parse_lambda(p);
    case TK_COLON3: {
        next(p);
        if (p->t == TK_CONST) { n = nn(p, N_COLON3); n->id = p->tid; next(p); return n; }
        if (p->t == TK_IDENT || p->t == TK_FID) {
            n = nn(p, N_CALL);
            n->a = nn(p, N_CONST);
            n->a->type = N_COLON3;
            n->a->id = rb_intern("Object");
            n->id = p->tid;
            next(p);
            return finish_call(p, n, 1);
        }
        unexpected(p);
    }
    case TK_LPAREN: case TK_LPAREN_ARG: case TK_LPAREN_CALL: {
        next(p);
        int st = p->tern_paren;
        p->tern_paren = -1;
        if (p->t == TK_RPAREN) { next(p); p->tern_paren = st; return nn(p, N_NIL); }
        int save_args = p->in_args;
        p->in_args = 0;
        rnode *list = NULL;
        skip_terms(p);
        while (p->t != TK_RPAREN) {
            list = append(list, parse_stmt(p));
            skip_terms(p);
            if (p->t == TK_EOF) unexpected(p);
        }
        p->in_args = save_args;
        next(p);
        p->tern_paren = st;
        n = seq(p, list);
        if (n->type != N_SEQ) { rnode *s = nn(p, N_SEQ); s->a = n; n = s; }
        return n;
    }
    case TK_IDENT: {
        ID id = p->tid;
        int d;
        int i = lvar_find(p, id, &d);
        if (i >= 0 && !(p->t == TK_IDENT && 0)) {
            next(p);
            if (p->t == TK_LPAREN_CALL) {
                n = nn(p, N_CALL);
                n->id = id;
                n->n = CF_FCALL;
                return finish_call(p, n, 0);
            }
            return lvar_node(p, id, i, d);
        }
        next(p);
        n = nn(p, N_CALL);
        n->id = id;
        n->n = CF_FCALL | CF_VCALL;
        return finish_call(p, n, 1);
    }
    case TK_FID: {
        n = nn(p, N_CALL);
        n->id = p->tid;
        n->n = CF_FCALL;
        next(p);
        return finish_call(p, n, 1);
    }
    case TK_CONST: {
        ID id = p->tid;
        next(p);
        if (p->t == TK_LPAREN_CALL) {
            n = nn(p, N_CALL);
            n->id = id;
            n->n = CF_FCALL;
            return finish_call(p, n, 0);
        }
        if (p->space && (p->t == TK_STR || p->t == TK_INT || p->t == TK_FLOAT || p->t == TK_SYM || p->t == TK_DSYM || p->t == TK_IVAR) && p->no_asgn == 0) {
            n = nn(p, N_CALL);
            n->id = id;
            n->n = CF_FCALL;
            return finish_call(p, n, 1);
        }
        n = nn(p, N_CONST);
        n->id = id;
        return n;
    }
    case TK_KW:
        switch (p->kw) {
        case K_NIL: next(p); return nn(p, N_NIL);
        case K_TRUE: next(p); return nn(p, N_TRUE);
        case K_FALSE: next(p); return nn(p, N_FALSE);
        case K_SELF: next(p); return nn(p, N_SELF);
        case K_FILE: { VALUE s = rb_str_new_cstr(p->file); RBASIC(s)->flags |= FL_FREEZE; n = nn(p, N_STR); n->v = keep(s); next(p); return n; }
        case K_LINE: n = lit(p, INT2FIX(p->tline)); next(p); return n;
        case K_ENCODING: n = nn(p, N_ENCODING); next(p); return n;
        case K_IF: next(p); return parse_if_rest(p, 0);
        case K_UNLESS: next(p); return parse_if_rest(p, 1);
        case K_WHILE: next(p); return parse_while(p, 0);
        case K_UNTIL: next(p); return parse_while(p, 1);
        case K_CASE: next(p); return parse_case(p);
        case K_FOR: next(p); return parse_for(p);
        case K_DEF: next(p); return parse_def(p);
        case K_CLASS: next(p); return parse_class(p, 0);
        case K_MODULE: next(p); return parse_class(p, 1);
        case K_BEGIN: {
            next(p);
            rnode *b = parse_body_stmt(p);
            expect_kw(p, K_END, "'end'");
            if (b->type != N_BEGIN) { rnode *x = nn(p, N_BEGIN); x->a = b; b = x; }
            return b;
        }
        case K_RETURN: next(p); n = nn(p, N_RETURN); n->a = jump_args(p); return n;
        case K_BREAK: case K_NEXT: {
            int t = p->kw == K_BREAK ? N_BREAK : N_NEXT;
            if (!p->ctx_loop && !(t == N_NEXT && 0)) perr(p, "Invalid %s", t == N_BREAK ? "break" : "next");
            next(p);
            n = nn(p, t);
            n->n = p->ctx_loop;
            n->a = jump_args(p);
            return n;
        }
        case K_REDO: if (!p->ctx_loop) perr(p, "Invalid redo"); next(p); n = nn(p, N_REDO); n->n = p->ctx_loop; return n;
        case K_RETRY: if (!p->in_rescue) perr(p, "Invalid retry"); next(p); return nn(p, N_RETRY);
        case K_YIELD: {
            next(p);
            n = nn(p, N_YIELD);
            if (p->t == TK_LPAREN_CALL) { next(p); n->b = parse_call_args_paren(p, TK_RPAREN); }
            else if (can_start_arg(p) && p->t != TK_LBRACK) n->b = parse_command_args(p);
            else if (p->t == TK_LBRACK && p->space) n->b = parse_command_args(p);
            return n;
        }
        case K_SUPER: {
            next(p);
            if (p->t == TK_LPAREN_CALL) { n = nn(p, N_SUPER); next(p); n->b = parse_call_args_paren(p, TK_RPAREN); }
            else if (can_start_arg(p)) { n = nn(p, N_SUPER); n->b = parse_command_args(p); }
            else n = nn(p, N_ZSUPER);
            attach_block(p, n);
            return n;
        }
        case K_DEFINED: return parse_arg(p);
        case K_NOT: {
            next(p);
            n = nn(p, N_NOT);
            if (p->t == TK_LPAREN_CALL || p->t == TK_LPAREN || p->t == TK_LPAREN_ARG) {
                next(p);
                if (p->t == TK_RPAREN) { next(p); n->a = nn(p, N_NIL); return n; }
                n->a = parse_expr(p);
                expect(p, TK_RPAREN, "')'");
            } else n->a = parse_expr(p);
            return n;
        }
        case K_UBEGIN: case K_UEND: case K_ALIAS: case K_UNDEF:
            return parse_stmt(p);
        }
        break;
    case TK_DOT2: case TK_DOT3:
        perr(p, "syntax error, unexpected %s", p->t == TK_DOT2 ? ".." : "...");
    }
    unexpected(p);
}
static rnode *parse_primary(parser *p) {
    rnode *n = parse_primary0(p);
    for (;;) {
        if (p->t == TK_NL && next_nonspace_is_dot(p)) { next(p); continue; }
        if (p->t == TK_DOT || p->t == TK_ANDDOT) {
            int safe = p->t == TK_ANDDOT;
            next(p);
            skip_nl(p);
            rnode *c = nn(p, N_CALL);
            c->a = n;
            c->n = safe ? CF_SAFE : 0;
            if (p->t == TK_LPAREN_CALL || p->t == TK_LPAREN) {
                c->id = rb_intern("call");
                next(p);
                c->b = parse_call_args_paren(p, TK_RPAREN);
                attach_block(p, c);
                n = c;
                continue;
            }
            if (p->t == TK_IDENT || p->t == TK_CONST || p->t == TK_FID) c->id = p->tid;
            else if (p->t == TK_KW) c->id = rb_intern(kwtab[p->kw - 1].s);
            else unexpected(p);
            next(p);
            if (n->type == N_SELF) c->n |= CF_SELF;
            n = finish_call(p, c, 1);
            continue;
        }
        if (p->t == TK_COLON2) {
            next(p);
            if (p->t == TK_CONST) {
                ID id = p->tid;
                next(p);
                if (p->t == TK_LPAREN_CALL) {
                    rnode *c = nn(p, N_CALL);
                    c->a = n;
                    c->id = id;
                    n = finish_call(p, c, 0);
                    continue;
                }
                rnode *c = nn(p, N_COLON2);
                c->a = n;
                c->id = id;
                n = c;
                continue;
            }
            rnode *c = nn(p, N_CALL);
            c->a = n;
            if (p->t == TK_IDENT || p->t == TK_FID) c->id = p->tid;
            else if (p->t == TK_KW) c->id = rb_intern(kwtab[p->kw - 1].s);
            else unexpected(p);
            next(p);
            n = finish_call(p, c, 1);
            continue;
        }
        if (p->t == TK_LBRACK_IDX) {
            next(p);
            rnode *c = nn(p, N_CALL);
            c->a = n;
            c->id = rb_intern("[]");
            c->b = parse_call_args_paren(p, TK_RBRACK);
            n = c;
            attach_block(p, n);
            continue;
        }
        break;
    }
    return maybe_assign(p, n);
}

/* ------------------------------------------------------------------ entrada */
static void parser_init(parser *p, const char *src, long len, const char *file, int line) {
    memset(p, 0, sizeof *p);
    p->src = p->p = src;
    p->e = src + len;
    p->file = file;
    p->line = line;
    p->state = S_BEG;
    p->tern_paren = -1;
}
static rnode *parse_sub(parser *p, const char *s, const char *e, int line) {
    parser q;
    parser_init(&q, s, (long)(e - s), p->file, line > 0 ? line : p->line);
    q.parent = p;
    q.sc = p->sc;
    q.in_def = p->in_def;
    q.ctx_loop = p->ctx_loop;
    q.in_rescue = p->in_rescue;
    q.frozen = p->frozen;
    next(&q);
    rnode *body = parse_stmts(&q);
    if (q.t != TK_EOF) unexpected(&q);
    return body;
}
struct rnode *rb13_parse_scoped(const char *src, long len, const char *file, int line, VALUE env_names, VALUE *err) {
    parser p;
    rb13_jmpbuf jb;
    parser_init(&p, src, len, rb13_strdup(file ? file : "-"), line > 0 ? line : 1);
    p.jb = &jb;
    p.err = Qnil;
    /* escopos já existentes (eval com binding): do mais externo para o mais interno */
    if (!NIL_P(env_names)) {
        for (long i = RARRAY_LEN(env_names) - 1; i >= 0; i--) {
            VALUE names = RARRAY_PTR(env_names)[i];
            scope_push(&p, 1);
            for (long j = 0; j < RARRAY_LEN(names); j++) scope_add(&p, rb_sym2id(RARRAY_PTR(names)[j]));
        }
        p.in_def = 1;
        p.ctx_loop = 0;
    }
    scope_push(&p, !NIL_P(env_names));
    /* um eval dentro de bloco pode usar break/next do bloco: o avaliador confere em tempo de execução */
    volatile int failed = 0;
    rnode *volatile body = NULL;
    if (_setjmp(jb) == 0) {
        next(&p);
        body = parse_stmts(&p);
        if (p.t != TK_EOF) unexpected(&p);
    } else failed = 1;
    if (failed) {
        if (err) *err = rb_exc_new_str(rb_eSyntaxError, p.err);
        return NULL;
    }
    rnode *s = scope_node(&p, body, NULL);
    s->m = p.frozen;
    return s;
}
struct rnode *rb13_parse(const char *src, long len, const char *file, int line, VALUE *err) {
    return rb13_parse_scoped(src, len, file, line, Qnil, err);
}
