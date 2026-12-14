/*
 * mOS — BNNS (Accelerate), onda 12: declarações internas compartilhadas pelos bnns_onda12_*.c.
 * Os tipos repetem o leiaute dos headers públicos do SDK (BNNS/bnns_structures.h e bnns_constants.h): mesmos campos,
 * mesma ordem, mesmos tamanhos. Os nomes têm o prefixo o12_ para não colidir com nada do libSystem.
 * Código original (MIT).
 */
#pragma once
#ifdef BNNS_HOST
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <sys/types.h>
#else
#include "libc.h"
#include <stdbool.h>
#endif

/* libm (musl no libSystem, a do sistema no teste de host) */
double exp(double), log(double), log1p(double), expm1(double), sqrt(double), pow(double, double), tanh(double),
    erf(double), sin(double), cos(double), tan(double), asin(double), acos(double), atan(double), sinh(double),
    cosh(double), asinh(double), acosh(double), atanh(double), exp2(double), log2(double), floor(double),
    ceil(double), round(double), trunc(double), fmod(double, double), fabs(double), atan2(double, double);

#define O12_MAXD 8

/* ---- tipos públicos (mesmo leiaute do SDK) ---- */
typedef struct {
    uint32_t function;
    float alpha, beta;
    int32_t iscale, ioffset, ishift;
    const int32_t *iscale_per_channel, *ioffset_per_channel, *ishift_per_channel;
} o12_act;                                         /* BNNSActivation */

typedef struct {
    uint32_t flags, layout;
    size_t size[O12_MAXD], stride[O12_MAXD];
    void *data;
    uint32_t data_type;
    void *table_data;
    uint32_t table_data_type;
    float data_scale, data_bias;
} o12_nd;                                          /* BNNSNDArrayDescriptor */

typedef struct {
    uint32_t data_type;
    uint8_t rank;
    ssize_t shape[O12_MAXD], stride[O12_MAXD];
    void *data;
    size_t data_size_in_bytes;
    const char *name;
} o12_tensor;                                      /* BNNSTensor */

typedef struct {
    uint32_t flags;
    size_t n_threads;
    void *alloc_memory, *free_memory;
} o12_fparams;                                     /* BNNSFilterParameters */

typedef struct { o12_nd i, w, o, bias; o12_act act; size_t xs, ys, xd, yd, xp, yp, groups, pad[4]; } o12_p_conv;
typedef struct { o12_nd i, w, o, bias; o12_act act; } o12_p_fc;
typedef struct {
    o12_nd i, o, bias; o12_act act; uint32_t func;
    size_t kw, kh, xs, ys, xd, yd, xp, yp, pad[4];
} o12_p_pool;
typedef struct { o12_nd i, o; o12_act act; uint32_t axis_flags; } o12_p_act;
typedef struct { uint32_t function; o12_nd i, o; uint32_t reduction; } o12_p_loss;
typedef struct { uint32_t function; o12_nd i, o; uint32_t reduction; float k; } o12_p_loss1;   /* SoftmaxCE/SigmoidCE/Huber */
typedef struct {
    o12_nd i, o, beta, gamma, mmean, mvar;
    float momentum, epsilon;
    o12_act act;
    size_t num_groups, axis;
} o12_p_norm;
typedef struct { o12_nd i, o; float rate; uint32_t seed; uint8_t control; } o12_p_drop;
typedef struct { uint32_t func; void *campos; o12_act act; } o12_p_arit;
typedef struct { o12_nd in; uint32_t in_t; o12_nd out; uint32_t out_t; } o12_ar1;
typedef struct { o12_nd in1; uint32_t in1_t; o12_nd in2; uint32_t in2_t; o12_nd out; uint32_t out_t; } o12_ar2;
typedef struct {
    o12_nd in1; uint32_t in1_t; o12_nd in2; uint32_t in2_t; o12_nd in3; uint32_t in3_t; o12_nd out; uint32_t out_t;
} o12_ar3;
typedef struct { o12_nd i, o; size_t perm[O12_MAXD]; } o12_p_perm;
typedef struct { const char *op; float alpha, beta; o12_nd a, b, o; } o12_p_tc;
typedef struct { float alpha; o12_nd i, o; } o12_p_gram;
typedef struct { uint32_t method; o12_nd i, o; bool align_corners; } o12_p_resize;
typedef struct {
    bool normalized; float spatial_scale, extrapolation; uint32_t sampling, box_mode, method;
} o12_p_crop;
typedef struct {
    float alpha, beta; bool transA, transB, quadratic, a_is_w, b_is_w; o12_nd a, b, o;
} o12_p_mm;
typedef struct { o12_nd target, weights, bias; } o12_mha_proj;
typedef struct {
    o12_mha_proj q, k, v; bool add_zero_attn; o12_nd key_attn_bias, value_attn_bias; o12_mha_proj out;
    float dropout; uint32_t seed;
} o12_p_mha;
typedef struct { o12_nd i, o, w; uint32_t func; float epsilon; } o12_p_red;
typedef struct { o12_nd i, o; size_t pad[O12_MAXD][2]; uint32_t mode; uint32_t value; } o12_p_padding;
typedef struct { uint32_t flags; o12_nd i, o, dict; size_t padding_idx; float max_norm, norm_type; } o12_p_emb;
typedef struct { size_t axis_mask; uint32_t func; o12_nd i, o, scale, bias; } o12_p_quant;
typedef struct { o12_nd iw[2], hw, cw, b; o12_act act; } o12_lstm_gate;
typedef struct { o12_nd data, hidden, cell; } o12_lstm_data;
typedef struct {
    size_t input_size, hidden_size, batch_size, num_layers, seq_len; float dropout; uint32_t flags;
    o12_nd seq; o12_lstm_data in, out; o12_lstm_gate ig, fg, cg, og; o12_act hidden_act;
} o12_p_lstm;

/* ---- constantes (valores do bnns_constants.h) ---- */
#define O12_F16  0x10010u
#define O12_F32  0x10020u
#define O12_BF16 0x18010u
#define O12_I8   0x20008u
#define O12_I16  0x20010u
#define O12_I32  0x20020u
#define O12_I64  0x20040u
#define O12_U8   0x40008u
#define O12_U16  0x40010u
#define O12_U32  0x40020u
#define O12_U64  0x40040u
#define O12_BOOL 0x100008u
#define O12_FLOATBIT 0x10000u
#define O12_INTBIT   0x20000u
#define O12_UINTBIT  0x40000u
#define O12_IDXBIT   0x80000u
#define O12_MISCBIT  0x100000u

#define O12_L_VECTOR 0x10000u
#define O12_L_ROWMAJ 0x20000u
#define O12_L_COLMAJ 0x20001u
#define O12_L_CHW    0x30000u
#define O12_L_SNE    0x30001u
#define O12_L_NSE    0x30002u
#define O12_L_MHA_DHK 0x30003u
#define O12_L_OIHW   0x40000u
#define O12_L_OIHRWR 0x40001u
#define O12_L_IOHRWR 0x40002u
#define O12_L_PACK32 0x40010u
#define O12_L_SPARSE 0x21001u

#define O12_FLAG_ACUMULA 1u          /* BNNSNDArrayFlagBackpropAccumulate */
#define O12_FLAGS_CLIENTPTR 1u       /* BNNSFlagsUseClientPtr */

/* BNNSFilterType */
enum { O12_FT_CONV = 0, O12_FT_FC = 1, O12_FT_BATCHNORM = 2, O12_FT_INSTNORM = 3, O12_FT_LAYERNORM = 4,
       O12_FT_GROUPNORM = 5, O12_FT_TCONV = 6, O12_FT_QUANT = 7, O12_FT_ARIT = 8 };

/* ---- visão física de um descritor: dimensões do índice mais rápido para o mais lento ---- */
typedef struct { int n; size_t sz[O12_MAXD]; size_t st[O12_MAXD]; } o12_vis;

int o12_rank(uint32_t layout);
int o12_primeiro_maior(uint32_t layout);
int o12_vista(const o12_nd *d, o12_vis *v);           /* -1 se o layout não vale */
size_t o12_contagem(const o12_nd *d);                  /* número de elementos (0 se inválido) */
size_t o12_bits(uint32_t dt);                          /* bits por elemento (0 se inválido) */
size_t o12_extensao(const o12_nd *d);                  /* elementos até o último (com os passos), +1 */
size_t o12_bytes_de(uint32_t dt, size_t elems);        /* bytes de 'elems' elementos */
const void *o12_desloca(const void *p, uint32_t dt, size_t elems);
int o12_tipo_valido(uint32_t dt);
/* posição (em elementos) do i-ésimo elemento na ordem física */
size_t o12_pos(const o12_vis *v, size_t i);
/* leitura e escrita de um elemento, com escala/bias dos inteiros e tabela dos indexados */
double o12_le(const o12_nd *d, const void *base, size_t pos);
void o12_es(const o12_nd *d, void *base, size_t pos, double x);
/* carrega o tensor inteiro em float na ordem física (malloc); NULL se falhar */
float *o12_carrega(const o12_nd *d, const void *base);
/* grava v (ordem física) no tensor; acumula se o descritor pede (flags) e acum_ok */
int o12_grava(const o12_nd *d, void *base, const float *v, int acum_ok);
/* idem, com o tensor de gradiente (honra BNNSNDArrayFlagBackpropAccumulate) */
int o12_grava_delta(const o12_nd *d, void *base, const float *v);
/* inteiros crus (sem escala) */
int64_t o12_le_int(const o12_nd *d, const void *base, size_t pos);
void o12_es_int(const o12_nd *d, void *base, size_t pos, int64_t x);
/* descritor contíguo com os mesmos tamanhos */
void o12_contiguo(o12_nd *d);

/* ---- ativações ---- */
int o12_act_valida(uint32_t f);
int o12_act_elementar(uint32_t f);                     /* sem softmax/logsoftmax/gumbelmax/por canal */
float o12_act_f(const o12_act *a, float x, float alpha_c);
float o12_act_df(const o12_act *a, float x, float y, float alpha_c);   /* derivada em x (y = f(x)) */
/* aplica a ativação a n valores contíguos, organizados como 'canais' blocos de 'por_canal' (para o PReLU) */
void o12_act_vetor(const o12_act *a, float *v, size_t n, size_t por_canal, const float *alpha_c);
void o12_act_dvetor(const o12_act *a, const float *z, float *dz, size_t n, size_t por_canal, const float *alpha_c);
float o12_uniforme(uint64_t *estado);                  /* (0, 1) */

/* ---- filtros ---- */
#define O12_MAGIC 0x324F4E42u                          /* "BNO2" */
struct o12_filtro;
typedef int (*o12_ap_t)(struct o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os);
typedef int (*o12_ap2_t)(struct o12_filtro *f, size_t lote, const void *a, size_t as, const void *b, size_t bs,
                          void *out, size_t os);
typedef int (*o12_bk_t)(struct o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                         const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd);
typedef int (*o12_bk2_t)(struct o12_filtro *f, size_t lote, const void *a, size_t as, o12_nd *ad, size_t ads,
                          const void *b, size_t bs, o12_nd *bd_, size_t bds, const void *out, size_t os,
                          const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd);
typedef struct o12_filtro {
    uint32_t magic;
    int tipo;                                          /* O12_K_* */
    o12_ap_t ap;
    o12_ap2_t ap2;
    o12_bk_t bk;
    o12_bk2_t bk2;
    void (*fim)(struct o12_filtro *f);
    int (*apt)(struct o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os, bool treino);
    o12_nd *(*ponteiro)(struct o12_filtro *f, uint32_t alvo);
    const o12_nd *ent, *sai;                           /* descritores de uma amostra */
} o12_filtro;
enum { O12_K_ACT = 1, O12_K_FC, O12_K_CONV, O12_K_TCONV, O12_K_POOL, O12_K_NORM, O12_K_ARIT, O12_K_LOSS, O12_K_DROP,
       O12_K_EMB, O12_K_PAD, O12_K_PERM, O12_K_GRAM, O12_K_RESIZE, O12_K_RED, O12_K_TC, O12_K_FUSED, O12_K_MHA,
       O12_K_QUANT };
o12_filtro *o12_novo_filtro(size_t tam, int tipo);
o12_filtro *o12_filtro_de(void *f);                    /* NULL se não for um filtro desta onda */
/* cópia de um descritor de parâmetro: aponta para os dados do cliente ou para uma cópia própria */
int o12_copia_param(o12_nd *dst, const o12_nd *src, const o12_fparams *fp, void **dono);
int o12_cliente(const o12_fparams *fp);

/* ganchos chamados pelo bnns_matmul.c para os filtros desta onda */
void bnns_o12_destruir(void *f);
int bnns_o12_aplicar2(void *f, const void *a, const void *b, void *out);

/* camadas usadas pelo filtro composto (bnns_onda12_camadas.c) */
o12_filtro *o12_cria_conv(const o12_p_conv *p, const o12_fparams *fp, int transposta);
o12_filtro *o12_cria_fc(const o12_p_fc *p, const o12_fparams *fp);
o12_filtro *o12_cria_norm(uint32_t tipo, const o12_p_norm *p, const o12_fparams *fp);
o12_filtro *o12_cria_arit(const o12_p_arit *p, const o12_fparams *fp);
int o12_norm_treino(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os, bool treino);
int o12_norm_bk(o12_filtro *f, size_t lote, o12_nd *ind, size_t ids, const void *out, size_t os,
                const o12_nd *outd, size_t ods, o12_nd *betad, o12_nd *gammad);
int o12_arit_aplica(o12_filtro *f, size_t lote, size_t n, const void **in, const size_t *is, void *out, size_t os);
int o12_arit_bk(o12_filtro *f, size_t lote, size_t n, const void **in, const size_t *is, o12_nd **ind,
                const size_t *ids, const void *out, size_t os, o12_nd *outd, size_t ods);
size_t o12_saida_elems(o12_filtro *f);                 /* elementos de uma amostra da saída */
size_t o12_entrada_elems(o12_filtro *f);
const o12_nd *o12_desc_saida(o12_filtro *f);
const o12_nd *o12_desc_entrada(o12_filtro *f);
