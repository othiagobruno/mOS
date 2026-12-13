# SIMD e ponto flutuante

[← índice](README.md)

## Princípio: FP em software no interpretador

O x86 e o ARM discordam em detalhes de ponto flutuante: quando o underflow é detectado (tininess antes ou depois do
arredondamento), o NaN padrão, a propagação de payload, o flush-to-zero de entrada, as flags acumuladas. Por isso o
interpretador **não usa instruções de FP do host**. [a64_fp.c](../../../userland/a64/a64_fp.c) (805 linhas) implementa
as primitivas `a64_fp_*` de `a64.h` só com inteiros, escritas do zero a partir do pseudocódigo do ARM ARM (DDI 0487,
`shared/functions/float`).

| Aspecto | Como `a64_fp.c` faz |
|---|---|
| Representação | Valor finito não nulo = `sig × 2^exp` com `sig` inteiro; cálculo exato (ou exato até um bit grudento) e um único arredondamento |
| Arredondamento | `round_base()` é o `FPRoundBase` literal: FZ antes de arredondar, tininess **antes** do arredondamento, UFC só se inexato, OFC + IXC no overflow, AHP com IOC, arredondamento para ímpar (FCVTXN) |
| Formatos | Half, single, double e BFloat16 (nos 16 bits altos de um single) |
| Operações | Add, Sub, Mul, MulX, Div, Sqrt, MulAdd fundido, Max/Min/MaxNum/MinNum, Compare, estimativas recíprocas (FRECPE, FRSQRTE, FRECPS, FRSQRTS, FRECPX), RoundInt e RoundIntN (FRINT32/64), conversões (inclusive BF16 e FJCVTZS), `VFPExpandImm`, URECPE/URSQRTE |
| FPCR | Graváveis: FZ16, RMode, FZ, DN, AHP (`A64_FPCR_MASK`). AH, FIZ e NEP (FEAT_AFP) ficam em 0 e não há caminho "altfp". RPRES não é anunciado |
| Exceções com armadilha | IDE/IXE/UFE/OFE/DZE/IOE são RES0 no Apple Silicon e descartados: nunca há SIGFPE por FP |

## Onde cada parte está

| Arquivo | Conteúdo |
|---|---|
| [interp_fp.c](../../../userland/a64/interp_fp.c) | FP escalar: FP↔fixo, FP↔inteiro (inclusive FMOV D[1] e FJCVTZS), 1 fonte (FRINT32/64, BFCVT), compare, imediato, compare condicional, 2 e 3 fontes, FCSEL; H, S e D |
| [interp_simd.c](../../../userland/a64/interp_simd.c) | Decodificação do AdvSIMD e todos os loads/stores com V = 1 (LDR/STR B..Q, literal, LDP/STP/LDNP/STNP, LDUR/STUR, LD1–LD4/ST1–ST4 múltiplos e de lane, LD1R–LD4R, pós-índice) |
| [interp_simd_int.c](../../../userland/a64/interp_simd_int.c) | Three same/different, two-reg misc, across lanes, pairwise, shifts (narrowing, saturação, arredondamento, SRI/SLI), por elemento, copy, modified immediate, ZIP/UZP/TRN, EXT, TBL/TBX, RDM, DotProd, I8MM |
| [interp_simd_fp.c](../../../userland/a64/interp_simd_fp.c) | Lanes FP16/32/64 só via `a64_fp_*`; FCVTN/L/XN, BFCVTN, FMLAL/FMLSL (FHM), BFDOT/BFMMLA/BFMLALB/T (BF16), FCMLA/FCADD (FCMA) |
| [interp_simd_crypto.c](../../../userland/a64/interp_simd_crypto.c) | AES, PMULL 8 e 64, SHA1, SHA256, SHA512, SHA3 (EOR3, RAX1, XAR, BCAX). SM3/SM4 dão UDF |

## JIT: nativo só onde é provadamente igual

[jit_simd.h](../../../userland/a64/jit_simd.h) (3364 linhas) emite SSE/AVX2. Os registradores V ficam sempre em
`a64_cpu` (xmm0..xmm5 são temporários); não há cache de registradores V.

- **Exato por construção**: operações de bits, inteiras, cópias, imediatos, moves, TBL, ZIP/UZP, EXT, AES/PMULL com
  AES-NI/PCLMUL. Sempre nativos quando o host tem o recurso.
- **FP aritmético** (escalar S/D e vetorial 4S/2S/2D, com SSE/FMA3): nativo só se, em tempo de execução, FPCR = RN e
  FZ = 0, o x86 não levantou nenhuma flag além de PE (inexato), e cada lane do resultado é normal, finita e não-NaN.
  Senão a instrução inteira é refeita pelo interpretador. PE vira IXC no FPSR.
- **FCMP/FCCMP**: nativo sem NaN (`ucomis`) e com FZ = 0; o NZCV vai direto para `reserved[14]`. FCSEL é seleção de bits.
- **Conversões**: FCVTZS/ZU com a faixa conferida nos bits (o `cvtt` do x86 trunca como o ARM), SCVTF/UCVTF em RN,
  FCVT S↔D. FABS/FNEG/FMOV são operações de bits.
- **MXCSR** do host fica em 0x1F80 (RN, tudo mascarado, sem flags); o tradutor acompanha isso por bloco (`mxclean`).
- **Chamada leve** (`jit_h_exec`): SIMD/FP sem emissão nativa que só toca registradores V e FPCR/FPSR chama
  `a64_interp_exec` direto, grava os GPRs sujos e descarta só os voláteis da ABI. As classes que escrevem GPR ou NZCV
  vão pelo caminho completo (`jit_h_interp`).

Recursos do host (`jit_cpuid` em [jit_core.c](../../../userland/a64/jit_core.c)): SSE2 sempre; SSSE3, SSE4.1, SSE4.2,
FMA, AES, PCLMUL, F16C e AVX2 só se o CPUID disser. FMA, F16C e AVX2 (codificação VEX) exigem também OSXSAVE e XCR0
com os bits 1 e 2. Sem o recurso, a instrução vai ao interpretador; nunca há resultado diferente, só mais lento.

## Verificação

| Teste | O que comparou | Resultado registrado |
|---|---|---|
| Oráculo de FP (`tools/a64tests/fp_oracle/fp_oracle.ps1`) | 268 modelos, todas as combinações RMode/FZ/DN/FZ16/AHP, subnormais, NaN com payload, empates, limites de overflow/underflow/conversão, palavras aleatórias para UDF; resultado, FPSR, NZCV e UDF | Cerca de 10,8 milhões de vetores contra QEMU 11.1 `-cpu max`, 0 divergências ([tradutor-arm64.md](../../tradutor-arm64.md)) |
| Oráculo de SIMD | Uma instrução por caso, estado inteiro aleatório com valores FP especiais e todas as combinações de FPCR; compara x0..x30, sp, NZCV, FPSR, v0..v31, UDF e hash da memória | 360 mil casos, 0 divergências reais; 7 restantes atribuídas ao FMA do QEMU para Windows (idem) |
| Placar do fuzz, frentes FP e SIMD | Ver [testes-e-oraculo.md](testes-e-oraculo.md) | FP 15545/15545; SIMD 72357/72359 com 2 "FMA?" (2026-11-08) |
| `tools/a64tests/fp_escalar.c`, `simd_int.c`, `simd_fp.c`, `simd_crypto.c` | Ponta a ponta no harness (FIPS-197, SHA-1/SHA-256 de "abc", PMULL, SHA3) | Passam (idem) |

### O FMA do QEMU para Windows

Com FPSR.IXC já ligado, modo RN e entradas normais, o QEMU para Windows calcula o multiply-add fundido de f32/f64 com
o `fma()` estático do mingw, que arredonda duas vezes. O resultado do QEMU fica errado, não o nosso. O fuzzer começa
os casos de FMA com IXC = 0 e refaz lane a lane o que diverge; o que não dá para isolar aparece na coluna **FMA?** do
placar. Contra o QEMU 11.1 no Linux os dois casos de `simdv.indexed` batem
([tradutor-arm64-pendencias.md](../../tradutor-arm64-pendencias.md), linha 98).

### Diferenças esperadas contra o QEMU

O QEMU `-cpu max` executa e o mOS dá UDF, de propósito, porque o recurso não é anunciado: FEAT_FPRCVT, FP8/FP8DOT/
FP8FMA, LUT, FAMINMAX, SM3/SM4 e F8F16MM. A lista completa está em [cobertura-da-isa.md](cobertura-da-isa.md).
