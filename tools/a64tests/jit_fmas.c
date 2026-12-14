/* frente JIT: FMADD/FMSUB/FNMADD/FNMSUB de S. Sem FMA3 no host o JIT soma em double com arredondamento para
 * ímpar (s_fma_s_odd); com FMA3 usa vfmadd. Casos: aleatórios, cancelamento (a = -arredondado(n*m): o resultado
 * é o erro do produto), somas perto do meio de dois floats (onde dois arredondamentos erram), zeros com sinal,
 * denormais, inf e NaN, nos modos de FPCR RN, RZ, RP, RM e FZ.
 * O hash esperado veio do próprio processador (Apple M5 Max, macOS 27.2):
 *   clang -arch arm64 -O1 -Itools/a64tests tools/a64tests/jit_fmas.c -o /tmp/fmas && /tmp/fmas */
#include "a64t.h"
#ifdef __APPLE__
long write(int, const void *, unsigned long);
long a64t_write(int fd, const void *b, unsigned long n) { return write(fd, b, n); }
#endif

static unsigned long long h = 1469598103934665603ull;
static void mix(unsigned long long v) { h = (h ^ v) * 1099511628211ull; }
static void mixq(void) { unsigned long long f; __asm__ volatile("mrs %0, fpsr\n msr fpsr, xzr" : "=r"(f)); mix(f); }
static void set_fpcr(unsigned long long v) { __asm__ volatile("msr fpcr, %0" :: "r"(v)); }
static float f32(unsigned v) { float f; __builtin_memcpy(&f, &v, 4); return f; }
static unsigned b32(float f) { unsigned v; __builtin_memcpy(&v, &f, 4); return v; }
#define F3(ins, a, n, m) { float r; __asm__ volatile(ins : "=w"(r) : "w"(n), "w"(m), "w"(a)); mix(b32(r)); mixq(); }
static void quatro(float a, float n, float m) {
    F3("fmadd %s0, %s1, %s2, %s3", a, n, m) F3("fmsub %s0, %s1, %s2, %s3", a, n, m)
    F3("fnmadd %s0, %s1, %s2, %s3", a, n, m) F3("fnmsub %s0, %s1, %s2, %s3", a, n, m)
}

int main(void) {
    static const unsigned esp[] = { 0x00000000, 0x80000000, 0x00000001, 0x80400000, 0x00800000, 0x3F800000, 0xBF800000,
        0x7F7FFFFF, 0xFF7FFFFF, 0x7F800000, 0xFF800000, 0x7FC00000, 0x7F800001, 0x33800000, 0x1F800000, 0x5F000000 };
    static const unsigned long long modos[] = { 0, 1ull << 22, 2ull << 22, 3ull << 22, 1ull << 24, 1ull << 25 };
    unsigned long long s = 0x5DEECE66Dull;
    for (unsigned md = 0; md < sizeof modos / sizeof modos[0]; md++) {
        set_fpcr(modos[md]);
        for (unsigned i = 0; i < 16; i++) for (unsigned j = 0; j < 16; j++) for (unsigned k = 0; k < 16; k += 3)
            quatro(f32(esp[k]), f32(esp[i]), f32(esp[j]));
        /* dois arredondamentos erram aqui: n*m = ±2^-24 (1 - 2^-46), então a + n*m fica a 2^-70 do meio de dois
         * floats; em double ele cai no meio e o empate par escolhe o vizinho errado (com e sem o bit de ímpar) */
        for (int e = -20; e <= 20; e += 5) {
            float k = f32((unsigned)(127 + e) << 23), sc = f32((unsigned)(127 + e) << 23);
            for (unsigned lo = 0; lo < 4; lo++) {
                float a = f32(0x3F800000u + lo) * k;
                quatro(a, f32(0x33800001u) * sc, f32(0x3F7FFFFEu));
                quatro(a, f32(0x33800001u) * sc, f32(0xBF7FFFFEu));
                quatro(-a, f32(0x33800001u) * sc, f32(0x3F7FFFFEu));
                quatro(a, f32(0x3F7FFFFEu), f32(0xB3800001u) * sc);
            }
        }
        for (int it = 0; it < 3000; it++) {
            s ^= s << 13; s ^= s >> 7; s ^= s << 17;
            unsigned en = 100 + (unsigned)(s % 50), em = 100 + (unsigned)((s >> 6) % 50);
            float n = f32((unsigned)(s >> 20) & 0x807FFFFFu | en << 23), m = f32((unsigned)(s >> 35) & 0x807FFFFFu | em << 23);
            double p = (double)n * (double)m;
            float a;
            switch (it % 5) {
            case 0: a = f32(((unsigned)s & 0x807FFFFFu) | ((en + em - 127 + (unsigned)(s >> 60) % 5 - 2) & 0xFF) << 23); break;
            case 1: a = (float)(-p); break;                          /* cancelamento */
            case 2: { float c = (float)(-p); a = f32(b32(c) + ((s >> 30) & 1 ? 1 : -1)); break; }
            case 3: {                                                /* a + p perto do meio de dois floats */
                float big = f32(((unsigned)(s >> 9) & 0x007FFFFFu) | ((en + em - 127 + 24) & 0xFF) << 23);
                a = big; break;
            }
            default: a = f32((unsigned)s); break;
            }
            quatro(a, n, m);
            if (it % 3 == 0) quatro(a, m, n);
        }
        set_fpcr(0);
        a64t_puts("modo "); a64t_hex(modos[md]); a64t_puts(" h "); a64t_hex(h); a64t_puts("\n");
    }
    const unsigned long long esperado = 0x15b66d529dba1336ull;   /* Apple M5 Max, macOS 27.2 (último modo) */
    if (h != esperado) { a64t_puts("FALHA: hash diferente do hardware\n"); return 1; }
    return 0;
}
