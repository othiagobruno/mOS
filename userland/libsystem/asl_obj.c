/*
 * mOS libSystem — asl(3), a parte de objetos (asl.h do macOS 10.10+): retain/release, tipo, listas (ASL_TYPE_LIST),
 * iteração, asl_match, asl_format, saídas por descritor (asl_add_output_file), asl_log_descriptor, arquivos
 * auxiliares e o par _asl_evaluate_send/_asl_lib_log da macro ASL_PREFILTER_LOG.
 * Mensagem, cliente e busca ficam em oslog.c; os layouts estão em asl_tipos.h.
 * O mOS não tem o banco binário do ASL (/var/log/asl): asl_open_path devolve NULL e as mensagens de outros
 * processos são lidas pelo `log show`.
 */
#include "sys.h"
#include <stdarg.h>
#include "asl_tipos.h"

void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
char *strdup(const char *s);
size_t strlcpy(char *d, const char *s, size_t n);
int snprintf(char *b, size_t n, const char *fmt, ...);
long strtol(const char *s, char **e, int b);
long time(long *t);
int getpid(void);
int gethostname(char *b, size_t n);
const char *getprogname(void);
long write(int fd, const void *b, size_t n);
long read(int fd, void *b, size_t n);
int close(int fd);
int pipe(int fd[2]);
int dup2(int a, int b);
int mkstemp(char *t);
struct tm_ { int sec, min, hour, mday, mon, year, wday, yday, isdst; long gmtoff; const char *zone; };
struct tm_ *gmtime_r(const long *t, struct tm_ *r);
struct tm_ *localtime_r(const long *t, struct tm_ *r);
size_t strftime(char *b, size_t n, const char *fmt, const struct tm_ *t);
int pthread_create(void **t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_detach(void *t);

void *asl_new(unsigned type);
void *asl_open(const char *ident, const char *facility, unsigned opts);
int asl_set(void *msg, const char *key, const char *val);
int asl_set_query(void *msg, const char *key, const char *val, unsigned op);
const char *asl_get(void *msg, const char *key);
void asl_release(void *o);
int asl_log(void *client, void *msg, int level, const char *fmt, ...);
int asl_vlog(void *client, void *msg, int level, const char *fmt, va_list ap);
int asl_send(void *client, void *msg);
void *asl_search(void *client, void *query);
int asl_add_output_file(void *client, int fd, const char *mf, const char *tf, int filter, int encoding);
int cx_asl_casa(const char *v, const char *q, unsigned op);
void *cx_asl_copia(const void *m);

enum { T_MSG = 0, T_QUERY = 1, T_LIST = 2, T_CLIENT = 5, T_UNDEF = 0xffffffffu };
static int eh(const void *o, const char *m) { return o && !memcmp(o, m, 4); }

/* ================================================================ retain / release / tipo */
void *asl_retain(void *o) {
    if (eh(o, "aslm")) ((aslmsg_t *)o)->rc++;
    else if (eh(o, "aslc")) ((aslclient_t *)o)->rc++;
    else if (eh(o, "aslr")) ((aslresp_t *)o)->rc++;
    return o;
}
/* chamado pelo asl_release de oslog.c: 1 = ainda havia referência extra (só decrementou) */
int cx_asl_solta_ref(void *o) {
    int *rc = eh(o, "aslm") ? &((aslmsg_t *)o)->rc : eh(o, "aslc") ? &((aslclient_t *)o)->rc : eh(o, "aslr") ? &((aslresp_t *)o)->rc : 0;
    if (rc && *rc > 0) { (*rc)--; return 1; }
    return 0;
}
unsigned asl_get_type(void *o) {
    if (eh(o, "aslm")) return ((aslmsg_t *)o)->tipo;
    if (eh(o, "aslc")) return T_CLIENT;
    if (eh(o, "aslr")) return T_LIST;
    return T_UNDEF;
}

/* ================================================================ chaves de uma mensagem */
const char *asl_key(void *msg, u32 n) {
    aslmsg_t *m = msg;
    return eh(m, "aslm") && n < (u32)m->n ? m->k[n] : 0;
}
int asl_fetch_key_val_op(void *msg, u32 n, const char **key, const char **val, u32 *op) {
    aslmsg_t *m = msg;
    if (!eh(m, "aslm") || n >= (u32)m->n) return -1;
    if (key) *key = m->k[n];
    if (val) *val = m->v[n];
    if (op) *op = m->op[n];
    return 0;
}

/* ================================================================ listas (ASL_TYPE_LIST) */
void *cx_asl_nova_lista(void) {
    aslresp_t *l = calloc(1, sizeof *l);
    if (!l) return 0;
    memcpy(l->magic, "aslr", 4);
    l->cap = 16;
    l->m = calloc((size_t)l->cap, sizeof *l->m);
    if (!l->m) { free(l); return 0; }
    return l;
}
static int lista_poe(aslresp_t *l, aslmsg_t *m, int no_inicio) {
    if (l->n == l->cap) {
        int nc = l->cap ? l->cap * 2 : 16;
        aslmsg_t **nm = realloc(l->m, (size_t)nc * sizeof *nm);
        if (!nm) return -1;
        l->m = nm; l->cap = nc;
    }
    if (no_inicio) { for (int i = l->n; i > 0; i--) l->m[i] = l->m[i - 1]; l->m[0] = m; if (l->i > 0) l->i++; }
    else l->m[l->n] = m;
    l->n++;
    return 0;
}
/* a lista guarda cópias (o release da lista libera cada mensagem, oslog.c aslresponse_free) */
static void junta(void *obj, void *add, int no_inicio) {
    if (eh(obj, "aslr")) {
        aslresp_t *l = obj;
        if (eh(add, "aslm")) { aslmsg_t *c = cx_asl_copia(add); if (c && lista_poe(l, c, no_inicio)) asl_release(c); }
        else if (eh(add, "aslr")) {
            aslresp_t *o = add;
            if (no_inicio) { for (int i = o->n - 1; i >= 0; i--) { aslmsg_t *c = cx_asl_copia(o->m[i]); if (c && lista_poe(l, c, 1)) asl_release(c); } }
            else for (int i = 0; i < o->n; i++) { aslmsg_t *c = cx_asl_copia(o->m[i]); if (c && lista_poe(l, c, 0)) asl_release(c); }
        }
    } else if (eh(obj, "aslm") && eh(add, "aslm")) {
        /* mensagem + mensagem: as chaves de add que obj ainda não tem (append e prepend dão o mesmo em um dicionário) */
        aslmsg_t *d = obj, *s = add;
        for (int i = 0; i < s->n; i++) if (!asl_get(d, s->k[i])) asl_set_query(d, s->k[i], s->v[i], s->op[i]);
    } else if (eh(obj, "aslc") && eh(add, "aslm")) {
        asl_send(obj, add);   /* em um cliente, acrescentar é mandar a mensagem */
    }
}
void asl_append(void *obj, void *add) { junta(obj, add, 0); }
void asl_prepend(void *obj, void *add) { junta(obj, add, 1); }
size_t asl_count(void *obj) {
    if (eh(obj, "aslr")) return (size_t)((aslresp_t *)obj)->n;
    if (eh(obj, "aslm")) return (size_t)((aslmsg_t *)obj)->n;
    return 0;
}
void *asl_get_index(void *list, size_t i) {
    aslresp_t *l = list;
    return eh(l, "aslr") && i < (size_t)l->n ? l->m[i] : 0;
}
void asl_remove_index(void *list, size_t i) {
    aslresp_t *l = list;
    if (!eh(l, "aslr") || i >= (size_t)l->n) return;
    asl_release(l->m[i]);
    for (int k = (int)i; k + 1 < l->n; k++) l->m[k] = l->m[k + 1];
    l->n--;
    if (l->i > (int)i) l->i--;
}
/* posição: 0 = início, SIZE_MAX = fim (asl_prev volta a partir do último) */
void asl_reset_iteration(void *obj, size_t pos) {
    aslresp_t *l = obj;
    if (!eh(l, "aslr")) return;
    l->i = pos > (size_t)l->n ? l->n : (int)pos;
}
void *asl_prev(void *obj) {
    aslresp_t *l = obj;
    if (!eh(l, "aslr") || l->i <= 0) return 0;
    return l->m[--l->i];
}

/* ================================================================ asl_match */
static int casa_consulta(aslmsg_t *m, aslmsg_t *q) {
    for (int i = 0; i < q->n; i++) {
        unsigned op = q->op[i] ? q->op[i] : 1;
        if ((op & 7) == 7) { if (!asl_get(m, q->k[i])) return 0; continue; }   /* ASL_QUERY_OP_TRUE: basta ter a chave */
        const char *v = asl_get(m, q->k[i]);
        if (!v || !cx_asl_casa(v, q->v[i], op)) return 0;
    }
    return 1;
}
static int casa_alguma(aslmsg_t *m, void *querylist) {
    if (!querylist) return 1;
    if (eh(querylist, "aslm")) return casa_consulta(m, querylist);
    aslresp_t *ql = querylist;
    if (!eh(ql, "aslr") || !ql->n) return 1;
    for (int i = 0; i < ql->n; i++) if (casa_consulta(m, ql->m[i])) return 1;
    return 0;
}
/* data: lista, mensagem ou cliente (num cliente a fonte é o histórico do processo, o mesmo do asl_search).
 * duration (ms de espera por mensagens novas) não se aplica a uma lista fechada. */
void *asl_match(void *data, void *querylist, size_t *last, size_t start, size_t count, u32 duration, i32 direction) {
    (void)duration;
    aslresp_t *fonte = 0;
    int temp = 0;
    if (eh(data, "aslr")) fonte = data;
    else if (eh(data, "aslc") || !data) { fonte = asl_search(data, 0); temp = 1; }
    else if (eh(data, "aslm")) {
        aslresp_t *r = cx_asl_nova_lista();
        if (r && casa_alguma(data, querylist)) { aslmsg_t *c = cx_asl_copia(data); if (c) lista_poe(r, c, 0); }
        if (last) *last = 0;
        return r;
    }
    if (!fonte) return 0;
    aslresp_t *r = cx_asl_nova_lista();
    if (r) {
        long passo = direction < 0 ? -1 : 1;
        long i = (long)(start > (size_t)fonte->n ? (direction < 0 ? (size_t)fonte->n - 1 : (size_t)fonte->n) : start);
        if (direction < 0 && start == (size_t)-1) i = fonte->n - 1;
        for (; i >= 0 && i < fonte->n; i += passo) {
            if (casa_alguma(fonte->m[i], querylist)) {
                aslmsg_t *c = cx_asl_copia(fonte->m[i]);
                if (c) lista_poe(r, c, 0);
                if (last) *last = (size_t)i;
                if (count && (size_t)r->n >= count) break;
            }
        }
    }
    if (temp) asl_release(fonte);
    return r;
}

/* ================================================================ asl_format */
typedef struct { char *b; size_t n, cap; } sb_t;
static void sb_c(sb_t *s, char c) {
    if (s->n + 2 > s->cap) {
        size_t nc = s->cap ? s->cap * 2 : 256;
        char *nb = realloc(s->b, nc);
        if (!nb) return;
        s->b = nb; s->cap = nc;
    }
    s->b[s->n++] = c; s->b[s->n] = 0;
}
static void sb_s(sb_t *s, const char *t) { while (t && *t) sb_c(s, *t++); }
/* codificação: SAFE troca quebras de linha por "\n\t" e controle por ^X; ASL usa a notação do vis (\\, \n, \M-...);
 * XML escapa &, <, >, ", ' */
static void sb_cod(sb_t *s, const char *t, unsigned cod) {
    for (const unsigned char *p = (const unsigned char *)(t ? t : ""); *p; p++) {
        unsigned c = *p;
        if (cod == 3) {
            if (c == '&') sb_s(s, "&amp;"); else if (c == '<') sb_s(s, "&lt;"); else if (c == '>') sb_s(s, "&gt;");
            else if (c == '"') sb_s(s, "&quot;"); else if (c == '\'') sb_s(s, "&apos;"); else sb_c(s, (char)c);
        } else if (cod == 1) {
            if (c == '\n') { sb_c(s, '\n'); sb_c(s, '\t'); }
            else if (c < 0x20 && c != '\t') { sb_c(s, '^'); sb_c(s, (char)(c + 0x40)); }
            else if (c == 0x7f) sb_s(s, "^?");
            else sb_c(s, (char)c);
        } else if (cod == 2) {
            if (c == '\\') sb_s(s, "\\\\");
            else if (c == '\n') sb_s(s, "\\n");
            else if (c == '\t') sb_s(s, "\\t");
            else if (c >= 0x80) { sb_s(s, "\\M"); c &= 0x7f; if (c < 0x20) { sb_c(s, '^'); sb_c(s, (char)(c + 0x40)); } else { sb_c(s, '-'); sb_c(s, (char)c); } }
            else if (c < 0x20 || c == 0x7f) { sb_c(s, '\\'); sb_c(s, '^'); sb_c(s, c == 0x7f ? '?' : (char)(c + 0x40)); }
            else sb_c(s, (char)c);
        } else sb_c(s, (char)c);
    }
}
static void sb_tempo(sb_t *s, const char *v, const char *tf) {
    char *e; long t = v ? strtol(v, &e, 10) : 0;
    if (!v || e == v) { sb_s(s, v ? v : "0"); return; }
    char b[64]; struct tm_ tm;
    if (!tf || !strcmp(tf, "sec") || !strcmp(tf, "raw")) { snprintf(b, sizeof b, "%ld", t); sb_s(s, b); return; }
    if (!strcmp(tf, "utc") || !strcmp(tf, "zulu")) { gmtime_r(&t, &tm); strftime(b, sizeof b, "%Y-%m-%d %H:%M:%SZ", &tm); }
    else if (!strcmp(tf, "iso8601")) { localtime_r(&t, &tm); strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%S%z", &tm); }
    else { localtime_r(&t, &tm); strftime(b, sizeof b, "%b %e %H:%M:%S", &tm); }   /* "lcl" e o padrão */
    sb_s(s, b);
}
static const char *const nivel_nome[8] = {"Emergency", "Alert", "Critical", "Error", "Warning", "Notice", "Info", "Debug"};
static void sb_val(sb_t *s, aslmsg_t *m, const char *k, const char *tf, unsigned cod) {
    const char *v = asl_get(m, k);
    if (!strcmp(k, "Time")) { sb_tempo(s, v, tf); return; }
    sb_cod(s, v ? v : "", cod);
}
static void sb_cabeca(sb_t *s, aslmsg_t *m, const char *tf, int com_nivel) {
    char host[256] = "localhost";
    const char *h = asl_get(m, "Host");
    if (!h) { if (gethostname(host, sizeof host) == 0) h = host; else h = "localhost"; }
    sb_val(s, m, "Time", tf, 0); sb_c(s, ' ');
    sb_s(s, h); sb_c(s, ' ');
    const char *sn = asl_get(m, "Sender"), *pid = asl_get(m, "PID");
    sb_s(s, sn ? sn : "unknown");
    if (pid) { sb_c(s, '['); sb_s(s, pid); sb_c(s, ']'); }
    if (com_nivel) {
        const char *l = asl_get(m, "Level");
        long n = l ? strtol(l, 0, 10) : 5;
        sb_s(s, " <"); sb_s(s, n >= 0 && n < 8 ? nivel_nome[n] : "Unknown"); sb_c(s, '>');
    }
    sb_s(s, ": ");
}
char *asl_format(void *msg, const char *mf, const char *tf, u32 cod) {
    aslmsg_t *m = msg;
    if (!eh(m, "aslm")) return 0;
    sb_t s = {0, 0, 0};
    if (!mf) mf = "std";
    if (!strcmp(mf, "std") || !strcmp(mf, "bsd")) {
        sb_cabeca(&s, m, tf, mf[0] == 's');
        sb_val(&s, m, "Message", tf, cod);
    } else if (!strcmp(mf, "msg")) {
        sb_val(&s, m, "Message", tf, cod);
    } else if (!strcmp(mf, "raw")) {
        for (int i = 0; i < m->n; i++) {
            if (i) sb_c(&s, ' ');
            sb_c(&s, '['); sb_cod(&s, m->k[i], cod ? cod : 2); sb_c(&s, ' ');
            if (!strcmp(m->k[i], "Time") && tf && strcmp(tf, "sec")) sb_tempo(&s, m->v[i], tf); else sb_cod(&s, m->v[i], cod ? cod : 2);
            sb_c(&s, ']');
        }
    } else if (!strcmp(mf, "xml")) {
        sb_s(&s, "\t<dict>\n");
        for (int i = 0; i < m->n; i++) {
            sb_s(&s, "\t\t<key>"); sb_cod(&s, m->k[i], 3); sb_s(&s, "</key>\n\t\t<string>");
            sb_cod(&s, m->v[i], 3); sb_s(&s, "</string>\n");
        }
        sb_s(&s, "\t</dict>");
    } else {
        /* formato livre: $Chave, $(Chave) e $((Chave)(fmt)) não; \$ e $$ dão um '$' */
        for (const char *p = mf; *p; p++) {
            if (*p == '\\' && p[1]) { p++; sb_c(&s, *p == 'n' ? '\n' : *p == 't' ? '\t' : *p); continue; }
            if (*p != '$') { sb_c(&s, *p); continue; }
            if (p[1] == '$') { sb_c(&s, '$'); p++; continue; }
            char k[128]; int n = 0;
            if (p[1] == '(') {
                const char *q = p + 2;
                while (*q && *q != ')' && n < 127) k[n++] = *q++;
                k[n] = 0;
                p = *q ? q : q - 1;
            } else {
                const char *q = p + 1;
                while (*q && *q != ' ' && *q != '\t' && *q != '$' && *q != '\\' && *q != ']' && *q != ':' && n < 127) k[n++] = *q++;
                k[n] = 0;
                p = q - 1;
            }
            if (n) sb_val(&s, m, k, tf, cod); else sb_c(&s, '$');
        }
    }
    sb_c(&s, '\n');
    return s.b;
}

/* ================================================================ saídas por descritor (cliente) */
static aslmsg_t *msg_completa(aslclient_t *c, aslmsg_t *base, int level, const char *texto) {
    aslmsg_t *m = base ? cx_asl_copia(base) : asl_new(0);
    if (!m) return 0;
    char b[32];
    if (!asl_get(m, "Time")) { snprintf(b, sizeof b, "%ld", time(0)); asl_set(m, "Time", b); }
    if (!asl_get(m, "PID")) { snprintf(b, sizeof b, "%d", getpid()); asl_set(m, "PID", b); }
    snprintf(b, sizeof b, "%d", level & 7); asl_set(m, "Level", b);
    if (!asl_get(m, "Sender")) asl_set(m, "Sender", c && c->ident[0] ? c->ident : getprogname());
    if (!asl_get(m, "Facility")) asl_set(m, "Facility", c && c->facility[0] ? c->facility : "user");
    if (texto) asl_set(m, "Message", texto);
    return m;
}
/* chamado pelo asl_vlog de oslog.c depois do envio ao logd */
void cx_asl_escreve_saidas(void *client, void *msg, int level, const char *texto) {
    aslclient_t *c = client;
    if (!eh(c, "aslc") || !c->nsaidas) return;
    aslmsg_t *m = msg_completa(c, eh(msg, "aslm") ? msg : 0, level, texto);
    if (!m) return;
    for (int i = 0; i < c->nsaidas; i++) {
        asl_saida_t *s = &c->saidas[i];
        if (!(s->filtro & (1 << (level & 7)))) continue;
        char *t = asl_format(m, s->fmt_msg, s->fmt_tempo, s->cod);
        if (t) { write(s->fd, t, strlen(t)); free(t); }
    }
    asl_release(m);
}
int asl_set_output_file_filter(void *client, int fd, int filter) {
    aslclient_t *c = client;
    if (!eh(c, "aslc")) return -1;
    for (int i = 0; i < c->nsaidas; i++) if (c->saidas[i].fd == fd) { int velho = c->saidas[i].filtro; c->saidas[i].filtro = filter; return velho; }
    return -1;
}
/* ASL_OPT_NO_REMOTE (4): as mensagens vão só para o descritor, no formato texto padrão do asl (não no binário do ASL) */
void *asl_open_from_file(int fd, const char *ident, const char *facility) {
    aslclient_t *c = asl_open(ident, facility, 4);
    if (!c) return 0;
    if (asl_add_output_file(c, fd, "std", "lcl", 0xff, 1) != 0) { asl_release(c); return 0; }
    return c;
}
/* não há arquivos nem store do ASL no mOS para abrir (ENOENT, como um caminho que não existe) */
void *asl_open_path(const char *path, u32 opts) { (void)path; (void)opts; cx_errno = CX_ENOENT; return 0; }

/* ================================================================ ASL_PREFILTER_LOG */
/* avaliação: bit 0x100 = mandar, bits 0-2 = nível. Passa se o nível está no filtro do cliente ou se o cliente
 * ecoa no stderr/descritores (o filtro só vale para o envio ao servidor, como no asl) */
u32 _asl_evaluate_send(void *client, void *msg, int level) {
    (void)msg;
    aslclient_t *c = client;
    int filtro = eh(c, "aslc") ? c->filter : 0xff;
    int passa = (filtro & (1 << (level & 7))) || (eh(c, "aslc") && ((c->opts & 1) || c->nsaidas));
    return passa ? 0x100u | (u32)(level & 7) : 0;
}
int _asl_lib_log(void *client, u32 eval, void *msg, const char *fmt, ...) {
    if (!eval) return 0;
    va_list ap; va_start(ap, fmt);
    int r = asl_vlog(client, msg, (int)(eval & 7), fmt, ap);
    va_end(ap);
    return r;
}

/* ================================================================ arquivos auxiliares */
/* o arquivo vai para /tmp; ao fechar, uma mensagem com ASLAuxTitle/ASLAuxUTI/ASLAuxURL (file://) é mandada */
typedef struct { int fd; aslmsg_t *m; char caminho[64]; } aux_t;
static aux_t auxs[16];
static volatile int aux_lk;
int asl_log_auxiliary_location(void *msg, const char *title, const char *uti, const char *url) {
    if (!title || !url) return -1;
    aslmsg_t *m = msg_completa(0, eh(msg, "aslm") ? msg : 0, 5, 0);
    if (!m) return -1;
    asl_set(m, "ASLAuxTitle", title);
    if (uti) asl_set(m, "ASLAuxUTI", uti);
    asl_set(m, "ASLAuxURL", url);
    if (!asl_get(m, "Message")) asl_set(m, "Message", title);
    int r = asl_send(0, m);
    asl_release(m);
    return r;
}
int asl_create_auxiliary_file(void *msg, const char *title, const char *uti, int *out) {
    if (!title || !out) return -1;
    char caminho[64] = "/tmp/asl_aux.XXXXXX";
    int fd = mkstemp(caminho);
    if (fd < 0) return -1;
    aslmsg_t *m = msg_completa(0, eh(msg, "aslm") ? msg : 0, 5, 0);
    if (!m) { close(fd); return -1; }
    asl_set(m, "ASLAuxTitle", title);
    if (uti) asl_set(m, "ASLAuxUTI", uti);
    while (__sync_lock_test_and_set(&aux_lk, 1)) __builtin_ia32_pause();
    int k = -1;
    for (int i = 0; i < 16 && k < 0; i++) if (!auxs[i].m) k = i;
    if (k >= 0) { auxs[k].fd = fd; auxs[k].m = m; strlcpy(auxs[k].caminho, caminho, sizeof auxs[k].caminho); }
    __sync_lock_release(&aux_lk);
    if (k < 0) { asl_release(m); close(fd); return -1; }
    *out = fd;
    return 0;
}
int asl_close_auxiliary_file(int fd) {
    aux_t a = {0, 0, {0}};
    while (__sync_lock_test_and_set(&aux_lk, 1)) __builtin_ia32_pause();
    for (int i = 0; i < 16; i++) if (auxs[i].m && auxs[i].fd == fd) { a = auxs[i]; auxs[i].m = 0; break; }
    __sync_lock_release(&aux_lk);
    if (!a.m) return -1;
    int r = close(fd);
    char url[96];
    snprintf(url, sizeof url, "file://%s", a.caminho);
    asl_set(a.m, "ASLAuxURL", url);
    if (!asl_get(a.m, "Message")) asl_set(a.m, "Message", asl_get(a.m, "ASLAuxTitle"));
    asl_send(0, a.m);
    asl_release(a.m);
    return r < 0 ? -1 : 0;
}

/* ================================================================ asl_log_descriptor */
/* uma thread lê o descritor e manda cada linha com asl_log; READ lê o descritor dado; WRITE troca o descritor por
 * um pipe (dup2 no mesmo número) e lê a outra ponta. A thread termina no EOF. */
typedef struct { void *client; aslmsg_t *m; int level, fd; } desc_t;
static void *le_linhas(void *arg) {
    desc_t *d = arg;
    char buf[2048]; size_t n = 0;
    for (;;) {
        long r = read(d->fd, buf + n, sizeof buf - 1 - n);
        if (r <= 0) break;
        n += (size_t)r;
        size_t ini = 0;
        for (size_t i = 0; i < n; i++) if (buf[i] == '\n') {
            buf[i] = 0;
            if (i > ini) asl_log(d->client, d->m, d->level, "%s", buf + ini);
            ini = i + 1;
        }
        if (ini) { for (size_t i = ini; i < n; i++) buf[i - ini] = buf[i]; n -= ini; }
        else if (n == sizeof buf - 1) { buf[n] = 0; asl_log(d->client, d->m, d->level, "%s", buf); n = 0; }
    }
    if (n) { buf[n] = 0; asl_log(d->client, d->m, d->level, "%s", buf); }
    close(d->fd);
    if (d->m) asl_release(d->m);
    free(d);
    return 0;
}
int asl_log_descriptor(void *client, void *msg, int level, int fd, u32 tipo) {
    if (fd < 0 || (tipo != 1 && tipo != 2)) return -1;
    desc_t *d = calloc(1, sizeof *d);
    if (!d) return -1;
    d->client = client;
    d->m = eh(msg, "aslm") ? cx_asl_copia(msg) : 0;
    d->level = level;
    if (tipo == 1) d->fd = fd;
    else {
        int p[2];
        if (pipe(p) != 0) { if (d->m) asl_release(d->m); free(d); return -1; }
        if (dup2(p[1], fd) < 0) { close(p[0]); close(p[1]); if (d->m) asl_release(d->m); free(d); return -1; }
        close(p[1]);
        d->fd = p[0];
    }
    void *t;
    if (pthread_create(&t, 0, le_linhas, d) != 0) { close(d->fd); if (d->m) asl_release(d->m); free(d); return -1; }
    pthread_detach(t);
    return 0;
}
