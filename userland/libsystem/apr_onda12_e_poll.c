/*
 * mOS libSystem — libapr-1 (APR 1.x do macOS): apr_poll, apr_pollset_* e apr_pollcb_* sobre o poll() do libSystem.
 * Código original do mOS escrito a partir de apr_poll.h. O método é sempre "poll"; APR_POLLSET_WAKEABLE usa um pipe
 * interno e APR_POLLSET_THREADSAFE um mutex que protege o conjunto enquanto outra thread espera no poll().
 */
#include "apr_onda12_e.h"

static short para_os(apr_int16_t e) {
    short r = 0;
    if (e & APR_POLLIN) r |= POLLIN;
    if (e & APR_POLLPRI) r |= POLLPRI;
    if (e & APR_POLLOUT) r |= POLLOUT;
    if (e & APR_POLLERR) r |= POLLERR;
    if (e & APR_POLLHUP) r |= POLLHUP;
    if (e & APR_POLLNVAL) r |= POLLNVAL;
    return r;
}
static apr_int16_t de_os(short e) {
    apr_int16_t r = 0;
    if (e & POLLIN) r |= APR_POLLIN;
    if (e & POLLPRI) r |= APR_POLLPRI;
    if (e & POLLOUT) r |= APR_POLLOUT;
    if (e & POLLERR) r |= APR_POLLERR;
    if (e & POLLHUP) r |= APR_POLLHUP;
    if (e & POLLNVAL) r |= APR_POLLNVAL;
    return r;
}
static int fd_de(const apr_pollfd_t *d) {
    if (d->desc_type == APR_POLL_SOCKET) return d->desc.s ? d->desc.s->socketdes : -1;
    if (d->desc_type == APR_POLL_FILE) return d->desc.f ? d->desc.f->filedes : -1;
    return -1;
}
static int ms_de(apr_interval_time_t t) { return t < 0 ? -1 : (int)((t + 999) / 1000); }

apr_status_t apr_poll(apr_pollfd_t *aprset, apr_int32_t numsock, apr_int32_t *nsds, apr_interval_time_t timeout) {
    struct pollfd pilha[64], *pf = pilha;
    if (numsock > 64) {
        pf = malloc(sizeof *pf * (size_t)numsock);
        if (!pf) return APR_ENOMEM;
    }
    for (int i = 0; i < numsock; i++) {
        pf[i].fd = fd_de(&aprset[i]);
        pf[i].events = para_os(aprset[i].reqevents);
        pf[i].revents = 0;
    }
    int r = poll(pf, (unsigned)numsock, ms_de(timeout));
    apr_status_t rv = APR_SUCCESS;
    if (r < 0) rv = mos_apr12e_erro();
    for (int i = 0; i < numsock; i++) aprset[i].rtnevents = r > 0 ? de_os(pf[i].revents) : 0;
    if (pf != pilha) free(pf);
    *nsds = r < 0 ? 0 : r;
    if (r == 0) return APR_TIMEUP;
    return rv;
}
const char *apr_poll_method_defname(void) { return "poll"; }

/* ---------------------------------------------------------------- base comum do pollset e do pollcb */
struct conjunto {
    apr_pool_t *pool;
    apr_uint32_t flags, tam, n;
    apr_pollfd_t *itens;                                  /* pollset: cópias; pollcb: ponteiros em ptrs */
    apr_pollfd_t **ptrs;
    apr_pollfd_t *resultado;
    int acorda[2];                                        /* pipe do WAKEABLE, -1 se não houver */
    int trava_ok;
    pthread_mutex_t trava;
};
struct apr_pollset_t { struct conjunto c; };
struct apr_pollcb_t { struct conjunto c; };

static void tranca(struct conjunto *c) { if (c->trava_ok) pthread_mutex_lock(&c->trava); }
static void solta(struct conjunto *c) { if (c->trava_ok) pthread_mutex_unlock(&c->trava); }

static apr_status_t conj_limpa(void *d) {
    struct conjunto *c = d;
    if (c->acorda[0] >= 0) { close(c->acorda[0]); close(c->acorda[1]); c->acorda[0] = c->acorda[1] = -1; }
    if (c->trava_ok) { pthread_mutex_destroy(&c->trava); c->trava_ok = 0; }
    return APR_SUCCESS;
}

static apr_status_t conj_cria(struct conjunto *c, apr_uint32_t size, apr_pool_t *p, apr_uint32_t flags,
                              apr_pollset_method_e method, int cb) {
    if (method != APR_POLLSET_DEFAULT && method != APR_POLLSET_POLL && (flags & APR_POLLSET_NODEFAULT))
        return APR_ENOTIMPL;                              /* só há o método poll */
    memset(c, 0, sizeof *c);
    c->pool = p;
    c->flags = flags;
    c->tam = size;
    c->acorda[0] = c->acorda[1] = -1;
    if (cb) c->ptrs = apr_pcalloc(p, sizeof *c->ptrs * (size ? size : 1));
    else {
        c->itens = apr_pcalloc(p, sizeof *c->itens * (size ? size : 1));
        c->resultado = apr_pcalloc(p, sizeof *c->resultado * (size ? size : 1));
    }
    if (flags & APR_POLLSET_THREADSAFE) {
        if (pthread_mutex_init(&c->trava, 0) != 0) return APR_ENOMEM;
        c->trava_ok = 1;
    }
    if (flags & APR_POLLSET_WAKEABLE) {
        if (pipe(c->acorda) != 0) { apr_status_t rv = mos_apr12e_erro(); conj_limpa(c); return rv; }
        for (int i = 0; i < 2; i++) {
            int fl = fcntl(c->acorda[i], F_GETFD, 0);
            if (fl >= 0) fcntl(c->acorda[i], F_SETFD, fl | FD_CLOEXEC);
            mos_apr12e_bloqueio(c->acorda[i], 0);
        }
    }
    apr_pool_cleanup_register(p, c, conj_limpa, apr_pool_cleanup_null);
    return APR_SUCCESS;
}
static apr_status_t conj_acorda(struct conjunto *c) {
    if (c->acorda[1] < 0) return APR_EINIT;
    char b = 1;
    ssize_t r;
    do r = write(c->acorda[1], &b, 1);
    while (r < 0 && *__error() == EINTR);
    if (r < 0 && *__error() != EAGAIN) return mos_apr12e_erro();    /* pipe cheio: já há um despertar pendente */
    return APR_SUCCESS;
}
static void esvazia_acorda(struct conjunto *c) {
    char b[64];
    while (read(c->acorda[0], b, sizeof b) > 0) {}
}
static int mesmo(const apr_pollfd_t *a, const apr_pollfd_t *b) {
    if (a->desc_type != b->desc_type) return 0;
    if (a->desc_type == APR_POLL_SOCKET) return a->desc.s == b->desc.s;
    if (a->desc_type == APR_POLL_FILE) return a->desc.f == b->desc.f;
    return 0;
}

/* espera; devolve em pf/n o retrato tirado sob a trava e a quantidade com eventos */
static apr_status_t conj_espera(struct conjunto *c, apr_interval_time_t timeout, struct pollfd **pfs,
                                apr_pollfd_t ***alvos, apr_uint32_t *qtd, int *acordou) {
    tranca(c);
    apr_uint32_t n = c->n;
    struct pollfd *pf = malloc(sizeof *pf * (n + 1));
    apr_pollfd_t **al = malloc(sizeof *al * (n + 1));
    if (!pf || !al) { solta(c); free(pf); free(al); return APR_ENOMEM; }
    for (apr_uint32_t i = 0; i < n; i++) {
        apr_pollfd_t *d = c->ptrs ? c->ptrs[i] : &c->itens[i];
        al[i] = d;
        pf[i].fd = fd_de(d);
        pf[i].events = para_os(d->reqevents);
        pf[i].revents = 0;
    }
    apr_uint32_t tot = n;
    if (c->acorda[0] >= 0) { pf[tot].fd = c->acorda[0]; pf[tot].events = POLLIN; pf[tot].revents = 0; tot++; }
    solta(c);
    int r = poll(pf, tot, ms_de(timeout));
    *acordou = 0;
    if (r < 0) { apr_status_t rv = mos_apr12e_erro(); free(pf); free(al); return rv; }
    if (r == 0) { free(pf); free(al); return APR_TIMEUP; }
    if (c->acorda[0] >= 0 && pf[n].revents) { esvazia_acorda(c); *acordou = 1; }
    *pfs = pf;
    *alvos = al;
    *qtd = n;
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- pollset */
apr_status_t apr_pollset_create_ex(apr_pollset_t **pollset, apr_uint32_t size, apr_pool_t *p, apr_uint32_t flags,
                                   apr_pollset_method_e method) {
    apr_pollset_t *ps = apr_palloc(p, sizeof *ps);
    apr_status_t rv = conj_cria(&ps->c, size, p, flags, method, 0);
    if (rv != APR_SUCCESS) { *pollset = 0; return rv; }
    *pollset = ps;
    return APR_SUCCESS;
}
apr_status_t apr_pollset_create(apr_pollset_t **pollset, apr_uint32_t size, apr_pool_t *p, apr_uint32_t flags) {
    return apr_pollset_create_ex(pollset, size, p, flags, APR_POLLSET_DEFAULT);
}
apr_status_t apr_pollset_destroy(apr_pollset_t *pollset) {
    apr_pool_cleanup_kill(pollset->c.pool, &pollset->c, conj_limpa);
    return conj_limpa(&pollset->c);
}
apr_status_t apr_pollset_add(apr_pollset_t *pollset, const apr_pollfd_t *descriptor) {
    struct conjunto *c = &pollset->c;
    if (descriptor->desc_type != APR_POLL_SOCKET && descriptor->desc_type != APR_POLL_FILE) return APR_EBADF;
    tranca(c);
    if (c->n >= c->tam) { solta(c); return APR_ENOMEM; }
    c->itens[c->n++] = *descriptor;
    solta(c);
    return APR_SUCCESS;
}
apr_status_t apr_pollset_remove(apr_pollset_t *pollset, const apr_pollfd_t *descriptor) {
    struct conjunto *c = &pollset->c;
    tranca(c);
    for (apr_uint32_t i = 0; i < c->n; i++) {
        if (mesmo(&c->itens[i], descriptor)) {
            memmove(&c->itens[i], &c->itens[i + 1], sizeof *c->itens * (c->n - i - 1));
            c->n--;
            solta(c);
            return APR_SUCCESS;
        }
    }
    solta(c);
    return APR_NOTFOUND;
}
apr_status_t apr_pollset_poll(apr_pollset_t *pollset, apr_interval_time_t timeout, apr_int32_t *num,
                              const apr_pollfd_t **descriptors) {
    struct conjunto *c = &pollset->c;
    struct pollfd *pf;
    apr_pollfd_t **al;
    apr_uint32_t n;
    int acordou;
    *num = 0;
    if (descriptors) *descriptors = c->resultado;
    apr_status_t rv = conj_espera(c, timeout, &pf, &al, &n, &acordou);
    if (rv != APR_SUCCESS) return rv;
    apr_int32_t j = 0;
    tranca(c);
    for (apr_uint32_t i = 0; i < n && (apr_uint32_t)j < c->tam; i++) {
        if (!pf[i].revents) continue;
        c->resultado[j] = *al[i];
        c->resultado[j].rtnevents = de_os(pf[i].revents);
        j++;
    }
    solta(c);
    free(pf);
    free(al);
    *num = j;
    if (j) return APR_SUCCESS;
    return acordou ? APR_EINTR : APR_TIMEUP;
}
apr_status_t apr_pollset_wakeup(apr_pollset_t *pollset) { return conj_acorda(&pollset->c); }
const char *apr_pollset_method_name(apr_pollset_t *pollset) { (void)pollset; return "poll"; }

/* ---------------------------------------------------------------- pollcb */
apr_status_t apr_pollcb_create_ex(apr_pollcb_t **pollcb, apr_uint32_t size, apr_pool_t *p, apr_uint32_t flags,
                                  apr_pollset_method_e method) {
    apr_pollcb_t *pc = apr_palloc(p, sizeof *pc);
    apr_status_t rv = conj_cria(&pc->c, size, p, flags, method, 1);
    if (rv != APR_SUCCESS) { *pollcb = 0; return rv; }
    *pollcb = pc;
    return APR_SUCCESS;
}
apr_status_t apr_pollcb_create(apr_pollcb_t **pollcb, apr_uint32_t size, apr_pool_t *p, apr_uint32_t flags) {
    return apr_pollcb_create_ex(pollcb, size, p, flags, APR_POLLSET_DEFAULT);
}
apr_status_t apr_pollcb_add(apr_pollcb_t *pollcb, apr_pollfd_t *descriptor) {
    struct conjunto *c = &pollcb->c;
    if (descriptor->desc_type != APR_POLL_SOCKET && descriptor->desc_type != APR_POLL_FILE) return APR_EBADF;
    tranca(c);
    if (c->n >= c->tam) { solta(c); return APR_ENOMEM; }
    c->ptrs[c->n++] = descriptor;                         /* o pollcb guarda o ponteiro, não uma cópia */
    solta(c);
    return APR_SUCCESS;
}
apr_status_t apr_pollcb_remove(apr_pollcb_t *pollcb, apr_pollfd_t *descriptor) {
    struct conjunto *c = &pollcb->c;
    tranca(c);
    for (apr_uint32_t i = 0; i < c->n; i++) {
        if (c->ptrs[i] == descriptor || mesmo(c->ptrs[i], descriptor)) {
            memmove(&c->ptrs[i], &c->ptrs[i + 1], sizeof *c->ptrs * (c->n - i - 1));
            c->n--;
            solta(c);
            return APR_SUCCESS;
        }
    }
    solta(c);
    return APR_NOTFOUND;
}
apr_status_t apr_pollcb_poll(apr_pollcb_t *pollcb, apr_interval_time_t timeout, apr_pollcb_cb_t func, void *baton) {
    struct conjunto *c = &pollcb->c;
    struct pollfd *pf;
    apr_pollfd_t **al;
    apr_uint32_t n;
    int acordou;
    apr_status_t rv = conj_espera(c, timeout, &pf, &al, &n, &acordou);
    if (rv != APR_SUCCESS) return rv;
    rv = acordou ? APR_EINTR : APR_SUCCESS;
    for (apr_uint32_t i = 0; i < n; i++) {
        if (!pf[i].revents) continue;
        al[i]->rtnevents = de_os(pf[i].revents);
        rv = func(baton, al[i]);
        if (rv != APR_SUCCESS) break;
    }
    free(pf);
    free(al);
    return rv;
}
apr_status_t apr_pollcb_wakeup(apr_pollcb_t *pollcb) { return conj_acorda(&pollcb->c); }
const char *apr_pollcb_method_name(apr_pollcb_t *pollcb) { (void)pollcb; return "poll"; }
