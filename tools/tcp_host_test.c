/* mOS — teste de host do TCP do kernel (kernel/net/tcp.c): escala de janela, fora de ordem e SACK.
 *
 * O tcp.c real roda contra um servidor de mentira: cada segmento que o mOS manda é capturado (ip_send_any) e o
 * teste responde com segmentos montados à mão (checksum certo) por tcp_input6. Cobre:
 *   1. SYN com MSS, escala de janela e SACK-permitted; SYN+ACK do servidor com escala 7 e SACK;
 *   2. janela anunciada com escala (512 KiB >> 4);
 *   3. segmentos fora de ordem guardados: ACK duplicado com o bloco SACK, o mais recente primeiro;
 *      o buraco preenchido junta tudo e o ACK pula para o fim; os bytes chegam na ordem certa;
 *   4. FIN fora de ordem: vale quando o buraco é preenchido;
 *   5. servidor sem escala nem SACK: janela de 16 bits, ACK sem bloco SACK, fora de ordem ainda guardado;
 *   6. transferência de 4 MiB com 1 segmento em cada 37 perdido e pares trocados de ordem, servidor que reenvia só
 *      os buracos (remetente com SACK e placar): tudo chega íntegro e o servidor reenvia só o que se perdeu
 *      (com o tcp.c antigo, que descartava fora de ordem, tudo depois de cada buraco precisava ir de novo);
 *   7. abertura passiva: o SYN+ACK só leva escala/SACK se o SYN do cliente trouxe.
 *
 *   cc -std=gnu11 -w -DMOS_HOST_TEST -Ikernel/include -Itools tools/tcp_host_test.c kernel/net/tcp.c \
 *       -o /tmp/tcp-host && /tmp/tcp-host
 */
#include "../kernel/net/netpriv.h"
int printf(const char *fmt, ...);
void *malloc(usize n);
void free(void *p);

/* ------------------------------------------------------------------ kernel falso */
net_info_t g_net;
net6_info_t g6;
netdev_t *g_netdev;
const u8 IP6_ANY[16];
const u8 IP6_LOOPBACK[16] = {[15] = 1};
static u64 now_ms = 1000;
u64 timer_ticks(void) { return now_ms; }
static u32 rnd = 777;
u32 rand32(void) { rnd = rnd * 1103515245u + 12345u; return rnd; }
static u16 eport = 40000;
u16 net_ephemeral_port(void) { return eport++; }
void kprintf(const char *fmt, ...) { (void)fmt; }
void *kmalloc(usize n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
int memsock_state(int s) { return TCP_CLOSED; }
int memsock_send(int s, const void *d, int l) { return -1; }
int memsock_recv(int s, void *b, int m) { return -1; }

u32 inet_csum_add(u32 sum, const void *data, usize len) {
    const u8 *p = data;
    while (len > 1) { sum += (u32)((p[0] << 8) | p[1]); p += 2; len -= 2; }
    if (len) sum += (u32)(p[0] << 8);
    return sum;
}
u16 inet_csum_fold(u32 sum) { while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16); return (u16)~sum; }
void ip6_from_v4(u32 ip, u8 *o) { memset(o, 0, 10); o[10] = o[11] = 0xFF; wr32(o + 12, ip); }
bool ip6_is_v4mapped(const u8 *a) { static const u8 pre[12] = {[10] = 0xFF, [11] = 0xFF}; return !memcmp(a, pre, 12); }
u32 ip6_to_v4(const u8 *a) { return rd32(a + 12); }
bool ip6_eq(const u8 *a, const u8 *b) { return !memcmp(a, b, 16); }
bool ip6_is_any(const u8 *a) { return ip6_eq(a, IP6_ANY); }
bool ip6_is_local(const u8 *a) { return ip6_is_v4mapped(a) && ip6_to_v4(a) == g_net.ip; }
bool ip6_source_for(const u8 *dst, u8 *src) { ip6_from_v4(g_net.ip, src); return true; }
u32 l4_pseudo_sum(const u8 *src, const u8 *dst, u8 proto, u16 len) {
    u32 s = ip6_to_v4(src), d = ip6_to_v4(dst);
    return (s >> 16) + (s & 0xFFFF) + (d >> 16) + (d & 0xFFFF) + proto + len;
}

/* segmentos que o mOS mandou */
#define MAXS 4096
typedef struct { u32 seq, ack; u8 flags; u16 win; u8 opt[40]; int optlen; u16 dlen; } seg_t;
static seg_t out[MAXS];
static int nout;
bool ip_send_any(const u8 *src16, const u8 *dst16, u8 proto, const void *payload, u16 len) {
    const u8 *p = payload;
    if (nout >= MAXS) return true;
    seg_t *s = &out[nout++];
    int hl = (p[12] >> 4) * 4;
    s->seq = rd32(p + 4); s->ack = rd32(p + 8); s->flags = p[13]; s->win = rd16(p + 14);
    s->optlen = hl - 20; memcpy(s->opt, p + 20, s->optlen); s->dlen = (u16)(len - hl);
    return true;
}

/* ------------------------------------------------------------------ servidor falso */
#define MOS_IP 0x0A00020Fu
#define SRV_IP 0x0A000002u
static u8 me[16], srv[16];
static u16 cport, sport_ = 80;

static void inject(u32 seq, u32 ack, u8 flags, u16 win, const u8 *opt, int optlen, const u8 *data, u16 dlen) {
    static u8 seg[2000];
    int hl = 20 + optlen;
    memset(seg, 0, 20);
    wr16(seg, sport_); wr16(seg + 2, cport);
    wr32(seg + 4, seq); wr32(seg + 8, ack);
    seg[12] = (u8)((hl / 4) << 4); seg[13] = flags; wr16(seg + 14, win);
    if (optlen) memcpy(seg + 20, opt, optlen);
    if (dlen) memcpy(seg + hl, data, dlen);
    u16 total = (u16)(hl + dlen);
    u32 s = l4_pseudo_sum(srv, me, IPPROTO_TCP, total);
    wr16(seg + 16, inet_csum_fold(inet_csum_add(s, seg, total)));
    tcp_input6(srv, me, seg, total);
    tcp_tick(now_ms);          /* os ACKs saem no tick (ack_now) */
}

static int opt_find(const seg_t *s, u8 kind, const u8 **v) {
    for (int i = 0; i < s->optlen;) {
        u8 k = s->opt[i];
        if (k == 0) break;
        if (k == 1) { i++; continue; }
        u8 l = s->opt[i + 1];
        if (k == kind) { *v = s->opt + i + 2; return l - 2; }
        i += l;
    }
    return -1;
}
/* blocos SACK do segmento (até 4); devolve quantos */
static int sacks(const seg_t *s, u32 *l, u32 *r) {
    const u8 *v;
    int n = opt_find(s, 5, &v);
    if (n < 0) return 0;
    for (int i = 0; i < n / 8; i++) { l[i] = rd32(v + 8 * i); r[i] = rd32(v + 8 * i + 4); }
    return n / 8;
}

static int fails, passes;
static void check(const char *name, int cond) {
    if (cond) { passes++; printf("  ok    %s\n", name); }
    else { fails++; printf("  FALHA %s\n", name); }
}

static u8 pattern(u32 i) { return (u8)(i * 31u + (i >> 8) * 7u); }

#define ISS_SRV 5000000u
static int s_cli;
static u32 cli_iss;

/* abre uma conexão ativa; opts do SYN+ACK do servidor */
static void open_conn(const u8 *synack_opt, int optlen, u16 synack_win) {
    nout = 0;
    s_cli = tcp_connect(SRV_IP, 80);
    cport = eport - 1;
    cli_iss = out[0].seq;
    inject(ISS_SRV, cli_iss + 1, 0x12, synack_win, synack_opt, optlen, NULL, 0);
}

static int recv_all(u8 *buf, int cap) {
    int got = 0;
    for (;;) {
        int n = tcp_recv(s_cli, buf + got, cap - got);
        if (n <= 0) break;
        got += n;
    }
    return got;
}

int main(void) {
    g_net.ip = MOS_IP; g_net.configured = true;
    ip6_from_v4(MOS_IP, me); ip6_from_v4(SRV_IP, srv);
    static u8 data[4 << 20], got[4 << 20];
    for (u32 i = 0; i < sizeof data; i++) data[i] = pattern(i);
    const u8 *v;

    /* 1-2 */
    static const u8 full[] = {2, 4, 0x05, 0xB4, 1, 3, 3, 7, 1, 1, 4, 2};   /* MSS 1460, WS 7, SACK-permitted */
    open_conn(full, sizeof full, 65535);
    check("SYN leva MSS", opt_find(&out[0], 2, &v) == 2 && rd16(v) == 1460);
    check("SYN leva escala de janela 4", opt_find(&out[0], 3, &v) == 1 && v[0] == 4);
    check("SYN leva SACK-permitted", opt_find(&out[0], 4, &v) == 0);
    check("conexão estabelecida", tcp_state(s_cli) == TCP_OPEN && nout >= 2 && out[1].flags == 0x10);
    check("ACK anuncia 512 KiB com escala (campo = 32768)", out[1].win == 32768);
    u32 base = ISS_SRV + 1;

    /* 3: fora de ordem e SACK */
    nout = 0;
    inject(base, cli_iss + 1, 0x10, 1000, NULL, 0, data, 1460);
    inject(base + 2920, cli_iss + 1, 0x10, 1000, NULL, 0, data + 2920, 1460);
    u32 L[4], R[4];
    int ns = sacks(&out[nout - 1], L, R);
    check("fora de ordem: ACK duplicado em 1460", out[nout - 1].ack == base + 1460);
    check("fora de ordem: bloco SACK [2920, 4380)", ns == 1 && L[0] == base + 2920 && R[0] == base + 4380);
    inject(base + 5840, cli_iss + 1, 0x10, 1000, NULL, 0, data + 5840, 1460);
    ns = sacks(&out[nout - 1], L, R);
    check("dois buracos: o bloco mais recente vem primeiro", ns == 2 && L[0] == base + 5840 && L[1] == base + 2920);
    inject(base + 4380, cli_iss + 1, 0x10, 1000, NULL, 0, data + 4380, 1460);
    ns = sacks(&out[nout - 1], L, R);
    check("trechos vizinhos se juntam num bloco [2920, 7300)", ns == 1 && L[0] == base + 2920 && R[0] == base + 7300);
    inject(base + 1460, cli_iss + 1, 0x10, 1000, NULL, 0, data + 1460, 1460);
    check("buraco preenchido: ACK pula para 7300, sem SACK", out[nout - 1].ack == base + 7300 && sacks(&out[nout - 1], L, R) == 0);
    int n = recv_all(got, sizeof got);
    check("os 7300 bytes chegam na ordem certa", n == 7300 && !memcmp(got, data, 7300));

    /* 4: FIN fora de ordem */
    u32 b2 = base + 7300;
    inject(b2 + 1000, cli_iss + 1, 0x19, 1000, NULL, 0, data + 7300 + 1000, 500);   /* dados + FIN além do buraco */
    check("FIN fora de ordem ainda não fecha", tcp_state(s_cli) == TCP_OPEN);
    inject(b2, cli_iss + 1, 0x10, 1000, NULL, 0, data + 7300, 1000);
    check("buraco preenchido: FIN vale (ACK = fim + 1)", out[nout - 1].ack == b2 + 1500 + 1 && tcp_state(s_cli) == TCP_PEER_CLOSED);
    n = recv_all(got, sizeof got);
    check("os bytes antes do FIN chegam íntegros", n == 1500 && !memcmp(got, data + 7300, 1500));
    tcp_close(s_cli);

    /* 5: servidor sem escala nem SACK */
    static const u8 mss_only[] = {2, 4, 0x05, 0xB4};
    open_conn(mss_only, sizeof mss_only, 65535);
    check("sem escala do servidor: janela de 16 bits (65535)", out[1].win == 65535);
    nout = 0;
    inject(base + 1460, cli_iss + 1, 0x10, 65535, NULL, 0, data + 1460, 1460);
    check("sem SACK do servidor: ACK duplicado sem bloco", out[nout - 1].ack == base && sacks(&out[nout - 1], L, R) == 0);
    inject(base, cli_iss + 1, 0x10, 65535, NULL, 0, data, 1460);
    check("fora de ordem guardado mesmo sem SACK", out[nout - 1].ack == base + 2920);
    n = recv_all(got, sizeof got);
    check("bytes íntegros sem SACK", n == 2920 && !memcmp(got, data, 2920));
    tcp_close(s_cli);

    /* 6: 4 MiB por um enlace com perdas e troca de ordem; o servidor é um remetente com SACK (RFC 6675 resumido):
     * guarda num placar o que cada ACK confirmou por SACK e reenvia só o que fica abaixo do maior SACK e não foi
     * confirmado. Cada segmento novo de índice ≡ 5 (mod 37) se perde na 1ª vez; vizinhos chegam trocados. */
    open_conn(full, sizeof full, 65535);
    {
        const u32 total = sizeof data, mss = 1460, nseg = (total + mss - 1) / mss;
        static u8 sacked[(4 << 20) / 1460 + 2], dropped[(4 << 20) / 1460 + 2], resent[(4 << 20) / 1460 + 2];
        u32 acked = 0, sent_bytes = 0, rcvd = 0, rounds = 0, next = 0, high_sack = 0;
        u32 wnd = 32768u << 4;
        while (acked < total && rounds < 20000) {
            rounds++;
            int mark = nout;
            u32 pend[64], np = 0;
            /* buracos: abaixo do maior SACK, sem SACK, ainda não reenviados nesta recuperação */
            for (u32 g = acked / mss; g < high_sack / mss && g < nseg && np < 64; g++)
                if (!sacked[g] && !resent[g] && g * mss >= acked) { pend[np++] = g * mss; resent[g] = 1; }
            while (next < total && next < acked + wnd && np < 64) { pend[np++] = next; next += mss; }
            for (u32 i = 0; i < np; i++) {
                u32 o = pend[(i ^ 1) < np ? (i ^ 1) : i];   /* troca vizinhos de ordem */
                u32 len = MIN(mss, total - o);
                sent_bytes += len;
                if (o / mss % 37 == 5 && !dropped[o / mss]) { dropped[o / mss] = 1; continue; }
                inject(base + o, cli_iss + 1, 0x10, 32768, NULL, 0, data + o, (u16)len);
            }
            /* placar: ACK cumulativo e blocos SACK de todos os ACKs desta rodada */
            for (int i = mark; i < nout; i++) {
                if (out[i].ack - base > acked) acked = out[i].ack - base;
                u32 sl[4], sr[4];
                int ns = sacks(&out[i], sl, sr);
                for (int b = 0; b < ns; b++) {
                    u32 l = sl[b] - base, r = sr[b] - base;
                    for (u32 g = (l + mss - 1) / mss; g * mss + MIN(mss, total - g * mss) <= r && g < nseg; g++) sacked[g] = 1;
                    if (r > high_sack) high_sack = r;
                }
            }
            if (np == 0) for (u32 g = acked / mss; g < nseg; g++) resent[g] = 0;   /* nada a mandar: novo RTO */
            rcvd += recv_all(got + rcvd, sizeof got - rcvd);
            if (nout > MAXS - 200) nout = 0;
            now_ms += 1;
        }
        check("4 MiB com perdas e troca de ordem chegam inteiros", acked == total && rcvd == total && !memcmp(got, data, total));
        u32 extra = sent_bytes - total, lost = 0;
        for (u32 g = 0; g < nseg; g++) lost += dropped[g] ? MIN(mss, total - g * mss) : 0;
        printf("    perdido: %u bytes; reenviado: %u bytes (%.1f%%), %u rodadas\n", lost, extra, 100.0 * extra / total, rounds);
        check("o servidor reenvia só o que se perdeu (o tcp.c antigo jogava fora tudo depois do buraco)", extra <= lost + lost / 10);
        check("janela anunciada passa de 64 KiB", (u32)out[0].win << 4 > 65535);
    }
    tcp_close(s_cli);

    /* 7: abertura passiva */
    int l = tcp_listen(NULL, 8080, 4, TCP_L_V4);
    nout = 0;
    sport_ = 51000; cport = 8080;
    static const u8 csyn[] = {2, 4, 0x05, 0xB4, 1, 3, 3, 8, 1, 1, 4, 2};
    inject(9000, 0, 0x02, 65535, csyn, sizeof csyn, NULL, 0);
    check("passiva: SYN+ACK com escala 4 e SACK quando o cliente ofereceu",
          nout == 1 && out[0].flags == 0x12 && opt_find(&out[0], 3, &v) == 1 && v[0] == 4 && opt_find(&out[0], 4, &v) == 0);
    sport_ = 51001;
    nout = 0;
    static const u8 csyn2[] = {2, 4, 0x05, 0xB4};
    inject(19000, 0, 0x02, 65535, csyn2, sizeof csyn2, NULL, 0);
    check("passiva: sem a opção no SYN, o SYN+ACK não leva escala nem SACK",
          nout == 1 && opt_find(&out[0], 3, &v) < 0 && opt_find(&out[0], 4, &v) < 0);
    tcp_close(l);

    printf("tcp-host: %d/%d\n", passes, passes + fails);
    return fails ? 1 : 0;
}
