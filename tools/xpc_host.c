/*
 * mOS — teste de host da libxpc do libSystem (userland/libsystem/xpc.c): modelo de objetos, xpc_shmem_* e
 * descritores (fd) no fio, com o Mach de verdade do macOS embaixo. O runtime ObjC do mOS é trocado por um falso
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
const char *sel_registerName(const char *n) {
    for (int i = 0; i < nsels; i++) if (!strcmp(sels[i], n)) return sels[i];
    return sels[nsels++] = strdup(n);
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
    live_add(o);
    nobjs++;
    return o;
}
void *cx_alloc_instance(void *k, unsigned long extra) { return class_createInstance(k, extra); }
void *objc_retain(void *o) { if (o && is_live(o)) (*refc(o))++; return o; }
void objc_release(void *o) {
    if (!o || !is_live(o)) return;
    if (--*refc(o) > 0) return;
    imp_t d = find_imp(*(fcls_t **)o, sel_registerName("dealloc"));
    if (d) d(o, sel_registerName("dealloc"));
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

int main(void) {
    pgsz = (size_t)getpagesize();
    test_shmem_local();
    test_wire();
    int before = nobjs;
    (void)before;
    printf("xpc_host: %d/%d ok%s\n", ok, ok + bad, bad ? " — FALHOU" : "");
    return bad ? 1 : 0;
}
