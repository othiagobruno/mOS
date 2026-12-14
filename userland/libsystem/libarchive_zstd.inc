/*
 * mOS — filtro zstd do libarchive (RFC 8878), sem a libzstd. Incluído por libarchive_mos.c depois de
 * libarchive_filtros.inc.
 *
 * Leitura: quadros zstd (vários seguidos) e quadros puláveis; blocos crus, RLE e comprimidos; literais crus, RLE,
 * Huffman (1 ou 4 fluxos, árvore direta ou em FSE, "treeless" reaproveitando a anterior); sequências com as tabelas
 * predefinidas, RLE, FSE descritas no bloco ou repetidas; offsets repetidos; XXH64 do conteúdo conferido.
 * Sem dicionário (um quadro com Dictionary_ID dá erro) e janela de no máximo 128 MiB (o limite padrão da libzstd).
 *
 * Escrita: quadros com blocos comprimidos por um LZ77 com tabela de hash; os literais vão crus e as sequências
 * usam as tabelas FSE predefinidas do formato (modo 0), então não há tabela para descrever. Blocos em que isso não
 * ganha nada vão crus ou RLE. Termina com o XXH64. O resultado comprime menos que o zstd -3, mas é zstd válido.
 */

/* ------------------------------------------------------------------ XXH64 (o checksum de conteúdo do zstd) */
#define XP1 11400714785074694791ULL
#define XP2 14029467366897019727ULL
#define XP3 1609587929392839161ULL
#define XP4 9650029242287828579ULL
#define XP5 2870177450012600261ULL
typedef struct { u64 v[4], total; u8 mem[32]; u32 mn; } xxh64_t;
static u64 xrotl(u64 x, int r) { return x << r | x >> (64 - r); }
static u64 xrd64(const u8 *p) { u64 v = 0; for (int k = 7; k >= 0; k--) v = v << 8 | p[k]; return v; }
static u32 xrd32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static u64 xround(u64 acc, u64 in) { acc += in * XP2; acc = xrotl(acc, 31); return acc * XP1; }
static u64 xmerge(u64 acc, u64 v) { acc ^= xround(0, v); return acc * XP1 + XP4; }
static void xxh64_init(xxh64_t *s) { memset(s, 0, sizeof *s); s->v[0] = XP1 + XP2; s->v[1] = XP2; s->v[2] = 0; s->v[3] = 0 - XP1; }
static void xxh64_update(xxh64_t *s, const u8 *p, size_t n) {
    s->total += n;
    if (s->mn + n < 32) { memcpy(s->mem + s->mn, p, n); s->mn += (u32)n; return; }
    if (s->mn) {
        size_t k = 32 - s->mn;
        memcpy(s->mem + s->mn, p, k); p += k; n -= k;
        for (int j = 0; j < 4; j++) s->v[j] = xround(s->v[j], xrd64(s->mem + 8 * j));
        s->mn = 0;
    }
    while (n >= 32) { for (int j = 0; j < 4; j++) s->v[j] = xround(s->v[j], xrd64(p + 8 * j)); p += 32; n -= 32; }
    memcpy(s->mem, p, n); s->mn = (u32)n;
}
static u64 xxh64_digest(const xxh64_t *s) {
    u64 h;
    if (s->total >= 32) {
        h = xrotl(s->v[0], 1) + xrotl(s->v[1], 7) + xrotl(s->v[2], 12) + xrotl(s->v[3], 18);
        for (int j = 0; j < 4; j++) h = xmerge(h, s->v[j]);
    } else h = s->v[2] + XP5;
    h += s->total;
    const u8 *p = s->mem; u32 n = s->mn;
    while (n >= 8) { h ^= xround(0, xrd64(p)); h = xrotl(h, 27) * XP1 + XP4; p += 8; n -= 8; }
    if (n >= 4) { h ^= (u64)xrd32(p) * XP1; h = xrotl(h, 23) * XP2 + XP3; p += 4; n -= 4; }
    while (n--) { h ^= (u64)*p++ * XP5; h = xrotl(h, 11) * XP1; }
    h ^= h >> 33; h *= XP2; h ^= h >> 29; h *= XP3; h ^= h >> 32;
    return h;
}

/* ------------------------------------------------------------------ bits */
static int zhsb(u32 v) { int r = -1; while (v) { r++; v >>= 1; } return r; }
/* n bits (n <= 56) a partir do bit off, LSB primeiro */
static u64 zget(const u8 *s, size_t len, i64 off, int n) {
    if (n <= 0) return 0;
    size_t b = (size_t)(off >> 3);
    int sh = (int)(off & 7), need = (sh + n + 7) >> 3;
    u64 v = 0;
    for (int k = 0; k < need; k++) if (b + (size_t)k < len) v |= (u64)s[b + (size_t)k] << (8 * k);
    return (v >> sh) & (((u64)1 << n) - 1);
}
/* fluxo de trás para a frente: lê n bits acabando em *off (bits antes do começo valem zero) */
static u64 zback(const u8 *s, size_t len, i64 *off, int n) {
    if (!n) return 0;
    *off -= n;
    i64 o = *off; int k = n;
    if (o < 0) { k += (int)o; o = 0; }
    u64 v = k > 0 ? zget(s, len, o, k) : 0;
    if (*off < 0) v = -*off >= 64 ? 0 : v << -*off;
    return v;
}
static int zback_init(const u8 *s, size_t len, i64 *off) {
    if (!len || !s[len - 1]) return -1;
    *off = (i64)len * 8 - 8 + zhsb(s[len - 1]);
    return 0;
}

/* ------------------------------------------------------------------ FSE */
typedef struct { u8 sym[512]; u8 nb[512]; u16 base[512]; int al; } zfse;

static int zfse_build(zfse *t, const i16 *f, int ns, int al) {
    u32 size = 1u << al, high = size, step = (size >> 1) + (size >> 3) + 3, mask = size - 1, pos = 0;
    u16 desc[256];
    if (al > 9 || ns > 256) return -1;
    t->al = al;
    for (int s = 0; s < ns; s++) if (f[s] == -1) { t->sym[--high] = (u8)s; desc[s] = 1; }
    for (int s = 0; s < ns; s++) {
        if (f[s] <= 0) continue;
        desc[s] = (u16)f[s];
        for (int k = 0; k < f[s]; k++) {
            t->sym[pos] = (u8)s;
            do pos = (pos + step) & mask; while (pos >= high);
        }
    }
    if (pos) return -1;
    for (u32 k = 0; k < size; k++) {
        u16 nd = desc[t->sym[k]]++;
        t->nb[k] = (u8)(al - zhsb(nd));
        t->base[k] = (u16)(((u32)nd << t->nb[k]) - size);
    }
    return 0;
}
static void zfse_rle(zfse *t, u8 sym) { t->al = 0; t->sym[0] = sym; t->nb[0] = 0; t->base[0] = 0; }
/* descrição da tabela (contagens normalizadas), lida para a frente; devolve os bytes usados */
static long zfse_read(zfse *t, const u8 *s, size_t len, int maxal, int maxsym) {
    i64 bp = 0, lim = (i64)len * 8;
    if (len < 1) return -1;
    int al = (int)zget(s, len, 0, 4) + 5;
    bp = 4;
    if (al > maxal) return -1;
    i32 rem = 1 << al;
    i16 f[256];
    int sym = 0;
    while (rem > 0 && sym <= maxsym) {
        int bits = zhsb((u32)rem + 1) + 1;
        u32 val = (u32)zget(s, len, bp, bits);
        u32 low = (1u << (bits - 1)) - 1, thr = (1u << bits) - 1 - ((u32)rem + 1);
        if ((val & low) < thr) { val &= low; bp += bits - 1; }
        else { if (val > low) val -= thr; bp += bits; }
        int pr = (int)val - 1;
        rem -= pr < 0 ? -pr : pr;
        f[sym++] = (i16)pr;
        if (!pr) {
            for (;;) {
                int rep = (int)zget(s, len, bp, 2); bp += 2;
                for (int k = 0; k < rep && sym <= maxsym; k++) f[sym++] = 0;
                if (rep != 3) break;
            }
        }
        if (bp > lim) return -1;
    }
    if (rem || sym > maxsym + 1) return -1;
    if (zfse_build(t, f, sym, al)) return -1;
    return (long)((bp + 7) >> 3);
}

/* tabelas predefinidas das sequências */
static const i16 ZLL_DEF[36] = {4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1, -1, -1, -1, -1};
static const i16 ZML_DEF[53] = {1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
                                1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1};
static const i16 ZOF_DEF[29] = {1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1};
static const u32 ZLL_BASE[36] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 20, 22, 24, 28, 32, 40, 48, 64, 128, 256, 512,
                                 1024, 2048, 4096, 8192, 16384, 32768, 65536};
static const u8 ZLL_BITS[36] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const u32 ZML_BASE[53] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
                                 32, 33, 34, 35, 37, 39, 41, 43, 47, 51, 59, 67, 83, 99, 131, 259, 515, 1027, 2051, 4099, 8195, 16387,
                                 32771, 65539};
static const u8 ZML_BITS[53] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

/* ------------------------------------------------------------------ Huffman dos literais */
typedef struct { u8 sym[2048]; u8 nb[2048]; int maxb, ok; } zhuf;

static long zhuf_read(zhuf *h, const u8 *s, size_t len) {
    u8 w[256];
    int nw = 0;
    long used;
    if (len < 1) return -1;
    u32 hb = s[0];
    if (hb >= 128) {
        nw = (int)hb - 127;
        used = 1 + (nw + 1) / 2;
        if ((size_t)used > len) return -1;
        for (int k = 0; k < nw; k++) w[k] = (u8)(k & 1 ? s[1 + k / 2] & 15 : s[1 + k / 2] >> 4);
    } else {
        used = 1 + (long)hb;
        if ((size_t)used > len || !hb) return -1;
        zfse t;
        long th = zfse_read(&t, s + 1, hb, 6, 255);
        if (th < 0 || (u32)th >= hb) return -1;
        const u8 *bs = s + 1 + th;
        size_t bl = hb - (size_t)th;
        i64 off;
        if (zback_init(bs, bl, &off)) return -1;
        u32 s1 = (u32)zback(bs, bl, &off, t.al), s2 = (u32)zback(bs, bl, &off, t.al);
        for (;;) {
            if (nw >= 255) return -1;
            w[nw++] = t.sym[s1]; s1 = t.base[s1] + (u32)zback(bs, bl, &off, t.nb[s1]);
            if (off < 0) { w[nw++] = t.sym[s2]; break; }
            if (nw >= 255) return -1;
            w[nw++] = t.sym[s2]; s2 = t.base[s2] + (u32)zback(bs, bl, &off, t.nb[s2]);
            if (off < 0) { if (nw >= 255) return -1; w[nw++] = t.sym[s1]; break; }
        }
    }
    u32 sum = 0;
    for (int k = 0; k < nw; k++) { if (w[k] > 11) return -1; if (w[k]) sum += 1u << (w[k] - 1); }
    if (!sum) return -1;
    int maxb = zhsb(sum) + 1;
    u32 left = (1u << maxb) - sum;
    if (left & (left - 1)) return -1;
    w[nw++] = (u8)(zhsb(left) + 1);
    if (maxb > 11) return -1;
    u8 bits[256];
    u16 cnt[13] = {0}, idx[13];
    for (int k = 0; k < nw; k++) { bits[k] = w[k] ? (u8)(maxb + 1 - w[k]) : 0; cnt[bits[k]]++; }
    idx[maxb] = 0;
    for (int b = maxb; b >= 1; b--) {
        idx[b - 1] = (u16)(idx[b] + cnt[b] * (1u << (maxb - b)));
        if (idx[b - 1] > (1u << maxb)) return -1;
        memset(h->nb + idx[b], b, idx[b - 1] - idx[b]);
    }
    for (int k = 0; k < nw; k++) {
        if (!bits[k]) continue;
        u32 len2 = 1u << (maxb - bits[k]);
        memset(h->sym + idx[bits[k]], k, len2);
        idx[bits[k]] = (u16)(idx[bits[k]] + len2);
    }
    h->maxb = maxb; h->ok = 1;
    return used;
}
static int zhuf_stream(const zhuf *h, const u8 *s, size_t len, u8 *out, size_t n) {
    i64 off;
    if (zback_init(s, len, &off)) return -1;
    u32 mask = (1u << h->maxb) - 1;
    u32 st = (u32)zback(s, len, &off, h->maxb);
    for (size_t k = 0; k < n; k++) {
        u8 b = h->nb[st];
        out[k] = h->sym[st];
        st = ((st << b) + (u32)zback(s, len, &off, b)) & mask;
    }
    return off == -(i64)h->maxb ? 0 : -1;
}

/* ------------------------------------------------------------------ leitura */
#define ZBLK 131072
typedef struct {
    int st, last, ck;
    u64 wsize, fcs; int has_fcs;
    u8 *win; size_t wcap, wpos, opos;
    u64 fdone;
    u32 rep[3];
    zfse ll, of, ml; int ll_ok, of_ok, ml_ok;
    zhuf huf;
    xxh64_t xh;
    u8 lit[ZBLK + 64];
} zs_rd;

static void zs_free(zs_rd *z) { if (z) free(z->win); }

/* decodifica um bloco comprimido (src, n) no fim da janela */
static int zs_block(archive *a, zs_rd *z, const u8 *src, size_t n) {
    if (n < 1) goto bad;
    /* literais */
    u32 lt = src[0] & 3, sf = src[0] >> 2 & 3, regen = 0, comp = 0;
    size_t p = 0;
    int streams = 1;
    if (lt < 2) {
        if (sf == 0 || sf == 2) { regen = src[0] >> 3; p = 1; }
        else if (sf == 1) { if (n < 2) goto bad; regen = (u32)(src[0] >> 4) | (u32)src[1] << 4; p = 2; }
        else { if (n < 3) goto bad; regen = (u32)(src[0] >> 4) | (u32)src[1] << 4 | (u32)src[2] << 12; p = 3; }
        if (regen > ZBLK) goto bad;
        if (lt == 0) { if (p + regen > n) goto bad; memcpy(z->lit, src + p, regen); p += regen; }
        else { if (p + 1 > n) goto bad; memset(z->lit, src[p], regen); p += 1; }
    } else {
        u64 hv = 0;
        int hl = sf < 2 ? 3 : sf == 2 ? 4 : 5;
        if ((size_t)hl > n) goto bad;
        for (int k = hl - 1; k >= 0; k--) hv = hv << 8 | src[k];
        if (sf < 2) { regen = (u32)(hv >> 4 & 0x3ff); comp = (u32)(hv >> 14 & 0x3ff); streams = sf ? 4 : 1; }
        else if (sf == 2) { regen = (u32)(hv >> 4 & 0x3fff); comp = (u32)(hv >> 18 & 0x3fff); streams = 4; }
        else { regen = (u32)(hv >> 4 & 0x3ffff); comp = (u32)(hv >> 22 & 0x3ffff); streams = 4; }
        p = (size_t)hl;
        if (regen > ZBLK || p + comp > n) goto bad;
        const u8 *ls = src + p;
        size_t ln = comp;
        if (lt == 2) {
            long u = zhuf_read(&z->huf, ls, ln);
            if (u < 0) goto bad;
            ls += u; ln -= (size_t)u;
        } else if (!z->huf.ok) goto bad;
        if (streams == 1) { if (zhuf_stream(&z->huf, ls, ln, z->lit, regen)) goto bad; }
        else {
            if (ln < 6) goto bad;
            size_t s1 = ls[0] | (size_t)ls[1] << 8, s2 = ls[2] | (size_t)ls[3] << 8, s3 = ls[4] | (size_t)ls[5] << 8;
            if (6 + s1 + s2 + s3 > ln) goto bad;
            size_t s4 = ln - 6 - s1 - s2 - s3, q = (regen + 3) / 4;
            if (3 * q > regen) goto bad;
            const u8 *b = ls + 6;
            if (zhuf_stream(&z->huf, b, s1, z->lit, q) || zhuf_stream(&z->huf, b + s1, s2, z->lit + q, q) ||
                zhuf_stream(&z->huf, b + s1 + s2, s3, z->lit + 2 * q, q) ||
                zhuf_stream(&z->huf, b + s1 + s2 + s3, s4, z->lit + 3 * q, regen - 3 * q)) goto bad;
        }
        p += comp;
    }
    /* sequências */
    if (p >= n) goto bad;
    u32 nseq = src[p++];
    if (nseq >= 128) {
        if (nseq < 255) { if (p >= n) goto bad; nseq = ((nseq - 128) << 8) + src[p++]; }
        else { if (p + 2 > n) goto bad; nseq = src[p] + ((u32)src[p + 1] << 8) + 0x7f00; p += 2; }
    }
    u8 *o = z->win + z->wpos;
    size_t lp = 0;
    if (nseq) {
        if (p >= n) goto bad;
        u32 modes = src[p++];
        if (modes & 3) goto bad;
        struct { zfse *t; int *ok; u32 m; const i16 *def; int ndef, dal, maxal, maxsym; } T[3] = {
            {&z->ll, &z->ll_ok, modes >> 6 & 3, ZLL_DEF, 36, 6, 9, 35},
            {&z->of, &z->of_ok, modes >> 4 & 3, ZOF_DEF, 29, 5, 8, 31},
            {&z->ml, &z->ml_ok, modes >> 2 & 3, ZML_DEF, 53, 6, 9, 52}};
        for (int k = 0; k < 3; k++) {
            if (T[k].m == 0) { if (zfse_build(T[k].t, T[k].def, T[k].ndef, T[k].dal)) goto bad; }
            else if (T[k].m == 1) { if (p >= n || src[p] > T[k].maxsym) goto bad; zfse_rle(T[k].t, src[p++]); }
            else if (T[k].m == 2) { long u = zfse_read(T[k].t, src + p, n - p, T[k].maxal, T[k].maxsym); if (u < 0) goto bad; p += (size_t)u; }
            else if (!*T[k].ok) goto bad;
            *T[k].ok = 1;
        }
        const u8 *bs = src + p;
        size_t bl = n - p;
        i64 off;
        if (zback_init(bs, bl, &off)) goto bad;
        u32 sl = (u32)zback(bs, bl, &off, z->ll.al), so = (u32)zback(bs, bl, &off, z->of.al), sm = (u32)zback(bs, bl, &off, z->ml.al);
        for (u32 k = 0; k < nseq; k++) {
            u32 ofc = z->of.sym[so], llc = z->ll.sym[sl], mlc = z->ml.sym[sm];
            if (ofc > 31 || llc > 35 || mlc > 52) goto bad;
            u32 ofv = (1u << ofc) + (u32)zback(bs, bl, &off, (int)ofc);
            u32 ml = ZML_BASE[mlc] + (u32)zback(bs, bl, &off, ZML_BITS[mlc]);
            u32 ll = ZLL_BASE[llc] + (u32)zback(bs, bl, &off, ZLL_BITS[llc]);
            if (k + 1 < nseq) {
                sl = z->ll.base[sl] + (u32)zback(bs, bl, &off, z->ll.nb[sl]);
                sm = z->ml.base[sm] + (u32)zback(bs, bl, &off, z->ml.nb[sm]);
                so = z->of.base[so] + (u32)zback(bs, bl, &off, z->of.nb[so]);
            }
            u32 offset;
            if (ofv > 3) { offset = ofv - 3; z->rep[2] = z->rep[1]; z->rep[1] = z->rep[0]; z->rep[0] = offset; }
            else {
                u32 idx = ofv - 1 + (ll == 0);
                if (!idx) offset = z->rep[0];
                else {
                    offset = idx < 3 ? z->rep[idx] : z->rep[0] - 1;
                    if (idx > 1) z->rep[2] = z->rep[1];
                    z->rep[1] = z->rep[0]; z->rep[0] = offset;
                }
            }
            size_t made = (size_t)(o - (z->win + z->wpos));
            if (lp + ll > regen || made + ll + ml > ZBLK) goto bad;
            memcpy(o, z->lit + lp, ll); o += ll; lp += ll;
            if (!offset || offset > (size_t)(o - z->win)) goto bad;
            const u8 *m = o - offset;
            if (offset >= ml) { memcpy(o, m, ml); o += ml; }
            else for (u32 j = 0; j < ml; j++) *o++ = m[j];
        }
        if (off != 0) goto bad;
    }
    size_t made = (size_t)(o - (z->win + z->wpos));
    if (made + (regen - lp) > ZBLK) goto bad;
    memcpy(o, z->lit + lp, regen - lp); o += regen - lp;
    z->wpos = (size_t)(o - z->win);
    return 0;
bad:
    a_err(a, E_FTYPE, "dados zstd inválidos");
    return -1;
}

/* produz saída no nível i (o filtro zstd); usa lev_peek/lev_consume do nível de baixo direto */
static int zs_fill(archive *a, int i, zs_rd *z, u8 *out, size_t room, size_t *madep, int *eof) {
    size_t made = 0;
    *madep = 0;
    while (made < room) {
        if (z->opos < z->wpos) {
            size_t k = z->wpos - z->opos;
            if (k > room - made) k = room - made;
            memcpy(out + made, z->win + z->opos, k);
            z->opos += k; made += k;
            continue;
        }
        const u8 *in;
        size_t av;
        if (z->st == 0) {                           /* cabeçalho do quadro */
            av = lev_peek(a, i - 1, 18, &in);
            if (av == (size_t)-1) return -1;
            if (!av) { *eof = 1; break; }
            if (av < 4) goto trunc;
            u32 mg = xrd32(in);
            if ((mg & 0xfffffff0u) == 0x184d2a50u) {        /* quadro pulável */
                if (av < 8) goto trunc;
                u32 sz = xrd32(in + 4);
                lev_consume(a, i - 1, 8);
                while (sz) {
                    size_t k = lev_peek(a, i - 1, sz < 65536 ? sz : 65536, &in);
                    if (k == (size_t)-1) return -1;
                    if (!k) goto trunc;
                    if (k > sz) k = sz;
                    lev_consume(a, i - 1, k); sz -= (u32)k;
                }
                continue;
            }
            if (mg != 0xfd2fb528u) {
                if (made || z->fdone) { *eof = 1; break; }   /* lixo depois do último quadro: fim, como o zstd -d */
                a_err(a, E_FTYPE, "não é zstd");
                return -1;
            }
            if (av < 5) goto trunc;
            u8 fhd = in[4];
            int fcsf = fhd >> 6, single = fhd >> 5 & 1, dictf = fhd & 3;
            if (fhd & 8) { a_err(a, E_FTYPE, "zstd: bit reservado ligado"); return -1; }
            size_t hl = 5 + !single + (size_t)(dictf == 3 ? 4 : dictf) + (size_t)(fcsf == 0 ? single : 1 << fcsf);
            if (av < hl) goto trunc;
            size_t q = 5;
            u64 ws = 0;
            if (!single) {
                u8 wd = in[q++];
                u64 base = (u64)1 << (10 + (wd >> 3));
                ws = base + (base / 8) * (wd & 7);
            }
            u32 dict = 0;
            int dl = dictf == 3 ? 4 : dictf;
            for (int k = 0; k < dl; k++) dict |= (u32)in[q + (size_t)k] << (8 * k);
            q += (size_t)dl;
            if (dict) { a_err(a, E_NOTSUP, "zstd com dicionário (id %u) não suportado no mOS", dict); return -1; }
            int fl = fcsf == 0 ? single : 1 << fcsf;
            u64 fcs = 0;
            for (int k = 0; k < fl; k++) fcs |= (u64)in[q + (size_t)k] << (8 * k);
            if (fl == 2) fcs += 256;
            z->has_fcs = fl > 0; z->fcs = fcs;
            if (single) ws = fcs;
            if (ws > ((u64)1 << 27)) { a_err(a, E_NOTSUP, "janela zstd de %llu bytes (o máximo é 128 MiB)", (unsigned long long)ws); return -1; }
            if (ws < 1024) ws = 1024;
            size_t cap = (size_t)ws * 2 + ZBLK * 2;
            if (cap > z->wcap) {
                u8 *g = realloc(z->win, cap);
                if (!g) { a_err(a, E_NOMEM, "sem memória para a janela zstd"); return -1; }
                z->win = g; z->wcap = cap;
            }
            z->wsize = ws; z->wpos = z->opos = 0; z->fdone = 0;
            z->ck = fhd >> 2 & 1;
            z->rep[0] = 1; z->rep[1] = 4; z->rep[2] = 8;
            z->ll_ok = z->of_ok = z->ml_ok = 0; z->huf.ok = 0;
            xxh64_init(&z->xh);
            lev_consume(a, i - 1, hl);
            z->st = 1;
            continue;
        }
        if (z->st == 2) {                           /* fim do quadro: checksum */
            if (z->has_fcs && z->fdone != z->fcs) { a_err(a, E_FTYPE, "zstd: tamanho do conteúdo não confere"); return -1; }
            if (z->ck) {
                av = lev_peek(a, i - 1, 4, &in);
                if (av == (size_t)-1) return -1;
                if (av < 4) goto trunc;
                if (xrd32(in) != (u32)xxh64_digest(&z->xh)) { a_err(a, E_FTYPE, "checksum do zstd não confere"); return -1; }
                lev_consume(a, i - 1, 4);
            }
            z->st = 0;
            continue;
        }
        av = lev_peek(a, i - 1, 3, &in);
        if (av == (size_t)-1) return -1;
        if (av < 3) goto trunc;
        u32 bh = (u32)in[0] | (u32)in[1] << 8 | (u32)in[2] << 16;
        u32 bt = bh >> 1 & 3, bsz = bh >> 3;
        int last = bh & 1;
        if (bt == 3 || bsz > ZBLK) { a_err(a, E_FTYPE, "bloco zstd inválido"); return -1; }
        size_t need = 3 + (bt == 1 ? 1 : bsz);
        av = lev_peek(a, i - 1, need, &in);
        if (av == (size_t)-1) return -1;
        if (av < need) goto trunc;
        /* abre espaço para o bloco guardando a janela */
        if (z->wpos + ZBLK > z->wcap) {
            size_t keep = z->wpos < z->wsize ? z->wpos : (size_t)z->wsize;
            memmove(z->win, z->win + z->wpos - keep, keep);
            z->wpos = z->opos = keep;
        }
        size_t start = z->wpos;
        if (bt == 0) { memcpy(z->win + z->wpos, in + 3, bsz); z->wpos += bsz; }
        else if (bt == 1) { memset(z->win + z->wpos, in[3], bsz); z->wpos += bsz; }
        else if (zs_block(a, z, in + 3, bsz)) return -1;
        size_t k = z->wpos - start;
        z->fdone += k;
        if (z->ck) xxh64_update(&z->xh, z->win + start, k);
        lev_consume(a, i - 1, need);
        if (last) z->st = 2;
    }
    *madep = made;
    return 0;
trunc:
    a_err(a, E_FTYPE, "zstd truncado");
    return -1;
}

/* ------------------------------------------------------------------ escrita */
/* FSE para a frente com as tabelas predefinidas: estado = posição na tabela + tamanho */
typedef struct { u16 st[512]; struct { i32 dnb; i32 dfs; } sy[64]; int al; } zfenc;

static void zfenc_build(zfenc *e, const i16 *f, int ns, int al) {
    u32 size = 1u << al, high = size - 1, step = (size >> 1) + (size >> 3) + 3, mask = size - 1, pos = 0;
    u8 tsym[512];
    u32 cum[65];
    e->al = al;
    cum[0] = 0;
    for (int s = 0; s < ns; s++) {
        if (f[s] == -1) { cum[s + 1] = cum[s] + 1; tsym[high--] = (u8)s; }
        else cum[s + 1] = cum[s] + (u32)f[s];
    }
    for (int s = 0; s < ns; s++) {
        for (int k = 0; k < f[s]; k++) {
            tsym[pos] = (u8)s;
            do pos = (pos + step) & mask; while (pos > high);
        }
    }
    u32 c2[65];
    memcpy(c2, cum, sizeof c2);
    for (u32 u = 0; u < size; u++) e->st[c2[tsym[u]]++] = (u16)(size + u);
    u32 total = 0;
    for (int s = 0; s < ns; s++) {
        int fr = f[s];
        if (fr == 0) { e->sy[s].dnb = ((al + 1) << 16) - (1 << al); continue; }
        if (fr == -1 || fr == 1) { e->sy[s].dnb = (al << 16) - (1 << al); e->sy[s].dfs = (i32)total - 1; total++; continue; }
        u32 maxb = (u32)al - (u32)zhsb((u32)fr - 1);
        u32 minst = (u32)fr << maxb;
        e->sy[s].dnb = (i32)((maxb << 16) - minst);
        e->sy[s].dfs = (i32)total - fr;
        total += (u32)fr;
    }
}

/* fluxo de bits para a frente; o leitor lê de trás para a frente */
typedef struct { u8 *b; size_t n, cap; u64 acc; int nb; int bad; } zbw;
static void zbw_put(zbw *w, u64 v, int n) {
    if (!n) return;
    w->acc |= (v & (((u64)1 << n) - 1)) << w->nb; w->nb += n;
    while (w->nb >= 8) {
        if (w->n >= w->cap) { w->bad = 1; return; }
        w->b[w->n++] = (u8)w->acc; w->acc >>= 8; w->nb -= 8;
    }
}
static void zbw_close(zbw *w) {
    zbw_put(w, 1, 1);
    if (w->nb) { if (w->n >= w->cap) { w->bad = 1; return; } w->b[w->n++] = (u8)w->acc; w->acc = 0; w->nb = 0; }
}
typedef struct { u32 st; const zfenc *e; } zfst;
static void zfst_init(zfst *s, const zfenc *e, u32 sym) {
    s->e = e;
    u32 nb = (u32)(e->sy[sym].dnb + (1 << 15)) >> 16;
    u32 v = (nb << 16) - (u32)e->sy[sym].dnb;
    s->st = e->st[(i32)(v >> nb) + e->sy[sym].dfs];
}
static void zfst_enc(zbw *w, zfst *s, u32 sym) {
    u32 nb = (u32)(s->st + (u32)s->e->sy[sym].dnb) >> 16;
    zbw_put(w, s->st, (int)nb);
    s->st = s->e->st[(i32)(s->st >> nb) + s->e->sy[sym].dfs];
}
static void zfst_flush(zbw *w, zfst *s) { zbw_put(w, s->st, s->e->al); }

static u32 zcode_ll(u32 ll) {
    static const u8 LLC[64] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 16, 17, 17, 18, 18, 19, 19, 20, 20, 20, 20, 21, 21, 21, 21,
                               22, 22, 22, 22, 22, 22, 22, 22, 23, 23, 23, 23, 23, 23, 23, 23, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24, 24};
    return ll > 63 ? (u32)zhsb(ll) + 19 : LLC[ll];
}
static u32 zcode_ml(u32 mlb) {                     /* mlb = comprimento - 3 */
    static const u8 MLC[128] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
                                32, 32, 33, 33, 34, 34, 35, 35, 36, 36, 36, 36, 37, 37, 37, 37, 38, 38, 38, 38, 38, 38, 38, 38, 39, 39, 39, 39, 39, 39, 39, 39,
                                40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41, 41,
                                42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42, 42};
    return mlb > 127 ? (u32)zhsb(mlb) + 36 : MLC[mlb];
}

#define ZW_HBITS 16
#define ZW_WIN (1u << 20)                           /* janela de 1 MiB (descritor 0x50) */
typedef struct {
    int hdr;
    u8 *hist; size_t hn, out;                       /* [0, out) janela já emitida, [out, hn) bloco pendente */
    u32 *ht;                                        /* posição + 1 no hist */
    xxh64_t xh;
    zfenc ell, eof, eml;
    u8 blk[ZBLK + 512];
    u32 *sq; u32 nsq;                               /* ll, ml, ofv por sequência */
    u8 *lits; u32 nlit;
} zs_wr;

static int zs_winit(zs_wr *z) {
    z->hist = malloc(ZW_WIN + ZBLK);
    z->ht = calloc(1u << ZW_HBITS, sizeof(u32));
    z->sq = malloc(sizeof(u32) * 3 * (ZBLK / 3 + 2));
    z->lits = malloc(ZBLK);
    if (!z->hist || !z->ht || !z->sq || !z->lits) return 0;
    zfenc_build(&z->ell, ZLL_DEF, 36, 6);
    zfenc_build(&z->eof, ZOF_DEF, 29, 5);
    zfenc_build(&z->eml, ZML_DEF, 53, 6);
    xxh64_init(&z->xh);
    return 1;
}
static void zs_wfree(zs_wr *z) { if (z) { free(z->hist); free(z->ht); free(z->sq); free(z->lits); } }

/* comprime hist[st, st+n) num bloco do tipo 2; devolve o tamanho, 0 se não couber/não ganhar */
static size_t zs_compress(zs_wr *z, size_t st, size_t n, u8 *dst, size_t cap) {
    const u8 *h = z->hist;
    size_t p = st, end = st + n, anchor = st;
    z->nsq = 0; z->nlit = 0;
    while (p + 8 <= end) {
        u32 v = (u32)h[p] | (u32)h[p + 1] << 8 | (u32)h[p + 2] << 16 | (u32)h[p + 3] << 24;
        u32 hk = (v * 2654435761u) >> (32 - ZW_HBITS);
        u32 c = z->ht[hk];
        z->ht[hk] = (u32)p + 1;
        if (c && p - (c - 1) <= ZW_WIN - ZBLK && !memcmp(h + c - 1, h + p, 4)) {
            size_t m = c - 1, len = 4;
            while (p + len < end && h[m + len] == h[p + len]) len++;
            while (p > anchor && m > 0 && h[m - 1] == h[p - 1]) { p--; m--; len++; }
            u32 ll = (u32)(p - anchor);
            memcpy(z->lits + z->nlit, h + anchor, ll); z->nlit += ll;
            u32 *q = z->sq + 3 * z->nsq++;
            q[0] = ll; q[1] = (u32)len; q[2] = (u32)(p - m) + 3;
            for (size_t k = p + 1; k < p + len && k + 4 <= end; k += 3) {
                u32 w = (u32)h[k] | (u32)h[k + 1] << 8 | (u32)h[k + 2] << 16 | (u32)h[k + 3] << 24;
                z->ht[(w * 2654435761u) >> (32 - ZW_HBITS)] = (u32)k + 1;
            }
            p += len; anchor = p;
        } else p++;
    }
    u32 tail = (u32)(end - anchor);
    memcpy(z->lits + z->nlit, h + anchor, tail); z->nlit += tail;
    if (!z->nsq) return 0;
    /* literais crus */
    size_t o = 0;
    u32 L = z->nlit;
    if (L < 32) dst[o++] = (u8)(L << 3);
    else if (L < 4096) { dst[o++] = (u8)(1 << 2 | (L & 15) << 4); dst[o++] = (u8)(L >> 4); }
    else { dst[o++] = (u8)(3 << 2 | (L & 15) << 4); dst[o++] = (u8)(L >> 4); dst[o++] = (u8)(L >> 12); }
    if (o + L + 8 > cap) return 0;
    memcpy(dst + o, z->lits, L); o += L;
    u32 ns = z->nsq;
    if (ns < 128) dst[o++] = (u8)ns;
    else if (ns < 0x7f00) { dst[o++] = (u8)((ns >> 8) + 128); dst[o++] = (u8)ns; }
    else { dst[o++] = 255; dst[o++] = (u8)(ns - 0x7f00); dst[o++] = (u8)((ns - 0x7f00) >> 8); }
    dst[o++] = 0;                                   /* LL, OF e ML predefinidas */
    zbw w = {dst + o, 0, cap - o, 0, 0, 0};
    /* as sequências são escritas da última para a primeira */
    zfst sl, so, sm;
    u32 *q = z->sq + 3 * (ns - 1);
    u32 llc = zcode_ll(q[0]), mlc = zcode_ml(q[1] - 3), ofc = (u32)zhsb(q[2]);
    zfst_init(&sm, &z->eml, mlc); zfst_init(&so, &z->eof, ofc); zfst_init(&sl, &z->ell, llc);
    zbw_put(&w, q[0] - ZLL_BASE[llc], ZLL_BITS[llc]);
    zbw_put(&w, q[1] - ZML_BASE[mlc], ZML_BITS[mlc]);
    zbw_put(&w, q[2] - (1u << ofc), (int)ofc);
    for (i64 k = (i64)ns - 2; k >= 0; k--) {
        q = z->sq + 3 * k;
        llc = zcode_ll(q[0]); mlc = zcode_ml(q[1] - 3); ofc = (u32)zhsb(q[2]);
        zfst_enc(&w, &so, ofc); zfst_enc(&w, &sm, mlc); zfst_enc(&w, &sl, llc);
        zbw_put(&w, q[0] - ZLL_BASE[llc], ZLL_BITS[llc]);
        zbw_put(&w, q[1] - ZML_BASE[mlc], ZML_BITS[mlc]);
        zbw_put(&w, q[2] - (1u << ofc), (int)ofc);
        if (w.bad) return 0;
    }
    zfst_flush(&w, &sm); zfst_flush(&w, &so); zfst_flush(&w, &sl);
    zbw_close(&w);
    if (w.bad) return 0;
    o += w.n;
    return o < n ? o : 0;
}

static int zs_emit(archive *a, int i, zs_wr *z, size_t st, size_t n, int last) {
    u8 *b = z->blk;
    size_t c = 0;
    int rle = n > 0;
    for (size_t k = 1; k < n && rle; k++) rle = z->hist[st + k] == z->hist[st];
    u32 bh;
    if (rle && n > 16) { bh = (u32)last | 1u << 1 | (u32)n << 3; b[3] = z->hist[st]; c = 1; }
    else if (n > 32 && (c = zs_compress(z, st, n, b + 3, ZBLK)) > 0) bh = (u32)last | 2u << 1 | (u32)c << 3;
    else { bh = (u32)last | (u32)n << 3; memcpy(b + 3, z->hist + st, n); c = n; }
    b[0] = (u8)bh; b[1] = (u8)(bh >> 8); b[2] = (u8)(bh >> 16);
    return filt_write(a, i + 1, b, 3 + c, 0);
}
static int zs_write(archive *a, int i, zs_wr *z, const u8 *src, size_t n, int fin) {
    if (!z->hdr) {
        static const u8 h[6] = {0x28, 0xb5, 0x2f, 0xfd, 0x04, 0x50};   /* checksum, janela de 1 MiB */
        if (filt_write(a, i + 1, h, 6, 0)) return ARCHIVE_FATAL;
        z->hdr = 1;
    }
    xxh64_update(&z->xh, src, n);
    while (n) {
        size_t k = ZBLK - (z->hn - z->out);
        if (k > n) k = n;
        memcpy(z->hist + z->hn, src, k); z->hn += k; src += k; n -= k;
        if (z->hn - z->out < ZBLK) break;
        /* bloco cheio: sai sem Last_Block (o fin fecha com o que sobrar, nem que seja um bloco cru vazio) */
        if (zs_emit(a, i, z, z->out, ZBLK, 0)) return ARCHIVE_FATAL;
        z->out += ZBLK;
        if (z->out > ZW_WIN) {                      /* desliza: fica só a janela antes do próximo bloco */
            size_t drop = z->out - ZW_WIN;
            memmove(z->hist, z->hist + drop, z->hn - drop);
            z->hn -= drop; z->out -= drop;
            for (u32 j = 0; j < (1u << ZW_HBITS); j++) z->ht[j] = z->ht[j] > drop ? z->ht[j] - (u32)drop : 0;
        }
    }
    if (fin) {
        if (zs_emit(a, i, z, z->out, z->hn - z->out, 1)) return ARCHIVE_FATAL;
        z->out = z->hn;
        u32 ck = (u32)xxh64_digest(&z->xh);
        u8 t[4] = {(u8)ck, (u8)(ck >> 8), (u8)(ck >> 16), (u8)(ck >> 24)};
        return filt_write(a, i + 1, t, 4, 1);
    }
    return ARCHIVE_OK;
}
