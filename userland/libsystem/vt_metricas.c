/*
 * mOS libSystem — VideoToolbox: chaves das métricas de qualidade da compressão (erro quadrático médio por plano).
 *
 * O app liga kVTCompressionPropertyKey_CalculateMeanSquaredError na sessão e lê, em cada CMSampleBuffer codificado, o
 * anexo kVTSampleAttachmentKey_QualityMetrics: um dicionário com o MSE de luma e dos dois planos de croma. O valor de
 * cada chave é a própria palavra, como nas outras constantes kVT* do libSystem.
 * Sem codificador de hardware no mOS, a sessão de compressão não chega a produzir quadros com o anexo: as chaves
 * existem para o app montar os dicionários de propriedades e de leitura sem resolver um nome ausente.
 */
#include "foundation.h"

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } vtm_cf_t;
#define CFCONST(var, text) \
    static vtm_cf_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_s;

CFCONST(kVTCompressionPropertyKey_CalculateMeanSquaredError, "CalculateMeanSquaredError")
CFCONST(kVTSampleAttachmentKey_QualityMetrics, "QualityMetrics")
CFCONST(kVTSampleAttachmentQualityMetricsKey_LumaMeanSquaredError, "LumaMeanSquaredError")
CFCONST(kVTSampleAttachmentQualityMetricsKey_ChromaBlueMeanSquaredError, "ChromaBlueMeanSquaredError")
CFCONST(kVTSampleAttachmentQualityMetricsKey_ChromaRedMeanSquaredError, "ChromaRedMeanSquaredError")
