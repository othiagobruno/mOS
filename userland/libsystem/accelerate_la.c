/*
 * mOS — LinearAlgebra.framework do Accelerate (la_object_t, API de 10.10, depreciada no macOS 11 mas ainda exportada):
 * matrizes de float/double por cópia ou sem cópia (nocopy, com deallocator), leitura de volta para buffer, produto,
 * transposta, soma, diferença, produto elemento a elemento e escala; la_status, la_matrix_rows/cols, la_retain/release.
 * No macOS os objetos são preguiçosos (a conta só roda na leitura); aqui a conta roda na criação, o que dá o mesmo
 * resultado observável. Erros viram objetos de erro, como no macOS: dimensão errada (LA_DIMENSION_MISMATCH_ERROR),
 * float misturado com double (LA_PRECISION_MISMATCH_ERROR), parâmetro inválido. Elementos guardados em double; nos
 * objetos de float cada resultado é arredondado para float, como a conta em float da Apple.
 * Os objetos são objetos ObjC (OS_OBJECT_USE_OBJC): o app solta com objc_release/ARC ou la_release.
 * Teste de host: tools/accelerate_la_test.c (-DMOS_HOST_TEST, sem o runtime ObjC). Código original do mOS (MIT).
 */
#include <stddef.h>

#define LA_SUCCESS 0
#define LA_INVALID_PARAMETER_ERROR (-1001)
#define LA_DIMENSION_MISMATCH_ERROR (-1002)
#define LA_PRECISION_MISMATCH_ERROR (-1003)
#define LA_SCALAR_TYPE_FLOAT 0x8000u
#define LA_SCALAR_TYPE_DOUBLE 0x4000u

typedef unsigned long la_count_t;
typedef long la_status_t;
typedef unsigned long la_hint_t;
typedef unsigned long la_attribute_t;
typedef void (*la_deallocator_t)(void *);

void *calloc(size_t n, size_t s);
void free(void *p);

typedef struct la_obj {
    void *isa;
    long status;
    unsigned type;              /* LA_SCALAR_TYPE_FLOAT / _DOUBLE */
    la_count_t rows, cols;
    double *v;                  /* rows x cols, linha-maior */
    void *owned;                /* buffer do nocopy */
    la_deallocator_t dealloc;
    la_attribute_t attr;
#ifdef MOS_HOST_TEST
    long refs;
#endif
} la_obj;

#ifdef MOS_HOST_TEST
static la_obj *la_alloc(void) { la_obj *o = calloc(1, sizeof *o); if (o) o->refs = 1; return o; }
static void la_free(la_obj *o) {
    if (o->dealloc && o->owned) o->dealloc(o->owned);
    free(o->v);
    free(o);
}
la_obj *la_retain(la_obj *o) { if (o) o->refs++; return o; }
void la_release(la_obj *o) { if (o && --o->refs == 0) la_free(o); }
#else
#include "foundation.h"
void cx_objc_boot(unsigned long long sects, unsigned long long n);
id objc_retain(id o);
void objc_release(id o);
static cx_class_t LA_c, LA_m;
static int la_ready;
static void la_dealloc(id s, SEL c) {
    la_obj *o = (la_obj *)s;
    if (o->dealloc && o->owned) o->dealloc(o->owned);
    o->owned = 0;
    free(o->v);
    o->v = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static la_obj *la_alloc(void) {
    if (!la_ready) {
        cx_objc_boot(0, 0);
        cx_class_t *ob = cx_class_named("NSObject");
        if (!ob) return 0;
        cx_define_class(&LA_c, &LA_m, "OS_la_object", ob, (u32)(sizeof(la_obj) - sizeof(void *)));
        cx_add_method(&LA_c, "dealloc", (void *)la_dealloc);
        la_ready = 1;
    }
    return (la_obj *)cx_alloc_instance(&LA_c);
}
la_obj *la_retain(la_obj *o) { return o ? (la_obj *)objc_retain((id)o) : 0; }
void la_release(la_obj *o) { if (o) objc_release((id)o); }
#endif

static la_obj *la_err(long st) {
    la_obj *o = la_alloc();
    if (o) { o->status = st; o->type = LA_SCALAR_TYPE_DOUBLE; }
    return o;
}
static la_obj *la_new(unsigned type, la_count_t r, la_count_t c) {
    if (!r || !c) return la_err(LA_INVALID_PARAMETER_ERROR);
    la_obj *o = la_alloc();
    if (!o) return 0;
    o->type = type;
    o->rows = r;
    o->cols = c;
    o->v = calloc(r * c, sizeof(double));
    if (!o->v) { o->status = LA_INVALID_PARAMETER_ERROR; o->rows = o->cols = 0; }
    return o;
}
static double rnd(const la_obj *o, double x) { return o->type == LA_SCALAR_TYPE_FLOAT ? (double)(float)x : x; }

la_status_t la_status(la_obj *o) { return o ? o->status : LA_INVALID_PARAMETER_ERROR; }
la_count_t la_matrix_rows(la_obj *o) { return o && !o->status ? o->rows : 0; }
la_count_t la_matrix_cols(la_obj *o) { return o && !o->status ? o->cols : 0; }
void la_add_attributes(la_obj *o, la_attribute_t a) { if (o) o->attr |= a; }
void la_remove_attributes(la_obj *o, la_attribute_t a) { if (o) o->attr &= ~a; }

/* a linha i começa em buf + i * stride; stride < cols é parâmetro inválido */
static la_obj *from_buf(const void *buf, int dbl, la_count_t r, la_count_t c, la_count_t stride, la_attribute_t attr) {
    if (!buf || stride < c) return la_err(LA_INVALID_PARAMETER_ERROR);
    la_obj *o = la_new(dbl ? LA_SCALAR_TYPE_DOUBLE : LA_SCALAR_TYPE_FLOAT, r, c);
    if (!o || o->status) return o;
    o->attr = attr;
    for (la_count_t i = 0; i < r; i++)
        for (la_count_t j = 0; j < c; j++)
            o->v[i * c + j] = dbl ? ((const double *)buf)[i * stride + j] : ((const float *)buf)[i * stride + j];
    return o;
}
la_obj *la_matrix_from_float_buffer(const float *b, la_count_t r, la_count_t c, la_count_t s, la_hint_t h, la_attribute_t a) {
    (void)h; return from_buf(b, 0, r, c, s, a);
}
la_obj *la_matrix_from_double_buffer(const double *b, la_count_t r, la_count_t c, la_count_t s, la_hint_t h, la_attribute_t a) {
    (void)h; return from_buf(b, 1, r, c, s, a);
}
/* sem cópia: o objeto fica dono do buffer e chama o deallocator (se houver) quando é solto */
la_obj *la_matrix_from_float_buffer_nocopy(float *b, la_count_t r, la_count_t c, la_count_t s, la_hint_t h, la_deallocator_t d, la_attribute_t a) {
    (void)h;
    la_obj *o = from_buf(b, 0, r, c, s, a);
    if (o && !o->status) { o->owned = b; o->dealloc = d; }
    return o;
}
la_obj *la_matrix_from_double_buffer_nocopy(double *b, la_count_t r, la_count_t c, la_count_t s, la_hint_t h, la_deallocator_t d, la_attribute_t a) {
    (void)h;
    la_obj *o = from_buf(b, 1, r, c, s, a);
    if (o && !o->status) { o->owned = b; o->dealloc = d; }
    return o;
}
static la_status_t to_buf(void *buf, int dbl, la_count_t stride, la_obj *o) {
    if (!o) return LA_INVALID_PARAMETER_ERROR;
    if (o->status < 0) return o->status;
    if (!buf || stride < o->cols) return LA_INVALID_PARAMETER_ERROR;
    if ((o->type == LA_SCALAR_TYPE_DOUBLE) != dbl) return LA_PRECISION_MISMATCH_ERROR;
    for (la_count_t i = 0; i < o->rows; i++)
        for (la_count_t j = 0; j < o->cols; j++) {
            if (dbl) ((double *)buf)[i * stride + j] = o->v[i * o->cols + j];
            else ((float *)buf)[i * stride + j] = (float)o->v[i * o->cols + j];
        }
    return o->status;
}
la_status_t la_matrix_to_float_buffer(float *b, la_count_t s, la_obj *o) { return to_buf(b, 0, s, o); }
la_status_t la_matrix_to_double_buffer(double *b, la_count_t s, la_obj *o) { return to_buf(b, 1, s, o); }

/* erro herdado dos operandos, depois precisão */
static la_obj *check2(la_obj *a, la_obj *b) {
    if (!a || !b) return la_err(LA_INVALID_PARAMETER_ERROR);
    if (a->status < 0) return la_err(a->status);
    if (b->status < 0) return la_err(b->status);
    if (a->type != b->type) return la_err(LA_PRECISION_MISMATCH_ERROR);
    return 0;
}
la_obj *la_transpose(la_obj *a) {
    if (!a) return la_err(LA_INVALID_PARAMETER_ERROR);
    if (a->status < 0) return la_err(a->status);
    la_obj *o = la_new(a->type, a->cols, a->rows);
    if (!o || o->status) return o;
    for (la_count_t i = 0; i < a->rows; i++)
        for (la_count_t j = 0; j < a->cols; j++) o->v[j * a->rows + i] = a->v[i * a->cols + j];
    return o;
}
la_obj *la_matrix_product(la_obj *a, la_obj *b) {
    la_obj *e = check2(a, b);
    if (e) return e;
    if (a->cols != b->rows) return la_err(LA_DIMENSION_MISMATCH_ERROR);
    la_obj *o = la_new(a->type, a->rows, b->cols);
    if (!o || o->status) return o;
    for (la_count_t i = 0; i < a->rows; i++)
        for (la_count_t j = 0; j < b->cols; j++) {
            double s = 0;
            for (la_count_t k = 0; k < a->cols; k++) s += a->v[i * a->cols + k] * b->v[k * b->cols + j];
            o->v[i * b->cols + j] = rnd(o, s);
        }
    return o;
}
static la_obj *elementwise(la_obj *a, la_obj *b, int op) {
    la_obj *e = check2(a, b);
    if (e) return e;
    if (a->rows != b->rows || a->cols != b->cols) return la_err(LA_DIMENSION_MISMATCH_ERROR);
    la_obj *o = la_new(a->type, a->rows, a->cols);
    if (!o || o->status) return o;
    for (la_count_t i = 0; i < a->rows * a->cols; i++) {
        double x = a->v[i], y = b->v[i];
        o->v[i] = rnd(o, op == 0 ? x + y : op == 1 ? x - y : x * y);
    }
    return o;
}
la_obj *la_sum(la_obj *a, la_obj *b) { return elementwise(a, b, 0); }
la_obj *la_difference(la_obj *a, la_obj *b) { return elementwise(a, b, 1); }
la_obj *la_elementwise_product(la_obj *a, la_obj *b) { return elementwise(a, b, 2); }
static la_obj *scale(la_obj *a, double k, unsigned type) {
    if (!a) return la_err(LA_INVALID_PARAMETER_ERROR);
    if (a->status < 0) return la_err(a->status);
    if (a->type != type) return la_err(LA_PRECISION_MISMATCH_ERROR);
    la_obj *o = la_new(a->type, a->rows, a->cols);
    if (!o || o->status) return o;
    for (la_count_t i = 0; i < a->rows * a->cols; i++) o->v[i] = rnd(o, a->v[i] * k);
    return o;
}
la_obj *la_scale_with_float(la_obj *a, float k) { return scale(a, k, LA_SCALAR_TYPE_FLOAT); }
la_obj *la_scale_with_double(la_obj *a, double k) { return scale(a, k, LA_SCALAR_TYPE_DOUBLE); }
la_obj *la_identity_matrix(la_count_t n, unsigned type, la_attribute_t attr) {
    if (type != LA_SCALAR_TYPE_FLOAT && type != LA_SCALAR_TYPE_DOUBLE) return la_err(LA_INVALID_PARAMETER_ERROR);
    la_obj *o = la_new(type, n, n);
    if (!o || o->status) return o;
    o->attr = attr;
    for (la_count_t i = 0; i < n; i++) o->v[i * n + i] = 1;
    return o;
}
