/*
 * mOS libSystem — libnetsnmp.25: containers (container.h, container_binary_array.h, container_list_ssll.h,
 * container_null.h, container_iterator.h), arquivos e texto (file_utils.h, text_utils.h, dir_utils.h) e a
 * leitura das opções de linha de comando das ferramentas (snmp_parse_args.h). Escrito a partir das
 * assinaturas do SDK.
 */
#include "netsnmp_onda13.h"

int getopt(int argc, char *const argv[], const char *optstring);
extern char *optarg;
extern int optind, opterr, optopt, optreset;
int setenv(const char *name, const char *value, int overwrite);
int fstat(int fd, struct stat *st);

/* dados globais que o SDK declara no snmp_api.h e no var_struct.h */
int external_signal_scheduled[NUM_EXTERNAL_SIGS];
void (*external_signal_handler[NUM_EXTERNAL_SIGS])(int);
long long_return;
u_char return_buf[258];

/* ------------------------------------------------------------------ comparações */
typedef struct { char *name; } ns_named;
typedef struct { long index; } ns_long_key;
typedef struct { u_long index; } ns_ulong_key;
typedef struct { int32_t index; } ns_i32_key;
typedef struct { uint32_t index; } ns_u32_key;

int netsnmp_compare_netsnmp_index(const void *lhs, const void *rhs)
{
    const netsnmp_index *l = (const netsnmp_index *)lhs, *r = (const netsnmp_index *)rhs;
    return snmp_oid_compare(l->oids, l->len, r->oids, r->len);
}

int netsnmp_ncompare_netsnmp_index(const void *lhs, const void *rhs)
{
    const netsnmp_index *l = (const netsnmp_index *)lhs, *r = (const netsnmp_index *)rhs;
    return snmp_oid_ncompare(l->oids, l->len, r->oids, r->len, r->len);
}

int netsnmp_compare_cstring(const void *lhs, const void *rhs) { return strcmp(((const ns_named *)lhs)->name, ((const ns_named *)rhs)->name); }

int netsnmp_ncompare_cstring(const void *lhs, const void *rhs)
{
    const char *r = ((const ns_named *)rhs)->name;
    return strncmp(((const ns_named *)lhs)->name, r, strlen(r));
}

int netsnmp_compare_direct_cstring(const void *lhs, const void *rhs) { return strcmp((const char *)lhs, (const char *)rhs); }

#define NS_CMP_KEY(T, a, b) (((const T *)(a))->index < ((const T *)(b))->index ? -1 : ((const T *)(a))->index > ((const T *)(b))->index ? 1 : 0)
int netsnmp_compare_long(const void *lhs, const void *rhs) { return NS_CMP_KEY(ns_long_key, lhs, rhs); }
int netsnmp_compare_ulong(const void *lhs, const void *rhs) { return NS_CMP_KEY(ns_ulong_key, lhs, rhs); }
int netsnmp_compare_int32(const void *lhs, const void *rhs) { return NS_CMP_KEY(ns_i32_key, lhs, rhs); }
int netsnmp_compare_uint32(const void *lhs, const void *rhs) { return NS_CMP_KEY(ns_u32_key, lhs, rhs); }

int netsnmp_compare_mem(const char *lhs, size_t lhs_len, const char *rhs, size_t rhs_len)
{
    int rc = memcmp(lhs, rhs, lhs_len < rhs_len ? lhs_len : rhs_len);
    if (rc) return rc;
    return lhs_len < rhs_len ? -1 : lhs_len > rhs_len ? 1 : 0;
}

/* ------------------------------------------------------------------ registro de fábricas */
struct ns_factory_reg {
    char *name;
    netsnmp_factory *factory;
    netsnmp_container_compare *compare;
    struct ns_factory_reg *next;
};
static struct ns_factory_reg *ns_factories;
static int ns_containers_inited;

int netsnmp_container_register_with_compare(const char *name, netsnmp_factory *f, netsnmp_container_compare *c)
{
    struct ns_factory_reg *r;
    if (!name || !f) return -1;
    for (r = ns_factories; r; r = r->next)
        if (!strcmp(r->name, name)) {
            r->factory = f;
            r->compare = c;
            return 0;
        }
    r = (struct ns_factory_reg *)calloc(1, sizeof(*r));
    if (!r) return -1;
    r->name = mos_ns13_strdup(name);
    if (!r->name) {
        free(r);
        return -1;
    }
    r->factory = f;
    r->compare = c;
    r->next = ns_factories;
    ns_factories = r;
    return 0;
}

int netsnmp_container_register(const char *name, netsnmp_factory *f) { return netsnmp_container_register_with_compare(name, f, NULL); }

static struct ns_factory_reg *ns_find_reg(const char *type)
{
    struct ns_factory_reg *r;
    if (!ns_containers_inited) netsnmp_container_init_list();
    for (r = ns_factories; r && type; r = r->next)
        if (!strcmp(r->name, type)) return r;
    return NULL;
}

netsnmp_factory *netsnmp_container_get_factory(const char *type)
{
    struct ns_factory_reg *r = ns_find_reg(type);
    return r ? r->factory : NULL;
}

static netsnmp_container *ns_produce(struct ns_factory_reg *r, const char *name)
{
    netsnmp_container *c;
    if (!r || !r->factory || !r->factory->produce) return NULL;
    c = (netsnmp_container *)r->factory->produce();
    if (!c) return NULL;
    if (r->compare) c->compare = r->compare;
    if (!c->container_name) c->container_name = mos_ns13_strdup(name);
    return c;
}

netsnmp_container *netsnmp_container_get(const char *type) { return ns_produce(ns_find_reg(type), type); }

netsnmp_factory *netsnmp_container_find_factory(const char *type_list)
{
    char buf[256], *tok, *st = NULL;
    if (!type_list) return NULL;
    snprintf(buf, sizeof(buf), "%s", type_list);
    for (tok = strtok_r(buf, ":", &st); tok; tok = strtok_r(NULL, ":", &st)) {
        netsnmp_factory *f = netsnmp_container_get_factory(tok);
        if (f) return f;
    }
    return NULL;
}

netsnmp_container *netsnmp_container_find(const char *type_list)
{
    char buf[256], *tok, *st = NULL;
    netsnmp_container *c = NULL;
    if (type_list) {
        snprintf(buf, sizeof(buf), "%s", type_list);
        for (tok = strtok_r(buf, ":", &st); tok && !c; tok = strtok_r(NULL, ":", &st)) c = ns_produce(ns_find_reg(tok), tok);
    }
    /* nenhum tipo pedido existe: vale o padrão, como no macOS */
    if (!c) c = ns_produce(ns_find_reg("default"), "default");
    if (c && type_list) {
        free(c->container_name);
        c->container_name = mos_ns13_strdup(type_list);
    }
    return c;
}

void netsnmp_container_add_index(netsnmp_container *primary, netsnmp_container *new_index)
{
    netsnmp_container *cur;
    if (!primary || !new_index) return;
    for (cur = primary; cur->next; cur = cur->next)
        ;
    cur->next = new_index;
    new_index->prev = cur;
}

int netsnmp_container_data_dup(netsnmp_container *dup, netsnmp_container *c)
{
    if (!dup || !c) return -1;
    if (c->container_name) dup->container_name = mos_ns13_strdup(c->container_name);
    dup->compare = c->compare;
    dup->ncompare = c->ncompare;
    dup->release = c->release;
    dup->insert_filter = c->insert_filter;
    dup->free_item = c->free_item;
    dup->sync = c->sync;
    dup->flags = c->flags;
    return 0;
}

void netsnmp_container_simple_free(void *data, void *context)
{
    (void)context;
    free(data);
}

void netsnmp_init_container(netsnmp_container *c, netsnmp_container_rc *init, netsnmp_container_rc *cfree, netsnmp_container_size *size,
                            netsnmp_container_compare *cmp, netsnmp_container_op *ins, netsnmp_container_op *rem, netsnmp_container_rtn *fnd)
{
    if (!c) return;
    c->init = init;
    c->cfree = cfree;
    c->get_size = size;
    c->compare = cmp;
    c->insert = ins;
    c->remove = rem;
    c->find = fnd;
    c->free_item = netsnmp_container_simple_free;
}

/* as funções inline do container.h, para o código do próprio libnetsnmp */
static int ns_insert_helper(netsnmp_container *x, const void *k)
{
    while (x && x->insert_filter && x->insert_filter(x, k) == 1) x = x->next;
    if (x) {
        int rc = x->insert(x, k);
        if (rc) {
            snmp_log(LOG_DEBUG, "error on subcontainer '%s' insert (%d)\n", x->container_name ? x->container_name : "", rc);
        } else {
            rc = ns_insert_helper(x->next, k);
            if (rc) x->remove(x, k);
        }
        return rc;
    }
    return 0;
}

int mos_ns13_container_insert(netsnmp_container *x, const void *k)
{
    if (!x) return -1;
    while (x->prev) x = x->prev;
    return ns_insert_helper(x, k);
}

int mos_ns13_container_remove(netsnmp_container *x, const void *k)
{
    int rc = 0;
    if (!x) return -1;
    while (x->next) x = x->next;
    while (x) {
        int rc2 = x->remove(x, k);
        if (rc2 && !(x->insert_filter && x->insert_filter(x, k) == 1)) rc = rc2;
        x = x->prev;
    }
    return rc;
}

int mos_ns13_container_free(netsnmp_container *x)
{
    int rc = 0;
    if (!x) return -1;
    while (x->next) x = x->next;
    while (x) {
        netsnmp_container *p = x->prev;
        char *name = x->container_name;
        x->container_name = NULL;
        if (x->cfree(x)) rc = -1;
        free(name);
        x = p;
    }
    return rc;
}

void mos_ns13_container_clear(netsnmp_container *x, netsnmp_container_obj_func *f, void *c)
{
    if (!x) return;
    while (x->next) x = x->next;
    while (x->prev) {
        x->clear(x, NULL, c);
        x = x->prev;
    }
    x->clear(x, f, c);
}

/* ------------------------------------------------------------------ binary_array */
typedef struct {
    size_t max_size, count;
    int dirty;
    void **data;
} ns_barray;

typedef struct {
    netsnmp_iterator base;
    size_t pos;
} ns_barray_it;

static ns_barray *ns_ba(netsnmp_container *c) { return (ns_barray *)c->container_data; }

static void ns_ba_sort(netsnmp_container *c)
{
    ns_barray *t = ns_ba(c);
    size_t i, j;
    if (!t->dirty || !c->compare) return;
    /* ordenação por inserção: o array vem quase em ordem */
    for (i = 1; i < t->count; i++) {
        void *v = t->data[i];
        for (j = i; j > 0 && c->compare(t->data[j - 1], v) > 0; j--) t->data[j] = t->data[j - 1];
        t->data[j] = v;
    }
    t->dirty = 0;
}

/* índice do primeiro elemento >= key (ou > key com strict) */
static size_t ns_ba_lower(netsnmp_container *c, const void *key, int strict)
{
    ns_barray *t = ns_ba(c);
    size_t lo = 0, hi = t->count;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        int r = c->compare(t->data[mid], key);
        if (r < 0 || (strict && r == 0)) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

static void *ns_ba_find(netsnmp_container *c, const void *key)
{
    ns_barray *t = ns_ba(c);
    size_t i;
    if (!t->count || !key) return NULL;
    if (c->flags & CONTAINER_KEY_UNSORTED) {
        for (i = 0; i < t->count; i++)
            if (c->compare(t->data[i], key) == 0) return t->data[i];
        return NULL;
    }
    ns_ba_sort(c);
    i = ns_ba_lower(c, key, 0);
    return i < t->count && c->compare(t->data[i], key) == 0 ? t->data[i] : NULL;
}

static void *ns_ba_find_next(netsnmp_container *c, const void *key)
{
    ns_barray *t = ns_ba(c);
    size_t i;
    if (!t->count) return NULL;
    ns_ba_sort(c);
    if (!key) return t->data[0];
    i = ns_ba_lower(c, key, 1);
    return i < t->count ? t->data[i] : NULL;
}

static int ns_ba_insert(netsnmp_container *c, const void *entry)
{
    ns_barray *t = ns_ba(c);
    size_t pos;
    if (!entry) return -1;
    if (!(c->flags & CONTAINER_KEY_ALLOW_DUPLICATES) && ns_ba_find(c, entry)) return -1;
    if (t->count == t->max_size) {
        size_t nm = t->max_size ? t->max_size * 2 : 10;
        void **nd = (void **)realloc(t->data, nm * sizeof(void *));
        if (!nd) return -1;
        t->data = nd;
        t->max_size = nm;
    }
    if (c->flags & CONTAINER_KEY_UNSORTED) {
        t->data[t->count++] = (void *)entry;
    } else {
        ns_ba_sort(c);
        pos = ns_ba_lower(c, entry, 1);
        memmove(t->data + pos + 1, t->data + pos, (t->count - pos) * sizeof(void *));
        t->data[pos] = (void *)entry;
        t->count++;
    }
    c->sync++;
    return 0;
}

int netsnmp_binary_array_remove(netsnmp_container *c, const void *key, void **save)
{
    ns_barray *t;
    size_t i;
    if (save) *save = NULL;
    if (!c || !key) return -1;
    t = ns_ba(c);
    if (!t->count) return 0;
    if (c->flags & CONTAINER_KEY_UNSORTED) {
        for (i = 0; i < t->count && c->compare(t->data[i], key) != 0; i++)
            ;
    } else {
        ns_ba_sort(c);
        i = ns_ba_lower(c, key, 0);
        if (i < t->count && c->compare(t->data[i], key) != 0) i = t->count;
    }
    if (i >= t->count) return -1;
    if (save) *save = t->data[i];
    memmove(t->data + i, t->data + i + 1, (t->count - i - 1) * sizeof(void *));
    t->count--;
    c->sync++;
    return 0;
}

static int ns_ba_remove(netsnmp_container *c, const void *key) { return netsnmp_binary_array_remove(c, key, NULL); }

static size_t ns_ba_size(netsnmp_container *c) { return ns_ba(c)->count; }

static void ns_ba_for_each(netsnmp_container *c, netsnmp_container_obj_func *f, void *ctx)
{
    ns_barray *t = ns_ba(c);
    size_t i;
    if (!f) return;
    ns_ba_sort(c);
    for (i = 0; i < t->count; i++) f(t->data[i], ctx);
}

static void ns_ba_clear(netsnmp_container *c, netsnmp_container_obj_func *f, void *ctx)
{
    ns_barray *t = ns_ba(c);
    size_t i;
    if (f)
        for (i = 0; i < t->count; i++) f(t->data[i], ctx);
    t->count = 0;
    t->dirty = 0;
    c->sync++;
}

void netsnmp_binary_array_release(netsnmp_container *c)
{
    if (!c) return;
    if (c->container_data) {
        free(ns_ba(c)->data);
        free(c->container_data);
    }
    free(c);
}

static int ns_ba_free(netsnmp_container *c)
{
    netsnmp_binary_array_release(c);
    return 0;
}

int netsnmp_binary_array_options_set(netsnmp_container *c, int set, u_int flags)
{
    if (!c) return -1;
    if (set) {
        if ((c->flags & CONTAINER_KEY_UNSORTED) && !(flags & CONTAINER_KEY_UNSORTED)) ns_ba(c)->dirty = 1;
        c->flags = flags;
        if (ns_ba(c)->dirty) ns_ba_sort(c);
        return 0;
    }
    return (c->flags & flags) == flags;
}

static int ns_ba_options(netsnmp_container *c, int set, u_int flags) { return netsnmp_binary_array_options_set(c, set, flags); }

static netsnmp_void_array *ns_ba_subset(netsnmp_container *c, void *key)
{
    ns_barray *t = ns_ba(c);
    netsnmp_void_array *va;
    size_t start, end;
    netsnmp_container_compare *nc = c->ncompare ? c->ncompare : c->compare;
    if (!key || !t->count) return NULL;
    ns_ba_sort(c);
    for (start = 0; start < t->count && nc(t->data[start], key) < 0; start++)
        ;
    for (end = start; end < t->count && nc(t->data[end], key) == 0; end++)
        ;
    if (end == start) return NULL;
    va = (netsnmp_void_array *)calloc(1, sizeof(*va));
    if (!va) return NULL;
    va->size = end - start;
    va->array = (void **)malloc(va->size * sizeof(void *));
    if (!va->array) {
        free(va);
        return NULL;
    }
    memcpy(va->array, t->data + start, va->size * sizeof(void *));
    return va;
}

static void *ns_bai_cur(netsnmp_iterator *it)
{
    ns_barray_it *bi = (ns_barray_it *)it;
    ns_barray *t = ns_ba(it->container);
    if (it->sync != it->container->sync) return NULL;
    return bi->pos < t->count ? t->data[bi->pos] : NULL;
}

static void *ns_bai_first(netsnmp_iterator *it)
{
    ns_barray_it *bi = (ns_barray_it *)it;
    ns_ba_sort(it->container);
    it->sync = it->container->sync;
    bi->pos = 0;
    return ns_bai_cur(it);
}

static void *ns_bai_next(netsnmp_iterator *it)
{
    ns_barray_it *bi = (ns_barray_it *)it;
    if (it->sync != it->container->sync) return NULL;
    bi->pos++;
    return ns_bai_cur(it);
}

static void *ns_bai_last(netsnmp_iterator *it)
{
    ns_barray_it *bi = (ns_barray_it *)it;
    ns_barray *t = ns_ba(it->container);
    ns_ba_sort(it->container);
    it->sync = it->container->sync;
    bi->pos = t->count ? t->count - 1 : 0;
    return ns_bai_cur(it);
}

static int ns_bai_reset(netsnmp_iterator *it)
{
    ns_bai_first(it);
    return 0;
}

static int ns_bai_remove(netsnmp_iterator *it)
{
    void *cur = ns_bai_cur(it);
    ns_barray_it *bi = (ns_barray_it *)it;
    if (!cur) return -1;
    netsnmp_binary_array_remove(it->container, cur, NULL);
    it->sync = it->container->sync;
    if (bi->pos > 0) bi->pos--;
    return 0;
}

static int ns_bai_release(netsnmp_iterator *it)
{
    free(it);
    return 0;
}

static netsnmp_iterator *ns_ba_iterator(netsnmp_container *c)
{
    ns_barray_it *it = (ns_barray_it *)calloc(1, sizeof(*it));
    if (!it) return NULL;
    it->base.container = c;
    it->base.first = ns_bai_first;
    it->base.next = ns_bai_next;
    it->base.curr = ns_bai_cur;
    it->base.last = ns_bai_last;
    it->base.reset = ns_bai_reset;
    it->base.remove = ns_bai_remove;
    it->base.release = ns_bai_release;
    ns_ba_sort(c);
    it->base.sync = c->sync;
    return &it->base;
}

static netsnmp_container *ns_ba_dup(netsnmp_container *c, void *ctx, u_int flags)
{
    netsnmp_container *d;
    ns_barray *t = ns_ba(c), *dt;
    (void)ctx;
    if (flags) return NULL;
    d = netsnmp_container_get_binary_array();
    if (!d) return NULL;
    netsnmp_container_data_dup(d, c);
    dt = ns_ba(d);
    if (t->count) {
        dt->data = (void **)malloc(t->count * sizeof(void *));
        if (!dt->data) {
            mos_ns13_container_free(d);
            return NULL;
        }
        memcpy(dt->data, t->data, t->count * sizeof(void *));
        dt->count = dt->max_size = t->count;
        dt->dirty = t->dirty;
    }
    return d;
}

static int ns_ba_init(netsnmp_container *c)
{
    (void)c;
    return 0;
}

netsnmp_container *netsnmp_container_get_binary_array(void)
{
    netsnmp_container *c = (netsnmp_container *)calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->container_data = calloc(1, sizeof(ns_barray));
    if (!c->container_data) {
        free(c);
        return NULL;
    }
    c->get_size = ns_ba_size;
    c->init = ns_ba_init;
    c->cfree = ns_ba_free;
    c->insert = ns_ba_insert;
    c->remove = ns_ba_remove;
    c->find = ns_ba_find;
    c->find_next = ns_ba_find_next;
    c->get_subset = ns_ba_subset;
    c->get_iterator = ns_ba_iterator;
    c->for_each = ns_ba_for_each;
    c->clear = ns_ba_clear;
    c->duplicate = ns_ba_dup;
    c->options = ns_ba_options;
    c->free_item = netsnmp_container_simple_free;
    c->compare = netsnmp_compare_netsnmp_index;
    c->ncompare = netsnmp_ncompare_netsnmp_index;
    return c;
}

static void *ns_ba_produce(void) { return netsnmp_container_get_binary_array(); }
static netsnmp_factory ns_ba_factory = {"binary_array", ns_ba_produce, NULL};

netsnmp_factory *netsnmp_container_get_binary_array_factory(void) { return &ns_ba_factory; }

void netsnmp_container_binary_array_init(void)
{
    netsnmp_container_register("binary_array", &ns_ba_factory);
}

/* ------------------------------------------------------------------ lista ligada (ordenada, sem ordem, fifo) */
typedef struct ns_node {
    void *data;
    struct ns_node *next;
} ns_node;

typedef struct {
    ns_node *head, *tail;
    size_t count;
    int unsorted, fifo;
} ns_list;

typedef struct {
    netsnmp_iterator base;
    ns_node *pos;
} ns_list_it;

static ns_list *ns_ls(netsnmp_container *c) { return (ns_list *)c->container_data; }

static void *ns_ls_find(netsnmp_container *c, const void *key)
{
    ns_node *n;
    if (!key) return NULL;
    for (n = ns_ls(c)->head; n; n = n->next) {
        int r = c->compare(n->data, key);
        if (r == 0) return n->data;
        if (r > 0 && !ns_ls(c)->unsorted) break;
    }
    return NULL;
}

static void *ns_ls_find_next(netsnmp_container *c, const void *key)
{
    ns_node *n = ns_ls(c)->head;
    if (!key) return n ? n->data : NULL;
    if (ns_ls(c)->unsorted) {
        /* sem ordem: o seguinte é o nó depois da chave */
        for (; n; n = n->next)
            if (c->compare(n->data, key) == 0) return n->next ? n->next->data : NULL;
        return NULL;
    }
    for (; n; n = n->next)
        if (c->compare(n->data, key) > 0) return n->data;
    return NULL;
}

static int ns_ls_insert(netsnmp_container *c, const void *entry)
{
    ns_list *l = ns_ls(c);
    ns_node *n = (ns_node *)malloc(sizeof(*n)), *p, *prev = NULL;
    if (!n) return -1;
    n->data = (void *)entry;
    n->next = NULL;
    if (l->fifo) {
        if (l->tail) l->tail->next = n;
        else l->head = n;
        l->tail = n;
    } else if (l->unsorted || !c->compare) {
        n->next = l->head;
        l->head = n;
        if (!l->tail) l->tail = n;
    } else {
        for (p = l->head; p && c->compare(p->data, entry) <= 0; p = p->next) prev = p;
        n->next = p;
        if (prev) prev->next = n;
        else l->head = n;
        if (!p) l->tail = n;
    }
    l->count++;
    c->sync++;
    return 0;
}

static int ns_ls_remove(netsnmp_container *c, const void *key)
{
    ns_list *l = ns_ls(c);
    ns_node *n, *prev = NULL;
    for (n = l->head; n; prev = n, n = n->next)
        if (n->data == key || (c->compare && c->compare(n->data, key) == 0)) {
            if (prev) prev->next = n->next;
            else l->head = n->next;
            if (l->tail == n) l->tail = prev;
            free(n);
            l->count--;
            c->sync++;
            return 0;
        }
    return -1;
}

static size_t ns_ls_size(netsnmp_container *c) { return ns_ls(c)->count; }

static void ns_ls_for_each(netsnmp_container *c, netsnmp_container_obj_func *f, void *ctx)
{
    ns_node *n, *nx;
    if (!f) return;
    for (n = ns_ls(c)->head; n; n = nx) {
        nx = n->next;
        f(n->data, ctx);
    }
}

static void ns_ls_clear(netsnmp_container *c, netsnmp_container_obj_func *f, void *ctx)
{
    ns_list *l = ns_ls(c);
    while (l->head) {
        ns_node *n = l->head;
        l->head = n->next;
        if (f) f(n->data, ctx);
        free(n);
    }
    l->tail = NULL;
    l->count = 0;
    c->sync++;
}

static int ns_ls_free(netsnmp_container *c)
{
    ns_ls_clear(c, NULL, NULL);
    free(c->container_data);
    free(c);
    return 0;
}

static void *ns_lsi_first(netsnmp_iterator *it)
{
    ns_list_it *li = (ns_list_it *)it;
    it->sync = it->container->sync;
    li->pos = ns_ls(it->container)->head;
    return li->pos ? li->pos->data : NULL;
}

static void *ns_lsi_cur(netsnmp_iterator *it)
{
    ns_list_it *li = (ns_list_it *)it;
    if (it->sync != it->container->sync) return NULL;
    return li->pos ? li->pos->data : NULL;
}

static void *ns_lsi_next(netsnmp_iterator *it)
{
    ns_list_it *li = (ns_list_it *)it;
    if (it->sync != it->container->sync || !li->pos) return NULL;
    li->pos = li->pos->next;
    return li->pos ? li->pos->data : NULL;
}

static void *ns_lsi_last(netsnmp_iterator *it)
{
    ns_list_it *li = (ns_list_it *)it;
    it->sync = it->container->sync;
    li->pos = ns_ls(it->container)->tail;
    return li->pos ? li->pos->data : NULL;
}

static int ns_lsi_reset(netsnmp_iterator *it)
{
    ns_lsi_first(it);
    return 0;
}

static int ns_lsi_remove(netsnmp_iterator *it)
{
    ns_list_it *li = (ns_list_it *)it;
    ns_node *n, *prev = NULL;
    void *d;
    if (it->sync != it->container->sync || !li->pos) return -1;
    for (n = ns_ls(it->container)->head; n && n != li->pos; n = n->next) prev = n;
    d = li->pos->data;
    ns_ls_remove(it->container, d);
    li->pos = prev;
    it->sync = it->container->sync;
    return 0;
}

static int ns_lsi_release(netsnmp_iterator *it)
{
    free(it);
    return 0;
}

static netsnmp_iterator *ns_ls_iterator(netsnmp_container *c)
{
    ns_list_it *it = (ns_list_it *)calloc(1, sizeof(*it));
    if (!it) return NULL;
    it->base.container = c;
    it->base.first = ns_lsi_first;
    it->base.next = ns_lsi_next;
    it->base.curr = ns_lsi_cur;
    it->base.last = ns_lsi_last;
    it->base.reset = ns_lsi_reset;
    it->base.remove = ns_lsi_remove;
    it->base.release = ns_lsi_release;
    it->base.sync = c->sync;
    it->pos = ns_ls(c)->head;
    return &it->base;
}

static int ns_ls_options(netsnmp_container *c, int set, u_int flags)
{
    if (set) {
        c->flags = flags;
        return 0;
    }
    return (c->flags & flags) == flags;
}

static netsnmp_container *ns_ls_new(int unsorted, int fifo)
{
    netsnmp_container *c = (netsnmp_container *)calloc(1, sizeof(*c));
    ns_list *l;
    if (!c) return NULL;
    l = (ns_list *)calloc(1, sizeof(*l));
    if (!l) {
        free(c);
        return NULL;
    }
    l->unsorted = unsorted;
    l->fifo = fifo;
    c->container_data = l;
    c->get_size = ns_ls_size;
    c->init = ns_ba_init;
    c->cfree = ns_ls_free;
    c->insert = ns_ls_insert;
    c->remove = ns_ls_remove;
    c->find = ns_ls_find;
    c->find_next = ns_ls_find_next;
    c->get_iterator = ns_ls_iterator;
    c->for_each = ns_ls_for_each;
    c->clear = ns_ls_clear;
    c->options = ns_ls_options;
    c->free_item = netsnmp_container_simple_free;
    c->compare = netsnmp_compare_netsnmp_index;
    c->ncompare = netsnmp_ncompare_netsnmp_index;
    if (unsorted) c->flags |= CONTAINER_KEY_UNSORTED;
    return c;
}

netsnmp_container *netsnmp_container_get_ssll(void) { return ns_ls_new(0, 0); }
netsnmp_container *netsnmp_container_get_usll(void) { return ns_ls_new(1, 0); }
netsnmp_container *netsnmp_container_get_fifo(void) { return ns_ls_new(1, 1); }
netsnmp_container *netsnmp_container_get_singly_linked_list(int fifo) { return fifo ? netsnmp_container_get_fifo() : netsnmp_container_get_usll(); }

static void *ns_ssll_produce(void) { return netsnmp_container_get_ssll(); }
static void *ns_usll_produce(void) { return netsnmp_container_get_usll(); }
static void *ns_fifo_produce(void) { return netsnmp_container_get_fifo(); }
static netsnmp_factory ns_ssll_factory = {"sorted_singly_linked_list", ns_ssll_produce, NULL};
static netsnmp_factory ns_usll_factory = {"unsorted_singly_linked_list", ns_usll_produce, NULL};
static netsnmp_factory ns_fifo_factory = {"fifo", ns_fifo_produce, NULL};

netsnmp_factory *netsnmp_container_get_ssll_factory(void) { return &ns_ssll_factory; }
netsnmp_factory *netsnmp_container_get_usll_factory(void) { return &ns_usll_factory; }
netsnmp_factory *netsnmp_container_get_fifo_factory(void) { return &ns_fifo_factory; }

void netsnmp_container_ssll_init(void)
{
    netsnmp_container_register("sorted_singly_linked_list", &ns_ssll_factory);
    netsnmp_container_register("unsorted_singly_linked_list", &ns_usll_factory);
    netsnmp_container_register("lifo", &ns_usll_factory);
    netsnmp_container_register("fifo", &ns_fifo_factory);
}

/* ------------------------------------------------------------------ null: aceita tudo e não guarda nada */
static int ns_null_insert(netsnmp_container *c, const void *e)
{
    (void)c;
    (void)e;
    return 0;
}
static int ns_null_remove(netsnmp_container *c, const void *e)
{
    (void)c;
    (void)e;
    return 0;
}
static void *ns_null_find(netsnmp_container *c, const void *k)
{
    (void)c;
    (void)k;
    return NULL;
}
static size_t ns_null_size(netsnmp_container *c)
{
    (void)c;
    return 0;
}
static void ns_null_each(netsnmp_container *c, netsnmp_container_obj_func *f, void *ctx)
{
    (void)c;
    (void)f;
    (void)ctx;
}
static int ns_null_free(netsnmp_container *c)
{
    free(c);
    return 0;
}

netsnmp_container *netsnmp_container_get_null(void)
{
    netsnmp_container *c = (netsnmp_container *)calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->get_size = ns_null_size;
    c->init = ns_ba_init;
    c->cfree = ns_null_free;
    c->insert = ns_null_insert;
    c->remove = ns_null_remove;
    c->find = ns_null_find;
    c->find_next = ns_null_find;
    c->for_each = ns_null_each;
    c->clear = ns_null_each;
    c->compare = netsnmp_compare_netsnmp_index;
    return c;
}

static void *ns_null_produce(void) { return netsnmp_container_get_null(); }
static netsnmp_factory ns_null_factory = {"null", ns_null_produce, NULL};
netsnmp_factory *netsnmp_container_get_null_factory(void) { return &ns_null_factory; }
void netsnmp_container_null_init(void) { netsnmp_container_register("null", &ns_null_factory); }

/* ------------------------------------------------------------------ iterator: container sobre os laços do usuário */
typedef struct {
    netsnmp_container c;
    Netsnmp_Iterator_Loop_Key *get_first, *get_next;
    Netsnmp_Iterator_Loop_Data *get_data;
    Netsnmp_Iterator_Data *free_user_ctx;
    Netsnmp_Iterator_Ctx *init_loop_ctx, *cleanup_loop_ctx;
    Netsnmp_Iterator_Ctx_Dup *save_pos;
    Netsnmp_Iterator_Data *insert_data, *remove_data;
    Netsnmp_Iterator_Op *get_size;
    int sorted;
    void *user_ctx;
} ns_iter_cont;

static void *ns_ic_data(ns_iter_cont *ic, netsnmp_ref_void *loop, netsnmp_ref_void *key)
{
    netsnmp_ref_void d = {NULL};
    if (!ic->get_data) return key->val;
    if (ic->get_data(ic->user_ctx, loop, &d) != 0) return NULL;
    return d.val;
}

/* percorre tudo: modo 0 acha igual, modo 1 acha o menor maior que a chave */
static void *ns_ic_search(netsnmp_container *c, const void *key, int mode)
{
    ns_iter_cont *ic = (ns_iter_cont *)c;
    netsnmp_ref_void loop = {NULL}, k = {NULL}, best_loop = {NULL};
    void *best = NULL, *best_key = NULL;
    int rc;
    if (ic->init_loop_ctx && ic->init_loop_ctx(ic->user_ctx, &loop) != 0) return NULL;
    for (rc = ic->get_first(ic->user_ctx, &loop, &k); rc == 0 && k.val; rc = ic->get_next(ic->user_ctx, &loop, &k)) {
        int r = key ? c->compare(k.val, key) : 1;
        if (mode == 0 && r == 0) {
            best = ns_ic_data(ic, &loop, &k);
            break;
        }
        if (mode == 1 && r > 0 && (!best_key || c->compare(k.val, best_key) < 0)) {
            best_key = k.val;
            best = ns_ic_data(ic, &loop, &k);
            if (ic->sorted || !key) break;
        }
    }
    (void)best_loop;
    if (ic->cleanup_loop_ctx) ic->cleanup_loop_ctx(ic->user_ctx, &loop);
    return best;
}

static void *ns_ic_find(netsnmp_container *c, const void *key) { return key ? ns_ic_search(c, key, 0) : NULL; }
static void *ns_ic_find_next(netsnmp_container *c, const void *key) { return ns_ic_search(c, key, 1); }

static size_t ns_ic_size(netsnmp_container *c)
{
    ns_iter_cont *ic = (ns_iter_cont *)c;
    netsnmp_ref_void loop = {NULL}, k = {NULL};
    size_t n = 0;
    int rc;
    if (ic->get_size) return (size_t)ic->get_size(ic->user_ctx);
    if (ic->init_loop_ctx && ic->init_loop_ctx(ic->user_ctx, &loop) != 0) return 0;
    for (rc = ic->get_first(ic->user_ctx, &loop, &k); rc == 0 && k.val; rc = ic->get_next(ic->user_ctx, &loop, &k)) n++;
    if (ic->cleanup_loop_ctx) ic->cleanup_loop_ctx(ic->user_ctx, &loop);
    return n;
}

static void ns_ic_for_each(netsnmp_container *c, netsnmp_container_obj_func *f, void *ctx)
{
    ns_iter_cont *ic = (ns_iter_cont *)c;
    netsnmp_ref_void loop = {NULL}, k = {NULL};
    int rc;
    if (!f) return;
    if (ic->init_loop_ctx && ic->init_loop_ctx(ic->user_ctx, &loop) != 0) return;
    for (rc = ic->get_first(ic->user_ctx, &loop, &k); rc == 0 && k.val; rc = ic->get_next(ic->user_ctx, &loop, &k)) f(ns_ic_data(ic, &loop, &k), ctx);
    if (ic->cleanup_loop_ctx) ic->cleanup_loop_ctx(ic->user_ctx, &loop);
}

static int ns_ic_insert(netsnmp_container *c, const void *data)
{
    ns_iter_cont *ic = (ns_iter_cont *)c;
    /* sem a função do usuário não há onde guardar */
    return ic->insert_data ? ic->insert_data(ic->user_ctx, data) : -1;
}

static int ns_ic_remove(netsnmp_container *c, const void *data)
{
    ns_iter_cont *ic = (ns_iter_cont *)c;
    return ic->remove_data ? ic->remove_data(ic->user_ctx, data) : -1;
}

static int ns_ic_free(netsnmp_container *c)
{
    ns_iter_cont *ic = (ns_iter_cont *)c;
    if (ic->free_user_ctx) ic->free_user_ctx(ic->user_ctx, ic->user_ctx);
    free(ic);
    return 0;
}

static void ns_ic_clear(netsnmp_container *c, netsnmp_container_obj_func *f, void *ctx)
{
    /* os dados são do usuário: limpar só chama a função para cada um */
    ns_ic_for_each(c, f, ctx);
}

netsnmp_container *netsnmp_container_iterator_get(void *iterator_user_ctx, netsnmp_container_compare *compare, Netsnmp_Iterator_Loop_Key *get_first,
                                                  Netsnmp_Iterator_Loop_Key *get_next, Netsnmp_Iterator_Loop_Data *get_data,
                                                  Netsnmp_Iterator_Ctx_Dup *save_pos, Netsnmp_Iterator_Ctx *init_loop_ctx,
                                                  Netsnmp_Iterator_Ctx *cleanup_loop_ctx, Netsnmp_Iterator_Data *free_user_ctx, int sorted)
{
    ns_iter_cont *ic;
    if (!get_first || !get_next) return NULL;
    ic = (ns_iter_cont *)calloc(1, sizeof(*ic));
    if (!ic) return NULL;
    ic->user_ctx = iterator_user_ctx;
    ic->get_first = get_first;
    ic->get_next = get_next;
    ic->get_data = get_data;
    ic->save_pos = save_pos;
    ic->init_loop_ctx = init_loop_ctx;
    ic->cleanup_loop_ctx = cleanup_loop_ctx;
    ic->free_user_ctx = free_user_ctx;
    ic->sorted = sorted;
    ic->c.compare = compare ? compare : netsnmp_compare_netsnmp_index;
    ic->c.get_size = ns_ic_size;
    ic->c.init = ns_ba_init;
    ic->c.cfree = ns_ic_free;
    ic->c.insert = ns_ic_insert;
    ic->c.remove = ns_ic_remove;
    ic->c.find = ns_ic_find;
    ic->c.find_next = ns_ic_find_next;
    ic->c.for_each = ns_ic_for_each;
    ic->c.clear = ns_ic_clear;
    return &ic->c;
}

void netsnmp_container_iterator_set_data_cb(netsnmp_container *c, Netsnmp_Iterator_Data *insert_data, Netsnmp_Iterator_Data *remove_data,
                                            Netsnmp_Iterator_Op *get_size)
{
    ns_iter_cont *ic = (ns_iter_cont *)c;
    if (!ic) return;
    ic->insert_data = insert_data;
    ic->remove_data = remove_data;
    ic->get_size = get_size;
}

/* ------------------------------------------------------------------ registro padrão */
void netsnmp_container_init_list(void)
{
    if (ns_containers_inited) return;
    ns_containers_inited = 1;
    netsnmp_container_binary_array_init();
    netsnmp_container_ssll_init();
    netsnmp_container_null_init();
    netsnmp_container_register("default", &ns_ba_factory);
    netsnmp_container_register("table_container", &ns_ba_factory);
    netsnmp_container_register_with_compare("cstring", &ns_ba_factory, netsnmp_compare_direct_cstring);
    netsnmp_container_register_with_compare("string", &ns_ba_factory, netsnmp_compare_cstring);
    netsnmp_container_register_with_compare("string_binary_array", &ns_ba_factory, netsnmp_compare_cstring);
    netsnmp_container_register_with_compare("linked_list", &ns_ssll_factory, NULL);
    netsnmp_container_register_with_compare("ssll_container", &ns_ssll_factory, NULL);
}

void netsnmp_container_free_list(void)
{
    while (ns_factories) {
        struct ns_factory_reg *n = ns_factories->next;
        free(ns_factories->name);
        free(ns_factories);
        ns_factories = n;
    }
    ns_containers_inited = 0;
}

/* ------------------------------------------------------------------ file_utils.h */
netsnmp_file *netsnmp_file_create(void)
{
    netsnmp_file *f = (netsnmp_file *)calloc(1, sizeof(*f));
    if (f) f->fd = -1;
    return f;
}

netsnmp_file *netsnmp_file_fill(netsnmp_file *filei, const char *name, int fs_flags, mode_t mode, u_int ns_flags)
{
    if (!filei) {
        filei = netsnmp_file_create();
        if (!filei) return NULL;
    }
    if (name) {
        free(filei->name);
        filei->name = mos_ns13_strdup(name);
    }
    filei->fs_flags = fs_flags;
    filei->ns_flags = ns_flags;
    filei->mode = mode;
    return filei;
}

netsnmp_file *netsnmp_file_new(const char *name, int fs_flags, mode_t mode, u_int ns_flags)
{
    netsnmp_file *f = netsnmp_file_fill(NULL, name, fs_flags, mode, 0);
    if (!f) return NULL;
    if (ns_flags & NETSNMP_FILE_STATS) {
        f->stats = (struct stat *)calloc(1, sizeof(struct stat));
        if (f->stats) stat(name, f->stats);
    }
    if (ns_flags & NETSNMP_FILE_AUTO_OPEN) netsnmp_file_open(f);
    f->ns_flags = ns_flags;
    return f;
}

int netsnmp_file_open(netsnmp_file *filei)
{
    if (!filei) return -1;
    if (filei->fd >= 0) return filei->fd;
    if (!filei->name) return -1;
    filei->fd = filei->mode ? open(filei->name, filei->fs_flags, filei->mode) : open(filei->name, filei->fs_flags);
    if (filei->fd >= 0 && (filei->ns_flags & NETSNMP_FILE_STATS)) {
        if (!filei->stats) filei->stats = (struct stat *)calloc(1, sizeof(struct stat));
        if (filei->stats) fstat(filei->fd, filei->stats);
    }
    return filei->fd;
}

int netsnmp_file_close(netsnmp_file *filei)
{
    int rc = 0;
    if (!filei) return -1;
    if (filei->fd > 0) rc = close(filei->fd);
    filei->fd = -1;
    return rc;
}

int netsnmp_file_release(netsnmp_file *filei)
{
    int rc = 0;
    if (!filei) return -1;
    if (filei->fd > 0 && !(filei->ns_flags & NETSNMP_FILE_NO_AUTOCLOSE)) rc = close(filei->fd);
    free(filei->name);
    free(filei->stats);
    free(filei);
    return rc;
}

void netsnmp_file_container_free(netsnmp_file *file, void *context)
{
    (void)context;
    netsnmp_file_release(file);
}

int netsnmp_file_compare_name(netsnmp_file *lhs, netsnmp_file *rhs) { return strcmp(lhs->name, rhs->name); }

/* ------------------------------------------------------------------ text_utils.h */
static void ns_tvi_free(void *data, void *ctx)
{
    netsnmp_token_value_index *t = (netsnmp_token_value_index *)data;
    (void)ctx;
    if (!t) return;
    free(t->token);
    free(t->value.cp);
    free(t);
}

static int ns_read_line(int fd, char *buf, size_t cap, char *pend, size_t *pendlen)
{
    /* lê uma linha de fd usando um resto pendente entre chamadas */
    size_t n = 0;
    for (;;) {
        size_t i;
        for (i = 0; i < *pendlen; i++)
            if (pend[i] == '\n') break;
        if (i < *pendlen) {
            size_t cp = i < cap - 1 - n ? i : cap - 1 - n;
            memcpy(buf + n, pend, cp);
            n += cp;
            buf[n] = 0;
            memmove(pend, pend + i + 1, *pendlen - i - 1);
            *pendlen -= i + 1;
            return 1;
        }
        {
            size_t cp = *pendlen < cap - 1 - n ? *pendlen : cap - 1 - n;
            memcpy(buf + n, pend, cp);
            n += cp;
            *pendlen = 0;
        }
        {
            ssize_t r = read(fd, pend, 1024);
            if (r <= 0) {
                buf[n] = 0;
                return n > 0;
            }
            *pendlen = (size_t)r;
        }
    }
}

netsnmp_container *netsnmp_file_text_parse(netsnmp_file *f, netsnmp_container *cin, int parse_mode, u_int flags, void *context)
{
    netsnmp_container *c = cin;
    netsnmp_line_process_info *lpi = (netsnmp_line_process_info *)context;
    char line[STRINGMAX], pend[1024];
    size_t pendlen = 0, index = 0;
    int fd, opened_here = 0;
    (void)flags;
    if (!f) return NULL;
    if (f->fd < 0) {
        if (netsnmp_file_open(f) < 0) return NULL;
        opened_here = 1;
    }
    fd = f->fd;
    if (!c) {
        if (parse_mode == PM_INDEX_STRING_STRING) {
            c = netsnmp_container_find("string_binary_array");
            if (c) c->flags |= CONTAINER_KEY_ALLOW_DUPLICATES;
        } else {
            c = netsnmp_container_find("text_list:fifo");
        }
        if (!c) goto fim;
    }
    if (parse_mode == PM_USER_FUNCTION && (!lpi || !lpi->process)) goto fim;
    while (ns_read_line(fd, line, sizeof(line), pend, &pendlen)) {
        char *cp = line;
        if (parse_mode == PM_SAVE_EVERYTHING) {
            char *s = mos_ns13_strdup(line);
            if (s && mos_ns13_container_insert(c, s) != 0) free(s);
        } else if (parse_mode == PM_INDEX_STRING_STRING) {
            netsnmp_token_value_index *t;
            char *sp;
            while (*cp == ' ' || *cp == '\t') cp++;
            if (!*cp || *cp == '#') continue;
            t = (netsnmp_token_value_index *)calloc(1, sizeof(*t));
            if (!t) break;
            sp = cp;
            while (*sp && *sp != ' ' && *sp != '\t') sp++;
            t->token = (char *)mos_ns13_memdup(cp, (size_t)(sp - cp) + 1);
            if (t->token) t->token[sp - cp] = 0;
            while (*sp == ' ' || *sp == '\t') sp++;
            t->value.cp = mos_ns13_strdup(sp);
            t->index = ++index;
            if (!t->token || mos_ns13_container_insert(c, t) != 0) ns_tvi_free(t, NULL);
        } else if (parse_mode == PM_USER_FUNCTION) {
            netsnmp_line_info li;
            void *mem = NULL;
            int rc;
            memset(&li, 0, sizeof(li));
            li.index = ++index;
            li.line = line;
            li.line_len = strlen(line);
            li.line_max = sizeof(line);
            li.start = line;
            li.start_len = li.line_len;
            if (lpi->mem_size) {
                mem = calloc(1, lpi->mem_size);
                if (!mem) break;
            }
            rc = lpi->process(&li, mem, lpi);
            if (rc == PMLP_RC_MEMORY_USED) {
                if (mem && mos_ns13_container_insert(c, mem) != 0) free(mem);
            } else {
                free(mem);
                if (rc == PMLP_RC_STOP_PROCESSING) break;
            }
        }
    }
fim:
    if (opened_here) netsnmp_file_close(f);
    return c;
}

static int ns_token_line(netsnmp_line_info *li, void *mem, struct netsnmp_line_process_info_s *lpi)
{
    netsnmp_token_value_index *t = (netsnmp_token_value_index *)mem;
    char *cp = li->start, *sp;
    u_int type = lpi->user_context ? *(u_int *)lpi->user_context : PMLP_TYPE_STRING;
    while (*cp == ' ' || *cp == '\t') cp++;
    if (!*cp || *cp == '#') return PMLP_RC_MEMORY_UNUSED;
    sp = cp;
    while (*sp && *sp != ' ' && *sp != '\t') sp++;
    t->token = (char *)mos_ns13_memdup(cp, (size_t)(sp - cp) + 1);
    if (!t->token) return PMLP_RC_MEMORY_UNUSED;
    t->token[sp - cp] = 0;
    while (*sp == ' ' || *sp == '\t') sp++;
    switch (type) {
    case PMLP_TYPE_UNSIGNED: t->value.ul = (u_long)strtoul(sp, NULL, 0); break;
    case PMLP_TYPE_INTEGER: t->value.sl = strtol(sp, NULL, 0); break;
    case PMLP_TYPE_BOOLEAN: t->value.ul = (!strcasecmp(sp, "true") || !strcasecmp(sp, "yes") || atoi(sp)) ? 1 : 0; break;
    default: t->value.cp = mos_ns13_strdup(sp); break;
    }
    t->index = li->index;
    return PMLP_RC_MEMORY_USED;
}

netsnmp_container *netsnmp_text_token_container_from_file(const char *file, u_int flags, netsnmp_container *c, void *context)
{
    netsnmp_line_process_info lpi;
    netsnmp_file *fp;
    netsnmp_container *r;
    u_int type = context ? *(u_int *)context : PMLP_TYPE_STRING;
    if (!file) return NULL;
    fp = netsnmp_file_fill(NULL, file, O_RDONLY, 0, 0);
    if (!fp) return NULL;
    memset(&lpi, 0, sizeof(lpi));
    lpi.mem_size = sizeof(netsnmp_token_value_index);
    lpi.process = ns_token_line;
    lpi.user_context = &type;
    if (!c) {
        c = netsnmp_container_find("string:binary_array");
        if (!c) {
            netsnmp_file_release(fp);
            return NULL;
        }
        c->compare = netsnmp_compare_cstring;
        c->flags |= CONTAINER_KEY_ALLOW_DUPLICATES;
        if (type == PMLP_TYPE_STRING) c->free_item = ns_tvi_free;
    }
    (void)flags;
    r = netsnmp_file_text_parse(fp, c, PM_USER_FUNCTION, 0, &lpi);
    netsnmp_file_release(fp);
    return r;
}

/* ------------------------------------------------------------------ dir_utils.h */
static void ns_dir_file_free(void *data, void *ctx)
{
    netsnmp_file_container_free((netsnmp_file *)data, ctx);
}

static int ns_dir_read(netsnmp_container *c, const char *dirname, netsnmp_directory_filter *filter, void *filter_ctx, u_int flags, size_t baselen)
{
    DIR *d = opendir(dirname);
    struct dirent *e;
    char path[SNMP_MAXPATH];
    if (!d) return -1;
    while ((e = readdir(d)) != NULL) {
        struct stat st;
        int isdir;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(path, sizeof(path), "%s/%s", dirname, e->d_name);
        isdir = stat(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFDIR;
        if (flags & NETSNMP_DIR_NSFILE) {
            netsnmp_file *nf = netsnmp_file_new((flags & NETSNMP_DIR_RELATIVE_PATH) ? path + baselen : path, 0, 0,
                                                (flags & NETSNMP_DIR_NSFILE_STATS) ? NETSNMP_FILE_STATS : 0);
            if (!nf) continue;
            if ((flags & NETSNMP_DIR_NSFILE_STATS) && nf->stats) stat(path, nf->stats);
            if (filter && !filter(nf, filter_ctx)) {
                netsnmp_file_release(nf);
            } else if (mos_ns13_container_insert(c, nf) != 0) {
                netsnmp_file_release(nf);
            }
        } else {
            const char *name = (flags & NETSNMP_DIR_RELATIVE_PATH) ? path + baselen : path;
            if (!filter || filter(path, filter_ctx)) {
                char *s = mos_ns13_strdup(name);
                if (s && mos_ns13_container_insert(c, s) != 0) free(s);
            }
        }
        if (isdir && (flags & NETSNMP_DIR_RECURSE)) ns_dir_read(c, path, filter, filter_ctx, flags, baselen);
    }
    closedir(d);
    return 0;
}

netsnmp_container *netsnmp_directory_container_read_some(netsnmp_container *user_container, const char *dirname, netsnmp_directory_filter *filter,
                                                         void *filter_ctx, u_int flags)
{
    netsnmp_container *c = user_container;
    size_t baselen;
    if (!dirname) return NULL;
    if (!c) {
        c = netsnmp_container_find("directory_container:cstring");
        if (!c) return NULL;
        if (flags & NETSNMP_DIR_NSFILE) {
            c->compare = netsnmp_compare_cstring;
            c->free_item = ns_dir_file_free;
        } else {
            c->compare = netsnmp_compare_direct_cstring;
            c->free_item = netsnmp_container_simple_free;
        }
        if (flags & NETSNMP_DIR_ALLOW_DUPLICATES) c->flags |= CONTAINER_KEY_ALLOW_DUPLICATES;
        if (!(flags & NETSNMP_DIR_SORTED)) c->flags |= CONTAINER_KEY_UNSORTED;
    }
    baselen = strlen(dirname) + 1;
    if (ns_dir_read(c, dirname, filter, filter_ctx, flags, baselen) != 0) {
        if (!user_container) netsnmp_directory_container_free(c);
        return NULL;
    }
    if (!user_container && CONTAINER_SIZE(c) == 0 && !(flags & NETSNMP_DIR_EMPTY_OK)) {
        netsnmp_directory_container_free(c);
        return NULL;
    }
    return c;
}

void netsnmp_directory_container_free(netsnmp_container *c)
{
    if (!c) return;
    mos_ns13_container_clear(c, c->free_item ? c->free_item : netsnmp_container_simple_free, NULL);
    mos_ns13_container_free(c);
}

/* ------------------------------------------------------------------ snmp_parse_args.h */
void snmp_parse_args_usage(FILE *outf)
{
    fprintf(outf, "[OPTIONS] AGENT");
}

void snmp_parse_args_descriptions(FILE *outf)
{
    fprintf(outf, "  Version:  %s\n", netsnmp_get_version());
    fprintf(outf, "  Web:      http://www.net-snmp.org/\n");
    fprintf(outf, "  Email:    net-snmp-coders@lists.sourceforge.net\n\n");
    fprintf(outf, "  -h, --help\t\tdisplay this help message\n");
    fprintf(outf, "  -H\t\t\tdisplay configuration file directives understood\n");
    fprintf(outf, "  -v 1|2c|3\t\tspecifies SNMP version to use\n");
    fprintf(outf, "  -V, --version\t\tdisplay package version number\n");
    fprintf(outf, "SNMP Version 1 or 2c specific\n");
    fprintf(outf, "  -c COMMUNITY\t\tset the community string\n");
    fprintf(outf, "SNMP Version 3 specific\n");
    fprintf(outf, "  -a PROTOCOL\t\tset authentication protocol (MD5|SHA)\n");
    fprintf(outf, "  -A PASSPHRASE\t\tset authentication protocol pass phrase\n");
    fprintf(outf, "  -e ENGINE-ID\t\tset security engine ID (e.g. 800000020109840301)\n");
    fprintf(outf, "  -E ENGINE-ID\t\tset context engine ID (e.g. 800000020109840301)\n");
    fprintf(outf, "  -l LEVEL\t\tset security level (noAuthNoPriv|authNoPriv|authPriv)\n");
    fprintf(outf, "  -n CONTEXT\t\tset context name (e.g. bridge1)\n");
    fprintf(outf, "  -u USER-NAME\t\tset security name (e.g. bert)\n");
    fprintf(outf, "  -x PROTOCOL\t\tset privacy protocol (DES|AES)\n");
    fprintf(outf, "  -X PASSPHRASE\t\tset privacy protocol pass phrase\n");
    fprintf(outf, "  -Z BOOTS,TIME\t\tset destination engine boots/time\n");
    fprintf(outf, "General communication options\n");
    fprintf(outf, "  -r RETRIES\t\tset the number of retries\n");
    fprintf(outf, "  -t TIMEOUT\t\tset the request timeout (in seconds)\n");
    fprintf(outf, "Debugging\n");
    fprintf(outf, "  -d\t\t\tdump input/output packets in hexadecimal\n");
    fprintf(outf, "  -D[TOKEN[,...]]\tturn on debugging output for the specified TOKENs\n");
    fprintf(outf, "General options\n");
    fprintf(outf, "  -m MIB[:...]\t\tload given list of MIBs (ALL loads everything)\n");
    fprintf(outf, "  -M DIR[:...]\t\tlook in given list of directories for MIBs\n");
    fprintf(outf, "  -P MIBOPTS\t\tToggle various defaults controlling MIB parsing\n");
    fprintf(outf, "  -O OUTOPTS\t\tToggle various defaults controlling output display\n");
    fprintf(outf, "  -I INOPTS\t\tToggle various defaults controlling input parsing\n");
    fprintf(outf, "  -L LOGOPTS\t\tToggle various defaults controlling logging\n");
    fflush(outf);
}

static int ns_hex_option(const char *arg, u_char **out, size_t *outlen)
{
    u_char *b = NULL;
    size_t bl = 0, off = 0;
    if (!snmp_hex_to_binary(&b, &bl, &off, 1, arg)) {
        free(b);
        return 0;
    }
    *out = b;
    *outlen = off;
    return 1;
}

int netsnmp_parse_args(int argc, char **argv, netsnmp_session *session, const char *localOpts, void (*proc)(int, char *const *, int), int flags)
{
    char opts[256];
    int c, zero_sensitive = !(flags & NETSNMP_PARSE_ARGS_NOZERO), logging_set = 0;
    char *Apsz = NULL, *Xpsz = NULL;
    const char *app;
    if (!session) return NETSNMP_PARSE_ARGS_ERROR;
    (void)zero_sensitive;
    snmp_sess_init(session);
    snprintf(opts, sizeof(opts), "Y:VhHm:M:O:I:P:D:dv:r:t:c:Z:e:E:n:u:l:x:X:a:A:p:T:-:3:L:%s", localOpts ? localOpts : "");
    optind = 1;
    optreset = 1;
    while ((c = getopt(argc, argv, opts)) != -1) {
        switch (c) {
        case '-':
            if (!strcmp(optarg, "help")) return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            if (!strcmp(optarg, "version")) {
                fprintf(NS_STDERR, "NET-SNMP version: %s\n", netsnmp_get_version());
                return NETSNMP_PARSE_ARGS_SUCCESS_EXIT;
            }
            handle_long_opt(optarg);
            break;
        case 'V':
            fprintf(NS_STDERR, "NET-SNMP version: %s\n", netsnmp_get_version());
            return NETSNMP_PARSE_ARGS_SUCCESS_EXIT;
        case 'h':
            return NETSNMP_PARSE_ARGS_ERROR_USAGE;
        case 'H':
            app = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
            init_snmp(app ? app : "snmpapp");
            fprintf(NS_STDERR, "Configuration directives understood:\n");
            read_config_print_usage("  ");
            return NETSNMP_PARSE_ARGS_SUCCESS_EXIT;
        case 'Y':
            netsnmp_config_remember(optarg);
            break;
        case 'm':
            setenv("MIBS", optarg, 1);
            break;
        case 'M':
            netsnmp_set_mib_directory(optarg);
            break;
        case 'O': {
            char *cp = snmp_out_toggle_options(optarg);
            if (cp) {
                fprintf(NS_STDERR, "Unknown output option passed to -O: %c.\n", *cp);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            break;
        }
        case 'I': {
            char *cp = snmp_in_toggle_options(optarg);
            if (cp) {
                fprintf(NS_STDERR, "Unknown input option passed to -I: %c.\n", *cp);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            break;
        }
        case 'P': {
            char *cp = snmp_mib_toggle_options(optarg);
            if (cp) {
                fprintf(NS_STDERR, "Unknown parsing option passed to -P: %c.\n", *cp);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            break;
        }
        case 'D':
            debug_register_tokens(optarg);
            snmp_set_do_debugging(1);
            break;
        case 'd':
            netsnmp_ds_set_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DUMP_PACKET, 1);
            break;
        case 'L':
            if (snmp_log_options(optarg, argc, argv) < 0) return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            logging_set = 1;
            break;
        case 'v':
            if (!strcmp(optarg, "1")) session->version = SNMP_VERSION_1;
            else if (!strcasecmp(optarg, "2c")) session->version = SNMP_VERSION_2c;
            else if (!strcmp(optarg, "3")) session->version = SNMP_VERSION_3;
            else {
                fprintf(NS_STDERR, "Invalid version specified after -v flag: %s\n", optarg);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            break;
        case 'p':
            fprintf(NS_STDERR, "Warning: -p option is no longer used - ");
            fprintf(NS_STDERR, "specify the remote host as HOST:PORT\n");
            return NETSNMP_PARSE_ARGS_ERROR_USAGE;
        case 'T':
            fprintf(NS_STDERR, "Warning: -T option is no longer used - ");
            fprintf(NS_STDERR, "specify the remote host as TRANSPORT:HOST\n");
            return NETSNMP_PARSE_ARGS_ERROR_USAGE;
        case 't': {
            char *e;
            double t = strtod(optarg, &e);
            if (*e || t < 0) {
                fprintf(NS_STDERR, "Invalid timeout in seconds after -t flag.\n");
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            session->timeout = (long)(t * 1000000L);
            break;
        }
        case 'r': {
            char *e;
            long r = strtol(optarg, &e, 10);
            if (*e) {
                fprintf(NS_STDERR, "Invalid number of retries after -r flag.\n");
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            session->retries = (int)r;
            break;
        }
        case 'c':
            session->community = (u_char *)mos_ns13_strdup(optarg);
            session->community_len = strlen(optarg);
            break;
        case 'Z': {
            char *cp = strchr(optarg, ',');
            session->engineBoots = (u_int)strtoul(optarg, NULL, 10);
            if (!cp) {
                fprintf(NS_STDERR, "Need engine boots and engine time after -Z flag.\n");
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            session->engineTime = (u_int)strtoul(cp + 1, NULL, 10);
            break;
        }
        case 'e':
            if (!ns_hex_option(optarg, &session->securityEngineID, &session->securityEngineIDLen) || session->securityEngineIDLen == 0) {
                fprintf(NS_STDERR, "Bad engine ID value after -e flag.\n");
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            break;
        case 'E':
            if (!ns_hex_option(optarg, &session->contextEngineID, &session->contextEngineIDLen) || session->contextEngineIDLen == 0) {
                fprintf(NS_STDERR, "Bad engine ID value after -E flag.\n");
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            break;
        case 'n':
            session->contextName = mos_ns13_strdup(optarg);
            session->contextNameLen = strlen(optarg);
            break;
        case 'u':
            session->securityName = mos_ns13_strdup(optarg);
            session->securityNameLen = strlen(optarg);
            break;
        case 'l': {
            int l = parse_secLevel_conf(NULL, optarg);
            if (l < 0) {
                fprintf(NS_STDERR, "Invalid security level specified after -l flag: %s\n", optarg);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            session->securityLevel = l;
            break;
        }
        case 'a':
            if (!strcasecmp(optarg, "MD5")) {
                session->securityAuthProto = (oid *)mos_ns13_memdup(usmHMACMD5AuthProtocol, sizeof(usmHMACMD5AuthProtocol));
            } else if (!strcasecmp(optarg, "SHA")) {
                session->securityAuthProto = (oid *)mos_ns13_memdup(usmHMACSHA1AuthProtocol, sizeof(usmHMACSHA1AuthProtocol));
            } else {
                fprintf(NS_STDERR, "Invalid authentication protocol specified after -a flag: %s\n", optarg);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            session->securityAuthProtoLen = USM_LENGTH_OID_TRANSFORM;
            break;
        case 'x':
            if (!strcasecmp(optarg, "DES")) {
                session->securityPrivProto = (oid *)mos_ns13_memdup(usmDESPrivProtocol, sizeof(usmDESPrivProtocol));
            } else if (!strcasecmp(optarg, "AES") || !strcasecmp(optarg, "AES128")) {
                session->securityPrivProto = (oid *)mos_ns13_memdup(usmAESPrivProtocol, sizeof(usmAESPrivProtocol));
            } else {
                fprintf(NS_STDERR, "Invalid privacy protocol specified after -x flag: %s\n", optarg);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            session->securityPrivProtoLen = USM_LENGTH_OID_TRANSFORM;
            break;
        case 'A':
            Apsz = optarg;
            break;
        case 'X':
            Xpsz = optarg;
            break;
        case '3': {
            /* -3m/-3M: chave mestra em hexa; -3k/-3K: chave localizada */
            int which = 0;
            const char *v = NULL;
            if (!optarg[0] || !optarg[1]) {
                fprintf(NS_STDERR, "Missing value after -3%s.\n", optarg);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            if (optarg[0] == 'm') which = NETSNMP_DS_LIB_AUTHMASTERKEY;
            else if (optarg[0] == 'M') which = NETSNMP_DS_LIB_PRIVMASTERKEY;
            else if (optarg[0] == 'k') which = NETSNMP_DS_LIB_AUTHLOCALIZEDKEY;
            else if (optarg[0] == 'K') which = NETSNMP_DS_LIB_PRIVLOCALIZEDKEY;
            else {
                fprintf(NS_STDERR, "Unknown -3 option: -3%c\n", optarg[0]);
                return NETSNMP_PARSE_ARGS_ERROR_USAGE;
            }
            v = optarg + 1;
            netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, which, v);
            break;
        }
        case '?':
            return NETSNMP_PARSE_ARGS_ERROR_USAGE;
        default:
            if (proc) proc(argc, argv, c);
            break;
        }
    }
    if (!logging_set && !(flags & NETSNMP_PARSE_ARGS_NOLOGGING)) snmp_enable_stderrlog();
    app = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    init_snmp(app ? app : "snmpapp");
    if (session->version == SNMP_DEFAULT_VERSION) session->version = netsnmp_ds_get_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SNMPVERSION);
    if (Apsz) {
        session->securityAuthKeyLen = USM_AUTH_KU_LEN;
        if (!session->securityAuthProto) {
            const oid *d = get_default_authtype(&session->securityAuthProtoLen);
            session->securityAuthProto = (oid *)mos_ns13_memdup(d, session->securityAuthProtoLen * sizeof(oid));
        }
        if (generate_Ku(session->securityAuthProto, (u_int)session->securityAuthProtoLen, (u_char *)Apsz, strlen(Apsz), session->securityAuthKey,
                        &session->securityAuthKeyLen) != SNMPERR_SUCCESS) {
            snmp_perror(argv[0]);
            fprintf(NS_STDERR, "Error generating a key (Ku) from the supplied authentication pass phrase. \n");
            return NETSNMP_PARSE_ARGS_ERROR;
        }
    }
    if (Xpsz) {
        session->securityPrivKeyLen = USM_PRIV_KU_LEN;
        if (!session->securityAuthProto) {
            const oid *d = get_default_authtype(&session->securityAuthProtoLen);
            session->securityAuthProto = (oid *)mos_ns13_memdup(d, session->securityAuthProtoLen * sizeof(oid));
        }
        if (generate_Ku(session->securityAuthProto, (u_int)session->securityAuthProtoLen, (u_char *)Xpsz, strlen(Xpsz), session->securityPrivKey,
                        &session->securityPrivKeyLen) != SNMPERR_SUCCESS) {
            snmp_perror(argv[0]);
            fprintf(NS_STDERR, "Error generating a key (Ku) from the supplied privacy pass phrase. \n");
            return NETSNMP_PARSE_ARGS_ERROR;
        }
    }
    if (optind == argc) {
        fprintf(NS_STDERR, "No hostname specified.\n");
        return NETSNMP_PARSE_ARGS_ERROR_USAGE;
    }
    session->peername = argv[optind++];
    if (session->version == SNMP_VERSION_3 && !session->securityName) {
        const char *n = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SECNAME);
        if (n) {
            session->securityName = mos_ns13_strdup(n);
            session->securityNameLen = strlen(n);
        }
    }
    if (session->version != SNMP_VERSION_3 && !session->community) {
        const char *cm = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_COMMUNITY);
        if (!cm) {
            fprintf(NS_STDERR, "No community name specified.\n");
            return NETSNMP_PARSE_ARGS_ERROR_USAGE;
        }
        session->community = (u_char *)mos_ns13_strdup(cm);
        session->community_len = strlen(cm);
    }
    return optind;
}

int snmp_parse_args(int argc, char **argv, netsnmp_session *session, const char *localOpts, void (*proc)(int, char *const *, int))
{
    return netsnmp_parse_args(argc, argv, session, localOpts, proc, 0);
}
