/* mOS — teste de host de kernel/dev/hda.c com um controlador HD Audio e um codec emulados.
 *
 *   cc -O1 -g -fsanitize=address,undefined -DMOS_HOST_TEST -Itools/hda_host tools/hda_host.c -o /tmp/hda && /tmp/hda
 *
 * O controlador emula o que o driver usa: GCTL/STATESTS, CORB/RIRB pela memória de DMA (ou só a interface imediata,
 * com o CORB mudo), os descritores de stream e o LPIB, que o teste move. O codec é uma árvore de widgets no estilo
 * dos Realtek de notebook (ALC269: DACs 0x02/0x03, misturadores 0x0c/0x0d na frente dos pinos, loopback 0x0b,
 * misturadores de captura 0x22/0x23 na frente dos ADCs 0x09/0x08), montada à mão a partir do formato do
 * /proc/asound/cardN/codec#N: não é um dump do PC alvo. Uma segunda árvore é a de um desktop (saída de linha
 * atrás, fone na frente, sem alto-falante).
 *
 * Confere: caminhos de saída e de captura, ganhos e conexões escritos no codec, o stream de saída, a folga do anel
 * (write-ahead e underrun), mudo, e a troca pelos jacks: fone plugado desliga o alto-falante, microfone plugado
 * passa na frente do interno, só com duas leituras iguais seguidas, pinos sem detecção não trocam e um codec que
 * para de responder ao pin sense desliga a consulta. */
#include <stdlib.h>
#include <stdarg.h>
#include "kernel.h"

/* ------------------------------------------------------------------ o que o hda.c pede de fora */
static u64 ticks = 1000;
u64 timer_ticks(void) { return ticks++; }
static bool quiet = true;
static char logbuf[1 << 16];
static usize logn;
void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char tmp[512];
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n > 0 && logn + (usize)n < sizeof logbuf) { memcpy(logbuf + logn, tmp, (usize)n); logn += (usize)n; logbuf[logn] = 0; }
    if (!quiet) fputs(tmp, stdout);
}
static void *allocs[64];
static int nallocs;
void *dma_alloc(usize n, u64 *phys) {
    void *p = aligned_alloc(4096, (n + 4095) & ~(usize)4095);
    if (!p) return NULL;
    memset(p, 0, n);
    if (nallocs < 64) allocs[nallocs++] = p;
    *phys = (u64)(uptr)p;
    return p;
}
void vmm_map_mmio(u64 phys, u64 n) { (void)phys; (void)n; }
static pci_dev_t pdev = {0, 0x14, 2, 0x1022, 0x15e3, 4, 3, 0, 0, {0xFEB00000u}};
static u32 pcfg[64];
u64 pci_bar_addr(pci_dev_t *d, int i) { return i == 0 ? d->bar[0] : 0; }
void pci_enable_bus_master(pci_dev_t *d) { (void)d; }
u32 pci_read(pci_dev_t *d, u32 off) { (void)d; return pcfg[(off / 4) & 63]; }
void pci_write(pci_dev_t *d, u32 off, u32 v) { (void)d; pcfg[(off / 4) & 63] = v; }
pci_dev_t *pci_find_class(u8 cls, u8 sub, int idx) { return cls == 4 && sub == 3 && idx == 0 ? &pdev : NULL; }
void acp_init(void) {}
bool hdmi_audio_probe(bool primary) { (void)primary; return false; }
void hdmi_audio_mirror(const short *ring, unsigned ring_frames, unsigned final) { (void)ring; (void)ring_frames; (void)final; }
void hdmi_audio_service(void) {}
void hdmi_audio_set_mute(bool mute) { (void)mute; }
const char *hdmi_audio_name(void) { return "-"; }
static u64 rendered, captured;
void snd_render(short *dst, unsigned frames) { memset(dst, 0x11, (usize)frames * 4); rendered += frames; }
bool snd_late_pending(void) { return false; }
void snd_render_late(short *dst, unsigned frames) { (void)dst; (void)frames; }
void snd_late_done(void) {}
void snd_capture(const short *stereo, unsigned frames) { (void)stereo; captured += frames; }

#include "../kernel/dev/hda.c"
void pm_register(const pm_ops_t *ops) { (void)ops; }

/* ------------------------------------------------------------------ codec emulado */
typedef struct {
    u32 caps, pincap, cfg, inamp, outamp, pcm;
    u8  nconn, conn[16];
    u8  consel, pinctl, eapd, power, stream;
    u16 fmt;
    u16 aout[2], ain[16][2];     /* [canal]: bit 7 mudo, 6..0 ganho */
    bool here;                   /* jack ocupado */
    int  sense_reads, sense_exec;
    bool sense_dead;             /* não responde ao pin sense */
} enode_t;
static enode_t N[0x30];
static int nverbs;
static bool sense_mute_all;      /* qualquer F09 fica sem resposta */

static u32 node_param(u8 nid, u8 p) {
    if (nid == 0) {
        if (p == P_VENDOR) return 0x10ec0269;
        if (p == P_REV) return 0x00100202;
        if (p == P_NODES) return (1u << 16) | 1;
        return 0;
    }
    if (nid == 1) {
        if (p == P_FGTYPE) return 1;
        if (p == P_NODES) return (0x02u << 16) | 0x22;
        if (p == P_PCM) return (1u << 17) | (1u << 6) | (1u << 5);
        if (p == P_OUTAMP || p == P_INAMP) return 0;
        return 0;
    }
    if (nid >= 0x30) return 0;
    enode_t *e = &N[nid];
    switch (p) {
    case P_WCAPS:  return e->caps;
    case P_PINCAP: return e->pincap;
    case P_CONLEN: return e->nconn;
    case P_INAMP:  return e->inamp;
    case P_OUTAMP: return e->outamp;
    case P_PCM:    return e->pcm;
    default:       return 0;
    }
}

/* devolve false = sem resposta */
static bool codec_verb(u32 cmd, u32 *resp) {
    nverbs++;
    u8 cad = cmd >> 28, nid = (cmd >> 20) & 0x7F;
    *resp = 0;
    if (cad != 0) return false;
    u32 v12 = (cmd >> 8) & 0xFFF;
    u8 data = cmd & 0xFF;
    enode_t *e = nid < 0x30 ? &N[nid] : &N[0];
    if ((v12 >> 8) == 0xF || (v12 >> 8) == 0x7) {
        switch (v12) {
        case 0xF00: *resp = node_param(nid, data); break;
        case 0xF01: *resp = e->consel; break;
        case 0x701: e->consel = data; break;
        case 0xF02: for (int j = 0; j < 4 && data + j < e->nconn; j++) *resp |= (u32)e->conn[data + j] << (j * 8); break;
        case 0x705: e->power = data; break;
        case 0x706: e->stream = data; break;
        case 0x707: e->pinctl = data; break;
        case 0x70C: e->eapd = data; break;
        case 0xF1C: *resp = e->cfg; break;
        case 0x709: e->sense_exec++; break;
        case 0xF09:
            if (sense_mute_all || e->sense_dead) return false;
            e->sense_reads++;
            *resp = e->here ? 0x80000000u : 0;
            break;
        default: break;
        }
        return true;
    }
    u8 v4 = (cmd >> 16) & 0xF;
    u16 pl = cmd & 0xFFFF;
    if (v4 == 2) e->fmt = pl;
    else if (v4 == 3) {
        u16 val = pl & 0xFF;
        int ix = (pl >> 8) & 15;
        for (int ch = 0; ch < 2; ch++) {
            if (!(pl & (ch ? 0x1000 : 0x2000))) continue;
            if (pl & 0x8000) e->aout[ch] = val;
            if (pl & 0x4000) e->ain[ix][ch] = val;
        }
    }
    return true;
}

/* ------------------------------------------------------------------ controlador emulado */
static u8 regs[0x4000];
static bool corb_mute;           /* o CORB não anda: o driver tem de cair para a interface imediata */
static u32 corb_rp, rirb_wp;
static u32 rd(u32 o, int w) { u32 v = 0; memcpy(&v, regs + o, (usize)w / 8); return v; }
static void wr(u32 o, u32 v, int w) { memcpy(regs + o, &v, (usize)w / 8); }
u32 emu_read(u32 off, int width) { return off + width / 8 <= sizeof regs ? rd(off, width) : 0xFFFFFFFFu; }
static u32 *ptr32(u32 lo, u32 hi) { return (u32 *)(uptr)(((u64)hi << 32) | lo); }
static void corb_run(void) {
    u32 wp = rd(CORBWP, 16) & 0xFF;
    u32 *corb = ptr32(rd(CORBLBASE, 32), rd(CORBUBASE, 32));
    u32 *rirb = ptr32(rd(RIRBLBASE, 32), rd(RIRBUBASE, 32));
    while (corb_rp != wp) {
        corb_rp = (corb_rp + 1) & 0xFF;
        u32 r;
        if (!codec_verb(corb[corb_rp], &r)) continue;       /* sem resposta: o RIRB não anda */
        rirb_wp = (rirb_wp + 1) & 0xFF;
        rirb[rirb_wp * 2] = r;
        rirb[rirb_wp * 2 + 1] = 0;
        wr(RIRBWP, rirb_wp, 16);
        regs[RIRBSTS] |= 1;
    }
    wr(CORBRP, corb_rp, 16);
}
void emu_write(u32 off, u32 v, int width) {
    if (off + width / 8 > sizeof regs) return;
    switch (off) {
    case GCTL: wr(GCTL, v, 32); if (v & 1) wr(STATESTS, 1, 16); return;
    case STATESTS: wr(STATESTS, rd(STATESTS, 16) & ~v, 16); return;
    case RIRBSTS: regs[RIRBSTS] &= (u8)~v; return;
    case CORBRP: if (v & 0x8000) corb_rp = 0; wr(CORBRP, v & 0x8000, 16); return;
    case RIRBWP: if (v & 0x8000) { rirb_wp = 0; wr(RIRBWP, 0, 16); } return;
    case CORBWP: wr(CORBWP, v, 16); if (!corb_mute && (regs[CORBCTL] & 2)) corb_run(); return;
    case ICIS: {
        u16 st = (u16)rd(ICIS, 16);
        if (v & 2) st &= ~2;
        if (v & 1) {
            u32 r;
            if (codec_verb(rd(ICOI, 32), &r)) { wr(ICII, r, 32); st |= 2; }
        }
        wr(ICIS, st & ~1u, 16);
        return;
    }
    default: break;
    }
    if (off >= SD_BASE && off < SD_BASE + 30 * 0x20 && (off - SD_BASE) % 0x20 == SD_STS && width == 8) { regs[off] &= (u8)~v; return; }
    wr(off, v, width);
}

/* ------------------------------------------------------------------ árvores */
#define WC(t) ((u32)(t) << 20)
#define CAP_STEREO 1u
#define CAP_INAMP  (1u << 1)
#define CAP_OUTAMP (1u << 2)
#define CAP_AMPOVR (1u << 3)     /* capacidades de amplificador próprias (senão valem as do AFG) */
#define CAP_CONN   (1u << 8)
#define CAP_POWER  (1u << 10)
#define PC_TRIG    (1u << 1)
#define PC_PRES    (1u << 2)
#define PC_HP      (1u << 3)
#define PC_OUT     (1u << 4)
#define PC_IN      (1u << 5)
#define PC_VREF50  (1u << 9)
#define PC_VREF80  (1u << 11)
#define PC_EAPD    (1u << 16)
static void conns(u8 nid, int n, ...) {
    va_list ap;
    va_start(ap, n);
    N[nid].nconn = (u8)n;
    for (int i = 0; i < n; i++) N[nid].conn[i] = (u8)va_arg(ap, int);
    va_end(ap);
}
static void pin(u8 nid, u32 cfg, u32 pincap, bool inamp) {
    N[nid].caps = WC(WT_PIN) | CAP_STEREO | CAP_OUTAMP | CAP_CONN | CAP_AMPOVR | (inamp ? CAP_INAMP : 0);
    N[nid].cfg = cfg;
    N[nid].pincap = pincap;
    N[nid].outamp = 0x80000000u;                          /* só mudo */
    N[nid].inamp = 0x00270300u;                           /* boost de 0..3 passos de 10 dB */
}
static void tree_common(void) {
    memset(N, 0, sizeof N);
    for (int i = 2; i < 0x24; i++) N[i].caps = WC(WT_VENDOR);
    for (int d = 2; d <= 3; d++) { N[d].caps = WC(WT_OUT) | CAP_STEREO | CAP_OUTAMP | CAP_POWER | CAP_AMPOVR; N[d].outamp = 0x00025757; }
    N[0x08].caps = N[0x09].caps = WC(WT_IN) | CAP_STEREO | CAP_INAMP | CAP_CONN | CAP_AMPOVR;
    N[0x08].inamp = N[0x09].inamp = 0x80023f17;
    conns(0x08, 1, 0x23);
    conns(0x09, 1, 0x22);
    N[0x0b].caps = WC(WT_MIX) | CAP_STEREO | CAP_INAMP | CAP_CONN | CAP_AMPOVR;
    N[0x0b].inamp = 0x80051f17;
    conns(0x0b, 5, 0x18, 0x19, 0x1a, 0x1b, 0x1d);
    N[0x0c].caps = N[0x0d].caps = WC(WT_MIX) | CAP_STEREO | CAP_INAMP | CAP_CONN | CAP_AMPOVR;
    N[0x0c].inamp = N[0x0d].inamp = 0x80000000u;
    conns(0x0c, 2, 0x02, 0x0b);
    conns(0x0d, 2, 0x03, 0x0b);
    N[0x22].caps = N[0x23].caps = WC(WT_MIX) | CAP_STEREO | CAP_INAMP | CAP_CONN | CAP_AMPOVR;
    N[0x22].inamp = N[0x23].inamp = 0x80000000u;
    conns(0x22, 7, 0x18, 0x19, 0x1a, 0x1b, 0x1d, 0x0b, 0x12);
    conns(0x23, 7, 0x18, 0x19, 0x1a, 0x1b, 0x1d, 0x0b, 0x12);
    for (int p = 0x19; p <= 0x1b; p++) { pin((u8)p, 0x411111f0, PC_IN | PC_OUT | PC_PRES, true); conns((u8)p, 2, 0x0c, 0x0d); }
    pin(0x1d, 0x411111f0, PC_IN, false);                       /* bipe da placa, sem conexão física */
    N[0x12].caps = WC(WT_PIN) | CAP_STEREO;
    N[0x12].cfg = 0x90a60140;                                  /* microfone digital fixo */
    N[0x12].pincap = PC_IN;
}
/* notebook: alto-falante fixo 0x14, fone 0x15 (jack), microfone 0x18 (jack) e o interno 0x12 */
static void tree_notebook(u32 hp_cfg) {
    tree_common();
    pin(0x14, 0x90170110, PC_OUT | PC_PRES | PC_EAPD, false);
    conns(0x14, 2, 0x0c, 0x0d);
    pin(0x15, hp_cfg, PC_OUT | PC_HP | PC_PRES | PC_EAPD, false);
    conns(0x15, 2, 0x0c, 0x0d);
    pin(0x18, 0x03a11030, PC_IN | PC_OUT | PC_PRES | PC_VREF50 | PC_VREF80, true);
    conns(0x18, 2, 0x0c, 0x0d);
}
/* desktop: saída de linha 0x14 atrás (jack), fone 0x1b na frente (jack, Trigger Required), microfone 0x18 */
static void tree_desktop(void) {
    tree_common();
    pin(0x14, 0x01014010, PC_OUT | PC_PRES | PC_EAPD, false);
    conns(0x14, 2, 0x0c, 0x0d);
    pin(0x15, 0x411111f0, PC_OUT | PC_PRES, false);
    conns(0x15, 2, 0x0c, 0x0d);
    pin(0x1b, 0x02214020, PC_OUT | PC_HP | PC_PRES | PC_TRIG, false);
    conns(0x1b, 2, 0x0c, 0x0d);
    pin(0x18, 0x01a19030, PC_IN | PC_PRES | PC_VREF80, true);
    conns(0x18, 2, 0x0c, 0x0d);
    N[0x12].cfg = 0x411111f0;                                  /* sem microfone interno */
}

/* ------------------------------------------------------------------ verificação */
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void reset_world(bool mute_corb) {
    for (int i = 0; i < nallocs; i++) free(allocs[i]);
    nallocs = 0;
    memset(dcache, 0, sizeof dcache);
    dci = 0;
    memset(regs, 0, sizeof regs);
    wr(GCAP, 0x4401, 16);                                      /* 4 saídas, 4 entradas, 64 bits */
    regs[VMAJ] = 1;
    regs[CORBSIZE] = 0x42;
    regs[RIRBSIZE] = 0x42;
    corb_mute = mute_corb;
    corb_rp = rirb_wp = 0;
    memset(pcfg, 0, sizeof pcfg);
    g_hdmi_primary = false;
    g_muted = false;
    sense_mute_all = false;
    logn = 0;
    logbuf[0] = 0;
    rendered = captured = 0;
}
static bool probe(void) {
    char name[96];
    bool ok = hda_probe(name, sizeof name);
    return ok && strstr(name, "10ec:0269");
}
/* duas consultas dos jacks (a troca exige a mesma leitura duas vezes) */
static void poll_once(void) { ticks += JACK_POLL_MS + 1; hda_service(); }
static void poll2(void) { poll_once(); poll_once(); }
static bool unmuted(u16 a) { return !(a & 0x80); }

static void test_notebook(bool mute_corb) {
    const char *modo = mute_corb ? "imediata" : "CORB";
    reset_world(mute_corb);
    tree_notebook(0x0221101f);
    CHECK(probe(), "[%s] a sonda acha o codec 10ec:0269", modo);
    CHECK(H.immediate == mute_corb, "[%s] interface de comandos: immediate=%d", modo, H.immediate);
    CHECK((pcfg[0x40 / 4] >> 16 & 7) == 2, "[%s] snoop do FCH AMD no byte 0x42", modo);
    CHECK(H.noutpins == 2 && H.outpins[0] == 0x14 && H.outpins[1] == 0x15, "[%s] pinos de saída 0x14 e 0x15 (n=%d)", modo, H.noutpins);
    CHECK(H.ndacs == 1 && H.dacs[0] == 0x02, "[%s] um DAC compartilhado, 0x02 (n=%d, 0x%02x)", modo, H.ndacs, H.dacs[0]);
    CHECK(N[0x14].pinctl == 0x40 && N[0x15].pinctl == 0xC0, "[%s] pinctl alto-falante 0x%02x, fone 0x%02x (HP)", modo, N[0x14].pinctl, N[0x15].pinctl);
    CHECK(N[0x14].eapd == 2 && N[0x15].eapd == 2, "[%s] EAPD ligado", modo);
    CHECK(N[0x14].consel == 0 && N[0x15].consel == 0, "[%s] pinos selecionam o misturador 0x0c", modo);
    CHECK(unmuted(N[0x0c].ain[0][0]) && !unmuted(N[0x0c].ain[1][0]), "[%s] 0x0c: DAC desmutado, loopback 0x0b mudo", modo);
    CHECK(N[0x02].aout[0] == 0x57 && N[0x02].aout[1] == 0x57, "[%s] DAC em 0 dB (0x%02x)", modo, N[0x02].aout[0]);
    CHECK(N[0x02].stream == 0x10 && N[0x02].fmt == FMT_48K_16_2, "[%s] DAC no stream 1, 48 kHz 16 bits estéreo", modo);
    CHECK(H.sd == SD_BASE + 4 * 0x20 && (regs[H.sd + SD_CTL] & 2) && (regs[H.sd + SD_CTL + 2] >> 4) == 1, "[%s] stream de saída rodando com tag 1", modo);
    CHECK(rd(H.sd + SD_CBL, 32) == RING_BYTES && rd(H.sd + SD_LVI, 16) == NBDL - 1, "[%s] CBL e LVI do anel", modo);
    CHECK(hda_output_port() == HDA_PORT_ALTO && !strcmp(hda_output_port_name(), "Alto-falantes internos"), "[%s] saída: %s", modo, hda_output_port_name());
    /* captura: microfone interno pelo caminho direto 0x12 -> 0x22 -> 0x09 */
    CHECK(H.in_running && H.in_pin == 0x12 && H.in_adc == 0x09, "[%s] captura no interno 0x12, ADC 0x09 (pino 0x%02x, ADC 0x%02x)", modo, H.in_pin, H.in_adc);
    CHECK(!strcmp(hda_input_name(), "Microfone interno"), "[%s] nome da entrada: %s", modo, hda_input_name());
    CHECK(N[0x09].stream == 0x20 && N[0x09].fmt == FMT_48K_16_2, "[%s] ADC no stream 2", modo);
    CHECK(unmuted(N[0x22].ain[6][0]) && !unmuted(N[0x22].ain[0][0]) && !unmuted(N[0x22].ain[5][0]), "[%s] 0x22: só a entrada 0x12 aberta", modo);
    CHECK(N[0x09].ain[0][0] == 0x17 && N[0x09].ain[0][1] == 0x17, "[%s] entrada do ADC em 0 dB (0x%02x)", modo, N[0x09].ain[0][0]);
    CHECK(H.jack_out && H.jack_in && H.in_ncand == 2, "[%s] jacks de saída e de entrada consultados (cand=%d)", modo, H.in_ncand);

    /* stream de saída: folga inicial de 200 ms à frente do DMA */
    rendered = 0;
    wr(H.sd + SD_LPIB, 0, 32);
    hda_service();
    CHECK(rendered == WRITE_AHEAD, "[%s] primeiro serviço escreve %u quadros (%llu)", modo, WRITE_AHEAD, (unsigned long long)rendered);
    wr(H.sd + SD_LPIB, 4800 * 4, 32);
    rendered = 0;
    hda_service();
    CHECK(rendered == 4800, "[%s] o DMA andou 4800 quadros e o serviço repõe 4800 (%llu)", modo, (unsigned long long)rendered);
    wr(H.sd + SD_LPIB, 40000 * 4, 32);                         /* o laço principal travou: o DMA passou a escrita */
    rendered = 0;
    hda_service();
    CHECK(H.underruns == 1 && H.ahead_target == WRITE_AHEAD + AHEAD_STEP, "[%s] underrun aumenta a folga para %u", modo, H.ahead_target);
    CHECK(H.wpos == ((40000 + H.ahead_target) & RING_MASK), "[%s] escrita ressincronizada à frente do DMA", modo);

    /* fone plugado: a primeira leitura não troca, a segunda desliga o alto-falante */
    N[0x15].here = true;
    poll_once();
    CHECK(N[0x14].pinctl == 0x40 && hda_output_port() == HDA_PORT_ALTO, "[%s] uma leitura só não troca a saída", modo);
    poll_once();
    CHECK(N[0x14].pinctl == 0 && N[0x15].pinctl == 0xC0, "[%s] fone plugado: alto-falante 0x%02x, fone 0x%02x", modo, N[0x14].pinctl, N[0x15].pinctl);
    CHECK(hda_output_port() == HDA_PORT_FONE && !strcmp(hda_output_port_name(), "Fones de ouvido"), "[%s] saída: %s", modo, hda_output_port_name());
    CHECK(strstr(logbuf, "HDA: saída -> Fones de ouvido") != NULL, "[%s] o log diz a troca", modo);
    int v0 = nverbs;
    ticks += 10;
    hda_service();
    CHECK(nverbs == v0, "[%s] sem consulta antes de %u ms (%d verbos)", modo, JACK_POLL_MS, nverbs - v0);
    /* fone sai num tique e volta no seguinte: nada muda */
    N[0x15].here = false;
    poll_once();
    N[0x15].here = true;
    poll_once();
    poll_once();
    CHECK(N[0x14].pinctl == 0 && hda_output_port() == HDA_PORT_FONE, "[%s] mau contato de um tique não religa o alto-falante", modo);
    /* mudo e jack são independentes */
    hda_set_mute(true);
    CHECK((N[0x14].aout[0] & 0x80) && (N[0x15].aout[0] & 0x80) && (N[0x02].aout[0] & 0x80), "[%s] mudo nos pinos e no DAC", modo);
    N[0x15].here = false;
    poll2();
    CHECK(N[0x14].pinctl == 0x40 && hda_output_port() == HDA_PORT_ALTO, "[%s] fone tirado: alto-falante de volta (0x%02x)", modo, N[0x14].pinctl);
    CHECK((N[0x14].aout[0] & 0x80), "[%s] a troca não desfaz o mudo", modo);
    hda_set_mute(false);
    CHECK(!(N[0x14].aout[0] & 0x80) && N[0x02].aout[0] == 0x57, "[%s] sem mudo volta a 0 dB", modo);

    /* microfone plugado no jack: passa na frente do interno, no mesmo ADC */
    N[0x18].here = true;
    poll_once();
    CHECK(H.in_pin == 0x12, "[%s] uma leitura só não troca a entrada", modo);
    poll_once();
    CHECK(H.in_pin == 0x18 && H.in_adc == 0x09 && !strcmp(hda_input_name(), "Microfone"), "[%s] entrada no jack 0x18 (pino 0x%02x, %s)", modo, H.in_pin, hda_input_name());
    CHECK(N[0x18].pinctl == (0x20 | 4) && N[0x12].pinctl == 0, "[%s] pinctl do microfone 0x%02x (VREF 80%%), interno 0x%02x", modo, N[0x18].pinctl, N[0x12].pinctl);
    CHECK(unmuted(N[0x22].ain[0][0]) && !unmuted(N[0x22].ain[6][0]), "[%s] 0x22: entrada 0x18 aberta, 0x12 fechada", modo);
    CHECK((N[0x18].ain[0][0] & 0x7F) == 2, "[%s] boost de +20 dB no pino (passo %u)", modo, N[0x18].ain[0][0] & 0x7F);
    CHECK(N[0x09].stream == 0x20 && N[0x08].stream == 0, "[%s] o mesmo ADC continua no stream 2", modo);
    N[0x18].here = false;
    poll2();
    CHECK(H.in_pin == 0x12 && !strcmp(hda_input_name(), "Microfone interno") && unmuted(N[0x22].ain[6][0]), "[%s] microfone tirado: volta ao interno", modo);
    /* com o fone plugado o alto-falante continua desligado depois de um S3 (a sonda relê os jacks) */
    N[0x15].here = true;
    hda_pm.suspend(3);
    hda_pm.resume(3);
    CHECK(H.running && N[0x14].pinctl == 0 && hda_output_port() == HDA_PORT_FONE, "[%s] volta do S3 com o fone plugado: alto-falante desligado", modo);
}

static void test_boot_plugged(void) {
    reset_world(false);
    tree_notebook(0x0221101f);
    N[0x15].here = true;
    N[0x18].here = true;
    CHECK(probe(), "boot com fone e microfone plugados: sonda");
    CHECK(N[0x14].pinctl == 0 && N[0x15].pinctl == 0xC0 && hda_output_port() == HDA_PORT_FONE, "boot com fone: alto-falante já desligado");
    CHECK(H.in_pin == 0x18, "boot com microfone: entrada no jack (0x%02x)", H.in_pin);
}

static void test_sem_deteccao(void) {
    reset_world(false);
    tree_notebook(0x0221111f);                                 /* Misc bit 0: jack detect override */
    CHECK(probe(), "fone sem detecção: sonda");
    CHECK(!H.out_jack[1], "fone com override na configuração padrão não é consultado");
    N[0x15].here = true;
    poll2();
    CHECK(N[0x14].pinctl == 0x40 && N[0x15].pinctl == 0xC0 && hda_output_port() == HDA_PORT_ALTO, "sem detecção: os dois tocam, saída %s", hda_output_port_name());
    CHECK(N[0x15].sense_reads == 0, "sem detecção: nenhum pin sense no fone (%d)", N[0x15].sense_reads);
}

static void test_desktop(void) {
    reset_world(false);
    tree_desktop();
    CHECK(probe(), "desktop: sonda");
    CHECK(H.noutpins == 2 && H.outpins[0] == 0x14 && H.outpins[1] == 0x1b, "desktop: linha 0x14 e fone 0x1b (n=%d)", H.noutpins);
    CHECK(hda_output_port() == HDA_PORT_LINHA, "desktop: saída %s", hda_output_port_name());
    N[0x1b].here = true;
    poll2();
    CHECK(N[0x14].pinctl == 0 && N[0x1b].pinctl == 0xC0 && hda_output_port() == HDA_PORT_FONE, "desktop: fone da frente desliga a linha de trás");
    CHECK(N[0x1b].sense_exec >= 2, "desktop: Trigger Required dispara o pin sense antes de ler (%d)", N[0x1b].sense_exec);
    N[0x1b].here = false;
    poll2();
    CHECK(N[0x14].pinctl == 0x40 && hda_output_port() == HDA_PORT_LINHA, "desktop: sem fone a linha volta");
    CHECK(H.in_pin == 0x18 && !H.jack_in, "desktop: um só microfone, sem troca de entrada");
}

static void test_sense_mudo(void) {
    reset_world(true);
    tree_notebook(0x0221101f);
    CHECK(probe(), "pin sense mudo: sonda");
    sense_mute_all = true;
    for (int i = 0; i < 4; i++) poll_once();
    CHECK(H.jack_off && strstr(logbuf, "detecção dos jacks desligada"), "codec sem resposta ao pin sense: consulta desligada");
    CHECK(!H.dead && H.running, "o resto do driver segue vivo");
    int v0 = nverbs;
    poll_once();
    CHECK(nverbs == v0, "consulta desligada não manda mais verbos");
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "-v")) quiet = false;
    test_notebook(false);
    test_notebook(true);
    test_boot_plugged();
    test_sem_deteccao();
    test_desktop();
    test_sense_mudo();
    if (fails) { printf("hda: %d de %d verificações FALHARAM\n", fails, checks); return 1; }
    printf("hda: ok (%d verificações)\n", checks);
    return 0;
}
