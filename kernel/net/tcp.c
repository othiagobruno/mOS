/* mOS — TCP (RFC 793/1122/5681/6298) sobre IPv4 e IPv6, abertura ativa e passiva (listen/accept)
 * Janela deslizante com retransmissão (go-back-N + retransmissão rápida), controle de congestionamento
 * simples (slow start / congestion avoidance), opção MSS, FIN nos dois sentidos e RST.
 * Recepção: buffer de 512 KiB anunciado com escala de janela (RFC 7323; sem ela a janela para em 64 KiB e o
 * download para em 64 KiB por ida e volta), segmentos fora de ordem guardados no próprio anel dentro da janela
 * (até RX_HOLES trechos; os 4 mais recentes em blocos SACK, RFC 2018), para o servidor reenviar só o que falta.
 * SACK recebido nos nossos envios é aceito e ignorado (o envio segue go-back-N). */
#include "netpriv.h"

#define TCP_SOCKS     64        /* o Chromium abre dezenas de conexões (antes 16, só o navegador do kernel) */
#define TX_BUF        (256 * 1024)
#define RX_BUF        (512 * 1024)
#define RCV_WSCALE    4         /* 512 KiB >> 4 cabe nos 16 bits do campo de janela */
#define RX_HOLES      16        /* trechos fora de ordem guardados (os 4 mais recentes vão no SACK) */
#define SACK_BLOCKS   4
#define OUR_MSS       1460
#define RTO_INIT      1000
#define RTO_MIN       200
#define RTO_MAX       60000
#define SYN_RETRIES   6
#define DATA_RETRIES  10
#define TIME_WAIT_MS  2000
#define FIN_WAIT2_MS  30000

#define F_FIN 0x01
#define F_SYN 0x02
#define F_RST 0x04
#define F_PSH 0x08
#define F_ACK 0x10

enum { S_FREE, S_SYN_SENT, S_SYN_RCVD, S_ESTAB, S_FIN_WAIT1, S_FIN_WAIT2, S_CLOSING, S_TIME_WAIT, S_CLOSE_WAIT, S_LAST_ACK, S_ERR };

#define SEQ_LT(a, b) ((i32)((a) - (b)) < 0)
#define SEQ_LE(a, b) ((i32)((a) - (b)) <= 0)
#define SEQ_GT(a, b) ((i32)((a) - (b)) > 0)
#define SEQ_GE(a, b) ((i32)((a) - (b)) >= 0)

typedef struct {
    int  st;
    bool user_closed;   /* aplicativo chamou tcp_close: o slot é liberado ao fim do fechamento */
    bool peer_fin;
    bool fin_ever, fin_sent, fin_acked;
    bool ack_now;
    const char *err;

    u8  rip[16], lip[16];   /* endereços remoto e local (IPv4 como ::ffff:a.b.c.d) */
    u8  from_l;         /* ouvinte de origem + 1 (abertura passiva); 0 = conexão ativa ou já aceita */
    bool ready;         /* passiva estabelecida, esperando accept */
    u16 lport, rport;

    u32 iss, snd_una, snd_nxt, snd_max, snd_wnd, fin_seq;
    u32 cwnd, ssthresh;
    u16 mss;
    u8  dupacks;

    u32 rcv_nxt, rcv_adv;   /* rcv_adv: borda direita da janela já anunciada */
    u8  snd_ws, rcv_ws;     /* escala de janela em uso (0 = sem escala: o par não ofereceu) */
    bool sack_ok;           /* o par mandou SACK-permitted: os ACKs levam blocos SACK */
    /* fora de ordem: trechos [l, r) de números de sequência já copiados para o anel, além de rcv_nxt */
    u32 ooo_l[RX_HOLES], ooo_r[RX_HOLES];
    u8  n_ooo;
    bool ooo_fin; u32 ooo_fin_seq;  /* FIN chegou fora de ordem, em ooo_fin_seq */

    u8 *tx; u32 tx_head, tx_len;   /* bytes a partir de snd_una (não confirmados + não enviados) */
    u8 *rx; u32 rx_head, rx_len;

    u64 rto_at;
    u32 rto, srtt, rttvar;
    u8  retries;
    bool rtt_on;
    u32 rtt_seq;
    u64 rtt_t0;

    u64 close_at;
} tcb_t;

static tcb_t socks[TCP_SOCKS];

static tcb_t *get(int s) {
    if (s < 0 || s >= TCP_SOCKS || socks[s].st == S_FREE) return NULL;
    return &socks[s];
}

static void tcb_free(tcb_t *t) {
    kfree(t->tx);
    kfree(t->rx);
    memset(t, 0, sizeof *t);
}

static u16 our_mss(const tcb_t *t) { return ip6_is_v4mapped(t->rip) ? OUR_MSS : OUR_MSS - 20; }   /* IPv6: cabeçalho de 40 */

/* janela de recepção em bytes (os trechos fora de ordem ficam dentro dela, no espaço livre do anel) */
static u32 rx_window(tcb_t *t) {
    u32 free_ = RX_BUF - t->rx_len;
    return MIN(free_, 65535u << t->rcv_ws);
}

/* monta e envia um segmento; dados copiados do anel de TX a partir de off (relativo a snd_una) */
static void send_raw(const u8 *lip, const u8 *rip, u16 lport, u16 rport, u32 seq, u32 ack, u8 flags, u16 win,
                     const u8 *opts, int optlen, tcb_t *t, u32 off, u16 dlen) {
    static u8 seg[ETH_MTU];
    int hl = 20 + optlen;
    wr16(seg, lport);
    wr16(seg + 2, rport);
    wr32(seg + 4, seq);
    wr32(seg + 8, ack);
    seg[12] = (u8)((hl / 4) << 4);
    seg[13] = flags;
    wr16(seg + 14, win);
    wr16(seg + 16, 0);
    wr16(seg + 18, 0);
    if (optlen) memcpy(seg + 20, opts, optlen);
    if (dlen && t) {
        u32 start = (t->tx_head + off) % TX_BUF;
        u32 first = MIN((u32)dlen, TX_BUF - start);
        memcpy(seg + hl, t->tx + start, first);
        if (first < dlen) memcpy(seg + hl + first, t->tx, dlen - first);
    }
    u16 total = (u16)(hl + dlen);
    u32 s = l4_pseudo_sum(lip, rip, IPPROTO_TCP, total);
    wr16(seg + 16, inet_csum_fold(inet_csum_add(s, seg, total)));
    ip_send_any(lip, rip, IPPROTO_TCP, seg, total);
}

static void xmit(tcb_t *t, u32 seq, u8 flags, u32 off, u16 dlen) {
    u8 opt[40];
    int optlen = 0;
    if (flags & F_SYN) {
        opt[0] = 2; opt[1] = 4; wr16(opt + 2, our_mss(t)); optlen = 4;
        /* SYN: sempre; SYN+ACK: só se o SYN do par trouxe a opção (RFC 7323 §2.2, RFC 2018 §2) */
        bool active = !(flags & F_ACK);
        if (active || t->rcv_ws) { opt[optlen++] = 1; opt[optlen++] = 3; opt[optlen++] = 3; opt[optlen++] = RCV_WSCALE; }
        if (active || t->sack_ok) { opt[optlen++] = 1; opt[optlen++] = 1; opt[optlen++] = 4; opt[optlen++] = 2; }
    } else if ((flags & F_ACK) && !dlen && t->sack_ok && t->n_ooo) {
        /* blocos SACK: o trecho mais recente primeiro (ooo_l[0], ver rx_ooo_add) */
        int nb = MIN((int)t->n_ooo, SACK_BLOCKS);
        opt[0] = 1; opt[1] = 1; opt[2] = 5; opt[3] = (u8)(2 + 8 * nb);
        optlen = 4;
        for (int i = 0; i < nb; i++) { wr32(opt + optlen, t->ooo_l[i]); wr32(opt + optlen + 4, t->ooo_r[i]); optlen += 8; }
    }
    u32 win = rx_window(t);
    u16 wf = (flags & F_SYN) ? (u16)MIN(win, 65535u) : (u16)(win >> t->rcv_ws);   /* janela do SYN nunca escala */
    send_raw(t->lip, t->rip, t->lport, t->rport, seq, (flags & F_ACK) ? t->rcv_nxt : 0, flags, wf, opt, optlen, t, off, dlen);
    if (flags & F_ACK) {
        t->rcv_adv = t->rcv_nxt + ((flags & F_SYN) ? wf : (u32)wf << t->rcv_ws);
        t->ack_now = false;
    }
}

static void arm_rto(tcb_t *t) { t->rto_at = timer_ticks() + t->rto; }

static void set_error(tcb_t *t, const char *why) {
    if (t->user_closed) { tcb_free(t); return; }
    t->st = S_ERR;
    t->err = why;
    t->rto_at = 0;
}

/* envia o que a janela permitir, e o FIN quando o aplicativo fechou e não há mais dados */
static void output(tcb_t *t) {
    if (t->st != S_ESTAB && t->st != S_CLOSE_WAIT && t->st != S_FIN_WAIT1 && t->st != S_CLOSING && t->st != S_LAST_ACK) return;
    for (;;) {
        if (t->fin_sent) break;
        u32 off = t->snd_nxt - t->snd_una;
        if (off > t->tx_len) break;
        u32 unsent = t->tx_len - off;
        u32 wnd = MIN(t->snd_wnd, t->cwnd);
        u32 avail = wnd > off ? wnd - off : 0;
        if (unsent) {
            u32 n = MIN(unsent, MIN(avail, (u32)t->mss));
            /* evita segmentos minúsculos (SWS do remetente) quando há dados em trânsito */
            if (n == 0 || (n < t->mss && n < unsent && off > 0)) break;
            xmit(t, t->snd_nxt, F_ACK | (n == unsent ? F_PSH : 0), off, (u16)n);
            if (!t->rtt_on) { t->rtt_on = true; t->rtt_seq = t->snd_nxt; t->rtt_t0 = timer_ticks(); }
            t->snd_nxt += n;
            if (SEQ_GT(t->snd_nxt, t->snd_max)) t->snd_max = t->snd_nxt;
            if (!t->rto_at) arm_rto(t);
            continue;
        }
        if (t->user_closed && !t->fin_acked) {
            if (!t->fin_ever) { t->fin_ever = true; t->fin_seq = t->snd_nxt; }
            xmit(t, t->fin_seq, F_FIN | F_ACK, 0, 0);
            t->fin_sent = true;
            t->snd_nxt = t->fin_seq + 1;
            if (SEQ_GT(t->snd_nxt, t->snd_max)) t->snd_max = t->snd_nxt;
            if (t->st == S_ESTAB) t->st = S_FIN_WAIT1;
            else if (t->st == S_CLOSE_WAIT) t->st = S_LAST_ACK;
            if (!t->rto_at) arm_rto(t);
        }
        break;
    }
    /* janela zero com dados pendentes: o temporizador funciona como "persist" */
    if (!t->rto_at && t->tx_len > t->snd_nxt - t->snd_una) arm_rto(t);
}

/* retransmite um segmento a partir de snd_una (retransmissão rápida) */
static void retransmit_one(tcb_t *t) {
    if (t->tx_len) {
        u16 n = (u16)MIN(t->tx_len, (u32)t->mss);
        xmit(t, t->snd_una, F_ACK, 0, n);
    } else if (t->fin_ever && !t->fin_acked) {
        xmit(t, t->fin_seq, F_FIN | F_ACK, 0, 0);
    }
}

static void rtt_sample(tcb_t *t, u32 r) {
    if (!t->srtt) { t->srtt = r ? r : 1; t->rttvar = r / 2; }
    else {
        u32 d = t->srtt > r ? t->srtt - r : r - t->srtt;
        t->rttvar = (3 * t->rttvar + d) / 4;
        t->srtt = (7 * t->srtt + r) / 8;
    }
    u32 rto = t->srtt + MAX(10u, 4 * t->rttvar);
    t->rto = CLAMP(rto, (u32)RTO_MIN, (u32)RTO_MAX);
}

/* =================================================================== API */
/* ---- ouvintes (abertura passiva) */
#define TCP_LISTENERS 16
typedef struct { bool used; u8 lip[16]; u16 port; int backlog; int fam; } listener_t;
static listener_t lsn[TCP_LISTENERS];

static bool port_in_use(u16 p, int skip) {
    for (int i = 0; i < TCP_SOCKS; i++) if (i != skip && socks[i].st != S_FREE && socks[i].lport == p) return true;
    for (int i = 0; i < TCP_LISTENERS; i++) if (lsn[i].used && lsn[i].port == p) return true;
    return false;
}

/* ouvinte para um SYN que chegou em dst:port (o endereço vazio aceita qualquer um da família) */
static listener_t *listener_for(const u8 *dst, u16 port) {
    bool v4 = ip6_is_v4mapped(dst);
    listener_t *any = NULL;
    for (int i = 0; i < TCP_LISTENERS; i++) {
        listener_t *l = &lsn[i];
        if (!l->used || l->port != port || !(l->fam & (v4 ? TCP_L_V4 : TCP_L_V6))) continue;
        if (ip6_eq(l->lip, dst)) return l;
        if (ip6_is_any(l->lip) || (v4 && ip6_is_v4mapped(l->lip) && !ip6_to_v4(l->lip))) any = l;
    }
    return any;
}

static int tcb_new(const u8 *rip, u16 rport, const u8 *lip) {
    int s = -1;
    for (int i = 0; i < TCP_SOCKS; i++) if (socks[i].st == S_FREE) { s = i; break; }
    if (s < 0) return -1;
    tcb_t *t = &socks[s];
    memset(t, 0, sizeof *t);
    t->tx = kmalloc(TX_BUF);
    t->rx = kmalloc(RX_BUF);
    if (!t->tx || !t->rx) { kfree(t->tx); kfree(t->rx); t->tx = t->rx = NULL; return -1; }
    memcpy(t->rip, rip, 16);
    memcpy(t->lip, lip, 16);
    t->rport = rport;
    t->iss = rand32() ^ (u32)(timer_ticks() * 250);
    t->snd_una = t->iss;
    t->snd_nxt = t->iss + 1;
    t->snd_max = t->snd_nxt;
    t->mss = 536;
    t->cwnd = 10 * OUR_MSS;
    t->ssthresh = 0xFFFF;
    t->rto = RTO_INIT;
    return s;
}

int tcp_connect(u32 ip, u16 port) {
    if (!ip) return -1;
    u8 a[16];
    ip6_from_v4(ip, a);
    int s = tcp_connect6(a, port);
    return s < 0 ? -1 : s;
}

int tcp_connect6(const u8 *ip, u16 port) {
    if (!port || ip6_is_any(ip) || (ip6_is_v4mapped(ip) && !ip6_to_v4(ip))) return -1;
    u8 lip[16];
    if (!ip6_source_for(ip, lip)) return -1;                 /* sem endereço/rota para essa família */
    if (ip6_is_local(ip) && !listener_for(ip, port)) return -2;   /* local sem escuta: recusa na hora, como o BSD */
    int s = tcb_new(ip, port, lip);
    if (s < 0) return -1;
    tcb_t *t = &socks[s];
    /* porta efêmera única */
    for (int tries = 0; tries < 64; tries++) {
        u16 p = net_ephemeral_port();
        t->lport = p;
        if (!port_in_use(p, s)) break;
    }
    t->st = S_SYN_SENT;
    xmit(t, t->iss, F_SYN, 0, 0);
    t->rtt_on = true; t->rtt_seq = t->iss; t->rtt_t0 = timer_ticks();
    arm_rto(t);
    return s;
}

int tcp_listen(const u8 *lip, u16 port, int backlog, int fam) {
    if (!fam) return -1;
    if (lip && !ip6_is_any(lip) && !(ip6_is_v4mapped(lip) && !ip6_to_v4(lip)) && !ip6_is_local(lip)) return -1;   /* EADDRNOTAVAIL */
    if (!port) {
        for (int tries = 0; tries < 64 && !port; tries++) { u16 p = net_ephemeral_port(); if (!port_in_use(p, -1)) port = p; }
        if (!port) return -2;
    }
    /* mesma porta: só se as famílias não se cruzam (um ouvinte v4 e outro v6-only, como no BSD) */
    for (int i = 0; i < TCP_LISTENERS; i++) if (lsn[i].used && lsn[i].port == port && (lsn[i].fam & fam)) return -2;
    for (int i = 0; i < TCP_SOCKS; i++) if (socks[i].st != S_FREE && socks[i].lport == port && !socks[i].from_l) return -2;
    for (int i = 0; i < TCP_LISTENERS; i++) {
        listener_t *l = &lsn[i];
        if (l->used) continue;
        memset(l, 0, sizeof *l);
        l->used = true;
        if (lip) memcpy(l->lip, lip, 16);
        l->port = port;
        l->backlog = backlog > 0 ? MIN(backlog, 32) : 8;
        l->fam = fam;
        return TCP_LISTEN_BASE + i;
    }
    return -1;
}

static listener_t *lget(int l) {
    int i = l - TCP_LISTEN_BASE;
    return i >= 0 && i < TCP_LISTENERS && lsn[i].used ? &lsn[i] : NULL;
}
u16 tcp_listen_port(int l) { listener_t *x = lget(l); return x ? x->port : 0; }

int tcp_pending(int l) {
    if (!lget(l)) return 0;
    int n = 0, idx = l - TCP_LISTEN_BASE + 1;
    for (int i = 0; i < TCP_SOCKS; i++) if (socks[i].st != S_FREE && socks[i].from_l == idx && socks[i].ready) n++;
    return n;
}

int tcp_accept(int l) {
    if (!lget(l)) return -1;
    int idx = l - TCP_LISTEN_BASE + 1;
    for (int i = 0; i < TCP_SOCKS; i++)
        if (socks[i].st != S_FREE && socks[i].from_l == idx && socks[i].ready) {
            socks[i].from_l = 0;
            socks[i].ready = false;
            return i;
        }
    return -1;
}

bool tcp_endpoints(int s, u8 *lip, u16 *lport, u8 *rip, u16 *rport) {
    listener_t *x = lget(s);
    if (x) {
        if (lip) memcpy(lip, x->lip, 16);
        if (lport) *lport = x->port;
        if (rip) memset(rip, 0, 16);
        if (rport) *rport = 0;
        return true;
    }
    tcb_t *t = get(s);
    if (!t) return false;
    if (lip) memcpy(lip, t->lip, 16);
    if (lport) *lport = t->lport;
    if (rip) memcpy(rip, t->rip, 16);
    if (rport) *rport = t->rport;
    return true;
}

int tcp_state(int s) {
    if (s >= TCP_MEM_BASE) return memsock_state(s);
    tcb_t *t = get(s);
    if (!t) return TCP_CLOSED;
    switch (t->st) {
    case S_SYN_SENT: case S_SYN_RCVD: return TCP_CONNECTING;
    case S_ESTAB: case S_FIN_WAIT1: case S_FIN_WAIT2: return t->peer_fin ? TCP_PEER_CLOSED : TCP_OPEN;
    case S_ERR: return TCP_ERROR;
    default: return TCP_PEER_CLOSED;
    }
}

const char *tcp_error_reason(int s) {
    tcb_t *t = get(s);
    if (!t) return "conexão fechada";
    return t->err ? t->err : "erro de conexão";
}

int tcp_send(int s, const void *data, int len) {
    if (s >= TCP_MEM_BASE) return memsock_send(s, data, len);
    tcb_t *t = get(s);
    if (!t || t->user_closed || len < 0) return -1;
    if (t->st != S_SYN_SENT && t->st != S_ESTAB && t->st != S_CLOSE_WAIT) return -1;
    u32 room = TX_BUF - t->tx_len;
    u32 n = MIN((u32)len, room);
    const u8 *p = data;
    u32 tail = (t->tx_head + t->tx_len) % TX_BUF;
    u32 first = MIN(n, TX_BUF - tail);
    memcpy(t->tx + tail, p, first);
    if (first < n) memcpy(t->tx, p + first, n - first);
    t->tx_len += n;
    if (t->st != S_SYN_SENT) output(t);
    return (int)n;
}

int tcp_recv(int s, void *buf, int max) {
    if (s >= TCP_MEM_BASE) return memsock_recv(s, buf, max);
    tcb_t *t = get(s);
    if (!t || t->user_closed) return -1;
    if (t->rx_len == 0 || max <= 0) {
        if (t->st == S_ERR || t->peer_fin) return -1;
        return 0;
    }
    u32 n = MIN((u32)max, t->rx_len);
    u32 first = MIN(n, RX_BUF - t->rx_head);
    u8 *o = buf;
    memcpy(o, t->rx + t->rx_head, first);
    if (first < n) memcpy(o + first, t->rx, n - first);
    t->rx_head = (t->rx_head + n) % RX_BUF;
    t->rx_len -= n;
    /* anuncia a janela reaberta se o ganho for significativo */
    if (t->st != S_ERR && !t->peer_fin) {
        u32 right = t->rcv_nxt + rx_window(t);
        u32 gain = right - t->rcv_adv;
        if (SEQ_GT(right, t->rcv_adv) && gain >= MIN((u32)RX_BUF / 4, 2u * t->mss)) t->ack_now = true;
    }
    return (int)n;
}

/* bytes recebidos esperando leitura (para poll/kqueue dos apps, net/usersock.c) */
int tcp_avail(int s) {
    tcb_t *t = get(s);
    return t && !t->user_closed ? (int)t->rx_len : 0;
}

void tcp_close(int s) {
    listener_t *l = lget(s);
    if (l) {                                      /* ouvinte: as conexões ainda não aceitas são abortadas */
        int idx = s - TCP_LISTEN_BASE + 1;
        for (int i = 0; i < TCP_SOCKS; i++) {
            tcb_t *c = &socks[i];
            if (c->st == S_FREE || c->from_l != idx) continue;
            send_raw(c->lip, c->rip, c->lport, c->rport, c->snd_nxt, 0, F_RST, 0, NULL, 0, NULL, 0, 0);
            tcb_free(c);
        }
        memset(l, 0, sizeof *l);
        return;
    }
    tcb_t *t = get(s);
    if (!t || t->user_closed) return;
    t->user_closed = true;
    t->rx_len = 0;
    t->n_ooo = 0;
    t->ooo_fin = false;
    switch (t->st) {
    case S_SYN_SENT:
    case S_SYN_RCVD:
        send_raw(t->lip, t->rip, t->lport, t->rport, t->snd_nxt, 0, F_RST, 0, NULL, 0, NULL, 0, 0);
        tcb_free(t);
        break;
    case S_ERR:
        tcb_free(t);
        break;
    case S_ESTAB:
    case S_CLOSE_WAIT:
        output(t);
        break;
    default:
        break;
    }
}

/* =================================================================== entrada */
static void reply_rst(const u8 *src, const u8 *dst, const u8 *p, u16 dlen) {
    u8 flags = p[13];
    if (flags & F_RST) return;
    u16 sport = rd16(p), dport = rd16(p + 2);
    u32 seq = rd32(p + 4), ack = rd32(p + 8);
    if (flags & F_ACK) send_raw(dst, src, dport, sport, ack, 0, F_RST, 0, NULL, 0, NULL, 0, 0);
    else {
        u32 sl = dlen + ((flags & F_SYN) ? 1 : 0) + ((flags & F_FIN) ? 1 : 0);
        send_raw(dst, src, dport, sport, 0, seq + sl, F_RST | F_ACK, 0, NULL, 0, NULL, 0, 0);
    }
}

/* opções do SYN/SYN+ACK do par: MSS, escala de janela (3) e SACK-permitted (4) */
static void parse_syn_opts(tcb_t *t, const u8 *p, int hl) {
    bool ws = false;
    u8 shift = 0;
    t->sack_ok = false;
    for (int i = 20; i < hl;) {
        u8 k = p[i];
        if (k == 0) break;
        if (k == 1) { i++; continue; }
        if (i + 1 >= hl) break;
        u8 l = p[i + 1];
        if (l < 2 || i + l > hl) break;
        if (k == 2 && l == 4) {
            u16 m = rd16(p + i + 2);
            if (m >= 64) t->mss = (u16)MIN(m, our_mss(t));
        } else if (k == 3 && l == 3) {
            ws = true;
            shift = MIN(p[i + 2], (u8)14);
        } else if (k == 4 && l == 2) {
            t->sack_ok = true;
        }
        i += l;
    }
    /* escala só quando os dois lados mandaram a opção */
    t->snd_ws = ws ? shift : 0;
    t->rcv_ws = ws ? RCV_WSCALE : 0;
}

/* ---- fora de ordem (RFC 2018): trechos guardados no anel de recepção, além de rcv_nxt */
static void rx_copy_at(tcb_t *t, u32 off, const u8 *data, u32 n) {
    u32 pos = (t->rx_head + t->rx_len + off) % RX_BUF;
    u32 first = MIN(n, RX_BUF - pos);
    memcpy(t->rx + pos, data, first);
    if (first < n) memcpy(t->rx, data + first, n - first);
}

/* guarda [seq, seq+n) fora de ordem; junta com trechos vizinhos e põe o resultado em primeiro (bloco mais recente) */
static void rx_ooo_add(tcb_t *t, u32 seq, const u8 *data, u32 n) {
    u32 off = seq - t->rcv_nxt, room = RX_BUF - t->rx_len;
    if (off >= room) return;
    if (n > room - off) n = room - off;
    if (!n) return;
    rx_copy_at(t, off, data, n);
    u32 l = seq, r = seq + n;
    for (int i = 0; i < t->n_ooo;) {
        if (SEQ_LE(t->ooo_l[i], r) && SEQ_GE(t->ooo_r[i], l)) {   /* sobrepõe ou encosta: junta */
            if (SEQ_LT(t->ooo_l[i], l)) l = t->ooo_l[i];
            if (SEQ_GT(t->ooo_r[i], r)) r = t->ooo_r[i];
            t->ooo_l[i] = t->ooo_l[t->n_ooo - 1];
            t->ooo_r[i] = t->ooo_r[t->n_ooo - 1];
            t->n_ooo--;
            continue;
        }
        i++;
    }
    if (t->n_ooo == RX_HOLES) {
        /* sem lugar: esquece o trecho mais distante de rcv_nxt (o menos urgente; o par o reenvia) */
        int far = 0;
        for (int i = 1; i < t->n_ooo; i++) if (SEQ_GT(t->ooo_l[i], t->ooo_l[far])) far = i;
        if (SEQ_GT(l, t->ooo_l[far])) return;     /* o novo é o mais distante: não guarda */
        for (int i = far; i + 1 < t->n_ooo; i++) { t->ooo_l[i] = t->ooo_l[i + 1]; t->ooo_r[i] = t->ooo_r[i + 1]; }
        t->n_ooo--;
    }
    for (int i = t->n_ooo; i > 0; i--) { t->ooo_l[i] = t->ooo_l[i - 1]; t->ooo_r[i] = t->ooo_r[i - 1]; }
    t->ooo_l[0] = l;
    t->ooo_r[0] = r;
    t->n_ooo++;
}

/* rcv_nxt avançou: trechos que agora encostam viram dados em ordem (já estão no lugar certo do anel) */
static void rx_ooo_merge(tcb_t *t) {
    bool again = true;
    while (again) {
        again = false;
        for (int i = 0; i < t->n_ooo; i++) {
            if (SEQ_GT(t->ooo_l[i], t->rcv_nxt)) continue;
            if (SEQ_GT(t->ooo_r[i], t->rcv_nxt)) {
                u32 add = t->ooo_r[i] - t->rcv_nxt;
                t->rx_len += add;
                t->rcv_nxt += add;
            }
            for (int j = i; j + 1 < t->n_ooo; j++) { t->ooo_l[j] = t->ooo_l[j + 1]; t->ooo_r[j] = t->ooo_r[j + 1]; }
            t->n_ooo--;
            again = true;
            break;
        }
    }
}

static void on_fin_acked(tcb_t *t, u64 now) {
    t->fin_acked = true;
    switch (t->st) {
    case S_FIN_WAIT1: t->st = S_FIN_WAIT2; t->close_at = now + FIN_WAIT2_MS; break;
    case S_CLOSING:   t->st = S_TIME_WAIT; t->close_at = now + TIME_WAIT_MS; break;
    case S_LAST_ACK:  tcb_free(t); break;
    }
}

void tcp_input(u32 src, u32 dst, const u8 *p, u16 len) {
    u8 s6[16], d6[16];
    ip6_from_v4(src, s6);
    ip6_from_v4(dst, d6);
    tcp_input6(s6, d6, p, len);
}

/* SYN para um ouvinte: nova conexão em SYN_RCVD, responde SYN+ACK */
static void passive_open(listener_t *l, const u8 *src, const u8 *dst, const u8 *p, int hl, u16 sport, u16 dport, u32 seq, u32 win) {
    int idx = (int)(l - lsn) + 1, pend = 0;
    for (int i = 0; i < TCP_SOCKS; i++) if (socks[i].st != S_FREE && socks[i].from_l == idx) pend++;
    if (pend >= l->backlog) return;               /* fila cheia: ignora o SYN (o cliente tenta de novo) */
    int s = tcb_new(src, sport, dst);
    if (s < 0) return;
    tcb_t *t = &socks[s];
    t->lport = dport;
    t->from_l = (u8)idx;
    t->rcv_nxt = seq + 1;
    t->rcv_adv = t->rcv_nxt;
    t->snd_wnd = win;
    parse_syn_opts(t, p, hl);
    t->st = S_SYN_RCVD;
    xmit(t, t->iss, F_SYN | F_ACK, 0, 0);
    t->rtt_on = true; t->rtt_seq = t->iss; t->rtt_t0 = timer_ticks();
    arm_rto(t);
}

void tcp_input6(const u8 *src, const u8 *dst, const u8 *p, u16 len) {
    if (len < 20) return;
    u32 cs = l4_pseudo_sum(src, dst, IPPROTO_TCP, len);
    if (inet_csum_fold(inet_csum_add(cs, p, len)) != 0) return;
    int hl = (p[12] >> 4) * 4;
    if (hl < 20 || hl > len) return;
    u16 sport = rd16(p), dport = rd16(p + 2);
    u32 seq = rd32(p + 4), ack = rd32(p + 8);
    u8 flags = p[13];
    u32 win = rd16(p + 14);              /* escalada abaixo, fora dos SYN */
    const u8 *data = p + hl;
    u32 dlen = len - hl;
    u64 now = timer_ticks();

    tcb_t *t = NULL;
    for (int i = 0; i < TCP_SOCKS; i++)
        if (socks[i].st != S_FREE && socks[i].rport == sport && socks[i].lport == dport && ip6_eq(socks[i].rip, src) && ip6_eq(socks[i].lip, dst)) { t = &socks[i]; break; }
    if (!t && (flags & (F_SYN | F_ACK | F_RST)) == F_SYN) {
        listener_t *l = listener_for(dst, dport);
        if (l) { passive_open(l, src, dst, p, hl, sport, dport, seq, win); return; }
    }
    if (!t || t->st == S_ERR) { reply_rst(src, dst, p, (u16)dlen); return; }

    if (t->st == S_SYN_RCVD) {
        if (flags & F_RST) { tcb_free(t); return; }
        if ((flags & F_SYN) && !(flags & F_ACK)) { xmit(t, t->iss, F_SYN | F_ACK, 0, 0); return; }   /* SYN repetido */
        if (!(flags & F_ACK)) return;
        if (ack != t->iss + 1) { reply_rst(src, dst, p, (u16)dlen); return; }
        t->snd_una = t->snd_nxt = t->snd_max = ack;
        t->snd_wnd = (u32)win << t->snd_ws;
        t->st = S_ESTAB;
        t->rto_at = 0;
        if (t->retries == 0) rtt_sample(t, (u32)(now - t->rtt_t0));
        else t->rto = RTO_INIT;
        t->rtt_on = false;
        t->retries = 0;
        t->cwnd = 10u * t->mss;
        if (t->from_l) t->ready = true;
        if (flags & F_SYN) return;
        /* segue: o mesmo segmento pode trazer dados */
    }

    if (t->st == S_SYN_SENT) {
        if ((flags & F_ACK) && ack != t->iss + 1) { reply_rst(src, dst, p, (u16)dlen); return; }
        if (flags & F_RST) { if (flags & F_ACK) set_error(t, "conexão recusada"); return; }
        if ((flags & F_SYN) && (flags & F_ACK)) {
            t->rcv_nxt = seq + 1;
            t->rcv_adv = t->rcv_nxt;
            parse_syn_opts(t, p, hl);
            t->snd_una = ack;
            t->snd_nxt = ack;
            t->snd_max = ack;
            t->snd_wnd = win;
            t->st = S_ESTAB;
            t->rto_at = 0;
            if (t->retries == 0) rtt_sample(t, (u32)(now - t->rtt_t0));
            else t->rto = RTO_INIT;
            t->rtt_on = false;
            t->retries = 0;
            t->cwnd = 10u * t->mss;
            xmit(t, t->snd_nxt, F_ACK, 0, 0);
            output(t);
        }
        return;
    }

    /* RST: aceito se cair dentro da janela de recepção */
    if (flags & F_RST) {
        u32 w = MAX((u32)rx_window(t), 1u);
        if (SEQ_GE(seq, t->rcv_nxt) && SEQ_LT(seq, t->rcv_nxt + w)) {
            if (t->st == S_TIME_WAIT || t->st == S_LAST_ACK || t->user_closed) tcb_free(t);
            else set_error(t, "conexão reiniciada pelo servidor");
        }
        return;
    }
    if (flags & F_SYN) { t->ack_now = true; return; }   /* SYN-ACK duplicado: nosso ACK se perdeu */
    if (!(flags & F_ACK)) return;

    win <<= t->snd_ws;

    /* ---- processamento do ACK */
    if (SEQ_GT(ack, t->snd_max)) { t->ack_now = true; return; }
    if (SEQ_GT(ack, t->snd_una)) {
        u32 acked = ack - t->snd_una;
        u32 d = MIN(acked, t->tx_len);
        t->tx_head = (t->tx_head + d) % TX_BUF;
        t->tx_len -= d;
        t->snd_una = ack;
        if (SEQ_LT(t->snd_nxt, t->snd_una)) t->snd_nxt = t->snd_una;
        if (t->rtt_on && SEQ_GT(ack, t->rtt_seq)) { rtt_sample(t, (u32)(now - t->rtt_t0)); t->rtt_on = false; }
        t->retries = 0;
        t->dupacks = 0;
        if (t->cwnd < t->ssthresh) t->cwnd += t->mss;
        else t->cwnd += MAX(1u, (u32)t->mss * t->mss / t->cwnd);
        if (t->cwnd > 4 * TX_BUF) t->cwnd = 4 * TX_BUF;
        t->rto_at = (t->snd_una == t->snd_max) ? 0 : now + t->rto;
        t->snd_wnd = win;
        if (t->fin_ever && !t->fin_acked && SEQ_GE(ack, t->fin_seq + 1)) {
            int st0 = t->st;
            on_fin_acked(t, now);
            if (st0 == S_LAST_ACK) return;   /* slot liberado */
        }
    } else if (ack == t->snd_una) {
        if (dlen == 0 && !(flags & F_FIN) && t->snd_max != t->snd_una && win == t->snd_wnd) {
            if (++t->dupacks == 3) {
                u32 inflight = t->snd_max - t->snd_una;
                t->ssthresh = MAX(inflight / 2, 2u * t->mss);
                t->cwnd = t->ssthresh;
                retransmit_one(t);
                t->rtt_on = false;
            }
        }
        t->snd_wnd = win;
    }

    /* ---- dados e FIN */
    bool fin = (flags & F_FIN) != 0;
    if (dlen || fin) {
        if (t->peer_fin) { t->ack_now = true; goto out; }   /* retransmissão após o FIN */
        if (SEQ_LT(seq, t->rcv_nxt)) {
            u32 dup = t->rcv_nxt - seq;
            if (dup > dlen || (dup == dlen && !fin)) { t->ack_now = true; goto out; }
            data += dup; dlen -= dup; seq = t->rcv_nxt;
        }
        if (seq != t->rcv_nxt) {
            /* fora de ordem: guarda no anel (dentro da janela) e responde ACK duplicado com SACK */
            if (!t->user_closed) {
                rx_ooo_add(t, seq, data, dlen);
                if (fin && SEQ_LE(seq + dlen, t->rcv_nxt + (RX_BUF - t->rx_len))) { t->ooo_fin = true; t->ooo_fin_seq = seq + dlen; }
            }
            t->ack_now = true;
            goto out;
        }
        u32 n = dlen;
        if (t->user_closed) {
            /* aplicativo já fechou: confirma e descarta */
            t->rcv_nxt += n;
        } else {
            u32 room = RX_BUF - t->rx_len;
            if (n > room) n = room;
            rx_copy_at(t, 0, data, n);
            t->rx_len += n;
            t->rcv_nxt += n;
            if (t->n_ooo) rx_ooo_merge(t);
        }
        t->ack_now = true;
        bool fin_now = fin && n == dlen;
        if (!fin_now && t->ooo_fin && t->rcv_nxt == t->ooo_fin_seq) fin_now = true;   /* o FIN guardado agora vale */
        if (fin_now) {
            t->ooo_fin = false;
            t->rcv_nxt++;
            t->peer_fin = true;
            switch (t->st) {
            case S_ESTAB: t->st = S_CLOSE_WAIT; break;
            case S_FIN_WAIT1:
                if (t->fin_acked) { t->st = S_TIME_WAIT; t->close_at = now + TIME_WAIT_MS; }
                else t->st = S_CLOSING;
                break;
            case S_FIN_WAIT2: t->st = S_TIME_WAIT; t->close_at = now + TIME_WAIT_MS; break;
            }
        }
    }
out:
    output(t);
}

/* =================================================================== temporizadores */
static void on_rto(tcb_t *t, u64 now) {
    if (t->st == S_SYN_RCVD) {                    /* SYN+ACK sem resposta: repete; desiste em silêncio */
        if (++t->retries > SYN_RETRIES) { tcb_free(t); return; }
        t->rto = MIN(t->rto * 2, (u32)RTO_MAX);
        t->rtt_on = false;
        xmit(t, t->iss, F_SYN | F_ACK, 0, 0);
        t->rto_at = now + t->rto;
        return;
    }
    if (t->st == S_SYN_SENT) {
        if (++t->retries > SYN_RETRIES) { set_error(t, "tempo esgotado ao conectar"); return; }
        t->rto = MIN(t->rto * 2, (u32)RTO_MAX);
        t->rtt_on = false;
        xmit(t, t->iss, F_SYN, 0, 0);
        t->rto_at = now + t->rto;
        return;
    }
    u32 off = t->snd_nxt - t->snd_una;
    if (t->snd_wnd == 0 && t->tx_len > 0) {
        /* sonda de janela zero (persist): 1 byte além da janela, sem contar como falha */
        xmit(t, t->snd_una, F_ACK, 0, 1);
        t->snd_nxt = t->snd_una + 1;
        if (SEQ_GT(t->snd_nxt, t->snd_max)) t->snd_max = t->snd_nxt;
        t->rto = MIN(t->rto * 2, (u32)RTO_MAX);
        t->rto_at = now + t->rto;
        return;
    }
    if (t->snd_una == t->snd_max && !(t->tx_len > off)) { t->rto_at = 0; return; }
    if (++t->retries > DATA_RETRIES) { set_error(t, "tempo esgotado (sem resposta do servidor)"); return; }
    u32 inflight = t->snd_max - t->snd_una;
    t->ssthresh = MAX(inflight / 2, 2u * t->mss);
    t->cwnd = t->mss;
    t->rto = MIN(t->rto * 2, (u32)RTO_MAX);
    t->rtt_on = false;
    t->dupacks = 0;
    /* go-back-N */
    t->snd_nxt = t->snd_una;
    if (!t->fin_acked) t->fin_sent = false;
    t->rto_at = 0;
    output(t);
    if (!t->rto_at) t->rto_at = now + t->rto;
}

void tcp_tick(u64 now) {
    for (int i = 0; i < TCP_SOCKS; i++) {
        tcb_t *t = &socks[i];
        if (t->st == S_FREE || t->st == S_ERR) continue;
        if ((t->st == S_TIME_WAIT || t->st == S_FIN_WAIT2) && t->close_at && now >= t->close_at) {
            if (t->user_closed) { tcb_free(t); continue; }
        }
        if (t->rto_at && now >= t->rto_at) {
            on_rto(t, now);
            if (t->st == S_FREE || t->st == S_ERR) continue;
        }
        if (t->ack_now && t->st != S_SYN_SENT && t->st != S_SYN_RCVD) xmit(t, t->snd_nxt, F_ACK, 0, 0);
    }
}
