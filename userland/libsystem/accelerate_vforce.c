/*
 * mOS libSystem — Accelerate (vecLib/libvMisc): o vForce inteiro (vvsin, vvpow, vvcosisin... em float e double, com os
 * nomes de Fortran VVSIN e vvsin_) e as funções de 4 floats do vfp.h (vsinf, vpowf, vclassifyf, vtablelookup...).
 *
 * O vForce aplica a função da libm a cada elemento: y[i] = f(x[i]) para *n elementos (n <= 0 não faz nada), e as de dois
 * argumentos seguem a ordem do vForce.h (z, y, x): vvdiv z = y/x, vvpow z = pow(x, y), vvatan2 z = atan2(y, x),
 * vvfmod/vvremainder/vvcopysign/vvnextafter z = f(y, x); vvpows usa o *y escalar; vvsincos grava o seno em z e o cosseno
 * em y; vvcosisin grava cos + i·sin como pares (real, imaginário); vvint trunca e vvnint arredonda para o mais próximo,
 * empate para o par. As do vfp.h fazem o mesmo nas 4 posições de um vFloat. A precisão é a da libm do mOS (o vForce da
 * Apple também não promete o último bit). As que já existiam (accelerate_mais.c, accelerate_wa.c) não são repetidas: os
 * apelidos de Fortran delas chamam as de lá.
 */
#include <stddef.h>
#include <stdint.h>

double sqrt(double), cbrt(double), exp(double), exp2(double), expm1(double), log(double), log10(double), log1p(double);
double log2(double), logb(double), fabs(double), sin(double), cos(double), tan(double), asin(double), acos(double);
double atan(double), sinh(double), cosh(double), tanh(double), asinh(double), acosh(double), atanh(double), trunc(double);
double nearbyint(double), ceil(double), floor(double), __sinpi(double), __cospi(double), __tanpi(double);
double pow(double, double), atan2(double, double), fmod(double, double), remainder(double, double);
double copysign(double, double), nextafter(double, double);
float sqrtf(float), cbrtf(float), expf(float), exp2f(float), expm1f(float), logf(float), log10f(float), log1pf(float);
float log2f(float), logbf(float), fabsf(float), sinf(float), cosf(float), tanf(float), asinf(float), acosf(float);
float atanf(float), sinhf(float), coshf(float), tanhf(float), asinhf(float), acoshf(float), atanhf(float), truncf(float);
float nearbyintf(float), ceilf(float), floorf(float), __sinpif(float), __cospif(float), __tanpif(float);
float powf(float, float), atan2f(float, float), fmodf(float, float), remainderf(float, float);
float copysignf(float, float), nextafterf(float, float), remquof(float, float, int *), scalbnf(float, int);

static int vn(const int *n) { return n && *n > 0 ? *n : 0; }

/* ---------------------------------------------------------------- vForce: y[i] = f(x[i]), z[i] = f(y[i], x[i]) */
void vvcbrt(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = cbrt(v); } }
void vvcbrtf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = cbrtf(v); } }
void vvrsqrt(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = 1.0 / sqrt(v); } }
void vvrsqrtf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = 1.f / sqrtf(v); } }
void vvrec(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = 1.0 / v; } }
void vvexp2(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = exp2(v); } }
void vvexp2f(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = exp2f(v); } }
void vvexpm1(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = expm1(v); } }
void vvexpm1f(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = expm1f(v); } }
void vvlog10(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = log10(v); } }
void vvlog1p(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = log1p(v); } }
void vvlog2(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = log2(v); } }
void vvlog2f(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = log2f(v); } }
void vvlogb(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = logb(v); } }
void vvlogbf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = logbf(v); } }
void vvfabs(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = fabs(v); } }
void vvfabsf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = fabsf(v); } }
void vvsin(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = sin(v); } }
void vvcos(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = cos(v); } }
void vvtan(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = tan(v); } }
void vvtanf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = tanf(v); } }
void vvasin(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = asin(v); } }
void vvasinf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = asinf(v); } }
void vvacos(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = acos(v); } }
void vvacosf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = acosf(v); } }
void vvatan(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = atan(v); } }
void vvatanf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = atanf(v); } }
void vvsinh(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = sinh(v); } }
void vvsinhf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = sinhf(v); } }
void vvcosh(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = cosh(v); } }
void vvcoshf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = coshf(v); } }
void vvtanh(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = tanh(v); } }
void vvtanhf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = tanhf(v); } }
void vvasinh(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = asinh(v); } }
void vvasinhf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = asinhf(v); } }
void vvacosh(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = acosh(v); } }
void vvacoshf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = acoshf(v); } }
void vvatanh(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = atanh(v); } }
void vvatanhf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = atanhf(v); } }
void vvint(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = trunc(v); } }
void vvintf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = truncf(v); } }
void vvnint(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = nearbyint(v); } }
void vvnintf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = nearbyintf(v); } }
void vvceil(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = ceil(v); } }
void vvceilf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = ceilf(v); } }
void vvfloor(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = floor(v); } }
void vvfloorf(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = floorf(v); } }
void vvsinpi(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = __sinpi(v); } }
void vvsinpif(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = __sinpif(v); } }
void vvcospi(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = __cospi(v); } }
void vvcospif(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = __cospif(v); } }
void vvtanpi(double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double v = x[i]; y[i] = __tanpi(v); } }
void vvtanpif(float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float v = x[i]; y[i] = __tanpif(v); } }
void vvdiv(double *z, const double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double a = y[i], b = x[i]; z[i] = a / b; } }
void vvdivf(float *z, const float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float a = y[i], b = x[i]; z[i] = a / b; } }
void vvpow(double *z, const double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double a = y[i], b = x[i]; z[i] = pow(b, a); } }
void vvfmod(double *z, const double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double a = y[i], b = x[i]; z[i] = fmod(a, b); } }
void vvfmodf(float *z, const float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float a = y[i], b = x[i]; z[i] = fmodf(a, b); } }
void vvremainder(double *z, const double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double a = y[i], b = x[i]; z[i] = remainder(a, b); } }
void vvremainderf(float *z, const float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float a = y[i], b = x[i]; z[i] = remainderf(a, b); } }
void vvcopysign(double *z, const double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double a = y[i], b = x[i]; z[i] = copysign(a, b); } }
void vvcopysignf(float *z, const float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float a = y[i], b = x[i]; z[i] = copysignf(a, b); } }
void vvnextafter(double *z, const double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { double a = y[i], b = x[i]; z[i] = nextafter(a, b); } }
void vvnextafterf(float *z, const float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { float a = y[i], b = x[i]; z[i] = nextafterf(a, b); } }
void vvpows(double *z, const double *y, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) z[i] = pow(x[i], *y); }
void vvpowsf(float *z, const float *y, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) z[i] = powf(x[i], *y); }
void vvcosisin(double *C, const double *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { C[2 * i] = cos(x[i]); C[2 * i + 1] = sin(x[i]); } }
void vvcosisinf(float *C, const float *x, const int *n) { int c = vn(n); for (int i = 0; i < c; i++) { C[2 * i] = cosf(x[i]); C[2 * i + 1] = sinf(x[i]); } }

/* ---------------------------------------------------------------- os nomes de Fortran (VVSIN, vvsin_): a mesma função */
void vvatan2(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvatan2f(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvcosf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvexp(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvexpf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvlog(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvlog10f(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvlog1pf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvlogf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvpowf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvrecf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvsincos(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvsincosf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvsinf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvsqrt(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
void vvsqrtf(void *, void *, void *, void *);   /* accelerate_mais.c / accelerate_wa.c */
/* nomes Fortran (VVSIN, vvsin_, VVSIN_): funções de repasse, não alias, porque o libSystem arm64 é Mach-O e o
 * clang não aceita alias em darwin. Todos os argumentos do vForce são ponteiros, então o repasse com quatro
 * ponteiros serve para as funções de dois, três ou quatro argumentos. */
typedef void (*cx_vv4_t)(void *, void *, void *, void *);
#define CX_VV_REPASSE(alvo, nome) void nome(void *a, void *b, void *c, void *d) { ((cx_vv4_t)(void *)alvo)(a, b, c, d); }
CX_VV_REPASSE(vvacos, VVACOS)
CX_VV_REPASSE(vvacos, vvacos_)
CX_VV_REPASSE(vvacos, VVACOS_)
CX_VV_REPASSE(vvacosf, VVACOSF)
CX_VV_REPASSE(vvacosf, vvacosf_)
CX_VV_REPASSE(vvacosf, VVACOSF_)
CX_VV_REPASSE(vvacosh, VVACOSH)
CX_VV_REPASSE(vvacosh, vvacosh_)
CX_VV_REPASSE(vvacosh, VVACOSH_)
CX_VV_REPASSE(vvacoshf, VVACOSHF)
CX_VV_REPASSE(vvacoshf, vvacoshf_)
CX_VV_REPASSE(vvacoshf, VVACOSHF_)
CX_VV_REPASSE(vvasin, VVASIN)
CX_VV_REPASSE(vvasin, vvasin_)
CX_VV_REPASSE(vvasin, VVASIN_)
CX_VV_REPASSE(vvasinf, VVASINF)
CX_VV_REPASSE(vvasinf, vvasinf_)
CX_VV_REPASSE(vvasinf, VVASINF_)
CX_VV_REPASSE(vvasinh, VVASINH)
CX_VV_REPASSE(vvasinh, vvasinh_)
CX_VV_REPASSE(vvasinh, VVASINH_)
CX_VV_REPASSE(vvasinhf, VVASINHF)
CX_VV_REPASSE(vvasinhf, vvasinhf_)
CX_VV_REPASSE(vvasinhf, VVASINHF_)
CX_VV_REPASSE(vvatan, VVATAN)
CX_VV_REPASSE(vvatan, vvatan_)
CX_VV_REPASSE(vvatan, VVATAN_)
void VVATAN2(void *a, void *b, void *c, void *d) { vvatan2(a, b, c, d); }
void vvatan2_(void *a, void *b, void *c, void *d) { vvatan2(a, b, c, d); }
void VVATAN2_(void *a, void *b, void *c, void *d) { vvatan2(a, b, c, d); }
void VVATAN2F(void *a, void *b, void *c, void *d) { vvatan2f(a, b, c, d); }
void vvatan2f_(void *a, void *b, void *c, void *d) { vvatan2f(a, b, c, d); }
void VVATAN2F_(void *a, void *b, void *c, void *d) { vvatan2f(a, b, c, d); }
CX_VV_REPASSE(vvatanf, VVATANF)
CX_VV_REPASSE(vvatanf, vvatanf_)
CX_VV_REPASSE(vvatanf, VVATANF_)
CX_VV_REPASSE(vvatanh, VVATANH)
CX_VV_REPASSE(vvatanh, vvatanh_)
CX_VV_REPASSE(vvatanh, VVATANH_)
CX_VV_REPASSE(vvatanhf, VVATANHF)
CX_VV_REPASSE(vvatanhf, vvatanhf_)
CX_VV_REPASSE(vvatanhf, VVATANHF_)
CX_VV_REPASSE(vvcbrt, VVCBRT)
CX_VV_REPASSE(vvcbrt, vvcbrt_)
CX_VV_REPASSE(vvcbrt, VVCBRT_)
CX_VV_REPASSE(vvcbrtf, VVCBRTF)
CX_VV_REPASSE(vvcbrtf, vvcbrtf_)
CX_VV_REPASSE(vvcbrtf, VVCBRTF_)
CX_VV_REPASSE(vvceil, VVCEIL)
CX_VV_REPASSE(vvceil, vvceil_)
CX_VV_REPASSE(vvceil, VVCEIL_)
CX_VV_REPASSE(vvceilf, VVCEILF)
CX_VV_REPASSE(vvceilf, vvceilf_)
CX_VV_REPASSE(vvceilf, VVCEILF_)
CX_VV_REPASSE(vvcopysign, VVCOPYSIGN)
CX_VV_REPASSE(vvcopysign, vvcopysign_)
CX_VV_REPASSE(vvcopysign, VVCOPYSIGN_)
CX_VV_REPASSE(vvcopysignf, VVCOPYSIGNF)
CX_VV_REPASSE(vvcopysignf, vvcopysignf_)
CX_VV_REPASSE(vvcopysignf, VVCOPYSIGNF_)
CX_VV_REPASSE(vvcos, VVCOS)
CX_VV_REPASSE(vvcos, vvcos_)
CX_VV_REPASSE(vvcos, VVCOS_)
void VVCOSF(void *a, void *b, void *c, void *d) { vvcosf(a, b, c, d); }
void vvcosf_(void *a, void *b, void *c, void *d) { vvcosf(a, b, c, d); }
void VVCOSF_(void *a, void *b, void *c, void *d) { vvcosf(a, b, c, d); }
CX_VV_REPASSE(vvcosh, VVCOSH)
CX_VV_REPASSE(vvcosh, vvcosh_)
CX_VV_REPASSE(vvcosh, VVCOSH_)
CX_VV_REPASSE(vvcoshf, VVCOSHF)
CX_VV_REPASSE(vvcoshf, vvcoshf_)
CX_VV_REPASSE(vvcoshf, VVCOSHF_)
CX_VV_REPASSE(vvcosisin, VVCOSISIN)
CX_VV_REPASSE(vvcosisin, vvcosisin_)
CX_VV_REPASSE(vvcosisin, VVCOSISIN_)
CX_VV_REPASSE(vvcosisinf, VVCOSISINF)
CX_VV_REPASSE(vvcosisinf, vvcosisinf_)
CX_VV_REPASSE(vvcosisinf, VVCOSISINF_)
CX_VV_REPASSE(vvcospi, VVCOSPI)
CX_VV_REPASSE(vvcospi, vvcospi_)
CX_VV_REPASSE(vvcospi, VVCOSPI_)
CX_VV_REPASSE(vvcospif, VVCOSPIF)
CX_VV_REPASSE(vvcospif, vvcospif_)
CX_VV_REPASSE(vvcospif, VVCOSPIF_)
CX_VV_REPASSE(vvdiv, VVDIV)
CX_VV_REPASSE(vvdiv, vvdiv_)
CX_VV_REPASSE(vvdiv, VVDIV_)
CX_VV_REPASSE(vvdivf, VVDIVF)
CX_VV_REPASSE(vvdivf, vvdivf_)
CX_VV_REPASSE(vvdivf, VVDIVF_)
void VVEXP(void *a, void *b, void *c, void *d) { vvexp(a, b, c, d); }
void vvexp_(void *a, void *b, void *c, void *d) { vvexp(a, b, c, d); }
void VVEXP_(void *a, void *b, void *c, void *d) { vvexp(a, b, c, d); }
CX_VV_REPASSE(vvexp2, VVEXP2)
CX_VV_REPASSE(vvexp2, vvexp2_)
CX_VV_REPASSE(vvexp2, VVEXP2_)
CX_VV_REPASSE(vvexp2f, VVEXP2F)
CX_VV_REPASSE(vvexp2f, vvexp2f_)
CX_VV_REPASSE(vvexp2f, VVEXP2F_)
void VVEXPF(void *a, void *b, void *c, void *d) { vvexpf(a, b, c, d); }
void vvexpf_(void *a, void *b, void *c, void *d) { vvexpf(a, b, c, d); }
void VVEXPF_(void *a, void *b, void *c, void *d) { vvexpf(a, b, c, d); }
CX_VV_REPASSE(vvexpm1, VVEXPM1)
CX_VV_REPASSE(vvexpm1, vvexpm1_)
CX_VV_REPASSE(vvexpm1, VVEXPM1_)
CX_VV_REPASSE(vvexpm1f, VVEXPM1F)
CX_VV_REPASSE(vvexpm1f, vvexpm1f_)
CX_VV_REPASSE(vvexpm1f, VVEXPM1F_)
CX_VV_REPASSE(vvfabs, VVFABS)
CX_VV_REPASSE(vvfabs, vvfabs_)
CX_VV_REPASSE(vvfabs, VVFABS_)
CX_VV_REPASSE(vvfabsf, VVFABSF)
CX_VV_REPASSE(vvfabsf, vvfabsf_)
CX_VV_REPASSE(vvfabsf, VVFABSF_)
CX_VV_REPASSE(vvfloor, VVFLOOR)
CX_VV_REPASSE(vvfloor, vvfloor_)
CX_VV_REPASSE(vvfloor, VVFLOOR_)
CX_VV_REPASSE(vvfloorf, VVFLOORF)
CX_VV_REPASSE(vvfloorf, vvfloorf_)
CX_VV_REPASSE(vvfloorf, VVFLOORF_)
CX_VV_REPASSE(vvfmod, VVFMOD)
CX_VV_REPASSE(vvfmod, vvfmod_)
CX_VV_REPASSE(vvfmod, VVFMOD_)
CX_VV_REPASSE(vvfmodf, VVFMODF)
CX_VV_REPASSE(vvfmodf, vvfmodf_)
CX_VV_REPASSE(vvfmodf, VVFMODF_)
CX_VV_REPASSE(vvint, VVINT)
CX_VV_REPASSE(vvint, vvint_)
CX_VV_REPASSE(vvint, VVINT_)
CX_VV_REPASSE(vvintf, VVINTF)
CX_VV_REPASSE(vvintf, vvintf_)
CX_VV_REPASSE(vvintf, VVINTF_)
void VVLOG(void *a, void *b, void *c, void *d) { vvlog(a, b, c, d); }
void vvlog_(void *a, void *b, void *c, void *d) { vvlog(a, b, c, d); }
void VVLOG_(void *a, void *b, void *c, void *d) { vvlog(a, b, c, d); }
CX_VV_REPASSE(vvlog10, VVLOG10)
CX_VV_REPASSE(vvlog10, vvlog10_)
CX_VV_REPASSE(vvlog10, VVLOG10_)
void VVLOG10F(void *a, void *b, void *c, void *d) { vvlog10f(a, b, c, d); }
void vvlog10f_(void *a, void *b, void *c, void *d) { vvlog10f(a, b, c, d); }
void VVLOG10F_(void *a, void *b, void *c, void *d) { vvlog10f(a, b, c, d); }
CX_VV_REPASSE(vvlog1p, VVLOG1P)
CX_VV_REPASSE(vvlog1p, vvlog1p_)
CX_VV_REPASSE(vvlog1p, VVLOG1P_)
void VVLOG1PF(void *a, void *b, void *c, void *d) { vvlog1pf(a, b, c, d); }
void vvlog1pf_(void *a, void *b, void *c, void *d) { vvlog1pf(a, b, c, d); }
void VVLOG1PF_(void *a, void *b, void *c, void *d) { vvlog1pf(a, b, c, d); }
CX_VV_REPASSE(vvlog2, VVLOG2)
CX_VV_REPASSE(vvlog2, vvlog2_)
CX_VV_REPASSE(vvlog2, VVLOG2_)
CX_VV_REPASSE(vvlog2f, VVLOG2F)
CX_VV_REPASSE(vvlog2f, vvlog2f_)
CX_VV_REPASSE(vvlog2f, VVLOG2F_)
CX_VV_REPASSE(vvlogb, VVLOGB)
CX_VV_REPASSE(vvlogb, vvlogb_)
CX_VV_REPASSE(vvlogb, VVLOGB_)
CX_VV_REPASSE(vvlogbf, VVLOGBF)
CX_VV_REPASSE(vvlogbf, vvlogbf_)
CX_VV_REPASSE(vvlogbf, VVLOGBF_)
void VVLOGF(void *a, void *b, void *c, void *d) { vvlogf(a, b, c, d); }
void vvlogf_(void *a, void *b, void *c, void *d) { vvlogf(a, b, c, d); }
void VVLOGF_(void *a, void *b, void *c, void *d) { vvlogf(a, b, c, d); }
CX_VV_REPASSE(vvnextafter, VVNEXTAFTER)
CX_VV_REPASSE(vvnextafter, vvnextafter_)
CX_VV_REPASSE(vvnextafter, VVNEXTAFTER_)
CX_VV_REPASSE(vvnextafterf, VVNEXTAFTERF)
CX_VV_REPASSE(vvnextafterf, vvnextafterf_)
CX_VV_REPASSE(vvnextafterf, VVNEXTAFTERF_)
CX_VV_REPASSE(vvnint, VVNINT)
CX_VV_REPASSE(vvnint, vvnint_)
CX_VV_REPASSE(vvnint, VVNINT_)
CX_VV_REPASSE(vvnintf, VVNINTF)
CX_VV_REPASSE(vvnintf, vvnintf_)
CX_VV_REPASSE(vvnintf, VVNINTF_)
CX_VV_REPASSE(vvpow, VVPOW)
CX_VV_REPASSE(vvpow, vvpow_)
CX_VV_REPASSE(vvpow, VVPOW_)
void VVPOWF(void *a, void *b, void *c, void *d) { vvpowf(a, b, c, d); }
void vvpowf_(void *a, void *b, void *c, void *d) { vvpowf(a, b, c, d); }
void VVPOWF_(void *a, void *b, void *c, void *d) { vvpowf(a, b, c, d); }
CX_VV_REPASSE(vvpows, VVPOWS)
CX_VV_REPASSE(vvpows, vvpows_)
CX_VV_REPASSE(vvpows, VVPOWS_)
CX_VV_REPASSE(vvpowsf, VVPOWSF)
CX_VV_REPASSE(vvpowsf, vvpowsf_)
CX_VV_REPASSE(vvpowsf, VVPOWSF_)
CX_VV_REPASSE(vvrec, VVREC)
CX_VV_REPASSE(vvrec, vvrec_)
CX_VV_REPASSE(vvrec, VVREC_)
void VVRECF(void *a, void *b, void *c, void *d) { vvrecf(a, b, c, d); }
void vvrecf_(void *a, void *b, void *c, void *d) { vvrecf(a, b, c, d); }
void VVRECF_(void *a, void *b, void *c, void *d) { vvrecf(a, b, c, d); }
CX_VV_REPASSE(vvremainder, VVREMAINDER)
CX_VV_REPASSE(vvremainder, vvremainder_)
CX_VV_REPASSE(vvremainder, VVREMAINDER_)
CX_VV_REPASSE(vvremainderf, VVREMAINDERF)
CX_VV_REPASSE(vvremainderf, vvremainderf_)
CX_VV_REPASSE(vvremainderf, VVREMAINDERF_)
CX_VV_REPASSE(vvrsqrt, VVRSQRT)
CX_VV_REPASSE(vvrsqrt, vvrsqrt_)
CX_VV_REPASSE(vvrsqrt, VVRSQRT_)
CX_VV_REPASSE(vvrsqrtf, VVRSQRTF)
CX_VV_REPASSE(vvrsqrtf, vvrsqrtf_)
CX_VV_REPASSE(vvrsqrtf, VVRSQRTF_)
CX_VV_REPASSE(vvsin, VVSIN)
CX_VV_REPASSE(vvsin, vvsin_)
CX_VV_REPASSE(vvsin, VVSIN_)
void VVSINCOS(void *a, void *b, void *c, void *d) { vvsincos(a, b, c, d); }
void vvsincos_(void *a, void *b, void *c, void *d) { vvsincos(a, b, c, d); }
void VVSINCOS_(void *a, void *b, void *c, void *d) { vvsincos(a, b, c, d); }
void VVSINCOSF(void *a, void *b, void *c, void *d) { vvsincosf(a, b, c, d); }
void vvsincosf_(void *a, void *b, void *c, void *d) { vvsincosf(a, b, c, d); }
void VVSINCOSF_(void *a, void *b, void *c, void *d) { vvsincosf(a, b, c, d); }
void VVSINF(void *a, void *b, void *c, void *d) { vvsinf(a, b, c, d); }
void vvsinf_(void *a, void *b, void *c, void *d) { vvsinf(a, b, c, d); }
void VVSINF_(void *a, void *b, void *c, void *d) { vvsinf(a, b, c, d); }
CX_VV_REPASSE(vvsinh, VVSINH)
CX_VV_REPASSE(vvsinh, vvsinh_)
CX_VV_REPASSE(vvsinh, VVSINH_)
CX_VV_REPASSE(vvsinhf, VVSINHF)
CX_VV_REPASSE(vvsinhf, vvsinhf_)
CX_VV_REPASSE(vvsinhf, VVSINHF_)
CX_VV_REPASSE(vvsinpi, VVSINPI)
CX_VV_REPASSE(vvsinpi, vvsinpi_)
CX_VV_REPASSE(vvsinpi, VVSINPI_)
CX_VV_REPASSE(vvsinpif, VVSINPIF)
CX_VV_REPASSE(vvsinpif, vvsinpif_)
CX_VV_REPASSE(vvsinpif, VVSINPIF_)
void VVSQRT(void *a, void *b, void *c, void *d) { vvsqrt(a, b, c, d); }
void vvsqrt_(void *a, void *b, void *c, void *d) { vvsqrt(a, b, c, d); }
void VVSQRT_(void *a, void *b, void *c, void *d) { vvsqrt(a, b, c, d); }
void VVSQRTF(void *a, void *b, void *c, void *d) { vvsqrtf(a, b, c, d); }
void vvsqrtf_(void *a, void *b, void *c, void *d) { vvsqrtf(a, b, c, d); }
void VVSQRTF_(void *a, void *b, void *c, void *d) { vvsqrtf(a, b, c, d); }
CX_VV_REPASSE(vvtan, VVTAN)
CX_VV_REPASSE(vvtan, vvtan_)
CX_VV_REPASSE(vvtan, VVTAN_)
CX_VV_REPASSE(vvtanf, VVTANF)
CX_VV_REPASSE(vvtanf, vvtanf_)
CX_VV_REPASSE(vvtanf, VVTANF_)
CX_VV_REPASSE(vvtanh, VVTANH)
CX_VV_REPASSE(vvtanh, vvtanh_)
CX_VV_REPASSE(vvtanh, VVTANH_)
CX_VV_REPASSE(vvtanhf, VVTANHF)
CX_VV_REPASSE(vvtanhf, vvtanhf_)
CX_VV_REPASSE(vvtanhf, VVTANHF_)
CX_VV_REPASSE(vvtanpi, VVTANPI)
CX_VV_REPASSE(vvtanpi, vvtanpi_)
CX_VV_REPASSE(vvtanpi, VVTANPI_)
CX_VV_REPASSE(vvtanpif, VVTANPIF)
CX_VV_REPASSE(vvtanpif, vvtanpif_)
CX_VV_REPASSE(vvtanpif, VVTANPIF_)

/* ---------------------------------------------------------------- vfp.h: 4 floats por vez */
typedef float vFloat __attribute__((vector_size(16)));
typedef unsigned int vUInt32 __attribute__((vector_size(16)));
typedef int vSInt32 __attribute__((vector_size(16)));
#define V1(nome, f) vFloat nome(vFloat x) { vFloat r; for (int i = 0; i < 4; i++) r[i] = f(x[i]); return r; }
#define V2(nome, f) vFloat nome(vFloat a, vFloat b) { vFloat r; for (int i = 0; i < 4; i++) r[i] = f(a[i], b[i]); return r; }
static float rec1(float v) { return 1.f / v; }
static float rsqrt1(float v) { return 1.f / sqrtf(v); }
static float div2(float a, float b) { return a / b; }
V1(vceilf, ceilf) V1(vfloorf, floorf) V1(vtruncf, truncf) V1(vnintf, nearbyintf) V1(vintf, truncf)
V1(vexpf, expf) V1(vexp2f, exp2f) V1(vexpm1f, expm1f) V1(vlogf, logf) V1(vlog2f, log2f) V1(vlog10f, log10f)
V1(vlog1pf, log1pf) V1(vlogbf, logbf) V1(vsinf, sinf) V1(vcosf, cosf) V1(vtanf, tanf) V1(vsinpif, __sinpif)
V1(vcospif, __cospif) V1(vtanpif, __tanpif) V1(vasinf, asinf) V1(vacosf, acosf) V1(vatanf, atanf) V1(vsinhf, sinhf)
V1(vcoshf, coshf) V1(vtanhf, tanhf) V1(vasinhf, asinhf) V1(vacoshf, acoshf) V1(vatanhf, atanhf) V1(vrecf, rec1)
V1(vsqrtf, sqrtf) V1(vrsqrtf, rsqrt1) V1(vfabsf, fabsf) V1(vfabf, fabsf)
V2(vpowf, powf) V2(vatan2f, atan2f) V2(vdivf, div2) V2(vfmodf, fmodf) V2(vremainderf, remainderf)
V2(vcopysignf, copysignf) V2(vnextafterf, nextafterf)
vFloat vscalbf(vFloat x, vSInt32 n) { vFloat r; for (int i = 0; i < 4; i++) r[i] = scalbnf(x[i], n[i]); return r; }
/* potência inteira por quadrados sucessivos; expoente negativo = 1 / x^-n */
vFloat vipowf(vFloat x, vSInt32 n) {
    vFloat r;
    for (int i = 0; i < 4; i++) {
        long e = n[i];
        int neg = e < 0;
        unsigned long u = neg ? (unsigned long)(-e) : (unsigned long)e;
        float b = x[i], p = 1.f;
        while (u) { if (u & 1) p *= b; b *= b; u >>= 1; }
        r[i] = neg ? 1.f / p : p;
    }
    return r;
}
/* devolve o cosseno e grava o seno */
vFloat vsincosf(vFloat x, vFloat *s) {
    vFloat c;
    for (int i = 0; i < 4; i++) { c[i] = cosf(x[i]); if (s) (*s)[i] = sinf(x[i]); }
    return c;
}
/* o resto e os bits de baixo do quociente (com o sinal dele no bit 31, como o vfp.h descreve) */
vFloat vremquof(vFloat a, vFloat b, vUInt32 *q) {
    vFloat r;
    for (int i = 0; i < 4; i++) {
        int qi = 0;
        r[i] = remquof(a[i], b[i], &qi);
        if (q) (*q)[i] = qi < 0 ? 0x80000000u | (unsigned)(-qi) : (unsigned)qi;
    }
    return r;
}
vUInt32 vsignbitf(vFloat x) {
    vUInt32 r;
    for (int i = 0; i < 4; i++) { union { float f; uint32_t u; } v = {x[i]}; r[i] = v.u >> 31; }
    return r;
}
/* a classe de cada posição nos valores do math.h do macOS: FP_NAN 1, FP_INFINITE 2, FP_ZERO 3, FP_NORMAL 4,
 * FP_SUBNORMAL 5 */
vUInt32 vclassifyf(vFloat x) {
    vUInt32 r;
    for (int i = 0; i < 4; i++) {
        union { float f; uint32_t u; } v = {x[i]};
        uint32_t e = (v.u >> 23) & 0xff, m = v.u & 0x7fffff;
        r[i] = e == 0xff ? (m ? 1u : 2u) : e == 0 ? (m ? 5u : 3u) : 4u;
    }
    return r;
}
vUInt32 vtablelookup(vSInt32 idx, uint32_t *tab) {
    vUInt32 r;
    for (int i = 0; i < 4; i++) r[i] = tab ? tab[idx[i]] : 0;
    return r;
}
