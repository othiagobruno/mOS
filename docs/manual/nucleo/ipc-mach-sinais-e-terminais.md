# Mach IPC, sinais POSIX e pseudoterminais

Arquivos: [kernel/proc/machipc.c](../../../kernel/proc/machipc.c) (portas, mensagens, bootstrap, exceções, outra
task), a seção "sinais" de [kernel/proc/process.c](../../../kernel/proc/process.c) (`sig_post`, `sig_deliver`,
`proc_signal_check`, `sig_syscall`, `sig_fault`), [kernel/proc/pty.c](../../../kernel/proc/pty.c),
[kernel/proc/fileport.c](../../../kernel/proc/fileport.c).
Docs anteriores: [../../darwin-bsd-mach.md](../../darwin-bsd-mach.md), [../../sinais.md](../../sinais.md),
[../../servicos.md](../../servicos.md), [../../af-unix.md](../../af-unix.md) (sockets AF_UNIX, `SYS_UNIX`, fora
desta área).

Os três mecanismos existem porque apps Electron/Chromium, o Node e os shells dependem deles: o Chromium conversa
entre processos por portas Mach, o libuv colhe filhos por `SIGCHLD`, e o terminal integrado do VS Code usa um
pseudoterminal com `node-pty`.

## Mach IPC

### Modelo

É o modelo do XNU em escala menor:

- `kport_t` é a porta: fila de mensagens, contadores de direitos, conjunto a que pertence, pedidos de notificação.
  O campo `kind` diz o que ela representa:

| Tipo | O que é |
|---|---|
| `KP_PORT` | porta comum com receptor |
| `KP_SET` | *port set* |
| `KP_KOBJ` | objeto do kernel sem receptor (host, bootstrap) |
| `KP_MEM` | entrada de memória compartilhada (`mach_make_memory_entry`), com proteção máxima |
| `KP_FILE` | fileport: cópia de um descritor (`fileport_makeport`) |
| `KP_TASK` | porta da task de um pid: quem a tem lê e escreve a memória dele |
| `KP_THREAD` | porta de uma thread (tid) |
| `KP_EXCREPLY` | resposta esperada de uma exceção Mach que o kernel enviou |

- Cada processo tem um espaço de nomes (`mspace_t`): nome → porta + direitos (receive, send com contagem de
  `urefs`, send-once, conjunto, nome morto). Envios para a mesma porta ficam num nome só, como no XNU.
- `mach_msg` copia a mensagem para o kernel trocando nomes por portas, inclusive descritores de porta, de memória
  *out-of-line* (OOL) e de vetores de portas. Na recepção, os direitos entram no espaço de quem recebe, a memória
  OOL é mapeada no receptor e o *trailer* é anexado. O *audit token* do trailer leva o pid do remetente (o
  *rendezvous* do Chromium depende disso).
- Quem recebe sem mensagem bloqueia em `TH_WAITING` com `wait_pid = -7`; quem envia entrega direto no buffer da
  thread que espera. Prazos de envio e recepção são do escalonador.
- Notificações: *no-senders* (70), *send-once* (71), *dead-name* (72).

### Limites

| Limite | Valor |
|---|---|
| Mensagem (`MAX_MSG`) | 16 MiB |
| Memória OOL por mensagem (`MAX_OOL`) | 256 MiB |
| Descritores por mensagem (`MAX_ITEMS`) | 64 |
| Fila padrão de uma porta (`qlimit`) | 5 (`MACH_PORT_QLIMIT_DEFAULT`); o envio aceita até `max(16, qlimit)` |
| Trailer | 52 bytes |
| Serviços no bootstrap | 256 entradas, nome até 128 bytes |
| Tipos de exceção | 14 (`EXC_BAD_ACCESS` = 1 até `EXC_CORPSE_NOTIFY` = 13) |
| Portas de exceção por thread | tabela de 128 threads (`THEXC_MAX`) |
| Faixas de proteção registradas por processo | 8192 (`MAX_PRANGES`) |

### Concorrência

O cabeçalho de `machipc.c` diz que não há travas no arquivo porque "syscalls rodam com interrupções desligadas
num núcleo só". Hoje isso continua valendo **por causa da trava grande**: as syscalls 80..95 não estão no caminho
rápido, então só um núcleo por vez entra em `machipc.c` ([smp.md](smp.md)). Quem tirar Mach IPC da trava grande
precisa adicionar travas aqui.

### Bootstrap e `launchd`

Todo processo tem o direito de envio do bootstrap no nome fixo `0x303` (`BOOTSTRAP_NAME`); o filho herda o do pai
ou a porta dada em `posix_spawnattr_setspecialport_np` (`machipc_spawn`). O registro é global (`bs_reg[256]`):
`CHECK_IN`, `LOOK_UP`, `REGISTER` e `RESERVE`. `MACH_BS_RESERVE` é o que o `launchd` do mOS (`userland/init.c`,
[../../servicos.md](../../servicos.md)) usa para ativação sob demanda: o nome fica reservado e, quando o daemon sai,
o direito de receber volta para quem reservou (`bs_give_back`). `machipc_post_service` deixa o próprio kernel
mandar uma mensagem para um serviço registrado (fila de até 64).

### Exceções Mach e outra task

`machipc_raise` é chamado por `proc_fault_` antes de virar sinal ([processos-e-escalonador.md](processos-e-escalonador.md)).
Ele procura a porta de exceção da thread e depois a da task, monta a mensagem no comportamento pedido
(`DEFAULT`, `STATE`, `STATE_IDENTITY`; códigos de 64 bits com `MACH_EXCEPTION_CODES`, ids 2401/2405 + sabor), cria
uma porta `KP_EXCREPLY` e deixa a thread em `wait_pid = -13`. A resposta (`exc_reply`, id + 100) decide se a thread
continua (com o estado talvez alterado) ou se o processo morre. Uma morte por sinal fatal vira primeiro `EXC_CRASH`
(10) para a porta da task: é o que o crashpad de todo app Electron escuta.

Com a porta `KP_TASK` de outro processo, `SYS_MACH_VM` oferece `TASK_RW` (ler e escrever a memória dele),
`TASK_REGION`, `TASK_PID`, `TASK_THREADS`, `TASK_SUSPEND`, `THREAD_CTL` (os `thread_get_state`/`set_state`/
`suspend` de [processos-e-escalonador.md](processos-e-escalonador.md#controle-de-threads-sys_threadctl-60)) e
`EXC_SET`/`EXC_GET`.

O processo também guarda faixas de proteção "registradas" (`prange`), usadas só para `mach_vm_region` responder como
o macOS. Elas não mudam a PTE.

## Sinais POSIX

### Numeração

O kernel usa uma numeração própria, igual à do macOS para os sinais de terminal, e o libSystem converte o resto:

| Sinal | Kernel | Sinal | Kernel |
|---|---|---|---|
| `SIGHUP` | 1 | `SIGCHLD` | 17 |
| `SIGINT` | 2 | `SIGTSTP` | 18 |
| `SIGQUIT` | 3 | `SIGCONT` | 19 |
| `SIGILL` | 4 | `SIGSTOP` | 20 |
| `SIGTRAP` | 5 | `SIGTTIN` / `SIGTTOU` | 21 / 22 |
| `SIGABRT` | 6 | `SIGIO` | 23 |
| `SIGFPE` | 8 | `SIGWINCH` | 28 |
| `SIGKILL` | 9 | `SIGINFO` | 29 |
| `SIGUSR1` / `SIGUSR2` | 10 / 12 | `SIGBUS` | 30 |
| `SIGSEGV` | 11 | `SIGSYS` | 31 |
| `SIGPIPE`, `SIGALRM`, `SIGTERM`, `SIGURG` | 13, 14, 15, 16 | total | 32 (`MOS_NSIG`) |

O libSystem troca `USR1/USR2/CHLD/STOP/BUS/SYS` para os números do Darwin (bijeção em `userland/libsystem/libc.c`).

### Onde fica cada parte do estado

- **Por processo**: tratador, `sa_mask`, `sa_flags`, trampolim (`_sigtramp`) e *restorer* de cada sinal; pendentes de
  `kill()`.
- **Por thread**: máscara, pendentes (faltas e `pthread_kill`), `sigaltstack`.
- Máscaras e pendentes são bitmaps de 32 bits. `SIGKILL` e `SIGSTOP` não podem ser bloqueados (`SIG_UNBLOCKABLE`).

### Entrega

```mermaid
flowchart TD
    A["sig_post: marca pendente; acorda espera interrompível com -EINTR"] --> B["volta ao ring 3: fim de syscall, de tique ou de falta"]
    B --> C["proc_signal_check"]
    C --> D{"sinal pronto e não bloqueado?<br/>os da thread primeiro"}
    D -->|"ignorado"| C
    D -->|"STOP/TSTP/TTIN/TTOU sem tratador"| E["proc_stop: o processo para"]
    D -->|"sem tratador"| F["EXC_CRASH se houver porta; senão ação padrão: encerra"]
    D -->|"com tratador"| G["sig_deliver: quadro Darwin na pilha, rip = trampolim"]
    D -->|"nenhum"| H["refaz a syscall interrompida (sem EINTR à toa)"]
```

`sig_deliver` monta na pilha do usuário (ou na `sigaltstack`, com `SA_ONSTACK`), 128 bytes abaixo do `rsp` por causa
da *red zone*, um quadro com `siginfo` (104 bytes), `ucontext` (56) e `mcontext` (712), no layout do Darwin x86-64
(conferido por `_Static_assert`). Com XSAVE, os 320 bytes da parte AVX vão depois do `mcontext`, para o tratador não
estragar os YMM do código interrompido. O quadro é marcado com `"mOSSIGNL"`. Com trampolim, `rip` vai para
`_sigtramp(handler, estilo, sinal, siginfo*, ucontext*)`; sem, direto para o tratador, voltando pelo *restorer*.
Se a pilha não comporta o quadro, o processo morre com `SIGSEGV`, como no macOS.

Esperas interrompíveis (sleep, pipe, terminal, wait, futex, `sigsuspend`, `sigwait`) acordam com `-EINTR`. Se a
ação tem `SA_RESTART` e a syscall é refazível, ela é refeita: `rip` recua 2 bytes e `rax` volta a ser o número.
Esperas Mach e o *join* de thread não são interrompidos: o sinal fica pendente.

### Faltas viram sinais (`sig_fault`)

| Exceção | Sinal |
|---|---|
| #PF em página ausente, ou fora da região de usuário | `SIGSEGV` (`SEGV_MAPERR`) |
| #PF por proteção dentro da região de usuário | `SIGBUS` (`BUS_ADRERR`), como o macOS |
| #UD (6) | `SIGILL` (`ILL_ILLOPC`) |
| #DE (0) | `SIGFPE` (`FPE_INTDIV`) |
| #MF (16), #XM (19) | `SIGFPE` (`FPE_FLTINV`) |
| #AC (17) | `SIGBUS` (`BUS_ADRALN`) |
| `int3` (chega como #GP no ring 3, `rip` avança 1), #DB (1), #BP (3) | `SIGTRAP` (`TRAP_BRKPT`) |
| outro #GP (endereço não canônico, instrução privilegiada) | `SIGSEGV` |

Uma falta dentro da área de mmap, abaixo do cursor, loga até 10 avisos com o endereço; com
`/Sistema/Biblioteca/despejar-falta` presente, os dois primeiros incluem registradores e 128 bytes de cada ponteiro.

### Parada, continuação e filhos

`SIGSTOP`/`SIGTSTP`/`SIGTTIN`/`SIGTTOU` sem tratador param o processo inteiro (`proc_stop`); `SIGCONT` o continua.
O status de parada é `(sinal << 8) | 0x7F`, e `waitpid` com `WUNTRACED`/`WCONTINUED` o informa. Ao terminar, o pai
recebe `SIGCHLD` com `CLD_EXITED` ou `CLD_KILLED`, pid e status; sem tratador o sinal é descartado sem acordar
ninguém com `EINTR`.

O que falta, segundo [../../sinais.md](../../sinais.md): fila de sinais (`sigqueue`), `ITIMER_VIRTUAL`/`ITIMER_PROF` e
`SA_NOCLDWAIT`.

## Pseudoterminais (`pty.c`, `SYS_TTY`)

O mestre é aberto por `SYS_OPEN("/dev/ptmx")` e o escravo é `/dev/ttysNNN`, como no macOS; o libSystem implementa
`posix_openpt`/`grantpt`/`unlockpt`/`ptsname` por cima. Até 64 pares simultâneos (`MOS_PTY_MAX`, `ttys000..063`);
linha canônica de até 1024 bytes (`MAX_CANON`).

```text
mestre --write--> disciplina de linha --> fila de entrada --read--> escravo
mestre <--read--- fila de saída <--- OPOST/ONLCR <---write--------- escravo   (e o eco da entrada)
```

A disciplina de linha cobre o subconjunto que shells e editores usam: `ICANON` com `ERASE`/`KILL`/`WERASE`/
`REPRINT`/`LNEXT`/`EOF`/`EOL`; ecos `ECHO`/`ECHOE`/`ECHOK`/`ECHOKE`/`ECHOCTL`/`ECHONL`; `ISIG` (INTR, QUIT e SUSP
viram sinais para o grupo em primeiro plano); `ICRNL`/`INLCR`/`IGNCR`/`ISTRIP`; `IXON`/`IXANY`; `IMAXBEL`; `IUTF8`
(apagar remove o caractere UTF-8 inteiro); `OPOST`/`ONLCR`/`OCRNL`; `VMIN`/`VTIME` no modo não canônico. A
`struct termios` e os números de `ioctl` são os do macOS. **Não há** modo pacote (`TIOCPKT`).

Sessões e grupos: leitura do escravo por um grupo em segundo plano gera `SIGTTIN`; escrita com `TOSTOP` gera
`SIGTTOU`. Fechar o último mestre manda `SIGHUP` ao líder e ao grupo em frente; o escravo passa a ler fim de arquivo
e a escrita dá `EIO`. Fechar o último escravo faz o mestre ler fim de arquivo. Quem espera fica em `wait_pid = -9`
(ou dorme com prazo no `VTIME`).

## Estado de teste

| Item | Evidência |
|---|---|
| Sinais POSIX (tratadores, máscaras, `sigsuspend`, `sigaltstack`, `EINTR`/`SA_RESTART`) | `sinaisteste` (Mach-O, `userland/tests-signals`): TODOS OK na suíte TCG de [../../kernel-auditoria.md](../../kernel-auditoria.md) |
| SIGSTOP/SIGCONT, spawn suspenso | `parateste`: TODOS OK (mesma suíte) |
| Exceções Mach, portas de outra task/thread | `userland/tests-excports`: 18/18 na VM ([../../darwin-bsd-mach.md](../../darwin-bsd-mach.md), PR #390) |
| Nomes de portas (`MACH_OP_NAMES`) | [tools/machports_host.c](../../../tools/machports_host.c): 15/15 no host |
| Mach IPC em geral | `userland/machtest.c` e os testes Mach-O `tests-machtraps`, `tests-machsem`; sem resultado registrado nos docs desta área |
| Pseudoterminais | `userland/tests-pty` existe; `tools/ptytest.c` cai com SIGSEGV também na main ([../../nucleo-plano.md](../../nucleo-plano.md): "harness do terminal, não do núcleo"). O autoteste do shell (`sh_test` em `process.c`, que digita num terminal) falha em trechos sob TCG por prazo de relógio |
| fileport, fd compartilhado do vfork | [tools/resto_host.c](../../../tools/resto_host.c) |
