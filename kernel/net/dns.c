/* mOS — cliente DNS assíncrono (registros A e AAAA, cache com TTL, seguimento de CNAME). Os servidores são os do
 * DHCP (opção 6, até DNS_SERVERS, IPv4); numa rede só IPv6, o do RA (RDNSS, ipv6.c) por UDP sobre IPv6.
 * Cada nova tentativa de uma consulta vai ao servidor seguinte da lista: um servidor fora do ar, ou que responde
 * SERVFAIL/REFUSED, não derruba a resolução enquanto houver outro. Só o NXDOMAIN encerra na primeira resposta.
 * A resposta só vale se vier do servidor consultado, com o id, o nome e o tipo da pergunta.
 * Cada falha guarda o motivo (dns_error): o nome não existe, não tem endereço do tipo pedido, os servidores falharam
 * ou não responderam. Só o que é do nome (NXDOMAIN, sem dados, nome inválido) fica 10 s no cache negativo; falha de
 * servidor ou tempo esgotado fica 2 s, para a próxima tentativa do usuário sair de novo quando a rede voltar. */
#include "netpriv.h"

#define DNS_CACHE     32
#define DNS_NAME_MAX  254
#define DNS_RETRY_MS  1500
#define DNS_TRIES     4
#define DNS_NEG_MS    10000      /* cache negativo: falhas do nome */
#define DNS_NEG_SRV_MS 2000      /* cache negativo: servidor falhou ou não respondeu */
#define DNS_MAX_CNAME 6
#define DNS_SERVERS   3

enum { DE_FREE, DE_PENDING, DE_OK, DE_FAIL };
enum { DW_NONE, DW_NXDOMAIN, DW_NODATA, DW_SERVFAIL, DW_TIMEOUT, DW_BADNAME };

typedef struct {
    int  state;
    char name[DNS_NAME_MAX + 1];    /* nome pedido pelo usuário (chave) */
    char qname[DNS_NAME_MAX + 1];   /* nome consultado agora (após CNAMEs) */
    u32  ip;
    u8   ip6[16];
    u16  qtype;                     /* 1 = A, 28 = AAAA */
    u16  id;
    u32  srv;                       /* servidor IPv4 da última consulta (0 = IPv6 do RA) */
    u8   tries, cnames;
    u8   why;                       /* DW_*: motivo da falha */
    u64  sent, expires, used;
} dns_entry_t;

static dns_entry_t cache[DNS_CACHE];
static u16 dns_port;

static u32 servers[DNS_SERVERS];
static int nservers;

/* lista do DHCP (ordem de preferência); g_net.dns continua sendo o primeiro */
void dns_set_servers(const u32 *list, int n) {
    nservers = 0;
    for (int i = 0; i < n && nservers < DNS_SERVERS; i++) {
        bool dup = !list[i];
        for (int j = 0; j < nservers; j++) if (servers[j] == list[i]) dup = true;
        if (!dup) servers[nservers++] = list[i];
    }
}

/* servidor da tentativa número try (0, 1, ...): roda pela lista */
static u32 dns_server(int try_no) {
    if (nservers) return servers[try_no % nservers];
    if (g_net.dns) return g_net.dns;
    return g_net.gw;
}

static bool name_eq(const char *a, const char *b) { return !strcasecmp(a, b); }

static void set_fail(dns_entry_t *e, int why, u64 now) {
    e->state = DE_FAIL;
    e->why = (u8)why;
    e->expires = now + (why == DW_SERVFAIL || why == DW_TIMEOUT ? DNS_NEG_SRV_MS : DNS_NEG_MS);
}

/* codifica "www.exemplo.com" em rótulos */
static int encode_name(u8 *o, const char *name) {
    int n = 0;
    const char *p = name;
    while (*p) {
        const char *dot = strchr(p, '.');
        int l = dot ? (int)(dot - p) : (int)strlen(p);
        if (l == 0) { if (!dot) break; p = dot + 1; continue; }
        if (l > 63 || n + l + 2 > DNS_NAME_MAX + 1) return -1;
        o[n++] = (u8)l;
        memcpy(o + n, p, l);
        n += l;
        if (!dot) break;
        p = dot + 1;
    }
    o[n++] = 0;
    return n;
}

static void send_query(dns_entry_t *e) {
    u32 srv = dns_server(e->tries);
    e->sent = timer_ticks();
    bool v6 = !(srv && g_net.configured) && g6.dns_ok;      /* rede só IPv6: o servidor do RA */
    if (!v6 && (!srv || !g_net.configured)) { e->tries = 0; return; }   /* reenviado por dns_tick */
    e->tries++;
    e->srv = v6 ? 0 : srv;
    u8 q[300];
    e->id = (u16)rand32();
    wr16(q, e->id);
    wr16(q + 2, 0x0100);          /* RD */
    wr16(q + 4, 1); wr16(q + 6, 0); wr16(q + 8, 0); wr16(q + 10, 0);
    int n = encode_name(q + 12, e->qname);
    if (n < 0) { set_fail(e, DW_BADNAME, timer_ticks()); return; }
    wr16(q + 12 + n, e->qtype ? e->qtype : 1);   /* tipo A ou AAAA */
    wr16(q + 14 + n, 1);          /* classe IN */
    if (v6) udp6_send(g6.dns, dns_port, DNS_PORT, q, (u16)(16 + n));
    else udp_send(srv, dns_port, DNS_PORT, q, (u16)(16 + n));
}

/* lê um nome (com compressão) em out; devolve o deslocamento após o nome no registro, ou -1 */
static int read_name(const u8 *m, u16 len, u16 off, char *out, int outmax) {
    int o = 0, jumps = 0;
    int end = -1;
    u16 p = off;
    for (;;) {
        if (p >= len) return -1;
        u8 l = m[p];
        if ((l & 0xC0) == 0xC0) {
            if (p + 1 >= len || ++jumps > 16) return -1;
            if (end < 0) end = p + 2;
            p = (u16)(((l & 0x3F) << 8) | m[p + 1]);
            continue;
        }
        if (l & 0xC0) return -1;
        p++;
        if (l == 0) break;
        if (p + l > len) return -1;
        if (o && o < outmax - 1) out[o++] = '.';
        for (int i = 0; i < l; i++) if (o < outmax - 1) out[o++] = (char)m[p + i];
        p += l;
    }
    out[o] = 0;
    return end >= 0 ? end : p;
}

static void dns_rx(u32 src, u16 sport, const u8 *m, u16 len) {
    if (len < 12 || sport != DNS_PORT) return;
    u16 id = rd16(m), flags = rd16(m + 2);
    if (!(flags & 0x8000)) return;
    dns_entry_t *e = NULL;
    for (int i = 0; i < DNS_CACHE; i++) if (cache[i].state == DE_PENDING && cache[i].id == id) { e = &cache[i]; break; }
    if (!e) return;
    if (e->srv && src != e->srv) return;            /* não veio do servidor consultado: ignorada */
    u16 qd = rd16(m + 4), an = rd16(m + 6);
    u64 now = timer_ticks();
    int rcode = flags & 15;
    char nm[DNS_NAME_MAX + 1], target[DNS_NAME_MAX + 1];
    int off = 12;
    /* a pergunta ecoada precisa ser a nossa (nome e tipo) */
    if (qd != 1) return;
    off = read_name(m, len, (u16)off, nm, sizeof nm);
    if (off < 0 || off + 4 > len || !name_eq(nm, e->qname) || rd16(m + off) != (e->qtype ? e->qtype : 1)) return;
    off += 4;
    if (rcode == 2 || rcode == 5) {
        /* SERVFAIL/REFUSED: o problema é do servidor, não do nome. Tenta o próximo, se houver tentativas */
        if (e->tries < DNS_TRIES && (nservers > 1 || e->tries < 2)) { send_query(e); return; }
        set_fail(e, DW_SERVFAIL, now);
        return;
    }
    if (rcode != 0) {
        /* NXDOMAIN (3) e o resto: falha definitiva para este nome */
        set_fail(e, rcode == 3 ? DW_NXDOMAIN : DW_SERVFAIL, now);
        return;
    }
    /* percorre as respostas seguindo a cadeia de CNAMEs a partir do nome consultado */
    char cur[DNS_NAME_MAX + 1];
    strcpy(cur, e->qname);
    u32 found = 0, ttl_found = 0;
    u8 found6[16];
    u16 want = e->qtype ? e->qtype : 1;
    bool got_cname = false;
    for (int pass = 0; pass < DNS_MAX_CNAME + 1 && !found; pass++) {
        int o = off;
        bool advanced = false;
        for (int i = 0; i < an; i++) {
            o = read_name(m, len, (u16)o, nm, sizeof nm);
            if (o < 0 || o + 10 > len) break;
            u16 type = rd16(m + o), cls = rd16(m + o + 2);
            u32 ttl = rd32(m + o + 4);
            u16 rdl = rd16(m + o + 8);
            o += 10;
            if (o + rdl > len) break;
            if (cls == 1 && name_eq(nm, cur)) {
                if (want == 1 && type == 1 && rdl == 4) { found = rd32(m + o); ttl_found = ttl; break; }
                if (want == 28 && type == 28 && rdl == 16) { memcpy(found6, m + o, 16); found = 1; ttl_found = ttl; break; }
                if (type == 5) {
                    if (read_name(m, len, (u16)o, target, sizeof target) > 0) {
                        strcpy(cur, target);
                        got_cname = true;
                        advanced = true;
                    }
                }
            }
            o += rdl;
        }
        if (!advanced) break;
    }
    if (found) {
        if (want == 28) memcpy(e->ip6, found6, 16);
        else e->ip = found;
        e->state = DE_OK;
        u32 ttl = CLAMP(ttl_found, 30u, 86400u);
        e->expires = now + (u64)ttl * 1000;
        return;
    }
    if (got_cname && e->cnames < DNS_MAX_CNAME) {
        /* só veio o CNAME: consulta o alvo */
        e->cnames++;
        strcpy(e->qname, cur);
        e->tries = 0;
        send_query(e);
        return;
    }
    set_fail(e, DW_NODATA, now);          /* o nome existe, mas sem registro do tipo pedido */
}

/* procura (nome, tipo) no cache ou inicia a consulta; 1 com *out preenchido, 0 pendente, -1 falha */
static int lookup(const char *host, u16 qtype, dns_entry_t **out) {
    if (!g_netdev || strlen(host) > DNS_NAME_MAX) return -1;
    u64 now = timer_ticks();
    dns_entry_t *slot = NULL;
    for (int i = 0; i < DNS_CACHE; i++) {
        dns_entry_t *e = &cache[i];
        if (e->state == DE_FREE || e->qtype != qtype || !name_eq(e->name, host)) continue;
        if ((e->state == DE_OK || e->state == DE_FAIL) && now >= e->expires) { e->state = DE_FREE; break; }
        e->used = now;
        if (e->state == DE_OK) { *out = e; return 1; }
        if (e->state == DE_FAIL) return -1;
        return 0;
    }
    /* nova consulta: escolhe entrada livre ou a menos usada recentemente (que não esteja pendente) */
    for (int i = 0; i < DNS_CACHE; i++) if (cache[i].state == DE_FREE) { slot = &cache[i]; break; }
    if (!slot) {
        for (int i = 0; i < DNS_CACHE; i++)
            if (cache[i].state != DE_PENDING && (!slot || cache[i].used < slot->used)) slot = &cache[i];
    }
    if (!slot) return 0;   /* todas pendentes: tente de novo depois */
    memset(slot, 0, sizeof *slot);
    strcpy(slot->name, host);
    strcpy(slot->qname, host);
    slot->qtype = qtype;
    /* remove ponto final */
    usize l = strlen(slot->qname);
    if (l && slot->qname[l - 1] == '.') slot->qname[l - 1] = 0;
    slot->state = DE_PENDING;
    slot->used = now;
    send_query(slot);
    return slot->state == DE_FAIL ? -1 : 0;
}

int dns_resolve(const char *host, u32 *ip) {
    if (!host || !*host) return -1;
    if (str_to_ip(host, ip)) return 1;
    if (!strcasecmp(host, "localhost")) { if (ip) *ip = 0x7F000001; return 1; }
    dns_entry_t *e;
    int r = lookup(host, 1, &e);
    if (r == 1 && ip) *ip = e->ip;
    return r;
}

/* registros AAAA; "localhost" = ::1 e endereços literais voltam direto */
int dns_resolve6(const char *host, u8 *ip6) {
    if (!host || !*host) return -1;
    u8 lit[16];
    if (str_to_ip6(host, lit)) { if (ip6) memcpy(ip6, lit, 16); return 1; }
    if (str_to_ip(host, NULL)) return -1;               /* IPv4 literal não tem AAAA */
    if (!strcasecmp(host, "localhost")) { if (ip6) memcpy(ip6, IP6_LOOPBACK, 16); return 1; }
    dns_entry_t *e;
    int r = lookup(host, 28, &e);
    if (r == 1 && ip6) memcpy(ip6, e->ip6, 16);
    return r;
}

/* motivo da última falha ao resolver host (registro A; sem ele, AAAA), para mostrar ao usuário */
const char *dns_error(const char *host) {
    int why = DW_NONE;
    if (host && strlen(host) > DNS_NAME_MAX) why = DW_BADNAME;
    for (int pass = 0; pass < 2 && why == DW_NONE && host; pass++)
        for (int i = 0; i < DNS_CACHE; i++)
            if (cache[i].state == DE_FAIL && cache[i].qtype == (pass ? 28 : 1) && name_eq(cache[i].name, host)) { why = cache[i].why; break; }
    switch (why) {
    case DW_NXDOMAIN: return "o nome não existe (confira se está escrito certo)";
    case DW_NODATA:   return "o nome existe, mas não tem endereço IPv4";
    case DW_SERVFAIL: return "os servidores DNS não conseguiram resolver o nome";
    case DW_TIMEOUT:  return "os servidores DNS não responderam";
    case DW_BADNAME:  return "nome inválido";
    default:          return g_net.configured || g6.dns_ok ? "falha na resolução do nome" : "sem conexão de rede";
    }
}

void dns_tick(u64 now) {
    for (int i = 0; i < DNS_CACHE; i++) {
        dns_entry_t *e = &cache[i];
        if (e->state != DE_PENDING) continue;
        /* aguardando configuração da rede: não gasta tentativas */
        if (!g_net.configured && !g6.dns_ok) { e->sent = now; continue; }
        if (e->tries == 0 || now - e->sent >= DNS_RETRY_MS * (u64)e->tries) {
            if (e->tries >= DNS_TRIES) { set_fail(e, DW_TIMEOUT, now); continue; }
            send_query(e);
        }
    }
}

void dns_init(void) {
    memset(cache, 0, sizeof cache);
    dns_port = net_ephemeral_port();
    udp_bind(dns_port, dns_rx);
}
