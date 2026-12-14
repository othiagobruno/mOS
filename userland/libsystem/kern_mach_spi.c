/*
 * mOS libSystem — libsystem_kernel: a parte Mach que faltava (SPI e rotinas MIG menos comuns).
 *
 *   - _kernelrpc_*: no XNU são as rotinas MIG "cruas" que as funções públicas mach_port_* / mach_vm_* chamam (ou os
 *     traps que as substituem). Aqui encaminham para as funções públicas do libSystem, que já falam com o kernel do
 *     mOS (SYS_MACH_PORT / SYS_MACH_VM, kernel/proc/machipc.c).
 *   - guardas de porta (mach_port_guard & cia.): tabela do processo com nome → guarda; as regras de conferência são
 *     as do XNU (guardar porta já guardada ou desguardar com a guarda errada é KERN_INVALID_ARGUMENT).
 *   - mach_ports_register/lookup: os até 3 "init ports" da task, guardados aqui.
 *   - mach_right_*: a API de direitos tipados, feita sobre mach_port_construct/mod_refs/insert_right.
 *   - mach_eventlink_*: o par de eventlinks (dois nomes ligados) com contador e espera por futex, dentro do processo.
 *     O eventlink do XNU também atravessa processos; aqui um eventlink enviado a outro processo não acorda ninguém.
 *   - mig_*, mach_msg_server, mach_notify_*, msg_*, netname_*: a biblioteca MIG/Mach clássica, real.
 *   - vouchers, zonas, memória física, corpses, processor sets com escalonamento, emulação, kcdata, dyld no kernel,
 *     reclaim de VM: o kernel do mOS não tem esses objetos. Devolvem KERN_NOT_SUPPORTED (46) ou o erro que o XNU
 *     devolve quando a facilidade está desligada, sempre com as saídas zeradas.
 * Não compilado nem rodado nesta onda (onda 2 de cobertura do SDK); só conferido por leitura.
 */
#include "sys.h"

typedef u32 mach_port_t;
typedef int kern_return_t;

#define KERN_SUCCESS            0
#define KERN_INVALID_ADDRESS    1
#define KERN_NO_SPACE           3
#define KERN_INVALID_ARGUMENT   4
#define KERN_FAILURE            5
#define KERN_RESOURCE_SHORTAGE  6
#define KERN_NO_ACCESS          8
#define KERN_INVALID_NAME       15
#define KERN_INVALID_TASK       16
#define KERN_INVALID_RIGHT      17
#define KERN_INVALID_VALUE      18
#define KERN_INVALID_HOST       22
#define KERN_INVALID_PROCESSOR_SET 26
#define KERN_INVALID_POLICY     28
#define KERN_INVALID_OBJECT     29
#define KERN_NOT_SUPPORTED      46
#define KERN_OPERATION_TIMED_OUT 49
#define KERN_TERMINATED         37
#define KERN_NOT_FOUND          56
#define KERN_PROTECTION_FAILURE 2
#define KERN_NAME_EXISTS        13
#define KERN_INVALID_CAPABILITY 20
#define MIG_BAD_ID              (-303)
#define MIG_NO_REPLY            (-305)
#define MACH_MSG_SUCCESS        0
#define MACH_RCV_TIMED_OUT      0x10004003
#define MACH_RCV_TOO_LARGE      0x10004004
#define MACH_RCV_INTERRUPTED    0x10004005
#define MACH_SEND_INVALID_DEST  0x10000003
#define MACH_SEND_MSG           1
#define MACH_RCV_MSG            2
#define MACH_RCV_LARGE          4
#define MACH_SEND_TIMEOUT       0x10
#define MACH_RCV_TIMEOUT        0x100
#define MACH_PORT_NULL          0u
#define MACH_PORT_DEAD          0xFFFFFFFFu
#define MACH_PORT_RIGHT_SEND    0
#define MACH_PORT_RIGHT_RECEIVE 1
#define MACH_PORT_RIGHT_SEND_ONCE 2
#define MACH_MSG_TYPE_MOVE_SEND 17
#define MACH_MSG_TYPE_MOVE_SEND_ONCE 18
#define MACH_MSG_TYPE_COPY_SEND 19
#define MACH_MSG_TYPE_MAKE_SEND 20
#define MACH_MSG_TYPE_MAKE_SEND_ONCE 21
#define MPO_INSERT_SEND_RIGHT   0x10
#define TASK_PORT               0x103u
#define HOST_PORT               0x203u
#define VM_FLAGS_ANYWHERE       1

typedef struct { u32 bits, size, remote, local, voucher; int id; } mach_msg_header_t;
typedef struct { mach_msg_header_t h; u64 ndr; int ret; } mig_reply_error_t;
#define MSGH_REMOTE(b) ((b) & 0x1f)
#define MSGH_BITS(r, l) ((r) | ((l) << 8))

/* funções públicas do libSystem (mach.c, machports.c, mach_traps.c, vscode_libc.c ...) */
mach_port_t mach_task_self(void);
mach_port_t mach_host_self(void);
mach_port_t mach_thread_self(void);
kern_return_t mach_port_allocate(mach_port_t, int, mach_port_t *);
kern_return_t mach_port_allocate_name(mach_port_t, int, mach_port_t);
kern_return_t mach_port_allocate_full(mach_port_t, int, mach_port_t, const u32 *, mach_port_t *);
kern_return_t mach_port_allocate_qos(mach_port_t, int, const u32 *, mach_port_t *);
kern_return_t mach_port_construct(mach_port_t, void *, u64, mach_port_t *);
kern_return_t mach_port_deallocate(mach_port_t, mach_port_t);
kern_return_t mach_port_destroy(mach_port_t, mach_port_t);
kern_return_t mach_port_destruct(mach_port_t, mach_port_t, int, u64);
kern_return_t mach_port_dnrequest_info(mach_port_t, mach_port_t, u32 *, u32 *);
kern_return_t mach_port_extract_member(mach_port_t, mach_port_t, mach_port_t);
kern_return_t mach_port_extract_right(mach_port_t, mach_port_t, int, mach_port_t *, u32 *);
kern_return_t mach_port_get_attributes(mach_port_t, mach_port_t, int, int *, u32 *);
kern_return_t mach_port_get_context(mach_port_t, mach_port_t, u64 *);
kern_return_t mach_port_get_refs(mach_port_t, mach_port_t, int, u32 *);
kern_return_t mach_port_get_set_status(mach_port_t, mach_port_t, mach_port_t **, u32 *);
kern_return_t mach_port_get_srights(mach_port_t, mach_port_t, u32 *);
kern_return_t mach_port_insert_member(mach_port_t, mach_port_t, mach_port_t);
kern_return_t mach_port_insert_right(mach_port_t, mach_port_t, mach_port_t, int);
kern_return_t mach_port_kernel_object(mach_port_t, mach_port_t, u32 *, u32 *);
kern_return_t mach_port_kobject(mach_port_t, mach_port_t, u32 *, u64 *);
kern_return_t mach_port_kobject_description(mach_port_t, mach_port_t, u32 *, u64 *, char *);
kern_return_t mach_port_mod_refs(mach_port_t, mach_port_t, int, int);
kern_return_t mach_port_move_member(mach_port_t, mach_port_t, mach_port_t);
kern_return_t mach_port_names(mach_port_t, mach_port_t **, u32 *, u32 **, u32 *);
kern_return_t mach_port_peek(mach_port_t, mach_port_t, u32, u32 *, u32 *, void *, void *, u32 *);
kern_return_t mach_port_rename(mach_port_t, mach_port_t, mach_port_t);
kern_return_t mach_port_request_notification(mach_port_t, mach_port_t, int, u32, mach_port_t, int, mach_port_t *);
kern_return_t mach_port_set_attributes(mach_port_t, mach_port_t, int, void *, u32);
kern_return_t mach_port_set_context(mach_port_t, mach_port_t, u64);
kern_return_t mach_port_space_basic_info(mach_port_t, u32 *);
kern_return_t mach_port_space_info(mach_port_t, u32 *, u32 **, u32 *, void **, u32 *);
kern_return_t mach_port_type(mach_port_t, mach_port_t, u32 *);
kern_return_t mach_vm_allocate(mach_port_t, u64 *, u64, int);
kern_return_t mach_vm_deallocate(mach_port_t, u64, u64);
kern_return_t mach_vm_map(mach_port_t, u64 *, u64, u64, int, mach_port_t, u64, int, int, int, u32);
kern_return_t mach_vm_protect(mach_port_t, u64, u64, int, int);
kern_return_t mach_vm_purgable_control(mach_port_t, u64, int, int *);
kern_return_t mach_vm_read(mach_port_t, u64, u64, u64 *, u32 *);
kern_return_t mach_vm_read_overwrite(mach_port_t, u64, u64, u64, u64 *);
kern_return_t mach_vm_remap(mach_port_t, u64 *, u64, u64, int, mach_port_t, u64, int, int *, int *, int);
kern_return_t mach_vm_write(mach_port_t, u64, u64, u32);
kern_return_t mach_vm_region(mach_port_t, u64 *, u64 *, int, int *, u32 *, mach_port_t *);
kern_return_t vm_allocate(mach_port_t, uintptr_t *, uintptr_t, int);
kern_return_t vm_deallocate(mach_port_t, uintptr_t, uintptr_t);
kern_return_t vm_map(mach_port_t, uintptr_t *, uintptr_t, uintptr_t, int, mach_port_t, uintptr_t, int, int, int, u32);
kern_return_t vm_remap(mach_port_t, uintptr_t *, uintptr_t, uintptr_t, int, mach_port_t, uintptr_t, int, int *, int *, int);
kern_return_t vm_protect(mach_port_t, uintptr_t, uintptr_t, int, int);
kern_return_t thread_policy_set(mach_port_t, u32, int *, u32);
kern_return_t thread_policy_get(mach_port_t, u32, int *, u32 *, u32 *);
kern_return_t task_get_special_port(mach_port_t, int, mach_port_t *);
kern_return_t task_set_special_port(mach_port_t, int, mach_port_t);
kern_return_t host_get_special_port(mach_port_t, int, int, mach_port_t *);
kern_return_t host_info(mach_port_t, int, int *, u32 *);
kern_return_t host_statistics(mach_port_t, int, int *, u32 *);
kern_return_t host_processor_info(mach_port_t, int, u32 *, int **, u32 *);
kern_return_t task_threads(mach_port_t, mach_port_t **, u32 *);
kern_return_t task_info(mach_port_t, u32, int *, u32 *);
kern_return_t task_suspend(mach_port_t);
kern_return_t task_resume(mach_port_t);
kern_return_t thread_suspend(mach_port_t);
kern_return_t thread_resume(mach_port_t);
kern_return_t thread_get_state(mach_port_t, int, u32 *, u32 *);
kern_return_t thread_set_state(mach_port_t, int, const u32 *, u32);
kern_return_t task_for_pid(mach_port_t, int, mach_port_t *);
kern_return_t pid_for_task(mach_port_t, int *);
kern_return_t bootstrap_look_up(mach_port_t, const char *, mach_port_t *);
kern_return_t bootstrap_check_in(mach_port_t, const char *, mach_port_t *);
kern_return_t bootstrap_register(mach_port_t, const char *, mach_port_t);
extern mach_port_t bootstrap_port;
kern_return_t mach_msg(mach_msg_header_t *, int, u32, u32, mach_port_t, u32, mach_port_t);
void mach_msg_destroy(mach_msg_header_t *);
mach_port_t thread_get_special_reply_port(void);
u64 mach_absolute_time(void);
const char *mach_error_string(int);
int gettimeofday(void *, void *);
int pthread_create(void **, const void *, void *(*)(void *), void *);
int vsnprintf(char *, size_t, const char *, __builtin_va_list);
int getpid(void);
int kill(int, int);
void *calloc(size_t, size_t);
void *malloc(size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
int cx_futex_wait(volatile int *w, int expected, long ms);
int cx_futex_wake(volatile int *w, int n);

static volatile int g_lock;
static void lk(void) { while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) cx_futex_wait(&g_lock, 1, 1); }
static void ulk(void) { __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE); cx_futex_wake(&g_lock, 1); }
static int port_exists(mach_port_t name) { u32 t = 0; return mach_port_type(mach_task_self(), name, &t) == KERN_SUCCESS; }
static int is_self(mach_port_t task) { return task == TASK_PORT || task == mach_task_self(); }

/* ======================================================================== _kernelrpc_* → funções públicas */
#define FWD(n, f, P, A) kern_return_t n P { return f A; }
FWD(_kernelrpc_mach_port_allocate, mach_port_allocate, (mach_port_t t, int r, mach_port_t *n), (t, r, n))
FWD(_kernelrpc_mach_port_allocate_trap, mach_port_allocate, (mach_port_t t, int r, mach_port_t *n), (t, r, n))
FWD(_kernelrpc_mach_port_allocate_name, mach_port_allocate_name, (mach_port_t t, int r, mach_port_t n), (t, r, n))
FWD(_kernelrpc_mach_port_allocate_full, mach_port_allocate_full, (mach_port_t t, int r, mach_port_t s, const u32 *q, mach_port_t *n), (t, r, s, q, n))
FWD(_kernelrpc_mach_port_allocate_qos, mach_port_allocate_qos, (mach_port_t t, int r, const u32 *q, mach_port_t *n), (t, r, q, n))
FWD(_kernelrpc_mach_port_construct, mach_port_construct, (mach_port_t t, void *o, u64 c, mach_port_t *n), (t, o, c, n))
FWD(_kernelrpc_mach_port_construct_trap, mach_port_construct, (mach_port_t t, void *o, u64 c, mach_port_t *n), (t, o, c, n))
FWD(_kernelrpc_mach_port_deallocate, mach_port_deallocate, (mach_port_t t, mach_port_t n), (t, n))
FWD(_kernelrpc_mach_port_deallocate_trap, mach_port_deallocate, (mach_port_t t, mach_port_t n), (t, n))
FWD(_kernelrpc_mach_port_destroy, mach_port_destroy, (mach_port_t t, mach_port_t n), (t, n))
FWD(_kernelrpc_mach_port_destruct, mach_port_destruct, (mach_port_t t, mach_port_t n, int d, u64 g), (t, n, d, g))
FWD(_kernelrpc_mach_port_destruct_trap, mach_port_destruct, (mach_port_t t, mach_port_t n, int d, u64 g), (t, n, d, g))
FWD(_kernelrpc_mach_port_dnrequest_info, mach_port_dnrequest_info, (mach_port_t t, mach_port_t n, u32 *a, u32 *b), (t, n, a, b))
FWD(_kernelrpc_mach_port_extract_member, mach_port_extract_member, (mach_port_t t, mach_port_t n, mach_port_t s), (t, n, s))
FWD(_kernelrpc_mach_port_extract_member_trap, mach_port_extract_member, (mach_port_t t, mach_port_t n, mach_port_t s), (t, n, s))
FWD(_kernelrpc_mach_port_extract_right, mach_port_extract_right, (mach_port_t t, mach_port_t n, int d, mach_port_t *o, u32 *ot), (t, n, d, o, ot))
FWD(_kernelrpc_mach_port_get_attributes, mach_port_get_attributes, (mach_port_t t, mach_port_t n, int f, int *i, u32 *c), (t, n, f, i, c))
FWD(_kernelrpc_mach_port_get_attributes_trap, mach_port_get_attributes, (mach_port_t t, mach_port_t n, int f, int *i, u32 *c), (t, n, f, i, c))
FWD(_kernelrpc_mach_port_get_context, mach_port_get_context, (mach_port_t t, mach_port_t n, u64 *c), (t, n, c))
FWD(_kernelrpc_mach_port_get_refs, mach_port_get_refs, (mach_port_t t, mach_port_t n, int r, u32 *c), (t, n, r, c))
FWD(_kernelrpc_mach_port_get_set_status, mach_port_get_set_status, (mach_port_t t, mach_port_t n, mach_port_t **m, u32 *c), (t, n, m, c))
FWD(_kernelrpc_mach_port_get_srights, mach_port_get_srights, (mach_port_t t, mach_port_t n, u32 *s), (t, n, s))
FWD(_kernelrpc_mach_port_insert_member, mach_port_insert_member, (mach_port_t t, mach_port_t n, mach_port_t s), (t, n, s))
FWD(_kernelrpc_mach_port_insert_member_trap, mach_port_insert_member, (mach_port_t t, mach_port_t n, mach_port_t s), (t, n, s))
FWD(_kernelrpc_mach_port_insert_right, mach_port_insert_right, (mach_port_t t, mach_port_t n, mach_port_t p, int d), (t, n, p, d))
FWD(_kernelrpc_mach_port_insert_right_trap, mach_port_insert_right, (mach_port_t t, mach_port_t n, mach_port_t p, int d), (t, n, p, d))
FWD(_kernelrpc_mach_port_kernel_object, mach_port_kernel_object, (mach_port_t t, mach_port_t n, u32 *k, u32 *a), (t, n, k, a))
FWD(_kernelrpc_mach_port_kobject, mach_port_kobject, (mach_port_t t, mach_port_t n, u32 *k, u64 *a), (t, n, k, a))
FWD(_kernelrpc_mach_port_kobject_description, mach_port_kobject_description, (mach_port_t t, mach_port_t n, u32 *k, u64 *a, char *d), (t, n, k, a, d))
FWD(_kernelrpc_mach_port_mod_refs, mach_port_mod_refs, (mach_port_t t, mach_port_t n, int r, int d), (t, n, r, d))
FWD(_kernelrpc_mach_port_mod_refs_trap, mach_port_mod_refs, (mach_port_t t, mach_port_t n, int r, int d), (t, n, r, d))
FWD(_kernelrpc_mach_port_move_member, mach_port_move_member, (mach_port_t t, mach_port_t n, mach_port_t s), (t, n, s))
FWD(_kernelrpc_mach_port_move_member_trap, mach_port_move_member, (mach_port_t t, mach_port_t n, mach_port_t s), (t, n, s))
FWD(_kernelrpc_mach_port_names, mach_port_names, (mach_port_t t, mach_port_t **n, u32 *nc, u32 **ty, u32 *tc), (t, n, nc, ty, tc))
FWD(_kernelrpc_mach_port_peek, mach_port_peek, (mach_port_t t, mach_port_t n, u32 ty, u32 *s, u32 *sz, void *c, void *tr, u32 *ts), (t, n, ty, s, sz, c, tr, ts))
FWD(_kernelrpc_mach_port_rename, mach_port_rename, (mach_port_t t, mach_port_t o, mach_port_t n), (t, o, n))
FWD(_kernelrpc_mach_port_request_notification, mach_port_request_notification, (mach_port_t t, mach_port_t n, int v, u32 s, mach_port_t no, int d, mach_port_t *p), (t, n, v, s, no, d, p))
FWD(_kernelrpc_mach_port_request_notification_trap, mach_port_request_notification, (mach_port_t t, mach_port_t n, int v, u32 s, mach_port_t no, int d, mach_port_t *p), (t, n, v, s, no, d, p))
FWD(_kernelrpc_mach_port_set_attributes, mach_port_set_attributes, (mach_port_t t, mach_port_t n, int f, void *i, u32 c), (t, n, f, i, c))
FWD(_kernelrpc_mach_port_set_context, mach_port_set_context, (mach_port_t t, mach_port_t n, u64 c), (t, n, c))
FWD(_kernelrpc_mach_port_space_basic_info, mach_port_space_basic_info, (mach_port_t t, u32 *i), (t, i))
FWD(_kernelrpc_mach_port_space_info, mach_port_space_info, (mach_port_t t, u32 *i, u32 **tb, u32 *tc, void **tr, u32 *trc), (t, i, tb, tc, tr, trc))
FWD(_kernelrpc_mach_port_type, mach_port_type, (mach_port_t t, mach_port_t n, u32 *ty), (t, n, ty))
FWD(_kernelrpc_mach_port_type_trap, mach_port_type, (mach_port_t t, mach_port_t n, u32 *ty), (t, n, ty))
FWD(_kernelrpc_mach_vm_allocate, mach_vm_allocate, (mach_port_t t, u64 *a, u64 s, int f), (t, a, s, f))
FWD(_kernelrpc_mach_vm_allocate_trap, mach_vm_allocate, (mach_port_t t, u64 *a, u64 s, int f), (t, a, s, f))
FWD(_kernelrpc_mach_vm_deallocate, mach_vm_deallocate, (mach_port_t t, u64 a, u64 s), (t, a, s))
FWD(_kernelrpc_mach_vm_deallocate_trap, mach_vm_deallocate, (mach_port_t t, u64 a, u64 s), (t, a, s))
FWD(_kernelrpc_mach_vm_protect, mach_vm_protect, (mach_port_t t, u64 a, u64 s, int m, int p), (t, a, s, m, p))
FWD(_kernelrpc_mach_vm_protect_trap, mach_vm_protect, (mach_port_t t, u64 a, u64 s, int m, int p), (t, a, s, m, p))
FWD(_kernelrpc_mach_vm_purgable_control, mach_vm_purgable_control, (mach_port_t t, u64 a, int c, int *s), (t, a, c, s))
FWD(_kernelrpc_mach_vm_purgable_control_trap, mach_vm_purgable_control, (mach_port_t t, u64 a, int c, int *s), (t, a, c, s))
FWD(_kernelrpc_mach_vm_read, mach_vm_read, (mach_port_t t, u64 a, u64 s, u64 *d, u32 *c), (t, a, s, d, c))
FWD(_kernelrpc_mach_vm_map, mach_vm_map, (mach_port_t t, u64 *a, u64 s, u64 m, int f, mach_port_t o, u64 off, int cp, int cur, int max, u32 inh), (t, a, s, m, f, o, off, cp, cur, max, inh))
FWD(_kernelrpc_mach_vm_map_trap, mach_vm_map, (mach_port_t t, u64 *a, u64 s, u64 m, int f, mach_port_t o, u64 off, int cp, int cur, int max, u32 inh), (t, a, s, m, f, o, off, cp, cur, max, inh))
FWD(_kernelrpc_mach_vm_remap, mach_vm_remap, (mach_port_t t, u64 *a, u64 s, u64 m, int f, mach_port_t st, u64 sa, int cp, int *cur, int *max, int inh), (t, a, s, m, f, st, sa, cp, cur, max, inh))
FWD(_kernelrpc_vm_map, vm_map, (mach_port_t t, uintptr_t *a, uintptr_t s, uintptr_t m, int f, mach_port_t o, uintptr_t off, int cp, int cur, int max, u32 inh), (t, a, s, m, f, o, off, cp, cur, max, inh))
FWD(_kernelrpc_vm_remap, vm_remap, (mach_port_t t, uintptr_t *a, uintptr_t s, uintptr_t m, int f, mach_port_t st, uintptr_t sa, int cp, int *cur, int *max, int inh), (t, a, s, m, f, st, sa, cp, cur, max, inh))
FWD(_kernelrpc_thread_policy_set, thread_policy_set, (mach_port_t th, u32 f, int *i, u32 c), (th, f, i, c))
#undef FWD
/* mach_task_is_self: o trap do XNU compara a porta com a task corrente */
int mach_task_is_self(mach_port_t task) { return is_self(task); }
int _kernelrpc_mach_task_is_self(mach_port_t task) { return is_self(task); }

/* ======================================================================== guardas de porta */
#define MPG_STRICT 0x1
#define MPG_IMMOVABLE_RECEIVE 0x2
#define NGUARD 256
typedef struct { mach_port_t name; u64 guard; u64 flags; } guard_t;
static guard_t g_guards[NGUARD];
static guard_t *guard_find(mach_port_t n) { for (int i = 0; i < NGUARD; i++) if (g_guards[i].name == n) return &g_guards[i]; return 0; }
kern_return_t mach_port_guard_with_flags(mach_port_t task, mach_port_t name, u64 guard, u64 flags) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    u32 t = 0;
    if (mach_port_type(task, name, &t) != KERN_SUCCESS) return KERN_INVALID_NAME;
    if (!(t & (1u << (16 + MACH_PORT_RIGHT_RECEIVE)))) return KERN_INVALID_RIGHT;   /* só guarda quem tem RECEIVE */
    kern_return_t r = KERN_SUCCESS;
    lk();
    if (guard_find(name)) r = KERN_INVALID_ARGUMENT;
    else {
        guard_t *g = guard_find(0);
        if (!g) r = KERN_NO_SPACE;
        else { g->name = name; g->guard = guard; g->flags = flags; }
    }
    ulk();
    return r;
}
kern_return_t mach_port_guard(mach_port_t task, mach_port_t name, u64 guard, int strict) {
    return mach_port_guard_with_flags(task, name, guard, strict ? MPG_STRICT : 0);
}
kern_return_t mach_port_unguard(mach_port_t task, mach_port_t name, u64 guard) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (!port_exists(name)) return KERN_INVALID_NAME;
    kern_return_t r = KERN_SUCCESS;
    lk();
    guard_t *g = guard_find(name);
    if (!g || g->guard != guard) r = KERN_INVALID_ARGUMENT;
    else memset(g, 0, sizeof *g);
    ulk();
    return r;
}
kern_return_t mach_port_swap_guard(mach_port_t task, mach_port_t name, u64 old, u64 nw) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (!port_exists(name)) return KERN_INVALID_NAME;
    kern_return_t r = KERN_SUCCESS;
    lk();
    guard_t *g = guard_find(name);
    if (!g || g->guard != old || (g->flags & MPG_STRICT)) r = KERN_INVALID_ARGUMENT;
    else g->guard = nw;
    ulk();
    return r;
}
kern_return_t _kernelrpc_mach_port_guard(mach_port_t t, mach_port_t n, u64 g, int s) { return mach_port_guard(t, n, g, s); }
kern_return_t _kernelrpc_mach_port_guard_trap(mach_port_t t, mach_port_t n, u64 g, int s) { return mach_port_guard(t, n, g, s); }
kern_return_t _kernelrpc_mach_port_guard_with_flags(mach_port_t t, mach_port_t n, u64 g, u64 f) { return mach_port_guard_with_flags(t, n, g, f); }
kern_return_t _kernelrpc_mach_port_unguard(mach_port_t t, mach_port_t n, u64 g) { return mach_port_unguard(t, n, g); }
kern_return_t _kernelrpc_mach_port_unguard_trap(mach_port_t t, mach_port_t n, u64 g) { return mach_port_unguard(t, n, g); }
kern_return_t _kernelrpc_mach_port_swap_guard(mach_port_t t, mach_port_t n, u64 o, u64 g) { return mach_port_swap_guard(t, n, o, g); }

/* mscount/seqno moram na fila do kernel (MACH_OP_STATUS os lê), e o SYS_MACH_PORT não tem operação que os grave */
kern_return_t mach_port_set_mscount(mach_port_t task, mach_port_t name, u32 mscount) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    return port_exists(name) ? KERN_NOT_SUPPORTED : KERN_INVALID_NAME;
}
kern_return_t mach_port_set_seqno(mach_port_t task, mach_port_t name, u32 seqno) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    return port_exists(name) ? KERN_NOT_SUPPORTED : KERN_INVALID_NAME;
}
kern_return_t _kernelrpc_mach_port_set_mscount(mach_port_t t, mach_port_t n, u32 m) { return mach_port_set_mscount(t, n, m); }
kern_return_t _kernelrpc_mach_port_set_seqno(mach_port_t t, mach_port_t n, u32 s) { return mach_port_set_seqno(t, n, s); }
/* assert_attributes: confere um atributo; o único flavor que o XNU aceita é MACH_PORT_GUARD_INFO (8) */
kern_return_t mach_port_assert_attributes(mach_port_t task, mach_port_t name, int flavor, u64 *info, u32 cnt) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (!port_exists(name)) return KERN_INVALID_NAME;
    if (flavor != 8 || !info || cnt < 2) return KERN_INVALID_ARGUMENT;
    lk();
    guard_t *g = guard_find(name);
    kern_return_t r = g && g->guard == info[0] ? KERN_SUCCESS : KERN_INVALID_ARGUMENT;
    ulk();
    return r;
}
kern_return_t _kernelrpc_mach_port_assert_attributes(mach_port_t t, mach_port_t n, int f, u64 *i, u32 c) { return mach_port_assert_attributes(t, n, f, i, c); }
/* portas de serviço (launchd com MPO_SERVICE_PORT): o mOS não marca portas como de serviço */
kern_return_t mach_port_get_service_port_info(mach_port_t task, mach_port_t name, void *info) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (info) memset(info, 0, 64);
    return port_exists(name) ? KERN_INVALID_CAPABILITY : KERN_INVALID_NAME;
}
kern_return_t mach_port_is_connection_for_service(mach_port_t task, mach_port_t conn, mach_port_t svc, u64 *policy) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (policy) *policy = 0;
    if (!port_exists(conn) || !port_exists(svc)) return KERN_INVALID_NAME;
    return KERN_INVALID_CAPABILITY;
}
kern_return_t _kernelrpc_mach_port_get_service_port_info(mach_port_t t, mach_port_t n, void *i) { return mach_port_get_service_port_info(t, n, i); }
kern_return_t _kernelrpc_mach_port_is_connection_for_service(mach_port_t t, mach_port_t c, mach_port_t s, u64 *p) { return mach_port_is_connection_for_service(t, c, s, p); }
kern_return_t _kernelrpc_mach_port_special_reply_port_reset_link(mach_port_t task, mach_port_t name, int *srp_lost_link) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (srp_lost_link) *srp_lost_link = 0;   /* sem ligação de turnstile: nada a desfazer */
    return port_exists(name) ? KERN_SUCCESS : KERN_INVALID_NAME;
}

/* ======================================================================== mach_ports_register / lookup */
#define TASK_PORT_REGISTER_MAX 3
static mach_port_t g_init_ports[TASK_PORT_REGISTER_MAX];
kern_return_t mach_ports_register(mach_port_t task, mach_port_t *set, u32 cnt) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (cnt > TASK_PORT_REGISTER_MAX || (cnt && !set)) return KERN_INVALID_ARGUMENT;
    lk();
    for (u32 i = 0; i < TASK_PORT_REGISTER_MAX; i++) g_init_ports[i] = i < cnt ? set[i] : MACH_PORT_NULL;
    ulk();
    return KERN_SUCCESS;
}
kern_return_t mach_ports_lookup(mach_port_t task, mach_port_t **set, u32 *cnt) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (!set || !cnt) return KERN_INVALID_ARGUMENT;
    uintptr_t a = 0;
    if (vm_allocate(mach_task_self(), &a, 4096, VM_FLAGS_ANYWHERE) != KERN_SUCCESS) return KERN_RESOURCE_SHORTAGE;
    mach_port_t *o = (mach_port_t *)a;
    lk();
    for (u32 i = 0; i < TASK_PORT_REGISTER_MAX; i++) o[i] = g_init_ports[i];
    ulk();
    *set = o;
    *cnt = TASK_PORT_REGISTER_MAX;
    return KERN_SUCCESS;
}
kern_return_t _kernelrpc_mach_ports_register3(mach_port_t task, mach_port_t a, mach_port_t b, mach_port_t c) {
    mach_port_t s[3] = {a, b, c};
    return mach_ports_register(task, s, 3);
}
kern_return_t _kernelrpc_mach_ports_lookup3(mach_port_t task, mach_port_t *a, mach_port_t *b, mach_port_t *c) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    lk();
    if (a) *a = g_init_ports[0];
    if (b) *b = g_init_ports[1];
    if (c) *c = g_init_ports[2];
    ulk();
    return KERN_SUCCESS;
}

/* ======================================================================== mach_right_* (direitos tipados) */
typedef struct { u32 flags, mpl_qlimit; u64 reserved[2]; } mpo_t;   /* mach_port_options_t, sem a união de guardas */
u32 mach_right_recv_construct(u32 options, u32 *sr, uintptr_t ctx) {
    mpo_t o; memset(&o, 0, sizeof o);
    o.flags = options | (sr ? MPO_INSERT_SEND_RIGHT : 0);
    mach_port_t n = MACH_PORT_NULL;
    if (mach_port_construct(mach_task_self(), &o, ctx, &n) != KERN_SUCCESS) n = MACH_PORT_DEAD;
    if (sr) *sr = n == MACH_PORT_DEAD ? MACH_PORT_DEAD : n;
    return n;
}
void mach_right_recv_destruct(u32 r, u32 *s, uintptr_t ctx) {
    mach_port_destruct(mach_task_self(), r, s ? -1 : 0, ctx);
    if (s) *s = MACH_PORT_DEAD;
}
u32 mach_right_send_create(u32 r) {
    return mach_port_insert_right(mach_task_self(), r, r, MACH_MSG_TYPE_MAKE_SEND) == KERN_SUCCESS ? r : MACH_PORT_DEAD;
}
u32 mach_right_send_retain(u32 s) {
    if (s == MACH_PORT_NULL || s == MACH_PORT_DEAD) return s;
    return mach_port_mod_refs(mach_task_self(), s, MACH_PORT_RIGHT_SEND, 1) == KERN_SUCCESS ? s : MACH_PORT_DEAD;
}
void mach_right_send_release(u32 s) {
    if (s == MACH_PORT_NULL || s == MACH_PORT_DEAD) return;
    mach_port_mod_refs(mach_task_self(), s, MACH_PORT_RIGHT_SEND, -1);
}
u32 mach_right_send_once_create(u32 r) {
    mach_port_t n = MACH_PORT_NULL; u32 t = 0;
    if (mach_port_extract_right(mach_task_self(), r, MACH_MSG_TYPE_MAKE_SEND_ONCE, &n, &t) != KERN_SUCCESS) return MACH_PORT_DEAD;
    return n;
}
void mach_right_send_once_consume(u32 so) {
    if (so == MACH_PORT_NULL || so == MACH_PORT_DEAD) return;
    mach_port_mod_refs(mach_task_self(), so, MACH_PORT_RIGHT_SEND_ONCE, -1);
}

/* ======================================================================== eventlinks (no processo) */
#define NEVL 64
typedef struct { mach_port_t port[2]; volatile int count[2]; mach_port_t thread[2]; int used, destroyed; } evl_t;
static evl_t g_evl[NEVL];
static evl_t *evl_of(mach_port_t p, int *side) {
    for (int i = 0; i < NEVL; i++) {
        if (!g_evl[i].used) continue;
        if (g_evl[i].port[0] == p) { *side = 0; return &g_evl[i]; }
        if (g_evl[i].port[1] == p) { *side = 1; return &g_evl[i]; }
    }
    return 0;
}
kern_return_t mach_eventlink_create(mach_port_t task, int option, mach_port_t *pair) {
    if (!is_self(task)) return KERN_INVALID_TASK;
    if (!pair || option != 0) return KERN_INVALID_ARGUMENT;   /* MELC_OPTION_NO_COPYIN (0) é o único aceito */
    mach_port_t a = 0, b = 0;
    if (mach_port_allocate(task, MACH_PORT_RIGHT_RECEIVE, &a) != KERN_SUCCESS) return KERN_RESOURCE_SHORTAGE;
    if (mach_port_allocate(task, MACH_PORT_RIGHT_RECEIVE, &b) != KERN_SUCCESS) { mach_port_destroy(task, a); return KERN_RESOURCE_SHORTAGE; }
    lk();
    evl_t *e = 0;
    for (int i = 0; i < NEVL && !e; i++) if (!g_evl[i].used) e = &g_evl[i];
    if (e) { memset(e, 0, sizeof *e); e->used = 1; e->port[0] = a; e->port[1] = b; }
    ulk();
    if (!e) { mach_port_destroy(task, a); mach_port_destroy(task, b); return KERN_NO_SPACE; }
    pair[0] = a; pair[1] = b;
    return KERN_SUCCESS;
}
kern_return_t mach_eventlink_destroy(mach_port_t p) {
    int s;
    lk();
    evl_t *e = evl_of(p, &s);
    if (e) {
        e->destroyed = 1;
        __atomic_add_fetch(&e->count[0], 1, __ATOMIC_SEQ_CST);
        __atomic_add_fetch(&e->count[1], 1, __ATOMIC_SEQ_CST);
    }
    ulk();
    if (!e) return KERN_INVALID_NAME;
    cx_futex_wake(&e->count[0], 0x7fffffff);
    cx_futex_wake(&e->count[1], 0x7fffffff);
    mach_port_destroy(mach_task_self(), p);
    lk();
    e->port[s] = MACH_PORT_NULL;
    if (!e->port[0] && !e->port[1]) e->used = 0;
    ulk();
    return KERN_SUCCESS;
}
kern_return_t mach_eventlink_associate(mach_port_t p, mach_port_t thread, u64 a1, u64 m1, u64 a2, u64 m2, int option) {
    int s;
    lk();
    evl_t *e = evl_of(p, &s);
    kern_return_t r = !e ? KERN_INVALID_NAME : e->destroyed ? KERN_TERMINATED : e->thread[s] ? KERN_NAME_EXISTS : KERN_SUCCESS;
    if (r == KERN_SUCCESS) e->thread[s] = thread ? thread : mach_thread_self();   /* MELA_OPTION_ASSOCIATE_ON_WAIT: a thread que esperar */
    ulk();
    return r;
}
kern_return_t mach_eventlink_disassociate(mach_port_t p, int option) {
    int s;
    lk();
    evl_t *e = evl_of(p, &s);
    kern_return_t r = !e ? KERN_INVALID_NAME : !e->thread[s] ? KERN_INVALID_ARGUMENT : KERN_SUCCESS;
    if (r == KERN_SUCCESS) {
        e->thread[s] = 0;
        __atomic_add_fetch(&e->count[s], 1, __ATOMIC_SEQ_CST);   /* acorda quem espera deste lado (devolve KERN_TERMINATED) */
    }
    ulk();
    if (r == KERN_SUCCESS) cx_futex_wake(&e->count[s], 0x7fffffff);
    return r;
}
/* sinal: incrementa o contador do OUTRO lado e acorda quem espera lá */
kern_return_t mach_eventlink_signal(mach_port_t p, u64 count_unused) {
    int s;
    lk();
    evl_t *e = evl_of(p, &s);
    if (e && !e->destroyed) __atomic_add_fetch(&e->count[!s], 1, __ATOMIC_SEQ_CST);
    ulk();
    if (!e) return KERN_INVALID_NAME;
    if (e->destroyed) return KERN_TERMINATED;
    cx_futex_wake(&e->count[!s], 0x7fffffff);
    return KERN_SUCCESS;
}
/* espera até o contador deste lado passar de *count ou o prazo (mach_absolute_time, ns no mOS) vencer */
static kern_return_t evl_wait(evl_t *e, int s, u64 *count, int option, u64 deadline) {
    u64 want = count ? *count : 0;
    for (;;) {
        int c = __atomic_load_n(&e->count[s], __ATOMIC_SEQ_CST);
        if (e->destroyed) return KERN_TERMINATED;
        if ((u64)(u32)c > want || (option & 1 /* MELSW_OPTION_NO_WAIT */)) {
            if (count) *count = (u32)c;
            return (u64)(u32)c > want ? KERN_SUCCESS : KERN_OPERATION_TIMED_OUT;
        }
        long ms = -1;
        if (deadline) {
            u64 now = mach_absolute_time();
            if (now >= deadline) { if (count) *count = (u32)c; return KERN_OPERATION_TIMED_OUT; }
            ms = (long)((deadline - now) / 1000000) + 1;
        }
        cx_futex_wait(&e->count[s], c, ms);
    }
}
kern_return_t mach_eventlink_wait_until(mach_port_t p, u64 *count, int option, int clock_id, u64 deadline) {
    int s;
    lk();
    evl_t *e = evl_of(p, &s);
    ulk();
    if (!e) return KERN_INVALID_NAME;
    return evl_wait(e, s, count, option, deadline);
}
kern_return_t mach_eventlink_signal_wait_until(mach_port_t p, u64 *count, u64 signal_count, int option, int clock_id, u64 deadline) {
    kern_return_t r = mach_eventlink_signal(p, signal_count);
    if (r != KERN_SUCCESS) return r;
    return mach_eventlink_wait_until(p, count, option, clock_id, deadline);
}
/* as variantes "trap" que o libsystem_kernel exporta com __ */
u64 __mach_eventlink_signal(mach_port_t p, u64 c) { return (u64)(unsigned)mach_eventlink_signal(p, c); }
u64 __mach_eventlink_wait_until(mach_port_t p, u64 c, u64 deadline, int clock_id, int option) {
    kern_return_t r = mach_eventlink_wait_until(p, &c, option, clock_id, deadline);
    return r == KERN_SUCCESS ? c << 32 : (u64)(unsigned)r;    /* o trap do XNU devolve contagem << 32 | kern_return */
}
u64 __mach_eventlink_signal_wait_until(mach_port_t p, u64 c, u64 sc, u64 deadline, int clock_id, int option) {
    kern_return_t r = mach_eventlink_signal_wait_until(p, &c, sc, option, clock_id, deadline);
    return r == KERN_SUCCESS ? c << 32 : (u64)(unsigned)r;
}

/* ======================================================================== traps de mensagem e MIG */
kern_return_t mach_msg_trap(mach_msg_header_t *m, int o, u32 ss, u32 rs, mach_port_t rn, u32 to, mach_port_t no) {
    return mach_msg(m, o, ss, rs, rn, to, no);
}
kern_return_t mach_msg_overwrite_trap(mach_msg_header_t *m, int o, u32 ss, u32 rs, mach_port_t rn, u32 to, mach_port_t no, mach_msg_header_t *rm, u32 rl) {
    if (rm && rm != m && (o & MACH_RCV_MSG)) {
        /* a recepção vai para o outro buffer: envia daqui, recebe lá */
        kern_return_t r = KERN_SUCCESS;
        if (o & MACH_SEND_MSG) { r = mach_msg(m, o & ~MACH_RCV_MSG, ss, 0, 0, to, no); if (r) return r; }
        return mach_msg(rm, o & ~MACH_SEND_MSG, 0, rl ? rl : rs, rn, to, no);
    }
    return mach_msg(m, o, ss, rs, rn, to, no);
}
/* mach_msg2: options de 64 bits; os 32 de baixo são os do mach_msg. msgh_bits_and_send_size = bits | size<<32 */
kern_return_t mach_msg2_trap(void *data, u64 options, u64 bits_send_size, u64 remote_local, u64 voucher_id, u64 desc_rcv_name, u64 rcv_size_prio, u64 timeout) {
    mach_msg_header_t *m = data;
    return mach_msg(m, (int)(u32)options, (u32)(bits_send_size >> 32), (u32)(rcv_size_prio & 0xffffffffu), (mach_port_t)(desc_rcv_name >> 32), (u32)timeout, 0);
}
kern_return_t mach_msg2_internal(void *data, u64 options, u64 bits_send_size, u64 remote_local, u64 voucher_id, u64 desc_rcv_name, u64 rcv_size_prio, u64 timeout) {
    return mach_msg2_trap(data, options, bits_send_size, remote_local, voucher_id, desc_rcv_name, rcv_size_prio, timeout);
}
/* mach_msg_priority_t: [pthread_priority 0..23 | qos 24..27 | relpri 28..31] quando não é pthread priority (ver message.h) */
u32 mach_msg_priority_encode(int override_qos, int qos, int relpri) {
    return (u32)(relpri & 0xff) | ((u32)(qos & 0xff) << 8) | ((u32)(override_qos & 0xff) << 16);
}
int mach_msg_priority_is_pthread_priority(u32 pri) { return (pri & 0xff000000u) == 0 && (pri & 0x00ffffffu) != 0 && pri <= 0x00ffffffu ? ((pri >> 16) == 0) : 0; }
int mach_msg_priority_relpri(u32 pri) { return (signed char)(pri & 0xff); }
int mach_msg_priority_qos(u32 pri) { return (pri >> 8) & 0xff; }
int mach_msg_priority_overide_qos(u32 pri) { return (pri >> 16) & 0xff; }

/* mach_msg_server: recebe, despacha pelo demux, responde se houver para onde (como o libsystem_kernel) */
typedef int (*demux_fn)(mach_msg_header_t *, mach_msg_header_t *);
kern_return_t mach_msg_server(demux_fn demux, u32 max_size, mach_port_t rcv, int options) {
    if (!demux) return KERN_INVALID_ARGUMENT;
    u32 sz = max_size + 68;                      /* + trailer máximo */
    mach_msg_header_t *req = malloc(sz), *rep = malloc(sz);
    if (!req || !rep) { free(req); free(rep); return KERN_RESOURCE_SHORTAGE; }
    kern_return_t r;
    for (;;) {
        memset(req, 0, sizeof *req);
        r = mach_msg(req, MACH_RCV_MSG | (options & ~(MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_LARGE)), 0, sz, rcv, 0, 0);
        if (r == MACH_RCV_INTERRUPTED) continue;
        if (r != MACH_MSG_SUCCESS) break;
        memset(rep, 0, sizeof(mig_reply_error_t));
        demux(req, rep);
        mig_reply_error_t *e = (mig_reply_error_t *)rep;
        int ok = !(rep->size >= sizeof(mig_reply_error_t) && e->ret == MIG_NO_REPLY);
        if (!ok || rep->remote == MACH_PORT_NULL) {
            if (!ok || (e->ret != KERN_SUCCESS && !(req->bits & 0x80000000u))) req->remote = MACH_PORT_NULL;
            mach_msg_destroy(req);
            continue;
        }
        r = mach_msg(rep, MACH_SEND_MSG | (options & MACH_SEND_TIMEOUT), rep->size, 0, 0, 0, 0);
        if (r == MACH_SEND_INVALID_DEST) mach_msg_destroy(rep);
    }
    free(req); free(rep);
    return r;
}
kern_return_t mach_msg_server_importance(demux_fn demux, u32 max_size, mach_port_t rcv, int options) {
    return mach_msg_server(demux, max_size, rcv, options);   /* sem boost de importância: o mesmo laço */
}
void mig_reply_setup(mach_msg_header_t *in, mach_msg_header_t *out) {
    mig_reply_error_t *o = (mig_reply_error_t *)out;
    out->bits = MSGH_BITS(MSGH_REMOTE(in->bits), 0);
    out->size = sizeof(mig_reply_error_t);
    out->remote = in->remote;
    out->local = MACH_PORT_NULL;
    out->voucher = MACH_PORT_NULL;
    out->id = in->id + 100;
    o->ndr = 0x0000000000000100ull;   /* NDR_record: little-endian, int/char/float padrão */
    o->ret = MIG_BAD_ID;
}
void mig_allocate(uintptr_t *addr, uintptr_t size) {
    if (vm_allocate(mach_task_self(), addr, size, VM_FLAGS_ANYWHERE) != KERN_SUCCESS) *addr = 0;
}
void mig_deallocate(uintptr_t addr, uintptr_t size) { vm_deallocate(mach_task_self(), addr, size); }
int mig_strncpy_zerofill(char *dest, const char *src, int len) {
    if (len <= 0) return 0;
    int i, done = 0;
    for (i = 1; i < len; i++) {
        char c = done ? 0 : *src++;
        *dest++ = c;
        if (!c && !done) done = i;
    }
    *dest = 0;
    return done ? done : i;
}
/* a special reply port fica por thread; o mOS a cria em thread_get_special_reply_port (mach_traps.c) */
#define NSRP 128
static struct { long tid; mach_port_t p; } g_srp[NSRP];
mach_port_t mig_get_special_reply_port(void) {
    long tid = (long)SYS0(SYS_GETTID);
    lk();
    for (int i = 0; i < NSRP; i++) if (g_srp[i].tid == tid && g_srp[i].p) { mach_port_t p = g_srp[i].p; ulk(); return p; }
    ulk();
    mach_port_t p = thread_get_special_reply_port();
    if (p == MACH_PORT_NULL || p == MACH_PORT_DEAD) return p;
    lk();
    for (int i = 0; i < NSRP; i++) if (!g_srp[i].p) { g_srp[i].tid = tid; g_srp[i].p = p; break; }
    ulk();
    return p;
}
void mig_dealloc_special_reply_port(mach_port_t p) {
    long tid = (long)SYS0(SYS_GETTID);
    lk();
    for (int i = 0; i < NSRP; i++) if (g_srp[i].tid == tid && g_srp[i].p == p) { g_srp[i].p = 0; g_srp[i].tid = 0; }
    ulk();
    mach_port_destruct(mach_task_self(), p, 0, 0);
}
kern_return_t thread_destruct_special_reply_port(mach_port_t p, int which) {
    if (p == MACH_PORT_NULL) return KERN_INVALID_NAME;
    mig_dealloc_special_reply_port(p);
    return KERN_SUCCESS;
}

/* notificações (notify.defs): mensagens simples ao porto dado, ids 0101..0110 (octal) */
static kern_return_t notify_send(mach_port_t port, int id, mach_port_t arg, int has_arg) {
    struct { mach_msg_header_t h; u64 ndr; u32 v; } m;
    memset(&m, 0, sizeof m);
    m.h.bits = MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
    m.h.size = has_arg ? sizeof m : sizeof m.h + 8;
    m.h.remote = port;
    m.h.id = id;
    m.ndr = 0x0000000000000100ull;
    m.v = arg;
    return mach_msg(&m.h, MACH_SEND_MSG, m.h.size, 0, 0, 0, 0);
}
kern_return_t mach_notify_port_deleted(mach_port_t p, mach_port_t name) { return notify_send(p, 0101, name, 1); }
kern_return_t mach_notify_port_destroyed(mach_port_t p, mach_port_t rights) { return notify_send(p, 0105, rights, 1); }
kern_return_t mach_notify_no_senders(mach_port_t p, u32 mscount) { return notify_send(p, 0106, mscount, 1); }
kern_return_t mach_notify_send_once(mach_port_t p) { return notify_send(p, 0107, 0, 0); }
kern_return_t mach_notify_dead_name(mach_port_t p, mach_port_t name) { return notify_send(p, 0110, name, 1); }

/* msg_* (a interface Mach 2.5 de mensagens): mach_msg com as opções correspondentes */
kern_return_t msg_send(mach_msg_header_t *h, int option, u32 timeout) {
    return mach_msg(h, MACH_SEND_MSG | (option & MACH_SEND_TIMEOUT), h ? h->size : 0, 0, 0, timeout, 0);
}
kern_return_t msg_receive(mach_msg_header_t *h, int option, u32 timeout) {
    if (!h) return KERN_INVALID_ARGUMENT;
    return mach_msg(h, MACH_RCV_MSG | (option & MACH_RCV_TIMEOUT), 0, h->size, h->local, timeout, 0);
}
kern_return_t msg_rpc(mach_msg_header_t *h, int option, u32 rcv_size, u32 st, u32 rt) {
    if (!h) return KERN_INVALID_ARGUMENT;
    return mach_msg(h, MACH_SEND_MSG | MACH_RCV_MSG | (option & (MACH_SEND_TIMEOUT | MACH_RCV_TIMEOUT)), h->size, rcv_size, h->local, st > rt ? st : rt, 0);
}
/* netname (o servidor de nomes do Mach clássico) = bootstrap */
kern_return_t netname_look_up(mach_port_t server, const char *host, const char *name, mach_port_t *port) {
    if (host && *host && strcmp(host, "localhost") && strcmp(host, "*")) return KERN_NOT_FOUND;   /* só o host local */
    return bootstrap_look_up(bootstrap_port, name, port);
}
kern_return_t netname_check_in(mach_port_t server, const char *name, mach_port_t sig, mach_port_t port) { return bootstrap_register(bootstrap_port, name, port); }
kern_return_t netname_check_out(mach_port_t server, const char *name, mach_port_t sig) { return bootstrap_register(bootstrap_port, name, MACH_PORT_NULL); }
kern_return_t netname_version(mach_port_t server, char *version) {
    if (!version) return KERN_INVALID_ARGUMENT;
    memcpy(version, "mOS bootstrap", 14);
    return KERN_SUCCESS;
}

/* ======================================================================== VM */
kern_return_t vm_read(mach_port_t t, uintptr_t a, uintptr_t s, uintptr_t *d, u32 *c) { u64 dd = 0; kern_return_t r = mach_vm_read(t, a, s, &dd, c); if (d) *d = (uintptr_t)dd; return r; }
kern_return_t _kernelrpc_vm_read(mach_port_t t, uintptr_t a, uintptr_t s, uintptr_t *d, u32 *c) { return vm_read(t, a, s, d, c); }
typedef struct { u64 address, size; } mvre_t;
kern_return_t mach_vm_read_list(mach_port_t t, mvre_t *list, u32 count) {
    if (!list || count > 256) return KERN_INVALID_ARGUMENT;
    kern_return_t r = KERN_SUCCESS;
    for (u32 i = 0; i < count; i++) {
        u64 d = 0; u32 c = 0;
        kern_return_t e = mach_vm_read(t, list[i].address, list[i].size, &d, &c);
        if (e) { list[i].address = 0; list[i].size = 0; r = e; } else list[i].address = d;
    }
    return r;
}
kern_return_t vm_read_list(mach_port_t t, void *list, u32 count) {
    struct { uintptr_t a, s; } *l = list;
    if (!l || count > 256) return KERN_INVALID_ARGUMENT;
    kern_return_t r = KERN_SUCCESS;
    for (u32 i = 0; i < count; i++) {
        u64 d = 0; u32 c = 0;
        kern_return_t e = mach_vm_read(t, l[i].a, l[i].s, &d, &c);
        if (e) { l[i].a = 0; l[i].s = 0; r = e; } else l[i].a = (uintptr_t)d;
    }
    return r;
}
/* cópia: lê a origem e grava no destino */
kern_return_t mach_vm_copy(mach_port_t t, u64 src, u64 size, u64 dst) {
    if (!size) return KERN_SUCCESS;
    u64 d = 0; u32 c = 0;
    kern_return_t r = mach_vm_read(t, src, size, &d, &c);
    if (r) return r;
    r = mach_vm_write(t, dst, d, c);
    mach_vm_deallocate(mach_task_self(), d, size);
    return r;
}
/* herança, comportamento, atributos de máquina, msync, wire: o kernel do mOS não tem os ajustes; confere a região */
static kern_return_t region_ok(mach_port_t t, u64 a, u64 s) {
    if (!s) return KERN_SUCCESS;
    u64 ra = a, rs = 0; int info[16]; u32 cnt = 9; mach_port_t obj = 0;
    if (mach_vm_region(t, &ra, &rs, 9 /* VM_REGION_BASIC_INFO_64 */, info, &cnt, &obj) != KERN_SUCCESS) return KERN_INVALID_ADDRESS;
    return ra <= a ? KERN_SUCCESS : KERN_INVALID_ADDRESS;
}
kern_return_t mach_vm_inherit(mach_port_t t, u64 a, u64 s, u32 inh) { if (inh > 2) return KERN_INVALID_ARGUMENT; return region_ok(t, a, s); }
kern_return_t mach_vm_behavior_set(mach_port_t t, u64 a, u64 s, int b) { if (b < 0 || b > 10) return KERN_INVALID_ARGUMENT; return region_ok(t, a, s); }
kern_return_t vm_behavior_set(mach_port_t t, uintptr_t a, uintptr_t s, int b) { return mach_vm_behavior_set(t, a, s, b); }
kern_return_t mach_vm_machine_attribute(mach_port_t t, u64 a, u64 s, u32 attr, int *val) { return KERN_NOT_SUPPORTED; }
kern_return_t vm_machine_attribute(mach_port_t t, uintptr_t a, uintptr_t s, u32 attr, int *val) { return KERN_NOT_SUPPORTED; }
int msync(void *, size_t, int);
kern_return_t mach_vm_msync(mach_port_t t, u64 a, u64 s, u32 flags) {
    if (!is_self(t)) return region_ok(t, a, s);
    /* VM_SYNC_ASYNCHRONOUS 1 / SYNCHRONOUS 2 / INVALIDATE 4 → MS_ASYNC 1 / MS_SYNC 16 / MS_INVALIDATE 2 */
    int f = (flags & 1 ? 1 : 0) | (flags & 2 ? 16 : 0) | (flags & 4 ? 2 : 0);
    return msync((void *)(uintptr_t)a, (size_t)s, f ? f : 16) == 0 ? KERN_SUCCESS : KERN_INVALID_ADDRESS;
}
kern_return_t vm_msync(mach_port_t t, uintptr_t a, uintptr_t s, u32 f) { return mach_vm_msync(t, a, s, f); }
int mlock(const void *, size_t);
int munlock(const void *, size_t);
kern_return_t mach_vm_wire(mach_port_t host, mach_port_t t, u64 a, u64 s, int access) {
    if (host != HOST_PORT && host != mach_host_self()) return KERN_INVALID_HOST;
    if (!is_self(t)) return KERN_INVALID_TASK;
    int r = access ? mlock((void *)(uintptr_t)a, (size_t)s) : munlock((void *)(uintptr_t)a, (size_t)s);
    return r == 0 ? KERN_SUCCESS : KERN_INVALID_ADDRESS;
}
kern_return_t vm_wire(mach_port_t host, mach_port_t t, uintptr_t a, uintptr_t s, int access) { return mach_vm_wire(host, t, a, s, access); }
kern_return_t vm_allocate_cpm(mach_port_t host, mach_port_t t, uintptr_t *a, uintptr_t s, int f) {
    return KERN_NOT_SUPPORTED;   /* memória fisicamente contígua: não há alocador desse tipo no mOS */
}
/* realocar: aloca o destino, copia o que cabe, libera a origem */
kern_return_t mach_vm_reallocate(mach_port_t t, u64 src, u64 ssize, u64 *dst, u64 dsize, u64 mask, int options, int flags) {
    if (!dst) return KERN_INVALID_ARGUMENT;
    u64 n = 0;
    kern_return_t r = mach_vm_allocate(t, &n, dsize, VM_FLAGS_ANYWHERE);
    if (r) return r;
    u64 c = ssize < dsize ? ssize : dsize;
    if (c && src) {
        if (is_self(t)) memcpy((void *)(uintptr_t)n, (void *)(uintptr_t)src, (size_t)c);
        else if ((r = mach_vm_copy(t, src, c, n))) { mach_vm_deallocate(t, n, dsize); return r; }
    }
    if (src && ssize) mach_vm_deallocate(t, src, ssize);
    *dst = n;
    return KERN_SUCCESS;
}
kern_return_t vm_reallocate(mach_port_t t, uintptr_t s, uintptr_t ss, uintptr_t *d, uintptr_t ds, uintptr_t m, int o, int f) {
    u64 dd = 0; kern_return_t r = mach_vm_reallocate(t, s, ss, &dd, ds, m, o, f); if (d) *d = (uintptr_t)dd; return r;
}
kern_return_t _kernelrpc_mach_vm_reallocate(mach_port_t t, u64 s, u64 ss, u64 *d, u64 ds, u64 m, int o, int f) { return mach_vm_reallocate(t, s, ss, d, ds, m, o, f); }
kern_return_t _kernelrpc_vm_reallocate(mach_port_t t, uintptr_t s, uintptr_t ss, uintptr_t *d, uintptr_t ds, uintptr_t m, int o, int f) { return vm_reallocate(t, s, ss, d, ds, m, o, f); }
/* remap_new: as proteções entram em vez de só sair */
kern_return_t mach_vm_remap_new(mach_port_t t, u64 *a, u64 s, u64 m, int f, mach_port_t st, u64 sa, int cp, int *cur, int *max, int inh) {
    int c = cur ? *cur : 7, x = max ? *max : 7;
    kern_return_t r = mach_vm_remap(t, a, s, m, f, st, sa, cp, &c, &x, inh);
    if (r == KERN_SUCCESS && cur && (c & *cur) != *cur) { mach_vm_deallocate(t, *a, s); return KERN_PROTECTION_FAILURE; }
    if (r == KERN_SUCCESS && cur && is_self(t)) mach_vm_protect(t, *a, s, 0, *cur);
    if (cur) *cur = c;
    if (max) *max = x;
    return r;
}
kern_return_t vm_remap_new(mach_port_t t, uintptr_t *a, uintptr_t s, uintptr_t m, int f, mach_port_t st, uintptr_t sa, int cp, int *cur, int *max, int inh) {
    u64 aa = a ? *a : 0; kern_return_t r = mach_vm_remap_new(t, &aa, s, m, f, st, sa, cp, cur, max, inh); if (a) *a = (uintptr_t)aa; return r;
}
kern_return_t _kernelrpc_mach_vm_remap_new(mach_port_t t, u64 *a, u64 s, u64 m, int f, mach_port_t st, u64 sa, int cp, int *cur, int *max, int inh) { return mach_vm_remap_new(t, a, s, m, f, st, sa, cp, cur, max, inh); }
kern_return_t _kernelrpc_vm_remap_new(mach_port_t t, uintptr_t *a, uintptr_t s, uintptr_t m, int f, mach_port_t st, uintptr_t sa, int cp, int *cur, int *max, int inh) { return vm_remap_new(t, a, s, m, f, st, sa, cp, cur, max, inh); }
kern_return_t vm_purgable_control(mach_port_t t, uintptr_t a, int c, int *s) { return mach_vm_purgable_control(t, a, c, s); }
kern_return_t _kernelrpc_vm_purgable_control(mach_port_t t, uintptr_t a, int c, int *s) { return mach_vm_purgable_control(t, a, c, s); }
/* consulta de páginas: residente se a região existe (o mOS não pagina para disco, as páginas ficam ou comprimidas ou em RAM) */
#define VM_PAGE_QUERY_PAGE_PRESENT 0x1
#define VM_PAGE_QUERY_PAGE_REF     0x4   /* mach/vm_statistics.h (0x8 é DIRTY) */
kern_return_t vm_map_page_query(mach_port_t t, uintptr_t off, int *disp, int *ref) {
    kern_return_t r = region_ok(t, off, 1);
    if (disp) *disp = r ? 0 : VM_PAGE_QUERY_PAGE_PRESENT | VM_PAGE_QUERY_PAGE_REF;
    if (ref) *ref = r ? 0 : 1;
    return r;
}
kern_return_t mach_vm_page_info(mach_port_t t, u64 a, int flavor, int *info, u32 *cnt) {
    if (flavor != 1 /* VM_PAGE_INFO_BASIC */ || !info || !cnt || *cnt < 6) return KERN_INVALID_ARGUMENT;
    int d = 0, rf = 0;
    kern_return_t r = vm_map_page_query(t, (uintptr_t)a, &d, &rf);
    memset(info, 0, 6 * sizeof(int));
    info[0] = d; info[1] = rf;                  /* disposition, ref_count; object_id/offset/depth ficam 0 */
    *cnt = 6;
    return r;
}
kern_return_t mach_vm_page_range_query(mach_port_t t, u64 a, u64 size, u64 disp_addr, u64 *disp_count) {
    if (!disp_count || !disp_addr) return KERN_INVALID_ARGUMENT;
    u64 n = (size + 4095) / 4096;
    if (n > *disp_count) n = *disp_count;
    int *out = (int *)(uintptr_t)disp_addr;
    for (u64 i = 0; i < n; i++) { int d = 0; vm_map_page_query(t, (uintptr_t)(a + i * 4096), &d, 0); out[i] = d; }
    *disp_count = n;
    return KERN_SUCCESS;
}
/* MTE (marcação de memória): só no ARM com MTE; o mOS não tem */
kern_return_t mach_vm_update_pointers_with_remote_tags(mach_port_t t, u64 *in, u32 incnt, u64 *out, u32 *outcnt) {
    if (!in || !out || !outcnt || *outcnt < incnt) return KERN_INVALID_ARGUMENT;
    for (u32 i = 0; i < incnt; i++) out[i] = in[i];   /* sem tags: o ponteiro volta igual */
    *outcnt = incnt;
    return KERN_SUCCESS;
}
kern_return_t _kernelrpc_mach_vm_update_pointers_with_remote_tags(mach_port_t t, u64 *in, u32 incnt, u64 *out, u32 *outcnt) { return mach_vm_update_pointers_with_remote_tags(t, in, incnt, out, outcnt); }
/* tags de VM (VM_MEMORY_*): nomes do vm_statistics.h para os mais usados */
const char *mach_vm_tag_describe(unsigned tag) {
    switch (tag) {
    case 1: return "MALLOC"; case 2: return "MALLOC_SMALL"; case 3: return "MALLOC_LARGE"; case 4: return "MALLOC_HUGE";
    case 6: return "REALLOC"; case 7: return "MALLOC_TINY"; case 11: return "MALLOC_NANO"; case 20: return "MACH_MSG";
    case 30: return "STACK"; case 31: return "GUARD"; case 32: return "SHARED_PMAP"; case 33: return "DYLIB";
    case 35: return "UNSHARED_PMAP"; case 40: return "APPKIT"; case 41: return "FOUNDATION"; case 50: return "COREGRAPHICS";
    case 60: return "DYLD"; case 61: return "DYLD_MALLOC"; case 62: return "SQLITE"; case 63: return "JAVASCRIPT_CORE";
    case 64: return "JAVASCRIPT_JIT_EXECUTABLE_ALLOCATOR"; case 65: return "JAVASCRIPT_JIT_REGISTER_FILE";
    case 70: return "IOKIT"; case 87: return "LIBDISPATCH"; case 99: return "APPLICATION_SPECIFIC_1";
    default: return tag >= 240 && tag <= 255 ? "APPLICATION_SPECIFIC" : "UNKNOWN";
    }
}
/* reclaim de VM diferido: anel de buffers que o kernel recolhe sob pressão. O kernel do mOS não recolhe */
#define RECLAIM_NOTSUP(name, ...) kern_return_t name(__VA_ARGS__) { return KERN_NOT_SUPPORTED; }
RECLAIM_NOTSUP(mach_vm_deferred_reclamation_buffer_allocate, mach_port_t t, u64 *a, u32 len)
RECLAIM_NOTSUP(mach_vm_deferred_reclamation_buffer_flush, mach_port_t t, u32 n)
RECLAIM_NOTSUP(mach_vm_deferred_reclamation_buffer_query, mach_port_t t, u64 *a, u64 *s)
RECLAIM_NOTSUP(mach_vm_deferred_reclamation_buffer_resize, mach_port_t t, u32 n)
RECLAIM_NOTSUP(mach_vm_reclaim_ring_allocate, void **ring, u64 initial, u64 max)
RECLAIM_NOTSUP(mach_vm_reclaim_ring_resize, void *ring, u64 cap)
RECLAIM_NOTSUP(mach_vm_reclaim_ring_flush, void *ring, u64 n)
RECLAIM_NOTSUP(mach_vm_reclaim_ring_copy, mach_port_t t, void *ring, void **copy)
RECLAIM_NOTSUP(mach_vm_reclaim_copied_ring_free, void **copy)
RECLAIM_NOTSUP(mach_vm_reclaim_copied_ring_query, void **copy, void *states, u64 *n)
RECLAIM_NOTSUP(mach_vm_reclaim_get_rings_for_task, mach_port_t t, void *rings, u64 *n)
RECLAIM_NOTSUP(mach_vm_reclaim_try_enter, void *ring, u64 a, u32 s, int behavior, u64 *id, int *should_update)
RECLAIM_NOTSUP(mach_vm_reclaim_try_cancel, void *ring, u64 id, u64 a, u32 s, int behavior, int *state, int *should_update)
RECLAIM_NOTSUP(mach_vm_reclaim_query_state, void *ring, u64 id, int behavior, int *state)
RECLAIM_NOTSUP(mach_vm_reclaim_update_kernel_accounting, void *ring)
RECLAIM_NOTSUP(mach_vm_reclaim_ring_capacity, void *ring, u64 *cap)
#undef RECLAIM_NOTSUP
int mach_vm_reclaim_is_reusable(int state) { return state == 2; }   /* VM_RECLAIM_FREED: o espaço pode ser reusado */
u64 mach_vm_reclaim_round_capacity(u64 count) { u64 per = 4096 / 16; return count ? (count + per - 1) / per * per : per; }
kern_return_t mach_vm_reclaim_update_kernel_accounting_trap(mach_port_t t, u64 *bytes, u64 *next) {
    if (bytes) *bytes = 0;
    if (next) *next = 0;
    return KERN_NOT_SUPPORTED;
}

/* entradas de memória: o mOS cria as entradas (mach_make_memory_entry_64) mas não tem dono/contagem por entrada */
kern_return_t mach_memory_entry_purgable_control(mach_port_t e, int control, int *state) { if (state) *state = 0; return KERN_NOT_SUPPORTED; }
kern_return_t mach_memory_entry_access_tracking(mach_port_t e, int *at, u32 *r, u32 *w) { if (at) *at = 0; if (r) *r = 0; if (w) *w = 0; return KERN_NOT_SUPPORTED; }
kern_return_t mach_memory_entry_get_page_counts(mach_port_t e, u64 *res, u64 *dirty, u64 *sw) { if (res) *res = 0; if (dirty) *dirty = 0; if (sw) *sw = 0; return KERN_NOT_SUPPORTED; }
kern_return_t mach_memory_entry_ownership(mach_port_t e, mach_port_t owner, int tag, int flags) { return KERN_NOT_SUPPORTED; }
kern_return_t mach_memory_entry_region_info(mach_port_t e, u64 *off, u64 *size, void *info, u32 *cnt) { if (off) *off = 0; if (size) *size = 0; if (cnt) *cnt = 0; return KERN_NOT_SUPPORTED; }
kern_return_t mach_memory_object_memory_entry(mach_port_t host, int internal, uintptr_t size, int perm, mach_port_t pager, mach_port_t *h) { if (h) *h = 0; return KERN_NOT_SUPPORTED; }
kern_return_t mach_memory_object_memory_entry_64(mach_port_t host, int internal, u64 size, int perm, mach_port_t pager, mach_port_t *h) { if (h) *h = 0; return KERN_NOT_SUPPORTED; }

/* zonas do kernel (zprint): o alocador do kernel do mOS não expõe zonas */
#define ZOUT(p, c) do { if (p) *(p) = 0; if (c) *(c) = 0; } while (0)
kern_return_t mach_zone_info(mach_port_t h, void **n, u32 *nc, void **i, u32 *ic) { ZOUT(n, nc); ZOUT(i, ic); return KERN_NOT_SUPPORTED; }
kern_return_t mach_memory_info(mach_port_t h, void **n, u32 *nc, void **i, u32 *ic, void **m, u32 *mc) { ZOUT(n, nc); ZOUT(i, ic); ZOUT(m, mc); return KERN_NOT_SUPPORTED; }
kern_return_t mach_memory_info_redacted(mach_port_t h, void **n, u32 *nc, void **i, u32 *ic, void **m, u32 *mc) { ZOUT(n, nc); ZOUT(i, ic); ZOUT(m, mc); return KERN_NOT_SUPPORTED; }
kern_return_t mach_zone_info_for_zone(mach_port_t h, const char *name, void *info) { if (info) memset(info, 0, 64); return KERN_NOT_SUPPORTED; }
kern_return_t mach_zone_info_for_largest_zone(mach_port_t h, void *name, void *info) { if (name) memset(name, 0, 80); if (info) memset(info, 0, 64); return KERN_NOT_SUPPORTED; }
kern_return_t mach_zone_get_zlog_zones(mach_port_t h, void **n, u32 *nc) { ZOUT(n, nc); return KERN_NOT_SUPPORTED; }
kern_return_t mach_zone_get_btlog_records(mach_port_t h, const char *name, void **r, u32 *rc) { ZOUT(r, rc); return KERN_NOT_SUPPORTED; }
kern_return_t mach_zone_force_gc(mach_port_t h) { return KERN_NOT_SUPPORTED; }
kern_return_t task_zone_info(mach_port_t t, void **n, u32 *nc, void **i, u32 *ic) { ZOUT(n, nc); ZOUT(i, ic); return KERN_NOT_SUPPORTED; }
kern_return_t host_lockgroup_info(mach_port_t h, void **i, u32 *c) { ZOUT(i, c); return KERN_NOT_SUPPORTED; }
kern_return_t host_virtual_physical_table_info(mach_port_t h, void **i, u32 *c) { ZOUT(i, c); return KERN_NOT_SUPPORTED; }

/* ======================================================================== vouchers (ATM/importância): não há no mOS */
kern_return_t mach_voucher_deallocate(mach_port_t v) { return v == MACH_PORT_NULL ? KERN_SUCCESS : mach_port_deallocate(mach_task_self(), v); }
kern_return_t host_create_mach_voucher(mach_port_t h, void *recipes, u32 cnt, mach_port_t *v) { if (v) *v = MACH_PORT_NULL; return KERN_NOT_SUPPORTED; }
kern_return_t host_create_mach_voucher_trap(mach_port_t h, void *recipes, int size, mach_port_t *v) { if (v) *v = MACH_PORT_NULL; return KERN_NOT_SUPPORTED; }
kern_return_t _kernelrpc_host_create_mach_voucher(mach_port_t h, void *recipes, u32 cnt, mach_port_t *v) { return host_create_mach_voucher(h, recipes, cnt, v); }
kern_return_t mach_voucher_extract_attr_content(mach_port_t v, u32 key, void *c, u32 *cnt) { if (cnt) *cnt = 0; return v == MACH_PORT_NULL ? KERN_INVALID_ARGUMENT : KERN_NOT_SUPPORTED; }
kern_return_t mach_voucher_extract_attr_recipe(mach_port_t v, u32 key, void *r, u32 *cnt) { if (cnt) *cnt = 0; return v == MACH_PORT_NULL ? KERN_INVALID_ARGUMENT : KERN_NOT_SUPPORTED; }
kern_return_t mach_voucher_extract_attr_recipe_trap(mach_port_t v, u32 key, void *r, u32 *cnt) { return mach_voucher_extract_attr_recipe(v, key, r, cnt); }
kern_return_t _kernelrpc_mach_voucher_extract_attr_recipe(mach_port_t v, u32 key, void *r, u32 *cnt) { return mach_voucher_extract_attr_recipe(v, key, r, cnt); }
kern_return_t mach_voucher_extract_all_attr_recipes(mach_port_t v, void *r, u32 *cnt) { if (cnt) *cnt = 0; return v == MACH_PORT_NULL ? KERN_INVALID_ARGUMENT : KERN_NOT_SUPPORTED; }
kern_return_t mach_voucher_attr_command(mach_port_t v, u32 key, u32 cmd, void *in, u32 incnt, void *out, u32 *outcnt) { if (outcnt) *outcnt = 0; return KERN_NOT_SUPPORTED; }
kern_return_t mach_voucher_debug_info(mach_port_t t, mach_port_t v, void *r, u32 *cnt) { if (cnt) *cnt = 0; return KERN_NOT_SUPPORTED; }
kern_return_t host_register_mach_voucher_attr_manager(mach_port_t h, mach_port_t m, u64 dv, u32 *key, mach_port_t *ctl) { if (key) *key = 0; if (ctl) *ctl = 0; return KERN_NOT_SUPPORTED; }
kern_return_t host_register_well_known_mach_voucher_attr_manager(mach_port_t h, mach_port_t m, u64 dv, u32 key, mach_port_t *ctl) { if (ctl) *ctl = 0; return KERN_NOT_SUPPORTED; }
/* sem voucher: a task/thread "tem" o nulo; definir o nulo é ok, outro não */
kern_return_t task_get_mach_voucher(mach_port_t t, int which, mach_port_t *v) { if (!v) return KERN_INVALID_ARGUMENT; *v = MACH_PORT_NULL; return KERN_SUCCESS; }
kern_return_t task_set_mach_voucher(mach_port_t t, mach_port_t v) { return v == MACH_PORT_NULL ? KERN_SUCCESS : KERN_NOT_SUPPORTED; }
kern_return_t task_swap_mach_voucher(mach_port_t t, mach_port_t nv, mach_port_t *ov) { if (ov) *ov = MACH_PORT_NULL; return nv == MACH_PORT_NULL ? KERN_SUCCESS : KERN_NOT_SUPPORTED; }
kern_return_t thread_get_mach_voucher(mach_port_t t, int which, mach_port_t *v) { if (!v) return KERN_INVALID_ARGUMENT; *v = MACH_PORT_NULL; return KERN_SUCCESS; }
kern_return_t thread_set_mach_voucher(mach_port_t t, mach_port_t v) { return v == MACH_PORT_NULL ? KERN_SUCCESS : KERN_NOT_SUPPORTED; }
kern_return_t thread_swap_mach_voucher(mach_port_t t, mach_port_t nv, mach_port_t *ov) { if (ov) *ov = MACH_PORT_NULL; return nv == MACH_PORT_NULL ? KERN_SUCCESS : KERN_NOT_SUPPORTED; }

/* ======================================================================== host */
mach_port_t host_self(void) { return mach_host_self(); }
#define HOST_PRIV_PORT_N 2
#define HOST_IO_MAIN_PORT_N 3
kern_return_t host_get_io_master(mach_port_t h, mach_port_t *p) { return host_get_special_port(h, 0, HOST_IO_MAIN_PORT_N, p); }
kern_return_t host_get_io_main(mach_port_t h, mach_port_t *p) { return host_get_special_port(h, 0, HOST_IO_MAIN_PORT_N, p); }
/* portas especiais do host: só o próprio host (1) e o priv (2) existem; definir exige privilégio de kernel */
kern_return_t host_set_special_port(mach_port_t h, int which, mach_port_t p) { return h == HOST_PORT || h == mach_host_self() ? KERN_NO_ACCESS : KERN_INVALID_HOST; }
kern_return_t host_check_multiuser_mode(mach_port_t h, u32 *m) { if (!m) return KERN_INVALID_ARGUMENT; *m = 0; return KERN_SUCCESS; }
kern_return_t host_get_multiuser_config_flags(mach_port_t h, u32 *f) { if (!f) return KERN_INVALID_ARGUMENT; *f = 0; return KERN_SUCCESS; }
kern_return_t host_set_multiuser_config_flags(mach_port_t h, u32 f) { return KERN_NO_ACCESS; }
static u32 g_atm_diag;
kern_return_t host_get_atm_diagnostic_flag(mach_port_t h, u32 *f) { if (!f) return KERN_INVALID_ARGUMENT; *f = g_atm_diag; return KERN_SUCCESS; }
kern_return_t host_set_atm_diagnostic_flag(mach_port_t h, u32 f) { g_atm_diag = f; return KERN_SUCCESS; }
kern_return_t host_get_boot_info(mach_port_t h, char *info) { if (!info) return KERN_INVALID_ARGUMENT; info[0] = 0; return KERN_SUCCESS; }
kern_return_t host_get_UNDServer(mach_port_t h, mach_port_t *s) { if (s) *s = MACH_PORT_NULL; return KERN_NOT_SUPPORTED; }
kern_return_t host_set_UNDServer(mach_port_t h, mach_port_t s) { return KERN_NO_ACCESS; }
kern_return_t host_default_memory_manager(mach_port_t h, mach_port_t *m, u32 cluster) { if (m) *m = MACH_PORT_NULL; return KERN_NO_ACCESS; }
kern_return_t host_get_clock_control(mach_port_t h, int id, mach_port_t *c) { if (c) *c = MACH_PORT_NULL; return KERN_NO_ACCESS; }
kern_return_t host_reboot(mach_port_t h, int options) { return KERN_NO_ACCESS; }   /* reiniciar pela porta priv exige root no XNU */
kern_return_t host_priv_statistics(mach_port_t h, int flavor, int *info, u32 *cnt) { return host_statistics(h, flavor, info, cnt); }
kern_return_t host_request_notification(mach_port_t h, int type, mach_port_t p) {
    if (type != 1 /* HOST_NOTIFY_CALENDAR_CHANGE */ && type != 2 /* HOST_NOTIFY_CALENDAR_SET */) return KERN_INVALID_ARGUMENT;
    return KERN_NOT_SUPPORTED;   /* o mOS não avisa troca de relógio */
}
kern_return_t host_security_create_task_token(mach_port_t hs, mach_port_t parent, u64 sec, void *audit, mach_port_t h, void *ledgers, u32 lc, int inherit, mach_port_t *child) { if (child) *child = 0; return KERN_NOT_SUPPORTED; }
kern_return_t host_security_set_task_token(mach_port_t hs, mach_port_t t, u64 sec, void *audit, mach_port_t h) { return KERN_NOT_SUPPORTED; }
/* processadores: um "processor" por CPU (nome 0x40000+n) e um processor set padrão (0x4ffff) */
#define PROC_BASE 0x40000u
#define PSET_PORT 0x4ffffu
static u32 ncpus(void) { int info[12]; u32 c = 12; if (host_info(HOST_PORT, 1 /* HOST_BASIC_INFO */, info, &c) == KERN_SUCCESS && info[1] > 0) return (u32)info[1]; return 1; }
kern_return_t host_processors(mach_port_t h, mach_port_t **list, u32 *cnt) {
    if (!list || !cnt) return KERN_INVALID_ARGUMENT;
    u32 n = ncpus();
    uintptr_t a = 0;
    if (vm_allocate(mach_task_self(), &a, 4096, VM_FLAGS_ANYWHERE)) return KERN_RESOURCE_SHORTAGE;
    mach_port_t *o = (mach_port_t *)a;
    for (u32 i = 0; i < n && i < 1024; i++) o[i] = PROC_BASE + i;
    *list = o; *cnt = n;
    return KERN_SUCCESS;
}
kern_return_t processor_set_default(mach_port_t h, mach_port_t *s) { if (!s) return KERN_INVALID_ARGUMENT; *s = PSET_PORT; return KERN_SUCCESS; }
kern_return_t host_processor_sets(mach_port_t h, mach_port_t **sets, u32 *cnt) {
    if (!sets || !cnt) return KERN_INVALID_ARGUMENT;
    uintptr_t a = 0;
    if (vm_allocate(mach_task_self(), &a, 4096, VM_FLAGS_ANYWHERE)) return KERN_RESOURCE_SHORTAGE;
    *(mach_port_t *)a = PSET_PORT;
    *sets = (mach_port_t *)a; *cnt = 1;
    return KERN_SUCCESS;
}
kern_return_t host_processor_set_priv(mach_port_t h, mach_port_t name, mach_port_t *s) { if (!s) return KERN_INVALID_ARGUMENT; if (name != PSET_PORT) return KERN_INVALID_PROCESSOR_SET; *s = PSET_PORT; return KERN_SUCCESS; }
static int is_proc(mach_port_t p) { return p >= PROC_BASE && p < PROC_BASE + ncpus(); }
kern_return_t processor_info(mach_port_t p, int flavor, mach_port_t *host, int *info, u32 *cnt) {
    if (!is_proc(p)) return KERN_INVALID_ARGUMENT;
    if (flavor != 1 /* PROCESSOR_BASIC_INFO */ || !info || !cnt || *cnt < 5) return KERN_INVALID_ARGUMENT;
    int hb[12]; u32 hc = 12;
    host_info(HOST_PORT, 1, hb, &hc);
    info[0] = hb[2];                 /* cpu_type */
    info[1] = hb[3];                 /* cpu_subtype */
    info[2] = 1;                     /* running */
    info[3] = (int)(p - PROC_BASE);  /* slot_num */
    info[4] = p == PROC_BASE;        /* is_master */
    *cnt = 5;
    if (host) *host = mach_host_self();
    return KERN_SUCCESS;
}
kern_return_t processor_get_assignment(mach_port_t p, mach_port_t *s) { if (!is_proc(p)) return KERN_INVALID_ARGUMENT; if (s) *s = PSET_PORT; return KERN_SUCCESS; }
/* iniciar/parar/atribuir CPUs é do kernel (processor_start precisa de host_priv) */
kern_return_t processor_start(mach_port_t p) { return is_proc(p) ? KERN_NO_ACCESS : KERN_INVALID_ARGUMENT; }
kern_return_t processor_exit(mach_port_t p) { return is_proc(p) ? KERN_NO_ACCESS : KERN_INVALID_ARGUMENT; }
kern_return_t processor_control(mach_port_t p, int *cmd, u32 cnt) { return is_proc(p) ? KERN_NO_ACCESS : KERN_INVALID_ARGUMENT; }
kern_return_t processor_assign(mach_port_t p, mach_port_t s, int wait) { return KERN_NOT_SUPPORTED; }   /* o XNU também: um só pset */
kern_return_t processor_set_create(mach_port_t h, mach_port_t *s, mach_port_t *n) { if (s) *s = 0; if (n) *n = 0; return KERN_NOT_SUPPORTED; }
kern_return_t processor_set_destroy(mach_port_t s) { return s == PSET_PORT ? KERN_NOT_SUPPORTED : KERN_INVALID_PROCESSOR_SET; }
kern_return_t processor_set_info(mach_port_t s, int flavor, mach_port_t *host, int *info, u32 *cnt) {
    if (s != PSET_PORT) return KERN_INVALID_PROCESSOR_SET;
    if (flavor != 5 /* PROCESSOR_SET_BASIC_INFO */ || !info || !cnt || *cnt < 2) return KERN_INVALID_ARGUMENT;
    info[0] = (int)ncpus();          /* processor_count */
    info[1] = 1;                     /* default_policy = POLICY_TIMESHARE */
    *cnt = 2;
    if (host) *host = mach_host_self();
    return KERN_SUCCESS;
}
kern_return_t processor_set_statistics(mach_port_t s, int flavor, int *info, u32 *cnt) {
    if (s != PSET_PORT) return KERN_INVALID_PROCESSOR_SET;
    if (flavor != 4 /* PROCESSOR_SET_LOAD_INFO */ || !info || !cnt || *cnt < 4) return KERN_INVALID_ARGUMENT;
    int ld[8]; u32 lc = 8;
    memset(info, 0, 4 * sizeof(int));
    if (host_statistics(HOST_PORT, 2 /* HOST_LOAD_INFO */, ld, &lc) == KERN_SUCCESS) { info[2] = ld[0]; info[3] = ld[3]; }   /* load_average, mach_factor */
    mach_port_t *th = 0; u32 tc = 0;
    if (task_threads(mach_task_self(), &th, &tc) == KERN_SUCCESS) { info[1] = (int)tc; vm_deallocate(mach_task_self(), (uintptr_t)th, tc * 4); }
    info[0] = 1;                     /* task_count: só esta task é visível pelas portas daqui */
    *cnt = 4;
    return KERN_SUCCESS;
}
kern_return_t processor_set_tasks(mach_port_t s, mach_port_t **list, u32 *cnt) {
    if (s != PSET_PORT) return KERN_INVALID_PROCESSOR_SET;
    if (!list || !cnt) return KERN_INVALID_ARGUMENT;
    uintptr_t a = 0;
    if (vm_allocate(mach_task_self(), &a, 4096, VM_FLAGS_ANYWHERE)) return KERN_RESOURCE_SHORTAGE;
    *(mach_port_t *)a = mach_task_self();   /* tasks de outros processos exigem task_for_pid (privilégio) */
    *list = (mach_port_t *)a; *cnt = 1;
    return KERN_SUCCESS;
}
kern_return_t processor_set_tasks_with_flavor(mach_port_t s, int flavor, mach_port_t **list, u32 *cnt) { return processor_set_tasks(s, list, cnt); }
kern_return_t processor_set_threads(mach_port_t s, mach_port_t **list, u32 *cnt) {
    if (s != PSET_PORT) return KERN_INVALID_PROCESSOR_SET;
    return task_threads(mach_task_self(), list, cnt);
}
kern_return_t processor_set_stack_usage(mach_port_t s, unsigned *total, uintptr_t *space, uintptr_t *res, uintptr_t *maxu, uintptr_t *maxs) {
    if (total) *total = 0; if (space) *space = 0; if (res) *res = 0; if (maxu) *maxu = 0; if (maxs) *maxs = 0;
    return s == PSET_PORT ? KERN_NOT_SUPPORTED : KERN_INVALID_PROCESSOR_SET;   /* MACH_DEBUG desligado, como no XNU de release */
}
kern_return_t processor_set_max_priority(mach_port_t s, int p, int ch) { return s == PSET_PORT ? KERN_SUCCESS : KERN_INVALID_PROCESSOR_SET; }   /* no-op também no XNU */
kern_return_t processor_set_policy_enable(mach_port_t s, int p) { return s == PSET_PORT ? KERN_SUCCESS : KERN_INVALID_PROCESSOR_SET; }
kern_return_t processor_set_policy_disable(mach_port_t s, int p, int ch) { return s == PSET_PORT ? KERN_SUCCESS : KERN_INVALID_PROCESSOR_SET; }
kern_return_t processor_set_policy_control(mach_port_t s, int f, int *i, u32 c, int ch) { return s == PSET_PORT ? KERN_SUCCESS : KERN_INVALID_PROCESSOR_SET; }
kern_return_t task_assign(mach_port_t t, mach_port_t s, int th) { return s == PSET_PORT ? KERN_SUCCESS : KERN_INVALID_PROCESSOR_SET; }
kern_return_t task_assign_default(mach_port_t t, int th) { return KERN_SUCCESS; }
kern_return_t task_get_assignment(mach_port_t t, mach_port_t *s) { if (!s) return KERN_INVALID_ARGUMENT; *s = PSET_PORT; return KERN_SUCCESS; }
kern_return_t thread_assign(mach_port_t t, mach_port_t s) { return s == PSET_PORT ? KERN_SUCCESS : KERN_INVALID_PROCESSOR_SET; }
kern_return_t thread_assign_default(mach_port_t t) { return KERN_SUCCESS; }
kern_return_t thread_get_assignment(mach_port_t t, mach_port_t *s) { if (!s) return KERN_INVALID_ARGUMENT; *s = PSET_PORT; return KERN_SUCCESS; }

/* ======================================================================== task / thread */
/* políticas antigas (POLICY_TIMESHARE 1 / RR 2 / FIFO 4): o mOS só tem timeshare */
kern_return_t task_policy(mach_port_t t, int policy, int *base, u32 cnt, int set_limit, int change) { return policy == 1 ? KERN_SUCCESS : KERN_INVALID_POLICY; }
kern_return_t task_set_policy(mach_port_t t, mach_port_t s, int policy, int *base, u32 bc, int *lim, u32 lc, int change) { return policy == 1 ? KERN_SUCCESS : KERN_INVALID_POLICY; }
kern_return_t thread_policy(mach_port_t t, int policy, int *base, u32 cnt, int set_limit) { return policy == 1 ? KERN_SUCCESS : KERN_INVALID_POLICY; }
kern_return_t thread_set_policy(mach_port_t t, mach_port_t s, int policy, int *base, u32 bc, int *lim, u32 lc) { return policy == 1 ? KERN_SUCCESS : KERN_INVALID_POLICY; }
kern_return_t _kernelrpc_thread_policy(mach_port_t t, int p, int *b, u32 c, int l) { return thread_policy(t, p, b, c, l); }
kern_return_t _kernelrpc_thread_set_policy(mach_port_t t, mach_port_t s, int p, int *b, u32 bc, int *l, u32 lc) { return thread_set_policy(t, s, p, b, bc, l, lc); }
kern_return_t task_set_port_space(mach_port_t t, int entries) { if (!is_self(t)) return KERN_INVALID_TASK; return entries > 0 ? KERN_SUCCESS : KERN_INVALID_ARGUMENT; }
kern_return_t _kernelrpc_task_set_port_space(mach_port_t t, int e) { return task_set_port_space(t, e); }
/* criar task/thread "vazia" (sem pthread): o mOS cria threads pelo pthread/SYS_THREAD_CREATE com função de entrada */
kern_return_t task_create(mach_port_t parent, void *ledgers, u32 lc, int inherit, mach_port_t *child) { if (child) *child = 0; return KERN_NOT_SUPPORTED; }   /* também no XNU moderno */
kern_return_t thread_create(mach_port_t t, mach_port_t *th) { if (th) *th = 0; return KERN_NOT_SUPPORTED; }
kern_return_t thread_create_running(mach_port_t t, int flavor, u32 *state, u32 cnt, mach_port_t *th) { if (th) *th = 0; return KERN_NOT_SUPPORTED; }
kern_return_t task_terminate(mach_port_t t) {
    int pid = 0;
    if (is_self(t)) pid = getpid();
    else if (pid_for_task(t, &pid) != KERN_SUCCESS) return KERN_INVALID_TASK;
    return kill(pid, 9) == 0 ? KERN_SUCCESS : KERN_FAILURE;
}
/* suspend2/resume2: o token é a própria porta da task */
kern_return_t task_suspend2(mach_port_t t, mach_port_t *tok) { kern_return_t r = task_suspend(t); if (tok) *tok = r ? 0 : t; return r; }
kern_return_t task_resume2(mach_port_t tok) { return tok ? task_resume(tok) : KERN_INVALID_ARGUMENT; }
kern_return_t thread_suspend2(mach_port_t th, mach_port_t *tok) { kern_return_t r = thread_suspend(th); if (tok) *tok = r ? 0 : th; return r; }
kern_return_t thread_resume2(mach_port_t tok) { return tok ? thread_resume(tok) : KERN_INVALID_ARGUMENT; }
/* estado da task (flavors de debug de x86/arm por task): o mOS só tem estado por thread */
kern_return_t task_get_state(mach_port_t t, int flavor, u32 *st, u32 *cnt) { if (cnt) *cnt = 0; return KERN_INVALID_ARGUMENT; }
kern_return_t task_set_state(mach_port_t t, int flavor, u32 *st, u32 cnt) { return KERN_INVALID_ARGUMENT; }
kern_return_t act_get_state(mach_port_t th, int flavor, u32 *st, u32 *cnt) { return thread_get_state(th, flavor, st, cnt); }
kern_return_t act_set_state(mach_port_t th, int flavor, u32 *st, u32 cnt) { return thread_set_state(th, flavor, st, cnt); }
kern_return_t thread_convert_thread_state(mach_port_t th, int dir, int flavor, u32 *in, u32 incnt, u32 *out, u32 *outcnt) {
    if (!in || !out || !outcnt || *outcnt < incnt) return KERN_INVALID_ARGUMENT;
    memcpy(out, in, incnt * 4);     /* sem ptrauth no mOS: o estado é o mesmo nas duas direções */
    *outcnt = incnt;
    return KERN_SUCCESS;
}
kern_return_t thread_depress_abort(mach_port_t th) { return KERN_SUCCESS; }   /* sem depressão de prioridade pendente */
kern_return_t thread_wire(mach_port_t h, mach_port_t th, int wired) { return h == HOST_PORT || h == mach_host_self() ? KERN_NO_ACCESS : KERN_INVALID_HOST; }
kern_return_t thread_set_x86_64_compat(u32 enable) { return KERN_NOT_SUPPORTED; }
kern_return_t thread_sample(mach_port_t th, mach_port_t reply) { return KERN_NOT_SUPPORTED; }   /* MACH_ASSERT/sampling: só kernels de debug */
kern_return_t task_sample(mach_port_t t, mach_port_t reply) { return KERN_NOT_SUPPORTED; }
/* portas especiais da thread: THREAD_KERNEL_PORT (1) = a própria; INSPECT (2) / READ (3) = também a própria */
kern_return_t thread_get_special_port(mach_port_t th, int which, mach_port_t *p) {
    if (!p) return KERN_INVALID_ARGUMENT;
    if (which < 1 || which > 3) return KERN_INVALID_ARGUMENT;
    *p = th;
    return KERN_SUCCESS;
}
kern_return_t thread_set_special_port(mach_port_t th, int which, mach_port_t p) { return which >= 1 && which <= 3 ? KERN_NO_ACCESS : KERN_INVALID_ARGUMENT; }
kern_return_t task_inspect_for_pid(mach_port_t t, int pid, mach_port_t *p) { return task_for_pid(t, pid, p); }
kern_return_t task_read_for_pid(mach_port_t t, int pid, mach_port_t *p) { return task_for_pid(t, pid, p); }
kern_return_t debug_control_port_for_pid(mach_port_t t, int pid, mach_port_t *p) { return task_for_pid(t, pid, p); }
/* task_inspect: TASK_INSPECT_BASIC_COUNTS (1) = instruções/ciclos; sem PMC exposto */
kern_return_t task_inspect(mach_port_t t, int flavor, u64 *info, u32 *cnt) { if (cnt) *cnt = 0; return flavor == 1 ? KERN_NOT_SUPPORTED : KERN_INVALID_ARGUMENT; }
kern_return_t task_set_info(mach_port_t t, int flavor, int *info, u32 cnt) { return KERN_INVALID_ARGUMENT; }   /* nenhum flavor gravável no mOS */
kern_return_t task_purgable_info(mach_port_t t, void *stats) { if (!stats) return KERN_INVALID_ARGUMENT; memset(stats, 0, 8 * 2 * 8 + 8 * 2 * 2); return KERN_SUCCESS; }
kern_return_t task_set_phys_footprint_limit(mach_port_t t, int newl, int *old) {
    /* MOS_VM_SETLIMIT(pid, MiB) no SYS_VMCTL; o antigo não é devolvido pelo kernel */
    int pid = 0;
    if (is_self(t)) pid = getpid(); else if (pid_for_task(t, &pid)) return KERN_INVALID_TASK;
    if (old) *old = 0;
    long r = cx_syscall(SYS_VMCTL, MOS_VM_SETLIMIT, pid, newl < 0 ? 0 : newl, 0, 0);
    return r < 0 ? KERN_INVALID_ARGUMENT : KERN_SUCCESS;
}
/* exceções: comportamento de guarda (EXC_GUARD) e cadastro "endurecido" */
static u32 g_exc_guard_behavior;
kern_return_t task_get_exc_guard_behavior(mach_port_t t, u32 *b) { if (!b) return KERN_INVALID_ARGUMENT; *b = g_exc_guard_behavior; return KERN_SUCCESS; }
kern_return_t task_set_exc_guard_behavior(mach_port_t t, u32 b) { if (!is_self(t)) return KERN_INVALID_TASK; g_exc_guard_behavior = b; return KERN_SUCCESS; }
kern_return_t task_set_corpse_forking_behavior(mach_port_t t, u32 b) { return is_self(t) ? KERN_SUCCESS : KERN_INVALID_TASK; }
kern_return_t task_generate_corpse(mach_port_t t, mach_port_t *c) { if (c) *c = 0; return KERN_NOT_SUPPORTED; }   /* sem corpses */
kern_return_t task_map_corpse_info(mach_port_t t, mach_port_t c, uintptr_t *a, u32 *s) { if (a) *a = 0; if (s) *s = 0; return KERN_INVALID_ARGUMENT; }
kern_return_t task_map_corpse_info_64(mach_port_t t, mach_port_t c, u64 *a, u64 *s) { if (a) *a = 0; if (s) *s = 0; return KERN_INVALID_ARGUMENT; }
kern_return_t task_map_kcdata_object_64(mach_port_t t, mach_port_t o, u64 *a, u64 *s) { if (a) *a = 0; if (s) *s = 0; return KERN_INVALID_ARGUMENT; }
kern_return_t task_get_exception_ports_info(mach_port_t p, u32 mask, u32 *masks, u32 *cnt, void *h, u32 *b, u32 *f) { if (cnt) *cnt = 0; return KERN_SUCCESS; }
kern_return_t thread_get_exception_ports_info(mach_port_t p, u32 mask, u32 *masks, u32 *cnt, void *h, u32 *b, u32 *f) { if (cnt) *cnt = 0; return KERN_SUCCESS; }
kern_return_t task_register_hardened_exception_handler(mach_port_t t, u32 key, u32 exc, u32 beh, u32 flav, mach_port_t port) { return KERN_NOT_SUPPORTED; }
kern_return_t thread_adopt_exception_handler(mach_port_t th, mach_port_t port, u32 mask, u32 beh, u32 flav) { return KERN_NOT_SUPPORTED; }
/* emulação de syscalls (Mach 3 / RAS): não existe no x86_64 do XNU nem no mOS */
kern_return_t task_set_emulation(mach_port_t t, uintptr_t entry, int n) { return KERN_NOT_SUPPORTED; }
kern_return_t task_get_emulation_vector(mach_port_t t, int *start, void **vec, u32 *cnt) { if (start) *start = 0; if (vec) *vec = 0; if (cnt) *cnt = 0; return KERN_NOT_SUPPORTED; }
kern_return_t task_set_emulation_vector(mach_port_t t, int start, void *vec, u32 cnt) { return KERN_NOT_SUPPORTED; }
kern_return_t task_set_ras_pc(mach_port_t t, uintptr_t base, uintptr_t bounds) { return KERN_NOT_SUPPORTED; }
/* faixas reiniciáveis (o libmalloc usa no arm64): o mOS não reinicia threads no meio de uma faixa */
kern_return_t task_restartable_ranges_register(mach_port_t t, void *ranges, u32 cnt) { return cnt == 0 ? KERN_SUCCESS : KERN_NOT_SUPPORTED; }
kern_return_t task_restartable_ranges_synchronize(mach_port_t t) { return KERN_SUCCESS; }
/* dyld no kernel (task_register_dyld_*): o carregador do mOS mantém a lista de imagens; o registro paralelo não é guardado */
kern_return_t task_register_dyld_image_infos(mach_port_t t, void *i, u32 c) { return is_self(t) ? KERN_SUCCESS : KERN_INVALID_TASK; }
kern_return_t task_unregister_dyld_image_infos(mach_port_t t, void *i, u32 c) { return is_self(t) ? KERN_SUCCESS : KERN_INVALID_TASK; }
kern_return_t task_get_dyld_image_infos(mach_port_t t, void **i, u32 *c) { if (i) *i = 0; if (c) *c = 0; return KERN_NOT_SUPPORTED; }
kern_return_t task_register_dyld_shared_cache_image_info(mach_port_t t, void *i, int no_cache, int priv) { return is_self(t) ? KERN_SUCCESS : KERN_INVALID_TASK; }
kern_return_t task_register_dyld_set_dyld_state(mach_port_t t, u8 s) { return is_self(t) ? KERN_SUCCESS : KERN_INVALID_TASK; }
kern_return_t task_register_dyld_get_process_state(mach_port_t t, void *s) { return KERN_NOT_SUPPORTED; }
kern_return_t task_dyld_process_info_notify_register(mach_port_t t, mach_port_t n) { return KERN_NOT_SUPPORTED; }
kern_return_t task_dyld_process_info_notify_deregister(mach_port_t t, mach_port_t n) { return KERN_NOT_SUPPORTED; }
kern_return_t task_dyld_process_info_notify_get(mach_port_t *names, u32 *cnt) { if (cnt) *cnt = 0; return KERN_SUCCESS; }
kern_return_t task_test_sync_upcall(mach_port_t t, mach_port_t p) { return KERN_NOT_SUPPORTED; }
kern_return_t task_test_async_upcall_propagation(mach_port_t t, mach_port_t p, int qos, int iotier) { return KERN_NOT_SUPPORTED; }
kern_return_t mach_sync_ipc_link_monitoring_start(mach_port_t *p) { if (p) *p = 0; return KERN_NOT_SUPPORTED; }
kern_return_t mach_sync_ipc_link_monitoring_stop(mach_port_t p, int *broken) { if (broken) *broken = 0; return KERN_NOT_SUPPORTED; }
/* contadores por thread (instruções/ciclos): sem PMC; devolve o tempo de CPU no campo de ciclos não faz sentido */
int thread_selfcounts(int type, void *buf, size_t size) { if (buf && size) memset(buf, 0, size); *__error() = 45 /* ENOTSUP */; return -1; }

/* ======================================================================== relógios, tempo e init */
kern_return_t clock_set_time(mach_port_t ctl, u32 sec_nsec_unused) { return KERN_NO_ACCESS; }   /* precisa da porta de controle (host_priv) */
kern_return_t clock_set_attributes(mach_port_t ctl, int flavor, int *attr, u32 cnt) { return KERN_NO_ACCESS; }
kern_return_t clock_alarm_reply(mach_port_t p, int poly, kern_return_t code, int type, u64 time) {
    struct { mach_msg_header_t h; u64 ndr; int code, type; u32 sec; int nsec; } m;
    memset(&m, 0, sizeof m);
    m.h.bits = MSGH_BITS(poly ? poly : MACH_MSG_TYPE_MOVE_SEND_ONCE, 0);
    m.h.size = sizeof m;
    m.h.remote = p;
    m.h.id = 3125107;                /* alarm_reply (clock_reply.defs: subsystem 3125107) */
    m.ndr = 0x0000000000000100ull;
    m.code = code; m.type = type; m.sec = (u32)time; m.nsec = (int)(time >> 32);
    return mach_msg(&m.h, MACH_SEND_MSG, sizeof m, 0, 0, 0, 0);
}
kern_return_t mach_timebase_info_trap(u32 *info) { if (!info) return KERN_INVALID_ARGUMENT; info[0] = 1; info[1] = 1; return KERN_SUCCESS; }   /* ns, como mach_timebase_info */
static u64 g_boot_usec;
static u64 boot_usec(void) {
    if (!g_boot_usec) {
        struct { long s; int us; } tv = {0, 0};
        gettimeofday(&tv, 0);
        u64 now = (u64)tv.s * 1000000ull + (u64)tv.us;
        u64 up = mach_absolute_time() / 1000;
        g_boot_usec = now > up ? now - up : 0;
    }
    return g_boot_usec;
}
u64 mach_boottime_usec(void) { return boot_usec(); }
/* mach_get_times: tempo absoluto, contínuo e de calendário lidos juntos (o mOS não suspende: contínuo = absoluto) */
kern_return_t mach_get_times(u64 *abs, u64 *cont, void *ts) {
    u64 a = mach_absolute_time();
    if (abs) *abs = a;
    if (cont) *cont = a;
    if (ts) {
        u64 us = boot_usec() + a / 1000;
        struct { long s; long ns; } *t = ts;
        t->s = (long)(us / 1000000);
        t->ns = (long)((us % 1000000) * 1000 + a % 1000);
    }
    return KERN_SUCCESS;
}
/* mach_init: o libSystem do mOS inicia as portas especiais no carregamento; aqui só confere e devolve 0 como o original */
int mach_init(void) { (void)mach_task_self(); return 0; }
void _mach_fork_child(void) { lk(); memset(g_srp, 0, sizeof g_srp); memset(g_guards, 0, sizeof g_guards); ulk(); }   /* o filho começa sem special reply ports nem guardas */
mach_port_t task_self_ = TASK_PORT;   /* nome antigo de mach_task_self_ */
int _mach_vsnprintf(char *buf, int len, const char *fmt, __builtin_va_list ap) { return vsnprintf(buf, (size_t)len, fmt, ap); }
int _mach_snprintf(char *buf, int len, const char *fmt, ...) {
    __builtin_va_list ap; __builtin_va_start(ap, fmt);
    int r = vsnprintf(buf, (size_t)len, fmt, ap);
    __builtin_va_end(ap);
    return r;
}
/* mach_error_full_diag: liga o diagnóstico completo do mach_error (só imprime mais detalhe) */
int mach_error_full_diag = 0;

/* descrições das portas especiais (host_special_ports.h / task_special_ports.h / thread_special_ports.h) */
static const char *const host_sp[] = {
    "SECURITY", "HOST", "HOST-PRIV", "IO-MAIN", 0, 0, 0, 0, "DYNAMIC-PAGER", "AUDIT-CONTROL", "USER-NOTIFICATION",
    "AUTOMOUNTD", "LOCKD", "KTRACE-BACKGROUND", "SEATBELT", "KEXTD", "LAUNCHCTL", "UNFREED", "AMFID", "GSSD", "TELEMETRY",
    "ATM-NOTIFICATION", "COALITION", "SYSDIAGNOSE", "XPC-EXCEPTION", "CONTAINERD", "NODE", "RESOURCE-NOTIFY", "CLOSURED",
    "SYSPOLICYD", "FILECOORDINATIOND", "FAIRPLAYD", "IOCOMPRESSIONSTATS", "MEMORY-ERROR", "MANAGEDAPPDISTD",
    "DOUBLEAGENTD", "DISKIMAGESIOD",
};
static const char *const task_sp[] = { 0, "KERNEL", "HOST", "NAME", "BOOTSTRAP", "INSPECT", "READ", 0, 0, "ACCESS", "DEBUG-CONTROL", "RESOURCE-NOTIFY" };
static const char *const thread_sp[] = { 0, "KERNEL", "INSPECT", "READ" };
#define NEL(a) ((int)(sizeof(a) / sizeof((a)[0])))
static const char *sp_desc(const char *const *t, int n, int id) { return id >= 0 && id < n ? t[id] : 0; }
static int sp_for(const char *const *t, int n, const char *name) {
    if (!name) return -1;
    for (int i = 0; i < n; i++) if (t[i] && !strcmp(t[i], name)) return i;
    return -1;
}
const char *mach_host_special_port_description(int id) { return sp_desc(host_sp, NEL(host_sp), id); }
const char *mach_task_special_port_description(int id) { return sp_desc(task_sp, NEL(task_sp), id); }
const char *mach_thread_special_port_description(int id) { return sp_desc(thread_sp, NEL(thread_sp), id); }
int mach_host_special_port_for_id(const char *n) { return sp_for(host_sp, NEL(host_sp), n); }
int mach_task_special_port_for_id(const char *n) { return sp_for(task_sp, NEL(task_sp), n); }
int mach_thread_special_port_for_id(const char *n) { return sp_for(thread_sp, NEL(thread_sp), n); }

/* exc_server_routine: a rotina MIG do subsistema exc (ids 2401..2403); o despacho real é o exc_server já exportado */
int exc_server(mach_msg_header_t *, mach_msg_header_t *);
typedef void (*mig_routine_t)(mach_msg_header_t *, mach_msg_header_t *);
static void exc_route(mach_msg_header_t *in, mach_msg_header_t *out) { exc_server(in, out); }
mig_routine_t exc_server_routine(mach_msg_header_t *in) {
    int id = in ? in->id - 2401 : -1;
    return id >= 0 && id <= 2 ? exc_route : 0;
}

/* macx_* (memória virtual do default pager): sem swap no mOS */
kern_return_t macx_swapon(u64 file, int flags, int size, int prio) { return KERN_NOT_SUPPORTED; }
kern_return_t macx_swapoff(u64 file, int flags) { return KERN_NOT_SUPPORTED; }
kern_return_t macx_triggers(int hi, int lo, int flags, mach_port_t p) { return KERN_NOT_SUPPORTED; }
kern_return_t macx_backing_store_suspend(int s) { return KERN_NOT_SUPPORTED; }
kern_return_t macx_backing_store_recovery(int pid) { return KERN_NOT_SUPPORTED; }
