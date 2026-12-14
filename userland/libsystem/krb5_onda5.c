/*
 * mOS libSystem — Kerberos.framework, parte 1: com_err (tabelas de erro, error_message, ganchos), profile (o leitor e
 * gravador do krb5.conf), o contexto do krb5, principais (parse/unparse com escapes e flags, build, cópia, comparação),
 * cópia e liberação das estruturas públicas, tempo e as conversões de texto (enctype, cksumtype, salttype, deltat,
 * timestamp), reinos (default_realm, domain_realm, appdefaults) e nomes locais (aname_to_localname, kuserok).
 * Comportamento do krb5 do MIT que o Kerberos.framework expõe; os textos de erro vêm de krb5_onda5_msgs.inc.
 * Cache de credenciais e keytab: krb5_onda5_cc.c; criptografia: krb5_onda5_crypto.c; KDC e KerberosLogin: krb5_onda5_net.c.
 */
#include "krb5_onda5.h"

int snprintf(char *b, size_t n, const char *fmt, ...);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
long time(long *t);
struct tm_ { int sec, min, hour, mday, mon, year, wday, yday, isdst; long gmtoff; char *zone; };
struct tm_ *localtime_r(const long *t, struct tm_ *out);
long mktime(struct tm_ *tm);
size_t strftime(char *s, size_t max, const char *fmt, const struct tm_ *tm);
char *strptime(const char *s, const char *fmt, struct tm_ *tm);
typedef struct { long sec; int usec; } k5_tv;
int gettimeofday(k5_tv *tv, void *tz);
int gethostname(char *name, size_t n);
unsigned getuid(void);
int access(const char *p, int mode);
int strcasecmp(const char *a, const char *b);
char *strerror(int e);
char *strrchr(const char *s, int c);
#include "krb5_onda5_msgs.inc"

#define O_RDONLY_ 0
#define O_WRONLY_ 1
#define O_CREAT_ 0x200
#define O_TRUNC_ 0x400
#define ENOENT_ 2
#define ENOMEM_ 12
#define EINVAL_ 22
#define EACCES_ 13

char *k5_strndup(const char *s, size_t n) {
    char *r = malloc(n + 1);
    if (!r) return 0;
    memcpy(r, s, n);
    r[n] = 0;
    return r;
}

/* ===================================================================================================== com_err */
struct error_table { const char *const *messages; i32 base; i32 count; };
typedef void (*com_err_handler_t)(const char *whoami, long code, const char *format, va_list args);
static const struct error_table et_krb5 = {k5_msgs_krb5, -1765328384, (i32)(sizeof k5_msgs_krb5 / sizeof *k5_msgs_krb5)};
static const struct error_table et_asn1 = {k5_msgs_asn1, 1859794432, (i32)(sizeof k5_msgs_asn1 / sizeof *k5_msgs_asn1)};
static const struct error_table et_k524 = {k5_msgs_k524, -1750206208, (i32)(sizeof k5_msgs_k524 / sizeof *k5_msgs_k524)};
static const struct error_table et_prof = {k5_msgs_prof, -1429577728, (i32)(sizeof k5_msgs_prof / sizeof *k5_msgs_prof)};
#define K5_MAX_TABLES 64
static const struct error_table *g_tables[K5_MAX_TABLES];
static int g_ntables, g_tables_ready;
static void tables_init(void) {
    if (g_tables_ready) return;
    g_tables_ready = 1;
    g_tables[g_ntables++] = &et_krb5; g_tables[g_ntables++] = &et_asn1;
    g_tables[g_ntables++] = &et_k524; g_tables[g_ntables++] = &et_prof;
}
long add_error_table(const struct error_table *et) {
    tables_init();
    if (!et) return EINVAL_;
    for (int i = 0; i < g_ntables; i++) if (g_tables[i] == et) return 0;
    if (g_ntables >= K5_MAX_TABLES) return ENOMEM_;
    g_tables[g_ntables++] = et;
    return 0;
}
long remove_error_table(const struct error_table *et) {
    tables_init();
    for (int i = 0; i < g_ntables; i++)
        if (g_tables[i] == et) { for (int j = i; j + 1 < g_ntables; j++) g_tables[j] = g_tables[j + 1]; g_ntables--; return 0; }
    return ENOENT_;
}
/* as tabelas embutidas já entram na primeira chamada; registrar de novo não duplica */
void initialize_krb5_error_table(void) { add_error_table(&et_krb5); }
void initialize_asn1_error_table(void) { add_error_table(&et_asn1); }
void initialize_k524_error_table(void) { add_error_table(&et_k524); }
void initialize_prof_error_table(void) { add_error_table(&et_prof); }

const char *error_message(long code) {
    static char buf[64];
    tables_init();
    for (int i = g_ntables - 1; i >= 0; i--) {
        const struct error_table *t = g_tables[i];
        long off = code - (long)t->base;
        if (off >= 0 && off < t->count && t->messages[off]) return t->messages[off];
    }
    if (code > 0 && code < 256) return strerror((int)code);              /* códigos de errno */
    snprintf(buf, sizeof buf, "Unknown error %ld", code);
    return buf;
}

long write(int fd, const void *b, unsigned long n);
static void default_com_err(const char *whoami, long code, const char *fmt, va_list ap) {
    char b[1024];
    int n = 0;
    if (whoami) n = snprintf(b, sizeof b, "%s: ", whoami);
    if (code && n < (int)sizeof b) n += snprintf(b + n, sizeof b - (size_t)n, "%s ", error_message(code));
    if (fmt && n < (int)sizeof b) n += vsnprintf(b + n, sizeof b - (size_t)n, fmt, ap);
    size_t l = strlen(b);
    if (l + 1 < sizeof b) { b[l++] = '\n'; b[l] = 0; }
    long w = write(2, b, l);
    (void)w;
}
static com_err_handler_t g_hook;
com_err_handler_t set_com_err_hook(com_err_handler_t h) { com_err_handler_t old = g_hook; g_hook = h; return old; }
com_err_handler_t reset_com_err_hook(void) { com_err_handler_t old = g_hook; g_hook = 0; return old; }
void com_err_va(const char *whoami, long code, const char *fmt, va_list ap) {
    if (g_hook) g_hook(whoami, code, fmt, ap);
    else default_com_err(whoami, code, fmt, ap);
}
void com_err(const char *whoami, long code, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); com_err_va(whoami, code, fmt, ap); va_end(ap);
}

/* ===================================================================================================== profile */
enum { PROF_NO_SECTION = -1429577726, PROF_NO_RELATION = -1429577725, PROF_ADD_NOT_SECTION = -1429577724,
       PROF_MAGIC_ITERATOR = -1429577719, PROF_SET_SECTION_VALUE = -1429577718, PROF_EINVAL = -1429577717,
       PROF_READ_ONLY = -1429577716, PROF_SECTION_NOTOP = -1429577715, PROF_SECTION_SYNTAX = -1429577714,
       PROF_RELATION_SYNTAX = -1429577713, PROF_EXTRA_CBRACE = -1429577712, PROF_MISSING_OBRACE = -1429577711,
       PROF_MAGIC_PROFILE = -1429577710, PROF_NO_PROFILE = -1429577704, PROF_FAIL_OPEN = -1429577702,
       PROF_EXISTS = -1429577701, PROF_BAD_BOOLEAN = -1429577700, PROF_BAD_INTEGER = -1429577699 };
#define PROF_MAGIC 0xAACA6012u
typedef struct pnode { char *name, *value; struct pnode *child, *next, *parent; int final; } pnode;
struct k5_prof { u32 magic; int nfiles; char **files; pnode **roots; int dirty; u32 gen; };
static u32 g_prof_gen;
void profile_configuration_updated(void) { g_prof_gen++; }   /* os perfis abertos releem os arquivos na próxima consulta */

static pnode *pn_new(pnode *parent, const char *name, const char *value) {
    pnode *n = calloc(1, sizeof *n);
    if (!n) return 0;
    n->name = name ? strdup(name) : 0;
    n->value = value ? strdup(value) : 0;
    n->parent = parent;
    if (parent) { pnode **pp = &parent->child; while (*pp) pp = &(*pp)->next; *pp = n; }
    return n;
}
static void pn_free(pnode *n) {
    while (n) { pnode *nx = n->next; pn_free(n->child); free(n->name); free(n->value); free(n); n = nx; }
}
static void pn_unlink(pnode *n) {
    if (!n->parent) return;
    for (pnode **pp = &n->parent->child; *pp; pp = &(*pp)->next) if (*pp == n) { *pp = n->next; break; }
    n->next = 0;
    pn_free(n);
}

static char *read_all(const char *path, long *len) {
    int fd = open(path, O_RDONLY_);
    if (fd < 0) return 0;
    size_t cap = 4096, n = 0;
    char *b = malloc(cap + 1);
    for (;;) {
        if (!b) { close(fd); return 0; }
        long r = read(fd, b + n, cap - n);
        if (r <= 0) break;
        n += (size_t)r;
        if (n == cap) { cap *= 2; b = realloc(b, cap + 1); }
    }
    close(fd);
    b[n] = 0;
    if (len) *len = (long)n;
    return b;
}
static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r')) s[--n] = 0;
    return s;
}
static void unquote(char *s) {
    size_t n = strlen(s);
    if (n < 2 || s[0] != '"' || s[n - 1] != '"') return;
    char *o = s;
    for (size_t i = 1; i + 1 < n; i++) {
        if (s[i] == '\\' && i + 2 < n) {
            char c = s[++i];
            *o++ = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'b' ? '\b' : c;
        } else *o++ = s[i];
    }
    *o = 0;
}
static long prof_parse(const char *text, pnode **out) {
    pnode *root = pn_new(0, 0, 0), *sect = 0, *cur = 0;
    if (!root) return ENOMEM_;
    char *copy = strdup(text), *p = copy;
    long rc = 0;
    while (p && *p) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = 0;
        char *ln = trim(p);
        p = nl ? nl + 1 : 0;
        if (!*ln || *ln == '#' || *ln == ';') continue;
        if (*ln == '[') {
            if (cur != sect) { rc = PROF_SECTION_NOTOP; break; }
            char *e = strchr(ln, ']');
            if (!e) { rc = PROF_SECTION_SYNTAX; break; }
            *e = 0;
            char *nm = trim(ln + 1);
            sect = 0;
            for (pnode *c = root->child; c; c = c->next) if (!c->value && c->name && !strcmp(c->name, nm)) sect = c;
            if (!sect) sect = pn_new(root, nm, 0);
            if (e[1] == '*') sect->final = 1;
            cur = sect;
            continue;
        }
        if (*ln == '}') {
            if (!cur || cur == sect) { rc = PROF_EXTRA_CBRACE; break; }
            if (ln[1] == '*') cur->final = 1;
            cur = cur->parent;
            continue;
        }
        if (!cur) { rc = PROF_RELATION_SYNTAX; break; }
        char *eq = strchr(ln, '=');
        if (!eq) { rc = PROF_RELATION_SYNTAX; break; }
        *eq = 0;
        char *tag = trim(ln), *val = trim(eq + 1);
        int final = 0;
        size_t tl = strlen(tag);
        if (tl && tag[tl - 1] == '*') { tag[--tl] = 0; tag = trim(tag); final = 1; }
        if (!*tag) { rc = PROF_RELATION_SYNTAX; break; }
        if (!strcmp(val, "{")) { cur = pn_new(cur, tag, 0); if (cur) cur->final = final; continue; }
        unquote(val);
        pnode *r = pn_new(cur, tag, val);
        if (r) r->final = final;
    }
    if (!rc && cur && cur != sect) rc = PROF_MISSING_OBRACE;
    free(copy);
    if (rc) { pn_free(root); return rc; }
    *out = root;
    return 0;
}
static long prof_load(struct k5_prof *pr) {
    for (int i = 0; i < pr->nfiles; i++) {
        pn_free(pr->roots[i]);
        pr->roots[i] = 0;
        char *t = read_all(pr->files[i], 0);
        if (!t) { pr->roots[i] = pn_new(0, 0, 0); continue; }
        long rc = prof_parse(t, &pr->roots[i]);
        free(t);
        if (rc) return rc;
    }
    pr->gen = g_prof_gen;
    return 0;
}
static void prof_refresh(struct k5_prof *pr) { if (pr && pr->gen != g_prof_gen && !pr->dirty) prof_load(pr); }

long profile_init(const char *const *files, profile_t *ret) {
    if (!ret) return PROF_EINVAL;
    *ret = 0;
    struct k5_prof *pr = calloc(1, sizeof *pr);
    if (!pr) return ENOMEM_;
    pr->magic = PROF_MAGIC;
    int n = 0, found = 0;
    while (files && files[n]) n++;
    pr->files = calloc((size_t)n + 1, sizeof(char *));
    pr->roots = calloc((size_t)n + 1, sizeof(pnode *));
    for (int i = 0; i < n; i++) {
        const char *f = files[i];
        if (f[0] == '~' && f[1] == '/') {                           /* ~/ = $HOME */
            const char *h = getenv("HOME");
            char b[1024];
            snprintf(b, sizeof b, "%s%s", h ? h : "", f + 1);
            if (access(b, 4) == 0) { pr->files[pr->nfiles++] = strdup(b); found++; }
        } else if (access(f, 4) == 0) { pr->files[pr->nfiles++] = strdup(f); found++; }
    }
    if (n && !found) { free(pr->files); free(pr->roots); free(pr); return ENOENT_; }
    long rc = prof_load(pr);
    if (rc) { free(pr->files); free(pr->roots); free(pr); return rc; }
    *ret = pr;
    return 0;
}
long profile_init_path(const char *filelist, profile_t *ret) {
    if (!filelist) return PROF_EINVAL;
    char *copy = strdup(filelist), *v[64];
    int n = 0;
    for (char *s = copy, *e; s && n < 63; s = e ? e + 1 : 0) { e = strchr(s, ':'); if (e) *e = 0; if (*s) v[n++] = s; }
    v[n] = 0;
    long rc = profile_init((const char *const *)v, ret);
    free(copy);
    return rc;
}
static void prof_dump(pnode *n, int depth, char **buf, size_t *len, size_t *cap) {
    for (; n; n = n->next) {
        char line[2048];
        int k = 0;
        if (depth == 0) k = snprintf(line, sizeof line, "[%s]%s\n", n->name, n->final ? "*" : "");
        else {
            k = snprintf(line, sizeof line, "%*s", (depth - 1) * 8, "");
            if (n->value) k += snprintf(line + k, sizeof line - (size_t)k, "%s%s = %s\n", n->name, n->final ? "*" : "", n->value);
            else k += snprintf(line + k, sizeof line - (size_t)k, "%s = {\n", n->name);
        }
        if (k < 0) k = 0;
        if ((size_t)k >= sizeof line) k = sizeof line - 1;
        while (*len + (size_t)k + 64 > *cap) { *cap = *cap * 2 + 256; *buf = realloc(*buf, *cap); }
        memcpy(*buf + *len, line, (size_t)k); *len += (size_t)k;
        if (!n->value) {
            prof_dump(n->child, depth + 1, buf, len, cap);
            if (depth > 0) {
                k = snprintf(line, sizeof line, "%*s}%s\n", (depth - 1) * 8, "", n->final ? "*" : "");
                memcpy(*buf + *len, line, (size_t)k); *len += (size_t)k;
            } else { (*buf)[(*len)++] = '\n'; }
        }
        (*buf)[*len] = 0;
    }
}
static char *prof_text(struct k5_prof *pr) {
    size_t len = 0, cap = 256;
    char *b = malloc(cap);
    if (!b) return 0;
    b[0] = 0;
    if (pr->nfiles && pr->roots[0]) prof_dump(pr->roots[0]->child, 0, &b, &len, &cap);
    return b;
}
long profile_flush_to_buffer(profile_t pr, char **bufp) {
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    if (!bufp) return PROF_EINVAL;
    *bufp = prof_text(pr);
    return *bufp ? 0 : ENOMEM_;
}
void profile_free_buffer(profile_t pr, char *buf) { (void)pr; free(buf); }
static long write_file(const char *path, const char *text) {
    int fd = open(path, O_WRONLY_ | O_CREAT_ | O_TRUNC_, 0644);
    if (fd < 0) return EACCES_;
    size_t n = strlen(text);
    long w = write(fd, text, n);
    close(fd);
    return w == (long)n ? 0 : EACCES_;
}
long profile_flush_to_file(profile_t pr, const char *outfile) {
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    if (!outfile) return PROF_EINVAL;
    char *t = prof_text(pr);
    if (!t) return ENOMEM_;
    long rc = write_file(outfile, t);
    free(t);
    return rc;
}
long profile_flush(profile_t pr) {
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    if (!pr->dirty) return 0;
    if (!pr->nfiles) return PROF_NO_PROFILE;
    long rc = profile_flush_to_file(pr, pr->files[0]);
    if (!rc) { pr->dirty = 0; profile_configuration_updated(); pr->gen = g_prof_gen; }
    return rc;
}
void profile_abandon(profile_t pr) {
    if (!pr || pr->magic != PROF_MAGIC) return;
    for (int i = 0; i < pr->nfiles; i++) { pn_free(pr->roots[i]); free(pr->files[i]); }
    free(pr->roots); free(pr->files);
    pr->magic = 0;
    free(pr);
}
void profile_release(profile_t pr) { if (pr && pr->magic == PROF_MAGIC && pr->dirty) profile_flush(pr); profile_abandon(pr); }
long profile_is_writable(profile_t pr, int *w) {
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    if (!w) return PROF_EINVAL;
    *w = pr->nfiles > 0 && access(pr->files[0], 2) == 0;
    return 0;
}
long profile_is_modified(profile_t pr, int *m) {
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    if (!m) return PROF_EINVAL;
    *m = pr->dirty;
    return 0;
}
void profile_free_list(char **list) { if (!list) return; for (char **p = list; *p; p++) free(*p); free(list); }
void profile_release_string(char *s) { free(s); }

/* lista de nós que casam com o caminho names (todos os arquivos, na ordem) */
typedef struct { pnode **v; int n, cap; } nlist;
static void nl_add(nlist *l, pnode *n) {
    if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 8; l->v = realloc(l->v, (size_t)l->cap * sizeof *l->v); }
    l->v[l->n++] = n;
}
static void match(pnode *n, const char *const *names, int depth, int want, nlist *out) {
    for (pnode *c = n->child; c; c = c->next) {
        if (!c->name || strcmp(c->name, names[depth])) continue;
        if (depth + 1 == want) nl_add(out, c);
        else if (!c->value) match(c, names, depth + 1, want, out);
    }
}
static int count_names(const char *const *names) { int n = 0; while (names && names[n]) n++; return n; }
static void query(struct k5_prof *pr, const char *const *names, int depth, nlist *out) {
    prof_refresh(pr);
    for (int i = 0; i < pr->nfiles; i++) {
        int before = out->n;
        if (pr->roots[i]) match(pr->roots[i], names, 0, depth, out);
        /* um nó final ("*") encerra a busca nos arquivos seguintes */
        for (int k = before; k < out->n; k++) if (out->v[k]->final || (out->v[k]->parent && out->v[k]->parent->final)) return;
    }
}
static char **list_new(void) { return calloc(1, sizeof(char *)); }
static int list_add(char ***l, int *n, const char *s) {
    char **nl = realloc(*l, (size_t)(*n + 2) * sizeof(char *));
    if (!nl) return ENOMEM_;
    *l = nl;
    nl[(*n)++] = strdup(s);
    nl[*n] = 0;
    return 0;
}
long profile_get_values(profile_t pr, const char *const *names, char ***ret) {
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    if (!names || !names[0] || !ret) return PROF_EINVAL;
    nlist l = {0};
    query(pr, names, count_names(names), &l);
    char **v = list_new();
    int n = 0;
    for (int i = 0; i < l.n; i++) if (l.v[i]->value) list_add(&v, &n, l.v[i]->value);
    free(l.v);
    if (!n) { free(v); *ret = 0; return PROF_NO_RELATION; }
    *ret = v;
    return 0;
}
static const char *first_value(profile_t pr, const char *a, const char *b, const char *c) {
    if (!pr || pr->magic != PROF_MAGIC || !a) return 0;
    const char *names[4] = {a, b, b ? c : 0, 0};
    nlist l = {0};
    query(pr, names, count_names(names), &l);
    const char *r = 0;
    for (int i = 0; i < l.n && !r; i++) r = l.v[i]->value;
    free(l.v);
    return r;
}
long profile_get_string(profile_t pr, const char *name, const char *sub, const char *subsub, const char *def, char **ret) {
    if (!ret) return PROF_EINVAL;
    const char *v = first_value(pr, name, sub, subsub);
    if (!v) v = def;
    *ret = v ? strdup(v) : 0;
    return 0;
}
long profile_get_integer(profile_t pr, const char *name, const char *sub, const char *subsub, int def, int *ret) {
    if (!ret) return PROF_EINVAL;
    *ret = def;
    const char *v = first_value(pr, name, sub, subsub);
    if (!v) return 0;
    if (!*v) return PROF_BAD_INTEGER;
    char *e;
    long x = strtol(v, &e, 0);
    while (*e == ' ' || *e == '\t') e++;
    if (*e || x > 0x7fffffffL || x < -0x7fffffffL - 1) return PROF_BAD_INTEGER;
    *ret = (int)x;
    return 0;
}
static int parse_bool(const char *s, int *out) {
    static const char *yes[] = {"y", "yes", "true", "t", "1", "on", 0}, *no[] = {"n", "no", "false", "nil", "0", "off", 0};
    for (int i = 0; yes[i]; i++) if (!strcasecmp(s, yes[i])) { *out = 1; return 0; }
    for (int i = 0; no[i]; i++) if (!strcasecmp(s, no[i])) { *out = 0; return 0; }
    return PROF_BAD_BOOLEAN;
}
long profile_get_boolean(profile_t pr, const char *name, const char *sub, const char *subsub, int def, int *ret) {
    if (!ret) return PROF_EINVAL;
    *ret = def;
    const char *v = first_value(pr, name, sub, subsub);
    return v ? parse_bool(v, ret) : 0;
}
static long child_names(profile_t pr, const char **names, int sections, char ***ret) {
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    if (!ret) return PROF_EINVAL;
    nlist l = {0};
    int d = count_names(names);
    char **v = list_new();
    int n = 0;
    if (d == 0) { for (int i = 0; i < pr->nfiles; i++) if (pr->roots[i]) nl_add(&l, pr->roots[i]); }
    else query(pr, (const char *const *)names, d, &l);
    for (int i = 0; i < l.n; i++)
        for (pnode *c = l.v[i]->child; c; c = c->next) {
            if ((c->value == 0) != sections) continue;
            int dup = 0;
            for (int k = 0; k < n; k++) if (!strcmp(v[k], c->name)) dup = 1;
            if (!dup) list_add(&v, &n, c->name);
        }
    free(l.v);
    *ret = v;
    return 0;
}
long profile_get_subsection_names(profile_t pr, const char **names, char ***ret) { return child_names(pr, names, 1, ret); }
long profile_get_relation_names(profile_t pr, const char **names, char ***ret) { return child_names(pr, names, 0, ret); }

#define PROFILE_ITER_LIST_SECTION 1
#define PROFILE_ITER_SECTIONS_ONLY 2
#define PROFILE_ITER_RELATIONS_ONLY 4
typedef struct { u32 magic; char **names, **values; int n, at; } piter;
#define ITER_MAGIC 0xAACA6003u
long profile_iterator_create(profile_t pr, const char *const *names, int flags, void **ret) {
    if (!ret) return PROF_EINVAL;
    *ret = 0;
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    piter *it = calloc(1, sizeof *it);
    if (!it) return ENOMEM_;
    it->magic = ITER_MAGIC;
    nlist l = {0};
    int d = count_names(names);
    if (flags & PROFILE_ITER_LIST_SECTION) {
        nlist s = {0};
        if (d == 0) { for (int i = 0; i < pr->nfiles; i++) if (pr->roots[i]) nl_add(&s, pr->roots[i]); }
        else query(pr, names, d, &s);
        for (int i = 0; i < s.n; i++) for (pnode *c = s.v[i]->child; c; c = c->next) nl_add(&l, c);
        free(s.v);
    } else {
        if (d == 0) { free(it); return -1429577705; }                   /* PROF_BAD_NAMESET */
        query(pr, names, d, &l);
    }
    it->names = calloc((size_t)l.n + 1, sizeof(char *));
    it->values = calloc((size_t)l.n + 1, sizeof(char *));
    for (int i = 0; i < l.n; i++) {
        pnode *c = l.v[i];
        if ((flags & PROFILE_ITER_SECTIONS_ONLY) && c->value) continue;
        if ((flags & PROFILE_ITER_RELATIONS_ONLY) && !c->value) continue;
        it->names[it->n] = c->name ? strdup(c->name) : 0;
        it->values[it->n] = c->value ? strdup(c->value) : 0;
        it->n++;
    }
    free(l.v);
    *ret = it;
    return 0;
}
long profile_iterator(void **iter_p, char **ret_name, char **ret_value) {
    if (!iter_p || !*iter_p) return PROF_MAGIC_ITERATOR;
    piter *it = *iter_p;
    if (it->magic != ITER_MAGIC) return PROF_MAGIC_ITERATOR;
    if (ret_name) *ret_name = 0;
    if (ret_value) *ret_value = 0;
    if (it->at >= it->n) return 0;
    if (ret_name) *ret_name = it->names[it->at] ? strdup(it->names[it->at]) : 0;
    if (ret_value) *ret_value = it->values[it->at] ? strdup(it->values[it->at]) : 0;
    it->at++;
    return 0;
}
void profile_iterator_free(void **iter_p) {
    if (!iter_p || !*iter_p) return;
    piter *it = *iter_p;
    if (it->magic == ITER_MAGIC) {
        for (int i = 0; i < it->n; i++) { free(it->names[i]); free(it->values[i]); }
        free(it->names); free(it->values);
        it->magic = 0;
        free(it);
    }
    *iter_p = 0;
}

/* escrita: sempre no primeiro arquivo (como o MIT) */
static long writable_root(profile_t pr, pnode **root) {
    if (!pr || pr->magic != PROF_MAGIC) return PROF_MAGIC_PROFILE;
    if (!pr->nfiles) return PROF_NO_PROFILE;
    prof_refresh(pr);
    *root = pr->roots[0];
    return *root ? 0 : PROF_NO_PROFILE;
}
long profile_update_relation(profile_t pr, const char **names, const char *old_value, const char *new_value) {
    pnode *root;
    long rc = writable_root(pr, &root);
    if (rc) return rc;
    if (!names || !names[0] || !names[1] || !old_value || !*old_value) return PROF_EINVAL;
    nlist l = {0};
    match(root, (const char *const *)names, 0, count_names((const char *const *)names), &l);
    pnode *hit = 0;
    for (int i = 0; i < l.n && !hit; i++) if (l.v[i]->value && !strcmp(l.v[i]->value, old_value)) hit = l.v[i];
    free(l.v);
    if (!hit) return PROF_NO_RELATION;
    if (new_value) { free(hit->value); hit->value = strdup(new_value); }
    else pn_unlink(hit);
    pr->dirty = 1;
    return 0;
}
long profile_clear_relation(profile_t pr, const char **names) {
    pnode *root;
    long rc = writable_root(pr, &root);
    if (rc) return rc;
    if (!names || !names[0] || !names[1]) return PROF_EINVAL;
    nlist l = {0};
    match(root, (const char *const *)names, 0, count_names((const char *const *)names), &l);
    int n = 0;
    for (int i = 0; i < l.n; i++) if (l.v[i]->value) { pn_unlink(l.v[i]); n++; }
    free(l.v);
    if (!n) return PROF_NO_RELATION;
    pr->dirty = 1;
    return 0;
}
long profile_rename_section(profile_t pr, const char **names, const char *new_name) {
    pnode *root;
    long rc = writable_root(pr, &root);
    if (rc) return rc;
    if (!names || !names[0]) return PROF_EINVAL;
    nlist l = {0};
    match(root, (const char *const *)names, 0, count_names((const char *const *)names), &l);
    pnode *hit = 0;
    for (int i = 0; i < l.n && !hit; i++) if (!l.v[i]->value) hit = l.v[i];
    free(l.v);
    if (!hit) return PROF_NO_SECTION;
    if (new_name) { free(hit->name); hit->name = strdup(new_name); }
    else pn_unlink(hit);
    pr->dirty = 1;
    return 0;
}
long profile_add_relation(profile_t pr, const char **names, const char *new_value) {
    pnode *root;
    long rc = writable_root(pr, &root);
    if (rc) return rc;
    int d = count_names((const char *const *)names);
    if (d < 1) return PROF_EINVAL;
    pnode *cur = root;
    for (int i = 0; i < d - 1; i++) {
        pnode *nx = 0;
        for (pnode *c = cur->child; c; c = c->next) if (!c->value && c->name && !strcmp(c->name, names[i])) { nx = c; break; }
        if (!nx) {
            for (pnode *c = cur->child; c; c = c->next) if (c->value && c->name && !strcmp(c->name, names[i])) return PROF_ADD_NOT_SECTION;
            nx = pn_new(cur, names[i], 0);
        }
        cur = nx;
    }
    if (!new_value) {                                                 /* seção nova */
        for (pnode *c = cur->child; c; c = c->next) if (!c->value && !strcmp(c->name, names[d - 1])) return PROF_EXISTS;
    } else if (d == 1) return PROF_SECTION_NOTOP;
    pn_new(cur, names[d - 1], new_value);
    pr->dirty = 1;
    return 0;
}

/* ===================================================================================================== contexto */
#define KV5M_CONTEXT (-1760647388)
static const char *default_files(void) { return "/etc/krb5.conf:/Library/Preferences/edu.mit.Kerberos"; }
static krb5_error_code ctx_new(krb5_context *out, int secure) {
    if (!out) return EINVAL_;
    krb5_context c = calloc(1, sizeof *c);
    if (!c) return ENOMEM_;
    c->magic = KV5M_CONTEXT;
    c->secure = secure;
    const char *env = secure ? 0 : getenv("KRB5_CONFIG");
    long rc = profile_init_path(env ? env : default_files(), &c->profile);
    if (rc == ENOENT_) rc = profile_init(0, &c->profile);         /* sem krb5.conf: perfil vazio, como o MIT */
    if (rc) { free(c); return (krb5_error_code)rc; }
    *out = c;
    return 0;
}
krb5_error_code krb5_init_context(krb5_context *out) { return ctx_new(out, 0); }
krb5_error_code krb5_init_secure_context(krb5_context *out) { return ctx_new(out, 1); }
void krb5_free_context(krb5_context c) {
    if (!c) return;
    profile_release(c->profile);
    free(c->default_realm); free(c->tgs_etypes); free(c->err_msg); free(c->ccname);
    c->magic = 0;
    free(c);
}
krb5_error_code krb5_copy_context(krb5_context c, krb5_context *out) {
    if (!c || !out) return EINVAL_;
    krb5_error_code rc = ctx_new(out, c->secure);
    if (rc) return rc;
    krb5_context n = *out;
    n->default_realm = c->default_realm ? strdup(c->default_realm) : 0;
    n->time_offset = c->time_offset; n->usec_offset = c->usec_offset; n->os_flags = c->os_flags;
    n->ccname = c->ccname ? strdup(c->ccname) : 0;
    if (c->tgs_etypes) {
        int k = 0; while (c->tgs_etypes[k]) k++;
        n->tgs_etypes = malloc(((size_t)k + 1) * sizeof(krb5_enctype));
        if (n->tgs_etypes) memcpy(n->tgs_etypes, c->tgs_etypes, ((size_t)k + 1) * sizeof(krb5_enctype));
    }
    return 0;
}
/* uma cópia própria do perfil (os mesmos arquivos), que o chamador solta com profile_release */
krb5_error_code krb5_get_profile(krb5_context c, profile_t *out) {
    if (!c || !out) return EINVAL_;
    profile_t p = c->profile;
    long rc = p && p->nfiles ? profile_init((const char *const *)p->files, out) : profile_init(0, out);
    return (krb5_error_code)rc;
}
krb5_boolean krb5_is_thread_safe(void) { return 1; }

/* ---- mensagens de erro estendidas */
void krb5_clear_error_message(krb5_context c) { if (!c) return; free(c->err_msg); c->err_msg = 0; c->err_code = 0; }
void krb5_vset_error_message(krb5_context c, krb5_error_code code, const char *fmt, va_list ap) {
    if (!c) return;
    krb5_clear_error_message(c);
    char b[1024];
    vsnprintf(b, sizeof b, fmt ? fmt : "", ap);
    c->err_msg = strdup(b);
    c->err_code = code;
}
void krb5_set_error_message(krb5_context c, krb5_error_code code, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); krb5_vset_error_message(c, code, fmt, ap); va_end(ap);
}
const char *krb5_get_error_message(krb5_context c, krb5_error_code code) {
    if (c && c->err_msg && c->err_code == code) return strdup(c->err_msg);
    return strdup(error_message(code));
}
void krb5_free_error_message(krb5_context c, const char *msg) { (void)c; free((void *)msg); }

/* ===================================================================================================== reinos */
krb5_error_code krb5_get_default_realm(krb5_context c, char **out) {
    if (!c || !out) return EINVAL_;
    *out = 0;
    if (!c->default_realm) {
        char *r = 0;
        profile_get_string(c->profile, "libdefaults", "default_realm", 0, 0, &r);
        if (!r) return KRB5_CONFIG_NODEFREALM;
        c->default_realm = r;
    }
    *out = strdup(c->default_realm);
    return *out ? 0 : ENOMEM_;
}
krb5_error_code krb5_set_default_realm(krb5_context c, const char *realm) {
    if (!c) return EINVAL_;
    free(c->default_realm);
    c->default_realm = realm ? strdup(realm) : 0;             /* NULL = volta a ler do perfil */
    return 0;
}
void krb5_free_default_realm(krb5_context c, char *r) { (void)c; free(r); }

static void lower(char *s) { for (; *s; s++) *s = (char)tolower((unsigned char)*s); }
static void upper(char *s) { for (; *s; s++) *s = (char)toupper((unsigned char)*s); }
/* reino de um host: [domain_realm] (o nome exato, depois cada sufixo com o ponto), senão o domínio em maiúsculas */
krb5_error_code krb5_get_host_realm(krb5_context c, const char *host, char ***out) {
    if (!c || !out) return EINVAL_;
    char hb[256];
    if (!host) { if (gethostname(hb, sizeof hb)) return KRB5_ERR_BAD_HOSTNAME; host = hb; }
    char *h = strdup(host);
    if (!h) return ENOMEM_;
    lower(h);
    size_t n = strlen(h);
    if (n && h[n - 1] == '.') h[--n] = 0;
    char *realm = 0;
    for (char *p = h; p && !realm; p = strchr(p + 1, '.')) {
        char *v = 0;
        profile_get_string(c->profile, "domain_realm", p, 0, 0, &v);
        if (v) realm = v;
        if (p != h && !realm) continue;
    }
    if (!realm) {
        char *dot = strchr(h, '.');
        if (dot && dot[1]) { realm = strdup(dot + 1); upper(realm); }
        else if (krb5_get_default_realm(c, &realm)) realm = strdup("");   /* reino de referência ("") */
    }
    free(h);
    char **v = calloc(2, sizeof(char *));
    if (!v || !realm) { free(v); free(realm); return ENOMEM_; }
    v[0] = realm;
    *out = v;
    return 0;
}
krb5_error_code krb5_free_host_realm(krb5_context c, char *const *list) {
    (void)c;
    if (!list) return 0;
    for (char *const *p = list; *p; p++) free(*p);
    free((void *)list);
    return 0;
}
krb5_boolean krb5_is_referral_realm(const krb5_data *r) { return r && r->length == 0; }

/* [appdefaults]: app/realm/opção, app/opção, realm/opção, opção */
static const char *appdefault(krb5_context c, const char *app, const krb5_data *realm, const char *opt, char *rbuf) {
    if (!c || !opt) return 0;
    rbuf[0] = 0;
    if (realm && realm->data && realm->length < 255) { memcpy(rbuf, realm->data, realm->length); rbuf[realm->length] = 0; }
    const char *v = 0;
    if (app && rbuf[0]) { const char *n[5] = {"appdefaults", app, rbuf, opt, 0}; nlist l = {0}; query(c->profile, n, 4, &l); for (int i = 0; i < l.n && !v; i++) v = l.v[i]->value; free(l.v); }
    if (!v && app) v = first_value(c->profile, "appdefaults", app, opt);
    if (!v && rbuf[0]) v = first_value(c->profile, "appdefaults", rbuf, opt);
    if (!v) v = first_value(c->profile, "appdefaults", opt, 0);
    return v;
}
void krb5_appdefault_string(krb5_context c, const char *app, const krb5_data *realm, const char *opt, const char *def, char **ret) {
    char rb[256];
    const char *v = appdefault(c, app, realm, opt, rb);
    if (!v) v = def;
    if (ret) *ret = v ? strdup(v) : 0;
}
void krb5_appdefault_boolean(krb5_context c, const char *app, const krb5_data *realm, const char *opt, int def, int *ret) {
    char rb[256];
    const char *v = appdefault(c, app, realm, opt, rb);
    int b = def;
    if (v && parse_bool(v, &b)) b = def;
    if (ret) *ret = b;
}

/* ===================================================================================================== principais */
#define KV5M_PRINCIPAL (-1760647423)
#define KV5M_DATA (-1760647422)
#define KRB5_NT_UNKNOWN 0
#define KRB5_NT_PRINCIPAL 1
#define KRB5_NT_SRV_HST 3
#define KRB5_NT_ENTERPRISE_PRINCIPAL 10
#define KRB5_PRINCIPAL_PARSE_NO_REALM 0x1
#define KRB5_PRINCIPAL_PARSE_REQUIRE_REALM 0x2
#define KRB5_PRINCIPAL_PARSE_ENTERPRISE 0x4
#define KRB5_PRINCIPAL_UNPARSE_SHORT 0x1
#define KRB5_PRINCIPAL_UNPARSE_NO_REALM 0x2
#define KRB5_PRINCIPAL_UNPARSE_DISPLAY 0x4

static int set_data(krb5_data *d, const char *s, size_t n) {
    d->magic = KV5M_DATA;
    d->data = malloc(n + 1);
    if (!d->data) { d->length = 0; return ENOMEM_; }
    if (n) memcpy(d->data, s, n);
    d->data[n] = 0;
    d->length = (unsigned)n;
    return 0;
}
static krb5_principal princ_alloc(int ncomp) {
    krb5_principal p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->magic = KV5M_PRINCIPAL;
    p->data = calloc(ncomp ? (size_t)ncomp : 1, sizeof(krb5_data));
    if (!p->data) { free(p); return 0; }
    p->length = ncomp;
    return p;
}
void krb5_free_principal(krb5_context c, krb5_principal p) {
    (void)c;
    if (!p) return;
    for (int i = 0; i < p->length; i++) free(p->data[i].data);
    free(p->data);
    free(p->realm.data);
    free(p);
}
krb5_error_code krb5_parse_name_flags(krb5_context c, const char *name, int flags, krb5_principal *out) {
    if (!out) return EINVAL_;
    *out = 0;
    if (!name) return KRB5_PARSE_MALFORMED;
    int enterprise = flags & KRB5_PRINCIPAL_PARSE_ENTERPRISE;
    /* separa componentes e reino, desfazendo os escapes */
    size_t n = strlen(name);
    char *buf = malloc(n + 1);
    if (!buf) return ENOMEM_;
    int ncomp = 1, has_realm = 0;
    size_t starts[256], lens[256], rstart = 0, rlen = 0, o = 0;
    starts[0] = 0;
    for (size_t i = 0; i < n; i++) {
        char ch = name[i];
        if (ch == '\\') {
            if (++i >= n) { free(buf); return KRB5_PARSE_MALFORMED; }
            ch = name[i];
            buf[o++] = ch == 'n' ? '\n' : ch == 't' ? '\t' : ch == 'b' ? '\b' : ch == '0' ? '\0' : ch;
            continue;
        }
        if (ch == '/' && !has_realm && !enterprise) {
            if (ncomp >= 255) { free(buf); return KRB5_PARSE_MALFORMED; }
            lens[ncomp - 1] = o - starts[ncomp - 1];
            starts[ncomp++] = o;
            continue;
        }
        if (ch == '@') {
            if (enterprise && !has_realm) {                        /* no enterprise, só o último @ separa o reino */
                const char *last = strrchr(name + i + 1, '@');
                if (last) { buf[o++] = ch; continue; }
            }
            if (has_realm) { free(buf); return KRB5_PARSE_MALFORMED; }
            has_realm = 1;
            lens[ncomp - 1] = o - starts[ncomp - 1];
            rstart = o;
            continue;
        }
        if (has_realm && ch == '/') { free(buf); return KRB5_PARSE_MALFORMED; }
        buf[o++] = ch;
    }
    if (has_realm) rlen = o - rstart;
    else lens[ncomp - 1] = o - starts[ncomp - 1];
    if (has_realm && rlen == 0 && !(flags & KRB5_PRINCIPAL_PARSE_NO_REALM)) {
        /* "nome@" : reino vazio explícito (reino de referência) */
    }
    if (has_realm && (flags & KRB5_PRINCIPAL_PARSE_NO_REALM)) { free(buf); return KRB5_PARSE_MALFORMED; }
    if (!has_realm && (flags & KRB5_PRINCIPAL_PARSE_REQUIRE_REALM)) { free(buf); return KRB5_PARSE_MALFORMED; }
    krb5_principal p = princ_alloc(ncomp);
    if (!p) { free(buf); return ENOMEM_; }
    for (int i = 0; i < ncomp; i++) if (set_data(&p->data[i], buf + starts[i], lens[i])) { krb5_free_principal(c, p); free(buf); return ENOMEM_; }
    krb5_error_code rc = 0;
    if (has_realm) rc = set_data(&p->realm, buf + rstart, rlen);
    else if (flags & KRB5_PRINCIPAL_PARSE_NO_REALM) rc = set_data(&p->realm, "", 0);
    else {
        char *def = 0;
        rc = krb5_get_default_realm(c, &def);
        if (!rc) { rc = set_data(&p->realm, def, strlen(def)); free(def); }
    }
    free(buf);
    if (rc) { krb5_free_principal(c, p); return rc; }
    p->type = enterprise ? KRB5_NT_ENTERPRISE_PRINCIPAL : KRB5_NT_PRINCIPAL;
    *out = p;
    return 0;
}
krb5_error_code krb5_parse_name(krb5_context c, const char *name, krb5_principal *out) { return krb5_parse_name_flags(c, name, 0, out); }

static size_t quoted_len(const krb5_data *d, int realm, int display) {
    size_t n = 0;
    for (unsigned i = 0; i < d->length; i++) {
        char ch = d->data[i];
        if (display) { n++; continue; }
        if (ch == '/' && !realm) n += 2;
        else if (ch == '@' || ch == '\\' || ch == '\n' || ch == '\t' || ch == '\b' || ch == '\0') n += 2;
        else n++;
    }
    return n;
}
static size_t quote(const krb5_data *d, int realm, int display, char *o) {
    size_t k = 0;
    for (unsigned i = 0; i < d->length; i++) {
        char ch = d->data[i];
        if (display) { o[k++] = ch; continue; }
        switch (ch) {
        case '\n': o[k++] = '\\'; o[k++] = 'n'; break;
        case '\t': o[k++] = '\\'; o[k++] = 't'; break;
        case '\b': o[k++] = '\\'; o[k++] = 'b'; break;
        case '\0': o[k++] = '\\'; o[k++] = '0'; break;
        case '@': case '\\': o[k++] = '\\'; o[k++] = ch; break;
        case '/': if (!realm) o[k++] = '\\'; o[k++] = ch; break;
        default: o[k++] = ch;
        }
    }
    return k;
}
krb5_error_code krb5_unparse_name_flags_ext(krb5_context c, krb5_const_principal p, int flags, char **name, unsigned int *size) {
    if (!p || !name) return EINVAL_;
    int display = flags & KRB5_PRINCIPAL_UNPARSE_DISPLAY;
    int show_realm = !(flags & KRB5_PRINCIPAL_UNPARSE_NO_REALM);
    if (show_realm && (flags & KRB5_PRINCIPAL_UNPARSE_SHORT)) {          /* SHORT: omite o reino se for o padrão */
        char *def = 0;
        if (!krb5_get_default_realm(c, &def)) {
            if (strlen(def) == p->realm.length && !memcmp(def, p->realm.data, p->realm.length)) show_realm = 0;
            free(def);
        }
    }
    size_t need = 1;
    for (int i = 0; i < p->length; i++) need += quoted_len(&p->data[i], 0, display) + 1;
    if (show_realm) need += quoted_len(&p->realm, 1, display) + 1;
    char *b;
    if (size && *name && *size >= need) b = *name;
    else {
        b = size && *name ? realloc(*name, need) : malloc(need);
        if (!b) return ENOMEM_;
        if (size) *size = (unsigned)need;
    }
    size_t k = 0;
    for (int i = 0; i < p->length; i++) { if (i) b[k++] = '/'; k += quote(&p->data[i], 0, display, b + k); }
    if (show_realm) { b[k++] = '@'; k += quote(&p->realm, 1, display, b + k); }
    b[k] = 0;
    *name = b;
    return 0;
}
krb5_error_code krb5_unparse_name_flags(krb5_context c, krb5_const_principal p, int flags, char **name) {
    if (name) *name = 0;
    return krb5_unparse_name_flags_ext(c, p, flags, name, 0);
}
krb5_error_code krb5_unparse_name(krb5_context c, krb5_const_principal p, char **name) { return krb5_unparse_name_flags(c, p, 0, name); }
krb5_error_code krb5_unparse_name_ext(krb5_context c, krb5_const_principal p, char **name, unsigned int *size) {
    return krb5_unparse_name_flags_ext(c, p, 0, name, size);
}
void krb5_free_unparsed_name(krb5_context c, char *n) { (void)c; free(n); }

krb5_error_code krb5_copy_principal(krb5_context c, krb5_const_principal in, krb5_principal *out) {
    if (!in || !out) return EINVAL_;
    krb5_principal p = princ_alloc(in->length);
    if (!p) return ENOMEM_;
    for (int i = 0; i < in->length; i++)
        if (set_data(&p->data[i], in->data[i].data, in->data[i].length)) { krb5_free_principal(c, p); return ENOMEM_; }
    if (set_data(&p->realm, in->realm.data, in->realm.length)) { krb5_free_principal(c, p); return ENOMEM_; }
    p->type = in->type;
    *out = p;
    return 0;
}
static int data_eq(const krb5_data *a, const krb5_data *b) { return a->length == b->length && (!a->length || !memcmp(a->data, b->data, a->length)); }
krb5_boolean krb5_realm_compare(krb5_context c, krb5_const_principal a, krb5_const_principal b) {
    (void)c;
    return a && b && data_eq(&a->realm, &b->realm);
}
krb5_boolean krb5_principal_compare(krb5_context c, krb5_const_principal a, krb5_const_principal b) {
    if (!krb5_realm_compare(c, a, b) || a->length != b->length) return 0;
    for (int i = 0; i < a->length; i++) if (!data_eq(&a->data[i], &b->data[i])) return 0;
    return 1;
}
krb5_error_code krb5_set_principal_realm(krb5_context c, krb5_principal p, const char *realm) {
    (void)c;
    if (!p || !realm) return EINVAL_;
    krb5_data d;
    if (set_data(&d, realm, strlen(realm))) return ENOMEM_;
    free(p->realm.data);
    p->realm = d;
    return 0;
}
krb5_error_code k5_realloc_principal(krb5_principal p, int n) {
    krb5_data *d = realloc(p->data, (size_t)(n ? n : 1) * sizeof(krb5_data));
    if (!d) return ENOMEM_;
    p->data = d;
    return 0;
}
/* build_principal: componentes como strings, lista terminada por NULL */
static krb5_error_code build_va(krb5_principal p, unsigned rlen, const char *realm, va_list ap) {
    p->magic = KV5M_PRINCIPAL;
    p->type = KRB5_NT_UNKNOWN;
    p->data = 0; p->length = 0;
    if (set_data(&p->realm, realm, rlen)) return ENOMEM_;
    for (;;) {
        const char *s = va_arg(ap, const char *);
        if (!s) break;
        if (k5_realloc_principal(p, p->length + 1) || set_data(&p->data[p->length], s, strlen(s))) return ENOMEM_;
        p->length++;
    }
    if (!p->data && k5_realloc_principal(p, 0)) return ENOMEM_;
    return 0;
}
krb5_error_code krb5_build_principal_va(krb5_context c, krb5_principal p, unsigned int rlen, const char *realm, va_list ap) {
    (void)c;
    if (!p || !realm) return EINVAL_;
    return build_va(p, rlen, realm, ap);
}
krb5_error_code krb5_build_principal_alloc_va(krb5_context c, krb5_principal *out, unsigned int rlen, const char *realm, va_list ap) {
    if (!out || !realm) return EINVAL_;
    krb5_principal p = calloc(1, sizeof *p);
    if (!p) return ENOMEM_;
    krb5_error_code rc = build_va(p, rlen, realm, ap);
    if (rc) { krb5_free_principal(c, p); return rc; }
    *out = p;
    return 0;
}
krb5_error_code krb5_build_principal(krb5_context c, krb5_principal *out, unsigned int rlen, const char *realm, ...) {
    va_list ap; va_start(ap, realm);
    krb5_error_code rc = krb5_build_principal_alloc_va(c, out, rlen, realm, ap);
    va_end(ap);
    return rc;
}
/* build_principal_ext: pares (tamanho, bytes), terminados por tamanho 0 */
krb5_error_code krb5_build_principal_ext(krb5_context c, krb5_principal *out, unsigned int rlen, const char *realm, ...) {
    if (!out || !realm) return EINVAL_;
    krb5_principal p = princ_alloc(0);
    if (!p) return ENOMEM_;
    p->type = KRB5_NT_UNKNOWN;
    if (set_data(&p->realm, realm, rlen)) { krb5_free_principal(c, p); return ENOMEM_; }
    va_list ap; va_start(ap, realm);
    for (;;) {
        unsigned len = va_arg(ap, unsigned);
        if (!len) break;
        const char *s = va_arg(ap, const char *);
        if (k5_realloc_principal(p, p->length + 1) || set_data(&p->data[p->length], s, len)) { va_end(ap); krb5_free_principal(c, p); return ENOMEM_; }
        p->length++;
    }
    va_end(ap);
    *out = p;
    return 0;
}
/* sal padrão: reino + componentes, sem separadores */
krb5_error_code krb5_principal2salt(krb5_context c, krb5_const_principal p, krb5_data *out) {
    (void)c;
    if (!p || !out) return EINVAL_;
    size_t n = p->realm.length;
    for (int i = 0; i < p->length; i++) n += p->data[i].length;
    out->magic = KV5M_DATA;
    out->data = malloc(n ? n : 1);
    if (!out->data) return ENOMEM_;
    size_t k = 0;
    memcpy(out->data, p->realm.data, p->realm.length); k += p->realm.length;
    for (int i = 0; i < p->length; i++) { memcpy(out->data + k, p->data[i].data, p->data[i].length); k += p->data[i].length; }
    out->length = (unsigned)n;
    return 0;
}
krb5_boolean krb5_is_config_principal(krb5_context c, krb5_const_principal p) {
    (void)c;
    static const char realm[] = "X-CACHECONF:", comp[] = "krb5_ccache_conf_data";
    return p && p->realm.length == sizeof realm - 1 && !memcmp(p->realm.data, realm, sizeof realm - 1)
        && p->length > 0 && p->data[0].length == sizeof comp - 1 && !memcmp(p->data[0].data, comp, sizeof comp - 1);
}

/* sname_to_principal: serviço/host canônico (minúsculas, sem ponto final) no reino do host */
#define KRB5_NT_SRV_HST_ 3
typedef struct ai_ { int flags, family, socktype, protocol; u32 addrlen; char *canonname; void *addr; struct ai_ *next; } ai_t;
int getaddrinfo(const char *node, const char *svc, const ai_t *hints, ai_t **res);
void freeaddrinfo(ai_t *ai);
krb5_error_code krb5_sname_to_principal(krb5_context c, const char *host, const char *sname, krb5_int32 type, krb5_principal *out) {
    if (!out) return EINVAL_;
    *out = 0;
    if (type != KRB5_NT_UNKNOWN && type != KRB5_NT_SRV_HST_) return -1765328166;   /* KRB5_SNAME_UNSUPP_NAMETYPE */
    char hb[256];
    if (!host) { if (gethostname(hb, sizeof hb)) return KRB5_ERR_BAD_HOSTNAME; host = hb; }
    if (!sname) sname = "host";
    char *h = 0;
    if (type == KRB5_NT_SRV_HST_) {
        ai_t hints; memset(&hints, 0, sizeof hints);
        hints.flags = 2;                                               /* AI_CANONNAME */
        ai_t *res = 0;
        if (getaddrinfo(host, 0, &hints, &res) == 0 && res) {
            if (res->canonname) h = strdup(res->canonname);
            freeaddrinfo(res);
        }
        if (!h) h = strdup(host);
        if (h) { lower(h); size_t n = strlen(h); if (n && h[n - 1] == '.') h[n - 1] = 0; }
    } else h = strdup(host);
    if (!h) return ENOMEM_;
    char **realms = 0;
    krb5_error_code rc = krb5_get_host_realm(c, h, &realms);
    if (rc) { free(h); return rc; }
    rc = krb5_build_principal(c, out, (unsigned)strlen(realms[0]), realms[0], sname, h, (char *)0);
    if (!rc) (*out)->type = type;
    krb5_free_host_realm(c, realms);
    free(h);
    return rc;
}

/* conversão de nomes v4 <-> v5 (rcmd <-> host; instância = host curto) */
krb5_error_code krb5_425_conv_principal(krb5_context c, const char *name, const char *inst, const char *realm, krb5_principal *out) {
    if (!name || !out) return EINVAL_;
    char hb[512];
    const char *n = name, *i = inst;
    if (inst && *inst && (!strcmp(name, "rcmd") || !strcmp(name, "imap") || !strcmp(name, "pop") || !strcmp(name, "smtp"))) {
        if (!strcmp(name, "rcmd")) n = "host";
        char *dom = 0;
        if (realm) profile_get_string(c ? c->profile : 0, "realms", realm, "default_domain", 0, &dom);
        if (!strchr(inst, '.') && dom) { snprintf(hb, sizeof hb, "%s.%s", inst, dom); lower(hb); i = hb; }
        free(dom);
    }
    char *def = 0;
    if (!realm) { krb5_error_code rc = krb5_get_default_realm(c, &def); if (rc) return rc; realm = def; }
    krb5_error_code rc = (i && *i) ? krb5_build_principal(c, out, (unsigned)strlen(realm), realm, n, i, (char *)0)
                                   : krb5_build_principal(c, out, (unsigned)strlen(realm), realm, n, (char *)0);
    free(def);
    return rc;
}
#define KRB524_BADKEY (-1750206208 + 0)
krb5_error_code krb5_524_conv_principal(krb5_context c, krb5_const_principal p, char *name, char *inst, char *realm) {
    (void)c;
    if (!p || !name || !inst || !realm) return EINVAL_;
    if (p->length > 2) return -1750206206;                               /* KRB524_BADPRINC: "cannot convert V5 principal" */
    if (p->realm.length >= 40) return -1750206205;                         /* KRB524_BADREALM: reino longo demais para o v4 */
    memcpy(realm, p->realm.data, p->realm.length); realm[p->realm.length] = 0;
    name[0] = inst[0] = 0;
    if (p->length >= 1) {
        unsigned l = p->data[0].length < 39 ? p->data[0].length : 39;
        memcpy(name, p->data[0].data, l); name[l] = 0;
        if (!strcmp(name, "host")) strcpy(name, "rcmd");
    }
    if (p->length == 2) {
        unsigned l = p->data[1].length < 39 ? p->data[1].length : 39;
        memcpy(inst, p->data[1].data, l); inst[l] = 0;
        if (!strcmp(name, "rcmd")) { char *dot = strchr(inst, '.'); if (dot) *dot = 0; }
    }
    return 0;
}

/* nome local: auth_to_local_names, depois o padrão (um componente no reino padrão) */
krb5_error_code krb5_aname_to_localname(krb5_context c, krb5_const_principal p, int lnsize, char *lname) {
    if (!p || !lname || lnsize <= 0) return EINVAL_;
    char *full = 0;
    if (!krb5_unparse_name(c, p, &full)) {
        char rb[256];
        unsigned rl = p->realm.length < 255 ? p->realm.length : 255;
        memcpy(rb, p->realm.data, rl); rb[rl] = 0;
        const char *names[5] = {"realms", rb, "auth_to_local_names", full, 0};
        nlist l = {0};
        if (c) query(c->profile, names, 4, &l);
        const char *v = 0;
        for (int i = 0; i < l.n && !v; i++) v = l.v[i]->value;
        free(l.v);
        if (v) {
            int r = (int)strlen(v) < lnsize ? (strcpy(lname, v), 0) : KRB5_CONFIG_NOTENUFSPACE;
            free(full);
            return r;
        }
        free(full);
    }
    char *def = 0;
    if (krb5_get_default_realm(c, &def)) return KRB5_LNAME_NOTRANS;
    int ok = p->length == 1 && strlen(def) == p->realm.length && !memcmp(def, p->realm.data, p->realm.length);
    free(def);
    if (!ok) return KRB5_LNAME_NOTRANS;
    if ((int)p->data[0].length >= lnsize) return KRB5_CONFIG_NOTENUFSPACE;
    memcpy(lname, p->data[0].data, p->data[0].length);
    lname[p->data[0].length] = 0;
    return 0;
}
typedef struct { char *pw_name, *pw_passwd; u32 pw_uid, pw_gid; long pw_change; char *pw_class, *pw_gecos, *pw_dir, *pw_shell; long pw_expire; } k5_passwd;
k5_passwd *getpwnam(const char *n);
/* kuserok: ~luser/.k5login lista os principais aceitos; sem o arquivo, vale o nome local do principal */
krb5_boolean krb5_kuserok(krb5_context c, krb5_principal p, const char *luser) {
    if (!p || !luser) return 0;
    k5_passwd *pw = getpwnam(luser);
    if (pw && pw->pw_dir) {
        char path[1024];
        snprintf(path, sizeof path, "%s/.k5login", pw->pw_dir);
        char *t = read_all(path, 0);
        if (t) {
            char *me = 0;
            int ok = 0;
            if (!krb5_unparse_name(c, p, &me)) {
                for (char *ln = t, *nl; ln && !ok; ln = nl ? nl + 1 : 0) {
                    nl = strchr(ln, '\n');
                    if (nl) *nl = 0;
                    if (!strcmp(trim(ln), me)) ok = 1;
                }
                free(me);
            }
            free(t);
            return ok;
        }
    }
    char ln[256];
    return krb5_aname_to_localname(c, p, sizeof ln, ln) == 0 && !strcmp(ln, luser);
}

/* ===================================================================================================== cópias e liberações */
void krb5_free_data_contents(krb5_context c, krb5_data *d) { (void)c; if (d) { free(d->data); d->data = 0; d->length = 0; } }
void krb5_free_data(krb5_context c, krb5_data *d) { if (d) { krb5_free_data_contents(c, d); free(d); } }
krb5_error_code krb5_copy_data(krb5_context c, const krb5_data *in, krb5_data **out) {
    (void)c;
    if (!out) return EINVAL_;
    if (!in) { *out = 0; return 0; }
    krb5_data *d = calloc(1, sizeof *d);
    if (!d) return ENOMEM_;
    d->magic = in->magic;
    d->length = in->length;
    if (in->length) {
        d->data = malloc(in->length);
        if (!d->data) { free(d); return ENOMEM_; }
        memcpy(d->data, in->data, in->length);
    }
    *out = d;
    return 0;
}
void krb5_free_keyblock_contents(krb5_context c, krb5_keyblock *k) {
    (void)c;
    if (!k) return;
    if (k->contents) { memset(k->contents, 0, k->length); free(k->contents); }
    k->contents = 0; k->length = 0;
}
void krb5_free_keyblock(krb5_context c, krb5_keyblock *k) { if (k) { krb5_free_keyblock_contents(c, k); free(k); } }
#define KV5M_KEYBLOCK (-1760647421)
krb5_error_code krb5_copy_keyblock_contents(krb5_context c, const krb5_keyblock *in, krb5_keyblock *out) {
    (void)c;
    if (!in || !out) return EINVAL_;
    *out = *in;
    if (in->length) {
        out->contents = malloc(in->length);
        if (!out->contents) return ENOMEM_;
        memcpy(out->contents, in->contents, in->length);
    } else out->contents = 0;
    return 0;
}
krb5_error_code krb5_copy_keyblock(krb5_context c, const krb5_keyblock *in, krb5_keyblock **out) {
    if (!out) return EINVAL_;
    krb5_keyblock *k = calloc(1, sizeof *k);
    if (!k) return ENOMEM_;
    krb5_error_code rc = krb5_copy_keyblock_contents(c, in, k);
    if (rc) { free(k); return rc; }
    *out = k;
    return 0;
}
krb5_error_code krb5_init_keyblock(krb5_context c, krb5_enctype enctype, size_t length, krb5_keyblock **out) {
    (void)c;
    if (!out) return EINVAL_;
    krb5_keyblock *k = calloc(1, sizeof *k);
    if (!k) return ENOMEM_;
    k->magic = KV5M_KEYBLOCK;
    k->enctype = enctype;
    k->length = (unsigned)length;
    if (length) { k->contents = calloc(1, length); if (!k->contents) { free(k); return ENOMEM_; } }
    *out = k;
    return 0;
}
void krb5_free_checksum_contents(krb5_context c, krb5_checksum *k) { (void)c; if (k) { free(k->contents); k->contents = 0; k->length = 0; } }
void krb5_free_checksum(krb5_context c, krb5_checksum *k) { if (k) { krb5_free_checksum_contents(c, k); free(k); } }
krb5_error_code krb5_copy_checksum(krb5_context c, const krb5_checksum *in, krb5_checksum **out) {
    (void)c;
    if (!in || !out) return EINVAL_;
    krb5_checksum *k = malloc(sizeof *k);
    if (!k) return ENOMEM_;
    *k = *in;
    k->contents = 0;
    if (in->length) {
        k->contents = malloc(in->length);
        if (!k->contents) { free(k); return ENOMEM_; }
        memcpy(k->contents, in->contents, in->length);
    }
    *out = k;
    return 0;
}
void krb5_free_cksumtypes(krb5_context c, krb5_cksumtype *v) { (void)c; free(v); }
void krb5_free_addresses(krb5_context c, krb5_address **v) {
    (void)c;
    if (!v) return;
    for (krb5_address **p = v; *p; p++) { free((*p)->contents); free(*p); }
    free(v);
}
static krb5_address *addr_dup(const krb5_address *a) {
    krb5_address *n = malloc(sizeof *n);
    if (!n) return 0;
    *n = *a;
    n->contents = malloc(a->length ? a->length : 1);
    if (!n->contents) { free(n); return 0; }
    memcpy(n->contents, a->contents, a->length);
    return n;
}
krb5_error_code krb5_copy_addresses(krb5_context c, krb5_address *const *in, krb5_address ***out) {
    if (!out) return EINVAL_;
    *out = 0;
    if (!in) return 0;
    int n = 0; while (in[n]) n++;
    krb5_address **v = calloc((size_t)n + 1, sizeof *v);
    if (!v) return ENOMEM_;
    for (int i = 0; i < n; i++) if (!(v[i] = addr_dup(in[i]))) { krb5_free_addresses(c, v); return ENOMEM_; }
    *out = v;
    return 0;
}
krb5_boolean krb5_address_compare(krb5_context c, const krb5_address *a, const krb5_address *b) {
    (void)c;
    return a && b && a->addrtype == b->addrtype && a->length == b->length && !memcmp(a->contents, b->contents, a->length);
}
int krb5_address_order(krb5_context c, const krb5_address *a, const krb5_address *b) {
    (void)c;
    if (a->addrtype != b->addrtype) return a->addrtype - b->addrtype;
    unsigned n = a->length < b->length ? a->length : b->length;
    for (unsigned i = 0; i < n; i++) if (a->contents[i] != b->contents[i]) return a->contents[i] - b->contents[i];
    return (int)a->length - (int)b->length;
}
/* lista vazia ou ausente aceita qualquer endereço */
krb5_boolean krb5_address_search(krb5_context c, const krb5_address *addr, krb5_address *const *list) {
    if (!list || !*list) return 1;
    for (; *list; list++) if (krb5_address_compare(c, addr, *list)) return 1;
    return 0;
}
void krb5_free_authdata(krb5_context c, krb5_authdata **v) {
    (void)c;
    if (!v) return;
    for (krb5_authdata **p = v; *p; p++) { free((*p)->contents); free(*p); }
    free(v);
}
krb5_error_code krb5_copy_authdata(krb5_context c, krb5_authdata *const *in, krb5_authdata ***out) {
    if (!out) return EINVAL_;
    *out = 0;
    if (!in) return 0;
    int n = 0; while (in[n]) n++;
    krb5_authdata **v = calloc((size_t)n + 1, sizeof *v);
    if (!v) return ENOMEM_;
    for (int i = 0; i < n; i++) {
        v[i] = malloc(sizeof **v);
        if (!v[i]) { krb5_free_authdata(c, v); return ENOMEM_; }
        *v[i] = *in[i];
        v[i]->contents = malloc(in[i]->length ? in[i]->length : 1);
        if (!v[i]->contents) { free(v[i]); v[i] = 0; krb5_free_authdata(c, v); return ENOMEM_; }
        memcpy(v[i]->contents, in[i]->contents, in[i]->length);
    }
    *out = v;
    return 0;
}
static int dup_data(krb5_data *o, const krb5_data *in) {
    *o = *in;
    o->data = 0;
    if (!in->length) return 0;
    o->data = malloc(in->length);
    if (!o->data) return ENOMEM_;
    memcpy(o->data, in->data, in->length);
    return 0;
}
void krb5_free_cred_contents(krb5_context c, krb5_creds *cr) {
    if (!cr) return;
    krb5_free_principal(c, cr->client); cr->client = 0;
    krb5_free_principal(c, cr->server); cr->server = 0;
    krb5_free_keyblock_contents(c, &cr->keyblock);
    krb5_free_data_contents(c, &cr->ticket);
    krb5_free_data_contents(c, &cr->second_ticket);
    krb5_free_addresses(c, cr->addresses); cr->addresses = 0;
    krb5_free_authdata(c, cr->authdata); cr->authdata = 0;
}
void krb5_free_creds(krb5_context c, krb5_creds *cr) { if (cr) { krb5_free_cred_contents(c, cr); free(cr); } }
void krb5_free_tgt_creds(krb5_context c, krb5_creds **v) { if (!v) return; for (krb5_creds **p = v; *p; p++) krb5_free_creds(c, *p); free(v); }
krb5_error_code k5_copy_creds_contents(krb5_context c, const krb5_creds *in, krb5_creds *o) {
    memset(o, 0, sizeof *o);
    o->magic = in->magic;
    o->times = in->times; o->is_skey = in->is_skey; o->ticket_flags = in->ticket_flags;
    if ((in->client && krb5_copy_principal(c, in->client, &o->client)) || (in->server && krb5_copy_principal(c, in->server, &o->server))
        || krb5_copy_keyblock_contents(c, &in->keyblock, &o->keyblock) || krb5_copy_addresses(c, in->addresses, &o->addresses)
        || dup_data(&o->ticket, &in->ticket) || dup_data(&o->second_ticket, &in->second_ticket)
        || krb5_copy_authdata(c, in->authdata, &o->authdata)) { krb5_free_cred_contents(c, o); return ENOMEM_; }
    return 0;
}
krb5_error_code krb5_copy_creds(krb5_context c, const krb5_creds *in, krb5_creds **out) {
    if (!in || !out) return EINVAL_;
    krb5_creds *n = malloc(sizeof *n);
    if (!n) return ENOMEM_;
    krb5_error_code rc = k5_copy_creds_contents(c, in, n);
    if (rc) { free(n); return rc; }
    *out = n;
    return 0;
}
void krb5_free_ticket(krb5_context c, krb5_ticket *t) {
    if (!t) return;
    krb5_free_principal(c, t->server);
    free(t->enc_part.ciphertext.data);
    if (t->enc_part2) {
        krb5_enc_tkt_part *e = t->enc_part2;
        krb5_free_keyblock(c, e->session);
        krb5_free_principal(c, e->client);
        free(e->transited.tr_contents.data);
        krb5_free_addresses(c, e->caddrs);
        krb5_free_authdata(c, e->authorization_data);
        free(e);
    }
    free(t);
}
krb5_error_code krb5_copy_ticket(krb5_context c, const krb5_ticket *in, krb5_ticket **out) {
    if (!in || !out) return EINVAL_;
    krb5_ticket *t = calloc(1, sizeof *t);
    if (!t) return ENOMEM_;
    t->magic = in->magic;
    t->enc_part = in->enc_part;
    t->enc_part.ciphertext.data = 0;
    if ((in->server && krb5_copy_principal(c, in->server, &t->server)) || dup_data(&t->enc_part.ciphertext, &in->enc_part.ciphertext)) {
        krb5_free_ticket(c, t); return ENOMEM_;
    }
    if (in->enc_part2) {
        const krb5_enc_tkt_part *e = in->enc_part2;
        krb5_enc_tkt_part *n = calloc(1, sizeof *n);
        if (!n) { krb5_free_ticket(c, t); return ENOMEM_; }
        t->enc_part2 = n;
        n->magic = e->magic; n->flags = e->flags; n->times = e->times; n->transited = e->transited;
        n->transited.tr_contents.data = 0;
        if ((e->session && krb5_copy_keyblock(c, e->session, &n->session)) || (e->client && krb5_copy_principal(c, e->client, &n->client))
            || dup_data(&n->transited.tr_contents, &e->transited.tr_contents) || krb5_copy_addresses(c, e->caddrs, &n->caddrs)
            || krb5_copy_authdata(c, e->authorization_data, &n->authorization_data)) { krb5_free_ticket(c, t); return ENOMEM_; }
    }
    *out = t;
    return 0;
}
void krb5_free_authenticator(krb5_context c, krb5_authenticator *a) {
    if (!a) return;
    krb5_free_principal(c, a->client);
    krb5_free_checksum(c, a->checksum);
    krb5_free_keyblock(c, a->subkey);
    krb5_free_authdata(c, a->authorization_data);
    free(a);
}
krb5_error_code krb5_copy_authenticator(krb5_context c, const krb5_authenticator *in, krb5_authenticator **out) {
    if (!in || !out) return EINVAL_;
    krb5_authenticator *a = calloc(1, sizeof *a);
    if (!a) return ENOMEM_;
    a->magic = in->magic; a->cusec = in->cusec; a->ctime = in->ctime; a->seq_number = in->seq_number;
    if ((in->client && krb5_copy_principal(c, in->client, &a->client)) || (in->checksum && krb5_copy_checksum(c, in->checksum, &a->checksum))
        || (in->subkey && krb5_copy_keyblock(c, in->subkey, &a->subkey)) || krb5_copy_authdata(c, in->authorization_data, &a->authorization_data)) {
        krb5_free_authenticator(c, a); return ENOMEM_;
    }
    *out = a;
    return 0;
}
void krb5_free_ap_rep_enc_part(krb5_context c, krb5_ap_rep_enc_part *p) { if (p) { krb5_free_keyblock(c, p->subkey); free(p); } }
void krb5_free_error(krb5_context c, krb5_error *e) {
    if (!e) return;
    krb5_free_principal(c, e->client);
    krb5_free_principal(c, e->server);
    free(e->text.data);
    free(e->e_data.data);
    free(e);
}

/* ===================================================================================================== tempo */
krb5_error_code krb5_us_timeofday(krb5_context c, krb5_timestamp *sec, krb5_int32 *usec) {
    k5_tv tv;
    if (gettimeofday(&tv, 0)) return EINVAL_;
    long s = tv.sec, u = tv.usec;
    if (c && (c->os_flags & 1)) {                                       /* KRB5_OS_TOFFSET_VALID */
        s += c->time_offset; u += c->usec_offset;
        if (u >= 1000000) { s++; u -= 1000000; } else if (u < 0) { s--; u += 1000000; }
    }
    if (sec) *sec = (krb5_timestamp)s;
    if (usec) *usec = (krb5_int32)u;
    return 0;
}
krb5_error_code krb5_timeofday(krb5_context c, krb5_timestamp *t) { return krb5_us_timeofday(c, t, 0); }
krb5_error_code krb5_set_real_time(krb5_context c, krb5_timestamp sec, krb5_int32 usec) {
    if (!c) return EINVAL_;
    k5_tv tv;
    if (gettimeofday(&tv, 0)) return EINVAL_;
    c->time_offset = sec - (krb5_int32)tv.sec;
    c->usec_offset = usec >= 0 ? usec - tv.usec : 0;
    c->os_flags = (c->os_flags & ~2) | 1;
    return 0;
}
krb5_error_code krb5_get_time_offsets(krb5_context c, krb5_timestamp *sec, krb5_int32 *usec) {
    if (!c) return EINVAL_;
    if (sec) *sec = c->time_offset;
    if (usec) *usec = c->usec_offset;
    return 0;
}
krb5_error_code krb5_timestamp_to_string(krb5_timestamp ts, char *buf, size_t n) {
    long t = ts;
    struct tm_ tm;
    if (!buf || !localtime_r(&t, &tm)) return EINVAL_;
    return strftime(buf, n, "%c", &tm) ? 0 : ENOMEM_;
}
krb5_error_code krb5_timestamp_to_sfstring(krb5_timestamp ts, char *buf, size_t n, char *pad) {
    static const char *fmts[] = {"%c", "%d %b %Y %T", "%x %X", "%d/%m/%Y %R", 0};
    long t = ts;
    struct tm_ tm;
    if (!buf || !localtime_r(&t, &tm)) return EINVAL_;
    for (int i = 0; fmts[i]; i++) {
        size_t k = strftime(buf, n, fmts[i], &tm);
        if (k) {
            if (pad) { while (k + 1 < n) buf[k++] = *pad; buf[k] = 0; }
            return 0;
        }
    }
    return ENOMEM_;
}
krb5_error_code krb5_string_to_timestamp(char *s, krb5_timestamp *out) {
    static const char *fmts[] = {"%c", "%d %b %Y %T", "%x %X", "%d/%m/%Y %R", "%Y%m%d%H%M%S", "%Y.%m.%d.%H.%M.%S",
                                 "%y%m%d%H%M%S", "%y.%m.%d.%H.%M.%S", "%y%m%d%H%M", "%d-%b-%Y:%T", "%d-%b-%Y:%R",
                                 "%d-%b-%Y:%T", "%T", "%R", "%H%M%S", "%H%M", 0};
    if (!s || !out) return EINVAL_;
    long now = time(0);
    struct tm_ base;
    localtime_r(&now, &base);
    for (int i = 0; fmts[i]; i++) {
        struct tm_ tm = base;
        tm.sec = tm.min = tm.hour = 0;
        char *e = strptime(s, fmts[i], &tm);
        if (e && !*e) {
            tm.isdst = -1;
            long t = mktime(&tm);
            if (t == -1) continue;
            *out = (krb5_timestamp)t;
            return 0;
        }
    }
    return EINVAL_;
}
krb5_error_code krb5_deltat_to_string(krb5_deltat d, char *buf, size_t n) {
    if (!buf) return EINVAL_;
    int neg = d < 0;
    long v = neg ? -(long)d : d;
    int days = (int)(v / 86400), hours = (int)(v / 3600 % 24), mins = (int)(v / 60 % 60), secs = (int)(v % 60);
    int k;
    if (days == 0) k = snprintf(buf, n, "%s%d:%02d:%02d", neg ? "-" : "", hours, mins, secs);
    else if (hours || mins || secs) k = snprintf(buf, n, "%s%d %s %02d:%02d:%02d", neg ? "-" : "", days, days > 1 ? "days" : "day", hours, mins, secs);
    else k = snprintf(buf, n, "%s%d %s", neg ? "-" : "", days, days > 1 ? "days" : "day");
    return k < 0 || (size_t)k >= n ? ENOMEM_ : 0;
}
/* aceita "1d 2h 3m 4s" (qualquer subconjunto), "h:m:s", "h:m", "d-h:m:s" e segundos */
krb5_error_code krb5_string_to_deltat(char *s, krb5_deltat *out) {
    if (!s || !out) return KRB5_DELTAT_BADFORMAT;
    while (isspace((unsigned char)*s)) s++;
    if (!*s) return KRB5_DELTAT_BADFORMAT;
    int neg = 0;
    if (*s == '-') { neg = 1; s++; }
    long total = 0;
    const char *p = s;
    if (strchr(p, ':')) {
        long a[4] = {0}; int n = 0; long days = 0;
        const char *dash = strchr(p, '-');
        if (dash) { days = strtol(p, 0, 10); p = dash + 1; }
        while (*p && n < 3) {
            char *e;
            long v = strtol(p, &e, 10);
            if (e == p) return KRB5_DELTAT_BADFORMAT;
            a[n++] = v;
            p = e;
            if (*p == ':') p++;
            else break;
        }
        while (isspace((unsigned char)*p)) p++;
        if (*p) return KRB5_DELTAT_BADFORMAT;
        total = days * 86400 + (n == 3 ? a[0] * 3600 + a[1] * 60 + a[2] : a[0] * 3600 + a[1] * 60);
    } else {
        int any = 0;
        while (*p) {
            while (isspace((unsigned char)*p)) p++;
            if (!*p) break;
            char *e;
            long v = strtol(p, &e, 10);
            if (e == p) return KRB5_DELTAT_BADFORMAT;
            p = e;
            while (isspace((unsigned char)*p)) p++;
            long mul = 1;
            if (*p == 'd') mul = 86400; else if (*p == 'h') mul = 3600; else if (*p == 'm') mul = 60; else if (*p == 's') mul = 1;
            else if (*p) return KRB5_DELTAT_BADFORMAT;
            if (*p) p++;
            total += v * mul;
            any = 1;
        }
        if (!any) return KRB5_DELTAT_BADFORMAT;
    }
    if (total > 0x7fffffffL) return KRB5_DELTAT_BADFORMAT;
    *out = (krb5_deltat)(neg ? -total : total);
    return 0;
}

/* ===================================================================================================== nomes de tipos */
typedef struct { i32 v; const char *name, *alias1, *alias2, *desc; } k5_name;
static const k5_name enctypes[] = {
    {18, "aes256-cts-hmac-sha1-96", "aes256-cts", 0, "AES-256 CTS mode with 96-bit SHA-1 HMAC"},
    {17, "aes128-cts-hmac-sha1-96", "aes128-cts", 0, "AES-128 CTS mode with 96-bit SHA-1 HMAC"},
    {23, "arcfour-hmac", "rc4-hmac", "arcfour-hmac-md5", "ArcFour with HMAC/md5"},
    {24, "arcfour-hmac-exp", "rc4-hmac-exp", "arcfour-hmac-md5-exp", "Exportable ArcFour with HMAC/md5"},
    {16, "des3-cbc-sha1", "des3-hmac-sha1", "des3-cbc-sha1-kd", "Triple DES cbc mode with HMAC/sha1"},
    {1, "des-cbc-crc", 0, 0, "DES cbc mode with CRC-32"},
    {2, "des-cbc-md4", 0, 0, "DES cbc mode with RSA-MD4"},
    {3, "des-cbc-md5", "des", 0, "DES cbc mode with RSA-MD5"},
    {0, 0, 0, 0, 0}};
static const k5_name cksumtypes[] = {
    {1, "crc32", 0, 0, "CRC-32"}, {2, "md4", 0, 0, "RSA-MD4"}, {3, "md4-des", 0, 0, "RSA-MD4 with DES cbc mode"},
    {4, "des-cbc", 0, 0, "DES cbc mode"}, {7, "md5", 0, 0, "RSA-MD5"}, {8, "md5-des", 0, 0, "RSA-MD5 with DES cbc mode"},
    {9, "sha", 0, 0, "NIST-SHA"}, {12, "hmac-sha1-des3-kd", 0, 0, "HMAC-SHA1 DES3 key"},
    {15, "hmac-sha1-96-aes128", 0, 0, "HMAC-SHA1 AES128 key"}, {16, "hmac-sha1-96-aes256", 0, 0, "HMAC-SHA1 AES256 key"},
    {-138, "hmac-md5-rc4", "hmac-md5-enc", "hmac-md5-earcfour", "Microsoft HMAC MD5 (RC4 key)"},
    {0, 0, 0, 0, 0}};
static const k5_name salttypes[] = {
    {0, "normal", 0, 0, "Version 5"}, {1, "v4", 0, 0, "Version 4"}, {2, "norealm", 0, 0, "Version 5 - No Realm"},
    {3, "onlyrealm", 0, 0, "Version 5 - Realm Only"}, {4, "special", 0, 0, "Special"}, {5, "afs3", 0, 0, "AFS version 3"},
    {0, 0, 0, 0, 0}};
static krb5_error_code name_to_string(const k5_name *t, i32 v, char *buf, size_t n) {
    for (; t->name; t++)
        if (t->v == v) {
            if (strlen(t->desc) + 1 > n) return ENOMEM_;
            strcpy(buf, t->desc);
            return 0;
        }
    return EINVAL_;
}
static krb5_error_code string_to_name(const k5_name *t, const char *s, i32 *out) {
    if (!s || !out) return EINVAL_;
    for (; t->name; t++)
        if (!strcasecmp(s, t->name) || (t->alias1 && !strcasecmp(s, t->alias1)) || (t->alias2 && !strcasecmp(s, t->alias2))
            || !strcasecmp(s, t->desc)) { *out = t->v; return 0; }
    return EINVAL_;
}
krb5_error_code krb5_enctype_to_string(krb5_enctype e, char *buf, size_t n) { return buf ? name_to_string(enctypes, e, buf, n) : EINVAL_; }
krb5_error_code krb5_cksumtype_to_string(krb5_cksumtype e, char *buf, size_t n) { return buf ? name_to_string(cksumtypes, e, buf, n) : EINVAL_; }
krb5_error_code krb5_salttype_to_string(krb5_int32 e, char *buf, size_t n) { return buf ? name_to_string(salttypes, e, buf, n) : EINVAL_; }
krb5_error_code krb5_string_to_enctype(char *s, krb5_enctype *out) { return string_to_name(enctypes, s, out); }
krb5_error_code krb5_string_to_cksumtype(char *s, krb5_cksumtype *out) { return string_to_name(cksumtypes, s, out); }
krb5_error_code krb5_string_to_salttype(char *s, krb5_int32 *out) { return string_to_name(salttypes, s, out); }

/* tipos de cifra: o que o perfil permite (permitted_enctypes / default_tgs_enctypes), senão os que o mOS cifra */
static krb5_error_code etype_list(krb5_context c, const char *key, krb5_enctype **out) {
    char *v = 0;
    if (c) profile_get_string(c->profile, "libdefaults", key, 0, 0, &v);
    krb5_enctype *l = calloc(16, sizeof *l);
    if (!l) { free(v); return ENOMEM_; }
    int n = 0;
    if (v) {
        for (char *s = v, *e; s && n < 15; s = e) {
            while (*s == ' ' || *s == ',' || *s == '\t') s++;
            if (!*s) break;
            e = s;
            while (*e && *e != ' ' && *e != ',' && *e != '\t') e++;
            char ch = *e; *e = 0;
            krb5_enctype et;
            if (!krb5_string_to_enctype(s, &et)) { int dup = 0; for (int i = 0; i < n; i++) if (l[i] == et) dup = 1; if (!dup) l[n++] = et; }
            *e = ch;
            if (!*e) e = 0;
        }
        free(v);
    }
    if (!n) { l[n++] = 18; l[n++] = 17; l[n++] = 23; }
    l[n] = 0;
    *out = l;
    return 0;
}
krb5_error_code krb5_get_permitted_enctypes(krb5_context c, krb5_enctype **out) {
    if (!c || !out) return EINVAL_;
    return etype_list(c, "permitted_enctypes", out);
}
krb5_error_code krb5_set_default_tgs_enctypes(krb5_context c, const krb5_enctype *list) {
    if (!c) return EINVAL_;
    free(c->tgs_etypes);
    c->tgs_etypes = 0;
    if (!list) return 0;                                                 /* NULL = volta ao do perfil */
    int n = 0; while (list[n]) n++;
    c->tgs_etypes = malloc(((size_t)n + 1) * sizeof *list);
    if (!c->tgs_etypes) return ENOMEM_;
    memcpy(c->tgs_etypes, list, ((size_t)n + 1) * sizeof *list);
    return 0;
}
