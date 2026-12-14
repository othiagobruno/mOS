/*
 * mOS libSystem — APR-util: fila limitada entre threads (apr_queue.h), lista de recursos (apr_reslist.h), pool de
 * threads com prioridade e tarefas agendadas (apr_thread_pool.h), gerenciador de memória relocável (apr_rmm.h, os
 * blocos ficam no próprio buffer em deslocamentos, para servir de memória compartilhada) e os hooks (apr_hooks.h,
 * apr_optional_hooks.h, apr_optional.h): registro, ordenação topológica por predecessores e sucessores, hooks e
 * funções opcionais por nome. Código original do mOS escrito a partir dos headers públicos.
 */
#include "apu_onda13_int.h"

/* ================================================================ apr_queue */
struct apr_queue_t {
    void **data;
    unsigned int nelts, in, out, bounds;
    unsigned int full_waiters, empty_waiters;
    apr_thread_mutex_t *trava;
    apr_thread_cond_t *nao_vazia, *nao_cheia;
    int terminated;
};
static apr_status_t fila_limpa(void *d) {
    apr_queue_t *q = d;
    apr_thread_cond_destroy(q->nao_vazia);
    apr_thread_cond_destroy(q->nao_cheia);
    apr_thread_mutex_destroy(q->trava);
    return APR_SUCCESS;
}
apr_status_t apr_queue_create(apr_queue_t **queue, unsigned int queue_capacity, apr_pool_t *a) {
    apr_queue_t *q = apr_palloc(a, sizeof *q);
    *queue = q;
    apr_status_t st = apr_thread_mutex_create(&q->trava, APR_THREAD_MUTEX_UNNESTED, a);
    if (st != APR_SUCCESS) return st;
    if ((st = apr_thread_cond_create(&q->nao_vazia, a)) != APR_SUCCESS) return st;
    if ((st = apr_thread_cond_create(&q->nao_cheia, a)) != APR_SUCCESS) return st;
    q->data = apr_palloc(a, queue_capacity * sizeof(void *));
    q->bounds = queue_capacity;
    q->nelts = q->in = q->out = 0;
    q->terminated = 0;
    q->full_waiters = q->empty_waiters = 0;
    apr_pool_cleanup_register(a, q, fila_limpa, apr_pool_cleanup_null);
    return APR_SUCCESS;
}
static void fila_poe(apr_queue_t *q, void *data) {
    q->data[q->in] = data;
    if (++q->in >= q->bounds) q->in -= q->bounds;
    q->nelts++;
}
static void *fila_tira(apr_queue_t *q) {
    void *d = q->data[q->out];
    q->nelts--;
    if (++q->out >= q->bounds) q->out -= q->bounds;
    return d;
}
apr_status_t apr_queue_push(apr_queue_t *q, void *data) {
    if (q->terminated) return APR_EOF;
    apr_status_t st = apr_thread_mutex_lock(q->trava);
    if (st != APR_SUCCESS) return st;
    if (q->nelts == q->bounds) {
        if (!q->terminated) {
            q->full_waiters++;
            st = apr_thread_cond_wait(q->nao_cheia, q->trava);
            q->full_waiters--;
            if (st != APR_SUCCESS) {
                apr_thread_mutex_unlock(q->trava);
                return st;
            }
        }
        /* acordou e continua cheia: foi interrompida */
        if (q->nelts == q->bounds) {
            st = apr_thread_mutex_unlock(q->trava);
            if (st != APR_SUCCESS) return st;
            return q->terminated ? APR_EOF : APR_EINTR;
        }
    }
    fila_poe(q, data);
    if (q->empty_waiters) {
        st = apr_thread_cond_signal(q->nao_vazia);
        if (st != APR_SUCCESS) {
            apr_thread_mutex_unlock(q->trava);
            return st;
        }
    }
    return apr_thread_mutex_unlock(q->trava);
}
apr_status_t apr_queue_trypush(apr_queue_t *q, void *data) {
    if (q->terminated) return APR_EOF;
    apr_status_t st = apr_thread_mutex_lock(q->trava);
    if (st != APR_SUCCESS) return st;
    if (q->nelts == q->bounds) {
        st = apr_thread_mutex_unlock(q->trava);
        return st != APR_SUCCESS ? st : APR_EAGAIN;
    }
    fila_poe(q, data);
    if (q->empty_waiters) {
        st = apr_thread_cond_signal(q->nao_vazia);
        if (st != APR_SUCCESS) {
            apr_thread_mutex_unlock(q->trava);
            return st;
        }
    }
    return apr_thread_mutex_unlock(q->trava);
}
unsigned int apr_queue_size(apr_queue_t *q) { return q->nelts; }
apr_status_t apr_queue_pop(apr_queue_t *q, void **data) {
    if (q->terminated) return APR_EOF;
    apr_status_t st = apr_thread_mutex_lock(q->trava);
    if (st != APR_SUCCESS) return st;
    if (q->nelts == 0) {
        if (!q->terminated) {
            q->empty_waiters++;
            st = apr_thread_cond_wait(q->nao_vazia, q->trava);
            q->empty_waiters--;
            if (st != APR_SUCCESS) {
                apr_thread_mutex_unlock(q->trava);
                return st;
            }
        }
        if (q->nelts == 0) {
            st = apr_thread_mutex_unlock(q->trava);
            if (st != APR_SUCCESS) return st;
            return q->terminated ? APR_EOF : APR_EINTR;
        }
    }
    *data = fila_tira(q);
    if (q->full_waiters) {
        st = apr_thread_cond_signal(q->nao_cheia);
        if (st != APR_SUCCESS) {
            apr_thread_mutex_unlock(q->trava);
            return st;
        }
    }
    return apr_thread_mutex_unlock(q->trava);
}
apr_status_t apr_queue_trypop(apr_queue_t *q, void **data) {
    if (q->terminated) return APR_EOF;
    apr_status_t st = apr_thread_mutex_lock(q->trava);
    if (st != APR_SUCCESS) return st;
    if (q->nelts == 0) {
        st = apr_thread_mutex_unlock(q->trava);
        return st != APR_SUCCESS ? st : APR_EAGAIN;
    }
    *data = fila_tira(q);
    if (q->full_waiters) {
        st = apr_thread_cond_signal(q->nao_cheia);
        if (st != APR_SUCCESS) {
            apr_thread_mutex_unlock(q->trava);
            return st;
        }
    }
    return apr_thread_mutex_unlock(q->trava);
}
apr_status_t apr_queue_interrupt_all(apr_queue_t *q) {
    apr_status_t st = apr_thread_mutex_lock(q->trava);
    if (st != APR_SUCCESS) return st;
    apr_thread_cond_broadcast(q->nao_vazia);
    apr_thread_cond_broadcast(q->nao_cheia);
    return apr_thread_mutex_unlock(q->trava);
}
apr_status_t apr_queue_term(apr_queue_t *q) {
    apr_status_t st = apr_thread_mutex_lock(q->trava);
    if (st != APR_SUCCESS) return st;
    q->terminated = 1;
    st = apr_thread_mutex_unlock(q->trava);
    if (st != APR_SUCCESS) return st;
    return apr_queue_interrupt_all(q);
}

/* ================================================================ apr_reslist: os livres numa pilha (o último
 * devolvido é o primeiro a sair), com a hora da devolução para o ttl; os contêineres são reaproveitados */
typedef struct recurso {
    apr_time_t freed;
    void *opaque;
    struct recurso *prox, *ant;
} recurso;
struct apr_reslist_t {
    apr_pool_t *pool;
    int ntotal, nidle, min, smax, hmax;
    apr_interval_time_t ttl, timeout;
    apr_reslist_constructor constructor;
    apr_reslist_destructor destructor;
    void *params;
    recurso *livres_ini, *livres_fim;    /* disponíveis: o início é o mais novo */
    recurso *conteineres;                /* contêineres vazios para reuso */
    apr_thread_mutex_t *listlock;
    apr_thread_cond_t *avail;
};
static recurso *rl_tira_ini(apr_reslist_t *rl) {
    recurso *r = rl->livres_ini;
    rl->livres_ini = r->prox;
    if (rl->livres_ini) rl->livres_ini->ant = NULL;
    else rl->livres_fim = NULL;
    rl->nidle--;
    return r;
}
static void rl_tira_fim(apr_reslist_t *rl) {
    recurso *r = rl->livres_fim;
    rl->livres_fim = r->ant;
    if (rl->livres_fim) rl->livres_fim->prox = NULL;
    else rl->livres_ini = NULL;
    rl->nidle--;
}
static void rl_poe(apr_reslist_t *rl, recurso *r) {
    r->ant = NULL;
    r->prox = rl->livres_ini;
    if (rl->livres_ini) rl->livres_ini->ant = r;
    else rl->livres_fim = r;
    rl->livres_ini = r;
    if (rl->ttl) r->freed = apr_time_now();
    rl->nidle++;
}
static recurso *rl_conteiner(apr_reslist_t *rl) {
    recurso *r = rl->conteineres;
    if (r) rl->conteineres = r->prox;
    else r = apr_palloc(rl->pool, sizeof *r);
    r->prox = r->ant = NULL;
    r->freed = 0;
    r->opaque = NULL;
    return r;
}
static void rl_solta(apr_reslist_t *rl, recurso *r) {
    r->prox = rl->conteineres;
    rl->conteineres = r;
}
static apr_status_t rl_cria(apr_reslist_t *rl, recurso **out) {
    recurso *r = rl_conteiner(rl);
    *out = r;
    return rl->constructor(&r->opaque, rl->params, rl->pool);
}
static apr_status_t rl_destroi(apr_reslist_t *rl, recurso *r) { return rl->destructor(r->opaque, rl->params, rl->pool); }
static apr_status_t rl_limpa(void *d) {
    apr_reslist_t *rl = d;
    apr_status_t st = APR_SUCCESS;
    apr_thread_mutex_lock(rl->listlock);
    while (rl->nidle > 0) {
        recurso *r = rl_tira_ini(rl);
        rl->ntotal--;
        apr_status_t s1 = rl_destroi(rl, r);
        if (s1 != APR_SUCCESS) st = s1;
        rl_solta(rl, r);
    }
    apr_thread_mutex_unlock(rl->listlock);
    apr_thread_mutex_destroy(rl->listlock);
    apr_thread_cond_destroy(rl->avail);
    return st;
}
apr_status_t apr_reslist_maintain(apr_reslist_t *rl) {
    int criou = 0;
    apr_status_t st;
    apr_thread_mutex_lock(rl->listlock);
    while (rl->nidle < rl->min && rl->ntotal < rl->hmax) {
        recurso *r;
        st = rl_cria(rl, &r);
        if (st != APR_SUCCESS) {
            rl_solta(rl, r);
            apr_thread_mutex_unlock(rl->listlock);
            return st;
        }
        rl_poe(rl, r);
        rl->ntotal++;
        st = apr_thread_cond_signal(rl->avail);
        if (st != APR_SUCCESS) {
            apr_thread_mutex_unlock(rl->listlock);
            return st;
        }
        criou++;
    }
    if (criou || !rl->ttl) {
        apr_thread_mutex_unlock(rl->listlock);
        return APR_SUCCESS;
    }
    /* expira os mais velhos (no fim da pilha) acima de smax */
    apr_time_t agora = apr_time_now();
    while (rl->nidle > rl->smax && rl->nidle > 0) {
        recurso *r = rl->livres_fim;
        if (agora - r->freed < rl->ttl) break;
        rl_tira_fim(rl);
        rl->ntotal--;
        st = rl_destroi(rl, r);
        rl_solta(rl, r);
        if (st != APR_SUCCESS) {
            apr_thread_mutex_unlock(rl->listlock);
            return st;
        }
    }
    apr_thread_mutex_unlock(rl->listlock);
    return APR_SUCCESS;
}
apr_status_t apr_reslist_create(apr_reslist_t **reslist, int min, int smax, int hmax, apr_interval_time_t ttl,
                                apr_reslist_constructor con, apr_reslist_destructor de, void *params, apr_pool_t *pool) {
    if (min < 0 || min > smax || min > hmax || smax > hmax || hmax == 0 || ttl < 0) return APR_EINVAL;
    apr_pool_t *sub;
    apr_status_t st = apr_pool_create_ex(&sub, pool, NULL, NULL);
    if (st != APR_SUCCESS) return st;
    apr_reslist_t *rl = apr_pcalloc(sub, sizeof *rl);
    rl->pool = sub;
    rl->min = min;
    rl->smax = smax;
    rl->hmax = hmax;
    rl->ttl = ttl;
    rl->constructor = con;
    rl->destructor = de;
    rl->params = params;
    if ((st = apr_thread_mutex_create(&rl->listlock, APR_THREAD_MUTEX_DEFAULT, sub)) != APR_SUCCESS) return st;
    if ((st = apr_thread_cond_create(&rl->avail, sub)) != APR_SUCCESS) return st;
    st = apr_reslist_maintain(rl);
    if (st != APR_SUCCESS) {
        rl_limpa(rl);
        apr_pool_destroy(sub);
        return st;
    }
    apr_pool_cleanup_register(sub, rl, rl_limpa, apr_pool_cleanup_null);
    *reslist = rl;
    return APR_SUCCESS;
}
apr_status_t apr_reslist_destroy(apr_reslist_t *rl) { return apr_pool_cleanup_run(rl->pool, rl, rl_limpa); }
apr_status_t apr_reslist_acquire(apr_reslist_t *rl, void **resource) {
    apr_status_t st;
    apr_time_t agora = 0;
    apr_thread_mutex_lock(rl->listlock);
    if (rl->ttl) agora = apr_time_now();
    while (rl->nidle > 0) {
        recurso *r = rl_tira_ini(rl);
        if (rl->ttl && agora - r->freed >= rl->ttl) {
            rl->ntotal--;
            st = rl_destroi(rl, r);
            rl_solta(rl, r);
            if (st != APR_SUCCESS) {
                apr_thread_mutex_unlock(rl->listlock);
                return st;
            }
            continue;
        }
        *resource = r->opaque;
        rl_solta(rl, r);
        apr_thread_mutex_unlock(rl->listlock);
        return APR_SUCCESS;
    }
    while (rl->ntotal >= rl->hmax && rl->nidle <= 0) {
        if (rl->timeout) {
            st = apr_thread_cond_timedwait(rl->avail, rl->listlock, rl->timeout);
            if (st != APR_SUCCESS) {
                apr_thread_mutex_unlock(rl->listlock);
                return st;
            }
        } else {
            apr_thread_cond_wait(rl->avail, rl->listlock);
        }
    }
    if (rl->nidle > 0) {
        recurso *r = rl_tira_ini(rl);
        *resource = r->opaque;
        rl_solta(rl, r);
        apr_thread_mutex_unlock(rl->listlock);
        return APR_SUCCESS;
    }
    recurso *r;
    st = rl_cria(rl, &r);
    if (st == APR_SUCCESS) {
        rl->ntotal++;
        *resource = r->opaque;
    }
    rl_solta(rl, r);
    apr_thread_mutex_unlock(rl->listlock);
    return st;
}
apr_status_t apr_reslist_release(apr_reslist_t *rl, void *resource) {
    apr_thread_mutex_lock(rl->listlock);
    recurso *r = rl_conteiner(rl);
    r->opaque = resource;
    rl_poe(rl, r);
    apr_thread_cond_signal(rl->avail);
    apr_thread_mutex_unlock(rl->listlock);
    return apr_reslist_maintain(rl);
}
void apr_reslist_timeout_set(apr_reslist_t *rl, apr_interval_time_t timeout) { rl->timeout = timeout; }
apr_uint32_t apr_reslist_acquired_count(apr_reslist_t *rl) {
    apr_thread_mutex_lock(rl->listlock);
    apr_uint32_t n = (apr_uint32_t)(rl->ntotal - rl->nidle);
    apr_thread_mutex_unlock(rl->listlock);
    return n;
}
apr_status_t apr_reslist_invalidate(apr_reslist_t *rl, void *resource) {
    apr_thread_mutex_lock(rl->listlock);
    apr_status_t st = rl->destructor(resource, rl->params, rl->pool);
    rl->ntotal--;
    apr_thread_cond_signal(rl->avail);
    apr_thread_mutex_unlock(rl->listlock);
    return st;
}
void apr_reslist_cleanup_order_set(apr_reslist_t *rl, apr_uint32_t mode) {
    apr_pool_cleanup_kill(rl->pool, rl, rl_limpa);
    if (mode == APR_RESLIST_CLEANUP_FIRST) apr_pool_pre_cleanup_register(rl->pool, rl, rl_limpa);
    else apr_pool_cleanup_register(rl->pool, rl, rl_limpa, apr_pool_cleanup_null);
}

/* ================================================================ apr_thread_pool */
#define TP_RODA 0
#define TP_PARA 1
#define TP_PROVA 2      /* ociosa além de idle_max: sai se o idle_wait passar sem tarefa */
typedef struct tp_tarefa {
    struct tp_tarefa *prox;
    apr_thread_start_t func;
    void *param;
    void *owner;
    int prio;
    apr_time_t quando;
} tp_tarefa;
typedef struct tp_fio {
    struct tp_fio *prox, *ant;
    apr_thread_t *thd;
    void *volatile dono;
    volatile int estado;
    int lista;           /* 0 nenhuma, 1 ocupadas, 2 ociosas */
} tp_fio;
typedef struct { tp_fio *ini, *fim; } tp_lista;
struct apr_thread_pool {
    apr_pool_t *pool;
    volatile apr_size_t thd_max, idle_max;
    volatile apr_interval_time_t idle_wait;
    volatile apr_size_t thd_cnt, idle_cnt, task_cnt, scheduled_task_cnt, threshold;
    volatile apr_size_t tasks_run, tasks_high, thd_high, thd_timed_out;
    tp_tarefa *tarefas;          /* por prioridade decrescente; FIFO na mesma prioridade */
    tp_tarefa *agendadas;        /* por hora */
    tp_tarefa *recicladas;
    tp_lista ocupadas, ociosas;
    tp_fio *fios_reciclados;
    apr_thread_mutex_t *lock;
    apr_thread_cond_t *cond;
    volatile int terminated;
};
static void tl_poe(tp_lista *l, tp_fio *f, int qual) {
    f->prox = NULL;
    f->ant = l->fim;
    if (l->fim) l->fim->prox = f;
    else l->ini = f;
    l->fim = f;
    f->lista = qual;
}
static void tl_tira(tp_lista *l, tp_fio *f) {
    if (f->ant) f->ant->prox = f->prox;
    else l->ini = f->prox;
    if (f->prox) f->prox->ant = f->ant;
    else l->fim = f->ant;
    f->prox = f->ant = NULL;
    f->lista = 0;
}
static tp_tarefa *tp_nova(apr_thread_pool_t *me, apr_thread_start_t func, void *param, int prio, void *owner, apr_interval_time_t t) {
    tp_tarefa *k = me->recicladas;
    if (k) me->recicladas = k->prox;
    else k = apr_pcalloc(me->pool, sizeof *k);
    k->prox = NULL;
    k->func = func;
    k->param = param;
    k->owner = owner;
    k->prio = prio;
    k->quando = t > 0 ? apr_time_now() + t : 0;
    return k;
}
static void tp_recicla(apr_thread_pool_t *me, tp_tarefa *k) {
    k->prox = me->recicladas;
    me->recicladas = k;
}
static tp_tarefa *tp_proxima(apr_thread_pool_t *me) {
    if (me->scheduled_task_cnt > 0) {
        tp_tarefa *k = me->agendadas;
        if (k->quando <= apr_time_now()) {
            me->scheduled_task_cnt--;
            me->agendadas = k->prox;
            return k;
        }
    }
    if (!me->task_cnt) return NULL;
    tp_tarefa *k = me->tarefas;
    me->tarefas = k->prox;
    me->task_cnt--;
    return k;
}
static void *APR_THREAD_FUNC tp_trabalho(apr_thread_t *t, void *param) {
    apr_thread_pool_t *me = param;
    apr_thread_mutex_lock(me->lock);
    tp_fio *f = me->fios_reciclados;
    if (f) me->fios_reciclados = f->prox;
    else f = apr_pcalloc(me->pool, sizeof *f);
    f->prox = f->ant = NULL;
    f->thd = t;
    f->dono = NULL;
    f->estado = TP_RODA;
    f->lista = 0;
    while (!me->terminated && f->estado != TP_PARA) {
        if (f->lista == 2) {
            me->idle_cnt--;
            tl_tira(&me->ociosas, f);
        }
        tl_poe(&me->ocupadas, f, 1);
        tp_tarefa *k = tp_proxima(me);
        while (k && !me->terminated) {
            me->tasks_run++;
            f->dono = k->owner;
            apr_thread_mutex_unlock(me->lock);
            apr_thread_data_set(k, "apr_thread_pool_task", NULL, t);
            k->func(t, k->param);
            apr_thread_mutex_lock(me->lock);
            tp_recicla(me, k);
            f->dono = NULL;
            if (f->estado == TP_PARA) break;
            k = tp_proxima(me);
        }
        if (f->lista == 1) tl_tira(&me->ocupadas, f);
        if ((me->idle_cnt >= me->idle_max && !(me->scheduled_task_cnt && me->idle_max == 0) && !me->idle_wait) ||
            me->terminated || f->estado != TP_RODA) {
            /* encerra sem join */
            me->thd_cnt--;
            if (f->estado == TP_PROVA && me->idle_wait) me->thd_timed_out++;
            f->prox = me->fios_reciclados;
            me->fios_reciclados = f;
            apr_thread_mutex_unlock(me->lock);
            apr_thread_detach(t);
            apr_thread_exit(t, APR_SUCCESS);
            return NULL;
        }
        me->idle_cnt++;
        tl_poe(&me->ociosas, f, 2);
        apr_interval_time_t espera;
        if (me->scheduled_task_cnt) {
            espera = me->agendadas->quando - apr_time_now();
            if (espera < 0) espera = 0;
        } else if (me->idle_cnt > me->idle_max) {
            espera = me->idle_wait;
            f->estado = TP_PROVA;
        } else {
            espera = -1;
        }
        if (espera >= 0) apr_thread_cond_timedwait(me->cond, me->lock, espera);
        else apr_thread_cond_wait(me->cond, me->lock);
    }
    /* ociosa mandada parar: quem pediu faz o join */
    me->thd_cnt--;
    apr_thread_mutex_unlock(me->lock);
    apr_thread_exit(t, APR_SUCCESS);
    return NULL;
}
/* marca n fios para parar, deixando os primeiros 'fica'; ociosos saem da lista e voltam para o join */
static tp_fio *tp_apara(apr_thread_pool_t *me, apr_size_t *fica, int ociosos) {
    apr_thread_mutex_lock(me->lock);
    tp_lista *l = ociosos ? &me->ociosas : &me->ocupadas;
    apr_size_t n = ociosos ? me->idle_cnt : me->thd_cnt - me->idle_cnt;
    if (n <= *fica) {
        apr_thread_mutex_unlock(me->lock);
        *fica = 0;
        return NULL;
    }
    n -= *fica;
    tp_fio *ini = l->ini;
    for (apr_size_t i = 0; i < *fica; i++) ini = ini->prox;
    tp_fio *cabeca = NULL, *cauda = NULL;
    for (tp_fio *f = ini; f;) {
        tp_fio *seg = f->prox;
        f->estado = TP_PARA;
        if (ociosos) {
            tl_tira(l, f);
            if (cauda) cauda->prox = f;
            else cabeca = f;
            cauda = f;
            f->prox = NULL;
        }
        f = seg;
    }
    if (ociosos) me->idle_cnt = *fica;
    *fica = n;
    apr_thread_mutex_unlock(me->lock);
    return cabeca;
}
static apr_size_t tp_apara_ociosos(apr_thread_pool_t *me, apr_size_t fica) {
    tp_fio *f = tp_apara(me, &fica, 1);
    apr_thread_mutex_lock(me->lock);
    apr_thread_cond_broadcast(me->cond);
    apr_thread_mutex_unlock(me->lock);
    while (f) {
        tp_fio *seg = f->prox;
        apr_status_t rv;
        apr_thread_join(&rv, f->thd);
        apr_thread_mutex_lock(me->lock);
        f->prox = me->fios_reciclados;
        me->fios_reciclados = f;
        apr_thread_mutex_unlock(me->lock);
        f = seg;
    }
    return fica;
}
static apr_status_t tp_limpa(void *d) {
    apr_thread_pool_t *me = d;
    me->terminated = 1;
    apr_thread_pool_idle_max_set(me, 0);
    while (me->thd_cnt) apr_sleep(20 * 1000);
    apr_thread_mutex_destroy(me->lock);
    apr_thread_cond_destroy(me->cond);
    return APR_SUCCESS;
}
static apr_status_t tp_fio_novo(apr_thread_pool_t *me) {
    apr_thread_t *t;
    apr_status_t st = apr_thread_create(&t, NULL, tp_trabalho, me, me->pool);
    if (st == APR_SUCCESS) {
        me->thd_cnt++;
        if (me->thd_cnt > me->thd_high) me->thd_high = me->thd_cnt;
    }
    return st;
}
apr_status_t apr_thread_pool_create(apr_thread_pool_t **me, apr_size_t init_threads, apr_size_t max_threads, apr_pool_t *pool) {
    *me = NULL;
    apr_thread_pool_t *tp = apr_pcalloc(pool, sizeof *tp);
    /* subpool próprio: as threads alocam nele sob a trava */
    apr_status_t st = apr_pool_create_ex(&tp->pool, pool, NULL, NULL);
    if (st != APR_SUCCESS) return st;
    tp->thd_max = max_threads;
    tp->idle_max = init_threads;
    if ((st = apr_thread_mutex_create(&tp->lock, APR_THREAD_MUTEX_NESTED, tp->pool)) != APR_SUCCESS) return st;
    if ((st = apr_thread_cond_create(&tp->cond, tp->pool)) != APR_SUCCESS) {
        apr_thread_mutex_destroy(tp->lock);
        return st;
    }
    apr_pool_pre_cleanup_register(tp->pool, tp, tp_limpa);
    while (init_threads) {
        apr_thread_mutex_lock(tp->lock);
        st = tp_fio_novo(tp);
        apr_thread_mutex_unlock(tp->lock);
        if (st != APR_SUCCESS) break;
        init_threads--;
    }
    if (st == APR_SUCCESS) *me = tp;
    return st;
}
apr_status_t apr_thread_pool_destroy(apr_thread_pool_t *me) { return apr_pool_cleanup_run(me->pool, me, tp_limpa); }
static apr_status_t tp_adiciona(apr_thread_pool_t *me, apr_thread_start_t func, void *param, apr_byte_t prio, int no_fim, void *owner) {
    apr_status_t st = APR_SUCCESS;
    apr_thread_mutex_lock(me->lock);
    tp_tarefa *k = tp_nova(me, func, param, prio, owner, 0);
    tp_tarefa **pp = &me->tarefas;
    if (no_fim) while (*pp && (*pp)->prio >= prio) pp = &(*pp)->prox;     /* depois dos de mesma prioridade */
    else while (*pp && (*pp)->prio > prio) pp = &(*pp)->prox;             /* antes deles */
    k->prox = *pp;
    *pp = k;
    me->task_cnt++;
    if (me->task_cnt > me->tasks_high) me->tasks_high = me->task_cnt;
    if (me->thd_cnt == 0 || (me->idle_cnt == 0 && me->thd_cnt < me->thd_max && me->task_cnt > me->threshold))
        st = tp_fio_novo(me);
    apr_thread_cond_signal(me->cond);
    apr_thread_mutex_unlock(me->lock);
    return st;
}
apr_status_t apr_thread_pool_push(apr_thread_pool_t *me, apr_thread_start_t func, void *param, apr_byte_t priority, void *owner) {
    return tp_adiciona(me, func, param, priority, 1, owner);
}
apr_status_t apr_thread_pool_top(apr_thread_pool_t *me, apr_thread_start_t func, void *param, apr_byte_t priority, void *owner) {
    return tp_adiciona(me, func, param, priority, 0, owner);
}
apr_status_t apr_thread_pool_schedule(apr_thread_pool_t *me, apr_thread_start_t func, void *param, apr_interval_time_t time, void *owner) {
    apr_status_t st = APR_SUCCESS;
    apr_thread_mutex_lock(me->lock);
    tp_tarefa *k = tp_nova(me, func, param, 0, owner, time);
    if (!k->quando) k->quando = apr_time_now();
    tp_tarefa **pp = &me->agendadas;
    while (*pp && (*pp)->quando <= k->quando) pp = &(*pp)->prox;
    k->prox = *pp;
    *pp = k;
    me->scheduled_task_cnt++;
    /* sempre há uma thread para as agendadas */
    if (me->thd_cnt == 0) st = tp_fio_novo(me);
    apr_thread_cond_signal(me->cond);
    apr_thread_mutex_unlock(me->lock);
    return st;
}
static int tp_dono_ocupado(apr_thread_pool_t *me, void *owner) {
    apr_os_thread_t eu = apr_os_thread_current();
    for (tp_fio *f = me->ocupadas.ini; f; f = f->prox) {
        if (f->dono != owner) continue;
        apr_os_thread_t *os = NULL;
        apr_os_thread_get(&os, f->thd);
        if (os && apr_os_thread_equal(*os, eu)) continue;     /* a tarefa cancelando os irmãos dela mesma */
        return 1;
    }
    return 0;
}
apr_status_t apr_thread_pool_tasks_cancel(apr_thread_pool_t *me, void *owner) {
    apr_thread_mutex_lock(me->lock);
    for (tp_tarefa **pp = &me->tarefas; *pp;) {
        if ((*pp)->owner == owner) {
            tp_tarefa *k = *pp;
            *pp = k->prox;
            me->task_cnt--;
            tp_recicla(me, k);
        } else pp = &(*pp)->prox;
    }
    for (tp_tarefa **pp = &me->agendadas; *pp;) {
        if ((*pp)->owner == owner) {
            tp_tarefa *k = *pp;
            *pp = k->prox;
            me->scheduled_task_cnt--;
            tp_recicla(me, k);
        } else pp = &(*pp)->prox;
    }
    apr_thread_mutex_unlock(me->lock);
    /* espera as que estão rodando tarefas desse dono */
    for (;;) {
        apr_thread_mutex_lock(me->lock);
        int ocupado = tp_dono_ocupado(me, owner);
        apr_thread_mutex_unlock(me->lock);
        if (!ocupado) break;
        apr_thread_yield();
    }
    return APR_SUCCESS;
}
apr_size_t apr_thread_pool_tasks_count(apr_thread_pool_t *me) { return me->task_cnt; }
apr_size_t apr_thread_pool_scheduled_tasks_count(apr_thread_pool_t *me) { return me->scheduled_task_cnt; }
apr_size_t apr_thread_pool_threads_count(apr_thread_pool_t *me) { return me->thd_cnt; }
apr_size_t apr_thread_pool_busy_count(apr_thread_pool_t *me) { return me->thd_cnt - me->idle_cnt; }
apr_size_t apr_thread_pool_idle_count(apr_thread_pool_t *me) { return me->idle_cnt; }
apr_size_t apr_thread_pool_tasks_run_count(apr_thread_pool_t *me) { return me->tasks_run; }
apr_size_t apr_thread_pool_tasks_high_count(apr_thread_pool_t *me) { return me->tasks_high; }
apr_size_t apr_thread_pool_threads_high_count(apr_thread_pool_t *me) { return me->thd_high; }
apr_size_t apr_thread_pool_threads_idle_timeout_count(apr_thread_pool_t *me) { return me->thd_timed_out; }
apr_size_t apr_thread_pool_idle_max_get(apr_thread_pool_t *me) { return me->idle_max; }
apr_size_t apr_thread_pool_thread_max_get(apr_thread_pool_t *me) { return me->thd_max; }
apr_size_t apr_thread_pool_threshold_get(apr_thread_pool_t *me) { return me->threshold; }
apr_interval_time_t apr_thread_pool_idle_wait_get(apr_thread_pool_t *me) { return me->idle_wait; }
apr_size_t apr_thread_pool_idle_max_set(apr_thread_pool_t *me, apr_size_t cnt) {
    me->idle_max = cnt;
    return tp_apara_ociosos(me, cnt);
}
apr_interval_time_t apr_thread_pool_idle_wait_set(apr_thread_pool_t *me, apr_interval_time_t timeout) {
    apr_interval_time_t velho = me->idle_wait;
    me->idle_wait = timeout;
    return velho;
}
apr_size_t apr_thread_pool_thread_max_set(apr_thread_pool_t *me, apr_size_t cnt) {
    me->thd_max = cnt;
    if (cnt == 0 || me->thd_cnt <= cnt) return 0;
    apr_size_t n = me->thd_cnt - cnt;
    if (n >= me->idle_cnt) {
        apr_size_t ocupados = n - me->idle_cnt;
        tp_apara(me, &ocupados, 0);
        tp_apara_ociosos(me, 0);
    } else {
        tp_apara_ociosos(me, me->idle_cnt - n);
    }
    return n;
}
apr_size_t apr_thread_pool_threshold_set(apr_thread_pool_t *me, apr_size_t val) {
    apr_size_t velho = me->threshold;
    me->threshold = val;
    return velho;
}
apr_status_t apr_thread_pool_task_owner_get(apr_thread_t *thd, void **owner) {
    void *d = NULL;
    apr_status_t st = apr_thread_data_get(&d, "apr_thread_pool_task", thd);
    if (st != APR_SUCCESS) return st;
    if (!d) {
        *owner = NULL;
        return APR_BADARG;
    }
    *owner = ((tp_tarefa *)d)->owner;
    return APR_SUCCESS;
}

/* ================================================================ apr_rmm: cabeçalho no deslocamento 0, blocos
 * {tamanho, anterior, próximo} em duas listas por deslocamento (usados e livres), melhor encaixe e fusão dos livres */
typedef struct { apr_size_t size; apr_rmm_off_t prev, next; } rmm_bloco;
typedef struct { apr_size_t abssize; apr_rmm_off_t firstused, firstfree; } rmm_cab;
#define RMM_CAB APR_ALIGN_DEFAULT(sizeof(rmm_cab))
#define RMM_BLOCO APR_ALIGN_DEFAULT(sizeof(rmm_bloco))
struct apr_rmm_t {
    apr_pool_t *p;
    rmm_cab *base;
    apr_size_t size;
    apr_anylock_t lock;
};
#define BLK(r, off) ((rmm_bloco *)((char *)(r)->base + (off)))
static apr_rmm_off_t rmm_acha_off(apr_rmm_t *r, apr_rmm_off_t prox, apr_rmm_off_t alvo, int inclui) {
    apr_rmm_off_t ant = 0;
    while (prox) {
        if (alvo == prox) return prox;
        if (alvo < prox) return inclui ? ant : 0;
        ant = prox;
        prox = BLK(r, prox)->next;
    }
    return inclui ? ant : 0;
}
static apr_rmm_off_t rmm_acha_tam(apr_rmm_t *r, apr_size_t size) {
    apr_rmm_off_t prox = r->base->firstfree, melhor = 0;
    apr_size_t mtam = 0;
    while (prox) {
        rmm_bloco *b = BLK(r, prox);
        if (b->size == size) return prox;
        if (b->size >= size && (!mtam || b->size < mtam)) {
            mtam = b->size;
            melhor = prox;
        }
        prox = b->next;
    }
    if (mtam > RMM_BLOCO + size) {
        rmm_bloco *b = BLK(r, melhor), *novo = BLK(r, melhor + size);
        novo->size = b->size - size;
        novo->next = b->next;
        novo->prev = melhor;
        b->size = size;
        b->next = melhor + size;
        if (novo->next) BLK(r, novo->next)->prev = melhor + size;
    }
    return melhor;
}
static void rmm_move(apr_rmm_t *r, apr_rmm_off_t este, int livre) {
    rmm_bloco *b = BLK(r, este);
    if (b->prev) BLK(r, b->prev)->next = b->next;
    else if (livre) r->base->firstused = b->next;
    else r->base->firstfree = b->next;
    if (b->next) BLK(r, b->next)->prev = b->prev;
    apr_rmm_off_t *cab = livre ? &r->base->firstfree : &r->base->firstused;
    b->prev = rmm_acha_off(r, *cab, este, 1);
    if (!b->prev) {
        b->next = *cab;
        *cab = este;
    }
    if (b->prev) {
        rmm_bloco *ant = BLK(r, b->prev);
        if (livre && b->prev + ant->size == este) {
            ant->size += b->size;
            este = b->prev;
            b = ant;
        } else {
            b->next = ant->next;
            ant->next = este;
        }
    }
    if (b->next) {
        rmm_bloco *seg = BLK(r, b->next);
        if (livre && este + b->size == b->next) {
            b->size += seg->size;
            b->next = seg->next;
            if (b->next) BLK(r, b->next)->prev = este;
        } else {
            seg->prev = este;
        }
    }
}
apr_status_t apr_rmm_init(apr_rmm_t **rmm, apr_anylock_t *lock, void *membuf, apr_size_t memsize, apr_pool_t *cont) {
    apr_anylock_t nulo;
    if (!lock) {
        nulo.type = apr_anylock_none;
        nulo.lock.pm = NULL;
        lock = &nulo;
    }
    apr_status_t st = APR_ANYLOCK_LOCK(lock);
    if (st != APR_SUCCESS) return st;
    apr_rmm_t *r = apr_pcalloc(cont, sizeof *r);
    *rmm = r;
    r->p = cont;
    r->base = membuf;
    r->size = memsize;
    r->lock = *lock;
    r->base->abssize = memsize;
    r->base->firstused = 0;
    r->base->firstfree = RMM_CAB;
    rmm_bloco *b = BLK(r, RMM_CAB);
    b->size = memsize - RMM_CAB;
    b->prev = b->next = 0;
    return APR_ANYLOCK_UNLOCK(lock);
}
apr_status_t apr_rmm_destroy(apr_rmm_t *r) {
    apr_status_t st = APR_ANYLOCK_LOCK(&r->lock);
    if (st != APR_SUCCESS) return st;
    for (int lista = 0; lista < 2; lista++) {
        apr_rmm_off_t *cab = lista ? &r->base->firstfree : &r->base->firstused;
        for (apr_rmm_off_t o = *cab; o;) {
            rmm_bloco *b = BLK(r, o);
            o = b->next;
            b->next = b->prev = 0;
        }
        *cab = 0;
    }
    r->base->abssize = 0;
    r->size = 0;
    return APR_ANYLOCK_UNLOCK(&r->lock);
}
apr_status_t apr_rmm_attach(apr_rmm_t **rmm, apr_anylock_t *lock, void *membuf, apr_pool_t *cont) {
    apr_anylock_t nulo;
    if (!lock) {
        nulo.type = apr_anylock_none;
        nulo.lock.pm = NULL;
        lock = &nulo;
    }
    apr_rmm_t *r = apr_pcalloc(cont, sizeof *r);
    *rmm = r;
    r->p = cont;
    r->base = membuf;
    r->size = r->base->abssize;
    r->lock = *lock;
    return APR_SUCCESS;
}
apr_status_t apr_rmm_detach(apr_rmm_t *rmm) {
    /* o APR não conta referências: soltar é só esquecer o descritor, que vive no pool */
    (void)rmm;
    return APR_SUCCESS;
}
apr_rmm_off_t apr_rmm_malloc(apr_rmm_t *r, apr_size_t reqsize) {
    apr_size_t size = APR_ALIGN_DEFAULT(reqsize) + RMM_BLOCO;
    if (size < reqsize) return 0;
    APR_ANYLOCK_LOCK(&r->lock);
    apr_rmm_off_t este = rmm_acha_tam(r, size);
    if (este) {
        rmm_move(r, este, 0);
        este += RMM_BLOCO;
    }
    APR_ANYLOCK_UNLOCK(&r->lock);
    return este;
}
apr_rmm_off_t apr_rmm_calloc(apr_rmm_t *r, apr_size_t reqsize) {
    apr_size_t size = APR_ALIGN_DEFAULT(reqsize) + RMM_BLOCO;
    if (size < reqsize) return 0;
    APR_ANYLOCK_LOCK(&r->lock);
    apr_rmm_off_t este = rmm_acha_tam(r, size);
    if (este) {
        rmm_move(r, este, 0);
        este += RMM_BLOCO;
        memset((char *)r->base + este, 0, size - RMM_BLOCO);
    }
    APR_ANYLOCK_UNLOCK(&r->lock);
    return este;
}
apr_rmm_off_t apr_rmm_realloc(apr_rmm_t *r, void *entity, apr_size_t reqsize) {
    if (!entity) return apr_rmm_malloc(r, reqsize);
    apr_size_t size = APR_ALIGN_DEFAULT(reqsize);
    if (size < reqsize) return 0;
    apr_rmm_off_t velho = apr_rmm_offset_get(r, entity), este = apr_rmm_malloc(r, size);
    if (!este) return 0;
    apr_size_t vtam = BLK(r, velho - RMM_BLOCO)->size - RMM_BLOCO;
    memcpy(apr_rmm_addr_get(r, este), apr_rmm_addr_get(r, velho), vtam < size ? vtam : size);
    apr_rmm_free(r, velho);
    return este;
}
apr_status_t apr_rmm_free(apr_rmm_t *r, apr_rmm_off_t este) {
    if (este < RMM_CAB + RMM_BLOCO) return APR_EINVAL;
    este -= RMM_BLOCO;
    rmm_bloco *b = BLK(r, este);
    apr_status_t st = APR_ANYLOCK_LOCK(&r->lock);
    if (st != APR_SUCCESS) return st;
    /* só solta o que está mesmo na lista de usados */
    int sao = b->prev ? BLK(r, b->prev)->next == este : r->base->firstused == este;
    if (sao && b->next) sao = BLK(r, b->next)->prev == este;
    if (!sao) {
        APR_ANYLOCK_UNLOCK(&r->lock);
        return APR_EINVAL;
    }
    rmm_move(r, este, 1);
    return APR_ANYLOCK_UNLOCK(&r->lock);
}
void *apr_rmm_addr_get(apr_rmm_t *r, apr_rmm_off_t entity) { return (char *)r->base + entity; }
apr_rmm_off_t apr_rmm_offset_get(apr_rmm_t *r, void *entity) { return (apr_rmm_off_t)((char *)entity - (char *)r->base); }
apr_size_t apr_rmm_overhead_get(int n) { return RMM_CAB + (apr_size_t)n * (RMM_BLOCO + APR_ALIGN_DEFAULT(1)); }

/* ================================================================ hooks */
apr_pool_t *apr_hook_global_pool = NULL;
int apr_hook_debug_enabled = 0;
const char *apr_hook_debug_current = NULL;

/* o layout de ns_LINK_name_t dos macros APR_DECLARE_EXTERNAL_HOOK */
typedef struct {
    void (*func)(void);
    const char *szName;
    const char *const *aszPredecessors;
    const char *const *aszSuccessors;
    int nOrder;
} hook_item;
typedef struct {
    const char *nome;
    apr_array_header_t **lista;
} hook_ordem;
static apr_array_header_t *hooks_a_ordenar;
static apr_hash_t *hooks_opcionais;
static apr_hash_t *funcoes_opcionais;

int fputs(const char *s, void *f);
int fputc(int c, void *f);
extern void *__stdoutp;

/* ordena por nOrder (estável), depois arrasta para a frente quem é predecessor do próximo escolhido */
static apr_array_header_t *hook_ordena(apr_array_header_t *h, const char *nome) {
    int n = h->nelts;
    apr_pool_t *p;
    apr_pool_create_ex(&p, apr_hook_global_pool, NULL, NULL);
    hook_item *it = apr_palloc(p, (apr_size_t)(n ? n : 1) * sizeof *it);
    memcpy(it, h->elts, (apr_size_t)n * sizeof *it);
    for (int i = 1; i < n; i++) {
        hook_item v = it[i];
        int j = i - 1;
        while (j >= 0 && it[j].nOrder > v.nOrder) { it[j + 1] = it[j]; j--; }
        it[j + 1] = v;
    }
    /* pred[a*n + b] = 1: b tem de vir antes de a */
    char *pred = apr_pcalloc(p, (apr_size_t)(n ? n * n : 1));
    int *npred = apr_pcalloc(p, (apr_size_t)(n ? n : 1) * sizeof(int));
    int *ordem = apr_palloc(p, (apr_size_t)(n ? n : 1) * n * sizeof(int));    /* ordem de inserção dos predecessores */
    int *nord = apr_pcalloc(p, (apr_size_t)(n ? n : 1) * sizeof(int));
    for (int a = 0; a < n; a++) {
        for (int i = 0; it[a].aszPredecessors && it[a].aszPredecessors[i]; i++)
            for (int k = 0; k < n; k++)
                if (it[k].szName && !strcmp(it[k].szName, it[a].aszPredecessors[i])) {
                    if (!pred[a * n + k]) { pred[a * n + k] = 1; npred[a]++; ordem[a * n + nord[a]++] = k; }
                    break;
                }
        for (int i = 0; it[a].aszSuccessors && it[a].aszSuccessors[i]; i++)
            for (int k = 0; k < n; k++)
                if (it[k].szName && !strcmp(it[k].szName, it[a].aszSuccessors[i])) {
                    if (!pred[k * n + a]) { pred[k * n + a] = 1; npred[k]++; ordem[k * n + nord[k]++] = a; }
                    break;
                }
    }
    char *usado = apr_pcalloc(p, (apr_size_t)(n ? n : 1));
    apr_array_header_t *novo = apr_array_make(apr_hook_global_pool, n, sizeof(hook_item));
    if (apr_hook_debug_enabled) fprintf(__stdoutp, "Sorting %s:", nome);
    for (int total = 0; total < n; total++) {
        int c = 0, passos = 0;
        for (;;) {
            if (c >= n || passos++ > n * n) {
                /* ciclo: o APR para num assert; aqui sai o primeiro que falta, na ordem por nOrder */
                for (c = 0; usado[c]; c++) {}
                break;
            }
            if (usado[c]) { c++; continue; }
            if (!npred[c]) break;
            int k;
            for (k = 0; k < nord[c] && !pred[c * n + ordem[c * n + k]]; k++) {}
            c = ordem[c * n + k];
        }
        usado[c] = 1;
        for (int a = 0; a < n; a++)
            if (pred[a * n + c]) { pred[a * n + c] = 0; npred[a]--; }
        *(hook_item *)apr_array_push(novo) = it[c];
        if (apr_hook_debug_enabled) fprintf(__stdoutp, " %s", it[c].szName);
    }
    if (apr_hook_debug_enabled) fputc('\n', __stdoutp);
    apr_pool_destroy(p);
    return novo;
}
void apr_hook_sort_register(const char *szHookName, apr_array_header_t **aHooks) {
    if (!hooks_a_ordenar) hooks_a_ordenar = apr_array_make(apr_hook_global_pool, 1, sizeof(hook_ordem));
    hook_ordem *e = apr_array_push(hooks_a_ordenar);
    e->nome = szHookName;
    e->lista = aHooks;
}
void apr_hook_sort_all(void) {
    if (!hooks_a_ordenar) hooks_a_ordenar = apr_array_make(apr_hook_global_pool, 1, sizeof(hook_ordem));
    for (int i = 0; i < hooks_a_ordenar->nelts; i++) {
        hook_ordem *e = &((hook_ordem *)hooks_a_ordenar->elts)[i];
        *e->lista = hook_ordena(*e->lista, e->nome);
    }
}
void apr_hook_deregister_all(void) {
    if (!hooks_a_ordenar) return;
    for (int i = 0; i < hooks_a_ordenar->nelts; i++) *((hook_ordem *)hooks_a_ordenar->elts)[i].lista = NULL;
    hooks_a_ordenar = NULL;
    hooks_opcionais = NULL;
    funcoes_opcionais = NULL;
}
static void lista_nomes(const char *rotulo, const char *const *v) {
    if (!v) return;
    fputs(rotulo, __stdoutp);
    for (int i = 0; v[i]; i++) {
        if (i) fputc(',', __stdoutp);
        fputs(v[i], __stdoutp);
    }
    fputc(')', __stdoutp);
}
void apr_hook_debug_show(const char *szName, const char *const *aszPre, const char *const *aszSucc) {
    fprintf(__stdoutp, "  Hooked %s", szName);
    lista_nomes(" pre(", aszPre);
    lista_nomes(" succ(", aszSucc);
    fputc('\n', __stdoutp);
}
apr_array_header_t *apr_optional_hook_get(const char *szName) {
    if (!hooks_opcionais) return NULL;
    apr_array_header_t **pp = apr_hash_get(hooks_opcionais, szName, (apr_ssize_t)strlen(szName));
    return pp ? *pp : NULL;
}
void apr_optional_hook_add(const char *szName, void (*pfn)(void), const char *const *aszPre, const char *const *aszSucc, int nOrder) {
    apr_array_header_t *a = apr_optional_hook_get(szName);
    if (!a) {
        a = apr_array_make(apr_hook_global_pool, 1, sizeof(hook_item));
        if (!hooks_opcionais) hooks_opcionais = apr_hash_make(apr_hook_global_pool);
        apr_array_header_t **pp = apr_palloc(apr_hook_global_pool, sizeof *pp);
        *pp = a;
        apr_hash_set(hooks_opcionais, szName, (apr_ssize_t)strlen(szName), pp);
        apr_hook_sort_register(szName, pp);
    }
    hook_item *h = apr_array_push(a);
    h->func = pfn;
    h->aszPredecessors = aszPre;
    h->aszSuccessors = aszSucc;
    h->nOrder = nOrder;
    h->szName = apr_hook_debug_current;
    if (apr_hook_debug_enabled) apr_hook_debug_show(szName, aszPre, aszSucc);
}
apr_opt_fn_t *apr_dynamic_fn_retrieve(const char *szName) {
    if (!funcoes_opcionais) return NULL;
    return (apr_opt_fn_t *)apr_hash_get(funcoes_opcionais, szName, (apr_ssize_t)strlen(szName));
}
void apr_dynamic_fn_register(const char *szName, apr_opt_fn_t *pfn) {
    if (!funcoes_opcionais) funcoes_opcionais = apr_hash_make(apr_hook_global_pool);
    apr_hash_set(funcoes_opcionais, szName, (apr_ssize_t)strlen(szName), (void *)pfn);
}
