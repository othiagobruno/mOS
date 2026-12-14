/* frente JIT: SCVTF/UCVTF e FCVTZS/FCVTZU de ponto fixo com registrador geral (#fbits), RBIT, CLZ e CLS,
 * nos modos de FPCR que o JIT trata (RN) e nos que ele manda ao interpretador (RZ, RP, FZ), com valores de
 * borda (zero, -0, denormais, limites de 2^31/2^32/2^63/2^64, inf, NaN).
 * O hash esperado veio do próprio processador (Apple M5 Max, macOS 27.2): o mesmo arquivo compila nativo com
 *   clang -arch arm64 -O1 tools/a64tests/jit_fixgpr.c -o /tmp/fixgpr && /tmp/fixgpr
 * e imprime o hash. No a64host os dois motores têm que dar esse valor (saída 0) e a mesma saída. */
#include "a64t.h"
#ifdef __APPLE__
long write(int, const void *, unsigned long);
long a64t_write(int fd, const void *b, unsigned long n) { return write(fd, b, n); }
#endif

static unsigned long long h = 1469598103934665603ull;
static void mix(unsigned long long v) { h = (h ^ v) * 1099511628211ull; }
static void mixq(void) { unsigned long long f; __asm__ volatile("mrs %0, fpsr\n msr fpsr, xzr" : "=r"(f)); mix(f); }
static void set_fpcr(unsigned long long v) { __asm__ volatile("msr fpcr, %0" :: "r"(v)); }

#define CVT_I2F(ins, rt, in) { rt r; __asm__ volatile(ins : "=w"(r) : "r"(in)); unsigned long long b = 0; __builtin_memcpy(&b, &r, sizeof r); mix(b); mixq(); }
#define CVT_F2I(ins, ft, in) { unsigned long long r; ft x = (in); __asm__ volatile(ins : "=r"(r) : "w"(x)); mix(r); mixq(); }
#define INT1(ins, in) { unsigned long long r; __asm__ volatile(ins : "=r"(r) : "r"(in)); mix(r); }

static void um_inteiro(unsigned long long v) {
    CVT_I2F("scvtf %s0, %w1, #1", float, v) CVT_I2F("scvtf %s0, %w1, #17", float, v) CVT_I2F("scvtf %s0, %w1, #32", float, v)
    CVT_I2F("ucvtf %s0, %w1, #3", float, v) CVT_I2F("ucvtf %s0, %w1, #32", float, v)
    CVT_I2F("scvtf %s0, %x1, #1", float, v) CVT_I2F("scvtf %s0, %x1, #40", float, v) CVT_I2F("scvtf %s0, %x1, #64", float, v)
    CVT_I2F("ucvtf %s0, %x1, #5", float, v) CVT_I2F("ucvtf %s0, %x1, #64", float, v)
    CVT_I2F("scvtf %d0, %w1, #2", double, v) CVT_I2F("scvtf %d0, %w1, #31", double, v)
    CVT_I2F("ucvtf %d0, %w1, #16", double, v) CVT_I2F("ucvtf %d0, %w1, #32", double, v)
    CVT_I2F("scvtf %d0, %x1, #12", double, v) CVT_I2F("scvtf %d0, %x1, #64", double, v)
    CVT_I2F("ucvtf %d0, %x1, #1", double, v) CVT_I2F("ucvtf %d0, %x1, #63", double, v)
    INT1("rbit %w0, %w1", v) INT1("rbit %x0, %x1", v) INT1("clz %w0, %w1", v) INT1("clz %x0, %x1", v)
    INT1("cls %w0, %w1", v) INT1("cls %x0, %x1", v)
}
static void um_float(float f) {
    CVT_F2I("fcvtzs %w0, %s1, #1", float, f) CVT_F2I("fcvtzs %w0, %s1, #16", float, f) CVT_F2I("fcvtzs %w0, %s1, #32", float, f)
    CVT_F2I("fcvtzu %w0, %s1, #4", float, f) CVT_F2I("fcvtzu %w0, %s1, #32", float, f)
    CVT_F2I("fcvtzs %x0, %s1, #1", float, f) CVT_F2I("fcvtzs %x0, %s1, #30", float, f) CVT_F2I("fcvtzs %x0, %s1, #64", float, f)
    CVT_F2I("fcvtzu %x0, %s1, #8", float, f) CVT_F2I("fcvtzu %x0, %s1, #64", float, f)
}
static void um_double(double d) {
    CVT_F2I("fcvtzs %w0, %d1, #1", double, d) CVT_F2I("fcvtzs %w0, %d1, #20", double, d) CVT_F2I("fcvtzs %w0, %d1, #32", double, d)
    CVT_F2I("fcvtzu %w0, %d1, #9", double, d) CVT_F2I("fcvtzu %w0, %d1, #32", double, d)
    CVT_F2I("fcvtzs %x0, %d1, #1", double, d) CVT_F2I("fcvtzs %x0, %d1, #52", double, d) CVT_F2I("fcvtzs %x0, %d1, #64", double, d)
    CVT_F2I("fcvtzu %x0, %d1, #11", double, d) CVT_F2I("fcvtzu %x0, %d1, #64", double, d)
}
static float fbits32(unsigned v) { float f; __builtin_memcpy(&f, &v, 4); return f; }
static double fbits64(unsigned long long v) { double d; __builtin_memcpy(&d, &v, 8); return d; }

int main(void) {
    static const unsigned long long ints[] = {
        0, 1, 2, 3, 0x7F, 0x80, 0xFFFF, 0x7FFFFFFF, 0x80000000ull, 0x80000001ull, 0xFFFFFFFFull, 0x100000000ull,
        0x00FFFFFF, 0x01000001, 0x7FFFFFFFFFFFFFFFull, 0x8000000000000000ull, 0x8000000000000001ull,
        0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFF00000000ull, 0x0020000000000001ull, 0x0010000000000003ull, 0xDEADBEEFCAFEBABEull };
    static const unsigned f32s[] = {
        0x00000000, 0x80000000, 0x00000001, 0x807FFFFF, 0x3F800000, 0x3FC00000, 0xBFC00000, 0x40200000, 0x4EFFFFFF,
        0x4F000000, 0xCF000000, 0xCF000001, 0x4F7FFFFF, 0x4F800000, 0x5EFFFFFF, 0x5F000000, 0xDF000000, 0x5F7FFFFF,
        0x5F800000, 0x7F800000, 0xFF800000, 0x7FC00000, 0x7F800001, 0x3EFFFFFF, 0x38000000, 0x30000000, 0x2F800000 };
    static const unsigned long long f64s[] = {
        0, 0x8000000000000000ull, 1, 0x800FFFFFFFFFFFFFull, 0x3FF0000000000000ull, 0x3FF8000000000000ull,
        0xBFF8000000000000ull, 0x41DFFFFFFFC00000ull, 0x41E0000000000000ull, 0xC1E0000000000000ull, 0xC1E0000000200000ull,
        0x41EFFFFFFFE00000ull, 0x41F0000000000000ull, 0x43DFFFFFFFFFFFFFull, 0x43E0000000000000ull, 0xC3E0000000000000ull,
        0x43EFFFFFFFFFFFFFull, 0x43F0000000000000ull, 0x7FF0000000000000ull, 0xFFF0000000000000ull, 0x7FF8000000000000ull,
        0x7FF0000000000001ull, 0x3FDFFFFFFFFFFFFFull, 0x3C00000000000000ull, 0x3BF0000000000000ull, 0x3E70000000000001ull };
    static const unsigned long long modos[] = { 0, 3ull << 22, 1ull << 22, 2ull << 22, 1ull << 24, (1ull << 24) | (3ull << 22) };
    unsigned long long s = 0x9E3779B97F4A7C15ull;
    for (unsigned m = 0; m < sizeof modos / sizeof modos[0]; m++) {
        set_fpcr(modos[m]);
        for (unsigned i = 0; i < sizeof ints / sizeof ints[0]; i++) { um_inteiro(ints[i]); um_inteiro(0 - ints[i]); }
        for (unsigned i = 0; i < sizeof f32s / sizeof f32s[0]; i++) um_float(fbits32(f32s[i]));
        for (unsigned i = 0; i < sizeof f64s / sizeof f64s[0]; i++) um_double(fbits64(f64s[i]));
        for (int k = 0; k < 300; k++) {
            s ^= s << 13; s ^= s >> 7; s ^= s << 17;
            um_inteiro(s >> (k % 64));
            um_float(fbits32((unsigned)(s >> 7) & 0x5FFFFFFFu));
            um_double(fbits64((s >> 3) & 0x43FFFFFFFFFFFFFFull));
        }
        set_fpcr(0);
        a64t_puts("modo "); a64t_hex(modos[m]); a64t_puts(" h "); a64t_hex(h); a64t_puts("\n");
    }
    const unsigned long long esperado = 0x76b0369aba3284c1ull;   /* Apple M5 Max, macOS 27.2 (último modo) */
    if (h != esperado) { a64t_puts("FALHA: hash diferente do hardware\n"); return 1; }
    return 0;
}
