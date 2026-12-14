/* mOS — teste de host da pilha USB sem o xHCI: kernel/dev/usb.c (enumeração, descritores, strings),
 * usb_hub.c (hubs USB 2 e SuperSpeed) e usb_msc.c (Bulk-Only + SCSI, LUNs, mídia removível).
 * O controlador é trocado por um emulador na altura das funções xhci_* (usb.h): cada aparelho emulado
 * responde às transferências de controle e bulk como o de verdade, e o relógio anda com o sleep_ms.
 *
 *   clang -O1 -g -fsanitize=address,undefined -Wno-incompatible-library-redeclaration -Ikernel/include \
 *         tools/usb_host.c kernel/dev/usb.c kernel/dev/usb_hub.c kernel/dev/usb_msc.c -o /tmp/usb && /tmp/usb
 *   -> "usb: ok (N verificações)"; com -v imprime o kprintf do kernel.
 *
 * Cobre: enumeração atrás de hub (rota, caminho "1.3", TT do hub HS), strings UTF-16 com acento e par
 * substituto, hub USB 2 (energia, reset, velocidade LS/FS/HS pelos bits 9/10, desconexão, reconexão rápida,
 * sobrecorrente com religamento, limite de 3 falhas), hub SuperSpeed (SET_HUB_DEPTH, descritor 0x2A, warm
 * reset com o link em Inactive, link fora de U0), leitor de cartões com 2 LUNs (um disco por LUN, cartão
 * inserido depois, retirado e trocado, sem entrada duplicada no registro de discos), pendrive (leitura e
 * escrita desalinhadas pelo blkdev_t, SYNCHRONIZE CACHE recusado = ok, STALL no GET MAX LUN), cartão protegido
 * contra escrita e disco de mais de 2 TiB (READ CAPACITY(16) e READ(16)). O xHCI e o hardware real ficam de fora. */
#include "usb.h"
#include "storage.h"
#include <stdarg.h>

int printf(const char *, ...);
int vprintf(const char *, va_list);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void free(void *);
int strcmp(const char *, const char *);
void exit(int);

static int verbose, checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALHOU %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ------------------------------------------------------------------ ambiente do kernel */
static u64 clock_ms;
static char logbuf[1 << 16];
static int loglen;
void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    if (verbose) { va_list a2; va_copy(a2, ap); vprintf(fmt, a2); va_end(a2); }
    int n = vsnprintf(logbuf + loglen, sizeof logbuf - loglen, fmt, ap);
    va_end(ap);
    if (n > 0) loglen += n;
    if (loglen > (int)sizeof logbuf - 4096) loglen = 0;
}
static void log_clear(void) { loglen = 0; logbuf[0] = 0; }
static bool logged(const char *s) { return strstr(logbuf, s) != NULL; }
void sleep_ms(u64 ms) { clock_ms += ms; }
u64 timer_ticks(void) { return clock_ms; }
void *kmalloc(usize n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
void *dma_alloc(usize n, u64 *phys) { void *p = calloc(1, n); if (phys) *phys = (u64)(uptr)p; return p; }
int pci_count(void) { return 0; }
pci_dev_t *pci_get(int i) { (void)i; return NULL; }
void pci_chain(pci_dev_t *d, diskphys_t *p) { (void)d; (void)p; }

/* registro de discos */
static blkdev_t *disks[32];
static int ndisks;
void storage_register(blkdev_t *dev, const char *name, const char *desc) { (void)name; (void)desc; if (ndisks < 32) disks[ndisks++] = dev; }
int storage_disk_index(blkdev_t *root) { for (int i = 0; i < ndisks; i++) if (disks[i] == root) return i; return -1; }
void storage_set_phys(blkdev_t *dev, const diskphys_t *p) { (void)dev; (void)p; }
bool storage_write_ok(blkdev_t *root, u64 off, u64 len) { (void)root; (void)off; (void)len; return true; }

/* drivers que não entram neste teste */
static bool no_probe(usb_dev_t *d, usb_iface_t *it) { (void)d; (void)it; return false; }
const usb_driver_t usb_hid_driver = { "hid", no_probe, NULL, NULL, NULL }, usb_bt_driver = { "bt", no_probe, NULL, NULL, NULL },
                   usb_xinput_driver = { "xinput", no_probe, NULL, NULL, NULL }, usb_uvc_driver = { "uvc", no_probe, NULL, NULL, NULL },
                   usb_uac_driver = { "uac", no_probe, NULL, NULL, NULL };

/* ------------------------------------------------------------------ aparelhos emulados */
enum { EMU_HUB, EMU_MSC, EMU_OTHER };
typedef struct {
    bool present, wp, removable, ua;      /* ua: UNIT ATTENTION 28/00 pendente (mídia trocada) */
    u64 blocks;
    u32 bsize;
    u8 *data;                              /* NULL: conteúdo calculado pelo LBA (disco grande) */
    u8 sk, asc;                            /* sense pendente */
} lun_t;

typedef struct emu {
    int type;
    u8 speed;                              /* USB_SPEED_* que a porta do hub informa */
    u8 dd[18];
    u8 cfg[96];
    int cfglen;
    const u16 *mfr, *prod;                 /* UTF-16, terminadas em 0 */
    usb_dev_t *ud;
    int addressed;
    /* hub */
    bool ss;
    int nports, depth_set, pwr_good;
    struct emu *port[16];
    bool plugged[16], powered[16], enabled[16], oc[16], inactive[16], no_enable[16];
    int  resetting[16];                    /* GET_STATUS que ainda voltam com reset em curso */
    u16  chg[16];
    int  resets[16], warm[16], pwr_on[16];
    usb_xfer_cb cb; void *cbctx; u8 intr_ep;
    /* msc */
    int maxlun;                            /* -1: GET MAX LUN dá STALL */
    lun_t lun[4];
    int phase;                             /* 0 CBW, 1 dados, 2 CSW */
    u8 cbw[31];
    u32 dlen, done;
    u8 st;
    u8 *xbuf;
    int ops[256];
    u8 last_op;
} emu_t;

static emu_t *roots[8];

static void mkdev(emu_t *e, u16 vid, u16 pid, u8 cls, u16 bcd) {
    u8 *d = e->dd;
    d[0] = 18; d[1] = 1; d[2] = bcd & 0xFF; d[3] = bcd >> 8; d[4] = cls; d[7] = bcd >= 0x300 ? 9 : 64;
    d[8] = vid & 0xFF; d[9] = vid >> 8; d[10] = pid & 0xFF; d[11] = pid >> 8;
    d[14] = e->mfr ? 1 : 0; d[15] = e->prod ? 2 : 0; d[17] = 1;
}
static void cfg_start(emu_t *e) { u8 *c = e->cfg; c[0] = 9; c[1] = 2; c[4] = 1; c[5] = 1; c[7] = 0x80; c[8] = 50; e->cfglen = 9; }
static void cfg_add(emu_t *e, const u8 *p, int n) { memcpy(e->cfg + e->cfglen, p, n); e->cfglen += n; e->cfg[2] = e->cfglen & 0xFF; e->cfg[3] = e->cfglen >> 8; }

static emu_t *mk_hub(bool ss, int nports) {
    emu_t *e = calloc(1, sizeof *e);
    e->type = EMU_HUB; e->ss = ss; e->nports = nports; e->speed = ss ? USB_SPEED_SUPER : USB_SPEED_HIGH;
    e->pwr_good = 50; e->depth_set = -1;
    mkdev(e, 0x05E3, ss ? 0x0626 : 0x0610, 9, ss ? 0x320 : 0x210);
    cfg_start(e);
    u8 it[9] = {9, 4, 0, 0, 1, 9, 0, 0, 0};
    u8 ep[7] = {7, 5, 0x81, 3, 2, 0, 12};
    cfg_add(e, it, 9); cfg_add(e, ep, 7);
    if (ss) { u8 comp[6] = {6, 0x30, 0, 0, 2, 0}; cfg_add(e, comp, 6); }
    return e;
}
static const u16 s_leitor[] = {'L', 'e', 'i', 't', 'o', 'r', ' ', 0xE9, ' ', 0xD83D, 0xDCBE, 0};   /* "Leitor é 💾" */
static const u16 s_fab[] = {'F', 0xE1, 'b', 'r', 'i', 'c', 'a', 0};                                /* "Fábrica" */
static const u16 s_solto[] = {'X', 0xDC00, 'Y', 0};                                                /* substituto solto */

static emu_t *mk_msc(u8 speed, int maxlun) {
    emu_t *e = calloc(1, sizeof *e);
    e->type = EMU_MSC; e->speed = speed; e->maxlun = maxlun;
    e->mfr = s_fab; e->prod = s_leitor;
    mkdev(e, 0x0BDA, 0x0177, 0, speed >= USB_SPEED_SUPER ? 0x300 : 0x200);
    cfg_start(e);
    u16 mps = speed >= USB_SPEED_SUPER ? 1024 : 512;
    u8 it[9] = {9, 4, 0, 0, 2, 8, 6, 0x50, 0};
    u8 in[7] = {7, 5, 0x81, 2, mps & 0xFF, mps >> 8, 0}, out[7] = {7, 5, 0x02, 2, mps & 0xFF, mps >> 8, 0};
    cfg_add(e, it, 9); cfg_add(e, in, 7); cfg_add(e, out, 7);
    e->xbuf = calloc(1, 0x10000);
    return e;
}
static void lun_media(lun_t *l, u64 blocks, u32 bsize, bool store) {
    l->present = true; l->blocks = blocks; l->bsize = bsize;
    free(l->data);
    l->data = store ? calloc(1, (unsigned long)(blocks * bsize)) : NULL;
    if (l->data) { for (u64 i = 0; i < blocks * bsize; i++) l->data[i] = (u8)(i * 7 + (i >> 9)); l->data[510] = 0x55; l->data[511] = 0xAA; }
}
static u8 pat(u64 lba, u32 off) { return (u8)(lba * 31 + off); }

static emu_t *mk_other(u8 speed) {
    emu_t *e = calloc(1, sizeof *e);
    e->type = EMU_OTHER; e->speed = speed;
    mkdev(e, 0x1234, 0x5678, 0xFF, 0x110);
    cfg_start(e);
    u8 it[9] = {9, 4, 0, 0, 0, 0xFF, 0, 0, 0};
    cfg_add(e, it, 9);
    return e;
}

static emu_t *emu_of(usb_dev_t *d) { return d ? d->hcpriv : NULL; }

/* ------------------------------------------------------------------ hub: estado das portas */
static u16 hub_st(emu_t *h, int p) {
    u16 st = 0;
    bool conn = h->plugged[p] && h->powered[p] && h->port[p];
    if (conn) st |= 1;
    if (conn && h->enabled[p]) st |= 2;
    if (h->oc[p]) st |= 8;
    if (h->resetting[p]) st |= 16;
    if (h->ss) {
        u16 pls = !conn ? 5 /* RxDetect */ : h->inactive[p] ? 6 : h->enabled[p] ? 0 : 7;
        st |= pls << 5;
        if (h->powered[p]) st |= 1 << 9;
    } else {
        if (h->powered[p]) st |= 1 << 8;
        if (conn && h->port[p]->speed == USB_SPEED_LOW) st |= 1 << 9;
        if (conn && h->port[p]->speed == USB_SPEED_HIGH) st |= 1 << 10;
    }
    return st;
}
static void hub_plug(emu_t *h, int p, emu_t *dev) { h->port[p] = dev; h->plugged[p] = true; h->enabled[p] = false; if (h->powered[p]) h->chg[p] |= 1; }
static void hub_unplug(emu_t *h, int p) { h->plugged[p] = false; h->enabled[p] = false; h->chg[p] |= 1; }
static void hub_irq(emu_t *h, u32 mask) { u8 b[4] = { mask & 0xFF, (mask >> 8) & 0xFF }; CHECK(h->cb != NULL, "hub sem endpoint de status"); if (h->cb) h->cb(h->ud, h->intr_ep, b, 2, 0, h->cbctx); }

static int hub_ctrl(emu_t *h, u8 rt, u8 req, u16 val, u16 idx, u16 len, u8 *data) {
    if (rt == 0xA0 && req == 6) {                         /* descritor do hub */
        u8 want = val >> 8;
        if (want != (h->ss ? 0x2A : 0x29)) return USB_STALL;
        u8 b[12] = { h->ss ? 12 : 9, want, (u8)h->nports, 0x09, 0, (u8)(h->pwr_good / 2), 0, 0, 0 };
        if (!h->ss) b[3] |= 0x20;                         /* TT think time 1 */
        int n = MIN(len, b[0]);
        memcpy(data, b, n);
        return n;
    }
    if (rt == 0x20 && req == 12) { h->depth_set = val; return 0; }
    if (rt == 0xA3 && req == 0) {                         /* GET_STATUS da porta */
        int p = idx;
        if (p < 1 || p > h->nports) return USB_STALL;
        if (h->resetting[p] && --h->resetting[p] == 0) {
            bool conn = h->plugged[p] && h->powered[p] && h->port[p];
            if (conn && !h->no_enable[p] && !(h->ss && h->inactive[p])) h->enabled[p] = true;
            h->chg[p] |= h->warm[p] && h->ss ? (1 << 5) | (1 << 4) : (1 << 4);
        }
        u16 st = hub_st(h, p), ch = h->chg[p];
        data[0] = st & 0xFF; data[1] = st >> 8; data[2] = ch & 0xFF; data[3] = ch >> 8;
        return 4;
    }
    if (rt == 0x23 && (req == 3 || req == 1)) {
        int p = idx;
        if (p < 1 || p > h->nports) return USB_STALL;
        if (req == 3) {
            if (val == 8) { if (!h->powered[p]) { h->powered[p] = true; h->pwr_on[p]++; if (h->plugged[p] && h->port[p]) h->chg[p] |= 1; } }
            else if (val == 4 || val == 28) {
                h->resets[p]++;
                if (val == 28) { h->warm[p]++; h->inactive[p] = false; }
                h->resetting[p] = 2;
            } else return USB_STALL;
        } else {
            switch (val) {
            case 1: h->enabled[p] = false; break;
            case 16: h->chg[p] &= ~1; break;
            case 17: h->chg[p] &= ~2; break;
            case 18: h->chg[p] &= ~4; break;
            case 19: h->chg[p] &= ~8; break;
            case 20: h->chg[p] &= ~16; break;
            case 25: h->chg[p] &= ~64; break;
            case 26: h->chg[p] &= ~128; break;
            case 29: h->chg[p] &= ~32; break;
            default: return USB_STALL;
            }
        }
        return 0;
    }
    return USB_STALL;
}

/* ------------------------------------------------------------------ msc: Bulk-Only + SCSI */
static u32 ube32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static void upbe32(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void fail(lun_t *l, u8 sk, u8 asc, emu_t *e) { l->sk = sk; l->asc = asc; e->st = 1; }

/* executa o CDB; dados de entrada ficam em xbuf (dlen), os de saída chegam depois em xbuf */
static void scsi_exec(emu_t *e, bool data_done) {
    u8 lu = e->cbw[13] & 15, *cdb = e->cbw + 15, op = cdb[0];
    lun_t *l = &e->lun[lu];
    u32 want;
    memcpy(&want, e->cbw + 8, 4);
    if (!data_done) { e->ops[op]++; e->last_op = op; }
    e->st = 0;
    if ((int)lu > e->maxlun && !(e->maxlun < 0 && lu == 0)) { fail(l, 5, 0x25, e); e->dlen = 0; return; }
    if (op == 0x03) {                                        /* REQUEST SENSE */
        memset(e->xbuf, 0, 18);
        e->xbuf[0] = 0x70; e->xbuf[2] = l->sk; e->xbuf[7] = 10; e->xbuf[12] = l->asc;
        l->sk = l->asc = 0;
        e->dlen = MIN(want, 18u);
        return;
    }
    if (op == 0x12) {                                        /* INQUIRY */
        memset(e->xbuf, 0, 36);
        e->xbuf[1] = l->removable ? 0x80 : 0;
        e->xbuf[4] = 31;
        memcpy(e->xbuf + 8, "Generic ", 8);
        memcpy(e->xbuf + 16, lu ? "CF Reader       " : "SD Reader       ", 16);
        e->dlen = MIN(want, 36u);
        return;
    }
    e->dlen = 0;
    if (l->ua) { l->ua = false; fail(l, 6, 0x28, e); return; }
    if (!l->present) { fail(l, 2, 0x3A, e); return; }
    u64 lba; u32 n;
    switch (op) {
    case 0x00: return;                                      /* TEST UNIT READY */
    case 0x25:
        upbe32(e->xbuf, l->blocks - 1 > 0xFFFFFFFFull ? 0xFFFFFFFF : (u32)(l->blocks - 1));
        upbe32(e->xbuf + 4, l->bsize);
        e->dlen = 8; return;
    case 0x9E:
        memset(e->xbuf, 0, 32);
        upbe32(e->xbuf, (u32)((l->blocks - 1) >> 32)); upbe32(e->xbuf + 4, (u32)(l->blocks - 1)); upbe32(e->xbuf + 8, l->bsize);
        e->dlen = MIN(want, 32u); return;
    case 0x1A:
        memset(e->xbuf, 0, 4);
        e->xbuf[0] = 3; e->xbuf[2] = l->wp ? 0x80 : 0;
        e->dlen = MIN(want, 4u); return;
    case 0x35: fail(l, 5, 0x20, e); return;                 /* sem cache de escrita */
    case 0x28: case 0x2A: lba = ube32(cdb + 2); n = cdb[7] << 8 | cdb[8]; break;
    case 0x88: case 0x8A: lba = (u64)ube32(cdb + 2) << 32 | ube32(cdb + 6); n = ube32(cdb + 10); break;
    default: fail(l, 5, 0x20, e); return;
    }
    if (lba + n > l->blocks || n * l->bsize != want) { fail(l, 5, 0x21, e); return; }
    bool wr = op == 0x2A || op == 0x8A;
    if (wr && l->wp) { fail(l, 7, 0x27, e); return; }
    if (!wr) {
        for (u32 i = 0; i < n * l->bsize; i++)
            e->xbuf[i] = l->data ? l->data[lba * l->bsize + i] : pat(lba + i / l->bsize, i % l->bsize);
        e->dlen = n * l->bsize;
    } else if (data_done) {
        if (l->data) memcpy(l->data + lba * l->bsize, e->xbuf, n * l->bsize);
    } else e->dlen = n * l->bsize;
}

static int msc_bulk(emu_t *e, u8 ep, u8 *buf, u32 len) {
    bool in = ep & 0x80;
    if (e->phase == 0) {
        if (in || len != 31 || memcmp(buf, "USBC", 4)) return USB_STALL;
        memcpy(e->cbw, buf, 31);
        scsi_exec(e, false);
        e->done = 0;
        u32 want; memcpy(&want, e->cbw + 8, 4);
        e->phase = want ? 1 : 2;
        if (want && !(e->cbw[12] & 0x80)) e->dlen = want;   /* OUT: o host manda */
        return 31;
    }
    if (e->phase == 1) {
        bool din = e->cbw[12] & 0x80;
        if (in != din) return USB_STALL;
        e->phase = 2;
        if (din) {
            u32 n = MIN(len, e->dlen);
            if (e->st) { n = 0; return USB_STALL; }       /* falhou: sem dados, STALL no IN */
            memcpy(buf, e->xbuf, n);
            return (int)n;
        }
        memcpy(e->xbuf, buf, MIN(len, 0x10000u));
        if (!e->st) scsi_exec(e, true);
        return (int)len;
    }
    if (!in || len < 13) return USB_STALL;
    memcpy(buf, "USBS", 4);
    memcpy(buf + 4, e->cbw + 4, 4);
    memset(buf + 8, 0, 4);
    buf[12] = e->st;
    e->phase = 0;
    return 13;
}

/* ------------------------------------------------------------------ xHCI de mentira */
int xhci_address_device(usb_dev_t *d) {
    emu_t *e = NULL;
    if (!d->parent) e = d->port < 8 ? roots[d->port] : NULL;
    else { emu_t *h = emu_of(d->parent); if (h && h->type == EMU_HUB && d->port <= h->nports && h->plugged[d->port]) e = h->port[d->port]; }
    if (!e) return USB_ERR;
    e->ud = d; e->addressed++;
    d->hcpriv = e;
    d->mps0 = d->speed >= USB_SPEED_SUPER ? 512 : d->speed == USB_SPEED_HIGH ? 64 : 8;
    return USB_OK;
}
void xhci_free_device(usb_dev_t *d) { emu_t *e = emu_of(d); if (e && e->ud == d) e->ud = NULL; d->hcpriv = NULL; }
int xhci_update_ep0(usb_dev_t *d) { (void)d; return USB_OK; }
int xhci_add_endpoint_ss(usb_dev_t *d, const usb_ep_desc_t *e, u8 b, u8 m, u16 bpi) { (void)d; (void)e; (void)b; (void)m; (void)bpi; return USB_OK; }
int xhci_commit_endpoints(usb_dev_t *d) { (void)d; return USB_OK; }
int xhci_drop_endpoint(usb_dev_t *d, u8 ep) { (void)d; (void)ep; return USB_OK; }
int xhci_reset_endpoint(usb_dev_t *d, u8 ep) { (void)d; (void)ep; return USB_OK; }
static int hub_cfg_nports = -1, hub_cfg_ttt = -1;
int xhci_set_hub(usb_dev_t *d, int nports, bool mtt, int ttt) { (void)d; (void)mtt; hub_cfg_nports = nports; hub_cfg_ttt = ttt; return USB_OK; }
int xhci_slot_of(usb_dev_t *d) { return d->id + 1; }
pci_dev_t *xhci_pci_of(usb_dev_t *d) { (void)d; return NULL; }
void xhci_process_events(void) {}
void xhci_poll(void) {}
int xhci_init_all(void) { return 0; }
int xhci_count(void) { return 1; }
int xhci_total_ports(void) { return 8; }
void xhci_pm_register(void) {}
int xhci_iso_start(usb_dev_t *d, u8 ep, u32 esit, int np, int nb, usb_iso_cb cb, void *ctx) { (void)d; (void)ep; (void)esit; (void)np; (void)nb; (void)cb; (void)ctx; return USB_ERR; }
int xhci_iso_stop(usb_dev_t *d, u8 ep) { (void)d; (void)ep; return USB_ERR; }
u32 xhci_iso_esit_max(usb_dev_t *d, u8 ep) { (void)d; (void)ep; return 0; }
u32 xhci_iso_interval_us(usb_dev_t *d, u8 ep) { (void)d; (void)ep; return 0; }
int xhci_intr_start(usb_dev_t *d, u8 ep, u16 len, usb_xfer_cb cb, void *ctx) {
    (void)len;
    emu_t *e = emu_of(d);
    if (!e) return USB_NODEV;
    e->cb = cb; e->cbctx = ctx; e->intr_ep = ep;
    return USB_OK;
}
int xhci_bulk(usb_dev_t *d, u8 ep, void *buf, u32 len, u32 timeout_ms) {
    (void)timeout_ms;
    emu_t *e = emu_of(d);
    if (!e || e->type != EMU_MSC) return USB_NODEV;
    return msc_bulk(e, ep, buf, len);
}
static int str_desc(const u16 *s, u8 *data, u16 len) {
    u8 b[256];
    int n = 0;
    while (s[n]) n++;
    b[0] = (u8)(2 + 2 * n); b[1] = 3;
    for (int i = 0; i < n; i++) { b[2 + 2 * i] = s[i] & 0xFF; b[3 + 2 * i] = s[i] >> 8; }
    int k = MIN(len, b[0]);
    memcpy(data, b, k);
    return k;
}
int xhci_control(usb_dev_t *d, u8 rt, u8 req, u16 val, u16 idx, u16 len, void *data, u32 timeout_ms) {
    (void)timeout_ms;
    emu_t *e = emu_of(d);
    if (!e) return USB_NODEV;
    if (rt == 0x80 && req == 6) {
        u8 t = val >> 8, i = val & 0xFF;
        if (t == 1) { int n = MIN(len, 18); memcpy(data, e->dd, n); return n; }
        if (t == 2) { int n = MIN(len, e->cfglen); memcpy(data, e->cfg, n); return n; }
        if (t == 3) {
            if (i == 0) { u8 b[4] = {4, 3, 0x09, 0x04}; int n = MIN(len, 4); memcpy(data, b, n); return n; }
            const u16 *s = i == 1 ? e->mfr : i == 2 ? e->prod : NULL;
            return s ? str_desc(s, data, len) : USB_STALL;
        }
        return USB_STALL;
    }
    if (rt == 0x00 && req == 9) return 0;                 /* SET_CONFIGURATION */
    if (rt == 0x02 && req == 1) return 0;                 /* CLEAR_FEATURE(ENDPOINT_HALT) */
    if (e->type == EMU_HUB) return hub_ctrl(e, rt, req, val, idx, len, data);
    if (e->type == EMU_MSC) {
        if (rt == 0xA1 && req == 0xFE) { if (e->maxlun < 0) return USB_STALL; ((u8 *)data)[0] = (u8)e->maxlun; return 1; }
        if (rt == 0x21 && req == 0xFF) { e->phase = 0; return 0; }
    }
    return USB_STALL;
}

/* ------------------------------------------------------------------ cenários */
static usb_dev_t *find_path(const char *path) {
    for (int i = 0; i < usb_device_count(); i++) { usb_dev_t *d = usb_dev_get(i); if (d && !strcmp(d->path, path)) return d; }
    return NULL;
}
static void pump(int ms) {                               /* o laço principal: usb_poll a cada 50 ms */
    for (int t = 0; t < ms; t += 50) { usb_poll(); clock_ms += 50; }
}
static bool bread(blkdev_t *b, u64 off, void *out, u64 len) { return b->read && b->read(b, off, out, len); }

static void teste_hub2(void) {
    /* hub USB 2 na porta raiz 1: pendrive HS na 1, aparelho FS na 3, LS na 4 */
    emu_t *h = mk_hub(false, 4);
    emu_t *pen = mk_msc(USB_SPEED_HIGH, -1);              /* GET MAX LUN com STALL: um LUN só */
    pen->lun[0].removable = true;
    lun_media(&pen->lun[0], 4096, 512, true);
    emu_t *fs = mk_other(USB_SPEED_FULL), *ls = mk_other(USB_SPEED_LOW);
    hub_plug(h, 1, pen); hub_plug(h, 3, fs); hub_plug(h, 4, ls);
    roots[1] = h;
    log_clear();
    usb_dev_t *hd = usb_attach(NULL, NULL, 1, USB_SPEED_HIGH);
    CHECK(hd && hd->kind == USB_KIND_HUB, "hub USB 2 enumerado como hub");
    CHECK(hub_cfg_nports == 4 && hub_cfg_ttt == 1, "contexto do hub: 4 portas, TT think time 1 (%d, %d)", hub_cfg_nports, hub_cfg_ttt);
    for (int p = 1; p <= 4; p++) CHECK(h->powered[p], "porta %d energizada", p);
    usb_dev_t *dp = find_path("1.1"), *df = find_path("1.3"), *dl = find_path("1.4");
    CHECK(dp && dp->speed == USB_SPEED_HIGH && dp->route == 1 && dp->depth == 1, "pendrive em 1.1, HS, rota 1");
    CHECK(df && df->speed == USB_SPEED_FULL && df->tt_slot == hd->id + 1 && df->tt_port == 3, "FS em 1.3 com TT do hub");
    CHECK(dl && dl->speed == USB_SPEED_LOW, "LS em 1.4 pelo bit 9");
    CHECK(h->resets[2] == 0, "porta vazia sem reset");
    CHECK(dp && !strcmp(dp->manufacturer, "F\xC3\xA1" "brica"), "fabricante UTF-8 com acento: '%s'", dp ? dp->manufacturer : "");
    CHECK(dp && !strcmp(dp->product, "Leitor \xC3\xA9 \xF0\x9F\x92\xBE"), "produto com par substituto em 4 bytes: '%s'", dp ? dp->product : "");
    CHECK(usb_msc_count() == 1 && usb_msc_blocks(0) == 4096 && usb_msc_block_size(0) == 512, "pendrive pronto: 4096 x 512");
    CHECK(ndisks == 1, "um disco no registro");
    blkdev_t *b = usb_msc_disk(0);
    CHECK(b && b->write && b->size == 4096 * 512, "blkdev de leitura e escrita");
    /* leitura e escrita desalinhadas */
    u8 buf[2000], chk[2000];
    CHECK(bread(b, 300, buf, sizeof buf), "leitura desalinhada");
    CHECK(!memcmp(buf, pen->lun[0].data + 300, sizeof buf), "conteúdo da leitura desalinhada");
    for (int i = 0; i < (int)sizeof chk; i++) chk[i] = (u8)(i ^ 0x5A);
    CHECK(b->write(b, 1000, chk, sizeof chk), "escrita desalinhada (ler-modificar-gravar)");
    CHECK(!memcmp(pen->lun[0].data + 1000, chk, sizeof chk) && pen->lun[0].data[999] == (u8)(999 * 7 + 1), "escrita no lugar, vizinhos intactos");
    CHECK(b->flush(b), "SYNCHRONIZE CACHE com ILLEGAL REQUEST conta como ok");
    CHECK(pen->ops[0x2A] >= 2 && pen->ops[0x35] == 1, "WRITE(10) e SYNCHRONIZE CACHE emitidos");

    /* desconexão do aparelho FS */
    hub_unplug(h, 3);
    hub_irq(h, 1 << 3);
    pump(100);
    CHECK(!find_path("1.3") && h->chg[3] == 0, "1.3 removido e C_PORT_CONNECTION limpo");
    /* reconexão rápida do LS: conexão continua 1, mas C_PORT_CONNECTION liga → sai e entra de novo */
    int a0 = ls->addressed;
    h->chg[4] |= 1;
    hub_irq(h, 1 << 4);
    pump(100);
    CHECK(ls->addressed == a0 + 1 && find_path("1.4"), "reconexão rápida: reenumerado");

    /* sobrecorrente na porta do pendrive: o hub corta a energia e avisa; passada, o driver religa */
    log_clear();
    int pw0 = h->pwr_on[1];
    h->powered[1] = false; h->enabled[1] = false;
    h->chg[1] |= 8 | 1;
    hub_irq(h, 1 << 1);
    pump(100);
    CHECK(logged("sobrecorrente na porta 1") && h->pwr_on[1] == pw0 + 1, "sobrecorrente: porta religada");
    CHECK(usb_msc_count() == 0, "pendrive saiu com a energia");
    hub_irq(h, 1 << 1);                                  /* conexão depois de religar */
    pump(100);
    CHECK(find_path("1.1") && usb_msc_count() == 1, "pendrive de volta depois da sobrecorrente");

    /* aparelho que nunca habilita: 3 tentativas e para */
    emu_t *ruim = mk_other(USB_SPEED_FULL);
    h->no_enable[2] = true;
    hub_plug(h, 2, ruim);
    for (int i = 0; i < 5; i++) { h->chg[2] |= 1; hub_irq(h, 1 << 2); pump(100); }
    CHECK(h->resets[2] == 3 && !find_path("1.2"), "porta que não habilita: 3 resets e desiste (%d)", h->resets[2]);

    /* hub retirado: todos os filhos saem */
    usb_detach(hd);
    CHECK(usb_device_count() == 0 && usb_msc_count() == 0, "hub retirado leva os filhos");
    CHECK(b->read && !b->read(b, 0, buf, 512), "blkdev antigo falha com segurança");
    roots[1] = NULL;
}

static void teste_hub_ss(void) {
    /* hub SuperSpeed na porta raiz 2: leitor de cartões SS na 2, aparelho com link Inactive na 4, outro que
     * não sai de Polling na 3 */
    emu_t *h = mk_hub(true, 4);
    emu_t *rd = mk_msc(USB_SPEED_SUPER, 1);
    rd->lun[0].removable = rd->lun[1].removable = true;
    lun_media(&rd->lun[0], 8192, 512, true);              /* SD presente, CF vazio */
    emu_t *in = mk_msc(USB_SPEED_SUPER, 0), *pol = mk_other(USB_SPEED_SUPER);
    lun_media(&in->lun[0], 1024, 4096, true);
    hub_plug(h, 2, rd); hub_plug(h, 4, in); hub_plug(h, 3, pol);
    h->inactive[4] = true;
    h->no_enable[3] = true;
    roots[2] = h;
    ndisks = 0;
    log_clear();
    usb_dev_t *hd = usb_attach(NULL, NULL, 2, USB_SPEED_SUPER);
    CHECK(hd && h->depth_set == 0, "SET_HUB_DEPTH 0 para hub na porta raiz (%d)", h->depth_set);
    CHECK(hub_cfg_nports == 4, "descritor SS 0x2A: 4 portas");
    usb_dev_t *dr = find_path("2.2"), *di = find_path("2.4");
    CHECK(dr && dr->speed == USB_SPEED_SUPER && dr->route == 2, "leitor SS em 2.2");
    CHECK(h->warm[4] == 1 && di, "link Inactive: warm reset (BH) e enumerado");
    CHECK(h->warm[2] == 0 && h->resets[2] == 1, "link normal: reset comum");
    CHECK(!find_path("2.3") && logged("porta SS 3 sem link U0"), "link fora de U0 depois do reset: não enumera");
    /* leitor: dois LUNs, um disco por LUN; só o SD tem mídia */
    CHECK(usb_msc_count() == 2, "SD do leitor + disco de 4 KiB por bloco (%d)", usb_msc_count());
    CHECK(logged("LUN 1] sem m\xC3\xAD" "dia"), "CF sem mídia avisado");
    CHECK(rd->ops[0x12] == 2, "INQUIRY nos dois LUNs");
    int nd0 = ndisks;
    /* cartão CF inserido: UNIT ATTENTION e depois pronto */
    lun_media(&rd->lun[1], 2048, 512, true);
    rd->lun[1].ua = true;
    pump(2500);
    CHECK(usb_msc_count() == 3 && ndisks == nd0 + 1, "CF inserido vira disco (%d discos prontos)", usb_msc_count());
    /* SD retirado */
    rd->lun[0].present = false;
    pump(1500);
    CHECK(usb_msc_count() == 2 && logged("LUN 0] m\xC3\xAD" "dia retirada"), "SD retirado sai da lista");
    /* SD de volta (outro tamanho): mesmo blkdev, sem entrada duplicada */
    lun_media(&rd->lun[0], 16384, 512, true);
    rd->lun[0].ua = true;
    pump(2500);
    CHECK(usb_msc_count() == 3 && ndisks == nd0 + 1, "SD de volta sem duplicar o registro (%d)", ndisks);
    bool achou = false;
    for (int i = 0; i < usb_msc_count(); i++) if (usb_msc_blocks(i) == 16384) achou = true;
    CHECK(achou, "capacidade nova relida");
    /* troca rápida sem passar por 'sem mídia': UNIT ATTENTION 28/00 relê */
    lun_media(&rd->lun[1], 4096, 512, true);
    rd->lun[1].ua = true;
    pump(2500);
    achou = false;
    for (int i = 0; i < usb_msc_count(); i++) if (usb_msc_blocks(i) == 4096) achou = true;
    CHECK(achou && logged("m\xC3\xAD" "dia trocada"), "troca rápida do CF relê a capacidade");
    /* disco fixo não é consultado depois de pronto */
    in->lun[0].removable = false;
    int tur0 = in->ops[0x00];
    pump(3000);
    CHECK(in->ops[0x00] == tur0, "disco não removível pronto: sem TEST UNIT READY periódico");
    usb_detach(hd);
    CHECK(usb_msc_count() == 0, "hub SS retirado leva o leitor");
    roots[2] = NULL;
}

static void teste_msc_raiz(void) {
    /* cartão protegido contra escrita */
    emu_t *wp = mk_msc(USB_SPEED_HIGH, 0);
    lun_media(&wp->lun[0], 2048, 512, true);
    wp->lun[0].wp = true;
    roots[3] = wp;
    usb_dev_t *d = usb_attach(NULL, NULL, 3, USB_SPEED_HIGH);
    blkdev_t *b = usb_msc_disk(0);
    CHECK(d && b && b->write == NULL && b->read, "protegido contra escrita: blkdev sem write");
    usb_detach(d);
    roots[3] = NULL;
    /* disco grande: READ CAPACITY(10) satura e o (16) dá o tamanho; LBA acima de 2^32 usa READ(16) */
    emu_t *big = mk_msc(USB_SPEED_SUPER, 0);
    lun_media(&big->lun[0], 0x180000000ull, 512, false);
    roots[4] = big;
    d = usb_attach(NULL, NULL, 4, USB_SPEED_SUPER);
    CHECK(d && usb_msc_count() == 1 && usb_msc_blocks(0) == 0x180000000ull, "3 TiB pelo READ CAPACITY(16)");
    CHECK(big->ops[0x9E] == 1, "READ CAPACITY(16) emitido");
    u8 buf[1024];
    CHECK(usb_msc_read(0, 0x17FFFFFFEull, 2, buf) == USB_OK && big->last_op == 0x88, "READ(16) além de 2 TiB");
    CHECK(buf[0] == pat(0x17FFFFFFEull, 0) && buf[512 + 7] == pat(0x17FFFFFFFull, 7), "conteúdo do READ(16)");
    CHECK(usb_msc_read(0, 0x180000000ull, 1, buf) != USB_OK, "leitura além do fim recusada");
    CHECK(usb_msc_read(0, 100, 1, buf) == USB_OK && big->last_op == 0x28, "READ(10) abaixo de 2 TiB");
    usb_detach(d);
    roots[4] = NULL;
}

int main(int argc, char **argv) {
    verbose = argc > 1 && !strcmp(argv[1], "-v");
    teste_hub2();
    teste_hub_ss();
    teste_msc_raiz();
    if (fails) { printf("usb: %d FALHA(S) em %d verificações\n", fails, checks); return 1; }
    printf("usb: ok (%d verificações)\n", checks);
    return 0;
}
