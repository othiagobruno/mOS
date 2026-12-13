/*
 * mOS — /usr/lib/libcompression.dylib
 * COMPRESSION_ZLIB (0x205) é deflate cru, RFC 1951, zlib 1.3.2 (windowBits -15).
 * COMPRESSION_LZ4 (0x100) é frame LZ4. COMPRESSION_LZ4_RAW (0x101) é um bloco cru.
 * COMPRESSION_LZFSE (0x801) é a referência Apple (BSD-3).
 * COMPRESSION_LZMA (0x306) é o contêiner .xz (liblzma 5.8.1, 0BSD).
 * COMPRESSION_BROTLI (0xB02) é o fluxo Brotli (1.1.0, MIT).
 * COMPRESSION_LZBITMAP (0x702) devolve 0.
 * MOS_LIBSYSTEM: o mesmo arquivo entra no ELF do libSystem.
 * ZLIB, LZ4, LZFSE, LZMA e Brotli são o código vendorizado. LZBITMAP devolve 0.
 * O cz_raw_* já está em compression_z.c.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int compression_algorithm;
typedef struct {
    uint8_t *dst_ptr;
    size_t dst_size;
    const uint8_t *src_ptr;
    size_t src_size;
    void *state;
} compression_stream;

#define COMPRESSION_LZ4       0x100
#define COMPRESSION_LZ4_RAW   0x101
#define COMPRESSION_ZLIB      0x205
#define COMPRESSION_LZMA      0x306
#define COMPRESSION_LZBITMAP  0x702
#define COMPRESSION_LZFSE     0x801
#define COMPRESSION_BROTLI    0xB02

#define COMPRESSION_STATUS_OK    0
#define COMPRESSION_STATUS_END   1
#define COMPRESSION_STATUS_ERROR (-1)
#define COMPRESSION_STREAM_ENCODE 0
#define COMPRESSION_STREAM_FINALIZE 0x0001

#ifdef MOS_LIBSYSTEM
#define Z_SOLO 1
#include "zlib.h"
int cz_raw_begin(z_stream *z, int encode);
void cz_raw_end(z_stream *z, int encode);
size_t cz_raw_buffer(unsigned char *dst, size_t dn, const unsigned char *src, size_t sn, int encode);
#else
#define CZ_HOST 1
#include "../../libsystem/compression_z.c"
#endif

#include "lz4.h"
#include "lz4frame.h"
#include "lzfse.h"
#include <lzma.h>
#include <brotli/encode.h>
#include <brotli/decode.h>

static void warn_unsupported(compression_algorithm a) {
    static int w;
    if (!w++) fprintf(stderr, "libcompression[mOS]: algoritmo 0x%x sem codec (LZBITMAP)\n", a);
}

static int supported(compression_algorithm a) {
    return a == COMPRESSION_ZLIB || a == COMPRESSION_LZ4 || a == COMPRESSION_LZ4_RAW
        || a == COMPRESSION_LZFSE || a == COMPRESSION_LZMA || a == COMPRESSION_BROTLI;
}

size_t compression_encode_scratch_buffer_size(compression_algorithm a) {
    if (a == COMPRESSION_LZFSE) return lzfse_encode_scratch_size();
    return 0;
}

size_t compression_decode_scratch_buffer_size(compression_algorithm a) {
    if (a == COMPRESSION_LZFSE) return lzfse_decode_scratch_size();
    return 0;
}

static size_t lz4_frame_encode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    size_t n;
    if (sn > 0x7fffffff) return 0;
    n = LZ4F_compressFrame(dst, dn, src, sn, NULL);
    return LZ4F_isError(n) ? 0 : n;
}

static size_t lz4_frame_decode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    LZ4F_dctx *ctx = NULL;
    size_t off_s = 0, off_d = 0;
    LZ4F_errorCode_t e = LZ4F_createDecompressionContext(&ctx, LZ4F_VERSION);
    if (LZ4F_isError(e) || !ctx) return 0;
    while (off_s < sn && off_d < dn) {
        size_t ssz = sn - off_s, dsz = dn - off_d;
        size_t r = LZ4F_decompress(ctx, dst + off_d, &dsz, src + off_s, &ssz, NULL);
        if (LZ4F_isError(r)) { LZ4F_freeDecompressionContext(ctx); return 0; }
        off_s += ssz;
        off_d += dsz;
        if (r == 0) break;
    }
    LZ4F_freeDecompressionContext(ctx);
    return off_d;
}

static size_t lz4_raw_encode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    int n;
    if (sn > 0x7fffffff || dn > 0x7fffffff) return 0;
    n = LZ4_compress_default((const char *)src, (char *)dst, (int)sn, (int)dn);
    return n > 0 ? (size_t)n : 0;
}

static size_t lz4_raw_decode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    int n;
    if (sn > 0x7fffffff || dn > 0x7fffffff) return 0;
    n = LZ4_decompress_safe((const char *)src, (char *)dst, (int)sn, (int)dn);
    return n >= 0 ? (size_t)n : 0;
}

static size_t xz_encode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    size_t pos = 0;
    lzma_ret r = lzma_easy_buffer_encode(6, LZMA_CHECK_CRC64, NULL, src, sn, dst, &pos, dn);
    return r == LZMA_OK ? pos : 0;
}

static size_t xz_decode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    uint64_t mem = UINT64_MAX;
    size_t in_pos = 0, out_pos = 0;
    lzma_ret r = lzma_stream_buffer_decode(&mem, 0, NULL, src, &in_pos, sn, dst, &out_pos, dn);
    return r == LZMA_OK ? out_pos : 0;
}

static size_t brotli_encode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    size_t n = dn;
    if (!BrotliEncoderCompress(5, 22, BROTLI_MODE_GENERIC, sn, src, &n, dst)) return 0;
    return n;
}

static size_t brotli_decode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    size_t n = dn;
    if (BrotliDecoderDecompress(sn, src, &n, dst) != BROTLI_DECODER_RESULT_SUCCESS) return 0;
    return n;
}

size_t compression_encode_buffer(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn,
                                 void *scratch, compression_algorithm a) {
    if (!dst || !dn) return 0;
    if (a == COMPRESSION_ZLIB) return cz_raw_buffer(dst, dn, src, sn, 1);
    if (a == COMPRESSION_LZ4) return lz4_frame_encode(dst, dn, src, sn);
    if (a == COMPRESSION_LZ4_RAW) return lz4_raw_encode(dst, dn, src, sn);
    if (a == COMPRESSION_LZFSE) return lzfse_encode_buffer(dst, dn, src, sn, scratch);
    if (a == COMPRESSION_LZMA) return xz_encode(dst, dn, src, sn);
    if (a == COMPRESSION_BROTLI) return brotli_encode(dst, dn, src, sn);
    warn_unsupported(a);
    return 0;
}

size_t compression_decode_buffer(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn,
                                 void *scratch, compression_algorithm a) {
    if (!dst || !dn) return 0;
    if (a == COMPRESSION_ZLIB) return cz_raw_buffer(dst, dn, src, sn, 0);
    if (a == COMPRESSION_LZ4) return lz4_frame_decode(dst, dn, src, sn);
    if (a == COMPRESSION_LZ4_RAW) return lz4_raw_decode(dst, dn, src, sn);
    if (a == COMPRESSION_LZFSE) return lzfse_decode_buffer(dst, dn, src, sn, scratch);
    if (a == COMPRESSION_LZMA) return xz_decode(dst, dn, src, sn);
    if (a == COMPRESSION_BROTLI) return brotli_decode(dst, dn, src, sn);
    warn_unsupported(a);
    return 0;
}

typedef struct {
    int algo;
    int encode;
    int zlib;
    int done;
    z_stream z;
    uint8_t *acc;
    size_t n, cap;
    uint8_t *out;          /* saída inteira (não zlib), entregue em pedaços do tamanho do dst a cada process */
    size_t outn, outoff;
    int out_ready;
} mos_st;

/* decodificação de .xz e Brotli num buffer que cresce: as duas bibliotecas têm decodificador de fluxo, então uma
 * passada só, sem adivinhar o tamanho da saída, e dado inválido é erro na hora (não "falta espaço"). */
static int grow(uint8_t **b, size_t *cap) {
    size_t c = *cap ? *cap * 2 : 65536;
    uint8_t *g;
    if (c < *cap) return 0;
    g = (uint8_t *)realloc(*b, c);
    if (!g) return 0;
    *b = g;
    *cap = c;
    return 1;
}

static int xz_decode_all(const uint8_t *src, size_t sn, uint8_t **out, size_t *outn) {
    lzma_stream z = LZMA_STREAM_INIT;
    uint8_t *b = NULL;
    size_t cap = 0;
    lzma_ret r;
    if (lzma_stream_decoder(&z, UINT64_MAX, 0) != LZMA_OK) return 0;
    z.next_in = src;
    z.avail_in = sn;
    for (;;) {
        if (!grow(&b, &cap)) break;
        z.next_out = b + z.total_out;
        z.avail_out = cap - (size_t)z.total_out;
        r = lzma_code(&z, LZMA_FINISH);
        if (r == LZMA_STREAM_END) { *out = b; *outn = (size_t)z.total_out; lzma_end(&z); return 1; }
        if (r != LZMA_OK && !(r == LZMA_BUF_ERROR && z.avail_out == 0)) break;
    }
    lzma_end(&z);
    free(b);
    return 0;
}

static int brotli_decode_all(const uint8_t *src, size_t sn, uint8_t **out, size_t *outn) {
    BrotliDecoderState *d = BrotliDecoderCreateInstance(NULL, NULL, NULL);
    uint8_t *b = NULL, *o;
    size_t cap = 0, n = 0, ai = sn, ao;
    const uint8_t *ni = src;
    BrotliDecoderResult r;
    if (!d) return 0;
    for (;;) {
        if (!grow(&b, &cap)) break;
        o = b + n;
        ao = cap - n;
        r = BrotliDecoderDecompressStream(d, &ai, &ni, &ao, &o, NULL);
        n = cap - ao;
        if (r == BROTLI_DECODER_RESULT_SUCCESS) { BrotliDecoderDestroyInstance(d); *out = b; *outn = n; return 1; }
        if (r != BROTLI_DECODER_RESULT_NEEDS_MORE_OUTPUT) break;   /* erro, ou entrada truncada */
    }
    BrotliDecoderDestroyInstance(d);
    free(b);
    return 0;
}

/* codifica/decodifica o acumulado inteiro num buffer que cresce até caber: o dst do chamador (o OutputFilter e o
 * InputFilter do Swift usam 64 KiB) costuma ser menor que a saída. Decodificar que encheu o buffer pode ter
 * truncado (o LZFSE e o LZ4 devolvem o tamanho do dst), então repete com o dobro até sobrar espaço. */
static int whole_output(mos_st *st) {
    size_t cap = st->n + st->n / 2 + 4096, r;
    if (st->n == 0 && !st->encode) { st->out_ready = 1; return 1; }   /* fluxo vazio: nada a decodificar */
    if (!st->encode && (st->algo == COMPRESSION_LZMA || st->algo == COMPRESSION_BROTLI)) {
        int ok = st->algo == COMPRESSION_LZMA ? xz_decode_all(st->acc, st->n, &st->out, &st->outn)
                                              : brotli_decode_all(st->acc, st->n, &st->out, &st->outn);
        if (ok) st->out_ready = 1;
        return ok;
    }
    if (!st->encode && cap < st->n * 4) cap = st->n * 4;
    for (;;) {
        uint8_t *b = (uint8_t *)malloc(cap);
        void *scr = NULL;
        size_t sz = st->encode ? compression_encode_scratch_buffer_size(st->algo)
                               : compression_decode_scratch_buffer_size(st->algo);
        if (!b) return 0;
        if (sz && !(scr = malloc(sz))) { free(b); return 0; }
        r = st->encode ? compression_encode_buffer(b, cap, st->acc, st->n, scr, st->algo)
                       : compression_decode_buffer(b, cap, st->acc, st->n, scr, st->algo);
        free(scr);
        if (r && (st->encode || r < cap)) { st->out = b; st->outn = r; st->out_ready = 1; return 1; }
        free(b);
        if (!st->encode && !r) {
            /* 0 na decodificação: erro ou fluxo que decodifica para nada (o cabeçalho e o fim, uns poucos bytes).
             * O buffer cheio dá cap, nunca 0, então crescer não adianta. */
            if (st->n > 32) return 0;
            st->out_ready = 1;
            return 1;
        }
        if (cap > ((size_t)1 << 32) || (st->encode && cap > 4 * st->n + 65536)) return 0;
        cap *= 2;
    }
}

int compression_stream_init(compression_stream *s, int op, int algo) {
    mos_st *st;
    if (!s || !supported(algo)) return COMPRESSION_STATUS_ERROR;
    st = (mos_st *)calloc(1, sizeof *st);
    if (!st) return COMPRESSION_STATUS_ERROR;
    st->algo = algo;
    st->encode = (op == COMPRESSION_STREAM_ENCODE);
    if (algo == COMPRESSION_ZLIB) {
        st->zlib = 1;
        if (!cz_raw_begin(&st->z, st->encode)) { free(st); return COMPRESSION_STATUS_ERROR; }
    }
    s->state = st;
    return COMPRESSION_STATUS_OK;
}

static int bag_add(mos_st *st, const uint8_t *p, size_t n) {
    if (n > (size_t)-1 - st->n) return 0;
    if (st->n + n > st->cap) {
        size_t c = st->cap ? st->cap : 256;
        uint8_t *g;
        while (c < st->n + n) c *= 2;
        g = (uint8_t *)realloc(st->acc, c);
        if (!g) return 0;
        st->acc = g;
        st->cap = c;
    }
    if (n) memcpy(st->acc + st->n, p, n);
    st->n += n;
    return 1;
}

int compression_stream_process(compression_stream *s, int flags) {
    mos_st *st;
    int r;
    size_t n;
    if (!s || !s->state) return COMPRESSION_STATUS_ERROR;
    st = (mos_st *)s->state;
    if (st->done) return COMPRESSION_STATUS_END;
    if (st->zlib) {
        if (s->src_size > 0xffffffffu || s->dst_size > 0xffffffffu) return COMPRESSION_STATUS_ERROR;
        st->z.next_in = (unsigned char *)s->src_ptr;
        st->z.avail_in = (unsigned)s->src_size;
        st->z.next_out = s->dst_ptr;
        st->z.avail_out = (unsigned)s->dst_size;
        r = st->encode ? deflate(&st->z, (flags & COMPRESSION_STREAM_FINALIZE) ? Z_FINISH : Z_NO_FLUSH)
                       : inflate(&st->z, (flags & COMPRESSION_STREAM_FINALIZE) ? Z_FINISH : Z_NO_FLUSH);
        s->src_ptr = st->z.next_in;
        s->src_size = st->z.avail_in;
        s->dst_ptr = st->z.next_out;
        s->dst_size = st->z.avail_out;
        if (r == Z_STREAM_END) { st->done = 1; return COMPRESSION_STATUS_END; }
        if (r == Z_OK || r == Z_BUF_ERROR) return COMPRESSION_STATUS_OK;
        return COMPRESSION_STATUS_ERROR;
    }
    if (s->src_size) {
        if (!bag_add(st, s->src_ptr, s->src_size)) return COMPRESSION_STATUS_ERROR;
        s->src_ptr += s->src_size;
        s->src_size = 0;
    }
    if (!(flags & COMPRESSION_STREAM_FINALIZE)) return COMPRESSION_STATUS_OK;
    if (!st->out_ready && !whole_output(st)) return COMPRESSION_STATUS_ERROR;
    n = st->outn - st->outoff;
    if (n > s->dst_size) n = s->dst_size;
    if (n) memcpy(s->dst_ptr, st->out + st->outoff, n);
    st->outoff += n;
    s->dst_ptr += n;
    s->dst_size -= n;
    if (st->outoff < st->outn) return COMPRESSION_STATUS_OK;      /* falta espaço no dst: o chamador volta */
    st->done = 1;
    return COMPRESSION_STATUS_END;
}

int compression_stream_destroy(compression_stream *s) {
    mos_st *st;
    if (!s || !s->state) return COMPRESSION_STATUS_OK;
    st = (mos_st *)s->state;
    if (st->zlib) cz_raw_end(&st->z, st->encode);
    free(st->acc);
    free(st->out);
    free(st);
    s->state = NULL;
    return COMPRESSION_STATUS_OK;
}
