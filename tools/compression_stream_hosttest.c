/* Teste de host do compression_stream_* do libcompression do mOS com dst pequeno, como o OutputFilter/InputFilter do
 * overlay Swift Compression (64 KiB, aqui 4 KiB): a saída dos algoritmos sem fluxo (LZ4, LZFSE, LZMA, Brotli) tem de
 * sair em vários process() seguidos, e a decodificação de uma saída maior que o dst não pode truncar.
 * Linux/macOS (host; o liblzma e o zlib são os do host, o resto é o código vendorizado):
 *   T=userland/third_party
 *   cc -O1 -w -I$T/zlib -I$T/lz4 -I$T/lzfse -I$T/xz/src/liblzma/api -I$T/brotli/c/include \
 *     tools/compression_stream_hosttest.c userland/frameworks/libcompression/compression.c \
 *     $T/lz4/{lz4,lz4hc,lz4frame,xxhash}.c $T/lzfse/*.c $T/brotli/c/{common,dec,enc}/*.c -llzma -lz -lm -o /tmp/cst && /tmp/cst
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *dst_ptr;
    size_t dst_size;
    const uint8_t *src_ptr;
    size_t src_size;
    void *state;
} compression_stream;
int compression_stream_init(compression_stream *, int, int);
int compression_stream_process(compression_stream *, int);
int compression_stream_destroy(compression_stream *);

/* passa src em pedaços de 3000 bytes e tira a saída em pedaços de 4096; devolve o total ou -1 */
static long run(int op, int algo, const uint8_t *src, size_t sn, uint8_t *out, size_t cap) {
    compression_stream s;
    uint8_t dst[4096];
    size_t off = 0, total = 0;
    int st;
    if (compression_stream_init(&s, op, algo) != 0) return -1;
    for (;;) {
        size_t n = sn - off < 3000 ? sn - off : 3000;
        int fin = off + n == sn;
        s.src_ptr = src + off;
        s.src_size = n;
        do {
            s.dst_ptr = dst;
            s.dst_size = sizeof dst;
            st = compression_stream_process(&s, fin ? 1 : 0);
            if (st < 0) { compression_stream_destroy(&s); return -1; }
            size_t w = sizeof dst - s.dst_size;
            if (total + w > cap) { compression_stream_destroy(&s); return -1; }
            memcpy(out + total, dst, w);
            total += w;
        } while (s.src_size > 0 || (fin && st != 1));
        off += n;
        if (fin) break;
    }
    compression_stream_destroy(&s);
    return (long)total;
}

int main(void) {
    static const struct { int algo; const char *nome; } algos[] = {
        { 0x205, "zlib" }, { 0x100, "lz4" }, { 0x801, "lzfse" }, { 0x306, "lzma" }, { 0xB02, "brotli" },
    };
    size_t n = 300000, i;
    uint8_t *plain = malloc(n), *comp = malloc(2 * n + 65536), *back = malloc(n + 65536);
    unsigned x = 12345;
    int falhas = 0;
    for (i = 0; i < n; i++) {              /* metade texto repetido, metade pseudoaleatório: não comprime a 0 */
        x = x * 1103515245u + 12345u;
        plain[i] = (i % 2000) < 1000 ? (uint8_t)("mOS compression stream "[i % 23]) : (uint8_t)(x >> 16);
    }
    for (i = 0; i < sizeof algos / sizeof algos[0]; i++) {
        long c = run(0, algos[i].algo, plain, n, comp, 2 * n + 65536);
        long d = c > 0 ? run(1, algos[i].algo, comp, (size_t)c, back, n + 65536) : -1;
        int ok = c > 0 && d == (long)n && !memcmp(plain, back, n);
        printf("%s %s: %zu -> %ld -> %ld\n", ok ? "ok" : "FALHA", algos[i].nome, n, c, d);
        falhas += !ok;
    }
    /* razão alta (1 MiB de zeros): a saída da decodificação passa muito do palpite inicial do buffer */
    {
        size_t zn = 1 << 20;
        uint8_t *z = calloc(1, zn), *zb = malloc(zn + 65536);
        for (i = 0; i < sizeof algos / sizeof algos[0]; i++) {
            long c = run(0, algos[i].algo, z, zn, comp, 2 * n + 65536);
            long d = c > 0 ? run(1, algos[i].algo, comp, (size_t)c, zb, zn + 65536) : -1;
            int ok = c > 0 && d == (long)zn && !memcmp(z, zb, zn);
            printf("%s %s zeros: %zu -> %ld -> %ld\n", ok ? "ok" : "FALHA", algos[i].nome, zn, c, d);
            falhas += !ok;
        }
        free(z);
        free(zb);
    }
    /* dado corrompido: erro, não laço nem saída */
    {
        long c = run(0, 0x306, plain, n, comp, 2 * n + 65536), d;
        comp[c / 2] ^= 0x55;
        d = run(1, 0x306, comp, (size_t)c, back, n + 65536);
        printf("%s lzma corrompido: %ld\n", d < 0 ? "ok" : "FALHA", d);
        falhas += d >= 0;
    }
    /* fluxo vazio: codifica e volta a nada */
    {
        long c = run(0, 0x801, plain, 0, comp, 2 * n), d = c > 0 ? run(1, 0x801, comp, (size_t)c, back, n) : -1;
        int ok = c > 0 && d == 0;
        printf("%s lzfse vazio: %ld -> %ld\n", ok ? "ok" : "FALHA", c, d);
        falhas += !ok;
    }
    printf("%s\n", falhas ? "compression_stream: FALHOU" : "compression_stream: TODOS OK");
    return falhas != 0;
}
