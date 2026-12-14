/*
 * mOS — a parte da API C do Network.framework que o overlay Swift (../*.swift) usa, com os nomes e as assinaturas da
 * Apple. As funções são as do libSystem do mOS (userland/libsystem/nwnet.c, nwnet_ext.c, chrome.c).
 * Os objetos nw_* lá são objetos ObjC; aqui eles têm a forma do SDK (protocolo OS_nw_x e nw_x_t = NSObject<OS_nw_x> *
 * com objc_independent_class), para o Swift os ver como `any OS_nw_x` com ARC e para os nomes mangled que citam o tipo C
 * ($s7Network10NWEndpointO6opaqueyACSo14OS_nw_endpoint_pcACmFWC) saírem iguais. As funções _create_/_copy_ devolvem +1
 * (ns_returns_retained), como no SDK.
 * O mOS não tem o módulo Security: sec_protocol_options_t/sec_protocol_metadata_t/sec_trust_t vêm daqui (com o
 * Security do SDK da Apple presente, vêm de lá).
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <objc/NSObject.h>
#include <dispatch/dispatch.h>
#if __has_include(<Security/SecProtocolOptions.h>)
#include <Security/SecProtocolOptions.h>
#include <Security/SecProtocolMetadata.h>
#endif

#pragma clang assume_nonnull begin

#define MOS_NW_RET __attribute__((ns_returns_retained))
#define MOS_NW_DECL(n) \
    @protocol OS_##n <NSObject> @end \
    typedef NSObject<OS_##n> *__attribute__((objc_independent_class)) n##_t;

MOS_NW_DECL(nw_object)
MOS_NW_DECL(nw_endpoint)
MOS_NW_DECL(nw_parameters)
MOS_NW_DECL(nw_protocol_stack)
MOS_NW_DECL(nw_protocol_options)
MOS_NW_DECL(nw_protocol_metadata)
MOS_NW_DECL(nw_protocol_definition)
MOS_NW_DECL(nw_connection)
MOS_NW_DECL(nw_listener)
MOS_NW_DECL(nw_path)
MOS_NW_DECL(nw_path_monitor)
MOS_NW_DECL(nw_interface)
MOS_NW_DECL(nw_error)
MOS_NW_DECL(nw_content_context)
MOS_NW_DECL(nw_establishment_report)
MOS_NW_DECL(nw_resolution_report)
MOS_NW_DECL(nw_data_transfer_report)
MOS_NW_DECL(nw_txt_record)
MOS_NW_DECL(nw_advertise_descriptor)
MOS_NW_DECL(nw_browse_descriptor)
MOS_NW_DECL(nw_browser)
MOS_NW_DECL(nw_browse_result)
MOS_NW_DECL(nw_group_descriptor)
MOS_NW_DECL(nw_connection_group)
MOS_NW_DECL(nw_ethernet_channel)
MOS_NW_DECL(nw_privacy_context)
MOS_NW_DECL(nw_proxy_config)
MOS_NW_DECL(nw_relay_hop)
MOS_NW_DECL(nw_resolver_config)
MOS_NW_DECL(nw_ws_request)
MOS_NW_DECL(nw_ws_response)
MOS_NW_DECL(nw_framer)

#if !__has_include(<Security/SecProtocolOptions.h>)
MOS_NW_DECL(sec_protocol_options)
MOS_NW_DECL(sec_protocol_metadata)
MOS_NW_DECL(sec_trust)
#endif

/* ---- objeto */
void *_Nullable nw_retain(void *obj);
void nw_release(void *obj);

/* ---- erro */
int nw_error_get_error_domain(nw_error_t error);
int nw_error_get_error_code(nw_error_t error);

/* ---- interface */
int nw_interface_get_type(nw_interface_t interface);
const char *_Nullable nw_interface_get_name(nw_interface_t interface);
uint32_t nw_interface_get_index(nw_interface_t interface);
/* if_nametoindex/if_indextoname do libSystem (netif.c), com outro nome Swift para não colidir com <net/if.h> */
unsigned mos_nw_if_nametoindex(const char *name) __asm__("_if_nametoindex");
char *_Nullable mos_nw_if_indextoname(unsigned index, char *buf) __asm__("_if_indextoname");

/* ---- endpoint */
nw_endpoint_t _Nullable nw_endpoint_create_host(const char *hostname, const char *port) MOS_NW_RET;
nw_endpoint_t _Nullable nw_endpoint_create_address(const void *address) MOS_NW_RET;
nw_endpoint_t _Nullable nw_endpoint_create_url(const char *url) MOS_NW_RET;
nw_endpoint_t _Nullable nw_endpoint_create_bonjour_service(const char *name, const char *type, const char *_Nullable domain) MOS_NW_RET;
int nw_endpoint_get_type(nw_endpoint_t endpoint);
const char *_Nullable nw_endpoint_get_hostname(nw_endpoint_t endpoint);
uint16_t nw_endpoint_get_port(nw_endpoint_t endpoint);
const uint8_t *_Nullable nw_endpoint_get_address(nw_endpoint_t endpoint);
const char *_Nullable nw_endpoint_get_url(nw_endpoint_t endpoint);
const char *_Nullable nw_endpoint_get_bonjour_service_name(nw_endpoint_t endpoint);
const char *_Nullable nw_endpoint_get_bonjour_service_type(nw_endpoint_t endpoint);
const char *_Nullable nw_endpoint_get_bonjour_service_domain(nw_endpoint_t endpoint);
nw_txt_record_t _Nullable nw_endpoint_copy_txt_record(nw_endpoint_t endpoint) MOS_NW_RET;

/* ---- TXT */
typedef bool (^mos_nw_txt_record_access_key_t)(const char *key, int found, const uint8_t *_Nullable value, size_t value_len);
typedef bool (^mos_nw_txt_record_access_bytes_t)(const uint8_t *raw_txt_record, size_t len);
nw_txt_record_t _Nullable nw_txt_record_create_with_bytes(const uint8_t *txt_bytes, size_t txt_len) MOS_NW_RET;
nw_txt_record_t nw_txt_record_create_dictionary(void) MOS_NW_RET;
nw_txt_record_t _Nullable nw_txt_record_copy(nw_txt_record_t _Nullable txt_record) MOS_NW_RET;
int nw_txt_record_find_key(nw_txt_record_t txt_record, const char *key);
bool nw_txt_record_set_key(nw_txt_record_t txt_record, const char *key, const uint8_t *_Nullable value, size_t value_len);
bool nw_txt_record_remove_key(nw_txt_record_t txt_record, const char *key);
size_t nw_txt_record_get_key_count(nw_txt_record_t _Nullable txt_record);
bool nw_txt_record_access_bytes(nw_txt_record_t txt_record, __attribute__((noescape)) mos_nw_txt_record_access_bytes_t access_bytes);
bool nw_txt_record_apply(nw_txt_record_t txt_record, __attribute__((noescape)) mos_nw_txt_record_access_key_t applier);

/* ---- definições, opções e metadados de protocolo */
nw_protocol_definition_t nw_protocol_copy_tcp_definition(void) MOS_NW_RET;
nw_protocol_definition_t nw_protocol_copy_udp_definition(void) MOS_NW_RET;
nw_protocol_definition_t nw_protocol_copy_tls_definition(void) MOS_NW_RET;
nw_protocol_definition_t nw_protocol_copy_ws_definition(void) MOS_NW_RET;
nw_protocol_definition_t nw_protocol_copy_ip_definition(void) MOS_NW_RET;
nw_protocol_definition_t nw_protocol_copy_quic_definition(void) MOS_NW_RET;
bool nw_protocol_definition_is_equal(nw_protocol_definition_t definition1, nw_protocol_definition_t definition2);
nw_protocol_definition_t _Nullable nw_protocol_options_copy_definition(nw_protocol_options_t options) MOS_NW_RET;
nw_protocol_definition_t _Nullable nw_protocol_metadata_copy_definition(nw_protocol_metadata_t metadata) MOS_NW_RET;
bool nw_protocol_options_is_tcp(nw_protocol_options_t options);
bool nw_protocol_options_is_udp(nw_protocol_options_t options);
bool nw_protocol_options_is_tls(nw_protocol_options_t options);
bool nw_protocol_options_is_ws(nw_protocol_options_t options);
bool nw_protocol_options_is_quic(nw_protocol_options_t options);
bool nw_protocol_metadata_is_tcp(nw_protocol_metadata_t metadata);
bool nw_protocol_metadata_is_udp(nw_protocol_metadata_t metadata);
bool nw_protocol_metadata_is_tls(nw_protocol_metadata_t metadata);
bool nw_protocol_metadata_is_ws(nw_protocol_metadata_t metadata);
bool nw_protocol_metadata_is_ip(nw_protocol_metadata_t metadata);
bool nw_protocol_metadata_is_quic(nw_protocol_metadata_t metadata);
bool nw_protocol_metadata_is_framer_message(nw_protocol_metadata_t metadata);

nw_protocol_options_t nw_tcp_create_options(void) MOS_NW_RET;
void nw_tcp_options_set_no_delay(nw_protocol_options_t options, bool no_delay);
void nw_tcp_options_set_no_push(nw_protocol_options_t options, bool no_push);
void nw_tcp_options_set_no_options(nw_protocol_options_t options, bool no_options);
void nw_tcp_options_set_enable_keepalive(nw_protocol_options_t options, bool enable_keepalive);
void nw_tcp_options_set_keepalive_count(nw_protocol_options_t options, uint32_t keepalive_count);
void nw_tcp_options_set_keepalive_idle_time(nw_protocol_options_t options, uint32_t keepalive_idle_time);
void nw_tcp_options_set_keepalive_interval(nw_protocol_options_t options, uint32_t keepalive_interval);
void nw_tcp_options_set_maximum_segment_size(nw_protocol_options_t options, uint32_t maximum_segment_size);
void nw_tcp_options_set_connection_timeout(nw_protocol_options_t options, uint32_t connection_timeout);
void nw_tcp_options_set_persist_timeout(nw_protocol_options_t options, uint32_t persist_timeout);
void nw_tcp_options_set_retransmit_connection_drop_time(nw_protocol_options_t options, uint32_t connection_drop_time);
void nw_tcp_options_set_retransmit_fin_drop(nw_protocol_options_t options, bool retransmit_fin_drop);
void nw_tcp_options_set_disable_ack_stretching(nw_protocol_options_t options, bool disable_ack_stretching);
void nw_tcp_options_set_enable_fast_open(nw_protocol_options_t options, bool enable_fast_open);
void nw_tcp_options_set_disable_ecn(nw_protocol_options_t options, bool disable_ecn);
uint32_t nw_tcp_get_available_receive_buffer(nw_protocol_metadata_t metadata);
uint32_t nw_tcp_get_available_send_buffer(nw_protocol_metadata_t metadata);
void nw_tcp_set_max_pacing_rate(nw_protocol_metadata_t metadata, uint64_t max_pacing_rate);

nw_protocol_options_t nw_udp_create_options(void) MOS_NW_RET;
void nw_udp_options_set_prefer_no_checksum(nw_protocol_options_t options, bool prefer_no_checksum);
nw_protocol_metadata_t nw_udp_create_metadata(void) MOS_NW_RET;

nw_protocol_options_t nw_tls_create_options(void) MOS_NW_RET;
sec_protocol_options_t _Nullable nw_tls_copy_sec_protocol_options(nw_protocol_options_t options) MOS_NW_RET;
sec_protocol_metadata_t _Nullable nw_tls_copy_sec_protocol_metadata(nw_protocol_metadata_t metadata) MOS_NW_RET;
void mos_nw_sec_add_alpn(sec_protocol_options_t options, const char *application_protocol)
    __asm__("_sec_protocol_options_add_tls_application_protocol");
const char *_Nullable mos_nw_sec_negotiated_protocol(sec_protocol_metadata_t metadata)
    __asm__("_sec_protocol_metadata_get_negotiated_protocol");

nw_protocol_metadata_t nw_ip_create_metadata(void) MOS_NW_RET;
void nw_ip_options_set_version(nw_protocol_options_t options, int version);
void nw_ip_options_set_hop_limit(nw_protocol_options_t options, uint8_t hop_limit);
void nw_ip_options_set_use_minimum_mtu(nw_protocol_options_t options, bool use_minimum_mtu);
void nw_ip_options_set_disable_fragmentation(nw_protocol_options_t options, bool disable_fragmentation);
void nw_ip_options_set_calculate_receive_time(nw_protocol_options_t options, bool calculate_receive_time);
void nw_ip_options_set_local_address_preference(nw_protocol_options_t options, int preference);
void nw_ip_options_set_disable_multicast_loopback(nw_protocol_options_t options, bool disable_multicast_loopback);
void nw_ip_metadata_set_ecn_flag(nw_protocol_metadata_t metadata, int ecn_flag);
int nw_ip_metadata_get_ecn_flag(nw_protocol_metadata_t metadata);
void nw_ip_metadata_set_service_class(nw_protocol_metadata_t metadata, int service_class);
int nw_ip_metadata_get_service_class(nw_protocol_metadata_t metadata);
uint64_t nw_ip_metadata_get_receive_time(nw_protocol_metadata_t metadata);

typedef void (^mos_nw_ws_pong_handler_t)(nw_error_t _Nullable error);
typedef bool (^mos_nw_ws_subprotocol_enumerator_t)(const char *subprotocol);
typedef bool (^mos_nw_ws_additional_header_enumerator_t)(const char *name, const char *value);
typedef nw_ws_response_t _Nonnull (^mos_nw_ws_client_request_handler_t)(nw_ws_request_t request);
nw_protocol_options_t nw_ws_create_options(int version) MOS_NW_RET;
void nw_ws_options_add_additional_header(nw_protocol_options_t options, const char *name, const char *value);
void nw_ws_options_add_subprotocol(nw_protocol_options_t options, const char *subprotocol);
void nw_ws_options_set_auto_reply_ping(nw_protocol_options_t options, bool auto_reply_ping);
void nw_ws_options_set_skip_handshake(nw_protocol_options_t options, bool skip_handshake);
void nw_ws_options_set_maximum_message_size(nw_protocol_options_t options, size_t maximum_message_size);
void nw_ws_options_set_client_request_handler(nw_protocol_options_t options, dispatch_queue_t client_queue,
                                              mos_nw_ws_client_request_handler_t handler);
nw_protocol_metadata_t nw_ws_create_metadata(int opcode) MOS_NW_RET;
int nw_ws_metadata_get_opcode(nw_protocol_metadata_t metadata);
void nw_ws_metadata_set_close_code(nw_protocol_metadata_t metadata, int close_code);
int nw_ws_metadata_get_close_code(nw_protocol_metadata_t metadata);
void nw_ws_metadata_set_pong_handler(nw_protocol_metadata_t metadata, dispatch_queue_t client_queue, mos_nw_ws_pong_handler_t pong_handler);
nw_ws_response_t _Nullable nw_ws_metadata_copy_server_response(nw_protocol_metadata_t metadata) MOS_NW_RET;
bool nw_ws_request_enumerate_subprotocols(nw_ws_request_t request, __attribute__((noescape)) mos_nw_ws_subprotocol_enumerator_t enumerator);
bool nw_ws_request_enumerate_additional_headers(nw_ws_request_t request, __attribute__((noescape)) mos_nw_ws_additional_header_enumerator_t enumerator);
nw_ws_response_t nw_ws_response_create(int status, const char *_Nullable selected_subprotocol) MOS_NW_RET;
int nw_ws_response_get_status(nw_ws_response_t _Nullable response);
const char *_Nullable nw_ws_response_get_selected_subprotocol(nw_ws_response_t response);
void nw_ws_response_add_additional_header(nw_ws_response_t response, const char *name, const char *value);
bool nw_ws_response_enumerate_additional_headers(nw_ws_response_t response, __attribute__((noescape)) mos_nw_ws_additional_header_enumerator_t enumerator);

nw_protocol_options_t nw_quic_create_options(void) MOS_NW_RET;
void nw_quic_add_tls_application_protocol(nw_protocol_options_t options, const char *application_protocol);
sec_protocol_options_t _Nullable nw_quic_copy_sec_protocol_options(nw_protocol_options_t options) MOS_NW_RET;
bool nw_quic_get_stream_is_unidirectional(nw_protocol_options_t options);
void nw_quic_set_stream_is_unidirectional(nw_protocol_options_t options, bool is_unidirectional);
bool nw_quic_get_stream_is_datagram(nw_protocol_options_t options);
void nw_quic_set_stream_is_datagram(nw_protocol_options_t options, bool is_datagram);
uint32_t nw_quic_get_idle_timeout(nw_protocol_options_t options);
void nw_quic_set_idle_timeout(nw_protocol_options_t options, uint32_t idle_timeout);
uint16_t nw_quic_get_max_udp_payload_size(nw_protocol_options_t options);
void nw_quic_set_max_udp_payload_size(nw_protocol_options_t options, uint16_t max_udp_payload_size);
uint64_t nw_quic_get_initial_max_data(nw_protocol_options_t options);
void nw_quic_set_initial_max_data(nw_protocol_options_t options, uint64_t initial_max_data);
uint64_t nw_quic_get_initial_max_stream_data_bidirectional_remote(nw_protocol_options_t options);
void nw_quic_set_initial_max_stream_data_bidirectional_remote(nw_protocol_options_t options, uint64_t value);
uint64_t nw_quic_get_initial_max_stream_data_bidirectional_local(nw_protocol_options_t options);
void nw_quic_set_initial_max_stream_data_bidirectional_local(nw_protocol_options_t options, uint64_t value);
uint64_t nw_quic_get_initial_max_stream_data_unidirectional(nw_protocol_options_t options);
void nw_quic_set_initial_max_stream_data_unidirectional(nw_protocol_options_t options, uint64_t value);
uint64_t nw_quic_get_initial_max_streams_bidirectional(nw_protocol_options_t options);
void nw_quic_set_initial_max_streams_bidirectional(nw_protocol_options_t options, uint64_t value);
uint64_t nw_quic_get_initial_max_streams_unidirectional(nw_protocol_options_t options);
void nw_quic_set_initial_max_streams_unidirectional(nw_protocol_options_t options, uint64_t value);
uint16_t nw_quic_get_max_datagram_frame_size(nw_protocol_options_t options);
void nw_quic_set_max_datagram_frame_size(nw_protocol_options_t options, uint16_t max_datagram_frame_size);
sec_protocol_metadata_t _Nullable nw_quic_copy_sec_protocol_metadata(nw_protocol_metadata_t metadata) MOS_NW_RET;
uint64_t nw_quic_get_stream_id(nw_protocol_metadata_t metadata);
uint64_t nw_quic_get_application_error(nw_protocol_metadata_t metadata);
const char *_Nullable nw_quic_get_application_error_reason(nw_protocol_metadata_t metadata);
void nw_quic_set_application_error(nw_protocol_metadata_t metadata, uint64_t application_error, const char *_Nullable reason);
uint64_t nw_quic_get_stream_application_error(nw_protocol_metadata_t metadata);
void nw_quic_set_stream_application_error(nw_protocol_metadata_t metadata, uint64_t application_error);
uint64_t nw_quic_get_local_max_streams_bidirectional(nw_protocol_metadata_t metadata);
void nw_quic_set_local_max_streams_bidirectional(nw_protocol_metadata_t metadata, uint64_t max_streams_bidirectional);
uint64_t nw_quic_get_local_max_streams_unidirectional(nw_protocol_metadata_t metadata);
void nw_quic_set_local_max_streams_unidirectional(nw_protocol_metadata_t metadata, uint64_t max_streams_unidirectional);
uint64_t nw_quic_get_remote_max_streams_bidirectional(nw_protocol_metadata_t metadata);
uint64_t nw_quic_get_remote_max_streams_unidirectional(nw_protocol_metadata_t metadata);
uint64_t nw_quic_get_remote_idle_timeout(nw_protocol_metadata_t metadata);
uint16_t nw_quic_get_stream_usable_datagram_frame_size(nw_protocol_metadata_t metadata);
uint16_t nw_quic_get_keepalive_interval(nw_protocol_metadata_t metadata);
void nw_quic_set_keepalive_interval(nw_protocol_metadata_t metadata, uint16_t keepalive_interval);

/* ---- framer (nw_framer_*): o motor roda no fio da conexão (nwnet.c), por cima do transporte; os handlers são
 * chamados lá. nw_framer_message_t é um nw_protocol_metadata_t */
typedef int (^mos_nw_framer_start_handler_t)(nw_framer_t framer);        /* nw_framer_start_result_t: 1 pronto, 2 o app marca */
typedef size_t (^mos_nw_framer_input_handler_t)(nw_framer_t framer);
typedef void (^mos_nw_framer_output_handler_t)(nw_framer_t framer, nw_protocol_metadata_t message, size_t message_length,
                                               bool is_complete);
typedef void (^mos_nw_framer_wakeup_handler_t)(nw_framer_t framer);
typedef bool (^mos_nw_framer_stop_handler_t)(nw_framer_t framer);
typedef void (^mos_nw_framer_cleanup_handler_t)(nw_framer_t framer);
typedef size_t (^mos_nw_framer_parse_completion_t)(uint8_t *_Nullable buffer, size_t buffer_length, bool is_complete);
typedef void (^mos_nw_framer_block_t)(void);
nw_protocol_definition_t nw_framer_create_definition(const char *identifier, uint32_t flags,
                                                     mos_nw_framer_start_handler_t start_handler) MOS_NW_RET;
nw_protocol_options_t _Nullable nw_framer_create_options(nw_protocol_definition_t framer_definition) MOS_NW_RET;
nw_protocol_metadata_t _Nullable nw_framer_protocol_create_message(nw_protocol_definition_t definition) MOS_NW_RET;
nw_protocol_metadata_t _Nullable nw_framer_message_create(nw_framer_t framer) MOS_NW_RET;
void nw_framer_options_set_object_value(nw_protocol_options_t options, const char *key, id _Nullable value);
id _Nullable nw_framer_options_copy_object_value(nw_protocol_options_t options, const char *key) MOS_NW_RET;
void nw_framer_message_set_object_value(nw_protocol_metadata_t message, const char *key, id _Nullable value);
id _Nullable nw_framer_message_copy_object_value(nw_protocol_metadata_t message, const char *key) MOS_NW_RET;
void nw_framer_set_input_handler(nw_framer_t framer, mos_nw_framer_input_handler_t _Nullable input_handler);
void nw_framer_set_output_handler(nw_framer_t framer, mos_nw_framer_output_handler_t _Nullable output_handler);
void nw_framer_set_wakeup_handler(nw_framer_t framer, mos_nw_framer_wakeup_handler_t _Nullable wakeup_handler);
void nw_framer_set_stop_handler(nw_framer_t framer, mos_nw_framer_stop_handler_t _Nullable stop_handler);
void nw_framer_set_cleanup_handler(nw_framer_t framer, mos_nw_framer_cleanup_handler_t _Nullable cleanup_handler);
void nw_framer_mark_ready(nw_framer_t framer);
void nw_framer_mark_failed_with_error(nw_framer_t framer, int error_code);
bool nw_framer_prepend_application_protocol(nw_framer_t framer, nw_protocol_options_t protocol_options);
bool nw_framer_parse_input(nw_framer_t framer, size_t minimum_incomplete_length, size_t maximum_length,
                           uint8_t *_Nullable temp_buffer, __attribute__((noescape)) mos_nw_framer_parse_completion_t parse);
void nw_framer_deliver_input(nw_framer_t framer, const uint8_t *input_buffer, size_t input_length,
                             nw_protocol_metadata_t message, bool is_complete);
bool nw_framer_deliver_input_no_copy(nw_framer_t framer, size_t input_length, nw_protocol_metadata_t message, bool is_complete);
void nw_framer_pass_through_input(nw_framer_t framer);
bool nw_framer_parse_output(nw_framer_t framer, size_t minimum_incomplete_length, size_t maximum_length,
                            uint8_t *_Nullable temp_buffer, __attribute__((noescape)) mos_nw_framer_parse_completion_t parse);
void nw_framer_write_output(nw_framer_t framer, const uint8_t *output_buffer, size_t output_length);
bool nw_framer_write_output_no_copy(nw_framer_t framer, size_t output_length);
void nw_framer_pass_through_output(nw_framer_t framer);
void nw_framer_schedule_wakeup(nw_framer_t framer, uint64_t milliseconds);
void nw_framer_async(nw_framer_t framer, mos_nw_framer_block_t async_block);
nw_endpoint_t _Nullable nw_framer_copy_remote_endpoint(nw_framer_t framer) MOS_NW_RET;
nw_endpoint_t _Nullable nw_framer_copy_local_endpoint(nw_framer_t framer) MOS_NW_RET;
nw_parameters_t _Nullable nw_framer_copy_parameters(nw_framer_t framer) MOS_NW_RET;
nw_protocol_options_t _Nullable nw_framer_copy_options(nw_framer_t framer) MOS_NW_RET;

/* ---- parâmetros e pilha */
typedef void (^mos_nw_parameters_configure_protocol_block_t)(nw_protocol_options_t options);
typedef bool (^mos_nw_parameters_iterate_interfaces_block_t)(nw_interface_t interface);
typedef bool (^mos_nw_parameters_iterate_interface_types_block_t)(int interface_type);
typedef void (^mos_nw_protocol_stack_iterate_protocols_block_t)(nw_protocol_options_t protocol);
nw_parameters_t nw_parameters_create(void) MOS_NW_RET;
/* blocos NULL: o libSystem trata como "sem configuração" e, no DTLS, como protocolo desligado (params_new em nwnet.c);
 * o overlay passa NULL e põe depois as opções que já tem */
nw_parameters_t nw_parameters_create_secure_udp(mos_nw_parameters_configure_protocol_block_t _Nullable configure_dtls,
                                                mos_nw_parameters_configure_protocol_block_t _Nullable configure_udp) MOS_NW_RET;
nw_parameters_t nw_parameters_create_quic(mos_nw_parameters_configure_protocol_block_t _Nullable configure_quic) MOS_NW_RET;
nw_parameters_t nw_parameters_create_custom_ip(uint8_t custom_ip_protocol_number,
                                               mos_nw_parameters_configure_protocol_block_t _Nullable configure_ip) MOS_NW_RET;
nw_parameters_t nw_parameters_create_application_service(void) MOS_NW_RET;
nw_parameters_t nw_parameters_copy(nw_parameters_t parameters) MOS_NW_RET;
nw_protocol_stack_t nw_parameters_copy_default_protocol_stack(nw_parameters_t parameters) MOS_NW_RET;
void nw_protocol_stack_prepend_application_protocol(nw_protocol_stack_t stack, nw_protocol_options_t protocol);
void nw_protocol_stack_clear_application_protocols(nw_protocol_stack_t stack);
void nw_protocol_stack_iterate_application_protocols(nw_protocol_stack_t stack, __attribute__((noescape)) mos_nw_protocol_stack_iterate_protocols_block_t iterate_block);
nw_protocol_options_t _Nullable nw_protocol_stack_copy_transport_protocol(nw_protocol_stack_t stack) MOS_NW_RET;
void nw_protocol_stack_set_transport_protocol(nw_protocol_stack_t stack, nw_protocol_options_t _Nullable protocol);
nw_protocol_options_t _Nullable nw_protocol_stack_copy_internet_protocol(nw_protocol_stack_t stack) MOS_NW_RET;
void nw_parameters_require_interface(nw_parameters_t parameters, nw_interface_t _Nullable interface);
nw_interface_t _Nullable nw_parameters_copy_required_interface(nw_parameters_t parameters) MOS_NW_RET;
void nw_parameters_set_required_interface_type(nw_parameters_t parameters, int interface_type);
int nw_parameters_get_required_interface_type(nw_parameters_t parameters);
void nw_parameters_prohibit_interface(nw_parameters_t parameters, nw_interface_t interface);
void nw_parameters_clear_prohibited_interfaces(nw_parameters_t parameters);
void nw_parameters_iterate_prohibited_interfaces(nw_parameters_t parameters, __attribute__((noescape)) mos_nw_parameters_iterate_interfaces_block_t iterate_block);
void nw_parameters_prohibit_interface_type(nw_parameters_t parameters, int interface_type);
void nw_parameters_clear_prohibited_interface_types(nw_parameters_t parameters);
void nw_parameters_iterate_prohibited_interface_types(nw_parameters_t parameters, __attribute__((noescape)) mos_nw_parameters_iterate_interface_types_block_t iterate_block);
void nw_parameters_set_prohibit_expensive(nw_parameters_t parameters, bool prohibit_expensive);
bool nw_parameters_get_prohibit_expensive(nw_parameters_t parameters);
void nw_parameters_set_prohibit_constrained(nw_parameters_t parameters, bool prohibit_constrained);
bool nw_parameters_get_prohibit_constrained(nw_parameters_t parameters);
void nw_parameters_set_allow_ultra_constrained(nw_parameters_t parameters, bool allow_ultra_constrained);
bool nw_parameters_get_allow_ultra_constrained(nw_parameters_t parameters);
void nw_parameters_set_reuse_local_address(nw_parameters_t parameters, bool reuse_local_address);
bool nw_parameters_get_reuse_local_address(nw_parameters_t parameters);
void nw_parameters_set_local_endpoint(nw_parameters_t parameters, nw_endpoint_t _Nullable local_endpoint);
nw_endpoint_t _Nullable nw_parameters_copy_local_endpoint(nw_parameters_t parameters) MOS_NW_RET;
void nw_parameters_set_include_peer_to_peer(nw_parameters_t parameters, bool include_peer_to_peer);
bool nw_parameters_get_include_peer_to_peer(nw_parameters_t parameters);
void nw_parameters_set_fast_open_enabled(nw_parameters_t parameters, bool fast_open_enabled);
bool nw_parameters_get_fast_open_enabled(nw_parameters_t parameters);
void nw_parameters_set_service_class(nw_parameters_t parameters, int service_class);
int nw_parameters_get_service_class(nw_parameters_t parameters);
void nw_parameters_set_multipath_service(nw_parameters_t parameters, int multipath_service);
int nw_parameters_get_multipath_service(nw_parameters_t parameters);
void nw_parameters_set_local_only(nw_parameters_t parameters, bool local_only);
bool nw_parameters_get_local_only(nw_parameters_t parameters);
void nw_parameters_set_prefer_no_proxy(nw_parameters_t parameters, bool prefer_no_proxy);
bool nw_parameters_get_prefer_no_proxy(nw_parameters_t parameters);
void nw_parameters_set_expired_dns_behavior(nw_parameters_t parameters, int expired_dns_behavior);
int nw_parameters_get_expired_dns_behavior(nw_parameters_t parameters);
void nw_parameters_set_requires_dnssec_validation(nw_parameters_t parameters, bool requires_dnssec_validation);
bool nw_parameters_requires_dnssec_validation(nw_parameters_t parameters);
void nw_parameters_set_attribution(nw_parameters_t parameters, int attribution);
int nw_parameters_get_attribution(nw_parameters_t parameters);
void nw_parameters_set_privacy_context(nw_parameters_t parameters, nw_privacy_context_t privacy_context);

/* ---- contexto de privacidade, resolvedor, proxy */
extern nw_privacy_context_t _Nullable _nw_privacy_context_default_context;
nw_privacy_context_t nw_privacy_context_create(const char *description) MOS_NW_RET;
void nw_privacy_context_flush_cache(nw_privacy_context_t privacy_context);
void nw_privacy_context_disable_logging(nw_privacy_context_t privacy_context);
void nw_privacy_context_require_encrypted_name_resolution(nw_privacy_context_t privacy_context, bool require_encrypted_name_resolution,
                                                          nw_resolver_config_t _Nullable fallback_resolver_config);
void nw_privacy_context_add_proxy(nw_privacy_context_t privacy_context, nw_proxy_config_t proxy_config);
void nw_privacy_context_clear_proxies(nw_privacy_context_t privacy_context);
nw_resolver_config_t nw_resolver_config_create_https(nw_endpoint_t url_endpoint) MOS_NW_RET;
nw_resolver_config_t nw_resolver_config_create_tls(nw_endpoint_t server_endpoint) MOS_NW_RET;
void nw_resolver_config_add_server_address(nw_resolver_config_t config, nw_endpoint_t server_address);
typedef void (^mos_nw_proxy_domain_enumerator_t)(const char *domain);
nw_relay_hop_t nw_relay_hop_create(nw_endpoint_t _Nullable http3_relay_endpoint, nw_endpoint_t _Nullable http2_relay_endpoint,
                                   nw_protocol_options_t _Nullable relay_tls_options) MOS_NW_RET;
void nw_relay_hop_add_additional_http_header_field(nw_relay_hop_t relay_hop, const char *field_name, const char *field_value);
nw_proxy_config_t nw_proxy_config_create_relay(nw_relay_hop_t first_hop, nw_relay_hop_t _Nullable second_hop) MOS_NW_RET;
nw_proxy_config_t nw_proxy_config_create_oblivious_http(nw_relay_hop_t relay, const char *relay_resource_path,
                                                        const uint8_t *gateway_key_config, size_t gateway_key_config_length) MOS_NW_RET;
nw_proxy_config_t nw_proxy_config_create_http_connect(nw_endpoint_t proxy_endpoint, nw_protocol_options_t _Nullable proxy_tls_options) MOS_NW_RET;
nw_proxy_config_t nw_proxy_config_create_socksv5(nw_endpoint_t proxy_endpoint) MOS_NW_RET;
void nw_proxy_config_set_username_and_password(nw_proxy_config_t proxy_config, const char *username, const char *_Nullable password);
void nw_proxy_config_set_failover_allowed(nw_proxy_config_t proxy_config, bool failover_allowed);
bool nw_proxy_config_get_failover_allowed(nw_proxy_config_t proxy_config);
void nw_proxy_config_add_match_domain(nw_proxy_config_t config, const char *match_domain);
void nw_proxy_config_clear_match_domains(nw_proxy_config_t config);
void nw_proxy_config_add_excluded_domain(nw_proxy_config_t config, const char *excluded_domain);
void nw_proxy_config_clear_excluded_domains(nw_proxy_config_t config);
void nw_proxy_config_enumerate_match_domains(nw_proxy_config_t config, __attribute__((noescape)) mos_nw_proxy_domain_enumerator_t enumerator);
void nw_proxy_config_enumerate_excluded_domains(nw_proxy_config_t config, __attribute__((noescape)) mos_nw_proxy_domain_enumerator_t enumerator);

/* ---- caminho e monitor */
typedef void (^mos_nw_path_monitor_update_handler_t)(nw_path_t path);
typedef bool (^mos_nw_path_enumerate_interfaces_block_t)(nw_interface_t interface);
typedef bool (^mos_nw_path_enumerate_gateways_block_t)(nw_endpoint_t gateway);
nw_path_monitor_t nw_path_monitor_create(void) MOS_NW_RET;
nw_path_monitor_t nw_path_monitor_create_with_type(int required_interface_type) MOS_NW_RET;
nw_path_monitor_t nw_path_monitor_create_for_ethernet_channel(void) MOS_NW_RET;
void nw_path_monitor_prohibit_interface_type(nw_path_monitor_t monitor, int interface_type);
void nw_path_monitor_set_queue(nw_path_monitor_t monitor, dispatch_queue_t queue);
void nw_path_monitor_set_update_handler(nw_path_monitor_t monitor, mos_nw_path_monitor_update_handler_t update_handler);
void nw_path_monitor_start(nw_path_monitor_t monitor);
void nw_path_monitor_cancel(nw_path_monitor_t monitor);
int nw_path_get_status(nw_path_t path);
int nw_path_get_unsatisfied_reason(nw_path_t path);
int nw_path_get_link_quality(nw_path_t path);
bool nw_path_is_expensive(nw_path_t path);
bool nw_path_is_constrained(nw_path_t path);
bool nw_path_is_ultra_constrained(nw_path_t path);
bool nw_path_has_ipv4(nw_path_t path);
bool nw_path_has_ipv6(nw_path_t path);
bool nw_path_has_dns(nw_path_t path);
bool nw_path_uses_interface_type(nw_path_t path, int interface_type);
void nw_path_enumerate_interfaces(nw_path_t path, __attribute__((noescape)) mos_nw_path_enumerate_interfaces_block_t enumerate_block);
void nw_path_enumerate_gateways(nw_path_t path, __attribute__((noescape)) mos_nw_path_enumerate_gateways_block_t enumerate_block);
nw_endpoint_t _Nullable nw_path_copy_effective_local_endpoint(nw_path_t path) MOS_NW_RET;
nw_endpoint_t _Nullable nw_path_copy_effective_remote_endpoint(nw_path_t path) MOS_NW_RET;

/* ---- contexto de conteúdo */
typedef void (^mos_nw_content_context_foreach_block_t)(nw_protocol_metadata_t metadata);
/* criados no primeiro objeto nw_* (nw_init_classes): antes disso são NULL */
extern nw_content_context_t _Nullable _nw_content_context_default_message;
extern nw_content_context_t _Nullable _nw_content_context_final_send;
extern nw_content_context_t _Nullable _nw_content_context_default_stream;
nw_content_context_t nw_content_context_create(const char *context_identifier) MOS_NW_RET;
const char *nw_content_context_get_identifier(nw_content_context_t context);
bool nw_content_context_get_is_final(nw_content_context_t context);
void nw_content_context_set_is_final(nw_content_context_t context, bool is_final);
uint64_t nw_content_context_get_expiration_milliseconds(nw_content_context_t context);
void nw_content_context_set_expiration_milliseconds(nw_content_context_t context, uint64_t expiration_milliseconds);
double nw_content_context_get_relative_priority(nw_content_context_t context);
void nw_content_context_set_relative_priority(nw_content_context_t context, double relative_priority);
void nw_content_context_set_antecedent(nw_content_context_t context, nw_content_context_t _Nullable antecedent_context);
nw_content_context_t _Nullable nw_content_context_copy_antecedent(nw_content_context_t context) MOS_NW_RET;
void nw_content_context_set_metadata_for_protocol(nw_content_context_t context, nw_protocol_metadata_t protocol_metadata);
nw_protocol_metadata_t _Nullable nw_content_context_copy_protocol_metadata(nw_content_context_t context, nw_protocol_definition_t protocol) MOS_NW_RET;
void nw_content_context_foreach_protocol_metadata(nw_content_context_t context, __attribute__((noescape)) mos_nw_content_context_foreach_block_t foreach_block);

/* ---- conexão */
typedef void (^mos_nw_connection_state_changed_handler_t)(int state, nw_error_t _Nullable error);
typedef void (^mos_nw_connection_boolean_event_handler_t)(bool value);
typedef void (^mos_nw_connection_path_event_handler_t)(nw_path_t path);
typedef void (^mos_nw_connection_receive_completion_t)(dispatch_data_t _Nullable content, nw_content_context_t _Nullable context,
                                                       bool is_complete, nw_error_t _Nullable error);
typedef void (^mos_nw_connection_send_completion_t)(nw_error_t _Nullable error);
typedef void (^mos_nw_connection_batch_block_t)(void);
nw_connection_t nw_connection_create(nw_endpoint_t endpoint, nw_parameters_t parameters) MOS_NW_RET;
nw_endpoint_t nw_connection_copy_endpoint(nw_connection_t connection) MOS_NW_RET;
nw_parameters_t nw_connection_copy_parameters(nw_connection_t connection) MOS_NW_RET;
void nw_connection_set_state_changed_handler(nw_connection_t connection, mos_nw_connection_state_changed_handler_t _Nullable handler);
void nw_connection_set_viability_changed_handler(nw_connection_t connection, mos_nw_connection_boolean_event_handler_t _Nullable handler);
void nw_connection_set_better_path_available_handler(nw_connection_t connection, mos_nw_connection_boolean_event_handler_t _Nullable handler);
void nw_connection_set_path_changed_handler(nw_connection_t connection, mos_nw_connection_path_event_handler_t _Nullable handler);
void nw_connection_set_queue(nw_connection_t connection, dispatch_queue_t queue);
void nw_connection_start(nw_connection_t connection);
void nw_connection_restart(nw_connection_t connection);
void nw_connection_cancel(nw_connection_t connection);
void nw_connection_force_cancel(nw_connection_t connection);
void nw_connection_cancel_current_endpoint(nw_connection_t connection);
void nw_connection_receive(nw_connection_t connection, uint32_t minimum_incomplete_length, uint32_t maximum_length,
                           mos_nw_connection_receive_completion_t completion);
void nw_connection_receive_message(nw_connection_t connection, mos_nw_connection_receive_completion_t completion);
void nw_connection_send(nw_connection_t connection, dispatch_data_t _Nullable content, nw_content_context_t context,
                        bool is_complete, mos_nw_connection_send_completion_t completion);
void nw_connection_batch(nw_connection_t connection, __attribute__((noescape)) mos_nw_connection_batch_block_t batch_block);
nw_path_t _Nullable nw_connection_copy_current_path(nw_connection_t connection) MOS_NW_RET;
nw_protocol_metadata_t _Nullable nw_connection_copy_protocol_metadata(nw_connection_t connection, nw_protocol_definition_t definition) MOS_NW_RET;
uint32_t nw_connection_get_maximum_datagram_size(nw_connection_t connection);

/* relatórios */
typedef void (^mos_nw_establishment_report_access_block_t)(nw_establishment_report_t _Nullable report);
typedef bool (^mos_nw_report_resolution_report_enumerator_t)(nw_resolution_report_t resolution_report);
typedef bool (^mos_nw_report_protocol_enumerator_t)(nw_protocol_definition_t protocol, uint64_t handshake_milliseconds,
                                                    uint64_t handshake_rtt_milliseconds);
typedef void (^mos_nw_data_transfer_report_collect_block_t)(nw_data_transfer_report_t report);
void nw_connection_access_establishment_report(nw_connection_t connection, dispatch_queue_t queue,
                                               mos_nw_establishment_report_access_block_t access_block);
uint64_t nw_establishment_report_get_duration_milliseconds(nw_establishment_report_t report);
uint64_t nw_establishment_report_get_attempt_started_after_milliseconds(nw_establishment_report_t report);
uint32_t nw_establishment_report_get_previous_attempt_count(nw_establishment_report_t report);
bool nw_establishment_report_get_used_proxy(nw_establishment_report_t report);
bool nw_establishment_report_get_proxy_configured(nw_establishment_report_t report);
nw_endpoint_t _Nullable nw_establishment_report_copy_proxy_endpoint(nw_establishment_report_t report) MOS_NW_RET;
void nw_establishment_report_enumerate_resolution_reports(nw_establishment_report_t report, __attribute__((noescape)) mos_nw_report_resolution_report_enumerator_t enumerate_block);
void nw_establishment_report_enumerate_protocols(nw_establishment_report_t report, __attribute__((noescape)) mos_nw_report_protocol_enumerator_t enumerate_block);
int nw_resolution_report_get_source(nw_resolution_report_t resolution_report);
uint64_t nw_resolution_report_get_milliseconds(nw_resolution_report_t resolution_report);
uint32_t nw_resolution_report_get_endpoint_count(nw_resolution_report_t resolution_report);
nw_endpoint_t nw_resolution_report_copy_successful_endpoint(nw_resolution_report_t resolution_report) MOS_NW_RET;
nw_endpoint_t nw_resolution_report_copy_preferred_endpoint(nw_resolution_report_t resolution_report) MOS_NW_RET;
int nw_resolution_report_get_protocol(nw_resolution_report_t resolution_report);
nw_data_transfer_report_t nw_connection_create_new_data_transfer_report(nw_connection_t connection) MOS_NW_RET;
void nw_data_transfer_report_collect(nw_data_transfer_report_t report, dispatch_queue_t queue, mos_nw_data_transfer_report_collect_block_t collect_block);
uint64_t nw_data_transfer_report_get_duration_milliseconds(nw_data_transfer_report_t report);
uint32_t nw_data_transfer_report_get_path_count(nw_data_transfer_report_t report);
uint64_t nw_data_transfer_report_get_received_ip_packet_count(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_sent_ip_packet_count(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_received_transport_byte_count(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_received_transport_duplicate_byte_count(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_received_transport_out_of_order_byte_count(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_sent_transport_byte_count(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_sent_transport_retransmitted_byte_count(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_transport_smoothed_rtt_milliseconds(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_transport_minimum_rtt_milliseconds(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_transport_rtt_variance(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_received_application_byte_count(nw_data_transfer_report_t report, uint32_t path_index);
uint64_t nw_data_transfer_report_get_sent_application_byte_count(nw_data_transfer_report_t report, uint32_t path_index);
nw_interface_t _Nullable nw_data_transfer_report_copy_path_interface(nw_data_transfer_report_t report, uint32_t path_index) MOS_NW_RET;
int nw_data_transfer_report_get_path_radio_type(nw_data_transfer_report_t report, uint32_t path_index);

/* ---- listener e anúncio */
typedef void (^mos_nw_listener_state_changed_handler_t)(int state, nw_error_t _Nullable error);
typedef void (^mos_nw_listener_new_connection_handler_t)(nw_connection_t connection);
typedef void (^mos_nw_listener_new_connection_group_handler_t)(nw_connection_group_t connection_group);
typedef void (^mos_nw_listener_advertised_endpoint_changed_handler_t)(nw_endpoint_t advertised_endpoint, bool added);
nw_listener_t _Nullable nw_listener_create_with_port(const char *port, nw_parameters_t parameters) MOS_NW_RET;
nw_listener_t _Nullable nw_listener_create(nw_parameters_t parameters) MOS_NW_RET;
nw_listener_t _Nullable nw_listener_create_with_launchd_key(nw_parameters_t parameters, const char *launchd_key) MOS_NW_RET;
void nw_listener_set_queue(nw_listener_t listener, dispatch_queue_t queue);
void nw_listener_set_state_changed_handler(nw_listener_t listener, mos_nw_listener_state_changed_handler_t _Nullable handler);
void nw_listener_set_new_connection_handler(nw_listener_t listener, mos_nw_listener_new_connection_handler_t _Nullable handler);
void nw_listener_set_new_connection_group_handler(nw_listener_t listener, mos_nw_listener_new_connection_group_handler_t _Nullable handler);
uint32_t nw_listener_get_new_connection_limit(nw_listener_t listener);
void nw_listener_set_new_connection_limit(nw_listener_t listener, uint32_t new_connection_limit);
void nw_listener_set_advertise_descriptor(nw_listener_t listener, nw_advertise_descriptor_t _Nullable advertise_descriptor);
void nw_listener_set_advertised_endpoint_changed_handler(nw_listener_t listener, mos_nw_listener_advertised_endpoint_changed_handler_t _Nullable handler);
uint16_t nw_listener_get_port(nw_listener_t listener);
void nw_listener_start(nw_listener_t listener);
void nw_listener_cancel(nw_listener_t listener);
nw_advertise_descriptor_t _Nullable nw_advertise_descriptor_create_bonjour_service(const char *_Nullable name, const char *type, const char *_Nullable domain) MOS_NW_RET;
nw_advertise_descriptor_t _Nullable nw_advertise_descriptor_create_application_service(const char *application_service_name) MOS_NW_RET;
void nw_advertise_descriptor_set_txt_record(nw_advertise_descriptor_t advertise_descriptor, const void *_Nullable txt_record, size_t txt_length);
void nw_advertise_descriptor_set_no_auto_rename(nw_advertise_descriptor_t advertise_descriptor, bool no_auto_rename);
void nw_advertise_descriptor_set_txt_record_object(nw_advertise_descriptor_t advertise_descriptor, nw_txt_record_t _Nullable txt_record);

/* ---- browser */
typedef void (^mos_nw_browser_browse_results_changed_handler_t)(nw_browse_result_t _Nullable old_result, nw_browse_result_t _Nullable new_result,
                                                                bool batch_complete);
typedef void (^mos_nw_browser_state_changed_handler_t)(int state, nw_error_t _Nullable error);
typedef bool (^mos_nw_browse_result_enumerate_interface_t)(nw_interface_t interface);
nw_browse_descriptor_t nw_browse_descriptor_create_bonjour_service(const char *type, const char *_Nullable domain) MOS_NW_RET;
nw_browse_descriptor_t nw_browse_descriptor_create_application_service(const char *application_service_name) MOS_NW_RET;
void nw_browse_descriptor_set_include_txt_record(nw_browse_descriptor_t descriptor, bool include_txt_record);
/* o nw_browser_create do mOS devolve NULL enquanto não há mDNS (chrome.c): o overlay trata o NULL */
nw_browser_t _Nullable nw_browser_create(nw_browse_descriptor_t descriptor, nw_parameters_t _Nullable parameters) MOS_NW_RET;
void nw_browser_set_queue(nw_browser_t browser, dispatch_queue_t queue);
void nw_browser_set_browse_results_changed_handler(nw_browser_t browser, mos_nw_browser_browse_results_changed_handler_t _Nullable handler);
void nw_browser_set_state_changed_handler(nw_browser_t browser, mos_nw_browser_state_changed_handler_t _Nullable state_changed_handler);
void nw_browser_start(nw_browser_t browser);
void nw_browser_cancel(nw_browser_t browser);
nw_endpoint_t nw_browse_result_copy_endpoint(nw_browse_result_t result) MOS_NW_RET;
size_t nw_browse_result_get_interfaces_count(nw_browse_result_t result);
nw_txt_record_t _Nullable nw_browse_result_copy_txt_record_object(nw_browse_result_t result) MOS_NW_RET;
void nw_browse_result_enumerate_interfaces(nw_browse_result_t result, __attribute__((noescape)) mos_nw_browse_result_enumerate_interface_t enumerator);

/* ---- grupos */
typedef bool (^mos_nw_group_descriptor_enumerate_endpoints_block_t)(nw_endpoint_t endpoint);
typedef void (^mos_nw_connection_group_state_changed_handler_t)(int state, nw_error_t _Nullable error);
typedef void (^mos_nw_connection_group_receive_handler_t)(dispatch_data_t _Nullable content, nw_content_context_t context, bool is_complete);
typedef void (^mos_nw_connection_group_send_completion_t)(nw_error_t _Nullable error);
typedef void (^mos_nw_connection_group_new_connection_handler_t)(nw_connection_t connection);
nw_group_descriptor_t nw_group_descriptor_create_multiplex(nw_endpoint_t remote_endpoint) MOS_NW_RET;
nw_group_descriptor_t nw_group_descriptor_create_multicast(nw_endpoint_t multicast_group) MOS_NW_RET;
bool nw_group_descriptor_add_endpoint(nw_group_descriptor_t descriptor, nw_endpoint_t endpoint);
void nw_group_descriptor_enumerate_endpoints(nw_group_descriptor_t descriptor, __attribute__((noescape)) mos_nw_group_descriptor_enumerate_endpoints_block_t enumerate_block);
void nw_multicast_group_descriptor_set_specific_source(nw_group_descriptor_t multicast_descriptor, nw_endpoint_t source);
void nw_multicast_group_descriptor_set_disable_unicast_traffic(nw_group_descriptor_t multicast_descriptor, bool disable_unicast_traffic);
nw_connection_group_t nw_connection_group_create(nw_group_descriptor_t group_descriptor, nw_parameters_t parameters) MOS_NW_RET;
void nw_connection_group_set_queue(nw_connection_group_t group, dispatch_queue_t queue);
void nw_connection_group_set_state_changed_handler(nw_connection_group_t group, mos_nw_connection_group_state_changed_handler_t _Nullable state_changed_handler);
void nw_connection_group_set_receive_handler(nw_connection_group_t group, uint32_t maximum_message_size, bool reject_oversized_messages,
                                             mos_nw_connection_group_receive_handler_t _Nullable receive_handler);
void nw_connection_group_set_new_connection_handler(nw_connection_group_t group, mos_nw_connection_group_new_connection_handler_t _Nullable new_connection_handler);
void nw_connection_group_start(nw_connection_group_t group);
void nw_connection_group_cancel(nw_connection_group_t group);
nw_endpoint_t _Nullable nw_connection_group_copy_remote_endpoint_for_message(nw_connection_group_t group, nw_content_context_t context) MOS_NW_RET;
nw_endpoint_t _Nullable nw_connection_group_copy_local_endpoint_for_message(nw_connection_group_t group, nw_content_context_t context) MOS_NW_RET;
nw_path_t _Nullable nw_connection_group_copy_path_for_message(nw_connection_group_t group, nw_content_context_t context) MOS_NW_RET;
nw_protocol_metadata_t _Nullable nw_connection_group_copy_protocol_metadata_for_message(nw_connection_group_t group, nw_content_context_t context,
                                                                                         nw_protocol_definition_t definition) MOS_NW_RET;
nw_protocol_metadata_t _Nullable nw_connection_group_copy_protocol_metadata(nw_connection_group_t group, nw_protocol_definition_t definition) MOS_NW_RET;
nw_connection_t _Nullable nw_connection_group_extract_connection_for_message(nw_connection_group_t group, nw_content_context_t context) MOS_NW_RET;
nw_connection_t _Nullable nw_connection_group_extract_connection(nw_connection_group_t group, nw_endpoint_t _Nullable endpoint,
                                                                 nw_protocol_options_t _Nullable protocol_options) MOS_NW_RET;
bool nw_connection_group_reinsert_extracted_connection(nw_connection_group_t group, nw_connection_t connection);
void nw_connection_group_reply(nw_connection_group_t group, nw_content_context_t inbound_message, nw_content_context_t outbound_message,
                               dispatch_data_t _Nullable content);
void nw_connection_group_send_message(nw_connection_group_t group, dispatch_data_t _Nullable content, nw_endpoint_t _Nullable endpoint,
                                      nw_content_context_t context, mos_nw_connection_group_send_completion_t completion);

/* ---- canal Ethernet */
typedef void (^mos_nw_ethernet_channel_state_changed_handler_t)(int state, nw_error_t _Nullable error);
typedef void (^mos_nw_ethernet_channel_receive_handler_t)(dispatch_data_t content, uint16_t vlan_tag, const uint8_t *local_address,
                                                          const uint8_t *remote_address);
typedef void (^mos_nw_ethernet_channel_send_completion_t)(nw_error_t _Nullable error);
nw_ethernet_channel_t _Nullable nw_ethernet_channel_create(uint16_t ether_type, nw_interface_t interface) MOS_NW_RET;
nw_ethernet_channel_t _Nullable nw_ethernet_channel_create_with_parameters(uint16_t ether_type, nw_interface_t interface, nw_parameters_t parameters) MOS_NW_RET;
void nw_ethernet_channel_set_state_changed_handler(nw_ethernet_channel_t ethernet_channel, mos_nw_ethernet_channel_state_changed_handler_t _Nullable handler);
void nw_ethernet_channel_set_queue(nw_ethernet_channel_t ethernet_channel, dispatch_queue_t queue);
uint32_t nw_ethernet_channel_get_maximum_payload_size(nw_ethernet_channel_t ethernet_channel);
void nw_ethernet_channel_start(nw_ethernet_channel_t ethernet_channel);
void nw_ethernet_channel_cancel(nw_ethernet_channel_t ethernet_channel);
void nw_ethernet_channel_set_receive_handler(nw_ethernet_channel_t ethernet_channel, mos_nw_ethernet_channel_receive_handler_t _Nullable handler);
void nw_ethernet_channel_send(nw_ethernet_channel_t ethernet_channel, dispatch_data_t content, uint16_t vlan_tag,
                              const uint8_t *remote_address, mos_nw_ethernet_channel_send_completion_t completion);

#pragma clang assume_nonnull end
