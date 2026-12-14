/*
 * mOS — teste de host da libxpc do libSystem (userland/libsystem/xpc.c): xpc_shmem_*, descritores (fd) no fio e
 * conexão de serviço Mach (ouvinte, par, reply_sync, serviço ausente), com o Mach de verdade do macOS embaixo. O runtime ObjC do mOS é trocado por um falso
 * mínimo (classe, retain/release, dealloc) e a libdispatch por chamadas na hora.
 *
 * Só no macOS (precisa de mach_msg, entradas de memória e fileports reais):
 *   gcc -O1 -w -DMOS_LIBSYS_SYSCALL -Iuserland/libsystem -c userland/libsystem/xpc.c -o /tmp/xpc_ls.o
 *   gcc -O1 -Wall -fblocks -pthread tools/xpc_host.c /tmp/xpc_ls.o -o /tmp/xpc_host && /tmp/xpc_host
 *
 * O que vale: o xpc.c chama as rotinas Mach com a semântica do XNU (make_memory_entry sobre a região, vm_map da
 * entrada, fileport no descritor de porta). O kernel do mOS implementa as mesmas rotinas (kernel/proc/machipc.c);
 * este teste não roda o kernel do mOS. O fio é exercitado dentro de um processo (xpc_pipe_routine numa thread,
 * xpc_pipe_receive na outra): o nome da porta recebida é deste espaço, como seria no processo que recebe.
 */
#define _DARWIN_C_SOURCE
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/mman.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>

static int ok, bad;
#define CHECK(c, ...) do { if (c) ok++; else { bad++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---------------------------------------------------------------- runtime ObjC falso */
typedef void *(*imp_t)(void *, const char *, ...);
typedef struct fcls { struct fcls *super; char name[64]; struct { const char *sel; imp_t imp; } m[16]; int nm; } fcls_t;
static fcls_t nsobject = { 0, "NSObject", { { 0, 0 } }, 0 };
static pthread_mutex_t rt_mu;
static pthread_once_t rt_once = PTHREAD_ONCE_INIT;
static void rt_init(void) {
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&rt_mu, &a);
}
static void rt_lock(void) { pthread_once(&rt_once, rt_init); pthread_mutex_lock(&rt_mu); }
static void rt_unlock(void) { pthread_mutex_unlock(&rt_mu); }
#define LIVE_N 65536
static void *live[LIVE_N];
static int *refc(void *o) { return (int *)((char *)o - 16); }
static int is_live(void *o) {
    for (size_t h = ((uintptr_t)o >> 4) % LIVE_N, i = 0; i < LIVE_N; i++, h = (h + 1) % LIVE_N) {
        if (live[h] == o) return 1;
        if (!live[h]) return 0;
    }
    return 0;
}
static void live_add(void *o) {
    for (size_t h = ((uintptr_t)o >> 4) % LIVE_N;; h = (h + 1) % LIVE_N)
        if (!live[h] || live[h] == (void *)1) { live[h] = o; return; }
}
static void live_del(void *o) {
    for (size_t h = ((uintptr_t)o >> 4) % LIVE_N, i = 0; i < LIVE_N && live[h]; i++, h = (h + 1) % LIVE_N)
        if (live[h] == o) { live[h] = (void *)1; return; }   /* lápide */
}
static int nobjs;
static const char *sels[256];
static int nsels;
static pthread_mutex_t sel_mu = PTHREAD_MUTEX_INITIALIZER;
const char *sel_registerName(const char *n) {
    pthread_mutex_lock(&sel_mu);
    const char *r = 0;
    for (int i = 0; i < nsels && !r; i++) if (!strcmp(sels[i], n)) r = sels[i];
    if (!r) r = sels[nsels++] = strdup(n);
    pthread_mutex_unlock(&sel_mu);
    return r;
}
const char *sel_getName(const char *s) { return s; }
static void *ns_dealloc(void *self, const char *c) {
    (void)c;
    live_del(self);
    nobjs--;
    free((char *)self - 16);
    return 0;
}
void *cx_class_named(const char *n) {
    if (!strcmp(n, "NSObject")) {
        if (!nsobject.nm) { nsobject.m[0].sel = sel_registerName("dealloc"); nsobject.m[0].imp = (imp_t)ns_dealloc; nsobject.nm = 1; }
        return &nsobject;
    }
    return 0;
}
static imp_t find_imp(fcls_t *k, const char *sel) {
    for (; k; k = k->super)
        for (int i = 0; i < k->nm; i++) if (k->m[i].sel == sel) return k->m[i].imp;
    return 0;
}
imp_t class_getMethodImplementation(void *k, const char *s) { return find_imp(k, s); }
void *objc_allocateClassPair(void *super, const char *name, unsigned long extra) {
    (void)extra;
    fcls_t *k = calloc(1, sizeof *k);
    k->super = super;
    snprintf(k->name, sizeof k->name, "%s", name);
    return k;
}
void objc_registerClassPair(void *k) { (void)k; }
int class_addIvar(void *k, const char *n, unsigned long s, unsigned char a, const char *t) { (void)k; (void)n; (void)s; (void)a; (void)t; return 1; }
int class_addMethod(void *k, const char *s, imp_t imp, const char *t) {
    (void)t;
    fcls_t *c = k;
    if (c->nm >= 16) return 0;
    c->m[c->nm].sel = s;
    c->m[c->nm++].imp = imp;
    return 1;
}
imp_t class_replaceMethod(void *k, const char *s, imp_t imp, const char *t) {
    fcls_t *c = k;
    for (int i = 0; i < c->nm; i++) if (c->m[i].sel == s) { imp_t o = c->m[i].imp; c->m[i].imp = imp; return o; }
    class_addMethod(k, s, imp, t);
    return 0;
}
void *class_createInstance(void *k, unsigned long extra) {
    char *p = calloc(1, 16 + 256 + extra);
    void *o = p + 16;
    *(void **)o = k;
    *refc(o) = 1;
    rt_lock();
    live_add(o);
    nobjs++;
    rt_unlock();
    return o;
}
void *cx_alloc_instance(void *k, unsigned long extra) { return class_createInstance(k, extra); }
void *objc_retain(void *o) { rt_lock(); if (o && is_live(o)) (*refc(o))++; rt_unlock(); return o; }
void objc_release(void *o) {
    rt_lock();
    if (!o || !is_live(o) || --*refc(o) > 0) { rt_unlock(); return; }
    imp_t d = find_imp(*(fcls_t **)o, sel_registerName("dealloc"));
    if (d) d(o, sel_registerName("dealloc"));
    rt_unlock();
}
void *objc_autorelease(void *o) { return o; }
void *objc_msgSend(void *o, const char *s, ...) { (void)o; (void)s; return 0; }
const char *cx_class_name(void *k) { return k ? ((fcls_t *)k)->name : ""; }
unsigned long cx_instance_size(void *k) { (void)k; return 256; }
int cx_responds(void *o, const char *s) { (void)o; (void)s; return 0; }
int cx_is_str(void *o) { (void)o; return 0; }
const char *cx_cstr(void *o) { (void)o; return ""; }
void *cx_str(const char *s) { (void)s; return 0; }
long cx_num_i(void *o) { (void)o; return 0; }
void *cx_plist_file(const char *p) { (void)p; return 0; }
void *cx_plist_parse(const void *b, unsigned long n) { (void)b; (void)n; return 0; }
int cx_launchd_submit(const char *label, const char *path, const char *const *argv, const char *const *mach) {
    (void)label; (void)path; (void)argv; (void)mach; return -1;
}
void *SecTaskCreateFromSelf(void *a) { (void)a; return 0; }
void *SecTaskCopyValueForEntitlement(void *t, void *e, void **err) { (void)t; (void)e; if (err) *err = 0; return 0; }
typedef struct { long major, minor, patch; } osv_t;
osv_t os_system_version_get_current_version(void) { osv_t v = { 15, 0, 0 }; return v; }
void *vproc_transaction_begin(void *v) { (void)v; return (void *)1; }
void vproc_transaction_end(void *v, void *t) { (void)v; (void)t; }
unsigned long vproc_transaction_count(void) { return 0; }

/* libdispatch na hora (como a do mOS) */
void dispatch_async_f(void *q, void *c, void (*fn)(void *)) { (void)q; fn(c); }
void dispatch_async(void *q, void (^b)(void)) { (void)q; b(); }

/* o xpc.c usa 0x103 (TASK_PORT do mOS) como nome da própria task em algumas rotinas: aqui vira o do macOS */
#define FIX(t) ((t) == 0x103u ? mach_task_self() : (t))
#define NEXT(fn) static __typeof__(&fn) real; if (!real) real = (__typeof__(&fn))dlsym(RTLD_NEXT, #fn)
kern_return_t mach_port_allocate(ipc_space_t t, mach_port_right_t r, mach_port_name_t *n) {
    NEXT(mach_port_allocate);
    return real(FIX(t), r, n);
}
kern_return_t mach_port_deallocate(ipc_space_t t, mach_port_name_t n) {
    NEXT(mach_port_deallocate);
    return real(FIX(t), n);
}
kern_return_t mach_port_mod_refs(ipc_space_t t, mach_port_name_t n, mach_port_right_t r, mach_port_delta_t d) {
    NEXT(mach_port_mod_refs);
    return real(FIX(t), n, r, d);
}
kern_return_t mach_port_request_notification(ipc_space_t t, mach_port_name_t n, mach_msg_id_t v, mach_port_mscount_t s,
                                             mach_port_t nt, mach_msg_type_name_t d, mach_port_t *prev) {
    NEXT(mach_port_request_notification);
    return real(FIX(t), n, v, s, nt, d, prev);
}
/* bootstrap falso: o launchd do macOS não deixa um processo qualquer fazer check_in de um nome. Aqui o check_in
 * cria a porta (recepção + envio) e o look_up devolve um envio novo dela. */
static struct { char name[96]; mach_port_t port; } bs[8];
static pthread_mutex_t bs_mu = PTHREAD_MUTEX_INITIALIZER;
kern_return_t bootstrap_check_in(mach_port_t bp, const char *name, mach_port_t *port) {
    (void)bp;
    pthread_mutex_lock(&bs_mu);
    for (int i = 0; i < 8; i++)
        if (!bs[i].name[0]) {
            mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &bs[i].port);
            mach_port_insert_right(mach_task_self(), bs[i].port, bs[i].port, MACH_MSG_TYPE_MAKE_SEND);
            snprintf(bs[i].name, sizeof bs[i].name, "%s", name);
            *port = bs[i].port;
            pthread_mutex_unlock(&bs_mu);
            return 0;
        }
    pthread_mutex_unlock(&bs_mu);
    return 1100;
}
kern_return_t bootstrap_look_up(mach_port_t bp, const char *name, mach_port_t *port) {
    (void)bp;
    pthread_mutex_lock(&bs_mu);
    for (int i = 0; i < 8; i++)
        if (bs[i].name[0] && !strcmp(bs[i].name, name)) {
            mach_port_mod_refs(mach_task_self(), bs[i].port, MACH_PORT_RIGHT_SEND, 1);
            *port = bs[i].port;
            pthread_mutex_unlock(&bs_mu);
            return 0;
        }
    pthread_mutex_unlock(&bs_mu);
    *port = 0;
    return 1102;   /* BOOTSTRAP_UNKNOWN_SERVICE */
}
kern_return_t mach_port_insert_right(ipc_space_t t, mach_port_name_t n, mach_port_t p, mach_msg_type_name_t d) {
    NEXT(mach_port_insert_right);
    return real(FIX(t), n, p, d);
}

/* ---------------------------------------------------------------- a API testada (protótipos do SDK) */
typedef void *xpc_object_t;
typedef const struct _xpc_type_s *xpc_type_t;
extern const struct _xpc_type_s _xpc_type_shmem, _xpc_type_fd, _xpc_type_dictionary;
xpc_object_t xpc_shmem_create(void *region, size_t len);
xpc_object_t xpc_shmem_create_readonly(void *region, size_t len);
size_t xpc_shmem_map(xpc_object_t o, void **region);
size_t xpc_shmem_get_length(xpc_object_t o);
unsigned _xpc_shmem_get_mach_port(xpc_object_t o);
xpc_type_t xpc_get_type(xpc_object_t o);
xpc_object_t xpc_copy(xpc_object_t o);
int xpc_equal(xpc_object_t a, xpc_object_t b);
char *xpc_copy_description(xpc_object_t o);
void xpc_release(xpc_object_t o);
xpc_object_t xpc_dictionary_create(const char *const *k, const xpc_object_t *v, size_t n);
void xpc_dictionary_set_value(xpc_object_t d, const char *k, xpc_object_t v);
xpc_object_t xpc_dictionary_get_value(xpc_object_t d, const char *k);
void xpc_dictionary_set_int64(xpc_object_t d, const char *k, int64_t v);
int64_t xpc_dictionary_get_int64(xpc_object_t d, const char *k);
void xpc_dictionary_set_string(xpc_object_t d, const char *k, const char *v);
const char *xpc_dictionary_get_string(xpc_object_t d, const char *k);
void xpc_dictionary_set_fd(xpc_object_t d, const char *k, int fd);
int xpc_dictionary_dup_fd(xpc_object_t d, const char *k);
xpc_object_t xpc_dictionary_create_reply(xpc_object_t o);
xpc_object_t xpc_array_create(const xpc_object_t *v, size_t n);
void xpc_array_append_value(xpc_object_t a, xpc_object_t v);
xpc_object_t xpc_array_get_value(xpc_object_t a, size_t i);
xpc_object_t xpc_fd_create(int fd);
int xpc_fd_dup(xpc_object_t o);
void *xpc_pipe_create_from_port(unsigned port, uint64_t flags);
int xpc_pipe_routine(void *pipe, xpc_object_t msg, xpc_object_t *reply);
int xpc_pipe_receive(unsigned port, xpc_object_t *msg);
int xpc_pipe_routine_reply(xpc_object_t reply);
typedef void *xpc_connection_t;
extern const struct _xpc_type_s _xpc_type_connection, _xpc_type_error;
extern struct _xpc_dummy _xpc_error_connection_invalid;
xpc_connection_t xpc_connection_create_mach_service(const char *name, void *q, uint64_t flags);
void xpc_connection_set_event_handler(xpc_connection_t c, void (^h)(xpc_object_t));
void xpc_connection_resume(xpc_connection_t c);
void xpc_connection_cancel(xpc_connection_t c);
void xpc_connection_send_message(xpc_connection_t c, xpc_object_t m);
xpc_object_t xpc_connection_send_message_with_reply_sync(xpc_connection_t c, xpc_object_t m);
int xpc_connection_get_pid(xpc_connection_t c);
const char *xpc_dictionary_get_string(xpc_object_t d, const char *k);

/* ---------------------------------------------------------------- cliente numa thread, servidor na principal */
static void *g_pipe;
static xpc_object_t g_req, g_reply;
static int g_rc = -1;
static void *client(void *a) {
    (void)a;
    g_rc = xpc_pipe_routine(g_pipe, g_req, &g_reply);
    return 0;
}

static size_t pgsz;

static void test_shmem_local(void) {
    char *r = mmap(0, pgsz * 2, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    CHECK(r != MAP_FAILED, "mmap");
    strcpy(r, "antes");
    xpc_object_t s = xpc_shmem_create(r, pgsz + 100);
    CHECK(s && xpc_get_type(s) == &_xpc_type_shmem, "xpc_shmem_create devolve um shmem");
    CHECK(xpc_shmem_get_length(s) == pgsz + 100, "get_length = o tamanho pedido (%zu)", xpc_shmem_get_length(s));
    CHECK(_xpc_shmem_get_mach_port(s) != 0, "a entrada é uma porta");
    void *m = 0;
    size_t n = xpc_shmem_map(s, &m);
    CHECK(n == pgsz * 2, "map devolve múltiplo da página (%zu)", n);
    CHECK(m && m != r, "map num endereço novo");
    CHECK(m && !strcmp(m, "antes"), "o mapeamento vê o conteúdo");
    if (m) {
        strcpy(r, "depois");
        CHECK(!strcmp(m, "depois"), "escrita na região aparece no mapeamento (memória compartilhada, não cópia)");
        strcpy((char *)m + pgsz, "pela outra");
        CHECK(!strcmp(r + pgsz, "pela outra"), "escrita no mapeamento aparece na região (segunda página)");
        munmap(m, n);
    }
    xpc_object_t c = xpc_copy(s);
    CHECK(c && xpc_equal(c, s), "xpc_copy de shmem é igual");
    char *d = xpc_copy_description(s);
    CHECK(d && strstr(d, "shmem") && strstr(d, "read-write"), "descrição: %s", d ? d : "(nula)");
    free(d);
    xpc_release(c);
    xpc_release(s);

    xpc_object_t ro = xpc_shmem_create_readonly(r, pgsz);
    CHECK(ro != 0, "create_readonly");
    m = 0;
    n = xpc_shmem_map(ro, &m);
    CHECK(n == pgsz && m && !strcmp(m, "depois"), "readonly mapeia e lê");
    if (m) {
        vm_region_basic_info_data_64_t bi;
        mach_msg_type_number_t cnt = VM_REGION_BASIC_INFO_COUNT_64;
        mach_vm_address_t ad = (mach_vm_address_t)(uintptr_t)m;
        mach_vm_size_t sz = 0;
        mach_port_t on = 0;
        kern_return_t kr = mach_vm_region(mach_task_self(), &ad, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&bi, &cnt, &on);
        CHECK(kr == KERN_SUCCESS && !(bi.protection & VM_PROT_WRITE) && !(bi.max_protection & VM_PROT_WRITE),
              "readonly: o mapeamento não tem escrita (prot %d max %d)", bi.protection, bi.max_protection);
        munmap(m, n);
    }
    xpc_release(ro);
    CHECK(xpc_shmem_create(0, 10) == 0 && xpc_shmem_create(r, 0) == 0, "região nula ou tamanho 0: NULL");
    CHECK(xpc_shmem_map(xpc_dictionary_create(0, 0, 0), &m) == 0, "map de um não-shmem devolve 0");
    munmap(r, pgsz * 2);
}

static void test_wire(void) {
    mach_port_t p = 0;
    CHECK(mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p) == 0, "porta do servidor");
    mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND);
    g_pipe = xpc_pipe_create_from_port(p, 0);

    char *r = mmap(0, pgsz, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    strcpy(r, "compartilhado");
    char tmpl[] = "/tmp/xpc_host_XXXXXX";
    int fd = mkstemp(tmpl);
    unlink(tmpl);
    write(fd, "abcdef", 6);
    lseek(fd, 2, SEEK_SET);

    g_req = xpc_dictionary_create(0, 0, 0);
    xpc_dictionary_set_string(g_req, "op", "mapear");
    xpc_object_t s = xpc_shmem_create(r, 64);
    xpc_dictionary_set_value(g_req, "mem", s);
    xpc_dictionary_set_fd(g_req, "arq", fd);
    xpc_object_t arr = xpc_array_create(0, 0);
    xpc_object_t fo = xpc_fd_create(fd);
    xpc_array_append_value(arr, fo);
    xpc_release(fo);
    xpc_dictionary_set_value(g_req, "lista", arr);
    xpc_release(arr);

    pthread_t th;
    pthread_create(&th, 0, client, 0);
    xpc_object_t got = 0;
    int rc = xpc_pipe_receive(p, &got);
    CHECK(rc == 0 && got, "xpc_pipe_receive (rc %d)", rc);
    if (got) {
        CHECK(xpc_dictionary_get_string(got, "op") && !strcmp(xpc_dictionary_get_string(got, "op"), "mapear"), "string no fio");
        xpc_object_t gs = xpc_dictionary_get_value(got, "mem");
        CHECK(gs && xpc_get_type(gs) == &_xpc_type_shmem, "shmem atravessa o fio");
        CHECK(xpc_shmem_get_length(gs) == 64, "tamanho no fio (%zu)", xpc_shmem_get_length(gs));
        void *m = 0;
        size_t n = gs ? xpc_shmem_map(gs, &m) : 0;
        CHECK(n == pgsz && m && !strcmp(m, "compartilhado"), "quem recebe mapeia a mesma memória");
        if (m) {
            strcpy(m, "resposta do servidor");
            CHECK(!strcmp(r, "resposta do servidor"), "escrita de quem recebeu aparece em quem enviou");
            munmap(m, n);
        }
        int gfd = xpc_dictionary_dup_fd(got, "arq");
        CHECK(gfd >= 0 && gfd != fd, "fd atravessa o fio como outro descritor (%d)", gfd);
        if (gfd >= 0) {
            char b[8] = { 0 };
            CHECK(read(gfd, b, 2) == 2 && !memcmp(b, "cd", 2), "mesma descrição de arquivo: posição compartilhada (%s)", b);
            CHECK(lseek(fd, 0, SEEK_CUR) == 4, "a leitura do outro lado andou a posição do original");
            close(gfd);
        }
        xpc_object_t la = xpc_dictionary_get_value(got, "lista");
        xpc_object_t lf = la ? xpc_array_get_value(la, 0) : 0;
        CHECK(lf && xpc_get_type(lf) == &_xpc_type_fd, "fd dentro de array");
        int afd = lf ? xpc_fd_dup(lf) : -1;
        CHECK(afd >= 0, "fd do array vale");
        if (afd >= 0) close(afd);

        xpc_object_t rep = xpc_dictionary_create_reply(got);
        CHECK(rep != 0, "create_reply");
        xpc_dictionary_set_int64(rep, "res", 42);
        xpc_object_t s2 = xpc_shmem_create_readonly(r, 16);
        xpc_dictionary_set_value(rep, "ro", s2);
        xpc_release(s2);
        CHECK(xpc_pipe_routine_reply(rep) == 0, "routine_reply");
        xpc_release(rep);
        xpc_release(got);
    }
    pthread_join(th, 0);
    CHECK(g_rc == 0 && g_reply, "xpc_pipe_routine (rc %d)", g_rc);
    if (g_reply) {
        CHECK(xpc_dictionary_get_int64(g_reply, "res") == 42, "resposta");
        xpc_object_t ro = xpc_dictionary_get_value(g_reply, "ro");
        void *m = 0;
        size_t n = ro ? xpc_shmem_map(ro, &m) : 0;
        CHECK(n == pgsz && m && !strcmp(m, "resposta do servidor"), "shmem só leitura volta na resposta");
        if (m) munmap(m, n);
        xpc_release(g_reply);
    }
    xpc_release(s);
    xpc_release(g_req);
    close(fd);
    munmap(r, pgsz);
}

/* conexão de serviço Mach: ouvinte e cliente no mesmo processo, por mach_msg de verdade */
static volatile int peers, invalid_seen, peer_invalid;
static void test_connection(void) {
    xpc_connection_t lis = xpc_connection_create_mach_service("org.mos.teste.xpc", 0, 1 /* LISTENER */);
    xpc_connection_set_event_handler(lis, ^(xpc_object_t peer) {
        if (xpc_get_type(peer) != &_xpc_type_connection) return;
        peers++;
        xpc_connection_set_event_handler(peer, ^(xpc_object_t m) {
            if (m == (void *)&_xpc_error_connection_invalid) { peer_invalid++; return; }
            if (xpc_get_type(m) != &_xpc_type_dictionary) return;
            xpc_object_t rep = xpc_dictionary_create_reply(m);
            xpc_dictionary_set_int64(rep, "soma", xpc_dictionary_get_int64(m, "a") + xpc_dictionary_get_int64(m, "b"));
            void *mm = 0;
            xpc_object_t sh = xpc_dictionary_get_value(m, "mem");
            size_t n = sh ? xpc_shmem_map(sh, &mm) : 0;
            if (n) { strcpy(mm, "escrito pelo serviço"); munmap(mm, n); }
            xpc_connection_send_message(peer, rep);
            xpc_release(rep);
        });
        xpc_connection_resume(peer);
    });
    xpc_connection_resume(lis);

    xpc_connection_t c = xpc_connection_create_mach_service("org.mos.teste.xpc", 0, 0);
    xpc_connection_set_event_handler(c, ^(xpc_object_t e) { (void)e; });
    xpc_connection_resume(c);
    char *r = mmap(0, pgsz, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    xpc_object_t m = xpc_dictionary_create(0, 0, 0);
    xpc_dictionary_set_int64(m, "a", 40);
    xpc_dictionary_set_int64(m, "b", 2);
    xpc_object_t sh = xpc_shmem_create(r, pgsz);
    xpc_dictionary_set_value(m, "mem", sh);
    xpc_release(sh);
    xpc_object_t rep = xpc_connection_send_message_with_reply_sync(c, m);
    CHECK(peers == 1, "o ouvinte recebeu um par (%d)", peers);
    CHECK(rep && xpc_get_type(rep) == &_xpc_type_dictionary, "send_message_with_reply_sync devolve um dicionário");
    CHECK(rep && xpc_dictionary_get_int64(rep, "soma") == 42, "a resposta do serviço");
    CHECK(!strcmp(r, "escrito pelo serviço"), "o serviço escreveu na memória do cliente pelo shmem");
    CHECK(xpc_connection_get_pid(c) == getpid(), "pid do par pelo trailer de auditoria (%d)", xpc_connection_get_pid(c));
    if (rep) xpc_release(rep);
    xpc_release(m);
    munmap(r, pgsz);
    /* cancel do cliente: a recepção dele morre, o serviço recebe o aviso de nome morto e o par vira INVALID */
    xpc_connection_cancel(c);
    for (int i = 0; i < 200 && !peer_invalid; i++) usleep(10000);
    CHECK(peer_invalid == 1, "cancel do cliente: o par do serviço recebe XPC_ERROR_CONNECTION_INVALID (%d)", peer_invalid);

    xpc_connection_t nx = xpc_connection_create_mach_service("org.mos.nao.existe", 0, 0);
    xpc_connection_set_event_handler(nx, ^(xpc_object_t e) { if (e == (void *)&_xpc_error_connection_invalid) invalid_seen++; });
    xpc_connection_resume(nx);
    CHECK(invalid_seen == 1, "serviço ausente: o handler recebe XPC_ERROR_CONNECTION_INVALID uma vez (%d)", invalid_seen);
    xpc_object_t q = xpc_dictionary_create(0, 0, 0);
    xpc_object_t er = xpc_connection_send_message_with_reply_sync(nx, q);
    CHECK(er == (void *)&_xpc_error_connection_invalid, "serviço ausente: o sync devolve o mesmo erro");
    xpc_release(q);
}

/* xpc_session / xpc_listener (a API nova do macOS 14): sessão par por cliente, reply_sync, erro rico */
typedef void *xpc_session_t;
xpc_object_t xpc_listener_create(const char *svc, void *q, uint64_t flags, void (^h)(xpc_session_t), xpc_object_t *err);
void xpc_listener_cancel(xpc_object_t l);
xpc_session_t xpc_session_create_mach_service(const char *name, void *q, uint64_t flags, xpc_object_t *err);
void xpc_session_set_incoming_message_handler(xpc_session_t s, void (^h)(xpc_object_t));
xpc_object_t xpc_session_send_message(xpc_session_t s, xpc_object_t m);
xpc_object_t xpc_session_send_message_with_reply_sync(xpc_session_t s, xpc_object_t m, xpc_object_t *err);
void xpc_session_cancel(xpc_session_t s);
char *xpc_rich_error_copy_description(xpc_object_t e);
static volatile int sessions;
static void test_session(void) {
    xpc_object_t err = 0;
    xpc_object_t lis = xpc_listener_create("org.mos.teste.sessao", 0, 0, ^(xpc_session_t peer) {
        sessions++;
        xpc_session_set_incoming_message_handler(peer, ^(xpc_object_t m) {
            xpc_object_t rep = xpc_dictionary_create_reply(m);
            if (!rep) return;
            xpc_dictionary_set_int64(rep, "dobro", 2 * xpc_dictionary_get_int64(m, "x"));
            xpc_session_send_message(peer, rep);
            xpc_release(rep);
        });
    }, &err);
    CHECK(lis && !err, "xpc_listener_create");
    xpc_session_t s = xpc_session_create_mach_service("org.mos.teste.sessao", 0, 0, &err);
    CHECK(s && !err, "xpc_session_create_mach_service");
    if (s) {
        xpc_object_t m = xpc_dictionary_create(0, 0, 0);
        xpc_dictionary_set_int64(m, "x", 21);
        xpc_object_t rep = xpc_session_send_message_with_reply_sync(s, m, &err);
        CHECK(rep && !err && xpc_dictionary_get_int64(rep, "dobro") == 42, "sessão: reply_sync");
        CHECK(sessions == 1, "o ouvinte recebeu uma sessão par (%d)", sessions);
        if (rep) xpc_release(rep);
        xpc_release(m);
        xpc_session_cancel(s);
        xpc_release(s);
    }
    xpc_session_t nx = xpc_session_create_mach_service("org.mos.sessao.nao.existe", 0, 0, &err);
    char *d = err ? xpc_rich_error_copy_description(err) : 0;
    CHECK(!nx && err && d && d[0], "serviço ausente: sessão NULL e erro rico (%s)", d ? d : "-");
    free(d);
    if (lis) xpc_listener_cancel(lis);
}

/* xpc_activity: o agendador do próprio processo */
extern const char *const XPC_ACTIVITY_DELAY, *const XPC_ACTIVITY_REPEATING, *const XPC_ACTIVITY_INTERVAL;
extern void *const XPC_ACTIVITY_CHECK_IN;
void xpc_activity_register(const char *id, xpc_object_t crit, void (^h)(xpc_object_t));
void xpc_activity_unregister(const char *id);
long xpc_activity_get_state(xpc_object_t a);
int xpc_activity_set_state(xpc_object_t a, long st);
xpc_object_t xpc_activity_copy_criteria(xpc_object_t a);
void xpc_activity_set_criteria(xpc_object_t a, xpc_object_t c);
int xpc_activity_run(const char *id);
void xpc_dictionary_set_bool(xpc_object_t d, const char *k, int v);
static volatile int act_runs, act_state_ok, act_checkin, act_checkin_null, act_rep, act_cont;
static volatile xpc_object_t act_cont_obj;
static void wait_for(volatile int *v, int n) { for (int i = 0; i < 300 && *v < n; i++) usleep(10000); }
static void test_activity(void) {
    xpc_object_t c = xpc_dictionary_create(0, 0, 0);
    xpc_dictionary_set_int64(c, XPC_ACTIVITY_DELAY, 0);
    xpc_activity_register("org.mos.teste.uma", c, ^(xpc_object_t a) {
        if (xpc_activity_get_state(a) == 2 /* RUN */) act_state_ok++;
        act_runs++;
    });
    wait_for(&act_runs, 1);
    usleep(150000);
    CHECK(act_runs == 1 && act_state_ok == 1, "atividade sem Repeating roda uma vez, em RUN (%d)", act_runs);

    xpc_activity_register("org.mos.teste.checkin", XPC_ACTIVITY_CHECK_IN, ^(xpc_object_t a) {
        long st = xpc_activity_get_state(a);
        if (st == 0 /* CHECK_IN */) {
            act_checkin++;
            xpc_object_t cur = xpc_activity_copy_criteria(a);
            if (!cur) act_checkin_null++;
            xpc_activity_set_criteria(a, c);
        } else if (st == 2) act_runs++;
    });
    CHECK(act_checkin == 1 && act_checkin_null == 1, "CHECK_IN: o handler roda já, com critérios nulos");
    wait_for(&act_runs, 2);
    CHECK(act_runs == 2, "depois de set_criteria no CHECK_IN, a atividade roda (%d)", act_runs);

    xpc_object_t r = xpc_dictionary_create(0, 0, 0);
    xpc_dictionary_set_int64(r, XPC_ACTIVITY_DELAY, 3600);
    xpc_dictionary_set_bool(r, XPC_ACTIVITY_REPEATING, 1);
    xpc_dictionary_set_int64(r, XPC_ACTIVITY_INTERVAL, 3600);
    xpc_activity_register("org.mos.teste.repete", r, ^(xpc_object_t a) { (void)a; act_rep++; });
    usleep(200000);
    CHECK(act_rep == 0, "Delay de 1 h: não roda antes");
    CHECK(xpc_activity_run("org.mos.teste.repete") == 0, "xpc_activity_run acha a atividade");
    wait_for(&act_rep, 1);
    CHECK(act_rep == 1, "xpc_activity_run tira da espera (%d)", act_rep);
    xpc_activity_unregister("org.mos.teste.repete");
    CHECK(xpc_activity_run("org.mos.teste.repete") != 0, "depois de unregister, run não acha");

    xpc_activity_register("org.mos.teste.continua", c, ^(xpc_object_t a) {
        if (xpc_activity_get_state(a) != 2) return;
        xpc_activity_set_state(a, 4 /* CONTINUE */);
        act_cont_obj = a;
        act_cont++;
    });
    wait_for(&act_cont, 1);
    CHECK(act_cont == 1 && act_cont_obj && xpc_activity_get_state(act_cont_obj) == 4, "CONTINUE segura a atividade");
    if (act_cont_obj) {
        xpc_activity_set_state(act_cont_obj, 5 /* DONE */);
        usleep(300000);
        CHECK(act_cont == 1, "DONE encerra sem nova execução");
    }
    xpc_release(c);
    xpc_release(r);
}

int main(void) {
    pgsz = (size_t)getpagesize();
    test_shmem_local();
    test_wire();
    test_connection();
    test_session();
    test_activity();
    printf("xpc_host: %d/%d ok%s\n", ok, ok + bad, bad ? " — FALHOU" : "");
    return bad ? 1 : 0;
}
