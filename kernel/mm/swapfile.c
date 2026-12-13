/* mOS — arquivo de swap: segundo nível do swap comprimido (mm/swap.c), para a página que o compressor recusa.
 *
 * Onde: \EFI\mOS\vm\swapfile0 no volume do sistema (a ESP no PC instalado), fora da árvore \mOS\ que o persist espelha no
 * VFS, como o boot.log (fs/bootlog.c): nenhum processo o abre e nenhuma gravação do persist realoca os clusters dele.
 * O arquivo é criado uma vez (fat_reserve_file: clusters alocados, conteúdo não gravado) com RAM/4, de 32 MiB a 1 GiB,
 * limitado a 1/8 do espaço livre; num boot seguinte é reaproveitado com o tamanho que tiver.
 *
 * E/S: as faixas do arquivo vêm da FAT (fat_extents) e a gravação vai direto ao driver do disco, em blocos de 4 KiB, sem
 * o page cache (que alocaria memória justamente quando falta). Só em disco SATA (AHCI) ou NVMe: os dois esperam a
 * conclusão por varredura, também com as interrupções desligadas (a leitura acontece na falta de página, dentro da trava
 * de faixa); o pendrive (usb_msc) espera com sleep_ms e fica de fora. Só com a trava grande: é ela que serializa o driver
 * com o resto do kernel (o persist, o bootlog).
 *
 * Cifra: como o "secure virtual memory" do macOS, nada sai em claro. Chave aleatória por boot (crypto_random), ChaCha20-
 * Poly1305 por bloco com nonce = (bloco, geração do bloco) e o número do bloco como dado associado. A tag fica na RAM
 * (20 bytes por bloco): bloco velho, de outro boot ou mexido fora do kernel não volta (swap_load falha e a página não é
 * mapeada).
 *
 * Liga sozinho: swapfile_poll (chamado pela thread vm_pageout) espera o volume do sistema ficar gravável, depois de 10 s
 * de boot. Com /Sistema/Biblioteca/sem-arquivo-de-swap no VFS, não liga. */
#include "kernel.h"
#include "fs.h"
#include "storage.h"
#include "sysstate.h"
#include "origin.h"
#include "vfs.h"
#include "crypto.h"
#include "vmcomp.h"

#define SF_DIR    "/EFI/mOS/vm"
#define SF_PATH   SF_DIR "/swapfile0"
#define SF_MIN    (32ull << 20)
#define SF_MAX    (1ull << 30)
#define SF_MAXEXT 1024

typedef struct { u32 gen; u8 tag[16]; } sfmeta_t;

static int state;                     /* 0 = esperando o volume, 1 = ligado, 2 = desistiu */
static blkdev_t *disk;
static u64 *ext_file, *ext_off, *ext_len;   /* faixa i: [ext_file[i], +ext_len[i]) do arquivo em ext_off[i] do disco */
static int next;
static u64 nblocks;
static sfmeta_t *meta;
static u8 key[32];
static u8 *bounce;

/* faixa que contém o deslocamento `off` do arquivo (busca binária no início de cada faixa) */
static int ext_find(u64 off) {
    int lo = 0, hi = next - 1;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (ext_file[mid] <= off) lo = mid; else hi = mid - 1;
    }
    return lo;
}

static bool raw_io(u64 off, u8 *buf, u64 len, bool write) {
    for (int i = ext_find(off); i < next && len; i++) {
        u64 in = off - ext_file[i];
        if (in >= ext_len[i]) return false;
        u64 k = MIN(len, ext_len[i] - in);
        bool ok = write ? disk->write(disk, ext_off[i] + in, buf, k) : disk->read(disk, ext_off[i] + in, buf, k);
        if (!ok) return false;
        buf += k; len -= k; off += k;
    }
    return len == 0;
}

static void nonce_of(u64 blk, u32 gen, u8 n[12]) {
    memset(n, 0, 12);
    for (int i = 0; i < 4; i++) { n[i] = (u8)(blk >> (8 * i)); n[4 + i] = (u8)(gen >> (8 * i)); }
    n[8] = (u8)(blk >> 32);
}

static bool sf_io(u64 blk, void *page, bool write) {
    if (blk >= nblocks || !bkl_held()) return false;     /* o driver só com a trava grande */
    u8 nonce[12], aad[8];
    for (int i = 0; i < 8; i++) aad[i] = (u8)(blk >> (8 * i));
    sfmeta_t *m = &meta[blk];
    if (write) {
        if (m->gen == 0xFFFFFFFFu) return false;          /* nonce esgotado neste bloco */
        u32 g = m->gen + 1;
        nonce_of(blk, g, nonce);
        u8 tag[16];
        chacha20poly1305_seal(key, nonce, aad, sizeof aad, page, 4096, bounce, tag);
        if (!raw_io(blk * 4096, bounce, 4096, true)) return false;
        m->gen = g;
        memcpy(m->tag, tag, 16);
        return true;
    }
    if (!m->gen) return false;                            /* nunca gravado neste boot */
    if (!raw_io(blk * 4096, page, 4096, false)) return false;
    nonce_of(blk, m->gen, nonce);
    return chacha20poly1305_open(key, nonce, aad, sizeof aad, page, 4096, page, m->tag) == 0;
}

static bool disk_ok(int idx) {
    const char *n = storage_disk_name(idx);
    return !strncmp(n, "sata", 4) || !strncmp(n, "nvme", 4);
}

/* cria (se preciso) e liga. false = desistir neste boot (o motivo vai no log). */
static bool start(void) {
    fatfs_t *fs = persist_volume();
    int di = persist_disk_index();
    blkdev_t *d = storage_disk(di);
    if (!fs || !d || !d->write || !d->read) { kprintf("swapfile: sem disco do sistema gravável\n"); return false; }
    if (!disk_ok(di)) { kprintf("swapfile: o sistema está em %s: sem arquivo de swap (só SATA ou NVMe)\n", storage_disk_name(di)); return false; }
    bool dir;
    u64 size = 0;
    if (!fat_stat(fs, SF_PATH, &dir, &size)) {
        u64 total = 0, freeb = 0;
        fat_space(fs, &total, &freeb);
        u64 want = pmm_total_pages() * 4096 / 4;
        if (want > SF_MAX) want = SF_MAX;
        if (want > freeb / 8) want = freeb / 8;
        want &= ~((1ull << 20) - 1);
        if (want < SF_MIN) { kprintf("swapfile: pouco espaço livre (%llu MiB): sem arquivo de swap\n", freeb >> 20); return false; }
        if (!fat_mkdir(fs, "/EFI/mOS") || !fat_mkdir(fs, SF_DIR) || !fat_reserve_file(fs, SF_PATH, want)) {
            kprintf("swapfile: não consegui criar %s com %llu MiB\n", SF_PATH, want >> 20);
            return false;
        }
        kprintf("swapfile: %s criado com %llu MiB\n", SF_PATH, want >> 20);
    } else if (dir) { kprintf("swapfile: %s é uma pasta\n", SF_PATH); return false; }
    ext_file = kcalloc(SF_MAXEXT, sizeof *ext_file);
    ext_off = kcalloc(SF_MAXEXT, sizeof *ext_off);
    ext_len = kcalloc(SF_MAXEXT, sizeof *ext_len);
    if (!ext_file || !ext_off || !ext_len) return false;
    int n = fat_extents(fs, SF_PATH, ext_off, ext_len, SF_MAXEXT, &size);
    if (n <= 0) { kprintf("swapfile: %s fragmentado demais ou ilegível\n", SF_PATH); return false; }
    u64 part = origin_get()->part_off, lbs = d->lbs ? d->lbs : 512, acc = 0;
    for (int i = 0; i < n; i++) {
        ext_off[i] += part;
        ext_file[i] = acc;
        if (acc + ext_len[i] > size) ext_len[i] = size - acc;   /* o último cluster passa do tamanho */
        acc += ext_len[i];
        if ((ext_off[i] | ext_len[i]) % lbs) { kprintf("swapfile: faixa fora do bloco do disco (%llu)\n", lbs); return false; }
    }
    next = n;
    nblocks = size / 4096;
    if (nblocks < 16) { kprintf("swapfile: %s pequeno demais\n", SF_PATH); return false; }
    meta = kcalloc((usize)nblocks, sizeof *meta);
    bounce = kmalloc_pages(4096);
    if (!meta || !bounce) { kprintf("swapfile: sem memória para %llu blocos\n", nblocks); return false; }
    crypto_random(key, sizeof key);
    disk = d;
    if (!swap_disk_attach(sf_io, nblocks)) return false;
    kprintf("swapfile: %s ligado: %llu MiB em %d faixa(s) de %s, cifrado (ChaCha20-Poly1305, chave do boot)\n", SF_PATH,
            (nblocks * 4096) >> 20, n, storage_disk_name(di));
    return true;
}

void swapfile_poll(void) {
    if (state || timer_ticks() < 10000) return;
    if (!persist_writable() || !persist_volume()) return;   /* modo Live, primeiro boot seguro ou volume ainda subindo */
    if (vfs_lookup("/Sistema/Biblioteca/sem-arquivo-de-swap")) { state = 2; kprintf("swapfile: desligado (sem-arquivo-de-swap)\n"); return; }
    state = start() ? 1 : 2;
}
