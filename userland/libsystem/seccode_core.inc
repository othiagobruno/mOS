/* mOS — assinatura de código Mach-O (LC_CODE_SIGNATURE), sem dependências além dos hashes de kernel/net/crypto.c.
 * Incluído por security.c (libSystem) e por tools/seccodetest.c (teste de host contra o codesign do macOS).
 *
 * Formato (todos os campos dos blobs em big-endian, o Mach-O em little-endian):
 *   SuperBlob 0xfade0cc0 { length, count, índice[count] = { tipo, deslocamento } }
 *     tipo 0       CodeDirectory 0xfade0c02 (o principal)
 *     tipo 2       conjunto de requisitos 0xfade0c01
 *     tipo 5       entitlements em XML 0xfade7171
 *     tipo 7       entitlements em DER 0xfade7172
 *     tipo 0x1000+ CodeDirectories alternativos (ex.: SHA-256 ao lado do SHA-1)
 *     tipo 0x10000 assinatura CMS 0xfade0b01 (vazia na assinatura ad hoc)
 *   CodeDirectory: hashes das páginas do arquivo até codeLimit (slots >= 0) e dos "slots especiais" (índices
 *   negativos: -1 Info.plist, -2 requisitos, -3 CodeResources, -5 entitlements, -7 entitlements DER).
 *   O cdhash é o hash do próprio CodeDirectory, cortado em 20 bytes.
 * Funções (prefixo sc_): sc_fat_slice escolhe a fatia; sc_parse lê a assinatura; sc_check_pages confere as páginas;
 * sc_check_slot confere um slot especial contra os bytes dados; sc_cms_certs lista os certificados do CMS. */

#define SC_MAGIC_SUPER 0xfade0cc0u
#define SC_MAGIC_CD 0xfade0c02u
#define SC_MAGIC_REQS 0xfade0c01u
#define SC_MAGIC_REQ 0xfade0c00u
#define SC_MAGIC_ENT 0xfade7171u
#define SC_MAGIC_ENTDER 0xfade7172u
#define SC_MAGIC_CMS 0xfade0b01u

enum { SC_HASH_SHA1 = 1, SC_HASH_SHA256 = 2, SC_HASH_SHA256T = 3, SC_HASH_SHA384 = 4 };
enum { SC_SLOT_INFO = 1, SC_SLOT_REQS = 2, SC_SLOT_RES = 3, SC_SLOT_ENT = 5, SC_SLOT_ENTDER = 7 };
/* resultado de sc_parse */
enum { SC_OK = 0, SC_UNSIGNED = -1, SC_BAD = -2 };

typedef struct {
    const u8 *cd;           /* CodeDirectory escolhido (o de hash mais forte) */
    u32 cdlen;
    u32 version, flags, hash_off, ident_off, n_special, n_code, code_limit;
    u64 code_limit64;
    u8 hash_size, hash_type, platform, page_shift;
    u64 exec_seg_base, exec_seg_limit, exec_seg_flags;
    const char *ident;      /* dentro do blob, terminado em 0 */
    const char *team;       /* idem, ou 0 */
    u8 cdhash[20];          /* cortado, como o kSecCodeInfoUnique */
    u8 cdhash_full[48];
    const u8 *reqs; u32 reqslen;      /* blob inteiro (com cabeçalho) */
    const u8 *ents; u32 entslen;      /* blob inteiro */
    const u8 *entsder; u32 entsderlen;
    const u8 *cms; u32 cmslen;        /* o conteúdo do blob, sem o cabeçalho de 8 bytes; 0 = ad hoc */
    u32 cputype, cpusubtype, filetype;
    u64 slice_len;
    u64 sig_end;                      /* fim da assinatura (LC_CODE_SIGNATURE dataoff + datasize) na fatia */
    const u8 *cd0; u32 cd0len;        /* o CodeDirectory do tipo 0: é o conteúdo que o CMS assina */
    u8 cdhashes[5][20]; u32 ncdhash;  /* o cdhash de cada CodeDirectory; o primeiro é o do mais forte */
} sc_info;

static u32 sc_be32(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
static u64 sc_be64(const u8 *p) { return ((u64)sc_be32(p) << 32) | sc_be32(p + 4); }
static u32 sc_le32(const u8 *p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static u64 sc_le64(const u8 *p) { return (u64)sc_le32(p) | ((u64)sc_le32(p + 4) << 32); }

static u32 sc_hash_len(int t) {
    switch (t) {
    case SC_HASH_SHA1: return 20;
    case SC_HASH_SHA256: return 32;
    case SC_HASH_SHA256T: return 20;
    case SC_HASH_SHA384: return 48;
    }
    return 0;
}
/* força do hash para escolher o CodeDirectory (o macOS usa o mais forte para o cdhash) */
static int sc_hash_rank(int t) { return t == SC_HASH_SHA384 ? 4 : t == SC_HASH_SHA256 ? 3 : t == SC_HASH_SHA256T ? 2 : t == SC_HASH_SHA1 ? 1 : 0; }

/* out recebe sc_hash_len(t) bytes; devolve 0 se o tipo é desconhecido */
static int sc_hash(int t, const void *p, u64 n, u8 *out) {
    switch (t) {
    case SC_HASH_SHA1: sha1(p, (usize)n, out); return 1;
    case SC_HASH_SHA256: sha256(p, (usize)n, out); return 1;
    case SC_HASH_SHA256T: { u8 f[32]; sha256(p, (usize)n, f); memcpy(out, f, 20); return 1; }
    case SC_HASH_SHA384: { sha512_ctx c; sha384_init(&c); sha512_update(&c, p, (usize)n); sha512_final(&c, out); return 1; }
    }
    return 0;
}

/* Mach-O universal (0xcafebabe, também a versão de 64 bits 0xcafebabf): a fatia de cputype (0 = a primeira).
 * Devolve o início da fatia e o tamanho em *slen; um Mach-O fino volta inteiro. */
static const u8 *sc_fat_slice(const u8 *b, u64 len, u32 want_cpu, u64 *slen) {
    if (len < 8) return 0;
    u32 m = sc_be32(b);
    if (m != 0xcafebabeu && m != 0xcafebabfu) { *slen = len; return b; }
    u32 n = sc_be32(b + 4);
    int is64 = m == 0xcafebabfu;
    u32 es = is64 ? 32 : 20;
    if (n == 0 || n > 64 || 8 + (u64)n * es > len) return 0;
    for (u32 i = 0; i < n; i++) {
        const u8 *e = b + 8 + i * es;
        u32 cpu = sc_be32(e);
        u64 off = is64 ? sc_be64(e + 8) : sc_be32(e + 8);
        u64 sz = is64 ? sc_be64(e + 16) : sc_be32(e + 12);
        if (off > len || sz > len - off) continue;
        if (!want_cpu || cpu == want_cpu) { *slen = sz; return b + off; }
    }
    return 0;
}

/* a i-ésima fatia (fatias de mesmo cputype, como arm64e e arm64e.x1, só se separam pelo índice) */
static const u8 *sc_fat_slice_at(const u8 *b, u64 len, u32 i, u64 *slen) {
    if (len < 8) return 0;
    u32 m = sc_be32(b);
    if (m != 0xcafebabeu && m != 0xcafebabfu) { if (i) return 0; *slen = len; return b; }
    u32 n = sc_be32(b + 4), es = m == 0xcafebabfu ? 32 : 20;
    if (i >= n || n > 64 || 8 + (u64)n * es > len) return 0;
    const u8 *e = b + 8 + i * es;
    u64 off = es == 32 ? sc_be64(e + 8) : sc_be32(e + 8);
    u64 sz = es == 32 ? sc_be64(e + 16) : sc_be32(e + 12);
    if (off > len || sz > len - off) return 0;
    *slen = sz;
    return b + off;
}

/* número de fatias de um universal (1 para um Mach-O fino, 0 se não é Mach-O) e o cputype da i-ésima */
static u32 sc_fat_count(const u8 *b, u64 len) {
    if (len < 8) return 0;
    u32 m = sc_be32(b);
    if (m == 0xcafebabeu || m == 0xcafebabfu) { u32 n = sc_be32(b + 4); return n <= 64 ? n : 0; }
    m = sc_le32(b);
    return (m == 0xfeedfacfu || m == 0xfeedfaceu) ? 1 : 0;
}
static u32 sc_fat_cpu(const u8 *b, u64 len, u32 i) {
    u32 m = sc_be32(b);
    if (m == 0xcafebabeu || m == 0xcafebabfu) {
        u32 es = m == 0xcafebabfu ? 32 : 20;
        if (8 + (u64)(i + 1) * es > len) return 0;
        return sc_be32(b + 8 + i * es);
    }
    return len >= 8 ? sc_le32(b + 4) : 0;
}

static int sc_read_cd(const u8 *cd, u32 len, sc_info *o) {
    if (len < 44 || sc_be32(cd) != SC_MAGIC_CD || sc_be32(cd + 4) > len) return 0;
    len = sc_be32(cd + 4);
    o->cd = cd;
    o->cdlen = len;
    o->version = sc_be32(cd + 8);
    o->flags = sc_be32(cd + 12);
    o->hash_off = sc_be32(cd + 16);
    o->ident_off = sc_be32(cd + 20);
    o->n_special = sc_be32(cd + 24);
    o->n_code = sc_be32(cd + 28);
    o->code_limit = sc_be32(cd + 32);
    o->hash_size = cd[36];
    o->hash_type = cd[37];
    o->platform = cd[38];
    o->page_shift = cd[39];
    o->code_limit64 = 0;
    o->exec_seg_base = o->exec_seg_limit = o->exec_seg_flags = 0;
    o->team = 0;
    if (o->version >= 0x20200 && len >= 52) {
        u32 t = sc_be32(cd + 48);
        if (t && t < len) o->team = (const char *)cd + t;
    }
    if (o->version >= 0x20300 && len >= 64) o->code_limit64 = sc_be64(cd + 56);
    if (o->version >= 0x20400 && len >= 88) {
        o->exec_seg_base = sc_be64(cd + 64);
        o->exec_seg_limit = sc_be64(cd + 72);
        o->exec_seg_flags = sc_be64(cd + 80);
    }
    if (sc_hash_len(o->hash_type) != o->hash_size) return 0;
    if (o->ident_off >= len) return 0;
    o->ident = (const char *)cd + o->ident_off;
    /* os textos têm de terminar dentro do blob */
    if (!memchr(o->ident, 0, len - o->ident_off)) return 0;
    if (o->team && !memchr(o->team, 0, len - (u32)((const u8 *)o->team - cd))) o->team = 0;
    u64 need = (u64)o->hash_off + (u64)o->n_code * o->hash_size;
    if (o->hash_off < (u64)o->n_special * o->hash_size || need > len) return 0;
    u8 h[48];
    if (!sc_hash(o->hash_type, cd, len, h)) return 0;
    memcpy(o->cdhash_full, h, o->hash_size);
    memcpy(o->cdhash, h, 20);
    return 1;
}

/* o limite do código assinado (codeLimit64 quando existe) */
static u64 sc_limit(const sc_info *o) { return o->code_limit64 ? o->code_limit64 : o->code_limit; }

/* lê a assinatura de um Mach-O fino (já escolhido por sc_fat_slice) */
static int sc_parse(const u8 *m, u64 len, sc_info *o) {
    memset(o, 0, sizeof *o);
    if (len < 32) return SC_BAD;
    u32 magic = sc_le32(m);
    int is64 = magic == 0xfeedfacfu;
    if (!is64 && magic != 0xfeedfaceu) return SC_BAD;
    o->cputype = sc_le32(m + 4);
    o->cpusubtype = sc_le32(m + 8);
    o->filetype = sc_le32(m + 12);
    o->slice_len = len;
    u32 ncmds = sc_le32(m + 16), sizeofcmds = sc_le32(m + 20);
    u64 hdr = is64 ? 32 : 28;
    if (hdr + sizeofcmds > len) return SC_BAD;
    const u8 *p = m + hdr, *end = p + sizeofcmds;
    u32 sigoff = 0, sigsize = 0;
    for (u32 i = 0; i < ncmds; i++) {
        if (p + 8 > end) return SC_BAD;
        u32 cmd = sc_le32(p), cs = sc_le32(p + 4);
        if (cs < 8 || p + cs > end) return SC_BAD;
        if (cmd == 0x1d && cs >= 16) { sigoff = sc_le32(p + 8); sigsize = sc_le32(p + 12); }   /* LC_CODE_SIGNATURE */
        p += cs;
    }
    if (!sigoff) return SC_UNSIGNED;
    if ((u64)sigoff + sigsize > len || sigsize < 12) return SC_BAD;
    o->sig_end = (u64)sigoff + sigsize;
    const u8 *sb = m + sigoff;
    if (sc_be32(sb) != SC_MAGIC_SUPER) return SC_BAD;
    u32 sblen = sc_be32(sb + 4), count = sc_be32(sb + 8);
    if (sblen > sigsize || 12 + (u64)count * 8 > sblen) return SC_BAD;
    int best = -1;
    const u8 *cd0 = 0;
    u32 cd0len = 0, nh = 0;
    u8 hs[5][20];
    for (u32 i = 0; i < count; i++) {
        u32 type = sc_be32(sb + 12 + i * 8), off = sc_be32(sb + 16 + i * 8);
        if (off + 8 > sblen) return SC_BAD;
        const u8 *b = sb + off;
        u32 bm = sc_be32(b), bl = sc_be32(b + 4);
        if (bl < 8 || off + (u64)bl > sblen) return SC_BAD;
        if (type == 0 || (type >= 0x1000 && type < 0x1005)) {
            sc_info t = *o;
            if (bm != SC_MAGIC_CD || !sc_read_cd(b, bl, &t)) return SC_BAD;
            if (type == 0) { cd0 = b; cd0len = t.cdlen; }
            if (nh < 5) memcpy(hs[nh++], t.cdhash, 20);
            if (sc_hash_rank(t.hash_type) > best) {
                best = sc_hash_rank(t.hash_type);
                const u8 *r = o->reqs, *e = o->ents, *ed = o->entsder, *c = o->cms;
                u32 rl = o->reqslen, el = o->entslen, edl = o->entsderlen, cl = o->cmslen;
                *o = t;
                o->reqs = r; o->reqslen = rl; o->ents = e; o->entslen = el;
                o->entsder = ed; o->entsderlen = edl; o->cms = c; o->cmslen = cl;
            }
        } else if (type == 2 && bm == SC_MAGIC_REQS) { o->reqs = b; o->reqslen = bl; }
        else if (type == 5 && bm == SC_MAGIC_ENT) { o->ents = b; o->entslen = bl; }
        else if (type == 7 && bm == SC_MAGIC_ENTDER) { o->entsder = b; o->entsderlen = bl; }
        else if (type == 0x10000 && bm == SC_MAGIC_CMS) { o->cms = bl > 8 ? b + 8 : 0; o->cmslen = bl > 8 ? bl - 8 : 0; }
    }
    if (best < 0) return SC_BAD;
    o->cd0 = cd0 ? cd0 : o->cd;
    o->cd0len = cd0 ? cd0len : o->cdlen;
    memcpy(o->cdhashes[0], o->cdhash, 20);
    o->ncdhash = 1;
    for (u32 i = 0; i < nh; i++)
        if (memcmp(hs[i], o->cdhash, 20)) memcpy(o->cdhashes[o->ncdhash++], hs[i], 20);
    return SC_OK;
}

/* a forma que o kSecCSStrictValidate exige: cada fatia termina na própria assinatura, o arquivo termina na última
 * fatia e o enchimento entre as fatias é zero (senão -67010 no macOS). 1 = ok */
static int sc_strict_layout(const u8 *b, u64 n) {
    u32 ns = sc_fat_count(b, n);
    if (!ns) return 0;
    u64 fim = 0;
    for (u32 i = 0; i < ns; i++) {
        u64 sl;
        const u8 *m = sc_fat_slice_at(b, n, i, &sl);
        sc_info o;
        if (!m || sc_parse(m, sl, &o) != SC_OK || o.sig_end != sl) return 0;
        u64 e = (u64)(m - b) + sl;
        if (e > fim) fim = e;
    }
    if (fim != n) return 0;
    if (ns == 1 && sc_fat_slice_at(b, n, 0, &fim) == b) return 1;      /* fino */
    /* universal: os bytes fora das fatias (o enchimento do alinhamento) têm de ser zero */
    u32 es = sc_be32(b) == 0xcafebabfu ? 32 : 20;
    for (u64 p = 8 + (u64)ns * es; p < n;) {
        u64 prox = n, sl;
        int dentro = 0;
        for (u32 i = 0; i < ns; i++) {
            const u8 *m = sc_fat_slice_at(b, n, i, &sl);
            u64 o = (u64)(m - b);
            if (p >= o && p < o + sl) { p = o + sl; dentro = 1; break; }
            if (o > p && o < prox) prox = o;
        }
        if (dentro) continue;
        for (; p < prox; p++) if (b[p]) return 0;
    }
    return 1;
}

/* confere as páginas: devolve -1 se tudo bate, ou o número da primeira página que não bate (o limite fora do
 * arquivo conta como a página 0) */
static long sc_check_pages(const u8 *m, u64 len, const sc_info *o) {
    u64 lim = sc_limit(o);
    if (lim > len) return 0;
    u64 page = o->page_shift ? (1ull << o->page_shift) : lim;
    if (o->page_shift >= 32) return 0;
    u64 n = page ? (lim + page - 1) / page : 0;
    if (n != o->n_code) return 0;
    const u8 *slots = o->cd + o->hash_off;
    u8 h[48];
    for (u64 i = 0; i < n; i++) {
        u64 off = i * page, sz = lim - off < page ? lim - off : page;
        sc_hash(o->hash_type, m + off, sz, h);
        if (memcmp(h, slots + i * o->hash_size, o->hash_size)) return (long)i;
    }
    return -1;
}

/* o hash do slot especial k (1 = Info.plist...), ou 0 se o slot não existe ou está zerado */
static const u8 *sc_slot(const sc_info *o, u32 k) {
    if (k == 0 || k > o->n_special) return 0;
    const u8 *h = o->cd + o->hash_off - (u64)k * o->hash_size;
    for (u32 i = 0; i < o->hash_size; i++) if (h[i]) return h;
    return 0;
}

/* 1 = os bytes batem com o slot; 0 = não batem; -1 = o slot não existe (nada a conferir) */
static int sc_check_slot(const sc_info *o, u32 k, const u8 *data, u64 n) {
    const u8 *h = sc_slot(o, k);
    if (!h) return data ? 0 : -1;   /* o arquivo existe e a assinatura não o cobre: o macOS reprova */
    if (!data) return 0;
    u8 x[48];
    sc_hash(o->hash_type, data, n, x);
    return memcmp(x, h, o->hash_size) == 0;
}

/* os slots dos próprios blobs da assinatura (requisitos e entitlements) */
static int sc_check_internal(const sc_info *o) {
    if (o->reqs && sc_check_slot(o, SC_SLOT_REQS, o->reqs, o->reqslen) != 1) return 0;
    if (!o->reqs && sc_slot(o, SC_SLOT_REQS)) return 0;
    if (o->ents && sc_check_slot(o, SC_SLOT_ENT, o->ents, o->entslen) != 1) return 0;
    if (!o->ents && sc_slot(o, SC_SLOT_ENT)) return 0;
    if (o->entsder && sc_check_slot(o, SC_SLOT_ENTDER, o->entsder, o->entsderlen) != 1) return 0;
    if (!o->entsder && sc_slot(o, SC_SLOT_ENTDER)) return 0;
    return 1;
}

/* ---------------------------------------------------------------- CMS (SignedData) */
/* lê um TLV DER; devolve o ponteiro do conteúdo e o tamanho, ou 0 */
static const u8 *sc_der(const u8 *p, const u8 *end, u8 *tag, u64 *n, const u8 **next) {
    if (p + 2 > end) return 0;
    *tag = p[0];
    u64 l = p[1];
    p += 2;
    if (l & 0x80) {
        u32 k = (u32)(l & 0x7f);
        if (k == 0 || k > 4 || p + k > end) return 0;
        l = 0;
        for (u32 i = 0; i < k; i++) l = (l << 8) | *p++;
    }
    if (l > (u64)(end - p)) return 0;
    *n = l;
    if (next) *next = p + l;
    return p;
}

/* certificados do SignedData do CMS: chama cb(der, n) para cada um, na ordem; devolve quantos achou */
static int sc_cms_certs(const u8 *cms, u32 len, void (*cb)(void *ctx, const u8 *der, u32 n), void *ctx) {
    const u8 *end = cms + len, *nx;
    u8 tag; u64 n;
    const u8 *ci = sc_der(cms, end, &tag, &n, 0);                 /* ContentInfo */
    if (!ci || tag != 0x30) return 0;
    const u8 *ciend = ci + n;
    const u8 *oid = sc_der(ci, ciend, &tag, &n, &nx);              /* contentType = signedData */
    static const u8 signed_oid[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x07, 0x02};
    if (!oid || tag != 0x06 || n != sizeof signed_oid || memcmp(oid, signed_oid, n)) return 0;
    const u8 *ex = sc_der(nx, ciend, &tag, &n, 0);                 /* [0] EXPLICIT */
    if (!ex || tag != 0xa0) return 0;
    const u8 *sd = sc_der(ex, ex + n, &tag, &n, 0);                /* SignedData */
    if (!sd || tag != 0x30) return 0;
    const u8 *sdend = sd + n, *q = sd;
    int found = 0;
    while (q < sdend) {
        const u8 *c = sc_der(q, sdend, &tag, &n, &nx);
        if (!c) break;
        if (tag == 0xa0) {                                         /* [0] IMPLICIT certificates */
            const u8 *r = c, *rend = c + n;
            while (r < rend) {
                const u8 *s = r, *rn;
                u8 t2; u64 n2;
                if (!sc_der(r, rend, &t2, &n2, &rn)) break;
                if (t2 == 0x30 && cb) cb(ctx, s, (u32)(rn - s));
                if (t2 == 0x30) found++;
                r = rn;
            }
        }
        q = nx;
    }
    return found;
}
