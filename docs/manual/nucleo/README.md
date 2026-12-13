# Núcleo do kernel

Esta parte do manual cobre o que fica entre o firmware e os subsistemas: boot UEFI, arquitetura x86-64
(segmentos, interrupções, FPU, relógios), vários núcleos, memória (física, virtual, compressor), processos, threads e
escalonador, syscalls (BSD do mOS, Mach e a interface Darwin), sinais, pseudoterminais, pânico e depuração. VFS,
discos, rede, GPU, a camada de compatibilidade Mach-O e o desktop são de outras partes.

O núcleo tem cerca de 12 500 linhas de C e assembly em `kernel/boot`, `kernel/arch`, `kernel/mm` e `kernel/proc`,
mais os cabeçalhos de `kernel/include`. Quase metade está em um arquivo só,
[kernel/proc/process.c](../../../kernel/proc/process.c) (4773 linhas).

## Por onde começar

Para entender o sistema por dentro, leia nesta ordem:

1. [boot.md](boot.md): do `BOOTX64.EFI` ao laço do desktop, e por que a ordem do `kmain` é essa.
2. [arquitetura-x86.md](arquitetura-x86.md): GDT, IDT, o caminho de uma interrupção. Aqui está o mecanismo que
   faz o resto funcionar: **toda troca de contexto é a volta de uma interrupção que devolve outro frame**.
3. [memoria.md](memoria.md): identidade física = virtual no kernel, mapa de endereços, COW, `mmap` sob demanda.
4. [processos-e-escalonador.md](processos-e-escalonador.md): processos, threads, fork/vfork/exec, prioridades, futex.
5. [smp.md](smp.md): APs, a trava grande, IPIs, TLB, `par_for`.
6. [syscalls.md](syscalls.md): ABI `int 0x80`, despacho, tabela por grupo.
7. [ipc-mach-sinais-e-terminais.md](ipc-mach-sinais-e-terminais.md): portas Mach, exceções Mach, sinais, pty.
8. [compressor-e-limites.md](compressor-e-limites.md): pressão de memória, compressor, jetsam, rlimits.
9. [depuracao.md](depuracao.md): serial, pânico, `boot.log`, xtrace, tracepoints, onde cada teste roda.

## Três decisões que explicam o resto

- **Um binário só, sem bootloader.** O kernel é um PE/UEFI compilado com `zig cc -target x86_64-uefi-msvc`. O
  código usa a ABI do Windows x64, e o kernel herda o mapa de identidade do firmware: um ponteiro do kernel é um
  endereço físico, e as PML4 dos processos copiam a parte do kernel.
- **O desktop é a thread 0 do BSP, no ring 0, e tem prioridade absoluta ali.** Processos de usuário rodam nos APs
  e, no BSP, só quando o desktop fica ocioso num `hlt`.
- **Uma trava grande serializa quase todo o kernel.** É o que permite ao código de antes do SMP continuar correto.
  Só o escalonador, algumas syscalls de leitura e o futex nos APs andam sem ela.

## Mapa dos arquivos

| Arquivo | Linhas | Conteúdo | Tópico |
|---|---|---|---|
| [kernel/boot/efi_main.c](../../../kernel/boot/efi_main.c) | 251 | `EfiMain`: vídeo GOP, ACPI, cópia de `\mOS\` para a RAM, `ExitBootServices` | [boot.md](boot.md) |
| [kernel/main.c](../../../kernel/main.c) | 55 | `kmain`: ordem de inicialização | [boot.md](boot.md) |
| [kernel/arch/cpu.c](../../../kernel/arch/cpu.c) | 328 | GDT, TSS por núcleo, IDT, `isr_dispatch`, PIC, PIT, `exc_panic`, `fpu_init` | [arquitetura-x86.md](arquitetura-x86.md) |
| [kernel/arch/x86.S](../../../kernel/arch/x86.S) | 159 | `boot_switch_stack`, entradas de interrupção, `isr_common` (XSAVE, troca de frame) | [arquitetura-x86.md](arquitetura-x86.md) |
| [kernel/arch/kjmp.S](../../../kernel/arch/kjmp.S) | 62 | `kjmp_set`/`kjmp_go` (setjmp do kernel, para o `appguard`) | [arquitetura-x86.md](arquitetura-x86.md) |
| [kernel/arch/smp.c](../../../kernel/arch/smp.c) | 439 | MADT, LAPIC, HPET, partida dos APs, `par_for`, S3 | [smp.md](smp.md) |
| [kernel/arch/smp_tramp.S](../../../kernel/arch/smp_tramp.S) | 64 | trampolim modo real → longo dos APs | [smp.md](smp.md) |
| `kernel/arch/assets.S`, `certs.S` | — | só dados embutidos (fontes, CAs); não são núcleo | — |
| [kernel/mm/memory.c](../../../kernel/mm/memory.c) | 590 | PMM (bitmap), `paging_init`, `vmm_guard`, heap (`kmalloc`) | [memoria.md](memoria.md) |
| [kernel/mm/lazy.c](../../../kernel/mm/lazy.c) | 588 | faixas sob demanda, `mmap` de arquivo, `MAP_SHARED`, `mprotect` | [memoria.md](memoria.md) |
| [kernel/mm/commpage.c](../../../kernel/mm/commpage.c) | 18 | commpage do Darwin arm64 | [memoria.md](memoria.md) |
| [kernel/mm/vmcomp.c](../../../kernel/mm/vmcomp.c) | 236 | compressor de páginas e zona | [compressor-e-limites.md](compressor-e-limites.md) |
| [kernel/mm/swap.c](../../../kernel/mm/swap.c) | 165 | slots do swap comprimido na RAM | [compressor-e-limites.md](compressor-e-limites.md) |
| [kernel/proc/process.c](../../../kernel/proc/process.c) | 4773 | memória de usuário, COW, `vm_pageout`, jetsam, ciclo de vida, falta de página, sinais, pipes, fds, exec, futex, despacho de syscalls | quase todos |
| [kernel/proc/sched.c](../../../kernel/proc/sched.c) | 1004 | threads, filas, prioridades, trava grande, `sched_lk`, PCID, shootdown | [processos-e-escalonador.md](processos-e-escalonador.md), [smp.md](smp.md) |
| [kernel/proc/futexq.c](../../../kernel/proc/futexq.c) | 98 | hash de filas de futex | [processos-e-escalonador.md](processos-e-escalonador.md) |
| [kernel/proc/elf.c](../../../kernel/proc/elf.c) | 48 | carregador ELF64 estático | [processos-e-escalonador.md](processos-e-escalonador.md) |
| [kernel/proc/cred.c](../../../kernel/proc/cred.c), [fdshare.c](../../../kernel/proc/fdshare.c), [fileport.c](../../../kernel/proc/fileport.c) | 47, 16, 17 | credenciais e modos, tabela de fds do vfork, fileports | [processos-e-escalonador.md](processos-e-escalonador.md) |
| [kernel/proc/machipc.c](../../../kernel/proc/machipc.c) | 2145 | portas Mach, bootstrap, exceções Mach, operações em outra task | [ipc-mach-sinais-e-terminais.md](ipc-mach-sinais-e-terminais.md) |
| [kernel/proc/pty.c](../../../kernel/proc/pty.c) | 854 | pseudoterminais, sessões, grupos | [ipc-mach-sinais-e-terminais.md](ipc-mach-sinais-e-terminais.md) |
| [kernel/proc/darwin.c](../../../kernel/proc/darwin.c) | 259 | `SYS_DARWIN` (sysctl, proc_info) | [syscalls.md](syscalls.md) |
| [kernel/proc/xtrace.c](../../../kernel/proc/xtrace.c), [tracepoint.c](../../../kernel/proc/tracepoint.c) | 59, 168 | rastreio de syscalls, pontos de parada | [depuracao.md](depuracao.md) |
| [kernel/include/kernel.h](../../../kernel/include/kernel.h) | — | `boot_info_t`, `this_cpu`, `irq_save`, spinlocks, `par_for`, `MAX_CPUS` | vários |
| [kernel/include/proc.h](../../../kernel/include/proc.h) | — | `process_t`, `thread_t`, mapa de usuário, `FPU_AREA`, `SCHED_SLICE_MS` | vários |
| [kernel/include/syscall.h](../../../kernel/include/syscall.h) | 980 | números de syscall e estruturas (compartilhado com o userland) | [syscalls.md](syscalls.md) |
| [kernel/include/smp_perf.h](../../../kernel/include/smp_perf.h), [vmpolicy.h](../../../kernel/include/vmpolicy.h), [vmcomp.h](../../../kernel/include/vmcomp.h) | — | regras puras (QoS, pressão, jetsam, PTE de swap), testadas no host | vários |
| [kernel/dev/serial.c](../../../kernel/dev/serial.c), [kernel/lib/printf.c](../../../kernel/lib/printf.c), [kernel/fs/bootlog.c](../../../kernel/fs/bootlog.c), [kernel/ui/appguard.c](../../../kernel/ui/appguard.c) | — | log, pânico, `boot.log`, contenção de apps do sistema | [depuracao.md](depuracao.md) |

## Fatos de referência

| Item | Valor | Fonte |
|---|---|---|
| Núcleos | até 64 (`MAX_CPUS`) | `kernel.h` |
| Região de usuário | 4 TiB, PML4[128..135], de `0x0000400000000000` | `proc.h` |
| Pilha do kernel por thread | 32 KiB do PMM, página de guarda e canário | `sched.c` |
| Pilha de usuário principal | 2 MiB, topo em `USER_BASE + 1 GiB` | `proc.h` |
| Descritores por processo | 256 | `PROC_MAX_FDS` |
| Tique | PIT 1000 Hz no BSP; LAPIC 1 ms nos APs | `cpu.c`, `smp.c` |
| Prioridades | Mach 0..127, 32 baldes por núcleo, fatias 8/6/4/2/1 ms por QoS | `sched.c`, `smp_perf.h` |
| Futex | hash de 512 baldes, chave virtual e física | `futexq.c` |
| Compressor | zona até 1/4 da RAM; piso 1/16; página > 1984 B comprimida fica na RAM | `swap.c`, `vmcomp.h` |
| Jetsam | 3 s em pressão crítica (livre < piso/2) | `process.c` |
| Arquivos carregados no boot | até 64 entradas de `\mOS\`, cada uma < 512 MiB | `efi_main.c`, `kernel.h` |
| Mensagem Mach | até 16 MiB, OOL até 256 MiB, 64 descritores; 256 serviços no bootstrap | `machipc.c` |
| Pseudoterminais | 64 pares | `syscall.h` |
| Syscall | `int 0x80`, 5 argumentos; maior número 120 | `syscall.h` |

## Divergências encontradas

Onde um doc antigo (ou um comentário) contradiz o código, este manual segue o código. Os pontos abaixo foram
conferidos em 2026-12-13.

**Docs antigos**

1. [README.md da raiz](../../../README.md), seção Limitações: "Não há swap". O código tem swap **comprimido na RAM**
   ([kernel/mm/swap.c](../../../kernel/mm/swap.c), [kernel/mm/vmcomp.c](../../../kernel/mm/vmcomp.c), `vm_pageout` em
   `process.c`, `swap_init` no `kmain`). O que não existe é swap em disco.
2. [../../mm-shared.md](../../mm-shared.md), "Paginação para disco": a seção descreve como trabalho futuro o alocador
   de slots, a escolha de vítima por relógio, a PTE ausente que não se confunde com demand-zero e a contagem de
   donos no slot. Tudo isso existe para o compressor na RAM; só o dispositivo em disco continua ausente.
3. [../../smp.md](../../smp.md) diz "cinco filas por núcleo" (uma por QoS). O código tem 32 baldes por prioridade
   efetiva (`rq_h[32]` em `sched.c`); a QoS só define a prioridade-base e a fatia.
4. [../../smp.md](../../smp.md), "Próximos passos", lista o IPI de acordar e tirar da trava grande "as syscalls que
   só leem (tempo, getpid, futex sem espera)". Já existem: `rq_put` manda `0xF2` ao núcleo ocioso; `proc_syscall_fast`
   atende tempo, pid, uid, gid e CPUs sem a trava grande, e `FUTEX_WAIT`/`FUTEX_WAKE`/`YIELD` nos APs; há a trava
   do escalonador (`sched_lk`) e `sched_irq_exit_nobkl`. O doc também descreve só a trava grande.
5. [../../kernel-auditoria.md](../../kernel-auditoria.md), ponto aberto 2: `sweep_ready` em todo `next_ready`,
   `wake_sleepers` a cada tique e `FUTEX_WAKE` varrendo todas as threads. Resolvido: `sweep_ready` a cada 100 ms,
   `wake_sleepers` só quando um prazo vence ou muda (ou a cada 50 ms), futex em `futexq.c`.
6. [../../kernel-auditoria.md](../../kernel-auditoria.md) descreve a pilha do kernel como "bloco de `kmalloc` sem
   página de guarda". Hoje ela vem do PMM com página de guarda (`kstack_alloc` + `vmm_guard`).
7. [../../darwin-bsd-mach.md](../../darwin-bsd-mach.md), início: "Task, host e thread ainda são nomes fixos no
   libSystem, não objetos do kernel". O kernel tem `KP_TASK`, `KP_THREAD` e `KP_EXCREPLY` em `machipc.c` (o próprio
   kernel-auditoria registra a mudança; a fase F4/F5 do mesmo doc está "pronta").
8. [../../darwin-bsd-mach.md](../../darwin-bsd-mach.md): "syscall crua cai em #UD". O kernel nunca programa `LSTAR`,
   mas também nunca define `EFER.SCE`: herda o bit do firmware no BSP e o copia para os APs
   (`ap_entry`). O #UD só é garantido se o firmware deixar `SCE = 0`.

**Comentários no código**

9. [kernel/proc/sched.c](../../../kernel/proc/sched.c), comentário de `kstack_check`: "A pilha do kernel é um bloco
   de kmalloc sem página de guarda". Desatualizado pelo mesmo motivo do item 6.
10. [kernel/proc/futexq.c](../../../kernel/proc/futexq.c): "Tudo roda com a trava grande". O `futex_fast` dos APs
    entra nas filas sem a trava grande, sob `sched_lk` (`futex_wake_now`, `futex_wait_locked` em `process.c`).
11. [kernel/proc/process.c](../../../kernel/proc/process.c), cabeçalho: região de usuário "em PML4[128]" e ABI com
    `rdi, rsi, rdx`. Hoje são 8 slots (PML4[128..135]) e 5 argumentos (`r10`, `r8`).
12. [kernel/proc/machipc.c](../../../kernel/proc/machipc.c) e [kernel/proc/darwin.c](../../../kernel/proc/darwin.c):
    "syscalls rodam com interrupções desligadas num núcleo só". Continua verdadeiro na prática só porque essas
    syscalls passam pela trava grande; com vários núcleos não é "um núcleo só" no sistema, é um por vez.

**Observações do código (não contradizem doc, mas surpreendem)**

- `commpage_fill` grava número de CPUs = 1 fixo (byte `0x22`), não o número real de núcleos.
- `sched_alloc_pcid` não recicla: do processo 4095 em diante todos dividem o PCID 4095.
- [tools/smpperf_host.c](../../../tools/smpperf_host.c) não é chamado pelo `tools/build.sh`.
- `userland/swapteste.c` e `userland/limiteteste.c` estão ligados ao autoteste, mas os PRs que os criaram
  (#337, #393) registram só `clang -fsyntax-only`; não há registro de execução na VM.
