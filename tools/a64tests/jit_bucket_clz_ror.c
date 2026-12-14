/* regressão do JIT: índice de balde de um alocador (tamanho -> balde) com clz, ror por registrador, and, sub com
 * deslocamento, cinc e csel, na ordem em que um compilador gera para o arm64 (o Chromium aborta com brk quando o
 * índice passa do limite). Compara interpretador × JIT pelo hash de muitos tamanhos. */
#include "a64t.h"

static unsigned long balde(unsigned long x8) {
    unsigned long r;
    __asm__ volatile(
        "mov  w9, #0xfffff\n"
        "add  x9, %1, x9\n"
        "lsr  x9, x9, #4\n"
        "cmp  %1, #0x0\n"
        "csel x9, xzr, x9, eq\n"
        "clz  x10, %1\n"
        "mov  w11, #0x3c\n"
        "sub  w11, w11, w10\n"
        "ror  x11, %1, x11\n"
        "and  x12, x11, #0x7\n"
        "sub  x10, x12, x10, lsl #3\n"
        "cmp  x11, #0xf\n"
        "cinc x10, x10, hi\n"
        "add  x10, x10, #0x1c7\n"
        "mov  w11, #0x6f\n"
        "cmp  x10, #0x6f\n"
        "csel x10, x10, x11, lo\n"
        "cmp  %1, #0x101\n"
        "csel %0, x9, x10, lo\n"
        : "=&r"(r) : "r"(x8) : "x9", "x10", "x11", "x12", "cc");
    return r;
}

int main(void) {
    static const unsigned long fixos[] = {0, 1, 8, 16, 0x100, 0x101, 0x110, 0x1000, 0x4000, 0x10000, 0x40000,
                                          0xF0000, 0x100000, 0x123456, 0x7fffffff, 0x80000000ul};
    unsigned long h = 0;
    for (unsigned i = 0; i < sizeof fixos / sizeof fixos[0]; i++) {
        unsigned long b = balde(fixos[i]);
        a64t_hex(fixos[i]); a64t_puts(" -> "); a64t_hex(b); a64t_puts("\n");
        h = h * 31 + b;
    }
    unsigned long x = 0x9e3779b97f4a7c15ul;
    for (unsigned i = 0; i < 20000; i++) {
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
        h = h * 31 + balde(x >> (x & 63));
    }
    a64t_puts("hash "); a64t_hex(h); a64t_puts("\n");
    return 0;
}
