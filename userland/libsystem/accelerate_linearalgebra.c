/*
 * mOS libSystem — Accelerate/vecLib LinearAlgebra (la_*): objetos de matriz, vetor e "splat" com contagem de
 * referência, status que se propaga pelos resultados e as operações dos headers de LinearAlgebra (aritmética,
 * produtos, normas, fatias, diagonais e la_solve).
 *
 * Os objetos são instâncias da classe OS_la_object (como no macOS, onde la_object_t é um OS_OBJECT), então
 * objc_retain/objc_release, o ARC e o Swift funcionam neles; la_retain/la_release são os mesmos.
 * A avaliação é imediata (o macOS adia até a leitura, mas o resultado observável é o mesmo). Os elementos ficam
 * em double; um objeto float arredonda cada resultado para float.
 * la_solve: quadrada -> eliminação gaussiana com pivotamento parcial (pivô nulo = LA_SINGULAR_ERROR); mais linhas
 * que colunas -> mínimos quadrados por QR de Householder; menos linhas -> solução de norma mínima (QR de A^T).
 * Código original do mOS (MIT).
 */
#include "foundation.h"
#include "libc.h"

cx_class_t *objc_allocateClassPair(cx_class_t *super, const char *name, u64 extra);
void objc_registerClassPair(cx_class_t *c);
BOOL class_addIvar(cx_class_t *c, const char *name, u64 size, u8 align, const char *types);
BOOL class_addMethod(cx_class_t *c, SEL s, IMP imp, const char *types);
IMP class_getMethodImplementation(cx_class_t *c, SEL s);
id class_createInstance(cx_class_t *c, u64 extra);
id objc_retain(id o);
void objc_release(id o);
double sqrt(double);

typedef unsigned long la_attribute_t, la_count_t, la_hint_t, la_norm_t;
typedef long la_status_t, la_index_t;
typedef unsigned int la_scalar_type_t;
typedef void (*la_deallocator_t)(void *ptr);

#define LA_SUCCESS 0
#define LA_WARNING_POORLY_CONDITIONED 1000
#define LA_INTERNAL_ERROR (-1000)
#define LA_INVALID_PARAMETER_ERROR (-1001)
#define LA_DIMENSION_MISMATCH_ERROR (-1002)
#define LA_PRECISION_MISMATCH_ERROR (-1003)
#define LA_SINGULAR_ERROR (-1004)
#define LA_SLICE_OUT_OF_BOUNDS_ERROR (-1005)
#define LA_SCALAR_TYPE_FLOAT 0x8000u
#define LA_SCALAR_TYPE_DOUBLE 0x4000u
#define LA_L1_NORM 1
#define LA_L2_NORM 2
#define LA_LINF_NORM 3

enum { K_MAT = 1, K_SPLAT = 2 };
typedef struct la_obj {
    void *isa;
    int kind;
    unsigned prec;              /* LA_SCALAR_TYPE_* */
    la_status_t status;
    la_attribute_t attrs;
    unsigned long rows, cols;   /* matriz; um splat tem 0 x 0 */
    double *d;                  /* rows*cols por linha; splat: 1 valor. NULL num objeto com erro */
} la_obj;
typedef la_obj *la_object_t;

/* ---------------------------------------------------------------- a classe */
static cx_class_t *la_cls;
static IMP la_nsobject_dealloc;
static void la_dealloc(id self, SEL c) {
    la_obj *o = (la_obj *)self;
    free(o->d);
    o->d = 0;
    if (la_nsobject_dealloc) ((void (*)(id, SEL))la_nsobject_dealloc)(self, c);
}
static cx_class_t *la_class(void) {
    if (la_cls) return la_cls;
    cx_class_t *ns = cx_class_named("NSObject");
    la_nsobject_dealloc = ns ? class_getMethodImplementation(ns, sel_registerName("dealloc")) : 0;
    cx_class_t *k = objc_allocateClassPair(ns, "OS_la_object", 0);
    if (!k) k = cx_class_named("OS_la_object");
    else {
        class_addIvar(k, "_la", sizeof(la_obj) - 8, 3, "?");
        class_addMethod(k, sel_registerName("dealloc"), (IMP)la_dealloc, "v@:");
        objc_registerClassPair(k);
    }
    la_cls = k;
    return k;
}
static la_obj *la_new(int kind, unsigned prec, unsigned long rows, unsigned long cols, la_attribute_t attrs) {
    la_obj *o = (la_obj *)class_createInstance(la_class(), 0);
    if (!o) return 0;
    memset((u8 *)o + 8, 0, sizeof *o - 8);
    o->kind = kind; o->prec = prec; o->rows = rows; o->cols = cols; o->attrs = attrs;
    unsigned long n = kind == K_SPLAT ? 1 : rows * cols;
    o->d = calloc(n ? n : 1, sizeof(double));
    if (!o->d) o->status = LA_INTERNAL_ERROR;
    return o;
}
/* objeto de erro: guarda as dimensões (o to_buffer escreve NaN nelas) */
static la_obj *la_err(la_status_t st, unsigned long rows, unsigned long cols, unsigned prec) {
    la_obj *o = (la_obj *)class_createInstance(la_class(), 0);
    if (!o) return 0;
    memset((u8 *)o + 8, 0, sizeof *o - 8);
    o->kind = K_MAT; o->prec = prec ? prec : LA_SCALAR_TYPE_DOUBLE; o->rows = rows; o->cols = cols; o->status = st;
    return o;
}
static double rnd_to(const la_obj *o, double v) { return o->prec == LA_SCALAR_TYPE_FLOAT ? (double)(float)v : v; }
static void la_fix(la_obj *o) {
    if (o && o->d && o->prec == LA_SCALAR_TYPE_FLOAT) {
        unsigned long n = o->kind == K_SPLAT ? 1 : o->rows * o->cols;
        for (unsigned long i = 0; i < n; i++) o->d[i] = (double)(float)o->d[i];
    }
}
static int is_mat(const la_obj *o) { return o && o->kind == K_MAT; }
static int is_vec(const la_obj *o) { return is_mat(o) && (o->rows == 1 || o->cols == 1); }
static unsigned long vlen(const la_obj *o) { return !is_mat(o) ? 0 : o->rows == 1 ? o->cols : o->cols == 1 ? o->rows : 0; }
/* status herdado: erro vence aviso */
static la_status_t la_inherit(const la_obj *a, const la_obj *b) {
    la_status_t s = LA_SUCCESS;
    if (a && a->status < 0) return a->status;
    if (b && b->status < 0) return b->status;
    if (a && a->status > s) s = a->status;
    if (b && b->status > s) s = b->status;
    return s;
}

/* ---------------------------------------------------------------- objeto */
la_object_t la_retain(la_object_t o) { return (la_object_t)objc_retain((id)o); }
void la_release(la_object_t o) { objc_release((id)o); }
void la_add_attributes(la_object_t o, la_attribute_t a) { if (o) o->attrs |= a; }
void la_remove_attributes(la_object_t o, la_attribute_t a) { if (o) o->attrs &= ~a; }
la_status_t la_status(la_object_t o) { return o ? o->status : LA_INVALID_PARAMETER_ERROR; }

/* ---------------------------------------------------------------- criação */
static la_object_t from_buf(const float *fb, const double *db, la_count_t rows, la_count_t cols, la_count_t stride, la_attribute_t attrs) {
    unsigned prec = fb ? LA_SCALAR_TYPE_FLOAT : LA_SCALAR_TYPE_DOUBLE;
    if ((!fb && !db) || !rows || !cols || stride < cols) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, prec);
    la_obj *o = la_new(K_MAT, prec, rows, cols, attrs);
    if (!o || o->status) return o;
    for (unsigned long r = 0; r < rows; r++)
        for (unsigned long c = 0; c < cols; c++) o->d[r * cols + c] = fb ? (double)fb[r * stride + c] : db[r * stride + c];
    return o;
}
la_object_t la_matrix_from_float_buffer(const float *b, la_count_t rows, la_count_t cols, la_count_t stride, la_hint_t hint, la_attribute_t attrs) {
    (void)hint; return from_buf(b, 0, rows, cols, stride, attrs);
}
la_object_t la_matrix_from_double_buffer(const double *b, la_count_t rows, la_count_t cols, la_count_t stride, la_hint_t hint, la_attribute_t attrs) {
    (void)hint; return from_buf(0, b, rows, cols, stride, attrs);
}
/* a posse do buffer passa ao objeto: copiamos e devolvemos o buffer ao deallocator na hora */
la_object_t la_matrix_from_float_buffer_nocopy(float *b, la_count_t rows, la_count_t cols, la_count_t stride, la_hint_t hint, la_deallocator_t dealloc, la_attribute_t attrs) {
    (void)hint; la_object_t o = from_buf(b, 0, rows, cols, stride, attrs); if (b && dealloc) dealloc(b); return o;
}
la_object_t la_matrix_from_double_buffer_nocopy(double *b, la_count_t rows, la_count_t cols, la_count_t stride, la_hint_t hint, la_deallocator_t dealloc, la_attribute_t attrs) {
    (void)hint; la_object_t o = from_buf(0, b, rows, cols, stride, attrs); if (b && dealloc) dealloc(b); return o;
}
la_object_t la_identity_matrix(la_count_t n, la_scalar_type_t type, la_attribute_t attrs) {
    if (!n || (type != LA_SCALAR_TYPE_FLOAT && type != LA_SCALAR_TYPE_DOUBLE)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, type);
    la_obj *o = la_new(K_MAT, type, n, n, attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < n; i++) o->d[i * n + i] = 1;
    return o;
}
la_object_t la_splat_from_float(float v, la_attribute_t attrs) { la_obj *o = la_new(K_SPLAT, LA_SCALAR_TYPE_FLOAT, 0, 0, attrs); if (o && o->d) o->d[0] = v; return o; }
la_object_t la_splat_from_double(double v, la_attribute_t attrs) { la_obj *o = la_new(K_SPLAT, LA_SCALAR_TYPE_DOUBLE, 0, 0, attrs); if (o && o->d) o->d[0] = v; return o; }
static la_object_t splat_of(const la_obj *src, double v) {
    la_obj *o = la_new(K_SPLAT, src->prec, 0, 0, src->attrs);
    if (o && o->d) { o->d[0] = v; o->status = src->status > 0 ? src->status : 0; }
    return o;
}
la_object_t la_splat_from_vector_element(la_object_t v, la_index_t i) {
    if (!is_mat(v) || (v->status >= 0 && !is_vec(v))) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, v ? v->prec : 0);
    if (v->status < 0) return la_err(v->status, 0, 0, v->prec);
    unsigned long n = vlen(v);
    if (i < 0) i += (la_index_t)n;          /* índice negativo conta do fim */
    if (i < 0 || (unsigned long)i >= n) return la_err(LA_SLICE_OUT_OF_BOUNDS_ERROR, 0, 0, v->prec);
    return splat_of(v, v->d[i]);
}
la_object_t la_splat_from_matrix_element(la_object_t m, la_index_t r, la_index_t c) {
    if (!is_mat(m)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, m ? m->prec : 0);
    if (m->status < 0) return la_err(m->status, 0, 0, m->prec);
    if (r < 0) r += (la_index_t)m->rows;
    if (c < 0) c += (la_index_t)m->cols;
    if (r < 0 || c < 0 || (unsigned long)r >= m->rows || (unsigned long)c >= m->cols) return la_err(LA_SLICE_OUT_OF_BOUNDS_ERROR, 0, 0, m->prec);
    return splat_of(m, m->d[r * m->cols + c]);
}
la_object_t la_matrix_from_splat(la_object_t s, la_count_t rows, la_count_t cols) {
    if (!s || s->kind != K_SPLAT || !rows || !cols) return la_err(s && s->status < 0 ? s->status : LA_INVALID_PARAMETER_ERROR, rows, cols, s ? s->prec : 0);
    if (s->status < 0) return la_err(s->status, rows, cols, s->prec);
    la_obj *o = la_new(K_MAT, s->prec, rows, cols, s->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < rows * cols; i++) o->d[i] = s->d[0];
    o->status = s->status;
    return o;
}
la_object_t la_vector_from_splat(la_object_t s, la_count_t n) { return la_matrix_from_splat(s, n, 1); }

/* ---------------------------------------------------------------- leitura */
la_count_t la_matrix_rows(la_object_t m) { return is_mat(m) && m->status >= 0 ? m->rows : 0; }
la_count_t la_matrix_cols(la_object_t m) { return is_mat(m) && m->status >= 0 ? m->cols : 0; }
la_count_t la_vector_length(la_object_t v) { return v && v->status >= 0 ? vlen(v) : 0; }
static la_status_t to_buf(float *fb, double *db, unsigned long stride, la_object_t m) {
    if (!is_mat(m) || (!fb && !db)) return LA_INVALID_PARAMETER_ERROR;
    for (unsigned long r = 0; r < m->rows; r++)
        for (unsigned long c = 0; c < m->cols; c++) {
            double v = (m->status < 0 || !m->d) ? __builtin_nan("") : m->d[r * m->cols + c];
            if (fb) fb[r * stride + c] = (float)v; else db[r * stride + c] = v;
        }
    return m->status;
}
la_status_t la_matrix_to_float_buffer(float *b, la_count_t stride, la_object_t m) {
    if (is_mat(m) && stride < m->cols) return LA_INVALID_PARAMETER_ERROR;
    return to_buf(b, 0, stride, m);
}
la_status_t la_matrix_to_double_buffer(double *b, la_count_t stride, la_object_t m) {
    if (is_mat(m) && stride < m->cols) return LA_INVALID_PARAMETER_ERROR;
    return to_buf(0, b, stride, m);
}
static la_status_t vec_to_buf(float *fb, double *db, la_index_t stride, la_object_t v) {
    if (!is_vec(v) || (!fb && !db) || stride <= 0) return LA_INVALID_PARAMETER_ERROR;
    unsigned long n = vlen(v);
    for (unsigned long i = 0; i < n; i++) {
        double x = (v->status < 0 || !v->d) ? __builtin_nan("") : v->d[i];
        if (fb) fb[i * stride] = (float)x; else db[i * stride] = x;
    }
    return v->status;
}
la_status_t la_vector_to_float_buffer(float *b, la_index_t stride, la_object_t v) { return vec_to_buf(b, 0, stride, v); }
la_status_t la_vector_to_double_buffer(double *b, la_index_t stride, la_object_t v) { return vec_to_buf(0, b, stride, v); }

/* ---------------------------------------------------------------- fatias, linhas, colunas e diagonais */
la_object_t la_matrix_slice(la_object_t m, la_index_t r0, la_index_t c0, la_index_t rs, la_index_t cs, la_count_t nr, la_count_t nc) {
    if (!is_mat(m) || !nr || !nc) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, m ? m->prec : 0);
    if (m->status < 0) return la_err(m->status, nr, nc, m->prec);
    la_index_t rl = r0 + (la_index_t)(nr - 1) * rs, cl = c0 + (la_index_t)(nc - 1) * cs;
    if (r0 < 0 || c0 < 0 || rl < 0 || cl < 0 || (unsigned long)r0 >= m->rows || (unsigned long)rl >= m->rows ||
        (unsigned long)c0 >= m->cols || (unsigned long)cl >= m->cols)
        return la_err(LA_SLICE_OUT_OF_BOUNDS_ERROR, nr, nc, m->prec);
    la_obj *o = la_new(K_MAT, m->prec, nr, nc, m->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < nr; i++)
        for (unsigned long j = 0; j < nc; j++) o->d[i * nc + j] = m->d[(r0 + (la_index_t)i * rs) * (la_index_t)m->cols + c0 + (la_index_t)j * cs];
    o->status = m->status;
    return o;
}
la_object_t la_vector_slice(la_object_t v, la_index_t first, la_index_t stride, la_count_t n) {
    if (!is_vec(v) || !n) return la_err(v && v->status < 0 ? v->status : LA_INVALID_PARAMETER_ERROR, 0, 0, v ? v->prec : 0);
    if (v->status < 0) return la_err(v->status, n, 1, v->prec);
    unsigned long len = vlen(v);
    la_index_t last = first + (la_index_t)(n - 1) * stride;
    if (first < 0 || last < 0 || (unsigned long)first >= len || (unsigned long)last >= len) return la_err(LA_SLICE_OUT_OF_BOUNDS_ERROR, n, 1, v->prec);
    int row = v->rows == 1 && v->cols != 1;
    la_obj *o = la_new(K_MAT, v->prec, row ? 1 : n, row ? n : 1, v->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < n; i++) o->d[i] = v->d[first + (la_index_t)i * stride];
    o->status = v->status;
    return o;
}
la_object_t la_vector_from_matrix_row(la_object_t m, la_count_t r) {
    if (!is_mat(m) || (m->status >= 0 && r >= m->rows)) return la_err(m && m->status < 0 ? m->status : LA_INVALID_PARAMETER_ERROR, 0, 0, m ? m->prec : 0);
    if (m->status < 0) return la_err(m->status, 1, m->cols, m->prec);
    la_obj *o = la_new(K_MAT, m->prec, 1, m->cols, m->attrs);
    if (!o || o->status) return o;
    memcpy(o->d, m->d + r * m->cols, sizeof(double) * m->cols);
    o->status = m->status;
    return o;
}
la_object_t la_vector_from_matrix_col(la_object_t m, la_count_t c) {
    if (!is_mat(m) || (m->status >= 0 && c >= m->cols)) return la_err(m && m->status < 0 ? m->status : LA_INVALID_PARAMETER_ERROR, 0, 0, m ? m->prec : 0);
    if (m->status < 0) return la_err(m->status, m->rows, 1, m->prec);
    la_obj *o = la_new(K_MAT, m->prec, m->rows, 1, m->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < m->rows; i++) o->d[i] = m->d[i * m->cols + c];
    o->status = m->status;
    return o;
}
la_object_t la_vector_from_matrix_diagonal(la_object_t m, la_index_t k) {
    if (!is_mat(m)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, m ? m->prec : 0);
    if (m->status < 0) return la_err(m->status, 0, 0, m->prec);
    long rows = (long)m->rows, cols = (long)m->cols;
    long n = k >= 0 ? (rows < cols - k ? rows : cols - k) : (rows + k < cols ? rows + k : cols);
    if (n <= 0) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, m->prec);
    la_obj *o = la_new(K_MAT, m->prec, (unsigned long)n, 1, m->attrs);
    if (!o || o->status) return o;
    for (long i = 0; i < n; i++) o->d[i] = k >= 0 ? m->d[i * cols + i + k] : m->d[(i - k) * cols + i];
    o->status = m->status;
    return o;
}
la_object_t la_diagonal_matrix_from_vector(la_object_t v, la_index_t k) {
    if (!is_vec(v)) return la_err(v && v->status < 0 ? v->status : LA_INVALID_PARAMETER_ERROR, 0, 0, v ? v->prec : 0);
    unsigned long n = vlen(v), ak = (unsigned long)(k < 0 ? -k : k), sz = n + ak;
    if (v->status < 0) return la_err(v->status, sz, sz, v->prec);
    la_obj *o = la_new(K_MAT, v->prec, sz, sz, v->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < n; i++) { if (k >= 0) o->d[i * sz + i + ak] = v->d[i]; else o->d[(i + ak) * sz + i] = v->d[i]; }
    o->status = v->status;
    return o;
}

/* ---------------------------------------------------------------- aritmética */
la_object_t la_transpose(la_object_t m) {
    if (!is_mat(m)) return la_err(m && m->status < 0 ? m->status : LA_INVALID_PARAMETER_ERROR, 0, 0, m ? m->prec : 0);
    if (m->status < 0) return la_err(m->status, m->cols, m->rows, m->prec);
    la_obj *o = la_new(K_MAT, m->prec, m->cols, m->rows, m->attrs);
    if (!o || o->status) return o;
    for (unsigned long r = 0; r < m->rows; r++)
        for (unsigned long c = 0; c < m->cols; c++) o->d[c * m->rows + r] = m->d[r * m->cols + c];
    o->status = m->status;
    return o;
}
static la_object_t scale(la_object_t m, double s, unsigned prec) {
    if (!is_mat(m)) return la_err(m && m->status < 0 ? m->status : LA_INVALID_PARAMETER_ERROR, 0, 0, prec);
    if (m->status < 0) return la_err(m->status, m->rows, m->cols, m->prec);
    if (m->prec != prec) return la_err(LA_PRECISION_MISMATCH_ERROR, m->rows, m->cols, m->prec);
    la_obj *o = la_new(K_MAT, m->prec, m->rows, m->cols, m->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < m->rows * m->cols; i++) o->d[i] = m->d[i] * s;
    la_fix(o);
    o->status = m->status;
    return o;
}
la_object_t la_scale_with_float(la_object_t m, float s) { return scale(m, s, LA_SCALAR_TYPE_FLOAT); }
la_object_t la_scale_with_double(la_object_t m, double s) { return scale(m, s, LA_SCALAR_TYPE_DOUBLE); }

/* dois operandos elemento a elemento; um pode ser splat. op: 0 soma, 1 diferença, 2 produto */
static la_object_t elementwise(la_object_t a, la_object_t b, int op) {
    if (!a || !b || (a->kind == K_SPLAT && b->kind == K_SPLAT)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, a ? a->prec : 0);
    const la_obj *shape = a->kind == K_SPLAT ? b : a;
    la_status_t st = la_inherit(a, b);
    if (st < 0) return la_err(st, shape->rows, shape->cols, shape->prec);
    if (a->prec != b->prec) return la_err(LA_PRECISION_MISMATCH_ERROR, shape->rows, shape->cols, shape->prec);
    unsigned long rows = shape->rows, cols = shape->cols;
    if (a->kind == K_MAT && b->kind == K_MAT && (a->rows != b->rows || a->cols != b->cols)) {
        if (is_vec(a) && is_vec(b) && vlen(a) == vlen(b)) { rows = vlen(a); cols = 1; }   /* 1xn com nx1: vira nx1 */
        else return la_err(LA_DIMENSION_MISMATCH_ERROR, 0, 0, a->prec);
    }
    la_obj *o = la_new(K_MAT, a->prec, rows, cols, a->attrs | b->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < rows * cols; i++) {
        double x = a->kind == K_SPLAT ? a->d[0] : a->d[i], y = b->kind == K_SPLAT ? b->d[0] : b->d[i];
        o->d[i] = op == 0 ? x + y : op == 1 ? x - y : x * y;
    }
    la_fix(o);
    o->status = st;
    return o;
}
la_object_t la_sum(la_object_t a, la_object_t b) { return elementwise(a, b, 0); }
la_object_t la_difference(la_object_t a, la_object_t b) { return elementwise(a, b, 1); }
la_object_t la_elementwise_product(la_object_t a, la_object_t b) { return elementwise(a, b, 2); }

la_object_t la_inner_product(la_object_t a, la_object_t b) {
    if (!a || !b || (a->kind == K_SPLAT && b->kind == K_SPLAT)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, a ? a->prec : 0);
    la_status_t st = la_inherit(a, b);
    if (st < 0) return la_err(st, 1, 1, a->prec);
    if ((a->kind == K_MAT && !is_vec(a)) || (b->kind == K_MAT && !is_vec(b))) return la_err(LA_INVALID_PARAMETER_ERROR, 1, 1, a->prec);
    if (a->prec != b->prec) return la_err(LA_PRECISION_MISMATCH_ERROR, 1, 1, a->prec);
    unsigned long n = a->kind == K_SPLAT ? vlen(b) : vlen(a);
    if (a->kind == K_MAT && b->kind == K_MAT && vlen(a) != vlen(b)) return la_err(LA_DIMENSION_MISMATCH_ERROR, 1, 1, a->prec);
    la_obj *o = la_new(K_MAT, a->prec, 1, 1, a->attrs | b->attrs);
    if (!o || o->status) return o;
    double s = 0;
    for (unsigned long i = 0; i < n; i++) s += (a->kind == K_SPLAT ? a->d[0] : a->d[i]) * (b->kind == K_SPLAT ? b->d[0] : b->d[i]);
    o->d[0] = rnd_to(o, s);
    o->status = st;
    return o;
}
la_object_t la_outer_product(la_object_t a, la_object_t b) {
    if (!is_mat(a) || !is_mat(b)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, a ? a->prec : 0);
    la_status_t st = la_inherit(a, b);
    unsigned long m = vlen(a), n = vlen(b);
    if (st < 0) return la_err(st, m, n, a->prec);
    if (!is_vec(a) || !is_vec(b)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, a->prec);
    if (a->prec != b->prec) return la_err(LA_PRECISION_MISMATCH_ERROR, m, n, a->prec);
    la_obj *o = la_new(K_MAT, a->prec, m, n, a->attrs | b->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < m; i++) for (unsigned long j = 0; j < n; j++) o->d[i * n + j] = a->d[i] * b->d[j];
    la_fix(o);
    o->status = st;
    return o;
}
/* splat à esquerda = vetor 1 x rows(B); à direita = vetor cols(A) x 1. Transposição implícita de vetores
 * quando as dimensões só batem assim (regras do header). */
la_object_t la_matrix_product(la_object_t a, la_object_t b) {
    if (!a || !b || (a->kind == K_SPLAT && b->kind == K_SPLAT)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, a ? a->prec : 0);
    la_status_t st = la_inherit(a, b);
    if (st < 0) return la_err(st, 0, 0, a->prec);
    if (a->prec != b->prec) return la_err(LA_PRECISION_MISMATCH_ERROR, 0, 0, a->prec);
    unsigned long ar = a->kind == K_SPLAT ? 1 : a->rows, ac = a->kind == K_SPLAT ? b->rows : a->cols;
    unsigned long br = b->kind == K_SPLAT ? ac : b->rows, bc = b->kind == K_SPLAT ? 1 : b->cols;
    int ta = 0, tb = 0;
    if (ac == br) {}
    else if (ac == 1 && ar == br) { ta = 1; }
    else if (br == 1 && ac == bc) { tb = 1; }
    else return la_err(LA_DIMENSION_MISMATCH_ERROR, 0, 0, a->prec);
    unsigned long m = ta ? ac : ar, k = ta ? ar : ac, n = tb ? br : bc;
    la_obj *o = la_new(K_MAT, a->prec, m, n, a->attrs | b->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < m; i++)
        for (unsigned long j = 0; j < n; j++) {
            double s = 0;
            for (unsigned long p = 0; p < k; p++) {
                double x = a->kind == K_SPLAT ? a->d[0] : ta ? a->d[p * a->cols + i] : a->d[i * a->cols + p];
                double y = b->kind == K_SPLAT ? b->d[0] : tb ? b->d[j * b->cols + p] : b->d[p * b->cols + j];
                s += x * y;
            }
            o->d[i * n + j] = s;
        }
    la_fix(o);
    o->status = st;
    return o;
}

/* ---------------------------------------------------------------- normas */
static double norm_of(la_object_t v, la_norm_t kind) {
    if (!is_mat(v) || v->status < 0 || !v->d) return __builtin_nan("");
    unsigned long n = v->rows * v->cols;
    double s = 0;
    if (kind == LA_L1_NORM) { for (unsigned long i = 0; i < n; i++) s += v->d[i] < 0 ? -v->d[i] : v->d[i]; return s; }
    if (kind == LA_LINF_NORM) { for (unsigned long i = 0; i < n; i++) { double a = v->d[i] < 0 ? -v->d[i] : v->d[i]; if (a > s) s = a; } return s; }
    if (kind == LA_L2_NORM) {
        double big = 0;   /* escala para não estourar */
        for (unsigned long i = 0; i < n; i++) { double a = v->d[i] < 0 ? -v->d[i] : v->d[i]; if (a > big) big = a; }
        if (big == 0) return 0;
        for (unsigned long i = 0; i < n; i++) { double t = v->d[i] / big; s += t * t; }
        return big * sqrt(s);
    }
    return __builtin_nan("");
}
float la_norm_as_float(la_object_t v, la_norm_t kind) { return (float)norm_of(v, kind); }
double la_norm_as_double(la_object_t v, la_norm_t kind) { return norm_of(v, kind); }
la_object_t la_normalized_vector(la_object_t v, la_norm_t kind) {
    if (!is_mat(v) || (kind != LA_L1_NORM && kind != LA_L2_NORM && kind != LA_LINF_NORM))
        return la_err(v && v->status < 0 ? v->status : LA_INVALID_PARAMETER_ERROR, v ? v->rows : 0, v ? v->cols : 0, v ? v->prec : 0);
    if (v->status < 0) return la_err(v->status, v->rows, v->cols, v->prec);
    double nv = norm_of(v, kind);
    la_obj *o = la_new(K_MAT, v->prec, v->rows, v->cols, v->attrs);
    if (!o || o->status) return o;
    for (unsigned long i = 0; i < v->rows * v->cols; i++) o->d[i] = nv != 0 ? v->d[i] / nv : 0;
    la_fix(o);
    o->status = v->status;
    return o;
}

/* ---------------------------------------------------------------- sistemas lineares */
/* QR de Householder no lugar de a (m x n, m >= n, por linha). Guarda os vetores de reflexão abaixo da diagonal
 * em a e os escalares em beta; R fica no triângulo de cima. Devolve 0 se algum R[k][k] sair nulo. */
static int house_qr(double *a, unsigned long m, unsigned long n, double *beta) {
    int ok = 1;
    for (unsigned long k = 0; k < n; k++) {
        double nrm = 0;
        for (unsigned long i = k; i < m; i++) nrm += a[i * n + k] * a[i * n + k];
        nrm = sqrt(nrm);
        if (nrm == 0) { beta[k] = 0; ok = 0; continue; }
        double alpha = a[k * n + k] > 0 ? -nrm : nrm, v0 = a[k * n + k] - alpha;
        /* v = [v0, a[k+1..m-1][k]]; beta = 2 / (v^T v) */
        double vtv = v0 * v0;
        for (unsigned long i = k + 1; i < m; i++) vtv += a[i * n + k] * a[i * n + k];
        beta[k] = vtv != 0 ? 2.0 / vtv : 0;
        for (unsigned long j = k + 1; j < n; j++) {
            double s = v0 * a[k * n + j];
            for (unsigned long i = k + 1; i < m; i++) s += a[i * n + k] * a[i * n + j];
            s *= beta[k];
            a[k * n + j] -= s * v0;
            for (unsigned long i = k + 1; i < m; i++) a[i * n + j] -= s * a[i * n + k];
        }
        a[k * n + k] = alpha;
        /* guarda v0 à parte: o diagonal agora é R[k][k]; os demais elementos de v já estão na coluna */
        beta[n + k] = v0;
        if (alpha == 0) ok = 0;
    }
    return ok;
}
/* aplica Q^T (dir=1) ou Q (dir=-1) à matriz b (m x k) */
static void house_apply(const double *a, unsigned long m, unsigned long n, const double *beta, double *b, unsigned long kc, int qt) {
    for (unsigned long t = 0; t < n; t++) {
        unsigned long k = qt ? t : n - 1 - t;
        if (beta[k] == 0) continue;
        double v0 = beta[n + k];
        for (unsigned long j = 0; j < kc; j++) {
            double s = v0 * b[k * kc + j];
            for (unsigned long i = k + 1; i < m; i++) s += a[i * n + k] * b[i * kc + j];
            s *= beta[k];
            b[k * kc + j] -= s * v0;
            for (unsigned long i = k + 1; i < m; i++) b[i * kc + j] -= s * a[i * n + k];
        }
    }
}
la_object_t la_solve(la_object_t A, la_object_t B) {
    if (!is_mat(A) || !is_mat(B)) return la_err(LA_INVALID_PARAMETER_ERROR, 0, 0, A ? A->prec : 0);
    la_status_t st = la_inherit(A, B);
    unsigned long m = A->rows, n = A->cols;
    int bvec = B->cols == 1 || (B->rows == 1 && B->cols == m && m != 1);
    unsigned long br = bvec ? vlen(B) : B->rows, kc = bvec ? 1 : B->cols;
    if (st < 0) return la_err(st, n, kc, A->prec);
    if (A->prec != B->prec) return la_err(LA_PRECISION_MISMATCH_ERROR, n, kc, A->prec);
    if (br != m) return la_err(LA_DIMENSION_MISMATCH_ERROR, n, kc, A->prec);
    double *a = malloc(sizeof(double) * m * n), *b = malloc(sizeof(double) * (m > n ? m : n) * kc);
    double *beta = malloc(sizeof(double) * 2 * (m > n ? m : n));
    if (!a || !b || !beta) { free(a); free(b); free(beta); return la_err(LA_INTERNAL_ERROR, n, kc, A->prec); }
    memset(b, 0, sizeof(double) * (m > n ? m : n) * kc);
    for (unsigned long i = 0; i < m; i++) for (unsigned long j = 0; j < kc; j++) b[i * kc + j] = bvec ? B->d[i] : B->d[i * B->cols + j];
    la_status_t res = LA_SUCCESS;
    if (m == n) {
        memcpy(a, A->d, sizeof(double) * m * n);
        for (unsigned long k = 0; k < n && res == LA_SUCCESS; k++) {
            unsigned long p = k; double best = 0;
            for (unsigned long i = k; i < n; i++) { double v = a[i * n + k] < 0 ? -a[i * n + k] : a[i * n + k]; if (v > best) { best = v; p = i; } }
            if (best == 0) { res = LA_SINGULAR_ERROR; break; }
            if (p != k) {
                for (unsigned long j = 0; j < n; j++) { double t = a[k * n + j]; a[k * n + j] = a[p * n + j]; a[p * n + j] = t; }
                for (unsigned long j = 0; j < kc; j++) { double t = b[k * kc + j]; b[k * kc + j] = b[p * kc + j]; b[p * kc + j] = t; }
            }
            for (unsigned long i = k + 1; i < n; i++) {
                double f = a[i * n + k] / a[k * n + k];
                if (f == 0) continue;
                for (unsigned long j = k; j < n; j++) a[i * n + j] -= f * a[k * n + j];
                for (unsigned long j = 0; j < kc; j++) b[i * kc + j] -= f * b[k * kc + j];
            }
        }
        if (res == LA_SUCCESS)
            for (unsigned long t = n; t-- > 0;)
                for (unsigned long j = 0; j < kc; j++) {
                    double s = b[t * kc + j];
                    for (unsigned long q = t + 1; q < n; q++) s -= a[t * n + q] * b[q * kc + j];
                    b[t * kc + j] = s / a[t * n + t];
                }
    } else if (m > n) {
        memcpy(a, A->d, sizeof(double) * m * n);
        if (!house_qr(a, m, n, beta)) res = LA_SINGULAR_ERROR;
        else {
            house_apply(a, m, n, beta, b, kc, 1);
            for (unsigned long t = n; t-- > 0;)
                for (unsigned long j = 0; j < kc; j++) {
                    double s = b[t * kc + j];
                    for (unsigned long q = t + 1; q < n; q++) s -= a[t * n + q] * b[q * kc + j];
                    b[t * kc + j] = s / a[t * n + t];
                }
        }
    } else {
        /* A^T (n x m) = Q R; A = R^T Q^T; R^T y = B; x = Q [y; 0] */
        for (unsigned long i = 0; i < m; i++) for (unsigned long j = 0; j < n; j++) a[j * m + i] = A->d[i * n + j];
        if (!house_qr(a, n, m, beta)) res = LA_SINGULAR_ERROR;
        else {
            for (unsigned long t = 0; t < m; t++)
                for (unsigned long j = 0; j < kc; j++) {
                    double s = b[t * kc + j];
                    for (unsigned long q = 0; q < t; q++) s -= a[q * m + t] * b[q * kc + j];
                    b[t * kc + j] = s / a[t * m + t];
                }
            for (unsigned long t = m; t < n; t++) for (unsigned long j = 0; j < kc; j++) b[t * kc + j] = 0;
            house_apply(a, n, m, beta, b, kc, 0);
        }
    }
    la_obj *o = res == LA_SUCCESS ? la_new(K_MAT, A->prec, n, kc, A->attrs | B->attrs) : la_err(res, n, kc, A->prec);
    if (o && o->d && res == LA_SUCCESS) { memcpy(o->d, b, sizeof(double) * n * kc); la_fix(o); o->status = st; }
    free(a); free(b); free(beta);
    return o;
}
