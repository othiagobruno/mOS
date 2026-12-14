/* mOS — ditto(1): cópia de árvores e arquivos .zip, como o /usr/bin/ditto do macOS.
 *   ditto [-v] [--bom bom] origem ... destino     copia (pasta: o conteúdo vai para dentro do destino, que é criado;
 *                                                 várias origens se juntam no destino); com --bom, só os caminhos
 *                                                 que o Bom lista (o Bom do mkbom do mOS ou do macOS)
 *   ditto -x -k arquivo.zip destino               extrai um .zip (stored e deflate; modo, data e links do Unix)
 *   ditto -c -k [--keepParent] origem arquivo.zip  cria um .zip (deflate com Huffman fixo)
 * Mantém modo, datas e links simbólicos; o dono só quando roda como root. O Homebrew usa "ditto --bom" para copiar
 * de um volume montado e "ditto -x -k" em alguns .zip. Não faz: arquivos cpio (-c/-x sem -k), recursos e atributos
 * estendidos (--rsrc, --extattr, a pasta __MACOSX do --sequesterRsrc é pulada na extração), --arch/--hfsCompression.
 * Teste de host: tools/ditto_test.sh, com o ditto do macOS como oráculo. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "fs.h"   /* userland/pkg/fs.h, para o inflate do kernel */
#include "../../kernel/fs/inflate.c"
#include "../pkg/bom.c"

static int verbose, is_root;
/* fora do root, o ditto do macOS tira setuid, setgid e sticky do que copia e extrai */
#define KEEP_MODE (is_root ? 07777 : 0777)

static void usage(void) {
    fprintf(stderr, "Usage: ditto [ <options> ] src [ ... src ] dst\n\n"
                    "    <options> are any of:\n"
                    "    -h                         print full usage\n"
                    "    -v                         print a line of status for each source copied\n"
                    "    -V                         print a line of status for every file copied\n"
                    "    -X                         do not descend into directories with a different device ID\n\n"
                    "    -c                         create an archive at dst (by default CPIO format)\n"
                    "    -x                         src(s) are archives\n"
                    "    -z                         gzip compress CPIO archive\n"
                    "    -j                         bzip2 compress CPIO archive\n"
                    "    -k                         archives are PKZip\n"
                    "    --keepParent               parent directory name src is embedded in dst_archive\n"
                    "    --bom bom                  only copy files listed in bom\n");
}

static uint8_t *slurp(const char *p, uint64_t *n) {
    int fd = open(p, O_RDONLY);
    if (fd < 0) return NULL;
    struct stat st;
    if (fstat(fd, &st)) { close(fd); return NULL; }
    uint64_t cap = st.st_size > 0 ? (uint64_t)st.st_size : 1, len = 0;
    uint8_t *b = malloc(cap);
    for (;;) {
        if (len == cap) { cap *= 2; b = realloc(b, cap); }
        ssize_t r = read(fd, b + len, cap - len);
        if (r <= 0) break;
        len += (uint64_t)r;
    }
    close(fd);
    *n = len;
    return b;
}
static int write_file(const char *p, const uint8_t *d, uint64_t n, mode_t mode) {
    unlink(p);
    int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, mode & 07777);
    if (fd < 0) return -1;
    uint64_t o = 0;
    while (o < n) {
        ssize_t w = write(fd, d + o, n - o > (1u << 30) ? (1u << 30) : n - o);
        if (w <= 0) { close(fd); return -1; }
        o += (uint64_t)w;
    }
    fchmod(fd, mode & 07777);
    return close(fd);
}
static int mkdirs(const char *p, mode_t mode) {
    char t[PATH_MAX];
    snprintf(t, sizeof t, "%s", p);
    for (char *s = t + 1; *s; s++) {
        if (*s != '/') continue;
        *s = 0;
        if (mkdir(t, 0755) && errno != EEXIST) return -1;
        *s = '/';
    }
    if (mkdir(t, mode) && errno != EEXIST) return -1;
    return 0;
}
static void set_times(const char *p, time_t at, time_t mt, int link) {
    struct timeval tv[2] = {{at, 0}, {mt, 0}};
    if (link) { lutimes(p, tv); return; }
    utimes(p, tv);
}

/* ======================================================================== cópia */
typedef struct { char **p; int n; } pathset;   /* caminhos do Bom, ordenados, sem o "./" */
static int pscmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static int ps_has(const pathset *s, const char *rel) {
    if (!s) return 1;
    return bsearch(&rel, s->p, (size_t)s->n, sizeof *s->p, pscmp) != NULL;
}

static int copy_tree(const char *src, const char *dst, const char *rel, const pathset *bom, int depth) {
    struct stat st;
    if (lstat(src, &st)) { fprintf(stderr, "ditto: %s: %s\n", src, strerror(errno)); return -1; }
    int listed = ps_has(bom, rel[0] ? rel : ".");
    int rc = 0;
    if (S_ISDIR(st.st_mode)) {
        if (listed || !bom) {
            struct stat ds;
            if (lstat(dst, &ds) || !S_ISDIR(ds.st_mode)) {
                if (!lstat(dst, &ds)) unlink(dst);
                if (mkdirs(dst, st.st_mode & KEEP_MODE)) { fprintf(stderr, "ditto: %s: %s\n", dst, strerror(errno)); return -1; }
            }
        }
        if (depth > 512) return 0;
        DIR *d = opendir(src);
        if (!d) { fprintf(stderr, "ditto: %s: %s\n", src, strerror(errno)); return -1; }
        struct dirent *de;
        char **names = NULL; int nn = 0, cap = 0;
        while ((de = readdir(d))) {
            if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
            if (nn == cap) { cap = cap ? cap * 2 : 32; names = realloc(names, sizeof *names * (size_t)cap); }
            names[nn++] = strdup(de->d_name);
        }
        closedir(d);
        qsort(names, (size_t)nn, sizeof *names, pscmp);
        for (int i = 0; i < nn; i++) {
            char s2[PATH_MAX], d2[PATH_MAX], r2[PATH_MAX];
            snprintf(s2, sizeof s2, "%s/%s", src, names[i]);
            snprintf(d2, sizeof d2, "%s/%s", dst, names[i]);
            snprintf(r2, sizeof r2, "%s%s%s", rel, rel[0] ? "/" : "", names[i]);
            if (copy_tree(s2, d2, r2, bom, depth + 1)) rc = -1;
            free(names[i]);
        }
        free(names);
        if (listed || !bom) {
            chmod(dst, st.st_mode & KEEP_MODE);
            if (is_root) lchown(dst, st.st_uid, st.st_gid);
            set_times(dst, st.st_atime, st.st_mtime, 0);
        }
        return rc;
    }
    if (!listed) return 0;
    if (bom) {   /* o pai pode não ter vindo no Bom */
        char par[PATH_MAX];
        snprintf(par, sizeof par, "%s", dst);
        char *sl = strrchr(par, '/');
        if (sl && sl != par) { *sl = 0; mkdirs(par, 0755); }
    }
    if (verbose > 1) fprintf(stderr, "copying file %s ... \n", rel);
    if (S_ISLNK(st.st_mode)) {
        char t[PATH_MAX];
        ssize_t n = readlink(src, t, sizeof t - 1);
        if (n < 0) { fprintf(stderr, "ditto: %s: %s\n", src, strerror(errno)); return -1; }
        t[n] = 0;
        struct stat ds;
        if (!lstat(dst, &ds)) { if (S_ISDIR(ds.st_mode)) rmdir(dst); else unlink(dst); }
        if (symlink(t, dst)) { fprintf(stderr, "ditto: %s: %s\n", dst, strerror(errno)); return -1; }
        if (is_root) lchown(dst, st.st_uid, st.st_gid);
        return 0;   /* como no macOS, o link fica com a data da cópia */
    }
    if (!S_ISREG(st.st_mode)) return 0;   /* fifo, socket e dispositivo: o mOS não copia */
    uint64_t n;
    uint8_t *d = slurp(src, &n);
    if (!d) { fprintf(stderr, "ditto: %s: %s\n", src, strerror(errno)); return -1; }
    struct stat ds;
    if (!lstat(dst, &ds) && S_ISDIR(ds.st_mode)) { fprintf(stderr, "ditto: %s: Is a directory\n", dst); free(d); return -1; }
    if (write_file(dst, d, n, st.st_mode & KEEP_MODE)) { fprintf(stderr, "ditto: %s: %s\n", dst, strerror(errno)); free(d); return -1; }
    free(d);
    if (is_root) lchown(dst, st.st_uid, st.st_gid);
    set_times(dst, st.st_atime, st.st_mtime, 0);
    return 0;
}

/* ======================================================================== zip */
static uint32_t crc_tab[256];
static uint32_t crc32z(uint32_t c, const uint8_t *d, uint64_t n) {
    if (!crc_tab[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t x = i; for (int k = 0; k < 8; k++) x = x & 1 ? x >> 1 ^ 0xEDB88320u : x >> 1; crc_tab[i] = x; }
    c = ~c;
    for (uint64_t i = 0; i < n; i++) c = c >> 8 ^ crc_tab[(c ^ d[i]) & 0xff];
    return ~c;
}
static uint16_t rl16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rl32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static time_t dos_time(uint16_t t, uint16_t d) {
    struct tm tm = {0};
    tm.tm_year = (d >> 9) + 80; tm.tm_mon = ((d >> 5) & 15) - 1; tm.tm_mday = d & 31;
    tm.tm_hour = t >> 11; tm.tm_min = (t >> 5) & 63; tm.tm_sec = (t & 31) * 2; tm.tm_isdst = -1;
    return mktime(&tm);
}

typedef struct { char *path; mode_t mode; time_t mt; } dirfix;

static int unzip_to(const char *zip, const char *dst) {
    uint64_t n;
    uint8_t *z = slurp(zip, &n);
    if (!z) { fprintf(stderr, "ditto: %s: %s\n", zip, strerror(errno)); return 1; }
    int64_t eo = -1;
    for (int64_t i = (int64_t)n - 22; i >= 0 && i >= (int64_t)n - 22 - 65535; i--) if (rl32(z + i) == 0x06054b50) { eo = i; break; }
    if (eo < 0) { fprintf(stderr, "ditto: Couldn't read pkzip signature.\n"); free(z); return 1; }
    uint32_t cnt = rl16(z + eo + 10), cdo = rl32(z + eo + 16);
    if (mkdirs(dst, 0755)) { fprintf(stderr, "ditto: %s: %s\n", dst, strerror(errno)); free(z); return 1; }
    dirfix *fx = NULL; int nfx = 0;
    /* nomes do arquivo, para reconhecer o "._x" AppleDouble que o ditto -c -k grava ao lado de x */
    char **names = calloc(cnt ? cnt : 1, sizeof *names);
    uint32_t nnames = 0;
    for (uint64_t q = cdo; nnames < cnt && q + 46 <= n && rl32(z + q) == 0x02014b50; nnames++) {
        uint16_t l = rl16(z + q + 28);
        if (q + 46 + l > n) break;
        names[nnames] = strndup((const char *)z + q + 46, l);
        size_t L = strlen(names[nnames]);
        if (L > 1 && names[nnames][L - 1] == '/') names[nnames][L - 1] = 0;
        q += 46 + l + rl16(z + q + 30) + rl16(z + q + 32);
    }
    qsort(names, nnames, sizeof *names, pscmp);
    uint64_t p = cdo;
    int rc = 0;
    for (uint32_t i = 0; i < cnt; i++) {
        if (p + 46 > n || rl32(z + p) != 0x02014b50) { fprintf(stderr, "ditto: %s: zip quebrado\n", zip); rc = 1; break; }
        uint16_t method = rl16(z + p + 10), mtime = rl16(z + p + 12), mdate = rl16(z + p + 14);
        uint32_t crc = rl32(z + p + 16);
        uint64_t csize = rl32(z + p + 20), usize = rl32(z + p + 24);
        uint16_t nl = rl16(z + p + 28), xl = rl16(z + p + 30), cl = rl16(z + p + 32), madeby = rl16(z + p + 4);
        uint32_t ext = rl32(z + p + 38);
        uint64_t lho = rl32(z + p + 42);
        if (p + 46 + nl + xl > n) { rc = 1; break; }
        char name[PATH_MAX];
        snprintf(name, sizeof name, "%.*s", nl, z + p + 46);
        time_t mt = dos_time(mtime, mdate);
        /* zip64 e data exata do Unix (UT) */
        for (uint64_t x = p + 46 + nl; x + 4 <= p + 46 + nl + xl;) {
            uint16_t id = rl16(z + x), sz = rl16(z + x + 2);
            /* o "UT" (0x5455) do zip(1) fica de fora: o ditto do macOS usa a data do DOS nesse caso */
            if (id == 0x5855 && sz >= 8) mt = (time_t)(int32_t)rl32(z + x + 8);   /* "UX" do Info-ZIP: o do ditto */
            if (id == 1) {
                uint64_t q = x + 4;
                if (usize == 0xffffffffu && q + 8 <= x + 4 + sz) { usize = rl32(z + q) | (uint64_t)rl32(z + q + 4) << 32; q += 8; }
                if (csize == 0xffffffffu && q + 8 <= x + 4 + sz) { csize = rl32(z + q) | (uint64_t)rl32(z + q + 4) << 32; q += 8; }
                if (lho == 0xffffffffu && q + 8 <= x + 4 + sz) { lho = rl32(z + q) | (uint64_t)rl32(z + q + 4) << 32; }
            }
            x += 4 + sz;
        }
        p += 46 + nl + xl + cl;
        if (!strncmp(name, "__MACOSX/", 9) || strstr(name, "/__MACOSX/")) continue;   /* recursos AppleDouble: fora */
        if (name[0] == '/' || strstr(name, "../") || !strcmp(name, "..")) { fprintf(stderr, "ditto: %s: caminho recusado\n", name); rc = 1; continue; }
        {
            const char *b = strrchr(name, '/');
            b = b ? b + 1 : name;
            if (b[0] == '.' && b[1] == '_' && b[2]) {   /* AppleDouble de outro item do arquivo: os atributos ficam de fora */
                char comp[PATH_MAX];
                snprintf(comp, sizeof comp, "%.*s%s", (int)(b - name), name, b + 2);
                const char *k = comp;
                if (bsearch(&k, names, nnames, sizeof *names, pscmp)) continue;
            }
        }
        mode_t mode = (madeby >> 8) == 3 && (ext >> 16) ? (mode_t)(ext >> 16) : 0;
        size_t L = strlen(name);
        int isdir = L && name[L - 1] == '/';
        if (isdir) name[--L] = 0;
        if (!mode) mode = isdir ? 040755 : 0100644;
        mode = (mode & 0170000) | (mode & KEEP_MODE);
        char out[PATH_MAX];
        snprintf(out, sizeof out, "%s/%s", dst, name);
        if (verbose > 1) fprintf(stderr, "%s\n", name);
        if (isdir || S_ISDIR(mode)) {
            if (mkdirs(out, 0755)) { fprintf(stderr, "ditto: %s: %s\n", out, strerror(errno)); rc = 1; continue; }
            fx = realloc(fx, sizeof *fx * (size_t)(nfx + 1));
            fx[nfx++] = (dirfix){strdup(out), mode & 07777, mt};
            continue;
        }
        if (lho + 30 > n || rl32(z + lho) != 0x04034b50) { rc = 1; continue; }
        uint64_t dat = lho + 30 + rl16(z + lho + 26) + rl16(z + lho + 28);
        if (dat + csize > n) { rc = 1; continue; }
        uint8_t *buf = malloc(usize ? usize : 1);
        int64_t got;
        if (method == 0) { got = csize == usize ? (int64_t)usize : -1; if (got >= 0) memcpy(buf, z + dat, usize); }
        else if (method == 8) {
            uint8_t *tmp = malloc(csize + 2);   /* cabeçalho zlib falso: o inflate do kernel não confunde com cru */
            tmp[0] = 0x78; tmp[1] = 0x9c;
            memcpy(tmp + 2, z + dat, csize);
            got = zlib_decompress(tmp, csize + 2, buf, usize);
            free(tmp);
        } else { fprintf(stderr, "ditto: %s: método de compressão %u não suportado\n", name, method); free(buf); rc = 1; continue; }
        if (got != (int64_t)usize || crc32z(0, buf, usize) != crc) { fprintf(stderr, "ditto: %s: dados corrompidos\n", name); free(buf); rc = 1; continue; }
        char par[PATH_MAX];
        snprintf(par, sizeof par, "%s", out);
        char *sl = strrchr(par, '/');
        if (sl) { *sl = 0; mkdirs(par, 0755); }
        if (S_ISLNK(mode)) {
            char t[PATH_MAX];
            snprintf(t, sizeof t, "%.*s", (int)usize, buf);
            unlink(out);
            if (symlink(t, out)) { fprintf(stderr, "ditto: %s: %s\n", out, strerror(errno)); rc = 1; }
            else set_times(out, mt, mt, 1);
        } else {
            if (write_file(out, buf, usize, mode)) { fprintf(stderr, "ditto: %s: %s\n", out, strerror(errno)); rc = 1; }
            else set_times(out, mt, mt, 0);
        }
        free(buf);
    }
    for (int i = nfx - 1; i >= 0; i--) { chmod(fx[i].path, fx[i].mode); set_times(fx[i].path, fx[i].mt, fx[i].mt, 0); free(fx[i].path); }
    free(fx);
    for (uint32_t i = 0; i < nnames; i++) free(names[i]);
    free(names);
    free(z);
    return rc;
}

/* deflate com Huffman fixo e LZ77 (tabela de hash, janela de 32 KiB) */
typedef struct { uint8_t *p; uint64_t n, cap; uint32_t bits; int nb; } bw_t;
static void bw_byte(bw_t *b, uint8_t v) {
    if (b->n == b->cap) { b->cap = b->cap ? b->cap * 2 : 4096; b->p = realloc(b->p, b->cap); }
    b->p[b->n++] = v;
}
static void bw_put(bw_t *b, uint32_t v, int n) {
    b->bits |= v << b->nb; b->nb += n;
    while (b->nb >= 8) { bw_byte(b, (uint8_t)b->bits); b->bits >>= 8; b->nb -= 8; }
}
static void bw_huff(bw_t *b, uint32_t code, int n) {   /* códigos de Huffman vão do bit mais alto */
    uint32_t r = 0;
    for (int i = 0; i < n; i++) r |= ((code >> i) & 1) << (n - 1 - i);
    bw_put(b, r, n);
}
static void put_lit(bw_t *b, int v) {
    if (v < 144) bw_huff(b, 0x30 + v, 8);
    else if (v < 256) bw_huff(b, 0x190 + v - 144, 9);
    else if (v < 280) bw_huff(b, v - 256, 7);
    else bw_huff(b, 0xc0 + v - 280, 8);
}
/* LBASE, LEXT, DBASE e DEXT vêm do inflate.c (as mesmas tabelas da RFC 1951) */
static uint8_t *deflate_fixed(const uint8_t *d, uint64_t n, uint64_t *outn) {
    bw_t b = {0};
    bw_put(&b, 1, 1); bw_put(&b, 1, 2);   /* último bloco, Huffman fixo */
    enum { HB = 15, HN = 1 << HB };
    int64_t *head = malloc(sizeof *head * HN), *prev = malloc(sizeof *prev * 32768);
    for (int i = 0; i < HN; i++) head[i] = -1;
    uint64_t i = 0;
    while (i < n) {
        int best = 0; uint64_t bd = 0;
        if (i + 3 <= n) {
            uint32_t h = ((uint32_t)d[i] << 10 ^ (uint32_t)d[i + 1] << 5 ^ d[i + 2]) & (HN - 1);
            int64_t c = head[h];
            for (int tries = 0; c >= 0 && i - (uint64_t)c <= 32768 && tries < 64; tries++) {
                int l = 0;
                uint64_t max = n - i < 258 ? n - i : 258;
                while ((uint64_t)l < max && d[c + l] == d[i + l]) l++;
                if (l > best) { best = l; bd = i - (uint64_t)c; if (l == 258) break; }
                int64_t pc = prev[c & 32767];
                if (pc >= c) break;
                c = pc;
            }
        }
        int adv = best >= 3 ? best : 1;
        for (int k = 0; k < adv && i + k + 3 <= n; k++) {
            uint64_t q = i + (uint64_t)k;
            uint32_t h = ((uint32_t)d[q] << 10 ^ (uint32_t)d[q + 1] << 5 ^ d[q + 2]) & (HN - 1);
            prev[q & 32767] = head[h]; head[h] = (int64_t)q;
        }
        if (best >= 3) {
            int li = 28;
            while (LBASE[li] > best) li--;
            put_lit(&b, 257 + li); bw_put(&b, (uint32_t)(best - LBASE[li]), LEXT[li]);
            int di = 29;
            while (DBASE[di] > bd) di--;
            bw_huff(&b, (uint32_t)di, 5); bw_put(&b, (uint32_t)(bd - DBASE[di]), DEXT[di]);
        } else put_lit(&b, d[i]);
        i += (uint64_t)adv;
    }
    put_lit(&b, 256);
    if (b.nb) bw_put(&b, 0, 8 - b.nb);
    free(head); free(prev);
    *outn = b.n;
    return b.p;
}

typedef struct { uint8_t *p; uint64_t n, cap; } zb_t;
static void zb_put(zb_t *b, const void *d, uint64_t n) {
    if (b->n + n > b->cap) { b->cap = (b->n + n) * 2 + 4096; b->p = realloc(b->p, b->cap); }
    memcpy(b->p + b->n, d, n); b->n += n;
}
static void zb_16(zb_t *b, uint16_t v) { uint8_t t[2] = {(uint8_t)v, (uint8_t)(v >> 8)}; zb_put(b, t, 2); }
static void zb_32(zb_t *b, uint32_t v) { uint8_t t[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; zb_put(b, t, 4); }
typedef struct { zb_t out, cd; uint32_t count; int err; } zipw;

static void zip_add(zipw *z, const char *name, const struct stat *st, const uint8_t *data, uint64_t n) {
    struct tm tm;
    time_t t = st->st_mtime;
    localtime_r(&t, &tm);
    uint16_t dt = (uint16_t)(tm.tm_hour << 11 | tm.tm_min << 5 | tm.tm_sec / 2);
    uint16_t dd = (uint16_t)((tm.tm_year > 80 ? tm.tm_year - 80 : 0) << 9 | (tm.tm_mon + 1) << 5 | tm.tm_mday);
    uint32_t crc = crc32z(0, data, n);
    uint8_t *comp = NULL; uint64_t cn = n;
    uint16_t method = 0;
    if (n > 0 && S_ISREG(st->st_mode)) {
        comp = deflate_fixed(data, n, &cn);
        if (cn < n) method = 8; else { free(comp); comp = NULL; cn = n; }
    }
    if (z->out.n > 0xffffffffu || cn > 0xffffffffu) { z->err = 1; free(comp); return; }
    uint32_t off = (uint32_t)z->out.n;
    uint16_t nl = (uint16_t)strlen(name);
    zb_32(&z->out, 0x04034b50); zb_16(&z->out, 20); zb_16(&z->out, 0x0800); zb_16(&z->out, method);
    zb_16(&z->out, dt); zb_16(&z->out, dd); zb_32(&z->out, crc); zb_32(&z->out, (uint32_t)cn); zb_32(&z->out, (uint32_t)n);
    /* "UX" do Info-ZIP (0x5855), como o ditto do macOS grava: atime e mtime exatos; no local, também uid e gid */
    uint8_t ux[16] = {0x55, 0x58, 12, 0};
    uint32_t at = (uint32_t)st->st_atime, mt32 = (uint32_t)t;
    for (int k = 0; k < 4; k++) { ux[4 + k] = (uint8_t)(at >> 8 * k); ux[8 + k] = (uint8_t)(mt32 >> 8 * k); }
    ux[12] = (uint8_t)st->st_uid; ux[13] = (uint8_t)(st->st_uid >> 8); ux[14] = (uint8_t)st->st_gid; ux[15] = (uint8_t)(st->st_gid >> 8);
    zb_16(&z->out, nl); zb_16(&z->out, 16); zb_put(&z->out, name, nl); zb_put(&z->out, ux, 16);
    zb_put(&z->out, comp ? comp : data, cn);
    zb_32(&z->cd, 0x02014b50); zb_16(&z->cd, 0x0314); zb_16(&z->cd, 20); zb_16(&z->cd, 0x0800); zb_16(&z->cd, method);
    zb_16(&z->cd, dt); zb_16(&z->cd, dd); zb_32(&z->cd, crc); zb_32(&z->cd, (uint32_t)cn); zb_32(&z->cd, (uint32_t)n);
    zb_16(&z->cd, nl); zb_16(&z->cd, 12); zb_16(&z->cd, 0); zb_16(&z->cd, 0); zb_16(&z->cd, 0);
    zb_32(&z->cd, (uint32_t)(st->st_mode & 0xffff) << 16 | (S_ISDIR(st->st_mode) ? 0x10 : 0)); zb_32(&z->cd, off);
    ux[2] = 8;
    zb_put(&z->cd, name, nl); zb_put(&z->cd, ux, 12);
    z->count++;
    free(comp);
}
static int zip_tree(zipw *z, const char *src, const char *name, int depth) {
    struct stat st;
    if (lstat(src, &st)) { fprintf(stderr, "ditto: %s: %s\n", src, strerror(errno)); return -1; }
    if (S_ISDIR(st.st_mode)) {
        if (name[0]) { char nm[PATH_MAX]; snprintf(nm, sizeof nm, "%s/", name); zip_add(z, nm, &st, (const uint8_t *)"", 0); }
        if (depth > 512) return 0;
        DIR *d = opendir(src);
        if (!d) return -1;
        struct dirent *de;
        char **names = NULL; int nn = 0, cap = 0;
        while ((de = readdir(d))) {
            if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
            if (nn == cap) { cap = cap ? cap * 2 : 32; names = realloc(names, sizeof *names * (size_t)cap); }
            names[nn++] = strdup(de->d_name);
        }
        closedir(d);
        qsort(names, (size_t)nn, sizeof *names, pscmp);
        int rc = 0;
        for (int i = 0; i < nn; i++) {
            char s2[PATH_MAX], n2[PATH_MAX];
            snprintf(s2, sizeof s2, "%s/%s", src, names[i]);
            snprintf(n2, sizeof n2, "%s%s%s", name, name[0] ? "/" : "", names[i]);
            if (zip_tree(z, s2, n2, depth + 1)) rc = -1;
            free(names[i]);
        }
        free(names);
        return rc;
    }
    if (S_ISLNK(st.st_mode)) {
        char t[PATH_MAX];
        ssize_t n = readlink(src, t, sizeof t);
        if (n < 0) return -1;
        zip_add(z, name, &st, (const uint8_t *)t, (uint64_t)n);
        return 0;
    }
    if (!S_ISREG(st.st_mode)) return 0;
    uint64_t n;
    uint8_t *d = slurp(src, &n);
    if (!d) { fprintf(stderr, "ditto: %s: %s\n", src, strerror(errno)); return -1; }
    zip_add(z, name, &st, d, n);
    free(d);
    return 0;
}
static int zip_create(char **srcs, int ns, const char *zip, int keep_parent) {
    zipw z = {0};
    int rc = 0;
    for (int i = 0; i < ns; i++) {
        char s[PATH_MAX];
        snprintf(s, sizeof s, "%s", srcs[i]);
        size_t l = strlen(s);
        while (l > 1 && s[l - 1] == '/') s[--l] = 0;
        struct stat st;
        if (lstat(s, &st)) { fprintf(stderr, "ditto: %s: %s\n", s, strerror(errno)); return 1; }
        const char *b = strrchr(s, '/');
        b = b ? b + 1 : s;
        if (!S_ISDIR(st.st_mode) && keep_parent && b != s) {
            /* arquivo com --keepParent: o ditto do macOS guarda a pasta onde ele está ("lib/dyld") */
            char par[PATH_MAX], nm[PATH_MAX];
            snprintf(par, sizeof par, "%.*s", (int)(b - 1 - s), s);
            if (!par[0]) snprintf(par, sizeof par, "/");
            const char *pb = strrchr(par, '/');
            pb = pb && pb[1] ? pb + 1 : par;
            struct stat ps;
            if (strcmp(pb, "/") && !lstat(par, &ps)) {
                snprintf(nm, sizeof nm, "%s/", pb);
                zip_add(&z, nm, &ps, (const uint8_t *)"", 0);
                snprintf(nm, sizeof nm, "%s/%s", pb, b);
                if (zip_tree(&z, s, nm, 0)) rc = 1;
                continue;
            }
        }
        if (zip_tree(&z, s, S_ISDIR(st.st_mode) && !keep_parent ? "" : b, 0)) rc = 1;
    }
    if (z.err) { fprintf(stderr, "ditto: arquivo grande demais para zip sem zip64\n"); return 1; }
    uint32_t cdo = (uint32_t)z.out.n;
    zb_put(&z.out, z.cd.p, z.cd.n);
    zb_32(&z.out, 0x06054b50); zb_16(&z.out, 0); zb_16(&z.out, 0); zb_16(&z.out, (uint16_t)z.count); zb_16(&z.out, (uint16_t)z.count);
    zb_32(&z.out, (uint32_t)z.cd.n); zb_32(&z.out, cdo); zb_16(&z.out, 0);
    if (write_file(zip, z.out.p, z.out.n, 0644)) { fprintf(stderr, "ditto: %s: %s\n", zip, strerror(errno)); rc = 1; }
    free(z.out.p); free(z.cd.p);
    return rc;
}

int main(int argc, char **argv) {
    int create = 0, extract = 0, pkzip = 0, keep_parent = 0;
    const char *bomf = NULL;
    char **pos = calloc((size_t)argc + 1, sizeof *pos);
    int np = 0;
    is_root = geteuid() == 0;
    for (int i = 1; i < argc; i++) {
        char *a = argv[i];
        if (!strcmp(a, "--")) { while (++i < argc) pos[np++] = argv[i]; break; }
        if (a[0] != '-' || !a[1]) { pos[np++] = a; continue; }
        if (a[1] == '-') {
            if (!strcmp(a, "--bom")) { if (++i >= argc) { usage(); return 1; } bomf = argv[i]; }
            else if (!strcmp(a, "--keepParent")) keep_parent = 1;
            else if (!strcmp(a, "--help")) { usage(); return 0; }
            else if (!strcmp(a, "--arch") || !strcmp(a, "--zlibCompressionLevel") || !strcmp(a, "--password")) { if (++i >= argc) { usage(); return 1; } }
            /* --rsrc, --norsrc, --extattr, --noextattr, --qtn, --noqtn, --acl, --noacl, --sequesterRsrc,
             * --nopreserveHFSCompression...: aceitos, sem efeito no mOS */
            continue;
        }
        for (char *c = a + 1; *c; c++) {
            switch (*c) {
            case 'c': create = 1; break;
            case 'x': extract = 1; break;
            case 'k': pkzip = 1; break;
            case 'v': verbose = verbose ? verbose : 1; break;
            case 'V': verbose = 2; break;
            case 'X': case 'z': case 'j': case 'H': case 'L': case 'P': break;
            case 'h': usage(); return 0;
            default: fprintf(stderr, "ditto: illegal option -- %c\n", *c); usage(); return 1;
            }
        }
    }
    if (np < 2) { usage(); return 1; }
    const char *dst = pos[np - 1];
    if ((create || extract) && !pkzip) { fprintf(stderr, "ditto: arquivos CPIO ainda não são suportados no mOS (use -k)\n"); return 1; }
    if (create) return zip_create(pos, np - 1, dst, keep_parent);
    if (extract) {
        int rc = 0;
        for (int i = 0; i < np - 1; i++) rc |= unzip_to(pos[i], dst);
        return rc;
    }
    pathset ps = {0}, *bom = NULL;
    if (bomf) {
        uint64_t n;
        uint8_t *d = slurp(bomf, &n);
        bom_list l;
        if (!d || bom_read(d, n, &l)) { fprintf(stderr, "ditto: %s: não é um Bom\n", bomf); free(d); return 1; }
        ps.p = malloc(sizeof *ps.p * (size_t)(l.n + 1));
        for (int i = 0; i < l.n; i++) {
            const char *p = l.e[i].path;
            if (!strncmp(p, "./", 2)) p += 2;
            ps.p[ps.n++] = strdup(p);
        }
        qsort(ps.p, (size_t)ps.n, sizeof *ps.p, pscmp);
        bom_list_free(&l);
        free(d);
        bom = &ps;
    }
    int rc = 0;
    struct stat ds;
    int dst_dir = !stat(dst, &ds) && S_ISDIR(ds.st_mode);
    for (int i = 0; i < np - 1; i++) {
        struct stat st;
        if (lstat(pos[i], &st)) { fprintf(stderr, "ditto: %s: %s\n", pos[i], strerror(errno)); rc = 1; continue; }
        if (verbose) fprintf(stderr, ">>> Copying %s \n", pos[i]);
        char target[PATH_MAX];
        if (!S_ISDIR(st.st_mode) && (dst_dir || np > 2)) {
            const char *b = strrchr(pos[i], '/');
            snprintf(target, sizeof target, "%s/%s", dst, b ? b + 1 : pos[i]);
            if (np > 2) mkdirs(dst, 0755);
        } else {
            snprintf(target, sizeof target, "%s", dst);
            if (!S_ISDIR(st.st_mode)) {   /* arquivo num caminho novo: o ditto cria as pastas que faltam */
                char par[PATH_MAX];
                snprintf(par, sizeof par, "%s", dst);
                char *sl = strrchr(par, '/');
                if (sl && sl != par) { *sl = 0; mkdirs(par, 0755); }
            }
        }
        if (copy_tree(pos[i], target, "", S_ISDIR(st.st_mode) ? bom : NULL, 0)) rc = 1;
    }
    for (int i = 0; i < ps.n; i++) free(ps.p[i]);
    free(ps.p);
    return rc;
}
