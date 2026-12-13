# Decodificador e interpretador

[← índice](README.md)

O interpretador é a referência semântica do tradutor. Ele é verificado contra o QEMU
([testes-e-oraculo.md](testes-e-oraculo.md)) e o JIT é verificado contra ele. Quando o JIT não sabe emitir uma
instrução, chama o interpretador para ela. Por isso uma correção de semântica entra **primeiro** aqui.

## Laço

[userland/a64/interp.c](../../../userland/a64/interp.c):

- `a64_interp_exec(c, insn)` executa uma palavra como se estivesse em `c->pc` e não mexe no `pc` (quem chama mexe).
  É o ponto de entrada que o JIT usa.
- `a64_interp_step(c)` lê a palavra em `c->pc` (`a64_ld32`, uma falta aqui é a falta de busca), executa e ajusta o
  `pc`: soma 4 em `A64_NEXT` e também em `SVC`, `YIELD` e `ICACHE`; deixa o `pc` na instrução nas outras saídas.
- `a64_interp_run(c, budget)` repete o passo, confere o pedido de parada (`reserved[15]`) antes de cada instrução e
  trata dentro do laço `ICACHE` (invalida a linha de 64 bytes) e `YIELD` (`a64_host_yield`).

```mermaid
flowchart LR
    W["palavra (32 bits)"] --> O{"op0 = bits 28:25"}
    O -- "0000..0011" --> U["UDF<br/>(UDF, SME, SVE, não alocado)"]
    O -- "100x" --> DI["a64_exec_dpimm<br/>interp_int.c"]
    O -- "101x" --> BR["a64_exec_branch<br/>interp_int_br.c"]
    O -- "x1x0" --> LS["a64_exec_ldst<br/>interp_int_ls.c"]
    LS -- "V = 1" --> LSV["a64_exec_ldst_simd<br/>interp_simd.c"]
    O -- "x101" --> DR["a64_exec_dpreg<br/>interp_int.c"]
    O -- "x111" --> F{"bit 28 = 1 e bit 30 = 0?"}
    F -- sim --> FP["a64_exec_fp<br/>interp_fp.c"]
    F -- não --> SI["a64_exec_simd<br/>interp_simd*.c"]
```

Antes de despachar, `a64_interp_exec` chama `a64_xmon_bind(c)`, que dá à thread um gate do monitor exclusivo na
primeira vez ([atomicos-e-monitor-exclusivo.md](atomicos-e-monitor-exclusivo.md)).

## Grupos

Cada arquivo implementa uma parte da árvore de decodificação do ARM ARM (seção C4.1) e devolve `A64_EXIT_UDF` para
tudo o que não reconhece.

| Arquivo | Conteúdo |
|---|---|
| [interp_int.c](../../../userland/a64/interp_int.c) | Dados com imediato (PC-rel, add/sub, lógicos, move wide, bitfield, extract) e com registrador (lógicos, add/sub deslocado e estendido, ADC/SBC, RMIF/SETF, CCMP/CCMN, CSEL, 1 e 2 fontes, 3 fontes, CRC32/CRC32C, PAC de 1 fonte, PACGA) |
| [interp_int_br.c](../../../userland/a64/interp_int_br.c) | Desvios imediatos, condicionais, CBZ/TBZ, por registrador (incluindo BRAA/BLRAA/RETAA), SVC/BRK/HLT, hints, barreiras, PSTATE (CFINV, XAFLAG, AXFLAG, DIT, SSBS), DC/IC, MRS/MSR |
| [interp_int_ls.c](../../../userland/a64/interp_int_ls.c) | Loads/stores inteiros em todas as formas, exclusivos, LSE, LSE2, RCpc e RCpc2, LOR (LDLAR/STLLR), LDRAA/LDRAB |
| [interp_fp.c](../../../userland/a64/interp_fp.c) | FP escalar: FP↔fixo, FP↔inteiro (incluindo FMOV D[1] e FJCVTZS), 1 fonte (incluindo FRINT32/64 e BFCVT), compare, imediato, compare condicional, 2 e 3 fontes, FCSEL; H, S e D |
| [interp_simd.c](../../../userland/a64/interp_simd.c) | Decodificação do AdvSIMD e todos os loads/stores com V = 1 (LDR/STR B..Q, LDP/STP, LD1..LD4, ST1..ST4, LD1R..LD4R) |
| [interp_simd_int.c](../../../userland/a64/interp_simd_int.c), [interp_simd_fp.c](../../../userland/a64/interp_simd_fp.c), [interp_simd_crypto.c](../../../userland/a64/interp_simd_crypto.c) | Ver [simd-e-ponto-flutuante.md](simd-e-ponto-flutuante.md) |

As utilidades privadas de cada parte ficam em [interp_int.h](../../../userland/a64/interp_int.h) e
[interp_simd.h](../../../userland/a64/interp_simd.h). Os nomes seguem o pseudocódigo do ARM ARM (`AddWithCarry`,
`DecodeBitMasks`, `Elem`, `SignedSatQ`...), o que facilita conferir linha a linha.

## Memória

Endereço do guest é endereço do host. Os helpers de [a64_mem.h](../../../userland/a64/a64_mem.h) leem e escrevem
direto pelo ponteiro:

- acesso alinhado ao próprio tamanho vira um `mov` do x86 (`__atomic` relaxado), que é single-copy atomic;
- desalinhado vira `__builtin_memcpy` (o M1 não faz trap em load/store normal desalinhado);
- `LDR Q` (`a64_ld128`) só é atômico por 64 bits. Em `interp_int_ls.c`, para cumprir o FEAT_LSE2, um acesso
  inteiro dentro de um bloco alinhado de 16 bytes vira um único acesso do x86, e LDP/STP/LDXP/STXP de 2×64 bits
  alinhados a 16 usam `movdqa` (atômico em CPUs x86 com AVX) e `cmpxchg16b`;
- todo store chama `a64_xmon_note` antes e `a64_xmon_note_end` depois, para o monitor exclusivo.

Uma página ausente não é detectada pelo interpretador. Ela vira uma exceção do host, o runtime recebe o SIGSEGV, e
o `a64_cpu` já está no estado do início da instrução por causa da regra de reinício. `A64_EXIT_FAULT` fica para o
que o próprio motor detecta: alinhamento (SP, exclusivos, `pc` de desvio indireto).

## Escolhas documentadas

O ARM ARM deixa várias situações como CONSTRAINED UNPREDICTABLE ou IMPLEMENTATION DEFINED. O interpretador escolhe
uma e documenta no topo do arquivo. O JIT tem que dar o mesmo resultado; para isso, ele manda esses casos inteiros
ao interpretador ("caminho lento").

| Situação | Escolha | Onde |
|---|---|---|
| Load com writeback e Rn == Rt (Rn ≠ SP) | O registrador fica com o endereço do writeback (igual ao QEMU) | `interp_int_ls.c` |
| Store com writeback e Rn == Rt | Grava o valor antigo de Rt | idem |
| LDP com Rt == Rt2 | Fica o valor de Rt2 | idem |
| STXR/STXP/CAS com Rs sobrepondo Rt/Rn | Registradores lidos antes da escrita de Rs | idem |
| Alinhamento | Como o `SCTLR_EL1` do XNU: A = 0, SA0 = 1, nAA = 0. Load/store normal aceita qualquer alinhamento. Exclusivos, LSE e acquire/release só falham se atravessarem um bloco alinhado de 16 bytes. STXR confere o alinhamento antes do monitor | idem |
| SP desalinhado como base (SA0 = 1) | `A64_EXIT_FAULT` com `exit_info` = SP, antes de qualquer acesso | idem |
| BR/BLR para alvo desalinhado | O desvio se completa (inclusive o link) e a busca dá FAULT com `exit_info` = alvo | `interp_int_br.c`, `b_reg` |
| PAC | Algoritmo "identidade": PAC*, AUT* e XPAC* não mudam o registrador; BRAA/RETAA desviam para o endereço como está; PACGA devolve 0 | `interp_int_br.c`, `interp_int.c` |
| BTI | Aceito e não imposto (o mOS não marca páginas guarded). `BTYPE` não é acompanhado | `interp_int_br.c` |
| HINT não alocado | NOP (exigência do ARM ARM), inclusive DGH, CHKFEAT, CLRBHB | idem |
| SEV/SEVL | NOP. WFE, WFI e YIELD devolvem `A64_EXIT_YIELD` | idem |
| DC CVAC/CVAU/CVAP/CVADP/CIVAC, IC IVAU | Sem efeito nos dados, mas sondam a linha de 64 bytes (falta de tradução vira SIGSEGV com o endereço da linha). IC IVAU devolve `A64_EXIT_ICACHE` | idem |
| DC ZVA | Zera 64 bytes alinhados | idem |
| MSR DAIFSet/DAIFClr, MRS/MSR DAIF | UDF (`SCTLR_EL1.UMA = 0` no Darwin) | idem |

A build com `-DA64I_ORACLE_COMPAT` troca quatro dessas escolhas pelas do QEMU, só para comparar com o oráculo (o QEMU
não implementa SA0, roda com nAA = 1, só confere o alinhamento do STXR quando o monitor bate e só sonda o endereço em
DC CVAP/CVADP). A lista está em [interp_int.h](../../../userland/a64/interp_int.h), perto da linha 127. O JIT segue
o mesmo interruptor (`JIT_DEF`, `JIT_SA0` e `JIT_NAA` em `jit_tr.c`).

## Registradores de sistema em EL0

`sysreg` em [interp_int_br.c](../../../userland/a64/interp_int_br.c) aceita só esta lista. Qualquer outra codificação
de MRS/MSR, inclusive `MIDR_EL1` e os `ID_AA64*_EL1`, é UDF (SIGILL), como no macOS. Os recursos são descobertos
pelo sysctl ([cobertura-da-isa.md](cobertura-da-isa.md)).

| Registrador | Leitura | Escrita |
|---|---|---|
| NZCV, FPCR, FPSR | sim | sim (FPCR mascarado por `A64_FPCR_MASK`; FPSR por `A64_FPSR_MASK`) |
| DIT, SSBS | sim | sim (só guardados; sem efeito na tradução) |
| TPIDR_EL0 | sim | sim |
| TPIDRRO_EL0 | sim | não (o runtime grava pela syscall `A64RT_SYS_SET_TSD`) |
| CTR_EL0 | `0x84448004` (lido em M1 Icestorm e Firestorm) | não |
| DCZID_EL0 | 4 (bloco de 64 bytes) | não |
| CNTFRQ_EL0 | 24 000 000 | não |
| CNTPCT, CNTVCT, CNTPCTSS, CNTVCTSS | `a64_host_cntvct()`: no `a64rt`, o `rdtsc` calibrado (CPUID 0x15 ou medido contra o relógio do kernel) convertido para 24 MHz | não |

Os bits IDE/IXE/UFE/OFE/DZE/IOE do FPCR são RES0 no Apple Silicon e o mOS também os descarta: não há SIGFPE por
exceção de FP com armadilha (comentário de `A64_FPCR_MASK` em `a64.h`).

## Como acrescentar ou corrigir uma instrução

1. Ache o grupo pela tabela acima e a função pela árvore do ARM ARM. Siga o pseudocódigo.
2. Respeite a regra de reinício: leia tudo, faça todos os acessos à memória, só então escreva registradores.
3. Se a instrução é de um recurso fora de `A64_FEATURES`, ela tem que continuar UDF.
4. Escreva um teste em `tools/a64tests/` (prefixo `int_`, `fp_` ou `simd_`) que se autoverifica ou que bate byte a
   byte com o oráculo, e rode o fuzz do grupo ([testes-e-oraculo.md](testes-e-oraculo.md)).
5. Se o JIT emite essa instrução nativamente, rode também o fuzz interpretador × JIT.
