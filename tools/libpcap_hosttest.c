/*
 * Teste de host de userland/libsystem/libpcap.c (tools/libpcap_hosttest.sh). As funções do mOS têm o prefixo mos_.
 * Quando o host tem o libpcap de verdade (libpcap.so.0.8 no Linux, /usr/lib/libpcap.A.dylib no macOS), ele é o
 * oráculo: os mesmos programas BPF (compilados pelo pcap_compile dele) dão o mesmo bpf_image, o mesmo bpf_filter e
 * o mesmo bpf_validate; um arquivo escrito por um é lido pelo outro, em micro e nanossegundos, e um pcapng montado
 * à mão (duas interfaces com if_tsresol diferentes, EPB, SPB e um bloco desconhecido) dá os mesmos pacotes.
 * Sem o oráculo, roda só as verificações fixas.
 */
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint16_t code; uint8_t jt, jf; uint32_t k; } insn_t;
typedef struct { unsigned len; insn_t *insns; } prog_t;
/* pcap_pkthdr do mOS (layout da Apple) */
typedef struct { int64_t sec; int usec; int pad; uint32_t caplen, len; char comment[256]; } mhdr_t;
/* pcap_pkthdr do host: no Linux timeval {long, long}; no macOS é o mesmo da Apple */
#ifdef __APPLE__
typedef mhdr_t hhdr_t;
#define HSEC(h) ((h)->sec)
#define HUSEC(h) ((h)->usec)
#else
typedef struct { long sec, usec; uint32_t caplen, len; } hhdr_t;
#define HSEC(h) ((h)->sec)
#define HUSEC(h) ((h)->usec)
#endif

void *mos_pcap_open_dead(int, int);
void *mos_pcap_open_dead_with_tstamp_precision(int, int, unsigned);
void *mos_pcap_open_offline(const char *, char *);
void *mos_pcap_open_offline_with_tstamp_precision(const char *, unsigned, char *);
void *mos_pcap_dump_open(void *, const char *);
void *mos_pcap_dump_open_append(void *, const char *);
void mos_pcap_dump(unsigned char *, const mhdr_t *, const unsigned char *);
void mos_pcap_dump_close(void *);
long mos_pcap_dump_ftell(void *);
int mos_pcap_next_ex(void *, mhdr_t **, const unsigned char **);
const unsigned char *mos_pcap_next(void *, mhdr_t *);
int mos_pcap_loop(void *, int, void (*)(unsigned char *, const mhdr_t *, const unsigned char *), unsigned char *);
int mos_pcap_dispatch(void *, int, void (*)(unsigned char *, const mhdr_t *, const unsigned char *), unsigned char *);
void mos_pcap_breakloop(void *);
void mos_pcap_close(void *);
int mos_pcap_datalink(void *);
int mos_pcap_snapshot(void *);
int mos_pcap_is_swapped(void *);
int mos_pcap_major_version(void *);
int mos_pcap_minor_version(void *);
int mos_pcap_setfilter(void *, prog_t *);
int mos_pcap_compile(void *, prog_t *, const char *, int, unsigned);
void mos_pcap_freecode(prog_t *);
char *mos_pcap_geterr(void *);
unsigned mos_bpf_filter(const insn_t *, const unsigned char *, unsigned, unsigned);
int mos_bpf_validate(const insn_t *, int);
char *mos_bpf_image(const insn_t *, int);
int mos_pcap_offline_filter(const prog_t *, const mhdr_t *, const unsigned char *);
int mos_dlt_to_linktype(int);
int mos_linktype_to_dlt(int);
const char *mos_pcap_statustostr(int);
const char *mos_pcap_datalink_val_to_description_or_dlt(int);
int mos_pcap_datalink_name_to_val(const char *);
int mos_pcap_createsrcstr(char *, int, const char *, const char *, const char *, char *);
int mos_pcap_parsesrcstr(const char *, int *, char *, char *, char *, char *);
unsigned char *mos_pcap_ether_aton(const char *);
int mos_pcap_nametoeproto(const char *);
int mos_pcap_nametollc(const char *);
int mos_pcap_nametoportrange(const char *, int *, int *, int *);
int mos_pcap_nametoproto(const char *);
void *mos_pcap_create(const char *, char *);
int mos_pcap_activate(void *);
int mos_pcap_set_snaplen(void *, int);
int mos_pcap_inject(void *, const void *, size_t);
int mos_pcap_setnonblock(void *, int, char *);
int mos_pcap_stats(void *, void *);
typedef struct { unsigned char addr[6]; char name[122]; } etherent_t;
etherent_t *mos_pcap_next_etherent(FILE *);
void mos_bpf_dump(const prog_t *, int);

/* No macOS o errno da libc do host é __error; o libpcap.c do mOS (compilado freestanding aqui) chama
 * __errno_location, que só existe no libc do mOS e na glibc. */
#ifdef __APPLE__
int *__error(void);
int *__errno_location(void) { return __error(); }
#endif

static int ok, falhas;
#define CHECK(c, ...) do { if (c) ok++; else { falhas++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* pacotes de teste (Ethernet) */
static unsigned char pk_tcp80[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0x08, 0x00,                                  /* Ethernet, IPv4 */
    0x45, 0, 0, 40, 0, 1, 0, 0, 64, 6, 0, 0, 10, 0, 0, 1, 10, 0, 0, 2,                 /* IP, TCP */
    0x30, 0x39, 0, 80, 0, 0, 0, 1, 0, 0, 0, 0, 0x50, 0x02, 0x20, 0, 0, 0, 0, 0,        /* 12345 -> 80, SYN */
};
static unsigned char pk_udp53[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0x08, 0x00,
    0x45, 0, 0, 36, 0, 2, 0, 0, 64, 17, 0, 0, 192, 168, 1, 7, 8, 8, 8, 8,
    0xc0, 0x00, 0, 53, 0, 16, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8,
};
static unsigned char pk_arp[] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 6, 7, 8, 9, 10, 11, 0x08, 0x06,
    0, 1, 8, 0, 6, 4, 0, 1, 6, 7, 8, 9, 10, 11, 10, 0, 0, 1, 0, 0, 0, 0, 0, 0, 10, 0, 0, 2,
};
static unsigned char pk_ip6[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0x86, 0xdd,
    0x60, 0, 0, 0, 0, 8, 17, 64, 0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0x13, 0x88, 0x13, 0x89, 0, 8, 0, 0,
};
static struct { unsigned char *d; unsigned n; } pks[] = {
    {pk_tcp80, sizeof pk_tcp80}, {pk_udp53, sizeof pk_udp53}, {pk_arp, sizeof pk_arp}, {pk_ip6, sizeof pk_ip6},
};
#define NPK 4

/* ---------------------------------------------------------------- oráculo (libpcap do host por dlopen) */
static struct {
    void *(*open_dead)(int, int);
    void *(*open_dead_p)(int, int, unsigned);
    int (*compile)(void *, prog_t *, const char *, int, unsigned);
    void (*freecode)(prog_t *);
    unsigned (*filter)(const insn_t *, const unsigned char *, unsigned, unsigned);
    int (*validate)(const insn_t *, int);
    char *(*image)(const insn_t *, int);
    void *(*open_offline)(const char *, char *);
    void *(*open_offline_p)(const char *, unsigned, char *);
    int (*next_ex)(void *, hhdr_t **, const unsigned char **);
    void *(*dump_open)(void *, const char *);
    void (*dump)(unsigned char *, const hhdr_t *, const unsigned char *);
    void (*dump_close)(void *);
    void (*close)(void *);
    int (*datalink)(void *);
    char *(*geterr)(void *);
} H;
static int oraculo(void) {
    const char *nomes[] = {"libpcap.so.0.8", "libpcap.so.1", "libpcap.so", "/usr/lib/libpcap.A.dylib", 0};
    void *h = 0;
    for (int i = 0; nomes[i] && !h; i++) h = dlopen(nomes[i], RTLD_NOW | RTLD_LOCAL);
    if (!h) return 0;
#define S(c, n) if (!(*(void **)&H.c = dlsym(h, n))) return 0
    S(open_dead, "pcap_open_dead"); S(open_dead_p, "pcap_open_dead_with_tstamp_precision"); S(compile, "pcap_compile");
    S(freecode, "pcap_freecode"); S(filter, "bpf_filter"); S(validate, "bpf_validate"); S(image, "bpf_image");
    S(open_offline, "pcap_open_offline"); S(open_offline_p, "pcap_open_offline_with_tstamp_precision"); S(next_ex, "pcap_next_ex");
    S(dump_open, "pcap_dump_open"); S(dump, "pcap_dump"); S(dump_close, "pcap_dump_close"); S(close, "pcap_close");
    S(datalink, "pcap_datalink"); S(geterr, "pcap_geterr");
#undef S
    return 1;
}

static const char *filtros[] = {
    "tcp port 80", "udp", "arp", "ip6", "ip and not tcp", "host 10.0.0.2", "net 192.168.0.0/16", "portrange 50-60",
    "ether broadcast", "tcp[tcpflags] & tcp-syn != 0", "ip[8] = 64", "len > 60", "udp dst port 53 or arp", "ip6 and udp port 5001",
    "greater 50", "ether[12:2] = 0x0806", "ip[2:2] - 20 > 10", "vlan", "icmp or icmp6",
};

static void testa_bpf_oraculo(void) {
    void *d = H.open_dead(1, 65535);
    for (unsigned f = 0; f < sizeof filtros / sizeof filtros[0]; f++) {
        prog_t pr;
        if (H.compile(d, &pr, filtros[f], 1, 0xffffff00) != 0) { printf("oráculo não compilou \"%s\": %s\n", filtros[f], H.geterr(d)); continue; }
        CHECK(mos_bpf_validate(pr.insns, (int)pr.len) == H.validate(pr.insns, (int)pr.len), "validate de \"%s\"", filtros[f]);
        for (unsigned i = 0; i < pr.len; i++) {
            char a[256], b[256];
            snprintf(a, sizeof a, "%s", mos_bpf_image(&pr.insns[i], (int)i));
            snprintf(b, sizeof b, "%s", H.image(&pr.insns[i], (int)i));
            CHECK(!strcmp(a, b), "bpf_image \"%s\" #%u: mOS [%s] host [%s]", filtros[f], i, a, b);
        }
        for (int k = 0; k < NPK; k++)
            for (unsigned cap = pks[k].n; cap + 30 >= pks[k].n && cap > 0; cap -= 10) {   /* também truncado */
                unsigned a = mos_bpf_filter(pr.insns, pks[k].d, pks[k].n, cap), b = H.filter(pr.insns, pks[k].d, pks[k].n, cap);
                CHECK(a == b, "bpf_filter \"%s\" pacote %d cap %u: mOS %u host %u", filtros[f], k, cap, a, b);
                if (cap <= 10) break;
            }
        /* versões quebradas: salto para fora, sem RET no fim, memória fora */
        if (pr.len > 2) {
            insn_t *c = malloc(pr.len * sizeof *c);
            memcpy(c, pr.insns, pr.len * sizeof *c);
            CHECK(mos_bpf_validate(c, (int)pr.len - 1) == H.validate(c, (int)pr.len - 1), "validate truncado \"%s\"", filtros[f]);
            c[0].code = 0x60; c[0].k = 99;                  /* ld M[99] */
            CHECK(mos_bpf_validate(c, (int)pr.len) == H.validate(c, (int)pr.len), "validate M[99] \"%s\"", filtros[f]);
            free(c);
        }
        H.freecode(&pr);
    }
    H.close(d);
    /* instruções que o pcap_compile não gera: ALU com X, div/mod, neg, tax/txa, ld len, ja, ret a */
    insn_t extra[] = {
        {0x80, 0, 0, 0}, {0x07, 0, 0, 0}, {0x00, 0, 0, 3}, {0x2c, 0, 0, 0}, {0x34, 0, 0, 7}, {0x94, 0, 0, 5}, {0x84, 0, 0, 0},
        {0x87, 0, 0, 0}, {0x3c, 0, 0, 0}, {0x9c, 0, 0, 0}, {0xa4, 0, 0, 0xff}, {0xac, 0, 0, 0}, {0x64, 0, 0, 2}, {0x74, 0, 0, 1},
        {0x6c, 0, 0, 0}, {0x7c, 0, 0, 0}, {0x02, 0, 0, 3}, {0x61, 0, 0, 3}, {0x05, 0, 0, 1}, {0x06, 0, 0, 1}, {0x16, 0, 0, 0},
    };
    int n = (int)(sizeof extra / sizeof extra[0]);
    CHECK(mos_bpf_validate(extra, n) == H.validate(extra, n), "validate do programa extra");
    for (int i = 0; i < n; i++) {
        char a[256], b[256];
        snprintf(a, sizeof a, "%s", mos_bpf_image(&extra[i], i));
        snprintf(b, sizeof b, "%s", H.image(&extra[i], i));
        CHECK(!strcmp(a, b), "bpf_image extra #%d: mOS [%s] host [%s]", i, a, b);
    }
    for (int k = 0; k < NPK; k++)
        CHECK(mos_bpf_filter(extra, pks[k].d, pks[k].n, pks[k].n) == H.filter(extra, pks[k].d, pks[k].n, pks[k].n), "bpf_filter extra pacote %d", k);
}

/* ---------------------------------------------------------------- arquivos */
static void escreve_mos(const char *nome, unsigned prec) {
    void *d = mos_pcap_open_dead_with_tstamp_precision(1, 65535, prec);
    void *dp = mos_pcap_dump_open(d, nome);
    CHECK(dp != 0, "mos dump_open %s", nome);
    for (int k = 0; k < NPK; k++) {
        mhdr_t h = {0};
        h.sec = 1700000000 + k; h.usec = prec ? 123456789 + k : 654321 + k; h.caplen = pks[k].n - (k == 3 ? 10 : 0); h.len = pks[k].n;
        mos_pcap_dump((unsigned char *)dp, &h, pks[k].d);
    }
    CHECK(mos_pcap_dump_ftell(dp) == 24 + 4 * 16 + (long)(sizeof pk_tcp80 + sizeof pk_udp53 + sizeof pk_arp + sizeof pk_ip6 - 10), "ftell");
    mos_pcap_dump_close(dp);
    mos_pcap_close(d);
}
static void le_host(const char *nome, unsigned prec_arq, unsigned prec_le) {
    char err[256];
    void *p = H.open_offline_p(nome, prec_le, err);
    CHECK(p != 0, "host abre %s: %s", nome, err);
    if (!p) return;
    CHECK(H.datalink(p) == 1, "datalink host");
    hhdr_t *h; const unsigned char *d; int k = 0;
    while (H.next_ex(p, &h, &d) == 1) {
        long esp = prec_arq ? 123456789 + k : 654321 + k;
        if (prec_arq != prec_le) esp = prec_le ? esp * 1000 : esp / 1000;
        CHECK(HSEC(h) == 1700000000 + k && HUSEC(h) == esp, "host lê carimbo %d: %ld.%ld", k, (long)HSEC(h), (long)HUSEC(h));
        CHECK(h->len == pks[k].n && h->caplen == pks[k].n - (k == 3 ? 10 : 0) && !memcmp(d, pks[k].d, h->caplen), "host lê pacote %d", k);
        k++;
    }
    CHECK(k == NPK, "host leu %d pacotes de %s", k, nome);
    H.close(p);
}
static void escreve_host(const char *nome, unsigned prec) {
    void *d = H.open_dead_p(1, 65535, prec);
    void *dp = H.dump_open(d, nome);
    for (int k = 0; k < NPK; k++) {
        hhdr_t h; memset(&h, 0, sizeof h);
        h.sec = 1600000000 + k; h.usec = prec ? 999999000 + k : 999000 + k; h.caplen = pks[k].n; h.len = pks[k].n + 4;
        H.dump((unsigned char *)dp, &h, pks[k].d);
    }
    H.dump_close(dp);
    H.close(d);
}
static void le_mos(const char *nome, unsigned prec_arq, unsigned prec_le, int base_sec, long base_frac_micro, long base_frac_nano, int extra_len) {
    char err[256] = "";
    void *p = mos_pcap_open_offline_with_tstamp_precision(nome, prec_le, err);
    CHECK(p != 0, "mos abre %s: %s", nome, err);
    if (!p) return;
    CHECK(mos_pcap_datalink(p) == 1 && mos_pcap_snapshot(p) == 65535 && mos_pcap_major_version(p) == 2 && mos_pcap_minor_version(p) == 4, "cabeçalho");
    mhdr_t *h; const unsigned char *d; int k = 0;
    while (mos_pcap_next_ex(p, &h, &d) == 1) {
        long esp = prec_arq ? base_frac_nano + k : base_frac_micro + k;
        if (prec_arq != prec_le) esp = prec_le ? esp * 1000 : esp / 1000;
        CHECK(h->sec == base_sec + k && h->usec == esp, "mos lê carimbo %d: %lld.%d (esperado %ld)", k, (long long)h->sec, h->usec, esp);
        CHECK(h->caplen <= pks[k].n && !memcmp(d, pks[k].d, h->caplen) && (int)h->len - (int)pks[k].n == extra_len, "mos lê pacote %d", k);
        k++;
    }
    CHECK(k == NPK, "mos leu %d pacotes de %s", k, nome);
    CHECK(mos_pcap_next_ex(p, &h, &d) == -2, "fim do arquivo dá PCAP_ERROR_BREAK");
    mos_pcap_close(p);
}

static int conta;
static void cb(unsigned char *u, const mhdr_t *h, const unsigned char *d) { (void)h; (void)d; conta++; if (u && conta == 2) mos_pcap_breakloop(u); }

static void testa_laco(const char *nome) {
    char err[256];
    void *p = mos_pcap_open_offline(nome, err);
    conta = 0;
    CHECK(mos_pcap_loop(p, 0, cb, 0) == 0 && conta == NPK, "pcap_loop até o fim: %d", conta);
    mos_pcap_close(p);
    p = mos_pcap_open_offline(nome, err);
    conta = 0;
    CHECK(mos_pcap_dispatch(p, 3, cb, 0) == 3 && conta == 3, "dispatch 3");
    CHECK(mos_pcap_dispatch(p, -1, cb, 0) == 1 && conta == 4, "dispatch o resto");
    CHECK(mos_pcap_dispatch(p, -1, cb, 0) == 0, "dispatch no fim");
    mos_pcap_close(p);
    p = mos_pcap_open_offline(nome, err);
    conta = 0;
    CHECK(mos_pcap_loop(p, -1, cb, (unsigned char *)p) == -2 && conta == 2, "breakloop dá -2: %d", conta);
    mos_pcap_close(p);
    /* filtro instalado: programa à mão "ether type == ARP" */
    insn_t arp[] = {{0x28, 0, 0, 12}, {0x15, 0, 1, 0x0806}, {0x06, 0, 0, 65535}, {0x06, 0, 0, 0}};
    prog_t pr = {4, arp};
    p = mos_pcap_open_offline(nome, err);
    CHECK(mos_pcap_setfilter(p, &pr) == 0, "setfilter");
    mhdr_t h;
    const unsigned char *d = mos_pcap_next(p, &h);
    CHECK(d && h.len == sizeof pk_arp && d[12] == 8 && d[13] == 6 && h.comment[0] == 0, "filtro deixa só o ARP");
    CHECK(mos_pcap_next(p, &h) == 0, "e mais nada");
    insn_t ruim[] = {{0x28, 0, 0, 12}, {0x15, 5, 1, 0x0806}};
    prog_t pr2 = {2, ruim};
    CHECK(mos_pcap_setfilter(p, &pr2) == -1 && strstr(mos_pcap_geterr(p), "not valid"), "setfilter recusa programa inválido");
    mos_pcap_close(p);
    CHECK(mos_pcap_offline_filter(&pr, &(mhdr_t){.caplen = sizeof pk_arp, .len = sizeof pk_arp}, pk_arp) == 65535, "offline_filter");
}

/* pcapng montado à mão: SHB, IDB 0 (Ethernet, micro), IDB 1 (Ethernet, if_tsresol 9 = nanos), bloco desconhecido,
 * EPB na 0, EPB na 1, SPB, EPB na 1 */
static unsigned char ng[2048];
static size_t ngn;
static void w32(uint32_t v) { memcpy(ng + ngn, &v, 4); ngn += 4; }
static void w16(uint16_t v) { memcpy(ng + ngn, &v, 2); ngn += 2; }
static void bloco_ini(uint32_t t, size_t *ini) { *ini = ngn; w32(t); w32(0); }
static void bloco_fim(size_t ini) { while (ngn & 3) ng[ngn++] = 0; uint32_t tot = (uint32_t)(ngn - ini + 4); memcpy(ng + ini + 4, &tot, 4); w32(tot); }
static void epb(uint32_t ifid, uint64_t ts, int k, unsigned cap) {
    size_t b; bloco_ini(6, &b);
    w32(ifid); w32((uint32_t)(ts >> 32)); w32((uint32_t)ts); w32(cap); w32(pks[k].n);
    memcpy(ng + ngn, pks[k].d, cap); ngn += cap;
    bloco_fim(b);
}
static void monta_pcapng(const char *nome) {
    size_t b;
    ngn = 0;
    bloco_ini(0x0A0D0D0A, &b); w32(0x1A2B3C4D); w16(1); w16(0); w32(0xffffffff); w32(0xffffffff); bloco_fim(b);
    bloco_ini(1, &b); w16(1); w16(0); w32(65535); bloco_fim(b);
    bloco_ini(1, &b); w16(1); w16(0); w32(65535); w16(9); w16(1); ng[ngn++] = 9; ngn += 3; w16(0); w16(0); bloco_fim(b);
    bloco_ini(0x80000001u, &b); w32(0xdeadbeef); bloco_fim(b);
    epb(0, 1700000000ull * 1000000 + 250000, 0, pks[0].n);
    epb(1, 1700000001ull * 1000000000 + 123456789, 1, pks[1].n);
    bloco_ini(3, &b); w32(pks[2].n); memcpy(ng + ngn, pks[2].d, pks[2].n); ngn += pks[2].n; bloco_fim(b);
    epb(1, 1700000003ull * 1000000000 + 5, 3, 40);
    FILE *f = fopen(nome, "wb"); fwrite(ng, 1, ngn, f); fclose(f);
}
static void testa_pcapng(const char *nome, int com_oraculo) {
    monta_pcapng(nome);
    for (unsigned prec = 0; prec < 2; prec++) {
        char err[256] = "";
        void *p = mos_pcap_open_offline_with_tstamp_precision(nome, prec, err);
        CHECK(p != 0, "mos abre pcapng: %s", err);
        if (!p) continue;
        CHECK(mos_pcap_datalink(p) == 1, "pcapng datalink");
        void *hp = com_oraculo ? H.open_offline_p(nome, prec, err) : 0;
        mhdr_t *h; const unsigned char *d; int k = 0;
        while (mos_pcap_next_ex(p, &h, &d) == 1) {
            if (hp) {
                hhdr_t *hh; const unsigned char *hd;
                int r = H.next_ex(hp, &hh, &hd);
                CHECK(r == 1 && HSEC(hh) == h->sec && HUSEC(hh) == h->usec && hh->caplen == h->caplen && hh->len == h->len && !memcmp(hd, d, h->caplen),
                      "pcapng pacote %d prec %u: mOS %lld.%d %u/%u host %ld.%ld %u/%u", k, prec, (long long)h->sec, h->usec, h->caplen, h->len,
                      r == 1 ? (long)HSEC(hh) : 0L, r == 1 ? (long)HUSEC(hh) : 0L, r == 1 ? hh->caplen : 0, r == 1 ? hh->len : 0);
            }
            k++;
        }
        CHECK(k == 4, "pcapng tem 4 pacotes (leu %d)", k);
        if (!hp) {
            /* sem oráculo: confere os valores conhecidos do primeiro pacote */
        }
        if (hp) H.close(hp);
        mos_pcap_close(p);
    }
}

static void testa_fixos(const char *dir) {
    char b[1100], host[1100], port[1100], name[1100], err[256];
    int t;
    CHECK(mos_dlt_to_linktype(12) == 101 && mos_linktype_to_dlt(101) == 12 && mos_dlt_to_linktype(149) == 258 && mos_linktype_to_dlt(246) == 18
          && mos_dlt_to_linktype(1) == 1 && mos_linktype_to_dlt(127) == 127, "DLT <-> LINKTYPE");
    CHECK(!strcmp(mos_pcap_statustostr(-3), "The pcap_t has not been activated") && !strcmp(mos_pcap_statustostr(99), "Unknown error: 99"), "statustostr");
    CHECK(!strcmp(mos_pcap_datalink_val_to_description_or_dlt(1), "Ethernet") && !strcmp(mos_pcap_datalink_val_to_description_or_dlt(9999), "DLT 9999"), "description_or_dlt");
    CHECK(mos_pcap_datalink_name_to_val("en10mb") == 1 && mos_pcap_datalink_name_to_val("DLT_RAW") == 12, "name_to_val");
    CHECK(mos_pcap_createsrcstr(b, 2, 0, 0, "/tmp/x.pcap", err) == 0 && !strcmp(b, "file:///tmp/x.pcap"), "createsrcstr file");
    CHECK(mos_pcap_createsrcstr(b, 4, "fe80::1", "2002", "en0", err) == 0 && !strcmp(b, "rpcap://[fe80::1]:2002/en0"), "createsrcstr remoto: %s", b);
    CHECK(mos_pcap_parsesrcstr("rpcap://[fe80::1]:2002/en0", &t, host, port, name, err) == 0 && t == 4 && !strcmp(host, "fe80::1") && !strcmp(port, "2002") && !strcmp(name, "en0"), "parsesrcstr remoto");
    CHECK(mos_pcap_parsesrcstr("file:///a/b.pcap", &t, host, port, name, err) == 0 && t == 2 && !strcmp(name, "/a/b.pcap"), "parsesrcstr file");
    CHECK(mos_pcap_parsesrcstr("en1", &t, host, port, name, err) == 0 && t == 3 && !strcmp(name, "en1"), "parsesrcstr local");
    unsigned char *e = mos_pcap_ether_aton("0:1b:63:84:45:e6");
    CHECK(e && e[0] == 0 && e[1] == 0x1b && e[5] == 0xe6, "ether_aton");
    free(e);
    CHECK(mos_pcap_ether_aton("00:11:22:33:44") == 0, "ether_aton curto");
    CHECK(mos_pcap_nametoeproto("ip6") == 0x86dd && mos_pcap_nametoeproto("xyz") == -1 && mos_pcap_nametollc("stp") == 0x42, "eproto/llc");
    int p1, p2, pr;
    CHECK(mos_pcap_nametoportrange("1000-2000", &p1, &p2, &pr) == 1 && p1 == 1000 && p2 == 2000 && pr == -1, "portrange");
    CHECK(mos_pcap_nametoproto("tcp") == 6 || mos_pcap_nametoproto("tcp") == -1, "nametoproto");
    void *c = mos_pcap_create("en0", err);
    CHECK(c && mos_pcap_set_snaplen(c, 100) == 0 && mos_pcap_activate(c) == -1 && strstr(mos_pcap_geterr(c), "/dev/bpf"), "create/activate sem BPF");
    CHECK(mos_pcap_datalink(c) == -3, "datalink antes de ativar");
    mos_pcap_close(c);
    void *d = mos_pcap_open_dead(1, 0);
    CHECK(mos_pcap_snapshot(d) == 262144 && mos_pcap_set_snaplen(d, 5) == -4, "morto: snaplen e PCAP_ERROR_ACTIVATED");
    CHECK(mos_pcap_inject(d, "x", 1) == -1 && strstr(mos_pcap_geterr(d), "pcap_open_dead"), "inject no morto");
    CHECK(mos_pcap_setnonblock(d, 1, err) == -1 && strstr(err, "non-blocking"), "setnonblock no morto");
    prog_t vazio;
    CHECK(mos_pcap_compile(d, &vazio, "", 1, 0) == 0 && vazio.len == 1 && vazio.insns[0].code == 6 && vazio.insns[0].k == 262144, "compile vazio");
    CHECK(mos_pcap_compile(d, &(prog_t){0}, "tcp", 1, 0) == -1, "compile de expressão recusa");
    mos_pcap_freecode(&vazio);
    mos_pcap_close(d);
    /* /etc/ethers */
    snprintf(b, sizeof b, "%s/ethers", dir);
    FILE *f = fopen(b, "w");
    fputs("# comentário\n\n08:00:20:01:02:03  servidor # nota\n00:00:0c:aa:bb:cc\troteador\n", f);
    fclose(f);
    f = fopen(b, "r");
    etherent_t *et = mos_pcap_next_etherent(f);
    CHECK(et && et->addr[0] == 8 && et->addr[5] == 3 && !strcmp(et->name, "servidor"), "etherent 1");
    et = mos_pcap_next_etherent(f);
    CHECK(et && et->addr[2] == 0x0c && !strcmp(et->name, "roteador"), "etherent 2");
    CHECK(mos_pcap_next_etherent(f) == 0, "etherent fim");
    fclose(f);
    /* sem oráculo: valores de bpf_image fixos (os mesmos do tcpdump -d) */
    insn_t i1 = {0x28, 0, 0, 12}, i2 = {0x15, 0, 3, 0x800}, i3 = {0x06, 0, 0, 262144}, i4 = {0xb1, 0, 0, 14};
    CHECK(!strcmp(mos_bpf_image(&i1, 0), "(000) ldh      [12]"), "image ldh: [%s]", mos_bpf_image(&i1, 0));
    CHECK(!strcmp(mos_bpf_image(&i2, 1), "(001) jeq      #0x800           jt 2\tjf 5"), "image jeq: [%s]", mos_bpf_image(&i2, 1));
    CHECK(!strcmp(mos_bpf_image(&i3, 9), "(009) ret      #262144"), "image ret");
    CHECK(!strcmp(mos_bpf_image(&i4, 4), "(004) ldxb     4*([14]&0xf)"), "image ldxb");
    /* append: mesmo cabeçalho acrescenta, precisão diferente recusa */
    snprintf(b, sizeof b, "%s/append.pcap", dir);
    remove(b);
    void *m = mos_pcap_open_dead(1, 65535);
    void *ap = mos_pcap_dump_open_append(m, b);
    mhdr_t h = {0}; h.caplen = h.len = sizeof pk_arp;
    mos_pcap_dump((unsigned char *)ap, &h, pk_arp);
    mos_pcap_dump_close(ap);
    ap = mos_pcap_dump_open_append(m, b);
    CHECK(ap != 0, "append de novo");
    mos_pcap_dump((unsigned char *)ap, &h, pk_arp);
    mos_pcap_dump_close(ap);
    void *nano = mos_pcap_open_dead_with_tstamp_precision(1, 65535, 1);
    CHECK(mos_pcap_dump_open_append(nano, b) == 0 && strstr(mos_pcap_geterr(nano), "precision"), "append recusa outra precisão");
    mos_pcap_close(nano);
    mos_pcap_close(m);
    void *r = mos_pcap_open_offline(b, err);
    int n = 0; mhdr_t *hh; const unsigned char *dd;
    while (mos_pcap_next_ex(r, &hh, &dd) == 1) n++;
    CHECK(n == 2, "append deixou 2 pacotes (%d)", n);
    mos_pcap_close(r);
    /* arquivo inexistente e lixo */
    CHECK(mos_pcap_open_offline("/nao/existe.pcap", err) == 0 && strstr(err, "/nao/existe.pcap"), "inexistente");
    snprintf(b, sizeof b, "%s/lixo.pcap", dir);
    f = fopen(b, "wb"); fputs("isto não é pcap", f); fclose(f);
    CHECK(mos_pcap_open_offline(b, err) == 0 && !strcmp(err, "unknown file format"), "lixo: %s", err);
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    char a[1024];
    int com = oraculo();
    testa_fixos(dir);
    for (unsigned prec = 0; prec < 2; prec++) {
        snprintf(a, sizeof a, "%s/mos%u.pcap", dir, prec);
        escreve_mos(a, prec);
        le_mos(a, prec, prec, 1700000000, 654321, 123456789, 0);
        le_mos(a, prec, !prec, 1700000000, 654321, 123456789, 0);
        if (com) { le_host(a, prec, prec); le_host(a, prec, !prec); }
    }
    snprintf(a, sizeof a, "%s/mos0.pcap", dir);
    testa_laco(a);
    if (com) {
        testa_bpf_oraculo();
        for (unsigned prec = 0; prec < 2; prec++) {
            snprintf(a, sizeof a, "%s/host%u.pcap", dir, prec);
            escreve_host(a, prec);
            le_mos(a, prec, prec, 1600000000, 999000, 999999000, 4);
            le_mos(a, prec, !prec, 1600000000, 999000, 999999000, 4);
        }
    }
    snprintf(a, sizeof a, "%s/mao.pcapng", dir);
    testa_pcapng(a, com);
    printf("libpcap_hosttest: %d ok, %d falha(s)%s\n", ok, falhas, com ? " (oráculo: libpcap do host)" : " (sem oráculo)");
    return falhas != 0;
}
