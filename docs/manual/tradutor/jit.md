# JIT arm64 → x86_64

[← índice](README.md)

O JIT traduz blocos de instruções A64 para x86_64 e os executa no próprio processo. Ele não tem semântica própria:
o que não sabe emitir, ou o que o ARM ARM deixa em aberto, ele manda ao interpretador
([decodificador-e-interpretador.md](decodificador-e-interpretador.md)). Por isso o JIT é testado contra o
interpretador, e o interpretador contra o QEMU.

| Arquivo | Conteúdo |
|---|---|
| [jit.h](../../../userland/a64/jit.h) | Constantes, `jblk`, `jfp`, `jthr`, códigos `JX_*` |
| [jit_core.c](../../../userland/a64/jit_core.c) | Despachante, cache de blocos, encadeamento, invalidação, esvaziamento, recuperação de faltas, fork |
| [jit_tr.c](../../../userland/a64/jit_tr.c) | Tradução: coleta do traço, passadas, cache de registradores, flags, emissão |
| [jit_x86.h](../../../userland/a64/jit_x86.h) | Montador x86_64 mínimo |
| [jit_atom.h](../../../userland/a64/jit_atom.h) | CAS, CASP e LSE nativos |
| [jit_simd.h](../../../userland/a64/jit_simd.h) | AdvSIMD e FP nativos (SSE/AVX2), ver [simd-e-ponto-flutuante.md](simd-e-ponto-flutuante.md) |
| [jit_share.c](../../../userland/a64/jit_share.c), [jit_share.h](../../../userland/a64/jit_share.h) | Cache de blocos entre processos |

O motor é escolhido no `a64rt` (`A64RT_INFO_ENGINE`); a build com `-DA64_HAVE_JIT` liga o JIT. Sem ele, ou se a
inicialização falhar, `a64_jit_run` cai em `a64_interp_run`.

## Pipeline

```mermaid
flowchart TD
    D["jit_loop: pc"] --> JC{"cache de saltos da thread<br/>(4096 entradas)"}
    JC -- acerto --> RUN["J.enter(c, código)"]
    JC -- falta --> PR["jit_probe(pc)<br/>(falta de busca aqui = SIGSEGV no pc)"]
    PR --> GB["get_block (J.lock)"]
    GB --> H{"hash de blocos?"}
    H -- sim --> RUN
    H -- não --> SH{"página de arquivo RO<br/>e bloco no cache compartilhado?"}
    SH -- sim --> INS["install_shared"]
    SH -- não --> TR["jit_translate"]
    TR --> TG["trace_gather"] --> P1["passada 1: o que é nativo"] --> LV["vida das flags"] --> FX["até 4 passadas: ponto fixo<br/>do mapa de registradores (laço sem memória)"] --> EM["emissão definitiva"]
    EM --> WP["página guest perde a escrita (PTE_JWP)"]
    INS --> RUN
    WP --> RUN
    RUN --> R{"saída"}
    R -- "JX_LINK" --> LK["remenda jmp rel32 para o bloco alvo"] --> D
    R -- "JX_IND" --> D
    R -- "JX_STALE" --> ST["invalida o pc"] --> D
    R -- "ICACHE / YIELD" --> D
    R -- "SVC, BRK, UDF, FAULT, STOP..." --> OUT["volta ao runtime"]
```

## Bloco e traço

`trace_gather` em [jit_tr.c](../../../userland/a64/jit_tr.c):

- até `JIT_MAX_INSNS` = 64 instruções, todas na mesma página de 4 KiB (`JIT_PAGE` = 4096; o JIT acompanha páginas do
  host, não a página de 16 KiB do guest);
- o traço para em qualquer desvio (B, B.cond, CBZ/CBNZ, TBZ/TBNZ, desvio por registrador) e nas instruções que
  terminam bloco;
- exceção: um `BL` cuja folha é "reta" (até `LEAF_MAX` = 16 instruções de processamento de dados, sem escrever X30,
  terminando em `RET`, na mesma página) entra em linha. O `BL` e o `RET` viram `KIN_IBL`/`KIN_IRET`;
- `pc` desalinhado gera um bloco de uma instrução (a busca falha).

O comentário no topo de `jit_tr.c` registra a razão das escolhas: seguir B/BLR ou o outro lado de um condicional
alongava o bloco e deixava o laço quente mais lento.

## Passadas

`jit_translate` emite o bloco várias vezes num rascunho de 64 KiB e só a última vai para o cache:

1. **Descoberta**: com as flags sempre vivas, marca quais instruções têm emissão nativa.
2. **Vida das flags**: análise para trás. Uma instrução que vai ao interpretador conta como leitura de NZCV, para o
   estado ficar exato.
3. **Ponto fixo do mapa de registradores** (até 4 iterações, só quando o traço não acessa memória): se a aresta que
   volta ao início do traço chega com o mesmo mapa guest→host com que o traço começa, ela vira um salto interno, que
   confere o pedido de parada (`reserved[15]`) e publica os registradores sujos a cada volta. Traço com memória sai pelo
   `jmp` remendado de sempre, porque o salto interno media mais lento.
4. **Emissão definitiva** na área de código.

## Dentro do bloco

| Item | Como é |
|---|---|
| Registradores do guest | X0..X30 e SP em 11 registradores do host (rbx rbp rsi rdi r8..r14), substituição LRU; os sujos são escritos de volta na saída e antes de chamar helpers |
| Temporários | rax, rcx, rdx |
| Contexto | r15 = `a64_cpu*` |
| Flags | Preguiçosas, no EFLAGS do x86 em "modo ADD" (CF = C) ou "modo SUB" (CF = !C). Vão para `reserved[14]` (formato x86, `lahf`/`seto`) só quando algo vai sobrescrever o EFLAGS e elas ainda são lidas |
| Fronteira | Na entrada, nas saídas e nas chamadas ao interpretador, todos os registradores estão em `a64_cpu` e as flags em `reserved[14]` |
| Pontos de falha (`jfp`) | Um por acesso à memória: offset no x86, `pc` guest, onde estão os registradores sujos e as flags |
| Regra de reinício | Nenhum destino é escrito antes do último acesso que pode falhar; só o último acesso carrega direto no destino |

Instruções sem emissão nativa chamam `jit_h_interp`, que converte NZCV, chama `a64_interp_exec` e converte de volta.
Instruções nativas que só precisam de um pedaço do interpretador (V, FPCR, FPSR) usam a chamada leve `jit_h_exec`, sem
conversão de NZCV.

Vão sempre ao interpretador: LDXR/STXR/LDXP/STXP e LDAXR/STLXR (monitor exclusivo), os casos CONSTRAINED UNPREDICTABLE
da tabela em [decodificador-e-interpretador.md](decodificador-e-interpretador.md#escolhas-documentadas), e o que a
passada 1 não marcou como nativo. CAS/CASP (`lock cmpxchg`, `lock cmpxchg16b`) e as operações LSE (`lock xadd`,
`xchg`, laço de `lock cmpxchg`) são nativos ([jit_atom.h](../../../userland/a64/jit_atom.h)). LDAPR vira load comum
(o x86 é TSO).

Para ver o que cai no interpretador num programa real: `A64JIT_FBSTAT=1` (harness de host) ou `MOS_A64_DEBUG=1` /
`A64RT_DIR/depurar` (no mOS, `rt.c` perto da linha 424) contam as instruções por codificação.

## Despachante, encadeamento e saídas

`jit_loop` em [jit_core.c](../../../userland/a64/jit_core.c):

- confere `reserved[15]`: os 32 bits baixos são o pedido de parada do runtime (sinal assíncrono, saída da thread),
  os 32 altos o "chute" do próprio JIT (invalidação ou esvaziamento em andamento);
- procura o `pc` no cache de saltos da thread (`JIT_JC_BITS` = 12, 4096 entradas, índice `pc >> 2`). O `pc` da entrada
  é publicado por último e conferido de novo depois de ler o ponteiro de código;
- na falta, sonda o `pc` (`jit_probe`), toma `J.lock` e chama `get_block`.

Saídas internas do código gerado:

| Código | Valor | O que o despachante faz |
|---|---|---|
| `JX_LINK` | 100 | Desvio direto ainda não ligado: acha ou traduz o alvo e remenda o `jmp rel32` do sítio. O link fica registrado em `dst->in` para ser desfeito |
| `JX_IND` | 101 | Desvio indireto que não acertou o cache de saltos inline: volta ao topo |
| `JX_STALE` | 102 | A autoconferência de uma página volátil achou bytes diferentes: invalida o `pc` |
| `JX_UNWIND` | 103 | O runtime desviou a execução para cá depois de uma falta (`a64_jit_unwind`) |
| `A64_EXIT_ICACHE` | 7 | IC IVAU: invalida a linha de 64 bytes |
| `A64_EXIT_YIELD` | 8 | `a64_host_yield` |
| demais `A64_EXIT_*` | | Volta ao runtime com NZCV convertido |

Retornos usam uma pilha de retorno por thread (`JIT_RAS_N` = 16 entradas, em `reserved[12]`); `A64JIT_NORAS=1` a
desliga no harness.

## Invalidação

```mermaid
flowchart TD
    subgraph fontes
      A["IC IVAU (EXIT_ICACHE)"]
      B["svc 0x4D01 (ICACHE_INVAL)"]
      C["munmap, mmap por cima, mprotect"]
      D["escrita do kernel na memória guest<br/>(read, recvmsg...: writes.c)"]
      E["fim da janela de escrita MAP_JIT<br/>(pthread_jit_write_protect_np(1))"]
      F["falta de escrita numa página com PTE_JWP"]
    end
    A & B & C & D & E --> INV["a64_jit_invalidate(lo, hi)<br/>J.lock + wplock"]
    INV --> KB["kill_block nos blocos que cruzam a faixa:<br/>tira do hash, zera os rel32 dos links de entrada,<br/>pc do cache de saltos de cada thread = ~0"]
    KB --> SH["jit_share_invalidate"]
    SH --> KA["barreira + kick_all<br/>(bit alto de reserved[15] em toda thread)"]
    F --> WF["a64_jit_write_fault (só wplock):<br/>devolve a escrita, marca a página pending"]
    WF --> KA2["kick_all"] --> PP["despachante: process_pending<br/>invalida a página inteira"]
    PP --> VOL{"ninval >= VOLATILE_AFTER (2)?"}
    VOL -- sim --> V["página volátil: sem PTE_JWP,<br/>cada bloco confere os próprios bytes na entrada"]
```

- `a64_jit_invalidate` é chamado pelo runtime (`a64_invalidate`). Ele mata os blocos, solta a proteção das páginas
  que ficaram sem bloco vivo e expulsa as threads do código antes de soltar `J.lock`; a thread que acordar não traduz o
  intervalo velho.
- `a64_jit_write_fault` roda dentro do handler de SIGSEGV/SIGBUS e não pode tomar `J.lock` (a falta pode vir de
  dentro do código gerado durante um esvaziamento). Ele só devolve a escrita e agenda.
- **Rede de SMC**: depois de traduzir, a página guest perde a escrita no PTE (`PTE_JWP`, bit 10, pela chamada
  `MACH_VM_JIT_WPROTECT` do kernel). Código que se reescreve sem IC IVAU é pego na primeira escrita. Se o kernel não
  tiver a operação, `wp_call` desliga a rede e vale só o IC IVAU, que é o que a arquitetura exige.
- **Páginas voláteis**: depois de `VOLATILE_AFTER` = 2 invalidações por escrita, a página não é mais protegida. O
  bloco dela começa com `emit_selfcheck`, que compara cada instrução do traço com a memória e sai com `JX_STALE` se
  algo mudou. O salto interno do laço também refaz a conferência.
- `a64_jit_has_code(addr, len)` responde sem trava, de forma conservadora, se pode haver tradução numa faixa. O runtime
  usa para decidir se uma escrita do kernel (que não passa pela proteção de página) precisa invalidar.

## W^X e MAP_JIT

O macOS em Apple Silicon dá a cada thread uma chave de escrita para páginas `MAP_JIT`
(`pthread_jit_write_protect_np`). O mOS emula isso por cima da rede de SMC:

```mermaid
flowchart LR
    subgraph guest["processo arm64"]
      MJ["mmap(MAP_JIT)"] -- "svc 0x4D05" --> JM["g_jitmap (48 faixas)"]
      VR["vm_remap da mesma memória"] -- "svc 0x4D06" --> GA["g_alias (32 pares)"]
      WPN["pthread_jit_write_protect_np(x)"] -- "svc 0x4D02" --> TW["T->jit_wp da thread"]
    end
    subgraph host["host x86_64"]
      PTE["página guest com tradução:<br/>PTE_JWP (sem escrita)"]
      CODE["arena de código do JIT:<br/>RWX, 8 MiB"]
      SHR["tabela compartilhada:<br/>JIT_SHARE_VA, RW, NX"]
    end
    W["escrita do guest"] --> PTE
    PTE -- "falta e jit_wp = 1<br/>numa faixa MAP_JIT" --> SB["SIGBUS no guest"]
    PTE -- "falta e jit_wp = 0<br/>ou fora de MAP_JIT" --> OK["devolve a escrita, anota a página;<br/>invalida ao fechar a janela"]
```

| Peça | Comportamento ([rt.c](../../../userland/a64rt/rt.c), [sig.c](../../../userland/a64rt/sig.c)) |
|---|---|
| Thread nova | Nasce com `jit_wp = 1`, como na Apple |
| `0x4D02` (JIT_WP) | Abrir a janela zera a lista de páginas sujas; fechar chama `rt_jit_publish`, que invalida as páginas anotadas (até `RT_JIT_DIRTY` = 128; além disso invalida todas as faixas MAP_JIT e apelidos) |
| `0x4D05` (MAP_JIT) | Junta a faixa em `g_jitmap`. Cheia, a faixa nova fica só com a rede PTE_JWP |
| `0x4D06` (JIT_ALIAS) | Registra o par; a proteção é aplicada às duas vistas do mesmo físico, senão a escrita pelo apelido não faltaria |
| Leitura das tabelas | seqlock, para o handler de faltas não inverter a ordem de travas com `J.lock` |
| Escrita com `jit_wp = 1` | Só falta numa página que já tem tradução. Página MAP_JIT sem tradução aceita a escrita, porque todo `mmap` do mOS é RWX. A emulação é parcial nesse ponto |

A arena de código do JIT é alocada com `rt_alloc` e é RWX ("todo mmap do mOS é leitura+escrita+execução", comentário
em `rt.c`). No Windows (harness) é `VirtualAlloc` com `PAGE_EXECUTE_READWRITE`.

## Tamanhos e esvaziamento

| Constante | Valor | Onde |
|---|---|---|
| Área de código | 8 MiB no mOS, 64 MiB no Windows (`A64_JIT_CODE_MIB`; `A64_JIT_CODE_KIB` para testar o esvaziamento) | `jit_core.c` |
| Área de dados | metade do código | idem |
| `MAX_BLKS` | código / 128 (65536 blocos com 8 MiB) | idem |
| Hash de blocos | `HASH_BITS` = 16 | idem |
| Hash de páginas | `PGH_BITS` = 14 | idem |

Quando o código ou os blocos acabam, `flush_all` liga `flush_active`, chuta todas as threads, espera cada uma sair do
código gerado (`in_jit` = 0), devolve a escrita de todas as páginas protegidas, zera as tabelas e os caches de salto e
recomeça. Não há coleta parcial.

## Faltas dentro do código gerado

1. O runtime recebe o SIGSEGV/SIGBUS do host. Se é uma escrita numa página protegida pelo JIT, resolve e retoma
   (seção anterior).
2. Senão, `a64_jit_recover(c, ctx)` acha o bloco pelo `rip`, acha o último `jfp` antes do `rip` e reconstrói o
   `a64_cpu`: `pc` da instrução que falhou, registradores sujos tirados do contexto do host, NZCV do EFLAGS ou de
   `reserved[14]`. Fora de um bloco (helper do interpretador), o `a64_cpu` já está certo.
3. O runtime entrega o sinal ao guest e continua por `a64_jit_unwind`, que põe o `rsp` salvo na entrada e desvia para o
   stub de saída com `JX_UNWIND`, ou por `longjmp`, seguido de `a64_jit_abort`, que limpa o estado da thread.

Nenhuma trava do JIT fica presa: se a falta foi lendo código guest durante a tradução (ex.: `munmap` concorrente),
`drop_translate_lock` solta `J.lock`.

## Fork

`a64_jit_fork_child` no filho: zera as travas e as marcas de "dentro do JIT" das threads que não existem mais, libera
as estruturas delas e aplica as invalidações pendentes do pai. O cache fica; as páginas de código guest continuam com
`PTE_JWP` e a primeira escrita em cada processo passa pela rede de SMC.

## Cache compartilhado entre processos

[jit_share.c](../../../userland/a64/jit_share.c) guarda blocos já traduzidos de páginas de arquivo somente leitura
(o libSystem, dylibs), para o próximo processo não traduzir de novo.

| Item | Valor |
|---|---|
| Endereço | `JIT_SHARE_VA` = 0x400044000000, 64 KiB, mapeado pelo kernel em todo processo (spawn, execve, fork), RW e NX |
| Entradas | `JIT_SHARE_N` = 48, até `JIT_SHARE_HOST` = 768 bytes de código x86 cada |
| Chave | identidade do arquivo + offset + `pc`, conferida com hash FNV-1a dos bytes guest |
| Quem usa | `get_block`, só se a página é de arquivo RO (`a64_host_ro_file`, `MOS_THR_ROFILE`) e não é volátil |

Na leitura, `install_shared` copia os bytes para a arena local com `memcpy` e cria o bloco com `nfp` = 0.

**Bug provável (achado de leitura, não executado).** O código emitido usa deslocamentos relativos ao `rip` para fora do
bloco: `x_jmp_to` gera `jmp rel32` para os stubs comuns (`g_exit` e outros) e `x_call_mrip` gera `call [rip+disp32]`
para os helpers. Copiado para outro endereço sem relocar, esses deslocamentos apontam para o lugar errado, a menos que o
bloco caia exatamente no mesmo offset da arena nos dois processos. E com `nfp` = 0, uma falta de memória dentro de um
bloco instalado assim não tem ponto de falha: `a64_jit_recover` trata como "entrada do bloco" e devolve o `pc` do
início. Além disso, a tabela é gravável por qualquer processo. Antes de confiar nessa peça, vale um teste com dois
processos que executam o mesmo trecho do libSystem.

## Interruptores de diagnóstico (harness de host)

Lidos por `jit_env` só quando compilado com `A64_HOST_TOOL` (o `a64rt` não tem `getenv` aqui):

| Variável | Efeito |
|---|---|
| `A64JIT_NONATIVE=1` | Tudo pelo interpretador (testa a fronteira) |
| `A64JIT_MAXINSNS=n` | Limita o bloco |
| `A64JIT_NOWP=1` | Desliga a proteção de página |
| `A64JIT_NORAS=1` | Desliga a pilha de retorno |
| `A64JIT_FBSTAT=1` | Ao sair, as codificações mais mandadas ao interpretador (`A64JIT_FBSTAT_MAX`, padrão 60) |
| `A64JIT_FBLOG=1` | Loga cada instrução que a tradução manda ao interpretador |
| `A64JIT_STATS=1` | Estatística de saídas e traduções ao sair |

## Desempenho medido

Números de registro, não medidos por mim.

| Medida | Fonte | Resultado (MIPS) |
|---|---|---|
| `tools/jit-medida.sh` (Linux), carga 7,3 no host | [tradutor-arm64-isa-jit-plano.md](../../tradutor-arm64-isa-jit-plano.md), na lista de verificações de 16 nov. | chamadas 632, inteiros 1045, memória 586, folha 1839, desvios 1954 |
| Harness no Windows (`jit_bench_int`, `_mem`, `_call`; instruções contadas pelo interpretador) | [tradutor-arm64.md](../../tradutor-arm64.md) | inteiros ~110 interp. contra ~1750 JIT; memória ~90 contra ~610; chamadas ~98 contra ~430 |
| Mesmo harness, 8 nov., máquina carregada | idem | inteiros 1457, memória 677, chamadas 346 |

As duas máquinas estavam carregadas em pelo menos uma das medidas: os números servem para ordem de grandeza. O registro
aponta as chamadas curtas (dominadas pela transição entre blocos) como o ponto fraco.
