/* mOS libSystem — CoreML (onda 8): as classes de dados públicas que faltavam.
 *
 * O mOS não tem runtime de modelos (compilador de .mlmodel/.mlpackage, ANE, GPU do CoreML); coreml.c tem o que
 * funciona sem ele. Aqui ficam as classes que o CoreML monta ao descrever um modelo e que o app só lê, mais as de
 * treino no dispositivo:
 *
 *  - restrições e descrições: MLImageSize, MLImageSizeConstraint, MLImageConstraint, MLNumericConstraint,
 *    MLMultiArrayShapeConstraint, MLMultiArrayConstraint, MLDictionaryConstraint, MLSequenceConstraint,
 *    MLStateConstraint, MLParameterDescription e MLModelDescription. As propriedades moram no dicionário do objeto
 *    (cx_pb_bag); o que ninguém gravou é nil/0, como num objeto alloc/init do macOS. NSSecureCoding com as chaves que
 *    o CoreML do macOS grava (medidas com NSKeyedArchiver no host: pixelsWideRange_loc, imageSizeSet, shapeSet...).
 *    O MLFeatureDescription (classe vazia do classes_corpus.c) ganha name/type/isOptional, as restrições por tipo e a
 *    mesma codificação;
 *  - MLKey, MLParameterKey e MLMetricKey: as chaves da classe têm o nome da propriedade ("learningRate"), cada acesso
 *    devolve um objeto novo, igualdade e hash por nome e escopo, scopedTo: devolve um MLKey com o escopo, descrição
 *    "escopo.nome", codificação MLKeyName/MLKeyScope;
 *  - MLSequence: sequência de String ou de Int64; stringValues/int64Values de outro tipo devolvem lista vazia;
 *  - MLTask/MLUpdateTask/MLUpdateContext/MLUpdateProgressHandlers: a tarefa tem identificador (UUID) e estado
 *    (suspensa -> rodando -> cancelando/concluída). As fábricas de MLUpdateTask precisam de um modelo compilado e
 *    atualizável: sem arquivo devolvem nil e o erro "Invalid URL for .mlmodel." (MLModelErrorGeneric, com o
 *    NSFileReadNoSuchFileError por baixo, como no macOS); com arquivo devolvem nil e MLModelErrorGeneric, porque
 *    não há compilador de modelos para treinar;
 *  - MLModelStructure e a família MLModelStructure* (rede neural, pipeline, programa ML): +loadContentsOfURL: e
 *    +loadModelAsset: chamam o bloco numa fila global com (nil, NSError) — "The model is not found at URL: ..." sem
 *    arquivo, MLModelErrorGeneric com arquivo (o formato do modelo não é lido aqui). Os objetos da árvore têm as
 *    propriedades do header, lidas do dicionário;
 *  - MLState (getMultiArrayForStateNamed:handler: chama o bloco com o buffer do estado que tem esse nome),
 *    MLComputePlanCost (weight) e MLComputePlanDeviceUsage (dispositivos suportados e preferido).
 *
 * Registrado por cx_coreml_onda8_init (depois do cx_corpus_classes_init, que cria o MLFeatureDescription).
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
const char *sel_getName(SEL s);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
id cx_pb_bag(id o);
void *objc_getProtocol(const char *name);
BOOL class_addProtocol(cx_class_t *c, void *p);
void cx_add_cmethod(cx_class_t *cls, const char *sel, void *imp);
void *dispatch_get_global_queue(long prio, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *calloc(size_t n, size_t s);
void free(void *p);

#define M8_DEF(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n); cx_class_t n##_m __asm__("OBJC_METACLASS_$_" #n);
M8_DEF(MLKey) M8_DEF(MLMetricKey) M8_DEF(MLParameterKey)
M8_DEF(MLImageSize) M8_DEF(MLImageSizeConstraint) M8_DEF(MLImageConstraint) M8_DEF(MLNumericConstraint)
M8_DEF(MLMultiArrayShapeConstraint) M8_DEF(MLMultiArrayConstraint) M8_DEF(MLDictionaryConstraint)
M8_DEF(MLSequenceConstraint) M8_DEF(MLStateConstraint) M8_DEF(MLParameterDescription) M8_DEF(MLModelDescription)
M8_DEF(MLSequence) M8_DEF(MLState) M8_DEF(MLTask) M8_DEF(MLUpdateTask) M8_DEF(MLUpdateContext)
M8_DEF(MLUpdateProgressHandlers) M8_DEF(MLComputePlanCost) M8_DEF(MLComputePlanDeviceUsage)
M8_DEF(MLModelStructure) M8_DEF(MLModelStructureNeuralNetwork) M8_DEF(MLModelStructureNeuralNetworkLayer)
M8_DEF(MLModelStructurePipeline) M8_DEF(MLModelStructureProgram) M8_DEF(MLModelStructureProgramArgument)
M8_DEF(MLModelStructureProgramBinding) M8_DEF(MLModelStructureProgramBlock) M8_DEF(MLModelStructureProgramFunction)
M8_DEF(MLModelStructureProgramNamedValueType) M8_DEF(MLModelStructureProgramOperation)
M8_DEF(MLModelStructureProgramValue) M8_DEF(MLModelStructureProgramValueType)

static id m8_cls(const char *n) { return (id)cx_class_named(n); }

/* ---------------------------------------------------------------- tabela de propriedades
 * kind: o objeto, q NSInteger, I OSType, d double, B BOOL, R NSRange (chaves key_loc/key_len),
 * C restrição do MLFeatureDescription (só getter; aux = MLFeatureType exigido). sel 0 = só codificação. */
typedef struct { const char *cls, *sel, *key; char kind; int aux; } m8_prop_t;
static const m8_prop_t M8_PROPS[] = {
    {"MLImageSize", "pixelsWide", "pixelsWide", 'q', 0},
    {"MLImageSize", "pixelsHigh", "pixelsHigh", 'q', 0},
    {"MLImageSizeConstraint", "type", "type", 'q', 0},
    {"MLImageSizeConstraint", "pixelsWideRange", "pixelsWideRange", 'R', 0},
    {"MLImageSizeConstraint", "pixelsHighRange", "pixelsHighRange", 'R', 0},
    {"MLImageSizeConstraint", "enumeratedImageSizes", "imageSizeSet", 'o', 0},
    {"MLImageConstraint", "pixelsHigh", "pixelsHigh", 'q', 0},
    {"MLImageConstraint", "pixelsWide", "pixelsWide", 'q', 0},
    {"MLImageConstraint", "pixelFormatType", "pixelType", 'I', 0},
    {"MLImageConstraint", "sizeConstraint", "sizeConstraint", 'o', 0},
    {"MLNumericConstraint", "minNumber", "minNumber", 'o', 0},
    {"MLNumericConstraint", "maxNumber", "maxNumber", 'o', 0},
    {"MLNumericConstraint", "enumeratedNumbers", "enumeratedNumbers", 'o', 0},
    {"MLMultiArrayShapeConstraint", "type", "type", 'q', 0},
    {"MLMultiArrayShapeConstraint", "sizeRangeForDimension", "sizeRangeForDimension", 'o', 0},
    {"MLMultiArrayShapeConstraint", "enumeratedShapes", "shapeSet", 'o', 0},
    {"MLMultiArrayConstraint", "shape", "shape", 'o', 0},
    {"MLMultiArrayConstraint", "dataType", "dataType", 'q', 0},
    {"MLMultiArrayConstraint", "shapeConstraint", "shapeConstraint", 'o', 0},
    {"MLDictionaryConstraint", "keyType", "keyType", 'q', 0},
    {"MLSequenceConstraint", "valueDescription", "valueDescription", 'o', 0},
    {"MLSequenceConstraint", "countRange", "countRange", 'R', 0},
    {"MLStateConstraint", "bufferShape", "shape", 'o', 0},
    {"MLStateConstraint", "dataType", "dataType", 'q', 0},
    {"MLParameterDescription", "key", "key", 'o', 0},
    {"MLParameterDescription", "defaultValue", "defaultValue", 'o', 0},
    {"MLParameterDescription", "numericConstraint", "numericConstraint", 'o', 0},
    {"MLModelDescription", "inputDescriptionsByName", "inputDescriptionsByName", 'o', 0},
    {"MLModelDescription", "outputDescriptionsByName", "outputDescriptionsByName", 'o', 0},
    {"MLModelDescription", "stateDescriptionsByName", "stateDescriptionsByName", 'o', 0},
    {"MLModelDescription", "predictedFeatureName", "predictedFeatureName", 'o', 0},
    {"MLModelDescription", "predictedProbabilitiesName", "predictedProbabilitiesName", 'o', 0},
    {"MLModelDescription", "metadata", "metadata", 'o', 0},
    {"MLModelDescription", "classLabels", "classLabels", 'o', 0},
    {"MLModelDescription", "isUpdatable", "isUpdatable", 'B', 0},
    {"MLModelDescription", "trainingInputDescriptionsByName", "trainingInputDescriptionsByName", 'o', 0},
    {"MLModelDescription", "parameterDescriptionsByKey", "parameterDescriptionsByKey", 'o', 0},
    {"MLModelDescription", 0, "modelURL", 'o', 0},
    {"MLFeatureDescription", "name", "name", 'o', 0},
    {"MLFeatureDescription", "type", "type", 'q', 0},
    {"MLFeatureDescription", "isOptional", "optional", 'B', 0},
    {"MLFeatureDescription", 0, "constraints", 'o', 0},
    {"MLFeatureDescription", "imageConstraint", "constraints", 'C', 4},
    {"MLFeatureDescription", "multiArrayConstraint", "constraints", 'C', 5},
    {"MLFeatureDescription", "dictionaryConstraint", "constraints", 'C', 6},
    {"MLFeatureDescription", "sequenceConstraint", "constraints", 'C', 7},
    {"MLFeatureDescription", "stateConstraint", "constraints", 'C', 8},
    /* treino, estado e plano de cálculo (sem NSSecureCoding no macOS: as chaves são só do dicionário) */
    {"MLUpdateContext", "task", "task", 'o', 0},
    {"MLUpdateContext", "model", "model", 'o', 0},
    {"MLUpdateContext", "event", "event", 'q', 0},
    {"MLUpdateContext", "metrics", "metrics", 'o', 0},
    {"MLUpdateContext", "parameters", "parameters", 'o', 0},
    {"MLTask", "taskIdentifier", "taskIdentifier", 'o', 0},
    {"MLTask", "state", "state", 'q', 0},
    {"MLTask", "error", "error", 'o', 0},
    {"MLComputePlanCost", "weight", "weight", 'd', 0},
    {"MLComputePlanDeviceUsage", "supportedComputeDevices", "supportedComputeDevices", 'o', 0},
    {"MLComputePlanDeviceUsage", "preferredComputeDevice", "preferredComputeDevice", 'o', 0},
    {"MLModelStructure", "neuralNetwork", "neuralNetwork", 'o', 0},
    {"MLModelStructure", "program", "program", 'o', 0},
    {"MLModelStructure", "pipeline", "pipeline", 'o', 0},
    {"MLModelStructureNeuralNetwork", "layers", "layers", 'o', 0},
    {"MLModelStructureNeuralNetworkLayer", "name", "name", 'o', 0},
    {"MLModelStructureNeuralNetworkLayer", "type", "type", 'o', 0},
    {"MLModelStructureNeuralNetworkLayer", "inputNames", "inputNames", 'o', 0},
    {"MLModelStructureNeuralNetworkLayer", "outputNames", "outputNames", 'o', 0},
    {"MLModelStructurePipeline", "subModelNames", "subModelNames", 'o', 0},
    {"MLModelStructurePipeline", "subModels", "subModels", 'o', 0},
    {"MLModelStructureProgram", "functions", "functions", 'o', 0},
    {"MLModelStructureProgramArgument", "bindings", "bindings", 'o', 0},
    {"MLModelStructureProgramBinding", "name", "name", 'o', 0},
    {"MLModelStructureProgramBinding", "value", "value", 'o', 0},
    {"MLModelStructureProgramBlock", "inputs", "inputs", 'o', 0},
    {"MLModelStructureProgramBlock", "outputNames", "outputNames", 'o', 0},
    {"MLModelStructureProgramBlock", "operations", "operations", 'o', 0},
    {"MLModelStructureProgramFunction", "inputs", "inputs", 'o', 0},
    {"MLModelStructureProgramFunction", "block", "block", 'o', 0},
    {"MLModelStructureProgramNamedValueType", "name", "name", 'o', 0},
    {"MLModelStructureProgramNamedValueType", "type", "type", 'o', 0},
    {"MLModelStructureProgramOperation", "operatorName", "operatorName", 'o', 0},
    {"MLModelStructureProgramOperation", "inputs", "inputs", 'o', 0},
    {"MLModelStructureProgramOperation", "outputs", "outputs", 'o', 0},
    {"MLModelStructureProgramOperation", "blocks", "blocks", 'o', 0},
};
#define M8_NPROPS (sizeof M8_PROPS / sizeof M8_PROPS[0])

static const m8_prop_t *m8_find(id s, SEL c) {
    if (!s) return 0;
    const char *sel = sel_getName(c);
    for (cx_class_t *w = object_getClass(s); w; w = w->super) {
        const char *wn = cx_class_name(w);
        if (!wn) continue;
        for (size_t i = 0; i < M8_NPROPS; i++)
            if (M8_PROPS[i].sel && !strcmp(M8_PROPS[i].sel, sel) && !strcmp(M8_PROPS[i].cls, wn)) return &M8_PROPS[i];
    }
    return 0;
}
static id m8_get(id o, const char *key) { return MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(key)); }
static void m8_put(id o, const char *key, id v) {
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(key));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(key));
}
static void m8_rkey(const char *key, const char *suf, char *out, size_t cap) { snprintf(out, cap, "%s_%s", key, suf); }

typedef struct { u64 loc, len; } m8_range_t;

static id g_obj(id s, SEL c) { const m8_prop_t *p = m8_find(s, c); return p ? m8_get(s, p->key) : 0; }
static long g_int(id s, SEL c) { id v = g_obj(s, c); return v ? MSG0(long, v, "longValue") : 0; }
static u32 g_ost(id s, SEL c) { id v = g_obj(s, c); return v ? (u32)MSG0(long long, v, "longLongValue") : 0; }
static double g_dbl(id s, SEL c) { id v = g_obj(s, c); return v ? MSG0(double, v, "doubleValue") : 0; }
static BOOL g_bool(id s, SEL c) { id v = g_obj(s, c); return v && MSG0(BOOL, v, "boolValue"); }
static m8_range_t g_range(id s, SEL c) {
    m8_range_t r = {0, 0};
    const m8_prop_t *p = m8_find(s, c);
    if (!p) return r;
    char k[96];
    m8_rkey(p->key, "loc", k, sizeof k);
    id v = m8_get(s, k);
    if (v) r.loc = (u64)MSG0(long long, v, "longLongValue");
    m8_rkey(p->key, "len", k, sizeof k);
    v = m8_get(s, k);
    if (v) r.len = (u64)MSG0(long long, v, "longLongValue");
    return r;
}
/* MLFeatureDescription: a restrição só aparece no getter do tipo da característica ("nil otherwise") */
static id g_constraint(id s, SEL c) {
    const m8_prop_t *p = m8_find(s, c);
    if (!p) return 0;
    id t = m8_get(s, "type");
    if (!t || MSG0(long, t, "longValue") != p->aux) return 0;
    return m8_get(s, p->key);
}

/* ---------------------------------------------------------------- NSSecureCoding */
static void m8_encode(id s, SEL c, id coder) {
    (void)c;
    for (cx_class_t *w = object_getClass(s); w; w = w->super) {
        const char *wn = cx_class_name(w);
        if (!wn) continue;
        for (size_t i = 0; i < M8_NPROPS; i++) {
            const m8_prop_t *p = &M8_PROPS[i];
            if (strcmp(p->cls, wn) || p->kind == 'C') continue;
            id v = m8_get(s, p->key);
            id k = cx_str(p->key);
            switch (p->kind) {
            case 'o': MSG(void, coder, "encodeObject:forKey:", v, k); break;
            case 'q': MSG(void, coder, "encodeInteger:forKey:", v ? MSG0(long, v, "longValue") : 0L, k); break;
            case 'I': MSG(void, coder, "encodeInt64:forKey:", v ? MSG0(long long, v, "longLongValue") : 0LL, k); break;
            case 'd': MSG(void, coder, "encodeDouble:forKey:", v ? MSG0(double, v, "doubleValue") : 0.0, k); break;
            case 'B': MSG(void, coder, "encodeBool:forKey:", (BOOL)(v && MSG0(BOOL, v, "boolValue")), k); break;
            case 'R': {
                char rk[96];
                static const char *const suf[2] = {"loc", "len"};
                for (int j = 0; j < 2; j++) {
                    m8_rkey(p->key, suf[j], rk, sizeof rk);
                    id rv = m8_get(s, rk);
                    MSG(void, coder, "encodeInteger:forKey:", rv ? MSG0(long, rv, "longValue") : 0L, cx_str(rk));
                }
                break;
            }
            }
        }
    }
}
static id m8_decode(id s, SEL c, id coder) {
    (void)c;
    if (!s || !coder) return s;
    for (cx_class_t *w = object_getClass(s); w; w = w->super) {
        const char *wn = cx_class_name(w);
        if (!wn) continue;
        for (size_t i = 0; i < M8_NPROPS; i++) {
            const m8_prop_t *p = &M8_PROPS[i];
            if (strcmp(p->cls, wn) || p->kind == 'C') continue;
            id k = cx_str(p->key);
            if (p->kind != 'R' && !MSG(BOOL, coder, "containsValueForKey:", k)) continue;
            switch (p->kind) {
            case 'o': m8_put(s, p->key, MSG(id, coder, "decodeObjectForKey:", k)); break;
            case 'q': m8_put(s, p->key, cx_num_i(MSG(long, coder, "decodeIntegerForKey:", k))); break;
            case 'I': m8_put(s, p->key, cx_num_i(MSG(long long, coder, "decodeInt64ForKey:", k))); break;
            case 'd': m8_put(s, p->key, cx_num_d(MSG(double, coder, "decodeDoubleForKey:", k))); break;
            case 'B': m8_put(s, p->key, cx_num_i(MSG(BOOL, coder, "decodeBoolForKey:", k) ? 1 : 0)); break;
            case 'R': {
                char rk[96];
                static const char *const suf[2] = {"loc", "len"};
                for (int j = 0; j < 2; j++) {
                    m8_rkey(p->key, suf[j], rk, sizeof rk);
                    id kk = cx_str(rk);
                    if (MSG(BOOL, coder, "containsValueForKey:", kk))
                        m8_put(s, rk, cx_num_i(MSG(long, coder, "decodeIntegerForKey:", kk)));
                }
                break;
            }
            }
        }
    }
    return s;
}
static BOOL m8_yes(id s, SEL c) { (void)s; (void)c; return YES; }

/* ---------------------------------------------------------------- textos (descriptions medidas no macOS) */
static const char *m8_desc_of(id o) {
    if (!o) return "(null)";
    id d = MSG0(id, o, "description");
    const char *s = d ? cx_cstr(d) : 0;
    return s ? s : "(null)";
}
static id m8_text(const char *s) { return objc_autorelease(cx_str(s)); }
static const char *m8_ftype_name(long t) {
    static const char *const n[] = {"Invalid", "Int64", "Double", "String", "Image", "MultiArray", "Dictionary",
                                    "Sequence", "State"};
    return t >= 0 && t <= 8 ? n[t] : "Invalid";
}
static const char *m8_dtype_name(long t) {
    switch (t) {
    case 0x10000 | 64: return "MLMultiArrayDataTypeDouble";
    case 0x10000 | 32: return "MLMultiArrayDataTypeFloat32";
    case 0x10000 | 16: return "MLMultiArrayDataTypeFloat16";
    case 0x20000 | 32: return "MLMultiArrayDataTypeInt32";
    case 0x20000 | 8: return "MLMultiArrayDataTypeInt8";
    default: return "MLMultiArrayDataTypeInvalid";
    }
}
static long m8_long(id s, const char *key) { id v = m8_get(s, key); return v ? MSG0(long, v, "longValue") : 0; }

static id d_image_size(id s, SEL c) {
    (void)c;
    char b[64];
    snprintf(b, sizeof b, "%ld x %ld", m8_long(s, "pixelsWide"), m8_long(s, "pixelsHigh"));
    return m8_text(b);
}
static id d_image_constraint(id s, SEL c) {
    (void)c;
    char b[96];
    u32 pf = (u32)m8_long(s, "pixelType");
    /* kCVPixelFormatType_OneComponent8 ('L008') e OneComponent16Half ('L00h') são as imagens em tons de cinza */
    int gray = pf == 0x4C303038u || pf == 0x4C303068u;
    snprintf(b, sizeof b, "%s, %ld x %ld", gray ? "Grayscale" : "Color", m8_long(s, "pixelsWide"), m8_long(s, "pixelsHigh"));
    return m8_text(b);
}
static id d_numeric(id s, SEL c) {
    (void)c;
    char b[512];
    snprintf(b, sizeof b, "\nminValue: %s\nmaxValue: %s", m8_desc_of(m8_get(s, "minNumber")), m8_desc_of(m8_get(s, "maxNumber")));
    return m8_text(b);
}
static id d_multiarray(id s, SEL c) {
    (void)c;
    char b[1024];
    long t = m8_long(s, "dataType");
    snprintf(b, sizeof b, "%s (%ld), %s", m8_dtype_name(t), t, m8_desc_of(m8_get(s, "shape")));
    return m8_text(b);
}
static id d_dictionary(id s, SEL c) {
    (void)c;
    /* o valor de um dicionário do CoreML é sempre Double; a chave é String ou Int64 */
    return m8_text(m8_long(s, "keyType") == 3 ? "String \xE2\x86\x92 Double" : "Int64 \xE2\x86\x92 Double");
}
static id d_param(id s, SEL c) {
    (void)c;
    char b[1024];
    snprintf(b, sizeof b, "\nparameterKey: %s\ndefaultValue: %s", m8_desc_of(m8_get(s, "key")),
             m8_desc_of(m8_get(s, "defaultValue")));
    return m8_text(b);
}
static const char *m8_vals_desc(id dict) {
    id v = dict ? MSG0(id, dict, "allValues") : MSG0(id, m8_cls("NSArray"), "array");
    return m8_desc_of(v);
}
static id d_model_desc(id s, SEL c) {
    (void)c;
    char *b = calloc(1, 8192);
    if (!b) return 0;
    char tmp[6][1024];
    snprintf(tmp[0], sizeof tmp[0], "%s", m8_vals_desc(m8_get(s, "inputDescriptionsByName")));
    snprintf(tmp[1], sizeof tmp[1], "%s", m8_vals_desc(m8_get(s, "outputDescriptionsByName")));
    snprintf(tmp[2], sizeof tmp[2], "%s", m8_vals_desc(m8_get(s, "stateDescriptionsByName")));
    snprintf(tmp[3], sizeof tmp[3], "%s", m8_vals_desc(m8_get(s, "trainingInputDescriptionsByName")));
    snprintf(tmp[4], sizeof tmp[4], "%s", m8_vals_desc(m8_get(s, "parameterDescriptionsByKey")));
    snprintf(tmp[5], sizeof tmp[5], "%s", m8_desc_of(m8_get(s, "classLabels")));
    id upd = m8_get(s, "isUpdatable");
    snprintf(b, 8192,
             "\nfunctionName: (null)\ninputs: %s\noutputs: %s\nstates: %s\npredictedFeatureName: %s\n"
             "predictedProbabilitiesName: %s\nclassLabels: %s\nupdatable: %s\ntrainingInputs: %s\nparameters: %s\n"
             "metadata: %s",
             tmp[0], tmp[1], tmp[2], m8_desc_of(m8_get(s, "predictedFeatureName")),
             m8_desc_of(m8_get(s, "predictedProbabilitiesName")), tmp[5],
             upd && MSG0(BOOL, upd, "boolValue") ? "YES" : "NO", tmp[3], tmp[4], m8_desc_of(m8_get(s, "metadata")));
    id r = m8_text(b);
    free(b);
    return r;
}
static id d_feature(id s, SEL c) {
    (void)c;
    char b[512];
    id n = m8_get(s, "name");
    snprintf(b, sizeof b, "%s : %s", n ? m8_desc_of(n) : "(null)", m8_ftype_name(m8_long(s, "type")));
    return m8_text(b);
}

/* ---------------------------------------------------------------- MLKey */
static id m8_key_new(cx_class_t *k, id name, id scope) {
    id o = MSG0(id, MSG0(id, (id)k, "alloc"), "init");
    if (!o) return 0;
    if (name) m8_put(o, "MLKeyName", MSG0(id, name, "copy"));
    if (scope) m8_put(o, "MLKeyScope", MSG0(id, scope, "copy"));
    return o;
}
static id k_name(id s, SEL c) { (void)c; return m8_get(s, "MLKeyName"); }
static id k_scope(id s, SEL c) { (void)c; return m8_get(s, "MLKeyScope"); }
static id k_desc(id s, SEL c) {
    (void)c;
    id n = m8_get(s, "MLKeyName"), sc = m8_get(s, "MLKeyScope");
    if (!sc) return n ? n : m8_text("(null)");
    char b[512];
    snprintf(b, sizeof b, "%s.%s", m8_desc_of(sc), n ? m8_desc_of(n) : "(null)");
    return m8_text(b);
}
static BOOL m8_obj_eq(id a, id b) { return a == b || (a && b && MSG(BOOL, a, "isEqual:", b)); }
static BOOL k_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !cx_is_subclass(object_getClass(o), &MLKey_c)) return NO;
    return m8_obj_eq(m8_get(s, "MLKeyName"), m8_get(o, "MLKeyName")) &&
           m8_obj_eq(m8_get(s, "MLKeyScope"), m8_get(o, "MLKeyScope"));
}
static u64 k_hash(id s, SEL c) {
    (void)c;
    id n = m8_get(s, "MLKeyName"), sc = m8_get(s, "MLKeyScope");
    u64 h = n ? MSG0(u64, n, "hash") : 0;
    if (sc) h = h * 31u + MSG0(u64, sc, "hash");
    return h;
}
static id k_copy(id s, SEL c) { (void)c; return m8_key_new(object_getClass(s), m8_get(s, "MLKeyName"), m8_get(s, "MLKeyScope")); }
static id k_copyz(id s, SEL c, void *z) { (void)z; return k_copy(s, c); }
static void k_encode(id s, SEL c, id coder) {
    (void)c;
    MSG(void, coder, "encodeObject:forKey:", m8_get(s, "MLKeyName"), cx_str("MLKeyName"));
    MSG(void, coder, "encodeObject:forKey:", m8_get(s, "MLKeyScope"), cx_str("MLKeyScope"));
}
static id k_decode(id s, SEL c, id coder) {
    (void)c;
    if (!s || !coder) return s;
    m8_put(s, "MLKeyName", MSG(id, coder, "decodeObjectForKey:", cx_str("MLKeyName")));
    m8_put(s, "MLKeyScope", MSG(id, coder, "decodeObjectForKey:", cx_str("MLKeyScope")));
    return s;
}
/* +[MLParameterKey learningRate] etc.: o nome da chave é o da propriedade; cada acesso cria uma chave nova */
static id k_class_key(id k, SEL c) {
    id o = m8_key_new((cx_class_t *)k, cx_str(sel_getName(c)), 0);
    return o ? objc_autorelease(o) : 0;
}
static id k_scoped(id s, SEL c, id scope) {
    (void)c;
    id o = m8_key_new(&MLKey_c, m8_get(s, "MLKeyName"), scope);
    return o ? objc_autorelease(o) : 0;
}

/* ---------------------------------------------------------------- MLSequence */
static id m8_seq(cx_class_t *k, long type, id values) {
    id o = MSG0(id, MSG0(id, (id)k, "alloc"), "init");
    if (!o) return 0;
    m8_put(o, "type", cx_num_i(type));
    id v = values ? MSG0(id, values, "copy") : MSG0(id, m8_cls("NSArray"), "array");
    m8_put(o, "values", v);
    return objc_autorelease(o);
}
static id q_empty(id k, SEL c, long type) { (void)c; return m8_seq((cx_class_t *)k, type, 0); }
static id q_strings(id k, SEL c, id a) { (void)c; return m8_seq((cx_class_t *)k, 3 /* String */, a); }
static id q_ints(id k, SEL c, id a) { (void)c; return m8_seq((cx_class_t *)k, 1 /* Int64 */, a); }
static long q_type(id s, SEL c) { (void)c; return m8_long(s, "type"); }
static id q_values_of(id s, long want) {
    id v = m8_get(s, "values");
    if (m8_long(s, "type") == want && v) return v;
    return MSG0(id, m8_cls("NSArray"), "array");
}
static id q_string_values(id s, SEL c) { (void)c; return q_values_of(s, 3); }
static id q_int_values(id s, SEL c) { (void)c; return q_values_of(s, 1); }
static void q_encode(id s, SEL c, id coder) {
    (void)c;
    MSG(void, coder, "encodeInteger:forKey:", m8_long(s, "type"), cx_str("type"));
    MSG(void, coder, "encodeObject:forKey:", m8_get(s, "values"), cx_str("values"));
}
static id q_decode(id s, SEL c, id coder) {
    (void)c;
    if (!s || !coder) return s;
    m8_put(s, "type", cx_num_i(MSG(long, coder, "decodeIntegerForKey:", cx_str("type"))));
    m8_put(s, "values", MSG(id, coder, "decodeObjectForKey:", cx_str("values")));
    return s;
}

/* ---------------------------------------------------------------- MLTask / MLUpdateTask */
enum { TASK_SUSPENDED = 1, TASK_RUNNING = 2, TASK_CANCELLING = 3, TASK_COMPLETED = 4, TASK_FAILED = 5 };
static id t_init(id s, SEL c) {
    (void)c;
    if (!s) return 0;
    id u = MSG0(id, MSG0(id, m8_cls("NSUUID"), "alloc"), "init");
    if (u) {
        m8_put(s, "taskIdentifier", MSG0(id, u, "UUIDString"));
        objc_release(u);
    }
    m8_put(s, "state", cx_num_i(TASK_SUSPENDED));
    return s;
}
static void t_resume(id s, SEL c) {
    (void)c;
    if (m8_long(s, "state") == TASK_SUSPENDED) m8_put(s, "state", cx_num_i(TASK_RUNNING));
}
static void t_cancel(id s, SEL c) {
    (void)c;
    long st = m8_long(s, "state");
    if (st != TASK_SUSPENDED && st != TASK_RUNNING) return;
    /* não há trabalho em andamento para esperar: a tarefa passa por "cancelando" e termina */
    m8_put(s, "state", cx_num_i(TASK_CANCELLING));
    m8_put(s, "state", cx_num_i(TASK_COMPLETED));
}
static void t_resume_params(id s, SEL c, id params) {
    (void)c;
    if (params) m8_put(s, "parameters", MSG0(id, params, "copy"));
    t_resume(s, 0);
}

static id m8_err(long code, const char *msg, id underlying) {
    id info = MSG0(id, m8_cls("NSMutableDictionary"), "dictionary");
    MSG(void, info, "setObject:forKey:", cx_str(msg), cx_str("NSLocalizedDescription"));
    if (underlying) MSG(void, info, "setObject:forKey:", underlying, cx_str("NSUnderlyingError"));
    return MSG(id, m8_cls("NSError"), "errorWithDomain:code:userInfo:", cx_str("com.apple.CoreML"), code, info);
}
static const char *m8_url_path(id url) {
    id ps = url ? MSG0(id, url, "path") : 0;
    return ps ? cx_cstr(ps) : 0;
}
/* fábricas de MLUpdateTask: o treino precisa do modelo compilado e atualizável */
static id u_factory(id url, id *err) {
    const char *path = m8_url_path(url);
    id e;
    if (!path || !path[0] || access(path, 0) != 0) {
        id ui = MSG0(id, m8_cls("NSMutableDictionary"), "dictionary");
        if (url) MSG(void, ui, "setObject:forKey:", url, cx_str("NSURL"));
        if (path) MSG(void, ui, "setObject:forKey:", cx_str(path), cx_str("NSFilePath"));
        id posix = MSG(id, m8_cls("NSError"), "errorWithDomain:code:userInfo:", cx_str("NSPOSIXErrorDomain"), 2L, (id)0);
        if (posix) MSG(void, ui, "setObject:forKey:", posix, cx_str("NSUnderlyingError"));
        id fe = MSG(id, m8_cls("NSError"), "errorWithDomain:code:userInfo:", cx_str("NSCocoaErrorDomain"),
                    260L /* NSFileReadNoSuchFileError */, ui);
        e = m8_err(0, "Invalid URL for .mlmodel.", fe);
    } else {
        e = m8_err(0, "sem compilador de modelos do CoreML para treinar o modelo", 0);
    }
    if (err) *err = e;
    return 0;
}
static id u_f4(id k, SEL c, id url, id data, id cfg, void *h, id *err) { (void)k; (void)c; (void)data; (void)cfg; (void)h; return u_factory(url, err); }
static id u_f3(id k, SEL c, id url, id data, void *h, id *err) { (void)k; (void)c; (void)data; (void)h; return u_factory(url, err); }

/* ---------------------------------------------------------------- MLUpdateProgressHandlers */
typedef struct { cx_class_t *isa; long events; void *progress, *completion; } m8_handlers_t;
static id h_init(id s, SEL c, long events, void *progress, void *completion) {
    (void)c;
    if (!s) return 0;
    m8_handlers_t *h = (m8_handlers_t *)s;
    h->events = events;
    h->progress = progress ? _Block_copy(progress) : 0;
    h->completion = completion ? _Block_copy(completion) : 0;
    return s;
}
static void h_dealloc(id s, SEL c) {
    m8_handlers_t *h = (m8_handlers_t *)s;
    if (h->progress) _Block_release(h->progress);
    if (h->completion) _Block_release(h->completion);
    h->progress = h->completion = 0;
    void (*sup)(id, SEL) = (void (*)(id, SEL))cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) sup(s, c);
}
static id h_desc(id s, SEL c) {
    (void)c;
    m8_handlers_t *h = (m8_handlers_t *)s;
    id names = MSG0(id, m8_cls("NSMutableArray"), "array");
    static const char *const ev[3] = {"Training Begin", "Epoch End", "Mini Batch End"};
    for (int i = 0; i < 3; i++)
        if (h->events & (1L << i)) MSG(void, names, "addObject:", cx_str(ev[i]));
    char b[512];
    snprintf(b, sizeof b, "\ninterestedEvents: %s\nprogressHandler: %s\ncompletionHandler: %s", m8_desc_of(names),
             h->progress ? "Supplied" : "Not Supplied", h->completion ? "Supplied" : "Not Supplied");
    return m8_text(b);
}

/* ---------------------------------------------------------------- MLState */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id); } m8_blk1_t;
static void s_get_array(id s, SEL c, id name, void *handler) {
    (void)c;
    id states = m8_get(s, "states");
    id buf = states && name ? MSG(id, states, "objectForKey:", name) : 0;
    /* só o estado que o modelo declara tem buffer; um nome desconhecido não chama o bloco */
    if (buf && handler) ((m8_blk1_t *)handler)->invoke(handler, buf);
}

/* ---------------------------------------------------------------- MLModelStructure */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id, id); } m8_blk2_t;
typedef struct { m8_blk2_t *blk; id err; } m8_job_t;
static void m8_fire(void *ctx) {
    m8_job_t *j = ctx;
    if (j->blk && j->blk->invoke) j->blk->invoke(j->blk, (id)0, j->err);
    if (j->blk) _Block_release(j->blk);
    if (j->err) objc_release(j->err);
    free(j);
}
static void m8_fail_async(void *handler, id err) {
    if (!handler) return;
    m8_job_t *j = calloc(1, sizeof *j);
    if (!j) return;
    j->blk = (m8_blk2_t *)_Block_copy(handler);
    j->err = err ? objc_retain(err) : 0;
    dispatch_async_f(dispatch_get_global_queue(0, 0), j, m8_fire);
}
static void ms_load_url(id k, SEL c, id url, void *handler) {
    (void)k; (void)c;
    const char *path = m8_url_path(url);
    if (!path || !path[0] || access(path, 0) != 0) {
        char b[1200];
        id abs = url ? MSG0(id, url, "absoluteString") : 0;
        snprintf(b, sizeof b, "The model is not found at URL: %s", abs ? m8_desc_of(abs) : "(null)");
        m8_fail_async(handler, m8_err(0, b, 0));
        return;
    }
    m8_fail_async(handler, m8_err(0, "sem leitor do formato de modelo do CoreML para montar a estrutura", 0));
}
static void ms_load_asset(id k, SEL c, id asset, void *handler) {
    (void)k; (void)c;
    m8_fail_async(handler, m8_err(asset ? 0 : 3 /* MLModelErrorIO */,
                                  asset ? "sem leitor do formato de modelo do CoreML para montar a estrutura"
                                        : "MLModelAsset ausente", 0));
}

/* ---------------------------------------------------------------- registro */
static void m8_getters(cx_class_t *k, const char *name) {
    for (size_t i = 0; i < M8_NPROPS; i++) {
        const m8_prop_t *p = &M8_PROPS[i];
        if (!p->sel || strcmp(p->cls, name)) continue;
        void *imp = 0;
        switch (p->kind) {
        case 'o': imp = (void *)g_obj; break;
        case 'q': imp = (void *)g_int; break;
        case 'I': imp = (void *)g_ost; break;
        case 'd': imp = (void *)g_dbl; break;
        case 'B': imp = (void *)g_bool; break;
        case 'R': imp = (void *)g_range; break;
        case 'C': imp = (void *)g_constraint; break;
        }
        if (imp) cx_add_method(k, p->sel, imp);
    }
}
static void m8_secure(cx_class_t *k) {
    cx_add_method(k, "encodeWithCoder:", (void *)m8_encode);
    cx_add_method(k, "initWithCoder:", (void *)m8_decode);
    cx_add_cmethod(k, "supportsSecureCoding", (void *)m8_yes);
    void *p = objc_getProtocol("NSSecureCoding");
    if (p) class_addProtocol(k, p);
}
static cx_class_t *m8_define(cx_class_t *c, cx_class_t *m, const char *name, cx_class_t *super, u32 extra) {
    cx_define_class(c, m, name, super, extra);
    m8_getters(c, name);
    return c;
}

void cx_coreml_onda8_init(void) {
    if (cx_class_named("MLKey")) return;
    cx_class_t *obj = cx_class_named("NSObject");

    /* chaves */
    m8_define(&MLKey_c, &MLKey_m, "MLKey", obj, 0);
    cx_add_method(&MLKey_c, "name", (void *)k_name);
    cx_add_method(&MLKey_c, "scope", (void *)k_scope);
    cx_add_method(&MLKey_c, "description", (void *)k_desc);
    cx_add_method(&MLKey_c, "isEqual:", (void *)k_equal);
    cx_add_method(&MLKey_c, "hash", (void *)k_hash);
    cx_add_method(&MLKey_c, "copy", (void *)k_copy);
    cx_add_method(&MLKey_c, "copyWithZone:", (void *)k_copyz);
    cx_add_method(&MLKey_c, "encodeWithCoder:", (void *)k_encode);
    cx_add_method(&MLKey_c, "initWithCoder:", (void *)k_decode);
    cx_add_cmethod(&MLKey_c, "supportsSecureCoding", (void *)m8_yes);
    {
        void *p = objc_getProtocol("NSSecureCoding");
        if (p) class_addProtocol(&MLKey_c, p);
        p = objc_getProtocol("NSCopying");
        if (p) class_addProtocol(&MLKey_c, p);
    }
    m8_define(&MLMetricKey_c, &MLMetricKey_m, "MLMetricKey", &MLKey_c, 0);
    m8_define(&MLParameterKey_c, &MLParameterKey_m, "MLParameterKey", &MLKey_c, 0);
    static const char *const metric[] = {"lossValue", "epochIndex", "miniBatchIndex"};
    for (size_t i = 0; i < sizeof metric / sizeof metric[0]; i++) cx_add_cmethod(&MLMetricKey_c, metric[i], (void *)k_class_key);
    static const char *const param[] = {"learningRate", "momentum", "miniBatchSize", "beta1", "beta2", "eps", "epochs",
                                        "shuffle", "seed", "numberOfNeighbors", "linkedModelFileName",
                                        "linkedModelSearchPath", "weights", "biases"};
    for (size_t i = 0; i < sizeof param / sizeof param[0]; i++) cx_add_cmethod(&MLParameterKey_c, param[i], (void *)k_class_key);
    cx_add_method(&MLParameterKey_c, "scopedTo:", (void *)k_scoped);

    /* restrições e descrições */
    struct { cx_class_t *c, *m; const char *n; void *desc; } dados[] = {
        {&MLImageSize_c, &MLImageSize_m, "MLImageSize", (void *)d_image_size},
        {&MLImageSizeConstraint_c, &MLImageSizeConstraint_m, "MLImageSizeConstraint", 0},
        {&MLImageConstraint_c, &MLImageConstraint_m, "MLImageConstraint", (void *)d_image_constraint},
        {&MLNumericConstraint_c, &MLNumericConstraint_m, "MLNumericConstraint", (void *)d_numeric},
        {&MLMultiArrayShapeConstraint_c, &MLMultiArrayShapeConstraint_m, "MLMultiArrayShapeConstraint", 0},
        {&MLMultiArrayConstraint_c, &MLMultiArrayConstraint_m, "MLMultiArrayConstraint", (void *)d_multiarray},
        {&MLDictionaryConstraint_c, &MLDictionaryConstraint_m, "MLDictionaryConstraint", (void *)d_dictionary},
        {&MLSequenceConstraint_c, &MLSequenceConstraint_m, "MLSequenceConstraint", 0},
        {&MLStateConstraint_c, &MLStateConstraint_m, "MLStateConstraint", (void *)d_multiarray},
        {&MLParameterDescription_c, &MLParameterDescription_m, "MLParameterDescription", (void *)d_param},
        {&MLModelDescription_c, &MLModelDescription_m, "MLModelDescription", (void *)d_model_desc},
    };
    for (size_t i = 0; i < sizeof dados / sizeof dados[0]; i++) {
        m8_define(dados[i].c, dados[i].m, dados[i].n, obj, 0);
        m8_secure(dados[i].c);
        if (dados[i].desc) cx_add_method(dados[i].c, "description", dados[i].desc);
    }

    /* MLSequence */
    m8_define(&MLSequence_c, &MLSequence_m, "MLSequence", obj, 0);
    cx_add_cmethod(&MLSequence_c, "emptySequenceWithType:", (void *)q_empty);
    cx_add_cmethod(&MLSequence_c, "sequenceWithStringArray:", (void *)q_strings);
    cx_add_cmethod(&MLSequence_c, "sequenceWithInt64Array:", (void *)q_ints);
    cx_add_method(&MLSequence_c, "type", (void *)q_type);
    cx_add_method(&MLSequence_c, "stringValues", (void *)q_string_values);
    cx_add_method(&MLSequence_c, "int64Values", (void *)q_int_values);
    cx_add_method(&MLSequence_c, "encodeWithCoder:", (void *)q_encode);
    cx_add_method(&MLSequence_c, "initWithCoder:", (void *)q_decode);
    cx_add_cmethod(&MLSequence_c, "supportsSecureCoding", (void *)m8_yes);
    {
        void *p = objc_getProtocol("NSSecureCoding");
        if (p) class_addProtocol(&MLSequence_c, p);
    }

    /* treino */
    m8_define(&MLTask_c, &MLTask_m, "MLTask", obj, 0);
    cx_add_method(&MLTask_c, "init", (void *)t_init);
    cx_add_method(&MLTask_c, "resume", (void *)t_resume);
    cx_add_method(&MLTask_c, "cancel", (void *)t_cancel);
    m8_define(&MLUpdateTask_c, &MLUpdateTask_m, "MLUpdateTask", &MLTask_c, 0);
    cx_add_method(&MLUpdateTask_c, "resumeWithParameters:", (void *)t_resume_params);
    cx_add_cmethod(&MLUpdateTask_c, "updateTaskForModelAtURL:trainingData:configuration:completionHandler:error:", (void *)u_f4);
    cx_add_cmethod(&MLUpdateTask_c, "updateTaskForModelAtURL:trainingData:completionHandler:error:", (void *)u_f3);
    cx_add_cmethod(&MLUpdateTask_c, "updateTaskForModelAtURL:trainingData:configuration:progressHandlers:error:", (void *)u_f4);
    cx_add_cmethod(&MLUpdateTask_c, "updateTaskForModelAtURL:trainingData:progressHandlers:error:", (void *)u_f3);
    m8_define(&MLUpdateContext_c, &MLUpdateContext_m, "MLUpdateContext", obj, 0);
    m8_define(&MLUpdateProgressHandlers_c, &MLUpdateProgressHandlers_m, "MLUpdateProgressHandlers", obj,
              (u32)(sizeof(m8_handlers_t) - sizeof(cx_class_t *)));
    cx_add_method(&MLUpdateProgressHandlers_c, "initForEvents:progressHandler:completionHandler:", (void *)h_init);
    cx_add_method(&MLUpdateProgressHandlers_c, "dealloc", (void *)h_dealloc);
    cx_add_method(&MLUpdateProgressHandlers_c, "description", (void *)h_desc);

    /* estado e plano de cálculo */
    m8_define(&MLState_c, &MLState_m, "MLState", obj, 0);
    cx_add_method(&MLState_c, "getMultiArrayForStateNamed:handler:", (void *)s_get_array);
    m8_define(&MLComputePlanCost_c, &MLComputePlanCost_m, "MLComputePlanCost", obj, 0);
    m8_define(&MLComputePlanDeviceUsage_c, &MLComputePlanDeviceUsage_m, "MLComputePlanDeviceUsage", obj, 0);

    /* estrutura do modelo */
    m8_define(&MLModelStructure_c, &MLModelStructure_m, "MLModelStructure", obj, 0);
    cx_add_cmethod(&MLModelStructure_c, "loadContentsOfURL:completionHandler:", (void *)ms_load_url);
    cx_add_cmethod(&MLModelStructure_c, "loadModelAsset:completionHandler:", (void *)ms_load_asset);
    struct { cx_class_t *c, *m; const char *n; } arv[] = {
        {&MLModelStructureNeuralNetwork_c, &MLModelStructureNeuralNetwork_m, "MLModelStructureNeuralNetwork"},
        {&MLModelStructureNeuralNetworkLayer_c, &MLModelStructureNeuralNetworkLayer_m, "MLModelStructureNeuralNetworkLayer"},
        {&MLModelStructurePipeline_c, &MLModelStructurePipeline_m, "MLModelStructurePipeline"},
        {&MLModelStructureProgram_c, &MLModelStructureProgram_m, "MLModelStructureProgram"},
        {&MLModelStructureProgramArgument_c, &MLModelStructureProgramArgument_m, "MLModelStructureProgramArgument"},
        {&MLModelStructureProgramBinding_c, &MLModelStructureProgramBinding_m, "MLModelStructureProgramBinding"},
        {&MLModelStructureProgramBlock_c, &MLModelStructureProgramBlock_m, "MLModelStructureProgramBlock"},
        {&MLModelStructureProgramFunction_c, &MLModelStructureProgramFunction_m, "MLModelStructureProgramFunction"},
        {&MLModelStructureProgramNamedValueType_c, &MLModelStructureProgramNamedValueType_m, "MLModelStructureProgramNamedValueType"},
        {&MLModelStructureProgramOperation_c, &MLModelStructureProgramOperation_m, "MLModelStructureProgramOperation"},
        {&MLModelStructureProgramValue_c, &MLModelStructureProgramValue_m, "MLModelStructureProgramValue"},
        {&MLModelStructureProgramValueType_c, &MLModelStructureProgramValueType_m, "MLModelStructureProgramValueType"},
    };
    for (size_t i = 0; i < sizeof arv / sizeof arv[0]; i++) m8_define(arv[i].c, arv[i].m, arv[i].n, obj, 0);

    /* MLFeatureDescription (classe vazia do classes_corpus.c): propriedades, restrições por tipo e codificação */
    cx_class_t *fd = cx_class_named("MLFeatureDescription");
    if (fd && !cx_responds(fd, sel_registerName("isOptional"))) {
        m8_getters(fd, "MLFeatureDescription");
        m8_secure(fd);
        cx_add_method(fd, "description", (void *)d_feature);
    }
}
