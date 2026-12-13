/*
 * mOS — a parte da API C do Network.framework que o overlay Swift (../Network.swift) usa, com os nomes da Apple. As
 * funções são as do libSystem do mOS (userland/libsystem/nwnet.c). Os objetos nw_* lá são objetos ObjC com
 * nw_retain/nw_release; aqui eles ficam opacos (void *) e o overlay cuida da contagem de referências.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <dispatch/dispatch.h>

#pragma clang assume_nonnull begin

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

typedef void (^mos_nw_path_monitor_update_handler_t)(void *path);
typedef bool (^mos_nw_path_enumerate_interfaces_block_t)(void *interface);

void *_Nullable nw_retain(void *obj);
void nw_release(void *obj);

/* devolve +1 (nw_release no fim) */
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

int nw_interface_get_type(void *interface);
const char *_Nullable nw_interface_get_name(void *interface);
uint32_t nw_interface_get_index(void *interface);

#pragma clang assume_nonnull end
