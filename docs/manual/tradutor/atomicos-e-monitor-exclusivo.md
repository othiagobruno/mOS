# Atômicos, barreiras e o monitor exclusivo

[← índice](README.md)

O ARM tem um modelo de memória fraco; o x86 é TSO. Traduzir para um modelo mais forte é seguro, desde que a única
reordenação que o x86 faz (um store seguido de um load de outro endereço) seja impedida onde o ARM a proíbe. O
problema difícil é outro: LDXR/STXR não podem virar um compare-exchange do valor.

Arquivos: [a64_xmon.h](../../../userland/a64/a64_xmon.h), [a64_xmon.c](../../../userland/a64/a64_xmon.c),
[a64_mem.h](../../../userland/a64/a64_mem.h), [interp_int_ls.c](../../../userland/a64/interp_int_ls.c),
[jit_atom.h](../../../userland/a64/jit_atom.h), e o gancho do kernel em
[kernel/proc/sched.c](../../../kernel/proc/sched.c) (`a64_xmon_on_switch`).

## Barreiras sobre o TSO

| A64 | x86 | Por quê |
|---|---|---|
| Load e store normais | `mov` | O TSO já ordena load→load, store→store e load→store |
| LDAR, LDAPR, LDAPUR, LDLAR | `mov` | Todo load do x86 já é acquire |
| STLR, STLUR, STLLR | `mov` + `mfence` | Release já vem de graça; o `mfence` dá a ordem RCsc com um LDAR posterior (`a64_fence_full`) |
| DMB/DSB com `(CRm & 3) == 3` (SY, ISH, NSH, OSH) | `mfence` | Única barreira que precisa impedir store→load |
| DMB/DSB LD ou ST | barreira só do compilador | Já garantido pelo TSO |
| ISB | barreira só do compilador | A sincronização de contexto que importa (código novo) é feita pela invalidação do JIT |
| SSBB, PSSBB, SB | `lfence` | Barreira de especulação |
| DSB nXS | UDF | FEAT_XS não é anunciado |

## Atomicidade e alinhamento (FEAT_LSE2)

O mOS segue o `SCTLR_EL1` do XNU: A = 0, SA0 = 1, nAA = 0 (comentário no topo de `interp_int_ls.c`).

- Load e store normais aceitam qualquer alinhamento.
- Exclusivos, atômicos LSE e acquire/release só dão `A64_EXIT_FAULT` (SIGBUS) se o acesso atravessa um bloco alinhado
  de 16 bytes.
- Um acesso dentro de um bloco de 16 bytes vira um único acesso do x86. LDP/STP/LDXP/STXP de 2×64 bits alinhados a 16
  usam `movdqa` (atômico em CPUs x86 com AVX) e `cmpxchg16b`.
- `LDR Q` não é atômico como um todo: só por 64 bits.

## LSE e CAS

Nativos no JIT ([jit_atom.h](../../../userland/a64/jit_atom.h)) e implementados com `__atomic` no interpretador:

| A64 | x86 |
|---|---|
| CAS, CASA, CASL, CASAL (B/H/W/X) | `lock cmpxchg` |
| CASP | `lock cmpxchg16b` |
| LDADD | `lock xadd` |
| SWP | `xchg` |
| LDCLR, LDEOR, LDSET, LDSMAX, LDSMIN, LDUMAX, LDUMIN | laço de `lock cmpxchg` |

No x86 toda operação `lock` já é uma barreira completa, então as variantes A/L/AL não precisam de nada a mais. Todos os
stores dessas operações avisam o monitor exclusivo.

## O monitor exclusivo

### Por que não um CAS

Se o STXR fosse "compare-exchange com o valor lido pelo LDXR", a sequência A→B→A feita por outra thread, ou um `STR` do
mesmo valor, faria o STXR passar. O ARM exige que ele falhe. Código real depende disso (contadores de geração, filas
lock-free com ABA).

### Época por reserva

Cada thread tem um **gate** (uma de `A64_XMON_MAX` = 4096 entradas de uma tabela global). Cada reserva tem uma **época**
que só cresce. Qualquer store que sobreponha os bytes reservados incrementa a época. O STXR só grava se a época que o
LDXR viu continua a mesma.

- O grânulo é o intervalo exato de bytes, não a linha de 64 bytes do ERG. Dois exclusivos em palavras diferentes não
  compartilham época e não entram em livelock.
- Falha espúria continua permitida (o ARM permite). Sucesso falso, não.

### Os campos

Em `a64_cpu.reserved` ([a64_xmon.h](../../../userland/a64/a64_xmon.h)):

| Índice | Conteúdo |
|---|---|
| `reserved[8]` | Geração de preempção: o kernel soma 1 ao trocar de contexto |
| `reserved[9]` | Índice do gate + 1 (0 = nenhum) |
| `reserved[10]` | Época observada pelo LDXR |
| `reserved[11]` | Ponteiro do gate |

Mais `excl_valid`, `excl_addr`, `excl_size`, `excl_val[2]` no próprio `a64_cpu`.

### Caminhos

```mermaid
sequenceDiagram
    participant A as Thread A (LDXR/STXR)
    participant T as Tabela de gates (trava de ticket)
    participant B as Thread B (STR comum)
    A->>T: LDXR: arma a reserva, guarda a época, a64_xmon_live++
    A->>T: espera inflight == 0 em todos os gates (wait_quiet)
    A->>A: lê a memória
    B->>B: a64_xmon_note: inflight = 1 no próprio gate
    B->>T: a64_xmon_live != 0: bump (época++ nas reservas que sobrepõem)
    B->>B: store, inflight = 0
    A->>T: STXR: com a trava, confere época, geração e endereço
    T-->>A: época mudou: status 1 (falhou)
```

- **Store comum, caminho rápido**: dois stores no gate da própria thread (`addr`/`len`, `inflight` = 1) e um load de
  `a64_xmon_live`. Se nenhuma reserva está armada no processo, não há mais nada; no TSO esse store não ultrapassa o
  load seguinte, então não há `mfence`.
- **LDXR**: arma a reserva com a trava, solta, espera não haver store em voo (`inflight` = 0) e só então lê. Confere a
  geração de preempção antes de publicar `excl_valid`.
- **STXR**: toca a página antes de pegar a trava (uma falta com a trava segurada travaria o processo), confere tudo com
  a trava e só então grava. O store do STXR é o único acesso a dado do guest feito com a trava; o resto do monitor só
  protege a tabela.
- **Reentrada**: se a mesma thread entra de novo por sinal ou falta, a trava é solta (um `longjmp` deixaria o ticket
  preso).

### Quando a reserva cai

| Evento | Onde |
|---|---|
| SVC | `rt.c`, `a64_xmon_invalidate` antes de tratar |
| BRK, UDF, FAULT | `rt.c` |
| Entrega e retorno de sinal | `sig.c`, linhas 96 e 202 |
| fork (nos dois lados) | `rt.c`, `a64_xmon_fork_child` e `a64_xmon_invalidate` |
| Troca de contexto | Kernel: `a64_xmon_on_switch` zera `excl_valid` (offset 860 a partir da base da pilha do host) e soma 1 em `reserved[8]` (offset 960). Só se a página é gravável: depois do fork ela é COW e a escrita do kernel ali era um pânico; o fork já derrubou a reserva |
| CLREX | `a64_xmon_clrex` |

O kernel reconhece a thread do runtime pelo `rsp` do usuário: `base = rsp & ~(1 MiB - 1)`, com o magic
`0x4441455254343641` ("A64TREAD") e `self == base` no início ([arquitetura.md](arquitetura.md#a-thread-do-runtime)).
Os deslocamentos são conferidos por `_Static_assert` em `a64_xmon.c`.

### Gates e fim de thread

Sem gate livre, o LDXR não arma e todo STXR falha. Até 15 nov. 2026 os gates não voltavam: depois de 4096 threads
criadas no processo, a seguinte ficava num laço LDXR/STXR sem fim. Agora `rt.c` chama `a64_xmon_release` no fim da
thread e o gate é reusado. O limite que sobra é de 4096 threads **vivas** ao mesmo tempo, o mesmo de `RT_MAX_THREADS`.

### JIT

LDXR/STXR/LDXP/STXP/CLREX e as variantes acquire/release vão sempre ao interpretador. Todo store emitido pelo JIT
chama `xmon_pre`/`xmon_post` ([jit_tr.c](../../../userland/a64/jit_tr.c), perto da linha 1249): um `cmp` em
`a64_xmon_live` e, só se houver reserva armada, uma chamada a `a64_xmon_bump`.

## Testes

| Teste | O que verifica | Resultado registrado |
|---|---|---|
| [tools/a64xmon_host.c](../../../tools/a64xmon_host.c) | 15 testes: sysctl, decodificação das barreiras, mesma thread, par, invalidação, valores LSE, fork, `test_thread_churn` (6144 threads em sequência), ABA entre threads, passagem de mensagem, contador, trava, LDADD com várias threads, JIT e JIT com várias threads | Antes da correção de 15 nov., 2058 threads falhavam e o teste travava ([tradutor-arm64.md](../../tradutor-arm64.md)) |
| [tools/a64litmus_host.c](../../../tools/a64litmus_host.c) (`tools/a64-linux.sh litmus`) | SB com STLR/LDAR, com DMB ISH e com SWPAL; MP com STLR/LDAR; SB sem barreira como controle | Linux, 500000 iterações por teste, JIT e interpretador: 0 proibidos; controle: 57285 reordenações ([tradutor-arm64-isa-jit-plano.md](../../tradutor-arm64-isa-jit-plano.md)) |
| `int_xmon` em `tools/a64tests/` | Autoverificado | Diverge do QEMU por definição: o QEMU implementa o exclusivo como CAS do valor |

### O que rodei

Em 2026-12-13, num Apple M5 Max com macOS 27.2, compilando para x86_64 com Apple clang 21.0.0 e rodando no Rosetta 2,
em `/private/tmp/claude-501/s/964979236529/scratchpad/tradutor/`:

- `a64xmon_host.c` (`clang -arch x86_64 -O2 -pthread -mcx16 -DA64_HAVE_JIT -I userland/a64 -I userland/a64rt
  tools/a64xmon_host.c userland/a64/*.c`): `a64xmon: ok`, código de saída 0, cerca de 1,2 s. Linha informativa:
  "dmb st: 139 resultados relaxados em 8000".
- `a64litmus_host.c` com 200000 iterações × 5 rodadas (1000000 por teste):

  | Motor | SB stlr/ldar | SB dmb ish | SB swpal | SB sem barreira (permitido) | MP stlr/ldar |
  |---|---|---|---|---|---|
  | JIT | 0 | 0 | 0 | 41253 | 0 |
  | Interpretador | 0 | 0 | 0 | 20587 | 0 |

  Saída `a64litmus: ok`, código 0, 2,1 s.

Ressalva: o Rosetta 2 roda o código x86 com o modo TSO do hardware Apple, não num x86 de verdade. O resultado confirma
que o tradutor não depende de nada além do TSO, mas não substitui a medida no Linux x86_64 registrada acima.
