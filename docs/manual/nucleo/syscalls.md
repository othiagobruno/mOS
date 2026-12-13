# Syscalls: ABI, despacho e a tabela

Arquivos: [kernel/include/syscall.h](../../../kernel/include/syscall.h) (números, estruturas e constantes; é
compartilhado com o userland), [kernel/arch/cpu.c](../../../kernel/arch/cpu.c) (`isr_dispatch`),
[kernel/proc/process.c](../../../kernel/proc/process.c) (`proc_syscall_fast`, `proc_syscall`, `proc_syscall_`),
[kernel/proc/darwin.c](../../../kernel/proc/darwin.c) (`SYS_DARWIN`), [kernel/proc/machipc.c](../../../kernel/proc/machipc.c)
(80..95). Docs anteriores: [../../darwin-bsd-mach.md](../../darwin-bsd-mach.md), [../../sinais.md](../../sinais.md),
[../../af-unix.md](../../af-unix.md).

## O mOS não expõe a ABI do XNU

Apps de macOS não fazem syscall direto: chamam o libSystem do próprio mOS (em `userland/libsystem/`), que traduz
cada função POSIX/Mach para a ABI do mOS. O kernel só conhece `int 0x80` com os números de `syscall.h`; não há
entrada pela instrução `syscall` com os números do XNU (`0x2000000 + n`): `LSTAR` nunca é programado
([../../darwin-bsd-mach.md](../../darwin-bsd-mach.md)).

Uma ressalva que o doc antigo não registra: o kernel também nunca liga nem desliga `EFER.SCE`. O BSP fica com o
valor que o firmware deixou, e os APs copiam esse bit do BSP (`ap_entry` em
[kernel/arch/smp.c](../../../kernel/arch/smp.c)). O "`syscall` cru cai em #UD" vale enquanto o firmware deixa
`SCE = 0`; o código não garante isso.

## ABI

| Item | Regra |
|---|---|
| Instrução | `int 0x80` (porta DPL 3, [arquitetura-x86.md](arquitetura-x86.md)) |
| Número | `rax` |
| Argumentos | `rdi`, `rsi`, `rdx`, `r10`, `r8` (até 5) |
| Resultado | `rax`; negativo = `-errno` (valores do Linux/BSD definidos em `syscall.h`) |
| Preservados | todos menos `rax`; `rcx` e `r11` podem mudar |
| Desconhecida | `-EINVAL`; com `/Sistema/Biblioteca/log-saida` presente, a serial loga uma vez por número: `proc: <nome> pid P syscall N desconhecida -> EINVAL` |

O comentário no topo de `process.c` ainda descreve três argumentos (`rdi, rsi, rdx`); a ABI real tem cinco.

## O caminho de uma syscall

```mermaid
flowchart TD
    A["int 0x80"] --> B["isr_common: salva tudo, FPU"]
    B --> C["isr_dispatch"]
    C --> F{"proc_syscall_fast atende?"}
    F -->|"TIME, GETPID, GETTID, *UID, *GID, CPUS<br/>FUTEX_WAIT/WAKE, YIELD só nos APs"| R["volta sem a trava grande"]
    F -->|"não"| L["sched_klock: espera a trava grande"]
    L --> D["sched_dead_check: a thread morreu enquanto esperava?"]
    D --> P["proc_syscall → proc_syscall_ (switch)"]
    P --> M{"80..95?"}
    M -->|"sim"| MI["machipc_syscall"]
    M -->|"64..79"| G["compat_gui_syscall"]
    M -->|"outros"| S["case no switch"]
    S --> X["xtrace_log (se ligado)"]
    X --> SIG["proc_signal_check: entrega sinais na volta"]
    SIG --> K["sched_kexit → sched_post solta as travas → iretq"]
```

Pontos que valem para quem adiciona uma syscall:

- **O número é o índice do `case`**. `syscall.h` avisa que número repetido não compila ("duplicate case value"),
  mas os blocos com número explícito (`SYS_GUI_FIRST..`, `SYS_MACH_FIRST..`) precisam de conferência manual. O maior
  hoje é `SYS_VMCTL = 120`.
- **Toda syscall fora do caminho rápido roda com a trava grande e com interrupções desligadas.** Uma syscall
  demorada atrasa todas as outras de todos os núcleos ([smp.md](smp.md)).
- **Bloquear é devolver outro frame.** Quem espera muda `t->state` para `TH_WAITING`/`TH_SLEEPING`, preenche
  `wait_pid`, e retorna `sched_switch(f)`. Quem acorda grava o resultado em `((int_frame_t *)t->frame)->rax` e chama
  `sched_wake(t)`; nunca escreva `TH_READY` direto (é o que `sweep_ready` acusa no log).
- `t->sys_nr` guarda o número para `SA_RESTART` refazer a chamada: o kernel recua `rip` 2 bytes (o tamanho de
  `int 0x80`) e repõe `rax` ([ipc-mach-sinais-e-terminais.md](ipc-mach-sinais-e-terminais.md)).
- Ponteiros do usuário sempre passam por `uvm_copy_in`/`uvm_copy_out`/`copy_path` ([memoria.md](memoria.md)).

## Tabela por grupo

### Processos e threads

| Nº | Nome | Nº | Nome |
|---|---|---|---|
| 0 | `SYS_EXIT` | 34 | `SYS_THREAD_CREATE` (herda a máscara de sinais) |
| 2 | `SYS_GETPID` | 35 | `SYS_THREAD_EXIT` |
| 3 | `SYS_SLEEP` (ms) | 36 | `SYS_THREAD_JOIN` |
| 4 | `SYS_YIELD` | 37 | `SYS_GETTID` |
| 9 | `SYS_SPAWN` (path, um argumento) | 38 | `SYS_FORK` |
| 10 | `SYS_WAIT` (pid) | 44 | `SYS_SPAWNVEC` (argv, envp, até 48 ações de arquivo, flags) |
| 12 | `SYS_CPUS` | 45 | `SYS_EXECVE` |
| 13 | `SYS_KILL` (sai com −9) | 46 | `SYS_WAITPID` (status POSIX, `WNOHANG`) |
| 27 | `SYS_WAITANY` | 60 | `SYS_THREADCTL` (`MOS_THR_*`) |
| 30 | `SYS_PROCLIST` | 97 | `SYS_VFORK` |
| 32 | `SYS_SPAWNIO` (redireciona 0/1/2) | 110 | `SYS_DARWIN` (`MOS_DW_*`) |

Flags de `SYS_SPAWNVEC` vindas do `posix_spawn`: `SETPGROUP` (0x2), `START_SUSPENDED` (0x80), `SETSID` (0x400),
`CLOEXEC_DEFAULT` (0x4000). Ações de arquivo (`MOS_SPAWN_FA_*`): `DUP2`, `CLOSE`, `OPEN`, `CHDIR`, `FILEPORT`.

### Memória e tempo

| Nº | Nome | Observação |
|---|---|---|
| 5 | `SYS_TIME` | ms desde o boot (caminho rápido) |
| 6 | `SYS_BRK` | respeita `RLIMIT_DATA` |
| 19 | `SYS_MMAP` | modos `b = 0..9` ([memoria.md](memoria.md#faixas-sob-demanda-lazyc-e-os-modos-de-sys_mmap)) |
| 20 | `SYS_MUNMAP` | `MOS_MUNMAP_KEEP` (MAP_FIXED), `MOS_MUNMAP_DISCARD` (madvise), `MOS_MUNMAP_SYNC` (msync) |
| 21 | `SYS_UNIXTIME` | segundos desde 1970 |
| 48 / 49 | `SYS_FUTEX_WAIT` / `SYS_FUTEX_WAKE` | [processos-e-escalonador.md](processos-e-escalonador.md#futex) |
| 120 | `SYS_VMCTL` | estatísticas, rlimit, footprint, jetsam ([compressor-e-limites.md](compressor-e-limites.md)) |

### Arquivos e descritores

`SYS_WRITE` (1), `SYS_READFILE` (7), `SYS_WRITEFILE` (8), `SYS_FILESIZE` (11), `SYS_OPEN` (14), `SYS_CLOSE` (15),
`SYS_READ` (16), `SYS_LSEEK` (17), `SYS_FSTAT` (18), `SYS_STAT` (22), `SYS_READDIR` (23), `SYS_MKDIR` (24),
`SYS_UNLINK` (25, recursivo em pastas), `SYS_RENAME` (26), `SYS_CHDIR` (28), `SYS_GETCWD` (29), `SYS_PIPE` (31,
pipe ou `socketpair`), `SYS_DUP2` (33), `SYS_FDPATH` (47), `SYS_FDFLAGS` (50, `FD_CLOEXEC`), `SYS_PREAD` (51),
`SYS_PWRITE` (52), `SYS_FTRUNCATE` (53), `SYS_AIO` (96), `SYS_CHMOD` (98), `SYS_FCHMOD` (105), `SYS_FSMETA` (106).

Limites de descritores: 256 por processo (`PROC_MAX_FDS`, cerca de 288 bytes por entrada); tipos `FD_FILE`,
`FD_PIPE_R`, `FD_PIPE_W`, `FD_PIPE_RW` (socketpair), `FD_PTY_M`, `FD_PTY_S`, `FD_UNIX`. Buffer de pipe: 4 KiB.

### Sinais, terminais e credenciais

| Nº | Nome |
|---|---|
| 39 / 40 / 41 | `SYS_SIGACTION` (interface antiga), `SYS_SIGRETURN`, `SYS_SIGKILL` |
| 58 | `SYS_SIG` (`MOS_SIGOP_ACTION`, `MASK`, `PENDING`, `SUSPEND`, `ALTSTACK`, `RETURN`, `TKILL`, `WAIT`) |
| 56 | `SYS_TTY` (pseudoterminais, sessões e grupos) |
| 99..104 | `SYS_GETUID`, `GETEUID`, `GETGID`, `GETEGID`, `SETEUID`, `SETEGID` |
| 107 | `SYS_ACCOUNT` (contas do sistema, senha) |

### Mach (80..95)

| Nº | Nome | Conteúdo |
|---|---|---|
| 80 | `SYS_MACH_MSG` | `mach_msg` completo (envio e/ou recepção) |
| 81 | `SYS_MACH_PORT` | direitos e atributos (`MACH_OP_*`: `ALLOCATE`, ..., `CONSTRUCT`, `FILEPORT_MAKE/FD`, `NAMES`) |
| 82 | `SYS_MACH_BOOTSTRAP` | `CHECK_IN`, `LOOK_UP`, `REGISTER`, `RESERVE` |
| 83 | `SYS_MACH_VM` | entradas de memória, `CA_ALLOC`, `PROTECT`, `REGION`, `JIT_WPROTECT`, `REMAP`, operações em outra task (`TASK_RW`, `TASK_REGION`, `TASK_PID`, `TASK_THREADS`, `TASK_SUSPEND`, `THREAD_CTL`, `EXC_SET/GET`) |
| 84..95 | reservados ao bloco | |

Detalhes em [ipc-mach-sinais-e-terminais.md](ipc-mach-sinais-e-terminais.md).

### Outros subsistemas (fora desta área)

`SYS_DYLD` (42, `dlopen`), `SYS_NET` (43, TCP/DNS), `SYS_IMGATTACH`/`SYS_IMGDETACH` (54/55, `.dmg`), `SYS_LS`
(57, Launch Services), `SYS_WEB` (59, WebView), `SYS_UNIX` (61, AF_UNIX: [../../af-unix.md](../../af-unix.md)),
`SYS_GPU` (62), `SYS_DESKTOP` (63, banner e selo do Dock), `SYS_GUI` 64..79 (`kernel/compat/guisys.c`).

## `SYS_DARWIN` (110)

O que o libSystem precisa para `sysctl`, `proc_info`, `host_info` e `task_info`, sempre lido do estado real do
kernel ([kernel/proc/darwin.c](../../../kernel/proc/darwin.c)). `rdi` escolhe a operação:

| Operação | Devolve |
|---|---|
| `MOS_DW_SYSINFO` | dados do sistema (`mos_dw_sysinfo_t`) |
| `MOS_DW_HOSTNAME` / `MOS_DW_SETHOSTNAME` | `kern.hostname`; nasce `"mOS"`, só root troca, até 255 bytes, não persiste |
| `MOS_DW_PIDS` | pids vivos em ordem |
| `MOS_DW_PROC` | estado de um processo (rodando, dormindo, parado, zumbi; vfork; terminal) |
| `MOS_DW_ARGS` | argumentos no formato `KERN_PROCARGS2` |
| `MOS_DW_THREADS` | threads de um pid (estado, contagem de suspensão, QoS) |
| `MOS_DW_FDS` | fds abertos (arquivo, pipe, pty, socket) |
| `MOS_DW_CWD` | pasta atual |
| `MOS_DW_EXITSTATUS` | status de um filho já encerrado, sem colher |

`kern.boottime` é calculado uma vez (relógio de tempo real menos o *uptime*) e guardado, para não andar quando o
relógio é acertado.

## Estado de teste

| Item | Evidência |
|---|---|
| `SYS_DARWIN` (sysctl) | [tools/sysctl_host.c](../../../tools/sysctl_host.c): 89/89 no host com "kernel falso" (testa o libSystem contra respostas simuladas, não o `darwin.c`), segundo [../../darwin-bsd-mach.md](../../darwin-bsd-mach.md), que também diz "não rodou no QEMU"; o `tools/build.sh` só o roda em host x86_64 (lê `cpuid`) |
| `SYS_DARWIN` (proc_info) | [tools/procinfo_host.c](../../../tools/procinfo_host.c): 50/50 no host, também com kernel falso |
| Portas Mach (F3 parte 1) | [tools/machports_host.c](../../../tools/machports_host.c): 15/15 no host |
| Exceções Mach | `userland/tests-excports`: 18/18 na VM (PR #390, `darwin-bsd-mach.md`) |
| Syscalls POSIX em geral | `posixteste`, `sinaisteste`, `unixipc` TODOS OK na suíte TCG de [../../kernel-auditoria.md](../../kernel-auditoria.md) |
| `syscall` cru com números do XNU | inexistente (fase F5 "a fazer" em `darwin-bsd-mach.md`) |
