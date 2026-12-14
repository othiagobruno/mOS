/*
 * mOS — pilha 802.11 de estação (softMAC): varredura ativa/passiva, autenticação aberta e SAE (WPA3-Pessoal,
 * caçar e bicar e hash-to-element), associação com HT/VHT e WMM, handshake de 4 vias (WPA2-PSK, PSK-SHA256
 * e SAE) e de grupo, CCMP, PMF/802.11w (gestão cifrada, BIP-CMAC-128 nos quadros de difusão e SA Query),
 * Block Ack com reordenação, A-MSDU, economia de energia pelo rádio e conversão 802.11 <-> Ethernet.
 * A interface aparece para a pilha IP como mais uma placa de rede (netdev_t "wlan0").
 */
#include "wifi.h"
#include "net.h"

#define MAX_NETS     32
#define DWELL_MS     110
#define PASSIVE_DWELL_MS 130   /* um intervalo de beacon padrão (102,4 ms) com folga */
#define STEP_TIMEOUT 600
#define RXQ          64
#define MAXF         4096      /* maior MPDU aceito: 3895 (VHT, o que anunciamos) com folga */
#define BA_WIN       64
#define BA_TIMEOUT   100       /* ms que um quadro espera pelo buraco antes da reordenação desistir */
#define SAQ_RETRY    201       /* dot11AssociationSAQueryRetryTimeout (TU ~ ms) */
#define SAQ_MAX      1000      /* dot11AssociationSAQueryMaximumTimeout */
#define PS_IDLE_MS   5000      /* sem tráfego por este tempo: o rádio entra em economia de energia */
#define LOSS_MS      8000      /* sem ouvir o AP (beacon ou qualquer quadro) por este tempo: enlace perdido */
#define MAX_REJOIN   3         /* tentativas seguidas de voltar à rede depois de perder o enlace */

static const u8 BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static const u8 OUI_RSN[3] = {0x00, 0x0F, 0xAC};
static const u8 OUI_MS[3] = {0x00, 0x50, 0xF2};
static const u8 LLC_EAPOL[8] = {0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x88, 0x8E};

/* AKM que o AP oferece (bits) */
#define AKM_PSK    0x01        /* 00-0F-AC:2 */
#define AKM_PSK256 0x02        /* 00-0F-AC:6 */
#define AKM_SAE    0x04        /* 00-0F-AC:8 */

/* o que a varredura aprendeu de cada BSS, além do wifi_network_t público */
typedef struct {
    u8   akm;
    bool rsn, pair_ccmp;
    u8   group;                /* suíte de grupo (4 = CCMP) */
    bool mfpc, mfpr, bip;      /* PMF capaz/obrigatório; BIP-CMAC-128 como cifra de gestão */
    bool h2e;                  /* RSNXE: SAE hash-to-element */
    bool wmm, ht, vht;
    u16  ht_cap;
    u8   ht_mcs, ht_sec;       /* MCS 0-7 que o AP recebe; deslocamento do secundário (1 acima, 3 abaixo) */
    bool ht_any_width;
    u32  vht_cap;
    u16  vht_mcs;
    u8   vht_width, vht_seg0;
    u16  legacy, beacon_int;
    u8   dtim;
} bss_x_t;

static wifi_radio_t *radio;
static bool enabled = true;
static int state = WIFI_OFF;
static char err[96];

/* ---- varredura */
static wifi_network_t nets[MAX_NETS];
static bss_x_t netx[MAX_NETS];
static int nnets;
static int scan_ch, scan_list[48], scan_nch;
static u64 scan_until;
static u32 scan_seq;          /* varreduras concluídas (CoreWLAN: scanForNetworks espera este número mudar) */

/* ---- conexão */
static wifi_network_t target;
static bss_x_t tgt;
static int akm;               /* AKM em uso: 0 aberta, 2 PSK, 6 PSK-SHA256, 8 SAE */
static bool pmf, qos, use_ht, use_vht, psk_fallback, bss_sent;
static u8 pmk[32], psk_pmk[32], ptk[48], gtk[32], snonce[32], anonce[32], igtk[16];
static int gtk_id, gtk_len, igtk_id;
static bool keys_ok, gtk_ok, igtk_ok;
static u64 tx_pn, rx_pn_pair[17], rx_pn_group, rx_pn_mgmt, rx_ipn, replay;
static u16 seqno, aid, last_seq[17];
static u64 step_at;
static int tries;
static char want_ssid[33], want_pass[64], sae_pass[128];
static bool have_psk, rejoining;
static int rejoins;
static u64 last_seen;
static wifi_bss_t bssinfo;

/* ---- SAE */
static sae_t sae;
static int sae_stage;         /* 0 nada, 1 commit enviado, 2 confirm enviado */
static bool sae_pwe_ok;
static u8 sae_token[64];
static int sae_token_len;

/* ---- Block Ack (reordenação por TID) */
typedef struct {
    bool on;
    u16  head, win;
    u8  *f[BA_WIN];
    u16  len[BA_WIN];
    u64  at[BA_WIN];
    int  held;
} ba_t;
static ba_t ba[8];

/* ---- SA Query (PMF) e economia de energia */
static bool saq_on;
static u8 saq_id[2];
static u64 saq_deadline, saq_next;
static bool ps_on;
static u64 last_traffic;

/* ---- dados recebidos já convertidos para Ethernet */
static u8 *rxq[RXQ];
static u16 rxq_len[RXQ];
static int rxq_h, rxq_t;

#define KCK (ptk)
#define KEK (ptk + 16)
#define TK  (ptk + 32)

static void ba_reset_all(void);
static void put16le(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static u16 get16le(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static u16 get16be(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }
static u32 get32le(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static u64 get48le(const u8 *p) { u64 v = 0; for (int i = 5; i >= 0; i--) v = v << 8 | p[i]; return v; }
static void rnd(u8 *p, int n) { for (int i = 0; i < n; i++) p[i] = (u8)(rand32() ^ (u32)(rdtsc() >> (i & 7))); }

static void sae_clear(void) {
    memset(&sae, 0, sizeof sae);
    sae_pwe_ok = false;
}

static void forget_secrets(void) {
    memset(sae_pass, 0, sizeof sae_pass);
    memset(psk_pmk, 0, sizeof psk_pmk);
    have_psk = false;
    sae_clear();
}

static void link_down(void) {
    keys_ok = gtk_ok = igtk_ok = false;
    saq_on = false;
    ps_on = false;
    ba_reset_all();
    if (bss_sent && radio && radio->bss) radio->bss(radio, NULL);
    bss_sent = false;
}

static void fail(const char *why) {
    snprintf(err, sizeof err, "%s", why);
    kprintf("wifi: %s\n", why);
    state = WIFI_FAILED;
    link_down();
    forget_secrets();
}

/* cabeçalho 802.11 de 24 bytes */
static int hdr(u8 *f, u8 fc0, u8 fc1, const u8 *a1, const u8 *a2, const u8 *a3) {
    f[0] = fc0; f[1] = fc1;
    f[2] = f[3] = 0;
    memcpy(f + 4, a1, 6);
    memcpy(f + 10, a2, 6);
    memcpy(f + 16, a3, 6);
    put16le(f + 22, (u16)(seqno++ << 4));
    return 24;
}

/* ============================================================ CCMP */
static int hdr_len(const u8 *f) {
    int l = 24;
    if ((f[0] & 0x0C) == 0x08 && (f[1] & 3) == 3) l += 6;                    /* A4 (só dados) */
    if ((f[0] & 0x0C) == 0x08 && (f[0] & 0x80)) l += 2;                      /* QoS data */
    return l;
}

/* AAD e nonce do CCMP (802.11-2020 12.5.3.3): nos dados zera os bits 4-6 do subtipo; o nonce leva a
 * prioridade (TID) e, nos quadros de gestão (PMF), o bit Management */
static void ccmp_aad_nonce(const u8 *f, int hl, u64 pn, u8 *aad, int *alen, u8 nonce[13]) {
    bool data = (f[0] & 0x0C) == 0x08, mgmt = (f[0] & 0x0C) == 0;
    bool qos = data && (f[0] & 0x80), a4 = data && (f[1] & 3) == 3;
    aad[0] = data ? f[0] & 0x8F : f[0];
    aad[1] = (f[1] & ~0x38) | 0x40;              /* zera retry/pwrmgt/moredata, liga Protected */
    memcpy(aad + 2, f + 4, 18);                  /* A1 A2 A3 */
    aad[20] = f[22] & 0x0F;                      /* só o número do fragmento */
    aad[21] = 0;
    int n = 22;
    if (a4) { memcpy(aad + n, f + 24, 6); n += 6; }
    u8 tid = 0;
    if (qos) { tid = f[hl - 2] & 0x0F; aad[n++] = tid; aad[n++] = 0; }
    *alen = n;
    nonce[0] = (u8)(tid | (mgmt ? 0x10 : 0));
    memcpy(nonce + 1, f + 10, 6);                /* A2 */
    for (int i = 0; i < 6; i++) nonce[7 + i] = (u8)(pn >> (40 - 8 * i));
}

u16 ccmp_encrypt_frame(const u8 tk[16], u64 pn, int keyid, const u8 *in, u16 len, u8 *out) {
    int hl = hdr_len(in);
    memcpy(out, in, hl);
    out[1] |= 0x40;
    u8 *c = out + hl;
    c[0] = (u8)pn; c[1] = (u8)(pn >> 8); c[2] = 0; c[3] = (u8)(0x20 | keyid << 6);
    c[4] = (u8)(pn >> 16); c[5] = (u8)(pn >> 24); c[6] = (u8)(pn >> 32); c[7] = (u8)(pn >> 40);
    u16 plen = (u16)(len - hl);
    memcpy(out + hl + 8, in + hl, plen);
    u8 aad[32], nonce[13];
    int alen;
    ccmp_aad_nonce(out, hl, pn, aad, &alen, nonce);
    wpa_ccm_encrypt(tk, nonce, aad, (usize)alen, out + hl + 8, plen, out + hl + 8 + plen);
    return (u16)(len + 16);
}

int ccmp_decrypt_frame(const u8 tk[16], const u8 *in, u16 len, u8 *out, u64 *pn_out) {
    int hl = hdr_len(in);
    if (len < hl + 16 || !(in[hl + 3] & 0x20)) return -1;
    const u8 *c = in + hl;
    u64 pn = (u64)c[0] | (u64)c[1] << 8 | (u64)c[4] << 16 | (u64)c[5] << 24 | (u64)c[6] << 32 | (u64)c[7] << 40;
    u16 plen = (u16)(len - hl - 16);
    memcpy(out, in, hl);
    out[1] &= ~0x40;
    memcpy(out + hl, c + 8, plen);
    u8 aad[32], nonce[13];
    int alen;
    ccmp_aad_nonce(in, hl, pn, aad, &alen, nonce);
    if (!wpa_ccm_decrypt(tk, nonce, aad, (usize)alen, out + hl, plen, c + 8 + plen)) return -1;
    if (pn_out) *pn_out = pn;
    return hl + plen;
}

/* BIP-CMAC-128 (12.5.4): MMIE no fim do corpo; MIC = 64 bits do AES-CMAC(IGTK, FC mascarado | A1 A2 A3 | corpo
 * com o MIC zerado). Devolve o tamanho sem o MMIE, ou -1. */
static int bip_check(const u8 *f, int len) {
    if (len < 24 + 18 || !igtk_ok) return -1;
    const u8 *m = f + len - 18;
    if (m[0] != 76 || m[1] != 16 || get16le(m + 2) != igtk_id) return -1;
    u64 ipn = get48le(m + 4);
    if (ipn <= rx_ipn) return -1;                                            /* repetição */
    u8 *b = kmalloc((usize)len);
    if (!b) return -1;
    b[0] = f[0]; b[1] = f[1] & ~0x38;
    memcpy(b + 2, f + 4, 18);
    memcpy(b + 20, f + 24, (usize)(len - 24));
    memset(b + 20 + (len - 24) - 8, 0, 8);
    u8 mic[16];
    aes_cmac(igtk, b, (usize)(len - 4), mic);
    kfree(b);
    if (memcmp(mic, m + 10, 8)) return -1;
    rx_ipn = ipn;
    return len - 18;
}

/* ============================================================ envio */
static bool tx_raw(const u8 *f, u16 len) { return radio && radio->tx(radio, f, len); }

/* ação "robusta" (11.13): protegida quando há PMF. Categorias públicas, HT, VHT, WNM não protegido,
 * autoprotegida e de fabricante ficam de fora */
static bool robust(const u8 *f, int len) {
    u8 st = f[0] >> 4;
    if (st == 10 || st == 12) return true;
    if (st != 13 || len < 25) return false;
    u8 c = f[24] & 0x7F;
    return c != 4 && c != 7 && c != 11 && c != 15 && c != 20 && c != 21 && c != 127;
}

/* quadro de gestão para o AP: cifrado com a TK se o PMF foi negociado e as chaves já existem */
static bool tx_mgmt(const u8 *f, u16 len) {
    if (!(pmf && keys_ok && !(f[4] & 1) && robust(f, len))) return tx_raw(f, len);
    u8 *e = kmalloc(len + 32u);
    bool ok = e && tx_raw(e, ccmp_encrypt_frame(TK, ++tx_pn, 0, f, len, e));
    kfree(e);
    return ok;
}

static void ps_wake(void) {
    last_traffic = timer_ticks();
    if (ps_on && radio && radio->powersave) radio->powersave(radio, false);
    ps_on = false;
}

/* quadro de dados (para o AP), QoS se a rede tem WMM, protegido se já houver chaves */
static bool tx_data(const u8 *dst, const u8 *src, u16 ethertype, const u8 *payload, u16 plen, bool allow_plain) {
    u8 *f = kmalloc(plen + 64u), *e = NULL;
    if (!f) return false;
    ps_wake();
    int n = hdr(f, qos ? 0x88 : 0x08, 0x01, target.bssid, src, dst);       /* data, ToDS */
    if (qos) { f[n++] = 0; f[n++] = 0; }                                   /* TID 0 (melhor esforço), ACK normal */
    static const u8 snap[6] = {0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00};
    memcpy(f + n, snap, 6);
    f[n + 6] = (u8)(ethertype >> 8); f[n + 7] = (u8)ethertype;
    memcpy(f + n + 8, payload, plen);
    u16 len = (u16)(n + 8 + plen);
    bool ok;
    if (keys_ok) {
        e = kmalloc(len + 32u);
        ok = e && tx_raw(e, ccmp_encrypt_frame(TK, ++tx_pn, 0, f, len, e));
    } else ok = allow_plain && tx_raw(f, len);
    kfree(f);
    kfree(e);
    return ok;
}

/* ============================================================ elementos de informação */
static int rsn_ie(u8 *p) {
    int n = 2;
    put16le(p + n, 1); n += 2;                                               /* versão */
    memcpy(p + n, OUI_RSN, 3); p[n + 3] = tgt.group; n += 4;                 /* grupo */
    put16le(p + n, 1); n += 2;
    memcpy(p + n, OUI_RSN, 3); p[n + 3] = 4; n += 4;                         /* par: CCMP */
    put16le(p + n, 1); n += 2;
    memcpy(p + n, OUI_RSN, 3); p[n + 3] = (u8)akm; n += 4;
    /* capacidades: MFPC (bit 7) com PMF, MFPR (bit 6) no SAE. O BIP-CMAC-128 é o padrão: sem suíte de gestão */
    p[n++] = (u8)((pmf ? 0x80 : 0) | (pmf && akm == 8 ? 0x40 : 0));
    p[n++] = 0;
    p[0] = 48; p[1] = (u8)(n - 2);
    return n;
}

static int rsnxe(u8 *p) {                                                    /* SAE hash-to-element */
    if (akm != 8 || !tgt.h2e) return 0;
    p[0] = 244; p[1] = 1; p[2] = 0x20;
    return 3;
}

/* RSN: versão, grupo, pares, AKM, capacidades, PMKID, cifra de gestão. Campos podem acabar antes. */
static void parse_rsn(const u8 *r, int len, bss_x_t *x) {
    const u8 *end = r + len, *q = r + 2;
    x->rsn = true;
    x->group = 4; x->pair_ccmp = true; x->akm = 0;
    if (q + 4 <= end) { x->group = memcmp(q, OUI_RSN, 3) ? 0 : q[3]; q += 4; }
    if (q + 2 <= end) {
        u16 npw = get16le(q); q += 2;
        x->pair_ccmp = false;
        for (int k = 0; k < npw && q + 4 <= end; k++, q += 4) if (!memcmp(q, OUI_RSN, 3) && q[3] == 4) x->pair_ccmp = true;
    }
    if (q + 2 <= end) {
        u16 na = get16le(q); q += 2;
        for (int k = 0; k < na && q + 4 <= end; k++, q += 4) {
            if (memcmp(q, OUI_RSN, 3)) continue;
            if (q[3] == 2) x->akm |= AKM_PSK;
            else if (q[3] == 6) x->akm |= AKM_PSK256;
            else if (q[3] == 8) x->akm |= AKM_SAE;
        }
    }
    x->bip = true;
    if (q + 2 <= end) { u16 caps = get16le(q); q += 2; x->mfpr = caps & 0x40; x->mfpc = caps & 0x80; }
    if (q + 2 <= end) { u16 np = get16le(q); q += 2 + 16 * np; }
    if (q + 4 <= end) x->bip = !memcmp(q, OUI_RSN, 3) && q[3] == 6;
}

static void note_bss(const u8 *f, int len, int rssi) {
    const u8 *bssid = f + 16, *fixed = f + 24, *ies = f + 36;
    int ielen = len - 36;
    if (ielen < 0) return;
    char ssid[33] = "";
    int ch = scan_ch ? scan_list[scan_ch - 1] : 0, ht_primary = 0;
    bss_x_t x;
    memset(&x, 0, sizeof x);
    x.beacon_int = get16le(fixed + 8);
    for (int i = 0; i + 2 <= ielen && i + 2 + ies[i + 1] <= ielen; i += 2 + ies[i + 1]) {
        const u8 *e = ies + i + 2;
        int el = ies[i + 1];
        switch (ies[i]) {
        case 0: if (el <= 32) { memcpy(ssid, e, el); ssid[el] = 0; } break;
        case 1: case 50:
            for (int k = 0; k < el; k++) {
                static const u8 rv[12] = {2, 4, 11, 22, 12, 18, 24, 36, 48, 72, 96, 108};
                for (int b = 0; b < 12; b++) if ((e[k] & 0x7F) == rv[b]) x.legacy |= (u16)(1 << b);
            }
            break;
        case 3: if (el == 1) ch = e[0]; break;
        case 5: if (el >= 2) x.dtim = e[1]; break;
        case 45: if (el >= 26) { x.ht = true; x.ht_cap = get16le(e); x.ht_mcs = e[3]; } break;
        case 61: if (el >= 22) { ht_primary = e[0]; x.ht_sec = e[1] & 3; x.ht_any_width = e[1] & 4; } break;
        case 191: if (el >= 12) { x.vht = true; x.vht_cap = get32le(e); x.vht_mcs = get16le(e + 4); } break;
        case 192: if (el >= 3) { x.vht_width = e[0]; x.vht_seg0 = e[1]; } break;
        case 48: if (el >= 2) parse_rsn(e, el, &x); break;
        case 221: if (el >= 5 && !memcmp(e, OUI_MS, 3) && e[3] == 2 && e[4] <= 1) x.wmm = true; break;
        case 244: if (el >= 1 && (e[0] & 0x20)) x.h2e = true; break;
        }
    }
    if (!ch && ht_primary) ch = ht_primary;
    if (!ssid[0]) return;                        /* rede oculta: ignora por enquanto */
    wifi_network_t *n = NULL;
    for (int i = 0; i < nnets; i++) if (!memcmp(nets[i].bssid, bssid, 6)) n = &nets[i];
    if (!n && nnets < MAX_NETS) n = &nets[nnets++];
    if (!n) return;
    strcpy(n->ssid, ssid);
    memcpy(n->bssid, bssid, 6);
    n->rssi = rssi;
    n->channel = ch;
    bool privacy = get16le(fixed + 10) & 0x10;
    if (!x.rsn) n->security = privacy ? WIFI_SEC_WEP : WIFI_SEC_OPEN;
    else if (x.akm & (AKM_PSK | AKM_PSK256)) n->security = WIFI_SEC_WPA2_PSK;   /* inclusive WPA2/WPA3 (transição) */
    else if (x.akm & AKM_SAE) n->security = WIFI_SEC_WPA3_SAE;
    else n->security = WIFI_SEC_ENTERPRISE;
    bool cipher_ok = x.pair_ccmp && x.group == 4 && (!x.mfpr || x.bip);
    n->supported = n->security == WIFI_SEC_OPEN ||
                   ((n->security == WIFI_SEC_WPA2_PSK || n->security == WIFI_SEC_WPA3_SAE) && cipher_ok);
    netx[n - nets] = x;
}

/* ============================================================ EAPOL-Key */
#define KI_PAIR    0x0008
#define KI_INSTALL 0x0040
#define KI_ACK     0x0080
#define KI_MIC     0x0100
#define KI_SECURE  0x0200
#define KI_ENC     0x1000

static int key_ver(void) { return akm == 2 ? 2 : akm == 6 ? 3 : 0; }   /* 2 HMAC-SHA1/AES; 3 e 0 AES-CMAC */

static void eapol_mic(const u8 *frame, usize len, u8 mic[16]) {
    if (akm == 2) wpa_eapol_mic(KCK, frame, len, mic);
    else aes_cmac(KCK, frame, len, mic);
}

/* PTK: PRF-SHA1 no PSK; KDF-SHA256 (384 bits) no PSK-SHA256 e no SAE */
static void derive_ptk(void) {
    if (akm == 2) { wpa_ptk(pmk, target.bssid, radio->mac, anonce, snonce, ptk); return; }
    u8 d[76];
    bool a_first = memcmp(target.bssid, radio->mac, 6) < 0;
    memcpy(d, a_first ? target.bssid : radio->mac, 6);
    memcpy(d + 6, a_first ? radio->mac : target.bssid, 6);
    bool an_first = memcmp(anonce, snonce, 32) < 0;
    memcpy(d + 12, an_first ? anonce : snonce, 32);
    memcpy(d + 44, an_first ? snonce : anonce, 32);
    wpa_kdf_sha256(pmk, 32, "Pairwise key expansion", d, sizeof d, ptk, 384);
}

static bool send_eapol_key(u16 info, const u8 *nonce, const u8 *kdata, u16 klen) {
    u8 b[256];
    u16 body = (u16)(95 + klen);
    memset(b, 0, sizeof b);
    b[0] = 2; b[1] = 3; b[2] = (u8)(body >> 8); b[3] = (u8)body;
    u8 *k = b + 4;
    k[0] = 2;                                    /* descritor RSN */
    k[1] = (u8)(info >> 8); k[2] = (u8)info;
    k[3] = 0; k[4] = 0;                          /* key length: 0 nas mensagens da estação */
    for (int i = 0; i < 8; i++) k[5 + i] = (u8)(replay >> (56 - 8 * i));
    if (nonce) memcpy(k + 13, nonce, 32);
    k[93] = (u8)(klen >> 8); k[94] = (u8)klen;
    if (klen) memcpy(k + 95, kdata, klen);
    if (info & KI_MIC) eapol_mic(b, 4u + body, k + 77);
    return tx_data(target.bssid, radio->mac, 0x888E, b, (u16)(4 + body), true);
}

static void handle_eapol(const u8 *p, int len) {
    if (len < 99 || p[1] != 3 || p[4] != 2) return;
    const u8 *k = p + 4;
    u16 info = (u16)(k[1] << 8 | k[2]);
    u64 rc = 0;
    for (int i = 0; i < 8; i++) rc = rc << 8 | k[5 + i];
    u16 klen = get16be(k + 93);
    if (95 + klen > len - 4) return;
    if ((info & 7) != key_ver()) { fail("A rede usa um tipo de chave não suportado."); return; }

    if ((info & KI_PAIR) && (info & KI_ACK) && !(info & KI_MIC)) {          /* mensagem 1 */
        if (state != WIFI_HANDSHAKE && state != WIFI_CONNECTED) return;
        replay = rc;
        memcpy(anonce, k + 13, 32);
        rnd(snonce, 32);
        derive_ptk();
        u8 ie[40];
        int il = rsn_ie(ie);
        il += rsnxe(ie + il);
        state = WIFI_HANDSHAKE;
        step_at = timer_ticks();
        send_eapol_key((u16)(key_ver() | KI_PAIR | KI_MIC), snonce, ie, (u16)il);
        return;
    }
    /* mensagens com MIC: confere antes de usar qualquer coisa */
    u8 copy[512], mic[16];
    if (len > (int)sizeof copy || !(info & KI_MIC)) return;
    if (rc < replay) return;
    memcpy(copy, p, len);
    memset(copy + 4 + 77, 0, 16);
    eapol_mic(copy, (usize)(4 + get16be(p + 2)), mic);
    if (memcmp(mic, k + 77, 16)) { fail("Senha incorreta (o roteador recusou a chave)."); return; }
    replay = rc;
    u8 kd[256];
    int kdl = 0;
    if (info & KI_ENC) {
        if (klen < 24 || klen > sizeof kd + 8 || !wpa_key_unwrap(KEK, k + 95, klen, kd)) { fail("Falha ao decifrar a chave de grupo."); return; }
        kdl = klen - 8;
    }
    /* KDEs: dd len 00-0F-AC tipo dados. GTK (1): keyid, reservado, GTK. IGTK (9): keyid(2) IPN(6) IGTK(16) */
    for (int i = 0; i + 2 <= kdl && i + 2 + kd[i + 1] <= kdl; i += 2 + kd[i + 1]) {
        if (kd[i] == 0xDD && kd[i + 1] >= 6 && !memcmp(kd + i + 2, OUI_RSN, 3) && kd[i + 5] == 1) {
            gtk_id = kd[i + 6] & 3;
            gtk_len = MIN(kd[i + 1] - 6, 32);
            memcpy(gtk, kd + i + 8, gtk_len);
            gtk_ok = true;
            rx_pn_group = 0;
        }
        if (kd[i] == 0xDD && kd[i + 1] >= 28 && !memcmp(kd + i + 2, OUI_RSN, 3) && kd[i + 5] == 9) {
            igtk_id = get16le(kd + i + 6);
            rx_ipn = get48le(kd + i + 8);
            memcpy(igtk, kd + i + 14, 16);
            igtk_ok = true;
        }
        if (kd[i] == 0) break;
    }
    if (info & KI_PAIR) {                                                   /* mensagem 3 */
        if (pmf && !igtk_ok) { fail("O roteador não mandou a chave de gestão (PMF)."); return; }
        send_eapol_key((u16)(key_ver() | KI_PAIR | KI_MIC | KI_SECURE), NULL, NULL, 0);
        keys_ok = true;
        tx_pn = rx_pn_mgmt = 0;
        memset(rx_pn_pair, 0, sizeof rx_pn_pair);
        state = WIFI_CONNECTED;
        err[0] = 0;
        last_traffic = last_seen = timer_ticks();
        rejoins = 0;
        if (akm != 8) memset(sae_pass, 0, sizeof sae_pass);
        kprintf("wifi: conectado a \"%s\" (canal %d, %s%s, GTK %d)\n", target.ssid, target.channel,
                akm == 8 ? "WPA3-SAE" : "WPA2", pmf ? ", PMF" : "", gtk_id);
    } else {                                                                /* troca de chave de grupo */
        send_eapol_key((u16)(key_ver() | KI_MIC | KI_SECURE), NULL, NULL, 0);
        kprintf("wifi: nova chave de grupo (%d)\n", gtk_id);
    }
}

/* ============================================================ recepção de dados */
static void queue_eth(const u8 *dst, const u8 *src, const u8 *llc, int len) {
    if (len < 8 || memcmp(llc, LLC_EAPOL, 6)) return;                        /* só LLC/SNAP */
    int nx = (rxq_h + 1) % RXQ;
    if (nx == rxq_t) return;                                                 /* fila cheia: descarta */
    u8 *e = kmalloc(len + 6u);
    if (!e) return;
    memcpy(e, dst, 6);
    memcpy(e + 6, src, 6);
    memcpy(e + 12, llc + 6, len - 6);                                        /* ethertype + dados */
    rxq[rxq_h] = e;
    rxq_len[rxq_h] = (u16)(len + 6);
    rxq_h = nx;
    last_traffic = timer_ticks();
}

static void deliver_msdu(const u8 *dst, const u8 *src, const u8 *llc, int ll, bool protected_) {
    if (ll >= 8 && !memcmp(llc, LLC_EAPOL, 8)) { handle_eapol(llc + 8, ll - 8); return; }
    if (keys_ok && !protected_) return;                                      /* com chaves, em claro só EAPOL */
    if (!keys_ok && target.security != WIFI_SEC_OPEN) return;
    queue_eth(dst, src, llc, ll);
}

/* um MPDU de dados (já na ordem certa): decifra, confere o PN por TID e entrega as MSDUs */
static void rx_mpdu(const u8 *f, int len) {
    static u8 buf[MAXF];
    const u8 *pt = f;
    int plen = len;
    bool qos = f[0] & 0x80, prot = false;
    int tid = qos ? f[hdr_len(f) - 2] & 0x0F : 16;
    if (f[1] & 0x40) {
        if (!keys_ok || len > MAXF) return;
        bool group = f[4] & 1;
        int kid = f[hdr_len(f) + 3] >> 6;
        u64 pn;
        if (group && (!gtk_ok || kid != gtk_id)) return;
        plen = ccmp_decrypt_frame(group ? gtk : TK, f, (u16)len, buf, &pn);
        if (plen < 0) return;
        u64 *last = group ? &rx_pn_group : &rx_pn_pair[tid];
        if (pn <= *last) return;                                             /* repetição */
        *last = pn;
        pt = buf;
        prot = true;
    }
    int hl = hdr_len(pt);
    const u8 *body = pt + hl;
    int bl = plen - hl;
    if (bl <= 0) return;
    if (!(qos && (pt[hl - 2] & 0x80))) { deliver_msdu(pt + 4, pt + 16, body, bl, prot); return; }
    /* A-MSDU: subquadros DA(6) SA(6) tamanho(2, BE) MSDU, alinhados em 4 bytes */
    if (bl >= 6 && !memcmp(body, LLC_EAPOL, 6)) return;                     /* cabeçalho que parece LLC: ataque de A-MSDU */
    for (int o = 0; o + 14 <= bl;) {
        int sl = get16be(body + o + 12);
        if (o + 14 + sl > bl) break;
        deliver_msdu(body + o, body + o + 6, body + o + 14, sl, prot);
        o += (14 + sl + 3) & ~3;
    }
}

/* ------------------------------------------------------------ Block Ack: reordenação no receptor */
static void ba_take(ba_t *b, int i) {
    u8 *p = b->f[i];
    if (!p) return;
    b->f[i] = NULL;
    b->held--;
    rx_mpdu(p, b->len[i]);
    kfree(p);
}
static void ba_release_to(ba_t *b, u16 to) {                                 /* entrega o que houver antes de 'to' */
    while (b->on && b->head != to) { ba_take(b, b->head % BA_WIN); b->head = (u16)((b->head + 1) & 0xFFF); }
}
static void ba_release_inorder(ba_t *b) {
    while (b->on && b->f[b->head % BA_WIN]) { ba_take(b, b->head % BA_WIN); b->head = (u16)((b->head + 1) & 0xFFF); }
}
static void ba_stop(int tid, bool deliver) {
    ba_t *b = &ba[tid];
    if (deliver) for (int k = 0; k < BA_WIN && b->held > 0 && b->on; k++) { ba_take(b, b->head % BA_WIN); b->head = (u16)((b->head + 1) & 0xFFF); }
    for (int i = 0; i < BA_WIN; i++) { kfree(b->f[i]); b->f[i] = NULL; }
    b->held = 0;
    b->on = false;
}
static void ba_reset_all(void) { for (int t = 0; t < 8; t++) ba_stop(t, false); }

static void ba_insert(int tid, const u8 *f, int len, u16 sn) {
    ba_t *b = &ba[tid];
    u16 d = (u16)((sn - b->head) & 0xFFF);
    if (d >= 2048) return;                                                   /* atrasado ou repetido */
    if (d >= b->win) ba_release_to(b, (u16)((sn - b->win + 1) & 0xFFF));     /* passou da janela: anda com ela */
    if (!b->on) return;
    int i = sn % BA_WIN;
    if (b->f[i]) return;                                                     /* repetido */
    if (sn == b->head) {                                                     /* na vez: entrega direto */
        b->head = (u16)((b->head + 1) & 0xFFF);
        rx_mpdu(f, len);
        ba_release_inorder(b);
        return;
    }
    u8 *c = kmalloc((usize)len);
    if (!c) return;
    memcpy(c, f, (usize)len);
    b->f[i] = c;
    b->len[i] = (u16)len;
    b->at[i] = timer_ticks();
    b->held++;
}

static void ba_timeouts(u64 now) {
    for (int t = 0; t < 8; t++) {
        ba_t *b = &ba[t];
        while (b->on && b->held > 0) {
            int k = 0;
            while (k < BA_WIN && !b->f[(b->head + k) % BA_WIN]) k++;
            if (k >= BA_WIN || now - b->at[(b->head + k) % BA_WIN] < BA_TIMEOUT) break;
            ba_release_to(b, (u16)((b->head + k) & 0xFFF));                  /* desiste do buraco */
            ba_release_inorder(b);
        }
    }
}

static void rx_data(const u8 *f, int len) {
    if ((f[1] & 3) != 2) return;                                             /* só FromDS */
    if (memcmp(f + 10, target.bssid, 6)) return;
    last_seen = timer_ticks();
    if (f[0] & 0x40) return;                                                 /* Null / QoS Null: sem dados */
    if (len < hdr_len(f)) return;
    bool qos = f[0] & 0x80, unicast = !(f[4] & 1);
    int tid = qos ? f[hdr_len(f) - 2] & 0x0F : 16;
    u16 sn = (u16)(get16le(f + 22) >> 4);
    if (unicast) {
        if ((f[1] & 0x08) && last_seq[tid] == (u16)(sn + 1)) return;        /* retransmissão já recebida */
        last_seq[tid] = (u16)(sn + 1);
    }
    if (qos && unicast && tid < 8 && ba[tid].on) { ba_insert(tid, f, len, sn); return; }
    rx_mpdu(f, len);
}

/* ============================================================ SAE (autenticação 3) */
static bool sae_send_commit(void) {
    if (!sae_pwe_ok) {
        bool ok;
        if (tgt.h2e) {
            u8 pt[64];
            ok = sae_derive_pt(pt, (const u8 *)target.ssid, strlen(target.ssid), sae_pass, NULL) &&
                 sae_pwe_h2e(&sae, pt, radio->mac, target.bssid);
            memset(pt, 0, sizeof pt);
        } else ok = sae_pwe_hnp(&sae, radio->mac, target.bssid, sae_pass);
        if (!ok) return false;
        sae_pwe_ok = true;
        if (!sae_commit(&sae, NULL, NULL)) return false;
    }
    u8 a[24 + 6 + 2 + 3 + 64 + 96];
    int n = hdr(a, 0xB0, 0x00, target.bssid, radio->mac, target.bssid);
    put16le(a + n, 3); put16le(a + n + 2, 1); put16le(a + n + 4, tgt.h2e ? 126 : 0); n += 6;
    put16le(a + n, 19); n += 2;                                              /* grupo 19 (P-256) */
    if (sae_token_len && !tgt.h2e) { memcpy(a + n, sae_token, sae_token_len); n += sae_token_len; }
    memcpy(a + n, sae.scalar, 32); n += 32;
    memcpy(a + n, sae.elem, 64); n += 64;
    if (sae_token_len && tgt.h2e) {                                          /* contêiner do token (extensão 93) */
        a[n++] = 255; a[n++] = (u8)(1 + sae_token_len); a[n++] = 93;
        memcpy(a + n, sae_token, sae_token_len); n += sae_token_len;
    }
    sae_stage = 1;
    return tx_raw(a, (u16)n);
}

static void sae_send_confirm(void) {
    u8 a[24 + 6 + 2 + 32];
    int n = hdr(a, 0xB0, 0x00, target.bssid, radio->mac, target.bssid);
    put16le(a + n, 3); put16le(a + n + 2, 2); put16le(a + n + 4, 0); n += 6;
    u16 sc = sae_confirm(&sae, a + n + 2);
    put16le(a + n, sc); n += 34;
    sae_stage = 2;
    tx_raw(a, (u16)n);
}

static void start_assoc(void);
static void start_auth(void);
static void link_lost(const char *why);

/* WPA3 recusado numa rede de transição: tenta de novo com a senha WPA2 */
static bool sae_fallback(const char *why) {
    if (!psk_fallback) { fail(why); return false; }
    kprintf("wifi: %s Tentando WPA2.\n", why);
    psk_fallback = false;
    akm = (tgt.akm & AKM_PSK256) ? 6 : 2;
    pmf = tgt.mfpc && tgt.bip;
    memcpy(pmk, psk_pmk, 32);
    sae_clear();
    memset(sae_pass, 0, sizeof sae_pass);
    tries = 0;
    start_auth();
    return true;
}

static void rx_sae(const u8 *f, int len) {
    u16 seq = get16le(f + 26), status = get16le(f + 28);
    const u8 *b = f + 30;
    int bl = len - 30;
    if (seq == 1) {
        if (status == 76 && bl >= 2) {                                       /* o AP pede o token anti-entupimento */
            const u8 *t = b + 2;
            int tl = bl - 2;
            if (tgt.h2e) {                                                   /* H2E: dentro do contêiner */
                tl = 0;
                for (int i = 2; i + 3 <= bl && i + 2 + b[i + 1] <= bl; i += 2 + b[i + 1])
                    if (b[i] == 255 && b[i + 1] >= 1 && b[i + 2] == 93) { t = b + i + 3; tl = b[i + 1] - 1; }
            }
            if (tl <= 0 || tl > (int)sizeof sae_token) { sae_fallback("Token do WPA3 inválido."); return; }
            memcpy(sae_token, t, tl);
            sae_token_len = tl;
            step_at = timer_ticks();
            sae_send_commit();
            return;
        }
        if (status != 0 && status != 126) {
            char m[80];
            snprintf(m, sizeof m, "O roteador recusou a autenticação WPA3 (código %u).", status);
            sae_fallback(m);
            return;
        }
        if ((status == 126) != tgt.h2e || bl < 2 + 96 || get16le(b) != 19) { sae_fallback("Commit WPA3 inesperado do roteador."); return; }
        if (sae_stage == 2) {                                                /* commit repetido: repete o confirm */
            if (!memcmp(b + 2, sae.peer_scalar, 32)) sae_send_confirm();
            return;
        }
        if (sae_stage != 1) return;
        if (!sae_process_commit(&sae, b + 2, b + 34)) { sae_fallback("Commit WPA3 inválido."); return; }
        step_at = timer_ticks();
        sae_send_confirm();
        return;
    }
    if (seq == 2 && sae_stage == 2) {
        if (status) { sae_fallback("Senha incorreta (o roteador recusou o WPA3)."); return; }
        if (bl < 34 || !sae_check_confirm(&sae, get16le(b), b + 2)) { fail("Senha incorreta (confirmação WPA3 errada)."); return; }
        memcpy(pmk, sae.pmk, 32);
        sae_stage = 0;
        start_assoc();
    }
}

/* ============================================================ associação */
static int ht_cap_ie(u8 *p) {
    u32 c = radio->caps;
    u16 info = (u16)(0x000C                                                  /* SM power save desligado */
                     | ((c & WIFI_CAP_RX_LDPC) ? 0x0001 : 0) | ((c & WIFI_CAP_HT40) ? 0x1002 : 0)
                     | ((c & WIFI_CAP_SGI20) ? 0x0020 : 0) | ((c & WIFI_CAP_SGI40) ? 0x0040 : 0)
                     | ((c & WIFI_CAP_TX_STBC) ? 0x0080 : 0) | ((c & WIFI_CAP_RX_STBC) ? 0x0100 : 0));
    memset(p, 0, 28);
    p[0] = 45; p[1] = 26;
    put16le(p + 2, info);
    p[4] = 0x03 | 7 << 2;                                                    /* A-MPDU de 64 KiB, espaçamento de 16 µs */
    p[5] = 0xFF;                                                             /* MCS 0-7 */
    p[17] = 0x01;                                                            /* conjunto de TX definido */
    return 28;
}

static int vht_cap_ie(u8 *p) {
    u32 c = radio->caps;
    u32 info = 0                                                             /* MPDU de 3895 bytes, só 80 MHz */
               | ((c & WIFI_CAP_RX_LDPC) ? 0x10u : 0) | ((c & WIFI_CAP_SGI80) ? 0x20u : 0)
               | ((c & WIFI_CAP_TX_STBC) ? 0x80u : 0) | ((c & WIFI_CAP_RX_STBC) ? 0x100u : 0)
               | 7u << 23                                                    /* A-MPDU de até 1 MiB */
               | 3u << 28;                                                   /* padrão de antena consistente (RX e TX) */
    p[0] = 191; p[1] = 12;
    for (int i = 0; i < 4; i++) p[2 + i] = (u8)(info >> (8 * i));
    put16le(p + 6, 0xFFFE); put16le(p + 8, 0);                               /* RX: 1 fluxo, MCS 0-9 */
    put16le(p + 10, 0xFFFE); put16le(p + 12, 0);                             /* TX: idem */
    return 14;
}

static void start_assoc(void) {
    u8 a[320];
    int n = hdr(a, 0x00, 0x00, target.bssid, radio->mac, target.bssid);
    /* ESS | short preamble | short slot (+ privacidade em rede protegida) */
    put16le(a + n, target.security == WIFI_SEC_OPEN ? 0x0421 : 0x0431); n += 2;
    put16le(a + n, 10); n += 2;                                              /* listen interval */
    usize sl = strlen(target.ssid);
    a[n++] = 0; a[n++] = (u8)sl; memcpy(a + n, target.ssid, sl); n += (int)sl;
    if (target.channel > 14) {                                               /* 5 GHz: só OFDM */
        static const u8 r5[] = {1, 8, 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C};
        memcpy(a + n, r5, sizeof r5); n += sizeof r5;
    } else {
        static const u8 r2[] = {1, 8, 0x82, 0x84, 0x8B, 0x96, 0x0C, 0x12, 0x18, 0x24, 50, 4, 0x30, 0x48, 0x60, 0x6C};
        memcpy(a + n, r2, sizeof r2); n += sizeof r2;
    }
    if (akm) { n += rsn_ie(a + n); n += rsnxe(a + n); }
    if (use_ht) n += ht_cap_ie(a + n);
    if (use_vht) n += vht_cap_ie(a + n);
    if (qos) {                                                               /* WMM: informação, sem U-APSD */
        static const u8 wmm[] = {221, 7, 0x00, 0x50, 0xF2, 0x02, 0x00, 0x01, 0x00};
        memcpy(a + n, wmm, sizeof wmm); n += sizeof wmm;
    }
    state = WIFI_ASSOCIATING;
    step_at = timer_ticks();
    tx_raw(a, (u16)n);
}

/* o que vai para o driver depois da associação: largura do canal e taxas que os dois lados aceitam */
static void fill_bss(void) {
    u32 c = radio->caps;
    wifi_bss_t *b = &bssinfo;
    memset(b, 0, sizeof *b);
    memcpy(b->bssid, target.bssid, 6);
    b->aid = aid;
    b->primary = b->center = target.channel;
    if (use_ht && (c & WIFI_CAP_HT40) && tgt.ht_any_width && (tgt.ht_sec == 1 || tgt.ht_sec == 3)) {
        b->bw = 1;
        b->center = target.channel + (tgt.ht_sec == 1 ? 2 : -2);
        if (use_vht && (c & WIFI_CAP_VHT80) && tgt.vht_width >= 1 && tgt.vht_seg0) { b->bw = 2; b->center = tgt.vht_seg0; }
    }
    b->ht = use_ht;
    b->vht = use_vht;
    b->sgi20 = use_ht && (c & WIFI_CAP_SGI20) && (tgt.ht_cap & 0x20);
    b->sgi40 = use_ht && (c & WIFI_CAP_SGI40) && (tgt.ht_cap & 0x40);
    b->sgi80 = use_vht && (c & WIFI_CAP_SGI80) && (tgt.vht_cap & 0x20);
    b->ldpc = (c & WIFI_CAP_TX_LDPC) && (use_vht ? (tgt.vht_cap & 0x10) : use_ht && (tgt.ht_cap & 1));
    b->stbc = (c & WIFI_CAP_TX_STBC) && (use_vht ? ((tgt.vht_cap >> 8) & 7) : use_ht && ((tgt.ht_cap >> 8) & 3));
    b->ht_mcs = use_ht ? tgt.ht_mcs : 0;
    b->vht_mcs_map = use_vht ? tgt.vht_mcs : 0;
    b->legacy = tgt.legacy;
    b->beacon_int = tgt.beacon_int;
    b->dtim_period = tgt.dtim;
    b->rssi = target.rssi;
    if (b->bw && radio->set_chan) radio->set_chan(radio, b->primary, b->center, b->bw);
    if (radio->bss) { radio->bss(radio, b); bss_sent = true; }
}

/* ============================================================ ações (Block Ack, SA Query) */
static void tx_action(const u8 *body, int bl) {
    u8 a[64];
    int n = hdr(a, 0xD0, 0x00, target.bssid, radio->mac, target.bssid);
    memcpy(a + n, body, bl);
    tx_mgmt(a, (u16)(n + bl));
}

static void saq_send(u8 action, const u8 id[2]) {
    u8 b[4] = {8, action, id[0], id[1]};
    tx_action(b, 4);
}

static void saq_start(void) {
    if (saq_on) return;
    rnd(saq_id, 2);
    saq_on = true;
    u64 now = timer_ticks();
    saq_deadline = now + SAQ_MAX;
    saq_next = now + SAQ_RETRY;
    saq_send(0, saq_id);
}

static void rx_action(const u8 *f, int len) {
    if (len < 26) return;
    const u8 *b = f + 24;
    if (b[0] == 3 && b[1] == 0 && len >= 24 + 9 && state >= WIFI_HANDSHAKE) {   /* ADDBA request */
        u16 param = get16le(b + 3), timeout = get16le(b + 5), ssc = get16le(b + 7);
        int tid = (param >> 2) & 0xF, bs = param >> 6;
        u8 r[9] = {3, 1, b[2]};
        if (tid >= 8) {                                                      /* TSPEC: não aceita */
            put16le(r + 3, 37); put16le(r + 5, param); put16le(r + 7, timeout);
            tx_action(r, 9);
            return;
        }
        int win = bs && bs < BA_WIN ? bs : BA_WIN;
        ba_stop(tid, true);
        ba[tid].on = true;
        ba[tid].head = (u16)(ssc >> 4);
        ba[tid].win = (u16)win;
        put16le(r + 3, 0);
        put16le(r + 5, (u16)((param & 1) | 2 | tid << 2 | win << 6));         /* A-MSDU como pedido, BA imediato */
        put16le(r + 7, timeout);
        tx_action(r, 9);
        return;
    }
    if (b[0] == 3 && b[1] == 2 && len >= 24 + 6) {                           /* DELBA */
        u16 param = get16le(b + 2);
        int tid = param >> 12;
        if ((param & 0x0800) && tid < 8) ba_stop(tid, true);                 /* do originador (o AP) */
        return;
    }
    if (b[0] == 8 && len >= 24 + 4) {                                        /* SA Query */
        if (b[1] == 0) saq_send(1, b + 2);
        else if (b[1] == 1 && saq_on && !memcmp(b + 2, saq_id, 2)) saq_on = false;
    }
}

/* ============================================================ recepção de gestão e controle */
static void rx_mgmt(u8 *f, int len, int rssi) {
    u8 st = f[0] >> 4;
    if (st == 8 || st == 5) {
        note_bss(f, len, rssi);
        if (!memcmp(f + 16, target.bssid, 6)) { target.rssi = rssi; last_seen = timer_ticks(); }
        return;
    }
    bool bcast = f[4] & 1;
    if ((!bcast && memcmp(f + 4, radio->mac, 6)) || memcmp(f + 16, target.bssid, 6) || memcmp(f + 10, target.bssid, 6)) return;
    static u8 buf[MAXF];
    bool prot = false;
    if (f[1] & 0x40) {                                                       /* gestão cifrada (PMF) */
        u64 pn;
        if (bcast || !pmf || !keys_ok || len > MAXF) return;
        int n = ccmp_decrypt_frame(TK, f, (u16)len, buf, &pn);
        if (n < 0 || pn <= rx_pn_mgmt) return;
        rx_pn_mgmt = pn;
        f = buf; len = n;
        prot = true;
    } else if (bcast && pmf && keys_ok && robust(f, len)) {
        int n = bip_check(f, len);
        if (n < 0) return;
        len = n;
        prot = true;
    }
    if (pmf && keys_ok && robust(f, len) && !prot) {                         /* sem proteção com PMF: não confia */
        if (st == 12 || st == 10) saq_start();
        return;
    }
    if (st == 11 && state == WIFI_AUTHENTICATING && len >= 30) {             /* autenticação */
        u16 alg = get16le(f + 24);
        if (alg == 3 && akm == 8) { rx_sae(f, len); return; }
        if (alg != 0 || akm == 8 || get16le(f + 26) != 2) return;
        if (get16le(f + 28)) { fail("O roteador recusou a autenticação."); return; }
        start_assoc();
        return;
    }
    if ((st == 1 || st == 3) && state == WIFI_ASSOCIATING && len >= 30) {   /* resposta de associação */
        u16 status = get16le(f + 26);
        if (status) {
            char m[64];
            snprintf(m, sizeof m, "O roteador recusou a associação (código %u).", status);
            if (akm == 8) sae_fallback(m); else fail(m);
            return;
        }
        aid = get16le(f + 28) & 0x3FFF;
        fill_bss();
        if (target.security == WIFI_SEC_OPEN) {
            state = WIFI_CONNECTED;
            err[0] = 0;
            last_traffic = last_seen = timer_ticks();
            rejoins = 0;
            kprintf("wifi: conectado a \"%s\" (rede aberta, canal %d)\n", target.ssid, target.channel);
        } else {
            state = WIFI_HANDSHAKE;
            step_at = timer_ticks();
        }
        return;
    }
    if (st == 13) { rx_action(f, len); return; }
    if ((st == 12 || st == 10) && state >= WIFI_AUTHENTICATING && state <= WIFI_CONNECTED) {   /* deauth / disassoc */
        u16 reason = len >= 26 ? get16le(f + 24) : 0;
        char m[80];
        if (state == WIFI_CONNECTED) {                                       /* como o macOS: tenta voltar à rede */
            snprintf(m, sizeof m, "Desconectado pelo roteador (motivo %u).", reason);
            link_lost(m);
            return;
        }
        snprintf(m, sizeof m, reason == 15 || reason == 2 ? "Senha incorreta ou chave expirada (motivo %u)." : "Desconectado pelo roteador (motivo %u).", reason);
        fail(m);
    }
}

static void rx_ctrl(const u8 *f, int len) {
    if ((f[0] >> 4) != 8 || len < 20 || memcmp(f + 10, target.bssid, 6)) return;   /* Block Ack Request */
    u16 ctl = get16le(f + 16), ssn = (u16)(get16le(f + 18) >> 4);
    int tid = ctl >> 12;
    if (tid >= 8 || !ba[tid].on) return;
    if (((ssn - ba[tid].head) & 0xFFF) < 2048) { ba_release_to(&ba[tid], ssn); ba_release_inorder(&ba[tid]); }
}

static void rx_frame(u8 *f, int len, int rssi) {
    if (len < 16) return;
    int type = (f[0] >> 2) & 3;
    if (type == 1) { rx_ctrl(f, len); return; }
    if (len < 24) return;
    if (type == 0) rx_mgmt(f, len, rssi);
    else if (type == 2 && state >= WIFI_HANDSHAKE && state <= WIFI_CONNECTED) rx_data(f, len);
}

/* ============================================================ netdev */
static bool nd_send(const void *frame, u16 len) {
    const u8 *e = frame;
    if (state != WIFI_CONNECTED || len < 14) return false;
    return tx_data(e, radio->mac, (u16)(e[12] << 8 | e[13]), e + 14, (u16)(len - 14), target.security == WIFI_SEC_OPEN);
}

static int nd_recv(void *frame, u16 max) {
    wifi_poll();                    /* net_poll chama isto a cada volta do laço: mantém o rádio vivo */
    if (rxq_t == rxq_h) return 0;
    u8 *e = rxq[rxq_t];
    int n = MIN((int)rxq_len[rxq_t], (int)max);
    memcpy(frame, e, n);
    kfree(e);
    rxq_t = (rxq_t + 1) % RXQ;
    return n;
}

static bool nd_link(void) { return state == WIFI_CONNECTED; }
static netdev_t wlan0 = {.name = "Wi-Fi (wlan0)", .send = nd_send, .recv = nd_recv, .link_up = nd_link};

/* ============================================================ API */
void wifi_register_radio(wifi_radio_t *r) {
    if (radio) return;
    radio = r;
    state = WIFI_IDLE;
    memcpy(wlan0.mac, r->mac, 6);
    kprintf("wifi: rádio \"%s\", MAC %02x:%02x:%02x:%02x:%02x:%02x\n", r->name, r->mac[0], r->mac[1], r->mac[2], r->mac[3], r->mac[4], r->mac[5]);
    net_register_device(&wlan0);   /* só vira a interface ativa se não houver cabo */
}

bool wifi_present(void) { return radio != NULL; }
u32 wifi_scan_seq(void) { return scan_seq; }
bool wifi_enabled(void) { return enabled; }
wifi_radio_t *wifi_radio(void) { return radio; }

/* Plano de canais da varredura, no domínio regulatório "mundo" (00) do Linux/CRDA, o mais restrito: 2,4 GHz 1–13
 * (12 e 13 só passivos), 5 GHz U-NII-1 36–48, U-NII-2A 52–64 e U-NII-2C 100–144 (DFS: passivos, nada de probe
 * request antes de ouvir um beacon) e U-NII-3 149–165 (ativos). Os canais de 20 MHz; a associação usa o canal
 * primário do beacon. */
bool wifi_chan_passive(int ch) {
    return ch == 12 || ch == 13 || (ch >= 52 && ch <= 64) || (ch >= 100 && ch <= 144);
}
int wifi_scan_channels(int *out, int max) {
    int n = 0;
    for (int c = 1; c <= 13 && n < max; c++) out[n++] = c;
    for (int c = 36; c <= 64 && n < max; c += 4) out[n++] = c;
    for (int c = 100; c <= 144 && n < max; c += 4) out[n++] = c;
    for (int c = 149; c <= 165 && n < max; c += 4) out[n++] = c;
    return n;
}

static void scan_next(void) {
    if (scan_ch >= scan_nch) { state = WIFI_IDLE; scan_ch = 0; scan_seq++; return; }
    int ch = scan_list[scan_ch++];
    radio->set_channel(radio, ch);
    if (wifi_chan_passive(ch)) { scan_until = timer_ticks() + PASSIVE_DWELL_MS; return; }   /* só escuta beacons */
    u8 p[64];
    int n = hdr(p, 0x40, 0x00, BCAST, radio->mac, BCAST);                    /* probe request */
    p[n++] = 0; p[n++] = 0;                                                  /* SSID curinga */
    /* em 5 GHz só OFDM: um AP ignora o probe de quem parece ser só 802.11b */
    static const u8 r2[] = {1, 8, 0x82, 0x84, 0x8B, 0x96, 0x0C, 0x12, 0x18, 0x24, 50, 4, 0x30, 0x48, 0x60, 0x6C};
    static const u8 r5[] = {1, 8, 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C};
    if (ch > 14) { memcpy(p + n, r5, sizeof r5); n += sizeof r5; }
    else { memcpy(p + n, r2, sizeof r2); n += sizeof r2; }
    tx_raw(p, (u16)n);
    scan_until = timer_ticks() + DWELL_MS;
}

bool wifi_scan(void) {
    if (!radio || !enabled || state == WIFI_SCANNING) return false;
    if (state >= WIFI_AUTHENTICATING && state <= WIFI_CONNECTED) return false; /* não interrompe a conexão */
    nnets = 0;
    scan_nch = 0;
    scan_nch = wifi_scan_channels(scan_list, (int)ARRAY_LEN(scan_list));
    scan_ch = 0;
    state = WIFI_SCANNING;
    scan_next();
    return true;
}

int wifi_networks(wifi_network_t *out, int max) {
    int idx[MAX_NETS];
    for (int i = 0; i < nnets; i++) idx[i] = i;
    for (int i = 1; i < nnets; i++)                                          /* mais fortes primeiro */
        for (int j = i; j > 0 && nets[idx[j]].rssi > nets[idx[j - 1]].rssi; j--) { int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t; }
    int n = 0;
    for (int i = 0; i < nnets && n < max; i++) {
        bool dup = false;                                                    /* um item por SSID */
        for (int k = 0; k < n; k++) if (!strcmp(out[k].ssid, nets[idx[i]].ssid)) dup = true;
        if (!dup) out[n++] = nets[idx[i]];
    }
    return n;
}

static void start_auth(void) {
    radio->set_channel(radio, target.channel);
    if (radio->fw_connect) {                                                 /* firmware faz o MLME */
        state = radio->fw_connect(radio, target.ssid, target.bssid, target.channel, pmk) ? WIFI_HANDSHAKE : WIFI_FAILED;
        return;
    }
    state = WIFI_AUTHENTICATING;
    step_at = timer_ticks();
    if (akm == 8) {                                                          /* SAE: commit */
        if (!sae_send_commit()) fail("Não foi possível preparar o WPA3 com esta senha.");
        return;
    }
    u8 a[32];
    int n = hdr(a, 0xB0, 0x00, target.bssid, radio->mac, target.bssid);
    put16le(a + n, 0); put16le(a + n + 2, 1); put16le(a + n + 4, 0);          /* aberta, seq 1 */
    tx_raw(a, (u16)(n + 6));
}

/* entra na BSS 'found'. pass = senha digitada; NULL = os segredos guardados da conexão anterior (volta à rede) */
static bool join(wifi_network_t *found, const char *pass) {
    if (!found->supported) { fail("Tipo de segurança não suportado."); return false; }
    bss_x_t *x = &netx[found - nets];
    bool psk_ok, sae_ok;
    if (pass) {
        usize pl = strlen(pass);
        psk_ok = (x->akm & (AKM_PSK | AKM_PSK256)) && pl >= 8 && pl <= 63;
        sae_ok = (x->akm & AKM_SAE) && pl >= 1 && pl < sizeof sae_pass && x->bip && !radio->fw_connect;
    } else {
        psk_ok = have_psk && (x->akm & (AKM_PSK | AKM_PSK256));
        sae_ok = sae_pass[0] && (x->akm & AKM_SAE) && x->bip && !radio->fw_connect;
    }
    if (found->security != WIFI_SEC_OPEN && !psk_ok && !sae_ok) {
        fail(x->akm & AKM_SAE ? "Digite a senha do Wi-Fi." : "A senha do Wi-Fi precisa ter de 8 a 63 caracteres.");
        return false;
    }
    target = *found;
    tgt = *x;
    want_ssid[0] = 0;
    link_down();
    if (pass) forget_secrets();
    sae_clear();
    replay = 0;
    sae_stage = 0;
    sae_token_len = 0;
    memset(last_seq, 0xFF, sizeof last_seq);
    qos = tgt.wmm;
    use_ht = qos && tgt.ht && (radio->caps & WIFI_CAP_HT);
    use_vht = use_ht && tgt.vht && target.channel > 14 && (radio->caps & WIFI_CAP_VHT);
    /* como o macOS: WPA3 quando o AP oferece (transição inclusive); WPA2 fica de reserva */
    if (found->security == WIFI_SEC_OPEN) akm = 0;
    else if (sae_ok) akm = 8;
    else akm = (x->akm & AKM_PSK256) ? 6 : 2;
    psk_fallback = akm == 8 && psk_ok;
    pmf = akm && tgt.mfpc && tgt.bip;
    if (pass && psk_ok) { wpa_psk(pass, (const u8 *)target.ssid, strlen(target.ssid), psk_pmk); have_psk = true; }
    if (pass && sae_ok) snprintf(sae_pass, sizeof sae_pass, "%s", pass);
    if (akm && akm != 8) memcpy(pmk, psk_pmk, 32);
    tries = 0;
    kprintf("wifi: conectando a \"%s\" (canal %d%s%s%s)\n", target.ssid, target.channel,
            akm == 8 ? ", WPA3" : akm ? ", WPA2" : "", use_vht ? ", VHT" : use_ht ? ", HT" : "", pmf ? ", PMF" : "");
    start_auth();
    return true;
}

static wifi_network_t *best_bss(const char *ssid) {
    wifi_network_t *found = NULL;
    for (int i = 0; i < nnets; i++)
        if (!strcmp(nets[i].ssid, ssid) && (!found || nets[i].rssi > found->rssi)) found = &nets[i];
    return found;
}

bool wifi_connect(const char *ssid, const char *pass) {
    if (!radio || !enabled || !ssid || !*ssid) return false;
    rejoining = false;
    rejoins = 0;
    wifi_network_t *found = best_bss(ssid);
    if (!found) {                                                            /* ainda não visto: varre antes */
        if (state >= WIFI_AUTHENTICATING && state <= WIFI_CONNECTED) wifi_disconnect();
        snprintf(want_ssid, sizeof want_ssid, "%s", ssid);
        snprintf(want_pass, sizeof want_pass, "%s", pass ? pass : "");
        target.ssid[0] = 0;
        return wifi_scan();
    }
    if (state >= WIFI_AUTHENTICATING && state <= WIFI_CONNECTED) wifi_disconnect();
    return join(found, pass ? pass : "");
}

/* o enlace caiu (AP sumiu, deauth, SA Query sem resposta): varre e volta à mesma rede, no AP de sinal melhor
 * (outro AP da mesma rede inclusive), com a PMK ou a senha do WPA3 guardadas; desiste depois de MAX_REJOIN */
static void link_lost(const char *why) {
    kprintf("wifi: %s\n", why);
    link_down();
    bool secrets = target.security == WIFI_SEC_OPEN || have_psk || sae_pass[0];
    if (!target.ssid[0] || !secrets || rejoins >= MAX_REJOIN) { fail(why); return; }
    rejoins++;
    snprintf(err, sizeof err, "%s", why);
    snprintf(want_ssid, sizeof want_ssid, "%s", target.ssid);
    want_pass[0] = 0;
    rejoining = true;
    state = WIFI_IDLE;
    kprintf("wifi: procurando \"%s\" de novo (tentativa %d)\n", target.ssid, rejoins);
    if (!wifi_scan()) fail(why);
}

void wifi_disconnect(void) {
    if (!radio || state < WIFI_AUTHENTICATING) return;
    if (state <= WIFI_CONNECTED) {
        u8 d[32];
        int n = hdr(d, 0xC0, 0x00, target.bssid, radio->mac, target.bssid);
        put16le(d + n, 3);                                                   /* motivo: saindo */
        tx_mgmt(d, (u16)(n + 2));
    }
    state = WIFI_IDLE;
    link_down();
    forget_secrets();
    target.ssid[0] = 0;
    want_ssid[0] = 0;
    rejoining = false;
    rejoins = 0;
}

/* o rádio perdeu o enlace sem a pilha saber (volta do repouso S3): refaz autenticação e handshake na
 * mesma rede com a PMK (ou, no WPA3, a senha) guardada; sem rede, fica ociosa */
void wifi_radio_lost(void) {
    if (!radio) return;
    bool had = target.ssid[0] && state >= WIFI_AUTHENTICATING && state <= WIFI_CONNECTED;
    keys_ok = gtk_ok = igtk_ok = false;
    saq_on = ps_on = false;
    ba_reset_all();
    bss_sent = false;                                                        /* o driver já esqueceu a associação */
    state = enabled ? WIFI_IDLE : WIFI_OFF;
    if (!had || !enabled) return;
    kprintf("wifi: reconectando a \"%s\" depois do repouso\n", target.ssid);
    replay = 0;
    tries = 0;
    sae_stage = 0;
    sae_token_len = 0;
    sae_pwe_ok = false;
    if (akm == 8 && !sae_pass[0]) { fail("A senha do WPA3 não ficou guardada; conecte de novo."); return; }
    start_auth();
}

void wifi_set_enabled(bool on) {
    if (!on) wifi_disconnect();
    enabled = on;
    if (radio) state = on ? WIFI_IDLE : WIFI_OFF;
}

void wifi_status(wifi_status_t *s) {
    memset(s, 0, sizeof *s);
    s->present = radio != NULL;
    s->state = radio ? state : WIFI_OFF;
    if (state >= WIFI_AUTHENTICATING && state <= WIFI_CONNECTED) {
        strcpy(s->ssid, target.ssid);
        memcpy(s->bssid, target.bssid, 6);
        s->rssi = target.rssi;
        s->channel = target.channel;
        s->security = akm == 8 ? WIFI_SEC_WPA3_SAE : target.security;
    }
    snprintf(s->error, sizeof s->error, "%s", err);
    extern const char *wifi_detected_chip(void);
    const char *chip = wifi_detected_chip();
    if (radio) snprintf(s->driver, sizeof s->driver, "%s", radio->name);
    else if (chip[0]) snprintf(s->driver, sizeof s->driver, "%s (sem driver)", chip);
    else snprintf(s->driver, sizeof s->driver, "Nenhuma placa Wi-Fi");
}

void wifi_poll(void) {
    static u64 last;
    if (!radio || timer_ticks() == last) return;   /* no máximo uma vez por milissegundo */
    last = timer_ticks();
    extern void wifi_selftest_poll(void);
    wifi_selftest_poll();
    if (radio->poll) radio->poll(radio);
    u8 *f = kmalloc(MAXF);
    if (!f) return;
    for (int k = 0; k < 64; k++) {
        int rssi = -60;
        int n = radio->rx(radio, f, MAXF, &rssi);
        if (n <= 0) break;
        rx_frame(f, n, rssi);
    }
    kfree(f);
    u64 now = timer_ticks();
    ba_timeouts(now);
    if (state == WIFI_SCANNING && now >= scan_until) {
        scan_next();
        if (state != WIFI_SCANNING && want_ssid[0] && rejoining) {           /* volta à rede depois de perder o enlace */
            rejoining = false;
            wifi_network_t *b = best_bss(want_ssid);
            want_ssid[0] = 0;
            if (b) join(b, NULL);
            else { char m[96]; snprintf(m, sizeof m, "A rede \"%.40s\" não foi encontrada.", target.ssid); fail(m); }
        } else if (state != WIFI_SCANNING && want_ssid[0]) {                 /* conexão pedida antes da varredura */
            char s[33], p[64];
            strcpy(s, want_ssid); strcpy(p, want_pass);
            bool seen = false;
            for (int i = 0; i < nnets; i++) if (!strcmp(nets[i].ssid, s)) seen = true;
            want_ssid[0] = 0;
            memset(want_pass, 0, sizeof want_pass);
            if (seen) wifi_connect(s, p);
            else { char m[96]; snprintf(m, sizeof m, "A rede \"%.40s\" não foi encontrada.", s); fail(m); }
            memset(p, 0, sizeof p);
        }
    }
    if ((state == WIFI_AUTHENTICATING || state == WIFI_ASSOCIATING || state == WIFI_HANDSHAKE) && now - step_at > STEP_TIMEOUT) {
        if (++tries > 3) {
            if (state == WIFI_AUTHENTICATING && akm == 8) { sae_fallback("O roteador não respondeu ao WPA3."); return; }
            fail(state == WIFI_HANDSHAKE ? "Tempo esgotado no handshake WPA2 (senha errada?)." : "O roteador não respondeu.");
            return;
        }
        if (state == WIFI_AUTHENTICATING && akm == 8) { step_at = now; if (sae_stage == 2) sae_send_confirm(); else sae_send_commit(); }
        else if (state != WIFI_HANDSHAKE) { sae_stage = 0; start_auth(); }
        else step_at = now;
    }
    if (saq_on && state == WIFI_CONNECTED) {                                 /* SA Query sem resposta: o AP esqueceu a gente */
        if (now >= saq_deadline) { saq_on = false; link_lost("O roteador não respondeu à SA Query."); return; }
        if (now >= saq_next) { saq_next = now + SAQ_RETRY; saq_send(0, saq_id); }
    }
    if (state == WIFI_CONNECTED && now - last_seen > LOSS_MS) {
        if (!ps_on) { link_lost("O sinal do roteador sumiu."); return; }
        ps_wake();                                                           /* em economia o rádio pode filtrar beacons */
        last_seen = now - LOSS_MS + 2000;
    }
    if (state == WIFI_CONNECTED && !ps_on && radio->powersave && now - last_traffic > PS_IDLE_MS) {
        ps_on = radio->powersave(radio, true);
        if (!ps_on) last_traffic = now;                                     /* o rádio recusou: tenta de novo mais tarde */
    }
}
