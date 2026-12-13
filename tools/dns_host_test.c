/* mOS — teste de host do resolvedor DNS do kernel (kernel/net/dns.c) contra servidores falsos.
 *
 * O dns.c real roda com udp_send/udp_bind e o relógio trocados por versões de mentira: cada consulta enviada é
 * guardada (destino e pacote) e o teste responde como o servidor quiser. Cobre:
 *   1. resposta A comum, cache dentro do TTL, nova consulta depois dele;
 *   2. servidor primário mudo: a 2ª tentativa vai ao secundário da opção 6 do DHCP e resolve;
 *   3. SERVFAIL/REFUSED no primário: o secundário é consultado na hora, sem esperar o tempo de nova tentativa;
 *   4. NXDOMAIN é definitivo (sem ir ao secundário) e fica no cache negativo;
 *   5. resposta vinda de outro endereço, com outro nome ou outro tipo é ignorada (falsificação);
 *   6. CNAME seguido até o A; AAAA;
 *   7. lista do DHCP com repetidos e zeros;
 *   8. motivo da falha para o usuário (dns_error) e cache negativo curto para falha de servidor ou tempo esgotado.
 *
 *   cc -std=gnu11 -DMOS_HOST_TEST -Ikernel/include -Itools tools/dns_host_test.c kernel/net/dns.c \
 *       -o /tmp/dns-host && /tmp/dns-host
 */
#include "../kernel/net/netpriv.h"
int printf(const char *fmt, ...);
int vprintf(const char *fmt, va_list ap);
int strcasecmp(const char *a, const char *b);
void *memset(void *d, int c, usize n);

/* ------------------------------------------------------------------ kernel falso */
net_info_t g_net;
net6_info_t g6;
static netdev_t fake_dev;
netdev_t *g_netdev = &fake_dev;
const u8 IP6_LOOPBACK[16] = {[15] = 1};
static u64 now_ms = 1000;
u64 timer_ticks(void) { return now_ms; }
static u32 rnd = 12345;
u32 rand32(void) { rnd = rnd * 1103515245u + 12345u; return rnd; }
u16 net_ephemeral_port(void) { return 50000; }
void kprintf(const char *fmt, ...) { (void)fmt; }

static udp_handler_t handler;
bool udp_bind(u16 port, udp_handler_t h) { (void)port; handler = h; return true; }

#define MAXQ 32
static struct { u32 dst; u8 pkt[300]; u16 len; } sent[MAXQ];
static int nsent;
bool udp_send(u32 dst, u16 sport, u16 dport, const void *data, u16 len) {
    (void)sport;
    if (dport != DNS_PORT || nsent >= MAXQ) return false;
    sent[nsent].dst = dst;
    memcpy(sent[nsent].pkt, data, len);
    sent[nsent].len = len;
    nsent++;
    return true;
}
bool udp6_send(const u8 *dst, u16 sport, u16 dport, const void *data, u16 len) { return false; }

bool str_to_ip(const char *s, u32 *ip) {
    u32 v = 0, part = 0;
    int dots = 0, digits = 0;
    for (; *s; s++) {
        if (*s == '.') { if (!digits || part > 255) return false; v = v << 8 | part; part = 0; digits = 0; dots++; }
        else if (*s >= '0' && *s <= '9') { part = part * 10 + (u32)(*s - '0'); digits++; }
        else return false;
    }
    if (dots != 3 || !digits || part > 255) return false;
    if (ip) *ip = v << 8 | part;
    return true;
}
bool str_to_ip6(const char *s, u8 *out) { (void)s; (void)out; return false; }

/* ------------------------------------------------------------------ servidor falso */
#define S1 0x0A000001u     /* 10.0.0.1 */
#define S2 0x08080808u     /* 8.8.8.8 */
#define S3 0x01010101u

/* responde à consulta i: rcode, e (se ok) um registro A/AAAA ou CNAME. from = endereço de origem */
static void reply(int i, u32 from, int rcode, u16 type, const void *rdata, u16 rdl, u32 ttl, const char *rname_override,
                  u16 qtype_override) {
    u8 m[512];
    u16 ql = sent[i].len;
    memcpy(m, sent[i].pkt, ql);
    m[2] = 0x81; m[3] = (u8)(0x80 | rcode);
    wr16(m + 6, 0);
    if (qtype_override) wr16(m + ql - 4, qtype_override);
    if (rname_override) {
        /* troca o nome da pergunta (mesmo tamanho: só a 1ª letra) */
        m[13] = (u8)rname_override[0];
    }
    u16 o = ql;
    if (rdata) {
        wr16(m + 6, 1);
        m[o++] = 0xC0; m[o++] = 12;        /* nome = o da pergunta */
        wr16(m + o, type); wr16(m + o + 2, 1); wr32(m + o + 4, ttl); wr16(m + o + 8, rdl);
        o += 10;
        memcpy(m + o, rdata, rdl);
        o += rdl;
    }
    handler(from, DNS_PORT, m, o);
}
static void reply_a(int i, u32 from, u32 ip, u32 ttl) {
    u8 a[4] = {(u8)(ip >> 24), (u8)(ip >> 16), (u8)(ip >> 8), (u8)ip};
    reply(i, from, 0, 1, a, 4, ttl, NULL, 0);
}

static int has(const char *s, const char *sub) {
    for (; *s; s++) { const char *a = s, *b = sub; while (*a && *b && *a == *b) { a++; b++; } if (!*b) return 1; }
    return 0;
}

static int fails, passes;
static void check(const char *name, int cond) {
    if (cond) { passes++; printf("  ok    %s\n", name); }
    else { fails++; printf("  FALHA %s\n", name); }
}
static void advance(u64 ms) {
    for (u64 t = 0; t < ms; t += 100) { now_ms += 100; dns_tick(now_ms); }
}

int main(void) {
    g_net.configured = true;
    g_net.dns = S1;
    g_net.gw = S1;
    dns_init();
    u32 list[4] = {S1, S2, S1, 0};
    dns_set_servers(list, 4);              /* repetido e zero saem: [S1, S2] */
    u32 ip = 0;

    /* 1. resolução simples, cache e expiração */
    check("1ª consulta pendente", dns_resolve("exemplo.com", &ip) == 0 && nsent == 1 && sent[0].dst == S1);
    reply_a(0, S1, 0x5DB8D822, 60);
    check("resposta do primário resolve", dns_resolve("exemplo.com", &ip) == 1 && ip == 0x5DB8D822);
    check("cache: nenhuma consulta nova dentro do TTL", dns_resolve("EXEMPLO.com", &ip) == 1 && nsent == 1);
    advance(61000);
    check("TTL vencido: consulta de novo", dns_resolve("exemplo.com", &ip) == 0 && nsent == 2);
    reply_a(1, S1, 0x5DB8D823, 60);
    check("nova resposta entra no cache", dns_resolve("exemplo.com", &ip) == 1 && ip == 0x5DB8D823);

    /* 2. primário mudo: a 2ª tentativa vai ao secundário */
    nsent = 0;
    check("primário mudo: 1ª tentativa no primário", dns_resolve("mudo.example", &ip) == 0 && nsent == 1 && sent[0].dst == S1);
    advance(1600);
    check("2ª tentativa vai ao secundário", nsent == 2 && sent[1].dst == S2);
    reply_a(1, S2, 0x0A0B0C0D, 300);
    check("secundário resolve", dns_resolve("mudo.example", &ip) == 1 && ip == 0x0A0B0C0D);

    /* 3. SERVFAIL e REFUSED: o secundário na hora */
    nsent = 0;
    dns_resolve("servfail.example", &ip);
    reply(0, S1, 2, 0, NULL, 0, 0, NULL, 0);
    check("SERVFAIL no primário: secundário consultado sem esperar", nsent == 2 && sent[1].dst == S2);
    reply_a(1, S2, 0x01020304, 300);
    check("SERVFAIL: secundário resolve", dns_resolve("servfail.example", &ip) == 1 && ip == 0x01020304);
    nsent = 0;
    dns_resolve("refused.example", &ip);
    reply(0, S1, 5, 0, NULL, 0, 0, NULL, 0);
    check("REFUSED no primário: secundário consultado", nsent == 2 && sent[1].dst == S2);
    reply(1, S2, 5, 0, NULL, 0, 0, NULL, 0);
    reply(2, S1, 5, 0, NULL, 0, 0, NULL, 0);
    reply(3, S2, 5, 0, NULL, 0, 0, NULL, 0);
    check("REFUSED em todas as tentativas: falha", dns_resolve("refused.example", &ip) == -1 && nsent == 4);

    /* 4. NXDOMAIN é definitivo */
    nsent = 0;
    dns_resolve("nao-existe.example", &ip);
    reply(0, S1, 3, 0, NULL, 0, 0, NULL, 0);
    check("NXDOMAIN: falha sem ir ao secundário", dns_resolve("nao-existe.example", &ip) == -1 && nsent == 1);
    advance(3000);
    check("NXDOMAIN fica no cache negativo", dns_resolve("nao-existe.example", &ip) == -1 && nsent == 1);

    /* 5. respostas falsificadas */
    nsent = 0;
    dns_resolve("banco.example", &ip);
    reply_a(0, 0xC0A80164, 0x06060606, 300);               /* de 192.168.1.100 */
    check("resposta de outro endereço ignorada", dns_resolve("banco.example", &ip) == 0);
    {
        u8 a[4] = {6, 6, 6, 6};
        reply(0, S1, 0, 1, a, 4, 300, "c", 0);                /* "canco.example" na pergunta */
        check("resposta para outro nome ignorada", dns_resolve("banco.example", &ip) == 0);
        reply(0, S1, 0, 1, a, 4, 300, NULL, 28);              /* pergunta ecoada como AAAA */
        check("resposta para outro tipo ignorada", dns_resolve("banco.example", &ip) == 0);
    }
    reply_a(0, S1, 0x0B0B0B0B, 300);
    check("a resposta legítima ainda entra", dns_resolve("banco.example", &ip) == 1 && ip == 0x0B0B0B0B);

    /* 6. CNAME e AAAA */
    nsent = 0;
    dns_resolve("www.cdn.example", &ip);
    {
        u8 tgt[] = {4, 'e', 'd', 'g', 'e', 3, 'c', 'd', 'n', 7, 'e', 'x', 'a', 'm', 'p', 'l', 'e', 0};
        reply(0, S1, 0, 5, tgt, sizeof tgt, 300, NULL, 0);
    }
    check("CNAME sozinho: consulta o alvo", nsent == 2);
    reply_a(1, S1, 0x0C0C0C0C, 300);
    check("CNAME seguido até o A", dns_resolve("www.cdn.example", &ip) == 1 && ip == 0x0C0C0C0C);
    nsent = 0;
    u8 v6[16];
    check("AAAA pendente", dns_resolve6("v6.example", v6) == 0 && nsent == 1);
    {
        u8 a6[16] = {0x20, 0x01, 0x0d, 0xb8, [15] = 7};
        reply(0, S1, 0, 28, a6, 16, 300, NULL, 0);
    }
    check("AAAA resolve", dns_resolve6("v6.example", v6) == 1 && v6[0] == 0x20 && v6[15] == 7);

    /* 7. só um servidor: SERVFAIL ainda tenta uma vez mais no mesmo */
    u32 one = S3;
    dns_set_servers(&one, 1);
    nsent = 0;
    dns_resolve("unico.example", &ip);
    reply(0, S3, 2, 0, NULL, 0, 0, NULL, 0);
    check("um servidor só: SERVFAIL repete uma vez", nsent == 2 && sent[1].dst == S3);
    reply(1, S3, 2, 0, NULL, 0, 0, NULL, 0);
    check("um servidor só: 2º SERVFAIL falha", dns_resolve("unico.example", &ip) == -1 && nsent == 2);

    /* 8. motivo da falha e cache negativo */
    check("SERVFAIL: motivo é o servidor", has(dns_error("unico.example"), "não conseguiram"));
    nsent = 0;
    dns_resolve("typo.example", &ip);
    reply(0, S3, 3, 0, NULL, 0, 0, NULL, 0);
    check("NXDOMAIN: motivo diz que o nome não existe", has(dns_error("typo.example"), "não existe"));
    nsent = 0;
    dns_resolve("so-v6.example", &ip);
    reply(0, S3, 0, 0, NULL, 0, 0, NULL, 0);                /* NOERROR sem resposta A */
    check("sem registro A: motivo diz que falta o endereço IPv4", dns_resolve("so-v6.example", &ip) == -1 &&
          has(dns_error("so-v6.example"), "não tem endereço IPv4"));
    nsent = 0;
    dns_resolve("caiu.example", &ip);
    advance(15500);                                        /* envios em 0; 1,5; 4,5; 9 s; desiste em 15 s */
    check("ninguém responde: falha depois das tentativas", dns_resolve("caiu.example", &ip) == -1 && nsent == 4);
    check("ninguém responde: motivo é tempo esgotado", has(dns_error("caiu.example"), "não responderam"));
    advance(2100);
    check("tempo esgotado fica só 2 s no cache negativo", dns_resolve("caiu.example", &ip) == 0 && nsent == 5);
    nsent = 0;
    dns_resolve("typo2.example", &ip);
    reply(0, S3, 3, 0, NULL, 0, 0, NULL, 0);
    advance(2100);
    check("NXDOMAIN continua no cache negativo depois de 2 s", dns_resolve("typo2.example", &ip) == -1);
    advance(8000);
    check("NXDOMAIN sai do cache negativo depois de 10 s", dns_resolve("typo2.example", &ip) == 0);
    check("nome nunca consultado: motivo genérico", has(dns_error("outro.example"), "falha na resolução"));

    printf("dns-host: %d/%d\n", passes, passes + fails);
    return fails ? 1 : 0;
}
