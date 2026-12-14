/* mOS libSystem — MetalPerformanceShaders (onda 14): declarações internas comuns aos arquivos mps_onda14_*.c.
 *
 * As classes de rede neural (MPSCNN*, MPSNN*, MPSRNN*, MPSMatrix* de NN) e de imagem (MPSImage*) calculam na CPU,
 * em float, na ordem do command buffer: o encode agenda um trabalho com um MTLSharedEvent (o listener roda quando o
 * commit chega ao comando de sinal, entre os outros comandos do mesmo buffer). As propriedades moram numa "bolsa"
 * associada ao objeto (as superclasses MPSKernel/MPSUnaryImageKernel do metal.c já têm o espaço de instância delas).
 */
#pragma once
#include "foundation.h"
#include "libc.h"
/* os nomes globais internos levam o prefixo mps14_ no binário, para não colidir com o resto do libSystem */
#define arr_at mps14_arr_at
#define arr_n mps14_arr_n
#define bg_copy_all mps14_bg_copy_all
#define bg_d mps14_bg_d
#define bg_f mps14_bg_f
#define bg_get mps14_bg_get
#define bg_get_b mps14_bg_get_b
#define bg_has mps14_bg_has
#define bg_o mps14_bg_o
#define bg_put mps14_bg_put
#define bg_set_b mps14_bg_set_b
#define bg_set_d mps14_bg_set_d
#define bg_set_f mps14_bg_set_f
#define bg_set_o mps14_bg_set_o
#define bg_set_u mps14_bg_set_u
#define bg_u mps14_bg_u
#define buf_f mps14_buf_f
#define dt_get mps14_dt_get
#define dt_set mps14_dt_set
#define dt_size mps14_dt_size
#define fl_get mps14_fl_get
#define fl_mut mps14_fl_mut
#define fl_set mps14_fl_set
#define geo_unary mps14_geo_unary
#define img_c mps14_img_c
#define img_desc mps14_img_desc
#define img_dev mps14_img_dev
#define img_fmt mps14_img_fmt
#define img_h mps14_img_h
#define img_load mps14_img_load
#define img_n mps14_img_n
#define img_new mps14_img_new
#define img_new_like mps14_img_new_like
#define img_store mps14_img_store
#define img_w mps14_img_w
#define mk mps14_mk
#define neuron_df mps14_neuron_df
#define neuron_f mps14_neuron_f
#define pad_method mps14_pad_method
#define pad_offset mps14_pad_offset
#define pad_out mps14_pad_out
#define tens_alloc mps14_tens_alloc
#define tens_free mps14_tens_free
#define tens_px mps14_tens_px
#define tex_h mps14_tex_h
#define tex_load mps14_tex_load
#define tex_load_lvl mps14_tex_load_lvl
#define tex_nc mps14_tex_nc
#define tex_store mps14_tex_store
#define tex_store_lvl mps14_tex_store_lvl
#define tex_w mps14_tex_w

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void objc_setAssociatedObject(id obj, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id obj, const void *key);
void *calloc(size_t n, size_t s);
void *malloc(size_t n);
void *realloc(void *p, size_t n);
void free(void *p);
float msl_h2f(u16 h);
u16 msl_f2h(float f);
double sqrt(double), exp(double), log(double), pow(double, double), fabs(double), floor(double), ceil(double),
       atan2(double, double), cos(double), sin(double);
float sqrtf(float), expf(float), logf(float), tanhf(float), powf(float, float), fabsf(float), floorf(float), ceilf(float),
      erff(float), log1pf(float), roundf(float);

#define MPSCLS(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);

/* ---------------------------------------------------------------- tipos do SDK */
typedef struct { i64 x, y, z; } mps_off_t;                         /* MPSOffset */
typedef struct { u64 w, h, d; } mtl_size_t;                        /* MTLSize, MTLOrigin, MPSImageCoordinate */
typedef struct { u64 x, y, z, w, h, d; } mtl_region_t;             /* MTLRegion */
typedef struct { u64 loc, len; } mps_range_t;                      /* NSRange */
typedef float v4f __attribute__((ext_vector_type(4)));            /* vector_float4 */
typedef struct { u64 n; BOOL alpha; v4f minv, maxv; } mps_hist_t; /* MPSImageHistogramInfo */
typedef struct { u64 maxk; float minthr; } mps_kpr_t;              /* MPSImageKeypointRangeInfo */
typedef struct { double x, y, z, w, h, d; } mps_region_t;          /* MPSRegion */
typedef struct { u64 off, n; } mps_rw_t;                           /* MPSImageReadWriteParams */
typedef union { id o; u64 u; u32 I; u16 H; BOOL B; float f; double d; u8 b[48]; } mv_t;

#define NOCLIP (~(u64)0)
#define FLT_MAXV 3.402823466e+38f

/* ---------------------------------------------------------------- bolsa de propriedades */
const char *mk(const char *s);                     /* chave canônica (o nome interno do seletor) */
mv_t *bg_get(id o, const char *k);                 /* 0 se a chave não foi gravada nem tem valor padrão */
void bg_put(id o, const char *k, char t, const mv_t *v);
u64 bg_u(id o, const char *k);
float bg_f(id o, const char *k);
double bg_d(id o, const char *k);
id bg_o(id o, const char *k);
int bg_has(id o, const char *k);
void bg_set_u(id o, const char *k, u64 v);
void bg_set_f(id o, const char *k, float v);
void bg_set_d(id o, const char *k, double v);
void bg_set_o(id o, const char *k, id v);           /* retém */
void bg_set_b(id o, const char *k, const void *p, int n);
void bg_get_b(id o, const char *k, void *p, int n);
void bg_copy_all(id from, id to);
#define BU(o, k) bg_u(o, mk(k))
#define BF(o, k) bg_f(o, mk(k))
#define BD(o, k) bg_d(o, mk(k))
#define BO(o, k) bg_o(o, mk(k))
#define SU(o, k, v) bg_set_u(o, mk(k), (u64)(v))
#define SF(o, k, v) bg_set_f(o, mk(k), (float)(v))
#define SD(o, k, v) bg_set_d(o, mk(k), (double)(v))
#define SO(o, k, v) bg_set_o(o, mk(k), (id)(v))

/* ganchos depois do init genérico: devolvem o objeto ou nil (argumento inválido) */
typedef id (*mps_hook_t)(id self, SEL sel);
void mps_hook(const char *cls, mps_hook_t h);
id mps_hook_super(id self, SEL sel, const char *cls);   /* roda o gancho da superclasse de cls */
cx_class_t *mps_cls(const char *n);
int mps_isa(id o, const char *cls);
id mps_new(const char *cls);                            /* alloc + bolsa, retido */
void mps_kernel_init(id k, id dev);                     /* -[MPSKernel initWithDevice:] */
id mps_arr(void);                                       /* NSMutableArray retido */
u64 arr_n(id a);
id arr_at(id a, u64 i);
id mps_nsdata(const void *p, u64 n);                    /* NSData autoliberado */

/* ---------------------------------------------------------------- imagens e tensores */
typedef struct { int n, h, w, c; float *p; } tens_t;   /* NHWC em float */
#define TI(t, b, y, x, ch) ((((u64)(b) * (u64)(t)->h + (u64)(y)) * (u64)(t)->w + (u64)(x)) * (u64)(t)->c + (u64)(ch))
int tens_alloc(tens_t *t, int n, int h, int w, int c);
void tens_free(tens_t *t);
float tens_px(const tens_t *t, int b, int y, int x, int ch, u64 edge);
int img_load(id img, u64 choff, u64 chmax, tens_t *t);   /* todos os numberOfImages; canais [choff, choff+chmax) */
int img_store(id img, const tens_t *t, u64 dfo, const mtl_region_t *clip);
id img_new(id dev, u64 fmt, u64 w, u64 h, u64 c, u64 n);         /* MPSImage retido */
id img_new_like(id dev, id desc);                                /* MPSImage de um MPSImageDescriptor */
id img_desc(u64 fmt, u64 w, u64 h, u64 c, u64 n);                /* MPSImageDescriptor autoliberado */
u64 img_w(id i);
u64 img_h(id i);
u64 img_c(id i);
u64 img_n(id i);
u64 img_fmt(id i);
id img_dev(id i);
/* texturas cruas (filtros MPSImage*): canais 1..4 em float */
int tex_load(id tex, tens_t *t);                         /* t->n = 1, t->c = 4 (RGBA) */
int tex_store(id tex, const tens_t *t, const mtl_region_t *clip);
u64 tex_w(id t);
int tex_nc(id t);
int tex_load_lvl(id tex, u64 lvl, tens_t *t);            /* um nível de mipmap */
int tex_store_lvl(id tex, u64 lvl, const tens_t *t, const mtl_region_t *clip);                                        /* canais do formato (0 se desconhecido) */
u64 tex_h(id t);

/* ---------------------------------------------------------------- execução na ordem do command buffer */
void mps_sched(id cb, void (*fn)(void *), void *arg);   /* fn(arg) quando o commit chegar aqui; fn libera arg */
id mps_cb_dev(id cb);

/* ---------------------------------------------------------------- kernels de rede */
enum { OPK_UNARY = 1, OPK_BINARY, OPK_GRAD, OPK_MULTI };
typedef struct mjob mjob_t;
typedef struct mps_op {
    int kind;
    /* tamanho do destino a partir das entradas: w, h, c (n = o da primeira entrada) */
    void (*shape)(id k, const tens_t *in, int nin, id state, int *w, int *h, int *c);
    void (*run)(mjob_t *j);
    /* estado de resultado (gradiente) para o encode com destinationState */
    id (*mkstate)(id k, id *src, int nsrc, id dst);
} mps_op_t;
#define MAXSRC 8
struct mjob {
    id k, dst, state, dstate, labels, cbuf;
    const mps_op_t *op;
    id src[MAXSRC];
    int nsrc;
    tens_t in[MAXSRC], out;
    mps_off_t off[MAXSRC];
    u64 edge[MAXSRC], sx[MAXSRC], sy[MAXSRC];
    mtl_region_t clip;
    u64 dfo;
    int skip_store;               /* o run gravou o destino por conta própria */
};
void mps_op(const char *cls, const mps_op_t *op);
const mps_op_t *mps_op_of(id k);
/* geometria das janelas: centro da janela na fonte para o pixel x do destino */
void pad_offset(id k, int in, int out, int kw, int dil, int stride, int axis, i64 *off);
int pad_out(id k, int in, int ke, int stride);
u64 pad_method(id k);
/* encode genérico a partir do C (nós do grafo, kernels compostos) */
void mps_encode_unary(id k, id cb, id src, id state, id dst);
void mps_encode_binary(id k, id cb, id a, id b, id state, id dst);
void mps_encode_grad(id k, id cb, id grad, id src, id state, id dst);
void mps_encode_multi(id k, id cb, id srcs, id dst);
id mps_dst_for(id k, id cb, id *src, int nsrc, id state);    /* aloca o destino que o kernel produziria (retido) */
id mps_state_new(const char *cls, id fwd, id src, id dst);    /* estado com o kernel de ida e as imagens */

/* ---------------------------------------------------------------- dados copiados dos inits (NSData na bolsa) */
void fl_set(id o, const char *k, const float *p, u64 n);   /* copia n floats (p nulo: zeros) */
const float *fl_get(id o, const char *k, u64 *n);          /* 0 se ausente */
float *fl_mut(id o, const char *k, u64 *n);                /* ponteiro gravável (NSMutableData) */
id mps_buf(id dev, const float *p, u64 n);                  /* MTLBuffer retido com n floats */
float *buf_f(id buf, u64 off, u64 *n);                       /* conteúdo de um MTLBuffer como floats */
int mps_conv_load(id k, id ds, int transpose);   /* pesos/viés/geometria de um MPSCNNConvolutionDataSource */
/* geometria de janela de um kernel unário: centro na fonte do pixel x do destino */
typedef struct { int kw, kh, sx, sy, dx, dy; i64 ox, oy; i64 cx0, cy0; } geo_t;
void geo_unary(mjob_t *j, geo_t *g);
static inline i64 geo_x(const geo_t *g, i64 x, int kx) { return g->ox + (x - g->cx0) * g->sx + (i64)(kx - g->kw / 2) * g->dx; }
static inline i64 geo_y(const geo_t *g, i64 y, int ky) { return g->oy + (y - g->cy0) * g->sy + (i64)(ky - g->kh / 2) * g->dy; }

/* ---------------------------------------------------------------- utilidades numéricas */
float neuron_f(int type, float a, float b, float c, const float *data, u64 ndata, int ch, float x);
float neuron_df(int type, float a, float b, float c, const float *data, u64 ndata, int ch, float x);
float mps_rand01(u64 *st);
float mps_bilin(const tens_t *t, int b, float fy, float fx, int c);   /* bilinear com borda clamp */
float mps_drop_mask(id k, int b, int y, int x, int c);               /* 0 ou 1/keepProbability */
id MTLCreateSystemDefaultDevice(void);
id mps_neuron_desc_of(id k);   /* MPSNNNeuronDescriptor equivalente ao neurônio (ou nil) */

/* ---------------------------------------------------------------- MPSVector e MPSMatrix (mps_onda14_treino.c) */
typedef struct { u8 *p; u64 n, vecs, vb, dt; } vec_t;                 /* n elementos por vetor, vb bytes entre vetores */
typedef struct { u8 *p; u64 rows, cols, mats, rb, mb, dt; } mx_t;
int mps_vec(id v, vec_t *o);
int mps_mx(id m, mx_t *o);
float dt_get(const u8 *p, u64 dt);                                     /* um elemento de MPSDataType */
void dt_set(u8 *p, u64 dt, float v);
u64 dt_size(u64 dt);
static inline float vec_get(const vec_t *v, u64 i) { return dt_get(v->p + i * dt_size(v->dt), v->dt); }
static inline void vec_set(const vec_t *v, u64 i, float x) { dt_set(v->p + i * dt_size(v->dt), v->dt, x); }
static inline float mx_get(const mx_t *m, u64 b, u64 r, u64 c) { return dt_get(m->p + b * m->mb + r * m->rb + c * dt_size(m->dt), m->dt); }
static inline void mx_set(const mx_t *m, u64 b, u64 r, u64 c, float x) { dt_set(m->p + b * m->mb + r * m->rb + c * dt_size(m->dt), m->dt, x); }
