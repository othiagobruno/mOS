/*
 * mOS — arquivo de swap no FAT (kernel/fs/fat.c: fat_reserve_file + fat_extents, usados por kernel/mm/swapfile.c).
 * O arquivo nasce com os clusters alocados e sem gravar conteúdo; as faixas que o kernel grava direto no disco não
 * podem cruzar com nenhum outro arquivo, e o resto do volume continua intacto.
 *   gcc -O1 -g -DMOS_HOST_TEST -Ikernel/include -Itools tools/swapfile_fat_test.c kernel/fs/fat.c kernel/fs/blkdev.c \
 *       kernel/fs/dfs.c kernel/fs/inflate.c kernel/fs/lzfse.c kernel/fs/bzip2.c kernel/fs/xz.c kernel/fs/dmg.c \
 *       kernel/fs/apfs.c kernel/fs/hfsplus.c kernel/fs/hfsplus_wr.c -o /tmp/swapfile_fat && /tmp/swapfile_fat
 */
#include "fs.h"
#include <time.h>

long long g_live_allocs, g_live_bytes;
void rtc_now(datetime_t *dt) { *dt = (datetime_t){2026, 12, 13, 12, 0, 0, 0}; }
u32 rand32(void) { return 7; }
u64 timer_ticks(void) { return 1; }
void dfs_publish_new(dmount_t *before) { (void)before; }
bool fat_format(blkdev_t *dev, const char *label);

#define SZ (64ull << 20)
static u8 *img;
static u64 data_writes;
static bool rd(blkdev_t *d, u64 off, void *buf, u64 len) { (void)d; memcpy(buf, img + off, len); return true; }
static bool wr(blkdev_t *d, u64 off, const void *buf, u64 len) { (void)d; memcpy(img + off, buf, len); data_writes += len; return true; }
bool blk_read(blkdev_t *d, u64 off, void *buf, u64 len) { return d->read(d, off, buf, len); }
bool blk_write(blkdev_t *d, u64 off, const void *buf, u64 len) { return d->write && d->write(d, off, buf, len); }
bool blk_flush(blkdev_t *d) { return !d->flush || d->flush(d); }
void pcache_drop(blkdev_t *d) { (void)d; }

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FALHA %d: %s\n", __LINE__, #c); } } while (0)

typedef struct { u64 off[1024], len[1024]; int n; u64 size; } ext_t;
static void ext(fatfs_t *fs, const char *p, ext_t *e) { e->n = fat_extents(fs, p, e->off, e->len, 1024, &e->size); }
static bool overlap(const ext_t *a, const ext_t *b) {
    for (int i = 0; i < a->n; i++)
        for (int j = 0; j < b->n; j++)
            if (a->off[i] < b->off[j] + b->len[j] && b->off[j] < a->off[i] + a->len[i]) return true;
    return false;
}
static u64 total(const ext_t *e) { u64 t = 0; for (int i = 0; i < e->n; i++) t += e->len[i]; return t; }

int main(void) {
    img = calloc(1, SZ);
    blkdev_t dev = {.size = SZ, .read = rd, .write = wr};
    CHECK(fat_format(&dev, "SWAP"));
    fatfs_t *fs = fat_mount(&dev);
    CHECK(fs != NULL);
    if (!fs) return 1;
    fat_enable_rw(fs);
    static u8 big[1 << 20];
    for (u32 i = 0; i < sizeof big; i++) big[i] = (u8)(i * 13 + 1);
    /* buracos: arquivos de 1 MiB, um sim um não apagado */
    char nm[32];
    for (int i = 0; i < 12; i++) { snprintf(nm, sizeof nm, "/f%d.bin", i); CHECK(fat_write_file(fs, nm, big, sizeof big)); }
    for (int i = 0; i < 12; i += 2) { snprintf(nm, sizeof nm, "/f%d.bin", i); CHECK(fat_remove(fs, nm)); }
    CHECK(fat_mkdir(fs, "/EFI"));
    CHECK(fat_mkdir(fs, "/EFI/mOS"));
    CHECK(fat_mkdir(fs, "/EFI/mOS/vm"));
    /* 8 MiB contíguos: cabem depois dos arquivos, numa faixa só, sem gravar dados */
    u64 w0 = data_writes;
    CHECK(fat_reserve_file(fs, "/EFI/mOS/vm/swapfile0", 8u << 20));
    CHECK(data_writes - w0 < (512u << 10));           /* só as duas FATs (16384 entradas) e o diretório, nunca os 8 MiB */
    ext_t e, o;
    ext(fs, "/EFI/mOS/vm/swapfile0", &e);
    CHECK(e.n == 1 && e.size == (8u << 20) && total(&e) >= e.size);
    CHECK(!fat_reserve_file(fs, "/EFI/mOS/vm/swapfile0", 4096));   /* já existe */
    bool dir; u64 sz;
    CHECK(fat_stat(fs, "/EFI/mOS/vm/swapfile0", &dir, &sz) && !dir && sz == (8u << 20));
    for (int i = 1; i < 12; i += 2) {
        snprintf(nm, sizeof nm, "/f%d.bin", i);
        ext(fs, nm, &o);
        CHECK(o.n >= 1 && !overlap(&e, &o));
    }
    /* mais que o maior buraco e que o espaço do fim: cadeia fragmentada, mas toda dele */
    u64 tot = 0, fr = 0;
    CHECK(fat_space(fs, &tot, &fr));
    u64 want = fr - (1u << 20);
    CHECK(fat_reserve_file(fs, "/EFI/mOS/vm/swapfile1", want));
    ext_t g;
    ext(fs, "/EFI/mOS/vm/swapfile1", &g);
    CHECK(g.n > 1 && g.size == want && total(&g) >= want);
    CHECK(!overlap(&g, &e));
    for (int i = 1; i < 12; i += 2) { snprintf(nm, sizeof nm, "/f%d.bin", i); ext(fs, nm, &o); CHECK(!overlap(&g, &o)); }
    CHECK(!fat_reserve_file(fs, "/EFI/mOS/vm/swapfile2", 4u << 20));   /* sem espaço: recusa e não deixa nada */
    CHECK(!fat_stat(fs, "/EFI/mOS/vm/swapfile2", &dir, &sz));
    /* gravação direta nas faixas (como o swapfile.c) não toca nos outros arquivos */
    for (int i = 0; i < e.n; i++) memset(img + e.off[i], 0xA5, e.len[i]);
    for (int i = 0; i < g.n; i++) memset(img + g.off[i], 0x5A, g.len[i]);
    for (int i = 1; i < 12; i += 2) {
        u64 n = 0;
        snprintf(nm, sizeof nm, "/f%d.bin", i);
        u8 *b = fat_read_file(fs, nm, &n);
        CHECK(b && n == sizeof big && !memcmp(b, big, n));
        kfree(b);
    }
    /* outro boot: monta de novo, as faixas são as mesmas */
    CHECK(fat_sync(fs));
    fat_unmount(fs);
    fs = fat_mount(&dev);
    CHECK(fs != NULL);
    if (!fs) return 1;
    ext_t e2;
    ext(fs, "/EFI/mOS/vm/swapfile0", &e2);
    CHECK(e2.n == e.n && e2.off[0] == e.off[0] && e2.size == e.size);
    fat_unmount(fs);
    free(img);
    printf("swapfile_fat: %d verificações, %d falha(s)\n", checks, fails);
    return fails != 0;
}
