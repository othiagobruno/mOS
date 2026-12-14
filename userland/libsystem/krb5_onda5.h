/*
 * mOS libSystem — Kerberos.framework (API do MIT krb5 1.x, CCAPI, KerberosLogin, profile, com_err): tipos com o layout
 * dos headers do SDK (Kerberos/krb5.h, Kerberos/CredentialsCache*.h, Kerberos/profile.h, Kerberos/com_err.h) e o que
 * krb5_onda5.c, krb5_onda5_cc.c e gss_onda5.c dividem entre si.
 */
#ifndef KRB5_ONDA5_H
#define KRB5_ONDA5_H
#include "sys.h"
#include "libc.h"
#include <stdarg.h>

typedef i32 krb5_int32;
typedef u32 krb5_ui_4;
typedef i32 krb5_error_code;
typedef i32 krb5_magic;
typedef i32 krb5_timestamp;
typedef i32 krb5_deltat;
typedef i32 krb5_enctype;
typedef i32 krb5_cksumtype;
typedef i32 krb5_flags;
typedef i32 krb5_addrtype;
typedef i32 krb5_authdatatype;
typedef i32 krb5_preauthtype;
typedef u32 krb5_kvno;
typedef i32 krb5_keyusage;
typedef u8 krb5_octet;
typedef u32 krb5_boolean;
typedef void *krb5_pointer;
typedef const void *krb5_const_pointer;

typedef struct { krb5_magic magic; unsigned int length; char *data; } krb5_data;
typedef struct { krb5_magic magic; krb5_addrtype addrtype; unsigned int length; krb5_octet *contents; } krb5_address;
typedef struct { krb5_magic magic; krb5_enctype enctype; unsigned int length; krb5_octet *contents; } krb5_keyblock;
typedef struct { krb5_magic magic; krb5_enctype crypto_entry; krb5_keyblock *key; } krb5_encrypt_block;
typedef struct { krb5_magic magic; krb5_cksumtype checksum_type; unsigned int length; krb5_octet *contents; } krb5_checksum;
typedef struct { krb5_magic magic; krb5_enctype enctype; krb5_kvno kvno; krb5_data ciphertext; } krb5_enc_data;
typedef struct { krb5_timestamp authtime, starttime, endtime, renew_till; } krb5_ticket_times;
typedef struct { krb5_magic magic; krb5_authdatatype ad_type; unsigned int length; krb5_octet *contents; } krb5_authdata;
typedef struct { krb5_magic magic; krb5_octet tr_type; krb5_data tr_contents; } krb5_transited;

typedef struct krb5_principal_data {
    krb5_magic magic;
    krb5_data realm;
    krb5_data *data;
    krb5_int32 length;
    krb5_int32 type;
} krb5_principal_data;
typedef krb5_principal_data *krb5_principal;
typedef const krb5_principal_data *krb5_const_principal;

typedef struct {
    krb5_magic magic; krb5_flags flags; krb5_keyblock *session; krb5_principal client; krb5_transited transited;
    krb5_ticket_times times; krb5_address **caddrs; krb5_authdata **authorization_data;
} krb5_enc_tkt_part;
typedef struct { krb5_magic magic; krb5_principal server; krb5_enc_data enc_part; krb5_enc_tkt_part *enc_part2; } krb5_ticket;
typedef struct {
    krb5_magic magic; krb5_principal client; krb5_checksum *checksum; krb5_int32 cusec; krb5_timestamp ctime;
    krb5_keyblock *subkey; krb5_ui_4 seq_number; krb5_authdata **authorization_data;
} krb5_authenticator;
typedef struct {
    krb5_magic magic; krb5_principal client, server; krb5_keyblock keyblock; krb5_ticket_times times;
    krb5_boolean is_skey; krb5_flags ticket_flags; krb5_address **addresses; krb5_data ticket, second_ticket;
    krb5_authdata **authdata;
} krb5_creds;
typedef struct {
    krb5_magic magic; krb5_timestamp ctime; krb5_int32 cusec, susec; krb5_timestamp stime; krb5_ui_4 error;
    krb5_principal client, server; krb5_data text, e_data;
} krb5_error;
typedef struct { krb5_magic magic; krb5_timestamp ctime; krb5_int32 cusec; krb5_keyblock *subkey; krb5_ui_4 seq_number; } krb5_ap_rep_enc_part;
typedef struct { krb5_magic magic; krb5_principal principal; krb5_timestamp timestamp; krb5_kvno vno; krb5_keyblock key; } krb5_keytab_entry;
typedef struct {
    krb5_flags flags; krb5_deltat tkt_life, renew_life; int forwardable, proxiable; krb5_enctype *etype_list;
    int etype_list_length; krb5_address **address_list; krb5_preauthtype *preauth_list; int preauth_list_length;
    krb5_data *salt;
} krb5_get_init_creds_opt;
typedef struct { krb5_flags flags; int ap_req_nofail; } krb5_verify_init_creds_opt;
typedef struct { char *prompt; int hidden; krb5_data *reply; } krb5_prompt;
typedef struct { krb5_timestamp timestamp; krb5_int32 usec; krb5_ui_4 seq; } krb5_replay_data;

/* ---- profile */
typedef struct k5_prof *profile_t;

/* ---- contexto (opaco nos headers) */
typedef struct _krb5_context {
    krb5_magic magic;
    profile_t profile;
    char *default_realm;
    krb5_int32 time_offset, usec_offset;
    int os_flags;                                   /* 1 = deslocamento de relógio válido */
    krb5_enctype *tgs_etypes;
    int secure;
    char *err_msg;
    krb5_error_code err_code;
    char *ccname;                                   /* krb5_cc_set_default_name */
} *krb5_context;

/* erros usados por mais de um arquivo */
#define KRB5KRB_AP_ERR_BAD_INTEGRITY (-1765328353)
#define KRB5KRB_AP_ERR_MODIFIED (-1765328343)
#define KRB5KDC_ERR_C_PRINCIPAL_UNKNOWN (-1765328378)
#define KRB5_LIBOS_BADPWDMATCH (-1765328253)
#define KRB5_LIBOS_PWDINTR (-1765328252)
#define KRB5_PARSE_ILLCHAR (-1765328251)
#define KRB5_PARSE_MALFORMED (-1765328250)
#define KRB5_CONFIG_CANTOPEN (-1765328249)
#define KRB5_CONFIG_BADFORMAT (-1765328248)
#define KRB5_CONFIG_NOTENUFSPACE (-1765328247)
#define KRB5_BADMSGTYPE (-1765328246)
#define KRB5_CC_BADNAME (-1765328245)
#define KRB5_CC_UNKNOWN_TYPE (-1765328244)
#define KRB5_CC_NOTFOUND (-1765328243)
#define KRB5_CC_END (-1765328242)
#define KRB5_NO_TKT_SUPPLIED (-1765328241)
#define KRB5_PRINC_NOMATCH (-1765328237)
#define KRB5_PROG_ETYPE_NOSUPP (-1765328234)
#define KRB5_PROG_KEYTYPE_NOSUPP (-1765328233)
#define KRB5_WRONG_ETYPE (-1765328232)
#define KRB5_PROG_SUMTYPE_NOSUPP (-1765328231)
#define KRB5_REALM_UNKNOWN (-1765328230)
#define KRB5_KDC_UNREACH (-1765328228)
#define KRB5_NO_LOCALNAME (-1765328227)
#define KRB5_LNAME_NOTRANS (-1765328208)
#define KRB5_CRYPTO_INTERNAL (-1765328206)
#define KRB5_KT_BADNAME (-1765328205)
#define KRB5_KT_UNKNOWN_TYPE (-1765328204)
#define KRB5_KT_NOTFOUND (-1765328203)
#define KRB5_KT_END (-1765328202)
#define KRB5_KT_NOWRITE (-1765328201)
#define KRB5_KT_IOERR (-1765328200)
#define KRB5_NO_TKT_IN_RLM (-1765328199)
#define KRB5_BAD_ENCTYPE (-1765328196)
#define KRB5_BAD_KEYSIZE (-1765328195)
#define KRB5_BAD_MSIZE (-1765328194)
#define KRB5_CC_TYPE_EXISTS (-1765328193)
#define KRB5_CC_IO (-1765328191)
#define KRB5_CC_NOMEM (-1765328186)
#define KRB5_CC_FORMAT (-1765328185)
#define KRB5_CC_NOT_KTYPE (-1765328184)
#define KRB5_NOCREDS_SUPPLIED (-1765328181)
#define KRB5_ERR_BAD_HOSTNAME (-1765328168)
#define KRB5_ERR_HOST_REALM_UNKNOWN (-1765328167)
#define KRB5_REALM_CANT_RESOLVE (-1765328164)
#define KRB5_CONFIG_NODEFREALM (-1765328160)
#define KRB5_KT_KVNONOTFOUND (-1765328154)
#define KRB5_CC_NOSUPP (-1765328137)
#define KRB5_DELTAT_BADFORMAT (-1765328136)
#define KRB5_PLUGIN_OP_NOTSUPP (-1765328134)
#define KRB5_NOMEM 12

/* tabelas: krb5_onda5.c */
krb5_error_code k5_realloc_principal(krb5_principal p, int n);
char *k5_strndup(const char *s, size_t n);
krb5_error_code k5_cc_default_name(krb5_context ctx, char *out, size_t n);
krb5_error_code krb5_parse_name(krb5_context, const char *, krb5_principal *);
krb5_error_code krb5_unparse_name(krb5_context, krb5_const_principal, char **);
void krb5_free_principal(krb5_context, krb5_principal);
void krb5_free_cred_contents(krb5_context, krb5_creds *);
krb5_error_code krb5_copy_principal(krb5_context, krb5_const_principal, krb5_principal *);
krb5_boolean krb5_principal_compare(krb5_context, krb5_const_principal, krb5_const_principal);
krb5_error_code krb5_copy_keyblock_contents(krb5_context, const krb5_keyblock *, krb5_keyblock *);
krb5_error_code krb5_copy_addresses(krb5_context, krb5_address *const *, krb5_address ***);
krb5_error_code krb5_copy_authdata(krb5_context, krb5_authdata *const *, krb5_authdata ***);
void krb5_free_addresses(krb5_context, krb5_address **);
void krb5_free_authdata(krb5_context, krb5_authdata **);
krb5_error_code k5_copy_creds_contents(krb5_context, const krb5_creds *, krb5_creds *);
krb5_error_code krb5_init_context(krb5_context *);
void krb5_free_context(krb5_context);
const char *error_message(long code);
krb5_error_code krb5_timeofday(krb5_context, krb5_timestamp *);
/* ---- coleção de caches em memória (krb5_onda5_cc.c): a do tipo "API" é a mesma que o CCAPI enxerga. No macOS ela
 * vive num servidor por usuário; no mOS ela vive no processo (não há servidor de caches) */
typedef struct k5_mcred { krb5_creds c; struct k5_mcred *next; } k5_mcred;
typedef struct k5_mcache {
    char *name;
    int api;                                        /* 1 = coleção "API" (CCAPI), 0 = "MEMORY" */
    krb5_principal princ;
    k5_mcred *creds;
    u32 change, last_default;
    i32 kdc_off; int kdc_off_set;
    int destroyed, refs, lock;
    struct k5_mcache *next;
} k5_mcache;
void k5_store_lock(void);
void k5_store_unlock(void);
k5_mcache *k5_store_list(void);                     /* com o lock tomado */
k5_mcache *k5_store_find(const char *name, int api);
k5_mcache *k5_store_create(const char *name, int api);
void k5_store_clear(k5_mcache *m);
void k5_store_destroy(k5_mcache *m);
void k5_store_touch(k5_mcache *m);
u32 k5_store_change_time(void);
const char *k5_store_default_api(void);             /* nome do cache padrão da coleção API */
void k5_store_set_default_api(const char *name);
krb5_error_code krb5_copy_creds(krb5_context, const krb5_creds *, krb5_creds **);
void krb5_free_creds(krb5_context, krb5_creds *);
krb5_error_code krb5_unparse_name_flags(krb5_context, krb5_const_principal, int, char **);
krb5_error_code krb5_parse_name_flags(krb5_context, const char *, int, krb5_principal *);
#endif
