/*
 * mOS libSystem — libsystem_kernel: a API de Exclaves (exclaves_* e o trap _exclaves_ctl_trap).
 *
 * Exclaves são domínios isolados que rodam fora do XNU em Macs com Apple silicon recentes (serviços seguros de
 * sensores, áudio, "conclaves"). O mOS roda em x86_64 e ARM64 traduzido sem esse monitor: não há serviço, buffer,
 * sensor nem conclave para abrir. Toda função devolve KERN_NOT_SUPPORTED (46), que é o que o libsystem_kernel
 * devolve num kernel sem CONFIG_EXCLAVES, e zera as saídas de ponteiro que recebe quando dá para saber o tamanho
 * (portas, ids e contagens). Não compilado nem rodado nesta onda.
 */
#include "sys.h"

#define KERN_NOT_SUPPORTED 46
typedef int kern_return_t;

/* o trap cru: (operação, identificador, buffer, tamanho, ...) */
kern_return_t _exclaves_ctl_trap(u32 name, u32 operation_and_flags, u64 identifier, u64 buffer, u64 size, u64 size2, u64 offset, u64 status) { return KERN_NOT_SUPPORTED; }
/* chamadas que devolvem uma porta (mach_port_t *) no último argumento de saída */
#define EXC_PORT(name, ...) kern_return_t name(__VA_ARGS__, u32 *out) { if (out) *out = 0; return KERN_NOT_SUPPORTED; }
/* chamadas sem saída simples */
#define EXC(name, ...) kern_return_t name(__VA_ARGS__) { return KERN_NOT_SUPPORTED; }
EXC_PORT(exclaves_arbitrated_buffer_create, u32 port, const char *name, u64 size)
EXC_PORT(exclaves_audio_buffer_create, u32 port, const char *name, u64 size)
EXC_PORT(exclaves_inbound_buffer_create, u32 port, const char *name, u64 size)
EXC_PORT(exclaves_outbound_buffer_create, u32 port, const char *name, u64 size)
EXC_PORT(exclaves_named_buffer_create, u32 port, u64 id, u64 size)
EXC_PORT(exclaves_sensor_create, u32 port, const char *name)
EXC_PORT(exclaves_notification_create, u32 port, const char *name)
EXC_PORT(exclaves_exsurfaceroot_connection_create, u32 port, u64 flags)
EXC(exclaves_arbitrated_buffer_copyout, u32 buf, void *dst, u64 s1, u64 o1, u64 s2, u64 o2)
EXC(exclaves_audio_buffer_copyout, u32 buf, void *dst, u64 s1, u64 o1, u64 s2, u64 o2)
EXC(exclaves_audio_buffer_copyout_with_status, u32 buf, void *dst, u64 s1, u64 o1, u64 s2, u64 o2, u32 sensor, u64 *status)
EXC(exclaves_inbound_buffer_copyin, u32 buf, const void *src, u64 s1, u64 o1, u64 s2, u64 o2)
EXC(exclaves_outbound_buffer_copyout, u32 buf, void *dst, u64 s1, u64 o1, u64 s2, u64 o2)
EXC(exclaves_named_buffer_copyin, u32 buf, const void *src, u64 size, u64 off)
EXC(exclaves_named_buffer_copyout, u32 buf, void *dst, u64 size, u64 off)
EXC(exclaves_endpoint_call, u32 port, u64 id, void *tag, void *error)
EXC(exclaves_boot, u32 port, u32 stage)
EXC(exclaves_launch_conclave, u32 port, void *arg1, u64 len)
EXC(exclaves_conclave_enable_c2cc_recv, u32 port)
EXC(exclaves_c2cc_recv_loop, u32 port, void *cb)
EXC(exclaves_daemon_notification_register, u32 port, void *cb)
EXC(exclaves_daemon_notification_deregister, u32 port)
EXC(exclaves_sensor_start, u32 sensor, u64 flags, u32 *status)
EXC(exclaves_sensor_stop, u32 sensor, u64 flags, u32 *status)
EXC(exclaves_sensor_status, u32 sensor, u64 flags, u32 *status)
EXC(exclaves_indicator_min_on_time, u32 port, u64 flags, u64 *on_time, u64 *off_time)
EXC(exclaves_exsurfaceroot_surface_usecount_update, u32 conn, u64 id, int delta)
EXC(exclaves_aoe_setup, u32 *notify, u32 *service_count)
EXC(exclaves_aoe_enumerate_and_setup_services, void *cb, void *ctx)
EXC(exclaves_aoe_get_all_service_infos, void *infos, u32 *count)
EXC(exclaves_aoe_message_loop_with_service_id, u64 id, void *cb)
EXC(exclaves_aoe_work_loop_with_service_id, u64 id, void *cb)
EXC(exclaves_stats_describe, void *buf, u64 size)
EXC(exclaves_stats_read, void *buf, u64 size)
#undef EXC
#undef EXC_PORT
kern_return_t exclaves_lookup_service(u32 port, const char *name, u64 *id) { if (id) *id = 0; return KERN_NOT_SUPPORTED; }
kern_return_t exclaves_device_state(u32 port, u64 *state) { if (state) *state = 0; return KERN_NOT_SUPPORTED; }
/* contagem de estatísticas: nenhuma */
kern_return_t exclaves_stats_count(u64 *count) { if (count) *count = 0; return KERN_NOT_SUPPORTED; }
