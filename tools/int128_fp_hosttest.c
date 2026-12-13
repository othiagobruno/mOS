/*
 * mOS — teste de host de userland/libsystem/int128_fp.c (conversões __int128 <-> ponto flutuante do compiler-rt)
 * contra as do compilador do host (um cast aqui vira chamada ao compiler-rt do host). O fonte entra com os nomes
 * trocados para mos_* (-D no tools/int128_fp_hosttest.sh). x86_64 (no Mac, pelo Rosetta: o long double é x87).
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

typedef unsigned __int128 u128;
typedef __int128 i128;
i128 mos_fixdfti(double), mos_fixsfti(float), mos_fixxfti(long double);
u128 mos_fixunsdfti(double), mos_fixunssfti(float), mos_fixunsxfti(long double);
float mos_floattisf(i128), mos_floatuntisf(u128);
long double mos_floattixf(i128);

static uint64_t st = 0x9E3779B97F4A7C15ull;
static uint64_t rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }
static int falhas, total;
#define CHECK(c, ...) do { total++; if (!(c)) { if (falhas++ < 20) { printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* o compiler-rt do host dá resultado indefinido fora do alcance em alguns casos (NaN): só compara no alcance */
static int d_ok_s(double d) { return d == d && d > -1.7014118346046923e38 && d < 1.7014118346046923e38; }
static int d_ok_u(double d) { return d == d && d > -1.0 && d < 3.402823669209385e38; }

int main(void) {
    for (int i = 0; i < 2000000; i++) {
        uint64_t b = rnd();
        int ex = (int)(rnd() % 140);                      /* expoentes até ~2^139: cobre a saturação */
        b = (b & 0x800FFFFFFFFFFFFFull) | ((uint64_t)(1023 + ex - 10) << 52);
        double d; memcpy(&d, &b, 8);
        if (d_ok_s(d)) CHECK(mos_fixdfti(d) == (i128)d, "fixdfti(%a)", d);
        if (d_ok_u(d)) CHECK(mos_fixunsdfti(d) == (u128)d, "fixunsdfti(%a)", d);
        float f = (float)d;
        if (d_ok_s(f)) CHECK(mos_fixsfti(f) == (i128)f, "fixsfti(%a)", (double)f);
        if (d_ok_u(f)) CHECK(mos_fixunssfti(f) == (u128)f, "fixunssfti(%a)", (double)f);
        long double ld = (long double)d * (long double)(1.0 + (double)(rnd() & 0xFFFF) / 65536.0);
        if (ld == ld && ld > -1.7014118346046923e38L && ld < 1.7014118346046923e38L)
            CHECK(mos_fixxfti(ld) == (i128)ld, "fixxfti(%La)", ld);
        if (ld == ld && ld > -1.0L && ld < 3.402823669209385e38L)
            CHECK(mos_fixunsxfti(ld) == (u128)ld, "fixunsxfti(%La)", ld);
        /* inteiro -> ponto flutuante: larguras variadas */
        int bits = (int)(rnd() % 128) + 1;
        u128 u = ((u128)rnd() << 64 | rnd());
        if (bits < 128) u &= (((u128)1 << bits) - 1);
        i128 s = (i128)u;
        CHECK(mos_floatuntisf(u) == (float)u, "floatuntisf bits=%d", bits);
        CHECK(mos_floattisf(s) == (float)s, "floattisf bits=%d", bits);
        long double a = mos_floattixf(s), e = (long double)s;
        CHECK(memcmp(&a, &e, 10) == 0, "floattixf bits=%d %La %La", bits, a, e);
    }
    /* casos de borda */
    CHECK(mos_fixdfti(-0.0) == 0, "-0");
    CHECK(mos_fixunsdfti(-5.0) == 0, "neg -> 0");
    CHECK(mos_fixdfti(__builtin_inf()) == (i128)((~(u128)0) >> 1), "inf");
    CHECK(mos_fixdfti(-__builtin_inf()) == -(i128)((~(u128)0) >> 1) - 1, "-inf");
    CHECK(mos_fixunsdfti(1e40) == ~(u128)0, "sat u");
    CHECK(mos_fixxfti(-170141183460469231731687303715884105728.0L) == -(i128)((~(u128)0) >> 1) - 1, "-2^127");
    CHECK(mos_floattisf(0) == 0.0f, "0");
    CHECK(mos_floattixf(-(i128)((~(u128)0) >> 1) - 1) == -170141183460469231731687303715884105728.0L, "min");
    printf("int128_fp_hosttest: %d/%d ok\n", total - falhas, total);
    return falhas != 0;
}
