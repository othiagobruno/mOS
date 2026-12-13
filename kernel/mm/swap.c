/* mOS — swap comprimido das páginas anônimas privadas.
 *
 * A página que sai (vm_pageout em proc/process.c) é comprimida (mm/vmcomp.c) e guardada na zona, que
 * cresce página a página do PMM até 1/4 da RAM. Página toda zero ocupa só o slot. Página que não
 * comprime abaixo de VMC_MAX (ou que não cabe mais na zona) vai para o segundo nível, um arquivo de swap em disco
 * (mm/swapfile.c, cifrado), quando há um; sem ele, fica na RAM.
 *
 * PTE com P = 0 e o bit 52 ligado é de swap (vmcomp.h): não é demand-zero (entrada 0) nem MAP_SHARED
 * (esse continua no cache do lazy.c). Slot nos bits 12..35; RW, JWP e NX da PTE de origem voltam com a
 * página. COW: só sai página com um dono. O fork copia a PTE de swap e soma uma referência no slot; cada
 * lado que falta recebe uma cópia privada, e o slot só se reaproveita quando a conta chega a zero.
 *
 * Uma trava de giro protege slots, zona e o buffer de compressão: pode ser chamado de qualquer núcleo.
 *
 * Segundo nível (disco): o slot guarda o número do bloco do arquivo de swap. A saída tem duas fases, porque o lote do
 * vm_pageout troca as PTEs com as interrupções desligadas e a gravação não pode acontecer ali:
 *   1. swap_store_disk (dentro do lote): reserva slot e bloco; o slot fica no estado FRAME, segurando o frame físico
 *      da página. A PTE já é de swap: uma falta nesse meio tempo copia do frame (swap_load), sem perder dado.
 *   2. swap_disk_finish (depois do lote): grava o bloco sem a trava. Deu certo: o slot passa a DISK e o frame é
 *      devolvido a quem chamou. Falhou: o disco sai de uso e o slot continua FRAME (a página fica na RAM, como antes).
 * Durante a gravação o slot está marcado (IO): se o último dono soltar nesse meio tempo, quem libera é o finish.
 * O bloco só volta à lista livre quando o slot é solto, isto é, depois de a página ter saído de todas as PTEs.
 */
#ifdef MOS_HOST_TEST
#include "host_shim.h"
#include "vmcomp.h"
typedef struct { volatile u32 v; } spinlock_t;
static inline u64 spin_lock_irqsave(spinlock_t *l) { (void)l; return 0; }
static inline void spin_unlock_irqrestore(spinlock_t *l, u64 f) { (void)l; (void)f; }
u64 pmm_total_pages(void);
u64 pmm_free_pages(void);
#else
#include "kernel.h"
#include "vmcomp.h"
#endif

typedef struct { void *obj; u16 len; u16 ref; u32 next; } slot_t;
#define CHUNK_SLOTS 4096u
#define NCHUNK      ((1u << SWAP_SLOTBITS) / CHUNK_SLOTS)
#define NO_SLOT     0xFFFFFFFFu
/* len acima de VMC_MAX: o slot não é do compressor. obj = bloco do disco (DISK) ou frame físico (FRAME, FRAME_IO);
 * em FRAME e FRAME_IO, next guarda o bloco reservado. */
#define LEN_DISK     0xFFFEu
#define LEN_FRAME    0xFFFDu
#define LEN_FRAME_IO 0xFFFCu

static slot_t *chunk[NCHUNK];
static u32 nchunks, free_head = NO_SLOT;
static u64 used_slots, zero_slots, stored, nout, nin, rejected;
static u64 floor_pages;
static int swapping, ready;
static spinlock_t swap_lock;
static u8 cbuf[VMC_MAX];

/* segundo nível: blocos de 4 KiB do arquivo de swap, bitmap de livres */
static swap_disk_io_t disk_io;
static void (*frame_free)(u64 phys);
static u64 *dmap, dblocks, dused, dhint, dout, din, derr, frames_held;
static int dfailed;

static u64 dblk_alloc(void) {
    if (!disk_io || dfailed || dused >= dblocks) return ~0ULL;
    u64 words = (dblocks + 63) / 64;
    for (u64 k = 0; k < words; k++) {
        u64 w = (dhint + k) % words;
        if (dmap[w] == ~0ULL) continue;
        for (u32 b = 0; b < 64; b++) {
            u64 i = w * 64 + b;
            if (i >= dblocks) break;
            if (!(dmap[w] & (1ULL << b))) { dmap[w] |= 1ULL << b; dused++; dhint = w; return i; }
        }
    }
    return ~0ULL;
}
static void dblk_free(u64 i) {
    if (i >= dblocks || !(dmap[i / 64] & (1ULL << (i % 64)))) return;
    dmap[i / 64] &= ~(1ULL << (i % 64));
    dused--;
}

static inline slot_t *slot_at(u32 s) { return &chunk[s / CHUNK_SLOTS][s % CHUNK_SLOTS]; }
static inline u32 slot_of(u64 pte) { return (u32)((pte >> 12) & ((1u << SWAP_SLOTBITS) - 1)); }

bool swap_is(u64 pte) { return !(pte & 1) && (pte & SWAP_MARK); }

void swap_init(void) {
    u64 tot = pmm_total_pages();
    floor_pages = tot / 16;
    if (floor_pages < 256) floor_pages = 256;
    vmc_zone_limit(tot / 4);
    ready = 1;
    kprintf("swap: compressor na RAM, zona até %llu MiB, pressão abaixo de %llu páginas livres\n",
            (unsigned long long)(tot / 4 / 256), (unsigned long long)floor_pages);
}

static bool grow_slots(void) {
    if (nchunks >= NCHUNK) return false;
    slot_t *c = kcalloc(CHUNK_SLOTS, sizeof *c);
    if (!c) return false;
    u32 base = nchunks * CHUNK_SLOTS;
    for (u32 i = 0; i < CHUNK_SLOTS; i++) c[i].next = i + 1 < CHUNK_SLOTS ? base + i + 1 : free_head;
    chunk[nchunks++] = c;
    free_head = base;
    return true;
}

static bool valid(u32 s) { return s / CHUNK_SLOTS < nchunks && slot_at(s)->ref; }

static void slot_free(u32 s) {
    slot_t *sl = slot_at(s);
    if (sl->len == LEN_FRAME_IO) return;          /* gravando: o swap_disk_finish libera quando a gravação acabar */
    if (sl->len == LEN_DISK) dblk_free((u64)sl->obj);
    else if (sl->len == LEN_FRAME) {
        if (sl->next != NO_SLOT) dblk_free(sl->next);
        if (frame_free) frame_free((u64)sl->obj);
        frames_held--;
    }
    else if (sl->obj) { vmc_zfree(sl->obj); stored--; }
    else zero_slots--;
    sl->obj = NULL;
    sl->len = 0;
    sl->ref = 0;
    sl->next = free_head;
    free_head = s;
    used_slots--;
}

void swap_hold(u64 pte) {
    u32 s = slot_of(pte);
    u64 f = spin_lock_irqsave(&swap_lock);
    if (valid(s) && slot_at(s)->ref != 0xFFFF) slot_at(s)->ref++;   /* 0xFFFF: saturado, fica para sempre */
    spin_unlock_irqrestore(&swap_lock, f);
}

void swap_release(u64 pte) {
    u32 s = slot_of(pte);
    u64 f = spin_lock_irqsave(&swap_lock);
    if (valid(s)) {
        slot_t *sl = slot_at(s);
        if (sl->ref != 0xFFFF && --sl->ref == 0) slot_free(s);
    }
    spin_unlock_irqrestore(&swap_lock, f);
}

static bool page_zero(const u64 *p) {
    for (u32 i = 0; i < 512; i++) if (p[i]) return false;
    return true;
}

/* Guarda a página e devolve a PTE de swap (com os bits SWAP_KEEP de `pte`). Quem chama libera o frame.
 * 0 = não comprime o bastante, zona cheia ou sem slot. */
u64 swap_store(u64 phys, u64 pte) {
    if (!ready) return 0;
    u64 f = spin_lock_irqsave(&swap_lock);
    if (free_head == NO_SLOT && !grow_slots()) { spin_unlock_irqrestore(&swap_lock, f); return 0; }
    void *obj = NULL;
    u32 len = 0;
    if (!page_zero((const u64 *)phys)) {
        len = vmc_compress((const void *)phys, cbuf, sizeof cbuf);
        if (!len || !(obj = vmc_zalloc(len))) { rejected++; spin_unlock_irqrestore(&swap_lock, f); return 0; }
        memcpy(obj, cbuf, len);
    }
    u32 s = free_head;
    slot_t *sl = slot_at(s);
    free_head = sl->next;
    sl->obj = obj;
    sl->len = (u16)len;
    sl->ref = 1;
    sl->next = NO_SLOT;
    used_slots++;
    if (obj) stored++;
    else zero_slots++;
    nout++;
    spin_unlock_irqrestore(&swap_lock, f);
    return SWAP_MARK | ((u64)s << 12) | (pte & SWAP_KEEP);
}

/* Traz o slot de volta para `page` (já alocada) e solta uma referência. false = slot inválido ou dado
 * corrompido: quem chama não pode mapear a página. Slot em disco: lê sem a trava (a referência de quem chama
 * segura o slot e o bloco enquanto isso). */
bool swap_load(u64 pte, u64 page) {
    u32 s = slot_of(pte);
    bool ok = false, disk = false;
    u64 f = spin_lock_irqsave(&swap_lock);
    if (valid(s)) {
        slot_t *sl = slot_at(s);
        if (sl->len == LEN_DISK) {
            u64 blk = (u64)sl->obj;
            disk = true;
            spin_unlock_irqrestore(&swap_lock, f);
            ok = disk_io && disk_io(blk, (void *)page, false);
            f = spin_lock_irqsave(&swap_lock);
            if (ok) din++;
            else derr++;
        } else if (sl->len == LEN_FRAME || sl->len == LEN_FRAME_IO) {
            memcpy((void *)page, sl->obj, 4096);
            ok = true;
        } else if (!sl->obj) { memset((void *)page, 0, 4096); ok = true; }
        else ok = vmc_decompress(sl->obj, sl->len, (void *)page);
        if (ok) {
            nin++;
            if (sl->ref != 0xFFFF && --sl->ref == 0) slot_free(s);
        }
    }
    spin_unlock_irqrestore(&swap_lock, f);
    if (!ok) kprintf("swap: slot %u inválido ou corrompido na volta%s\n", s, disk ? " (disco)" : "");
    return ok;
}

/* ---- segundo nível em disco */
void swap_set_frame_free(void (*fn)(u64 phys)) { frame_free = fn; }

bool swap_disk_attach(swap_disk_io_t io, u64 nblocks) {
    if (!io || !nblocks || disk_io) return false;
    u64 *m = kcalloc((usize)((nblocks + 63) / 64), sizeof *m);
    if (!m) return false;
    u64 f = spin_lock_irqsave(&swap_lock);
    dmap = m;
    dblocks = nblocks;
    dused = dhint = 0;
    dfailed = 0;
    disk_io = io;
    spin_unlock_irqrestore(&swap_lock, f);
    return true;
}

bool swap_disk_ready(void) { return disk_io && !dfailed && dused < dblocks; }

/* fase 1 (no lote, sem E/S): slot FRAME com o frame e um bloco reservado. 0 = sem disco, sem bloco ou sem slot. */
u64 swap_store_disk(u64 phys, u64 pte) {
    if (!ready || !disk_io || dfailed) return 0;
    u64 f = spin_lock_irqsave(&swap_lock);
    if (free_head == NO_SLOT && !grow_slots()) { spin_unlock_irqrestore(&swap_lock, f); return 0; }
    u64 blk = dblk_alloc();
    if (blk == ~0ULL) { spin_unlock_irqrestore(&swap_lock, f); return 0; }
    u32 s = free_head;
    slot_t *sl = slot_at(s);
    free_head = sl->next;
    sl->obj = (void *)phys;
    sl->len = LEN_FRAME;
    sl->ref = 1;
    sl->next = (u32)blk;
    used_slots++;
    frames_held++;
    nout++;
    spin_unlock_irqrestore(&swap_lock, f);
    return SWAP_MARK | ((u64)s << 12) | (pte & SWAP_KEEP);
}

/* fase 2 (fora do lote, pode esperar o disco): grava o bloco. Devolve o frame que quem chama solta, ou 0 se o slot
 * continua com ele (gravação falhou, ou o slot nem é mais FRAME). */
u64 swap_disk_finish(u64 spte) {
    u32 s = slot_of(spte);
    u64 f = spin_lock_irqsave(&swap_lock);
    if (s / CHUNK_SLOTS >= nchunks || slot_at(s)->len != LEN_FRAME || slot_at(s)->next == NO_SLOT || !slot_at(s)->ref) {
        spin_unlock_irqrestore(&swap_lock, f);
        return 0;
    }
    slot_t *sl = slot_at(s);
    u64 phys = (u64)sl->obj, blk = sl->next;
    sl->len = LEN_FRAME_IO;
    spin_unlock_irqrestore(&swap_lock, f);
    bool ok = !dfailed && disk_io(blk, (void *)phys, true);
    f = spin_lock_irqsave(&swap_lock);
    u64 give = 0;
    if (!sl->ref) {                        /* o último dono soltou durante a gravação */
        sl->len = LEN_FRAME;
        slot_free(s);                      /* solta bloco, frame (frame_free) e slot */
    } else if (ok) {
        sl->obj = (void *)blk;
        sl->len = LEN_DISK;
        sl->next = NO_SLOT;
        frames_held--;
        dout++;
        give = phys;
    } else {                               /* o disco sai de uso; a página fica no frame */
        sl->len = LEN_FRAME;
        dblk_free(blk);
        sl->next = NO_SLOT;
        derr++;
        if (!dfailed) { dfailed = 1; kprintf("swap: falha ao gravar no arquivo de swap: segundo nível desligado\n"); }
    }
    spin_unlock_irqrestore(&swap_lock, f);
    return give;
}

void swap_stats(swap_stats_t *st) {
    u64 f = spin_lock_irqsave(&swap_lock);
    st->slots_used = used_slots;
    st->zero_pages = zero_slots;
    st->stored_pages = stored;
    st->zone_pages = vmc_zone_pages();
    st->zone_bytes = vmc_zone_bytes();
    st->nout = nout;
    st->nin = nin;
    st->rejected = rejected;
    st->disk_blocks = dblocks;
    st->disk_used = dused;
    st->disk_out = dout;
    st->disk_in = din;
    st->disk_errors = derr;
    st->frames_held = frames_held;
    spin_unlock_irqrestore(&swap_lock, f);
}

u64 swap_floor(void) { return floor_pages; }
int swap_busy(void) { return swapping; }
void swap_set_busy(int v) { swapping = v; }
