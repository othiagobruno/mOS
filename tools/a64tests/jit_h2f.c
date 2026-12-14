/* frente JIT: FCVT de half para S e D e FCMP/FCMPE/FCCMP de half. Sem F16C no host (o -cpu Nehalem-v2 do
 * qemu-mac.sh e o Rosetta padrão) o JIT converte o half com inteiros (h2f_int); com F16C, vcvtph2ps.
 * Todas as 65536 palavras de half nas duas conversões e pares (especiais e aleatórios) nas comparações, nos modos
 * de FPCR RN, FZ16, AHP, FZ e RZ; mistura o resultado, o NZCV e o FPSR num hash.
 * O hash esperado veio do próprio processador (Apple M5 Max, macOS 27.2):
 *   clang -arch arm64 -O1 -Itools/a64tests tools/a64tests/jit_h2f.c -o /tmp/h2f && /tmp/h2f */
#include "a64t.h"
#ifdef __APPLE__
long write(int, const void *, unsigned long);
long a64t_write(int fd, const void *b, unsigned long n) { return write(fd, b, n); }
#endif

static unsigned long long h = 1469598103934665603ull;
static void mix(unsigned long long v) { h = (h ^ v) * 1099511628211ull; }
static void mixq(void) { unsigned long long f; __asm__ volatile("mrs %0, fpsr\n msr fpsr, xzr" : "=r"(f)); mix(f); }
static void set_fpcr(unsigned long long v) { __asm__ volatile("msr fpcr, %0" :: "r"(v)); }
static unsigned long long s = 0x9E3779B97F4A7C15ull;
static unsigned long long rnd(void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
typedef __fp16 half;
typedef unsigned long long v2 __attribute__((vector_size(16)));
static half hb(unsigned v) { unsigned short x = (unsigned short)v; half r; __builtin_memcpy(&r, &x, 2); return r; }

static void cmp(unsigned a, unsigned b) {
    half x = hb(a), y = hb(b);
    unsigned long long f;
    __asm__ volatile("fcmp %h1, %h2\n mrs %0, nzcv" : "=r"(f) : "w"(x), "w"(y) : "cc"); mix(f); mixq();
    __asm__ volatile("fcmpe %h1, %h2\n mrs %0, nzcv" : "=r"(f) : "w"(x), "w"(y) : "cc"); mix(f); mixq();
    __asm__ volatile("fcmp %h1, #0.0\n mrs %0, nzcv" : "=r"(f) : "w"(x) : "cc"); mix(f); mixq();
    __asm__ volatile("cmp %w1, %w2\n fccmp %h3, %h4, #0x5, lo\n mrs %0, nzcv"
                     : "=r"(f) : "r"(a), "r"(b), "w"(x), "w"(y) : "cc"); mix(f); mixq();
}

int main(void) {
    static const unsigned long long modos[] = { 0, 1ull << 19, 1ull << 26, 1ull << 24, 3ull << 22 };
    static const unsigned esp[] = { 0x0000, 0x8000, 0x0001, 0x83FF, 0x0400, 0x3C00, 0xBC00, 0x7BFF, 0xFBFF, 0x7C00,
                                    0xFC00, 0x7E00, 0xFE01, 0x7C01, 0x3555, 0x0200 };
    for (unsigned md = 0; md < sizeof modos / sizeof modos[0]; md++) {
        set_fpcr(modos[md]);
        for (unsigned v = 0; v < 65536; v++) {
            half x = hb(v);
            v2 r;                                   /* o registrador inteiro: os bits acima do resultado são zero */
            __asm__ volatile("movi %0.2d, #0xffffffffffffffff\n fcvt %s0, %h1" : "=&w"(r) : "w"(x)); mix(r[0]); mix(r[1]); mixq();
            __asm__ volatile("movi %0.2d, #0xffffffffffffffff\n fcvt %d0, %h1" : "=&w"(r) : "w"(x)); mix(r[0]); mix(r[1]); mixq();
        }
        for (unsigned i = 0; i < 16; i++) for (unsigned j = 0; j < 16; j++) cmp(esp[i], esp[j]);
        for (int it = 0; it < 4000; it++) {
            unsigned a = (unsigned)rnd() & 0xFFFF, b;
            switch (it % 3) {
            case 0: b = (unsigned)rnd() & 0xFFFF; break;
            case 1: b = (a + (unsigned)(rnd() % 5) - 2) & 0xFFFF; break;
            default: b = a ^ 0x8000; break;
            }
            cmp(a, b);
        }
        set_fpcr(0);
        a64t_puts("modo "); a64t_hex(modos[md]); a64t_puts(" h "); a64t_hex(h); a64t_puts("\n");
    }
    const unsigned long long esperado = 0x9836ae3e2008c910ull;   /* Apple M5 Max, macOS 27.2 (último modo) */
    if (h != esperado) { a64t_puts("FALHA: hash diferente do hardware\n"); return 1; }
    return 0;
}
