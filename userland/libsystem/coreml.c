/* mOS libSystem — CoreML.
 *
 * O mOS não tem runtime de modelos (compilador de .mlmodel, ANE, GPU do CoreML). MLFeatureValue, MLMultiArray e
 * MLModel existem como classes vazias (as classes de frameworks ausentes do libSystem). Aqui fica o que tem
 * comportamento sem o runtime:
 *
 * MLDictionaryFeatureProvider: initWithDictionary:error:, featureValueForName:, featureNames, dictionary e
 * objectForKeyedSubscript:. A chave tem de ser string. O valor é o objeto que o chamador colocou (em geral um
 * MLFeatureValue). Dicionário nulo ou chave que não é string devolve nil e um NSError.
 *
 * Dispositivos de cálculo (MLCPUComputeDevice, MLGPUComputeDevice, MLNeuralEngineComputeDevice): MLAllComputeDevices()
 * e +[MLModel availableComputeDevices] devolvem só a CPU, porque é só nela que um modelo poderia rodar aqui. A GPU
 * (metalDevice) e o Neural Engine (totalCoreCount) existem como classes, para isKindOfClass: e para o app que monta
 * a lista ele mesmo; +init e +new não estão disponíveis, como no macOS.
 *
 * MLOptimizationHints: reshapeFrequency (padrão MLReshapeFrequencyHintFrequent) e specializationStrategy (padrão
 * MLSpecializationStrategyDefault), com copy/isEqual:/hash. MLModelConfiguration ganha optimizationHints (cópia).
 *
 * MLComputePlan: +loadContentsOfURL:configuration:completionHandler: e +loadModelAsset:configuration:completionHandler:
 * chamam o bloco numa fila global com (nil, NSError): sem caminho/arquivo é MLModelErrorIO, com arquivo é
 * MLModelErrorGeneric (não há compilador de modelos para montar o plano). Os métodos de instância devolvem nil.
 */
#include "foundation.h"
#include "libc.h"
#include "coreml_dict.inc"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void _Block_release(const void *b);

/* chaves do MLModelDescription.metadata (MLModelCreatorDefinedKey fica no corpus2.c) */
extern cx_class_t NSConstantString_c __asm__("__CFConstantStringClassReference");
#define ML_KS(sym) static nsstr_t sym##_o = {&NSConstantString_c, 0, (char *)#sym, sizeof(#sym) - 1}; id sym = (id)&sym##_o;
ML_KS(MLModelDescriptionKey) ML_KS(MLModelAuthorKey) ML_KS(MLModelLicenseKey) ML_KS(MLModelVersionStringKey)
void *dispatch_get_global_queue(long prio, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *calloc(size_t n, size_t s);
void free(void *p);

cx_class_t MLDictionaryFeatureProvider_c __asm__("OBJC_CLASS_$_MLDictionaryFeatureProvider");
cx_class_t MLDictionaryFeatureProvider_m __asm__("OBJC_METACLASS_$_MLDictionaryFeatureProvider");

typedef struct {
    cx_class_t *isa;
    ml_map map;
} ml_fp_t;

/* NSError do domínio com.apple.CoreML (MLModelErrorDomain); code = MLModelError */
static id ml_err_code(const char *msg, i64 code) {
    id info = cx_alloc_instance(cx_class_named("NSMutableDictionary"));
    id desc = cx_str(msg ? msg : "MLDictionaryFeatureProvider");
    id key = cx_str("NSLocalizedDescription");
    if (info && desc && key) MSG(void, info, "setObject:forKey:", desc, key);
    id err = MSG(id, (id)cx_class_named("NSError"), "errorWithDomain:code:userInfo:",
                 cx_str("com.apple.CoreML"), code, info);
    if (desc) objc_release(desc);
    if (key) objc_release(key);
    if (info) objc_release(info);
    return err;
}
static id ml_err(const char *msg) { return ml_err_code(msg, 0); }

static void ml_drop(ml_fp_t *o) {
    for (int i = 0; i < o->map.n; i++)
        if (o->map.e[i].value) objc_release((id)o->map.e[i].value);
    ml_free(&o->map);
}

static id ml_init(id self, SEL c, id dict, id *err) {
    (void)c;
    ml_fp_t *o = (ml_fp_t *)self;
    if (err) *err = 0;
    if (!self) return 0;
    if (!dict) {
        if (err) *err = ml_err("dicionário ausente");
        objc_release(self);
        return 0;
    }
    id keys = MSG0(id, dict, "allKeys");
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        if (!k || !cx_is_str(k)) {
            if (err) *err = ml_err("chave que não é string");
            ml_drop(o);
            if (keys) objc_release(keys);
            objc_release(self);
            return 0;
        }
        id v = MSG(id, dict, "objectForKey:", k);
        if (!v) continue;
        objc_retain(v);
        void *prev = 0;
        if (ml_put(&o->map, cx_cstr(k), v, &prev) != 0) {
            objc_release(v);
            if (err) *err = ml_err("sem memória");
            ml_drop(o);
            if (keys) objc_release(keys);
            objc_release(self);
            return 0;
        }
        if (prev) objc_release((id)prev);
    }
    if (keys) objc_release(keys);
    return self;
}

static id ml_feature(id self, SEL c, id name) {
    (void)c;
    if (!name || !cx_is_str(name)) return 0;
    return (id)ml_get(&((ml_fp_t *)self)->map, cx_cstr(name));
}

static id ml_names(id self, SEL c) {
    (void)c;
    ml_fp_t *o = (ml_fp_t *)self;
    id arr = cx_alloc_instance(cx_class_named("NSMutableArray"));
    for (int i = 0; i < o->map.n; i++) {
        id s = cx_str(o->map.e[i].name);
        if (s && arr) MSG(void, arr, "addObject:", s);
        if (s) objc_release(s);
    }
    id set = MSG(id, (id)cx_class_named("NSSet"), "setWithArray:", arr);
    if (arr) objc_release(arr);
    return set;
}

static id ml_dictionary(id self, SEL c) {
    (void)c;
    ml_fp_t *o = (ml_fp_t *)self;
    id d = cx_alloc_instance(cx_class_named("NSMutableDictionary"));
    for (int i = 0; i < o->map.n; i++) {
        if (!o->map.e[i].value) continue;
        id k = cx_str(o->map.e[i].name);
        if (k && d) MSG(void, d, "setObject:forKey:", (id)o->map.e[i].value, k);
        if (k) objc_release(k);
    }
    return objc_autorelease(d);
}

static u64 ml_count(id self, SEL c) {
    (void)c;
    return (u64)((ml_fp_t *)self)->map.n;
}

static void ml_dealloc(id self, SEL c) {
    ml_drop((ml_fp_t *)self);
    void (*sup)(id, SEL) = (void (*)(id, SEL))cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) sup(self, c);
}

/* ================================================================ dispositivos de cálculo */
cx_class_t MLCPUComputeDevice_c __asm__("OBJC_CLASS_$_MLCPUComputeDevice");
cx_class_t MLCPUComputeDevice_m __asm__("OBJC_METACLASS_$_MLCPUComputeDevice");
cx_class_t MLGPUComputeDevice_c __asm__("OBJC_CLASS_$_MLGPUComputeDevice");
cx_class_t MLGPUComputeDevice_m __asm__("OBJC_METACLASS_$_MLGPUComputeDevice");
cx_class_t MLNeuralEngineComputeDevice_c __asm__("OBJC_CLASS_$_MLNeuralEngineComputeDevice");
cx_class_t MLNeuralEngineComputeDevice_m __asm__("OBJC_METACLASS_$_MLNeuralEngineComputeDevice");
cx_class_t MLOptimizationHints_c __asm__("OBJC_CLASS_$_MLOptimizationHints");
cx_class_t MLOptimizationHints_m __asm__("OBJC_METACLASS_$_MLOptimizationHints");
cx_class_t MLComputePlan_c __asm__("OBJC_CLASS_$_MLComputePlan");
cx_class_t MLComputePlan_m __asm__("OBJC_METACLASS_$_MLComputePlan");

typedef struct { cx_class_t *isa; id metal; } ml_gpu_t;
typedef struct { cx_class_t *isa; i64 cores; } ml_ane_t;
typedef struct { cx_class_t *isa; i64 reshape, strategy; } ml_hints_t;

static id ml_unavailable(id self, SEL c) {
    (void)c;
    /* init/new NS_UNAVAILABLE: a instância só sai de MLAllComputeDevices() */
    if (self && (cx_class_t *)self != &MLCPUComputeDevice_c && (cx_class_t *)self != &MLGPUComputeDevice_c &&
        (cx_class_t *)self != &MLNeuralEngineComputeDevice_c && (cx_class_t *)self != &MLComputePlan_c)
        objc_release(self);
    return 0;
}

static id ml_cpu_device(void) {
    static id cpu;
    if (!cpu) cpu = cx_alloc_instance(&MLCPUComputeDevice_c);   /* um só, como o objeto do sistema */
    return cpu;
}

id MLAllComputeDevices(void) {
    id arr = cx_alloc_instance(cx_class_named("NSMutableArray"));
    id cpu = ml_cpu_device();
    if (arr && cpu) MSG(void, arr, "addObject:", cpu);
    return objc_autorelease(arr);
}
static id ml_available_devices(id cls, SEL c) { (void)cls; (void)c; return MLAllComputeDevices(); }

static id ml_dev_desc(id self, SEL c) {
    (void)c;
    cx_class_t *k = object_getClass(self);
    if (k == &MLGPUComputeDevice_c) return objc_autorelease(cx_str("MLGPUComputeDevice"));
    if (k == &MLNeuralEngineComputeDevice_c) return objc_autorelease(cx_str("MLNeuralEngineComputeDevice"));
    return objc_autorelease(cx_str("MLCPUComputeDevice"));
}
static id ml_gpu_metal(id self, SEL c) { (void)c; return ((ml_gpu_t *)self)->metal; }
static i64 ml_ane_cores(id self, SEL c) { (void)c; return ((ml_ane_t *)self)->cores; }
static void ml_gpu_dealloc(id self, SEL c) {
    ml_gpu_t *g = (ml_gpu_t *)self;
    if (g->metal) objc_release(g->metal);
    g->metal = 0;
    void (*sup)(id, SEL) = (void (*)(id, SEL))cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) sup(self, c);
}

/* ================================================================ MLOptimizationHints */
static id ml_hints_init(id self, SEL c) {
    (void)c;
    if (!self) return 0;
    ml_hints_t *h = (ml_hints_t *)self;
    h->reshape = 0;    /* MLReshapeFrequencyHintFrequent */
    h->strategy = 0;   /* MLSpecializationStrategyDefault */
    return self;
}
static i64 ml_hints_reshape(id self, SEL c) { (void)c; return ((ml_hints_t *)self)->reshape; }
static void ml_hints_set_reshape(id self, SEL c, i64 v) { (void)c; ((ml_hints_t *)self)->reshape = v; }
static i64 ml_hints_strategy(id self, SEL c) { (void)c; return ((ml_hints_t *)self)->strategy; }
static void ml_hints_set_strategy(id self, SEL c, i64 v) { (void)c; ((ml_hints_t *)self)->strategy = v; }
static id ml_hints_copy(id self, SEL c) {
    (void)c;
    ml_hints_t *n = (ml_hints_t *)cx_alloc_instance(object_getClass(self));
    if (!n) return 0;
    n->reshape = ((ml_hints_t *)self)->reshape;
    n->strategy = ((ml_hints_t *)self)->strategy;
    return (id)n;
}
static id ml_hints_copyz(id self, SEL c, void *zone) { (void)zone; return ml_hints_copy(self, c); }
static BOOL ml_hints_equal(id self, SEL c, id o) {
    (void)c;
    if (self == o) return YES;
    if (!o || !cx_is_subclass(object_getClass(o), &MLOptimizationHints_c)) return NO;
    ml_hints_t *a = (ml_hints_t *)self, *b = (ml_hints_t *)o;
    return a->reshape == b->reshape && a->strategy == b->strategy;
}
static u64 ml_hints_hash(id self, SEL c) {
    (void)c;
    ml_hints_t *h = (ml_hints_t *)self;
    return (u64)h->reshape * 31u + (u64)h->strategy;
}
static BOOL ml_yes(id self, SEL c) { (void)self; (void)c; return YES; }

/* MLModelConfiguration.optimizationHints: guardado como objeto associado (cópia, padrão = dicas novas) */
void objc_setAssociatedObject(id o, const void *k, id v, u64 policy);
id objc_getAssociatedObject(id o, const void *k);
static char ml_hints_key;
static id ml_cfg_hints(id self, SEL c) {
    (void)c;
    id h = objc_getAssociatedObject(self, &ml_hints_key);
    if (h) return h;
    h = ml_hints_init(cx_alloc_instance(&MLOptimizationHints_c), 0);
    objc_setAssociatedObject(self, &ml_hints_key, h, 1 /* OBJC_ASSOCIATION_RETAIN_NONATOMIC */);
    if (h) objc_release(h);
    return h;
}
static void ml_cfg_set_hints(id self, SEL c, id h) {
    (void)c;
    id copy = h ? ml_hints_copy(h, 0) : 0;
    objc_setAssociatedObject(self, &ml_hints_key, copy, 1);
    if (copy) objc_release(copy);
}

/* ================================================================ MLComputePlan */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id, id); } ml_block_t;
typedef struct { ml_block_t *blk; id err; } ml_plan_job_t;

static void ml_plan_fire(void *ctx) {
    ml_plan_job_t *j = ctx;
    if (j->blk && j->blk->invoke) j->blk->invoke(j->blk, (id)0, j->err);
    if (j->blk) _Block_release(j->blk);
    if (j->err) objc_release(j->err);
    free(j);
}
static void ml_plan_fail(void *handler, const char *msg, i64 code) {
    if (!handler) return;
    ml_plan_job_t *j = calloc(1, sizeof *j);
    if (!j) return;
    j->blk = (ml_block_t *)_Block_copy(handler);
    j->err = ml_err_code(msg, code);
    if (j->err) objc_retain(j->err);
    dispatch_async_f(dispatch_get_global_queue(0, 0), j, ml_plan_fire);
}
static void ml_plan_load_url(id cls, SEL c, id url, id cfg, void *handler) {
    (void)cls; (void)c; (void)cfg;
    id ps = url ? MSG0(id, url, "path") : 0;
    const char *path = ps ? cx_cstr(ps) : 0;
    if (!path || !path[0] || access(path, 0) != 0) {
        ml_plan_fail(handler, "o modelo não existe no caminho dado", 3 /* MLModelErrorIO */);
        return;
    }
    ml_plan_fail(handler, "sem compilador de modelos do CoreML para montar o plano", 0 /* MLModelErrorGeneric */);
}
static void ml_plan_load_asset(id cls, SEL c, id asset, id cfg, void *handler) {
    (void)cls; (void)c; (void)cfg;
    ml_plan_fail(handler, asset ? "sem compilador de modelos do CoreML para montar o plano" : "MLModelAsset ausente",
                 asset ? 0 : 3);
}
static id ml_nil1(id self, SEL c, id a) { (void)self; (void)c; (void)a; return 0; }
static id ml_nil0(id self, SEL c) { (void)self; (void)c; return 0; }

static void ml_compute_init(cx_class_t *obj) {
    cx_define_class(&MLCPUComputeDevice_c, &MLCPUComputeDevice_m, "MLCPUComputeDevice", obj, 0);
    cx_define_class(&MLGPUComputeDevice_c, &MLGPUComputeDevice_m, "MLGPUComputeDevice", obj,
                    (u32)(sizeof(ml_gpu_t) - sizeof(cx_class_t *)));
    cx_define_class(&MLNeuralEngineComputeDevice_c, &MLNeuralEngineComputeDevice_m, "MLNeuralEngineComputeDevice", obj,
                    (u32)(sizeof(ml_ane_t) - sizeof(cx_class_t *)));
    cx_class_t *devs[3] = {&MLCPUComputeDevice_c, &MLGPUComputeDevice_c, &MLNeuralEngineComputeDevice_c};
    for (int i = 0; i < 3; i++) {
        cx_add_method(devs[i], "init", (void *)ml_unavailable);
        cx_add_cmethod(devs[i], "new", (void *)ml_unavailable);
        cx_add_method(devs[i], "description", (void *)ml_dev_desc);
    }
    cx_add_method(&MLGPUComputeDevice_c, "metalDevice", (void *)ml_gpu_metal);
    cx_add_method(&MLGPUComputeDevice_c, "dealloc", (void *)ml_gpu_dealloc);
    cx_add_method(&MLNeuralEngineComputeDevice_c, "totalCoreCount", (void *)ml_ane_cores);

    cx_define_class(&MLOptimizationHints_c, &MLOptimizationHints_m, "MLOptimizationHints", obj,
                    (u32)(sizeof(ml_hints_t) - sizeof(cx_class_t *)));
    cx_add_method(&MLOptimizationHints_c, "init", (void *)ml_hints_init);
    cx_add_method(&MLOptimizationHints_c, "reshapeFrequency", (void *)ml_hints_reshape);
    cx_add_method(&MLOptimizationHints_c, "setReshapeFrequency:", (void *)ml_hints_set_reshape);
    cx_add_method(&MLOptimizationHints_c, "specializationStrategy", (void *)ml_hints_strategy);
    cx_add_method(&MLOptimizationHints_c, "setSpecializationStrategy:", (void *)ml_hints_set_strategy);
    cx_add_method(&MLOptimizationHints_c, "copy", (void *)ml_hints_copy);
    cx_add_method(&MLOptimizationHints_c, "copyWithZone:", (void *)ml_hints_copyz);
    cx_add_method(&MLOptimizationHints_c, "isEqual:", (void *)ml_hints_equal);
    cx_add_method(&MLOptimizationHints_c, "hash", (void *)ml_hints_hash);
    cx_add_cmethod(&MLOptimizationHints_c, "supportsSecureCoding", (void *)ml_yes);

    cx_define_class(&MLComputePlan_c, &MLComputePlan_m, "MLComputePlan", obj, 0);
    cx_add_method(&MLComputePlan_c, "init", (void *)ml_unavailable);
    cx_add_cmethod(&MLComputePlan_c, "new", (void *)ml_unavailable);
    cx_add_cmethod(&MLComputePlan_c, "loadContentsOfURL:configuration:completionHandler:", (void *)ml_plan_load_url);
    cx_add_cmethod(&MLComputePlan_c, "loadModelAsset:configuration:completionHandler:", (void *)ml_plan_load_asset);
    cx_add_method(&MLComputePlan_c, "estimatedCostOfMLProgramOperation:", (void *)ml_nil1);
    cx_add_method(&MLComputePlan_c, "computeDeviceUsageForNeuralNetworkLayer:", (void *)ml_nil1);
    cx_add_method(&MLComputePlan_c, "computeDeviceUsageForMLProgramOperation:", (void *)ml_nil1);
    cx_add_method(&MLComputePlan_c, "modelStructure", (void *)ml_nil0);

    /* as classes vazias do MLModel/MLModelConfiguration ganham a parte que não depende do runtime */
    cx_class_t *model = cx_class_named("MLModel");
    if (model && !cx_responds(model->isa, sel_registerName("availableComputeDevices")))
        cx_add_cmethod(model, "availableComputeDevices", (void *)ml_available_devices);
    cx_class_t *cfg = cx_class_named("MLModelConfiguration");
    if (cfg && !cx_responds(cfg, sel_registerName("optimizationHints"))) {
        cx_add_method(cfg, "optimizationHints", (void *)ml_cfg_hints);
        cx_add_method(cfg, "setOptimizationHints:", (void *)ml_cfg_set_hints);
    }
}

void cx_coreml_init(void) {
    if (cx_class_named("MLDictionaryFeatureProvider")) return;
    cx_class_t *obj = cx_class_named("NSObject");
    cx_define_class(&MLDictionaryFeatureProvider_c, &MLDictionaryFeatureProvider_m,
                    "MLDictionaryFeatureProvider", obj, (u32)(sizeof(ml_fp_t) - sizeof(cx_class_t *)));
    cx_add_method(&MLDictionaryFeatureProvider_c, "initWithDictionary:error:", (void *)ml_init);
    cx_add_method(&MLDictionaryFeatureProvider_c, "featureValueForName:", (void *)ml_feature);
    cx_add_method(&MLDictionaryFeatureProvider_c, "featureNames", (void *)ml_names);
    cx_add_method(&MLDictionaryFeatureProvider_c, "dictionary", (void *)ml_dictionary);
    cx_add_method(&MLDictionaryFeatureProvider_c, "objectForKeyedSubscript:", (void *)ml_feature);
    cx_add_method(&MLDictionaryFeatureProvider_c, "count", (void *)ml_count);
    cx_add_method(&MLDictionaryFeatureProvider_c, "dealloc", (void *)ml_dealloc);
    ml_compute_init(obj);
}
