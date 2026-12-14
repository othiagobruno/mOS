/* mOS — teste de host de kernel/dev/ac97.c com um controlador AC'97 (ICH) e um codec emulados nas portas de E/S.
 *
 *   cc -O1 -g -fsanitize=address,undefined -DMOS_HOST_TEST -Itools/ac97_host tools/ac97_host.c -o /tmp/ac97 && /tmp/ac97
 *
 * Confere: o mixer e a taxa escritos no codec, as duas caixas de DMA (BDL, LVI, RPBM), a folga do anel, o mudo e o
 * repouso: s2idle só muta e desmuta; no S3 as caixas param e, depois de o codec perder o estado, a volta refaz o
 * codec e as caixas com os mesmos buffers e devolve o mudo de antes. */
#include <stdlib.h>
#include <stdarg.h>
#include "kernel.h"

static u64 ticks = 1000;
u64 timer_ticks(void) { return ticks++; }
static char logbuf[1 << 14];
static usize logn;
void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char tmp[512];
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n > 0 && logn + (usize)n < sizeof logbuf) { memcpy(logbuf + logn, tmp, (usize)n); logn += (usize)n; logbuf[logn] = 0; }
}
/* DMA abaixo de 4 GiB: um bloco estático com endereço "físico" próprio */
#define PHYS0 0x01000000u
static _Alignas(4096) u8 pool[2 * (65536 * 4 + 4096)];
static usize pool_n;
void *dma_alloc(usize n, u64 *phys) {
    n = (n + 4095) & ~(usize)4095;
    if (pool_n + n > sizeof pool) return NULL;
    void *p = pool + pool_n;
    memset(p, 0, n);
    *phys = PHYS0 + pool_n;
    pool_n += n;
    return p;
}
#define NAMB  0x1000
#define NABMB 0x2000
static pci_dev_t pdev = {0, 5, 0, 0x8086, 0x2415, 4, 1, 0, 0, {NAMB | 1, NABMB | 1}};
static int bus_master;
u64 pci_bar_addr(pci_dev_t *d, int i) { return d->bar[i] & ~3u; }
void pci_enable_bus_master(pci_dev_t *d) { (void)d; bus_master++; }
pci_dev_t *pci_find_class(u8 cls, u8 sub, int idx) { return cls == 4 && sub == 1 && idx == 0 ? &pdev : NULL; }
static u64 rendered;
void snd_render(short *dst, unsigned frames) { memset(dst, 0x22, (usize)frames * 4); rendered += frames; }
bool snd_late_pending(void) { return false; }
void snd_render_late(short *dst, unsigned frames) { (void)dst; (void)frames; }
void snd_late_done(void) {}
static u64 captured;
void snd_capture(const short *stereo, unsigned frames) { (void)stereo; captured += frames; }
static const void *pm_ops;

#include "../kernel/dev/ac97.c"
void pm_register(const pm_ops_t *ops) { pm_ops = ops; }

/* ------------------------------------------------------------------ hardware emulado */
static u16 nam[0x40];
static u8 nabm[0x40];
static bool codec_ready = true;
static int codec_resets;
static void codec_defaults(void) {
    memset(nam, 0, sizeof nam);
    nam[NAM_MASTER / 2] = nam[NAM_HEADPHONE / 2] = 0x8000;
    nam[NAM_PCMOUT / 2] = 0x8808;
    nam[NAM_MIC / 2] = 0x8008;
    nam[NAM_EXTID / 2] = 1;                                    /* VRA */
    nam[NAM_FRONTRATE / 2] = nam[NAM_ADCRATE / 2] = 0xBB80;
    nam[NAM_VID1 / 2] = 0x8384;
    nam[NAM_VID2 / 2] = 0x7600;
}
static void box_reset(u8 b) {                                  /* b = 0x00 (PCM In) ou 0x10 (PCM Out) */
    memset(nabm + b, 0, 0x0C);
    nabm[b + 0x06] = 1;                                        /* DCH */
}
static u32 rd(u8 *base, u32 o, int w) { u32 v = 0; memcpy(&v, base + o, (usize)w / 8); return v; }
static void wr(u8 *base, u32 o, u32 v, int w) { memcpy(base + o, &v, (usize)w / 8); }
u32 io_in(u16 port, int width) {
    if (port >= NAMB && port < NAMB + 0x80) return nam[(port - NAMB) / 2];
    if (port >= NABMB && port < NABMB + 0x40) {
        u32 o = port - NABMB;
        if (o == GLOB_STA) return codec_ready ? 1u << 8 : 0;
        return rd(nabm, o, width);
    }
    return 0xFFFFFFFFu;
}
void io_out(u16 port, u32 v, int width) {
    if (port >= NAMB && port < NAMB + 0x80) {
        u32 r = (port - NAMB) / 2;
        if (port - NAMB == NAM_RESET) { codec_defaults(); codec_resets++; return; }
        if (port - NAMB == NAM_VID1 || port - NAMB == NAM_VID2 || port - NAMB == NAM_EXTID) return;
        nam[r] = (u16)v;
        return;
    }
    if (port < NABMB || port >= NABMB + 0x40) return;
    u32 o = port - NABMB;
    if (o == PO_CR || o == PI_CR) {
        u8 b = o == PO_CR ? 0x10 : 0x00;
        if (v & 2) { box_reset(b); return; }                   /* reset: o bit volta a 0 sozinho */
        nabm[o] = (u8)v;
        if (v & 1) nabm[b + 0x06] &= (u8)~1;                   /* em execução: DCH cai */
        else nabm[b + 0x06] |= 1;
        return;
    }
    if (o == PO_SR || o == PI_SR) { wr(nabm, o, rd(nabm, o, 16) & ~(v & 0x1C), 16); return; }
    if (o == PO_CIV || o == PI_CIV || o == PO_PICB || o == PI_PICB) return;   /* só leitura */
    wr(nabm, o, v, width);
}
/* o DMA está em `frames` quadros do anel */
static void dma_at(u8 box, u32 frames) {
    frames &= RING_MASK;
    nabm[box + 0x04] = (u8)(frames / SEG_FRAMES);
    wr(nabm, box + 0x08, (SEG_FRAMES - frames % SEG_FRAMES) * 2, 16);
}

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void check_running(const char *quando, u64 bdl_phys, u64 in_bdl_phys) {
    CHECK(nam[NAM_PCMOUT / 2] == 0x0808 && nam[NAM_FRONTRATE / 2] == 48000 && (nam[NAM_EXTCTL / 2] & 1),
          "%s: PCM Out 0x%04x, 48 kHz com VRA (%u)", quando, nam[NAM_PCMOUT / 2], nam[NAM_FRONTRATE / 2]);
    CHECK(rd(nabm, PO_BDBAR, 32) == bdl_phys && nabm[PO_CR] == 1 && nabm[PO_LVI] == NBD - 1 && !(nabm[PO_SR] & 1),
          "%s: caixa de saída rodando na BDL 0x%x (CR %u, LVI %u)", quando, rd(nabm, PO_BDBAR, 32), nabm[PO_CR], nabm[PO_LVI]);
    CHECK(rd(nabm, PI_BDBAR, 32) == in_bdl_phys && nabm[PI_CR] == 1 && nam[NAM_MIC / 2] == 0x0040 && nam[NAM_ADCRATE / 2] == 48000,
          "%s: caixa de entrada rodando, microfone com boost (0x%04x)", quando, nam[NAM_MIC / 2]);
}

int main(void) {
    codec_defaults();
    box_reset(0x00);
    box_reset(0x10);
    char name[64];
    CHECK(ac97_probe(name, sizeof name), "a sonda acha o controlador");
    CHECK(!strcmp(name, "AC'97 (codec 8384:7600)"), "nome: %s", name);
    CHECK(nam[NAM_MASTER / 2] == 0 && nam[NAM_HEADPHONE / 2] == 0, "Master e fone em 0 dB sem mudo");
    u64 bdl = A.bdl_phys, ibdl = A.in_bdl_phys;
    check_running("sonda", bdl, ibdl);
    bool bdl_ok = true;
    for (int i = 0; i < NBD; i++)
        bdl_ok &= A.bdl[i * 2] == (u32)(A.ring_phys + (u64)i * SEG_FRAMES * 4) && A.bdl[i * 2 + 1] == SEG_FRAMES * 2;
    CHECK(bdl_ok, "BDL de saída: 32 entradas de %u amostras seguidas no anel", SEG_FRAMES * 2);
    CHECK(pm_ops == &ac97_pm, "registra o gancho de repouso");
    CHECK(ac97_input_available() && !strcmp(ac97_input_name(), "Microfone"), "entrada: %s", ac97_input_name());

    dma_at(0x10, 0);
    dma_at(0x00, 0);
    ac97_service();
    CHECK(rendered == WRITE_AHEAD, "primeiro serviço escreve %u quadros (%llu)", WRITE_AHEAD, (unsigned long long)rendered);
    CHECK(nabm[PO_LVI] == NBD - 1, "LVI fica atrás do CIV (%u)", nabm[PO_LVI]);
    dma_at(0x10, 3000);
    rendered = 0;
    ac97_service();
    CHECK(rendered == 3000, "o DMA andou 3000 quadros e o serviço repõe 3000 (%llu)", (unsigned long long)rendered);
    dma_at(0x00, 2048 + 100);
    ac97_service();
    CHECK(captured == 2048 + 100 - 48, "captura entrega o que o DMA já escreveu, menos 48 quadros (%llu)", (unsigned long long)captured);

    ac97_set_mute(true);
    CHECK(nam[NAM_MASTER / 2] == 0x8000 && nam[NAM_HEADPHONE / 2] == 0x8000, "mudo em Master e fone");
    ac97_set_mute(false);
    CHECK(nam[NAM_MASTER / 2] == 0 && nam[NAM_HEADPHONE / 2] == 0, "sem mudo");

    /* s2idle: só quieto */
    ac97_pm.suspend(0);
    CHECK(nam[NAM_MASTER / 2] == 0x8000 && nabm[PO_CR] == 1, "s2idle: mudo, DMA segue");
    ac97_pm.resume(0);
    CHECK(nam[NAM_MASTER / 2] == 0, "s2idle: volta sem mudo");

    /* S3 sem mudo: o codec perde o estado */
    int resets = codec_resets;
    ac97_pm.suspend(3);
    CHECK(nabm[PO_CR] == 0 && nabm[PI_CR] == 0 && !A.running, "S3: as duas caixas param");
    codec_defaults();
    box_reset(0x00);
    box_reset(0x10);
    memset(A.ring, 0x55, 64);
    ac97_pm.resume(3);
    CHECK(codec_resets == resets + 1, "S3: a volta reseta o codec");
    CHECK(nam[NAM_MASTER / 2] == 0 && nam[NAM_HEADPHONE / 2] == 0, "S3: volta sem mudo, como antes");
    check_running("volta do S3", bdl, ibdl);
    CHECK(A.ring[0] == 0 && A.wpos == 0 && A.ahead_target == WRITE_AHEAD, "S3: o anel volta em silêncio, escrita do início");
    dma_at(0x10, 0);
    rendered = 0;
    ac97_service();
    CHECK(rendered == WRITE_AHEAD, "S3: o serviço volta a encher a folga (%llu)", (unsigned long long)rendered);
    CHECK(pool_n == 2 * (65536 * 4 + 4096), "S3: nenhum buffer novo (%zu bytes de DMA)", pool_n);

    /* S3 com mudo: o mudo volta */
    ac97_set_mute(true);
    ac97_pm.suspend(3);
    codec_defaults();
    nam[NAM_MASTER / 2] = 0;
    ac97_pm.resume(3);
    CHECK(nam[NAM_MASTER / 2] == 0x8000 && nam[NAM_HEADPHONE / 2] == 0x8000 && A.running, "S3 com mudo: volta mudo");
    ac97_set_mute(false);

    /* codec que não volta: o driver fica parado, sem travar */
    ac97_pm.suspend(3);
    codec_ready = false;
    ac97_pm.resume(3);
    CHECK(!A.running && strstr(logbuf, "AC97: codec não voltou do S3"), "codec que não volta: driver parado e avisado");
    rendered = 0;
    ac97_service();
    CHECK(rendered == 0, "driver parado não pede amostras");

    if (fails) { printf("ac97: %d de %d verificações FALHARAM\n", fails, checks); return 1; }
    printf("ac97: ok (%d verificações)\n", checks);
    return 0;
}
