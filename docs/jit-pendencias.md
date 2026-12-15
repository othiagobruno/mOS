# JIT arm64 → x86_64: o que ainda falta

Estado em 08/11. O JIT executa toda instrução (nativa ou via interpretador) e, até a última
rodada validada, não tinha nenhuma divergência interp × JIT no fuzzing (todos os 93 grupos, K=8)
nem na suíte (39 testes ELF no placar do TESTES). Nada está commitado.

## 1. Feito em 15 nov. (estava escrito e não testado)

Compilado e testado no harness Linux: `tools/a64tests/jit_rcpc2.S` e `jit_rcpc2_fault.S` (LDAPUR/STLUR de todos os
tamanhos, com sinal, SP e WZR; falha ao atravessar 16 bytes; CRC32/CRC32C B/H/W/X contra valores calculados bit a bit;
PACIA/AUTIA/XPACI/PACDB/AUTDZB identidade), e `tools/a64fuzz_host.c` em `ls.rcpc_unscaled`, `dp.1src` e `dp.2src` sem
divergência. O texto abaixo é o registro de 08/11.

### Registro de 08/11

A última build foi interrompida. Estas mudanças estão no disco sem verificação:

- `jit_core.c`:
  - a chave do `fbstat` mantém os bits 20:16 nos grupos em que eles são opcode (FP↔inteiro, FP de
    1 fonte, 2misc/across). A linha duplicada `| 1u; /* ... */` já foi corrigida.
  - o CPUID agora só liga FMA3/F16C/AVX2 se o SO habilitou o estado AVX (OSXSAVE + XCR0);
    campo novo `jit_g.avx2` em `jit.h`.
- `jit_tr.c`:
  - PAC/AUT/XPAC de 1 fonte como identidade (sem código), com a mesma validação do INT.
  - CRC32C (B/H/W/X) via `crc32` do SSE4.2.
  - LDAPUR/STLUR e variantes com sinal (`tr_rcpc2`), com SA0 e a falha de quem atravessa 16 bytes.

**Próximo passo:** rodar `mk.sh` e `cmp.sh` (scratchpad), escrever um teste dirigido
(`jit_rcpc2.S`: LDAPUR/STLUR de todos os tamanhos, CRC32C, PACIA/XPACI/AUTIA) e rodar o fuzzing
de `ls.rcpc_unscaled`, `dp.1src` e `dp.2src`.

## 2. Pela lista real dos apps (`jit-fbstat-*.txt` na pasta de notas)

Ainda não feitos, em ordem de contagem (WhatsApp; os apps Electron só pararam na partida):

| chave | instrução | plano |
|---|---|---|
| `4f400400` ×916 | SSHR/SSRA de 64 bits | emular: `psrlq` + máscara de sinal (`psrad 31` + `pshufd 0xF5`) deslocada com `psllq`; tirar os `return 0` de `s_shimm`/`s_shift`/`s_rshr` para lanes de 64 com sinal |
| `6ee04400` ×215, `6ea04400` ×8 | USHL 2D/4S | AVX2: `vpsllvq/d(x, b)` OR `vpsrlvq/d(x, 256 - b)`, com b = byte baixo de cada lane (contagens >= largura dão 0) |
| `5e60d800` ×74, `7e60d800` | provavelmente SCVTF/UCVTF escalares no SIMD (Dd, Dn) | confirmar com a chave nova; `cvtsi2sd` em RN, UCVTF com bit alto → interp |
| `0e205800` ×65 | CNT 8B/16B | `pshufb` com tabela de nibbles |
| `0e200800` ×22 | REV64 (e REV32/REV16 vetoriais) | `pshufb` com máscara constante |
| `9e200000` ×57 em todos os apps | conversão FP→inteiro que não é FCVTZ* | a chave nova vai dizer qual; provável FCVTNS/FCVTMS/FCVTPS/FCVTAS: NS em RN com `cvtsd2si`, MS/PS com `roundsd` (SSE4.1) + `cvtt`, AS (empate longe do zero) → interp |
| `2ea0a400` ×11 | UMAXP/UMINP/SMAXP... | combinar as lanes de n e m com `pshufb` e aplicar `pmax*` |
| `5ee0b800`, `5e202800`, `5e200800` | ABS escalar e 2misc escalares | baixa prioridade |

A lista do Electron na VM (com mais tempo de execução) ainda vai ser mandada pelo RUNTIME. Quando chegar, reordenar.

**Revisto contra o código em 2026-12-13 (leitura de `userland/a64/jit_simd.h`, sem rodar):** todas as linhas da
tabela já têm caminho nativo. SSHR/SSRA de 64 bits com sinal (`psrlq` + `psrad 31`/`pshufd 0xF5`), SSHL/USHL
(`s_shlreg`), SCVTF/UCVTF escalar e vetorial (`s_scvtf`), CNT (`s_cnt`), REV16/32/64 (`s_rev`), FP→inteiro
além de FCVTZ* (`s_fcvt_gpr`), SMAXP/UMAXP/SMINP/UMINP (`s_pairwise_mm`, menos lanes de 64) e ABS escalar
(`s_iabs`). Nenhuma medida nova de contagem (`jit-fbstat`) foi feita depois disso, e o JIT não rodou nesta
revisão (o Mac da sessão não executa x86_64: o Rosetta 2 estava travado). A tabela fica como histórico.

## 3. Ainda pela chamada leve ao interpretador (corretos, sem aceleração)

- SHA1C/SHA1P/SHA1M/SHA1SU0/SHA1SU1: SHA-NI divide a rodada de outro jeito (estado ABEF/CDGH); só emitir
  com prova de equivalência. SHA256H/H2/SU0/SU1, SHA512H/H2/SU0/SU1 e SHA1H já saem nativos em código inteiro
  x86 (sem SHA-NI), e AESE/AESD/AESMC/AESIMC com AES-NI (`s_sha256h`, `s_sha256su0`, `s_sha512`, `s_sha1h`,
  `s_aes` em `jit_simd.h`).
- SQSHL/UQSHL/SQRSHL/UQRSHL, SQDMULH/SQRDMULH de 32 bits e por elemento, SQDMLAL e afins. (Em 14 dez. o
  `jit_simd.h` já tem emissão nativa para SQDMULH/SQRDMULH de S e por elemento e para SQDMULL/SQDMLAL/SQDMLSL
  (`s_qdmulh_s`, `s_sqdmull`); nessa rodada a lista desta seção não foi refeita item a item com o
  `A64JIT_FBSTAT`, então partes dela podem estar velhas.)
- Estimativas FP (FRECPE/FRSQRTE/FRECPX/FRECPS/FRSQRTS): tabelas do ARM, o `rcpps` não reproduz.
- FP half: FMLA/FMLS (o produto não é half, então o teorema do arredondamento duplo não vale) e
  FCVT D→H (dois arredondamentos).
- FMAX/FMIN/FMAXNM/FMINNM, FRINT*, FABD, FP pareado além de FADDP.
- LDXP/STXP e CASP já são nativos; PRFM e hints já são NOP.

## 4. Desempenho

- `jit_bench_call` (fib) está em ~430 MIPS (4,4×): a transição entre blocos curtos domina.
  Próximo passo seria superblocos (seguir B/BL diretos dentro do mesmo bloco) e manter o cache de
  registradores através de saídas encadeadas.
- Medir de novo com a máquina livre (as outras sessões carregam a CPU) e atualizar a linha JIT do
  Estado em `docs/tradutor-arm64.md`.
- Contenção da `J.lock` (2026-12-15): a falta no jc com o bloco já traduzido não toma mais a trava, e o `JX_LINK`
  não espera a trava ocupada (`docs/tradutor-arm64.md`, rodada de 2026-12-15; teste `a64jit_mt`). Falta: a tradução
  em si continua serializada pela `J.lock` (duas threads não traduzem ao mesmo tempo) e o custo por bloco do
  codificador (`xmodrm`, `x_mov_ri`) continua o mesmo; medir o VS Code arm64 com o perfil na VM.

## 5. Validação a repetir depois de cada mudança

- `cmp.sh` (todos os testes de `tools/a64tests`, interp × JIT) com o harness privado (`mk.sh`);
  o `build/a64test.exe` compartilhado pode estar sem `-Jit`.
- `a64fuzz --grupo all --casos 300 --k 8 --jit` com duas sementes novas, mais os grupos tocados com
  1000 casos e 3 sementes.
- Avisar o TESTES para refazer o placar com interp × JIT × QEMU.
- No Mac (Rosetta 2): `A64HOST_OUT=<pasta> bash tools/a64host-testes.sh` e o `a64fuzz_host` com e sem
  `ROSETTA_ADVERTISE_AVX=1`. Placar de 14 dez. e as diferenças do Rosetta (janela da pilha, RFLAGS no sinal) em
  `docs/tradutor-arm64.md`, "Harness macOS".
