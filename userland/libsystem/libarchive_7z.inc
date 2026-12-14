/*
 * mOS — leitor 7-Zip do libarchive (formato do 7zFormat.txt). Incluído por libarchive_mos.c depois dos leitores
 * de zip/cpio/ar.
 *
 * Fonte buscável sem filtro: lê o cabeçalho do fim com seek e os dados em sequência. Senão (pipe, .7z dentro de
 * gzip...) junta o fluxo inteiro na memória antes, porque o cabeçalho fica no fim.
 * Cabeçalho comprimido (kEncodedHeader) e o normal; pastas com Copy, LZMA, LZMA2, Deflate, BZip2 e, na frente do
 * LZMA/LZMA2, os filtros BCJ (x86, PPC, IA64, ARM, ARMT, SPARC, ARM64) e Delta (liblzma raw). Subfluxos sólidos,
 * CRC de cada um conferido, nomes UTF-16, tempos, atributos (o modo Unix do p7zip/libarchive no alto), pastas,
 * arquivos vazios e links simbólicos.
 * Não suportado (erro com mensagem): AES (zip criptografado), BCJ2, PPMd, ARM64 fora do liblzma, multivolume.
 */

/* liblzma: cadeia de filtros crua */
typedef struct { u64 id; void *options; } lzma_filter_t;
int lzma_raw_decoder(lzma_stream *s, const lzma_filter_t *filters);
int lzma_properties_decode(lzma_filter_t *f, const void *alloc, const u8 *props, size_t n);

enum { C7_COPY = 1, C7_LZMA, C7_DEFLATE, C7_BZIP2 };
typedef struct { u8 id[16]; int idn; u32 nin, nout; const u8 *props; u32 nprops; } s7coder;
typedef struct {
    int nc; s7coder c[8];
    u32 nbind; u64 bin[8], bout[8];
    u32 npk; u64 pk[8];
    u32 nout, nin;
    u64 unpack[16];
    int crc_def; u32 crc;
    u32 first_pack, nsub;
} s7fold;
typedef struct {
    u64 packpos; u32 npack; u64 *packsz;
    u32 nfold; s7fold *f;
    u32 nsub; u64 *subsz; u8 *subdef; u32 *subcrc;
} s7str;
typedef struct { char *name; u8 es, ef, anti, adef, mdef, adt, cdef; u32 attr; u64 mt, at, ct; } s7file;
typedef struct {
    int kind; lzma_stream x; z_stream z; bz_stream bz; int on;
} s7dec;
typedef struct {
    s7str st;
    u32 nfiles; s7file *files;
    u8 *hdr;                                        /* o cabeçalho decodificado (os coders apontam para dentro) */
    u8 *mem; size_t memn; int memmode;
    u32 fi, sub, fold; u32 fold_left; int fold_on;
    s7dec dec; u64 out_left;
    u64 pk_abs, pk_left;                            /* o fluxo empacotado da pasta atual */
    u64 eleft; u32 ecrc, ecrc_want; int ecrc_def;
} s7st;

/* --- cursor sobre o cabeçalho */
typedef struct { const u8 *p, *e; int bad; } s7cur;
static u32 s7b(s7cur *c) { if (c->p >= c->e) { c->bad = 1; return 0; } return *c->p++; }
static u64 s7n(s7cur *c) {
    u32 f = s7b(c), mask = 0x80;
    u64 v = 0;
    for (int i = 0; i < 8; i++) {
        if (!(f & mask)) { v |= (u64)(f & (mask - 1)) << (8 * i); return v; }
        v |= (u64)s7b(c) << (8 * i);
        mask >>= 1;
    }
    return v;
}
static u32 s7u32(s7cur *c) { u32 v = 0; for (int i = 0; i < 4; i++) v |= s7b(c) << (8 * i); return v; }
static u64 s7u64(s7cur *c) { u64 v = 0; for (int i = 0; i < 8; i++) v |= (u64)s7b(c) << (8 * i); return v; }
static void s7skip(s7cur *c, u64 n) { if ((u64)(c->e - c->p) < n) { c->bad = 1; c->p = c->e; } else c->p += n; }
/* vetor de bits (MSB primeiro) */
static void s7bits(s7cur *c, u8 *v, u32 n) { u32 b = 0, m = 0; for (u32 i = 0; i < n; i++) { if (!m) { b = s7b(c); m = 0x80; } v[i] = !!(b & m); m >>= 1; } }
static void s7defs(s7cur *c, u8 *v, u32 n) { if (s7b(c)) memset(v, 1, n); else s7bits(c, v, n); }

static void s7str_free(s7str *s) { free(s->packsz); free(s->f); free(s->subsz); free(s->subdef); free(s->subcrc); memset(s, 0, sizeof *s); }

static int s7_folder(s7cur *c, s7fold *f) {
    memset(f, 0, sizeof *f);
    u64 nc = s7n(c);
    if (!nc || nc > 8) return -1;
    f->nc = (int)nc;
    for (int i = 0; i < f->nc; i++) {
        s7coder *k = &f->c[i];
        u32 fl = s7b(c);
        k->idn = fl & 15;
        if (fl & 0x80) return -1;
        for (int j = 0; j < k->idn; j++) k->id[j] = (u8)s7b(c);
        if (fl & 0x10) { k->nin = (u32)s7n(c); k->nout = (u32)s7n(c); } else k->nin = k->nout = 1;
        if (k->nin > 8 || k->nout > 8) return -1;
        if (fl & 0x20) { u64 n = s7n(c); if (n > 1 << 20) return -1; k->props = c->p; k->nprops = (u32)n; s7skip(c, n); }
        f->nin += k->nin; f->nout += k->nout;
    }
    if (!f->nout || f->nout > 16 || f->nin > 16) return -1;
    f->nbind = f->nout - 1;
    if (f->nbind > 8) return -1;
    for (u32 i = 0; i < f->nbind; i++) { f->bin[i] = s7n(c); f->bout[i] = s7n(c); }
    if (f->nin < f->nbind) return -1;
    f->npk = f->nin - f->nbind;
    if (f->npk > 8) return -1;
    if (f->npk == 1) {
        for (u64 i = 0; i < f->nin; i++) {
            int bound = 0;
            for (u32 j = 0; j < f->nbind; j++) if (f->bin[j] == i) bound = 1;
            if (!bound) { f->pk[0] = i; break; }
        }
    } else for (u32 i = 0; i < f->npk; i++) f->pk[i] = s7n(c);
    return c->bad ? -1 : 0;
}

static int s7_streams(s7cur *c, s7str *s) {
    u32 t = s7b(c);
    if (t == 0x06) {                                /* PackInfo */
        s->packpos = s7n(c);
        u64 np = s7n(c);
        if (np > 1u << 20) return -1;
        s->npack = (u32)np;
        s->packsz = calloc(np + 1, sizeof(u64));
        if (!s->packsz) return -1;
        for (;;) {
            t = s7b(c);
            if (t == 0 || c->bad) break;
            if (t == 0x09) for (u32 i = 0; i < s->npack; i++) s->packsz[i] = s7n(c);
            else if (t == 0x0a) { u8 *d = calloc(np + 1, 1); if (!d) return -1; s7defs(c, d, s->npack); for (u32 i = 0; i < s->npack; i++) if (d[i]) s7u32(c); free(d); }
            else return -1;
        }
        t = s7b(c);
    }
    if (t == 0x07) {                                /* UnpackInfo */
        if (s7b(c) != 0x0b) return -1;
        u64 nf = s7n(c);
        if (nf > 1u << 20) return -1;
        s->nfold = (u32)nf;
        s->f = calloc(nf + 1, sizeof(s7fold));
        if (!s->f) return -1;
        if (s7b(c)) return -1;                      /* External */
        u32 fp = 0;
        for (u32 i = 0; i < s->nfold; i++) { if (s7_folder(c, &s->f[i])) return -1; s->f[i].first_pack = fp; fp += s->f[i].npk; s->f[i].nsub = 1; }
        if (s7b(c) != 0x0c) return -1;
        for (u32 i = 0; i < s->nfold; i++) for (u32 j = 0; j < s->f[i].nout; j++) s->f[i].unpack[j] = s7n(c);
        for (;;) {
            t = s7b(c);
            if (t == 0 || c->bad) break;
            if (t == 0x0a) {
                u8 *d = calloc(nf + 1, 1);
                if (!d) return -1;
                s7defs(c, d, s->nfold);
                for (u32 i = 0; i < s->nfold; i++) if (d[i]) { s->f[i].crc_def = 1; s->f[i].crc = s7u32(c); }
                free(d);
            } else return -1;
        }
        t = s7b(c);
    }
    /* tamanho final de uma pasta: a saída que não está ligada a nenhum coder */
#define S7_FSIZE(F) ({ u64 _r = 0; for (u32 _o = 0; _o < (F)->nout; _o++) { int _b = 0; for (u32 _j = 0; _j < (F)->nbind; _j++) if ((F)->bout[_j] == _o) _b = 1; if (!_b) { _r = (F)->unpack[_o]; break; } } _r; })
    if (t == 0x08) {                                /* SubStreamsInfo */
        t = s7b(c);
        if (t == 0x0d) { for (u32 i = 0; i < s->nfold; i++) { u64 k = s7n(c); if (k > 1u << 24) return -1; s->f[i].nsub = (u32)k; } t = s7b(c); }
        u64 tot = 0;
        for (u32 i = 0; i < s->nfold; i++) tot += s->f[i].nsub;
        if (tot > 1u << 24) return -1;
        s->nsub = (u32)tot;
        s->subsz = calloc(tot + 1, sizeof(u64)); s->subdef = calloc(tot + 1, 1); s->subcrc = calloc(tot + 1, sizeof(u32));
        if (!s->subsz || !s->subdef || !s->subcrc) return -1;
        u32 k = 0;
        for (u32 i = 0; i < s->nfold; i++) {
            u64 sum = 0, fs = S7_FSIZE(&s->f[i]);
            if (!s->f[i].nsub) continue;
            for (u32 j = 0; j + 1 < s->f[i].nsub; j++) { u64 v = t == 0x09 ? s7n(c) : 0; s->subsz[k++] = v; sum += v; }
            if (sum > fs) return -1;
            s->subsz[k++] = fs - sum;
        }
        if (t == 0x09) t = s7b(c);
        /* CRCs: as pastas de 1 subfluxo com CRC já têm o delas */
        u32 nd = 0;
        for (u32 i = 0; i < s->nfold; i++) if (!(s->f[i].nsub == 1 && s->f[i].crc_def)) nd += s->f[i].nsub;
        u8 *d = calloc(nd + 1, 1);
        u32 *v = calloc(nd + 1, sizeof(u32));
        if (!d || !v) { free(d); free(v); return -1; }
        while (t != 0 && !c->bad) {
            if (t == 0x0a) { s7defs(c, d, nd); for (u32 i = 0; i < nd; i++) if (d[i]) v[i] = s7u32(c); }
            else { free(d); free(v); return -1; }
            t = s7b(c);
        }
        k = 0;
        u32 q = 0;
        for (u32 i = 0; i < s->nfold; i++) {
            if (s->f[i].nsub == 1 && s->f[i].crc_def) { s->subdef[k] = 1; s->subcrc[k] = s->f[i].crc; k++; continue; }
            for (u32 j = 0; j < s->f[i].nsub; j++, k++, q++) { s->subdef[k] = d[q]; s->subcrc[k] = v[q]; }
        }
        free(d); free(v);
        t = s7b(c);
    } else if (s->nfold) {                          /* sem SubStreamsInfo: um subfluxo por pasta */
        s->nsub = s->nfold;
        s->subsz = calloc(s->nfold + 1, sizeof(u64)); s->subdef = calloc(s->nfold + 1, 1); s->subcrc = calloc(s->nfold + 1, sizeof(u32));
        if (!s->subsz || !s->subdef || !s->subcrc) return -1;
        for (u32 i = 0; i < s->nfold; i++) { s->subsz[i] = S7_FSIZE(&s->f[i]); s->subdef[i] = (u8)s->f[i].crc_def; s->subcrc[i] = s->f[i].crc; }
    }
    return t == 0 && !c->bad ? 0 : -1;
}

/* --- decodificador de uma pasta */
static int s7id(const s7coder *k, const char *id, int n) { return k->idn == n && !memcmp(k->id, id, (size_t)n); }
static void s7dec_end(s7dec *d) {
    if (!d->on) return;
    if (d->kind == C7_LZMA) lzma_end(&d->x);
    else if (d->kind == C7_DEFLATE) cz_raw_end(&d->z, 0);
    else if (d->kind == C7_BZIP2) BZ2_bzDecompressEnd(&d->bz);
    d->on = 0;
}
static int s7dec_init(archive *a, s7dec *d, const s7fold *f) {
    memset(d, 0, sizeof *d);
    if (f->npk != 1) { a_err(a, E_NOTSUP, "7-Zip: pasta com %u fluxos empacotados (BCJ2?) não suportada no mOS", f->npk); return -1; }
    /* a cadeia: do coder da saída final até o que lê o fluxo empacotado */
    int order[8], no = 0;
    u64 outi = 0;
    for (u32 o = 0; o < f->nout; o++) { int b = 0; for (u32 j = 0; j < f->nbind; j++) if (f->bout[j] == o) b = 1; if (!b) { outi = o; break; } }
    for (;;) {
        u32 base_out = 0, base_in = 0;
        int ci = -1;
        for (int i = 0; i < f->nc; i++) { if (outi >= base_out && outi < base_out + f->c[i].nout) { ci = i; break; } base_out += f->c[i].nout; base_in += f->c[i].nin; }
        if (ci < 0 || no >= 8 || f->c[ci].nin != 1 || f->c[ci].nout != 1) { a_err(a, E_NOTSUP, "7-Zip: pasta com coders encadeados de forma não suportada"); return -1; }
        order[no++] = ci;
        u64 ini = base_in;
        int nxt = -1;
        for (u32 j = 0; j < f->nbind; j++) if (f->bin[j] == ini) nxt = (int)j;
        if (nxt < 0) break;                         /* entrada empacotada: fim da cadeia */
        outi = f->bout[nxt];
    }
    const s7coder *last = &f->c[order[no - 1]];
    if (no == 1 && (s7id(last, "\x00", 1) || last->idn == 0)) { d->kind = C7_COPY; d->on = 1; return 0; }
    if (no == 1 && s7id(last, "\x04\x01\x08", 3)) { if (!cz_raw_begin(&d->z, 0)) return -1; d->kind = C7_DEFLATE; d->on = 1; return 0; }
    if (no == 1 && s7id(last, "\x04\x02\x02", 3)) { if (BZ2_bzDecompressInit(&d->bz, 0, 0)) return -1; d->kind = C7_BZIP2; d->on = 1; return 0; }
    lzma_filter_t fl[9];
    for (int i = 0; i < no; i++) {
        const s7coder *k = &f->c[order[i]];
        u64 id;
        if (s7id(k, "\x03\x01\x01", 3)) id = 0x4000000000000001ULL;
        else if (s7id(k, "\x21", 1)) id = 0x21;
        else if (s7id(k, "\x03", 1)) id = 0x03;
        else if (s7id(k, "\x03\x03\x01\x03", 4)) id = 0x04;
        else if (s7id(k, "\x03\x03\x02\x05", 4)) id = 0x05;
        else if (s7id(k, "\x03\x03\x04\x01", 4)) id = 0x06;
        else if (s7id(k, "\x03\x03\x05\x01", 4)) id = 0x07;
        else if (s7id(k, "\x03\x03\x07\x01", 4)) id = 0x08;
        else if (s7id(k, "\x03\x03\x08\x05", 4)) id = 0x09;
        else if (s7id(k, "\x0a", 1)) id = 0x0a;
        else {
            const char *nm = s7id(k, "\x06\xf1\x07\x01", 4) ? "AES (criptografado)" : s7id(k, "\x03\x03\x01\x1b", 4) ? "BCJ2" :
                             s7id(k, "\x03\x04\x01", 3) ? "PPMd" : "desconhecido";
            if (s7id(k, "\x06\xf1\x07\x01", 4)) a->enc_seen = 1;
            a_err(a, E_NOTSUP, "7-Zip: método %s não suportado no mOS", nm);
            for (int j = 0; j < i; j++) free(fl[j].options);
            return -1;
        }
        fl[i].id = id; fl[i].options = 0;
        if (lzma_properties_decode(&fl[i], 0, k->props, k->nprops)) {
            for (int j = 0; j < i; j++) free(fl[j].options);
            a_err(a, E_FTYPE, "7-Zip: propriedades do método inválidas");
            return -1;
        }
    }
    fl[no].id = (u64)-1; fl[no].options = 0;
    int r = lzma_raw_decoder(&d->x, fl);
    for (int j = 0; j < no; j++) free(fl[j].options);
    if (r) { a_err(a, E_NOTSUP, "7-Zip: cadeia de filtros não aceita pelo liblzma (%d)", r); return -1; }
    d->kind = C7_LZMA; d->on = 1;
    return 0;
}
/* roda o decodificador; 1 = fim do fluxo */
static int s7dec_run(s7dec *d, const u8 *in, size_t n, size_t *used, u8 *out, size_t room, size_t *made) {
    if (d->kind == C7_COPY) { size_t k = n < room ? n : room; memcpy(out, in, k); *used = *made = k; return 0; }
    if (d->kind == C7_LZMA) {
        d->x.next_in = in; d->x.avail_in = n; d->x.next_out = out; d->x.avail_out = room;
        int r = lzma_code(&d->x, 0);
        *used = n - d->x.avail_in; *made = room - d->x.avail_out;
        return r == 1 ? 1 : (r == 0 || (r == 10 && (*used || *made))) ? 0 : -1;
    }
    if (d->kind == C7_DEFLATE) {
        d->z.next_in = in; d->z.avail_in = (unsigned)(n > 0x40000000 ? 0x40000000 : n);
        d->z.next_out = out; d->z.avail_out = (unsigned)(room > 0x40000000 ? 0x40000000 : room);
        unsigned ai = d->z.avail_in, ao = d->z.avail_out;
        int r = inflate(&d->z, 0);
        *used = ai - d->z.avail_in; *made = ao - d->z.avail_out;
        return r == 1 ? 1 : (r == 0 || (r == -5 && (*used || *made))) ? 0 : -1;
    }
    d->bz.next_in = (char *)in; d->bz.avail_in = (unsigned)(n > 0x40000000 ? 0x40000000 : n);
    d->bz.next_out = (char *)out; d->bz.avail_out = (unsigned)(room > 0x40000000 ? 0x40000000 : room);
    unsigned ai = d->bz.avail_in, ao = d->bz.avail_out;
    int r = BZ2_bzDecompress(&d->bz);
    *used = ai - d->bz.avail_in; *made = ao - d->bz.avail_out;
    return r == 4 ? 1 : r == 0 ? 0 : -1;
}

/* --- acesso à fonte */
static int s7_ra(archive *a, s7st *s, u64 off, u8 *buf, size_t n) {
    if (s->memmode) { if (off > s->memn || n > s->memn - off) return -1; memcpy(buf, s->mem + off, n); return 0; }
    if (lev0_seek(a, (i64)off)) return -1;
    while (n) {
        const u8 *p;
        size_t k = rpeek(a, n < 65536 ? n : 65536, &p);
        if (k == (size_t)-1 || !k) return -1;
        if (k > n) k = n;
        memcpy(buf, p, k); rconsume(a, k); buf += k; n -= k;
    }
    return 0;
}
static u64 s7_packabs(s7st *s, u32 pk) { u64 o = 32 + s->st.packpos; for (u32 i = 0; i < pk && i < s->st.npack; i++) o += s->st.packsz[i]; return o; }

/* decodifica a pasta fi do conjunto st inteira na memória (cabeçalho comprimido) */
static u8 *s7_decode_mem(archive *a, s7st *s, s7str *st, u32 fi, size_t *outn) {
    s7fold *f = &st->f[fi];
    u64 osz = S7_FSIZE(f), pab = 32 + st->packpos;
    for (u32 i = 0; i < f->first_pack && i < st->npack; i++) pab += st->packsz[i];
    u64 psz = f->first_pack < st->npack ? st->packsz[f->first_pack] : 0;
    if (osz > (256u << 20) || psz > (256u << 20)) return 0;
    u8 *in = malloc((size_t)psz + 1), *out = malloc((size_t)osz + 1);
    s7dec d;
    if (!in || !out || s7_ra(a, s, pab, in, (size_t)psz) || s7dec_init(a, &d, f)) { free(in); free(out); return 0; }
    size_t ip = 0, op = 0;
    while (op < osz) {
        size_t u, m;
        int r = s7dec_run(&d, in + ip, (size_t)psz - ip, &u, out + op, (size_t)osz - op, &m);
        ip += u; op += m;
        if (r < 0 || (r == 0 && !u && !m) || (r == 1 && op < osz)) break;
    }
    s7dec_end(&d);
    free(in);
    if (op != osz || (f->crc_def && (u32)crc32(0, out, (unsigned)osz) != f->crc)) { free(out); return 0; }
    *outn = (size_t)osz;
    return out;
}

static void s7_free(archive *a) {
    s7st *s = a->s7;
    if (!s) return;
    s7dec_end(&s->dec);
    s7str_free(&s->st);
    for (u32 i = 0; i < s->nfiles; i++) free(s->files[i].name);
    free(s->files); free(s->hdr); free(s->mem);
    free(s);
    a->s7 = 0;
}

static int s7_files(s7cur *c, s7st *s) {
    u64 nf = s7n(c);
    if (nf > 1u << 24) return -1;
    s->nfiles = (u32)nf;
    s->files = calloc(nf + 1, sizeof(s7file));
    if (!s->files) return -1;
    u8 *v = calloc(nf + 1, 1);
    if (!v) return -1;
    u32 nempty = 0;
    for (;;) {
        u32 t = s7b(c);
        if (t == 0 || c->bad) break;
        u64 sz = s7n(c);
        if (sz > (u64)(c->e - c->p)) { free(v); return -1; }
        s7cur q = {c->p, c->p + sz, 0};
        c->p += sz;
        if (t == 0x0e) { s7bits(&q, v, s->nfiles); nempty = 0; for (u32 i = 0; i < s->nfiles; i++) { s->files[i].es = v[i]; nempty += v[i]; } }
        else if (t == 0x0f || t == 0x10) {
            s7bits(&q, v, nempty);
            for (u32 i = 0, k = 0; i < s->nfiles; i++) if (s->files[i].es) { if (t == 0x0f) s->files[i].ef = v[k]; else s->files[i].anti = v[k]; k++; }
        } else if (t == 0x11) {
            if (s7b(&q)) { free(v); return -1; }
            for (u32 i = 0; i < s->nfiles; i++) {
                sbuf b = {0};
                for (;;) {
                    u32 ch = s7b(&q) | s7b(&q) << 8;
                    if (q.bad || !ch) break;
                    if (ch >= 0xd800 && ch < 0xdc00) { u32 lo = s7b(&q) | s7b(&q) << 8; ch = 0x10000 + ((ch - 0xd800) << 10) + (lo - 0xdc00); }
                    u8 o[4]; int n = 0;
                    if (ch < 0x80) o[n++] = (u8)ch;
                    else if (ch < 0x800) { o[n++] = (u8)(0xc0 | ch >> 6); o[n++] = (u8)(0x80 | (ch & 63)); }
                    else if (ch < 0x10000) { o[n++] = (u8)(0xe0 | ch >> 12); o[n++] = (u8)(0x80 | (ch >> 6 & 63)); o[n++] = (u8)(0x80 | (ch & 63)); }
                    else { o[n++] = (u8)(0xf0 | ch >> 18); o[n++] = (u8)(0x80 | (ch >> 12 & 63)); o[n++] = (u8)(0x80 | (ch >> 6 & 63)); o[n++] = (u8)(0x80 | (ch & 63)); }
                    sb_add(&b, o, (size_t)n);
                }
                sb_add(&b, "", 1);
                s->files[i].name = b.s;
            }
        } else if (t == 0x12 || t == 0x13 || t == 0x14) {
            s7defs(&q, v, s->nfiles);
            if (s7b(&q)) continue;                  /* External: não usado na prática */
            for (u32 i = 0; i < s->nfiles; i++) {
                if (!v[i]) continue;
                u64 tm = s7u64(&q);
                s7file *F = &s->files[i];
                if (t == 0x14) { F->mt = tm; F->mdef = 1; } else if (t == 0x13) { F->at = tm; F->adt = 1; } else { F->ct = tm; F->cdef = 1; }
            }
        } else if (t == 0x15) {
            s7defs(&q, v, s->nfiles);
            if (s7b(&q)) continue;
            for (u32 i = 0; i < s->nfiles; i++) if (v[i]) { s->files[i].attr = s7u32(&q); s->files[i].adef = 1; }
        }
        /* kStartPos, kDummy, kComment e o resto: pulados pelo tamanho */
    }
    free(v);
    return c->bad ? -1 : 0;
}

/* abre o arquivo: assinatura, cabeçalho (comprimido ou não), listas */
static int s7_open(archive *a) {
    s7st *s = calloc(1, sizeof *s);
    if (!s) return -1;
    a->s7 = s;
    if (!(a->nlev == 1 && src_seekable(a))) {      /* sem seek: o fluxo inteiro na memória */
        s->memmode = 1;
        size_t cap = 1 << 20;
        s->mem = malloc(cap);
        for (;;) {
            const u8 *p;
            size_t k = rpeek(a, 65536, &p);
            if (k == (size_t)-1) return -1;
            if (!k) break;
            if (s->memn + k > cap) { while (s->memn + k > cap) cap *= 2; u8 *g = realloc(s->mem, cap); if (!g) return -1; s->mem = g; }
            memcpy(s->mem + s->memn, p, k); s->memn += k;
            rconsume(a, k);
        }
    }
    u8 sh[32];
    if (s7_ra(a, s, 0, sh, 32) || memcmp(sh, "7z\xbc\xaf\x27\x1c", 6)) { a_err(a, E_FTYPE, "7-Zip: assinatura inválida"); return -1; }
    if ((u32)crc32(0, sh + 12, 20) != rd32(sh + 8)) { a_err(a, E_FTYPE, "7-Zip: CRC do cabeçalho inicial não confere"); return -1; }
    u64 noff = rd64(sh + 12), nsz = rd64(sh + 20);
    u32 ncrc = rd32(sh + 28);
    if (!nsz) { s->nfiles = 0; return 0; }          /* arquivo vazio */
    if (nsz > (256u << 20)) { a_err(a, E_FTYPE, "7-Zip: cabeçalho grande demais"); return -1; }
    u8 *h = malloc((size_t)nsz);
    if (!h || s7_ra(a, s, 32 + noff, h, (size_t)nsz)) { free(h); a_err(a, E_FTYPE, "7-Zip: cabeçalho truncado"); return -1; }
    if ((u32)crc32(0, h, (unsigned)nsz) != ncrc) { free(h); a_err(a, E_FTYPE, "7-Zip: CRC do cabeçalho não confere"); return -1; }
    size_t hn = (size_t)nsz;
    for (int depth = 0; depth < 4 && h[0] == 0x17; depth++) {   /* kEncodedHeader */
        s7cur c = {h + 1, h + hn, 0};
        s7str es = {0};
        if (s7_streams(&c, &es) || !es.nfold) { s7str_free(&es); free(h); a_err(a, E_FTYPE, "7-Zip: cabeçalho comprimido inválido"); return -1; }
        size_t on;
        u8 *d = s7_decode_mem(a, s, &es, 0, &on);
        s7str_free(&es);
        free(h);
        if (!d) { if (!a->has_err) a_err(a, E_FTYPE, "7-Zip: não foi possível descomprimir o cabeçalho"); return -1; }
        h = d; hn = on;
    }
    s->hdr = h;
    s7cur c = {h, h + hn, 0};
    if (s7b(&c) != 0x01) { a_err(a, E_FTYPE, "7-Zip: cabeçalho inválido"); return -1; }
    u32 t = s7b(&c);
    if (t == 0x02) {                                /* ArchiveProperties */
        for (;;) { u32 pt = s7b(&c); if (!pt || c.bad) break; s7skip(&c, s7n(&c)); }
        t = s7b(&c);
    }
    if (t == 0x03) { s7str x = {0}; int r = s7_streams(&c, &x); s7str_free(&x); if (r) goto bad; t = s7b(&c); }
    if (t == 0x04) { if (s7_streams(&c, &s->st)) goto bad; t = s7b(&c); }
    if (t == 0x05) { if (s7_files(&c, s)) goto bad; t = s7b(&c); }
    if (t != 0 || c.bad) goto bad;
    s->fold = (u32)-1;
    return 0;
bad:
    a_err(a, E_FTYPE, "7-Zip: cabeçalho inválido");
    return -1;
}

/* entrada do fluxo empacotado da pasta atual */
static size_t s7_in(archive *a, s7st *s, const u8 **p) {
    if (!s->pk_left) return 0;
    if (s->memmode) {
        if (s->pk_abs >= s->memn) return 0;
        size_t k = s->memn - (size_t)s->pk_abs;
        if (k > s->pk_left) k = (size_t)s->pk_left;
        *p = s->mem + s->pk_abs;
        return k;
    }
    size_t k = rpeek(a, 1, p);
    if (k == (size_t)-1) return (size_t)-1;
    if (k > s->pk_left) k = (size_t)s->pk_left;
    return k;
}
static void s7_eat(archive *a, s7st *s, size_t n) { s->pk_abs += n; s->pk_left -= n; if (!s->memmode) rconsume(a, n); }

static int s7_start_folder(archive *a, s7st *s, u32 fi) {
    s7dec_end(&s->dec);
    s7fold *f = &s->st.f[fi];
    if (s7dec_init(a, &s->dec, f)) return -1;
    s->fold = fi;
    s->out_left = S7_FSIZE(f);
    s->pk_abs = s7_packabs(s, f->first_pack);
    s->pk_left = f->first_pack < s->st.npack ? s->st.packsz[f->first_pack] : 0;
    if (!s->memmode && lev0_seek(a, (i64)s->pk_abs)) { a_err(a, E_IO, "7-Zip: seek falhou"); return -1; }
    return 0;
}

/* dados da entrada atual (dmode 7) */
static la_ssize s7_read(archive *a, u8 *out, size_t n) {
    s7st *s = a->s7;
    size_t done = 0;
    while (done < n && s->eleft) {
        const u8 *p = 0;
        size_t av = s7_in(a, s, &p);
        if (av == (size_t)-1) return ARCHIVE_FATAL;
        size_t room = n - done;
        if (room > s->eleft) room = (size_t)s->eleft;
        size_t u = 0, m = 0;
        int r = s7dec_run(&s->dec, av ? p : (const u8 *)"", av, &u, out + done, room, &m);
        if (r < 0) { a_err(a, E_FTYPE, "7-Zip: dados comprimidos inválidos"); return ARCHIVE_FATAL; }
        s7_eat(a, s, u);
        if (s->ecrc_def) s->ecrc = (u32)crc32(s->ecrc, out + done, (unsigned)m);
        done += m; s->eleft -= m; s->out_left -= m < s->out_left ? m : s->out_left;
        if (!u && !m) { a_err(a, E_FTYPE, "7-Zip: dados truncados"); return ARCHIVE_FATAL; }
        if (r == 1 && s->eleft) { a_err(a, E_FTYPE, "7-Zip: dados terminam antes do tamanho"); return ARCHIVE_FATAL; }
    }
    if (!s->eleft) {
        a->dmode = 0;
        if (s->ecrc_def && s->ecrc != s->ecrc_want) { a_err(a, E_FTYPE, "7-Zip: CRC não confere (0x%x, devia ser 0x%x)", s->ecrc, s->ecrc_want); return ARCHIVE_FATAL; }
    }
    return (la_ssize)done;
}

static i64 s7_ft(u64 ft, long *ns) { *ns = (long)(ft % 10000000) * 100; return (i64)(ft / 10000000) - 11644473600LL; }

static int read_7z(archive *a, archive_entry *e) {
    if (!a->s7 && s7_open(a)) return ARCHIVE_FATAL;
    s7st *s = a->s7;
    if (s->fi >= s->nfiles) return ARCHIVE_EOF;
    s7file *F = &s->files[s->fi++];
    archive_entry_clear(e);
    archive_entry_set_pathname(e, F->name ? F->name : "");
    int dir = (F->es && !F->ef) || (F->adef && (F->attr & 0x10));
    u32 mode;
    if (F->adef && (F->attr & 0x8000)) mode = F->attr >> 16;
    else mode = dir ? (AE_IFDIR | 0755) : (AE_IFREG | ((F->adef && (F->attr & 1)) ? 0444 : 0644));
    if (!(mode & AE_IFMT)) mode |= dir ? AE_IFDIR : AE_IFREG;
    if (dir && (mode & AE_IFMT) != AE_IFDIR) mode = (mode & 07777) | AE_IFDIR;
    archive_entry_set_mode(e, mode);
    long ns;
    if (F->mdef) { i64 t = s7_ft(F->mt, &ns); archive_entry_set_mtime(e, t, ns); }
    if (F->adt) { i64 t = s7_ft(F->at, &ns); archive_entry_set_atime(e, t, ns); }
    if (F->cdef) { i64 t = s7_ft(F->ct, &ns); archive_entry_set_birthtime(e, t, ns); }
    a->doff = 0; a->pad = 0;
    if (F->es) { archive_entry_set_size(e, 0); a->dmode = 0; return ARCHIVE_OK; }
    /* próximo subfluxo: troca de pasta quando a atual acabou */
    while (!s->fold_left || s->fold == (u32)-1) {
        u32 nf = s->fold == (u32)-1 ? 0 : s->fold + 1;
        while (nf < s->st.nfold && !s->st.f[nf].nsub) nf++;
        if (nf >= s->st.nfold) { a_err(a, E_FTYPE, "7-Zip: mais arquivos que fluxos"); return ARCHIVE_FATAL; }
        if (s7_start_folder(a, s, nf)) return ARCHIVE_FATAL;
        s->fold_left = s->st.f[nf].nsub;
    }
    if (s->sub >= s->st.nsub) { a_err(a, E_FTYPE, "7-Zip: mais arquivos que fluxos"); return ARCHIVE_FATAL; }
    u64 sz = s->st.subsz[s->sub];
    s->ecrc_def = s->st.subdef[s->sub]; s->ecrc_want = s->st.subcrc[s->sub]; s->ecrc = 0;
    s->sub++; s->fold_left--;
    s->eleft = sz;
    archive_entry_set_size(e, (i64)sz);
    a->dmode = sz ? 7 : 0;
    if ((mode & AE_IFMT) == AE_IFLNK) {             /* o destino do link é o conteúdo */
        if (sz > 65536) { a_err(a, E_FTYPE, "7-Zip: link simbólico grande demais"); return ARCHIVE_FATAL; }
        u8 *t = malloc((size_t)sz + 1);
        if (!t) return ARCHIVE_FATAL;
        la_ssize k = sz ? s7_read(a, t, (size_t)sz) : 0;
        if (k < 0 || (u64)k != sz) { free(t); return ARCHIVE_FATAL; }
        t[sz] = 0;
        archive_entry_set_symlink(e, (char *)t);
        archive_entry_set_size(e, 0);
        free(t);
        a->dmode = 0;
    }
    return ARCHIVE_OK;
}
