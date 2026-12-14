/*
 * mOS — libSystem: XPC (libxpc). O modelo de objetos inteiro e as conexões.
 *
 * Por quê (tools/machocheck.c, docs/compat-apps.md): VS Code, Cursor, Claude, Slack e Grok Bot importam ~50 funções
 * xpc_* (o Chromium e o Crashpad montam dicionários XPC e abrem conexões com serviços Mach) e o mOS não tinha
 * nenhuma; o checklist de compatibilidade (Mach IPC + XPC) também pede.
 *
 * O que é real:
 *  - objetos: null, bool, int64, uint64, double, date, data, string, uuid, array, dictionary, error; criar, ler,
 *    copiar (xpc_copy), comparar (xpc_equal), hash, descrição, apply com blocos, retain/release. São objetos ObjC
 *    da classe OS_xpc_object (como no macOS), então objc_retain/objc_release/ARC e o Swift funcionam neles.
 *  - os singletons XPC_BOOL_TRUE/FALSE e os erros XPC_ERROR_CONNECTION_INVALID/INTERRUPTED/TERMINATION_IMMINENT
 *    (dicionários com XPC_ERROR_KEY_DESCRIPTION), estáticos e imortais.
 *  - conexões: o ouvinte (XPC_CONNECTION_MACH_SERVICE_LISTENER) faz bootstrap_check_in e o cliente faz
 *    bootstrap_look_up. Se o serviço não existe, o comportamento de sempre se mantém: depois de resume o
 *    handler recebe XPC_ERROR_CONNECTION_INVALID uma vez, send_message_with_reply e o sync devolvem o mesmo
 *    singleton imortal, a barreira roda e o cancel não repete o evento. Se o look_up acha o serviço, os dois
 *    lados trocam dicionários XPC por mach_msg (formato próprio do mOS: os dois extremos são esta libxpc).
 *    Conexão anônima, sem nome, continua inválida. Serviços vêm do launchd (userland/init.c, docs/servicos.md):
 *    sob demanda, e os XPC services do bundle (Contents/XPCServices) são registrados nele na hora (LC_SUBMIT).
 *    Se o serviço morre, o cliente recebe INTERRUPTED e o próximo envio reconecta; o par de um cliente morto, INVALID.
 *  - xpc_main, com XPC_SERVICE_NAME no ambiente (ou o CFBundleIdentifier), faz check_in desse nome e fica à espera.
 *    xpc_dictionary_set_mach_send guarda o nome da porta. No mesmo processo, copy devolve esse nome
 *    (não cria outro direito). No fio, o tipo 13 vai junto de um descritor COPY_SEND: o kernel
 *    entrega um direito de envio com o nome do processo que recebe. Sem descritor, o número do outro
 *    espaço de nomes não é uma porta.
 *  - xpc_pipe_* fala o fio desta lib (não o binário da libxpc da Apple): routine manda o dicionário
 *    e espera a resposta num send-once; receive + routine_reply fecham o lado do servidor.
 *  - xpc_set_event_stream_handler guarda o bloco e o chama. xpc_event_stream_post entrega aqui e,
 *    se outro processo fez check_in do stream, manda por Mach. Não há o launchd de eventos da Apple.
 *  - NSXPCConnection (amarrado no construtor, por cima destas conexões Mach) faz proxy remoto:
 *    o seletor e os argumentos atravessam o processo e o objeto exportado responde. Sem AF_UNIX.
 *  - cx_xpc_peer_* (xpctransport.h) leva bytes entre pids pelo mesmo bootstrap. A Interface liga
 *    ready/call/send/listen em axtransport.h. Este arquivo não chama cx_ax_transport_bind.
 * A entrega usa dispatch_async_f na fila da conexão (a libdispatch do mOS ainda roda na hora, na thread de quem
 * chama: dispatch.c).
 */
#include "foundation.h"
#include "libc.h"

typedef unsigned char Boolean;
char *strdup(const char *s);
int strncmp(const char *a, const char *b, size_t n);
void *realloc(void *p, size_t n);
void *calloc(size_t a, size_t b);
cx_class_t *objc_allocateClassPair(cx_class_t *super, const char *name, u64 extra);
void objc_registerClassPair(cx_class_t *c);
BOOL class_addIvar(cx_class_t *c, const char *name, u64 size, u8 align, const char *types);
BOOL class_addMethod(cx_class_t *c, SEL s, IMP imp, const char *types);
IMP class_getMethodImplementation(cx_class_t *c, SEL s);
id class_createInstance(cx_class_t *c, u64 extra);
id objc_retain(id o);
void objc_release(id o);
void _Block_release(const void *b);
void *dispatch_get_global_queue(long priority, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
int gettimeofday(mac_tv_t *tv, void *tz);
int sched_yield(void);

typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
#define CALL_BLOCK1(b, a) ((void (*)(void *, void *))((blk_t *)(b))->invoke)((b), (a))

/* ---------------------------------------------------------------- tipos (XPC_TYPE_* = &_xpc_type_*) */
struct _xpc_type_s { const char *name; };
typedef const struct _xpc_type_s *xpc_type_t;
#define T(n) const struct _xpc_type_s _xpc_type_##n = { #n };
T(connection) T(endpoint) T(null) T(bool) T(int64) T(uint64) T(double) T(date) T(data) T(string) T(uuid) T(fd)
T(shmem) T(array) T(dictionary) T(error) T(activity) T(mach_send) T(mach_recv) T(rich_error) T(session)
T(base) T(bundle) T(file_transfer) T(mach_send_once) T(pipe) T(pointer) T(serializer) T(service) T(service_instance)
T(string_cache)
#undef T
/* tipos internos desta lib (o macOS também não exporta o descritor de listener, peer_requirement e transação) */
static const struct _xpc_type_s x_type_listener = { "listener" };
static const struct _xpc_type_s x_type_peer_req = { "peer_requirement" };
static const struct _xpc_type_s x_type_transaction = { "transaction" };
static const struct _xpc_type_s x_type_event_publisher = { "event_publisher" };
/* tabela dos descritores de tipo (a libxpc da Apple exporta a sua tabela de vtables com esse nome) */
const struct _xpc_type_s *const _xpc_vtables[] = {
    &_xpc_type_base, &_xpc_type_connection, &_xpc_type_endpoint, &_xpc_type_null, &_xpc_type_bool, &_xpc_type_int64,
    &_xpc_type_uint64, &_xpc_type_double, &_xpc_type_date, &_xpc_type_data, &_xpc_type_string, &_xpc_type_uuid,
    &_xpc_type_fd, &_xpc_type_shmem, &_xpc_type_array, &_xpc_type_dictionary, &_xpc_type_error, &_xpc_type_activity,
    &_xpc_type_mach_send, &_xpc_type_mach_recv, &_xpc_type_mach_send_once, &_xpc_type_pointer, &_xpc_type_pipe,
    &_xpc_type_bundle, &_xpc_type_service, &_xpc_type_service_instance, &_xpc_type_serializer,
    &_xpc_type_file_transfer, &_xpc_type_string_cache, &_xpc_type_rich_error, &_xpc_type_session, 0
};

typedef struct xo xo_t;
typedef struct {
    char *name;
    void *queue;
    void *handler;                       /* bloco de eventos (_Block_copy) */
    void *context;
    void (*finalizer)(void *);
    void (*service)(void *);             /* xpc_main: função C chamada a cada cliente novo */
    u64 flags;
    u32 recv, send;                      /* porta de recepção e direito de envio do par */
    u32 inbound_reply;                   /* id da resposta que o próximo send_message deve carregar */
    u32 next_id;
    u32 sync_id;
    int resumed, invalid_sent, canceled, live;
    int is_peer;                         /* lado do servidor (criada pelo ouvinte para um cliente) */
    volatile int interrupted;            /* o serviço morreu: o próximo envio reconecta (launchd o reinicia) */
    int peer_pid;
    volatile int sync_done;
    volatile int sync_wait;               /* send_message_with_reply_sync esperando a resposta */
    volatile int lk;
    void *sync_reply;
    struct { u32 id; void *block; void *queue; } pend[4];
    xo_t *early[4];                      /* mensagem que chegou antes do handler ser instalado */
    u32 early_id[4];
    /* propriedades da SPI (xpc_connection_set_*): guardadas e devolvidas pelos getters correspondentes */
    u8 instance[16];                     /* xpc_connection_set_instance / oneshot_instance */
    int has_instance, legacy, non_launching, privileged, logging, bs_type, term_imminent;
    unsigned target_uid, target_session_uid;
    int qos_floor, qos_fallback;
    char *invalid_reason;                /* xpc_connection_copy_invalidation_reason */
    xo_t *bootstrap;                     /* xpc_connection_set_bootstrap (dicionário entregue ao serviço) */
    xo_t *peer_req;                      /* requisito do par (guardado: o mOS não assina código, ver abaixo) */
    void (*handler_f)(xo_t *, void *);   /* _xpc_connection_set_event_handler_f */
} xconn_t;
typedef struct xsess xsess_t;
typedef struct xlis xlis_t;
typedef struct xact xact_t;
struct xo {
    cx_class_t *isa;
    xpc_type_t type;
    union {
        i64 i;
        u64 u;
        double d;
        Boolean b;
        struct { u8 *p; size_t n; } data;
        struct { char *s; size_t n; } str;
        u8 uuid[16];
        struct { xo_t **v; size_t n, cap; } arr;
        struct { char **k; xo_t **v; size_t n, cap; } dict;
        xconn_t *conn;
        int fd;
        struct { u32 port, prot; u64 len, msize; } shm;   /* xpc_shmem: entrada de memória Mach (direito de envio) */
        /* rich_error, transação, peer_requirement, string sem cópia: s/n sobrepõem str (aux = flags) */
        struct { char *s; size_t n; xo_t *sub; u64 aux; } x;
        xsess_t *sess;
        xlis_t *lis;
        xact_t *act;
        void *ptr;
    } u;
};
#define XSTR_NOFREE 1                    /* u.x.aux de uma string: xpc_string_create_no_copy (o buffer é de quem chamou) */
typedef xo_t *xpc_object_t;
typedef xo_t *xpc_connection_t;

/* ---------------------------------------------------------------- a classe e os singletons */
static cx_class_t *xcls;
static IMP nsobject_dealloc;
static void xo_free_contents(xo_t *o);
static id xo_description(id self, SEL c);

static void xo_dealloc(id self, SEL c) {
    xo_free_contents((xo_t *)self);
    if (nsobject_dealloc) ((void (*)(id, SEL))nsobject_dealloc)(self, c);
}
static cx_class_t *xclass(void) {
    if (xcls) return xcls;
    cx_class_t *ns = cx_class_named("NSObject");
    nsobject_dealloc = ns ? class_getMethodImplementation(ns, sel_registerName("dealloc")) : 0;
    cx_class_t *k = objc_allocateClassPair(ns, "OS_xpc_object", 0);
    if (!k) k = cx_class_named("OS_xpc_object");
    class_addIvar(k, "_xpc", sizeof(xo_t) - 8, 3, "?");
    class_addMethod(k, sel_registerName("dealloc"), (IMP)xo_dealloc, "v@:");
    class_addMethod(k, sel_registerName("description"), (IMP)xo_description, "@@:");
    class_addMethod(k, sel_registerName("debugDescription"), (IMP)xo_description, "@@:");
    objc_registerClassPair(k);
    xcls = k;
    return k;
}
static xo_t *xnew(xpc_type_t t) {
    xo_t *o = (xo_t *)class_createInstance(xclass(), 0);
    if (!o) return 0;
    memset((u8 *)o + 8, 0, sizeof *o - 8);
    o->type = t;
    return o;
}

/* estáticos (sem cabeçalho do runtime: objc_retain/release não mexem neles, são imortais). O isa é posto na
 * primeira chamada a qualquer função xpc_ (fix_statics). */
xo_t _xpc_bool_true = { 0, &_xpc_type_bool, { .b = 1 } };
xo_t _xpc_bool_false = { 0, &_xpc_type_bool, { .b = 0 } };
static xo_t x_null = { 0, &_xpc_type_null, { 0 } };
const char *const _xpc_error_key_description = "XPCErrorDescription";
const char *const _xpc_event_key_name = "XPCEventName";
#define ERRSTR(var, text) static xo_t var = { 0, &_xpc_type_string, { .str = { (char *)text, sizeof text - 1 } } }
ERRSTR(es_invalid, "Connection invalid");
ERRSTR(es_interrupted, "Connection interrupted");
ERRSTR(es_imminent, "Process will terminate imminently");
ERRSTR(es_peer_cs, "Peer Forbidden");
static char *ek[] = { (char *)"XPCErrorDescription" };
static xo_t *ev_invalid[] = { &es_invalid }, *ev_interrupted[] = { &es_interrupted }, *ev_imminent[] = { &es_imminent };
static xo_t *ev_peer_cs[] = { &es_peer_cs };
#define ERRDICT(var, vals) xo_t var = { 0, &_xpc_type_error, { .dict = { ek, vals, 1, 1 } } }
ERRDICT(_xpc_error_connection_invalid, ev_invalid);
ERRDICT(_xpc_error_connection_interrupted, ev_interrupted);
ERRDICT(_xpc_error_termination_imminent, ev_imminent);
ERRDICT(_xpc_error_peer_code_signing_requirement, ev_peer_cs);
#define XPC_ERROR_CONNECTION_INVALID (&_xpc_error_connection_invalid)
/* XPC_ACTIVITY_CHECK_IN: o dicionário especial (vazio, imortal) que pede ao sistema os critérios já registrados */
static xo_t x_activity_check_in = { 0, &_xpc_type_dictionary, { 0 } };
xo_t *const XPC_ACTIVITY_CHECK_IN = &x_activity_check_in;

static int statics_ok;
static void fix_statics(void) {
    if (statics_ok) return;
    cx_class_t *k = xclass();
    xo_t *all[] = { &_xpc_bool_true, &_xpc_bool_false, &x_null, &es_invalid, &es_interrupted, &es_imminent, &es_peer_cs,
                    &_xpc_error_connection_invalid, &_xpc_error_connection_interrupted, &_xpc_error_termination_imminent,
                    &_xpc_error_peer_code_signing_requirement, &x_activity_check_in };
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) all[i]->isa = k;
    statics_ok = 1;
}
static int is_static(const xo_t *o) {
    return o == &_xpc_bool_true || o == &_xpc_bool_false || o == &x_null || o == &es_invalid || o == &es_interrupted ||
           o == &es_imminent || o == &es_peer_cs || o == &_xpc_error_connection_invalid ||
           o == &_xpc_error_connection_interrupted || o == &_xpc_error_termination_imminent ||
           o == &_xpc_error_peer_code_signing_requirement || o == &x_activity_check_in;
}

static void xmeta_forget(xo_t *d);
static void xsess_free(xo_t *o);
static void xlis_free(xo_t *o);
static void xact_free(xo_t *o);
static void xtrans_free(xo_t *o);
static void xpub_free(xo_t *o);
static void xbundle_free(xo_t *o);
static void xft_free(xo_t *o);
extern unsigned mach_task_self_;
int mach_port_deallocate(unsigned task, unsigned name);
static void xo_free_contents(xo_t *o) {
    if (!o || is_static(o)) return;
    if (o->type == &_xpc_type_data) free(o->u.data.p);
    else if (o->type == &_xpc_type_string) { if (!(o->u.x.aux & XSTR_NOFREE)) free(o->u.str.s); }
    else if (o->type == &_xpc_type_fd) { if (o->u.fd >= 0) close(o->u.fd); }   /* o objeto é dono da cópia (dup) do descritor */
    else if (o->type == &_xpc_type_shmem) { if (o->u.shm.port) mach_port_deallocate(mach_task_self_, o->u.shm.port); }
    else if (o->type == &_xpc_type_bundle) xbundle_free(o);
    else if (o->type == &_xpc_type_file_transfer) xft_free(o);
    else if (o->type == &_xpc_type_rich_error || o->type == &x_type_peer_req) {
        free(o->u.x.s);
        if (o->u.x.sub) objc_release((id)o->u.x.sub);
    } else if (o->type == &x_type_transaction) xtrans_free(o);
    else if (o->type == &_xpc_type_session) xsess_free(o);
    else if (o->type == &x_type_listener) xlis_free(o);
    else if (o->type == &_xpc_type_activity) xact_free(o);
    else if (o->type == &x_type_event_publisher) xpub_free(o);
    else if (o->type == &_xpc_type_array || o->type == &_xpc_type_string_cache) {
        for (size_t i = 0; i < o->u.arr.n; i++) objc_release((id)o->u.arr.v[i]);
        free(o->u.arr.v);
    } else if (o->type == &_xpc_type_dictionary || o->type == &_xpc_type_error) {
        xmeta_forget(o);
        for (size_t i = 0; i < o->u.dict.n; i++) { free(o->u.dict.k[i]); objc_release((id)o->u.dict.v[i]); }
        free(o->u.dict.k); free(o->u.dict.v);
    } else if (o->type == &_xpc_type_endpoint) free(o->u.str.s);
    else if (o->type == &_xpc_type_connection && o->u.conn) {
        xconn_t *c = o->u.conn;
        if (c->finalizer && c->context) c->finalizer(c->context);
        if (c->handler) _Block_release(c->handler);
        if (c->bootstrap) objc_release((id)c->bootstrap);
        if (c->peer_req) objc_release((id)c->peer_req);
        free(c->invalid_reason);
        free(c->name);
        free(c);
    }
    memset(&o->u, 0, sizeof o->u);
}

/* ---------------------------------------------------------------- genéricos */
xpc_object_t xpc_retain(xpc_object_t o) { if (o) objc_retain((id)o); return o; }
void xpc_release(xpc_object_t o) { if (o) objc_release((id)o); }
xpc_type_t xpc_get_type(xpc_object_t o) { fix_statics(); return o ? o->type : 0; }
const char *xpc_type_get_name(xpc_type_t t) { return t ? t->name : "<null>"; }

xpc_object_t xpc_null_create(void) { fix_statics(); return &x_null; }
xpc_object_t xpc_bool_create(Boolean v) { fix_statics(); return v ? &_xpc_bool_true : &_xpc_bool_false; }
Boolean xpc_bool_get_value(xpc_object_t o) { return o && o->type == &_xpc_type_bool ? o->u.b : 0; }
#define NUM(name, field, ctype, tname)                                                                       \
    xpc_object_t xpc_##name##_create(ctype v) { fix_statics(); xo_t *o = xnew(&_xpc_type_##tname); if (o) o->u.field = v; return o; } \
    ctype xpc_##name##_get_value(xpc_object_t o) { return o && o->type == &_xpc_type_##tname ? o->u.field : 0; }
NUM(int64, i, i64, int64)
NUM(uint64, u, u64, uint64)
NUM(double, d, double, double)
NUM(date, i, i64, date)
#undef NUM
xpc_object_t xpc_date_create_from_current(void) {
    mac_tv_t tv;
    gettimeofday(&tv, 0);
    return xpc_date_create((i64)tv.sec * 1000000000LL + (i64)tv.usec * 1000);
}
xpc_object_t xpc_data_create(const void *p, size_t n) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_data);
    if (!o) return 0;
    o->u.data.p = malloc(n ? n : 1);
    if (n && p) memcpy(o->u.data.p, p, n);
    o->u.data.n = n;
    return o;
}
xpc_object_t xpc_data_create_with_dispatch_data(void *dd) { (void)dd; return xpc_data_create(0, 0); }
size_t xpc_data_get_length(xpc_object_t o) { return o && o->type == &_xpc_type_data ? o->u.data.n : 0; }
const void *xpc_data_get_bytes_ptr(xpc_object_t o) { return o && o->type == &_xpc_type_data ? o->u.data.p : 0; }
size_t xpc_data_get_bytes(xpc_object_t o, void *buf, size_t off, size_t len) {
    if (!o || o->type != &_xpc_type_data || off >= o->u.data.n) return 0;
    size_t k = o->u.data.n - off < len ? o->u.data.n - off : len;
    memcpy(buf, o->u.data.p + off, k);
    return k;
}
static xo_t *str_new(const char *s, size_t n) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_string);
    if (!o) return 0;
    o->u.str.s = malloc(n + 1);
    memcpy(o->u.str.s, s, n);
    o->u.str.s[n] = 0;
    o->u.str.n = n;
    return o;
}
xpc_object_t xpc_string_create(const char *s) { return s ? str_new(s, strlen(s)) : 0; }
xpc_object_t xpc_string_create_with_format(const char *fmt, ...) {
    char *out = 0;
    va_list ap;
    va_start(ap, fmt);
    int n = vasprintf(&out, fmt, ap);
    va_end(ap);
    xo_t *o = n >= 0 && out ? str_new(out, (size_t)n) : 0;
    free(out);
    return o;
}
size_t xpc_string_get_length(xpc_object_t o) { return o && o->type == &_xpc_type_string ? o->u.str.n : 0; }
const char *xpc_string_get_string_ptr(xpc_object_t o) { return o && o->type == &_xpc_type_string ? o->u.str.s : 0; }
xpc_object_t xpc_uuid_create(const u8 *uuid) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_uuid);
    if (o && uuid) memcpy(o->u.uuid, uuid, 16);
    return o;
}
const u8 *xpc_uuid_get_bytes(xpc_object_t o) { return o && o->type == &_xpc_type_uuid ? o->u.uuid : 0; }
int dup(int fd);
xpc_object_t xpc_fd_create(int fd) {
    fix_statics();
    int d = dup(fd);
    if (d < 0) return 0;
    xo_t *o = xnew(&_xpc_type_fd);
    if (o) o->u.fd = d;
    return o;
}
int xpc_fd_dup(xpc_object_t o) { return o && o->type == &_xpc_type_fd ? dup(o->u.fd) : -1; }

/* ---- memória compartilhada (xpc_shmem_*). Como no macOS, o objeto guarda uma entrada de memória Mach feita
 * sobre a região do chamador (mmap MAP_SHARED): mach_make_memory_entry_64 com o endereço, sem MAP_MEM_NAMED_CREATE,
 * pega as MESMAS páginas (o kernel do mOS faz isso em machipc.c, MACH_VM_MAKE_ENTRY). xpc_shmem_map mapeia a entrada
 * num endereço novo com mach_vm_map: quem escreve num lado vê no outro. No fio a entrada vai num descritor de porta
 * (xp_collect_ports), então o processo que recebe mapeia a mesma memória. A versão readonly cria a entrada só com
 * VM_PROT_READ: o mach_vm_map com escrita é recusado pelo kernel (KERN_INVALID_RIGHT). */
int mach_make_memory_entry_64(unsigned task, u64 *size, u64 offset, int perm, unsigned *handle, unsigned parent);
int mach_vm_map(unsigned task, u64 *addr, u64 size, u64 mask, int flags, unsigned object, u64 offset, int copy,
                int cur, int max, unsigned inherit);
#define XSHM_VM_SHARE 0x400000          /* MAP_MEM_VM_SHARE: compartilhar as páginas já mapeadas, não copiar */
static xo_t *shm_wrap(unsigned port, u32 prot, u64 len, u64 msize) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_shmem);
    if (!o) return 0;
    o->u.shm.port = port;
    o->u.shm.prot = prot;
    o->u.shm.len = len;
    o->u.shm.msize = msize;
    return o;
}
static xo_t *shm_create(void *region, size_t len, u32 prot) {
    fix_statics();
    if (!region || !len) return 0;
    u64 size = len;
    unsigned port = 0;
    if (mach_make_memory_entry_64(mach_task_self_, &size, (u64)(uintptr_t)region, (int)(prot | XSHM_VM_SHARE), &port, 0) != 0 || !port)
        return 0;
    xo_t *o = shm_wrap(port, prot, len, size);   /* size volta arredondado para páginas */
    if (!o) mach_port_deallocate(mach_task_self_, port);
    return o;
}
xpc_object_t xpc_shmem_create(void *region, size_t len) { return shm_create(region, len, 3 /* VM_PROT_READ|WRITE */); }
xpc_object_t xpc_shmem_create_readonly(void *region, size_t len) { return shm_create(region, len, 1 /* VM_PROT_READ */); }
size_t xpc_shmem_map(xpc_object_t o, void **region) {
    if (!o || o->type != &_xpc_type_shmem || !region || !o->u.shm.port || !o->u.shm.msize) return 0;
    u64 addr = 0;
    int prot = (int)o->u.shm.prot;
    if (mach_vm_map(mach_task_self_, &addr, o->u.shm.msize, 0, 1 /* VM_FLAGS_ANYWHERE */, o->u.shm.port, 0, 0, prot, prot,
                    2 /* VM_INHERIT_NONE */) != 0 || !addr)
        return 0;
    *region = (void *)(uintptr_t)addr;
    return (size_t)o->u.shm.msize;                /* múltiplo da página, como o macOS documenta */
}
size_t xpc_shmem_get_length(xpc_object_t o) { return o && o->type == &_xpc_type_shmem ? (size_t)o->u.shm.len : 0; }
/* SPI: a porta da entrada (sem referência nova; o objeto continua dono) */
unsigned _xpc_shmem_get_mach_port(xpc_object_t o) { return o && o->type == &_xpc_type_shmem ? o->u.shm.port : 0; }

/* ---------------------------------------------------------------- array */
static void arr_push(xo_t *a, xo_t *v) {
    if (a->u.arr.n == a->u.arr.cap) {
        size_t cap = a->u.arr.cap ? a->u.arr.cap * 2 : 8;
        a->u.arr.v = realloc(a->u.arr.v, cap * sizeof(xo_t *));
        a->u.arr.cap = cap;
    }
    a->u.arr.v[a->u.arr.n++] = (xo_t *)objc_retain((id)v);
}
xpc_object_t xpc_array_create(xpc_object_t const *objs, size_t n) {
    fix_statics();
    xo_t *a = xnew(&_xpc_type_array);
    for (size_t i = 0; a && objs && i < n; i++) if (objs[i]) arr_push(a, objs[i]);
    return a;
}
xpc_object_t xpc_array_create_empty(void) { return xpc_array_create(0, 0); }
#define IS_ARR(a) ((a) && (a)->type == &_xpc_type_array)
size_t xpc_array_get_count(xpc_object_t a) { return IS_ARR(a) ? a->u.arr.n : 0; }
xpc_object_t xpc_array_get_value(xpc_object_t a, size_t i) { return IS_ARR(a) && i < a->u.arr.n ? a->u.arr.v[i] : 0; }
void xpc_array_append_value(xpc_object_t a, xpc_object_t v) { if (IS_ARR(a) && v) arr_push(a, v); }
#define XPC_ARRAY_APPEND ((size_t)-1)
void xpc_array_set_value(xpc_object_t a, size_t i, xpc_object_t v) {
    if (!IS_ARR(a) || !v) return;
    if (i == XPC_ARRAY_APPEND || i == a->u.arr.n) { arr_push(a, v); return; }
    if (i >= a->u.arr.n) return;
    objc_retain((id)v);
    objc_release((id)a->u.arr.v[i]);
    a->u.arr.v[i] = v;
}
Boolean xpc_array_apply(xpc_object_t a, void *block) {
    if (!IS_ARR(a) || !block) return 1;
    for (size_t i = 0; i < a->u.arr.n; i++)
        if (!((Boolean (*)(void *, size_t, xo_t *))((blk_t *)block)->invoke)(block, i, a->u.arr.v[i])) return 0;
    return 1;
}
#define ARR_GET(name, ctype, getter)                                                                          \
    ctype xpc_array_get_##name(xpc_object_t a, size_t i) { return getter(xpc_array_get_value(a, i)); }
#define ARR_SET(name, ctype, maker)                                                                           \
    void xpc_array_set_##name(xpc_object_t a, size_t i, ctype v) { xo_t *o = maker(v); xpc_array_set_value(a, i, o); xpc_release(o); }
ARR_GET(bool, Boolean, xpc_bool_get_value) ARR_SET(bool, Boolean, xpc_bool_create)
ARR_GET(int64, i64, xpc_int64_get_value) ARR_SET(int64, i64, xpc_int64_create)
ARR_GET(uint64, u64, xpc_uint64_get_value) ARR_SET(uint64, u64, xpc_uint64_create)
ARR_GET(double, double, xpc_double_get_value) ARR_SET(double, double, xpc_double_create)
ARR_GET(date, i64, xpc_date_get_value) ARR_SET(date, i64, xpc_date_create)
ARR_GET(string, const char *, xpc_string_get_string_ptr) ARR_SET(string, const char *, xpc_string_create)
ARR_GET(uuid, const u8 *, xpc_uuid_get_bytes) ARR_SET(uuid, const u8 *, xpc_uuid_create)
const void *xpc_array_get_data(xpc_object_t a, size_t i, size_t *len) {
    xo_t *o = xpc_array_get_value(a, i);
    if (len) *len = xpc_data_get_length(o);
    return xpc_data_get_bytes_ptr(o);
}
void xpc_array_set_data(xpc_object_t a, size_t i, const void *p, size_t n) { xo_t *o = xpc_data_create(p, n); xpc_array_set_value(a, i, o); xpc_release(o); }
xpc_object_t xpc_array_get_array(xpc_object_t a, size_t i) { xo_t *o = xpc_array_get_value(a, i); return IS_ARR(o) ? o : 0; }
xpc_object_t xpc_array_get_dictionary(xpc_object_t a, size_t i) { xo_t *o = xpc_array_get_value(a, i); return o && o->type == &_xpc_type_dictionary ? o : 0; }

/* ---------------------------------------------------------------- dicionário */
#define IS_DICT(d) ((d) && ((d)->type == &_xpc_type_dictionary || (d)->type == &_xpc_type_error))
static long dict_find(xo_t *d, const char *k) {
    for (size_t i = 0; i < d->u.dict.n; i++) if (!strcmp(d->u.dict.k[i], k)) return (long)i;
    return -1;
}
xpc_object_t xpc_dictionary_create(const char *const *keys, xpc_object_t const *vals, size_t n);
void xpc_dictionary_set_value(xpc_object_t d, const char *k, xpc_object_t v) {
    if (!IS_DICT(d) || !k || is_static(d)) return;
    long i = dict_find(d, k);
    if (!v) {                                         /* valor NULL apaga a chave */
        if (i < 0) return;
        free(d->u.dict.k[i]);
        objc_release((id)d->u.dict.v[i]);
        d->u.dict.n--;
        for (size_t j = (size_t)i; j < d->u.dict.n; j++) { d->u.dict.k[j] = d->u.dict.k[j + 1]; d->u.dict.v[j] = d->u.dict.v[j + 1]; }
        return;
    }
    objc_retain((id)v);
    if (i >= 0) { objc_release((id)d->u.dict.v[i]); d->u.dict.v[i] = v; return; }
    if (d->u.dict.n == d->u.dict.cap) {
        size_t cap = d->u.dict.cap ? d->u.dict.cap * 2 : 8;
        d->u.dict.k = realloc(d->u.dict.k, cap * sizeof(char *));
        d->u.dict.v = realloc(d->u.dict.v, cap * sizeof(xo_t *));
        d->u.dict.cap = cap;
    }
    d->u.dict.k[d->u.dict.n] = strdup(k);
    d->u.dict.v[d->u.dict.n++] = v;
}
xpc_object_t xpc_dictionary_create(const char *const *keys, xpc_object_t const *vals, size_t n) {
    fix_statics();
    xo_t *d = xnew(&_xpc_type_dictionary);
    for (size_t i = 0; d && keys && vals && i < n; i++) xpc_dictionary_set_value(d, keys[i], vals[i]);
    return d;
}
xpc_object_t xpc_dictionary_create_empty(void) { return xpc_dictionary_create(0, 0, 0); }
xpc_object_t xpc_dictionary_get_value(xpc_object_t d, const char *k) {
    fix_statics();
    if (!IS_DICT(d) || !k) return 0;
    long i = dict_find(d, k);
    return i < 0 ? 0 : d->u.dict.v[i];
}
size_t xpc_dictionary_get_count(xpc_object_t d) { return IS_DICT(d) ? d->u.dict.n : 0; }
Boolean xpc_dictionary_apply(xpc_object_t d, void *block) {
    if (!IS_DICT(d) || !block) return 1;
    for (size_t i = 0; i < d->u.dict.n; i++)
        if (!((Boolean (*)(void *, const char *, xo_t *))((blk_t *)block)->invoke)(block, d->u.dict.k[i], d->u.dict.v[i])) return 0;
    return 1;
}
#define DICT_GET(name, ctype, getter)                                                                         \
    ctype xpc_dictionary_get_##name(xpc_object_t d, const char *k) { return getter(xpc_dictionary_get_value(d, k)); }
#define DICT_SET(name, ctype, maker)                                                                          \
    void xpc_dictionary_set_##name(xpc_object_t d, const char *k, ctype v) { xo_t *o = maker(v); xpc_dictionary_set_value(d, k, o); xpc_release(o); }
DICT_GET(bool, Boolean, xpc_bool_get_value) DICT_SET(bool, Boolean, xpc_bool_create)
DICT_GET(int64, i64, xpc_int64_get_value) DICT_SET(int64, i64, xpc_int64_create)
DICT_GET(uint64, u64, xpc_uint64_get_value) DICT_SET(uint64, u64, xpc_uint64_create)
DICT_GET(double, double, xpc_double_get_value) DICT_SET(double, double, xpc_double_create)
DICT_GET(date, i64, xpc_date_get_value) DICT_SET(date, i64, xpc_date_create)
DICT_GET(string, const char *, xpc_string_get_string_ptr) DICT_SET(string, const char *, xpc_string_create)
DICT_GET(uuid, const u8 *, xpc_uuid_get_bytes) DICT_SET(uuid, const u8 *, xpc_uuid_create)
const void *xpc_dictionary_get_data(xpc_object_t d, const char *k, size_t *len) {
    xo_t *o = xpc_dictionary_get_value(d, k);
    if (len) *len = xpc_data_get_length(o);
    return xpc_data_get_bytes_ptr(o);
}
void xpc_dictionary_set_data(xpc_object_t d, const char *k, const void *p, size_t n) { xo_t *o = xpc_data_create(p, n); xpc_dictionary_set_value(d, k, o); xpc_release(o); }
void xpc_dictionary_set_fd(xpc_object_t d, const char *k, int fd) { xo_t *o = xpc_fd_create(fd); if (o) { xpc_dictionary_set_value(d, k, o); xpc_release(o); } }
int xpc_dictionary_dup_fd(xpc_object_t d, const char *k) { return xpc_fd_dup(xpc_dictionary_get_value(d, k)); }
xpc_object_t xpc_dictionary_get_dictionary(xpc_object_t d, const char *k) { xo_t *o = xpc_dictionary_get_value(d, k); return o && o->type == &_xpc_type_dictionary ? o : 0; }
xpc_object_t xpc_dictionary_get_array(xpc_object_t d, const char *k) { xo_t *o = xpc_dictionary_get_value(d, k); return IS_ARR(o) ? o : 0; }
/* Direito de envio Mach dentro do dicionário. O nome é copiado, não movido: set não dá
 * deallocate no remetente e copy não cria um direito novo. No fio, o tipo 13 leva o u32. */
xpc_object_t xpc_mach_send_create(unsigned port) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_mach_send);
    if (o) o->u.u = port;
    return o;
}
unsigned xpc_dictionary_copy_mach_send(xpc_object_t d, const char *k) {
    xo_t *o = xpc_dictionary_get_value(d, k);
    return o && o->type == &_xpc_type_mach_send ? (unsigned)o->u.u : 0;
}
void xpc_dictionary_set_mach_send(xpc_object_t d, const char *k, unsigned port) {
    xo_t *o = xpc_mach_send_create(port);
    if (!o) return;
    xpc_dictionary_set_value(d, k, o);
    xpc_release(o);
}
/* mensagem recebida que pede resposta -> conexão que a enviou (create_reply / get_remote_connection).
 * Mensagem montada aqui não entra na tabela, e create_reply devolve NULL, como no teste. */
static struct { xo_t *dict; xo_t *conn; } xpc_remote[16];
static int xpc_remote_i;
static void xpc_note_remote(xo_t *dict, xo_t *conn) {
    if (!dict || !conn || dict->type != &_xpc_type_dictionary) return;
    for (int i = 0; i < 16; i++)
        if (xpc_remote[i].dict == dict) { xpc_remote[i].conn = conn; return; }
    int i = xpc_remote_i++ & 15;
    xpc_remote[i].dict = dict;
    xpc_remote[i].conn = conn;
}
static void xpc_forget_remote(xo_t *dict) {
    for (int i = 0; i < 16; i++)
        if (xpc_remote[i].dict == dict) xpc_remote[i].dict = 0;
}
static xo_t *xpc_remote_conn(xo_t *dict) {
    if (!dict) return 0;
    for (int i = 0; i < 16; i++)
        if (xpc_remote[i].dict == dict) return xpc_remote[i].conn;
    return 0;
}
/* metadados de uma mensagem recebida (ou de uma resposta criada a partir dela): o id de resposta que o envio deve
 * levar, o pid de quem mandou e a conexão. Vive enquanto o dicionário vive (xo_free_contents chama xmeta_forget),
 * então a resposta pode sair depois do handler (xpc_dictionary_handoff_reply, send_reply). */
#define XMETA_N 32
static struct { xo_t *dict; xo_t *conn; u32 rid; int pid; } xmeta[XMETA_N];
static volatile int xmeta_lk;
static void xmeta_lock(void) { while (__sync_lock_test_and_set(&xmeta_lk, 1)) sched_yield(); }
static void xmeta_unlock(void) { __sync_lock_release(&xmeta_lk); }
/* a entrada retém a conexão (a resposta pode sair depois que o handler voltou); o release fica fora da trava,
 * porque liberar a conexão pode liberar dicionários e voltar a xmeta_forget */
static void xmeta_note(xo_t *d, xo_t *conn, u32 rid, int pid) {
    if (!d || d->type != &_xpc_type_dictionary || is_static(d)) return;
    xo_t *drop = 0;
    if (conn) objc_retain((id)conn);
    xmeta_lock();
    int free_i = -1;
    for (int i = 0; i < XMETA_N; i++) {
        if (xmeta[i].dict == d) { free_i = i; break; }
        if (!xmeta[i].dict && free_i < 0) free_i = i;
    }
    if (free_i < 0) free_i = (int)(((u64)d >> 4) % XMETA_N);   /* tabela cheia: troca uma entrada */
    if (xmeta[free_i].dict != d) {
        drop = xmeta[free_i].conn;
        memset(&xmeta[free_i], 0, sizeof xmeta[free_i]);
    }
    xmeta[free_i].dict = d;
    if (conn) {
        if (xmeta[free_i].conn && xmeta[free_i].conn != conn && !drop) drop = xmeta[free_i].conn;
        else if (xmeta[free_i].conn == conn) objc_release((id)conn);   /* já retida por esta entrada */
        xmeta[free_i].conn = conn;
    }
    xmeta[free_i].rid = rid;
    if (pid) xmeta[free_i].pid = pid;
    xmeta_unlock();
    if (drop) objc_release((id)drop);
}
static int xmeta_get(xo_t *d, xo_t **conn, u32 *rid, int *pid) {
    if (!d) return 0;
    xmeta_lock();
    for (int i = 0; i < XMETA_N; i++)
        if (xmeta[i].dict == d) {
            if (conn) *conn = xmeta[i].conn;
            if (rid) *rid = xmeta[i].rid;
            if (pid) *pid = xmeta[i].pid;
            xmeta_unlock();
            return 1;
        }
    xmeta_unlock();
    return 0;
}
static void xmeta_forget(xo_t *d) {
    if (!d) return;
    xo_t *drop = 0;
    xmeta_lock();
    for (int i = 0; i < XMETA_N; i++)
        if (xmeta[i].dict == d) { drop = xmeta[i].conn; memset(&xmeta[i], 0, sizeof xmeta[i]); break; }
    xmeta_unlock();
    if (drop) objc_release((id)drop);
}
/* resposta de xpc_pipe_receive: o send-once que o kernel pôs no header fica associado ao dicionário
 * (ou ao que create_reply devolve) até xpc_pipe_routine_reply. */
static struct { xo_t *dict; unsigned port; } pipe_replies[8];
static void pipe_note(xo_t *dict, unsigned port) {
    if (!dict || !port) return;
    for (int i = 0; i < 8; i++)
        if (pipe_replies[i].dict == dict) { pipe_replies[i].port = port; return; }
    for (int i = 0; i < 8; i++)
        if (!pipe_replies[i].dict) { pipe_replies[i].dict = dict; pipe_replies[i].port = port; return; }
    pipe_replies[0].dict = dict;
    pipe_replies[0].port = port;
}
static unsigned pipe_peek(xo_t *dict) {
    if (!dict) return 0;
    for (int i = 0; i < 8; i++)
        if (pipe_replies[i].dict == dict) return pipe_replies[i].port;
    return 0;
}
static unsigned pipe_take(xo_t *dict) {
    if (!dict) return 0;
    for (int i = 0; i < 8; i++)
        if (pipe_replies[i].dict == dict) {
            unsigned p = pipe_replies[i].port;
            pipe_replies[i].dict = 0;
            pipe_replies[i].port = 0;
            return p;
        }
    return 0;
}
xpc_object_t xpc_dictionary_create_reply(xpc_object_t original) {
    unsigned p = pipe_peek(original);
    if (p) {
        xo_t *r = xpc_dictionary_create(0, 0, 0);
        if (!r) return 0;
        pipe_take(original);
        pipe_note(r, p);
        return r;
    }
    xo_t *conn = xpc_remote_conn(original);
    u32 rid = 0;
    int pid = 0;
    xo_t *mconn = 0;
    if (xmeta_get(original, &mconn, &rid, &pid) && !conn) conn = mconn;
    if (!conn) return 0;
    xo_t *r = xpc_dictionary_create(0, 0, 0);
    /* a resposta leva o id de quem perguntou: xpc_connection_send_message (ou send_reply) acha aqui mesmo depois
     * que o handler voltou */
    if (r && rid) xmeta_note(r, conn, rid, pid);
    return r;
}
xpc_connection_t xpc_dictionary_get_remote_connection(xpc_object_t d) { return xpc_remote_conn(d); }

/* ---------------------------------------------------------------- cópia, igualdade, hash, descrição */
xpc_object_t xpc_copy(xpc_object_t o) {
    fix_statics();
    if (!o) return 0;
    if (is_static(o) || o->type == &_xpc_type_connection || o->type == &_xpc_type_endpoint) return xpc_retain(o);
    /* objetos com estado próprio (sessão, ouvinte, atividade, transação, erro rico, requisito, bundle, cache de
     * strings, transferência, publicador): imutáveis para quem copia, a cópia é o mesmo objeto */
    if (o->type == &_xpc_type_session || o->type == &x_type_listener || o->type == &_xpc_type_activity ||
        o->type == &x_type_transaction || o->type == &_xpc_type_rich_error || o->type == &x_type_peer_req ||
        o->type == &_xpc_type_bundle || o->type == &_xpc_type_string_cache || o->type == &_xpc_type_file_transfer ||
        o->type == &x_type_event_publisher || o->type == &_xpc_type_shmem)
        return xpc_retain(o);
    if (o->type == &_xpc_type_data) return xpc_data_create(o->u.data.p, o->u.data.n);
    if (o->type == &_xpc_type_string) return str_new(o->u.str.s, o->u.str.n);
    if (o->type == &_xpc_type_fd) return xpc_fd_create(o->u.fd);
    if (o->type == &_xpc_type_array) {
        xo_t *a = xpc_array_create(0, 0);
        for (size_t i = 0; i < o->u.arr.n; i++) { xo_t *c = xpc_copy(o->u.arr.v[i]); arr_push(a, c); xpc_release(c); }
        return a;
    }
    if (IS_DICT(o)) {
        xo_t *d = xpc_dictionary_create(0, 0, 0);
        for (size_t i = 0; i < o->u.dict.n; i++) { xo_t *c = xpc_copy(o->u.dict.v[i]); xpc_dictionary_set_value(d, o->u.dict.k[i], c); xpc_release(c); }
        return d;
    }
    xo_t *n = xnew(o->type);
    if (n) n->u = o->u;
    return n;
}
Boolean xpc_equal(xpc_object_t a, xpc_object_t b) {
    if (a == b) return 1;
    if (!a || !b || a->type != b->type) return 0;
    xpc_type_t t = a->type;
    if (t == &_xpc_type_int64 || t == &_xpc_type_date) return a->u.i == b->u.i;
    if (t == &_xpc_type_uint64 || t == &_xpc_type_mach_send) return a->u.u == b->u.u;
    if (t == &_xpc_type_double) return a->u.d == b->u.d;
    if (t == &_xpc_type_bool) return a->u.b == b->u.b;
    if (t == &_xpc_type_null) return 1;
    if (t == &_xpc_type_shmem) return a->u.shm.port == b->u.shm.port && a->u.shm.prot == b->u.shm.prot;
    if (t == &_xpc_type_uuid) return !memcmp(a->u.uuid, b->u.uuid, 16);
    if (t == &_xpc_type_data) return a->u.data.n == b->u.data.n && !memcmp(a->u.data.p, b->u.data.p, a->u.data.n);
    if (t == &_xpc_type_string) return a->u.str.n == b->u.str.n && !memcmp(a->u.str.s, b->u.str.s, a->u.str.n);
    if (t == &_xpc_type_array) {
        if (a->u.arr.n != b->u.arr.n) return 0;
        for (size_t i = 0; i < a->u.arr.n; i++) if (!xpc_equal(a->u.arr.v[i], b->u.arr.v[i])) return 0;
        return 1;
    }
    if (IS_DICT(a)) {
        if (a->u.dict.n != b->u.dict.n) return 0;
        for (size_t i = 0; i < a->u.dict.n; i++) if (!xpc_equal(a->u.dict.v[i], xpc_dictionary_get_value(b, a->u.dict.k[i]))) return 0;
        return 1;
    }
    return 0;
}
static size_t fnv(const void *p, size_t n, size_t h) {
    const u8 *b = p;
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ULL;
    return h;
}
size_t xpc_hash(xpc_object_t o) {
    if (!o) return 0;
    size_t h = fnv(&o->type, sizeof o->type, 1469598103934665603ULL);
    xpc_type_t t = o->type;
    if (t == &_xpc_type_data) return fnv(o->u.data.p, o->u.data.n, h);
    if (t == &_xpc_type_string) return fnv(o->u.str.s, o->u.str.n, h);
    if (t == &_xpc_type_array) { for (size_t i = 0; i < o->u.arr.n; i++) h = h * 31 + xpc_hash(o->u.arr.v[i]); return h; }
    if (IS_DICT(o)) { for (size_t i = 0; i < o->u.dict.n; i++) h += fnv(o->u.dict.k[i], strlen(o->u.dict.k[i]), 0) ^ xpc_hash(o->u.dict.v[i]); return h; }
    if (t == &_xpc_type_connection || t == &_xpc_type_endpoint) return (size_t)o;
    return fnv(&o->u, 16, h);
}

typedef struct { char *p; size_t n, cap; } sb_t;
static void sb_put(sb_t *s, const char *t, size_t n) {
    if (s->n + n + 1 > s->cap) {
        size_t cap = (s->n + n + 1) * 2;
        s->p = realloc(s->p, cap);
        s->cap = cap;
    }
    memcpy(s->p + s->n, t, n);
    s->n += n;
    s->p[s->n] = 0;
}
static void sb_str(sb_t *s, const char *t) { sb_put(s, t, strlen(t)); }
static void sb_fmt(sb_t *s, const char *fmt, ...) {
    char b[96];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n > 0) sb_put(s, b, (size_t)n < sizeof b ? (size_t)n : sizeof b - 1);
}
static void describe(sb_t *s, xo_t *o, int depth) {
    if (!o) { sb_str(s, "<null>"); return; }
    xpc_type_t t = o->type;
    if (t == &_xpc_type_null) sb_str(s, "<null>");
    else if (t == &_xpc_type_bool) sb_str(s, o->u.b ? "<bool: true>" : "<bool: false>");
    else if (t == &_xpc_type_int64) sb_fmt(s, "<int64: %lld>", (long long)o->u.i);
    else if (t == &_xpc_type_uint64) sb_fmt(s, "<uint64: %llu>", (unsigned long long)o->u.u);
    else if (t == &_xpc_type_double) sb_fmt(s, "<double: %g>", o->u.d);
    else if (t == &_xpc_type_date) sb_fmt(s, "<date: %lld>", (long long)o->u.i);
    else if (t == &_xpc_type_data) sb_fmt(s, "<data: { length = %zu bytes }>", o->u.data.n);
    else if (t == &_xpc_type_string) { sb_str(s, "<string: \""); sb_put(s, o->u.str.s, o->u.str.n); sb_str(s, "\">"); }
    else if (t == &_xpc_type_uuid) {
        sb_str(s, "<uuid: ");
        for (int i = 0; i < 16; i++) { sb_fmt(s, "%02X", o->u.uuid[i]); if (i == 3 || i == 5 || i == 7 || i == 9) sb_str(s, "-"); }
        sb_str(s, ">");
    } else if (t == &_xpc_type_array || IS_DICT(o)) {
        int arr = t == &_xpc_type_array;
        size_t n = arr ? o->u.arr.n : o->u.dict.n;
        sb_fmt(s, "<%s: { count = %zu, contents =\n", t == &_xpc_type_error ? "error" : arr ? "array" : "dictionary", n);
        for (size_t i = 0; i < n; i++) {
            for (int d = 0; d <= depth; d++) sb_str(s, "\t");
            if (arr) sb_fmt(s, "%zu: ", i);
            else { sb_str(s, "\""); sb_str(s, o->u.dict.k[i]); sb_str(s, "\" => "); }
            describe(s, arr ? o->u.arr.v[i] : o->u.dict.v[i], depth + 1);
            sb_str(s, "\n");
        }
        for (int d = 0; d < depth; d++) sb_str(s, "\t");
        sb_str(s, "}>");
    } else if (t == &_xpc_type_connection)
        sb_fmt(s, "<connection: { name = %s }>", o->u.conn && o->u.conn->name ? o->u.conn->name : "(anonymous)");
    else if (t == &_xpc_type_endpoint) { sb_str(s, "<endpoint: { name = "); sb_str(s, o->u.str.s ? o->u.str.s : "(anonymous)"); sb_str(s, " }>"); }
    else if (t == &_xpc_type_rich_error || t == &x_type_transaction) {
        sb_str(s, t == &x_type_transaction ? "<transaction: " : "<rich error: ");
        sb_str(s, o->u.x.s ? o->u.x.s : "");
        sb_str(s, ">");
    } else if (t == &_xpc_type_mach_send || t == &_xpc_type_mach_recv || t == &_xpc_type_mach_send_once)
        sb_fmt(s, "<%s: { name = 0x%x }>", t->name, (unsigned)o->u.u);
    else if (t == &_xpc_type_fd) sb_fmt(s, "<fd: %d>", o->u.fd);
    else if (t == &_xpc_type_shmem)
        sb_fmt(s, "<shmem: { length = %llu, %s }>", (unsigned long long)o->u.shm.len, o->u.shm.prot & 2 ? "read-write" : "read-only");
    else if (t == &_xpc_type_pointer) sb_fmt(s, "<pointer: %p>", o->u.ptr);
    else sb_fmt(s, "<%s>", t ? t->name : "?");
}
char *xpc_copy_description(xpc_object_t o) {
    sb_t s = { 0, 0, 0 };
    describe(&s, o, 0);
    return s.p ? s.p : strdup("");
}
static id xo_description(id self, SEL c) {
    (void)c;
    char *d = xpc_copy_description((xo_t *)self);
    id r = cx_str(d);
    free(d);
    return r;
}

/* ---------------------------------------------------------------- conexões */
#define IS_CONN(c) ((c) && (c)->type == &_xpc_type_connection && (c)->u.conn)
#define XPC_LISTENER 1u                 /* XPC_CONNECTION_MACH_SERVICE_LISTENER */
#define XP_COPY_SEND 19
#define XP_MAKE_SEND 20
#define XP_COMPLEX 0x80000000u
#define XP_HELLO 1
#define XP_WELCOME 2
#define XP_DATA 3
#define XP_MAGIC 0x58504331u
extern unsigned bootstrap_port;
int bootstrap_check_in(unsigned bp, const char *name, unsigned *port);
int bootstrap_look_up(unsigned bp, const char *name, unsigned *port);
int mach_port_allocate(unsigned task, int right, unsigned *name);
int mach_port_deallocate(unsigned task, unsigned name);
int mach_msg(void *msg, int option, unsigned send_size, unsigned rcv_size, unsigned rcv_name, unsigned timeout, unsigned notify);
int pthread_create(unsigned long *t, const void *attr, void *(*fn)(void *), void *arg);
int sched_yield(void);

static void w32p(u8 *b, u32 o, u32 v) { b[o] = (u8)v; b[o + 1] = (u8)(v >> 8); b[o + 2] = (u8)(v >> 16); b[o + 3] = (u8)(v >> 24); }
static u32 r32p(const u8 *b, u32 o) { return (u32)b[o] | (u32)b[o + 1] << 8 | (u32)b[o + 2] << 16 | (u32)b[o + 3] << 24; }
static int trailer_pid(const u8 *msg) {
    u32 body = (r32p(msg, 4) + 3u) & ~3u;
    return (int)r32p(msg, body + 40);          /* audit_token.val[5], com MACH_RCV_TRAILER_ELEMENTS(3) */
}
#define XPC_ERROR_CONNECTION_INTERRUPTED (&_xpc_error_connection_interrupted)
static void xp_fail_pending(xo_t *c, xo_t *err);
static void xp_watch_dead(unsigned send, unsigned recv);
static int port_alloc(unsigned *out) {
    *out = 0;
    return mach_port_allocate(0x103u, 1, out) == 0 && *out ? 0 : -1;
}

static xo_t *conn_new(const char *name, void *queue, u64 flags) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_connection);
    if (!o) return 0;
    o->u.conn = calloc(1, sizeof(xconn_t));
    if (!o->u.conn) { objc_release((id)o); return 0; }
    o->u.conn->name = name ? strdup(name) : 0;
    o->u.conn->queue = queue;
    o->u.conn->flags = flags;
    return o;
}
xpc_connection_t xpc_connection_create(const char *name, void *queue) { return conn_new(name, queue, 0); }
xpc_connection_t xpc_connection_create_mach_service(const char *name, void *queue, u64 flags) { return conn_new(name, queue, flags); }
xpc_connection_t xpc_connection_create_from_endpoint(xpc_object_t ep) {
    const char *name = (ep && ep->type == &_xpc_type_endpoint) ? ep->u.str.s : 0;
    return conn_new(name, 0, 0);
}
xpc_object_t xpc_endpoint_create(xpc_connection_t c) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_endpoint);
    if (o && IS_CONN(c) && c->u.conn->name) {
        o->u.str.s = strdup(c->u.conn->name);
        o->u.str.n = strlen(o->u.str.s);
    }
    return o;
}
static void xp_flush(xo_t *c);
void xpc_connection_set_event_handler(xpc_connection_t c, void *block) {
    if (!IS_CONN(c)) return;
    if (c->u.conn->handler) _Block_release(c->u.conn->handler);
    c->u.conn->handler = block ? _Block_copy(block) : 0;
    if (c->u.conn->handler) xp_flush(c);
}
void xpc_connection_set_target_queue(xpc_connection_t c, void *q) { if (IS_CONN(c)) c->u.conn->queue = q; }
void xpc_connection_set_context(xpc_connection_t c, void *ctx) { if (IS_CONN(c)) c->u.conn->context = ctx; }
void *xpc_connection_get_context(xpc_connection_t c) { return IS_CONN(c) ? c->u.conn->context : 0; }
void xpc_connection_set_finalizer_f(xpc_connection_t c, void (*fn)(void *)) { if (IS_CONN(c)) c->u.conn->finalizer = fn; }
const char *xpc_connection_get_name(xpc_connection_t c) { return IS_CONN(c) ? c->u.conn->name : 0; }
int xpc_connection_get_pid(xpc_connection_t c) { return IS_CONN(c) ? c->u.conn->peer_pid : 0; }
unsigned xpc_connection_get_euid(xpc_connection_t c) { return IS_CONN(c) && c->u.conn->live ? 501u : 0; }
unsigned xpc_connection_get_egid(xpc_connection_t c) { return IS_CONN(c) && c->u.conn->live ? 20u : 0; }
int xpc_connection_get_asid(xpc_connection_t c) { (void)c; return 0; }
void xpc_connection_get_audit_token(xpc_connection_t c, void *tok) {
    if (!tok) return;
    u32 *v = tok;
    memset(v, 0, 32);
    v[0] = v[1] = 501;
    v[2] = v[3] = 20;
    if (IS_CONN(c)) v[5] = (u32)c->u.conn->peer_pid;   /* audit_token_to_pid lê val[5] */
    v[7] = 1;
}
int xpc_connection_set_peer_code_signing_requirement(xpc_connection_t c, const char *req) { (void)c; (void)req; return 0; }

static void *conn_queue(xconn_t *c) { return c->queue ? c->queue : dispatch_get_global_queue(0, 0); }

typedef struct { xo_t *conn; void *block; xo_t *arg; int release_arg; } deliver_t;
static void deliver_fn(void *p) {
    deliver_t *d = p;
    if (d->block) CALL_BLOCK1(d->block, d->arg);
    if (d->arg) xpc_forget_remote(d->arg);
    if (d->release_arg && d->arg) objc_release((id)d->arg);
    if (d->block) _Block_release(d->block);
    objc_release((id)d->conn);
    free(d);
}
static void deliver(xo_t *c, void *block, xo_t *arg, int copy_block, int release_arg, void *queue) {
    if (!block) {
        if (release_arg && arg) objc_release((id)arg);
        return;
    }
    deliver_t *d = malloc(sizeof *d);
    if (!d) {
        if (release_arg && arg) objc_release((id)arg);
        return;
    }
    d->conn = (xo_t *)objc_retain((id)c);
    d->block = copy_block ? _Block_copy(block) : block;
    d->arg = arg;
    d->release_arg = release_arg;
    dispatch_async_f(queue ? queue : conn_queue(c->u.conn), d, deliver_fn);
}
/* serviço ausente, ou a porta morreu: o handler fica sabendo uma vez só, com o singleton imortal */
static void conn_invalidate(xo_t *c) {
    xconn_t *k = c->u.conn;
    k->live = 0;
    if (k->invalid_sent) return;
    k->invalid_sent = 1;
    if (!k->invalid_reason)                    /* xpc_connection_copy_invalidation_reason */
        k->invalid_reason = strdup(k->canceled ? "Connection was cancelled by the client"
                                   : !k->name ? "Anonymous connection without a listener"
                                   : "Service not found in the bootstrap namespace, or the peer went away");
    k->sync_done = 1;
    if (k->handler) deliver(c, k->handler, XPC_ERROR_CONNECTION_INVALID, 1, 0, 0);
}

/* ---- serialização própria (os dois lados são esta libxpc; não é o fio da libxpc da Apple) */
typedef struct { u8 *p; u32 n, cap; int err; } xpbuf_t;
static void xp_put(xpbuf_t *b, const void *s, u32 n) {
    if (b->err) return;
    if (b->n + n > b->cap) {
        u32 c = b->cap ? b->cap * 2 : 64;
        while (c < b->n + n) c *= 2;
        if (c > 32 * 1024) { b->err = 1; return; }
        u8 *np = realloc(b->p, c);
        if (!np) { b->err = 1; return; }
        b->p = np;
        b->cap = c;
    }
    if (n && s) memcpy(b->p + b->n, s, n);
    b->n += n;
}
static void xp_u8(xpbuf_t *b, u8 v) { xp_put(b, &v, 1); }
static void xp_u32(xpbuf_t *b, u32 v) { u8 d[4] = { (u8)v, (u8)(v >> 8), (u8)(v >> 16), (u8)(v >> 24) }; xp_put(b, d, 4); }
static void xp_u64(xpbuf_t *b, u64 v) { xp_u32(b, (u32)v); xp_u32(b, (u32)(v >> 32)); }
static void xp_enc(xpbuf_t *b, xo_t *o, int depth);
static void xp_enc(xpbuf_t *b, xo_t *o, int depth) {
    if (b->err) return;
    if (!o || depth > 16) { xp_u8(b, 1); return; }
    xpc_type_t t = o->type;
    if (t == &_xpc_type_null) xp_u8(b, 1);
    else if (t == &_xpc_type_bool) { xp_u8(b, 2); xp_u8(b, o->u.b ? 1 : 0); }
    else if (t == &_xpc_type_int64) { xp_u8(b, 3); xp_u64(b, (u64)o->u.i); }
    else if (t == &_xpc_type_uint64) { xp_u8(b, 4); xp_u64(b, o->u.u); }
    else if (t == &_xpc_type_double) { u64 bits; memcpy(&bits, &o->u.d, 8); xp_u8(b, 5); xp_u64(b, bits); }
    else if (t == &_xpc_type_date) { xp_u8(b, 6); xp_u64(b, (u64)o->u.i); }
    else if (t == &_xpc_type_string) { xp_u8(b, 7); xp_u32(b, (u32)o->u.str.n); xp_put(b, o->u.str.s, (u32)o->u.str.n); }
    else if (t == &_xpc_type_data) { xp_u8(b, 8); xp_u32(b, (u32)o->u.data.n); xp_put(b, o->u.data.p, (u32)o->u.data.n); }
    else if (t == &_xpc_type_uuid) { xp_u8(b, 9); xp_put(b, o->u.uuid, 16); }
    else if (t == &_xpc_type_array) {
        xp_u8(b, 10);
        xp_u32(b, (u32)o->u.arr.n);
        for (size_t i = 0; i < o->u.arr.n; i++) xp_enc(b, o->u.arr.v[i], depth + 1);
    } else if (t == &_xpc_type_dictionary) {
        xp_u8(b, 11);
        xp_u32(b, (u32)o->u.dict.n);
        for (size_t i = 0; i < o->u.dict.n; i++) {
            u32 kn = (u32)strlen(o->u.dict.k[i]);
            xp_u32(b, kn);
            xp_put(b, o->u.dict.k[i], kn);
            xp_enc(b, o->u.dict.v[i], depth + 1);
        }
    } else if (t == &_xpc_type_mach_send) { xp_u8(b, 13); xp_u32(b, (u32)o->u.u); }
    else if (t == &_xpc_type_shmem) {
        /* a porta da entrada vai no descritor (xp_collect_ports); aqui, tamanhos e proteção */
        xp_u8(b, 15);
        xp_u64(b, o->u.shm.len);
        xp_u64(b, o->u.shm.msize);
        xp_u8(b, (u8)o->u.shm.prot);
    } else if (t == &_xpc_type_fd) xp_u8(b, 16);   /* o descritor vai como fileport no descritor de porta */
    else if ((t == &_xpc_type_endpoint && o->u.str.s) || (t == &_xpc_type_connection && o->u.conn && o->u.conn->name)) {
        /* endpoint (ou conexão com nome) vai como o nome do serviço: do outro lado vira um endpoint, e
         * xpc_connection_create_from_endpoint / xpc_dictionary_create_connection abrem a conexão por ele */
        const char *nm = t == &_xpc_type_endpoint ? o->u.str.s : o->u.conn->name;
        u32 kn = (u32)strlen(nm);
        xp_u8(b, 14);
        xp_u32(b, kn);
        xp_put(b, nm, kn);
    }
    else if (t == &_xpc_type_error) {
        const char *s = xpc_dictionary_get_string(o, "XPCErrorDescription");
        u32 kn = s ? (u32)strlen(s) : 0;
        xp_u8(b, 12);
        xp_u32(b, kn);
        if (kn) xp_put(b, s, kn);
    } else xp_u8(b, 1);
}
typedef struct { const u8 *p; u32 n, i; int err; } xprd_t;
static u8 xp_r8(xprd_t *r) { if (r->i >= r->n) { r->err = 1; return 0; } return r->p[r->i++]; }
static u32 xp_r32(xprd_t *r) {
    if (r->i + 4 > r->n) { r->err = 1; return 0; }
    u32 v = (u32)r->p[r->i] | (u32)r->p[r->i + 1] << 8 | (u32)r->p[r->i + 2] << 16 | (u32)r->p[r->i + 3] << 24;
    r->i += 4;
    return v;
}
static u64 xp_r64(xprd_t *r) { u64 lo = xp_r32(r); return lo | (u64)xp_r32(r) << 32; }
static char *xp_rstr(xprd_t *r, u32 n) {
    if (r->err || r->i + n > r->n || n > 1024 * 1024) { r->err = 1; return 0; }
    char *s = malloc(n + 1);
    if (!s) { r->err = 1; return 0; }
    if (n) memcpy(s, r->p + r->i, n);
    s[n] = 0;
    r->i += n;
    return s;
}
static xo_t *xp_err_singleton(const char *s) {
    if (!s) return 0;
    if (!strcmp(s, "Connection invalid")) return &_xpc_error_connection_invalid;
    if (!strcmp(s, "Connection interrupted")) return &_xpc_error_connection_interrupted;
    if (!strcmp(s, "Process will terminate imminently")) return &_xpc_error_termination_imminent;
    return 0;
}
static xo_t *xp_dec(xprd_t *r, int depth) {
    if (r->err || depth > 16) { r->err = 1; return 0; }
    switch (xp_r8(r)) {
    case 1: return xpc_null_create();
    case 2: return xpc_bool_create(xp_r8(r));
    case 3: return xpc_int64_create((i64)xp_r64(r));
    case 4: return xpc_uint64_create(xp_r64(r));
    case 5: { u64 bits = xp_r64(r); double d; memcpy(&d, &bits, 8); return r->err ? 0 : xpc_double_create(d); }
    case 6: return xpc_date_create((i64)xp_r64(r));
    case 7: { u32 n = xp_r32(r); char *s = xp_rstr(r, n); xo_t *o = s ? xpc_string_create(s) : 0; free(s); return o; }
    case 8: { u32 n = xp_r32(r); if (r->err || r->i + n > r->n) { r->err = 1; return 0; } xo_t *o = xpc_data_create(r->p + r->i, n); r->i += n; return o; }
    case 9: { if (r->i + 16 > r->n) { r->err = 1; return 0; } xo_t *o = xpc_uuid_create(r->p + r->i); r->i += 16; return o; }
    case 10: {
        u32 n = xp_r32(r);
        if (r->err || n > 100000) { r->err = 1; return 0; }
        xo_t *a = xpc_array_create(0, 0);
        for (u32 i = 0; i < n; i++) {
            xo_t *v = xp_dec(r, depth + 1);
            if (!v) { xpc_release(a); return 0; }
            xpc_array_append_value(a, v);
            xpc_release(v);
        }
        return a;
    }
    case 11: {
        u32 n = xp_r32(r);
        if (r->err || n > 100000) { r->err = 1; return 0; }
        xo_t *d = xpc_dictionary_create(0, 0, 0);
        for (u32 i = 0; i < n; i++) {
            u32 kn = xp_r32(r);
            char *key = xp_rstr(r, kn);
            xo_t *v = xp_dec(r, depth + 1);
            if (!key || !v) { free(key); xpc_release(v); xpc_release(d); return 0; }
            xpc_dictionary_set_value(d, key, v);
            free(key);
            xpc_release(v);
        }
        return d;
    }
    case 12: { u32 n = xp_r32(r); char *s = xp_rstr(r, n); xo_t *e = xp_err_singleton(s); free(s); return e ? e : xpc_null_create(); }
    case 13: return xpc_mach_send_create(xp_r32(r));
    case 15: {
        u64 len = xp_r64(r), msize = xp_r64(r);
        u8 prot = xp_r8(r);
        if (r->err) return 0;
        return shm_wrap(0, prot & 3, len, msize);   /* a porta chega no descritor (xp_apply_ports) */
    }
    case 16: {
        xo_t *f = xnew(&_xpc_type_fd);           /* -1 até o xp_apply_ports trocar o fileport por um descritor */
        if (f) f->u.fd = -1;
        return f;
    }
    case 14: {
        u32 n = xp_r32(r);
        char *nm = xp_rstr(r, n);
        if (!nm) return 0;
        xo_t *ep = xnew(&_xpc_type_endpoint);
        if (!ep) { free(nm); return 0; }
        ep->u.str.s = nm;
        ep->u.str.n = n;
        return ep;
    }
    default: r->err = 1; return 0;
    }
}

static void xp_lock(xconn_t *k) { while (__sync_lock_test_and_set(&k->lk, 1)) sched_yield(); }
static void xp_unlock(xconn_t *k) { __sync_lock_release(&k->lk); }
static int xp_pend_add(xconn_t *k, u32 id, void *block, void *queue) {
    xp_lock(k);
    int ok = 0;
    for (int i = 0; i < 4; i++)
        if (!k->pend[i].id) {
            k->pend[i].id = id;
            k->pend[i].block = _Block_copy(block);
            k->pend[i].queue = queue;
            ok = 1;
            break;
        }
    xp_unlock(k);
    return ok;
}
static void *xp_pend_take(xconn_t *k, u32 id, void **queue) {
    xp_lock(k);
    void *b = 0;
    for (int i = 0; i < 4; i++)
        if (k->pend[i].id == id) {
            b = k->pend[i].block;
            if (queue) *queue = k->pend[i].queue;
            k->pend[i].id = 0;
            k->pend[i].block = 0;
            break;
        }
    xp_unlock(k);
    return b;
}
#define XP_PIPE 4
#define XP_PIPE_REPLY 5
#define XP_MAX_PORTS 8
/* percorre na mesma ordem do xp_enc: o descritor i corresponde ao i-ésimo mach_send, shmem ou fd. Um fd vira um
 * fileport (fileport_makeport, como a libxpc do macOS faz): a porta é temporária e quem envia a solta depois do
 * mach_msg (bit em *tmp); quem recebe faz fileport_makefd e solta a porta. */
int fileport_makeport(int fd, unsigned *port);
int fileport_makefd(unsigned port);
static void xp_collect_ports(xo_t *o, unsigned *ports, int *n, int depth, u32 *tmp) {
    if (!o || depth > 16 || *n >= XP_MAX_PORTS) return;
    if (o->type == &_xpc_type_mach_send) { ports[(*n)++] = (unsigned)o->u.u; return; }
    if (o->type == &_xpc_type_shmem) { ports[(*n)++] = o->u.shm.port; return; }
    if (o->type == &_xpc_type_fd) {
        unsigned fp = 0;
        if (o->u.fd < 0 || fileport_makeport(o->u.fd, &fp) != 0) fp = 0;   /* sem fileport: chega como fd -1 */
        if (fp && tmp) *tmp |= 1u << *n;
        ports[(*n)++] = fp;
        return;
    }
    if (o->type == &_xpc_type_array)
        for (size_t i = 0; i < o->u.arr.n; i++) xp_collect_ports(o->u.arr.v[i], ports, n, depth + 1, tmp);
    else if (o->type == &_xpc_type_dictionary)
        for (size_t i = 0; i < o->u.dict.n; i++) xp_collect_ports(o->u.dict.v[i], ports, n, depth + 1, tmp);
}
static void xp_apply_ports(xo_t *o, const unsigned *ports, int nports, int *i, int depth) {
    if (!o || depth > 16 || *i >= nports) return;
    if (o->type == &_xpc_type_mach_send) { o->u.u = ports[(*i)++]; return; }
    if (o->type == &_xpc_type_shmem) { o->u.shm.port = ports[(*i)++]; return; }
    if (o->type == &_xpc_type_fd) {
        unsigned fp = ports[(*i)++];
        if (fp) {
            o->u.fd = fileport_makefd(fp);
            mach_port_deallocate(mach_task_self_, fp);
        }
        return;
    }
    if (o->type == &_xpc_type_array)
        for (size_t k = 0; k < o->u.arr.n; k++) xp_apply_ports(o->u.arr.v[k], ports, nports, i, depth + 1);
    else if (o->type == &_xpc_type_dictionary)
        for (size_t k = 0; k < o->u.dict.n; k++) xp_apply_ports(o->u.dict.v[k], ports, nports, i, depth + 1);
}
/* corpo depois do header: sem portas, magic no byte 24 (o layout antigo). Com portas, COMPLEX,
 * contagem no byte 24, descritores de 12 bytes (nome, disposição COPY_SEND, tipo porta) e o magic
 * em seguida. O kernel reescreve o nome de cada descritor no espaço de quem recebe. */
static int xp_unpack(const u8 *buf, u32 cap, u32 *meta, xo_t **out) {
    if (out) *out = 0;
    u32 bits = r32p(buf, 0);
    u32 nports = 0, base;
    if (bits & XP_COMPLEX) {
        nports = r32p(buf, 24);
        if (nports > XP_MAX_PORTS) return -1;
        base = 28 + nports * 12;
    } else base = 24;
    if (base + 12 > cap) return -1;
    if (r32p(buf, base) != XP_MAGIC) return -1;
    u32 n = r32p(buf, base + 8);
    if (base + 12 + n > cap) return -1;
    xprd_t rd = { buf + base + 12, n, 0, 0 };
    xo_t *obj = xp_dec(&rd, 0);
    if (rd.err || !obj) {
        if (obj && !is_static(obj)) objc_release((id)obj);
        return -1;
    }
    if (nports) {
        unsigned ports[XP_MAX_PORTS];
        for (u32 i = 0; i < nports; i++) ports[i] = r32p(buf, 28 + i * 12);
        int ix = 0;
        xp_apply_ports(obj, ports, (int)nports, &ix, 0);
    }
    if (meta) *meta = r32p(buf, base + 4);
    if (out) *out = obj;
    return 0;
}
static int xp_msg_send(unsigned dest, int dest_disp, unsigned local, int local_disp, int msgid, u32 meta, xo_t *obj) {
    if (!dest || !obj) return -1;
    unsigned ports[XP_MAX_PORTS];
    int np = 0;
    u32 tmp = 0;
    xp_collect_ports(obj, ports, &np, 0, &tmp);
    xpbuf_t b = { 0, 0, 0, 0 };
    xp_enc(&b, obj, 0);
    /* msgh_size múltiplo de 4, como o XNU exige (MACH_SEND_MSG_TOO_SMALL); o xp_unpack lê o tamanho do corpo */
    u32 total = (24u + (np ? 4u + (u32)np * 12u : 0) + 12u + b.n + 3u) & ~3u;
    u8 *buf = b.err || !b.p ? 0 : calloc(1, total);
    if (!buf) {
        for (int i = 0; i < np; i++) if (tmp & (1u << i)) mach_port_deallocate(mach_task_self_, ports[i]);
        free(b.p);
        return -1;
    }
    u32 bits = (u32)dest_disp;
    if (local && local_disp) bits |= (u32)local_disp << 8;
    if (np) bits |= XP_COMPLEX;
    w32p(buf, 0, bits);
    w32p(buf, 4, total);
    w32p(buf, 8, dest);
    w32p(buf, 12, local);
    w32p(buf, 20, (u32)msgid);
    u32 base;
    if (np) {
        w32p(buf, 24, (u32)np);
        for (int i = 0; i < np; i++) {
            u32 off = 28u + (u32)i * 12u;
            w32p(buf, off, ports[i]);
            buf[off + 10] = (u8)XP_COPY_SEND;
            buf[off + 11] = 0; /* D_PORT */
        }
        base = 28u + (u32)np * 12u;
    } else base = 24;
    w32p(buf, base, XP_MAGIC);
    w32p(buf, base + 4, meta);
    w32p(buf, base + 8, b.n);
    memcpy(buf + base + 12, b.p, b.n);
    int kr = mach_msg(buf, 1 /* MACH_SEND_MSG */, total, 0, 0, 0, 0);
    for (int i = 0; i < np; i++) if (tmp & (1u << i)) mach_port_deallocate(mach_task_self_, ports[i]);   /* fileports */
    free(buf);
    free(b.p);
    return kr;
}
static int xp_send(xconn_t *k, xo_t *msg, u32 reply_id) {
    if (!k->live || !k->send || k->canceled) return -1;
    return xp_msg_send(k->send, XP_COPY_SEND, 0, 0, XP_DATA, reply_id, msg);
}
static int xp_welcome(unsigned remote, unsigned right) {
    u8 msg[64];
    memset(msg, 0, sizeof msg);
    w32p(msg, 0, XP_COMPLEX | XP_COPY_SEND);
    w32p(msg, 4, 40);
    w32p(msg, 8, remote);
    w32p(msg, 20, XP_WELCOME);
    w32p(msg, 24, 1);
    w32p(msg, 28, right);
    msg[38] = XP_MAKE_SEND;
    msg[39] = 0;
    return mach_msg(msg, 1, 40, 0, 0, 0, 0);
}
static void xp_give(xo_t *c, xo_t *obj, u32 rid) {
    xconn_t *k = c->u.conn;
    if (!obj) obj = xpc_null_create();
    if (rid && k->sync_id == rid && k->sync_wait) {
        k->sync_reply = obj;
        __sync_synchronize();
        k->sync_done = 1;
        return;
    }
    void *queue = 0;
    void *block = rid ? xp_pend_take(k, rid, &queue) : 0;
    if (block) { deliver(c, block, obj, 0, 1, queue); return; }
    if (!k->handler) {
        /* o ouvinte ainda está a instalar o bloco do par; guarda e o set_event_handler entrega */
        xp_lock(k);
        int saved = 0;
        for (int i = 0; i < 4; i++)
            if (!k->early[i]) { k->early[i] = obj; k->early_id[i] = rid; saved = 1; break; }
        xp_unlock(k);
        if (!saved && !is_static(obj)) objc_release((id)obj);
        return;
    }
    if (k->handler) {
        if (rid) k->inbound_reply = rid;
        xpc_note_remote(obj, c);
        xmeta_note(obj, c, rid, k->peer_pid);
        deliver(c, k->handler, obj, 1, 1, 0);
        k->inbound_reply = 0;
    } else if (!is_static(obj)) objc_release((id)obj);
}
static void xp_flush(xo_t *c) {
    xconn_t *k = c->u.conn;
    xo_t *e[4];
    u32 id[4];
    int n = 0;
    xp_lock(k);
    for (int i = 0; i < 4; i++)
        if (k->early[i]) { e[n] = k->early[i]; id[n] = k->early_id[i]; k->early[i] = 0; n++; }
    xp_unlock(k);
    for (int i = 0; i < n; i++) xp_give(c, e[i], id[i]);
}
static void *xp_recv_main(void *arg) {
    xo_t *c = arg;
    xconn_t *k = c->u.conn;
    u8 *buf = malloc(48 * 1024);
    if (!buf) { objc_release((id)c); return 0; }
    while (!k->canceled) {
        memset(buf, 0, 64);
        w32p(buf, 4, 48 * 1024);
        w32p(buf, 12, k->recv);
        int kr = mach_msg(buf, 2 | (3u << 24), 0, 48 * 1024, k->recv, 0, 0);
        if (kr != 0) {
            if (k->canceled) break;
            if ((unsigned)kr == 0x10004004u) continue;   /* RCV_TOO_LARGE: o kernel já descartou */
            break;
        }
        if (r32p(buf, 20) == 72 /* MACH_NOTIFY_DEAD_NAME */) {
            /* o outro lado morreu. Cliente de um serviço com nome: INTERRUPTED, e o próximo envio reconecta (o launchd
             * guarda a porta do serviço e o inicia de novo). Lado do servidor: o cliente foi embora, INVALID. */
            if (k->is_peer || !k->name) break;
            k->live = 0;
            k->interrupted = 1;
            k->sync_reply = XPC_ERROR_CONNECTION_INTERRUPTED;
            k->sync_done = 1;
            if (k->send) { mach_port_deallocate(0x103u, k->send); k->send = 0; }
            xp_fail_pending(c, XPC_ERROR_CONNECTION_INTERRUPTED);
            if (k->handler) deliver(c, k->handler, XPC_ERROR_CONNECTION_INTERRUPTED, 1, 0, 0);
            break;
        }
        if (r32p(buf, 20) != XP_DATA) continue;
        int pid = trailer_pid(buf);
        if (pid) k->peer_pid = pid;
        u32 meta = 0;
        xo_t *obj = 0;
        if (xp_unpack(buf, 48u * 1024u, &meta, &obj) != 0) continue;
        xp_give(c, obj, meta);
    }
    free(buf);
    if (!k->interrupted) {
        k->live = 0;
        k->sync_done = 1;
        if (!k->canceled) { xp_fail_pending(c, XPC_ERROR_CONNECTION_INVALID); conn_invalidate(c); }
    }
    objc_release((id)c);
    return 0;
}
static void *xp_listener_main(void *arg) {
    xo_t *c = arg;
    xconn_t *k = c->u.conn;
    u8 buf[512];
    while (!k->canceled) {
        memset(buf, 0, sizeof buf);
        w32p(buf, 4, sizeof buf);
        w32p(buf, 12, k->recv);
        int kr = mach_msg(buf, 2 | (3u << 24), 0, sizeof buf, k->recv, 0, 0);
        if (kr != 0) {
            if (k->canceled) break;
            if ((unsigned)kr == 0x10004004u) continue;
            break;
        }
        if (r32p(buf, 20) != XP_HELLO) continue;
        unsigned client = r32p(buf, 28);
        unsigned mine = 0;
        if (!client || port_alloc(&mine) != 0) continue;
        xo_t *peer = conn_new(0, k->queue, 0);
        if (!peer) { mach_port_deallocate(0x103u, mine); continue; }
        peer->u.conn->send = client;
        peer->u.conn->recv = mine;
        peer->u.conn->live = 1;
        peer->u.conn->resumed = 1;
        peer->u.conn->is_peer = 1;
        peer->u.conn->peer_pid = trailer_pid(buf);
        if (xp_welcome(client, mine) != 0) {
            mach_port_deallocate(0x103u, mine);
            objc_release((id)peer);
            continue;
        }
        xp_watch_dead(client, mine);           /* o cliente morre: aviso de nome morto na porta do par -> INVALID */
        /* a thread já recebe durante o callback: um send_message_with_reply_sync feito ali tem quem leia a resposta.
         * mensagem que chegue antes do set_event_handler fica em early[] e é entregue quando o bloco é instalado. */
        objc_retain((id)peer);
        unsigned long tid = 0;
        int started = pthread_create(&tid, 0, xp_recv_main, peer) == 0;
        if (k->service) k->service(peer);
        else if (k->handler) deliver(c, k->handler, peer, 1, 0, 0);
        if (!started) {
            objc_release((id)peer);
            conn_invalidate(peer);
        }
        objc_release((id)peer);
    }
    objc_release((id)c);
    return 0;
}
static void xp_start(xo_t *c, void *(*fn)(void *)) {
    objc_retain((id)c);
    unsigned long tid = 0;
    if (pthread_create(&tid, 0, fn, c) != 0) {
        objc_release((id)c);
        conn_invalidate(c);
    }
}
static int xp_handshake(unsigned svc, unsigned recv, unsigned *peer) {
    u8 msg[256];
    memset(msg, 0, sizeof msg);
    w32p(msg, 0, XP_COMPLEX | XP_COPY_SEND);
    w32p(msg, 4, 40);
    w32p(msg, 8, svc);
    w32p(msg, 20, XP_HELLO);
    w32p(msg, 24, 1);
    w32p(msg, 28, recv);
    msg[38] = XP_MAKE_SEND;
    msg[39] = 0;
    /* SEND|RCV|RCV_TIMEOUT, 30 s: sem ouvinte do outro lado o resume não fica preso. O prazo cobre o launchd iniciar
     * o daemon sob demanda (um Mach-O leva alguns segundos para carregar no QEMU) */
    int kr = mach_msg(msg, 1 | 2 | 0x100, 40, sizeof msg, recv, 30000, 0);
    if (kr != 0 || r32p(msg, 20) != XP_WELCOME) return -1;
    *peer = r32p(msg, 28);
    return *peer ? 0 : -1;
}

/* serviço XPC dentro do bundle do app (Contents/XPCServices/<x>.xpc, CFBundleIdentifier = nome): o launchd o registra
 * sob demanda com o executável do .xpc; o look_up seguinte acha o nome. 0 = registrado */
int cx_launchd_submit(const char *label, const char *program);
id cx_plist_file(const char *path);
/* registra no launchd (sob demanda) o XPC service do .xpc em `xpc_dir` (ex.: .../Foo.xpc) se o nome casar: CFBundleIdentifier
 * ou o nome da pasta. name = NULL registra qualquer um. 0 = registrou. */
static int xp_register_xpc(const char *xpc_dir, const char *name) {
    char path[1024], exe[1024];
    const char *leaf = strrchr(xpc_dir, '/');
    leaf = leaf ? leaf + 1 : xpc_dir;
    size_t n = strlen(leaf);
    if (n < 5 || strcmp(leaf + n - 4, ".xpc")) return -1;
    snprintf(path, sizeof path, "%s/Contents/Info.plist", xpc_dir);
    id info = cx_plist_file(path);
    id ident = info ? MSG(id, info, "objectForKey:", cx_str("CFBundleIdentifier")) : 0;
    id execn = info ? MSG(id, info, "objectForKey:", cx_str("CFBundleExecutable")) : 0;
    const char *is = ident ? cx_cstr(ident) : 0;
    if (name) {
        int same_dir = n - 4 == strlen(name) && !strncmp(leaf, name, n - 4);
        if (!(is && !strcmp(is, name)) && !same_dir) return -1;
    }
    if (execn) snprintf(exe, sizeof exe, "%s/Contents/MacOS/%s", xpc_dir, cx_cstr(execn));
    else snprintf(exe, sizeof exe, "%s/Contents/MacOS/%.*s", xpc_dir, (int)(n - 4), leaf);
    if (access(exe, 0) != 0) return -1;
    char label[512];
    if (is) snprintf(label, sizeof label, "%s", is);
    else snprintf(label, sizeof label, "%.*s", (int)(n - 4), leaf);
    return cx_launchd_submit(name ? name : label, exe) == 0 ? 0 : -1;
}
/* os XPC services de um bundle (as pastas .xpc de `root`/Contents/XPCServices); name = NULL registra todos. Quantos registrou. */
static int xp_scan_services(const char *root, const char *name) {
    char dir[768], one[1024];
    if (!root) return 0;
    snprintf(dir, sizeof dir, "%s/Contents/XPCServices", root);
    void *d = opendir(dir);
    if (!d) return 0;
    int found = 0;
    for (void *e; (e = readdir(d));) {
        const char *ent = (const char *)e + 21;             /* struct dirent do macOS ($INODE64): d_name no byte 21 */
        if (ent[0] == '.') continue;
        snprintf(one, sizeof one, "%s/%s", dir, ent);
        if (xp_register_xpc(one, name) == 0) { found++; if (name) break; }
    }
    closedir(d);
    return found;
}
static int xp_bundle_service(const char *name) {
    id b = MSG0(id, (id)cx_class_named("NSBundle"), "mainBundle");
    id bp = b ? MSG0(id, b, "bundlePath") : 0;
    const char *root = bp ? cx_cstr(bp) : 0;
    if (!root || !name) return -1;
    return xp_scan_services(root, name) ? 0 : -1;
}
/* xpc_add_bundle (SPI do libxpc): torna os XPC services de outro bundle alcançáveis por xpc_connection_create.
 * `path` é um .app/.framework (registra o Contents/XPCServices dele) ou o próprio .xpc. Sob demanda no launchd do mOS,
 * como os do bundle principal. */
void xpc_add_bundle(const char *path, int flags) {
    (void)flags;
    if (!path) return;
    size_t n = strlen(path);
    while (n > 1 && path[n - 1] == '/') n--;
    char p[1024];
    snprintf(p, sizeof p, "%.*s", (int)n, path);
    if (n > 4 && !strcmp(p + n - 4, ".xpc")) xp_register_xpc(p, 0);
    else xp_scan_services(p, 0);
}
void xpc_add_bundles_for_domain(xpc_object_t domain, xpc_object_t bundles) {
    (void)domain;
    if (!IS_ARR(bundles)) return;
    size_t n = xpc_array_get_count(bundles);
    for (size_t i = 0; i < n; i++) {
        const char *s = xpc_array_get_string(bundles, i);
        if (s) xpc_add_bundle(s, 0);
    }
}
/* xpc_copy_bootstrap: no macOS, o dicionário que o cliente deu ao xpc_connection_set_bootstrap ao lançar o serviço. O
 * launchd do mOS lança o serviço sem esse dicionário, então não há o que devolver (NULL, como num processo que não foi
 * lançado com bootstrap). */
xpc_object_t xpc_copy_bootstrap(void) { return 0; }
/* aviso de nome morto no envio `send`, entregue na nossa porta `recv` (msgh_id 72) */
int mach_port_request_notification(unsigned task, unsigned name, int variant, unsigned sync, unsigned notify, int poly, unsigned *prev);
static void xp_watch_dead(unsigned send, unsigned recv) {
    unsigned prev = 0;
    mach_port_request_notification(0x103u, send, 72, 0, recv, 21 /* MAKE_SEND_ONCE */, &prev);
}
static void xp_fail_pending(xo_t *c, xo_t *err) {
    xconn_t *k = c->u.conn;
    for (int i = 0; i < 4; i++) {
        xp_lock(k);
        u32 id = k->pend[i].id;
        xp_unlock(k);
        if (!id) continue;
        void *q = 0;
        void *b = xp_pend_take(k, id, &q);
        if (b) deliver(c, b, err, 0, 0, q);
    }
}
/* cliente: acha o serviço (bootstrap; senão um XPC service do bundle), faz o aperto de mão e inicia a recepção */
static int xp_connect(xo_t *c) {
    xconn_t *k = c->u.conn;
    unsigned svc = 0;
    if (bootstrap_look_up(bootstrap_port, k->name, &svc) != 0 || !svc) {
        svc = 0;
        if (xp_bundle_service(k->name) != 0 || bootstrap_look_up(bootstrap_port, k->name, &svc) != 0 || !svc) return -1;
    }
    if (!k->recv && port_alloc(&k->recv) != 0) { mach_port_deallocate(0x103u, svc); return -1; }
    unsigned peer = 0;
    int r = xp_handshake(svc, k->recv, &peer);
    mach_port_deallocate(0x103u, svc);
    if (r != 0) return -1;
    k->send = peer;
    xp_watch_dead(peer, k->recv);
    k->interrupted = 0;
    k->live = 1;
    xp_start(c, xp_recv_main);
    return 0;
}
/* depois de INTERRUPTED, o próximo envio reconecta (como a libxpc, que reabre a conexão com o serviço) */
static void xp_revive(xo_t *c) {
    xconn_t *k = c->u.conn;
    if (k->interrupted && !k->canceled && !k->live && xp_connect(c) != 0) { k->interrupted = 0; conn_invalidate(c); }
}
void xpc_connection_resume(xpc_connection_t c) {
    if (!IS_CONN(c) || c->u.conn->resumed) return;
    xconn_t *k = c->u.conn;
    k->resumed = 1;
    if (k->canceled || !k->name || !k->name[0]) { conn_invalidate(c); return; }
    if (k->flags & XPC_LISTENER) {
        unsigned port = 0;
        if (bootstrap_check_in(bootstrap_port, k->name, &port) != 0 || !port) { conn_invalidate(c); return; }
        k->recv = port;
        k->live = 1;
        xp_start(c, xp_listener_main);
        return;
    }
    if (xp_connect(c) != 0) conn_invalidate(c);
}
void xpc_connection_activate(xpc_connection_t c) { xpc_connection_resume(c); }
void xpc_connection_suspend(xpc_connection_t c) { (void)c; }
int mach_port_mod_refs(unsigned task, unsigned name, int right, int delta);
void xpc_connection_cancel(xpc_connection_t c) {
    if (!IS_CONN(c) || c->u.conn->canceled) return;
    xconn_t *k = c->u.conn;
    k->canceled = 1;
    k->live = 0;
    k->sync_done = 1;
    /* a recepção sai com mod_refs(RECEIVE, -1): mach_port_deallocate não solta direito de recepção (KERN_INVALID_RIGHT,
     * no XNU e no kernel do mOS). Com a porta morta, a thread de recepção acorda e sai, e o outro lado recebe o aviso
     * de nome morto (o par do serviço vira XPC_ERROR_CONNECTION_INVALID). */
    unsigned r = k->recv;
    k->recv = 0;
    if (r) mach_port_mod_refs(0x103u, r, 1 /* MACH_PORT_RIGHT_RECEIVE */, -1);
    if (k->send) { mach_port_deallocate(0x103u, k->send); k->send = 0; }
    conn_invalidate(c);
}
void xpc_connection_send_message(xpc_connection_t c, xpc_object_t msg) {
    if (IS_CONN(c)) xp_revive(c);
    if (!IS_CONN(c) || !c->u.conn->live) return;
    xconn_t *k = c->u.conn;
    u32 rid = k->inbound_reply;
    k->inbound_reply = 0;
    if (!rid) {                                /* resposta criada por xpc_dictionary_create_reply fora do handler */
        xo_t *mc = 0;
        u32 mr = 0;
        if (xmeta_get(msg, &mc, &mr, 0) && mc == c) rid = mr;
    }
    if (xp_send(k, msg, rid) != 0) conn_invalidate(c);
}
void xpc_connection_send_barrier(xpc_connection_t c, void *block) {
    if (!IS_CONN(c) || !block) return;
    deliver(c, block, 0, 1, 0, 0);             /* o bloco da barreira ignora o argumento */
}
void xpc_connection_send_message_with_reply(xpc_connection_t c, xpc_object_t msg, void *queue, void *handler) {
    if (!IS_CONN(c) || !handler) return;
    xconn_t *k = c->u.conn;
    xp_revive(c);
    if (!k->live) { deliver(c, handler, XPC_ERROR_CONNECTION_INVALID, 1, 0, queue); return; }
    u32 id = ++k->next_id;
    if (!id) id = ++k->next_id;
    if (!xp_pend_add(k, id, handler, queue) || xp_send(k, msg, id) != 0) {
        void *q = 0;
        void *b = xp_pend_take(k, id, &q);
        if (b) _Block_release(b);
        conn_invalidate(c);
        deliver(c, handler, XPC_ERROR_CONNECTION_INVALID, 1, 0, queue);
    }
}
xpc_object_t xpc_connection_send_message_with_reply_sync(xpc_connection_t c, xpc_object_t msg) {
    fix_statics();
    if (IS_CONN(c)) xp_revive(c);
    if (!IS_CONN(c) || !c->u.conn->live) return XPC_ERROR_CONNECTION_INVALID;
    xconn_t *k = c->u.conn;
    u32 id = ++k->next_id;
    if (!id) id = ++k->next_id;
    k->sync_reply = 0;
    k->sync_done = 0;
    k->sync_id = id;
    k->sync_wait = 1;
    if (xp_send(k, msg, id) != 0) {
        k->sync_wait = 0;
        conn_invalidate(c);
        return XPC_ERROR_CONNECTION_INVALID;
    }
    while (!k->sync_done && !k->canceled) sched_yield();
    k->sync_wait = 0;
    return k->sync_reply ? k->sync_reply : XPC_ERROR_CONNECTION_INVALID;
}

/* ---------------------------------------------------------------- serviço, eventos, transações, pipes */
void xpc_main(void (*handler)(xpc_connection_t)) {
    /* o launchd põe XPC_SERVICE_NAME (o Label do job, ou o CFBundleIdentifier de um .xpc); sem ele, o identificador do bundle */
    const char *name = getenv("XPC_SERVICE_NAME");
    if (!name || !name[0]) {
        id b = MSG0(id, (id)cx_class_named("NSBundle"), "mainBundle");
        id ident = b ? MSG0(id, b, "bundleIdentifier") : 0;
        name = ident ? cx_cstr(ident) : 0;
    }
    if (!name || !name[0] || !handler) exit(0);
    xo_t *c = xpc_connection_create_mach_service(name, 0, XPC_LISTENER);
    if (!IS_CONN(c)) exit(1);
    c->u.conn->service = (void (*)(void *))handler;
    xpc_connection_resume(c);
    if (!c->u.conn->live) exit(1);
    for (;;) usleep(1000000);
}
const char *xpc_strerror(int e) { (void)e; return "XPC error"; }

/* ---------------------------------------------------------------- xpc_pipe (fio desta lib, sobre mach_msg) */
#define CX_EINVAL 22
#define CX_ENOMEM 12
#define CX_ETIMEDOUT 60
#define CX_ECONNREFUSED 61
#define CX_EIO 5
#define XP_MOVE_SEND_ONCE 18
#define XP_MAKE_SEND_ONCE 21
typedef struct { unsigned port; u64 flags; } xpipe_t;

static int pipe_errno(int kr) {
    if (kr == 0) return 0;
    if ((unsigned)kr == 0x10004003u || (unsigned)kr == 0x10000004u) return CX_ETIMEDOUT;
    if ((unsigned)kr == 0x10000003u) return CX_ECONNREFUSED;
    return CX_EIO;
}
void *xpc_pipe_create_from_port(unsigned port, u64 flags) {
    if (!port) return 0;
    xpipe_t *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->port = port;
    p->flags = flags;
    return p;
}
void *xpc_pipe_create(const char *name, u64 flags) {
    unsigned port = 0;
    if (!name || bootstrap_look_up(bootstrap_port, name, &port) != 0 || !port) return 0;
    return xpc_pipe_create_from_port(port, flags);
}
int xpc_pipe_receive(unsigned port, xpc_object_t *msg) {
    if (msg) *msg = 0;
    if (!port || !msg) return CX_EINVAL;
    u8 *buf = malloc(48 * 1024);
    if (!buf) return CX_ENOMEM;
    memset(buf, 0, 64);
    w32p(buf, 4, 48 * 1024);
    w32p(buf, 12, port);
    int kr = mach_msg(buf, 2 | (3u << 24), 0, 48 * 1024, port, 0, 0);
    if (kr != 0) { free(buf); return pipe_errno(kr); }
    u32 id = r32p(buf, 20);
    if (id != XP_PIPE && id != XP_PIPE_REPLY && id != XP_DATA) { free(buf); return CX_EINVAL; }
    xo_t *obj = 0;
    if (xp_unpack(buf, 48u * 1024u, 0, &obj) != 0) { free(buf); return CX_EINVAL; }
    /* depois da entrega o kernel pôs o send-once da resposta em remote (byte 8) */
    if (id == XP_PIPE) pipe_note(obj, r32p(buf, 8));
    xmeta_note(obj, 0, 0, trailer_pid(buf));   /* pid de quem mandou (xpc_dictionary_get_audit_token) */
    *msg = obj;
    free(buf);
    return 0;
}
int xpc_pipe_routine_reply(xpc_object_t reply) {
    unsigned port = pipe_take(reply);
    if (!port || !reply) return CX_EINVAL;
    int kr = xp_msg_send(port, XP_MOVE_SEND_ONCE, 0, 0, XP_PIPE_REPLY, 0, reply);
    return kr ? pipe_errno(kr) : 0;
}
int xpc_pipe_routine(void *pipe, xpc_object_t msg, xpc_object_t *reply) {
    if (reply) *reply = 0;
    xpipe_t *p = pipe;
    if (!p || !p->port || !msg) return CX_EINVAL;
    unsigned rp = 0;
    if (port_alloc(&rp) != 0) return CX_ENOMEM;
    int kr = xp_msg_send(p->port, XP_COPY_SEND, rp, XP_MAKE_SEND_ONCE, XP_PIPE, 0, msg);
    if (kr) { mach_port_deallocate(0x103u, rp); return pipe_errno(kr); }
    u8 *buf = malloc(48 * 1024);
    if (!buf) { mach_port_deallocate(0x103u, rp); return CX_ENOMEM; }
    memset(buf, 0, 64);
    w32p(buf, 4, 48 * 1024);
    w32p(buf, 12, rp);
    kr = mach_msg(buf, 2 | 0x100 | (3u << 24), 0, 48 * 1024, rp, 10000, 0);
    mach_port_deallocate(0x103u, rp);
    if (kr != 0) { free(buf); return pipe_errno(kr); }
    xo_t *obj = 0;
    if (xp_unpack(buf, 48u * 1024u, 0, &obj) != 0) { free(buf); return CX_EINVAL; }
    free(buf);
    if (reply) *reply = obj;
    else if (obj && !is_static(obj)) objc_release((id)obj);
    return 0;
}

/* ---------------------------------------------------------------- stream de eventos */
typedef struct {
    char *name;
    void *queue;
    void *handler;
    unsigned port;
    int listening;
    int pid;
    volatile int stop;
} evslot_t;
static evslot_t evs[8];

static evslot_t *ev_slot(const char *stream, int create) {
    if (!stream || !stream[0]) return 0;
    for (int i = 0; i < 8; i++)
        if (evs[i].name && !strcmp(evs[i].name, stream)) return &evs[i];
    if (!create) return 0;
    for (int i = 0; i < 8; i++)
        if (!evs[i].name) {
            evs[i].name = strdup(stream);
            return evs[i].name ? &evs[i] : 0;
        }
    return 0;
}
static void ev_job(void *p) {
    typedef struct { void *block; xo_t *ev; } job_t;
    job_t *j = p;
    if (j->block) CALL_BLOCK1(j->block, j->ev);
    if (j->block) _Block_release(j->block);
    if (j->ev && !is_static(j->ev)) objc_release((id)j->ev);
    free(j);
}
static void ev_deliver(evslot_t *s, xo_t *event) {
    if (!s || !s->handler || !event) return;
    void *q = s->queue;
    void *gq = dispatch_get_global_queue(0, 0);
    if (!q || q == gq) { CALL_BLOCK1(s->handler, event); return; }
    typedef struct { void *block; xo_t *ev; } job_t;
    job_t *j = malloc(sizeof *j);
    if (!j) { CALL_BLOCK1(s->handler, event); return; }
    j->block = _Block_copy(s->handler);
    j->ev = (xo_t *)objc_retain((id)event);
    dispatch_async_f(q, j, ev_job);
}
static void *ev_thread(void *arg) {
    evslot_t *s = arg;
    while (!s->stop && s->port) {
        xo_t *msg = 0;
        if (xpc_pipe_receive(s->port, (xpc_object_t *)&msg) != 0 || !msg) continue;
        ev_deliver(s, msg);
        if (!is_static(msg)) objc_release((id)msg);
    }
    return 0;
}
static void ev_listen(evslot_t *s) {
    if (!s || s->listening || !s->name || strlen(s->name) > 90) return;
    char svc[128];
    snprintf(svc, sizeof svc, "com.mos.xpc.ev.%s", s->name);
    unsigned port = 0;
    if (bootstrap_check_in(bootstrap_port, svc, &port) != 0 || !port) return;
    s->port = port;
    s->pid = getpid();
    unsigned long tid = 0;
    if (pthread_create(&tid, 0, ev_thread, s) != 0) return;
    s->listening = 1;
}
void xpc_set_event_stream_handler(const char *stream, void *queue, void *handler) {
    evslot_t *s = ev_slot(stream, handler != 0);
    if (!s) return;
    if (s->handler) _Block_release(s->handler);
    s->handler = handler ? _Block_copy(handler) : 0;
    s->queue = queue;
    s->pid = getpid();
    if (s->handler) ev_listen(s);
}
void xpc_event_stream_post(const char *stream, xpc_object_t event) {
    if (!stream || !event) return;
    evslot_t *s = ev_slot(stream, 0);
    if (s && s->handler && s->pid == getpid()) {
        ev_deliver(s, event);
        if (s->listening) return;
    }
    if (strlen(stream) > 90) return;
    char svc[128];
    snprintf(svc, sizeof svc, "com.mos.xpc.ev.%s", stream);
    unsigned port = 0;
    if (bootstrap_look_up(bootstrap_port, svc, &port) != 0 || !port) return;
    xp_msg_send(port, XP_COPY_SEND, 0, 0, XP_PIPE, 0, event);
    mach_port_deallocate(0x103u, port);
}

/* ---------------------------------------------------------------- NSXPCConnection em cima do XPC Mach
 * O layout é o box_t de foundation_more.c (a instância nasce com esse tamanho). O construtor
 * troca os IMP que o Foundation registrou: assim este arquivo não depende de editar foundation_more.c,
 * que outras frentes também mexem. O proxy é MOSXPCProxy (NSObject): resolveInstanceMethod: instala
 * o encaminhador. NSProxy.forwardInvocation: continua sendo da outra frente. */
typedef struct {
    cx_class_t *isa;
    id a, b, c, e;
    i64 i, j;
    double d, f;
    void *p;
    int fl, fl2;
} nxbox_t;
typedef struct {
    xo_t *xpc;
    void *on_inv, *on_int, *on_err;
    xo_t *pend[4];
    u32 pend_rid[4];
    int npend;
    int kind; /* 0 cliente, 1 par do ouvinte, 2 ouvinte */
    id exp_iface;
} nxst_t;
typedef struct {
    u64 reserved, size;
    void (*copy)(void *, const void *);
    void (*dispose)(const void *);
} nx_bdesc_t;
typedef struct {
    void *isa;
    int flags, reserved;
    void *invoke;
    nx_bdesc_t *desc;
    id obj;
    int obj_is_block;
    u32 rid;
} nxblk_t;

IMP class_replaceMethod(cx_class_t *c, SEL s, IMP imp, const char *types);
id objc_autorelease(id o);
const char *sel_getName(SEL s);
extern id objc_msgSend(id self, SEL op, ...);

static void nx_blk_dispose(const void *p) {
    nxblk_t *b = (nxblk_t *)p;
    if (!b->obj) return;
    if (b->obj_is_block) _Block_release(b->obj);
    else objc_release(b->obj);
}
static nx_bdesc_t nx_bdesc = { 0, sizeof(nxblk_t), 0, nx_blk_dispose };
static void *nx_make_block(void *invoke, id obj, int obj_is_block, u32 rid) {
    nxblk_t *b = calloc(1, sizeof *b);
    if (!b) return 0;
    b->isa = cx_class_named("__NSMallocBlock__");
    b->flags = (1 << 24) | (1 << 25) | 2;
    b->invoke = invoke;
    b->desc = &nx_bdesc;
    b->rid = rid;
    b->obj_is_block = obj_is_block;
    if (obj) b->obj = obj_is_block ? _Block_copy(obj) : objc_retain(obj);
    return b;
}
static nxst_t *nx_ensure(id s) {
    nxbox_t *b = (nxbox_t *)s;
    if (!b->p) b->p = calloc(1, sizeof(nxst_t));
    return b->p;
}
static int nx_is_block(void *p) {
    if (!p || (u64)p < 0x1000u) return 0;
    cx_class_t *isa = *(cx_class_t **)p;
    if (!isa || (u64)isa < 0x1000u) return 0;
    const char *n = cx_class_name(isa);
    return n && n[0] == '_' && strstr(n, "Block") != 0;
}
static xo_t *nx_encode(id a) {
    if (!a) return xpc_null_create();
    if (cx_is_str(a)) return xpc_string_create(cx_cstr(a));
    const char *cn = a->isa ? cx_class_name(a->isa) : 0;
    if (cn && strstr(cn, "Number")) {
        i64 v = ((i64 (*)(id, SEL))objc_msgSend)(a, sel_registerName("longLongValue"));
        return xpc_int64_create(v);
    }
    return xpc_null_create();
}
static id nx_decode(xo_t *o) {
    if (!o || o->type == &_xpc_type_null) return 0;
    if (o->type == &_xpc_type_string) return cx_str(o->u.str.s);
    if (o->type == &_xpc_type_int64) return cx_num_i(o->u.i);
    if (o->type == &_xpc_type_uint64) return cx_num_i((i64)o->u.u);
    if (o->type == &_xpc_type_bool) return cx_num_i(o->u.b ? 1 : 0);
    return 0;
}
static void nx_srv_reply_invoke(void *blk, id result) {
    nxblk_t *b = blk;
    id conn = b ? b->obj : 0;
    nxst_t *st = conn ? ((nxbox_t *)conn)->p : 0;
    if (!st || !IS_CONN(st->xpc)) return;
    xo_t *d = xpc_dictionary_create(0, 0, 0);
    if (!d) return;
    xpc_dictionary_set_int64(d, "_mos_nsxpc", 2);
    if (result && cx_is_str(result)) xpc_dictionary_set_string(d, "r", cx_cstr(result));
    else if (result) {
        const char *u = ((const char *(*)(id, SEL))objc_msgSend)(result, sel_registerName("UTF8String"));
        if (u && u[0] && strcmp(u, "(null)") && strcmp(u, "?")) xpc_dictionary_set_string(d, "r", u);
    }
    st->xpc->u.conn->inbound_reply = b->rid;
    xpc_connection_send_message(st->xpc, d);
    xpc_release(d);
}
static void nx_call_export(id conn, xo_t *msg, int have_rid, u32 rid_in) {
    nxbox_t *b = (nxbox_t *)conn;
    if (!b->e || !msg || msg->type != &_xpc_type_dictionary) return;
    if (xpc_dictionary_get_int64(msg, "_mos_nsxpc") != 1) return;
    const char *seln = xpc_dictionary_get_string(msg, "sel");
    if (!seln) return;
    xo_t *arr = xpc_dictionary_get_array(msg, "args");
    int n = arr ? (int)xpc_array_get_count(arr) : 0;
    if (n > 4) n = 4;
    id args[5];
    for (int i = 0; i < n; i++) args[i] = nx_decode(xpc_array_get_value(arr, (size_t)i));
    nxst_t *st = b->p;
    void *rblk = 0;
    if (xpc_dictionary_get_int64(msg, "reply")) {
        u32 rid = have_rid ? rid_in : ((st && IS_CONN(st->xpc)) ? st->xpc->u.conn->inbound_reply : 0);
        rblk = nx_make_block(nx_srv_reply_invoke, conn, 0, rid);
        args[n++] = (id)rblk;
    }
    SEL sel = sel_registerName(seln);
    if (n == 0) ((void (*)(id, SEL))objc_msgSend)(b->e, sel);
    else if (n == 1) ((void (*)(id, SEL, id))objc_msgSend)(b->e, sel, args[0]);
    else if (n == 2) ((void (*)(id, SEL, id, id))objc_msgSend)(b->e, sel, args[0], args[1]);
    else if (n == 3) ((void (*)(id, SEL, id, id, id))objc_msgSend)(b->e, sel, args[0], args[1], args[2]);
    else ((void (*)(id, SEL, id, id, id, id))objc_msgSend)(b->e, sel, args[0], args[1], args[2], args[3]);
    if (rblk) _Block_release(rblk);
}
static void nx_user_reply_invoke(void *blk, xo_t *reply) {
    nxblk_t *b = blk;
    void *user = b ? b->obj : 0;
    id str = 0;
    if (reply && (reply->type == &_xpc_type_dictionary || reply->type == &_xpc_type_error)) {
        const char *s = xpc_dictionary_get_string(reply, "r");
        if (s) str = cx_str(s);
    }
    if (user) ((void (*)(void *, id))((blk_t *)user)->invoke)(user, str);
}
static void nx_fire(void *handler) {
    if (!handler) return;
    ((void (*)(void *))((blk_t *)handler)->invoke)(handler);
}
static void nx_client_invoke(void *blk, xo_t *ev) {
    id s = ((nxblk_t *)blk)->obj;
    nxst_t *st = s ? ((nxbox_t *)s)->p : 0;
    if (!ev || !st) return;
    if (ev->type == &_xpc_type_error) {
        const char *d = xpc_dictionary_get_string(ev, "XPCErrorDescription");
        int interrupted = d && strstr(d, "interrupted") != 0;
        nx_fire(interrupted ? st->on_int : st->on_inv);
        if (!interrupted) nx_fire(st->on_err);
    }
}
static void nx_server_invoke(void *blk, xo_t *ev) {
    id conn = ((nxblk_t *)blk)->obj;
    if (!conn || !ev || ev->type != &_xpc_type_dictionary) return;
    nxbox_t *b = (nxbox_t *)conn;
    if (!b->e) {
        nxst_t *st = nx_ensure(conn);
        if (st && st->npend < 4) {
            u32 rid = (st->xpc && IS_CONN(st->xpc)) ? st->xpc->u.conn->inbound_reply : 0;
            st->pend_rid[st->npend] = rid;
            st->pend[st->npend++] = (xo_t *)objc_retain((id)ev);
        }
        return;
    }
    nx_call_export(conn, ev, 0, 0);
}
static void nx_drain(id conn) {
    nxst_t *st = ((nxbox_t *)conn)->p;
    if (!st) return;
    int n = st->npend;
    if (n > 4) n = 4;
    xo_t *msgs[4];
    u32 rids[4];
    st->npend = 0;
    for (int i = 0; i < n; i++) {
        msgs[i] = st->pend[i];
        rids[i] = st->pend_rid[i];
        st->pend[i] = 0;
    }
    for (int i = 0; i < n; i++) {
        nx_call_export(conn, msgs[i], 1, rids[i]);
        if (msgs[i]) objc_release((id)msgs[i]);
    }
}
static void nx_listener_invoke(void *blk, xo_t *ev) {
    id listener = ((nxblk_t *)blk)->obj;
    if (!listener || !ev || ev->type != &_xpc_type_connection) return;
    cx_class_t *C = cx_class_named("NSXPCConnection");
    if (!C) return;
    id conn = cx_alloc_instance(C);
    if (!conn) return;
    nxst_t *st = nx_ensure(conn);
    st->kind = 1;
    st->xpc = (xo_t *)objc_retain((id)ev);
    void *h = nx_make_block(nx_server_invoke, conn, 0, 0);
    xpc_connection_set_event_handler(ev, h);
    _Block_release(h);
    id del = ((nxbox_t *)listener)->b;
    BOOL ok = NO;
    if (del) ok = ((BOOL (*)(id, SEL, id, id))objc_msgSend)(del, sel_registerName("listener:shouldAcceptNewConnection:"), listener, conn);
    nx_drain(conn);
    if (!ok) xpc_connection_cancel(ev);
}
static id nx_init_mach(id s, SEL c, id name, u64 options) {
    (void)c;
    nxbox_t *b = (nxbox_t *)s;
    if (b->a) objc_release(b->a);
    b->a = name ? objc_retain(name) : 0;
    b->i = (i64)options;
    return s;
}
static id nx_init_name(id s, SEL c, id name) { return nx_init_mach(s, c, name, 0); }
static id nx_with(id cls, SEL c, id name) {
    id o = cx_alloc_instance((cx_class_t *)cls);
    return o ? objc_autorelease(nx_init_name(o, c, name)) : 0;
}
static void nx_conn_resume(id s, SEL c) {
    (void)c;
    nxbox_t *b = (nxbox_t *)s;
    if (b->fl) return;
    b->fl = 1;
    nxst_t *st = nx_ensure(s);
    if (!st) return;
    if (st->kind == 1) return; /* o par já está no ar; o ouvinte pôs o handler */
    const char *name = b->a ? cx_cstr(b->a) : 0;
    if (!name || !name[0] || !strcmp(name, "(null)")) return;
    xo_t *conn = xpc_connection_create_mach_service(name, 0, 0);
    st->xpc = conn;
    void *h = nx_make_block(nx_client_invoke, s, 0, 0);
    xpc_connection_set_event_handler(conn, h);
    _Block_release(h);
    xpc_connection_resume(conn);
}
static void nx_listener_resume(id s, SEL c) {
    (void)c;
    nxbox_t *b = (nxbox_t *)s;
    if (b->fl) return;
    b->fl = 1;
    const char *name = b->a ? cx_cstr(b->a) : getenv("XPC_SERVICE_NAME");
    if (!name || !name[0]) return;
    nxst_t *st = nx_ensure(s);
    if (!st) return;
    st->kind = 2;
    xo_t *conn = xpc_connection_create_mach_service(name, 0, XPC_LISTENER);
    st->xpc = conn;
    void *h = nx_make_block(nx_listener_invoke, s, 0, 0);
    xpc_connection_set_event_handler(conn, h);
    _Block_release(h);
    xpc_connection_resume(conn);
}
static void nx_inv(id s, SEL c) {
    (void)c;
    nxbox_t *b = (nxbox_t *)s;
    b->fl = 0;
    nxst_t *st = b->p;
    if (st && st->xpc) xpc_connection_cancel(st->xpc);
    if (st) nx_fire(st->on_inv);
}
static void nx_set_iface(id s, SEL c, id iface) {
    (void)c;
    nxbox_t *b = (nxbox_t *)s;
    if (b->b) objc_release(b->b);
    b->b = iface ? objc_retain(iface) : 0;
}
static void nx_set_exp_iface(id s, SEL c, id iface) {
    (void)c;
    nxst_t *st = nx_ensure(s);
    if (!st) return;
    if (st->exp_iface) objc_release(st->exp_iface);
    st->exp_iface = iface ? objc_retain(iface) : 0;
}
static void nx_set_exp(id s, SEL c, id o) {
    (void)c;
    nxbox_t *b = (nxbox_t *)s;
    if (b->e) objc_release(b->e);
    b->e = o ? objc_retain(o) : 0;
}
static id nx_get_exp(id s, SEL c) { (void)c; return ((nxbox_t *)s)->e; }
static void nx_set_block(void **slot, void *blk) {
    if (*slot) _Block_release(*slot);
    *slot = blk ? _Block_copy(blk) : 0;
}
static void nx_set_invh(id s, SEL c, void *blk) { (void)c; nxst_t *st = nx_ensure(s); if (st) nx_set_block(&st->on_inv, blk); }
static void nx_set_inth(id s, SEL c, void *blk) { (void)c; nxst_t *st = nx_ensure(s); if (st) nx_set_block(&st->on_int, blk); }
static void nx_set_del(id s, SEL c, id d) {
    (void)c;
    nxbox_t *b = (nxbox_t *)s;
    if (b->b) objc_release(b->b);
    b->b = d ? objc_retain(d) : 0;
}
static cx_class_t *nx_proxy_cls;
static u32 nx_proxy_off;
static void nx_send(id proxy, SEL sel, id *args, int n) {
    id conn = *(id *)((u8 *)proxy + nx_proxy_off);
    nxst_t *st = conn ? ((nxbox_t *)conn)->p : 0;
    if (!st || !IS_CONN(st->xpc) || !st->xpc->u.conn->live) return;
    int reply_at = (n > 0 && nx_is_block(args[n - 1])) ? n - 1 : -1;
    xo_t *d = xpc_dictionary_create(0, 0, 0);
    if (!d) return;
    xpc_dictionary_set_int64(d, "_mos_nsxpc", 1);
    xpc_dictionary_set_string(d, "sel", sel_getName(sel));
    xo_t *arr = xpc_array_create(0, 0);
    for (int i = 0; i < n; i++) if (i != reply_at) {
        xo_t *v = nx_encode(args[i]);
        xpc_array_append_value(arr, v);
        if (v) xpc_release(v);
    }
    xpc_dictionary_set_value(d, "args", arr);
    xpc_release(arr);
    if (reply_at >= 0) {
        xpc_dictionary_set_int64(d, "reply", 1);
        void *h = nx_make_block(nx_user_reply_invoke, args[reply_at], 1, 0);
        xpc_connection_send_message_with_reply(st->xpc, d, 0, h);
        _Block_release(h);
    } else xpc_connection_send_message(st->xpc, d);
    xpc_release(d);
}
static void nx0(id s, SEL sel) { nx_send(s, sel, 0, 0); }
static void nx1(id s, SEL sel, id a) { id args[1] = { a }; nx_send(s, sel, args, 1); }
static void nx2(id s, SEL sel, id a, id b) { id args[2] = { a, b }; nx_send(s, sel, args, 2); }
static void nx3(id s, SEL sel, id a, id b, id c) { id args[3] = { a, b, c }; nx_send(s, sel, args, 3); }
static void nx4(id s, SEL sel, id a, id b, id c, id d) { id args[4] = { a, b, c, d }; nx_send(s, sel, args, 4); }
static BOOL nx_resolve(id cls, SEL cmd, SEL sel) {
    (void)cmd;
    int n = 0;
    for (const char *p = sel; p && *p; p++) if (*p == ':') n++;
    if (n > 4) return NO;
    IMP imps[5] = { (IMP)nx0, (IMP)nx1, (IMP)nx2, (IMP)nx3, (IMP)nx4 };
    if (class_addMethod((cx_class_t *)cls, sel, imps[n], "v@:")) return YES;
    return cx_responds((cx_class_t *)cls, sel);
}
static id nx_proxy(id s, SEL c) {
    (void)c;
    nxbox_t *b = (nxbox_t *)s;
    if (b->c) return b->c;
    if (!nx_proxy_cls) return 0;
    id p = cx_alloc_instance(nx_proxy_cls);
    if (!p) return 0;
    *(id *)((u8 *)p + nx_proxy_off) = objc_retain(s);
    b->c = p;
    return p;
}
static id nx_proxy_err(id s, SEL c, void *blk) {
    nxst_t *st = nx_ensure(s);
    if (st) nx_set_block(&st->on_err, blk);
    return nx_proxy(s, c);
}
static id nx_service_listener(id cls, SEL c) {
    (void)c;
    static id shared;
    if (!shared) {
        shared = cx_alloc_instance((cx_class_t *)cls);
        const char *n = getenv("XPC_SERVICE_NAME");
        if (shared && n) ((nxbox_t *)shared)->a = objc_retain(cx_str(n));
    }
    return shared;
}
static id nx_anon_listener(id cls, SEL c) { (void)c; return cx_alloc_instance((cx_class_t *)cls); }
static id nx_listener_init(id s, SEL c, id name) { return nx_init_name(s, c, name); }
static void nx_bind(void) {
    cx_class_t *C = cx_class_named("NSXPCConnection");
    cx_class_t *L = cx_class_named("NSXPCListener");
    if (C) {
        class_replaceMethod(C, sel_registerName("initWithServiceName:"), (IMP)nx_init_name, "@@:@");
        class_replaceMethod(C, sel_registerName("initWithMachServiceName:options:"), (IMP)nx_init_mach, "@@:@Q");
        class_replaceMethod(C->isa, sel_registerName("connectionWithServiceName:"), (IMP)nx_with, "@@:@");
        class_replaceMethod(C, sel_registerName("resume"), (IMP)nx_conn_resume, "v@:");
        class_replaceMethod(C, sel_registerName("invalidate"), (IMP)nx_inv, "v@:");
        class_replaceMethod(C, sel_registerName("setRemoteObjectInterface:"), (IMP)nx_set_iface, "v@:@");
        class_replaceMethod(C, sel_registerName("setExportedInterface:"), (IMP)nx_set_exp_iface, "v@:@");
        class_replaceMethod(C, sel_registerName("setExportedObject:"), (IMP)nx_set_exp, "v@:@");
        class_replaceMethod(C, sel_registerName("exportedObject"), (IMP)nx_get_exp, "@@:");
        class_replaceMethod(C, sel_registerName("remoteObjectProxy"), (IMP)nx_proxy, "@@:");
        class_replaceMethod(C, sel_registerName("remoteObjectProxyWithErrorHandler:"), (IMP)nx_proxy_err, "@@:@?");
        class_replaceMethod(C, sel_registerName("setInvalidationHandler:"), (IMP)nx_set_invh, "v@:@?");
        class_replaceMethod(C, sel_registerName("setInterruptionHandler:"), (IMP)nx_set_inth, "v@:@?");
    }
    if (L) {
        class_replaceMethod(L->isa, sel_registerName("serviceListener"), (IMP)nx_service_listener, "@@:");
        class_replaceMethod(L->isa, sel_registerName("anonymousListener"), (IMP)nx_anon_listener, "@@:");
        class_replaceMethod(L, sel_registerName("initWithMachServiceName:"), (IMP)nx_listener_init, "@@:@");
        class_replaceMethod(L, sel_registerName("setDelegate:"), (IMP)nx_set_del, "v@:@");
        class_replaceMethod(L, sel_registerName("resume"), (IMP)nx_listener_resume, "v@:");
        class_replaceMethod(L, sel_registerName("invalidate"), (IMP)nx_inv, "v@:");
    }
    cx_class_t *ns = cx_class_named("NSObject");
    if (!nx_proxy_cls && ns) {
        nx_proxy_cls = objc_allocateClassPair(ns, "MOSXPCProxy", 0);
        if (nx_proxy_cls) {
            u32 off = cx_instance_size(nx_proxy_cls);
            off = (off + 7u) & ~7u;
            nx_proxy_off = off;
            class_addIvar(nx_proxy_cls, "_conn", 8, 3, "@");
            class_addMethod(nx_proxy_cls->isa, sel_registerName("resolveInstanceMethod:"), (IMP)nx_resolve, "B@::");
            objc_registerClassPair(nx_proxy_cls);
        }
    }
}
__attribute__((constructor)) static void nx_ctor(void) { nx_bind(); }

/* ---------------------------------------------------------------- bytes entre pids (xpctransport.h)
 * Serviço bootstrap "com.mos.xpc.peer.<pid>".
 * call manda um xpc_pipe_routine. Dentro do listen, o send de volta para o pid de
 * origem vira o routine_reply (é o que axserver faz: trata o pedido e dá send).
 * send fora desse callback é datagrama, sem espera. Depois de fork o filho não
 * herda a thread nem o direito de receber: peer_ensure refaz o check_in. */
#define PEER_CAP 4096
static void (*peer_fn)(int from_pid, const void *bytes, int n, void *ctx);
static void *peer_ctx;
static unsigned peer_port;
static int peer_pid;
static volatile int peer_stop;
static int peer_thr_up;
static int peer_cap_on, peer_cap_from, peer_cap_sent, peer_cap_n;
static unsigned char *peer_cap_buf;

static int peer_xmit(int pid, const void *bytes, int n) {
    if (pid <= 0 || n < 0 || (n && !bytes)) return CX_EINVAL;
    if (n > PEER_CAP) return CX_EINVAL;
    char svc[64];
    snprintf(svc, sizeof svc, "com.mos.xpc.peer.%d", pid);
    unsigned port = 0;
    if (bootstrap_look_up(bootstrap_port, svc, &port) != 0 || !port) return CX_ECONNREFUSED;
    xo_t *d = xpc_dictionary_create(0, 0, 0);
    if (!d) { mach_port_deallocate(0x103u, port); return CX_ENOMEM; }
    xpc_dictionary_set_int64(d, "from", getpid());
    if (n) xpc_dictionary_set_data(d, "b", bytes, (size_t)n);
    int kr = xp_msg_send(port, XP_COPY_SEND, 0, 0, XP_PIPE, 0, d);
    xpc_release(d);
    mach_port_deallocate(0x103u, port);
    return kr ? pipe_errno(kr) : 0;
}
static void *peer_thread(void *arg) {
    (void)arg;
    int mine = peer_pid;
    while (!peer_stop && peer_port && getpid() == mine) {
        xo_t *msg = 0;
        if (xpc_pipe_receive(peer_port, (xpc_object_t *)&msg) != 0 || !msg) continue;
        const void *b = 0;
        size_t n = 0;
        int from = 0;
        unsigned reply_port = 0;
        if (msg->type == &_xpc_type_dictionary) {
            b = xpc_dictionary_get_data(msg, "b", &n);
            from = (int)xpc_dictionary_get_int64(msg, "from");
            reply_port = pipe_peek(msg);
        }
        void (*fn)(int, const void *, int, void *) = peer_fn;
        void *ctx = peer_ctx;
        if (reply_port) {
            peer_cap_on = 1;
            peer_cap_from = from;
            peer_cap_sent = 0;
            free(peer_cap_buf);
            peer_cap_buf = 0;
            peer_cap_n = 0;
            if (fn) fn(from, b, (int)n, ctx);
            if (peer_cap_sent) {
                xo_t *rep = xpc_dictionary_create_reply(msg);
                if (rep) {
                    xpc_dictionary_set_int64(rep, "from", getpid());
                    if (peer_cap_n && peer_cap_buf) xpc_dictionary_set_data(rep, "b", peer_cap_buf, (size_t)peer_cap_n);
                    xpc_pipe_routine_reply(rep);
                    xpc_release(rep);
                }
            } else {
                unsigned p = pipe_take(msg);
                if (p) mach_port_deallocate(0x103u, p);
            }
            free(peer_cap_buf);
            peer_cap_buf = 0;
            peer_cap_on = 0;
        } else if (fn) fn(from, b, (int)n, ctx);
        if (!is_static(msg)) objc_release((id)msg);
    }
    return 0;
}
static int peer_ensure(void) {
    int pid = getpid();
    if (peer_port && peer_thr_up && peer_pid == pid) return 0;
    peer_fn = 0;
    peer_ctx = 0;
    peer_port = 0;
    peer_thr_up = 0;
    peer_pid = pid;
    char svc[64];
    snprintf(svc, sizeof svc, "com.mos.xpc.peer.%d", pid);
    unsigned port = 0;
    if (bootstrap_check_in(bootstrap_port, svc, &port) != 0 || !port) return -1;
    peer_port = port;
    unsigned long tid = 0;
    if (pthread_create(&tid, 0, peer_thread, 0) != 0) {
        peer_port = 0;
        return -1;
    }
    peer_thr_up = 1;
    return 0;
}
int cx_xpc_peer_ready(void) { return peer_ensure() == 0; }
int cx_xpc_peer_listen(void (*fn)(int from_pid, const void *bytes, int n, void *ctx), void *ctx) {
    if (peer_ensure() != 0) return CX_ECONNREFUSED;
    peer_fn = fn;
    peer_ctx = ctx;
    return 0;
}
int cx_xpc_peer_send(int pid, const void *bytes, int n) {
    if (peer_cap_on && pid == peer_cap_from && !peer_cap_sent) {
        if (n < 0 || n > PEER_CAP || (n && !bytes)) return CX_EINVAL;
        if (n) {
            peer_cap_buf = malloc((size_t)n);
            if (!peer_cap_buf) return CX_ENOMEM;
            memcpy(peer_cap_buf, bytes, (size_t)n);
        }
        peer_cap_n = n;
        peer_cap_sent = 1;
        return 0;
    }
    return peer_xmit(pid, bytes, n);
}
int cx_xpc_peer_call(int pid, const void *req, int n, void *reply, int cap, int *out_n) {
    unsigned port = 0;
    char svc[64];
    if (out_n) *out_n = 0;
    if (pid <= 0 || cap < 0 || n < 0 || n > PEER_CAP || (n && !req)) return CX_EINVAL;
    snprintf(svc, sizeof svc, "com.mos.xpc.peer.%d", pid);
    for (int i = 0; i < 2000; i++) {
        if (bootstrap_look_up(bootstrap_port, svc, &port) == 0 && port) break;
        port = 0;
        usleep(1000);
    }
    if (!port) return CX_ECONNREFUSED;
    void *pipe = xpc_pipe_create_from_port(port, 0);
    xo_t *d = xpc_dictionary_create(0, 0, 0);
    xo_t *rep = 0;
    int rc = CX_ENOMEM;
    if (pipe && d) {
        xpc_dictionary_set_int64(d, "from", getpid());
        if (n) xpc_dictionary_set_data(d, "b", req, (size_t)n);
        rc = xpc_pipe_routine(pipe, d, &rep);
    }
    if (d) xpc_release(d);
    if (rc == 0 && rep && rep->type == &_xpc_type_dictionary) {
        size_t ln = 0;
        const void *b = xpc_dictionary_get_data(rep, "b", &ln);
        int copy = (int)ln;
        if (copy > cap) copy = cap;
        if (copy < 0) copy = 0;
        if (reply && copy && b) memcpy(reply, b, (size_t)copy);
        if (out_n) *out_n = copy;
    }
    if (rep) xpc_release(rep);
    mach_port_deallocate(0x103u, port);
    free(pipe);
    return rc;
}

/* ================================================================ o resto da API (macOS 14/15) e a SPI da libxpc
 * Tudo em cima dos mesmos objetos e das mesmas conexões Mach de cima. O que o mOS não tem (assinatura de código,
 * entitlements por processo, coalizões, sessões de usuário múltiplas) está dito em cada bloco, com o erro que a
 * API documenta. */
void dispatch_async(void *q, void *block);
int asprintf(char **out, const char *fmt, ...);
int mach_port_mod_refs(unsigned task, unsigned name, int right, int delta);
int mach_port_insert_right(unsigned task, unsigned name, unsigned poly, int type);
u64 mach_absolute_time(void);
int kill(int pid, int sig);
unsigned getuid(void);
int proc_pidpath(int pid, void *buf, u32 size);
void *SecTaskCreateFromSelf(void *allocator);
void *SecTaskCopyValueForEntitlement(void *task, void *entitlement, void **error);
id cx_plist_parse(const u8 *b, u64 n);
void *vproc_transaction_begin(void *vp);
void vproc_transaction_end(void *vp, void *t);
size_t vproc_transaction_count(void);

#define CX_ENOENT 2
#define CX_ESRCH 3
#define CX_EPERM 1
#define CX_EAGAIN 35
#define CX_ENOTSUP 45
#define CALL_BLOCK0(b) ((void (*)(void *))((blk_t *)(b))->invoke)((b))
#define CALL_BLOCK2(b, x, y) ((void (*)(void *, void *, void *))((blk_t *)(b))->invoke)((b), (x), (y))
#define CALL_BLOCK3(b, x, y, z) ((void (*)(void *, void *, void *, void *))((blk_t *)(b))->invoke)((b), (x), (y), (z))

/* bloco no heap sem capturas retidas: invoke(bloco, arg) com um ponteiro de contexto */
typedef struct { void *isa; int flags, reserved; void *invoke; nx_bdesc_t *desc; void *ctx; } xblk_t;
static nx_bdesc_t xb_desc = { 0, sizeof(xblk_t), 0, 0 };
static void *xb_new(void *invoke, void *ctx) {
    xblk_t *b = calloc(1, sizeof *b);
    if (!b) return 0;
    b->isa = cx_class_named("__NSMallocBlock__");
    b->flags = (1 << 24) | 2;
    b->invoke = invoke;
    b->desc = &xb_desc;
    b->ctx = ctx;
    return b;
}
static void x_sleep_ms(u64 ms) { while (ms) { u64 s = ms > 1000 ? 1000 : ms; usleep((unsigned)(s * 1000)); ms -= s; } }

/* ---------------------------------------------------------------- rich error (xpc/rich_error.h) */
static xo_t *xrich_new(const char *desc, int can_retry) {
    fix_statics();
    xo_t *e = xnew(&_xpc_type_rich_error);
    if (!e) return 0;
    e->u.x.s = strdup(desc ? desc : "");
    e->u.x.n = e->u.x.s ? strlen(e->u.x.s) : 0;
    e->u.x.aux = can_retry ? 1 : 0;
    return e;
}
static void xrich_out(xo_t **out, const char *desc, int can_retry) { if (out) *out = xrich_new(desc, can_retry); }
/* erro de conexão -> rich error: INTERRUPTED pode tentar de novo (o serviço volta pelo launchd), INVALID não */
static xo_t *xrich_from_event(xo_t *ev) {
    const char *d = ev && ev->type == &_xpc_type_error ? xpc_dictionary_get_string(ev, "XPCErrorDescription") : 0;
    return xrich_new(d ? d : "Connection invalid", ev == &_xpc_error_connection_interrupted);
}
char *xpc_rich_error_copy_description(xpc_object_t e) {
    return e && e->type == &_xpc_type_rich_error && e->u.x.s ? strdup(e->u.x.s) : 0;
}
Boolean xpc_rich_error_can_retry(xpc_object_t e) { return e && e->type == &_xpc_type_rich_error ? (Boolean)(e->u.x.aux & 1) : 0; }

/* ---------------------------------------------------------------- entitlements e requisitos do par
 * O mOS não tem AMFI nem entitlements por binário: a política é a de SecTaskCopyValueForEntitlement (mach.c), igual
 * para todo processo (JIT, biblioteca do bundle, rede: concedidos; o resto ausente). Os binários não têm Team ID nem
 * identidade de plataforma (csops: ADHOC), então esses requisitos nunca casam. */
static xo_t *x_entitlement_value(const char *key) {
    if (!key) return 0;
    void *task = SecTaskCreateFromSelf(0);
    void *v = task ? SecTaskCopyValueForEntitlement(task, cx_str(key), 0) : 0;
    if (!v) return 0;
    objc_release((id)v);
    return xpc_bool_create(1);
}
static const char *const x_granted_ents[] = {
    "com.apple.security.get-task-allow", "com.apple.security.network.client", "com.apple.security.network.server",
    "com.apple.security.cs.allow-jit", "com.apple.security.cs.allow-unsigned-executable-memory",
    "com.apple.security.cs.disable-library-validation", "com.apple.security.cs.allow-dyld-environment-variables",
};
static xo_t *x_entitlements_dict(void) {
    xo_t *d = xpc_dictionary_create(0, 0, 0);
    for (size_t i = 0; d && i < sizeof x_granted_ents / sizeof x_granted_ents[0]; i++)
        if (x_entitlement_value(x_granted_ents[i])) xpc_dictionary_set_bool(d, x_granted_ents[i], 1);
    return d;
}
xpc_object_t xpc_copy_entitlement_for_self(const char *key) { return x_entitlement_value(key); }
xpc_object_t xpc_copy_entitlements_for_self(void) { return x_entitlements_dict(); }
xpc_object_t xpc_copy_entitlements_for_pid(int pid) { return pid > 0 ? x_entitlements_dict() : 0; }
xpc_object_t xpc_copy_entitlement_for_token(const char *key, const void *token) { return token ? x_entitlement_value(key) : 0; }
xpc_object_t _xpc_runtime_get_self_entitlements(void) { return x_entitlements_dict(); }
xpc_object_t xpc_connection_copy_entitlement_value(xpc_connection_t c, const char *key) {
    return IS_CONN(c) ? x_entitlement_value(key) : 0;
}

enum { PR_ENT_EXISTS = 1, PR_ENT_VALUE, PR_TEAM, PR_PLATFORM, PR_LWCR };
static xo_t *xpr_new(int kind, const char *s, xo_t *val) {
    fix_statics();
    xo_t *o = xnew(&x_type_peer_req);
    if (!o) return 0;
    o->u.x.aux = (u64)kind;
    o->u.x.s = s ? strdup(s) : 0;
    o->u.x.n = o->u.x.s ? strlen(o->u.x.s) : 0;
    o->u.x.sub = val ? xpc_copy(val) : 0;
    return o;
}
xpc_object_t xpc_peer_requirement_create_entitlement_exists(const char *ent, xo_t **err) {
    if (!ent) { xrich_out(err, "Invalid entitlement", 0); return 0; }
    return xpr_new(PR_ENT_EXISTS, ent, 0);
}
xpc_object_t xpc_peer_requirement_create_entitlement_matches_value(const char *ent, xpc_object_t value, xo_t **err) {
    if (!ent || !value) { xrich_out(err, "Invalid entitlement or value", 0); return 0; }
    return xpr_new(PR_ENT_VALUE, ent, value);
}
xpc_object_t xpc_peer_requirement_create_team_identity(const char *ident, xo_t **err) { (void)err; return xpr_new(PR_TEAM, ident, 0); }
xpc_object_t xpc_peer_requirement_create_platform_identity(const char *ident, xo_t **err) { (void)err; return xpr_new(PR_PLATFORM, ident, 0); }
xpc_object_t xpc_peer_requirement_create_lwcr(xpc_object_t lwcr, xo_t **err) {
    if (!lwcr || lwcr->type != &_xpc_type_dictionary) { xrich_out(err, "Lightweight code requirement must be a dictionary", 0); return 0; }
    return xpr_new(PR_LWCR, 0, lwcr);
}
static int xpr_match(xo_t *req, const char **why) {
    switch ((int)req->u.x.aux) {
    case PR_ENT_EXISTS:
        if (x_entitlement_value(req->u.x.s)) return 1;
        *why = "Peer does not have the required entitlement";
        return 0;
    case PR_ENT_VALUE: {
        xo_t *v = x_entitlement_value(req->u.x.s);
        if (v && xpc_equal(v, req->u.x.sub)) return 1;
        *why = "Peer entitlement value does not match";
        return 0;
    }
    default:
        *why = "Peer has no code signature (no Team ID or platform identity on mOS)";
        return 0;
    }
}
Boolean xpc_peer_requirement_match_received_message(xpc_object_t req, xpc_object_t msg, xo_t **err) {
    if (!req || req->type != &x_type_peer_req) { xrich_out(err, "Invalid peer requirement", 0); return 0; }
    if (!msg || !xmeta_get(msg, 0, 0, 0)) { xrich_out(err, "Message was not received from a peer", 0); return 0; }
    const char *why = 0;
    if (xpr_match(req, &why)) return 1;
    xrich_out(err, why, 0);
    return 0;
}
Boolean _xpc_peer_requirement_match_token(xpc_object_t req, const void *token, xo_t **err) {
    if (!req || req->type != &x_type_peer_req || !token) { xrich_out(err, "Invalid peer requirement or token", 0); return 0; }
    const char *why = 0;
    if (xpr_match(req, &why)) return 1;
    xrich_out(err, why, 0);
    return 0;
}
/* o requisito fica na conexão (o par aparece em xpc_connection_copy_invalidation_reason se a conexão cair). O mOS
 * não recusa o par por ele, como set_peer_code_signing_requirement acima: sem assinatura, todo par seria recusado. */
static int conn_set_req(xpc_connection_t c, xo_t *req) {
    if (!IS_CONN(c) || !req) { if (req) xpc_release(req); return CX_EINVAL; }
    if (c->u.conn->peer_req) xpc_release(c->u.conn->peer_req);
    c->u.conn->peer_req = req;
    return 0;
}
int xpc_connection_set_peer_entitlement_exists_requirement(xpc_connection_t c, const char *ent) {
    return ent ? conn_set_req(c, xpr_new(PR_ENT_EXISTS, ent, 0)) : CX_EINVAL;
}
int xpc_connection_set_peer_entitlement_matches_value_requirement(xpc_connection_t c, const char *ent, xpc_object_t v) {
    return ent && v ? conn_set_req(c, xpr_new(PR_ENT_VALUE, ent, v)) : CX_EINVAL;
}
int xpc_connection_set_peer_team_identity_requirement(xpc_connection_t c, const char *ident) { return conn_set_req(c, xpr_new(PR_TEAM, ident, 0)); }
int xpc_connection_set_peer_platform_identity_requirement(xpc_connection_t c, const char *ident) { return conn_set_req(c, xpr_new(PR_PLATFORM, ident, 0)); }
int xpc_connection_set_peer_lightweight_code_requirement(xpc_connection_t c, xpc_object_t lwcr) {
    return lwcr ? conn_set_req(c, xpr_new(PR_LWCR, 0, lwcr)) : CX_EINVAL;
}
void xpc_connection_set_peer_requirement(xpc_connection_t c, xpc_object_t req) {
    if (req && req->type == &x_type_peer_req) conn_set_req(c, xpc_retain(req));
}
char *xpc_connection_copy_invalidation_reason(xpc_connection_t c) {
    return IS_CONN(c) && c->u.conn->invalid_reason ? strdup(c->u.conn->invalid_reason) : 0;
}

/* ---------------------------------------------------------------- xpc_session (xpc/session.h) sobre a conexão */
#define XPC_SESSION_CREATE_INACTIVE 1u
struct xsess {
    xo_t *conn;
    void *on_msg, *on_cancel;
    void *queue;
    int active, canceled, is_peer, rejected, cancel_sent;
    u8 instance[16];
    unsigned target_uid;
    xo_t *peer_req;
};
static void xsess_free(xo_t *o) {
    xsess_t *s = o->u.sess;
    if (!s) return;
    if (s->conn) objc_release((id)s->conn);
    if (s->on_msg) _Block_release(s->on_msg);
    if (s->on_cancel) _Block_release(s->on_cancel);
    if (s->peer_req) objc_release((id)s->peer_req);
    free(s);
}
static void sess_cancelled(xo_t *so, xo_t *ev) {
    xsess_t *s = so->u.sess;
    if (s->cancel_sent) return;
    s->cancel_sent = 1;
    s->canceled = 1;
    xo_t *re = xrich_from_event(ev);
    if (s->on_cancel && re) CALL_BLOCK1(s->on_cancel, re);
    if (re) xpc_release(re);
    xpc_connection_set_event_handler(s->conn, 0);   /* solta o bloco (e a referência que ele tem da sessão) */
}
/* eventos da conexão por baixo: mensagem -> incoming handler; INVALID -> cancel handler (uma vez). INTERRUPTED não
 * cancela: o próximo envio reabre a conexão com o serviço (xp_revive), como a sessão da libxpc */
static void sess_event(void *blk, xo_t *ev) {
    xo_t *so = (xo_t *)((nxblk_t *)blk)->obj;
    if (!so || !so->u.sess || !ev) return;
    xsess_t *s = so->u.sess;
    if (ev->type == &_xpc_type_error) {
        if (ev != &_xpc_error_connection_interrupted) sess_cancelled(so, ev);
        return;
    }
    if (s->on_msg) CALL_BLOCK1(s->on_msg, ev);
}
static xo_t *sess_wrap(xo_t *conn, int is_peer) {
    fix_statics();
    xo_t *so = xnew(&_xpc_type_session);
    if (!so) return 0;
    so->u.sess = calloc(1, sizeof(xsess_t));
    if (!so->u.sess) { objc_release((id)so); return 0; }
    so->u.sess->conn = (xo_t *)objc_retain((id)conn);
    so->u.sess->is_peer = is_peer;
    so->u.sess->queue = IS_CONN(conn) ? conn->u.conn->queue : 0;
    return so;
}
static void sess_attach(xo_t *so) {
    void *h = nx_make_block(sess_event, (id)so, 0, 0);
    if (h) { xpc_connection_set_event_handler(so->u.sess->conn, h); _Block_release(h); }
}
#define IS_SESS(s) ((s) && (s)->type == &_xpc_type_session && (s)->u.sess)
Boolean xpc_session_activate(xpc_object_t so, xo_t **err) {
    if (!IS_SESS(so)) { xrich_out(err, "Invalid session", 0); return 0; }
    xsess_t *s = so->u.sess;
    if (s->canceled) { xrich_out(err, "Session was cancelled", 0); return 0; }
    if (s->active) return 1;
    s->active = 1;
    xpc_connection_resume(s->conn);
    if (!s->conn->u.conn->live) {
        xrich_out(err, s->conn->u.conn->invalid_reason ? s->conn->u.conn->invalid_reason : "Connection invalid", 0);
        return 0;
    }
    return 1;
}
static xo_t *sess_create(const char *name, void *queue, u64 flags, xo_t **err) {
    if (err) *err = 0;
    if (!name || !name[0]) { xrich_out(err, "Invalid service name", 0); return 0; }
    xo_t *c = xpc_connection_create_mach_service(name, queue, 0);
    if (!c) { xrich_out(err, "Out of memory", 0); return 0; }
    xo_t *so = sess_wrap(c, 0);
    xpc_release(c);
    if (!so) { xrich_out(err, "Out of memory", 0); return 0; }
    sess_attach(so);
    if (!(flags & XPC_SESSION_CREATE_INACTIVE) && !xpc_session_activate(so, err)) {
        so->u.sess->canceled = 1;
        xpc_connection_cancel(so->u.sess->conn);
        xpc_connection_set_event_handler(so->u.sess->conn, 0);
        xpc_release(so);
        return 0;
    }
    return so;
}
/* serviço do bundle (Contents/XPCServices) ou serviço Mach do launchd: xp_connect procura nos dois */
xpc_object_t xpc_session_create_xpc_service(const char *name, void *queue, u64 flags, xo_t **err) { return sess_create(name, queue, flags, err); }
xpc_object_t xpc_session_create_mach_service(const char *name, void *queue, u64 flags, xo_t **err) { return sess_create(name, queue, flags, err); }
/* endpoint: o nome do serviço que ele leva (xpc_endpoint_create / um endpoint recebido numa mensagem) */
xpc_object_t xpc_session_create_xpc_endpoint(xpc_object_t ep, xo_t **err) {
    if (!ep || ep->type != &_xpc_type_endpoint || !ep->u.str.s) { xrich_out(err, "Invalid endpoint", 0); return 0; }
    return sess_create(ep->u.str.s, 0, 0, err);
}
void xpc_session_set_incoming_message_handler(xpc_object_t so, void *handler) {
    if (!IS_SESS(so)) return;
    if (so->u.sess->on_msg) _Block_release(so->u.sess->on_msg);
    so->u.sess->on_msg = handler ? _Block_copy(handler) : 0;
}
void xpc_session_set_cancel_handler(xpc_object_t so, void *handler) {
    if (!IS_SESS(so)) return;
    if (so->u.sess->on_cancel) _Block_release(so->u.sess->on_cancel);
    so->u.sess->on_cancel = handler ? _Block_copy(handler) : 0;
}
void xpc_session_set_target_queue(xpc_object_t so, void *q) {
    if (!IS_SESS(so)) return;
    so->u.sess->queue = q;
    xpc_connection_set_target_queue(so->u.sess->conn, q);
}
void xpc_session_cancel(xpc_object_t so) {
    if (!IS_SESS(so) || so->u.sess->canceled) return;
    so->u.sess->canceled = 1;
    xpc_connection_cancel(so->u.sess->conn);         /* conn_invalidate -> sess_event -> cancel handler */
    if (!so->u.sess->cancel_sent) sess_cancelled(so, XPC_ERROR_CONNECTION_INVALID);
}
xpc_object_t xpc_session_send_message(xpc_object_t so, xpc_object_t msg) {
    if (!IS_SESS(so) || !msg) return xrich_new("Invalid session or message", 0);
    xsess_t *s = so->u.sess;
    if (s->canceled) return xrich_new("Session was cancelled", 0);
    if (!s->active) return xrich_new("Session is not activated", 0);
    xpc_connection_send_message(s->conn, msg);
    if (!s->conn->u.conn->live) return xrich_new("Connection invalid", 0);
    return 0;
}
xpc_object_t xpc_session_send_message_with_reply_sync(xpc_object_t so, xpc_object_t msg, xo_t **err) {
    if (err) *err = 0;
    if (!IS_SESS(so) || !msg) { xrich_out(err, "Invalid session or message", 0); return 0; }
    xsess_t *s = so->u.sess;
    if (s->canceled || !s->active) { xrich_out(err, s->canceled ? "Session was cancelled" : "Session is not activated", 0); return 0; }
    xo_t *r = xpc_connection_send_message_with_reply_sync(s->conn, msg);
    if (!r || r->type == &_xpc_type_error) {
        if (err) *err = xrich_from_event(r);
        return 0;
    }
    return r;
}
/* o bloco do usuário recebe (reply, NULL) ou (NULL, rich error) */
static void sess_reply_invoke(void *blk, xo_t *reply) {
    void *user = ((nxblk_t *)blk)->obj;
    if (!user) return;
    if (!reply || reply->type == &_xpc_type_error) {
        xo_t *re = xrich_from_event(reply);
        CALL_BLOCK2(user, 0, re);
        if (re) xpc_release(re);
    } else CALL_BLOCK2(user, reply, 0);
}
void xpc_session_send_message_with_reply_async(xpc_object_t so, xpc_object_t msg, void *handler) {
    if (!handler) return;
    if (!IS_SESS(so) || !msg || so->u.sess->canceled || !so->u.sess->active) {
        xo_t *re = xrich_new(!IS_SESS(so) || !msg ? "Invalid session or message" : so->u.sess->canceled ? "Session was cancelled" : "Session is not activated", 0);
        CALL_BLOCK2(handler, 0, re);
        if (re) xpc_release(re);
        return;
    }
    void *h = nx_make_block(sess_reply_invoke, (id)handler, 1, 0);
    if (!h) return;
    xpc_connection_send_message_with_reply(so->u.sess->conn, msg, so->u.sess->queue, h);
    _Block_release(h);
}
char *xpc_session_copy_description(xpc_object_t so) {
    if (!IS_SESS(so)) return 0;
    xsess_t *s = so->u.sess;
    const char *n = IS_CONN(s->conn) && s->conn->u.conn->name ? s->conn->u.conn->name : "(peer)";
    char *out = 0;
    asprintf(&out, "<xpc_session: { name = %s, peer = %d, active = %d, cancelled = %d, pid = %d }>", n, s->is_peer,
             s->active, s->canceled, IS_CONN(s->conn) ? s->conn->u.conn->peer_pid : 0);
    return out;
}
int xpc_session_set_peer_code_signing_requirement(xpc_object_t so, const char *req) {
    if (!IS_SESS(so) || !req) return CX_EINVAL;
    return xpc_connection_set_peer_code_signing_requirement(so->u.sess->conn, req);
}
void xpc_session_set_peer_requirement(xpc_object_t so, xpc_object_t req) {
    if (!IS_SESS(so) || !req || req->type != &x_type_peer_req) return;
    if (so->u.sess->peer_req) xpc_release(so->u.sess->peer_req);
    so->u.sess->peer_req = xpc_retain(req);
    xpc_connection_set_peer_requirement(so->u.sess->conn, req);
}
void xpc_session_set_instance(xpc_object_t so, const u8 *uuid) { if (IS_SESS(so) && uuid) memcpy(so->u.sess->instance, uuid, 16); }
void xpc_session_set_target_user_session_uid(xpc_object_t so, unsigned uid) { if (IS_SESS(so)) so->u.sess->target_uid = uid; }
/* ponte do overlay Swift (XPCSession <-> xpc_connection_t) */
xpc_object_t _xpc_session_create_from_connection_4SWIFT(xpc_connection_t c) {
    if (!IS_CONN(c)) return 0;
    xo_t *so = sess_wrap(c, c->u.conn->is_peer);
    if (!so) return 0;
    so->u.sess->active = c->u.conn->resumed;
    sess_attach(so);
    return so;
}
xpc_connection_t _xpc_session_extract_connection_4SWIFT(xpc_object_t so) { return IS_SESS(so) ? xpc_retain(so->u.sess->conn) : 0; }
void _xpc_session_get_peer_audit_token_4SWIFT(xpc_object_t so, void *tok) {
    if (IS_SESS(so)) xpc_connection_get_audit_token(so->u.sess->conn, tok);
    else if (tok) memset(tok, 0, 32);
}

/* ---------------------------------------------------------------- xpc_listener (xpc/listener.h)
 * Ouvinte de nome Mach (bootstrap_check_in). Cada cliente novo vira uma sessão par: o handler do usuário recebe a
 * sessão antes de qualquer mensagem (as que chegarem antes ficam em early[] da conexão e saem quando o bloco da
 * sessão é instalado, com o id de resposta). xpc_listener_reject_peer dentro do handler recusa o par. */
#define XPC_LISTENER_CREATE_INACTIVE 1u
struct xlis {
    xo_t *conn;
    void *on_session;
    void *queue;
    int active, canceled;
    xo_t *peer_req;
};
static void xlis_free(xo_t *o) {
    xlis_t *l = o->u.lis;
    if (!l) return;
    if (l->conn) objc_release((id)l->conn);
    if (l->on_session) _Block_release(l->on_session);
    if (l->peer_req) objc_release((id)l->peer_req);
    free(l);
}
#define IS_LIS(l) ((l) && (l)->type == &x_type_listener && (l)->u.lis)
static void lis_event(void *blk, xo_t *ev) {
    xo_t *lo = (xo_t *)((nxblk_t *)blk)->obj;
    if (!IS_LIS(lo) || !ev) return;
    xlis_t *l = lo->u.lis;
    if (ev->type != &_xpc_type_connection) {
        if (ev->type == &_xpc_type_error && ev != &_xpc_error_connection_interrupted) l->canceled = 1;
        return;
    }
    xo_t *peer = sess_wrap(ev, 1);
    if (!peer) { xpc_connection_cancel(ev); return; }
    peer->u.sess->active = 1;
    if (l->on_session) CALL_BLOCK1(l->on_session, peer);
    if (peer->u.sess->rejected) {
        peer->u.sess->canceled = 1;
        xpc_connection_cancel(ev);
    } else sess_attach(peer);                     /* entrega o que chegou antes (early[]) */
    xpc_release(peer);
}
Boolean xpc_listener_activate(xpc_object_t lo, xo_t **err) {
    if (!IS_LIS(lo)) { xrich_out(err, "Invalid listener", 0); return 0; }
    xlis_t *l = lo->u.lis;
    if (l->canceled) { xrich_out(err, "Listener was cancelled", 0); return 0; }
    if (l->active) return 1;
    l->active = 1;
    xpc_connection_resume(l->conn);
    if (!l->conn->u.conn->live) {
        xrich_out(err, "Could not check in the service name with the bootstrap server", 0);
        return 0;
    }
    return 1;
}
static unsigned x_anon_seq;
static xo_t *lis_create(const char *service, void *queue, u64 flags, void *handler, xo_t **err) {
    if (err) *err = 0;
    char anon[96];
    if (!service) {                               /* ouvinte anônimo: um nome único deste processo no bootstrap */
        snprintf(anon, sizeof anon, "com.mos.xpc.anonymous.%d.%u", getpid(), __sync_add_and_fetch(&x_anon_seq, 1));
        service = anon;
    }
    if (!handler) { xrich_out(err, "An incoming session handler is required", 0); return 0; }
    fix_statics();
    xo_t *lo = xnew(&x_type_listener);
    if (!lo) { xrich_out(err, "Out of memory", 0); return 0; }
    lo->u.lis = calloc(1, sizeof(xlis_t));
    xo_t *c = lo->u.lis ? xpc_connection_create_mach_service(service, queue, XPC_LISTENER) : 0;
    if (!c) { xpc_release(lo); xrich_out(err, "Out of memory", 0); return 0; }
    lo->u.lis->conn = c;
    lo->u.lis->queue = queue;
    lo->u.lis->on_session = _Block_copy(handler);
    void *h = nx_make_block(lis_event, (id)lo, 0, 0);
    if (h) { xpc_connection_set_event_handler(c, h); _Block_release(h); }
    if (!(flags & XPC_LISTENER_CREATE_INACTIVE) && !xpc_listener_activate(lo, err)) {
        xpc_connection_cancel(c);
        xpc_connection_set_event_handler(c, 0);
        xpc_release(lo);
        return 0;
    }
    return lo;
}
xpc_object_t xpc_listener_create(const char *service, void *queue, u64 flags, void *handler, xo_t **err) {
    if (!service || !service[0]) { xrich_out(err, "Invalid service name", 0); return 0; }
    return lis_create(service, queue, flags, handler, err);
}
xpc_object_t xpc_listener_create_anonymous(void *queue, u64 flags, void *handler, xo_t **err) { return lis_create(0, queue, flags, handler, err); }
xpc_object_t xpc_listener_create_endpoint(xpc_object_t lo) { return IS_LIS(lo) ? xpc_endpoint_create(lo->u.lis->conn) : 0; }
void xpc_listener_cancel(xpc_object_t lo) {
    if (!IS_LIS(lo) || lo->u.lis->canceled) return;
    lo->u.lis->canceled = 1;
    xpc_connection_cancel(lo->u.lis->conn);
    xpc_connection_set_event_handler(lo->u.lis->conn, 0);
}
void xpc_listener_reject_peer(xpc_object_t peer, const char *reason) {
    if (!IS_SESS(peer) || !peer->u.sess->is_peer) return;
    peer->u.sess->rejected = 1;
    xconn_t *k = IS_CONN(peer->u.sess->conn) ? peer->u.sess->conn->u.conn : 0;
    if (k && !k->invalid_reason) k->invalid_reason = strdup(reason ? reason : "Peer rejected by the listener");
}
char *xpc_listener_copy_description(xpc_object_t lo) {
    if (!IS_LIS(lo)) return 0;
    char *out = 0;
    asprintf(&out, "<xpc_listener: { name = %s, active = %d, cancelled = %d }>",
             lo->u.lis->conn->u.conn->name ? lo->u.lis->conn->u.conn->name : "(anonymous)", lo->u.lis->active, lo->u.lis->canceled);
    return out;
}
int xpc_listener_set_peer_code_signing_requirement(xpc_object_t lo, const char *req) {
    return IS_LIS(lo) && req ? xpc_connection_set_peer_code_signing_requirement(lo->u.lis->conn, req) : CX_EINVAL;
}
void xpc_listener_set_peer_requirement(xpc_object_t lo, xpc_object_t req) {
    if (!IS_LIS(lo) || !req || req->type != &x_type_peer_req) return;
    if (lo->u.lis->peer_req) xpc_release(lo->u.lis->peer_req);
    lo->u.lis->peer_req = xpc_retain(req);
}
/* SPI: ouvinte por nome (anônimo com nome NULL, como xpc_listener_create_anonymous) */
xpc_connection_t xpc_connection_create_listener(const char *name, void *queue) {
    char anon[96];
    if (!name) {
        snprintf(anon, sizeof anon, "com.mos.xpc.anonymous.%d.%u", getpid(), __sync_add_and_fetch(&x_anon_seq, 1));
        name = anon;
    }
    return conn_new(name, queue, XPC_LISTENER);
}
xpc_connection_t _xpc_connection_create_internal_listener(const char *name, void *queue) { return xpc_connection_create_listener(name, queue); }

/* ---------------------------------------------------------------- xpc_activity (xpc/activity.h)
 * As chaves dos critérios: o mesmo texto que o plist do launchd usa em LaunchEvents/com.apple.xpc.activity. Os
 * intervalos são segundos. As chaves de coalizão são as do dicionário de xpc_coalition_copy_info, mais abaixo. */
const char *const XPC_ACTIVITY_ALLOW_BATTERY = "AllowBattery";
const char *const XPC_ACTIVITY_APP_REFRESH = "AppRefresh";
const char *const XPC_ACTIVITY_COMMUNICATES_WITH_PAIRED_DEVICE = "CommunicatesWithPairedDevice";
const char *const XPC_ACTIVITY_CPU_INTENSIVE = "CPUIntensive";
const char *const XPC_ACTIVITY_DELAY = "Delay";
const char *const XPC_ACTIVITY_DESIRED_MOTION_STATE = "DesiredMotionState";
const char *const XPC_ACTIVITY_DISK_INTENSIVE = "DiskIntensive";
const char *const XPC_ACTIVITY_DO_IT_LATER = "DoItLater";
const char *const XPC_ACTIVITY_DUET_ACTIVITY_SCHEDULER_DATA = "DuetActivitySchedulerData";
const char *const XPC_ACTIVITY_DUET_ATTRIBUTE_COST = "DuetAttributeCost";
const char *const XPC_ACTIVITY_DUET_ATTRIBUTE_NAME = "DuetAttributeName";
const char *const XPC_ACTIVITY_DUET_ATTRIBUTE_VALUE = "DuetAttributeValue";
const char *const XPC_ACTIVITY_DUET_RELATED_APPLICATIONS = "DuetRelatedApplications";
const char *const XPC_ACTIVITY_EXCLUSIVE = "Exclusive";
const char *const XPC_ACTIVITY_EXPECTED_DURATION = "ExpectedDuration";
const char *const XPC_ACTIVITY_GRACE_PERIOD = "GracePeriod";
const char *const XPC_ACTIVITY_GROUP_CONCURRENCY_LIMIT = "GroupConcurrencyLimit";
const char *const XPC_ACTIVITY_GROUP_NAME = "GroupName";
const char *const XPC_ACTIVITY_INTERVAL = "Interval";
const i64 XPC_ACTIVITY_INTERVAL_15_MIN = 900;
const i64 XPC_ACTIVITY_INTERVAL_1_DAY = 86400;
const i64 XPC_ACTIVITY_INTERVAL_1_HOUR = 3600;
const i64 XPC_ACTIVITY_INTERVAL_1_MIN = 60;
const i64 XPC_ACTIVITY_INTERVAL_30_MIN = 1800;
const i64 XPC_ACTIVITY_INTERVAL_4_HOURS = 14400;
const i64 XPC_ACTIVITY_INTERVAL_5_MIN = 300;
const i64 XPC_ACTIVITY_INTERVAL_7_DAYS = 604800;
const i64 XPC_ACTIVITY_INTERVAL_8_HOURS = 28800;
const char *const XPC_ACTIVITY_INVOLVED_PROCESSES = "InvolvedProcesses";
const char *const XPC_ACTIVITY_MAY_REBOOT_DEVICE = "MayRebootDevice";
const char *const XPC_ACTIVITY_MEMORY_INTENSIVE = "MemoryIntensive";
const char *const XPC_ACTIVITY_MOTION_STATE_AUTOMOTIVE = "Automotive";
const char *const XPC_ACTIVITY_MOTION_STATE_AUTOMOTIVE_MOVING = "AutomotiveMoving";
const char *const XPC_ACTIVITY_MOTION_STATE_AUTOMOTIVE_STATIONARY = "AutomotiveStationary";
const char *const XPC_ACTIVITY_MOTION_STATE_CYCLING = "Cycling";
const char *const XPC_ACTIVITY_MOTION_STATE_RUNNING = "Running";
const char *const XPC_ACTIVITY_MOTION_STATE_STATIONARY = "Stationary";
const char *const XPC_ACTIVITY_MOTION_STATE_WALKING = "Walking";
const char *const XPC_ACTIVITY_NETWORK_DOWNLOAD_SIZE = "NetworkDownloadSize";
const char *const XPC_ACTIVITY_NETWORK_TRANSFER_BIDIRECTIONAL = "NetworkTransferBidirectional";
const char *const XPC_ACTIVITY_NETWORK_TRANSFER_DIRECTION = "NetworkTransferDirection";
const char *const XPC_ACTIVITY_NETWORK_TRANSFER_DIRECTION_DOWNLOAD = "Download";
const char *const XPC_ACTIVITY_NETWORK_TRANSFER_DIRECTION_UPLOAD = "Upload";
const char *const XPC_ACTIVITY_NETWORK_TRANSFER_ENDPOINT = "NetworkTransferEndpoint";
const char *const XPC_ACTIVITY_NETWORK_TRANSFER_PARAMETERS = "NetworkTransferParameters";
const char *const XPC_ACTIVITY_NETWORK_TRANSFER_SIZE = "NetworkTransferSize";
const char *const XPC_ACTIVITY_NETWORK_UPLOAD_SIZE = "NetworkUploadSize";
const char *const XPC_ACTIVITY_POST_INSTALL = "PostInstall";
const char *const XPC_ACTIVITY_POWER_NAP = "PowerNap";
const char *const XPC_ACTIVITY_PREVENT_DEVICE_SLEEP = "PreventDeviceSleep";
const char *const XPC_ACTIVITY_PRIORITY = "Priority";
const char *const XPC_ACTIVITY_PRIORITY_MAINTENANCE = "Maintenance";
const char *const XPC_ACTIVITY_PRIORITY_UTILITY = "Utility";
const char *const XPC_ACTIVITY_RANDOM_INITIAL_DELAY = "RandomInitialDelay";
const char *const XPC_ACTIVITY_REPEATING = "Repeating";
const char *const XPC_ACTIVITY_REPLY_ENDPOINT = "ReplyEndpoint";
const char *const XPC_ACTIVITY_REQUIRES_BUDDY_COMPLETE = "RequiresBuddyComplete";
const char *const XPC_ACTIVITY_REQUIRES_CLASS_A = "RequiresClassA";
const char *const XPC_ACTIVITY_REQUIRES_CLASS_B = "RequiresClassB";
const char *const XPC_ACTIVITY_REQUIRES_CLASS_C = "RequiresClassC";
const char *const XPC_ACTIVITY_REQUIRE_BATTERY_LEVEL = "RequireBatteryLevel";
const char *const XPC_ACTIVITY_REQUIRE_HDD_SPINNING = "RequireHDDSpinning";
const char *const XPC_ACTIVITY_REQUIRE_INEXPENSIVE_NETWORK_CONNECTIVITY = "RequireInexpensiveNetworkConnectivity";
const char *const XPC_ACTIVITY_REQUIRE_NETWORK_CONNECTIVITY = "RequireNetworkConnectivity";
const char *const XPC_ACTIVITY_REQUIRE_SCREEN_SLEEP = "RequireScreenSleep";
const char *const XPC_ACTIVITY_REQUIRE_SIGNIFICANT_USER_INACTIVITY = "RequireSignificantUserInactivity";
const char *const XPC_ACTIVITY_RUN_WHEN_APP_FOREGROUNDED = "RunWhenAppForegrounded";
const char *const XPC_ACTIVITY_SEQUENCE_NUMBER = "SequenceNumber";
const char *const XPC_ACTIVITY_SHOULD_WAKE_DEVICE = "ShouldWakeDevice";
const char *const XPC_ACTIVITY_USER_REQUESTED_BACKUP_TASK = "UserRequestedBackupTask";
const char *const XPC_ACTIVITY_USES_DATA_BUDGETING = "UsesDataBudgeting";
const char *const XPC_ACTIVITY_USES_DUET_POWER_BUDGETING = "UsesDuetPowerBudgeting";
const char *const XPC_COALITION_INFO_KEY_BUNDLE_IDENTIFIER = "bundle_identifier";
const char *const XPC_COALITION_INFO_KEY_CID = "cid";
const char *const XPC_COALITION_INFO_KEY_LEADER_PID = "leader_pid";
const char *const XPC_COALITION_INFO_KEY_NAME = "name";
const char *const XPC_COALITION_INFO_KEY_RESOURCE_USAGE_BLOB = "resource_usage_blob";

/* Agendador do próprio processo: o mOS não tem o duetactivityschedulerd nem guarda registros entre execuções.
 *  - critérios normais: o handler roda em RUN depois de Delay segundos; com Repeating, de novo a cada Interval;
 *  - XPC_ACTIVITY_CHECK_IN: como não há registro anterior guardado, o handler roda já em CHECK_IN com os critérios
 *    nulos (é o que o macOS faz na primeira vez); se ele chamar xpc_activity_set_criteria, o agendamento começa;
 *  - o handler que volta em RUN termina a execução (DONE); em CONTINUE, a thread espera DONE ou DEFER; DEFER tenta
 *    de novo depois de GracePeriod (ou 60 s);
 *  - não há sinais de bateria, rede cara ou térmica no mOS: should_defer só fica verdadeiro depois de uma
 *    xpc_activity_defer_until_* (o pedido de adiar do próprio app).
 * O handler roda na thread da atividade (no macOS, numa fila do sistema). */
enum { XA_CHECK_IN, XA_WAIT, XA_RUN, XA_DEFER, XA_CONTINUE, XA_DONE };
struct xact {
    char *ident;
    xo_t *criteria;
    void *handler;
    void *elig;
    volatile long state;
    volatile int canceled, run_now, thread_up, defer_req;
    i64 percentage, completion;
    u64 network_threshold;
};
#define XACT_MAX 32
static xo_t *xacts[XACT_MAX];
static volatile int xact_lk;
static void xact_lock(void) { while (__sync_lock_test_and_set(&xact_lk, 1)) sched_yield(); }
static void xact_unlock(void) { __sync_lock_release(&xact_lk); }
#define IS_ACT(a) ((a) && (a)->type == &_xpc_type_activity && (a)->u.act)
static void xact_free(xo_t *o) {
    xact_t *a = o->u.act;
    if (!a) return;
    free(a->ident);
    if (a->criteria) objc_release((id)a->criteria);
    if (a->handler) _Block_release(a->handler);
    if (a->elig) _Block_release(a->elig);
    free(a);
}
static i64 xact_num(xact_t *a, const char *key, i64 dflt) {
    xo_t *v = a->criteria ? xpc_dictionary_get_value(a->criteria, key) : 0;
    if (!v) return dflt;
    if (v->type == &_xpc_type_int64) return v->u.i;
    if (v->type == &_xpc_type_uint64) return (i64)v->u.u;
    if (v->type == &_xpc_type_bool) return v->u.b;
    return dflt;
}
/* espera `sec` segundos, saindo antes se a atividade for removida ou se xpc_activity_run pedir a execução já */
static void xact_wait(xact_t *a, i64 sec) {
    u64 ms = sec > 0 ? (u64)sec * 1000u : 0;
    while (ms && !a->canceled && !a->run_now) { u64 s = ms > 100 ? 100 : ms; x_sleep_ms(s); ms -= s; }
}
static void xact_remove(xo_t *o) {
    xact_lock();
    for (int i = 0; i < XACT_MAX; i++)
        if (xacts[i] == o) { xacts[i] = 0; xact_unlock(); xpc_release(o); return; }
    xact_unlock();
}
static void *xact_thread(void *arg) {
    xo_t *o = arg;
    xact_t *a = o->u.act;
    i64 wait = xact_num(a, "Delay", 0);
    for (;;) {
        xact_wait(a, wait);
        if (a->canceled) break;
        a->run_now = 0;
        a->defer_req = 0;
        a->state = XA_RUN;
        if (a->handler) CALL_BLOCK1(a->handler, o);
        while (a->state == XA_CONTINUE && !a->canceled) x_sleep_ms(100);
        if (a->canceled) break;
        if (a->state == XA_RUN) a->state = XA_DONE;
        if (a->state == XA_DEFER) {
            wait = xact_num(a, "GracePeriod", 60);
            if (wait < 1) wait = 1;
            a->state = XA_WAIT;
            continue;
        }
        if (!xact_num(a, "Repeating", 0)) break;
        a->state = XA_WAIT;
        wait = xact_num(a, "Interval", 0);
        if (wait < 1) wait = 1;
    }
    a->thread_up = 0;
    if (!a->canceled && !xact_num(a, "Repeating", 0)) xact_remove(o);   /* uma vez só: sai do registro */
    xpc_release(o);
    return 0;
}
static void xact_start(xo_t *o) {
    xact_t *a = o->u.act;
    if (a->thread_up || a->canceled || !a->criteria) return;
    a->thread_up = 1;
    a->state = XA_WAIT;
    xpc_retain(o);
    unsigned long tid = 0;
    if (pthread_create(&tid, 0, xact_thread, o) != 0) { a->thread_up = 0; xpc_release(o); }
}
void xpc_activity_unregister(const char *ident) {
    if (!ident) return;
    xact_lock();
    xo_t *o = 0;
    for (int i = 0; i < XACT_MAX; i++)
        if (xacts[i] && !strcmp(xacts[i]->u.act->ident, ident)) { o = xacts[i]; xacts[i] = 0; break; }
    xact_unlock();
    if (!o) return;
    o->u.act->canceled = 1;
    xpc_release(o);
}
void xpc_activity_register(const char *ident, xpc_object_t criteria, void *handler) {
    if (!ident || !criteria || !handler) return;
    xpc_activity_unregister(ident);              /* registrar de novo troca os critérios e o handler */
    fix_statics();
    xo_t *o = xnew(&_xpc_type_activity);
    if (!o) return;
    o->u.act = calloc(1, sizeof(xact_t));
    if (!o->u.act) { xpc_release(o); return; }
    xact_t *a = o->u.act;
    a->ident = strdup(ident);
    a->handler = _Block_copy(handler);
    int slot = -1;
    xact_lock();
    for (int i = 0; i < XACT_MAX; i++) if (!xacts[i]) { xacts[i] = o; slot = i; break; }
    xact_unlock();
    if (slot < 0) { xpc_release(o); return; }    /* registro cheio: como uma falha de registro no launchd */
    if (criteria == XPC_ACTIVITY_CHECK_IN) {
        a->state = XA_CHECK_IN;
        CALL_BLOCK1(a->handler, o);
        if (a->state == XA_CHECK_IN) a->state = XA_WAIT;
        xact_start(o);
        return;
    }
    a->criteria = xpc_copy(criteria);
    xact_start(o);
}
xpc_object_t xpc_activity_copy_criteria(xpc_object_t o) { return IS_ACT(o) && o->u.act->criteria ? xpc_copy(o->u.act->criteria) : 0; }
void xpc_activity_set_criteria(xpc_object_t o, xpc_object_t criteria) {
    if (!IS_ACT(o) || !criteria || criteria->type != &_xpc_type_dictionary) return;
    xo_t *old = o->u.act->criteria;
    o->u.act->criteria = xpc_copy(criteria);
    if (old) xpc_release(old);
    xact_start(o);
}
long xpc_activity_get_state(xpc_object_t o) { return IS_ACT(o) ? o->u.act->state : XA_DONE; }
Boolean xpc_activity_set_state(xpc_object_t o, long st) {
    if (!IS_ACT(o)) return 0;
    xact_t *a = o->u.act;
    long cur = a->state;
    int ok = 0;
    switch (st) {
    case XA_CONTINUE: ok = cur == XA_RUN || cur == XA_CONTINUE; break;
    case XA_DEFER:
    case XA_DONE: ok = cur == XA_RUN || cur == XA_CONTINUE; break;
    case XA_WAIT: ok = cur == XA_CHECK_IN; break;
    default: ok = 0;                             /* CHECK_IN e RUN só o sistema põe */
    }
    if (ok) a->state = st;
    return (Boolean)ok;
}
Boolean xpc_activity_should_defer(xpc_object_t o) { return IS_ACT(o) ? (Boolean)o->u.act->defer_req : 0; }
/* SPI do agendador */
char *xpc_activity_copy_identifier(xpc_object_t o) { return IS_ACT(o) && o->u.act->ident ? strdup(o->u.act->ident) : 0; }
void *xpc_activity_copy_dispatch_queue(xpc_object_t o) { return IS_ACT(o) ? dispatch_get_global_queue(0, 0) : 0; }
void xpc_activity_set_completion_status(xpc_object_t o, i64 status) { if (IS_ACT(o)) o->u.act->completion = status; }
Boolean xpc_activity_defer_until_network_change(xpc_object_t o) {
    if (!IS_ACT(o)) return 0;
    o->u.act->defer_req = 1;
    return xpc_activity_set_state(o, XA_DEFER);
}
Boolean xpc_activity_defer_until_percentage(xpc_object_t o, i64 pct) {
    if (!IS_ACT(o)) return 0;
    o->u.act->percentage = pct;
    o->u.act->defer_req = 1;
    return xpc_activity_set_state(o, XA_DEFER);
}
i64 xpc_activity_get_percentage(xpc_object_t o) { return IS_ACT(o) ? o->u.act->percentage : 0; }
void xpc_activity_set_network_threshold(xpc_object_t o, u64 bytes) { if (IS_ACT(o)) o->u.act->network_threshold = bytes; }
Boolean xpc_activity_should_be_data_budgeted(xpc_object_t o) {
    return IS_ACT(o) ? (Boolean)(xact_num(o->u.act, "UsesDataBudgeting", 0) != 0) : 0;
}
/* a elegibilidade nunca muda no mOS (sem política de energia): o bloco fica guardado e não é chamado */
void xpc_activity_add_eligibility_changed_handler(xpc_object_t o, void *handler) {
    if (!IS_ACT(o)) return;
    if (o->u.act->elig) _Block_release(o->u.act->elig);
    o->u.act->elig = handler ? _Block_copy(handler) : 0;
}
void xpc_activity_remove_eligibility_changed_handler(xpc_object_t o) {
    if (!IS_ACT(o) || !o->u.act->elig) return;
    _Block_release(o->u.act->elig);
    o->u.act->elig = 0;
}
/* `xpc_activity_run <id>`: roda já a atividade registrada (o handler sai da espera de Delay/Interval) */
int xpc_activity_run(const char *ident) {
    if (!ident) return CX_EINVAL;
    int found = 0;
    xact_lock();
    for (int i = 0; i < XACT_MAX; i++)
        if (xacts[i] && !strcmp(xacts[i]->u.act->ident, ident)) { xacts[i]->u.act->run_now = 1; found = 1; }
    xact_unlock();
    return found ? 0 : CX_ESRCH;
}
/* lista das atividades deste processo: { identificador => { "State" => int, "Criteria" => dict } } */
xpc_object_t xpc_activity_list(void) {
    xo_t *d = xpc_dictionary_create(0, 0, 0);
    if (!d) return 0;
    xact_lock();
    for (int i = 0; i < XACT_MAX; i++) {
        xo_t *o = xacts[i];
        if (!o) continue;
        xo_t *e = xpc_dictionary_create(0, 0, 0);
        if (!e) continue;
        xpc_dictionary_set_int64(e, "State", o->u.act->state);
        if (o->u.act->criteria) xpc_dictionary_set_value(e, "Criteria", o->u.act->criteria);
        xpc_dictionary_set_value(d, o->u.act->ident, e);
        xpc_release(e);
    }
    xact_unlock();
    return d;
}

/* ---------------------------------------------------------------- objetos: o que faltava do xpc.h e a SPI */
xpc_object_t xpc_string_create_with_format_and_arguments(const char *fmt, va_list ap) {
    if (!fmt) return 0;
    char *out = 0;
    int n = vasprintf(&out, fmt, ap);
    xo_t *o = n >= 0 && out ? str_new(out, (size_t)n) : 0;
    free(out);
    return o;
}
/* sem cópia: o objeto aponta para o buffer de quem chamou (que deve viver mais que ele) e não o libera */
xpc_object_t xpc_string_create_no_copy(const char *s) {
    if (!s) return 0;
    fix_statics();
    xo_t *o = xnew(&_xpc_type_string);
    if (!o) return 0;
    o->u.x.s = (char *)s;
    o->u.x.n = strlen(s);
    o->u.x.aux = XSTR_NOFREE;
    return o;
}
/* bool que não é um dos singletons (pode ser mudado com xpc_bool_set_value) */
xpc_object_t xpc_bool_create_distinct(Boolean v) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_bool);
    if (o) o->u.b = v ? 1 : 0;
    return o;
}
/* setters: mudam o objeto no lugar; os singletons (XPC_BOOL_TRUE/FALSE) e os erros ficam como estão */
void _xpc_bool_set_value(xpc_object_t o, Boolean v) { if (o && o->type == &_xpc_type_bool && !is_static(o)) o->u.b = v ? 1 : 0; }
void _xpc_int64_set_value(xpc_object_t o, i64 v) { if (o && o->type == &_xpc_type_int64) o->u.i = v; }
void _xpc_double_set_value(xpc_object_t o, double v) { if (o && o->type == &_xpc_type_double) o->u.d = v; }
void _xpc_string_set_value(xpc_object_t o, const char *s) {
    if (!o || o->type != &_xpc_type_string || is_static(o) || !s) return;
    size_t n = strlen(s);
    char *c = malloc(n + 1);
    if (!c) return;
    memcpy(c, s, n + 1);
    if (!(o->u.x.aux & XSTR_NOFREE)) free(o->u.str.s);
    o->u.x.aux = 0;
    o->u.str.s = c;
    o->u.str.n = n;
}
void _xpc_data_set_value(xpc_object_t o, const void *p, size_t n) {
    if (!o || o->type != &_xpc_type_data) return;
    u8 *c = malloc(n ? n : 1);
    if (!c) return;
    if (n && p) memcpy(c, p, n);
    free(o->u.data.p);
    o->u.data.p = c;
    o->u.data.n = n;
}
const void *xpc_data_get_bytes_ptr_and_length(xpc_object_t o, size_t *len) {
    if (len) *len = xpc_data_get_length(o);
    return xpc_data_get_bytes_ptr(o);
}
/* o fio desta lib manda os bytes dentro da mensagem Mach (xp_put limita o corpo a 32 KiB) */
size_t xpc_data_get_inline_max(xpc_object_t o) { (void)o; return 32 * 1024 - 64; }
/* datas "absolutas": tempo de mach_absolute_time (ns no mOS) convertido para o relógio de parede */
static i64 x_wall_ns(void) {
    mac_tv_t tv;
    gettimeofday(&tv, 0);
    return (i64)tv.sec * 1000000000LL + (i64)tv.usec * 1000;
}
xpc_object_t xpc_date_create_absolute(u64 abs) { return xpc_date_create(x_wall_ns() - ((i64)mach_absolute_time() - (i64)abs)); }
u64 xpc_date_get_value_absolute(xpc_object_t o) {
    if (!o || o->type != &_xpc_type_date) return 0;
    i64 v = (i64)mach_absolute_time() + (o->u.i - x_wall_ns());
    return v > 0 ? (u64)v : 0;
}
Boolean xpc_date_is_int64_range(xpc_object_t o) { return o && o->type == &_xpc_type_date; }
/* ponteiro opaco (só dentro do processo; no fio vira null) */
xpc_object_t xpc_pointer_create(void *p) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_pointer);
    if (o) o->u.ptr = p;
    return o;
}
void *xpc_pointer_get_value(xpc_object_t o) { return o && o->type == &_xpc_type_pointer ? o->u.ptr : 0; }
void *xpc_array_get_pointer(xpc_object_t a, size_t i) { return xpc_pointer_get_value(xpc_array_get_value(a, i)); }
void xpc_array_set_pointer(xpc_object_t a, size_t i, void *p) { xo_t *o = xpc_pointer_create(p); if (o) { xpc_array_set_value(a, i, o); xpc_release(o); } }
void *xpc_dictionary_get_pointer(xpc_object_t d, const char *k) { return xpc_pointer_get_value(xpc_dictionary_get_value(d, k)); }
void xpc_dictionary_set_pointer(xpc_object_t d, const char *k, void *p) { xo_t *o = xpc_pointer_create(p); if (o) { xpc_dictionary_set_value(d, k, o); xpc_release(o); } }
/* fd e conexão dentro de array/dicionário (xpc.h) */
void xpc_array_set_fd(xpc_object_t a, size_t i, int fd) { xo_t *o = xpc_fd_create(fd); if (o) { xpc_array_set_value(a, i, o); xpc_release(o); } }
int xpc_array_dup_fd(xpc_object_t a, size_t i) { return xpc_fd_dup(xpc_array_get_value(a, i)); }
void xpc_array_set_connection(xpc_object_t a, size_t i, xpc_connection_t c) { if (IS_CONN(c)) xpc_array_set_value(a, i, c); }
void xpc_dictionary_set_connection(xpc_object_t d, const char *k, xpc_connection_t c) { if (IS_CONN(c)) xpc_dictionary_set_value(d, k, c); }
/* a conexão guardada (mesmo processo) ou uma nova pelo endpoint que chegou no fio (tipo 14) */
static xo_t *conn_from_value(xo_t *v) {
    if (IS_CONN(v)) return xpc_retain(v);
    if (v && v->type == &_xpc_type_endpoint && v->u.str.s) return xpc_connection_create_from_endpoint(v);
    return 0;
}
xpc_connection_t xpc_array_create_connection(xpc_object_t a, size_t i) { return conn_from_value(xpc_array_get_value(a, i)); }
xpc_connection_t xpc_dictionary_create_connection(xpc_object_t d, const char *k) { return conn_from_value(xpc_dictionary_get_value(d, k)); }

/* direitos Mach como objetos. A convenção é a de xpc_dictionary_set_mach_send: o objeto guarda o nome; o fio o
 * leva com um descritor COPY_SEND. copy_right acrescenta uma referência de envio (quem recebe dá deallocate). */
#define XR_SEND 0
#define XR_RECEIVE 1
#define XR_SEND_ONCE 2
xpc_object_t xpc_mach_send_create_with_disposition(unsigned port, unsigned disp) {
    if (disp == XP_MAKE_SEND && port) mach_port_insert_right(0x103u, port, port, XP_MAKE_SEND);   /* recepção -> envio */
    else if (disp == XP_COPY_SEND && port) mach_port_mod_refs(0x103u, port, XR_SEND, 1);
    return xpc_mach_send_create(port);
}
unsigned xpc_mach_send_get_right(xpc_object_t o) { return o && o->type == &_xpc_type_mach_send ? (unsigned)o->u.u : 0; }
unsigned xpc_mach_send_copy_right(xpc_object_t o) {
    unsigned p = xpc_mach_send_get_right(o);
    if (p) mach_port_mod_refs(0x103u, p, XR_SEND, 1);
    return p;
}
static xo_t *x_right_new(xpc_type_t t, unsigned port) {
    fix_statics();
    xo_t *o = xnew(t);
    if (o) o->u.u = port;
    return o;
}
/* extract: o direito passa para quem chamou; o objeto fica vazio (0) */
static unsigned x_right_take(xo_t *o, xpc_type_t t) {
    if (!o || o->type != t) return 0;
    unsigned p = (unsigned)o->u.u;
    o->u.u = 0;
    return p;
}
xpc_object_t xpc_mach_recv_create(unsigned port) { return x_right_new(&_xpc_type_mach_recv, port); }
unsigned xpc_mach_recv_extract_right(xpc_object_t o) { return x_right_take(o, &_xpc_type_mach_recv); }
xpc_object_t xpc_mach_send_once_create(unsigned port) { return x_right_new(&_xpc_type_mach_send_once, port); }
unsigned xpc_mach_send_once_extract_right(xpc_object_t o) { return x_right_take(o, &_xpc_type_mach_send_once); }
void xpc_array_set_mach_send(xpc_object_t a, size_t i, unsigned port) { xo_t *o = xpc_mach_send_create(port); if (o) { xpc_array_set_value(a, i, o); xpc_release(o); } }
unsigned xpc_array_copy_mach_send(xpc_object_t a, size_t i) { return xpc_mach_send_get_right(xpc_array_get_value(a, i)); }
void xpc_dictionary_set_mach_recv(xpc_object_t d, const char *k, unsigned port) {
    xo_t *o = xpc_mach_recv_create(port);
    if (o) { xpc_dictionary_set_value(d, k, o); xpc_release(o); }
}
unsigned xpc_dictionary_extract_mach_recv(xpc_object_t d, const char *k) { return x_right_take(xpc_dictionary_get_value(d, k), &_xpc_type_mach_recv); }
unsigned _xpc_dictionary_extract_mach_send(xpc_object_t d, const char *k) { return x_right_take(xpc_dictionary_get_value(d, k), &_xpc_type_mach_send); }


/* apply com ponteiro de função (sem bloco) */
Boolean xpc_array_apply_f(xpc_object_t a, void *ctx, Boolean (*fn)(void *, size_t, xpc_object_t)) {
    if (!IS_ARR(a) || !fn) return 1;
    for (size_t i = 0; i < a->u.arr.n; i++) if (!fn(ctx, i, a->u.arr.v[i])) return 0;
    return 1;
}
Boolean xpc_dictionary_apply_f(xpc_object_t d, void *ctx, Boolean (*fn)(void *, const char *, xpc_object_t)) {
    if (!IS_DICT(d) || !fn) return 1;
    for (size_t i = 0; i < d->u.dict.n; i++) if (!fn(ctx, d->u.dict.k[i], d->u.dict.v[i])) return 0;
    return 1;
}

/* ---------------------------------------------------------------- respostas e metadados de mensagem (SPI) */
Boolean xpc_dictionary_expects_reply(xpc_object_t d) {
    u32 rid = 0;
    if (pipe_peek(d)) return 1;
    return xmeta_get(d, 0, &rid, 0) && rid != 0;
}
/* audit token de quem mandou a mensagem (pid no val[5], como xpc_connection_get_audit_token). Mensagem que não foi
 * recebida não tem remetente: o token sai zerado. */
void xpc_dictionary_get_audit_token(xpc_object_t d, void *tok) {
    if (!tok) return;
    xo_t *conn = 0;
    int pid = 0;
    if (!xmeta_get(d, &conn, 0, &pid)) { conn = xpc_remote_conn(d); }
    if (IS_CONN(conn)) { xpc_connection_get_audit_token(conn, tok); if (pid) ((u32 *)tok)[5] = (u32)pid; return; }
    memset(tok, 0, 32);
    if (!pid) return;
    u32 *v = tok;
    v[0] = v[1] = 501;
    v[2] = v[3] = 20;
    v[5] = (u32)pid;
    v[7] = 1;
}
u32 _xpc_dictionary_get_reply_msg_id(xpc_object_t d) { u32 rid = 0; xmeta_get(d, 0, &rid, 0); return rid; }
void _xpc_dictionary_set_reply_msg_id(xpc_object_t d, u32 rid) { xmeta_note(d, 0, rid, 0); }
u32 _xpc_dictionary_extract_reply_msg_id(xpc_object_t d) {
    xo_t *c = 0;
    u32 rid = 0;
    int pid = 0;
    if (!xmeta_get(d, &c, &rid, &pid)) return 0;
    xmeta_note(d, c, 0, pid);
    return rid;
}
void _xpc_dictionary_set_remote_connection(xpc_object_t d, xpc_connection_t c) { if (IS_CONN(c)) xmeta_note(d, c, _xpc_dictionary_get_reply_msg_id(d), 0); }
unsigned _xpc_dictionary_extract_reply_port(xpc_object_t d) { return pipe_take(d); }
xpc_object_t _xpc_dictionary_create_reply_with_port(unsigned port) {
    xo_t *r = xpc_dictionary_create(0, 0, 0);
    if (r && port) pipe_note(r, port);
    return r;
}
/* manda a resposta criada por xpc_dictionary_create_reply: pelo pipe (send-once) ou pela conexão, com o id */
int xpc_dictionary_send_reply(xpc_object_t reply) {
    if (!reply) return CX_EINVAL;
    if (pipe_peek(reply)) return xpc_pipe_routine_reply(reply);
    xo_t *c = 0;
    u32 rid = 0;
    if (!xmeta_get(reply, &c, &rid, 0) || !IS_CONN(c) || !rid) return CX_EINVAL;
    xconn_t *k = c->u.conn;
    if (xp_send(k, reply, rid) != 0) { conn_invalidate(c); return CX_EIO; }
    return 0;
}
void xpc_dictionary_send_reply_4SWIFT(xpc_object_t reply) { xpc_dictionary_send_reply(reply); }
/* a resposta pode sair depois: os metadados vivem no dicionário (xmeta), então basta rodar o bloco na fila */
void xpc_dictionary_handoff_reply(xpc_object_t d, void *queue, void *block) {
    (void)d;
    if (block) dispatch_async(queue ? queue : dispatch_get_global_queue(0, 0), block);
}
void xpc_dictionary_handoff_reply_f(xpc_object_t d, void *queue, void *ctx, void (*fn)(void *)) {
    (void)d;
    if (fn) dispatch_async_f(queue ? queue : dispatch_get_global_queue(0, 0), ctx, fn);
}
void xpc_dictionary_set_value_with_key_string_cache(xpc_object_t d, const char *k, xpc_object_t v, xpc_object_t cache) {
    (void)cache;
    xpc_dictionary_set_value(d, k, v);
}
/* cria o payload a partir de uma mensagem Mach já recebida no formato desta lib */
xpc_object_t _xpc_payload_create_from_mach_msg(const void *msg, u64 flags) {
    (void)flags;
    if (!msg) return 0;
    xo_t *o = 0;
    if (xp_unpack(msg, r32p(msg, 4), 0, &o) != 0) return 0;
    return o;
}

/* ---------------------------------------------------------------- descrições (SPI) */
char *xpc_copy_debug_description(xpc_object_t o) { return xpc_copy_description(o); }
char *xpc_inspect_copy_description(xpc_object_t o) { return xpc_copy_description(o); }
char *xpc_inspect_copy_description_local(xpc_object_t o) { return xpc_copy_description(o); }
/* sem os ponteiros nem as quebras de linha: uma linha só */
char *xpc_copy_clean_description(xpc_object_t o) {
    char *d = xpc_copy_description(o);
    if (!d) return 0;
    char *w = d;
    for (char *r = d; *r; r++) {
        if (*r == '\n' || *r == '\t') { if (w > d && w[-1] != ' ') *w++ = ' '; continue; }
        *w++ = *r;
    }
    *w = 0;
    return d;
}
/* curta: o tipo e o tamanho, sem o conteúdo */
char *xpc_copy_short_description(xpc_object_t o) {
    char *out = 0;
    if (!o) return strdup("<null>");
    xpc_type_t t = o->type;
    if (IS_ARR(o)) asprintf(&out, "<array: count = %zu>", o->u.arr.n);
    else if (IS_DICT(o)) asprintf(&out, "<%s: count = %zu>", t == &_xpc_type_error ? "error" : "dictionary", o->u.dict.n);
    else if (t == &_xpc_type_data) asprintf(&out, "<data: %zu bytes>", o->u.data.n);
    else if (t == &_xpc_type_string) asprintf(&out, "<string: %zu bytes>", o->u.str.n);
    else return xpc_copy_description(o);
    return out;
}
char *xpc_inspect_copy_short_description(xpc_object_t o) { return xpc_copy_short_description(o); }
char *xpc_inspect_copy_short_description_local(xpc_object_t o) { return xpc_copy_short_description(o); }
/* só as chaves e os tipos dos valores */
char *xpc_dictionary_copy_basic_description(xpc_object_t d) {
    if (!IS_DICT(d)) return xpc_copy_short_description(d);
    sb_t s = { 0, 0, 0 };
    sb_fmt(&s, "<dictionary: count = %zu, keys = {", d->u.dict.n);
    for (size_t i = 0; i < d->u.dict.n; i++) {
        sb_str(&s, i ? ", " : " ");
        sb_str(&s, d->u.dict.k[i]);
        sb_str(&s, ": ");
        sb_str(&s, d->u.dict.v[i] && d->u.dict.v[i]->type ? d->u.dict.v[i]->type->name : "?");
    }
    sb_str(&s, " }>");
    return s.p ? s.p : strdup("");
}

/* ---------------------------------------------------------------- string cache (SPI)
 * Um array de strings sem repetição: xpc_string_create_cached devolve a mesma string para o mesmo texto. */
xpc_object_t xpc_string_cache_create(void) {
    fix_statics();
    return xnew(&_xpc_type_string_cache);
}
#define IS_SCACHE(c) ((c) && (c)->type == &_xpc_type_string_cache)
xpc_object_t xpc_string_create_cached(xpc_object_t cache, const char *s) {
    if (!s) return 0;
    if (!IS_SCACHE(cache)) return xpc_string_create(s);
    size_t n = strlen(s);
    for (size_t i = 0; i < cache->u.arr.n; i++) {
        xo_t *v = cache->u.arr.v[i];
        if (v->u.str.n == n && !memcmp(v->u.str.s, s, n)) return xpc_retain(v);
    }
    xo_t *o = xpc_string_create(s);
    if (o) arr_push(cache, o);
    return o;
}
size_t xpc_string_cache_get_count(xpc_object_t cache) { return IS_SCACHE(cache) ? cache->u.arr.n : 0; }
const char *xpc_string_cache_get_name(xpc_object_t cache, size_t i) {
    return IS_SCACHE(cache) && i < cache->u.arr.n ? cache->u.arr.v[i]->u.str.s : 0;
}
/* bloco (índice, texto) -> bool: false para */
Boolean xpc_string_cache_for_each(xpc_object_t cache, void *block) {
    if (!IS_SCACHE(cache) || !block) return 1;
    for (size_t i = 0; i < cache->u.arr.n; i++)
        if (!((Boolean (*)(void *, size_t, const char *))((blk_t *)block)->invoke)(block, i, cache->u.arr.v[i]->u.str.s)) return 0;
    return 1;
}

/* ---------------------------------------------------------------- serialização (SPI)
 * O formato é o do fio desta lib (o mesmo xp_enc das mensagens), com um cabeçalho "mXPC" + versão + tamanho;
 * não é o binário da libxpc da Apple. Os dois lados (quem serializa e quem lê) são esta lib. */
#define XSER_MAGIC 0x4350584du                 /* "MXPC" */
void *xpc_make_serialization(xpc_object_t o, size_t *len) {
    if (len) *len = 0;
    if (!o) return 0;
    xpbuf_t b = { 0, 0, 0, 0 };
    xp_u32(&b, XSER_MAGIC);
    xp_u32(&b, 1);
    xp_u32(&b, 0);
    xp_enc(&b, o, 0);
    if (b.err || !b.p) { free(b.p); return 0; }
    w32p(b.p, 8, b.n - 12);
    if (len) *len = b.n;
    return b.p;
}
void *xpc_make_serialization_with_ool(xpc_object_t o, size_t *len, unsigned *ool_port) {
    if (ool_port) *ool_port = 0;              /* tudo vai inline: não há região fora da mensagem */
    return xpc_make_serialization(o, len);
}
xpc_object_t xpc_create_from_serialization(const void *p, size_t n) {
    const u8 *b = p;
    if (!b || n < 12 || r32p(b, 0) != XSER_MAGIC || r32p(b, 4) != 1) return 0;
    u32 body = r32p(b, 8);
    if ((size_t)body + 12 > n) return 0;
    xprd_t rd = { b + 12, body, 0, 0 };
    xo_t *o = xp_dec(&rd, 0);
    if (rd.err) { if (o && !is_static(o)) xpc_release(o); return 0; }
    return o;
}
xpc_object_t xpc_create_from_serialization_with_ool(const void *p, size_t n, unsigned ool_port) { (void)ool_port; return xpc_create_from_serialization(p, n); }
xpc_object_t xpc_create_from_serialization_with_string_cache(const void *p, size_t n, xpc_object_t cache) { (void)cache; return xpc_create_from_serialization(p, n); }

/* ---------------------------------------------------------------- property list -> objeto XPC (SPI)
 * O plist (XML ou bplist00) passa pelo leitor da Foundation (plist.c); a árvore NS vira dicionário/array/string/
 * int64/double/bool/data/date XPC. */
static int x_kind(id o, const char *cls) {
    cx_class_t *k = cx_class_named(cls);
    return k && o && MSG(BOOL, o, "isKindOfClass:", (id)k);
}
static xo_t *x_from_ns(id o, int depth) {
    if (!o || depth > 32) return 0;
    if (cx_is_str(o)) return xpc_string_create(cx_cstr(o));
    if (x_kind(o, "NSDictionary")) {
        xo_t *d = xpc_dictionary_create(0, 0, 0);
        id keys = MSG0(id, o, "allKeys");
        u64 n = keys ? MSG0(u64, keys, "count") : 0;
        for (u64 i = 0; d && i < n; i++) {
            id k = MSG(id, keys, "objectAtIndex:", i);
            if (!cx_is_str(k)) continue;
            xo_t *v = x_from_ns(MSG(id, o, "objectForKey:", k), depth + 1);
            if (v) { xpc_dictionary_set_value(d, cx_cstr(k), v); xpc_release(v); }
        }
        return d;
    }
    if (x_kind(o, "NSArray")) {
        xo_t *a = xpc_array_create(0, 0);
        u64 n = MSG0(u64, o, "count");
        for (u64 i = 0; a && i < n; i++) {
            xo_t *v = x_from_ns(MSG(id, o, "objectAtIndex:", i), depth + 1);
            if (v) { xpc_array_append_value(a, v); xpc_release(v); }
        }
        return a;
    }
    if (x_kind(o, "NSData")) return xpc_data_create(MSG0(const void *, o, "bytes"), (size_t)MSG0(u64, o, "length"));
    if (x_kind(o, "NSDate")) {
        double t = ((double (*)(id, SEL))objc_msgSend)(o, sel_registerName("timeIntervalSince1970"));
        return xpc_date_create((i64)(t * 1e9));
    }
    if (x_kind(o, "NSNumber")) {
        const char *ty = MSG0(const char *, o, "objCType");
        const char *cn = o->isa ? cx_class_name(o->isa) : 0;
        if ((cn && strstr(cn, "Boolean")) || (ty && (ty[0] == 'c' || ty[0] == 'B') && !ty[1]))
            return xpc_bool_create(MSG0(BOOL, o, "boolValue") ? 1 : 0);
        if (ty && (ty[0] == 'd' || ty[0] == 'f')) return xpc_double_create(((double (*)(id, SEL))objc_msgSend)(o, sel_registerName("doubleValue")));
        return xpc_int64_create(((i64 (*)(id, SEL))objc_msgSend)(o, sel_registerName("longLongValue")));
    }
    return 0;
}
xpc_object_t xpc_create_from_plist(const void *data, size_t len) {
    if (!data || !len) return 0;
    id root = cx_plist_parse((const u8 *)data, (u64)len);
    return root ? x_from_ns(root, 0) : 0;
}
xpc_object_t xpc_create_from_plist_with_string_cache(const void *data, size_t len, xpc_object_t cache) { (void)cache; return xpc_create_from_plist(data, len); }
/* lê o descritor até o fim (sem fechá-lo) e interpreta */
xpc_object_t xpc_create_from_plist_descriptor(int fd, void *queue) {
    (void)queue;
    if (fd < 0) return 0;
    size_t cap = 4096, n = 0;
    u8 *b = malloc(cap);
    while (b) {
        if (n == cap) { u8 *nb = cap < 64u * 1024 * 1024 ? realloc(b, cap * 2) : 0; if (!nb) { free(b); return 0; } b = nb; cap *= 2; }
        ssize_t r = read(fd, b + n, cap - n);
        if (r <= 0) break;
        n += (size_t)r;
    }
    xo_t *o = b && n ? xpc_create_from_plist(b, n) : 0;
    free(b);
    return o;
}

/* ---------------------------------------------------------------- xpc_pipe: o resto (SPI) */
void xpc_pipe_invalidate(void *pipe) {
    xpipe_t *p = pipe;
    if (!p || !p->port) return;
    mach_port_deallocate(0x103u, p->port);
    p->port = 0;
}
void *xpc_pipe_create_with_user_session_uid(const char *name, unsigned uid, u64 flags) { (void)uid; return xpc_pipe_create(name, flags); }
/* o send-once de uma resposta vira um pipe (routine_reply por ele) */
void *xpc_pipe_create_reply_from_port(unsigned port, u64 flags) { return xpc_pipe_create_from_port(port, flags); }
int xpc_pipe_routine_with_flags(void *pipe, xpc_object_t msg, xpc_object_t *reply, u64 flags) { (void)flags; return xpc_pipe_routine(pipe, msg, reply); }
/* sem resposta: o servidor recebe em xpc_pipe_receive (sem send-once, create_reply devolve NULL) */
int xpc_pipe_simpleroutine(void *pipe, xpc_object_t msg) {
    xpipe_t *p = pipe;
    if (!p || !p->port || !msg) return CX_EINVAL;
    int kr = xp_msg_send(p->port, XP_COPY_SEND, 0, 0, XP_PIPE, 0, msg);
    return kr ? pipe_errno(kr) : 0;
}
/* a resposta vai para `reply_port` (um direito de recepção de quem chamou): ele a lê depois com xpc_pipe_receive */
int xpc_pipe_routine_async(void *pipe, xpc_object_t msg, unsigned reply_port) {
    xpipe_t *p = pipe;
    if (!p || !p->port || !msg || !reply_port) return CX_EINVAL;
    int kr = xp_msg_send(p->port, XP_COPY_SEND, reply_port, XP_MAKE_SEND_ONCE, XP_PIPE, 0, msg);
    return kr ? pipe_errno(kr) : 0;
}
/* repassa um pedido recebido (com o send-once da resposta) para outro pipe: quem responde é o destino */
int xpc_pipe_routine_forward(void *pipe, xpc_object_t request) {
    xpipe_t *p = pipe;
    if (!p || !p->port || !request) return CX_EINVAL;
    unsigned rp = pipe_take(request);
    int kr = xp_msg_send(p->port, XP_COPY_SEND, rp, rp ? XP_MOVE_SEND_ONCE : 0, XP_PIPE, 0, request);
    if (kr && rp) pipe_note(request, rp);
    return kr ? pipe_errno(kr) : 0;
}
/* uma mensagem, sem esperar (MACH_RCV_TIMEOUT 0). Mensagem que não é deste fio vai para o demux MIG, se houver */
int xpc_pipe_try_receive(unsigned port, xpc_object_t *msg, unsigned *reply_port,
                         int (*demux)(void *req, void *rep), size_t max, int flags) {
    (void)flags;
    if (msg) *msg = 0;
    if (reply_port) *reply_port = 0;
    if (!port || !msg) return CX_EINVAL;
    u32 cap = max && max < 48u * 1024 ? (u32)max + 64 : 48u * 1024;
    u8 *buf = malloc(cap);
    if (!buf) return CX_ENOMEM;
    memset(buf, 0, 64);
    w32p(buf, 4, cap);
    w32p(buf, 12, port);
    int kr = mach_msg(buf, 2 | 0x100 | (3u << 24), 0, cap, port, 0, 0);
    if (kr != 0) { free(buf); return (unsigned)kr == 0x10004003u ? CX_EAGAIN : pipe_errno(kr); }
    u32 id = r32p(buf, 20);
    if (id != XP_PIPE && id != XP_PIPE_REPLY && id != XP_DATA) {
        int rc = CX_EINVAL;
        if (demux) {
            u8 rep[1024];
            memset(rep, 0, sizeof rep);
            if (demux(buf, rep) && r32p(rep, 8)) { mach_msg(rep, 1, r32p(rep, 4), 0, 0, 0, 0); }
            rc = 0;
        }
        free(buf);
        return rc;
    }
    xo_t *obj = 0;
    if (xp_unpack(buf, cap, 0, &obj) != 0) { free(buf); return CX_EINVAL; }
    unsigned rp = r32p(buf, 8);
    if (id == XP_PIPE && rp) { if (reply_port) *reply_port = rp; pipe_note(obj, rp); }
    xmeta_note(obj, 0, 0, trailer_pid(buf));
    *msg = obj;
    free(buf);
    return 0;
}
/* rotinas da interface do launchd (bootstrap/launchctl pelo pipe da libxpc da Apple): o launchd do mOS fala o
 * protocolo LC_* de userland/svcproto.h, não este. ENOTSUP, com a resposta nula. */
int _xpc_pipe_interface_routine(void *pipe, u64 routine, xpc_object_t msg, xpc_object_t *reply, u64 flags) {
    (void)pipe; (void)routine; (void)msg; (void)flags;
    if (reply) *reply = 0;
    return CX_ENOTSUP;
}
int _xpc_pipe_interface_routine_async(void *pipe, u64 routine, xpc_object_t msg, unsigned reply_port, u64 flags) {
    (void)pipe; (void)routine; (void)msg; (void)reply_port; (void)flags;
    return CX_ENOTSUP;
}
int _xpc_pipe_interface_simpleroutine(void *pipe, u64 routine, xpc_object_t msg, u64 flags) {
    (void)pipe; (void)routine; (void)msg; (void)flags;
    return CX_ENOTSUP;
}
int _xpc_domain_routine(u64 routine, xpc_object_t msg, xpc_object_t *reply) { (void)routine; (void)msg; if (reply) *reply = 0; return CX_ENOTSUP; }
int _xpc_service_routine(u64 routine, xpc_object_t msg, xpc_object_t *reply) { (void)routine; (void)msg; if (reply) *reply = 0; return CX_ENOTSUP; }

/* ---------------------------------------------------------------- conexão: SPI (propriedades guardadas) */
#define CONN_K(c) (IS_CONN(c) ? (c)->u.conn : (xconn_t *)0)
void __xpc_connection_set_logging(xpc_connection_t c, Boolean on) { xconn_t *k = CONN_K(c); if (k) k->logging = on ? 1 : 0; }
static void conn_handler_f_invoke(void *blk, xo_t *ev) {
    xo_t *c = ((xblk_t *)blk)->ctx;
    if (IS_CONN(c) && c->u.conn->handler_f) c->u.conn->handler_f(ev, c->u.conn->context);
}
/* handler como ponteiro de função: recebe o evento (e o contexto da conexão) */
void _xpc_connection_set_event_handler_f(xpc_connection_t c, void (*fn)(xo_t *, void *)) {
    xconn_t *k = CONN_K(c);
    if (!k) return;
    k->handler_f = fn;
    void *b = fn ? xb_new(conn_handler_f_invoke, c) : 0;
    xpc_connection_set_event_handler(c, b);
    if (b) _Block_release(b);
}
unsigned _xpc_connection_get_recvp_4test(xpc_connection_t c) { xconn_t *k = CONN_K(c); return k ? k->recv : 0; }
void xpc_connection_set_instance(xpc_connection_t c, const u8 *uuid) {
    xconn_t *k = CONN_K(c);
    if (!k || !uuid) return;
    memcpy(k->instance, uuid, 16);
    k->has_instance = 1;
}
void xpc_connection_set_oneshot_instance(xpc_connection_t c, const u8 *uuid) { xpc_connection_set_instance(c, uuid); }
void xpc_connection_get_instance(xpc_connection_t c, u8 *uuid) {
    xconn_t *k = CONN_K(c);
    if (!uuid) return;
    if (k && k->has_instance) memcpy(uuid, k->instance, 16);
    else memset(uuid, 0, 16);
}
void xpc_connection_set_legacy(xpc_connection_t c) { xconn_t *k = CONN_K(c); if (k) k->legacy = 1; }
void xpc_connection_set_non_launching(xpc_connection_t c, Boolean v) { xconn_t *k = CONN_K(c); if (k) k->non_launching = v ? 1 : 0; }
void xpc_connection_set_privileged(xpc_connection_t c) { xconn_t *k = CONN_K(c); if (k) k->privileged = 1; }
void xpc_connection_set_qos_class_floor(xpc_connection_t c, int qos, int prio) { (void)prio; xconn_t *k = CONN_K(c); if (k) k->qos_floor = qos; }
void xpc_connection_set_qos_class_fallback(xpc_connection_t c, int qos) { xconn_t *k = CONN_K(c); if (k) k->qos_fallback = qos; }
void xpc_connection_set_target_uid(xpc_connection_t c, unsigned uid) { xconn_t *k = CONN_K(c); if (k) k->target_uid = uid; }
void xpc_connection_set_target_user_session_uid(xpc_connection_t c, unsigned uid) { xconn_t *k = CONN_K(c); if (k) k->target_session_uid = uid; }
void xpc_connection_enable_termination_imminent_event(xpc_connection_t c) { xconn_t *k = CONN_K(c); if (k) k->term_imminent = 1; }
void xpc_connection_set_bs_type(xpc_connection_t c, int t) { xconn_t *k = CONN_K(c); if (k) k->bs_type = t; }
int xpc_connection_get_bs_type(xpc_connection_t c) { xconn_t *k = CONN_K(c); return k ? k->bs_type : 0; }
void xpc_connection_set_bootstrap(xpc_connection_t c, xpc_object_t bs) {
    xconn_t *k = CONN_K(c);
    if (!k) return;
    if (k->bootstrap) xpc_release(k->bootstrap);
    k->bootstrap = bs ? xpc_retain(bs) : 0;
}
/* mensagem só de ida, como send_message */
void xpc_connection_send_notification(xpc_connection_t c, xpc_object_t msg) { xpc_connection_send_message(c, msg); }
/* sinal para o processo do outro lado (no macOS só com entitlement; o mOS não tem a checagem) */
void xpc_connection_kill(xpc_connection_t c, int sig) {
    xconn_t *k = CONN_K(c);
    if (k && k->peer_pid > 0 && k->peer_pid != getpid()) kill(k->peer_pid, sig);
}
/* o identificador do bundle do par: o executável dele (proc_pidpath) dentro de um .app/.xpc/.appex */
static char *x_bundle_id_for_path(const char *exe) {
    if (!exe) return 0;
    const char *ends[] = { ".app/", ".xpc/", ".appex/" };
    const char *cut = 0;
    size_t elen = 0;
    for (int i = 0; i < 3; i++) {
        const char *p = strstr(exe, ends[i]);
        if (p && (!cut || p > cut)) { cut = p; elen = strlen(ends[i]); }
    }
    if (!cut) return 0;
    char path[1024];
    size_t n = (size_t)(cut - exe) + elen;
    if (n + 24 >= sizeof path) return 0;
    memcpy(path, exe, n);
    snprintf(path + n, sizeof path - n, "Contents/Info.plist");
    id info = cx_plist_file(path);
    id ident = info ? MSG(id, info, "objectForKey:", cx_str("CFBundleIdentifier")) : 0;
    return ident && cx_is_str(ident) ? strdup(cx_cstr(ident)) : 0;
}
char *xpc_connection_copy_bundle_id(xpc_connection_t c) {
    xconn_t *k = CONN_K(c);
    if (!k || k->peer_pid <= 0) return 0;
    char exe[1024];
    memset(exe, 0, sizeof exe);
    if (proc_pidpath(k->peer_pid, exe, sizeof exe) <= 0) return 0;
    return x_bundle_id_for_path(exe);
}
/* um par é extensão quando o executável dele está num .appex */
Boolean xpc_connection_is_extension(xpc_connection_t c) {
    xconn_t *k = CONN_K(c);
    if (!k || k->peer_pid <= 0) return 0;
    char exe[1024];
    memset(exe, 0, sizeof exe);
    if (proc_pidpath(k->peer_pid, exe, sizeof exe) <= 0) return 0;
    return strstr(exe, ".appex/") != 0;
}

/* ---------------------------------------------------------------- endpoints (SPI) */
int xpc_endpoint_compare(xpc_object_t a, xpc_object_t b) {
    const char *x = a && a->type == &_xpc_type_endpoint ? a->u.str.s : 0;
    const char *y = b && b->type == &_xpc_type_endpoint ? b->u.str.s : 0;
    if (!x || !y) return x == y ? 0 : x ? 1 : -1;
    return strcmp(x, y);
}
/* endpoint para um nome do bootstrap (o serviço é procurado quando a conexão abre) */
static xo_t *x_endpoint_named(const char *name) {
    fix_statics();
    xo_t *o = name ? xnew(&_xpc_type_endpoint) : 0;
    if (!o) return 0;
    o->u.str.s = strdup(name);
    o->u.str.n = o->u.str.s ? strlen(o->u.str.s) : 0;
    return o;
}
xpc_object_t xpc_endpoint_create_bs_named(const char *name, u64 flags) { (void)flags; return x_endpoint_named(name); }
xpc_object_t xpc_endpoint_create_bs_named_user(const char *name, unsigned uid, u64 flags) { (void)uid; (void)flags; return x_endpoint_named(name); }
xpc_object_t xpc_endpoint_create_bs_service(const char *name, u64 flags) { (void)flags; return x_endpoint_named(name); }

/* ---------------------------------------------------------------- NSXPC e tempo de vida do processo */
void *xpc_get_class4NSXPC(xpc_type_t t) { (void)t; return xclass(); }
Boolean xpc_is_kind_of_xpc_object4NSXPC(xpc_object_t o) { return o && o->isa == xclass(); }
void _libxpc_initializer(void) { fix_statics(); }
/* depois do fork o filho não tem as threads de recepção nem os direitos de recepção do pai (o mOS não os copia):
 * os streams de evento e o transporte entre pids voltam a fazer check_in na próxima chamada */
void xpc_atfork_prepare(void) {}
void xpc_atfork_parent(void) {}
void xpc_atfork_child(void) {
    for (int i = 0; i < 8; i++) { evs[i].listening = 0; evs[i].port = 0; evs[i].pid = getpid(); }
    peer_thr_up = 0;
    peer_port = 0;
}
/* transações: a contagem é a do vproc (launchdata.c). Com exit_clean pedido, a última transação a fechar
 * encerra o processo (o launchd sabe que ele saiu limpo). */
static volatile int x_exit_clean;
static void *x_tr_tag = &x_tr_tag;
void xpc_transaction_begin(void) { vproc_transaction_begin(0); }
void xpc_transaction_end(void) {
    vproc_transaction_end(0, x_tr_tag);
    if (x_exit_clean && vproc_transaction_count() == 0) exit(0);
}
void xpc_transactions_enable(void) {}       /* o mOS sempre conta as transações (vproc) */
void xpc_transaction_exit_clean(void) {
    x_exit_clean = 1;
    if (vproc_transaction_count() == 0) exit(0);
}
void xpc_transaction_try_exit_clean(void) { if (vproc_transaction_count() == 0) exit(0); }
void xpc_transaction_interrupt_clean_exit(void) { x_exit_clean = 0; }
/* serviço XPC do bundle: o launchd do mOS põe XPC_SERVICE_NAME e o executável está dentro de um .xpc */
Boolean xpc_is_xpcservice(void) {
    const char *n = getenv("XPC_SERVICE_NAME");
    if (!n || !n[0]) return 0;
    char exe[1024];
    memset(exe, 0, sizeof exe);
    return proc_pidpath(getpid(), exe, sizeof exe) > 0 && strstr(exe, ".xpc/") != 0;
}
/* uma sessão de usuário só, a do uid atual */
unsigned xpc_user_sessions_get_foreground_uid(int *err) { if (err) *err = 0; return getuid(); }
unsigned xpc_user_sessions_get_session_uid(int *err) { if (err) *err = 0; return getuid(); }
Boolean xpc_is_system_session(void) { return getuid() == 0; }
Boolean _xpc_runtime_is_app_sandboxed(void) { const char *c = getenv("APP_SANDBOX_CONTAINER_ID"); return c && c[0]; }
Boolean _xpc_runtime_process_has_entered_sandbox(void) { return _xpc_runtime_is_app_sandboxed(); }
const char *const _xpc_event_key_stream_name = "XPCEventStreamName";

/* eventos de LaunchEvents registrados pelo próprio processo (xpc_set_event / xpc_copy_event): o mOS não tem o
 * launchd de eventos da Apple; o registro fica aqui e xpc_event_stream_post entrega aos handlers do stream */
#define XEV_MAX 32
static struct { char *stream, *name; xo_t *desc; u64 token; int state; } xevr[XEV_MAX];
static u64 xevr_tok;
static int xev_find(const char *stream, const char *name) {
    for (int i = 0; i < XEV_MAX; i++)
        if (xevr[i].stream && !strcmp(xevr[i].stream, stream) && !strcmp(xevr[i].name, name)) return i;
    return -1;
}
/* ações entregues ao handler de xpc_event_publisher (mais abaixo) */
enum { XPUB_ADD, XPUB_REMOVE, XPUB_INITIAL_BARRIER };
static void xpub_notify(const char *stream, int action, u64 token, xo_t *desc);
int xpc_set_event_with_flags(const char *stream, const char *name, xpc_object_t desc, u64 flags) {
    (void)flags;
    if (!stream || !name) return CX_EINVAL;
    int i = xev_find(stream, name);
    if (!desc) {                                   /* descritor nulo: remove o evento */
        if (i < 0) return CX_ENOENT;
        xpub_notify(stream, XPUB_REMOVE, xevr[i].token, 0);
        free(xevr[i].stream); free(xevr[i].name);
        if (xevr[i].desc) xpc_release(xevr[i].desc);
        memset(&xevr[i], 0, sizeof xevr[i]);
        return 0;
    }
    if (i < 0) for (int j = 0; j < XEV_MAX && i < 0; j++) if (!xevr[j].stream) i = j;
    if (i < 0) return CX_ENOMEM;
    if (!xevr[i].stream) { xevr[i].stream = strdup(stream); xevr[i].name = strdup(name); xevr[i].token = ++xevr_tok; }
    if (xevr[i].desc) xpc_release(xevr[i].desc);
    xevr[i].desc = xpc_copy(desc);
    xpub_notify(stream, XPUB_ADD, xevr[i].token, xevr[i].desc);
    return 0;
}
int xpc_set_event(const char *stream, const char *name, xpc_object_t desc) { return xpc_set_event_with_flags(stream, name, desc, 0); }
xpc_object_t xpc_copy_event(const char *stream, const char *name) {
    int i = stream && name ? xev_find(stream, name) : -1;
    return i >= 0 && xevr[i].desc ? xpc_copy(xevr[i].desc) : 0;
}
/* o nome do evento pelo token que o registro deu */
const char *xpc_get_event_name(const char *stream, u64 token) {
    for (int i = 0; i < XEV_MAX; i++)
        if (xevr[i].stream && xevr[i].token == token && (!stream || !strcmp(xevr[i].stream, stream))) return xevr[i].name;
    return 0;
}
int xpc_set_event_state(const char *stream, u64 token, int state) {
    for (int i = 0; i < XEV_MAX; i++)
        if (xevr[i].stream && xevr[i].token == token && (!stream || !strcmp(xevr[i].stream, stream))) { xevr[i].state = state; return 0; }
    return CX_ENOENT;
}

/* ---------------------------------------------------------------- os_transaction (os/transaction_private.h)
 * Objeto com uma descrição e a hora em que foi criado; enquanto vive, conta como uma transação do vproc
 * (launchdata.c), o que segura xpc_transaction_exit_clean. O mOS não tem watchdog de saída: needs_more_time não
 * precisa pedir nada a ninguém. */
#define XTR_MAX 64
static xo_t *xtr_live[XTR_MAX];
static volatile int xtr_lk;
static void xtr_lock(void) { while (__sync_lock_test_and_set(&xtr_lk, 1)) sched_yield(); }
static void xtr_unlock(void) { __sync_lock_release(&xtr_lk); }
static void xtrans_free(xo_t *o) {
    xtr_lock();
    for (int i = 0; i < XTR_MAX; i++) if (xtr_live[i] == o) { xtr_live[i] = 0; break; }
    xtr_unlock();
    free(o->u.x.s);
    vproc_transaction_end(0, x_tr_tag);
    if (x_exit_clean && vproc_transaction_count() == 0) exit(0);
}
__attribute__((noinline)) xpc_object_t os_transaction_create(const char *desc) {
    fix_statics();
    xo_t *o = xnew(&x_type_transaction);
    if (!o) return 0;
    o->u.x.s = strdup(desc ? desc : "");
    o->u.x.n = (size_t)__builtin_return_address(0);   /* quem criou (os_transaction_get_ra) */
    o->u.x.aux = mach_absolute_time();
    vproc_transaction_begin(0);
    xtr_lock();
    for (int i = 0; i < XTR_MAX; i++) if (!xtr_live[i]) { xtr_live[i] = o; break; }
    xtr_unlock();
    return o;
}
#define IS_TR(t) ((t) && (t)->type == &x_type_transaction)
const char *os_transaction_get_description(xpc_object_t t) { return IS_TR(t) ? t->u.x.s : 0; }
char *os_transaction_copy_description(xpc_object_t t) { return IS_TR(t) && t->u.x.s ? strdup(t->u.x.s) : 0; }
u64 os_transaction_get_timestamp(xpc_object_t t) { return IS_TR(t) ? t->u.x.aux : 0; }
void *os_transaction_get_ra(xpc_object_t t) { return IS_TR(t) ? (void *)t->u.x.n : 0; }
void os_transaction_needs_more_time(xpc_object_t t) { (void)t; }
/* as transações vivas, uma por linha, no stderr */
void os_transaction_log_active(void) {
    char line[256];
    xtr_lock();
    for (int i = 0; i < XTR_MAX; i++) {
        xo_t *o = xtr_live[i];
        if (!o) continue;
        int n = snprintf(line, sizeof line, "os_transaction: %s (desde %llu)\n", o->u.x.s ? o->u.x.s : "",
                         (unsigned long long)o->u.x.aux);
        if (n > 0) write(2, line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1);
    }
    xtr_unlock();
}

/* ---------------------------------------------------------------- xpc_event_publisher (SPI dos publicadores de
 * LaunchEvents). O publicador de um stream recebe as assinaturas que este processo registra com xpc_set_event
 * (ADD/REMOVE com o token e o descritor) e dispara eventos com xpc_event_stream_post, que entrega ao handler do
 * stream. Não há o launchd de eventos entre processos: fire_with_reply não tem quem responda (erro de conexão). */
typedef struct {
    char *stream;
    void *queue;
    void *handler, *err_handler, *initial_handler;
    int active;
    xo_t *self;
} xpub_t;
#define XPUB_MAX 8
static xpub_t *xpubs[XPUB_MAX];
static void xpub_free(xo_t *o) {
    xpub_t *p = o->u.ptr;
    if (!p) return;
    for (int i = 0; i < XPUB_MAX; i++) if (xpubs[i] == p) xpubs[i] = 0;
    free(p->stream);
    if (p->handler) _Block_release(p->handler);
    if (p->err_handler) _Block_release(p->err_handler);
    if (p->initial_handler) _Block_release(p->initial_handler);
    free(p);
}
#define IS_PUB(o) ((o) && (o)->type == &x_type_event_publisher && (o)->u.ptr)
static void xpub_call(xpub_t *p, int action, u64 token, xo_t *desc) {
    if (p->handler) ((void (*)(void *, long, u64, xo_t *))((blk_t *)p->handler)->invoke)(p->handler, action, token, desc);
}
static void xpub_notify(const char *stream, int action, u64 token, xo_t *desc) {
    for (int i = 0; i < XPUB_MAX; i++) {
        xpub_t *p = xpubs[i];
        if (p && p->active && !strcmp(p->stream, stream)) xpub_call(p, action, token, desc);
    }
}
xpc_object_t xpc_event_publisher_create(const char *stream, void *queue) {
    if (!stream) return 0;
    fix_statics();
    xo_t *o = xnew(&x_type_event_publisher);
    xpub_t *p = o ? calloc(1, sizeof *p) : 0;
    if (!p) { if (o) xpc_release(o); return 0; }
    p->stream = strdup(stream);
    p->queue = queue;
    p->self = o;
    o->u.ptr = p;
    int slot = -1;
    for (int i = 0; i < XPUB_MAX && slot < 0; i++) if (!xpubs[i]) slot = i;
    if (slot < 0) { xpc_release(o); return 0; }
    xpubs[slot] = p;
    return o;
}
void xpc_event_publisher_set_handler(xpc_object_t o, void *handler) {
    if (!IS_PUB(o)) return;
    xpub_t *p = o->u.ptr;
    if (p->handler) _Block_release(p->handler);
    p->handler = handler ? _Block_copy(handler) : 0;
}
void xpc_event_publisher_set_error_handler(xpc_object_t o, void *handler) {
    if (!IS_PUB(o)) return;
    xpub_t *p = o->u.ptr;
    if (p->err_handler) _Block_release(p->err_handler);
    p->err_handler = handler ? _Block_copy(handler) : 0;
}
void xpc_event_publisher_set_initial_load_completed_handler_4remoted(xpc_object_t o, void *handler) {
    if (!IS_PUB(o)) return;
    xpub_t *p = o->u.ptr;
    if (p->initial_handler) _Block_release(p->initial_handler);
    p->initial_handler = handler ? _Block_copy(handler) : 0;
}
/* ativar: entrega as assinaturas que já existem (ADD), depois a barreira inicial */
void xpc_event_publisher_activate(xpc_object_t o) {
    if (!IS_PUB(o)) return;
    xpub_t *p = o->u.ptr;
    if (p->active) return;
    p->active = 1;
    for (int i = 0; i < XEV_MAX; i++)
        if (xevr[i].stream && !strcmp(xevr[i].stream, p->stream)) xpub_call(p, XPUB_ADD, xevr[i].token, xevr[i].desc);
    xpub_call(p, XPUB_INITIAL_BARRIER, 0, 0);
    if (p->initial_handler) CALL_BLOCK0(p->initial_handler);
}
/* o descritor de uma assinatura pelo token */
xpc_object_t xpc_event_publisher_copy_event(xpc_object_t o, u64 token) {
    if (!IS_PUB(o)) return 0;
    xpub_t *p = o->u.ptr;
    for (int i = 0; i < XEV_MAX; i++)
        if (xevr[i].stream && xevr[i].token == token && !strcmp(xevr[i].stream, p->stream))
            return xevr[i].desc ? xpc_copy(xevr[i].desc) : 0;
    return 0;
}
/* dispara para a assinatura `token`: o evento chega ao handler do stream com XPCEventName = nome registrado */
int xpc_event_publisher_fire(xpc_object_t o, u64 token, xpc_object_t event) {
    if (!IS_PUB(o) || !event) return CX_EINVAL;
    xpub_t *p = o->u.ptr;
    const char *name = xpc_get_event_name(p->stream, token);
    if (!name) return CX_ENOENT;
    xo_t *ev = xpc_copy(event);
    if (!ev) return CX_ENOMEM;
    if (IS_DICT(ev)) xpc_dictionary_set_string(ev, "XPCEventName", name);
    xpc_event_stream_post(p->stream, ev);
    xpc_release(ev);
    return 0;
}
int xpc_event_publisher_fire_noboost(xpc_object_t o, u64 token, xpc_object_t event) { return xpc_event_publisher_fire(o, token, event); }
/* sem processo assinante do outro lado: o bloco de resposta recebe XPC_ERROR_CONNECTION_INVALID */
int xpc_event_publisher_fire_with_reply(xpc_object_t o, u64 token, xpc_object_t event, void *queue, void *reply) {
    int r = xpc_event_publisher_fire(o, token, event);
    (void)queue;
    if (reply) CALL_BLOCK1(reply, XPC_ERROR_CONNECTION_INVALID);
    return r;
}
xpc_object_t xpc_event_publisher_fire_with_reply_sync(xpc_object_t o, u64 token, xpc_object_t event) {
    xpc_event_publisher_fire(o, token, event);
    return XPC_ERROR_CONNECTION_INVALID;
}
/* a entrega é síncrona (xpc_event_stream_post): quando o bloco roda, os disparos anteriores já saíram */
void xpc_event_publisher_fire_barrier(xpc_object_t o, void *block) { if (IS_PUB(o) && block) CALL_BLOCK0(block); }
/* manter o assinante vivo e limitar a taxa são pedidos ao launchd de eventos; o assinante aqui é o próprio
 * processo (sempre vivo enquanto publica) e a entrega é direta, sem fila para limitar */
void xpc_event_publisher_set_subscriber_keepalive(xpc_object_t o, u64 token, Boolean on) { (void)o; (void)token; (void)on; }
void xpc_event_publisher_set_throttling(xpc_object_t o, Boolean on) { (void)o; (void)on; }

/* ---------------------------------------------------------------- xpc_bundle (SPI): um .app/.xpc/.appex no disco
 * Lê Contents/Info.plist (ou Info.plist na raiz, bundle raso) pela Foundation e guarda a versão XPC dele. */
typedef struct { char *path, *exec; xo_t *info; int err, resolved; } xbundle_t;
struct mac_dirent { u64 d_ino; u64 d_seekoff; u16 d_reclen; u16 d_namlen; u8 d_type; char d_name[1024]; };
static void xbundle_free(xo_t *o) {
    xbundle_t *b = o->u.ptr;
    if (!b) return;
    free(b->path);
    free(b->exec);
    if (b->info) xpc_release(b->info);
    free(b);
}
#define IS_BUNDLE(o) ((o) && (o)->type == &_xpc_type_bundle && (o)->u.ptr)
static void xbundle_resolve(xbundle_t *b) {
    if (b->resolved) return;
    b->resolved = 1;
    char p[1100];
    snprintf(p, sizeof p, "%s/Contents/Info.plist", b->path);
    int deep = access(p, 0) == 0;
    if (!deep) snprintf(p, sizeof p, "%s/Info.plist", b->path);
    id info = cx_plist_file(p);
    b->info = info ? x_from_ns(info, 0) : 0;
    if (!b->info || b->info->type != &_xpc_type_dictionary) {
        if (b->info) { xpc_release(b->info); b->info = 0; }
        b->err = CX_ENOENT;
        return;
    }
    const char *exe = xpc_dictionary_get_string(b->info, "CFBundleExecutable");
    if (exe && exe[0]) {
        char e[1300];
        snprintf(e, sizeof e, deep ? "%s/Contents/MacOS/%s" : "%s/%s", b->path, exe);
        b->exec = strdup(e);
    }
}
xpc_object_t xpc_bundle_create(const char *path, u64 flags) {
    (void)flags;
    if (!path || !path[0]) return 0;
    fix_statics();
    xo_t *o = xnew(&_xpc_type_bundle);
    xbundle_t *b = o ? calloc(1, sizeof *b) : 0;
    if (!b) { if (o) xpc_release(o); return 0; }
    b->path = strdup(path);
    size_t n = b->path ? strlen(b->path) : 0;
    while (n > 1 && b->path[n - 1] == '/') b->path[--n] = 0;
    o->u.ptr = b;
    return o;
}
xpc_object_t xpc_bundle_create_with_string_cache(const char *path, xpc_object_t cache, u64 flags) { (void)cache; return xpc_bundle_create(path, flags); }
/* o bundle do executável deste processo (o .app/.xpc/.appex que o contém) */
xpc_object_t xpc_bundle_create_main(void) {
    char exe[1024];
    memset(exe, 0, sizeof exe);
    if (proc_pidpath(getpid(), exe, sizeof exe) <= 0) return 0;
    char *cut = 0;
    const char *ends[] = { ".app/", ".xpc/", ".appex/" };
    for (int i = 0; i < 3; i++) {
        char *p = strstr(exe, ends[i]);
        if (p && (!cut || p > cut)) cut = p + strlen(ends[i]) - 1;
    }
    if (!cut) return 0;
    *cut = 0;
    return xpc_bundle_create(exe, 0);
}
void xpc_bundle_resolve_sync(xpc_object_t o) { if (IS_BUNDLE(o)) xbundle_resolve(o->u.ptr); }
void xpc_bundle_resolve(xpc_object_t o) { xpc_bundle_resolve_sync(o); }
void xpc_bundle_resolve_on_queue(xpc_object_t o, void *queue, void *ctx, void (*fn)(xpc_object_t, void *)) {
    (void)queue;
    xpc_bundle_resolve_sync(o);
    if (fn) fn(o, ctx);
}
int xpc_bundle_get_error(xpc_object_t o) { return IS_BUNDLE(o) ? ((xbundle_t *)o->u.ptr)->err : CX_EINVAL; }
const char *xpc_bundle_get_path(xpc_object_t o) { return IS_BUNDLE(o) ? ((xbundle_t *)o->u.ptr)->path : 0; }
const char *xpc_bundle_get_executable_path(xpc_object_t o) {
    if (!IS_BUNDLE(o)) return 0;
    xbundle_resolve(o->u.ptr);
    return ((xbundle_t *)o->u.ptr)->exec;
}
xpc_object_t xpc_bundle_get_info_dictionary(xpc_object_t o) {
    if (!IS_BUNDLE(o)) return 0;
    xbundle_resolve(o->u.ptr);
    return ((xbundle_t *)o->u.ptr)->info;
}
xpc_object_t xpc_bundle_copy_info_dictionary(xpc_object_t o) { xo_t *d = xpc_bundle_get_info_dictionary(o); return d ? xpc_copy(d) : 0; }
/* a chave XPCService do Info.plist (ServiceType, RunLoopType, JoinExistingSession...) */
xpc_object_t xpc_bundle_get_xpcservice_dictionary(xpc_object_t o) {
    xo_t *v = xpc_dictionary_get_value(xpc_bundle_get_info_dictionary(o), "XPCService");
    return v && v->type == &_xpc_type_dictionary ? v : 0;
}
/* os serviços XPC embutidos: um bundle por Contents/XPCServices/<nome>.xpc */
xpc_object_t xpc_bundle_copy_services(xpc_object_t o) {
    if (!IS_BUNDLE(o)) return 0;
    xo_t *a = xpc_array_create(0, 0);
    char dir[1100];
    snprintf(dir, sizeof dir, "%s/Contents/XPCServices", ((xbundle_t *)o->u.ptr)->path);
    void *d = opendir(dir);
    if (!d) return a;
    struct mac_dirent *e;
    while (a && (e = (struct mac_dirent *)readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n < 5 || strcmp(e->d_name + n - 4, ".xpc")) continue;
        char p[2200];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        xo_t *b = xpc_bundle_create(p, 0);
        if (b) { xpc_array_append_value(a, b); xpc_release(b); }
    }
    closedir(d);
    return a;
}

/* ---------------------------------------------------------------- xpc_file_transfer (SPI)
 * Um arquivo (descritor ou caminho) que o outro lado copia para um descritor ou um caminho. No mOS a cópia é
 * local, no mesmo processo: o objeto não atravessa o fio (no fio ele vira null). O bloco de término recebe o errno
 * (0 = sucesso). */
typedef struct { int fd; u64 size, id; volatile int canceled; } xft_t;
static u64 xft_seq;
#define IS_FT(o) ((o) && (o)->type == &_xpc_type_file_transfer && (o)->u.ptr)
static void xft_free(xo_t *o) {
    xft_t *t = o->u.ptr;
    if (!t) return;
    if (t->fd >= 0) close(t->fd);
    free(t);
}
static xo_t *xft_new(int fd) {
    fix_statics();
    xo_t *o = xnew(&_xpc_type_file_transfer);
    xft_t *t = o ? calloc(1, sizeof *t) : 0;
    if (!t) { if (o) xpc_release(o); if (fd >= 0) close(fd); return 0; }
    t->fd = fd;
    off_t end = lseek(fd, 0, 2);
    t->size = end > 0 ? (u64)end : 0;
    lseek(fd, 0, 0);
    t->id = __sync_add_and_fetch(&xft_seq, 1);
    o->u.ptr = t;
    return o;
}
xpc_object_t xpc_file_transfer_create_with_fd(int fd, void *queue, void *done) {
    (void)queue; (void)done;
    int d = fd >= 0 ? dup(fd) : -1;
    return d >= 0 ? xft_new(d) : 0;
}
xpc_object_t xpc_file_transfer_create_with_path(const char *path, void *queue, void *done) {
    (void)queue; (void)done;
    int fd = path ? open(path, 0) : -1;
    return fd >= 0 ? xft_new(fd) : 0;
}
u64 xpc_file_transfer_get_size(xpc_object_t o) { return IS_FT(o) ? ((xft_t *)o->u.ptr)->size : 0; }
u64 xpc_file_transfer_get_transfer_id(xpc_object_t o) { return IS_FT(o) ? ((xft_t *)o->u.ptr)->id : 0; }
void xpc_file_transfer_cancel(xpc_object_t o) { if (IS_FT(o)) ((xft_t *)o->u.ptr)->canceled = 1; }
static int xft_copy(xft_t *t, int out) {
    u8 buf[16384];
    if (lseek(t->fd, 0, 0) < 0) return CX_EIO;
    for (;;) {
        if (t->canceled) return 89;                      /* ECANCELED */
        ssize_t r = read(t->fd, buf, sizeof buf);
        if (r < 0) return CX_EIO;
        if (r == 0) return 0;
        for (ssize_t w = 0; w < r;) {
            ssize_t k = write(out, buf + w, (size_t)(r - w));
            if (k <= 0) return CX_EIO;
            w += k;
        }
    }
}
static void xft_done(void *block, int err) {
    if (block) ((void (*)(void *, int))((blk_t *)block)->invoke)(block, err);
}
void xpc_file_transfer_write_to_fd(xpc_object_t o, int fd, void *queue, void *done) {
    (void)queue;
    xft_done(done, IS_FT(o) && fd >= 0 ? xft_copy(o->u.ptr, fd) : CX_EINVAL);
}
void xpc_file_transfer_write_to_path(xpc_object_t o, const char *path, void *queue, void *done) {
    (void)queue;
    if (!IS_FT(o) || !path) { xft_done(done, CX_EINVAL); return; }
    int fd = open(path, 0x0001 | 0x0200 | 0x0400, 0644);   /* O_WRONLY | O_CREAT | O_TRUNC do macOS */
    if (fd < 0) { xft_done(done, CX_ENOENT); return; }
    int err = xft_copy(o->u.ptr, fd);
    close(fd);
    xft_done(done, err);
}

/* ---------------------------------------------------------------- xpc_create_with_format (SPI)
 * Gramática: { chave: valor, ... } | [ valor, ... ] | literal ("texto", 12, -3, 1.5, true, false, null) |
 * %string %int64 %uint64 %bool %double %date %data (ponteiro, tamanho) %uuid (ponteiro p/ 16 bytes) %fd
 * %value (um objeto XPC) %mach_send. A chave pode ser um identificador, um "texto" ou %string. */
typedef struct { const char *p; va_list *ap; int err; } xfmt_t;
static void xf_ws(xfmt_t *f) { while (*f->p == ' ' || *f->p == '\t' || *f->p == '\n' || *f->p == '\r') f->p++; }
static int xf_is_id(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.'; }
static char *xf_quoted(xfmt_t *f) {
    f->p++;
    sb_t s = { 0, 0, 0 };
    while (*f->p && *f->p != '"') {
        char c = *f->p++;
        if (c == '\\' && *f->p) {
            c = *f->p++;
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
        }
        sb_put(&s, &c, 1);
    }
    if (*f->p != '"') { f->err = 1; free(s.p); return 0; }
    f->p++;
    return s.p ? s.p : strdup("");
}
static xo_t *xf_value(xfmt_t *f, int depth);
static xo_t *xf_spec(xfmt_t *f) {
    char name[16];
    size_t n = 0;
    f->p++;
    while (xf_is_id(*f->p) && n < sizeof name - 1) name[n++] = *f->p++;
    name[n] = 0;
    va_list *ap = f->ap;
    if (!strcmp(name, "string")) { const char *s = va_arg(*ap, const char *); return s ? xpc_string_create(s) : xpc_null_create(); }
    if (!strcmp(name, "int64")) return xpc_int64_create(va_arg(*ap, i64));
    if (!strcmp(name, "uint64")) return xpc_uint64_create(va_arg(*ap, u64));
    if (!strcmp(name, "bool")) return xpc_bool_create(va_arg(*ap, int) != 0);
    if (!strcmp(name, "double")) return xpc_double_create(va_arg(*ap, double));
    if (!strcmp(name, "date")) return xpc_date_create(va_arg(*ap, i64));
    if (!strcmp(name, "data")) { const void *p = va_arg(*ap, const void *); size_t len = va_arg(*ap, size_t); return xpc_data_create(p, len); }
    if (!strcmp(name, "uuid")) { const u8 *u = va_arg(*ap, const u8 *); return u ? xpc_uuid_create(u) : xpc_null_create(); }
    if (!strcmp(name, "fd")) return xpc_fd_create(va_arg(*ap, int));
    if (!strcmp(name, "mach_send")) return xpc_mach_send_create(va_arg(*ap, unsigned));
    if (!strcmp(name, "value")) { xo_t *v = va_arg(*ap, xo_t *); return v ? xpc_retain(v) : xpc_null_create(); }
    f->err = 1;
    return 0;
}
static xo_t *xf_number(xfmt_t *f) {
    char *end = 0;
    const char *st = f->p;
    long long v = strtoll(st, &end, 0);
    if (end && (*end == '.' || *end == 'e' || *end == 'E')) {
        double d = strtod(st, &end);
        f->p = end;
        return xpc_double_create(d);
    }
    if (!end || end == st) { f->err = 1; return 0; }
    f->p = end;
    return xpc_int64_create((i64)v);
}
static xo_t *xf_value(xfmt_t *f, int depth) {
    xf_ws(f);
    if (depth > 32) { f->err = 1; return 0; }
    char c = *f->p;
    if (c == '{') {
        f->p++;
        xo_t *d = xpc_dictionary_create(0, 0, 0);
        for (;;) {
            xf_ws(f);
            if (*f->p == '}') { f->p++; return d; }
            char *key = 0;
            if (*f->p == '"') key = xf_quoted(f);
            else if (*f->p == '%') { f->p++; while (xf_is_id(*f->p)) f->p++; const char *k = va_arg(*f->ap, const char *); key = k ? strdup(k) : 0; }
            else { const char *st = f->p; while (xf_is_id(*f->p)) f->p++; if (f->p > st) { key = malloc((size_t)(f->p - st) + 1); if (key) { memcpy(key, st, (size_t)(f->p - st)); key[f->p - st] = 0; } } }
            xf_ws(f);
            if (!key || *f->p != ':') { free(key); f->err = 1; break; }
            f->p++;
            xo_t *v = xf_value(f, depth + 1);
            if (!v) { free(key); break; }
            xpc_dictionary_set_value(d, key, v);
            xpc_release(v);
            free(key);
            xf_ws(f);
            if (*f->p == ',') f->p++;
        }
        xpc_release(d);
        return 0;
    }
    if (c == '[') {
        f->p++;
        xo_t *a = xpc_array_create(0, 0);
        for (;;) {
            xf_ws(f);
            if (*f->p == ']') { f->p++; return a; }
            xo_t *v = xf_value(f, depth + 1);
            if (!v) break;
            xpc_array_append_value(a, v);
            xpc_release(v);
            xf_ws(f);
            if (*f->p == ',') f->p++;
        }
        xpc_release(a);
        return 0;
    }
    if (c == '%') return xf_spec(f);
    if (c == '"') { char *s = xf_quoted(f); xo_t *o = s ? xpc_string_create(s) : 0; free(s); return o; }
    if (!strncmp(f->p, "true", 4) && !xf_is_id(f->p[4])) { f->p += 4; return xpc_bool_create(1); }
    if (!strncmp(f->p, "false", 5) && !xf_is_id(f->p[5])) { f->p += 5; return xpc_bool_create(0); }
    if (!strncmp(f->p, "null", 4) && !xf_is_id(f->p[4])) { f->p += 4; return xpc_null_create(); }
    if ((c >= '0' && c <= '9') || c == '-' || c == '+') return xf_number(f);
    f->err = 1;
    return 0;
}
xpc_object_t xpc_create_with_format_and_arguments(const char *fmt, va_list ap) {
    if (!fmt) return 0;
    va_list cp;
    va_copy(cp, ap);
    xfmt_t f = { fmt, &cp, 0 };
    xo_t *o = xf_value(&f, 0);
    xf_ws(&f);
    va_end(cp);
    if (f.err || *f.p) { if (o) xpc_release(o); return 0; }
    return o;
}
xpc_object_t xpc_create_with_format(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    xo_t *o = xpc_create_with_format_and_arguments(fmt, ap);
    va_end(ap);
    return o;
}
/* a resposta de `original` com as chaves do dicionário do formato */
xpc_object_t xpc_create_reply_with_format_and_arguments(xpc_object_t original, const char *fmt, va_list ap) {
    xo_t *r = xpc_dictionary_create_reply(original);
    if (!r) return 0;
    xo_t *d = xpc_create_with_format_and_arguments(fmt, ap);
    if (d && IS_DICT(d))
        for (size_t i = 0; i < d->u.dict.n; i++) xpc_dictionary_set_value(r, d->u.dict.k[i], d->u.dict.v[i]);
    if (d) xpc_release(d);
    return r;
}
xpc_object_t xpc_create_reply_with_format(xpc_object_t original, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    xo_t *r = xpc_create_reply_with_format_and_arguments(original, fmt, ap);
    va_end(ap);
    return r;
}

/* ---------------------------------------------------------------- miudezas */
xpc_object_t _xpc_bool_create_distinct(Boolean v) { return xpc_bool_create_distinct(v); }
/* o handler de sessões entrantes pode ser trocado antes de activate */
void xpc_listener_set_incoming_session_handler(xpc_object_t lo, void *handler) {
    if (!IS_LIS(lo) || !handler) return;
    if (lo->u.lis->on_session) _Block_release(lo->u.lis->on_session);
    lo->u.lis->on_session = _Block_copy(handler);
}
/* a instância pedida pelo par (xpc_connection_set_instance do outro lado não atravessa o fio: zero) */
void xpc_connection_get_peer_instance(xpc_connection_t c, u8 *uuid) { xpc_connection_get_instance(c, uuid); }
/* uma sessão de usuário só (sem sessões múltiplas do launchd) */
Boolean xpc_user_sessions_enabled(void) { return 0; }
/* token de auditoria de um pid (mesmo formato de xpc_connection_get_audit_token: pid em val[5]) */
int xpc_generate_audit_token(int pid, void *tok) {
    if (!tok || pid <= 0) return CX_EINVAL;
    u32 *v = tok;
    memset(v, 0, 32);
    v[0] = v[1] = 501;
    v[2] = v[3] = 20;
    v[5] = (u32)pid;
    v[7] = 1;
    return 0;
}
/* identidade de assinatura: os binários do mOS são ADHOC, sem identificador assinado (csops) */
char *xpc_copy_code_signing_identity_for_token(const void *token) { (void)token; return 0; }
/* versão "iOS" do Mac Catalyst que acompanha a versão do sistema relatada (os_system_version_get_current_version) */
int os_system_version_get_current_version(u32 v[3]);
int os_system_version_get_ios_support_version(u32 v[3]) {
    u32 mac[3];
    if (!v || os_system_version_get_current_version(mac) != 0) return -1;
    v[0] = mac[0] >= 11 ? mac[0] + 3 : 14;       /* macOS 11 -> iOS 14, 12 -> 15, 13 -> 16, 14 -> 17 */
    v[1] = mac[1];
    v[2] = 0;
    return 0;
}
/* fora do simulador: o host é o próprio sistema */
int os_system_version_sim_get_current_host_version(u32 v[3]) { return os_system_version_get_current_version(v); }
