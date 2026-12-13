# Arquitetura do tradutor

[← índice](README.md)

## O processo inteiro é arm64

O tradutor faz o papel inverso do Rosetta 2: roda código arm64 num x86_64. A decisão central é que **não há mistura
de arquiteturas dentro de um processo**. O app, as dylibs dele e o libSystem são todos arm64. O código x86_64 do
processo é só o runtime (`a64rt.mos`) e o código que o JIT gera.

A razão está em [docs/tradutor-arm64.md](../../tradutor-arm64.md), "Por que o processo inteiro é arm64". Chamar o
libSystem x86_64 a partir de código arm64 exigiria converter a convenção de chamada sem conhecer a assinatura. O PCS
da Apple e o System V divergem em variádicos, HFA, `long double`, retorno indireto (`x8` contra `rdi` oculto) e em
callbacks, IMPs e blocks que voltam do lado nativo. O ARM64EC do Windows resolve isso com thunks gerados pelo
compilador. Aqui não há compilador no meio, então cada biblioteca que o mOS instala ganha uma fatia arm64
([libsystem-arm64-e-universais.md](libsystem-arm64-e-universais.md)).

Consequência prática: um símbolo que falta no libSystem arm64 é um problema do libSystem arm64, não do tradutor.
E toda biblioteca nova do sistema precisa sair universal.

## Peças

```mermaid
flowchart LR
    subgraph guest["memória do processo (endereço do guest = endereço do host)"]
        APP["app arm64 + dylibs arm64<br/>(Mach-O, IMAGE_BASE = USER_BASE + 64 MiB)"]
        LS["libSystem arm64<br/>(ELF AArch64 static-pie,<br/>LIBSYSTEM_BASE = USER_BASE + 1 MiB)"]
    end
    subgraph host["a64rt.mos (ELF x86_64, A64RT_BASE)"]
        RT["runtime: rt.c, sig.c, writes.c, start.S, libc.c"]
        ENG["motor: engine.c"]
        INT["interpretador: interp*.c, a64_fp.c"]
        JIT["JIT: jit_core.c, jit_tr.c, jit_simd.h, jit_atom.h, jit_x86.h"]
        XM["monitor exclusivo: a64_xmon.c"]
    end
    K["kernel do mOS<br/>int 0x80"]
    APP -- "chama" --> LS
    LS -- "svc #0x4d4f" --> RT
    RT --> ENG
    ENG --> INT
    ENG --> JIT
    JIT -- "fallback / chamada leve" --> INT
    INT --> XM
    JIT --> XM
    RT -- "int 0x80" --> K
    K -- "macho.c monta o processo" --> RT
```

| Diretório / arquivo | Papel |
|---|---|
| [userland/a64/a64.h](../../../userland/a64/a64.h) | Contrato: `a64_cpu`, códigos `A64_EXIT_*`, regra de reinício, API das primitivas de FP, serviços do hospedeiro, ganchos do JIT, `A64_FEATURES` |
| [userland/a64/a64_mem.h](../../../userland/a64/a64_mem.h) | Loads e stores do guest como ponteiro do host; todo store avisa o monitor exclusivo |
| [userland/a64/engine.c](../../../userland/a64/engine.c) | `a64_run` escolhe o motor; `a64_invalidate` invalida também a outra vista de um `vm_remap` |
| [userland/a64/interp.c](../../../userland/a64/interp.c) | Laço do interpretador e decodificação pelo `op0` (bits 28:25) |
| `interp_int.c`, `interp_int_br.c`, `interp_int_ls.c` | Inteiros, desvios e sistema, loads/stores inteiros |
| `interp_fp.c`, `a64_fp.c` | FP escalar e as primitivas `a64_fp_*` em software |
| `interp_simd*.c` | AdvSIMD e criptografia |
| `jit_core.c`, `jit_tr.c`, `jit_simd.h`, `jit_atom.h`, `jit_x86.h`, `jit.h` | JIT: cache, despachante, tradução, emissão SSE/AVX, atômicos, codificador x86 |
| [userland/a64/jit_share.c](../../../userland/a64/jit_share.c) | Cache de blocos compartilhado entre processos (ver [jit.md](jit.md#cache-compartilhado-entre-processos)) |
| [userland/a64/a64_xmon.c](../../../userland/a64/a64_xmon.c) | Monitor exclusivo por época |
| [userland/a64rt/a64rt_abi.h](../../../userland/a64rt/a64rt_abi.h) | Contrato kernel ↔ runtime ↔ libSystem arm64: endereços, `a64rt_boot_t`, syscalls `0x4D00..`, layout do `ucontext` arm64, ESR, sysctl |
| [userland/a64rt/rt.c](../../../userland/a64rt/rt.c) | Partida, threads, laço por thread, ponte de syscalls, `MAP_JIT` |
| [userland/a64rt/sig.c](../../../userland/a64rt/sig.c) | Sinais: tratadores do host, quadro arm64 do Darwin, faltas |
| [userland/a64rt/writes.c](../../../userland/a64rt/writes.c) | O que cada syscall escreve na memória do guest (para invalidar traduções) |
| [userland/a64rt/start.S](../../../userland/a64rt/start.S) | `_start`, `rt_sys` (int 0x80), `rt_setjmp`, trampolim de sinal do host, entrada e saída de thread |
| [kernel/compat/macho.c](../../../kernel/compat/macho.c) | Escolha da arquitetura, fatias, fixups, `map_a64rt` |

## Mapa de memória do processo arm64

Valores de [a64rt_abi.h](../../../userland/a64rt/a64rt_abi.h), [kernel/include/proc.h](../../../kernel/include/proc.h)
e do topo de `macho.c`.

| Endereço | O quê |
|---|---|
| `USER_BASE` = `0x400000000000` | Início da área de usuário |
| `0x400000100000` (`LIBSYSTEM_BASE`) | libSystem arm64 (até 63 MiB) |
| `0x400004000000` (`IMAGE_BASE`) | Executável e dylibs Mach-O arm64, stubs |
| `USER_STACK_TOP` = `0x400040000000` | Topo da pilha principal do guest (argv, envp, apple, bloco `cx_start_t`) |
| `A64RT_BASE` = `0x400041000000` | `a64rt.mos` e a pilha do host da thread principal (`A64RT_SPAN_MAX` = 48 MiB) |
| `0x400044000000` (`A64RT_JIT_SHARE`, `JIT_SHARE_VA`) | 64 KiB compartilhados entre processos, NX: tabela do cache de blocos |
| `USER_MMAP_BASE` = `USER_BASE + 4 GiB` | Arena do `mmap`: heap do guest, cache de código do JIT, pilhas do host das outras threads |

O runtime e o guest dividem o mesmo espaço de endereços. Nada impede o guest de escrever na memória do runtime; o
tradutor não é uma caixa de areia.

## Partida

1. `choose_arch` em `macho.c` decide a arquitetura: x86_64 sempre que houver essa fatia; arm64 quando só há arm64 ou
   arm64e, ou quando o processo pede (`MOS_ARCH=arm64` no ambiente do spawn, ou o arquivo
   `/Sistema/Biblioteca/a64/preferir-arm64`).
2. Com `ls_cur = 1`, o carregador usa o libSystem arm64 do disco (`A64RT_LIBSYSTEM`), escolhe as fatias arm64 do
   executável e das dylibs e monta o processo como faria com um x86_64. As diferenças do arm64 estão em
   [memoria-e-pagina-16k.md](memoria-e-pagina-16k.md) (extensão dos segmentos) e no tratamento de chained fixups
   arm64e (ponteiros autenticados viram ponteiros puros, porque o PAC do tradutor é a identidade).
3. `map_a64rt` lê `/Sistema/Biblioteca/a64/a64rt.mos` (uma vez por boot, guardado em `rt_db`), mapeia em
   `A64RT_BASE`, reserva a pilha do host de `A64RT_HSTACK` = 1 MiB alinhada ao próprio tamanho e grava o
   `a64rt_boot_t` no topo dela. Os bits de `flags` vêm de `MOS_ARCH` forçado, de `/Sistema/Biblioteca/a64/depurar`
   e de `/Sistema/Biblioteca/a64/interpretador`.
4. A thread entra em `_start` com `rdi = a64rt_boot_t*`. `rt_main` liga o cache compartilhado se a página em
   `JIT_SHARE_VA` tiver o número mágico, inicializa a `rt_thread_t` na base da pilha do host, escolhe o motor
   (flags do boot e `MOS_A64_ENGINE=interp|jit` no `envp` do guest), instala os sinais e entra no `cx_start` do
   libSystem arm64 com `x0 = cx_start_t*`, `sp` alinhado a 16 e `lr = 0`.

## A thread do runtime

Cada thread guest tem uma pilha do host de 1 MiB alinhada a 1 MiB. Na base dela fica a `rt_thread_t`
([rt.h](../../../userland/a64rt/rt.h)): número mágico `"A64TREAD"`, ponteiro para si mesma, o `a64_cpu` e o estado de
sinais, faltas e `MAP_JIT`. Qualquer código do runtime acha a sua thread com `rsp & ~(1 MiB - 1)` (`rt_self`). Isso
vale também dentro do tratador de sinal e no monitor exclusivo, que não tem TLS de C no freestanding. O kernel usa o
mesmo truque na troca de contexto para derrubar a reserva exclusiva (offsets 860 e 960 a partir da base, conferidos
por `_Static_assert` em `a64_xmon.c`).

`rt_run_thread` é o laço de cada thread:

```mermaid
flowchart TD
    A["topo do laço"] --> B{"sinal pendente?"}
    B -- sim --> C["rt_sig_deliver_pending:<br/>monta o quadro arm64 e desvia o pc"]
    B -- não --> D["rt_setjmp(T->jb)"]
    C --> D
    D -- "voltou por longjmp<br/>(falta no interpretador)" --> E["rt_sig_raise_sync"]
    E --> A
    D -- "0" --> F["a64_run(c, rt_engine)"]
    F --> G{"saída"}
    G -- "fault_pending<br/>(falta no JIT)" --> E
    G -- SVC --> H["derruba a reserva;<br/>imm == 0x4d4f ? mos_svc : darwin_svc"]
    G -- "BRK / UDF / HLT / HVC / FAULT" --> I["rt_sig_from_motor"]
    G -- ICACHE --> J["a64_invalidate(linha de 64 B)"]
    G -- YIELD --> K["SYS_YIELD"]
    G -- STOP --> A
    H --> A
    I --> A
    J --> A
    K --> A
```

## O contrato de `a64.h`

Leia o arquivo inteiro antes de mexer. Os pontos que mais pegam quem chega:

- **`a64_cpu`** tem layout fixo: `x[0..30]`, `x[31]` = SP, `pc` no offset 256, `nzcv` em 264, `v[32]` alinhado a 16.
  O registrador 31 é ZR ou SP conforme a instrução: use `a64_xr`/`a64_xw` (ZR) e `a64_xsp` (SP).
- **`reserved[16]`** é dividido: `[8..11]` são do monitor exclusivo (geração de preempção, slot, época, gate);
  `[12]` pilha de retorno do JIT, `[13]` cache de saltos, `[14]` NZCV no formato x86 enquanto o JIT roda, `[15]`
  pedido de parada (32 bits baixos do runtime, 32 altos do JIT).
- **Códigos de saída**: `A64_NEXT` (pc += 4), `A64_BRANCH` (pc já gravado), `A64_EXIT_SVC` (pc já na seguinte, como o
  `ELR_EL1`), `BRK`/`UDF`/`HLT` (pc **na** instrução), `FAULT` (`exit_info` = endereço), `ICACHE`, `YIELD`, `STOP`.
- **Regra de reinício**: nenhuma instrução altera estado arquitetural antes do último acesso à memória que pode
  falhar. STP, ST1..ST4 e afins podem ter escrito parte da memória, mas registradores e writeback de base só mudam
  depois de todos os acessos. É o que permite entregar SIGSEGV com o `pc` exato e retomar a instrução depois.
- **Instrução desconhecida é `A64_EXIT_UDF`**, nunca NOP. A exceção são os HINTs não alocados, que o ARM ARM manda
  executar como NOP.
- **Mudanças**: só acrescentar (campos no fim das structs, funções novas). Mudar o significado de algo existente
  exige combinar com quem mexe nas outras partes.

## Build

O `a64rt.mos` sai de [tools/build.sh](../../../tools/build.sh) (seção `==> a64rt`): todos os `.c` e `.S` de
`userland/a64` e `userland/a64rt`, com `zig cc -target x86_64-freestanding-none -O2 -mcx16 -DA64_RUNTIME_MOS
-DA64_HAVE_JIT`, `--image-base=0x400041000000` e entrada `_start`. Vai para `/Sistema/Biblioteca/a64/a64rt.mos` na
ESP. `-DA64_RUNTIME_MOS` troca o TLS de C do monitor exclusivo pelo `rt_self()`; `-DA64_HAVE_JIT` liga o JIT
(sem ele, `a64_run` sempre interpreta). No Windows, `tools/build-a64rt.ps1` faz o mesmo.

O `build.sh` não roda os testes de host do tradutor. Eles têm scripts próprios ([testes-e-oraculo.md](testes-e-oraculo.md)).
