/*
 * mOS libSystem — estruturas de dados do Libc do macOS que faltavam:
 *   - <sys/rbtree.h>: a árvore rubro-negra intrusiva do NetBSD (rb_tree_*), com o nó dentro do objeto do usuário
 *     (rbto_node_offset) e as funções de comparação do usuário;
 *   - <mpool.h>: o pool de páginas do Berkeley DB 1.85 sobre um descritor (LRU, páginas sujas, filtros de entrada e
 *     saída, páginas novas no fim do arquivo);
 *   - getcap(3): bancos de capacidades em texto (cgetent com tc=, cgetset, cgetmatch, cgetcap/num/str/ustr e a
 *     varredura cgetfirst/cgetnext/cgetclose);
 *   - <db.h> (interface privada __bt_open/__hash_open/__rec_open e __dbpanic): recno de verdade sobre o arquivo de
 *     texto (registros separados por bval ou de tamanho fixo) e btree/hash em memória. Btree e hash em arquivo usam o
 *     formato em disco do DB 1.85, que o mOS não lê: falham com EFTYPE, como o dbopen do libc_corpus4.c.
 */
#include "sys.h"
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

int open(const char *p, int fl, ...);
int close(int fd);
long read(int fd, void *b, size_t n);
long write(int fd, const void *b, size_t n);
long pread(int fd, void *b, size_t n, long long off);
long pwrite(int fd, const void *b, size_t n, long long off);
long long lseek(int fd, long long off, int wh);
int ftruncate(int fd, long long n);
int fsync(int fd);
char *strdup(const char *s);
long strtol(const char *s, char **e, int b);
int isdigit(int c);

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_ACCMODE 3

/* ================================================================== rbtree (NetBSD rb.c, reescrito) */
typedef int (*rb_cmp_nodes_f)(void *, const void *, const void *);
typedef int (*rb_cmp_key_f)(void *, const void *, const void *);
typedef struct { rb_cmp_nodes_f cmp_nodes; rb_cmp_key_f cmp_key; size_t off; void *ctx; } rb_ops_t;
typedef struct rbn { struct rbn *kid[2]; uintptr_t info; } rbn_t;            /* info: pai | cor (bit 0: vermelho) */
typedef struct { rbn_t *root; const rb_ops_t *ops; size_t count; void *pad[5]; } rbt_t;
_Static_assert(sizeof(rbn_t) == 3 * sizeof(void *), "rb_node_t do macOS");
_Static_assert(sizeof(rbt_t) == 8 * sizeof(void *), "rb_tree_t do macOS");

#define RB_PARENT(n) ((rbn_t *)((n)->info & ~(uintptr_t)1))
#define RB_RED(n) ((n) && ((n)->info & 1))
static void rb_setpar(rbn_t *n, rbn_t *p) { n->info = (uintptr_t)p | (n->info & 1); }
static void rb_setred(rbn_t *n, int red) { n->info = (n->info & ~(uintptr_t)1) | (red ? 1 : 0); }
static rbn_t *rb_node(rbt_t *t, void *obj) { return obj ? (rbn_t *)((char *)obj + t->ops->off) : 0; }
static void *rb_obj(rbt_t *t, rbn_t *n) { return n ? (char *)n - t->ops->off : 0; }

void rb_tree_init(rbt_t *t, const rb_ops_t *ops) { memset(t, 0, sizeof *t); t->ops = ops; }
size_t rb_tree_count(rbt_t *t) { return t ? t->count : 0; }
static void rb_rotate(rbt_t *t, rbn_t *x, int d) {          /* d=0: o filho direito sobe (gira para a esquerda) */
    rbn_t *y = x->kid[!d], *p = RB_PARENT(x);
    x->kid[!d] = y->kid[d];
    if (y->kid[d]) rb_setpar(y->kid[d], x);
    rb_setpar(y, p);
    if (!p) t->root = y; else p->kid[p->kid[1] == x] = y;
    y->kid[d] = x;
    rb_setpar(x, y);
}
void *rb_tree_insert_node(rbt_t *t, void *obj) {
    rbn_t *n = rb_node(t, obj), *p = 0, *c = t->root;
    int d = 0;
    while (c) {
        int r = t->ops->cmp_nodes(t->ops->ctx, rb_obj(t, c), obj);
        if (!r) return rb_obj(t, c);                           /* já existe um igual: devolve o da árvore */
        p = c;
        d = r < 0;                                             /* nó da árvore menor: o novo vai à direita */
        c = c->kid[d];
    }
    n->kid[0] = n->kid[1] = 0;
    n->info = (uintptr_t)p | 1;
    if (!p) t->root = n; else p->kid[d] = n;
    t->count++;
    while (RB_RED(RB_PARENT(n))) {                             /* conserta: pai vermelho */
        rbn_t *pa = RB_PARENT(n), *g = RB_PARENT(pa);
        int side = g->kid[1] == pa;
        rbn_t *u = g->kid[!side];
        if (RB_RED(u)) { rb_setred(pa, 0); rb_setred(u, 0); rb_setred(g, 1); n = g; continue; }
        if (pa->kid[!side] == n) { rb_rotate(t, pa, side); n = pa; pa = RB_PARENT(n); }
        rb_setred(pa, 0); rb_setred(g, 1);
        rb_rotate(t, g, !side);
    }
    rb_setred(t->root, 0);
    return obj;
}
static rbn_t *rb_find(rbt_t *t, const void *key, int mode) {   /* mode 0: igual, 1: >=, -1: <= */
    rbn_t *c = t->root, *best = 0;
    while (c) {
        int r = t->ops->cmp_key(t->ops->ctx, rb_obj(t, c), key);
        if (!r) return c;
        if (r > 0) { if (mode > 0) best = c; c = c->kid[0]; }
        else { if (mode < 0) best = c; c = c->kid[1]; }
    }
    return mode ? best : 0;
}
void *rb_tree_find_node(rbt_t *t, const void *key) { return rb_obj(t, rb_find(t, key, 0)); }
void *rb_tree_find_node_geq(rbt_t *t, const void *key) { return rb_obj(t, rb_find(t, key, 1)); }
void *rb_tree_find_node_leq(rbt_t *t, const void *key) { return rb_obj(t, rb_find(t, key, -1)); }
/* RB_DIR_RIGHT (1) anda para o maior; sem nó, RIGHT dá o mínimo e LEFT o máximo (RB_TREE_MIN/MAX do header) */
void *rb_tree_iterate(rbt_t *t, void *obj, const unsigned dir) {
    int d = dir ? 1 : 0;
    rbn_t *n;
    if (!obj) {
        n = t->root;
        if (!n) return 0;
        while (n->kid[!d]) n = n->kid[!d];
        return rb_obj(t, n);
    }
    n = rb_node(t, obj);
    if (n->kid[d]) { n = n->kid[d]; while (n->kid[!d]) n = n->kid[!d]; return rb_obj(t, n); }
    rbn_t *p = RB_PARENT(n);
    while (p && p->kid[d] == n) { n = p; p = RB_PARENT(p); }
    return rb_obj(t, p);
}
static void rb_replace(rbt_t *t, rbn_t *a, rbn_t *b) {       /* b toma o lugar de a junto ao pai de a */
    rbn_t *p = RB_PARENT(a);
    if (!p) t->root = b; else p->kid[p->kid[1] == a] = b;
    if (b) rb_setpar(b, p);
}
void rb_tree_remove_node(rbt_t *t, void *obj) {
    rbn_t *z = rb_node(t, obj), *x, *xp;
    int red;
    if (!z) return;
    if (!z->kid[0] || !z->kid[1]) {
        x = z->kid[0] ? z->kid[0] : z->kid[1];
        xp = RB_PARENT(z);
        red = RB_RED(z);
        rb_replace(t, z, x);
    } else {
        rbn_t *y = z->kid[1];
        while (y->kid[0]) y = y->kid[0];
        red = RB_RED(y);
        x = y->kid[1];
        if (RB_PARENT(y) == z) xp = y;
        else {
            xp = RB_PARENT(y);
            rb_replace(t, y, x);
            y->kid[1] = z->kid[1];
            rb_setpar(y->kid[1], y);
        }
        rb_replace(t, z, y);
        y->kid[0] = z->kid[0];
        rb_setpar(y->kid[0], y);
        rb_setred(y, RB_RED(z));
    }
    t->count--;
    if (red) return;
    while (x != t->root && !RB_RED(x)) {                       /* conserta o preto que faltou */
        int side = xp->kid[1] == x;
        rbn_t *w = xp->kid[!side];
        if (RB_RED(w)) { rb_setred(w, 0); rb_setred(xp, 1); rb_rotate(t, xp, side); w = xp->kid[!side]; }
        if (!RB_RED(w->kid[0]) && !RB_RED(w->kid[1])) { rb_setred(w, 1); x = xp; xp = RB_PARENT(x); continue; }
        if (!RB_RED(w->kid[!side])) { rb_setred(w->kid[side], 0); rb_setred(w, 1); rb_rotate(t, w, !side); w = xp->kid[!side]; }
        rb_setred(w, RB_RED(xp));
        rb_setred(xp, 0);
        rb_setred(w->kid[!side], 0);
        rb_rotate(t, xp, side);
        x = t->root;
        break;
    }
    if (x) rb_setred(x, 0);
}

/* ================================================================== mpool (Berkeley DB 1.85) */
typedef u32 pgno_t;
#define HASHSIZE 128
#define HASHKEY(p) (((p) - 1) % HASHSIZE)
#define MPOOL_DIRTY 0x01
#define MPOOL_PINNED 0x02
typedef struct bkt {
    struct { struct bkt *tqe_next, **tqe_prev; } hq, q;      /* TAILQ_ENTRY */
    void *page; pgno_t pgno; u8 flags;
} BKT;
typedef struct { BKT *tqh_first, **tqh_last; } bkt_head;
typedef struct {
    bkt_head lqh, hqh[HASHSIZE];
    pgno_t curcache, maxcache, npages;
    unsigned long pagesize;
    int fd;
    void (*pgin)(void *, pgno_t, void *);
    void (*pgout)(void *, pgno_t, void *);
    void *pgcookie;
} MPOOL;
#define TQ_INIT(h) do { (h)->tqh_first = 0; (h)->tqh_last = &(h)->tqh_first; } while (0)
#define TQ_INSERT_TAIL(h, e, f) do { (e)->f.tqe_next = 0; (e)->f.tqe_prev = (h)->tqh_last; *(h)->tqh_last = (e); (h)->tqh_last = &(e)->f.tqe_next; } while (0)
#define TQ_INSERT_HEAD(h, e, f) do { if (((e)->f.tqe_next = (h)->tqh_first)) (h)->tqh_first->f.tqe_prev = &(e)->f.tqe_next; \
    else (h)->tqh_last = &(e)->f.tqe_next; (h)->tqh_first = (e); (e)->f.tqe_prev = &(h)->tqh_first; } while (0)
#define TQ_REMOVE(h, e, f) do { if ((e)->f.tqe_next) (e)->f.tqe_next->f.tqe_prev = (e)->f.tqe_prev; else (h)->tqh_last = (e)->f.tqe_prev; \
    *(e)->f.tqe_prev = (e)->f.tqe_next; } while (0)

int fstat(int fd, void *st);
MPOOL *mpool_open(void *key, int fd, pgno_t pagesize, pgno_t maxcache) {
    (void)key;
    u8 st[144];                                                /* struct stat do macOS: st_size no offset 96 */
    if (fstat(fd, st)) return 0;
    if ((*(u16 *)(st + 4) & 0170000) != 0100000) { cx_errno = 79; return 0; }   /* só arquivo comum: EFTYPE */
    if (!pagesize) { cx_errno = 22; return 0; }
    MPOOL *mp = calloc(1, sizeof *mp);
    if (!mp) return 0;
    TQ_INIT(&mp->lqh);
    for (int i = 0; i < HASHSIZE; i++) TQ_INIT(&mp->hqh[i]);
    mp->maxcache = maxcache;
    long long size = *(long long *)(st + 96);
    mp->npages = (pgno_t)(size / pagesize);
    mp->pagesize = pagesize;
    mp->fd = fd;
    return mp;
}
void mpool_filter(MPOOL *mp, void (*pgin)(void *, pgno_t, void *), void (*pgout)(void *, pgno_t, void *), void *cookie) {
    mp->pgin = pgin; mp->pgout = pgout; mp->pgcookie = cookie;
}
static int mpool_write(MPOOL *mp, BKT *bp) {
    if (mp->pgout) mp->pgout(mp->pgcookie, bp->pgno, bp->page);
    long long off = (long long)mp->pagesize * bp->pgno;
    if (pwrite(mp->fd, bp->page, mp->pagesize, off) != (long)mp->pagesize) return -1;
    if (mp->pgin) mp->pgin(mp->pgcookie, bp->pgno, bp->page);    /* a página volta ao formato de memória */
    bp->flags &= ~MPOOL_DIRTY;
    return 0;
}
static BKT *mpool_look(MPOOL *mp, pgno_t pgno) {
    bkt_head *h = &mp->hqh[HASHKEY(pgno)];
    for (BKT *bp = h->tqh_first; bp; bp = bp->hq.tqe_next)
        if (bp->pgno == pgno) {                               /* sobe na fila de hash */
            TQ_REMOVE(h, bp, hq);
            TQ_INSERT_HEAD(h, bp, hq);
            return bp;
        }
    return 0;
}
/* um balde para a página nova: reaproveita o menos usado não preso quando o cache encheu */
static BKT *mpool_bkt(MPOOL *mp) {
    if (mp->curcache >= mp->maxcache)
        for (BKT *bp = mp->lqh.tqh_first; bp; bp = bp->q.tqe_next)
            if (!(bp->flags & MPOOL_PINNED)) {
                if ((bp->flags & MPOOL_DIRTY) && mpool_write(mp, bp) == -1) return 0;
                TQ_REMOVE(&mp->hqh[HASHKEY(bp->pgno)], bp, hq);
                TQ_REMOVE(&mp->lqh, bp, q);
                void *page = bp->page;
                memset(bp, 0, sizeof *bp);
                bp->page = page;
                return bp;
            }
    BKT *bp = calloc(1, sizeof *bp + mp->pagesize);
    if (!bp) return 0;
    bp->page = (char *)bp + sizeof *bp;
    mp->curcache++;
    return bp;
}
void *mpool_new(MPOOL *mp, pgno_t *pgnoaddr) {
    if (mp->npages == 0xffffffffu) { cx_errno = 27; return 0; }   /* EFBIG */
    BKT *bp = mpool_bkt(mp);
    if (!bp) return 0;
    *pgnoaddr = bp->pgno = mp->npages++;
    bp->flags = MPOOL_PINNED;
    memset(bp->page, 0, mp->pagesize);
    TQ_INSERT_HEAD(&mp->hqh[HASHKEY(bp->pgno)], bp, hq);
    TQ_INSERT_TAIL(&mp->lqh, bp, q);
    return bp->page;
}
void *mpool_get(MPOOL *mp, pgno_t pgno, unsigned flags) {
    if (pgno >= mp->npages) { cx_errno = 22; return 0; }
    BKT *bp = mpool_look(mp, pgno);
    if (bp) {
        (void)flags;                                          /* presa de novo: o DB 1.85 só confere no DEBUG */
        TQ_REMOVE(&mp->lqh, bp, q);                           /* fim da fila LRU: o mais recente */
        TQ_INSERT_TAIL(&mp->lqh, bp, q);
        bp->flags |= MPOOL_PINNED;
        return bp->page;
    }
    if (!(bp = mpool_bkt(mp))) return 0;
    long long off = (long long)mp->pagesize * pgno;
    long n = pread(mp->fd, bp->page, mp->pagesize, off);
    if (n < 0) { free(bp); mp->curcache--; return 0; }
    if ((unsigned long)n < mp->pagesize) memset((char *)bp->page + n, 0, mp->pagesize - (unsigned long)n);   /* além do fim: zeros */
    bp->pgno = pgno;
    bp->flags = MPOOL_PINNED;
    TQ_INSERT_HEAD(&mp->hqh[HASHKEY(pgno)], bp, hq);
    TQ_INSERT_TAIL(&mp->lqh, bp, q);
    if (mp->pgin) mp->pgin(mp->pgcookie, bp->pgno, bp->page);
    return bp->page;
}
int mpool_put(MPOOL *mp, void *page, unsigned flags) {
    (void)mp;
    BKT *bp = (BKT *)((char *)page - sizeof(BKT));
    bp->flags &= ~MPOOL_PINNED;
    bp->flags |= flags & MPOOL_DIRTY;
    return 0;
}
int mpool_sync(MPOOL *mp) {
    for (BKT *bp = mp->lqh.tqh_first; bp; bp = bp->q.tqe_next)
        if ((bp->flags & MPOOL_DIRTY) && mpool_write(mp, bp) == -1) return -1;
    return fsync(mp->fd) ? -1 : 0;
}
int mpool_close(MPOOL *mp) {
    BKT *bp;
    while ((bp = mp->lqh.tqh_first)) { TQ_REMOVE(&mp->lqh, bp, q); free(bp); }   /* sem gravar: como no DB 1.85 */
    free(mp);
    return 0;
}

/* ================================================================== getcap(3) */
/* um banco: o texto do arquivo com cada registro numa linha só (continuações juntadas, comentários fora) */
typedef struct { char **rec; int n; } capdb_t;
static char *g_capset;                                         /* cgetset: registro procurado antes dos arquivos */
static int cap_load(const char *path, capdb_t *db) {
    db->rec = 0; db->n = 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    size_t cap = 4096, len = 0;
    char *t = malloc(cap);
    for (long r; t && (r = read(fd, t + len, cap - len - 1)) > 0;) {
        len += (size_t)r;
        if (len + 1 >= cap) { cap *= 2; char *n = realloc(t, cap); if (!n) { free(t); t = 0; } else t = n; }
    }
    close(fd);
    if (!t) return -2;
    t[len] = 0;
    int rcap = 16;
    db->rec = malloc(sizeof(char *) * (size_t)rcap);
    char *cur = malloc(len + 1);
    size_t cl = 0;
    if (!db->rec || !cur) { free(t); free(cur); free(db->rec); db->rec = 0; return -2; }
    for (char *p = t; *p;) {
        char *e = strchr(p, '\n');
        size_t ln = e ? (size_t)(e - p) : strlen(p);
        int first = cl == 0;
        if (first && (ln == 0 || *p == '#' || *p == ' ' || *p == '\t')) {   /* comentário ou linha em branco fora de registro */
            int blank = 1;
            for (size_t i = 0; i < ln; i++) if (p[i] != ' ' && p[i] != '\t') blank = 0;
            if (ln == 0 || *p == '#' || blank) { p += ln + (e ? 1 : 0); continue; }
        }
        const char *s = p;
        size_t sl = ln;
        (void)first;                                          /* a indentação da continuação fica, como no macOS */
        int cont = sl && s[sl - 1] == '\\';
        if (cont) sl--;
        memcpy(cur + cl, s, sl);
        cl += sl;
        if (!cont) {
            cur[cl] = 0;
            if (db->n == rcap) { rcap *= 2; char **nr = realloc(db->rec, sizeof(char *) * (size_t)rcap); if (!nr) break; db->rec = nr; }
            db->rec[db->n++] = strdup(cur);
            cl = 0;
        }
        p += ln + (e ? 1 : 0);
    }
    free(cur);
    free(t);
    return 0;
}
static void cap_free(capdb_t *db) { for (int i = 0; i < db->n; i++) free(db->rec[i]); free(db->rec); db->rec = 0; db->n = 0; }
int cgetmatch(const char *buf, const char *name) {
    if (!buf || !name || !*name) return -1;
    const char *p = buf;
    for (;;) {
        const char *q = name;
        while (*q && *p == *q) { p++; q++; }
        if (!*q && (*p == '|' || *p == ':' || !*p)) return 0;
        while (*p && *p != '|' && *p != ':') p++;               /* próximo nome */
        if (*p != '|') return -1;
        p++;
    }
}
/* procura o registro de nome em set + arquivos; devolve cópia em *out (sem expandir tc=) */
static int cap_find(char **dba, const char *name, char **out) {
    if (g_capset && !cgetmatch(g_capset, name)) { *out = strdup(g_capset); return *out ? 0 : -2; }
    int sys = 0;
    for (char **d = dba; d && *d; d++) {
        capdb_t db;
        int r = cap_load(*d, &db);
        if (r == -2) return -2;
        if (r < 0) { sys = 1; continue; }
        for (int i = 0; i < db.n; i++)
            if (!cgetmatch(db.rec[i], name)) { *out = strdup(db.rec[i]); cap_free(&db); return *out ? 0 : -2; }
        cap_free(&db);
    }
    (void)sys;
    return -1;
}
/* expande cada tc=nome com as capacidades do outro registro (sem os nomes), até 32 níveis */
static int cap_expand(char **dba, char **rec, int depth) {
    if (depth > 32) return -3;
    for (;;) {
        char *tc = 0;
        for (char *p = strchr(*rec, ':'); p; p = strchr(p + 1, ':'))
            if (!strncmp(p + 1, "tc=", 3)) { tc = p + 1; break; }
        if (!tc) return 0;
        char *ne = strchr(tc, ':');
        size_t nl = ne ? (size_t)(ne - tc - 3) : strlen(tc + 3);
        char nm[256];
        if (nl >= sizeof nm) return -1;
        memcpy(nm, tc + 3, nl); nm[nl] = 0;
        char *sub;
        int r = cap_find(dba, nm, &sub);
        if (r) return r == -1 ? -1 : r;
        r = cap_expand(dba, &sub, depth + 1);
        if (r) { free(sub); return r; }
        char *caps = strchr(sub, ':');                       /* as capacidades do outro: a partir do primeiro ':' */
        const char *add = caps ? caps + 1 : "";
        size_t head = (size_t)(tc - *rec), al = strlen(add), tl = ne ? strlen(ne + 1) : 0;
        char *n = malloc(head + al + tl + 2);
        if (!n) { free(sub); return -2; }
        memcpy(n, *rec, head);
        memcpy(n + head, add, al);
        size_t o = head + al;
        if (al && n[o - 1] != ':' && tl) n[o++] = ':';
        if (tl) { memcpy(n + o, ne + 1, tl); o += tl; }
        n[o] = 0;
        free(sub);
        free(*rec);
        *rec = n;
    }
}
int cgetent(char **buf, char **db_array, const char *name) {
    if (!buf || !name) return -2;
    char *rec;
    int r = cap_find(db_array, name, &rec);
    if (r) return r;
    r = cap_expand(db_array, &rec, 0);
    if (r) { free(rec); return r == -1 ? -1 : r; }
    *buf = rec;
    return 0;
}
int cgetset(const char *ent) {
    free(g_capset);
    g_capset = 0;
    if (!ent) return 0;
    g_capset = strdup(ent);
    return g_capset ? 0 : -1;
}
/* acha a capacidade; type ':' = booleana (qualquer), '=' texto, '#' número. "cap@" cancela as seguintes. */
char *cgetcap(char *buf, const char *cap, int type) {
    if (!buf || !cap) return 0;
    size_t cl = strlen(cap);
    for (char *p = strchr(buf, ':'); p; p = strchr(p, ':')) {
        p++;
        if (strncmp(p, cap, cl)) continue;
        char c = p[cl];
        if (c == '@') return 0;
        if (type == ':') { if (c == ':' || c == 0) return p + cl; continue; }
        if (c == type) return p + cl + 1;
    }
    return 0;
}
int cgetnum(char *buf, const char *cap, long *num) {
    char *p = cgetcap(buf, cap, '#');
    if (!p) return -1;
    int base = 10;
    if (*p == '0') { p++; base = 8; if (*p == 'x' || *p == 'X') { p++; base = 16; } }
    long n = 0;
    for (;; p++) {
        int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : 99;
        if (d >= base) break;
        n = n * base + d;
    }
    *num = n;
    return 0;
}
static int cap_str(char *buf, const char *cap, char **str, int decode) {
    char *p = cgetcap(buf, cap, '=');
    if (!p) return -1;
    size_t n = 0;
    while (p[n] && p[n] != ':') n++;
    char *o = malloc(n + 1);
    if (!o) return -2;
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        char c = p[i];
        if (decode && c == '^' && i + 1 < n) { c = (char)(p[++i] & 037); }
        else if (decode && c == '\\' && i + 1 < n) {
            c = p[++i];
            switch (c) {
            case 'E': case 'e': c = 033; break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            case 't': c = '\t'; break;
            case 'c': c = ':'; break;
            default:
                if (c >= '0' && c <= '7') {
                    int v = 0, d = 0;
                    while (d < 3 && i < n && p[i] >= '0' && p[i] <= '7') { v = v * 8 + (p[i] - '0'); i++; d++; }
                    i--;
                    c = (char)v;
                }
            }
        }
        o[k++] = c;
    }
    o[k] = 0;
    *str = o;
    return (int)k;
}
int cgetstr(char *buf, const char *cap, char **str) { return cap_str(buf, cap, str, 1); }
int cgetustr(char *buf, const char *cap, char **str) { return cap_str(buf, cap, str, 0); }
/* varredura: os registros de todos os arquivos em ordem; cada um sai com o tc= expandido */
static struct { char **dba; int file, idx; capdb_t db; int open; } g_scan;
int cgetclose(void) {
    if (g_scan.open) cap_free(&g_scan.db);
    memset(&g_scan, 0, sizeof g_scan);
    return 0;
}
int cgetnext(char **buf, char **db_array) {
    if (!g_scan.dba) { g_scan.dba = db_array; g_scan.file = 0; g_scan.idx = 0; g_scan.open = 0; }
    for (;;) {
        if (!g_scan.open) {
            if (!g_scan.dba || !g_scan.dba[g_scan.file]) { cgetclose(); return 0; }
            int r = cap_load(g_scan.dba[g_scan.file], &g_scan.db);
            if (r == -2) { cgetclose(); return -2; }
            if (r < 0) { g_scan.file++; continue; }
            g_scan.open = 1; g_scan.idx = 0;
        }
        if (g_scan.idx >= g_scan.db.n) { cap_free(&g_scan.db); g_scan.open = 0; g_scan.file++; continue; }
        char *rec = strdup(g_scan.db.rec[g_scan.idx++]);
        if (!rec) return -2;
        int r = cap_expand(g_scan.dba, &rec, 0);
        if (r) { free(rec); cgetclose(); return r == -1 ? -1 : -2; }   /* tc= em laço na varredura: -2, medido no macOS */
        *buf = rec;
        return 1;
    }
}
int cgetfirst(char **buf, char **db_array) { cgetclose(); return cgetnext(buf, db_array); }

/* ================================================================== db(3): __bt_open, __hash_open, __rec_open */
typedef struct { void *data; size_t size; } DBT;
typedef enum { DB_BTREE, DB_HASH, DB_RECNO } DBTYPE;
typedef struct __db {
    DBTYPE type;
    int (*close)(struct __db *);
    int (*del)(const struct __db *, const DBT *, unsigned);
    int (*get)(const struct __db *, const DBT *, DBT *, unsigned);
    int (*put)(const struct __db *, DBT *, const DBT *, unsigned);
    int (*seq)(const struct __db *, DBT *, DBT *, unsigned);
    int (*sync)(const struct __db *, unsigned);
    void *internal;
    int (*fd)(const struct __db *);
} DB;
typedef struct { unsigned long flags; unsigned cachesize; int maxkeypage, minkeypage; unsigned psize;
                 int (*compare)(const DBT *, const DBT *); size_t (*prefix)(const DBT *, const DBT *); int lorder; } BTREEINFO;
typedef struct { unsigned bsize, ffactor, nelem, cachesize; u32 (*hash)(const void *, size_t); int lorder; } HASHINFO;
typedef struct { unsigned long flags; unsigned cachesize, psize; int lorder; size_t reclen; u8 bval; char *bfname; } RECNOINFO;
enum { R_CURSOR = 1, R_FIRST = 3, R_IAFTER = 4, R_IBEFORE = 5, R_LAST = 6, R_NEXT = 7, R_NOOVERWRITE = 8, R_PREV = 9,
       R_SETCURSOR = 10, R_RECNOSYNC = 11 };
#define R_DUP 0x01
#define R_FIXEDLEN 0x01
#define R_NOKEY 0x02

typedef struct { void *k; size_t kn; void *v; size_t vn; } kv_t;
typedef struct {
    kv_t *e; long n, cap;                 /* btree/hash: em ordem de chave; recno: o registro i é o recno i+1 */
    long cur;                             /* cursor (-1: sem posição) */
    int dup, rdonly, dirty, fd, fixed;
    int (*cmp)(const DBT *, const DBT *);
    size_t reclen; u8 bval;
    u32 recno_out;                        /* chave devolvida pelo seq do recno */
} mdb_t;
static int dflt_cmp(const DBT *a, const DBT *b) {
    size_t n = a->size < b->size ? a->size : b->size;
    int r = memcmp(a->data, b->data, n);
    return r ? r : a->size < b->size ? -1 : a->size > b->size;
}
static mdb_t *M(const DB *db) { return (mdb_t *)db->internal; }
static int kv_set(void **dst, size_t *dn, const void *src, size_t n) {
    void *c = malloc(n ? n : 1);
    if (!c) return -1;
    if (n) memcpy(c, src, n);
    free(*dst);
    *dst = c; *dn = n;
    return 0;
}
static int m_grow(mdb_t *m, long need) {
    if (need <= m->cap) return 0;
    long c = m->cap ? m->cap : 16;
    while (c < need) c *= 2;
    kv_t *n = realloc(m->e, (size_t)c * sizeof *n);
    if (!n) return -1;
    m->e = n; m->cap = c;
    return 0;
}
/* primeira posição com chave >= k (lo) ; *eq = achou igual */
static long m_search(mdb_t *m, const DBT *k, int *eq) {
    long lo = 0, hi = m->n;
    while (lo < hi) {
        long mid = (lo + hi) / 2;
        DBT a = {m->e[mid].k, m->e[mid].kn};
        if (m->cmp(&a, k) < 0) lo = mid + 1; else hi = mid;
    }
    *eq = 0;
    if (lo < m->n) { DBT a = {m->e[lo].k, m->e[lo].kn}; *eq = !m->cmp(&a, k); }
    return lo;
}
static int panic_err(void) { return -1; }
static int m_close(DB *db) {
    mdb_t *m = M(db);
    int r = 0;
    if (m) {
        if (db->sync != (void *)panic_err && db->sync) r = db->sync(db, 0);
        for (long i = 0; i < m->n; i++) { free(m->e[i].k); free(m->e[i].v); }
        free(m->e);
        if (m->fd >= 0) close(m->fd);
        free(m);
    }
    free(db);
    return r;
}
static int m_fd(const DB *db) { mdb_t *m = M(db); if (m->fd < 0) { cx_errno = 2; return -1; } return m->fd; }
static int m_ro(mdb_t *m) { if (m->rdonly) { cx_errno = 1; return 1; } return 0; }

/* ---- btree e hash em memória */
static int bt_get(const DB *db, const DBT *key, DBT *data, unsigned flags) {
    mdb_t *m = M(db);
    if (flags) { cx_errno = 22; return -1; }
    int eq;
    long i = m_search(m, key, &eq);
    if (!eq) return 1;
    data->data = m->e[i].v; data->size = m->e[i].vn;
    return 0;
}
static int bt_put(const DB *db, DBT *key, const DBT *data, unsigned flags) {
    mdb_t *m = M(db);
    if (m_ro(m)) return -1;
    if (flags && flags != R_NOOVERWRITE && flags != R_CURSOR) { cx_errno = 22; return -1; }
    if (flags == R_CURSOR) {                                        /* troca o dado no cursor */
        if (m->cur < 0 || m->cur >= m->n) { cx_errno = 22; return -1; }
        if (kv_set(&m->e[m->cur].v, &m->e[m->cur].vn, data->data, data->size)) return -1;
        m->dirty = 1;
        return 0;
    }
    int eq;
    long i = m_search(m, key, &eq);
    if (eq && flags == R_NOOVERWRITE) return 1;
    if (eq && !m->dup) {
        if (kv_set(&m->e[i].v, &m->e[i].vn, data->data, data->size)) return -1;
        m->dirty = 1;
        return 0;
    }
    /* duplicada: entra antes das iguais (a mais nova sai primeiro no seq, como no macOS) */
    if (m_grow(m, m->n + 1)) return -1;
    kv_t n = {0, 0, 0, 0};
    if (kv_set(&n.k, &n.kn, key->data, key->size) || kv_set(&n.v, &n.vn, data->data, data->size)) { free(n.k); free(n.v); return -1; }
    memmove(m->e + i + 1, m->e + i, (size_t)(m->n - i) * sizeof *m->e);
    m->e[i] = n;
    m->n++;
    if (m->cur >= i) m->cur++;
    m->dirty = 1;
    return 0;
}
static void m_remove(mdb_t *m, long i) {
    free(m->e[i].k); free(m->e[i].v);
    memmove(m->e + i, m->e + i + 1, (size_t)(m->n - i - 1) * sizeof *m->e);
    m->n--;
    if (m->cur > i) m->cur--;
    else if (m->cur == i && m->cur >= m->n) m->cur = m->n - 1;
    m->dirty = 1;
}
static int bt_del(const DB *db, const DBT *key, unsigned flags) {
    mdb_t *m = M(db);
    if (m_ro(m)) return -1;
    if (flags == R_CURSOR) {
        if (m->cur < 0 || m->cur >= m->n) return 1;
        m_remove(m, m->cur);
        return 0;
    }
    if (flags) { cx_errno = 22; return -1; }
    int eq;
    long i = m_search(m, key, &eq);
    if (!eq) return 1;
    while (eq && i < m->n) {                                         /* apaga todas as duplicadas */
        m_remove(m, i);
        DBT a = {i < m->n ? m->e[i].k : 0, i < m->n ? m->e[i].kn : 0};
        eq = i < m->n && !m->cmp(&a, key);
    }
    return 0;
}
static int bt_seq(const DB *db, DBT *key, DBT *data, unsigned flags) {
    mdb_t *m = M(db);
    long i;
    switch (flags) {
    case R_CURSOR: { int eq; i = m_search(m, key, &eq); break; }   /* a menor chave >= a dada */
    case R_FIRST: i = 0; break;
    case R_LAST: if (db->type == DB_HASH) { cx_errno = 22; return -1; } i = m->n - 1; break;
    case R_NEXT: i = m->cur < 0 ? 0 : m->cur + 1; break;
    case R_PREV: if (db->type == DB_HASH) { cx_errno = 22; return -1; } i = m->cur < 0 ? m->n - 1 : m->cur - 1; break;
    default: cx_errno = 22; return -1;
    }
    if (i < 0 || i >= m->n) return 1;
    m->cur = i;
    key->data = m->e[i].k; key->size = m->e[i].kn;
    data->data = m->e[i].v; data->size = m->e[i].vn;
    return 0;
}
static int bt_sync(const DB *db, unsigned flags) { (void)db; if (flags) { cx_errno = 22; return -1; } return 0; }   /* em memória */
static DB *mem_open(DBTYPE type, const char *fname, int flags, int dup, int (*cmp)(const DBT *, const DBT *)) {
    if (fname) { cx_errno = 79; return 0; }          /* arquivo no formato em disco do DB 1.85: o mOS não lê (EFTYPE) */
    DB *db = calloc(1, sizeof *db);
    mdb_t *m = calloc(1, sizeof *m);
    if (!db || !m) { free(db); free(m); return 0; }
    m->cur = -1; m->fd = -1; m->dup = dup; m->cmp = cmp ? cmp : dflt_cmp;
    m->rdonly = (flags & O_ACCMODE) == O_RDONLY;
    db->type = type; db->internal = m;
    db->close = m_close; db->del = bt_del; db->get = bt_get; db->put = bt_put; db->seq = bt_seq; db->sync = bt_sync; db->fd = m_fd;
    return db;
}
DB *__bt_open(const char *fname, int flags, int mode, const BTREEINFO *info, int dflags) {
    (void)mode; (void)dflags;
    if (info && (info->flags & ~(unsigned long)R_DUP)) { cx_errno = 22; return 0; }
    return mem_open(DB_BTREE, fname, flags, info && (info->flags & R_DUP), info ? info->compare : 0);
}
DB *__hash_open(const char *fname, int flags, int mode, const HASHINFO *info, int dflags) {
    (void)mode; (void)dflags; (void)info;                      /* hash do usuário e tamanhos: só mudam o layout em disco */
    return mem_open(DB_HASH, fname, flags, 0, 0);
}

/* ---- recno sobre o arquivo de texto */
static u32 rec_key(const DBT *k) { u32 r = 0; if (k && k->data && k->size >= sizeof r) memcpy(&r, k->data, sizeof r); return r; }
static int rec_get(const DB *db, const DBT *key, DBT *data, unsigned flags) {
    mdb_t *m = M(db);
    if (flags) { cx_errno = 22; return -1; }
    u32 r = rec_key(key);
    if (!r) { cx_errno = 22; return -1; }
    if (r > (u32)m->n) return 1;
    data->data = m->e[r - 1].v; data->size = m->e[r - 1].vn;
    return 0;
}
static int rec_insert(mdb_t *m, long at, const DBT *data) {
    if (m_grow(m, m->n + 1)) return -1;
    kv_t n = {0, 0, 0, 0};
    if (kv_set(&n.v, &n.vn, data->data, data->size)) return -1;
    memmove(m->e + at + 1, m->e + at, (size_t)(m->n - at) * sizeof *m->e);
    m->e[at] = n;
    m->n++;
    m->dirty = 1;
    return 0;
}
static int rec_fix(mdb_t *m, const DBT *in, DBT *out, void **tmp) {   /* registro fixo: corta ou completa com bval */
    *tmp = 0;
    if (!m->fixed) { *out = *in; return 0; }
    if (in->size > m->reclen) { cx_errno = 22; return -1; }
    u8 *b = malloc(m->reclen ? m->reclen : 1);
    if (!b) return -1;
    memcpy(b, in->data, in->size);
    memset(b + in->size, m->bval, m->reclen - in->size);
    out->data = b; out->size = m->reclen; *tmp = b;
    return 0;
}
static int rec_put(const DB *db, DBT *key, const DBT *data0, unsigned flags) {
    mdb_t *m = M(db);
    if (m_ro(m)) return -1;
    DBT data; void *tmp;
    if (rec_fix(m, data0, &data, &tmp)) return -1;
    int rc = -1;
    u32 r = flags == R_CURSOR ? (u32)(m->cur + 1) : rec_key(key);
    switch (flags) {
    case 0: case R_NOOVERWRITE: case R_SETCURSOR: case R_CURSOR:
        if (!r || (flags == R_CURSOR && m->cur < 0)) { cx_errno = 22; break; }
        if (r <= (u32)m->n) {
            if (flags == R_NOOVERWRITE) { rc = 1; break; }
            if (kv_set(&m->e[r - 1].v, &m->e[r - 1].vn, data.data, data.size)) break;
            m->dirty = 1;
        } else {
            DBT empty = {(void *)"", 0}, ef; void *et;           /* buracos viram registros vazios */
            if (rec_fix(m, &empty, &ef, &et)) break;
            int bad = 0;
            while (!bad && (u32)m->n < r - 1) bad = rec_insert(m, m->n, &ef);
            free(et);
            if (bad || rec_insert(m, m->n, &data)) break;
        }
        if (flags == R_SETCURSOR) m->cur = r - 1;
        rc = 0;
        break;
    case R_IAFTER: case R_IBEFORE:
        if (!r || r > (u32)m->n) { cx_errno = 22; break; }
        if (rec_insert(m, flags == R_IAFTER ? r : r - 1, &data)) break;
        m->recno_out = flags == R_IAFTER ? r + 1 : r;
        key->data = &m->recno_out; key->size = sizeof m->recno_out;   /* a chave volta com o recno novo */
        rc = 0;
        break;
    default: cx_errno = 22;
    }
    free(tmp);
    return rc;
}
static int rec_del(const DB *db, const DBT *key, unsigned flags) {
    mdb_t *m = M(db);
    if (m_ro(m)) return -1;
    long i;
    if (flags == R_CURSOR) i = m->cur;
    else if (!flags) { u32 r = rec_key(key); if (!r) { cx_errno = 22; return -1; } i = (long)r - 1; }
    else { cx_errno = 22; return -1; }
    if (i < 0 || i >= m->n) return 1;
    m_remove(m, i);                                                    /* os seguintes descem um número */
    return 0;
}
static int rec_seq(const DB *db, DBT *key, DBT *data, unsigned flags) {
    mdb_t *m = M(db);
    long i;
    switch (flags) {
    case R_CURSOR: { u32 r = rec_key(key); if (!r) { cx_errno = 22; return -1; } i = (long)r - 1; break; }
    case R_FIRST: i = 0; break;
    case R_LAST: i = m->n - 1; break;
    case R_NEXT: i = m->cur < 0 ? 0 : m->cur + 1; break;
    case R_PREV: i = m->cur < 0 ? m->n - 1 : m->cur - 1; break;
    default: cx_errno = 22; return -1;
    }
    if (i < 0 || i >= m->n) return 1;
    m->cur = i;
    m->recno_out = (u32)(i + 1);
    key->data = &m->recno_out; key->size = sizeof m->recno_out;
    data->data = m->e[i].v; data->size = m->e[i].vn;
    return 0;
}
static int rec_sync(const DB *db, unsigned flags) {
    mdb_t *m = M(db);
    if (flags && flags != R_RECNOSYNC) { cx_errno = 22; return -1; }
    if (!m->dirty || m->fd < 0 || m->rdonly) return 0;
    if (lseek(m->fd, 0, 0) < 0) return -1;
    long long off = 0;
    for (long i = 0; i < m->n; i++) {
        if (m->e[i].vn && write(m->fd, m->e[i].v, m->e[i].vn) != (long)m->e[i].vn) return -1;
        off += (long long)m->e[i].vn;
        if (!m->fixed) { if (write(m->fd, &m->bval, 1) != 1) return -1; off++; }
    }
    if (ftruncate(m->fd, off)) return -1;
    m->dirty = 0;
    return 0;
}
DB *__rec_open(const char *fname, int flags, int mode, const RECNOINFO *info, int dflags) {
    (void)dflags;
    if (info && (info->flags & ~(unsigned long)(R_FIXEDLEN | R_NOKEY | 0x04))) { cx_errno = 22; return 0; }
    DB *db = calloc(1, sizeof *db);
    mdb_t *m = calloc(1, sizeof *m);
    if (!db || !m) { free(db); free(m); return 0; }
    m->cur = -1; m->fd = -1;
    m->fixed = info && (info->flags & R_FIXEDLEN);
    m->reclen = info ? info->reclen : 0;
    m->bval = info && (info->bval || m->fixed) ? info->bval : '\n';
    if (m->fixed && !info->bval) m->bval = ' ';
    if (m->fixed && !m->reclen) { free(db); free(m); cx_errno = 22; return 0; }
    m->rdonly = (flags & O_ACCMODE) == O_RDONLY;
    db->type = DB_RECNO; db->internal = m;
    db->close = m_close; db->del = rec_del; db->get = rec_get; db->put = rec_put; db->seq = rec_seq; db->sync = rec_sync; db->fd = m_fd;
    if (fname) {
        int fd = open(fname, flags, mode);
        if (fd < 0) { free(m); free(db); return 0; }
        m->fd = fd;
        size_t cap = 4096, len = 0;
        char *t = malloc(cap);
        for (long r; t && (r = read(fd, t + len, cap - len)) > 0;) {
            len += (size_t)r;
            if (len == cap) { cap *= 2; char *n = realloc(t, cap); if (!n) { free(t); t = 0; } else t = n; }
        }
        if (!t) { m_close(db); return 0; }
        for (size_t p = 0; p < len;) {
            DBT d;
            if (m->fixed) {
                size_t n = len - p < m->reclen ? len - p : m->reclen;
                d.data = t + p; d.size = n;
                DBT f; void *tmp;
                if (rec_fix(m, &d, &f, &tmp) || rec_insert(m, m->n, &f)) { free(tmp); free(t); m_close(db); return 0; }
                free(tmp);
                p += n;
            } else {
                char *e = memchr(t + p, m->bval, len - p);
                size_t n = e ? (size_t)(e - (t + p)) : len - p;
                d.data = t + p; d.size = n;
                if (rec_insert(m, m->n, &d)) { free(t); m_close(db); return 0; }
                p += n + (e ? 1 : 0);
            }
        }
        free(t);
        m->dirty = 0;
    }
    return db;
}
/* __dbpanic: depois de um erro grave do banco, tudo menos o close falha com RET_ERROR (o mesmo do DB 1.85) */
void __dbpanic(DB *db) {
    if (!db) return;
    db->del = (void *)panic_err; db->get = (void *)panic_err; db->put = (void *)panic_err;
    db->seq = (void *)panic_err; db->sync = (void *)panic_err; db->fd = (void *)panic_err;
}
