/* frente JIT: SHA1C/SHA1P/SHA1M/SHA1SU0/SHA1SU1/SHA1H e SHA256H/H2/SU0/SU1 nativos no JIT (inteiros do x86,
 * sem SHA-NI), interpretador × JIT × processador.
 *   - SHA-1 e SHA-256 de "abc" e de 1 milhão de "a" (FIPS 180-4) com as instruções, contra o valor publicado;
 *   - estado aleatório nos v0..v3 e cada forma, inclusive com registradores repetidos (sha1c q0, s0, v0.4s);
 *   - x8..x15 vivos em volta das instruções (o JIT tira os voláteis do cache de registradores).
 * O hash esperado veio do próprio processador (Apple M5 Max, macOS 27.2):
 *   clang -arch arm64 -O1 -march=armv8.4-a+sha2 -Itools/a64tests tools/a64tests/jit_sha1.c -o /tmp/sha1 && /tmp/sha1
 * Uso: jit_sha1.elf [voltas]  (o hash só confere com o número padrão de voltas). */
#include "a64t.h"
#ifdef __APPLE__
long write(int, const void *, unsigned long);
long a64t_write(int fd, const void *b, unsigned long n) { return write(fd, b, n); }
#endif
typedef unsigned int v4 __attribute__((vector_size(16)));

static unsigned long long h = 1469598103934665603ull;
static void mix(unsigned long long v) { h = (h ^ v) * 1099511628211ull; }
static unsigned long long rs = 0x9E3779B97F4A7C15ull;
static unsigned long long rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return rs; }
static unsigned long parse(const char *s) { unsigned long v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (unsigned long)(*s++ - '0'); return v; }

static v4 st[4];
#define RUN(ins) __asm__ volatile("ldp q0, q1, [%0]\n ldp q2, q3, [%0, #32]\n" ins "\n stp q0, q1, [%0]\n stp q2, q3, [%0, #32]" \
                                  :: "r"(st) : "v0", "v1", "v2", "v3", "memory")
static void mixst(void) { for (int i = 0; i < 4; i++) for (int e = 0; e < 4; e++) mix(st[i][e]); }

/* ---- SHA-1 e SHA-256 completos com as instruções ---- */
static unsigned be32(const unsigned char *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
static const unsigned K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
    0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
    0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
static void sha256_bloco(v4 *abcd, v4 *efgh, const unsigned char *p) {
    v4 w[4], a = *abcd, e = *efgh;
    for (int i = 0; i < 4; i++) w[i] = (v4){ be32(p + 16 * i), be32(p + 16 * i + 4), be32(p + 16 * i + 8), be32(p + 16 * i + 12) };
    for (int r = 0; r < 16; r++) {
        v4 k = { K256[4 * r], K256[4 * r + 1], K256[4 * r + 2], K256[4 * r + 3] }, t = w[r & 3] + k, s = a;
        __asm__ volatile("sha256h %q0, %q1, %2.4s" : "+w"(a) : "w"(e), "w"(t));
        __asm__ volatile("sha256h2 %q0, %q1, %2.4s" : "+w"(e) : "w"(s), "w"(t));
        if (r < 12) __asm__ volatile("sha256su0 %0.4s, %1.4s\n sha256su1 %0.4s, %2.4s, %3.4s"
                                     : "+w"(w[r & 3]) : "w"(w[(r + 1) & 3]), "w"(w[(r + 2) & 3]), "w"(w[(r + 3) & 3]));
    }
    *abcd += a; *efgh += e;
}
static void sha1_bloco(v4 *abcd, unsigned *e0, const unsigned char *p) {
    v4 w[4], a = *abcd;
    unsigned e = *e0;
    for (int i = 0; i < 4; i++) w[i] = (v4){ be32(p + 16 * i), be32(p + 16 * i + 4), be32(p + 16 * i + 8), be32(p + 16 * i + 12) };
    for (int r = 0; r < 20; r++) {
        unsigned k = r < 5 ? 0x5a827999 : r < 10 ? 0x6ed9eba1 : r < 15 ? 0x8f1bbcdc : 0xca62c1d6;
        v4 t = w[r & 3] + (v4){ k, k, k, k };
        unsigned en;
        __asm__ volatile("sha1h %s0, %s1" : "=w"(en) : "w"(a[0]));
        if (r < 5) __asm__ volatile("sha1c %q0, %s1, %2.4s" : "+w"(a) : "w"(e), "w"(t));
        else if (r < 10 || r >= 15) __asm__ volatile("sha1p %q0, %s1, %2.4s" : "+w"(a) : "w"(e), "w"(t));
        else __asm__ volatile("sha1m %q0, %s1, %2.4s" : "+w"(a) : "w"(e), "w"(t));
        e = en;
        if (r < 16) __asm__ volatile("sha1su0 %0.4s, %1.4s, %2.4s\n sha1su1 %0.4s, %3.4s"
                                     : "+w"(w[r & 3]) : "w"(w[(r + 1) & 3]), "w"(w[(r + 2) & 3]), "w"(w[(r + 3) & 3]));
    }
    *abcd += a; *e0 += e;
}
/* mensagem = n cópias do byte c (ou s, se s != 0), com o padding do SHA-1/SHA-256 */
static void hashes(const char *s, unsigned long n, unsigned char c, unsigned o1[5], unsigned o2[8]) {
    v4 a1 = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 }, a2 = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a };
    v4 e2 = { 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    unsigned e1 = 0xc3d2e1f0;
    unsigned char blk[64];
    unsigned long len = s ? a64t_strlen(s) : n, pos = 0;
    int fim = 0, pad = 0;
    while (!fim) {
        int k = 0;
        while (k < 64 && pos < len) { blk[k++] = s ? (unsigned char)s[pos] : c; pos++; }
        if (k < 64 && !pad) { blk[k++] = 0x80; pad = 1; }
        if (k <= 56 && pad) {
            while (k < 56) blk[k++] = 0;
            unsigned long long bits = (unsigned long long)len * 8;
            for (int i = 7; i >= 0; i--) blk[k++] = (unsigned char)(bits >> (8 * i));
            fim = 1;
        }
        while (k < 64) blk[k++] = 0;
        sha1_bloco(&a1, &e1, blk);
        sha256_bloco(&a2, &e2, blk);
    }
    for (int i = 0; i < 4; i++) { o1[i] = a1[i]; o2[i] = a2[i]; o2[4 + i] = e2[i]; }
    o1[4] = e1;
}
static int confere(const char *nome, const unsigned *v, const unsigned *esp, int n) {
    int ok = 1;
    for (int i = 0; i < n; i++) ok &= v[i] == esp[i];
    if (!ok) {
        a64t_puts("FALHA "); a64t_puts(nome); a64t_puts(":");
        for (int i = 0; i < n; i++) { a64t_puts(" "); a64t_hex(v[i]); }
        a64t_puts("\n");
    }
    return ok;
}

int main(int argc, char **argv) {
    unsigned long voltas = argc > 1 ? parse(argv[1]) : 3000;
    int ok = 1;
    unsigned s1[5], s2[8];
    static const unsigned abc1[5] = { 0xa9993e36, 0x4706816a, 0xba3e2571, 0x7850c26c, 0x9cd0d89d };
    static const unsigned abc2[8] = { 0xba7816bf, 0x8f01cfea, 0x414140de, 0x5dae2223, 0xb00361a3, 0x96177a9c, 0xb410ff61, 0xf20015ad };
    static const unsigned mil1[5] = { 0x34aa973c, 0xd4c4daa4, 0xf61eeb2b, 0xdbad2731, 0x6534016f };
    static const unsigned mil2[8] = { 0xcdc76e5c, 0x9914fb92, 0x81a1c7e2, 0x84d73e67, 0xf1809a48, 0xa497200e, 0x046d39cc, 0xc7112cd0 };
    static const unsigned dois1[5] = { 0x84983e44, 0x1c3bd26e, 0xbaae4aa1, 0xf95129e5, 0xe54670f1 };
    static const unsigned dois2[8] = { 0x248d6a61, 0xd20638b8, 0xe5c02693, 0x0c3e6039, 0xa33ce459, 0x64ff2167, 0xf6ecedd4, 0x19db06c1 };
    hashes("abc", 0, 0, s1, s2);
    ok &= confere("sha1(abc)", s1, abc1, 5); ok &= confere("sha256(abc)", s2, abc2, 8);
    hashes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 0, 0, s1, s2);
    ok &= confere("sha1(448 bits)", s1, dois1, 5); ok &= confere("sha256(448 bits)", s2, dois2, 8);
    hashes(0, 1000000, 'a', s1, s2);
    ok &= confere("sha1(1M a)", s1, mil1, 5); ok &= confere("sha256(1M a)", s2, mil2, 8);

    for (unsigned long v = 0; v < voltas; v++) {
        for (int i = 0; i < 4; i++) for (int e = 0; e < 4; e++) st[i][e] = (unsigned)rnd();
        switch (v % 24) {
        case 0: RUN("sha1c q0, s1, v2.4s"); break;
        case 1: RUN("sha1c q0, s0, v0.4s"); break;
        case 2: RUN("sha1p q1, s2, v1.4s"); break;
        case 3: RUN("sha1p q3, s3, v2.4s"); break;
        case 4: RUN("sha1m q2, s2, v3.4s"); break;
        case 5: RUN("sha1m q3, s0, v3.4s"); break;
        case 6: RUN("sha1su0 v0.4s, v1.4s, v2.4s"); break;
        case 7: RUN("sha1su0 v1.4s, v1.4s, v1.4s"); break;
        case 8: RUN("sha1su0 v2.4s, v3.4s, v2.4s"); break;
        case 9: RUN("sha1su1 v0.4s, v1.4s"); break;
        case 10: RUN("sha1su1 v2.4s, v2.4s"); break;
        case 11: RUN("sha1h s0, s1"); break;
        case 12: RUN("sha1h s3, s3"); break;
        case 13: RUN("sha256h q0, q1, v2.4s"); break;
        case 14: RUN("sha256h q0, q0, v0.4s"); break;
        case 15: RUN("sha256h q1, q2, v1.4s"); break;
        case 16: RUN("sha256h2 q2, q3, v0.4s"); break;
        case 17: RUN("sha256h2 q3, q3, v3.4s"); break;
        case 18: RUN("sha256h2 q0, q1, v1.4s"); break;
        case 19: RUN("sha256su0 v0.4s, v1.4s"); break;
        case 20: RUN("sha256su0 v2.4s, v2.4s"); break;
        case 21: RUN("sha256su1 v0.4s, v1.4s, v2.4s"); break;
        case 22: RUN("sha256su1 v1.4s, v1.4s, v1.4s"); break;
        default: RUN("sha1c q1, s0, v3.4s\n sha1su1 v3.4s, v0.4s\n sha256h2 q2, q1, v3.4s\n sha1m q2, s1, v0.4s"); break;
        }
        mixst();
    }
    /* GPRs vivos em volta das instruções */
    unsigned long long g = 0;
    for (int i = 0; i < 64; i++) {
        unsigned long long a = rnd(), b = rnd(), x;
        for (int k = 0; k < 4; k++) for (int e = 0; e < 4; e++) st[k][e] = (unsigned)rnd();
        __asm__ volatile("mov x8, %1\n eor x9, %1, %2\n add x10, %1, %2\n sub x11, %2, %1\n mov x12, %2\n eor x13, %2, #1\n"
                         " add x14, %1, #5\n mvn x15, %1\n"
                         " ldp q0, q1, [%3]\n ldp q2, q3, [%3, #32]\n"
                         " sha1c q0, s1, v2.4s\n sha256h q1, q2, v3.4s\n sha1su1 v2.4s, v0.4s\n sha256su0 v3.4s, v1.4s\n"
                         " stp q0, q1, [%3]\n stp q2, q3, [%3, #32]\n"
                         " eor %0, x8, x9, ror #1\n eor %0, %0, x10, ror #2\n eor %0, %0, x11, ror #3\n eor %0, %0, x12, ror #4\n"
                         " eor %0, %0, x13, ror #5\n eor %0, %0, x14, ror #6\n eor %0, %0, x15, ror #7"
                         : "=&r"(x) : "r"(a), "r"(b), "r"(st)
                         : "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "v0", "v1", "v2", "v3", "memory");
        unsigned long long esp = a ^ ((a ^ b) >> 1 | (a ^ b) << 63);
        unsigned long long t;
#define RR(v, n) ((v) >> (n) | (v) << (64 - (n)))
        t = a + b; esp ^= RR(t, 2); t = b - a; esp ^= RR(t, 3); esp ^= RR(b, 4); t = b ^ 1; esp ^= RR(t, 5);
        t = a + 5; esp ^= RR(t, 6); t = ~a; esp ^= RR(t, 7);
        if (x != esp) { a64t_puts("FALHA gpr vivo: "); a64t_hex(x); a64t_puts(" esperado "); a64t_hex(esp); a64t_puts("\n"); ok = 0; break; }
        g ^= x;
        mixst();
    }
    mix(g);
    a64t_puts("hash "); a64t_hex(h); a64t_puts("\n");
    if (voltas == 3000 && h != 0x37a33b002cb518c8ull) { a64t_puts("FALHA hash diferente do processador\n"); ok = 0; }
    return ok ? 0 : 1;
}
