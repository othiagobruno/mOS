# A interface XNU: Mach e BSD

O XNU, kernel do macOS, tem duas faces: a BSD (arquivos, processos, sinais, sockets) e a Mach (portas, tarefas, memória virtual). Um app de macOS fala com as duas só pelo `libSystem`. O mOS se apoia nisso: **ele não emula a tabela de syscalls do XNU**. Emula a API C que o libSystem do macOS oferece, e o libSystem do mOS traduz tudo para a ABI própria do kernel do mOS.

```mermaid
flowchart LR
    APP["app: open(), mach_msg(), kevent()..."] --> LS["libSystem.mos<br/>(tradução de flags, errno, structs)"]
    LS -->|"int 0x80, rax = número do mOS"| K["kernel do mOS"]
    APP -.->|"syscall com rax = 0x2000000+n"| X["não existe:<br/>#UD ou SIGILL"]
```

## Syscalls

### O que não existe

- A classe `0x2000000` (BSD) e `0x1000000` (Mach) do XNU, `SYSCALL_CLASS`, `mach_trap_table`.
- A instrução `syscall` vinda do app. O kernel nunca grava o `LSTAR` ([kernel/dev/pm.c](../../../kernel/dev/pm.c) só o salva e restaura no S3) e não liga o `EFER.SCE`; os APs só copiam o SCE do BSP (`kernel/arch/smp.c`, linha 258). Com o SCE desligado pelo firmware, `syscall` dá `#UD`, que vira `EXC_BAD_INSTRUCTION` e depois `SIGILL`. Se o firmware deixou o SCE ligado, o desvio vai para um `LSTAR` não programado. Em qualquer caso, binário que faz syscall direto (Go antigo, alguns runtimes estáticos) não roda.
- `syscall(2)` genérico ([libc_bsd.c](../../../userland/libsystem/libc_bsd.c)) atende só 20 (`getpid`) e 372 (`thread_selfid`). O resto devolve −1 com `ENOSYS`.

### A ABI do mOS

- `int 0x80` com DPL 3; o kernel atende em `proc_syscall_fast`. Números em [kernel/include/syscall.h](../../../kernel/include/syscall.h).
- arm64: o tradutor trata `svc #0x4d4f` (o número do mOS) em `mos_svc` e os demais `svc` (os do Darwin) em `darwin_svc` ([userland/a64rt/rt.c](../../../userland/a64rt/rt.c)), com uma lista de números; os outros viram `SIGSYS`. Veja [../tradutor/](../tradutor/README.md).
- Blocos de números relevantes aqui:

| Número | Syscall | Para quê |
|---|---|---|
| 42 | `SYS_DYLD` | dlopen em tempo de execução ([carregador-mach-o.md](carregador-mach-o.md)) |
| 44 | `SYS_SPAWNVEC` | `posix_spawn` com argv e envp completos |
| 48, 49 | `SYS_FUTEX_WAIT`, `SYS_FUTEX_WAKE` | base de mutex, condição e `os_unfair_lock` |
| 58 | `SYS_SIG` | sinais POSIX completos |
| 64..79 | `SYS_GUI_*` | janelas dos apps ([kernel/compat/guisys.c](../../../kernel/compat/guisys.c)) |
| 80..83 | `SYS_MACH_MSG`, `SYS_MACH_PORT`, `SYS_MACH_BOOTSTRAP`, `SYS_MACH_VM` | portas Mach |
| 96 | `SYS_AIO` | aio POSIX |
| 97 | `SYS_VFORK` | vfork |
| 110 | `SYS_DARWIN` | dados para `sysctl`, `proc_info`, `host_info`, `task_info` |
| 120 | `SYS_VMCTL` | estatísticas de VM, `rlimit`, jetsam |

`SYS_DARWIN` ([kernel/proc/darwin.c](../../../kernel/proc/darwin.c)) tem as operações SYSINFO, HOSTNAME/SETHOSTNAME, PIDS, PROC, ARGS, THREADS, FDS, CWD e EXITSTATUS. Em cima dela o libSystem monta [sysctl.c](../../../userland/libsystem/sysctl.c) e [procinfo.c](../../../userland/libsystem/procinfo.c).

### Tradução feita no libSystem

- Flags `O_*` e `fcntl`: o kernel usa os valores do Linux; o libSystem converte os do macOS.
- errno: o kernel devolve `-MOS_E*`; o libSystem grava o valor do macOS em `errno` (slot TSD 103).
- Sinais: o kernel numera como o Linux em USR1 (10), USR2 (12) e CHLD (17), mas STOP é 20 e BUS é 30. O libSystem traduz número e máscara nos dois sentidos (`cx_sig_to_mos`, `cx_sigmask_to_mos`), e o `WTERMSIG` do `waitpid` volta no número do macOS. Detalhes em [../../sinais.md](../../sinais.md).
- `stat` e afins: o kernel devolve `mos_stat_t`; o libSystem monta o `struct stat` do macOS.

## Portas Mach

O kernel tem portas Mach de verdade entre processos: [kernel/proc/machipc.c](../../../kernel/proc/machipc.c). O lado de userland está em [mach.c](../../../userland/libsystem/mach.c), [machports.c](../../../userland/libsystem/machports.c) e [mach_traps.c](../../../userland/libsystem/mach_traps.c).

- Objetos do kernel: `KP_PORT`, `KP_SET` (port set), `KP_KOBJ`, `KP_MEM` (entrada de memória), `KP_FILE` (fileport), `KP_TASK`, `KP_THREAD`, `KP_EXCREPLY`.
- `mach_msg` completo, com envio e recepção, direitos, descritores de porta e OOL. A memória OOL é **copiada**, não remapeada em COW.
- Fila cheia com prazo: a mensagem é descartada com `MACH_SEND_TIMED_OUT`.
- Notificações: `NO_SENDERS`, `SEND_ONCE` e `DEAD_NAME`. As outras são aceitas com `KERN_SUCCESS` e nunca chegam.
- Exceções Mach: as faltas de CPU viram mensagens de exceção para as portas de exceção registradas (thread, depois tarefa); sem tratador, viram sinal.

| Limite | Valor | Onde |
|---|---|---|
| Tamanho de uma mensagem | 16 MiB (`MAX_MSG`) | `machipc.c` |
| OOL por mensagem | 256 MiB (`MAX_OOL`) | `machipc.c` |
| Descritores por mensagem | 64 (`MAX_ITEMS`) | `machipc.c` |
| `qlimit` | padrão 5, mas a fila efetiva tem no mínimo 16 | `machipc.c` |
| Nomes no bootstrap | 256, de até 128 bytes | `bs_reg` em `machipc.c` |
| Portas de exceção | 14 tipos (`EXC_TYPES`), 128 por thread (`THEXC_MAX`) | `machipc.c` |
| Regiões de memória compartilhada | 8192 (`MAX_PRANGES`) | `machipc.c` |

Nomes fixos em userland: `mach_task_self()` é 0x103, `mach_host_self()` é 0x203, as threads começam em 0x1000, e o bootstrap é 0x303.

Limites conhecidos:
- `task_for_pid` só funciona para o próprio pid.
- Semáforos Mach (`semaphore_create`) só valem dentro do processo, até 1024.
- `thread_create` (Mach) não existe; threads novas vêm de `pthread_create`.
- `ptrace` só aceita `PT_DENY_ATTACH`.
- `host_set_exception_ports` aceita e ignora (devolve `KERN_SUCCESS`).
- `mk_timer` existe, por thread (`mach_traps.c`).

O bootstrap e o launchd estão em [ipc-xpc-launchd.md](ipc-xpc-launchd.md).

## Commpage

- **arm64:** existe. Uma página só de leitura em 0xFFFFFC000, montada por `kernel/mm/memory.c` e preenchida por [kernel/mm/commpage.c](../../../kernel/mm/commpage.c): assinatura `commpage 64-bit`, versão 7, ncpu 1, shift de página 14 (16 KiB) e linha de cache de 64 bytes. Teste de host em `tools/resto_host.c`, que o `build.sh` roda.
- **x86_64:** não existe. Não há nada em 0x7FFFFFE00000. Código que lê a commpage x86_64 diretamente falha com acesso inválido. O libSystem do mOS não depende dela.

## TSD, TLS e pthread

- Cada thread tem um bloco no formato do `struct _pthread` do x86_64, com o TSD em +0xe0 e 768 slots ([extra.c](../../../userland/libsystem/extra.c), `PT_TSD_OFS`). O registrador GS aponta para ele (`wrgsbase`), então `gs:[slot*8]` funciona como no macOS. Sem FSGSBASE na CPU, o TSD cai numa tabela global, compartilhada entre threads.
- Chaves de `pthread_key_create`: 128 a 511.
- Slots fixos do mOS: 100 e 101 (NSURL), 102 (MIG), 103 (errno), 104 (autorelease pool), 110 (TLV).
- `_os_tsd_get_direct` não é exportado (no macOS é inline).
- `pthread_create` usa `SYS_THREAD_CREATE`. Pilha padrão de 512 KiB, máximo 64 MiB. Não existe `bsdthread_create`.
- Mutex e condição: mutex de Drepper sobre futex. O futex do kernel ([kernel/proc/futexq.c](../../../kernel/proc/futexq.c)) tem 512 baldes.
- As variáveis `__thread` (TLV) estão em [c-e-cxx.md](c-e-cxx.md).

## Sinais

- `SYS_SIG` (58) tem ações, máscaras, `sigsuspend` e `sigaltstack`.
- Na entrega, o kernel monta `siginfo`/`ucontext`/`mcontext` no formato do Darwin na pilha e chama `cx_sigtramp` ([libc.c](../../../userland/libsystem/libc.c)), como o `_sigtramp` do macOS.
- Faltas (acesso inválido, instrução ilegal, divisão) viram primeiro exceção Mach e, se ninguém trata, sinal.
- `SIG_MINSTKSZ` é 32768.
- `sigqueue` não existe.

## kqueue

[kqueue.c](../../../userland/libsystem/kqueue.c) implementa `kqueue`/`kevent`/`kevent64` **em userland**.

- Filtros: `EVFILT_READ`, `WRITE`, `VNODE`, `PROC`, `SIGNAL`, `TIMER`, `MACHPORT`, `FS`, `USER`, `VM`, `MEMORYSTATUS` e `EXCEPT` (aceito, mas nunca dispara). `EVFILT_AIO` devolve `EINVAL`.
- Até 256 kqueues (`MAX_KQ`) e 1024 eventos registrados (`MAX_KN`).
- A espera é por consulta periódica, de 1 a 8 ms. Isso basta para libuv e o loop do Node, mas tem latência maior que a do macOS.

## Processos

- `fork` é cópia na escrita; `vfork` (97) existe.
- `posix_spawn` vai por `SYS_SPAWNVEC`. Os atributos `setsigdefault`, `setsigmask` e `setpgroup` são aceitos e ignorados (devolvem 0).
- No `fork`, o grafo de imagens Mach-O é copiado (`macho_dyld_clone`).

## Testado onde

| Teste | Onde | Resultado registrado |
|---|---|---|
| sysctl, procinfo, SysV IPC, oslock, kqueue, launchdata, sandbox, machports | testes de host | 89/89, 50/50, 35/35, 9/9, 33/33, 14/14, 11/11, 15/15 ([../../darwin-bsd-mach.md](../../darwin-bsd-mach.md)) |
| Portas Mach entre processos | QEMU | `machtest: PASS` ([../../porte-vscode.md](../../porte-vscode.md)) |
| Semáforos Mach | `machotest` (host) | `machsem` 41/41 ([../../testes-linux.md](../../testes-linux.md)) |
| Portas de exceção | VM | `excports` 18/18 |
| Sinais | VM | `sinaisteste` TODOS OK |
| Commpage arm64 | host | `tools/resto_host.c`, no `build.sh` |

## O que não existe

- Syscalls do XNU por número e a instrução `syscall`.
- Commpage x86_64.
- `bsdthread_create`, `thread_create` Mach, `task_for_pid` de outro processo, `ptrace` além de `PT_DENY_ATTACH`.
- `sigqueue`, `EVFILT_AIO`.
- Notificações Mach além de NO_SENDERS, SEND_ONCE e DEAD_NAME.
