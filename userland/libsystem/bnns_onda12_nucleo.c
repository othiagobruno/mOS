/*
 * mOS — BNNS (Accelerate), onda 12: núcleo. Descritores N-D (BNNSNDArrayDescriptor) com todos os tipos de dado do
 * header público (float 16/32, bfloat16, inteiros de 1 a 64 bits com escala e bias, indexados com tabela, booleano),
 * a visão física dos layouts (LastMajor e os nomeados: size[0] é o índice mais rápido; FirstMajor: o inverso), as
 * funções de ativação com as derivadas, o objeto de filtro com o despacho comum (BNNSFilterApply*, os retrocessos e
 * BNNSGetPointer), a camada de ativação/conversão e os utilitários de tamanho. A matemática segue as fórmulas dos
 * comentários de bnns_constants.h e bnns_structures.h; as contas são em float (acúmulo em double).
 * Código original (MIT).
 */
#include "bnns_onda12.h"

/* ================= layouts e tipos ================= */
int o12_rank(uint32_t layout) {
    int r = (int)((layout >> 16) & 0xF);
    return r >= 1 && r <= O12_MAXD ? r : 0;
}
int o12_primeiro_maior(uint32_t layout) { return (layout & 0x8000u) && (layout & 0x1u); }
static int o12_layout_valido(uint32_t L) {
    switch (L) {
    case 0x10000: case 0x18000: case 0x18001: case 0x20000: case 0x20001: case 0x28000: case 0x28001: case 0x21001:
    case 0x30000: case 0x30001: case 0x30002: case 0x30003: case 0x38000: case 0x38001:
    case 0x40000: case 0x40001: case 0x40002: case 0x40010: case 0x48000: case 0x48001:
    case 0x58000: case 0x58001: case 0x68000: case 0x68001: case 0x78000: case 0x78001: case 0x88000: case 0x88001:
        return 1;
    }
    return 0;
}
size_t BNNSDataLayoutGetRank(uint32_t layout) { return o12_layout_valido(layout) ? (size_t)o12_rank(layout) : 0; }

int o12_tipo_valido(uint32_t dt) {
    switch (dt) {
    case O12_F16: case O12_F32: case O12_BF16:
    case 0x20001: case 0x20002: case 0x20004: case O12_I8: case O12_I16: case O12_I32: case O12_I64:
    case 0x40001: case 0x40002: case 0x40003: case 0x40004: case 0x40006: case O12_U8: case O12_U16: case O12_U32:
    case O12_U64: case 0x80001: case 0x80002: case 0x80004: case 0x80008: case O12_BOOL:
        return 1;
    }
    return 0;
}
size_t o12_bits(uint32_t dt) { return o12_tipo_valido(dt) ? (dt & 0xFFu) : 0; }
size_t o12_bytes_de(uint32_t dt, size_t elems) { return (elems * o12_bits(dt) + 7) / 8; }
const void *o12_desloca(const void *p, uint32_t dt, size_t elems) {
    return p ? (const char *)p + (elems * o12_bits(dt)) / 8 : p;
}

int o12_vista(const o12_nd *d, o12_vis *v) {
    int r = o12_rank(d->layout);
    if (!r || !o12_layout_valido(d->layout)) return -1;
    int fm = o12_primeiro_maior(d->layout);
    v->n = r;
    for (int m = 0; m < r; m++) {
        size_t s = fm ? d->size[r - 1 - m] : d->size[m];
        v->sz[m] = s;
        v->st[m] = d->stride[m];
    }
    for (int m = 0; m < r; m++)
        if (!v->st[m]) v->st[m] = m ? v->st[m - 1] * (v->sz[m - 1] ? v->sz[m - 1] : 1) : 1;
    return 0;
}
size_t o12_contagem(const o12_nd *d) {
    o12_vis v;
    if (o12_vista(d, &v)) return 0;
    size_t n = 1;
    for (int m = 0; m < v.n; m++) n *= v.sz[m];
    return n;
}
size_t o12_extensao(const o12_nd *d) {
    o12_vis v;
    if (o12_vista(d, &v)) return 0;
    size_t e = 0;
    for (int m = 0; m < v.n; m++) {
        if (!v.sz[m]) return 0;
        e += (v.sz[m] - 1) * v.st[m];
    }
    return e + 1;
}
size_t o12_pos(const o12_vis *v, size_t i) {
    size_t p = 0;
    for (int m = 0; m < v->n; m++) {
        size_t s = v->sz[m] ? v->sz[m] : 1;
        p += (i % s) * v->st[m];
        i /= s;
    }
    return p;
}
void o12_contiguo(o12_nd *d) { for (int k = 0; k < O12_MAXD; k++) d->stride[k] = 0; }

/* float16 / bfloat16 */
static float o12_h2f(uint16_t h) {
    uint32_t s = (uint32_t)(h & 0x8000u) << 16, e = (h >> 10) & 0x1F, m = h & 0x3FF, b;
    if (e == 0) {
        if (!m) b = s;
        else { e = 127 - 15 + 1; while (!(m & 0x400)) { m <<= 1; e--; } m &= 0x3FF; b = s | (e << 23) | (m << 13); }
    } else if (e == 31) b = s | 0x7F800000u | (m << 13);
    else b = s | ((e + 112) << 23) | (m << 13);
    float f; memcpy(&f, &b, 4); return f;
}
static uint16_t o12_f2h(float f) {
    uint32_t b; memcpy(&b, &f, 4);
    uint32_t s = (b >> 16) & 0x8000u; int e = (int)((b >> 23) & 0xFF) - 127 + 15; uint32_t m = b & 0x7FFFFF;
    if (((b >> 23) & 0xFF) == 0xFF) return (uint16_t)(s | 0x7C00 | (m ? 0x200 : 0));
    if (e >= 31) return (uint16_t)(s | 0x7C00);
    if (e <= 0) {
        if (e < -10) return (uint16_t)s;
        m |= 0x800000; int sh = 14 - e; uint32_t r = m >> sh, rest = m & ((1u << sh) - 1), half = 1u << (sh - 1);
        if (rest > half || (rest == half && (r & 1))) r++;
        return (uint16_t)(s | r);
    }
    uint32_t r = (uint32_t)(e << 10) | (m >> 13), rest = m & 0x1FFF;
    if (rest > 0x1000 || (rest == 0x1000 && (r & 1))) r++;
    return (uint16_t)(s | r);
}
static float o12_bf2f(uint16_t h) { uint32_t b = (uint32_t)h << 16; float f; memcpy(&f, &b, 4); return f; }
static uint16_t o12_f2bf(float f) {
    uint32_t b; memcpy(&b, &f, 4);
    if ((b & 0x7F800000u) == 0x7F800000u && (b & 0x7FFFFF)) return (uint16_t)((b >> 16) | 0x40);
    b += 0x7FFF + ((b >> 16) & 1);
    return (uint16_t)(b >> 16);
}

/* bits crus de um elemento (até 64) */
static uint64_t o12_bits_le(const void *base, size_t pos, size_t bits) {
    const uint8_t *p = base;
    switch (bits) {
    case 8: return p[pos];
    case 16: { uint16_t x; memcpy(&x, p + pos * 2, 2); return x; }
    case 32: { uint32_t x; memcpy(&x, p + pos * 4, 4); return x; }
    case 64: { uint64_t x; memcpy(&x, p + pos * 8, 8); return x; }
    }
    size_t bit = pos * bits; uint64_t x = 0;
    for (size_t k = 0; k < bits; k++, bit++) x |= (uint64_t)((p[bit >> 3] >> (bit & 7)) & 1) << k;
    return x;
}
static void o12_bits_es(void *base, size_t pos, size_t bits, uint64_t x) {
    uint8_t *p = base;
    switch (bits) {
    case 8: p[pos] = (uint8_t)x; return;
    case 16: { uint16_t y = (uint16_t)x; memcpy(p + pos * 2, &y, 2); return; }
    case 32: { uint32_t y = (uint32_t)x; memcpy(p + pos * 4, &y, 4); return; }
    case 64: memcpy(p + pos * 8, &x, 8); return;
    }
    size_t bit = pos * bits;
    for (size_t k = 0; k < bits; k++, bit++) {
        if ((x >> k) & 1) p[bit >> 3] |= (uint8_t)(1u << (bit & 7));
        else p[bit >> 3] &= (uint8_t)~(1u << (bit & 7));
    }
}
int64_t o12_le_int(const o12_nd *d, const void *base, size_t pos) {
    size_t bits = o12_bits(d->data_type);
    uint64_t x = o12_bits_le(base, pos, bits);
    if (d->data_type & O12_INTBIT) { if (bits < 64 && (x >> (bits - 1)) & 1) x |= ~0ull << bits; return (int64_t)x; }
    if (d->data_type & O12_FLOATBIT) {
        double f;
        if (d->data_type == O12_F32) { float t; uint32_t u = (uint32_t)x; memcpy(&t, &u, 4); f = t; }
        else f = d->data_type == O12_F16 ? o12_h2f((uint16_t)x) : o12_bf2f((uint16_t)x);
        return (int64_t)f;
    }
    return (int64_t)x;
}
static int64_t o12_satura(uint32_t dt, int64_t x) {
    size_t bits = o12_bits(dt);
    if (dt & O12_INTBIT) {
        if (bits >= 64) return x;
        int64_t mx = (int64_t)((1ull << (bits - 1)) - 1), mn = -mx - 1;
        return x > mx ? mx : x < mn ? mn : x;
    }
    if (dt == O12_BOOL) return x != 0;
    if (bits >= 64) return x < 0 ? 0 : x;
    int64_t mx = (int64_t)((1ull << bits) - 1);
    return x < 0 ? 0 : x > mx ? mx : x;
}
void o12_es_int(const o12_nd *d, void *base, size_t pos, int64_t x) {
    if (d->data_type & O12_FLOATBIT) { o12_es(d, base, pos, (double)x); return; }
    o12_bits_es(base, pos, o12_bits(d->data_type), (uint64_t)o12_satura(d->data_type, x));
}
static double o12_tabela(uint32_t tt, const void *t, uint64_t i) {
    if (!t) return (double)i;
    if (tt == O12_F16) { uint16_t h; memcpy(&h, (const char *)t + i * 2, 2); return o12_h2f(h); }
    if (tt == O12_BF16) { uint16_t h; memcpy(&h, (const char *)t + i * 2, 2); return o12_bf2f(h); }
    float f; memcpy(&f, (const char *)t + i * 4, 4); return f;
}
/* inteiros: valor = data_scale * x + data_bias; escala 0 com bias 0 (descritor zerado) vale como 1 */
static void o12_escala(const o12_nd *d, double *s, double *b) {
    *s = d->data_scale; *b = d->data_bias;
    if (*s == 0.0 && *b == 0.0) *s = 1.0;
}
double o12_le(const o12_nd *d, const void *base, size_t pos) {
    uint32_t dt = d->data_type;
    size_t bits = o12_bits(dt);
    uint64_t x = o12_bits_le(base, pos, bits);
    switch (dt) {
    case O12_F32: { float f; uint32_t u = (uint32_t)x; memcpy(&f, &u, 4); return f; }
    case O12_F16: return o12_h2f((uint16_t)x);
    case O12_BF16: return o12_bf2f((uint16_t)x);
    case O12_BOOL: return x ? 1.0 : 0.0;
    }
    if (dt & O12_IDXBIT) return o12_tabela(d->table_data_type, d->table_data, x);
    double s, b; o12_escala(d, &s, &b);
    if (dt & O12_INTBIT) { if (bits < 64 && (x >> (bits - 1)) & 1) x |= ~0ull << bits; return s * (double)(int64_t)x + b; }
    return s * (double)x + b;
}
void o12_es(const o12_nd *d, void *base, size_t pos, double v) {
    uint32_t dt = d->data_type;
    size_t bits = o12_bits(dt);
    uint64_t x;
    switch (dt) {
    case O12_F32: { float f = (float)v; uint32_t u; memcpy(&u, &f, 4); x = u; break; }
    case O12_F16: x = o12_f2h((float)v); break;
    case O12_BF16: x = o12_f2bf((float)v); break;
    case O12_BOOL: x = v != 0.0; break;
    default:
        if (dt & O12_IDXBIT) {   /* índice da entrada mais próxima da tabela */
            uint64_t n = 1ull << bits, best = 0; double bd = 1e300;
            for (uint64_t i = 0; i < n; i++) {
                double e = fabs(o12_tabela(d->table_data_type, d->table_data, i) - v);
                if (e < bd) { bd = e; best = i; }
            }
            x = best; break;
        }
        {
            double s, b; o12_escala(d, &s, &b);
            double q = (v - b) / s;
            if (q != q) q = 0;
            q = q < 0 ? -floor(-q + 0.5) : floor(q + 0.5);
            if (q > 9.2e18) q = 9.2e18;
            if (q < -9.2e18) q = -9.2e18;
            x = (uint64_t)o12_satura(dt, (int64_t)q);
        }
    }
    o12_bits_es(base, pos, bits, x);
}
float *o12_carrega(const o12_nd *d, const void *base) {
    o12_vis v;
    if (!base || o12_vista(d, &v) || !o12_tipo_valido(d->data_type)) return 0;
    size_t n = o12_contagem(d);
    float *r = malloc((n ? n : 1) * sizeof(float));
    if (!r) return 0;
    if (d->data_type == O12_F32) {
        int contig = 1; size_t e = 1;
        for (int m = 0; m < v.n; m++) { if (v.st[m] != e) contig = 0; e *= v.sz[m]; }
        if (contig) { memcpy(r, base, n * 4); return r; }
    }
    for (size_t i = 0; i < n; i++) r[i] = (float)o12_le(d, base, o12_pos(&v, i));
    return r;
}
int o12_grava(const o12_nd *d, void *base, const float *src, int acum_ok) {
    o12_vis v;
    if (!base || o12_vista(d, &v) || !o12_tipo_valido(d->data_type)) return -1;
    size_t n = o12_contagem(d);
    int acum = acum_ok && (d->flags & O12_FLAG_ACUMULA);
    for (size_t i = 0; i < n; i++) {
        size_t p = o12_pos(&v, i);
        double x = src[i];
        if (acum) x += o12_le(d, base, p);
        o12_es(d, base, p, x);
    }
    return 0;
}
int o12_grava_delta(const o12_nd *d, void *base, const float *v) { return o12_grava(d, base, v, 1); }

/* ================= ativações ================= */
int o12_act_valida(uint32_t f) { return f <= 35 && f != 14; }
int o12_act_elementar(uint32_t f) { return o12_act_valida(f) && f != 9 && f != 10 && f != 11 && f != 21 && f != 13; }
static double o12_sig(double x) { return x >= 0 ? 1.0 / (1.0 + exp(-x)) : exp(x) / (1.0 + exp(x)); }
#define O12_SELU_L 1.0507009873554804934193349852946
#define O12_SELU_A 1.6732632423543772848170429916717
float o12_act_f(const o12_act *a, float xf, float ac) {
    double x = xf, al = a->alpha, be = a->beta;
    switch (a->function) {
    case 0: return xf;
    case 1: return x > 0 ? xf : 0.0f;
    case 2: return (float)(x < 0 ? al * x : x);
    case 3: return (float)o12_sig(x);
    case 4: return (float)tanh(x);
    case 5: return (float)(al * tanh(be * x));
    case 6: return (float)fabs(x);
    case 7: return (float)(al * x);
    case 8: return (float)(x < al ? al : x > be ? be : x);
    case 12: return (float)(0.5 * x * (1.0 + tanh(al * (x + be * x * x * x))));
    case 15: { double y = al * x + be; return (float)(y < 0 ? 0 : y > 1 ? 1 : y); }
    case 16: { double t = be * x; return (float)(al * (t > 30 ? t : log1p(exp(t)))); }
    case 17: return (float)(x / (1.0 + fabs(x)));
    case 18: return (float)(x < 0 ? al * expm1(x) : x);
    case 19: { double y = x < 0 ? al * x : x; return (float)(y < be ? y : be); }
    case 20: return (float)(al * x + be);
    case 22: return (float)(x >= 0 ? -log1p(exp(-x)) : x - log1p(exp(x)));
    case 23: return (float)(x < 0 ? O12_SELU_L * O12_SELU_A * expm1(x) : O12_SELU_L * x);
    case 24: return (float)(x < 0 ? al * expm1(x / al) : x);
    case 25: return (float)(fabs(x) < fabs(al) ? 0 : x);
    case 26: return (float)(fabs(x) < fabs(al) ? 0 : x - (x < 0 ? -fabs(al) : fabs(al)));
    case 27: return (float)(x - tanh(x));
    case 28: return (float)(x <= al ? be : x);
    case 29: return (float)(x < 0 ? ac * x : x);
    case 30: { double r = x + 3; r = r < 0 ? 0 : r > 6 ? 6 : r; return (float)(x * r / 6.0); }
    case 31: return (float)(x * o12_sig(x));
    case 32: return (float)(x < 0 ? 0 : x > 6 ? 6 : x);
    case 33: return (float)erf(x);
    case 34: return (float)(0.5 * x * (1.0 + erf(x * 0.70710678118654752440)));
    case 35: return (float)(x * o12_sig(1.702 * x));
    }
    return xf;
}
float o12_act_df(const o12_act *a, float xf, float yf, float ac) {
    double x = xf, al = a->alpha, be = a->beta;
    switch (a->function) {
    case 0: return 1;
    case 1: return x > 0 ? 1.0f : 0.0f;
    case 2: return (float)(x < 0 ? al : 1);
    case 3: { double s = o12_sig(x); return (float)(s * (1 - s)); }
    case 4: { double t = tanh(x); return (float)(1 - t * t); }
    case 5: { double t = tanh(be * x); return (float)(al * be * (1 - t * t)); }
    case 6: return x > 0 ? 1.0f : x < 0 ? -1.0f : 0.0f;
    case 7: return (float)al;
    case 8: return x < al || x > be ? 0.0f : 1.0f;
    case 12: { double u = al * (x + be * x * x * x), t = tanh(u);
               return (float)(0.5 * (1 + t) + 0.5 * x * (1 - t * t) * al * (1 + 3 * be * x * x)); }
    case 15: { double y = al * x + be; return (float)(y <= 0 || y >= 1 ? 0 : al); }
    case 16: return (float)(al * be * o12_sig(be * x));
    case 17: { double d = 1 + fabs(x); return (float)(1 / (d * d)); }
    case 18: return (float)(x < 0 ? al * exp(x) : 1);
    case 19: { double y = x < 0 ? al * x : x; return (float)(y >= be ? 0 : x < 0 ? al : 1); }
    case 20: return (float)al;
    case 22: return (float)(1 - o12_sig(x));
    case 23: return (float)(x < 0 ? O12_SELU_L * O12_SELU_A * exp(x) : O12_SELU_L);
    case 24: return (float)(x < 0 ? exp(x / al) : 1);
    case 25: return fabs(x) < fabs(al) ? 0.0f : 1.0f;
    case 26: return fabs(x) < fabs(al) ? 0.0f : 1.0f;
    case 27: { double t = tanh(x); return (float)(t * t); }
    case 28: return x <= al ? 0.0f : 1.0f;
    case 29: return x < 0 ? ac : 1.0f;
    case 30: return x < -3 ? 0.0f : x > 3 ? 1.0f : (float)((2 * x + 3) / 6.0);
    case 31: { double s = o12_sig(x); return (float)(s * (1 + x * (1 - s))); }
    case 32: return x < 0 || x > 6 ? 0.0f : 1.0f;
    case 33: return (float)(1.1283791670955126 * exp(-x * x));
    case 34: return (float)(0.5 * (1 + erf(x * 0.70710678118654752440)) + x * 0.3989422804014327 * exp(-0.5 * x * x));
    case 35: { double s = o12_sig(1.702 * x); return (float)(s + 1.702 * x * s * (1 - s)); }
    }
    (void)yf;
    return 1;
}
/* gerador simples (splitmix64) para o Gumbel e o dropout */
static uint64_t o12_mix(uint64_t *s) {
    uint64_t z = (*s += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
float o12_uniforme(uint64_t *s) { return (float)(((o12_mix(s) >> 40) + 0.5) / 16777216.0); }
static uint64_t o12_semente_gumbel = 0x6A09E667F3BCC909ull;
void o12_act_vetor(const o12_act *a, float *v, size_t n, size_t por_canal, const float *alpha_c) {
    if (a->function == 13) {   /* Gumbel: −log(−log(alpha·U + beta) + beta) */
        for (size_t i = 0; i < n; i++) {
            double u = a->alpha * o12_uniforme(&o12_semente_gumbel) + a->beta;
            v[i] = (float)-log(-log(u) + a->beta);
        }
        return;
    }
    for (size_t i = 0; i < n; i++) {
        float ac = alpha_c ? alpha_c[por_canal ? i / por_canal : 0] : a->alpha;
        v[i] = o12_act_f(a, v[i], ac);
    }
}
void o12_act_dvetor(const o12_act *a, const float *z, float *dz, size_t n, size_t por_canal, const float *alpha_c) {
    if (a->function == 0) return;
    for (size_t i = 0; i < n; i++) {
        float ac = alpha_c ? alpha_c[por_canal ? i / por_canal : 0] : a->alpha;
        dz[i] *= o12_act_df(a, z[i], 0, ac);
    }
}

/* ================= filtros ================= */
o12_filtro *o12_novo_filtro(size_t tam, int tipo) {
    o12_filtro *f = calloc(1, tam);
    if (f) { f->magic = O12_MAGIC; f->tipo = tipo; }
    return f;
}
o12_filtro *o12_filtro_de(void *p) {
    o12_filtro *f = p;
    return f && f->magic == O12_MAGIC ? f : 0;
}
int o12_cliente(const o12_fparams *fp) { return fp && (fp->flags & O12_FLAGS_CLIENTPTR); }
int o12_copia_param(o12_nd *dst, const o12_nd *src, const o12_fparams *fp, void **dono) {
    *dst = *src;
    if (dono) *dono = 0;
    if (!src->data || o12_cliente(fp)) return 0;
    size_t e = o12_extensao(src), b = o12_bytes_de(src->data_type, e);
    if (!e || !b) return -1;
    void *c = malloc(b);
    if (!c) return -1;
    memcpy(c, src->data, b);
    dst->data = c;
    if (dono) *dono = c;
    return 0;
}
void bnns_o12_destruir(void *p) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f) return;
    if (f->fim) f->fim(f);
    f->magic = 0;
    free(f);
}
int bnns_o12_aplicar2(void *p, const void *a, const void *b, void *out) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || !f->ap2) return -1;
    return f->ap2(f, 1, a, 0, b, 0, out, 0);
}
int BNNSFilterApplyBatch(void *p, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || !lote) return -1;
    if (f->ap) return f->ap(f, lote, in, is, out, os);
    if (f->apt) return f->apt(f, lote, in, is, out, os, false);
    return -1;
}
int BNNSFilterApply(void *p, const void *in, void *out) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f) return -1;
    size_t is = o12_entrada_elems(f), os = o12_saida_elems(f);
    return BNNSFilterApplyBatch(p, 1, in, is, out, os);
}
#define O12_MM_MAGIC 0x4D4D4E42u                       /* filtro de bnns_matmul.c */
int BNNSFilterApplyTwoInput(void *f, const void *inA, const void *inB, void *out);
int BNNSFilterApplyTwoInputBatch(void *p, size_t lote, const void *a, size_t as, const void *b, size_t bs, void *out,
                                 size_t os) {
    if (!p || !lote) return -1;
    if (*(const uint32_t *)p == O12_MM_MAGIC) {         /* matmul com broadcast (float32) */
        for (size_t k = 0; k < lote; k++) {
            int r = BNNSFilterApplyTwoInput(p, a ? (const float *)a + k * as : 0, b ? (const float *)b + k * bs : 0,
                                            (float *)out + k * os);
            if (r) return r;
        }
        return 0;
    }
    o12_filtro *f = o12_filtro_de(p);
    if (!f || !f->ap2) return -1;
    return f->ap2(f, lote, a, as, b, bs, out, os);
}
int BNNSFilterApplyBackwardBatch(void *p, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                                 const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || !f->bk || !outd || !lote) return -1;
    return f->bk(f, lote, in, is, ind, ids, out, os, outd, ods, wd, bd);
}
int BNNSFilterApplyBackwardTwoInputBatch(void *p, size_t lote, const void *a, size_t as, o12_nd *ad, size_t ads,
                                         const void *b, size_t bs, o12_nd *bd_, size_t bds, const void *out, size_t os,
                                         const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_filtro *f = o12_filtro_de(p);
    if (!f || !f->bk2 || !outd || !lote) return -1;
    return f->bk2(f, lote, a, as, ad, ads, b, bs, bd_, bds, out, os, outd, ods, wd, bd);
}
o12_nd BNNSGetPointer(void *p, uint32_t alvo) {
    o12_nd r; memset(&r, 0, sizeof r);
    o12_filtro *f = o12_filtro_de(p);
    if (f && f->ponteiro) { o12_nd *d = f->ponteiro(f, alvo); if (d) r = *d; }
    return r;
}

/* ================= utilitários de tamanho ================= */
size_t BNNSNDArrayGetDataSize(const o12_nd *d) {
    if (!d || !d->data) return 0;
    size_t e = o12_extensao(d);
    return e ? o12_bytes_de(d->data_type, e) : 0;
}
size_t BNNSTensorGetAllocationSize(const o12_tensor *t) {
    const size_t MAXV = ~(size_t)0;
    if (!t || !o12_tipo_valido(t->data_type) || t->rank > O12_MAXD) return MAXV;
    if (!t->rank) return o12_bytes_de(t->data_type, 1);
    /* deslocamento máximo e mínimo pelos passos (que podem ser negativos ou zero), em elementos */
    __int128 hi = 0, lo = 0;
    for (int k = 0; k < t->rank; k++) {
        if (t->shape[k] < 0) return MAXV;              /* forma dinâmica */
        if (t->shape[k] == 0) return 0;
        __int128 d = (__int128)(t->shape[k] - 1) * t->stride[k];
        if (d > 0) hi += d; else lo += d;
    }
    __int128 n = hi - lo + 1, bits = n * (__int128)o12_bits(t->data_type);
    __int128 by = (bits + 7) / 8;
    return by > (__int128)(MAXV - 1) ? MAXV : (size_t)by;
}

/* ================= camada de ativação / conversão ================= */
typedef struct {
    o12_filtro f;
    o12_p_act p;
    float *alpha_c; size_t canais;
    o12_nd ptr_alpha, ptr_beta;
} o12_f_act;

size_t o12_saida_elems(o12_filtro *f) { return f && f->sai ? o12_extensao(f->sai) : 0; }
size_t o12_entrada_elems(o12_filtro *f) { return f && f->ent ? o12_extensao(f->ent) : 0; }

/* soma de produtos por grupos: deslocamento (no buffer contíguo de dimensões sz) do idx-ésimo elemento das
 * dimensões marcadas (dentro=1) ou não marcadas (dentro=0) em mask */
static size_t o12_off_mask(int nd, const size_t *sz, uint32_t mask, int dentro, size_t idx) {
    size_t off = 0, st = 1;
    for (int m = 0; m < nd; m++) {
        int in = (mask >> m) & 1;
        if (in == dentro) { off += (idx % sz[m]) * st; idx /= sz[m]; }
        st *= sz[m];
    }
    return off;
}
static size_t o12_prod_mask(int nd, const size_t *sz, uint32_t mask, int dentro) {
    size_t n = 1;
    for (int m = 0; m < nd; m++) if (((mask >> m) & 1) == dentro) n *= sz[m];
    return n;
}
/* converte axis_flags (índices de size[]) para a máscara física; o bit 'rank' é o lote */
static uint32_t o12_mask_fisica(const o12_nd *d, uint32_t flags) {
    int r = o12_rank(d->layout);
    if (!flags) flags = 1;
    uint32_t m = 0;
    for (int k = 0; k < r; k++) if ((flags >> k) & 1) m |= 1u << (o12_primeiro_maior(d->layout) ? r - 1 - k : k);
    if ((flags >> r) & 1) m |= 1u << r;
    return m;
}
static void o12_softmax(float *v, int nd, const size_t *sz, uint32_t mask, int logar) {
    size_t ni = o12_prod_mask(nd, sz, mask, 1), no = o12_prod_mask(nd, sz, mask, 0);
    for (size_t o = 0; o < no; o++) {
        size_t base = o12_off_mask(nd, sz, mask, 0, o);
        double mx = -1e300, s = 0;
        for (size_t j = 0; j < ni; j++) { float x = v[base + o12_off_mask(nd, sz, mask, 1, j)]; if (x > mx) mx = x; }
        for (size_t j = 0; j < ni; j++) s += exp(v[base + o12_off_mask(nd, sz, mask, 1, j)] - mx);
        double ls = log(s);
        for (size_t j = 0; j < ni; j++) {
            float *x = &v[base + o12_off_mask(nd, sz, mask, 1, j)];
            *x = logar ? (float)(*x - mx - ls) : (float)(exp(*x - mx) / s);
        }
    }
}
static void o12_dsoftmax(const float *y, float *dy, int nd, const size_t *sz, uint32_t mask, int logar) {
    size_t ni = o12_prod_mask(nd, sz, mask, 1), no = o12_prod_mask(nd, sz, mask, 0);
    for (size_t o = 0; o < no; o++) {
        size_t base = o12_off_mask(nd, sz, mask, 0, o);
        double s = 0;
        for (size_t j = 0; j < ni; j++) {
            size_t p = base + o12_off_mask(nd, sz, mask, 1, j);
            s += logar ? dy[p] : (double)dy[p] * y[p];
        }
        for (size_t j = 0; j < ni; j++) {
            size_t p = base + o12_off_mask(nd, sz, mask, 1, j);
            dy[p] = logar ? (float)(dy[p] - exp(y[p]) * s) : (float)(y[p] * (dy[p] - s));
        }
    }
}
/* carrega 'lote' amostras de um descritor (passo em elementos) num buffer [lote][n] */
static float *o12_carrega_lote(const o12_nd *d, const void *base, size_t lote, size_t st, size_t *n) {
    *n = o12_contagem(d);
    if (!*n || !base) return 0;
    float *r = malloc(lote * *n * sizeof(float));
    if (!r) return 0;
    for (size_t k = 0; k < lote; k++) {
        float *t = o12_carrega(d, o12_desloca(base, d->data_type, k * st));
        if (!t) { free(r); return 0; }
        memcpy(r + k * *n, t, *n * sizeof(float)); free(t);
    }
    return r;
}
static int o12_grava_lote(const o12_nd *d, void *base, size_t lote, size_t st, const float *v, int delta) {
    size_t n = o12_contagem(d);
    for (size_t k = 0; k < lote; k++)
        if (o12_grava(d, (void *)o12_desloca(base, d->data_type, k * st), v + k * n, delta)) return -1;
    return 0;
}
static int o12_canal_info(const o12_nd *d, size_t *canais, size_t *por) {
    if (d->layout != O12_L_CHW) return -1;
    *canais = d->size[2]; *por = d->size[0] * d->size[1];
    return 0;
}
static int o12_act_inteira(const o12_f_act *a, size_t lote, const void *in, size_t is, void *out, size_t os) {
    const o12_nd *i = &a->p.i, *o = &a->p.o;
    o12_vis vi, vo;
    if (o12_vista(i, &vi) || o12_vista(o, &vo)) return -1;
    size_t n = o12_contagem(i), canais = 1, por = n;
    if (a->p.act.function == 10 && o12_canal_info(i, &canais, &por)) { canais = vi.sz[vi.n - 1]; por = n / canais; }
    for (size_t k = 0; k < lote; k++) {
        const void *bi = o12_desloca(in, i->data_type, k * is);
        void *bo = (void *)o12_desloca(out, o->data_type, k * os);
        for (size_t e = 0; e < n; e++) {
            int64_t x = o12_le_int(i, bi, o12_pos(&vi, e)), sc = a->p.act.iscale, of = a->p.act.ioffset;
            int sh = a->p.act.ishift;
            if (a->p.act.function == 10) {
                size_t c = e / por;
                sc = a->p.act.iscale_per_channel ? a->p.act.iscale_per_channel[c] : 1;
                of = a->p.act.ioffset_per_channel ? a->p.act.ioffset_per_channel[c] : 0;
                sh = a->p.act.ishift_per_channel ? a->p.act.ishift_per_channel[c] : 0;
            }
            int64_t y = sc * x + of;
            y = sh >= 0 ? y >> (sh > 62 ? 62 : sh) : y << (-sh > 62 ? 62 : -sh);
            o12_es_int(o, bo, o12_pos(&vo, e), y);
        }
    }
    (void)canais;
    return 0;
}
static int o12_act_ap(o12_filtro *f, size_t lote, const void *in, size_t is, void *out, size_t os) {
    o12_f_act *a = (o12_f_act *)f;
    const o12_nd *i = &a->p.i, *o = &a->p.o;
    if (!in || !out) return -1;
    uint32_t fn = a->p.act.function;
    if (fn == 9 || fn == 10) return o12_act_inteira(a, lote, in, is, out, os);
    size_t n;
    float *v = o12_carrega_lote(i, in, lote, is, &n);
    if (!v) return -1;
    if (fn == 11 || fn == 21) {
        o12_vis vi; o12_vista(i, &vi);
        size_t sz[O12_MAXD + 1]; for (int m = 0; m < vi.n; m++) sz[m] = vi.sz[m];
        sz[vi.n] = lote;
        o12_softmax(v, vi.n + 1, sz, o12_mask_fisica(i, a->p.axis_flags), fn == 21);
    } else if (fn == 29) {
        for (size_t k = 0; k < lote; k++) o12_act_vetor(&a->p.act, v + k * n, n, n / a->canais, a->alpha_c);
    } else o12_act_vetor(&a->p.act, v, lote * n, 0, 0);
    int r = o12_grava_lote(o, out, lote, os, v, 0);
    free(v);
    return r;
}
static int o12_act_bk(o12_filtro *f, size_t lote, const void *in, size_t is, o12_nd *ind, size_t ids,
                      const void *out, size_t os, const o12_nd *outd, size_t ods, o12_nd *wd, o12_nd *bd) {
    o12_f_act *a = (o12_f_act *)f;
    uint32_t fn = a->p.act.function;
    if (!ind || !ind->data || fn == 9 || fn == 10 || fn == 13) return -1;
    size_t n, n2;
    float *dy = o12_carrega_lote(outd, outd->data, lote, ods, &n);
    if (!dy) return -1;
    float *x = in ? o12_carrega_lote(&a->p.i, in, lote, is, &n2) : 0;
    float *y = 0;
    int r = -1;
    if (fn == 11 || fn == 21) {
        if (out) y = o12_carrega_lote(&a->p.o, out, lote, os, &n2);
        else if (x) {
            y = malloc(lote * n * sizeof(float));
            if (y) {
                memcpy(y, x, lote * n * sizeof(float));
                o12_vis vi; o12_vista(&a->p.i, &vi);
                size_t sz[O12_MAXD + 1]; for (int m = 0; m < vi.n; m++) sz[m] = vi.sz[m];
                sz[vi.n] = lote;
                o12_softmax(y, vi.n + 1, sz, o12_mask_fisica(&a->p.i, a->p.axis_flags), fn == 21);
            }
        }
        if (!y) goto fim;
        o12_vis vi; o12_vista(&a->p.i, &vi);
        size_t sz[O12_MAXD + 1]; for (int m = 0; m < vi.n; m++) sz[m] = vi.sz[m];
        sz[vi.n] = lote;
        o12_dsoftmax(y, dy, vi.n + 1, sz, o12_mask_fisica(&a->p.i, a->p.axis_flags), fn == 21);
    } else {
        if (!x) {
            /* sem a entrada: só as funções cuja derivada sai da saída */
            if (!out || !(fn == 0 || fn == 1 || fn == 3 || fn == 4 || fn == 7 || fn == 32)) goto fim;
            y = o12_carrega_lote(&a->p.o, out, lote, os, &n2);
            if (!y) goto fim;
            for (size_t e = 0; e < lote * n; e++) {
                double yy = y[e], d = 1;
                if (fn == 1) d = yy > 0; else if (fn == 3) d = yy * (1 - yy); else if (fn == 4) d = 1 - yy * yy;
                else if (fn == 7) d = a->p.act.alpha; else if (fn == 32) d = yy > 0 && yy < 6;
                dy[e] *= (float)d;
            }
        } else {
            /* gradiente do parâmetro alpha (LeakyReLU e PReLU) antes de multiplicar dy */
            if (wd && wd->data && (fn == 2 || fn == 29)) {
                size_t nc = fn == 29 ? a->canais : 1, por = n / (nc ? nc : 1);
                float *ga = calloc(nc ? nc : 1, sizeof(float));
                if (ga) {
                    for (size_t k = 0; k < lote; k++)
                        for (size_t e = 0; e < n; e++)
                            if (x[k * n + e] < 0) ga[fn == 29 ? e / por : 0] += x[k * n + e] * dy[k * n + e];
                    o12_grava_delta(wd, wd->data, ga);
                    free(ga);
                }
            }
            for (size_t k = 0; k < lote; k++)
                o12_act_dvetor(&a->p.act, x + k * n, dy + k * n, n, fn == 29 ? n / a->canais : 0, fn == 29 ? a->alpha_c : 0);
        }
    }
    r = o12_grava_lote(ind, ind->data, lote, ids, dy, 1);
fim:
    free(dy); free(x); free(y);
    (void)bd;
    return r;
}
static o12_nd *o12_act_ptr(o12_filtro *f, uint32_t alvo) {
    o12_f_act *a = (o12_f_act *)f;
    if (alvo != 0) return 0;
    if (a->p.act.function == 2) return &a->ptr_alpha;
    if (a->p.act.function == 29) return &a->ptr_alpha;
    return 0;
}
static void o12_act_fim(o12_filtro *f) { free(((o12_f_act *)f)->alpha_c); }
const o12_nd *o12_desc_saida(o12_filtro *f) { return f ? f->sai : 0; }
const o12_nd *o12_desc_entrada(o12_filtro *f) { return f ? f->ent : 0; }

static o12_filtro *o12_cria_act(const o12_p_act *p, const o12_fparams *fp) {
    uint32_t fn = p->act.function;
    if (!p || !o12_act_valida(fn)) return 0;
    size_t ni = o12_contagem(&p->i), no = o12_contagem(&p->o);
    if (!ni || ni != no || !o12_tipo_valido(p->i.data_type) || !o12_tipo_valido(p->o.data_type)) return 0;
    if ((fn == 9 || fn == 10) && ((p->i.data_type & O12_FLOATBIT) || (p->o.data_type & O12_FLOATBIT))) return 0;
    o12_f_act *a = (o12_f_act *)o12_novo_filtro(sizeof *a, O12_K_ACT);
    if (!a) return 0;
    a->p = *p;
    a->f.ap = o12_act_ap; a->f.bk = o12_act_bk; a->f.fim = o12_act_fim; a->f.ponteiro = o12_act_ptr;
    a->f.ent = &a->p.i; a->f.sai = &a->p.o;
    memset(&a->ptr_alpha, 0, sizeof a->ptr_alpha);
    a->ptr_alpha.layout = O12_L_VECTOR; a->ptr_alpha.data_type = O12_F32; a->ptr_alpha.data_scale = 1;
    if (fn == 29) {
        size_t c, por;
        if (o12_canal_info(&p->i, &c, &por) || !c) { free(a); return 0; }
        a->canais = c;
        a->alpha_c = malloc(c * sizeof(float));
        if (!a->alpha_c) { free(a); return 0; }
        for (size_t k = 0; k < c; k++) a->alpha_c[k] = p->act.alpha;
        a->ptr_alpha.size[0] = c; a->ptr_alpha.data = a->alpha_c;
    } else { a->ptr_alpha.size[0] = 1; a->ptr_alpha.data = &a->p.act.alpha; }
    (void)fp;
    return &a->f;
}
void *BNNSFilterCreateLayerActivation(const o12_p_act *p, const o12_fparams *fp) {
    return p ? o12_cria_act(p, fp) : 0;
}
int BNNSDirectApplyActivationBatch(const o12_p_act *p, const o12_fparams *fp, size_t lote, size_t is, size_t os) {
    if (!p || !p->i.data || !p->o.data) return -1;
    o12_filtro *f = o12_cria_act(p, fp);
    if (!f) return -1;
    int r = f->ap(f, lote ? lote : 1, p->i.data, is, p->o.data, os);
    bnns_o12_destruir(f);
    return r;
}
/* camada de ativação antiga (vetor) */
typedef struct { size_t size; uint32_t data_type; float data_scale, data_bias; } o12_vecdesc;
void *BNNSFilterCreateVectorActivationLayer(const o12_vecdesc *id, const o12_vecdesc *od, const o12_act *act,
                                            const o12_fparams *fp) {
    if (!id || !od || !act || id->size != od->size) return 0;
    o12_p_act p; memset(&p, 0, sizeof p);
    p.i.layout = p.o.layout = O12_L_VECTOR;
    p.i.size[0] = id->size; p.i.data_type = id->data_type; p.i.data_scale = id->data_scale; p.i.data_bias = id->data_bias;
    p.o.size[0] = od->size; p.o.data_type = od->data_type; p.o.data_scale = od->data_scale; p.o.data_bias = od->data_bias;
    p.act = *act;
    return o12_cria_act(&p, fp);
}
