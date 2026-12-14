/*
 * mOS — leitura de volumes feitos pelo macOS com os drivers do kernel (kernel/fs: HFS+, APFS, FAT, .dmg), para
 * comparar com a árvore de origem (tools/fs_macos_oracle_test.sh).
 *   fsoracle <imagem> [--com-volume]   imagem crua (GPT/MBR/volume sem tabela) ou .dmg; imprime um manifesto por
 *   entrada (com --com-volume, os caminhos começam por /<nome do volume>, como num -mountroot do hdiutil):
 *     D <caminho> <modo> <st_flags>
 *     F <caminho> <modo> <tamanho> <crc32> <mtime> <st_flags>
 *     L <caminho> <alvo>
 *     X <caminho> <nome> <tamanho> <crc32>         (um por atributo estendido, menos FinderInfo/ResourceFork vazios)
 * Os caminhos são relativos à raiz do volume e saem em NFC (como o dfs entrega). Um "==" por volume.
 */
#include "fs.h"
#include <time.h>
#ifndef _WIN32
#define _ftelli64 ftello
#endif

long long g_live_allocs, g_live_bytes;
void rtc_now(datetime_t *dt) {
    time_t t = time(NULL);
    struct tm *m = gmtime(&t);
    dt->year = m->tm_year + 1900; dt->month = m->tm_mon + 1; dt->day = m->tm_mday;
    dt->hour = m->tm_hour; dt->minute = m->tm_min; dt->second = m->tm_sec; dt->weekday = m->tm_wday;
}
u32 rand32(void) { return (u32)rand() << 16 ^ (u32)rand(); }
void dfs_publish_new(dmount_t *before) { (void)before; }
bool blk_read(blkdev_t *d, u64 off, void *buf, u64 len) { return d->read(d, off, buf, len); }
bool blk_write(blkdev_t *d, u64 off, const void *buf, u64 len) { return d->write && d->write(d, off, buf, len); }
bool blk_flush(blkdev_t *d) { return !d->flush || d->flush(d); }
void pcache_drop(blkdev_t *d) { (void)d; }

static u32 crc_tab[256];
static u32 crc32(const u8 *p, u64 n) {
    if (!crc_tab[1])
        for (u32 i = 0; i < 256; i++) {
            u32 c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            crc_tab[i] = c;
        }
    u32 c = ~0u;
    for (u64 i = 0; i < n; i++) c = crc_tab[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}

static u8 *img;
static u64 img_size;
static bool rd(blkdev_t *d, u64 off, void *buf, u64 len) {
    (void)d;
    if (off > img_size || len > img_size - off) return false;
    memcpy(buf, img + off, len);
    return true;
}
static int errors;

static void xattrs(dmount_t *m, dnode_t *n, const char *path) {
    if (!m->ops->listxattr || !m->ops->getxattr) return;
    char names[8192];
    i64 len = m->ops->listxattr(m, n, names, sizeof names);
    if (len < 0) return;
    for (i64 i = 0; i < len;) {
        const char *nm = names + i;
        i += (i64)strlen(nm) + 1;
        static u8 val[1 << 22];
        i64 v = m->ops->getxattr(m, n, nm, val, sizeof val);
        if (v < 0) { errors++; printf("! %s xattr %s ilegível (%lld)\n", path, nm, (long long)v); continue; }
        printf("X %s %s %lld %08x\n", path, nm, (long long)v, crc32(val, (u64)v));
    }
}

static void walk(dmount_t *m, dnode_t *dir, const char *rel) {
    for (dnode_t *c = dfs_first_child(dir); c; c = c->next) {
        char path[2048];
        snprintf(path, sizeof path, "%s/%s", rel, c->name);
        if (c->type == DN_DIR) {
            printf("D %s %o %x\n", path, c->mode & 07777, c->flags);
            xattrs(m, c, path);
            walk(m, c, path);
            continue;
        }
        u64 len = 0;
        u8 *b = dfs_read_all(c, 1ull << 31, &len);
        if (!b && c->size) { errors++; printf("! %s (%llu bytes) ERRO DE LEITURA\n", path, (unsigned long long)c->size); continue; }
        if (c->type == DN_LINK) printf("L %s %.*s\n", path, (int)len, b ? (char *)b : "");
        else printf("F %s %o %llu %08x %lld %x\n", path, c->mode & 07777, (unsigned long long)len, crc32(b, len), (long long)c->mtime, c->flags);
        if (c->type != DN_LINK) xattrs(m, c, path);
        kfree(b);
    }
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "uso: fsoracle <imagem> [--com-volume]\n"); return 2; }
    bool por_volume = argc > 2 && !strcmp(argv[2], "--com-volume");
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END);
    img_size = (u64)_ftelli64(f);
    fseek(f, 0, SEEK_SET);
    img = malloc(img_size);
    if (fread(img, 1, img_size, f) != img_size) { fprintf(stderr, "leitura falhou\n"); return 2; }
    fclose(f);
    extern int fat_host_tz_min;          /* o FAT guarda hora local: o fuso do host, como o msdosfs do macOS */
    time_t now = time(NULL);
    struct tm lt;
    localtime_r(&now, &lt);
    fat_host_tz_min = (int)(lt.tm_gmtoff / 60);
    dfs_init();
    int n;
    size_t al = strlen(argv[1]);
    if (al > 4 && !strcmp(argv[1] + al - 4, ".dmg")) n = dfs_mount_memory(img, img_size, argv[1]);
    else {
        blkdev_t *d = calloc(1, sizeof *d);
        d->size = img_size; d->read = rd;
        n = dfs_mount_disk(d, "oraculo");
    }
    if (!n) { fprintf(stderr, "nenhum volume montado\n"); return 1; }
    for (dmount_t *m = dfs_mounts(); m; m = m->next) {
        printf("== %s %s\n", m->ops->name, m->volname);
        char rel[800] = "";
        if (por_volume) snprintf(rel, sizeof rel, "/%s", m->volname);
        walk(m, m->root, rel);
    }
    return errors ? 1 : 0;
}
