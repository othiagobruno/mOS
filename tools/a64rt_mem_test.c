/*
 * mOS — teste de host da memória do runtime arm64 na arena de mmap do guest (userland/a64rt/rtmem.h).
 *
 * Caso: o VS Code arm64 caiu com SIGSEGV em a64_jit_invalidate+0x2bc depois de um munmap do guest de
 * 0x417898210000-0x417898234000, que levou o fim de um jthr do JIT (docs/tradutor-arm64.md). Aqui o "kernel" é um
 * modelo do cursor do SYS_MMAP/SYS_MUNMAP (kernel/proc/process.c: páginas de 4 KiB, 4 KiB de guarda depois de cada
 * faixa, alinhamento à potência de 2 a partir de 2 MiB, recuo do cursor no munmap do topo) sobre uma reserva real do
 * host. O guest usa as funções do libSystem arm64 (userland/libsystem/a64page.h); o JIT de verdade
 * (userland/a64, todos os .c) pega a memória dele pelo a64_host_jit_alloc, que é o rtmem como no a64rt.
 *
 *   tools/a64host-testes.sh compila e roda (macOS: clang -arch x86_64; Linux: zig cc).
 *   A64RT_MEM_ANTIGO=1 ./a64rt_mem_test   faz o mesmo com a alocação antiga (mmap direto em 4 KiB, sem recorte):
 *                                           tem de cair no a64_jit_invalidate (saída 3).
 */
#define _GNU_SOURCE
#include "../userland/libsystem/a64page.h"
#include "../userland/a64/a64.h"
#include "../userland/a64rt/rtmem.h"
#include "../userland/a64/jit.h"
#include <stddef.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

typedef unsigned long long u64;     /* = a64rt_u64: no Linux o uint64_t é unsigned long e os ponteiros não batem */

static int falhas, antigo;
#define CHECK(nome, cond) do { \
    if (cond) printf("ok   %s\n", nome); \
    else { printf("FALHA %s (linha %d)\n", nome, __LINE__); falhas++; } \
} while (0)

/* ---- modelo do kernel sobre uma reserva do host ---- */
#define KSPAN (2048ull << 20)                /* cabe o cache do JIT (256 MiB de código, 128 de dados) */
static u64 kbase, knext;
static uint8_t *kpage;                       /* 1 = página de 4 KiB mapeada */
static int kidx(u64 a) { return a >= kbase && a < kbase + KSPAN ? (int)((a - kbase) >> 12) : -1; }
static int kmapped(u64 a, u64 n, int want) {
    for (u64 p = a & ~0xFFFull; p < a + n; p += 4096) {
        int i = kidx(p);
        if (i < 0 || kpage[i] != want) return 0;
    }
    return 1;
}
static void kmap(u64 at, u64 len, int keep) {
    if (keep) mprotect((void *)at, len, PROT_READ | PROT_WRITE | PROT_EXEC);
    else mmap((void *)at, len, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0);
    for (u64 p = at; p < at + len; p += 4096) kpage[kidx(p)] = 1;
}
static void kunmap(u64 at, u64 len) {
    mmap((void *)at, len, PROT_NONE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0);   /* acesso depois cai */
    for (u64 p = at; p < at + len; p += 4096) kpage[kidx(p)] = 0;
}
static long ksys(long n, long a, long b, long c, long d, void *ctx) {
    (void)d; (void)ctx;
    if (n == SYS_MMAP) {
        u64 len = ((u64)a + 0xFFF) & ~0xFFFull;
        if (b == 3 && c) {
            u64 at = (u64)c & ~0xFFFull, end = ((u64)c + (u64)a + 0xFFF) & ~0xFFFull;
            if (!a || at < kbase || end > knext || end < at) return -MOS_EINVAL;
            kmap(at, end - at, 1);
            return 0;
        }
        if (b != 0 && b != 1 && b != 3) return -MOS_EINVAL;
        u64 al = 4096;
        if (b == 3 && len >= (2ull << 20)) al = 1ull << (63 - __builtin_clzll(len));
        u64 at = (knext + al - 1) & ~(al - 1);
        if (!len || at + len > kbase + KSPAN) return -MOS_ENOMEM;
        if (b != 1) kmap(at, len, 0);
        knext = at + len + 4096;
        return (long)at;
    }
    if (n == SYS_MUNMAP) {
        u64 at = (u64)a, len = ((u64)b + 0xFFF) & ~0xFFFull, end = at + len;
        if (at < kbase || (at & 0xFFF) || end > kbase + KSPAN) return -MOS_EINVAL;
        if ((u64)c == MOS_MUNMAP_DISCARD) { for (u64 p = at; p < end; p += 4096) if (kpage[kidx(p)]) kmap(p, 4096, 0); return 0; }
        if (len) kunmap(at, len);
        if (b && at < knext && end + 4096 >= knext && (u64)c != MOS_MUNMAP_KEEP) knext = at;
        return 0;
    }
    return -MOS_EINVAL;
}
static long ksys4(long n, long a, long b, long c, void *ctx) { return ksys(n, a, b, c, 0, ctx); }

/* ---- o runtime: rt_alloc do a64rt (rtmem), ou o antigo (mmap b = 3 direto, em 4 KiB) ---- */
static a64rt_mem g_mem;
static void *rt_alloc(u64 len) {
    if (antigo) { long r = ksys(SYS_MMAP, (long)((len + 0xFFF) & ~0xFFFull), 3, 0, 0, 0); return r < 0 ? 0 : (void *)r; }
    return a64rt_mem_alloc(&g_mem, len, ksys4, 0);
}
/* munmap do guest como o a64rt faz (guest_sys em rt.c) */
static long guest_munmap(u64 a, u64 len, long how, u64 *kept) {
    if (antigo) { if (kept) *kept = 0; return ksys(SYS_MUNMAP, (long)a, (long)len, how, 0, 0); }
    return a64rt_mem_guest_munmap(&g_mem, a, len, how, ksys4, 0, kept);
}
/* mach_vm_deallocate do libSystem arm64 (mach.c): início desce e fim sobe até 16 KiB */
static long guest_dealloc(u64 addr, u64 size, u64 *kept) {
    unsigned long long b, e;
    a64_dealloc_span(addr, size, &b, &e);
    return guest_munmap(b, e - b, 0, kept);
}

/* ---- hospedeiro do JIT ---- */
void *a64_host_jit_alloc(a64_u64 len) { return rt_alloc(len); }
int a64_host_jit_wprotect(a64_u64 page, int protect) { (void)page; (void)protect; return 0; }
void a64_host_icache_inval(a64_cpu *c, a64_u64 addr, a64_u64 len) { (void)c; a64_invalidate(addr, len); }
void a64_host_yield(a64_cpu *c) { (void)c; }
a64_u64 a64_host_cntvct(void) { return 0; }

static volatile u64 g_dentro_inval;
static void no_segv(int sig, siginfo_t *si, void *uc) {
    (void)uc;
    char msg[160];
    int n = snprintf(msg, sizeof msg, "%s: sinal %d em %p%s\n", antigo ? "modo antigo" : "FALHA", sig, si->si_addr,
                     g_dentro_inval ? " dentro do a64_invalidate (o jthr foi desmapeado)" : "");
    write(1, msg, (size_t)n);
    _exit(antigo && g_dentro_inval ? 3 : 1);
}

static uint32_t *g_codigo;
static int rodar(a64_cpu *c) {
    c->pc = (a64_u64)(uintptr_t)g_codigo;
    int r = a64_run(c, A64_ENGINE_JIT);
    return r == A64_EXIT_BRK && c->x[0] == 3;
}
static void invalidar(u64 a, u64 len) { g_dentro_inval = 1; a64_invalidate(a, len); g_dentro_inval = 0; }

/* 1: cada faixa do runtime tem limites de 16 KiB e o cursor volta alinhado */
static void teste_alinhamento(void) {
    static const u64 tam[] = { 1, 0x10140, 0x3FFFF, 0x40000, 0x40001, 0x11F000, 2 * 0x100000, 8ull << 20 };
    int ok_ptr = 1, ok_reg = 1, ok_cur = 1;
    for (unsigned i = 0; i < sizeof tam / sizeof tam[0]; i++) {
        u64 p = (u64)rt_alloc(tam[i]);
        if (!p || (tam[i] > A64RT_MEM_SMALL && (p & (A64RT_MEM_GPAGE - 1)))) ok_ptr = 0;
        if (knext & (A64RT_MEM_GPAGE - 1)) ok_cur = 0;
        memset((void *)p, 0x5A, (size_t)tam[i]);
    }
    for (int i = 0; i < g_mem.n; i++) {
        const a64rt_mreg *r = &g_mem.r[i];
        if (r->rawlen && (((r->use | r->uselen) & (A64RT_MEM_GPAGE - 1)) || r->use < r->raw || r->use + r->uselen > r->raw + r->rawlen))
            ok_reg = 0;
    }
    CHECK("faixas diretas com ponteiro em 16 KiB", ok_ptr);
    CHECK("cada faixa registrada tem [use, use+uselen) em 16 KiB, dentro do que o kernel deu", ok_reg);
    CHECK("depois de cada alocação do runtime o cursor do kernel fica em 16 KiB", ok_cur);
    long pool_regs = 0;
    for (int i = 0; i < g_mem.n; i++) pool_regs += g_mem.r[i].rawlen && g_mem.r[i].pool;
    CHECK("os pedidos pequenos saem de um bloco do pool só", pool_regs == 1);
}

/* 2: a sequência do caso, com o JIT de verdade. O guest realinha o cursor (a64_map_fresh), uma thread nova do JIT
 * pega o jthr entre o realinhamento e o mmap do guest, o guest solta a faixa com mach_vm_deallocate e o runtime
 * invalida as traduções dela, como depois do munmap no a64rt. */
static void teste_caso(void) {
    a64_cpu *c0 = calloc(1, sizeof *c0), *c1 = calloc(1, sizeof *c1);
    CHECK("primeira thread roda no JIT", rodar(c0));
    long al = a64_align_cursor(ksys, 0);
    CHECK("guest: cursor realinhado", al == 0);
    CHECK("segunda thread roda no JIT (jthr novo)", rodar(c1));
    u64 jt = (u64)(uintptr_t)c1->jit;
    long at = ksys(SYS_MMAP, 0x20000, 3, 0, 0, 0);
    CHECK("guest: mmap de 128 KiB", at > 0);
    a64_reclaim_slop(ksys, 0, (u64)at, 0x20000);
    printf("     jthr 0x%llx, faixa do guest 0x%llx%s\n", (unsigned long long)jt, (unsigned long long)at,
           ((u64)at & (A64RT_MEM_GPAGE - 1)) ? " (fora de 16 KiB)" : "");
    memset((void *)at, 1, 0x20000);
    u64 kept = 0;
    CHECK("guest: mach_vm_deallocate da faixa", guest_dealloc((u64)at, 0x20000, &kept) == 0);
    CHECK("o arredondamento do guest não alcançou o runtime", kept == 0);
    CHECK("a faixa do guest saiu", kmapped((u64)at, 0x20000, 0));
    invalidar(((u64)at) & ~(A64RT_MEM_GPAGE - 1), 0x24000);
    CHECK("a64_invalidate depois do munmap não cai", 1);
    CHECK("o jthr continua inteiro", kmapped(jt, sizeof(jthr), 1) && ((jthr *)(uintptr_t)jt)->cpu == c1);
    memset(c0, 0, sizeof *c0); memset(c1, 0, sizeof *c1);
    CHECK("as duas threads rodam de novo depois", rodar(c0) && rodar(c1));
    a64_jit_thread_exit(c0); a64_jit_thread_exit(c1);   /* a thread saiu: o JIT não olha mais o a64_cpu */
    free(c0); free(c1);
}

/* 3: guest que desmapeia além do que é dele (por cima de um jthr e do pool): o recorte guarda o runtime, solta o resto
 * e o recuo do cursor do kernel não desce para dentro do runtime */
static void teste_recorte(void) {
    a64_cpu *c = calloc(1, sizeof *c);
    CHECK("thread nova no JIT", rodar(c));
    u64 jt = (u64)(uintptr_t)c->jit;
    const a64rt_mreg *pool = 0;
    for (int i = 0; i < g_mem.n; i++)
        if (g_mem.r[i].rawlen && jt >= g_mem.r[i].raw && jt < g_mem.r[i].raw + g_mem.r[i].rawlen) pool = &g_mem.r[i];
    CHECK("o jthr está numa faixa registrada", pool != 0);
    if (!pool) return;
    u64 plo = pool->raw, phi = pool->raw + pool->rawlen;
    /* uma faixa do guest logo depois do bloco e outra no topo */
    u64 g1 = 0, g2 = 0;
    a64_map_fresh(ksys, 0, 0x8000, 3, &g1);
    a64_map_fresh(ksys, 0, 0x8000, 3, &g2);
    memset((void *)g1, 7, 0x8000);
    u64 kept = 0, from = plo - 0x4000, to = g2 + 0x8000;
    long r = guest_munmap(from, to - from, 0, &kept);
    CHECK("munmap por cima do runtime devolve sucesso", r == 0);
    CHECK("os bytes do runtime ficaram de fora", kept == pool->rawlen || kept >= phi - plo);
    CHECK("o bloco do runtime continua mapeado", kmapped(plo, phi - plo, 1));
    CHECK("as faixas do guest saíram", kmapped(g1, 0x8000, 0) && kmapped(g2, 0x8000, 0));
    CHECK("o cursor recuou no máximo até o fim do runtime", knext >= phi);
    invalidar(from, to - from);
    invalidar(0, ~0ull);
    memset(c, 0, sizeof *c);
    CHECK("depois de invalidar tudo a thread roda de novo", rodar(c));
    /* KEEP (MAP_FIXED) e DISCARD (madvise) também são recortados */
    memset((void *)plo, 0xA5, 64);
    r = guest_munmap(plo, 0x4000, MOS_MUNMAP_DISCARD, &kept);
    CHECK("madvise do guest em cima do runtime não zera nada", r == 0 && kept == 0x4000 && *(volatile uint8_t *)plo == 0xA5);
    r = guest_munmap(plo, 0x4000, MOS_MUNMAP_KEEP, &kept);
    CHECK("MAP_FIXED do guest em cima do runtime não solta nada", r == 0 && kept == 0x4000 && kmapped(plo, 0x4000, 1));
    /* mmap/mprotect com endereço dado */
    a64rt_u64 lo, hi;
    a64rt_mem_lock(&g_mem);
    int fx = a64rt_mem_fixed_span(3, 0x4000, plo, &lo, &hi) && a64rt_mem_hits_locked(&g_mem, lo, hi - lo);
    int pr = a64rt_mem_fixed_span(7, 0x1000, phi - 0x1000, &lo, &hi) && a64rt_mem_hits_locked(&g_mem, lo, hi - lo);
    int fl = a64rt_mem_fixed_span(8, 0x4000, phi, &lo, &hi) && a64rt_mem_hits_locked(&g_mem, lo, hi - lo);
    int nf = a64rt_mem_fixed_span(3, 0x4000, 0, &lo, &hi);
    a64rt_mem_unlock(&g_mem);
    CHECK("mmap fixo e mprotect sobre o runtime são reconhecidos", fx && pr);
    CHECK("faixa fixa logo depois do runtime passa; mmap sem endereço não é fixo", !fl && !nf);
    a64_jit_thread_exit(c);
    free(c);
}

/* 4: a pilha do host (2 MiB) sai inteira e sai da tabela */
static void teste_soltar(void) {
    u64 p = (u64)rt_alloc(2 * 0x100000);
    int n0 = 0, n1 = 0;
    for (int i = 0; i < g_mem.n; i++) n0 += g_mem.r[i].rawlen != 0;
    CHECK("pilha do host alinhada a 1 MiB", p && !(p & 0xFFFFF));
    a64rt_mem_free(&g_mem, (void *)p, 2 * 0x100000, ksys4, 0);
    for (int i = 0; i < g_mem.n; i++) n1 += g_mem.r[i].rawlen != 0;
    CHECK("rt_free solta a faixa e a tira da tabela", n1 == n0 - 1 && kmapped(p, 2 * 0x100000, 0));
    u64 q = (u64)rt_alloc(0x1000);
    a64rt_mem_free(&g_mem, (void *)q, 0x1000, ksys4, 0);
    CHECK("peça do pool não sai por rt_free", kmapped(q, 0x1000, 1));
}

int main(void) {
    antigo = getenv("A64RT_MEM_ANTIGO") && *getenv("A64RT_MEM_ANTIGO") == '1';
    void *res = mmap(0, KSPAN * 2, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (res == MAP_FAILED) { perror("mmap"); return 2; }
    kbase = ((u64)res + KSPAN - 1) & ~(KSPAN - 1);      /* alinhado como USER_MMAP_BASE (cabe 8 MiB alinhado) */
    knext = kbase + 0x3000;                             /* cursor fora de 16 KiB, como no meio de um processo */
    kpage = calloc(KSPAN >> 12, 1);
    g_codigo = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
    g_codigo[0] = 0x52800060u;                          /* movz w0, #3 */
    g_codigo[1] = 0xD4200000u;                          /* brk #0 */
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = no_segv;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, 0);
    sigaction(SIGBUS, &sa, 0);
    if (antigo) {
        teste_caso();
        printf("modo antigo: não caiu\n");
        return 4;
    }
    teste_alinhamento();
    teste_caso();
    teste_recorte();
    teste_soltar();
    printf("a64rt_mem_test: %s\n", falhas ? "FALHOU" : "ok");
    return falhas ? 1 : 0;
}
