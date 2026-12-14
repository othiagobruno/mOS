/*
 * mOS libSystem — libbsm (OpenBSM do macOS): tipos com o layout dos headers do SDK (bsm/audit.h, bsm/libbsm.h,
 * bsm/audit_record.h, bsm/audit_session.h) e o que bsm_onda14.c (tokens e registros), bsm_onda14_cfg.c (arquivos de
 * configuração, auditon, sessões) e bsm_onda14_print.c (impressão de tokens) dividem entre si.
 * O header não inclui nada do libSystem: o mesmo fonte compila no host para a comparação byte a byte com o libbsm do Mac.
 */
#ifndef BSM_ONDA14_H
#define BSM_ONDA14_H
#include <stdarg.h>

typedef unsigned char bu8;
typedef unsigned short bu16;
typedef unsigned int bu32;
typedef unsigned long long bu64;
typedef unsigned long bsize;
typedef long bssize;
typedef int bdev_t;
typedef bu32 au_id_t;
typedef int au_asid_t;
typedef bu16 au_event_t;
typedef bu16 au_emod_t;
typedef bu32 au_class_t;
typedef bu64 au_asflgs_t __attribute__((aligned(8)));
typedef bu8 au_ctlmode_t;
typedef struct BFILE BFILE;

/* ---- bsm/audit.h */
#define AUDIT_RECORD_MAGIC 0x828a0f1b
#define MAX_AUDIT_RECORDS 20
#define MAXAUDITDATA (0x8000 - 1)
#define AUC_UNSET 0
#define AUC_AUDITING 1
#define AUC_NOAUDIT 2
#define AUC_DISABLED -1
#define AU_IPv4 4
#define AU_IPv6 16
#define A_GETKMASK 4
#define A_SETKMASK 5
#define A_GETCWD 8
#define A_GETCAR 9
#define A_GETSTAT 12
#define A_SETSTAT 13
#define A_GETCLASS 22
#define A_SETCLASS 23
#define A_GETPINFO 24
#define A_SETPMASK 25
#define A_SETFSIZE 26
#define A_GETFSIZE 27
#define A_GETPINFO_ADDR 28
#define A_GETKAUDIT 29
#define A_SETKAUDIT 30
#define A_SENDTRIGGER 31
#define A_GETSINFO_ADDR 32
#define A_GETPOLICY 33
#define A_SETPOLICY 34
#define A_GETQCTRL 35
#define A_SETQCTRL 36
#define A_GETCOND 37
#define A_SETCOND 38
#define A_GETSFLAGS 39
#define A_SETSFLAGS 40
#define A_GETCTLMODE 41
#define A_SETCTLMODE 42
#define A_GETEXPAFTER 43
#define A_SETEXPAFTER 44
#define AUDIT_TRIGGER_MIN 1
#define AUDIT_TRIGGER_MAX 8

typedef struct { bdev_t port; bu32 machine; } au_tid_t;
typedef struct { bdev_t at_port; bu32 at_type; bu32 at_addr[4]; } au_tid_addr_t;
typedef struct { unsigned int am_success, am_failure; } au_mask_t;
typedef struct { au_id_t ai_auid; au_mask_t ai_mask; au_tid_t ai_termid; au_asid_t ai_asid; } auditinfo_t;
typedef struct {
    au_id_t ai_auid; au_mask_t ai_mask; au_tid_addr_t ai_termid; au_asid_t ai_asid; au_asflgs_t ai_flags;
} auditinfo_addr_t;
typedef struct { int ap_pid; au_id_t ap_auid; au_mask_t ap_mask; au_tid_t ap_termid; au_asid_t ap_asid; } auditpinfo_t;
typedef struct {
    int ap_pid; au_id_t ap_auid; au_mask_t ap_mask; au_tid_addr_t ap_termid; au_asid_t ap_asid; au_asflgs_t ap_flags;
} auditpinfo_addr_t;
typedef struct { long age; bsize size; bu8 op_type; } au_expire_after_t;
typedef struct { int aq_hiwater, aq_lowater, aq_bufsz, aq_delay, aq_minfree; } au_qctrl_t;
typedef struct {
    unsigned int as_version, as_numevent;
    int as_generated, as_nonattrib, as_kernel, as_audit, as_auditctl, as_enqueue, as_written, as_wblocked,
        as_rblocked, as_dropped, as_totalsize;
    unsigned int as_memused;
} au_stat_t;
typedef struct { bu64 af_filesz, af_currsz; } au_fstat_t;
typedef struct { au_event_t ec_number; au_class_t ec_class; } au_evclass_map_t;

/* token_t é opaco no SDK (struct au_token): bytes do token já codificados e o encadeamento do registro */
typedef struct au_token { bu8 *t_data; bsize len; struct au_token *next; } token_t;

/* ---- bsm/audit_record.h */
#define AUT_INVALID 0x00
#define AUT_OTHER_FILE32 0x11
#define AUT_OHEADER 0x12
#define AUT_TRAILER 0x13
#define AUT_HEADER32 0x14
#define AUT_HEADER32_EX 0x15
#define AUT_DATA 0x21
#define AUT_IPC 0x22
#define AUT_PATH 0x23
#define AUT_SUBJECT32 0x24
#define AUT_XATPATH 0x25
#define AUT_PROCESS32 0x26
#define AUT_RETURN32 0x27
#define AUT_TEXT 0x28
#define AUT_OPAQUE 0x29
#define AUT_IN_ADDR 0x2a
#define AUT_IP 0x2b
#define AUT_IPORT 0x2c
#define AUT_ARG32 0x2d
#define AUT_SOCKET 0x2e
#define AUT_SEQ 0x2f
#define AUT_ACL 0x30
#define AUT_ATTR 0x31
#define AUT_IPC_PERM 0x32
#define AUT_LABEL 0x33
#define AUT_GROUPS 0x34
#define AUT_ACE 0x35
#define AUT_PRIV 0x38
#define AUT_UPRIV 0x39
#define AUT_LIAISON 0x3a
#define AUT_NEWGROUPS 0x3b
#define AUT_EXEC_ARGS 0x3c
#define AUT_EXEC_ENV 0x3d
#define AUT_ATTR32 0x3e
#define AUT_UNAUTH 0x3f
#define AUT_CMD 0x51
#define AUT_EXIT 0x52
#define AUT_ZONENAME 0x60
#define AUT_HOST 0x70
#define AUT_ARG64 0x71
#define AUT_RETURN64 0x72
#define AUT_ATTR64 0x73
#define AUT_HEADER64 0x74
#define AUT_SUBJECT64 0x75
#define AUT_PROCESS64 0x77
#define AUT_OTHER_FILE64 0x78
#define AUT_HEADER64_EX 0x79
#define AUT_SUBJECT32_EX 0x7a
#define AUT_PROCESS32_EX 0x7b
#define AUT_SUBJECT64_EX 0x7c
#define AUT_PROCESS64_EX 0x7d
#define AUT_IN_ADDR_EX 0x7e
#define AUT_SOCKET_EX 0x7f
#define AUT_SOCKINET32 0x80
#define AUT_SOCKINET128 0x81
#define AUT_SOCKUNIX 0x82
#define AUT_IDENTITY 0xed
#define AUT_KRB5_PRINCIPAL 0xee
#define AUT_CERT_HASH 0xef
#define AUP_BINARY 0
#define AUP_OCTAL 1
#define AUP_DECIMAL 2
#define AUP_HEX 3
#define AUP_STRING 4
#define AUR_BYTE 0
#define AUR_SHORT 1
#define AUR_INT32 2
#define AUR_INT64 3
#define AUDIT_MAX_GROUPS 16
#define AUDIT_HEADER_VERSION_OPENBSM 11
#define AUT_TRAILER_MAGIC 0xb105
#define PAD_NOTATTR 0x4000
#define PAD_FAILURE 0x8000

/* ---- bsm/libbsm.h */
#define AUDIT_MAX_ARGS 128
#define AUDIT_MAX_ENV 128
#define AUDIT_MAX_CERT_HASH 32
#define AUDIT_MAX_KRB5_PRINCIPAL 32
#define AU_PRS_USECACHE 0
#define AU_PRS_REREAD 1
#define AU_PRS_SUCCESS 1
#define AU_PRS_FAILURE 2
#define AU_PRS_BOTH 3
#define AUDIT_EVENT_FILE "/etc/security/audit_event"
#define AUDIT_CLASS_FILE "/etc/security/audit_class"
#define AUDIT_CONTROL_FILE "/etc/security/audit_control"
#define AUDIT_USER_FILE "/etc/security/audit_user"
#define AU_CLASS_NAME_MAX 8
#define AU_CLASS_DESC_MAX 72
#define AU_EVENT_NAME_MAX 30
#define AU_EVENT_DESC_MAX 50
#define AU_USER_NAME_MAX 50
#define AU_LINE_MAX 256
#define MAX_AUDITSTRING_LEN 256
#define AU_TO_NO_WRITE 0
#define AU_TO_WRITE 1
#define AU_OFLAG_NONE 0x0000
#define AU_OFLAG_RAW 0x0001
#define AU_OFLAG_SHORT 0x0002
#define AU_OFLAG_XML 0x0004
#define AU_OFLAG_NORESOLVE 0x0008

struct au_event_ent { au_event_t ae_number; char *ae_name; char *ae_desc; au_class_t ae_class; };
struct au_class_ent { char *ac_name; au_class_t ac_class; char *ac_desc; };
struct au_user_ent { char *au_name; au_mask_t au_always; au_mask_t au_never; };

typedef struct { bu32 port, addr; } au_tid32_t;
typedef struct { bu64 port; bu32 addr; } au_tid64_t;
typedef struct { bu32 port, type, addr[4]; } au_tidaddr32_t;
typedef struct { bu64 port; bu32 type, addr[4]; } au_tidaddr64_t;
typedef struct { bu8 no; bu32 val; bu16 len; char *text; } au_arg32_t;
typedef struct { bu8 no; bu64 val; bu16 len; char *text; } au_arg64_t;
typedef struct { bu8 howtopr, bu, uc; bu8 *data; } au_arb_t;
typedef struct { bu32 mode, uid, gid, fsid; bu64 nid; bu32 dev; } au_attr32_t;
typedef struct { bu32 mode, uid, gid, fsid; bu64 nid; bu64 dev; } au_attr64_t;
typedef struct { bu32 count; char *text[AUDIT_MAX_ARGS]; } au_execarg_t;
typedef struct { bu32 count; char *text[AUDIT_MAX_ENV]; } au_execenv_t;
typedef struct { bu32 count; char *text[AUDIT_MAX_CERT_HASH]; } au_cert_hash_t;
typedef struct { bu32 count; char *text[AUDIT_MAX_KRB5_PRINCIPAL]; } au_krb5_principal_t;
typedef struct { bu32 status, ret; } au_exit_t;
typedef struct { bu32 s, ms; bu16 len; char *name; } au_file_t;
typedef struct { bu16 no; bu32 list[AUDIT_MAX_GROUPS]; } au_groups_t;
typedef struct { bu32 size; bu8 version; bu16 e_type, e_mod; bu32 s, ms; } au_header32_t;
typedef struct { bu32 size; bu8 version; bu16 e_type, e_mod; bu32 ad_type, addr[4]; bu32 s, ms; } au_header32_ex_t;
typedef struct { bu32 size; bu8 version; bu16 e_type, e_mod; bu64 s, ms; } au_header64_t;
typedef struct { bu32 size; bu8 version; bu16 e_type, e_mod; bu32 ad_type, addr[4]; bu64 s, ms; } au_header64_ex_t;
typedef struct { bu32 addr; } au_inaddr_t;
typedef struct { bu32 type, addr[4]; } au_inaddr_ex_t;
typedef struct { bu8 version, tos; bu16 len, id, offset; bu8 ttl, prot; bu16 chksm; bu32 src, dest; } au_ip_t;
typedef struct { bu8 type; bu32 id; } au_ipc_t;
typedef struct { bu32 uid, gid, puid, pgid, mode, seq, key; } au_ipcperm_t;
typedef struct { bu16 port; } au_iport_t;
typedef struct { bu16 size; char *data; } au_opaque_t;
typedef struct { bu16 len; char *path; } au_path_t;
typedef struct { bu32 auid, euid, egid, ruid, rgid, pid, sid; au_tid32_t tid; } au_proc32_t;
typedef struct { bu32 auid, euid, egid, ruid, rgid, pid, sid; au_tid64_t tid; } au_proc64_t;
typedef struct { bu32 auid, euid, egid, ruid, rgid, pid, sid; au_tidaddr32_t tid; } au_proc32ex_t;
typedef struct { bu32 auid, euid, egid, ruid, rgid, pid, sid; au_tidaddr64_t tid; } au_proc64ex_t;
typedef struct { bu8 status; bu32 ret; } au_ret32_t;
typedef struct { bu8 err; bu64 val; } au_ret64_t;
typedef struct { bu32 seqno; } au_seq_t;
typedef struct { bu16 type, l_port; bu32 l_addr; bu16 r_port; bu32 r_addr; } au_socket_t;
typedef struct { bu16 domain, type, atype, l_port; bu32 l_addr[4]; bu32 r_port; bu32 r_addr[4]; } au_socket_ex32_t;
typedef struct { bu16 family, port; bu32 addr[4]; } au_socketinet_ex32_t;
typedef struct { bu16 family, port; bu32 addr; } au_socketinet32_t;
typedef struct { bu16 family; char path[104]; } au_socketunix_t;
typedef au_proc32_t au_subject32_t;
typedef au_proc64_t au_subject64_t;
typedef au_proc32ex_t au_subject32ex_t;
typedef au_proc64ex_t au_subject64ex_t;
typedef struct { bu16 len; char *text; } au_text_t;
typedef struct { bu16 len; char *zonename; } au_zonename_t;
typedef struct { bu32 ident; bu16 filter, flags; bu32 fflags, data; } au_kevent_t;
typedef struct { bu16 length; char *data; } au_invalid_t;
typedef struct {
    bu32 signer_type; bu16 signing_id_len; char *signing_id; bu8 signing_id_truncated;
    bu16 team_id_len; char *team_id; bu8 team_id_truncated; bu16 cdhash_len; bu8 *cdhash;
} au_identity_t;
typedef struct { bu16 magic; bu32 count; } au_trailer_t;

typedef struct tokenstr {
    bu8 id;
    bu8 *data;
    bsize len;
    union {
        au_arg32_t arg32; au_arg64_t arg64; au_arb_t arb; au_attr32_t attr32; au_attr64_t attr64;
        au_execarg_t execarg; au_execenv_t execenv; au_exit_t exit; au_file_t file; au_groups_t grps;
        au_header32_t hdr32; au_header32_ex_t hdr32_ex; au_header64_t hdr64; au_header64_ex_t hdr64_ex;
        au_inaddr_t inaddr; au_inaddr_ex_t inaddr_ex; au_ip_t ip; au_ipc_t ipc; au_ipcperm_t ipcperm;
        au_iport_t iport; au_opaque_t opaque; au_path_t path; au_proc32_t proc32; au_proc32ex_t proc32_ex;
        au_proc64_t proc64; au_proc64ex_t proc64_ex; au_ret32_t ret32; au_ret64_t ret64; au_seq_t seq;
        au_socket_t socket; au_socket_ex32_t socket_ex32; au_socketinet_ex32_t sockinet_ex32;
        au_socketunix_t sockunix; au_subject32_t subj32; au_subject32ex_t subj32_ex; au_subject64_t subj64;
        au_subject64ex_t subj64_ex; au_text_t text; au_kevent_t kevent; au_invalid_t invalid;
        au_trailer_t trail; au_zonename_t zonename; au_cert_hash_t cert_hash;
        au_krb5_principal_t krb5_principal; au_identity_t identity;
    } tt;
} tokenstr_t;

/* bsm/audit_session.h */
typedef struct au_sdev_handle { BFILE *ash_fp; bu8 *ash_buf; int ash_reclen; int ash_bytesread; } au_sdev_handle_t;

/* kAU* do libbsm.h */
enum {
    kAUNoErr = 0, kAUBadParamErr = -66049, kAUStatErr, kAUSysctlErr, kAUOpenErr, kAUMakeSubjectTokErr,
    kAUWriteSubjectTokErr, kAUWriteCallerTokErr, kAUMakeReturnTokErr, kAUWriteReturnTokErr, kAUCloseErr,
    kAUMakeTextTokErr, kAULastErr
};

/* errno do macOS usados aqui */
#define B_EPERM 1
#define B_ENOENT 2
#define B_EBADF 9
#define B_ENOMEM 12
#define B_EFAULT 14
#define B_EINVAL 22
#define B_ERANGE 34
#define B_EAGAIN 35
#define B_ENOSYS 78
#define B_EAFNOSUPPORT 47

/* o que o libSystem já tem (libc/stdio/syscalls) */
void *malloc(bsize n);
void *calloc(bsize n, bsize s);
void *realloc(void *p, bsize n);
void free(void *p);
void *memcpy(void *d, const void *s, bsize n);
void *memset(void *d, int c, bsize n);
int memcmp(const void *a, const void *b, bsize n);
bsize strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, bsize n);
int strcasecmp(const char *a, const char *b);
char *strchr(const char *s, int c);
char *strdup(const char *s);
bsize strlcpy(char *d, const char *s, bsize n);
bsize strlcat(char *d, const char *s, bsize n);
unsigned long strtoul(const char *s, char **end, int base);
long strtol(const char *s, char **end, int base);
char *strerror(int e);
int snprintf(char *b, bsize n, const char *fmt, ...);
int vsnprintf(char *b, bsize n, const char *fmt, va_list ap);
int *__error(void);
BFILE *fopen(const char *path, const char *mode);
int fclose(BFILE *f);
char *fgets(char *s, int n, BFILE *f);
bsize fread(void *p, bsize sz, bsize n, BFILE *f);
int fprintf(BFILE *f, const char *fmt, ...);
int fputs(const char *s, BFILE *f);
int fputc(int c, BFILE *f);
void rewind(BFILE *f);
int fileno(BFILE *f);
int audit(const void *record, int len);
int auditon(int cmd, void *data, int len);
int getaudit_addr(auditinfo_addr_t *aia, int len);
int pthread_mutex_lock(void *m);
int pthread_mutex_unlock(void *m);
#define BERRNO (*__error())
/* PTHREAD_MUTEX_INITIALIZER do macOS: assinatura 0x32AAABA7 e 56 bytes zerados */
typedef struct { long sig; char opaque[56]; } bsm_mutex_t;
#define BSM_MUTEX_INIT {0x32AAABA7, {0}}

/* compartilhado entre os arquivos */
struct bsm_par { int local; int bsm; };
token_t *bsm_tok_new(bu8 id, bsize len, bu8 **p);
bu8 *bsm_put8(bu8 *p, bu8 v);
bu8 *bsm_put16(bu8 *p, bu16 v);
bu8 *bsm_put32(bu8 *p, bu32 v);
bu8 *bsm_put64(bu8 *p, bu64 v);
bu8 *bsm_putmem(bu8 *p, const void *s, bsize n);
const char *bsm_policy_name(int bit);
int au_fetch_tok(tokenstr_t *tok, bu8 *buf, int len);
const char *au_strerror(bu8 bsm_error);
int au_bsm_to_errno(bu8 bsm_error, int *errorp);
int au_bsm_to_domain(bu16 bsm_domain, int *local);
int au_bsm_to_socket_type(bu16 bsm_type, int *local);
struct au_event_ent *getauevnum(au_event_t n);
struct au_event_ent *getauevnum_r(struct au_event_ent *e, au_event_t n);
struct au_class_ent *getauclassnum_r(struct au_class_ent *c, au_class_t n);
#endif
