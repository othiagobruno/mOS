# Processos, threads e escalonador

Arquivos: [kernel/include/proc.h](../../../kernel/include/proc.h) (`process_t`, `thread_t`, constantes),
[kernel/proc/process.c](../../../kernel/proc/process.c) (ciclo de vida, falta de página, syscalls BSD),
[kernel/proc/sched.c](../../../kernel/proc/sched.c) (filas, prioridades, troca de contexto),
[kernel/proc/futexq.c](../../../kernel/proc/futexq.c) (filas de futex), [kernel/proc/elf.c](../../../kernel/proc/elf.c),
[kernel/include/smp_perf.h](../../../kernel/include/smp_perf.h) (QoS e decaimento), [kernel/proc/cred.c](../../../kernel/proc/cred.c),
[kernel/proc/fdshare.c](../../../kernel/proc/fdshare.c), [kernel/proc/fileport.c](../../../kernel/proc/fileport.c).

## Modelo

- **Processo** (`process_t`): espaço de endereçamento (`pml4`, faixas `lazy`, cursor `mmap_next`, `brk`), tabela de
  256 descritores (`PROC_MAX_FDS`), credenciais (uid 501 / gid 20 por padrão, como o primeiro usuário do macOS),
  sessão e grupo, ações de sinal, portas Mach, rlimits, prioridade de jetsam, PCID.
- **Thread** (`thread_t`): pilha do kernel de 32 KiB com página de guarda e o canário `"ANACKTSK"` no fundo
  (`kstack_check`), frame salvo, estado, máscara e pendentes de sinal, `GS_BASE` próprio (TLS do Darwin),
  prioridade e QoS, afinidade, `wait_pid`.
- **O desktop não é processo**: é a thread 0 (`thread0`, nome `"desktop"`) do BSP, ring 0. Cada AP tem uma thread
  ociosa com id negativo (`-cpu`).

Estados (`TH_READY`, `TH_RUNNING`, `TH_SLEEPING`, `TH_WAITING`, `TH_DEAD`). `TH_SLEEPING` tem prazo em `wake_at`;
`TH_WAITING` diz o que espera em `wait_pid`:

| `wait_pid` | Espera |
|---|---|
| > 0 / `-1` | um filho / qualquer filho (`SYS_WAIT`, `SYS_WAITPID`, `SYS_WAITANY`) |
| `-5` | `SYS_THREAD_JOIN` |
| `-7` | recepção numa porta Mach ([ipc-mach-sinais-e-terminais.md](ipc-mach-sinais-e-terminais.md)) |
| `-8` | futex (prazo opcional em `wake_at`; no prazo, `-ETIMEDOUT` = −60) |
| `-9` | pseudoterminal |
| `-10` / `-11` | `sigsuspend` / `sigwait` |
| `-12` | pai de `vfork`, ou fence da GPU |
| `-13` | thread parada esperando a resposta de uma exceção Mach |

## Ciclo de vida

```mermaid
stateDiagram-v2
    [*] --> Criado: proc_spawn_in / SYS_FORK / SYS_VFORK
    Criado --> Suspenso: MOS_SPAWN_START_SUSPENDED
    Suspenso --> Rodando: SIGCONT
    Criado --> Rodando: uthread_create na fila
    Rodando --> Rodando: SYS_EXECVE (ponto sem volta)
    Rodando --> Parado: SIGSTOP / SIGTSTP / SIGTTIN / SIGTTOU
    Parado --> Rodando: SIGCONT
    Rodando --> Zumbi: SYS_EXIT / sinal fatal / falta / jetsam (finish)
    Zumbi --> [*]: wait do pai, ou trim_zombies
```

### Criação: `proc_spawn_in`

1. Resolve o caminho; um nome sem `/` também é procurado em `/Sistema/Programas/`.
2. `kcalloc` do `process_t`, pid sequencial (`next_pid++`), herda `cwd`, sessão (`pty_proc_init`, com
   `POSIX_SPAWN_SETSID`) e terminal.
3. Nova PML4: cópia da do kernel com os 8 slots de usuário zerados; `jitshare_map`.
4. Pelos 4 primeiros bytes decide o formato: `0xFEEDFACF` (Mach-O 64), `0xBEBAFECA`/`0xCAFEBABE` (universal) vão
   para `macho_load` (em `kernel/compat/`, fora desta área; declarado `weak` em `process.c`, então um kernel sem o
   compat recusa Mach-O). O resto vai para `elf_load`.
5. Aplica as ações de arquivo do `posix_spawn` (`spawn_apply_fds`: até 48, `MOS_SPAWN_FA_MAX`), herda a porta de
   bootstrap (`machipc_spawn`), cria a thread principal e aplica as credenciais (`cred_spawn_apply`).

O ELF (`elf.c`) é restrito: ELF64 x86-64 estático (`ET_EXEC`), segmentos `PT_LOAD` dentro de
`[USER_BASE, USER_STACK_TOP − USER_STACK_SIZE − 1 MiB)`, `brk` logo depois do maior segmento. O programa ELF recebe
**uma string** de argumento (até 4096 bytes) com o ponteiro em `rdi`, não `argv`; é o formato dos testes e
programas de `userland/`. Mach-O recebe `argv`/`envp` completos pelo carregador.

### `fork`, `vfork`, `execve`

| Chamada | O que é copiado | Detalhes |
|---|---|---|
| `SYS_FORK` (38) | toda a árvore de páginas como COW (`cow_copy_level`), faixas `lazy`, fds, sessão/grupo, ações de sinal, rlimits, `args_*`, grafo de imagens do dyld (`macho_dyld_clone`), `GS_BASE`, máscara e `sigaltstack` da thread | recarrega `CR3` e faz shootdown no pai, que agora é só leitura; o filho recebe só as portas Mach especiais |
| `SYS_VFORK` (97) | nada: o filho **pega emprestada** a PML4 do pai (`pml4_borrowed`) e a tabela de fds (`fd_share_tab`) | só com 1 thread no pai (senão `EINVAL`); o pai fica em `wait_pid = -12` até o filho chamar `execve` ou sair (`vfork_wake`) |
| `SYS_EXECVE` (45) | — | segue links `"#mOS-link:"` até 8 saltos e *shebang* até 4 níveis; monta a imagem nova num processo provisório e só então passa do ponto sem volta; fecha `CLOEXEC`, volta os tratadores ao padrão, zera `GS`, limpa a FPU; no vfork, `fd_unshare_tab` separa a tabela |

`fdshare.c` implementa a tabela de fds compartilhada do vfork; `fileport.c` transforma um fd em porta Mach e
de volta (`fileport_dup2`; `CLOEXEC` não passa). `cred.c` decide modos de criação (`0` vira `0644`) e o padrão de
`stat` (`0755` pasta, `0644` arquivo), e os efeitos `SETSIGDEF`/`SETSIGMASK`/`RESETIDS` do `posix_spawn`.

### Fim: `finish(p, code)`

A ordem importa: acorda o pai de vfork; marca todas as threads `TH_DEAD`; `smp_kick_proc` tira as que estão em
outros núcleos **antes** de liberar qualquer memória; avisa a sessão (`pty_proc_exit`, SIGHUP se líder); fecha os fds
(salvo se a tabela é emprestada do vfork); limpa GUI, portas Mach (`machipc_exit`), rede, WebView, áudio, câmera,
GPU e faixas `lazy`; órfãos ficam com `ppid = 0`; acorda quem espera e manda `SIGCHLD` ao pai com `CLD_EXITED` ou
`CLD_KILLED`.

Zumbis não aguardados ficam no máximo 16 (`MAX_ZOMBIES`); os já informados a quem esperava, até 16 × 16, para um pai
que nunca chama `wait` não fazer a lista crescer sem limite (`trim_zombies`). O código de saída de morte por sinal é
`-sinal`; `posix_status` converte para o formato do `waitpid`.

## Falta de página e exceções do ring 3 (`proc_fault_`)

Em ordem:

1. **COW**: escrita (`erro & 7 == 7`) numa PTE `PTE_COW` → `cow_break`.
2. **Pressão**: se a memória livre está abaixo de piso/4, roda `mem_pressure` aqui mesmo.
3. **Swap**: PTE de swap → `swap_in` ([compressor-e-limites.md](compressor-e-limites.md)).
4. **Sob demanda**: `lazy_fault` (anônima, arquivo, `MAP_SHARED`).
5. Depois de 3 e 4, confere o limite de footprint (`vmp_over_limit` → `SIGKILL`).
6. **Falta espúria em SMP**: a PTE já está certa (outro núcleo resolveu): `invlpg` e volta. Não repete busca de
   instrução em página NX.
7. **Tracepoint** (`tp_hit`, [depuracao.md](depuracao.md)).
8. **Exceção Mach** (`machipc_raise`), se alguém registrou porta de exceção. `int3` no ring 3 chega como #GP e o
   kernel avança `rip` 1 byte.
9. **Sinal** (`sig_fault`): SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, se há tratador.
10. Senão, log detalhado na serial (PTE, pilha, strings próximas, cadeia de `rbp`) e o processo termina pelo
    caminho do crash (`EXC_CRASH`), com código `-11` para #PF e `-(4 + vetor)` para outras exceções.

## Escalonador

### Prioridade e QoS

Cada thread tem uma prioridade-base no estilo Mach (0..127). Ela vem da QoS do Darwin ou de
`MOS_THR_SETPRIO` (`pri | 0x100` = fixa; acima de 63 só root):

| QoS do Darwin | Índice | Base | Fatia |
|---|---|---|---|
| `0x21` user-interactive | 0 | 47 | 8 ms |
| `0x19` user-initiated | 1 | 37 | 6 ms |
| `0x15` default, ou `0` | 2 | 31 | 4 ms (`SCHED_SLICE_MS`) |
| `0x11` utility | 3 | 20 | 2 ms |
| `0x09` background | 4 | 4 | 1 ms |

A prioridade efetiva (`smp_eff_pri`) é a base menos 1 a cada 8 ms de CPU recente, até −16; o uso decai com meia-vida
de 100 ms (`smp_usage_decay`). Prioridade fixa não decai. Cada núcleo tem 32 baldes (efetiva / 4) com um bitmap
(`rq_bits`); o balde 31 corre primeiro.

### Quem decide e quando

```mermaid
flowchart TD
    I["tique: PIT no BSP, LAPIC 1 ms nos APs, ou IPI 0xF2"] --> X["irq_exit"]
    X --> W["wake_sleepers (só se um prazo venceu, se mudou, ou a cada 50 ms)"]
    W --> D{"BSP rodando o desktop?"}
    D -->|"sim e parado num hlt"| N["next_ready: thread de usuário ou do kernel"]
    D -->|"sim e ocupado"| K["continua o desktop"]
    D -->|"não"| H{"balde mais alto na fila, ou fatia acabou?"}
    H -->|"não"| C["continua a thread"]
    H -->|"sim, no BSP"| B["volta ao desktop"]
    H -->|"sim, num AP"| N
```

- **O desktop tem prioridade absoluta no BSP.** Ele só cede quando a interrupção o pegou num `hlt` (o byte antes de
  `rip` é `0xF4`), e toda fatia de usuário no BSP termina voltando a ele. Isso mantém a UI responsiva, mas é por isso
  que `pick_cpu` soma 2 à carga do BSP para threads de usuário.
- **Preempção por prioridade**: uma thread pronta num balde acima do da atual troca no próximo tique.
- **Escolha de núcleo** (`pick_cpu`): menor `rq_n` + (1 se está rodando alguém), respeitando `affinity`; threads do
  kernel só no núcleo 0. Thread nova num AP ocioso manda o IPI `0xF2` e roda na hora.
- **Roubo de trabalho**: `next_ready` tira da fila do núcleo com mais `rq_n` se a local está vazia.
- **Dormentes**: `wake_sleepers` trata prazos de `TH_SLEEPING`, Mach (−7), futex (−8, `-ETIMEDOUT`) e fence da GPU
  (−12). Só varre quando o prazo mais próximo venceu, quando alguém bloqueou com prazo novo (`due_dirty`,
  `sched_deadline_dirty`) ou a cada 50 ms.
- **Rede de segurança**: `sweep_ready` a cada 100 ms procura threads prontas fora de fila e loga o primeiro resgate.
  Se aparecer no log, algum caminho escreveu `TH_READY` sem `sched_wake`.
- `reap` libera threads mortas fora da trava do escalonador, quando nenhum núcleo as roda.

### Troca de contexto (`switch_to`)

Contabiliza a CPU, grava `GS_BASE` (MSR `0xC0000101`) da thread nova, carrega `CR3` com o PCID do processo (sem
descartar o TLB), atualiza `rsp0` no TSS e devolve o frame. Também zera a reserva de `LDXR` do tradutor arm64
(`a64_xmon_on_switch`), para um `STXR` de outra thread não ter sucesso indevido.

## Futex

`SYS_FUTEX_WAIT` (48) e `SYS_FUTEX_WAKE` (49) são a base dos `pthread_mutex`/`cond` do libSystem. A espera confere
a palavra **sob a trava do escalonador** (`futex_wait_locked`), então um wake de qualquer núcleo não cai entre a
leitura e a entrada na fila. Prazo em milissegundos: `0` devolve `-ETIMEDOUT` na hora; `~0` espera para sempre.

As filas ficam em `futexq.c`, num hash de 512 baldes (`FQ_BITS = 9`) com duas listas: chave (processo, endereço
virtual), sempre; e chave física, quando a página é compartilhada de verdade (`futex_shared_key`: `PTE_SHARED`, ou
mais de um dono sem COW). A chave física é o que faz um `pthread_mutex` `PROCESS_SHARED` entre processos funcionar;
uma página COW fica com chave privada. Nos APs, `FUTEX_WAIT`, `FUTEX_WAKE` e `YIELD` vão pelo caminho rápido, sem a
trava grande (`futex_fast`, [smp.md](smp.md)).

## Controle de threads (`SYS_THREADCTL`, 60)

`proc_threadctl` implementa os `thread_*` do Mach para threads do próprio processo e, via porta de thread
(`MACH_VM_THREAD_CTL`), de outro processo (crashpad, profiler, coletor do JavaScriptCore): `SUSPEND`/`RESUME`
(contador), `STOPPED`, `GETSTATE`/`SETSTATE` (21 registros; só com a thread parada fora da CPU), `SETQOS`,
`AFFINITY`, `SETPRIO`, `TERMINATE`, `ABORT`, `ROFILE`. Suspender uma thread que roda em outro núcleo manda o IPI
para tirá-la de lá (`sched_kick_thread`).

## Estado de teste

| Item | Evidência |
|---|---|
| fork, wait, pipes, sinais POSIX, shell | suíte TCG `-smp 4` de [../../kernel-auditoria.md](../../kernel-auditoria.md): `posixteste`, `sinaisteste` TODOS OK, 193 linhas `ok` no `teste`. Falham sob TCG o `sleep 100 ms` e trechos do `teste-sh` (dependem do relógio) |
| Processos e threads em vários núcleos | `userland/smpteste.c`: OK, 1,6× com 3 operários ([../../smp.md](../../smp.md)) |
| SIGSTOP/SIGCONT, `START_SUSPENDED` | `userland/parateste.c`: TODOS OK (kernel-auditoria) |
| vfork | `userland/vforktest.c` existe; sem resultado registrado em doc |
| Filas de futex | [tools/futexq_host.c](../../../tools/futexq_host.c): 99657 wakes iguais aos da varredura antiga ([../../nucleo-plano.md](../../nucleo-plano.md)) |
| QoS, decaimento, máscara | [tools/smpperf_host.c](../../../tools/smpperf_host.c) (só à mão, fora do `build.sh`) |
| cred, fdshare, fileport | [tools/cred_host.c](../../../tools/cred_host.c) e [tools/resto_host.c](../../../tools/resto_host.c), no `tools/build.sh` |
| Prioridades e QoS na VM | "pronto, sem VM" em `nucleo-plano.md` |
