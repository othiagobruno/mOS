/*
 * mOS — utf8_compose (kernel/fs/dfs.c) contra o NFC do Unicode: lê nomes em NFD (um por linha) e imprime o
 * resultado. tools/nfc_compose_test.sh gera as entradas e confere com o unicodedata.normalize('NFC') do Python.
 */
#include "fs.h"
#include <time.h>

long long g_live_allocs, g_live_bytes;
void rtc_now(datetime_t *dt) { memset(dt, 0, sizeof *dt); dt->year = 2026; dt->month = 1; dt->day = 1; }
u32 rand32(void) { return 4; }
void dfs_publish_new(dmount_t *before) { (void)before; }
bool blk_read(blkdev_t *d, u64 off, void *buf, u64 len) { return d->read(d, off, buf, len); }
bool blk_write(blkdev_t *d, u64 off, const void *buf, u64 len) { return d->write && d->write(d, off, buf, len); }
bool blk_flush(blkdev_t *d) { return !d->flush || d->flush(d); }
void pcache_drop(blkdev_t *d) { (void)d; }

int main(void) {
    static char line[4096];
    while (fgets(line, sizeof line, stdin)) {
        size_t n = strlen(line);
        if (n && line[n - 1] == '\n') line[--n] = 0;
        utf8_compose(line);
        puts(line);
    }
    return 0;
}
