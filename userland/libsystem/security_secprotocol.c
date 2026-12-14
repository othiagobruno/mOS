/*
 * mOS libSystem — o resto da API sec_protocol_* e sec_identity_* do Security (SecProtocolOptions.h,
 * SecProtocolMetadata.h, SecProtocolObject.h). Os objetos são os de nwnet.c (OS_sec_protocol_options e
 * OS_sec_protocol_metadata), e o TLS de verdade é o do kernel; este arquivo só usa as funções exportadas de lá.
 *
 * Opções: os ajustes que o motor TLS do kernel não expõe (OCSP grampeado, SCT, retomada, renegociação, ECH, PSK, DH,
 * bloco de troca de chave) ficam guardados no próprio objeto (objeto associado, solto junto com ele) e os getters os
 * devolvem; o handshake segue com o que o kernel faz (TLS 1.2/1.3, tíquetes, sem renegociação, sem 0-RTT, sem PSK
 * externo). Os padrões de versão são os mesmos que nwnet.c põe numa opção nova (mín. TLS 1.2, máx. TLS 1.3).
 * Metadados: protocolo, nome do servidor, suíte e a chave do par saem da conexão pronta (cadeia do par). Segredos
 * exportados (RFC 5705/8446) não saem: o kernel não entrega o segredo mestre, então create_secret devolve NULL.
 */
#include "libc.h"

typedef void *id;
typedef struct cx_class cx_class_t;
cx_class_t *object_getClass(id o);
id objc_retain(id o);
void objc_release(id o);
void objc_setAssociatedObject(id o, const void *k, id v, u64 policy);
id objc_getAssociatedObject(id o, const void *k);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
extern void *kCFBooleanTrue, *kCFBooleanFalse;
id CFRetain(id o);
void CFRelease(id o);
u64 CFGetTypeID(id o);
u64 CFArrayGetTypeID(void);
u64 CFDataGetTypeID(void);
long CFArrayGetCount(id a);
id CFArrayGetValueAtIndex(id a, long i);
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id a, id v);
extern const char kCFTypeArrayCallBacks[];
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
id SecCertificateCopyData(id cert);
id SecCertificateCopyKey(id cert);
id SecKeyCopyExternalRepresentation(id key, id *err);
void *dispatch_data_create(const void *buf, size_t n, void *queue, void *destructor);
void *sec_certificate_create(id cert);
void sec_release(void *o);

extern cx_class_t sp_opts_cls __asm__("OBJC_CLASS_$_OS_sec_protocol_options");
extern cx_class_t sp_meta_cls __asm__("OBJC_CLASS_$_OS_sec_protocol_metadata");
static int is_opts(void *o) { return o && object_getClass((id)o) == &sp_opts_cls; }
static int is_meta(void *m) { return m && object_getClass((id)m) == &sp_meta_cls; }

/* funções de nwnet.c */
void sec_protocol_options_append_tls_ciphersuite(void *o, int s);
void sec_protocol_options_append_tls_ciphersuite_group(void *o, int g);
void sec_protocol_options_set_peer_authentication_required(void *o, u8 v);
const char *sec_protocol_metadata_get_negotiated_protocol(void *m);
const char *sec_protocol_metadata_get_server_name(void *m);
int sec_protocol_metadata_get_negotiated_tls_ciphersuite(void *m);
u8 sec_protocol_metadata_access_peer_certificate_chain(void *m, void *blk);

/* ================================================================ opções */
enum { tls_protocol_version_TLSv12 = 0x0303, tls_protocol_version_TLSv13 = 0x0304, tls_protocol_version_DTLSv12 = 0xFEFD };
int sec_protocol_options_get_default_min_tls_protocol_version(void) { return tls_protocol_version_TLSv12; }
int sec_protocol_options_get_default_max_tls_protocol_version(void) { return tls_protocol_version_TLSv13; }
int sec_protocol_options_get_default_min_dtls_protocol_version(void) { return tls_protocol_version_DTLSv12; }
int sec_protocol_options_get_default_max_dtls_protocol_version(void) { return tls_protocol_version_DTLSv12; }

/* as suítes: o mesmo caminho das append_* de nwnet.c (SSLCipherSuite e tls_ciphersuite_t têm os mesmos números) */
void sec_protocol_options_add_tls_ciphersuite(void *o, u16 suite) { sec_protocol_options_append_tls_ciphersuite(o, suite); }
void sec_protocol_options_add_tls_ciphersuite_group(void *o, int group) { sec_protocol_options_append_tls_ciphersuite_group(o, group); }

/* chaves dos objetos associados (o endereço é a chave) */
static const char k_ocsp, k_sct, k_resume, k_reneg, k_fallback, k_ech, k_quic_legacy, k_peer_opt, k_dh, k_psk_hint,
    k_keyupd, k_keyupd_q, k_psksel, k_psksel_q;
#define RETAIN_NONATOMIC 1
static void set_flag(void *o, const char *k, u8 v) { if (is_opts(o)) objc_setAssociatedObject((id)o, k, v ? kCFBooleanTrue : kCFBooleanFalse, RETAIN_NONATOMIC); }
static int get_flag(void *o, const char *k, int dflt) {
    id n = is_opts(o) ? objc_getAssociatedObject((id)o, k) : 0;
    return n ? n == kCFBooleanTrue : dflt;
}
void sec_protocol_options_set_tls_ocsp_enabled(void *o, u8 v) { set_flag(o, &k_ocsp, v); }
void sec_protocol_options_set_tls_sct_enabled(void *o, u8 v) { set_flag(o, &k_sct, v); }
void sec_protocol_options_set_tls_resumption_enabled(void *o, u8 v) { set_flag(o, &k_resume, v); }
void sec_protocol_options_set_tls_renegotiation_enabled(void *o, u8 v) { set_flag(o, &k_reneg, v); }
void sec_protocol_options_set_tls_is_fallback_attempt(void *o, u8 v) { set_flag(o, &k_fallback, v); }
void sec_protocol_options_set_enable_encrypted_client_hello(void *o, u8 v) { set_flag(o, &k_ech, v); }
u8 sec_protocol_options_get_enable_encrypted_client_hello(void *o) { return (u8)get_flag(o, &k_ech, 0); }
void sec_protocol_options_set_quic_use_legacy_codepoint(void *o, u8 v) { set_flag(o, &k_quic_legacy, v); }
u8 sec_protocol_options_get_quic_use_legacy_codepoint(void *o) { return (u8)get_flag(o, &k_quic_legacy, 1); }   /* padrão do macOS: true */
/* "opcional" = o servidor pede o certificado do cliente mas aceita sem: para o lado que verifica, deixa de ser exigido */
void sec_protocol_options_set_peer_authentication_optional(void *o, u8 v) {
    if (!is_opts(o)) return;
    set_flag(o, &k_peer_opt, v);
    if (v) sec_protocol_options_set_peer_authentication_required(o, 0);
}
static void set_obj(void *o, const char *k, id v) { if (is_opts(o)) objc_setAssociatedObject((id)o, k, v, RETAIN_NONATOMIC); }
void sec_protocol_options_set_tls_diffie_hellman_parameters(void *o, void *params) { set_obj(o, &k_dh, (id)params); }
void sec_protocol_options_set_tls_pre_shared_key_identity_hint(void *o, void *hint) { set_obj(o, &k_psk_hint, (id)hint); }
static void set_block(void *o, const char *kb, const char *kq, void *blk, void *queue) {
    if (!is_opts(o)) return;
    void *b = blk ? _Block_copy(blk) : 0;
    objc_setAssociatedObject((id)o, kb, (id)b, RETAIN_NONATOMIC);
    if (b) _Block_release(b);
    objc_setAssociatedObject((id)o, kq, (id)queue, RETAIN_NONATOMIC);
}
void sec_protocol_options_set_key_update_block(void *o, void *blk, void *queue) { set_block(o, &k_keyupd, &k_keyupd_q, blk, queue); }
void sec_protocol_options_set_pre_shared_key_selection_block(void *o, void *blk, void *queue) { set_block(o, &k_psksel, &k_psksel_q, blk, queue); }

/* ================================================================ metadados */
static char *dup_c(const char *s) {
    if (!s || !*s) return 0;
    size_t n = strlen(s);
    char *d = malloc(n + 1);
    if (d) memcpy(d, s, n + 1);
    return d;
}
const char *sec_protocol_metadata_copy_negotiated_protocol(void *m) { return is_meta(m) ? dup_c(sec_protocol_metadata_get_negotiated_protocol(m)) : 0; }
const char *sec_protocol_metadata_copy_server_name(void *m) { return is_meta(m) ? dup_c(sec_protocol_metadata_get_server_name(m)) : 0; }
u16 sec_protocol_metadata_get_negotiated_ciphersuite(void *m) { return is_meta(m) ? (u16)sec_protocol_metadata_get_negotiated_tls_ciphersuite(m) : 0; }
/* o TLS do kernel não aceita dados 0-RTT nem PSK externo */
u8 sec_protocol_metadata_get_early_data_accepted(void *m) { (void)m; return 0; }
u8 sec_protocol_metadata_access_pre_shared_keys(void *m, void *blk) { (void)m; (void)blk; return 0; }
void *sec_protocol_metadata_create_secret(void *m, size_t label_len, const char *label, size_t n) {
    (void)m; (void)label_len; (void)label; (void)n;
    return 0;
}
void *sec_protocol_metadata_create_secret_with_context(void *m, size_t label_len, const char *label, size_t ctx_len, const u8 *ctx, size_t n) {
    (void)m; (void)label_len; (void)label; (void)ctx_len; (void)ctx; (void)n;
    return 0;
}

/* a cadeia do par vem pelo bloco de sec_protocol_metadata_access_peer_certificate_chain; aqui um bloco global feito à
 * mão (o layout da ABI de blocos: isa, flags, reserved, invoke, descriptor) junta os certificados num CFArray */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, void *); const void *desc; id acc; } chain_blk_t;
extern char _NSConcreteGlobalBlock[];
static const struct { unsigned long reserved, size; } chain_desc = {0, sizeof(chain_blk_t)};
static void chain_invoke(void *b, void *sc) { CFArrayAppendValue(((chain_blk_t *)b)->acc, (id)sc); }
static id peer_chain(void *m) {
    if (!is_meta(m)) return 0;
    chain_blk_t b = {_NSConcreteGlobalBlock, 1 << 28 /* BLOCK_IS_GLOBAL */, 0, chain_invoke, &chain_desc, 0};
    b.acc = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    if (!b.acc) return 0;
    if (!sec_protocol_metadata_access_peer_certificate_chain(m, &b) || !CFArrayGetCount(b.acc)) { CFRelease(b.acc); return 0; }
    return b.acc;
}
void *sec_protocol_metadata_copy_peer_public_key(void *m) {
    id chain = peer_chain(m);
    if (!chain) return 0;
    void *out = 0;
    id key = SecCertificateCopyKey(CFArrayGetValueAtIndex(chain, 0));      /* sec_certificate_t = SecCertificateRef */
    if (key) {
        id d = SecKeyCopyExternalRepresentation(key, 0);
        if (d) { out = dispatch_data_create(CFDataGetBytePtr(d), (size_t)CFDataGetLength(d), 0, 0); CFRelease(d); }
        CFRelease(key);
    }
    CFRelease(chain);
    return out;
}
/* mesmo par = a mesma cadeia (DER igual certificado a certificado) */
u8 sec_protocol_metadata_peers_are_equal(void *a, void *b) {
    if (!is_meta(a) || !is_meta(b)) return 0;
    if (a == b) return 1;
    id ca = peer_chain(a), cb = peer_chain(b);
    u8 eq = 0;
    if (ca && cb && CFArrayGetCount(ca) == CFArrayGetCount(cb)) {
        eq = 1;
        for (long i = 0; eq && i < CFArrayGetCount(ca); i++) {
            id da = SecCertificateCopyData(CFArrayGetValueAtIndex(ca, i)), db = SecCertificateCopyData(CFArrayGetValueAtIndex(cb, i));
            eq = da && db && CFDataGetLength(da) == CFDataGetLength(db) && !memcmp(CFDataGetBytePtr(da), CFDataGetBytePtr(db), (size_t)CFDataGetLength(da));
            if (da) CFRelease(da);
            if (db) CFRelease(db);
        }
    } else eq = !ca && !cb;
    if (ca) CFRelease(ca);
    if (cb) CFRelease(cb);
    return eq;
}
/* parâmetros do desafio (lista de CAs aceitas e algoritmos de assinatura do CertificateRequest): o TLS do kernel não os
 * guarda (sec_protocol_metadata_access_distinguished_names = false), então duas conexões só se distinguem por eles
 * quando ambas são metadados válidos: iguais */
u8 sec_protocol_metadata_challenge_parameters_are_equal(void *a, void *b) { return is_meta(a) && is_meta(b); }

/* ================================================================ sec_identity com certificados
 * sec_identity_t é o SecIdentityRef retido (security.c). A cadeia extra fica associada ao objeto da identidade. */
static const char k_ident_certs;
void *sec_identity_create_with_certificates(id ident, id certs) {
    if (!ident || !certs || CFGetTypeID(certs) != CFArrayGetTypeID()) return 0;
    id copy = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    if (!copy) return 0;
    for (long i = 0; i < CFArrayGetCount(certs); i++) CFArrayAppendValue(copy, CFArrayGetValueAtIndex(certs, i));
    objc_setAssociatedObject(ident, &k_ident_certs, copy, RETAIN_NONATOMIC);
    CFRelease(copy);
    return (void *)CFRetain(ident);
}
id sec_identity_copy_certificates_ref(void *si) {
    id c = si ? objc_getAssociatedObject((id)si, &k_ident_certs) : 0;
    return c ? CFRetain(c) : 0;
}
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, void *); } cert_blk_t;
u8 sec_identity_access_certificates(void *si, void *blk) {
    id c = si ? objc_getAssociatedObject((id)si, &k_ident_certs) : 0;
    if (!c || !blk) return 0;
    for (long i = 0; i < CFArrayGetCount(c); i++) {
        void *sc = sec_certificate_create(CFArrayGetValueAtIndex(c, i));
        if (!sc) continue;
        ((cert_blk_t *)blk)->invoke(blk, sc);
        sec_release(sc);
    }
    return 1;
}

/* ================================================================ opções privadas (SecProtocolPriv.h)
 * Como as de cima: guardadas no objeto de opções e devolvidas pelos getters. O handshake do kernel não usa nenhuma
 * delas (sem 0-RTT, GREASE, credenciais delegadas, compressão de certificado, chaves cruas nem PSK externo); quem
 * lê as opções de volta vê o que gravou. */
id cx_num_i(i64 v);
id objc_msgSend(id self, void *op, ...);
void *sel_registerName(const char *name);
static long long num_ll(id n) { return ((long long (*)(id, void *))objc_msgSend)(n, sel_registerName("longLongValue")); }
static const char k_alpn_unknown, k_eddsa, k_ev, k_legacy_ats, k_certcomp, k_delegated, k_early, k_grease, k_nosni,
    k_rawpsk, k_ats_policy, k_eap, k_pqtls, k_padding, k_compliance, k_ticket_count, k_new_ticket, k_resumed_ticket,
    k_connid, k_quic_tp, k_quic_early, k_session_state, k_local_certs, k_server_rpk, k_client_rpk, k_ticket_info,
    k_experiment, k_sessupd, k_sessupd_q, k_secupd, k_secupd_q, k_lvlupd, k_lvlupd_q, k_pake, k_pake_q, k_epsksel,
    k_epsksel_q, k_outh, k_kex, k_epsk;
/* cx_num_i e cx_str devolvem +1: o objeto associado retém e a referência daqui é solta */
static void set_num(void *o, const char *k, i64 v) {
    if (!is_opts(o)) return;
    id n = cx_num_i(v);
    objc_setAssociatedObject((id)o, k, n, RETAIN_NONATOMIC);
    if (n) objc_release(n);
}
static i64 get_num(void *o, const char *k, i64 dflt) {
    id n = is_opts(o) ? objc_getAssociatedObject((id)o, k) : 0;
    return n ? (i64)num_ll(n) : dflt;
}
void sec_protocol_options_set_allow_unknown_alpn_protos(void *o, u8 v) { set_flag(o, &k_alpn_unknown, v); }
void sec_protocol_options_set_eddsa_enabled(void *o, u8 v) { set_flag(o, &k_eddsa, v); }
void sec_protocol_options_set_enforce_ev(void *o, u8 v) { set_flag(o, &k_ev, v); }
void sec_protocol_options_set_legacy_ats_applicable(void *o, u8 v) { set_flag(o, &k_legacy_ats, v); }
void sec_protocol_options_set_tls_certificate_compression_enabled(void *o, u8 v) { set_flag(o, &k_certcomp, v); }
void sec_protocol_options_set_tls_delegated_credentials_enabled(void *o, u8 v) { set_flag(o, &k_delegated, v); }
void sec_protocol_options_set_tls_early_data_enabled(void *o, u8 v) { set_flag(o, &k_early, v); }
void sec_protocol_options_set_tls_grease_enabled(void *o, u8 v) { set_flag(o, &k_grease, v); }
void sec_protocol_options_set_tls_sni_disabled(void *o, u8 v) { set_flag(o, &k_nosni, v); }
void sec_protocol_options_set_use_raw_external_pre_shared_keys(void *o, u8 v) { set_flag(o, &k_rawpsk, v); }
u8 sec_protocol_options_get_raw_external_pre_shared_keys_enabled(void *o) { return (u8)get_flag(o, &k_rawpsk, 0); }
/* valores enumerados (sec_protocol_ats_trust_policy, eap_method, pqtls_mode, padding, compliance) e contadores */
void sec_protocol_options_set_ats_trust_policy(void *o, u32 v) { set_num(o, &k_ats_policy, v); }
u32 sec_protocol_options_get_ats_trust_policy(void *o) { return (u32)get_num(o, &k_ats_policy, 0); }
void sec_protocol_options_set_eap_method(void *o, u32 v) { set_num(o, &k_eap, v); }
u32 sec_protocol_options_get_eap_method(void *o) { return (u32)get_num(o, &k_eap, 0); }
void sec_protocol_options_set_pqtls_mode(void *o, u32 v) { set_num(o, &k_pqtls, v); }
u32 sec_protocol_options_get_pqtls_mode(void *o) { return (u32)get_num(o, &k_pqtls, 0); }
void sec_protocol_options_set_tls_block_length_padding(void *o, u32 v) { set_num(o, &k_padding, v); }
void sec_protocol_options_set_tls_compliance_policy(void *o, u32 v) { set_num(o, &k_compliance, v); }
void sec_protocol_options_set_tls_ticket_request_count(void *o, u8 v) { set_num(o, &k_ticket_count, v); }
void sec_protocol_options_set_new_session_ticket_request(void *o, u8 v) { set_num(o, &k_new_ticket, v); }
void sec_protocol_options_set_resumed_session_ticket_request(void *o, u8 v) { set_num(o, &k_resumed_ticket, v); }
/* objetos (dispatch_data_t, CFArray de certificados/chaves, informação do tíquete) */
void sec_protocol_options_set_connection_id(void *o, void *d) { set_obj(o, &k_connid, (id)d); }
void sec_protocol_options_set_quic_transport_parameters(void *o, void *d) { set_obj(o, &k_quic_tp, (id)d); }
void sec_protocol_options_set_quic_early_data_context(void *o, void *d) { set_obj(o, &k_quic_early, (id)d); }
void sec_protocol_options_set_session_state(void *o, void *d) { set_obj(o, &k_session_state, (id)d); }
void sec_protocol_options_set_local_certificates(void *o, id certs) { set_obj(o, &k_local_certs, certs); }
void sec_protocol_options_set_server_raw_public_key_certificates(void *o, id keys) { set_obj(o, &k_server_rpk, keys); }
void sec_protocol_options_set_client_raw_public_key_certificates(void *o, id keys) { set_obj(o, &k_client_rpk, keys); }
void sec_protocol_options_set_session_ticket_info(void *o, void *info) { set_obj(o, &k_ticket_info, (id)info); }
void *sec_protocol_options_get_sec_session_ticket_info(void *o) { return is_opts(o) ? (void *)objc_getAssociatedObject((id)o, &k_ticket_info) : 0; }
void sec_protocol_options_add_server_raw_public_key_certificate(void *o, id key) {
    if (!is_opts(o) || !key) return;
    id a = objc_getAssociatedObject((id)o, &k_server_rpk);
    id m = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    if (!m) return;
    for (long i = 0; a && CFGetTypeID(a) == CFArrayGetTypeID() && i < CFArrayGetCount(a); i++) CFArrayAppendValue(m, CFArrayGetValueAtIndex(a, i));
    CFArrayAppendValue(m, key);
    set_obj(o, &k_server_rpk, m);
    CFRelease(m);
}
id cx_str(const char *s);
void sec_protocol_options_set_experiment_identifier(void *o, const char *ident) {
    id s = ident ? cx_str(ident) : 0;
    set_obj(o, &k_experiment, s);
    if (s) objc_release(s);
}
/* blocos com fila */
void sec_protocol_options_set_session_update_block(void *o, void *blk, void *queue) { set_block(o, &k_sessupd, &k_sessupd_q, blk, queue); }
void *sec_protocol_options_get_session_update_block(void *o) { return is_opts(o) ? (void *)objc_getAssociatedObject((id)o, &k_sessupd) : 0; }
void *sec_protocol_options_get_session_update_queue(void *o) { return is_opts(o) ? (void *)objc_getAssociatedObject((id)o, &k_sessupd_q) : 0; }
void sec_protocol_options_set_tls_encryption_secret_update_block(void *o, void *blk, void *queue) { set_block(o, &k_secupd, &k_secupd_q, blk, queue); }
void sec_protocol_options_set_tls_encryption_level_update_block(void *o, void *blk, void *queue) { set_block(o, &k_lvlupd, &k_lvlupd_q, blk, queue); }
void sec_protocol_options_set_pake_challenge_block(void *o, void *blk, void *queue) { set_block(o, &k_pake, &k_pake_q, blk, queue); }
void sec_protocol_options_set_external_pre_shared_key_selection_block(void *o, void *blk, void *queue) { set_block(o, &k_epsksel, &k_epsksel_q, blk, queue); }
void sec_protocol_options_set_output_handler_access_block(void *o, void *blk) {
    if (!is_opts(o)) return;
    void *b = blk ? _Block_copy(blk) : 0;
    objc_setAssociatedObject((id)o, &k_outh, (id)b, RETAIN_NONATOMIC);
    if (b) _Block_release(b);
}
/* grupos de troca de chave (tls_key_exchange_group_t) e conjuntos (tls_key_exchange_group_set_t), em ordem */
static void kex_add(void *o, i64 v) {
    if (!is_opts(o)) return;
    id a = objc_getAssociatedObject((id)o, &k_kex);
    if (!a) {
        a = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
        if (!a) return;
        set_obj(o, &k_kex, a);
        CFRelease(a);
    }
    id n = cx_num_i(v);
    if (n) { CFArrayAppendValue(a, n); objc_release(n); }
}
void sec_protocol_options_add_tls_key_exchange_group(void *o, u16 g) { kex_add(o, g); }
void sec_protocol_options_append_tls_key_exchange_group(void *o, u16 g) { kex_add(o, g); }
void sec_protocol_options_add_tls_key_exchange_group_set(void *o, u32 set) { kex_add(o, (i64)set << 32 | 0xffffffffLL); }
void sec_protocol_options_append_tls_key_exchange_group_set(void *o, u32 set) { kex_add(o, (i64)set << 32 | 0xffffffffLL); }
/* PSK externo: guardado (par chave, identidade); o TLS do kernel não o oferece */
void sec_protocol_options_add_external_pre_shared_key(void *o, void *psk, void *identity) {
    if (!is_opts(o) || !psk || !identity) return;
    id a = objc_getAssociatedObject((id)o, &k_epsk);
    if (!a) {
        a = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
        if (!a) return;
        set_obj(o, &k_epsk, a);
        CFRelease(a);
    }
    CFArrayAppendValue(a, (id)psk);
    CFArrayAppendValue(a, (id)identity);
}
u8 sec_protocol_options_get_external_pre_shared_keys_enabled(void *o) {
    id a = is_opts(o) ? objc_getAssociatedObject((id)o, &k_epsk) : 0;
    return a && CFArrayGetCount(a) > 0;
}

/* ================================================================ ajudantes de suítes (IANA) */
typedef struct { u16 id; const char *name; u16 min; } suite_info_t;
static const suite_info_t k_suites[] = {
    {0x1301, "TLS_AES_128_GCM_SHA256", 0x0304}, {0x1302, "TLS_AES_256_GCM_SHA384", 0x0304},
    {0x1303, "TLS_CHACHA20_POLY1305_SHA256", 0x0304}, {0x1304, "TLS_AES_128_CCM_SHA256", 0x0304},
    {0x1305, "TLS_AES_128_CCM_8_SHA256", 0x0304},
    {0xc02b, "TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256", 0x0303}, {0xc02c, "TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384", 0x0303},
    {0xc02f, "TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256", 0x0303}, {0xc030, "TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384", 0x0303},
    {0xcca8, "TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256", 0x0303},
    {0xcca9, "TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256", 0x0303},
    {0xc023, "TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA256", 0x0303}, {0xc024, "TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA384", 0x0303},
    {0xc027, "TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA256", 0x0303}, {0xc028, "TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA384", 0x0303},
    {0xc009, "TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA", 0x0301}, {0xc00a, "TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA", 0x0301},
    {0xc013, "TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA", 0x0301}, {0xc014, "TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA", 0x0301},
    {0xc008, "TLS_ECDHE_ECDSA_WITH_3DES_EDE_CBC_SHA", 0x0301}, {0xc012, "TLS_ECDHE_RSA_WITH_3DES_EDE_CBC_SHA", 0x0301},
    {0x009c, "TLS_RSA_WITH_AES_128_GCM_SHA256", 0x0303}, {0x009d, "TLS_RSA_WITH_AES_256_GCM_SHA384", 0x0303},
    {0x003c, "TLS_RSA_WITH_AES_128_CBC_SHA256", 0x0303}, {0x003d, "TLS_RSA_WITH_AES_256_CBC_SHA256", 0x0303},
    {0x002f, "TLS_RSA_WITH_AES_128_CBC_SHA", 0x0301}, {0x0035, "TLS_RSA_WITH_AES_256_CBC_SHA", 0x0301},
    {0x000a, "TLS_RSA_WITH_3DES_EDE_CBC_SHA", 0x0301},
};
static const suite_info_t *suite_find(u16 s) {
    for (unsigned i = 0; i < sizeof k_suites / sizeof k_suites[0]; i++) if (k_suites[i].id == s) return &k_suites[i];
    return 0;
}
const char *sec_protocol_helper_get_ciphersuite_name(u16 suite) { const suite_info_t *s = suite_find(suite); return s ? s->name : 0; }
/* versão mínima: a da definição da suíte (as de AEAD/SHA-2 nasceram no TLS 1.2, as do TLS 1.3 só valem nele);
 * máxima: TLS 1.3 para as suítes do 1.3, TLS 1.2 para as outras. Suíte desconhecida: 0 (tls_protocol_version inválida). */
u16 sec_protocol_helper_ciphersuite_minimum_TLS_version(u16 suite) { const suite_info_t *s = suite_find(suite); return s ? s->min : 0; }
u16 sec_protocol_helper_ciphersuite_maximum_TLS_version(u16 suite) {
    const suite_info_t *s = suite_find(suite);
    return !s ? 0 : s->min == 0x0304 ? 0x0304 : 0x0303;
}
