# Pressão de memória: compressor, swap na RAM, jetsam e limites

Arquivos: [kernel/mm/vmcomp.c](../../../kernel/mm/vmcomp.c) e [kernel/include/vmcomp.h](../../../kernel/include/vmcomp.h)
(codificador e zona), [kernel/mm/swap.c](../../../kernel/mm/swap.c) (slots), a seção `vm_pageout` de
[kernel/proc/process.c](../../../kernel/proc/process.c) (relógio, jetsam, `SYS_VMCTL`),
[kernel/include/vmpolicy.h](../../../kernel/include/vmpolicy.h) (decisões puras, testáveis no host).
Plano e resultados: [../../nucleo-plano.md](../../nucleo-plano.md).

## O que existe e o que não existe

- **Existe:** swap **comprimido na RAM**, como o compressor do macOS. Páginas frias de processos são comprimidas
  e guardadas numa zona do próprio kernel; a falta de página as descomprime de volta.
- **Não existe:** swap em disco. Página que não comprime fica na RAM (item 4 de `nucleo-plano.md`, aberto). O
  README da raiz e `mm-shared.md` ainda dizem "não há swap" ([divergências](README.md#divergências-encontradas)).

## Números de referência

Todos calculados em `swap_init` a partir do total de páginas (`pmm_total_pages`), e logados no boot como
`swap: compressor na RAM, zona até N MiB, pressão abaixo de M páginas livres`.

| Grandeza | Valor |
|---|---|
| Piso (`floor_pages`) | 1/16 da RAM, no mínimo 256 páginas (1 MiB) |
| Alvo do relógio | livre < 1,5 × piso dispara uma rodada |
| Nível de pressão (`vmp_pressure_level`) | 1 normal; 2 aviso (livre < piso); 4 crítico (livre < piso/2) |
| Teto da zona do compressor | 1/4 da RAM |
| Maior página comprimida guardada (`VMC_MAX`) | 1984 bytes; acima disso a página fica na RAM (`rejected`) |
| Slots | até 2^24 (16,7 milhões), alocados em blocos de 4096 |
| Referências por slot | `u16`, satura em `0xFFFF` |
| Jetsam | pressão crítica por 3 s seguidos sem liberar mais de 16 páginas na rodada |

## O caminho de uma página que sai e volta

```mermaid
flowchart TD
    A["pmm_alloc abaixo do piso"] --> K["vm_pageout_kick"]
    K --> T["thread vm_pageout (BSP)"]
    T --> R["pageout_round: relógio segunda chance"]
    R -->|"PTE_A = 1"| C["zera PTE_A, fica"]
    R -->|"PTE_A = 0, anônima, 1 dono"| L["lote de até 64"]
    L --> P["PTEs ausentes + smp_tlb_shootdown"]
    P --> Z["swap_store: vmc_compress"]
    Z -->|"cabe em 1984 B"| S["PTE = SWAP_MARK + slot + RW/JWP/NX"]
    Z -->|"não cabe"| V["PTE volta ao valor antigo"]
    S --> F["#PF do processo"]
    F --> I["swap_in: descomprime numa página nova"]
```

### Quem pode sair

O relógio (`pageout_round`) anda por processo e por endereço, com o cursor `(po_pid, po_va)` guardado entre
rodadas. Uma página só é candidata se for presente, de usuário, **sem** `PTE_SHARED`, `PTE_COW` ou `PTE_NOW`,
com um único dono (`page_refs ≤ 1`) e dentro de uma faixa anônima sob demanda (`lazy_is_anon`, o `SYS_MMAP b = 3`).
Fica de fora, portanto: imagem do executável, `brk`, pilha, memória alocada na hora (`b = 0/2`), arquivos mapeados,
`MAP_SHARED`, memória Mach e da GPU. Com `PTE_A` ligado, a página perde o bit e ganha uma segunda chance.

### Por que o lote tira a PTE antes de comprimir

`pageout_batch` desliga o `P` das PTEs do lote, faz `invlpg` local e `smp_tlb_shootdown`, e **só então** comprime.
Se comprimisse antes, uma thread do mesmo processo noutro núcleo poderia escrever na página depois da cópia, e a
escrita se perderia. O lote roda com interrupções desligadas para a thread do desktop (que herda a trava no fim da
fatia) não ver uma PTE pela metade. A página que não comprime volta para a PTE de antes.

### A PTE de swap

`P = 0`, bit 52 (`SWAP_MARK`) ligado, slot nos bits 12..35 (24 bits), e os bits `RW`, `JWP` (10) e `NX` (63) da
PTE original preservados (`SWAP_KEEP`), para a página voltar com a mesma proteção. A entrada 0 continua sendo
"demand-zero" do `lazy.c` e não se confunde com swap. Página toda zero ocupa só o slot, sem bytes na zona.

### Volta, fork e saída

- `proc_fault_` chama `swap_in` quando a PTE faltante é de swap. Se a memória livre está abaixo de piso/4, a própria
  falta roda `mem_pressure` antes, sem esperar a thread. Um slot corrompido aparece como
  `swap: slot N inválido ou corrompido na volta`.
- O `fork` copia a PTE de swap e soma uma referência no slot. Cada lado que falta recebe uma cópia privada, e o slot
  só é reaproveitado quando a conta chega a zero.
- `munmap` e a saída do processo soltam os slots (`swap_drop`).

`swap.c` tem uma trava de giro própria para slots, zona e o buffer de compressão; `vmcomp.c` não tem trava e confia
nela.

## O compressor (`vmcomp.c`)

Implementação própria, por palavras de 32 bits, na linha dos compressores de memória de Wilson e Kaplan. Um
dicionário de 16 palavras indexado pela parte alta da palavra; cada passo é uma marca de 2 bits:

| Marca | Conteúdo |
|---|---|
| `0+0` | uma palavra zero |
| `0+1+n` | corrida de n+2 zeros |
| `1+idx(4)` | igual a uma entrada do dicionário |
| `2+idx(4)+10 bits` | 22 bits altos iguais aos de uma entrada |
| `3+0+32 bits` | literal |
| `3+1+d(10)+n` | cópia de n+2 palavras que começam d palavras atrás (hash de 1024 posições) |

A zona tem classes de 64 a 1984 bytes (múltiplos de 64). Cada página da zona é de uma classe só, com cabeçalho de
32 bytes e até 63 objetos, e volta ao PMM quando o último objeto sai.

Resultado registrado (teste de host [tools/vmcomp_host.c](../../../tools/vmcomp_host.c), em `nucleo-plano.md`):
página zero 3 B; texto 251 B (6 %); esparsa 24 %; página cheia 13 %; 20 000 páginas mistas com ida e volta iguais;
fluxo cortado ou com sobra recusado; cerca de 400 MiB/s comprimindo no host.

## Jetsam e limite de footprint

Quando o compressor não resolve, o kernel mata um processo, como o jetsam do XNU. `pageout_main` acompanha o nível
de pressão: crítico por 3 s seguidos, e a última rodada não liberou mais de 16 páginas, então `jetsam_one` escolhe
(`vmp_jetsam_pick`, entre até 64 processos) o de **menor prioridade de jetsam** e, no empate, o de **maior
footprint** (residente + comprimido). Nunca escolhe pid ≤ 1 nem prioridade ≥ 180. A serial mostra
`jetsam: memória crítica (N páginas livres): encerrando <nome> (pid P, prioridade X, M MiB)` e o processo sai com
`SIGKILL`.

| Prioridade de jetsam | Valor |
|---|---|
| Padrão (`VMP_JPRIO_DEFAULT`) | 10 (primeiro plano do Darwin) |
| Crítica, nunca sai (`VMP_JPRIO_CRITICAL`) | 180 |
| Faixa aceita por `MOS_VM_SETJPRIO` | 0 a 210 |

O limite de footprint (`MOS_VM_SETLIMIT`, em MiB, como o `memorystatus`/`task_limit`) é conferido na falta de
página: o processo que passa dele é encerrado com `SIGKILL` e a serial mostra
`memorystatus: <nome> (pid P) passou do limite de L MiB (F MiB): encerrado`. Limite 0 = sem limite.

## Limites de recurso (rlimit)

`vmp_rlim_default` define os valores iniciais dos 9 `RLIMIT_*` do Darwin. Todos são infinitos
(`0x7FFFFFFFFFFFFFFF`), menos:

| Limite | cur | max |
|---|---|---|
| `RLIMIT_CORE` | 0 | infinito |
| `RLIMIT_STACK` | 2 MiB (a pilha real) | 65532 KiB (o do macOS) |
| `RLIMIT_NOFILE` | 256 (`PROC_MAX_FDS`) | infinito |
| `RLIMIT_NPROC` | 1064 | 1064 |

`setrlimit` (`MOS_VM_SETRLIM`): `cur > max` dá `EINVAL`; subir o `max` sem root dá `EPERM`; em `NOFILE` e `STACK` o
`cur` é cortado no teto do kernel e o `max` pedido fica, como o XNU faz. `RLIMIT_DATA` é aplicado pelo `SYS_BRK`.
`fork`, `vfork` e `spawn` herdam os rlimits, mas não o limite de footprint nem a prioridade de jetsam.

## `SYS_VMCTL` (120)

| Operação | O que faz |
|---|---|
| `MOS_VM_STATS` | preenche `mos_vmstats_t`: total, livres, residentes, páginas comprimidas, páginas da zona, pageouts, pageins, rejeitadas, mortes de jetsam, nível de pressão (1/2/4) e `memorystatus_level` (% livre) |
| `MOS_VM_GETRLIM` / `MOS_VM_SETRLIM` | rlimit do próprio processo |
| `MOS_VM_SETLIMIT` | limite de footprint em MiB de um pid (0 = o próprio); de outro processo exige root ou mesmo uid |
| `MOS_VM_SETJPRIO` | prioridade de jetsam (0..210) |
| `MOS_VM_FOOTPRINT` | footprint em bytes |

O libSystem usa essas operações para `sysctl(kern.memorystatus_*)`, `setrlimit` e `vm_statistics`.

## Estado de teste

| Item | Evidência |
|---|---|
| Codificador e zona | [tools/vmcomp_host.c](../../../tools/vmcomp_host.c), roda no `tools/build.sh`; números acima |
| Slots, fork com dois donos, munmap solta o slot | `vmcomp_host` (4000 páginas, zona volta a 0); `resto_host` |
| Regras de pressão, rlimit, jetsam, footprint | [tools/vmpolicy_host.c](../../../tools/vmpolicy_host.c), roda no `tools/build.sh` |
| Pressão real na VM | `userland/swapteste.c` (compressor sob pressão, volta igual, fork com páginas trocadas) e `userland/limiteteste.c` (rlimit, footprint, jetsam), chamados pelo `userland/teste.c`. Os PRs que os criaram (#337, #393) registram só `clang -fsyntax-only`; **não há registro de execução na VM** no repositório. As correções do item 3 também estão "pronto, sem VM" |
| Swap em disco | não existe |
