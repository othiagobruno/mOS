/*
 * mOS libSystem — Kerberos.framework, onda 14: o que krb5_onda14_asn1.c, krb5_onda14_msg.c, krb5_onda14_kdc.c,
 * krb5_onda14_kl.c e krb5_onda14_ccapi.c dividem. Os tipos públicos vêm de krb5_onda5.h; aqui ficam o codificador
 * DER das mensagens do RFC 4120, o auth_context (o mesmo layout de krb5_onda5_cc.c) e os códigos de erro.
 */
#ifndef KRB5_ONDA14_H
#define KRB5_ONDA14_H
#include "krb5_onda5.h"

int snprintf(char *b, size_t n, const char *fmt, ...);
int strcasecmp(const char *a, const char *b);
void arc4random_buf(void *buf, size_t n);

/* códigos do krb5 (tabela base -1765328384) e do asn1 (base 1859794432) */
#define K5E(n) ((krb5_error_code)(-1765328384 + (n)))
#define K5ASN1(n) ((krb5_error_code)(1859794432 + (n)))
#define ASN1_MISSING_FIELD K5ASN1(1)
#define ASN1_OVERFLOW K5ASN1(4)
#define ASN1_OVERRUN K5ASN1(5)
#define ASN1_BAD_ID K5ASN1(6)
#define ASN1_BAD_FORMAT K5ASN1(8)
#define ASN1_BAD_TIMEFORMAT K5ASN1(0)
#define KRB5KDC_ERR_PREAUTH_FAILED K5E(24)
#define KRB5KDC_ERR_PREAUTH_REQUIRED K5E(25)
#define KRB5KRB_AP_ERR_TKT_EXPIRED K5E(32)
#define KRB5KRB_AP_ERR_TKT_NYV K5E(33)
#define KRB5KRB_AP_ERR_REPEAT K5E(34)
#define KRB5KRB_AP_ERR_NOT_US K5E(35)
#define KRB5KRB_AP_ERR_BADMATCH K5E(36)
#define KRB5KRB_AP_ERR_SKEW K5E(37)
#define KRB5KRB_AP_ERR_BADADDR K5E(38)
#define KRB5KRB_AP_ERR_BADVERSION K5E(39)
#define KRB5KRB_AP_ERR_MSG_TYPE K5E(40)
#define KRB5KRB_AP_ERR_BADORDER K5E(42)
#define KRB5KRB_AP_ERR_BADKEYVER K5E(44)
#define KRB5KRB_AP_ERR_NOKEY K5E(45)
#define KRB5KRB_AP_ERR_MUT_FAIL K5E(46)
#define KRB5KRB_AP_ERR_BADSEQ K5E(49)
#define KRB5KRB_AP_ERR_INAPP_CKSUM K5E(50)
#define KRB5KRB_ERR_RESPONSE_TOO_BIG K5E(52)
#define KRB5KRB_ERR_GENERIC K5E(60)
#define KRB5_KDCREP_MODIFIED K5E(147)
#define KRB5_KDCREP_SKEW K5E(148)
#define KRB5_IN_TKT_REALM_MISMATCH K5E(149)
#define KRB5_SERVICE_UNKNOWN K5E(155)
#define KRB5_RC_REPLAY K5E(163)
#define KRB5_NO_2ND_TKT K5E(202)
#define KRB5_SENDAUTH_BADAUTHVERS_ K5E(204)
#define KRB5_SENDAUTH_BADAPPLVERS_ K5E(205)
#define KRB5_SENDAUTH_BADRESPONSE_ K5E(206)
#define KRB5_SENDAUTH_REJECTED_ K5E(207)
#define KRB5_PREAUTH_FAILED_ K5E(210)
#define KRB5_RC_REQUIRED K5E(215)
#define KRB5_GET_IN_TKT_LOOP K5E(223)
#define KRB5_OBSOLETE_FN K5E(238)
#define KRB5_ERR_INVALID_UTF8 K5E(246)

#define KV5M_(n) ((krb5_magic)(-1760647424 + (n)))
#define EINVAL_ 22
#define ENOMEM_ 12

typedef struct { krb5_magic magic; krb5_preauthtype pa_type; unsigned int length; krb5_octet *contents; } krb5_pa_data;
typedef struct { krb5_magic magic; krb5_int32 lr_type; krb5_timestamp value; } krb5_last_req_entry;
typedef struct {
    krb5_magic magic; i32 msg_type; krb5_keyblock *session; krb5_last_req_entry **last_req; krb5_int32 nonce;
    krb5_timestamp key_exp; krb5_flags flags; krb5_ticket_times times; krb5_principal server; krb5_address **caddrs;
    krb5_pa_data **enc_padata;
} krb5_enc_kdc_rep_part;
typedef struct {
    krb5_magic magic; i32 msg_type; krb5_pa_data **padata; krb5_principal client; krb5_ticket *ticket;
    krb5_enc_data enc_part; krb5_enc_kdc_rep_part *enc_part2;
} krb5_kdc_rep;

/* opacos dos outros arquivos: só pela API pública */
typedef struct _krb5_ccache *krb5_ccache;
typedef struct _krb5_kt *krb5_keytab;
typedef krb5_pointer krb5_cc_cursor;
typedef krb5_pointer krb5_kt_cursor;
typedef struct { krb5_magic magic; char *name; } *krb5_rcache;
typedef krb5_error_code (*krb5_mk_req_checksum_func)(krb5_context, void *, void *, krb5_data **);
/* o mesmo layout do struct _krb5_auth_context de krb5_onda5_cc.c */
struct _krb5_auth_context {
    krb5_magic magic;
    krb5_address *local_addr, *remote_addr, *local_port, *remote_port;
    krb5_keyblock *key, *send_subkey, *recv_subkey;
    krb5_int32 flags, local_seq, remote_seq;
    krb5_authenticator *authent;
    krb5_rcache rcache;
    krb5_mk_req_checksum_func cksum_func;
    void *cksum_data;
    krb5_pointer i_vector;
};
typedef struct _krb5_auth_context *krb5_auth_context;
#define AC_DO_TIME 0x1
#define AC_RET_TIME 0x2
#define AC_DO_SEQUENCE 0x4
#define AC_RET_SEQUENCE 0x8

/* ---- escritor DER */
typedef struct { u8 *b; size_t n, cap; int err; } k5w;
void k5w_raw(k5w *w, const void *p, size_t n);
void k5w_tlv(k5w *w, u8 tag, const void *v, size_t n);
void k5w_wrap(k5w *dst, u8 tag, k5w *src);              /* emite src como valor de tag e libera src */
void k5w_free(k5w *w);
krb5_error_code k5w_done(k5w *w, krb5_data *out);       /* passa o buffer para out (ou o erro) */
/* ---- leitor DER */
typedef struct { const u8 *p; size_t n; } k5r;
int k5r_tlv(k5r *r, u8 *tag, k5r *val);
int k5r_peek(const k5r *r);
int k5r_take(k5r *r, u8 tag, k5r *val);
int k5r_ctx(k5r *r, int n, k5r *val);                    /* 1 = o campo [n] estava lá */

/* ---- tipos do RFC 4120 */
typedef struct { u32 ap_options; krb5_ticket *ticket; krb5_enc_data authenticator; } k5o_ap_req;
typedef struct {
    krb5_data user_data; krb5_timestamp timestamp; krb5_int32 usec; krb5_ui_4 seq; int has_ts, has_usec, has_seq;
    krb5_address *s_addr, *r_addr;
} k5o_body;                                               /* KRB-SAFE-BODY e EncKrbPrivPart */
typedef struct {
    krb5_keyblock key; krb5_principal client, server; krb5_flags flags; int has_flags;
    krb5_ticket_times times; krb5_address **caddrs;
} k5o_credinfo;
typedef struct {
    k5o_credinfo *info; int ninfo; krb5_int32 nonce; int has_nonce; krb5_timestamp timestamp; krb5_int32 usec;
    int has_ts; krb5_address *s_addr, *r_addr;
} k5o_credpart;
typedef struct {
    i32 msg_type; krb5_pa_data **padata; u32 kdc_options; krb5_principal client, server; krb5_timestamp from, till, rtime;
    krb5_int32 nonce; krb5_enctype *ktype; int nktype; krb5_address **addresses; krb5_ticket **second_ticket;
} k5o_kdc_req;

void k5o_e_int(k5w *w, i64 v);
void k5o_e_ctx_int(k5w *w, int n, i64 v);
void k5o_e_ctx_str(k5w *w, int n, const char *s, size_t len);
void k5o_e_ctx_oct(k5w *w, int n, const void *s, size_t len);
void k5o_e_ctx_time(k5w *w, int n, krb5_timestamp t);
void k5o_e_ctx_flags(k5w *w, int n, u32 f);
void k5o_e_ctx_princ(k5w *w, int n, krb5_const_principal p);
void k5o_e_ctx_encdata(k5w *w, int n, const krb5_enc_data *e);
void k5o_e_ctx_key(k5w *w, int n, const krb5_keyblock *k);
void k5o_e_ctx_addr(k5w *w, int n, const krb5_address *a);
void k5o_e_ctx_addrs(k5w *w, int n, krb5_address *const *v);
void k5o_e_ctx_cksum(k5w *w, int n, const krb5_checksum *c);
void k5o_e_ctx_authdata(k5w *w, int n, krb5_authdata *const *v);
void k5o_e_ticket(k5w *w, const krb5_ticket *t);

krb5_error_code k5o_d_int(k5r *r, i64 *v);
krb5_error_code k5o_d_ctx_int(k5r *r, int n, i64 *v, int opt, int *has);
krb5_error_code k5o_d_ctx_i32(k5r *r, int n, krb5_int32 *v);
krb5_error_code k5o_d_ctx_time(k5r *r, int n, krb5_timestamp *t, int opt);
krb5_error_code k5o_d_ctx_flags(k5r *r, int n, krb5_flags *f, int opt);
krb5_error_code k5o_d_ctx_oct(k5r *r, int n, krb5_data *d, int opt);
krb5_error_code k5o_d_ctx_str(k5r *r, int n, krb5_data *d, int opt);
krb5_error_code k5o_d_ctx_princ(k5r *r, int n, krb5_principal *p, const krb5_data *realm, int opt);
krb5_error_code k5o_d_ctx_encdata(k5r *r, int n, krb5_enc_data *e);
krb5_error_code k5o_d_ctx_key(k5r *r, int n, krb5_keyblock **k, int opt);
krb5_error_code k5o_d_ctx_addr(k5r *r, int n, krb5_address **a, int opt);
krb5_error_code k5o_d_ctx_addrs(k5r *r, int n, krb5_address ***v);
krb5_error_code k5o_d_ctx_cksum(k5r *r, int n, krb5_checksum **c, int opt);
krb5_error_code k5o_d_ctx_authdata(k5r *r, int n, krb5_authdata ***v);
krb5_error_code k5o_d_ticket(k5r *r, krb5_ticket **out);  /* lê um Ticket [APPLICATION 1] de r */

/* mensagens: enc_ = codifica em out (malloc); dec_ = decodifica */
krb5_error_code k5o_enc_enc_tkt_part(const krb5_enc_tkt_part *e, krb5_data *out);
krb5_error_code k5o_dec_enc_tkt_part(const krb5_data *in, krb5_enc_tkt_part **out);
krb5_error_code k5o_enc_authenticator(const krb5_authenticator *a, krb5_data *out);
krb5_error_code k5o_dec_authenticator(const krb5_data *in, krb5_authenticator **out);
krb5_error_code k5o_enc_ap_req(const k5o_ap_req *a, krb5_data *out);
krb5_error_code k5o_dec_ap_req(const krb5_data *in, k5o_ap_req *out);
krb5_error_code k5o_enc_ap_rep(const krb5_enc_data *e, krb5_data *out);
krb5_error_code k5o_dec_ap_rep(const krb5_data *in, krb5_enc_data *out);
krb5_error_code k5o_enc_ap_rep_part(const krb5_ap_rep_enc_part *p, krb5_data *out);
krb5_error_code k5o_dec_ap_rep_part(const krb5_data *in, krb5_ap_rep_enc_part **out);
krb5_error_code k5o_enc_safe_body(const k5o_body *b, krb5_data *out);
krb5_error_code k5o_enc_safe(const k5o_body *b, const krb5_checksum *ck, krb5_data *out);
krb5_error_code k5o_dec_safe(const krb5_data *in, k5o_body *b, krb5_checksum **ck);
krb5_error_code k5o_enc_priv_part(const k5o_body *b, krb5_data *out);
krb5_error_code k5o_dec_priv_part(const krb5_data *in, k5o_body *b);
krb5_error_code k5o_enc_priv(const krb5_enc_data *e, krb5_data *out);
krb5_error_code k5o_dec_priv(const krb5_data *in, krb5_enc_data *out);
krb5_error_code k5o_enc_cred_part(const k5o_credpart *p, krb5_data *out);
krb5_error_code k5o_dec_cred_part(const krb5_data *in, k5o_credpart *p);
krb5_error_code k5o_enc_cred(krb5_ticket *const *tickets, const krb5_enc_data *e, krb5_data *out);
krb5_error_code k5o_dec_cred(const krb5_data *in, krb5_ticket ***tickets, krb5_enc_data *e);
krb5_error_code k5o_enc_error(const krb5_error *e, krb5_data *out);
krb5_error_code k5o_dec_error(const krb5_data *in, krb5_error **out);
krb5_error_code k5o_enc_kdc_req_body(const k5o_kdc_req *q, krb5_data *out);
krb5_error_code k5o_enc_kdc_req(const k5o_kdc_req *q, const krb5_data *body, krb5_data *out);
krb5_error_code k5o_dec_kdc_rep(const krb5_data *in, krb5_kdc_rep **out);
krb5_error_code k5o_dec_enc_kdc_rep_part(const krb5_data *in, krb5_enc_kdc_rep_part **out);
krb5_error_code k5o_enc_pa_enc_ts(krb5_timestamp t, krb5_int32 usec, krb5_data *out);
krb5_error_code k5o_dec_padata_seq(const krb5_data *in, krb5_pa_data ***out);
/* ETYPE-INFO2 / ETYPE-INFO: o sal do primeiro etype que a gente aceita */
krb5_error_code k5o_dec_etype_info(const krb5_data *in, int v2, const krb5_enctype *ok, int nok, krb5_enctype *et, krb5_data *salt);
int k5o_msg_type(const krb5_data *d);                    /* o número da tag APPLICATION, ou -1 */

void k5o_free_padata(krb5_pa_data **v);
void k5o_free_kdc_rep(krb5_kdc_rep *r);
void k5o_free_enc_kdc_rep_part(krb5_enc_kdc_rep_part *p);
void k5o_free_body(k5o_body *b);
void k5o_free_credpart(k5o_credpart *p);
void k5o_free_enc_tkt_part(krb5_enc_tkt_part *e);

/* ---- utilitários */
krb5_error_code k5o_data_dup(krb5_data *d, const void *p, size_t n);
char *k5o_data_str(const krb5_data *d);
krb5_int32 k5o_nonce(void);
krb5_error_code k5o_decrypt(krb5_context c, const krb5_keyblock *key, krb5_keyusage u, const krb5_enc_data *e, krb5_data *out);
krb5_error_code k5o_encrypt(krb5_context c, const krb5_keyblock *key, krb5_keyusage u, const krb5_data *in, krb5_enc_data *out);

/* do Kerberos já existente (krb5_onda5*.c) */
krb5_error_code krb5_c_encrypt(krb5_context, const krb5_keyblock *, krb5_keyusage, const krb5_data *, const krb5_data *, krb5_enc_data *);
krb5_error_code krb5_c_decrypt(krb5_context, const krb5_keyblock *, krb5_keyusage, const krb5_data *, const krb5_enc_data *, krb5_data *);
krb5_error_code krb5_c_encrypt_length(krb5_context, krb5_enctype, size_t, size_t *);
krb5_error_code krb5_c_make_checksum(krb5_context, krb5_cksumtype, const krb5_keyblock *, krb5_keyusage, const krb5_data *, krb5_checksum *);
krb5_error_code krb5_c_verify_checksum(krb5_context, const krb5_keyblock *, krb5_keyusage, const krb5_data *, const krb5_checksum *, krb5_boolean *);
krb5_boolean krb5_c_valid_enctype(krb5_enctype);
krb5_error_code krb5_c_make_random_key(krb5_context, krb5_enctype, krb5_keyblock *);
krb5_error_code krb5_c_string_to_key(krb5_context, krb5_enctype, const krb5_data *, const krb5_data *, krb5_keyblock *);
krb5_error_code krb5_principal2salt(krb5_context, krb5_const_principal, krb5_data *);
krb5_error_code krb5_copy_keyblock(krb5_context, const krb5_keyblock *, krb5_keyblock **);
void krb5_free_keyblock(krb5_context, krb5_keyblock *);
void krb5_free_keyblock_contents(krb5_context, krb5_keyblock *);
void krb5_free_checksum(krb5_context, krb5_checksum *);
krb5_error_code krb5_copy_checksum(krb5_context, const krb5_checksum *, krb5_checksum **);
krb5_error_code krb5_c_block_size(krb5_context, krb5_enctype, size_t *);
void krb5_free_checksum_contents(krb5_context, krb5_checksum *);
void krb5_free_data_contents(krb5_context, krb5_data *);
void krb5_free_data(krb5_context, krb5_data *);
krb5_error_code krb5_copy_data(krb5_context, const krb5_data *, krb5_data **);
void krb5_free_ticket(krb5_context, krb5_ticket *);
krb5_error_code krb5_copy_ticket(krb5_context, const krb5_ticket *, krb5_ticket **);
void krb5_free_authenticator(krb5_context, krb5_authenticator *);
krb5_error_code krb5_copy_authenticator(krb5_context, const krb5_authenticator *, krb5_authenticator **);
void krb5_free_ap_rep_enc_part(krb5_context, krb5_ap_rep_enc_part *);
void krb5_free_error(krb5_context, krb5_error *);
krb5_error_code krb5_us_timeofday(krb5_context, krb5_timestamp *, krb5_int32 *);
krb5_boolean krb5_address_search(krb5_context, const krb5_address *, krb5_address *const *);
krb5_boolean krb5_address_compare(krb5_context, const krb5_address *, const krb5_address *);
krb5_boolean krb5_realm_compare(krb5_context, krb5_const_principal, krb5_const_principal);
krb5_error_code krb5_build_principal(krb5_context, krb5_principal *, unsigned int, const char *, ...);
krb5_error_code krb5_sname_to_principal(krb5_context, const char *, const char *, krb5_int32, krb5_principal *);
krb5_error_code krb5_get_default_realm(krb5_context, char **);
void krb5_free_default_realm(krb5_context, char *);
krb5_error_code krb5_get_profile(krb5_context, profile_t *);
long profile_get_string(profile_t, const char *, const char *, const char *, const char *, char **);
long profile_get_values(profile_t, const char *const *, char ***);
long profile_get_subsection_names(profile_t, const char **, char ***);
long profile_get_boolean(profile_t, const char *, const char *, const char *, int, int *);
void profile_free_list(char **);
void profile_release_string(char *);
krb5_error_code krb5_string_to_deltat(char *, krb5_deltat *);
krb5_error_code krb5_auth_con_init(krb5_context, krb5_auth_context *);
krb5_error_code krb5_auth_con_free(krb5_context, krb5_auth_context);
krb5_error_code krb5_auth_con_genaddrs(krb5_context, krb5_auth_context, int, int);
krb5_error_code krb5_cc_default(krb5_context, krb5_ccache *);
krb5_error_code krb5_cc_resolve(krb5_context, const char *, krb5_ccache *);
krb5_error_code krb5_cc_close(krb5_context, krb5_ccache);
krb5_error_code krb5_cc_destroy(krb5_context, krb5_ccache);
krb5_error_code krb5_cc_initialize(krb5_context, krb5_ccache, krb5_principal);
krb5_error_code krb5_cc_get_principal(krb5_context, krb5_ccache, krb5_principal *);
krb5_error_code krb5_cc_store_cred(krb5_context, krb5_ccache, krb5_creds *);
krb5_error_code krb5_cc_retrieve_cred(krb5_context, krb5_ccache, krb5_flags, krb5_creds *, krb5_creds *);
krb5_error_code krb5_cc_start_seq_get(krb5_context, krb5_ccache, krb5_cc_cursor *);
krb5_error_code krb5_cc_next_cred(krb5_context, krb5_ccache, krb5_cc_cursor *, krb5_creds *);
krb5_error_code krb5_cc_end_seq_get(krb5_context, krb5_ccache, krb5_cc_cursor *);
krb5_error_code krb5_cc_cache_match(krb5_context, krb5_principal, krb5_ccache *);
const char *krb5_cc_get_name(krb5_context, krb5_ccache);
const char *krb5_cc_get_type(krb5_context, krb5_ccache);
krb5_error_code krb5_kt_default(krb5_context, krb5_keytab *);
krb5_error_code krb5_kt_resolve(krb5_context, const char *, krb5_keytab *);
krb5_error_code krb5_kt_close(krb5_context, krb5_keytab);
krb5_error_code krb5_kt_get_entry(krb5_context, krb5_keytab, krb5_const_principal, krb5_kvno, krb5_enctype, krb5_keytab_entry *);
krb5_error_code krb5_kt_start_seq_get(krb5_context, krb5_keytab, krb5_kt_cursor *);
krb5_error_code krb5_kt_next_entry(krb5_context, krb5_keytab, krb5_keytab_entry *, krb5_kt_cursor *);
krb5_error_code krb5_kt_end_seq_get(krb5_context, krb5_keytab, krb5_kt_cursor *);
krb5_error_code krb5_kt_free_entry(krb5_context, krb5_keytab_entry *);
krb5_error_code krb5_read_password(krb5_context, const char *, const char *, char *, unsigned int *);

/* krb5_onda14_msg.c: o AP-REQ que o TGS-REQ e o verify usam */
krb5_error_code k5o_mk_ap_req(krb5_context c, krb5_auth_context ac, krb5_flags ap_opts, const krb5_creds *cr,
                              const krb5_checksum *ck, krb5_keyusage usage, krb5_data *out);
/* krb5_onda14_kdc.c */
krb5_error_code k5o_send_to_kdc(krb5_context c, const krb5_data *msg, const krb5_data *realm, krb5_data *reply, int admin_port);
krb5_error_code k5o_as_exchange(krb5_context c, krb5_principal client, krb5_principal server, const char *password,
                                const krb5_keyblock *fixed_key, krb5_keytab kt, krb5_flags kdc_opts, krb5_deltat tkt_life,
                                krb5_deltat renew_life, krb5_timestamp start, const krb5_enctype *etypes,
                                krb5_address *const *addrs, krb5_creds *out, krb5_kdc_rep **rep_out);
void k5o_set_prompt_types(krb5_context c, krb5_int32 *types);
#endif
