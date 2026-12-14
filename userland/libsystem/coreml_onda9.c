/* mOS libSystem — CoreML (onda 9): MLMultiArray e MLFeatureValue com dados de verdade.
 *
 * Até aqui as duas eram classes vazias (vscode_fwclasses.c). O overlay Swift do CoreML (MLShapedArray, MLTensor,
 * MLSendableFeatureValue; userland/sdk/swift-objc/CoreML) e os apps ObjC precisam delas com o comportamento do
 * macOS, que não depende do runtime de modelos:
 *
 *  - MLMultiArray: initWithShape:dataType:error: (memória zerada, passos de linha: o último eixo é contíguo),
 *    initWithShape:dataType:strides:, initWithDataPointer:shape:dataType:strides:deallocator:error: (o array usa a
 *    memória do chamador e chama o deallocator ao morrer), dataPointer, dataType, shape, strides, count, pixelBuffer
 *    (nil: o mOS não cria arrays sobre CVPixelBuffer), getBytesWithHandler:/getMutableBytesWithHandler: (o tamanho é
 *    o do trecho de memória que os passos cobrem), os subscritos de NSNumber (índice linear na ordem lógica, ou a
 *    lista de índices), transferToMultiArray: (copia convertendo o tipo, respeitando os passos do destino) e
 *    +multiArrayByConcatenatingMultiArrays:alongAxis:dataType:. Tipos: Double/Float64, Float32, Float16, Int32 e
 *    Int8, com os valores do MLMultiArrayDataType do SDK. Tipo inválido ou forma vazia/negativa devolve nil e um
 *    NSError do domínio com.apple.CoreML (MLModelErrorGeneric);
 *  - MLFeatureValue: as fábricas featureValueWith{Int64,Double,String,MultiArray,Sequence,Dictionary:error:},
 *    undefinedFeatureValueWithType:, type, isUndefined, int64Value/doubleValue (convertem entre si, como no macOS),
 *    stringValue, multiArrayValue, dictionaryValue, sequenceValue, isEqualToFeatureValue:/isEqual:/hash, copy e
 *    description. featureValueWithPixelBuffer: e imageBufferValue: o mOS não tem conversão de imagem do CoreML, a
 *    fábrica devolve um valor de imagem indefinido e o getter devolve NULL. O dicionário só aceita chaves NSString ou
 *    NSNumber e valores NSNumber; outro conteúdo devolve nil e o erro (MLModelErrorGeneric).
 *
 *  - MLModel: +modelWithContentsOfURL:[configuration:]error:, +loadContentsOfURL:configuration:completionHandler:,
 *    +loadModelAsset:configuration:completionHandler: e +compileModelAtURL:[error:|completionHandler:] falham como no
 *    macOS quando o modelo não pode ser lido: sem runtime de modelos, caminho inexistente é MLModelErrorIO e arquivo
 *    presente é MLModelErrorGeneric (a classe MLModel tem de existir antes: cx_framework_classes_init).
 *
 * O estado de cada objeto mora num objeto associado (MOSMLArrayStorage), porque as classes vêm de outro arquivo sem
 * espaço de instância. Registrado por cx_coreml_onda9_init (pode rodar antes ou depois de cx_framework_classes_init:
 * se a classe ainda não existe, ela é criada aqui com o mesmo símbolo).
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void objc_setAssociatedObject(id obj, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id obj, const void *key);
void cx_add_cmethod(cx_class_t *cls, const char *sel, void *imp);
void *calloc(size_t n, size_t s);
void *malloc(size_t n);
void free(void *p);

extern cx_class_t MLMultiArray_c __asm__("OBJC_CLASS_$_MLMultiArray");
extern cx_class_t MLMultiArray_m __asm__("OBJC_METACLASS_$_MLMultiArray");
extern cx_class_t MLFeatureValue_c __asm__("OBJC_CLASS_$_MLFeatureValue");
extern cx_class_t MLFeatureValue_m __asm__("OBJC_METACLASS_$_MLFeatureValue");
cx_class_t MOSMLArrayStorage_c __asm__("OBJC_CLASS_$_MOSMLArrayStorage");
cx_class_t MOSMLArrayStorage_m __asm__("OBJC_METACLASS_$_MOSMLArrayStorage");

/* MLMultiArrayDataType e MLFeatureType do SDK */
enum { MA_DOUBLE = 0x10040, MA_FLOAT32 = 0x10020, MA_FLOAT16 = 0x10010, MA_INT32 = 0x20020, MA_INT8 = 0x20008 };
enum { FT_INVALID = 0, FT_INT64 = 1, FT_DOUBLE = 2, FT_STRING = 3, FT_IMAGE = 4, FT_MULTIARRAY = 5, FT_DICT = 6,
       FT_SEQUENCE = 7, FT_STATE = 8 };
#define ML_MAXRANK 32

typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, ...); } ml9_blk_t;

/* o estado: o mesmo objeto guarda um MLMultiArray (kind 1) ou um MLFeatureValue (kind 2) */
typedef struct {
    cx_class_t *isa;
    int kind;
    /* MLMultiArray */
    u8 *data;
    i64 dtype, rank, count;
    i64 shape[ML_MAXRANK], strides[ML_MAXRANK];
    int owns;
    void *dealloc_blk;
    /* MLFeatureValue */
    i64 ftype, ival;
    double dval;
    id obj;
    int undefined;
} ml9_st_t;

static char ml9_key;

static ml9_st_t *st_of(id o) { return o ? (ml9_st_t *)objc_getAssociatedObject(o, &ml9_key) : 0; }
static ml9_st_t *st_new(id o, int kind) {
    ml9_st_t *s = (ml9_st_t *)cx_alloc_instance(&MOSMLArrayStorage_c);
    if (!s) return 0;
    s->kind = kind;
    objc_setAssociatedObject(o, &ml9_key, (id)s, 1 /* OBJC_ASSOCIATION_RETAIN_NONATOMIC */);
    objc_release((id)s);
    return s;
}
static void st_dealloc(id self, SEL c) {
    (void)c;
    ml9_st_t *s = (ml9_st_t *)self;
    if (s->kind == 1) {
        if (s->dealloc_blk) {
            ((void (*)(void *, void *))((ml9_blk_t *)s->dealloc_blk)->invoke)(s->dealloc_blk, s->data);
            _Block_release(s->dealloc_blk);
        } else if (s->owns) free(s->data);
    }
    if (s->obj) objc_release(s->obj);
    void (*sup)(id, SEL) = (void (*)(id, SEL))cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) sup(self, sel_registerName("dealloc"));
}

/* NSError com.apple.CoreML */
static id ml9_err(const char *msg, i64 code) {
    id info = cx_alloc_instance(cx_class_named("NSMutableDictionary"));
    id desc = cx_str(msg);
    id key = cx_str("NSLocalizedDescription");
    if (info && desc && key) MSG(void, info, "setObject:forKey:", desc, key);
    id err = MSG(id, (id)cx_class_named("NSError"), "errorWithDomain:code:userInfo:", cx_str("com.apple.CoreML"), code, info);
    if (desc) objc_release(desc);
    if (key) objc_release(key);
    if (info) objc_release(info);
    return err;
}

/* ---------------------------------------------------------------- elementos */
static i64 esize(i64 t) {
    switch (t) {
    case MA_DOUBLE: return 8;
    case MA_FLOAT32: case MA_INT32: return 4;
    case MA_FLOAT16: return 2;
    case MA_INT8: return 1;
    }
    return 0;
}
static float h2f(u16 h) {
    u32 s = (u32)(h >> 15) << 31, e = (h >> 10) & 0x1f, m = h & 0x3ff, f;
    if (e == 0) {
        if (!m) f = s;
        else { e = 127 - 15 + 1; while (!(m & 0x400)) { m <<= 1; e--; } m &= 0x3ff; f = s | (e << 23) | (m << 13); }
    } else if (e == 31) f = s | 0x7f800000 | (m << 13);
    else f = s | ((e - 15 + 127) << 23) | (m << 13);
    union { u32 u; float x; } v; v.u = f; return v.x;
}
static u16 f2h(float x) {
    union { u32 u; float x; } v; v.x = x;
    u32 u = v.u, s = (u >> 16) & 0x8000; i32 e = (i32)((u >> 23) & 0xff) - 127 + 15; u32 m = u & 0x7fffff;
    if (((u >> 23) & 0xff) == 0xff) return (u16)(s | 0x7c00 | (m ? 0x200 : 0));
    if (e >= 31) return (u16)(s | 0x7c00);
    if (e <= 0) {
        if (e < -10) return (u16)s;
        m |= 0x800000;
        u32 sh = (u32)(14 - e), r = m >> sh, rem = m & ((1u << sh) - 1), half = 1u << (sh - 1);
        if (rem > half || (rem == half && (r & 1))) r++;
        return (u16)(s | r);
    }
    u32 r = (u32)(e << 10) | (m >> 13), rem = m & 0x1fff;
    if (rem > 0x1000 || (rem == 0x1000 && (r & 1))) r++;
    return (u16)(s | r);
}
static double el_get(const u8 *p, i64 t) {
    switch (t) {
    case MA_DOUBLE: return *(const double *)p;
    case MA_FLOAT32: return *(const float *)p;
    case MA_FLOAT16: return h2f(*(const u16 *)p);
    case MA_INT32: return *(const i32 *)p;
    case MA_INT8: return *(const i8 *)p;
    }
    return 0;
}
static i64 sat(double v, i64 lo, i64 hi) {
    if (v != v) return 0;
    if (v < (double)lo) return lo;
    if (v > (double)hi) return hi;
    return (i64)v;
}
static void el_set(u8 *p, i64 t, double v) {
    switch (t) {
    case MA_DOUBLE: *(double *)p = v; break;
    case MA_FLOAT32: *(float *)p = (float)v; break;
    case MA_FLOAT16: *(u16 *)p = f2h((float)v); break;
    case MA_INT32: *(i32 *)p = (i32)sat(v, -2147483647 - 1, 2147483647); break;
    case MA_INT8: *(i8 *)p = (i8)sat(v, -128, 127); break;
    }
}
/* deslocamento (em elementos) do índice linear lógico (ordem de linha) */
static i64 lin_off(const ml9_st_t *s, i64 idx) {
    i64 off = 0;
    for (i64 a = s->rank - 1; a >= 0; a--) {
        i64 n = s->shape[a] ? s->shape[a] : 1;
        off += (idx % n) * s->strides[a];
        idx /= n;
    }
    return off;
}
static i64 extent(const ml9_st_t *s) {
    if (!s->count) return 0;
    i64 mx = 0;
    for (i64 a = 0; a < s->rank; a++) mx += (s->shape[a] - 1) * s->strides[a];
    return mx + 1;
}

/* NSArray<NSNumber> -> i64[] */
static i64 read_ints(id arr, i64 *out, i64 max) {
    if (!arr) return -1;
    u64 n = MSG0(u64, arr, "count");
    if (n > (u64)max) return -1;
    for (u64 i = 0; i < n; i++) out[i] = MSG0(i64, MSG(id, arr, "objectAtIndex:", i), "integerValue");
    return (i64)n;
}
static id make_ints(const i64 *v, i64 n) {
    id arr = cx_alloc_instance(cx_class_named("NSMutableArray"));
    for (i64 i = 0; i < n; i++) {
        id x = cx_num_i(v[i]);
        MSG(void, arr, "addObject:", x);
        objc_release(x);
    }
    return objc_autorelease(arr);
}

/* ---------------------------------------------------------------- MLMultiArray */
static int ma_setup(ml9_st_t *s, id shape, i64 dt, id strides, const char **why) {
    s->dtype = dt;
    if (!esize(dt)) { *why = "Unsupported MLMultiArray data type."; return 0; }
    s->rank = read_ints(shape, s->shape, ML_MAXRANK);
    if (s->rank <= 0) { *why = "MLMultiArray shape must have at least one dimension."; return 0; }
    s->count = 1;
    for (i64 a = 0; a < s->rank; a++) {
        if (s->shape[a] < 0) { *why = "MLMultiArray shape must not be negative."; return 0; }
        s->count *= s->shape[a];
    }
    if (strides) {
        if (read_ints(strides, s->strides, ML_MAXRANK) != s->rank) { *why = "The strides do not match the shape."; return 0; }
        for (i64 a = 0; a < s->rank; a++)
            if (s->strides[a] < 0) { *why = "MLMultiArray strides must not be negative."; return 0; }
    } else {
        i64 st = 1;
        for (i64 a = s->rank - 1; a >= 0; a--) { s->strides[a] = st; st *= s->shape[a] ? s->shape[a] : 1; }
    }
    return 1;
}
static id ma_fail(id self, id *err, const char *why) {
    if (err) *err = ml9_err(why, 0);
    objc_release(self);
    return 0;
}
static id ma_init(id self, SEL c, id shape, i64 dt, id *err) {
    (void)c;
    if (err) *err = 0;
    if (!self) return 0;
    ml9_st_t *s = st_new(self, 1);
    const char *why = "";
    if (!s || !ma_setup(s, shape, dt, 0, &why)) return ma_fail(self, err, why);
    s->data = (u8 *)calloc((size_t)(extent(s) ? extent(s) : 1), (size_t)esize(dt));
    s->owns = 1;
    return self;
}
static id ma_init_strides(id self, SEL c, id shape, i64 dt, id strides) {
    (void)c;
    if (!self) return 0;
    ml9_st_t *s = st_new(self, 1);
    const char *why = "";
    if (!s || !ma_setup(s, shape, dt, strides, &why)) { objc_release(self); return 0; }
    s->data = (u8 *)calloc((size_t)(extent(s) ? extent(s) : 1), (size_t)esize(dt));
    s->owns = 1;
    return self;
}
static id ma_init_ptr(id self, SEL c, void *ptr, id shape, i64 dt, id strides, void *dealloc, id *err) {
    (void)c;
    if (err) *err = 0;
    if (!self) return 0;
    ml9_st_t *s = st_new(self, 1);
    const char *why = "";
    if (!s || !ma_setup(s, shape, dt, strides, &why)) return ma_fail(self, err, why);
    if (!ptr) return ma_fail(self, err, "The data pointer must not be NULL.");
    s->data = (u8 *)ptr;
    s->owns = 0;
    s->dealloc_blk = dealloc ? _Block_copy(dealloc) : 0;
    return self;
}
static id ma_init_pixel(id self, SEL c, void *pb, id shape) {
    (void)c; (void)pb; (void)shape;
    /* o mOS não tem o CVPixelBuffer do CoreML como armazenamento de array */
    if (self) objc_release(self);
    return 0;
}
static void *ma_ptr(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s ? s->data : 0; }
static i64 ma_dtype(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s ? s->dtype : 0; }
static id ma_shape(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s ? make_ints(s->shape, s->rank) : make_ints(0, 0); }
static id ma_strides(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s ? make_ints(s->strides, s->rank) : make_ints(0, 0); }
static i64 ma_count(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s ? s->count : 0; }
static void *ma_pixel(id self, SEL c) { (void)self; (void)c; return 0; }
static void ma_get_bytes(id self, SEL c, void *blk) {
    (void)c;
    ml9_st_t *s = st_of(self);
    if (!blk) return;
    ((void (*)(void *, const void *, i64))((ml9_blk_t *)blk)->invoke)(blk, s ? s->data : 0, s ? extent(s) * esize(s->dtype) : 0);
}
static void ma_get_mut_bytes(id self, SEL c, void *blk) {
    (void)c;
    ml9_st_t *s = st_of(self);
    if (!blk) return;
    id st = s ? make_ints(s->strides, s->rank) : make_ints(0, 0);
    ((void (*)(void *, void *, i64, id))((ml9_blk_t *)blk)->invoke)(blk, s ? s->data : 0, s ? extent(s) * esize(s->dtype) : 0, st);
}
static id num_for(const ml9_st_t *s, i64 off) {
    double v = el_get(s->data + off * esize(s->dtype), s->dtype);
    id n = (s->dtype & 0x20000) ? cx_num_i((i64)v) : cx_num_d(v);
    return objc_autorelease(n);
}
static id ma_at(id self, SEL c, i64 idx) {
    (void)c;
    ml9_st_t *s = st_of(self);
    if (!s || idx < 0 || idx >= s->count) return 0;
    return num_for(s, lin_off(s, idx));
}
static int key_off(const ml9_st_t *s, id key, i64 *off) {
    i64 ix[ML_MAXRANK];
    if (read_ints(key, ix, ML_MAXRANK) != s->rank) return 0;
    *off = 0;
    for (i64 a = 0; a < s->rank; a++) {
        if (ix[a] < 0 || ix[a] >= s->shape[a]) return 0;
        *off += ix[a] * s->strides[a];
    }
    return 1;
}
static id ma_for_key(id self, SEL c, id key) {
    (void)c;
    ml9_st_t *s = st_of(self);
    i64 off;
    if (!s || !key_off(s, key, &off)) return 0;
    return num_for(s, off);
}
static void ma_set_at(id self, SEL c, id num, i64 idx) {
    (void)c;
    ml9_st_t *s = st_of(self);
    if (!s || !num || idx < 0 || idx >= s->count) return;
    el_set(s->data + lin_off(s, idx) * esize(s->dtype), s->dtype, MSG0(double, num, "doubleValue"));
}
static void ma_set_key(id self, SEL c, id num, id key) {
    (void)c;
    ml9_st_t *s = st_of(self);
    i64 off;
    if (!s || !num || !key_off(s, key, &off)) return;
    el_set(s->data + off * esize(s->dtype), s->dtype, MSG0(double, num, "doubleValue"));
}
static void ma_transfer(id self, SEL c, id dst) {
    (void)c;
    ml9_st_t *a = st_of(self), *b = st_of(dst);
    if (!a || !b || a->count != b->count) return;
    for (i64 i = 0; i < a->count; i++)
        el_set(b->data + lin_off(b, i) * esize(b->dtype), b->dtype, el_get(a->data + lin_off(a, i) * esize(a->dtype), a->dtype));
}
static id ma_concat(id cls, SEL c, id arrays, i64 axis, i64 dt) {
    (void)cls; (void)c;
    u64 n = arrays ? MSG0(u64, arrays, "count") : 0;
    if (!n || !esize(dt)) return 0;
    ml9_st_t *first = st_of(MSG(id, arrays, "objectAtIndex:", (u64)0));
    if (!first) return 0;
    i64 rank = first->rank;
    if (axis < 0) axis += rank;
    if (axis < 0 || axis >= rank) return 0;
    i64 shape[ML_MAXRANK];
    for (i64 a = 0; a < rank; a++) shape[a] = first->shape[a];
    shape[axis] = 0;
    for (u64 k = 0; k < n; k++) {
        ml9_st_t *s = st_of(MSG(id, arrays, "objectAtIndex:", k));
        if (!s || s->rank != rank) return 0;
        for (i64 a = 0; a < rank; a++) if (a != axis && s->shape[a] != first->shape[a]) return 0;
        shape[axis] += s->shape[axis];
    }
    id err = 0;
    id out = MSG(id, cx_alloc_instance(&MLMultiArray_c), "initWithShape:dataType:error:", make_ints(shape, rank), dt, &err);
    ml9_st_t *o = st_of(out);
    if (!o) return 0;
    i64 base = 0;
    for (u64 k = 0; k < n; k++) {
        ml9_st_t *s = st_of(MSG(id, arrays, "objectAtIndex:", k));
        i64 ix[ML_MAXRANK];
        for (i64 i = 0; i < s->count; i++) {
            i64 r = i, soff = 0, doff = 0;
            for (i64 a = rank - 1; a >= 0; a--) { ix[a] = s->shape[a] ? r % s->shape[a] : 0; r = s->shape[a] ? r / s->shape[a] : 0; }
            for (i64 a = 0; a < rank; a++) {
                soff += ix[a] * s->strides[a];
                doff += (a == axis ? ix[a] + base : ix[a]) * o->strides[a];
            }
            el_set(o->data + doff * esize(dt), dt, el_get(s->data + soff * esize(s->dtype), s->dtype));
        }
        base += s->shape[axis];
    }
    return objc_autorelease(out);
}
static const char *dt_name(i64 t) {
    switch (t) {
    case MA_DOUBLE: return "Double";
    case MA_FLOAT32: return "Float32";
    case MA_FLOAT16: return "Float16";
    case MA_INT32: return "Int32";
    case MA_INT8: return "Int8";
    }
    return "Invalid";
}
static id ma_desc(id self, SEL c) {
    (void)c;
    ml9_st_t *s = st_of(self);
    char buf[256];
    int p = 0;
    if (!s) return objc_autorelease(cx_str("<MLMultiArray>"));
    p += snprintf(buf + p, sizeof buf - (size_t)p, "%s ", dt_name(s->dtype));
    for (i64 a = 0; a < s->rank && p < 200; a++)
        p += snprintf(buf + p, sizeof buf - (size_t)p, a ? " \xc3\x97 %lld" : "%lld", (long long)s->shape[a]);
    snprintf(buf + p, sizeof buf - (size_t)p, s->rank == 1 ? " array" : s->rank == 2 ? " matrix" : " multiarray");
    return objc_autorelease(cx_str(buf));
}

/* ---------------------------------------------------------------- MLFeatureValue */
static id fv_new(cx_class_t *cls, i64 t) {
    id o = MSG0(id, cx_alloc_instance(cls ? cls : &MLFeatureValue_c), "init");
    ml9_st_t *s = o ? st_new(o, 2) : 0;
    if (!s) return 0;
    s->ftype = t;
    return o;
}
static id fv_int(id cls, SEL c, i64 v) { (void)c; id o = fv_new((cx_class_t *)cls, FT_INT64); st_of(o)->ival = v; st_of(o)->dval = (double)v; return objc_autorelease(o); }
static id fv_double(id cls, SEL c, double v) { (void)c; id o = fv_new((cx_class_t *)cls, FT_DOUBLE); st_of(o)->dval = v; st_of(o)->ival = (i64)v; return objc_autorelease(o); }
static id fv_obj(id cls, i64 t, id v) {
    id o = fv_new((cx_class_t *)cls, t);
    st_of(o)->obj = v ? objc_retain(v) : 0;
    st_of(o)->undefined = v == 0;
    return objc_autorelease(o);
}
static id fv_string(id cls, SEL c, id v) {
    (void)c;
    id cp = v ? MSG0(id, v, "copy") : 0;
    id r = fv_obj(cls, FT_STRING, cp);
    if (cp) objc_release(cp);
    return r;
}
static id fv_array(id cls, SEL c, id v) { (void)c; return fv_obj(cls, FT_MULTIARRAY, v); }
static id fv_seq(id cls, SEL c, id v) { (void)c; return fv_obj(cls, FT_SEQUENCE, v); }
static id fv_pixel(id cls, SEL c, void *pb) {
    (void)c; (void)pb;
    /* sem a conversão de imagem do CoreML: um valor de imagem sem buffer */
    return fv_obj(cls, FT_IMAGE, 0);
}
static id fv_undef(id cls, SEL c, i64 t) { (void)c; id o = fv_new((cx_class_t *)cls, t); st_of(o)->undefined = 1; return objc_autorelease(o); }
static id fv_dict(id cls, SEL c, id d, id *err) {
    (void)c;
    if (err) *err = 0;
    id keys = d ? MSG0(id, d, "allKeys") : 0;
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    cx_class_t *numc = cx_class_named("NSNumber"), *strc = cx_class_named("NSString");
    if (!d) { if (err) *err = ml9_err("The dictionary must not be nil.", 0); return 0; }
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        id v = MSG(id, d, "objectForKey:", k);
        BOOL kok = MSG(BOOL, k, "isKindOfClass:", (id)strc) || MSG(BOOL, k, "isKindOfClass:", (id)numc);
        if (!kok || !v || !MSG(BOOL, v, "isKindOfClass:", (id)numc)) {
            if (err) *err = ml9_err("MLFeatureValue dictionary keys must be NSString or NSNumber and values NSNumber.", 0);
            return 0;
        }
    }
    id cp = MSG0(id, d, "copy");
    id r = fv_obj(cls, FT_DICT, cp);
    objc_release(cp);
    return r;
}
static i64 fv_type(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s ? s->ftype : 0; }
static BOOL fv_isundef(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s ? (BOOL)s->undefined : YES; }
static i64 fv_ival(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s && (s->ftype == FT_INT64 || s->ftype == FT_DOUBLE) ? s->ival : 0; }
static double fv_dval(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s && (s->ftype == FT_INT64 || s->ftype == FT_DOUBLE) ? s->dval : 0; }
static id fv_sval(id self, SEL c) {
    (void)c;
    ml9_st_t *s = st_of(self);
    if (s && s->ftype == FT_STRING && s->obj) return s->obj;
    return objc_autorelease(cx_str(""));
}
static id fv_aval(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s && s->ftype == FT_MULTIARRAY ? s->obj : 0; }
static id fv_qval(id self, SEL c) { (void)c; ml9_st_t *s = st_of(self); return s && s->ftype == FT_SEQUENCE ? s->obj : 0; }
static void *fv_ival_img(id self, SEL c) { (void)self; (void)c; return 0; }
static id fv_dictval(id self, SEL c) {
    (void)c;
    ml9_st_t *s = st_of(self);
    if (s && s->ftype == FT_DICT && s->obj) return s->obj;
    return objc_autorelease(cx_alloc_instance(cx_class_named("NSDictionary")));
}
static BOOL arr_equal(ml9_st_t *a, ml9_st_t *b) {
    if (!a || !b) return a == b;
    if (a->dtype != b->dtype || a->rank != b->rank) return NO;
    for (i64 i = 0; i < a->rank; i++) if (a->shape[i] != b->shape[i]) return NO;
    for (i64 i = 0; i < a->count; i++)
        if (el_get(a->data + lin_off(a, i) * esize(a->dtype), a->dtype) != el_get(b->data + lin_off(b, i) * esize(b->dtype), b->dtype))
            return NO;
    return YES;
}
static BOOL fv_equal(id self, SEL c, id other) {
    (void)c;
    if (self == other) return YES;
    ml9_st_t *a = st_of(self), *b = st_of(other);
    if (!a || !b || a->ftype != b->ftype || a->undefined != b->undefined) return NO;
    if (a->undefined) return YES;
    switch (a->ftype) {
    case FT_INT64: return a->ival == b->ival;
    case FT_DOUBLE: return a->dval == b->dval;
    case FT_MULTIARRAY: return arr_equal(st_of(a->obj), st_of(b->obj));
    case FT_STRING: case FT_DICT: case FT_SEQUENCE:
        return a->obj && b->obj ? MSG(BOOL, a->obj, "isEqual:", b->obj) : a->obj == b->obj;
    }
    return NO;
}
static u64 fv_hash(id self, SEL c) {
    (void)c;
    ml9_st_t *s = st_of(self);
    if (!s) return 0;
    switch (s->ftype) {
    case FT_INT64: return (u64)s->ival;
    case FT_DOUBLE: return (u64)(i64)s->dval;
    case FT_STRING: case FT_DICT: return s->obj ? MSG0(u64, s->obj, "hash") : 0;
    }
    return (u64)s->ftype;
}
static id fv_copy(id self, SEL c) { (void)c; return objc_retain(self); }   /* imutável, como no macOS */
static id fv_copyz(id self, SEL c, void *z) { (void)c; (void)z; return objc_retain(self); }
static id fv_desc(id self, SEL c) {
    (void)c;
    ml9_st_t *s = st_of(self);
    char buf[160];
    if (!s) return objc_autorelease(cx_str("MLFeatureValue"));
    if (s->undefined) { snprintf(buf, sizeof buf, "Undefined"); return objc_autorelease(cx_str(buf)); }
    switch (s->ftype) {
    case FT_INT64: snprintf(buf, sizeof buf, "%lld : Int64", (long long)s->ival); break;
    case FT_DOUBLE: snprintf(buf, sizeof buf, "%g : Double", s->dval); break;
    case FT_STRING: snprintf(buf, sizeof buf, "\"%s\" : String", s->obj ? cx_cstr(s->obj) : ""); break;
    case FT_MULTIARRAY: return s->obj ? MSG0(id, s->obj, "description") : objc_autorelease(cx_str("MultiArray"));
    case FT_DICT: snprintf(buf, sizeof buf, "Dictionary"); break;
    case FT_SEQUENCE: snprintf(buf, sizeof buf, "Sequence"); break;
    default: snprintf(buf, sizeof buf, "MLFeatureValue"); break;
    }
    return objc_autorelease(cx_str(buf));
}

/* ---------------------------------------------------------------- MLModel: carga e compilação */
/* Sem runtime de modelos no mOS: a carga e a compilação falham como no macOS quando o modelo não pode ser lido.
 * Caminho inexistente: MLModelErrorIO (3). Arquivo presente: MLModelErrorGeneric (0), porque não há compilador nem
 * motor de inferência. As versões com bloco chamam o bloco numa fila global com (nil, NSError). */
void *dispatch_get_global_queue(long prio, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
int access(const char *path, int mode);
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id, id); } ml9_blk2_t;
typedef struct { ml9_blk2_t *blk; id err; } ml9_job_t;
static void ml9_fire(void *ctx) {
    ml9_job_t *j = ctx;
    if (j->blk && j->blk->invoke) j->blk->invoke(j->blk, (id)0, j->err);
    if (j->blk) _Block_release(j->blk);
    if (j->err) objc_release(j->err);
    free(j);
}
static void ml9_async_fail(void *handler, id err) {
    if (!handler) return;
    ml9_job_t *j = calloc(1, sizeof *j);
    if (!j) return;
    j->blk = (ml9_blk2_t *)_Block_copy(handler);
    j->err = err ? objc_retain(err) : 0;
    dispatch_async_f(dispatch_get_global_queue(0, 0), j, ml9_fire);
}
static id ml9_url_err(id url, const char *what) {
    id ps = url ? MSG0(id, url, "path") : 0;
    const char *path = ps ? cx_cstr(ps) : 0;
    if (!path || !path[0] || access(path, 0) != 0) return ml9_err("The model does not exist at the given location.", 3);
    return ml9_err(what, 0);
}
static const char ml9_noload[] = "Core ML model runtime is not available: the model cannot be loaded.";
static const char ml9_nocomp[] = "Core ML model compiler is not available: the model cannot be compiled.";
static id mdl_with_url(id cls, SEL c, id url, id *err) { (void)cls; (void)c; if (err) *err = ml9_url_err(url, ml9_noload); return 0; }
static id mdl_with_url_cfg(id cls, SEL c, id url, id cfg, id *err) { (void)cfg; return mdl_with_url(cls, c, url, err); }
static void mdl_load_url(id cls, SEL c, id url, id cfg, void *h) { (void)cls; (void)c; (void)cfg; ml9_async_fail(h, ml9_url_err(url, ml9_noload)); }
static void mdl_load_asset(id cls, SEL c, id asset, id cfg, void *h) {
    (void)cls; (void)c; (void)cfg;
    ml9_async_fail(h, asset ? ml9_err(ml9_noload, 0) : ml9_err("The model asset is missing.", 3));
}
static id mdl_compile(id cls, SEL c, id url, id *err) { (void)cls; (void)c; if (err) *err = ml9_url_err(url, ml9_nocomp); return 0; }
static void mdl_compile_async(id cls, SEL c, id url, void *h) { (void)cls; (void)c; ml9_async_fail(h, ml9_url_err(url, ml9_nocomp)); }
/* instância de MLModel sem modelo carregado (só via -init do NSObject): a previsão falha com erro, como o macOS faz
 * quando o modelo não tem motor; newState devolve um MLState sem buffers (o modelo não declara estados) */
static const char ml9_nopred[] = "Core ML model runtime is not available: there is no loaded model to make predictions.";
static id mdl_predict(id s, SEL c, id in, id opts, id *err) { (void)s; (void)c; (void)in; (void)opts; if (err) *err = ml9_err(ml9_nopred, 0); return 0; }
static id mdl_predict_state(id s, SEL c, id in, id st, id opts, id *err) { (void)st; return mdl_predict(s, c, in, opts, err); }
static id mdl_predict_noopt(id s, SEL c, id in, id *err) { return mdl_predict(s, c, in, 0, err); }
static id mdl_new_state(id s, SEL c) {
    (void)s; (void)c;
    cx_class_t *k = cx_class_named("MLState");
    return k ? MSG0(id, (id)cx_alloc_instance(k), "init") : 0;
}

/* ---------------------------------------------------------------- registro */
void cx_coreml_onda9_init(void) {
    if (cx_class_named("MOSMLArrayStorage")) return;
    cx_class_t *obj = cx_class_named("NSObject");
    cx_define_class(&MOSMLArrayStorage_c, &MOSMLArrayStorage_m, "MOSMLArrayStorage", obj,
                    (u32)(sizeof(ml9_st_t) - sizeof(cx_class_t *)));
    cx_add_method(&MOSMLArrayStorage_c, "dealloc", (void *)st_dealloc);
    if (!cx_class_named("MLMultiArray")) cx_define_class(&MLMultiArray_c, &MLMultiArray_m, "MLMultiArray", obj, 32);
    if (!cx_class_named("MLFeatureValue")) cx_define_class(&MLFeatureValue_c, &MLFeatureValue_m, "MLFeatureValue", obj, 32);

    cx_class_t *a = &MLMultiArray_c;
    cx_add_method(a, "initWithShape:dataType:error:", (void *)ma_init);
    cx_add_method(a, "initWithShape:dataType:strides:", (void *)ma_init_strides);
    cx_add_method(a, "initWithDataPointer:shape:dataType:strides:deallocator:error:", (void *)ma_init_ptr);
    cx_add_method(a, "initWithPixelBuffer:shape:", (void *)ma_init_pixel);
    cx_add_method(a, "dataPointer", (void *)ma_ptr);
    cx_add_method(a, "dataType", (void *)ma_dtype);
    cx_add_method(a, "shape", (void *)ma_shape);
    cx_add_method(a, "strides", (void *)ma_strides);
    cx_add_method(a, "count", (void *)ma_count);
    cx_add_method(a, "pixelBuffer", (void *)ma_pixel);
    cx_add_method(a, "getBytesWithHandler:", (void *)ma_get_bytes);
    cx_add_method(a, "getMutableBytesWithHandler:", (void *)ma_get_mut_bytes);
    cx_add_method(a, "objectAtIndexedSubscript:", (void *)ma_at);
    cx_add_method(a, "objectForKeyedSubscript:", (void *)ma_for_key);
    cx_add_method(a, "setObject:atIndexedSubscript:", (void *)ma_set_at);
    cx_add_method(a, "setObject:forKeyedSubscript:", (void *)ma_set_key);
    cx_add_method(a, "transferToMultiArray:", (void *)ma_transfer);
    cx_add_method(a, "description", (void *)ma_desc);
    cx_add_cmethod(a, "multiArrayByConcatenatingMultiArrays:alongAxis:dataType:", (void *)ma_concat);

    cx_class_t *f = &MLFeatureValue_c;
    cx_add_cmethod(f, "featureValueWithInt64:", (void *)fv_int);
    cx_add_cmethod(f, "featureValueWithDouble:", (void *)fv_double);
    cx_add_cmethod(f, "featureValueWithString:", (void *)fv_string);
    cx_add_cmethod(f, "featureValueWithMultiArray:", (void *)fv_array);
    cx_add_cmethod(f, "featureValueWithSequence:", (void *)fv_seq);
    cx_add_cmethod(f, "featureValueWithPixelBuffer:", (void *)fv_pixel);
    cx_add_cmethod(f, "undefinedFeatureValueWithType:", (void *)fv_undef);
    /* mesmo valor por um seletor de fábrica: o overlay Swift monta o init(MLSendableFeatureValue) indefinido com ele */
    cx_add_cmethod(f, "featureValueWithUndefinedType:", (void *)fv_undef);
    cx_add_cmethod(f, "featureValueWithDictionary:error:", (void *)fv_dict);
    cx_add_method(f, "type", (void *)fv_type);
    cx_add_method(f, "isUndefined", (void *)fv_isundef);
    cx_add_method(f, "int64Value", (void *)fv_ival);
    cx_add_method(f, "doubleValue", (void *)fv_dval);
    cx_add_method(f, "stringValue", (void *)fv_sval);
    cx_add_method(f, "multiArrayValue", (void *)fv_aval);
    cx_add_method(f, "sequenceValue", (void *)fv_qval);
    cx_add_method(f, "dictionaryValue", (void *)fv_dictval);
    cx_add_method(f, "imageBufferValue", (void *)fv_ival_img);
    cx_add_method(f, "isEqualToFeatureValue:", (void *)fv_equal);
    cx_add_method(f, "isEqual:", (void *)fv_equal);
    cx_add_method(f, "hash", (void *)fv_hash);
    cx_add_method(f, "copy", (void *)fv_copy);
    cx_add_method(f, "copyWithZone:", (void *)fv_copyz);
    cx_add_method(f, "description", (void *)fv_desc);

    cx_class_t *m = cx_class_named("MLModel");
    if (m) {
        cx_add_cmethod(m, "modelWithContentsOfURL:error:", (void *)mdl_with_url);
        cx_add_cmethod(m, "modelWithContentsOfURL:configuration:error:", (void *)mdl_with_url_cfg);
        cx_add_cmethod(m, "loadContentsOfURL:configuration:completionHandler:", (void *)mdl_load_url);
        cx_add_cmethod(m, "loadModelAsset:configuration:completionHandler:", (void *)mdl_load_asset);
        cx_add_cmethod(m, "compileModelAtURL:error:", (void *)mdl_compile);
        cx_add_cmethod(m, "compileModelAtURL:completionHandler:", (void *)mdl_compile_async);
        cx_add_method(m, "predictionFromFeatures:error:", (void *)mdl_predict_noopt);
        cx_add_method(m, "predictionFromFeatures:options:error:", (void *)mdl_predict);
        cx_add_method(m, "predictionFromFeatures:usingState:options:error:", (void *)mdl_predict_state);
        cx_add_method(m, "predictionsFromBatch:options:error:", (void *)mdl_predict);
        cx_add_method(m, "newState", (void *)mdl_new_state);
    }
}
