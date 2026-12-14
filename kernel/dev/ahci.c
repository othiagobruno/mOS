/*
 * mOS — driver AHCI (SATA): IDENTIFY, NCQ com 32 tags (READ/WRITE FPDMA QUEUED) quando o disco
 * anuncia NCQ, senão READ/WRITE DMA EXT. FLUSH CACHE EXT. Cada disco vira um blkdev_t.
 *
 * Sequência de inicialização e recuperação de porta adaptadas do RavynAHCIPort do ravynOS
 * (Kernel/Extensions/RavynAHCIPort, Copyright (C) 2026 Zoe Knox, licença MIT):
 *   Permission is hereby granted, free of charge, to any person obtaining a copy of this software
 *   and associated documentation files (the "Software"), to deal in the Software without restriction,
 *   including without limitation the rights to use, copy, modify, merge, publish, distribute,
 *   sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions: The above copyright notice and this
 *   permission notice shall be included in all copies or substantial portions of the Software.
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND.
 */
#include "storage.h"
#include "ahci_ncq.h"
#include "nvme_xfer.h"
#include "pm.h"

/* ---- registradores do HBA */
#define HBA_CAP   0x00
#define HBA_GHC   0x04
#define HBA_IS    0x08
#define HBA_PI    0x0C
#define HBA_VS    0x10
#define HBA_CAP2  0x24
#define HBA_BOHC  0x28
#define CAP_S64A  (1u << 31)
#define CAP_SSS   (1u << 27)
#define GHC_AE    (1u << 31)
#define GHC_IE    (1u << 1)
#define CAP2_BOH  (1u << 0)
#define BOHC_BOS  (1u << 0)
#define BOHC_OOS  (1u << 1)
#define BOHC_BB   (1u << 4)

/* ---- registradores de porta (0x100 + 0x80 * n) */
#define P_CLB   0x00
#define P_CLBU  0x04
#define P_FB    0x08
#define P_FBU   0x0C
#define P_IS    0x10
#define P_IE    0x14
#define P_CMD   0x18
#define P_TFD   0x20
#define P_SIG   0x24
#define P_SSTS  0x28
#define P_SCTL  0x2C
#define P_SERR  0x30
#define P_SACT  0x34
#define P_CI    0x38
#define CMD_ST  (1u << 0)
#define CMD_SUD (1u << 1)
#define CMD_POD (1u << 2)
#define CMD_FRE (1u << 4)
#define CMD_FR  (1u << 14)
#define CMD_CR  (1u << 15)
#define CMD_CPD (1u << 20)
#define IS_TFES (1u << 30)
#define TFD_ERR 0x01
#define TFD_DRQ 0x08
#define TFD_BSY 0x80
#define SIG_SATA 0x00000101u

/* ---- comandos ATA */
#define ATA_IDENTIFY      0xEC
#define ATA_READ_DMA_EXT  0x25
#define ATA_WRITE_DMA_EXT 0x35
#define ATA_FLUSH_EXT     0xEA
#define ATA_DSM           0x06   /* DATA SET MANAGEMENT; feature 1 = TRIM */
#define ATA_STANDBY_IMM   0xE0

#define CMD_TIMEOUT_MS 5000
#define BOUNCE_BYTES   (128u << 10)

/* CLB + FIS na primeira página; 32 tabelas de comando de 256 bytes a partir de 0x1000 */
#define OFF_CLB 0x000
#define OFF_FIS 0x400
#define OFF_CT  0x1000
#define CT_STRIDE 0x100
#define CTL_BYTES 16384

typedef struct {
    u8  flags, flags2;  /* CFL (dwords do CFIS) | W=bit6 */
    u16 prdtl;
    volatile u32 prdbc;
    u32 ctba, ctbau;
    u32 rsv[4];
} cmd_hdr_t;

typedef struct { u32 dba, dbau, rsv, dbc; } prd_t;

static pci_dev_t *hba_pci;                  /* controlador AHCI (identidade física dos discos) */

typedef struct {
    int  port;
    u8  *ctl;  u64 ctl_phys;     /* página de controle */
    u8  *buf;  u64 buf_phys;     /* bounce de DMA */
    u64  sectors;
    u32  ss;                     /* bytes por setor lógico */
    bool lba48;
    bool ncq;
    bool trim, trim_zero;        /* IDENTIFY 169 bit 0; 69 bit 5 = lê zero depois do TRIM */
    u16 dsm_blocks;              /* IDENTIFY 105: blocos de 512 bytes de faixas por comando */
    u8  feat;                    /* campo FEATURES do próximo comando não-NCQ */
    u64 trimmed;                 /* setores descartados desde o boot */
    int intr;                    /* 1 = conclusão pelo MSI; 0 = lê CI */
    volatile u32 irq;
    volatile u32 tfes;
    ahci_tags_t tags;
    ahci_batch_t batch;
    char model[41], serial[21], fw[9];
    char desc[96];
    blkdev_t dev;
} ahci_disk_t;

static volatile u8 *abar;
static u32 hba_cap;
static ahci_disk_t *disks[8];
static int ndisks;
static char status[96] = "Nenhum controlador AHCI";

static inline u32 hr(u32 off) { return mmio_r32(abar, off); }
static inline void hw(u32 off, u32 v) { mmio_w32(abar, off, v); }
static inline u32 pr(int p, u32 off) { return mmio_r32(abar, 0x100 + 0x80 * p + off); }
static inline void pw(int p, u32 off, u32 v) { mmio_w32(abar, 0x100 + 0x80 * p + off, v); }

static bool wait_clear(int p, u32 reg, u32 mask, u32 ms) {
    u64 end = timer_ticks() + ms;
    while (pr(p, reg) & mask)
        if (timer_ticks() > end) return false;
        else __asm__ volatile("pause");
    return true;
}

static bool stop_engine(int p) {
    pw(p, P_CMD, pr(p, P_CMD) & ~CMD_ST);
    if (!wait_clear(p, P_CMD, CMD_CR, 500)) return false;
    pw(p, P_CMD, pr(p, P_CMD) & ~CMD_FRE);
    return wait_clear(p, P_CMD, CMD_FR, 500);
}

static void start_engine(int p) {
    wait_clear(p, P_CMD, CMD_CR, 500);
    pw(p, P_CMD, pr(p, P_CMD) | CMD_FRE);
    pw(p, P_CMD, pr(p, P_CMD) | CMD_ST);
}

/* COMRESET: DET=1 por >1 ms, depois DET=0 e espera o link voltar */
static bool reset_port(int p) {
    u32 sctl = pr(p, P_SCTL) & ~0xFu;
    pw(p, P_SCTL, sctl | 1);
    sleep_ms(5);
    pw(p, P_SCTL, sctl);
    u64 end = timer_ticks() + 1000;
    while ((pr(p, P_SSTS) & 0xF) != 3)
        if (timer_ticks() > end) return false;
    pw(p, P_SERR, 0xFFFFFFFFu);
    return true;
}

/* um comando travado deixa o slot 0 ocupado para sempre: reinicia a porta */
static void recover_port(int p) {
    stop_engine(p);
    if (!reset_port(p)) kprintf("ahci: porta %d não voltou após reset\n", p);
    pw(p, P_SERR, 0xFFFFFFFFu);
    pw(p, P_IS, 0xFFFFFFFFu);
    start_engine(p);
}

/* Comando no slot `tag` (0..31). NCQ usa FPDMA e o bit em SACT+CI; o resto usa DMA EXT só no slot ocupado. */
static bool issue_at(ahci_disk_t *d, u8 cmd, u64 lba, u16 count, u64 phys, u32 bytes, bool write, int tag, bool ncq) {
    int p = d->port;
    u32 bit = 1u << tag;
    if (tag < 0 || tag > 31) return false;
    if (!ncq && !wait_clear(p, P_TFD, TFD_BSY | TFD_DRQ, 1000)) { recover_port(p); return false; }
    if (pr(p, P_CI) & bit) { recover_port(p); return false; }

    cmd_hdr_t *h = (cmd_hdr_t *)(d->ctl + OFF_CLB) + tag;
    u8 *ct = d->ctl + OFF_CT + tag * CT_STRIDE;
    u64 ct_phys = d->ctl_phys + OFF_CT + (u64)tag * CT_STRIDE;
    memset(h, 0, sizeof(*h));
    memset(ct, 0, CT_STRIDE);
    h->flags = 5 | (write ? 0x40 : 0);
    h->prdtl = bytes ? 1 : 0;
    h->ctba = (u32)ct_phys;
    h->ctbau = (u32)(ct_phys >> 32);
    if (bytes) {
        prd_t *prd = (prd_t *)(ct + 0x80);
        prd->dba = (u32)phys;
        prd->dbau = (u32)(phys >> 32);
        prd->dbc = (bytes - 1) | 0x80000000u;
    }
    if (ncq) ahci_fpdma_fis(ct, write, lba, count, (u8)tag);
    else {
        u8 *f = ct;
        f[0] = 0x27;
        f[1] = 0x80;
        f[2] = cmd;
        f[7] = 0x40;
        f[4] = (u8)lba;        f[5] = (u8)(lba >> 8);  f[6] = (u8)(lba >> 16);
        f[8] = (u8)(lba >> 24); f[9] = (u8)(lba >> 32); f[10] = (u8)(lba >> 40);
        f[12] = (u8)count;     f[13] = (u8)(count >> 8);
        f[3] = d->feat;        f[11] = 0;
    }

    pw(p, P_IS, 0xFFFFFFFFu);
    pw(p, P_SERR, 0xFFFFFFFFu);
    __asm__ volatile("mfence" ::: "memory");
    if (ncq) pw(p, P_SACT, bit);
    pw(p, P_CI, bit);

    u64 end = timer_ticks() + CMD_TIMEOUT_MS;
    for (;;) {
        u32 is = pr(p, P_IS);
        if (is & IS_TFES) {
            kprintf("ahci: comando %02x falhou (porta %d, tag %d, lba %llu, TFD %08x)\n", cmd, p, tag, lba, pr(p, P_TFD));
            recover_port(p);
            return false;
        }
        if (!(pr(p, P_CI) & bit)) break;
        if (timer_ticks() > end) {
            kprintf("ahci: comando %02x expirou (porta %d, tag %d, lba %llu)\n", cmd, p, tag, lba);
            recover_port(p);
            return false;
        }
        __asm__ volatile("pause");
    }
    __asm__ volatile("mfence" ::: "memory");
    return !(pr(p, P_TFD) & TFD_ERR);
}

static bool issue(ahci_disk_t *d, u8 cmd, u64 lba, u16 count, u32 bytes, bool write) {
    return issue_at(d, cmd, lba, count, d->buf_phys, bytes, write, 0, false);
}

/* Uma trava entre núcleos para a janela de comandos (ahci_batch_*): a interrupção (num núcleo) e o wait_batch (no outro)
 * colhiam e mexiam no mesmo estado só com o irq do núcleo local de proteção. Mesmo caso do nvme.c (27a8be59). */
static spinlock_t io_lock;

static int batch_post(ahci_disk_t *d, int tag) {
    u64 f = spin_lock_irqsave(&io_lock);
    int r = ahci_batch_post(&d->batch, tag);
    spin_unlock_irqrestore(&io_lock, f);
    return r;
}

static void batch_release(ahci_disk_t *d, int tag) {
    u64 f = spin_lock_irqsave(&io_lock);
    ahci_batch_release(&d->batch, tag);
    spin_unlock_irqrestore(&io_lock, f);
}

/* Monta o slot e publica o bit. Não espera. NCQ pode acumular vários antes da campainha. */
static bool stage_at(ahci_disk_t *d, u8 cmd, u64 lba, u16 count, u64 phys, u32 bytes, bool write, int tag, bool ncq) {
    int p = d->port;
    u32 bit = 1u << tag;
    if (tag < 0 || tag > 31) return false;
    if (!ncq && !wait_clear(p, P_TFD, TFD_BSY | TFD_DRQ, 1000)) { recover_port(p); return false; }
    /* NCQ: o tag só está livre quando os dois bits caíram (PxCI cai na aceitação, PxSACT na conclusão, ver ahci_reap) */
    if ((pr(p, P_CI) | (ncq ? pr(p, P_SACT) : 0)) & bit) return false;
    cmd_hdr_t *h = (cmd_hdr_t *)(d->ctl + OFF_CLB) + tag;
    u8 *ct = d->ctl + OFF_CT + tag * CT_STRIDE;
    u64 ct_phys = d->ctl_phys + OFF_CT + (u64)tag * CT_STRIDE;
    memset(h, 0, sizeof(*h));
    memset(ct, 0, CT_STRIDE);
    h->flags = 5 | (write ? 0x40 : 0);
    h->prdtl = bytes ? 1 : 0;
    h->ctba = (u32)ct_phys;
    h->ctbau = (u32)(ct_phys >> 32);
    if (bytes) {
        prd_t *prd = (prd_t *)(ct + 0x80);
        prd->dba = (u32)phys;
        prd->dbau = (u32)(phys >> 32);
        prd->dbc = (bytes - 1) | 0x80000000u;
    }
    if (ncq) ahci_fpdma_fis(ct, write, lba, count, (u8)tag);
    else {
        u8 *f = ct;
        f[0] = 0x27; f[1] = 0x80; f[2] = cmd; f[7] = 0x40;
        f[4] = (u8)lba; f[5] = (u8)(lba >> 8); f[6] = (u8)(lba >> 16);
        f[8] = (u8)(lba >> 24); f[9] = (u8)(lba >> 32); f[10] = (u8)(lba >> 40);
        f[12] = (u8)count; f[13] = (u8)(count >> 8);
    }
    if (batch_post(d, tag)) return false;
    __asm__ volatile("mfence" ::: "memory");
    if (ncq) pw(p, P_SACT, bit);
    pw(p, P_CI, bit);
    return true;
}

static void ahci_reap(ahci_disk_t *d) {
    int p = d->port;
    u32 is = pr(p, P_IS);
    if (is) pw(p, P_IS, is);
    if (is & IS_TFES) d->tfes = 1;
    /* NCQ: o bit de PxCI cai quando o disco ACEITA o comando; os dados só estão no buffer quando o bit de PxSACT
     * cai (Set Device Bits). Olhar só PxCI dava a leitura por pronta antes do DMA: vinha o conteúdo anterior do
     * buffer (o FAT do persist lia lixo e o boot chegava a cair). Ativo = PxCI | PxSACT. */
    u64 f = spin_lock_irqsave(&io_lock);
    u32 live = pr(p, P_CI);
    if (d->ncq) live |= pr(p, P_SACT);
    ahci_batch_irq(&d->batch, live);
    spin_unlock_irqrestore(&io_lock, f);
}

static void ahci_on_irq(void) {
    if (!abar) return;
    u32 is = hr(HBA_IS);
    if (is) hw(HBA_IS, is);
    for (int i = 0; i < ndisks; i++) {
        ahci_disk_t *d = disks[i];
        if (!d || !(is & (1u << d->port))) continue;
        d->irq = 1;
        ahci_reap(d);
    }
}

static bool wait_batch(ahci_disk_t *d, u32 mask) {
    int p = d->port;
    u64 end = timer_ticks() + CMD_TIMEOUT_MS;
    for (;;) {
        ahci_reap(d);
        if (d->tfes) {
            kprintf("ahci: NCQ falhou (porta %d, TFD %08x)\n", p, pr(p, P_TFD));
            d->tfes = 0;
            recover_port(p);
            return false;
        }
        if ((ahci_batch_pending(&d->batch) & mask) == 0)
            return !(pr(p, P_TFD) & TFD_ERR);
        if (timer_ticks() > end) {
            kprintf("ahci: NCQ expirou (porta %d)\n", p);
            recover_port(p);
            return false;
        }
        /* espera lendo o PxCI/PxSACT (ahci_reap acima, com a trava): sem sti nem hlt. Com sti + hlt, o timer pegava quem
         * chamou num hlt e o escalonador cedia o núcleo a outra thread, que entrava no FAT e no page cache no meio desta
         * leitura (o mesmo bug do nvme.c, 27a8be59). */
        d->irq = 0;
        __asm__ volatile("pause");
    }
}

/* ---- E/S por setores */
#define DIRECT_MAX (4u << 20)                        /* teto de um PRD; LBA48 conta até 65536 setores */

static bool rw_sectors(ahci_disk_t *d, u64 lba, u64 n, u8 *data, bool write) {
    /* contenção de escrita: único ponto onde este driver emite ATA WRITE (storage.c) */
    if (write && !storage_write_ok(&d->dev, lba * d->ss, n * d->ss)) return false;
    /* DMA direto no buffer de quem chamou (identidade = físico): sem bounce e sem memcpy, comandos de
     * até 4 MiB. Exige endereço par e, sem S64A, abaixo de 4 GiB. */
    u64 total = n * d->ss;
    if (d->lba48 && total >= 8192 && !((u64)data & 1) && pmm_is_ram((u64)data, total) &&
        ((hba_cap & CAP_S64A) || (u64)data + total <= (1ull << 32))) {
        u32 maxd = MIN(DIRECT_MAX / d->ss, 65536u);
        while (n) {
            int tags[AHCI_NCQ_TAGS];
            u32 cs[AHCI_NCQ_TAGS];
            int m = 0;
            u32 mask = 0;
            u64 lb = lba;
            u8 *p = data;
            u64 left = n;
            int win = d->ncq ? d->tags.ntags : 1;
            while (left && m < win) {
                u32 c = (u32)MIN(left, (u64)maxd);
                int tag = 0;
                if (d->ncq) {
                    tag = ahci_tag_get(&d->tags);
                    if (tag < 0) break;
                }
                u16 cnt = (u16)(c == 65536 ? 0 : c);
                u8 cmd = d->ncq ? (write ? ATA_WRITE_FPDMA : ATA_READ_FPDMA)
                                : (write ? ATA_WRITE_DMA_EXT : ATA_READ_DMA_EXT);
                if (!stage_at(d, cmd, lb, cnt, (u64)p, c * d->ss, write, tag, d->ncq)) {
                    if (d->ncq) ahci_tag_put(&d->tags, tag);
                    break;
                }
                tags[m] = tag;
                cs[m] = c;
                mask |= 1u << tag;
                m++;
                lb += c;
                left -= c;
                p += c * d->ss;
                if (!d->ncq) break;
            }
            if (!m) return false;
            if (!wait_batch(d, mask)) {
                for (int i = 0; i < m; i++) {
                    if (d->ncq) ahci_tag_put(&d->tags, tags[i]);
                    batch_release(d, tags[i]);
                }
                return false;
            }
            for (int i = 0; i < m; i++) {
                if (d->ncq) ahci_tag_put(&d->tags, tags[i]);
                batch_release(d, tags[i]);
            }
            u64 step = 0;
            for (int i = 0; i < m; i++) step += cs[i];
            lba += step;
            n -= step;
            data += step * d->ss;
        }
        return true;
    }
    int win = d->ncq ? d->tags.ntags : 1;
    if (win < 1) win = 1;
    u32 slice = BOUNCE_BYTES / (u32)win;
    slice = (slice / d->ss) * d->ss;
    if (!slice) return false;
    while (n) {
        int tags[AHCI_NCQ_TAGS];
        u32 cs[AHCI_NCQ_TAGS];
        u8 *src[AHCI_NCQ_TAGS];
        int m = 0;
        u32 mask = 0;
        u64 lb = lba;
        u8 *p = data;
        u64 left = n;
        while (left && m < win) {
            u32 c = (u32)MIN(left, (u64)(slice / d->ss));
            int tag = 0;
            if (d->ncq) {
                tag = ahci_tag_get(&d->tags);
                if (tag < 0) break;
            }
            u32 bytes = c * d->ss;
            u8 *bounce = d->buf + (u64)m * (BOUNCE_BYTES / (u32)win);
            if (write) memcpy(bounce, p, bytes);
            u16 cnt = (u16)c;
            u8 cmd = d->ncq ? (write ? ATA_WRITE_FPDMA : ATA_READ_FPDMA)
                            : (write ? ATA_WRITE_DMA_EXT : ATA_READ_DMA_EXT);
            u64 phys = d->buf_phys + (u64)m * (BOUNCE_BYTES / (u32)win);
            if (!stage_at(d, cmd, lb, cnt, phys, bytes, write, tag, d->ncq)) {
                if (d->ncq) ahci_tag_put(&d->tags, tag);
                break;
            }
            tags[m] = tag;
            cs[m] = c;
            src[m] = p;
            mask |= 1u << tag;
            m++;
            lb += c;
            left -= c;
            p += bytes;
            if (!d->ncq) break;
        }
        if (!m) return false;
        if (!wait_batch(d, mask)) {
            for (int i = 0; i < m; i++) {
                if (d->ncq) ahci_tag_put(&d->tags, tags[i]);
                batch_release(d, tags[i]);
            }
            return false;
        }
        if (!write) {
            for (int i = 0; i < m; i++)
                memcpy(src[i], d->buf + (u64)i * (BOUNCE_BYTES / (u32)win), cs[i] * d->ss);
        }
        for (int i = 0; i < m; i++) {
            if (d->ncq) ahci_tag_put(&d->tags, tags[i]);
            batch_release(d, tags[i]);
        }
        u64 step = 0;
        for (int i = 0; i < m; i++) step += cs[i];
        lba += step;
        n -= step;
        data += step * d->ss;
    }
    return true;
}

/* ---- interface blkdev (deslocamentos em bytes, qualquer alinhamento) */
static bool disk_read(blkdev_t *bd, u64 off, void *out, u64 len) {
    ahci_disk_t *d = bd->ctx;
    u8 *o = out;
    u8 *tmp = NULL;
    while (len) {
        u64 lba = off / d->ss, in = off % d->ss;
        if (in || len < d->ss) {                 /* pedaço desalinhado: lê o setor inteiro */
            if (!tmp && !(tmp = kmalloc(d->ss))) return false;
            if (!rw_sectors(d, lba, 1, tmp, false)) { kfree(tmp); return false; }
            u64 k = MIN(len, d->ss - in);
            memcpy(o, tmp + in, k);
            o += k; off += k; len -= k;
        } else {
            u64 n = len / d->ss;
            if (!rw_sectors(d, lba, n, o, false)) { kfree(tmp); return false; }
            o += n * d->ss; off += n * d->ss; len -= n * d->ss;
        }
    }
    kfree(tmp);
    return true;
}

static bool disk_write(blkdev_t *bd, u64 off, const void *src, u64 len) {
    ahci_disk_t *d = bd->ctx;
    const u8 *s = src;
    u8 *tmp = NULL;
    while (len) {
        u64 lba = off / d->ss, in = off % d->ss;
        if (in || len < d->ss) {                 /* ler-modificar-gravar */
            if (!tmp && !(tmp = kmalloc(d->ss))) return false;
            if (!rw_sectors(d, lba, 1, tmp, false)) { kfree(tmp); return false; }
            u64 k = MIN(len, d->ss - in);
            memcpy(tmp + in, s, k);
            if (!rw_sectors(d, lba, 1, tmp, true)) { kfree(tmp); return false; }
            s += k; off += k; len -= k;
        } else {
            u64 n = len / d->ss;
            if (!rw_sectors(d, lba, n, (u8 *)s, true)) { kfree(tmp); return false; }
            s += n * d->ss; off += n * d->ss; len -= n * d->ss;
        }
    }
    kfree(tmp);
    return true;
}

/* TRIM: só setores inteiros dentro da faixa; até 64 faixas de 65535 setores por bloco de 512 bytes */
static bool disk_discard(blkdev_t *bd, u64 off, u64 len) {
    ahci_disk_t *d = bd->ctx;
    if (!d->trim) return false;
    u64 first = (off + d->ss - 1) / d->ss, end = (off + len) / d->ss;
    if (end > d->sectors) end = d->sectors;
    if (first >= end) return true;
    if (!storage_write_ok(&d->dev, first * d->ss, (end - first) * d->ss)) return false;
    u32 blocks = d->dsm_blocks > 8 ? 8 : d->dsm_blocks;   /* bounce de 128 KiB comporta bem mais; 8 blocos = 512 faixas */
    while (first < end) {
        u64 *e = (u64 *)d->buf;
        memset(d->buf, 0, blocks * 512);
        u32 k = ahci_dsm_pack(e, blocks * 64, &first, end);
        d->feat = 0x01;
        bool ok = issue_at(d, ATA_DSM, 0, (u16)blocks, d->buf_phys, blocks * 512, true, 0, false);
        d->feat = 0;
        if (!ok) { kprintf("ahci: TRIM falhou na porta %d\n", d->port); return false; }
        for (u32 i = 0; i < k; i++) d->trimmed += e[i] >> 48;
    }
    return true;
}

static bool disk_flush(blkdev_t *bd) {
    ahci_disk_t *d = bd->ctx;
    return issue(d, ATA_FLUSH_EXT, 0, 0, 0, false);
}

/* ---- IDENTIFY */
static void ata_string(char *dst, const u16 *w, int words) {
    int o = 0;
    for (int i = 0; i < words; i++) { dst[o++] = (char)(w[i] >> 8); dst[o++] = (char)w[i]; }
    while (o && dst[o - 1] == ' ') o--;
    dst[o] = 0;
    int s = 0;
    while (dst[s] == ' ') s++;
    if (s) memmove(dst, dst + s, o - s + 1);
}

static bool identify(ahci_disk_t *d) {
    if (!issue(d, ATA_IDENTIFY, 0, 0, 512, false)) return false;
    const u16 *id = (const u16 *)d->buf;
    ata_string(d->serial, id + 10, 10);
    ata_string(d->fw, id + 23, 4);
    ata_string(d->model, id + 27, 20);
    d->lba48 = id[83] & (1u << 10);
    d->sectors = d->lba48 ? (u64)id[100] | (u64)id[101] << 16 | (u64)id[102] << 32 | (u64)id[103] << 48
                          : (u64)id[60] | (u64)id[61] << 16;
    d->ss = 512;
    d->ncq = (id[76] & (1u << 8)) != 0;
    d->trim = (id[169] & 1) != 0;
    d->trim_zero = d->trim && (id[69] & (1u << 14)) && (id[69] & (1u << 5));
    d->dsm_blocks = id[105] ? id[105] : 1;
    int depth = d->ncq ? ((id[75] & 0x1F) + 1) : 1;
    if (depth > AHCI_NCQ_TAGS) depth = AHCI_NCQ_TAGS;
    ahci_tags_init(&d->tags, depth);
    ahci_batch_init(&d->batch, depth);
    if ((id[106] & 0xC000) == 0x4000 && (id[106] & (1u << 12))) {
        u32 words = (u32)id[117] | (u32)id[118] << 16;
        if (words >= 256 && words <= 8192) d->ss = words * 2;
    }
    return true;
}

static bool setup_port(int p, bool need_sig) {
    ahci_disk_t *d = kcalloc(1, sizeof(*d));
    if (!d) return false;
    d->port = p;
    d->ctl = dma_alloc(CTL_BYTES, &d->ctl_phys);
    d->buf = dma_alloc(BOUNCE_BYTES, &d->buf_phys);
    if (!d->ctl || !d->buf) goto fail;
    if (!(hba_cap & CAP_S64A) && ((d->ctl_phys | d->buf_phys) + BOUNCE_BYTES) >> 32) {
        kprintf("ahci: porta %d: HBA sem endereçamento de 64 bits e memória DMA acima de 4 GiB\n", p);
        goto fail;
    }
    /* liga o dispositivo (spin-up escalonado / alimentação de porta) */
    u32 cmd = pr(p, P_CMD);
    if (hba_cap & CAP_SSS) cmd |= CMD_SUD;
    if (cmd & CMD_CPD) cmd |= CMD_POD;
    pw(p, P_CMD, cmd);
    if (hba_cap & CAP_SSS) sleep_ms(10);

    if (!stop_engine(p)) { kprintf("ahci: porta %d: motor não parou\n", p); goto fail; }
    pw(p, P_CLB, (u32)(d->ctl_phys + OFF_CLB));
    pw(p, P_CLBU, (u32)((d->ctl_phys + OFF_CLB) >> 32));
    pw(p, P_FB, (u32)(d->ctl_phys + OFF_FIS));
    pw(p, P_FBU, (u32)((d->ctl_phys + OFF_FIS) >> 32));
    pw(p, P_IE, 0);
    pw(p, P_IS, 0xFFFFFFFFu);
    pw(p, P_SERR, 0xFFFFFFFFu);
    if (need_sig) {
        /* Porta com dispositivo presente mas assinatura ainda 0xFFFFFFFF: o firmware não a inicializou (disco de dados que o UEFI
         * não usou). Com o recebimento de FIS ligado, um COMRESET faz o dispositivo mandar o D2H com a assinatura. */
        start_engine(p);
        if (!reset_port(p)) { kprintf("ahci: porta %d: COMRESET falhou\n", p); goto fail; }
        u64 end = timer_ticks() + 3000;
        while (pr(p, P_SIG) == 0xFFFFFFFFu && timer_ticks() < end) sleep_ms(1);
        u32 sg = pr(p, P_SIG);
        if (sg != SIG_SATA) { kprintf("ahci: porta %d: assinatura %08x depois do COMRESET (não é disco), ignorada\n", p, sg); goto fail; }
        pw(p, P_IS, 0xFFFFFFFFu);
        pw(p, P_SERR, 0xFFFFFFFFu);
        if (!stop_engine(p)) { kprintf("ahci: porta %d: motor não parou\n", p); goto fail; }
    }
    if (!wait_clear(p, P_TFD, TFD_BSY | TFD_DRQ, 1000)) {
        if (!reset_port(p) || !wait_clear(p, P_TFD, TFD_BSY | TFD_DRQ, 2000)) {
            kprintf("ahci: porta %d: dispositivo ocupado (TFD %08x)\n", p, pr(p, P_TFD));
            goto fail;
        }
    }
    start_engine(p);
    if (!identify(d)) { kprintf("ahci: porta %d: IDENTIFY falhou\n", p); goto fail; }
    if (!d->lba48) { kprintf("ahci: porta %d: %s sem LBA48, ignorado\n", p, d->model); goto fail; }

    u64 bytes = d->sectors * d->ss;
    snprintf(d->desc, sizeof d->desc, "%s (%llu MB)", d->model[0] ? d->model : "Disco SATA", bytes >> 20);
    d->dev.size = bytes;
    d->dev.read = disk_read;
    d->dev.write = disk_write;
    d->dev.flush = disk_flush;
    if (d->trim) d->dev.discard = disk_discard;
    d->dev.ctx = d;
    disks[ndisks++] = d;
    kprintf("ahci: porta %d: %s, série %s, fw %s, %llu setores de %u bytes%s\n",
            p, d->model, d->serial, d->fw, d->sectors, d->ss, d->ncq ? ", NCQ" : "");
    if (d->trim) kprintf("ahci: porta %d: TRIM (até %u blocos de faixas%s)\n", p, d->dsm_blocks, d->trim_zero ? ", lê zero depois" : "");
    char name[16];
    snprintf(name, sizeof name, "sata%d", p);
    d->dev.lbs = d->ss;
    storage_register(&d->dev, name, d->desc);
    {
        diskphys_t ph;
        memset(&ph, 0, sizeof ph);
        ph.kind = PHYS_SATA;
        ph.sata_port = (u32)p;
        if (hba_pci) pci_chain(hba_pci, &ph);
        storage_set_phys(&d->dev, &ph);
    }
    return true;
fail:
    if (d->ctl) pmm_free(d->ctl_phys, CTL_BYTES / 4096);
    if (d->buf) pmm_free(d->buf_phys, BOUNCE_BYTES / 4096);
    kfree(d);
    return false;
}

/* firmware ainda pode ser dono do HBA (BIOS/OS handoff) */
static void take_ownership(void) {
    if (!(hr(HBA_CAP2) & CAP2_BOH)) return;
    hw(HBA_BOHC, hr(HBA_BOHC) | BOHC_OOS);
    u64 end = timer_ticks() + 50;
    while ((hr(HBA_BOHC) & BOHC_BOS) && timer_ticks() < end) __asm__ volatile("pause");
    if (hr(HBA_BOHC) & BOHC_BB) sleep_ms(2000);   /* firmware pediu mais tempo */
}

void ahci_pm_register(void);
void ahci_init(void) {
    for (int nth = 0;; nth++) {
        pci_dev_t *pd = pci_find_class(1, 6, nth);
        if (!pd) break;
        if (pd->progif != 1) continue;
        u64 base = pci_bar_addr(pd, 5);
        if (!base) { kprintf("ahci: %02x:%02x.%x sem ABAR\n", pd->bus, pd->dev, pd->fn); continue; }
        pci_enable_bus_master(pd);
        vmm_map_mmio(base, 0x2000);
        abar = (volatile u8 *)base;
        hba_pci = pd;
        take_ownership();
        hw(HBA_GHC, hr(HBA_GHC) | GHC_AE);
        hw(HBA_GHC, hr(HBA_GHC) & ~GHC_IE);       /* só polling por enquanto */
        hba_cap = hr(HBA_CAP);
        u32 pi = hr(HBA_PI), vs = hr(HBA_VS);
        kprintf("ahci: controlador %04x:%04x AHCI %u.%u, %u portas, ABAR 0x%llx\n", pd->vendor, pd->device,
                vs >> 16, (vs >> 8) & 0xFF, (hba_cap & 0x1F) + 1, base);
        for (int p = 0; p < 32 && ndisks < (int)ARRAY_LEN(disks); p++) {
            if (!(pi & (1u << p))) continue;
            u32 ssts = pr(p, P_SSTS), sig = pr(p, P_SIG);
            if ((ssts & 0xF) != 3) continue;      /* nada conectado */
            if (sig != SIG_SATA && sig != 0xFFFFFFFFu) { kprintf("ahci: porta %d: assinatura %08x (não é disco), ignorada\n", p, sig); continue; }
            setup_port(p, sig != SIG_SATA);
        }
        break; /* um controlador por enquanto (abar é global) */
    }
    if (abar) snprintf(status, sizeof status, ndisks == 1 ? "%d disco SATA" : "%d discos SATA", ndisks);
    ahci_pm_register();
}

static bool pci_cap(pci_dev_t *d, u8 want, u8 *at) {
    if (!d || !((pci_read(d, 0x04) >> 16) & (1u << 4))) return false;
    u8 off = (u8)(pci_read(d, 0x34) & 0xFC);
    for (int i = 0; i < 48 && off >= 0x40; i++) {
        u32 w = pci_read(d, off);
        u8 id = (u8)(w & 0xFF);
        u8 next = (u8)((w >> 8) & 0xFC);
        if (id == want) { *at = off; return true; }
        if (!next || next == off) return false;
        off = next;
    }
    return false;
}

/* MSI no LAPIC real. Sem ele o NCQ continua, e a conclusão lê o CI. */
static int arm_hba_msi(u32 addr, u32 addr_hi, u32 data) {
    if (!hba_pci) return 0;
    u8 off;
    if (!pci_cap(hba_pci, 0x05, &off)) return 0;
    u32 w = pci_read(hba_pci, off);
    u16 mc = (u16)(w >> 16);
    int is64 = (mc & (1u << 7)) != 0;
    pci_write(hba_pci, (u8)(off + 4), addr);
    if (is64) {
        pci_write(hba_pci, (u8)(off + 8), addr_hi);
        pci_write(hba_pci, (u8)(off + 12), data);
    } else pci_write(hba_pci, (u8)(off + 8), data);
    mc = (u16)((mc & ~(7u << 1)) | 1u);
    pci_write(hba_pci, off, (w & 0xFFFF) | ((u32)mc << 16));
    u32 cmd = pci_read(hba_pci, 0x04);
    pci_write(hba_pci, 0x04, cmd | (1u << 10));
    return 1;
}

void ahci_smp_ready(void) {
    if (!abar || !ndisks) return;
    u32 lo, hi, data;
    int msg = nvme_msi_compose(smp_lapic_base(), smp_apic_id(0), smp_x2apic(), 0xE0, &lo, &hi, &data);
    int msi = !msg && arm_hba_msi(lo, hi, data);
    if (msi) {
        hw(HBA_GHC, hr(HBA_GHC) | GHC_IE);
        for (int i = 0; i < ndisks; i++) {
            disks[i]->intr = 1;
            pw(disks[i]->port, P_IE, 0x4000000Fu); /* DHRS, PSS, DSS, SDBS e TFES */
        }
        msi_set_handler(ahci_on_irq);
        kprintf("ahci: MSI %08x:%08x, conclusão por interrupção\n", hi, lo);
    }
}

int ahci_disk_count(void) { return ndisks; }
const char *ahci_disk_desc(int i) { return i >= 0 && i < ndisks ? disks[i]->desc : ""; }
blkdev_t *ahci_disk(int i) { return i >= 0 && i < ndisks ? &disks[i]->dev : NULL; }
const char *ahci_status(void) { return status; }

/* ---- repouso (dev/pm.c): S3 desliga o SATA; s2idle só esvazia o cache */
static u32 pm_ghc;
static int ahci_pm_suspend(int state) {
    if (!abar) return 0;
    for (int i = 0; i < ndisks; i++) {
        ahci_disk_t *d = disks[i];
        if (!issue(d, ATA_FLUSH_EXT, 0, 0, 0, false)) kprintf("ahci: porta %d: FLUSH antes do repouso falhou\n", d->port);
        if (state == 3 && !issue(d, ATA_STANDBY_IMM, 0, 0, 0, false)) kprintf("ahci: porta %d: STANDBY falhou\n", d->port);
    }
    if (state == 3) { pm_ghc = hr(HBA_GHC); for (int i = 0; i < ndisks; i++) stop_engine(disks[i]->port); }
    return 0;
}
static void ahci_pm_resume(int state) {
    if (!abar || state != 3) return;
    take_ownership();
    hw(HBA_GHC, hr(HBA_GHC) | GHC_AE);
    for (int i = 0; i < ndisks; i++) {
        ahci_disk_t *d = disks[i];
        int p = d->port;
        u32 cmd = pr(p, P_CMD);
        if (hba_cap & CAP_SSS) cmd |= CMD_SUD;
        if (cmd & CMD_CPD) cmd |= CMD_POD;
        pw(p, P_CMD, cmd);
        stop_engine(p);
        pw(p, P_CLB, (u32)(d->ctl_phys + OFF_CLB)); pw(p, P_CLBU, (u32)((d->ctl_phys + OFF_CLB) >> 32));
        pw(p, P_FB, (u32)(d->ctl_phys + OFF_FIS)); pw(p, P_FBU, (u32)((d->ctl_phys + OFF_FIS) >> 32));
        pw(p, P_IS, 0xFFFFFFFFu); pw(p, P_SERR, 0xFFFFFFFFu);
        start_engine(p);
        if (!reset_port(p)) { kprintf("ahci: porta %d: link não voltou do S3\n", p); continue; }
        wait_clear(p, P_TFD, TFD_BSY | TFD_DRQ, 5000);   /* spin-up / SSD saindo do standby */
        pw(p, P_IS, 0xFFFFFFFFu);
        pw(p, P_IE, d->intr ? 0x4000000Fu : 0);
        ahci_tags_init(&d->tags, d->tags.ntags ? d->tags.ntags : 1);
        ahci_batch_init(&d->batch, d->tags.ntags ? d->tags.ntags : 1);
    }
    hw(HBA_GHC, (hr(HBA_GHC) & ~GHC_IE) | (pm_ghc & GHC_IE));
    kprintf("ahci: %d disco(s) de volta do S3\n", ndisks);
}
static const pm_ops_t ahci_pm = { "ahci", 0, ahci_pm_suspend, ahci_pm_resume, NULL };
void ahci_pm_register(void) { if (abar) pm_register(&ahci_pm); }

/* Não há autoteste de escrita neste driver: o antigo, por "assinatura" no setor 0, gravava em qualquer disco que a
 * tivesse e foi removido. A escrita só acontece dentro de faixas liberadas por storage_grant_write(). */
