/* mOS — fluxo de bytes TCP/TLS sem bloqueio para o motor web (nstream.h): resolve o nome, conecta, negocia o TLS
 * (ALPN padrão do tls.c, só http/1.1, o que o handshake do WebSocket exige) e depois só repassa bytes. Cada passo
 * tem 15 s; o fluxo aberto não tem tempo limite (quem usa decide). */
#include "netpriv.h"
#include "nstream.h"

#define NS_MAX     32
#define NS_TIMEOUT 15000

enum { NP_FREE, NP_RESOLVE, NP_CONNECT, NP_TLS, NP_OPEN, NP_DEAD };
typedef struct {
    int phase;
    char host[256];
    u16 port;
    bool tls;
    u32 ip;
    int sock;
    tls_conn_t *t;
    u64 deadline;
    char err[160];
} ns_t;
static ns_t ns[NS_MAX];

static void die(ns_t *s, const char *fmt, const char *a) {
    snprintf(s->err, sizeof s->err, fmt, a);
    s->phase = NP_DEAD;
}

static void advance(ns_t *s) {
    u64 now = timer_ticks();
    for (int it = 0; it < 4; it++) {
        switch (s->phase) {
        case NP_RESOLVE: {
            int d = dns_resolve(s->host, &s->ip);
            if (d < 0) { die(s, "não foi possível resolver %s", s->host); return; }
            if (d == 0) { if (now > s->deadline) die(s, "tempo esgotado ao resolver %s", s->host); return; }
            if (!net_configured()) { die(s, "sem conexão de rede%s", ""); return; }
            s->sock = tcp_connect(s->ip, s->port);
            if (s->sock < 0) { die(s, "não foi possível abrir conexão com %s", s->host); return; }
            s->phase = NP_CONNECT;
            s->deadline = now + NS_TIMEOUT;
            break;
        }
        case NP_CONNECT: {
            int st = tcp_state(s->sock);
            if (st == TCP_CONNECTING) { if (now > s->deadline) die(s, "tempo esgotado ao conectar a %s", s->host); return; }
            if (st != TCP_OPEN) { die(s, "conexão recusada por %s", s->host); return; }
            if (s->tls) {
                s->t = tls_new(s->sock, s->host);
                if (!s->t) { die(s, "não foi possível iniciar o TLS com %s", s->host); return; }
                s->phase = NP_TLS;
                s->deadline = now + NS_TIMEOUT;
            } else s->phase = NP_OPEN;
            break;
        }
        case NP_TLS: {
            int h = tls_handshake(s->t);
            if (h < 0) { const char *e = tls_error(s->t); die(s, "TLS: %s", e && *e ? e : "falha na negociação"); return; }
            if (h == 0) { if (now > s->deadline) die(s, "tempo esgotado na negociação TLS com %s", s->host); return; }
            s->phase = NP_OPEN;
            break;
        }
        default:
            return;
        }
    }
}

static ns_t *get(int id) { return id >= 0 && id < NS_MAX && ns[id].phase != NP_FREE ? &ns[id] : NULL; }

int nstream_open(const char *host, u16 port, bool tls) {
    if (!host || !*host || strlen(host) >= sizeof ns[0].host) return -1;
    for (int i = 0; i < NS_MAX; i++) {
        if (ns[i].phase != NP_FREE) continue;
        ns_t *s = &ns[i];
        memset(s, 0, sizeof *s);
        strcpy(s->host, host);
        s->port = port;
        s->tls = tls;
        s->sock = -1;
        s->phase = NP_RESOLVE;
        s->deadline = timer_ticks() + NS_TIMEOUT;
        advance(s);
        return i;
    }
    return -1;
}

int nstream_state(int id) {
    ns_t *s = get(id);
    if (!s) return -1;
    advance(s);
    return s->phase == NP_OPEN ? 1 : s->phase == NP_DEAD ? -1 : 0;
}

int nstream_send(int id, const void *d, int n) {
    ns_t *s = get(id);
    if (!s || s->phase == NP_DEAD) return -1;
    if (s->phase != NP_OPEN) return 0;
    int k = s->t ? tls_send(s->t, d, n) : tcp_send(s->sock, d, n);
    if (k < 0) die(s, "conexão encerrada por %s", s->host);
    return k;
}

int nstream_recv(int id, void *buf, int max) {
    ns_t *s = get(id);
    if (!s || s->phase == NP_DEAD) return -1;
    if (s->phase != NP_OPEN) { advance(s); return s->phase == NP_DEAD ? -1 : 0; }
    int k = s->t ? tls_recv(s->t, buf, max) : tcp_recv(s->sock, buf, max);
    if (k < 0) die(s, "conexão encerrada por %s", s->host);
    return k;
}

void nstream_close(int id) {
    ns_t *s = get(id);
    if (!s) return;
    if (s->t) tls_free(s->t);
    if (s->sock >= 0) tcp_close(s->sock);
    memset(s, 0, sizeof *s);
}

const char *nstream_error(int id) {
    ns_t *s = get(id);
    return s ? s->err : "fluxo inexistente";
}
