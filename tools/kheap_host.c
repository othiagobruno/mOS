/* Host: alocador físico (PMM) e heap do kernel (kernel/mm/memory.c), com o arquivo do kernel sem mudança.
 *
 * O memory.c usa cli/sti (irq_save) e str (this_cpu): o teste compila para x86_64 e, num Mac arm64, roda pelo
 * Rosetta. O cli e o sti do ring 3 viram SIGSEGV; o tratador pula a instrução de 1 byte. A RAM "física" é uma faixa
 * do mmap do host (o kernel usa o mapa de identidade, então endereço físico = ponteiro).
 *
 *   Z=build/zig-mac/zig; T=$(mktemp -d)
 *   $Z cc -target x86_64-macos -O1 -ffreestanding -fno-builtin -mno-red-zone -I kernel/include -std=gnu11 -w \
 *       -c kernel/mm/memory.c -o $T/memory.o
 *   $Z cc -target x86_64-macos -O1 -ffreestanding -fno-builtin -I kernel/include -std=gnu11 -w -DKH_KERNEL \
 *       -c tools/kheap_host.c -o $T/kglue.o
 *   $Z cc -target x86_64-macos -O1 tools/kheap_host.c $T/memory.o $T/kglue.o -o $T/kheap_host && $T/kheap_host
 *   (num Linux x86_64, -target x86_64-linux-gnu nos três)
 */
#ifdef KH_KERNEL
/* ---------------------------------------------------------------- lado do kernel: g_boot e os símbolos de fora */
#include "kernel.h"
#include "commpage.h"

static boot_info_t boot;
boot_info_t *g_boot = &boot;
volatile u32 g_irqoff[MAX_CPUS];
char __ImageBase;
int kh_logs;

int vprintf(const char *fmt, va_list ap);
void exit(int);
void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    kh_logs++;
}
void panic(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    exit(3);
}
void commpage_fill(void *page) { (void)page; }
u64 swap_floor(void) { return 0; }
void vm_pageout_kick(void) {}
void uvm_page_put(u64 phys) { pmm_free(phys, 1); }

/* RAM de teste: uma região livre em [base, base + pages) */
void kh_boot(u64 base, u64 pages) {
    boot.region_count = 1;
    boot.regions[0].base = base;
    boot.regions[0].pages = pages;
    boot.regions[0].type = MEM_FREE;
}

#else
/* ---------------------------------------------------------------- lado do host: os testes */
#define _GNU_SOURCE
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <unistd.h>

typedef unsigned long long u64;
void kh_boot(u64 base, u64 pages);
extern int kh_logs;
void pmm_init(void);
u64 pmm_alloc(u64 pages);
u64 pmm_alloc_below(u64 pages, u64 limit);
void pmm_free(u64 addr, u64 pages);
u64 pmm_free_pages(void);
void heap_init(void);
void *kmalloc(u64 n);
void *kmalloc_pages(u64 n);
void *kcalloc(u64 n, u64 sz);
void *krealloc(void *p, u64 n);
void kfree(void *p);
_Bool kheap_check(const char *where);
_Bool kheap_live(const void *p);
u64 heap_used(void);

static u64 RAM_BASE;                      /* onde o mmap der; o bitmap cobre de 0 ao topo (topo / 32 KiB bytes) */
#define RAM_PAGES (256ULL << 8)           /* 256 MiB */

static void skip_cli(int s, siginfo_t *si, void *uc_) {
    (void)si;
    ucontext_t *uc = uc_;
#ifdef __APPLE__
    unsigned long long *rip = (unsigned long long *)&uc->uc_mcontext->__ss.__rip;
#else
    unsigned long long *rip = (unsigned long long *)&uc->uc_mcontext.gregs[REG_RIP];
#endif
    unsigned char *ip = (unsigned char *)(uintptr_t)*rip;
    if (ip[0] == 0xFA || ip[0] == 0xFB) { *rip += 1; return; }   /* cli / sti */
    fprintf(stderr, "kheap_host: sinal %d em %p (%02x %02x %02x)\n", s, (void *)ip, ip[0], ip[1], ip[2]);
    _exit(2);
}

static int falhas, verifs;
static void check(int c, const char *m) {
    verifs++;
    if (!c) { printf("FALHA: %s\n", m); falhas++; }
}

static u64 rng = 0x9E3779B97F4A7C15ULL;
static u64 xr(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = skip_cli;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, 0);
    sigaction(SIGILL, &sa, 0);
    sigaction(SIGBUS, &sa, 0);
    /* o bitmap do PMM cobre de 0 ao topo da RAM: a faixa tem de ficar baixa. No macOS o mmap já devolve endereço
     * baixo; no Linux ele dá ~0x7f... (128 TiB de topo, bitmap de 4 GiB, "PMM: sem espaço para o bitmap"). Por isso
     * pede primeiro uma faixa fixa a partir de 1 GiB, sem sobrescrever nada mapeado (MAP_FIXED_NOREPLACE). */
    void *ram = MAP_FAILED;
#ifdef MAP_FIXED_NOREPLACE
    for (u64 dica = 1ULL << 30; ram == MAP_FAILED && dica < (64ULL << 30); dica += 1ULL << 30)
        ram = mmap((void *)(uintptr_t)dica, RAM_PAGES * 4096, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANON | MAP_FIXED_NOREPLACE, -1, 0);
#endif
    if (ram == MAP_FAILED)
        ram = mmap(0, RAM_PAGES * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (ram == MAP_FAILED) { perror("mmap"); return 2; }
    RAM_BASE = (u64)(uintptr_t)ram;

    kh_boot(RAM_BASE, RAM_PAGES);
    pmm_init();
    u64 livres0 = pmm_free_pages();
    check(livres0 > RAM_PAGES - 256 && livres0 < RAM_PAGES, "pmm_init conta a região menos o bitmap");

    /* PMM: alocar, liberar, contíguo, abaixo de um limite */
    u64 a = pmm_alloc(1), b = pmm_alloc(16);
    check(a && b && a != b && !(a & 0xFFF) && !(b & 0xFFF), "pmm_alloc devolve páginas alinhadas e distintas");
    check(b + 16 * 4096 <= RAM_BASE + RAM_PAGES * 4096 && b >= RAM_BASE, "bloco de 16 páginas dentro da RAM");
    check(pmm_free_pages() == livres0 - 17, "contagem de livres depois de alocar");
    pmm_free(b, 16);
    pmm_free(b, 16);                               /* liberar de novo não conta duas vezes */
    check(pmm_free_pages() == livres0 - 1, "pmm_free duplo não infla a contagem");
    u64 lim = RAM_BASE + (64ULL << 20);
    u64 c = pmm_alloc_below(32, lim);
    check(c && c + 32 * 4096 <= lim, "pmm_alloc_below respeita o limite");
    check(!pmm_alloc_below(1, RAM_BASE), "pmm_alloc_below sem RAM abaixo do limite = 0");
    pmm_free(c, 32);
    pmm_free(a, 1);
    check(pmm_free_pages() == livres0, "tudo de volta ao PMM");

    /* pmm_free fora do bitmap: ignorado (antes escrevia depois do fim do bitmap) */
    int logs = kh_logs;
    pmm_free(RAM_BASE + RAM_PAGES * 4096 + (1ULL << 30), 4);
    pmm_free(~0ULL & ~0xFFFULL, 2);
    check(pmm_free_pages() == livres0, "pmm_free fora da RAM não mexe na contagem");
    check(kh_logs == logs + 2, "pmm_free fora da RAM avisa no log");

    heap_init();
    u64 livres_heap = pmm_free_pages();

    /* heap: pequenos, médios, grandes, alinhados à página */
    char *p1 = kmalloc(24), *p2 = kmalloc(3000), *p3 = kmalloc(100000), *p4 = kmalloc(1u << 20);
    char *pg = kmalloc_pages(3 * 4096 + 1);
    check(p1 && p2 && p3 && p4 && pg, "kmalloc pequeno, médio e grande");
    check(!((u64)pg & 0xFFF), "kmalloc_pages alinhado à página");
    memset(p1, 1, 24); memset(p2, 2, 3000); memset(p3, 3, 100000); memset(p4, 4, 1u << 20); memset(pg, 5, 3 * 4096 + 1);
    check(kheap_check("depois de escrever"), "heap íntegro depois das escritas");
    char *p5 = kcalloc(100, 40);
    int zero = 1;
    for (int i = 0; i < 4000; i++) if (p5[i]) zero = 0;
    check(p5 && zero, "kcalloc zera");
    char *q = krealloc(p1, 5000);
    check(q && q[0] == 1 && q[23] == 1, "krealloc copia o conteúdo");
    kfree(q); kfree(p2); kfree(p3); kfree(p4); kfree(pg); kfree(p5);
    check(kheap_check("depois de liberar"), "heap íntegro depois de liberar");

    /* tamanhos que estouram: NULL, nunca um bloco pequeno */
    logs = kh_logs;
    check(kmalloc(~0ULL) == NULL, "kmalloc(~0) = NULL");
    check(kmalloc(~0ULL - 40) == NULL, "kmalloc(~0 - 40) = NULL (n + cabeçalho dava a volta)");
    check(kmalloc((1ULL << 63) + 5) == NULL, "kmalloc(2^63 + 5) = NULL");
    check(kmalloc_pages(~0ULL - 100) == NULL, "kmalloc_pages(~0 - 100) = NULL");
    check(kcalloc(1ULL << 33, 1ULL << 33) == NULL, "kcalloc com produto que estoura = NULL");
    check(kcalloc(~0ULL, 2) == NULL, "kcalloc(~0, 2) = NULL");
    char *r = kmalloc(64);
    memset(r, 7, 64);
    check(krealloc(r, ~0ULL - 8) == NULL && r[0] == 7 && r[63] == 7 && kheap_live(r), "krealloc que estoura = NULL e o bloco fica");
    kfree(r);
    check(krealloc(r, 128) == NULL, "krealloc de bloco já liberado = NULL");
    check(kh_logs >= logs + 8, "cada pedido recusado avisa no log");
    check(kheap_check("depois dos pedidos recusados"), "heap íntegro depois dos pedidos recusados");

    /* carga: 20 000 operações aleatórias, cada bloco com o seu padrão, conferido antes de sair */
    enum { N = 512 };
    char *blk[N] = {0};
    u64 len[N] = {0};
    int ok = 1;
    for (int it = 0; it < 20000 && ok; it++) {
        int i = (int)(xr() % N);
        if (blk[i]) {
            for (u64 k = 0; k < len[i]; k += 97) if (blk[i][k] != (char)(i * 7 + 1)) { ok = 0; break; }
            if (xr() & 1) { kfree(blk[i]); blk[i] = NULL; continue; }
            u64 nl = len[i] + xr() % 9000;
            char *n2 = krealloc(blk[i], nl);
            if (!n2) { ok = 0; break; }
            blk[i] = n2;
            memset(blk[i], (char)(i * 7 + 1), nl);
            len[i] = nl;
            continue;
        }
        u64 sz = xr() % 7 == 0 ? 256 * 1024 + xr() % 400000 : 1 + xr() % 6000;
        blk[i] = xr() % 11 == 0 ? kmalloc_pages(sz) : kmalloc(sz);
        if (!blk[i]) { ok = 0; break; }
        len[i] = sz;
        memset(blk[i], (char)(i * 7 + 1), sz);
    }
    check(ok, "20 000 kmalloc/krealloc/kfree aleatórios sem um padrão estragado");
    check(kheap_check("depois da carga"), "heap íntegro depois da carga");
    for (int i = 0; i < N; i++) kfree(blk[i]);
    check(heap_used() == 0, "heap_used volta a 0");
    check(pmm_free_pages() == livres_heap, "os blocos grandes voltaram ao PMM");

    printf("kheap_host: %d verificações, %d falha(s)\n", verifs, falhas);
    if (falhas) return 1;
    printf("kheap_host: ok\n");
    return 0;
}
#endif
