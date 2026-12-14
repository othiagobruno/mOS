/*
 * mOS libSystem — GSS.framework e a GSS-API do Kerberos.framework, parte da onda 14: as constantes de OID, as
 * tabelas dos mecanismos e as funções que não dependem de credencial.
 *
 * A base (gss_import_name, gss_init_sec_context, gss_acquire_cred...) está em vscode_media.c: o mOS não tem KDC nem
 * servidor de credenciais, então nenhum nome, contexto ou credencial válido chega a existir. Aqui, cada função que
 * recebe um deles devolve o que o Heimdal do macOS devolve para GSS_C_NO_NAME / GSS_C_NO_CONTEXT /
 * GSS_C_NO_CREDENTIAL (os códigos foram medidos no GSS.framework do Mac). O resto funciona de verdade:
 *  - OIDs: texto <-> DER (gss_oid_to_str, gss_str_to_oid), cópia, liberação, teste de pertença ao conjunto;
 *  - buffer sets, o enquadramento de token do RFC 2743 (gss_encapsulate_token/gss_decapsulate_token);
 *  - os atributos de mecanismo do RFC 5587 com os nomes e descrições do Heimdal, a busca de mecanismo por atributo,
 *    os nomes SASL do RFC 5801 e os tipos de nome de cada mecanismo (tabelas lidas do GSS.framework do Mac);
 *  - GSSCreateError (CFError no domínio "org.h5l.GSS", com as chaves do macOS no userInfo);
 *  - a liberação das estruturas "lucid" e "authdata if relevant" do Kerberos.framework.
 * Os valores dos OIDs foram copiados do GSS.framework e do Kerberos.framework do Mac (só os bytes).
 */
#include "sys.h"
#include "libc.h"

typedef u32 OM_uint32;
typedef struct { OM_uint32 length; void *elements; } gss_OID_desc;
typedef gss_OID_desc *gss_OID;
typedef struct { size_t count; gss_OID elements; } gss_OID_set_desc;
typedef gss_OID_set_desc *gss_OID_set;
typedef struct { size_t length; void *value; } gss_buffer_desc;
typedef gss_buffer_desc *gss_buffer_t;
typedef struct { size_t count; gss_buffer_desc *elements; } gss_buffer_set_desc;
typedef gss_buffer_set_desc *gss_buffer_set_t;
typedef void *gss_name_t, *gss_ctx_id_t, *gss_cred_id_t;

int snprintf(char *b, size_t n, const char *fmt, ...);
int setenv(const char *n, const char *v, int o);

/* ---- códigos (gssapi.h) */
#define GSS_S_COMPLETE 0u
#define GSS_S_CALL_INACCESSIBLE_READ (1u << 24)
#define GSS_S_CALL_INACCESSIBLE_WRITE (2u << 24)
#define GSS_S_BAD_MECH (1u << 16)
#define GSS_S_BAD_NAME (2u << 16)
#define GSS_S_NO_CRED (7u << 16)
#define GSS_S_NO_CONTEXT (8u << 16)
#define GSS_S_DEFECTIVE_TOKEN (9u << 16)
#define GSS_S_FAILURE (13u << 16)
#define GSS_S_BAD_MECH_ATTR (19u << 16)
#define EINVAL_ 22
#define ENOMEM_ 12

/* ---- a base em vscode_media.c */
extern gss_OID_desc __gss_krb5_mechanism_oid_desc, __gss_spnego_mechanism_oid_desc, __gss_ntlm_mechanism_oid_desc;
extern gss_OID_desc __gss_c_nt_hostbased_service_oid_desc, __gss_c_nt_user_name_oid_desc, __gss_c_nt_export_name_oid_desc;
int gss_oid_equal(const gss_OID_desc *a, const gss_OID_desc *b);
OM_uint32 gss_create_empty_oid_set(OM_uint32 *mi, gss_OID_set *set);
OM_uint32 gss_add_oid_set_member(OM_uint32 *mi, const gss_OID_desc *oid, gss_OID_set *set);
OM_uint32 gss_inquire_cred_by_oid(OM_uint32 *mi, gss_cred_id_t cred, const gss_OID_desc *oid, gss_buffer_set_t *set);
OM_uint32 gss_wrap(OM_uint32 *mi, gss_ctx_id_t ctx, int conf, OM_uint32 qop, const gss_buffer_desc *in, int *cs, gss_buffer_desc *out);
OM_uint32 gss_unwrap(OM_uint32 *mi, gss_ctx_id_t ctx, const gss_buffer_desc *in, gss_buffer_desc *out, int *cs, OM_uint32 *qop);
OM_uint32 gss_get_mic(OM_uint32 *mi, gss_ctx_id_t ctx, OM_uint32 qop, const gss_buffer_desc *m, gss_buffer_desc *tok);
OM_uint32 gss_verify_mic(OM_uint32 *mi, gss_ctx_id_t ctx, const gss_buffer_desc *m, const gss_buffer_desc *tok, OM_uint32 *qop);
extern gss_OID_desc __gss_krb5_copy_ccache_x_oid_desc;

/* ---- krb5 (krb5_onda5*.c) */
typedef struct _krb5_context *krb5_context;
typedef struct _krb5_kt *krb5_keytab;
i32 krb5_init_context(krb5_context *ctx);
void krb5_free_context(krb5_context ctx);
i32 krb5_kt_resolve(krb5_context ctx, const char *name, krb5_keytab *kt);
i32 krb5_kt_close(krb5_context ctx, krb5_keytab kt);
const char *error_message(long code);

/* ---- CoreFoundation */
typedef const void *CFTypeRef;
void *CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
void CFDictionarySetValue(void *d, const void *k, const void *v);
void *CFStringCreateWithCString(void *alloc, const char *s, u32 enc);
void *CFNumberCreate(void *alloc, long type, const void *v);
void *CFErrorCreate(void *alloc, void *domain, long code, void *info);
void CFRelease(CFTypeRef o);
extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
#define UTF8_ 0x08000100u

static void mi_set(OM_uint32 *mi, OM_uint32 v) { if (mi) *mi = v; }
static void buf_clear(gss_buffer_t b) { if (b) { b->length = 0; b->value = 0; } }
static OM_uint32 buf_copy(gss_buffer_t out, const void *p, size_t n) {
    if (!out) return GSS_S_COMPLETE;
    out->length = 0; out->value = 0;
    char *v = malloc(n + 1);
    if (!v) return GSS_S_FAILURE;
    if (n) memcpy(v, p, n);
    v[n] = 0;
    out->value = v; out->length = n;
    return GSS_S_COMPLETE;
}
static OM_uint32 buf_str(gss_buffer_t out, const char *s) { return buf_copy(out, s, s ? strlen(s) : 0); }

/* ============================================================================================ constantes de OID */
#define D(nome, bytes) gss_OID_desc nome = {sizeof(bytes) - 1, (void *)bytes};
D(__gss_appl_lkdc_supported_oid_desc, "\x2a\x85\x70\x2b\x0e\x03")
D(__gss_c_cred_certificate_oid_desc, "\x2a\x85\x70\x2b\x0d\x81\x49")
D(__gss_c_cred_diag_oid_desc, "\x2a\x85\x70\x2b\x0d\x24")
D(__gss_c_cred_get_default_oid_desc, "\x2a\x85\x70\x2b\x0d\x27")
D(__gss_c_cred_heimbase_oid_desc, "\x2a\x85\x70\x2b\x0d\x81\x4b")
D(__gss_c_cred_password_oid_desc, "\x2a\x85\x70\x2b\x0d\x81\x48")
D(__gss_c_cred_renew_oid_desc, "\x2a\x85\x70\x2b\x0d\x28")
D(__gss_c_cred_secidentity_oid_desc, "\x2a\x85\x70\x2b\x0d\x81\x4a")
D(__gss_c_cred_set_default_oid_desc, "\x2a\x85\x70\x2b\x0d\x26")
D(__gss_c_cred_validate_oid_desc, "\x2a\x85\x70\x2b\x0d\x25")
D(__gss_c_ctx_pfs_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x29")
D(__gss_c_inq_sspi_session_key_oid_desc, "\x2a\x86\x48\x86\xf7\x12\x01\x02\x02\x05\x05")
D(__gss_c_inq_win2k_pac_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x03\x81\x00")
D(__gss_c_ma_mech_concrete_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x01")
D(__gss_c_ma_mech_pseudo_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x02")
D(__gss_c_ma_mech_composite_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x03")
D(__gss_c_ma_mech_nego_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x04")
D(__gss_c_ma_mech_glue_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x05")
D(__gss_c_ma_not_mech_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x06")
D(__gss_c_ma_deprecated_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x07")
D(__gss_c_ma_not_dflt_mech_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x08")
D(__gss_c_ma_itok_framed_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x09")
D(__gss_c_ma_auth_init_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x0a")
D(__gss_c_ma_auth_targ_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x0b")
D(__gss_c_ma_auth_init_init_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x0c")
D(__gss_c_ma_auth_targ_init_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x0d")
D(__gss_c_ma_auth_init_anon_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x0e")
D(__gss_c_ma_auth_targ_anon_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x0f")
D(__gss_c_ma_deleg_cred_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x10")
D(__gss_c_ma_integ_prot_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x11")
D(__gss_c_ma_conf_prot_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x12")
D(__gss_c_ma_mic_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x13")
D(__gss_c_ma_wrap_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x14")
D(__gss_c_ma_prot_ready_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x15")
D(__gss_c_ma_replay_det_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x16")
D(__gss_c_ma_oos_det_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x17")
D(__gss_c_ma_cbindings_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x18")
D(__gss_c_ma_pfs_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x19")
D(__gss_c_ma_compress_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x1a")
D(__gss_c_ma_ctx_trans_oid_desc, "\x2b\x06\x01\x05\x05\x0d\x1b")
D(__gss_c_ma_sasl_mech_name_oid_desc, "\x2a\x85\x70\x2b\x0d\x64")
D(__gss_c_ma_mech_name_oid_desc, "\x2a\x85\x70\x2b\x0d\x65")
D(__gss_c_ma_mech_description_oid_desc, "\x2a\x85\x70\x2b\x0d\x66")
D(__gss_c_nt_anonymous_oid_desc, "\x2b\x06\x01\x05\x06\x03")
D(__gss_c_nt_dn_oid_desc, "\x2a\x85\x70\x2b\x0d\x16")
D(__gss_c_nt_hostbased_service_x_oid_desc, "\x2b\x06\x01\x05\x06\x02")
D(__gss_c_nt_machine_uid_name_oid_desc, "\x2a\x86\x48\x86\xf7\x12\x01\x02\x01\x02")
D(__gss_c_nt_ntlm_oid_desc, "\x2a\x85\x70\x2b\x0d\x15")
D(__gss_c_nt_string_uid_name_oid_desc, "\x2a\x86\x48\x86\xf7\x12\x01\x02\x01\x03")
D(__gss_c_nt_uuid_oid_desc, "\x2a\x85\x70\x2b\x0d\x1e")
D(__gss_c_ntlm_force_v1_oid_desc, "\x2a\x85\x70\x2b\x0d\x1c")
D(__gss_c_ntlm_guest_oid_desc, "\x2a\x85\x70\x2b\x0d\x18")
D(__gss_c_ntlm_reset_keys_oid_desc, "\x2a\x85\x70\x2b\x0d\x23")
D(__gss_c_ntlm_session_key_oid_desc, "\x2a\x85\x70\x2b\x0d\x1b")
D(__gss_c_ntlm_support_channelbindings_oid_desc, "\x2a\x85\x70\x2b\x0d\x1f")
D(__gss_c_ntlm_support_lm2_oid_desc, "\x2a\x85\x70\x2b\x0d\x20")
D(__gss_c_ntlm_v1_oid_desc, "\x2a\x85\x70\x2b\x0d\x19")
D(__gss_c_ntlm_v2_oid_desc, "\x2a\x85\x70\x2b\x0d\x1a")
D(__gss_c_peer_has_updated_spnego_oid_desc, "\x2b\x06\x01\x04\x01\xca\x29\x13\x05")
D(__gss_iakerb_mechanism_oid_desc, "\x2b\x06\x01\x05\x02\x05")
D(__gss_krb5_ccache_name_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x10")
D(__gss_krb5_compat_des3_mic_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x04")
D(__gss_krb5_cred_no_ci_flags_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x1d")
D(__gss_krb5_export_lucid_context_v1_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x06\x01")
D(__gss_krb5_export_lucid_context_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x06")
D(__gss_krb5_extract_authz_data_from_sec_context_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x03")
D(__gss_krb5_get_acceptor_subkey_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x0a")
D(__gss_krb5_get_authtime_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x0c")
D(__gss_krb5_get_initiator_subkey_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x09")
D(__gss_krb5_get_service_keyblock_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x0d")
D(__gss_krb5_get_subkey_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x08")
D(__gss_krb5_get_time_offset_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x12")
D(__gss_krb5_get_tkt_flags_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x02")
D(__gss_krb5_import_cred_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x21")
D(__gss_krb5_nt_principal_name_oid_desc, "\x2a\x86\x48\x86\xf7\x12\x01\x02\x02\x01")
D(__gss_krb5_nt_principal_name_referral_oid_desc, "\x2a\x85\x70\x2b\x0d\x17")
D(__gss_krb5_nt_principal_oid_desc, "\x2a\x86\x48\x86\xf7\x12\x01\x02\x02\x02")
D(__gss_krb5_plugin_register_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x13")
D(__gss_krb5_register_acceptor_identity_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x05")
D(__gss_krb5_send_to_kdc_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x0b")
D(__gss_krb5_set_allowable_enctypes_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x0e")
D(__gss_krb5_set_default_realm_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x0f")
D(__gss_krb5_set_dns_canonicalize_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x07")
D(__gss_krb5_set_time_offset_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x11")
D(__gss_netlogon_mechanism_oid_desc, "\x2a\x85\x70\x2b\x0e\x02")
D(__gss_netlogon_nt_netbios_dns_name_oid_desc, "\x2a\x85\x70\x2b\x0e\x05")
D(__gss_netlogon_set_session_key_x_oid_desc, "\x2a\x85\x70\x2b\x0e\x03")
D(__gss_netlogon_set_sign_algorithm_x_oid_desc, "\x2a\x85\x70\x2b\x0e\x04")
D(__gss_ntlm_get_session_key_x_oid_desc, "\x2a\x85\x70\x2b\x0d\x14")
D(__gss_pku2u_mechanism_oid_desc, "\x2b\x06\x01\x05\x02\x07")
D(__gss_sasl_digest_md5_mechanism_oid_desc, "\x2a\x85\x70\x2b\x0e\x01")
D(__gss_scram_mechanism_oid_desc, "\x2b\x06\x01\x05\x05\x0e")
/* o PKU2U que o GSS.framework anuncia em gss_indicate_mechs é 1.3.5.1.5.2.7 (diferente do __gss_pku2u acima) */
static D(g_pku2u_anunciado, "\x2b\x05\x01\x05\x02\x07")

/* o atributo de nome do usuário local (GSS_C_ATTR_LOCAL_LOGIN_USER) é um gss_buffer_desc */
gss_buffer_desc __gss_c_attr_local_login_user = {16, (void *)"local-login-user"};

/* ---- Kerberos.framework (API do MIT): o vetor de OIDs do mecanismo krb5 e os ponteiros que apontam para ele */
const gss_OID_desc krb5_gss_oid_array[] = {
    {9, (void *)"\x2a\x86\x48\x86\xf7\x12\x01\x02\x02"},          /* krb5 */
    {5, (void *)"\x2b\x05\x01\x05\x02"},                          /* krb5 antigo (pré-RFC) */
    {9, (void *)"\x2a\x86\x48\x82\xf7\x12\x01\x02\x02"},          /* krb5 com o OID errado da Microsoft */
    {9, (void *)"\x2a\x86\x48\x86\xf7\x12\x01\x02\x03"},          /* user-to-user */
    {10, (void *)"\x2a\x86\x48\x86\xf7\x12\x01\x02\x02\x01"},     /* nome de principal */
    {10, (void *)"\x2a\x86\x48\x86\xf7\x12\x01\x02\x02\x02"},     /* principal do krb5 */
    {0, 0},
};
static const gss_OID_set_desc g_set_krb5 = {1, (gss_OID)&krb5_gss_oid_array[0]};
static const gss_OID_set_desc g_set_krb5_old = {1, (gss_OID)&krb5_gss_oid_array[1]};
static const gss_OID_set_desc g_set_krb5_both = {3, (gss_OID)&krb5_gss_oid_array[0]};
const gss_OID_desc *const gss_mech_krb5 = &krb5_gss_oid_array[0];
const gss_OID_desc *const gss_mech_krb5_old = &krb5_gss_oid_array[1];
const gss_OID_set_desc *const gss_mech_set_krb5 = &g_set_krb5;
const gss_OID_set_desc *const gss_mech_set_krb5_old = &g_set_krb5_old;
const gss_OID_set_desc *const gss_mech_set_krb5_both = &g_set_krb5_both;
const gss_OID_desc *const gss_nt_krb5_name = &__gss_krb5_nt_principal_name_oid_desc;
const gss_OID_desc *const gss_nt_krb5_principal = &__gss_krb5_nt_principal_oid_desc;
const gss_OID_desc *const GSS_KRB5_NT_PRINCIPAL_NAME = &__gss_krb5_nt_principal_name_oid_desc;
gss_OID GSS_C_NT_ANONYMOUS = &__gss_c_nt_anonymous_oid_desc;
gss_OID GSS_C_NT_EXPORT_NAME = &__gss_c_nt_export_name_oid_desc;
gss_OID GSS_C_NT_HOSTBASED_SERVICE_X = &__gss_c_nt_hostbased_service_x_oid_desc;
gss_OID GSS_C_NT_MACHINE_UID_NAME = &__gss_c_nt_machine_uid_name_oid_desc;
gss_OID GSS_C_NT_STRING_UID_NAME = &__gss_c_nt_string_uid_name_oid_desc;
gss_OID gss_nt_user_name = &__gss_c_nt_user_name_oid_desc;
gss_OID gss_nt_machine_uid_name = &__gss_c_nt_machine_uid_name_oid_desc;
gss_OID gss_nt_string_uid_name = &__gss_c_nt_string_uid_name_oid_desc;
gss_OID gss_nt_service_name_v2 = &__gss_c_nt_hostbased_service_oid_desc;
gss_OID gss_nt_exported_name = &__gss_c_nt_export_name_oid_desc;

/* ============================================================================================ OIDs */
/* um OID alocado aqui leva uma marca logo depois do descritor: gss_release_oid só libera o que tem a marca, e deixa
 * em paz as constantes estáticas (que o macOS avisa que não devem ser liberadas) */
#define OID_MARCA 0x6f69646du
typedef struct { gss_OID_desc d; u32 marca; u8 bytes[]; } oid_aloc_t;
static gss_OID oid_novo(const void *p, u32 n) {
    oid_aloc_t *o = malloc(sizeof *o + n + 1);
    if (!o) return 0;
    if (n) memcpy(o->bytes, p, n);
    o->d.length = n; o->d.elements = o->bytes; o->marca = OID_MARCA;
    return &o->d;
}

OM_uint32 gss_duplicate_oid(OM_uint32 *mi, gss_OID src, gss_OID *dest) {
    mi_set(mi, 0);
    if (!dest) return GSS_S_CALL_INACCESSIBLE_WRITE;
    *dest = 0;
    if (!src) return GSS_S_COMPLETE;                 /* GSS_C_NO_OID copia para GSS_C_NO_OID */
    *dest = oid_novo(src->elements, src->length);
    if (!*dest) { mi_set(mi, ENOMEM_); return GSS_S_FAILURE; }
    return GSS_S_COMPLETE;
}

OM_uint32 gss_release_oid(OM_uint32 *mi, gss_OID *oid) {
    mi_set(mi, 0);
    if (!oid) return GSS_S_CALL_INACCESSIBLE_WRITE;
    if (*oid) {
        oid_aloc_t *o = (oid_aloc_t *)*oid;
        if (o->marca == OID_MARCA && o->d.elements == o->bytes) { o->marca = 0; free(o); }
        *oid = 0;
    }
    return GSS_S_COMPLETE;
}

/* "1 2 840 113554 1 2 2": o mesmo texto do GSS do macOS (arcos separados por espaço, sem chaves) */
static int oid_texto(const gss_OID_desc *oid, char *out, size_t cap) {
    const u8 *p = oid->elements;
    size_t pos = 0;
    u64 v = 0;
    int primeiro = 1;
    for (u32 i = 0; i < oid->length; i++) {
        if (v >> 56) return -1;
        v = (v << 7) | (p[i] & 0x7f);
        if (p[i] & 0x80) { if (i + 1 == oid->length) return -1; continue; }
        int n;
        if (primeiro) {
            u64 a = v < 40 ? 0 : v < 80 ? 1 : 2;
            n = snprintf(out + pos, cap - pos, "%llu %llu", (unsigned long long)a, (unsigned long long)(v - a * 40));
            primeiro = 0;
        } else n = snprintf(out + pos, cap - pos, " %llu", (unsigned long long)v);
        if (n < 0 || (size_t)n >= cap - pos) return -1;
        pos += (size_t)n;
        v = 0;
    }
    return (int)pos;
}

OM_uint32 gss_oid_to_str(OM_uint32 *mi, gss_OID oid, gss_buffer_t oid_str) {
    mi_set(mi, 0);
    buf_clear(oid_str);
    if (!oid || !oid->length || !oid->elements) return GSS_S_FAILURE;
    if (!oid_str) return GSS_S_CALL_INACCESSIBLE_WRITE;
    size_t cap = (size_t)oid->length * 4 + 16;
    char *t = malloc(cap);
    if (!t) { mi_set(mi, ENOMEM_); return GSS_S_FAILURE; }
    int n = oid_texto(oid, t, cap);
    if (n < 0) { free(t); return GSS_S_FAILURE; }
    oid_str->value = t; oid_str->length = (size_t)n;
    return GSS_S_COMPLETE;
}

/* aceita "{1 2 840 113554 1 2 2}", "1 2 840 ..." e "1.2.840...", como o gss_str_to_oid do MIT */
OM_uint32 gss_str_to_oid(OM_uint32 *mi, gss_buffer_t oid_str, gss_OID *oid) {
    mi_set(mi, 0);
    if (oid) *oid = 0;
    if (!oid) return GSS_S_CALL_INACCESSIBLE_WRITE;
    if (!oid_str || !oid_str->value || !oid_str->length) return GSS_S_CALL_INACCESSIBLE_READ;
    const char *s = oid_str->value, *fim = s + oid_str->length;
    u64 arcos[64];
    int n = 0, chave = 0;
    while (s < fim && isspace((u8)*s)) s++;
    if (s < fim && *s == '{') { chave = 1; s++; }
    for (;;) {
        while (s < fim && (isspace((u8)*s) || *s == '.')) s++;
        if (s >= fim || *s == '}') break;
        if (!isdigit((u8)*s) || n == 64) return GSS_S_FAILURE;
        u64 v = 0;
        while (s < fim && isdigit((u8)*s)) { if (v > (~0ull - 9) / 10) return GSS_S_FAILURE; v = v * 10 + (u64)(*s++ - '0'); }
        if (s < fim && !isspace((u8)*s) && *s != '.' && *s != '}') return GSS_S_FAILURE;
        arcos[n++] = v;
    }
    if (chave) { if (s >= fim || *s != '}') return GSS_S_FAILURE; s++; }
    while (s < fim && (isspace((u8)*s) || !*s)) s++;
    if (s != fim || n < 2 || arcos[0] > 2 || (arcos[0] < 2 && arcos[1] >= 40)) return GSS_S_FAILURE;
    u8 der[64 * 10];
    u32 len = 0;
    for (int i = 1; i < n; i++) {
        u64 v = i == 1 ? arcos[0] * 40 + arcos[1] : arcos[i];
        u8 tmp[10];
        int k = 0;
        do { tmp[k++] = (u8)(v & 0x7f); v >>= 7; } while (v);
        while (k--) der[len++] = (u8)(tmp[k] | (k ? 0x80 : 0));
    }
    *oid = oid_novo(der, len);
    if (!*oid) { mi_set(mi, ENOMEM_); return GSS_S_FAILURE; }
    return GSS_S_COMPLETE;
}

OM_uint32 gss_test_oid_set_member(OM_uint32 *mi, const gss_OID_desc *member, const gss_OID_set set, int *present) {
    mi_set(mi, 0);
    if (!present) return GSS_S_CALL_INACCESSIBLE_WRITE;
    *present = 0;
    if (set && member)
        for (size_t i = 0; i < set->count; i++)
            if (gss_oid_equal(&set->elements[i], member)) { *present = 1; break; }
    return GSS_S_COMPLETE;
}

/* ============================================================================================ buffer sets */
OM_uint32 gss_create_empty_buffer_set(OM_uint32 *mi, gss_buffer_set_t *buffer_set) {
    mi_set(mi, 0);
    if (!buffer_set) return GSS_S_CALL_INACCESSIBLE_WRITE;
    *buffer_set = calloc(1, sizeof **buffer_set);
    if (!*buffer_set) { mi_set(mi, ENOMEM_); return GSS_S_FAILURE; }
    return GSS_S_COMPLETE;
}

OM_uint32 gss_add_buffer_set_member(OM_uint32 *mi, const gss_buffer_t member, gss_buffer_set_t *buffer_set) {
    mi_set(mi, 0);
    if (!buffer_set || !member) return GSS_S_CALL_INACCESSIBLE_READ;
    if (!*buffer_set) { OM_uint32 r = gss_create_empty_buffer_set(mi, buffer_set); if (r) return r; }
    gss_buffer_set_t s = *buffer_set;
    gss_buffer_desc *e = realloc(s->elements, (s->count + 1) * sizeof *e);
    if (!e) { mi_set(mi, ENOMEM_); return GSS_S_FAILURE; }
    s->elements = e;
    if (buf_copy(&e[s->count], member->value, member->length)) { mi_set(mi, ENOMEM_); return GSS_S_FAILURE; }
    s->count++;
    return GSS_S_COMPLETE;
}

/* ============================================================================================ tokens (RFC 2743 3.1) */
static size_t der_len_tam(size_t n) { size_t k = 1; if (n >= 128) for (size_t v = n; v; v >>= 8) k++; return k; }
static u8 *der_len_put(u8 *p, size_t n) {
    if (n < 128) { *p++ = (u8)n; return p; }
    size_t k = der_len_tam(n) - 1;
    *p++ = (u8)(0x80 | k);
    for (size_t i = k; i--;) *p++ = (u8)(n >> (8 * i));
    return p;
}
/* lê um comprimento DER; devolve -1 se não couber em [p, fim) */
static int der_len_get(const u8 **pp, const u8 *fim, size_t *n) {
    const u8 *p = *pp;
    if (p >= fim) return -1;
    u8 c = *p++;
    if (c < 0x80) *n = c;
    else {
        int k = c & 0x7f;
        if (!k || k > 4 || fim - p < k) return -1;
        size_t v = 0;
        while (k--) v = (v << 8) | *p++;
        *n = v;
    }
    *pp = p;
    return 0;
}

OM_uint32 gss_encapsulate_token(const gss_buffer_desc *input_token, const gss_OID_desc *oid, gss_buffer_t output_token) {
    if (!output_token) return GSS_S_CALL_INACCESSIBLE_WRITE;
    buf_clear(output_token);
    if (!input_token || !oid || !oid->elements) return GSS_S_CALL_INACCESSIBLE_READ;
    size_t dentro = 1 + der_len_tam(oid->length) + oid->length + input_token->length;
    size_t total = 1 + der_len_tam(dentro) + dentro;
    u8 *t = malloc(total), *p = t;
    if (!t) return GSS_S_FAILURE;
    *p++ = 0x60;
    p = der_len_put(p, dentro);
    *p++ = 0x06;
    p = der_len_put(p, oid->length);
    memcpy(p, oid->elements, oid->length); p += oid->length;
    if (input_token->length) memcpy(p, input_token->value, input_token->length);
    output_token->value = t; output_token->length = total;
    return GSS_S_COMPLETE;
}

OM_uint32 gss_decapsulate_token(const gss_buffer_desc *input_token, const gss_OID_desc *oid, gss_buffer_t output_token) {
    if (!output_token) return GSS_S_CALL_INACCESSIBLE_WRITE;
    buf_clear(output_token);
    if (!input_token || !oid) return GSS_S_CALL_INACCESSIBLE_READ;
    const u8 *p = input_token->value, *fim = p + input_token->length;
    size_t n, on;
    if (!p || p >= fim || *p++ != 0x60) return GSS_S_FAILURE;
    if (der_len_get(&p, fim, &n) || (size_t)(fim - p) != n) return GSS_S_FAILURE;
    if (p >= fim || *p++ != 0x06 || der_len_get(&p, fim, &on) || (size_t)(fim - p) < on) return GSS_S_FAILURE;
    gss_OID_desc lido = {(OM_uint32)on, (void *)p};
    if (!gss_oid_equal(&lido, oid)) return GSS_S_FAILURE;
    p += on;
    return buf_copy(output_token, p, (size_t)(fim - p));
}

/* ============================================================================================ mecanismos */
/* os atributos de cada mecanismo, o nome SASL, o nome e a descrição, e os tipos de nome: a tabela do GSS.framework do
 * macOS (lida com gss_inquire_attrs_for_mech / gss_inquire_saslname_for_mech / gss_inquire_names_for_mech) */
static gss_OID_desc *const at_krb5[] = {
    &__gss_c_ma_sasl_mech_name_oid_desc, &__gss_c_ma_mech_name_oid_desc, &__gss_c_ma_mech_description_oid_desc,
    &__gss_c_ma_mech_concrete_oid_desc, &__gss_c_ma_itok_framed_oid_desc, &__gss_c_ma_auth_init_oid_desc,
    &__gss_c_ma_auth_targ_oid_desc, &__gss_c_ma_auth_init_anon_oid_desc, &__gss_c_ma_deleg_cred_oid_desc,
    &__gss_c_ma_integ_prot_oid_desc, &__gss_c_ma_conf_prot_oid_desc, &__gss_c_ma_mic_oid_desc, &__gss_c_ma_wrap_oid_desc,
    &__gss_c_ma_prot_ready_oid_desc, &__gss_c_ma_replay_det_oid_desc, &__gss_c_ma_oos_det_oid_desc,
    &__gss_c_ma_cbindings_oid_desc, &__gss_c_ma_pfs_oid_desc, &__gss_c_ma_ctx_trans_oid_desc, 0,
};
static gss_OID_desc *const at_spnego[] = {
    &__gss_c_ma_sasl_mech_name_oid_desc, &__gss_c_ma_mech_name_oid_desc, &__gss_c_ma_mech_description_oid_desc,
    &__gss_c_ma_mech_nego_oid_desc, &__gss_c_ma_mech_pseudo_oid_desc, 0,
};
/* o NTLM do Heimdal lista as opções dele como atributos */
static gss_OID_desc *const at_ntlm[] = {
    &__gss_c_ntlm_v2_oid_desc, &__gss_c_ntlm_session_key_oid_desc, &__gss_c_ntlm_support_channelbindings_oid_desc,
    &__gss_c_ntlm_support_lm2_oid_desc, 0,
};
static gss_OID_desc *const at_nenhum[] = {0};
/* os atributos que o GSS conhece (known_mech_attrs), na ordem em que o macOS devolve */
static gss_OID_desc *const at_conhecidos[] = {
    &__gss_c_ma_sasl_mech_name_oid_desc, &__gss_c_ma_mech_name_oid_desc, &__gss_c_ma_mech_description_oid_desc,
    &__gss_c_ma_mech_concrete_oid_desc, &__gss_c_ma_itok_framed_oid_desc, &__gss_c_ma_auth_init_oid_desc,
    &__gss_c_ma_auth_targ_oid_desc, &__gss_c_ma_auth_init_anon_oid_desc, &__gss_c_ma_deleg_cred_oid_desc,
    &__gss_c_ma_integ_prot_oid_desc, &__gss_c_ma_conf_prot_oid_desc, &__gss_c_ma_mic_oid_desc, &__gss_c_ma_wrap_oid_desc,
    &__gss_c_ma_prot_ready_oid_desc, &__gss_c_ma_replay_det_oid_desc, &__gss_c_ma_oos_det_oid_desc,
    &__gss_c_ma_cbindings_oid_desc, &__gss_c_ma_pfs_oid_desc, &__gss_c_ma_ctx_trans_oid_desc,
    &__gss_c_ma_mech_nego_oid_desc, &__gss_c_ma_mech_pseudo_oid_desc, &__gss_c_ntlm_v2_oid_desc,
    &__gss_c_ntlm_session_key_oid_desc, &__gss_c_ntlm_support_channelbindings_oid_desc,
    &__gss_c_ntlm_support_lm2_oid_desc, 0,
};
static gss_OID_desc *const nt_krb5[] = {
    &__gss_c_nt_hostbased_service_oid_desc, &__gss_c_nt_hostbased_service_x_oid_desc, &__gss_krb5_nt_principal_oid_desc,
    &__gss_c_nt_user_name_oid_desc, &__gss_krb5_nt_principal_name_oid_desc, &__gss_krb5_nt_principal_name_referral_oid_desc,
    &__gss_c_nt_export_name_oid_desc, &__gss_c_nt_uuid_oid_desc, 0,
};
static gss_OID_desc *const nt_spnego[] = {&__gss_c_nt_hostbased_service_oid_desc, &__gss_c_nt_user_name_oid_desc, 0};
static gss_OID_desc *const nt_netlogon[] = {&__gss_netlogon_nt_netbios_dns_name_oid_desc, 0};
static gss_OID_desc *const nt_scram[] = {
    &__gss_c_nt_hostbased_service_oid_desc, &__gss_c_nt_user_name_oid_desc, &__gss_c_nt_export_name_oid_desc, 0,
};
static gss_OID_desc *const nt_ntlm[] = {
    &__gss_c_nt_anonymous_oid_desc, &__gss_c_nt_hostbased_service_oid_desc, &__gss_c_nt_user_name_oid_desc,
    &__gss_c_nt_ntlm_oid_desc, &__gss_c_nt_export_name_oid_desc, 0,
};
static gss_OID_desc *const nt_pku2u[] = {
    &__gss_c_nt_hostbased_service_oid_desc, &__gss_c_nt_hostbased_service_x_oid_desc, &__gss_c_nt_user_name_oid_desc,
    &__gss_krb5_nt_principal_name_oid_desc, &__gss_c_nt_dn_oid_desc, &__gss_c_nt_export_name_oid_desc,
    &__gss_c_nt_uuid_oid_desc, 0,
};
static gss_OID_desc *const nt_iakerb[] = {
    &__gss_c_nt_hostbased_service_oid_desc, &__gss_c_nt_hostbased_service_x_oid_desc, &__gss_c_nt_user_name_oid_desc,
    &__gss_krb5_nt_principal_name_oid_desc, &__gss_krb5_nt_principal_name_referral_oid_desc,
    &__gss_c_nt_export_name_oid_desc, &__gss_c_nt_uuid_oid_desc, 0,
};

typedef struct {
    gss_OID_desc *oid;
    gss_OID_desc *const *attrs, *const *nomes;
    const char *sasl, *nome, *descr;               /* NULL = o mecanismo não tem */
    const char *curto;                             /* o nome do mecanismo no userInfo de GSSCreateError */
} mech_t;
static const mech_t g_mechs[] = {
    {&__gss_krb5_mechanism_oid_desc, at_krb5, nt_krb5, "GS2-KRB5", "KRB5", "Heimdal Kerberos 5 mech", "krb5"},
    {&__gss_spnego_mechanism_oid_desc, at_spnego, nt_spnego, "SPNEGO", "SPNEGO", "Heimdal SPNEGO Mechanism", "SPNEGO"},
    {&__gss_netlogon_mechanism_oid_desc, at_nenhum, nt_netlogon, 0, 0, 0, 0},
    {&__gss_scram_mechanism_oid_desc, at_nenhum, nt_scram, 0, 0, 0, 0},
    {&__gss_ntlm_mechanism_oid_desc, at_ntlm, nt_ntlm, 0, 0, 0, "NTLM"},
    {&g_pku2u_anunciado, at_nenhum, nt_pku2u, 0, 0, 0, 0},
    {&__gss_iakerb_mechanism_oid_desc, at_nenhum, nt_iakerb, 0, 0, 0, "iakerb"},
};
#define N_MECHS (int)(sizeof g_mechs / sizeof *g_mechs)
static const mech_t *mech_achar(const gss_OID_desc *oid) {
    if (!oid) return 0;
    for (int i = 0; i < N_MECHS; i++) if (gss_oid_equal(g_mechs[i].oid, oid)) return &g_mechs[i];
    return 0;
}
static int lista_tem(gss_OID_desc *const *l, const gss_OID_desc *o) {
    for (; *l; l++) if (gss_oid_equal(*l, o)) return 1;
    return 0;
}
static OM_uint32 set_de_lista(OM_uint32 *mi, gss_OID_desc *const *l, gss_OID_set *out) {
    OM_uint32 r = gss_create_empty_oid_set(mi, out);
    if (r) return r;
    for (; *l; l++) if ((r = gss_add_oid_set_member(mi, *l, out))) return r;
    return GSS_S_COMPLETE;
}

OM_uint32 gss_inquire_attrs_for_mech(OM_uint32 *mi, const gss_OID_desc *mech, gss_OID_set *mech_attr, gss_OID_set *known_mech_attrs) {
    mi_set(mi, 0);
    if (mech_attr) *mech_attr = 0;
    if (known_mech_attrs) *known_mech_attrs = 0;
    const mech_t *m = mech_achar(mech);
    if (!m) return GSS_S_BAD_MECH;
    OM_uint32 r;
    if (mech_attr && (r = set_de_lista(mi, m->attrs, mech_attr))) return r;
    if (known_mech_attrs && (r = set_de_lista(mi, at_conhecidos, known_mech_attrs))) return r;
    return GSS_S_COMPLETE;
}

/* nome, descrição curta e longa de cada atributo (RFC 5587 e as extensões do Heimdal), como o macOS mostra */
static const struct { gss_OID_desc *oid; const char *nome, *curta, *longa; } g_attr_txt[] = {
    {&__gss_c_ma_sasl_mech_name_oid_desc, "GSS_C_MA_SASL_MECH_NAME", "SASL mechanism name", "The name of the SASL mechanism"},
    {&__gss_c_ma_mech_name_oid_desc, "GSS_C_MA_MECH_NAME", "GSS mech name", "The name of the GSS-API mechanism"},
    {&__gss_c_ma_mech_description_oid_desc, "GSS_C_MA_MECH_DESCRIPTION", "Mech description", "The long description of the mechanism"},
    {&__gss_c_ma_mech_concrete_oid_desc, "GSS_C_MA_MECH_CONCRETE", "concrete-mech",
     "Indicates that a mech is neither a pseudo-mechanism nor a composite mechanism"},
    {&__gss_c_ma_mech_pseudo_oid_desc, "GSS_C_MA_MECH_PSEUDO", "pseudo-mech", ""},
    {&__gss_c_ma_mech_composite_oid_desc, "GSS_C_MA_MECH_COMPOSITE", "composite-mech", ""},
    {&__gss_c_ma_mech_nego_oid_desc, "GSS_C_MA_MECH_NEGO", "mech-negotiation-mech", ""},
    {&__gss_c_ma_mech_glue_oid_desc, "GSS_C_MA_MECH_GLUE", "mech-glue", ""},
    {&__gss_c_ma_not_mech_oid_desc, "GSS_C_MA_NOT_MECH", "not-mech", ""},
    {&__gss_c_ma_deprecated_oid_desc, "GSS_C_MA_DEPRECATED", "mech-deprecated", ""},
    {&__gss_c_ma_not_dflt_mech_oid_desc, "GSS_C_MA_NOT_DFLT_MECH", "mech-not-default", ""},
    {&__gss_c_ma_itok_framed_oid_desc, "GSS_C_MA_ITOK_FRAMED", "initial-is-framed", ""},
    {&__gss_c_ma_auth_init_oid_desc, "GSS_C_MA_AUTH_INIT", "auth-init-princ", ""},
    {&__gss_c_ma_auth_targ_oid_desc, "GSS_C_MA_AUTH_TARG", "auth-targ-princ", ""},
    {&__gss_c_ma_auth_init_init_oid_desc, "GSS_C_MA_AUTH_INIT_INIT", "auth-init-princ-initial", ""},
    {&__gss_c_ma_auth_targ_init_oid_desc, "GSS_C_MA_AUTH_TARG_INIT", "auth-targ-princ-initial", ""},
    {&__gss_c_ma_auth_init_anon_oid_desc, "GSS_C_MA_AUTH_INIT_ANON", "auth-init-princ-anon", ""},
    {&__gss_c_ma_auth_targ_anon_oid_desc, "GSS_C_MA_AUTH_TARG_ANON", "auth-targ-princ-anon", ""},
    {&__gss_c_ma_deleg_cred_oid_desc, "GSS_C_MA_DELEG_CRED", "deleg-cred", ""},
    {&__gss_c_ma_integ_prot_oid_desc, "GSS_C_MA_INTEG_PROT", "integ-prot", ""},
    {&__gss_c_ma_conf_prot_oid_desc, "GSS_C_MA_CONF_PROT", "conf-prot", ""},
    {&__gss_c_ma_mic_oid_desc, "GSS_C_MA_MIC", "mic", ""},
    {&__gss_c_ma_wrap_oid_desc, "GSS_C_MA_WRAP", "wrap", ""},
    {&__gss_c_ma_prot_ready_oid_desc, "GSS_C_MA_PROT_READY", "prot-ready", ""},
    {&__gss_c_ma_replay_det_oid_desc, "GSS_C_MA_REPLAY_DET", "replay-detection", ""},
    {&__gss_c_ma_oos_det_oid_desc, "GSS_C_MA_OOS_DET", "oos-detection", ""},
    {&__gss_c_ma_cbindings_oid_desc, "GSS_C_MA_CBINDINGS", "channel-bindings", ""},
    {&__gss_c_ma_pfs_oid_desc, "GSS_C_MA_PFS", "pfs", ""},
    {&__gss_c_ma_compress_oid_desc, "GSS_C_MA_COMPRESS", "compress", ""},
    {&__gss_c_ma_ctx_trans_oid_desc, "GSS_C_MA_CTX_TRANS", "context-transfer", ""},
};

OM_uint32 gss_display_mech_attr(OM_uint32 *mi, const gss_OID_desc *mech_attr, gss_buffer_t name, gss_buffer_t short_desc, gss_buffer_t long_desc) {
    mi_set(mi, 0);
    buf_clear(name); buf_clear(short_desc); buf_clear(long_desc);
    if (!mech_attr) return GSS_S_BAD_MECH_ATTR;
    for (size_t i = 0; i < sizeof g_attr_txt / sizeof *g_attr_txt; i++) {
        if (!gss_oid_equal(g_attr_txt[i].oid, mech_attr)) continue;
        if (buf_str(name, g_attr_txt[i].nome) || buf_str(short_desc, g_attr_txt[i].curta) || buf_str(long_desc, g_attr_txt[i].longa)) {
            mi_set(mi, ENOMEM_);
            return GSS_S_FAILURE;
        }
        return GSS_S_COMPLETE;
    }
    return GSS_S_BAD_MECH_ATTR;
}

OM_uint32 gss_indicate_mechs_by_attrs(OM_uint32 *mi, const gss_OID_set_desc *desired, const gss_OID_set_desc *except,
                                      const gss_OID_set_desc *critical, gss_OID_set *mechs) {
    mi_set(mi, 0);
    if (!mechs) return GSS_S_CALL_INACCESSIBLE_WRITE;
    *mechs = 0;
    OM_uint32 r = gss_create_empty_oid_set(mi, mechs);
    if (r) return r;
    for (int i = 0; i < N_MECHS; i++) {
        const mech_t *m = &g_mechs[i];
        int ok = 1;
        for (size_t k = 0; ok && desired && k < desired->count; k++) ok = lista_tem(m->attrs, &desired->elements[k]);
        for (size_t k = 0; ok && except && k < except->count; k++) ok = !lista_tem(m->attrs, &except->elements[k]);
        /* um atributo crítico que o mecanismo não conhece o tira da lista (RFC 5587 3.4.2) */
        for (size_t k = 0; ok && critical && k < critical->count; k++) ok = lista_tem(at_conhecidos, &critical->elements[k]);
        if (ok && (r = gss_add_oid_set_member(mi, m->oid, mechs))) return r;
    }
    return GSS_S_COMPLETE;
}

/* RFC 5801: o macOS responde COMPLETE com buffers vazios para o mecanismo sem nome SASL */
OM_uint32 gss_inquire_saslname_for_mech(OM_uint32 *mi, const gss_OID desired_mech, gss_buffer_t sasl_mech_name,
                                        gss_buffer_t mech_name, gss_buffer_t mech_description) {
    mi_set(mi, 0);
    buf_clear(sasl_mech_name); buf_clear(mech_name); buf_clear(mech_description);
    const mech_t *m = mech_achar(desired_mech);
    if (!m || !m->sasl) return GSS_S_COMPLETE;
    if (buf_str(sasl_mech_name, m->sasl) || buf_str(mech_name, m->nome) || buf_str(mech_description, m->descr)) {
        mi_set(mi, ENOMEM_);
        return GSS_S_FAILURE;
    }
    return GSS_S_COMPLETE;
}

OM_uint32 gss_inquire_mech_for_saslname(OM_uint32 *mi, const gss_buffer_t sasl_mech_name, gss_OID *mech_type) {
    mi_set(mi, 0);
    if (mech_type) *mech_type = 0;
    if (!sasl_mech_name || !sasl_mech_name->value) return GSS_S_BAD_MECH;
    for (int i = 0; i < N_MECHS; i++) {
        const char *s = g_mechs[i].sasl;
        if (s && strlen(s) == sasl_mech_name->length && !memcmp(s, sasl_mech_name->value, sasl_mech_name->length)) {
            if (mech_type) *mech_type = g_mechs[i].oid;
            return GSS_S_COMPLETE;
        }
    }
    return GSS_S_BAD_MECH;
}

OM_uint32 gss_inquire_names_for_mech(OM_uint32 *mi, const gss_OID_desc *mechanism, gss_OID_set *name_types) {
    mi_set(mi, 0);
    if (!name_types) return GSS_S_CALL_INACCESSIBLE_WRITE;
    *name_types = 0;
    const mech_t *m = mech_achar(mechanism);
    if (!m) return GSS_S_BAD_MECH;
    return set_de_lista(mi, m->nomes, name_types);
}

/* ============================================================================================ nomes */
/* gss_import_name nunca produz um nome no mOS (vscode_media.c): todo gss_name_t que chega aqui é inválido */
OM_uint32 gss_canonicalize_name(OM_uint32 *mi, const gss_name_t input_name, const gss_OID mech_type, gss_name_t *output_name) {
    mi_set(mi, 0);
    if (output_name) *output_name = 0;
    (void)input_name; (void)mech_type;
    return GSS_S_BAD_NAME;
}
OM_uint32 gss_duplicate_name(OM_uint32 *mi, const gss_name_t src_name, gss_name_t *dest_name) {
    mi_set(mi, 0);
    if (dest_name) *dest_name = 0;
    (void)src_name;
    return GSS_S_BAD_NAME;
}
OM_uint32 gss_inquire_mechs_for_name(OM_uint32 *mi, const gss_name_t input_name, gss_OID_set *mech_types) {
    mi_set(mi, 0);
    if (mech_types) *mech_types = 0;
    (void)input_name;
    return GSS_S_BAD_NAME;
}
OM_uint32 gss_inquire_name(OM_uint32 *mi, gss_name_t input_name, int *name_is_MN, gss_OID *MN_mech, gss_buffer_set_t *attrs) {
    mi_set(mi, 0);
    if (name_is_MN) *name_is_MN = 0;
    if (MN_mech) *MN_mech = 0;
    if (attrs) *attrs = 0;
    (void)input_name;
    return GSS_S_BAD_NAME;
}
/* sem nome válido não há usuário autorizado */
int gss_userok(const gss_name_t name, const char *user) { (void)name; (void)user; return 0; }

/* ============================================================================================ CFError */
static void *cfs(const char *s) { return CFStringCreateWithCString(0, s, UTF8_); }
static void dict_num(void *d, const char *k, long long v) {
    void *ks = cfs(k), *n = CFNumberCreate(0, 4 /* kCFNumberSInt64Type */, &v);
    if (ks && n) CFDictionarySetValue(d, ks, n);
    if (ks) CFRelease(ks);
    if (n) CFRelease(n);
}
static void dict_str(void *d, const char *k, const char *v) {
    void *ks = cfs(k), *vs = cfs(v);
    if (ks && vs) CFDictionarySetValue(d, ks, vs);
    if (ks) CFRelease(ks);
    if (vs) CFRelease(vs);
}
/* domínio org.h5l.GSS, código = status maior; no userInfo, a descrição do status menor, o mecanismo (nome curto e
 * OID em texto) e os dois códigos, com as chaves que o GSS do macOS usa */
void *GSSCreateError(const gss_OID_desc *mech, OM_uint32 major_status, OM_uint32 minor_status) {
    void *d = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    if (!d) return 0;
    char txt[128];
    const char *km = 0;
    i32 sm = (i32)minor_status;
    if (sm <= -1765328384 + 255 && sm >= -1765328384) km = error_message(sm);    /* tabela de erros do krb5 */
    if (km && *km) snprintf(txt, sizeof txt, "%s", km);
    else snprintf(txt, sizeof txt, "Unknown minor status: %u", minor_status);
    dict_str(d, "NSDescription", txt);
    dict_num(d, "kGSSMajorErrorCode", major_status);
    dict_num(d, "kGSSMinorErrorCode", minor_status);
    const mech_t *m = mech_achar(mech);
    dict_str(d, "kGSSMechanism", m && m->curto ? m->curto : "no mech given");
    if (mech && mech->length && mech->elements && oid_texto(mech, txt, sizeof txt) >= 0) dict_str(d, "kGSSMechanismOID", txt);
    void *dom = cfs("org.h5l.GSS");
    void *e = CFErrorCreate(0, dom, (long)major_status, d);
    if (dom) CFRelease(dom);
    CFRelease(d);
    return e;
}

/* ============================================================================================ credenciais */
/* não há servidor de credenciais no mOS: nenhuma credencial existe (o mesmo que vscode_media.c responde) */
void *GSSCreateCredentialFromUUID(const void *uuid) { (void)uuid; return 0; }

OM_uint32 gss_add_cred(OM_uint32 *mi, const gss_cred_id_t input_cred_handle, const gss_name_t desired_name,
                       const gss_OID desired_mech, int cred_usage, OM_uint32 initiator_time_req, OM_uint32 acceptor_time_req,
                       gss_cred_id_t *output_cred_handle, gss_OID_set *actual_mechs, OM_uint32 *initiator_time_rec,
                       OM_uint32 *acceptor_time_rec) {
    (void)input_cred_handle; (void)desired_name; (void)cred_usage; (void)initiator_time_req; (void)acceptor_time_req;
    mi_set(mi, 0);
    if (output_cred_handle) *output_cred_handle = 0;
    if (actual_mechs) *actual_mechs = 0;
    if (initiator_time_rec) *initiator_time_rec = 0;
    if (acceptor_time_rec) *acceptor_time_rec = 0;
    if (desired_mech && !mech_achar(desired_mech)) return GSS_S_BAD_MECH;
    return GSS_S_NO_CRED;
}

OM_uint32 gss_inquire_cred_by_mech(OM_uint32 *mi, const gss_cred_id_t cred_handle, const gss_OID mech_type, gss_name_t *cred_name,
                                   OM_uint32 *initiator_lifetime, OM_uint32 *acceptor_lifetime, int *cred_usage) {
    (void)cred_handle;
    mi_set(mi, 0);
    if (cred_name) *cred_name = 0;
    if (initiator_lifetime) *initiator_lifetime = 0;
    if (acceptor_lifetime) *acceptor_lifetime = 0;
    if (cred_usage) *cred_usage = 0;
    if (!mech_achar(mech_type)) return GSS_S_BAD_MECH;
    return GSS_S_NO_CRED;
}

OM_uint32 gss_export_cred(OM_uint32 *mi, gss_cred_id_t cred_handle, gss_buffer_t token) {
    (void)cred_handle;
    mi_set(mi, 0);
    buf_clear(token);
    return GSS_S_NO_CRED;
}

/* o token de gss_export_cred é uma sequência de (OID do mecanismo com 4 bytes de tamanho, dados do mecanismo) */
OM_uint32 gss_import_cred(OM_uint32 *mi, gss_buffer_t token, gss_cred_id_t *cred_handle) {
    mi_set(mi, 0);
    if (cred_handle) *cred_handle = 0;
    if (!token || !token->value || token->length < 4) return GSS_S_DEFECTIVE_TOKEN;
    const u8 *p = token->value;
    u32 n = (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3];
    if (n > token->length - 4) return GSS_S_DEFECTIVE_TOKEN;
    gss_OID_desc mech = {n, (void *)(p + 4)};
    if (!mech_achar(&mech)) return GSS_S_BAD_MECH;
    return GSS_S_NO_CRED;                            /* o cache a que o token se refere não existe aqui */
}

OM_uint32 gss_set_cred_option(OM_uint32 *mi, gss_cred_id_t *cred_handle, const gss_OID object, const gss_buffer_t value) {
    (void)cred_handle; (void)object; (void)value;
    mi_set(mi, EINVAL_);                             /* nenhum mecanismo aceitou a opção */
    return GSS_S_FAILURE;
}

/* sem credenciais, o iterador só recebe a chamada final (NULL, NULL), como no macOS */
OM_uint32 gss_iter_creds_f(OM_uint32 *min_stat, OM_uint32 flags, const gss_OID_desc *mech, void *userctx,
                           void (*useriter)(void *, gss_OID, gss_cred_id_t)) {
    (void)min_stat; (void)flags; (void)mech;
    if (useriter) useriter(userctx, 0, 0);
    return GSS_S_COMPLETE;
}

OM_uint32 gss_aapl_change_password(const gss_name_t name, const gss_OID_desc *mech, const void *attributes, void **error) {
    (void)name; (void)attributes;
    if (error) *error = GSSCreateError(mech, GSS_S_BAD_NAME, 0);
    return GSS_S_BAD_NAME;
}

/* ============================================================================================ contextos */
/* gss_init_sec_context/gss_accept_sec_context nunca completam no mOS: todo gss_ctx_id_t aqui é GSS_C_NO_CONTEXT */
OM_uint32 gss_context_time(OM_uint32 *mi, const gss_ctx_id_t context_handle, OM_uint32 *time_rec) {
    (void)context_handle;
    mi_set(mi, 0);
    if (time_rec) *time_rec = 0;
    return GSS_S_NO_CONTEXT;
}
OM_uint32 gss_export_sec_context(OM_uint32 *mi, gss_ctx_id_t *context_handle, gss_buffer_t interprocess_token) {
    (void)context_handle;
    mi_set(mi, 0);
    buf_clear(interprocess_token);
    return GSS_S_NO_CONTEXT;
}
/* o token interprocesso traz 2 bytes de tamanho, o OID do mecanismo e o estado do mecanismo */
OM_uint32 gss_import_sec_context(OM_uint32 *mi, const gss_buffer_t interprocess_token, gss_ctx_id_t *context_handle) {
    mi_set(mi, 0);
    if (context_handle) *context_handle = 0;
    if (!interprocess_token || !interprocess_token->value || interprocess_token->length < 2) return GSS_S_DEFECTIVE_TOKEN;
    const u8 *p = interprocess_token->value;
    size_t n = (size_t)p[0] << 8 | p[1];
    if (n > interprocess_token->length - 2) return GSS_S_DEFECTIVE_TOKEN;
    gss_OID_desc mech = {(OM_uint32)n, (void *)(p + 2)};
    if (!mech_achar(&mech)) return GSS_S_DEFECTIVE_TOKEN;
    return GSS_S_FAILURE;                            /* o mecanismo não reconhece o estado: nenhum contexto foi exportado */
}
OM_uint32 gss_process_context_token(OM_uint32 *mi, const gss_ctx_id_t context_handle, const gss_buffer_t token_buffer) {
    (void)context_handle; (void)token_buffer;
    mi_set(mi, 0);
    return GSS_S_NO_CONTEXT;
}
OM_uint32 gss_pseudo_random(OM_uint32 *mi, gss_ctx_id_t context, int prf_key, const gss_buffer_t prf_in, long desired_output_len, gss_buffer_t prf_out) {
    (void)context; (void)prf_key; (void)prf_in; (void)desired_output_len;
    mi_set(mi, 0);
    buf_clear(prf_out);
    return GSS_S_NO_CONTEXT;
}
OM_uint32 gss_wrap_size_limit(OM_uint32 *mi, const gss_ctx_id_t context_handle, int conf_req_flag, OM_uint32 qop_req,
                              OM_uint32 req_output_size, OM_uint32 *max_input_size) {
    (void)context_handle; (void)conf_req_flag; (void)qop_req; (void)req_output_size;
    mi_set(mi, 0);
    if (max_input_size) *max_input_size = 0;
    return GSS_S_NO_CONTEXT;
}
OM_uint32 gss_inquire_sec_context_by_oid(OM_uint32 *mi, const gss_ctx_id_t context_handle, const gss_OID desired_object, gss_buffer_set_t *data_set) {
    (void)context_handle; (void)desired_object;
    mi_set(mi, 0);
    if (data_set) *data_set = 0;
    return GSS_S_NO_CONTEXT;
}
OM_uint32 gss_set_sec_context_option(OM_uint32 *mi, gss_ctx_id_t *context_handle, const gss_OID object, const gss_buffer_t value) {
    (void)context_handle; (void)object; (void)value;
    mi_set(mi, 0);
    return GSS_S_NO_CONTEXT;
}

/* as chamadas da GSS-API v1: o macOS as repassa para as da v2 */
OM_uint32 gss_seal(OM_uint32 *mi, gss_ctx_id_t ctx, int conf_req_flag, int qop_req, gss_buffer_t in, int *conf_state, gss_buffer_t out) {
    return gss_wrap(mi, ctx, conf_req_flag, (OM_uint32)qop_req, in, conf_state, out);
}
OM_uint32 gss_unseal(OM_uint32 *mi, gss_ctx_id_t ctx, gss_buffer_t in, gss_buffer_t out, int *conf_state, int *qop_state) {
    OM_uint32 q = 0, r = gss_unwrap(mi, ctx, in, out, conf_state, &q);
    if (qop_state) *qop_state = (int)q;
    return r;
}
OM_uint32 gss_sign(OM_uint32 *mi, gss_ctx_id_t ctx, int qop_req, gss_buffer_t message_buffer, gss_buffer_t message_token) {
    return gss_get_mic(mi, ctx, (OM_uint32)qop_req, message_buffer, message_token);
}
OM_uint32 gss_verify(OM_uint32 *mi, gss_ctx_id_t ctx, gss_buffer_t message_buffer, gss_buffer_t token_buffer, int *qop_state) {
    OM_uint32 q = 0, r = gss_verify_mic(mi, ctx, message_buffer, token_buffer, &q);
    if (qop_state) *qop_state = (int)q;
    return r;
}

/* ============================================================================================ extensões do krb5 */
typedef struct { OM_uint32 type, length; void *data; } lucid_key_t;
typedef struct {
    OM_uint32 version, initiate, endtime;
    u64 send_seq, recv_seq;
    OM_uint32 protocol;
    struct { OM_uint32 sign_alg, seal_alg; lucid_key_t ctx_key; } rfc1964_kd;
    struct { OM_uint32 have_acceptor_subkey; lucid_key_t ctx_key, acceptor_subkey; } cfx_kd;
} lucid_v1_t;

OM_uint32 gss_krb5_export_lucid_sec_context(OM_uint32 *mi, gss_ctx_id_t *context_handle, OM_uint32 version, void **rctx) {
    (void)version;
    if (rctx) *rctx = 0;
    mi_set(mi, EINVAL_);
    if (context_handle && *context_handle) *context_handle = 0;
    return GSS_S_FAILURE;                            /* sem contexto não há o que exportar */
}

static void apaga_chave(lucid_key_t *k) {
    if (k->data) { memset(k->data, 0, k->length); free(k->data); }
    k->data = 0; k->length = 0;
}
OM_uint32 gss_krb5_free_lucid_sec_context(OM_uint32 *mi, void *c) {
    mi_set(mi, 0);
    lucid_v1_t *l = c;
    if (!l) { mi_set(mi, EINVAL_); return GSS_S_FAILURE; }
    if (l->version != 1) { mi_set(mi, EINVAL_); return GSS_S_FAILURE; }
    apaga_chave(&l->rfc1964_kd.ctx_key);
    apaga_chave(&l->cfx_kd.ctx_key);
    apaga_chave(&l->cfx_kd.acceptor_subkey);
    memset(l, 0, sizeof *l);
    free(l);
    return GSS_S_COMPLETE;
}

OM_uint32 apple_gss_krb5_export_authdata_if_relevant_context(OM_uint32 *mi, gss_ctx_id_t *context_handle, OM_uint32 version, void **kctx) {
    (void)context_handle; (void)version;
    if (kctx) *kctx = 0;
    mi_set(mi, EINVAL_);
    return GSS_S_FAILURE;
}
OM_uint32 apple_gss_krb5_free_authdata_if_relevant(OM_uint32 *mi, void *kctx) {
    mi_set(mi, 0);
    lucid_key_t *a = kctx;                           /* apple_gss_krb5_authdata_if_relevant: tipo, tamanho, dados */
    if (!a) { mi_set(mi, EINVAL_); return GSS_S_FAILURE; }
    apaga_chave(a);
    free(a);
    return GSS_S_COMPLETE;
}

OM_uint32 gss_krb5_get_tkt_flags(OM_uint32 *mi, gss_ctx_id_t context_handle, i32 *ticket_flags) {
    (void)context_handle; (void)mi; (void)ticket_flags;
    return GSS_S_NO_CONTEXT;                         /* o macOS não toca no status menor nem nas flags */
}

OM_uint32 gsskrb5_extract_authz_data_from_sec_context(OM_uint32 *mi, gss_ctx_id_t context_handle, int ad_type, gss_buffer_t ad_data) {
    (void)context_handle; (void)ad_type;
    buf_clear(ad_data);
    mi_set(mi, EINVAL_);
    return GSS_S_FAILURE;
}

OM_uint32 gss_krb5_set_allowable_enctypes(OM_uint32 *mi, gss_cred_id_t cred, OM_uint32 num_enctypes, i32 *enctypes) {
    (void)cred; (void)num_enctypes; (void)enctypes;
    mi_set(mi, 0);
    return GSS_S_FAILURE;                            /* nenhuma credencial para restringir */
}

/* gss_krb5_copy_ccache = gss_inquire_cred_by_oid(cred, GSS_KRB5_COPY_CCACHE_X): sem credencial, o erro dela */
OM_uint32 gss_krb5_copy_ccache(OM_uint32 *mi, gss_cred_id_t cred, void *out_ccache) {
    gss_buffer_set_t set = 0;
    (void)out_ccache;
    return gss_inquire_cred_by_oid(mi, cred, &__gss_krb5_copy_ccache_x_oid_desc, &set);
}

/* o cache que o mecanismo krb5 da GSS usa; o macOS não devolve o nome anterior (out_name volta NULL) */
static char g_gss_ccname[1024];
OM_uint32 gss_krb5_ccache_name(OM_uint32 *mi, const char *name, const char **out_name) {
    mi_set(mi, 0);
    if (out_name) *out_name = 0;
    if (name) strlcpy(g_gss_ccname, name, sizeof g_gss_ccname);
    else g_gss_ccname[0] = 0;
    return GSS_S_COMPLETE;
}

/* GSS_KRB5_UI_ALLOW (1) / DENY (2) liga e desliga os pedidos de senha do mecanismo krb5; PROBE (3) só consulta.
 * O macOS responde COMPLETE sem tocar no status menor */
static int g_gss_krb5_ui = 1;
OM_uint32 gss_krb5_ui(OM_uint32 *mi, OM_uint32 flag) {
    (void)mi;
    if (flag == 1) g_gss_krb5_ui = 1;
    else if (flag == 2) g_gss_krb5_ui = 0;
    return GSS_S_COMPLETE;
}

/* a keytab de aceitação: precisa existir e ser legível pelo krb5 */
static char g_gss_acceptor[1024];
OM_uint32 krb5_gss_register_acceptor_identity(const char *identity) {
    if (!identity || !*identity) return GSS_S_FAILURE;
    char nome[1040];
    if (strchr(identity, ':')) strlcpy(nome, identity, sizeof nome);
    else snprintf(nome, sizeof nome, "FILE:%s", identity);
    krb5_context ctx = 0;
    if (krb5_init_context(&ctx)) return GSS_S_FAILURE;
    krb5_keytab kt = 0;
    i32 r = krb5_kt_resolve(ctx, nome, &kt);
    if (!r) krb5_kt_close(ctx, kt);
    krb5_free_context(ctx);
    if (r) return GSS_S_FAILURE;
    strlcpy(g_gss_acceptor, nome, sizeof g_gss_acceptor);
    return GSS_S_COMPLETE;
}
/* o nome do Heimdal (o header do Kerberos.framework faz dele um #define do de cima) */
OM_uint32 gsskrb5_register_acceptor_identity(const char *identity) { return krb5_gss_register_acceptor_identity(identity); }
