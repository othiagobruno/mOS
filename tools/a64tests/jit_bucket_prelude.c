/* regressão do JIT: o trecho de um alocador (Electron/Chromium arm64) que abortava com brk #0 num CHECK do índice
 * de balde, na ordem do binário: ldr q2,[x20,#0x20]; stp q1,q2,[x19,#0x90]; str q0,[x19,#0x80];
 * stlur x8,[x19,#0x70]; ldrb/strb em sequência; ldr x8,[x20,#0x10] e o balde do tamanho com clz, ror por
 * registrador, cinc e csel. Tudo num bloco só, para o JIT traduzir junto.
 * A referência do balde é C sem a instrução CLZ (tabela de bytes), então o teste acusa o CLZ errado mesmo se os
 * dois motores errassem igual; também confere cada byte das stores de Q, do stlur e dos strb.
 * Com o JIT de antes do emit_clz, no TCG do Nehalem (lzcnt executado como bsr, A64JIT_LZCNT=bsr no harness),
 * todo tamanho acima de 0x100 dava o balde 0x6f, o limite: é o CHECK que matava o app. De 0x101 a 0xF0000 o
 * balde certo fica abaixo de 0x6f; acima disso (página grande) 0x6f é legítimo. */
#include "a64t.h"

typedef unsigned long u64;
typedef unsigned char u8;

static u8 lz8[256];
static void lz8_init(void) {
    lz8[0] = 8;
    for (int i = 1; i < 256; i++) lz8[i] = (u8)(lz8[i >> 1] - 1);
}
static __attribute__((noinline)) unsigned clz64_ref(u64 x) {
    unsigned n = 0;
    for (int i = 0; i < 8; i++) {
        unsigned b = (unsigned)(x >> 56);
        if (b) return n + lz8[b];
        n += 8;
        x <<= 8;
    }
    return 64;
}
static __attribute__((noinline)) u64 balde_ref(u64 x) {
    u64 pequeno = x ? (x + 0xfffff) >> 4 : 0;
    unsigned c = clz64_ref(x);
    unsigned s = (0x3cu - c) & 63;
    u64 r = s ? (x >> s) | (x << (64 - s)) : x;
    u64 v = (r & 7) - ((u64)c << 3);
    if (r > 0xf) v++;
    v += 0x1c7;
    if (!(v < 0x6f)) v = 0x6f;
    return x < 0x101 ? pequeno : v;
}

typedef struct { u64 w[8]; } __attribute__((aligned(16))) origem;   /* x20: tamanho em +0x10, Q em +0x20 */
typedef struct { u8 b[0xc0]; } __attribute__((aligned(16))) destino;  /* x19 */

static u64 trecho(destino *d, const origem *o, const u64 *v01, u64 ptr) {
    u64 r;
    __asm__ volatile(
        "mov  x19, %[d]\n"
        "mov  x20, %[o]\n"
        "ldp  q0, q1, [%[v]]\n"
        "mov  x8, %[p]\n"
        "ldr  q2, [x20, #0x20]\n"
        "stp  q1, q2, [x19, #0x90]\n"
        "str  q0, [x19, #0x80]\n"
        "stlur x8, [x19, #0x70]\n"
        "ldrb w9, [x20, #0x30]\n"
        "strb w9, [x19, #0x78]\n"
        "ldrb w9, [x20, #0x31]\n"
        "strb w9, [x19, #0x79]\n"
        "ldrb w9, [x20, #0x32]\n"
        "strb w9, [x19, #0x7a]\n"
        "ldr  x8, [x20, #0x10]\n"
        "mov  w9, #0xfffff\n"
        "add  x9, x8, x9\n"
        "lsr  x9, x9, #4\n"
        "cmp  x8, #0x0\n"
        "csel x9, xzr, x9, eq\n"
        "clz  x10, x8\n"
        "mov  w11, #0x3c\n"
        "sub  w11, w11, w10\n"
        "ror  x11, x8, x11\n"
        "and  x12, x11, #0x7\n"
        "sub  x10, x12, x10, lsl #3\n"
        "cmp  x11, #0xf\n"
        "cinc x10, x10, hi\n"
        "add  x10, x10, #0x1c7\n"
        "mov  w11, #0x6f\n"
        "cmp  x10, #0x6f\n"
        "csel x10, x10, x11, lo\n"
        "cmp  x8, #0x101\n"
        "csel %[r], x9, x10, lo\n"
        : [r] "=&r"(r)
        : [d] "r"(d), [o] "r"(o), [v] "r"(v01), [p] "r"(ptr)
        : "x8", "x9", "x10", "x11", "x12", "x19", "x20", "v0", "v1", "v2", "memory", "cc");
    return r;
}

static u64 xs = 0x9e3779b97f4a7c15ul;
static u64 rnd(void) { xs ^= xs << 13; xs ^= xs >> 7; xs ^= xs << 17; return xs; }

static unsigned falhas;
static u64 h = 0xcbf29ce484222325ul;
static void mistura(u64 v) { h = (h ^ v) * 0x100000001b3ul; }

static void um(u64 tam, int mostra) {
    static origem o;
    static destino d;
    u64 v01[4] __attribute__((aligned(16)));
    for (int i = 0; i < 8; i++) o.w[i] = rnd();
    o.w[2] = tam;
    for (int i = 0; i < 4; i++) v01[i] = rnd();
    for (int i = 0; i < 0xc0; i++) d.b[i] = (u8)(0xa5 ^ i);
    u64 ptr = rnd();
    u64 b = trecho(&d, &o, v01, ptr), e = balde_ref(tam);
    const u8 *ob = (const u8 *)o.w, *vb = (const u8 *)v01;
    unsigned ruins = 0;
    for (int i = 0; i < 0xc0; i++) {
        u8 esp = (u8)(0xa5 ^ i);
        if (i >= 0x70 && i < 0x78) esp = (u8)(ptr >> (8 * (i - 0x70)));
        else if (i >= 0x78 && i < 0x7b) esp = ob[0x30 + i - 0x78];
        else if (i >= 0x80 && i < 0xa0) esp = vb[i - 0x80];            /* q0, q1 */
        else if (i >= 0xa0 && i < 0xb0) esp = ob[0x20 + i - 0xa0];      /* q2 */
        if (d.b[i] != esp) ruins++;
        mistura(d.b[i]);
    }
    mistura(b);
    int ok = b == e && !ruins && !(tam >= 0x101 && tam <= 0xF0000 && b >= 0x6f);
    if (!ok) falhas++;
    if (mostra || (!ok && falhas <= 8)) {
        a64t_puts(ok ? "ok    " : "FALHA "); a64t_hex(tam); a64t_puts(" balde "); a64t_hex(b);
        a64t_puts(" esperado "); a64t_hex(e);
        if (ruins) a64t_puts(" (bytes das stores errados)");
        a64t_puts("\n");
    }
}

int main(void) {
    lz8_init();
    /* tamanhos que um alocador pede: pequenos, potências de 2 e vizinhas, páginas, e os extremos */
    static const u64 fixos[] = {0, 1, 8, 16, 24, 0x30, 0x100, 0x101, 0x110, 0x120, 0x180, 0x1f0, 0x200, 0x3f8,
                                0x400, 0x1000, 0x1008, 0x4000, 0x10000, 0x40000, 0xF0000, 0xFFFF0, 0x100000,
                                0x123456, 0x7fffffff, 0x80000000ul, 0xffffffffffffffful};
    for (unsigned i = 0; i < sizeof fixos / sizeof fixos[0]; i++) um(fixos[i], 1);
    for (unsigned i = 0; i < 20000; i++) {
        u64 x = rnd();
        um(i & 1 ? (x & 0x7ffff) + 0x101 : x >> (x & 63), 0);
    }
    a64t_puts("falhas "); a64t_hex(falhas); a64t_puts(" hash "); a64t_hex(h); a64t_puts("\n");
    return falhas ? 1 : 0;
}
