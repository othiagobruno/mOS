/* mOS — assinatura de código ad-hoc em Mach-O (o formato do codesign da Apple), para o /usr/bin/codesign do mOS
 * (userland/cli-macos/codesign.c) e o teste de host (tools/codesign_test.sh).
 *
 * O que faz, com o mesmo layout que o codesign do macOS grava (conferido byte a byte no teste):
 *   - SuperBlob (0xfade0cc0) no fim do __LINKEDIT, apontado por LC_CODE_SIGNATURE (criado se não existe);
 *   - CodeDirectory (0xfade0c02) v=0x20400 (0x20500 com runtime), páginas de 4 KiB (x86_64, i386) ou 16 KiB (arm64),
 *     SHA-256; com alvo antigo (macOS < 10.11.4, iOS < 11) o CD principal é SHA-1 e o SHA-256 vai como alternativo;
 *   - Requirements vazio (0xfade0c01, 12 bytes), Entitlements em XML (0xfade7171) e em DER (0xfade7172),
 *     o blob CMS vazio (0xfade0b01) da assinatura ad-hoc;
 *   - identificador: -i, senão o __info_plist embutido, senão o nome do arquivo sem extensão; sem ponto no nome, a
 *     assinatura ad-hoc acrescenta "-" + hex("UUID" + LC_UUID) ou, sem LC_UUID, o SHA-1 do cabeçalho e dos load
 *     commands (a regra do Security.framework);
 *   - Mach-O universal: cada fatia é assinada e as fatias voltam alinhadas a 2^14, como o codesign_allocate.
 * Não faz: assinatura com identidade (certificado e CMS de verdade), selo de recursos de bundle (CodeResources),
 * carimbo de tempo. O kernel do mOS não confere assinaturas; o que importa é o arquivo ficar igual ao do macOS
 * (o brew assina ad-hoc todo Mach-O que reescreve, e ferramentas leem o cdhash). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t ms_u8;
typedef uint32_t ms_u32;
typedef uint64_t ms_u64;

/* ---- SHA-1 e SHA-256 (uma passada) ---- */
static ms_u32 ms_rol(ms_u32 x, int n) { return x << n | x >> (32 - n); }
static ms_u32 ms_ror(ms_u32 x, int n) { return x >> n | x << (32 - n); }
static ms_u32 ms_be32(const ms_u8 *p) { return (ms_u32)p[0] << 24 | (ms_u32)p[1] << 16 | (ms_u32)p[2] << 8 | p[3]; }
static void ms_wbe32(ms_u8 *p, ms_u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void ms_wbe64(ms_u8 *p, ms_u64 v) { ms_wbe32(p, (ms_u32)(v >> 32)); ms_wbe32(p + 4, (ms_u32)v); }
static ms_u32 ms_le32(const ms_u8 *p) { return (ms_u32)p[0] | (ms_u32)p[1] << 8 | (ms_u32)p[2] << 16 | (ms_u32)p[3] << 24; }
static ms_u64 ms_le64(const ms_u8 *p) { return (ms_u64)ms_le32(p) | (ms_u64)ms_le32(p + 4) << 32; }
static void ms_wle32(ms_u8 *p, ms_u32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void ms_wle64(ms_u8 *p, ms_u64 v) { ms_wle32(p, (ms_u32)v); ms_wle32(p + 4, (ms_u32)(v >> 32)); }

static void ms_sha1_blk(ms_u32 h[5], const ms_u8 *b) {
    ms_u32 w[80], a = h[0], bb = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++) w[i] = ms_be32(b + 4 * i);
    for (int i = 16; i < 80; i++) w[i] = ms_rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; i++) {
        ms_u32 f, k;
        if (i < 20) { f = (bb & c) | (~bb & d); k = 0x5A827999; }
        else if (i < 40) { f = bb ^ c ^ d; k = 0x6ED9EBA1; }
        else if (i < 60) { f = (bb & c) | (bb & d) | (c & d); k = 0x8F1BBCDC; }
        else { f = bb ^ c ^ d; k = 0xCA62C1D6; }
        ms_u32 t = ms_rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = ms_rol(bb, 30); bb = a; a = t;
    }
    h[0] += a; h[1] += bb; h[2] += c; h[3] += d; h[4] += e;
}
static const ms_u32 MS_K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
    0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
    0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
static void ms_sha256_blk(ms_u32 h[8], const ms_u8 *b) {
    ms_u32 w[64], s[8];
    for (int i = 0; i < 16; i++) w[i] = ms_be32(b + 4 * i);
    for (int i = 16; i < 64; i++) {
        ms_u32 s0 = ms_ror(w[i - 15], 7) ^ ms_ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
        ms_u32 s1 = ms_ror(w[i - 2], 17) ^ ms_ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(s, h, sizeof s);
    for (int i = 0; i < 64; i++) {
        ms_u32 S1 = ms_ror(s[4], 6) ^ ms_ror(s[4], 11) ^ ms_ror(s[4], 25);
        ms_u32 ch = (s[4] & s[5]) ^ (~s[4] & s[6]);
        ms_u32 t1 = s[7] + S1 + ch + MS_K256[i] + w[i];
        ms_u32 S0 = ms_ror(s[0], 2) ^ ms_ror(s[0], 13) ^ ms_ror(s[0], 22);
        ms_u32 mj = (s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]);
        ms_u32 t2 = S0 + mj;
        s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + t1; s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) h[i] += s[i];
}
/* tipo 1 = SHA-1 (20 bytes), 2 = SHA-256 (32 bytes); devolve o tamanho */
static int ms_hash(int type, const ms_u8 *d, ms_u64 n, ms_u8 *out) {
    ms_u32 h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    if (type == 1) { h[0] = 0x67452301; h[1] = 0xEFCDAB89; h[2] = 0x98BADCFE; h[3] = 0x10325476; h[4] = 0xC3D2E1F0; }
    ms_u64 i = 0;
    for (; i + 64 <= n; i += 64) { if (type == 1) ms_sha1_blk(h, d + i); else ms_sha256_blk(h, d + i); }
    ms_u8 last[128] = {0};
    ms_u64 r = n - i;
    memcpy(last, d + i, r);
    last[r] = 0x80;
    int tot = r + 9 > 64 ? 128 : 64;
    ms_wbe64(last + tot - 8, n * 8);
    for (int b = 0; b < tot; b += 64) { if (type == 1) ms_sha1_blk(h, last + b); else ms_sha256_blk(h, last + b); }
    int words = type == 1 ? 5 : 8;
    for (int k = 0; k < words; k++) ms_wbe32(out + 4 * k, h[k]);
    return words * 4;
}
static int ms_hash_len(int type) { return type == 1 ? 20 : 32; }

/* ---- constantes ---- */
#define MS_CSMAGIC_EMBEDDED 0xfade0cc0u
#define MS_CSMAGIC_CD 0xfade0c02u
#define MS_CSMAGIC_REQS 0xfade0c01u
#define MS_CSMAGIC_ENT 0xfade7171u
#define MS_CSMAGIC_ENTDER 0xfade7172u
#define MS_CSMAGIC_CMS 0xfade0b01u
#define MS_CS_ADHOC 0x2u
#define MS_CS_RUNTIME 0x10000u
#define MS_CS_LINKER_SIGNED 0x20000u
#define MS_LC_SEGMENT 0x1u
#define MS_LC_SEGMENT_64 0x19u
#define MS_LC_UUID 0x1bu
#define MS_LC_CODE_SIGNATURE 0x1du
#define MS_LC_VERSION_MIN_MACOSX 0x24u
#define MS_LC_VERSION_MIN_IPHONEOS 0x25u
#define MS_LC_BUILD_VERSION 0x32u
#define MS_CPU_X86_64 0x01000007
#define MS_CPU_ARM64 0x0100000c

typedef struct {
    char *identifier;      /* -i; NULL = o padrão */
    ms_u32 flags;          /* -o (além do adhoc) */
    int flags_set;
    const ms_u8 *ent; ms_u64 entn;   /* --entitlements (XML) */
    int preserve_ident, preserve_ent, preserve_reqs, preserve_flags, preserve_runtime;
    int force;
    const char *basename;  /* nome do arquivo, para o identificador padrão */
    int host_cpu;          /* fatia que dá o identificador de um universal (a da máquina, como o macOS) */
} ms_opts;

typedef struct {
    int is64, cputype, cpusub, filetype;
    ms_u32 ncmds, sizeofcmds, hdr;
    ms_u64 lc_sig;         /* deslocamento do LC_CODE_SIGNATURE (0 = não tem) */
    ms_u32 sig_off, sig_size;
    ms_u64 lc_linkedit;    /* deslocamento do load command do __LINKEDIT */
    ms_u64 le_fileoff, le_filesize, le_vmsize;
    ms_u64 text_fileoff, text_filesize;
    ms_u64 first_sect;     /* menor deslocamento de dados de seção (espaço para mais load commands) */
    const ms_u8 *uuid;
    ms_u32 platform, minos, sdk;
    const ms_u8 *info_plist; ms_u64 info_plist_n;
} ms_macho;

static const char *ms_err = "";

static int ms_parse(const ms_u8 *d, ms_u64 n, ms_macho *m) {
    memset(m, 0, sizeof *m);
    if (n < 28) { ms_err = "arquivo curto"; return -1; }
    ms_u32 mg = ms_le32(d);
    if (mg == 0xfeedfacf) m->is64 = 1;
    else if (mg != 0xfeedface) { ms_err = "não é Mach-O"; return -1; }
    m->cputype = (int)ms_le32(d + 4); m->cpusub = (int)ms_le32(d + 8); m->filetype = (int)ms_le32(d + 12);
    m->ncmds = ms_le32(d + 16); m->sizeofcmds = ms_le32(d + 20);
    m->hdr = m->is64 ? 32 : 28;
    if ((ms_u64)m->hdr + m->sizeofcmds > n) { ms_err = "load commands fora do arquivo"; return -1; }
    m->first_sect = n;
    ms_u64 o = m->hdr;
    for (ms_u32 i = 0; i < m->ncmds; i++) {
        if (o + 8 > m->hdr + m->sizeofcmds) { ms_err = "load command quebrado"; return -1; }
        ms_u32 cmd = ms_le32(d + o), sz = ms_le32(d + o + 4);
        if (sz < 8 || o + sz > m->hdr + m->sizeofcmds) { ms_err = "load command quebrado"; return -1; }
        if (cmd == MS_LC_SEGMENT_64 || cmd == MS_LC_SEGMENT) {
            int w = cmd == MS_LC_SEGMENT_64;
            const ms_u8 *s = d + o;
            char nm[17] = {0};
            memcpy(nm, s + 8, 16);
            ms_u64 vmsize = w ? ms_le64(s + 32) : ms_le32(s + 28);
            ms_u64 fo = w ? ms_le64(s + 40) : ms_le32(s + 32);
            ms_u64 fs = w ? ms_le64(s + 48) : ms_le32(s + 36);
            ms_u32 nsect = ms_le32(s + (w ? 64 : 48));
            if (!strcmp(nm, "__LINKEDIT")) { m->lc_linkedit = o; m->le_fileoff = fo; m->le_filesize = fs; m->le_vmsize = vmsize; }
            if (!strcmp(nm, "__TEXT")) { m->text_fileoff = fo; m->text_filesize = fs; }
            ms_u64 so = o + (w ? 72 : 56);
            for (ms_u32 k = 0; k < nsect && so + (w ? 80 : 68) <= o + sz; k++, so += w ? 80 : 68) {
                const ms_u8 *sc = d + so;
                char sn[17] = {0}, sg[17] = {0};
                memcpy(sn, sc, 16); memcpy(sg, sc + 16, 16);
                ms_u64 ssize = w ? ms_le64(sc + 40) : ms_le32(sc + 36);
                ms_u32 soff = ms_le32(sc + (w ? 48 : 40));
                ms_u32 sflags = ms_le32(sc + (w ? 64 : 56));
                int zerofill = (sflags & 0xff) == 1 || (sflags & 0xff) == 0xc || (sflags & 0xff) == 0x12;
                if (soff && !zerofill && soff < m->first_sect) m->first_sect = soff;
                if (!strcmp(sn, "__info_plist") && !strcmp(sg, "__TEXT") && soff && soff + ssize <= n) {
                    m->info_plist = d + soff; m->info_plist_n = ssize;
                }
            }
        } else if (cmd == MS_LC_CODE_SIGNATURE && sz >= 16) {
            m->lc_sig = o; m->sig_off = ms_le32(d + o + 8); m->sig_size = ms_le32(d + o + 12);
        } else if (cmd == MS_LC_UUID && sz == 24) {
            m->uuid = d + o + 8;
        } else if (cmd == MS_LC_BUILD_VERSION && sz >= 24) {
            m->platform = ms_le32(d + o + 8); m->minos = ms_le32(d + o + 12); m->sdk = ms_le32(d + o + 16);
        } else if ((cmd == MS_LC_VERSION_MIN_MACOSX || cmd == MS_LC_VERSION_MIN_IPHONEOS) && sz >= 16) {
            m->platform = cmd == MS_LC_VERSION_MIN_MACOSX ? 1 : 2; m->minos = ms_le32(d + o + 8); m->sdk = ms_le32(d + o + 12);
        }
        o += sz;
    }
    if (!m->lc_linkedit) { ms_err = "sem segmento __LINKEDIT"; return -1; }
    if (m->lc_sig && (ms_u64)m->sig_off + m->sig_size > n) { ms_err = "assinatura fora do arquivo"; return -1; }
    return 0;
}

static int ms_page_shift(const ms_macho *m) { return m->cputype == MS_CPU_ARM64 ? 14 : 12; }

/* ---- leitura de uma assinatura existente ---- */
typedef struct { ms_u32 type; const ms_u8 *p; ms_u32 n; } ms_blob;
typedef struct { ms_blob b[16]; int n; } ms_sb;

static int ms_superblob(const ms_u8 *d, ms_u64 n, const ms_macho *m, ms_sb *sb) {
    sb->n = 0;
    if (!m->lc_sig || m->sig_size < 12) return -1;
    const ms_u8 *s = d + m->sig_off;
    if (ms_be32(s) != MS_CSMAGIC_EMBEDDED) return -1;
    ms_u32 len = ms_be32(s + 4), cnt = ms_be32(s + 8);
    if (len > m->sig_size || 12 + (ms_u64)cnt * 8 > len) return -1;
    for (ms_u32 i = 0; i < cnt && sb->n < 16; i++) {
        ms_u32 t = ms_be32(s + 12 + 8 * i), off = ms_be32(s + 16 + 8 * i);
        if (off + 8 > len) return -1;
        ms_u32 bl = ms_be32(s + off + 4);
        if (bl < 8 || off + bl > len) return -1;
        sb->b[sb->n++] = (ms_blob){t, s + off, bl};
    }
    (void)n;
    return 0;
}
static const ms_blob *ms_find(const ms_sb *sb, ms_u32 type) {
    for (int i = 0; i < sb->n; i++) if (sb->b[i].type == type) return &sb->b[i];
    return NULL;
}

/* ---- entitlements: plist XML -> DER (o formato que o macOS grava no slot 7) ---- */
typedef struct { ms_u8 *p; size_t n, cap; } ms_buf;
static void ms_put(ms_buf *b, const void *d, size_t n) {
    if (b->n + n > b->cap) { b->cap = (b->n + n) * 2 + 64; b->p = realloc(b->p, b->cap); }
    memcpy(b->p + b->n, d, n); b->n += n;
}
static void ms_put8(ms_buf *b, ms_u8 v) { ms_put(b, &v, 1); }
static void ms_der_tl(ms_buf *b, ms_u8 tag, size_t len) {
    ms_put8(b, tag);
    if (len < 0x80) ms_put8(b, (ms_u8)len);
    else {
        ms_u8 t[8]; int k = 0;
        for (size_t l = len; l; l >>= 8) t[k++] = (ms_u8)l;
        ms_put8(b, 0x80 | k);
        while (k) ms_put8(b, t[--k]);
    }
}
static void ms_der_wrap(ms_buf *b, ms_u8 tag, const ms_buf *in) { ms_der_tl(b, tag, in->n); ms_put(b, in->p, in->n); }

typedef struct { const char *s, *e; } ms_x;
static void ms_xskip(ms_x *x) {
    for (;;) {
        while (x->s < x->e && (*x->s == ' ' || *x->s == '\t' || *x->s == '\n' || *x->s == '\r')) x->s++;
        if (x->e - x->s >= 4 && !memcmp(x->s, "<!--", 4)) {
            const char *c = x->s + 4;
            while (c + 3 <= x->e && memcmp(c, "-->", 3)) c++;
            x->s = c + 3 <= x->e ? c + 3 : x->e;
            continue;
        }
        if (x->e - x->s >= 2 && x->s[0] == '<' && (x->s[1] == '?' || x->s[1] == '!')) {
            while (x->s < x->e && *x->s != '>') x->s++;
            if (x->s < x->e) x->s++;
            continue;
        }
        return;
    }
}
/* lê "<tag>" ou "<tag/>"; devolve 1 = abriu, 2 = vazio; nome em nm */
static int ms_xtag(ms_x *x, char *nm, size_t cap) {
    ms_xskip(x);
    if (x->s >= x->e || *x->s != '<') return 0;
    const char *p = x->s + 1;
    size_t k = 0;
    while (p < x->e && *p != '>' && *p != '/' && *p != ' ') { if (k + 1 < cap) nm[k++] = *p; p++; }
    nm[k] = 0;
    while (p < x->e && *p != '>') p++;
    if (p >= x->e) return 0;
    int empty = p[-1] == '/';
    x->s = p + 1;
    return empty ? 2 : 1;
}
/* texto até "</tag>", com as entidades básicas decodificadas */
static int ms_xtext(ms_x *x, const char *nm, ms_buf *out) {
    char close[40];
    snprintf(close, sizeof close, "</%s>", nm);
    size_t cl = strlen(close);
    const char *p = x->s;
    while (p + cl <= x->e && memcmp(p, close, cl)) p++;
    if (p + cl > x->e) return -1;
    for (const char *c = x->s; c < p; c++) {
        if (*c == '&') {
            static const struct { const char *e; char ch; } E[] = {{"&lt;", '<'}, {"&gt;", '>'}, {"&amp;", '&'}, {"&quot;", '"'}, {"&apos;", '\''}};
            int hit = 0;
            for (size_t i = 0; i < sizeof E / sizeof E[0]; i++) {
                size_t l = strlen(E[i].e);
                if ((size_t)(p - c) >= l && !memcmp(c, E[i].e, l)) { ms_put8(out, (ms_u8)E[i].ch); c += l - 1; hit = 1; break; }
            }
            if (hit) continue;
        }
        ms_put8(out, (ms_u8)*c);
    }
    x->s = p + cl;
    return 0;
}
static int ms_xclose(ms_x *x, const char *nm) {
    char close[40];
    snprintf(close, sizeof close, "</%s>", nm);
    ms_xskip(x);
    size_t cl = strlen(close);
    if ((size_t)(x->e - x->s) < cl || memcmp(x->s, close, cl)) return -1;
    x->s += cl;
    return 0;
}
static int ms_der_value(ms_x *x, ms_buf *out, int depth);
typedef struct { ms_buf key, val; } ms_kv;
static int ms_kvcmp(const void *a, const void *b) {
    const ms_kv *p = a, *q = b;
    size_t n = p->key.n < q->key.n ? p->key.n : q->key.n;
    int c = memcmp(p->key.p, q->key.p, n);
    return c ? c : (p->key.n < q->key.n ? -1 : p->key.n > q->key.n);
}
static int ms_der_dict(ms_x *x, ms_buf *out, int depth) {   /* depois de <dict> */
    ms_kv *kv = NULL; int nkv = 0, rc = 0;
    for (;;) {
        ms_xskip(x);
        if (x->e - x->s >= 7 && !memcmp(x->s, "</dict>", 7)) { x->s += 7; break; }
        char nm[32];
        if (ms_xtag(x, nm, sizeof nm) != 1 || strcmp(nm, "key")) { rc = -1; break; }
        kv = realloc(kv, sizeof *kv * (nkv + 1));
        memset(&kv[nkv], 0, sizeof *kv);
        if (ms_xtext(x, "key", &kv[nkv].key) || ms_der_value(x, &kv[nkv].val, depth + 1)) { nkv++; rc = -1; break; }
        nkv++;
    }
    if (!rc) {
        qsort(kv, nkv, sizeof *kv, ms_kvcmp);
        ms_buf body = {0};
        for (int i = 0; i < nkv; i++) {
            ms_buf pair = {0};
            ms_der_tl(&pair, 0x0c, kv[i].key.n); ms_put(&pair, kv[i].key.p, kv[i].key.n);
            ms_put(&pair, kv[i].val.p, kv[i].val.n);
            ms_der_wrap(&body, 0x30, &pair);
            free(pair.p);
        }
        ms_der_wrap(out, 0xb0, &body);
        free(body.p);
    }
    for (int i = 0; i < nkv; i++) { free(kv[i].key.p); free(kv[i].val.p); }
    free(kv);
    return rc;
}
static int ms_der_value(ms_x *x, ms_buf *out, int depth) {
    char nm[32];
    if (depth > 32) return -1;
    int t = ms_xtag(x, nm, sizeof nm);
    if (!t) return -1;
    if (!strcmp(nm, "true") || !strcmp(nm, "false")) {
        if (t == 1 && ms_xclose(x, nm)) return -1;
        ms_u8 v[3] = {0x01, 0x01, (ms_u8)(nm[0] == 't' ? 0xff : 0x00)};
        ms_put(out, v, 3);
        return 0;
    }
    if (!strcmp(nm, "string")) {
        ms_buf s = {0};
        if (t == 1 && ms_xtext(x, "string", &s)) return -1;
        ms_der_tl(out, 0x0c, s.n); if (s.n) ms_put(out, s.p, s.n);
        free(s.p);
        return 0;
    }
    if (!strcmp(nm, "integer")) {
        ms_buf s = {0};
        if (t != 1 || ms_xtext(x, "integer", &s)) return -1;
        ms_put8(&s, 0);
        long long v = strtoll((char *)s.p, NULL, 0);
        free(s.p);
        ms_u8 tmp[9]; int k = 0;
        do { tmp[k++] = (ms_u8)v; v >>= 8; } while (k < 9 && !((v == 0 && !(tmp[k - 1] & 0x80)) || (v == -1 && (tmp[k - 1] & 0x80))));
        ms_der_tl(out, 0x02, k);
        while (k) ms_put8(out, tmp[--k]);
        return 0;
    }
    if (!strcmp(nm, "array")) {
        ms_buf body = {0};
        if (t == 1) for (;;) {
            ms_xskip(x);
            if (x->e - x->s >= 8 && !memcmp(x->s, "</array>", 8)) { x->s += 8; break; }
            if (ms_der_value(x, &body, depth + 1)) { free(body.p); return -1; }
        }
        ms_der_wrap(out, 0x30, &body);
        free(body.p);
        return 0;
    }
    if (!strcmp(nm, "dict")) {
        if (t == 2) { ms_der_tl(out, 0xb0, 0); return 0; }
        return ms_der_dict(x, out, depth);
    }
    return -1;   /* data, date, real: o macOS também recusa nos entitlements do DER */
}
/* plist XML de entitlements -> blob DER (0xfade7172); NULL se não deu */
static ms_u8 *ms_ent_der(const ms_u8 *xml, ms_u64 n, ms_u32 *outn) {
    ms_x x = {(const char *)xml, (const char *)xml + n};
    char nm[32];
    if (ms_xtag(&x, nm, sizeof nm) != 1 || strcmp(nm, "plist")) return NULL;
    ms_buf v = {0};
    if (ms_der_value(&x, &v, 0)) { free(v.p); return NULL; }
    ms_buf inner = {0}, top = {0};
    ms_u8 ver[3] = {0x02, 0x01, 0x01};
    ms_put(&inner, ver, 3);
    ms_put(&inner, v.p, v.n);
    ms_der_wrap(&top, 0x70, &inner);
    ms_u8 *blob = malloc(top.n + 8);
    ms_wbe32(blob, MS_CSMAGIC_ENTDER); ms_wbe32(blob + 4, (ms_u32)(top.n + 8));
    memcpy(blob + 8, top.p, top.n);
    *outn = (ms_u32)(top.n + 8);
    free(v.p); free(inner.p); free(top.p);
    return blob;
}

/* CFBundleIdentifier de um plist XML (o __info_plist embutido) */
static char *ms_plist_bundle_id(const ms_u8 *p, ms_u64 n) {
    const char *k = "<key>CFBundleIdentifier</key>";
    size_t kl = strlen(k);
    for (ms_u64 i = 0; i + kl <= n; i++) {
        if (memcmp(p + i, k, kl)) continue;
        ms_x x = {(const char *)p + i + kl, (const char *)p + n};
        char nm[32];
        if (ms_xtag(&x, nm, sizeof nm) != 1 || strcmp(nm, "string")) return NULL;
        ms_buf s = {0};
        if (ms_xtext(&x, "string", &s)) { free(s.p); return NULL; }
        ms_put8(&s, 0);
        return (char *)s.p;
    }
    return NULL;
}

/* identificador padrão (a regra do Security.framework) */
static char *ms_default_ident(const ms_u8 *d, const ms_macho *m, const ms_opts *o, int adhoc) {
    char *id = NULL;
    if (m->info_plist) id = ms_plist_bundle_id(m->info_plist, m->info_plist_n);
    if (!id) {
        const char *b = o->basename ? o->basename : "a.out";
        id = strdup(b);
        char *dot = strrchr(id, '.');
        if (dot && dot != id) *dot = 0;
    }
    if (adhoc && !strchr(id, '.')) {
        ms_u8 raw[20]; int rn;
        if (m->uuid) { memcpy(raw, "UUID", 4); memcpy(raw + 4, m->uuid, 16); rn = 20; }
        else {   /* sem LC_UUID: SHA-1 do mach_header (28 bytes) e dos load commands */
            ms_u8 *t = malloc(28 + m->sizeofcmds);
            memcpy(t, d, 28); memcpy(t + 28, d + m->hdr, m->sizeofcmds);
            ms_hash(1, t, 28 + m->sizeofcmds, raw); rn = 20;
            free(t);
        }
        size_t il = strlen(id);
        char *r = malloc(il + 2 + 2 * rn);
        memcpy(r, id, il);
        r[il] = '-';
        for (int i = 0; i < rn; i++) { r[il + 1 + 2 * i] = "0123456789abcdef"[raw[i] >> 4]; r[il + 2 + 2 * i] = "0123456789abcdef"[raw[i] & 15]; }
        r[il + 1 + 2 * rn] = 0;
        free(id);
        id = r;
    }
    return id;
}

/* versão antiga do alvo: o macOS grava também um CodeDirectory SHA-1 */
static int ms_wants_sha1(const ms_macho *m) {
    if (!m->minos) return 0;
    if (m->platform == 1) return m->minos < (10u << 16 | 11u << 8 | 4u);
    if (m->platform == 2 || m->platform == 3) return m->minos < (11u << 16);   /* iOS, tvOS */
    if (m->platform == 4) return m->minos < (4u << 16);                         /* watchOS */
    return 0;
}

/* CodeDirectory pronto (sem os hashes de código, que vêm depois) */
typedef struct {
    int htype, hlen, nspecial, ncode, version;
    ms_u32 len, hashoff;
    ms_u8 *p;
} ms_cd;

static void ms_cd_build(ms_cd *cd, int htype, const char *ident, ms_u32 flags, ms_u32 codelimit, int pshift,
                        const ms_macho *m, int nspecial, ms_u32 runtime) {
    memset(cd, 0, sizeof *cd);
    cd->htype = htype; cd->hlen = ms_hash_len(htype);
    cd->nspecial = nspecial;
    cd->ncode = (int)((codelimit + (1u << pshift) - 1) >> pshift);
    cd->version = (flags & MS_CS_RUNTIME) ? 0x20500 : 0x20400;
    ms_u32 hdr = cd->version == 0x20500 ? 96 : 88;
    ms_u32 idl = (ms_u32)strlen(ident) + 1;
    cd->hashoff = hdr + idl + (ms_u32)nspecial * cd->hlen;
    cd->len = cd->hashoff + (ms_u32)cd->ncode * cd->hlen;
    ms_u8 *p = cd->p = calloc(1, cd->len);
    ms_wbe32(p, MS_CSMAGIC_CD); ms_wbe32(p + 4, cd->len); ms_wbe32(p + 8, cd->version); ms_wbe32(p + 12, flags);
    ms_wbe32(p + 16, cd->hashoff); ms_wbe32(p + 20, hdr); ms_wbe32(p + 24, nspecial); ms_wbe32(p + 28, cd->ncode);
    ms_wbe32(p + 32, codelimit);
    p[36] = (ms_u8)cd->hlen; p[37] = (ms_u8)htype; p[38] = 0; p[39] = (ms_u8)pshift;
    ms_wbe64(p + 64, m->text_fileoff);
    ms_wbe64(p + 72, m->text_filesize);
    ms_wbe64(p + 80, m->filetype == 2 ? 1 : 0);   /* CS_EXECSEG_MAIN_BINARY */
    if (cd->version == 0x20500) ms_wbe32(p + 88, runtime);
    memcpy(p + hdr, ident, idl);
}

/* a parte que interessa do resultado */
typedef struct { ms_u8 *d; ms_u64 n; int replaced; } ms_out;

static ms_u32 ms_align(ms_u32 v, ms_u32 a) { return (v + a - 1) & ~(a - 1); }

/* assina uma fatia; d/n é a fatia original */
static int ms_sign_thin(const ms_u8 *d, ms_u64 n, const ms_opts *o, ms_out *out, char **ident_out) {
    ms_macho m;
    if (ms_parse(d, n, &m)) return -1;
    ms_sb old = {0};
    int had = m.lc_sig && !ms_superblob(d, n, &m, &old);
    if (m.lc_sig && !had && m.sig_size) { /* assinatura que não se lê: refaz por cima */ }
    out->replaced = m.lc_sig != 0;
    /* identificador */
    char *ident = NULL;
    const ms_blob *ocd = had ? ms_find(&old, 0) : NULL;
    if (o->identifier) ident = strdup(o->identifier);
    else if (o->preserve_ident && ocd && ocd->n > 24) {
        ms_u32 io = ms_be32(ocd->p + 20);
        if (io < ocd->n) ident = strndup((const char *)ocd->p + io, ocd->n - io);
    }
    if (!ident) ident = ms_default_ident(d, &m, o, 1);
    /* flags */
    ms_u32 flags = MS_CS_ADHOC, runtime = 0;
    if (o->flags_set) flags |= o->flags;
    if (o->preserve_flags && ocd && ocd->n >= 16) flags |= ms_be32(ocd->p + 12) & ~(MS_CS_LINKER_SIGNED);
    flags &= ~MS_CS_LINKER_SIGNED;
    if (o->preserve_runtime && ocd && ocd->n >= 96 && ms_be32(ocd->p + 8) >= 0x20500) {
        runtime = ms_be32(ocd->p + 88);
        if (runtime) flags |= MS_CS_RUNTIME;
    }
    if ((flags & MS_CS_RUNTIME) && !runtime) runtime = m.sdk;
    /* blobs especiais */
    ms_u8 reqs[12];
    ms_wbe32(reqs, MS_CSMAGIC_REQS); ms_wbe32(reqs + 4, 12); ms_wbe32(reqs + 8, 0);
    const ms_u8 *rq = reqs; ms_u32 rqn = 12;
    if (o->preserve_reqs && had) { const ms_blob *b = ms_find(&old, 2); if (b) { rq = b->p; rqn = b->n; } }
    ms_u8 *entx = NULL, *entd = NULL; ms_u32 entxn = 0, entdn = 0;
    if (o->ent) {
        entxn = (ms_u32)o->entn + 8;
        entx = malloc(entxn);
        ms_wbe32(entx, MS_CSMAGIC_ENT); ms_wbe32(entx + 4, entxn); memcpy(entx + 8, o->ent, o->entn);
        entd = ms_ent_der(o->ent, o->entn, &entdn);
        if (!entd) { free(entx); free(ident); ms_err = "entitlements: plist XML inválido"; return -1; }
    } else if (o->preserve_ent && had) {
        const ms_blob *b = ms_find(&old, 5), *c = ms_find(&old, 7);
        if (b) { entxn = b->n; entx = malloc(entxn); memcpy(entx, b->p, entxn); }
        if (c) { entdn = c->n; entd = malloc(entdn); memcpy(entd, c->p, entdn); }
    }
    int nspecial = entd ? 7 : entx ? 5 : 2;
    /* onde a assinatura fica */
    ms_u32 base;
    int add_lc = 0;
    if (m.lc_sig) base = m.sig_off;
    else {
        base = ms_align((ms_u32)(m.le_fileoff + m.le_filesize), 16);
        add_lc = 1;
        if ((ms_u64)m.hdr + m.sizeofcmds + 16 > m.first_sect) {
            free(ident); free(entx); free(entd);
            ms_err = "não há espaço para o load command LC_CODE_SIGNATURE";
            return -1;
        }
    }
    int pshift = ms_page_shift(&m);
    int sha1 = ms_wants_sha1(&m);
    int types[2] = {sha1 ? 1 : 2, 2};
    int ncd = sha1 ? 2 : 1;
    ms_cd cds[2];
    ms_u8 special[2][8][32];
    memset(special, 0, sizeof special);
    for (int i = 0; i < ncd; i++) {
        ms_hash(types[i], rq, rqn, special[i][2]);
        if (entx) ms_hash(types[i], entx, entxn, special[i][5]);
        if (entd) ms_hash(types[i], entd, entdn, special[i][7]);
        if (m.info_plist) ms_hash(types[i], m.info_plist, m.info_plist_n, special[i][1]);
        ms_cd_build(&cds[i], types[i], ident, flags, base, pshift, &m, nspecial, runtime);
        for (int s = 1; s <= nspecial; s++) memcpy(cds[i].p + cds[i].hashoff - (ms_u32)s * cds[i].hlen, special[i][s], cds[i].hlen);
    }
    /* SuperBlob: CD(0), requisitos(2), entitlements(5), DER(7), CD alternativo(0x1000), CMS(0x10000) */
    ms_u32 btype[8]; const ms_u8 *bp[8]; ms_u32 bn[8]; int nb = 0;
    ms_u8 cms[8];
    ms_wbe32(cms, MS_CSMAGIC_CMS); ms_wbe32(cms + 4, 8);
    btype[nb] = 0; bp[nb] = cds[0].p; bn[nb++] = cds[0].len;
    btype[nb] = 2; bp[nb] = rq; bn[nb++] = rqn;
    if (entx) { btype[nb] = 5; bp[nb] = entx; bn[nb++] = entxn; }
    if (entd) { btype[nb] = 7; bp[nb] = entd; bn[nb++] = entdn; }
    if (ncd == 2) { btype[nb] = 0x1000; bp[nb] = cds[1].p; bn[nb++] = cds[1].len; }
    btype[nb] = 0x10000; bp[nb] = cms; bn[nb++] = 8;
    ms_u32 sblen = 12 + 8 * nb;
    for (int i = 0; i < nb; i++) sblen += bn[i];
    /* a reserva que o codesign da Apple deixa: ele estima cada CodeDirectory com o cabeçalho da v0x20500 (96 bytes)
     * e arredonda a 16 (medido no macOS: o resultado bate com 10 binários de tamanhos diferentes) */
    ms_u32 est = sblen;
    for (int i = 0; i < ncd; i++) if (cds[i].version == 0x20400) est += 8;
    ms_u32 ds = ms_align(est, 16);
    /* imagem nova: [0, base) + assinatura */
    ms_u64 total = (ms_u64)base + ds;
    ms_u8 *w = calloc(1, total);
    memcpy(w, d, n < base ? n : base);
    /* com o mesmo tamanho reservado, o codesign da Apple grava por cima da assinatura antiga e o resto da reserva
     * fica com os bytes velhos (medido); só com outro tamanho a reserva sai zerada */
    if (m.lc_sig && m.sig_size == ds && (ms_u64)base + ds <= n) memcpy(w + base, d + base, ds);
    if (add_lc) {
        ms_u64 at = m.hdr + m.sizeofcmds;
        ms_wle32(w + at, MS_LC_CODE_SIGNATURE); ms_wle32(w + at + 4, 16);
        ms_wle32(w + 16, m.ncmds + 1); ms_wle32(w + 20, m.sizeofcmds + 16);
        m.lc_sig = at;
    }
    ms_wle32(w + m.lc_sig + 8, base); ms_wle32(w + m.lc_sig + 12, ds);
    /* __LINKEDIT cobre a assinatura */
    {
        ms_u64 le = m.lc_linkedit;
        ms_u64 fs = total - m.le_fileoff;
        ms_u64 pg = 0x4000;   /* o codesign_allocate arredonda a 16 KiB também no x86_64 (medido) */
        ms_u64 vs = (fs + pg - 1) & ~(pg - 1);   /* sem max(): o codesign da Apple também encolhe */
        if (m.is64) { ms_wle64(w + le + 32, vs); ms_wle64(w + le + 48, fs); }
        else { ms_wle32(w + le + 28, (ms_u32)vs); ms_wle32(w + le + 36, (ms_u32)fs); }
    }
    /* hashes das páginas */
    for (int i = 0; i < ncd; i++) {
        ms_u32 ps = 1u << pshift;
        for (int k = 0; k < cds[i].ncode; k++) {
            ms_u32 off = (ms_u32)k * ps, len = base - off < ps ? base - off : ps;
            ms_hash(cds[i].htype, w + off, len, cds[i].p + cds[i].hashoff + (ms_u32)k * cds[i].hlen);
        }
    }
    /* grava o SuperBlob */
    ms_u8 *s = w + base;
    ms_wbe32(s, MS_CSMAGIC_EMBEDDED); ms_wbe32(s + 4, sblen); ms_wbe32(s + 8, nb);
    ms_u32 at = 12 + 8 * nb;
    for (int i = 0; i < nb; i++) {
        ms_wbe32(s + 12 + 8 * i, btype[i]); ms_wbe32(s + 16 + 8 * i, at);
        memcpy(s + at, bp[i], bn[i]);
        at += bn[i];
    }
    for (int i = 0; i < ncd; i++) free(cds[i].p);
    free(entx); free(entd);
    out->d = w; out->n = total;
    if (ident_out) *ident_out = ident; else free(ident);
    return 0;
}

/* tira a assinatura de uma fatia */
static int ms_unsign_thin(const ms_u8 *d, ms_u64 n, ms_out *out) {
    ms_macho m;
    if (ms_parse(d, n, &m)) return -1;
    if (!m.lc_sig) { ms_err = "não está assinado"; return 1; }
    ms_u64 total = m.sig_off;
    ms_u8 *w = calloc(1, total ? total : 1);
    memcpy(w, d, total);
    ms_u64 at = m.lc_sig;
    ms_u64 end = m.hdr + m.sizeofcmds;
    memmove(w + at, w + at + 16, end - at - 16);
    memset(w + end - 16, 0, 16);
    ms_wle32(w + 16, m.ncmds - 1); ms_wle32(w + 20, m.sizeofcmds - 16);
    ms_u64 le = m.lc_linkedit > at ? m.lc_linkedit - 16 : m.lc_linkedit;
    ms_u64 fs = total > m.le_fileoff ? total - m.le_fileoff : 0;
    if (m.is64) ms_wle64(w + le + 48, fs); else ms_wle32(w + le + 36, (ms_u32)fs);
    out->d = w; out->n = total; out->replaced = 1;
    return 0;
}

/* ---- universal ---- */
typedef struct { int cputype, cpusub; ms_u32 off, size, align; } ms_arch;
static int ms_fat(const ms_u8 *d, ms_u64 n, ms_arch *a, int cap) {
    if (n < 8 || ms_be32(d) != 0xcafebabe) return 0;
    ms_u32 na = ms_be32(d + 4);
    if (na == 0 || na > (ms_u32)cap || 8 + 20ull * na > n) return -1;
    for (ms_u32 i = 0; i < na; i++) {
        const ms_u8 *p = d + 8 + 20 * i;
        a[i] = (ms_arch){(int)ms_be32(p), (int)ms_be32(p + 4), ms_be32(p + 8), ms_be32(p + 12), ms_be32(p + 16)};
        if ((ms_u64)a[i].off + a[i].size > n) return -1;
    }
    return (int)na;
}

static const char *ms_cpu_name(int cpu, int sub) {
    sub &= 0xffffff;
    if (cpu == MS_CPU_X86_64) return sub == 8 ? "x86_64h" : "x86_64";
    if (cpu == MS_CPU_ARM64) return sub == 2 ? "arm64e" : "arm64";
    if (cpu == 7) return "i386";
    if (cpu == 12) return "arm";
    if (cpu == 18) return "ppc";
    return "unknown";
}

/* assina (ou tira a assinatura, unsign=1) um arquivo inteiro na memória */
static int ms_sign_file(const ms_u8 *d, ms_u64 n, const ms_opts *o, int unsign, ms_out *out, char **ident_out) {
    ms_arch a[16];
    int na = ms_fat(d, n, a, 16);
    if (na < 0) { ms_err = "universal quebrado"; return -1; }
    if (na == 0) return unsign ? ms_unsign_thin(d, n, out) : ms_sign_thin(d, n, o, out, ident_out);
    ms_out sl[16];
    char *ids[16] = {0};
    int any = 0, pick = 0;
    /* a fatia da máquina; entre várias do mesmo tipo, o maior subtipo (arm64e, x86_64h), como o NXFindBestFatArch */
    for (int i = 0, best = -1; i < na; i++)
        if (a[i].cputype == o->host_cpu && (a[i].cpusub & 0xffffff) > best) { pick = i; best = a[i].cpusub & 0xffffff; }
    for (int i = 0; i < na; i++) {
        int r = unsign ? ms_unsign_thin(d + a[i].off, a[i].size, &sl[i]) : ms_sign_thin(d + a[i].off, a[i].size, o, &sl[i], &ids[i]);
        if (r == 1) { sl[i].d = malloc(a[i].size); memcpy(sl[i].d, d + a[i].off, a[i].size); sl[i].n = a[i].size; sl[i].replaced = 0; r = 0; }
        if (r) { for (int k = 0; k < i; k++) { free(sl[k].d); free(ids[k]); } return -1; }
        any |= sl[i].replaced;
    }
    /* sem -i, o identificador é o da fatia da máquina em todas (como o macOS) */
    if (!unsign && !o->identifier) {
        ms_opts o2 = *o;
        o2.identifier = ids[pick];
        for (int i = 0; i < na; i++) {
            if (i == pick || !strcmp(ids[i], ids[pick])) continue;
            free(sl[i].d);
            char *t = NULL;
            if (ms_sign_thin(d + a[i].off, a[i].size, &o2, &sl[i], &t)) return -1;
            free(t);
        }
    }
    ms_u32 off = 0, hdr = 8 + 20 * na;
    for (int i = 0; i < na; i++) {
        ms_u32 al = a[i].align < 14 ? 14 : a[i].align;
        a[i].align = al;
        off = ms_align(i ? off : hdr, 1u << al);
        a[i].off = off;
        a[i].size = (ms_u32)sl[i].n;
        off += a[i].size;
    }
    ms_u8 *w = calloc(1, off);
    ms_wbe32(w, 0xcafebabe); ms_wbe32(w + 4, na);
    for (int i = 0; i < na; i++) {
        ms_u8 *p = w + 8 + 20 * i;
        ms_wbe32(p, a[i].cputype); ms_wbe32(p + 4, a[i].cpusub); ms_wbe32(p + 8, a[i].off); ms_wbe32(p + 12, a[i].size); ms_wbe32(p + 16, a[i].align);
        memcpy(w + a[i].off, sl[i].d, sl[i].n);
        free(sl[i].d);
    }
    for (int i = 0; i < na; i++) { if (ident_out && i == pick) *ident_out = ids[i]; else free(ids[i]); }
    out->d = w; out->n = off; out->replaced = any;
    if (unsign && !any) { free(w); ms_err = "não está assinado"; return 1; }
    return 0;
}

/* ---- conferência ---- */
typedef struct {
    int signed_, valid;
    char why[128];
    char ident[256];
    ms_u32 flags, version, cdlen, nspecial, ncode, codelimit, pshift, htype, runtime;
    ms_u64 execbase, execlimit, execflags;
    ms_u8 cdhash[32];         /* do CD que o macOS escolhe (SHA-256 quando existe) */
    int ncds, cdtypes[4];
    ms_u8 cdhashes[4][32];
    ms_u32 reqcount, reqlen;
    int adhoc, nsig;
    const ms_u8 *entx; ms_u32 entxn;
    ms_u32 platform, minos, sdk;
    int info_bound;
} ms_info;

static int ms_check_thin(const ms_u8 *d, ms_u64 n, ms_info *in) {
    memset(in, 0, sizeof *in);
    ms_macho m;
    if (ms_parse(d, n, &m)) { snprintf(in->why, sizeof in->why, "%s", ms_err); return -1; }
    in->platform = m.platform; in->minos = m.minos; in->sdk = m.sdk;
    if (!m.lc_sig) { snprintf(in->why, sizeof in->why, "code object is not signed at all"); return 0; }
    ms_sb sb;
    if (ms_superblob(d, n, &m, &sb)) { snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); in->signed_ = 1; return 0; }
    in->signed_ = 1;
    const ms_blob *rq = ms_find(&sb, 2);
    if (rq && rq->n >= 12) { in->reqlen = rq->n; in->reqcount = ms_be32(rq->p + 8); }
    const ms_blob *ex = ms_find(&sb, 5);
    if (ex) { in->entx = ex->p + 8; in->entxn = ex->n - 8; }
    in->nsig = ms_find(&sb, 0x10000) ? 1 : 0;
    const ms_blob *cms = ms_find(&sb, 0x10000);
    in->adhoc = !cms || cms->n <= 8;
    int best = -1;
    for (int i = 0; i < sb.n; i++) {
        ms_u32 t = sb.b[i].type;
        if (!(t == 0 || (t >= 0x1000 && t < 0x1005))) continue;
        const ms_u8 *c = sb.b[i].p;
        ms_u32 cl = sb.b[i].n;
        if (ms_be32(c) != MS_CSMAGIC_CD || cl < 44) { snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); return 0; }
        int ht = c[37], hl = c[36], ps = c[39];
        ms_u32 ho = ms_be32(c + 16), nsp = ms_be32(c + 24), nco = ms_be32(c + 28), lim = ms_be32(c + 32);
        if ((ht != 1 && ht != 2) || hl != ms_hash_len(ht) || ho > cl || (ms_u64)nsp * hl > ho || ho + (ms_u64)nco * hl > cl || lim > n) {
            snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); return 0;
        }
        if (in->ncds < 4) { in->cdtypes[in->ncds] = ht; ms_hash(ht, c, cl, in->cdhashes[in->ncds]); in->ncds++; }
        /* páginas */
        ms_u8 h[32];
        ms_u32 psz = ps ? 1u << ps : lim;
        for (ms_u32 k = 0; k < nco; k++) {
            ms_u64 off = (ms_u64)k * psz;
            ms_u64 len = lim - off < psz ? lim - off : psz;
            if (off > lim) { snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); return 0; }
            ms_hash(ht, d + off, len, h);
            if (memcmp(h, c + ho + k * hl, hl)) { snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); return 0; }
        }
        /* slots especiais conferíveis daqui */
        static const ms_u32 slot_blob[8] = {0, 0, 2, 0, 0, 5, 0, 7};
        for (ms_u32 s = 1; s <= nsp && s < 8; s++) {
            const ms_u8 *want = c + ho - s * hl;
            int zero = 1;
            for (int z = 0; z < hl; z++) if (want[z]) { zero = 0; break; }
            if (s == 1) { if (!zero) in->info_bound = 1; continue; }
            if (!slot_blob[s]) continue;
            const ms_blob *b = ms_find(&sb, slot_blob[s]);
            if (!b) { if (!zero) { snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); return 0; } continue; }
            ms_hash(ht, b->p, b->n, h);
            if (memcmp(h, want, hl)) { snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); return 0; }
        }
        if (best < 0 || ht == 2) {
            best = i;
            ms_u32 io = ms_be32(c + 20);
            if (io < cl) snprintf(in->ident, sizeof in->ident, "%.*s", (int)strnlen((const char *)c + io, cl - io), c + io);
            in->flags = ms_be32(c + 12); in->version = ms_be32(c + 8); in->cdlen = cl; in->nspecial = nsp; in->ncode = nco;
            in->codelimit = lim; in->pshift = ps; in->htype = ht;
            if (in->version >= 0x20400 && cl >= 88) { in->execbase = ((ms_u64)ms_be32(c + 64) << 32) | ms_be32(c + 68); in->execlimit = ((ms_u64)ms_be32(c + 72) << 32) | ms_be32(c + 76); in->execflags = ((ms_u64)ms_be32(c + 80) << 32) | ms_be32(c + 84); }
            if (in->version >= 0x20500 && cl >= 96) in->runtime = ms_be32(c + 88);
            ms_hash(ht, c, cl, in->cdhash);
        }
    }
    if (best < 0) { snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); return 0; }
    if (m.sig_off != in->codelimit) { snprintf(in->why, sizeof in->why, "invalid signature (code or signature have been modified)"); return 0; }
    in->valid = 1;
    return 0;
}
