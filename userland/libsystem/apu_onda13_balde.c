/*
 * mOS libSystem — APR-util: buckets e brigadas (apr_buckets.h). O alocador de buckets sobre os nós do apr_allocator
 * (nós pequenos reaproveitados numa lista livre, grandes direto do alocador), as operações de brigada (dividir,
 * particionar, achatar, quebrar linha, iovec, escrita com buffer no último bucket heap) e os dez tipos: FLUSH, EOS,
 * IMMORTAL, TRANSIENT, HEAP, POOL (que vira HEAP quando o pool morre), MMAP, FILE (lê em pedaços ou mapeia), PIPE e
 * SOCKET. Código original do mOS escrito a partir do header público.
 */
#include "apu_onda13_int.h"

/* ================================================================ alocador */
typedef struct no_cab {
    apr_size_t size;
    apr_bucket_alloc_t *alloc;
    apr_memnode_t *memnode;
    struct no_cab *next;
} no_cab;
#define CAB_TAM APR_ALIGN_DEFAULT(sizeof(no_cab))
#define NO_PEQUENO (APR_BUCKET_ALLOC_SIZE + CAB_TAM)
#define BLOCO_AMT (8192 - APR_MEMNODE_T_SIZE)
struct apr_bucket_alloc_t {
    apr_pool_t *pool;
    apr_allocator_t *allocator;
    no_cab *freelist;
    apr_memnode_t *blocks;
};
static apr_status_t aloc_limpa(void *d) {
    apr_bucket_alloc_t *l = d;
    apr_allocator_free(l->allocator, l->blocks);
    return APR_SUCCESS;
}
apr_bucket_alloc_t *apr_bucket_alloc_create_ex(apr_allocator_t *allocator) {
    apr_memnode_t *b = apr_allocator_alloc(allocator, BLOCO_AMT);
    if (!b) return NULL;
    apr_bucket_alloc_t *l = (apr_bucket_alloc_t *)b->first_avail;
    l->pool = NULL;
    l->allocator = allocator;
    l->freelist = NULL;
    l->blocks = b;
    b->first_avail += APR_ALIGN_DEFAULT(sizeof *l);
    return l;
}
apr_bucket_alloc_t *apr_bucket_alloc_create(apr_pool_t *p) {
    apr_bucket_alloc_t *l = apr_bucket_alloc_create_ex(apr_pool_allocator_get(p));
    if (!l) {
        apr_abortfunc_t f = apr_pool_abort_get(p);
        if (f) f(APR_ENOMEM);
        return NULL;
    }
    l->pool = p;
    apr_pool_cleanup_register(p, l, aloc_limpa, apr_pool_cleanup_null);
    return l;
}
void apr_bucket_alloc_destroy(apr_bucket_alloc_t *l) {
    if (l->pool) apr_pool_cleanup_kill(l->pool, l, aloc_limpa);
    apr_allocator_free(l->allocator, l->blocks);
}
apr_size_t apr_bucket_alloc_aligned_floor(apr_bucket_alloc_t *l, apr_size_t size) {
    if (size <= NO_PEQUENO) size = NO_PEQUENO;
    else {
        if (size < APR_MEMNODE_T_SIZE) size = apr_allocator_align(l->allocator, 0);
        else size = apr_allocator_align(l->allocator, size - APR_MEMNODE_T_SIZE);
        size -= APR_MEMNODE_T_SIZE;
    }
    return size - CAB_TAM;
}
void *apr_bucket_alloc(apr_size_t size, apr_bucket_alloc_t *l) {
    no_cab *n;
    apr_memnode_t *ativo = l->blocks;
    size += CAB_TAM;
    if (size <= NO_PEQUENO) {
        if (l->freelist) {
            n = l->freelist;
            l->freelist = n->next;
        } else {
            char *fim = ativo->first_avail + NO_PEQUENO;
            if (fim >= ativo->endp) {
                apr_memnode_t *novo = apr_allocator_alloc(l->allocator, BLOCO_AMT);
                if (!novo) return NULL;
                novo->next = ativo;
                l->blocks = ativo = novo;
                fim = ativo->first_avail + NO_PEQUENO;
            }
            n = (no_cab *)ativo->first_avail;
            n->alloc = l;
            n->memnode = ativo;
            n->size = NO_PEQUENO;
            ativo->first_avail = fim;
        }
    } else {
        apr_memnode_t *m = apr_allocator_alloc(l->allocator, size);
        if (!m) return NULL;
        n = (no_cab *)m->first_avail;
        n->alloc = l;
        n->memnode = m;
        n->size = size;
    }
    return (char *)n + CAB_TAM;
}
void apr_bucket_free(void *mem) {
    no_cab *n = (no_cab *)((char *)mem - CAB_TAM);
    apr_bucket_alloc_t *l = n->alloc;
    if (n->size == NO_PEQUENO) {
        n->next = l->freelist;
        l->freelist = n;
    } else {
        n->memnode->next = NULL;
        apr_allocator_free(l->allocator, n->memnode);
    }
}

/* ================================================================ funções genéricas dos tipos */
apr_status_t apr_bucket_setaside_noop(apr_bucket *data, apr_pool_t *pool) { (void)data; (void)pool; return APR_SUCCESS; }
apr_status_t apr_bucket_setaside_notimpl(apr_bucket *data, apr_pool_t *pool) { (void)data; (void)pool; return APR_ENOTIMPL; }
apr_status_t apr_bucket_split_notimpl(apr_bucket *data, apr_size_t point) { (void)data; (void)point; return APR_ENOTIMPL; }
apr_status_t apr_bucket_copy_notimpl(apr_bucket *e, apr_bucket **c) { (void)e; (void)c; return APR_ENOTIMPL; }
void apr_bucket_destroy_noop(void *data) { (void)data; }

apr_status_t apr_bucket_simple_copy(apr_bucket *a, apr_bucket **b) {
    *b = apr_bucket_alloc(sizeof **b, a->list);
    **b = *a;
    return APR_SUCCESS;
}
apr_status_t apr_bucket_simple_split(apr_bucket *a, apr_size_t point) {
    apr_bucket *b;
    if (point > a->length) return APR_EINVAL;
    apr_bucket_simple_copy(a, &b);
    a->length = point;
    b->length -= point;
    b->start += (apr_off_t)point;
    APR_BUCKET_INSERT_AFTER(a, b);
    return APR_SUCCESS;
}
apr_bucket *apr_bucket_shared_make(apr_bucket *b, void *data, apr_off_t start, apr_size_t length) {
    apr_bucket_refcount *r = data;
    r->refcount = 1;
    b->data = r;
    b->start = start;
    b->length = length;
    return b;
}
int apr_bucket_shared_destroy(void *data) {
    apr_bucket_refcount *r = data;
    r->refcount--;
    return r->refcount == 0;
}
apr_status_t apr_bucket_shared_split(apr_bucket *a, apr_size_t point) {
    apr_status_t st = apr_bucket_simple_split(a, point);
    if (st != APR_SUCCESS) return st;
    ((apr_bucket_refcount *)a->data)->refcount++;
    return APR_SUCCESS;
}
apr_status_t apr_bucket_shared_copy(apr_bucket *a, apr_bucket **b) {
    apr_bucket_simple_copy(a, b);
    ((apr_bucket_refcount *)a->data)->refcount++;
    return APR_SUCCESS;
}
static apr_bucket *novo_bucket(apr_bucket_alloc_t *list) {
    apr_bucket *b = apr_bucket_alloc(sizeof *b, list);
    APR_BUCKET_INIT(b);
    b->free = apr_bucket_free;
    b->list = list;
    return b;
}

/* ================================================================ FLUSH e EOS */
static apr_status_t meta_le(apr_bucket *b, const char **str, apr_size_t *len, apr_read_type_e block) {
    (void)b; (void)block;
    *str = NULL;
    *len = 0;
    return APR_SUCCESS;
}
static apr_status_t flush_copia(apr_bucket *e, apr_bucket **c) { *c = apr_bucket_flush_create(e->list); return APR_SUCCESS; }
static apr_status_t eos_copia(apr_bucket *e, apr_bucket **c) { *c = apr_bucket_eos_create(e->list); return APR_SUCCESS; }
const apr_bucket_type_t apr_bucket_type_flush = {"FLUSH", 5, APR_BUCKET_METADATA, apr_bucket_destroy_noop, meta_le,
                                                 apr_bucket_setaside_noop, apr_bucket_split_notimpl, flush_copia};
const apr_bucket_type_t apr_bucket_type_eos = {"EOS", 5, APR_BUCKET_METADATA, apr_bucket_destroy_noop, meta_le,
                                               apr_bucket_setaside_noop, apr_bucket_split_notimpl, eos_copia};
apr_bucket *apr_bucket_flush_make(apr_bucket *b) {
    b->length = 0;
    b->start = 0;
    b->data = NULL;
    b->type = &apr_bucket_type_flush;
    return b;
}
apr_bucket *apr_bucket_flush_create(apr_bucket_alloc_t *list) { return apr_bucket_flush_make(novo_bucket(list)); }
apr_bucket *apr_bucket_eos_make(apr_bucket *b) {
    b->length = 0;
    b->start = 0;
    b->data = NULL;
    b->type = &apr_bucket_type_eos;
    return b;
}
apr_bucket *apr_bucket_eos_create(apr_bucket_alloc_t *list) { return apr_bucket_eos_make(novo_bucket(list)); }

/* ================================================================ IMMORTAL e TRANSIENT */
static apr_status_t simples_le(apr_bucket *b, const char **str, apr_size_t *len, apr_read_type_e block) {
    (void)block;
    *str = (const char *)b->data + b->start;
    *len = b->length;
    return APR_SUCCESS;
}
static apr_status_t transient_guarda(apr_bucket *b, apr_pool_t *pool) {
    (void)pool;
    b = apr_bucket_heap_make(b, (char *)b->data + b->start, b->length, NULL);
    return b ? APR_SUCCESS : APR_ENOMEM;
}
const apr_bucket_type_t apr_bucket_type_immortal = {"IMMORTAL", 5, APR_BUCKET_DATA, apr_bucket_destroy_noop, simples_le,
                                                    apr_bucket_setaside_noop, apr_bucket_simple_split, apr_bucket_simple_copy};
const apr_bucket_type_t apr_bucket_type_transient = {"TRANSIENT", 5, APR_BUCKET_DATA, apr_bucket_destroy_noop, simples_le,
                                                     transient_guarda, apr_bucket_simple_split, apr_bucket_simple_copy};
apr_bucket *apr_bucket_immortal_make(apr_bucket *b, const char *buf, apr_size_t length) {
    b->data = (char *)buf;
    b->length = length;
    b->start = 0;
    b->type = &apr_bucket_type_immortal;
    return b;
}
apr_bucket *apr_bucket_immortal_create(const char *buf, apr_size_t length, apr_bucket_alloc_t *list) {
    return apr_bucket_immortal_make(novo_bucket(list), buf, length);
}
apr_bucket *apr_bucket_transient_make(apr_bucket *b, const char *buf, apr_size_t length) {
    b->data = (char *)buf;
    b->length = length;
    b->start = 0;
    b->type = &apr_bucket_type_transient;
    return b;
}
apr_bucket *apr_bucket_transient_create(const char *buf, apr_size_t length, apr_bucket_alloc_t *list) {
    return apr_bucket_transient_make(novo_bucket(list), buf, length);
}

/* ================================================================ HEAP */
static void heap_destroi(void *data) {
    apr_bucket_heap *h = data;
    if (apr_bucket_shared_destroy(h)) {
        (*h->free_func)(h->base);
        apr_bucket_free(h);
    }
}
static apr_status_t heap_le(apr_bucket *b, const char **str, apr_size_t *len, apr_read_type_e block) {
    (void)block;
    apr_bucket_heap *h = b->data;
    *str = h->base + b->start;
    *len = b->length;
    return APR_SUCCESS;
}
const apr_bucket_type_t apr_bucket_type_heap = {"HEAP", 5, APR_BUCKET_DATA, heap_destroi, heap_le,
                                                apr_bucket_setaside_noop, apr_bucket_shared_split, apr_bucket_shared_copy};
apr_bucket *apr_bucket_heap_make(apr_bucket *b, const char *buf, apr_size_t length, void (*free_func)(void *data)) {
    apr_bucket_heap *h = apr_bucket_alloc(sizeof *h, b->list);
    if (!free_func) {
        /* sem dono: copia para um buffer do alocador de buckets */
        h->alloc_len = length;
        h->base = apr_bucket_alloc(h->alloc_len, b->list);
        if (!h->base) {
            apr_bucket_free(h);
            return NULL;
        }
        h->free_func = apr_bucket_free;
        memcpy(h->base, buf, length);
    } else {
        h->base = (char *)buf;
        h->alloc_len = length;
        h->free_func = free_func;
    }
    b = apr_bucket_shared_make(b, h, 0, length);
    b->type = &apr_bucket_type_heap;
    return b;
}
apr_bucket *apr_bucket_heap_create(const char *buf, apr_size_t length, void (*free_func)(void *data), apr_bucket_alloc_t *list) {
    return apr_bucket_heap_make(novo_bucket(list), buf, length, free_func);
}

/* ================================================================ POOL: os dados ficam no pool até ele morrer;
 * aí vão para o heap e o bucket passa a se comportar como HEAP (o apr_bucket_pool começa com um apr_bucket_heap) */
static apr_status_t pool_limpa(void *data) {
    apr_bucket_pool *p = data;
    p->heap.base = apr_bucket_alloc(p->heap.alloc_len, p->list);
    memcpy(p->heap.base, p->base, p->heap.alloc_len);
    p->base = NULL;
    p->pool = NULL;
    return APR_SUCCESS;
}
static apr_status_t pool_le(apr_bucket *b, const char **str, apr_size_t *len, apr_read_type_e block) {
    (void)block;
    apr_bucket_pool *p = b->data;
    const char *base = p->base;
    if (!p->pool) {
        b->type = &apr_bucket_type_heap;
        base = p->heap.base;
    }
    *str = base + b->start;
    *len = b->length;
    return APR_SUCCESS;
}
static void pool_destroi(void *data) {
    apr_bucket_pool *p = data;
    if (p->pool) {
        if (apr_bucket_shared_destroy(p)) {
            apr_pool_cleanup_kill(p->pool, p, pool_limpa);
            apr_bucket_free(p);
        }
    } else {
        apr_bucket_type_heap.destroy(p);
    }
}
const apr_bucket_type_t apr_bucket_type_pool = {"POOL", 5, APR_BUCKET_DATA, pool_destroi, pool_le,
                                                apr_bucket_setaside_noop, apr_bucket_shared_split, apr_bucket_shared_copy};
apr_bucket *apr_bucket_pool_make(apr_bucket *b, const char *buf, apr_size_t length, apr_pool_t *pool) {
    apr_bucket_pool *p = apr_bucket_alloc(sizeof *p, b->list);
    p->base = buf;
    p->pool = pool;
    p->list = b->list;
    b = apr_bucket_shared_make(b, p, 0, length);
    b->type = &apr_bucket_type_pool;
    p->heap.alloc_len = length;
    p->heap.base = NULL;
    p->heap.free_func = apr_bucket_free;
    apr_pool_cleanup_register(p->pool, p, pool_limpa, apr_pool_cleanup_null);
    return b;
}
apr_bucket *apr_bucket_pool_create(const char *buf, apr_size_t length, apr_pool_t *pool, apr_bucket_alloc_t *list) {
    return apr_bucket_pool_make(novo_bucket(list), buf, length, pool);
}

/* ================================================================ MMAP */
static apr_status_t mmap_limpa(void *data) {
    ((apr_bucket_mmap *)data)->mmap = NULL;
    return APR_SUCCESS;
}
static apr_status_t mmap_le(apr_bucket *b, const char **str, apr_size_t *len, apr_read_type_e block) {
    (void)block;
    apr_bucket_mmap *m = b->data;
    void *end;
    if (!m->mmap) return APR_EINVAL;        /* o apr_mmap_t já foi limpo junto com o pool dele */
    apr_status_t st = apr_mmap_offset(&end, m->mmap, b->start);
    if (st != APR_SUCCESS) return st;
    *str = end;
    *len = b->length;
    return APR_SUCCESS;
}
static void mmap_destroi(void *data) {
    apr_bucket_mmap *m = data;
    if (apr_bucket_shared_destroy(m)) {
        if (m->mmap) {
            apr_pool_cleanup_kill(m->mmap->cntxt, m, mmap_limpa);
            apr_mmap_delete(m->mmap);
        }
        apr_bucket_free(m);
    }
}
static apr_status_t mmap_guarda(apr_bucket *b, apr_pool_t *p) {
    apr_bucket_mmap *m = b->data;
    apr_mmap_t *mm = m->mmap, *novo;
    if (!mm) return APR_EINVAL;
    if (apr_pool_is_ancestor(mm->cntxt, p)) return APR_SUCCESS;
    apr_status_t st = apr_mmap_dup(&novo, mm, p);
    if (st != APR_SUCCESS) return st;
    mmap_destroi(m);
    apr_bucket_mmap_make(b, novo, b->start, b->length);
    return APR_SUCCESS;
}
const apr_bucket_type_t apr_bucket_type_mmap = {"MMAP", 5, APR_BUCKET_DATA, mmap_destroi, mmap_le, mmap_guarda,
                                                apr_bucket_shared_split, apr_bucket_shared_copy};
apr_bucket *apr_bucket_mmap_make(apr_bucket *b, apr_mmap_t *mm, apr_off_t start, apr_size_t length) {
    apr_bucket_mmap *m = apr_bucket_alloc(sizeof *m, b->list);
    m->mmap = mm;
    apr_pool_cleanup_register(mm->cntxt, m, mmap_limpa, apr_pool_cleanup_null);
    b = apr_bucket_shared_make(b, m, start, length);
    b->type = &apr_bucket_type_mmap;
    return b;
}
apr_bucket *apr_bucket_mmap_create(apr_mmap_t *mm, apr_off_t start, apr_size_t length, apr_bucket_alloc_t *list) {
    return apr_bucket_mmap_make(novo_bucket(list), mm, start, length);
}

/* ================================================================ FILE */
static void file_destroi(void *data) {
    apr_bucket_file *f = data;
    if (apr_bucket_shared_destroy(f)) apr_bucket_free(f);   /* o arquivo fecha com o pool dele */
}
static int file_mapeia(apr_bucket *e, apr_size_t tam, apr_off_t ofs, apr_pool_t *p) {
    apr_bucket_file *a = e->data;
    apr_mmap_t *mm;
    if (!a->can_mmap) return 0;
    if (tam > APR_MMAP_LIMIT) {
        if (apr_mmap_create(&mm, a->fd, ofs, APR_MMAP_LIMIT, APR_MMAP_READ, p) != APR_SUCCESS) return 0;
        apr_bucket_split(e, APR_MMAP_LIMIT);
        tam = APR_MMAP_LIMIT;
    } else if (tam < APR_MMAP_THRESHOLD || apr_mmap_create(&mm, a->fd, ofs, tam, APR_MMAP_READ, p) != APR_SUCCESS) {
        return 0;
    }
    apr_bucket_mmap_make(e, mm, 0, tam);
    file_destroi(a);
    return 1;
}
static apr_status_t file_le(apr_bucket *e, const char **str, apr_size_t *len, apr_read_type_e block) {
    apr_bucket_file *a = e->data;
    apr_file_t *f = a->fd;
    apr_size_t resta = e->length;
    apr_off_t ofs = e->start;
    if (file_mapeia(e, resta, ofs, a->readpool)) return apr_bucket_read(e, str, len, block);
    apr_int32_t fl = apr_file_flags_get(f);
    if (fl & APR_FOPEN_XTHREAD) {
        /* descritor dividido entre threads: reabre no readpool, como o APR faz */
        const char *nome;
        apr_file_name_get(&nome, f);
        apr_status_t st = apr_file_open(&f, nome, fl & ~APR_FOPEN_XTHREAD, 0, a->readpool);
        if (st != APR_SUCCESS) return st;
        a->fd = f;
    }
    *str = NULL;
    *len = 0;
    apr_status_t st = apr_file_seek(f, APR_SET, &ofs);
    if (st != APR_SUCCESS) return st;
    apr_size_t n = resta > a->read_size ? a->read_size : resta;
    char *buf = apr_bucket_alloc(n, e->list);
    *len = n;
    st = apr_file_read(f, buf, len);
    if (st != APR_SUCCESS && st != APR_EOF) {
        apr_bucket_free(buf);
        return st;
    }
    resta -= *len;
    apr_bucket_heap_make(e, buf, *len, apr_bucket_free);
    if (resta > 0 && st != APR_EOF) {
        apr_bucket *b = apr_bucket_alloc(sizeof *b, e->list);
        b->start = ofs + (apr_off_t)*len;
        b->length = resta;
        b->data = a;
        b->type = &apr_bucket_type_file;
        b->free = apr_bucket_free;
        b->list = e->list;
        APR_BUCKET_INSERT_AFTER(e, b);
    } else {
        file_destroi(a);
    }
    *str = buf;
    return st;
}
static apr_status_t file_guarda(apr_bucket *b, apr_pool_t *req) {
    apr_bucket_file *a = b->data;
    apr_file_t *novo = NULL, *f = a->fd;
    if (apr_pool_is_ancestor(apr_file_pool_get(f), req)) return APR_SUCCESS;
    if (!apr_pool_is_ancestor(a->readpool, req)) a->readpool = req;
    apr_file_setaside(&novo, f, req);
    a->fd = novo;
    return APR_SUCCESS;
}
const apr_bucket_type_t apr_bucket_type_file = {"FILE", 5, APR_BUCKET_DATA, file_destroi, file_le, file_guarda,
                                                apr_bucket_shared_split, apr_bucket_shared_copy};
apr_bucket *apr_bucket_file_make(apr_bucket *b, apr_file_t *fd, apr_off_t offset, apr_size_t len, apr_pool_t *p) {
    apr_bucket_file *f = apr_bucket_alloc(sizeof *f, b->list);
    f->fd = fd;
    f->readpool = p;
    f->can_mmap = 1;
    f->read_size = APR_BUCKET_BUFF_SIZE;
    b = apr_bucket_shared_make(b, f, offset, len);
    b->type = &apr_bucket_type_file;
    return b;
}
apr_bucket *apr_bucket_file_create(apr_file_t *fd, apr_off_t offset, apr_size_t len, apr_pool_t *p, apr_bucket_alloc_t *list) {
    return apr_bucket_file_make(novo_bucket(list), fd, offset, len, p);
}
apr_status_t apr_bucket_file_enable_mmap(apr_bucket *e, int enabled) {
    ((apr_bucket_file *)e->data)->can_mmap = enabled;
    return APR_SUCCESS;
}
apr_status_t apr_bucket_file_set_buf_size(apr_bucket *e, apr_size_t size) {
    apr_bucket_file *a = e->data;
    if (size <= APR_BUCKET_BUFF_SIZE) a->read_size = APR_BUCKET_BUFF_SIZE;
    else {
        apr_size_t chao = apr_bucket_alloc_aligned_floor(e->list, size);
        a->read_size = size < chao ? size : chao;
    }
    return APR_SUCCESS;
}

/* ================================================================ PIPE e SOCKET: tamanho desconhecido (-1); cada
 * leitura vira um bucket HEAP com o que chegou e deixa outro PIPE/SOCKET depois dele */
static apr_status_t pipe_le(apr_bucket *a, const char **str, apr_size_t *len, apr_read_type_e block) {
    apr_file_t *p = a->data;
    apr_interval_time_t t = 0;
    if (block == APR_NONBLOCK_READ) {
        apr_file_pipe_timeout_get(p, &t);
        apr_file_pipe_timeout_set(p, 0);
    }
    *str = NULL;
    *len = APR_BUCKET_BUFF_SIZE;
    char *buf = apr_bucket_alloc(*len, a->list);
    apr_status_t st = apr_file_read(p, buf, len);
    if (block == APR_NONBLOCK_READ) apr_file_pipe_timeout_set(p, t);
    if (st != APR_SUCCESS && st != APR_EOF) {
        apr_bucket_free(buf);
        return st;
    }
    if (*len > 0) {
        a = apr_bucket_heap_make(a, buf, *len, apr_bucket_free);
        ((apr_bucket_heap *)a->data)->alloc_len = APR_BUCKET_BUFF_SIZE;
        *str = buf;
        APR_BUCKET_INSERT_AFTER(a, apr_bucket_pipe_create(p, a->list));
    } else {
        apr_bucket_free(buf);
        a = apr_bucket_immortal_make(a, "", 0);
        *str = a->data;
        if (st == APR_EOF) apr_file_close(p);
    }
    return APR_SUCCESS;
}
const apr_bucket_type_t apr_bucket_type_pipe = {"PIPE", 5, APR_BUCKET_DATA, apr_bucket_destroy_noop, pipe_le,
                                                apr_bucket_setaside_notimpl, apr_bucket_split_notimpl, apr_bucket_copy_notimpl};
apr_bucket *apr_bucket_pipe_make(apr_bucket *b, apr_file_t *p) {
    b->type = &apr_bucket_type_pipe;
    b->length = (apr_size_t)-1;
    b->start = -1;
    b->data = p;
    return b;
}
apr_bucket *apr_bucket_pipe_create(apr_file_t *p, apr_bucket_alloc_t *list) { return apr_bucket_pipe_make(novo_bucket(list), p); }

static apr_status_t socket_le(apr_bucket *a, const char **str, apr_size_t *len, apr_read_type_e block) {
    apr_socket_t *p = a->data;
    apr_interval_time_t t = 0;
    if (block == APR_NONBLOCK_READ) {
        apr_socket_timeout_get(p, &t);
        apr_socket_timeout_set(p, 0);
    }
    *str = NULL;
    *len = APR_BUCKET_BUFF_SIZE;
    char *buf = apr_bucket_alloc(*len, a->list);
    apr_status_t st = apr_socket_recv(p, buf, len);
    if (block == APR_NONBLOCK_READ) apr_socket_timeout_set(p, t);
    if (st != APR_SUCCESS && st != APR_EOF) {
        apr_bucket_free(buf);
        return st;
    }
    if (*len > 0) {
        a = apr_bucket_heap_make(a, buf, *len, apr_bucket_free);
        ((apr_bucket_heap *)a->data)->alloc_len = APR_BUCKET_BUFF_SIZE;
        *str = buf;
        APR_BUCKET_INSERT_AFTER(a, apr_bucket_socket_create(p, a->list));
    } else {
        apr_bucket_free(buf);
        a = apr_bucket_immortal_make(a, "", 0);
        *str = a->data;
    }
    return APR_SUCCESS;
}
const apr_bucket_type_t apr_bucket_type_socket = {"SOCKET", 5, APR_BUCKET_DATA, apr_bucket_destroy_noop, socket_le,
                                                  apr_bucket_setaside_notimpl, apr_bucket_split_notimpl, apr_bucket_copy_notimpl};
apr_bucket *apr_bucket_socket_make(apr_bucket *b, apr_socket_t *p) {
    b->type = &apr_bucket_type_socket;
    b->length = (apr_size_t)-1;
    b->start = -1;
    b->data = p;
    return b;
}
apr_bucket *apr_bucket_socket_create(apr_socket_t *p, apr_bucket_alloc_t *list) { return apr_bucket_socket_make(novo_bucket(list), p); }

/* ================================================================ brigadas */
static apr_status_t brigada_limpa(void *data) { return apr_brigade_cleanup(data); }
apr_status_t apr_brigade_cleanup(void *data) {
    apr_bucket_brigade *b = data;
    while (!APR_BRIGADE_EMPTY(b)) {
        apr_bucket *e = APR_BRIGADE_FIRST(b);
        apr_bucket_delete(e);
    }
    return APR_SUCCESS;
}
apr_status_t apr_brigade_destroy(apr_bucket_brigade *b) {
    apr_pool_cleanup_kill(b->p, b, brigada_limpa);
    return apr_brigade_cleanup(b);
}
apr_bucket_brigade *apr_brigade_create(apr_pool_t *p, apr_bucket_alloc_t *list) {
    apr_bucket_brigade *b = apr_palloc(p, sizeof *b);
    b->p = p;
    b->bucket_alloc = list;
    APR_RING_INIT(&b->list, apr_bucket, link);
    apr_pool_cleanup_register(b->p, b, brigada_limpa, apr_pool_cleanup_null);
    return b;
}
apr_bucket_brigade *apr_brigade_split_ex(apr_bucket_brigade *b, apr_bucket *e, apr_bucket_brigade *a) {
    if (!a) a = apr_brigade_create(b->p, b->bucket_alloc);
    else if (!APR_BRIGADE_EMPTY(a)) apr_brigade_cleanup(a);
    if (e != APR_BRIGADE_SENTINEL(b)) {
        apr_bucket *f = APR_RING_LAST(&b->list);
        APR_RING_UNSPLICE(e, f, link);
        APR_RING_SPLICE_HEAD(&a->list, e, f, apr_bucket, link);
    }
    return a;
}
apr_bucket_brigade *apr_brigade_split(apr_bucket_brigade *b, apr_bucket *e) { return apr_brigade_split_ex(b, e, NULL); }

apr_status_t apr_brigade_partition(apr_bucket_brigade *b, apr_off_t point, apr_bucket **after_point) {
    const char *s;
    apr_size_t len;
    apr_status_t st;
    if (!after_point) return APR_EINVAL;
    if (point < 0) {
        *after_point = NULL;
        return APR_EINVAL;
    }
    apr_uint64_t pt = (apr_uint64_t)point;
    for (apr_bucket *e = APR_BRIGADE_FIRST(b); e != APR_BRIGADE_SENTINEL(b); e = APR_BUCKET_NEXT(e)) {
        if (e->length == (apr_size_t)-1 && pt > (apr_uint64_t)APR_SIZE_MAX) {
            /* longe demais para dividir este: lê para fixar o tamanho e segue */
            st = apr_bucket_read(e, &s, &len, APR_BLOCK_READ);
            if (st != APR_SUCCESS) { *after_point = e; return st; }
        } else if (pt < (apr_uint64_t)e->length || e->length == (apr_size_t)-1) {
            st = apr_bucket_split(e, (apr_size_t)pt);
            if (st != APR_ENOTIMPL) { *after_point = APR_BUCKET_NEXT(e); return st; }
            /* o tipo não divide: lê (o bucket pode mudar de tipo) e tenta de novo */
            st = apr_bucket_read(e, &s, &len, APR_BLOCK_READ);
            if (st != APR_SUCCESS) { *after_point = e; return st; }
            if (pt < (apr_uint64_t)e->length) {
                st = apr_bucket_split(e, (apr_size_t)pt);
                *after_point = APR_BUCKET_NEXT(e);
                return st;
            }
        }
        if (pt == (apr_uint64_t)e->length) { *after_point = APR_BUCKET_NEXT(e); return APR_SUCCESS; }
        pt -= (apr_uint64_t)e->length;
    }
    *after_point = APR_BRIGADE_SENTINEL(b);
    return APR_INCOMPLETE;
}

apr_status_t apr_brigade_length(apr_bucket_brigade *bb, int read_all, apr_off_t *length) {
    apr_off_t total = 0;
    for (apr_bucket *b = APR_BRIGADE_FIRST(bb); b != APR_BRIGADE_SENTINEL(bb); b = APR_BUCKET_NEXT(b)) {
        if (b->length == (apr_size_t)-1) {
            const char *ign;
            apr_size_t n;
            if (!read_all) { *length = -1; return APR_SUCCESS; }
            apr_status_t st = apr_bucket_read(b, &ign, &n, APR_BLOCK_READ);
            if (st != APR_SUCCESS) return st;
        }
        total += (apr_off_t)b->length;
    }
    *length = total;
    return APR_SUCCESS;
}

apr_status_t apr_brigade_flatten(apr_bucket_brigade *bb, char *c, apr_size_t *len) {
    apr_size_t feito = 0;
    for (apr_bucket *b = APR_BRIGADE_FIRST(bb); b != APR_BRIGADE_SENTINEL(bb); b = APR_BUCKET_NEXT(b)) {
        const char *s;
        apr_size_t n;
        apr_status_t st = apr_bucket_read(b, &s, &n, APR_BLOCK_READ);
        if (st != APR_SUCCESS) return st;
        if (n + feito > *len) n = *len - feito;
        memcpy(c, s, n);
        c += n;
        feito += n;
        if (feito >= *len) break;
    }
    *len = feito;
    return APR_SUCCESS;
}
apr_status_t apr_brigade_pflatten(apr_bucket_brigade *bb, char **c, apr_size_t *len, apr_pool_t *pool) {
    apr_off_t tam;
    apr_status_t st = apr_brigade_length(bb, 1, &tam);
    if (st != APR_SUCCESS) return st;
    apr_size_t total = (apr_size_t)tam;
    *c = apr_palloc(pool, total);
    st = apr_brigade_flatten(bb, *c, &total);
    if (st != APR_SUCCESS) return st;
    *len = total;
    return APR_SUCCESS;
}

apr_status_t apr_brigade_split_line(apr_bucket_brigade *out, apr_bucket_brigade *in, apr_read_type_e block, apr_off_t maxbytes) {
    apr_off_t lidos = 0;
    while (!APR_BRIGADE_EMPTY(in)) {
        apr_bucket *e = APR_BRIGADE_FIRST(in);
        const char *s;
        apr_size_t n;
        apr_status_t st = apr_bucket_read(e, &s, &n, block);
        if (st != APR_SUCCESS) return st;
        const char *lf = n ? memchr(s, '\n', n) : NULL;
        if (lf) {
            apr_bucket_split(e, (apr_size_t)(lf - s) + 1);
            APR_BUCKET_REMOVE(e);
            APR_BRIGADE_INSERT_TAIL(out, e);
            return APR_SUCCESS;
        }
        APR_BUCKET_REMOVE(e);
        if (APR_BUCKET_IS_METADATA(e) || n > APR_BUCKET_BUFF_SIZE / 4) {
            APR_BRIGADE_INSERT_TAIL(out, e);
        } else {
            if (n > 0) {
                st = apr_brigade_write(out, NULL, NULL, s, n);
                if (st != APR_SUCCESS) return st;
            }
            apr_bucket_destroy(e);
        }
        lidos += (apr_off_t)n;
        if (lidos >= maxbytes) break;
    }
    return APR_SUCCESS;
}

apr_status_t apr_brigade_to_iovec(apr_bucket_brigade *b, struct iovec *vec, int *nvec) {
    int sobra = *nvec;
    struct iovec *orig = vec;
    for (apr_bucket *e = APR_BRIGADE_FIRST(b); e != APR_BRIGADE_SENTINEL(b); e = APR_BUCKET_NEXT(e)) {
        if (sobra-- == 0) break;
        const char *s;
        apr_size_t n;
        apr_status_t st = apr_bucket_read(e, &s, &n, APR_NONBLOCK_READ);
        if (st != APR_SUCCESS) return st;
        vec->iov_base = (void *)s;
        vec->iov_len = n;
        vec++;
    }
    *nvec = (int)(vec - orig);
    return APR_SUCCESS;
}

/* último bucket HEAP com o buffer só dele: dá para escrever no fim */
static apr_bucket *heap_gravavel(apr_bucket_brigade *b, char **buf, apr_size_t *sobra) {
    if (APR_BRIGADE_EMPTY(b)) return NULL;
    apr_bucket *e = APR_BRIGADE_LAST(b);
    if (!APR_BUCKET_IS_HEAP(e)) return NULL;
    apr_bucket_heap *h = e->data;
    if (h->refcount.refcount != 1) return NULL;
    *sobra = h->alloc_len - (e->length + (apr_size_t)e->start);
    *buf = h->base + e->start + e->length;
    return e;
}
apr_status_t apr_brigade_write(apr_bucket_brigade *b, apr_brigade_flush flush, void *ctx, const char *str, apr_size_t nbyte) {
    apr_size_t sobra = APR_BUCKET_BUFF_SIZE;
    char *buf = NULL;
    apr_bucket *e = heap_gravavel(b, &buf, &sobra);
    if (nbyte > sobra) {
        /* não cabe no buffer: com flush, manda como transient; sem, copia num HEAP do tamanho certo */
        if (flush) {
            e = apr_bucket_transient_create(str, nbyte, b->bucket_alloc);
            APR_BRIGADE_INSERT_TAIL(b, e);
            return flush(b, ctx);
        }
        e = apr_bucket_heap_create(str, nbyte, NULL, b->bucket_alloc);
        APR_BRIGADE_INSERT_TAIL(b, e);
        return APR_SUCCESS;
    }
    if (!buf) {
        buf = apr_bucket_alloc(APR_BUCKET_BUFF_SIZE, b->bucket_alloc);
        e = apr_bucket_heap_create(buf, APR_BUCKET_BUFF_SIZE, apr_bucket_free, b->bucket_alloc);
        APR_BRIGADE_INSERT_TAIL(b, e);
        e->length = 0;        /* o buffer é maior que o conteúdo: começa vazio */
    }
    memcpy(buf, str, nbyte);
    e->length += nbyte;
    return APR_SUCCESS;
}
apr_status_t apr_brigade_writev(apr_bucket_brigade *b, apr_brigade_flush flush, void *ctx, const struct iovec *vec, apr_size_t nvec) {
    apr_size_t total = 0, i = 0;
    for (apr_size_t k = 0; k < nvec; k++) total += vec[k].iov_len;
    if (total > APR_BUCKET_BUFF_SIZE) {
        for (apr_size_t k = 0; k < nvec; k++) {
            apr_bucket *e = flush ? apr_bucket_transient_create(vec[k].iov_base, vec[k].iov_len, b->bucket_alloc)
                                  : apr_bucket_heap_create(vec[k].iov_base, vec[k].iov_len, NULL, b->bucket_alloc);
            APR_BRIGADE_INSERT_TAIL(b, e);
        }
        return flush ? flush(b, ctx) : APR_SUCCESS;
    }
    char *buf;
    apr_size_t sobra;
    apr_bucket *e = heap_gravavel(b, &buf, &sobra);
    if (e) {
        if (sobra >= total) {
            for (; i < nvec; i++) {
                memcpy(buf, vec[i].iov_base, vec[i].iov_len);
                buf += vec[i].iov_len;
            }
            e->length += total;
            return APR_SUCCESS;
        }
        const char *ini = buf;
        for (; i < nvec; i++) {
            if (vec[i].iov_len > sobra) break;
            memcpy(buf, vec[i].iov_base, vec[i].iov_len);
            buf += vec[i].iov_len;
            sobra -= vec[i].iov_len;
        }
        e->length += (apr_size_t)(buf - ini);
        total -= (apr_size_t)(buf - ini);
        if (flush) {
            apr_status_t st = flush(b, ctx);
            if (st != APR_SUCCESS) return st;
        }
    }
    buf = apr_bucket_alloc(APR_BUCKET_BUFF_SIZE, b->bucket_alloc);
    e = apr_bucket_heap_create(buf, APR_BUCKET_BUFF_SIZE, apr_bucket_free, b->bucket_alloc);
    for (; i < nvec; i++) {
        memcpy(buf, vec[i].iov_base, vec[i].iov_len);
        buf += vec[i].iov_len;
    }
    e->length = total;
    APR_BRIGADE_INSERT_TAIL(b, e);
    return APR_SUCCESS;
}
apr_status_t apr_brigade_puts(apr_bucket_brigade *bb, apr_brigade_flush flush, void *ctx, const char *str) {
    return apr_brigade_write(bb, flush, ctx, str, strlen(str));
}
apr_status_t apr_brigade_putc(apr_bucket_brigade *b, apr_brigade_flush flush, void *ctx, const char c) {
    return apr_brigade_write(b, flush, ctx, &c, 1);
}
apr_status_t apr_brigade_vputstrs(apr_bucket_brigade *b, apr_brigade_flush flush, void *ctx, va_list va) {
    for (;;) {
        const char *s = va_arg(va, const char *);
        if (!s) break;
        apr_status_t st = apr_brigade_write(b, flush, ctx, s, strlen(s));
        if (st != APR_SUCCESS) return st;
    }
    return APR_SUCCESS;
}
apr_status_t apr_brigade_putstrs(apr_bucket_brigade *b, apr_brigade_flush flush, void *ctx, ...) {
    va_list ap;
    va_start(ap, ctx);
    apr_status_t st = apr_brigade_vputstrs(b, flush, ctx, ap);
    va_end(ap);
    return st;
}
/* o vformatter escreve num buffer de pilha; cada vez que enche, o conteúdo vai para a brigada */
typedef struct {
    apr_vformatter_buff_t vbuff;
    char buf[APR_BUCKET_BUFF_SIZE];
    apr_bucket_brigade *b;
    apr_brigade_flush flusher;
    void *ctx;
    apr_status_t st;
} fmt_ctx;
static int fmt_descarrega(apr_vformatter_buff_t *vb) {
    fmt_ctx *c = (fmt_ctx *)vb;
    c->st = apr_brigade_write(c->b, c->flusher, c->ctx, c->buf, (apr_size_t)(vb->curpos - c->buf));
    if (c->st != APR_SUCCESS) return -1;
    vb->curpos = c->buf;
    return 0;
}
apr_status_t apr_brigade_vprintf(apr_bucket_brigade *b, apr_brigade_flush flush, void *ctx, const char *fmt, va_list va) {
    fmt_ctx *c = malloc(sizeof *c);
    if (!c) return APR_ENOMEM;
    c->vbuff.curpos = c->buf;
    c->vbuff.endpos = c->buf + APR_BUCKET_BUFF_SIZE;
    c->b = b;
    c->flusher = flush;
    c->ctx = ctx;
    c->st = APR_SUCCESS;
    apr_status_t st;
    if (apr_vformatter(fmt_descarrega, &c->vbuff, fmt, va) == -1) st = c->st ? c->st : APR_EGENERAL;
    else st = apr_brigade_write(b, flush, ctx, c->buf, (apr_size_t)(c->vbuff.curpos - c->buf));
    free(c);
    return st;
}
apr_status_t apr_brigade_printf(apr_bucket_brigade *b, apr_brigade_flush flush, void *ctx, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    apr_status_t st = apr_brigade_vprintf(b, flush, ctx, fmt, ap);
    va_end(ap);
    return st;
}
apr_bucket *apr_brigade_insert_file(apr_bucket_brigade *bb, apr_file_t *f, apr_off_t start, apr_off_t length, apr_pool_t *p) {
    /* apr_off_t e apr_size_t têm 64 bits: um bucket só cobre o arquivo inteiro */
    apr_bucket *e = apr_bucket_file_create(f, start, (apr_size_t)length, p, bb->bucket_alloc);
    APR_BRIGADE_INSERT_TAIL(bb, e);
    return e;
}
