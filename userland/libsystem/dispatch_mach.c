/*
 * mOS libSystem — canais Mach da libdispatch (dispatch_mach_*, dispatch_mig_server; mach_private.h do libdispatch,
 * Apache 2.0: só nomes, assinaturas e o contrato). Implementação própria sobre o mach_msg do mOS (mach.c, que fala
 * com o IPC Mach do kernel, kernel/proc/machipc.c).
 *
 * Canal: uma porta de recepção e um direito de envio. Uma thread de recepção por canal espera mensagens
 * (mach_msg com prazo curto, para notar o cancelamento) e entrega cada uma ao handler, na fila serial do canal (que
 * tem como destino a fila de quem criou), com DISPATCH_MACH_MESSAGE_RECEIVED. O envio é síncrono na thread de quem
 * chama, para o direito de envio do canal; falha vira DISPATCH_MACH_MESSAGE_NOT_SENT/SEND_FAILED no handler (ou no
 * retorno das variantes _with_result). Espera de resposta: porta de resposta própria (send-once), recebida direto.
 * Cancelamento: a thread de recepção sai e o handler recebe DISCONNECTED e depois CANCELED, como no macOS.
 * Demultiplexação MIG (dispatch_mach_mig_demux, dispatch_mig_server): a mesma lógica do mach_msg_server.
 * Fica de fora: o handoff de threads do XNU (dispatch_mach_can_handoff_4libxpc diz que não há), os filtros de
 * mensagem do kernel, e as respostas assíncronas pelos ganchos do libxpc (a resposta chega como REPLY_RECEIVED).
 * Não compilado nem rodado nesta onda; só conferido por leitura.
 */
#include "dispatch_plat.h"

typedef void (*dispatch_function_t)(void *);
typedef struct { u32 bits, size, remote, local, voucher; int id; } mmh_t;   /* mach_msg_header_t */

#ifdef MOS_HOST_TEST
/* o teste de host não tem IPC Mach: tudo falha com MACH_SEND_INVALID_DEST / porta nula */
static int mach_msg(void *m, int o, unsigned ss, unsigned rs, unsigned rn, unsigned t, unsigned n) {
    (void)m; (void)o; (void)ss; (void)rs; (void)rn; (void)t; (void)n;
    return 0x10000003;
}
static int mach_port_allocate(unsigned t, unsigned r, unsigned *n) { (void)t; (void)r; *n = 0; return 5; }
static int mach_port_mod_refs(unsigned t, unsigned n, int r, int d) { (void)t; (void)n; (void)r; (void)d; return 0; }
static int mach_port_request_notification(unsigned t, unsigned n, int v, u32 s, unsigned no, int p, unsigned *prev) {
    (void)t; (void)n; (void)v; (void)s; (void)no; (void)p; if (prev) *prev = 0; return 5;
}
static void mach_msg_destroy(void *m) { (void)m; }
static int vm_deallocate(unsigned t, u64 a, u64 s) { (void)t; (void)a; (void)s; return 0; }
static unsigned mach_task_self_;
#else
int mach_msg(void *msg, int option, unsigned send_size, unsigned rcv_size, unsigned rcv_name, unsigned timeout, unsigned notify);
int mach_port_allocate(unsigned task, unsigned right, unsigned *name);
int mach_port_mod_refs(unsigned task, unsigned name, int right, int delta);
int mach_port_request_notification(unsigned task, unsigned name, int variant, u32 sync, unsigned notify, int poly, unsigned *prev);
void mach_msg_destroy(void *msg);
int vm_deallocate(unsigned task, u64 addr, u64 size);
extern unsigned mach_task_self_;
#endif

void *dispatch_queue_create_with_target(const char *label, void *attr, void *target);
void dispatch_async(void *q, void *block);
unsigned long dispatch_source_get_handle(void *s);
extern char OS_dispatch_object_c[] __asm__("OBJC_CLASS_$_OS_dispatch_object");

#define MACH_SEND_MSG 0x1
#define MACH_RCV_MSG 0x2
#define MACH_RCV_LARGE 0x4
#define MACH_SEND_TIMEOUT 0x10
#define MACH_RCV_TIMEOUT 0x100
#define MACH_RCV_TIMED_OUT 0x10004003
#define MACH_RCV_TOO_LARGE 0x10004004
#define MACH_RCV_INTERRUPTED 0x10004005
#define MACH_SEND_INVALID_DEST 0x10000003
#define MSGH_COMPLEX 0x80000000u
#define MT_COPY_SEND 19
#define MT_MAKE_SEND_ONCE 21
#define MIG_NO_REPLY (-305)
#define MIG_BAD_ID (-303)
#define NOTIFY_NO_SENDERS 70

/* dispatch_mach_reason_t */
enum {
    DM_CONNECTED = 1, DM_MESSAGE_RECEIVED, DM_MESSAGE_SENT, DM_MESSAGE_SEND_FAILED, DM_MESSAGE_NOT_SENT, DM_BARRIER_COMPLETED,
    DM_DISCONNECTED, DM_CANCELED, DM_REPLY_RECEIVED, DM_NEEDS_DEFERRED_SEND, DM_SIGTERM_RECEIVED, DM_ASYNC_WAITER_DISCONNECTED,
    DM_NO_SENDERS
};
enum { DMK_CHANNEL = 40, DMK_MSG = 41 };   /* tipos próprios no dp_obj_t (o dispatch.c só usa o dispose) */

/* ================================================================== mensagens (dispatch_mach_msg_t) */
enum { MSG_DESTRUCTOR_DEFAULT = 0, MSG_DESTRUCTOR_FREE = 1, MSG_DESTRUCTOR_VM_DEALLOCATE = 2 };
typedef struct {
    dp_obj_t h;
    mmh_t *msg;
    size_t size;
    int destructor;
    u8 inl[];                                      /* DEFAULT: a cópia mora aqui */
} dmsg_t;
static void msg_dispose(dp_obj_t *o) {
    dmsg_t *m = (dmsg_t *)o;
    if (m->destructor == MSG_DESTRUCTOR_FREE) free(m->msg);
    else if (m->destructor == MSG_DESTRUCTOR_VM_DEALLOCATE) vm_deallocate(mach_task_self_, (u64)(unsigned long)m->msg, m->size);
}
void *dispatch_mach_msg_create(void *msg, size_t size, unsigned long destructor, void **msg_ptr) {
    if (msg_ptr) *msg_ptr = 0;
    if (size < sizeof(mmh_t) || destructor > MSG_DESTRUCTOR_VM_DEALLOCATE) return 0;
    int inl = destructor == MSG_DESTRUCTOR_DEFAULT;
    dmsg_t *m = calloc(1, sizeof *m + (inl ? size : 0));
    if (!m) return 0;
    dp_obj_init(m, OS_dispatch_object_c, DMK_MSG, msg_dispose);
    m->size = size;
    m->destructor = (int)destructor;
    if (inl) { if (msg) memcpy(m->inl, msg, size); m->msg = (mmh_t *)m->inl; }
    else m->msg = msg;
    if (msg_ptr) *msg_ptr = m->msg;
    return m;
}
static int is_dmsg(void *m) { return m && cx_dispatch_is_obj(m) && ((dp_obj_t *)m)->kind == DMK_MSG; }
void *dispatch_mach_msg_get_msg(void *mm, size_t *size_ptr) {
    if (!is_dmsg(mm)) { if (size_ptr) *size_ptr = 0; return 0; }
    dmsg_t *m = mm;
    if (size_ptr) *size_ptr = m->size;
    return m->msg;
}

/* ================================================================== canal */
typedef void (*dm_fn_t)(void *ctx, unsigned long reason, void *msg, int error);
typedef struct {
    dp_obj_t h;
    void *q;                                       /* fila serial do canal (destino: a fila de quem criou) */
    void *blk;                                     /* handler em bloco, ou */
    dm_fn_t fn;                                    /* handler em função (ctx no h.ctx) */
    dp_lock_t lock;
    unsigned recv, send;
    dmsg_t *checkin;
    unsigned long flags;
    volatile int connected, canceled, end_sent, thread_up, no_senders;
} dmch_t;
static int is_ch(void *c) { return c && cx_dispatch_is_obj(c) && ((dp_obj_t *)c)->kind == DMK_CHANNEL; }
static void ch_dispose(dp_obj_t *o) {
    dmch_t *c = (dmch_t *)o;
    if (c->blk) _Block_release(c->blk);
    if (c->checkin) cx_dispatch_release(c->checkin);
    if (c->q) cx_dispatch_release(c->q);
}
static void *ch_new(const char *label, void *queue, void *ctx, dm_fn_t fn, void *blk) {
    dmch_t *c = calloc(1, sizeof *c);
    if (!c) return 0;
    dp_obj_init(c, OS_dispatch_object_c, DMK_CHANNEL, ch_dispose);
    c->q = dispatch_queue_create_with_target(label ? label : "com.apple.libdispatch.mach", 0, queue);
    c->h.ctx = ctx;
    c->fn = fn;
    if (blk) c->blk = _Block_copy(blk);
    return c;
}
void *dispatch_mach_create(const char *label, void *queue, void *handler) { return handler ? ch_new(label, queue, 0, 0, handler) : 0; }
void *dispatch_mach_create_f(const char *label, void *queue, void *ctx, void *handler) {
    return handler ? ch_new(label, queue, ctx, (dm_fn_t)handler, 0) : 0;
}
void *dispatch_mach_create_4libxpc(const char *label, void *queue, void *ctx, void *handler) { return dispatch_mach_create_f(label, queue, ctx, handler); }

/* ------------------------------------------------------------------ entrega ao handler */
typedef struct { dmch_t *c; unsigned long reason; dmsg_t *msg; int err; } dm_ev_t;
static void ev_run(void *p) {
    dm_ev_t *e = p;
    dmch_t *c = e->c;
    if (c->blk) ((void (*)(void *, unsigned long, void *, int))((dp_block_t *)c->blk)->invoke)(c->blk, e->reason, e->msg, e->err);
    else if (c->fn) c->fn(c->h.ctx, e->reason, e->msg, e->err);
    if (e->msg) cx_dispatch_release(e->msg);
    cx_dispatch_release(c);
    free(e);
}
/* entrega com a referência de `msg` passada ao evento */
static void ch_post(dmch_t *c, unsigned long reason, dmsg_t *msg, int err) {
    dm_ev_t *e = malloc(sizeof *e);
    if (!e) abort();
    e->c = c; e->reason = reason; e->msg = msg; e->err = err;
    cx_dispatch_retain(c);
    dispatch_async_f(c->q, e, ev_run);
}
/* fim do canal: DISCONNECTED e CANCELED, uma vez */
static void ch_end(dmch_t *c) {
    if (!__sync_bool_compare_and_swap(&c->end_sent, 0, 1)) return;
    ch_post(c, DM_DISCONNECTED, 0, 0);
    ch_post(c, DM_CANCELED, 0, 0);
}

/* ------------------------------------------------------------------ recepção */
static dmsg_t *msg_from(const mmh_t *h) {
    size_t n = h->size >= sizeof(mmh_t) ? h->size : sizeof(mmh_t);
    return dispatch_mach_msg_create((void *)h, n, MSG_DESTRUCTOR_DEFAULT, 0);
}
static void *rx_main(void *arg) {
    dmch_t *c = arg;
    size_t cap = 16384;
    mmh_t *buf = malloc(cap);
    while (buf && !c->canceled) {
        buf->size = (u32)cap;
        int r = mach_msg(buf, MACH_RCV_MSG | MACH_RCV_LARGE | MACH_RCV_TIMEOUT, 0, (unsigned)cap, c->recv, 200, 0);
        if (r == MACH_RCV_TIMED_OUT || r == MACH_RCV_INTERRUPTED) continue;
        if (r == MACH_RCV_TOO_LARGE) {                     /* MACH_RCV_LARGE: a mensagem fica; buffer maior */
            size_t want = buf->size > cap ? (size_t)buf->size + 64 : cap * 2;
            if (want > (64u << 20)) break;
            mmh_t *nb = realloc(buf, want);
            if (!nb) break;
            buf = nb; cap = want;
            continue;
        }
        if (r != 0) break;                                 /* porta morta ou inválida: o canal desconecta */
        if (buf->id == NOTIFY_NO_SENDERS && c->no_senders) { ch_post(c, DM_NO_SENDERS, 0, 0); continue; }
        dmsg_t *m = msg_from(buf);
        if (m) ch_post(c, DM_MESSAGE_RECEIVED, m, 0);
    }
    free(buf);
    c->thread_up = 0;
    ch_end(c);
    cx_dispatch_release(c);
    return 0;
}
static void ch_request_no_senders_locked(dmch_t *c) {
    unsigned prev = 0;
    if (c->recv) mach_port_request_notification(mach_task_self_, c->recv, NOTIFY_NO_SENDERS, 0, c->recv, MT_MAKE_SEND_ONCE, &prev);
}

/* ------------------------------------------------------------------ envio */
static int msg_send(dmch_t *c, dmsg_t *m, unsigned options) {
    mmh_t *h = m->msg;
    if (!c->send && !h->remote) return MACH_SEND_INVALID_DEST;
    if (c->send) {
        h->remote = c->send;
        if (!(h->bits & 0x1f)) h->bits |= MT_COPY_SEND;
    }
    u32 size = h->size >= sizeof(mmh_t) && h->size <= m->size ? h->size : (u32)m->size;
    return mach_msg(h, (int)(MACH_SEND_MSG | (options & ~(unsigned)(MACH_RCV_MSG | MACH_SEND_MSG))), size, 0, 0, 0, 0);
}
void dispatch_mach_send_with_result(void *ch, void *msg, unsigned options, unsigned long send_flags, unsigned long *result, int *error) {
    (void)send_flags;
    dmch_t *c = ch;
    int r = MACH_SEND_INVALID_DEST;
    unsigned long reason = DM_MESSAGE_NOT_SENT;
    if (is_ch(c) && is_dmsg(msg) && !c->canceled) {
        r = msg_send(c, msg, options);
        reason = r == 0 ? DM_MESSAGE_SENT : DM_MESSAGE_SEND_FAILED;
    }
    if (result) *result = reason;
    if (error) *error = r;
}
void dispatch_mach_send(void *ch, void *msg, unsigned options) {
    dmch_t *c = ch;
    if (!is_ch(c) || !is_dmsg(msg)) return;
    unsigned long reason; int err;
    dispatch_mach_send_with_result(ch, msg, options, 0, &reason, &err);
    if (reason != DM_MESSAGE_SENT) { cx_dispatch_retain(msg); ch_post(c, reason, msg, err); }
}
/* resposta síncrona: porta de resposta própria (send-once no local da mensagem), recebida aqui mesmo */
static dmsg_t *wait_reply(dmch_t *c, dmsg_t *m, unsigned options, unsigned long *result, int *error) {
    mmh_t *h = m->msg;
    unsigned port = h->local;
    int own = 0;
    if (!port) {
        if (mach_port_allocate(mach_task_self_, 1 /* RECEIVE */, &port) != 0 || !port) {
            if (result) *result = DM_MESSAGE_NOT_SENT;
            if (error) *error = MACH_SEND_INVALID_DEST;
            return 0;
        }
        own = 1;
        h->local = port;
        h->bits = (h->bits & ~0x1f00u) | ((u32)MT_MAKE_SEND_ONCE << 8);
    }
    int r = c->canceled ? MACH_SEND_INVALID_DEST : msg_send(c, m, options);
    if (result) *result = r == 0 ? DM_MESSAGE_SENT : DM_MESSAGE_SEND_FAILED;
    if (error) *error = r;
    dmsg_t *reply = 0;
    if (r == 0) {
        size_t cap = 16384;
        mmh_t *buf = malloc(cap);
        while (buf) {
            buf->size = (u32)cap;
            int x = mach_msg(buf, MACH_RCV_MSG | MACH_RCV_LARGE | MACH_RCV_TIMEOUT, 0, (unsigned)cap, port, 200, 0);
            if (x == MACH_RCV_TIMED_OUT || x == MACH_RCV_INTERRUPTED) { if (c->canceled) break; continue; }
            if (x == MACH_RCV_TOO_LARGE) {
                size_t want = buf->size > cap ? (size_t)buf->size + 64 : cap * 2;
                mmh_t *nb = want <= (64u << 20) ? realloc(buf, want) : 0;
                if (!nb) break;
                buf = nb; cap = want;
                continue;
            }
            if (x == 0) reply = msg_from(buf);
            break;
        }
        free(buf);
    }
    if (own) mach_port_mod_refs(mach_task_self_, port, 1 /* RECEIVE */, -1);
    return reply;
}
void *dispatch_mach_send_with_result_and_wait_for_reply(void *ch, void *msg, unsigned options, unsigned long send_flags,
                                                       unsigned long *result, int *error) {
    (void)send_flags;
    if (!is_ch(ch) || !is_dmsg(msg)) { if (result) *result = DM_MESSAGE_NOT_SENT; if (error) *error = MACH_SEND_INVALID_DEST; return 0; }
    return wait_reply(ch, msg, options, result, error);
}
void *dispatch_mach_send_and_wait_for_reply(void *ch, void *msg, unsigned options) {
    unsigned long reason = 0; int err = 0;
    void *r = dispatch_mach_send_with_result_and_wait_for_reply(ch, msg, options, 0, &reason, &err);
    if (reason != DM_MESSAGE_SENT && is_ch(ch) && is_dmsg(msg)) { cx_dispatch_retain(msg); ch_post(ch, reason, msg, err); }
    return r;
}
/* resposta assíncrona: a espera vai para uma thread e a resposta chega ao handler como REPLY_RECEIVED */
typedef struct { dmch_t *c; dmsg_t *m; unsigned options; } ar_t;
static void *ar_main(void *p) {
    ar_t *a = p;
    unsigned long reason = 0; int err = 0;
    dmsg_t *r = wait_reply(a->c, a->m, a->options, &reason, &err);
    if (r) ch_post(a->c, DM_REPLY_RECEIVED, r, 0);
    else if (reason != DM_MESSAGE_SENT) { cx_dispatch_retain(a->m); ch_post(a->c, reason, a->m, err); }
    else ch_post(a->c, DM_ASYNC_WAITER_DISCONNECTED, 0, 0);
    cx_dispatch_release(a->m);
    cx_dispatch_release(a->c);
    free(a);
    return 0;
}
void dispatch_mach_send_with_result_and_async_reply_4libxpc(void *ch, void *msg, unsigned options, unsigned long send_flags,
                                                             unsigned long *result, int *error) {
    (void)send_flags;
    if (!is_ch(ch) || !is_dmsg(msg)) { if (result) *result = DM_MESSAGE_NOT_SENT; if (error) *error = MACH_SEND_INVALID_DEST; return; }
    ar_t *a = malloc(sizeof *a);
    if (!a) abort();
    a->c = ch; a->m = msg; a->options = options;
    cx_dispatch_retain(ch);
    cx_dispatch_retain(msg);
    /* o envio acontece na thread da espera; o resultado síncrono diz que ele foi aceito para envio */
    if (result) *result = 0;
    if (error) *error = 0;
    if (dp_thread(ar_main, a) != 0) {
        cx_dispatch_release(msg); cx_dispatch_release(ch); free(a);
        if (result) *result = DM_MESSAGE_NOT_SENT;
        if (error) *error = MACH_SEND_INVALID_DEST;
    }
}

/* ------------------------------------------------------------------ ciclo de vida */
void dispatch_mach_connect(void *ch, unsigned receive, unsigned send, void *checkin) {
    dmch_t *c = ch;
    if (!is_ch(c) || c->connected || c->canceled) return;
    dp_lock(&c->lock);
    c->recv = receive;
    c->send = send;
    if (is_dmsg(checkin)) { cx_dispatch_retain(checkin); c->checkin = checkin; }
    c->connected = 1;
    if (c->no_senders) ch_request_no_senders_locked(c);
    dp_unlock(&c->lock);
    if (c->checkin) dispatch_mach_send(c, c->checkin, 0);
    if (send) ch_post(c, DM_CONNECTED, 0, 0);
    if (receive) {
        c->thread_up = 1;
        cx_dispatch_retain(c);
        if (dp_thread(rx_main, c) != 0) { c->thread_up = 0; cx_dispatch_release(c); }
    }
}
void dispatch_mach_reconnect(void *ch, unsigned send, void *checkin) {
    dmch_t *c = ch;
    if (!is_ch(c) || c->canceled) return;
    dp_lock(&c->lock);
    unsigned old = c->send;
    dmsg_t *oc = c->checkin;
    c->send = send;
    c->checkin = 0;
    if (is_dmsg(checkin)) { cx_dispatch_retain(checkin); c->checkin = checkin; }
    dp_unlock(&c->lock);
    if (oc) cx_dispatch_release(oc);
    if (old) ch_post(c, DM_DISCONNECTED, 0, 0);
    if (c->checkin) dispatch_mach_send(c, c->checkin, 0);
    if (send) ch_post(c, DM_CONNECTED, 0, 0);
}
void dispatch_mach_cancel(void *ch) {
    dmch_t *c = ch;
    if (!is_ch(c) || !__sync_bool_compare_and_swap(&c->canceled, 0, 1)) return;
    if (!c->thread_up) ch_end(c);                          /* com thread de recepção, ela entrega o fim ao sair */
}
/* a porta da mensagem de check-in; MACH_PORT_DEAD depois do cancelamento */
unsigned dispatch_mach_get_checkin_port(void *ch) {
    dmch_t *c = ch;
    if (!is_ch(c)) return 0;
    if (c->canceled) return ~0u;
    return c->checkin ? c->checkin->msg->remote : 0;
}
void dispatch_mach_set_flags(void *ch, unsigned long flags) { if (is_ch(ch)) ((dmch_t *)ch)->flags = flags; }
void dispatch_mach_request_no_senders(void *ch) {
    dmch_t *c = ch;
    if (!is_ch(c)) return;
    dp_lock(&c->lock);
    if (!c->no_senders) { c->no_senders = 1; if (c->connected) ch_request_no_senders_locked(c); }
    dp_unlock(&c->lock);
}
/* barreiras: a fila do canal é serial e o envio é síncrono, então a barreira roda depois de tudo que já foi enviado
 * ou entregue; em seguida o handler recebe BARRIER_COMPLETED */
typedef struct { dmch_t *c; void *blk; dispatch_function_t fn; void *ctx; } bar_t;
static void bar_run(void *p) {
    bar_t *b = p;
    if (b->blk) { DP_RUN_BLOCK(b->blk); _Block_release(b->blk); }
    else if (b->fn) b->fn(b->ctx);
    ch_post(b->c, DM_BARRIER_COMPLETED, 0, 0);
    cx_dispatch_release(b->c);
    free(b);
}
static void barrier(void *ch, void *blk, void *ctx, dispatch_function_t fn) {
    dmch_t *c = ch;
    if (!is_ch(c)) return;
    bar_t *b = malloc(sizeof *b);
    if (!b) abort();
    b->c = c; b->blk = blk ? _Block_copy(blk) : 0; b->fn = fn; b->ctx = ctx;
    cx_dispatch_retain(c);
    dispatch_async_f(c->q, b, bar_run);
}
void dispatch_mach_send_barrier(void *ch, void *block) { barrier(ch, block, 0, 0); }
void dispatch_mach_send_barrier_f(void *ch, void *ctx, dispatch_function_t fn) { barrier(ch, 0, ctx, fn); }
void dispatch_mach_receive_barrier(void *ch, void *block) { barrier(ch, block, 0, 0); }
void dispatch_mach_receive_barrier_f(void *ch, void *ctx, dispatch_function_t fn) { barrier(ch, 0, ctx, fn); }

/* handoff de resposta: sem o handoff de threads do XNU, o trabalho só é posto na fila */
void dispatch_mach_handoff_reply(void *queue, unsigned port, void *block) { (void)port; if (block) dispatch_async(queue, block); }
void dispatch_mach_handoff_reply_f(void *queue, unsigned port, void *ctx, dispatch_function_t fn) { (void)port; if (fn) dispatch_async_f(queue, ctx, fn); }
_Bool dispatch_mach_can_handoff_4libxpc(void) { return 0; }
/* ganchos do libxpc (dispatch_mach_xpc_hooks_t): guardados; as respostas assíncronas daqui vão pelo handler */
static const void *volatile dm_hooks;
static const struct { unsigned long version; } dm_default_hooks = {0};
void dispatch_mach_hooks_install_4libxpc(const void *hooks) { if (hooks) dm_hooks = hooks; }
void _dispatch_mach_hooks_install_default(void) { dm_hooks = &dm_default_hooks; }

/* ================================================================== MIG */
/* mig_subsystem (64 bits): server @0, start @8, end @12, maxsize @16, reserved @24, routine[] @32 de 40 bytes:
 * impl @0, stub @8, argc @16, descr_count @20, arg_descr @24, max_reply_msg @32 */
typedef struct { void *impl; void (*stub)(mmh_t *in, mmh_t *out); u32 argc, descr_count; void *arg_descr; u32 max_reply; u32 pad; } mig_rd_t;
typedef struct { void *server; int start, end; u32 maxsize; u32 pad; unsigned long reserved; mig_rd_t routine[1]; } mig_ss_t;
typedef struct { mmh_t head; u32 ndr[2]; int ret; } mig_reply_err_t;

/* contexto do demux em curso, por thread (dispatch_mach_mig_demux_get_context) */
#define MD_SLOTS 256
static struct { volatile int tid; void *ctx; } md_tab[MD_SLOTS];
static int md_slot(int tid, int make) {
    unsigned h = (unsigned)tid * 2654435761u % MD_SLOTS;
    for (int n = 0; n < MD_SLOTS; n++, h = (h + 1) % MD_SLOTS) {
        if (md_tab[h].tid == tid) return (int)h;
        if (md_tab[h].tid == 0) {
            if (!make) return -1;
            if (__sync_bool_compare_and_swap(&md_tab[h].tid, 0, tid) || md_tab[h].tid == tid) return (int)h;
        }
    }
    return -1;
}
void *dispatch_mach_mig_demux_get_context(void) { int i = md_slot(dp_tid(), 0); return i >= 0 ? md_tab[i].ctx : 0; }

static void reply_init(const mmh_t *in, mmh_t *out) {
    out->bits = in->bits & 0x1f;                           /* MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(in), 0) */
    out->remote = in->remote;
    out->local = 0;
    out->voucher = 0;
    out->id = in->id + 100;
    out->size = sizeof(mig_reply_err_t);
}
/* depois da rotina: como o mach_msg_server — sem resposta (MIG_NO_REPLY), ou erro (a requisição é destruída e a
 * resposta de erro vai), ou a resposta normal */
static void reply_finish(mmh_t *in, mmh_t *out) {
    mig_reply_err_t *e = (mig_reply_err_t *)out;
    if (!(out->bits & MSGH_COMPLEX)) {
        if (e->ret == MIG_NO_REPLY) return;
        if (e->ret != 0) { in->remote = 0; mach_msg_destroy(in); }
    }
    if (!out->remote) { if (out->bits & MSGH_COMPLEX) mach_msg_destroy(out); return; }
    if (mach_msg(out, MACH_SEND_MSG | MACH_SEND_TIMEOUT, out->size, 0, 0, 0, 0) != 0) mach_msg_destroy(out);
}
_Bool dispatch_mach_mig_demux(void *ctx, const void *const *subsystems, size_t count, void *msg) {
    mmh_t *in = dispatch_mach_msg_get_msg(msg, 0);
    if (!in || !subsystems) return 0;
    for (size_t i = 0; i < count; i++) {
        const mig_ss_t *ss = subsystems[i];
        if (!ss || in->id < ss->start || in->id >= ss->end) continue;
        const mig_rd_t *rd = &ss->routine[in->id - ss->start];
        size_t rsz = ss->maxsize > rd->max_reply ? ss->maxsize : rd->max_reply;
        if (rsz < sizeof(mig_reply_err_t)) rsz = sizeof(mig_reply_err_t);
        mmh_t *out = calloc(1, rsz + 64);
        if (!out) return 0;
        reply_init(in, out);
        int slot = md_slot(dp_tid(), 1);
        void *octx = slot >= 0 ? md_tab[slot].ctx : 0;
        if (slot >= 0) md_tab[slot].ctx = ctx;
        if (rd->stub) rd->stub(in, out);
        else ((mig_reply_err_t *)out)->ret = MIG_BAD_ID;
        if (slot >= 0) md_tab[slot].ctx = octx;
        reply_finish(in, out);
        free(out);
        return 1;
    }
    return 0;
}
/* dispatch_mig_server: atende o que estiver na porta da fonte (DISPATCH_SOURCE_TYPE_MACH_RECV) sem bloquear */
int dispatch_mig_server(void *ds, size_t maxmsgsz, int (*callback)(mmh_t *in, mmh_t *out)) {
    unsigned port = (unsigned)dispatch_source_get_handle(ds);
    if (!port || !callback) return 0x10000003;
    size_t cap = (maxmsgsz < sizeof(mig_reply_err_t) ? sizeof(mig_reply_err_t) : maxmsgsz) + 64;
    mmh_t *in = malloc(cap), *out = malloc(cap);
    int r = 0;
    for (int n = 0; in && out && n < 1000; n++) {
        in->size = (u32)cap;
        r = mach_msg(in, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, (unsigned)cap, port, 0, 0);
        if (r == MACH_RCV_TIMED_OUT) { r = 0; break; }
        if (r != 0) break;
        memset(out, 0, cap);
        reply_init(in, out);
        if (!callback(in, out)) ((mig_reply_err_t *)out)->ret = MIG_BAD_ID;
        reply_finish(in, out);
    }
    free(in);
    free(out);
    return r;
}

/* ------------------------------------------------------------------ extras de mensagem e canal */
/* o contexto da porta que recebeu a mensagem vem no trailer de contexto (mach_msg_context_trailer_t: tipo, tamanho,
 * seqno, security token 8, audit token 32, contexto 8 = 60 bytes), logo depois do corpo alinhado a 4. Sem esse
 * trailer (o kernel só pôs o mínimo), não há contexto: NULL. */
void *dispatch_mach_msg_get_context(mmh_t *msg) {
    if (!msg || msg->size < sizeof(mmh_t)) return 0;
    const u8 *t = (const u8 *)msg + ((msg->size + 3u) & ~3u);
    u32 tsize;
    memcpy(&tsize, t + 4, 4);
    if (tsize < 60) return 0;
    u64 ctx;
    memcpy(&ctx, t + 52, 8);
    return (void *)(unsigned long)ctx;
}
/* filtros de mensagem do kernel: o mOS não tem; nenhuma política (id 0) */
void dispatch_mach_msg_get_filter_policy_id(void *msg, u32 *filter_id) { (void)msg; if (filter_id) *filter_id = 0; }
/* pede o aviso de "sem remetentes" (o handler recebe DISPATCH_MACH_NO_SENDERS) */
void dispatch_mach_notify_no_senders(void *ch, _Bool made_sendable) { (void)made_sendable; dispatch_mach_request_no_senders(ch); }
