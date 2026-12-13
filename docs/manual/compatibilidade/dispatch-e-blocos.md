# libdispatch, blocos e as primitivas de `os/`

## Blocos

Os blocos de C e ObjC (`^{ ... }`) estão em [objc.c](../../../userland/libsystem/objc.c): `_NSConcreteStackBlock`, `_NSConcreteGlobalBlock`, `_NSConcreteMallocBlock`, `_Block_copy`, `_Block_release`, `_Block_object_assign` e `_Block_object_dispose`. Um bloco no heap não tem o cabeçalho de objeto do runtime: a contagem é a do próprio bloco (nos `flags`), e `objc_retain` sobre um bloco chama `_Block_copy`. Teste de host: [tools/blocks_hosttest.c](../../../tools/blocks_hosttest.c).

## libdispatch

Implementação própria em C, não a libdispatch da Apple.

| Arquivo | Conteúdo |
|---|---|
| [dispatch.c](../../../userland/libsystem/dispatch.c) | Filas, pool de threads, grupos, semáforos, `dispatch_after`, fila principal |
| [dispatch_source.c](../../../userland/libsystem/dispatch_source.c) | `dispatch_source_*` |
| [dispatch_data.c](../../../userland/libsystem/dispatch_data.c) | `dispatch_data_*` |
| [dispatch_io.c](../../../userland/libsystem/dispatch_io.c) | `dispatch_io_*` |
| [dispatch_block.c](../../../userland/libsystem/dispatch_block.c) | `dispatch_block_create` com flags, `wait`, `notify`, `cancel` |

### Modelo

```mermaid
flowchart LR
    Q1["fila serial / concorrente / workloop"] -->|"envelope"| R["12 filas raiz<br/>6 QoS × (normal, overcommit)"]
    R --> P["pool de threads<br/>até ncpu (mínimo 2)"]
    M["monitor (a cada 50 ms)"] -.->|"fila parada: +1 thread<br/>até 255"| P
    MQ["fila principal"] --> RL["thread principal<br/>(CFRunLoop ou dispatch_main)"]
    T["thread de timer"] --> R
```

- **Filas raiz:** 6 classes de QoS (user-interactive, user-initiated, default, utility, background, maintenance), cada uma normal e overcommit, com os nomes da Apple (`com.apple.root.default-qos` etc.).
- **Pool:** cresce sob demanda até o número de CPUs (no mínimo 2). Acima disso, o monitor, que roda a cada 50 ms, cria mais uma thread quando há trabalho esperando e nada andou (as threads estão bloqueadas), até `DP_MAX_THREADS` = 255. Uma thread ociosa por 5 s sai.
- **Filas comuns:** lista FIFO com largura (1 na serial, ilimitada na concorrente). Respeita a hierarquia de `dispatch_set_target_queue` e as barreiras.
- **`dispatch_sync`:** caminho rápido quando a fila está livre; senão, um item de espera ocupa o lugar e o bloco roda na thread de quem chamou.
- **Fila principal:** drenada pela thread principal, pelo `CFRunLoop` ([cfrunloop.c](../../../userland/libsystem/cfrunloop.c)) ou por `dispatch_main`. A integração com o run loop é uma porta Mach: o envio de trabalho manda uma mensagem vazia para ela (uma pendente por vez), e o run loop chama `_dispatch_main_queue_callback_4CF`.
- **Timer:** uma thread com a lista de prazos (`dispatch_after`, fontes de timer, monitor do pool).

### Fontes

Tipos: `DATA_ADD`, `DATA_OR`, `DATA_REPLACE`, `TIMER`, `READ`, `WRITE`, `PROC`, `SIGNAL`, `VNODE`, `MACH_RECV`, `MACH_SEND` e `MEMORYPRESSURE` (nível do kernel via `SYS_VMCTL`). As que dependem de estado do sistema (descritor, processo, sinal, arquivo, porta) são vigiadas por uma thread monitora **por consulta**, com intervalo de 1 ms quando houve evento, crescendo até 20 ms sem eventos. `READ`/`WRITE` são de nível, como no kqueue. O ciclo de vida é o do macOS: criada inativa, `dispatch_activate`/`resume` liga, `cancel` roda o cancel handler uma vez.

### Objetos

Os objetos de dispatch são instâncias das classes `OS_dispatch_queue_main`, `OS_dispatch_queue_serial`, `OS_dispatch_group`, `OS_dispatch_source` etc., então `objc_retain`/ARC funcionam neles, e o Swift os reconhece ([swiftobjc.c](../../../userland/libsystem/swiftobjc.c)).

## `os/`: travas, log e objetos

- **`os_unfair_lock`, `os_unfair_recursive_lock`, `os_sync_wait_on_address`** ([oslock.c](../../../userland/libsystem/oslock.c)), sobre o futex do kernel. Sem disputa, travar e destravar não entram no kernel. Destravar sem ser o dono, ou travar de novo pela mesma thread, aborta, como o "BUG IN CLIENT OF LIBPLATFORM" do macOS.
- **`os_log`, `syslog`, `asl`** ([oslog.c](../../../userland/libsystem/oslog.c)): decodificam o buffer que o compilador monta, refazem o printf (as anotações `%{public}`/`%{private}` saem; o mOS não esconde dados privados) e mandam ao `logd` por Mach. Níveis gravados: padrão, info, erro e falha; debug não. `OS_ACTIVITY_MODE=disable` desliga.
- **`os_retain`/`os_release`** ([darwin.c](../../../userland/libsystem/darwin.c)): **não fazem nada** (devolvem o objeto). Os objetos de dispatch e XPC têm a própria contagem e são liberados pelos seus `*_release` ou pelo ARC.

## Testado onde

| Teste | Onde | Resultado registrado |
|---|---|---|
| [tools/dispatch_hosttest.c](../../../tools/dispatch_hosttest.c) | host | 41/41 ([../../swift-runtime-frente.md](../../swift-runtime-frente.md)); o fonte de 13/12/2026 tem 48 `CHECK`, então o placar registrado é anterior a testes novos |
| [tools/blocks_hosttest.c](../../../tools/blocks_hosttest.c) | host | 3/3 ([../../swift-runtime-frente.md](../../swift-runtime-frente.md)) |
| `oslock` | host | 9/9 ([../../darwin-bsd-mach.md](../../darwin-bsd-mach.md)) |
| `tests-dispatch` | QEMU | 19/19 ([../../swift-objc-runtime.md](../../swift-objc-runtime.md)) |
| `dispatchteste` | VM | 30/30 ([../../kernel-auditoria.md](../../kernel-auditoria.md)) |

## O que não existe ou é parcial

- Fontes de dispatch por eventos do kernel: tudo é por consulta (latência de 1 a 20 ms).
- `os_retain`/`os_release` reais.
- O executor do Swift Concurrency não usa esta libdispatch (veja [runtime-swift.md](runtime-swift.md)).
