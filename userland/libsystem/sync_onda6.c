/*
 * mOS libSystem — SyncServices (onda 6 da cobertura): as constantes NSString de ISyncClient.h (tipos de cliente,
 * NS_DEPRECATED_MAC(10_4, 10_7)). Um cliente passa uma delas ao se registrar e compara o tipo devolvido pelo
 * -clientType com elas, então cada uma tem o mesmo texto que o SyncServices do macOS guarda nela (lido do framework do
 * próprio Mac com dlsym, só o texto).
 */
#include "sys.h"

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } sync6_k_t;
#define K(var, text) \
    static sync6_k_t var##_k = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_k;

K(ISyncClientTypeApplication, "app")
K(ISyncClientTypeDevice, "device")
K(ISyncClientTypeServer, "server")
K(ISyncClientTypePeer, "peer")
