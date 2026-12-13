/*
 * mOS libSystem — libsystem_sandbox: o resto da SPI do Seatbelt e do "rootless" (SIP).
 *
 * O kernel do mOS não tem política MAC (nem Sandbox.kext, nem SIP). A parte pública fica em darwin.c (sandbox_init,
 * sandbox_check, extensões): ali uma operação é sempre permitida. Este arquivo segue a mesma regra:
 *   - as consultas ("esta operação é permitida?") respondem 0 = permitida, como o sandbox_check do darwin.c;
 *   - o que registraria política no kernel (registrar container, perfil bastion, caminho de container) devolve -1 com
 *     errno ENOTSUP, porque não há quem guarde a regra;
 *   - o rootless responde "volume e caminho sem proteção", que é o estado de um Mac com o SIP desligado.
 * As constantes de flag são bits distintos escolhidos aqui: quem chama só as combina e devolve a estas funções.
 * Não compilado nem rodado nesta onda.
 */
#include "sys.h"

void *calloc(size_t, size_t);
void *malloc(size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
size_t strlen(const char *);
size_t strlcpy(char *, const char *, size_t);
int getpid(void);
int mkdir(const char *, unsigned short);
int open(const char *, int, ...);
int close(int);
long sandbox_extension_consume(const char *token);
int sandbox_extension_release(long handle);
int sandbox_apply(void *profile);

/* ======================================================================== constantes */
const u32 SANDBOX_CHECK_CANONICAL = 0x20000000u;
const u32 SANDBOX_CHECK_NOFOLLOW = 0x10000000u;
const u32 SANDBOX_CHECK_POSIX_READABLE = 0x08000000u;
const u32 SANDBOX_CHECK_POSIX_WRITEABLE = 0x04000000u;
const u32 SANDBOX_CHECK_ALLOW_APPROVAL = 0x02000000u;
const u32 SANDBOX_CHECK_NO_APPROVAL = 0x01000000u;
const u32 SANDBOX_EXTENSION_DEFAULT = 0;
const u32 SANDBOX_EXTENSION_NOFOLLOW = 1u << 1;
const u32 SANDBOX_EXTENSION_PREFIXMATCH = 1u << 2;
const u32 SANDBOX_EXTENSION_CANONICAL = 1u << 3;
const u32 SANDBOX_EXTENSION_NO_REPORT = 1u << 4;
const u32 SANDBOX_EXTENSION_NO_STORAGE_CLASS = 1u << 5;
const u32 SANDBOX_EXTENSION_USER_INTENT = 1u << 6;
const u32 SANDBOX_EXTENSION_NOFOLLOW_ANY = 1u << 7;
const u32 SANDBOX_EXTENSION_MACL_LEARNING = 1u << 8;
const u32 SANDBOX_PROFILE_TYPE_PROCESS = 0;
const u32 SANDBOX_PROFILE_TYPE_PLATFORM = 1;
const u32 SANDBOX_PROFILE_TYPE_GLOBAL_OVERRIDE = 2;
const u32 SANDBOX_PROFILE_TYPE_AUTOBOX = 3;
const u32 SANDBOX_PROFILE_TYPE_BASTION = 4;
const u32 SANDBOX_STORAGE_CLASS_GROUP_ANY = 0xffffffffu;
const u32 SANDBOX_STORAGE_CLASS_PROPERTY_READ_RESTRICTED = 1u << 0;
const u32 SANDBOX_STORAGE_CLASS_PROPERTY_WRITE_RESTRICTED = 1u << 1;
const u32 SANDBOX_STORAGE_CLASS_PROPERTY_REPLACEMENT_RESTRICTED = 1u << 2;
const u32 SANDBOX_STORAGE_CLASS_PROPERTY_ACCEPTS_USER_APPROVAL = 1u << 3;
/* classes de extensão (texto que entra no token "<classe>;<alvo>") */
const char *const APP_SANDBOX_IOKIT_CLIENT = "com.apple.app-sandbox.iokit-client";
const char *const APP_SANDBOX_MACH = "com.apple.app-sandbox.mach";
const char *const IOS_SANDBOX_APPLICATION_GROUP = "com.apple.sandbox.application-group";
const char *const IOS_SANDBOX_CONTAINER = "com.apple.sandbox.container";
/* identificadores-curinga dos registros de bundle/container */
const char *const kSandboxAppBundleAnySigningId = "*";
const char *const kSandboxAppBundlePlatformTeamId = "";
const char *const kSandboxAppContainerAnySigningId = "*";
const char *const kSandboxAppContainerPlatformTeamId = "";
const char *const kSandboxAppDataProtectionAnySigningId = "*";
const char *const kSandboxAppDataProtectionPlatformTeamId = "";

static int sb_enotsup(void) { cx_errno = 45; return -1; }   /* ENOTSUP: o kernel não guarda política */

/* ======================================================================== consultas: tudo permitido */
int sandbox_check_by_reference(void *ref, const char *op, int type, ...) { if (!ref) { cx_errno = CX_EINVAL; return -1; } return 0; }
int sandbox_check_with_attribution(int pid, const char *op, int type, ...) { return 0; }
int sandbox_check_network(int pid, const char *op, int type, ...) { return 0; }
int sandbox_check_process_signal_target(int pid, int target, int sig) { return 0; }
int sandbox_check_self_signal_target(int target, int sig) { return 0; }
int sandbox_check_message_filter_integer(int pid, const char *op, long value) { return 0; }
int sandbox_check_message_filter_string(int pid, const char *op, const char *value) { return 0; }
int sandbox_check_storage_class(const char *path, u32 storage_class) { return 0; }
int sandbox_check_protected_app_container(const char *path) { return 0; }
int sandbox_check_finder_automation_for_path(const char *path) { return 0; }
int sandbox_check_asr_parser(void) { return 0; }
/* sem categoria de aprovação: *out = 0 ("nenhuma") */
int sandbox_check_and_query_approval_category(int pid, const char *op, int type, int *out, ...) { if (out) *out = 0; return 0; }
int sandbox_passthrough_access(const char *path, int mode) { return 0; }
/* "o domínio de preferências pede proteção de integridade?": sem SIP, não */
int sandbox_requests_integrity_protection_for_preference_domain(const char *domain) { return 0; }
/* consulta a um perfil embutido: nenhum perfil é aplicado pelo kernel, então nada a negar */
int sandbox_builtin_query(const char *profile, const char *op, int type, ...) { return 0; }
int sandbox_clear_approval_cache(void) { return 0; }

/* ======================================================================== atributos de check */
typedef struct { u32 magic; u32 no_report; } sb_checkattr_t;
void *sandbox_checkattr_alloc(void) { sb_checkattr_t *a = calloc(1, sizeof *a); if (a) a->magic = 0x53424341u; return a; }
void sandbox_checkattr_free(void *a) { if (a && ((sb_checkattr_t *)a)->magic == 0x53424341u) { ((sb_checkattr_t *)a)->magic = 0; free(a); } }
int sandbox_checkattr_disable_reporting(void *a) {
    if (!a || ((sb_checkattr_t *)a)->magic != 0x53424341u) { cx_errno = CX_EINVAL; return -1; }
    ((sb_checkattr_t *)a)->no_report = 1;
    return 0;
}

/* ======================================================================== referências por audit token */
typedef struct { u32 magic; volatile int refs; int pid; } sb_ref_t;
void *sandbox_reference_retain_by_audit_token(const u32 *tok) {
    if (!tok) { cx_errno = CX_EINVAL; return 0; }
    sb_ref_t *r = calloc(1, sizeof *r);
    if (!r) { cx_errno = CX_ENOMEM; return 0; }
    r->magic = 0x53425246u; r->refs = 1; r->pid = (int)tok[5];   /* val[5] do audit_token_t = pid */
    return r;
}
void sandbox_reference_release(void *ref) {
    sb_ref_t *r = ref;
    if (!r || r->magic != 0x53425246u) return;
    if (__sync_sub_and_fetch(&r->refs, 1) == 0) { r->magic = 0; free(r); }
}

/* ======================================================================== filtros de mensagem */
typedef struct { u32 magic; volatile int refs; } sb_mfilter_t;
void *sandbox_message_filter_retain(void *f) { if (f && ((sb_mfilter_t *)f)->magic == 0x53424d46u) __sync_add_and_fetch(&((sb_mfilter_t *)f)->refs, 1); return f; }
void sandbox_message_filter_release(void *f) {
    sb_mfilter_t *m = f;
    if (m && m->magic == 0x53424d46u && __sync_sub_and_fetch(&m->refs, 1) == 0) { m->magic = 0; free(m); }
}
/* o processo não tem filtro de mensagens instalado: *out = NULL, sucesso */
int sandbox_message_filter_query(int pid, void **out) { if (out) *out = 0; return 0; }

/* ======================================================================== extensões */
static char *sb_tok(const char *cls, const char *what) {
    size_t a = cls ? strlen(cls) : 0, b = what ? strlen(what) : 0;
    char *t = malloc(a + b + 2);
    if (!t) { cx_errno = CX_ENOMEM; return 0; }
    if (a) memcpy(t, cls, a);
    t[a] = ';';
    if (b) memcpy(t + a + 1, what, b);
    t[a + b + 1] = 0;
    return t;
}
char *sandbox_extension_issue_file_to_self(const char *cls, const char *path, u32 flags) { if (!path) { cx_errno = CX_EINVAL; return 0; } return sb_tok(cls, path); }
char *sandbox_extension_issue_file_to_process_by_pid(const char *cls, const char *path, u32 flags, int pid) { if (!path) { cx_errno = CX_EINVAL; return 0; } return sb_tok(cls, path); }
char *sandbox_extension_issue_related_file_to_process(const char *cls, u32 flags, const u32 *tok, const char *path, const char *related) {
    if (!path) { cx_errno = CX_EINVAL; return 0; } return sb_tok(cls, path);
}
char *sandbox_extension_issue_mach_to_process_by_pid(const char *cls, const char *name, u32 flags, int pid) { if (!name) { cx_errno = CX_EINVAL; return 0; } return sb_tok(cls, name); }
char *sandbox_extension_issue_generic_to_process(const char *cls, u32 flags, const u32 *tok) { return sb_tok(cls, ""); }
char *sandbox_extension_issue_generic_to_process_by_pid(const char *cls, u32 flags, int pid) { return sb_tok(cls, ""); }
char *sandbox_extension_issue_iokit_registry_entry_class(const char *cls, const char *entry, u32 flags) { if (!entry) { cx_errno = CX_EINVAL; return 0; } return sb_tok(cls, entry); }
char *sandbox_extension_issue_iokit_registry_entry_class_to_process(const char *cls, const char *entry, u32 flags, const u32 *tok) {
    if (!entry) { cx_errno = CX_EINVAL; return 0; } return sb_tok(cls, entry);
}
char *sandbox_extension_issue_iokit_registry_entry_class_to_process_by_pid(const char *cls, const char *entry, u32 flags, int pid) {
    if (!entry) { cx_errno = CX_EINVAL; return 0; } return sb_tok(cls, entry);
}
int sandbox_issue_mach_extension(const char *name, char **token) {
    if (!name || !token) { cx_errno = CX_EINVAL; return -1; }
    *token = sb_tok(APP_SANDBOX_MACH, name);
    return *token ? 0 : -1;
}
long sandbox_consume_extension(const char *path, const char *token) { return sandbox_extension_consume(token); }
long sandbox_consume_fs_extension(const char *token, char **path) {
    if (path) *path = 0;
    long h = sandbox_extension_consume(token);
    if (h > 0 && path && token) {                     /* devolve o alvo do token ("<classe>;<alvo>") */
        const char *s = token;
        while (*s && *s != ';') s++;
        if (*s == ';') { size_t n = strlen(s + 1); char *p = malloc(n + 1); if (p) { memcpy(p, s + 1, n + 1); *path = p; } }
    }
    return h;
}
long sandbox_consume_mach_extension(const char *token, char **name) { return sandbox_consume_fs_extension(token, name); }
int sandbox_release_fs_extension(long handle) { return sandbox_extension_release(handle); }
int sandbox_extension_release_and_detect_last_reference(long handle, int *last) {
    int r = sandbox_extension_release(handle);
    if (last) *last = r == 0;                         /* cada consume dá um handle próprio: o release é o último */
    return r;
}
int sandbox_extension_update_file_by_fileid(long handle, u32 fsid, u64 fileid) { if (handle <= 0) { cx_errno = CX_EINVAL; return -1; } return 0; }

/* ======================================================================== perfis e containers */
/* mesmo layout do sb_spawnattrs_t de darwin.c */
typedef struct { char profile[128]; char container[128]; u32 flags; } sb_spawnattrs_t;
const char *sandbox_spawnattrs_getprofilename(const void *a) { return a && ((const sb_spawnattrs_t *)a)->profile[0] ? ((const sb_spawnattrs_t *)a)->profile : 0; }
const char *sandbox_spawnattrs_getcontainer(const void *a) { return a && ((const sb_spawnattrs_t *)a)->container[0] ? ((const sb_spawnattrs_t *)a)->container : 0; }
/* o mOS não cria container nem guarda o nome do perfil do processo: ESRCH, como sandbox_container_path_for_pid */
int sandbox_proc_getcontainer(int pid, char *buf, size_t size) { if (buf && size) buf[0] = 0; cx_errno = CX_ESRCH; return -1; }
int sandbox_proc_getprofilename(int pid, char *buf, size_t size) { if (buf && size) buf[0] = 0; cx_errno = CX_ESRCH; return -1; }
int _sandbox_in_a_container(void) { return 0; }
/* bytecode compilado: o kernel não executa perfis; registra a aplicação como sandbox_apply */
int sandbox_apply_bytecode(const void *data, size_t size) {
    if (!data || !size) { cx_errno = CX_EINVAL; return -1; }
    return sandbox_apply(0);
}
int sandbox_init_from_pid(int pid, u64 flags, char **err) {
    if (err) *err = 0;
    if (pid == getpid()) return sandbox_apply(0);
    return sb_enotsup();                              /* herdar o perfil de outro processo pede o kernel */
}
/* aviso ao libxpc de que o processo entrou no sandbox: nada a reiniciar no mOS */
void _sandbox_enter_notify_libxpc(void) {}

/* flags de estado (por processo, só aqui) */
static volatile u64 sb_state_flags, sb_local_flags;
int sandbox_enable_state_flag(const char *name, const u32 *tok) {
    if (!name) { cx_errno = CX_EINVAL; return -1; }
    u64 h = 1469598103934665603ull;
    for (const char *s = name; *s; s++) h = (h ^ (u8)*s) * 1099511628211ull;
    __sync_fetch_and_or(&sb_state_flags, 1ull << (h & 63));
    return 0;
}
int sandbox_enable_local_state_flag(const char *name) {
    if (!name) { cx_errno = CX_EINVAL; return -1; }
    u64 h = 1469598103934665603ull;
    for (const char *s = name; *s; s++) h = (h ^ (u8)*s) * 1099511628211ull;
    __sync_fetch_and_or(&sb_local_flags, 1ull << (h & 63));
    return 0;
}
int sandbox_enable_root_translation(void) { return sb_enotsup(); }

/* registros de política no kernel: não há onde guardá-los */
#define SB_REG(n) int n(void) { return sb_enotsup(); }
SB_REG(sandbox_register_app_bundle)
SB_REG(sandbox_register_app_bundle_exception)
SB_REG(sandbox_register_app_bundle_package_exception)
SB_REG(sandbox_register_app_container)
SB_REG(sandbox_register_app_container_exception)
SB_REG(sandbox_register_app_container_package_exception)
SB_REG(sandbox_register_app_data_protection)
SB_REG(sandbox_register_app_data_protection_exception)
SB_REG(sandbox_register_app_data_protection_package_exception)
SB_REG(sandbox_register_bastion_profile)
SB_REG(sandbox_register_disk_image_backing_store)
SB_REG(sandbox_register_sync_root)
SB_REG(sandbox_unregister_app_bundle)
SB_REG(sandbox_unregister_app_container)
SB_REG(sandbox_unregister_bastion_profile)
SB_REG(sandbox_unregister_disk_image_backing_store)
SB_REG(sandbox_set_container_path_for_application_group)
SB_REG(sandbox_set_container_path_for_application_group_with_persona)
SB_REG(sandbox_set_container_path_for_audit_token)
SB_REG(sandbox_set_container_path_for_signing_id)
SB_REG(sandbox_set_container_path_for_signing_id_with_persona)

/* ======================================================================== rootless (SIP desligado) */
/* rootless_check_*: 0 = protegido, 1 = sem proteção, -1 = erro. Sem SIP, nada é protegido. */
static int rl_path(const char *p) { if (!p) { cx_errno = CX_EINVAL; return -1; } return 1; }
int rootless_check_trusted(const char *path) { return rl_path(path); }
int rootless_check_trusted_class(const char *path, const char *cls) { return rl_path(path); }
int rootless_check_trusted_fd(int fd) { if (fd < 0) { cx_errno = CX_EBADF; return -1; } return 1; }
int rootless_check_restricted_flag(const char *path) { return rl_path(path); }
int rootless_check_datavault_flag(const char *path, const char *cls) { return rl_path(path); }
int rootless_restricted_environment(void) { return 0; }
int rootless_protected_volume(const char *path) { return path ? 0 : (cx_errno = CX_EINVAL, -1); }
int rootless_protected_volume_fd(int fd) { return fd >= 0 ? 0 : (cx_errno = CX_EBADF, -1); }
int rootless_allows_task_for_pid(int pid) { return 1; }
int rootless_trusted_by_self_token(void) { return 0; }
int rootless_verify_trusted_by_self_token(void) { return 0; }
/* marcar um caminho como restrito/datavault pede a flag do kernel (SF_RESTRICTED): ENOTSUP */
int rootless_convert_to_datavault(const char *path, const char *cls) { return path ? sb_enotsup() : (cx_errno = CX_EINVAL, -1); }
int rootless_remove_datavault_in_favor_of_static_storage_class(const char *path, const char *cls) { return path ? sb_enotsup() : (cx_errno = CX_EINVAL, -1); }
int rootless_remove_restricted_in_favor_of_static_storage_class(const char *path, const char *cls) { return path ? sb_enotsup() : (cx_errno = CX_EINVAL, -1); }
int rootless_register_trusted_storage_class(const char *cls, const char *path) { return sb_enotsup(); }
/* criar o diretório funciona; a proteção que o macOS aplicaria por cima não existe aqui */
int rootless_mkdir_restricted(const char *path, unsigned short mode) { return path ? mkdir(path, mode) : (cx_errno = CX_EINVAL, -1); }
int rootless_mkdir_nounlink(const char *path, unsigned short mode) { return path ? mkdir(path, mode) : (cx_errno = CX_EINVAL, -1); }
int rootless_mkdir_datavault(const char *path, unsigned short mode, const char *cls) { return path ? mkdir(path, mode) : (cx_errno = CX_EINVAL, -1); }
/* manifesto de caminhos protegidos: sem SIP não há manifesto a aplicar */
void *rootless_manifest_parse(const char *path) { cx_errno = 45; return 0; }
void rootless_manifest_free(void *m) { free(m); }
int rootless_apply(const char *root) { return sb_enotsup(); }
int rootless_apply_relative(const char *root, const char *rel) { return sb_enotsup(); }
int rootless_apply_internal(void *manifest, const char *root) { return sb_enotsup(); }
int rootless_preflight(const char *root) { return 0; }
int rootless_suspend(int suspend) { return 0; }

/* Stubs de SPI privado sem cabeçalho público (assinaturas não conferidas): devolvem 0 sem escrever nos argumentos.
 * 0 é "permitido" para o sandbox_check_bulk (tudo é permitido no mOS, darwin.c), "nada a soltar" para o
 * sandbox_extension_reap e "sem container esperado" para o sandbox_get_container_expected (o mOS não muda o HOME). */
int sandbox_check_bulk(void) { return 0; }
int sandbox_extension_reap(void) { return 0; }
int sandbox_get_container_expected(void) { return 0; }
