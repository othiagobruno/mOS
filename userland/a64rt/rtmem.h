/*
 * mOS — a64rt: memória do próprio runtime (estado do JIT, cache de código, pilhas do host) dentro da arena de mmap
 * do processo, que é a mesma do guest. Contrato e caso em docs/tradutor-arm64.md ("Queda em a64_jit_invalidate").
 *
 * O kernel tem um cursor só (mmap_next, passos de 4 KiB, 4 KiB de guarda depois de cada faixa) para o runtime e o
 * guest. O libSystem arm64 arredonda para a página guest de 16 KiB: munmap/madvise sobem o fim e o
 * mach_vm_deallocate também desce o início (userland/libsystem/a64page.h). Uma faixa do runtime com limites fora
 * de 16 KiB ficava ao alcance desse arredondamento: no VS Code o guest soltou 0x417898210000-0x417898234000 e
 * levou a última página de um jthr do JIT (0x417898201000 + 0x11000), e o a64_jit_invalidate caiu lendo t->cpu.
 *
 * Duas defesas:
 *  1. toda faixa direta do runtime tem início e fim múltiplos de 16 KiB e pelo menos 2 MiB (o kernel alinha
 *     faixas de 2 MiB ou mais à potência de 2): arredondar para 16 KiB uma faixa do guest de fora não entra nela,
 *     e o cursor do kernel volta alinhado a 16 KiB depois de cada uma. Pedidos pequenos (o jthr, ~65 KiB) saem de
 *     blocos de 2 MiB (pool), sem syscall entre o realinhamento do cursor e o mmap do guest.
 *  2. o munmap do guest (também KEEP e DISCARD) é recortado contra as faixas do runtime, e um mmap/mprotect com
 *     endereço fixo que caia nelas é recusado. A trava cobre a syscall: o runtime não aloca no meio do recorte.
 *
 * Sem syscall direta: quem chama passa a função (no a64rt, rt_sys; no teste de host, um modelo do cursor).
 * Teste: tools/a64rt_mem_test.c (tools/a64host-testes.sh).
 */
#pragma once
#include "writes.h"

/* (número, a, b, c) do int 0x80 do mOS; devolve o valor da syscall (-errno) */
typedef long (*a64rt_mem_sys)(long n, long a, long b, long c, void *ctx);

#define A64RT_MEM_GPAGE   16384ull        /* página guest (A64_GUEST_PAGE): limites das faixas do runtime */
#define A64RT_MEM_CHUNK   0x200000ull     /* bloco do pool e tamanho mínimo de uma faixa direta */
#define A64RT_MEM_SMALL   0x40000ull      /* até 256 KiB sai do pool */
#define A64RT_MEM_MAX     8192            /* faixas registradas (pilhas do host: até RT_MAX_THREADS) */

typedef struct {
    a64rt_u64 raw, rawlen;                /* o que o kernel devolveu (de quem é a faixa) */
    a64rt_u64 use;                        /* ponteiro entregue: múltiplo de 16 KiB, [use, use + uselen) também */
    a64rt_u64 uselen;
    a64rt_u64 pool;                       /* 1 = bloco do pool (não sai por a64rt_mem_free) */
} a64rt_mreg;

typedef struct {
    a64rt_mreg r[A64RT_MEM_MAX];
    int n;                                /* entradas em uso no topo (as soltas ficam com rawlen 0) */
    int overflow;                         /* faixas que não couberam na tabela (ficam fora do recorte) */
    a64rt_u64 pool, pool_end;             /* bloco atual do pool (alocação por avanço, nunca solta) */
    volatile int lock;
} a64rt_mem;

/* memória do runtime, zerada sob demanda (SYS_MMAP b = 3; sem o modo, b = 0). Ponteiro múltiplo de 16 KiB
 * nas faixas diretas, de 4 KiB no pool. 0 = sem memória. */
void *a64rt_mem_alloc(a64rt_mem *m, a64rt_u64 len, a64rt_mem_sys sys, void *ctx);
/* solta uma faixa direta pelo ponteiro que a64rt_mem_alloc devolveu (o bloco inteiro). Peça do pool: nada. */
void a64rt_mem_free(a64rt_mem *m, void *p, a64rt_u64 len, a64rt_mem_sys sys, void *ctx);

void a64rt_mem_lock(a64rt_mem *m);
void a64rt_mem_unlock(a64rt_mem *m);
/* com a trava: 1 se [a, a + len) toca alguma faixa do runtime */
int a64rt_mem_hits_locked(const a64rt_mem *m, a64rt_u64 a, a64rt_u64 len);

/* SYS_MUNMAP do guest (how = c: 0, MOS_MUNMAP_KEEP ou MOS_MUNMAP_DISCARD): desmapeia [a, a + len) menos as faixas
 * do runtime, em pedaços, com a trava tomada. *kept (pode ser nulo) = bytes do runtime que ficaram de fora.
 * Endereço fora de 4 KiB ou estouro vão direto ao kernel (que devolve EINVAL sem mexer em nada).
 * Devolve 0 ou o primeiro erro do kernel. */
long a64rt_mem_guest_munmap(a64rt_mem *m, a64rt_u64 a, a64rt_u64 len, long how, a64rt_mem_sys sys, void *ctx,
                            a64rt_u64 *kept);

/* SYS_MMAP do guest com endereço dado (b = 2, 3 com c, 7, 8, 9): faixa que o kernel vai tocar em [*lo, *hi).
 * 0 = o modo escolhe o endereço sozinho (não toca faixa alheia). */
int a64rt_mem_fixed_span(long b, a64rt_u64 a, a64rt_u64 c, a64rt_u64 *lo, a64rt_u64 *hi);

/* filho de fork: só a thread que chamou existe; solta a trava */
void a64rt_mem_fork_child(a64rt_mem *m);
