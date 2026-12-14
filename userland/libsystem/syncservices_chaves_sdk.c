/*
 * mOS libSystem — SyncServices: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o SyncServices do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(ISyncAvailabilityChangedNotification, "com.apple.syncservices.ISyncAvailabilityChangedNotification")
K(ISyncChangePropertyActionKey, "ISyncChangePropertyActionKey")
K(ISyncChangePropertyClear, "clear")
K(ISyncChangePropertyNameKey, "ISyncChangePropertyNameKey")
K(ISyncChangePropertySet, "set")
K(ISyncChangePropertyValueIsDefaultKey, "ISyncChangePropertyValueIsDefault")
K(ISyncChangePropertyValueKey, "ISyncChangePropertyValueKey")
K(ISyncErrorDomain, "ISyncErrorDomain")
K(ISyncInvalidArgumentsException, "ISyncInvalidArgumentsException")
K(ISyncInvalidEntityException, "ISyncInvalidEntityException")
K(ISyncInvalidRecordException, "ISyncInvalidRecordException")
K(ISyncInvalidRecordIdentifiersKey, "ISyncInvalidRecordIdentifiersKey")
K(ISyncInvalidRecordReasonsKey, "ISyncInvalidRecordReasonsKey")
K(ISyncInvalidRecordsKey, "ISyncInvalidRecordsKey")
K(ISyncInvalidSchemaException, "ISyncInvalidSchemaException")
K(ISyncRecordEntityNameKey, "com.apple.syncservices.RecordEntityName")
K(ISyncServerUnavailableException, "ISyncServerUnavailableException")
K(ISyncSessionCancelledException, "ISyncSessionCancelledException")
K(ISyncSessionUnavailableException, "ISyncSessionUnavailableException")
K(ISyncUnsupportedEntityException, "ISyncUnsupportedEntityException")
