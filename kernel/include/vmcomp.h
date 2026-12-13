/* mOS — compressor de memória (mm/vmcomp.c) e swap comprimido (mm/swap.c) */
#pragma once

#define VMC_WORDS 1024u      /* palavras de 32 bits numa página de 4 KiB */
#define VMC_MAX   1984u      /* maior saída guardada; acima disso a página fica na RAM */

/* comprime a página (4 KiB) em out; 0 = não coube em cap */
u32  vmc_compress(const void *page, u8 *out, u32 cap);
/* false = fluxo corrompido ou com bytes sobrando */
bool vmc_decompress(const u8 *in, u32 len, void *page);

void *vmc_zalloc(u32 len);   /* objeto da zona, NULL = sem memória, acima do teto ou len inválido */
void  vmc_zfree(void *obj);
void  vmc_zone_limit(u64 pages);
u64   vmc_zone_pages(void);
u64   vmc_zone_bytes(void);

/* PTE de swap: P = 0, bit 52, slot nos bits 12..35. Guarda RW (1), JWP (10) e NX (63) da PTE de origem. */
#define SWAP_MARK     (1ULL << 52)
#define SWAP_SLOTBITS 24u
#define SWAP_KEEP     ((1ULL << 1) | (1ULL << 10) | (1ULL << 63))

typedef struct {
    u64 slots_used, zero_pages, zone_pages, zone_bytes, stored_pages;
    u64 nout, nin, rejected;
    u64 disk_blocks, disk_used, disk_out, disk_in, disk_errors;   /* segundo nível (arquivo de swap, mm/swapfile.c) */
    u64 frames_held;                                              /* páginas esperando a gravação no disco */
} swap_stats_t;
void swap_stats(swap_stats_t *s);

/* Segundo nível em disco (mm/swap.c + mm/swapfile.c): a página que o compressor recusa vai para um bloco de 4 KiB.
 * io lê ou grava o bloco blk (0..nblocks-1) de/para page; false = erro (ou tag de integridade inválida na leitura). */
typedef bool (*swap_disk_io_t)(u64 blk, void *page, bool write);
bool swap_disk_attach(swap_disk_io_t io, u64 nblocks);
bool swap_disk_ready(void);                 /* há disco ligado, sem falha, com bloco livre */
void swap_set_frame_free(void (*fn)(u64 phys));   /* solta o frame de um slot FRAME que morreu antes da gravação */
u64  swap_store_disk(u64 phys, u64 pte);    /* fase 1, sem E/S: PTE de swap com o frame preso no slot; 0 = não */
u64  swap_disk_finish(u64 spte);            /* fase 2, grava: frame para soltar, ou 0 (fica com o slot) */
