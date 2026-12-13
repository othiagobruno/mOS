/*
 * mOS libSystem — zonas do malloc (malloc_zone_t, como no macOS), por cima do malloc do libc.c.
 *
 * O Chromium no macOS pega a zona padrão (malloc_default_zone / malloc_get_all_zones), confere a
 * versão e troca os ponteiros de função dela pelos do PartitionAlloc. Por isso a zona precisa ter o
 * layout real, ficar numa página própria (ele faz mprotect nela) e ter versão >= 13.
 */
#include "sys.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
size_t malloc_size(const void *p);
int posix_memalign(void **out, size_t align, size_t n);

typedef struct malloc_introspection {
    void *enumerator, *good_size, *check, *print, *log, *force_lock, *force_unlock, *statistics,
         *zone_locked, *enable_discharge_checking, *disable_discharge_checking, *discharge,
         *enumerate_discharged_pointers, *reinit_lock, *print_task, *task_statistics;
} malloc_introspection_t;

typedef struct malloc_zone {
    void *reserved1, *reserved2;
    size_t (*size)(struct malloc_zone *, const void *);
    void *(*malloc)(struct malloc_zone *, size_t);
    void *(*calloc)(struct malloc_zone *, size_t, size_t);
    void *(*valloc)(struct malloc_zone *, size_t);
    void (*free)(struct malloc_zone *, void *);
    void *(*realloc)(struct malloc_zone *, void *, size_t);
    void (*destroy)(struct malloc_zone *);
    const char *zone_name;
    unsigned (*batch_malloc)(struct malloc_zone *, size_t, void **, unsigned);
    void (*batch_free)(struct malloc_zone *, void **, unsigned);
    malloc_introspection_t *introspect;
    unsigned version;
    void *(*memalign)(struct malloc_zone *, size_t, size_t);
    void (*free_definite_size)(struct malloc_zone *, void *, size_t);
    size_t (*pressure_relief)(struct malloc_zone *, size_t);
    int (*claimed_address)(struct malloc_zone *, void *);
    void (*try_free_default)(struct malloc_zone *, void *);
} malloc_zone_t;

/* a zona padrão só conhece o heap do libc.c (cx_heap_*): ponteiros de fora são de outra zona, e é free/malloc_size/
 * realloc do libSystem que procuram a dona (cx_zone_* abaixo). O shim do Chromium devolve à zona original o que não é
 * do PartitionAlloc; se a zona original voltasse a procurar pelas zonas, seria recursão. */
size_t cx_heap_size(const void *p);
void cx_heap_free(void *p);
void *cx_heap_realloc(void *p, size_t n);
static size_t z_size(malloc_zone_t *z, const void *p) { (void)z; return cx_heap_size(p); }
static void *z_malloc(malloc_zone_t *z, size_t n) { (void)z; return malloc(n); }
static void *z_calloc(malloc_zone_t *z, size_t n, size_t s) { (void)z; return calloc(n, s); }
static void *z_valloc(malloc_zone_t *z, size_t n) { (void)z; void *p; return posix_memalign(&p, 4096, n) ? 0 : p; }
static void z_free(malloc_zone_t *z, void *p) { (void)z; cx_heap_free(p); }
static void *z_realloc(malloc_zone_t *z, void *p, size_t n) { (void)z; return cx_heap_realloc(p, n); }
static void z_destroy(malloc_zone_t *z) { (void)z; }
static unsigned z_batch_malloc(malloc_zone_t *z, size_t n, void **out, unsigned num) {
    unsigned i = 0;
    for (; i < num; i++) if (!(out[i] = z->malloc(z, n))) break;
    return i;
}
static void z_batch_free(malloc_zone_t *z, void **ps, unsigned num) { for (unsigned i = 0; i < num; i++) z->free(z, ps[i]); }
static void *z_memalign(malloc_zone_t *z, size_t a, size_t n) { (void)z; void *p; return posix_memalign(&p, a < 16 ? 16 : a, n) ? 0 : p; }
static void z_free_definite(malloc_zone_t *z, void *p, size_t n) { (void)n; z->free(z, p); }
static size_t z_pressure(malloc_zone_t *z, size_t goal) { (void)z; (void)goal; return 0; }
/* a zona padrão original só é dona do que está no heap brk (antes dizia "é meu" para qualquer ponteiro, e quem decidia a
 * dona por aqui — ex.: o shim do Chromium — podia entregar ao PartitionAlloc um bloco que não era dele, ou vice-versa) */
static int z_claimed(malloc_zone_t *z, void *p) { (void)z; return cx_heap_size(p) != 0; }
static void z_try_free_default(malloc_zone_t *z, void *p) { z->free(z, p); }

static int i_zero(void) { return 0; }
static void i_void(void) {}
static size_t i_good_size(malloc_zone_t *z, size_t n) { (void)z; return (n + 15) & ~(size_t)15; }

static malloc_introspection_t default_introspect = {
    .enumerator = (void *)i_zero, .good_size = (void *)i_good_size, .check = (void *)i_zero, .print = (void *)i_void,
    .log = (void *)i_void, .force_lock = (void *)i_void, .force_unlock = (void *)i_void, .statistics = (void *)i_void,
    .zone_locked = (void *)i_zero, .reinit_lock = (void *)i_void, .print_task = (void *)i_void, .task_statistics = (void *)i_void,
};

/* página própria: quem troca os ponteiros faz mprotect(zona, 4096, ...) */
static union { malloc_zone_t z; char page[4096]; } default_zone_page __attribute__((aligned(4096))) = {.z = {
    .size = z_size, .malloc = z_malloc, .calloc = z_calloc, .valloc = z_valloc, .free = z_free, .realloc = z_realloc,
    .destroy = z_destroy, .zone_name = "DefaultMallocZone", .batch_malloc = z_batch_malloc, .batch_free = z_batch_free,
    .introspect = &default_introspect, .version = 13, .memalign = z_memalign, .free_definite_size = z_free_definite,
    .pressure_relief = z_pressure, .claimed_address = z_claimed, .try_free_default = z_try_free_default,
}};
#define DZ (&default_zone_page.z)

static malloc_zone_t *zones[8] = {DZ};
static unsigned nzones = 1;

malloc_zone_t *malloc_default_zone(void) { return DZ; }
malloc_zone_t *malloc_default_purgeable_zone(void) { return DZ; }
static malloc_zone_t *zone_owner(const void *p, size_t *sz);
/* como no macOS: a zona cujo size() reconhece o ponteiro, ou NULL. Bloco do heap brk -> a zona padrão (se o Chromium
 * trocou as funções dela, o shim devolve às originais o que não é do PartitionAlloc); fora do heap, a primeira zona que
 * o reconheça (o PartitionAlloc, pela zona padrão trocada); ninguém -> NULL (antes: sempre a zona padrão). */
malloc_zone_t *malloc_zone_from_ptr(const void *p) {
    if (!p) return 0;
    if (cx_heap_size(p)) return DZ;
    return zone_owner(p, 0);
}

/* malloc_zone_statistics(zone, malloc_statistics_t *): {blocks_in_use, size_in_use, max_size_in_use, size_allocated}
 * (4 × unsigned/size_t). Sem contabilidade por zona: zeros, como uma zona vazia. O Zig pergunta isso no fim. */
void malloc_zone_statistics(malloc_zone_t *z, void *stats) {
    (void)z;
    if (stats) __builtin_memset(stats, 0, 32);
}

/* kern_return_t malloc_get_all_zones(task, reader, vm_address_t **addresses, unsigned *count) */
int malloc_get_all_zones(unsigned task, void *reader, u64 **addresses, unsigned *count) {
    (void)task; (void)reader;
    static u64 addrs[8];
    for (unsigned i = 0; i < nzones; i++) addrs[i] = (u64)zones[i];
    if (addresses) *addresses = addrs;
    if (count) *count = nzones;
    return 0;
}

/* dona de um ponteiro fora do heap: como no macOS, a primeira zona cujo size() o reconhece. A zona padrão entra se o
 * Chromium trocou as funções dela (o size do PartitionAlloc devolve 0 para o que não é dele). */
static malloc_zone_t *zone_owner(const void *p, size_t *sz) {
    if (!p) return 0;
    for (unsigned i = 0; i < nzones; i++) {
        malloc_zone_t *z = zones[i];
        if (!z || !z->size || z->size == z_size) continue;
        size_t s = z->size(z, p);
        if (s) { if (sz) *sz = s; return z; }
    }
    return 0;
}
size_t cx_zone_size(const void *p) { size_t s = 0; return zone_owner(p, &s) ? s : 0; }
int cx_zone_free(void *p) {
    malloc_zone_t *z = zone_owner(p, 0);
    if (!z || !z->free) return 0;
    z->free(z, p);
    return 1;
}
void *cx_zone_realloc(void *p, size_t n, int *done) {
    malloc_zone_t *z = zone_owner(p, 0);
    *done = z && z->realloc;
    return *done ? z->realloc(z, p, n) : 0;
}

/* malloc_zones / malloc_num_zones: a lista pública de zonas (malloc/malloc.h) é a mesma tabela */
malloc_zone_t **malloc_zones = zones;
unsigned malloc_num_zones = 1;
unsigned malloc_num_zones_allocated = 8;
void malloc_zone_register(malloc_zone_t *z) { if (nzones < 8) zones[nzones++] = z; malloc_num_zones = nzones; }
void malloc_zone_unregister(malloc_zone_t *z) {
    for (unsigned i = 0; i < nzones; i++)
        if (zones[i] == z) { zones[i] = zones[--nzones]; break; }
    malloc_num_zones = nzones;
}
malloc_zone_t *malloc_create_zone(size_t start, unsigned flags) { (void)start; (void)flags; return DZ; }
void malloc_destroy_zone(malloc_zone_t *z) { (void)z; }
void malloc_set_zone_name(malloc_zone_t *z, const char *name) { (void)z; (void)name; }
const char *malloc_get_zone_name(malloc_zone_t *z) { return z ? z->zone_name : 0; }

void *malloc_zone_malloc(malloc_zone_t *z, size_t n) { return (z ? z : DZ)->malloc(z ? z : DZ, n); }
void *malloc_zone_calloc(malloc_zone_t *z, size_t n, size_t s) { return (z ? z : DZ)->calloc(z ? z : DZ, n, s); }
void *malloc_zone_valloc(malloc_zone_t *z, size_t n) { return (z ? z : DZ)->valloc(z ? z : DZ, n); }
void *malloc_zone_realloc(malloc_zone_t *z, void *p, size_t n) { return (z ? z : DZ)->realloc(z ? z : DZ, p, n); }
void *malloc_zone_memalign(malloc_zone_t *z, size_t a, size_t n) { return (z ? z : DZ)->memalign(z ? z : DZ, a, n); }
void malloc_zone_free(malloc_zone_t *z, void *p) { (z ? z : DZ)->free(z ? z : DZ, p); }
size_t malloc_zone_pressure_relief(malloc_zone_t *z, size_t goal) { (void)z; (void)goal; return 0; }
int malloc_zone_claimed_address(malloc_zone_t *z, void *p) {
    if (!p) return 0;
    if (!z) z = DZ;
    if (z->version >= 10 && z->claimed_address) return z->claimed_address(z, p);
    return z->size && z->size(z, p) != 0;
}

/* ================================================================ resto de malloc/malloc.h */
void *memset(void *d, int c, size_t n);
size_t strlen(const char *s);
int cx_fdprintf(int fd, const char *fmt, ...);
static malloc_zone_t *zz(malloc_zone_t *z) { return z ? z : DZ; }
unsigned malloc_zone_batch_malloc(malloc_zone_t *z, size_t n, void **out, unsigned num) {
    z = zz(z);
    if (z->batch_malloc) return z->batch_malloc(z, n, out, num);
    unsigned i = 0;
    for (; i < num; i++) if (!(out[i] = z->malloc(z, n))) break;
    return i;
}
void malloc_zone_batch_free(malloc_zone_t *z, void **ps, unsigned num) {
    z = zz(z);
    if (z->batch_free) { z->batch_free(z, ps, num); return; }
    for (unsigned i = 0; i < num; i++) if (ps[i]) z->free(z, ps[i]);
}
/* consistência: a zona que tem a rotina check responde; o heap brk do libc.c não tem caminhada de verificação e
 * a zona padrão responde "consistente" (boolean_t 1), como o macOS sem MallocCheckHeap* */
int malloc_zone_check(malloc_zone_t *z) {
    if (!z) {
        for (unsigned i = 0; i < nzones; i++) if (zones[i] != DZ && !malloc_zone_check(zones[i])) return 0;
        return 1;
    }
    malloc_introspection_t *in = z->introspect;
    if (z == DZ || !in || !in->check || in->check == (void *)i_zero) return 1;
    return ((int (*)(malloc_zone_t *))in->check)(z);
}
void malloc_zone_print(malloc_zone_t *z, int verbose) {
    if (!z) { for (unsigned i = 0; i < nzones; i++) malloc_zone_print(zones[i], verbose); return; }
    malloc_introspection_t *in = z->introspect;
    if (z != DZ && in && in->print && in->print != (void *)i_void) { ((void (*)(malloc_zone_t *, int))in->print)(z, verbose); return; }
    cx_fdprintf(2, "Scalable zone %p: name \"%s\", version %u\n", (void *)z, z->zone_name ? z->zone_name : "", z->version);
}
void malloc_zone_print_ptr_info(void *p) {
    malloc_zone_t *z = malloc_zone_from_ptr(p);
    if (!z) { cx_fdprintf(2, "ptr %p not in heap\n", p); return; }
    cx_fdprintf(2, "ptr %p in zone %p (\"%s\"), size %lu\n", p, (void *)z, z->zone_name ? z->zone_name : "",
                (unsigned long)(z->size ? z->size(z, p) : 0));
}
static void in_call(malloc_zone_t *z, int idx, void *arg) {
    if (!z) { for (unsigned i = 0; i < nzones; i++) in_call(zones[i], idx, arg); return; }
    malloc_introspection_t *in = z->introspect;
    if (!in || z->version < 5) return;
    void *f = idx == 0 ? in->log : idx == 1 ? in->enable_discharge_checking : idx == 2 ? in->disable_discharge_checking : 0;
    if (!f || f == (void *)i_void || f == (void *)i_zero) return;
    if (idx == 0) ((void (*)(malloc_zone_t *, void *))f)(z, arg);
    else ((void (*)(malloc_zone_t *))f)(z);
}
void malloc_zone_log(malloc_zone_t *z, void *addr) { in_call(z, 0, addr); }
/* "discharge" (ponteiros que o app declara mortos): só zonas que trazem a rotina; a padrão não acompanha */
int malloc_zone_enable_discharge_checking(malloc_zone_t *z) {
    malloc_introspection_t *in = zz(z)->introspect;
    if (!in || !in->enable_discharge_checking) return 0;
    return ((int (*)(malloc_zone_t *))in->enable_discharge_checking)(zz(z));
}
void malloc_zone_disable_discharge_checking(malloc_zone_t *z) { in_call(zz(z), 2, 0); }
void malloc_zone_discharge(malloc_zone_t *z, void *mem) {
    malloc_introspection_t *in = zz(z)->introspect;
    if (in && in->discharge) ((void (*)(malloc_zone_t *, void *))in->discharge)(zz(z), mem);
}
void malloc_zone_enumerate_discharged_pointers(malloc_zone_t *z, void *report_block) {
    malloc_introspection_t *in = zz(z)->introspect;
    if (in && in->enumerate_discharged_pointers)
        ((void (*)(malloc_zone_t *, void *))in->enumerate_discharged_pointers)(zz(z), report_block);
}
/* memória purgável: o mOS nunca descarta o conteúdo, então tornar não purgável sempre acha os dados (0, não EFAULT) */
void malloc_make_purgeable(void *p) { (void)p; }
int malloc_make_nonpurgeable(void *p) { (void)p; return 0; }
/* MALLOC_ZONE_MALLOC_OPTION_CLEAR = 1: zera; align 0 = sem alinhamento pedido */
void *malloc_zone_malloc_with_options(malloc_zone_t *z, size_t align, size_t n, u64 opts) {
    z = zz(z);
    void *p = align > 16 ? z->memalign(z, align, n) : (opts & 1) ? z->calloc(z, 1, n) : z->malloc(z, n);
    if (p && (opts & 1) && align > 16) memset(p, 0, n);
    return p;
}
void *malloc_zone_malloc_with_options_np(malloc_zone_t *z, size_t align, size_t n, u64 opts) {
    return malloc_zone_malloc_with_options(z, align, n, opts);
}
/* malloc_type_*: o identificador de tipo só serve para separar buckets no allocator da Apple */
void *malloc_type_zone_malloc_with_options(malloc_zone_t *z, size_t align, size_t n, u64 type_id, u64 opts) {
    (void)type_id; return malloc_zone_malloc_with_options(z, align, n, opts);
}
void *malloc_type_zone_memalign(malloc_zone_t *z, size_t align, size_t n, u64 type_id) {
    (void)type_id; return zz(z)->memalign(zz(z), align, n);
}
void *malloc_type_zone_valloc(malloc_zone_t *z, size_t n, u64 type_id) { (void)type_id; return zz(z)->valloc(zz(z), n); }
/* algum allocator registrado é dono do ponteiro? */
int malloc_claimed_address(void *p) {
    if (!p) return 0;
    for (unsigned i = 0; i < nzones; i++) if (malloc_zone_claimed_address(zones[i], p)) return 1;
    return 0;
}
void vfree(void *p) { free(p); }
/* reallocarray(3): n*s com checagem de estouro; a variante "f" libera o bloco antigo quando falha */
void *reallocarray(void *p, size_t n, size_t s) {
    size_t t;
    if (__builtin_mul_overflow(n, s, &t)) { cx_errno = CX_ENOMEM; return 0; }
    return realloc(p, t);
}
void *reallocarrayf(void *p, size_t n, size_t s) {
    void *r = reallocarray(p, n, s);
    if (!r && p && n && s) free(p);
    return r;
}
/* malloc_debug: nível de diagnóstico guardado (o heap do mOS não tem os modos de checagem do szone) */
static int nivel_debug;
void malloc_debug(int level) { nivel_debug = level; }
/* nem a nano zone nem o allocator seguro (xzone) existem no mOS */
int malloc_engaged_nano(void) { return 0; }
int malloc_engaged_secure_allocator(void) { return 0; }
/* modo de uma thread só: o heap do mOS trava sempre; a marca fica para quem consulta */
static int uma_thread;
void set_malloc_singlethreaded(int single) { uma_thread = single; }
int malloc_singlethreaded(void) { return uma_thread; }
/* congelar/descongelar o estado do allocator (só o launchd/tests da Apple): 0 = não suportado */
unsigned long malloc_freezedry(void) { return 0; }
int malloc_jumpstart(unsigned long cookie) { (void)cookie; return 1; }   /* 1 = falhou */
malloc_zone_t *malloc_create_legacy_default_zone(void) { return malloc_create_zone(0, 0); }
/* stack logging (MallocStackLogging): o mOS não grava pilhas de alocação; ligar falha (boolean_t 0) */
int turn_on_stack_logging(int mode) { (void)mode; return 0; }
