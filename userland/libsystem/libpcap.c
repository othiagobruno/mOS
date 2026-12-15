/*
 * mOS libSystem — libpcap (/usr/lib/libpcap.A.dylib), a API pública do pcap.h, bpf.h e namedb.h do SDK.
 *
 * O que é de verdade:
 *   - arquivos de captura: leitura do pcap clássico (micro e nanossegundos, nas duas ordens de bytes) e do pcapng
 *     (seção, interfaces com if_tsresol, pacotes EPB/SPB/PB), pcap_loop/dispatch/next/next_ex, filtro aplicado;
 *   - escrita: pcap_dump_open/fopen/open_append, ftell, flush, com a magia certa para a precisão do pcap_t;
 *   - BPF: o interpretador (bpf_filter), bpf_validate, bpf_image (o texto do tcpdump -d) e bpf_dump;
 *   - nomes: pcap_nametoaddr/addrinfo/netaddr/port/portrange/proto/eproto/llc, ether_aton/hostton, /etc/ethers;
 *   - tabelas DLT <-> LINKTYPE, textos de erro (pcap_statustostr), fontes "file://" e "rpcap://".
 * O que não há: captura ao vivo (o mOS não tem /dev/bpf): pcap_create devolve um pcap_t que falha no
 * pcap_activate com PCAP_ERROR e a mensagem no errbuf, como um Mac sem acesso ao BPF; pcap_open_live dá NULL.
 * O compilador de filtros só aceita a expressão vazia (aceita tudo); os programas BPF prontos rodam de verdade.
 * O pcap_pkthdr segue o layout da Apple: timeval de 16 bytes (tv_usec de 32 bits) e comment[256] no fim.
 */
#include "sys.h"
#include <stdarg.h>

typedef struct FILE_s FILE_;
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
void *memmove(void *d, const void *s, size_t n);
int vsnprintf(char *b, size_t n, const char *f, va_list a);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
size_t strcspn(const char *s, const char *r);
int snprintf(char *b, size_t n, const char *fmt, ...);
char *strerror(int e);
long strtol(const char *s, char **end, int base);
FILE_ *fopen(const char *p, const char *m);
size_t fread(void *b, size_t s, size_t n, FILE_ *f);
size_t fwrite(const void *b, size_t s, size_t n, FILE_ *f);
int fclose(FILE_ *f);
int fflush(FILE_ *f);
char *fgets(char *b, int n, FILE_ *f);
long long ftello(FILE_ *f);
int fseeko(FILE_ *f, long long off, int whence);
int fileno(FILE_ *f);
int fprintf(FILE_ *f, const char *fmt, ...);
int printf(const char *fmt, ...);
int puts(const char *s);
#ifdef MOS_HOST_TEST
extern FILE_ *stderr;
#define PCAP_STDERR stderr
#else
extern FILE_ *__stderrp;
#define PCAP_STDERR __stderrp
#endif

struct hostent_ { char *h_name; char **h_aliases; int h_addrtype, h_length; char **h_addr_list; };
struct servent_ { char *s_name; char **s_aliases; int s_port; char *s_proto; };
struct protoent_ { char *p_name; char **p_aliases; int p_proto; };
struct netent_ { char *n_name; char **n_aliases; int n_addrtype; u32 n_net; };
struct addrinfo_ { int ai_flags, ai_family, ai_socktype, ai_protocol; u32 ai_addrlen; void *a, *b, *c; };
struct hostent_ *gethostbyname(const char *n);
struct servent_ *getservbyname(const char *n, const char *proto);
struct protoent_ *getprotobyname(const char *n);
struct netent_ *getnetbyname(const char *n);
int getaddrinfo(const char *host, const char *serv, const struct addrinfo_ *hints, struct addrinfo_ **res);
int ether_hostton(const char *name, void *ea);

#define PCAP_ERRBUF_SIZE 256
#define PCAP_BUF_SIZE 1024
#define PCAP_ERROR (-1)
#define PCAP_ERROR_BREAK (-2)
#define PCAP_ERROR_NOT_ACTIVATED (-3)
#define PCAP_ERROR_ACTIVATED (-4)
#define PCAP_ERROR_NO_SUCH_DEVICE (-5)
#define PCAP_ERROR_RFMON_NOTSUP (-6)
#define PCAP_ERROR_NOT_RFMON (-7)
#define PCAP_ERROR_PERM_DENIED (-8)
#define PCAP_ERROR_IFACE_NOT_UP (-9)
#define PCAP_ERROR_CANTSET_TSTAMP_TYPE (-10)
#define PCAP_ERROR_PROMISC_PERM_DENIED (-11)
#define PCAP_ERROR_TSTAMP_PRECISION_NOTSUP (-12)
#define PCAP_WARNING 1
#define PCAP_WARNING_PROMISC_NOTSUP 2
#define PCAP_WARNING_TSTAMP_TYPE_NOTSUP 3
#define PCAP_TSTAMP_PRECISION_MICRO 0
#define PCAP_TSTAMP_PRECISION_NANO 1
#define PCAP_SRC_FILE 2
#define PCAP_SRC_IFLOCAL 3
#define PCAP_SRC_IFREMOTE 4
#define PROTO_UNDEF (-1)
#define MAX_SNAPLEN 262144
#define MAX_CAPLEN (1u << 28)

/* ---------------------------------------------------------------- tipos públicos (layout do SDK) */
typedef struct { u16 code; u8 jt, jf; u32 k; } bpf_insn_t;
typedef struct { u32 bf_len; bpf_insn_t *bf_insns; } bpf_prog_t;
typedef struct { i64 tv_sec; int tv_usec; int pad_; u32 caplen, len; char comment[256]; } pkthdr_t;   /* struct pcap_pkthdr */
typedef struct { u32 ps_recv, ps_drop, ps_ifdrop; } pstat_t;
typedef struct { int method, value; } psamp_t;
typedef void (*pcap_handler_t)(u8 *user, const pkthdr_t *h, const u8 *data);

enum { K_CRIADO = 1, K_MORTO, K_ARQUIVO };
enum { F_PCAP = 1, F_PCAPNG };
#define PCAP_MAGIC 0x50434150u
#define NG_MAXIF 64

typedef struct {
    u32 magic;
    int kind, ativo, linktype, linktype_ext, snaplen, prec, tstype, brk, swapped, vmaj, vmin;
    int promisc, timeout, bufsize_req, rfmon, imediato;
    FILE_ *f; int fmt, fprec;
    struct { int linktype, snaplen; u64 res; int potencia10; } ifs[NG_MAXIF];
    int nifs;
    u8 *buf; u32 bufsz;
    pkthdr_t h;
    bpf_insn_t *filtro; u32 nfiltro;
    psamp_t samp;
    int want_pktap, exthdr, fim;
    char err[PCAP_ERRBUF_SIZE];
} pcap_t;

static pcap_t *P(void *p) { return p && ((pcap_t *)p)->magic == PCAP_MAGIC ? (pcap_t *)p : 0; }
static void cpy(char *d, size_t n, const char *s) { size_t l = strlen(s); if (l >= n) l = n - 1; memcpy(d, s, l); d[l] = 0; }
static void seterr(pcap_t *p, const char *fmt, ...) {
    if (!p) return;
    va_list ap; va_start(ap, fmt);
    vsnprintf(p->err, sizeof p->err, fmt, ap);
    va_end(ap);
}
#ifdef MOS_HOST_TEST
extern int *__errno_location(void);
static int erro_atual(void) { return *__errno_location(); }
#else
extern int *__error(void);
static int erro_atual(void) { return *__error(); }
#endif
static void to_errbuf(char *e, const char *s) { if (e) cpy(e, PCAP_ERRBUF_SIZE, s); }

/* ---------------------------------------------------------------- DLT <-> LINKTYPE (pcap-common.c, valores do macOS) */
static const struct { short dlt, lt; } lt_map[] = {
    {0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}, {6, 6}, {7, 7}, {8, 8}, {9, 9}, {10, 10},
    {11, 100}, {12, 101}, {15, 102}, {16, 103}, {19, 106}, {50, 50}, {51, 51}, {99, 99},
};
int dlt_to_linktype(int dlt) {
    if (dlt == 18) return 246;                       /* DLT_PFSYNC -> LINKTYPE_PFSYNC */
    if (dlt == 149) return 258;                      /* DLT_PKTAP (DLT_USER2 na Apple) -> LINKTYPE_PKTAP */
    if (dlt >= 104 && dlt <= 289) return dlt;        /* faixa em que os dois coincidem */
    for (unsigned i = 0; i < sizeof lt_map / sizeof lt_map[0]; i++) if (lt_map[i].dlt == dlt) return lt_map[i].lt;
    return -1;
}
int linktype_to_dlt(int lt) {
    if (lt == 246) return 18;
    if (lt == 258) return 149;
    if (lt >= 104 && lt <= 289) return lt;
    for (unsigned i = 0; i < sizeof lt_map / sizeof lt_map[0]; i++) if (lt_map[i].lt == lt) return lt_map[i].dlt;
    return lt;
}

/* ---------------------------------------------------------------- BPF */
#define BPF_CLASS(c) ((c) & 0x07)
#define BPF_SIZE(c) ((c) & 0x18)
#define BPF_MODE(c) ((c) & 0xe0)
#define BPF_OP(c) ((c) & 0xf0)
#define BPF_SRC(c) ((c) & 0x08)
#define BPF_RVAL(c) ((c) & 0x18)
#define BPF_MISCOP(c) ((c) & 0xf8)
enum { BPF_LD = 0, BPF_LDX = 1, BPF_ST = 2, BPF_STX = 3, BPF_ALU = 4, BPF_JMP = 5, BPF_RET = 6, BPF_MISC = 7 };
enum { BPF_W = 0x00, BPF_H = 0x08, BPF_B = 0x10 };
enum { BPF_IMM = 0x00, BPF_ABS = 0x20, BPF_IND = 0x40, BPF_MEM = 0x60, BPF_LEN = 0x80, BPF_MSH = 0xa0 };
enum { BPF_ADD = 0x00, BPF_SUB = 0x10, BPF_MUL = 0x20, BPF_DIV = 0x30, BPF_OR = 0x40, BPF_AND = 0x50, BPF_LSH = 0x60,
       BPF_RSH = 0x70, BPF_NEG = 0x80, BPF_MOD = 0x90, BPF_XOR = 0xa0 };
enum { BPF_JA = 0x00, BPF_JEQ = 0x10, BPF_JGT = 0x20, BPF_JGE = 0x30, BPF_JSET = 0x40 };
enum { BPF_K = 0x00, BPF_X = 0x08, BPF_A = 0x10 };
enum { BPF_TAX = 0x00, BPF_TXA = 0x80 };
#define BPF_MEMWORDS 16

u32 bpf_filter(const bpf_insn_t *pc, const u8 *p, u32 wirelen, u32 buflen) {
    u32 A = 0, X = 0, k, mem[BPF_MEMWORDS];
    if (!pc) return (u32)-1;                         /* sem filtro: aceita o pacote inteiro */
    memset(mem, 0, sizeof mem);
    for (--pc;;) {
        ++pc;
        switch (pc->code) {
        default: return 0;
        case BPF_RET | BPF_K: return pc->k;
        case BPF_RET | BPF_A: return A;
        case BPF_LD | BPF_W | BPF_ABS:
            k = pc->k; if (k > buflen || 4 > buflen - k) return 0;
            A = (u32)p[k] << 24 | (u32)p[k + 1] << 16 | (u32)p[k + 2] << 8 | p[k + 3]; continue;
        case BPF_LD | BPF_H | BPF_ABS:
            k = pc->k; if (k > buflen || 2 > buflen - k) return 0;
            A = (u32)p[k] << 8 | p[k + 1]; continue;
        case BPF_LD | BPF_B | BPF_ABS:
            k = pc->k; if (k >= buflen) return 0;
            A = p[k]; continue;
        case BPF_LD | BPF_W | BPF_LEN: A = wirelen; continue;
        case BPF_LDX | BPF_W | BPF_LEN: X = wirelen; continue;
        case BPF_LD | BPF_W | BPF_IND:
            k = X + pc->k; if (pc->k > buflen || X > buflen - pc->k || 4 > buflen - k) return 0;
            A = (u32)p[k] << 24 | (u32)p[k + 1] << 16 | (u32)p[k + 2] << 8 | p[k + 3]; continue;
        case BPF_LD | BPF_H | BPF_IND:
            k = X + pc->k; if (X > buflen || pc->k > buflen - X || 2 > buflen - k) return 0;
            A = (u32)p[k] << 8 | p[k + 1]; continue;
        case BPF_LD | BPF_B | BPF_IND:
            k = X + pc->k; if (pc->k >= buflen || X >= buflen - pc->k) return 0;
            A = p[k]; continue;
        case BPF_LDX | BPF_MSH | BPF_B:
            k = pc->k; if (k >= buflen) return 0;
            X = (p[k] & 0xf) << 2; continue;
        case BPF_LD | BPF_IMM: A = pc->k; continue;
        case BPF_LDX | BPF_IMM: X = pc->k; continue;
        case BPF_LD | BPF_MEM: A = mem[pc->k & 15]; continue;
        case BPF_LDX | BPF_MEM: X = mem[pc->k & 15]; continue;
        case BPF_ST: mem[pc->k & 15] = A; continue;
        case BPF_STX: mem[pc->k & 15] = X; continue;
        case BPF_JMP | BPF_JA: pc += pc->k; continue;
        case BPF_JMP | BPF_JGT | BPF_K: pc += (A > pc->k) ? pc->jt : pc->jf; continue;
        case BPF_JMP | BPF_JGE | BPF_K: pc += (A >= pc->k) ? pc->jt : pc->jf; continue;
        case BPF_JMP | BPF_JEQ | BPF_K: pc += (A == pc->k) ? pc->jt : pc->jf; continue;
        case BPF_JMP | BPF_JSET | BPF_K: pc += (A & pc->k) ? pc->jt : pc->jf; continue;
        case BPF_JMP | BPF_JGT | BPF_X: pc += (A > X) ? pc->jt : pc->jf; continue;
        case BPF_JMP | BPF_JGE | BPF_X: pc += (A >= X) ? pc->jt : pc->jf; continue;
        case BPF_JMP | BPF_JEQ | BPF_X: pc += (A == X) ? pc->jt : pc->jf; continue;
        case BPF_JMP | BPF_JSET | BPF_X: pc += (A & X) ? pc->jt : pc->jf; continue;
        case BPF_ALU | BPF_ADD | BPF_X: A += X; continue;
        case BPF_ALU | BPF_SUB | BPF_X: A -= X; continue;
        case BPF_ALU | BPF_MUL | BPF_X: A *= X; continue;
        case BPF_ALU | BPF_DIV | BPF_X: if (X == 0) return 0; A /= X; continue;
        case BPF_ALU | BPF_MOD | BPF_X: if (X == 0) return 0; A %= X; continue;
        case BPF_ALU | BPF_AND | BPF_X: A &= X; continue;
        case BPF_ALU | BPF_OR | BPF_X: A |= X; continue;
        case BPF_ALU | BPF_XOR | BPF_X: A ^= X; continue;
        case BPF_ALU | BPF_LSH | BPF_X: A = X < 32 ? A << X : 0; continue;
        case BPF_ALU | BPF_RSH | BPF_X: A = X < 32 ? A >> X : 0; continue;
        case BPF_ALU | BPF_ADD | BPF_K: A += pc->k; continue;
        case BPF_ALU | BPF_SUB | BPF_K: A -= pc->k; continue;
        case BPF_ALU | BPF_MUL | BPF_K: A *= pc->k; continue;
        case BPF_ALU | BPF_DIV | BPF_K: A /= pc->k; continue;   /* k != 0: o bpf_validate recusa */
        case BPF_ALU | BPF_MOD | BPF_K: A %= pc->k; continue;
        case BPF_ALU | BPF_AND | BPF_K: A &= pc->k; continue;
        case BPF_ALU | BPF_OR | BPF_K: A |= pc->k; continue;
        case BPF_ALU | BPF_XOR | BPF_K: A ^= pc->k; continue;
        case BPF_ALU | BPF_LSH | BPF_K: A = pc->k < 32 ? A << pc->k : 0; continue;
        case BPF_ALU | BPF_RSH | BPF_K: A = pc->k < 32 ? A >> pc->k : 0; continue;
        case BPF_ALU | BPF_NEG: A = (u32)-(i32)A; continue;
        case BPF_MISC | BPF_TAX: X = A; continue;
        case BPF_MISC | BPF_TXA: A = X; continue;
        }
    }
}

/* as regras do bpf_validate do libpcap: modos válidos, memória < 16, saltos dentro do programa, divisão por
 * constante zero recusada e a última instrução é um RET */
int bpf_validate(const bpf_insn_t *f, int len) {
    if (!f || len < 1) return 0;
    for (int i = 0; i < len; ++i) {
        const bpf_insn_t *p = &f[i];
        u32 from = (u32)i + 1;
        switch (BPF_CLASS(p->code)) {
        case BPF_LD: case BPF_LDX:
            switch (BPF_MODE(p->code)) {
            case BPF_IMM: case BPF_ABS: case BPF_IND: case BPF_MSH: case BPF_LEN: break;
            case BPF_MEM: if (p->k >= BPF_MEMWORDS) return 0; break;
            default: return 0;
            }
            break;
        case BPF_ST: case BPF_STX:
            if (p->k >= BPF_MEMWORDS) return 0;
            break;
        case BPF_ALU:
            switch (BPF_OP(p->code)) {
            case BPF_ADD: case BPF_SUB: case BPF_MUL: case BPF_OR: case BPF_AND: case BPF_XOR: case BPF_LSH: case BPF_RSH:
            case BPF_NEG: break;
            case BPF_DIV: case BPF_MOD: if (BPF_SRC(p->code) == BPF_K && p->k == 0) return 0; break;
            default: return 0;
            }
            break;
        case BPF_JMP:
            switch (BPF_OP(p->code)) {
            case BPF_JA: if (from + p->k < from || from + p->k >= (u32)len) return 0; break;
            case BPF_JEQ: case BPF_JGT: case BPF_JGE: case BPF_JSET:
                if (from + p->jt >= (u32)len || from + p->jf >= (u32)len) return 0;
                break;
            default: return 0;
            }
            break;
        case BPF_RET: case BPF_MISC: break;
        }
    }
    return BPF_CLASS(f[len - 1].code) == BPF_RET;
}

/* o texto que o tcpdump -d imprime (bpf_image.c do libpcap) */
char *bpf_image(const bpf_insn_t *p, int n) {
    static char image[256];
    char ob[64];
    const char *op, *operand = ob;
    ob[0] = 0;
    switch (p->code) {
    default: op = "unimp"; snprintf(ob, sizeof ob, "0x%x", p->code); break;
    case BPF_RET | BPF_K: op = "ret"; snprintf(ob, sizeof ob, "#%d", p->k); break;
    case BPF_RET | BPF_A: op = "ret"; operand = ""; break;
    case BPF_LD | BPF_W | BPF_ABS: op = "ld"; snprintf(ob, sizeof ob, "[%d]", p->k); break;
    case BPF_LD | BPF_H | BPF_ABS: op = "ldh"; snprintf(ob, sizeof ob, "[%d]", p->k); break;
    case BPF_LD | BPF_B | BPF_ABS: op = "ldb"; snprintf(ob, sizeof ob, "[%d]", p->k); break;
    case BPF_LD | BPF_W | BPF_LEN: op = "ld"; operand = "#pktlen"; break;
    case BPF_LD | BPF_W | BPF_IND: op = "ld"; snprintf(ob, sizeof ob, "[x + %d]", p->k); break;
    case BPF_LD | BPF_H | BPF_IND: op = "ldh"; snprintf(ob, sizeof ob, "[x + %d]", p->k); break;
    case BPF_LD | BPF_B | BPF_IND: op = "ldb"; snprintf(ob, sizeof ob, "[x + %d]", p->k); break;
    case BPF_LD | BPF_IMM: op = "ld"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_LDX | BPF_IMM: op = "ldx"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_LDX | BPF_MSH | BPF_B: op = "ldxb"; snprintf(ob, sizeof ob, "4*([%d]&0xf)", p->k); break;
    case BPF_LD | BPF_MEM: op = "ld"; snprintf(ob, sizeof ob, "M[%d]", p->k); break;
    case BPF_LDX | BPF_MEM: op = "ldx"; snprintf(ob, sizeof ob, "M[%d]", p->k); break;
    case BPF_ST: op = "st"; snprintf(ob, sizeof ob, "M[%d]", p->k); break;
    case BPF_STX: op = "stx"; snprintf(ob, sizeof ob, "M[%d]", p->k); break;
    case BPF_JMP | BPF_JA: op = "ja"; snprintf(ob, sizeof ob, "%d", n + 1 + (int)p->k); break;
    case BPF_JMP | BPF_JGT | BPF_K: op = "jgt"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_JMP | BPF_JGE | BPF_K: op = "jge"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_JMP | BPF_JEQ | BPF_K: op = "jeq"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_JMP | BPF_JSET | BPF_K: op = "jset"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_JMP | BPF_JGT | BPF_X: op = "jgt"; operand = "x"; break;
    case BPF_JMP | BPF_JGE | BPF_X: op = "jge"; operand = "x"; break;
    case BPF_JMP | BPF_JEQ | BPF_X: op = "jeq"; operand = "x"; break;
    case BPF_JMP | BPF_JSET | BPF_X: op = "jset"; operand = "x"; break;
    case BPF_ALU | BPF_ADD | BPF_X: op = "add"; operand = "x"; break;
    case BPF_ALU | BPF_SUB | BPF_X: op = "sub"; operand = "x"; break;
    case BPF_ALU | BPF_MUL | BPF_X: op = "mul"; operand = "x"; break;
    case BPF_ALU | BPF_DIV | BPF_X: op = "div"; operand = "x"; break;
    case BPF_ALU | BPF_MOD | BPF_X: op = "mod"; operand = "x"; break;
    case BPF_ALU | BPF_AND | BPF_X: op = "and"; operand = "x"; break;
    case BPF_ALU | BPF_OR | BPF_X: op = "or"; operand = "x"; break;
    case BPF_ALU | BPF_XOR | BPF_X: op = "xor"; operand = "x"; break;
    case BPF_ALU | BPF_LSH | BPF_X: op = "lsh"; operand = "x"; break;
    case BPF_ALU | BPF_RSH | BPF_X: op = "rsh"; operand = "x"; break;
    case BPF_ALU | BPF_ADD | BPF_K: op = "add"; snprintf(ob, sizeof ob, "#%d", p->k); break;
    case BPF_ALU | BPF_SUB | BPF_K: op = "sub"; snprintf(ob, sizeof ob, "#%d", p->k); break;
    case BPF_ALU | BPF_MUL | BPF_K: op = "mul"; snprintf(ob, sizeof ob, "#%d", p->k); break;
    case BPF_ALU | BPF_DIV | BPF_K: op = "div"; snprintf(ob, sizeof ob, "#%d", p->k); break;
    case BPF_ALU | BPF_MOD | BPF_K: op = "mod"; snprintf(ob, sizeof ob, "#%d", p->k); break;
    case BPF_ALU | BPF_AND | BPF_K: op = "and"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_ALU | BPF_OR | BPF_K: op = "or"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_ALU | BPF_XOR | BPF_K: op = "xor"; snprintf(ob, sizeof ob, "#0x%x", p->k); break;
    case BPF_ALU | BPF_LSH | BPF_K: op = "lsh"; snprintf(ob, sizeof ob, "#%d", p->k); break;
    case BPF_ALU | BPF_RSH | BPF_K: op = "rsh"; snprintf(ob, sizeof ob, "#%d", p->k); break;
    case BPF_ALU | BPF_NEG: op = "neg"; break;
    case BPF_MISC | BPF_TAX: op = "tax"; break;
    case BPF_MISC | BPF_TXA: op = "txa"; break;
    }
    if (BPF_CLASS(p->code) == BPF_JMP && BPF_OP(p->code) != BPF_JA)
        snprintf(image, sizeof image, "(%03d) %-8s %-16s jt %d\tjf %d", n, op, operand, n + 1 + p->jt, n + 1 + p->jf);
    else
        snprintf(image, sizeof image, "(%03d) %-8s %s", n, op, operand);
    return image;
}

void bpf_dump(const bpf_prog_t *p, int option) {
    if (!p) return;
    const bpf_insn_t *in = p->bf_insns;
    int n = (int)p->bf_len;
    if (option > 2) {
        printf("%d\n", n);
        for (int i = 0; i < n; ++i) printf("%u %u %u %u\n", in[i].code, in[i].jt, in[i].jf, in[i].k);
        return;
    }
    if (option > 1) {
        for (int i = 0; i < n; ++i) printf("{ 0x%x, %d, %d, 0x%08x },\n", in[i].code, in[i].jt, in[i].jf, in[i].k);
        return;
    }
    for (int i = 0; i < n; ++i) puts(bpf_image(&in[i], i));
}

/* ---------------------------------------------------------------- pcap_t: criação, captura morta e estado */
static pcap_t *novo(int kind) {
    pcap_t *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->magic = PCAP_MAGIC; p->kind = kind;
    p->snaplen = MAX_SNAPLEN; p->vmaj = 2; p->vmin = 4;
    return p;
}
void *pcap_open_dead_with_tstamp_precision(int linktype, int snaplen, u32 prec) {
    if (prec != PCAP_TSTAMP_PRECISION_MICRO && prec != PCAP_TSTAMP_PRECISION_NANO) return 0;
    pcap_t *p = novo(K_MORTO);
    if (!p) return 0;
    p->linktype = linktype; p->linktype_ext = linktype;
    p->snaplen = snaplen > 0 ? snaplen : MAX_SNAPLEN;
    p->prec = (int)prec; p->ativo = 1;
    return p;
}
void *pcap_open_dead(int linktype, int snaplen) { return pcap_open_dead_with_tstamp_precision(linktype, snaplen, 0); }

static const char sem_bpf[] = "captura de pacotes indisponível no mOS (sem /dev/bpf)";
/* pcap_create dá um pcap_t de verdade; os ajustes valem até o pcap_activate, que falha (sem /dev/bpf) */
void *pcap_create(const char *dev, char *err) {
    (void)err;
    pcap_t *p = novo(K_CRIADO);
    if (!p) { to_errbuf(err, "sem memória"); return 0; }
    p->linktype = 1; p->linktype_ext = 1;
    (void)dev;
    return p;
}
#define ANTES(p) do { if (!P(p)) return PCAP_ERROR; if (P(p)->ativo) { seterr(P(p), "can't perform  operation on activated capture"); return PCAP_ERROR_ACTIVATED; } } while (0)
int pcap_set_snaplen(void *p, int n) { ANTES(p); P(p)->snaplen = n > 0 ? n : MAX_SNAPLEN; return 0; }
int pcap_set_promisc(void *p, int on) { ANTES(p); P(p)->promisc = on; return 0; }
int pcap_set_rfmon(void *p, int on) { ANTES(p); P(p)->rfmon = on; return 0; }
int pcap_set_timeout(void *p, int ms) { ANTES(p); P(p)->timeout = ms; return 0; }
int pcap_set_immediate_mode(void *p, int on) { ANTES(p); P(p)->imediato = on; return 0; }
int pcap_set_buffer_size(void *p, int n) { ANTES(p); if (n > 0) P(p)->bufsize_req = n; return 0; }
int pcap_set_tstamp_type(void *p, int t) { ANTES(p); return t == 0 ? 0 : PCAP_WARNING_TSTAMP_TYPE_NOTSUP; }
int pcap_set_tstamp_precision(void *p, int prec) {
    ANTES(p);
    if (prec != PCAP_TSTAMP_PRECISION_MICRO && prec != PCAP_TSTAMP_PRECISION_NANO) return PCAP_ERROR_TSTAMP_PRECISION_NOTSUP;
    P(p)->prec = prec;
    return 0;
}
int pcap_get_tstamp_precision(void *p) { return P(p) ? P(p)->prec : PCAP_ERROR; }
int pcap_can_set_rfmon(void *p) { return P(p) ? 0 : PCAP_ERROR; }
int pcap_set_want_pktap(void *p, int on) { ANTES(p); P(p)->want_pktap = on; return 0; }
int pcap_apple_set_exthdr(void *p, int on) { if (!P(p)) return PCAP_ERROR; P(p)->exthdr = on; return 0; }
int pcap_activate(void *p) {
    if (!P(p)) return PCAP_ERROR;
    if (P(p)->ativo) return PCAP_ERROR_ACTIVATED;
    seterr(P(p), "%s", sem_bpf);
    return PCAP_ERROR;
}
void *pcap_open_live(const char *dev, int snap, int promisc, int ms, char *err) {
    (void)dev; (void)snap; (void)promisc; (void)ms;
    to_errbuf(err, sem_bpf);
    return 0;
}
int pcap_findalldevs(void **devs, char *err) { (void)err; if (devs) *devs = 0; return 0; }   /* nenhuma interface */
void pcap_freealldevs(void *devs) { (void)devs; }
char *pcap_lookupdev(char *err) { to_errbuf(err, "no suitable device found"); return 0; }
int pcap_lookupnet(const char *dev, u32 *net, u32 *mask, char *err) {
    (void)dev;
    if (net) *net = 0;
    if (mask) *mask = 0;
    to_errbuf(err, sem_bpf);
    return -1;
}
int pcap_init(u32 opts, char *err) {
    if (opts > 1) { to_errbuf(err, "Unknown options specified"); return PCAP_ERROR; }
    return 0;
}

void pcap_close(void *pp) {
    pcap_t *p = P(pp);
    if (!p) return;
    if (p->kind == K_ARQUIVO && p->f) fclose(p->f);
    free(p->buf); free(p->filtro);
    p->magic = 0;
    free(p);
}
char *pcap_geterr(void *p) { return P(p) ? P(p)->err : (char *)sem_bpf; }
void pcap_perror(void *p, const char *prefix) { fprintf(PCAP_STDERR, "%s: %s\n", prefix ? prefix : "", pcap_geterr(p)); }
int pcap_datalink(void *p) { return !P(p) ? PCAP_ERROR : P(p)->ativo ? P(p)->linktype : PCAP_ERROR_NOT_ACTIVATED; }
int pcap_datalink_ext(void *p) { return !P(p) ? PCAP_ERROR : P(p)->ativo ? P(p)->linktype_ext : PCAP_ERROR_NOT_ACTIVATED; }
int pcap_snapshot(void *p) { return !P(p) ? PCAP_ERROR : P(p)->ativo ? P(p)->snaplen : PCAP_ERROR_NOT_ACTIVATED; }
int pcap_is_swapped(void *p) { return !P(p) ? PCAP_ERROR : P(p)->ativo ? P(p)->swapped : PCAP_ERROR_NOT_ACTIVATED; }
int pcap_major_version(void *p) { return !P(p) ? PCAP_ERROR : P(p)->ativo ? P(p)->vmaj : PCAP_ERROR_NOT_ACTIVATED; }
int pcap_minor_version(void *p) { return !P(p) ? PCAP_ERROR : P(p)->ativo ? P(p)->vmin : PCAP_ERROR_NOT_ACTIVATED; }
int pcap_bufsize(void *p) { return !P(p) ? PCAP_ERROR : P(p)->ativo ? (int)P(p)->bufsz : PCAP_ERROR_NOT_ACTIVATED; }
FILE_ *pcap_file(void *p) { return P(p) && P(p)->kind == K_ARQUIVO ? P(p)->f : 0; }
int pcap_fileno(void *p) { return P(p) && P(p)->kind == K_ARQUIVO && P(p)->f ? fileno(P(p)->f) : -1; }
int pcap_get_selectable_fd(void *p) { return pcap_fileno(p); }
int pcap_get_selectable_fd_list(void *p, int **list) {
    int fd = pcap_fileno(p);
    if (!list) return -1;
    *list = 0;
    if (fd < 0) return 0;
    *list = malloc(sizeof(int));
    if (!*list) return -1;
    **list = fd;
    return 1;
}
void pcap_free_selectable_fd_list(int *list) { free(list); }
const void *pcap_get_required_select_timeout(void *p) { (void)p; return 0; }   /* select basta: não precisa de prazo */
psamp_t *pcap_setsampling(void *p) { return P(p) ? &P(p)->samp : 0; }

static int por_tipo(pcap_t *p, const char *arq, const char *morto) {
    seterr(p, "%s", p->kind == K_ARQUIVO ? arq : morto);
    return PCAP_ERROR;
}
int pcap_setnonblock(void *pp, int nb, char *err) {
    pcap_t *p = P(pp);
    (void)nb;
    if (!p) return PCAP_ERROR;
    if (p->kind == K_CRIADO) return 0;
    por_tipo(p, "Savefiles cannot be put into non-blocking mode", "A pcap_open_dead pcap_t does not have a non-blocking mode setting");
    to_errbuf(err, p->err);
    return PCAP_ERROR;
}
int pcap_getnonblock(void *pp, char *err) {
    pcap_t *p = P(pp);
    if (!p) return PCAP_ERROR;
    if (p->kind != K_MORTO) return 0;
    seterr(p, "A pcap_open_dead pcap_t does not have a non-blocking mode setting");
    to_errbuf(err, p->err);
    return PCAP_ERROR;
}
int pcap_inject(void *pp, const void *buf, size_t n) {
    pcap_t *p = P(pp);
    (void)buf; (void)n;
    if (!p) return PCAP_ERROR;
    if (p->kind == K_CRIADO) { seterr(p, "This operation isn't properly handled by that device"); return PCAP_ERROR_NOT_ACTIVATED; }
    return por_tipo(p, "Sending packets isn't supported on savefiles", "Packets can't be sent on a pcap_open_dead pcap_t");
}
int pcap_sendpacket(void *p, const u8 *buf, int n) { return pcap_inject(p, buf, (size_t)(n < 0 ? 0 : n)) < 0 ? -1 : 0; }
int pcap_setdirection(void *pp, int d) {
    pcap_t *p = P(pp);
    (void)d;
    if (!p) return PCAP_ERROR;
    if (p->kind == K_CRIADO) return PCAP_ERROR_NOT_ACTIVATED;
    return por_tipo(p, "Setting direction is not supported on savefiles", "Setting direction is not supported on a pcap_open_dead pcap_t");
}
int pcap_stats(void *pp, pstat_t *st) {
    pcap_t *p = P(pp);
    (void)st;
    if (!p) return PCAP_ERROR;
    if (p->kind == K_CRIADO) return PCAP_ERROR_NOT_ACTIVATED;
    return por_tipo(p, "Statistics aren't available from savefiles", "Statistics aren't available from a pcap_open_dead pcap_t");
}
int pcap_list_datalinks(void *pp, int **out) {
    pcap_t *p = P(pp);
    if (!p || !out) return PCAP_ERROR;
    if (!p->ativo) return PCAP_ERROR_NOT_ACTIVATED;
    *out = malloc(sizeof(int));
    if (!*out) return PCAP_ERROR;
    **out = p->linktype;
    return 1;
}
void pcap_free_datalinks(int *l) { free(l); }
int pcap_set_datalink(void *pp, int dlt) {
    pcap_t *p = P(pp);
    if (!p) return -1;
    if (p->linktype == dlt) return 0;
    seterr(p, "DLT %d is not one of the DLTs supported by this device", dlt);
    return -1;
}
int pcap_list_tstamp_types(void *p, int **out) {
    if (!P(p) || !out) return PCAP_ERROR;
    *out = malloc(sizeof(int));
    if (!*out) return PCAP_ERROR;
    **out = 0;                                       /* PCAP_TSTAMP_HOST */
    return 1;
}
void pcap_free_tstamp_types(int *l) { free(l); }
void pcap_breakloop(void *p) { if (P(p)) P(p)->brk = 1; }

/* ---------------------------------------------------------------- filtro */
int pcap_compile(void *pp, bpf_prog_t *prog, const char *expr, int opt, u32 mask) {
    pcap_t *p = P(pp);
    (void)opt; (void)mask;
    if (!prog) return PCAP_ERROR;
    if (p && !p->ativo) { seterr(p, "not-yet-activated pcap_t passed to pcap_compile"); return PCAP_ERROR; }
    while (expr && (*expr == ' ' || *expr == '\t' || *expr == '\n')) expr++;
    if (expr && *expr) { seterr(p, "o mOS não compila expressões de filtro BPF (só a vazia)"); return PCAP_ERROR; }
    prog->bf_insns = malloc(sizeof(bpf_insn_t));
    if (!prog->bf_insns) return PCAP_ERROR;
    prog->bf_insns[0] = (bpf_insn_t){BPF_RET | BPF_K, 0, 0, p ? (u32)p->snaplen : MAX_SNAPLEN};
    prog->bf_len = 1;
    return 0;
}
int pcap_compile_nopcap(int snaplen, int linktype, bpf_prog_t *prog, const char *expr, int opt, u32 mask) {
    void *p = pcap_open_dead(linktype, snaplen);
    if (!p) return PCAP_ERROR;
    int r = pcap_compile(p, prog, expr, opt, mask);
    pcap_close(p);
    return r;
}
void pcap_freecode(bpf_prog_t *prog) { if (prog) { free(prog->bf_insns); prog->bf_insns = 0; prog->bf_len = 0; } }
int pcap_setfilter(void *pp, bpf_prog_t *prog) {
    pcap_t *p = P(pp);
    if (!p || !prog) return PCAP_ERROR;
    if (!p->ativo) return PCAP_ERROR_NOT_ACTIVATED;
    if (!bpf_validate(prog->bf_insns, (int)prog->bf_len)) { seterr(p, "BPF program is not valid"); return PCAP_ERROR; }
    bpf_insn_t *n = malloc(prog->bf_len * sizeof *n);
    if (!n) { seterr(p, "sem memória"); return PCAP_ERROR; }
    memcpy(n, prog->bf_insns, prog->bf_len * sizeof *n);
    free(p->filtro);
    p->filtro = n; p->nfiltro = prog->bf_len;
    return 0;
}
int pcap_offline_filter(const bpf_prog_t *fp, const pkthdr_t *h, const u8 *pkt) {
    if (!fp || !fp->bf_insns || !h) return 0;
    return (int)bpf_filter(fp->bf_insns, pkt, h->len, h->caplen);
}

/* ---------------------------------------------------------------- leitura de arquivos de captura */
static u32 sw32(u32 v) { return v >> 24 | (v >> 8 & 0xff00) | (v << 8 & 0xff0000) | v << 24; }
static u16 sw16(u16 v) { return (u16)(v >> 8 | v << 8); }
static u32 rd32(pcap_t *p, const u8 *b) { u32 v; memcpy(&v, b, 4); return p->swapped ? sw32(v) : v; }
static u16 rd16(pcap_t *p, const u8 *b) { u16 v; memcpy(&v, b, 2); return p->swapped ? sw16(v) : v; }
static int garante(pcap_t *p, u32 n) {
    if (n <= p->bufsz) return 0;
    if (n > MAX_CAPLEN) { seterr(p, "invalid packet capture length %u, bigger than maximum of %u", n, MAX_CAPLEN); return -1; }
    u8 *b = realloc(p->buf, n);
    if (!b) { seterr(p, "sem memória para o buffer de pacotes"); return -1; }
    p->buf = b; p->bufsz = n;
    return 0;
}
/* converte o carimbo do arquivo para a precisão pedida pelo pcap_t */
static void carimbo(pcap_t *p, u64 sec, u64 frac, u64 frac_por_seg) {
    u64 alvo = p->prec == PCAP_TSTAMP_PRECISION_NANO ? 1000000000ull : 1000000ull, v;
    if (frac_por_seg == alvo) v = frac;
    else if (frac_por_seg > alvo && frac_por_seg % alvo == 0) v = frac / (frac_por_seg / alvo);
    else if (alvo % frac_por_seg == 0) v = frac * (alvo / frac_por_seg);
    else v = (u64)((double)frac * (double)alvo / (double)frac_por_seg);
    p->h.tv_sec = (i64)(sec + v / alvo);
    p->h.tv_usec = (int)(v % alvo);
}

static int le_pcap(pcap_t *p) {
    u8 r[16];
    size_t n = fread(r, 1, 16, p->f);
    if (n == 0) return 0;
    if (n != 16) { seterr(p, "truncated dump file; tried to read 16 header bytes, only got %u", (u32)n); return -1; }
    u32 caplen = rd32(p, r + 8), len = rd32(p, r + 12);
    if (garante(p, caplen ? caplen : 1) < 0) return -1;
    if (caplen && fread(p->buf, 1, caplen, p->f) != caplen) { seterr(p, "truncated dump file; tried to read %u captured bytes", caplen); return -1; }
    carimbo(p, rd32(p, r), rd32(p, r + 4), p->fprec == PCAP_TSTAMP_PRECISION_NANO ? 1000000000ull : 1000000ull);
    p->h.caplen = caplen; p->h.len = len < caplen ? caplen : len;
    return 1;
}

/* pcapng: lê blocos até um pacote; guarda as interfaces (tipo de enlace e if_tsresol) */
static int ng_idb(pcap_t *p, const u8 *b, u32 n) {
    if (n < 8 || p->nifs >= NG_MAXIF) return 0;
    int i = p->nifs++;
    p->ifs[i].linktype = linktype_to_dlt(rd16(p, b));
    p->ifs[i].snaplen = (int)rd32(p, b + 4);
    p->ifs[i].res = 1000000ull; p->ifs[i].potencia10 = 1;
    for (u32 o = 8; o + 4 <= n;) {
        u16 code = rd16(p, b + o), ol = rd16(p, b + o + 2);
        if (code == 0) break;
        if (code == 9 && ol >= 1 && o + 4 < n) {                   /* if_tsresol */
            u8 v = b[o + 4];
            u64 r = 1;
            if (v & 0x80) { for (int k = 0; k < (v & 0x7f) && k < 63; k++) r <<= 1; p->ifs[i].potencia10 = 0; }
            else for (int k = 0; k < v && k < 19; k++) r *= 10;
            p->ifs[i].res = r ? r : 1000000ull;
        }
        o += 4 + ((ol + 3u) & ~3u);
    }
    if (i == 0) { p->linktype = p->linktype_ext = p->ifs[0].linktype; p->snaplen = p->ifs[0].snaplen > 0 ? p->ifs[0].snaplen : MAX_SNAPLEN; }
    return 0;
}
static int le_pcapng(pcap_t *p) {
    for (;;) {
        u8 hb[8];
        size_t n = fread(hb, 1, 8, p->f);
        if (n == 0) return 0;
        if (n != 8) { seterr(p, "truncated pcapng dump file"); return -1; }
        u32 type, tot;
        memcpy(&type, hb, 4);
        if (type == 0x0A0D0D0Au) {                                  /* nova seção: a ordem de bytes pode mudar */
            u8 bom[4];
            if (fread(bom, 1, 4, p->f) != 4) { seterr(p, "truncated pcapng dump file"); return -1; }
            u32 m; memcpy(&m, bom, 4);
            if (m == 0x1A2B3C4Du) p->swapped = 0; else if (m == 0x4D3C2B1Au) p->swapped = 1;
            else { seterr(p, "unknown byte order magic in pcapng section header"); return -1; }
            tot = rd32(p, hb + 4);
            if (tot < 16 || tot > MAX_CAPLEN) { seterr(p, "invalid pcapng section header length %u", tot); return -1; }
            if (fseeko(p->f, (long long)tot - 12, 1) != 0) { seterr(p, "truncated pcapng dump file"); return -1; }
            p->nifs = 0;
            continue;
        }
        type = rd32(p, hb); tot = rd32(p, hb + 4);
        if (tot < 12 || (tot & 3) || tot > MAX_CAPLEN) { seterr(p, "invalid pcapng block length %u", tot); return -1; }
        u32 corpo = tot - 12;
        if (garante(p, corpo + 4) < 0) return -1;
        if (fread(p->buf, 1, corpo + 4, p->f) != corpo + 4) { seterr(p, "truncated pcapng dump file"); return -1; }
        const u8 *b = p->buf;
        if (type == 1) { ng_idb(p, b, corpo); continue; }
        u32 ifid = 0, caplen = 0, len = 0, off = 0;
        u64 ts = 0;
        int tem_ts = 0;
        if (type == 6 && corpo >= 20) {                             /* Enhanced Packet Block */
            ifid = rd32(p, b); ts = (u64)rd32(p, b + 4) << 32 | rd32(p, b + 8); tem_ts = 1;
            caplen = rd32(p, b + 12); len = rd32(p, b + 16); off = 20;
        } else if (type == 2 && corpo >= 20) {                      /* Packet Block (obsoleto) */
            ifid = rd16(p, b); ts = (u64)rd32(p, b + 4) << 32 | rd32(p, b + 8); tem_ts = 1;
            caplen = rd32(p, b + 12); len = rd32(p, b + 16); off = 20;
        } else if (type == 3 && corpo >= 4) {                       /* Simple Packet Block */
            len = rd32(p, b); off = 4; caplen = corpo - 4;
            if (p->nifs && p->ifs[0].snaplen > 0 && caplen > (u32)p->ifs[0].snaplen) caplen = (u32)p->ifs[0].snaplen;
            if (caplen > len) caplen = len;
        } else continue;                                            /* NRB, ISB, DSB, blocos da Apple...: pula */
        if (ifid >= (u32)p->nifs) { seterr(p, "a packet arrived on interface %u, but there's no Interface Description Block for that interface", ifid); return -1; }
        if (caplen > corpo - off) { seterr(p, "block total length is too small for the packet"); return -1; }
        u64 res = p->ifs[ifid].res;
        if (tem_ts) carimbo(p, ts / res, ts % res, res); else { p->h.tv_sec = 0; p->h.tv_usec = 0; }
        memmove(p->buf, p->buf + off, caplen);
        p->h.caplen = caplen; p->h.len = len < caplen ? caplen : len;
        return 1;
    }
}

int pcap_next_ex(void *pp, pkthdr_t **hdr, const u8 **data) {
    pcap_t *p = P(pp);
    if (hdr) *hdr = 0;
    if (data) *data = 0;
    if (!p) return PCAP_ERROR;
    if (p->kind != K_ARQUIVO) {
        if (p->kind == K_CRIADO) return PCAP_ERROR_NOT_ACTIVATED;
        seterr(p, "Packets aren't available from a pcap_open_dead pcap_t");
        return PCAP_ERROR;
    }
    for (;;) {
        if (p->brk) { p->brk = 0; return PCAP_ERROR_BREAK; }
        int r = p->fmt == F_PCAPNG ? le_pcapng(p) : le_pcap(p);
        if (r == 0) { p->fim = 1; return PCAP_ERROR_BREAK; }   /* fim do arquivo */
        if (r < 0) return PCAP_ERROR;
        if (p->filtro && !bpf_filter(p->filtro, p->buf, p->h.len, p->h.caplen)) continue;
        memset(p->h.comment, 0, sizeof p->h.comment);
        if (hdr) *hdr = &p->h;
        if (data) *data = p->buf;
        return 1;
    }
}
const u8 *pcap_next(void *p, pkthdr_t *h) {
    pkthdr_t *ph; const u8 *d;
    if (pcap_next_ex(p, &ph, &d) != 1) return 0;
    if (h) memcpy(h, ph, sizeof *h);
    return d;
}
/* pcap_loop: cnt <= 0 lê até o fim (0); pcap_dispatch devolve quantos pacotes entregou */
static int laco(void *pp, int cnt, pcap_handler_t cb, u8 *user, int dispatch) {
    pcap_t *p = P(pp);
    if (!p) return PCAP_ERROR;
    int n = 0;
    for (;;) {
        if (cnt > 0 && n >= cnt) return dispatch ? n : 0;
        pkthdr_t *h; const u8 *d;
        int r = pcap_next_ex(pp, &h, &d);
        if (r == 1) { if (cb) cb(user, h, d); n++; continue; }
        if (r == PCAP_ERROR_BREAK) {
            /* fim do arquivo devolve 0 (ou a contagem); pcap_breakloop devolve PCAP_ERROR_BREAK */
            if (!p->fim) return PCAP_ERROR_BREAK;
            return dispatch ? n : 0;
        }
        return r;
    }
}
int pcap_loop(void *p, int cnt, pcap_handler_t cb, u8 *user) { return laco(p, cnt, cb, user, 0); }
int pcap_dispatch(void *p, int cnt, pcap_handler_t cb, u8 *user) { return laco(p, cnt, cb, user, 1); }

static void *abre_arquivo(FILE_ *f, u32 prec, char *err, int fecha_no_erro) {
    if (prec != PCAP_TSTAMP_PRECISION_MICRO && prec != PCAP_TSTAMP_PRECISION_NANO) {
        to_errbuf(err, "unknown time stamp resolution");
        if (fecha_no_erro) fclose(f);
        return 0;
    }
    u8 h[24];
    size_t n = fread(h, 1, 4, f);
    if (n != 4) { to_errbuf(err, n ? "truncated dump file" : "empty dump file"); if (fecha_no_erro) fclose(f); return 0; }
    pcap_t *p = novo(K_ARQUIVO);
    if (!p) { to_errbuf(err, "sem memória"); if (fecha_no_erro) fclose(f); return 0; }
    p->f = f; p->prec = (int)prec; p->ativo = 1;
    u32 m; memcpy(&m, h, 4);
    if (m == 0xa1b2c3d4u || m == 0xa1b23c4du || m == 0xd4c3b2a1u || m == 0x4d3cb2a1u) {
        p->fmt = F_PCAP;
        p->swapped = m == 0xd4c3b2a1u || m == 0x4d3cb2a1u;
        p->fprec = (m == 0xa1b23c4du || m == 0x4d3cb2a1u) ? PCAP_TSTAMP_PRECISION_NANO : PCAP_TSTAMP_PRECISION_MICRO;
        if (fread(h + 4, 1, 20, f) != 20) { to_errbuf(err, "truncated dump file; tried to read 24 file header bytes"); goto falha; }
        p->vmaj = rd16(p, h + 4); p->vmin = rd16(p, h + 6);
        if (p->vmaj < 2) { snprintf(p->err, sizeof p->err, "archaic pcap savefile format %d.%d", p->vmaj, p->vmin); to_errbuf(err, p->err); goto falha; }
        u32 snap = rd32(p, h + 16), lt = rd32(p, h + 20);
        p->linktype = linktype_to_dlt((int)(lt & 0x03FFFFFF));
        p->linktype_ext = (int)(lt & 0xFC000000u) | p->linktype;   /* bits de FCS do LINKTYPE_EXT */
        p->snaplen = snap && snap <= MAX_SNAPLEN ? (int)snap : MAX_SNAPLEN;
        if (garante(p, (u32)p->snaplen) < 0) { to_errbuf(err, p->err); goto falha; }
        return p;
    }
    if (m == 0x0A0D0D0Au) {
        p->fmt = F_PCAPNG;
        u8 r[8];
        if (fread(r, 1, 8, f) != 8) { to_errbuf(err, "truncated pcapng dump file"); goto falha; }
        u32 bom; memcpy(&bom, r + 4, 4);
        if (bom == 0x1A2B3C4Du) p->swapped = 0; else if (bom == 0x4D3C2B1Au) p->swapped = 1;
        else { to_errbuf(err, "unknown file format"); goto falha; }
        u32 tot = rd32(p, r);
        u8 v[4];
        if (tot < 28 || tot > MAX_CAPLEN || fread(v, 1, 4, f) != 4) { to_errbuf(err, "invalid pcapng section header"); goto falha; }
        p->vmaj = rd16(p, v); p->vmin = rd16(p, v + 2);
        if (p->vmaj != 1) { snprintf(p->err, sizeof p->err, "unsupported pcapng savefile version %d.%d", p->vmaj, p->vmin); to_errbuf(err, p->err); goto falha; }
        if (fseeko(f, (long long)tot - 16, 1) != 0) { to_errbuf(err, "truncated pcapng dump file"); goto falha; }
        /* o tipo de enlace vem da primeira interface: lê os blocos até o primeiro IDB */
        for (;;) {
            u8 hb[8];
            if (fread(hb, 1, 8, f) != 8) { to_errbuf(err, "the capture file has no Interface Description Blocks"); goto falha; }
            u32 t = rd32(p, hb), bl = rd32(p, hb + 4);
            if (bl < 12 || (bl & 3) || bl > MAX_CAPLEN || garante(p, bl) < 0) { to_errbuf(err, "invalid pcapng block length"); goto falha; }
            if (t != 1) { if (fseeko(f, (long long)bl - 8, 1) != 0) { to_errbuf(err, "truncated pcapng dump file"); goto falha; } continue; }
            if (fread(p->buf, 1, bl - 8, f) != bl - 8) { to_errbuf(err, "truncated pcapng dump file"); goto falha; }
            ng_idb(p, p->buf, bl - 12);
            break;
        }
        return p;
    }
    to_errbuf(err, "unknown file format");
falha:
    p->f = 0;
    pcap_close(p);
    if (fecha_no_erro) fclose(f);
    return 0;
}
void *pcap_fopen_offline_with_tstamp_precision(FILE_ *f, u32 prec, char *err) {
    if (!f) { to_errbuf(err, "null FILE * pointer provided to savefile open routine"); return 0; }
    return abre_arquivo(f, prec, err, 0);
}
void *pcap_fopen_offline(FILE_ *f, char *err) { return pcap_fopen_offline_with_tstamp_precision(f, 0, err); }
void *pcap_open_offline_with_tstamp_precision(const char *fname, u32 prec, char *err) {
    if (!fname) { to_errbuf(err, "A null pointer was supplied as the file name"); return 0; }
    FILE_ *f = fopen(fname, "rb");
    if (!f) {
        if (err) snprintf(err, PCAP_ERRBUF_SIZE, "%s: %s", fname, strerror(erro_atual()));
        return 0;
    }
    return abre_arquivo(f, prec, err, 1);
}
void *pcap_open_offline(const char *fname, char *err) { return pcap_open_offline_with_tstamp_precision(fname, 0, err); }

/* ---------------------------------------------------------------- escrita (pcap_dumper_t é o FILE *) */
static int cabecalho(pcap_t *p, FILE_ *f) {
    u32 h[6] = {p->prec == PCAP_TSTAMP_PRECISION_NANO ? 0xa1b23c4du : 0xa1b2c3d4u, 0x00040002u, 0, 0, (u32)p->snaplen,
                (u32)dlt_to_linktype(p->linktype) | ((u32)p->linktype_ext & 0xFC000000u)};
    return fwrite(h, 1, sizeof h, f) == sizeof h ? 0 : -1;
}
void *pcap_dump_fopen(void *pp, FILE_ *f) {
    pcap_t *p = P(pp);
    if (!p || !f) return 0;
    if (!p->ativo) { seterr(p, "not-yet-activated pcap_t passed to pcap_dump_fopen"); return 0; }
    if (cabecalho(p, f) < 0) { seterr(p, "Can't write to dump file"); return 0; }
    return f;
}
void *pcap_dump_open(void *pp, const char *fname) {
    pcap_t *p = P(pp);
    if (!p || !fname) return 0;
    if (!p->ativo) { seterr(p, "not-yet-activated pcap_t passed to pcap_dump_open"); return 0; }
    FILE_ *f = (fname[0] == '-' && fname[1] == 0) ? 0 : fopen(fname, "wb");
    if (!f) {
        seterr(p, "%s: %s", fname, fname[0] == '-' && !fname[1] ? "stdout não é suportado" : strerror(erro_atual()));
        return 0;
    }
    if (cabecalho(p, f) < 0) { seterr(p, "Can't write to %s", fname); fclose(f); return 0; }
    return f;
}
/* acrescenta a um arquivo que já existe, se o cabeçalho bate (tipo de enlace e precisão); senão cria */
void *pcap_dump_open_append(void *pp, const char *fname) {
    pcap_t *p = P(pp);
    if (!p || !fname) return 0;
    FILE_ *f = fopen(fname, "rb+");
    if (!f) return pcap_dump_open(pp, fname);
    u32 h[6];
    size_t n = fread(h, 1, sizeof h, f);
    if (n == 0) {                                   /* vazio: escreve o cabeçalho */
        if (fseeko(f, 0, 0) != 0 || cabecalho(p, f) < 0) { seterr(p, "Can't write to %s", fname); fclose(f); return 0; }
        return f;
    }
    if (n != sizeof h) { seterr(p, "%s: truncated pcap file header", fname); fclose(f); return 0; }
    u32 magic_ok = p->prec == PCAP_TSTAMP_PRECISION_NANO ? 0xa1b23c4du : 0xa1b2c3d4u;
    if (h[0] != magic_ok) {
        seterr(p, h[0] == 0xa1b2c3d4u || h[0] == 0xa1b23c4du ? "%s: different time stamp precision, cannot append to file"
               : "%s: different byte order or not a pcap file, cannot append to file", fname);
        fclose(f); return 0;
    }
    if ((h[5] & 0x03FFFFFF) != (u32)dlt_to_linktype(p->linktype)) { seterr(p, "%s: different linktype, cannot append to file", fname); fclose(f); return 0; }
    if ((int)h[4] != p->snaplen) { seterr(p, "%s: different snaplen, cannot append to file", fname); fclose(f); return 0; }
    if (fseeko(f, 0, 2) != 0) { seterr(p, "Can't seek to end of %s", fname); fclose(f); return 0; }
    return f;
}
void pcap_dump(u8 *user, const pkthdr_t *hdr, const u8 *data) {
    if (!user || !hdr) return;
    u32 r[4] = {(u32)hdr->tv_sec, (u32)hdr->tv_usec, hdr->caplen, hdr->len};
    fwrite(r, 1, sizeof r, (FILE_ *)user);
    if (data && hdr->caplen) fwrite(data, 1, hdr->caplen, (FILE_ *)user);
}
FILE_ *pcap_dump_file(void *d) { return (FILE_ *)d; }
long pcap_dump_ftell(void *d) { return d ? (long)ftello((FILE_ *)d) : -1; }
i64 pcap_dump_ftell64(void *d) { return d ? (i64)ftello((FILE_ *)d) : -1; }
int pcap_dump_flush(void *d) { return d && fflush((FILE_ *)d) == 0 ? 0 : -1; }
void pcap_dump_close(void *d) { if (d) fclose((FILE_ *)d); }

/* ---------------------------------------------------------------- nomes de DLT, carimbo e erros */
static const struct { int v; const char *name, *desc; } dlts[] = {
    {0, "NULL", "BSD loopback"}, {1, "EN10MB", "Ethernet"}, {6, "IEEE802", "Token ring"}, {7, "ARCNET", "BSD ARCNET"},
    {8, "SLIP", "SLIP"}, {9, "PPP", "PPP"}, {10, "FDDI", "FDDI"}, {11, "ATM_RFC1483", "RFC 1483 LLC-encapsulated ATM"},
    {12, "RAW", "Raw IP"}, {15, "SLIP_BSDOS", "BSD/OS SLIP"}, {16, "PPP_BSDOS", "BSD/OS PPP"}, {18, "PFSYNC", "Packet filter state syncing"},
    {19, "ATM_CLIP", "Linux Classical IP over ATM"}, {50, "PPP_SERIAL", "PPP over serial"}, {51, "PPP_ETHER", "PPPoE"},
    {104, "C_HDLC", "Cisco HDLC"}, {105, "IEEE802_11", "802.11"}, {108, "LOOP", "OpenBSD loopback"}, {109, "ENC", "OpenBSD encapsulated IP"},
    {113, "LINUX_SLL", "Linux cooked v1"}, {117, "PFLOG", "OpenBSD pflog file"}, {119, "PRISM_HEADER", "802.11 plus Prism header"},
    {127, "IEEE802_11_RADIO", "802.11 plus radiotap header"}, {147, "USER0", "USER0"}, {148, "USER1", "USER1"},
    {149, "PKTAP", "Apple DLT_PKTAP"}, {150, "USER3", "USER3"}, {163, "IEEE802_11_RADIO_AVS", "802.11 plus AVS radio information header"},
    {187, "BLUETOOTH_HCI_H4", "Bluetooth HCI UART transport layer"}, {201, "BLUETOOTH_HCI_H4_WITH_PHDR", "Bluetooth HCI UART transport layer plus pseudo-header"},
    {220, "USB_LINUX_MMAPPED", "USB with padded Linux header"}, {228, "IPV4", "Raw IPv4"}, {229, "IPV6", "Raw IPv6"},
    {249, "USBPCAP", "USB with USBPcap header"}, {266, "NETANALYZER_TAP", "netANALYZER"}, {276, "LINUX_SLL2", "Linux cooked v2"},
};
static int ci_eq(const char *a, const char *b) {
    for (; *a && *b; a++, b++) { char x = *a >= 'a' && *a <= 'z' ? *a - 32 : *a, y = *b >= 'a' && *b <= 'z' ? *b - 32 : *b; if (x != y) return 0; }
    return *a == *b;
}
const char *pcap_datalink_val_to_name(int v) { for (unsigned i = 0; i < sizeof dlts / sizeof dlts[0]; i++) if (dlts[i].v == v) return dlts[i].name; return 0; }
const char *pcap_datalink_val_to_description(int v) { for (unsigned i = 0; i < sizeof dlts / sizeof dlts[0]; i++) if (dlts[i].v == v) return dlts[i].desc; return 0; }
const char *pcap_datalink_val_to_description_or_dlt(int v) {
    static char b[32];
    const char *d = pcap_datalink_val_to_description(v);
    if (d) return d;
    snprintf(b, sizeof b, "DLT %d", v);
    return b;
}
int pcap_datalink_name_to_val(const char *n) {
    if (!n) return -1;
    if (n[0] == 'D' && n[1] == 'L' && n[2] == 'T' && n[3] == '_') n += 4;
    for (unsigned i = 0; i < sizeof dlts / sizeof dlts[0]; i++) if (ci_eq(n, dlts[i].name)) return dlts[i].v;
    return -1;
}
static const char *const tst_names[] = {"host", "host_lowprec", "host_hiprec", "adapter", "adapter_unsynced", "host_hiprec_unsynced"};
static const char *const tst_desc[] = {"Host", "Host, low precision", "Host, high precision, synced with the system clock",
                                       "Adapter", "Adapter, not synced with the system clock", "Host, high precision, not synced with the system clock"};
const char *pcap_tstamp_type_val_to_name(int v) { return v >= 0 && v < 6 ? tst_names[v] : 0; }
const char *pcap_tstamp_type_val_to_description(int v) { return v >= 0 && v < 6 ? tst_desc[v] : 0; }
int pcap_tstamp_type_name_to_val(const char *n) { if (n) for (int i = 0; i < 6; i++) if (ci_eq(n, tst_names[i])) return i; return PCAP_ERROR; }
const char *pcap_lib_version(void) { return "libpcap version 1.10.1 (mOS: arquivos e BPF, sem captura ao vivo)"; }
const char *pcap_strerror(int e) { return strerror(e); }
const char *pcap_statustostr(int e) {
    static char b[32];
    switch (e) {
    case PCAP_WARNING: return "Generic warning";
    case PCAP_WARNING_TSTAMP_TYPE_NOTSUP: return "That type of time stamp is not supported by that device";
    case PCAP_WARNING_PROMISC_NOTSUP: return "That device doesn't support promiscuous mode";
    case PCAP_ERROR: return "Generic error";
    case PCAP_ERROR_BREAK: return "Loop terminated by pcap_breakloop";
    case PCAP_ERROR_NOT_ACTIVATED: return "The pcap_t has not been activated";
    case PCAP_ERROR_ACTIVATED: return "The setting can't be changed after the pcap_t is activated";
    case PCAP_ERROR_NO_SUCH_DEVICE: return "No such device exists";
    case PCAP_ERROR_RFMON_NOTSUP: return "That device doesn't support monitor mode";
    case PCAP_ERROR_NOT_RFMON: return "That operation is supported only in monitor mode";
    case PCAP_ERROR_PERM_DENIED: return "You don't have permission to perform this capture on that device";
    case PCAP_ERROR_IFACE_NOT_UP: return "That device is not up";
    case PCAP_ERROR_CANTSET_TSTAMP_TYPE: return "That device doesn't support setting the time stamp type";
    case PCAP_ERROR_PROMISC_PERM_DENIED: return "You don't have permission to capture in promiscuous mode on that device";
    case PCAP_ERROR_TSTAMP_PRECISION_NOTSUP: return "That device doesn't support that time stamp precision";
    }
    snprintf(b, sizeof b, "Unknown error: %d", e);
    return b;
}

/* ---------------------------------------------------------------- fontes "file://" e "rpcap://" (pcap-new.c) */
static void cat(char *d, size_t n, const char *s) { size_t l = strlen(d); if (l < n) cpy(d + l, n - l, s); }
int pcap_createsrcstr(char *source, int type, const char *host, const char *port, const char *name, char *err) {
    if (!source) return -1;
    switch (type) {
    case PCAP_SRC_FILE:
        if (!name || !*name) { to_errbuf(err, "The file name cannot be NULL."); return -1; }
        cpy(source, PCAP_BUF_SIZE, "file://"); cat(source, PCAP_BUF_SIZE, name);
        return 0;
    case PCAP_SRC_IFREMOTE:
        if (!host || !*host) { to_errbuf(err, "The host name cannot be NULL."); return -1; }
        cpy(source, PCAP_BUF_SIZE, "rpcap://");
        if (strchr(host, ':')) { cat(source, PCAP_BUF_SIZE, "["); cat(source, PCAP_BUF_SIZE, host); cat(source, PCAP_BUF_SIZE, "]"); }
        else cat(source, PCAP_BUF_SIZE, host);
        if (port && *port) { cat(source, PCAP_BUF_SIZE, ":"); cat(source, PCAP_BUF_SIZE, port); }
        cat(source, PCAP_BUF_SIZE, "/");
        if (name && *name) cat(source, PCAP_BUF_SIZE, name);
        return 0;
    case PCAP_SRC_IFLOCAL:
        cpy(source, PCAP_BUF_SIZE, "rpcap://");
        if (name && *name) cat(source, PCAP_BUF_SIZE, name);
        return 0;
    }
    to_errbuf(err, "The interface type is not valid.");
    return -1;
}
int pcap_parsesrcstr(const char *source, int *type, char *host, char *port, char *name, char *err) {
    (void)err;
    if (host) *host = 0;
    if (port) *port = 0;
    if (name) *name = 0;
    if (!source) return -1;
    if (!strncmp(source, "file://", 7)) {
        if (type) *type = PCAP_SRC_FILE;
        if (name) cpy(name, PCAP_BUF_SIZE, source + 7);
        return 0;
    }
    if (!strncmp(source, "rpcap://", 8)) {
        const char *s = source + 8, *barra = strchr(s, '/');
        if (!barra) { if (type) *type = PCAP_SRC_IFLOCAL; if (name) cpy(name, PCAP_BUF_SIZE, s); return 0; }
        char hp[PCAP_BUF_SIZE];
        size_t hl = (size_t)(barra - s);
        if (hl >= sizeof hp) hl = sizeof hp - 1;
        memcpy(hp, s, hl); hp[hl] = 0;
        if (!hl) { if (type) *type = PCAP_SRC_IFLOCAL; if (name) cpy(name, PCAP_BUF_SIZE, barra + 1); return 0; }
        char *h = hp, *pt = 0;
        if (h[0] == '[') { char *f = strchr(h, ']'); if (f) { *f = 0; h++; if (f[1] == ':') pt = f + 2; } }
        else { char *c = strchr(h, ':'); if (c) { *c = 0; pt = c + 1; } }
        if (type) *type = PCAP_SRC_IFREMOTE;
        if (host) cpy(host, PCAP_BUF_SIZE, h);
        if (port && pt) cpy(port, PCAP_BUF_SIZE, pt);
        if (name) cpy(name, PCAP_BUF_SIZE, barra + 1);
        return 0;
    }
    if (type) *type = PCAP_SRC_IFLOCAL;
    if (name) cpy(name, PCAP_BUF_SIZE, source);
    return 0;
}
void *pcap_open(const char *source, int snaplen, int flags, int timeout, void *auth, char *err) {
    int type; char name[PCAP_BUF_SIZE];
    (void)flags; (void)auth;
    if (pcap_parsesrcstr(source, &type, 0, 0, name, err) < 0) return 0;
    if (type == PCAP_SRC_FILE) return pcap_open_offline(name, err);
    if (type == PCAP_SRC_IFREMOTE) { to_errbuf(err, "captura remota (rpcap) indisponível no mOS"); return 0; }
    return pcap_open_live(name, snaplen, flags & 1, timeout, err);
}
int pcap_findalldevs_ex(const char *source, void *auth, void **devs, char *err) {
    int type;
    (void)auth;
    if (devs) *devs = 0;
    if (pcap_parsesrcstr(source, &type, 0, 0, 0, err) < 0) return -1;
    if (type == PCAP_SRC_IFLOCAL) return pcap_findalldevs(devs, err);
    to_errbuf(err, type == PCAP_SRC_FILE ? "listar arquivos de captura como interfaces não é suportado no mOS"
                                         : "captura remota (rpcap) indisponível no mOS");
    return -1;
}
int pcap_remoteact_accept(const char *a, const char *p, const char *hl, char *ch, void *auth, char *err) {
    (void)a; (void)p; (void)hl; (void)ch; (void)auth;
    to_errbuf(err, "captura remota (rpcap) indisponível no mOS");
    return -1;
}
int pcap_remoteact_accept_ex(const char *a, const char *p, const char *hl, char *ch, void *auth, int ssl, char *err) {
    (void)ssl;
    return pcap_remoteact_accept(a, p, hl, ch, auth, err);
}
int pcap_remoteact_list(char *hostlist, char sep, int size, char *err) {
    (void)sep; (void)err;
    if (hostlist && size > 0) hostlist[0] = 0;      /* nenhuma conexão ativa */
    return 0;
}
int pcap_remoteact_close(const char *host, char *err) {
    (void)host;
    to_errbuf(err, "The host you want to close the active connection is not known");
    return -1;
}
void pcap_remoteact_cleanup(void) {}

/* ---------------------------------------------------------------- namedb.h */
u32 **pcap_nametoaddr(const char *name) {
    static u32 addrs[16];
    static u32 *lista[17];
    struct hostent_ *h = name ? gethostbyname(name) : 0;
    if (!h || h->h_length != 4 || !h->h_addr_list) return 0;
    int n = 0;
    for (; h->h_addr_list[n] && n < 16; n++) {
        const u8 *a = (const u8 *)h->h_addr_list[n];
        addrs[n] = (u32)a[0] << 24 | (u32)a[1] << 16 | (u32)a[2] << 8 | a[3];   /* ordem do host, como o libpcap */
        lista[n] = &addrs[n];
    }
    lista[n] = 0;
    return lista;
}
struct addrinfo_ *pcap_nametoaddrinfo(const char *name) {
    struct addrinfo_ hints, *res = 0;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = 0;                             /* PF_UNSPEC */
    hints.ai_socktype = 1;                           /* SOCK_STREAM */
    hints.ai_protocol = 6;                           /* IPPROTO_TCP */
    return getaddrinfo(name, 0, &hints, &res) == 0 ? res : 0;
}
u32 pcap_nametonetaddr(const char *name) {
    struct netent_ *n = name ? getnetbyname(name) : 0;
    return n ? n->n_net : 0;
}
static int porta_de(const char *name, const char *proto) {
    struct servent_ *s = getservbyname(name, proto);
    return s ? (int)sw16((u16)s->s_port) : -1;      /* s_port vem em ordem de rede */
}
int pcap_nametoport(const char *name, int *port, int *proto) {
    if (!name) return 0;
    int t = porta_de(name, "tcp"), u = porta_de(name, "udp");
    if (t < 0 && u < 0) return 0;
    if (t >= 0) {
        if (port) *port = t;
        if (proto) *proto = (u < 0) ? 6 : (u == t ? PROTO_UNDEF : 6);
        return 1;
    }
    if (port) *port = u;
    if (proto) *proto = 17;
    return 1;
}
static int numero_ou_nome(const char *s, size_t n, int *port, int *proto) {
    char b[128];
    if (n == 0 || n >= sizeof b) return 0;
    memcpy(b, s, n); b[n] = 0;
    char *fim;
    long v = strtol(b, &fim, 10);
    if (*fim == 0) { if (v < 0 || v > 65535) return 0; *port = (int)v; *proto = PROTO_UNDEF; return 1; }
    return pcap_nametoport(b, port, proto);
}
int pcap_nametoportrange(const char *name, int *p1, int *p2, int *proto) {
    if (!name) return 0;
    const char *h = strchr(name, '-');
    if (!h) return 0;
    int a, b, pa, pb;
    if (!numero_ou_nome(name, (size_t)(h - name), &a, &pa) || !numero_ou_nome(h + 1, strlen(h + 1), &b, &pb)) return 0;
    if (p1) *p1 = a;
    if (p2) *p2 = b;
    if (proto) *proto = pa == pb ? pa : PROTO_UNDEF;
    return 1;
}
int pcap_nametoproto(const char *s) {
    struct protoent_ *p = s ? getprotobyname(s) : 0;
    return p ? p->p_proto : PROTO_UNDEF;
}
int pcap_nametoeproto(const char *s) {
    static const struct { const char *n; int v; } t[] = {
        {"aarp", 0x80f3}, {"arp", 0x0806}, {"atalk", 0x809b}, {"decnet", 0x6003}, {"ip", 0x0800}, {"ip6", 0x86dd},
        {"lat", 0x6004}, {"loopback", 0x9000}, {"mopdl", 0x6001}, {"moprc", 0x6002}, {"rarp", 0x8035}, {"sca", 0x6007},
    };
    if (s) for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(s, t[i].n)) return t[i].v;
    return PROTO_UNDEF;
}
int pcap_nametollc(const char *s) {
    static const struct { const char *n; int v; } t[] = {{"iso", 0xfe}, {"stp", 0x42}, {"ipx", 0xe0}, {"netbeui", 0xf0}};
    if (s) for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(s, t[i].n)) return t[i].v;
    return PROTO_UNDEF;
}
static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
/* "00:11:22:33:44:55" (também com '.' ou '-', e um dígito por byte); o retorno é do malloc */
u8 *pcap_ether_aton(const char *s) {
    u8 *e = malloc(6);
    if (!e || !s) { free(e); return 0; }
    for (int i = 0; i < 6; i++) {
        int a = hexval(*s);
        if (a < 0) { free(e); return 0; }
        s++;
        int b = hexval(*s);
        if (b >= 0) { a = a << 4 | b; s++; }
        e[i] = (u8)a;
        if (i < 5) { if (*s != ':' && *s != '.' && *s != '-') { free(e); return 0; } s++; }
    }
    return e;
}
u8 *pcap_ether_hostton(const char *name) {
    u8 tmp[6];
    if (!name || ether_hostton(name, tmp) != 0) return 0;
    u8 *e = malloc(6);
    if (e) memcpy(e, tmp, 6);
    return e;
}
/* uma linha de /etc/ethers: endereço e nome; '#' começa comentário */
typedef struct { u8 addr[6]; char name[122]; } etherent_t;
etherent_t *pcap_next_etherent(FILE_ *f) {
    static etherent_t e;
    char linha[512];
    while (f && fgets(linha, sizeof linha, f)) {
        char *s = linha;
        while (*s == ' ' || *s == '\t') s++;
        if (*s == '#' || *s == '\n' || !*s) continue;
        char *fim_end = s;
        while (*fim_end && *fim_end != ' ' && *fim_end != '\t' && *fim_end != '\n') fim_end++;
        char sep = *fim_end;
        *fim_end = 0;
        u8 *a = pcap_ether_aton(s);
        if (!a || !sep || sep == '\n') { free(a); continue; }
        memcpy(e.addr, a, 6); free(a);
        s = fim_end + 1;
        while (*s == ' ' || *s == '\t') s++;
        size_t n = strcspn(s, " \t\n#");
        if (!n) continue;
        if (n >= sizeof e.name) n = sizeof e.name - 1;
        memcpy(e.name, s, n); e.name[n] = 0;
        return &e;
    }
    return 0;
}
