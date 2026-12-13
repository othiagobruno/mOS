# Cobertura da ISA

[← índice](README.md)

## Como um app descobre os recursos

Um app arm64 do macOS descobre os recursos da CPU pelo **sysctl** (`hw.optional.arm.FEAT_*`, `hw.optional.neon`,
...), não pelos registradores de ID. O mOS segue isso:

- `MRS` de `ID_AA64ISAR0/1/2_EL1`, `ID_AA64PFR0/1_EL1`, `ID_AA64MMFR*_EL1`, `MIDR_EL1` e afins dá **UDF** (SIGILL): esses
  registradores não estão na lista de `sysreg` em [interp_int_br.c](../../../userland/a64/interp_int_br.c)
  ([decodificador-e-interpretador.md](decodificador-e-interpretador.md#registradores-de-sistema-em-el0)).
- A lista de recursos é **uma só**: `A64_FEATURES` em [a64.h](../../../userland/a64/a64.h), linha 276. A tabela do
  sysctl do libSystem arm64 ([a64rt_abi.h](../../../userland/a64rt/a64rt_abi.h), `A64RT_SYSCTL_INTS`, e
  [darwin_arm64.c](../../../userland/libsystem/darwin_arm64.c)) gera `hw.optional.arm.FEAT_<f>` = 1 para cada item
  dela. O fuzzer também a usa: um caso só "deveria executar" se o LLVM, com exatamente esses recursos, conhece a
  instrução.
- `hw.optional.arm.caps` (o bitmap que o macOS 14+ expõe) é 0. Um app que só olhe esse bitmap acha que não há nenhum
  recurso opcional.

Identidade que o sysctl informa: `hw.cputype` 0x0100000C (ARM64), `hw.cpusubtype` 2 (arm64e), `hw.cpufamily`
0xDA33D83D (M2), `hw.model` "Mac14,2", `machdep.cpu.brand_string` "Apple M2 (mOS)", `hw.optional.arm64` 1,
`hw.optional.x86_64` 0, `sysctl.proc_translated` 0, `hw.cachelinesize` 128, `hw.tbfrequency` 24000000, `hw.pagesize`
16384.

A coluna "registrador de ID" abaixo diz em que campo o ARM ARM anuncia o recurso, para quem compara com outra
implementação. O mOS não expõe esses registradores.

## Anunciados: os 34 de `A64_FEATURES`

| Recurso | Registrador de ID (ARM ARM) | Interpretador | JIT | Verificação |
|---|---|---|---|---|
| AdvSIMD | PFR0.AdvSIMD | Sim (`interp_simd*.c`) | Inteiro, permutações, loads/stores e boa parte do FP nativos; resto pela chamada leve | Oráculo SIMD 360 mil casos; placar SIMD |
| FP | PFR0.FP | Sim (`interp_fp.c`, `a64_fp.c` em software) | Nativo só no caminho provado (RN, FZ = 0, resultado normal) | Oráculo FP ~10,8 milhões de vetores; placar FP |
| FP16 | PFR0.FP/AdvSIMD = 1 | Sim | FADD/FSUB/FMUL/FDIV/FSQRT H e 4H/8H, FCVT H↔S/D, FCMP H com F16C | Placar FP/SIMD |
| FHM | ISAR0.FHM | Sim (FMLAL/FMLSL) | Interpretador | Placar SIMD |
| AES | ISAR0.AES ≥ 1 | Sim | Nativo com AES-NI | `simd_crypto.c` (FIPS-197) |
| PMULL | ISAR0.AES = 2 | Sim (8 e 64 bits) | PMULL de 64 nativo com PCLMULQDQ | `simd_crypto.c` |
| SHA1 | ISAR0.SHA1 | Sim | Chamada leve | SHA-1 de "abc" |
| SHA256 | ISAR0.SHA2 ≥ 1 | Sim | Chamada leve | SHA-256 de "abc" |
| SHA512 | ISAR0.SHA2 = 2 | Sim | Chamada leve | Placar SIMD |
| SHA3 | ISAR0.SHA3 | Sim (EOR3, RAX1, XAR, BCAX) | Nativo (SSE2) | `simd_crypto.c` |
| CRC32 | ISAR0.CRC32 | Sim | CRC32C nativo com SSE4.2; CRC32 pelo interpretador | `jit_rcpc2` em `tools/a64tests` |
| LSE | ISAR0.Atomic = 2 | Sim | Nativo (`lock cmpxchg`, `xadd`, `xchg`, `cmpxchg16b`) | `a64xmon_host.c`, litmus |
| LSE2 | MMFR2.AT | Sim: FAULT só ao atravessar 16 bytes; pares alinhados com `movdqa`/`cmpxchg16b` | Casos de borda pelo interpretador | Placar INT |
| RDM | ISAR0.RDM | Sim (SQRDMLAH/SQRDMLSH) | Interpretador (SQRDMULH H é nativo, mas é AdvSIMD base) | Placar SIMD |
| DotProd | ISAR0.DP | Sim | SDOT/UDOT nativos | Placar SIMD |
| FCMA | ISAR1.FCMA | Sim (FCMLA, FCADD) | Interpretador | Placar SIMD |
| JSCVT | ISAR1.JSCVT | Sim (FJCVTZS) | Interpretador | Placar FP |
| LRCPC | ISAR1.LRCPC ≥ 1 | Sim (LDAPR) | Load comum | Placar INT |
| LRCPC2 | ISAR1.LRCPC = 2 | Sim (LDAPUR/STLUR) | Nativo (`tr_rcpc2`) | `jit_rcpc2`, `jit_rcpc2_fault` |
| FlagM | ISAR0.TS ≥ 1 | Sim (CFINV, RMIF, SETF8/16) | Interpretador | Placar INT |
| FlagM2 | ISAR0.TS = 2 | Sim (AXFLAG, XAFLAG) | Interpretador | Placar INT |
| FRINTTS | ISAR1.FRINTTS | Sim (FRINT32/64) | FRINT32/64 vetoriais com caminho nativo (`s_frint_vec_x` em `jit_simd.h`) | Placar FP/SIMD |
| SB | ISAR1.SB | Sim: `lfence` | `lfence` | `a64xmon_host.c` (decodificação de barreiras) |
| SSBS | PFR1.SSBS | MSR/MRS de `SSBS` guardam o bit; sem efeito | Interpretador | Placar INT |
| DPB | ISAR1.DPB ≥ 1 | DC CVAP: sonda a linha | Interpretador | Placar INT |
| DPB2 | ISAR1.DPB = 2 | DC CVADP: sonda a linha | Interpretador | Placar INT |
| DIT | PFR0.DIT | MSR/MRS de `DIT` guardam o bit; sem efeito | Interpretador | Placar INT |
| PAuth | ISAR1.APA/API/GPA/GPI | Algoritmo identidade; PACGA = 0 | Identidade nativa | Placar INT; oráculo com EnIA.. = 0 |
| BTI | PFR1.BT | Aceito, não imposto | NOP | Placar INT |
| BF16 | ISAR1.BF16 = 1 | Sim (BFCVT, BFCVTN, BFDOT, BFMMLA, BFMLALB/T) | Interpretador | Placar SIMD |
| I8MM | ISAR1.I8MM | Sim (SMMLA, UMMLA, USMMLA, USDOT, SUDOT) | USDOT/SUDOT nativos; MMLA pelo interpretador | Placar SIMD |
| ECV | MMFR0.ECV | Sim (CNTPCTSS, CNTVCTSS) | Interpretador | Valor não comparável com o QEMU |
| CSV2 | PFR0.CSV2 | Só anúncio (não há instrução) | | |
| CSV3 | PFR0.CSV3 | Só anúncio (não há instrução) | | |

"Interpretador" na coluna do JIT significa que não achei emissão nativa em `jit_tr.c`/`jit_simd.h`; a instrução roda
correta, pela chamada leve ou pelo caminho completo, só mais devagar. O JIT tem que dar o mesmo resultado em todos os
casos e o fuzz interp × JIT cobre todos os grupos ([testes-e-oraculo.md](testes-e-oraculo.md)).

## Não anunciados

O sysctl diz 0 para SME, SME2, AFP, WFxT, MTE, RPRES, EBF16, SPECRES, PACIMP, FPAC, FPACCOMBINE, CSSC, HBC, LSE128,
PAuth2, EPAC e `SME_F32F32`. As instruções desses recursos, e de outros que o sysctl nem cita, dão UDF (SIGILL) no
interpretador; o JIT as manda ao interpretador. O QEMU `-cpu max` executa várias delas, então aparecem como diferença
esperada no oráculo.

| Recurso | Registrador de ID (ARM ARM) | O que acontece no mOS | Onde |
|---|---|---|---|
| CMPBR (`CB<cc>`, `CBB<cc>`, `CBH<cc>`) | ISAR2.CSSC = 2 (ver nota) | UDF | `a64_exec_branch`, `default` (linha 240 de `interp_int_br.c`) |
| CSSC (ABS, CNT, CTZ, SMAX/UMAX/SMIN/UMIN) | ISAR2.CSSC = 1 | UDF | `interp_int.c`, linhas 113, 276 e 319 |
| HBC (`BC.cond`) | ISAR2.BC | UDF | `interp_int_br.c`, linha 49 |
| MTE (ADDG/SUBG, IRG, GMI, SUBP, loads/stores de tag) | PFR1.MTE | UDF | `interp_int.c` (113, 319), `interp_int_ls.c` (316) |
| MOPS (CPY*, SET*) | ISAR2.MOPS | UDF | `interp_int_ls.c`, linha 316 |
| GCS | PFR1.GCS | UDF | `interp_int_ls.c` (316); `sys_op` só aceita DC/IC |
| LRCPC3 (LDIAPP/STILP, LDAPUR/STLUR de SIMD) | ISAR1.LRCPC = 3 | UDF | `interp_int_ls.c` (316), `interp_simd.c` (273) |
| LS64 (LD64B/ST64B*) | ISAR1.LS64 | UDF | `interp_int_ls.c`, linhas 174 e 185 |
| LSE128 (LDCLRP, LDSETP, SWPP) | ISAR0.Atomic = 3 | UDF (sondado, abaixo) | decodificação de `interp_int_ls.c` |
| SVE, SVE2, SME, SME2 | PFR0.SVE, PFR1.SME | UDF: `op0` 0000..0011 inteiro | `interp.c` |
| D128 / SYSINSTR128 (SYSP, MSRR, MRRS) | ISAR2.SYSREG_128/SYSINSTR_128 | UDF | `system_group`, bit 22 |
| TME (TSTART, TTEST, TCOMMIT, TCANCEL) | ISAR0.TME | UDF | `interp_int_br.c` (95, 129, 223) |
| WFxT (WFET, WFIT) | ISAR2.WFxT | UDF | `system_group` |
| XS (DSB nXS) | ISAR1.XS | UDF | `barrier`, linha 129 |
| SPECRES (CFP/DVP/CPP RCTX) | ISAR1.SPECRES | UDF | `sys_op` só aceita DC ZVA, IC IVAU e DC CV*/CIVAC |
| RNDR (`MRS RNDR`, `RNDRRS`) | ISAR0.RNDR | UDF | `sysreg` |
| AFP (FPCR.AH/FIZ/NEP) | MMFR1.AFP | Bits ficam 0 ao gravar o FPCR | `A64_FPCR_MASK` |
| RPRES | ISAR2.RPRES | Estimativas com a precisão de base | `a64_fp.c` |
| EBF16 | ISAR1.BF16 = 2 | Só o comportamento BF16 base | `interp_simd_fp.c` |
| FP8, FP8DOT, FP8FMA, F8F16MM | ID_AA64FPFR0_EL1 | UDF | Sem caso na decodificação do AdvSIMD; o QEMU executa (diferença registrada em [tradutor-arm64.md](../../tradutor-arm64.md)) |
| LUT, FAMINMAX | ISAR2.LUT, ISAR3.FAMINMAX | UDF (sondado) | Sem caso na decodificação do AdvSIMD |
| SM3, SM4 | ISAR0.SM3, ISAR0.SM4 | UDF (SM4E inclusive) | `interp_simd_crypto.c` (198, 253) |
| FPRCVT | ISAR3.FPRCVT | UDF | Sem caso em `interp_fp.c`; o QEMU executa (diferença registrada em [tradutor-arm64.md](../../tradutor-arm64.md)) |
| DAIF em EL0 | (`SCTLR_EL1.UMA` = 0 no XNU) | UDF | `pstate_imm`, `sysreg` |

### Sondagem que rodei

Para não depender só da leitura, compilei um programa mínimo que chama `a64_interp_exec` com uma palavra por vez
(`/private/tmp/claude-501/s/964979236529/scratchpad/tradutor/udf_probe.c`, Apple clang 21.0.0, `-arch x86_64`, Rosetta 2,
2026-12-13). As palavras foram conferidas com `llvm-mc --disassemble -mattr=+all` (LLVM 23.1.6) ou montadas com
`llvm-mc -show-encoding`.

| Palavra | Instrução (llvm-mc) | Recurso | Resultado |
|---|---|---|---|
| `f4010040`, `f4c10040`, `74c18040` | `cbgt x0, x1`, `cbeq x0, x1`, `cbbeq w0, w1` | CMPBR | UDF |
| `dac02020`, `dac01c20`, `dac01820`, `91c00420` | `abs`, `cnt`, `ctz`, `smax #1` | CSSC | UDF |
| `54000010` | `bc.eq` | HBC | UDF |
| `19211040`, `19218040`, `19213040` | `ldclrp`, `swpp`, `ldsetp` | LSE128 | UDF |
| `19010440` | `cpyfp` | MOPS | UDF |
| `9ac01020` | `irg` | MTE | UDF |
| `d9411840` | `ldiapp` | LRCPC3 | UDF |
| `f83fd020` | `ld64b` | LS64 | UDF |
| `d5031000` | `wfet` | WFxT | UDF |
| `d53b2400` | `mrs x0, RNDR` | RNDR | UDF |
| `d503323f` | `dsb oshnxs` | XS | UDF |
| `cec08420` | `sm4e` | SM4 | UDF |
| `4ea2dc20`, `4e821020` | `famax`, `luti2` | FAMINMAX, LUT | UDF |
| `04000000` | (espaço do SVE) | SVE | UDF |
| `d5380600`, `d5380000` | `mrs x0, ID_AA64ISAR0_EL1`, `mrs x0, MIDR_EL1` | registradores de ID | UDF |
| `48207c44`, `9ac24c20`, `1e7e0020`, `1e634020`, `d503233f`, `d53be0c0` | `casp`, `crc32x`, `fjcvtzs`, `bfcvt`, `paciasp`, `mrs CNTVCTSS_EL0` | controles anunciados | executam |

O `d5233060` (TSTART no ARM ARM) o LLVM 23 já lê como `mrs x0, S0_3_C3_C0_3`; dá UDF de qualquer jeito. Só sondei o
interpretador; o JIT manda essas palavras para ele.

**Nota sobre CMPBR.** O FEAT_CMPBR é indicado pelo valor 0b0010 do campo CSSC de `ID_AA64ISAR2_EL1` (o mesmo campo do
FEAT_CSSC, com um valor acima). Conferi isso contra o que lembro do ARM ARM e não contra a especificação nesta sessão;
para o mOS não faz diferença, porque o registrador não é exposto. Foi um CMPBR (`cbge`/`cbeq`) que explicou as duas
sequências divergentes do placar de 8 nov.: o QEMU executa, o mOS dá UDF, e o UDF está certo
([tradutor-arm64-pendencias.md](../../tradutor-arm64-pendencias.md)).

## Hints e PAC

Todo HINT não alocado é NOP, como o ARM ARM manda (DGH, CHKFEAT, CLRBHB inclusive). PACIASP, AUTIASP, PACIBSP e os
demais da família HINT são NOP; os PAC* e AUT* de registrador são identidade; BRAA/BLRAA/RETAA desviam para o
endereço sem conferir; LDRAA/LDRAB carregam do endereço sem autenticar. Consequência: um binário que **depende** de uma
falha de autenticação (raro fora de testes de segurança) não a vê.

## Como acrescentar um recurso

1. Implemente no interpretador e no oráculo de teste ([decodificador-e-interpretador.md](decodificador-e-interpretador.md#como-acrescentar-ou-corrigir-uma-instrução)).
2. Acrescente em `A64_FEATURES`. Isso muda ao mesmo tempo o sysctl e o que o fuzzer espera que execute.
3. Se o recurso tem uma entrada `hw.optional.arm.FEAT_*` = 0 em `A64RT_SYSCTL_INTS`, tire-a de lá.
4. Rode o placar inteiro: a mudança em `A64_FEATURES` muda a classificação de casos de todos os grupos.
