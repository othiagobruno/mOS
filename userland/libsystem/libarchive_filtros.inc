/*
 * mOS — filtros do libarchive que não vêm de uma biblioteca: compress (.Z, LZW), uuencode e base64 (uu), e o
 * quadro do lzip na escrita. Incluído por libarchive_mos.c, depois da pilha de leitura (rlev, lev_peek).
 *
 * compress: o formato do compress(1) do 4.0/ncompress/BSD zopen.c. Cabeçalho 1f 9d + byte (bit 7 = modo bloco,
 * bits 0-4 = máximo de bits, 9..16). Códigos LSB primeiro, de 9 bits para cima. Os códigos andam em grupos de 8
 * (n bytes): quando a largura cresce ou chega um CLEAR (256, só no modo bloco), o resto do grupo é enchimento.
 * O leitor cresce a largura quando o próximo código livre dele chega a 1 << n (ele anda um atrás do escritor).
 *
 * uu: "begin <modo> <nome>" + linhas uuencode + "`" + "end", ou "begin-base64 <modo> <nome>" + base64 + "====".
 * lzip: membro "LZIP" 1 <dicionário> + fluxo LZMA com marcador de fim + CRC32, tamanho dos dados e do membro.
 * A leitura do lzip é a do liblzma (lzma_lzip_decoder); a escrita usa o lzma_alone_encoder e troca o cabeçalho.
 */

static int filt_write(archive *a, int i, const u8 *b, size_t n, int fin);

/* ------------------------------------------------------------------ compress: leitura */
typedef struct {
    int hdr, block, maxbits, n, done;
    u32 free, maxmax;
    i32 oldcode;
    u8 finchar;
    u32 bitbuf; int nb;
    u64 sec_bits; u32 skip;
    u16 prefix[65536];
    u8 suffix[65536];
    u8 stack[65536 + 8]; u32 sp;
} lzw_rd;

static int lzw_fill(archive *a, lzw_rd *s, const u8 *in, size_t avail, int in_eof, u8 *out, size_t room, size_t *usedp, size_t *madep) {
    size_t used = 0, made = 0;
    if (!s->hdr) {
        if (avail < 3) { if (in_eof) { a_err(a, E_FTYPE, "cabeçalho compress truncado"); return -1; } return 0; }
        if (in[0] != 0x1f || in[1] != 0x9d) { a_err(a, E_FTYPE, "não é compress (.Z)"); return -1; }
        s->maxbits = in[2] & 0x1f;
        s->block = !!(in[2] & 0x80);
        if (s->maxbits < 9 || s->maxbits > 16) { a_err(a, E_FTYPE, "compress com %d bits", s->maxbits); return -1; }
        s->maxmax = 1u << s->maxbits;
        s->n = 9;
        s->free = s->block ? 257 : 256;
        s->oldcode = -1;
        s->hdr = 1;
        *usedp = 3; *madep = 0;
        return 0;
    }
    while (made < room) {
        if (s->sp) { out[made++] = s->stack[--s->sp]; continue; }
        if (s->done) break;
        if (s->skip) {                              /* enchimento do grupo de 8 códigos */
            if (s->nb) { int k = (u32)s->nb < s->skip ? s->nb : (int)s->skip; s->bitbuf >>= k; s->nb -= k; s->skip -= (u32)k; continue; }
            size_t k = s->skip / 8;
            if (k > avail - used) k = avail - used;
            if (k) { used += k; s->skip -= (u32)(k * 8); continue; }
            if (used < avail) { s->bitbuf = in[used++]; s->nb = 8; continue; }
            if (in_eof) s->done = 1;
            break;
        }
        if (s->n < s->maxbits && s->free >= (1u << s->n)) {
            u32 g = (u32)s->n * 8;
            s->skip = (u32)((g - s->sec_bits % g) % g);
            s->n++; s->sec_bits = 0;
            continue;
        }
        while (s->nb < s->n && used < avail) { s->bitbuf |= (u32)in[used++] << s->nb; s->nb += 8; }
        if (s->nb < s->n) { if (in_eof) s->done = 1; break; }
        u32 code = s->bitbuf & ((1u << s->n) - 1);
        s->bitbuf >>= s->n; s->nb -= s->n; s->sec_bits += (u64)s->n;
        if (s->block && code == 256) {
            u32 g = (u32)s->n * 8;
            s->skip = (u32)((g - s->sec_bits % g) % g);
            s->n = 9; s->free = 257; s->oldcode = -1; s->sec_bits = 0;
            continue;
        }
        if (s->oldcode < 0) {
            if (code >= 256) { a_err(a, E_FTYPE, "dados compress inválidos"); return -1; }
            s->finchar = (u8)code; s->oldcode = (i32)code;
            out[made++] = (u8)code;
            continue;
        }
        u32 incode = code;
        if (code >= s->free) {
            if (code > s->free) { a_err(a, E_FTYPE, "dados compress inválidos"); return -1; }
            s->stack[s->sp++] = s->finchar;
            code = (u32)s->oldcode;
        }
        while (code >= 256) {
            if (s->sp >= 65536) { a_err(a, E_FTYPE, "dados compress inválidos"); return -1; }
            s->stack[s->sp++] = s->suffix[code];
            code = s->prefix[code];
        }
        s->finchar = (u8)code;
        s->stack[s->sp++] = (u8)code;
        if (s->free < s->maxmax) { s->prefix[s->free] = (u16)s->oldcode; s->suffix[s->free] = s->finchar; s->free++; }
        s->oldcode = (i32)incode;
    }
    *usedp = used; *madep = made;
    return 0;
}

/* ------------------------------------------------------------------ compress: escrita (16 bits, modo bloco) */
#define LZW_HBITS 18
typedef struct {
    int hdr, first, n;
    i32 ent;
    u32 free, dec_free;
    u64 bitbuf; int nb; u64 sec_bits;
    u32 key[1u << LZW_HBITS];                       /* (prefixo << 8 | byte) + 1; 0 = vazio */
    u32 val[1u << LZW_HBITS];
    u8 obuf[4096]; size_t on;
} lzw_wr;

static int lzw_flush(archive *a, int i, lzw_wr *s) {
    int r = s->on ? filt_write(a, i + 1, s->obuf, s->on, 0) : ARCHIVE_OK;
    s->on = 0;
    return r;
}
static int lzw_bits(archive *a, int i, lzw_wr *s, u32 v, int n) {
    s->bitbuf |= (u64)v << s->nb; s->nb += n; s->sec_bits += (u64)n;
    while (s->nb >= 8) {
        s->obuf[s->on++] = (u8)s->bitbuf; s->bitbuf >>= 8; s->nb -= 8;
        if (s->on == sizeof s->obuf && lzw_flush(a, i, s)) return ARCHIVE_FATAL;
    }
    return ARCHIVE_OK;
}
static int lzw_emit(archive *a, int i, lzw_wr *s, u32 code) {
    /* a largura que o leitor vai usar: cresce quando o código livre dele chega a 1 << n */
    if (s->n < 16 && s->dec_free >= (1u << s->n)) {
        u32 g = (u32)s->n * 8, pad = (u32)((g - s->sec_bits % g) % g);
        while (pad) { int k = pad > 24 ? 24 : (int)pad; if (lzw_bits(a, i, s, 0, k)) return ARCHIVE_FATAL; pad -= (u32)k; }
        s->n++; s->sec_bits = 0;
    }
    if (lzw_bits(a, i, s, code, s->n)) return ARCHIVE_FATAL;
    if (!s->first && s->dec_free < 65536) s->dec_free++;
    s->first = 0;
    return ARCHIVE_OK;
}
static int lzw_write(archive *a, int i, lzw_wr *s, const u8 *b, size_t n, int fin) {
    if (!s->hdr) {
        static const u8 h[3] = {0x1f, 0x9d, 0x90};
        memcpy(s->obuf, h, 3); s->on = 3;
        s->hdr = 1; s->first = 1; s->n = 9; s->ent = -1; s->free = 257; s->dec_free = 257;
    }
    for (size_t k = 0; k < n; k++) {
        u8 c = b[k];
        if (s->ent < 0) { s->ent = c; continue; }
        u32 key = ((u32)s->ent << 8 | c) + 1;
        u32 h = (key * 2654435761u) >> (32 - LZW_HBITS);
        while (s->key[h] && s->key[h] != key) h = (h + 1) & ((1u << LZW_HBITS) - 1);
        if (s->key[h]) { s->ent = (i32)s->val[h]; continue; }
        if (lzw_emit(a, i, s, (u32)s->ent)) return ARCHIVE_FATAL;
        if (s->free < 65536) { s->key[h] = key; s->val[h] = s->free++; }
        s->ent = c;
    }
    if (fin) {
        if (s->ent >= 0 && lzw_emit(a, i, s, (u32)s->ent)) return ARCHIVE_FATAL;
        if (s->nb) { s->obuf[s->on++] = (u8)s->bitbuf; s->nb = 0; }
        if (lzw_flush(a, i, s)) return ARCHIVE_FATAL;
        return filt_write(a, i + 1, 0, 0, 1);
    }
    return ARCHIVE_OK;
}

/* ------------------------------------------------------------------ uu: leitura (uuencode e base64) */
typedef struct { int st; char line[4100]; size_t ln; int ended; } uu_rd;   /* st: 0 begin, 1 uu, 2 base64, 3 fim */

static size_t uu_line(archive *a, uu_rd *s, u8 *out, int *err) {
    char *L = s->line;
    size_t n = s->ln;
    while (n && (L[n - 1] == '\r' || L[n - 1] == '\n')) n--;
    L[n] = 0;
    *err = 0;
    if (s->st == 0) {
        if (!strncmp(L, "begin-base64 ", 13)) s->st = 2;
        else if (!strncmp(L, "begin ", 6)) s->st = 1;
        else { a_err(a, E_FTYPE, "uu sem a linha begin"); *err = 1; }
        return 0;
    }
    if (s->st == 1) {
        if (!strcmp(L, "end")) { s->st = 3; return 0; }
        if (!n) return 0;
        size_t want = (size_t)((L[0] - 32) & 63), k = 0;
        if (!want) return 0;                        /* a linha "`" antes do end */
        for (size_t p = 1; k < want; p += 4) {
            u32 c[4];
            for (int j = 0; j < 4; j++) c[j] = p + (size_t)j < n ? (u32)((L[p + (size_t)j] - 32) & 63) : 0;
            u32 v = c[0] << 18 | c[1] << 12 | c[2] << 6 | c[3];
            for (int j = 0; j < 3 && k < want; j++) out[k++] = (u8)(v >> (16 - 8 * j));
            if (p > n + 4) break;
        }
        return k;
    }
    if (!strncmp(L, "====", 4)) { s->st = 3; return 0; }
    return b64_dec(out, L, n);
}

static int uu_fill(archive *a, uu_rd *s, const u8 *in, size_t avail, int in_eof, u8 *out, size_t room, size_t *usedp, size_t *madep, int *eof) {
    size_t used = 0, made = 0;
    while (s->st != 3 && room - made >= 4096) {
        int full = 0;
        while (used < avail) {
            char c = (char)in[used++];
            if (s->ln < sizeof s->line - 1) s->line[s->ln++] = c;
            else { a_err(a, E_FTYPE, "linha uu longa demais"); return -1; }
            if (c == '\n') { full = 1; break; }
        }
        if (!full && !(in_eof && used >= avail && s->ln)) break;
        int err;
        made += uu_line(a, s, out + made, &err);
        s->ln = 0;
        if (err) return -1;
    }
    if (s->st == 3 || (in_eof && used >= avail && !s->ln)) *eof = 1;
    *usedp = used; *madep = made;
    return 0;
}

/* ------------------------------------------------------------------ uu: escrita */
typedef struct { int hdr, b64; u8 part[57]; size_t pn; } uu_wr;

static int uu_put_line(archive *a, int i, uu_wr *s, const u8 *p, size_t n) {
    char o[100];
    size_t k = 0;
    if (s->b64) {
        for (size_t j = 0; j < n; j += 3) {
            u32 v = (u32)p[j] << 16 | (j + 1 < n ? (u32)p[j + 1] << 8 : 0) | (j + 2 < n ? p[j + 2] : 0);
            o[k++] = B64[v >> 18 & 63]; o[k++] = B64[v >> 12 & 63];
            o[k++] = j + 1 < n ? B64[v >> 6 & 63] : '=';
            o[k++] = j + 2 < n ? B64[v & 63] : '=';
        }
    } else {
#define UUC(x) ((x) ? (char)((x) + 32) : '`')
        o[k++] = UUC((u32)n);
        for (size_t j = 0; j < n; j += 3) {
            u32 v = (u32)p[j] << 16 | (j + 1 < n ? (u32)p[j + 1] << 8 : 0) | (j + 2 < n ? p[j + 2] : 0);
            o[k++] = UUC(v >> 18 & 63); o[k++] = UUC(v >> 12 & 63); o[k++] = UUC(v >> 6 & 63); o[k++] = UUC(v & 63);
        }
#undef UUC
    }
    o[k++] = '\n';
    return filt_write(a, i + 1, (const u8 *)o, k, 0);
}
static int uu_write(archive *a, int i, uu_wr *s, const u8 *b, size_t n, int fin) {
    size_t L = s->b64 ? 57 : 45;
    if (!s->hdr) {
        const char *h = s->b64 ? "begin-base64 644 -\n" : "begin 644 -\n";
        if (filt_write(a, i + 1, (const u8 *)h, strlen(h), 0)) return ARCHIVE_FATAL;
        s->hdr = 1;
    }
    while (n) {
        size_t k = L - s->pn < n ? L - s->pn : n;
        memcpy(s->part + s->pn, b, k); s->pn += k; b += k; n -= k;
        if (s->pn == L) { if (uu_put_line(a, i, s, s->part, L)) return ARCHIVE_FATAL; s->pn = 0; }
    }
    if (fin) {
        if (s->pn && uu_put_line(a, i, s, s->part, s->pn)) return ARCHIVE_FATAL;
        s->pn = 0;
        const char *t = s->b64 ? "====\n" : "`\nend\n";
        return filt_write(a, i + 1, (const u8 *)t, strlen(t), 1);
    }
    return ARCHIVE_OK;
}

/* ------------------------------------------------------------------ lzip: escrita */
typedef struct { lzma_stream x; int hdr; size_t strip; u32 crc; u64 dsize, msize; } lz_wr;

static int lzip_init(lz_wr *g) {
    u64 opt[32];
    memset(opt, 0, sizeof opt);
    /* preset 6: dicionário de 8 MiB, lc 3 lp 0 pb 2 (os únicos que o lzip aceita) */
    if (lzma_lzma_preset(opt, 6) || lzma_alone_encoder(&g->x, opt)) return 0;
    g->strip = 13;                                  /* cabeçalho do .lzma que sai do alone_encoder */
    return 1;
}
static int lzip_out(archive *a, int i, lz_wr *g, const u8 *p, size_t n) {
    if (g->strip) { size_t k = g->strip < n ? g->strip : n; p += k; n -= k; g->strip -= k; }
    if (!n) return ARCHIVE_OK;
    g->msize += n;
    return filt_write(a, i + 1, p, n, 0);
}
static int lzip_write(archive *a, int i, lz_wr *g, const u8 *b, size_t n, int fin) {
    u8 out[65536];
    if (!g->hdr) {
        static const u8 h[6] = {'L', 'Z', 'I', 'P', 1, 23};   /* 2^23 = 8 MiB */
        if (filt_write(a, i + 1, h, 6, 0)) return ARCHIVE_FATAL;
        g->msize = 6; g->hdr = 1;
    }
    g->crc = (u32)crc32(g->crc, b, (unsigned)n); g->dsize += n;
    g->x.next_in = b; g->x.avail_in = n;
    for (;;) {
        g->x.next_out = out; g->x.avail_out = sizeof out;
        int r = lzma_code(&g->x, fin ? 3 : 0);
        size_t made = sizeof out - g->x.avail_out;
        if (made && lzip_out(a, i, g, out, made)) return ARCHIVE_FATAL;
        if (r == 1) break;
        if (r != 0) { a_err(a, E_IO, "lzip falhou"); return ARCHIVE_FATAL; }
        if (!fin && !g->x.avail_in) break;
    }
    if (fin) {
        u8 t[20];
        g->msize += 20;
        for (int k = 0; k < 4; k++) t[k] = (u8)(g->crc >> (8 * k));
        for (int k = 0; k < 8; k++) { t[4 + k] = (u8)(g->dsize >> (8 * k)); t[12 + k] = (u8)(g->msize >> (8 * k)); }
        return filt_write(a, i + 1, t, 20, 1);
    }
    return ARCHIVE_OK;
}
