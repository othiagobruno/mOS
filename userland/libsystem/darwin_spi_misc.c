/*
 * mOS libSystem — pedaços avulsos de SPI de várias bibliotecas de /usr/lib/system que os apps importam direto:
 *
 * libsystem_trace (<os/state_private.h>)
 *   os_state_add_handler(fila, bloco) / os_state_remove_handler(h): o macOS só chama esses blocos quando alguém
 *   pede o estado do processo (sysdiagnose, relatório de travamento). O mOS não tem quem peça: o registro devolve um
 *   identificador válido e o bloco nunca roda, que é o que um processo vê no macOS fora dessas ocasiões.
 *
 * libsystem_featureflags (<os/feature_private.h>)
 *   _os_feature_enabled_impl(domínio, nome) / _os_feature_enabled_simple_impl(...): o mOS não tem o banco de
 *   FeatureFlags (/System/Library/FeatureFlags); toda flag vale o padrão "desligada". Stub honesto.
 *
 * libcache (<cache.h>)
 *   cache_simulate_memory_warning_event(tipo): esvazia os caches do libcache como num aviso de memória. O libcache
 *   não existe no mOS, então não há cache a esvaziar: não faz nada.
 *
 * libsystem_info (si_module.h, SPI do Libinfo)
 *   si_module_with_name/si_module_retain/si_module_release/si_module_name/si_module_allows_caching: módulos com os
 *   nomes do Libinfo ("search", "file", "cache", "mdns", "ds"); o mOS não tem o despachante assíncrono do Libinfo.
 *   si_async_call devolve MACH_PORT_NULL (o chamador trata como falha e usa a chamada síncrona), si_async_cancel e
 *   si_async_handle_reply não fazem nada, si_item_release/si_item_retain contam referências. Stub honesto.
 * Código próprio.
 */
#include "sys.h"

void *calloc(size_t n, size_t s);
void free(void *p);
int strcmp(const char *a, const char *b);

/* ---------------------------------------------------------------- os_state */
static volatile u64 g_state_next;
u64 os_state_add_handler(void *queue, void *block) {
    (void)queue;
    if (!block) return 0;
    return __atomic_add_fetch(&g_state_next, 1, __ATOMIC_RELAXED);
}
void os_state_remove_handler(u64 handle) { (void)handle; }

/* ---------------------------------------------------------------- feature flags */
_Bool _os_feature_enabled_impl(const char *domain, const char *feature) {
    (void)domain; (void)feature;
    return 0;
}
_Bool _os_feature_enabled_simple_impl(const char *domain, const char *feature, _Bool fallback) {
    (void)domain; (void)feature;
    return fallback;
}

/* ---------------------------------------------------------------- libcache */
void cache_simulate_memory_warning_event(u64 type) { (void)type; }

/* ---------------------------------------------------------------- Libinfo: si_module / si_item */
typedef struct si_mod { const char *name; volatile i32 refs; u32 flags; } si_mod_t;
static si_mod_t g_mods[] = {
    {"search", 1 << 30, 0}, {"file", 1 << 30, 1}, {"cache", 1 << 30, 0}, {"mdns", 1 << 30, 0}, {"ds", 1 << 30, 0},
};

si_mod_t *si_module_with_name(const char *name) {
    if (!name) return 0;
    for (u32 i = 0; i < sizeof g_mods / sizeof *g_mods; i++)
        if (!strcmp(g_mods[i].name, name)) return &g_mods[i];
    return 0;
}
si_mod_t *si_module_retain(si_mod_t *m) { return m; }     /* módulos estáticos: imortais */
void si_module_release(si_mod_t *m) { (void)m; }
const char *si_module_name(si_mod_t *m) { return m ? m->name : 0; }
int si_module_allows_caching(si_mod_t *m) { return m && m->flags ? 1 : 0; }

/* si_item_t: cabeçalho { module, type, refcount, ... }. Só o refcount importa para quem libera. */
typedef struct { si_mod_t *module; i32 type; volatile i32 refcount; } si_item_t;
si_item_t *si_item_retain(si_item_t *it) {
    if (it) __atomic_add_fetch(&it->refcount, 1, __ATOMIC_RELAXED);
    return it;
}
void si_item_release(si_item_t *it) {
    if (!it || it->refcount == -1) return;                  /* -1: imortal, como no Libinfo */
    if (__atomic_sub_fetch(&it->refcount, 1, __ATOMIC_ACQ_REL) <= 0) free(it);
}

u32 si_async_call(si_mod_t *si, u32 call, const char *s1, const char *s2, const char *s3, u32 n1, u32 n2, u32 n3,
                  u32 n4, void *callback, void *context) {
    (void)si; (void)call; (void)s1; (void)s2; (void)s3; (void)n1; (void)n2; (void)n3; (void)n4; (void)callback; (void)context;
    return 0;                                               /* MACH_PORT_NULL */
}
void si_async_cancel(u32 port) { (void)port; }
void si_async_handle_reply(void *msg) { (void)msg; }
