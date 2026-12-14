/*
 * mOS libSystem — libapr-1 (APR 1.7 do macOS), núcleo: alocador de nós, pools hierárquicos com cleanups, userdata e
 * subprocessos, apr_initialize/terminate, cópias de cadeia no pool (apr_pstr*) e as operações atômicas.
 * Código original do mOS escrito a partir das declarações públicas do APR (apr_allocator.h, apr_pools.h...).
 */
#include "apr_onda12_n.h"

/* ================================================================ alocador */
#define AL_UNIDADE 4096u                 /* os nós crescem de 4 KiB em 4 KiB */
#define AL_MINIMO 8192u                  /* o menor nó tem 8 KiB, como no APR */
#define AL_FILAS 20                      /* filas por índice exato; acima disso, uma fila só */

struct apr_allocator_t {
    apr_memnode_t *livres[AL_FILAS + 1];
    apr_uint32_t max_livre;              /* em unidades; 0 = sem limite */
    apr_uint32_t livre_atual;            /* unidades guardadas nas filas */
    apr_pool_t *dono;
    apr_thread_mutex_t *mutex;
};

apr_status_t apr_allocator_create(apr_allocator_t **allocator) {
    apr_allocator_t *a = calloc(1, sizeof *a);
    *allocator = a;
    return a ? APR_SUCCESS : APR_ENOMEM;
}

void apr_allocator_destroy(apr_allocator_t *a) {
    for (int i = 0; i <= AL_FILAS; i++) {
        apr_memnode_t *n = a->livres[i];
        while (n) { apr_memnode_t *p = n->next; free(n); n = p; }
    }
    free(a);
}

apr_size_t apr_allocator_align(apr_allocator_t *a, apr_size_t size) {
    (void)a;
    apr_size_t t = APR_ALIGN(size + APR_MEMNODE_T_SIZE, AL_UNIDADE);
    if (t < size) return 0;                                       /* estouro */
    return t < AL_MINIMO ? AL_MINIMO : t;
}

static void al_trava(apr_allocator_t *a) { if (a->mutex) apr_thread_mutex_lock(a->mutex); }
static void al_solta(apr_allocator_t *a) { if (a->mutex) apr_thread_mutex_unlock(a->mutex); }

apr_memnode_t *apr_allocator_alloc(apr_allocator_t *a, apr_size_t size) {
    apr_size_t t = apr_allocator_align(a, size);
    if (!t) return NULL;
    apr_uint32_t idx = (apr_uint32_t)(t / AL_UNIDADE) - 1;
    apr_memnode_t *n = NULL;
    al_trava(a);
    if (idx < AL_FILAS) {
        if ((n = a->livres[idx])) a->livres[idx] = n->next;
    } else {
        apr_memnode_t **pp = &a->livres[AL_FILAS];
        for (; *pp; pp = &(*pp)->next)
            if ((*pp)->index >= idx) { n = *pp; *pp = n->next; break; }
    }
    if (n) a->livre_atual -= n->index + 1;
    al_solta(a);
    if (!n) {
        n = malloc(t);
        if (!n) return NULL;
        n->index = idx;
        n->endp = (char *)n + t;
    }
    n->next = NULL;
    n->ref = NULL;
    n->first_avail = (char *)n + APR_MEMNODE_T_SIZE;
    n->free_index = (apr_uint32_t)((n->endp - n->first_avail) / AL_UNIDADE);
    return n;
}

void apr_allocator_free(apr_allocator_t *a, apr_memnode_t *node) {
    apr_memnode_t *soltar = NULL;
    al_trava(a);
    while (node) {
        apr_memnode_t *prox = node->next;
        if (a->max_livre && a->livre_atual + node->index + 1 > a->max_livre) {
            node->next = soltar; soltar = node;                   /* acima do limite: volta para o sistema */
        } else {
            int f = node->index < AL_FILAS ? (int)node->index : AL_FILAS;
            node->next = a->livres[f]; a->livres[f] = node;
            a->livre_atual += node->index + 1;
        }
        node = prox;
    }
    al_solta(a);
    while (soltar) { apr_memnode_t *p = soltar->next; free(soltar); soltar = p; }
}

void apr_allocator_owner_set(apr_allocator_t *a, apr_pool_t *pool) { a->dono = pool; }
apr_pool_t *apr_allocator_owner_get(apr_allocator_t *a) { return a->dono; }
void apr_allocator_mutex_set(apr_allocator_t *a, apr_thread_mutex_t *m) { a->mutex = m; }
apr_thread_mutex_t *apr_allocator_mutex_get(apr_allocator_t *a) { return a->mutex; }

void apr_allocator_max_free_set(apr_allocator_t *a, apr_size_t size) {
    apr_size_t u = APR_ALIGN(size, AL_UNIDADE) / AL_UNIDADE;
    al_trava(a);
    a->max_livre = (apr_uint32_t)u;
    /* o excesso já guardado volta para o sistema */
    while (a->max_livre && a->livre_atual > a->max_livre) {
        int f = AL_FILAS;
        while (f >= 0 && !a->livres[f]) f--;
        if (f < 0) break;
        apr_memnode_t *n = a->livres[f];
        a->livres[f] = n->next;
        a->livre_atual -= n->index + 1;
        free(n);
    }
    al_solta(a);
}

/* ================================================================ pools */
typedef struct limpeza {
    struct limpeza *prox;
    const void *dados;
    apr_status_t (*normal)(void *);
    apr_status_t (*filho)(void *);
} limpeza_t;

typedef struct udado {
    struct udado *prox;
    const char *chave;
    void *dados;
} udado_t;

typedef struct subproc {
    struct subproc *prox;
    apr_proc_t *proc;
    apr_kill_conditions_e como;
} subproc_t;

struct apr_pool_t {
    apr_pool_t *pai, *filho, *irmao, **ref;
    apr_allocator_t *alocador;
    apr_memnode_t *ativo;                /* nó corrente; os outros seguem em ->next */
    apr_memnode_t *primeiro;             /* o nó que guarda o próprio pool */
    limpeza_t *limpezas, *pre_limpezas, *livres;
    udado_t *udados;
    subproc_t *subprocs;
    apr_abortfunc_t aborta;
    const char *tag;
    int alocador_proprio;
};

static pthread_mutex_t g_mfilhos = PTHREAD_MUTEX_INITIALIZER;
static apr_pool_t *g_global;
static int g_inits;                       /* apr_initialize contado */

static void *pool_bruto(apr_pool_t *p, apr_size_t n) {
    n = APR_ALIGN_DEFAULT(n);
    if (n < 8) n = 8;
    apr_memnode_t *a = p->ativo;
    if ((apr_size_t)(a->endp - a->first_avail) >= n) {
        void *r = a->first_avail;
        a->first_avail += n;
        return r;
    }
    apr_memnode_t *novo = apr_allocator_alloc(p->alocador, n);
    if (!novo) {
        if (p->aborta) p->aborta(APR_ENOMEM);
        return NULL;
    }
    void *r = novo->first_avail;
    novo->first_avail += n;
    /* o nó novo vira o ativo se sobrou mais espaço nele que no antigo */
    if (novo->endp - novo->first_avail > a->endp - a->first_avail) {
        novo->next = a;
        p->ativo = novo;
    } else {
        novo->next = a->next;
        a->next = novo;
    }
    return r;
}

void *apr_palloc(apr_pool_t *p, apr_size_t size) { return pool_bruto(p, size); }
void *apr_pcalloc(apr_pool_t *p, apr_size_t size) {
    void *r = pool_bruto(p, size);
    if (r) memset(r, 0, size);
    return r;
}
void *apr_palloc_debug(apr_pool_t *p, apr_size_t size, const char *file_line) { (void)file_line; return apr_palloc(p, size); }
void *apr_pcalloc_debug(apr_pool_t *p, apr_size_t size, const char *file_line) { (void)file_line; return apr_pcalloc(p, size); }

static apr_status_t pool_novo(apr_pool_t **novo, apr_pool_t *pai, apr_abortfunc_t aborta, apr_allocator_t *al) {
    int proprio = 0;
    *novo = NULL;
    if (!al) {
        if (pai) al = pai->alocador;
        else {
            if (apr_allocator_create(&al) != APR_SUCCESS) { if (aborta) aborta(APR_ENOMEM); return APR_ENOMEM; }
            proprio = 1;
        }
    }
    apr_memnode_t *n = apr_allocator_alloc(al, sizeof(apr_pool_t));
    if (!n) {
        if (proprio) apr_allocator_destroy(al);
        if (aborta) aborta(APR_ENOMEM);
        return APR_ENOMEM;
    }
    apr_pool_t *p = (apr_pool_t *)n->first_avail;
    n->first_avail += APR_ALIGN_DEFAULT(sizeof(apr_pool_t));
    memset(p, 0, sizeof *p);
    p->alocador = al;
    p->ativo = p->primeiro = n;
    p->aborta = aborta;
    p->alocador_proprio = proprio;
    if (proprio) apr_allocator_owner_set(al, p);
    if (pai) {
        pthread_mutex_lock(&g_mfilhos);
        p->pai = pai;
        if ((p->irmao = pai->filho)) p->irmao->ref = &p->irmao;
        pai->filho = p;
        p->ref = &pai->filho;
        pthread_mutex_unlock(&g_mfilhos);
    }
    *novo = p;
    return APR_SUCCESS;
}

apr_status_t apr_pool_initialize(void) {
    if (g_global) return APR_SUCCESS;
    apr_status_t r = pool_novo(&g_global, NULL, NULL, NULL);
    if (r == APR_SUCCESS) g_global->tag = "apr_global_pool";
    return r;
}

apr_status_t apr_pool_create_ex(apr_pool_t **newpool, apr_pool_t *parent, apr_abortfunc_t abort_fn,
                                apr_allocator_t *allocator) {
    if (!parent) {
        if (!g_global && apr_pool_initialize() != APR_SUCCESS) return APR_ENOPOOL;
        parent = g_global;
    }
    if (!abort_fn) abort_fn = parent->aborta;
    return pool_novo(newpool, parent, abort_fn, allocator);
}
/* um pool "unmanaged"/core não tem pai: só o destroy dele o libera */
apr_status_t apr_pool_create_unmanaged_ex(apr_pool_t **newpool, apr_abortfunc_t abort_fn, apr_allocator_t *allocator) {
    return pool_novo(newpool, NULL, abort_fn, allocator);
}
apr_status_t apr_pool_create_core_ex(apr_pool_t **newpool, apr_abortfunc_t abort_fn, apr_allocator_t *allocator) {
    return pool_novo(newpool, NULL, abort_fn, allocator);
}
apr_status_t apr_pool_create_ex_debug(apr_pool_t **newpool, apr_pool_t *parent, apr_abortfunc_t abort_fn,
                                      apr_allocator_t *allocator, const char *file_line) {
    apr_status_t r = apr_pool_create_ex(newpool, parent, abort_fn, allocator);
    if (r == APR_SUCCESS) (*newpool)->tag = file_line;
    return r;
}
apr_status_t apr_pool_create_core_ex_debug(apr_pool_t **newpool, apr_abortfunc_t abort_fn, apr_allocator_t *allocator,
                                           const char *file_line) {
    apr_status_t r = apr_pool_create_core_ex(newpool, abort_fn, allocator);
    if (r == APR_SUCCESS) (*newpool)->tag = file_line;
    return r;
}
apr_status_t apr_pool_create_unmanaged_ex_debug(apr_pool_t **newpool, apr_abortfunc_t abort_fn,
                                                apr_allocator_t *allocator, const char *file_line) {
    apr_status_t r = apr_pool_create_unmanaged_ex(newpool, abort_fn, allocator);
    if (r == APR_SUCCESS) (*newpool)->tag = file_line;
    return r;
}

static void roda_limpezas(limpeza_t **lista) {
    limpeza_t *c;
    while ((c = *lista)) {               /* um cleanup pode registrar outro: relê a cabeça a cada volta */
        *lista = c->prox;
        c->normal((void *)c->dados);
    }
}

/* mata e espera os processos anotados com apr_pool_note_subprocess */
static void fecha_subprocs(subproc_t *l) {
    int espera = 0;
    for (subproc_t *s = l; s; s = s->prox) {
        if (s->como == APR_KILL_NEVER) continue;
        int st;
        if (waitpid(s->proc->pid, &st, WNOHANG) > 0) s->como = APR_KILL_NEVER;    /* já saiu */
    }
    for (subproc_t *s = l; s; s = s->prox) {
        if (s->como == APR_KILL_AFTER_TIMEOUT || s->como == APR_KILL_ONLY_ONCE) {
            if (kill(s->proc->pid, SIGTERM) != -1) espera = 1;
        } else if (s->como == APR_KILL_ALWAYS) kill(s->proc->pid, SIGKILL);
    }
    if (espera) {
        /* até 3 s, em passos que crescem, para quem recebeu SIGTERM */
        apr_interval_time_t passo = 46875, total = 0;
        for (;;) {
            int vivos = 0;
            for (subproc_t *s = l; s; s = s->prox) {
                if (s->como != APR_KILL_AFTER_TIMEOUT) continue;
                int st;
                if (waitpid(s->proc->pid, &st, WNOHANG) == 0) vivos = 1;
                else s->como = APR_KILL_NEVER;
            }
            if (!vivos || total >= 3000000) break;
            apr_sleep(passo);
            total += passo;
            if (passo < 750000) passo *= 2;
        }
        for (subproc_t *s = l; s; s = s->prox)
            if (s->como == APR_KILL_AFTER_TIMEOUT) kill(s->proc->pid, SIGKILL);
    }
    for (subproc_t *s = l; s; s = s->prox)
        if (s->como != APR_KILL_NEVER) { int st; waitpid(s->proc->pid, &st, 0); }
}

static void pool_esvazia(apr_pool_t *p) {
    roda_limpezas(&p->pre_limpezas);
    while (p->filho) apr_pool_destroy(p->filho);
    roda_limpezas(&p->limpezas);
    p->livres = NULL;
    subproc_t *sp = p->subprocs;
    p->subprocs = NULL;
    if (sp) fecha_subprocs(sp);
    p->udados = NULL;
}

void apr_pool_clear(apr_pool_t *p) {
    pool_esvazia(p);
    /* devolve todos os nós menos o que guarda o pool; o espaço depois do apr_pool_t volta a ser livre */
    apr_memnode_t *n = p->ativo, *lista = NULL;
    while (n) {
        apr_memnode_t *prox = n->next;
        if (n != p->primeiro) { n->next = lista; lista = n; }
        n = prox;
    }
    p->ativo = p->primeiro;
    p->primeiro->next = NULL;
    p->primeiro->first_avail = (char *)p + APR_ALIGN_DEFAULT(sizeof(apr_pool_t));
    if (lista) apr_allocator_free(p->alocador, lista);
}
void apr_pool_clear_debug(apr_pool_t *p, const char *file_line) { (void)file_line; apr_pool_clear(p); }

void apr_pool_destroy(apr_pool_t *p) {
    pool_esvazia(p);
    if (p->pai) {
        pthread_mutex_lock(&g_mfilhos);
        if ((*p->ref = p->irmao)) p->irmao->ref = p->ref;
        pthread_mutex_unlock(&g_mfilhos);
    }
    if (p == g_global) g_global = NULL;
    apr_allocator_t *al = p->alocador;
    int proprio = p->alocador_proprio || apr_allocator_owner_get(al) == p;
    apr_memnode_t *n = p->ativo;
    if (proprio) {
        while (n) { apr_memnode_t *x = n->next; free(n); n = x; }
        apr_allocator_destroy(al);
    } else {
        /* o nó do pool vai junto: a lista inteira volta para o alocador */
        apr_allocator_free(al, n);
    }
}
void apr_pool_destroy_debug(apr_pool_t *p, const char *file_line) { (void)file_line; apr_pool_destroy(p); }

void apr_pool_terminate(void) {
    if (g_global) apr_pool_destroy(g_global);
    g_global = NULL;
}

apr_allocator_t *apr_pool_allocator_get(apr_pool_t *pool) { return pool->alocador; }
void apr_pool_abort_set(apr_abortfunc_t f, apr_pool_t *pool) { pool->aborta = f; }
apr_abortfunc_t apr_pool_abort_get(apr_pool_t *pool) { return pool->aborta; }
apr_pool_t *apr_pool_parent_get(apr_pool_t *pool) { return pool->pai; }
void apr_pool_tag(apr_pool_t *pool, const char *tag) { pool->tag = tag; }

int apr_pool_is_ancestor(apr_pool_t *a, apr_pool_t *b) {
    if (!a) return 1;                    /* NULL é o ancestral de todos */
    for (; b; b = b->pai) if (a == b) return 1;
    return 0;
}

/* ---------------------------------------------------------------- cleanups */
static limpeza_t *limpeza_nova(apr_pool_t *p) {
    limpeza_t *c = p->livres;
    if (c) p->livres = c->prox;
    else c = pool_bruto(p, sizeof *c);
    return c;
}

void apr_pool_cleanup_register(apr_pool_t *p, const void *data, apr_status_t (*plain)(void *),
                               apr_status_t (*child)(void *)) {
    if (!p) return;
    limpeza_t *c = limpeza_nova(p);
    if (!c) return;
    c->dados = data; c->normal = plain; c->filho = child;
    c->prox = p->limpezas;
    p->limpezas = c;
}

void apr_pool_pre_cleanup_register(apr_pool_t *p, const void *data, apr_status_t (*plain)(void *)) {
    if (!p) return;
    limpeza_t *c = limpeza_nova(p);
    if (!c) return;
    c->dados = data; c->normal = plain; c->filho = apr_pool_cleanup_null;
    c->prox = p->pre_limpezas;
    p->pre_limpezas = c;
}

static int tira_limpeza(apr_pool_t *p, limpeza_t **lista, const void *data, apr_status_t (*f)(void *)) {
    for (limpeza_t **pp = lista; *pp; pp = &(*pp)->prox)
        if ((*pp)->dados == data && (*pp)->normal == f) {
            limpeza_t *c = *pp;
            *pp = c->prox;
            c->prox = p->livres;
            p->livres = c;
            return 1;
        }
    return 0;
}

void apr_pool_cleanup_kill(apr_pool_t *p, const void *data, apr_status_t (*cleanup)(void *)) {
    if (!p) return;
    if (!tira_limpeza(p, &p->limpezas, data, cleanup)) tira_limpeza(p, &p->pre_limpezas, data, cleanup);
}

void apr_pool_child_cleanup_set(apr_pool_t *p, const void *data, apr_status_t (*plain)(void *),
                                apr_status_t (*child)(void *)) {
    if (!p) return;
    for (limpeza_t *c = p->limpezas; c; c = c->prox)
        if (c->dados == data && c->normal == plain) { c->filho = child; return; }
}

apr_status_t apr_pool_cleanup_run(apr_pool_t *p, void *data, apr_status_t (*cleanup)(void *)) {
    apr_pool_cleanup_kill(p, data, cleanup);
    return cleanup(data);
}

/* o cleanup vazio: o que se passa como "filho" quando não há nada a fazer no filho */
apr_status_t apr_pool_cleanup_null(void *data) { (void)data; return APR_SUCCESS; }

void mos_apr12n_cleanup_for_exec(apr_pool_t *p) {
    for (; p; p = p->irmao) {
        limpeza_t *c = p->limpezas;
        p->limpezas = NULL;
        for (; c; c = c->prox) c->filho((void *)c->dados);
        mos_apr12n_cleanup_for_exec(p->filho);
    }
}
/* antes de um exec no filho: os cleanups de filho de todos os pools, a partir do global */
void apr_pool_cleanup_for_exec(void) { mos_apr12n_cleanup_for_exec(g_global); }

/* ---------------------------------------------------------------- userdata */
static udado_t *ud_acha(apr_pool_t *p, const char *chave) {
    for (udado_t *u = p->udados; u; u = u->prox) if (!strcmp(u->chave, chave)) return u;
    return NULL;
}
static apr_status_t ud_poe(const void *data, const char *key, apr_status_t (*cleanup)(void *), apr_pool_t *pool,
                           int copia) {
    udado_t *u = ud_acha(pool, key);
    if (!u) {
        u = pool_bruto(pool, sizeof *u);
        if (!u) return APR_ENOMEM;
        u->chave = copia ? apr_pstrdup(pool, key) : key;
        u->prox = pool->udados;
        pool->udados = u;
    }
    u->dados = (void *)data;
    if (cleanup) apr_pool_cleanup_register(pool, data, cleanup, cleanup);
    return APR_SUCCESS;
}
apr_status_t apr_pool_userdata_set(const void *data, const char *key, apr_status_t (*cleanup)(void *), apr_pool_t *pool) {
    return ud_poe(data, key, cleanup, pool, 1);
}
apr_status_t apr_pool_userdata_setn(const void *data, const char *key, apr_status_t (*cleanup)(void *), apr_pool_t *pool) {
    return ud_poe(data, key, cleanup, pool, 0);
}
apr_status_t apr_pool_userdata_get(void **data, const char *key, apr_pool_t *pool) {
    udado_t *u = ud_acha(pool, key);
    *data = u ? u->dados : NULL;
    return APR_SUCCESS;
}

void apr_pool_note_subprocess(apr_pool_t *a, apr_proc_t *proc, apr_kill_conditions_e how) {
    subproc_t *s = pool_bruto(a, sizeof *s);
    if (!s) return;
    s->proc = proc; s->como = how;
    s->prox = a->subprocs;
    a->subprocs = s;
}

/* ================================================================ apr_initialize */
void apr_signal_init(apr_pool_t *pglobal);
apr_status_t apr_initialize(void) {
    if (g_inits++) return APR_SUCCESS;
    apr_status_t r = apr_pool_initialize();
    if (r != APR_SUCCESS) { g_inits = 0; return r; }
    apr_pool_t *p;
    if (apr_pool_create_ex(&p, NULL, NULL, NULL) == APR_SUCCESS) {
        apr_pool_tag(p, "apr_initialize");
        apr_signal_init(p);
    }
    return APR_SUCCESS;
}
apr_status_t apr_app_initialize(int *argc, char const *const **argv, char const *const **env) {
    (void)argc; (void)argv; (void)env;   /* no Unix os argumentos já estão na codificação do sistema */
    return apr_initialize();
}
void apr_terminate(void) {
    if (g_inits <= 0 || --g_inits) return;
    apr_pool_terminate();
}
void apr_terminate2(void) { apr_terminate(); }

/* ================================================================ cadeias no pool */
char *apr_pstrdup(apr_pool_t *p, const char *s) {
    if (!s) return NULL;
    size_t n = strlen(s) + 1;
    char *r = pool_bruto(p, n);
    if (r) memcpy(r, s, n);
    return r;
}
char *apr_pstrmemdup(apr_pool_t *p, const char *s, apr_size_t n) {
    if (!s) return NULL;
    char *r = pool_bruto(p, n + 1);
    if (!r) return NULL;
    memcpy(r, s, n);
    r[n] = 0;
    return r;
}
char *apr_pstrndup(apr_pool_t *p, const char *s, apr_size_t n) {
    if (!s) return NULL;
    return apr_pstrmemdup(p, s, strnlen(s, n));
}
void *apr_pmemdup(apr_pool_t *p, const void *m, apr_size_t n) {
    if (!m) return NULL;
    void *r = pool_bruto(p, n);
    if (r) memcpy(r, m, n);
    return r;
}
char *apr_pstrcat(apr_pool_t *p, ...) {
    va_list ap;
    size_t tot = 0;
    const char *s;
    va_start(ap, p);
    while ((s = va_arg(ap, const char *))) tot += strlen(s);
    va_end(ap);
    char *r = pool_bruto(p, tot + 1), *d = r;
    if (!r) return NULL;
    va_start(ap, p);
    while ((s = va_arg(ap, const char *))) { size_t n = strlen(s); memcpy(d, s, n); d += n; }
    va_end(ap);
    *d = 0;
    return r;
}
char *apr_pstrcatv(apr_pool_t *p, const struct iovec *vec, apr_size_t nvec, apr_size_t *nbytes) {
    apr_size_t tot = 0;
    for (apr_size_t i = 0; i < nvec; i++) tot += vec[i].iov_len;
    if (nbytes) *nbytes = tot;
    char *r = pool_bruto(p, tot + 1), *d = r;
    if (!r) return NULL;
    for (apr_size_t i = 0; i < nvec; i++) { memcpy(d, vec[i].iov_base, vec[i].iov_len); d += vec[i].iov_len; }
    *d = 0;
    return r;
}

/* ================================================================ atômicos */
/* com as instruções atômicas do processador não há estado a preparar: o APR do macOS também só devolve sucesso */
apr_status_t apr_atomic_init(apr_pool_t *p) { (void)p; return apr_pool_initialize(); }
apr_uint32_t apr_atomic_read32(volatile apr_uint32_t *mem) { return __atomic_load_n(mem, __ATOMIC_SEQ_CST); }
void apr_atomic_set32(volatile apr_uint32_t *mem, apr_uint32_t v) { __atomic_store_n(mem, v, __ATOMIC_SEQ_CST); }
apr_uint32_t apr_atomic_add32(volatile apr_uint32_t *mem, apr_uint32_t v) { return __atomic_fetch_add(mem, v, __ATOMIC_SEQ_CST); }
void apr_atomic_sub32(volatile apr_uint32_t *mem, apr_uint32_t v) { __atomic_fetch_sub(mem, v, __ATOMIC_SEQ_CST); }
apr_uint32_t apr_atomic_inc32(volatile apr_uint32_t *mem) { return __atomic_fetch_add(mem, 1, __ATOMIC_SEQ_CST); }
int apr_atomic_dec32(volatile apr_uint32_t *mem) { return __atomic_sub_fetch(mem, 1, __ATOMIC_SEQ_CST) != 0; }
apr_uint32_t apr_atomic_cas32(volatile apr_uint32_t *mem, apr_uint32_t with, apr_uint32_t cmp) {
    __atomic_compare_exchange_n(mem, &cmp, with, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return cmp;
}
apr_uint32_t apr_atomic_xchg32(volatile apr_uint32_t *mem, apr_uint32_t v) { return __atomic_exchange_n(mem, v, __ATOMIC_SEQ_CST); }
apr_uint64_t apr_atomic_read64(volatile apr_uint64_t *mem) { return __atomic_load_n(mem, __ATOMIC_SEQ_CST); }
void apr_atomic_set64(volatile apr_uint64_t *mem, apr_uint64_t v) { __atomic_store_n(mem, v, __ATOMIC_SEQ_CST); }
apr_uint64_t apr_atomic_add64(volatile apr_uint64_t *mem, apr_uint64_t v) { return __atomic_fetch_add(mem, v, __ATOMIC_SEQ_CST); }
void apr_atomic_sub64(volatile apr_uint64_t *mem, apr_uint64_t v) { __atomic_fetch_sub(mem, v, __ATOMIC_SEQ_CST); }
apr_uint64_t apr_atomic_inc64(volatile apr_uint64_t *mem) { return __atomic_fetch_add(mem, 1, __ATOMIC_SEQ_CST); }
int apr_atomic_dec64(volatile apr_uint64_t *mem) { return __atomic_sub_fetch(mem, 1, __ATOMIC_SEQ_CST) != 0; }
apr_uint64_t apr_atomic_cas64(volatile apr_uint64_t *mem, apr_uint64_t with, apr_uint64_t cmp) {
    __atomic_compare_exchange_n(mem, &cmp, with, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return cmp;
}
apr_uint64_t apr_atomic_xchg64(volatile apr_uint64_t *mem, apr_uint64_t v) { return __atomic_exchange_n(mem, v, __ATOMIC_SEQ_CST); }
void *apr_atomic_casptr(volatile void **mem, void *with, const void *cmp) {
    void *c = (void *)cmp;
    __atomic_compare_exchange_n((void *volatile *)mem, &c, with, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return c;
}
void *apr_atomic_xchgptr(volatile void **mem, void *with) {
    return __atomic_exchange_n((void *volatile *)mem, with, __ATOMIC_SEQ_CST);
}
