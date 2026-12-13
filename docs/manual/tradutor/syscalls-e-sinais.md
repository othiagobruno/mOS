# Syscalls, threads e sinais

[← índice](README.md)

A única fronteira entre o processo arm64 e o kernel é a instrução `svc`. O motor sai com `A64_EXIT_SVC` e
`exit_info` = imediato; o runtime ([rt.c](../../../userland/a64rt/rt.c), `rt_run_thread`) escolhe entre duas portas
pelo imediato.

```mermaid
flowchart TD
    SVC["svc #imm no guest"] --> M["motor: A64_EXIT_SVC"]
    M --> X["a64_xmon_invalidate<br/>(SVC é exceção: a reserva cai)"]
    X --> Q{"imm == 0x4d4f?"}
    Q -- sim --> MOS["mos_svc: número em x8,<br/>argumentos em x0..x5"]
    Q -- não --> DAR["darwin_svc: número em x16,<br/>erro no bit C"]
    MOS --> EMU{"emulada no runtime?<br/>(0x4D00.., threads, sinais, fork)"}
    EMU -- sim --> RET["resultado em x0"]
    EMU -- não --> RS["rt_sys: int 0x80 do mOS, 1:1"]
    RS --> POS["depois: munmap invalida a faixa,<br/>touch_writes, SA_RESTART"]
    POS --> RET
    DAR --> LIST{"número tratado?"}
    LIST -- sim --> RET2["x0 = valor ou errno, C = erro"]
    LIST -- não --> SYS["SIGSYS"]
```

## A porta do mOS: `svc #0x4d4f`

É a que o libSystem arm64 usa ([userland/libsystem/sys.h](../../../userland/libsystem/sys.h), linha 54). O número vai
em `x8` e é o mesmo número de syscall do mOS x86_64; os argumentos vão em x0..x4 pelo libSystem (o runtime lê até x5);
o resultado volta em `x0` (negativo = `-errno`).

Emuladas no próprio runtime:

| Número | Nome | O que faz |
|---|---|---|
| 0x4D00 | `A64RT_SYS_SET_TSD` | Grava `TPIDRRO_EL0` da thread (o TSD do pthread) |
| 0x4D01 | `A64RT_SYS_ICACHE_INVAL` | `(addr, len)`: invalida o cache do JIT de uma vez. O `sys_icache_invalidate` do libSystem não a usa (faz DC CVAU, DSB e IC IVAU por linha) e nenhum código do repositório a chama hoje |
| 0x4D02 | `A64RT_SYS_JIT_WP` | `pthread_jit_write_protect_np`; devolve o estado anterior ([jit.md](jit.md#wx-e-map_jit)) |
| 0x4D03 | `A64RT_SYS_INFO` | `A64RT_INFO_ENGINE` (motor em uso) ou `A64RT_INFO_VERSION` (1) |
| 0x4D04 | `A64RT_SYS_GET_TSD` | Lê `TPIDRRO_EL0` |
| 0x4D05 | `A64RT_SYS_MAP_JIT` | Registra a faixa de um `mmap(MAP_JIT)` |
| 0x4D06 | `A64RT_SYS_JIT_ALIAS` | Registra duas vistas das mesmas páginas (`vm_remap`) |
| `SYS_THREAD_CREATE` | | Cria a thread do runtime (abaixo) |
| `SYS_THREAD_EXIT` | | Fim da thread: solta o gate do monitor, guarda a pilha do host para reuso |
| `SYS_EXIT` | | Com `MOS_A64_DEBUG`, imprime as estatísticas do JIT antes de sair |
| `SYS_SIG`, `SYS_SIGACTION`, `SYS_SIGRETURN` | | Disposição e retorno de sinais do guest (abaixo) |
| `SYS_THREADCTL` com `MOS_THR_GETSTATE` | | Estado arm64 de outra thread (`arm_thread_state64`), reconstruído com `a64_jit_recover` se ela está no código gerado |
| `SYS_FORK`, `SYS_VFORK` | | `rt_do_fork`; o vfork vira fork (abaixo) |

Todo o resto vai 1:1 para o kernel por `rt_sys` (`int 0x80`). Depois da volta:

1. `munmap` bem-sucedido invalida a faixa no JIT.
2. `touch_writes` invalida o que o kernel escreveu na memória do guest
   ([memoria-e-pagina-16k.md](memoria-e-pagina-16k.md#escritas-do-kernel-e-o-cache-de-tradução)).
3. Se voltou `-EINTR` e `rt_sig_should_restart` diz que sim, o `pc` volta 4 bytes e a syscall é refeita depois do
   tratador. São refazíveis: `READ`, `WRITE`, `WAITPID`, `WAIT`, `WAITANY`, `FUTEX_WAIT`, e só se o sinal que acordou a
   syscall (`intr_sig`, não o de menor número pendente) tem `SA_RESTART`.

## A porta do Darwin: qualquer outro imediato

Para binários que fazem `svc #0x80` direto (Go, código estático, alguns runtimes), `darwin_svc` lê o número em `x16`,
devolve o valor em `x0` e o erro no bit C do NZCV, como o XNU. Na prática qualquer imediato diferente de 0x4d4f cai
aqui.

| x16 | Chamada | Observação |
|---|---|---|
| 0x80000000 | `platform_syscall` | `x3` = 2 grava o TSD, 3 lê; outro valor é SIGSYS |
| 1 | `exit` | |
| 3, 4 | `read`, `write` | EINTR e SA_RESTART como na porta do mOS |
| 2, 66 | `fork`, `vfork` | Ambos `rt_do_fork` |
| 59 | `execve` | Via `SYS_EXECVE` |
| 244 | `posix_spawn` | Lê as file actions no layout do XNU (1040 bytes; OPEN, CLOSE, DUP2, INHERIT, FILEPORT_DUP2, CHDIR, FCHDIR), `SETEXEC`, `START_SUSPENDED` |
| 97, 135, 104, 106, 30, 98, 134, 32, 31, 105, 118, 27, 28, 29, 133 | `socket`, `socketpair`, `bind`, `listen`, `accept`, `connect`, `shutdown`, `getsockname`, `getpeername`, `setsockopt`, `getsockopt`, `recvmsg`, `sendmsg`, `recvfrom`, `sendto` | Via `SYS_UNIX` |
| 20 | `getpid` | |
| 37 | `kill` | Converte o número do sinal do Darwin (`sig_darwin_to_mos`: 10↔30, 12↔31, 17↔20) |
| 372 | `thread_selfid` | |
| outros | | SIGSYS com ESR de SVC |

## Threads

- Até `RT_MAX_THREADS` = 4096 threads vivas por processo ([rt.h](../../../userland/a64rt/rt.h)).
- Cada uma tem uma pilha do host de 1 MiB (`A64RT_HSTACK`) alinhada a 1 MiB, com a `rt_thread_t` na base
  ([arquitetura.md](arquitetura.md#a-thread-do-runtime)). A pilha do guest é a que o libSystem arm64 alocou.
- `thread_create` chama `SYS_THREAD_CREATE` com `rt_thread_start` e o topo da pilha do host. A thread nova nasce com
  `jit_wp` = 1, como na Apple.
- No fim, a thread bloqueia todos os sinais (nada pode entrar na pilha depois de liberada), solta o gate do monitor
  e marca a hora. A pilha só é reusada depois de `RT_REUSE_MS` = 200 ms.

## fork, vfork e posix_spawn

`rt_do_fork` derruba a reserva exclusiva, chama `SYS_FORK` e, no filho, `fork_child`:

- zera as travas do runtime e corrige o seqlock do MAP_JIT se a cópia o pegou no meio de uma escrita;
- marca como mortas todas as outras threads (só a que chamou existe no filho) e limpa os pendentes (POSIX: o filho não
  herda sinal pendente);
- `a64_xmon_fork_child`, `rt_sig_fork_child` e `a64_jit_fork_child`. O cache do JIT continua válido no filho (cópia
  COW); a rede de SMC segue pelo `PTE_JWP`.

O **vfork** vira fork com espaço próprio. O comentário em `rt.c` explica: um vfork de verdade compartilharia o pml4 com
o pai, e o acerto de `fork_child` (outras threads mortas, tid, travas) corromperia o pai, porque o runtime, as pilhas
do host e o JIT moram no mesmo espaço.

## Sinais

[sig.c](../../../userland/a64rt/sig.c). O runtime guarda as ações do guest e instala no kernel as próprias.

| Disposição do guest | O que o runtime instala no host |
|---|---|
| `SIG_DFL` / `SIG_IGN` | A mesma; o kernel encerra ou ignora sozinho |
| SEGV, BUS, ILL, TRAP, FPE (`SYNC_SET`) | Sempre o tratador do runtime: uma falta dentro do código traduzido precisa virar estado do guest |
| Tratador | Tratador do runtime, sem `SA_RESTART` (o runtime decide refazer a syscall do guest) |

### Sinal assíncrono

O tratador do host anota o sinal na thread, aplica a máscara que valerá no tratador do guest e chama
`a64_request_stop` (32 bits baixos de `reserved[15]`). O JIT confere o pedido nas arestas para trás e nos saltos
indiretos; o interpretador, entre instruções. O laço da thread monta **um** quadro por vez; o próximo pendente só sai
depois do `sigreturn`.

### Quadro do Darwin na pilha do guest

Layout em [a64rt_abi.h](../../../userland/a64rt/a64rt_abi.h), conferido por `_Static_assert`:

| Parte | Tamanho | Observação |
|---|---|---|
| Red zone | 128 bytes | Pulada abaixo do `sp` do guest (ou `sigaltstack`) |
| `siginfo` | 104 bytes | Igual ao Darwin (`mos_siginfo_t`) |
| `ucontext` | 56 bytes | |
| `mcontext64` | 816 bytes | `es` (16) em 0, `ss` (`arm_thread_state64`, 272) em 16, `ns` (`arm_neon_state64`, 528) em 288; `fpsr` em 800, `fpcr` em 804 |

Com `tramp` registrado (o `_sigtramp` do libSystem arm64), o runtime chama `tramp(handler, estilo, sinal, siginfo*,
ucontext*, 0)` em x0..x5, com estilo 1 (`UC_TRAD`) ou 30 (`UC_FLAVOR`), `sp` no quadro alinhado a 16 e `lr` = 0. O
tramp chama o handler e volta por `MOS_SIGOP_RETURN`. Sem tramp (`SYS_SIGACTION` antigo), o handler é chamado direto
com `lr` = restorer, que faz `SYS_SIGRETURN`.

### Falta síncrona

```mermaid
flowchart TD
    F["SIGSEGV/SIGBUS do host"] --> W{"escrita numa página<br/>protegida pelo JIT?"}
    W -- "sim (e não é MAP_JIT com jit_wp = 1)" --> RES["devolve a escrita e retoma"]
    W -- não --> J{"rip no código gerado?"}
    J -- sim --> REC["a64_jit_recover: estado do guest<br/>na instrução que falhou"] --> UNW["a64_jit_unwind: sai do JIT<br/>com fault_pending"]
    J -- "não (interpretador)" --> LJ["a64_cpu já no início da instrução<br/>(regra de reinício): longjmp para rt_setjmp"]
    UNW --> RAISE["rt_sig_raise_sync: far, esr, pc do guest"]
    LJ --> RAISE
```

Os sinais ILL, FPE e TRAP do host só são tratados como do guest se o `rip` está no código gerado. UDF e BRK do guest
não passam pelo host: saem do motor como `A64_EXIT_UDF`/`A64_EXIT_BRK` e o runtime gera o sinal.

| Saída ou falta | Sinal | ESR (EC) |
|---|---|---|
| `A64_EXIT_BRK` | SIGTRAP, `TRAP_BRKPT` | `0x3C`, ISS = imm16 |
| `A64_EXIT_UDF`, `HLT`, `HVC` | SIGILL, `ILL_ILLOPC` | `0x00` |
| `A64_EXIT_FAULT` com `pc` desalinhado | SIGBUS, `BUS_ADRALN` | `0x22` (PC alignment) |
| `A64_EXIT_FAULT` com SP desalinhado como base | SIGBUS, `BUS_ADRALN` | `0x26` (SP alignment) |
| `A64_EXIT_FAULT` de dado | SIGBUS, `BUS_ADRALN` | `0x24`, DFSC `0x21`, WnR se store |
| Falta do host no `pc` (ou busca de instrução) | SIGSEGV/SIGBUS | `0x20`, DFSC tradução (`0x07`) ou permissão (`0x0F`) |
| Falta do host em dado | SIGSEGV/SIGBUS | `0x24`, WnR pelo erro do x86 |
| SVC desconhecida na porta do Darwin | SIGSYS | `0x15` |

Toda falta de alinhamento detectada pelo motor é SIGBUS, nunca SIGSEGV, como no XNU. A máscara, `sigsuspend`,
`sigwait` e `tkill` ficam no kernel: a máscara do host é a do guest.

## Testes

`userland/tests-a64rt/main.cpp` tem seções `threads`, `mutex`, `sinais`, `sistema`, `pagina`, `smc`, `fork` (três
`fork()`), `spawn`, `svc`, `fixo` e `cxx`. Os resultados registrados estão em [testes-e-oraculo.md](testes-e-oraculo.md).
