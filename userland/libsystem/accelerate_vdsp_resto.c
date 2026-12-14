/*
 * mOS — o resto do vDSP público (vecLib/vDSP.h) que o libSystem ainda não tinha: as variantes em double, as operações
 * compostas de vetor (vam, vmma, vsbsbm...), conversões de/para inteiros (vfix*, vflt*, 24 bits), ponto fixo (s1_15 e
 * s8_24), estatística (normalize, nzcros, meamgv...), ordenação, interpolação (vlint, vqint, vtabi, vgenp), integração
 * (vsimps, vtrapz), janelas, filtros 2D (f3x3, f5x5, imgfir), Wiener-Levinson, aritmética complexa separada (z*), DCT,
 * DFT (double, intercalada, a interface antiga vDSP_DFT_CreateSetup/zop), FFT de 16 e 32 pontos, FFT 3*2^n e 5*2^n,
 * FFT múltipla (fftm_*), FFT 2D (fft2d_*) e as versões com buffer temporário (*t). A semântica é a documentada no
 * header: índices de max/min voltam multiplicados pelo passo (como na documentação: *I = n*IA), a FFT direta usa
 * expoente negativo (kFFTDirection_Forward = +1), nenhuma FFT/DFT escala e as reais multiplicam a direta por 2 (o
 * empacotamento do zrip: realp[0] = DC, imagp[0] = Nyquist).
 * FFT 2D real: cada linha é empacotada como no zrip; a coluna 0 (DC em realp, Nyquist em imagp) é transformada como dois
 * sinais reais de comprimento N1, empacotados na própria coluna (linhas pares: parte real, ímpares: imaginária; a
 * linha 0/1 guarda DC/Nyquist da coluna), sem o fator 2 de novo. Ida e volta escalam por 2*N0*N1, como o 1D por 2*N.
 * Matemática em C, sem código de terceiros. Código original do mOS (MIT).
 */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
double sin(double), cos(double), sqrt(double), atan2(double, double), log10(double), floor(double);

typedef long vstride;
typedef unsigned long vlen;
typedef struct { float *realp, *imagp; } zf_t;
typedef struct { double *realp, *imagp; } zd_t;
typedef struct { float real, imag; } cpf_t;
typedef struct { double real, imag; } cpd_t;
typedef struct { unsigned char bytes[3]; } i24_t;
/* a versão float destas cinco fica no accelerate_mais.c (com teste de host): aqui a instância float do macro
 * sai com outro nome, oculta, para não duplicar o símbolo; a versão double (sufixo D) continua daqui */
#define vDSP_vintb __attribute__((visibility("hidden"))) cx_vdsp_resto_vintb_f
#define vDSP_meamgv __attribute__((visibility("hidden"))) cx_vdsp_resto_meamgv_f
#define vDSP_vfix16 __attribute__((visibility("hidden"))) cx_vdsp_resto_vfix16_f
#define vDSP_vlint __attribute__((visibility("hidden"))) cx_vdsp_resto_vlint_f
#define vDSP_vsort __attribute__((visibility("hidden"))) cx_vdsp_resto_vsort_f

#define PI 3.14159265358979323846

static double dabs(double x) { return x < 0 ? -x : x; }
static double dsq(double x) { return x * x; }

/* ================================================================ aritmética de vetor (float e double) */
#define V_FD(MAC) MAC(, float) MAC(D, double)

/* D = (A + B) * C ; E = (A + B) * (C + D) ; E = (A + B) * (C - D) ; D = (A - B) * C ; E = (A - B) * (C - D) */
#define VCOMP(S, T) \
void vDSP_vam##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, T *d, vstride id, vlen n) { for (vlen i = 0; i < n; i++) d[i * id] = (a[i * ia] + b[i * ib]) * c[i * ic]; } \
void vDSP_vaam##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, const T *d, vstride id, T *e, vstride ie, vlen n) { for (vlen i = 0; i < n; i++) e[i * ie] = (a[i * ia] + b[i * ib]) * (c[i * ic] + d[i * id]); } \
void vDSP_vasbm##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, const T *d, vstride id, T *e, vstride ie, vlen n) { for (vlen i = 0; i < n; i++) e[i * ie] = (a[i * ia] + b[i * ib]) * (c[i * ic] - d[i * id]); } \
void vDSP_vsbm##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, T *d, vstride id, vlen n) { for (vlen i = 0; i < n; i++) d[i * id] = (a[i * ia] - b[i * ib]) * c[i * ic]; } \
void vDSP_vsbsbm##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, const T *d, vstride id, T *e, vstride ie, vlen n) { for (vlen i = 0; i < n; i++) e[i * ie] = (a[i * ia] - b[i * ib]) * (c[i * ic] - d[i * id]); } \
void vDSP_vsbsm##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, T *d, vstride id, vlen n) { T s = *c; for (vlen i = 0; i < n; i++) d[i * id] = (a[i * ia] - b[i * ib]) * s; } \
void vDSP_vmma##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, const T *d, vstride id, T *e, vstride ie, vlen n) { for (vlen i = 0; i < n; i++) e[i * ie] = a[i * ia] * b[i * ib] + c[i * ic] * d[i * id]; } \
void vDSP_vmmsb##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, const T *d, vstride id, T *e, vstride ie, vlen n) { for (vlen i = 0; i < n; i++) e[i * ie] = a[i * ia] * b[i * ib] - c[i * ic] * d[i * id]; } \
void vDSP_vmsa##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, T *d, vstride id, vlen n) { T s = *c; for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] * b[i * ib] + s; } \
void vDSP_vmsb##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, T *d, vstride id, vlen n) { for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] * b[i * ib] - c[i * ic]; } \
void vDSP_vsmsb##S(const T *a, vstride ia, const T *b, const T *c, vstride ic, T *d, vstride id, vlen n) { T s = *b; for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] * s - c[i * ic]; } \
void vDSP_vaddsub##S(const T *i0, vstride s0, const T *i1, vstride s1, T *o0, vstride so0, T *o1, vstride so1, vlen n) { \
    for (vlen i = 0; i < n; i++) { T x = i0[i * s0], y = i1[i * s1]; o0[i * so0] = y + x; o1[i * so1] = y - x; } } \
void vDSP_vpythg##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, const T *d, vstride id, T *e, vstride ie, vlen n) { \
    for (vlen i = 0; i < n; i++) e[i * ie] = (T)sqrt(dsq((double)a[i * ia] - c[i * ic]) + dsq((double)b[i * ib] - d[i * id])); } \
void vDSP_vdist##S(const T *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = (T)sqrt(dsq(a[i * ia]) + dsq(b[i * ib])); } \
void vDSP_vmaxmg##S(const T *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { T x = (T)dabs(a[i * ia]), y = (T)dabs(b[i * ib]); c[i * ic] = x > y ? x : y; } } \
void vDSP_vminmg##S(const T *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { T x = (T)dabs(a[i * ia]), y = (T)dabs(b[i * ib]); c[i * ic] = x < y ? x : y; } } \
void vDSP_vmin##S(const T *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { T x = a[i * ia], y = b[i * ib]; c[i * ic] = x < y ? x : y; } } \
void vDSP_vnabs##S(const T *a, vstride ia, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = (T)-dabs(a[i * ia]); } \
void vDSP_vssq##S(const T *a, vstride ia, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { T x = a[i * ia]; c[i * ic] = x * (T)dabs(x); } } \
void vDSP_vfrac##S(const T *a, vstride ia, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { double x = a[i * ia], t = x < 0 ? -floor(-x) : floor(x); c[i * ic] = (T)(x - t); } } \
void vDSP_svdiv##S(const T *a, const T *b, vstride ib, T *c, vstride ic, vlen n) { T s = *a; for (vlen i = 0; i < n; i++) c[i * ic] = s / b[i * ib]; } \
void vDSP_vrvrs##S(T *c, vstride ic, vlen n) { for (vlen i = 0, j = n ? n - 1 : 0; i < j; i++, j--) { T t = c[i * ic]; c[i * ic] = c[j * ic]; c[j * ic] = t; } } \
void vDSP_vswap##S(T *a, vstride ia, T *b, vstride ib, vlen n) { for (vlen i = 0; i < n; i++) { T t = a[i * ia]; a[i * ia] = b[i * ib]; b[i * ib] = t; } } \
/* inversos: A > B ou envelope: D = C onde C sai do envelope [B, A] */ \
void vDSP_venvlp##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, vstride ic, T *d, vstride id, vlen n) { \
    for (vlen i = 0; i < n; i++) { T x = c[i * ic]; d[i * id] = (x > a[i * ia] || x < b[i * ib]) ? x : 0; } } \
void vDSP_vtmerg##S(const T *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n) { \
    for (vlen i = 0; i < n; i++) { double t = n > 1 ? (double)i / (double)(n - 1) : 0; c[i * ic] = (T)(a[i * ia] + (b[i * ib] - a[i * ia]) * t); } } \
void vDSP_vintb##S(const T *a, vstride ia, const T *b, vstride ib, const T *c, T *d, vstride id, vlen n) { T s = *c; for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] + s * (b[i * ib] - a[i * ia]); } \
void vDSP_vavlin##S(const T *a, vstride ia, const T *b, T *c, vstride ic, vlen n) { T w = *b; for (vlen i = 0; i < n; i++) c[i * ic] = (c[i * ic] * w + a[i * ia]) / (w + 1); }
V_FD(VCOMP)

/* só em double (a versão float já existe em outro arquivo) */
void vDSP_vmaD(const double *a, vstride ia, const double *b, vstride ib, const double *c, vstride ic, double *d, vstride id, vlen n) { for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] * b[i * ib] + c[i * ic]; }
void vDSP_vmaxD(const double *a, vstride ia, const double *b, vstride ib, double *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { double x = a[i * ia], y = b[i * ib]; c[i * ic] = x > y ? x : y; } }
void vDSP_vabsD(const double *a, vstride ia, double *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = dabs(a[i * ia]); }
void vDSP_vnegD(const double *a, vstride ia, double *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = -a[i * ia]; }
void vDSP_vasmD(const double *a, vstride ia, const double *b, vstride ib, const double *c, double *d, vstride id, vlen n) { double s = *c; for (vlen i = 0; i < n; i++) d[i * id] = (a[i * ia] + b[i * ib]) * s; }
void vDSP_vsmaD(const double *a, vstride ia, const double *b, const double *c, vstride ic, double *d, vstride id, vlen n) { double s = *b; for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] * s + c[i * ic]; }
void vDSP_vsmsaD(const double *a, vstride ia, const double *b, const double *c, double *d, vstride id, vlen n) { double s = *b, t = *c; for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] * s + t; }
void vDSP_vsmsmaD(const double *a, vstride ia, const double *b, const double *c, vstride ic, const double *d, double *e, vstride ie, vlen n) {
    double s = *b, t = *d; for (vlen i = 0; i < n; i++) e[i * ie] = a[i * ia] * s + c[i * ic] * t;
}
void vDSP_vgenD(const double *a, const double *b, double *c, vstride ic, vlen n) {
    if (!n) return;
    if (n == 1) { c[0] = *a; return; }
    double x0 = *a, d = (*b - x0) / (double)(n - 1);
    for (vlen i = 0; i < n; i++) c[i * ic] = x0 + (double)i * d;
}
void vDSP_vrampD(const double *a, const double *b, double *c, vstride ic, vlen n) { double x = *a, s = *b; for (vlen i = 0; i < n; i++) c[i * ic] = x + (double)i * s; }
void vDSP_vdbconD(const double *a, vstride ia, const double *b, double *c, vstride ic, vlen n, unsigned int f) {
    double alpha = f ? 20.0 : 10.0, den = *b;
    for (vlen i = 0; i < n; i++) { double v = a[i * ia]; c[i * ic] = (v > 0 && den != 0) ? alpha * log10(v / den) : -__builtin_inf(); }
}
void vDSP_mtransD(const double *a, vstride ia, double *c, vstride ic, vlen m, vlen n) {
    /* C (M x N) = transposta de A (N x M) */
    for (vlen r = 0; r < m; r++) for (vlen k = 0; k < n; k++) c[(r * n + k) * ic] = a[(k * m + r) * ia];
}
void vDSP_convD(const double *a, vstride ia, const double *f, vstride if_, double *c, vstride ic, vlen n, vlen p) {
    for (vlen i = 0; i < n; i++) { double s = 0; for (vlen k = 0; k < p; k++) s += a[(i + k) * ia] * f[(vstride)k * if_]; c[i * ic] = s; }
}
void vDSP_desampD(const double *a, vstride df, const double *f, double *c, vlen n, vlen p) {
    for (vlen i = 0; i < n; i++) { double s = 0; for (vlen k = 0; k < p; k++) s += a[i * df + k] * f[k]; c[i] = s; }
}
void vDSP_deq22(const float *a, vstride ia, const float *b, float *c, vstride ic, vlen n) {
    for (vlen i = 2; i < n + 2; i++)
        c[i * ic] = (float)((double)a[i * ia] * b[0] + (double)a[(i - 1) * ia] * b[1] + (double)a[(i - 2) * ia] * b[2]
                            - (double)c[(i - 1) * ic] * b[3] - (double)c[(i - 2) * ic] * b[4]);
}

/* pares (x, y) <-> (raio, ângulo); IA e IC contam elementos (passo de um par = 2) */
#define VPOL(S, T) \
void vDSP_polar##S(const T *a, vstride ia, T *c, vstride ic, vlen n) { \
    for (vlen i = 0; i < n; i++) { double x = a[i * ia], y = a[i * ia + 1]; c[i * ic] = (T)sqrt(x * x + y * y); c[i * ic + 1] = (T)atan2(y, x); } } \
void vDSP_rect##S(const T *a, vstride ia, T *c, vstride ic, vlen n) { \
    for (vlen i = 0; i < n; i++) { double r = a[i * ia], th = a[i * ia + 1]; c[i * ic] = (T)(r * cos(th)); c[i * ic + 1] = (T)(r * sin(th)); } }
V_FD(VPOL)

/* ---------------------------------------------------------------- limites, cortes e limiares */
#define VLIM(S, T) \
void vDSP_vclipc##S(const T *a, vstride ia, const T *lo, const T *hi, T *d, vstride id, vlen n, vlen *nlo, vlen *nhi) { \
    T l = *lo, h = *hi; vlen cl = 0, ch = 0; \
    for (vlen i = 0; i < n; i++) { T x = a[i * ia]; if (x < l) { x = l; cl++; } else if (x > h) { x = h; ch++; } d[i * id] = x; } \
    if (nlo) *nlo = cl; if (nhi) *nhi = ch; } \
/* corte invertido: o que fica dentro de (B, C) vai para a borda do lado do sinal */ \
void vDSP_viclip##S(const T *a, vstride ia, const T *lo, const T *hi, T *d, vstride id, vlen n) { \
    T l = *lo, h = *hi; for (vlen i = 0; i < n; i++) { T x = a[i * ia]; d[i * id] = (x <= l || x >= h) ? x : (x < 0 ? l : h); } } \
void vDSP_vlim##S(const T *a, vstride ia, const T *b, const T *c, T *d, vstride id, vlen n) { T t = *b, v = *c; for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] >= t ? v : -v; } \
void vDSP_vthres##S(const T *a, vstride ia, const T *b, T *c, vstride ic, vlen n) { T t = *b; for (vlen i = 0; i < n; i++) c[i * ic] = a[i * ia] >= t ? a[i * ia] : 0; } \
void vDSP_vthrsc##S(const T *a, vstride ia, const T *b, const T *c, T *d, vstride id, vlen n) { T t = *b, v = *c; for (vlen i = 0; i < n; i++) d[i * id] = a[i * ia] >= t ? v : -v; } \
void vDSP_vcmprs##S(const T *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n) { vlen m = 0; for (vlen i = 0; i < n; i++) if (b[i * ib] != 0) c[(m++) * ic] = a[i * ia]; }
V_FD(VLIM)
void vDSP_vthr(const float *a, vstride ia, const float *b, float *c, vstride ic, vlen n) { float t = *b; for (vlen i = 0; i < n; i++) c[i * ic] = a[i * ia] >= t ? a[i * ia] : t; }

/* ---------------------------------------------------------------- reduções */
#define VRED(S, T) \
void vDSP_meamgv##S(const T *a, vstride ia, T *c, vlen n) { double s = 0; for (vlen i = 0; i < n; i++) s += dabs(a[i * ia]); *c = n ? (T)(s / (double)n) : 0; } \
void vDSP_mvessq##S(const T *a, vstride ia, T *c, vlen n) { double s = 0; for (vlen i = 0; i < n; i++) { double x = a[i * ia]; s += x * dabs(x); } *c = n ? (T)(s / (double)n) : 0; } \
void vDSP_svs##S(const T *a, vstride ia, T *c, vlen n) { double s = 0; for (vlen i = 0; i < n; i++) { double x = a[i * ia]; s += x * dabs(x); } *c = (T)s; } \
void vDSP_sve_svesq##S(const T *a, vstride ia, T *sum, T *sq, vlen n) { double s = 0, q = 0; for (vlen i = 0; i < n; i++) { double x = a[i * ia]; s += x; q += x * x; } *sum = (T)s; *sq = (T)q; } \
void vDSP_minv##S(const T *a, vstride ia, T *c, vlen n) { T m = (T)__builtin_inf(); for (vlen i = 0; i < n; i++) if (a[i * ia] < m) m = a[i * ia]; *c = m; } \
void vDSP_minvi##S(const T *a, vstride ia, T *c, vlen *ix, vlen n) { T m = (T)__builtin_inf(); vlen at = 0; for (vlen i = 0; i < n; i++) if (a[i * ia] < m) { m = a[i * ia]; at = i * ia; } *c = m; *ix = at; } \
void vDSP_maxmgvi##S(const T *a, vstride ia, T *c, vlen *ix, vlen n) { T m = n ? -1 : 0; vlen at = 0; for (vlen i = 0; i < n; i++) { T v = (T)dabs(a[i * ia]); if (v > m) { m = v; at = i * ia; } } *c = m; *ix = at; } \
void vDSP_minmgvi##S(const T *a, vstride ia, T *c, vlen *ix, vlen n) { T m = (T)__builtin_inf(); vlen at = 0; for (vlen i = 0; i < n; i++) { T v = (T)dabs(a[i * ia]); if (v < m) { m = v; at = i * ia; } } *c = m; *ix = at; } \
/* (A - média) / desvio-padrão populacional; C pode ser nulo (só as estatísticas) */ \
void vDSP_normalize##S(const T *a, vstride ia, T *c, vstride ic, T *mean, T *sd, vlen n) { \
    double s = 0, q = 0; for (vlen i = 0; i < n; i++) s += a[i * ia]; \
    double mu = n ? s / (double)n : 0; for (vlen i = 0; i < n; i++) q += dsq(a[i * ia] - mu); \
    double sig = n ? sqrt(q / (double)n) : 0; if (mean) *mean = (T)mu; if (sd) *sd = (T)sig; \
    if (c) for (vlen i = 0; i < n; i++) c[i * ic] = (T)((a[i * ia] - mu) / sig); } \
/* cruzamentos por zero: para no B-ésimo; *C = índice (n*IA) do último elemento que trocou de sinal, *D = quantos */ \
void vDSP_nzcros##S(const T *a, vstride ia, vlen b, vlen *c, vlen *d, vlen n) { \
    vlen k = 0, last = 0; for (vlen i = 1; i < n && k < b; i++) if (__builtin_signbit((double)a[i * ia]) != __builtin_signbit((double)a[(i - 1) * ia])) { k++; last = i * ia; } \
    *c = last; *d = k; }
V_FD(VRED)
void vDSP_maxmgvD(const double *a, vstride ia, double *c, vlen n) { double m = 0; for (vlen i = 0; i < n; i++) { double v = dabs(a[i * ia]); if (v > m) m = v; } *c = m; }
void vDSP_minmgvD(const double *a, vstride ia, double *c, vlen n) { double m = __builtin_inf(); for (vlen i = 0; i < n; i++) { double v = dabs(a[i * ia]); if (v < m) m = v; } *c = m; }
void vDSP_maxviD(const double *a, vstride ia, double *c, vlen *ix, vlen n) { double m = -__builtin_inf(); vlen at = 0; for (vlen i = 0; i < n; i++) if (a[i * ia] > m) { m = a[i * ia]; at = i * ia; } *c = m; *ix = at; }
void vDSP_meanvD(const double *a, vstride ia, double *c, vlen n) { double s = 0; for (vlen i = 0; i < n; i++) s += a[i * ia]; *c = n ? s / (double)n : 0; }
void vDSP_measqvD(const double *a, vstride ia, double *c, vlen n) { double s = 0; for (vlen i = 0; i < n; i++) s += a[i * ia] * a[i * ia]; *c = n ? s / (double)n : 0; }
void vDSP_rmsqvD(const double *a, vstride ia, double *c, vlen n) { double s = 0; for (vlen i = 0; i < n; i++) s += a[i * ia] * a[i * ia]; *c = n ? sqrt(s / (double)n) : 0; }
void vDSP_svemgD(const double *a, vstride ia, double *c, vlen n) { double s = 0; for (vlen i = 0; i < n; i++) s += dabs(a[i * ia]); *c = s; }
void vDSP_distancesqD(const double *a, vstride ia, const double *b, vstride ib, double *c, vlen n) { double s = 0; for (vlen i = 0; i < n; i++) s += dsq(a[i * ia] - b[i * ib]); *c = s; }
void vDSP_dotpr2(const float *a0, vstride i0, const float *a1, vstride i1, const float *b, vstride ib, float *c0, float *c1, vlen n) {
    double s0 = 0, s1 = 0; for (vlen i = 0; i < n; i++) { double x = b[i * ib]; s0 += a0[i * i0] * x; s1 += a1[i * i1] * x; } *c0 = (float)s0; *c1 = (float)s1;
}
void vDSP_dotpr2D(const double *a0, vstride i0, const double *a1, vstride i1, const double *b, vstride ib, double *c0, double *c1, vlen n) {
    double s0 = 0, s1 = 0; for (vlen i = 0; i < n; i++) { double x = b[i * ib]; s0 += a0[i * i0] * x; s1 += a1[i * i1] * x; } *c0 = s0; *c1 = s1;
}

/* ---------------------------------------------------------------- ponto fixo: s1_15 (Q1.15 em short) e s8_24 (Q8.24 em int) */
static short sat16(long long v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (short)v; }
static int sat32(long long v) { return v > 2147483647LL ? 2147483647 : v < -2147483648LL ? (int)-2147483648LL : (int)v; }
static long long qmul(long long a, long long b, int sh) { return (a * b) >> sh; }   /* trunca, como o vDSP */
void vDSP_dotpr_s1_15(const short *a, vstride ia, const short *b, vstride ib, short *c, vlen n) {
    long long s = 0; for (vlen i = 0; i < n; i++) s += (long long)a[i * ia] * b[i * ib]; *c = sat16(s >> 15);
}
void vDSP_dotpr_s8_24(const int *a, vstride ia, const int *b, vstride ib, int *c, vlen n) {
    __int128 s = 0; for (vlen i = 0; i < n; i++) s += (__int128)a[i * ia] * b[i * ib]; *c = sat32((long long)(s >> 24));
}
void vDSP_dotpr2_s1_15(const short *a0, vstride i0, const short *a1, vstride i1, const short *b, vstride ib, short *c0, short *c1, vlen n) {
    vDSP_dotpr_s1_15(a0, i0, b, ib, c0, n); vDSP_dotpr_s1_15(a1, i1, b, ib, c1, n);
}
void vDSP_dotpr2_s8_24(const int *a0, vstride i0, const int *a1, vstride i1, const int *b, vstride ib, int *c0, int *c1, vlen n) {
    vDSP_dotpr_s8_24(a0, i0, b, ib, c0, n); vDSP_dotpr_s8_24(a1, i1, b, ib, c1, n);
}
/* rampas: O = I * ganho (ou O += I * ganho), o ganho anda Step por amostra e o valor final volta em *Start */
#define RAMPQ(SUF, T, SAT, SH) \
void vDSP_vrampmul##SUF(const T *in, vstride is, T *start, const T *step, T *out, vstride os, vlen n) { \
    long long g = *start; for (vlen i = 0; i < n; i++) { out[i * os] = SAT(qmul(in[i * is], g, SH)); g = SAT(g + *step); } *start = (T)g; } \
void vDSP_vrampmuladd##SUF(const T *in, vstride is, T *start, const T *step, T *out, vstride os, vlen n) { \
    long long g = *start; for (vlen i = 0; i < n; i++) { out[i * os] = SAT(out[i * os] + qmul(in[i * is], g, SH)); g = SAT(g + *step); } *start = (T)g; } \
void vDSP_vrampmul2##SUF(const T *i0, const T *i1, vstride is, T *start, const T *step, T *o0, T *o1, vstride os, vlen n) { \
    long long g = *start; for (vlen i = 0; i < n; i++) { o0[i * os] = SAT(qmul(i0[i * is], g, SH)); o1[i * os] = SAT(qmul(i1[i * is], g, SH)); g = SAT(g + *step); } *start = (T)g; } \
void vDSP_vrampmuladd2##SUF(const T *i0, const T *i1, vstride is, T *start, const T *step, T *o0, T *o1, vstride os, vlen n) { \
    long long g = *start; for (vlen i = 0; i < n; i++) { o0[i * os] = SAT(o0[i * os] + qmul(i0[i * is], g, SH)); o1[i * os] = SAT(o1[i * os] + qmul(i1[i * is], g, SH)); g = SAT(g + *step); } *start = (T)g; }
RAMPQ(_s1_15, short, sat16, 15)
RAMPQ(_s8_24, int, sat32, 24)
#define RAMPF(SUF, T) \
void vDSP_vrampmul##SUF(const T *in, vstride is, T *start, const T *step, T *out, vstride os, vlen n) { T g = *start; for (vlen i = 0; i < n; i++) { out[i * os] = in[i * is] * g; g += *step; } *start = g; } \
void vDSP_vrampmuladd##SUF(const T *in, vstride is, T *start, const T *step, T *out, vstride os, vlen n) { T g = *start; for (vlen i = 0; i < n; i++) { out[i * os] += in[i * is] * g; g += *step; } *start = g; } \
void vDSP_vrampmul2##SUF(const T *i0, const T *i1, vstride is, T *start, const T *step, T *o0, T *o1, vstride os, vlen n) { \
    T g = *start; for (vlen i = 0; i < n; i++) { o0[i * os] = i0[i * is] * g; o1[i * os] = i1[i * is] * g; g += *step; } *start = g; }
RAMPF(D, double)
void vDSP_vrampmuladd2(const float *i0, const float *i1, vstride is, float *start, const float *step, float *o0, float *o1, vstride os, vlen n) {
    float g = *start; for (vlen i = 0; i < n; i++) { o0[i * os] += i0[i * is] * g; o1[i * os] += i1[i * is] * g; g += *step; } *start = g;
}
void vDSP_vrampmuladd2D(const double *i0, const double *i1, vstride is, double *start, const double *step, double *o0, double *o1, vstride os, vlen n) {
    double g = *start; for (vlen i = 0; i < n; i++) { o0[i * os] += i0[i * is] * g; o1[i * os] += i1[i * is] * g; g += *step; } *start = g;
}

/* ---------------------------------------------------------------- inteiros */
void vDSP_vabsi(const int *a, vstride ia, int *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { int x = a[i * ia]; c[i * ic] = x < 0 ? -x : x; } }
void vDSP_vsaddi(const int *a, vstride ia, const int *b, int *c, vstride ic, vlen n) { int s = *b; for (vlen i = 0; i < n; i++) c[i * ic] = a[i * ia] + s; }
/* C = A / B; B é o primeiro argumento (como no vDSP_vdiv). Divisão por zero dá zero em vez de exceção. */
void vDSP_vdivi(const int *b, vstride ib, const int *a, vstride ia, int *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { int d = b[i * ib]; c[i * ic] = d ? a[i * ia] / d : 0; } }
void vDSP_vsdivi(const int *a, vstride ia, const int *b, int *c, vstride ic, vlen n) { int d = *b; for (vlen i = 0; i < n; i++) c[i * ic] = d ? a[i * ia] / d : 0; }
void vDSP_veqvi(const int *a, vstride ia, const int *b, vstride ib, int *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = ~(a[i * ia] ^ b[i * ib]); }
void vDSP_vfilli(const int *a, int *c, vstride ic, vlen n) { int v = *a; for (vlen i = 0; i < n; i++) c[i * ic] = v; }

/* ---------------------------------------------------------------- conversões (vfix trunca, vfixr arredonda; saturam) */
/* arredonda para o mais próximo, empate para o par (o modo padrão do FPU, que o vDSP usa) */
static double rnd(double x) {
    double r = floor(x + 0.5);
    if (r - x == 0.5 && r != 2.0 * floor(r / 2.0)) r -= 1.0;
    return r;
}
static double trc(double x) { return x < 0 ? -floor(-x) : floor(x); }
static double clampd(double x, double lo, double hi) { return x != x ? 0 : x < lo ? lo : x > hi ? hi : x; }
#define VFIX(NAME, ST, DT, LO, HI, OP) \
void vDSP_##NAME(const ST *a, vstride ia, DT *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = (DT)clampd(OP((double)a[i * ia]), LO, HI); }
#define VFIX2(NAME, DT, LO, HI, OP) VFIX(NAME, float, DT, LO, HI, OP) VFIX(NAME##D, double, DT, LO, HI, OP)
VFIX2(vfix8, char, -128, 127, trc)
VFIX2(vfix16, short, -32768, 32767, trc)
VFIX2(vfix32, int, -2147483648.0, 2147483647.0, trc)
VFIX2(vfixu8, unsigned char, 0, 255, trc)
VFIX2(vfixu16, unsigned short, 0, 65535, trc)
VFIX2(vfixu32, unsigned int, 0, 4294967295.0, trc)
VFIX2(vfixr8, char, -128, 127, rnd)
VFIX2(vfixr16, short, -32768, 32767, rnd)
VFIX2(vfixr32, int, -2147483648.0, 2147483647.0, rnd)
VFIX2(vfixru8, unsigned char, 0, 255, rnd)
VFIX2(vfixru16, unsigned short, 0, 65535, rnd)
VFIX2(vfixru32, unsigned int, 0, 4294967295.0, rnd)
#define VFLT(NAME, ST, DT) void vDSP_##NAME(const ST *a, vstride ia, DT *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = (DT)a[i * ia]; }
VFLT(vflt8, char, float)
VFLT(vflt8D, char, double)
VFLT(vflt16D, short, double)
VFLT(vflt32D, int, double)
VFLT(vfltu16, unsigned short, float)
VFLT(vfltu16D, unsigned short, double)
VFLT(vfltu32, unsigned int, float)
VFLT(vfltu32D, unsigned int, double)
VFLT(vfltu8D, unsigned char, double)
/* inteiros de 24 bits little-endian (vDSP_int24 / vDSP_uint24: três bytes) */
static int i24get(const i24_t *p) { int v = p->bytes[0] | (p->bytes[1] << 8) | (p->bytes[2] << 16); return (v & 0x800000) ? v - 0x1000000 : v; }
static unsigned u24get(const i24_t *p) { return (unsigned)(p->bytes[0] | (p->bytes[1] << 8) | (p->bytes[2] << 16)); }
static void i24put(i24_t *p, long v) { p->bytes[0] = (unsigned char)v; p->bytes[1] = (unsigned char)(v >> 8); p->bytes[2] = (unsigned char)(v >> 16); }
void vDSP_vflt24(const i24_t *a, vstride ia, float *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = (float)i24get(&a[i * ia]); }
void vDSP_vfltu24(const i24_t *a, vstride ia, float *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = (float)u24get(&a[i * ia]); }
void vDSP_vfltsm24(const i24_t *a, vstride ia, const float *b, float *c, vstride ic, vlen n) { float s = *b; for (vlen i = 0; i < n; i++) c[i * ic] = (float)i24get(&a[i * ia]) * s; }
void vDSP_vfltsmu24(const i24_t *a, vstride ia, const float *b, float *c, vstride ic, vlen n) { float s = *b; for (vlen i = 0; i < n; i++) c[i * ic] = (float)u24get(&a[i * ia]) * s; }
void vDSP_vsmfix24(const float *a, vstride ia, const float *b, i24_t *c, vstride ic, vlen n) {
    double s = *b; for (vlen i = 0; i < n; i++) i24put(&c[i * ic], (long)clampd(rnd(a[i * ia] * s), -8388608.0, 8388607.0));
}
void vDSP_vsmfixu24(const float *a, vstride ia, const float *b, i24_t *c, vstride ic, vlen n) {
    double s = *b; for (vlen i = 0; i < n; i++) i24put(&c[i * ic], (long)clampd(rnd(a[i * ia] * s), 0, 16777215.0));
}

/* ---------------------------------------------------------------- reunir, indexar, interpolar, gerar */
#define VIDX(S, T) \
/* B traz índices a partir de 1 */ \
void vDSP_vgathr##S(const T *a, const vlen *b, vstride ib, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = a[b[i * ib] - 1]; } \
void vDSP_vgathra##S(const T **a, vstride ia, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = *a[i * ia]; } \
void vDSP_vindex##S(const T *a, const T *b, vstride ib, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = a[(vlen)trc(b[i * ib])]; } \
/* M = tamanho de A; B[n] = base + fração */ \
void vDSP_vlint##S(const T *a, const T *b, vstride ib, T *c, vstride ic, vlen n, vlen m) { \
    for (vlen i = 0; i < n; i++) { double x = b[i * ib]; vlen k = (vlen)trc(x); double f = x - (double)k; \
        if (m && k >= m - 1) { k = m - 1; c[i * ic] = a[k]; continue; } c[i * ic] = (T)(a[k] + f * (a[k + 1] - a[k])); } } \
void vDSP_vqint##S(const T *a, const T *b, vstride ib, T *c, vstride ic, vlen n, vlen m) { \
    for (vlen i = 0; i < n; i++) { double x = b[i * ib]; long k = (long)trc(x); double f = x - (double)k; \
        if (k < 1) k = 1; if (m >= 3 && k > (long)m - 2) k = (long)m - 2; f = x - (double)k; \
        c[i * ic] = (T)(a[k - 1] * (f * f - f) / 2 + a[k] * (1 - f * f) + a[k + 1] * (f * f + f) / 2); } } \
/* tabela: p = S1*A + S2, limitado a [0, M-1], interpolação linear em C */ \
void vDSP_vtabi##S(const T *a, vstride ia, const T *s1, const T *s2, const T *c, vlen m, T *d, vstride id, vlen n) { \
    for (vlen i = 0; i < n; i++) { double p = (double)*s1 * a[i * ia] + *s2; \
        if (p <= 0 || !m) { d[i * id] = m ? c[0] : 0; continue; } if (p >= (double)(m - 1)) { d[i * id] = c[m - 1]; continue; } \
        vlen k = (vlen)p; double f = p - (double)k; d[i * id] = (T)(c[k] + f * (c[k + 1] - c[k])); } } \
/* gera N amostras interpolando os M pontos (B[m], A[m]); B crescente */ \
void vDSP_vgenp##S(const T *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n, vlen m) { \
    vlen k = 0; for (vlen i = 0; i < n; i++) { double x = (double)i; \
        if (!m) { c[i * ic] = 0; continue; } \
        if (x <= b[0]) { c[i * ic] = a[0]; continue; } if (x >= b[(m - 1) * ib]) { c[i * ic] = a[(m - 1) * ia]; continue; } \
        while (k + 1 < m && b[(k + 1) * ib] <= x) k++; \
        double x0 = b[k * ib], x1 = b[(k + 1) * ib], t = x1 > x0 ? (x - x0) / (x1 - x0) : 0; \
        c[i * ic] = (T)(a[k * ia] + t * (a[(k + 1) * ia] - a[k * ia])); } } \
void vDSP_vpoly##S(const T *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n, vlen p) { \
    for (vlen i = 0; i < n; i++) { double x = b[i * ib], s = a[0]; for (vlen k = 1; k <= p; k++) s = s * x + a[k * ia]; c[i * ic] = (T)s; } } \
void vDSP_vrsum##S(const T *a, vstride ia, const T *s, T *c, vstride ic, vlen n) { double w = *s, acc = 0; if (n) c[0] = 0; for (vlen i = 1; i < n; i++) { acc += w * a[i * ia]; c[i * ic] = (T)acc; } } \
void vDSP_vtrapz##S(const T *a, vstride ia, const T *b, T *c, vstride ic, vlen n) { double h = *b, acc = 0; if (n) c[0] = 0; for (vlen i = 1; i < n; i++) { acc += h * (a[(i - 1) * ia] + a[i * ia]) / 2; c[i * ic] = (T)acc; } } \
void vDSP_vsimps##S(const T *a, vstride ia, const T *b, T *c, vstride ic, vlen n) { \
    double h = *b; if (!n) return; c[0] = 0; if (n > 1) c[ic] = (T)(h * (a[0] + a[ia]) / 2); \
    for (vlen i = 2; i < n; i++) c[i * ic] = (T)(c[(i - 2) * ic] + h * (a[(i - 2) * ia] + 4.0 * a[(i - 1) * ia] + a[i * ia]) / 3); } \
void vDSP_vswsum##S(const T *a, vstride ia, T *c, vstride ic, vlen n, vlen p) { \
    double s = 0; for (vlen k = 0; k < p; k++) s += a[k * ia]; \
    for (vlen i = 0; i < n; i++) { c[i * ic] = (T)s; if (i + 1 < n) s += (double)a[(i + p) * ia] - a[i * ia]; } } \
void vDSP_vswmax##S(const T *a, vstride ia, T *c, vstride ic, vlen n, vlen w) { \
    for (vlen i = 0; i < n; i++) { T m = a[i * ia]; for (vlen k = 1; k < w; k++) if (a[(i + k) * ia] > m) m = a[(i + k) * ia]; c[i * ic] = m; } }
V_FD(VIDX)

/* ---------------------------------------------------------------- ordenação (heapsort: sem recursão, sem alocar) */
#define VSORT(S, T) \
static int lt##S(T x, T y, int ord) { return ord >= 0 ? x < y : x > y; } \
void vDSP_vsort##S(T *c, vlen n, int ord) { \
    if (n < 2) return; \
    for (vlen st = n / 2; st-- > 0;) { vlen r = st; for (;;) { vlen ch = 2 * r + 1; if (ch >= n) break; if (ch + 1 < n && lt##S(c[ch], c[ch + 1], ord)) ch++; if (!lt##S(c[r], c[ch], ord)) break; T t = c[r]; c[r] = c[ch]; c[ch] = t; r = ch; } } \
    for (vlen e = n - 1; e > 0; e--) { T t = c[0]; c[0] = c[e]; c[e] = t; vlen r = 0; for (;;) { vlen ch = 2 * r + 1; if (ch >= e) break; if (ch + 1 < e && lt##S(c[ch], c[ch + 1], ord)) ch++; if (!lt##S(c[r], c[ch], ord)) break; T u = c[r]; c[r] = c[ch]; c[ch] = u; r = ch; } } } \
/* ordena os índices I (de 0) pelos valores C, que não mudam; ordenação estável por inserção binária */ \
void vDSP_vsorti##S(const T *c, vlen *ix, vlen *tmp, vlen n, int ord) { \
    (void)tmp; \
    for (vlen i = 1; i < n; i++) { vlen v = ix[i], lo = 0, hi = i; \
        while (lo < hi) { vlen mid = (lo + hi) / 2; if (lt##S(c[v], c[ix[mid]], ord)) hi = mid; else lo = mid + 1; } \
        for (vlen k = i; k > lo; k--) ix[k] = ix[k - 1]; ix[lo] = v; } }
V_FD(VSORT)

/* ---------------------------------------------------------------- janelas (flag 1 = vDSP_HALF_WINDOW, 2 = vDSP_HANN_NORM) */
static vlen win_n(vlen n, int flag) { return (flag & 1) ? (n + 1) / 2 : n; }
void vDSP_blkman_window(float *c, vlen n, int flag) { vlen m = win_n(n, flag); for (vlen i = 0; i < m; i++) c[i] = (float)(0.42 - 0.5 * cos(2 * PI * (double)i / (double)n) + 0.08 * cos(4 * PI * (double)i / (double)n)); }
void vDSP_blkman_windowD(double *c, vlen n, int flag) { vlen m = win_n(n, flag); for (vlen i = 0; i < m; i++) c[i] = 0.42 - 0.5 * cos(2 * PI * (double)i / (double)n) + 0.08 * cos(4 * PI * (double)i / (double)n); }
void vDSP_hamm_window(float *c, vlen n, int flag) { vlen m = win_n(n, flag); for (vlen i = 0; i < m; i++) c[i] = (float)(0.54 - 0.46 * cos(2 * PI * (double)i / (double)n)); }
void vDSP_hamm_windowD(double *c, vlen n, int flag) { vlen m = win_n(n, flag); for (vlen i = 0; i < m; i++) c[i] = 0.54 - 0.46 * cos(2 * PI * (double)i / (double)n); }
void vDSP_hann_windowD(double *c, vlen n, int flag) {
    vlen m = win_n(n, flag); double k = (flag & 2) ? sqrt(2.0 / 3.0) : 0.5;
    for (vlen i = 0; i < m; i++) c[i] = k * (1.0 - cos(2 * PI * (double)i / (double)n));
}

/* ---------------------------------------------------------------- filtros 2D (borda: zero) e Wiener-Levinson */
#define IMG2D(S, T) \
void vDSP_imgfir##S(const T *a, vlen nr, vlen nc, const T *f, T *c, vlen p, vlen q) { \
    vlen hp = p / 2, hq = q / 2; \
    for (vlen r = 0; r < nr; r++) for (vlen k = 0; k < nc; k++) { \
        if (r < hp || r + hp >= nr || k < hq || k + hq >= nc) { c[r * nc + k] = 0; continue; } \
        double s = 0; for (vlen i = 0; i < p; i++) for (vlen j = 0; j < q; j++) s += (double)a[(r - hp + i) * nc + (k - hq + j)] * f[i * q + j]; \
        c[r * nc + k] = (T)s; } } \
void vDSP_f3x3##S(const T *a, vlen nr, vlen nc, const T *f, T *c) { vDSP_imgfir##S(a, nr, nc, f, c, 3, 3); } \
void vDSP_f5x5##S(const T *a, vlen nr, vlen nc, const T *f, T *c) { vDSP_imgfir##S(a, nr, nc, f, c, 5, 5); } \
/* resolve Toeplitz(A) F = C (A = autocorrelação, C = correlação cruzada) por Levinson; P = filtro de erro de predição. \
 * Error: 0 se resolveu, 1 se a recursão encontrou erro de predição nulo (matriz singular). */ \
void vDSP_wiener##S(vlen l, const T *a, const T *c, T *f, T *p, int flag, int *err) { \
    (void)flag; if (err) *err = 0; if (!l) return; \
    double *pa = calloc(l, sizeof(double)), *pf = calloc(l, sizeof(double)), *tmp = calloc(l, sizeof(double)); \
    if (!pa || !pf || !tmp) { free(pa); free(pf); free(tmp); if (err) *err = 2; return; } \
    double e = a[0]; if (e == 0) { if (err) *err = 1; free(pa); free(pf); free(tmp); return; } \
    pa[0] = 1; pf[0] = c[0] / e; \
    for (vlen m = 1; m < l; m++) { \
        double k = 0; for (vlen i = 0; i < m; i++) k += pa[i] * a[m - i]; k = -k / e; \
        tmp[0] = 1; for (vlen i = 1; i < m; i++) tmp[i] = pa[i] + k * pa[m - i]; tmp[m] = k; \
        for (vlen i = 0; i <= m; i++) pa[i] = tmp[i]; \
        e *= (1 - k * k); if (e == 0) { if (err) *err = 1; break; } \
        double g = c[m]; for (vlen i = 0; i < m; i++) g -= pf[i] * a[m - i]; g /= e; \
        for (vlen i = 0; i <= m; i++) pf[i] += g * pa[m - i]; } \
    for (vlen i = 0; i < l; i++) { f[i] = (T)pf[i]; if (p) p[i] = (T)pa[i]; } \
    free(pa); free(pf); free(tmp); }
V_FD(IMG2D)

/* ================================================================ complexos separados */
#define RE(z, i, s) ((z)->realp[(i) * (s)])
#define IM(z, i, s) ((z)->imagp[(i) * (s)])
#define ZOPS(S, Z, T) \
void vDSP_zvmov##S(const Z *a, vstride ia, const Z *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { RE(c, i, ic) = RE(a, i, ia); IM(c, i, ic) = IM(a, i, ia); } } \
void vDSP_zvneg##S(const Z *a, vstride ia, const Z *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { RE(c, i, ic) = -RE(a, i, ia); IM(c, i, ic) = -IM(a, i, ia); } } \
void vDSP_zvfill##S(const Z *a, const Z *c, vstride ic, vlen n) { T r = a->realp[0], m = a->imagp[0]; for (vlen i = 0; i < n; i++) { RE(c, i, ic) = r; IM(c, i, ic) = m; } } \
void vDSP_zvphas##S(const Z *a, vstride ia, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = (T)atan2(IM(a, i, ia), RE(a, i, ia)); } \
void vDSP_zvmgsa##S(const Z *a, vstride ia, const T *b, vstride ib, T *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = (T)sqrt(dsq(RE(a, i, ia)) + dsq(IM(a, i, ia))) + b[i * ib]; } \
/* C = conj(A) * B ; D = conj(A) * B + C */ \
void vDSP_zvcmul##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vstride ic, vlen n) { \
    for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = -IM(a, i, ia), br = RE(b, i, ib), bi = IM(b, i, ib); RE(c, i, ic) = (T)(ar * br - ai * bi); IM(c, i, ic) = (T)(ar * bi + ai * br); } } \
void vDSP_zvcma##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vstride ic, const Z *d, vstride id, vlen n) { \
    for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = -IM(a, i, ia), br = RE(b, i, ib), bi = IM(b, i, ib); \
        double cr = RE(c, i, ic), ci = IM(c, i, ic); RE(d, i, id) = (T)(ar * br - ai * bi + cr); IM(d, i, id) = (T)(ar * bi + ai * br + ci); } } \
/* F = A*B + C*D + E */ \
void vDSP_zvmmaa##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vstride ic, const Z *d, vstride id, const Z *e, vstride ie, const Z *f, vstride if_, vlen n) { \
    for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = IM(a, i, ia), br = RE(b, i, ib), bi = IM(b, i, ib); \
        double cr = RE(c, i, ic), ci = IM(c, i, ic), dr = RE(d, i, id), di = IM(d, i, id); \
        double r = ar * br - ai * bi + cr * dr - ci * di + RE(e, i, ie), m = ar * bi + ai * br + cr * di + ci * dr + IM(e, i, ie); \
        RE(f, i, if_) = (T)r; IM(f, i, if_) = (T)m; } } \
/* D = A * b + C (b complexo escalar) ; C = A * b */ \
void vDSP_zvsma##S(const Z *a, vstride ia, const Z *b, const Z *c, vstride ic, const Z *d, vstride id, vlen n) { \
    double br = b->realp[0], bi = b->imagp[0]; \
    for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = IM(a, i, ia); double r = ar * br - ai * bi + RE(c, i, ic), m = ar * bi + ai * br + IM(c, i, ic); RE(d, i, id) = (T)r; IM(d, i, id) = (T)m; } } \
void vDSP_zvzsml##S(const Z *a, vstride ia, const Z *b, const Z *c, vstride ic, vlen n) { \
    double br = b->realp[0], bi = b->imagp[0]; \
    for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = IM(a, i, ia); RE(c, i, ic) = (T)(ar * br - ai * bi); IM(c, i, ic) = (T)(ar * bi + ai * br); } } \
/* complexo com real */ \
void vDSP_zrvadd##S(const Z *a, vstride ia, const T *b, vstride ib, const Z *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { RE(c, i, ic) = RE(a, i, ia) + b[i * ib]; IM(c, i, ic) = IM(a, i, ia); } } \
void vDSP_zrvsub##S(const Z *a, vstride ia, const T *b, vstride ib, const Z *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { RE(c, i, ic) = RE(a, i, ia) - b[i * ib]; IM(c, i, ic) = IM(a, i, ia); } } \
void vDSP_zrvmul##S(const Z *a, vstride ia, const T *b, vstride ib, const Z *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { T s = b[i * ib]; RE(c, i, ic) = RE(a, i, ia) * s; IM(c, i, ic) = IM(a, i, ia) * s; } } \
void vDSP_zrvdiv##S(const Z *a, vstride ia, const T *b, vstride ib, const Z *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { T s = b[i * ib]; RE(c, i, ic) = RE(a, i, ia) / s; IM(c, i, ic) = IM(a, i, ia) / s; } } \
/* produtos internos: zdotpr = soma A*B ; zidotpr = soma conj(A)*B ; zrdotpr = soma A*B com B real */ \
void vDSP_zdotpr##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vlen n) { \
    double r = 0, m = 0; for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = IM(a, i, ia), br = RE(b, i, ib), bi = IM(b, i, ib); r += ar * br - ai * bi; m += ar * bi + ai * br; } \
    c->realp[0] = (T)r; c->imagp[0] = (T)m; } \
void vDSP_zidotpr##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vlen n) { \
    double r = 0, m = 0; for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = -IM(a, i, ia), br = RE(b, i, ib), bi = IM(b, i, ib); r += ar * br - ai * bi; m += ar * bi + ai * br; } \
    c->realp[0] = (T)r; c->imagp[0] = (T)m; } \
void vDSP_zrdotpr##S(const Z *a, vstride ia, const T *b, vstride ib, const Z *c, vlen n) { \
    double r = 0, m = 0; for (vlen i = 0; i < n; i++) { double s = b[i * ib]; r += RE(a, i, ia) * s; m += IM(a, i, ia) * s; } c->realp[0] = (T)r; c->imagp[0] = (T)m; } \
/* correlação complexa C[n] = soma A[n+p] * F[p] (IF negativo dá a convolução) */ \
void vDSP_zconv##S(const Z *a, vstride ia, const Z *f, vstride if_, const Z *c, vstride ic, vlen n, vlen p) { \
    for (vlen i = 0; i < n; i++) { double r = 0, m = 0; \
        for (vlen k = 0; k < p; k++) { double ar = RE(a, i + k, ia), ai = IM(a, i + k, ia), fr = f->realp[(vstride)k * if_], fi = f->imagp[(vstride)k * if_]; r += ar * fr - ai * fi; m += ar * fi + ai * fr; } \
        RE(c, i, ic) = (T)r; IM(c, i, ic) = (T)m; } } \
void vDSP_zrdesamp##S(const Z *a, vstride df, const T *f, const Z *c, vlen n, vlen p) { \
    for (vlen i = 0; i < n; i++) { double r = 0, m = 0; for (vlen k = 0; k < p; k++) { r += a->realp[i * df + k] * f[k]; m += a->imagp[i * df + k] * f[k]; } c->realp[i] = (T)r; c->imagp[i] = (T)m; } } \
/* espectros: autoespectro acumulado C += |A|^2 ; cruzado C += conj(A) * B ; coerência e transferência */ \
void vDSP_zaspec##S(const Z *a, T *c, vlen n) { for (vlen i = 0; i < n; i++) c[i] += (T)(dsq(a->realp[i]) + dsq(a->imagp[i])); } \
void vDSP_zcspec##S(const Z *a, const Z *b, const Z *c, vlen n) { \
    for (vlen i = 0; i < n; i++) { double ar = a->realp[i], ai = -a->imagp[i], br = b->realp[i], bi = b->imagp[i]; c->realp[i] += (T)(ar * br - ai * bi); c->imagp[i] += (T)(ar * bi + ai * br); } } \
void vDSP_zcoher##S(const T *a, const T *b, const Z *c, T *d, vlen n) { for (vlen i = 0; i < n; i++) { double den = (double)a[i] * b[i]; d[i] = den != 0 ? (T)((dsq(c->realp[i]) + dsq(c->imagp[i])) / den) : 0; } } \
void vDSP_ztrans##S(const T *a, const Z *b, const Z *c, vlen n) { for (vlen i = 0; i < n; i++) { T s = a[i]; c->realp[i] = s != 0 ? b->realp[i] / s : 0; c->imagp[i] = s != 0 ? b->imagp[i] / s : 0; } } \
/* matrizes complexas: A (M x P) * B (P x N) */ \
static void zmm##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vstride ic, const Z *d, vstride id, vlen m, vlen n, vlen p, int mode) { \
    for (vlen r = 0; r < m; r++) for (vlen k = 0; k < n; k++) { double sr = 0, si = 0; \
        for (vlen j = 0; j < p; j++) { double ar = RE(a, r * p + j, ia), ai = IM(a, r * p + j, ia), br = RE(b, j * n + k, ib), bi = IM(b, j * n + k, ib); sr += ar * br - ai * bi; si += ar * bi + ai * br; } \
        if (mode == 1) { sr += RE(c, r * n + k, ic); si += IM(c, r * n + k, ic); } \
        else if (mode == 2) { sr -= RE(c, r * n + k, ic); si -= IM(c, r * n + k, ic); } \
        else if (mode == 3) { sr = RE(c, r * n + k, ic) - sr; si = IM(c, r * n + k, ic) - si; } \
        RE(d, r * n + k, id) = (T)sr; IM(d, r * n + k, id) = (T)si; } } \
void vDSP_zmmul##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vstride ic, vlen m, vlen n, vlen p) { zmm##S(a, ia, b, ib, c, ic, c, ic, m, n, p, 0); } \
void vDSP_zmma##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vstride ic, const Z *d, vstride id, vlen m, vlen n, vlen p) { zmm##S(a, ia, b, ib, c, ic, d, id, m, n, p, 1); } \
void vDSP_zmms##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vstride ic, const Z *d, vstride id, vlen m, vlen n, vlen p) { zmm##S(a, ia, b, ib, c, ic, d, id, m, n, p, 2); } \
void vDSP_zmsm##S(const Z *a, vstride ia, const Z *b, vstride ib, const Z *c, vstride ic, const Z *d, vstride id, vlen m, vlen n, vlen p) { zmm##S(a, ia, b, ib, c, ic, d, id, m, n, p, 3); }
ZOPS(, zf_t, float)
ZOPS(D, zd_t, double)

/* só em double: a versão float existe em outro arquivo */
void vDSP_zvabsD(const zd_t *a, vstride ia, double *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) c[i * ic] = sqrt(dsq(RE(a, i, ia)) + dsq(IM(a, i, ia))); }
void vDSP_zvaddD(const zd_t *a, vstride ia, const zd_t *b, vstride ib, const zd_t *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { RE(c, i, ic) = RE(a, i, ia) + RE(b, i, ib); IM(c, i, ic) = IM(a, i, ia) + IM(b, i, ib); } }
void vDSP_zvsubD(const zd_t *a, vstride ia, const zd_t *b, vstride ib, const zd_t *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { RE(c, i, ic) = RE(a, i, ia) - RE(b, i, ib); IM(c, i, ic) = IM(a, i, ia) - IM(b, i, ib); } }
void vDSP_zvconjD(const zd_t *a, vstride ia, const zd_t *c, vstride ic, vlen n) { for (vlen i = 0; i < n; i++) { RE(c, i, ic) = RE(a, i, ia); IM(c, i, ic) = -IM(a, i, ia); } }
/* C = A / B; B é o primeiro argumento */
void vDSP_zvdivD(const zd_t *b, vstride ib, const zd_t *a, vstride ia, const zd_t *c, vstride ic, vlen n) {
    for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = IM(a, i, ia), br = RE(b, i, ib), bi = IM(b, i, ib), d = br * br + bi * bi;
        RE(c, i, ic) = (ar * br + ai * bi) / d; IM(c, i, ic) = (ai * br - ar * bi) / d; }
}
/* conjugate = 1: A*B ; -1: conj(A)*B */
void vDSP_zvmulD(const zd_t *a, vstride ia, const zd_t *b, vstride ib, const zd_t *c, vstride ic, vlen n, int conj) {
    for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = conj < 0 ? -IM(a, i, ia) : IM(a, i, ia), br = RE(b, i, ib), bi = IM(b, i, ib);
        RE(c, i, ic) = ar * br - ai * bi; IM(c, i, ic) = ar * bi + ai * br; }
}
void vDSP_zvmaD(const zd_t *a, vstride ia, const zd_t *b, vstride ib, const zd_t *c, vstride ic, const zd_t *d, vstride id, vlen n) {
    for (vlen i = 0; i < n; i++) { double ar = RE(a, i, ia), ai = IM(a, i, ia), br = RE(b, i, ib), bi = IM(b, i, ib), cr = RE(c, i, ic), ci = IM(c, i, ic);
        RE(d, i, id) = ar * br - ai * bi + cr; IM(d, i, id) = ar * bi + ai * br + ci; }
}

/* ================================================================ transformadas */
/* DFT complexa genérica em double (radix-2 quando N é potência de 2; senão O(N^2) com ângulo reduzido mod N).
 * sign: -1 direta, +1 inversa. Sem escala. */
static void cdft(double *re, double *im, unsigned long n, int sign) {
    if (n < 2) return;
    if (!(n & (n - 1))) {
        for (unsigned long i = 1, j = 0; i < n; i++) {
            unsigned long bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
        }
        for (unsigned long len = 2; len <= n; len <<= 1)
            for (unsigned long k = 0; k < len / 2; k++) {
                double ang = sign * 2 * PI * (double)k / (double)len, cr = cos(ang), ci = sin(ang);
                for (unsigned long i = 0; i < n; i += len) {
                    unsigned long a = i + k, b = a + len / 2;
                    double tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
                    re[b] = re[a] - tr; im[b] = im[a] - ti;
                    re[a] += tr; im[a] += ti;
                }
            }
        return;
    }
    double *or_ = malloc(sizeof(double) * n), *oi = malloc(sizeof(double) * n), *cs = malloc(sizeof(double) * n), *sn = malloc(sizeof(double) * n);
    if (!or_ || !oi || !cs || !sn) { free(or_); free(oi); free(cs); free(sn); return; }
    for (unsigned long t = 0; t < n; t++) { double a = sign * 2 * PI * (double)t / (double)n; cs[t] = cos(a); sn[t] = sin(a); }
    for (unsigned long k = 0; k < n; k++) {
        double sr = 0, si = 0;
        for (unsigned long t = 0, idx = 0; t < n; t++, idx += k) { if (idx >= n) idx %= n; sr += re[t] * cs[idx] - im[t] * sn[idx]; si += re[t] * sn[idx] + im[t] * cs[idx]; }
        or_[k] = sr; oi[k] = si;
    }
    memcpy(re, or_, sizeof(double) * n); memcpy(im, oi, sizeof(double) * n);
    free(or_); free(oi); free(cs); free(sn);
}
/* DFT real de N pontos (N par) no layout empacotado: entrada x[2k] = er[k], x[2k+1] = ei[k]; direta multiplica por 2 */
static void rdft_pack(const double *ir, const double *ii, double *ore, double *oim, unsigned long n, int dir, vstride is, vstride os) {
    unsigned long h = n / 2;
    double *re = malloc(sizeof(double) * n), *im = malloc(sizeof(double) * n);
    if (!re || !im) { free(re); free(im); return; }
    if (dir >= 0) {
        for (unsigned long k = 0; k < h; k++) { re[2 * k] = ir[k * is]; re[2 * k + 1] = ii[k * is]; im[2 * k] = im[2 * k + 1] = 0; }
        cdft(re, im, n, -1);
        ore[0] = 2 * re[0]; oim[0] = 2 * re[h];
        for (unsigned long k = 1; k < h; k++) { ore[k * os] = 2 * re[k]; oim[k * os] = 2 * im[k]; }
    } else {
        re[0] = ir[0]; im[0] = 0; re[h] = ii[0]; im[h] = 0;
        for (unsigned long k = 1; k < h; k++) { re[k] = ir[k * is]; im[k] = ii[k * is]; re[n - k] = re[k]; im[n - k] = -im[k]; }
        cdft(re, im, n, +1);
        for (unsigned long k = 0; k < h; k++) { ore[k * os] = re[2 * k]; oim[k * os] = re[2 * k + 1]; }
    }
    free(re); free(im);
}
static int ok_len(vlen n) {
    /* tamanhos aceitos pelo vDSP: f * 2^k com f em {1, 3, 5, 15} */
    if (!n) return 0;
    while (!(n & 1)) n >>= 1;
    return n == 1 || n == 3 || n == 5 || n == 15;
}

/* ---------------------------------------------------------------- DFT: interface antiga (CreateSetup + zop com direção) */
typedef struct { unsigned long n; int dir, real; int dct; } dftf_t;   /* mesmo começo do setup de vDSP_DFT_zop_CreateSetup */
void *vDSP_DFT_CreateSetup(void *prev, vlen length) {
    (void)prev;
    if (!length || !ok_len(length)) return 0;
    dftf_t *s = calloc(1, sizeof *s);
    if (s) { s->n = length; s->dir = 1; }
    return s;
}
void vDSP_DFT_zop(const void *setup, const float *ir, const float *ii, vstride is, float *or_, float *oi, vstride os, int direction) {
    const dftf_t *s = setup;
    if (!s || !ir || !ii || !or_ || !oi) return;
    unsigned long n = s->n;
    double *re = malloc(sizeof(double) * n), *im = malloc(sizeof(double) * n);
    if (!re || !im) { free(re); free(im); return; }
    for (unsigned long k = 0; k < n; k++) { re[k] = ir[k * is]; im[k] = ii[k * is]; }
    cdft(re, im, n, direction >= 0 ? -1 : 1);
    for (unsigned long k = 0; k < n; k++) { or_[k * os] = (float)re[k]; oi[k * os] = (float)im[k]; }
    free(re); free(im);
}

/* ---------------------------------------------------------------- DCT (tipos II, III e IV; sem normalização). O setup é
 * liberado por vDSP_DFT_DestroySetup (um bloco só de malloc). */
void *vDSP_DCT_CreateSetup(void *prev, vlen length, int type) {
    (void)prev;
    if (!length || (type != 2 && type != 3 && type != 4)) return 0;
    dftf_t *s = calloc(1, sizeof *s);
    if (s) { s->n = length; s->dir = 1; s->real = 2; s->dct = type; }
    return s;
}
void vDSP_DCT_Execute(const void *setup, const float *in, float *out) {
    const dftf_t *s = setup;
    if (!s || !in || !out) return;
    unsigned long n = s->n;
    double *y = malloc(sizeof(double) * n);
    if (!y) return;
    for (unsigned long k = 0; k < n; k++) {
        double acc = 0;
        for (unsigned long t = 0; t < n; t++) {
            double ang;
            if (s->dct == 2) ang = PI / (double)n * ((double)t + 0.5) * (double)k;
            else if (s->dct == 3) ang = PI / (double)n * (double)t * ((double)k + 0.5);
            else ang = PI / (double)n * ((double)t + 0.5) * ((double)k + 0.5);
            double w = (s->dct == 3 && t == 0) ? 0.5 : 1.0;
            acc += w * in[t] * cos(ang);
        }
        y[k] = acc;
    }
    for (unsigned long k = 0; k < n; k++) out[k] = (float)y[k];
    free(y);
}

/* ---------------------------------------------------------------- DFT em double */
typedef struct { unsigned long n; int dir, real; } dftd_t;
static void *dftd_new(vlen n, int dir, int real) {
    if (!n || !ok_len(n) || (real && (n & 1))) return 0;
    dftd_t *s = malloc(sizeof *s);
    if (s) { s->n = n; s->dir = dir; s->real = real; }
    return s;
}
void *vDSP_DFT_zop_CreateSetupD(void *prev, vlen length, int direction) { (void)prev; return dftd_new(length, direction, 0); }
void *vDSP_DFT_zrop_CreateSetupD(void *prev, vlen length, int direction) { (void)prev; return dftd_new(length, direction, 1); }
void vDSP_DFT_DestroySetupD(void *setup) { free(setup); }
void vDSP_DFT_ExecuteD(const void *setup, const double *ir, const double *ii, double *or_, double *oi) {
    const dftd_t *s = setup;
    if (!s || !ir || !ii || !or_ || !oi) return;
    if (s->real) { rdft_pack(ir, ii, or_, oi, s->n, s->dir, 1, 1); return; }
    unsigned long n = s->n;
    double *re = malloc(sizeof(double) * n), *im = malloc(sizeof(double) * n);
    if (!re || !im) { free(re); free(im); return; }
    memcpy(re, ir, sizeof(double) * n); memcpy(im, ii, sizeof(double) * n);
    cdft(re, im, n, s->dir >= 0 ? -1 : 1);
    memcpy(or_, re, sizeof(double) * n); memcpy(oi, im, sizeof(double) * n);
    free(re); free(im);
}

/* ---------------------------------------------------------------- DFT intercalada (DSPComplex). Complexa: N pontos.
 * Real para complexo: N amostras reais em N/2 pares, saída empacotada como no zrop (Ori[0] = DC, Nyquist). */
typedef struct { unsigned long n; int dir, r2c, dbl; } dfti_t;
static void *dfti_new(vlen n, int dir, int r2c, int dbl) {
    if (!n || !ok_len(n) || (r2c && (n & 1))) return 0;
    dfti_t *s = malloc(sizeof *s);
    if (s) { s->n = n; s->dir = dir; s->r2c = r2c; s->dbl = dbl; }
    return s;
}
void *vDSP_DFT_Interleaved_CreateSetup(void *prev, vlen length, int direction, int r2c) { (void)prev; return dfti_new(length, direction, r2c, 0); }
void *vDSP_DFT_Interleaved_CreateSetupD(void *prev, vlen length, int direction, int r2c) { (void)prev; return dfti_new(length, direction, r2c, 1); }
void vDSP_DFT_Interleaved_DestroySetup(void *s) { free(s); }
void vDSP_DFT_Interleaved_DestroySetupD(void *s) { free(s); }
static void dfti_run(const dfti_t *s, const void *in, void *out) {
    unsigned long n = s->n, m = s->r2c ? n / 2 : n;
    double *re = malloc(sizeof(double) * n), *im = malloc(sizeof(double) * n), *o1 = malloc(sizeof(double) * n), *o2 = malloc(sizeof(double) * n);
    if (!re || !im || !o1 || !o2) { free(re); free(im); free(o1); free(o2); return; }
    const float *fi = in; const double *di = in;
    for (unsigned long k = 0; k < m; k++) { re[k] = s->dbl ? di[2 * k] : fi[2 * k]; im[k] = s->dbl ? di[2 * k + 1] : fi[2 * k + 1]; }
    if (s->r2c) rdft_pack(re, im, o1, o2, n, s->dir, 1, 1);
    else { cdft(re, im, n, s->dir >= 0 ? -1 : 1); memcpy(o1, re, sizeof(double) * n); memcpy(o2, im, sizeof(double) * n); }
    float *fo = out; double *dout = out;
    for (unsigned long k = 0; k < m; k++) {
        if (s->dbl) { dout[2 * k] = o1[k]; dout[2 * k + 1] = o2[k]; } else { fo[2 * k] = (float)o1[k]; fo[2 * k + 1] = (float)o2[k]; }
    }
    free(re); free(im); free(o1); free(o2);
}
void vDSP_DFT_Interleaved_Execute(const void *setup, const cpf_t *in, cpf_t *out) { if (setup && in && out) dfti_run(setup, in, out); }
void vDSP_DFT_Interleaved_ExecuteD(const void *setup, const cpd_t *in, cpd_t *out) { if (setup && in && out) dfti_run(setup, in, out); }

/* ---------------------------------------------------------------- FFT de 16 e 32 pontos fixos */
static void fftv(unsigned long n, float *or_, float *oi, const float *ir, const float *ii, vstride st, int dir) {
    double re[32], im[32];
    for (unsigned long k = 0; k < n; k++) { re[k] = ir[k * st]; im[k] = ii[k * st]; }
    cdft(re, im, n, dir >= 0 ? -1 : 1);
    for (unsigned long k = 0; k < n; k++) { or_[k * st] = (float)re[k]; oi[k * st] = (float)im[k]; }
}
void vDSP_FFT16_zopv(float *or_, float *oi, const float *ir, const float *ii, int dir) { fftv(16, or_, oi, ir, ii, 1, dir); }
void vDSP_FFT32_zopv(float *or_, float *oi, const float *ir, const float *ii, int dir) { fftv(32, or_, oi, ir, ii, 1, dir); }
void vDSP_FFT16_copv(float *out, const float *in, int dir) { fftv(16, out, out + 1, in, in + 1, 2, dir); }
void vDSP_FFT32_copv(float *out, const float *in, int dir) { fftv(32, out, out + 1, in, in + 1, 2, dir); }

/* ---------------------------------------------------------------- FFT 3*2^n e 5*2^n (complexa, fora do lugar) */
#define FFTF(NAME, S, Z, T, F) \
void vDSP_##NAME##S(void *setup, const Z *a, vstride ia, const Z *c, vstride ic, vlen log2n, int dir) { \
    (void)setup; if (!a || !c) return; unsigned long n = (unsigned long)F << log2n; \
    double *re = malloc(sizeof(double) * n), *im = malloc(sizeof(double) * n); if (!re || !im) { free(re); free(im); return; } \
    for (unsigned long k = 0; k < n; k++) { re[k] = RE(a, k, ia); im[k] = IM(a, k, ia); } \
    cdft(re, im, n, dir >= 0 ? -1 : 1); \
    for (unsigned long k = 0; k < n; k++) { RE(c, k, ic) = (T)re[k]; IM(c, k, ic) = (T)im[k]; } free(re); free(im); }
FFTF(fft3_zop, , zf_t, float, 3)
FFTF(fft3_zop, D, zd_t, double, 3)
FFTF(fft5_zop, , zf_t, float, 5)
FFTF(fft5_zop, D, zd_t, double, 5)

/* ---------------------------------------------------------------- FFT 1D com buffer temporário e múltiplas (fftm) */
void vDSP_fft_zip(void *setup, const zf_t *c, vstride ic, vlen log2n, int dir);
void vDSP_fft_zop(void *setup, const zf_t *a, vstride ia, const zf_t *c, vstride ic, vlen log2n, int dir);
void vDSP_fft_zrip(void *setup, const zf_t *c, vstride ic, vlen log2n, int dir);
void vDSP_fft_zrop(void *setup, const zf_t *a, vstride ia, const zf_t *c, vstride ic, vlen log2n, int dir);
void vDSP_fft_zipD(void *setup, const zd_t *c, vstride ic, vlen log2n, int dir);
void vDSP_fft_zopD(void *setup, const zd_t *a, vstride ia, const zd_t *c, vstride ic, vlen log2n, int dir);
void vDSP_fft_zripD(void *setup, const zd_t *c, vstride ic, vlen log2n, int dir);
void vDSP_fft_zropD(void *setup, const zd_t *a, vstride ia, const zd_t *c, vstride ic, vlen log2n, int dir);
void vDSP_fft_zript(void *setup, const zf_t *c, vstride ic, const zf_t *buf, vstride ib, vlen log2n, int dir);

/* o buffer temporário é opcional: a área de trabalho é alocada pelas versões sem t */
#define FFTT(S, Z) \
void vDSP_fft_zipt##S(void *setup, const Z *c, vstride ic, const Z *buf, vlen log2n, int dir) { (void)buf; vDSP_fft_zip##S(setup, c, ic, log2n, dir); } \
void vDSP_fft_zopt##S(void *setup, const Z *a, vstride ia, const Z *c, vstride ic, const Z *buf, vlen log2n, int dir) { (void)buf; vDSP_fft_zop##S(setup, a, ia, c, ic, log2n, dir); } \
void vDSP_fft_zropt##S(void *setup, const Z *a, vstride ia, const Z *c, vstride ic, const Z *buf, vlen log2n, int dir) { (void)buf; vDSP_fft_zrop##S(setup, a, ia, c, ic, log2n, dir); } \
void vDSP_fftm_zip##S(void *setup, const Z *c, vstride ic, vstride im, vlen log2n, vlen m, int dir) { \
    for (vlen k = 0; k < m; k++) { Z z = {c->realp + k * im, c->imagp + k * im}; vDSP_fft_zip##S(setup, &z, ic, log2n, dir); } } \
void vDSP_fftm_zop##S(void *setup, const Z *a, vstride ia, vstride ima, const Z *c, vstride ic, vstride imc, vlen log2n, vlen m, int dir) { \
    for (vlen k = 0; k < m; k++) { Z x = {a->realp + k * ima, a->imagp + k * ima}, z = {c->realp + k * imc, c->imagp + k * imc}; vDSP_fft_zop##S(setup, &x, ia, &z, ic, log2n, dir); } } \
void vDSP_fftm_zrip##S(void *setup, const Z *c, vstride ic, vstride im, vlen log2n, vlen m, int dir) { \
    for (vlen k = 0; k < m; k++) { Z z = {c->realp + k * im, c->imagp + k * im}; vDSP_fft_zrip##S(setup, &z, ic, log2n, dir); } } \
void vDSP_fftm_zrop##S(void *setup, const Z *a, vstride ia, vstride ima, const Z *c, vstride ic, vstride imc, vlen log2n, vlen m, int dir) { \
    for (vlen k = 0; k < m; k++) { Z x = {a->realp + k * ima, a->imagp + k * ima}, z = {c->realp + k * imc, c->imagp + k * imc}; vDSP_fft_zrop##S(setup, &x, ia, &z, ic, log2n, dir); } } \
void vDSP_fftm_zipt##S(void *setup, const Z *c, vstride ic, vstride im, const Z *buf, vlen log2n, vlen m, int dir) { (void)buf; vDSP_fftm_zip##S(setup, c, ic, im, log2n, m, dir); } \
void vDSP_fftm_zopt##S(void *setup, const Z *a, vstride ia, vstride ima, const Z *c, vstride ic, vstride imc, const Z *buf, vlen log2n, vlen m, int dir) { (void)buf; vDSP_fftm_zop##S(setup, a, ia, ima, c, ic, imc, log2n, m, dir); } \
void vDSP_fftm_zript##S(void *setup, const Z *c, vstride ic, vstride im, const Z *buf, vlen log2n, vlen m, int dir) { (void)buf; vDSP_fftm_zrip##S(setup, c, ic, im, log2n, m, dir); } \
void vDSP_fftm_zropt##S(void *setup, const Z *a, vstride ia, vstride ima, const Z *c, vstride ic, vstride imc, const Z *buf, vlen log2n, vlen m, int dir) { (void)buf; vDSP_fftm_zrop##S(setup, a, ia, ima, c, ic, imc, log2n, m, dir); }
FFTT(, zf_t)
FFTT(D, zd_t)
void vDSP_fft_ziptD(void *setup, const zd_t *c, vstride ic, const zd_t *buf, vlen log2n, int dir);
void vDSP_fft_zriptD(void *setup, const zd_t *c, vstride ic, const zd_t *buf, vstride ib, vlen log2n, int dir);

/* ---------------------------------------------------------------- FFT 2D. Elemento (linha r, coluna k) em r*IC1 + k*IC0;
 * IC1 = 0 quer dizer linhas contíguas (2^Log2N0 * IC0). N0 = 2^Log2N0 colunas, N1 = 2^Log2N1 linhas. */
static void c2d(double *re, double *im, unsigned long n0, unsigned long n1, int sign) {
    double *tr = malloc(sizeof(double) * n1), *ti = malloc(sizeof(double) * n1);
    if (!tr || !ti) { free(tr); free(ti); return; }
    for (unsigned long r = 0; r < n1; r++) cdft(re + r * n0, im + r * n0, n0, sign);
    for (unsigned long k = 0; k < n0; k++) {
        for (unsigned long r = 0; r < n1; r++) { tr[r] = re[r * n0 + k]; ti[r] = im[r * n0 + k]; }
        cdft(tr, ti, n1, sign);
        for (unsigned long r = 0; r < n1; r++) { re[r * n0 + k] = tr[r]; im[r * n0 + k] = ti[r]; }
    }
    free(tr); free(ti);
}
/* transformada real de uma coluna de N1 valores, empacotada na própria coluna (linhas 2j/2j+1 = Re/Im do termo j;
 * linha 0 = DC, linha 1 = Nyquist). dir >= 0 direta, sem o fator 2. */
static void rcol(double *v, unsigned long n1, int dir) {
    if (n1 < 2) return;
    unsigned long h = n1 / 2;
    double *re = malloc(sizeof(double) * n1), *im = malloc(sizeof(double) * n1);
    if (!re || !im) { free(re); free(im); return; }
    if (dir >= 0) {
        for (unsigned long r = 0; r < n1; r++) { re[r] = v[r]; im[r] = 0; }
        cdft(re, im, n1, -1);
        v[0] = re[0]; v[1] = re[h];
        for (unsigned long j = 1; j < h; j++) { v[2 * j] = re[j]; v[2 * j + 1] = im[j]; }
    } else {
        re[0] = v[0]; im[0] = 0; re[h] = v[1]; im[h] = 0;
        for (unsigned long j = 1; j < h; j++) { re[j] = v[2 * j]; im[j] = v[2 * j + 1]; re[n1 - j] = re[j]; im[n1 - j] = -im[j]; }
        cdft(re, im, n1, +1);
        for (unsigned long r = 0; r < n1; r++) v[r] = re[r];
    }
    free(re); free(im);
}
/* 2D real: N0 reais por linha guardados como N0/2 complexos (zrip) */
static void r2d(double *re, double *im, unsigned long h0, unsigned long n1, int dir) {
    unsigned long n0 = 2 * h0;
    double *col = malloc(sizeof(double) * n1), *tr = malloc(sizeof(double) * n1), *ti = malloc(sizeof(double) * n1);
    if (!col || !tr || !ti) { free(col); free(tr); free(ti); return; }
    if (dir >= 0) {
        for (unsigned long r = 0; r < n1; r++) rdft_pack(re + r * h0, im + r * h0, re + r * h0, im + r * h0, n0, 1, 1, 1);
        for (unsigned long k = 1; k < h0; k++) {
            for (unsigned long r = 0; r < n1; r++) { tr[r] = re[r * h0 + k]; ti[r] = im[r * h0 + k]; }
            cdft(tr, ti, n1, -1);
            for (unsigned long r = 0; r < n1; r++) { re[r * h0 + k] = tr[r]; im[r * h0 + k] = ti[r]; }
        }
        for (unsigned long r = 0; r < n1; r++) col[r] = re[r * h0];
        rcol(col, n1, 1);
        for (unsigned long r = 0; r < n1; r++) { re[r * h0] = col[r]; col[r] = im[r * h0]; }
        rcol(col, n1, 1);
        for (unsigned long r = 0; r < n1; r++) im[r * h0] = col[r];
    } else {
        for (unsigned long r = 0; r < n1; r++) col[r] = re[r * h0];
        rcol(col, n1, -1);
        for (unsigned long r = 0; r < n1; r++) { re[r * h0] = col[r]; col[r] = im[r * h0]; }
        rcol(col, n1, -1);
        for (unsigned long r = 0; r < n1; r++) im[r * h0] = col[r];
        for (unsigned long k = 1; k < h0; k++) {
            for (unsigned long r = 0; r < n1; r++) { tr[r] = re[r * h0 + k]; ti[r] = im[r * h0 + k]; }
            cdft(tr, ti, n1, +1);
            for (unsigned long r = 0; r < n1; r++) { re[r * h0 + k] = tr[r]; im[r * h0 + k] = ti[r]; }
        }
        for (unsigned long r = 0; r < n1; r++) rdft_pack(re + r * h0, im + r * h0, re + r * h0, im + r * h0, n0, -1, 1, 1);
    }
    free(col); free(tr); free(ti);
}
/* real = 1: a grade tem N0/2 colunas complexas */
#define FFT2D(S, Z, T) \
static void f2d##S(const Z *a, vstride ia0, vstride ia1, const Z *c, vstride ic0, vstride ic1, vlen l0, vlen l1, int dir, int real) { \
    if (!a || !c) return; unsigned long n0 = 1ul << l0, n1 = 1ul << l1, w = real ? n0 / 2 : n0; \
    if (real && n0 < 2) return; \
    if (!ia1) ia1 = (vstride)w * ia0; if (!ic1) ic1 = (vstride)w * ic0; \
    double *re = malloc(sizeof(double) * w * n1), *im = malloc(sizeof(double) * w * n1); if (!re || !im) { free(re); free(im); return; } \
    for (unsigned long r = 0; r < n1; r++) for (unsigned long k = 0; k < w; k++) { re[r * w + k] = a->realp[r * ia1 + k * ia0]; im[r * w + k] = a->imagp[r * ia1 + k * ia0]; } \
    if (real) r2d(re, im, w, n1, dir); else c2d(re, im, n0, n1, dir >= 0 ? -1 : 1); \
    for (unsigned long r = 0; r < n1; r++) for (unsigned long k = 0; k < w; k++) { c->realp[r * ic1 + k * ic0] = (T)re[r * w + k]; c->imagp[r * ic1 + k * ic0] = (T)im[r * w + k]; } \
    free(re); free(im); } \
void vDSP_fft2d_zip##S(void *setup, const Z *c, vstride ic0, vstride ic1, vlen l0, vlen l1, int dir) { (void)setup; f2d##S(c, ic0, ic1, c, ic0, ic1, l0, l1, dir, 0); } \
void vDSP_fft2d_zop##S(void *setup, const Z *a, vstride ia0, vstride ia1, const Z *c, vstride ic0, vstride ic1, vlen l0, vlen l1, int dir) { (void)setup; f2d##S(a, ia0, ia1, c, ic0, ic1, l0, l1, dir, 0); } \
void vDSP_fft2d_zrip##S(void *setup, const Z *c, vstride ic0, vstride ic1, vlen l0, vlen l1, int dir) { (void)setup; f2d##S(c, ic0, ic1, c, ic0, ic1, l0, l1, dir, 1); } \
void vDSP_fft2d_zrop##S(void *setup, const Z *a, vstride ia0, vstride ia1, const Z *c, vstride ic0, vstride ic1, vlen l0, vlen l1, int dir) { (void)setup; f2d##S(a, ia0, ia1, c, ic0, ic1, l0, l1, dir, 1); } \
void vDSP_fft2d_zipt##S(void *setup, const Z *c, vstride ic0, vstride ic1, const Z *buf, vlen l0, vlen l1, int dir) { (void)buf; vDSP_fft2d_zip##S(setup, c, ic0, ic1, l0, l1, dir); } \
void vDSP_fft2d_zopt##S(void *setup, const Z *a, vstride ia0, vstride ia1, const Z *c, vstride ic0, vstride ic1, const Z *buf, vlen l0, vlen l1, int dir) { (void)buf; vDSP_fft2d_zop##S(setup, a, ia0, ia1, c, ic0, ic1, l0, l1, dir); } \
void vDSP_fft2d_zript##S(void *setup, const Z *c, vstride ic0, vstride ic1, const Z *buf, vlen l0, vlen l1, int dir) { (void)buf; vDSP_fft2d_zrip##S(setup, c, ic0, ic1, l0, l1, dir); } \
void vDSP_fft2d_zropt##S(void *setup, const Z *a, vstride ia0, vstride ia1, const Z *c, vstride ic0, vstride ic1, const Z *buf, vlen l0, vlen l1, int dir) { (void)buf; vDSP_fft2d_zrop##S(setup, a, ia0, ia1, c, ic0, ic1, l0, l1, dir); }
FFT2D(, zf_t, float)
FFT2D(D, zd_t, double)

/* ================================================================ biquad em double (setup próprio: vDSP_biquad_SetupD) */
typedef struct { unsigned long m; double c[1]; } biquadd_t;
void *vDSP_biquad_CreateSetupD(const double *coeffs, vlen m) {
    if (!coeffs || !m) return 0;
    biquadd_t *s = malloc(sizeof *s + sizeof(double) * 5 * m);
    if (!s) return 0;
    s->m = m; memcpy(s->c, coeffs, sizeof(double) * 5 * m);
    return s;
}
void vDSP_biquad_DestroySetupD(void *s) { free(s); }
/* Delay: 2*M + 2 doubles (x[n-1], x[n-2] e, por seção, y[n-1], y[n-2]), como no vDSP_biquad */
void vDSP_biquadD(const void *setup, double *delay, const double *x, vstride ix, double *y, vstride iy, vlen n) {
    const biquadd_t *s = setup;
    if (!s || !delay) return;
    for (vlen i = 0; i < n; i++) {
        double in = x[i * ix], x1 = delay[0], x2 = delay[1];
        delay[1] = delay[0]; delay[0] = in;
        for (unsigned long k = 0; k < s->m; k++) {
            const double *c = s->c + 5 * k; double *d = delay + 2 + 2 * k;
            double out = c[0] * in + c[1] * x1 + c[2] * x2 - c[3] * d[0] - c[4] * d[1];
            x1 = d[0]; x2 = d[1]; d[1] = d[0]; d[0] = out; in = out;
        }
        y[i * iy] = in;
    }
}

/* biquad de vários canais em double: coeficientes [seção][canal][5]; alvos opcionais que os coeficientes perseguem
 * por amostra (c += rate * (alvo - c) até a diferença ficar abaixo do limiar) */
typedef struct { unsigned long m, ch; double *c, *st, *tgt; double rate, thr; unsigned char *off; } biqmd_t;
void *vDSP_biquadm_CreateSetupD(const double *coeffs, vlen m, vlen ch) {
    if (!coeffs || !m || !ch) return 0;
    biqmd_t *s = calloc(1, sizeof *s);
    if (!s) return 0;
    s->m = m; s->ch = ch;
    s->c = malloc(sizeof(double) * 5 * m * ch); s->st = calloc((2 * m + 2) * ch, sizeof(double)); s->off = calloc(ch, 1);
    if (!s->c || !s->st || !s->off) { free(s->c); free(s->st); free(s->off); free(s); return 0; }
    memcpy(s->c, coeffs, sizeof(double) * 5 * m * ch);
    return s;
}
void vDSP_biquadm_DestroySetupD(void *setup) { biqmd_t *s = setup; if (s) { free(s->c); free(s->st); free(s->tgt); free(s->off); free(s); } }
void vDSP_biquadm_ResetStateD(void *setup) { biqmd_t *s = setup; if (s) for (unsigned long i = 0; i < (2 * s->m + 2) * s->ch; i++) s->st[i] = 0; }
void vDSP_biquadm_CopyStateD(void *dest, const void *src) {
    biqmd_t *d = dest; const biqmd_t *s = src;
    if (!d || !s || d->m != s->m || d->ch != s->ch) return;
    memcpy(d->st, s->st, sizeof(double) * (2 * s->m + 2) * s->ch);
}
void vDSP_biquadm_SetActiveFiltersD(void *setup, const bool *states) {
    biqmd_t *s = setup; if (!s || !states) return;
    for (unsigned long c = 0; c < s->ch; c++) s->off[c] = !states[c];
}
static void biqmd_set(biqmd_t *s, double *dst, const double *cd, const float *cf, vlen sec0, vlen ch0, vlen nsec, vlen nch) {
    for (vlen k = 0; k < nsec; k++)
        for (vlen c = 0; c < nch; c++)
            for (int j = 0; j < 5; j++) {
                vlen src = 5 * (k * nch + c) + j;
                dst[5 * ((sec0 + k) * s->ch + ch0 + c) + j] = cd ? cd[src] : (double)cf[src];
            }
}
void vDSP_biquadm_SetCoefficientsDoubleD(void *setup, const double *coeffs, vlen sec0, vlen ch0, vlen nsec, vlen nch) {
    biqmd_t *s = setup; if (!s || !coeffs || sec0 + nsec > s->m || ch0 + nch > s->ch) return;
    biqmd_set(s, s->c, coeffs, 0, sec0, ch0, nsec, nch);
}
void vDSP_biquadm_SetCoefficientsSingleD(void *setup, const float *coeffs, vlen sec0, vlen ch0, vlen nsec, vlen nch) {
    biqmd_t *s = setup; if (!s || !coeffs || sec0 + nsec > s->m || ch0 + nch > s->ch) return;
    biqmd_set(s, s->c, 0, coeffs, sec0, ch0, nsec, nch);
}
static void biqmd_targets(biqmd_t *s, const double *td, const float *tf, double rate, double thr, vlen sec0, vlen ch0, vlen nsec, vlen nch) {
    if (!s || (!td && !tf) || sec0 + nsec > s->m || ch0 + nch > s->ch) return;
    if (!s->tgt) { s->tgt = malloc(sizeof(double) * 5 * s->m * s->ch); if (!s->tgt) return; memcpy(s->tgt, s->c, sizeof(double) * 5 * s->m * s->ch); }
    biqmd_set(s, s->tgt, td, tf, sec0, ch0, nsec, nch);
    s->rate = rate; s->thr = thr;
}
void vDSP_biquadm_SetTargetsDoubleD(void *setup, const double *t, double rate, double thr, vlen sec0, vlen ch0, vlen nsec, vlen nch) { biqmd_targets(setup, t, 0, rate, thr, sec0, ch0, nsec, nch); }
void vDSP_biquadm_SetTargetsSingleD(void *setup, const float *t, double rate, double thr, vlen sec0, vlen ch0, vlen nsec, vlen nch) { biqmd_targets(setup, 0, t, rate, thr, sec0, ch0, nsec, nch); }
void vDSP_biquadmD(void *setup, const double **x, vstride ix, double **y, vstride iy, vlen n) {
    biqmd_t *s = setup;
    if (!s || !x || !y) return;
    unsigned long nc = 5 * s->m * s->ch;
    for (vlen i = 0; i < n; i++) {
        if (s->tgt) {
            int moving = 0;
            for (unsigned long j = 0; j < nc; j++) {
                double d = s->tgt[j] - s->c[j];
                if (dabs(d) <= s->thr) s->c[j] = s->tgt[j]; else { s->c[j] += s->rate * d; moving = 1; }
            }
            if (!moving) { free(s->tgt); s->tgt = 0; }
        }
        for (unsigned long ch = 0; ch < s->ch; ch++) {
            double in = x[ch][i * ix];
            if (s->off[ch]) { y[ch][i * iy] = in; continue; }
            double *st = s->st + ch * (2 * s->m + 2), x1 = st[0], x2 = st[1];
            st[1] = st[0]; st[0] = in;
            for (unsigned long k = 0; k < s->m; k++) {
                const double *c = s->c + 5 * (k * s->ch + ch);
                double *d = st + 2 + 2 * k, out = c[0] * in + c[1] * x1 + c[2] * x2 - c[3] * d[0] - c[4] * d[1];
                x1 = d[0]; x2 = d[1]; d[1] = d[0]; d[0] = out; in = out;
            }
            y[ch][i * iy] = in;
        }
    }
}
#undef vDSP_vintb
#undef vDSP_meamgv
#undef vDSP_vfix16
#undef vDSP_vlint
#undef vDSP_vsort
