/*
 * mOS — onda 6 do overlay Swift do Network.framework: o pedaço da API C do Security (sec_protocol_options_*) que as
 * pilhas de protocolo do Swift novo (TLS, DTLS e QUIC em ../NetworkOnda6*.swift) configuram. As funções são as do
 * libSystem (userland/libsystem/nwnet.c e security_secprotocol.c), com os nomes e as assinaturas do SDK.
 * Os tipos têm a forma do SDK para os nomes mangled saírem iguais: sec_identity_t é NSObject<OS_sec_identity> *
 * ($s...So15OS_sec_identity_p) e tls_ciphersuite_t, tls_ciphersuite_group_t e tls_protocol_version_t são enums C sem
 * extensibilidade e com etiqueta (sem ela o Swift os importa como typealias, ...So17tls_ciphersuite_ta), que o Swift
 * importa como struct ($s...So17tls_ciphersuite_tV). Com o Security do SDK da Apple
 * presente, tudo vem de lá.
 */
#pragma once
#include "Network_mos.h"

#pragma clang assume_nonnull begin

#if !__has_include(<Security/SecProtocolOptions.h>)
MOS_NW_DECL(sec_identity)

/* os valores são os do SecProtocolTypes.h */
typedef enum tls_protocol_version_t : uint16_t {
    tls_protocol_version_TLSv10 = 0x0301,
    tls_protocol_version_TLSv11 = 0x0302,
    tls_protocol_version_TLSv12 = 0x0303,
    tls_protocol_version_TLSv13 = 0x0304,
    tls_protocol_version_DTLSv10 = 0xfeff,
    tls_protocol_version_DTLSv12 = 0xfefd,
} tls_protocol_version_t;

typedef enum tls_ciphersuite_t : uint16_t {
    tls_ciphersuite_RSA_WITH_3DES_EDE_CBC_SHA = 0x000A,
    tls_ciphersuite_RSA_WITH_AES_128_CBC_SHA = 0x002F,
    tls_ciphersuite_RSA_WITH_AES_256_CBC_SHA = 0x0035,
    tls_ciphersuite_RSA_WITH_AES_128_GCM_SHA256 = 0x009C,
    tls_ciphersuite_RSA_WITH_AES_256_GCM_SHA384 = 0x009D,
    tls_ciphersuite_RSA_WITH_AES_128_CBC_SHA256 = 0x003C,
    tls_ciphersuite_RSA_WITH_AES_256_CBC_SHA256 = 0x003D,
    tls_ciphersuite_ECDHE_ECDSA_WITH_3DES_EDE_CBC_SHA = 0xC008,
    tls_ciphersuite_ECDHE_ECDSA_WITH_AES_128_CBC_SHA = 0xC009,
    tls_ciphersuite_ECDHE_ECDSA_WITH_AES_256_CBC_SHA = 0xC00A,
    tls_ciphersuite_ECDHE_RSA_WITH_3DES_EDE_CBC_SHA = 0xC012,
    tls_ciphersuite_ECDHE_RSA_WITH_AES_128_CBC_SHA = 0xC013,
    tls_ciphersuite_ECDHE_RSA_WITH_AES_256_CBC_SHA = 0xC014,
    tls_ciphersuite_ECDHE_ECDSA_WITH_AES_128_CBC_SHA256 = 0xC023,
    tls_ciphersuite_ECDHE_ECDSA_WITH_AES_256_CBC_SHA384 = 0xC024,
    tls_ciphersuite_ECDHE_RSA_WITH_AES_128_CBC_SHA256 = 0xC027,
    tls_ciphersuite_ECDHE_RSA_WITH_AES_256_CBC_SHA384 = 0xC028,
    tls_ciphersuite_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256 = 0xC02B,
    tls_ciphersuite_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384 = 0xC02C,
    tls_ciphersuite_ECDHE_RSA_WITH_AES_128_GCM_SHA256 = 0xC02F,
    tls_ciphersuite_ECDHE_RSA_WITH_AES_256_GCM_SHA384 = 0xC030,
    tls_ciphersuite_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256 = 0xCCA8,
    tls_ciphersuite_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256 = 0xCCA9,
    tls_ciphersuite_AES_128_GCM_SHA256 = 0x1301,
    tls_ciphersuite_AES_256_GCM_SHA384 = 0x1302,
    tls_ciphersuite_CHACHA20_POLY1305_SHA256 = 0x1303,
} tls_ciphersuite_t;

typedef enum tls_ciphersuite_group_t : uint16_t {
    tls_ciphersuite_group_default = 0,
    tls_ciphersuite_group_compatibility = 1,
    tls_ciphersuite_group_legacy = 2,
    tls_ciphersuite_group_ats = 3,
    tls_ciphersuite_group_ats_compatibility = 4,
} tls_ciphersuite_group_t;

typedef void (^sec_protocol_verify_complete_t)(bool result);
typedef void (^sec_protocol_verify_t)(sec_protocol_metadata_t metadata, sec_trust_t trust_ref, sec_protocol_verify_complete_t complete);

void sec_protocol_options_set_local_identity(sec_protocol_options_t options, sec_identity_t identity);
void sec_protocol_options_set_verify_block(sec_protocol_options_t options, sec_protocol_verify_t verify_block,
                                           dispatch_queue_t verify_block_queue);
void sec_protocol_options_set_peer_authentication_required(sec_protocol_options_t options, bool peer_authentication_required);
void sec_protocol_options_set_peer_authentication_optional(sec_protocol_options_t options, bool peer_authentication_optional);
void sec_protocol_options_append_tls_ciphersuite(sec_protocol_options_t options, tls_ciphersuite_t ciphersuite);
void sec_protocol_options_append_tls_ciphersuite_group(sec_protocol_options_t options, tls_ciphersuite_group_t group);
void sec_protocol_options_set_tls_early_data_enabled(sec_protocol_options_t options, bool early_data_enabled);
void sec_protocol_options_set_tls_tickets_enabled(sec_protocol_options_t options, bool tickets_enabled);
void sec_protocol_options_set_min_tls_protocol_version(sec_protocol_options_t options, tls_protocol_version_t version);
void sec_protocol_options_set_max_tls_protocol_version(sec_protocol_options_t options, tls_protocol_version_t version);
#endif

#pragma clang assume_nonnull end
