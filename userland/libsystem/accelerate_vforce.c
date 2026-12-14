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
__typeof__(vvacos) VVACOS __attribute__((alias("vvacos")));
__typeof__(vvacos) vvacos_ __attribute__((alias("vvacos")));
__typeof__(vvacos) VVACOS_ __attribute__((alias("vvacos")));
__typeof__(vvacosf) VVACOSF __attribute__((alias("vvacosf")));
__typeof__(vvacosf) vvacosf_ __attribute__((alias("vvacosf")));
__typeof__(vvacosf) VVACOSF_ __attribute__((alias("vvacosf")));
__typeof__(vvacosh) VVACOSH __attribute__((alias("vvacosh")));
__typeof__(vvacosh) vvacosh_ __attribute__((alias("vvacosh")));
__typeof__(vvacosh) VVACOSH_ __attribute__((alias("vvacosh")));
__typeof__(vvacoshf) VVACOSHF __attribute__((alias("vvacoshf")));
__typeof__(vvacoshf) vvacoshf_ __attribute__((alias("vvacoshf")));
__typeof__(vvacoshf) VVACOSHF_ __attribute__((alias("vvacoshf")));
__typeof__(vvasin) VVASIN __attribute__((alias("vvasin")));
__typeof__(vvasin) vvasin_ __attribute__((alias("vvasin")));
__typeof__(vvasin) VVASIN_ __attribute__((alias("vvasin")));
__typeof__(vvasinf) VVASINF __attribute__((alias("vvasinf")));
__typeof__(vvasinf) vvasinf_ __attribute__((alias("vvasinf")));
__typeof__(vvasinf) VVASINF_ __attribute__((alias("vvasinf")));
__typeof__(vvasinh) VVASINH __attribute__((alias("vvasinh")));
__typeof__(vvasinh) vvasinh_ __attribute__((alias("vvasinh")));
__typeof__(vvasinh) VVASINH_ __attribute__((alias("vvasinh")));
__typeof__(vvasinhf) VVASINHF __attribute__((alias("vvasinhf")));
__typeof__(vvasinhf) vvasinhf_ __attribute__((alias("vvasinhf")));
__typeof__(vvasinhf) VVASINHF_ __attribute__((alias("vvasinhf")));
__typeof__(vvatan) VVATAN __attribute__((alias("vvatan")));
__typeof__(vvatan) vvatan_ __attribute__((alias("vvatan")));
__typeof__(vvatan) VVATAN_ __attribute__((alias("vvatan")));
void VVATAN2(void *a, void *b, void *c, void *d) { vvatan2(a, b, c, d); }
void vvatan2_(void *a, void *b, void *c, void *d) { vvatan2(a, b, c, d); }
void VVATAN2_(void *a, void *b, void *c, void *d) { vvatan2(a, b, c, d); }
void VVATAN2F(void *a, void *b, void *c, void *d) { vvatan2f(a, b, c, d); }
void vvatan2f_(void *a, void *b, void *c, void *d) { vvatan2f(a, b, c, d); }
void VVATAN2F_(void *a, void *b, void *c, void *d) { vvatan2f(a, b, c, d); }
__typeof__(vvatanf) VVATANF __attribute__((alias("vvatanf")));
__typeof__(vvatanf) vvatanf_ __attribute__((alias("vvatanf")));
__typeof__(vvatanf) VVATANF_ __attribute__((alias("vvatanf")));
__typeof__(vvatanh) VVATANH __attribute__((alias("vvatanh")));
__typeof__(vvatanh) vvatanh_ __attribute__((alias("vvatanh")));
__typeof__(vvatanh) VVATANH_ __attribute__((alias("vvatanh")));
__typeof__(vvatanhf) VVATANHF __attribute__((alias("vvatanhf")));
__typeof__(vvatanhf) vvatanhf_ __attribute__((alias("vvatanhf")));
__typeof__(vvatanhf) VVATANHF_ __attribute__((alias("vvatanhf")));
__typeof__(vvcbrt) VVCBRT __attribute__((alias("vvcbrt")));
__typeof__(vvcbrt) vvcbrt_ __attribute__((alias("vvcbrt")));
__typeof__(vvcbrt) VVCBRT_ __attribute__((alias("vvcbrt")));
__typeof__(vvcbrtf) VVCBRTF __attribute__((alias("vvcbrtf")));
__typeof__(vvcbrtf) vvcbrtf_ __attribute__((alias("vvcbrtf")));
__typeof__(vvcbrtf) VVCBRTF_ __attribute__((alias("vvcbrtf")));
__typeof__(vvceil) VVCEIL __attribute__((alias("vvceil")));
__typeof__(vvceil) vvceil_ __attribute__((alias("vvceil")));
__typeof__(vvceil) VVCEIL_ __attribute__((alias("vvceil")));
__typeof__(vvceilf) VVCEILF __attribute__((alias("vvceilf")));
__typeof__(vvceilf) vvceilf_ __attribute__((alias("vvceilf")));
__typeof__(vvceilf) VVCEILF_ __attribute__((alias("vvceilf")));
__typeof__(vvcopysign) VVCOPYSIGN __attribute__((alias("vvcopysign")));
__typeof__(vvcopysign) vvcopysign_ __attribute__((alias("vvcopysign")));
__typeof__(vvcopysign) VVCOPYSIGN_ __attribute__((alias("vvcopysign")));
__typeof__(vvcopysignf) VVCOPYSIGNF __attribute__((alias("vvcopysignf")));
__typeof__(vvcopysignf) vvcopysignf_ __attribute__((alias("vvcopysignf")));
__typeof__(vvcopysignf) VVCOPYSIGNF_ __attribute__((alias("vvcopysignf")));
__typeof__(vvcos) VVCOS __attribute__((alias("vvcos")));
__typeof__(vvcos) vvcos_ __attribute__((alias("vvcos")));
__typeof__(vvcos) VVCOS_ __attribute__((alias("vvcos")));
void VVCOSF(void *a, void *b, void *c, void *d) { vvcosf(a, b, c, d); }
void vvcosf_(void *a, void *b, void *c, void *d) { vvcosf(a, b, c, d); }
void VVCOSF_(void *a, void *b, void *c, void *d) { vvcosf(a, b, c, d); }
__typeof__(vvcosh) VVCOSH __attribute__((alias("vvcosh")));
__typeof__(vvcosh) vvcosh_ __attribute__((alias("vvcosh")));
__typeof__(vvcosh) VVCOSH_ __attribute__((alias("vvcosh")));
__typeof__(vvcoshf) VVCOSHF __attribute__((alias("vvcoshf")));
__typeof__(vvcoshf) vvcoshf_ __attribute__((alias("vvcoshf")));
__typeof__(vvcoshf) VVCOSHF_ __attribute__((alias("vvcoshf")));
__typeof__(vvcosisin) VVCOSISIN __attribute__((alias("vvcosisin")));
__typeof__(vvcosisin) vvcosisin_ __attribute__((alias("vvcosisin")));
__typeof__(vvcosisin) VVCOSISIN_ __attribute__((alias("vvcosisin")));
__typeof__(vvcosisinf) VVCOSISINF __attribute__((alias("vvcosisinf")));
__typeof__(vvcosisinf) vvcosisinf_ __attribute__((alias("vvcosisinf")));
__typeof__(vvcosisinf) VVCOSISINF_ __attribute__((alias("vvcosisinf")));
__typeof__(vvcospi) VVCOSPI __attribute__((alias("vvcospi")));
__typeof__(vvcospi) vvcospi_ __attribute__((alias("vvcospi")));
__typeof__(vvcospi) VVCOSPI_ __attribute__((alias("vvcospi")));
__typeof__(vvcospif) VVCOSPIF __attribute__((alias("vvcospif")));
__typeof__(vvcospif) vvcospif_ __attribute__((alias("vvcospif")));
__typeof__(vvcospif) VVCOSPIF_ __attribute__((alias("vvcospif")));
__typeof__(vvdiv) VVDIV __attribute__((alias("vvdiv")));
__typeof__(vvdiv) vvdiv_ __attribute__((alias("vvdiv")));
__typeof__(vvdiv) VVDIV_ __attribute__((alias("vvdiv")));
__typeof__(vvdivf) VVDIVF __attribute__((alias("vvdivf")));
__typeof__(vvdivf) vvdivf_ __attribute__((alias("vvdivf")));
__typeof__(vvdivf) VVDIVF_ __attribute__((alias("vvdivf")));
void VVEXP(void *a, void *b, void *c, void *d) { vvexp(a, b, c, d); }
void vvexp_(void *a, void *b, void *c, void *d) { vvexp(a, b, c, d); }
void VVEXP_(void *a, void *b, void *c, void *d) { vvexp(a, b, c, d); }
__typeof__(vvexp2) VVEXP2 __attribute__((alias("vvexp2")));
__typeof__(vvexp2) vvexp2_ __attribute__((alias("vvexp2")));
__typeof__(vvexp2) VVEXP2_ __attribute__((alias("vvexp2")));
__typeof__(vvexp2f) VVEXP2F __attribute__((alias("vvexp2f")));
__typeof__(vvexp2f) vvexp2f_ __attribute__((alias("vvexp2f")));
__typeof__(vvexp2f) VVEXP2F_ __attribute__((alias("vvexp2f")));
void VVEXPF(void *a, void *b, void *c, void *d) { vvexpf(a, b, c, d); }
void vvexpf_(void *a, void *b, void *c, void *d) { vvexpf(a, b, c, d); }
void VVEXPF_(void *a, void *b, void *c, void *d) { vvexpf(a, b, c, d); }
__typeof__(vvexpm1) VVEXPM1 __attribute__((alias("vvexpm1")));
__typeof__(vvexpm1) vvexpm1_ __attribute__((alias("vvexpm1")));
__typeof__(vvexpm1) VVEXPM1_ __attribute__((alias("vvexpm1")));
__typeof__(vvexpm1f) VVEXPM1F __attribute__((alias("vvexpm1f")));
__typeof__(vvexpm1f) vvexpm1f_ __attribute__((alias("vvexpm1f")));
__typeof__(vvexpm1f) VVEXPM1F_ __attribute__((alias("vvexpm1f")));
__typeof__(vvfabs) VVFABS __attribute__((alias("vvfabs")));
__typeof__(vvfabs) vvfabs_ __attribute__((alias("vvfabs")));
__typeof__(vvfabs) VVFABS_ __attribute__((alias("vvfabs")));
__typeof__(vvfabsf) VVFABSF __attribute__((alias("vvfabsf")));
__typeof__(vvfabsf) vvfabsf_ __attribute__((alias("vvfabsf")));
__typeof__(vvfabsf) VVFABSF_ __attribute__((alias("vvfabsf")));
__typeof__(vvfloor) VVFLOOR __attribute__((alias("vvfloor")));
__typeof__(vvfloor) vvfloor_ __attribute__((alias("vvfloor")));
__typeof__(vvfloor) VVFLOOR_ __attribute__((alias("vvfloor")));
__typeof__(vvfloorf) VVFLOORF __attribute__((alias("vvfloorf")));
__typeof__(vvfloorf) vvfloorf_ __attribute__((alias("vvfloorf")));
__typeof__(vvfloorf) VVFLOORF_ __attribute__((alias("vvfloorf")));
__typeof__(vvfmod) VVFMOD __attribute__((alias("vvfmod")));
__typeof__(vvfmod) vvfmod_ __attribute__((alias("vvfmod")));
__typeof__(vvfmod) VVFMOD_ __attribute__((alias("vvfmod")));
__typeof__(vvfmodf) VVFMODF __attribute__((alias("vvfmodf")));
__typeof__(vvfmodf) vvfmodf_ __attribute__((alias("vvfmodf")));
__typeof__(vvfmodf) VVFMODF_ __attribute__((alias("vvfmodf")));
__typeof__(vvint) VVINT __attribute__((alias("vvint")));
__typeof__(vvint) vvint_ __attribute__((alias("vvint")));
__typeof__(vvint) VVINT_ __attribute__((alias("vvint")));
__typeof__(vvintf) VVINTF __attribute__((alias("vvintf")));
__typeof__(vvintf) vvintf_ __attribute__((alias("vvintf")));
__typeof__(vvintf) VVINTF_ __attribute__((alias("vvintf")));
void VVLOG(void *a, void *b, void *c, void *d) { vvlog(a, b, c, d); }
void vvlog_(void *a, void *b, void *c, void *d) { vvlog(a, b, c, d); }
void VVLOG_(void *a, void *b, void *c, void *d) { vvlog(a, b, c, d); }
__typeof__(vvlog10) VVLOG10 __attribute__((alias("vvlog10")));
__typeof__(vvlog10) vvlog10_ __attribute__((alias("vvlog10")));
__typeof__(vvlog10) VVLOG10_ __attribute__((alias("vvlog10")));
void VVLOG10F(void *a, void *b, void *c, void *d) { vvlog10f(a, b, c, d); }
void vvlog10f_(void *a, void *b, void *c, void *d) { vvlog10f(a, b, c, d); }
void VVLOG10F_(void *a, void *b, void *c, void *d) { vvlog10f(a, b, c, d); }
__typeof__(vvlog1p) VVLOG1P __attribute__((alias("vvlog1p")));
__typeof__(vvlog1p) vvlog1p_ __attribute__((alias("vvlog1p")));
__typeof__(vvlog1p) VVLOG1P_ __attribute__((alias("vvlog1p")));
void VVLOG1PF(void *a, void *b, void *c, void *d) { vvlog1pf(a, b, c, d); }
void vvlog1pf_(void *a, void *b, void *c, void *d) { vvlog1pf(a, b, c, d); }
void VVLOG1PF_(void *a, void *b, void *c, void *d) { vvlog1pf(a, b, c, d); }
__typeof__(vvlog2) VVLOG2 __attribute__((alias("vvlog2")));
__typeof__(vvlog2) vvlog2_ __attribute__((alias("vvlog2")));
__typeof__(vvlog2) VVLOG2_ __attribute__((alias("vvlog2")));
__typeof__(vvlog2f) VVLOG2F __attribute__((alias("vvlog2f")));
__typeof__(vvlog2f) vvlog2f_ __attribute__((alias("vvlog2f")));
__typeof__(vvlog2f) VVLOG2F_ __attribute__((alias("vvlog2f")));
__typeof__(vvlogb) VVLOGB __attribute__((alias("vvlogb")));
__typeof__(vvlogb) vvlogb_ __attribute__((alias("vvlogb")));
__typeof__(vvlogb) VVLOGB_ __attribute__((alias("vvlogb")));
__typeof__(vvlogbf) VVLOGBF __attribute__((alias("vvlogbf")));
__typeof__(vvlogbf) vvlogbf_ __attribute__((alias("vvlogbf")));
__typeof__(vvlogbf) VVLOGBF_ __attribute__((alias("vvlogbf")));
void VVLOGF(void *a, void *b, void *c, void *d) { vvlogf(a, b, c, d); }
void vvlogf_(void *a, void *b, void *c, void *d) { vvlogf(a, b, c, d); }
void VVLOGF_(void *a, void *b, void *c, void *d) { vvlogf(a, b, c, d); }
__typeof__(vvnextafter) VVNEXTAFTER __attribute__((alias("vvnextafter")));
__typeof__(vvnextafter) vvnextafter_ __attribute__((alias("vvnextafter")));
__typeof__(vvnextafter) VVNEXTAFTER_ __attribute__((alias("vvnextafter")));
__typeof__(vvnextafterf) VVNEXTAFTERF __attribute__((alias("vvnextafterf")));
__typeof__(vvnextafterf) vvnextafterf_ __attribute__((alias("vvnextafterf")));
__typeof__(vvnextafterf) VVNEXTAFTERF_ __attribute__((alias("vvnextafterf")));
__typeof__(vvnint) VVNINT __attribute__((alias("vvnint")));
__typeof__(vvnint) vvnint_ __attribute__((alias("vvnint")));
__typeof__(vvnint) VVNINT_ __attribute__((alias("vvnint")));
__typeof__(vvnintf) VVNINTF __attribute__((alias("vvnintf")));
__typeof__(vvnintf) vvnintf_ __attribute__((alias("vvnintf")));
__typeof__(vvnintf) VVNINTF_ __attribute__((alias("vvnintf")));
__typeof__(vvpow) VVPOW __attribute__((alias("vvpow")));
__typeof__(vvpow) vvpow_ __attribute__((alias("vvpow")));
__typeof__(vvpow) VVPOW_ __attribute__((alias("vvpow")));
void VVPOWF(void *a, void *b, void *c, void *d) { vvpowf(a, b, c, d); }
void vvpowf_(void *a, void *b, void *c, void *d) { vvpowf(a, b, c, d); }
void VVPOWF_(void *a, void *b, void *c, void *d) { vvpowf(a, b, c, d); }
__typeof__(vvpows) VVPOWS __attribute__((alias("vvpows")));
__typeof__(vvpows) vvpows_ __attribute__((alias("vvpows")));
__typeof__(vvpows) VVPOWS_ __attribute__((alias("vvpows")));
__typeof__(vvpowsf) VVPOWSF __attribute__((alias("vvpowsf")));
__typeof__(vvpowsf) vvpowsf_ __attribute__((alias("vvpowsf")));
__typeof__(vvpowsf) VVPOWSF_ __attribute__((alias("vvpowsf")));
__typeof__(vvrec) VVREC __attribute__((alias("vvrec")));
__typeof__(vvrec) vvrec_ __attribute__((alias("vvrec")));
__typeof__(vvrec) VVREC_ __attribute__((alias("vvrec")));
void VVRECF(void *a, void *b, void *c, void *d) { vvrecf(a, b, c, d); }
void vvrecf_(void *a, void *b, void *c, void *d) { vvrecf(a, b, c, d); }
void VVRECF_(void *a, void *b, void *c, void *d) { vvrecf(a, b, c, d); }
__typeof__(vvremainder) VVREMAINDER __attribute__((alias("vvremainder")));
__typeof__(vvremainder) vvremainder_ __attribute__((alias("vvremainder")));
__typeof__(vvremainder) VVREMAINDER_ __attribute__((alias("vvremainder")));
__typeof__(vvremainderf) VVREMAINDERF __attribute__((alias("vvremainderf")));
__typeof__(vvremainderf) vvremainderf_ __attribute__((alias("vvremainderf")));
__typeof__(vvremainderf) VVREMAINDERF_ __attribute__((alias("vvremainderf")));
__typeof__(vvrsqrt) VVRSQRT __attribute__((alias("vvrsqrt")));
__typeof__(vvrsqrt) vvrsqrt_ __attribute__((alias("vvrsqrt")));
__typeof__(vvrsqrt) VVRSQRT_ __attribute__((alias("vvrsqrt")));
__typeof__(vvrsqrtf) VVRSQRTF __attribute__((alias("vvrsqrtf")));
__typeof__(vvrsqrtf) vvrsqrtf_ __attribute__((alias("vvrsqrtf")));
__typeof__(vvrsqrtf) VVRSQRTF_ __attribute__((alias("vvrsqrtf")));
__typeof__(vvsin) VVSIN __attribute__((alias("vvsin")));
__typeof__(vvsin) vvsin_ __attribute__((alias("vvsin")));
__typeof__(vvsin) VVSIN_ __attribute__((alias("vvsin")));
void VVSINCOS(void *a, void *b, void *c, void *d) { vvsincos(a, b, c, d); }
void vvsincos_(void *a, void *b, void *c, void *d) { vvsincos(a, b, c, d); }
void VVSINCOS_(void *a, void *b, void *c, void *d) { vvsincos(a, b, c, d); }
void VVSINCOSF(void *a, void *b, void *c, void *d) { vvsincosf(a, b, c, d); }
void vvsincosf_(void *a, void *b, void *c, void *d) { vvsincosf(a, b, c, d); }
void VVSINCOSF_(void *a, void *b, void *c, void *d) { vvsincosf(a, b, c, d); }
void VVSINF(void *a, void *b, void *c, void *d) { vvsinf(a, b, c, d); }
void vvsinf_(void *a, void *b, void *c, void *d) { vvsinf(a, b, c, d); }
void VVSINF_(void *a, void *b, void *c, void *d) { vvsinf(a, b, c, d); }
__typeof__(vvsinh) VVSINH __attribute__((alias("vvsinh")));
__typeof__(vvsinh) vvsinh_ __attribute__((alias("vvsinh")));
__typeof__(vvsinh) VVSINH_ __attribute__((alias("vvsinh")));
__typeof__(vvsinhf) VVSINHF __attribute__((alias("vvsinhf")));
__typeof__(vvsinhf) vvsinhf_ __attribute__((alias("vvsinhf")));
__typeof__(vvsinhf) VVSINHF_ __attribute__((alias("vvsinhf")));
__typeof__(vvsinpi) VVSINPI __attribute__((alias("vvsinpi")));
__typeof__(vvsinpi) vvsinpi_ __attribute__((alias("vvsinpi")));
__typeof__(vvsinpi) VVSINPI_ __attribute__((alias("vvsinpi")));
__typeof__(vvsinpif) VVSINPIF __attribute__((alias("vvsinpif")));
__typeof__(vvsinpif) vvsinpif_ __attribute__((alias("vvsinpif")));
__typeof__(vvsinpif) VVSINPIF_ __attribute__((alias("vvsinpif")));
void VVSQRT(void *a, void *b, void *c, void *d) { vvsqrt(a, b, c, d); }
void vvsqrt_(void *a, void *b, void *c, void *d) { vvsqrt(a, b, c, d); }
void VVSQRT_(void *a, void *b, void *c, void *d) { vvsqrt(a, b, c, d); }
void VVSQRTF(void *a, void *b, void *c, void *d) { vvsqrtf(a, b, c, d); }
void vvsqrtf_(void *a, void *b, void *c, void *d) { vvsqrtf(a, b, c, d); }
void VVSQRTF_(void *a, void *b, void *c, void *d) { vvsqrtf(a, b, c, d); }
__typeof__(vvtan) VVTAN __attribute__((alias("vvtan")));
__typeof__(vvtan) vvtan_ __attribute__((alias("vvtan")));
__typeof__(vvtan) VVTAN_ __attribute__((alias("vvtan")));
__typeof__(vvtanf) VVTANF __attribute__((alias("vvtanf")));
__typeof__(vvtanf) vvtanf_ __attribute__((alias("vvtanf")));
__typeof__(vvtanf) VVTANF_ __attribute__((alias("vvtanf")));
__typeof__(vvtanh) VVTANH __attribute__((alias("vvtanh")));
__typeof__(vvtanh) vvtanh_ __attribute__((alias("vvtanh")));
__typeof__(vvtanh) VVTANH_ __attribute__((alias("vvtanh")));
__typeof__(vvtanhf) VVTANHF __attribute__((alias("vvtanhf")));
__typeof__(vvtanhf) vvtanhf_ __attribute__((alias("vvtanhf")));
__typeof__(vvtanhf) VVTANHF_ __attribute__((alias("vvtanhf")));
__typeof__(vvtanpi) VVTANPI __attribute__((alias("vvtanpi")));
__typeof__(vvtanpi) vvtanpi_ __attribute__((alias("vvtanpi")));
__typeof__(vvtanpi) VVTANPI_ __attribute__((alias("vvtanpi")));
__typeof__(vvtanpif) VVTANPIF __attribute__((alias("vvtanpif")));
__typeof__(vvtanpif) vvtanpif_ __attribute__((alias("vvtanpif")));
__typeof__(vvtanpif) VVTANPIF_ __attribute__((alias("vvtanpif")));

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
