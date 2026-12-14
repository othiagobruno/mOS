/*
 * mOS libSystem — /usr/lib/libarchive.2.dylib (a API do libarchive 3.7, a versão que o macOS traz).
 *
 * Leitura (fluxo: fonte -> filtros -> formato, com janela e sem carregar o arquivo inteiro):
 *   fontes: arquivo, fd, FILE*, memória, callbacks (open/read/skip/seek/close/switch, vários volumes em sequência);
 *   filtros detectados pelo começo: gzip (vários membros), bzip2, xz, lzma (.lzma), lz4 (quadro LZ4F), compress (.Z),
 *            lzip (vários membros), uu (uuencode e base64) e zstd (libarchive_zstd.inc, sem dicionário), em pilha;
 *   formatos: tar (ustar, pax com path/linkpath/size/tempos/ids/xattr/fflags, GNU com nome longo), zip (com o diretório
 *             central quando a fonte é buscável: modo, links simbólicos e __MACOSX como mac_metadata; senão fluxo pelos
 *             cabeçalhos locais; stored, deflate, bzip2 e xz; zip64; descritor de dados; CRC conferido), cpio (newc e
 *             odc), ar (BSD e GNU), raw e vazio.
 * Escrita: tar (ustar, pax, pax restrito, gnutar, v7), zip (deflate ou store, zip64), cpio (newc, odc), ar (BSD, SVR4)
 *          e raw; filtros gzip, bzip2, xz, lzma, lz4, zstd, compress, lzip, uuencode e b64encode em cadeia; saída em arquivo, fd, FILE*, memória ou callbacks, com
 *          o bloco final de 10240 bytes como o libarchive (sem preencher em arquivo comum e memória).
 * Disco: archive_write_disk (arquivos, pastas, links, hard links, fifos; modo, datas, dono, flags, xattrs, quarentena,
 *        AppleDouble do mac_metadata; opções SECURE_*, NO_OVERWRITE, UNLINK, NO_AUTODIR; pastas ajustadas no close) e
 *        archive_read_disk (percorre a árvore com descend, stat, links lógico/físico/híbrido, xattrs, flags, nomes).
 * Entradas: todos os campos, variantes _w (UTF-32) e _utf8, xattrs, esparsos, ACL (POSIX.1e e NFSv4 em texto),
 *           linkresolver, strmode, fflags em texto. archive_match: padrões, datas, donos.
 * 7-Zip: leitura (libarchive_7z.inc), sem AES, BCJ2 e PPMd. xar: leitura e escrita (libarchive_xar.inc). ISO 9660:
 * leitura com Rock Ridge e Joliet (libarchive_iso.inc), sem zisofs.
 * NÃO implementado (falha com mensagem, como um libarchive sem o módulo): escrita de 7zip e iso9660, rar, rar5, cab, lha,
 * warc, mtree e shar; filtros lrzip, lzop, grzip, rpm e programa externo; criptografia
 * de zip; archive_seek_data.
 * Teste: tools/libarchive_mos_test.sh (contra o bsdtar/libarchive do host).
 */
#include "sys.h"
#include <stdarg.h>

typedef int la_wchar;                               /* wchar_t do macOS: UTF-32 */
typedef long la_ssize;

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
char *strdup(const char *s);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
char *strstr(const char *h, const char *n);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
int snprintf(char *b, size_t n, const char *f, ...);
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
long strtol(const char *s, char **e, int b);
long long strtoll(const char *s, char **e, int b);
unsigned long long strtoull(const char *s, char **e, int b);
int open(const char *p, int flags, ...);
int close(int fd);
long read(int fd, void *b, unsigned long n);
long write(int fd, const void *b, unsigned long n);
long pwrite(int fd, const void *b, unsigned long n, long off);
long lseek(int fd, long off, int wh);
int ftruncate(int fd, long len);
int mkdir(const char *p, int mode);
int rmdir(const char *p);
int unlink(const char *p);
int link(const char *a, const char *b);
int symlink(const char *t, const char *p);
long readlink(const char *p, char *b, unsigned long n);
int mkfifo(const char *p, int mode);
int mknod(const char *p, int mode, int dev);
int lstat(const char *p, void *st);
int stat(const char *p, void *st);
int fstat(int fd, void *st);
int chmod(const char *p, int mode);
int fchmod(int fd, int mode);
int lchmod(const char *p, int mode);
int fchown(int fd, int u, int g);
int lchown(const char *p, int u, int g);
int fchflags(int fd, unsigned f);
int lchflags(const char *p, unsigned f);
int futimes(int fd, const void *tv);
int lutimes(const char *p, const void *tv);
int utimes(const char *p, const void *tv);
int umask(int m);
int geteuid(void);
void *opendir(const char *p);
void *readdir(void *d);
int closedir(void *d);
long getxattr(const char *p, const char *n, void *v, size_t s, u32 pos, int o);
long fgetxattr(int fd, const char *n, void *v, size_t s, u32 pos, int o);
long listxattr(const char *p, char *b, size_t s, int o);
int setxattr(const char *p, const char *n, const void *v, size_t s, u32 pos, int o);
int fsetxattr(int fd, const char *n, const void *v, size_t s, u32 pos, int o);
void *getpwuid(int u);
void *getgrgid(int g);
void *getpwnam(const char *n);
void *getgrnam(const char *n);
size_t fread(void *p, size_t s, size_t n, void *f);
size_t fwrite(const void *p, size_t s, size_t n, void *f);
int fileno(void *f);
long time(long *t);
unsigned long crc32(unsigned long crc, const u8 *b, unsigned n);

/* zlib (compression_z.c, deflate cru com alocador do libSystem) */
typedef struct {
    const u8 *next_in; unsigned avail_in; unsigned long total_in;
    u8 *next_out; unsigned avail_out; unsigned long total_out;
    const char *msg; void *state;
    void *zalloc, *zfree, *opaque;
    int data_type; unsigned long adler, reserved;
} z_stream;
int cz_raw_begin(z_stream *z, int encode);
void cz_raw_end(z_stream *z, int encode);
size_t cz_raw_buffer(unsigned char *dst, size_t dn, const unsigned char *src, size_t sn, int encode);
int inflate(z_stream *z, int flush);
int deflate(z_stream *z, int flush);
int inflateReset(z_stream *z);
/* libbz2 */
typedef struct {
    char *next_in; unsigned avail_in, total_in_lo32, total_in_hi32;
    char *next_out; unsigned avail_out, total_out_lo32, total_out_hi32;
    void *state, *bzalloc, *bzfree, *opaque;
} bz_stream;
int BZ2_bzCompressInit(bz_stream *s, int block, int verb, int work);
int BZ2_bzCompress(bz_stream *s, int action);
int BZ2_bzCompressEnd(bz_stream *s);
int BZ2_bzDecompressInit(bz_stream *s, int verb, int small);
int BZ2_bzDecompress(bz_stream *s);
int BZ2_bzDecompressEnd(bz_stream *s);
/* liblzma */
typedef struct {
    const u8 *next_in; size_t avail_in; u64 total_in;
    u8 *next_out; size_t avail_out; u64 total_out;
    const void *allocator; void *internal;
    void *r1, *r2, *r3, *r4;
    u64 ri1, ri2; size_t ri3, ri4; int re1, re2;
} lzma_stream;
int lzma_easy_encoder(lzma_stream *s, u32 preset, int check);
int lzma_stream_decoder(lzma_stream *s, u64 memlimit, u32 flags);
int lzma_alone_decoder(lzma_stream *s, u64 memlimit);
int lzma_lzip_decoder(lzma_stream *s, u64 memlimit, u32 flags);
int lzma_alone_encoder(lzma_stream *s, const void *opts);
int lzma_lzma_preset(void *opts, u32 preset);
int lzma_code(lzma_stream *s, int action);
void lzma_end(lzma_stream *s);
const char *lzma_version_string(void);
/* lz4 frame */
size_t LZ4F_createDecompressionContext(void **ctx, unsigned v);
size_t LZ4F_freeDecompressionContext(void *ctx);
size_t LZ4F_decompress(void *ctx, void *dst, size_t *dn, const void *src, size_t *sn, const void *opt);
size_t LZ4F_createCompressionContext(void **ctx, unsigned v);
size_t LZ4F_freeCompressionContext(void *ctx);
size_t LZ4F_compressBegin(void *ctx, void *dst, size_t cap, const void *prefs);
size_t LZ4F_compressBound(size_t n, const void *prefs);
size_t LZ4F_compressUpdate(void *ctx, void *dst, size_t cap, const void *src, size_t n, const void *opt);
size_t LZ4F_compressEnd(void *ctx, void *dst, size_t cap, const void *opt);
static int lz4f_err(size_t r) { return r > (size_t)-120; }

#define ARCHIVE_EOF 1
#define ARCHIVE_OK 0
#define ARCHIVE_RETRY (-10)
#define ARCHIVE_WARN (-20)
#define ARCHIVE_FAILED (-25)
#define ARCHIVE_FATAL (-30)
#define E_FTYPE 79                                  /* EFTYPE do macOS: ARCHIVE_ERRNO_FILE_FORMAT */
#define E_INVAL 22
#define E_NOMEM 12
#define E_IO 5
#define E_NOENT 2
#define E_EXIST 17
#define E_PERM 1
#define E_NOTSUP 45
#define AE_IFMT 0170000
#define AE_IFREG 0100000
#define AE_IFDIR 0040000
#define AE_IFLNK 0120000
#define AE_IFCHR 0020000
#define AE_IFBLK 0060000
#define AE_IFIFO 0010000
#define AE_IFSOCK 0140000
/* O_* do macOS (o open do libSystem é o do app) */
#define O_RD_ 0
#define O_WRONLY_ 1
#define O_CREAT_ 0x200
#define O_TRUNC_ 0x400
#define O_EXCL_ 0x800
#define O_NOFOLLOW_ 0x100
#define O_DIRECTORY_ 0x100000

enum { F_NONE = 0, F_GZIP = 1, F_BZIP2 = 2, F_COMPRESS = 3, F_PROGRAM = 4, F_LZMA = 5, F_XZ = 6, F_UU = 7, F_RPM = 8,
       F_LZIP = 9, F_LRZIP = 10, F_LZOP = 11, F_GRZIP = 12, F_LZ4 = 13, F_ZSTD = 14, F_B64 = 15 };
#define FMT_CPIO 0x10000
#define FMT_CPIO_ODC 0x10001
#define FMT_CPIO_NEWC 0x10004
#define FMT_CPIO_CRC 0x10005
#define FMT_SHAR 0x20000
#define FMT_TAR 0x30000
#define FMT_USTAR 0x30001
#define FMT_PAX 0x30002
#define FMT_PAXR 0x30003
#define FMT_GNUTAR 0x30004
#define FMT_ISO 0x40000
#define FMT_ZIP 0x50000
#define FMT_EMPTY 0x60000
#define FMT_AR 0x70000
#define FMT_AR_GNU 0x70001
#define FMT_AR_BSD 0x70002
#define FMT_MTREE 0x80000
#define FMT_RAW 0x90000
#define FMT_XAR 0xA0000
#define FMT_LHA 0xB0000
#define FMT_CAB 0xC0000
#define FMT_RAR 0xD0000
#define FMT_7ZIP 0xE0000
#define FMT_WARC 0xF0000
#define FMT_RAR5 0x100000
#define FMT_V7 0x30005                              /* interno: tar v7 (o libarchive anuncia como TAR) */

/* struct stat ($INODE64) do macOS */
#define ST_MODE(s) (*(const u16 *)((const u8 *)(s) + 4))
#define ST_NLINK(s) (*(const u16 *)((const u8 *)(s) + 6))
#define ST_DEV(s) (*(const i32 *)((const u8 *)(s) + 0))
#define ST_INO(s) (*(const u64 *)((const u8 *)(s) + 8))
#define ST_UID(s) (*(const u32 *)((const u8 *)(s) + 16))
#define ST_GID(s) (*(const u32 *)((const u8 *)(s) + 20))
#define ST_RDEV(s) (*(const i32 *)((const u8 *)(s) + 24))
#define ST_TS(s, o) (*(const i64 *)((const u8 *)(s) + (o)))
#define ST_SIZE(s) (*(const i64 *)((const u8 *)(s) + 96))
#define ST_FLAGS(s) (*(const u32 *)((const u8 *)(s) + 116))

/* ================================================================ utilidades */
static char *xstrndup(const char *s, size_t n) { char *d = malloc(n + 1); if (d) { memcpy(d, s, n); d[n] = 0; } return d; }
static int is_ascii(const char *s) { for (; s && *s; s++) if ((u8)*s >= 0x80) return 0; return 1; }

/* UTF-8 <-> UTF-32 */
static la_wchar *u8_to_w(const char *s) {
    if (!s) return 0;
    size_t n = strlen(s);
    la_wchar *w = malloc((n + 1) * sizeof *w), *o = w;
    if (!w) return 0;
    const u8 *p = (const u8 *)s;
    while (*p) {
        u32 c = *p++;
        int k = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        if (k) c &= 0x3f >> k;
        while (k-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
        *o++ = (la_wchar)c;
    }
    *o = 0;
    return w;
}
static char *w_to_u8(const la_wchar *w) {
    if (!w) return 0;
    size_t n = 0;
    while (w[n]) n++;
    char *s = malloc(n * 4 + 1), *o = s;
    if (!s) return 0;
    for (size_t i = 0; i < n; i++) {
        u32 c = (u32)w[i];
        if (c < 0x80) *o++ = (char)c;
        else if (c < 0x800) { *o++ = (char)(0xc0 | c >> 6); *o++ = (char)(0x80 | (c & 0x3f)); }
        else if (c < 0x10000) { *o++ = (char)(0xe0 | c >> 12); *o++ = (char)(0x80 | (c >> 6 & 0x3f)); *o++ = (char)(0x80 | (c & 0x3f)); }
        else { *o++ = (char)(0xf0 | c >> 18); *o++ = (char)(0x80 | (c >> 12 & 0x3f)); *o++ = (char)(0x80 | (c >> 6 & 0x3f)); *o++ = (char)(0x80 | (c & 0x3f)); }
    }
    *o = 0;
    return s;
}

/* texto que cresce */
typedef struct { char *s; size_t n, cap; } sbuf;
static void sb_add(sbuf *b, const void *p, size_t n) {
    if (b->n + n + 1 > b->cap) {
        size_t c = b->cap ? b->cap * 2 : 256;
        while (c < b->n + n + 1) c *= 2;
        char *g = realloc(b->s, c);
        if (!g) return;
        b->s = g; b->cap = c;
    }
    memcpy(b->s + b->n, p, n);
    b->n += n;
    b->s[b->n] = 0;
}
static void sb_str(sbuf *b, const char *s) { sb_add(b, s, strlen(s)); }
static void sb_fmt(sbuf *b, const char *f, ...) {
    char t[512];
    va_list ap; va_start(ap, f);
    int k = vsnprintf(t, sizeof t, f, ap);
    va_end(ap);
    if (k > 0) sb_add(b, t, (size_t)k < sizeof t ? (size_t)k : sizeof t - 1);
}

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void b64_enc(sbuf *b, const u8 *p, size_t n) {
    for (size_t i = 0; i < n; i += 3) {
        u32 v = (u32)p[i] << 16 | (i + 1 < n ? (u32)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
        char q[4] = {B64[v >> 18 & 63], B64[v >> 12 & 63], i + 1 < n ? B64[v >> 6 & 63] : '=', i + 2 < n ? B64[v & 63] : '='};
        sb_add(b, q, 4);
    }
}
static size_t b64_dec(u8 *o, const char *s, size_t n) {
    u32 v = 0; int bits = 0; size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        const char *q = strchr(B64, s[i]);
        if (!q || !s[i]) continue;
        v = v << 6 | (u32)(q - B64); bits += 6;
        if (bits >= 8) { bits -= 8; o[k++] = (u8)(v >> bits); }
    }
    return k;
}

/* ================================================================ entradas */
typedef struct { char *s; la_wchar *w; } astr;
static void as_set(astr *a, const char *s) { char *n = s ? strdup(s) : 0; free(a->s); free(a->w); a->s = n; a->w = 0; }
static void as_setw(astr *a, const la_wchar *w) { char *n = w_to_u8(w); free(a->s); free(a->w); a->s = n; a->w = 0; }
static const la_wchar *as_w(astr *a) { if (!a->s) return 0; if (!a->w) a->w = u8_to_w(a->s); return a->w; }
static void as_free(astr *a) { free(a->s); free(a->w); a->s = 0; a->w = 0; }

typedef struct xat { char *name; void *val; size_t size; struct xat *next; } xat;
typedef struct acle { int type, perm, tag, qual; char *name; la_wchar *wname; struct acle *next; } acle;
enum { S_ATIME = 1, S_MTIME = 2, S_CTIME = 4, S_BTIME = 8, S_SIZE = 16, S_UID = 32, S_GID = 64, S_INO = 128, S_DEV = 256,
       S_PERM = 512, S_TYPE = 1024, S_RDEV = 2048, S_NLINK = 4096 };

typedef struct archive_entry {
    astr path, hardlink, symlink, uname, gname, source;
    u32 mode;
    int set;
    i64 size, uid, gid, ino;
    i64 at, mt, ct, bt;
    long atn, mtn, ctn, btn;
    u64 dev, rdev;
    u32 nlink;
    unsigned long fset, fclr;
    char *fftext;
    xat *xa, *xit;
    i64 (*sp)[2]; int nsp, spit;
    acle *acl, *aclit;
    void *mac; size_t macn;
    int symtype, enc_data, enc_meta;
    u8 st[144];
    char strmode[12];
} archive_entry;

archive_entry *archive_entry_new(void) { return calloc(1, sizeof(archive_entry)); }
archive_entry *archive_entry_new2(void *a) { (void)a; return archive_entry_new(); }
static void xa_clear(archive_entry *e) {
    for (xat *x = e->xa, *n; x; x = n) { n = x->next; free(x->name); free(x->val); free(x); }
    e->xa = e->xit = 0;
}
static void acl_clear(archive_entry *e) {
    for (acle *x = e->acl, *n; x; x = n) { n = x->next; free(x->name); free(x->wname); free(x); }
    e->acl = e->aclit = 0;
}
archive_entry *archive_entry_clear(archive_entry *e) {
    if (!e) return 0;
    as_free(&e->path); as_free(&e->hardlink); as_free(&e->symlink); as_free(&e->uname); as_free(&e->gname); as_free(&e->source);
    free(e->fftext); xa_clear(e); acl_clear(e); free(e->sp); free(e->mac);
    memset(e, 0, sizeof *e);
    return e;
}
void archive_entry_free(archive_entry *e) { if (e) { archive_entry_clear(e); free(e); } }
static void as_copy(astr *d, astr *s) { d->s = s->s ? strdup(s->s) : 0; d->w = 0; }
archive_entry *archive_entry_clone(archive_entry *e) {
    archive_entry *c = archive_entry_new();
    if (!c || !e) return c;
    *c = *e;
    as_copy(&c->path, &e->path); as_copy(&c->hardlink, &e->hardlink); as_copy(&c->symlink, &e->symlink);
    as_copy(&c->uname, &e->uname); as_copy(&c->gname, &e->gname); as_copy(&c->source, &e->source);
    c->fftext = e->fftext ? strdup(e->fftext) : 0;
    c->xa = c->xit = 0;
    xat **t = &c->xa;
    for (xat *x = e->xa; x; x = x->next) {
        xat *n = calloc(1, sizeof *n);
        if (!n) break;
        n->name = strdup(x->name); n->size = x->size; n->val = malloc(x->size ? x->size : 1);
        if (n->val) memcpy(n->val, x->val, x->size);
        *t = n; t = &n->next;
    }
    c->acl = c->aclit = 0;
    acle **ta = &c->acl;
    for (acle *x = e->acl; x; x = x->next) {
        acle *n = calloc(1, sizeof *n);
        if (!n) break;
        *n = *x; n->next = 0; n->wname = 0; n->name = x->name ? strdup(x->name) : 0;
        *ta = n; ta = &n->next;
    }
    if (e->nsp) { c->sp = malloc(sizeof *c->sp * (size_t)e->nsp); if (c->sp) memcpy(c->sp, e->sp, sizeof *c->sp * (size_t)e->nsp); }
    if (e->macn) { c->mac = malloc(e->macn); if (c->mac) memcpy(c->mac, e->mac, e->macn); }
    return c;
}

/* nomes */
#define STRF(fld, nm)                                                                                         \
    const char *archive_entry_##nm(archive_entry *e) { return e ? e->fld.s : 0; }                            \
    const char *archive_entry_##nm##_utf8(archive_entry *e) { return e ? e->fld.s : 0; }                     \
    const la_wchar *archive_entry_##nm##_w(archive_entry *e) { return e ? as_w(&e->fld) : 0; }               \
    void archive_entry_set_##nm(archive_entry *e, const char *s) { if (e) as_set(&e->fld, s); }              \
    void archive_entry_set_##nm##_utf8(archive_entry *e, const char *s) { if (e) as_set(&e->fld, s); }       \
    void archive_entry_copy_##nm(archive_entry *e, const char *s) { if (e) as_set(&e->fld, s); }             \
    void archive_entry_copy_##nm##_w(archive_entry *e, const la_wchar *w) { if (e) as_setw(&e->fld, w); }    \
    int archive_entry_update_##nm##_utf8(archive_entry *e, const char *s) { if (e) as_set(&e->fld, s); return 1; }
STRF(path, pathname)
STRF(uname, uname)
STRF(gname, gname)
const char *archive_entry_hardlink(archive_entry *e) { return e ? e->hardlink.s : 0; }
const char *archive_entry_hardlink_utf8(archive_entry *e) { return e ? e->hardlink.s : 0; }
const la_wchar *archive_entry_hardlink_w(archive_entry *e) { return e ? as_w(&e->hardlink) : 0; }
static void set_hard(archive_entry *e, const char *s) { if (!e) return; as_set(&e->hardlink, s); if (s) as_set(&e->symlink, 0); }
static void set_sym(archive_entry *e, const char *s) { if (!e) return; as_set(&e->symlink, s); if (s) as_set(&e->hardlink, 0); }
void archive_entry_set_hardlink(archive_entry *e, const char *s) { set_hard(e, s); }
void archive_entry_set_hardlink_utf8(archive_entry *e, const char *s) { set_hard(e, s); }
void archive_entry_copy_hardlink(archive_entry *e, const char *s) { set_hard(e, s); }
void archive_entry_copy_hardlink_w(archive_entry *e, const la_wchar *w) { char *s = w_to_u8(w); set_hard(e, s); free(s); }
int archive_entry_update_hardlink_utf8(archive_entry *e, const char *s) { set_hard(e, s); return 1; }
const char *archive_entry_symlink(archive_entry *e) { return e ? e->symlink.s : 0; }
const char *archive_entry_symlink_utf8(archive_entry *e) { return e ? e->symlink.s : 0; }
const la_wchar *archive_entry_symlink_w(archive_entry *e) { return e ? as_w(&e->symlink) : 0; }
void archive_entry_set_symlink(archive_entry *e, const char *s) { set_sym(e, s); }
void archive_entry_set_symlink_utf8(archive_entry *e, const char *s) { set_sym(e, s); }
void archive_entry_copy_symlink(archive_entry *e, const char *s) { set_sym(e, s); }
void archive_entry_copy_symlink_w(archive_entry *e, const la_wchar *w) { char *s = w_to_u8(w); set_sym(e, s); free(s); }
int archive_entry_update_symlink_utf8(archive_entry *e, const char *s) { set_sym(e, s); return 1; }
/* set_link: o link simbólico se houver um, senão o hard link (como o libarchive) */
void archive_entry_set_link(archive_entry *e, const char *s) { if (e && e->symlink.s) set_sym(e, s); else set_hard(e, s); }
void archive_entry_set_link_utf8(archive_entry *e, const char *s) { archive_entry_set_link(e, s); }
void archive_entry_copy_link(archive_entry *e, const char *s) { archive_entry_set_link(e, s); }
void archive_entry_copy_link_w(archive_entry *e, const la_wchar *w) { char *s = w_to_u8(w); archive_entry_set_link(e, s); free(s); }
int archive_entry_update_link_utf8(archive_entry *e, const char *s) { archive_entry_set_link(e, s); return 1; }
const char *archive_entry_sourcepath(archive_entry *e) { return e ? e->source.s : 0; }
const la_wchar *archive_entry_sourcepath_w(archive_entry *e) { return e ? as_w(&e->source) : 0; }
void archive_entry_copy_sourcepath(archive_entry *e, const char *s) { if (e) as_set(&e->source, s); }
void archive_entry_copy_sourcepath_w(archive_entry *e, const la_wchar *w) { if (e) as_setw(&e->source, w); }
int archive_entry_symlink_type(archive_entry *e) { return e ? e->symtype : 0; }
void archive_entry_set_symlink_type(archive_entry *e, int t) { if (e) e->symtype = t; }

/* números */
i64 archive_entry_size(archive_entry *e) { return e ? e->size : 0; }
int archive_entry_size_is_set(archive_entry *e) { return e && (e->set & S_SIZE); }
void archive_entry_set_size(archive_entry *e, i64 s) { if (e) { e->size = s; e->set |= S_SIZE; } }
void archive_entry_unset_size(archive_entry *e) { if (e) { e->size = 0; e->set &= ~S_SIZE; } }
u32 archive_entry_filetype(archive_entry *e) { return e ? e->mode & AE_IFMT : 0; }
int archive_entry_filetype_is_set(archive_entry *e) { return e && (e->set & S_TYPE); }
void archive_entry_set_filetype(archive_entry *e, u32 t) { if (e) { e->mode = (e->mode & ~AE_IFMT) | (t & AE_IFMT); e->set |= S_TYPE; } }
u32 archive_entry_perm(archive_entry *e) { return e ? e->mode & 07777 : 0; }
int archive_entry_perm_is_set(archive_entry *e) { return e && (e->set & S_PERM); }
void archive_entry_set_perm(archive_entry *e, u32 p) { if (e) { e->mode = (e->mode & AE_IFMT) | (p & 07777); e->set |= S_PERM; } }
u32 archive_entry_mode(archive_entry *e) { return e ? e->mode : 0; }
void archive_entry_set_mode(archive_entry *e, u32 m) { if (e) { e->mode = m; e->set |= S_PERM | S_TYPE; } }
i64 archive_entry_uid(archive_entry *e) { return e ? e->uid : 0; }
i64 archive_entry_gid(archive_entry *e) { return e ? e->gid : 0; }
int archive_entry_uid_is_set(archive_entry *e) { return e && (e->set & S_UID); }
int archive_entry_gid_is_set(archive_entry *e) { return e && (e->set & S_GID); }
void archive_entry_set_uid(archive_entry *e, i64 v) { if (e) { e->uid = v; e->set |= S_UID; } }
void archive_entry_set_gid(archive_entry *e, i64 v) { if (e) { e->gid = v; e->set |= S_GID; } }
i64 archive_entry_ino(archive_entry *e) { return e ? e->ino : 0; }
i64 archive_entry_ino64(archive_entry *e) { return e ? e->ino : 0; }
int archive_entry_ino_is_set(archive_entry *e) { return e && (e->set & S_INO); }
void archive_entry_set_ino(archive_entry *e, i64 v) { if (e) { e->ino = v; e->set |= S_INO; } }
void archive_entry_set_ino64(archive_entry *e, i64 v) { archive_entry_set_ino(e, v); }
u32 archive_entry_nlink(archive_entry *e) { return e ? e->nlink : 0; }
void archive_entry_set_nlink(archive_entry *e, u32 n) { if (e) { e->nlink = n; e->set |= S_NLINK; } }
/* dev_t do macOS: maior nos 8 bits de cima, menor nos 24 de baixo */
static u64 mkdev(u64 ma, u64 mi) { return ma << 24 | (mi & 0xffffff); }
u64 archive_entry_dev(archive_entry *e) { return e ? e->dev : 0; }
int archive_entry_dev_is_set(archive_entry *e) { return e && (e->set & S_DEV); }
void archive_entry_set_dev(archive_entry *e, u64 d) { if (e) { e->dev = d; e->set |= S_DEV; } }
u64 archive_entry_devmajor(archive_entry *e) { return e ? e->dev >> 24 : 0; }
u64 archive_entry_devminor(archive_entry *e) { return e ? e->dev & 0xffffff : 0; }
void archive_entry_set_devmajor(archive_entry *e, u64 m) { if (e) { e->dev = mkdev(m, e->dev & 0xffffff); e->set |= S_DEV; } }
void archive_entry_set_devminor(archive_entry *e, u64 m) { if (e) { e->dev = mkdev(e->dev >> 24, m); e->set |= S_DEV; } }
u64 archive_entry_rdev(archive_entry *e) { return e ? e->rdev : 0; }
u64 archive_entry_rdevmajor(archive_entry *e) { return e ? e->rdev >> 24 : 0; }
u64 archive_entry_rdevminor(archive_entry *e) { return e ? e->rdev & 0xffffff : 0; }
void archive_entry_set_rdev(archive_entry *e, u64 d) { if (e) { e->rdev = d; e->set |= S_RDEV; } }
void archive_entry_set_rdevmajor(archive_entry *e, u64 m) { if (e) { e->rdev = mkdev(m, e->rdev & 0xffffff); e->set |= S_RDEV; } }
void archive_entry_set_rdevminor(archive_entry *e, u64 m) { if (e) { e->rdev = mkdev(e->rdev >> 24, m); e->set |= S_RDEV; } }

/* datas */
#define TIMEF(nm, f, fn, bit)                                                                                       \
    i64 archive_entry_##nm(archive_entry *e) { return e ? e->f : 0; }                                              \
    long archive_entry_##nm##_nsec(archive_entry *e) { return e ? e->fn : 0; }                                     \
    int archive_entry_##nm##_is_set(archive_entry *e) { return e && (e->set & bit); }                              \
    void archive_entry_set_##nm(archive_entry *e, i64 t, long ns) {                                                \
        if (!e) return;                                                                                            \
        while (ns < 0) { t--; ns += 1000000000L; }                                                                 \
        while (ns >= 1000000000L) { t++; ns -= 1000000000L; }                                                      \
        e->f = t; e->fn = ns; e->set |= bit;                                                                       \
    }                                                                                                              \
    void archive_entry_unset_##nm(archive_entry *e) { if (e) { e->f = 0; e->fn = 0; e->set &= ~bit; } }
TIMEF(atime, at, atn, S_ATIME)
TIMEF(mtime, mt, mtn, S_MTIME)
TIMEF(ctime, ct, ctn, S_CTIME)
TIMEF(birthtime, bt, btn, S_BTIME)

/* stat */
void archive_entry_copy_stat(archive_entry *e, const void *st) {
    if (!e || !st) return;
    e->mode = ST_MODE(st); e->set |= S_TYPE | S_PERM;
    archive_entry_set_uid(e, ST_UID(st)); archive_entry_set_gid(e, ST_GID(st));
    archive_entry_set_ino(e, (i64)ST_INO(st)); archive_entry_set_nlink(e, ST_NLINK(st));
    archive_entry_set_dev(e, (u64)(u32)ST_DEV(st)); archive_entry_set_rdev(e, (u64)(u32)ST_RDEV(st));
    archive_entry_set_atime(e, ST_TS(st, 32), (long)ST_TS(st, 40));
    archive_entry_set_mtime(e, ST_TS(st, 48), (long)ST_TS(st, 56));
    archive_entry_set_ctime(e, ST_TS(st, 64), (long)ST_TS(st, 72));
    archive_entry_set_birthtime(e, ST_TS(st, 80), (long)ST_TS(st, 88));
    archive_entry_set_size(e, ST_SIZE(st));
    e->fset = ST_FLAGS(st); e->fclr = 0;
}
const void *archive_entry_stat(archive_entry *e) {
    if (!e) return 0;
    u8 *s = e->st;
    memset(s, 0, sizeof e->st);
    *(i32 *)(s + 0) = (i32)e->dev; *(u16 *)(s + 4) = (u16)e->mode; *(u16 *)(s + 6) = (u16)e->nlink;
    *(u64 *)(s + 8) = (u64)e->ino; *(u32 *)(s + 16) = (u32)e->uid; *(u32 *)(s + 20) = (u32)e->gid; *(i32 *)(s + 24) = (i32)e->rdev;
    *(i64 *)(s + 32) = e->at; *(i64 *)(s + 40) = e->atn; *(i64 *)(s + 48) = e->mt; *(i64 *)(s + 56) = e->mtn;
    *(i64 *)(s + 64) = e->ct; *(i64 *)(s + 72) = e->ctn; *(i64 *)(s + 80) = e->bt; *(i64 *)(s + 88) = e->btn;
    *(i64 *)(s + 96) = e->size; *(i64 *)(s + 104) = (e->size + 511) / 512; *(i32 *)(s + 112) = 4096;
    *(u32 *)(s + 116) = (u32)e->fset;
    return s;
}
const char *archive_entry_strmode(archive_entry *e) {
    if (!e) return "";
    static const char perms[] = "rwxrwxrwx";
    char *b = e->strmode;
    u32 t = e->mode & AE_IFMT;
    b[0] = t == AE_IFDIR ? 'd' : t == AE_IFLNK ? 'l' : t == AE_IFCHR ? 'c' : t == AE_IFBLK ? 'b' : t == AE_IFIFO ? 'p' :
           t == AE_IFSOCK ? 's' : '-';
    if (e->hardlink.s) b[0] = 'h';
    for (int i = 0; i < 9; i++) b[1 + i] = e->mode & (0400 >> i) ? perms[i] : '-';
    if (e->mode & 04000) b[3] = b[3] == 'x' ? 's' : 'S';
    if (e->mode & 02000) b[6] = b[6] == 'x' ? 's' : 'S';
    if (e->mode & 01000) b[9] = b[9] == 'x' ? 't' : 'T';
    b[10] = e->acl ? '+' : ' ';
    b[11] = 0;
    return b;
}

/* flags BSD (chflags) */
static const struct { const char *on, *off; unsigned long bit; } FFL[] = {
    {"uappnd", "nouappnd", 0x4}, {"uchg", "nouchg", 0x2}, {"nodump", "dump", 0x1}, {"opaque", "noopaque", 0x8},
    {"hidden", "nohidden", 0x8000}, {"compressed", "nocompressed", 0x20}, {"sappnd", "nosappnd", 0x40000},
    {"schg", "noschg", 0x20000}, {"arch", "noarch", 0x10000}, {"restricted", "norestricted", 0x80000},
    {"sunlnk", "nosunlnk", 0x100000}, {"uunlnk", "nouunlnk", 0x10},
};
void archive_entry_fflags(archive_entry *e, unsigned long *s, unsigned long *c) { if (s) *s = e ? e->fset : 0; if (c) *c = e ? e->fclr : 0; }
void archive_entry_set_fflags(archive_entry *e, unsigned long s, unsigned long c) { if (e) { e->fset = s; e->fclr = c; free(e->fftext); e->fftext = 0; } }
const char *archive_entry_fflags_text(archive_entry *e) {
    if (!e) return 0;
    if (e->fftext) return e->fftext;
    if (!e->fset && !e->fclr) return 0;
    sbuf b = {0};
    for (unsigned i = 0; i < sizeof FFL / sizeof FFL[0]; i++) {
        if (e->fset & FFL[i].bit) { if (b.n) sb_str(&b, ","); sb_str(&b, FFL[i].on); }
        else if (e->fclr & FFL[i].bit) { if (b.n) sb_str(&b, ","); sb_str(&b, FFL[i].off); }
    }
    e->fftext = b.s;
    return e->fftext;
}
const char *archive_entry_copy_fflags_text(archive_entry *e, const char *t) {
    if (!e || !t) return 0;
    const char *bad = 0;
    unsigned long s = 0, c = 0;
    const char *p = t;
    while (*p) {
        while (*p == ',' || *p == ' ' || *p == '\t') p++;
        if (!*p) break;
        const char *q = p;
        while (*q && *q != ',' && *q != ' ' && *q != '\t') q++;
        size_t n = (size_t)(q - p);
        int ok = 0;
        for (unsigned i = 0; i < sizeof FFL / sizeof FFL[0] && !ok; i++) {
            if (strlen(FFL[i].on) == n && !memcmp(p, FFL[i].on, n)) { s |= FFL[i].bit; c &= ~FFL[i].bit; ok = 1; }
            else if (strlen(FFL[i].off) == n && !memcmp(p, FFL[i].off, n)) { c |= FFL[i].bit; s &= ~FFL[i].bit; ok = 1; }
        }
        if (!ok && !bad) bad = p;
        p = q;
    }
    e->fset = s; e->fclr = c;
    free(e->fftext);
    e->fftext = strdup(t);
    return bad;
}
const la_wchar *archive_entry_copy_fflags_text_w(archive_entry *e, const la_wchar *w) {
    char *s = w_to_u8(w);
    const char *bad = archive_entry_copy_fflags_text(e, s);
    free(s);
    return bad ? w : 0;
}

/* xattrs */
void archive_entry_xattr_clear(archive_entry *e) { if (e) xa_clear(e); }
void archive_entry_xattr_add_entry(archive_entry *e, const char *n, const void *v, size_t sz) {
    if (!e || !n) return;
    xat *x = calloc(1, sizeof *x);
    if (!x) return;
    x->name = strdup(n); x->size = sz; x->val = malloc(sz ? sz : 1);
    if (x->val && v) memcpy(x->val, v, sz);
    xat **t = &e->xa;
    while (*t) t = &(*t)->next;
    *t = x;
}
int archive_entry_xattr_count(archive_entry *e) { int n = 0; for (xat *x = e ? e->xa : 0; x; x = x->next) n++; return n; }
int archive_entry_xattr_reset(archive_entry *e) { if (!e) return 0; e->xit = e->xa; return archive_entry_xattr_count(e); }
int archive_entry_xattr_next(archive_entry *e, const char **n, const void **v, size_t *sz) {
    if (!e || !e->xit) { if (n) *n = 0; if (v) *v = 0; if (sz) *sz = 0; return ARCHIVE_WARN; }
    if (n) *n = e->xit->name;
    if (v) *v = e->xit->val;
    if (sz) *sz = e->xit->size;
    e->xit = e->xit->next;
    return ARCHIVE_OK;
}
/* esparsos */
void archive_entry_sparse_clear(archive_entry *e) { if (e) { free(e->sp); e->sp = 0; e->nsp = e->spit = 0; } }
void archive_entry_sparse_add_entry(archive_entry *e, i64 off, i64 len) {
    if (!e || off < 0 || len < 0) return;
    if (e->nsp && e->sp[e->nsp - 1][0] + e->sp[e->nsp - 1][1] == off) { e->sp[e->nsp - 1][1] += len; return; }
    i64 (*n)[2] = realloc(e->sp, sizeof *n * (size_t)(e->nsp + 1));
    if (!n) return;
    e->sp = n; e->sp[e->nsp][0] = off; e->sp[e->nsp][1] = len; e->nsp++;
}
int archive_entry_sparse_count(archive_entry *e) { return e ? e->nsp : 0; }
int archive_entry_sparse_reset(archive_entry *e) { if (!e) return 0; e->spit = 0; return e->nsp; }
int archive_entry_sparse_next(archive_entry *e, i64 *off, i64 *len) {
    if (!e || e->spit >= e->nsp) { if (off) *off = 0; if (len) *len = 0; return ARCHIVE_WARN; }
    if (off) *off = e->sp[e->spit][0];
    if (len) *len = e->sp[e->spit][1];
    e->spit++;
    return ARCHIVE_OK;
}
/* mac_metadata (AppleDouble) */
const void *archive_entry_mac_metadata(archive_entry *e, size_t *n) { if (n) *n = e ? e->macn : 0; return e ? e->mac : 0; }
void archive_entry_copy_mac_metadata(archive_entry *e, const void *p, size_t n) {
    if (!e) return;
    free(e->mac); e->mac = 0; e->macn = 0;
    if (p && n) { e->mac = malloc(n); if (e->mac) { memcpy(e->mac, p, n); e->macn = n; } }
}
const unsigned char *archive_entry_digest(archive_entry *e, int type) { (void)e; (void)type; return 0; }
int archive_entry_is_data_encrypted(archive_entry *e) { return e ? e->enc_data : 0; }
int archive_entry_is_metadata_encrypted(archive_entry *e) { return e ? e->enc_meta : 0; }
int archive_entry_is_encrypted(archive_entry *e) { return e ? (e->enc_data | e->enc_meta) : 0; }
void archive_entry_set_is_data_encrypted(archive_entry *e, char v) { if (e) e->enc_data = v != 0; }
void archive_entry_set_is_metadata_encrypted(archive_entry *e, char v) { if (e) e->enc_meta = v != 0; }

/* ---------------------------------------------------------------- ACL */
#define ACL_ACCESS 0x100
#define ACL_DEFAULT 0x200
#define ACL_ALLOW 0x400
#define ACL_DENY 0x800
#define ACL_AUDIT 0x1000
#define ACL_ALARM 0x2000
#define ACL_POSIX 0x300
#define ACL_NFS4 0x3c00
#define T_USER 10001
#define T_USER_OBJ 10002
#define T_GROUP 10003
#define T_GROUP_OBJ 10004
#define T_MASK 10005
#define T_OTHER 10006
#define T_EVERYONE 10107
void archive_entry_acl_clear(archive_entry *e) { if (e) acl_clear(e); }
int archive_entry_acl_add_entry(archive_entry *e, int type, int perm, int tag, int qual, const char *name) {
    if (!e) return ARCHIVE_FAILED;
    if (!(type & (ACL_POSIX | ACL_NFS4))) return ARCHIVE_FAILED;
    if ((type & ACL_POSIX) && e->acl && (e->acl->type & ACL_NFS4)) return ARCHIVE_FAILED;
    if ((type & ACL_NFS4) && e->acl && (e->acl->type & ACL_POSIX)) return ARCHIVE_FAILED;
    /* a mesma entrada (tipo, tag, id) substitui */
    for (acle *x = e->acl; x; x = x->next)
        if (x->type == type && x->tag == tag && x->qual == qual && (type & ACL_POSIX) && tag != T_USER && tag != T_GROUP) { x->perm = perm; return ARCHIVE_OK; }
    acle *n = calloc(1, sizeof *n);
    if (!n) return ARCHIVE_FATAL;
    n->type = type; n->perm = perm; n->tag = tag; n->qual = qual; n->name = name ? strdup(name) : 0;
    acle **t = &e->acl;
    while (*t) t = &(*t)->next;
    *t = n;
    return ARCHIVE_OK;
}
int archive_entry_acl_add_entry_w(archive_entry *e, int type, int perm, int tag, int qual, const la_wchar *name) {
    char *s = w_to_u8(name);
    int r = archive_entry_acl_add_entry(e, type, perm, tag, qual, s);
    free(s);
    return r;
}
int archive_entry_acl_types(archive_entry *e) { int t = 0; for (acle *x = e ? e->acl : 0; x; x = x->next) t |= x->type; return t; }
int archive_entry_acl_count(archive_entry *e, int want) {
    int n = 0;
    for (acle *x = e ? e->acl : 0; x; x = x->next) if (x->type & want) n++;
    /* ACL POSIX de acesso só com as 3 entradas básicas não conta (é o modo) */
    if ((want & ACL_ACCESS) && n == 0 && e && (e->set & S_PERM)) n = 0;
    return n;
}
static int acl_want;
int archive_entry_acl_reset(archive_entry *e, int want) { if (!e) return 0; e->aclit = e->acl; acl_want = want; return archive_entry_acl_count(e, want); }
int archive_entry_acl_next(archive_entry *e, int want, int *type, int *perm, int *tag, int *qual, const char **name) {
    (void)acl_want;
    while (e && e->aclit && !(e->aclit->type & want)) e->aclit = e->aclit->next;
    if (!e || !e->aclit) { if (type) *type = 0; if (perm) *perm = 0; if (tag) *tag = 0; if (qual) *qual = -1; if (name) *name = 0; return ARCHIVE_EOF; }
    acle *x = e->aclit;
    if (type) *type = x->type;
    if (perm) *perm = x->perm;
    if (tag) *tag = x->tag;
    if (qual) *qual = x->qual;
    if (name) *name = x->name;
    e->aclit = x->next;
    return ARCHIVE_OK;
}
static const char *NFS4P = "rwxpDdaARWcCos";
static const int NFS4B[] = {0x8, 0x10, 0x1, 0x20, 0x800, 0x100, 0x200, 0x400, 0x40, 0x80, 0x1000, 0x2000, 0x4000, 0x8000};
static const char *NFS4F = "fdinSFI";
static const int NFS4FB[] = {0x02000000, 0x04000000, 0x10000000, 0x08000000, 0x20000000, 0x40000000, 0x01000000};
char *archive_entry_acl_to_text(archive_entry *e, la_ssize *len, int flags) {
    if (len) *len = 0;
    if (!e || !e->acl) return 0;
    int want = flags & (ACL_POSIX | ACL_NFS4);
    if (!want) want = (e->acl->type & ACL_NFS4) ? ACL_NFS4 : ACL_POSIX;
    const char *sep = (flags & 0x8) ? "," : "\n";
    sbuf b = {0};
    int first = 1;
    for (acle *x = e->acl; x; x = x->next) {
        if (!(x->type & want)) continue;
        if (!first) sb_str(&b, sep);
        first = 0;
        if ((x->type & ACL_DEFAULT) && (flags & 0x2)) sb_str(&b, "default:");
        const char *tg = x->tag == T_USER || x->tag == T_USER_OBJ ? "user" : x->tag == T_GROUP || x->tag == T_GROUP_OBJ ? "group" :
                         x->tag == T_MASK ? "mask" : x->tag == T_OTHER ? "other" : "everyone";
        if (x->type & ACL_NFS4) {
            if (x->tag == T_USER_OBJ) tg = "owner@";
            else if (x->tag == T_GROUP_OBJ) tg = "group@";
            else if (x->tag == T_EVERYONE) tg = "everyone@";
            sb_str(&b, tg);
            if (x->tag == T_USER || x->tag == T_GROUP) { sb_str(&b, ":"); if (x->name) sb_str(&b, x->name); else sb_fmt(&b, "%d", x->qual); }
            sb_str(&b, ":");
            for (int i = 0; NFS4P[i]; i++) { char c = (x->perm & NFS4B[i]) ? NFS4P[i] : '-'; if (c != '-' || !(flags & 0x10)) sb_add(&b, &c, 1); }
            sb_str(&b, ":");
            for (int i = 0; NFS4F[i]; i++) { char c = (x->perm & NFS4FB[i]) ? NFS4F[i] : '-'; if (c != '-' || !(flags & 0x10)) sb_add(&b, &c, 1); }
            sb_str(&b, x->type == ACL_ALLOW ? ":allow" : x->type == ACL_DENY ? ":deny" : x->type == ACL_AUDIT ? ":audit" : ":alarm");
        } else {
            sb_str(&b, tg);
            sb_str(&b, ":");
            if (x->tag == T_USER || x->tag == T_GROUP) { if (x->name) sb_str(&b, x->name); else sb_fmt(&b, "%d", x->qual); }
            sb_str(&b, ":");
            char p[3] = {(x->perm & 4) ? 'r' : '-', (x->perm & 2) ? 'w' : '-', (x->perm & 1) ? 'x' : '-'};
            sb_add(&b, p, 3);
            if ((flags & 0x1) && (x->tag == T_USER || x->tag == T_GROUP)) sb_fmt(&b, ":%d", x->qual);
        }
    }
    if (len) *len = (la_ssize)b.n;
    return b.s;
}
la_wchar *archive_entry_acl_to_text_w(archive_entry *e, la_ssize *len, int flags) {
    char *s = archive_entry_acl_to_text(e, len, flags);
    la_wchar *w = u8_to_w(s);
    free(s);
    return w;
}
static char *acl_text_cache;
const char *archive_entry_acl_text(archive_entry *e, int flags) { free(acl_text_cache); acl_text_cache = archive_entry_acl_to_text(e, 0, flags); return acl_text_cache; }
static la_wchar *acl_wtext_cache;
const la_wchar *archive_entry_acl_text_w(archive_entry *e, int flags) { free(acl_wtext_cache); acl_wtext_cache = archive_entry_acl_to_text_w(e, 0, flags); return acl_wtext_cache; }
int archive_entry_acl_from_text(archive_entry *e, const char *text, int type) {
    if (!e || !text) return ARCHIVE_FAILED;
    int ret = ARCHIVE_OK;
    const char *p = text;
    while (*p) {
        while (*p == ',' || *p == '\n' || *p == ' ' || *p == '\t') p++;
        if (!*p) break;
        const char *q = p;
        while (*q && *q != ',' && *q != '\n') q++;
        char *f[8] = {0}; int nf = 0;
        char *ent = xstrndup(p, (size_t)(q - p));
        p = q;
        if (!ent) return ARCHIVE_FATAL;
        for (char *s = ent; nf < 8;) { f[nf++] = s; char *c = strchr(s, ':'); if (!c) break; *c = 0; s = c + 1; }
        int t = type, k = 0;
        if (nf && !strcmp(f[0], "default")) { t = ACL_DEFAULT; k = 1; }
        if (nf - k < 2) { ret = ARCHIVE_WARN; free(ent); continue; }
        const char *tg = f[k];
        int tag, qual = -1, perm = 0;
        const char *name = 0;
        if (type & ACL_NFS4) {
            int idx = k + 1;
            if (!strcmp(tg, "owner@")) tag = T_USER_OBJ;
            else if (!strcmp(tg, "group@")) tag = T_GROUP_OBJ;
            else if (!strcmp(tg, "everyone@")) tag = T_EVERYONE;
            else { tag = !strcmp(tg, "user") || !strcmp(tg, "u") ? T_USER : T_GROUP; name = f[idx++]; }
            if (idx + 2 >= nf + 1) { ret = ARCHIVE_WARN; free(ent); continue; }
            for (const char *c = f[idx]; c && *c; c++) for (int i = 0; NFS4P[i]; i++) if (*c == NFS4P[i]) perm |= NFS4B[i];
            for (const char *c = f[idx + 1]; c && *c; c++) for (int i = 0; NFS4F[i]; i++) if (*c == NFS4F[i]) perm |= NFS4FB[i];
            const char *ty = f[idx + 2];
            t = !ty ? ACL_ALLOW : !strcmp(ty, "deny") ? ACL_DENY : !strcmp(ty, "audit") ? ACL_AUDIT : !strcmp(ty, "alarm") ? ACL_ALARM : ACL_ALLOW;
            if (nf > idx + 3 && f[idx + 3]) qual = (int)strtol(f[idx + 3], 0, 10);
        } else {
            const char *who = f[k + 1], *pr = nf - k >= 3 ? f[k + 2] : f[k + 1];
            if (!strcmp(tg, "user") || !strcmp(tg, "u")) tag = (nf - k >= 3 && *who) ? T_USER : T_USER_OBJ;
            else if (!strcmp(tg, "group") || !strcmp(tg, "g")) tag = (nf - k >= 3 && *who) ? T_GROUP : T_GROUP_OBJ;
            else if (!strcmp(tg, "mask") || !strcmp(tg, "m")) tag = T_MASK;
            else if (!strcmp(tg, "other") || !strcmp(tg, "o")) tag = T_OTHER;
            else { ret = ARCHIVE_WARN; free(ent); continue; }
            if (tag == T_USER || tag == T_GROUP) {
                name = who;
                char *end;
                long v = strtol(who, &end, 10);
                if (!*end) { qual = (int)v; name = 0; }
                if (nf - k >= 4) qual = (int)strtol(f[k + 3], 0, 10);
            }
            for (const char *c = pr; *c; c++) perm |= *c == 'r' ? 4 : *c == 'w' ? 2 : *c == 'x' ? 1 : 0;
        }
        if (archive_entry_acl_add_entry(e, t, perm, tag, qual, name) != ARCHIVE_OK) ret = ARCHIVE_WARN;
        free(ent);
    }
    return ret;
}
int archive_entry_acl_from_text_w(archive_entry *e, const la_wchar *w, int type) {
    char *s = w_to_u8(w);
    int r = archive_entry_acl_from_text(e, s, type);
    free(s);
    return r;
}
void *archive_entry_acl(archive_entry *e) { return e ? (void *)&e->acl : 0; }

/* ---------------------------------------------------------------- linkresolver (estratégia do tar) */
typedef struct lrent { u64 dev; i64 ino; u32 links; archive_entry *canon; struct lrent *next; } lrent;
typedef struct archive_entry_linkresolver { lrent *l; int strategy; } lres;
lres *archive_entry_linkresolver_new(void) { return calloc(1, sizeof(lres)); }
void archive_entry_linkresolver_set_strategy(lres *r, int fmt) { if (r) r->strategy = fmt; }
void archive_entry_linkresolver_free(lres *r) {
    if (!r) return;
    for (lrent *x = r->l, *n; x; x = n) { n = x->next; archive_entry_free(x->canon); free(x); }
    free(r);
}
void archive_entry_linkify(lres *r, archive_entry **e, archive_entry **spare) {
    if (spare) *spare = 0;
    if (!r || !e || !*e) return;
    archive_entry *x = *e;
    if ((x->mode & AE_IFMT) == AE_IFDIR || x->nlink <= 1 || x->hardlink.s) return;
    for (lrent *l = r->l; l; l = l->next)
        if (l->dev == x->dev && l->ino == x->ino) {
            archive_entry_set_hardlink(x, l->canon->path.s);
            archive_entry_set_size(x, 0);
            if (--l->links == 0) {}
            return;
        }
    lrent *n = calloc(1, sizeof *n);
    if (!n) return;
    n->dev = x->dev; n->ino = x->ino; n->links = x->nlink - 1; n->canon = archive_entry_clone(x);
    n->next = r->l; r->l = n;
}
archive_entry *archive_entry_partial_links(lres *r, unsigned *links) {
    if (links) *links = 0;
    for (lrent *l = r ? r->l : 0; l; l = l->next) if (l->links) { if (links) *links = l->links; l->links = 0; return l->canon; }
    return 0;
}

/* ================================================================ objeto archive */
typedef la_ssize (*read_cb_t)(void *a, void *ud, const void **buf);
typedef i64 (*skip_cb_t)(void *a, void *ud, i64 n);
typedef i64 (*seek_cb_t)(void *a, void *ud, i64 off, int wh);
typedef la_ssize (*write_cb_t)(void *a, void *ud, const void *b, size_t n);
typedef int (*oc_cb_t)(void *a, void *ud);
typedef int (*switch_cb_t)(void *a, void *u1, void *u2);
typedef const char *(*pass_cb_t)(void *a, void *ud);

enum { K_READ = 1, K_WRITE, K_WDISK, K_RDISK, K_MATCH };
enum { ST_NEW = 0, ST_HEADER, ST_DATA, ST_EOF, ST_CLOSED, ST_FATAL };

/* um nível da pilha de leitura: o 0 é a fonte crua, os de cima são filtros */
typedef struct rlev {
    int code;
    u8 *buf; size_t cap, pos, len;
    int eof;
    u64 total;                                      /* bytes produzidos por este nível */
    z_stream z; int gz;                             /* gzip: 0 cabeçalho, 1 dados, 2 fim do membro */
    u32 crc;
    bz_stream bz;
    lzma_stream x;
    void *lz4;
    void *fs;                                       /* compress/uu: estado do filtro (libarchive_filtros.inc) */
} rlev;

typedef struct zcd { char *name; u32 crc; u64 csize, usize, off; u32 mode; int method, flags, unixmode; i64 mtime; u16 vmade; u32 ext; struct zcd *next; u8 *extra; u16 nextra; } zcd;
typedef struct dfix { char *path; u32 mode; int set; i64 at, mt; long atn, mtn; unsigned long fl; struct dfix *next; } dfix;
typedef struct dstk { void *dir; char *path; u64 dev; struct dstk *next; } dstk;
typedef struct mpat { char *p; int matched; struct mpat *next; } mpat;
typedef struct mtime_c { int flag; i64 sec; long ns; struct mtime_c *next; } mtime_c;
typedef struct mexent { char *path; int flag; i64 mt, ct; long mtn, ctn; struct mexent *next; } mexent;

typedef struct archive {
    int kind, state;
    char err[512];
    int errn, has_err;
    i64 file_count;
    /* ---- leitura */
    void **cd; int ncd, icd;
    oc_cb_t open_cb, close_cb; read_cb_t read_cb; skip_cb_t skip_cb; seek_cb_t seek_cb; switch_cb_t switch_cb;
    int src;                                        /* 0 callbacks, 1 fd, 2 memória, 3 FILE, 4 nomes */
    int fd, own_fd;
    const u8 *mem; size_t memn, mempos, memblk;
    void *file;
    char **names; int nnames, iname;
    u8 *rawbuf; size_t rawcap;
    u64 rawbytes;
    rlev lev[6]; int nlev;
    int fmt, fmt_forced, filt_forced[6], nff, raw_ok;
    archive_entry *cur;
    i64 hdr_pos;                                    /* posição do cabeçalho no fluxo descomprimido */
    /* dados da entrada atual */
    int dmode;                                      /* 0 nada, 1 cru (left), 2 deflate, 3 bzip2, 4 xz, 5 memória (dbuf), 6 cru até o descritor */
    i64 left, pad, doff;
    z_stream dz; bz_stream dbz; lzma_stream dx; int dz_on, dbz_on, dx_on;
    u32 dcrc, dcrc_want; int dcrc_check, ddesc, dzip64;
    u8 *dbuf; size_t dbufn, dbufpos;
    u8 *blk; size_t blkcap;                         /* bloco do read_data_block */
    /* zip pelo diretório central */
    zcd *zl, *zit; int zseek;
    /* ar */
    char *ar_names; size_t ar_namesn;
    int enc_seen;
    /* ---- escrita */
    int wfmt, wfil[6], nwf;
    void *wst[6];                                   /* estado dos filtros de escrita */
    int sink; int wfd, wown; void *wfile;
    void *wud; write_cb_t wcb; oc_cb_t wopen_cb, wclose_cb, wfree_cb;
    u8 *mbuf; size_t msize, *mused;
    u64 wbytes;
    int bpb, bilb;
    i64 wleft, wpad;
    int wtype;
    archive_entry *went;
    u8 *zbuf; size_t zbufn, zbufcap;                /* zip: dados da entrada */
    zcd *wz, **wzt; u64 woff;
    int zip_store;
    i64 cpio_ino;
    int ar_global;
    int compression_level;
    /* ---- disco */
    int opts;
    int dfd; char *dpath; archive_entry *dent; i64 dwritten;
    dfix *fix;
    void *glk_d, *ulk_d; i64 (*glk)(void *, const char *, i64); i64 (*ulk)(void *, const char *, i64);
    void (*glk_c)(void *), (*ulk_c)(void *);
    const char *(*gnl)(void *, i64); const char *(*unl)(void *, i64); void *gnl_d, *unl_d; void (*gnl_c)(void *), (*unl_c)(void *);
    int std_lookup;
    u8 *qtn; size_t qtnn;
    void (*progress)(void *); void *progress_d;
    i64 skip_dev, skip_ino; int has_skip;
    /* leitura do disco */
    int symmode;                                    /* 'P', 'L', 'H' */
    int behavior;
    dstk *tree;
    char *rd_root; int rd_root_done;
    char *rd_curpath; int rd_curdir, rd_desc;
    u64 rd_curdev;
    int rd_fd;
    struct archive *matching; void (*excl_cb)(struct archive *, void *, archive_entry *); void *excl_d;
    int (*mfilter)(struct archive *, void *, archive_entry *); void *mfilter_d;
    /* ---- match */
    mpat *inc, *exc, *uit; int recursion;
    mtime_c *times;
    i64 *uids; int nuids; i64 *gids; int ngids; char **unames; int nun; char **gnames; int ngn;
    mexent *mex;
    char *pass;
    void *s7;                                       /* leitor 7-Zip (libarchive_7z.inc) */
    void *fx;                                       /* leitor de xar/iso9660/mtree/warc (libarchive_xar.inc...) */
    void *wfx;                                      /* escritor de xar/mtree/shar/warc */
} archive;

static void a_err(archive *a, int e, const char *f, ...) {
    if (!a) return;
    va_list ap; va_start(ap, f);
    vsnprintf(a->err, sizeof a->err, f, ap);
    va_end(ap);
    a->errn = e; a->has_err = 1;
}
const char *archive_error_string(archive *a) { return a && a->has_err ? a->err : 0; }
int archive_errno(archive *a) { return a ? a->errn : 0; }
void archive_clear_error(archive *a) { if (a) { a->err[0] = 0; a->errn = 0; a->has_err = 0; } }
void archive_set_error(archive *a, int e, const char *fmt, ...) {
    if (!a) return;
    if (!fmt) { archive_clear_error(a); a->errn = e; return; }
    va_list ap; va_start(ap, fmt);
    vsnprintf(a->err, sizeof a->err, fmt, ap);
    va_end(ap);
    a->errn = e; a->has_err = 1;
}
void archive_copy_error(archive *d, archive *s) { if (d && s) { memcpy(d->err, s->err, sizeof d->err); d->errn = s->errn; d->has_err = s->has_err; } }
int archive_version_number(void) { return 3007004; }
const char *archive_version_string(void) { return "libarchive 3.7.4"; }
const char *archive_version_details(void) { return "libarchive 3.7.4 zlib/1.3.2 liblzma/5.8.1 bz2lib/1.0.8 liblz4/1.10.0 (mOS)"; }
const char *archive_zlib_version(void) { return "1.3.2"; }
const char *archive_liblzma_version(void) { return "5.8.1"; }
const char *archive_bzlib_version(void) { return "1.0.8"; }
const char *archive_liblz4_version(void) { return "1.10.0"; }
const char *archive_libzstd_version(void) { return 0; }
int archive_file_count(archive *a) { return a ? (int)a->file_count : 0; }

static archive *a_new(int kind) {
    archive *a = calloc(1, sizeof *a);
    if (!a) return 0;
    a->kind = kind; a->fd = -1; a->wfd = -1; a->dfd = -1; a->rd_fd = -1;
    a->bpb = 10240; a->bilb = -1; a->symmode = 'P'; a->compression_level = -1; a->recursion = 1;
    return a;
}

/* ================================================================ leitura: fonte crua */
static int src_open_next(archive *a);
static la_ssize src_read(archive *a, const void **buf) {
    for (;;) {
        la_ssize k = 0;
        if (a->src == 0) {
            if (!a->read_cb) return 0;
            k = a->read_cb(a, a->ncd ? a->cd[a->icd] : 0, buf);
        } else if (a->src == 1 || a->src == 4) {
            if (a->fd < 0) return 0;
            if (!a->rawbuf) { a->rawcap = 65536; a->rawbuf = malloc(a->rawcap); if (!a->rawbuf) return -1; }
            k = read(a->fd, a->rawbuf, a->rawcap);
            if (k < 0) { a_err(a, cx_errno, "erro de leitura"); return -1; }
            *buf = a->rawbuf;
        } else if (a->src == 2) {
            size_t n = a->memn - a->mempos;
            if (a->memblk && n > a->memblk) n = a->memblk;
            *buf = a->mem + a->mempos; a->mempos += n; k = (la_ssize)n;
        } else if (a->src == 3) {
            if (!a->rawbuf) { a->rawcap = 65536; a->rawbuf = malloc(a->rawcap); if (!a->rawbuf) return -1; }
            k = (la_ssize)fread(a->rawbuf, 1, a->rawcap, a->file);
            *buf = a->rawbuf;
        }
        if (k < 0) return -1;
        if (k > 0) { a->rawbytes += (u64)k; return k; }
        /* fim desta fonte: o próximo volume (callbacks ou nomes) */
        if (src_open_next(a) != ARCHIVE_OK) return 0;
    }
}
static int src_open_next(archive *a) {
    if (a->src == 0 && a->icd + 1 < a->ncd) {
        void *old = a->cd[a->icd];
        a->icd++;
        if (a->switch_cb) return a->switch_cb(a, old, a->cd[a->icd]) ? ARCHIVE_FATAL : ARCHIVE_OK;
        if (a->close_cb) a->close_cb(a, old);
        if (a->open_cb && a->open_cb(a, a->cd[a->icd])) return ARCHIVE_FATAL;
        return ARCHIVE_OK;
    }
    if (a->src == 4 && a->iname + 1 < a->nnames) {
        if (a->fd >= 0) close(a->fd);
        a->iname++;
        a->fd = open(a->names[a->iname], O_RD_);
        if (a->fd < 0) { a_err(a, cx_errno, "não foi possível abrir %s", a->names[a->iname]); return ARCHIVE_FATAL; }
        return ARCHIVE_OK;
    }
    return ARCHIVE_EOF;
}
/* busca na fonte crua (zip pelo diretório central); -1 se a fonte não busca */
static i64 src_seek(archive *a, i64 off, int wh) {
    if (a->src == 1) return lseek(a->fd, off, wh);
    if (a->src == 2) {
        i64 p = wh == 0 ? off : wh == 1 ? (i64)a->mempos + off : (i64)a->memn + off;
        if (p < 0 || p > (i64)a->memn) return -1;
        a->mempos = (size_t)p;
        return p;
    }
    if (a->src == 3) { int fd = fileno(a->file); (void)fd; return -1; }
    if (a->src == 0 && a->seek_cb && a->ncd <= 1) return a->seek_cb(a, a->ncd ? a->cd[0] : 0, off, wh);
    return -1;
}
static int src_seekable(archive *a) {
    if (a->src == 2) return 1;
    if (a->src == 1) { u8 st[144]; return !fstat(a->fd, st) && (ST_MODE(st) & AE_IFMT) == AE_IFREG; }
    if (a->src == 0) return a->seek_cb && a->ncd <= 1;
    return 0;
}

/* ================================================================ leitura: janela e filtros */
static int lev_fill(archive *a, int i);
static unsigned long strtoul_compat(const char *s);
/* garante n bytes no nível i (menos no fim); devolve o que há */
static size_t lev_peek(archive *a, int i, size_t n, const u8 **p) {
    rlev *l = &a->lev[i];
    while (l->len - l->pos < n && !l->eof) {
        if (l->pos && (l->pos > l->cap / 2 || l->len == l->cap)) { memmove(l->buf, l->buf + l->pos, l->len - l->pos); l->len -= l->pos; l->pos = 0; }
        if (l->cap - l->len < 65536 || l->cap < n) {
            size_t c = l->cap ? l->cap * 2 : 131072;
            while (c < n + 65536) c *= 2;
            u8 *g = realloc(l->buf, c);
            if (!g) { a_err(a, E_NOMEM, "sem memória"); return 0; }
            l->buf = g; l->cap = c;
        }
        if (lev_fill(a, i) < 0) { l->eof = 1; return (size_t)-1; }
    }
    *p = l->buf + l->pos;
    return l->len - l->pos;
}
static void lev_consume(archive *a, int i, size_t n) { rlev *l = &a->lev[i]; if (n > l->len - l->pos) n = l->len - l->pos; l->pos += n; }

/* o nível de cima (onde o formato lê) */
static size_t rpeek(archive *a, size_t n, const u8 **p) { return lev_peek(a, a->nlev - 1, n, p); }
static void rconsume(archive *a, size_t n) { lev_consume(a, a->nlev - 1, n); a->hdr_pos += (i64)n; }
static u64 top_total(archive *a) { rlev *t = &a->lev[a->nlev - 1]; return t->total - (t->len - t->pos); }
/* pula n bytes do nível de cima */
static int rskip(archive *a, i64 n) {
    while (n > 0) {
        const u8 *p;
        size_t k = rpeek(a, 1, &p);
        if (k == (size_t)-1 || !k) return ARCHIVE_FATAL;
        if ((i64)k > n) k = (size_t)n;
        rconsume(a, k);
        n -= (i64)k;
    }
    return ARCHIVE_OK;
}

/* gzip: pula o cabeçalho do membro em in (n bytes); devolve o tamanho dele, 0 se falta entrada, -1 inválido */
static long gz_header(const u8 *b, size_t n) {
    if (n < 10) return 0;
    if (b[0] != 0x1f || b[1] != 0x8b || b[2] != 8) return -1;
    u8 fl = b[3];
    size_t p = 10;
    if (fl & 4) { if (p + 2 > n) return 0; p += 2 + (size_t)(b[p] | b[p + 1] << 8); }
    if (fl & 8) { while (p < n && b[p]) p++; if (p >= n) return 0; p++; }
    if (fl & 16) { while (p < n && b[p]) p++; if (p >= n) return 0; p++; }
    if (fl & 2) p += 2;
    return p > n ? 0 : (long)p;
}

#include "libarchive_filtros.inc"
#include "libarchive_zstd.inc"

/* produz mais bytes no nível i; <0 erro, 0 ok (pode ter ficado eof) */
static int lev_fill(archive *a, int i) {
    rlev *l = &a->lev[i];
    u8 *out = l->buf + l->len;
    size_t room = l->cap - l->len;
    if (i == 0) {
        const void *b;
        la_ssize k = src_read(a, &b);
        if (k < 0) return -1;
        if (!k) { l->eof = 1; return 0; }
        if ((size_t)k > room) {                     /* bloco maior que o espaço: cresce */
            u8 *g = realloc(l->buf, l->len + (size_t)k + 65536);
            if (!g) return -1;
            l->buf = g; l->cap = l->len + (size_t)k + 65536; out = l->buf + l->len;
        }
        memcpy(out, b, (size_t)k);
        l->len += (size_t)k; l->total += (u64)k;
        return 0;
    }
    const u8 *in;
    size_t avail = lev_peek(a, i - 1, 1, &in);
    if (avail == (size_t)-1) return -1;
    int in_eof = a->lev[i - 1].eof && avail == 0;
    size_t used = 0, made = 0;
    if (l->code == F_GZIP) {
        if (l->gz != 1) {                           /* cabeçalho de um membro (ou fim) */
            if (in_eof) { l->eof = 1; return 0; }
            avail = lev_peek(a, i - 1, 512, &in);
            if (avail == (size_t)-1) return -1;
            if (avail == 0) { l->eof = 1; return 0; }
            if (l->gz == 2 && (avail < 2 || in[0] != 0x1f || in[1] != 0x8b)) { l->eof = 1; return 0; }   /* lixo depois do fim */
            long h = gz_header(in, avail);
            if (h <= 0) { a_err(a, E_FTYPE, "cabeçalho gzip inválido"); return -1; }
            lev_consume(a, i - 1, (size_t)h);
            if (l->gz == 2) inflateReset(&l->z);
            l->gz = 1; l->crc = 0;
            return 0;
        }
        if (in_eof) { a_err(a, E_FTYPE, "gzip truncado"); return -1; }
        l->z.next_in = in; l->z.avail_in = (unsigned)(avail > 0x40000000 ? 0x40000000 : avail);
        l->z.next_out = out; l->z.avail_out = (unsigned)(room > 0x40000000 ? 0x40000000 : room);
        unsigned ai = l->z.avail_in, ao = l->z.avail_out;
        int r = inflate(&l->z, 0);
        used = ai - l->z.avail_in; made = ao - l->z.avail_out;
        l->crc = (u32)crc32(l->crc, out, (unsigned)made);
        lev_consume(a, i - 1, used);
        if (r == 1) {                               /* Z_STREAM_END: trailer CRC + ISIZE */
            const u8 *t;
            size_t k = lev_peek(a, i - 1, 8, &t);
            if (k == (size_t)-1 || k < 8) { a_err(a, E_FTYPE, "gzip sem o trailer"); return -1; }
            u32 crc = (u32)t[0] | (u32)t[1] << 8 | (u32)t[2] << 16 | (u32)t[3] << 24;
            if (crc != l->crc) { a_err(a, E_FTYPE, "CRC do gzip não confere"); l->len += made; l->total += made; return -1; }
            lev_consume(a, i - 1, 8);
            l->gz = 2;
        } else if (r != 0 && r != -5) { a_err(a, E_FTYPE, "dados gzip inválidos"); return -1; }
        else if (!used && !made) { a_err(a, E_FTYPE, "gzip parado"); return -1; }
    } else if (l->code == F_BZIP2) {
        if (in_eof) { l->eof = 1; return 0; }
        if (!l->gz) {                               /* gz = 0: precisa de BZ2_bzDecompressInit */
            memset(&l->bz, 0, sizeof l->bz);
            if (BZ2_bzDecompressInit(&l->bz, 0, 0)) return -1;
            l->gz = 1;
        }
        l->bz.next_in = (char *)in; l->bz.avail_in = (unsigned)(avail > 0x40000000 ? 0x40000000 : avail);
        l->bz.next_out = (char *)out; l->bz.avail_out = (unsigned)(room > 0x40000000 ? 0x40000000 : room);
        unsigned ai = l->bz.avail_in, ao = l->bz.avail_out;
        int r = BZ2_bzDecompress(&l->bz);
        used = ai - l->bz.avail_in; made = ao - l->bz.avail_out;
        lev_consume(a, i - 1, used);
        if (r == 4) {                               /* BZ_STREAM_END: pode vir outro fluxo (pbzip2) */
            BZ2_bzDecompressEnd(&l->bz); l->gz = 0;
            const u8 *t;
            size_t k = lev_peek(a, i - 1, 3, &t);
            if (k == (size_t)-1 || k < 3 || memcmp(t, "BZh", 3)) l->eof = 1;
        } else if (r != 0) { a_err(a, E_FTYPE, "dados bzip2 inválidos"); return -1; }
        else if (!used && !made) { a_err(a, E_FTYPE, "bzip2 truncado"); return -1; }
    } else if (l->code == F_COMPRESS) {
        if (lzw_fill(a, l->fs, in, avail, in_eof, out, room, &used, &made)) return -1;
        lev_consume(a, i - 1, used);
        if (((lzw_rd *)l->fs)->done && !((lzw_rd *)l->fs)->sp) l->eof = 1;
    } else if (l->code == F_ZSTD) {
        int e = 0;
        if (zs_fill(a, i, l->fs, out, room, &made, &e)) return -1;
        if (e) l->eof = 1;
    } else if (l->code == F_UU) {
        int e = 0;
        if (uu_fill(a, l->fs, in, avail, in_eof, out, room, &used, &made, &e)) return -1;
        lev_consume(a, i - 1, used);
        if (e) l->eof = 1;
    } else if (l->code == F_XZ || l->code == F_LZMA || l->code == F_LZIP) {
        l->x.next_in = in; l->x.avail_in = avail;
        l->x.next_out = out; l->x.avail_out = room;
        int r = lzma_code(&l->x, in_eof ? 3 : 0);
        used = avail - l->x.avail_in; made = room - l->x.avail_out;
        lev_consume(a, i - 1, used);
        if (r == 1) l->eof = 1;
        else if (r != 0 && !(r == 10 && (used || made))) { a_err(a, E_FTYPE, l->code == F_XZ ? "dados xz inválidos" : l->code == F_LZIP ? "dados lzip inválidos" : "dados lzma inválidos"); return -1; }
        else if (in_eof && !made) { a_err(a, E_FTYPE, "fluxo comprimido truncado"); return -1; }
    } else if (l->code == F_LZ4) {
        if (in_eof) { l->eof = 1; return 0; }
        size_t dn = room, sn = avail;
        size_t r = LZ4F_decompress(l->lz4, out, &dn, in, &sn, 0);
        if (lz4f_err(r)) { a_err(a, E_FTYPE, "dados lz4 inválidos"); return -1; }
        used = sn; made = dn;
        lev_consume(a, i - 1, used);
        if (r == 0) {                               /* fim do quadro: outro quadro ou fim */
            const u8 *t;
            size_t k = lev_peek(a, i - 1, 4, &t);
            if (k == (size_t)-1 || k < 4 || memcmp(t, "\x04\x22\x4d\x18", 4)) l->eof = 1;
        } else if (!used && !made) { a_err(a, E_FTYPE, "lz4 truncado"); return -1; }
    }
    l->len += made; l->total += made;
    return 0;
}

static void lev_free(rlev *l) {
    if (l->code == F_GZIP) cz_raw_end(&l->z, 0);
    if (l->code == F_BZIP2 && l->gz) BZ2_bzDecompressEnd(&l->bz);
    if (l->code == F_XZ || l->code == F_LZMA || l->code == F_LZIP) lzma_end(&l->x);
    if (l->code == F_LZ4 && l->lz4) LZ4F_freeDecompressionContext(l->lz4);
    if (l->code == F_ZSTD) zs_free(l->fs);
    free(l->fs);
    free(l->buf);
    memset(l, 0, sizeof *l);
}

/* detecta o filtro pelo começo do nível de cima */
static int sniff_filter(archive *a, const u8 *p, size_t n) {
    if (n >= 3 && p[0] == 0x1f && p[1] == 0x8b && p[2] == 8) return F_GZIP;
    if (n >= 4 && p[0] == 'B' && p[1] == 'Z' && p[2] == 'h' && p[3] >= '1' && p[3] <= '9') return F_BZIP2;
    if (n >= 6 && !memcmp(p, "\xfd" "7zXZ\0", 6)) return F_XZ;
    if (n >= 4 && !memcmp(p, "\x04\x22\x4d\x18", 4)) return F_LZ4;
    if (n >= 4 && !memcmp(p, "\x28\xb5\x2f\xfd", 4)) return F_ZSTD;
    if (n >= 2 && p[0] == 0x1f && p[1] == 0x9d) return F_COMPRESS;
    if (n >= 4 && !memcmp(p, "LZIP", 4)) return F_LZIP;
    if (n >= 9 && !memcmp(p, "\x89LZO\0\r\n\x1a\n", 9)) return F_LZOP;
    if ((n >= 6 && !memcmp(p, "begin ", 6)) || (n >= 13 && !memcmp(p, "begin-base64 ", 13))) return F_UU;
    if (n >= 4 && !memcmp(p, "\xed\xab\xee\xdb", 4)) return F_RPM;
    /* .lzma (LZMA_Alone): propriedades < 225, dicionário potência de 2 ou -1, tamanho conhecido ou -1 */
    if (n >= 13 && p[0] < 225 && p[0] == 0x5d) {
        u32 d = (u32)p[1] | (u32)p[2] << 8 | (u32)p[3] << 16 | (u32)p[4] << 24;
        if (d == 0xffffffffu || (d && !(d & (d - 1))) || d == (3u << 22) || d == (3u << 23)) return F_LZMA;
    }
    (void)a;
    return F_NONE;
}
static const char *filter_name(int c) {
    static const char *n[] = {"none", "gzip", "bzip2", "compress (.Z)", "program", "lzma", "xz", "uu", "rpm", "lzip", "lrzip", "lzop",
                              "grzip", "lz4", "zstd", "b64encode"};
    return c >= 0 && c <= 15 ? n[c] : "none";
}
static int push_filter(archive *a, int code) {
    if (a->nlev >= 6) return ARCHIVE_FATAL;
    rlev *l = &a->lev[a->nlev];
    memset(l, 0, sizeof *l);
    l->code = code;
    int ok = 1;
    if (code == F_GZIP) ok = cz_raw_begin(&l->z, 0);
    else if (code == F_XZ) ok = lzma_stream_decoder(&l->x, (u64)-1, 0x08) == 0;      /* LZMA_CONCATENATED */
    else if (code == F_LZMA) ok = lzma_alone_decoder(&l->x, (u64)-1) == 0;
    else if (code == F_LZ4) ok = !lz4f_err(LZ4F_createDecompressionContext(&l->lz4, 100));
    else if (code == F_LZIP) ok = lzma_lzip_decoder(&l->x, (u64)-1, 0x08) == 0;   /* LZMA_CONCATENATED: vários membros */
    else if (code == F_COMPRESS) ok = (l->fs = calloc(1, sizeof(lzw_rd))) != 0;
    else if (code == F_UU) ok = (l->fs = calloc(1, sizeof(uu_rd))) != 0;
    else if (code == F_ZSTD) ok = (l->fs = calloc(1, sizeof(zs_rd))) != 0;
    else if (code != F_BZIP2) { a_err(a, E_FTYPE, "filtro %s não suportado no mOS", filter_name(code)); return ARCHIVE_FATAL; }
    if (!ok) { a_err(a, E_NOMEM, "não foi possível iniciar o filtro %s", filter_name(code)); return ARCHIVE_FATAL; }
    a->nlev++;
    return ARCHIVE_OK;
}

/* ================================================================ leitura: abrir */
archive *archive_read_new(void) { return a_new(K_READ); }
#define REG_OK(nm) int archive_read_support_##nm(archive *a) { return a ? ARCHIVE_OK : ARCHIVE_FATAL; }
REG_OK(format_all) REG_OK(format_tar) REG_OK(format_gnutar) REG_OK(format_zip) REG_OK(format_zip_streamable)
REG_OK(format_zip_seekable) REG_OK(format_empty) REG_OK(format_cpio) REG_OK(format_ar)
REG_OK(filter_all) REG_OK(filter_none) REG_OK(filter_gzip) REG_OK(filter_bzip2) REG_OK(filter_xz) REG_OK(filter_lzma)
REG_OK(filter_lz4) REG_OK(compression_all) REG_OK(compression_none) REG_OK(compression_gzip) REG_OK(compression_bzip2)
REG_OK(compression_xz) REG_OK(compression_lzma)
/* registrados, mas o mOS não tem o módulo: a leitura de um arquivo desses falha com a mensagem (detecção abaixo) */
REG_OK(format_7zip) REG_OK(format_rar) REG_OK(format_rar5) REG_OK(format_xar) REG_OK(format_iso9660) REG_OK(format_cab)
REG_OK(format_lha) REG_OK(format_warc) REG_OK(format_mtree)
int archive_read_support_format_raw(archive *a) { if (!a) return ARCHIVE_FATAL; a->raw_ok = 1; return ARCHIVE_OK; }
static int no_filter(archive *a, const char *n) { a_err(a, E_NOTSUP, "filtro %s não suportado no mOS", n); return ARCHIVE_WARN; }
REG_OK(filter_zstd)
REG_OK(filter_compress) REG_OK(filter_lzip) REG_OK(filter_uu)
int archive_read_support_filter_lrzip(archive *a) { return no_filter(a, "lrzip"); }
int archive_read_support_filter_lzop(archive *a) { return no_filter(a, "lzop"); }
int archive_read_support_filter_grzip(archive *a) { return no_filter(a, "grzip"); }
int archive_read_support_filter_rpm(archive *a) { return no_filter(a, "rpm"); }
REG_OK(compression_compress) REG_OK(compression_lzip) REG_OK(compression_uu)
int archive_read_support_compression_rpm(archive *a) { return no_filter(a, "rpm"); }
int archive_read_support_filter_program(archive *a, const char *c) { (void)c; a_err(a, E_NOTSUP, "filtro por programa externo não suportado no mOS"); return ARCHIVE_FATAL; }
int archive_read_support_filter_program_signature(archive *a, const char *c, const void *s, size_t n) { (void)s; (void)n; return archive_read_support_filter_program(a, c); }
int archive_read_support_compression_program(archive *a, const char *c) { return archive_read_support_filter_program(a, c); }
int archive_read_support_compression_program_signature(archive *a, const char *c, const void *s, size_t n) { return archive_read_support_filter_program_signature(a, c, s, n); }
int archive_read_append_filter_program(archive *a, const char *c) { return archive_read_support_filter_program(a, c); }
int archive_read_append_filter_program_signature(archive *a, const char *c, const void *s, size_t n) { return archive_read_support_filter_program_signature(a, c, s, n); }
int archive_read_support_filter_by_code(archive *a, int c) {
    if (c == F_NONE || c == F_GZIP || c == F_BZIP2 || c == F_XZ || c == F_LZMA || c == F_LZ4 || c == F_COMPRESS || c == F_LZIP || c == F_UU || c == F_ZSTD) return ARCHIVE_OK;
    return no_filter(a, filter_name(c));
}
int archive_read_support_format_by_code(archive *a, int c) { (void)c; return a ? ARCHIVE_OK : ARCHIVE_FATAL; }
int archive_read_set_format(archive *a, int c) { if (!a) return ARCHIVE_FATAL; a->fmt_forced = c; return ARCHIVE_OK; }
int archive_read_append_filter(archive *a, int c) {
    if (!a || a->nff >= 6) return ARCHIVE_FATAL;
    if (c != F_NONE && c != F_GZIP && c != F_BZIP2 && c != F_XZ && c != F_LZMA && c != F_LZ4 && c != F_COMPRESS && c != F_LZIP && c != F_UU && c != F_ZSTD) return no_filter(a, filter_name(c)) ? ARCHIVE_FATAL : 0;
    a->filt_forced[a->nff++] = c;
    return ARCHIVE_OK;
}
static int set_opts(archive *a, const char *m, const char *o, const char *v);
int archive_read_set_format_option(archive *a, const char *m, const char *o, const char *v) { return set_opts(a, m, o, v); }
int archive_read_set_filter_option(archive *a, const char *m, const char *o, const char *v) { return set_opts(a, m, o, v); }
int archive_read_set_option(archive *a, const char *m, const char *o, const char *v) { return set_opts(a, m, o, v); }
int archive_read_set_options(archive *a, const char *s);
int archive_read_add_passphrase(archive *a, const char *p) { if (!a) return ARCHIVE_FATAL; free(a->pass); a->pass = p ? strdup(p) : 0; return ARCHIVE_OK; }
int archive_read_set_passphrase_callback(archive *a, void *ud, pass_cb_t cb) { (void)ud; (void)cb; return a ? ARCHIVE_OK : ARCHIVE_FATAL; }
int archive_read_format_capabilities(archive *a) { (void)a; return 0; }
int archive_read_has_encrypted_entries(archive *a) {
    if (!a) return -2;
    if (a->fmt == FMT_ZIP) return a->enc_seen ? 1 : 0;
    return -2;                                      /* ARCHIVE_READ_FORMAT_ENCRYPTION_UNSUPPORTED */
}

/* callbacks */
int archive_read_set_open_callback(archive *a, oc_cb_t f) { if (!a) return ARCHIVE_FATAL; a->open_cb = f; return ARCHIVE_OK; }
int archive_read_set_read_callback(archive *a, read_cb_t f) { if (!a) return ARCHIVE_FATAL; a->read_cb = f; return ARCHIVE_OK; }
int archive_read_set_seek_callback(archive *a, seek_cb_t f) { if (!a) return ARCHIVE_FATAL; a->seek_cb = f; return ARCHIVE_OK; }
int archive_read_set_skip_callback(archive *a, skip_cb_t f) { if (!a) return ARCHIVE_FATAL; a->skip_cb = f; return ARCHIVE_OK; }
int archive_read_set_close_callback(archive *a, oc_cb_t f) { if (!a) return ARCHIVE_FATAL; a->close_cb = f; return ARCHIVE_OK; }
int archive_read_set_switch_callback(archive *a, switch_cb_t f) { if (!a) return ARCHIVE_FATAL; a->switch_cb = f; return ARCHIVE_OK; }
int archive_read_add_callback_data(archive *a, void *d, unsigned idx) {
    if (!a || idx > (unsigned)a->ncd) return ARCHIVE_FATAL;
    void **n = realloc(a->cd, sizeof *n * (size_t)(a->ncd + 1));
    if (!n) return ARCHIVE_FATAL;
    a->cd = n;
    memmove(a->cd + idx + 1, a->cd + idx, sizeof *n * (size_t)(a->ncd - (int)idx));
    a->cd[idx] = d; a->ncd++;
    return ARCHIVE_OK;
}
int archive_read_set_callback_data2(archive *a, void *d, unsigned idx) {
    if (!a) return ARCHIVE_FATAL;
    if (!a->ncd) return archive_read_add_callback_data(a, d, 0);
    if (idx >= (unsigned)a->ncd) return ARCHIVE_FATAL;
    a->cd[idx] = d;
    return ARCHIVE_OK;
}
int archive_read_set_callback_data(archive *a, void *d) { return archive_read_set_callback_data2(a, d, 0); }
int archive_read_append_callback_data(archive *a, void *d) { return archive_read_add_callback_data(a, d, a ? (unsigned)a->ncd : 0); }
int archive_read_prepend_callback_data(archive *a, void *d) { return archive_read_add_callback_data(a, d, 0); }

static int read_start(archive *a) {
    a->nlev = 1;
    memset(&a->lev[0], 0, sizeof a->lev[0]);
    /* filtros forçados (append_filter), senão detecta até 4 camadas */
    if (a->nff) {
        for (int i = 0; i < a->nff; i++) if (a->filt_forced[i] != F_NONE && push_filter(a, a->filt_forced[i])) return ARCHIVE_FATAL;
    } else {
        for (int k = 0; k < 4; k++) {
            const u8 *p;
            size_t n = rpeek(a, 16, &p);
            if (n == (size_t)-1) return ARCHIVE_FATAL;
            int f = sniff_filter(a, p, n);
            if (f == F_NONE) break;
            if (push_filter(a, f)) return ARCHIVE_FATAL;
        }
    }
    a->state = ST_HEADER;
    a->hdr_pos = 0;
    return ARCHIVE_OK;
}
int archive_read_open1(archive *a) {
    if (!a || a->kind != K_READ) return ARCHIVE_FATAL;
    if (a->src == 0) {
        if (!a->read_cb) { a_err(a, E_INVAL, "sem callback de leitura"); return ARCHIVE_FATAL; }
        if (a->open_cb && a->open_cb(a, a->ncd ? a->cd[0] : 0)) { a->state = ST_FATAL; return ARCHIVE_FATAL; }
    }
    int r = read_start(a);
    if (r) a->state = ST_FATAL;
    return r;
}
int archive_read_open2(archive *a, void *cd, oc_cb_t o, read_cb_t r, skip_cb_t s, oc_cb_t c) {
    if (!a) return ARCHIVE_FATAL;
    a->open_cb = o; a->read_cb = r; a->skip_cb = s; a->close_cb = c;
    archive_read_set_callback_data(a, cd);
    a->src = 0;
    return archive_read_open1(a);
}
int archive_read_open(archive *a, void *cd, oc_cb_t o, read_cb_t r, oc_cb_t c) { return archive_read_open2(a, cd, o, r, 0, c); }
int archive_read_open_memory2(archive *a, const void *buf, size_t n, size_t blk) {
    if (!a || (!buf && n)) return ARCHIVE_FATAL;
    a->src = 2; a->mem = buf; a->memn = n; a->mempos = 0; a->memblk = blk;
    return archive_read_open1(a);
}
int archive_read_open_memory(archive *a, const void *buf, size_t n) { return archive_read_open_memory2(a, buf, n, n); }
int archive_read_open_fd(archive *a, int fd, size_t block) {
    (void)block;
    if (!a || fd < 0) return ARCHIVE_FATAL;
    a->src = 1; a->fd = fd; a->own_fd = 0;
    return archive_read_open1(a);
}
int archive_read_open_filename(archive *a, const char *path, size_t block) {
    if (!a) return ARCHIVE_FATAL;
    if (!path || !*path) return archive_read_open_fd(a, 0, block);
    int fd = open(path, O_RD_);
    if (fd < 0) { a_err(a, cx_errno, "Failed to open '%s'", path); a->state = ST_FATAL; return ARCHIVE_FATAL; }
    a->src = 1; a->fd = fd; a->own_fd = 1;
    return archive_read_open1(a);
}
int archive_read_open_file(archive *a, const char *p, size_t b) { return archive_read_open_filename(a, p, b); }
int archive_read_open_filename_w(archive *a, const la_wchar *w, size_t b) { char *s = w_to_u8(w); int r = archive_read_open_filename(a, s, b); free(s); return r; }
int archive_read_open_filenames(archive *a, const char **names, size_t block) {
    (void)block;
    if (!a || !names || !names[0]) return archive_read_open_fd(a, 0, block);
    int n = 0;
    while (names[n]) n++;
    a->names = calloc((size_t)n, sizeof *a->names);
    if (!a->names) return ARCHIVE_FATAL;
    for (int i = 0; i < n; i++) a->names[i] = strdup(names[i]);
    a->nnames = n; a->iname = 0;
    a->fd = open(names[0], O_RD_);
    if (a->fd < 0) { a_err(a, cx_errno, "Failed to open '%s'", names[0]); return ARCHIVE_FATAL; }
    a->src = 4; a->own_fd = 1;
    return archive_read_open1(a);
}
int archive_read_open_FILE(archive *a, void *f) {
    if (!a || !f) return ARCHIVE_FATAL;
    a->src = 3; a->file = f;
    return archive_read_open1(a);
}

/* ================================================================ leitura: formatos */
static u64 oct(const u8 *p, int n) {
    if (p[0] & 0x80) { u64 v = p[0] & 0x3f; for (int i = 1; i < n; i++) v = v << 8 | p[i]; return v; }   /* base 256 do GNU */
    u64 v = 0;
    int i = 0;
    while (i < n && (p[i] == ' ' || p[i] == 0)) { if (!p[i]) return 0; i++; }
    for (; i < n && p[i] >= '0' && p[i] <= '7'; i++) v = v * 8 + (u64)(p[i] - '0');
    return v;
}
static int tar_cksum_ok(const u8 *h) {
    u32 sum = 0; i32 ssum = 0;
    for (int i = 0; i < 512; i++) { u8 c = i >= 148 && i < 156 ? ' ' : h[i]; sum += c; ssum += (i8)c; }
    u64 want = oct(h + 148, 8);
    return want == sum || (i64)want == ssum;
}
static u32 rd16(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8; }
static u32 rd32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static u64 rd64(const u8 *p) { return (u64)rd32(p) | (u64)rd32(p + 4) << 32; }
static u64 hexn(const u8 *p, int n) { u64 v = 0; for (int i = 0; i < n; i++) { u8 c = p[i]; v = v << 4 | (u64)(c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0'); } return v; }
static u64 octn(const u8 *p, int n) { u64 v = 0; for (int i = 0; i < n; i++) v = v * 8 + (u64)(p[i] - '0'); return v; }

static int detect_format(archive *a) {
    if (a->fmt_forced && a->fmt_forced != FMT_ZIP && (a->fmt_forced & 0xff0000) != FMT_TAR) { a->fmt = a->fmt_forced; return ARCHIVE_OK; }
    const u8 *p;
    size_t n = rpeek(a, 512, &p);
    if (n == (size_t)-1) return ARCHIVE_FATAL;
    if (n == 0) { a->fmt = FMT_EMPTY; return ARCHIVE_OK; }
    if (n >= 4 && p[0] == 'P' && p[1] == 'K' && ((p[2] == 3 && p[3] == 4) || (p[2] == 5 && p[3] == 6) || (p[2] == '0' && p[3] == '0') ||
                                                   (p[2] == 7 && p[3] == 8))) { a->fmt = FMT_ZIP; return ARCHIVE_OK; }
    if (n >= 6 && (!memcmp(p, "070701", 6) || !memcmp(p, "070702", 6))) { a->fmt = !memcmp(p, "070702", 6) ? FMT_CPIO_CRC : FMT_CPIO_NEWC; return ARCHIVE_OK; }
    if (n >= 6 && !memcmp(p, "070707", 6)) { a->fmt = FMT_CPIO_ODC; return ARCHIVE_OK; }
    if (n >= 8 && !memcmp(p, "!<arch>\n", 8)) { a->fmt = FMT_AR; return ARCHIVE_OK; }
    if (n >= 512 && tar_cksum_ok(p)) {
        a->fmt = !memcmp(p + 257, "ustar  ", 8) ? FMT_GNUTAR : !memcmp(p + 257, "ustar", 5) ? FMT_USTAR : FMT_TAR;
        return ARCHIVE_OK;
    }
    {                                               /* ISO 9660: "CD001" no setor 16 (antes do teste de bloco zerado do tar) */
        const u8 *q;
        size_t k = rpeek(a, 16 * 2048 + 6, &q);
        if (k != (size_t)-1 && k >= 16 * 2048 + 6 && !memcmp(q + 16 * 2048 + 1, "CD001", 5)) { a->fmt = FMT_ISO; return ARCHIVE_OK; }
        if (k == (size_t)-1) return ARCHIVE_FATAL;
        n = rpeek(a, 512, &p);
    }
    if (n >= 512) { int z = 1; for (int i = 0; i < 512; i++) if (p[i]) { z = 0; break; } if (z) { a->fmt = FMT_TAR; return ARCHIVE_OK; } }
    const char *nm = 0;
    if (n >= 6 && !memcmp(p, "7z\xbc\xaf\x27\x1c", 6)) { a->fmt = FMT_7ZIP; return ARCHIVE_OK; }
    if (n >= 28 && !memcmp(p, "xar!", 4)) { a->fmt = FMT_XAR; return ARCHIVE_OK; }
    if (n >= 8 && !memcmp(p, "Rar!\x1a\x07\x01\x00", 8)) nm = "RAR5";
    else if (n >= 7 && !memcmp(p, "Rar!\x1a\x07", 6)) nm = "RAR";
    else if (n >= 4 && !memcmp(p, "MSCF", 4)) nm = "CAB";
    else if (n >= 7 && p[2] == '-' && p[3] == 'l' && p[4] == 'h') nm = "LHA";
    else if (n >= 5 && !memcmp(p, "WARC/", 5)) nm = "WARC";
    else if (n >= 6 && !memcmp(p, "#mtree", 6)) nm = "mtree";
    else if (n >= 2 && ((p[0] == 0xc7 && p[1] == 0x71) || (p[0] == 0x71 && p[1] == 0xc7))) nm = "cpio binário";
    if (nm) { a_err(a, E_FTYPE, "formato %s não suportado no mOS", nm); return ARCHIVE_FATAL; }
    /* raw só quando pedido (support_format_raw ou set_format), como o libarchive */
    if (a->fmt_forced == FMT_RAW || a->raw_ok) { a->fmt = FMT_RAW; return ARCHIVE_OK; }
    a_err(a, E_FTYPE, "Unrecognized archive format");
    return ARCHIVE_FATAL;
}

/* consome o resto da entrada atual */
static la_ssize data_read(archive *a, void *buf, size_t n);
static int skip_entry_data(archive *a) {
    if (a->kind == K_RDISK) { if (a->rd_fd >= 0) { close(a->rd_fd); a->rd_fd = -1; } return ARCHIVE_OK; }
    u8 tmp[16384];
    if (a->dmode == 1 && !a->dcrc_check) {          /* cru: pula direto */
        if (rskip(a, a->left)) return ARCHIVE_FATAL;
        a->left = 0;
    }
    while (a->dmode) { la_ssize k = data_read(a, tmp, sizeof tmp); if (k < 0) return (int)k; if (!k) break; }
    if (a->pad > 0 && rskip(a, a->pad)) return ARCHIVE_FATAL;
    a->pad = 0;
    return ARCHIVE_OK;
}
static void data_end(archive *a) {
    if (a->dz_on) { cz_raw_end(&a->dz, 0); a->dz_on = 0; }
    if (a->dbz_on) { BZ2_bzDecompressEnd(&a->dbz); a->dbz_on = 0; }
    if (a->dx_on) { lzma_end(&a->dx); a->dx_on = 0; }
    free(a->dbuf); a->dbuf = 0; a->dbufn = a->dbufpos = 0;
    a->dmode = 0;
}

/* --- tar */
static void pax_time(const char *v, i64 *s, long *ns) {
    char *e;
    *s = strtoll(v, &e, 10); *ns = 0;
    if (*e == '.') { long m = 100000000; for (e++; *e >= '0' && *e <= '9' && m; e++, m /= 10) *ns += (*e - '0') * m; }
    if (v[0] == '-' && *ns) { *ns = 1000000000 - *ns; (*s)--; }
}
static void url_decode(char *s) {
    char *o = s;
    for (; *s; s++) {
        if (*s == '%' && s[1] && s[2]) { char h[3] = {s[1], s[2], 0}; *o++ = (char)strtol(h, 0, 16); s += 2; }
        else *o++ = *s;
    }
    *o = 0;
}
static int read_tar(archive *a, archive_entry *e) {
    char *longname = 0, *longlink = 0;
    int have_pax = 0;
    archive_entry *pax = archive_entry_new();      /* valores do cabeçalho pax 'x' */
    i64 pax_size = -1;
    int ret = ARCHIVE_OK, zeros = 0;
    for (;;) {
        const u8 *h;
        a->hdr_pos = (i64)top_total(a);
        size_t n = rpeek(a, 512, &h);
        if (n == (size_t)-1) { ret = ARCHIVE_FATAL; break; }
        if (n < 512) {
            if (n == 0 || zeros) { ret = ARCHIVE_EOF; break; }
            a_err(a, E_FTYPE, "Truncated tar archive"); ret = ARCHIVE_FATAL; break;
        }
        int z = 1;
        for (int i = 0; i < 512; i++) if (h[i]) { z = 0; break; }
        if (z) { rconsume(a, 512); zeros++; if (zeros >= 2) { ret = ARCHIVE_EOF; break; } continue; }
        if (zeros) { /* um bloco zerado seguido de dados: continua (libarchive aceita) */ zeros = 0; }
        if (!tar_cksum_ok(h)) { a_err(a, E_FTYPE, "Damaged tar archive (cabeçalho com checksum errado)"); ret = ARCHIVE_FATAL; break; }
        u64 size = oct(h + 124, 12);
        char type = (char)h[156];
        u8 hdr[512];
        memcpy(hdr, h, 512);
        rconsume(a, 512);
        if (type == 'x' || type == 'g' || type == 'L' || type == 'K' || type == 'X') {
            if (size > (64u << 20)) { a_err(a, E_FTYPE, "cabeçalho estendido grande demais"); ret = ARCHIVE_FATAL; break; }
            u8 *d = malloc(size + 1);
            if (!d) { ret = ARCHIVE_FATAL; break; }
            for (u64 got = 0; got < size;) {
                const u8 *p;
                size_t k = rpeek(a, 1, &p);
                if (k == (size_t)-1 || !k) { free(d); a_err(a, E_FTYPE, "Truncated tar archive"); ret = ARCHIVE_FATAL; goto out; }
                if (k > size - got) k = (size_t)(size - got);
                memcpy(d + got, p, k); rconsume(a, k); got += k;
            }
            d[size] = 0;
            if (rskip(a, (i64)((512 - size % 512) % 512))) { free(d); ret = ARCHIVE_FATAL; break; }
            if (type == 'L') { free(longname); longname = (char *)d; continue; }
            if (type == 'K') { free(longlink); longlink = (char *)d; continue; }
            if (type == 'g') { free(d); continue; }
            have_pax = 1;
            for (u64 p = 0; p < size;) {
                u64 len = 0, q = p;
                while (q < size && d[q] >= '0' && d[q] <= '9') len = len * 10 + (u64)(d[q++] - '0');
                if (!len || p + len > size || d[q] != ' ') break;
                char *kv = (char *)d + q + 1, *end = (char *)d + p + len - 1;
                char *eq = kv;
                while (eq < end && *eq != '=') eq++;
                if (eq >= end) { p += len; continue; }
                *eq = 0; *end = 0;
                char *v = eq + 1;
                size_t vl = (size_t)(end - v);
                if (!strcmp(kv, "path")) archive_entry_set_pathname(pax, v);
                else if (!strcmp(kv, "linkpath")) { free(longlink); longlink = strdup(v); }
                else if (!strcmp(kv, "size")) pax_size = strtoll(v, 0, 10);
                else if (!strcmp(kv, "uid")) archive_entry_set_uid(pax, strtoll(v, 0, 10));
                else if (!strcmp(kv, "gid")) archive_entry_set_gid(pax, strtoll(v, 0, 10));
                else if (!strcmp(kv, "uname")) archive_entry_set_uname(pax, v);
                else if (!strcmp(kv, "gname")) archive_entry_set_gname(pax, v);
                else if (!strcmp(kv, "mtime")) { i64 s; long ns; pax_time(v, &s, &ns); archive_entry_set_mtime(pax, s, ns); }
                else if (!strcmp(kv, "atime")) { i64 s; long ns; pax_time(v, &s, &ns); archive_entry_set_atime(pax, s, ns); }
                else if (!strcmp(kv, "ctime")) { i64 s; long ns; pax_time(v, &s, &ns); archive_entry_set_ctime(pax, s, ns); }
                else if (!strcmp(kv, "LIBARCHIVE.creationtime")) { i64 s; long ns; pax_time(v, &s, &ns); archive_entry_set_birthtime(pax, s, ns); }
                else if (!strcmp(kv, "SCHILY.fflags")) archive_entry_copy_fflags_text(pax, v);
                else if (!strcmp(kv, "SCHILY.dev")) archive_entry_set_dev(pax, strtoull(v, 0, 10));
                else if (!strcmp(kv, "SCHILY.ino")) archive_entry_set_ino(pax, strtoll(v, 0, 10));
                else if (!strcmp(kv, "SCHILY.nlink")) archive_entry_set_nlink(pax, (u32)strtoul_compat(v));
                else if (!strcmp(kv, "SCHILY.devmajor")) archive_entry_set_rdevmajor(pax, strtoull(v, 0, 10));
                else if (!strcmp(kv, "SCHILY.devminor")) archive_entry_set_rdevminor(pax, strtoull(v, 0, 10));
                else if (!strncmp(kv, "LIBARCHIVE.xattr.", 17)) {
                    char *nm = strdup(kv + 17);
                    u8 *val = malloc(vl + 1);
                    if (nm && val) { url_decode(nm); size_t k = b64_dec(val, v, vl); archive_entry_xattr_add_entry(pax, nm, val, k); }
                    free(nm); free(val);
                } else if (!strncmp(kv, "SCHILY.xattr.", 13)) {
                    int dup = 0;
                    for (xat *x = pax->xa; x; x = x->next) if (!strcmp(x->name, kv + 13)) dup = 1;
                    if (!dup) archive_entry_xattr_add_entry(pax, kv + 13, v, vl);
                } else if (!strcmp(kv, "SCHILY.acl.access")) archive_entry_acl_from_text(pax, v, ACL_ACCESS);
                else if (!strcmp(kv, "SCHILY.acl.default")) archive_entry_acl_from_text(pax, v, ACL_DEFAULT);
                else if (!strcmp(kv, "SCHILY.acl.ace")) archive_entry_acl_from_text(pax, v, ACL_NFS4);
                p += len;
            }
            free(d);
            continue;
        }
        /* entrada de verdade */
        archive_entry_clear(e);
        char name[512];
        if (pax->path.s) archive_entry_set_pathname(e, pax->path.s);
        else if (longname) archive_entry_set_pathname(e, longname);
        else {
            size_t pl = 0, nl = 0;
            int ustar = !memcmp(hdr + 257, "ustar\0", 6) || !memcmp(hdr + 257, "ustar", 5);
            int gnu = !memcmp(hdr + 257, "ustar  ", 8);
            if (ustar && !gnu) while (pl < 155 && hdr[345 + pl]) pl++;
            while (nl < 100 && hdr[nl]) nl++;
            if (pl) { memcpy(name, hdr + 345, pl); name[pl] = '/'; memcpy(name + pl + 1, hdr, nl); name[pl + 1 + nl] = 0; }
            else { memcpy(name, hdr, nl); name[nl] = 0; }
            archive_entry_set_pathname(e, name);
        }
        u32 perm = (u32)oct(hdr + 100, 8) & 07777;
        u32 t;
        switch (type) {
        case '5': t = AE_IFDIR; break;
        case '2': t = AE_IFLNK; break;
        case '3': t = AE_IFCHR; break;
        case '4': t = AE_IFBLK; break;
        case '6': t = AE_IFIFO; break;
        default: t = AE_IFREG;
        }
        size_t nlen = e->path.s ? strlen(e->path.s) : 0;
        if ((type == 0 || type == '0' || type == '7') && nlen && e->path.s[nlen - 1] == '/') t = AE_IFDIR;   /* v7 com pasta */
        archive_entry_set_mode(e, t | perm);
        if (type == '1' || type == '2') {
            char ln[101]; size_t ll = 0;
            while (ll < 100 && hdr[157 + ll]) { ln[ll] = (char)hdr[157 + ll]; ll++; }
            ln[ll] = 0;
            const char *target = longlink ? longlink : ln;
            if (type == '1') archive_entry_set_hardlink(e, target); else archive_entry_set_symlink(e, target);
        }
        archive_entry_set_uid(e, (i64)oct(hdr + 108, 8));
        archive_entry_set_gid(e, (i64)oct(hdr + 116, 8));
        archive_entry_set_mtime(e, (i64)oct(hdr + 136, 12), 0);
        if (hdr[265]) { char u[33] = {0}; memcpy(u, hdr + 265, 32); archive_entry_set_uname(e, u); }
        if (hdr[297]) { char g[33] = {0}; memcpy(g, hdr + 297, 32); archive_entry_set_gname(e, g); }
        if (t == AE_IFCHR || t == AE_IFBLK) { archive_entry_set_rdevmajor(e, oct(hdr + 329, 8)); archive_entry_set_rdevminor(e, oct(hdr + 337, 8)); }
        if (pax_size >= 0) size = (u64)pax_size;
        /* valores do pax por cima */
        if (have_pax) {
            if (pax->set & S_UID) archive_entry_set_uid(e, pax->uid);
            if (pax->set & S_GID) archive_entry_set_gid(e, pax->gid);
            if (pax->uname.s) archive_entry_set_uname(e, pax->uname.s);
            if (pax->gname.s) archive_entry_set_gname(e, pax->gname.s);
            if (pax->set & S_MTIME) archive_entry_set_mtime(e, pax->mt, pax->mtn);
            if (pax->set & S_ATIME) archive_entry_set_atime(e, pax->at, pax->atn);
            if (pax->set & S_CTIME) archive_entry_set_ctime(e, pax->ct, pax->ctn);
            if (pax->set & S_BTIME) archive_entry_set_birthtime(e, pax->bt, pax->btn);
            if (pax->set & S_DEV) archive_entry_set_dev(e, pax->dev);
            if (pax->set & S_INO) archive_entry_set_ino(e, pax->ino);
            if (pax->set & S_NLINK) archive_entry_set_nlink(e, pax->nlink);
            if (pax->set & S_RDEV) archive_entry_set_rdev(e, pax->rdev);
            if (pax->fset || pax->fclr) archive_entry_set_fflags(e, pax->fset, pax->fclr);
            for (xat *x = pax->xa; x; x = x->next) archive_entry_xattr_add_entry(e, x->name, x->val, x->size);
            for (acle *x = pax->acl; x; x = x->next) archive_entry_acl_add_entry(e, x->type, x->perm, x->tag, x->qual, x->name);
        }
        /* GNU: tamanho de link/pasta não tem dados */
        i64 dsize = (i64)size;
        if (t == AE_IFDIR || t == AE_IFLNK || t == AE_IFCHR || t == AE_IFBLK || t == AE_IFIFO) {
            archive_entry_set_size(e, 0);
        } else if (type == '1') {
            archive_entry_set_size(e, dsize);      /* pax: hard link pode ter dados */
        } else archive_entry_set_size(e, dsize);
        a->dmode = dsize ? 1 : 0;
        a->left = dsize; a->doff = 0;
        a->pad = (i64)((512 - (u64)dsize % 512) % 512);
        a->dcrc_check = 0;
        if (a->fmt == FMT_TAR || a->fmt == FMT_USTAR) a->fmt = have_pax ? FMT_PAX : !memcmp(hdr + 257, "ustar", 5) ? FMT_USTAR : FMT_TAR;
        break;
    }
out:
    free(longname); free(longlink);
    archive_entry_free(pax);
    return ret;
}
/* strtoul sem depender do sinal */
static unsigned long strtoul_compat(const char *s) { return (unsigned long)strtoull(s, 0, 10); }

/* --- cpio */
static int read_cpio(archive *a, archive_entry *e) {
    const u8 *h;
    a->hdr_pos = (i64)top_total(a);
    int newc = a->fmt != FMT_CPIO_ODC;
    size_t hl = newc ? 110 : 76;
    size_t n = rpeek(a, hl, &h);
    if (n == (size_t)-1) return ARCHIVE_FATAL;
    if (n == 0) return ARCHIVE_EOF;
    if (n < hl || (newc ? (memcmp(h, "07070", 5) || (h[5] != '1' && h[5] != '2')) : memcmp(h, "070707", 6))) {
        a_err(a, E_FTYPE, "cabeçalho cpio inválido"); return ARCHIVE_FATAL;
    }
    u64 ino, mode, uid, gid, nlink, mtime, fsize, namesz, dmaj = 0, dmin = 0, rmaj = 0, rmin = 0, dev = 0, rdev = 0;
    if (newc) {
        ino = hexn(h + 6, 8); mode = hexn(h + 14, 8); uid = hexn(h + 22, 8); gid = hexn(h + 30, 8); nlink = hexn(h + 38, 8);
        mtime = hexn(h + 46, 8); fsize = hexn(h + 54, 8); dmaj = hexn(h + 62, 8); dmin = hexn(h + 70, 8); rmaj = hexn(h + 78, 8);
        rmin = hexn(h + 86, 8); namesz = hexn(h + 94, 8);
    } else {
        dev = octn(h + 6, 6); ino = octn(h + 12, 6); mode = octn(h + 18, 6); uid = octn(h + 24, 6); gid = octn(h + 30, 6);
        nlink = octn(h + 36, 6); rdev = octn(h + 42, 6); mtime = octn(h + 48, 11); namesz = octn(h + 59, 6); fsize = octn(h + 65, 11);
    }
    rconsume(a, hl);
    if (namesz > 65536) { a_err(a, E_FTYPE, "nome cpio grande demais"); return ARCHIVE_FATAL; }
    size_t npad = newc ? (4 - (hl + namesz) % 4) % 4 : 0;
    n = rpeek(a, namesz + npad, &h);
    if (n == (size_t)-1 || n < namesz + npad) { a_err(a, E_FTYPE, "cpio truncado"); return ARCHIVE_FATAL; }
    char *name = xstrndup((const char *)h, namesz ? namesz - 1 : 0);
    rconsume(a, namesz + npad);
    if (name && !strcmp(name, "TRAILER!!!")) { free(name); return ARCHIVE_EOF; }
    archive_entry_clear(e);
    archive_entry_set_pathname(e, name);
    free(name);
    archive_entry_set_mode(e, (u32)mode);
    archive_entry_set_uid(e, (i64)uid); archive_entry_set_gid(e, (i64)gid);
    archive_entry_set_nlink(e, (u32)nlink); archive_entry_set_ino(e, (i64)ino);
    archive_entry_set_mtime(e, (i64)mtime, 0);
    if (newc) { archive_entry_set_dev(e, mkdev(dmaj, dmin)); archive_entry_set_rdev(e, mkdev(rmaj, rmin)); }
    else { archive_entry_set_dev(e, dev); archive_entry_set_rdev(e, rdev); }
    i64 dpad = newc ? (i64)((4 - fsize % 4) % 4) : 0;
    if ((mode & AE_IFMT) == AE_IFLNK) {
        n = rpeek(a, (size_t)fsize, &h);
        if (n == (size_t)-1 || n < fsize) { a_err(a, E_FTYPE, "cpio truncado"); return ARCHIVE_FATAL; }
        char *t = xstrndup((const char *)h, (size_t)fsize);
        archive_entry_set_symlink(e, t);
        free(t);
        rconsume(a, (size_t)fsize);
        rskip(a, dpad);
        archive_entry_set_size(e, 0);
        a->dmode = 0; a->left = 0; a->pad = 0;
        return ARCHIVE_OK;
    }
    archive_entry_set_size(e, (i64)fsize);
    a->dmode = fsize ? 1 : 0; a->left = (i64)fsize; a->pad = dpad; a->doff = 0; a->dcrc_check = 0;
    return ARCHIVE_OK;
}

/* --- ar */
static int read_ar(archive *a, archive_entry *e) {
    const u8 *h;
    if (a->hdr_pos == 0 && top_total(a) == 0) rconsume(a, 8);
    for (;;) {
        a->hdr_pos = (i64)top_total(a);
        size_t n = rpeek(a, 60, &h);
        if (n == (size_t)-1) return ARCHIVE_FATAL;
        if (n == 0) return ARCHIVE_EOF;
        if (n == 1 && h[0] == '\n') { rconsume(a, 1); continue; }
        if (n < 60 || h[58] != '`' || h[59] != '\n') { a_err(a, E_FTYPE, "cabeçalho ar inválido"); return ARCHIVE_FATAL; }
        char nm[17]; memcpy(nm, h, 16); nm[16] = 0;
        char num[13];
        memcpy(num, h + 48, 10); num[10] = 0;
        i64 size = strtoll(num, 0, 10);
        memcpy(num, h + 16, 12); num[12] = 0;
        i64 mtime = strtoll(num, 0, 10);
        memcpy(num, h + 28, 6); num[6] = 0;
        i64 uid = strtoll(num, 0, 10);
        memcpy(num, h + 34, 6); num[6] = 0;
        i64 gid = strtoll(num, 0, 10);
        memcpy(num, h + 40, 8); num[8] = 0;
        u32 mode = (u32)strtol(num, 0, 8);
        rconsume(a, 60);
        i64 pad = size & 1;
        int k = 15;
        while (k >= 0 && nm[k] == ' ') nm[k--] = 0;
        if (!strcmp(nm, "//")) {                    /* tabela de nomes do GNU */
            free(a->ar_names);
            a->ar_names = malloc((size_t)size + 1);
            if (!a->ar_names) return ARCHIVE_FATAL;
            n = rpeek(a, (size_t)size, &h);
            if (n == (size_t)-1 || (i64)n < size) return ARCHIVE_FATAL;
            memcpy(a->ar_names, h, (size_t)size); a->ar_names[size] = 0; a->ar_namesn = (size_t)size;
            rconsume(a, (size_t)size); rskip(a, pad);
            a->fmt = FMT_AR_GNU;
            continue;
        }
        archive_entry_clear(e);
        char *name = 0;
        if (!strcmp(nm, "/") || !strcmp(nm, "/SYM64/") || !strcmp(nm, "__.SYMDEF") || !strcmp(nm, "__.SYMDEF SORTED")) {
            archive_entry_set_pathname(e, "/");
            name = strdup("/");
        } else if (!strncmp(nm, "#1/", 3)) {        /* BSD: o nome vem antes dos dados */
            size_t l = (size_t)strtol(nm + 3, 0, 10);
            n = rpeek(a, l, &h);
            if (n == (size_t)-1 || n < l) return ARCHIVE_FATAL;
            name = xstrndup((const char *)h, l);
            if (name) name[strlen(name)] = 0;
            rconsume(a, l);
            size -= (i64)l;
            a->fmt = FMT_AR_BSD;
        } else if (nm[0] == '/' && nm[1] >= '0' && nm[1] <= '9' && a->ar_names) {
            size_t off = (size_t)strtol(nm + 1, 0, 10);
            if (off >= a->ar_namesn) return ARCHIVE_FATAL;
            const char *s = a->ar_names + off;
            size_t l = 0;
            while (off + l < a->ar_namesn && s[l] != '/' && s[l] != '\n') l++;
            name = xstrndup(s, l);
        } else {
            size_t l = strlen(nm);
            if (l && nm[l - 1] == '/') nm[l - 1] = 0;
            name = strdup(nm);
        }
        archive_entry_set_pathname(e, name);
        free(name);
        archive_entry_set_mode(e, mode ? mode : AE_IFREG | 0644);
        if (!(e->mode & AE_IFMT)) archive_entry_set_filetype(e, AE_IFREG);
        archive_entry_set_uid(e, uid); archive_entry_set_gid(e, gid);
        archive_entry_set_mtime(e, mtime, 0);
        archive_entry_set_size(e, size);
        a->dmode = size ? 1 : 0; a->left = size; a->pad = pad; a->doff = 0; a->dcrc_check = 0;
        if (a->fmt == FMT_AR) a->fmt = FMT_AR_GNU;
        return ARCHIVE_OK;
    }
}

/* --- zip */
static i64 dos_time(u32 t, u32 d) {
    int y = (int)(d >> 9) + 1980, mo = (int)(d >> 5 & 15), da = (int)(d & 31), h = (int)(t >> 11), mi = (int)(t >> 5 & 63), s = (int)(t & 31) * 2;
    if (mo < 1) mo = 1;
    if (da < 1) da = 1;
    /* dias desde 1970 (hora local tratada como UTC, como o mOS sem fuso) */
    int yy = y - (mo <= 2), era = yy / 400, yoe = yy - era * 400, mp = (mo + 9) % 12, doy = (153 * mp + 2) / 5 + da - 1;
    i64 days = (i64)era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return days * 86400 + h * 3600 + mi * 60 + s;
}
static void zip_extra(const u8 *x, size_t n, archive_entry *e, u64 *usize, u64 *csize, u64 *off, int local) {
    size_t p = 0;
    while (p + 4 <= n) {
        u32 id = rd16(x + p), sz = rd16(x + p + 2);
        const u8 *d = x + p + 4;
        if (p + 4 + sz > n) break;
        if (id == 0x0001) {                         /* zip64 */
            size_t q = 0;
            if (*usize == 0xffffffffu && q + 8 <= sz) { *usize = rd64(d + q); q += 8; }
            if (*csize == 0xffffffffu && q + 8 <= sz) { *csize = rd64(d + q); q += 8; }
            if (off && *off == 0xffffffffu && q + 8 <= sz) { *off = rd64(d + q); q += 8; }
        } else if (id == 0x5455 && sz >= 1) {       /* UT: tempos estendidos */
            u8 fl = d[0];
            size_t q = 1;
            if ((fl & 1) && q + 4 <= sz) { archive_entry_set_mtime(e, (i32)rd32(d + q), 0); q += 4; }
            if (local) {
                if ((fl & 2) && q + 4 <= sz) { archive_entry_set_atime(e, (i32)rd32(d + q), 0); q += 4; }
                if ((fl & 4) && q + 4 <= sz) { archive_entry_set_birthtime(e, (i32)rd32(d + q), 0); q += 4; }
            }
        } else if (id == 0x7875 && sz >= 3) {       /* ux: uid/gid do Info-ZIP */
            size_t q = 1;
            u32 ul = d[q++];
            u64 v = 0;
            for (u32 i = 0; i < ul && i < 8 && q + i < sz; i++) v |= (u64)d[q + i] << (8 * i);
            archive_entry_set_uid(e, (i64)v);
            q += ul;
            if (q < sz) {
                u32 gl = d[q++];
                v = 0;
                for (u32 i = 0; i < gl && i < 8 && q + i < sz; i++) v |= (u64)d[q + i] << (8 * i);
                archive_entry_set_gid(e, (i64)v);
            }
        } else if (id == 0x5855 && sz >= 8 && local) {   /* UX antigo */
            archive_entry_set_atime(e, (i32)rd32(d), 0);
            archive_entry_set_mtime(e, (i32)rd32(d + 4), 0);
            if (sz >= 12) { archive_entry_set_uid(e, rd16(d + 8)); archive_entry_set_gid(e, rd16(d + 10)); }
        }
        p += 4 + sz;
    }
}
/* diretório central (fonte buscável e sem filtro) */
static int zip_load_cd(archive *a) {
    i64 end = src_seek(a, 0, 2);
    if (end < 22) return -1;
    i64 tail = end < 65557 ? end : 65557;
    u8 *t = malloc((size_t)tail);
    if (!t) return -1;
    src_seek(a, end - tail, 0);
    i64 got = 0;
    while (got < tail) {
        const void *b;
        la_ssize k;
        if (a->src == 2) { size_t n = a->memn - a->mempos; if ((i64)n > tail - got) n = (size_t)(tail - got); memcpy(t + got, a->mem + a->mempos, n); a->mempos += n; k = (la_ssize)n; }
        else if (a->src == 1) { k = read(a->fd, t + got, (size_t)(tail - got)); }
        else { k = a->read_cb(a, a->ncd ? a->cd[0] : 0, &b); if (k > 0) { if (k > tail - got) k = (la_ssize)(tail - got); memcpy(t + got, b, (size_t)k); } }
        if (k <= 0) break;
        got += k;
    }
    i64 eocd = -1;
    for (i64 i = got - 22; i >= 0; i--) if (t[i] == 'P' && t[i + 1] == 'K' && t[i + 2] == 5 && t[i + 3] == 6) { eocd = i; break; }
    if (eocd < 0) { free(t); return -1; }
    u64 cnt = rd16(t + eocd + 10), cdsize = rd32(t + eocd + 12), cdoff = rd32(t + eocd + 16);
    i64 eocd_abs = end - tail + eocd;
    if ((cnt == 0xffff || cdoff == 0xffffffffu) && eocd >= 20 && !memcmp(t + eocd - 20, "PK\6\7", 4)) {
        u64 z64 = rd64(t + eocd - 20 + 8);
        u8 z[56];
        src_seek(a, (i64)z64, 0);
        size_t zg = 0;
        while (zg < 56) {
            la_ssize k;
            const void *b;
            if (a->src == 2) { size_t n = a->memn - a->mempos; if (n > 56 - zg) n = 56 - zg; memcpy(z + zg, a->mem + a->mempos, n); a->mempos += n; k = (la_ssize)n; }
            else if (a->src == 1) k = read(a->fd, z + zg, 56 - zg);
            else { k = a->read_cb(a, a->ncd ? a->cd[0] : 0, &b); if (k > 0) { if ((size_t)k > 56 - zg) k = (la_ssize)(56 - zg); memcpy(z + zg, b, (size_t)k); } }
            if (k <= 0) break;
            zg += (size_t)k;
        }
        if (zg == 56 && !memcmp(z, "PK\6\6", 4)) { cnt = rd64(z + 32); cdsize = rd64(z + 40); cdoff = rd64(z + 48); }
    }
    free(t);
    (void)eocd_abs;
    if (cdsize > (256u << 20)) return -1;
    u8 *cd = malloc((size_t)cdsize + 1);
    if (!cd) return -1;
    src_seek(a, (i64)cdoff, 0);
    u64 cg = 0;
    while (cg < cdsize) {
        la_ssize k;
        const void *b;
        if (a->src == 2) { size_t n = a->memn - a->mempos; if (n > cdsize - cg) n = (size_t)(cdsize - cg); memcpy(cd + cg, a->mem + a->mempos, n); a->mempos += n; k = (la_ssize)n; }
        else if (a->src == 1) k = read(a->fd, cd + cg, (size_t)(cdsize - cg));
        else { k = a->read_cb(a, a->ncd ? a->cd[0] : 0, &b); if (k > 0) { if ((u64)k > cdsize - cg) k = (la_ssize)(cdsize - cg); memcpy(cd + cg, b, (size_t)k); } }
        if (k <= 0) break;
        cg += (u64)k;
    }
    zcd **tl = &a->zl;
    size_t p = 0;
    for (u64 i = 0; i < cnt && p + 46 <= cg; i++) {
        const u8 *c = cd + p;
        if (memcmp(c, "PK\1\2", 4)) break;
        zcd *z = calloc(1, sizeof *z);
        if (!z) break;
        z->vmade = (u16)rd16(c + 4); z->flags = (int)rd16(c + 8); z->method = (int)rd16(c + 10);
        z->mtime = dos_time(rd16(c + 12), rd16(c + 14));
        z->crc = rd32(c + 16); z->csize = rd32(c + 20); z->usize = rd32(c + 24);
        u32 nl = rd16(c + 28), xl = rd16(c + 30), cl = rd16(c + 32);
        z->ext = rd32(c + 38); z->off = rd32(c + 42);
        if (p + 46 + nl + xl + cl > cg) { free(z); break; }
        z->name = xstrndup((const char *)c + 46, nl);
        z->extra = malloc(xl ? xl : 1);
        if (z->extra) { memcpy(z->extra, c + 46 + nl, xl); z->nextra = (u16)xl; }
        archive_entry *tmp = archive_entry_new();
        zip_extra(c + 46 + nl, xl, tmp, &z->usize, &z->csize, &z->off, 0);
        archive_entry_free(tmp);
        if ((z->vmade >> 8) == 3 || (z->vmade >> 8) == 19) z->unixmode = 1, z->mode = z->ext >> 16;   /* Unix / OS X */
        *tl = z; tl = &z->next;
        p += 46 + nl + xl + cl;
    }
    free(cd);
    a->zit = a->zl;
    a->zseek = 1;
    return 0;
}
/* seek do nível 0: esvazia a janela */
static int lev0_seek(archive *a, i64 off) {
    if (src_seek(a, off, 0) < 0) return -1;
    rlev *l = &a->lev[0];
    l->pos = l->len = 0; l->eof = 0; l->total = (u64)off;
    return 0;
}
static int zip_begin_data(archive *a, archive_entry *e, int method, u64 csize, u64 usize, u32 crc, int desc) {
    data_end(a);
    a->dcrc = 0; a->dcrc_want = crc; a->dcrc_check = 1; a->ddesc = desc; a->doff = 0; a->pad = 0;
    (void)usize;
    if (method == 0) {
        if (desc && !a->zseek && csize == 0) { a->dmode = 6; a->left = 0; }
        else { a->dmode = csize ? 1 : 0; a->left = (i64)csize; if (!csize) a->dcrc_check = crc != 0; }
    } else if (method == 8) {
        if (!cz_raw_begin(&a->dz, 0)) return ARCHIVE_FATAL;
        a->dz_on = 1; a->dmode = 2; a->left = (desc && !a->zseek && !csize) ? -1 : (i64)csize;
    } else if (method == 12) {
        memset(&a->dbz, 0, sizeof a->dbz);
        if (BZ2_bzDecompressInit(&a->dbz, 0, 0)) return ARCHIVE_FATAL;
        a->dbz_on = 1; a->dmode = 3; a->left = (desc && !a->zseek && !csize) ? -1 : (i64)csize;
    } else if (method == 95) {
        memset(&a->dx, 0, sizeof a->dx);
        if (lzma_stream_decoder(&a->dx, (u64)-1, 0)) return ARCHIVE_FATAL;
        a->dx_on = 1; a->dmode = 4; a->left = (desc && !a->zseek && !csize) ? -1 : (i64)csize;
    } else {
        a_err(a, E_FTYPE, "método de compressão zip %d não suportado", method);
        archive_entry_set_size(e, (i64)usize);
        a->dmode = 0; a->left = 0;
        a->pad = (i64)csize;
        return ARCHIVE_WARN;
    }
    return ARCHIVE_OK;
}
static int read_zip(archive *a, archive_entry *e) {
    if (!a->zseek && a->nlev == 1 && a->file_count == 0 && !a->zl && src_seekable(a)) {
        if (zip_load_cd(a) == 0) lev0_seek(a, 0);
        else { a->zseek = 0; src_seek(a, 0, 0); lev0_seek(a, 0); }
    }
    for (;;) {
        zcd *z = 0;
        if (a->zseek) {
            z = a->zit;
            if (!z) return ARCHIVE_EOF;
            a->zit = z->next;
            /* __MACOSX/x/._y: vira o mac_metadata de x/y (o libarchive do macOS faz isso) */
            if (!strncmp(z->name, "__MACOSX/", 9)) continue;
            if (lev0_seek(a, (i64)z->off)) { a_err(a, E_IO, "seek falhou"); return ARCHIVE_FATAL; }
        }
        const u8 *h;
        a->hdr_pos = (i64)top_total(a);
        size_t n = rpeek(a, 30, &h);
        if (n == (size_t)-1) return ARCHIVE_FATAL;
        if (n < 4) return ARCHIVE_EOF;
        if (!memcmp(h, "PK\7\x08", 4) && !a->zseek) { rconsume(a, 4); continue; }   /* marca de volume */
        if (!memcmp(h, "PK00", 4)) { rconsume(a, 4); continue; }
        if (!memcmp(h, "PK\1\2", 4) || !memcmp(h, "PK\5\6", 4) || !memcmp(h, "PK\6\6", 4)) return ARCHIVE_EOF;
        if (n < 30 || memcmp(h, "PK\3\4", 4)) { a_err(a, E_FTYPE, "cabeçalho zip inválido"); return ARCHIVE_FATAL; }
        int flags = (int)rd16(h + 6), method = (int)rd16(h + 8);
        i64 mtime = dos_time(rd16(h + 10), rd16(h + 12));
        u32 crc = rd32(h + 14);
        u64 csize = rd32(h + 18), usize = rd32(h + 22);
        u32 nl = rd16(h + 26), xl = rd16(h + 28);
        n = rpeek(a, 30 + nl + xl, &h);
        if (n == (size_t)-1 || n < 30 + nl + xl) { a_err(a, E_FTYPE, "zip truncado"); return ARCHIVE_FATAL; }
        archive_entry_clear(e);
        char *name = xstrndup((const char *)h + 30, nl);
        archive_entry_set_pathname(e, name);
        archive_entry_set_mtime(e, mtime, 0);
        zip_extra(h + 30 + nl, xl, e, &usize, &csize, 0, 1);
        rconsume(a, 30 + nl + xl);
        if (z) {                                    /* o diretório central manda */
            csize = z->csize; usize = z->usize; crc = z->crc; method = z->method; flags = z->flags;
            zip_extra(z->extra, z->nextra, e, &usize, &csize, 0, 0);
        }
        int desc = (flags & 8) != 0;
        if (flags & 1) { a->enc_seen = 1; archive_entry_set_is_data_encrypted(e, 1); }
        size_t len = name ? strlen(name) : 0;
        u32 mode;
        if (z && z->unixmode && (z->mode & AE_IFMT)) mode = z->mode;
        else if ((len && name[len - 1] == '/') || (z && (z->ext & 0x10))) mode = AE_IFDIR | 0755;
        else mode = AE_IFREG | 0644;
        if (z && !z->unixmode && (z->ext & 1) && (mode & AE_IFMT) == AE_IFREG) mode &= ~0222;   /* somente leitura do DOS */
        if ((mode & AE_IFMT) == AE_IFDIR && len > 1 && name[len - 1] == '/') { name[len - 1] = 0; }
        archive_entry_set_pathname(e, name);
        archive_entry_set_mode(e, mode);
        archive_entry_set_size(e, (mode & AE_IFMT) == AE_IFREG ? (i64)usize : 0);
        /* mac_metadata de __MACOSX/<pasta>/._<nome> */
        if (a->zseek && name) {
            const char *slash = strrchr(name, '/');
            char *mp;
            size_t ml = len + 16;
            mp = malloc(ml);
            if (mp) {
                if (slash) snprintf(mp, ml, "__MACOSX/%.*s/._%s", (int)(slash - name), name, slash + 1);
                else snprintf(mp, ml, "__MACOSX/._%s", name);
                for (zcd *m = a->zl; m; m = m->next) if (!strcmp(m->name, mp) && m->usize < (16u << 20)) {
                    /* lê o AppleDouble agora; depois volta para os dados desta entrada */
                    i64 here = (i64)a->lev[0].total - (i64)(a->lev[0].len - a->lev[0].pos);
                    if (!lev0_seek(a, (i64)m->off)) {
                        const u8 *mh;
                        size_t k = rpeek(a, 30, &mh);
                        if (k >= 30 && !memcmp(mh, "PK\3\4", 4)) {
                            u32 mnl = rd16(mh + 26), mxl = rd16(mh + 28);
                            rconsume(a, 30 + mnl + mxl);
                            archive_entry *tmp = archive_entry_new();
                            if (zip_begin_data(a, tmp, m->method, m->csize, m->usize, m->crc, 0) == ARCHIVE_OK) {
                                u8 *buf = malloc((size_t)m->usize + 1);
                                size_t got = 0;
                                la_ssize r;
                                while (buf && got < m->usize && (r = data_read(a, buf + got, (size_t)(m->usize - got))) > 0) got += (size_t)r;
                                if (buf && got == m->usize) archive_entry_copy_mac_metadata(e, buf, got);
                                free(buf);
                            }
                            data_end(a);
                            archive_entry_free(tmp);
                        }
                    }
                    lev0_seek(a, here);
                    break;
                }
                free(mp);
            }
        }
        free(name);
        a->file_count += 0;
        int r = zip_begin_data(a, e, method, csize, usize, crc, desc);
        if (r == ARCHIVE_FATAL) return r;
        if (flags & 1) { a->dmode = 0; a->pad = (i64)csize; a_err(a, E_FTYPE, "entrada zip criptografada não suportada no mOS"); r = ARCHIVE_WARN; }
        a->dzip64 = usize > 0xffffffffu || csize > 0xffffffffu;
        /* link simbólico: o alvo são os dados */
        if ((mode & AE_IFMT) == AE_IFLNK && r == ARCHIVE_OK) {
            u8 tb[4096];
            size_t got = 0;
            la_ssize k;
            while (got < sizeof tb - 1 && (k = data_read(a, tb + got, sizeof tb - 1 - got)) > 0) got += (size_t)k;
            tb[got] = 0;
            archive_entry_set_symlink(e, (char *)tb);
            archive_entry_set_size(e, 0);
            skip_entry_data(a);
        }
        if (a->fmt == FMT_ZIP) {}
        return r;
    }
}

/* --- raw */
static int read_raw(archive *a, archive_entry *e) {
    if (a->file_count > 0) return ARCHIVE_EOF;
    archive_entry_clear(e);
    archive_entry_set_pathname(e, "data");
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_perm(e, 0644);
    a->dmode = 1; a->left = -1; a->pad = 0; a->doff = 0; a->dcrc_check = 0;
    return ARCHIVE_OK;
}

#include "libarchive_7z.inc"

/* ================================================================ leitura: dados */
static la_ssize data_read(archive *a, void *buf, size_t n) {
    u8 *out = buf;
    size_t done = 0;
    while (done < n && a->dmode) {
        const u8 *p;
        if (a->dmode == 1) {                        /* cru */
            if (a->left == 0) { a->dmode = 0; break; }
            size_t want = n - done;
            if (a->left > 0 && (i64)want > a->left) want = (size_t)a->left;
            size_t k = rpeek(a, 1, &p);
            if (k == (size_t)-1) return ARCHIVE_FATAL;
            if (!k) {
                if (a->left < 0) { a->left = 0; a->dmode = 0; break; }
                a_err(a, E_FTYPE, "Truncated input file (needed %lld bytes, only %zu available)", (long long)a->left, k);
                return ARCHIVE_FATAL;
            }
            if (k > want) k = want;
            memcpy(out + done, p, k);
            rconsume(a, k);
            if (a->left > 0) a->left -= (i64)k;
            done += k;
            if (a->dcrc_check) a->dcrc = (u32)crc32(a->dcrc, out + done - k, (unsigned)k);
            if (a->left == 0) a->dmode = 0;
        } else if (a->dmode == 6) {                 /* stored com descritor no fluxo: procura PK\7\8 com CRC e tamanho */
            size_t k = rpeek(a, 16, &p);
            if (k == (size_t)-1) return ARCHIVE_FATAL;
            if (k < 16) { a_err(a, E_FTYPE, "zip truncado"); return ARCHIVE_FATAL; }
            if (!memcmp(p, "PK\7\x08", 4) && rd32(p + 4) == a->dcrc && rd32(p + 8) == (u32)a->doff) { a->dmode = 0; a->ddesc = 0; rconsume(a, 16); break; }
            out[done++] = p[0];
            a->dcrc = (u32)crc32(a->dcrc, p, 1);
            rconsume(a, 1);
            a->doff++;
            continue;
        } else if (a->dmode >= 2 && a->dmode <= 4) {   /* deflate / bzip2 / xz da entrada zip */
            size_t k = rpeek(a, 1, &p);
            if (k == (size_t)-1) return ARCHIVE_FATAL;
            if (a->left >= 0 && (i64)k > a->left) k = (size_t)a->left;
            size_t used, made;
            int end = 0, bad = 0;
            size_t room = n - done;
            if (a->dmode == 2) {
                a->dz.next_in = p; a->dz.avail_in = (unsigned)(k > 0x40000000 ? 0x40000000 : k);
                a->dz.next_out = out + done; a->dz.avail_out = (unsigned)(room > 0x40000000 ? 0x40000000 : room);
                unsigned ai = a->dz.avail_in, ao = a->dz.avail_out;
                int r = inflate(&a->dz, 0);
                used = ai - a->dz.avail_in; made = ao - a->dz.avail_out;
                end = r == 1; bad = r != 0 && r != 1 && !(r == -5 && (used || made));
            } else if (a->dmode == 3) {
                a->dbz.next_in = (char *)p; a->dbz.avail_in = (unsigned)(k > 0x40000000 ? 0x40000000 : k);
                a->dbz.next_out = (char *)out + done; a->dbz.avail_out = (unsigned)(room > 0x40000000 ? 0x40000000 : room);
                unsigned ai = a->dbz.avail_in, ao = a->dbz.avail_out;
                int r = BZ2_bzDecompress(&a->dbz);
                used = ai - a->dbz.avail_in; made = ao - a->dbz.avail_out;
                end = r == 4; bad = r != 0 && r != 4;
            } else {
                a->dx.next_in = p; a->dx.avail_in = k; a->dx.next_out = out + done; a->dx.avail_out = room;
                int r = lzma_code(&a->dx, 0);
                used = k - a->dx.avail_in; made = room - a->dx.avail_out;
                end = r == 1; bad = r != 0 && r != 1 && !(r == 10 && (used || made));
            }
            if (bad) { a_err(a, E_FTYPE, "dados comprimidos do zip inválidos"); return ARCHIVE_FATAL; }
            rconsume(a, used);
            if (a->left > 0) a->left -= (i64)used;
            a->dcrc = (u32)crc32(a->dcrc, out + done, (unsigned)made);
            done += made;
            if (end) {
                if (a->left > 0) rskip(a, a->left);
                a->left = 0;
                a->dmode = 0;
                break;
            }
            if (!used && !made) { a_err(a, E_FTYPE, "zip truncado"); return ARCHIVE_FATAL; }
        } else if (a->dmode == 7) {                 /* 7-Zip: subfluxo da pasta atual */
            la_ssize k = s7_read(a, out + done, n - done);
            if (k < 0) return k;
            done += (size_t)k;
            if (!k) break;
        } else if (a->dmode == 5) {                 /* já em memória (read_disk) */
            size_t k = a->dbufn - a->dbufpos;
            if (k > n - done) k = n - done;
            memcpy(out + done, a->dbuf + a->dbufpos, k);
            a->dbufpos += k; done += k;
            if (a->dbufpos == a->dbufn) a->dmode = 0;
        } else break;
    }
    a->doff += (i64)done;
    if (!a->dmode && a->dcrc_check) {               /* fim da entrada zip: descritor e CRC */
        a->dcrc_check = 0;
        if (a->ddesc) {
            const u8 *p;
            size_t k = rpeek(a, 24, &p);
            if (k != (size_t)-1 && k >= 12) {
                size_t sk = 0;
                if (!memcmp(p, "PK\7\x08", 4)) sk = 4;
                if (!a->zseek) a->dcrc_want = rd32(p + sk);
                sk += 4 + (a->dzip64 ? 16 : 8);
                if (!a->zseek) rconsume(a, sk);
            }
            a->ddesc = 0;
        }
        if (a->fmt == FMT_ZIP && a->dcrc != a->dcrc_want) {
            a_err(a, E_FTYPE, "ZIP bad CRC: 0x%x should be 0x%x", a->dcrc, a->dcrc_want);
            return done ? (la_ssize)done : ARCHIVE_WARN;
        }
    }
    if (a->kind == K_READ && !a->dmode) data_end(a);
    return (la_ssize)done;
}

static int rd_next(archive *a, archive_entry *e);
/* formatos de libarchive_xar.inc (incluído na parte de escrita) */
static int read_xar(archive *a, archive_entry *e);
static void xr_free(archive *a);
static int read_iso(archive *a, archive_entry *e);
static void is_free(archive *a);
int archive_read_next_header2(archive *a, archive_entry *e) {
    if (!a || !e) return ARCHIVE_FATAL;
    if (a->kind == K_RDISK) return rd_next(a, e);
    if (a->state == ST_FATAL) { if (!a->has_err) a_err(a, E_INVAL, "archive em estado de erro"); return ARCHIVE_FATAL; }
    if (a->state == ST_EOF) return ARCHIVE_EOF;
    if (a->state != ST_HEADER && a->state != ST_DATA) { a_err(a, E_INVAL, "archive não aberto"); return ARCHIVE_FATAL; }
    archive_clear_error(a);
    if (a->state == ST_DATA && skip_entry_data(a) != ARCHIVE_OK) { a->state = ST_FATAL; return ARCHIVE_FATAL; }
    data_end(a);
    if (!a->fmt) { int r = detect_format(a); if (r) { a->state = ST_FATAL; return r; } }
    int r;
    for (;;) {
        switch (a->fmt) {
        case FMT_EMPTY: r = ARCHIVE_EOF; break;
        case FMT_ZIP: r = read_zip(a, e); break;
        case FMT_CPIO_NEWC: case FMT_CPIO_CRC: case FMT_CPIO_ODC: r = read_cpio(a, e); break;
        case FMT_AR: case FMT_AR_GNU: case FMT_AR_BSD: r = read_ar(a, e); break;
        case FMT_RAW: r = read_raw(a, e); break;
        case FMT_7ZIP: r = read_7z(a, e); break;
        case FMT_XAR: r = read_xar(a, e); break;
        case FMT_ISO: case FMT_ISO + 1: r = read_iso(a, e); break;
        default: r = read_tar(a, e);
        }
        break;
    }
    if (r == ARCHIVE_EOF) { a->state = ST_EOF; return r; }
    if (r == ARCHIVE_FATAL) { a->state = ST_FATAL; return r; }
    a->state = ST_DATA;
    a->file_count++;
    return r;
}
int archive_read_next_header(archive *a, archive_entry **out) {
    if (!a || !out) return ARCHIVE_FATAL;
    if (!a->cur) a->cur = archive_entry_new();
    int r = archive_read_next_header2(a, a->cur);
    *out = (r == ARCHIVE_OK || r == ARCHIVE_WARN) ? a->cur : 0;
    return r;
}
i64 archive_read_header_position(archive *a) { return a ? a->hdr_pos : 0; }

static la_ssize rd_data(archive *a, void *buf, size_t n);
la_ssize archive_read_data(archive *a, void *buf, size_t n) {
    if (!a) return ARCHIVE_FATAL;
    if (a->kind == K_RDISK) return rd_data(a, buf, n);
    if (a->state != ST_DATA) return a->state == ST_FATAL ? ARCHIVE_FATAL : 0;
    if (!a->dmode) return 0;
    return data_read(a, buf, n);
}
int archive_read_data_block(archive *a, const void **buf, size_t *size, i64 *off) {
    if (!a) return ARCHIVE_FATAL;
    if (!a->blk) { a->blkcap = 65536; a->blk = malloc(a->blkcap); if (!a->blk) return ARCHIVE_FATAL; }
    i64 o = a->doff;
    la_ssize k = archive_read_data(a, a->blk, a->blkcap);
    if (k < 0) { if (buf) *buf = 0; if (size) *size = 0; return (int)k; }
    if (k == 0) { if (buf) *buf = 0; if (size) *size = 0; if (off) *off = a->doff; return ARCHIVE_EOF; }
    if (buf) *buf = a->blk;
    if (size) *size = (size_t)k;
    if (off) *off = a->kind == K_RDISK ? o : o;
    return ARCHIVE_OK;
}
int archive_read_data_skip(archive *a) {
    if (!a) return ARCHIVE_FATAL;
    if (a->kind == K_RDISK) { if (a->rd_fd >= 0) { close(a->rd_fd); a->rd_fd = -1; } return ARCHIVE_OK; }
    if (a->state != ST_DATA) return ARCHIVE_OK;
    int r = skip_entry_data(a);
    data_end(a);
    a->state = ST_HEADER;
    return r;
}
int archive_read_data_into_fd(archive *a, int fd) {
    const void *b;
    size_t n;
    i64 off;
    int r;
    while ((r = archive_read_data_block(a, &b, &n, &off)) == ARCHIVE_OK) {
        const u8 *p = b;
        while (n) { long k = write(fd, p, n); if (k <= 0) { a_err(a, cx_errno, "erro de escrita"); return ARCHIVE_FATAL; } p += k; n -= (size_t)k; }
    }
    return r == ARCHIVE_EOF ? ARCHIVE_OK : r;
}
i64 archive_seek_data(archive *a, i64 off, int wh) { (void)off; (void)wh; a_err(a, E_NOTSUP, "archive_seek_data não suportado no mOS"); return ARCHIVE_FAILED; }

int archive_read_close(archive *a) {
    if (!a) return ARCHIVE_FATAL;
    if (a->kind == K_RDISK) {
        while (a->tree) { dstk *t = a->tree; a->tree = t->next; if (t->dir) closedir(t->dir); free(t->path); free(t); }
        if (a->rd_fd >= 0) { close(a->rd_fd); a->rd_fd = -1; }
        a->state = ST_CLOSED;
        return ARCHIVE_OK;
    }
    data_end(a);
    for (int i = a->nlev - 1; i >= 0; i--) lev_free(&a->lev[i]);
    a->nlev = 0;
    if (a->src == 0 && a->close_cb && a->state != ST_NEW && a->state != ST_CLOSED) a->close_cb(a, a->ncd ? a->cd[a->icd] : 0);
    if (a->own_fd && a->fd >= 0) close(a->fd);
    a->fd = -1; a->own_fd = 0;
    for (zcd *z = a->zl, *n; z; z = n) { n = z->next; free(z->name); free(z->extra); free(z); }
    a->zl = a->zit = 0; a->zseek = 0;
    s7_free(a);
    if (a->fmt == FMT_XAR) xr_free(a);
    else if ((a->fmt & 0xff0000) == FMT_ISO) is_free(a);
    a->state = ST_CLOSED;
    return ARCHIVE_OK;
}
static void match_free_lists(archive *a);
int archive_read_free(archive *a) {
    if (!a) return ARCHIVE_OK;
    if (a->kind == K_MATCH) { match_free_lists(a); free(a); return ARCHIVE_OK; }
    if (a->state != ST_CLOSED) archive_read_close(a);
    archive_entry_free(a->cur);
    free(a->cd); free(a->rawbuf); free(a->blk); free(a->ar_names); free(a->pass);
    for (int i = 0; i < a->nnames; i++) free(a->names[i]);
    free(a->names);
    free(a->rd_root); free(a->rd_curpath);
    if (a->gnl_c) a->gnl_c(a->gnl_d);
    if (a->unl_c) a->unl_c(a->unl_d);
    free(a);
    return ARCHIVE_OK;
}
int archive_read_finish(archive *a) { return archive_read_free(a); }

/* informação do fluxo */
static int a_nfilters(archive *a) { return a->kind == K_READ ? (a->nlev ? a->nlev : 1) : a->nwf + 1; }
int archive_filter_count(archive *a) { return a ? a_nfilters(a) : 0; }
static int filt_at(archive *a, int n, int *code) {
    int c = a_nfilters(a);
    if (n < 0) n = c - 1;
    if (n >= c) return -1;
    if (a->kind == K_READ) { int i = a->nlev - 1 - n; *code = i > 0 ? a->lev[i].code : F_NONE; }
    else { int i = a->nwf - 1 - n; *code = i >= 0 ? a->wfil[i] : F_NONE; }
    return n;
}
int archive_filter_code(archive *a, int n) { int c = 0; if (!a || filt_at(a, n, &c) < 0) return -1; return c; }
const char *archive_filter_name(archive *a, int n) { int c = 0; if (!a || filt_at(a, n, &c) < 0) return 0; return filter_name(c); }
i64 archive_filter_bytes(archive *a, int n) {
    if (!a) return -1;
    int c, k = filt_at(a, n, &c);
    if (k < 0) return -1;
    if (a->kind == K_READ) { int i = a->nlev - 1 - k; return i >= 0 ? (i64)a->lev[i].total : 0; }
    return k == a_nfilters(a) - 1 ? (i64)a->wbytes : (i64)a->wbytes;
}
int archive_compression(archive *a) { return archive_filter_code(a, 0); }
const char *archive_compression_name(archive *a) { return archive_filter_name(a, 0); }
i64 archive_position_compressed(archive *a) { return archive_filter_bytes(a, -1); }
i64 archive_position_uncompressed(archive *a) { return archive_filter_bytes(a, 0); }
int archive_format(archive *a) {
    if (!a) return 0;
    if (a->kind == K_WRITE) return a->wfmt == FMT_V7 ? FMT_TAR : a->wfmt;
    return a->fmt == FMT_CPIO_CRC ? FMT_CPIO_CRC : a->fmt;
}
const char *archive_format_name(archive *a) {
    int f = a ? (a->kind == K_WRITE ? a->wfmt : a->fmt) : 0;
    switch (f) {
    case FMT_USTAR: return "POSIX ustar format";
    case FMT_PAX: return "POSIX pax interchange format";
    case FMT_PAXR: return "restricted pax format";
    case FMT_GNUTAR: return "GNU tar format";
    case FMT_TAR: case FMT_V7: return "tar (non-POSIX)";
    case FMT_ZIP: return "ZIP 2.0 (deflation)";
    case FMT_CPIO_NEWC: return "SVR4 cpio (newc)";
    case FMT_CPIO_CRC: return "SVR4 cpio (crc)";
    case FMT_CPIO_ODC: return "POSIX octet-oriented cpio";
    case FMT_AR: case FMT_AR_GNU: return "ar (GNU/SVR4)";
    case FMT_AR_BSD: return "ar (BSD)";
    case FMT_RAW: return "raw";
    case FMT_7ZIP: return "7-Zip";
    case FMT_XAR: return "xar";
    case FMT_ISO: return "ISO9660";
    case FMT_ISO + 1: return "ISO9660 with Rockridge extensions";
    case FMT_EMPTY: return "Empty file";
    }
    return 0;
}
int archive_free(archive *a);

/* ================================================================ escrita: saída e filtros */
typedef struct { z_stream z; u32 crc; u64 isize; int hdr; } wgz;
typedef struct { bz_stream bz; } wbz;
typedef struct { lzma_stream x; } wxz;
typedef struct { void *ctx; int begun; } wlz4;

static int sink_write(archive *a, const void *b, size_t n) {
    if (!n) return ARCHIVE_OK;
    a->wbytes += n;
    if (a->sink == 3) {                             /* memória */
        size_t used = a->mused ? *a->mused : 0;
        if (!a->mused) used = a->zbufn;             /* sem ponteiro de usados: não acontece pela API */
        if (used + n > a->msize) { a_err(a, E_NOMEM, "Buffer exhausted"); return ARCHIVE_FATAL; }
        memcpy(a->mbuf + used, b, n);
        if (a->mused) *a->mused = used + n;
        return ARCHIVE_OK;
    }
    if (a->sink == 2) {
        const u8 *p = b;
        while (n) { la_ssize k = a->wcb(a, a->wud, p, n); if (k <= 0) { if (!a->has_err) a_err(a, E_IO, "erro do callback de escrita"); return ARCHIVE_FATAL; } p += k; n -= (size_t)k; }
        return ARCHIVE_OK;
    }
    if (a->sink == 4) return fwrite(b, 1, n, a->wfile) == n ? ARCHIVE_OK : ARCHIVE_FATAL;
    if (a->sink == 1) {
        const u8 *p = b;
        while (n) { long k = write(a->wfd, p, n); if (k <= 0) { a_err(a, cx_errno, "Write error"); return ARCHIVE_FATAL; } p += k; n -= (size_t)k; }
        return ARCHIVE_OK;
    }
    a_err(a, E_INVAL, "archive não aberto");
    return ARCHIVE_FATAL;
}
/* passa pelos filtros a partir do i; fin = fim do fluxo */
static int filt_write(archive *a, int i, const u8 *b, size_t n, int fin) {
    if (i >= a->nwf) return sink_write(a, b, n);
    u8 out[65536];
    int code = a->wfil[i];
    if (code == F_GZIP) {
        wgz *g = a->wst[i];
        if (!g->hdr) {
            static const u8 gh[10] = {0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3};
            if (filt_write(a, i + 1, gh, 10, 0)) return ARCHIVE_FATAL;
            g->hdr = 1;
        }
        g->crc = (u32)crc32(g->crc, b, (unsigned)n); g->isize += n;
        g->z.next_in = b; g->z.avail_in = (unsigned)n;
        for (;;) {
            g->z.next_out = out; g->z.avail_out = sizeof out;
            int r = deflate(&g->z, fin ? 4 : 0);
            size_t made = sizeof out - g->z.avail_out;
            if (made && filt_write(a, i + 1, out, made, 0)) return ARCHIVE_FATAL;
            if (r == 1) break;
            if (r != 0 && r != -5) { a_err(a, E_IO, "gzip falhou"); return ARCHIVE_FATAL; }
            if (!g->z.avail_in && g->z.avail_out && !fin) break;
        }
        if (fin) {
            u8 t[8];
            for (int k = 0; k < 4; k++) { t[k] = (u8)(g->crc >> (8 * k)); t[4 + k] = (u8)(g->isize >> (8 * k)); }
            return filt_write(a, i + 1, t, 8, 1);
        }
        return ARCHIVE_OK;
    }
    if (code == F_BZIP2) {
        wbz *g = a->wst[i];
        g->bz.next_in = (char *)b; g->bz.avail_in = (unsigned)n;
        for (;;) {
            g->bz.next_out = (char *)out; g->bz.avail_out = sizeof out;
            int r = BZ2_bzCompress(&g->bz, fin ? 2 : 0);
            size_t made = sizeof out - g->bz.avail_out;
            if (made && filt_write(a, i + 1, out, made, 0)) return ARCHIVE_FATAL;
            if (r == 4) break;
            if (r < 0) { a_err(a, E_IO, "bzip2 falhou"); return ARCHIVE_FATAL; }
            if (!fin && !g->bz.avail_in) break;
        }
        return fin ? filt_write(a, i + 1, out, 0, 1) : ARCHIVE_OK;
    }
    if (code == F_XZ || code == F_LZMA) {
        wxz *g = a->wst[i];
        g->x.next_in = b; g->x.avail_in = n;
        for (;;) {
            g->x.next_out = out; g->x.avail_out = sizeof out;
            int r = lzma_code(&g->x, fin ? 3 : 0);
            size_t made = sizeof out - g->x.avail_out;
            if (made && filt_write(a, i + 1, out, made, 0)) return ARCHIVE_FATAL;
            if (r == 1) break;
            if (r != 0) { a_err(a, E_IO, "xz falhou"); return ARCHIVE_FATAL; }
            if (!fin && !g->x.avail_in) break;
        }
        return fin ? filt_write(a, i + 1, out, 0, 1) : ARCHIVE_OK;
    }
    if (code == F_LZ4) {
        wlz4 *g = a->wst[i];
        if (!g->begun) {
            size_t k = LZ4F_compressBegin(g->ctx, out, sizeof out, 0);
            if (lz4f_err(k) || filt_write(a, i + 1, out, k, 0)) return ARCHIVE_FATAL;
            g->begun = 1;
        }
        while (n) {
            size_t c = n > 16384 ? 16384 : n;
            size_t bound = LZ4F_compressBound(c, 0);
            u8 *tmp = bound > sizeof out ? malloc(bound) : out;
            if (!tmp) return ARCHIVE_FATAL;
            size_t k = LZ4F_compressUpdate(g->ctx, tmp, bound, b, c, 0);
            int bad = lz4f_err(k) || (k && filt_write(a, i + 1, tmp, k, 0));
            if (tmp != out) free(tmp);
            if (bad) return ARCHIVE_FATAL;
            b += c; n -= c;
        }
        if (fin) {
            size_t k = LZ4F_compressEnd(g->ctx, out, sizeof out, 0);
            if (lz4f_err(k)) return ARCHIVE_FATAL;
            return filt_write(a, i + 1, out, k, 1);
        }
        return ARCHIVE_OK;
    }
    if (code == F_COMPRESS) return lzw_write(a, i, a->wst[i], b, n, fin);
    if (code == F_UU || code == F_B64) return uu_write(a, i, a->wst[i], b, n, fin);
    if (code == F_LZIP) return lzip_write(a, i, a->wst[i], b, n, fin);
    if (code == F_ZSTD) return zs_write(a, i, a->wst[i], b, n, fin);
    return filt_write(a, i + 1, b, n, fin);
}
static int wout(archive *a, const void *b, size_t n) { return n ? filt_write(a, 0, b, n, 0) : ARCHIVE_OK; }
static int wzeros(archive *a, size_t n) { static const u8 z[1024]; while (n) { size_t k = n > sizeof z ? sizeof z : n; if (wout(a, z, k)) return ARCHIVE_FATAL; n -= k; } return ARCHIVE_OK; }

archive *archive_write_new(void) { archive *a = a_new(K_WRITE); if (a) a->wfmt = FMT_PAXR; return a; }
static int set_fmt(archive *a, int f) { if (!a || a->kind != K_WRITE) return ARCHIVE_FATAL; a->wfmt = f; return ARCHIVE_OK; }
int archive_write_set_format_ustar(archive *a) { return set_fmt(a, FMT_USTAR); }
int archive_write_set_format_pax(archive *a) { return set_fmt(a, FMT_PAX); }
int archive_write_set_format_pax_restricted(archive *a) { return set_fmt(a, FMT_PAXR); }
int archive_write_set_format_gnutar(archive *a) { return set_fmt(a, FMT_GNUTAR); }
int archive_write_set_format_v7tar(archive *a) { return set_fmt(a, FMT_V7); }
int archive_write_set_format_zip(archive *a) { return set_fmt(a, FMT_ZIP); }
int archive_write_set_format_cpio(archive *a) { return set_fmt(a, FMT_CPIO_ODC); }
int archive_write_set_format_cpio_odc(archive *a) { return set_fmt(a, FMT_CPIO_ODC); }
int archive_write_set_format_cpio_newc(archive *a) { return set_fmt(a, FMT_CPIO_NEWC); }
int archive_write_set_format_ar_bsd(archive *a) { return set_fmt(a, FMT_AR_BSD); }
int archive_write_set_format_ar_svr4(archive *a) { return set_fmt(a, FMT_AR_GNU); }
int archive_write_set_format_raw(archive *a) { return set_fmt(a, FMT_RAW); }
static int no_wfmt(archive *a, const char *n) { a_err(a, E_NOTSUP, "formato %s não suportado no mOS", n); return ARCHIVE_FATAL; }
int archive_write_set_format_7zip(archive *a) { return no_wfmt(a, "7zip"); }
int archive_write_set_format_iso9660(archive *a) { return no_wfmt(a, "iso9660"); }
int archive_write_set_format_mtree(archive *a) { return no_wfmt(a, "mtree"); }
int archive_write_set_format_mtree_classic(archive *a) { return no_wfmt(a, "mtree"); }
int archive_write_set_format_shar(archive *a) { return no_wfmt(a, "shar"); }
int archive_write_set_format_shar_dump(archive *a) { return no_wfmt(a, "shar"); }
int archive_write_set_format_warc(archive *a) { return no_wfmt(a, "warc"); }
int archive_write_set_format_xar(archive *a) { return set_fmt(a, FMT_XAR); }
int archive_write_set_format_cpio_bin(archive *a) { return no_wfmt(a, "cpio binário"); }
int archive_write_set_format_cpio_pwb(archive *a) { return no_wfmt(a, "cpio PWB"); }
int archive_write_set_format(archive *a, int code) {
    switch (code) {
    case FMT_TAR: case FMT_PAXR: return set_fmt(a, FMT_PAXR);
    case FMT_USTAR: case FMT_PAX: case FMT_GNUTAR: case FMT_ZIP: case FMT_CPIO_NEWC: case FMT_CPIO_ODC: case FMT_RAW: case FMT_XAR: return set_fmt(a, code);
    case FMT_CPIO: return set_fmt(a, FMT_CPIO_ODC);
    }
    /* ar não está na tabela por código do libarchive (só por nome: "arbsd", "argnu") */
    a_err(a, E_INVAL, "No such format");
    return ARCHIVE_FATAL;
}
int archive_write_set_format_by_name(archive *a, const char *n) {
    if (!a || !n) return ARCHIVE_FATAL;
    static const struct { const char *n; int f; } T[] = {
        {"ustar", FMT_USTAR}, {"pax", FMT_PAX}, {"posix", FMT_PAX}, {"paxr", FMT_PAXR}, {"rpax", FMT_PAXR}, {"gnutar", FMT_GNUTAR},
        {"tar", FMT_PAXR}, {"v7tar", FMT_V7}, {"v7", FMT_V7}, {"zip", FMT_ZIP}, {"cpio", FMT_CPIO_ODC}, {"odc", FMT_CPIO_ODC},
        {"newc", FMT_CPIO_NEWC}, {"svr4", FMT_CPIO_NEWC}, {"ar", FMT_AR_GNU}, {"arbsd", FMT_AR_BSD}, {"argnu", FMT_AR_GNU},
        {"arsvr4", FMT_AR_GNU}, {"bsdtar", FMT_PAXR}, {"raw", FMT_RAW}, {"xar", FMT_XAR}};
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(n, T[i].n)) return set_fmt(a, T[i].f);
    a_err(a, E_INVAL, "No such format '%s'", n);
    return ARCHIVE_FATAL;
}
static int add_wfilter(archive *a, int code) {
    if (!a || a->kind != K_WRITE || a->nwf >= 6) return ARCHIVE_FATAL;
    void *st = 0;
    int ok = 1;
    if (code == F_NONE) return ARCHIVE_OK;
    if (code == F_GZIP) { wgz *g = calloc(1, sizeof *g); ok = g && cz_raw_begin(&g->z, 1); st = g; }
    else if (code == F_BZIP2) { wbz *g = calloc(1, sizeof *g); ok = g && !BZ2_bzCompressInit(&g->bz, 9, 0, 30); st = g; }
    else if (code == F_XZ) { wxz *g = calloc(1, sizeof *g); ok = g && !lzma_easy_encoder(&g->x, 6, 10); st = g; }
    else if (code == F_LZMA) {
        wxz *g = calloc(1, sizeof *g);
        u64 opt[32];
        memset(opt, 0, sizeof opt);
        ok = g && !lzma_lzma_preset(opt, 6) && !lzma_alone_encoder(&g->x, opt);
        st = g;
    } else if (code == F_LZ4) { wlz4 *g = calloc(1, sizeof *g); ok = g && !lz4f_err(LZ4F_createCompressionContext(&g->ctx, 100)); st = g; }
    else if (code == F_COMPRESS) { st = calloc(1, sizeof(lzw_wr)); ok = st != 0; }
    else if (code == F_UU || code == F_B64) { uu_wr *g = calloc(1, sizeof *g); ok = g != 0; if (g) g->b64 = code == F_B64; st = g; }
    else if (code == F_LZIP) { lz_wr *g = calloc(1, sizeof *g); ok = g && lzip_init(g); st = g; }
    else if (code == F_ZSTD) { zs_wr *g = calloc(1, sizeof *g); ok = g && zs_winit(g); if (!ok) { zs_wfree(g); } st = g; }
    else { a_err(a, E_NOTSUP, "filtro %s não suportado no mOS", filter_name(code)); return ARCHIVE_FATAL; }
    if (!ok) { free(st); a_err(a, E_NOMEM, "não foi possível iniciar o filtro"); return ARCHIVE_FATAL; }
    a->wfil[a->nwf] = code; a->wst[a->nwf] = st; a->nwf++;
    return ARCHIVE_OK;
}
int archive_write_add_filter(archive *a, int c) { return add_wfilter(a, c); }
int archive_write_add_filter_none(archive *a) { return a ? ARCHIVE_OK : ARCHIVE_FATAL; }
int archive_write_add_filter_gzip(archive *a) { return add_wfilter(a, F_GZIP); }
int archive_write_add_filter_bzip2(archive *a) { return add_wfilter(a, F_BZIP2); }
int archive_write_add_filter_xz(archive *a) { return add_wfilter(a, F_XZ); }
int archive_write_add_filter_lzma(archive *a) { return add_wfilter(a, F_LZMA); }
int archive_write_add_filter_lz4(archive *a) { return add_wfilter(a, F_LZ4); }
int archive_write_add_filter_zstd(archive *a) { return add_wfilter(a, F_ZSTD); }
int archive_write_add_filter_compress(archive *a) { return add_wfilter(a, F_COMPRESS); }
int archive_write_add_filter_lzip(archive *a) { return add_wfilter(a, F_LZIP); }
int archive_write_add_filter_lrzip(archive *a) { return add_wfilter(a, F_LRZIP); }
int archive_write_add_filter_lzop(archive *a) { return add_wfilter(a, F_LZOP); }
int archive_write_add_filter_grzip(archive *a) { return add_wfilter(a, F_GRZIP); }
int archive_write_add_filter_uuencode(archive *a) { return add_wfilter(a, F_UU); }
int archive_write_add_filter_b64encode(archive *a) { return add_wfilter(a, F_B64); }
int archive_write_add_filter_program(archive *a, const char *c) { (void)c; a_err(a, E_NOTSUP, "filtro por programa externo não suportado no mOS"); return ARCHIVE_FATAL; }
int archive_write_add_filter_by_name(archive *a, const char *n) {
    static const struct { const char *n; int c; } T[] = {{"none", F_NONE}, {"gzip", F_GZIP}, {"bzip2", F_BZIP2}, {"xz", F_XZ},
                                                         {"lzma", F_LZMA}, {"lz4", F_LZ4}, {"zstd", F_ZSTD}, {"compress", F_COMPRESS},
                                                         {"lzip", F_LZIP}, {"lrzip", F_LRZIP}, {"lzop", F_LZOP}, {"grzip", F_GRZIP},
                                                         {"uuencode", F_UU}, {"b64encode", F_B64}};
    for (unsigned i = 0; n && i < sizeof T / sizeof T[0]; i++) if (!strcmp(n, T[i].n)) return add_wfilter(a, T[i].c);
    a_err(a, E_INVAL, "No such filter '%s'", n ? n : "");
    return ARCHIVE_FATAL;
}
int archive_write_set_compression_none(archive *a) { return a ? ARCHIVE_OK : ARCHIVE_FATAL; }
int archive_write_set_compression_gzip(archive *a) { return add_wfilter(a, F_GZIP); }
int archive_write_set_compression_bzip2(archive *a) { return add_wfilter(a, F_BZIP2); }
int archive_write_set_compression_xz(archive *a) { return add_wfilter(a, F_XZ); }
int archive_write_set_compression_lzma(archive *a) { return add_wfilter(a, F_LZMA); }
int archive_write_set_compression_compress(archive *a) { return add_wfilter(a, F_COMPRESS); }
int archive_write_set_compression_lzip(archive *a) { return add_wfilter(a, F_LZIP); }
int archive_write_set_compression_program(archive *a, const char *c) { return archive_write_add_filter_program(a, c); }
int archive_write_set_format_filter_by_ext(archive *a, const char *fn) {
    if (!a || !fn) return ARCHIVE_FATAL;
    size_t n = strlen(fn);
    static const struct { const char *ext; int fmt, f; } T[] = {
        {".tar.gz", FMT_PAXR, F_GZIP}, {".tgz", FMT_PAXR, F_GZIP}, {".tar.bz2", FMT_PAXR, F_BZIP2}, {".tbz2", FMT_PAXR, F_BZIP2},
        {".tar.xz", FMT_PAXR, F_XZ}, {".txz", FMT_PAXR, F_XZ}, {".tar.lzma", FMT_PAXR, F_LZMA}, {".tar.lz4", FMT_PAXR, F_LZ4},
        {".tar.zst", FMT_PAXR, F_ZSTD}, {".tzst", FMT_PAXR, F_ZSTD}, {".tar.Z", FMT_PAXR, F_COMPRESS}, {".taz", FMT_PAXR, F_COMPRESS}, {".tar.lz", FMT_PAXR, F_LZIP},
        {".tar", FMT_PAXR, F_NONE}, {".zip", FMT_ZIP, F_NONE}, {".jar", FMT_ZIP, F_NONE}, {".cpio", FMT_CPIO_ODC, F_NONE},
        {".a", FMT_AR_GNU, F_NONE}, {".ar", FMT_AR_GNU, F_NONE}};
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) {
        size_t l = strlen(T[i].ext);
        if (n >= l && !strcmp(fn + n - l, T[i].ext)) { set_fmt(a, T[i].fmt); return T[i].f ? add_wfilter(a, T[i].f) : ARCHIVE_OK; }
    }
    a_err(a, E_INVAL, "No such format '%s'", fn);
    return ARCHIVE_FATAL;
}
int archive_write_set_format_filter_by_ext_def(archive *a, const char *fn, const char *def) {
    if (archive_write_set_format_filter_by_ext(a, fn) == ARCHIVE_OK) return ARCHIVE_OK;
    archive_clear_error(a);
    return archive_write_set_format_filter_by_ext(a, def);
}
int archive_write_zip_set_compression_deflate(archive *a) { if (!a || a->wfmt != FMT_ZIP) return ARCHIVE_FATAL; a->zip_store = 0; return ARCHIVE_OK; }
int archive_write_zip_set_compression_store(archive *a) { if (!a || a->wfmt != FMT_ZIP) return ARCHIVE_FATAL; a->zip_store = 1; return ARCHIVE_OK; }
int archive_write_set_bytes_per_block(archive *a, int n) { if (!a) return ARCHIVE_FATAL; a->bpb = n; return ARCHIVE_OK; }
int archive_write_get_bytes_per_block(archive *a) { return a ? a->bpb : -1; }
int archive_write_set_bytes_in_last_block(archive *a, int n) { if (!a) return ARCHIVE_FATAL; a->bilb = n; return ARCHIVE_OK; }
int archive_write_get_bytes_in_last_block(archive *a) { return a ? a->bilb : -1; }
int archive_write_set_skip_file(archive *a, i64 dev, i64 ino) { if (!a) return ARCHIVE_FATAL; a->skip_dev = dev; a->skip_ino = ino; a->has_skip = 1; return ARCHIVE_OK; }
int archive_write_set_passphrase(archive *a, const char *p) { if (!a) return ARCHIVE_FATAL; free(a->pass); a->pass = p ? strdup(p) : 0; return ARCHIVE_OK; }
int archive_write_set_passphrase_callback(archive *a, void *ud, pass_cb_t cb) { (void)ud; (void)cb; return a ? ARCHIVE_OK : ARCHIVE_FATAL; }
int archive_write_fail(archive *a) { if (a) a->state = ST_FATAL; return a ? a->state : ARCHIVE_FATAL; }

/* opções "módulo:chave=valor,..." */
static int set_opts(archive *a, const char *m, const char *o, const char *v) {
    if (!a) return ARCHIVE_FATAL;
    if (!o) return ARCHIVE_OK;
    (void)m;
    if (!strcmp(o, "compression")) {
        if (v && !strcmp(v, "store")) { a->zip_store = 1; return ARCHIVE_OK; }
        if (v && !strcmp(v, "deflate")) { a->zip_store = 0; return ARCHIVE_OK; }
        a_err(a, E_INVAL, "compressão '%s' não suportada", v ? v : "");
        return ARCHIVE_FAILED;
    }
    if (!strcmp(o, "compression-level")) { a->compression_level = v ? (int)strtol(v, 0, 10) : -1; return ARCHIVE_OK; }
    if (!strcmp(o, "hdrcharset") || !strcmp(o, "mac-ext") || !strcmp(o, "read_concatenated_archives") || !strcmp(o, "zip64") ||
        !strcmp(o, "xattrheader") || !strcmp(o, "timestamp") || !strcmp(o, "threads") || !strcmp(o, "experimental") ||
        !strcmp(o, "ignorecrc32") || !strcmp(o, "checksum") || !strcmp(o, "lz4:block-size"))
        return ARCHIVE_OK;
    if (!strcmp(o, "encryption")) { a_err(a, E_NOTSUP, "criptografia não suportada no mOS"); return ARCHIVE_FAILED; }
    a_err(a, -1, "Undefined option: `%s%s%s'", m ? m : "", m ? ":" : "", o);
    return ARCHIVE_FAILED;
}
static int parse_opts(archive *a, const char *s) {
    if (!s) return ARCHIVE_OK;
    int ret = ARCHIVE_OK;
    char *c = strdup(s), *p = c;
    while (p && *p) {
        char *q = strchr(p, ',');
        if (q) *q = 0;
        char *mod = 0, *k = p, *v = 0;
        char *col = strchr(p, ':');
        char *eq = strchr(p, '=');
        if (col && (!eq || col < eq)) { *col = 0; mod = p; k = col + 1; }
        if (eq) { *eq = 0; v = eq + 1; }
        else if (*k == '!') { k++; v = 0; }
        else v = "1";
        int r = set_opts(a, mod, k, v);
        if (r < ret) ret = r;
        p = q ? q + 1 : 0;
    }
    free(c);
    return ret;
}
int archive_read_set_options(archive *a, const char *s) { return parse_opts(a, s); }
int archive_write_set_options(archive *a, const char *s) { return parse_opts(a, s); }
int archive_write_set_format_option(archive *a, const char *m, const char *o, const char *v) { return set_opts(a, m, o, v); }
int archive_write_set_filter_option(archive *a, const char *m, const char *o, const char *v) { return set_opts(a, m, o, v); }
int archive_write_set_option(archive *a, const char *m, const char *o, const char *v) { return set_opts(a, m, o, v); }

/* abrir */
static int wopen_common(archive *a) {
    if (a->wfmt == FMT_ZIP) { a->wzt = &a->wz; a->woff = 0; }
    a->state = ST_HEADER;
    return ARCHIVE_OK;
}
int archive_write_open_fd(archive *a, int fd) {
    if (!a || fd < 0) return ARCHIVE_FATAL;
    a->sink = 1; a->wfd = fd;
    if (a->bilb < 0) {
        u8 st[144];
        int dev = !fstat(fd, st) && ((ST_MODE(st) & AE_IFMT) == AE_IFCHR || (ST_MODE(st) & AE_IFMT) == AE_IFBLK);
        a->bilb = (dev || fd == 1) ? 0 : 1;
        if (!fstat(fd, st) && (ST_MODE(st) & AE_IFMT) == AE_IFREG) archive_write_set_skip_file(a, (u32)ST_DEV(st), (i64)ST_INO(st));
    }
    return wopen_common(a);
}
int archive_write_open_filename(archive *a, const char *path) {
    if (!a) return ARCHIVE_FATAL;
    if (!path || !*path) return archive_write_open_fd(a, 1);
    int fd = open(path, O_WRONLY_ | O_CREAT_ | O_TRUNC_, 0666);
    if (fd < 0) { a_err(a, cx_errno, "Failed to open '%s'", path); return ARCHIVE_FATAL; }
    a->wown = 1;
    return archive_write_open_fd(a, fd);
}
int archive_write_open_file(archive *a, const char *p) { return archive_write_open_filename(a, p); }
int archive_write_open_filename_w(archive *a, const la_wchar *w) { char *s = w_to_u8(w); int r = archive_write_open_filename(a, s); free(s); return r; }
int archive_write_open_memory(archive *a, void *buf, size_t size, size_t *used) {
    if (!a || !buf) return ARCHIVE_FATAL;
    a->sink = 3; a->mbuf = buf; a->msize = size; a->mused = used;
    if (used) *used = 0;
    if (a->bilb < 0) a->bilb = 1;
    return wopen_common(a);
}
int archive_write_open2(archive *a, void *ud, oc_cb_t o, write_cb_t w, oc_cb_t c, oc_cb_t f) {
    if (!a || !w) return ARCHIVE_FATAL;
    a->sink = 2; a->wud = ud; a->wcb = w; a->wclose_cb = c; a->wfree_cb = f; a->wopen_cb = o;
    if (o && o(a, ud)) { a->state = ST_FATAL; return ARCHIVE_FATAL; }
    return wopen_common(a);
}
int archive_write_open(archive *a, void *ud, oc_cb_t o, write_cb_t w, oc_cb_t c) { return archive_write_open2(a, ud, o, w, c, 0); }
int archive_write_open_FILE(archive *a, void *f) {
    if (!a || !f) return ARCHIVE_FATAL;
    a->sink = 4; a->wfile = f;
    if (a->bilb < 0) a->bilb = 1;
    return wopen_common(a);
}

/* ---------------------------------------------------------------- escrita: tar */
/* números como o libarchive: ustar/pax "000644 \0" (6 dígitos, espaço, NUL) e "00000000004 " (11 dígitos, espaço);
 * se não cabe, o campo inteiro em dígitos; gnutar "0000644\0" (largura - 1 dígitos e NUL) e base 256 quando não cabe */
static void odig(u8 *f, int n, u64 v) { for (int i = n - 1; i >= 0; i--) { f[i] = (u8)('0' + (v & 7)); v >>= 3; } }
static int fits_digits(u64 v, int n) { return n >= 21 || v < ((u64)1 << (3 * n)); }
static void num_field(u8 *f, int w, i64 v, int gnu) {
    if (gnu) {
        if (v >= 0 && fits_digits((u64)v, w - 1)) { odig(f, w - 1, (u64)v); f[w - 1] = 0; return; }
        u64 x = (u64)v;
        for (int i = w - 1; i >= 1; i--) { f[i] = (u8)x; x >>= 8; }
        f[0] = 0x80;
        return;
    }
    int sh = w == 8 ? 6 : 11;
    if (v < 0) v = 0;
    if (fits_digits((u64)v, sh)) { odig(f, sh, (u64)v); if (w == 8) { f[6] = ' '; f[7] = 0; } else f[11] = ' '; return; }
    if (fits_digits((u64)v, w)) { odig(f, w, (u64)v); return; }
    odig(f, w, ~(u64)0);                            /* não cabe: o máximo (o pax guarda o valor no cabeçalho x) */
}
static int tar_block(archive *a, const char *name, i64 size, u32 mode, char type, const char *link, archive_entry *e, int fmt) {
    u8 h[512];
    memset(h, 0, 512);
    size_t nl = strlen(name);
    int gnu = fmt == FMT_GNUTAR, v7 = fmt == FMT_V7;
    if (nl <= 100) memcpy(h, name, nl);
    else if (!gnu && !v7) {                         /* ustar: prefixo de até 155 + nome de até 100 */
        const char *cut = 0;
        for (const char *p = name + nl - 1; p > name; p--)
            if (*p == '/' && (size_t)(p - name) <= 155 && strlen(p + 1) <= 100 && p[1]) { cut = p; }
        if (cut) { memcpy(h + 345, name, (size_t)(cut - name)); memcpy(h, cut + 1, strlen(cut + 1)); }
        else memcpy(h, name, 100);
    } else memcpy(h, name, 100);
    num_field(h + 100, 8, mode & 07777, gnu);
    num_field(h + 108, 8, e ? e->uid : 0, gnu);
    num_field(h + 116, 8, e ? e->gid : 0, gnu);
    num_field(h + 124, 12, size, gnu);
    num_field(h + 136, 12, e ? e->mt : 0, gnu);
    h[156] = (u8)type;
    if (link) { size_t ll = strlen(link); memcpy(h + 157, link, ll > 100 ? 100 : ll); }
    if (!v7) {
        if (gnu) memcpy(h + 257, "ustar  ", 8);
        else { memcpy(h + 257, "ustar", 6); h[263] = '0'; h[264] = '0'; }
        if (e && e->uname.s) { size_t k = strlen(e->uname.s); memcpy(h + 265, e->uname.s, k > 31 ? 31 : k); }
        if (e && e->gname.s) { size_t k = strlen(e->gname.s); memcpy(h + 297, e->gname.s, k > 31 ? 31 : k); }
        if (e && (type == '3' || type == '4')) { num_field(h + 329, 8, (i64)(e->rdev >> 24), gnu); num_field(h + 337, 8, (i64)(e->rdev & 0xffffff), gnu); }
        else if (!gnu) { num_field(h + 329, 8, 0, 0); num_field(h + 337, 8, 0, 0); }
    }
    memset(h + 148, ' ', 8);
    u32 sum = 0;
    for (int i = 0; i < 512; i++) sum += h[i];
    odig(h + 148, 6, sum);
    h[154] = 0; h[155] = ' ';
    return wout(a, h, 512);
}
static void pax_rec(sbuf *b, const char *k, const char *v, size_t vl) {
    size_t body = strlen(k) + vl + 3, len = body + 1;
    for (;;) { char d[24]; int n = snprintf(d, sizeof d, "%zu", len); if ((size_t)n + body == len) break; len = (size_t)n + body; }
    sb_fmt(b, "%zu %s=", len, k);
    sb_add(b, v, vl);
    sb_add(b, "\n", 1);
}
static void pax_time_rec(sbuf *b, const char *k, i64 s, long ns) {
    char t[64];
    if (ns) {
        int n = snprintf(t, sizeof t, "%lld.%09ld", (long long)s, ns);
        while (n > 0 && t[n - 1] == '0') t[--n] = 0;
    } else snprintf(t, sizeof t, "%lld", (long long)s);
    pax_rec(b, k, t, strlen(t));
}
static int tar_pad(archive *a, i64 n) { i64 r = n % 512; return r ? wzeros(a, (size_t)(512 - r)) : ARCHIVE_OK; }
static int write_tar_header(archive *a, archive_entry *e) {
    u32 t = e->mode & AE_IFMT;
    if (!t && !e->hardlink.s) t = AE_IFREG;
    char type;
    const char *link = 0;
    if (e->hardlink.s) { type = '1'; link = e->hardlink.s; }
    else switch (t) {
        case AE_IFDIR: type = '5'; break;
        case AE_IFLNK: type = '2'; link = e->symlink.s ? e->symlink.s : ""; break;
        case AE_IFCHR: type = '3'; break;
        case AE_IFBLK: type = '4'; break;
        case AE_IFIFO: type = '6'; break;
        case AE_IFSOCK: a_err(a, E_FTYPE, "tar format cannot archive socket"); return ARCHIVE_FAILED;
        default: type = '0';
    }
    i64 size = (type == '0' || (type == '1' && a->wfmt == FMT_PAX)) ? e->size : 0;
    char *path = e->path.s;
    char *dpath = 0;
    if (type == '5') {                              /* pasta termina em '/' */
        size_t l = strlen(path);
        if (l && path[l - 1] != '/') { dpath = malloc(l + 2); if (dpath) { memcpy(dpath, path, l); dpath[l] = '/'; dpath[l + 1] = 0; path = dpath; } }
    }
    int fmt = a->wfmt;
    int r = ARCHIVE_OK;
    if (fmt == FMT_V7 && strlen(path) > 99) { a_err(a, E_INVAL, "Pathname too long"); free(dpath); return ARCHIVE_FAILED; }
    if (fmt == FMT_GNUTAR) {
        if (strlen(path) > 100) {
            size_t l = strlen(path) + 1;
            if (tar_block(a, "././@LongLink", (i64)l, 0644, 'L', 0, 0, fmt) || wout(a, path, l) || tar_pad(a, (i64)l)) r = ARCHIVE_FATAL;
        }
        if (!r && link && strlen(link) > 100) {
            size_t l = strlen(link) + 1;
            if (tar_block(a, "././@LongLink", (i64)l, 0644, 'K', 0, 0, fmt) || wout(a, link, l) || tar_pad(a, (i64)l)) r = ARCHIVE_FATAL;
        }
    } else if (fmt == FMT_USTAR) {
        size_t nl = strlen(path);
        int ok = nl <= 100;
        if (!ok) for (const char *p = path + nl - 1; p > path; p--) if (*p == '/' && (size_t)(p - path) <= 155 && strlen(p + 1) <= 100 && p[1]) ok = 1;
        if (!ok) { a_err(a, E_INVAL, "Pathname too long"); free(dpath); return ARCHIVE_FAILED; }
        if (link && strlen(link) > 100) { a_err(a, E_INVAL, "Link contents too long"); free(dpath); return ARCHIVE_FAILED; }
        if (size > 077777777777LL) { a_err(a, E_INVAL, "File size out of range"); free(dpath); return ARCHIVE_FAILED; }
    } else if (fmt == FMT_PAX || fmt == FMT_PAXR) {
        sbuf b = {0};
        size_t nl = strlen(path);
        int path_ok = nl <= 100;
        if (!path_ok) for (const char *p = path + nl - 1; p > path; p--) if (*p == '/' && (size_t)(p - path) <= 155 && strlen(p + 1) <= 100 && p[1]) path_ok = 1;
        if (!path_ok || !is_ascii(path)) pax_rec(&b, "path", path, nl);
        if (link && (strlen(link) > 100 || !is_ascii(link))) pax_rec(&b, "linkpath", link, strlen(link));
        char num[32];
        if (size > 077777777777LL) { snprintf(num, sizeof num, "%lld", (long long)size); pax_rec(&b, "size", num, strlen(num)); }
        if (e->uid > 07777777 || e->uid < 0) { snprintf(num, sizeof num, "%lld", (long long)e->uid); pax_rec(&b, "uid", num, strlen(num)); }
        if (e->gid > 07777777 || e->gid < 0) { snprintf(num, sizeof num, "%lld", (long long)e->gid); pax_rec(&b, "gid", num, strlen(num)); }
        if (e->uname.s && (strlen(e->uname.s) > 31 || !is_ascii(e->uname.s))) pax_rec(&b, "uname", e->uname.s, strlen(e->uname.s));
        if (e->gname.s && (strlen(e->gname.s) > 31 || !is_ascii(e->gname.s))) pax_rec(&b, "gname", e->gname.s, strlen(e->gname.s));
        if (e->mt < 0 || e->mt > 077777777777LL || (fmt == FMT_PAX && e->mtn)) pax_time_rec(&b, "mtime", e->mt, e->mtn);
        if (fmt == FMT_PAX) {
            if (e->set & S_ATIME) pax_time_rec(&b, "atime", e->at, e->atn);
            if (e->set & S_CTIME) pax_time_rec(&b, "ctime", e->ct, e->ctn);
            if (e->set & S_BTIME) pax_time_rec(&b, "LIBARCHIVE.creationtime", e->bt, e->btn);
        }
        const char *ff = archive_entry_fflags_text(e);
        if (ff && *ff) pax_rec(&b, "SCHILY.fflags", ff, strlen(ff));
        for (xat *x = e->xa; x; x = x->next) {
            sbuf k = {0}, v = {0};
            sb_str(&k, "LIBARCHIVE.xattr.");
            for (const char *c = x->name; *c; c++) {
                if ((u8)*c < 0x20 || *c == '=' || *c == '%' || (u8)*c >= 0x7f) sb_fmt(&k, "%%%02X", (u8)*c);
                else sb_add(&k, c, 1);
            }
            b64_enc(&v, x->val, x->size);
            pax_rec(&b, k.s, v.s ? v.s : "", v.n);
            free(k.s); free(v.s);
            sbuf k2 = {0};
            sb_str(&k2, "SCHILY.xattr."); sb_str(&k2, x->name);
            pax_rec(&b, k2.s, x->val, x->size);
            free(k2.s);
        }
        if (e->acl) {
            int ty = archive_entry_acl_types(e);
            if (ty & ACL_NFS4) { char *s = archive_entry_acl_to_text(e, 0, ACL_NFS4 | 0x8 | 0x1); if (s) pax_rec(&b, "SCHILY.acl.ace", s, strlen(s)); free(s); }
            else {
                char *s = archive_entry_acl_to_text(e, 0, ACL_ACCESS | 0x8 | 0x1);
                if (s) pax_rec(&b, "SCHILY.acl.access", s, strlen(s));
                free(s);
                s = archive_entry_acl_to_text(e, 0, ACL_DEFAULT | 0x8 | 0x1);
                if (s) pax_rec(&b, "SCHILY.acl.default", s, strlen(s));
                free(s);
            }
        }
        if ((type == '3' || type == '4') && ((e->rdev >> 24) > 07777777 || (e->rdev & 0xffffff) > 07777777)) {
            snprintf(num, sizeof num, "%llu", (unsigned long long)(e->rdev >> 24)); pax_rec(&b, "SCHILY.devmajor", num, strlen(num));
            snprintf(num, sizeof num, "%llu", (unsigned long long)(e->rdev & 0xffffff)); pax_rec(&b, "SCHILY.devminor", num, strlen(num));
        }
        if (b.n) {
            /* nome do cabeçalho x: "<pasta>/PaxHeader/<nome>" como o libarchive */
            char xn[101];
            const char *base = strrchr(path, '/');
            const char *bn = base && base[1] ? base + 1 : path;
            size_t dl = base && base[1] ? (size_t)(base - path) : 0;
            if (dl > 40) dl = 40;
            snprintf(xn, sizeof xn, "%.*s%sPaxHeader/%.50s", (int)dl, path, dl ? "/" : "", bn);
            archive_entry *xe = archive_entry_new();
            if (xe) { xe->mt = e->mt; xe->uid = e->uid; xe->gid = e->gid; }
            int bad = tar_block(a, xn, (i64)b.n, 0644, 'x', 0, xe, fmt) || wout(a, b.s, b.n) || tar_pad(a, (i64)b.n);
            archive_entry_free(xe);
            free(b.s);
            if (bad) { free(dpath); return ARCHIVE_FATAL; }
        }
    }
    if (!r && tar_block(a, path, size, e->mode ? e->mode : 0644, type, link, e, fmt)) r = ARCHIVE_FATAL;
    free(dpath);
    a->wleft = size;
    a->wpad = size;
    return r;
}

/* ---------------------------------------------------------------- escrita: cpio */
static int write_cpio_header(archive *a, archive_entry *e) {
    u32 t = e->mode & AE_IFMT;
    if (!t) t = AE_IFREG;
    const char *path = e->path.s;
    size_t nl = strlen(path) + 1;
    i64 size = t == AE_IFREG ? e->size : 0;
    const char *lnk = t == AE_IFLNK ? (e->symlink.s ? e->symlink.s : "") : 0;
    if (lnk) size = (i64)strlen(lnk);
    i64 ino = e->ino ? e->ino : ++a->cpio_ino;
    u32 mode = (e->mode & 07777) | t;
    char h[128];
    if (a->wfmt == FMT_CPIO_NEWC) {
        if (size > 0xffffffffLL) { a_err(a, E_INVAL, "File is too large for newc format"); return ARCHIVE_FAILED; }
        snprintf(h, sizeof h, "070701%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X", (u32)ino, mode, (u32)e->uid, (u32)e->gid,
                 e->nlink ? e->nlink : (t == AE_IFDIR ? 2u : 1u), (u32)e->mt, (u32)size, (u32)(e->dev >> 24), (u32)(e->dev & 0xffffff),
                 (u32)(e->rdev >> 24), (u32)(e->rdev & 0xffffff), (u32)nl, 0u);
        if (wout(a, h, 110) || wout(a, path, nl) || wzeros(a, (4 - (110 + nl) % 4) % 4)) return ARCHIVE_FATAL;
        a->wpad = (4 - size % 4) % 4;
    } else {
        if (size > 077777777777LL) { a_err(a, E_INVAL, "File is too large for cpio format"); return ARCHIVE_FAILED; }
        snprintf(h, sizeof h, "070707%06o%06o%06o%06o%06o%06o%06o%011llo%06o%011llo", (u32)(e->dev & 0777777), (u32)(ino & 0777777),
                 mode & 0777777, (u32)(e->uid & 0777777), (u32)(e->gid & 0777777), e->nlink ? e->nlink : 1u, (u32)(e->rdev & 0777777),
                 (unsigned long long)e->mt, (u32)nl, (unsigned long long)size);
        if (wout(a, h, 76) || wout(a, path, nl)) return ARCHIVE_FATAL;
        a->wpad = 0;
    }
    if (lnk) { if (wout(a, lnk, (size_t)size)) return ARCHIVE_FATAL; a->wleft = 0; size = 0; if (a->wfmt == FMT_CPIO_NEWC) wzeros(a, (size_t)a->wpad); a->wpad = 0; }
    else a->wleft = size;
    a->wtype = 1;
    return ARCHIVE_OK;
}
/* ---------------------------------------------------------------- escrita: ar */
static int write_ar_header(archive *a, archive_entry *e) {
    char h[61];
    if (!a->ar_global) { if (wout(a, "!<arch>\n", 8)) return ARCHIVE_FATAL; a->ar_global = 1; }
    const char *p = e->path.s, *base = strrchr(p, '/');
    if (base) p = base + 1;
    size_t nl = strlen(p);
    if (!nl) { a_err(a, E_INVAL, "Invalid filename"); return ARCHIVE_FAILED; }
    i64 size = e->size;
    char nm[17];
    int bsd_long = 0;
    if (a->wfmt == FMT_AR_BSD && (nl > 16 || strchr(p, ' '))) { snprintf(nm, sizeof nm, "#1/%zu", nl); bsd_long = 1; size += (i64)nl; }
    else if (a->wfmt == FMT_AR_GNU) { if (nl > 15) { a_err(a, E_INVAL, "Filename too long for ar SVR4 (sem tabela //)"); return ARCHIVE_FAILED; } snprintf(nm, sizeof nm, "%s/", p); }
    else snprintf(nm, sizeof nm, "%s", p);
    snprintf(h, sizeof h, "%-16s%-12lld%-6lld%-6lld%-8o%-10lld`\n", nm, (long long)e->mt, (long long)(e->uid % 1000000),
             (long long)(e->gid % 1000000), (unsigned)(e->mode & 0777777), (long long)size);
    if (wout(a, h, 60)) return ARCHIVE_FATAL;
    if (bsd_long && wout(a, p, nl)) return ARCHIVE_FATAL;
    a->wleft = e->size;
    a->wpad = size & 1;
    a->wtype = 2;
    return ARCHIVE_OK;
}

/* ---------------------------------------------------------------- escrita: zip */
static void put16(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static void put32(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }
static void put64(u8 *p, u64 v) { put32(p, (u32)v); put32(p + 4, (u32)(v >> 32)); }
static void dos_from(i64 t, u32 *dt, u32 *dd) {
    i64 days = t / 86400, rem = t % 86400;
    if (rem < 0) { rem += 86400; days--; }
    /* civil_from_days */
    i64 z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
    u32 doe = (u32)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    i64 y = (i64)yoe + era * 400;
    u32 doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    y += m <= 2;
    if (y < 1980) { *dt = 0; *dd = (1 << 5) | 1; return; }
    *dt = (u32)(rem / 3600) << 11 | (u32)(rem / 60 % 60) << 5 | (u32)(rem % 60) / 2;
    *dd = (u32)(y - 1980) << 9 | m << 5 | d;
}
static int zip_finish_entry(archive *a) {
    archive_entry *e = a->went;
    if (!e) return ARCHIVE_OK;
    a->went = 0;
    u32 t = e->mode & AE_IFMT;
    if (!t) t = AE_IFREG;
    const u8 *data = a->zbuf;
    size_t un = a->zbufn;
    u8 *lnk = 0;
    if (t == AE_IFLNK) { const char *s = e->symlink.s ? e->symlink.s : ""; un = strlen(s); lnk = (u8 *)strdup(s); data = lnk; }
    u32 crc = (u32)crc32(0, data ? data : (const u8 *)"", (unsigned)un);
    int method = 0;
    u8 *comp = 0;
    size_t cn = un;
    if (t == AE_IFREG && un && !a->zip_store) {
        size_t cap = un + un / 1000 + 64;
        comp = malloc(cap);
        size_t k = comp ? cz_raw_buffer(comp, cap, data, un, 1) : 0;
        if (k && k < un) { method = 8; cn = k; } else { free(comp); comp = 0; }
    }
    const char *name = e->path.s;
    char *dn = 0;
    if (t == AE_IFDIR) { size_t l = strlen(name); if (l && name[l - 1] != '/') { dn = malloc(l + 2); if (dn) { memcpy(dn, name, l); dn[l] = '/'; dn[l + 1] = 0; name = dn; } } }
    size_t nl = strlen(name);
    int z64 = un >= 0xffffffffu || cn >= 0xffffffffu;
    u32 dt, dd;
    dos_from(e->mt, &dt, &dd);
    /* extras: UT (mtime), ux (uid/gid), zip64 */
    u8 ex[64];
    size_t xl = 0;
    put16(ex, 0x5455); put16(ex + 2, 5); ex[4] = 1; put32(ex + 5, (u32)e->mt); xl = 9;
    put16(ex + xl, 0x7875); put16(ex + xl + 2, 11); ex[xl + 4] = 1; ex[xl + 5] = 4; put32(ex + xl + 6, (u32)e->uid); ex[xl + 10] = 4;
    put32(ex + xl + 11, (u32)e->gid); xl += 15;
    if (z64) { put16(ex + xl, 1); put16(ex + xl + 2, 16); put64(ex + xl + 4, un); put64(ex + xl + 12, cn); xl += 20; }
    u8 lh[30];
    put32(lh, 0x04034b50); put16(lh + 4, z64 ? 45 : 20); put16(lh + 6, is_ascii(name) ? 0 : 0x800); put16(lh + 8, (u32)method);
    put16(lh + 10, dt); put16(lh + 12, dd); put32(lh + 14, crc); put32(lh + 18, z64 ? 0xffffffffu : (u32)cn);
    put32(lh + 22, z64 ? 0xffffffffu : (u32)un); put16(lh + 26, (u32)nl); put16(lh + 28, (u32)xl);
    zcd *z = calloc(1, sizeof *z);
    int r = ARCHIVE_OK;
    if (!z) r = ARCHIVE_FATAL;
    else {
        z->name = strdup(name); z->crc = crc; z->csize = cn; z->usize = un; z->off = a->woff; z->method = method;
        z->mode = (e->mode & 07777) | t; z->mtime = e->mt; z->flags = is_ascii(name) ? 0 : 0x800;
        z->ext = (u32)z->mode << 16 | (t == AE_IFDIR ? 0x10 : 0);
        z->extra = malloc(xl); if (z->extra) { memcpy(z->extra, ex, xl); z->nextra = (u16)xl; }
        *a->wzt = z; a->wzt = &z->next;
        if (wout(a, lh, 30) || wout(a, name, nl) || wout(a, ex, xl) || wout(a, comp ? comp : data, cn)) r = ARCHIVE_FATAL;
        a->woff += 30 + nl + xl + cn;
    }
    free(comp); free(lnk); free(dn);
    free(a->zbuf); a->zbuf = 0; a->zbufn = a->zbufcap = 0;
    archive_entry_free(e);
    return r;
}
static int zip_close(archive *a) {
    u64 cdoff = a->woff, cdsize = 0, cnt = 0;
    for (zcd *z = a->wz; z; z = z->next) {
        u8 ch[46];
        size_t nl = strlen(z->name);
        int z64 = z->usize >= 0xffffffffu || z->csize >= 0xffffffffu || z->off >= 0xffffffffu;
        u8 ex[96];
        size_t xl = 0;
        /* UT do central só tem a mtime; ux igual ao local */
        put16(ex, 0x5455); put16(ex + 2, 5); ex[4] = 1; put32(ex + 5, (u32)z->mtime); xl = 9;
        if (z->nextra >= 24) { memcpy(ex + xl, z->extra + 9, 15); xl += 15; }
        if (z64) { put16(ex + xl, 1); put16(ex + xl + 2, 24); put64(ex + xl + 4, z->usize); put64(ex + xl + 12, z->csize); put64(ex + xl + 20, z->off); xl += 28; }
        u32 dt, dd;
        dos_from(z->mtime, &dt, &dd);
        put32(ch, 0x02014b50); put16(ch + 4, 3u << 8 | (z64 ? 45 : 20)); put16(ch + 6, z64 ? 45 : 20); put16(ch + 8, (u32)z->flags);
        put16(ch + 10, (u32)z->method); put16(ch + 12, dt); put16(ch + 14, dd); put32(ch + 16, z->crc);
        put32(ch + 20, z64 ? 0xffffffffu : (u32)z->csize); put32(ch + 24, z64 ? 0xffffffffu : (u32)z->usize); put16(ch + 28, (u32)nl);
        put16(ch + 30, (u32)xl); put16(ch + 32, 0); put16(ch + 34, 0); put16(ch + 36, 0); put32(ch + 38, z->ext);
        put32(ch + 42, z64 ? 0xffffffffu : (u32)z->off);
        if (wout(a, ch, 46) || wout(a, z->name, nl) || wout(a, ex, xl)) return ARCHIVE_FATAL;
        cdsize += 46 + nl + xl; cnt++;
    }
    int z64 = cnt >= 0xffff || cdoff >= 0xffffffffu || cdsize >= 0xffffffffu;
    if (z64) {
        u8 r[56], l[20];
        put32(r, 0x06064b50); put64(r + 4, 44); put16(r + 12, 3u << 8 | 45); put16(r + 14, 45); put32(r + 16, 0); put32(r + 20, 0);
        put64(r + 24, cnt); put64(r + 32, cnt); put64(r + 40, cdsize); put64(r + 48, cdoff);
        put32(l, 0x07064b50); put32(l + 4, 0); put64(l + 8, cdoff + cdsize); put32(l + 16, 1);
        if (wout(a, r, 56) || wout(a, l, 20)) return ARCHIVE_FATAL;
    }
    u8 eo[22];
    put32(eo, 0x06054b50); put16(eo + 4, 0); put16(eo + 6, 0); put16(eo + 8, cnt >= 0xffff ? 0xffff : (u32)cnt);
    put16(eo + 10, cnt >= 0xffff ? 0xffff : (u32)cnt); put32(eo + 12, cdsize >= 0xffffffffu ? 0xffffffffu : (u32)cdsize);
    put32(eo + 16, cdoff >= 0xffffffffu ? 0xffffffffu : (u32)cdoff); put16(eo + 20, 0);
    return wout(a, eo, 22);
}

/* ---------------------------------------------------------------- escrita: entradas */
#include "libarchive_xar.inc"
#include "libarchive_iso.inc"

static int wd_header(archive *a, archive_entry *e);
static int wd_finish(archive *a);
static int wd_close(archive *a);
static int wd_free(archive *a);
static la_ssize wd_data(archive *a, const void *b, size_t n, i64 off);
int archive_write_finish_entry(archive *a) {
    if (!a) return ARCHIVE_FATAL;
    if (a->kind == K_WDISK) return wd_finish(a);
    if (a->state != ST_DATA) return ARCHIVE_OK;
    int r = ARCHIVE_OK;
    if (a->wfmt == FMT_ZIP) r = zip_finish_entry(a);
    else if (a->wfmt == FMT_XAR) r = xar_finish_entry(a);
    else if (a->wfmt != FMT_RAW) {
        if (a->wleft > 0) r = wzeros(a, (size_t)a->wleft);
        a->wleft = 0;
        if (!r) {
            if (a->wfmt == FMT_CPIO_NEWC || a->wfmt == FMT_CPIO_ODC || a->wtype) r = wzeros(a, (size_t)a->wpad);
            else if (a->wpad) r = tar_pad(a, a->wpad);
        }
    }
    a->wpad = 0; a->wtype = 0;
    a->state = ST_HEADER;
    return r;
}
int archive_write_header(archive *a, archive_entry *e) {
    if (!a || !e) return ARCHIVE_FATAL;
    if (a->kind == K_WDISK) return wd_header(a, e);
    if (a->state == ST_FATAL) return ARCHIVE_FATAL;
    if (a->state != ST_HEADER && a->state != ST_DATA) { a_err(a, E_INVAL, "archive não aberto"); return ARCHIVE_FATAL; }
    if (!e->path.s || !*e->path.s) { a_err(a, E_INVAL, "Can't record entry in tar file without pathname"); return ARCHIVE_FAILED; }
    if (archive_write_finish_entry(a)) { a->state = ST_FATAL; return ARCHIVE_FATAL; }
    archive_clear_error(a);
    if (a->has_skip && (e->set & S_INO) && e->ino == a->skip_ino && (i64)e->dev == a->skip_dev) {
        a_err(a, 0, "Can't add archive to itself");
        return ARCHIVE_FAILED;
    }
    int r;
    a->wtype = 0;
    switch (a->wfmt) {
    case FMT_ZIP: case FMT_XAR:
        if (a->wfmt == FMT_XAR && xar_w_open(a)) return ARCHIVE_FATAL;
        a->went = archive_entry_clone(e);
        a->wleft = ((e->mode & AE_IFMT) == AE_IFREG || !(e->mode & AE_IFMT)) && !(a->wfmt == FMT_XAR && e->hardlink.s) ? e->size : 0;
        r = a->went ? ARCHIVE_OK : ARCHIVE_FATAL;
        break;
    case FMT_CPIO_NEWC: case FMT_CPIO_ODC: r = write_cpio_header(a, e); break;
    case FMT_AR_BSD: case FMT_AR_GNU: r = write_ar_header(a, e); break;
    case FMT_RAW:
        if (a->file_count) { a_err(a, E_INVAL, "Raw format only supports one entry per archive"); return ARCHIVE_FATAL; }
        a->wleft = -1; r = ARCHIVE_OK;
        break;
    default: r = write_tar_header(a, e);
    }
    if (r == ARCHIVE_FATAL) { a->state = ST_FATAL; return r; }
    if (r == ARCHIVE_OK || r == ARCHIVE_WARN) { a->state = ST_DATA; a->file_count++; }
    return r;
}
la_ssize archive_write_data(archive *a, const void *b, size_t n) {
    if (!a) return ARCHIVE_FATAL;
    if (a->kind == K_WDISK) return wd_data(a, b, n, -1);
    if (a->state != ST_DATA) { a_err(a, E_INVAL, "sem entrada aberta"); return ARCHIVE_FATAL; }
    if (a->wleft >= 0 && (i64)n > a->wleft) n = (size_t)a->wleft;
    if (!n) return 0;
    if (a->wfmt == FMT_ZIP || a->wfmt == FMT_XAR) {
        if (a->zbufn + n > a->zbufcap) {
            size_t c = a->zbufcap ? a->zbufcap * 2 : 65536;
            while (c < a->zbufn + n) c *= 2;
            u8 *g = realloc(a->zbuf, c);
            if (!g) { a_err(a, E_NOMEM, "sem memória"); return ARCHIVE_FATAL; }
            a->zbuf = g; a->zbufcap = c;
        }
        memcpy(a->zbuf + a->zbufn, b, n);
        a->zbufn += n;
    } else if (wout(a, b, n)) { a->state = ST_FATAL; return ARCHIVE_FATAL; }
    if (a->wleft > 0) a->wleft -= (i64)n;
    return (la_ssize)n;
}
la_ssize archive_write_data_block(archive *a, const void *b, size_t n, i64 off) {
    if (!a) return ARCHIVE_FATAL;
    if (a->kind == K_WDISK) return wd_data(a, b, n, off);
    a_err(a, E_INVAL, "write_data_block só no archive_write_disk");
    return ARCHIVE_FATAL;
}
int archive_write_close(archive *a) {
    if (!a) return ARCHIVE_FATAL;
    if (a->kind == K_WDISK) return wd_close(a);
    if (a->kind != K_WRITE) return ARCHIVE_OK;
    if (a->state == ST_CLOSED || a->state == ST_NEW) return ARCHIVE_OK;
    int r = a->state == ST_FATAL ? ARCHIVE_FATAL : archive_write_finish_entry(a);
    if (!r) {
        switch (a->wfmt) {
        case FMT_ZIP: r = zip_close(a); break;
        case FMT_XAR: r = xar_close(a); break;
        case FMT_CPIO_NEWC: {
            archive_entry *t = archive_entry_new();
            archive_entry_set_pathname(t, "TRAILER!!!"); archive_entry_set_nlink(t, 1); archive_entry_set_ino(t, 0);
            t->set &= ~S_INO;
            char h[128];
            snprintf(h, sizeof h, "070701%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X%08X", 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 11u, 0u);
            r = wout(a, h, 110) || wout(a, "TRAILER!!!", 11) || wzeros(a, (4 - (110 + 11) % 4) % 4) ? ARCHIVE_FATAL : ARCHIVE_OK;
            archive_entry_free(t);
            break;
        }
        case FMT_CPIO_ODC: {
            char h[128];
            snprintf(h, sizeof h, "070707%06o%06o%06o%06o%06o%06o%06o%011o%06o%011o", 0, 0, 0, 0, 0, 1, 0, 0, 11, 0);
            r = wout(a, h, 76) || wout(a, "TRAILER!!!", 11) ? ARCHIVE_FATAL : ARCHIVE_OK;
            break;
        }
        case FMT_AR_BSD: case FMT_AR_GNU: if (!a->ar_global) r = wout(a, "!<arch>\n", 8); break;
        case FMT_RAW: break;
        default: r = wzeros(a, 1024);               /* dois blocos zerados */
        }
    }
    /* bloco final: preenche até bytes_per_block (o libarchive faz isso no fluxo de saída, depois dos filtros) */
    if (!r) r = filt_write(a, 0, (const u8 *)"", 0, 1);
    if (!r && a->bpb > 0 && a->wfmt != FMT_ZIP && a->wfmt != FMT_RAW && a->wfmt != FMT_XAR) {
        int blk = a->bilb > 0 ? a->bilb : a->bpb;
        if (blk > 1) {
            u64 rem = a->wbytes % (u64)blk;
            if (rem) {
                size_t k = (size_t)((u64)blk - rem);
                u8 *z = calloc(1, k);
                if (z) { r = sink_write(a, z, k); free(z); }
            }
        }
    }
    for (int i = 0; i < a->nwf; i++) {
        if (a->wfil[i] == F_GZIP) cz_raw_end(&((wgz *)a->wst[i])->z, 1);
        else if (a->wfil[i] == F_BZIP2) BZ2_bzCompressEnd(&((wbz *)a->wst[i])->bz);
        else if (a->wfil[i] == F_XZ || a->wfil[i] == F_LZMA) lzma_end(&((wxz *)a->wst[i])->x);
        else if (a->wfil[i] == F_LZ4) LZ4F_freeCompressionContext(((wlz4 *)a->wst[i])->ctx);
        else if (a->wfil[i] == F_LZIP) lzma_end(&((lz_wr *)a->wst[i])->x);
        else if (a->wfil[i] == F_ZSTD) zs_wfree(a->wst[i]);
        free(a->wst[i]); a->wst[i] = 0;
    }
    a->nwf = 0;
    for (zcd *z = a->wz, *n; z; z = n) { n = z->next; free(z->name); free(z->extra); free(z); }
    a->wz = 0;
    if (a->wown && a->wfd >= 0) close(a->wfd);
    a->wfd = -1; a->wown = 0;
    if (a->sink == 2 && a->wclose_cb) a->wclose_cb(a, a->wud);
    a->state = ST_CLOSED;
    return r;
}
int archive_write_free(archive *a) {
    if (!a) return ARCHIVE_OK;
    if (a->kind == K_WDISK) return wd_free(a);
    if (a->state != ST_CLOSED && a->state != ST_NEW && a->state != ST_FATAL) archive_write_close(a);
    else if (a->state == ST_FATAL) {
        for (int i = 0; i < a->nwf; i++) free(a->wst[i]);
        if (a->wown && a->wfd >= 0) close(a->wfd);
    }
    if (a->sink == 2 && a->wfree_cb) a->wfree_cb(a, a->wud);
    archive_entry_free(a->went);
    xw_free(a);
    free(a->zbuf); free(a->pass);
    free(a);
    return ARCHIVE_OK;
}
int archive_write_finish(archive *a) { return archive_write_free(a); }

/* ================================================================ archive_write_disk */
#define X_OWNER 0x1
#define X_PERM 0x2
#define X_TIME 0x4
#define X_NO_OVERWRITE 0x8
#define X_UNLINK 0x10
#define X_ACL 0x20
#define X_FFLAGS 0x40
#define X_XATTR 0x80
#define X_SECURE_SYMLINKS 0x100
#define X_SECURE_NODOTDOT 0x200
#define X_NO_AUTODIR 0x400
#define X_NO_OVERWRITE_NEWER 0x800
#define X_MAC_METADATA 0x2000
#define X_SECURE_NOABS 0x10000
archive *archive_write_disk_new(void) { archive *a = a_new(K_WDISK); if (a) a->state = ST_HEADER; return a; }
int archive_write_disk_set_options(archive *a, int opts) { if (!a) return ARCHIVE_FATAL; a->opts = opts; return ARCHIVE_OK; }
int archive_write_disk_set_skip_file(archive *a, i64 dev, i64 ino) { return archive_write_set_skip_file(a, dev, ino); }
int archive_read_extract_set_skip_file(archive *a, i64 dev, i64 ino) { return archive_write_set_skip_file(a, dev, ino); }
int archive_write_disk_set_group_lookup(archive *a, void *d, i64 (*f)(void *, const char *, i64), void (*c)(void *)) {
    if (!a) return ARCHIVE_FATAL;
    if (a->glk_c) a->glk_c(a->glk_d);
    a->glk = f; a->glk_d = d; a->glk_c = c;
    return ARCHIVE_OK;
}
int archive_write_disk_set_user_lookup(archive *a, void *d, i64 (*f)(void *, const char *, i64), void (*c)(void *)) {
    if (!a) return ARCHIVE_FATAL;
    if (a->ulk_c) a->ulk_c(a->ulk_d);
    a->ulk = f; a->ulk_d = d; a->ulk_c = c;
    return ARCHIVE_OK;
}
int archive_write_disk_set_standard_lookup(archive *a) { if (!a) return ARCHIVE_FATAL; a->std_lookup = 1; return ARCHIVE_OK; }
/* struct passwd/group do macOS: pw_uid em +16, gr_gid em +16 */
i64 archive_write_disk_uid(archive *a, const char *name, i64 id) {
    if (a && a->ulk) return a->ulk(a->ulk_d, name, id);
    if (a && a->std_lookup && name) { u8 *pw = getpwnam(name); if (pw) return *(u32 *)(pw + 16); }
    return id;
}
i64 archive_write_disk_gid(archive *a, const char *name, i64 id) {
    if (a && a->glk) return a->glk(a->glk_d, name, id);
    if (a && a->std_lookup && name) { u8 *gr = getgrnam(name); if (gr) return *(u32 *)(gr + 16); }
    return id;
}
int archive_write_disk_set_quarantine(archive *a, const void *q) {
    if (!a) return ARCHIVE_FATAL;
    free(a->qtn); a->qtn = 0; a->qtnn = 0;
    if (q) { size_t n = strlen(q); a->qtn = malloc(n + 1); if (a->qtn) { memcpy(a->qtn, q, n + 1); a->qtnn = n; } }
    return ARCHIVE_OK;
}
int archive_read_get_quarantine_from_fd(archive *a, int fd) {
    if (!a) return ARCHIVE_FATAL;
    char b[1024];
    long n = fgetxattr(fd, "com.apple.quarantine", b, sizeof b - 1, 0, 0);
    if (n > 0) { b[n] = 0; archive_write_disk_set_quarantine(a, b); }
    return ARCHIVE_OK;
}
static int mkparents(const char *p, int mode) {
    char b[1024];
    size_t n = strlen(p);
    if (n >= sizeof b) return -1;
    memcpy(b, p, n + 1);
    for (size_t i = 1; i < n; i++) if (b[i] == '/') { b[i] = 0; u8 st[144]; if (lstat(b, st)) mkdir(b, mode); b[i] = '/'; }
    return 0;
}
static int path_secure(archive *a, const char *p) {
    if ((a->opts & X_SECURE_NOABS) && p[0] == '/') { a_err(a, E_PERM, "Path is absolute"); return ARCHIVE_FAILED; }
    if (a->opts & X_SECURE_NODOTDOT) {
        for (const char *s = p; *s; ) {
            if (s[0] == '.' && s[1] == '.' && (s[2] == '/' || !s[2])) { a_err(a, E_PERM, "Path contains '..'"); return ARCHIVE_FAILED; }
            const char *q = strchr(s, '/');
            if (!q) break;
            s = q + 1;
        }
    }
    if (a->opts & X_SECURE_SYMLINKS) {               /* nenhum componente do caminho pode ser link simbólico */
        char b[1024];
        size_t n = strlen(p);
        if (n >= sizeof b) return ARCHIVE_OK;
        memcpy(b, p, n + 1);
        for (size_t i = 1; i < n; i++) if (b[i] == '/') {
            b[i] = 0;
            u8 st[144];
            if (!lstat(b, st) && (ST_MODE(st) & AE_IFMT) == AE_IFLNK) {
                if (a->opts & X_UNLINK) unlink(b);
                else { a_err(a, E_PERM, "Cannot extract through symlink %s", b); return ARCHIVE_FAILED; }
            }
            b[i] = '/';
        }
    }
    return ARCHIVE_OK;
}
static void apply_appledouble(archive *a, const char *path, int fd, const u8 *d, size_t n);
static void wd_meta(archive *a, archive_entry *e, const char *path, int fd) {
    u32 t = e->mode & AE_IFMT;
    if (a->opts & X_OWNER) {
        i64 u = archive_write_disk_uid(a, e->uname.s, e->uid), g = archive_write_disk_gid(a, e->gname.s, e->gid);
        if ((fd >= 0 ? fchown(fd, (int)u, (int)g) : lchown(path, (int)u, (int)g)) && geteuid() == 0) a_err(a, cx_errno, "Can't set user=%lld/group=%lld for %s", (long long)u, (long long)g, path);
    }
    if (a->opts & X_XATTR) for (xat *x = e->xa; x; x = x->next) {
        if (fd >= 0) fsetxattr(fd, x->name, x->val, x->size, 0, 0);
        else setxattr(path, x->name, x->val, x->size, 0, 1);
    }
    if ((a->opts & X_MAC_METADATA) && e->mac) apply_appledouble(a, path, fd, e->mac, e->macn);
    if (a->qtn && t != AE_IFLNK) { if (fd >= 0) fsetxattr(fd, "com.apple.quarantine", a->qtn, a->qtnn, 0, 0); else setxattr(path, "com.apple.quarantine", a->qtn, a->qtnn, 0, 1); }
    if (t == AE_IFDIR) return;                      /* pasta: modo/datas/flags no close */
    u32 mode = e->mode & 07777;
    if (!(a->opts & X_PERM)) { int um = umask(022); umask(um); mode &= ~(u32)um; mode &= ~06000u; }
    if (t != AE_IFLNK) { if (fd >= 0) fchmod(fd, (int)mode); else chmod(path, (int)mode); }
    if (a->opts & X_TIME) {
        long tv[4];
        i64 mt = (e->set & S_MTIME) ? e->mt : time(0), at = (e->set & S_ATIME) ? e->at : mt;
        tv[0] = at; tv[1] = (e->set & S_ATIME) ? e->atn / 1000 : e->mtn / 1000; tv[2] = mt; tv[3] = e->mtn / 1000;
        if (fd >= 0) futimes(fd, tv); else lutimes(path, tv);
    }
    if ((a->opts & X_FFLAGS) && e->fset) { if (fd >= 0) fchflags(fd, (unsigned)e->fset); else lchflags(path, (unsigned)e->fset); }
}
static int wd_header(archive *a, archive_entry *e) {
    if (a->dent) wd_finish(a);
    archive_clear_error(a);
    const char *path = e->path.s;
    if (!path || !*path) { a_err(a, E_INVAL, "Invalid empty pathname"); return ARCHIVE_FAILED; }
    int r = path_secure(a, path);
    if (r) return r;
    /* nome limpo: tira "./" do começo e "/" do fim */
    char *p = strdup(path);
    if (!p) return ARCHIVE_FATAL;
    while (p[0] == '.' && p[1] == '/') memmove(p, p + 2, strlen(p + 2) + 1);
    size_t pl = strlen(p);
    while (pl > 1 && p[pl - 1] == '/') p[--pl] = 0;
    if (!pl || !strcmp(p, ".")) { free(p); a->state = ST_DATA; a->dent = archive_entry_clone(e); a->dpath = strdup("."); a->dfd = -1; return ARCHIVE_OK; }
    if (!(a->opts & X_NO_AUTODIR)) mkparents(p, 0755);
    u32 t = e->mode & AE_IFMT;
    if (!t && !e->hardlink.s) t = AE_IFREG;
    u8 st[144];
    int exists = !lstat(p, st);
    if (exists) {
        u32 et = ST_MODE(st) & AE_IFMT;
        if (a->opts & X_NO_OVERWRITE) {
            if (!(et == AE_IFDIR && t == AE_IFDIR)) { a_err(a, E_EXIST, "Already exists"); free(p); return ARCHIVE_FAILED; }
        }
        if ((a->opts & X_NO_OVERWRITE_NEWER) && (e->set & S_MTIME) && ST_TS(st, 48) >= e->mt && !(et == AE_IFDIR && t == AE_IFDIR)) {
            a_err(a, 0, "File on disk is not older; skipping.");
            free(p);
            return ARCHIVE_FAILED;
        }
        if (et == AE_IFDIR && t == AE_IFDIR) {}
        else if (et == AE_IFDIR) { if (rmdir(p)) { a_err(a, cx_errno, "Can't remove already-existing dir"); free(p); return ARCHIVE_FAILED; } }
        else unlink(p);
    }
    int fd = -1;
    if (e->hardlink.s) {
        if (link(e->hardlink.s, p)) { a_err(a, cx_errno, "Can't create '%s'", p); free(p); return ARCHIVE_FAILED; }
        if (e->size > 0) fd = open(p, O_WRONLY_ | O_TRUNC_);
    } else switch (t) {
        case AE_IFDIR:
            if (mkdir(p, 0700) && !exists) { a_err(a, cx_errno, "Can't create '%s'", p); free(p); return ARCHIVE_FAILED; }
            {
                dfix *f = calloc(1, sizeof *f);
                if (f) {
                    f->path = strdup(p); f->mode = e->mode & 07777;
                    if (!(a->opts & X_PERM)) { int um = umask(022); umask(um); f->mode &= ~(u32)um; }
                    if (!(e->set & S_PERM)) f->mode = 0755;
                    f->set = e->set; f->at = e->at; f->mt = e->mt; f->atn = e->atn; f->mtn = e->mtn; f->fl = e->fset;
                    f->next = a->fix; a->fix = f;
                }
            }
            break;
        case AE_IFLNK:
            if (symlink(e->symlink.s ? e->symlink.s : "", p)) { a_err(a, cx_errno, "Can't create '%s'", p); free(p); return ARCHIVE_FAILED; }
            break;
        case AE_IFIFO:
            if (mkfifo(p, (int)(e->mode & 07777))) { a_err(a, cx_errno, "Can't create '%s'", p); free(p); return ARCHIVE_FAILED; }
            break;
        case AE_IFCHR: case AE_IFBLK:
            if (mknod(p, (int)(e->mode & (07777 | AE_IFMT)), (int)e->rdev)) { a_err(a, cx_errno, "Can't create '%s'", p); free(p); return ARCHIVE_FAILED; }
            break;
        default:
            fd = open(p, O_WRONLY_ | O_CREAT_ | O_EXCL_, 0600);
            if (fd < 0 && cx_errno == E_EXIST) { unlink(p); fd = open(p, O_WRONLY_ | O_CREAT_ | O_EXCL_, 0600); }
            if (fd < 0) { a_err(a, cx_errno, "Can't create '%s'", p); free(p); return ARCHIVE_FAILED; }
    }
    a->dfd = fd;
    a->dpath = p;
    a->dent = archive_entry_clone(e);
    a->dwritten = 0;
    a->state = ST_DATA;
    a->file_count++;
    return a->has_err ? ARCHIVE_WARN : ARCHIVE_OK;
}
static la_ssize wd_data(archive *a, const void *b, size_t n, i64 off) {
    if (!a->dent) { a_err(a, E_INVAL, "sem entrada aberta"); return ARCHIVE_FATAL; }
    if (a->dfd < 0) return (la_ssize)n;             /* pasta/link: os dados são ignorados */
    if ((a->dent->set & S_SIZE) && off < 0 && a->dwritten + (i64)n > a->dent->size) n = (size_t)(a->dent->size - a->dwritten);
    if (off >= 0 && lseek(a->dfd, off, 0) < 0) { a_err(a, cx_errno, "Seek failed"); return ARCHIVE_FATAL; }
    const u8 *p = b;
    size_t left = n;
    while (left) { long k = write(a->dfd, p, left); if (k <= 0) { a_err(a, cx_errno, "Write failed"); return ARCHIVE_FATAL; } p += k; left -= (size_t)k; }
    i64 end = (off >= 0 ? off : a->dwritten) + (i64)n;
    if (end > a->dwritten) a->dwritten = end;
    if (a->progress) a->progress(a->progress_d);
    return (la_ssize)n;
}
static int wd_finish(archive *a) {
    if (!a->dent) return ARCHIVE_OK;
    archive_entry *e = a->dent;
    int r = a->has_err ? ARCHIVE_WARN : ARCHIVE_OK;
    if (a->dfd >= 0 && (e->set & S_SIZE) && a->dwritten < e->size) ftruncate(a->dfd, e->size);
    /* hard link sem dados: os metadados são os do arquivo original (o libarchive também não mexe) */
    if (strcmp(a->dpath, ".") && !(e->hardlink.s && a->dfd < 0)) wd_meta(a, e, a->dpath, a->dfd);
    if (a->dfd >= 0) close(a->dfd);
    a->dfd = -1;
    free(a->dpath); a->dpath = 0;
    archive_entry_free(e); a->dent = 0;
    a->state = ST_HEADER;
    return r;
}
static int wd_close(archive *a) {
    wd_finish(a);
    /* pastas: as mais fundas primeiro (o caminho mais longo) */
    while (a->fix) {
        dfix **best = &a->fix;
        for (dfix **f = &a->fix; *f; f = &(*f)->next) if (strlen((*f)->path) > strlen((*best)->path)) best = f;
        dfix *f = *best;
        *best = f->next;
        chmod(f->path, (int)f->mode);
        if (a->opts & X_TIME) {
            long tv[4] = {(f->set & S_ATIME) ? f->at : f->mt, (f->set & S_ATIME) ? f->atn / 1000 : f->mtn / 1000, f->mt, f->mtn / 1000};
            if (f->set & S_MTIME) utimes(f->path, tv);
        }
        if ((a->opts & X_FFLAGS) && f->fl) lchflags(f->path, (unsigned)f->fl);
        free(f->path); free(f);
    }
    a->state = ST_CLOSED;
    return ARCHIVE_OK;
}
static int wd_free(archive *a) {
    if (a->state != ST_CLOSED) wd_close(a);
    if (a->glk_c) a->glk_c(a->glk_d);
    if (a->ulk_c) a->ulk_c(a->ulk_d);
    free(a->qtn);
    free(a);
    return ARCHIVE_OK;
}
/* AppleDouble (mac_metadata): FinderInfo, xattrs do bloco ATTR e resource fork */
static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static u32 be16(const u8 *p) { return (u32)p[0] << 8 | p[1]; }
static void ad_set(const char *path, int fd, const char *n, const void *v, size_t s) {
    if (fd >= 0) fsetxattr(fd, n, v, s, 0, 0); else setxattr(path, n, v, s, 0, 1);
}
static void apply_appledouble(archive *a, const char *path, int fd, const u8 *d, size_t n) {
    (void)a;
    if (n < 26 || be32(d) != 0x00051607u) return;
    u32 cnt = be16(d + 24);
    for (u32 i = 0; i < cnt && 26 + i * 12 + 12 <= n; i++) {
        const u8 *ent = d + 26 + i * 12;
        u32 id = be32(ent), off = be32(ent + 4), len = be32(ent + 8);
        if ((u64)off + len > n) continue;
        if (id == 2 && len) ad_set(path, fd, "com.apple.ResourceFork", d + off, len);
        else if (id == 9 && len >= 32) {
            int fz = 1;
            for (int k = 0; k < 32; k++) if (d[off + k]) { fz = 0; break; }
            if (!fz) ad_set(path, fd, "com.apple.FinderInfo", d + off, 32);
            /* cabeçalho ATTR depois do FinderInfo (com 2 bytes de alinhamento) */
            const u8 *at = d + off + 34;
            if (len >= 34 + 36 && !memcmp(at, "ATTR", 4)) {
                u32 na = be16(at + 34);
                const u8 *ae = at + 36;
                for (u32 k = 0; k < na; k++) {
                    if (ae + 11 > d + n) break;
                    u32 voff = be32(ae), vlen = be32(ae + 4);
                    u32 nl = ae[10];
                    if (ae + 11 + nl > d + n || (u64)voff + vlen > n) break;
                    char nm[256];
                    memcpy(nm, ae + 11, nl); nm[nl ? nl - 1 : 0] = 0;
                    ad_set(path, fd, nm, d + voff, vlen);
                    size_t step = (11 + nl + 3) & ~(size_t)3;
                    ae += step;
                }
            }
        }
    }
}

/* extração */
int archive_read_extract2(archive *a, archive_entry *e, archive *ad) {
    if (!a || !e || !ad) return ARCHIVE_FATAL;
    int r = archive_write_header(ad, e);
    if (r < ARCHIVE_WARN) { archive_copy_error(a, ad); return r; }
    int ret = r;
    if (!e->hardlink.s || e->size > 0) {
        const void *b;
        size_t n;
        i64 off;
        int k;
        while ((k = archive_read_data_block(a, &b, &n, &off)) == ARCHIVE_OK) {
            if (wd_data(ad, b, n, -1) < 0) { archive_copy_error(a, ad); return ARCHIVE_FATAL; }
        }
        if (k < ARCHIVE_WARN) { ret = k; }
        else if (k == ARCHIVE_WARN) ret = ARCHIVE_WARN;
    }
    r = archive_write_finish_entry(ad);
    if (r < ret) { archive_copy_error(a, ad); ret = r; }
    return ret;
}
static archive *extract_disk;
int archive_read_extract(archive *a, archive_entry *e, int flags) {
    if (!a) return ARCHIVE_FATAL;
    if (!extract_disk) { extract_disk = archive_write_disk_new(); archive_write_disk_set_standard_lookup(extract_disk); }
    if (!extract_disk) return ARCHIVE_FATAL;
    archive_write_disk_set_options(extract_disk, flags);
    extract_disk->progress = a->progress; extract_disk->progress_d = a->progress_d;
    if (a->qtn) archive_write_disk_set_quarantine(extract_disk, a->qtn);
    int r = archive_read_extract2(a, e, extract_disk);
    /* ajusta as pastas na hora (o libarchive faz no fim do archive de leitura; aqui a cada entrada) */
    wd_close(extract_disk);
    extract_disk->state = ST_HEADER;
    return r;
}
void archive_read_extract_set_progress_callback(archive *a, void (*f)(void *), void *d) { if (a) { a->progress = f; a->progress_d = d; } }

/* ================================================================ archive_read_disk */
archive *archive_read_disk_new(void) { archive *a = a_new(K_RDISK); return a; }
int archive_read_disk_set_symlink_logical(archive *a) { if (!a) return ARCHIVE_FATAL; a->symmode = 'L'; return ARCHIVE_OK; }
int archive_read_disk_set_symlink_physical(archive *a) { if (!a) return ARCHIVE_FATAL; a->symmode = 'P'; return ARCHIVE_OK; }
int archive_read_disk_set_symlink_hybrid(archive *a) { if (!a) return ARCHIVE_FATAL; a->symmode = 'H'; return ARCHIVE_OK; }
int archive_read_disk_set_atime_restored(archive *a) { if (!a) return ARCHIVE_FATAL; a->behavior |= 1; return ARCHIVE_OK; }
int archive_read_disk_set_behavior(archive *a, int f) { if (!a) return ARCHIVE_FATAL; a->behavior = f; return ARCHIVE_OK; }
int archive_read_disk_set_standard_lookup(archive *a) { if (!a) return ARCHIVE_FATAL; a->std_lookup = 1; return ARCHIVE_OK; }
int archive_read_disk_set_gname_lookup(archive *a, void *d, const char *(*f)(void *, i64), void (*c)(void *)) {
    if (!a) return ARCHIVE_FATAL;
    if (a->gnl_c) a->gnl_c(a->gnl_d);
    a->gnl = f; a->gnl_d = d; a->gnl_c = c;
    return ARCHIVE_OK;
}
int archive_read_disk_set_uname_lookup(archive *a, void *d, const char *(*f)(void *, i64), void (*c)(void *)) {
    if (!a) return ARCHIVE_FATAL;
    if (a->unl_c) a->unl_c(a->unl_d);
    a->unl = f; a->unl_d = d; a->unl_c = c;
    return ARCHIVE_OK;
}
const char *archive_read_disk_uname(archive *a, i64 id) {
    if (a && a->unl) return a->unl(a->unl_d, id);
    if (a && a->std_lookup) { u8 *pw = getpwuid((int)id); if (pw) return *(const char **)pw; }
    return 0;
}
const char *archive_read_disk_gname(archive *a, i64 id) {
    if (a && a->gnl) return a->gnl(a->gnl_d, id);
    if (a && a->std_lookup) { u8 *gr = getgrgid((int)id); if (gr) return *(const char **)gr; }
    return 0;
}
int archive_read_disk_set_matching(archive *a, archive *m, void (*f)(archive *, void *, archive_entry *), void *d) {
    if (!a) return ARCHIVE_FATAL;
    a->matching = m; a->excl_cb = f; a->excl_d = d;
    return ARCHIVE_OK;
}
int archive_read_disk_set_metadata_filter_callback(archive *a, int (*f)(archive *, void *, archive_entry *), void *d) {
    if (!a) return ARCHIVE_FATAL;
    a->mfilter = f; a->mfilter_d = d;
    return ARCHIVE_OK;
}
int archive_read_disk_entry_from_file(archive *a, archive_entry *e, int fd, const void *st) {
    u8 local[144];
    if (!e) return ARCHIVE_FATAL;
    const char *path = e->source.s ? e->source.s : e->path.s;
    if (!st) {
        int r;
        if (fd >= 0) r = fstat(fd, local);
        else if (!path) { a_err(a, E_INVAL, "Couldn't determine path"); return ARCHIVE_FAILED; }
        else r = (a && a->symmode == 'L') ? stat(path, local) : lstat(path, local);
        if (r) { a_err(a, cx_errno, "Can't stat %s", path ? path : ""); return ARCHIVE_FAILED; }
        st = local;
    }
    archive_entry_copy_stat(e, st);
    u32 t = ST_MODE(st) & AE_IFMT;
    if (t != AE_IFREG) archive_entry_set_size(e, 0);
    if (a) {
        const char *u = archive_read_disk_uname(a, e->uid), *g = archive_read_disk_gname(a, e->gid);
        if (u) archive_entry_set_uname(e, u);
        if (g) archive_entry_set_gname(e, g);
    }
    if (t == AE_IFLNK && path) {
        char b[4096];
        long n = readlink(path, b, sizeof b - 1);
        if (n >= 0) { b[n] = 0; archive_entry_set_symlink(e, b); }
    }
    /* xattrs (menos os que o sistema calcula) */
    if (path && !(a && (a->behavior & 0x10))) {
        char names[8192];
        long ln = listxattr(path, names, sizeof names, t == AE_IFLNK ? 1 : 0);
        for (long i = 0; i > -1 && i < ln;) {
            const char *nm = names + i;
            size_t l = strlen(nm);
            if (strcmp(nm, "com.apple.system.Security") && strncmp(nm, "com.apple.decmpfs", 17)) {
                long vn = getxattr(path, nm, 0, 0, 0, t == AE_IFLNK ? 1 : 0);
                if (vn >= 0) {
                    u8 *v = malloc((size_t)vn + 1);
                    if (v && getxattr(path, nm, v, (size_t)vn, 0, t == AE_IFLNK ? 1 : 0) == vn) archive_entry_xattr_add_entry(e, nm, v, (size_t)vn);
                    free(v);
                }
            }
            i += (long)l + 1;
        }
    }
    if (a && (a->behavior & 0x40)) { e->fset = 0; e->fclr = 0; }
    return ARCHIVE_OK;
}
int archive_read_disk_open(archive *a, const char *path) {
    if (!a || !path) return ARCHIVE_FATAL;
    free(a->rd_root);
    a->rd_root = strdup(path);
    a->rd_root_done = 0;
    a->state = ST_HEADER;
    return a->rd_root ? ARCHIVE_OK : ARCHIVE_FATAL;
}
int archive_read_disk_open_w(archive *a, const la_wchar *w) { char *s = w_to_u8(w); int r = archive_read_disk_open(a, s); free(s); return r; }
int archive_read_disk_descend(archive *a) {
    if (!a || !a->rd_curdir || !a->rd_curpath) return ARCHIVE_OK;
    if (a->rd_desc) return ARCHIVE_OK;
    void *d = opendir(a->rd_curpath);
    if (!d) { a_err(a, cx_errno, "Couldn't open %s", a->rd_curpath); return ARCHIVE_WARN; }
    dstk *s = calloc(1, sizeof *s);
    if (!s) { closedir(d); return ARCHIVE_FATAL; }
    s->dir = d; s->path = strdup(a->rd_curpath); s->dev = a->rd_curdev;
    s->next = a->tree; a->tree = s;
    a->rd_desc = 1;
    return ARCHIVE_OK;
}
int archive_read_disk_can_descend(archive *a) { return a && a->rd_curdir && !a->rd_desc; }
int archive_read_disk_current_filesystem(archive *a) { (void)a; return 0; }
int archive_read_disk_current_filesystem_is_synthetic(archive *a) { (void)a; return 0; }
int archive_read_disk_current_filesystem_is_remote(archive *a) { (void)a; return 0; }
int archive_match_excluded(archive *m, archive_entry *e);
static int rd_fill(archive *a, archive_entry *e, const char *path, int root) {
    archive_entry_clear(e);
    archive_entry_set_pathname(e, path);
    archive_entry_copy_sourcepath(e, path);
    u8 st[144];
    int r = lstat(path, st);
    if (!r && (ST_MODE(st) & AE_IFMT) == AE_IFLNK && (a->symmode == 'L' || (a->symmode == 'H' && root))) {
        u8 s2[144];
        if (!stat(path, s2)) memcpy(st, s2, sizeof st);
    }
    if (r) { a_err(a, cx_errno, "%s: Cannot stat", path); return ARCHIVE_FAILED; }
    int k = archive_read_disk_entry_from_file(a, e, -1, st);
    a->rd_curdir = (ST_MODE(st) & AE_IFMT) == AE_IFDIR;
    a->rd_curdev = (u64)(u32)ST_DEV(st);
    a->rd_desc = 0;
    free(a->rd_curpath);
    a->rd_curpath = strdup(path);
    return k;
}
static int rd_next(archive *a, archive_entry *e) {
    if (a->rd_fd >= 0) { close(a->rd_fd); a->rd_fd = -1; }
    a->doff = 0;
    for (;;) {
        int r;
        if (!a->rd_root_done) {
            if (!a->rd_root) return ARCHIVE_EOF;
            a->rd_root_done = 1;
            r = rd_fill(a, e, a->rd_root, 1);
        } else {
            if (!a->tree) { a->rd_curdir = 0; return ARCHIVE_EOF; }
            dstk *s = a->tree;
            u8 *de = readdir(s->dir);
            if (!de) { a->tree = s->next; closedir(s->dir); free(s->path); free(s); a->rd_curdir = 0; continue; }
            const char *nm = (const char *)de + 21;
            if (!strcmp(nm, ".") || !strcmp(nm, "..")) continue;
            size_t l = strlen(s->path) + strlen(nm) + 2;
            char *p = malloc(l);
            if (!p) return ARCHIVE_FATAL;
            size_t pl = strlen(s->path);
            snprintf(p, l, "%s%s%s", s->path, pl && s->path[pl - 1] == '/' ? "" : "/", nm);
            r = rd_fill(a, e, p, 0);
            free(p);
            if ((a->behavior & 0x8) && a->rd_curdir && a->rd_curdev != s->dev) a->rd_desc = 1;   /* NO_TRAVERSE_MOUNTS */
        }
        if (r == ARCHIVE_FAILED) return ARCHIVE_WARN;
        if ((a->behavior & 0x2) && (e->fset & 0x1)) { a->rd_desc = 1; continue; }               /* HONOR_NODUMP */
        if (a->matching && archive_match_excluded(a->matching, e)) {
            if (a->excl_cb) a->excl_cb(a, a->excl_d, e);
            a->rd_desc = 1;
            continue;
        }
        if (a->mfilter && !a->mfilter(a, a->mfilter_d, e)) { a->rd_desc = 1; continue; }
        a->file_count++;
        return r;
    }
}
static la_ssize rd_data(archive *a, void *buf, size_t n) {
    if (!a->rd_curpath || a->rd_curdir) return 0;
    if (a->rd_fd < 0) {
        a->rd_fd = open(a->rd_curpath, O_RD_);
        if (a->rd_fd < 0) { a_err(a, cx_errno, "Couldn't open %s", a->rd_curpath); return ARCHIVE_FAILED; }
    }
    long k = read(a->rd_fd, buf, n);
    if (k < 0) { a_err(a, cx_errno, "Read error"); return ARCHIVE_FATAL; }
    a->doff += k;
    return k;
}

/* ================================================================ archive_match */
archive *archive_match_new(void) { return a_new(K_MATCH); }
static void mp_free(mpat *p) { while (p) { mpat *n = p->next; free(p->p); free(p); p = n; } }
static void match_free_lists(archive *a) {
    mp_free(a->inc); mp_free(a->exc);
    for (mtime_c *t = a->times, *n; t; t = n) { n = t->next; free(t); }
    for (mexent *x = a->mex, *n; x; x = n) { n = x->next; free(x->path); free(x); }
    free(a->uids); free(a->gids);
    for (int i = 0; i < a->nun; i++) free(a->unames[i]);
    for (int i = 0; i < a->ngn; i++) free(a->gnames[i]);
    free(a->unames); free(a->gnames);
}
int archive_match_free(archive *a) { return archive_read_free(a); }
static int add_pat(mpat **l, const char *p) {
    if (!p) return ARCHIVE_FAILED;
    mpat *n = calloc(1, sizeof *n);
    if (!n) return ARCHIVE_FATAL;
    n->p = strdup(p);
    while (*l) l = &(*l)->next;
    *l = n;
    return ARCHIVE_OK;
}
int archive_match_exclude_pattern(archive *a, const char *p) { if (!a || !p || !*p) return ARCHIVE_FAILED; return add_pat(&a->exc, p); }
int archive_match_include_pattern(archive *a, const char *p) { if (!a || !p || !*p) return ARCHIVE_FAILED; return add_pat(&a->inc, p); }
int archive_match_exclude_pattern_w(archive *a, const la_wchar *w) { char *s = w_to_u8(w); int r = archive_match_exclude_pattern(a, s); free(s); return r; }
int archive_match_include_pattern_w(archive *a, const la_wchar *w) { char *s = w_to_u8(w); int r = archive_match_include_pattern(a, s); free(s); return r; }
static int pats_from_file(archive *a, const char *path, int nul, int inc) {
    int fd = open(path, O_RD_);
    if (fd < 0) { a_err(a, cx_errno, "Failed to open '%s'", path); return ARCHIVE_FATAL; }
    sbuf b = {0};
    char t[4096];
    long k;
    while ((k = read(fd, t, sizeof t)) > 0) sb_add(&b, t, (size_t)k);
    close(fd);
    int r = ARCHIVE_OK;
    for (size_t i = 0; b.s && i < b.n;) {
        size_t j = i;
        while (j < b.n && (nul ? b.s[j] != 0 : (b.s[j] != '\n' && b.s[j] != '\r'))) j++;
        if (j > i) { char *p = xstrndup(b.s + i, j - i); r = inc ? archive_match_include_pattern(a, p) : archive_match_exclude_pattern(a, p); free(p); }
        i = j + 1;
    }
    free(b.s);
    return r;
}
int archive_match_exclude_pattern_from_file(archive *a, const char *p, int nul) { return a ? pats_from_file(a, p, nul, 0) : ARCHIVE_FATAL; }
int archive_match_include_pattern_from_file(archive *a, const char *p, int nul) { return a ? pats_from_file(a, p, nul, 1) : ARCHIVE_FATAL; }
int archive_match_exclude_pattern_from_file_w(archive *a, const la_wchar *w, int nul) { char *s = w_to_u8(w); int r = archive_match_exclude_pattern_from_file(a, s, nul); free(s); return r; }
int archive_match_include_pattern_from_file_w(archive *a, const la_wchar *w, int nul) { char *s = w_to_u8(w); int r = archive_match_include_pattern_from_file(a, s, nul); free(s); return r; }
int archive_match_set_inclusion_recursion(archive *a, int v) { if (!a) return ARCHIVE_FATAL; a->recursion = v; return ARCHIVE_OK; }
/* glob do libarchive (pathmatch): '*' casa '/' também; sem âncora no fim casa um prefixo de pasta */
static int glob(const char *p, const char *s, int no_end) {
    for (;;) {
        if (!*p) return !*s || (no_end && *s == '/');
        if (*p == '*') {
            while (*p == '*') p++;
            if (!*p) return 1;
            for (; *s; s++) if (glob(p, s, no_end)) return 1;
            return glob(p, s, no_end);
        }
        if (!*s) return 0;
        if (*p == '?') { p++; s++; continue; }
        if (*p == '[') {
            const char *q = p + 1;
            int neg = *q == '!' || *q == '^', ok = 0;
            if (neg) q++;
            for (int first = 1; *q && (first || *q != ']'); first = 0) {
                char lo = *q++, hi = lo;
                if (*q == '-' && q[1] && q[1] != ']') { hi = q[1]; q += 2; }
                if (*s >= lo && *s <= hi) ok = 1;
            }
            if (*q != ']') { if (*s != '[') return 0; p++; s++; continue; }
            if (ok == neg) return 0;
            p = q + 1; s++;
            continue;
        }
        if (*p == '\\' && p[1]) p++;
        if (*p == '/' && *s == '/') { while (*p == '/') p++; while (*s == '/') s++; continue; }
        if (*p != *s) return 0;
        p++; s++;
    }
}
static int pathmatch(const char *p, const char *s, int no_start, int no_end) {
    while (p[0] == '.' && p[1] == '/') p += 2;
    while (s[0] == '.' && s[1] == '/') s += 2;
    if (*p == '/' && *s != '/') return 0;
    if (glob(p, s, no_end)) return 1;
    if (no_start) for (const char *q = s; *q; q++) if (*q == '/' && glob(p, q + 1, no_end)) return 1;
    return 0;
}
int archive_match_path_excluded(archive *a, archive_entry *e) {
    if (!a || !e || !e->path.s) return 0;
    for (mpat *x = a->exc; x; x = x->next) if (pathmatch(x->p, e->path.s, 1, 1)) { x->matched++; return 1; }
    if (!a->inc) return 0;
    for (mpat *x = a->inc; x; x = x->next) if (pathmatch(x->p, e->path.s, 0, a->recursion)) { x->matched++; return 0; }
    return 1;
}
int archive_match_path_unmatched_inclusions(archive *a) { int n = 0; for (mpat *x = a ? a->inc : 0; x; x = x->next) if (!x->matched) n++; if (a) a->uit = 0; return n; }
int archive_match_path_unmatched_inclusions_next(archive *a, const char **p) {
    if (!a) return ARCHIVE_FATAL;
    mpat *x = a->uit ? a->uit->next : a->inc;
    while (x && x->matched) x = x->next;
    a->uit = x;
    if (!x) { if (p) *p = 0; a->uit = 0; return ARCHIVE_EOF; }
    if (p) *p = x->p;
    return ARCHIVE_OK;
}
static la_wchar *unm_w;
int archive_match_path_unmatched_inclusions_next_w(archive *a, const la_wchar **p) {
    const char *s;
    int r = archive_match_path_unmatched_inclusions_next(a, &s);
    free(unm_w); unm_w = r == ARCHIVE_OK ? u8_to_w(s) : 0;
    if (p) *p = unm_w;
    return r;
}
#define M_MTIME 0x100
#define M_CTIME 0x200
#define M_NEWER 1
#define M_OLDER 2
#define M_EQUAL 0x10
int archive_match_include_time(archive *a, int flag, i64 sec, long ns) {
    if (!a) return ARCHIVE_FATAL;
    if (!(flag & (M_MTIME | M_CTIME)) || !(flag & (M_NEWER | M_OLDER | M_EQUAL))) { a_err(a, E_INVAL, "Invalid time flag"); return ARCHIVE_FAILED; }
    mtime_c *t = calloc(1, sizeof *t);
    if (!t) return ARCHIVE_FATAL;
    t->flag = flag; t->sec = sec; t->ns = ns; t->next = a->times; a->times = t;
    return ARCHIVE_OK;
}
/* data: "@segundos", "AAAA-MM-DD[ HH:MM[:SS]]" ou "AAAA/MM/DD..." (UTC) */
static int parse_date(const char *s, i64 *out) {
    if (!s) return -1;
    while (*s == ' ') s++;
    if (*s == '@') { char *e; *out = strtoll(s + 1, &e, 10); return 0; }
    int y, mo, d, h = 0, mi = 0, se = 0;
    char *e;
    y = (int)strtol(s, &e, 10); if (*e != '-' && *e != '/') return -1;
    mo = (int)strtol(e + 1, &e, 10); if (*e != '-' && *e != '/') return -1;
    d = (int)strtol(e + 1, &e, 10);
    if (*e == ' ' || *e == 'T') {
        h = (int)strtol(e + 1, &e, 10);
        if (*e == ':') { mi = (int)strtol(e + 1, &e, 10); if (*e == ':') se = (int)strtol(e + 1, &e, 10); }
    }
    if (mo < 1 || mo > 12 || d < 1 || d > 31) return -1;
    int yy = y - (mo <= 2), era = yy / 400, yoe = yy - era * 400, mp = (mo + 9) % 12, doy = (153 * mp + 2) / 5 + d - 1;
    i64 days = (i64)era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    *out = days * 86400 + h * 3600 + mi * 60 + se;
    return 0;
}
int archive_match_include_date(archive *a, int flag, const char *s) {
    i64 t;
    if (parse_date(s, &t)) { a_err(a, E_INVAL, "invalid date string"); return ARCHIVE_FAILED; }
    return archive_match_include_time(a, flag, t, 0);
}
int archive_match_include_date_w(archive *a, int flag, const la_wchar *w) { char *s = w_to_u8(w); int r = archive_match_include_date(a, flag, s); free(s); return r; }
int archive_match_include_file_time(archive *a, int flag, const char *p) {
    u8 st[144];
    if (!p || stat(p, st)) { a_err(a, cx_errno, "Failed to stat()"); return ARCHIVE_FAILED; }
    if (flag & M_MTIME) archive_match_include_time(a, (flag & ~M_CTIME), ST_TS(st, 48), (long)ST_TS(st, 56));
    if (flag & M_CTIME) archive_match_include_time(a, (flag & ~M_MTIME), ST_TS(st, 64), (long)ST_TS(st, 72));
    return ARCHIVE_OK;
}
int archive_match_include_file_time_w(archive *a, int flag, const la_wchar *w) { char *s = w_to_u8(w); int r = archive_match_include_file_time(a, flag, s); free(s); return r; }
static int tcmp(i64 s1, long n1, i64 s2, long n2) { return s1 < s2 ? -1 : s1 > s2 ? 1 : n1 < n2 ? -1 : n1 > n2 ? 1 : 0; }
int archive_match_exclude_entry(archive *a, int flag, archive_entry *e) {
    if (!a || !e || !e->path.s) return ARCHIVE_FAILED;
    mexent *x = calloc(1, sizeof *x);
    if (!x) return ARCHIVE_FATAL;
    x->path = strdup(e->path.s); x->flag = flag; x->mt = e->mt; x->mtn = e->mtn; x->ct = e->ct; x->ctn = e->ctn;
    x->next = a->mex; a->mex = x;
    return ARCHIVE_OK;
}
int archive_match_time_excluded(archive *a, archive_entry *e) {
    if (!a || !e) return 0;
    for (mtime_c *t = a->times; t; t = t->next) {
        int c = (t->flag & M_MTIME) ? tcmp(e->mt, e->mtn, t->sec, t->ns) : tcmp(e->ct, e->ctn, t->sec, t->ns);
        int ok = (c > 0 && (t->flag & M_NEWER)) || (c < 0 && (t->flag & M_OLDER)) || (c == 0 && (t->flag & M_EQUAL));
        if (!ok) return 1;
    }
    for (mexent *x = a->mex; x; x = x->next) {
        if (!e->path.s || strcmp(x->path, e->path.s)) continue;
        int c = (x->flag & M_MTIME) ? tcmp(e->mt, e->mtn, x->mt, x->mtn) : tcmp(e->ct, e->ctn, x->ct, x->ctn);
        int ok = (c > 0 && (x->flag & M_NEWER)) || (c < 0 && (x->flag & M_OLDER)) || (c == 0 && (x->flag & M_EQUAL));
        if (!ok) return 1;
    }
    return 0;
}
static int add_id(i64 **l, int *n, i64 v) { i64 *g = realloc(*l, sizeof *g * (size_t)(*n + 1)); if (!g) return ARCHIVE_FATAL; *l = g; g[(*n)++] = v; return ARCHIVE_OK; }
static int add_nm(char ***l, int *n, const char *v) { char **g = realloc(*l, sizeof *g * (size_t)(*n + 1)); if (!g || !v) return ARCHIVE_FATAL; *l = g; g[(*n)++] = strdup(v); return ARCHIVE_OK; }
int archive_match_include_uid(archive *a, i64 v) { return a ? add_id(&a->uids, &a->nuids, v) : ARCHIVE_FATAL; }
int archive_match_include_gid(archive *a, i64 v) { return a ? add_id(&a->gids, &a->ngids, v) : ARCHIVE_FATAL; }
int archive_match_include_uname(archive *a, const char *v) { return a ? add_nm(&a->unames, &a->nun, v) : ARCHIVE_FATAL; }
int archive_match_include_gname(archive *a, const char *v) { return a ? add_nm(&a->gnames, &a->ngn, v) : ARCHIVE_FATAL; }
int archive_match_include_uname_w(archive *a, const la_wchar *w) { char *s = w_to_u8(w); int r = archive_match_include_uname(a, s); free(s); return r; }
int archive_match_include_gname_w(archive *a, const la_wchar *w) { char *s = w_to_u8(w); int r = archive_match_include_gname(a, s); free(s); return r; }
int archive_match_owner_excluded(archive *a, archive_entry *e) {
    if (!a || !e) return 0;
    if (a->nuids) { int ok = 0; for (int i = 0; i < a->nuids; i++) if (a->uids[i] == e->uid) ok = 1; if (!ok) return 1; }
    if (a->ngids) { int ok = 0; for (int i = 0; i < a->ngids; i++) if (a->gids[i] == e->gid) ok = 1; if (!ok) return 1; }
    if (a->nun) { int ok = 0; for (int i = 0; i < a->nun; i++) if (e->uname.s && !strcmp(a->unames[i], e->uname.s)) ok = 1; if (!ok) return 1; }
    if (a->ngn) { int ok = 0; for (int i = 0; i < a->ngn; i++) if (e->gname.s && !strcmp(a->gnames[i], e->gname.s)) ok = 1; if (!ok) return 1; }
    return 0;
}
int archive_match_excluded(archive *a, archive_entry *e) {
    return archive_match_path_excluded(a, e) || archive_match_time_excluded(a, e) || archive_match_owner_excluded(a, e);
}

/* ================================================================ genéricos */
int archive_free(archive *a) {
    if (!a) return ARCHIVE_OK;
    if (a->kind == K_WRITE || a->kind == K_WDISK) return archive_write_free(a);
    return archive_read_free(a);
}
static int cmpstr(const void *x, const void *y) { return strcmp(*(char *const *)x, *(char *const *)y); }
int archive_utility_string_sort(char **s) {
    if (!s) return ARCHIVE_FAILED;
    size_t n = 0;
    while (s[n]) n++;
    for (size_t i = 1; i < n; i++) {                /* inserção: estável e sem qsort */
        char *v = s[i];
        size_t j = i;
        while (j > 0 && cmpstr(&s[j - 1], &v) > 0) { s[j] = s[j - 1]; j--; }
        s[j] = v;
    }
    return ARCHIVE_OK;
}
