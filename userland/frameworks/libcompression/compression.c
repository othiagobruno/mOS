/*
 * mOS — /usr/lib/libcompression.dylib (compression.h do macOS)
 *
 * Formatos, os mesmos que o macOS produz e lê (compression.h do SDK):
 *   COMPRESSION_ZLIB  (0x205) deflate cru, RFC 1951 (zlib 1.3.2, windowBits -15).
 *   COMPRESSION_LZ4   (0x100) LZ4 no quadro da Apple: blocos "bv41" (comprimido: tamanho decodificado e tamanho
 *                             codificado, u32 LE), "bv4-" (cru: tamanho) e o fim "bv4$". Um bloco pode referir os
 *                             64 KiB decodificados antes dele. NÃO é o quadro LZ4F do projeto lz4.
 *   COMPRESSION_LZ4_RAW (0x101) bloco LZ4 cru, só nas funções de buffer (como no macOS).
 *   COMPRESSION_LZFSE (0x801) a referência da Apple (BSD-3), blocos bvx1/bvx2/bvxn/bvx-/bvx$.
 *   COMPRESSION_LZMA  (0x306) contêiner .xz, nível 6 (liblzma 5.8.1, 0BSD).
 *   COMPRESSION_BROTLI (0xB02) fluxo Brotli, nível 2 na codificação (1.1.0, MIT).
 *   COMPRESSION_LZBITMAP (0x702), LZRAVEN, LZMESH: formato da Apple sem especificação pública; devolvem 0/erro.
 *
 * Stream (compression_stream_*): saída em pedaços do tamanho do dst que o app der; o decodificador acha o fim pelo
 * próprio fluxo e devolve COMPRESSION_STATUS_END mesmo sem FINALIZE; com FINALIZE e entrada truncada, erro.
 * ZLIB, LZMA e Brotli usam o modo incremental das bibliotecas; LZ4 vai bloco a bloco; LZFSE (sem API incremental na
 * referência) junta a entrada até o bloco de fim e então entrega a saída aos poucos.
 *
 * MOS_LIBSYSTEM: o mesmo arquivo entra no ELF do libSystem (o cz_raw_* vem de compression_z.c).
 * Teste: tools/compression_mac_test.sh (contra o libcompression do macOS) e tools/compression_host.c.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int compression_algorithm;
typedef int compression_status;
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
#define COMPRESSION_LZRAVEN   0xD05
#define COMPRESSION_LZMESH    0xE05

#define COMPRESSION_STATUS_OK    0
#define COMPRESSION_STATUS_END   1
#define COMPRESSION_STATUS_ERROR (-1)
#define COMPRESSION_STREAM_ENCODE 0
#define COMPRESSION_STREAM_DECODE 1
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
#include "lzfse.h"
#include <lzma.h>
#include <brotli/encode.h>
#include <brotli/decode.h>

#define BROTLI_Q 2                     /* "We implement Brotli level 2 encoder only" (compression.h) */
#define BROTLI_WIN 22
#define LZ4_BLOCK (1u << 16)           /* tamanho de bloco decodificado que o codificador usa */
#define LZ4_HIST 65536u                /* janela do LZ4 */

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void warn_unsupported(compression_algorithm a) {
    static int w;
    if (!w++) fprintf(stderr, "libcompression[mOS]: algoritmo 0x%x sem codec (formato sem especificação pública)\n", a);
}

size_t compression_encode_scratch_buffer_size(compression_algorithm a) {
    if (a == COMPRESSION_LZFSE) return lzfse_encode_scratch_size();
    if (a == COMPRESSION_LZ4 || a == COMPRESSION_LZ4_RAW) return (size_t)LZ4_sizeofState();
    return 0;
}

size_t compression_decode_scratch_buffer_size(compression_algorithm a) {
    if (a == COMPRESSION_LZFSE) return lzfse_decode_scratch_size();
    return 0;
}

/* ---------------------------------------------------------------- LZ4 no quadro da Apple */
#define BV41 0x31347662u   /* "bv41" */
#define BV4U 0x2d347662u   /* "bv4-" */
#define BV4E 0x24347662u   /* "bv4$" */

/* um bloco: comprimido se ficar menor, senão cru. Devolve os bytes gravados em dst ou 0 se não couber. */
static size_t lz4b_put_block(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    if (dn >= 12 + 1) {
        int cap = (int)((dn - 12) > 0x7fffffff ? 0x7fffffff : dn - 12);
        int k = LZ4_compress_default((const char *)src, (char *)dst + 12, (int)sn, cap);
        if (k > 0 && (size_t)k + 12 < sn + 8) {
            wr32(dst, BV41); wr32(dst + 4, (uint32_t)sn); wr32(dst + 8, (uint32_t)k);
            return (size_t)k + 12;
        }
    }
    if (dn < sn + 8) return 0;
    wr32(dst, BV4U); wr32(dst + 4, (uint32_t)sn);
    memcpy(dst + 8, src, sn);
    return sn + 8;
}

static size_t lz4b_encode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    size_t o = 0;
    for (size_t i = 0; i < sn; i += LZ4_BLOCK) {
        size_t n = sn - i < LZ4_BLOCK ? sn - i : LZ4_BLOCK;
        size_t k = lz4b_put_block(dst + o, dn - o, src + i, n);
        if (!k) return 0;
        o += k;
    }
    if (dn - o < 4) return 0;
    wr32(dst + o, BV4E);
    return o + 4;
}

/* decodifica um bloco "bv41" (payload p, cs bytes) para out com o histórico dict[dn]; -1 = erro */
static long lz4b_block(uint8_t *out, uint32_t raw, const uint8_t *p, uint32_t cs, const uint8_t *dict, size_t dn) {
    if (raw > 0x7fffffffu || cs > 0x7fffffffu) return -1;
    int k = LZ4_decompress_safe_usingDict((const char *)p, (char *)out, (int)cs, (int)raw, (const char *)dict, (int)dn);
    return k == (int)raw ? (long)k : -1;
}

static size_t lz4b_decode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    size_t i = 0, o = 0;
    while (i + 4 <= sn) {
        uint32_t m = rd32(src + i);
        if (m == BV4E) return o;
        if (m == BV4U) {
            if (i + 8 > sn) return 0;
            uint32_t n = rd32(src + i + 4);
            if (i + 8 + n > sn) return 0;
            size_t c = n < dn - o ? n : dn - o;
            memcpy(dst + o, src + i + 8, c);
            o += c; i += 8 + (size_t)n;
            if (o == dn) return o;
        } else if (m == BV41) {
            if (i + 12 > sn) return 0;
            uint32_t raw = rd32(src + i + 4), cs = rd32(src + i + 8);
            if (i + 12 + cs > sn) return 0;
            size_t h = o < LZ4_HIST ? o : LZ4_HIST;
            if (raw <= dn - o) {
                if (lz4b_block(dst + o, raw, src + i + 12, cs, dst + o - h, h) < 0) return 0;
                o += raw;
            } else {                               /* não cabe: decodifica à parte e entrega o começo */
                uint8_t *t = (uint8_t *)malloc(raw ? raw : 1);
                if (!t) return 0;
                if (lz4b_block(t, raw, src + i + 12, cs, dst + o - h, h) < 0) { free(t); return 0; }
                memcpy(dst + o, t, dn - o);
                free(t);
                return dn;
            }
            i += 12 + (size_t)cs;
            if (o == dn) return o;
        } else return 0;
    }
    return 0;                                      /* sem o bloco de fim */
}

/* ---------------------------------------------------------------- LZFSE: fim do fluxo */
/* tamanho do bloco que começa em p (n bytes disponíveis); 0 = falta entrada; (size_t)-1 = inválido; 4 no "bvx$" */
static size_t lzfse_block_size(const uint8_t *p, size_t n) {
    if (n < 4) return 0;
    uint32_t m = rd32(p);
    if (m == 0x24787662u) return 4;                                   /* bvx$ */
    if (m == 0x2d787662u) { if (n < 8) return 0; return 8 + (size_t)rd32(p + 4); }              /* bvx- */
    if (m == 0x6e787662u) { if (n < 12) return 0; return 12 + (size_t)rd32(p + 8); }            /* bvxn */
    if (m == 0x31787662u) {                                           /* bvx1: cabeçalho fixo de 772 bytes */
        if (n < 28) return 0;
        return 772 + (size_t)rd32(p + 20) + (size_t)rd32(p + 24);
    }
    if (m == 0x32787662u) {                                           /* bvx2: campos empacotados */
        if (n < 32) return 0;
        uint64_t f0 = 0, f1 = 0, f2 = 0;
        for (int b = 7; b >= 0; b--) { f0 = f0 << 8 | p[8 + b]; f1 = f1 << 8 | p[16 + b]; f2 = f2 << 8 | p[24 + b]; }
        size_t lit = (size_t)((f0 >> 20) & 0xfffff), lmd = (size_t)((f1 >> 40) & 0xfffff), hs = (size_t)(f2 & 0xffffffffu);
        if (hs < 32) return (size_t)-1;
        return hs + lit + lmd;
    }
    return (size_t)-1;
}
/* fim do fluxo LZFSE em src: devolve o tamanho até o "bvx$" inclusive (e em *raw a soma dos n_raw_bytes); 0 se ainda
 * não chegou; -1 se inválido */
static size_t lzfse_stream_len(const uint8_t *src, size_t sn, size_t *raw) {
    size_t i = 0;
    *raw = 0;
    while (i < sn) {
        size_t k = lzfse_block_size(src + i, sn - i);
        if (k == (size_t)-1) return (size_t)-1;
        if (!k || i + k > sn) return 0;
        if (k == 4) return i + 4;
        *raw += rd32(src + i + 4);
        i += k;
    }
    return 0;
}

/* ---------------------------------------------------------------- buffers */
static size_t xz_encode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    size_t pos = 0;
    lzma_ret r = lzma_easy_buffer_encode(6, LZMA_CHECK_CRC64, NULL, src, sn, dst, &pos, dn);
    return r == LZMA_OK ? pos : 0;
}

static size_t xz_decode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    uint64_t mem = UINT64_MAX;
    size_t in_pos = 0, out_pos = 0;
    lzma_ret r = lzma_stream_buffer_decode(&mem, 0, NULL, src, &in_pos, sn, dst, &out_pos, dn);
    return r == LZMA_OK ? out_pos : 0;                               /* dst pequeno: 0, como o macOS */
}

static size_t brotli_encode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    size_t n = dn;
    if (!BrotliEncoderCompress(BROTLI_Q, BROTLI_WIN, BROTLI_MODE_GENERIC, sn, src, &n, dst)) return 0;
    return n;
}

static size_t brotli_decode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    BrotliDecoderState *d = BrotliDecoderCreateInstance(NULL, NULL, NULL);
    if (!d) return 0;
    size_t ai = sn, ao = dn;
    const uint8_t *ni = src;
    uint8_t *no = dst;
    BrotliDecoderResult r = BrotliDecoderDecompressStream(d, &ai, &ni, &ao, &no, NULL);
    BrotliDecoderDestroyInstance(d);
    return r == BROTLI_DECODER_RESULT_SUCCESS ? dn - ao : 0;         /* dst pequeno: 0, como o macOS */
}

static size_t zlib_decode(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    z_stream z;
    if (!cz_raw_begin(&z, 0)) return 0;
    size_t total = 0;
    int r = Z_OK;
    while (r == Z_OK) {
        if (!z.avail_in && sn) { unsigned c = sn > 0x40000000u ? 0x40000000u : (unsigned)sn; z.next_in = (unsigned char *)src; z.avail_in = c; src += c; sn -= c; }
        if (!z.avail_out) {
            if (total == dn) break;
            unsigned c = dn - total > 0x40000000u ? 0x40000000u : (unsigned)(dn - total);
            z.next_out = dst + total; z.avail_out = c;
        }
        unsigned before = z.avail_out;
        r = inflate(&z, Z_NO_FLUSH);
        total += before - z.avail_out;
        if (r == Z_BUF_ERROR && !z.avail_in && !sn) break;              /* entrada acabou antes do fim */
        if (r == Z_BUF_ERROR && z.avail_out) break;
        if (r == Z_BUF_ERROR) r = Z_OK;
    }
    cz_raw_end(&z, 0);
    if (r == Z_STREAM_END || total == dn) return total;
    return 0;
}

size_t compression_encode_buffer(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn,
                                 void *scratch, compression_algorithm a) {
    if (!dst || !dn || (sn && !src)) return 0;
    if (a == COMPRESSION_ZLIB) return cz_raw_buffer(dst, dn, src, sn, 1);
    if (a == COMPRESSION_LZ4) return lz4b_encode(dst, dn, src, sn);
    if (a == COMPRESSION_LZ4_RAW) {
        if (sn > 0x7fffffff) return 0;
        int n = LZ4_compress_default((const char *)src, (char *)dst, (int)sn, dn > 0x7fffffff ? 0x7fffffff : (int)dn);
        return n > 0 ? (size_t)n : 0;
    }
    if (a == COMPRESSION_LZFSE) return lzfse_encode_buffer(dst, dn, src, sn, scratch);
    if (a == COMPRESSION_LZMA) return xz_encode(dst, dn, src, sn);
    if (a == COMPRESSION_BROTLI) return brotli_encode(dst, dn, src, sn);
    warn_unsupported(a);
    return 0;
}

size_t compression_decode_buffer(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn,
                                 void *scratch, compression_algorithm a) {
    if (!dst || !dn || (sn && !src)) return 0;
    if (a == COMPRESSION_ZLIB) return zlib_decode(dst, dn, src, sn);
    if (a == COMPRESSION_LZ4) return lz4b_decode(dst, dn, src, sn);
    if (a == COMPRESSION_LZ4_RAW) {
        if (sn > 0x7fffffff) return 0;
        int n = LZ4_decompress_safe_partial((const char *)src, (char *)dst, (int)sn, dn > 0x7fffffff ? 0x7fffffff : (int)dn,
                                            dn > 0x7fffffff ? 0x7fffffff : (int)dn);
        return n >= 0 ? (size_t)n : 0;
    }
    if (a == COMPRESSION_LZFSE) return lzfse_decode_buffer(dst, dn, src, sn, scratch);
    if (a == COMPRESSION_LZMA) return xz_decode(dst, dn, src, sn);
    if (a == COMPRESSION_BROTLI) return brotli_decode(dst, dn, src, sn);
    warn_unsupported(a);
    return 0;
}

/* ---------------------------------------------------------------- stream */
typedef struct {
    int algo, encode, done, err;
    z_stream z;                                    /* ZLIB */
    lzma_stream x;                                 /* LZMA */
    BrotliEncoderState *be;                        /* BROTLI */
    BrotliDecoderState *bd;
    uint8_t *in; size_t inn, incap;                /* LZ4/LZFSE: entrada guardada */
    uint8_t *out; size_t outn, outpos, outcap;     /* saída pronta esperando espaço no dst */
    uint8_t *hist; size_t histn;                   /* LZ4: últimos 64 KiB decodificados */
    int fin;                                       /* LZ4/LZFSE: fim gravado (codificação) ou visto (decodificação) */
} mos_st;

static int grow(uint8_t **b, size_t *cap, size_t need) {
    if (need <= *cap) return 1;
    size_t c = *cap ? *cap : 4096;
    while (c < need) { if (c > ((size_t)-1) / 2) return 0; c *= 2; }
    uint8_t *g = (uint8_t *)realloc(*b, c);
    if (!g) return 0;
    *b = g; *cap = c;
    return 1;
}

static void drain(mos_st *st, compression_stream *s) {
    size_t k = st->outn - st->outpos;
    if (k > s->dst_size) k = s->dst_size;
    if (k) { memcpy(s->dst_ptr, st->out + st->outpos, k); s->dst_ptr += k; s->dst_size -= k; st->outpos += k; }
    if (st->outpos == st->outn) st->outpos = st->outn = 0;
}

static void take_input(mos_st *st, compression_stream *s, size_t max) {
    size_t k = s->src_size < max ? s->src_size : max;
    if (!k) return;
    if (!grow(&st->in, &st->incap, st->inn + k)) { st->err = 1; return; }
    memcpy(st->in + st->inn, s->src_ptr, k);
    st->inn += k; s->src_ptr += k; s->src_size -= k;
}

static void consume_in(mos_st *st, size_t k) {
    memmove(st->in, st->in + k, st->inn - k);
    st->inn -= k;
}

static int hist_add(mos_st *st, const uint8_t *p, size_t n) {
    if (!st->hist) { st->hist = (uint8_t *)malloc(LZ4_HIST); if (!st->hist) return 0; }
    if (n >= LZ4_HIST) { memcpy(st->hist, p + n - LZ4_HIST, LZ4_HIST); st->histn = LZ4_HIST; return 1; }
    if (st->histn + n > LZ4_HIST) {
        size_t drop = st->histn + n - LZ4_HIST;
        memmove(st->hist, st->hist + drop, st->histn - drop);
        st->histn -= drop;
    }
    memcpy(st->hist + st->histn, p, n);
    st->histn += n;
    return 1;
}

int compression_stream_init(compression_stream *s, int op, int algo) {
    mos_st *st;
    if (!s || (op != COMPRESSION_STREAM_ENCODE && op != COMPRESSION_STREAM_DECODE)) return COMPRESSION_STATUS_ERROR;
    if (algo != COMPRESSION_ZLIB && algo != COMPRESSION_LZ4 && algo != COMPRESSION_LZFSE && algo != COMPRESSION_LZMA &&
        algo != COMPRESSION_BROTLI)
        return COMPRESSION_STATUS_ERROR;           /* LZ4_RAW, LZBITMAP...: só buffer, como no macOS */
    st = (mos_st *)calloc(1, sizeof *st);
    if (!st) return COMPRESSION_STATUS_ERROR;
    st->algo = algo;
    st->encode = op == COMPRESSION_STREAM_ENCODE;
    int ok = 1;
    if (algo == COMPRESSION_ZLIB) ok = cz_raw_begin(&st->z, st->encode);
    else if (algo == COMPRESSION_LZMA) {
        lzma_stream init = LZMA_STREAM_INIT;
        st->x = init;
        ok = (st->encode ? lzma_easy_encoder(&st->x, 6, LZMA_CHECK_CRC64) : lzma_stream_decoder(&st->x, UINT64_MAX, 0)) == LZMA_OK;
    } else if (algo == COMPRESSION_BROTLI) {
        if (st->encode) {
            st->be = BrotliEncoderCreateInstance(NULL, NULL, NULL);
            ok = st->be && BrotliEncoderSetParameter(st->be, BROTLI_PARAM_QUALITY, BROTLI_Q) &&
                 BrotliEncoderSetParameter(st->be, BROTLI_PARAM_LGWIN, BROTLI_WIN);
        } else {
            st->bd = BrotliDecoderCreateInstance(NULL, NULL, NULL);
            ok = st->bd != NULL;
        }
    }
    if (!ok) {
        if (st->be) BrotliEncoderDestroyInstance(st->be);
        if (st->bd) BrotliDecoderDestroyInstance(st->bd);
        free(st);
        s->state = NULL;
        return COMPRESSION_STATUS_ERROR;
    }
    s->state = st;
    return COMPRESSION_STATUS_OK;
}

static int st_zlib(mos_st *st, compression_stream *s, int fin) {
    for (;;) {
        unsigned ai = s->src_size > 0x40000000u ? 0x40000000u : (unsigned)s->src_size;
        unsigned ao = s->dst_size > 0x40000000u ? 0x40000000u : (unsigned)s->dst_size;
        int last = fin && ai == s->src_size;
        st->z.next_in = (unsigned char *)s->src_ptr; st->z.avail_in = ai;
        st->z.next_out = s->dst_ptr; st->z.avail_out = ao;
        int r = st->encode ? deflate(&st->z, last ? Z_FINISH : Z_NO_FLUSH) : inflate(&st->z, Z_NO_FLUSH);
        size_t ui = ai - st->z.avail_in, uo = ao - st->z.avail_out;
        s->src_ptr += ui; s->src_size -= ui; s->dst_ptr += uo; s->dst_size -= uo;
        if (r == Z_STREAM_END) { st->done = 1; return COMPRESSION_STATUS_END; }
        if (r != Z_OK && r != Z_BUF_ERROR) return COMPRESSION_STATUS_ERROR;
        if (!s->dst_size) return COMPRESSION_STATUS_OK;
        if (!s->src_size) {
            if (!st->encode && fin) return COMPRESSION_STATUS_ERROR;     /* FINALIZE sem o fim do deflate */
            if (st->encode && fin && (ui || uo)) continue;              /* Z_FINISH ainda tem saída */
            return COMPRESSION_STATUS_OK;
        }
        if (!ui && !uo) return COMPRESSION_STATUS_ERROR;
    }
}

static int st_lzma(mos_st *st, compression_stream *s, int fin) {
    st->x.next_in = s->src_ptr; st->x.avail_in = s->src_size;
    st->x.next_out = s->dst_ptr; st->x.avail_out = s->dst_size;
    lzma_ret r = lzma_code(&st->x, fin ? LZMA_FINISH : LZMA_RUN);
    size_t ui = s->src_size - st->x.avail_in, uo = s->dst_size - st->x.avail_out;
    s->src_ptr += ui; s->src_size -= ui; s->dst_ptr += uo; s->dst_size -= uo;
    if (r == LZMA_STREAM_END) { st->done = 1; return COMPRESSION_STATUS_END; }
    if (r == LZMA_OK) return COMPRESSION_STATUS_OK;
    if (r == LZMA_BUF_ERROR) return (fin && !st->encode && s->dst_size) ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
    return COMPRESSION_STATUS_ERROR;
}

static int st_brotli(mos_st *st, compression_stream *s, int fin) {
    size_t ai = s->src_size, ao = s->dst_size;
    const uint8_t *ni = s->src_ptr;
    uint8_t *no = s->dst_ptr;
    int ret;
    if (st->encode) {
        if (!BrotliEncoderCompressStream(st->be, fin ? BROTLI_OPERATION_FINISH : BROTLI_OPERATION_PROCESS, &ai, &ni, &ao, &no, NULL))
            ret = COMPRESSION_STATUS_ERROR;
        else if (fin && BrotliEncoderIsFinished(st->be) && !BrotliEncoderHasMoreOutput(st->be)) { st->done = 1; ret = COMPRESSION_STATUS_END; }
        else ret = COMPRESSION_STATUS_OK;
    } else {
        BrotliDecoderResult r = BrotliDecoderDecompressStream(st->bd, &ai, &ni, &ao, &no, NULL);
        if (r == BROTLI_DECODER_RESULT_SUCCESS) { st->done = 1; ret = COMPRESSION_STATUS_END; }
        else if (r == BROTLI_DECODER_RESULT_NEEDS_MORE_OUTPUT) ret = COMPRESSION_STATUS_OK;
        else if (r == BROTLI_DECODER_RESULT_NEEDS_MORE_INPUT) ret = fin ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
        else ret = COMPRESSION_STATUS_ERROR;
    }
    s->src_ptr = ni; s->src_size = ai; s->dst_ptr = no; s->dst_size = ao;
    return ret;
}

/* LZ4 codificando: um bloco por 64 KiB de entrada; o fim quando FINALIZE */
static int st_lz4_enc(mos_st *st, compression_stream *s, int fin) {
    for (;;) {
        drain(st, s);
        if (st->outn) return COMPRESSION_STATUS_OK;                     /* dst cheio */
        if (st->fin) { st->done = 1; return COMPRESSION_STATUS_END; }
        take_input(st, s, LZ4_BLOCK - st->inn);
        if (st->err) return COMPRESSION_STATUS_ERROR;
        if (st->inn == LZ4_BLOCK || (fin && !s->src_size && st->inn)) {
            if (!grow(&st->out, &st->outcap, st->inn + 16)) return COMPRESSION_STATUS_ERROR;
            st->outn = lz4b_put_block(st->out, st->outcap, st->in, st->inn);
            st->outpos = 0;
            st->inn = 0;
            if (!st->outn) return COMPRESSION_STATUS_ERROR;
            continue;
        }
        if (fin && !s->src_size) {
            if (!grow(&st->out, &st->outcap, 4)) return COMPRESSION_STATUS_ERROR;
            wr32(st->out, BV4E); st->outn = 4; st->outpos = 0; st->fin = 1;
            continue;
        }
        return COMPRESSION_STATUS_OK;                                   /* esperando mais entrada */
    }
}

/* LZ4 decodificando: bloco a bloco, com o histórico de 64 KiB */
static int st_lz4_dec(mos_st *st, compression_stream *s, int fin) {
    for (;;) {
        drain(st, s);
        if (st->outn) return COMPRESSION_STATUS_OK;
        if (st->fin) { st->done = 1; return COMPRESSION_STATUS_END; }
        /* quanto falta para completar o bloco atual */
        size_t need = 4;
        if (st->inn >= 4) {
            uint32_t m = rd32(st->in);
            if (m == BV4E) { st->fin = 1; consume_in(st, 4); continue; }
            if (m == BV4U) need = st->inn >= 8 ? 8 + (size_t)rd32(st->in + 4) : 8;
            else if (m == BV41) need = st->inn >= 12 ? 12 + (size_t)rd32(st->in + 8) : 12;
            else return COMPRESSION_STATUS_ERROR;
        }
        if (st->inn < need) {
            if (!s->src_size) return fin ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
            take_input(st, s, need - st->inn);
            if (st->err) return COMPRESSION_STATUS_ERROR;
            continue;
        }
        uint32_t m = rd32(st->in);
        if (m == BV4U) {
            uint32_t n = rd32(st->in + 4);
            if (!grow(&st->out, &st->outcap, n ? n : 1)) return COMPRESSION_STATUS_ERROR;
            memcpy(st->out, st->in + 8, n);
            st->outn = n;
        } else {
            uint32_t raw = rd32(st->in + 4), cs = rd32(st->in + 8);
            if (!grow(&st->out, &st->outcap, raw ? raw : 1)) return COMPRESSION_STATUS_ERROR;
            if (lz4b_block(st->out, raw, st->in + 12, cs, st->hist, st->histn) < 0) return COMPRESSION_STATUS_ERROR;
            st->outn = raw;
        }
        st->outpos = 0;
        if (!hist_add(st, st->out, st->outn)) return COMPRESSION_STATUS_ERROR;
        consume_in(st, need);
    }
}

/* LZFSE: junta a entrada; codifica no FINALIZE; decodifica quando o "bvx$" chegou */
static int st_lzfse(mos_st *st, compression_stream *s, int fin) {
    for (;;) {
        drain(st, s);
        if (st->outn) return COMPRESSION_STATUS_OK;
        if (st->fin) { st->done = 1; return COMPRESSION_STATUS_END; }
        if (st->encode) {
            take_input(st, s, s->src_size);
            if (st->err) return COMPRESSION_STATUS_ERROR;
            if (!fin) return COMPRESSION_STATUS_OK;
            size_t cap = st->inn + st->inn / 8 + 4096;
            for (;;) {
                if (!grow(&st->out, &st->outcap, cap)) return COMPRESSION_STATUS_ERROR;
                size_t k = lzfse_encode_buffer(st->out, cap, st->in ? st->in : (const uint8_t *)"", st->inn, NULL);
                if (k) { st->outn = k; break; }
                if (cap > st->inn * 2 + (1u << 20)) return COMPRESSION_STATUS_ERROR;
                cap *= 2;
            }
        } else {
            size_t raw = 0, len = lzfse_stream_len(st->in, st->inn, &raw);
            while (!len && s->src_size) {                               /* um pedaço por vez até o fim aparecer */
                take_input(st, s, s->src_size < 65536 ? s->src_size : 65536);
                if (st->err) return COMPRESSION_STATUS_ERROR;
                len = lzfse_stream_len(st->in, st->inn, &raw);
            }
            if (len == (size_t)-1) return COMPRESSION_STATUS_ERROR;
            if (!len) return fin ? COMPRESSION_STATUS_ERROR : COMPRESSION_STATUS_OK;
            if (!grow(&st->out, &st->outcap, raw + 1)) return COMPRESSION_STATUS_ERROR;
            if (lzfse_decode_buffer(st->out, raw + 1, st->in, len, NULL) != raw) return COMPRESSION_STATUS_ERROR;
            st->outn = raw;
            consume_in(st, len);
        }
        st->outpos = 0;
        st->fin = 1;
    }
}

int compression_stream_process(compression_stream *s, int flags) {
    mos_st *st;
    if (!s || !s->state) return COMPRESSION_STATUS_ERROR;
    st = (mos_st *)s->state;
    if (st->done) return COMPRESSION_STATUS_END;
    if ((s->src_size && !s->src_ptr) || (s->dst_size && !s->dst_ptr)) return COMPRESSION_STATUS_ERROR;
    int fin = (flags & COMPRESSION_STREAM_FINALIZE) != 0;
    switch (st->algo) {
    case COMPRESSION_ZLIB: return st_zlib(st, s, fin);
    case COMPRESSION_LZMA: return st_lzma(st, s, fin);
    case COMPRESSION_BROTLI: return st_brotli(st, s, fin);
    case COMPRESSION_LZ4: return st->encode ? st_lz4_enc(st, s, fin) : st_lz4_dec(st, s, fin);
    case COMPRESSION_LZFSE: return st_lzfse(st, s, fin);
    }
    return COMPRESSION_STATUS_ERROR;
}

int compression_stream_destroy(compression_stream *s) {
    mos_st *st;
    if (!s || !s->state) return COMPRESSION_STATUS_OK;
    st = (mos_st *)s->state;
    if (st->algo == COMPRESSION_ZLIB) cz_raw_end(&st->z, st->encode);
    if (st->algo == COMPRESSION_LZMA) lzma_end(&st->x);
    if (st->be) BrotliEncoderDestroyInstance(st->be);
    if (st->bd) BrotliDecoderDestroyInstance(st->bd);
    free(st->in);
    free(st->out);
    free(st->hist);
    free(st);
    s->state = NULL;
    return COMPRESSION_STATUS_OK;
}
