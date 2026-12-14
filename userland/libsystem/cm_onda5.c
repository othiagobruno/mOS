/*
 * Constantes públicas do CoreMedia que faltavam (onda 5 da cobertura): chaves de anexo de amostra (CMSampleBuffer.h),
 * chaves do dicionário HEVCTemporalLevelInfo e o sabor ISO da descrição de som (CMFormatDescription.h). Os textos são
 * os mesmos do CoreMedia, porque essas chaves viajam em dicionários entre frameworks e arquivos.
 * Tipos de cada valor, como no SDK:
 *   PartialSync               CFBoolean (só vale se NotSync for falso)
 *   HEVCTemporalLevelInfo     CFDictionary com as chaves kCMHEVCTemporalLevelInfoKey_* (CFNumber)
 *   HEVCSyncSampleNALUnitType CFNumber (grupo de amostra 'sync')
 *   TrimDurationAtStart       CFDictionary de CMTime (corte no início do buffer)
 */
#include "foundation.h"

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } cm5_cf_t;
#define K5(var, text) \
    static cm5_cf_t var##_s5 = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_s5;

/* CMSampleBuffer.h: anexos por amostra e por buffer */
K5(kCMSampleAttachmentKey_PartialSync, "PartialSync")
K5(kCMSampleAttachmentKey_HEVCTemporalLevelInfo, "HEVCTemporalLevelInfo")
K5(kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType, "HEVCSyncSampleNALUnitType")
K5(kCMSampleBufferAttachmentKey_TrimDurationAtStart, "TrimDurationAtStart")

/* CMSampleBuffer.h: chaves do dicionário de kCMSampleAttachmentKey_HEVCTemporalLevelInfo */
K5(kCMHEVCTemporalLevelInfoKey_TemporalLevel, "TemporalLevel")
K5(kCMHEVCTemporalLevelInfoKey_ProfileIndex, "ProfileIndex")
K5(kCMHEVCTemporalLevelInfoKey_TierFlag, "TierFlag")
K5(kCMHEVCTemporalLevelInfoKey_LevelIndex, "LevelIndex")

/* CMFormatDescription.h: CMSoundDescriptionFlavor (MP4 e família ISO) */
K5(kCMSoundDescriptionFlavor_ISOFamily, "ISOFamily")
