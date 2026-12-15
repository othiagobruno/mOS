/*
 * mOS — teste de host de userland/libsystem/libarchive_mos.c (símbolos com prefixo mos_). Rodar: tools/libarchive_mos_test.sh
 *
 * 1. Matriz de formatos: o mesmo conjunto de entradas (pasta, arquivo, nome de 150+ caracteres, link simbólico, hard link,
 *    xattr, arquivo de 300 KB) escrito em tar pax/ustar/gnutar/v7, zip, cpio newc/odc, ar BSD/SVR4, com os filtros
 *    gzip/bzip2/xz/lzma/lz4, e relido. No macOS cada combinação roda nos quatro sentidos contra o
 *    /usr/lib/libarchive.2.dylib (mOS->mOS, mOS->sistema, sistema->mOS, sistema->sistema).
 * 2. Ferramentas do host: o tar/zip/unzip/ditto/cpio leem o que o mOS escreve e o mOS lê o que elas escrevem
 *    (zip com __MACOSX do ditto, zip por pipe com descritor de dados lido sem seek).
 * 3. Disco: archive_write_disk (modo, data, link, hard link, xattr, SECURE_NODOTDOT, NO_OVERWRITE) e
 *    archive_read_disk (percorre a árvore) e archive_match.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <zlib.h>
#include <sys/stat.h>
#include <sys/time.h>
#ifndef __APPLE__
/* CommonCrypto do macOS (hash do xar): no Linux, o SHA-1/MD5 da libcrypto; os contextos cabem no cc_ctx de 128 B */
#define OPENSSL_SUPPRESS_DEPRECATED
#include <openssl/sha.h>
#include <openssl/md5.h>
int CC_SHA1_Init(void *c) { return SHA1_Init(c); }
int CC_SHA1_Update(void *c, const void *d, unsigned n) { return SHA1_Update(c, d, n); }
int CC_SHA1_Final(unsigned char *md, void *c) { return SHA1_Final(md, c); }
int CC_MD5_Init(void *c) { return MD5_Init(c); }
int CC_MD5_Update(void *c, const void *d, unsigned n) { return MD5_Update(c, d, n); }
int CC_MD5_Final(unsigned char *md, void *c) { return MD5_Final(md, c); }
#endif
#ifdef __APPLE__
#include <dlfcn.h>
#include <sys/xattr.h>
#endif

/* ------------------------------------------------------------------ shims: o código do libSystem fala a ABI do macOS */
int open(const char *path, int flags, ...) {
    va_list ap; va_start(ap, flags); int mode = va_arg(ap, int); va_end(ap);
    int h = flags & 3;
    if (flags & 0x200) h |= O_CREAT;
    if (flags & 0x400) h |= O_TRUNC;
    if (flags & 0x800) h |= O_EXCL;
    if (flags & 0x8) h |= O_APPEND;
    if (flags & 0x100) h |= O_NOFOLLOW;
    return openat(AT_FDCWD, path, h, mode);   /* o open do host está encoberto por este */
}
/* deflate cru do libSystem (compression_z.c), aqui pela zlib do host */
int cz_raw_begin(z_stream *z, int encode) {
    memset(z, 0, sizeof *z);
    return (encode ? deflateInit2(z, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) : inflateInit2(z, -15)) == Z_OK;
}
void cz_raw_end(z_stream *z, int encode) { if (encode) deflateEnd(z); else inflateEnd(z); }
size_t cz_raw_buffer(unsigned char *dst, size_t dn, const unsigned char *src, size_t sn, int encode) {
    z_stream z;
    if (!cz_raw_begin(&z, encode)) return 0;
    z.next_in = (unsigned char *)src; z.avail_in = (unsigned)sn; z.next_out = dst; z.avail_out = (unsigned)dn;
    int r = encode ? deflate(&z, Z_FINISH) : inflate(&z, Z_FINISH);
    size_t n = z.total_out;
    cz_raw_end(&z, encode);
    return r == Z_STREAM_END ? n : 0;
}
#ifdef SEM_LZMA
/* host sem liblzma: os filtros xz/lzma falham e o teste pula essas combinações */
int lzma_easy_encoder(void *s, unsigned p, int c) { return 11; }
int lzma_stream_decoder(void *s, unsigned long long m, unsigned f) { return 11; }
int lzma_alone_decoder(void *s, unsigned long long m) { return 11; }
int lzma_lzip_decoder(void *s, unsigned long long m, unsigned f) { return 11; }
int lzma_alone_encoder(void *s, const void *o) { return 11; }
int lzma_lzma_preset(void *o, unsigned p) { return 1; }
int lzma_code(void *s, int a) { return 11; }
void lzma_end(void *s) {}
#endif
#ifndef __APPLE__
/* Linux: errno, struct stat e dirent no formato do macOS; chflags não existe (o .sh renomeia as referências do objeto) */
int *__error(void) { extern int *__errno_location(void); return __errno_location(); }
static void st_mac(const struct stat *s, unsigned char *m) {
    memset(m, 0, 144);
    *(int *)(m + 0) = (int)s->st_dev; *(unsigned short *)(m + 4) = (unsigned short)s->st_mode;
    *(unsigned short *)(m + 6) = (unsigned short)s->st_nlink; *(unsigned long long *)(m + 8) = s->st_ino;
    *(unsigned *)(m + 16) = s->st_uid; *(unsigned *)(m + 20) = s->st_gid; *(int *)(m + 24) = (int)s->st_rdev;
    *(long long *)(m + 32) = s->st_atim.tv_sec; *(long long *)(m + 40) = s->st_atim.tv_nsec;
    *(long long *)(m + 48) = s->st_mtim.tv_sec; *(long long *)(m + 56) = s->st_mtim.tv_nsec;
    *(long long *)(m + 64) = s->st_ctim.tv_sec; *(long long *)(m + 72) = s->st_ctim.tv_nsec;
    *(long long *)(m + 80) = s->st_mtim.tv_sec; *(long long *)(m + 88) = s->st_mtim.tv_nsec;
    *(long long *)(m + 96) = s->st_size; *(long long *)(m + 104) = s->st_blocks; *(int *)(m + 112) = (int)s->st_blksize;
}
int mos_stat_mac(const char *p, struct stat *o) { struct stat s; int r = stat(p, &s); if (!r) st_mac(&s, (unsigned char *)o); return r; }
int mos_lstat_mac(const char *p, struct stat *o) { struct stat s; int r = lstat(p, &s); if (!r) st_mac(&s, (unsigned char *)o); return r; }
int mos_fstat_mac(int fd, struct stat *o) { struct stat s; int r = fstat(fd, &s); if (!r) st_mac(&s, (unsigned char *)o); return r; }
int mos_lchflags_mac(const char *p, unsigned f) { return 0; }
int mos_fchflags_mac(int fd, unsigned f) { return 0; }
static unsigned char mac_dirent[21 + 1024];
void *mos_readdir_mac(DIR *d) {
    struct dirent *e = readdir(d);
    if (!e) return 0;
    memset(mac_dirent, 0, sizeof mac_dirent);
    mac_dirent[20] = e->d_type;
    snprintf((char *)mac_dirent + 21, 1024, "%s", e->d_name);
    return mac_dirent;
}
#endif

/* ------------------------------------------------------------------ as duas implementações atrás da mesma tabela */
typedef struct archive archive;
typedef struct archive_entry archive_entry;
typedef struct {
    const char *nome;
    archive *(*write_new)(void);
    int (*write_set_format)(archive *, int);
    int (*write_add_filter)(archive *, int);
    int (*write_open_memory)(archive *, void *, size_t, size_t *);
    int (*write_header)(archive *, archive_entry *);
    long (*write_data)(archive *, const void *, size_t);
    int (*write_close)(archive *);
    int (*write_free)(archive *);
    archive_entry *(*entry_new)(void);
    void (*entry_free)(archive_entry *);
    archive_entry *(*entry_clear)(archive_entry *);
    void (*set_pathname)(archive_entry *, const char *);
    void (*set_size)(archive_entry *, long long);
    void (*set_filetype)(archive_entry *, unsigned);
    void (*set_perm)(archive_entry *, unsigned);
    void (*set_symlink)(archive_entry *, const char *);
    void (*set_hardlink)(archive_entry *, const char *);
    void (*set_mtime)(archive_entry *, long long, long);
    void (*set_uid)(archive_entry *, long long);
    void (*set_gid)(archive_entry *, long long);
    void (*set_uname)(archive_entry *, const char *);
    void (*xattr_add)(archive_entry *, const char *, const void *, size_t);
    const char *(*pathname)(archive_entry *);
    long long (*size)(archive_entry *);
    unsigned (*filetype)(archive_entry *);
    unsigned (*perm)(archive_entry *);
    const char *(*symlink)(archive_entry *);
    const char *(*hardlink)(archive_entry *);
    long long (*mtime)(archive_entry *);
    long long (*uid)(archive_entry *);
    const char *(*uname)(archive_entry *);
    int (*xattr_reset)(archive_entry *);
    int (*xattr_next)(archive_entry *, const char **, const void **, size_t *);
    const void *(*mac_metadata)(archive_entry *, size_t *);
    archive *(*read_new)(void);
    int (*read_support_filter_all)(archive *);
    int (*read_support_format_all)(archive *);
    int (*read_open_memory)(archive *, const void *, size_t);
    int (*read_open)(archive *, void *, void *, long (*)(archive *, void *, const void **), void *);
    int (*read_open_filename)(archive *, const char *, size_t);
    int (*read_next_header)(archive *, archive_entry **);
    long (*read_data)(archive *, void *, size_t);
    int (*read_free)(archive *);
    const char *(*error_string)(archive *);
    int (*filter_code)(archive *, int);
    int (*format)(archive *);
    int (*write_set_format_by_name)(archive *, const char *);
} impl;

#define DECL(ret, nm, args) ret mos_archive_##nm args;
DECL(archive *, write_new, (void)) DECL(int, write_set_format, (archive *, int)) DECL(int, write_add_filter, (archive *, int))
DECL(int, write_open_memory, (archive *, void *, size_t, size_t *)) DECL(int, write_header, (archive *, archive_entry *))
DECL(long, write_data, (archive *, const void *, size_t)) DECL(int, write_close, (archive *)) DECL(int, write_free, (archive *))
DECL(archive_entry *, entry_new, (void)) DECL(void, entry_free, (archive_entry *)) DECL(archive_entry *, entry_clear, (archive_entry *))
DECL(void, entry_set_pathname, (archive_entry *, const char *)) DECL(void, entry_set_size, (archive_entry *, long long))
DECL(void, entry_set_filetype, (archive_entry *, unsigned)) DECL(void, entry_set_perm, (archive_entry *, unsigned))
DECL(void, entry_set_symlink, (archive_entry *, const char *)) DECL(void, entry_set_hardlink, (archive_entry *, const char *))
DECL(void, entry_set_mtime, (archive_entry *, long long, long)) DECL(void, entry_set_uid, (archive_entry *, long long))
DECL(void, entry_set_gid, (archive_entry *, long long)) DECL(void, entry_set_uname, (archive_entry *, const char *))
DECL(void, entry_xattr_add_entry, (archive_entry *, const char *, const void *, size_t))
DECL(const char *, entry_pathname, (archive_entry *)) DECL(long long, entry_size, (archive_entry *))
DECL(unsigned, entry_filetype, (archive_entry *)) DECL(unsigned, entry_perm, (archive_entry *))
DECL(const char *, entry_symlink, (archive_entry *)) DECL(const char *, entry_hardlink, (archive_entry *))
DECL(long long, entry_mtime, (archive_entry *)) DECL(long long, entry_uid, (archive_entry *)) DECL(const char *, entry_uname, (archive_entry *))
DECL(int, entry_xattr_reset, (archive_entry *)) DECL(int, entry_xattr_next, (archive_entry *, const char **, const void **, size_t *))
DECL(const void *, entry_mac_metadata, (archive_entry *, size_t *))
DECL(archive *, read_new, (void)) DECL(int, read_support_filter_all, (archive *)) DECL(int, read_support_format_all, (archive *))
DECL(int, read_open_memory, (archive *, const void *, size_t))
DECL(int, read_open, (archive *, void *, void *, long (*)(archive *, void *, const void **), void *))
DECL(int, read_open_filename, (archive *, const char *, size_t)) DECL(int, read_next_header, (archive *, archive_entry **))
DECL(long, read_data, (archive *, void *, size_t)) DECL(int, read_free, (archive *)) DECL(const char *, error_string, (archive *))
DECL(int, filter_code, (archive *, int)) DECL(int, format, (archive *))
/* outras funções usadas direto */
DECL(int, read_extract, (archive *, archive_entry *, int)) DECL(int, write_open_filename, (archive *, const char *))
DECL(archive *, write_disk_new, (void)) DECL(int, write_disk_set_options, (archive *, int))
DECL(int, write_finish_entry, (archive *)) DECL(archive *, read_disk_new, (void)) DECL(int, read_disk_open, (archive *, const char *))
DECL(int, read_disk_descend, (archive *)) DECL(int, read_disk_set_standard_lookup, (archive *))
DECL(archive *, match_new, (void)) DECL(int, match_include_pattern, (archive *, const char *))
DECL(int, match_exclude_pattern, (archive *, const char *)) DECL(int, match_path_excluded, (archive *, archive_entry *))
DECL(int, match_free, (archive *)) DECL(int, match_path_unmatched_inclusions, (archive *))
DECL(int, read_data_block, (archive *, const void **, size_t *, long long *)) DECL(int, read_support_format_raw, (archive *))
DECL(int, read_support_filter_none, (archive *)) DECL(const char *, version_string, (void))
DECL(int, write_set_format_by_name, (archive *, const char *)) DECL(int, entry_xattr_count, (archive_entry *))
DECL(const char *, entry_strmode, (archive_entry *)) DECL(void, entry_set_mode, (archive_entry *, unsigned))
DECL(int, entry_acl_from_text, (archive_entry *, const char *, int)) DECL(char *, entry_acl_to_text, (archive_entry *, long *, int))
DECL(const char *, entry_copy_fflags_text, (archive_entry *, const char *)) DECL(const char *, entry_fflags_text, (archive_entry *))
DECL(int, write_disk_set_quarantine, (archive *, const void *)) DECL(int, read_next_header2, (archive *, archive_entry *))

static impl mos = {
    "mOS", mos_archive_write_new, mos_archive_write_set_format, mos_archive_write_add_filter, mos_archive_write_open_memory,
    mos_archive_write_header, mos_archive_write_data, mos_archive_write_close, mos_archive_write_free,
    mos_archive_entry_new, mos_archive_entry_free, mos_archive_entry_clear, mos_archive_entry_set_pathname, mos_archive_entry_set_size,
    mos_archive_entry_set_filetype, mos_archive_entry_set_perm, mos_archive_entry_set_symlink, mos_archive_entry_set_hardlink,
    mos_archive_entry_set_mtime, mos_archive_entry_set_uid, mos_archive_entry_set_gid, mos_archive_entry_set_uname,
    mos_archive_entry_xattr_add_entry, mos_archive_entry_pathname, mos_archive_entry_size, mos_archive_entry_filetype,
    mos_archive_entry_perm, mos_archive_entry_symlink, mos_archive_entry_hardlink, mos_archive_entry_mtime, mos_archive_entry_uid,
    mos_archive_entry_uname, mos_archive_entry_xattr_reset, mos_archive_entry_xattr_next, mos_archive_entry_mac_metadata,
    mos_archive_read_new, mos_archive_read_support_filter_all, mos_archive_read_support_format_all, mos_archive_read_open_memory,
    mos_archive_read_open, mos_archive_read_open_filename, mos_archive_read_next_header, mos_archive_read_data, mos_archive_read_free,
    mos_archive_error_string, mos_archive_filter_code, mos_archive_format, mos_archive_write_set_format_by_name,
};
static impl sys;
static int have_sys;
#ifdef __APPLE__
static void load_sys(void) {
    void *h = dlopen("/usr/lib/libarchive.2.dylib", RTLD_NOW | RTLD_LOCAL);
    if (!h) return;
    const char *n[] = {"write_new", "write_set_format", "write_add_filter", "write_open_memory", "write_header", "write_data",
                       "write_close", "write_free", "entry_new", "entry_free", "entry_clear", "entry_set_pathname", "entry_set_size",
                       "entry_set_filetype", "entry_set_perm", "entry_set_symlink", "entry_set_hardlink", "entry_set_mtime",
                       "entry_set_uid", "entry_set_gid", "entry_set_uname", "entry_xattr_add_entry", "entry_pathname", "entry_size",
                       "entry_filetype", "entry_perm", "entry_symlink", "entry_hardlink", "entry_mtime", "entry_uid", "entry_uname",
                       "entry_xattr_reset", "entry_xattr_next", "entry_mac_metadata", "read_new", "read_support_filter_all",
                       "read_support_format_all", "read_open_memory", "read_open", "read_open_filename", "read_next_header",
                       "read_data", "read_free", "error_string", "filter_code", "format", "write_set_format_by_name"};
    void **slot = (void **)&sys.write_new;
    for (unsigned i = 0; i < sizeof n / sizeof n[0]; i++) {
        char s[96];
        snprintf(s, sizeof s, "archive_%s", n[i]);
        slot[i] = dlsym(h, s);
        if (!slot[i]) { printf("  sem %s no libarchive do sistema\n", s); return; }
    }
    sys.nome = "sistema";
    have_sys = 1;
}
#endif

static int fails, total, skipped;
#define CK(c, ...) do { total++; if (!(c)) { fails++; printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ------------------------------------------------------------------ conjunto de entradas */
static unsigned char big[300000];
static char longname[200];
enum { WANT_LONG = 1, WANT_SYM = 2, WANT_HARD = 4, WANT_XATTR = 8, WANT_DIR = 16, SHORT_NAMES = 32, WANT_OWNER = 64, ZIP_STREAM = 128, SYS_XAR = 256 };
/* SYS_XAR: o leitor de xar do libarchive do sistema entrega os 4 bytes do adler32 depois dos dados no read_data
   (inclusive nos xar que ele mesmo escreve); o tamanho da entrada está certo e o bsdtar -x grava o arquivo certo */
/* zip lido sem seek: o cabeçalho local não tem os atributos externos (modo, link simbólico), nem no libarchive */
static unsigned cksum(const void *p, size_t n) { return (unsigned)crc32(0, p, (unsigned)n); }

static long long T0 = 1700000000;
static int write_set(impl *I, int fmt, int filt, unsigned flags, unsigned char *buf, size_t cap, size_t *used, char *err) {
    archive *a = I->write_new();
    if ((fmt & 0xff0000) == 0x70000 ? I->write_set_format_by_name(a, fmt == 0x70002 ? "arbsd" : "argnu") : I->write_set_format(a, fmt)) { snprintf(err, 200, "set_format: %s", I->error_string(a)); I->write_free(a); return -1; }
    if (filt && I->write_add_filter(a, filt)) { snprintf(err, 200, "add_filter: %s", I->error_string(a)); I->write_free(a); return -1; }
    if (I->write_open_memory(a, buf, cap, used)) { snprintf(err, 200, "open_memory: %s", I->error_string(a)); I->write_free(a); return -1; }
    archive_entry *e = I->entry_new();
    int r = 0;
#define ENT(path, type, perm, sz) do { I->entry_clear(e); I->set_pathname(e, path); I->set_filetype(e, type); I->set_perm(e, perm); \
        I->set_mtime(e, T0, 0); if (flags & WANT_OWNER) { I->set_uid(e, 501); I->set_gid(e, 20); I->set_uname(e, "mosuser"); } \
        if ((sz) >= 0) I->set_size(e, sz); } while (0)
#define HDR() do { int k = I->write_header(a, e); if (k) { snprintf(err, 200, "header %s: %d %s", I->pathname(e), k, I->error_string(a)); r = -1; goto out; } } while (0)
    const char *txt = "olá, libarchive do mOS\n";
    if (flags & WANT_DIR) { ENT("d", 0040000, 0755, 0); HDR(); }
    ENT(flags & SHORT_NAMES ? "a.txt" : "d/a.txt", 0100000, 0644, (long long)strlen(txt));
    if (flags & WANT_XATTR) I->xattr_add(e, "user.mos.teste", "valor\0bin", 9);
    HDR();
    I->write_data(a, txt, strlen(txt));
    if (flags & WANT_LONG) { ENT(longname, 0100000, 0600, 3); HDR(); I->write_data(a, "xyz", 3); }
    if (flags & WANT_SYM) { ENT("d/ln", 0120000, 0755, 0); I->set_symlink(e, "a.txt"); HDR(); }
    if (flags & WANT_HARD) { ENT("d/hl", 0100000, 0644, 0); I->set_hardlink(e, "d/a.txt"); HDR(); }
    ENT(flags & SHORT_NAMES ? "grande.bin" : "d/grande.bin", 0100000, 0640, (long long)sizeof big);
    HDR();
    for (size_t off = 0; off < sizeof big; off += 7000) {
        size_t n = sizeof big - off < 7000 ? sizeof big - off : 7000;
        if (I->write_data(a, big + off, n) != (long)n) { snprintf(err, 200, "write_data: %s", I->error_string(a)); r = -1; goto out; }
    }
    if (I->write_close(a)) { snprintf(err, 200, "close: %s", I->error_string(a)); r = -1; }
out:
    I->entry_free(e);
    I->write_free(a);
    return r;
#undef ENT
#undef HDR
}

/* leitor por callback em pedaços de 1000 bytes, sem seek */
typedef struct { const unsigned char *p; size_t n, pos; } memsrc;
static long mem_read(archive *a, void *ud, const void **buf) {
    memsrc *m = ud;
    size_t k = m->n - m->pos;
    if (k > 1000) k = 1000;
    *buf = m->p + m->pos;
    m->pos += k;
    return (long)k;
}

static int check_set(impl *I, const unsigned char *buf, size_t n, unsigned flags, int stream, char *err) {
    archive *a = I->read_new();
    I->read_support_filter_all(a); I->read_support_format_all(a);
    memsrc ms = {buf, n, 0};
    int r = stream ? I->read_open(a, &ms, 0, mem_read, 0) : I->read_open_memory(a, buf, n);
    if (r) { snprintf(err, 200, "open: %s", I->error_string(a)); I->read_free(a); return -1; }
    archive_entry *e;
    int seen = 0, want = 2 + !!(flags & WANT_DIR) + !!(flags & WANT_LONG) + !!(flags & WANT_SYM) + !!(flags & WANT_HARD);
    static unsigned char got[sizeof big + 16];
    int ret = 0;
    while ((r = I->read_next_header(a, &e)) == 0 || r == -20) {
        const char *p = I->pathname(e);
        char name[300];
        snprintf(name, sizeof name, "%s", p ? p : "");
        size_t l = strlen(name);
        if (l > 1 && name[l - 1] == '/') name[--l] = 0;
        if (!strcmp(name, "/") || !strncmp(name, "__.SYMDEF", 9)) continue;   /* tabela de símbolos do ar */
        seen++;
        size_t k = 0;
        long x;
        while (k < sizeof got && (x = I->read_data(a, got + k, sizeof got - k)) > 0) k += (size_t)x;
        if ((flags & SYS_XAR) && I == &sys && I->size(e) >= 0 && k > (size_t)I->size(e)) k = (size_t)I->size(e);
        if (x < 0 && !(I->hardlink(e) && x == -30)) { snprintf(err, 200, "read_data(%s): %s", name, I->error_string(a)); ret = -1; break; }
        if ((flags & WANT_OWNER) && I->uid(e) != 501) { snprintf(err, 200, "%s: uid %lld", name, I->uid(e)); ret = -1; break; }
        if (I->mtime(e) != T0) { snprintf(err, 200, "%s: mtime %lld", name, I->mtime(e)); ret = -1; break; }
        if (!strcmp(name, "d")) {
            if (I->filetype(e) != 0040000) { snprintf(err, 200, "d não é pasta (%o)", I->filetype(e)); ret = -1; break; }
        } else if (!strcmp(name, "d/a.txt") || !strcmp(name, "a.txt")) {
            if (I->filetype(e) != 0100000 || k != strlen("olá, libarchive do mOS\n") || memcmp(got, "olá, libarchive do mOS\n", k) ||
                (!(flags & ZIP_STREAM) && I->perm(e) != 0644)) { snprintf(err, 200, "a.txt: tipo %o tam %zu perm %o", I->filetype(e), k, I->perm(e)); ret = -1; break; }
            if (flags & WANT_XATTR) {
                const char *xn; const void *xv; size_t xs; int ok = 0;
                I->xattr_reset(e);
                while (I->xattr_next(e, &xn, &xv, &xs) == 0) if (!strcmp(xn, "user.mos.teste") && xs == 9 && !memcmp(xv, "valor\0bin", 9)) ok = 1;
                if (!ok) { snprintf(err, 200, "xattr de a.txt não voltou"); ret = -1; break; }
            }
        } else if (!strcmp(name, longname)) {
            if (k != 3 || memcmp(got, "xyz", 3)) { snprintf(err, 200, "nome longo: tam %zu", k); ret = -1; break; }
        } else if (!strcmp(name, "d/ln")) {
            int ok = (flags & ZIP_STREAM) ? (k == 5 && !memcmp(got, "a.txt", 5)) || (I->symlink(e) && !strcmp(I->symlink(e), "a.txt"))
                                          : I->filetype(e) == 0120000 && I->symlink(e) && !strcmp(I->symlink(e), "a.txt");
            if (!ok) { snprintf(err, 200, "link simbólico"); ret = -1; break; }
        } else if (!strcmp(name, "d/hl")) {
            if (!I->hardlink(e) || strcmp(I->hardlink(e), "d/a.txt")) { snprintf(err, 200, "hard link: %s", I->hardlink(e) ? I->hardlink(e) : "(nulo)"); ret = -1; break; }
        } else if (!strcmp(name, "d/grande.bin") || !strcmp(name, "grande.bin")) {
            /* zip com descritor lido sem seek: o tamanho só se sabe no fim (o libarchive deixa a entrada sem tamanho) */
            if (k != sizeof big || cksum(got, k) != cksum(big, sizeof big) || (I->size(e) != (long long)sizeof big && !((flags & ZIP_STREAM) && !I->size(e)))) {
                snprintf(err, 200, "grande.bin: tam %zu (entrada %lld)", k, I->size(e)); ret = -1; break;
            }
        } else { snprintf(err, 200, "entrada inesperada '%s'", name); ret = -1; break; }
    }
    if (!ret && r != 1) { snprintf(err, 200, "next_header terminou com %d: %s", r, I->error_string(a)); ret = -1; }
    if (!ret && seen != want) { snprintf(err, 200, "%d entradas, esperava %d", seen, want); ret = -1; }
    I->read_free(a);
    return ret;
}

static int run(const char *cmd) { return system(cmd); }
static int have(const char *tool) { char c[200]; snprintf(c, sizeof c, "command -v %s >/dev/null 2>&1", tool); return system(c) == 0; }
static int write_file(const char *p, const void *b, size_t n) { FILE *f = fopen(p, "wb"); if (!f) return -1; fwrite(b, 1, n, f); fclose(f); return 0; }
static unsigned char *read_file(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc((size_t)l + 1);
    *n = fread(b, 1, (size_t)l, f);
    fclose(f);
    return b;
}


/* ------------------------------------------------------------------ formatos da rodada 5: árvore x/ de referência */
typedef struct { char name[300]; unsigned type, perm; long long size; unsigned crc; char link[300], hard[300]; int xattr; } tent;
static unsigned char tree_big[200000];
/* lê um arquivo com o mOS (pelo nome, buscável, ou por callback sem seek) e guarda as entradas */
static int read_tree(const char *path, int stream, tent *t, int max, char *err) {
    archive *a = mos_archive_read_new();
    mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
    size_t fn = 0;
    unsigned char *fb = stream ? read_file(path, &fn) : 0;
    memsrc ms = {fb, fn, 0};
    int r = stream ? mos_archive_read_open(a, &ms, 0, mem_read, 0) : mos_archive_read_open_filename(a, path, 10240);
    if (r) { snprintf(err, 200, "open: %s", mos_archive_error_string(a)); mos_archive_read_free(a); free(fb); return -1; }
    archive_entry *e;
    int n = 0;
    static unsigned char got[1 << 20];
    while ((r = mos_archive_read_next_header(a, &e)) == 0 || r == -20) {
        if (n == max) break;
        tent *x = &t[n++];
        memset(x, 0, sizeof *x);
        snprintf(x->name, sizeof x->name, "%s", mos_archive_entry_pathname(e));
        size_t l = strlen(x->name);
        if (l > 1 && x->name[l - 1] == '/') x->name[l - 1] = 0;
        if (!strncmp(x->name, "./", 2)) memmove(x->name, x->name + 2, strlen(x->name + 2) + 1);
        x->type = mos_archive_entry_filetype(e); x->perm = mos_archive_entry_perm(e); x->size = mos_archive_entry_size(e);
        if (mos_archive_entry_symlink(e)) snprintf(x->link, sizeof x->link, "%s", mos_archive_entry_symlink(e));
        if (mos_archive_entry_hardlink(e)) snprintf(x->hard, sizeof x->hard, "%s", mos_archive_entry_hardlink(e));
        const char *xn; const void *xv; size_t xs;
        mos_archive_entry_xattr_reset(e);
        while (mos_archive_entry_xattr_next(e, &xn, &xv, &xs) == 0) if (!strcmp(xn, "user.mos") && xs == 2 && !memcmp(xv, "v1", 2)) x->xattr = 1;
        size_t k = 0; long q;
        while (k < sizeof got && (q = mos_archive_read_data(a, got + k, sizeof got - k)) > 0) k += (size_t)q;
        if (q < 0) { snprintf(err, 200, "read_data(%s): %s", x->name, mos_archive_error_string(a)); mos_archive_read_free(a); free(fb); return -1; }
        x->crc = cksum(got, k);
        if (k != (size_t)x->size && !(x->hard[0] && !k)) { snprintf(err, 200, "%s: %zu bytes, entrada diz %lld", x->name, k, x->size); mos_archive_read_free(a); free(fb); return -1; }
    }
    if (r != 1) { snprintf(err, 200, "next_header: %d %s", r, mos_archive_error_string(a)); mos_archive_read_free(a); free(fb); return -1; }
    mos_archive_read_free(a);
    free(fb);
    return n;
}
static tent *tfind(tent *t, int n, const char *nm) { for (int i = 0; i < n; i++) if (!strcmp(t[i].name, nm)) return &t[i]; return 0; }
/* x/, x/a.txt (xattr user.mos=v1), x/hl (hard link de a.txt), x/ln -> a.txt, x/sub/, x/sub/b.bin (200000 bytes) */
static int tree_ok(tent *t, int n, int want_hard, int want_xattr, char *err) {
    tent *x = tfind(t, n, "x"), *a = tfind(t, n, "x/a.txt"), *h = tfind(t, n, "x/hl"), *l = tfind(t, n, "x/ln"), *s = tfind(t, n, "x/sub"),
         *b = tfind(t, n, "x/sub/b.bin");
    if (!x || !a || !h || !l || !s || !b) { snprintf(err, 200, "faltam entradas (%d lidas)", n); return -1; }
    if (x->type != 0040000 || s->type != 0040000) { snprintf(err, 200, "pastas com tipo errado"); return -1; }
    if (l->type != 0120000 || strcmp(l->link, "a.txt")) { snprintf(err, 200, "link simbólico: tipo %o destino '%s'", l->type, l->link); return -1; }
    if (b->type != 0100000 || b->size != (long long)sizeof tree_big || b->crc != cksum(tree_big, sizeof tree_big)) { snprintf(err, 200, "b.bin: tam %lld", b->size); return -1; }
    const char *txt = "conteudo do a\n";
    tent *orig = a->hard[0] ? h : a, *ln = a->hard[0] ? a : h;
    if (orig->size != (long long)strlen(txt) || orig->crc != cksum(txt, strlen(txt))) { snprintf(err, 200, "%s: tam %lld", orig->name, orig->size); return -1; }
    if (want_hard && strcmp(ln->hard, orig->name)) { snprintf(err, 200, "hard link %s -> '%s'", ln->name, ln->hard); return -1; }
    if (!want_hard && (ln->size != orig->size || ln->crc != orig->crc)) { snprintf(err, 200, "cópia do hard link %s", ln->name); return -1; }
    if (want_xattr && !a->xattr && !h->xattr) { snprintf(err, 200, "xattr user.mos não voltou"); return -1; }
    return 0;
}
/* a mesma árvore escrita pelo mOS no formato pedido (hard link por set_hardlink, xattr na a.txt) */
static int write_tree(const char *path, const char *fmt, int filt, char *err) {
    archive *a = mos_archive_write_new();
    if (mos_archive_write_set_format_by_name(a, fmt)) { snprintf(err, 200, "formato %s: %s", fmt, mos_archive_error_string(a)); mos_archive_write_free(a); return -1; }
    if (filt) mos_archive_write_add_filter(a, filt);
    if (mos_archive_write_open_filename(a, path)) { snprintf(err, 200, "open: %s", mos_archive_error_string(a)); mos_archive_write_free(a); return -1; }
    archive_entry *e = mos_archive_entry_new();
    const char *txt = "conteudo do a\n";
    struct { const char *n; unsigned t, p; const void *d; long long sz; const char *sym, *hard; } E[] = {
        {"x", 0040000, 0755, 0, 0, 0, 0}, {"x/a.txt", 0100000, 0644, txt, (long long)strlen(txt), 0, 0},
        {"x/hl", 0100000, 0644, 0, 0, 0, "x/a.txt"}, {"x/ln", 0120000, 0755, 0, 0, "a.txt", 0},
        {"x/sub", 0040000, 0750, 0, 0, 0, 0}, {"x/sub/b.bin", 0100000, 0600, tree_big, (long long)sizeof tree_big, 0, 0}};
    int r = 0;
    for (unsigned i = 0; i < sizeof E / sizeof E[0] && !r; i++) {
        mos_archive_entry_clear(e);
        mos_archive_entry_set_pathname(e, E[i].n); mos_archive_entry_set_filetype(e, E[i].t); mos_archive_entry_set_perm(e, E[i].p);
        mos_archive_entry_set_mtime(e, T0, 0); mos_archive_entry_set_uid(e, 501); mos_archive_entry_set_gid(e, 20);
        mos_archive_entry_set_uname(e, "mosuser");
        mos_archive_entry_set_size(e, E[i].sz);
        if (E[i].sym) mos_archive_entry_set_symlink(e, E[i].sym);
        if (E[i].hard) mos_archive_entry_set_hardlink(e, E[i].hard);
        if (i == 1) mos_archive_entry_xattr_add_entry(e, "user.mos", "v1", 2);
        if (mos_archive_write_header(a, e)) { snprintf(err, 200, "header %s: %s", E[i].n, mos_archive_error_string(a)); r = -1; break; }
        if (E[i].sz && mos_archive_write_data(a, E[i].d, (size_t)E[i].sz) != (long)E[i].sz) { snprintf(err, 200, "data %s: %s", E[i].n, mos_archive_error_string(a)); r = -1; }
    }
    if (!r && mos_archive_write_close(a)) { snprintf(err, 200, "close: %s", mos_archive_error_string(a)); r = -1; }
    mos_archive_write_free(a);
    mos_archive_entry_free(e);
    return r;
}
/* cria a árvore x/ de referência em dir/arv */
static int make_tree(const char *dir) {
    char c[2048];
    unsigned s = 99;
    for (size_t i = 0; i < sizeof tree_big; i++) { s = s * 1103515245u + 12345u; tree_big[i] = i < 60000 ? (unsigned char)(s >> 24) : (unsigned char)("arvore do mOS "[i % 14]); }
    snprintf(c, sizeof c, "cd '%s' && rm -rf arv && mkdir -p arv/x/sub && chmod 750 arv/x/sub && printf 'conteudo do a\\n' > arv/x/a.txt && ln arv/x/a.txt arv/x/hl && ln -s a.txt arv/x/ln", dir);
    if (run(c)) return -1;
    snprintf(c, sizeof c, "%s/arv/x/sub/b.bin", dir);
    if (write_file(c, tree_big, sizeof tree_big)) return -1;
#ifdef __APPLE__
    snprintf(c, sizeof c, "%s/arv/x/a.txt", dir);
    setxattr(c, "user.mos", "v1", 2, 0, 0);
#endif
    return 0;
}
static void testes_rodada5(const char *dir) {
    char cmd[4096], p[1024], err[256];
    static tent t[64];
    if (make_tree(dir)) { CK(0, "árvore de referência"); return; }
    /* ---- xar: o xar do macOS e o bsdtar escrevem, o mOS lê (pelo nome e por callback) */
    if (have("xar")) {
        static const char *comp[] = {"gzip", "bzip2", "none"};
        for (int c = 0; c < 3; c++) {
            snprintf(cmd, sizeof cmd, "cd '%s/arv' && xar -cf ../host-%s.xar --compression=%s x 2>/dev/null", dir, comp[c], comp[c]);
            CK(run(cmd) == 0, "xar -c --compression=%s do host", comp[c]);
            snprintf(p, sizeof p, "%s/host-%s.xar", dir, comp[c]);
            for (int st = 0; st < 2; st++) {
                err[0] = 0;
                int n = read_tree(p, st, t, 64, err);
                CK(n > 0 && !tree_ok(t, n, 1, 1, err), "xar do host (%s%s): o mOS lê: %s", comp[c], st ? ", callback" : "", err);
            }
        }
    } else { skipped++; printf("  pulado: sem xar no host\n"); }
#ifdef __APPLE__
    snprintf(cmd, sizeof cmd, "cd '%s/arv' && /usr/bin/bsdtar --format xar -cf ../bsdtar.xar x", dir);
    if (run(cmd) == 0) {
        snprintf(p, sizeof p, "%s/bsdtar.xar", dir);
        err[0] = 0;
        int n = read_tree(p, 0, t, 64, err);
        CK(n > 0 && !tree_ok(t, n, 1, 1, err), "xar do bsdtar: o mOS lê: %s", err);
    }
#endif
    /* o mOS escreve; o mOS, o xar e o bsdtar do host leem */
    snprintf(p, sizeof p, "%s/mos.xar", dir);
    err[0] = 0;
    CK(write_tree(p, "xar", 0, err) == 0, "mOS escreve xar: %s", err);
    for (int st = 0; st < 2; st++) {
        err[0] = 0;
        int n = read_tree(p, st, t, 64, err);
        CK(n == 6 && !tree_ok(t, n, 1, 1, err), "xar do mOS: o mOS lê%s (%d entradas): %s", st ? " por callback" : "", n, err);
    }
    if (have("xar")) {
        snprintf(cmd, sizeof cmd, "cd '%s' && rm -rf xout && mkdir xout && cd xout && xar -xf ../mos.xar >/dev/null 2>&1; cmp -s x/sub/b.bin ../arv/x/sub/b.bin"
                 " && cmp -s x/a.txt ../arv/x/a.txt && [ \"$(readlink x/ln)\" = a.txt ]"
                 " && [ \"$(xattr -p user.mos x/a.txt)\" = v1 ] && [ \"$(/usr/bin/stat -f %%Lp x/sub)\" = 750 ]", dir);
        /* o hard link fica de fora: o xar(1) do macOS não extrai hard link de xar do libarchive (nem do bsdtar do
           próprio sistema, que ele recusa inteiro com "Unable to find file") */
        CK(run(cmd) == 0, "xar do mOS: o xar -x do host extrai (dados, link, xattr, modo)");
    }
#ifdef __APPLE__
    snprintf(cmd, sizeof cmd, "cd '%s' && rm -rf bout && mkdir bout && /usr/bin/bsdtar -xf mos.xar -C bout && cmp -s bout/x/sub/b.bin arv/x/sub/b.bin"
             " && cmp -s bout/x/hl arv/x/a.txt && [ \"$(/usr/bin/stat -f %%i bout/x/a.txt)\" = \"$(/usr/bin/stat -f %%i bout/x/hl)\" ]", dir);
    CK(run(cmd) == 0, "xar do mOS: o bsdtar -x do host extrai (dados e hard link)");
#endif
    /* ---- ISO 9660: o bsdtar do host escreve (Rock Ridge + Joliet, só Joliet), o mOS lê pelo nome e por callback */
#ifdef __APPLE__
    {
        static const struct { const char *nome, *opt; int rr; } I9[] = {
            {"rock ridge", "", 1}, {"joliet", "--options iso9660:!rockridge", 0}};
        for (int i = 0; i < 2; i++) {
            snprintf(cmd, sizeof cmd, "cd '%s/arv' && /usr/bin/bsdtar --format iso9660 %s -cf ../host%d.iso x", dir, I9[i].opt, i);
            if (run(cmd)) { skipped++; printf("  pulado: o bsdtar do host não escreve iso9660 %s\n", I9[i].nome); continue; }
            snprintf(p, sizeof p, "%s/host%d.iso", dir, i);
            for (int st = 0; st < 2; st++) {
                err[0] = 0;
                int n = read_tree(p, st, t, 64, err);
                if (I9[i].rr) CK(n > 0 && !tree_ok(t, n, 1, 0, err), "iso9660 %s%s: o mOS lê: %s", I9[i].nome, st ? " (callback)" : "", err);
                else {
                    tent *a = n > 0 ? tfind(t, n, "x/a.txt") : 0, *b = n > 0 ? tfind(t, n, "x/sub/b.bin") : 0;
                    CK(a && b && a->crc == cksum("conteudo do a\n", 14) && b->size == (long long)sizeof tree_big && b->crc == cksum(tree_big, sizeof tree_big),
                       "iso9660 %s%s: o mOS lê (%d entradas): %s", I9[i].nome, st ? " (callback)" : "", n, err);
                }
            }
            if (I9[i].rr) {                         /* modo e link simbólico do Rock Ridge */
                int n = read_tree(p, 0, t, 64, err);
                tent *s2 = n > 0 ? tfind(t, n, "x/sub") : 0, *l = n > 0 ? tfind(t, n, "x/ln") : 0;
                /* o bsdtar grava com rockridge=useful: pastas r-x, como o libarchive do sistema também lê */
                CK(s2 && s2->perm == 0555 && l && l->type == 0120000, "iso9660 rock ridge: modo da pasta %o, link %o", s2 ? s2->perm : 0, l ? l->type : 0);
            }
        }
        /* nome de 240 caracteres: o NM do Rock Ridge passa para a área de continuação (CE) */
        char nm[300];
        memset(nm, 'n', 240); nm[240] = 0;
        snprintf(cmd, sizeof cmd, "cd '%s' && rm -rf arvce && mkdir -p arvce/d && printf ce > arvce/d/%s && cd arvce && /usr/bin/bsdtar --format iso9660 -cf ../ce.iso d", dir, nm);
        if (run(cmd) == 0) {
            snprintf(p, sizeof p, "%s/ce.iso", dir);
            int n = read_tree(p, 1, t, 64, err);
            char full[320];
            snprintf(full, sizeof full, "d/%s", nm);
            tent *x = n > 0 ? tfind(t, n, full) : 0;
            CK(x && x->size == 2 && x->crc == cksum("ce", 2), "iso9660 com nome de 240 caracteres (CE): %d entradas %s", n, err);
        }
        if (have("hdiutil")) {                      /* ISO + Joliet do hdiutil (outro gravador) */
            snprintf(cmd, sizeof cmd, "cd '%s' && rm -f hd.iso && hdiutil makehybrid -quiet -iso -joliet -o hd.iso arv >/dev/null 2>&1", dir);
            if (run(cmd) == 0) {
                /* o hdiutil grava o link simbólico sem SL (o libarchive do sistema também lê sem destino) */
                snprintf(p, sizeof p, "%s/hd.iso", dir);
                int n = read_tree(p, 0, t, 64, err);
                tent *b = n > 0 ? tfind(t, n, "x/sub/b.bin") : 0;
                tent *s2 = n > 0 ? tfind(t, n, "x/sub") : 0, *l = n > 0 ? tfind(t, n, "x/ln") : 0;
                CK(b && b->size == (long long)sizeof tree_big && b->crc == cksum(tree_big, sizeof tree_big) && s2 && s2->perm == 0750 && l &&
                   l->type == 0120000, "iso do hdiutil makehybrid (Joliet com Rock Ridge): o mOS lê (%d entradas): %s", n, err);
            } else { skipped++; printf("  pulado: hdiutil makehybrid falhou\n"); }
        }
    }
#endif
    /* TOC adulterado: o checksum acusa */
    {
        snprintf(p, sizeof p, "%s/mos.xar", dir);
        size_t n = 0;
        unsigned char *b = read_file(p, &n);
        if (b && n > 40) {
            b[30] ^= 0x55;                          /* dentro do TOC comprimido */
            archive *a = mos_archive_read_new();
            mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
            archive_entry *e;
            mos_archive_read_open_memory(a, b, n);
            int r = mos_archive_read_next_header(a, &e);
            CK(r == -30, "xar com o TOC adulterado: next_header %d (%s)", r, mos_archive_error_string(a));
            mos_archive_read_free(a);
        }
        free(b);
    }
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : "/tmp";
    umask(022);   /* os arquivos de entrada saem 644 como no macOS (o Ubuntu usa 002: 664 e o 7z reprovava) */
    char cmd[4096], p[1024];
    unsigned s = 12345;
    for (size_t i = 0; i < sizeof big; i++) { s = s * 1103515245u + 12345u; big[i] = i < 100000 ? (unsigned char)(s >> 24) : (unsigned char)("mOS libarchive "[i % 15]); }
    strcpy(longname, "d/");                          /* 151 caracteres: pax/ustar com prefixo, LongLink no gnutar */
    for (int i = 0; i < 6; i++) strcat(longname, "nomecomprido");
    strcat(longname, "/");
    for (int i = 0; i < 6; i++) strcat(longname, "nomecomprido");
    strcat(longname, ".txt");
#ifdef __APPLE__
    load_sys();
    printf("libarchive do sistema: %s\n", have_sys ? "carregado (matriz nos quatro sentidos)" : "ausente (só mOS->mOS)");
#endif
    /* ---------------------------------------------------------------- 1. matriz */
    static const struct { const char *nome; int fmt; unsigned flags; } F[] = {
        {"pax", 0x30002, WANT_DIR | WANT_LONG | WANT_SYM | WANT_HARD | WANT_XATTR | WANT_OWNER},
        {"paxr", 0x30003, WANT_DIR | WANT_LONG | WANT_SYM | WANT_HARD | WANT_OWNER},
        {"ustar", 0x30001, WANT_DIR | WANT_LONG | WANT_SYM | WANT_HARD | WANT_OWNER},
        {"gnutar", 0x30004, WANT_DIR | WANT_LONG | WANT_SYM | WANT_HARD | WANT_OWNER},
        {"zip", 0x50000, WANT_DIR | WANT_LONG | WANT_SYM},
        {"cpio-newc", 0x10004, WANT_DIR | WANT_LONG | WANT_SYM | WANT_OWNER},
        {"cpio-odc", 0x10001, WANT_DIR | WANT_LONG | WANT_SYM | WANT_OWNER},
        {"ar-bsd", 0x70002, SHORT_NAMES},
        {"ar-svr4", 0x70001, SHORT_NAMES},
        /* xar: sem WANT_LONG, porque o TOC é uma árvore e as pastas do nome longo viram entradas implícitas, e sem
           WANT_HARD, porque o escritor do sistema só grava hard link com nlink/ino (conferido à parte, abaixo) */
        {"xar", 0xA0000, WANT_DIR | WANT_SYM | WANT_XATTR | WANT_OWNER | SYS_XAR},
    };
    static const struct { const char *nome; int code; } FI[] = {{"", 0}, {"gzip", 1}, {"bzip2", 2}, {"xz", 6}, {"lzma", 5}, {"lz4", 13},
                                                                 {"compress", 3}, {"lzip", 9}, {"uu", 7}, {"b64encode", 15}, {"zstd", 14}};
    static unsigned char buf[4 << 20];
    impl *W[2] = {&mos, &sys}, *R[2] = {&mos, &sys};
    for (unsigned f = 0; f < sizeof F / sizeof F[0]; f++)
        for (unsigned fi = 0; fi < sizeof FI / sizeof FI[0]; fi++) {
            if (F[f].fmt == 0x50000 && fi) continue;                      /* zip já comprime */
            if ((F[f].fmt & 0xff0000) != 0x30000 && fi > 1) continue;     /* os outros formatos só com gzip */
            for (int w = 0; w < 1 + have_sys; w++) {
                size_t used = 0;
                char err[256] = {0};
                if (write_set(W[w], F[f].fmt, FI[fi].code, F[f].flags, buf, sizeof buf, &used, err)) {
                    if (w == 1) { skipped++; printf("  pulado: o sistema não escreve %s+%s (%s)\n", F[f].nome, FI[fi].nome, err); continue; }
#ifdef SEM_LZMA
                    if (FI[fi].code == 5 || FI[fi].code == 6 || FI[fi].code == 9) { skipped++; continue; }
#endif
                    CK(0, "escrever %s%s%s (%s): %s", F[f].nome, *FI[fi].nome ? "+" : "", FI[fi].nome, W[w]->nome, err);
                    continue;
                }
                for (int rr = 0; rr < 1 + have_sys; rr++)
                    for (int st = 0; st < 2; st++) {
                        err[0] = 0;
                        int k = check_set(R[rr], buf, used, F[f].flags | (st && F[f].fmt == 0x50000 ? ZIP_STREAM : 0), st, err);
                        CK(k == 0, "%s%s%s: %s escreve, %s lê%s: %s", F[f].nome, *FI[fi].nome ? "+" : "", FI[fi].nome, W[w]->nome, R[rr]->nome,
                           st ? " (callback sem seek)" : "", err);
                    }
                /* o mOS reconhece o formato e o filtro */
                archive *a = mos_archive_read_new();
                mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
                archive_entry *e;
                mos_archive_read_open_memory(a, buf, used);
                mos_archive_read_next_header(a, &e);
                int code = mos_archive_filter_code(a, 0), fm = mos_archive_format(a);
                mos_archive_read_free(a);
                /* base64 volta como uu (o leitor do libarchive é um só para os dois) */
                CK(code == (FI[fi].code == 15 ? 7 : FI[fi].code), "%s+%s (%s): filter_code %d", F[f].nome, FI[fi].nome, W[w]->nome, code);
                CK((fm & 0xff0000) == (F[f].fmt & 0xff0000), "%s (%s): format 0x%x", F[f].nome, W[w]->nome, fm);
            }
        }
    /* tar pax em memória: tamanho com bytes_in_last_block = 1 (cabeçalho + dados + 2 blocos), igual ao do sistema */
    {
        size_t u1 = 0, u2 = 0;
        static unsigned char b2[1 << 16];
        for (int w = 0; w < 1 + have_sys; w++) {
            impl *I = W[w];
            archive *a = I->write_new();
            I->write_set_format(a, 0x30003);
            I->write_open_memory(a, w ? b2 : buf, sizeof b2, w ? &u2 : &u1);
            archive_entry *e = I->entry_new();
            I->set_pathname(e, "m.bin"); I->set_filetype(e, 0100000); I->set_perm(e, 0644); I->set_size(e, 4); I->set_mtime(e, T0, 0);
            I->write_header(a, e); I->write_data(a, "\x01\x02\x03\x04", 4);
            I->write_close(a); I->write_free(a); I->entry_free(e);
        }
        CK(u1 == 2048, "tar em memória: %zu bytes (esperava 2048)", u1);
        if (have_sys) {
            CK(u1 == u2, "tar em memória: mOS %zu, sistema %zu", u1, u2);
            int diff = -1;
            for (size_t i = 0; i < u1 && i < u2; i++) if (buf[i] != b2[i]) { diff = (int)i; break; }
            CK(diff < 0, "ustar do mOS difere do libarchive do sistema no byte %d (0x%02x vs 0x%02x)", diff, diff >= 0 ? buf[diff] : 0, diff >= 0 ? b2[diff] : 0);
        }
    }
    /* formatos não suportados: erro com mensagem, sem travar */
    {
        static const unsigned char sevenz[32] = {'R', 'a', 'r', '!', 0x1a, 0x07, 0, 0};   /* RAR: sem leitor no mOS */
        archive *a = mos_archive_read_new();
        mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
        archive_entry *e;
        mos_archive_read_open_memory(a, sevenz, sizeof sevenz);
        int r = mos_archive_read_next_header(a, &e);
        CK(r == -30 && mos_archive_error_string(a) && strstr(mos_archive_error_string(a), "RAR"), "rar: %d %s", r, mos_archive_error_string(a));
        mos_archive_read_free(a);
    }
    /* raw: um .gz de um arquivo só */
    {
        size_t n = sizeof buf;
        unsigned char *gz = buf;
        z_stream z; memset(&z, 0, sizeof z);
        deflateInit2(&z, 6, Z_DEFLATED, 31, 8, Z_DEFAULT_STRATEGY);
        z.next_in = big; z.avail_in = sizeof big; z.next_out = gz; z.avail_out = (unsigned)n;
        deflate(&z, Z_FINISH); n = z.total_out; deflateEnd(&z);
        archive *a = mos_archive_read_new();
        mos_archive_read_support_filter_all(a); mos_archive_read_support_format_raw(a);
        archive_entry *e;
        mos_archive_read_open_memory(a, gz, n);
        int r = mos_archive_read_next_header(a, &e);
        static unsigned char got[sizeof big + 8];
        size_t k = 0; long x;
        while ((x = mos_archive_read_data(a, got + k, sizeof got - k)) > 0) k += (size_t)x;
        CK(r == 0 && k == sizeof big && !memcmp(got, big, k), "raw+gzip: r=%d %zu bytes", r, k);
        mos_archive_read_free(a);
    }
    /* compress (.Z), uuencode, base64 e lzip contra as ferramentas do host, em formato raw (um fluxo só) */
    {
        static const struct { const char *nome; int code; const char *tool, *enc, *dec; } T[] = {
            {"compress", 3, "compress", "compress -c", "uncompress -c"},
            {"uuencode", 7, "uuencode", "uuencode -", "uudecode -p"},
            {"base64", 15, "uuencode", "uuencode -m -", "uudecode -p"},
            {"lzip", 9, "lzip", "lzip -c", "lzip -dc"},
            {"zstd", 14, "zstd", "zstd -q -c", "zstd -q -dc"},
        };
        snprintf(p, sizeof p, "%s/plano.bin", dir);
        write_file(p, big, sizeof big);
        static unsigned char got[sizeof big + 8];
        for (unsigned t = 0; t < sizeof T / sizeof T[0]; t++) {
            if (!have(T[t].tool)) { skipped++; printf("  pulado: sem %s no host\n", T[t].tool); continue; }
#ifdef SEM_LZMA
            if (T[t].code == 9) { skipped++; continue; }
#endif
            /* o host comprime, o mOS lê */
            snprintf(cmd, sizeof cmd, "cd '%s' && %s < plano.bin > host.flt", dir, T[t].enc);
            CK(run(cmd) == 0, "%s do host", T[t].enc);
            snprintf(p, sizeof p, "%s/host.flt", dir);
            archive *a = mos_archive_read_new();
            mos_archive_read_support_filter_all(a); mos_archive_read_support_format_raw(a);
            archive_entry *e;
            int r = mos_archive_read_open_filename(a, p, 10240);
            if (!r) r = mos_archive_read_next_header(a, &e);
            size_t k = 0; long x = 0;
            while (!r && (x = mos_archive_read_data(a, got + k, sizeof got - k)) > 0) k += (size_t)x;
            int code = mos_archive_filter_code(a, 0);
            CK(!r && x == 0 && k == sizeof big && !memcmp(got, big, k) && code == (T[t].code == 15 ? 7 : T[t].code),
               "%s: o mOS lê o que o host escreve (r=%d x=%ld %zu bytes, filtro %d): %s", T[t].nome, r, x, k, code, mos_archive_error_string(a));
            mos_archive_read_free(a);
            /* o mOS comprime, o host lê */
            snprintf(p, sizeof p, "%s/mos.flt", dir);
            a = mos_archive_write_new();
            mos_archive_write_set_format_by_name(a, "raw");
            CK(mos_archive_write_add_filter(a, T[t].code) == 0, "%s: add_filter", T[t].nome);
            mos_archive_write_open_filename(a, p);
            e = mos_archive_entry_new();
            mos_archive_entry_set_pathname(e, "plano.bin"); mos_archive_entry_set_filetype(e, 0100000); mos_archive_entry_set_size(e, sizeof big);
            mos_archive_write_header(a, e);
            for (size_t off = 0; off < sizeof big; off += 9999) mos_archive_write_data(a, big + off, sizeof big - off < 9999 ? sizeof big - off : 9999);
            CK(mos_archive_write_close(a) == 0, "%s: close", T[t].nome);
            mos_archive_write_free(a); mos_archive_entry_free(e);
            snprintf(cmd, sizeof cmd, "cd '%s' && %s < mos.flt > volta.bin && cmp -s volta.bin plano.bin", dir, T[t].dec);
            CK(run(cmd) == 0, "%s: o host lê o que o mOS escreve (%s)", T[t].nome, T[t].dec);
        }
        /* .Z com CLEAR no meio (o compress do host limpa a tabela quando a taxa cai): 4 MB de dados que mudam de cara */
        if (have("compress")) {
            static unsigned char mix[4 << 20];
            unsigned s2 = 777;
            for (size_t i = 0; i < sizeof mix; i++) { s2 = s2 * 1103515245u + 12345u; mix[i] = (i / 300000) & 1 ? (unsigned char)(s2 >> 24) : (unsigned char)("abcabd"[i % 6] + (i / 300000)); }
            snprintf(p, sizeof p, "%s/mix.bin", dir);
            write_file(p, mix, sizeof mix);
            snprintf(cmd, sizeof cmd, "cd '%s' && compress -c < mix.bin > mix.Z", dir);
            CK(run(cmd) == 0, "compress do host (mix)");
            snprintf(p, sizeof p, "%s/mix.Z", dir);
            archive *a = mos_archive_read_new();
            mos_archive_read_support_filter_all(a); mos_archive_read_support_format_raw(a);
            archive_entry *e;
            int r = mos_archive_read_open_filename(a, p, 10240);
            if (!r) r = mos_archive_read_next_header(a, &e);
            static unsigned char g2[sizeof mix + 8];
            size_t k = 0; long x = 0;
            while (!r && (x = mos_archive_read_data(a, g2 + k, sizeof g2 - k)) > 0) k += (size_t)x;
            CK(!r && x == 0 && k == sizeof mix && !memcmp(g2, mix, k), "compress com CLEAR: r=%d x=%ld %zu bytes: %s", r, x, k, mos_archive_error_string(a));
            mos_archive_read_free(a);
        }
    }
    /* zstd do host em vários níveis e modos: Huffman de 1 e 4 fluxos, tabelas FSE descritas, repetidas e RLE,
       quadros seguidos, quadro pulável, sem checksum, janela grande */
    if (have("zstd")) {
        static unsigned char txt[2 << 20];
        static const char *W[] = {"arquivo", "pasta", "libarchive", "mOS", "zstd", "o", "de", "que", "volume", "bloco", "janela", "\n"};
        size_t tn = 0;
        unsigned s3 = 99;
        while (tn < sizeof txt - 16) { s3 = s3 * 1103515245u + 12345u; const char *w = W[(s3 >> 16) % 12]; size_t l = strlen(w); memcpy(txt + tn, w, l); tn += l; txt[tn++] = ' '; }
        snprintf(p, sizeof p, "%s/texto.bin", dir);
        write_file(p, txt, tn);
        static const char *M[] = {"-1", "-3", "-9", "-19", "--fast=3", "--no-check -5", "-3 --long=24", "-19 --single-thread -B65536"};
        static unsigned char g3[(4 << 20) + 16];
        for (unsigned m = 0; m < sizeof M / sizeof M[0]; m++)
            for (int src = 0; src < 3; src++) {
                const char *fn = src == 0 ? "texto.bin" : src == 1 ? "plano.bin" : "mix.bin";
                snprintf(cmd, sizeof cmd, "cd '%s' && [ -f %s ] && zstd -q -f %s -c %s > z.zst", dir, fn, M[m], fn);
                if (run(cmd)) { skipped++; continue; }
                snprintf(p, sizeof p, "%s/z.zst", dir);
                archive *a = mos_archive_read_new();
                mos_archive_read_support_filter_all(a); mos_archive_read_support_format_raw(a);
                archive_entry *e;
                int r = mos_archive_read_open_filename(a, p, 10240);
                if (!r) r = mos_archive_read_next_header(a, &e);
                size_t k = 0; long x = 0;
                while (!r && (x = mos_archive_read_data(a, g3 + k, sizeof g3 - k)) > 0) k += (size_t)x;
                snprintf(p, sizeof p, "%s/%s", dir, fn);
                size_t on = 0;
                unsigned char *orig = read_file(p, &on);
                CK(!r && x == 0 && orig && k == on && !memcmp(g3, orig, k), "zstd %s %s: r=%d x=%ld %zu de %zu bytes: %s", M[m], fn, r, x, k, on,
                   mos_archive_error_string(a));
                free(orig);
                mos_archive_read_free(a);
            }
        /* dois quadros seguidos com um quadro pulável no meio */
        snprintf(cmd, sizeof cmd, "cd '%s' && zstd -q -c plano.bin > a.zst && printf '\\120\\052\\115\\030\\003\\000\\000\\000xyz' > pula.bin && "
                 "zstd -q -c texto.bin > b.zst && cat a.zst pula.bin b.zst > ab.zst && cat plano.bin texto.bin > ab.bin", dir);
        CK(run(cmd) == 0, "montar ab.zst");
        snprintf(p, sizeof p, "%s/ab.zst", dir);
        archive *a = mos_archive_read_new();
        mos_archive_read_support_filter_all(a); mos_archive_read_support_format_raw(a);
        archive_entry *e;
        int r = mos_archive_read_open_filename(a, p, 10240);
        if (!r) r = mos_archive_read_next_header(a, &e);
        size_t k = 0; long x = 0;
        while (!r && (x = mos_archive_read_data(a, g3 + k, sizeof g3 - k)) > 0) k += (size_t)x;
        snprintf(p, sizeof p, "%s/ab.bin", dir);
        size_t on = 0;
        unsigned char *orig = read_file(p, &on);
        CK(!r && x == 0 && orig && k == on && !memcmp(g3, orig, k), "zstd em dois quadros + pulável: %zu de %zu: %s", k, on, mos_archive_error_string(a));
        free(orig);
        mos_archive_read_free(a);
        /* o mOS comprime texto: o zstd do host descomprime e o tamanho cai */
        snprintf(p, sizeof p, "%s/mos.zst", dir);
        a = mos_archive_write_new();
        mos_archive_write_set_format_by_name(a, "raw");
        mos_archive_write_add_filter(a, 14);
        mos_archive_write_open_filename(a, p);
        e = mos_archive_entry_new();
        mos_archive_entry_set_pathname(e, "texto.bin"); mos_archive_entry_set_filetype(e, 0100000); mos_archive_entry_set_size(e, (long long)tn);
        mos_archive_write_header(a, e);
        for (size_t off = 0; off < tn; off += 50000) mos_archive_write_data(a, txt + off, tn - off < 50000 ? tn - off : 50000);
        CK(mos_archive_write_close(a) == 0, "zstd texto: close");
        mos_archive_write_free(a); mos_archive_entry_free(e);
        size_t zn = 0;
        unsigned char *zz = read_file(p, &zn);
        free(zz);
        snprintf(cmd, sizeof cmd, "cd '%s' && zstd -q -dc mos.zst | cmp -s - texto.bin", dir);
        CK(run(cmd) == 0, "zstd texto: o host lê o que o mOS comprime");
        CK(zn < tn / 2, "zstd texto: %zu -> %zu bytes", tn, zn);
        printf("  zstd do mOS: texto %zu -> %zu bytes\n", tn, zn);
    }
    /* 7-Zip escrito pelo bsdtar do host em cada compressão: o mOS lê pelo arquivo (seek) e por callback sem seek */
    if (have("bsdtar") && have("zstd")) {
        snprintf(cmd, sizeof cmd, "cd '%s' && rm -rf s7 && mkdir -p s7/sub s7/vaziap && cp plano.bin texto.bin s7/ && printf 'conteudo' > s7/sub/f.txt && "
                 ": > s7/vazio && ln -s sub/f.txt s7/ln", dir);
        CK(run(cmd) == 0, "árvore do 7z");
        static const char *C[] = {"store", "deflate", "bzip2", "lzma1", "lzma2", "ppmd"};
        static unsigned char g4[(2 << 20) + 16];
        for (unsigned ci = 0; ci < sizeof C / sizeof C[0]; ci++) {
            snprintf(cmd, sizeof cmd, "cd '%s/s7' && rm -f ../t.7z && bsdtar --format 7zip --options 7zip:compression=%s -cf ../t.7z plano.bin texto.bin sub vazio vaziap ln", dir, C[ci]);
            if (run(cmd)) { skipped++; printf("  pulado: o bsdtar não escreve 7z %s\n", C[ci]); continue; }
            snprintf(p, sizeof p, "%s/t.7z", dir);
            size_t zn = 0;
            unsigned char *z7 = read_file(p, &zn);
            for (int modo = 0; modo < 2; modo++) {
                archive *a = mos_archive_read_new();
                mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
                memsrc ms = {z7, zn, 0};
                int r = modo ? mos_archive_read_open(a, &ms, 0, mem_read, 0) : mos_archive_read_open_filename(a, p, 10240);
                archive_entry *e;
                int n = 0, ok = 1, sawlink = 0, sawdir = 0, sawempty = 0;
                char why[300] = "";
                while (!r && (r = mos_archive_read_next_header(a, &e)) == 0) {
                    n++;
                    const char *nm = mos_archive_entry_pathname(e);
                    size_t k = 0; long x;
                    while ((x = mos_archive_read_data(a, g4 + k, sizeof g4 - k)) > 0) k += (size_t)x;
                    if (x < 0) { ok = 0; snprintf(why, sizeof why, "%s: %s", nm, mos_archive_error_string(a)); break; }
                    if (mos_archive_entry_mtime(e) < 1500000000) { ok = 0; snprintf(why, sizeof why, "%s: mtime %lld", nm, mos_archive_entry_mtime(e)); }
                    if (!strcmp(nm, "ln")) { sawlink = mos_archive_entry_filetype(e) == 0120000 && mos_archive_entry_symlink(e) && !strcmp(mos_archive_entry_symlink(e), "sub/f.txt"); continue; }
                    if (!strcmp(nm, "vaziap") || !strcmp(nm, "vaziap/") || !strcmp(nm, "sub") || !strcmp(nm, "sub/")) { sawdir += mos_archive_entry_filetype(e) == 0040000; continue; }
                    if (!strcmp(nm, "vazio")) { sawempty = mos_archive_entry_filetype(e) == 0100000 && k == 0; continue; }
                    char fp[1200];
                    snprintf(fp, sizeof fp, "%s/s7/%s", dir, nm);
                    size_t on = 0;
                    unsigned char *orig = read_file(fp, &on);
                    if (!orig || on != k || memcmp(orig, g4, k) || (long long)k != mos_archive_entry_size(e) || mos_archive_entry_perm(e) != 0644) {
                        ok = 0; snprintf(why, sizeof why, "%s: %zu de %zu bytes, perm %o", nm, k, on, mos_archive_entry_perm(e));
                    }
                    free(orig);
                }
                if (!strcmp(C[ci], "ppmd")) {                /* PPMd não tem decodificador no mOS: erro com mensagem, sem travar */
                    CK(r == -30 && strstr(mos_archive_error_string(a), "PPMd"), "7z ppmd: r=%d %s", r, mos_archive_error_string(a));
                    mos_archive_read_free(a);
                    continue;
                }
                CK(ok && r == 1 && n == 7 && sawlink && sawdir == 2 && sawempty && mos_archive_format(a) == 0xE0000,
                   "7z %s (%s): r=%d n=%d link=%d pastas=%d vazio=%d %s %s", C[ci], modo ? "callback sem seek" : "arquivo", r, n, sawlink, sawdir, sawempty, why,
                   mos_archive_error_string(a));
                mos_archive_read_free(a);
            }
            free(z7);
        }
        /* CRC errado num byte do dado: o mOS acusa */
        snprintf(cmd, sizeof cmd, "cd '%s/s7' && rm -f ../c.7z && bsdtar --format 7zip --options 7zip:compression=store -cf ../c.7z plano.bin", dir);
        if (!run(cmd)) {
            snprintf(p, sizeof p, "%s/c.7z", dir);
            size_t zn = 0;
            unsigned char *z7 = read_file(p, &zn);
            z7[32 + 1000] ^= 0x55;
            archive *a = mos_archive_read_new();
            mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
            archive_entry *e;
            int r = mos_archive_read_open_memory(a, z7, zn);
            if (!r) r = mos_archive_read_next_header(a, &e);
            long x = 0;
            while (!r && (x = mos_archive_read_data(a, g4, sizeof g4)) > 0) {}
            CK(!r && x < 0 && strstr(mos_archive_error_string(a), "CRC"), "7z com byte trocado: r=%d x=%ld %s", r, x, mos_archive_error_string(a));
            mos_archive_read_free(a);
            free(z7);
        }
    }
    /* entrada: strmode, ACL e flags em texto */
    {
        archive_entry *e = mos_archive_entry_new();
        mos_archive_entry_set_mode(e, 0100000 | 04755);
        CK(!strcmp(mos_archive_entry_strmode(e), "-rwsr-xr-x "), "strmode '%s'", mos_archive_entry_strmode(e));
        CK(mos_archive_entry_acl_from_text(e, "user::rw-,user:501:r--,group::r--,mask::r--,other::---", 0x100) == 0, "acl_from_text");
        char *t = mos_archive_entry_acl_to_text(e, 0, 0x100 | 0x8);
        CK(t && !strcmp(t, "user::rw-,user:501:r--,group::r--,mask::r--,other::---"), "acl_to_text '%s'", t ? t : "(nulo)");
        free(t);
        CK(mos_archive_entry_copy_fflags_text(e, "uchg,nodump") == 0 && !strcmp(mos_archive_entry_fflags_text(e), "uchg,nodump"), "fflags texto");
        mos_archive_entry_free(e);
    }

    /* ---------------------------------------------------------------- 2. ferramentas do host */
    snprintf(cmd, sizeof cmd, "cd '%s' && rm -rf src out out2 && mkdir -p src/sub out out2 && printf 'conteudo' > src/sub/f.txt && "
             "printf 'x%%.0s' $(seq 1 3000) > src/grande.bin && ln -s sub/f.txt src/ln", dir);
    CK(run(cmd) == 0, "criar a árvore de teste");
    /* o tar do host lê o .tar.gz que o mOS escreve em arquivo */
    {
        snprintf(p, sizeof p, "%s/mos.tar.gz", dir);
        archive *a = mos_archive_write_new();
        mos_archive_write_set_format_by_name(a, "pax");
        mos_archive_write_add_filter(a, 1);
        CK(mos_archive_write_open_filename(a, p) == 0, "write_open_filename");
        archive_entry *e = mos_archive_entry_new();
        mos_archive_entry_set_pathname(e, longname); mos_archive_entry_set_filetype(e, 0100000); mos_archive_entry_set_perm(e, 0644);
        mos_archive_entry_set_size(e, 3);
        mos_archive_write_header(a, e); mos_archive_write_data(a, "abc", 3);
        CK(mos_archive_write_close(a) == 0, "close do .tar.gz");
        mos_archive_write_free(a); mos_archive_entry_free(e);
        snprintf(cmd, sizeof cmd, "tar -tzf '%s' | grep -q nomecomprido.txt", p);
        CK(run(cmd) == 0, "o tar do host lista o .tar.gz do mOS");
    }
    /* o mOS lê .tar.bz2/.tar.gz/.tar.xz do host e extrai */
    snprintf(cmd, sizeof cmd, "cd '%s' && COPYFILE_DISABLE=1 tar -cjf host.tar.bz2 -C src . && COPYFILE_DISABLE=1 tar -czf host.tar.gz -C src . && "
             "(COPYFILE_DISABLE=1 tar -cJf host.tar.xz -C src . 2>/dev/null || true)", dir);
    CK(run(cmd) == 0, "o tar do host cria os arquivos");
    {
        const char *names[3] = {"host.tar.bz2", "host.tar.gz", "host.tar.xz"};
        for (int k = 0; k < 3; k++) {
            snprintf(p, sizeof p, "%s/%s", dir, names[k]);
            if (access(p, R_OK)) continue;
#ifdef SEM_LZMA
            if (k == 2) continue;
#endif
            archive *r = mos_archive_read_new();
            mos_archive_read_support_filter_all(r); mos_archive_read_support_format_all(r);
            int ok = mos_archive_read_open_filename(r, p, 10240) == 0, files = 0, big3 = 0, lnk = 0;
            char cwd[1024]; getcwd(cwd, sizeof cwd);
            char out[1100]; snprintf(out, sizeof out, "%s/out", dir);
            chdir(out);
            archive_entry *re;
            while (ok && mos_archive_read_next_header(r, &re) == 0) {
                if (mos_archive_entry_filetype(re) == 0100000) { files++; if (mos_archive_entry_size(re) == 3000) big3 = 1; }
                if (mos_archive_entry_filetype(re) == 0120000 && !strcmp(mos_archive_entry_symlink(re), "sub/f.txt")) lnk = 1;
                if (mos_archive_read_extract(r, re, 0x4 | 0x10)) { printf("  extract: %s\n", mos_archive_error_string(r)); ok = 0; }
            }
            chdir(cwd);
            mos_archive_read_free(r);
            CK(ok && files == 2 && big3 && lnk, "%s: ok=%d arquivos=%d grande=%d link=%d", names[k], ok, files, big3, lnk);
        }
        snprintf(p, sizeof p, "%s/out/sub/f.txt", dir);
        size_t n = 0;
        unsigned char *c = read_file(p, &n);
        CK(c && n == 8 && !memcmp(c, "conteudo", 8), "extração gravou o conteúdo");
        free(c);
        snprintf(p, sizeof p, "%s/out/ln", dir);
        char lt[64] = {0};
        CK(readlink(p, lt, sizeof lt - 1) > 0 && !strcmp(lt, "sub/f.txt"), "extração criou o link simbólico");
    }
    /* zip do host (com link simbólico) e zip por pipe (descritor de dados, lido sem seek) */
    if (have("zip")) {
        snprintf(cmd, sizeof cmd, "cd '%s/src' && rm -f ../host.zip ../pipe.zip && zip -qry ../host.zip . && zip -qr - sub grande.bin | cat > ../pipe.zip", dir);
        CK(run(cmd) == 0, "zip do host");
        for (int k = 0; k < 3; k++) {
            snprintf(p, sizeof p, "%s/%s", dir, k == 0 ? "host.zip" : "pipe.zip");
            size_t n = 0;
            unsigned char *z = read_file(p, &n);
            archive *a = mos_archive_read_new();
            mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
            memsrc ms = {z, n, 0};
            int r = k == 2 ? mos_archive_read_open(a, &ms, 0, mem_read, 0) : mos_archive_read_open_memory(a, z, n);
            archive_entry *e;
            int files = 0, okdata = 1, lnk = 0;
            static unsigned char got[8192];
            while (!r && (r = mos_archive_read_next_header(a, &e)) == 0) {
                size_t m = 0; long x;
                while ((x = mos_archive_read_data(a, got + m, sizeof got - m)) > 0) m += (size_t)x;
                if (x < 0) { okdata = 0; printf("  %s\n", mos_archive_error_string(a)); }
                const char *nm = mos_archive_entry_pathname(e);
                if (strstr(nm, "f.txt") && mos_archive_entry_filetype(e) == 0100000) { files++; okdata &= m == 8 && !memcmp(got, "conteudo", 8); }
                if (strstr(nm, "grande.bin")) { files++; okdata &= m == 3000 && got[2999] == 'x'; }
                if (!strcmp(nm, "ln") && mos_archive_entry_filetype(e) == 0120000 && !strcmp(mos_archive_entry_symlink(e), "sub/f.txt")) lnk = 1;
            }
            CK(r == 1 && files == 2 && okdata && (k || lnk), "%s%s: r=%d arquivos=%d dados=%d link=%d %s", k ? "pipe.zip" : "host.zip",
               k == 2 ? " (sem seek)" : "", r, files, okdata, lnk, r < 0 ? mos_archive_error_string(a) : "");
            mos_archive_read_free(a);
            free(z);
        }
    }
    /* o unzip do host testa o zip do mOS */
    if (have("unzip")) {
        size_t used = 0;
        char err[256] = {0};
        CK(write_set(&mos, 0x50000, 0, WANT_DIR | WANT_LONG | WANT_SYM, buf, sizeof buf, &used, err) == 0, "zip do mOS: %s", err);
        snprintf(p, sizeof p, "%s/mos.zip", dir);
        write_file(p, buf, used);
        snprintf(cmd, sizeof cmd, "unzip -tq '%s' >/dev/null && unzip -Z1 '%s' | grep -q nomecomprido", p, p);
        CK(run(cmd) == 0, "unzip -t aceita o zip do mOS");
    }
    /* cpio e ar do mOS pelo bsdtar do host */
    if (have("cpio")) {
        size_t used = 0;
        char err[256] = {0};
        write_set(&mos, 0x10004, 0, WANT_DIR | WANT_SYM, buf, sizeof buf, &used, err);
        snprintf(p, sizeof p, "%s/mos.cpio", dir);
        write_file(p, buf, used);
        snprintf(cmd, sizeof cmd, "cpio -it < '%s' 2>/dev/null | grep -q 'd/grande.bin'", p);
        CK(run(cmd) == 0, "cpio -it lê o newc do mOS");
    }
#ifdef __APPLE__
    {
        size_t used = 0;
        char err[256] = {0};
        write_set(&mos, 0x70002, 0, SHORT_NAMES, buf, sizeof buf, &used, err);
        snprintf(p, sizeof p, "%s/mos.a", dir);
        write_file(p, buf, used);
        snprintf(cmd, sizeof cmd, "cd '%s' && ar t mos.a | grep -q grande.bin", dir);
        CK(run(cmd) == 0, "ar t lê o ar BSD do mOS");
    }
    /* ditto: zip com __MACOSX (xattr vira mac_metadata da entrada, a pasta __MACOSX some) */
    {
        snprintf(cmd, sizeof cmd, "cd '%s' && rm -rf dsrc ditto.zip && mkdir dsrc && printf oi > dsrc/x.txt && xattr -w com.mos.teste valor dsrc/x.txt && "
                 "ditto -c -k --sequesterRsrc --keepParent dsrc ditto.zip", dir);
        if (run(cmd) == 0) {
            snprintf(p, sizeof p, "%s/ditto.zip", dir);
            archive *a = mos_archive_read_new();
            mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
            mos_archive_read_open_filename(a, p, 10240);
            archive_entry *e;
            int macosx = 0, meta = 0, n = 0;
            while (mos_archive_read_next_header(a, &e) == 0) {
                n++;
                if (strstr(mos_archive_entry_pathname(e), "__MACOSX")) macosx = 1;
                size_t ms = 0;
                if (strstr(mos_archive_entry_pathname(e), "x.txt") && mos_archive_entry_mac_metadata(e, &ms) && ms > 32) meta = 1;
            }
            mos_archive_read_free(a);
            CK(n >= 2 && !macosx && meta, "ditto.zip: %d entradas, __MACOSX=%d, mac_metadata=%d", n, macosx, meta);
            /* extração com mac_metadata devolve o xattr */
            snprintf(cmd, sizeof cmd, "rm -rf '%s/out3' && mkdir '%s/out3'", dir, dir);
            run(cmd);
            char cwd[1024]; getcwd(cwd, sizeof cwd);
            snprintf(p, sizeof p, "%s/out3", dir); chdir(p);
            snprintf(p, sizeof p, "%s/ditto.zip", dir);
            a = mos_archive_read_new();
            mos_archive_read_support_filter_all(a); mos_archive_read_support_format_all(a);
            mos_archive_read_open_filename(a, p, 10240);
            while (mos_archive_read_next_header(a, &e) == 0) mos_archive_read_extract(a, e, 0x2000 | 0x4);
            mos_archive_read_free(a);
            chdir(cwd);
            snprintf(p, sizeof p, "%s/out3/dsrc/x.txt", dir);
            char v[32] = {0};
            long vn = getxattr(p, "com.mos.teste", v, sizeof v, 0, 0);
            CK(vn == 5 && !memcmp(v, "valor", 5), "xattr do AppleDouble extraído: %ld", vn);
        }
    }
#endif
    /* ---------------------------------------------------------------- 3. disco */
    {
        snprintf(cmd, sizeof cmd, "rm -rf '%s/wd' && mkdir '%s/wd'", dir, dir);
        run(cmd);
        char cwd[1024]; getcwd(cwd, sizeof cwd);
        snprintf(p, sizeof p, "%s/wd", dir); chdir(p);
        archive *d = mos_archive_write_disk_new();
        mos_archive_write_disk_set_options(d, 0x2 | 0x4 | 0x80 | 0x200);   /* PERM | TIME | XATTR | SECURE_NODOTDOT */
        archive_entry *e = mos_archive_entry_new();
        mos_archive_entry_set_pathname(e, "x/y/arq.txt"); mos_archive_entry_set_filetype(e, 0100000); mos_archive_entry_set_perm(e, 0640);
        mos_archive_entry_set_size(e, 5); mos_archive_entry_set_mtime(e, T0, 0);
#ifdef __APPLE__
        mos_archive_entry_xattr_add_entry(e, "com.mos.wd", "abc", 3);
#endif
        CK(mos_archive_write_header(d, e) == 0, "write_disk header: %s", mos_archive_error_string(d));
        CK(mos_archive_write_data(d, "12345", 5) == 5, "write_disk data");
        CK(mos_archive_write_finish_entry(d) == 0, "write_disk finish");
        mos_archive_entry_clear(e);
        mos_archive_entry_set_pathname(e, "x/y/hl"); mos_archive_entry_set_hardlink(e, "x/y/arq.txt");
        CK(mos_archive_write_header(d, e) == 0, "write_disk hard link: %s", mos_archive_error_string(d));
        mos_archive_entry_clear(e);
        mos_archive_entry_set_pathname(e, "x/sl"); mos_archive_entry_set_filetype(e, 0120000); mos_archive_entry_set_symlink(e, "y/arq.txt");
        CK(mos_archive_write_header(d, e) == 0, "write_disk link simbólico");
        mos_archive_entry_clear(e);
        mos_archive_entry_set_pathname(e, "x"); mos_archive_entry_set_filetype(e, 0040000); mos_archive_entry_set_perm(e, 0700);
        mos_archive_entry_set_mtime(e, T0 + 100, 0);
        CK(mos_archive_write_header(d, e) == 0, "write_disk pasta");
        mos_archive_entry_clear(e);
        mos_archive_entry_set_pathname(e, "../fora.txt"); mos_archive_entry_set_filetype(e, 0100000); mos_archive_entry_set_size(e, 0);
        CK(mos_archive_write_header(d, e) != 0, "SECURE_NODOTDOT recusa ../");
        mos_archive_write_close(d);
        mos_archive_write_free(d);
        struct stat st;
        CK(stat("x/y/arq.txt", &st) == 0 && (st.st_mode & 07777) == 0640 && st.st_mtime == T0 && st.st_size == 5, "arquivo: modo %o data %ld",
           (unsigned)st.st_mode & 07777, (long)st.st_mtime);
        struct stat s2;
        CK(stat("x/y/hl", &s2) == 0 && s2.st_ino == st.st_ino, "hard link no mesmo inode");
        char lt[64] = {0};
        CK(readlink("x/sl", lt, sizeof lt - 1) > 0 && !strcmp(lt, "y/arq.txt"), "link simbólico");
        CK(stat("x", &st) == 0 && (st.st_mode & 07777) == 0700 && st.st_mtime == T0 + 100, "pasta ajustada no close: modo %o data %ld",
           (unsigned)st.st_mode & 07777, (long)st.st_mtime);
        CK(access("../fora.txt", F_OK) != 0, "nada fora da pasta");
#ifdef __APPLE__
        char v[8] = {0};
        CK(getxattr("x/y/arq.txt", "com.mos.wd", v, sizeof v, 0, 0) == 3 && !memcmp(v, "abc", 3), "xattr gravado");
#endif
        /* NO_OVERWRITE */
        d = mos_archive_write_disk_new();
        mos_archive_write_disk_set_options(d, 0x8);
        mos_archive_entry_clear(e);
        mos_archive_entry_set_pathname(e, "x/y/arq.txt"); mos_archive_entry_set_filetype(e, 0100000); mos_archive_entry_set_size(e, 1);
        CK(mos_archive_write_header(d, e) != 0, "NO_OVERWRITE recusa arquivo existente");
        mos_archive_write_free(d);
        mos_archive_entry_free(e);
        chdir(cwd);
    }
    /* read_disk: percorre src e o resultado vira um tar que o host lê */
    {
        char cwd[1024]; getcwd(cwd, sizeof cwd);
        chdir(dir);
        archive *rd = mos_archive_read_disk_new();
        mos_archive_read_disk_set_standard_lookup(rd);
        CK(mos_archive_read_disk_open(rd, "src") == 0, "read_disk_open");
        archive *w = mos_archive_write_new();
        mos_archive_write_set_format(w, 0x30002);
        snprintf(p, sizeof p, "%s/disk.tar", dir);
        mos_archive_write_open_filename(w, p);
        archive_entry *e = mos_archive_entry_new();
        int n = 0, files = 0, lnk = 0, r;
        while ((r = mos_archive_read_next_header2(rd, e)) == 0) {
            n++;
            if (mos_archive_entry_filetype(e) == 0120000 && !strcmp(mos_archive_entry_symlink(e), "sub/f.txt")) lnk = 1;
            mos_archive_write_header(w, e);
            if (mos_archive_entry_filetype(e) == 0100000) {
                files++;
                const void *b; size_t sz; long long off;
                while (mos_archive_read_data_block(rd, &b, &sz, &off) == 0) mos_archive_write_data(w, b, sz);
            }
            mos_archive_read_disk_descend(rd);
        }
        mos_archive_write_close(w); mos_archive_write_free(w);
        mos_archive_read_free(rd);
        mos_archive_entry_free(e);
        chdir(cwd);
        CK(r == 1 && n == 5 && files == 2 && lnk, "read_disk: r=%d entradas=%d arquivos=%d link=%d", r, n, files, lnk);
        snprintf(cmd, sizeof cmd, "cd '%s' && rm -rf out4 && mkdir out4 && tar -xf disk.tar -C out4 && cmp src/grande.bin out4/src/grande.bin", dir);
        CK(run(cmd) == 0, "o tar do host extrai o tar feito pelo read_disk");
    }
    /* archive_match */
    {
        archive *m = mos_archive_match_new();
        mos_archive_match_include_pattern(m, "d/*.txt");
        mos_archive_match_include_pattern(m, "nada/*");
        mos_archive_match_exclude_pattern(m, "*segredo*");
        archive_entry *e = mos_archive_entry_new();
        const char *t[][2] = {{"d/a.txt", "0"}, {"d/sub/b.txt", "0"}, {"d/a.bin", "1"}, {"d/segredo.txt", "1"}, {"x/a.txt", "1"}};
        int ok = 1;
        for (int i = 0; i < 5; i++) {
            mos_archive_entry_set_pathname(e, t[i][0]);
            int ex = mos_archive_match_path_excluded(m, e);
            if (ex != t[i][1][0] - '0') { ok = 0; printf("  match %s: %d\n", t[i][0], ex); }
        }
        CK(ok, "archive_match_path_excluded");
        CK(mos_archive_match_path_unmatched_inclusions(m) == 1, "inclusão sem casamento");
        mos_archive_entry_free(e);
        mos_archive_match_free(m);
    }
    testes_rodada5(dir);
    printf("libarchive-mos: %d/%d ok%s", total - fails, total, skipped ? "" : "\n");
    if (skipped) printf(" (%d combinações que o libarchive do sistema não escreve)\n", skipped);
    return fails ? 1 : 0;
}
