/*
 * mOS — teste de host da pilha 802.11 de estação (kernel/wifi/ieee80211.c) contra pontos de acesso simulados.
 * O lado do AP é escrito aqui, à parte da estação, só com as primitivas de wpa.c, sae.c e smp_crypto.c
 * (conferidas por vetores: CCMP do 802.11 M.6.4, AES-CMAC da RFC 4493, SAE do anexo J.10 em sae_host.c).
 * Cobre: varredura (5 GHz só OFDM, DFS passivo), HT/VHT/WMM na associação, largura do canal e taxas para o
 * driver, WPA2-PSK, PSK-SHA256, WPA3-SAE (caçar e bicar, H2E, token anti-entupimento, senha errada, transição
 * com volta ao WPA2), PMF (gestão cifrada, BIP, SA Query), QoS data, A-MSDU, Block Ack com reordenação,
 * repetição de PN, economia de energia e a saída.
 *
 *   gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools/ieee80211-stub -I tools -I kernel/include tools/ieee80211_host.c \
 *       kernel/wifi/ieee80211.c kernel/wifi/sae.c kernel/wifi/wpa.c kernel/bt/p256.c kernel/net/crypto.c \
 *       kernel/bt/smp_crypto.c -o /tmp/ieee80211_host && /tmp/ieee80211_host
 */
#include "wifi.h"
#include "net.h"

long long g_live_allocs, g_live_bytes;
static u64 now_ms = 10;
u64 timer_ticks(void) { return now_ms; }
static u32 lcg = 12345;
u32 rand32(void) { lcg = lcg * 1103515245u + 12345u; return lcg >> 3 ^ lcg << 7; }
u64 rdtsc(void) { return now_ms * 1000003u + lcg; }
static netdev_t *nd;
void net_register_device(netdev_t *d) { nd = d; }
void wifi_selftest_poll(void) {}
const char *wifi_detected_chip(void) { return ""; }

static int fails, oks;
#define CHECK(c, ...) do { if (c) { oks++; printf("ok    "); } else { fails++; printf("FALHA "); } printf(__VA_ARGS__); printf("\n"); } while (0)

static void p16(u8 *p, u16 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static u16 g16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }
static u16 g16be(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }
static void unhex(const char *s, u8 *o) { for (int i = 0; s[2 * i]; i++) { unsigned v; sscanf(s + 2 * i, "%2x", &v); o[i] = (u8)v; } }

/* ================================================================ rádio falso */
static const u8 STA[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};
static const u8 BC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static wifi_radio_t R;
static int cur_ch, last_p, last_c, last_bw, bss_n, bss_null_n, ps_on_n, ps_off_n, probes_on_ch[200];
static wifi_bss_t last_bss;
#define RQ 512
static u8 *rq[RQ];
static u16 rql[RQ];
static int rqh, rqt;
static void air(const u8 *f, int len) {
    int nx = (rqh + 1) % RQ;
    if (nx == rqt) return;
    rq[rqh] = malloc((usize)len); memcpy(rq[rqh], f, (usize)len); rql[rqh] = (u16)len; rqh = nx;
}
static int r_rx(wifi_radio_t *r, u8 *f, u16 max, int *rssi) {
    (void)r;
    if (rqt == rqh) return 0;
    int n = MIN(rql[rqt], max);
    memcpy(f, rq[rqt], (usize)n); free(rq[rqt]); rqt = (rqt + 1) % RQ;
    *rssi = -50;
    return n;
}
static bool r_setch(wifi_radio_t *r, int ch) { (void)r; cur_ch = ch; return true; }
static bool r_setchan(wifi_radio_t *r, int p, int c, int bw) { (void)r; cur_ch = p; last_p = p; last_c = c; last_bw = bw; return true; }
static void r_bss(wifi_radio_t *r, const wifi_bss_t *b) { (void)r; if (b) { last_bss = *b; bss_n++; } else bss_null_n++; }
static bool r_ps(wifi_radio_t *r, bool on) { (void)r; if (on) ps_on_n++; else ps_off_n++; return true; }
static void aps_beacon(void);
static void ap_rx(const u8 *f, int len);
static void r_poll(wifi_radio_t *r) { (void)r; aps_beacon(); }
static bool r_tx(wifi_radio_t *r, const u8 *f, u16 len) { (void)r; ap_rx(f, len); return true; }

/* ================================================================ pontos de acesso */
typedef struct {
    const char *ssid, *pass;
    u8 bssid[6];
    int ch;
    int akm;                  /* bits: 1 PSK, 2 PSK-SHA256, 4 SAE */
    bool mfpc, mfpr, h2e, wmm, ht, vht;
    int sec_off, seg0;
    bool sae_reject, want_token, no_saq_reply;
    /* estado */
    int use_akm;
    bool pmf;
    u8 rsn[64]; int rsn_len;   /* RSN (+RSNXE) da associação */
    bool sta_ht, sta_vht, sta_wmm, sta_rsnxe;
    u16 sta_ht_info; u32 sta_vht_info; u8 sta_rsn_caps;
    sae_t sae;
    int commits, sae_status_bad;
    bool token_ok;
    u8 pmk[32], ptk[48], anonce[32], gtk[16], igtk[16];
    u64 replay, pn, ipn, sta_pn, sta_mpn;
    int hs, ver_seen;
    bool msg2_ie_ok;
    u16 seq;
    int probe_n, probe_rates_cck;
    int data_n, data_qos; u8 last_data[256]; int last_data_len;
    int act_n; u8 last_act[64]; int last_act_len; bool last_act_prot;
    int deauth_n; bool last_deauth_prot;
} ap_t;
static ap_t aps[8];
static int naps;

static int mkhdr(ap_t *a, u8 *f, u8 fc0, u8 fc1, const u8 *a1, const u8 *a2, const u8 *a3) {
    f[0] = fc0; f[1] = fc1; f[2] = f[3] = 0;
    memcpy(f + 4, a1, 6); memcpy(f + 10, a2, 6); memcpy(f + 16, a3, 6);
    p16(f + 22, (u16)(a->seq++ << 4));
    return 24;
}

static int ap_rsn(ap_t *a, u8 *p) {
    int n = 2;
    p16(p + n, 1); n += 2;
    p[n] = 0x00; p[n + 1] = 0x0F; p[n + 2] = 0xAC; p[n + 3] = 4; n += 4;
    p16(p + n, 1); n += 2;
    p[n] = 0x00; p[n + 1] = 0x0F; p[n + 2] = 0xAC; p[n + 3] = 4; n += 4;
    int na = !!(a->akm & 1) + !!(a->akm & 2) + !!(a->akm & 4);
    p16(p + n, (u16)na); n += 2;
    static const u8 t[3] = {2, 6, 8};
    for (int b = 0; b < 3; b++) if (a->akm & (1 << b)) { p[n] = 0x00; p[n + 1] = 0x0F; p[n + 2] = 0xAC; p[n + 3] = t[b]; n += 4; }
    p[n++] = (u8)((a->mfpc ? 0x80 : 0) | (a->mfpr ? 0x40 : 0)); p[n++] = 0;
    p[0] = 48; p[1] = (u8)(n - 2);
    return n;
}

static int ap_ies(ap_t *a, u8 *p) {
    int n = 0;
    usize sl = strlen(a->ssid);
    p[n++] = 0; p[n++] = (u8)sl; memcpy(p + n, a->ssid, sl); n += (int)sl;
    if (a->ch > 14) { static const u8 r[] = {1, 8, 0x8C, 0x12, 0x98, 0x24, 0xB0, 0x48, 0x60, 0x6C}; memcpy(p + n, r, sizeof r); n += sizeof r; }
    else { static const u8 r[] = {1, 8, 0x82, 0x84, 0x8B, 0x96, 0x0C, 0x12, 0x18, 0x24}; memcpy(p + n, r, sizeof r); n += sizeof r; }
    p[n++] = 3; p[n++] = 1; p[n++] = (u8)a->ch;
    p[n++] = 5; p[n++] = 4; p[n++] = 0; p[n++] = 2; p[n++] = 0; p[n++] = 0;           /* TIM, DTIM 2 */
    if (a->akm) n += ap_rsn(a, p + n);
    if (a->h2e) { p[n++] = 244; p[n++] = 1; p[n++] = 0x20; }
    if (a->ht) {
        p[n++] = 45; p[n++] = 26; memset(p + n, 0, 26); p16(p + n, 0x016E); p[n + 3] = 0xFF; p[n + 4] = 0xFF; n += 26;
        p[n++] = 61; p[n++] = 22; memset(p + n, 0, 22); p[n] = (u8)a->ch; p[n + 1] = (u8)(a->sec_off | (a->sec_off ? 4 : 0)); n += 22;
    }
    if (a->vht) {
        p[n++] = 191; p[n++] = 12; memset(p + n, 0, 12);
        u32 vi = 0x03800020 | 0x10;                                         /* SGI80, RX LDPC */
        for (int i = 0; i < 4; i++) p[n + i] = (u8)(vi >> (8 * i));
        p16(p + n + 4, 0xFFFA); p16(p + n + 8, 0xFFFA); n += 12;
        p[n++] = 192; p[n++] = 5; p[n] = 1; p[n + 1] = (u8)a->seg0; p[n + 2] = 0; p16(p + n + 3, 0xFFFC); n += 5;
    }
    if (a->wmm) { static const u8 w[] = {221, 7, 0x00, 0x50, 0xF2, 0x02, 0x01, 0x01, 0x00}; memcpy(p + n, w, sizeof w); n += sizeof w; }
    return n;
}

static void ap_bss_frame(ap_t *a, u8 st, const u8 *dst) {
    u8 f[512];
    int n = mkhdr(a, f, (u8)(st << 4), 0, dst, a->bssid, a->bssid);
    memset(f + n, 0, 8); n += 8;
    p16(f + n, 100); n += 2;
    p16(f + n, a->akm ? 0x0011 : 0x0001); n += 2;
    n += ap_ies(a, f + n);
    air(f, n);
}

static void aps_beacon(void) {
    if (now_ms % 100) return;
    for (int i = 0; i < naps; i++) if (aps[i].ch == cur_ch) ap_bss_frame(&aps[i], 8, BC);
}

/* ---------------------------------------------------------------- CCMP de gestão e BIP do lado do AP */
static int t_ccmp_mgmt(bool enc, const u8 tk[16], u64 pn, const u8 *in, int len, u8 *out, u64 *pn_out) {
    u8 aad[22], nonce[13];
    aad[0] = in[0]; aad[1] = (u8)((in[1] & ~0x38) | 0x40);
    memcpy(aad + 2, in + 4, 18); aad[20] = in[22] & 0x0F; aad[21] = 0;
    nonce[0] = 0x10; memcpy(nonce + 1, in + 10, 6);
    if (enc) {
        memcpy(out, in, 24); out[1] |= 0x40;
        u8 *c = out + 24;
        c[0] = (u8)pn; c[1] = (u8)(pn >> 8); c[2] = 0; c[3] = 0x20;
        for (int i = 0; i < 4; i++) c[4 + i] = (u8)(pn >> (16 + 8 * i));
        for (int i = 0; i < 6; i++) nonce[7 + i] = (u8)(pn >> (40 - 8 * i));
        memcpy(out + 32, in + 24, (usize)(len - 24));
        wpa_ccm_encrypt(tk, nonce, aad, 22, out + 32, (usize)(len - 24), out + 32 + (len - 24));
        return len + 16;
    }
    if (len < 24 + 16 || !(in[1] & 0x40)) return -1;
    const u8 *c = in + 24;
    u64 p = (u64)c[0] | (u64)c[1] << 8 | (u64)c[4] << 16 | (u64)c[5] << 24 | (u64)c[6] << 32 | (u64)c[7] << 40;
    for (int i = 0; i < 6; i++) nonce[7 + i] = (u8)(p >> (40 - 8 * i));
    int pl = len - 24 - 16;
    memcpy(out, in, 24); out[1] &= ~0x40;
    memcpy(out + 24, c + 8, (usize)pl);
    if (!wpa_ccm_decrypt(tk, nonce, aad, 22, out + 24, (usize)pl, c + 8 + pl)) return -1;
    if (pn_out) *pn_out = p;
    return 24 + pl;
}

/* quadro de gestão do AP para a estação, cifrado se 'prot' */
static void ap_mgmt(ap_t *a, u8 st, const u8 *body, int bl, bool prot) {
    u8 f[512], e[600];
    int n = mkhdr(a, f, (u8)(st << 4), 0, STA, a->bssid, a->bssid);
    memcpy(f + n, body, (usize)bl); n += bl;
    if (prot) air(e, t_ccmp_mgmt(true, a->ptk + 32, ++a->pn, f, n, e, NULL)); else air(f, n);
}

static void ap_bcast_deauth_bip(ap_t *a, bool good_mic) {
    u8 f[64];
    int n = mkhdr(a, f, 0xC0, 0, BC, a->bssid, a->bssid);
    p16(f + n, 7); n += 2;
    u8 *m = f + n;
    m[0] = 76; m[1] = 16; p16(m + 2, 4);
    a->ipn++;
    for (int i = 0; i < 6; i++) m[4 + i] = (u8)(a->ipn >> (8 * i));
    memset(m + 10, 0, 8);
    n += 18;
    u8 b[64], mic[16];
    b[0] = f[0]; b[1] = f[1] & ~0x38; memcpy(b + 2, f + 4, 18); memcpy(b + 20, f + 24, (usize)(n - 24));
    aes_cmac(a->igtk, b, (usize)(20 + n - 24), mic);
    memcpy(m + 10, mic, 8);
    if (!good_mic) m[10] ^= 1;
    air(f, n);
}

/* ---------------------------------------------------------------- EAPOL do lado do AP */
static int ap_ver(ap_t *a) { return a->use_akm == 2 ? 2 : a->use_akm == 6 ? 3 : 0; }
static void ap_mic(ap_t *a, const u8 *fr, usize len, u8 mic[16]) {
    if (a->use_akm == 2) wpa_eapol_mic(a->ptk, fr, len, mic); else aes_cmac(a->ptk, fr, len, mic);
}
static void ap_derive(ap_t *a, const u8 *snonce) {
    if (a->use_akm == 2) { wpa_ptk(a->pmk, a->bssid, STA, a->anonce, snonce, a->ptk); return; }
    u8 d[76];
    int c1 = memcmp(a->bssid, STA, 6) < 0;
    memcpy(d, c1 ? a->bssid : STA, 6); memcpy(d + 6, c1 ? STA : a->bssid, 6);
    int c2 = memcmp(a->anonce, snonce, 32) < 0;
    memcpy(d + 12, c2 ? a->anonce : snonce, 32); memcpy(d + 44, c2 ? snonce : a->anonce, 32);
    wpa_kdf_sha256(a->pmk, 32, "Pairwise key expansion", d, 76, a->ptk, 384);
}

/* dados do AP para a estação: QoS se 'tid' >= 0 */
static int ap_data_frame(ap_t *a, u8 *out, const u8 *dst, int tid, bool amsdu, u16 seq, const u8 *body, int bl, bool enc) {
    u8 f[2400];
    int n = 0;
    f[0] = tid >= 0 ? 0x88 : 0x08; f[1] = 0x02; f[2] = f[3] = 0;
    memcpy(f + 4, dst, 6); memcpy(f + 10, a->bssid, 6); memcpy(f + 16, a->bssid, 6);
    p16(f + 22, (u16)(seq << 4)); n = 24;
    if (tid >= 0) { f[n++] = (u8)(tid | (amsdu ? 0x80 : 0)); f[n++] = 0; }
    memcpy(f + n, body, (usize)bl); n += bl;
    if (!enc) { memcpy(out, f, (usize)n); return n; }
    return ccmp_encrypt_frame((dst[0] & 1) ? a->gtk : a->ptk + 32, ++a->pn, (dst[0] & 1) ? 1 : 0, f, (u16)n, out);
}

static void ap_eapol(ap_t *a, u16 info, const u8 *nonce, const u8 *kd, int kdl) {
    u8 b[300];
    memset(b, 0, sizeof b);
    static const u8 llc[8] = {0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x88, 0x8E};
    memcpy(b, llc, 8);
    u8 *e = b + 8, *k = e + 4;
    u16 body = (u16)(95 + kdl);
    e[0] = 2; e[1] = 3; e[2] = (u8)(body >> 8); e[3] = (u8)body;
    k[0] = 2; k[1] = (u8)(info >> 8); k[2] = (u8)info; k[3] = 0; k[4] = 16;
    for (int i = 0; i < 8; i++) k[5 + i] = (u8)(a->replay >> (56 - 8 * i));
    if (nonce) memcpy(k + 13, nonce, 32);
    k[93] = (u8)(kdl >> 8); k[94] = (u8)kdl;
    memcpy(k + 95, kd, (usize)kdl);
    if (info & 0x0100) ap_mic(a, e, 4u + body, k + 77);
    u8 f[400];
    air(f, ap_data_frame(a, f, STA, a->wmm ? 7 : -1, false, a->seq++, b, 8 + 4 + body, false));
}

static void ap_msg3(ap_t *a) {
    u8 kd[200];
    int n = ap_rsn(a, kd);
    kd[n++] = 0xDD; kd[n++] = 22; kd[n++] = 0x00; kd[n++] = 0x0F; kd[n++] = 0xAC; kd[n++] = 1; kd[n++] = 1; kd[n++] = 0;
    memcpy(kd + n, a->gtk, 16); n += 16;
    if (a->pmf) {
        kd[n++] = 0xDD; kd[n++] = 28; kd[n++] = 0x00; kd[n++] = 0x0F; kd[n++] = 0xAC; kd[n++] = 9;
        p16(kd + n, 4); n += 2;
        for (int i = 0; i < 6; i++) kd[n++] = (u8)(a->ipn >> (8 * i));
        memcpy(kd + n, a->igtk, 16); n += 16;
    }
    kd[n++] = 0xDD;
    while (n % 8) kd[n++] = 0;
    u8 w[208];
    wpa_key_wrap(a->ptk + 16, kd, (usize)n, w);
    a->replay++;
    ap_eapol(a, (u16)(ap_ver(a) | 0x0008 | 0x0040 | 0x0080 | 0x0100 | 0x0200 | 0x1000), a->anonce, w, n + 8);
    a->hs = 3;
}

static void ap_handle_eapol(ap_t *a, const u8 *p, int len) {
    if (len < 99) return;
    const u8 *k = p + 4;
    u16 info = (u16)(k[1] << 8 | k[2]);
    a->ver_seen = info & 7;
    u8 copy[400], mic[16];
    memcpy(copy, p, (usize)len);
    memset(copy + 4 + 77, 0, 16);
    if (a->hs == 1 && (info & 0x0008)) {                                    /* mensagem 2 */
        ap_derive(a, k + 13);
        ap_mic(a, copy, 4u + g16be(p + 2), mic);
        if (memcmp(mic, k + 77, 16)) { printf("  (AP: MIC da mensagem 2 errado)\n"); return; }
        u16 kl = g16be(k + 93);
        a->msg2_ie_ok = kl == a->rsn_len && !memcmp(k + 95, a->rsn, (usize)kl);
        ap_msg3(a);
        return;
    }
    if (a->hs == 3) {                                                       /* mensagem 4 */
        ap_mic(a, copy, 4u + g16be(p + 2), mic);
        if (!memcmp(mic, k + 77, 16)) a->hs = 4;
    }
}

static void ap_auth_reply(ap_t *a, u16 alg, u16 seq, u16 status, const u8 *body, int bl) {
    u8 b[256];
    p16(b, alg); p16(b + 2, seq); p16(b + 4, status);
    memcpy(b + 6, body, (usize)bl);
    ap_mgmt(a, 11, b, 6 + bl, false);
}

static void ap_sae(ap_t *a, const u8 *f, int len) {
    u16 seq = g16(f + 26), status = g16(f + 28);
    const u8 *b = f + 30;
    int bl = len - 30;
    if (seq == 1) {
        a->commits++;
        if (status != (a->h2e ? 126 : 0)) a->sae_status_bad++;
        bool tok = false;
        const u8 *sc = b + 2;
        if (!a->h2e && bl == 2 + 16 + 96) { tok = true; a->token_ok = !memcmp(b + 2, "TOKEN-DO-AP-1234", 16); sc = b + 18; }
        if (a->h2e && bl >= 98 + 3 + 16 && b[98] == 255 && b[100] == 93) { tok = true; a->token_ok = !memcmp(b + 101, "TOKEN-DO-AP-1234", 16); }
        if (a->want_token && !tok) {
            u8 r[32];
            p16(r, 19);
            if (a->h2e) { r[2] = 255; r[3] = 17; r[4] = 93; memcpy(r + 5, "TOKEN-DO-AP-1234", 16); ap_auth_reply(a, 3, 1, 76, r, 21); }
            else { memcpy(r + 2, "TOKEN-DO-AP-1234", 16); ap_auth_reply(a, 3, 1, 76, r, 18); }
            return;
        }
        if (a->sae_reject) { ap_auth_reply(a, 3, 1, 1, NULL, 0); return; }
        memset(&a->sae, 0, sizeof a->sae);
        if (a->h2e) { u8 pt[64]; sae_derive_pt(pt, (const u8 *)a->ssid, strlen(a->ssid), a->pass, NULL); sae_pwe_h2e(&a->sae, pt, a->bssid, STA); }
        else sae_pwe_hnp(&a->sae, a->bssid, STA, a->pass);
        sae_commit(&a->sae, NULL, NULL);
        if (!sae_process_commit(&a->sae, sc, sc + 32)) { ap_auth_reply(a, 3, 1, 1, NULL, 0); return; }
        u8 r[98];
        p16(r, 19); memcpy(r + 2, a->sae.scalar, 32); memcpy(r + 34, a->sae.elem, 64);
        ap_auth_reply(a, 3, 1, a->h2e ? 126 : 0, r, 98);
        return;
    }
    if (seq == 2) {
        if (bl < 34 || !sae_check_confirm(&a->sae, g16(b), b + 2)) { ap_auth_reply(a, 3, 2, 15, NULL, 0); return; }
        u8 r[34];
        p16(r, sae_confirm(&a->sae, r + 2));
        ap_auth_reply(a, 3, 2, 0, r, 34);
        memcpy(a->pmk, a->sae.pmk, 32);
    }
}

static void ap_assoc(ap_t *a, const u8 *f, int len) {
    const u8 *ie = f + 28;
    int il = len - 28;
    a->rsn_len = 0;
    a->sta_ht = a->sta_vht = a->sta_wmm = a->sta_rsnxe = false;
    for (int i = 0; i + 2 <= il && i + 2 + ie[i + 1] <= il; i += 2 + ie[i + 1]) {
        const u8 *e = ie + i + 2;
        if (ie[i] == 48) {
            memcpy(a->rsn, ie + i, (usize)(2 + ie[i + 1])); a->rsn_len = 2 + ie[i + 1];
            a->use_akm = e[2 + 4 + 2 + 4 + 2 + 3];
            a->sta_rsn_caps = e[2 + 4 + 2 + 4 + 2 + 4];
        }
        if (ie[i] == 244) { a->sta_rsnxe = true; memcpy(a->rsn + a->rsn_len, ie + i, 3); a->rsn_len += 3; }
        if (ie[i] == 45) { a->sta_ht = true; a->sta_ht_info = g16(e); }
        if (ie[i] == 191) { a->sta_vht = true; a->sta_vht_info = (u32)e[0] | (u32)e[1] << 8 | (u32)e[2] << 16 | (u32)e[3] << 24; }
        if (ie[i] == 221 && ie[i + 1] >= 5 && e[0] == 0x00 && e[1] == 0x50 && e[2] == 0xF2 && e[3] == 2) a->sta_wmm = true;
    }
    if (!a->rsn_len) a->use_akm = 0;
    a->pmf = a->mfpc && (a->sta_rsn_caps & 0x80);
    u8 r[64];
    p16(r, 0x0011); p16(r + 2, 0); p16(r + 4, 0xC001);
    r[6] = 1; r[7] = 4; r[8] = 0x8C; r[9] = 0x12; r[10] = 0x98; r[11] = 0x24;
    ap_mgmt(a, 1, r, 12, false);
    if (a->use_akm == 2 || a->use_akm == 6) wpa_psk(a->pass, (const u8 *)a->ssid, strlen(a->ssid), a->pmk);
    a->hs = 0;
    a->sta_pn = a->sta_mpn = 0;
    if (a->use_akm) {
        for (int i = 0; i < 32; i++) a->anonce[i] = (u8)(0xA0 + i);
        for (int i = 0; i < 16; i++) { a->gtk[i] = (u8)(0x30 + i); a->igtk[i] = (u8)(0x60 + i); }
        a->replay++;
        ap_eapol(a, (u16)(ap_ver(a) | 0x0008 | 0x0080), a->anonce, NULL, 0);
        a->hs = 1;
    }
}

static void ap_data_in(ap_t *a, const u8 *f, int len) {
    static u8 buf[4096];
    const u8 *p = f;
    int pl = len;
    if (f[1] & 0x40) {
        u64 pn;
        pl = ccmp_decrypt_frame(a->ptk + 32, f, (u16)len, buf, &pn);
        if (pl < 0 || pn <= a->sta_pn) { printf("  (AP: dados cifrados recusados)\n"); return; }
        a->sta_pn = pn;
        p = buf;
    }
    bool qos = p[0] & 0x80;
    int hl = 24 + (qos ? 2 : 0);
    const u8 *llc = p + hl;
    int ll = pl - hl;
    if (ll >= 8 && llc[6] == 0x88 && llc[7] == 0x8E) { ap_handle_eapol(a, llc + 8, ll - 8); return; }
    a->data_n++;
    if (qos) a->data_qos++;
    a->last_data_len = MIN(ll, (int)sizeof a->last_data);
    memcpy(a->last_data, llc, (usize)a->last_data_len);
}

static void ap_rx(const u8 *f, int len) {
    int type = (f[0] >> 2) & 3, st = f[0] >> 4;
    if (type == 0 && st == 4) {                                             /* probe request */
        probes_on_ch[cur_ch]++;
        for (int i = 0; i < naps; i++) if (aps[i].ch == cur_ch) {
            aps[i].probe_n++;
            const u8 *ie = f + 24;
            for (int k = 0; k + 2 <= len - 24 && k + 2 + ie[k + 1] <= len - 24; k += 2 + ie[k + 1])
                if (ie[k] == 1) for (int j = 0; j < ie[k + 1]; j++) { u8 r = ie[k + 2 + j] & 0x7F; if (r == 2 || r == 4 || r == 11 || r == 22) aps[i].probe_rates_cck++; }
            ap_bss_frame(&aps[i], 5, STA);
        }
        return;
    }
    ap_t *a = NULL;
    for (int i = 0; i < naps; i++) if (!memcmp(f + 4, aps[i].bssid, 6)) a = &aps[i];
    if (!a || a->ch != cur_ch) return;
    if (type == 0) {
        u8 buf[600];
        bool prot = false;
        if (f[1] & 0x40) {
            u64 pn;
            int n = t_ccmp_mgmt(false, a->ptk + 32, 0, f, len, buf, &pn);
            if (n < 0 || pn <= a->sta_pn) { printf("  (AP: gestão cifrada recusada)\n"); return; }
            a->sta_pn = pn;
            f = buf; len = n; prot = true;
        }
        if (st == 11) {
            if (g16(f + 24) == 3) ap_sae(a, f, len);
            else ap_auth_reply(a, 0, 2, 0, NULL, 0);
        } else if (st == 0) ap_assoc(a, f, len);
        else if (st == 13) {
            a->act_n++; a->last_act_prot = prot;
            a->last_act_len = MIN(len - 24, 64); memcpy(a->last_act, f + 24, (usize)a->last_act_len);
            if (f[24] == 8 && f[25] == 0 && !a->no_saq_reply) { u8 r[4] = {8, 1, f[26], f[27]}; ap_mgmt(a, 13, r, 4, a->pmf); }
        } else if (st == 12) { a->deauth_n++; a->last_deauth_prot = prot; }
        return;
    }
    if (type == 2 && (f[1] & 3) == 1) ap_data_in(a, f, len);
}

static ap_t *add_ap(const char *ssid, const char *pass, int last, int ch) {
    ap_t *a = &aps[naps++];
    memset(a, 0, sizeof *a);
    a->ssid = ssid; a->pass = pass; a->ch = ch;
    static const u8 b[6] = {0x0A, 0x00, 0x00, 0x00, 0x00, 0x00};
    memcpy(a->bssid, b, 6); a->bssid[5] = (u8)last;
    return a;
}

/* ================================================================ utilitários do teste */
static void step(int ms) { while (ms-- > 0) { now_ms++; wifi_poll(); } }
static int state_now(void) { wifi_status_t s; wifi_status(&s); return s.state; }
static int run_until_settled(int max_ms) {
    for (int i = 0; i < max_ms; i++) { step(1); int s = state_now(); if (s == WIFI_CONNECTED || s == WIFI_FAILED) break; }
    return state_now();
}
static void scan(void) { wifi_scan(); for (int i = 0; i < 20000 && state_now() == WIFI_SCANNING; i++) step(1); }
static int drain(int *ids, int max) {
    u8 b[2048];
    int n = 0, l;
    while ((l = nd->recv(b, sizeof b)) > 0)
        if (l > 14 && b[12] == 0x08 && b[13] == 0x00 && n < max) { int v = -1; sscanf((char *)b + 14, "pkt%d", &v); ids[n++] = v; }
    return n;
}
static int mk_llc(u8 *o, const char *text) {
    static const u8 llc[8] = {0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x08, 0x00};
    memcpy(o, llc, 8);
    int l = (int)strlen(text) + 1;
    memcpy(o + 8, text, (usize)l);
    return 8 + l;
}
static void ap_send_pkt(ap_t *a, int tid, u16 seq, int id) {
    u8 body[64], f[256];
    char t[16]; snprintf(t, sizeof t, "pkt%d", id);
    int bl = mk_llc(body, t);
    air(f, ap_data_frame(a, f, STA, tid, false, seq, body, bl, a->use_akm != 0));
}
static void reset_aps(void) { naps = 0; rqh = rqt = 0; bss_n = bss_null_n = 0; last_bw = 0; }

/* ================================================================ casos */
static void t_vectors(void) {
    u8 tk[16], in[64], out[128];
    unhex("c97c1f67ce371185514a8a19f2bdd52f", tk);
    unhex("0848c32c0fd2e128a57c5030f1844408abaea5b8fcba8033f8ba1a55d02f85ae967bb62fb6cda8eb7e78a050", in);
    u16 n = ccmp_encrypt_frame(tk, 0xB5039776E70CULL, 0, in, 44, out);
    u8 w2[60];
    unhex("0848c32c0fd2e128a57c5030f1844408abaea5b8fcba80330ce70020769703b5f3d0a2fe9a3dbf2342a643e43246e80c3c04d0197845ce0b16f97623", w2);
    CHECK(n == 60 && !memcmp(out, w2, 60), "CCMP: vetor do 802.11 (M.6.4) cifrado igual, com o MIC");
    u8 dec[64]; u64 pn;
    CHECK(ccmp_decrypt_frame(tk, out, n, dec, &pn) == 44 && pn == 0xB5039776E70CULL && !memcmp(dec + 24, in + 24, 20), "CCMP: decifra o vetor e devolve o PN");
    out[40] ^= 1;
    CHECK(ccmp_decrypt_frame(tk, out, n, dec, &pn) < 0, "CCMP: um bit trocado é recusado");
    u8 k[16], m[16], mac[16], e1[16], e2[16];
    unhex("2b7e151628aed2a6abf7158809cf4f3c", k);
    unhex("6bc1bee22e409f96e93d7e117393172a", m);
    unhex("bb1d6929e95937287fa37d129b756746", e1);
    unhex("070a16b46b4d4144f79bdd9dd04a287c", e2);
    aes_cmac(k, m, 0, mac);
    bool c1 = !memcmp(mac, e1, 16);
    aes_cmac(k, m, 16, mac);
    CHECK(c1 && !memcmp(mac, e2, 16), "AES-CMAC: RFC 4493 exemplos 1 e 2 (MIC do EAPOL AKM 6/8 e BIP)");
}

static void t_scan(void) {
    reset_aps();
    ap_t *a1 = add_ap("Casa-24", "senha-boa-123", 1, 6); a1->akm = 1; a1->wmm = a1->ht = true;
    ap_t *a2 = add_ap("Casa-5", "segredo3", 2, 36); a2->akm = 4; a2->mfpc = a2->mfpr = true; a2->wmm = a2->ht = a2->vht = true; a2->sec_off = 1; a2->seg0 = 42;
    ap_t *a3 = add_ap("Cafe", NULL, 3, 1);
    ap_t *a4 = add_ap("DFS-100", "senha-boa-123", 4, 100); a4->akm = 1;
    ap_t *a5 = add_ap("Empresa", "x", 5, 11);
    (void)a3;
    a5->akm = 8;                                                            /* RSN sem nenhum AKM pessoal (802.1X) */
    scan();
    wifi_network_t l[16];
    int n = wifi_networks(l, 16);
    int sec[8] = {-1, -1, -1, -1, -1, -1, -1, -1}, sup[8] = {0};
    for (int i = 0; i < n; i++) for (int j = 0; j < naps; j++) if (!strcmp(l[i].ssid, aps[j].ssid)) { sec[j] = l[i].security; sup[j] = l[i].supported; }
    CHECK(n == 5, "varredura acha as 5 redes (%d)", n);
    CHECK(sec[0] == WIFI_SEC_WPA2_PSK && sup[0], "WPA2-PSK suportada");
    CHECK(sec[1] == WIFI_SEC_WPA3_SAE && sup[1], "WPA3-SAE (PMF obrigatório) suportada");
    CHECK(sec[2] == WIFI_SEC_OPEN && sup[2], "aberta suportada");
    CHECK(sec[3] == WIFI_SEC_WPA2_PSK, "rede no canal DFS 100 achada só pelo beacon");
    CHECK(sec[4] == WIFI_SEC_ENTERPRISE && !sup[4], "RSN sem AKM pessoal = empresarial, não suportada");
    CHECK(probes_on_ch[100] == 0 && probes_on_ch[52] == 0 && probes_on_ch[13] == 0, "nenhum probe request nos canais passivos (DFS e 12/13)");
    CHECK(a2->probe_n > 0 && a2->probe_rates_cck == 0, "probe request em 5 GHz só com taxas OFDM");
    CHECK(a1->probe_n > 0 && a1->probe_rates_cck > 0, "probe request em 2,4 GHz com CCK");
}

static void t_open_legacy(void) {
    ap_t *a = &aps[2];
    CHECK(wifi_connect("Cafe", "") && run_until_settled(3000) == WIFI_CONNECTED, "conecta na rede aberta");
    CHECK(!a->sta_ht && !a->sta_wmm && !a->rsn_len, "associação sem HT, WMM nem RSN numa rede 802.11g");
    CHECK(bss_n == 1 && !last_bss.ht && last_bss.bw == 0 && last_bss.legacy == 0x00FF && last_bss.dtim_period == 2, "driver recebe a BSS legada (as 8 taxas do beacon, DTIM 2)");
    ap_t *dst = a;
    int before = dst->data_n;
    u8 e[64] = {0}; memcpy(e, a->bssid, 6); memcpy(e + 6, STA, 6); e[12] = 0x08; memcpy(e + 14, "oi", 3);
    nd->send(e, 17);
    CHECK(dst->data_n == before + 1 && dst->data_qos == 0, "dados sem QoS numa rede sem WMM");
    ap_send_pkt(a, -1, 100, 1);
    step(2);
    int ids[8];
    CHECK(drain(ids, 8) == 1 && ids[0] == 1, "dado em claro entregue como Ethernet");
    wifi_disconnect();
    CHECK(bss_null_n == 1 && a->deauth_n == 1, "desconectar manda deauth e avisa o driver");
}

static void t_psk_ht(void) {
    reset_aps();
    ap_t *a = add_ap("Casa-24", "senha-boa-123", 1, 6); a->akm = 1; a->wmm = a->ht = true;
    scan();
    CHECK(wifi_connect("Casa-24", "senha-boa-123") && run_until_settled(4000) == WIFI_CONNECTED, "WPA2-PSK: conecta (2,4 GHz, HT)");
    CHECK(a->use_akm == 2 && a->ver_seen == 2 && a->hs == 4 && a->msg2_ie_ok, "AKM 2, descritor v2, mensagem 2 com o RSN da associação, 4 vias até o fim");
    CHECK(a->sta_ht && a->sta_wmm && !a->sta_vht, "associação com HT e WMM, sem VHT em 2,4 GHz");
    CHECK((a->sta_ht_info & 0x0C) == 0x0C && (a->sta_ht_info & 0x1062) == 0x1062 && (a->sta_ht_info & 0x0100) && !(a->sta_ht_info & 0x0081),
          "HT: SMPS desligado, 40 MHz, SGI 20/40, RX STBC, sem LDPC nem TX STBC (0x%04x)", a->sta_ht_info);
    CHECK((a->sta_rsn_caps & 0xC0) == 0, "RSN sem PMF numa rede sem MFPC");
    CHECK(bss_n == 1 && last_bss.ht && !last_bss.vht && last_bss.bw == 0 && last_bss.ht_mcs == 0xFF && last_bss.sgi20, "driver: HT 20 MHz, MCS 0-7, SGI 20");
    /* dados: QoS e CCMP */
    u8 e[64] = {0}; memcpy(e, a->bssid, 6); memcpy(e + 6, STA, 6); e[12] = 0x08; memcpy(e + 14, "oi", 3);
    nd->send(e, 17);
    CHECK(a->data_n == 1 && a->data_qos == 1 && !memcmp(a->last_data + 8, "oi", 3), "dados da estação em QoS data, cifrados");
    ap_send_pkt(a, 0, 10, 1);
    ap_send_pkt(a, 0, 11, 2);
    step(2);
    int ids[32];
    CHECK(drain(ids, 32) == 2 && ids[0] == 1 && ids[1] == 2, "QoS data cifrado entregue");
    /* repetição de PN */
    u8 body[64], f[256];
    int bl = mk_llc(body, "pkt3");
    int fl = ap_data_frame(a, f, STA, 0, false, 12, body, bl, true);
    air(f, fl); air(f, fl);
    step(2);
    CHECK(drain(ids, 32) == 1 && ids[0] == 3, "o mesmo PN duas vezes: a cópia é descartada");
    /* A-MSDU com dois subquadros */
    u8 am[200];
    int o = 0;
    for (int s = 0; s < 2; s++) {
        u8 sub[64];
        char t[8]; snprintf(t, sizeof t, "pkt%d", 4 + s);
        int sl = mk_llc(sub, t);
        memcpy(am + o, STA, 6); memcpy(am + o + 6, a->bssid, 6); am[o + 12] = 0; am[o + 13] = (u8)sl;
        memcpy(am + o + 14, sub, (usize)sl);
        o += 14 + sl;
        if (s == 0) while (o % 4) am[o++] = 0;
    }
    air(f, ap_data_frame(a, f, STA, 0, true, 13, am, o, true));
    step(2);
    CHECK(drain(ids, 32) == 2 && ids[0] == 4 && ids[1] == 5, "A-MSDU vira dois quadros Ethernet");
    /* Block Ack no TID 5: janela de 32 a partir de 100 */
    u8 ad[9] = {3, 0, 7};
    p16(ad + 3, (u16)(2 | 5 << 2 | 32 << 6)); p16(ad + 5, 0); p16(ad + 7, 100 << 4);
    ap_mgmt(a, 13, ad, 9, false);
    step(2);
    CHECK(a->act_n == 1 && a->last_act[0] == 3 && a->last_act[1] == 1 && a->last_act[2] == 7 && g16(a->last_act + 3) == 0 &&
          ((g16(a->last_act + 5) >> 2) & 15) == 5 && (g16(a->last_act + 5) >> 6) == 32 && !a->last_act_prot, "ADDBA aceito (TID 5, janela 32, sem PMF: em claro)");
    u8 fr[8][256]; int frl[8];
    for (int s = 0; s < 6; s++) {                                           /* PN em ordem de sequência, como o AP faz */
        char t[8]; snprintf(t, sizeof t, "pkt%d", 100 + s);
        int l2 = mk_llc(body, t);
        frl[s] = ap_data_frame(a, fr[s], STA, 5, false, (u16)(100 + s), body, l2, true);
    }
    int order[] = {1, 0, 3, 2, 5};
    for (int i = 0; i < 5; i++) air(fr[order[i]], frl[order[i]]);
    step(2);
    int got = drain(ids, 32);
    CHECK(got == 4 && ids[0] == 100 && ids[1] == 101 && ids[2] == 102 && ids[3] == 103, "A-MPDU fora de ordem sai em ordem (101 100 103 102 -> 100..103)");
    step(50);
    CHECK(drain(ids, 32) == 0, "o 105 espera o buraco do 104");
    step(80);
    got = drain(ids, 32);
    CHECK(got == 1 && ids[0] == 105, "depois de 100 ms a reordenação desiste do 104 e entrega o 105");
    air(fr[4], frl[4]);
    step(2);
    CHECK(drain(ids, 32) == 0, "o 104 atrasado (atrás da janela) é descartado");
    air(fr[2], frl[2]);
    step(2);
    CHECK(drain(ids, 32) == 0, "repetido dentro da sessão é descartado");
    /* BAR para 120: os de 106..119 não vêm; 120 entra direto */
    u8 bar[20];
    bar[0] = 0x84; bar[1] = 0; bar[2] = bar[3] = 0;
    memcpy(bar + 4, STA, 6); memcpy(bar + 10, a->bssid, 6);
    p16(bar + 16, (u16)(5 << 12 | 4)); p16(bar + 18, 120 << 4);
    char t[8]; snprintf(t, sizeof t, "pkt%d", 129);
    int l3 = mk_llc(body, t);
    u8 f2[256];
    int fl129 = ap_data_frame(a, f2, STA, 5, false, 120, body, l3, true);    /* PN na ordem da sequência */
    snprintf(t, sizeof t, "pkt%d", 130);
    l3 = mk_llc(body, t);
    int fl130 = ap_data_frame(a, f, STA, 5, false, 121, body, l3, true);
    air(f, fl130);                                                          /* 121 antes do BAR: fica guardado */
    air(bar, 20);
    step(2);
    CHECK(drain(ids, 32) == 0, "BAR move a janela para 120 (121 continua esperando)");
    air(f2, fl129);
    step(2);
    got = drain(ids, 32);
    CHECK(got == 2 && ids[0] == 129 && ids[1] == 130, "o 120 chega e solta o 121 guardado");
    u8 dl[6] = {3, 2};
    p16(dl + 2, (u16)(0x0800 | 5 << 12)); p16(dl + 4, 37);
    ap_mgmt(a, 13, dl, 6, false);
    step(2);
    ap_send_pkt(a, 5, 3000, 7);
    step(2);
    CHECK(drain(ids, 32) == 1 && ids[0] == 7, "DELBA: o TID volta a entregar sem reordenar");
    /* economia de energia */
    CHECK(ps_on_n == 0, "sem economia de energia com tráfego recente");
    step(5200);
    CHECK(ps_on_n == 1, "5 s sem tráfego: o rádio entra em economia de energia");
    nd->send(e, 17);
    CHECK(ps_off_n == 1 && a->data_n == 2, "o envio acorda o rádio antes de transmitir");
    wifi_disconnect();
    CHECK(a->deauth_n == 1 && !a->last_deauth_prot && bss_null_n == 1, "saída: deauth em claro (sem PMF)");
}

static void t_sae_vht(bool h2e, bool token) {
    reset_aps();
    ap_t *a = add_ap("Casa-5", "segredo3", 2, 36);
    a->akm = 4; a->mfpc = a->mfpr = true; a->wmm = a->ht = a->vht = true; a->sec_off = 1; a->seg0 = 42;
    a->h2e = h2e; a->want_token = token;
    scan();
    const char *tag = h2e ? (token ? "SAE H2E com token" : "SAE H2E") : (token ? "SAE com token" : "SAE");
    CHECK(wifi_connect("Casa-5", "segredo3") && run_until_settled(6000) == WIFI_CONNECTED, "%s: conecta (5 GHz, VHT80, PMF obrigatório)", tag);
    CHECK(a->sae_status_bad == 0, "%s: commit com o código de status certo (%s)", tag, h2e ? "126" : "0");
    if (token) CHECK(a->commits == 2 && a->token_ok, "%s: o commit é repetido com o token do AP", tag);
    CHECK(a->use_akm == 8 && a->ver_seen == 0 && a->hs == 4 && a->msg2_ie_ok, "%s: AKM 8, descritor v0 (AES-CMAC), 4 vias com o PMK do SAE", tag);
    CHECK((a->sta_rsn_caps & 0xC0) == 0xC0 && a->pmf, "%s: RSN com MFPC e MFPR", tag);
    CHECK(a->sta_rsnxe == h2e, "%s: RSNXE %s", tag, h2e ? "presente" : "ausente");
    if (h2e && !token) {
        CHECK(a->sta_vht && a->sta_ht && a->sta_wmm && (a->sta_vht_info & 0x20) && !(a->sta_vht_info & 0x10) && ((a->sta_vht_info >> 23) & 7) == 7,
              "VHT: SGI80, sem LDPC, A-MPDU de 1 MiB (0x%08x)", a->sta_vht_info);
        CHECK(last_p == 36 && last_c == 42 && last_bw == 2, "canal 36, centro 42, 80 MHz no driver (%d/%d/%d)", last_p, last_c, last_bw);
        CHECK(last_bss.vht && last_bss.bw == 2 && last_bss.sgi80 && !last_bss.ldpc && last_bss.vht_mcs_map == 0xFFFA && (last_bss.legacy & 0xF) == 0,
              "driver: VHT 80 MHz, SGI80, mapa de MCS do AP, sem CCK");
    }
    /* ADDBA cifrado */
    u8 ad[9] = {3, 0, 9};
    p16(ad + 3, (u16)(2 | 0 << 2 | 64 << 6)); p16(ad + 5, 0); p16(ad + 7, 50 << 4);
    ap_mgmt(a, 13, ad, 9, false);
    step(2);
    CHECK(a->act_n == 0, "%s: ADDBA em claro com PMF é ignorado", tag);
    ap_mgmt(a, 13, ad, 9, true);
    step(2);
    CHECK(a->act_n == 1 && a->last_act_prot && a->last_act[1] == 1, "%s: ADDBA cifrado aceito, resposta cifrada", tag);
    /* SA Query pedida pelo AP */
    u8 sq[4] = {8, 0, 0x5A, 0xA5};
    ap_mgmt(a, 13, sq, 4, true);
    step(2);
    CHECK(a->act_n == 2 && a->last_act_prot && a->last_act[0] == 8 && a->last_act[1] == 1 && a->last_act[2] == 0x5A && a->last_act[3] == 0xA5,
          "%s: responde a SA Query do AP (cifrada, mesmo identificador)", tag);
    /* deauth em claro: SA Query; o AP responde, continua conectado */
    u8 rs[2]; p16(rs, 7);
    ap_mgmt(a, 12, rs, 2, false);
    step(5);
    CHECK(a->act_n == 3 && a->last_act[0] == 8 && a->last_act[1] == 0 && a->last_act_prot, "%s: deauth em claro dispara a SA Query", tag);
    step(1500);
    CHECK(state_now() == WIFI_CONNECTED, "%s: o AP respondeu, a conexão fica", tag);
    /* dados */
    ap_send_pkt(a, 0, 50, 11);
    step(2);
    int ids[8];
    CHECK(drain(ids, 8) == 1 && ids[0] == 11, "%s: dados cifrados entregues", tag);
    /* BIP */
    ap_bcast_deauth_bip(a, false);
    step(2);
    CHECK(state_now() == WIFI_CONNECTED, "%s: deauth de difusão com MIC do BIP errado é ignorado", tag);
    if (h2e && !token) {
        wifi_disconnect();
        CHECK(a->deauth_n == 1 && a->last_deauth_prot, "saída com PMF: deauth cifrado");
        return;
    }
    int assoc_before = a->commits;
    ap_bcast_deauth_bip(a, true);
    step(2);
    CHECK(state_now() != WIFI_CONNECTED, "%s: deauth de difusão com BIP válido derruba o enlace", tag);
    CHECK(run_until_settled(8000) == WIFI_CONNECTED && a->commits > assoc_before && a->hs == 4,
          "%s: e a estação volta sozinha à rede (SAE de novo com a senha guardada)", tag);
    wifi_disconnect();
}

static void t_saq_timeout(void) {
    reset_aps();
    ap_t *a = add_ap("Casa-5", "segredo3", 2, 36);
    a->akm = 4; a->mfpc = true; a->wmm = a->ht = true; a->no_saq_reply = true;
    scan();
    CHECK(wifi_connect("Casa-5", "segredo3") && run_until_settled(6000) == WIFI_CONNECTED, "SAE sem MFPR (só MFPC): conecta");
    u8 rs[2]; p16(rs, 6);
    ap_mgmt(a, 12, rs, 2, false);
    step(500);
    CHECK(state_now() == WIFI_CONNECTED && a->act_n >= 2, "AP mudo: a SA Query é repetida (%d)", a->act_n);
    step(700);
    CHECK(state_now() != WIFI_CONNECTED, "sem resposta em 1 s: o enlace cai");
    CHECK(run_until_settled(8000) == WIFI_CONNECTED, "e a estação se associa de novo");
    wifi_disconnect();
}

/* AP some (sem beacons): a estação procura a rede de novo e entra no outro AP da mesma rede */
static void t_roam(void) {
    reset_aps();
    ap_t *a = add_ap("Escritorio", "senha-boa-123", 8, 1); a->akm = 1; a->wmm = a->ht = true;
    ap_t *b = add_ap("Escritorio", "senha-boa-123", 9, 11); b->akm = 1; b->wmm = b->ht = true;
    scan();
    CHECK(wifi_connect("Escritorio", "senha-boa-123") && run_until_settled(4000) == WIFI_CONNECTED, "rede com dois APs: conecta");
    wifi_status_t s; wifi_status(&s);
    ap_t *on = s.channel == 1 ? a : b, *other = on == a ? b : a;
    step(3000);
    CHECK(state_now() == WIFI_CONNECTED, "beacons chegando: continua conectado");
    on->ch = 0;                                                             /* desliga o AP */
    int ps_before = ps_off_n;
    step(9000);
    CHECK(state_now() == WIFI_CONNECTED && ps_off_n > ps_before, "8 s sem beacon em economia de energia: acorda o rádio e dá mais 2 s");
    step(2000);
    CHECK(state_now() != WIFI_CONNECTED, "acordado e ainda sem ouvir o AP: enlace perdido");
    CHECK(run_until_settled(20000) == WIFI_CONNECTED && other->hs == 4, "entra no outro AP da mesma rede com a PMK guardada");
    wifi_status(&s);
    CHECK(s.channel == other->ch, "agora no canal %d", s.channel);
    other->ch = 0;
    step(11000);
    for (int i = 0; i < 60000 && state_now() != WIFI_FAILED; i++) step(1);
    wifi_status(&s);
    CHECK(s.state == WIFI_FAILED, "sem nenhum AP da rede: desiste depois das tentativas (%s)", s.error);
    wifi_disconnect();
}

static void t_sae_wrong(void) {
    reset_aps();
    ap_t *a = add_ap("Casa-5", "segredo3", 2, 36); a->akm = 4; a->mfpc = a->mfpr = true;
    scan();
    wifi_connect("Casa-5", "errada");
    CHECK(run_until_settled(6000) == WIFI_FAILED, "SAE com a senha errada falha");
    wifi_status_t s; wifi_status(&s);
    CHECK(strstr(s.error, "Senha incorreta") != NULL, "e diz que a senha está errada (%s)", s.error);
}

static void t_transition(void) {
    reset_aps();
    ap_t *a = add_ap("Transicao", "senha-boa-123", 6, 149); a->akm = 1 | 4; a->mfpc = true; a->wmm = a->ht = true;
    scan();
    wifi_network_t l[4];
    int n = wifi_networks(l, 4);
    CHECK(n == 1 && l[0].security == WIFI_SEC_WPA2_PSK && l[0].supported, "transição WPA2/WPA3 aparece como WPA2 Pessoal");
    CHECK(wifi_connect("Transicao", "senha-boa-123") && run_until_settled(6000) == WIFI_CONNECTED && a->use_akm == 8, "transição: prefere o WPA3 (AKM 8)");
    wifi_status_t s; wifi_status(&s);
    CHECK(s.security == WIFI_SEC_WPA3_SAE, "status conectado diz WPA3");
    wifi_disconnect();
    a->sae_reject = true;
    CHECK(wifi_connect("Transicao", "senha-boa-123") && run_until_settled(6000) == WIFI_CONNECTED && a->use_akm == 2 && a->pmf,
          "AP recusa o SAE: volta ao WPA2-PSK com PMF opcional");
    wifi_disconnect();
}

static void t_psk256(void) {
    reset_aps();
    ap_t *a = add_ap("Sha256", "senha-boa-123", 7, 44); a->akm = 2; a->mfpc = true;
    scan();
    CHECK(wifi_connect("Sha256", "senha-boa-123") && run_until_settled(4000) == WIFI_CONNECTED, "PSK-SHA256: conecta");
    CHECK(a->use_akm == 6 && a->ver_seen == 3 && a->pmf, "AKM 6, descritor v3, PMF");
    wifi_disconnect();
    wifi_connect("Sha256", "senha-ruim-456");
    CHECK(run_until_settled(4000) == WIFI_FAILED, "PSK-SHA256 com a senha errada falha no MIC");
}

int main(void) {
    R.name = "rádio de teste";
    memcpy(R.mac, STA, 6);
    R.set_channel = r_setch; R.set_chan = r_setchan; R.tx = r_tx; R.rx = r_rx; R.poll = r_poll; R.bss = r_bss; R.powersave = r_ps;
    R.caps = WIFI_CAP_HT | WIFI_CAP_HT40 | WIFI_CAP_SGI20 | WIFI_CAP_SGI40 | WIFI_CAP_VHT | WIFI_CAP_VHT80 | WIFI_CAP_SGI80 | WIFI_CAP_RX_STBC;
    wifi_register_radio(&R);
    t_vectors();
    t_scan();
    t_open_legacy();
    t_psk_ht();
    t_sae_vht(false, false);
    t_sae_vht(true, false);
    t_sae_vht(false, true);
    t_sae_vht(true, true);
    t_saq_timeout();
    t_roam();
    t_sae_wrong();
    t_transition();
    t_psk256();
    int ids[64];
    drain(ids, 64);
    CHECK(g_live_allocs == 0, "nenhuma alocação do kernel presa no fim (%lld)", g_live_allocs);
    printf("ieee80211_host: %d/%d %s\n", oks, oks + fails, fails ? "FALHOU" : "ok");
    return fails ? 1 : 0;
}
