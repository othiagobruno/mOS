/*
 * mOS — a parte da API C do Network.framework que o overlay Swift (../Network*.swift) usa, com os nomes da Apple. As
 * funções são as do libSystem do mOS (userland/libsystem/nwnet.c). Os objetos nw_* lá são objetos ObjC com
 * nw_retain/nw_release; aqui eles ficam opacos (void *) e o overlay cuida da contagem de referências: tudo o que se
 * chama create/copy devolve +1. Os objetos de segurança (sec_protocol_options_t/metadata_t) saem com o tipo da Apple
 * (protocolo ObjC OS_sec_protocol_*), porque aparecem na API pública do overlay e no nome mangled dela.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <os/object.h>
#include <dispatch/dispatch.h>
#ifdef __OBJC__
#import <Foundation/Foundation.h>
#endif

#pragma clang assume_nonnull begin

/* os tipos de objeto do Security.framework que o Network expõe (SecProtocolObject.h da Apple) */
OS_OBJECT_DECL(sec_protocol_options);
OS_OBJECT_DECL(sec_protocol_metadata);

/* nw_interface_type_t / nw_path_status_t / nw_path_unsatisfied_reason_t: os valores da Apple */
enum {
    mos_nw_interface_type_other = 0,
    mos_nw_interface_type_wifi = 1,
    mos_nw_interface_type_cellular = 2,
    mos_nw_interface_type_wired = 3,
    mos_nw_interface_type_loopback = 4,
};
enum {
    mos_nw_path_status_invalid = 0,
    mos_nw_path_status_satisfied = 1,
    mos_nw_path_status_unsatisfied = 2,
    mos_nw_path_status_satisfiable = 3,
};
/* nw_endpoint_type_t */
enum {
    mos_nw_endpoint_type_invalid = 0,
    mos_nw_endpoint_type_address = 1,
    mos_nw_endpoint_type_host = 2,
    mos_nw_endpoint_type_bonjour_service = 3,
    mos_nw_endpoint_type_url = 4,
};
/* nw_connection_state_t / nw_listener_state_t */
enum {
    mos_nw_connection_state_invalid = 0,
    mos_nw_connection_state_waiting = 1,
    mos_nw_connection_state_preparing = 2,
    mos_nw_connection_state_ready = 3,
    mos_nw_connection_state_failed = 4,
    mos_nw_connection_state_cancelled = 5,
};
enum {
    mos_nw_listener_state_invalid = 0,
    mos_nw_listener_state_waiting = 1,
    mos_nw_listener_state_ready = 2,
    mos_nw_listener_state_failed = 3,
    mos_nw_listener_state_cancelled = 4,
};
/* nw_error_domain_t */
enum {
    mos_nw_error_domain_invalid = 0,
    mos_nw_error_domain_posix = 1,
    mos_nw_error_domain_dns = 2,
    mos_nw_error_domain_tls = 3,
};

typedef void (^mos_nw_path_monitor_update_handler_t)(void *path);
typedef bool (^mos_nw_path_enumerate_interfaces_block_t)(void *interface);
typedef bool (^mos_nw_path_enumerate_gateways_block_t)(void *endpoint);
typedef void (^mos_nw_state_handler_t)(int state, void *_Nullable error);
typedef void (^mos_nw_bool_handler_t)(bool value);
typedef void (^mos_nw_object_handler_t)(void *object);
typedef void (^mos_nw_optional_object_handler_t)(void *_Nullable object);
typedef void (^mos_nw_send_completion_t)(void *_Nullable error);
typedef void (^mos_nw_receive_completion_t)(void *_Nullable content, void *_Nullable context, bool is_complete,
                                            void *_Nullable error);
typedef void (^mos_nw_endpoint_changed_handler_t)(void *endpoint, bool added);
typedef void (^mos_nw_block_t)(void);
typedef void (^mos_nw_metadata_handler_t)(void *definition, void *metadata);
typedef void (^mos_nw_report_handler_t)(void *_Nullable report);
typedef void (^mos_nw_configure_t)(void *options);

void *_Nullable nw_retain(void *obj);
void nw_release(void *obj);

/* dispatch_data_t sem o tipo Swift (o overlay copia para Data e de volta) */
void *mos_dispatch_data_create(const void *_Nullable buffer, size_t size, void *_Nullable queue,
                               void *_Nullable destructor) __asm__("_dispatch_data_create");
void *mos_dispatch_data_create_map(void *data, const void *_Nullable *_Nullable buffer, size_t *_Nullable size)
    __asm__("_dispatch_data_create_map");
void mos_dispatch_release(void *object) __asm__("_dispatch_release");
void free(void *_Nullable p);

/* ---- caminho */
void *nw_path_monitor_create(void);
void *nw_path_monitor_create_with_type(int required_interface_type);
void nw_path_monitor_prohibit_interface_type(void *monitor, int interface_type);
void nw_path_monitor_set_queue(void *monitor, dispatch_queue_t queue);
void nw_path_monitor_set_update_handler(void *monitor, mos_nw_path_monitor_update_handler_t update_handler);
void nw_path_monitor_start(void *monitor);
void nw_path_monitor_cancel(void *monitor);

int nw_path_get_status(void *path);
int nw_path_get_unsatisfied_reason(void *path);
bool nw_path_is_expensive(void *path);
bool nw_path_is_constrained(void *path);
bool nw_path_has_ipv4(void *path);
bool nw_path_has_ipv6(void *path);
bool nw_path_has_dns(void *path);
bool nw_path_uses_interface_type(void *path, int interface_type);
void nw_path_enumerate_interfaces(void *path, __attribute__((noescape)) mos_nw_path_enumerate_interfaces_block_t enumerate_block);
void nw_path_enumerate_gateways(void *path, __attribute__((noescape)) mos_nw_path_enumerate_gateways_block_t enumerate_block);
void *_Nullable nw_path_copy_effective_local_endpoint(void *path);
void *_Nullable nw_path_copy_effective_remote_endpoint(void *path);

int nw_interface_get_type(void *interface);
const char *_Nullable nw_interface_get_name(void *interface);
uint32_t nw_interface_get_index(void *interface);

/* ---- erros */
int nw_error_get_error_domain(void *error);
int nw_error_get_error_code(void *error);

/* ---- endpoints */
void *nw_endpoint_create_host(const char *hostname, const char *port);
void *_Nullable nw_endpoint_create_address(const void *address);
void *_Nullable nw_endpoint_create_url(const char *url);
void *nw_endpoint_create_bonjour_service(const char *name, const char *type, const char *_Nullable domain);
int nw_endpoint_get_type(void *endpoint);
const char *_Nullable nw_endpoint_get_hostname(void *endpoint);
uint16_t nw_endpoint_get_port(void *endpoint);
const uint8_t *_Nullable nw_endpoint_get_address(void *endpoint);
const char *_Nullable nw_endpoint_get_url(void *endpoint);
const char *_Nullable nw_endpoint_get_bonjour_service_name(void *endpoint);
const char *_Nullable nw_endpoint_get_bonjour_service_type(void *endpoint);
const char *_Nullable nw_endpoint_get_bonjour_service_domain(void *endpoint);

/* ---- opções e definições de protocolo */
void *nw_tcp_create_options(void);
void *nw_udp_create_options(void);
void *nw_tls_create_options(void);
void *nw_ws_create_options(int version);
void nw_tcp_options_set_no_delay(void *o, bool v);
void nw_tcp_options_set_no_push(void *o, bool v);
void nw_tcp_options_set_enable_keepalive(void *o, bool v);
void nw_tcp_options_set_keepalive_count(void *o, uint32_t v);
void nw_tcp_options_set_keepalive_idle_time(void *o, uint32_t v);
void nw_tcp_options_set_keepalive_interval(void *o, uint32_t v);
void nw_tcp_options_set_connection_timeout(void *o, uint32_t v);
void nw_tcp_options_set_persist_timeout(void *o, uint32_t v);
void nw_tcp_options_set_retransmit_connection_drop_time(void *o, uint32_t v);
void nw_tcp_options_set_enable_fast_open(void *o, bool v);
void nw_tcp_options_set_maximum_segment_size(void *o, uint32_t v);
void nw_tcp_options_set_disable_ack_stretching(void *o, bool v);
void nw_tcp_options_set_disable_ecn(void *o, bool v);
void nw_tcp_options_set_retransmit_fin_drop(void *o, bool v);
void nw_udp_options_set_prefer_no_checksum(void *o, bool v);
sec_protocol_options_t _Nullable mos_nw_tls_copy_sec_protocol_options(void *o) __asm__("_nw_tls_copy_sec_protocol_options");
sec_protocol_metadata_t _Nullable mos_nw_tls_copy_sec_protocol_metadata(void *m) __asm__("_nw_tls_copy_sec_protocol_metadata");
void nw_ws_options_add_additional_header(void *o, const char *name, const char *value);
void nw_ws_options_add_subprotocol(void *o, const char *subprotocol);
void nw_ws_options_set_auto_reply_ping(void *o, bool v);
void nw_ws_options_set_maximum_message_size(void *o, size_t v);
void nw_ws_options_set_skip_handshake(void *o, bool v);
void *nw_ws_create_metadata(int opcode);
int nw_ws_metadata_get_opcode(void *m);
void nw_ws_metadata_set_close_code(void *m, int code);
int nw_ws_metadata_get_close_code(void *m);
void nw_ip_options_set_version(void *o, int v);
void nw_ip_options_set_hop_limit(void *o, uint8_t v);
void nw_ip_options_set_use_minimum_mtu(void *o, bool v);
void nw_ip_options_set_disable_fragmentation(void *o, bool v);
void nw_ip_options_set_calculate_receive_time(void *o, bool v);
void nw_ip_options_set_local_address_preference(void *o, int v);

void *nw_protocol_copy_tcp_definition(void);
void *nw_protocol_copy_udp_definition(void);
void *nw_protocol_copy_tls_definition(void);
void *nw_protocol_copy_ws_definition(void);
void *nw_protocol_copy_ip_definition(void);
void *_Nullable nw_protocol_options_copy_definition(void *o);
bool nw_protocol_definition_is_equal(void *a, void *b);
bool nw_protocol_options_is_tcp(void *o);
bool nw_protocol_options_is_udp(void *o);
bool nw_protocol_options_is_tls(void *o);
bool nw_protocol_options_is_ws(void *o);
bool nw_protocol_metadata_is_tls(void *m);
bool nw_protocol_metadata_is_ws(void *m);

/* ---- parâmetros e pilha */
void *nw_parameters_create(void);
/* configuração nula: sem TLS/DTLS e transporte padrão (o overlay troca as opções depois) */
void *nw_parameters_create_secure_tcp(mos_nw_configure_t _Nullable configure_tls, mos_nw_configure_t _Nullable configure_tcp);
void *nw_parameters_create_secure_udp(mos_nw_configure_t _Nullable configure_dtls, mos_nw_configure_t _Nullable configure_udp);
void *nw_parameters_copy(void *p);
void *nw_parameters_copy_default_protocol_stack(void *p);
void nw_protocol_stack_prepend_application_protocol(void *s, void *o);
void nw_protocol_stack_clear_application_protocols(void *s);
void nw_protocol_stack_iterate_application_protocols(void *s, __attribute__((noescape)) mos_nw_object_handler_t b);
void *_Nullable nw_protocol_stack_copy_transport_protocol(void *s);
void nw_protocol_stack_set_transport_protocol(void *s, void *o);
void *_Nullable nw_protocol_stack_copy_internet_protocol(void *s);
void nw_parameters_set_local_endpoint(void *p, void *_Nullable e);
void *_Nullable nw_parameters_copy_local_endpoint(void *p);
void nw_parameters_set_required_interface_type(void *p, int t);
int nw_parameters_get_required_interface_type(void *p);
void nw_parameters_require_interface(void *p, void *_Nullable i);
void *_Nullable nw_parameters_copy_required_interface(void *p);
void nw_parameters_prohibit_interface_type(void *p, int t);
void nw_parameters_clear_prohibited_interface_types(void *p);
void nw_parameters_set_prohibit_expensive(void *p, bool v);
bool nw_parameters_get_prohibit_expensive(void *p);
void nw_parameters_set_prohibit_constrained(void *p, bool v);
bool nw_parameters_get_prohibit_constrained(void *p);
void nw_parameters_set_reuse_local_address(void *p, bool v);
bool nw_parameters_get_reuse_local_address(void *p);
void nw_parameters_set_include_peer_to_peer(void *p, bool v);
bool nw_parameters_get_include_peer_to_peer(void *p);
void nw_parameters_set_fast_open_enabled(void *p, bool v);
bool nw_parameters_get_fast_open_enabled(void *p);
void nw_parameters_set_service_class(void *p, int v);
int nw_parameters_get_service_class(void *p);
void nw_parameters_set_multipath_service(void *p, int v);
int nw_parameters_get_multipath_service(void *p);
void nw_parameters_set_local_only(void *p, bool v);
bool nw_parameters_get_local_only(void *p);
void nw_parameters_set_prefer_no_proxy(void *p, bool v);
bool nw_parameters_get_prefer_no_proxy(void *p);
void nw_parameters_set_expired_dns_behavior(void *p, int v);

/* ---- contexto de conteúdo */
extern void *_Nullable _nw_content_context_default_message;
extern void *_Nullable _nw_content_context_final_send;
extern void *_Nullable _nw_content_context_default_stream;
void *nw_content_context_create(const char *identifier);
const char *_Nullable nw_content_context_get_identifier(void *c);
bool nw_content_context_get_is_final(void *c);
void nw_content_context_set_is_final(void *c, bool v);
uint64_t nw_content_context_get_expiration_milliseconds(void *c);
void nw_content_context_set_expiration_milliseconds(void *c, uint64_t v);
double nw_content_context_get_relative_priority(void *c);
void nw_content_context_set_relative_priority(void *c, double v);
void nw_content_context_set_metadata_for_protocol(void *c, void *m);
void nw_content_context_foreach_protocol_metadata(void *c, __attribute__((noescape)) mos_nw_metadata_handler_t b);
void nw_content_context_set_antecedent(void *c, void *_Nullable a);
void *_Nullable nw_content_context_copy_antecedent(void *c);

/* ---- conexão */
void *_Nullable nw_connection_create(void *endpoint, void *parameters);
void nw_connection_set_queue(void *c, dispatch_queue_t q);
void nw_connection_set_state_changed_handler(void *c, mos_nw_state_handler_t _Nullable b);
void nw_connection_set_viability_changed_handler(void *c, mos_nw_bool_handler_t _Nullable b);
void nw_connection_set_better_path_available_handler(void *c, mos_nw_bool_handler_t _Nullable b);
void nw_connection_set_path_changed_handler(void *c, mos_nw_object_handler_t _Nullable b);
void *_Nullable nw_connection_copy_endpoint(void *c);
void *_Nullable nw_connection_copy_parameters(void *c);
void *_Nullable nw_connection_copy_current_path(void *c);
uint32_t nw_connection_get_maximum_datagram_size(void *c);
void *_Nullable nw_connection_copy_protocol_metadata(void *c, void *definition);
void nw_connection_send(void *c, void *_Nullable content, void *context, bool is_complete,
                        mos_nw_send_completion_t _Nullable completion);
void nw_connection_receive(void *c, uint32_t minimum, uint32_t maximum, mos_nw_receive_completion_t completion);
void nw_connection_receive_message(void *c, mos_nw_receive_completion_t completion);
void nw_connection_start(void *c);
void nw_connection_restart(void *c);
void nw_connection_cancel(void *c);
void nw_connection_force_cancel(void *c);
void nw_connection_cancel_current_endpoint(void *c);

/* ---- listener */
void *_Nullable nw_listener_create(void *parameters);
void *_Nullable nw_listener_create_with_port(const char *port, void *parameters);
void nw_listener_set_queue(void *l, dispatch_queue_t q);
void nw_listener_set_state_changed_handler(void *l, mos_nw_state_handler_t _Nullable b);
void nw_listener_set_new_connection_handler(void *l, mos_nw_object_handler_t _Nullable b);
void nw_listener_set_advertised_endpoint_changed_handler(void *l, mos_nw_endpoint_changed_handler_t _Nullable b);
void nw_listener_set_new_connection_limit(void *l, uint32_t n);
uint32_t nw_listener_get_new_connection_limit(void *l);
uint16_t nw_listener_get_port(void *l);
void nw_listener_start(void *l);
void nw_listener_cancel(void *l);

#ifdef __OBJC__
/* só o que a extensão URLSessionConfiguration.proxyConfigurations (macOS 14) usa; a classe é a do libSystem
 * (nsurlsession.c). O cabeçalho ObjC do Foundation do overlay (sdk/Foundation) ainda não declara o NSURLSession */
__attribute__((swift_name("URLSessionConfiguration")))
@interface NSURLSessionConfiguration : NSObject
@property (nullable, copy) NSDictionary *connectionProxyDictionary;
@end
#endif

#pragma clang assume_nonnull end
