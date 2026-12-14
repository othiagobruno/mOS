/*
 * mOS — a parte C do ColorSync que o overlay Swift (../*.swift) usa, com os nomes do SDK da Apple, para os nomes
 * mangled saírem iguais ($sSo19ColorSyncProfileRefa9ColorSyncE...). As funções são as do libSystem do mOS
 * (colorsync.c, colorsync_cf.inc, colorsync_more.inc). Só o overlay Swift lê este cabeçalho: os apps foram compilados
 * contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#include <CoreFoundation/CoreFoundation.h>

CF_IMPLICIT_BRIDGING_ENABLED
CF_ASSUME_NONNULL_BEGIN

typedef const struct CF_BRIDGED_TYPE(id) ColorSyncProfile *ColorSyncProfileRef;
typedef struct CF_BRIDGED_TYPE(id) ColorSyncProfile *ColorSyncMutableProfileRef;

CF_EXPORT ColorSyncMutableProfileRef _Nullable ColorSyncProfileCreateMutableCopy(ColorSyncProfileRef prof) CF_RETURNS_RETAINED;
CF_EXPORT bool ColorSyncProfileContainsTag(ColorSyncProfileRef prof, CFStringRef signature);
CF_EXPORT CFDataRef _Nullable ColorSyncProfileCopyTag(ColorSyncProfileRef prof, CFStringRef signature) CF_RETURNS_RETAINED;
CF_EXPORT void ColorSyncProfileSetTag(ColorSyncMutableProfileRef prof, CFStringRef signature, CFDataRef data);
CF_EXPORT void ColorSyncProfileRemoveTag(ColorSyncMutableProfileRef prof, CFStringRef signature);

CF_ASSUME_NONNULL_END
CF_IMPLICIT_BRIDGING_DISABLED
