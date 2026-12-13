/*
 * mOS — teste de host do %f/%e/%g/%a de userland/libsystem/stdio.c (o fmt_fp do musl ligado ao format_core) contra o
 * snprintf da libc do macOS: valores aleatórios, subnormais, inteiros grandes, metades exatas e especiais, com as
 * flags '#', '0', '-', '+', ' ', largura, precisão (de 0 a 80, e '*') e %L com long double (80 bits no x86_64).
 * O stdio.c do mOS entra com os nomes trocados para mos_* (tools/printf_fp_hosttest.sh).
 */
#include <stdio.h>
#include <string.h>
#include <math.h>

int mos_snprintf(char *, size_t, const char *, ...);

static unsigned long long st = 0x2545F4914F6CDD1Dull;
static unsigned long long rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }
static long falhas, total;
static char a[4096], b[4096];

#define CMP(fmt, ...) do { \
    total++; \
    int ra = snprintf(a, sizeof a, fmt, __VA_ARGS__); \
    int rb = mos_snprintf(b, sizeof b, fmt, __VA_ARGS__); \
    if (ra != rb || strcmp(a, b)) { if (falhas++ < 3000) printf("FALHA \"%s\": macOS [%s] (%d) / mOS [%s] (%d)\n", fmt, a, ra, b, rb); } \
} while (0)

static const char *fmts[] = {
    "%f", "%e", "%g", "%a", "%F", "%E", "%G", "%A", "%.0f", "%.0e", "%.0g", "%.0a", "%#.0f", "%#.0e", "%#g", "%#.3g",
    "%.1f", "%.3e", "%.10g", "%.17g", "%.20f", "%.30e", "%.40g", "%.80f", "%.60e", "%.3a", "%.13a", "%.20a",
    "%+f", "% e", "%+g", "% a", "%015f", "%-15e|", "%+015.3g", "%-+12.4a|", "%#015.0f", "%025a", "%30.20g", "% 012.3e",
    "%-0 20f|",
};
static void um(double d) {
    for (unsigned i = 0; i < sizeof fmts / sizeof *fmts; i++) CMP(fmts[i], d);
    int p1 = (int)(rnd() % 40), w2 = (int)(rnd() % 30) - 10, p2 = (int)(rnd() % 25);
    CMP("%.*f", p1, d);
    CMP("%*.*e", w2, p2, d);
}
static const char *lfmts[] = { "%Lf", "%Le", "%Lg", "%.0Lf", "%.25Le", "%.21Lg", "%#.0Le", "%+020.10Lg", "%.40Lf" };
static void uml(long double d) {
    for (unsigned i = 0; i < sizeof lfmts / sizeof *lfmts; i++) CMP(lfmts[i], d);
}

int main(void) {
    double fixos[] = {0.0, -0.0, 1.0, -1.0, 0.5, 1.5, 2.5, 0.125, 0.1, 1e-5, 9.9999995, 0.000123456, 123456789.0,
                      1e21, 1e22, 1e23, 9007199254740993.0, 1.7976931348623157e308, 2.2250738585072014e-308,
                      4.9406564584124654e-324, 1e-320, 999999.5, 0.95, 0.05, 1.0 / 3, 2.0 / 3, 5e-324 * 3,
                      HUGE_VAL, -HUGE_VAL, NAN, 9.5, 10.5, 99.95, 0.0005, 0.00049999999999999};
    for (unsigned i = 0; i < sizeof fixos / sizeof *fixos; i++) um(fixos[i]);
    CMP("%f %e %g", -NAN, -NAN, -NAN);
    for (int k = 0; k < 20000; k++) {
        unsigned long long r = rnd();
        double d; memcpy(&d, &r, 8);
        if (k % 3 == 1) d = (double)(long long)(r >> (r % 60)) / (double)(1ull << (r % 50));
        if (k % 3 == 2) d = ldexp((double)(r >> 11), (int)(r % 200) - 150);
        um(d);
    }
    long double lfix[] = {0.0L, 1.0L, 0.1L, 1.0L / 3, 1e4000L, 1e-4000L, 3.6451995318824746025e-4951L, -2.5L, 1e300L};
    for (unsigned i = 0; i < sizeof lfix / sizeof *lfix; i++) uml(lfix[i]);
    for (int k = 0; k < 5000; k++) {
        long double x = ldexpl((long double)(rnd() >> 1), (int)(rnd() % 400) - 230);
        uml(k & 1 ? -x : x);
    }
    printf("printf_fp_hosttest (%s): %ld/%ld ok\n",
#if defined(__x86_64__)
           "x86_64",
#else
           "arm64",
#endif
           total - falhas, total);
    return falhas != 0;
}
