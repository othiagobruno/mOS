/* frente JIT: FMADD/FMSUB/FNMADD/FNMSUB de D. Sem FMA3 no host o JIT faz o produto exato (Dekker), a soma exata
 * (TwoSum), o resto em arredondamento para ímpar e uma soma final em RN (s_fma_d_odd); com FMA3 usa vfmadd.
 * Casos: valores especiais (zeros com sinal, denormais, inf, NaN, limites), aleatórios, cancelamento
 * (a = -arredondado(n*m): o resultado é o erro do produto), somas no meio de dois doubles com um resto de 2^-104
 * (onde dois arredondamentos erram), bordas das faixas de expoente do caminho rápido, nos modos de FPCR RN, RZ,
 * RP, RM, FZ e DN. Mistura o resultado e o FPSR de cada instrução num hash.
 * O hash esperado veio do próprio processador (Apple M5 Max, macOS 27.2):
 *   clang -arch arm64 -O1 -Itools/a64tests tools/a64tests/jit_fmad.c -o /tmp/fmad && /tmp/fmad */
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
#define F3(ins, a, n, m) { double r; __asm__ volatile(ins : "=w"(r) : "w"(n), "w"(m), "w"(a)); mix(b64(r)); mixq(); }
static void quatro(double a, double n, double m) {
    F3("fmadd %d0, %d1, %d2, %d3", a, n, m) F3("fmsub %d0, %d1, %d2, %d3", a, n, m)
    F3("fnmadd %d0, %d1, %d2, %d3", a, n, m) F3("fnmsub %d0, %d1, %d2, %d3", a, n, m)
}
static unsigned long long s = 0x5DEECE66Dull;
static unsigned long long rnd(void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
/* (1 + k 2^-52) 2^e com sinal */
static double fx(long long k, int e, int neg) {
    unsigned long long b = ((unsigned long long)(1023 + e) << 52) + (unsigned long long)k;
    return f64(b | (neg ? 1ull << 63 : 0));
}

int main(void) {
    static const unsigned long long esp[] = { 0, 1ull << 63, 1, 0x8008000000000000ull, 0x0010000000000000ull,
        0x3FF0000000000000ull, 0xBFF0000000000000ull, 0x7FEFFFFFFFFFFFFFull, 0xFFEFFFFFFFFFFFFFull, 0x7FF0000000000000ull,
        0xFFF0000000000000ull, 0x7FF8000000000000ull, 0x7FF0000000000001ull, 0x3CA0000000000000ull, 0x1FF0000000000000ull,
        0x5FE0000000000000ull };
    static const unsigned long long modos[] = { 0, 1ull << 22, 2ull << 22, 3ull << 22, 1ull << 24, 1ull << 25 };
    for (unsigned md = 0; md < sizeof modos / sizeof modos[0]; md++) {
        set_fpcr(modos[md]);
        for (unsigned i = 0; i < 16; i++) for (unsigned j = 0; j < 16; j++) for (unsigned k = 0; k < 16; k += 3)
            quatro(f64(esp[k]), f64(esp[i]), f64(esp[j]));
        /* (1 + a u)(1 + b u) + ±2^j (1 + c u), u = 2^-52: o produto tem um resto ab 2^-104 e a soma cai no meio de dois
         * doubles (ex.: (1+u)(1+u) + 4 = 5 + 2^-51 + 2^-104, que vai para 5 + 2^-50; dois arredondamentos dão 5) */
        for (int it = 0; it < 4000; it++) {
            int s1 = (int)(rnd() % 40) - 20, s2 = (int)(rnd() % 40) - 20, j = (int)(rnd() % 12) + 1;
            long long a = (long long)(rnd() % 31) - 15, b = (long long)(rnd() % 31) - 15, c = (long long)(rnd() % 31) - 15;
            double n = fx(a < 0 ? a + (1ll << 52) : a, s1 - (a < 0), (int)(rnd() & 1));
            double m = fx(b < 0 ? b + (1ll << 52) : b, s2 - (b < 0), (int)(rnd() & 1));
            double z = fx(c < 0 ? c + (1ll << 52) : c, j + s1 + s2 - (c < 0), (int)(rnd() & 1));
            quatro(z, n, m);
        }
        quatro(4.0, fx(1, 0, 0), fx(1, 0, 0));
        /* bordas das faixas do caminho rápido do JIT: expoentes de n e m perto de 995, soma perto de -970 e 1020,
         * o de a perto de 1021, e resultados que estouram ou ficam subnormais */
        static const int ee[] = { -1022, -1000, -971, -970, -969, -500, -485, -484, -100, 0, 100, 484, 485, 510, 511,
                                  994, 995, 996, 1000, 1020, 1021, 1022, 1023 };
        const int ne = (int)(sizeof ee / sizeof ee[0]);
        for (int i = 0; i < ne; i++) for (int k = 0; k < ne; k++) {
            int en = ee[i], em = ee[k] - (k & 1 ? en : 0);
            if (em < -1022) em = -1022;
            if (em > 1023) em = 1023;
            unsigned long long r1 = rnd(), r2 = rnd(), r3 = rnd();
            double n = f64((r1 & 0x800FFFFFFFFFFFFFull) | (unsigned long long)(en + 1023) << 52);
            double m = f64((r2 & 0x800FFFFFFFFFFFFFull) | (unsigned long long)(em + 1023) << 52);
            int ez = ee[(i + k) % ne];
            double a = f64((r3 & 0x800FFFFFFFFFFFFFull) | (unsigned long long)(ez + 1023) << 52);
            quatro(a, n, m);
            quatro(-(n * m), n, m);
        }
        for (int it = 0; it < 6000; it++) {
            unsigned long long r = rnd();
            unsigned en = 900 + (unsigned)(r % 250), em = 900 + (unsigned)((r >> 9) % 250);
            double n = f64((rnd() & 0x800FFFFFFFFFFFFFull) | (unsigned long long)en << 52);
            double m = f64((rnd() & 0x800FFFFFFFFFFFFFull) | (unsigned long long)em << 52);
            double p = n * m, a;
            switch (it % 6) {
            case 0: a = f64((rnd() & 0x800FFFFFFFFFFFFFull) | (unsigned long long)((en + em - 1023 + (unsigned)(r >> 60) % 7 - 3) & 0x7FF) << 52); break;
            case 1: a = -p; break;                                   /* cancelamento */
            case 2: a = f64(b64(-p) + ((r >> 30) & 1 ? 1 : -1)); break;
            case 3: a = f64((rnd() & 0x800FFFFFFFFFFFFFull) | (unsigned long long)((en + em - 1023 + 53) & 0x7FF) << 52); break;
            case 4: a = f64((rnd() & 0x800FFFFFFFFFFFFFull) | (unsigned long long)((en + em - 1023 - 60) & 0x7FF) << 52); break;
            default: a = f64(rnd()); break;
            }
            quatro(a, n, m);
            if (it % 3 == 0) quatro(a, m, n);
        }
        set_fpcr(0);
        a64t_puts("modo "); a64t_hex(modos[md]); a64t_puts(" h "); a64t_hex(h); a64t_puts("\n");
    }
    const unsigned long long esperado = 0xce9f46a9078858eaull;   /* Apple M5 Max, macOS 27.2 (último modo) */
    if (h != esperado) { a64t_puts("FALHA: hash diferente do hardware\n"); return 1; }
    return 0;
}
