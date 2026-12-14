/*
 * mOS — formato xar do libarchive (o mesmo dos .pkg e do `xar` do macOS). Incluído por libarchive_mos.c depois do
 * escritor de zip, porque usa as funções de leitura (rpeek, rskip...) e as de escrita (wout, sbuf).
 *
 * Formato: cabeçalho de 28 bytes ("xar!", tamanho do cabeçalho, versão, TOC comprimido e descomprimido, algoritmo do
 * checksum do TOC, tudo big-endian), o TOC em XML comprimido com zlib e o heap. O checksum do TOC (sha1 ou md5) fica no
 * heap, no offset que o TOC diz.
 *
 * Leitura: TOC conferido pelo checksum; <file> aninhados com name (inclusive enctype base64), type (file, directory,
 * symlink, hardlink com link="id", fifo, character special, block special, socket), mode, uid, gid, user, group,
 * atime/mtime/ctime, link, device, flags (UserNoDump...SystemNoUnlink) e ea (xattrs); dados e eas em
 * application/octet-stream, x-gzip (zlib), x-bzip2, x-lzma e x-xz. As entradas saem na ordem do heap (as sem dados
 * primeiro, hard links por último), lidas em fluxo; se o heap não estiver em ordem, o resto do fluxo vai para a
 * memória. O checksum guardado de cada ea e, com o heap na memória, de cada dado é conferido (sha1 ou md5); no fluxo
 * os dados não são conferidos.
 * Escrita: como o libarchive (gzip nível 6, sha1 no TOC e nos dados), com as pastas que faltam criadas no TOC, hard
 * links com link="original"/link="id" e xattrs como ea. O heap fica na memória até o close (o TOC vem antes dele).
 */

/* ---------------------------------------------------------------- utilidades comuns aos formatos novos */
typedef struct { u8 b[128]; } cc_ctx;              /* CC_SHA1_CTX (96 bytes) e CC_MD5_CTX (92) do CommonCrypto */
int CC_SHA1_Init(void *c);
int CC_SHA1_Update(void *c, const void *d, u32 n);
int CC_SHA1_Final(u8 *md, void *c);
int CC_MD5_Init(void *c);
int CC_MD5_Update(void *c, const void *d, u32 n);
int CC_MD5_Final(u8 *md, void *c);
unsigned long adler32(unsigned long a, const u8 *b, unsigned n);

/* 1 = sha1 (20 bytes), 2 = md5 (16); devolve o tamanho */
static int la_digest(int alg, const u8 *p, size_t n, u8 *out) {
    cc_ctx c;
    if (alg == 1) { CC_SHA1_Init(&c); while (n) { u32 k = n > 0x40000000 ? 0x40000000 : (u32)n; CC_SHA1_Update(&c, p, k); p += k; n -= k; } CC_SHA1_Final(out, &c); return 20; }
    if (alg == 2) { CC_MD5_Init(&c); while (n) { u32 k = n > 0x40000000 ? 0x40000000 : (u32)n; CC_MD5_Update(&c, p, k); p += k; n -= k; } CC_MD5_Final(out, &c); return 16; }
    return 0;
}
static u32 la_be16(const u8 *p) { return (u32)p[0] << 8 | p[1]; }
static u32 la_be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static void la_hex(char *o, const u8 *p, int n) { static const char H[] = "0123456789abcdef"; for (int i = 0; i < n; i++) { o[2 * i] = H[p[i] >> 4]; o[2 * i + 1] = H[p[i] & 15]; } o[2 * n] = 0; }

/* dias desde 1970 <-> data civil (UTC) */
static i64 la_timegm(i64 y, int mo, int d, int h, int mi, int s) {
    i64 yy = y - (mo <= 2), era = (yy >= 0 ? yy : yy - 399) / 400, yoe = yy - era * 400, mp = (mo + 9) % 12, doy = (153 * mp + 2) / 5 + d - 1;
    i64 days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return days * 86400 + (i64)h * 3600 + mi * 60 + s;
}
static void la_gmtime(i64 t, int *Y, int *M, int *D, int *h, int *mi, int *s) {
    i64 days = t / 86400, rem = t % 86400;
    if (rem < 0) { rem += 86400; days--; }
    i64 z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
    u32 doe = (u32)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    i64 y = (i64)yoe + era * 400;
    u32 doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    *Y = (int)(y + (m <= 2)); *M = (int)m; *D = (int)d;
    *h = (int)(rem / 3600); *mi = (int)(rem / 60 % 60); *s = (int)(rem % 60);
}
/* "AAAA-MM-DDTHH:MM:SS[.fração][Z]" (o xar grava em UTC) */
static int la_isotime(const char *s, i64 *t) {
    if (!s) return -1;
    char *e;
    long y = strtol(s, &e, 10); if (*e != '-') return -1;
    long mo = strtol(e + 1, &e, 10); if (*e != '-') return -1;
    long d = strtol(e + 1, &e, 10);
    long h = 0, mi = 0, se = 0;
    if (*e == 'T' || *e == ' ') { h = strtol(e + 1, &e, 10); if (*e == ':') { mi = strtol(e + 1, &e, 10); if (*e == ':') se = strtol(e + 1, &e, 10); } }
    if (mo < 1 || mo > 12 || d < 1 || d > 31) return -1;
    *t = la_timegm(y, (int)mo, (int)d, (int)h, (int)mi, (int)se);
    return 0;
}

/* zlib (RFC 1950) por cima do deflate cru do compression_z.c */
static u8 *la_zlib_pack(const u8 *p, size_t n, size_t *outn) {
    z_stream z;
    if (!cz_raw_begin(&z, 1)) return 0;
    size_t cap = n + n / 8 + 64;
    u8 *o = malloc(cap);
    if (!o) { cz_raw_end(&z, 1); return 0; }
    o[0] = 0x78; o[1] = 0x9c;
    size_t pos = 2;
    z.next_in = p; z.avail_in = (unsigned)n;
    for (;;) {
        if (cap - pos < 1024) { u8 *g = realloc(o, cap * 2); if (!g) { free(o); cz_raw_end(&z, 1); return 0; } o = g; cap *= 2; }
        z.next_out = o + pos; z.avail_out = (unsigned)(cap - pos - 4);
        unsigned ao = z.avail_out;
        int r = deflate(&z, 4);                     /* Z_FINISH */
        pos += ao - z.avail_out;
        if (r == 1) break;
        if (r != 0 && r != -5) { free(o); cz_raw_end(&z, 1); return 0; }
    }
    cz_raw_end(&z, 1);
    u32 ad = (u32)adler32(1, p, (unsigned)n);
    o[pos] = (u8)(ad >> 24); o[pos + 1] = (u8)(ad >> 16); o[pos + 2] = (u8)(ad >> 8); o[pos + 3] = (u8)ad;
    *outn = pos + 4;
    return o;
}
/* descomprime um bloco inteiro: kind 0 cru, 1 zlib, 2 bzip2, 3 xz/lzma (detectado); want = tamanho esperado ou 0 */
static u8 *la_unpack(int kind, const u8 *p, size_t n, size_t want, size_t *outn) {
    size_t cap = want ? want : n * 4 + 256, pos = 0;
    u8 *o = malloc(cap + 1);
    if (!o) return 0;
    if (kind == 0) { memcpy(o, p, n); *outn = n; return o; }
    int ok = 0;
    if (kind == 1) {
        if (n < 2 || (p[0] & 15) != 8 || ((p[0] << 8 | p[1]) % 31)) { free(o); return 0; }
        z_stream z;
        if (!cz_raw_begin(&z, 0)) { free(o); return 0; }
        z.next_in = p + 2; z.avail_in = (unsigned)(n - 2);
        for (;;) {
            if (pos == cap) { u8 *g = realloc(o, cap * 2 + 1); if (!g) break; o = g; cap *= 2; }
            z.next_out = o + pos; z.avail_out = (unsigned)(cap - pos);
            unsigned ao = z.avail_out;
            int r = inflate(&z, 0);
            pos += ao - z.avail_out;
            if (r == 1) { ok = 1; break; }
            if (r != 0 || (ao == z.avail_out && !z.avail_in)) break;
        }
        cz_raw_end(&z, 0);
    } else if (kind == 2) {
        bz_stream b;
        memset(&b, 0, sizeof b);
        if (BZ2_bzDecompressInit(&b, 0, 0)) { free(o); return 0; }
        b.next_in = (char *)p; b.avail_in = (unsigned)n;
        for (;;) {
            if (pos == cap) { u8 *g = realloc(o, cap * 2 + 1); if (!g) break; o = g; cap *= 2; }
            b.next_out = (char *)o + pos; b.avail_out = (unsigned)(cap - pos);
            unsigned ao = b.avail_out;
            int r = BZ2_bzDecompress(&b);
            pos += ao - b.avail_out;
            if (r == 4) { ok = 1; break; }
            if (r != 0 || (ao == b.avail_out && !b.avail_in)) break;
        }
        BZ2_bzDecompressEnd(&b);
    } else {
        lzma_stream x;
        memset(&x, 0, sizeof x);
        int r = n >= 6 && !memcmp(p, "\xfd" "7zXZ\0", 6) ? lzma_stream_decoder(&x, (u64)-1, 0) : lzma_alone_decoder(&x, (u64)-1);
        if (r) { free(o); return 0; }
        x.next_in = p; x.avail_in = n;
        for (;;) {
            if (pos == cap) { u8 *g = realloc(o, cap * 2 + 1); if (!g) break; o = g; cap *= 2; }
            x.next_out = o + pos; x.avail_out = cap - pos;
            size_t ao = x.avail_out;
            r = lzma_code(&x, 3);                   /* LZMA_FINISH */
            pos += ao - x.avail_out;
            if (r == 1) { ok = 1; break; }
            if (r != 0 && !(r == 10 && ao != x.avail_out)) break;
        }
        lzma_end(&x);
    }
    if (!ok) { free(o); return 0; }
    o[pos] = 0;
    *outn = pos;
    return o;
}

/* ---------------------------------------------------------------- XML mínimo (TOC do xar) */
typedef struct xn { char *name, *text; char **at; int nat; struct xn *child, *next, *parent; } xn;
static void xn_free(xn *n) {
    while (n) {
        xn *nx = n->next;
        xn_free(n->child);
        for (int i = 0; i < 2 * n->nat; i++) free(n->at[i]);
        free(n->at); free(n->name); free(n->text); free(n);
        n = nx;
    }
}
/* &lt; &gt; &amp; &quot; &apos; &#n; &#xn; */
static char *xn_dec(const char *s, size_t n) {
    char *o = malloc(n * 4 + 1), *d = o;
    if (!o) return 0;
    for (size_t i = 0; i < n;) {
        if (s[i] != '&') { *d++ = s[i++]; continue; }
        size_t j = i + 1;
        while (j < n && j - i < 12 && s[j] != ';') j++;
        if (j >= n || s[j] != ';') { *d++ = s[i++]; continue; }
        const char *t = s + i + 1;
        size_t l = j - i - 1;
        u32 c = 0;
        if (l == 2 && !strncmp(t, "lt", 2)) c = '<';
        else if (l == 2 && !strncmp(t, "gt", 2)) c = '>';
        else if (l == 3 && !strncmp(t, "amp", 3)) c = '&';
        else if (l == 4 && !strncmp(t, "quot", 4)) c = '"';
        else if (l == 4 && !strncmp(t, "apos", 4)) c = '\'';
        else if (l > 1 && t[0] == '#') c = (u32)(t[1] == 'x' || t[1] == 'X' ? strtoull(t + 2, 0, 16) : strtoull(t + 1, 0, 10));
        if (!c) { *d++ = s[i++]; continue; }
        if (c < 0x80) *d++ = (char)c;
        else if (c < 0x800) { *d++ = (char)(0xc0 | c >> 6); *d++ = (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { *d++ = (char)(0xe0 | c >> 12); *d++ = (char)(0x80 | (c >> 6 & 63)); *d++ = (char)(0x80 | (c & 63)); }
        else { *d++ = (char)(0xf0 | c >> 18); *d++ = (char)(0x80 | (c >> 12 & 63)); *d++ = (char)(0x80 | (c >> 6 & 63)); *d++ = (char)(0x80 | (c & 63)); }
        i = j + 1;
    }
    *d = 0;
    return o;
}
static int xn_ws(char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }
static xn *xn_parse(const char *s, size_t n) {
    xn *root = calloc(1, sizeof *root), *cur = root;
    if (!root) return 0;
    size_t i = 0;
    while (i < n) {
        if (s[i] != '<') {
            size_t st = i;
            while (i < n && s[i] != '<') i++;
            int blank = 1;
            for (size_t k = st; k < i; k++) if (!xn_ws(s[k])) { blank = 0; break; }
            if (!blank && !cur->text) cur->text = xn_dec(s + st, i - st);
            continue;
        }
        if (i + 4 <= n && !strncmp(s + i, "<!--", 4)) { const char *e = strstr(s + i, "-->"); i = e ? (size_t)(e - s) + 3 : n; continue; }
        if (i + 9 <= n && !strncmp(s + i, "<![CDATA[", 9)) {
            const char *e = strstr(s + i + 9, "]]>");
            size_t l = e ? (size_t)(e - (s + i + 9)) : n - i - 9;
            if (!cur->text) cur->text = xstrndup(s + i + 9, l);
            i = e ? (size_t)(e - s) + 3 : n;
            continue;
        }
        if (i + 1 < n && (s[i + 1] == '?' || s[i + 1] == '!')) { while (i < n && s[i] != '>') i++; i++; continue; }
        if (i + 1 < n && s[i + 1] == '/') { while (i < n && s[i] != '>') i++; i++; if (cur->parent) cur = cur->parent; continue; }
        i++;
        size_t st = i;
        while (i < n && !xn_ws(s[i]) && s[i] != '>' && s[i] != '/') i++;
        xn *x = calloc(1, sizeof *x);
        if (!x) break;
        x->name = xstrndup(s + st, i - st);
        x->parent = cur;
        xn **pp = &cur->child;
        while (*pp) pp = &(*pp)->next;
        *pp = x;
        for (;;) {
            while (i < n && xn_ws(s[i])) i++;
            if (i >= n || s[i] == '>' || s[i] == '/') break;
            size_t a0 = i;
            while (i < n && s[i] != '=' && !xn_ws(s[i]) && s[i] != '>' && s[i] != '/') i++;
            char *an = xstrndup(s + a0, i - a0), *av = 0;
            while (i < n && xn_ws(s[i])) i++;
            if (i < n && s[i] == '=') {
                i++;
                while (i < n && xn_ws(s[i])) i++;
                if (i < n && (s[i] == '"' || s[i] == '\'')) {
                    char q = s[i++];
                    size_t b = i;
                    while (i < n && s[i] != q) i++;
                    av = xn_dec(s + b, i - b);
                    if (i < n) i++;
                }
            }
            char **g = realloc(x->at, sizeof(char *) * 2 * (size_t)(x->nat + 1));
            if (!g) { free(an); free(av); break; }
            x->at = g; x->at[2 * x->nat] = an; x->at[2 * x->nat + 1] = av ? av : strdup(""); x->nat++;
        }
        if (i < n && s[i] == '/') { while (i < n && s[i] != '>') i++; i++; continue; }
        i++;
        cur = x;
    }
    return root;
}
static const char *xn_attr(const xn *n, const char *a) { for (int i = 0; n && i < n->nat; i++) if (!strcmp(n->at[2 * i], a)) return n->at[2 * i + 1]; return 0; }
static xn *xn_kid(const xn *n, const char *name) { for (xn *c = n ? n->child : 0; c; c = c->next) if (!strcmp(c->name, name)) return c; return 0; }
static const char *xn_txt(const xn *n, const char *name) { xn *c = xn_kid(n, name); return c && c->text ? c->text : 0; }
static void xml_esc(sbuf *b, const char *s) {
    for (; s && *s; s++) {
        if (*s == '&') sb_str(b, "&amp;");
        else if (*s == '<') sb_str(b, "&lt;");
        else if (*s == '>') sb_str(b, "&gt;");
        else if (*s == '"') sb_str(b, "&quot;");
        else if ((u8)*s < 0x20 && *s != '\t' && *s != '\n') sb_fmt(b, "&#%d;", *s);
        else sb_add(b, s, 1);
    }
}

/* ================================================================ xar: leitura */
typedef struct { i64 off, len, size; int enc; int calg; u8 csum[20]; int has_csum; } xr_blob;   /* enc: 0 cru, 1 zlib, 2 bzip2, 3 lzma/xz */
typedef struct { char *name; xr_blob b; } xr_ea;
typedef struct {
    char *path; xn *node; int id, type, hard;      /* type: AE_IF*; hard: id do original */
    xr_blob data; int has_data;
    xr_ea *ea; int nea;
    i64 key; int idx;
} xr_file;
typedef struct {
    xn *toc;
    xr_file *f; int nf, cap, it;
    i64 base;                                       /* top_total no começo do heap */
    u8 *mem; size_t memn; int memmode;
} xr_st;

static int xr_enc(const xn *d) {
    xn *e = xn_kid(d, "encoding");
    const char *s = e ? xn_attr(e, "style") : 0;
    if (!s || !strcmp(s, "application/octet-stream")) return 0;
    if (strstr(s, "gzip") || strstr(s, "zlib")) return 1;
    if (strstr(s, "bzip2")) return 2;
    if (strstr(s, "lzma") || strstr(s, "xz")) return 3;
    return -1;
}
static void xr_blob_of(const xn *d, xr_blob *b) {
    memset(b, 0, sizeof *b);
    const char *t;
    b->off = (t = xn_txt(d, "offset")) ? strtoll(t, 0, 10) : -1;
    b->len = (t = xn_txt(d, "length")) ? strtoll(t, 0, 10) : 0;
    b->size = (t = xn_txt(d, "size")) ? strtoll(t, 0, 10) : b->len;
    b->enc = xr_enc(d);
    xn *c = xn_kid(d, "archived-checksum");
    const char *st = c ? xn_attr(c, "style") : 0;
    if (c && c->text && st) {
        b->calg = !strcmp(st, "sha1") ? 1 : !strcmp(st, "md5") ? 2 : 0;
        int want = b->calg == 1 ? 20 : b->calg == 2 ? 16 : 0;
        if (want && (int)strlen(c->text) == 2 * want) { for (int i = 0; i < want; i++) b->csum[i] = (u8)hexn((const u8 *)c->text + 2 * i, 2); b->has_csum = 1; }
    }
}
static int xr_type(const char *t) {
    if (!t || !strcmp(t, "file") || !strcmp(t, "hardlink")) return AE_IFREG;
    if (!strcmp(t, "directory")) return AE_IFDIR;
    if (!strcmp(t, "symlink")) return AE_IFLNK;
    if (!strcmp(t, "fifo")) return AE_IFIFO;
    if (!strcmp(t, "character special")) return AE_IFCHR;
    if (!strcmp(t, "block special")) return AE_IFBLK;
    if (!strcmp(t, "socket")) return AE_IFSOCK;
    return AE_IFREG;
}
static int xr_walk(xr_st *x, xn *parent, const char *prefix) {
    for (xn *c = parent->child; c; c = c->next) {
        if (strcmp(c->name, "file")) continue;
        xn *nm = xn_kid(c, "name");
        char *name = 0;
        if (nm && nm->text) {
            const char *enc = xn_attr(nm, "enctype");
            if (enc && !strcmp(enc, "base64")) { size_t l = strlen(nm->text); name = malloc(l + 1); if (name) name[b64_dec((u8 *)name, nm->text, l)] = 0; }
            else name = strdup(nm->text);
        }
        if (!name) name = strdup("");
        if (!name) return -1;
        size_t pl = strlen(prefix), ln = strlen(name);
        char *path = malloc(pl + ln + 2);
        if (!path) { free(name); return -1; }
        if (pl) { memcpy(path, prefix, pl); path[pl] = '/'; memcpy(path + pl + 1, name, ln + 1); }
        else memcpy(path, name, ln + 1);
        free(name);
        if (x->nf == x->cap) {
            int nc = x->cap ? x->cap * 2 : 64;
            xr_file *g = realloc(x->f, sizeof *g * (size_t)nc);
            if (!g) { free(path); return -1; }
            x->f = g; x->cap = nc;
        }
        xr_file *F = &x->f[x->nf];
        memset(F, 0, sizeof *F);
        F->path = path; F->node = c; F->idx = x->nf;
        const char *id = xn_attr(c, "id");
        F->id = id ? (int)strtol(id, 0, 10) : 0;
        xn *ty = xn_kid(c, "type");
        F->type = xr_type(ty ? ty->text : 0);
        if (ty && ty->text && !strcmp(ty->text, "hardlink")) {
            const char *l = xn_attr(ty, "link");
            if (l && strcmp(l, "original")) F->hard = (int)strtol(l, 0, 10);
        }
        xn *d = xn_kid(c, "data");
        if (d) { xr_blob_of(d, &F->data); F->has_data = F->data.off >= 0; }
        for (xn *e = c->child; e; e = e->next) {
            if (strcmp(e->name, "ea")) continue;
            xr_ea *g = realloc(F->ea, sizeof *g * (size_t)(F->nea + 1));
            if (!g) return -1;
            F->ea = g;
            const char *en = xn_txt(e, "name");
            g[F->nea].name = strdup(en ? en : "");
            xr_blob_of(e, &g[F->nea].b);
            F->nea++;
        }
        for (int i = 1; i < F->nea; i++) {            /* eas na ordem do heap */
            xr_ea t = F->ea[i];
            int j = i - 1;
            while (j >= 0 && F->ea[j].b.off > t.b.off) { F->ea[j + 1] = F->ea[j]; j--; }
            F->ea[j + 1] = t;
        }
        i64 k = F->has_data ? F->data.off : -1;
        for (int i = 0; i < F->nea; i++) if (F->ea[i].b.off >= 0 && (k < 0 || F->ea[i].b.off < k)) k = F->ea[i].b.off;
        F->key = F->hard ? (i64)1 << 62 : k;
        x->nf++;
        if (xr_walk(x, c, path)) return -1;
    }
    return 0;
}
static int xr_cmp(const xr_file *a, const xr_file *b) { return a->key != b->key ? (a->key < b->key ? -1 : 1) : a->idx - b->idx; }
static void xr_sort(xr_file *f, int n) {                /* inserção estável (TOCs têm poucos milhares de entradas) */
    for (int i = 1; i < n; i++) { xr_file t = f[i]; int j = i - 1; while (j >= 0 && xr_cmp(&f[j], &t) > 0) { f[j + 1] = f[j]; j--; } f[j + 1] = t; }
}
static void xr_free(archive *a) {
    xr_st *x = a->fx;
    if (!x) return;
    for (int i = 0; i < x->nf; i++) { free(x->f[i].path); for (int k = 0; k < x->f[i].nea; k++) free(x->f[i].ea[k].name); free(x->f[i].ea); }
    free(x->f); xn_free(x->toc); free(x->mem); free(x);
    a->fx = 0;
}
/* lê n bytes do fluxo (nível de cima) para a memória */
static u8 *xr_take(archive *a, size_t n) {
    u8 *o = malloc(n + 1);
    if (!o) return 0;
    size_t got = 0;
    while (got < n) {
        const u8 *p;
        size_t k = rpeek(a, n - got > 65536 ? 65536 : n - got, &p);
        if (k == (size_t)-1 || !k) { free(o); return 0; }
        if (k > n - got) k = n - got;
        memcpy(o + got, p, k);
        rconsume(a, k);
        got += k;
    }
    return o;
}
static i64 xr_pos(archive *a, xr_st *x) { return (i64)top_total(a) - x->base; }
/* um pedaço do heap na memória (copiado), em fluxo (pulando até ele) ou do heap guardado */
static u8 *xr_get(archive *a, xr_st *x, i64 off, i64 len) {
    if (off < 0 || len < 0) return 0;
    if (x->memmode) {
        if ((u64)off + (u64)len > x->memn) return 0;
        u8 *o = malloc((size_t)len + 1);
        if (o) memcpy(o, x->mem + off, (size_t)len);
        return o;
    }
    i64 p = xr_pos(a, x);
    if (off < p) return 0;
    if (off > p && rskip(a, off - p)) return 0;
    return xr_take(a, (size_t)len);
}
static int xr_check(const xr_blob *b, const u8 *p) {
    if (!b->has_csum) return 1;
    u8 d[20];
    int n = la_digest(b->calg, p, (size_t)b->len, d);
    return n && !memcmp(d, b->csum, (size_t)n);
}
static int xr_open(archive *a) {
    const u8 *p;
    size_t k = rpeek(a, 28, &p);
    if (k == (size_t)-1 || k < 28 || memcmp(p, "xar!", 4)) { a_err(a, E_FTYPE, "xar: cabeçalho inválido"); return -1; }
    u32 hs = la_be16(p + 4);
    u64 tc = (u64)la_be32(p + 8) << 32 | la_be32(p + 12), tu = (u64)la_be32(p + 16) << 32 | la_be32(p + 20);
    u32 alg = la_be32(p + 24);
    if (hs < 28 || tc > (256u << 20) || tu > (1024u << 20)) { a_err(a, E_FTYPE, "xar: cabeçalho inválido"); return -1; }
    rskip(a, hs);
    u8 *zt = xr_take(a, (size_t)tc);
    if (!zt) { a_err(a, E_FTYPE, "xar: TOC truncado"); return -1; }
    size_t tn = 0;
    u8 *toc = la_unpack(1, zt, (size_t)tc, (size_t)tu, &tn);
    if (!toc || tn != tu) { free(zt); free(toc); a_err(a, E_FTYPE, "xar: TOC corrompido"); return -1; }
    xr_st *x = calloc(1, sizeof *x);
    if (!x) { free(zt); free(toc); return -1; }
    a->fx = x;
    x->base = (i64)top_total(a);
    x->toc = xn_parse((char *)toc, tn);
    free(toc);
    xn *xr = xn_kid(x->toc, "xar"), *t = xn_kid(xr, "toc");
    if (!t) { free(zt); a_err(a, E_FTYPE, "xar: TOC sem <toc>"); return -1; }
    if (xr_walk(x, t, "")) { free(zt); a_err(a, E_NOMEM, "sem memória"); return -1; }
    xr_sort(x->f, x->nf);
    /* em fluxo só se o heap for lido para a frente: o checksum do TOC e cada ea/dado depois do anterior */
    xn *ck = xn_kid(t, "checksum");
    xr_blob tb; memset(&tb, 0, sizeof tb);
    if (ck && alg) { const char *s; tb.off = (s = xn_txt(ck, "offset")) ? strtoll(s, 0, 10) : 0; tb.len = (s = xn_txt(ck, "size")) ? strtoll(s, 0, 10) : 0; }
    i64 pos = ck && alg ? tb.off + tb.len : 0;
    int mono = 1;
    for (int i = 0; i < x->nf && mono; i++) {
        xr_file *F = &x->f[i];
        for (int pass = 0; pass < 2; pass++)       /* eas na ordem do offset e depois os dados (hard link: só os eas) */
            for (int k2 = 0; k2 < (pass ? 1 : F->nea); k2++) {
                const xr_blob *b = pass ? (F->has_data && !F->hard ? &F->data : 0) : &F->ea[k2].b;
                if (!b || b->off < 0) continue;
                if (b->off < pos) mono = 0;
                pos = b->off + b->len;
            }
    }
    if (!mono) {                                    /* fora de ordem: o heap inteiro na memória */
        size_t cap = 1 << 20;
        x->mem = malloc(cap);
        if (!x->mem) { free(zt); return -1; }
        for (;;) {
            size_t n = rpeek(a, 65536, &p);
            if (n == (size_t)-1) { free(zt); return -1; }
            if (!n) break;
            if (x->memn + n > cap) { while (x->memn + n > cap) cap *= 2; u8 *g = realloc(x->mem, cap); if (!g) { free(zt); return -1; } x->mem = g; }
            memcpy(x->mem + x->memn, p, n);
            x->memn += n;
            rconsume(a, n);
        }
        x->memmode = 1;
    }
    if (ck && alg && tb.len > 0 && tb.len <= 64) {   /* checksum do TOC (sha1 = 1, md5 = 2) */
        u8 *c = xr_get(a, x, tb.off, tb.len), d[20];
        int n = la_digest(alg == 1 ? 1 : alg == 2 ? 2 : 0, zt, (size_t)tc, d);
        int ok = c && (!n || (n == tb.len && !memcmp(c, d, (size_t)n)));
        free(c);
        if (!ok) { free(zt); a_err(a, E_FTYPE, "xar: checksum do TOC não confere"); return -1; }
    }
    free(zt);
    return 0;
}
static unsigned long xr_flags(const xn *f) {
    static const struct { const char *n; unsigned long b; } T[] = {
        {"UserNoDump", 0x1}, {"UserImmutable", 0x2}, {"UserAppend", 0x4}, {"UserOpaque", 0x8}, {"UserCompressed", 0x20},
        {"UserTracked", 0x40}, {"UserHidden", 0x8000}, {"SystemArchived", 0x10000}, {"SystemImmutable", 0x20000},
        {"SystemAppend", 0x40000}, {"SystemRestricted", 0x80000}, {"SystemNoUnlink", 0x100000}};
    unsigned long v = 0;
    for (xn *c = f ? f->child : 0; c; c = c->next)
        for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(c->name, T[i].n)) v |= T[i].b;
    return v;
}
static void xr_time(archive_entry *e, const xn *n, const char *k, void (*set)(archive_entry *, i64, long)) {
    i64 t;
    const char *s = xn_txt(n, k);
    if (s && !la_isotime(s, &t)) set(e, t, 0);
}
static int read_xar(archive *a, archive_entry *e) {
    if (!a->fx && xr_open(a)) return ARCHIVE_FATAL;
    xr_st *x = a->fx;
    if (x->it >= x->nf) return ARCHIVE_EOF;
    xr_file *F = &x->f[x->it++];
    xn *n = F->node;
    archive_entry_clear(e);
    archive_entry_set_pathname(e, F->path);
    const char *s;
    u32 perm = (s = xn_txt(n, "mode")) ? (u32)strtoull(s, 0, 8) & 07777 : (F->type == AE_IFDIR ? 0755 : 0644);
    archive_entry_set_mode(e, (u32)F->type | perm);
    if ((s = xn_txt(n, "uid"))) archive_entry_set_uid(e, strtoll(s, 0, 10));
    if ((s = xn_txt(n, "gid"))) archive_entry_set_gid(e, strtoll(s, 0, 10));
    if ((s = xn_txt(n, "user"))) archive_entry_set_uname(e, s);
    if ((s = xn_txt(n, "group"))) archive_entry_set_gname(e, s);
    xr_time(e, n, "atime", archive_entry_set_atime);
    xr_time(e, n, "mtime", archive_entry_set_mtime);
    xr_time(e, n, "ctime", archive_entry_set_ctime);
    unsigned long fl = xr_flags(xn_kid(n, "flags"));
    if (fl) archive_entry_set_fflags(e, fl, 0);
    if ((s = xn_txt(n, "inode"))) archive_entry_set_ino(e, strtoll(s, 0, 10));
    if ((s = xn_txt(n, "nlink"))) archive_entry_set_nlink(e, (u32)strtoull(s, 0, 10));
    if (F->type == AE_IFLNK) { s = xn_txt(n, "link"); archive_entry_set_symlink(e, s ? s : ""); }
    if (F->type == AE_IFCHR || F->type == AE_IFBLK) {
        xn *d = xn_kid(n, "device");
        if (d) { archive_entry_set_rdevmajor(e, strtoull(xn_txt(d, "major") ? xn_txt(d, "major") : "0", 0, 10)); archive_entry_set_rdevminor(e, strtoull(xn_txt(d, "minor") ? xn_txt(d, "minor") : "0", 0, 10)); }
    }
    if (F->hard) {
        for (int i = 0; i < x->nf; i++) if (x->f[i].id == F->hard && !x->f[i].hard) { archive_entry_set_hardlink(e, x->f[i].path); break; }
    }
    for (int i = 0; i < F->nea; i++) {            /* eas: já na ordem do heap (xr_walk) */
        xr_ea *E = &F->ea[i];
        if (E->b.enc < 0) { a_err(a, E_FTYPE, "xar: codificação do ea %s não suportada", E->name); return ARCHIVE_FATAL; }
        u8 *raw = xr_get(a, x, E->b.off, E->b.len);
        if (!raw) { a_err(a, E_FTYPE, "xar: ea %s fora do heap", E->name); return ARCHIVE_FATAL; }
        if (!xr_check(&E->b, raw)) { free(raw); a_err(a, E_FTYPE, "xar: checksum do ea %s não confere", E->name); return ARCHIVE_FATAL; }
        size_t vn = 0;
        u8 *v = la_unpack(E->b.enc, raw, (size_t)E->b.len, (size_t)E->b.size, &vn);
        free(raw);
        if (!v) { a_err(a, E_FTYPE, "xar: ea %s corrompido", E->name); return ARCHIVE_FATAL; }
        archive_entry_xattr_add_entry(e, E->name, v, vn);
        free(v);
    }
    a->doff = 0; a->pad = 0; a->dcrc_check = 0; a->left = 0; a->dmode = 0;
    if (!F->has_data || F->hard || F->type != AE_IFREG) { archive_entry_set_size(e, 0); return ARCHIVE_OK; }
    archive_entry_set_size(e, F->data.size);
    xr_blob *b = &F->data;
    if (b->enc < 0) { a_err(a, E_FTYPE, "xar: codificação dos dados de %s não suportada", F->path); return ARCHIVE_FATAL; }
    if (x->memmode) {
        if ((u64)b->off + (u64)b->len > x->memn) { a_err(a, E_FTYPE, "xar: dados de %s fora do heap", F->path); return ARCHIVE_FATAL; }
        const u8 *raw = x->mem + b->off;
        if (!xr_check(b, raw)) { a_err(a, E_FTYPE, "xar: checksum de %s não confere", F->path); return ARCHIVE_FATAL; }
        size_t vn = 0;
        u8 *v = la_unpack(b->enc, raw, (size_t)b->len, (size_t)b->size, &vn);
        if (!v) { a_err(a, E_FTYPE, "xar: dados de %s corrompidos", F->path); return ARCHIVE_FATAL; }
        a->dbuf = v; a->dbufn = vn; a->dbufpos = 0; a->dmode = vn ? 5 : 0;
        return ARCHIVE_OK;
    }
    i64 p = xr_pos(a, x);
    if (b->off < p) { a_err(a, E_FTYPE, "xar: heap fora de ordem"); return ARCHIVE_FATAL; }
    if (b->off > p && rskip(a, b->off - p)) return ARCHIVE_FATAL;
    if (!b->len) return ARCHIVE_OK;
    if (b->enc == 0) { a->dmode = 1; a->left = b->len; return ARCHIVE_OK; }
    if (b->enc == 1) {                              /* zlib: cabeçalho de 2 bytes e deflate cru; o adler32 fica no left */
        const u8 *q;
        if (b->len < 6 || rpeek(a, 2, &q) < 2 || (q[0] & 15) != 8) { a_err(a, E_FTYPE, "xar: zlib inválido em %s", F->path); return ARCHIVE_FATAL; }
        rconsume(a, 2);
        if (!cz_raw_begin(&a->dz, 0)) return ARCHIVE_FATAL;
        a->dz_on = 1; a->dmode = 2; a->left = b->len - 2;
    } else if (b->enc == 2) {
        memset(&a->dbz, 0, sizeof a->dbz);
        if (BZ2_bzDecompressInit(&a->dbz, 0, 0)) return ARCHIVE_FATAL;
        a->dbz_on = 1; a->dmode = 3; a->left = b->len;
    } else {
        const u8 *q;
        size_t k = rpeek(a, 6, &q);
        memset(&a->dx, 0, sizeof a->dx);
        int r = k >= 6 && !memcmp(q, "\xfd" "7zXZ\0", 6) ? lzma_stream_decoder(&a->dx, (u64)-1, 0) : lzma_alone_decoder(&a->dx, (u64)-1);
        if (r) return ARCHIVE_FATAL;
        a->dx_on = 1; a->dmode = 4; a->left = b->len;
    }
    return ARCHIVE_OK;
}

/* ================================================================ xar: escrita */
typedef struct xw_node {
    char *name; archive_entry *e; int id, original;
    sbuf body;                                      /* <data> e <ea> já prontos */
    struct xw_node *child, *last, *next, *parent;
    char *path;
} xw_node;
typedef struct { xw_node root; sbuf heap; int nid; } xw_st;

static xw_node *xw_find(xw_node *p, const char *nm, size_t l) {
    for (xw_node *c = p->child; c; c = c->next) if (strlen(c->name) == l && !strncmp(c->name, nm, l)) return c;
    return 0;
}
static xw_node *xw_path(xw_st *w, const char *path, int create) {
    xw_node *cur = &w->root;
    const char *s = path;
    while (*s == '/') s++;
    while (*s) {
        const char *e = strchr(s, '/');
        size_t l = e ? (size_t)(e - s) : strlen(s);
        if (!l || (l == 1 && *s == '.')) { s += l; while (*s == '/') s++; continue; }
        xw_node *n = xw_find(cur, s, l);
        if (!n) {
            if (!create) return 0;
            n = calloc(1, sizeof *n);
            if (!n) return 0;
            n->name = xstrndup(s, l); n->id = ++w->nid; n->parent = cur;
            size_t pl = cur->path ? strlen(cur->path) : 0;
            n->path = malloc(pl + l + 2);
            if (n->path) { if (pl) { memcpy(n->path, cur->path, pl); n->path[pl] = '/'; memcpy(n->path + pl + 1, s, l); n->path[pl + 1 + l] = 0; } else { memcpy(n->path, s, l); n->path[l] = 0; } }
            if (cur->last) cur->last->next = n; else cur->child = n;
            cur->last = n;
        }
        cur = n;
        s += l;
        while (*s == '/') s++;
    }
    return cur == &w->root ? 0 : cur;
}
static void xw_free_node(xw_node *n) {
    for (xw_node *c = n->child, *nx; c; c = nx) { nx = c->next; xw_free_node(c); free(c); }
    archive_entry_free(n->e); free(n->name); free(n->path); free(n->body.s);
}
static void xw_free(archive *a) {
    xw_st *w = a->wfx;
    if (!w) return;
    xw_free_node(&w->root);
    free(w->heap.s);
    free(w);
    a->wfx = 0;
}
/* guarda um bloco no heap (zlib) e escreve os campos comuns de <data>/<ea> */
static int xw_blob(xw_st *w, sbuf *b, const u8 *p, size_t n) {
    size_t cn = 0;
    u8 *c = la_zlib_pack(p, n, &cn);
    if (!c) return -1;
    u8 d1[20], d2[20];
    char h1[41], h2[41];
    la_digest(1, c, cn, d1); la_digest(1, p, n, d2);
    la_hex(h1, d1, 20); la_hex(h2, d2, 20);
    sb_fmt(b, "<length>%zu</length><offset>%zu</offset><size>%zu</size><encoding style=\"application/x-gzip\"/>"
              "<archived-checksum style=\"sha1\">%s</archived-checksum><extracted-checksum style=\"sha1\">%s</extracted-checksum>",
           cn, w->heap.n, n, h1, h2);
    sb_add(&w->heap, c, cn);
    free(c);
    return 0;
}
static int xar_w_open(archive *a) {
    if (a->wfx) return 0;
    xw_st *w = calloc(1, sizeof *w);
    if (!w) return -1;
    static const u8 z[20];
    sb_add(&w->heap, z, 20);                        /* o sha1 do TOC, preenchido no close */
    a->wfx = w;
    return 0;
}
static int xar_finish_entry(archive *a) {
    archive_entry *e = a->went;
    if (!e) return ARCHIVE_OK;
    a->went = 0;
    xw_st *w = a->wfx;
    xw_node *n = xw_path(w, e->path.s, 1);
    if (!n) { archive_entry_free(e); a->zbufn = 0; return ARCHIVE_OK; }   /* "." e "/" não entram */
    archive_entry_free(n->e);
    n->e = e;
    n->body.n = 0;
    int ty = e->mode & AE_IFMT;
    if (e->hardlink.s) {                            /* o original guarda os dados; este aponta para ele */
        xw_node *o = xw_path(w, e->hardlink.s, 0);
        if (o && o != n) { o->original = 1; sb_fmt(&n->body, "<type link=\"%d\">hardlink</type>", o->id); }
        else sb_str(&n->body, "<type>file</type>");
    }
    int eid = 0;                                    /* ids dos eas contam por arquivo, separados dos ids de <file> */
    for (xat *x = e->xa; x; x = x->next) {
        sb_fmt(&n->body, "<ea id=\"%d\"><name>", eid++);
        xml_esc(&n->body, x->name);
        sb_str(&n->body, "</name>");
        if (xw_blob(w, &n->body, x->val, x->size)) goto nomem;
        sb_str(&n->body, "</ea>");
    }
    if ((!ty || ty == AE_IFREG) && !e->hardlink.s && a->zbufn) {
        sb_str(&n->body, "<data>");
        if (xw_blob(w, &n->body, a->zbuf, a->zbufn)) goto nomem;
        sb_str(&n->body, "</data>");
    }
    a->zbufn = 0;
    return ARCHIVE_OK;
nomem:
    a_err(a, E_NOMEM, "sem memória");
    return ARCHIVE_FATAL;
}
static void xw_time(sbuf *b, const char *k, i64 t) {
    int Y, M, D, h, mi, s;
    la_gmtime(t, &Y, &M, &D, &h, &mi, &s);
    sb_fmt(b, "<%s>%04d-%02d-%02dT%02d:%02d:%02dZ</%s>", k, Y, M, D, h, mi, s, k);
}
static void xw_emit(sbuf *b, xw_node *n) {
    archive_entry *e = n->e;
    sb_fmt(b, "<file id=\"%d\"><name>", n->id);
    xml_esc(b, n->name);
    sb_str(b, "</name>");
    int ty = e ? (int)(e->mode & AE_IFMT) : AE_IFDIR;
    if (!e || !e->hardlink.s) {
        const char *t = ty == AE_IFDIR ? "directory" : ty == AE_IFLNK ? "symlink" : ty == AE_IFIFO ? "fifo" : ty == AE_IFCHR ? "character special"
                      : ty == AE_IFBLK ? "block special" : ty == AE_IFSOCK ? "socket" : "file";
        /* o original de um hard link sai como "hardlink" com link="original", como o xar e o libarchive gravam */
        if (n->original) sb_str(b, "<type link=\"original\">hardlink</type>"); else sb_fmt(b, "<type>%s</type>", t);
    }
    if (e) {
        if (ty == AE_IFLNK) { sb_str(b, "<link type=\"file\">"); xml_esc(b, e->symlink.s ? e->symlink.s : ""); sb_str(b, "</link>"); }
        if (ty == AE_IFCHR || ty == AE_IFBLK) sb_fmt(b, "<device><major>%llu</major><minor>%llu</minor></device>", (unsigned long long)(e->rdev >> 24), (unsigned long long)(e->rdev & 0xffffff));
        if (e->set & S_INO) sb_fmt(b, "<inode>%lld</inode>", (long long)e->ino);
        sb_fmt(b, "<mode>%04o</mode><uid>%lld</uid>", (unsigned)(e->mode & 07777), (long long)e->uid);
        if (e->uname.s) { sb_str(b, "<user>"); xml_esc(b, e->uname.s); sb_str(b, "</user>"); }
        sb_fmt(b, "<gid>%lld</gid>", (long long)e->gid);
        if (e->gname.s) { sb_str(b, "<group>"); xml_esc(b, e->gname.s); sb_str(b, "</group>"); }
        if (e->set & S_CTIME) xw_time(b, "ctime", e->ct);
        if (e->set & S_MTIME) xw_time(b, "mtime", e->mt);
        if (e->set & S_ATIME) xw_time(b, "atime", e->at);
        if (e->fset) {
            static const struct { const char *n; unsigned long v; } T[] = {
                {"UserNoDump", 0x1}, {"UserImmutable", 0x2}, {"UserAppend", 0x4}, {"UserOpaque", 0x8}, {"UserHidden", 0x8000},
                {"SystemArchived", 0x10000}, {"SystemImmutable", 0x20000}, {"SystemAppend", 0x40000}, {"SystemNoUnlink", 0x100000}};
            sb_str(b, "<flags>");
            for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (e->fset & T[i].v) sb_fmt(b, "<%s/>", T[i].n);
            sb_str(b, "</flags>");
        }
        sb_add(b, n->body.s, n->body.n);
    } else sb_str(b, "<mode>0755</mode>");
    for (xw_node *c = n->child; c; c = c->next) xw_emit(b, c);
    sb_str(b, "</file>\n");
}
static int xar_close(archive *a) {
    xw_st *w = a->wfx;
    if (!w && xar_w_open(a)) return ARCHIVE_FATAL;
    w = a->wfx;
    sbuf t = {0};
    sb_str(&t, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<xar>\n <toc>\n");
    xw_time(&t, "creation-time", time(0));
    sb_str(&t, "\n  <checksum style=\"sha1\"><offset>0</offset><size>20</size></checksum>\n");
    for (xw_node *c = w->root.child; c; c = c->next) xw_emit(&t, c);
    sb_str(&t, " </toc>\n</xar>\n");
    if (!t.s) return ARCHIVE_FATAL;
    size_t cn = 0;
    u8 *c = la_zlib_pack((const u8 *)t.s, t.n, &cn);
    if (!c) { free(t.s); a_err(a, E_NOMEM, "sem memória"); return ARCHIVE_FATAL; }
    la_digest(1, c, cn, (u8 *)w->heap.s);
    u8 h[28] = {'x', 'a', 'r', '!', 0, 28, 0, 1};
    for (int i = 0; i < 8; i++) { h[8 + i] = (u8)((u64)cn >> (56 - 8 * i)); h[16 + i] = (u8)((u64)t.n >> (56 - 8 * i)); }
    h[27] = 1;                                      /* sha1 */
    int r = wout(a, h, 28) || wout(a, c, cn) || wout(a, w->heap.s, w->heap.n) ? ARCHIVE_FATAL : ARCHIVE_OK;
    free(c); free(t.s);
    xw_free(a);
    return r;
}
