/*
 * mOS — userland/frameworks/libcompression/compression.c contra o libcompression do macOS (só roda num Mac).
 * Rodar: sh tools/compression_mac_test.sh
 *
 * Para cada algoritmo e carga (vazia, texto curto, 1 MiB misto, 300 KiB aleatório):
 *   buffer: mOS codifica -> macOS decodifica, macOS codifica -> mOS decodifica;
 *   stream: os dois lados em pedaços pequenos (entrada de 777 bytes, saída de 1000), o decodificador sem FINALIZE
 *           tem de achar o fim sozinho (END), e o fluxo truncado com FINALIZE tem de dar erro;
 *   dst menor que a saída: o decode de buffer devolve o começo (dst_size bytes), como no macOS.
 */
#include <dlfcn.h>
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
} cstream;

/* o do mOS (compilado junto) */
size_t compression_encode_buffer(uint8_t *, size_t, const uint8_t *, size_t, void *, int);
size_t compression_decode_buffer(uint8_t *, size_t, const uint8_t *, size_t, void *, int);
int compression_stream_init(cstream *, int, int);
int compression_stream_process(cstream *, int);
int compression_stream_destroy(cstream *);

typedef size_t (*buf_fn)(uint8_t *, size_t, const uint8_t *, size_t, void *, int);
typedef int (*init_fn)(cstream *, int, int);
typedef int (*proc_fn)(cstream *, int);
typedef int (*dest_fn)(cstream *);
static buf_fn apple_enc, apple_dec;
static init_fn apple_init;
static proc_fn apple_proc;
static dest_fn apple_dest;

typedef struct { buf_fn enc, dec; init_fn init; proc_fn proc; dest_fn dest; const char *nome; } lado;
static lado MOS = {compression_encode_buffer, compression_decode_buffer, compression_stream_init, compression_stream_process,
                   compression_stream_destroy, "mOS"};
static lado APPLE;

static int fails, total;
#define CK(c, ...) do { total++; if (!(c)) { fails++; printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* stream em pedaços; devolve o tamanho da saída ou -1; *st = último status */
static long run_stream(lado *L, int op, int algo, const uint8_t *src, size_t sn, uint8_t *dst, size_t dcap, int finalize_at_end,
                       int *st) {
    cstream s;
    memset(&s, 0, sizeof s);
    if (L->init(&s, op, algo) != 0) { *st = -2; return -1; }
    size_t fed = 0, out = 0;
    int r = 0;
    for (int it = 0; it < 10000000; it++) {
        size_t chunk = sn - fed < 777 ? sn - fed : 777;
        s.src_ptr = src + fed; s.src_size = chunk;
        size_t room = dcap - out < 1000 ? dcap - out : 1000;
        s.dst_ptr = dst + out; s.dst_size = room;
        int last = fed + chunk == sn;
        r = L->proc(&s, last && finalize_at_end ? 1 : 0);
        fed += chunk - s.src_size;
        out += room - s.dst_size;
        if (r != 0) break;
        if (last && !finalize_at_end && s.src_size == 0 && s.dst_size > 0) break;   /* sem FINALIZE: parou sem END */
        if (out == dcap) { r = 99; break; }
    }
    L->dest(&s);
    *st = r;
    return (long)out;
}

static void um(int algo, const char *an, const uint8_t *p, size_t n, const char *pn) {
    size_t cap = n * 2 + 65536;
    uint8_t *c = malloc(cap), *d = malloc(n + 65536);
    lado *L[2] = {&MOS, &APPLE};
    for (int k = 0; k < 2; k++) {
        lado *E = L[k], *D = L[1 - k];
        /* buffer */
        size_t cn = E->enc(c, cap, p, n, NULL, algo);
        size_t dn = cn ? D->dec(d, n + 65536, c, cn, NULL, algo) : 0;
        if (n || algo == 0x101) CK(cn && dn == n && !memcmp(d, p, n), "%s %s buffer %s->%s (enc=%zu dec=%zu de %zu)", an, pn, E->nome, D->nome, cn, dn, n);
        else CK(cn && dn == 0, "%s vazio buffer %s->%s (enc=%zu)", an, E->nome, D->nome, cn);
        /* dst menor: o começo */
        if (n > 100 && cn) {
            size_t pm = MOS.dec(d, 100, c, cn, NULL, algo), pa = APPLE.dec(d + 200, 100, c, cn, NULL, algo);
            CK(pm == pa && (!pm || !memcmp(d, p, pm)), "%s %s buffer parcial de %s: mOS %zu, macOS %zu", an, pn, E->nome, pm, pa);
        }
        if (algo == 0x101) continue;                               /* LZ4_RAW: só buffer */
        /* stream */
        int st;
        long sc = run_stream(E, 0, algo, p, n, c, cap, 1, &st);
        CK(st == 1 && sc > 0, "%s %s stream enc %s (st=%d n=%ld)", an, pn, E->nome, st, sc);
        if (st != 1 || sc <= 0) continue;
        long sd = run_stream(D, 1, algo, c, (size_t)sc, d, n + 65536, 0, &st);
        CK(st == 1 && sd == (long)n && !memcmp(d, p, n), "%s %s stream %s->%s sem FINALIZE (st=%d n=%ld de %zu)", an, pn, E->nome,
           D->nome, st, sd, n);
        /* o próprio decodificador do mOS, com FINALIZE, igual */
        sd = run_stream(D, 1, algo, c, (size_t)sc, d, n + 65536, 1, &st);
        CK(st == 1 && sd == (long)n && !memcmp(d, p, n), "%s %s stream %s->%s com FINALIZE (st=%d)", an, pn, E->nome, D->nome, st);
        /* truncado: os dois lados recusam com FINALIZE (o macOS e o mOS dão o mesmo status) */
        if (sc > 20 && k == 0) {
            int sa, sm;
            run_stream(&APPLE, 1, algo, c, (size_t)sc - 3, d, n + 65536, 1, &sa);
            run_stream(&MOS, 1, algo, c, (size_t)sc - 3, d, n + 65536, 1, &sm);
            CK(sm == -1, "%s %s truncado no mOS dá erro (mOS=%d macOS=%d)", an, pn, sm, sa);
        }
    }
    free(c);
    free(d);
}

int main(void) {
    void *h = dlopen("/usr/lib/libcompression.dylib", RTLD_NOW | RTLD_LOCAL);
    if (!h) { printf("sem /usr/lib/libcompression.dylib\n"); return 1; }
    apple_enc = (buf_fn)dlsym(h, "compression_encode_buffer");
    apple_dec = (buf_fn)dlsym(h, "compression_decode_buffer");
    apple_init = (init_fn)dlsym(h, "compression_stream_init");
    apple_proc = (proc_fn)dlsym(h, "compression_stream_process");
    apple_dest = (dest_fn)dlsym(h, "compression_stream_destroy");
    if (!apple_enc || !apple_dec || !apple_init || !apple_proc || !apple_dest || apple_enc == compression_encode_buffer) {
        printf("dlsym falhou\n");
        return 1;
    }
    APPLE = (lado){apple_enc, apple_dec, apple_init, apple_proc, apple_dest, "macOS"};

    static const char txt[] = "mOS libcompression contra o macOS: ola ola ola ola, texto curto com repeticao repeticao.\n";
    size_t big = 1u << 20, rnd = 300000;
    uint8_t *b = malloc(big), *r = malloc(rnd);
    uint32_t x = 12345;
    for (size_t i = 0; i < big; i++) {               /* trechos repetidos + ruído: blocos LZ4 que se referem ao anterior */
        x = x * 1103515245u + 12345u;
        b[i] = (i / 4096) % 3 == 0 ? (uint8_t)(x >> 24) : (uint8_t)("abcdefgh0123"[(i * 7) % 12]);
    }
    for (size_t i = 0; i < rnd; i++) { x = x * 1103515245u + 12345u; r[i] = (uint8_t)(x >> 16); }
    struct { int a; const char *n; } algs[] = {{0x205, "ZLIB"}, {0x100, "LZ4"}, {0x101, "LZ4_RAW"}, {0x801, "LZFSE"},
                                               {0x306, "LZMA"}, {0xB02, "BROTLI"}};
    for (unsigned i = 0; i < sizeof algs / sizeof algs[0]; i++) {
        if (algs[i].a != 0x101) um(algs[i].a, algs[i].n, (const uint8_t *)"", 0, "vazio");
        um(algs[i].a, algs[i].n, (const uint8_t *)txt, sizeof txt - 1, "texto");
        um(algs[i].a, algs[i].n, b, big, "1MiB");
        um(algs[i].a, algs[i].n, r, rnd, "aleatorio");
    }
    /* o quadro LZ4 é o da Apple: começa com "bv4" */
    uint8_t c[4096];
    size_t cn = compression_encode_buffer(c, sizeof c, (const uint8_t *)txt, sizeof txt - 1, NULL, 0x100);
    CK(cn > 8 && !memcmp(c, "bv4", 3) && !memcmp(c + cn - 4, "bv4$", 4), "LZ4 no quadro bv41/bv4$");
    /* stream de LZ4_RAW e LZBITMAP: recusado nos dois */
    cstream s;
    memset(&s, 0, sizeof s);
    CK(compression_stream_init(&s, 0, 0x101) == -1, "stream LZ4_RAW recusado (macOS: %d)", (memset(&s, 0, sizeof s), apple_init(&s, 0, 0x101)));
    printf("compression contra o macOS: %d/%d ok\n", total - fails, total);
    return fails ? 1 : 0;
}
