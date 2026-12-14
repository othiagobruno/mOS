/*
 * mOS libSystem — AppleArchive (libAppleArchive.dylib do macOS, <AppleArchive/AppleArchive.h>): a API C dos objetos
 * AAHeader, AAFieldKeySet, AAEntryXATBlob, AAPathList, AAByteStream e AAArchiveStream, com o formato AAR do macOS.
 *
 * Formato (medido no macOS 27.2 com o /usr/bin/aa e a libAppleArchive do sistema):
 *   entrada   "AA01" (ou "YAA1" na leitura), u16 LE com o tamanho do cabeçalho inteiro, os campos e depois os blobs,
 *             na ordem dos campos BLOB. Campo = chave de 3 letras + subtipo:
 *               '*' flag; '1' '2' '4' '8' uint LE na menor largura que cabe; 'P' string (u16 LE + bytes);
 *               'F' 'G' 'H' 'I' 'J' hash CRC32/SHA1/SHA256/SHA384/SHA512; 'S' timespec só segundos (u64),
 *               'T' segundos + nanossegundos (u64 + u32); 'A' 'B' 'C' blob com o tamanho em u16/u32/u64.
 *   XAT       por atributo: u32 LE com o tamanho do registro (4 + chave + NUL + dados), a chave, NUL, os dados.
 *   comprimido "pbz" + algoritmo ('-' nenhum, '4' lz4, 'z' zlib, 'x' lzma, 'e' lzfse, 'b' lzbitmap), u64 BE com o
 *             tamanho do bloco; por bloco u64 BE do tamanho cru, u64 BE do comprimido e os dados (iguais = bloco cru).
 *             O zlib do AppleArchive é o RFC 1950 (cabeçalho 78 5e e o adler32 no fim).
 *   CKS       o CRC do cksum do POSIX (com o tamanho no fim, como o BOM).
 *   O conjunto de chaves fica em ordem crescente do inteiro LE das 3 letras (é a ordem que o macOS devolve).
 *
 * Fora daqui: ACL (AAEntryACLBlob: o mOS não guarda ACL no disco) e o AEA (AppleEncryptedArchive: o formato da
 * cifra não é público; o contexto AEA do overlay Swift guarda os campos, mas não há fluxo de cifra).
 * Código próprio; só os nomes e as assinaturas vêm do SDK. MOS_HOST_TEST compila no host (macOS) para o teste
 * contra a libAppleArchive do sistema.
 */
#ifdef MOS_HOST_TEST
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <pthread.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <sys/time.h>
#ifndef AAX
#define AAX(n) aax_##n
#endif
typedef struct stat aa_stat_t;
#define ST_MODE(s) ((s).st_mode)
#define ST_BTIM(s) ((s).st_birthtimespec)
#define ST_MTIM(s) ((s).st_mtimespec)
typedef pthread_mutex_t aa_mutex_t;
typedef pthread_cond_t aa_cond_t;
#else
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef unsigned long long uint64_t;
typedef int int32_t;
typedef long long int64_t;
typedef unsigned long size_t;
typedef long ssize_t;
typedef long off_t;
typedef unsigned short mode_t;
struct timespec { long tv_sec; long tv_nsec; };
#define AAX(n) n
typedef struct {
    int32_t st_dev; uint16_t st_mode, st_nlink; uint64_t st_ino; uint32_t st_uid, st_gid; int32_t st_rdev;
    struct timespec st_atimespec, st_mtimespec, st_ctimespec, st_birthtimespec;
    int64_t st_size, st_blocks; int32_t st_blksize; uint32_t st_flags, st_gen; int32_t lspare; int64_t qspare[2];
} aa_stat_t;
#define ST_MODE(s) ((s).st_mode)
#define ST_BTIM(s) ((s).st_birthtimespec)
#define ST_MTIM(s) ((s).st_mtimespec)
typedef struct { long sig; char opaque[56]; } aa_mutex_t;
typedef struct { long sig; char opaque[40]; } aa_cond_t;
typedef struct { uint64_t d_ino, d_seekoff; uint16_t d_reclen, d_namlen; uint8_t d_type; char d_name[1024]; } aa_dirent_t;
struct dirent;
void *malloc(size_t n);
void *calloc(size_t a, size_t b);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
char *strdup(const char *s);
int open(const char *p, int fl, ...);
int close(int fd);
ssize_t read(int fd, void *b, size_t n);
ssize_t write(int fd, const void *b, size_t n);
ssize_t pread(int fd, void *b, size_t n, off_t o);
ssize_t pwrite(int fd, const void *b, size_t n, off_t o);
off_t lseek(int fd, off_t o, int w);
int lstat(const char *p, aa_stat_t *st);
int fstat(int fd, aa_stat_t *st);
ssize_t readlink(const char *p, char *b, size_t n);
int mkdir(const char *p, int mode);
int symlink(const char *a, const char *b);
int unlink(const char *p);
int rmdir(const char *p);
int mkfifo(const char *p, mode_t m);
int mknod(const char *p, mode_t m, int dev);
int fchmod(int fd, mode_t m);
int lchown(const char *p, uint32_t u, uint32_t g);
int lchmod(const char *p, mode_t m);
int lchflags(const char *p, uint32_t f);
int utimensat(int dfd, const char *p, const struct timespec t[2], int flag);
int ftruncate(int fd, off_t n);
int mkstemp(char *t);
void *opendir(const char *p);
aa_dirent_t *readdir(void *d);
int closedir(void *d);
ssize_t listxattr(const char *p, char *b, size_t n, int o);
ssize_t getxattr(const char *p, const char *k, void *v, size_t n, uint32_t pos, int o);
int setxattr(const char *p, const char *k, const void *v, size_t n, uint32_t pos, int o);
int removexattr(const char *p, const char *k, int o);
void arc4random_buf(void *b, size_t n);
void qsort(void *b, size_t n, size_t s, int (*c)(const void *, const void *));
int pthread_mutex_init(aa_mutex_t *m, const void *a);
int pthread_mutex_destroy(aa_mutex_t *m);
int pthread_mutex_lock(aa_mutex_t *m);
int pthread_mutex_unlock(aa_mutex_t *m);
int pthread_cond_init(aa_cond_t *c, const void *a);
int pthread_cond_destroy(aa_cond_t *c);
int pthread_cond_wait(aa_cond_t *c, aa_mutex_t *m);
int pthread_cond_broadcast(aa_cond_t *c);
#define AT_FDCWD (-2)
#define AT_SYMLINK_NOFOLLOW 0x20
#define XATTR_NOFOLLOW 0x0001
#endif

/* SHA do CommonCrypto (layouts de contexto do macOS, commoncrypto.c no libSystem) e o libcompression */
typedef struct { uint32_t h[5], Nl, Nh, data[16]; int num; } aa_sha1_ctx;
typedef struct { uint32_t count[2], hash[8], wbuf[16]; } aa_sha256_ctx;
typedef struct { uint64_t count[2], hash[8], wbuf[16]; } aa_sha512_ctx;
int CC_SHA1_Init(aa_sha1_ctx *c);
int CC_SHA1_Update(aa_sha1_ctx *c, const void *d, uint32_t n);
int CC_SHA1_Final(uint8_t *md, aa_sha1_ctx *c);
int CC_SHA256_Init(aa_sha256_ctx *c);
int CC_SHA256_Update(aa_sha256_ctx *c, const void *d, uint32_t n);
int CC_SHA256_Final(uint8_t *md, aa_sha256_ctx *c);
int CC_SHA384_Init(aa_sha512_ctx *c);
int CC_SHA384_Update(aa_sha512_ctx *c, const void *d, uint32_t n);
int CC_SHA384_Final(uint8_t *md, aa_sha512_ctx *c);
int CC_SHA512_Init(aa_sha512_ctx *c);
int CC_SHA512_Update(aa_sha512_ctx *c, const void *d, uint32_t n);
int CC_SHA512_Final(uint8_t *md, aa_sha512_ctx *c);
size_t compression_encode_buffer(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn, void *scratch, int alg);
size_t compression_decode_buffer(uint8_t *dst, size_t dn, const uint8_t *src, size_t sn, void *scratch, int alg);
int *__error(void);
#define aa_errno (*__error())

/* ------------------------------------------------------------------------------------------------ tipos da API */
typedef union { char skey[4]; uint32_t ikey; } AAFieldKey;
typedef uint64_t AAFlagSet;
typedef uint32_t AAEntryMessage;
typedef int (*AAEntryMessageProc)(void *arg, AAEntryMessage message, const char *path, void *data);
typedef struct AAHeader_impl *AAHeader;
typedef struct AAFieldKeySet_impl *AAFieldKeySet;
typedef struct AAEntryXATBlob_impl *AAEntryXATBlob;
typedef struct AAPathList_impl *AAPathList;
typedef struct AAByteStream_impl *AAByteStream;
typedef struct AAArchiveStream_impl *AAArchiveStream;
typedef struct {
    uint32_t bits;   /* UID=1 GID=2 FLG=4 MOD=8 BTM=16 CTM=32 MTM=64 */
    uint32_t uid, gid, flg, mod;
    struct timespec btm, ctm, mtm;
} AAEntryAttributes;

typedef ssize_t (*AAByteStreamWriteProc)(void *arg, const void *buf, size_t nbyte);
typedef ssize_t (*AAByteStreamPWriteProc)(void *arg, const void *buf, size_t nbyte, off_t offset);
typedef ssize_t (*AAByteStreamReadProc)(void *arg, void *buf, size_t nbyte);
typedef ssize_t (*AAByteStreamPReadProc)(void *arg, void *buf, size_t nbyte, off_t offset);
typedef off_t (*AAByteStreamSeekProc)(void *arg, off_t offset, int whence);
typedef void (*AAByteStreamCancelProc)(void *arg);
typedef int (*AAByteStreamCloseProc)(void *arg);
typedef int (*AAArchiveStreamWriteHeaderProc)(void *arg, AAHeader header);
typedef int (*AAArchiveStreamWriteBlobProc)(void *arg, AAFieldKey key, const void *buf, size_t nbyte);
typedef int (*AAArchiveStreamReadHeaderProc)(void *arg, AAHeader *header);
typedef int (*AAArchiveStreamReadBlobProc)(void *arg, AAFieldKey key, void *buf, size_t nbyte);
typedef void (*AAArchiveStreamCancelProc)(void *arg);
typedef int (*AAArchiveStreamCloseProc)(void *arg);

enum { FT_FLAG = 0, FT_UINT = 1, FT_STRING = 2, FT_HASH = 3, FT_TIMESPEC = 4, FT_BLOB = 5 };
enum { MSG_PRUNE = 10, MSG_EXCLUDE = 11, MSG_SFAIL = 12, MSG_XBEGIN = 20, MSG_XEND = 21, MSG_XFAIL = 22,
       MSG_XATTR = 23, MSG_XXAT = 24, MSG_SCAN = 30, MSG_WRITE = 31, MSG_CONVX = 40, MSG_PROCX = 50, MSG_READ = 60 };
#define F_IGNORE_EPERM   (1ull << 0)
#define F_REPLACE_ATTRS  (1ull << 3)
#define K(a, b, c) ((uint32_t)(uint8_t)(a) | ((uint32_t)(uint8_t)(b) << 8) | ((uint32_t)(uint8_t)(c) << 16))
#define K_TYP K('T','Y','P')
#define K_PAT K('P','A','T')
#define K_LNK K('L','N','K')
#define K_DEV K('D','E','V')
#define K_UID K('U','I','D')
#define K_GID K('G','I','D')
#define K_MOD K('M','O','D')
#define K_FLG K('F','L','G')
#define K_BTM K('B','T','M')
#define K_CTM K('C','T','M')
#define K_MTM K('M','T','M')
#define K_INO K('I','N','O')
#define K_NLK K('N','L','K')
#define K_SIZ K('S','I','Z')
#define K_DUZ K('D','U','Z')
#define K_CKS K('C','K','S')
#define K_SH1 K('S','H','1')
#define K_SH2 K('S','H','2')
#define K_SH3 K('S','H','3')
#define K_SH5 K('S','H','5')
#define K_DAT K('D','A','T')
#define K_XAT K('X','A','T')

static int hash_size(uint32_t f) {
    switch (f) { case 1: return 4; case 2: return 20; case 3: return 32; case 4: return 48; case 5: return 64; }
    return 0;
}
static int key_ok(uint32_t k) {
    for (int i = 0; i < 3; i++) {
        uint8_t c = (uint8_t)(k >> (8 * i));
        if (c < 0x21 || c > 0x7e || (c >= 'a' && c <= 'z')) return 0;
    }
    return (k >> 24) == 0;
}

/* ----------------------------------------------------------------------------------------------- hashes do DAT */
static const uint32_t *cks_tab(void) {
    static uint32_t t[256]; static int pronta;
    if (!pronta) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i << 24;
            for (int j = 0; j < 8; j++) c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : c << 1;
            t[i] = c;
        }
        pronta = 1;
    }
    return t;
}
typedef struct {
    int want[6];    /* por função de hash 1..5 */
    uint32_t crc; uint64_t len;
    aa_sha1_ctx s1; aa_sha256_ctx s2; aa_sha512_ctx s3, s5;
} aa_hasher;
static void hz_init(aa_hasher *h) {
    h->crc = 0; h->len = 0;
    if (h->want[2]) CC_SHA1_Init(&h->s1);
    if (h->want[3]) CC_SHA256_Init(&h->s2);
    if (h->want[4]) CC_SHA384_Init(&h->s3);
    if (h->want[5]) CC_SHA512_Init(&h->s5);
}
static void hz_update(aa_hasher *h, const uint8_t *p, size_t n) {
    if (h->want[1]) { const uint32_t *t = cks_tab(); for (size_t i = 0; i < n; i++) h->crc = (h->crc << 8) ^ t[(h->crc >> 24) ^ p[i]]; }
    h->len += n;
    while (n) {
        uint32_t c = n > 0x40000000u ? 0x40000000u : (uint32_t)n;
        if (h->want[2]) CC_SHA1_Update(&h->s1, p, c);
        if (h->want[3]) CC_SHA256_Update(&h->s2, p, c);
        if (h->want[4]) CC_SHA384_Update(&h->s3, p, c);
        if (h->want[5]) CC_SHA512_Update(&h->s5, p, c);
        p += c; n -= c;
    }
}
static void hz_final(aa_hasher *h, uint8_t out[6][64]) {
    if (h->want[1]) {
        const uint32_t *t = cks_tab(); uint32_t c = h->crc; uint64_t l = h->len;
        while (l) { c = (c << 8) ^ t[(c >> 24) ^ (uint8_t)l]; l >>= 8; }
        c = ~c; memcpy(out[1], &c, 4);   /* gravado em LE, como o macOS */
    }
    if (h->want[2]) CC_SHA1_Final(out[2], &h->s1);
    if (h->want[3]) CC_SHA256_Final(out[3], &h->s2);
    if (h->want[4]) CC_SHA384_Final(out[4], &h->s3);
    if (h->want[5]) CC_SHA512_Final(out[5], &h->s5);
}

/* ------------------------------------------------------------------------------------------------------- AAHeader */
typedef struct {
    uint32_t key, type, sub;   /* sub: função de hash */
    uint64_t u, u2;            /* uint; timespec (u = s, u2 = ns); blob (u = tamanho) */
    uint8_t *data; size_t len; /* string, hash */
} aa_field;
struct AAHeader_impl { aa_field *f; uint32_t n, cap; uint8_t *enc; size_t enclen; };

AAHeader AAX(AAHeaderCreate)(void) { return (AAHeader)calloc(1, sizeof(struct AAHeader_impl)); }
static void fld_free(aa_field *f) { free(f->data); f->data = 0; f->len = 0; }
int AAX(AAHeaderClear)(AAHeader h) {
    if (!h) return -1;
    for (uint32_t i = 0; i < h->n; i++) fld_free(&h->f[i]);
    h->n = 0; free(h->enc); h->enc = 0; h->enclen = 0;
    return 0;
}
void AAX(AAHeaderDestroy)(AAHeader h) {
    if (!h) return;
    AAX(AAHeaderClear)(h); free(h->f); free(h);
}
static int fld_copy(aa_field *d, const aa_field *s) {
    *d = *s; d->data = 0;
    if (s->len) { d->data = (uint8_t *)malloc(s->len); if (!d->data) return -1; memcpy(d->data, s->data, s->len); }
    return 0;
}
int AAX(AAHeaderAssign)(AAHeader h, AAHeader from) {
    if (!h || !from) return -1;
    if (h == from) return 0;
    AAX(AAHeaderClear)(h);
    if (from->n > h->cap) {
        aa_field *nf = (aa_field *)realloc(h->f, from->n * sizeof(aa_field));
        if (!nf) return -1;
        h->f = nf; h->cap = from->n;
    }
    for (uint32_t i = 0; i < from->n; i++) { if (fld_copy(&h->f[i], &from->f[i]) < 0) { h->n = i; return -1; } }
    h->n = from->n;
    return 0;
}
AAHeader AAX(AAHeaderClone)(AAHeader h) {
    AAHeader c = AAX(AAHeaderCreate)();
    if (c && AAX(AAHeaderAssign)(c, h) < 0) { AAX(AAHeaderDestroy)(c); return 0; }
    return c;
}
uint32_t AAX(AAHeaderGetFieldCount)(AAHeader h) { return h ? h->n : 0; }
int AAX(AAHeaderGetKeyIndex)(AAHeader h, AAFieldKey key) {
    if (!h) return -1;
    for (uint32_t i = 0; i < h->n; i++) if (h->f[i].key == (key.ikey & 0xffffff)) return (int)i;
    return -1;
}
int AAX(AAHeaderGetFieldType)(AAHeader h, uint32_t i) { return (h && i < h->n) ? (int)h->f[i].type : -1; }
AAFieldKey AAX(AAHeaderGetFieldKey)(AAHeader h, uint32_t i) {
    AAFieldKey k; k.ikey = (h && i < h->n) ? h->f[i].key : 0; return k;
}
uint64_t AAX(AAHeaderGetPayloadSize)(AAHeader h) {
    uint64_t s = 0;
    if (h) for (uint32_t i = 0; i < h->n; i++) if (h->f[i].type == FT_BLOB) s += h->f[i].u;
    return s;
}
int AAX(AAHeaderRemoveField)(AAHeader h, uint32_t i) {
    if (!h || i >= h->n) return -1;
    fld_free(&h->f[i]);
    memmove(&h->f[i], &h->f[i + 1], (h->n - i - 1) * sizeof(aa_field));
    h->n--;
    return 0;
}
/* i = índice existente (substitui) ou >= n (acrescenta) */
static aa_field *fld_slot(AAHeader h, uint32_t i, uint32_t key) {
    if (!h || !key_ok(key)) return 0;
    if (i < h->n) { fld_free(&h->f[i]); memset(&h->f[i], 0, sizeof(aa_field)); h->f[i].key = key; return &h->f[i]; }
    if (h->n == h->cap) {
        uint32_t nc = h->cap ? h->cap * 2 : 16;
        aa_field *nf = (aa_field *)realloc(h->f, nc * sizeof(aa_field));
        if (!nf) return 0;
        h->f = nf; h->cap = nc;
    }
    aa_field *f = &h->f[h->n++];
    memset(f, 0, sizeof(*f)); f->key = key;
    return f;
}
int AAX(AAHeaderSetFieldFlag)(AAHeader h, uint32_t i, AAFieldKey key) {
    aa_field *f = fld_slot(h, i, key.ikey); if (!f) return -1;
    f->type = FT_FLAG; return 0;
}
int AAX(AAHeaderSetFieldUInt)(AAHeader h, uint32_t i, AAFieldKey key, uint64_t v) {
    aa_field *f = fld_slot(h, i, key.ikey); if (!f) return -1;
    f->type = FT_UINT; f->u = v; return 0;
}
int AAX(AAHeaderSetFieldString)(AAHeader h, uint32_t i, AAFieldKey key, const char *v, size_t len) {
    if (len > 0xffff || (len && !v)) return -1;
    aa_field *f = fld_slot(h, i, key.ikey); if (!f) return -1;
    f->type = FT_STRING;
    f->data = (uint8_t *)malloc(len + 1);
    if (!f->data) { f->type = FT_FLAG; return -1; }
    if (len) memcpy(f->data, v, len);
    f->data[len] = 0; f->len = len;
    return 0;
}
int AAX(AAHeaderSetFieldHash)(AAHeader h, uint32_t i, AAFieldKey key, uint32_t fn, const uint8_t *v) {
    int n = hash_size(fn);
    if (!n || !v) return -1;
    aa_field *f = fld_slot(h, i, key.ikey); if (!f) return -1;
    f->type = FT_HASH; f->sub = fn;
    f->data = (uint8_t *)malloc((size_t)n);
    if (!f->data) { f->type = FT_FLAG; return -1; }
    memcpy(f->data, v, (size_t)n); f->len = (size_t)n;
    return 0;
}
int AAX(AAHeaderSetFieldTimespec)(AAHeader h, uint32_t i, AAFieldKey key, const struct timespec *v) {
    if (!v || v->tv_nsec < 0 || v->tv_nsec >= 1000000000L) return -1;
    aa_field *f = fld_slot(h, i, key.ikey); if (!f) return -1;
    f->type = FT_TIMESPEC; f->u = (uint64_t)v->tv_sec; f->u2 = (uint64_t)v->tv_nsec; return 0;
}
int AAX(AAHeaderSetFieldBlob)(AAHeader h, uint32_t i, AAFieldKey key, uint64_t size) {
    aa_field *f = fld_slot(h, i, key.ikey); if (!f) return -1;
    f->type = FT_BLOB; f->u = size; return 0;
}
static aa_field *fld_get(AAHeader h, uint32_t i, uint32_t type) {
    if (!h || i >= h->n || h->f[i].type != type) return 0;
    return &h->f[i];
}
int AAX(AAHeaderGetFieldUInt)(AAHeader h, uint32_t i, uint64_t *v) {
    aa_field *f = fld_get(h, i, FT_UINT); if (!f) return -1;
    if (v) *v = f->u;
    return 0;
}
int AAX(AAHeaderGetFieldString)(AAHeader h, uint32_t i, size_t cap, char *v, size_t *len) {
    aa_field *f = fld_get(h, i, FT_STRING); if (!f) return -1;
    if (len) *len = f->len;
    if (v) {
        if (cap < f->len + 1) return -1;
        memcpy(v, f->data, f->len); v[f->len] = 0;
    }
    return 0;
}
int AAX(AAHeaderGetFieldHash)(AAHeader h, uint32_t i, size_t cap, uint32_t *fn, uint8_t *v) {
    aa_field *f = fld_get(h, i, FT_HASH); if (!f) return -1;
    if (fn) *fn = f->sub;
    if (v) { if (cap < f->len) return -1; memcpy(v, f->data, f->len); }
    return 0;
}
int AAX(AAHeaderGetFieldTimespec)(AAHeader h, uint32_t i, struct timespec *v) {
    aa_field *f = fld_get(h, i, FT_TIMESPEC); if (!f) return -1;
    if (v) { v->tv_sec = (long)f->u; v->tv_nsec = (long)f->u2; }
    return 0;
}
int AAX(AAHeaderGetFieldBlob)(AAHeader h, uint32_t i, uint64_t *size, uint64_t *offset) {
    aa_field *f = fld_get(h, i, FT_BLOB); if (!f) return -1;
    uint64_t off = 0;
    for (uint32_t j = 0; j < i; j++) if (h->f[j].type == FT_BLOB) off += h->f[j].u;
    if (size) *size = f->u;
    if (offset) *offset = off;
    return 0;
}

static void put_le(uint8_t *p, uint64_t v, int n) { for (int i = 0; i < n; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint64_t get_le(const uint8_t *p, int n) { uint64_t v = 0; for (int i = 0; i < n; i++) v |= (uint64_t)p[i] << (8 * i); return v; }
static void put_be(uint8_t *p, uint64_t v) { for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (56 - 8 * i)); }
static uint64_t get_be(const uint8_t *p) { uint64_t v = 0; for (int i = 0; i < 8; i++) v = (v << 8) | p[i]; return v; }

static int hdr_encode(AAHeader h) {
    size_t n = 6;
    for (uint32_t i = 0; i < h->n; i++) {
        aa_field *f = &h->f[i];
        n += 4;
        switch (f->type) {
        case FT_UINT: n += f->u < 0x100 ? 1 : f->u < 0x10000 ? 2 : f->u < 0x100000000ull ? 4 : 8; break;
        case FT_STRING: n += 2 + f->len; break;
        case FT_HASH: n += f->len; break;
        case FT_TIMESPEC: n += f->u2 ? 12 : 8; break;
        case FT_BLOB: n += f->u < 0x10000 ? 2 : f->u < 0x100000000ull ? 4 : 8; break;
        }
    }
    if (n > 0xffff) return -1;
    uint8_t *b = (uint8_t *)malloc(n);
    if (!b) return -1;
    memcpy(b, "AA01", 4); put_le(b + 4, n, 2);
    uint8_t *p = b + 6;
    for (uint32_t i = 0; i < h->n; i++) {
        aa_field *f = &h->f[i];
        p[0] = (uint8_t)f->key; p[1] = (uint8_t)(f->key >> 8); p[2] = (uint8_t)(f->key >> 16); p += 3;
        int w;
        switch (f->type) {
        case FT_FLAG: *p++ = '*'; break;
        case FT_UINT:
            w = f->u < 0x100 ? 1 : f->u < 0x10000 ? 2 : f->u < 0x100000000ull ? 4 : 8;
            *p++ = (uint8_t)('0' + w); put_le(p, f->u, w); p += w; break;
        case FT_STRING: *p++ = 'P'; put_le(p, f->len, 2); p += 2; memcpy(p, f->data, f->len); p += f->len; break;
        case FT_HASH: *p++ = (uint8_t)('E' + f->sub); memcpy(p, f->data, f->len); p += f->len; break;
        case FT_TIMESPEC:
            *p++ = f->u2 ? 'T' : 'S'; put_le(p, f->u, 8); p += 8;
            if (f->u2) { put_le(p, f->u2, 4); p += 4; }
            break;
        case FT_BLOB:
            w = f->u < 0x10000 ? 2 : f->u < 0x100000000ull ? 4 : 8;
            *p++ = (uint8_t)(w == 2 ? 'A' : w == 4 ? 'B' : 'C'); put_le(p, f->u, w); p += w; break;
        }
    }
    free(h->enc); h->enc = b; h->enclen = n;
    return 0;
}
size_t AAX(AAHeaderGetEncodedSize)(AAHeader h) {
    if (!h || hdr_encode(h) < 0) return 0;
    return h->enclen;
}
const uint8_t *AAX(AAHeaderGetEncodedData)(AAHeader h) {
    if (!h || hdr_encode(h) < 0) return 0;
    return h->enc;
}
static int hdr_decode(AAHeader h, const uint8_t *d, size_t n) {
    if (n < 6 || (memcmp(d, "AA01", 4) && memcmp(d, "YAA1", 4))) return -1;
    if (get_le(d + 4, 2) != n) return -1;
    size_t i = 6;
    while (i < n) {
        if (n - i < 4) return -1;
        AAFieldKey k; k.ikey = K(d[i], d[i + 1], d[i + 2]);
        uint8_t t = d[i + 3]; i += 4;
        int r = -1, w;
        switch (t) {
        case '*': r = AAX(AAHeaderSetFieldFlag)(h, ~0u, k); break;
        case '1': case '2': case '4': case '8':
            w = t - '0'; if (n - i < (size_t)w) return -1;
            r = AAX(AAHeaderSetFieldUInt)(h, ~0u, k, get_le(d + i, w)); i += (size_t)w; break;
        case 'P': {
            if (n - i < 2) return -1;
            size_t l = (size_t)get_le(d + i, 2); i += 2;
            if (n - i < l) return -1;
            r = AAX(AAHeaderSetFieldString)(h, ~0u, k, (const char *)d + i, l); i += l; break;
        }
        case 'F': case 'G': case 'H': case 'I': case 'J':
            w = hash_size((uint32_t)(t - 'E')); if (n - i < (size_t)w) return -1;
            r = AAX(AAHeaderSetFieldHash)(h, ~0u, k, (uint32_t)(t - 'E'), d + i); i += (size_t)w; break;
        case 'S': case 'T': {
            w = t == 'S' ? 8 : 12; if (n - i < (size_t)w) return -1;
            struct timespec ts; ts.tv_sec = (long)get_le(d + i, 8); ts.tv_nsec = t == 'T' ? (long)get_le(d + i + 8, 4) : 0;
            r = AAX(AAHeaderSetFieldTimespec)(h, ~0u, k, &ts); i += (size_t)w; break;
        }
        case 'A': case 'B': case 'C':
            w = t == 'A' ? 2 : t == 'B' ? 4 : 8; if (n - i < (size_t)w) return -1;
            r = AAX(AAHeaderSetFieldBlob)(h, ~0u, k, get_le(d + i, w)); i += (size_t)w; break;
        }
        if (r < 0) return -1;
    }
    return 0;
}
AAHeader AAX(AAHeaderCreateWithEncodedData)(size_t n, const uint8_t *d) {
    if (!d) return 0;
    AAHeader h = AAX(AAHeaderCreate)();
    if (h && hdr_decode(h, d, n) < 0) { AAX(AAHeaderDestroy)(h); return 0; }
    return h;
}

/* -------------------------------------------------------------------------------------------------- AAFieldKeySet */
struct AAFieldKeySet_impl { uint32_t *k; uint32_t n, cap; };
AAFieldKeySet AAX(AAFieldKeySetCreate)(void) { return (AAFieldKeySet)calloc(1, sizeof(struct AAFieldKeySet_impl)); }
void AAX(AAFieldKeySetDestroy)(AAFieldKeySet s) { if (s) { free(s->k); free(s); } }
int AAX(AAFieldKeySetClear)(AAFieldKeySet s) { if (!s) return -1; s->n = 0; return 0; }
static int ks_find(AAFieldKeySet s, uint32_t k, uint32_t *pos) {
    uint32_t lo = 0, hi = s->n;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (s->k[m] < k) lo = m + 1; else hi = m; }
    *pos = lo;
    return lo < s->n && s->k[lo] == k;
}
int AAX(AAFieldKeySetContainsKey)(AAFieldKeySet s, AAFieldKey key) {
    uint32_t p; if (!s) return -1;
    return ks_find(s, key.ikey & 0xffffff, &p);
}
int AAX(AAFieldKeySetInsertKey)(AAFieldKeySet s, AAFieldKey key) {
    uint32_t k = key.ikey, p;
    if (!s || !key_ok(k)) return -1;
    if (ks_find(s, k, &p)) return 0;
    if (s->n == s->cap) {
        uint32_t nc = s->cap ? s->cap * 2 : 16;
        uint32_t *nk = (uint32_t *)realloc(s->k, nc * sizeof(uint32_t));
        if (!nk) return -1;
        s->k = nk; s->cap = nc;
    }
    memmove(&s->k[p + 1], &s->k[p], (s->n - p) * sizeof(uint32_t));
    s->k[p] = k; s->n++;
    return 0;
}
int AAX(AAFieldKeySetRemoveKey)(AAFieldKeySet s, AAFieldKey key) {
    uint32_t p; if (!s) return -1;
    if (ks_find(s, key.ikey & 0xffffff, &p)) { memmove(&s->k[p], &s->k[p + 1], (s->n - p - 1) * sizeof(uint32_t)); s->n--; }
    return 0;
}
int AAX(AAFieldKeySetInsertKeySet)(AAFieldKeySet s, AAFieldKeySet o) {
    if (!s || !o) return -1;
    for (uint32_t i = 0; i < o->n; i++) { AAFieldKey k; k.ikey = o->k[i]; if (AAX(AAFieldKeySetInsertKey)(s, k) < 0) return -1; }
    return 0;
}
int AAX(AAFieldKeySetRemoveKeySet)(AAFieldKeySet s, AAFieldKeySet o) {
    if (!s || !o) return -1;
    for (uint32_t i = 0; i < o->n; i++) { AAFieldKey k; k.ikey = o->k[i]; AAX(AAFieldKeySetRemoveKey)(s, k); }
    return 0;
}
int AAX(AAFieldKeySetSelectKeySet)(AAFieldKeySet s, AAFieldKeySet o) {
    if (!s || !o) return -1;
    uint32_t j = 0, p;
    for (uint32_t i = 0; i < s->n; i++) if (ks_find(o, s->k[i], &p)) s->k[j++] = s->k[i];
    s->n = j;
    return 0;
}
uint32_t AAX(AAFieldKeySetGetKeyCount)(AAFieldKeySet s) { return s ? s->n : 0; }
AAFieldKey AAX(AAFieldKeySetGetKey)(AAFieldKeySet s, uint32_t i) { AAFieldKey k; k.ikey = (s && i < s->n) ? s->k[i] : 0; return k; }
AAFieldKeySet AAX(AAFieldKeySetClone)(AAFieldKeySet s) {
    AAFieldKeySet c = AAX(AAFieldKeySetCreate)();
    if (c && s && AAX(AAFieldKeySetInsertKeySet)(c, s) < 0) { AAX(AAFieldKeySetDestroy)(c); return 0; }
    return c;
}
/* "TYP,PAT,DAT": exatamente 3 caracteres por chave, separados por vírgula; minúsculas viram maiúsculas */
AAFieldKeySet AAX(AAFieldKeySetCreateWithString)(const char *str) {
    if (!str || !*str) return 0;
    AAFieldKeySet s = AAX(AAFieldKeySetCreate)();
    if (!s) return 0;
    const char *p = str;
    for (;;) {
        char c[3];
        for (int i = 0; i < 3; i++) {
            char x = p[i];
            if (!x || x == ',') { AAX(AAFieldKeySetDestroy)(s); return 0; }
            c[i] = (x >= 'a' && x <= 'z') ? (char)(x - 32) : x;
        }
        AAFieldKey k; k.ikey = K(c[0], c[1], c[2]);
        if (AAX(AAFieldKeySetInsertKey)(s, k) < 0) { AAX(AAFieldKeySetDestroy)(s); return 0; }
        p += 3;
        if (!*p) break;
        if (*p != ',') { AAX(AAFieldKeySetDestroy)(s); return 0; }
        p++;
    }
    return s;
}
int AAX(AAFieldKeySetSerialize)(AAFieldKeySet s, size_t cap, char *out) {
    if (!s || !out) return -1;
    size_t need = s->n ? s->n * 4 : 1;
    if (cap < need) return -1;
    char *p = out;
    for (uint32_t i = 0; i < s->n; i++) {
        if (i) *p++ = ',';
        *p++ = (char)s->k[i]; *p++ = (char)(s->k[i] >> 8); *p++ = (char)(s->k[i] >> 16);
    }
    *p = 0;
    return 0;
}

/* ------------------------------------------------------------------------------------------------- AAEntryXATBlob */
typedef struct { char *key; uint8_t *data; size_t klen, dlen; } aa_xent;
struct AAEntryXATBlob_impl { aa_xent *e; uint32_t n, cap; uint8_t *enc; size_t enclen; };
AAEntryXATBlob AAX(AAEntryXATBlobCreate)(void) { return (AAEntryXATBlob)calloc(1, sizeof(struct AAEntryXATBlob_impl)); }
int AAX(AAEntryXATBlobClear)(AAEntryXATBlob x) {
    if (!x) return -1;
    for (uint32_t i = 0; i < x->n; i++) { free(x->e[i].key); free(x->e[i].data); }
    x->n = 0; free(x->enc); x->enc = 0; x->enclen = 0;
    return 0;
}
void AAX(AAEntryXATBlobDestroy)(AAEntryXATBlob x) { if (x) { AAX(AAEntryXATBlobClear)(x); free(x->e); free(x); } }
static int xent_set(aa_xent *e, const char *key, const uint8_t *d, size_t n) {
    size_t kl = strlen(key);
    char *k = (char *)malloc(kl + 1);
    uint8_t *dd = (uint8_t *)malloc(n ? n : 1);
    if (!k || !dd) { free(k); free(dd); return -1; }
    memcpy(k, key, kl + 1);
    if (n) memcpy(dd, d, n);
    e->key = k; e->klen = kl; e->data = dd; e->dlen = n;
    return 0;
}
int AAX(AAEntryXATBlobAppendEntry)(AAEntryXATBlob x, const char *key, const uint8_t *d, size_t n) {
    if (!x || !key || (n && !d)) return -1;
    if (x->n == x->cap) {
        uint32_t nc = x->cap ? x->cap * 2 : 8;
        aa_xent *ne = (aa_xent *)realloc(x->e, nc * sizeof(aa_xent));
        if (!ne) return -1;
        x->e = ne; x->cap = nc;
    }
    if (xent_set(&x->e[x->n], key, d, n) < 0) return -1;
    x->n++;
    return 0;
}
int AAX(AAEntryXATBlobSetEntry)(AAEntryXATBlob x, uint32_t i, const char *key, const uint8_t *d, size_t n) {
    if (!x || !key || (n && !d)) return -1;
    if (i >= x->n) return AAX(AAEntryXATBlobAppendEntry)(x, key, d, n);
    aa_xent ne;
    if (xent_set(&ne, key, d, n) < 0) return -1;
    free(x->e[i].key); free(x->e[i].data); x->e[i] = ne;
    return 0;
}
int AAX(AAEntryXATBlobRemoveEntry)(AAEntryXATBlob x, uint32_t i) {
    if (!x || i >= x->n) return -1;
    free(x->e[i].key); free(x->e[i].data);
    memmove(&x->e[i], &x->e[i + 1], (x->n - i - 1) * sizeof(aa_xent));
    x->n--;
    return 0;
}
uint32_t AAX(AAEntryXATBlobGetEntryCount)(AAEntryXATBlob x) { return x ? x->n : 0; }
int AAX(AAEntryXATBlobGetEntry)(AAEntryXATBlob x, uint32_t i, size_t kcap, char *key, size_t *klen,
                                size_t dcap, uint8_t *data, size_t *dlen) {
    if (!x || i >= x->n) return -1;
    aa_xent *e = &x->e[i];
    if (klen) *klen = e->klen;
    if (dlen) *dlen = e->dlen;
    if (key) { if (kcap < e->klen + 1) return -1; memcpy(key, e->key, e->klen + 1); }
    if (data) { if (dcap < e->dlen) return -1; memcpy(data, e->data, e->dlen); }
    return 0;
}
static int xat_encode(AAEntryXATBlob x) {
    size_t n = 0;
    for (uint32_t i = 0; i < x->n; i++) n += 4 + x->e[i].klen + 1 + x->e[i].dlen;
    uint8_t *b = (uint8_t *)malloc(n ? n : 1), *p = b;
    if (!b) return -1;
    for (uint32_t i = 0; i < x->n; i++) {
        aa_xent *e = &x->e[i];
        size_t r = 4 + e->klen + 1 + e->dlen;
        if (r > 0xffffffffu) { free(b); return -1; }
        put_le(p, r, 4); memcpy(p + 4, e->key, e->klen + 1); memcpy(p + 5 + e->klen, e->data, e->dlen); p += r;
    }
    free(x->enc); x->enc = b; x->enclen = n;
    return 0;
}
size_t AAX(AAEntryXATBlobGetEncodedSize)(AAEntryXATBlob x) { return (x && xat_encode(x) == 0) ? x->enclen : 0; }
const uint8_t *AAX(AAEntryXATBlobGetEncodedData)(AAEntryXATBlob x) { return (x && xat_encode(x) == 0) ? x->enc : 0; }
static int xat_decode(AAEntryXATBlob x, const uint8_t *d, size_t n) {
    size_t i = 0;
    while (i < n) {
        if (n - i < 5) return -1;
        size_t r = (size_t)get_le(d + i, 4);
        if (r < 5 || r > n - i) return -1;
        size_t kl = 0;
        while (kl < r - 4 && d[i + 4 + kl]) kl++;
        if (kl == r - 4) return -1;
        if (AAX(AAEntryXATBlobAppendEntry)(x, (const char *)d + i + 4, d + i + 5 + kl, r - 5 - kl) < 0) return -1;
        i += r;
    }
    return 0;
}
AAEntryXATBlob AAX(AAEntryXATBlobCreateWithEncodedData)(const uint8_t *d, size_t n) {
    if (n && !d) return 0;
    AAEntryXATBlob x = AAX(AAEntryXATBlobCreate)();
    if (x && xat_decode(x, d, n) < 0) { AAX(AAEntryXATBlobDestroy)(x); return 0; }
    return x;
}
static char *path_join(const char *dir, const char *path) {
    size_t a = dir ? strlen(dir) : 0, b = path ? strlen(path) : 0;
    char *r = (char *)malloc(a + b + 2);
    if (!r) return 0;
    if (a) memcpy(r, dir, a);
    size_t n = a;
    if (b) { if (n && r[n - 1] != '/') r[n++] = '/'; memcpy(r + n, path, b); n += b; }
    if (!n) r[n++] = '.';
    r[n] = 0;
    return r;
}
AAEntryXATBlob AAX(AAEntryXATBlobCreateWithPath)(const char *dir, const char *path, AAFlagSet flags) {
    char *full = path_join(dir, path);
    if (!full) return 0;
    AAEntryXATBlob x = AAX(AAEntryXATBlobCreate)();
    ssize_t n = x ? listxattr(full, 0, 0, XATTR_NOFOLLOW) : -1;
    if (n < 0) { AAX(AAEntryXATBlobDestroy)(x); free(full); return 0; }
    char *names = (char *)malloc((size_t)n + 1);
    if (n && names) n = listxattr(full, names, (size_t)n, XATTR_NOFOLLOW);
    for (ssize_t i = 0; names && i < n;) {
        const char *k = names + i;
        ssize_t vl = getxattr(full, k, 0, 0, 0, XATTR_NOFOLLOW);
        if (vl >= 0) {
            uint8_t *v = (uint8_t *)malloc((size_t)vl + 1);
            if (v && (vl == 0 || getxattr(full, k, v, (size_t)vl, 0, XATTR_NOFOLLOW) == vl))
                AAX(AAEntryXATBlobAppendEntry)(x, k, v, (size_t)vl);
            free(v);
        }
        i += (ssize_t)strlen(k) + 1;
    }
    free(names); free(full);
    return x;
}
int AAX(AAEntryXATBlobApplyToPath)(AAEntryXATBlob x, const char *dir, const char *path, AAFlagSet flags) {
    if (!x) return -1;
    char *full = path_join(dir, path);
    if (!full) return -1;
    int r = 0;
    if (flags & F_REPLACE_ATTRS) {   /* tira os que não estão no blob */
        ssize_t n = listxattr(full, 0, 0, XATTR_NOFOLLOW);
        char *names = n > 0 ? (char *)malloc((size_t)n) : 0;
        if (names && listxattr(full, names, (size_t)n, XATTR_NOFOLLOW) == n)
            for (ssize_t i = 0; i < n; i += (ssize_t)strlen(names + i) + 1) {
                int tem = 0;
                for (uint32_t j = 0; j < x->n; j++) if (!strcmp(x->e[j].key, names + i)) tem = 1;
                if (!tem) removexattr(full, names + i, XATTR_NOFOLLOW);
            }
        free(names);
    }
    for (uint32_t i = 0; i < x->n; i++)
        if (setxattr(full, x->e[i].key, x->e[i].data, x->e[i].dlen, 0, XATTR_NOFOLLOW) < 0 &&
            !((flags & F_IGNORE_EPERM) && aa_errno == 1))
            r = -1;
    free(full);
    return r;
}

/* ------------------------------------------------------------------------------- AAHeaderCreateWithPath */
static int set_ts(AAHeader h, uint32_t key, struct timespec ts) { AAFieldKey k; k.ikey = key; return AAX(AAHeaderSetFieldTimespec)(h, ~0u, k, &ts); }
static int set_u(AAHeader h, uint32_t key, uint64_t v) { AAFieldKey k; k.ikey = key; return AAX(AAHeaderSetFieldUInt)(h, ~0u, k, v); }
static uint32_t entry_type(mode_t m) {
    switch (m & 0170000) {
    case 0100000: return 'F'; case 0040000: return 'D'; case 0120000: return 'L'; case 0010000: return 'P';
    case 0020000: return 'C'; case 0060000: return 'B'; case 0140000: return 'S'; case 0160000: return 'W';
    }
    return 0;
}
static int ks_has(AAFieldKeySet s, uint32_t k) { uint32_t p; return s && ks_find(s, k, &p); }

AAHeader AAX(AAHeaderCreateWithPath)(AAFieldKeySet ks, const char *dir, const char *path, AAFlagSet flags) {
    if (!ks || !dir || !path) return 0;
    char *full = path_join(dir, path);
    if (!full) return 0;
    aa_stat_t st;
    if (lstat(full, &st) < 0) { free(full); return 0; }
    uint32_t ty = entry_type(ST_MODE(st));
    AAHeader h = AAX(AAHeaderCreate)();
    if (!h || !ty) { AAX(AAHeaderDestroy)(h); free(full); return 0; }
    AAFieldKey k;
    int bad = 0;
    if (ks_has(ks, K_TYP)) bad |= set_u(h, K_TYP, ty);
    if (ks_has(ks, K_PAT)) { k.ikey = K_PAT; bad |= AAX(AAHeaderSetFieldString)(h, ~0u, k, path, strlen(path)); }
    if (ty == 'L' && ks_has(ks, K_LNK)) {
        char lb[1025]; ssize_t n = readlink(full, lb, 1024);
        if (n >= 0) { k.ikey = K_LNK; bad |= AAX(AAHeaderSetFieldString)(h, ~0u, k, lb, (size_t)n); }
    }
    if ((ty == 'C' || ty == 'B') && ks_has(ks, K_DEV)) bad |= set_u(h, K_DEV, (uint32_t)st.st_rdev);
    if (ks_has(ks, K_UID)) bad |= set_u(h, K_UID, st.st_uid);
    if (ks_has(ks, K_GID)) bad |= set_u(h, K_GID, st.st_gid);
    if (ks_has(ks, K_MOD)) bad |= set_u(h, K_MOD, ST_MODE(st) & 07777);
    if (ks_has(ks, K_FLG)) bad |= set_u(h, K_FLG, st.st_flags);
    if (ks_has(ks, K_CTM)) bad |= set_ts(h, K_CTM, ST_BTIM(st));
    if (ks_has(ks, K_MTM)) bad |= set_ts(h, K_MTM, ST_MTIM(st));
    if (ks_has(ks, K_INO)) bad |= set_u(h, K_INO, st.st_ino);
    if (ks_has(ks, K_NLK) && st.st_nlink > 1) bad |= set_u(h, K_NLK, st.st_nlink);
    if (ty == 'F') {
        if (ks_has(ks, K_SIZ)) bad |= set_u(h, K_SIZ, (uint64_t)st.st_size);
        if (ks_has(ks, K_DUZ)) bad |= set_u(h, K_DUZ, (uint64_t)st.st_blocks * 512);
        aa_hasher hz; memset(&hz, 0, sizeof(hz));
        static const uint32_t hk[6] = { 0, K_CKS, K_SH1, K_SH2, K_SH3, K_SH5 };
        int any = 0;
        for (int i = 1; i <= 5; i++) if (ks_has(ks, hk[i])) { hz.want[i] = 1; any = 1; }
        if (any) {
            int fd = open(full, 0);
            if (fd < 0) bad = 1;
            else {
                uint8_t *buf = (uint8_t *)malloc(1 << 16);
                hz_init(&hz);
                ssize_t r;
                while (buf && (r = read(fd, buf, 1 << 16)) > 0) hz_update(&hz, buf, (size_t)r);
                free(buf); close(fd);
                uint8_t out[6][64];
                hz_final(&hz, out);
                for (int i = 1; i <= 5; i++) if (hz.want[i]) { k.ikey = hk[i]; bad |= AAX(AAHeaderSetFieldHash)(h, ~0u, k, (uint32_t)i, out[i]); }
            }
        }
    }
    /* os blobs (DAT, XAT) não entram aqui: quem grava a entrada (AAArchiveStreamWritePathList) os acrescenta */
    free(full);
    if (bad) { AAX(AAHeaderDestroy)(h); return 0; }
    return h;
}

/* ------------------------------------------------------------------------------------------------------ AAPathList */
struct AAPathList_impl { char **p; uint64_t n, cap; };
static int pl_add(AAPathList l, const char *s) {
    if (l->n == l->cap) {
        uint64_t nc = l->cap ? l->cap * 2 : 64;
        char **np = (char **)realloc(l->p, nc * sizeof(char *));
        if (!np) return -1;
        l->p = np; l->cap = nc;
    }
    if (!(l->p[l->n] = strdup(s))) return -1;
    l->n++;
    return 0;
}
static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* pré-ordem, nomes de cada pasta em ordem de bytes */
static int pl_walk(AAPathList l, const char *dir, const char *rel, void *md, AAEntryMessageProc mp, int depth) {
    char *full = path_join(dir, rel);
    if (!full) return -1;
    aa_stat_t st;
    if (lstat(full, &st) < 0) {
        int r = mp ? mp(md, MSG_SFAIL, rel, 0) : 0;
        free(full);
        return r < 0 ? -1 : 0;
    }
    if (*rel || depth == 0) {
        int r = mp ? mp(md, MSG_EXCLUDE, rel, 0) : 0;
        if (r < 0) { free(full); return -1; }
        if (r > 0) { free(full); return 0; }
        if (pl_add(l, rel) < 0) { free(full); return -1; }
    }
    if ((ST_MODE(st) & 0170000) == 0040000) {
        int r = mp ? mp(md, MSG_PRUNE, rel, 0) : 0;
        if (r < 0) { free(full); return -1; }
        if (r > 0) { free(full); return 0; }
        void *d = opendir(full);
        if (!d) { int q = mp ? mp(md, MSG_SFAIL, rel, 0) : 0; free(full); return q < 0 ? -1 : 0; }
        char **nm = 0; size_t nn = 0, nc = 0;
#ifdef MOS_HOST_TEST
        struct dirent *e;
#else
        aa_dirent_t *e;
#endif
        while ((e = readdir(d))) {
            const char *s = e->d_name;
            if (!strcmp(s, ".") || !strcmp(s, "..")) continue;
            if (nn == nc) { nc = nc ? nc * 2 : 32; char **x = (char **)realloc(nm, nc * sizeof(char *)); if (!x) break; nm = x; }
            if (!(nm[nn] = strdup(s))) break;
            nn++;
        }
        closedir(d);
        if (nn) qsort(nm, nn, sizeof(char *), cmp_str);
        int rc = 0;
        for (size_t i = 0; i < nn; i++) {
            if (!rc) {
                size_t a = strlen(rel), b = strlen(nm[i]);
                char *sub = (char *)malloc(a + b + 2);
                if (!sub) rc = -1;
                else {
                    memcpy(sub, rel, a); size_t o = a;
                    if (a) sub[o++] = '/';
                    memcpy(sub + o, nm[i], b + 1);
                    rc = pl_walk(l, dir, sub, md, mp, depth + 1);
                    free(sub);
                }
            }
            free(nm[i]);
        }
        free(nm);
        free(full);
        return rc;
    }
    free(full);
    return 0;
}
void AAX(AAPathListDestroy)(AAPathList l) {
    if (!l) return;
    for (uint64_t i = 0; i < l->n; i++) free(l->p[i]);
    free(l->p); free(l);
}
AAPathList AAX(AAPathListCreateWithDirectoryContents)(const char *dir, const char *path, void *md, AAEntryMessageProc mp,
                                                     AAFlagSet flags, int nthreads) {
    if (!dir) return 0;
    AAPathList l = (AAPathList)calloc(1, sizeof(struct AAPathList_impl));
    if (!l) return 0;
    if (pl_walk(l, dir, path ? path : "", md, mp, 0) < 0) { AAX(AAPathListDestroy)(l); return 0; }
    return l;
}
AAPathList AAX(AAPathListCreateWithPath)(const char *dir, const char *path) {
    if (!dir || !path) return 0;
    AAPathList l = (AAPathList)calloc(1, sizeof(struct AAPathList_impl));
    if (l && pl_add(l, path) < 0) { AAX(AAPathListDestroy)(l); return 0; }
    return l;
}
#define PL_NONE 0xffffffffffffffffull
uint64_t AAX(AAPathListNodeFirst)(AAPathList l) { return (l && l->n) ? 0 : PL_NONE; }
uint64_t AAX(AAPathListNodeNext)(AAPathList l, uint64_t n) { return (l && n + 1 < l->n) ? n + 1 : PL_NONE; }
int AAX(AAPathListNodeGetPath)(AAPathList l, uint64_t n, size_t cap, char *path, size_t *len) {
    if (!l || n >= l->n) return -1;
    size_t s = strlen(l->p[n]);
    if (len) *len = s;
    if (path) { if (cap < s + 1) return -1; memcpy(path, l->p[n], s + 1); }
    return 0;
}

/* ----------------------------------------------------------------------------------------------------- AAByteStream */
struct AAByteStream_impl {
    void *arg;
    AAByteStreamReadProc rd; AAByteStreamPReadProc prd; AAByteStreamWriteProc wr; AAByteStreamPWriteProc pwr;
    AAByteStreamSeekProc sk; AAByteStreamCancelProc cn; AAByteStreamCloseProc cl;
    int cancelled;
};
AAByteStream AAX(AACustomByteStreamOpen)(void) { return (AAByteStream)calloc(1, sizeof(struct AAByteStream_impl)); }
void AAX(AACustomByteStreamSetData)(AAByteStream s, void *d) { if (s) s->arg = d; }
void AAX(AACustomByteStreamSetCloseProc)(AAByteStream s, AAByteStreamCloseProc p) { if (s) s->cl = p; }
void AAX(AACustomByteStreamSetReadProc)(AAByteStream s, AAByteStreamReadProc p) { if (s) s->rd = p; }
void AAX(AACustomByteStreamSetPReadProc)(AAByteStream s, AAByteStreamPReadProc p) { if (s) s->prd = p; }
void AAX(AACustomByteStreamSetWriteProc)(AAByteStream s, AAByteStreamWriteProc p) { if (s) s->wr = p; }
void AAX(AACustomByteStreamSetPWriteProc)(AAByteStream s, AAByteStreamPWriteProc p) { if (s) s->pwr = p; }
void AAX(AACustomByteStreamSetSeekProc)(AAByteStream s, AAByteStreamSeekProc p) { if (s) s->sk = p; }
void AAX(AACustomByteStreamSetCancelProc)(AAByteStream s, AAByteStreamCancelProc p) { if (s) s->cn = p; }

ssize_t AAX(AAByteStreamWrite)(AAByteStream s, const void *b, size_t n) {
    if (!s || !s->wr || s->cancelled) return -1;
    return s->wr(s->arg, b, n);
}
ssize_t AAX(AAByteStreamPWrite)(AAByteStream s, const void *b, size_t n, off_t o) {
    if (!s || !s->pwr || s->cancelled) return -1;
    return s->pwr(s->arg, b, n, o);
}
ssize_t AAX(AAByteStreamRead)(AAByteStream s, void *b, size_t n) {
    if (!s || !s->rd || s->cancelled) return -1;
    return s->rd(s->arg, b, n);
}
ssize_t AAX(AAByteStreamPRead)(AAByteStream s, void *b, size_t n, off_t o) {
    if (!s || !s->prd || s->cancelled) return -1;
    return s->prd(s->arg, b, n, o);
}
off_t AAX(AAByteStreamSeek)(AAByteStream s, off_t o, int w) {
    if (!s || !s->sk || s->cancelled) return -1;
    return s->sk(s->arg, o, w);
}
void AAX(AAByteStreamCancel)(AAByteStream s) {
    if (!s) return;
    s->cancelled = 1;
    if (s->cn) s->cn(s->arg);
}
int AAX(AAByteStreamClose)(AAByteStream s) {
    if (!s) return 0;
    int r = s->cl ? s->cl(s->arg) : 0;
    free(s);
    return r;
}
/* lê/grava tudo (os procs podem devolver menos que o pedido) */
static ssize_t bs_read_all(AAByteStream s, void *b, size_t n) {
    size_t t = 0;
    while (t < n) {
        ssize_t r = AAX(AAByteStreamRead)(s, (uint8_t *)b + t, n - t);
        if (r < 0) return -1;
        if (r == 0) break;
        t += (size_t)r;
    }
    return (ssize_t)t;
}
static int bs_write_all(AAByteStream s, const void *b, size_t n) {
    size_t t = 0;
    while (t < n) {
        ssize_t r = AAX(AAByteStreamWrite)(s, (const uint8_t *)b + t, n - t);
        if (r <= 0) return -1;
        t += (size_t)r;
    }
    return 0;
}
static ssize_t bs_pread_all(AAByteStream s, void *b, size_t n, off_t o) {
    size_t t = 0;
    while (t < n) {
        ssize_t r = AAX(AAByteStreamPRead)(s, (uint8_t *)b + t, n - t, o + (off_t)t);
        if (r < 0) return -1;
        if (r == 0) break;
        t += (size_t)r;
    }
    return (ssize_t)t;
}

/* arquivo */
typedef struct { int fd, autoclose; } fs_arg;
static ssize_t fs_rd(void *a, void *b, size_t n) { return read(((fs_arg *)a)->fd, b, n); }
static ssize_t fs_prd(void *a, void *b, size_t n, off_t o) { return pread(((fs_arg *)a)->fd, b, n, o); }
static ssize_t fs_wr(void *a, const void *b, size_t n) { return write(((fs_arg *)a)->fd, b, n); }
static ssize_t fs_pwr(void *a, const void *b, size_t n, off_t o) { return pwrite(((fs_arg *)a)->fd, b, n, o); }
static off_t fs_sk(void *a, off_t o, int w) { return lseek(((fs_arg *)a)->fd, o, w); }
static int fs_cl(void *a) {
    fs_arg *f = (fs_arg *)a; int r = 0;
    if (f->autoclose) r = close(f->fd) < 0 ? -1 : 0;
    free(f);
    return r;
}
AAByteStream AAX(AAFileStreamOpenWithFD)(int fd, int autoclose) {
    if (fd < 0) return 0;
    fs_arg *f = (fs_arg *)malloc(sizeof(fs_arg));
    AAByteStream s = AAX(AACustomByteStreamOpen)();
    if (!f || !s) { free(f); free(s); return 0; }
    f->fd = fd; f->autoclose = autoclose;
    s->arg = f; s->rd = fs_rd; s->prd = fs_prd; s->wr = fs_wr; s->pwr = fs_pwr; s->sk = fs_sk; s->cl = fs_cl;
    return s;
}
AAByteStream AAX(AAFileStreamOpenWithPath)(const char *path, int flags, mode_t mode) {
    if (!path) return 0;
    int fd = open(path, flags, (int)mode);
    if (fd < 0) return 0;
    AAByteStream s = AAX(AAFileStreamOpenWithFD)(fd, 1);
    if (!s) close(fd);
    return s;
}
AAByteStream AAX(AATempFileStreamOpen)(void) {
    char t[] = "/tmp/com.apple.AppleArchive.XXXXXXXX";
    int fd = mkstemp(t);
    if (fd < 0) return 0;
    unlink(t);   /* some quando o fluxo fecha */
    AAByteStream s = AAX(AAFileStreamOpenWithFD)(fd, 1);
    if (!s) close(fd);
    return s;
}

/* pipe com buffer compartilhado: a escrita espera espaço, a leitura espera dados até o fim da escrita */
typedef struct {
    aa_mutex_t mu; aa_cond_t cv;
    uint8_t *buf; size_t cap, head, used;
    int wclosed, rclosed, cancelled, refs;
} pipe_st;
static void pipe_unref(pipe_st *p) {
    pthread_mutex_lock(&p->mu);
    int last = --p->refs == 0;
    pthread_mutex_unlock(&p->mu);
    if (last) { pthread_cond_destroy(&p->cv); pthread_mutex_destroy(&p->mu); free(p->buf); free(p); }
}
static ssize_t pipe_wr(void *a, const void *b, size_t n) {
    pipe_st *p = (pipe_st *)a; size_t t = 0;
    pthread_mutex_lock(&p->mu);
    while (t < n) {
        while (p->used == p->cap && !p->rclosed && !p->cancelled) pthread_cond_wait(&p->cv, &p->mu);
        if (p->rclosed || p->cancelled) { pthread_mutex_unlock(&p->mu); return t ? (ssize_t)t : -1; }
        size_t tail = (p->head + p->used) % p->cap, c = p->cap - p->used;
        if (c > p->cap - tail) c = p->cap - tail;
        if (c > n - t) c = n - t;
        memcpy(p->buf + tail, (const uint8_t *)b + t, c);
        p->used += c; t += c;
        pthread_cond_broadcast(&p->cv);
    }
    pthread_mutex_unlock(&p->mu);
    return (ssize_t)t;
}
static ssize_t pipe_rd(void *a, void *b, size_t n) {
    pipe_st *p = (pipe_st *)a;
    pthread_mutex_lock(&p->mu);
    while (!p->used && !p->wclosed && !p->cancelled) pthread_cond_wait(&p->cv, &p->mu);
    if (p->cancelled) { pthread_mutex_unlock(&p->mu); return -1; }
    size_t c = p->used < n ? p->used : n, t = 0;
    while (t < c) {
        size_t k = p->cap - p->head; if (k > c - t) k = c - t;
        memcpy((uint8_t *)b + t, p->buf + p->head, k);
        p->head = (p->head + k) % p->cap; p->used -= k; t += k;
    }
    pthread_cond_broadcast(&p->cv);
    pthread_mutex_unlock(&p->mu);
    return (ssize_t)c;
}
static void pipe_cn(void *a) {
    pipe_st *p = (pipe_st *)a;
    pthread_mutex_lock(&p->mu); p->cancelled = 1; pthread_cond_broadcast(&p->cv); pthread_mutex_unlock(&p->mu);
}
static int pipe_wcl(void *a) {
    pipe_st *p = (pipe_st *)a;
    pthread_mutex_lock(&p->mu); p->wclosed = 1; pthread_cond_broadcast(&p->cv); pthread_mutex_unlock(&p->mu);
    pipe_unref(p);
    return 0;
}
static int pipe_rcl(void *a) {
    pipe_st *p = (pipe_st *)a;
    pthread_mutex_lock(&p->mu); p->rclosed = 1; pthread_cond_broadcast(&p->cv); pthread_mutex_unlock(&p->mu);
    pipe_unref(p);
    return 0;
}
int AAX(AASharedBufferPipeOpen)(AAByteStream *os, AAByteStream *is, size_t cap) {
    if (!os || !is || !cap) return -1;
    pipe_st *p = (pipe_st *)calloc(1, sizeof(pipe_st));
    AAByteStream o = AAX(AACustomByteStreamOpen)(), i = AAX(AACustomByteStreamOpen)();
    if (p) p->buf = (uint8_t *)malloc(cap);
    if (!p || !p->buf || !o || !i) { if (p) free(p->buf); free(p); free(o); free(i); return -1; }
    pthread_mutex_init(&p->mu, 0); pthread_cond_init(&p->cv, 0);
    p->cap = cap; p->refs = 2;
    o->arg = p; o->wr = pipe_wr; o->cn = pipe_cn; o->cl = pipe_wcl;
    i->arg = p; i->rd = pipe_rd; i->cn = pipe_cn; i->cl = pipe_rcl;
    *os = o; *is = i;
    return 0;
}

/* ------------------------------------------------------------------------------------- compressão em blocos (pbz) */
static int lib_alg(uint32_t a) {   /* algoritmo do libcompression para o algoritmo do AppleArchive */
    switch (a) { case 0x100: return 0x100; case 0x505: return 0x205; case 0x306: return 0x306;
                 case 0x801: return 0x801; case 0x702: return 0x702; case 0xD05: return 0xD05; }
    return -1;
}
static char alg_char(uint32_t a) {
    switch (a) { case 0: return '-'; case 0x100: return '4'; case 0x505: return 'z'; case 0x306: return 'x';
                 case 0x801: return 'e'; case 0x702: return 'b'; case 0xD05: return 'r'; }
    return 0;
}
static uint32_t char_alg(uint8_t c) {
    switch (c) { case '-': return 0; case '4': return 0x100; case 'z': return 0x505; case 'x': return 0x306;
                 case 'e': return 0x801; case 'b': return 0x702; case 'r': return 0xD05; }
    return 0xffffffffu;
}
static uint32_t adler32(const uint8_t *p, size_t n) {
    uint32_t a = 1, b = 0;
    while (n) {
        size_t k = n < 5552 ? n : 5552; n -= k;
        while (k--) { a += *p++; b += a; }
        a %= 65521; b %= 65521;
    }
    return (b << 16) | a;
}
/* bloco comprimido; devolve 0 se não ganhou nada (o bloco vai cru) */
static size_t blk_encode(uint32_t alg, uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    if (!alg) return 0;
    int la = lib_alg(alg);
    if (la < 0) return 0;
    if (alg == 0x505) {
        if (dn < 7) return 0;
        size_t n = compression_encode_buffer(dst + 2, dn - 6, src, sn, 0, la);
        if (!n) return 0;
        dst[0] = 0x78; dst[1] = 0x5e;
        uint32_t ad = adler32(src, sn);
        dst[2 + n] = (uint8_t)(ad >> 24); dst[3 + n] = (uint8_t)(ad >> 16); dst[4 + n] = (uint8_t)(ad >> 8); dst[5 + n] = (uint8_t)ad;
        n += 6;
        return n < sn ? n : 0;
    }
    size_t n = compression_encode_buffer(dst, dn, src, sn, 0, la);
    return (n && n < sn) ? n : 0;
}
static int blk_decode(uint32_t alg, uint8_t *dst, size_t dn, const uint8_t *src, size_t sn) {
    if (sn == dn) { memcpy(dst, src, dn); return 0; }
    int la = lib_alg(alg);
    if (!alg || la < 0) return -1;
    if (alg == 0x505) {
        if (sn < 6 || (src[0] & 0x0f) != 8) return -1;
        size_t n = compression_decode_buffer(dst, dn, src + 2, sn - 6, 0, la);
        if (n != dn) return -1;
        uint32_t ad = ((uint32_t)src[sn - 4] << 24) | ((uint32_t)src[sn - 3] << 16) | ((uint32_t)src[sn - 2] << 8) | src[sn - 1];
        return adler32(dst, dn) == ad ? 0 : -1;
    }
    return compression_decode_buffer(dst, dn, src, sn, 0, la) == dn ? 0 : -1;
}

typedef struct {
    AAByteStream out; uint32_t alg; size_t bs;
    uint8_t *buf, *tmp; size_t n; int err;
} cz_out;
static int cz_flush(cz_out *c) {
    if (!c->n) return 0;
    size_t cn = blk_encode(c->alg, c->tmp, c->bs + 64, c->buf, c->n);
    uint8_t h[16];
    put_be(h, c->n); put_be(h + 8, cn ? cn : c->n);
    if (bs_write_all(c->out, h, 16) < 0 || bs_write_all(c->out, cn ? c->tmp : c->buf, cn ? cn : c->n) < 0) return -1;
    c->n = 0;
    return 0;
}
static ssize_t cz_wr(void *a, const void *b, size_t n) {
    cz_out *c = (cz_out *)a; size_t t = 0;
    if (c->err) return -1;
    while (t < n) {
        size_t k = c->bs - c->n; if (k > n - t) k = n - t;
        memcpy(c->buf + c->n, (const uint8_t *)b + t, k); c->n += k; t += k;
        if (c->n == c->bs && cz_flush(c) < 0) { c->err = 1; return -1; }
    }
    return (ssize_t)t;
}
static void cz_cn(void *a) { ((cz_out *)a)->err = 1; }
static int cz_cl(void *a) {
    cz_out *c = (cz_out *)a;
    int r = c->err ? -1 : cz_flush(c);
    free(c->buf); free(c->tmp); free(c);
    return r;
}
static AAByteStream cz_open(AAByteStream out, uint32_t alg, size_t bs) {
    cz_out *c = (cz_out *)calloc(1, sizeof(cz_out));
    AAByteStream s = AAX(AACustomByteStreamOpen)();
    if (c) { c->buf = (uint8_t *)malloc(bs); c->tmp = (uint8_t *)malloc(bs + 64); }
    if (!c || !s || !c->buf || !c->tmp) { if (c) { free(c->buf); free(c->tmp); } free(c); free(s); return 0; }
    c->out = out; c->alg = alg; c->bs = bs;
    s->arg = c; s->wr = cz_wr; s->cn = cz_cn; s->cl = cz_cl;
    return s;
}
AAByteStream AAX(AACompressionOutputStreamOpen)(AAByteStream out, uint32_t alg, size_t bs, AAFlagSet flags, int nthreads) {
    char ch = alg_char(alg);
    if (!out || !ch || !bs) return 0;
    if (alg && compression_encode_buffer((uint8_t[64]){0}, 64, (const uint8_t *)"aaaaaaaaaaaaaaaa", 16, 0, lib_alg(alg)) == 0)
        return 0;   /* o libcompression do mOS não tem esse codec */
    uint8_t h[12] = { 'p', 'b', 'z', (uint8_t)ch };
    put_be(h + 4, bs);
    if (bs_write_all(out, h, 12) < 0) return 0;
    return cz_open(out, alg, bs);
}
/* lê o cabeçalho e o índice dos blocos de um fluxo pbz com pread */
typedef struct { uint64_t raw_off, raw, src_off, src; } blk_ent;
static int pbz_index(AAByteStream in, uint32_t *alg, uint64_t *bs, blk_ent **out, size_t *nout, uint64_t *end) {
    uint8_t h[16];
    if (bs_pread_all(in, h, 12, 0) != 12 || memcmp(h, "pbz", 3)) return -1;
    *alg = char_alg(h[3]); *bs = get_be(h + 4);
    if (*alg == 0xffffffffu || !*bs) return -1;
    blk_ent *v = 0; size_t n = 0, cap = 0; uint64_t off = 12, raw = 0;
    for (;;) {
        ssize_t r = bs_pread_all(in, h, 16, (off_t)off);
        if (r == 0) break;
        if (r != 16) { free(v); return -1; }
        if (n == cap) { cap = cap ? cap * 2 : 64; blk_ent *x = (blk_ent *)realloc(v, cap * sizeof(blk_ent)); if (!x) { free(v); return -1; } v = x; }
        v[n].raw_off = raw; v[n].raw = get_be(h); v[n].src_off = off + 16; v[n].src = get_be(h + 8);
        if (v[n].raw > *bs || v[n].src > v[n].raw + 1024) { free(v); return -1; }
        raw += v[n].raw; off += 16 + v[n].src; n++;
    }
    *out = v; *nout = n; *end = off;
    return 0;
}
AAByteStream AAX(AACompressionOutputStreamOpenExisting)(AAByteStream out, AAFlagSet flags, int nthreads) {
    uint32_t alg; uint64_t bs, end; blk_ent *v; size_t n;
    if (!out || pbz_index(out, &alg, &bs, &v, &n, &end) < 0) return 0;
    /* o último bloco incompleto volta para o buffer e é regravado */
    uint64_t pos = end; uint8_t *pend = 0; size_t np = 0;
    if (n && v[n - 1].raw < bs) {
        blk_ent *b = &v[n - 1];
        uint8_t *src = (uint8_t *)malloc(b->src ? b->src : 1);
        pend = (uint8_t *)malloc(b->raw ? b->raw : 1);
        if (!src || !pend || bs_pread_all(out, src, b->src, (off_t)b->src_off) != (ssize_t)b->src ||
            blk_decode(alg, pend, b->raw, src, b->src) < 0) { free(src); free(pend); free(v); return 0; }
        free(src);
        np = b->raw; pos = b->src_off - 16;
    }
    free(v);
    if (AAX(AAByteStreamSeek)(out, (off_t)pos, 0) != (off_t)pos) { free(pend); return 0; }
    AAByteStream s = cz_open(out, alg, bs);
    if (s && np) { memcpy(((cz_out *)s->arg)->buf, pend, np); ((cz_out *)s->arg)->n = np; }
    free(pend);
    return s;
}

/* descompressão sequencial */
typedef struct {
    AAByteStream in; uint32_t alg; uint64_t bs;
    uint8_t *buf, *src; size_t n, pos; int eof, err;
} dz_in;
static int dz_next(dz_in *d) {
    uint8_t h[16];
    ssize_t r = bs_read_all(d->in, h, 16);
    if (r == 0) { d->eof = 1; return 0; }
    if (r != 16) return -1;
    uint64_t raw = get_be(h), cs = get_be(h + 8);
    if (raw > d->bs || cs > raw + 1024) return -1;
    if (bs_read_all(d->in, d->src, cs) != (ssize_t)cs || blk_decode(d->alg, d->buf, raw, d->src, cs) < 0) return -1;
    d->n = raw; d->pos = 0;
    return 1;
}
static ssize_t dz_rd(void *a, void *b, size_t n) {
    dz_in *d = (dz_in *)a; size_t t = 0;
    if (d->err) return -1;
    while (t < n) {
        if (d->pos == d->n) {
            if (d->eof) break;
            int r = dz_next(d);
            if (r < 0) { d->err = 1; return t ? (ssize_t)t : -1; }
            if (r == 0) break;
            continue;
        }
        size_t k = d->n - d->pos; if (k > n - t) k = n - t;
        memcpy((uint8_t *)b + t, d->buf + d->pos, k); d->pos += k; t += k;
    }
    return (ssize_t)t;
}
static void dz_cn(void *a) { ((dz_in *)a)->err = 1; }
static int dz_cl(void *a) { dz_in *d = (dz_in *)a; free(d->buf); free(d->src); free(d); return 0; }
AAByteStream AAX(AADecompressionInputStreamOpen)(AAByteStream in, AAFlagSet flags, int nthreads) {
    uint8_t h[12];
    if (!in || bs_read_all(in, h, 12) != 12 || memcmp(h, "pbz", 3)) return 0;
    uint32_t alg = char_alg(h[3]); uint64_t bs = get_be(h + 4);
    if (alg == 0xffffffffu || !bs || bs > (1ull << 32)) return 0;
    dz_in *d = (dz_in *)calloc(1, sizeof(dz_in));
    AAByteStream s = AAX(AACustomByteStreamOpen)();
    if (d) { d->buf = (uint8_t *)malloc(bs); d->src = (uint8_t *)malloc(bs + 1024); }
    if (!d || !s || !d->buf || !d->src) { if (d) { free(d->buf); free(d->src); } free(d); free(s); return 0; }
    d->in = in; d->alg = alg; d->bs = bs;
    s->arg = d; s->rd = dz_rd; s->cn = dz_cn; s->cl = dz_cl;
    return s;
}

/* descompressão com acesso aleatório: índice dos blocos + o último bloco decodificado */
typedef struct {
    AAByteStream in; uint32_t alg; uint64_t bs, total; blk_ent *v; size_t nb;
    uint8_t *buf, *src; size_t cur; off_t pos; int err;
} rz_in;
static ssize_t rz_prd(void *a, void *b, size_t n, off_t o) {
    rz_in *r = (rz_in *)a; size_t t = 0;
    if (r->err || o < 0) return -1;
    while (t < n && (uint64_t)o + t < r->total) {
        uint64_t at = (uint64_t)o + t;
        size_t lo = 0, hi = r->nb;
        while (hi - lo > 1) { size_t m = (lo + hi) / 2; if (r->v[m].raw_off <= at) lo = m; else hi = m; }
        blk_ent *e = &r->v[lo];
        if (r->cur != lo) {
            if (bs_pread_all(r->in, r->src, e->src, (off_t)e->src_off) != (ssize_t)e->src ||
                blk_decode(r->alg, r->buf, e->raw, r->src, e->src) < 0) { r->err = 1; return -1; }
            r->cur = lo;
        }
        size_t in = (size_t)(at - e->raw_off), k = (size_t)e->raw - in;
        if (k > n - t) k = n - t;
        memcpy((uint8_t *)b + t, r->buf + in, k); t += k;
    }
    return (ssize_t)t;
}
static ssize_t rz_rd(void *a, void *b, size_t n) {
    rz_in *r = (rz_in *)a;
    ssize_t k = rz_prd(a, b, n, r->pos);
    if (k > 0) r->pos += k;
    return k;
}
static off_t rz_sk(void *a, off_t o, int w) {
    rz_in *r = (rz_in *)a;
    off_t base = w == 0 ? 0 : w == 1 ? r->pos : w == 2 ? (off_t)r->total : -1;
    if (base < 0 || base + o < 0) return -1;
    r->pos = base + o;
    return r->pos;
}
static void rz_cn(void *a) { ((rz_in *)a)->err = 1; }
static int rz_cl(void *a) { rz_in *r = (rz_in *)a; free(r->v); free(r->buf); free(r->src); free(r); return 0; }
AAByteStream AAX(AADecompressionRandomAccessInputStreamOpen)(AAByteStream in, size_t limit, AAFlagSet flags, int nthreads) {
    rz_in *r = (rz_in *)calloc(1, sizeof(rz_in));
    uint64_t end;
    if (!in || !r || pbz_index(in, &r->alg, &r->bs, &r->v, &r->nb, &end) < 0 || r->bs > (1ull << 32) ||
        (limit && limit < r->bs)) { free(r); return 0; }
    AAByteStream s = AAX(AACustomByteStreamOpen)();
    r->buf = (uint8_t *)malloc(r->bs); r->src = (uint8_t *)malloc(r->bs + 1024);
    if (!s || !r->buf || !r->src) { free(r->v); free(r->buf); free(r->src); free(r); free(s); return 0; }
    r->in = in; r->cur = (size_t)-1;
    for (size_t i = 0; i < r->nb; i++) r->total += r->v[i].raw;
    s->arg = r; s->rd = rz_rd; s->prd = rz_prd; s->sk = rz_sk; s->cn = rz_cn; s->cl = rz_cl;
    return s;
}

off_t AAX(AAByteStreamProcess)(AAByteStream in, AAByteStream out) {
    if (!in || !out) return -1;
    uint8_t *b = (uint8_t *)malloc(1 << 18);
    if (!b) return -1;
    off_t t = 0;
    for (;;) {
        ssize_t r = AAX(AAByteStreamRead)(in, b, 1 << 18);
        if (r < 0) { t = -1; break; }
        if (r == 0) break;
        if (bs_write_all(out, b, (size_t)r) < 0) { t = -1; break; }
        t += r;
    }
    free(b);
    return t;
}
off_t AAX(AARandomAccessByteStreamProcess)(AAByteStream in, AAByteStream out, off_t max, size_t bs, AAFlagSet flags, int nthreads) {
    if (!in || !out || max < 0) return -1;
    if (!bs) bs = 1 << 20;
    uint8_t *b = (uint8_t *)malloc(bs);
    if (!b) return -1;
    off_t t = 0;
    while (t < max) {
        size_t k = (size_t)(max - t) < bs ? (size_t)(max - t) : bs;
        ssize_t r = bs_pread_all(in, b, k, t);
        if (r < 0) { t = -1; break; }
        if (r == 0) break;
        size_t w = 0;
        while (w < (size_t)r) {
            ssize_t q = AAX(AAByteStreamPWrite)(out, b + w, (size_t)r - w, t + (off_t)w);
            if (q <= 0) { free(b); return -1; }
            w += (size_t)q;
        }
        t += r;
    }
    free(b);
    return t;
}

/* ------------------------------------------------------------------------------------------------- AAArchiveStream */
struct AAArchiveStream_impl {
    void *arg;
    AAArchiveStreamWriteHeaderProc wh; AAArchiveStreamWriteBlobProc wb;
    AAArchiveStreamReadHeaderProc rh; AAArchiveStreamReadBlobProc rb;
    AAArchiveStreamCancelProc cn; AAArchiveStreamCloseProc cl;
    int cancelled;
};
AAArchiveStream AAX(AACustomArchiveStreamOpen)(void) { return (AAArchiveStream)calloc(1, sizeof(struct AAArchiveStream_impl)); }
void AAX(AACustomArchiveStreamSetData)(AAArchiveStream s, void *d) { if (s) s->arg = d; }
void AAX(AACustomArchiveStreamSetCloseProc)(AAArchiveStream s, AAArchiveStreamCloseProc p) { if (s) s->cl = p; }
void AAX(AACustomArchiveStreamSetCancelProc)(AAArchiveStream s, AAArchiveStreamCancelProc p) { if (s) s->cn = p; }
void AAX(AACustomArchiveStreamSetWriteHeaderProc)(AAArchiveStream s, AAArchiveStreamWriteHeaderProc p) { if (s) s->wh = p; }
void AAX(AACustomArchiveStreamSetWriteBlobProc)(AAArchiveStream s, AAArchiveStreamWriteBlobProc p) { if (s) s->wb = p; }
void AAX(AACustomArchiveStreamSetReadHeaderProc)(AAArchiveStream s, AAArchiveStreamReadHeaderProc p) { if (s) s->rh = p; }
void AAX(AACustomArchiveStreamSetReadBlobProc)(AAArchiveStream s, AAArchiveStreamReadBlobProc p) { if (s) s->rb = p; }
int AAX(AAArchiveStreamWriteHeader)(AAArchiveStream s, AAHeader h) {
    if (!s || !h || !s->wh || s->cancelled) return -1;
    return s->wh(s->arg, h);
}
int AAX(AAArchiveStreamWriteBlob)(AAArchiveStream s, AAFieldKey k, const void *b, size_t n) {
    if (!s || !s->wb || s->cancelled || (n && !b)) return -1;
    return s->wb(s->arg, k, b, n);
}
int AAX(AAArchiveStreamReadHeader)(AAArchiveStream s, AAHeader *h) {
    if (!s || !h || !s->rh || s->cancelled) return -1;
    return s->rh(s->arg, h);
}
int AAX(AAArchiveStreamReadBlob)(AAArchiveStream s, AAFieldKey k, void *b, size_t n) {
    if (!s || !s->rb || s->cancelled || (n && !b)) return -1;
    return s->rb(s->arg, k, b, n);
}
void AAX(AAArchiveStreamCancel)(AAArchiveStream s) { if (s) { s->cancelled = 1; if (s->cn) s->cn(s->arg); } }
int AAX(AAArchiveStreamClose)(AAArchiveStream s) {
    if (!s) return 0;
    int r = s->cl ? s->cl(s->arg) : 0;
    free(s);
    return r;
}

/* blobs que a entrada atual ainda espera, na ordem do cabeçalho */
typedef struct { uint32_t key[64]; uint64_t left[64]; int n, i; } blob_q;
static void bq_load(blob_q *q, AAHeader h) {
    q->n = q->i = 0;
    for (uint32_t i = 0; i < h->n && q->n < 64; i++)
        if (h->f[i].type == FT_BLOB) { q->key[q->n] = h->f[i].key; q->left[q->n] = h->f[i].u; q->n++; }
    while (q->i < q->n && !q->left[q->i]) q->i++;
}
static int bq_take(blob_q *q, uint32_t key, size_t n) {
    if (q->i >= q->n || q->key[q->i] != (key & 0xffffff) || n > q->left[q->i]) return -1;
    q->left[q->i] -= n;
    while (q->i < q->n && !q->left[q->i]) q->i++;
    return 0;
}
static uint64_t bq_rest(blob_q *q) { uint64_t s = 0; for (int i = q->i; i < q->n; i++) s += q->left[i]; return s; }

/* codificador */
typedef struct { AAByteStream out; void *md; AAEntryMessageProc mp; blob_q q; int err; } enc_st;
static int enc_wh(void *a, AAHeader h) {
    enc_st *e = (enc_st *)a;
    if (e->err || bq_rest(&e->q)) { e->err = 1; return -1; }   /* faltou blob da entrada anterior */
    if (hdr_encode(h) < 0 || bs_write_all(e->out, h->enc, h->enclen) < 0) { e->err = 1; return -1; }
    bq_load(&e->q, h);
    return 0;
}
static int enc_wb(void *a, AAFieldKey k, const void *b, size_t n) {
    enc_st *e = (enc_st *)a;
    if (e->err || bq_take(&e->q, k.ikey, n) < 0 || bs_write_all(e->out, b, n) < 0) { e->err = 1; return -1; }
    return 0;
}
static void enc_cn(void *a) { ((enc_st *)a)->err = 1; }
static int enc_cl(void *a) { enc_st *e = (enc_st *)a; int r = (e->err || bq_rest(&e->q)) ? -1 : 0; free(e); return r; }
AAArchiveStream AAX(AAEncodeArchiveOutputStreamOpen)(AAByteStream out, void *md, AAEntryMessageProc mp, AAFlagSet flags, int nthreads) {
    if (!out) return 0;
    enc_st *e = (enc_st *)calloc(1, sizeof(enc_st));
    AAArchiveStream s = AAX(AACustomArchiveStreamOpen)();
    if (!e || !s) { free(e); free(s); return 0; }
    e->out = out; e->md = md; e->mp = mp;
    s->arg = e; s->wh = enc_wh; s->wb = enc_wb; s->cn = enc_cn; s->cl = enc_cl;
    return s;
}

/* decodificador */
typedef struct { AAByteStream in; void *md; AAEntryMessageProc mp; blob_q q; int err; uint8_t *tmp; } dec_st;
static int dec_skip(dec_st *d, uint64_t n) {
    while (n) {
        size_t k = n < (1 << 16) ? (size_t)n : (1 << 16);
        if (bs_read_all(d->in, d->tmp, k) != (ssize_t)k) return -1;
        n -= k;
    }
    return 0;
}
static int dec_rh(void *a, AAHeader *out) {
    dec_st *d = (dec_st *)a;
    if (d->err) return -1;
    if (dec_skip(d, bq_rest(&d->q)) < 0) { d->err = 1; return -1; }
    d->q.n = d->q.i = 0;
    uint8_t h6[6];
    ssize_t r = bs_read_all(d->in, h6, 6);
    if (r == 0) return 0;
    if (r != 6 || (memcmp(h6, "AA01", 4) && memcmp(h6, "YAA1", 4))) { d->err = 1; return -1; }
    size_t n = (size_t)get_le(h6 + 4, 2);
    if (n < 6) { d->err = 1; return -1; }
    uint8_t *b = (uint8_t *)malloc(n);
    if (!b) { d->err = 1; return -1; }
    memcpy(b, h6, 6);
    if (bs_read_all(d->in, b + 6, n - 6) != (ssize_t)(n - 6)) { free(b); d->err = 1; return -1; }
    AAHeader h = *out ? *out : AAX(AAHeaderCreate)();
    if (!h) { free(b); return -1; }
    AAX(AAHeaderClear)(h);
    int ok = hdr_decode(h, b, n) == 0;
    free(b);
    if (!ok) { if (!*out) AAX(AAHeaderDestroy)(h); d->err = 1; return -1; }
    *out = h;
    bq_load(&d->q, h);
    if (d->mp) {
        int pi = AAX(AAHeaderGetKeyIndex)(h, (AAFieldKey){ .ikey = K_PAT });
        const char *p = (pi >= 0 && h->f[pi].data) ? (const char *)h->f[pi].data : "";
        if (d->mp(d->md, MSG_READ, p, h) < 0) { d->err = 1; return -1; }
    }
    return 1;
}
static int dec_rb(void *a, AAFieldKey k, void *b, size_t n) {
    dec_st *d = (dec_st *)a;
    if (d->err) return -1;
    /* pula os blobs anteriores ao pedido, como o macOS */
    while (d->q.i < d->q.n && d->q.key[d->q.i] != (k.ikey & 0xffffff)) {
        if (dec_skip(d, d->q.left[d->q.i]) < 0) { d->err = 1; return -1; }
        d->q.left[d->q.i] = 0; d->q.i++;
    }
    if (bq_take(&d->q, k.ikey, n) < 0) return -1;
    if (bs_read_all(d->in, b, n) != (ssize_t)n) { d->err = 1; return -1; }
    return 0;
}
static void dec_cn(void *a) { ((dec_st *)a)->err = 1; }
static int dec_cl(void *a) { dec_st *d = (dec_st *)a; free(d->tmp); free(d); return 0; }
AAArchiveStream AAX(AADecodeArchiveInputStreamOpen)(AAByteStream in, void *md, AAEntryMessageProc mp, AAFlagSet flags, int nthreads) {
    if (!in) return 0;
    dec_st *d = (dec_st *)calloc(1, sizeof(dec_st));
    AAArchiveStream s = AAX(AACustomArchiveStreamOpen)();
    if (d) d->tmp = (uint8_t *)malloc(1 << 16);
    if (!d || !s || !d->tmp) { if (d) free(d->tmp); free(d); free(s); return 0; }
    d->in = in; d->md = md; d->mp = mp;
    s->arg = d; s->rh = dec_rh; s->rb = dec_rb; s->cn = dec_cn; s->cl = dec_cl;
    return s;
}

/* extração */
typedef struct { char *path; struct timespec mtm; int has_mtm; uint32_t mod; int has_mod; } dir_fix;
typedef struct {
    char *dir; void *md; AAEntryMessageProc mp; AAFlagSet flags;
    blob_q q; AAHeader h; char *path, *full; uint32_t type; int fd, skip, err, failed;
    uint8_t *xat; size_t xatn, xatcap;
    dir_fix *dirs; size_t nd, cd;
} ext_st;
static int ext_bad_path(const char *p) {   /* nada de absoluto nem de ".." */
    if (*p == '/') return 1;
    for (const char *s = p; *s;) {
        const char *e = s; while (*e && *e != '/') e++;
        if (e - s == 2 && s[0] == '.' && s[1] == '.') return 1;
        s = *e ? e + 1 : e;
    }
    return 0;
}
static int ext_msg(ext_st *x, uint32_t m, void *data) { return x->mp ? x->mp(x->md, m, x->path ? x->path : "", data) : 0; }
static int hget_u(AAHeader h, uint32_t k, uint64_t *v) { int i = AAX(AAHeaderGetKeyIndex)(h, (AAFieldKey){ .ikey = k }); return i >= 0 && AAX(AAHeaderGetFieldUInt)(h, (uint32_t)i, v) == 0; }
static int hget_ts(AAHeader h, uint32_t k, struct timespec *v) { int i = AAX(AAHeaderGetKeyIndex)(h, (AAFieldKey){ .ikey = k }); return i >= 0 && AAX(AAHeaderGetFieldTimespec)(h, (uint32_t)i, v) == 0; }
/* fecha a entrada atual: XAT, atributos e a mensagem de fim */
static int ext_finish(ext_st *x) {
    if (!x->h) return 0;
    int r = 0;
    if (!x->skip && !x->failed) {
        if (x->xatn) {
            AAEntryXATBlob xb = AAX(AAEntryXATBlobCreateWithEncodedData)(x->xat, x->xatn);
            if (xb) {
                int m = ext_msg(x, MSG_XXAT, xb);
                if (m >= 0 && m == 0 && AAX(AAEntryXATBlobApplyToPath)(xb, x->dir, x->path, x->flags) < 0) x->failed = 1;
                AAX(AAEntryXATBlobDestroy)(xb);
            }
        }
        AAEntryAttributes at; memset(&at, 0, sizeof(at));
        uint64_t v;
        if (hget_u(x->h, K_UID, &v)) { at.bits |= 1; at.uid = (uint32_t)v; }
        if (hget_u(x->h, K_GID, &v)) { at.bits |= 2; at.gid = (uint32_t)v; }
        if (hget_u(x->h, K_FLG, &v)) { at.bits |= 4; at.flg = (uint32_t)v; }
        if (hget_u(x->h, K_MOD, &v)) { at.bits |= 8; at.mod = (uint32_t)v; }
        if (hget_ts(x->h, K_BTM, &at.btm)) at.bits |= 16;
        if (hget_ts(x->h, K_CTM, &at.ctm)) at.bits |= 32;
        if (hget_ts(x->h, K_MTM, &at.mtm)) at.bits |= 64;
        int m = ext_msg(x, MSG_XATTR, &at);
        if (m < 0) r = -1;
        if (x->fd >= 0) { if (at.bits & 8) fchmod(x->fd, (mode_t)(at.mod & 07777)); close(x->fd); x->fd = -1; }
        if ((at.bits & 3) == 3 && lchown(x->full, at.uid, at.gid) < 0 && aa_errno != 1) x->failed = 1;
        if (x->type == 'D') {   /* modo e datas da pasta depois do conteúdo (ext_close) */
            if (x->nd == x->cd) { x->cd = x->cd ? x->cd * 2 : 32; dir_fix *nd = (dir_fix *)realloc(x->dirs, x->cd * sizeof(dir_fix)); if (nd) x->dirs = nd; else x->cd = x->nd; }
            if (x->nd < x->cd) {
                dir_fix *d = &x->dirs[x->nd++];
                d->path = strdup(x->full); d->has_mtm = !!(at.bits & 64); d->mtm = at.mtm; d->has_mod = !!(at.bits & 8); d->mod = at.mod;
            }
        } else {
            if ((at.bits & 8) && x->type != 'L' && x->type != 'F') lchmod(x->full, (mode_t)(at.mod & 07777));
            if (at.bits & 64) {
                struct timespec t[2]; t[0] = at.mtm; t[1] = at.mtm;
                utimensat(AT_FDCWD, x->full, t, AT_SYMLINK_NOFOLLOW);
            }
            if ((at.bits & 4) && at.flg) lchflags(x->full, at.flg);
        }
    }
    if (x->fd >= 0) { close(x->fd); x->fd = -1; }
    if (!x->skip) { if (ext_msg(x, x->failed ? MSG_XFAIL : MSG_XEND, 0) < 0) r = -1; }
    AAX(AAHeaderDestroy)(x->h); x->h = 0;
    free(x->path); x->path = 0; free(x->full); x->full = 0; x->xatn = 0;
    if (x->failed && !(x->flags & F_IGNORE_EPERM)) { x->failed = 0; }
    return r;
}
static int ext_wh(void *a, AAHeader h) {
    ext_st *x = (ext_st *)a;
    if (x->err || bq_rest(&x->q)) { x->err = 1; return -1; }
    if (ext_finish(x) < 0) { x->err = 1; return -1; }
    x->h = AAX(AAHeaderClone)(h);
    if (!x->h) { x->err = 1; return -1; }
    bq_load(&x->q, x->h);
    x->skip = x->failed = 0; x->fd = -1;
    uint64_t ty = 0; hget_u(h, K_TYP, &ty); x->type = (uint32_t)ty;
    int pi = AAX(AAHeaderGetKeyIndex)(h, (AAFieldKey){ .ikey = K_PAT });
    x->path = strdup((pi >= 0 && h->f[pi].type == FT_STRING) ? (const char *)h->f[pi].data : "");
    if (!x->path) { x->err = 1; return -1; }
    if (ty == 'M' || pi < 0 || ext_bad_path(x->path)) { x->skip = 1; return 0; }
    x->full = path_join(x->dir, x->path);
    if (!x->full) { x->err = 1; return -1; }
    int m = ext_msg(x, MSG_XBEGIN, h);
    if (m < 0) { x->err = 1; return -1; }
    if (m > 0) { x->skip = 1; return 0; }
    aa_stat_t st;
    int exists = lstat(x->full, &st) == 0;
    switch (ty) {
    case 'D':
        if (!exists && mkdir(x->full, 0755) < 0) x->failed = 1;
        else if (exists && (ST_MODE(st) & 0170000) != 0040000) x->failed = 1;
        break;
    case 'F': {
        if (exists && (ST_MODE(st) & 0170000) != 0100000) { if ((ST_MODE(st) & 0170000) == 0040000) rmdir(x->full); else unlink(x->full); }
        x->fd = open(x->full, 0x0001 | 0x0200 | 0x0400 | 0x0100, 0644);   /* O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW */
        if (x->fd < 0) x->failed = 1;
        break;
    }
    case 'L': {
        int li = AAX(AAHeaderGetKeyIndex)(h, (AAFieldKey){ .ikey = K_LNK });
        if (exists) unlink(x->full);
        if (li < 0 || h->f[li].type != FT_STRING || symlink((const char *)h->f[li].data, x->full) < 0) x->failed = 1;
        break;
    }
    case 'P':
        if (exists) unlink(x->full);
        if (mkfifo(x->full, 0644) < 0) x->failed = 1;
        break;
    case 'C': case 'B': {
        uint64_t dev = 0; hget_u(h, K_DEV, &dev);
        if (exists) unlink(x->full);
        if (mknod(x->full, (mode_t)((ty == 'C' ? 0020000 : 0060000) | 0644), (int)dev) < 0) x->failed = 1;
        break;
    }
    default:
        x->failed = 1;   /* socket, whiteout, door e port não se criam no disco */
    }
    return 0;
}
static int ext_wb(void *a, AAFieldKey k, const void *b, size_t n) {
    ext_st *x = (ext_st *)a;
    if (x->err || bq_take(&x->q, k.ikey, n) < 0) { x->err = 1; return -1; }
    if (x->skip || x->failed || !n) return 0;
    uint32_t key = k.ikey & 0xffffff;
    if (key == K_DAT && x->fd >= 0) {
        size_t t = 0;
        while (t < n) { ssize_t w = write(x->fd, (const uint8_t *)b + t, n - t); if (w <= 0) { x->failed = 1; break; } t += (size_t)w; }
    } else if (key == K_XAT) {
        if (x->xatn + n > x->xatcap) {
            size_t nc = (x->xatn + n) * 2; uint8_t *nb = (uint8_t *)realloc(x->xat, nc);
            if (!nb) { x->failed = 1; return 0; }
            x->xat = nb; x->xatcap = nc;
        }
        memcpy(x->xat + x->xatn, b, n); x->xatn += n;
    }
    return 0;
}
static void ext_cn(void *a) { ((ext_st *)a)->err = 1; }
static int ext_cl(void *a) {
    ext_st *x = (ext_st *)a;
    int r = (x->err || bq_rest(&x->q)) ? -1 : 0;
    if (ext_finish(x) < 0) r = -1;
    for (size_t i = x->nd; i-- > 0;) {   /* de dentro para fora */
        dir_fix *d = &x->dirs[i];
        if (d->path) {
            if (d->has_mod) lchmod(d->path, (mode_t)(d->mod & 07777));
            if (d->has_mtm) { struct timespec t[2]; t[0] = d->mtm; t[1] = d->mtm; utimensat(AT_FDCWD, d->path, t, AT_SYMLINK_NOFOLLOW); }
            free(d->path);
        }
    }
    free(x->dirs); free(x->xat); free(x->dir); free(x);
    return r;
}
AAArchiveStream AAX(AAExtractArchiveOutputStreamOpen)(const char *dir, void *md, AAEntryMessageProc mp, AAFlagSet flags, int nthreads) {
    aa_stat_t st;
    if (!dir || lstat(dir, &st) < 0 || (ST_MODE(st) & 0170000) != 0040000) return 0;
    ext_st *x = (ext_st *)calloc(1, sizeof(ext_st));
    AAArchiveStream s = AAX(AACustomArchiveStreamOpen)();
    if (x) x->dir = strdup(dir);
    if (!x || !s || !x->dir) { if (x) free(x->dir); free(x); free(s); return 0; }
    x->md = md; x->mp = mp; x->flags = flags; x->fd = -1;
    s->arg = x; s->wh = ext_wh; s->wb = ext_wb; s->cn = ext_cn; s->cl = ext_cl;
    return s;
}

/* conversão: tira os campos de remove_key_set e acrescenta os de insert_key_set que saem do próprio DAT
 * (SIZ e os hashes CKS/SH1/SH2/SH3/SH5); para isso a entrada fica no buffer até o fim dos blobs */
typedef struct {
    AAArchiveStream out; AAFieldKeySet ins, rem; void *md; AAEntryMessageProc mp;
    AAHeader h; blob_q q; uint8_t **bd; uint64_t *bn; int nbl; int skip, err, need_dat;
} cv_st;
static int cv_emit(cv_st *c) {
    if (!c->h) return 0;
    int r = 0;
    if (!c->skip) {
        if (c->need_dat) {
            aa_hasher hz; memset(&hz, 0, sizeof(hz));
            static const uint32_t hk[6] = { 0, K_CKS, K_SH1, K_SH2, K_SH3, K_SH5 };
            for (int i = 1; i <= 5; i++) hz.want[i] = ks_has(c->ins, hk[i]);
            hz_init(&hz);
            int di = -1;
            for (int i = 0; i < c->q.n; i++) if (c->q.key[i] == K_DAT) di = i;
            if (di >= 0) hz_update(&hz, c->bd[di], (size_t)c->bn[di]);
            uint8_t out[6][64]; hz_final(&hz, out);
            if (di >= 0 || AAX(AAHeaderGetKeyIndex)(c->h, (AAFieldKey){ .ikey = K_TYP }) >= 0) {
                uint64_t ty = 0; hget_u(c->h, K_TYP, &ty);
                if (ty == 'F') {
                    if (ks_has(c->ins, K_SIZ) && AAX(AAHeaderGetKeyIndex)(c->h, (AAFieldKey){ .ikey = K_SIZ }) < 0)
                        set_u(c->h, K_SIZ, di >= 0 ? c->bn[di] : 0);
                    for (int i = 1; i <= 5; i++)
                        if (hz.want[i] && AAX(AAHeaderGetKeyIndex)(c->h, (AAFieldKey){ .ikey = hk[i] }) < 0)
                            AAX(AAHeaderSetFieldHash)(c->h, ~0u, (AAFieldKey){ .ikey = hk[i] }, (uint32_t)i, out[i]);
                }
            }
        }
        if (AAX(AAArchiveStreamWriteHeader)(c->out, c->h) < 0) r = -1;
        for (int i = 0; r == 0 && i < c->nbl; i++) {
            int keep = 0;
            for (uint32_t j = 0; j < c->h->n; j++) if (c->h->f[j].type == FT_BLOB && c->h->f[j].key == c->q.key[i]) keep = 1;
            if (keep && c->bn[i] && AAX(AAArchiveStreamWriteBlob)(c->out, (AAFieldKey){ .ikey = c->q.key[i] }, c->bd[i], (size_t)c->bn[i]) < 0) r = -1;
        }
    }
    for (int i = 0; i < c->nbl; i++) free(c->bd[i]);
    free(c->bd); free(c->bn); c->bd = 0; c->bn = 0; c->nbl = 0;
    AAX(AAHeaderDestroy)(c->h); c->h = 0;
    return r;
}
static int cv_wh(void *a, AAHeader h) {
    cv_st *c = (cv_st *)a;
    if (c->err || bq_rest(&c->q) || cv_emit(c) < 0) { c->err = 1; return -1; }
    c->h = AAX(AAHeaderClone)(h);
    if (!c->h) { c->err = 1; return -1; }
    bq_load(&c->q, c->h);
    c->skip = 0;
    if (c->mp) {
        int pi = AAX(AAHeaderGetKeyIndex)(h, (AAFieldKey){ .ikey = K_PAT });
        int m = c->mp(c->md, MSG_CONVX, pi >= 0 && h->f[pi].data ? (const char *)h->f[pi].data : "", h);
        if (m < 0) { c->err = 1; return -1; }
        if (m > 0) c->skip = 1;
    }
    for (uint32_t i = 0; i < c->h->n;) {
        if (ks_has(c->rem, c->h->f[i].key)) AAX(AAHeaderRemoveField)(c->h, i); else i++;
    }
    c->nbl = c->q.n;
    c->bd = (uint8_t **)calloc((size_t)(c->nbl ? c->nbl : 1), sizeof(uint8_t *));
    c->bn = (uint64_t *)calloc((size_t)(c->nbl ? c->nbl : 1), sizeof(uint64_t));
    if (!c->bd || !c->bn) { c->err = 1; return -1; }
    if (!bq_rest(&c->q)) return cv_emit(c);
    return 0;
}
static int cv_wb(void *a, AAFieldKey k, const void *b, size_t n) {
    cv_st *c = (cv_st *)a;
    int i = c->q.i;
    if (c->err || bq_take(&c->q, k.ikey, n) < 0) { c->err = 1; return -1; }
    uint8_t *nb = (uint8_t *)realloc(c->bd[i], (size_t)(c->bn[i] + n + 1));
    if (!nb) { c->err = 1; return -1; }
    memcpy(nb + c->bn[i], b, n); c->bd[i] = nb; c->bn[i] += n;
    if (!bq_rest(&c->q)) return cv_emit(c) < 0 ? (c->err = 1, -1) : 0;
    return 0;
}
static void cv_cn(void *a) { cv_st *c = (cv_st *)a; c->err = 1; AAX(AAArchiveStreamCancel)(c->out); }
static int cv_cl(void *a) {
    cv_st *c = (cv_st *)a;
    int r = (c->err || bq_rest(&c->q)) ? -1 : cv_emit(c);
    AAX(AAFieldKeySetDestroy)(c->ins); AAX(AAFieldKeySetDestroy)(c->rem);
    if (c->h) AAX(AAHeaderDestroy)(c->h);
    free(c);
    return r;
}
AAArchiveStream AAX(AAConvertArchiveOutputStreamOpen)(AAArchiveStream out, AAFieldKeySet ins, AAFieldKeySet rem, void *md,
                                                     AAEntryMessageProc mp, AAFlagSet flags, int nthreads) {
    if (!out) return 0;
    cv_st *c = (cv_st *)calloc(1, sizeof(cv_st));
    AAArchiveStream s = AAX(AACustomArchiveStreamOpen)();
    if (c) { c->ins = ins ? AAX(AAFieldKeySetClone)(ins) : AAX(AAFieldKeySetCreate)(); c->rem = rem ? AAX(AAFieldKeySetClone)(rem) : AAX(AAFieldKeySetCreate)(); }
    if (!c || !s || !c->ins || !c->rem) { if (c) { AAX(AAFieldKeySetDestroy)(c->ins); AAX(AAFieldKeySetDestroy)(c->rem); } free(c); free(s); return 0; }
    c->out = out; c->md = md; c->mp = mp;
    static const uint32_t hk[6] = { K_SIZ, K_CKS, K_SH1, K_SH2, K_SH3, K_SH5 };
    for (int i = 0; i < 6; i++) if (ks_has(c->ins, hk[i])) c->need_dat = 1;
    s->arg = c; s->wh = cv_wh; s->wb = cv_wb; s->cn = cv_cn; s->cl = cv_cl;
    return s;
}

/* copia as entradas de um fluxo de arquivo para outro */
ssize_t AAX(AAArchiveStreamProcess)(AAArchiveStream in, AAArchiveStream out, void *md, AAEntryMessageProc mp, AAFlagSet flags, int nthreads) {
    if (!in || !out) return -1;
    uint8_t *buf = (uint8_t *)malloc(1 << 18);
    if (!buf) return -1;
    AAHeader h = 0; ssize_t count = 0;
    for (;;) {
        int r = AAX(AAArchiveStreamReadHeader)(in, &h);
        if (r < 0) { count = -1; break; }
        if (r == 0) break;
        if (mp) {
            int pi = AAX(AAHeaderGetKeyIndex)(h, (AAFieldKey){ .ikey = K_PAT });
            int m = mp(md, MSG_PROCX, pi >= 0 && h->f[pi].data ? (const char *)h->f[pi].data : "", h);
            if (m < 0) { count = -1; break; }
            if (m > 0) continue;
        }
        if (AAX(AAArchiveStreamWriteHeader)(out, h) < 0) { count = -1; break; }
        int bad = 0;
        for (uint32_t i = 0; !bad && i < h->n; i++) {
            if (h->f[i].type != FT_BLOB) continue;
            AAFieldKey k; k.ikey = h->f[i].key;
            uint64_t left = h->f[i].u;
            while (left) {
                size_t c = left < (1 << 18) ? (size_t)left : (1 << 18);
                if (AAX(AAArchiveStreamReadBlob)(in, k, buf, c) < 0 || AAX(AAArchiveStreamWriteBlob)(out, k, buf, c) < 0) { bad = 1; break; }
                left -= c;
            }
        }
        if (bad) { count = -1; break; }
        count++;
    }
    AAX(AAHeaderDestroy)(h); free(buf);
    return count;
}

/* grava as entradas de uma lista de caminhos (os blobs DAT e XAT saem do disco) */
int AAX(AAArchiveStreamWritePathList)(AAArchiveStream s, AAPathList l, AAFieldKeySet ks, const char *dir, void *md,
                                      AAEntryMessageProc mp, AAFlagSet flags, int nthreads) {
    if (!s || !l || !ks || !dir) return -1;
    uint8_t *buf = (uint8_t *)malloc(1 << 18);
    if (!buf) return -1;
    int rc = 0;
    for (uint64_t n = 0; rc == 0 && n < l->n; n++) {
        const char *p = l->p[n];
        if (mp && mp(md, MSG_SCAN, p, 0) < 0) { rc = -1; break; }
        AAHeader h = AAX(AAHeaderCreateWithPath)(ks, dir, p, flags);
        if (!h) { if (mp && mp(md, MSG_SFAIL, p, 0) < 0) rc = -1; continue; }
        {   /* DAT e XAT no fim do cabeçalho, nessa ordem, como o aa grava */
            uint64_t ty = 0, sz = 0;
            hget_u(h, K_TYP, &ty);
            char *full = path_join(dir, p);
            aa_stat_t st;
            if (full && ty == 'F' && ks_has(ks, K_DAT) && lstat(full, &st) == 0) sz = (uint64_t)st.st_size;
            free(full);
            if (ty == 'F' && ks_has(ks, K_DAT)) AAX(AAHeaderSetFieldBlob)(h, ~0u, (AAFieldKey){ .ikey = K_DAT }, sz);
            if (ks_has(ks, K_XAT)) {
                AAEntryXATBlob x = AAX(AAEntryXATBlobCreateWithPath)(dir, p, flags);
                size_t xs = x ? AAX(AAEntryXATBlobGetEncodedSize)(x) : 0;
                if (xs) AAX(AAHeaderSetFieldBlob)(h, ~0u, (AAFieldKey){ .ikey = K_XAT }, xs);
                AAX(AAEntryXATBlobDestroy)(x);
            }
        }
        uint64_t sizes[2] = { AAX(AAHeaderGetPayloadSize)(h), 0 };
        if (mp && mp(md, MSG_WRITE, p, sizes) < 0) { AAX(AAHeaderDestroy)(h); rc = -1; break; }
        if (AAX(AAArchiveStreamWriteHeader)(s, h) < 0) { AAX(AAHeaderDestroy)(h); rc = -1; break; }
        for (uint32_t i = 0; rc == 0 && i < h->n; i++) {
            if (h->f[i].type != FT_BLOB) continue;
            AAFieldKey k; k.ikey = h->f[i].key;
            uint64_t left = h->f[i].u;
            if (k.ikey == K_DAT) {
                char *full = path_join(dir, p);
                int fd = full ? open(full, 0) : -1;
                free(full);
                while (left && fd >= 0) {
                    size_t c = left < (1 << 18) ? (size_t)left : (1 << 18);
                    ssize_t r = read(fd, buf, c);
                    if (r <= 0) break;
                    if (AAX(AAArchiveStreamWriteBlob)(s, k, buf, (size_t)r) < 0) { rc = -1; break; }
                    left -= (uint64_t)r;
                }
                if (fd >= 0) close(fd);
                if (left && rc == 0) {   /* o arquivo encolheu: completa com zeros para manter o tamanho anunciado */
                    memset(buf, 0, 1 << 18);
                    while (left && rc == 0) {
                        size_t c = left < (1 << 18) ? (size_t)left : (1 << 18);
                        if (AAX(AAArchiveStreamWriteBlob)(s, k, buf, c) < 0) rc = -1;
                        left -= c;
                    }
                }
            } else if (k.ikey == K_XAT) {
                AAEntryXATBlob x = AAX(AAEntryXATBlobCreateWithPath)(dir, p, flags);
                const uint8_t *e = x ? AAX(AAEntryXATBlobGetEncodedData)(x) : 0;
                if (!e || x->enclen != left || AAX(AAArchiveStreamWriteBlob)(s, k, e, (size_t)left) < 0) rc = -1;
                AAX(AAEntryXATBlobDestroy)(x);
            } else rc = -1;
        }
        AAX(AAHeaderDestroy)(h);
    }
    free(buf);
    return rc;
}

/* ------------------------------------------------------------------------------------------- AEAContext (campos)
 * O objeto de contexto do AppleEncryptedArchive com as regras medidas no macOS 27.2: preenchimento 0, 1 (Padmé) ou
 * >= 16; checksum 0..2; bloco de compressão entre 16 KiB e 256 MiB; senha de 20 a 256 bytes, só no perfil scrypt. Ler o contexto de um
 * fluxo traz o perfil e os dados de autenticação do prólogo "AEA1". Os fluxos de cifra não estão aqui. */
typedef uint32_t AEAProfile;
typedef uint32_t AEAContextField;
typedef uint32_t AEAContextFieldRepresentation;
typedef struct AEAContext_impl *AEAContext;
enum { AEA_NBLOB = 20 };
struct AEAContext_impl {
    uint64_t u[20];
    uint8_t *b[AEA_NBLOB]; size_t bn[AEA_NBLOB]; int has[AEA_NBLOB];
};
static int aea_is_blob(uint32_t f) { return (f >= 5 && f <= 12) || f == 18 || f == 19; }
static int aea_alg_ok(uint64_t a) { return a == 0 || a == 0x100 || a == 0x505 || a == 0x306 || a == 0x801 || a == 0x702 || a == 0xD05; }
AEAContext AAX(AEAContextCreateWithProfile)(AEAProfile p) {
    if (p > 5) return 0;
    AEAContext c = (AEAContext)calloc(1, sizeof(struct AEAContext_impl));
    if (!c) return 0;
    c->u[0] = p; c->u[1] = p == 0 ? 0 : 1; c->u[2] = 2; c->u[3] = 0x801; c->u[4] = 1 << 20; c->u[17] = 256;
    return c;
}
void AAX(AEAContextDestroy)(AEAContext c) {
    if (!c) return;
    for (int i = 0; i < AEA_NBLOB; i++) { if (c->b[i]) { memset(c->b[i], 0, c->bn[i]); free(c->b[i]); } }
    free(c);
}
uint64_t AAX(AEAContextGetFieldUInt)(AEAContext c, AEAContextField f) {
    if (!c || f >= 20 || aea_is_blob(f) || f == 15 || f == 16) return ~0ull;
    return c->u[f];
}
int AAX(AEAContextSetFieldUInt)(AEAContext c, AEAContextField f, uint64_t v) {
    if (!c) return -1;
    switch (f) {
    case 1: if (v != 0 && v != 1 && v < 16) return -1; break;
    case 2: if (v > 2) return -1; break;
    case 3: if (!aea_alg_ok(v)) return -1; break;
    case 4: if (v < 16384) v = 16384; if (v > (256u << 20)) v = 256u << 20; break;
    case 13: case 14: case 17: break;
    default: return -1;
    }
    c->u[f] = v;
    return 0;
}
int AAX(AEAContextGetFieldBlob)(AEAContext c, AEAContextField f, AEAContextFieldRepresentation rep, size_t cap, uint8_t *buf, size_t *n) {
    if (!c || !aea_is_blob(f) || !c->has[f]) return -1;
    if (n) *n = c->bn[f];
    if (buf) { if (cap < c->bn[f]) return -1; memcpy(buf, c->b[f], c->bn[f]); }
    return 0;
}
static int aea_put(AEAContext c, uint32_t f, const uint8_t *buf, size_t n) {
    uint8_t *x = n ? (uint8_t *)malloc(n) : 0;
    if (n && !x) return -1;
    if (n) memcpy(x, buf, n);
    if (c->b[f]) { memset(c->b[f], 0, c->bn[f]); free(c->b[f]); }
    c->b[f] = x; c->bn[f] = n; c->has[f] = n != 0;   /* tamanho 0 apaga o campo */
    return 0;
}
int AAX(AEAContextSetFieldBlob)(AEAContext c, AEAContextField f, AEAContextFieldRepresentation rep, const uint8_t *buf, size_t n) {
    if (!c || !aea_is_blob(f) || f == 18 || (n && !buf)) return -1;
    /* a senha só vale no perfil scrypt, com 20 a 256 bytes (medido no macOS 27.2) */
    if (f == 19 && n && (c->u[0] != 5 || n < 20 || n > 256)) return -1;
    return aea_put(c, f, buf, n);
}
int AAX(AEAContextGenerateFieldBlob)(AEAContext c, AEAContextField f) {
    if (!c) return -1;
    if (f == 9 || f == 6 || f == 12) {   /* chaves simétricas de 256 bits */
        uint8_t k[32]; arc4random_buf(k, 32);
        int r = aea_put(c, f, k, 32);
        memset(k, 0, 32);
        return r;
    }
    if (f == 19) {   /* seis grupos de cinco dígitos, como o macOS */
        char s[36]; uint8_t r[30];
        arc4random_buf(r, 30);
        int o = 0;
        for (int g = 0; g < 6; g++) {
            if (g) s[o++] = '-';
            uint32_t v = 0; memcpy(&v, r + g * 4, 4); v %= 100000;
            for (int d = 4; d >= 0; d--) { s[o + d] = (char)('0' + v % 10); v /= 10; }
            o += 5;
        }
        return aea_put(c, f, (const uint8_t *)s, 35);
    }
    return -1;
}
AEAContext AAX(AEAContextCreateWithEncryptedStream)(AAByteStream s) {
    uint8_t h[12];
    if (!s || bs_read_all(s, h, 12) != 12 || memcmp(h, "AEA1", 4)) return 0;
    uint32_t p = (uint32_t)get_le(h + 4, 3), an = (uint32_t)get_le(h + 8, 4);
    AEAContext c = AAX(AEAContextCreateWithProfile)(p);
    if (!c) return 0;
    c->u[3] = 0; c->u[4] = 0; c->u[1] = 0; c->u[2] = 0;   /* só o prólogo: o resto vem do cabeçalho cifrado */
    if (an) {
        uint8_t *a = an <= (1u << 24) ? (uint8_t *)malloc(an) : 0;
        if (!a || bs_read_all(s, a, an) != (ssize_t)an) { free(a); AAX(AEAContextDestroy)(c); return 0; }
        c->b[5] = a; c->bn[5] = an; c->has[5] = 1;
    }
    return c;
}
