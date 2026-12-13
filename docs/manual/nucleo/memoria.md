# Memória: alocador físico, paginação, heap e memória dos processos

Arquivos: [kernel/mm/memory.c](../../../kernel/mm/memory.c) (PMM, paginação do kernel, heap),
[kernel/mm/commpage.c](../../../kernel/mm/commpage.c), [kernel/mm/lazy.c](../../../kernel/mm/lazy.c) (faixas sob
demanda e `MAP_SHARED`), a seção "memória" de [kernel/proc/process.c](../../../kernel/proc/process.c) (tabelas de
usuário, COW, `uvm_*`), [kernel/include/proc.h](../../../kernel/include/proc.h) (constantes do espaço de usuário).
O compressor, o swap e os limites de memória estão em [compressor-e-limites.md](compressor-e-limites.md).
Docs anteriores: [../../mm-shared.md](../../mm-shared.md), [../../pagesize-arm64.md](../../pagesize-arm64.md).

## A ideia central: identidade física = virtual no kernel

O kernel não tem um "mapa alto". Em todo espaço de endereçamento, os endereços baixos são a RAM física mapeada 1:1,
em páginas de 2 MiB, sem o bit `U`. Um ponteiro do kernel é um endereço físico. Isso explica decisões que aparecem
pelo código:

- `pmm_alloc` devolve um endereço que o kernel usa direto, sem `phys_to_virt`;
- o kernel lê e escreve páginas de usuário pelo endereço físico que tirou da PTE (`uvm_copy_in`/`uvm_copy_out`),
  sem mapear nada temporariamente;
- cada PML4 de processo **copia as entradas do kernel** e só preenche as suas próprias; trocar de `CR3` não muda a
  visão que o kernel tem da memória;
- as tabelas do kernel ficam abaixo de 4 GiB na prática, e o trampolim dos APs depende disso ([smp.md](smp.md)).

## Mapa de endereços

```mermaid
flowchart LR
    subgraph K["PML4[0..] kernel, sem U"]
      A["0 .. max(4 GiB, topo da RAM)<br/>identidade em 2 MiB<br/>RAM WB, framebuffer WC, resto UC"]
      C["0xFFFFFC000<br/>commpage (U, só leitura, NX)"]
    end
    subgraph U["PML4[128..135] usuário, 4 TiB"]
      B["0x0000_4000_0000_0000 USER_BASE<br/>ELF / Mach-O, brk"]
      S["USER_BASE + 1 GiB<br/>topo da pilha (2 MiB)"]
      J["USER_BASE + 0x44000000<br/>JIT compartilhado, 64 KiB"]
      M["USER_BASE + 4 GiB USER_MMAP_BASE<br/>mmap, cursor mmap_next"]
      E["USER_BASE + 4 TiB USER_END"]
    end
```

| Região | Endereço | Tamanho | Fonte |
|---|---|---|---|
| Identidade do kernel | `0` até `max(4 GiB, topo da RAM)` alinhado a 2 MiB | toda a RAM | `paging_init` |
| Commpage Darwin arm64 | `0xFFFFFC000` (64 GiB − 16 KiB) | 1 página | `paging_init`, `commpage_fill` |
| Base do usuário (`USER_BASE`) | `0x0000400000000000` = PML4[128] | — | `proc.h` |
| Imagem ELF | `[USER_BASE, USER_STACK_TOP − 3 MiB)` | ~1 GiB | [kernel/proc/elf.c](../../../kernel/proc/elf.c) |
| Topo da pilha principal (`USER_STACK_TOP`) | `USER_BASE + 1 GiB` | 2 MiB (`USER_STACK_SIZE`) | `proc.h` |
| Cache compartilhado do JIT (`JIT_SHARE_VA`) | `0x0000400044000000` | 16 páginas (64 KiB), marca `"JITSHARE"` | `jitshare_map` |
| Início do `mmap` (`USER_MMAP_BASE`) | `USER_BASE + 4 GiB` | até `USER_END` | `proc.h` |
| Fim do usuário (`USER_END`) | `USER_BASE + 8 × 512 GiB` | 4 TiB (`USER_PML4_SLOTS = 8`) | `proc.h` |

### Atributos de cache e o PAT

`paging_init` grava o PAT `0x0007010600070106`: PA0 = WB, PA1 = WC, PA2 = UC-, PA3 = UC. A RAM fica WB; as páginas
de 2 MiB que cobrem o framebuffer do GOP usam `PWT` (= PA1, write-combining); o que não é RAM no mapa fica UC
(`PCD|PWT`). `vmm_map_mmio` mapeia BARs em 2 MiB UC (podem estar acima de 4 GiB), e `vmm_map_wc` mapeia VRAM em
WC e a registra com `pmm_mark_device` (até 16 faixas), para que nunca vire RAM livre. Os APs copiam o mesmo PAT.

### NX

Se `CPUID 0x80000001 EDX[20]` existe, `paging_init` liga `EFER.NXE` antes do `smp_init` (os APs copiam). O mapa do
kernel não usa o bit 63: kernel e trampolim continuam executáveis. Páginas de usuário só recebem NX quando o `prot`
pedido não inclui execução. O teste é `userland/mmshared.c` ([../../mm-shared.md](../../mm-shared.md)).

## Alocador físico (PMM)

Um bitmap, 1 bit por página de 4 KiB (1 = ocupada), cobrindo até o topo da RAM utilizável. O próprio bitmap mora na
primeira região livre acima de 1 MiB que o comporte; sem nenhuma, `panic("PMM: sem espaço para o bitmap")`.

- **O primeiro MiB (páginas 0–255) nunca é entregue.** Fica para o trampolim dos APs e para o firmware.
- `pmm_alloc(n)` procura `n` páginas contíguas a partir de um *hint* e, se a memória livre cai abaixo do piso,
  acorda o `vm_pageout` ([compressor-e-limites.md](compressor-e-limites.md)).
- `pmm_alloc_below(pages, limit)` e `dma_alloc32` servem dispositivos com DMA de 32 bits. Não há zona reservada
  abaixo de 4 GiB: o driver deve alocar cedo ([../../nucleo-plano.md](../../nucleo-plano.md)).
- `pmm_reclaim_boot` devolve a memória `MEM_BOOTSVC` do firmware depois de `paging_init`.
- A serial mostra `PMM: N MiB livres de M MiB, topo 0x…` no boot.

## Heap do kernel (`kmalloc`)

Três caminhos, escolhidos pelo tamanho do bloco (cabeçalho `blk_t` de 32 bytes):

| Tamanho | Caminho | Detalhe |
|---|---|---|
| até 4096 B (`SMALL_MAX`) | listas LIFO por classe de 32 B | O(1); no máximo 8 MiB guardados nas classes (`CACHE_MAX`), o excesso volta à lista geral |
| médio | *first-fit* numa lista ordenada por endereço, com fusão de vizinhos | `heap_init` começa com 64 MiB; cada crescimento (`grow`) pede ao PMM no mínimo 16 MiB (`ARENA_BYTES`) |
| ≥ 256 KiB (`BIG_MIN`) | páginas direto do PMM | devolvidas ao PMM no `kfree`: superfícies e arquivos grandes não fragmentam o heap |

Cada bloco tem um número mágico (`FREE`, `USED`, `BIG`, `CACHE`, `PAGES`). Um `kfree` de ponteiro inválido não
corrompe a lista: é recusado e logado com o endereço de quem chamou em forma `base+RVA`, que se traduz em
função com `tools/kernel-map.ps1 -Addr` ([depuracao.md](depuracao.md)). `kheap_check` percorre o heap conferindo
os mágicos; `kheap_live(p)` diz se o bloco ainda está alocado (pega `kfree` duplo antes de acontecer). `kmalloc_pages` devolve memória alinhada a página com o cabeçalho
na página anterior. `dma_alloc` e `dma_alloc32` dão blocos físicos contíguos e zerados.

As pilhas do kernel das threads (32 KiB) não vêm do heap: vêm do PMM com uma **página de guarda** abaixo,
criada por `vmm_guard`, que quebra a página de 2 MiB da identidade numa tabela de 512 páginas de 4 KiB e tira o
`P` de uma delas. Um estouro vira falta de página, e `exc_panic` reconhece a guarda (`sched_kstack_guard_hit`).

## Memória dos processos

### Tabelas e travas

Cada processo tem a própria PML4 (`p->pml4`), criada em `proc_spawn_in` como cópia da PML4 do kernel com os 8 slots
de usuário zerados. As funções `table`/`walk` em `process.c` descem a hierarquia criando tabelas de 4 KiB sob
demanda. Alterações numa faixa de endereços tomam `vm_lock_mask` por faixa (`smp_stripes`: 16 faixas de 2 MiB,
[kernel/include/smp_perf.h](../../../kernel/include/smp_perf.h)), não uma trava do processo inteiro.

### Bits de software na PTE

| Bit | Nome | Significado |
|---|---|---|
| 5 | `PTE_A` (hardware) | *Accessed*: o relógio do `vm_pageout` zera e confere na volta seguinte |
| 9 | `PTE_COW` | página compartilhada por fork, só leitura até a primeira escrita |
| 10 | `PTE_JWP` | página de código traduzido do JIT arm64, protegida contra escrita (`uvm_jit_wprotect`) |
| 11 | `PTE_SHARED` | `MAP_SHARED`: mesma página física em vários processos, sem COW |
| 52 | `SWAP_MARK` (PTE ausente) | a página está no compressor; os bits 12..35 guardam o slot ([compressor-e-limites.md](compressor-e-limites.md)) |
| 53 | `PTE_NOW` | compartilhada cuja proteção máxima não tem escrita: `mprotect` não devolve a escrita e o kernel não escreve nela |
| 63 | `PTE_NX` | não executável (só com `EFER.NXE`) |

No x86 uma página presente é sempre legível: não há só-escrita, só-execução nem `PROT_NONE` na PTE. O `PROT_NONE`
do guest arm64 é feito pelo libSystem desmapeando a página de 16 KiB (`a64_span`); `lazy_protect` com prot 0 não
desmapeia.

### Contagem de donos e cópia na escrita

`pref[]` é um vetor de `u16` com uma entrada por página física: quantos donos **além do primeiro** ela tem (0 =
um dono). `page_ref_inc` e `page_put` são atômicos e saturam em `0xFFFF` (uma página saturada nunca é liberada,
em vez de ser liberada cedo demais). Páginas de dispositivo (`pmm_mark_device`) são ignoradas: munmap, fork e saída
nunca devolvem VRAM ao PMM.

No `fork`, `cow_copy_level` percorre a árvore do pai, marca as páginas graváveis como só leitura com `PTE_COW` e
incrementa `pref`. A primeira escrita dá #PF com erro `& 7 == 7` (presente, escrita, usuário), e `cow_break` copia a
página se ela ainda tem mais de um dono, ou só devolve a escrita se o outro dono já saiu. `cow_split_jwp` trata o
caso de uma página COW que também é código do JIT.

### Faixas sob demanda (`lazy.c`) e os modos de `SYS_MMAP`

O macOS reserva endereços e só entrega RAM no primeiro toque; o JavaScriptCore e o PartitionAlloc pedem gigabytes
assim. `lazy.c` guarda, por pid, faixas que a falta de página (ou `uvm_copy_in/out`) materializa. O argumento `b` do
`SYS_MMAP` escolhe o modo ([syscalls.md](syscalls.md)):

| `b` | Modo | Limite de tamanho | Materialização |
|---|---|---|---|
| 0 | anônima, alocada na hora | 4 GiB | `uvm_map` imediato |
| 1 | só reserva endereços (`PROT_NONE` do Chromium) | 1792 GiB | nenhuma |
| 2 | aloca `[c, c+a)` dentro de uma reserva | — | imediato |
| 3 | anônima sob demanda (`c != 0`: converte parte de uma reserva) | 64 GiB; alinhada à maior potência de 2 até 4 GiB | página zerada na falta |
| 4 | arquivo privado (`MAP_PRIVATE`) | 64 GiB | lê só a página faltante (`vfs_read_at` em vnode paginado) |
| 5 | arquivo `MAP_SHARED` | 64 GiB | página do cache, a mesma para todos; `msync`, `munmap` e a saída do último gravam de volta (`file_store_at`) |
| 6 | anônima `MAP_SHARED` | 64 GiB | página compartilhada por objeto (`shid`) |
| 7 | `mprotect` de `[c, c+len)` | — | tabela de proteção à parte; a falta aplica o prot |
| 8 / 9 | `MAP_FIXED` de arquivo privado / compartilhado | 64 GiB | substitui o que houver na faixa |

O alocador de endereços é um **cursor** (`p->mmap_next`) que só anda para frente, com uma página de guarda de
4 KiB entre regiões. A única volta acontece quando um `munmap` libera o topo: o cursor recua para o início da faixa
liberada (o V8 e o PartitionAlloc reservam e soltam gigabytes em laço; sem isso os 4 TiB se esgotavam). Buracos no
meio não são reaproveitados. Recusas de memória aparecem na serial como `mmap ENOMEM: pid … len … b …`.

`MOS_MUNMAP_DISCARD` (o `madvise(MADV_DONTNEED/FREE)` do libSystem) tira só as páginas privadas de faixas anônimas
sob demanda; a faixa fica e a página volta zerada no próximo toque. `MOS_MUNMAP_SYNC` é o `msync`.

### Copiar de e para o usuário

`uvm_copy_out(p, va, src, len)` e `uvm_copy_in` andam página a página pela tabela do processo, materializando faixas
sob demanda. `uvm_copy_out` recusa (falha como `EFAULT`) uma página sem escrita que seja `PTE_SHARED`, `PTE_NOW` ou
de mais de um dono: o kernel não pode furar a proteção de um mapeamento compartilhado. `copy_str_in` lê strings por
página; `copy_path` resolve caminhos relativos ao `cwd` (até 256 bytes).

### Mapeamentos especiais

| Função | Uso |
|---|---|
| `jitshare_map` | mapeia em todo processo novo as 16 páginas do cache compartilhado do tradutor arm64 em `JIT_SHARE_VA` |
| `uvm_jit_wprotect(op 0/1/2)` | W^X das páginas de código traduzido (`PTE_JWP`), com shootdown |
| `uvm_alias_map` | `MACH_VM_REMAP`: a mesma memória em outro endereço, até 1 GiB |
| `uvm_share_cow` / `uvm_map_cow` | páginas de imagens Mach-O compartilhadas entre processos como COW (cache de imagens) |
| `gpu_user_map` / `gpu_user_map_io` | BOs da GPU e VRAM no processo: WC (`PWT`), `PTE_SHARED`, NX; `PTE_NOW` se só leitura |
| `uvm_map_phys(UVM_PHYS_W, UVM_PHYS_MAYW)` | página física arbitrária (memória Mach, fileports) |

### Commpage

`commpage_fill` ([kernel/mm/commpage.c](../../../kernel/mm/commpage.c)) preenche a página que o libSystem do
Darwin arm64 lê em `0xFFFFFC000`: assinatura `"commpage 64-bit"`, versão `7` (u16 em `0x1E`), número de CPUs `1`
(byte em `0x22`), *shift* de página `14` (16 KiB, byte em `0x25`) e linha de cache `64` (u16 em `0x26`). O número de
CPUs é **fixo em 1**, não o número real de núcleos. O teste é `userland/swaptest.c`, que confere a assinatura.

## Estado de teste

| Recurso | Evidência |
|---|---|
| COW, `MAP_SHARED`, `msync`, munmap parcial, NX | `userland/mmshared.c` na VM: "TODOS OS TESTES OK" na suíte TCG de [../../kernel-auditoria.md](../../kernel-auditoria.md) (antes 6 falhas na main) |
| Arquivo apagado com fd aberto ou mapeado | `userland/orfaoteste.c`, chamado pelo `userland/teste.c`; sem resultado registrado em doc |
| Commpage | `userland/swaptest.c` (confere a assinatura); [tools/resto_host.c](../../../tools/resto_host.c) testa `commpage.c` no host, no `tools/build.sh` |
| `gpu_user_map_io`, `pmm_alloc_below` | só *harness* temporário de host, segundo [../../nucleo-plano.md](../../nucleo-plano.md) |
| Heap, PMM | sem teste unitário dedicado; exercitados em todo boot |
| Hardware real | sem registro no repositório |
