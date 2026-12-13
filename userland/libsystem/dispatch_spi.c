/*
 * mOS libSystem — libdispatch: SPI e variantes de função que faltavam (onda 2 de cobertura do SDK).
 *
 * Nomes e assinaturas do libdispatch de código aberto (Apache 2.0: private.h, data_private.h, io_private.h,
 * apply_private.h, swift_concurrency_private.h, voucher_private.h, voucher_activity_private.h, object_private.h)
 * e do SDK (object.h, queue.h). Implementação própria sobre a API pública do dispatch.c/dispatch_io.c/dispatch_data.c.
 *
 *   - registro: _dispatch_log, _dispatch_bug, dispatch_debugv (stderr, como o libdispatch sem o os_log);
 *   - variantes _f de io/data (dispatch_io_*_f, dispatch_read_f/write_f, dispatch_data_create_f): a função vira um
 *     bloco no heap (mesma ABI do runtime de Blocks) e segue o caminho do bloco;
 *   - dispatch_apply_attr_* e dispatch_apply_with_attr(_f): paralelismo pedido por CPU ou por cluster (o mOS tem um
 *     cluster só) e índice de worker por iteração;
 *   - overrides de QoS da thread (o contrato do Swift Concurrency): sobem e restauram a QoS da própria thread;
 *   - _os_object_*: a contagem dupla (referências internas e externas) dos objetos OS_OBJECT;
 *   - vouchers e atividades: o kernel do mOS não tem vouchers nem o firehose; as funções devolvem o que o libdispatch
 *     devolve com o rastreio de atividades desligado (VOUCHER_NULL, id 0, buffer NULL) e alocam ids de atividade reais.
 * Fica de fora deste arquivo (vai em dispatch.c): filas de run loop, raiz pthread, workloop, fork, introspecção.
 * Não compilado nem rodado nesta onda; só conferido por leitura.
 */
#include "dispatch_plat.h"

typedef void (*dispatch_function_t)(void *);

#define DSP_EPERM 1
#define DSP_EINVAL 22
#define DSP_ENOTSUP 45
int *__error(void);

void *dispatch_get_global_queue(long id, unsigned long flags);
void *dispatch_queue_create(const char *label, void *attr);
void *dispatch_group_create(void);
void dispatch_group_async_f(void *g, void *q, void *ctx, dispatch_function_t fn);
long dispatch_group_wait(void *g, u64 timeout);
void dispatch_release(void *o);
unsigned dispatch_queue_get_qos_class(void *q, int *rel);
void dispatch_set_qos_class_floor(void *o, unsigned qos, int rel);
const char *dispatch_queue_get_label(void *q);
void *dispatch_block_create(unsigned long flags, void *block);
void *dispatch_block_create_with_qos_class(unsigned long flags, unsigned qos, int rel, void *block);
long dispatch_source_testcancel(void *s);
void *dispatch_io_create(unsigned long type, int fd, void *queue, void *cleanup);
void *dispatch_io_create_with_path(unsigned long type, const char *path, int oflag, unsigned mode, void *queue, void *cleanup);
void *dispatch_io_create_with_io(unsigned long type, void *other, void *queue, void *cleanup);
void dispatch_io_read(void *ch, long long off, size_t n, void *q, void *handler);
void dispatch_io_write(void *ch, long long off, void *data, void *q, void *handler);
void dispatch_io_barrier(void *ch, void *block);
void dispatch_read(int fd, size_t n, void *q, void *handler);
void dispatch_write(int fd, void *data, void *q, void *handler);
void *dispatch_data_create(const void *buf, size_t n, void *queue, void *destructor);
size_t dispatch_data_get_size(void *d);
_Bool dispatch_data_apply_f(void *d, void *ctx, _Bool (*fn)(void *, void *, size_t, const void *, size_t));
extern char OS_dispatch_object_c[] __asm__("OBJC_CLASS_$_OS_dispatch_object");
int snprintf(char *b, size_t n, const char *fmt, ...);
int vsnprintf(char *b, size_t n, const char *fmt, __builtin_va_list ap);

/* ================================================================== blocos feitos de função + contexto */
/* bloco no heap com uma referência (BLOCK_NEEDS_FREE | 2), sem cópia/descarte: o _Block_release da última
 * referência libera a estrutura. `invoke` recebe o bloco e os argumentos do tipo do handler. */
typedef struct { unsigned long reserved, size; } fb_desc_t;
typedef struct { void *isa; int flags, reserved; void *invoke; const fb_desc_t *desc; void *fn; void *ctx; } fnblk_t;
static const fb_desc_t fb_desc = {0, sizeof(fnblk_t)};
static void *fn_block(void *invoke, void *fn, void *ctx) {
    fnblk_t *b = malloc(sizeof *b);
    if (!b) abort();
    b->isa = 0;
    b->flags = (1 << 24) | 2;
    b->reserved = 0;
    b->invoke = invoke;
    b->desc = &fb_desc;
    b->fn = fn;
    b->ctx = ctx;
    return b;
}
/* dispatch_io_handler_t (done, data, error) */
static void inv_io(fnblk_t *b, _Bool done, void *data, int err) { ((void (*)(void *, _Bool, void *, int))b->fn)(b->ctx, done, data, err); }
/* handler de dispatch_read/dispatch_write (data, error) */
static void inv_rw(fnblk_t *b, void *data, int err) { ((void (*)(void *, void *, int))b->fn)(b->ctx, data, err); }
/* cleanup de canal (error) */
static void inv_err(fnblk_t *b, int err) { ((void (*)(void *, int))b->fn)(b->ctx, err); }
/* dispatch_block_t () */
static void inv_void(fnblk_t *b) { ((void (*)(void *))b->fn)(b->ctx); }

/* ================================================================== registro e depuração */
static void dsp_vlog(const char *pre, const char *fmt, __builtin_va_list ap) {
    char buf[1024];
    int n = snprintf(buf, sizeof buf, "%s", pre ? pre : "");
    if (n < 0) n = 0;
    if ((size_t)n < sizeof buf) vsnprintf(buf + n, sizeof buf - (size_t)n, fmt ? fmt : "", ap);
    size_t l = strlen(buf);
    if (l + 1 < sizeof buf && (l == 0 || buf[l - 1] != '\n')) { buf[l] = '\n'; buf[l + 1] = 0; }
    dp_write_err(buf);
}
void _dispatch_log(const char *msg, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, msg);
    dsp_vlog("libdispatch: ", msg, ap);
    __builtin_va_end(ap);
}
/* falha interna detectada pelo libdispatch: avisa (uma vez por linha) e segue, como o _dispatch_bug da Apple */
void _dispatch_bug(size_t line, long val) {
    static volatile size_t last;
    if (last == line) return;
    last = line;
    _dispatch_log("BUG in libdispatch: %lu - 0x%lx", (unsigned long)line, (unsigned long)val);
}
/* dispatch_debugv (object.h): "<rótulo>: mensagem" com o objeto que a fila representa */
void dispatch_debugv(void *object, const char *message, __builtin_va_list ap) {
    char pre[192];
    const char *label = 0;
    if (object && cx_dispatch_is_obj(object) && ((dp_obj_t *)object)->kind == 1 /* DK_QUEUE */) label = dispatch_queue_get_label(object);
    snprintf(pre, sizeof pre, "libdispatch: %p%s%s%s: ", object, label ? " [" : "", label ? label : "", label ? "]" : "");
    dsp_vlog(pre, message, ap);
}

/* ================================================================== autorelease pool, init, io, sinais */
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *p);
/* o pool que o libdispatch abre em volta de cada item das filas com DISPATCH_AUTORELEASE_FREQUENCY_WORK_ITEM */
void *_dispatch_begin_NSAutoReleasePool(void) { return objc_autoreleasePoolPush(); }
void _dispatch_end_NSAutoReleasePool(void *pool) { if (pool) objc_autoreleasePoolPop(pool); }

/* libdispatch_init: o libSystem chama no início do processo. Aqui as filas raiz e o timer nascem sob demanda; o init
 * só deixa as raízes prontas (dispatch_get_global_queue as inicializa) */
static volatile int dsp_inited;
void libdispatch_init(void) {
    if (__sync_lock_test_and_set(&dsp_inited, 1)) return;
    (void)dispatch_get_global_queue(0, 0);
}

/* _dispatch_iocntl (io_private.h): DISPATCH_IOCNTL_CHUNK_PAGES 1, _LOW_WATER_CHUNKS 2, _INITIAL_DELIVERY 3,
 * _MAX_PENDING_IO_REQS 4. Os valores ficam guardados; o dispatch_io.c lê e escreve em blocos do tamanho pedido em
 * cada operação, sem pedaços nem limite de pedidos pendentes, então eles não mudam o caminho de E/S. */
static volatile u64 dsp_iocntl[5];
void _dispatch_iocntl(u64 param, u64 value) { if (param >= 1 && param <= 4) dsp_iocntl[param] = value; }

/* dispatch_allow_send_signals (queue.h): as threads de trabalho do mOS são threads comuns e já recebem sinais; o
 * pedido só é recusado (EINVAL) para os sinais que nunca podem ser preservados */
int dispatch_allow_send_signals(int preserve_signum) {
    if (preserve_signum <= 0 || preserve_signum >= 32 || preserve_signum == 9 /* SIGKILL */ || preserve_signum == 17 /* SIGSTOP */) {
        *__error() = DSP_EINVAL;
        return -1;
    }
    return 0;
}

/* ================================================================== benchmark */
/* dispatch_benchmark (benchmark.h): tempo médio em ns de uma chamada, já tirado o custo do laço vazio */
static void dsp_noop(void *c) { (void)c; }
u64 dispatch_benchmark_f(size_t count, void *ctx, dispatch_function_t func) {
    if (!count || !func) return 0;
    static u64 loop_cost;                           /* custo de uma volta com uma chamada vazia, medido uma vez */
    if (!loop_cost) {
        void (*volatile nf)(void *) = dsp_noop;
        u64 a = dp_now_ns();
        for (int i = 0; i < 1000; i++) nf(0);
        u64 c = (dp_now_ns() - a) / 1000;
        loop_cost = c ? c : 1;
    }
    u64 a = dp_now_ns();
    for (size_t i = 0; i < count; i++) func(ctx);
    u64 per = (dp_now_ns() - a) / count;
    return per > loop_cost ? per - loop_cost : 0;
}
static void bench_blk(void *b) { DP_RUN_BLOCK(b); }
u64 dispatch_benchmark(size_t count, void *block) { return block ? dispatch_benchmark_f(count, block, bench_blk) : 0; }

/* ================================================================== dispatch_apply com atributos */
/* dispatch_apply_attr_s é opaco do lado de quem chama (64 bytes): sig, entidade e threads por entidade */
#define APPLY_ATTR_SIG 0x41505041u
enum { APPLY_ENTITY_CPU = 1, APPLY_ENTITY_CLUSTER = 2 };
enum { APPLY_QUERY_VALID = 0, APPLY_QUERY_MAXIMUM_WORKERS = 1, APPLY_QUERY_LIKELY_WORKERS = 2 };
typedef struct { u32 sig, entity; u64 per_entity; } apply_attr_t;
void dispatch_apply_attr_init(void *a) {
    apply_attr_t *x = a;
    if (!x) return;
    x->sig = APPLY_ATTR_SIG; x->entity = 0; x->per_entity = 0;
}
void dispatch_apply_attr_destroy(void *a) { apply_attr_t *x = a; if (x && x->sig == APPLY_ATTR_SIG) { x->sig = 0; x->entity = 0; x->per_entity = 0; } }
int dispatch_apply_attr_set_parallelism(void *a, unsigned long entity, size_t threads_per_entity) {
    apply_attr_t *x = a;
    if (!x || x->sig != APPLY_ATTR_SIG) return DSP_EINVAL;
    if (entity != APPLY_ENTITY_CPU && entity != APPLY_ENTITY_CLUSTER) return DSP_EINVAL;
    if (x->entity) return DSP_EINVAL;               /* só uma entidade por atributo */
    x->entity = (u32)entity;
    x->per_entity = threads_per_entity;
    return 0;
}
/* workers: por CPU = threads × núcleos; por cluster = threads × 1 (o mOS vê um cluster só); sem pedido = os núcleos */
static size_t apply_workers(const apply_attr_t *x) {
    size_t ncpu = (size_t)dp_ncpu();
    if (!x || x->sig != APPLY_ATTR_SIG || !x->entity) return ncpu;
    size_t per = x->per_entity ? (size_t)x->per_entity : 1;
    size_t w = x->entity == APPLY_ENTITY_CPU ? per * ncpu : per;
    return w ? w : 1;
}
size_t dispatch_apply_attr_query(void *a, unsigned long which, unsigned long flags) {
    apply_attr_t *x = a;
    (void)flags;
    if (!x || x->sig != APPLY_ATTR_SIG) return 0;
    switch (which) {
    case APPLY_QUERY_VALID: return 1;
    case APPLY_QUERY_MAXIMUM_WORKERS: return apply_workers(x);
    case APPLY_QUERY_LIKELY_WORKERS: { size_t w = apply_workers(x), n = (size_t)dp_ncpu(); return w < n ? w : n; }
    default: return 0;
    }
}
typedef struct {
    size_t n;
    volatile long next;
    volatile int widx;
    void *ctx;
    void (*work)(void *, size_t, size_t);
} apply_run_t;
static void apply_worker(void *p) {
    apply_run_t *r = p;
    size_t w = (size_t)__sync_fetch_and_add(&r->widx, 1);
    for (;;) {
        long i = __sync_fetch_and_add(&r->next, 1);
        if ((size_t)i >= r->n) break;
        r->work(r->ctx, (size_t)i, w);
    }
}
void dispatch_apply_with_attr_f(size_t iterations, void *attr, void *ctx, void (*work)(void *, size_t, size_t)) {
    if (!iterations || !work) return;
    apply_run_t r = {iterations, 0, 0, ctx, work};
    size_t w = apply_workers(attr);
    if (w > iterations) w = iterations;
    if (w <= 1) { apply_worker(&r); return; }
    void *g = dispatch_group_create();
    void *q = dispatch_get_global_queue(0, 0);
    for (size_t i = 1; i < w; i++) dispatch_group_async_f(g, q, &r, apply_worker);
    apply_worker(&r);                               /* quem chama também trabalha */
    dispatch_group_wait(g, ~0ull);
    dispatch_release(g);
}
static void apply_attr_blk(void *b, size_t i, size_t w) { ((void (*)(void *, size_t, size_t))((dp_block_t *)b)->invoke)(b, i, w); }
void dispatch_apply_with_attr(size_t iterations, void *attr, void *block) {
    if (block) dispatch_apply_with_attr_f(iterations, attr, block, apply_attr_blk);
}

/* ================================================================== QoS: filas, blocos e overrides */
/* a QoS do item é a da fila no modelo do dispatch.c: "impor a QoS da fila" é o envio normal */
void dispatch_async_enforce_qos_class_f(void *q, void *ctx, dispatch_function_t fn) { dispatch_async_f(q, ctx, fn); }
/* QoS de reserva: vale só para a fila que não tem QoS própria */
void dispatch_set_qos_class_fallback(void *o, unsigned qos) {
    if (!o || !cx_dispatch_is_obj(o) || ((dp_obj_t *)o)->kind != 1 /* DK_QUEUE */) return;
    if (dispatch_queue_get_qos_class(o, 0) == 0) dispatch_set_qos_class_floor(o, qos, 0);
}
/* vouchers: o mOS não tem (voucher_copy devolve NULL); o bloco leva só as flags e a QoS */
void *dispatch_block_create_with_voucher(unsigned long flags, void *voucher, void *block) { (void)voucher; return dispatch_block_create(flags, block); }
void *dispatch_block_create_with_voucher_and_qos_class(unsigned long flags, void *voucher, unsigned qos, int rel, void *block) {
    (void)voucher;
    return dispatch_block_create_with_qos_class(flags, qos, rel, block);
}
void *dispatch_queue_create_with_accounting_override_voucher(const char *label, void *attr, void *voucher) {
    (void)voucher;
    return dispatch_queue_create(label, attr);
}

/* overrides da própria thread (swift_concurrency_private.h). A QoS anterior fica numa tabela por tid até o reset. */
unsigned qos_class_self(void);
int pthread_set_qos_class_self_np(unsigned q, int r);
#define OV_SLOTS 512
static struct { volatile int tid; unsigned prev; } ov_tab[OV_SLOTS];
static int ov_slot(int tid, int make) {
    unsigned h = (unsigned)tid * 2654435761u % OV_SLOTS;
    for (int n = 0; n < OV_SLOTS; n++, h = (h + 1) % OV_SLOTS) {
        if (ov_tab[h].tid == tid) return (int)h;
        if (ov_tab[h].tid == 0) {
            if (!make) return -1;
            if (__sync_bool_compare_and_swap(&ov_tab[h].tid, 0, tid)) return (int)h;
            if (ov_tab[h].tid == tid) return (int)h;
        }
    }
    return -1;
}
static void ov_remember(unsigned prev) {
    int i = ov_slot(dp_tid(), 1);
    if (i >= 0 && !ov_tab[i].prev) ov_tab[i].prev = prev | 0x100u;   /* 0x100: há valor guardado (a QoS pode ser 0) */
}
int dispatch_thread_override_self(unsigned qos) {
    unsigned cur = qos_class_self();
    if (qos <= cur) return 0;                       /* override só sobe */
    ov_remember(cur);
    return pthread_set_qos_class_self_np(qos, 0);
}
/* base nova e override por cima; o opaco devolvido é a QoS de antes (com 0x100), para o reset */
u32 dispatch_thread_override_self_with_base(unsigned override_qos, unsigned base_qos) {
    unsigned cur = qos_class_self();
    unsigned want = override_qos > base_qos ? override_qos : base_qos;
    pthread_set_qos_class_self_np(want, 0);
    return cur | 0x100u;
}
void dispatch_thread_reset_override_self(u32 opaque) {
    if (opaque & 0x100u) { pthread_set_qos_class_self_np(opaque & 0xffu, 0); return; }
    int i = ov_slot(dp_tid(), 0);
    if (i < 0 || !ov_tab[i].prev) return;
    unsigned prev = ov_tab[i].prev & 0xffu;
    ov_tab[i].prev = 0;
    pthread_set_qos_class_self_np(prev, 0);
}
/* dispatch_thread_override_info_s: {can_override:1, unused:31, override_qos_floor} */
typedef struct { u32 bits; u32 floor; } dsp_override_info_t;
dsp_override_info_t dispatch_thread_get_current_override_qos_floor(void) {
    dsp_override_info_t r = {1, qos_class_self()};
    return r;
}
/* subir a QoS de OUTRA thread (a dona de uma trava) pede o override do kernel, que o mOS não tem: ENOTSUP. O Swift
 * Concurrency ignora o retorno; a tarefa roda com a QoS que já tinha. */
int dispatch_lock_override_start_with_debounce(volatile u32 *lock_addr, u32 expected_thread, unsigned qos) {
    (void)lock_addr; (void)expected_thread; (void)qos;
    return DSP_ENOTSUP;
}
int dispatch_lock_override_end(unsigned qos) { (void)qos; return DSP_ENOTSUP; }

/* ================================================================== E/S com funções */
void *dispatch_io_create_f(unsigned long type, int fd, void *queue, void *ctx, void (*cleanup)(void *, int)) {
    void *b = cleanup ? fn_block((void *)inv_err, (void *)cleanup, ctx) : 0;
    void *r = dispatch_io_create(type, fd, queue, b);
    if (b) _Block_release(b);
    return r;
}
void *dispatch_io_create_with_path_f(unsigned long type, const char *path, int oflag, unsigned mode, void *queue, void *ctx,
                                     void (*cleanup)(void *, int)) {
    void *b = cleanup ? fn_block((void *)inv_err, (void *)cleanup, ctx) : 0;
    void *r = dispatch_io_create_with_path(type, path, oflag, mode, queue, b);
    if (b) _Block_release(b);
    return r;
}
void *dispatch_io_create_with_io_f(unsigned long type, void *other, void *queue, void *ctx, void (*cleanup)(void *, int)) {
    void *b = cleanup ? fn_block((void *)inv_err, (void *)cleanup, ctx) : 0;
    void *r = dispatch_io_create_with_io(type, other, queue, b);
    if (b) _Block_release(b);
    return r;
}
void dispatch_io_read_f(void *ch, long long off, size_t n, void *q, void *ctx, void (*handler)(void *, _Bool, void *, int)) {
    if (!handler) return;
    void *b = fn_block((void *)inv_io, (void *)handler, ctx);
    dispatch_io_read(ch, off, n, q, b);
    _Block_release(b);
}
void dispatch_io_write_f(void *ch, long long off, void *data, void *q, void *ctx, void (*handler)(void *, _Bool, void *, int)) {
    if (!handler) return;
    void *b = fn_block((void *)inv_io, (void *)handler, ctx);
    dispatch_io_write(ch, off, data, q, b);
    _Block_release(b);
}
void dispatch_io_barrier_f(void *ch, void *ctx, dispatch_function_t barrier) {
    if (!barrier) return;
    void *b = fn_block((void *)inv_void, (void *)barrier, ctx);
    dispatch_io_barrier(ch, b);
    _Block_release(b);
}
void dispatch_read_f(int fd, size_t n, void *q, void *ctx, void (*handler)(void *, void *, int)) {
    if (!handler) return;
    void *b = fn_block((void *)inv_rw, (void *)handler, ctx);
    dispatch_read(fd, n, q, b);
    _Block_release(b);
}
void dispatch_write_f(int fd, void *data, void *q, void *ctx, void (*handler)(void *, void *, int)) {
    if (!handler) return;
    void *b = fn_block((void *)inv_rw, (void *)handler, ctx);
    dispatch_write(fd, data, q, b);
    _Block_release(b);
}

/* ================================================================== dados */
/* dispatch_data_create_f: o destrutor é uma função que recebe o buffer, ou um dos valores especiais
 * (DEFAULT = NULL, FREE/MUNMAP/NONE/VM_DEALLOCATE = 1..4, os mesmos do dispatch_data_create) */
void *dispatch_data_create_f(const void *buf, size_t n, void *queue, dispatch_function_t destructor) {
    if ((unsigned long)destructor <= 4) return dispatch_data_create(buf, n, queue, (void *)destructor);
    void *d = dispatch_data_create(buf, n, 0, 0);   /* cópia: o buffer não é mais lido depois daqui */
    dispatch_async_f(queue ? queue : dispatch_get_global_queue(0, 0), (void *)buf, destructor);
    return d;
}
/* buffer gravável dentro do objeto (zerado), válido até o objeto ser usado pela primeira vez */
const u8 *CFDataGetBytePtr(void *d);
void *dispatch_data_create_alloc(size_t size, void **buffer_ptr) {
    if (buffer_ptr) *buffer_ptr = 0;
    if (!size) return dispatch_data_create(0, 0, 0, 0);
    void *z = calloc(1, size);
    if (!z) return 0;
    void *d = dispatch_data_create(z, size, 0, (void *)1 /* DESTRUCTOR_FREE */);
    if (buffer_ptr && d && dispatch_data_get_size(d) == size) *buffer_ptr = (void *)CFDataGetBytePtr(d);
    return d;
}
/* os dados do mOS são sempre uma região contígua: o ponteiro dela */
static _Bool flat_cb(void *ctx, void *region, size_t off, const void *buf, size_t n) {
    (void)region; (void)off; (void)n;
    *(const void **)ctx = buf;
    return 0;
}
const void *dispatch_data_get_flattened_bytes_4libxpc(void *d) {
    const void *p = 0;
    if (d && dispatch_data_get_size(d)) dispatch_data_apply_f(d, &p, flat_cb);
    return p;
}
/* entrada de memória (porta) com uma cópia dos bytes; MACH_PORT_NULL se falhar */
typedef struct { const void *p; size_t n; } flat_t;
static _Bool flat2_cb(void *ctx, void *region, size_t off, const void *buf, size_t n) {
    (void)region; (void)off;
    ((flat_t *)ctx)->p = buf; ((flat_t *)ctx)->n = n;
    return 0;
}
#ifdef MOS_HOST_TEST
unsigned dispatch_data_make_memory_entry(void *d) { (void)d; return 0; }
#else
extern unsigned mach_task_self_;
int mach_make_memory_entry_64(unsigned task, u64 *size, u64 offset, int perm, unsigned *handle, unsigned parent);
int mach_vm_map(unsigned task, u64 *addr, u64 size, u64 mask, int flags, unsigned object, u64 offset, int copy, int cur, int max, unsigned inherit);
int mach_vm_deallocate(unsigned task, u64 addr, u64 size);
int mach_port_deallocate(unsigned task, unsigned name);
unsigned dispatch_data_make_memory_entry(void *d) {
    flat_t f = {0, 0};
    if (!d || !dispatch_data_get_size(d)) return 0;
    dispatch_data_apply_f(d, &f, flat2_cb);
    u64 size = f.n;
    unsigned port = 0;
    /* MAP_MEM_NAMED_CREATE | VM_PROT_READ|WRITE: objeto novo e zerado; mapeia, copia os bytes e solta o mapa */
    if (mach_make_memory_entry_64(mach_task_self_, &size, 0, 0x20000 | 3, &port, 0) != 0 || !port) return 0;
    u64 addr = 0;
    if (mach_vm_map(mach_task_self_, &addr, size, 0, 1 /* VM_FLAGS_ANYWHERE */, port, 0, 0, 3, 3, 1) != 0) {
        mach_port_deallocate(mach_task_self_, port);
        return 0;
    }
    memcpy((void *)(unsigned long)addr, f.p, f.n);
    mach_vm_deallocate(mach_task_self_, addr, size);
    return port;
}
#endif

/* ================================================================== fontes e utilidades */
/* as fontes de leitura/escrita do mOS são de nível (o monitor reavalia a condição): seguem armadas até o cancelamento */
_Bool _dispatch_source_will_reenable_kevent_4NW(void *ds) { return ds && !dispatch_source_testcancel(ds); }
/* espera quem enfileira terminar de publicar o ponteiro (filas MPSC): gira até *ptr deixar de ser NULL */
void *_dispatch_wait_for_enqueuer(void *volatile *ptr) {
    void *v;
    for (int spins = 0; !(v = *ptr); spins++) if (spins > 64) dp_yield();
    return v;
}

/* ================================================================== _os_object (object_private.h) */
/* layout da Apple: {isa, os_obj_ref_cnt, os_obj_xref_cnt}; contagens começam em 0 (= uma referência), -1 = morto;
 * INT_MAX = objeto global (não conta). xref são as referências de fora; quando elas acabam o objeto recebe
 * -_xref_dispose (ou solta a referência interna) e, quando as internas acabam, -_dispose (ou é liberado). */
typedef struct { void *isa; volatile int ref; volatile int xref; } oso_t;
#define OSO_GLOBAL 0x7fffffff
void *sel_registerName(const char *n);
void *object_getClass(void *o);
signed char class_respondsToSelector(void *cls, void *sel);
void *objc_msgSend(void *, void *, ...);
static __attribute__((noreturn)) void oso_crash(const char *what) {
    dp_write_err("BUG IN CLIENT OF LIBDISPATCH: ");
    dp_write_err(what);
    dp_write_err("\n");
    abort();
}
static int oso_send(void *o, const char *sel) {
    void *s = sel_registerName(sel);
    void *c = o ? object_getClass(o) : 0;
    if (!c || !class_respondsToSelector(c, s)) return 0;
    ((void (*)(void *, void *))objc_msgSend)(o, s);
    return 1;
}
void *_os_object_alloc_realized(const void *cls, size_t size) {
    if (size < sizeof(oso_t)) size = sizeof(oso_t);
    oso_t *o = calloc(1, size);
    if (!o) oso_crash("Out of memory allocating an OS object");
    o->isa = (void *)cls;
    return o;
}
void *_os_object_alloc(const void *cls, size_t size) { return _os_object_alloc_realized(cls ? cls : (const void *)OS_dispatch_object_c, size); }
void _os_object_dealloc(void *obj) {
    if (!obj) return;
    ((oso_t *)obj)->isa = (void *)0x200;            /* objeto morto: um uso depois disso cai num isa inválido */
    free(obj);
}
void *_os_object_retain_internal_n(void *obj, u16 n) {
    oso_t *o = obj;
    if (!o || o->ref == OSO_GLOBAL) return obj;
    int v = __sync_add_and_fetch(&o->ref, (int)n);
    if (v - (int)n < 0) oso_crash("Resurrection of an object");
    return obj;
}
void *_os_object_retain_internal(void *obj) { return _os_object_retain_internal_n(obj, 1); }
static void oso_dispose(oso_t *o) { if (!oso_send(o, "_dispose")) _os_object_dealloc(o); }
void _os_object_release_internal_n(void *obj, u16 n) {
    oso_t *o = obj;
    if (!o || o->ref == OSO_GLOBAL) return;
    int v = __sync_sub_and_fetch(&o->ref, (int)n);
    if (v >= 0) return;
    if (v < -1) oso_crash("Over-release of an object");
    oso_dispose(o);
}
void _os_object_release_internal(void *obj) { _os_object_release_internal_n(obj, 1); }
void *_os_object_retain(void *obj) {
    oso_t *o = obj;
    if (!o || o->xref == OSO_GLOBAL) return obj;
    if (__sync_fetch_and_add(&o->xref, 1) < 0) oso_crash("Resurrection of an object");
    return obj;
}
/* como o retain, mas um objeto cujas referências externas acabaram (-1) volta à vida com uma referência interna nova */
void *_os_object_retain_with_resurrect(void *obj) {
    oso_t *o = obj;
    if (!o || o->xref == OSO_GLOBAL) return obj;
    int was = __sync_fetch_and_add(&o->xref, 1);
    if (was < -1) oso_crash("Resurrection of an over-released object");
    if (was == -1) _os_object_retain_internal(o);
    return obj;
}
void _os_object_release(void *obj) {
    oso_t *o = obj;
    if (!o || o->xref == OSO_GLOBAL) return;
    int v = __sync_sub_and_fetch(&o->xref, 1);
    if (v >= 0) return;
    if (v < -1) oso_crash("Over-release of an object");
    if (!oso_send(o, "_xref_dispose")) _os_object_release_internal(o);
}
/* solta a última referência externa sem passar pelo -_xref_dispose */
void _os_object_release_without_xref_dispose(void *obj) {
    oso_t *o = obj;
    if (!o || o->xref == OSO_GLOBAL) return;
    int v = __sync_sub_and_fetch(&o->xref, 1);
    if (v >= 0) return;
    if (v < -1) oso_crash("Over-release of an object");
    _os_object_release_internal(o);
}

/* ================================================================== vouchers e atividades */
/* O kernel do mOS não tem vouchers (o mach_msg não carrega voucher) e não há firehose (logd). Cada função devolve o
 * que o libdispatch devolve quando o rastreio de atividades está desligado. Os ids de atividade são reais. */
static volatile u64 act_next;
/* firehose_activity_id_t: as flags da atividade nos 8 bits altos, um contador único nos outros */
u64 voucher_activity_id_allocate(u64 flags) {
    u64 n = __sync_add_and_fetch(&act_next, 1) & 0x00ffffffffffffffull;
    return ((flags & 0xffull) << 56) | n;
}
u64 voucher_get_activity_id(void *voucher, u64 *parent_id) {
    (void)voucher;                                   /* nenhum voucher carrega atividade */
    if (parent_id) *parent_id = 0;
    return 0;
}
u64 voucher_get_activity_id_and_creator(void *voucher, u64 *creator_pid, u64 *parent_id) {
    (void)voucher;
    if (creator_pid) *creator_pid = 0;
    if (parent_id) *parent_id = 0;
    return 0;
}
void *voucher_activity_create_with_data(u64 *trace_id, void *base, u64 flags, const void *pubdata, size_t publen) {
    (void)base; (void)flags; (void)pubdata; (void)publen;
    if (trace_id) *trace_id = 0;
    return 0;                                       /* VOUCHER_NULL */
}
void *voucher_activity_create_with_data_2(u64 *trace_id, void *base, u64 flags, const void *pubdata, size_t publen) {
    return voucher_activity_create_with_data(trace_id, base, flags, pubdata, publen);
}
void *voucher_activity_create_with_location(u64 *trace_id, u64 location, u64 flags) {
    (void)location; (void)flags;
    if (trace_id) *trace_id = 0;
    return 0;
}
/* sem firehose o ponto de rastreio não é gravado: id 0 */
u64 voucher_activity_trace(unsigned stream, u64 trace_id, u64 timestamp, const void *pubdata, size_t publen) {
    (void)stream; (void)trace_id; (void)timestamp; (void)pubdata; (void)publen;
    return 0;
}
u64 voucher_activity_trace_v(unsigned stream, u64 trace_id, u64 timestamp, const void *iov, size_t publen, size_t privlen) {
    (void)stream; (void)trace_id; (void)timestamp; (void)iov; (void)publen; (void)privlen;
    return 0;
}
u64 voucher_activity_trace_v_2(unsigned stream, u64 trace_id, u64 timestamp, const void *iov, size_t publen, size_t privlen, u32 flags) {
    (void)flags;
    return voucher_activity_trace_v(stream, trace_id, timestamp, iov, publen, privlen);
}
/* nada fica em buffer (nenhum ponto é gravado), então não há o que descarregar */
void voucher_activity_flush(unsigned stream) { (void)stream; }
void *voucher_activity_get_metadata_buffer(size_t *length) { if (length) *length = 0; return 0; }
void *voucher_activity_get_logging_preferences(size_t *length) { if (length) *length = 0; return 0; }
void *voucher_activity_get_logging_preferences_with_port(unsigned port, size_t *length) { (void)port; if (length) *length = 0; return 0; }
_Bool voucher_activity_should_send_strings(void) { return 0; }
/* os ganchos do libtrace ficam guardados; sem firehose nada os chama */
static const void *volatile act_hooks;
void voucher_activity_initialize_4libtrace(const void *hooks) { act_hooks = hooks; }
void *voucher_copy_with_persona_mach_voucher(unsigned persona_mach_voucher) { (void)persona_mach_voucher; return 0; }
void *voucher_copy_with_persona_mach_voucher_and_error(unsigned persona_mach_voucher, int *error) {
    (void)persona_mach_voucher;
    if (error) *error = DSP_ENOTSUP;
    return 0;
}
/* o kernel não põe voucher na mensagem (msgh_voucher_port é sempre 0) */
void *voucher_create_with_mach_msg(void *msg) { (void)msg; return 0; }
/* sem voucher de kernel com importância, não há contagem a baixar */
int voucher_decrement_importance_count4CF(void *voucher) { (void)voucher; return 0; }
/* personas (iOS): o mOS não tem; PERSONA_ID_NONE e sem informação */
unsigned voucher_get_current_persona(void) { return (unsigned)-1; }
int voucher_get_current_persona_originator_info(void *info) { (void)info; return -1; }
int voucher_get_current_persona_proximate_info(void *info) { (void)info; return -1; }
_Bool voucher_process_can_use_arbitrary_personas(void) { return 0; }
/* não existe voucher padrão a trocar: o processo não tem voucher adotado */
void voucher_replace_default_voucher(void) {}
int mach_voucher_persona_self(unsigned *persona_mach_voucher) {
    if (persona_mach_voucher) *persona_mach_voucher = 0;
    return 46;                                      /* KERN_NOT_SUPPORTED */
}
/* descrição de depuração de um voucher do kernel: o mOS não tem, então diz isso no buffer */
size_t voucher_kvoucher_debug(unsigned task, unsigned voucher, char *buf, size_t bufsiz, size_t offset, const char *prefix, size_t max_hex_data) {
    (void)task; (void)max_hex_data;
    if (!buf || offset >= bufsiz) return offset;
    int n = snprintf(buf + offset, bufsiz - offset, "%sMach voucher 0x%x: vouchers não existem no kernel do mOS\n", prefix ? prefix : "", voucher);
    if (n < 0) return offset;
    offset += (size_t)n;
    return offset < bufsiz ? offset : bufsiz - 1;
}
/* personas (iOS): sem personas no mOS, não há voucher de persona a criar */
int mach_voucher_persona_for_originator(unsigned persona_id, unsigned originator_voucher, u64 originator_unique_pid, unsigned *persona_mach_voucher) {
    (void)persona_id; (void)originator_voucher; (void)originator_unique_pid;
    if (persona_mach_voucher) *persona_mach_voucher = 0;
    return 46;                                      /* KERN_NOT_SUPPORTED */
}
