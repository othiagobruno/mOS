/* frente JIT: FABD escalar de S e D (|n - m|, nativo como o FSUB seguido do bit de sinal zerado). Valores especiais
 * (zeros com sinal, denormais, inf, NaN com sinal), aleatórios e quase iguais (cancelamento), nos modos de FPCR RN,
 * RZ, RP, RM, FZ e DN; mistura o resultado e o FPSR num hash.
 * O hash esperado veio do próprio processador (Apple M5 Max, macOS 27.2):
 *   clang -arch arm64 -O1 -Itools/a64tests tools/a64tests/jit_fabd.c -o /tmp/fabd && /tmp/fabd */
#include "a64t.h"
#ifdef __APPLE__
long write(int, const void *, unsigned long);
long a64t_write(int fd, const void *b, unsigned long n) { return write(fd, b, n); }
#endif

static unsigned long long h = 1469598103934665603ull;
static void mix(unsigned long long v) { h = (h ^ v) * 1099511628211ull; }
static void mixq(void) { unsigned long long f; __asm__ volatile("mrs %0, fpsr\n msr fpsr, xzr" : "=r"(f)); mix(f); }
static void set_fpcr(unsigned long long v) { __asm__ volatile("msr fpcr, %0" :: "r"(v)); }
static double f64(unsigned long long v) { double f; __builtin_memcpy(&f, &v, 8); return f; }
static unsigned long long b64(double f) { unsigned long long v; __builtin_memcpy(&v, &f, 8); return v; }
static float f32(unsigned v) { float f; __builtin_memcpy(&f, &v, 4); return f; }
static unsigned b32(float f) { unsigned v; __builtin_memcpy(&v, &f, 4); return v; }
static void dd(double n, double m) { double r; __asm__ volatile("fabd %d0, %d1, %d2" : "=w"(r) : "w"(n), "w"(m)); mix(b64(r)); mixq(); }
static void ss(float n, float m) { float r; __asm__ volatile("fabd %s0, %s1, %s2" : "=w"(r) : "w"(n), "w"(m)); mix(b32(r)); mixq(); }
static unsigned long long s = 0x2545F4914F6CDD1Dull;
static unsigned long long rnd(void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }

int main(void) {
    static const unsigned long long ed[] = { 0, 1ull << 63, 1, 0x800FFFFFFFFFFFFFull, 0x0010000000000000ull,
        0x0010000000000001ull, 0x3FF0000000000000ull, 0xBFF0000000000001ull, 0x7FEFFFFFFFFFFFFFull, 0xFFEFFFFFFFFFFFFFull,
        0x7FF0000000000000ull, 0xFFF0000000000000ull, 0x7FF8000000000000ull, 0xFFF8000000000123ull, 0x7FF0000000000001ull,
        0x3CA0000000000000ull };
    static const unsigned es[] = { 0, 0x80000000, 1, 0x807FFFFF, 0x00800000, 0x00800001, 0x3F800000, 0xBF800001,
        0x7F7FFFFF, 0xFF7FFFFF, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00123, 0x7F800001, 0x33800000 };
    static const unsigned long long modos[] = { 0, 1ull << 22, 2ull << 22, 3ull << 22, 1ull << 24, 1ull << 25 };
    for (unsigned md = 0; md < sizeof modos / sizeof modos[0]; md++) {
        set_fpcr(modos[md]);
        for (unsigned i = 0; i < 16; i++) for (unsigned j = 0; j < 16; j++) { dd(f64(ed[i]), f64(ed[j])); ss(f32(es[i]), f32(es[j])); }
        for (int it = 0; it < 3000; it++) {
            unsigned long long r = rnd(), q = rnd();
            double n = f64((r & 0x800FFFFFFFFFFFFFull) | (unsigned long long)(1023 + (int)(q % 200) - 100) << 52), m;
            float a = f32(((unsigned)r & 0x807FFFFFu) | (unsigned)(127 + (int)(q % 60) - 30) << 23), c;
            switch (it % 4) {
            case 0: m = f64(rnd()); c = f32((unsigned)rnd()); break;
            case 1: m = f64(b64(n) + (q >> 40) % 9 - 4); c = f32(b32(a) + (unsigned)((q >> 40) % 9) - 4); break;   /* quase iguais */
            case 2: m = -n; c = -a; break;
            default: m = f64((rnd() & 0x800FFFFFFFFFFFFFull) | (unsigned long long)(1023 + (int)(q % 200) - 100) << 52);
                     c = f32(((unsigned)rnd() & 0x807FFFFFu) | (unsigned)(127 + (int)(q % 60) - 30) << 23); break;
            }
            dd(n, m); dd(m, n); ss(a, c); ss(c, a);
        }
        set_fpcr(0);
        a64t_puts("modo "); a64t_hex(modos[md]); a64t_puts(" h "); a64t_hex(h); a64t_puts("\n");
    }
    const unsigned long long esperado = 0x78f07fb7591b8190ull;   /* Apple M5 Max, macOS 27.2 (último modo) */
    if (h != esperado) { a64t_puts("FALHA: hash diferente do hardware\n"); return 1; }
    return 0;
}
