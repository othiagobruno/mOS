/*
 * mOS — teste de host de userland/libsystem/strtod_musl.c contra a libc do macOS: strtod, strtof, strtold e wcstod
 * nas mesmas entradas (valores aleatórios escritos com %.17g/%.9g/%a/%La, cadeias longas de dígitos, metade exata
 * entre dois double, subnormais, estouro, hexadecimal, inf/nan, prefixos inválidos). Compara o valor (bit a bit), o
 * ponteiro de fim e o errno. No macOS x86_64 (Rosetta) o long double é o de 80 bits; no arm64 é double.
 * Os nomes do mOS entram como mos_* (tools/strtod_hosttest.sh).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <wchar.h>
#include <math.h>

float mos_strtof(const char *, char **);
double mos_strtod(const char *, char **);
long double mos_strtold(const char *, char **);
double mos_wcstod(const wchar_t *, wchar_t **);

static unsigned long long st = 0x9E3779B97F4A7C15ull;
static unsigned long long rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }
static long falhas, total;

static void um(const char *s) {
    char *e1, *e2;
    total++;
    errno = 0; double a = strtod(s, &e1); int er1 = errno;
    errno = 0; double b = mos_strtod(s, &e2); int er2 = errno;
    if (memcmp(&a, &b, sizeof a) && !(a != a && b != b)) { if (falhas++ < 4000) printf("FALHA strtod(\"%s\") = %a / %a\n", s, a, b); }
    else if (e1 != e2) { if (falhas++ < 4000) printf("FALHA strtod(\"%s\") fim %td / %td\n", s, e1 - s, e2 - s); }
    else if (er1 != er2) { if (falhas++ < 4000) printf("FALHA strtod(\"%s\") errno %d / %d\n", s, er1, er2); }
    total++;
    errno = 0; float fa = strtof(s, &e1); er1 = errno;
    errno = 0; float fb = mos_strtof(s, &e2); er2 = errno;
    if ((memcmp(&fa, &fb, sizeof fa) && !(fa != fa && fb != fb)) || e1 != e2 || er1 != er2) {
        if (falhas++ < 4000) printf("FALHA strtof(\"%s\") = %a / %a fim %td/%td errno %d/%d\n", s, fa, fb, e1 - s, e2 - s, er1, er2);
    }
    total++;
    errno = 0; long double la = strtold(s, &e1); er1 = errno;
    errno = 0; long double lb = mos_strtold(s, &e2); er2 = errno;
    /* compara só os bytes do valor (o long double de 80 bits tem 6 bytes de enchimento) */
    size_t lsz = sizeof(long double) == 16 ? 10 : sizeof(long double);
    if ((memcmp(&la, &lb, lsz) && !(la != la && lb != lb)) || e1 != e2 || er1 != er2) {
        if (falhas++ < 4000) printf("FALHA strtold(\"%s\") = %La / %La fim %td/%td errno %d/%d\n", s, la, lb, e1 - s, e2 - s, er1, er2);
    }
    /* wcstod: a mesma cadeia em largo */
    wchar_t w[600]; size_t n = strlen(s);
    if (n < 599) {
        for (size_t i = 0; i <= n; i++) w[i] = (unsigned char)s[i];
        wchar_t *we1, *we2;
        total++;
        errno = 0; a = wcstod(w, &we1); er1 = errno;
        errno = 0; b = mos_wcstod(w, &we2); er2 = errno;
        if ((memcmp(&a, &b, sizeof a) && !(a != a && b != b)) || we1 != we2 || er1 != er2)
            if (falhas++ < 4000) printf("FALHA wcstod(\"%s\") = %a / %a fim %td/%td\n", s, a, b, we1 - w, we2 - w);
    }
}

int main(void) {
    const char *fixos[] = {
        "0", "-0", "+0", "1", "-1", "0.1", "1e308", "1.7976931348623157e308", "1.7976931348623158e308",
        "1.7976931348623159e308", "1e309", "-1e309", "2.2250738585072014e-308", "2.2250738585072011e-308",
        "4.9406564584124654e-324", "2.4703282292062327e-324", "2.4703282292062328e-324", "1e-324", "1e-400",
        "3.4028234663852886e38", "3.4028235677973366e38", "1.4e-45", "7e-46", "1.17549435e-38",
        "0x1p0", "0x1.8p3", "0X1P-1074", "0x1p-1075", "0x1.0000000000001p0", "0x1.00000000000008p0",
        "0x1.00000000000018p0", "0x.8p1", "0x", "0x.", "0xg", "0x1p", "0x1p+", "0x1pz", "1e", "1e+", "1e-x", ".", ".e1",
        "-.5", "5.", "  \t\n 12", "inf", "-inf", "INF", "infinity", "INFINITYx", "infin", "nan", "-nan", "NaN",
        "nan()", "nan(123)", "nan(abc_9)", "nan(", "nan(1", "nanx", "in", "n", "", " ", "+", "-", "abc", "1,5", "1.5.3",
        "00000000000000000000000000000000000001", "0.000000000000000000000000000000000000001e40",
        "123456789012345678901234567890", "9007199254740993", "9007199254740992.5", "9007199254740993.0000000000000001",
        "1e23", "8.98846567431158e307", "4.940656458412465441765687928682213723651e-324",
        "1.18973149535723176502e+4932", "1.18973149535723176508e+4932", "3.6451995318824746025e-4951",
        "1e-4951", "1e4933", "0x1.fffffffffffffffep16383", "0x1p-16445", "0x1p-16446",
        "100000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001e-100",
    };
    for (unsigned i = 0; i < sizeof fixos / sizeof *fixos; i++) um(fixos[i]);
    char b[700];
    for (int k = 0; k < 200000; k++) {
        unsigned long long r = rnd();
        double d; memcpy(&d, &r, 8);
        if (d != d) continue;
        switch (k % 6) {
        case 0: snprintf(b, sizeof b, "%.17g", d); break;
        case 1: snprintf(b, sizeof b, "%.15g", d); break;
        case 2: snprintf(b, sizeof b, "%a", d); break;
        case 3: { float f; unsigned u = (unsigned)r; memcpy(&f, &u, 4); if (f != f) continue; snprintf(b, sizeof b, "%.9g", f); break; }
        case 4: { /* metade entre dois double: d + ulp/2 escrito com muitos dígitos */
            double nx = nextafter(d, INFINITY);
            long double m = ((long double)d + (long double)nx) / 2;
            snprintf(b, sizeof b, "%.40Lg", m); break; }
        default: { /* cadeia longa de dígitos com expoente aleatório */
            int n = 1 + (int)(rnd() % 120), o = 0;
            for (int i = 0; i < n; i++) { b[o++] = (char)('0' + rnd() % 10); if (i == 0 && rnd() % 2) b[o++] = '.'; }
            snprintf(b + o, sizeof b - o, "e%d", (int)(rnd() % 700) - 350);
        } }
        um(b);
    }
    printf("strtod_hosttest (%s, long double de %d bits): %ld/%ld ok\n",
#if defined(__x86_64__)
           "x86_64",
#else
           "arm64",
#endif
           (int)(sizeof(long double) == 16 ? 80 : 64), total - falhas, total);
    return falhas != 0;
}
