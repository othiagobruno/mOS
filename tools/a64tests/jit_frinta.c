/* frente JIT: FRINTA escalar (S e D) e o resto do FRINT escalar (N/P/M/Z/X/I), nos modos de FPCR, com valores
 * de borda: empates (±0,5, ±1,5, ±2,5), o último float/double abaixo de 0,5, 2^23±1 e 2^52±1 com metade,
 * zero com sinal, denormais, inf e NaN.
 * O hash esperado veio do próprio processador (Apple M5 Max, macOS 27.2):
 *   clang -arch arm64 -O1 -Itools/a64tests tools/a64tests/jit_frinta.c -o /tmp/frinta && /tmp/frinta */
#include "a64t.h"
#ifdef __APPLE__
long write(int, const void *, unsigned long);
long a64t_write(int fd, const void *b, unsigned long n) { return write(fd, b, n); }
#endif

static unsigned long long h = 1469598103934665603ull;
static void mix(unsigned long long v) { h = (h ^ v) * 1099511628211ull; }
static void mixq(void) { unsigned long long f; __asm__ volatile("mrs %0, fpsr\n msr fpsr, xzr" : "=r"(f)); mix(f); }
static void set_fpcr(unsigned long long v) { __asm__ volatile("msr fpcr, %0" :: "r"(v)); }
#define R1(ins, ty, in) { ty r, x = (in); __asm__ volatile(ins : "=w"(r) : "w"(x)); unsigned long long b = 0; __builtin_memcpy(&b, &r, sizeof r); mix(b); mixq(); }

static void um_s(float f) {
    R1("frinta %s0, %s1", float, f) R1("frintn %s0, %s1", float, f) R1("frintp %s0, %s1", float, f)
    R1("frintm %s0, %s1", float, f) R1("frintz %s0, %s1", float, f) R1("frintx %s0, %s1", float, f) R1("frinti %s0, %s1", float, f)
}
static void um_d(double d) {
    R1("frinta %d0, %d1", double, d) R1("frintn %d0, %d1", double, d) R1("frintp %d0, %d1", double, d)
    R1("frintm %d0, %d1", double, d) R1("frintz %d0, %d1", double, d) R1("frintx %d0, %d1", double, d) R1("frinti %d0, %d1", double, d)
}
static float f32(unsigned v) { float f; __builtin_memcpy(&f, &v, 4); return f; }
static double f64(unsigned long long v) { double d; __builtin_memcpy(&d, &v, 8); return d; }

int main(void) {
    static const unsigned s32[] = {
        0x00000000, 0x80000000, 0x3F000000, 0xBF000000, 0x3FC00000, 0xBFC00000, 0x40200000, 0xC0200000, 0x3EFFFFFF,
        0xBEFFFFFF, 0x3F000001, 0x3E99999A, 0xBE99999A, 0x4B000000, 0x4B000001, 0x4AFFFFFF, 0xCAFFFFFF, 0x4B7FFFFF,
        0x7F7FFFFF, 0x00000001, 0x807FFFFF, 0x7F800000, 0xFF800000, 0x7FC00000, 0x7F800001, 0x3F7FFFFF, 0x3F800001 };
    static const unsigned long long s64[] = {
        0, 0x8000000000000000ull, 0x3FE0000000000000ull, 0xBFE0000000000000ull, 0x3FF8000000000000ull,
        0xBFF8000000000000ull, 0x4004000000000000ull, 0xC004000000000000ull, 0x3FDFFFFFFFFFFFFFull, 0xBFDFFFFFFFFFFFFFull,
        0x4330000000000000ull, 0x4330000000000001ull, 0x432FFFFFFFFFFFFFull, 0xC32FFFFFFFFFFFFFull, 0x433FFFFFFFFFFFFFull,
        0x7FEFFFFFFFFFFFFFull, 1, 0x800FFFFFFFFFFFFFull, 0x7FF0000000000000ull, 0xFFF0000000000000ull,
        0x7FF8000000000000ull, 0x7FF0000000000001ull, 0x3FEFFFFFFFFFFFFFull, 0x3FF0000000000001ull, 0x4415AF1D78B58C40ull };
    static const unsigned long long modos[] = { 0, 1ull << 22, 2ull << 22, 3ull << 22, 1ull << 24, (1ull << 24) | (1ull << 25) };
    unsigned long long s = 0xC0FFEE1234567ull;
    for (unsigned m = 0; m < sizeof modos / sizeof modos[0]; m++) {
        set_fpcr(modos[m]);
        for (unsigned i = 0; i < sizeof s32 / sizeof s32[0]; i++) um_s(f32(s32[i]));
        for (unsigned i = 0; i < sizeof s64 / sizeof s64[0]; i++) um_d(f64(s64[i]));
        for (int k = 0; k < 400; k++) {
            s ^= s << 13; s ^= s >> 7; s ^= s << 17;
            /* expoentes perto da faixa em que há fração: |x| entre 2^-3 e 2^54 */
            unsigned e32 = 124 + (unsigned)(s % 30), e64 = 1020 + (unsigned)((s >> 8) % 56);
            um_s(f32(((unsigned)(s >> 32) & 0x807FFFFFu) | e32 << 23));
            um_d(f64((s & 0x800FFFFFFFFFFFFFull) | (unsigned long long)e64 << 52));
            if (k % 4 == 0) { um_s(f32((e32 << 23) | 0x400000u)); um_d(f64(((unsigned long long)e64 << 52) | (1ull << 51))); }
        }
        set_fpcr(0);
        a64t_puts("modo "); a64t_hex(modos[m]); a64t_puts(" h "); a64t_hex(h); a64t_puts("\n");
    }
    const unsigned long long esperado = 0x15cf9c39457df96aull;   /* Apple M5 Max, macOS 27.2 (último modo) */
    if (h != esperado) { a64t_puts("FALHA: hash diferente do hardware\n"); return 1; }
    return 0;
}
