# Tradutor arm64 → x86_64 do mOS

Objetivo: rodar no mOS (x86_64) apps do macOS que só existem para Apple Silicon (ex.: o `Codex.dmg`
principal, bottles do Homebrew sem versão Intel, e o dia em que os apps da meta pararem de sair para
Intel). É o papel inverso do Rosetta 2: o processo inteiro roda código arm64 traduzido.

## O que "100% completo" quer dizer aqui

Sem meio-termo, e com critério verificável:

1. **ISA.** Toda instrução A64 executável em EL0 dos recursos anunciados (lista `A64_FEATURES` em
   `userland/a64/a64.h`: o conjunto do Apple M1 mais BF16/I8MM do M2) está implementada com a semântica
   do ARM ARM, inclusive flags, saturação (`QC`), FPCR (RMode/FZ/FZ16/DN/AHP), FPSR, NaN do ARM,
   divisão por zero = 0, conversões saturantes, monitor exclusivo, LSE/LSE2, RCpc, PAC (ver abaixo).
   Toda codificação fora deles é `A64_EXIT_UDF` (SIGILL), nunca ignorada.
2. **Verificação.** Cada classe de instrução tem teste contra o oráculo (QEMU `qemu-system-aarch64`,
   `-cpu max`, rodando o mesmo programa bare-metal) e fuzzing diferencial interpretador × JIT × oráculo.
   O placar fica na seção [Estado](#estado).
3. **Processo.** Um Mach-O arm64 (ou o slice arm64 de um universal sem slice x86_64) roda no mOS como
   processo normal: threads, sinais com `ucontext` arm64, TLS, `dlopen`, exceções C++/ObjC/Swift,
   código gerado em tempo de execução (V8/JSC/wasm com `MAP_JIT` + `sys_icache_invalidate`), `fork`/
   `exec`, `sysctl hw.optional.*` coerente com o que é implementado.
4. **Bibliotecas do sistema.** Tudo o que o mOS fornece aos apps (libSystem.mos e os dylibs/frameworks
   que o mOS instala: Swift, libc++, ICU, sqlite...) tem build arm64, porque o processo é todo arm64
   (não existe mistura arm64↔x86_64 dentro de um processo — ver "Por que o processo inteiro").
5. **Aceitação final.** Os slices arm64 dos apps da meta (`docs/compat-apps.md`) chegam ao mesmo ponto
   que os slices x86_64 chegam hoje.

## Por que o processo inteiro é arm64

Chamar o libSystem x86_64 direto do código arm64 exigiria converter a convenção de chamada sem saber a
assinatura: AAPCS64 da Apple × System V divergem em variádicos (a Apple põe todos na pilha), structs
(HFA em até 4 registradores FP × classificação por eightbyte), `long double`, retorno indireto (x8 ×
rdi oculto), callbacks/IMPs/blocks vindos do lado nativo. Não há como fazer isso correto em geral sem
recompilar (é por isso que o ARM64EC do Windows exige thunks gerados pelo compilador). Então, como no
Rosetta, **todo** o código do processo é arm64 e a única fronteira é a das syscalls.

## Arquitetura

```
 processo arm64 no mOS
 ┌──────────────────────────────────────────────────────────────────────┐
 │ app arm64 + dylibs arm64 do app + libSystem-arm64.mos (guest)        │  ← só dados para o x86
 ├──────────────────────────────────────────────────────────────────────┤
 │ a64rt.mos (x86_64): carregador → motor (interp/JIT) → ponte de        │
 │ syscalls (svc → int 0x80), sinais, threads, TLS, invalidação de cache │
 └──────────────────────────────────────────────────────────────────────┘
                 kernel do mOS (macho.c reconhece arm64 e monta o processo)
```

- **Mapeamento de memória 1:1.** Endereço do guest = endereço do host. Loads/stores traduzidos acessam
  o ponteiro direto. Falhas viram exceção do host; o motor reconstrói o estado do guest e o runtime
  entrega SIGSEGV/SIGBUS ao handler arm64 com o `pc` exato (V8/wasm dependem disso).
- **Modelo de memória.** O x86 (TSO) é mais forte que o ARM: load-load, store-store e load-store já
  estão ordenados. `mfence` só entra onde o ARM exige store→load: `DMB`/`DSB` com `(CRm & 3) == 3`
  (SY, ISH, NSH, OSH) e o store RCsc (`STLR` e `STLLR`; sem LORegion os dois são iguais). `DMB`/`DSB`
  LD e ST não levam `mfence`. `SSBB`, `PSSBB` e `SB` viram `lfence`. `LDAR`/`LDAPR` são load comum.
  Exclusivos: cada `LDXR`/`LDXP` arma uma época no intervalo exato dos bytes. Qualquer store que
  sobreponha (inclusive o mesmo valor, na mesma thread ou em outra) faz o `STXR`/`STXP` falhar.
  Falha espúria continua permitida. O grânulo não é a linha de cache, para dois endereços diferentes
  não entrarem em livelock. Sinal, SVC, fork e a troca de contexto derrubam a reserva. LSE → `lock
  xadd/cmpxchg` em laço, e o store também derruba exclusivos que cubram o endereço.
- **PAC.** Anunciamos FEAT_PAuth com algoritmo "identidade": PAC* não alteram o ponteiro, AUT* sempre
  autenticam, XPAC* limpam nada. É uma implementação válida (o algoritmo é IMPLEMENTATION DEFINED) e
  roda arm64 e arm64e. `BLRAA/RETAA/LDRAA...` são implementados com essa semântica.
- **BTI** é aceito e não imposto (válido enquanto as páginas não são "guarded"; o mOS não marca).
- **Contadores/sistema.** `CNTVCT_EL0`/`CNTVCTSS_EL0` a 24 MHz, `CNTFRQ_EL0` = 24 MHz, `DCZID_EL0` =
  bloco de 64 bytes, `CTR_EL0` = `0x84448004` (valor lido em M1 Icestorm e Firestorm: IminLine/DminLine = 64 B, CWG/ERG = 64 B, L1Ip VIPT, DIC = IDC = 0), `MIDR_EL1`
  via `mrs` em EL0 é UNDEFINED (como no macOS).

### Contrato entre as partes

Está em `userland/a64/a64.h` (estado da CPU, códigos de saída, regra de reinício após falha, API das
primitivas de FP, serviços do hospedeiro, recuperação de estado do JIT). Ler antes de qualquer coisa.
Regras de mudança: só acrescentar; mudar semântica existente → avisar a sessão coordenadora.

### Convenção de syscall do libSystem arm64

O libSystem x86_64 chama o kernel com `int 0x80`, número em `rax`, argumentos `rdi rsi rdx r10 r8`.
O libSystem arm64 usa **`svc #0x4d4f`** com número em `x8`, argumentos `x0..x4` (até `x5` se surgir um
sexto) e resultado em `x0`; o runtime traduz 1:1 para `int 0x80`. `svc #0x80` (Darwin cru, número em
`x16`, erro no bit C) é tratado pelo runtime da mesma forma que o kernel trata syscalls Darwin cruas
de apps x86_64.

## Frentes de trabalho (sessões em paralelo)

Cada frente é dona dos seus arquivos; ninguém edita arquivo de outra frente sem combinar. Todas usam o
mesmo checkout (`use_worktree: false`, commit com pathspec — ver memória "Commit com pathspec").

| Frente | Dona de | Entrega |
|---|---|---|
| INT | `userland/a64/interp_int*.c` | dados imediato/registrador, desvios, sistema (MRS/MSR/HINT/barreiras/DC/IC/PAC/BTI), loads/stores inteiros, exclusivos, LSE, RCpc, CRC32, FlagM |
| FP | `userland/a64/interp_fp*.c`, `userland/a64/a64_fp*.c` | todas as primitivas `a64_fp_*` (bit-exatas, sem usar a FPU do host onde ela diverge do ARM), grupos de FP escalar e conversões |
| SIMD | `userland/a64/interp_simd*.c` | AdvSIMD vetorial e escalar inteiro/FP (usando `a64_fp_*`), permutações, TBL/TBX, loads/stores estruturados, AES/SHA1/SHA256/SHA512/SHA3/PMULL, dot product, I8MM, BF16, FHM, FCMA, RDM |
| JIT | `userland/a64/jit*.c`, `userland/a64/engine.c` | tradutor de blocos para x86_64 com cache, encadeamento, fallback para o interpretador, recuperação de estado em falha, invalidação |
| TESTES | `tools/a64test.c`, `tools/build-a64test.ps1`, `tools/a64oracle/`, `tools/a64fuzz*` | oráculo QEMU bare-metal, fuzzing diferencial, suíte C compilada para x86_64 e arm64 comparando saídas, placar |
| RUNTIME | `userland/a64rt/`, partes arm64 de `kernel/compat/macho.c` e o que o kernel precisar | processo arm64 de ponta a ponta no mOS e no `machotest` |
| LIBSYS | `tools/build-libsystem-arm64.ps1`, `*_arm64.S` e `#if __aarch64__` no `userland/libsystem`, builds arm64 das libs do sistema | libSystem e demais bibliotecas do mOS em arm64 com ABI da Apple |

Testes de cada frente: arquivos novos em `tools/a64tests/` com prefixo da frente (`int_*.S`, `fp_*.c`,
`simd_*.c`, `jit_*.S`). A frente TESTES é dona do harness e do oráculo, e as outras só acrescentam
testes.

## Como testar

```
powershell -ExecutionPolicy Bypass -File tools/build-a64test.ps1          # -Jit liga o JIT
build/a64test.exe build/a64tests/hello.elf                                  # --trace, --budget N
```

Programas de teste são ELF AArch64 estáticos (`-mcpu=apple_m2`, base `0x200000000`), com `crt.S` e
`a64t.h`. Syscalls do harness: `svc #0x80` com `x16` = 1 exit, 4 write, `0x4000` despeja o estado
inteiro (x0..x30, sp, nzcv, fpcr, fpsr, v0..v31) no mesmo formato do oráculo. Sem tocar em
registradores: `svc #0x4001` = dump, `svc #0x4002` = exit(0). A pilha fica num endereço fixo
(`FZ_STACK_VA` em `tools/a64oracle/fz.h`), então `sp`/`argv` são iguais no harness e no oráculo.

## Verificação (frente TESTES)

Tudo roda no Windows, sem mOS. Um comando refaz tudo e atualiza o [placar](#estado):

```
powershell -ExecutionPolicy Bypass -File tools/a64placar.ps1 [-Jit] [-Casos 2000] [-K 8]
```

### Oráculo QEMU (`tools/a64oracle/`)

`mon.S` + `mon.c` são um monitor bare-metal para `qemu-system-aarch64 -M virt -cpu max` (EL1, MMU
4 KiB, VA de 48 bits, TBI0 = 0) que roda o **mesmo ELF** do a64test em **EL0 de verdade** e imprime a
mesma saída byte a byte: mesmas syscalls, mesmo dump, mesmos textos e códigos de saída para
UDF (132), BRK (133), HLT (132) e FAULT (139). E/S por semihosting; o ELF entra como blob cru
(`-device loader`), com os PT_LOAD mapeados nos mesmos blocos de 64 KiB que o a64test aloca.

```
powershell -File tools/a64oracle.ps1 build/a64tests/x.elf     # saída do QEMU, igual à do a64test
powershell -File tools/a64cmp.ps1 build/a64tests/x.elf [-Jit]  # a64test (interp, jit) × QEMU
```

`a64cmp` roda o a64test com `--argv0 prog` (o monitor passa `argv = {"prog"}`). Um teste que por
natureza não bate com o QEMU (valores do M1, contadores) marca no fonte `a64cmp: nao-comparavel`;
o placar então exige saída 0 (autoverificação); com `-Jit`, exige que o JIT dê exatamente a saída do interpretador (qualquer código: os testes de falha saem com 139).

EL0 configurado como o XNU (`SCTLR_EL1_REQUIRED`): SA0 = 1, nAA = 0, UCI = 1, UMA = 0, EnRCTX = 0,
TSCXT = 1, MOPS desligado; chaves de PAC desligadas (EnIA/IB/DA/DB = 0), que é exatamente a semântica
"identidade" (PAC*/AUT* não mudam o ponteiro; XPAC* removem o campo como no hardware); SVE/SME com
trap (→ UDF); CNTVCT/CNTPCT legíveis. O monitor emula por trap: `MRS CTR_EL0` (0x84448004, o valor
da frente INT), `DC ZVA` (bloco de 64 B), WFI/WFE (continua, como YIELD).

Limitações conhecidas do oráculo (QEMU 11.1 para Windows) — cada uma tratada no fuzzer, nunca
escondida como "bate":

| Limitação | Tratamento |
|---|---|
| FMA "hardfloat": com FPSR.IXC ligado, RN e entradas normais, o QEMU calcula muladd f32/f64 com o `fma()` estático do mingw, que arredonda duas vezes | casos de FMA começam com IXC = 0 (escalar e lane 0 exatos); FMLA/FMLS/FRECPS/FCMLA vetoriais divergentes são refeitos lane a lane com as lanes anteriores zeradas (exatas, IXC limpo); o que não dá para isolar vira a coluna **FMA?**; a suíte C compara a linha `fma` só com o x86_64 |
| não implementa SCTLR.SA0 (sp desalinhado como base) | o fuzzer só gera sp inicial alinhado; numa sequência em que um pré/pós-índice desalinha o sp, "nós FAULT com addr = sp" × "QEMU segue" corta a comparação ali; SA0 fica com os testes da INT |
| STXR com monitor aberto não verifica alinhamento/tradução | aceita "abort" × "status 1 sem acesso" (IMPLEMENTATION DEFINED no ARM). Vale também quando o STXR* está no rascunho, depois de um BR/RET: o QEMU segue e pode dar UDF na palavra seguinte; o caso deixa de ser comparável (`regress_br_reg_d65f0160.S`) |
| DC CVAC/CVAU/CIVAC e IC IVAU não sondam o endereço | aceita "nós FAULT" × "QEMU segue" com o resto igual; DC CVAP/CVADP o QEMU sonda: estrito |
| DCZID_EL0 = 512 B + DZP=1 (efeito do trap do DC ZVA), CNTFRQ 62,5 MHz, contadores de tempo, PACGA (QARMA) | fora do gerador; valores do M1 ficam nos testes próprios (`int_sys.S`) |
| `-cpu max` tem recursos que não anunciamos (SVE, SME, MTE, MOPS, AFP, XS, SPECRES, FP8, LUT, FPRCVT...) | validade pelo LLVM (abaixo): o que o LLVM com os nossos recursos não conhece tem que ser UDF; um `MSR FPCR` que deixa AH/FIZ/NEP/EBF ligados no QEMU torna o caso não comparável |
| console de semihosting troca LF por CRLF | desfeito em `common.ps1` (troca exata) |
| (harness) o Windows mapeia 0x7FFE0000..0x7FFEFFFF (KUSER_SHARED_DATA) em todo processo e o a64test não consegue reservar | "QEMU FAULT ali" × "nós seguimos" é tolerado |
| (harness) UDF nosso numa palavra executada fora do caso (desvio para o rascunho, que executa dados) | se o LLVM com os nossos recursos não conhece a palavra (MTE, HBC, SM3, CMPBR...), o UDF conta como correto, mesmo se o QEMU executa a palavra (o `-cpu max` tem o recurso) e só dá UDF mais adiante (`regress_br_reg_503c5df0.S`, `regress_dp_csel_33e9fc55.S`) |

### Fuzzing diferencial (`tools/a64fuzz.c` → `build/a64fuzz.exe`)

```
build/a64fuzz.exe [--grupo G|INT|FP|SIMD|prefixo*]... [--casos N] [--k K] [--semente S] [--jit]
                  [--salvar] [--max-salvos M] [--relatorio x.tsv] [--exemplos x.txt] [--listar]
```

- **Grupos**: 93 classes de codificação da árvore do ARM ARM (C4.1), cada uma uma máscara/valor
  (`--listar`), mais moldes extras para sysregs de EL0, PSTATE, DC/IC, desvios com PAC, hints.
- **Validade**: para cada grupo são geradas 6× mais palavras e o `llvm-objdump` (LLVM 23) classifica
  duas vezes — com `+v8a,+lor` + os recursos de `A64_FEATURES` e com `+all`; ~85% dos casos usam uma
  palavra válida, o resto é aleatório dentro do grupo (cobre o que tem que dar UDF). Esperado: UDF se
  a palavra é `udf`, o LLVM com os nossos recursos não a conhece, é sysreg genérico que só tem nome com
  `+all`, ou (K=1) o QEMU dá UDF; senão, o mesmo estado do QEMU. Sequências usam só palavras válidas e
  sem FMA fora da 1ª posição.
- **Caso**: estado inicial aleatório (inteiros especiais, ponteiros para o rascunho, f16/f32/f64
  especiais por lane, FPCR com RMode/FZ/FZ16/DN/AHP, FPSR, NZCV, DIT/SSBS, TPIDR_EL0), K instruções
  em `0x2E0008000` numa página cheia de `brk #0xA64` (desvio para fora do caso para ali), rascunho
  determinístico de 16 KiB em `0x2E0100000`. Compara x0..x30, sp, NZCV, FPCR, FPSR, DIT/SSBS,
  TPIDR_EL0, v0..v31, hash do rascunho, tipo de saída, pc e imediato; em FAULT, o estado tem que estar
  intacto (regra de reinício do contrato).
- **Lote**: dezenas de milhares de casos por boot do QEMU (~4 mil casos/s nos três motores); um
  diretório temporário por processo (várias sessões rodam o fuzzer ao mesmo tempo).
- **Sequências** (`--k 8`): instruções válidas misturadas; o que diverge é minimizado (instruções
  viram NOP enquanto a divergência persiste) e, com `--salvar`, vira
  `tools/a64tests/regress_<grupo>_<insn>.S` — estado inicial, página de código e rascunho nos mesmos
  endereços (linker script `tools/a64oracle/regress.ld`), reproduzível com `a64cmp`.

### Suíte diferencial C (`tools/a64oracle/csuite/`)

`c_int` (8..128 bits, overflow, divisão, bits, bitfields), `c_fp` (aritmética IEEE com especiais,
conversões, arredondamentos, FMA, libm própria em `m.h`), `c_str` (memória/strings próprias,
parsing, quick/merge/heapsort), `c_rec` (recursão, ponteiros de função, switch, variádicos, HFA e
structs grandes), `c_jmp` (setjmp/longjmp próprios em asm), `c_atom` (C11 8..128 bits, LSE),
`c_vec` (laços que o `-O3` vetoriza). Cada um compila para x86_64-windows (referência nativa) e
aarch64 `-O0/-O2/-O3`; as saídas têm que ser iguais no a64test (interp/JIT) e no QEMU.

```
powershell -File tools/a64oracle/csuite/run.ps1 [-Jit] [-Programa c_fp]
```

## Runtime: processo arm64 de ponta a ponta (frente RUNTIME)

Contrato kernel ↔ runtime ↔ libSystem arm64 em `userland/a64rt/a64rt_abi.h` (layout, `a64rt_boot_t`, syscalls
próprias `0x4D00..`, ucontext/mcontext64 do Darwin arm64, ESR, tabela de sysctl).

- **Kernel (`kernel/compat/macho.c`).** `choose_arch`: x86_64 sempre que houver; arm64/arm64e quando é o único slice,
  ou forçado com `MOS_ARCH=arm64` no ambiente do processo (ou o arquivo `/Sistema/Biblioteca/a64/preferir-arm64`).
  Um libSystem por arquitetura (`ls_db`; o arm64 vem do disco em `/Sistema/Biblioteca/a64/libSystem.mos`,
  `R_AARCH64_RELATIVE`), slices das dylibs da mesma arquitetura, chained fixups arm64e (formatos 1, 12 e 13;
  autenticados viram ponteiros puros), rebase com o byte alto preservado (TBI: RTTI não único da libc++),
  stubs de símbolo ausente em arm64. O runtime `/Sistema/Biblioteca/a64/a64rt.mos` entra em `A64RT_BASE` (montado
  uma vez, cópia na escrita) com uma pilha do host de 1 MiB alinhada; a thread começa nele com `rdi = a64rt_boot_t*`.

  **Formatos de ponteiro encadeado.** A decodificação está em `kernel/compat/chained_ptr.h`, com os números da enum
  pública do dyld: 2 (`DYLD_CHAINED_PTR_64`, rebase por vmaddr), 6 (`_64_OFFSET`), 1 (`ARM64E`: rebase comum por
  vmaddr, autenticado por deslocamento), 9 (`ARM64E_USERLAND`: todo rebase por deslocamento, bind com ordinal de 16
  bits) e 12 (`ARM64E_USERLAND24`: como o 9, ordinal de 24 bits). O 13 (`ARM64E_SHARED_CACHE`) tem outro desenho e só
  existe no cache compartilhado; ele e os formatos de kernel/firmware são recusados com mensagem. Até 15 nov. o código
  recusava o 9, lia o ordinal do 12 com 16 bits e tratava o 13 como se fosse o 12. Teste: `tools/chained_ptr_test.c`
  (41 casos, valores montados com bitfields; com a regra antiga 3 falham). Com argumentos, o mesmo teste percorre as
  cadeias de Mach-O reais: o arm64e da meta (`libswiftCompatibilitySpan.dylib` do Setapp, formato 1, 54 rebases
  autenticados e 8 binds) e uma amostra de 57 Mach-O dos apps (formatos 1, 2 e 6): 150/150, nenhum ponteiro fora da
  imagem nem cadeia fora da página; um decodificador que ignora o bit auth dá 54 fora da regra. Ponta a ponta no machotest do Linux só o
  formato 2 (`ld64.lld -fixup_chains`, x86_64): o lld não gera chained fixups de arm64e. Nos 2,9 GB de apps de
  `build/corpus` não há slice arm64e; todos os arm64 usam o 6.
- **Runtime (`userland/a64rt`, `tools/build-a64rt.ps1`).** Laço `a64_run` por thread (o `rt_thread_t` mora na base
  da pilha do host: `rsp & ~(1 MiB-1)`); `svc #0x4d4f` → `int 0x80` 1:1; `svc #0x80` Darwin cru (processo, E/S de
  arquivo, ids, sockets e TSD; a lista em `docs/tradutor-arm64-pendencias.md` §7; o resto SIGSYS); threads (`SYS_THREAD_CREATE` com estado guest, TPIDRRO pelo
  `0x4D00`); sinais com tratadores próprios no host e quadro arm64 do Darwin na pilha/sigaltstack do guest, SA_RESTART
  decidido pelo runtime, faltas com far/esr (JIT: `a64_jit_write_fault` → `a64_jit_recover` → `a64_jit_unwind`;
  interpretador: estado já no início da instrução + volta ao laço), UDF/HLT → SIGILL, BRK → SIGTRAP com o imediato
  no ESR; `THREADCTL GETSTATE` em formato arm64; `munmap`/`mach_vm_protect` invalidam traduções; fork/exec/
  posix_spawn passam pelo kernel (x86_64 ↔ arm64 nos dois sentidos). `MOS_A64_ENGINE=interp|jit` escolhe o motor.
- **Limites conhecidos.** A rede de SMC do JIT existe (`PTE_JWP`): página traduzida perde a escrita e a
  falta vira invalidação. `MAP_JIT` + `pthread_jit_write_protect_np` valem por thread, só nessas faixas;
  página MAP_JIT ainda não executada continua gravável. Não há commpage arm64 (a
  região baixa não é do usuário no mOS). A página vista pelo processo arm64 é de 16 KiB de verdade
  nas operações de memória (contrato em `docs/pagesize-arm64.md`); o kernel continua em 4 KiB.

Testes:
```
build/a64rt-test/run.sh <mach-o arm64> [args]       # machotest (MOS_A64_ENGINE, MOS_A64_DEBUG=1|2, MOS_ARCH=arm64)
.\build.ps1 -OutDir build-a64; .\tools\build-a64rt-teste.ps1 -OutDir build-a64 [-Real <binário>]
.\run.ps1 -Headless -Memory 1536 -Image build-a64/mOS.img -Serial build-a64/serial.log -Accel whpx
```
Na VM a partir do Linux (15 nov.): `tools/build.sh --out build/linux-a64` e `tools/a64rt-teste-vm.sh build/linux-a64`
(ESP sem `/Aplicativos`, QEMU com KVM, jobs do launchd no boot): `tests-a64rt` 0 falhas e `abi.mm` 0 falhas, com o
interpretador e com o JIT (4 de 4). Para chegar lá: o kernel não escreve mais na página COW da pilha do host na troca
de contexto (pânico no fork), o pipe manda SIGPIPE, o `SYS_VFORK` do libSystem arm64 vira fork no runtime, o libSystem
pega a pasta do kernel (file action chdir do posix_spawn) e o `chdir` avisa o kernel, e o teste usa
`pthread_jit_write_protect_np` como no macOS. Neste host o QEMU às vezes para no OVMF ou cai; o script refaz a partida. Com um terceiro argumento, o script roda também um
binário arm64 real (`MOS_ARCH=arm64`), como o `-Real` do `.ps1`. Pelas regras do time a VM com imagem completa só roda
no build final (`/home/thiago/OpenBot/Shared/mos-time/build-final.sh`); o Codex CLI arm64 fica para essa rodada.

App arm64 real no machotest do Linux (15 nov.): o Codex CLI oficial 0.167.0 (`codex-aarch64-apple-darwin`, Rust)
pelo tradutor, com `MOS_ARCH=arm64`: `codex --version` imprime `codex-cli 0.167.0` e sai 0, e `codex login status`
imprime `Not logged in` (sai 1, como o x86_64). Os 12 apps da meta não ligam nenhum dos 34 frameworks que o carregador
não reconhece pelo nome (lista do Bruno, comparada com o Darling); a varredura dos Mach-O da ESP achou 0.

No Linux (sem VM): `tools/a64rt-testes.sh` compila o machotest, o `a64rt.mos`, o libSystem arm64
(`tools/build-libsystem-arm64.sh`) e roda `tests-a64libsys/abi.mm` (critério: `libsys-abi: 0 falhas`, 40 verificações
em 15 nov., interpretador e JIT) e `tests-a64rt` como informativo: o machotest do Linux não emula `alarm`, `fork`,
SIGPIPE nem a entrega do pendente ao desbloquear, e o teste para no `read` que espera o SIGALRM.

`userland/tests-a64rt/main.cpp` (zig c++ -target aarch64-macos): threads, mutex, thread_local, sinais (raise,
máscara, pendentes, pthread_kill, SIGSEGV com far/esr e mcontext alterado, brk, udf, sigaltstack), exceções C++
(também dentro de thread), uname/sysctl, página de 16 KiB (`pagina`), posix_spawn arm64→x86_64 e arm64→arm64.

## libSystem e bibliotecas do sistema em arm64 (frente LIBSYS)

**Forma do build.** `tools/build-libsystem-arm64.ps1` (Windows) e `tools/build-libsystem-arm64.sh` (Linux) →
`build/libSystem-arm64.mos`; o `build.ps1` e o `tools/build.sh` passaram a compilá-lo (antes o `build.ps1` só copiava
um arquivo que já estivesse em `build/`, e o build arm64 não compilava na `main` desde os fontes novos: 44 arquivos).
Os grupos e os `-I` são os do libSystem x86 do `tools/build.sh`; os fontes com a convenção Swift do x86_64 escrita à
mão (`swiftui_*.c`, `string_fdn.c`, `foundation_swift_data.c`, `combine_link.c`, `combine_meta.*`) ficam fora do arm64:
lá esses tipos vêm das bibliotecas Swift arm64. O `.sh` rodou em 15 nov. O `.ps1` rodou no PowerShell 7.7 do Linux, numa cópia com `\` trocado por `/` e o
`Resolve-MosZig` apontando para o zig local: o blob saiu com os mesmos 16469 símbolos globais, 0 indefinidos e 12453
`R_AARCH64_RELATIVE` do `.sh`. Não rodou no Windows. O blob sai no MESMO formato do x86
(ELF64 static-pie ligado em 0, só relocações RELATIVE no `DT_RELA`, `.symtab` com os mesmos nomes sem o `_` do Mach-O,
entrada `cx_start`), com `e_machine = EM_AARCH64` e `R_AARCH64_RELATIVE` (1027). O build.ps1 o põe em
`/Sistema/Biblioteca/a64/libSystem.mos`. O ponto central é o **triplo `arm64-apple-macos11-elf`**: o clang e o LLVM
decidem a ABI pelo SO do triplo (Darwin) e o contêiner pelo ambiente (`-elf`), então o código é o de
`-target aarch64-macos` — Darwin PCS completo: variádicos na pilha, argumentos pequenos estendidos pelo chamador,
empacotamento na pilha pelo tamanho natural, x18 nunca usado, `char` com sinal, `long double` = double, va_list =
`char*`, HFA em v0..v3, retorno indireto em x8. O ELF puro com `-target-abi darwinpcs` **não serve**: o va_list e o
va_start continuam os do AAPCS e os variádicos saem errados (conferido no assembly). Flags: `-mcpu=apple-m1`,
`-fPIC -ffixed-x18 -fsigned-char -funwind-tables`; compilação em paralelo por arquivo e `zig ld.lld -pie
--no-dynamic-linker`. O script confere no fim que só há `R_AARCH64_RELATIVE` e nenhum símbolo indefinido.

**Verificação da ABI.** `tools/check-abi-arm64.ps1` compila cada `.c` do `userland/libsystem` das duas formas
(`arm64-apple-macos11` Mach-O × `arm64-apple-macos11-elf`) até o IR do LLVM e compara: a ABI de C (classificação,
HFA, sret, byval, signext/zeroext, layout de structs) fica escrita no IR e o backend escolhe a convenção pelo SO.
Diferenças aceitas, por não serem ABI: triplo/datalayout (mangling `m:o` × `m:e`), alinhamento *preferido* de
i8/i16 em globais e variáveis locais, `llvm.used` × `llvm.compiler.used`. Placar: **99/99 arquivos iguais, 8040
funções**.

**O que mudou no libSystem (só `#if defined(__aarch64__)`, o x86 compila igual).**
- `sys.h`: `cx_syscall` com `svc #0x4d4f` (x8, x0..x4); `kshim/tls_shim.h`: `rdtsc` → `CNTVCT_EL0`.
- asm próprio em `*_arm64.S` (vazios no build x86): `objc_msg_arm64.S` (objc_msgSend/Super/Super2/msgLookup;
  guarda x0..x8 e q0..q7; nil zera x0/x1/d0..d3; `_stret`/`_fpret` são sinônimos), `objc_tramp_arm64.S` (trampolins
  de 32 bytes do `imp_implementationWithBlock`: `x1 = x0`, `x0 = bloco`, `br [bloco+16]`), `sigjmp_arm64.S` (jmp_buf
  do Darwin arm64: x19..x28, fp/lr, sp, d8..d15, máscara em +0xB0), `tlv_arm64.S` (`_tlv_bootstrap` e
  `cx_tlv_bootstrap`: x0 = descritor → x0, preserva x1..x28, fp, lr, q0..q31 e FPSR/FPCR; `__chkstk_darwin`),
  `libc_arm64.S` (memcpy/memmove/memset; `sys_icache_invalidate` = DC CVAU + DSB + IC IVAU + DSB + ISB pelas linhas
  do CTR_EL0; `sys_dcache_flush` = DC CIVAC), `ffi_arm64.S` (`cx_a64_call` do NSInvocation).
- asm inline em C: getters swiftcc (`compat_agentes.c`: self em x20, resultado indireto em x8), `cx_const_fwd`
  (`constobjs.c`), fibras do Metal (`mtlexec.c`: x19..x30 + d8..d15), `feclearexcept`/`feraiseexcept` no FPSR,
  `yield` no lugar de `pause`, cpuid/rdrand → 0 (`kernel/net/crypto.c`), TSD no `TPIDRRO_EL0` (escrito pelo
  `A64RT_SYS_SET_TSD`, lido com `mrs` e `& ~7`, como a Apple), pilha das threads alinhada a 16 sem retorno falso.
- ABI em C: o `MSG()` do `objc.h` chama o objc_msgSend com o protótipo exato montado dos tipos dos argumentos (o
  cast variádico mandaria tudo para a pilha); `objc_msgSend_stret` com ponteiro explícito virou a forma de retorno de
  struct (certa nas duas arquiteturas); NSInvocation com o PCS da Apple (HFA, x8, cópia de structs > 16 bytes,
  pilha empacotada, extensão de char/short); aliases (`__attribute__((alias))` não existe no triplo Darwin) viraram
  funções; `__builtin_setjmp` → `_setjmp`.
- libm: a do **musl 1.2.5** (`userland/third_party/musl`, [runtime-c-cxx.md](runtime-c-cxx.md)), com o mesmo triplo
  Darwin (long double = double). O **compiler-rt do zig** (bitcode `aarch64-macos`, baixado para o mesmo triplo ELF)
  continua para `__udivti3` & cia.; os símbolos de libm dele são fracos e perdem para os do musl. Os símbolos
  fracos/hidden do compiler-rt são promovidos a GLOBAL/default no script (o carregador só indexa GLOBAL, e o lld
  aplicava hidden ao memcpy do libSystem).
- Desenrolar: o **libunwind do LLVM** (o do zig) entra no blob: C/C++ no modo Apple (compact unwind + DWARF das
  imagens Mach-O por `_dyld_find_unwind_sections`), `.S` sem `__APPLE__`. Para um pc dentro do próprio libSystem,
  `_dyld_find_unwind_sections` (dlfcn.c) devolve o `.eh_frame` do blob (`cx_ls_unwind_sections`, unwind_ls.c; o
  deslocamento é gravado depois do link por `tools/patch-ehframe.ps1`). Exceções C++ atravessam quadros do libSystem
  (qsort, dispatch, NSInvocation). O libSystem **x86_64 também** recebeu o mesmo libunwind (`tools/build-libsystem.ps1`,
  triplo `x86_64-apple-macos11-elf`): antes o `_Unwind_RaiseException` era um stub e toda exceção virava terminate.
- Exceções Objective-C (`objc_exc.c`, as duas arquiteturas), como o objc-exception.mm da Apple: `objc_exception_throw`
  lança `{id, typeinfo ObjC}` pelo `__cxa_throw` da libc++abi do disco (achada por dlopen de `/usr/lib/libc++.1.dylib`),
  `__objc_personality_v0` é o `__gxx_personality_v0`, o `can_catch` do `objc_ehtype_vtable` casa pela hierarquia
  (`OBJC_EHTYPE_id`, `OBJC_EHTYPE_$_NSException` e os do app), `objc_begin/end_catch`/`rethrow` da libc++abi, o
  preprocessador do `objc_setExceptionPreprocessor` e um terminate handler que chama o `NSSetUncaughtExceptionHandler` e
  imprime nome e motivo. Sem a libc++ no disco, imprime e aborta como antes.
- Hardware visto pelo processo: sysctl do Apple Silicon (`darwin_arm64.c`, de `A64RT_SYSCTL_INTS/STRS` e
  `A64_FEATURES`), `uname -m` = arm64, páginas de 16 KiB de verdade no guest (`docs/pagesize-arm64.md`:
  `vm_page_size`, `getpagesize`, `sysconf`, `host_page_size`, mmap/mprotect/munmap e a guarda de pthread).

**Demais bibliotecas.** `tools/build-libs-arm64.ps1` faz os slices arm64 (`build-libcxx.ps1`, `build-sqlite.ps1`,
`build-icu.ps1` com `-Arch arm64` → `build\<lib>-arm64`; WebKit.framework, cujo `wk_sys` ganhou `svc #0x4d4f`) e junta
com o x86_64 em binários **universais** nos caminhos da Apple (`build\universal\usr\lib\libc++.1.dylib`,
`libsqlite3.dylib`, `libicucore.A.dylib`, `System\Library\Frameworks\WebKit.framework`; `tools/lipo-mos.ps1` é o
`lipo -create`). O build.ps1 copia por cima das só x86_64; o carregador escolhe o slice do processo, sem caminho novo.

**Cadeia Swift.** Todos os scripts da variante com interop ObjC (`build-swift-full-objc`, `-runtime-objc`,
`-overlays-objc`, `-concurrency-objc`, `-foundation-objc`, `-combine-objc`, `-uikit-objc`, `build-swiftui-objc`,
`build-frameworks-objc`, `link-swift-dylibs-objc`, `link-swift-objc`) aceitam `-Arch arm64` (`tools/swift-arch.ps1`:
`arm64-apple-macos26` / `aarch64-macos`, módulo `arm64-apple-macos.swiftmodule`, saída em `build\swift-arm64\...`); sem o
parâmetro o x86_64 é o de sempre. `build-openswiftui-deps.ps1 -Arch arm64` faz só os objetos C/C++ nativos que o
SwiftUI.framework liga (Compute, OpenRenderBox, OpenSwiftUI_SPI, ctfont). `tools/build-swift-arm64.ps1` roda as etapas
arm64 (~1 h; o OpenSwiftUICore sozinho ~22 min) e junta com `lipo-mos` todo Mach-O presente em `build\swift\objc\dylib` e
`build\swift-arm64\objc\dylib` em `build\universal-swift` (38 binários, ~110 MB: `/usr/lib/swift/libswift*.dylib`, Combine,
SwiftUI, UIKit do Catalyst e `libswiftUIKit`, CoreData, CryptoKit, WebKit, ImageIO...); só entram na imagem com
`build.ps1 -ComSwift` (ou `MOS_COM_SWIFT=1`), e o `stage-chromeapp.ps1` copia os universais por cima. Não havia asm x86 nesses fontes além do `wk_sys`; o
`Foundation.h` do SDK passou a ter `BOOL` = `bool` quando `__OBJC_BOOL_IS_BOOL` (ObjC arm64, como o `objc/objc.h`).
Teste: `tools/build-swift-arm64-test.ps1` (os `userland/tests-swiftobjc/swift` e `foundation` ligados nas dylibs, como
binário da Apple): **13/13 e 23/23 no arm64 pelo tradutor**, iguais ao x86_64. A variante nativa sem ObjC
(`build-dispatch.ps1`, `build-cryptokit.ps1`, módulos de `build-openswiftui-deps.ps1`) só vai estática nos apps SwiftUI
x86_64 do próprio mOS e fica só x86_64.

**Testes** (`tools/build-libsys-arm64-test.ps1`, no machotest com o VFS do runtime): `userland/tests-a64libsys/abi.mm`
(o mesmo fonte em arm64 e x86_64 de referência): printf com 13 variádicos e long double, va_list repassado, sscanf,
NSStringFromRect (HFA), objc_msgSend com HFA/x8/float/16 argumentos/9º double na pilha/nil, NSInvocation com 16
argumentos, HFA e x8, `imp_implementationWithBlock`, dispatch_sync/async, exceção C++ atravessando o qsort do
libSystem, setjmp/siglongjmp, páginas de 16 KiB, MAP_JIT + `sys_icache_invalidate` com código trocado, sysctl, libm,
NSApplication/NSWindow/NSView (retângulo HFA de ida e volta), @throw/@catch/@finally (por classe, `id`, superclasse,
dentro de bloco do libSystem, com `catch(...)` do C++): **36/36 no arm64** (JIT e interpretador); no x86_64 de referência
35/36 (só o NSInvocation x86 com argumentos na pilha).
`userland/tests-a64libsys/dylibs.cpp`: libc++/libc++abi, sqlite, ICU e zlib carregados dos universais do disco: **6/6**.

**zlib.** `tools/build-zlib.ps1` compila o fonte oficial (zlib 1.3.2, `.tools\zlib-dl`) nos slices x86_64 e arm64. O
universal fica em `/usr/lib/libz.1.dylib`. O carregador não manda mais esse nome para o bottle do Homebrew.

**Pendências.** (1) Cadeia Swift: só falta rodar um app SwiftUI/Combine/Concurrency arm64 de verdade (os testes cobrem
stdlib, runtime e Foundation). (2) Achados no x86 pela referência, fora do tradutor:
o printf do libSystem x86 lê `long double` (80 bits) como 8 bytes e desalinha os argumentos seguintes; o NSInvocation x86
não passa argumentos na pilha (mais de 6 inteiros ou 8 FP).

## JIT (frente JIT)

Arquivos: `jit_core.c` (cache, despachante, threads, invalidação, recuperação), `jit_tr.c`
(tradução, cache de registradores, flags), `jit_simd.h` (AdvSIMD/FMOV exatos), `jit_x86.h`
(codificador), `jit.h` (interno). Liga com `-Jit` (`A64_HAVE_JIT`).

- **Bloco**: até 64 instruções, nunca cruza página de 4 KiB, termina em desvio/exceção/ISB.
  Duas passadas: a 1ª descobre o que é nativo; a 2ª emite com a vida das flags exata.
- **Fronteira dos blocos**: registradores do guest em `a64_cpu`, flags em `reserved[14]` no
  formato x86 (lahf/seto), r15 = `a64_cpu*`. Dentro do bloco: X0..X30/SP em 11 registradores
  do host (LRU); flags no EFLAGS em modo ADD (CF = C) ou SUB (CF = !C). Acessos à memória e
  instruções do interpretador contam como leitura de flags (estado exato em falha/saída).
- **Exclusivos e LSE** (`jit_atom.h`, `a64_xmon.c`): `LDXR`/`LDXP`/`STXR`/`STXP`/`CLREX` caem no interpretador, que arma uma época no intervalo exato (não um CAS do valor). `CAS`/`CASP`/`LDADD`/`SWP` e o restante do LSE continuam nativos (`lock cmpxchg`/`xadd`/`xchg`, laço de `cmpxchg`) e avisam o monitor em todo store. `LDAPR` é load. Alinhamento (atravessar 16 bytes) e SA0 como no INT, pelo caminho lento.
  Cada thread tem um gate do monitor (`A64_XMON_MAX` = 4096). No fim da thread o runtime chama `a64_xmon_release`, que
  solta a reserva e devolve o gate; a thread seguinte (o `thread_init` zera o `a64_cpu`) reusa um gate livre. Até 15 nov.
  os gates não voltavam: depois de 4096 threads criadas no processo, a seguinte ficava sem monitor e todo `STXR` dela
  falhava para sempre (laço LDXR/STXR sem fim). Teste: `test_thread_churn` em `tools/a64xmon_host.c` (6144 threads em
  sequência; antes 2058 falhavam e o teste travava).
- **FP** (`jit_simd.h`): escalar S/D e vetorial 4S/2S/2D com SSE/FMA3 só quando FPCR = RN e FZ = 0, sem flag do x86 além de PE e com resultado (cada lane) normal, finito e não-NaN; senão a instrução inteira vai ao interpretador. PE → IXC. FCMP/FCCMP: sem NaN (ucomis) e FZ = 0, NZCV montado direto em `reserved[14]`; FCSEL é seleção de bits. FCVTZS/ZU com faixa conferida nos bits (cvtt trunca como o ARM), SCVTF/UCVTF em RN, FCVT S↔D. FABS/FNEG/FMOV são operações de bits. MXCSR do host fica em 0x1F80.
- **Chamada leve**: SIMD/FP sem emissão nativa que só toca registradores V e FPCR/FPSR chama `a64_interp_exec` direto (`jit_h_exec`), gravando os GPRs sujos e descartando só os voláteis da ABI; UDF vai ao caminho lento. Ficam fora as classes que escrevem GPR ou NZCV.
- **Estatística do interpretador**: `a64_jit_fbstat(1)` + `a64_jit_fbstat_dump` (o runtime liga com `MOS_A64_DEBUG`; no harness `A64JIT_FBSTAT=1`) contam por classe de codificação o que ainda vai ao interpretador — é o guia para a próxima emissão nativa.
- **Pilha de retorno**: BL/BLR empilham (pc+4, stub de continuação encadeável) em 16 entradas por thread (`reserved[12]`); RET confere o topo. Cada desvio indireto tem a própria busca no cache de saltos.
- **Fallback**: o que não é nativo chama `a64_interp_exec` com estado sincronizado. Casos
  CONSTRAINED UNPREDICTABLE e escolhas da frente INT (SA0, nAA, padrão de acessos dos pares
  do FEAT_LSE2, LD1 elemento a elemento ao cruzar página) são espelhados: o caminho raro roda
  inteiro no interpretador ("caminho lento"), o comum é nativo.
- **Encadeamento**: saída direta = `jmp rel32` remendado atomicamente; desvios indiretos/RET
  pelo cache por thread (4096 entradas); pedido de parada testado em arestas para trás e
  indiretas (u64 de `reserved[15]`: baixo = runtime, alto = JIT).
- **Multithread**: cache compartilhado, trava global para tradução/encadeamento/invalidação;
  código só é reaproveitado no esvaziamento total, com todas as threads fora (quiescência).
- **Invalidação**: `a64_invalidate`/IC IVAU por intervalo (índice por página). O cache de saltos
  publica o ponteiro de código e só depois o pc; quem lê confere o pc de novo antes de saltar, e a
  invalidação dá um chute nas threads antes de soltar a trava. Rede de
  segurança: páginas com código traduzido ficam sem escrita; a falha de escrita devolve a
  escrita, agenda a invalidação e expulsa as threads. Depois de 4 vezes a página vira
  "volátil" e seus blocos conferem o próprio código na entrada.
- **Falhas**: cada acesso à memória é um ponto de falha (offset x86 → instrução guest, onde
  estão os registradores sujos e as flags). `a64_jit_recover` reconstrói o estado;
  `a64_jit_unwind` volta ao despachante a partir do contexto da falha.
- **Host** (fora do Windows): `a64_host_jit_alloc`, `a64_host_jit_wprotect`; o runtime chama
  `a64_jit_write_fault` no SIGSEGV, `a64_invalidate` em mprotect/munmap de código e
  `a64_jit_thread_exit` ao fim da thread (ver `a64.h`).
- **Depuração** (Windows): `A64JIT_STATS=1`, `A64JIT_NONATIVE=1`, `A64JIT_MAXINSNS=n`,
  `A64JIT_NOWP=1`, `A64JIT_FBLOG=1` (lista o que vai ao interpretador).

Harness Linux (15 nov.): `tools/a64host-testes.sh` compila `tools/a64host.c` e os ELF de `tools/a64tests` e exige a
mesma saída nos dois motores e o código esperado (0, ou 139/132 nos testes de FAULT/UDF): **55/55**.
`tools/a64fuzz_host.c` é o fuzzing interp × JIT sem oráculo (lotes de `fz.h`, os grupos do `a64fuzz.c` menos os que leem
contadores): 87 grupos com K=1 (sementes 11 e 23, 3000 casos) e 88 com K=6/K=8, **0 divergências** depois das três
correções abaixo. Achados e corrigidos em `jit_simd.h`: o 3same de FP half não olhava o bit 15 (3same_extra não
alocado virava FMUL/FADD 4H), e o despacho escalar não olhava o bit 24 (por elemento e deslocamento por imediato
viravam USHL Dd ou SCVTF). Cada um tem um teste que dá UDF nos dois motores (`jit_3same_extra_udf`,
`jit_udf_escalar_shift`, `jit_udf_escalar_elem`). `jit_rcpc2` / `jit_rcpc2_fault` cobrem LDAPUR/STLUR, CRC32/CRC32C e o
PAC identidade; uma cópia com a emissão sabotada falha no JIT e passa no interpretador, ou seja, o caminho nativo roda.

Harness macOS (2026-12-13, rodado em 2026-12-14). Dois caminhos:
- `tools/a64host.c` compila no macOS **x86_64** (`clang -arch x86_64`, roda no Rosetta 2): `mach_vm_region` no lugar
  do `/proc/self/maps`, o contexto do sinal pelo `__ss`/`__es` do Darwin e `MAP_FIXED` depois de conferir que a faixa
  está livre quando falta `MAP_FIXED_NOREPLACE`. Um build arm64 nativo não serve: os endereços fixos dos testes
  (`FZ_IMG_LO` 0x200000000, código em 0x2E0008000) caem dentro do shared cache do dyld (0x180000000..0x2E4000000).
  O `tools/a64host-testes.sh` tem um ramo `Darwin` (clang do Xcode; `A64HOST_OUT` escolhe a pasta de saída).
  **Rodado em 14 dez. num Apple M5 Max (macOS 27.2, Rosetta 2)**, interpretador × JIT:
  - `a64host-testes.sh`: **62/62** ok, tanto com a CPU padrão do Rosetta (SSE4.2, AES, PCLMUL; sem AVX/FMA/F16C/BMI)
    quanto com `ROSETTA_ADVERTISE_AVX=1` (anuncia FMA, AVX, F16C, AVX2, BMI1/2; sem SHA-NI). Sem AVX os caminhos
    nativos que pedem FMA/F16C ficam no interpretador, então a cobertura do JIT nesse modo é menor.
  - `a64fuzz_host` (interp × JIT, `tools/a64fuzz_host.c`): K=1 `--casos 1000 --semente 1213 todos` e K=8
    `--casos 300 --k 8` com as sementes 4242 e 9001, nos dois modos de CPU: **0 divergências**. Antes das correções
    abaixo, o K=8 semente 4242 dava 9 divergências de NZCV.
  - BENCH (sem AVX, instruções contadas pelo interpretador; interp → JIT): int 252 M, 2,85 s → 92,9 ms (~2 700 MIPS);
    mem 66,4 M, 820 → 24,7 ms (~2 700); call 41,5 M, 367 → 20,7 ms (~2 000); br 95 M, 1 363 → 19,6 ms (~4 800);
    leaf 40 M, 325 → 9,2 ms (~4 400). Uma rodada só, com outras sessões usando a máquina.
  - `a64hw_host --casos 300 --semente 777` repetido: 22 200 casos, 0 divergências.

  O que o Rosetta tem de diferente do Linux/QEMU (tratado no harness, não no tradutor):
  - A pilha principal do processo fica em algum ponto de [0x300000000, 0x310000000), com uma guarda de 56 MiB
    logo abaixo. Load/store de registrador com índice de 32 bits estendido chegam lá; uma escrita na pilha corrompia o
    harness e um acesso na guarda mata o processo sem SIGSEGV (o Rosetta não entrega o sinal, nem depois de a guarda
    virar um mapeamento PROT_NONE comum). Isso dava código 139 em ~30% das rodadas do grupo `simd.ls_regoff`. No
    macOS o `main` do harness passa a rodar o trabalho numa thread com pilha própria longe dali e enche a janela
    inteira com memória anônima RW zerada (só os buracos, a guarda e a parte morta da pilha principal), igual nos
    dois motores: lá nada falha, ao contrário do QEMU/Linux, onde a mesma faixa dá FAULT. Depois: 20/20 rodadas
    limpas e saídas iguais.
  - O RFLAGS do contexto do sinal não é exato quando o Rosetta acha as flags mortas: com `add`, acesso que falha e
    outro `add` sem leitura no meio, o sinal vem com as flags de uma instrução anterior (teste x86 de 6 linhas). O JIT
    guarda o NZCV no EFLAGS dentro do bloco e o `a64_jit_recover` lê esse RFLAGS, então um FAULT pode sair com o NZCV
    diferente do interpretador sem erro do JIT. O `a64fuzz_host` conta esses casos à parte no Rosetta (mesmo FAULT,
    só o `nzcv` diferente; 1 a 2 por rodada K=8 de 400 casos) e não os soma às divergências.

  Bugs do JIT achados com o K=8 nesta rodada, com teste em `tools/a64tests` (os dois falham com o JIT de antes):
  - Palavra SIMD/FP não alocada pela chamada leve: a chamada leve conta como nativa na vida das flags, então o NZCV de
    um SUBS anterior ficava morto e o UDF saía com o NZCV velho. Agora a palavra que dá UDF (decidido executando-a
    uma vez num estado de rascunho na tradução, `light_udf` em `jit_tr.c`) vai pelo fallback comum
    (`jit_udf_flags`, saída 132 com o estado impresso).
  - SQDMLAL/SQDMLSL/SQDMULL e SQDMULH/SQRDMULH por elemento de H: o `s_ld_m` replica a lane com `imul`, que muda CF/OF
    sem `fl_clobber`, e o NZCV vivo de um ADCS anterior se perdia (`jit_sqdmlal_flags`, CSET depois do SQDMLAL).
- `tools/a64hw_host.c` é um oráculo de **hardware** para o interpretador, num Mac com Apple Silicon: cada caso roda no
  interpretador e no próprio processador (instrução numa página `MAP_JIT`, mesmo endereço e mesmo estado) e compara
  x0..x30, sp, NZCV, FPCR, FPSR, v0..v31 e 48 KiB de memória. Usa os grupos do `a64fuzz` menos desvios, sistema,
  exclusivos e PAC (detalhes no topo do arquivo). Para o interpretador compilar no arm64, o `a64_xmon.c` e o
  `interp_int_br.c` ganharam ramos `#if` (o `.text` x86_64 dos dois ficou igual byte a byte, conferido com
  `zig objcopy`). Rodado num Apple M5 Max (macOS 27.2): `--casos 20000` em todos os 74 grupos (1,48 milhão de
  casos, 442 735 executados nos dois e comparados) e `--casos 150000 --semente 7` nos grupos `fp.*`, `simds.*` e
  `crypto.*` (3,9 milhões de casos, 751 413 comparados): **0 divergências** e 0 casos em que o mOS executa e o
  hardware dá UDF. O que o chip executa e o mOS dá UDF (9 369 casos) é o que o mOS não anuncia: CSSC
  (SMAX/UMAX/SMIN/UMIN de registrador, CTZ/CNT), MTE (STGP, SUBP/SUBPS/IRG/GMI) e SMULH/UMULH com o campo Ra diferente de 31 (o chip
  ignora o campo; o interpretador dá UDF). Ficam de fora, contados como "pulados": PAC/PACGA e os CONSTRAINED
  UNPREDICTABLE com escolha documentada em `interp_int_ls.c` (writeback com Rn == Rt, LDP com Rt == Rt2), em que
  este chip dá UDF. Comando: `clang -O2 -o /tmp/a64hw tools/a64hw_host.c userland/a64/a64_fp.c
  userland/a64/a64_xmon.c userland/a64/engine.c userland/a64/interp*.c && /tmp/a64hw --casos 20000`.

Rodada de 2026-12-14 no macOS (Apple M5 Max, macOS 27.2, harness x86_64 no Rosetta 2):
- **Suíte C com o processador como oráculo.** `tools/a64csuite-host.sh` compila cada `tools/a64oracle/csuite/c_*.c`
  em arm64 nativo do macOS (o oráculo), em x86_64 (Rosetta) e em ELF aarch64 -O0/-O2/-O3 para o `a64host`, e exige
  saída igual nos dez (o `rt.h` ganhou os ramos do macOS). `FBSTAT=1` grava o que o JIT ainda manda ao
  interpretador. Resultado: **7/7** programas iguais, com a CPU padrão do Rosetta e com `ROSETTA_ADVERTISE_AVX=1`.
- **CLZ/CLS sem LZCNT.** O JIT emitia `lzcnt` sem olhar o CPUID. Sem o recurso (ABM, CPUID 80000001h ECX bit 5),
  `F3 0F BD` executa como `bsr`. Medido no QEMU 11 do Mac com um kernel multiboot de 30 linhas: `lzcnt` de 1 e de
  0x80000000 dá 0 e 31 (os valores do `bsr`) no `-cpu Nehalem-v2,+fsgsbase,+rdrand`, o perfil padrão do
  `tools/qemu-mac.sh`, e 31 e 0 no `-cpu max`. Ou seja, na VM padrão todo CLZ/CLS traduzido pelo JIT saía errado.
  Agora o JIT lê o CPUID (`jit_g.lzcnt`) e, sem LZCNT, usa `bsr` + `cmovz` (`emit_clz` em `jit_tr.c`). O Rosetta
  executa LZCNT mas não o anuncia; `A64JIT_LZCNT=0|1` força um dos caminhos no harness (só com `A64_HOST_TOOL`).
  Não rodou na VM do mOS: o que foi medido é o `bsr` do TCG e os dois caminhos do JIT no Rosetta.
- **Nativos novos:** RBIT W/X (`bswap` e três trocas com máscara; era 100% das quedas de `c_int`),
  SCVTF/UCVTF/FCVTZS/FCVTZU de ponto fixo com registrador geral (a conversão do inteiro, ou o `cvtt`, com o fator
  2^±fbits exato; só RN e FZ = 0, como o resto do FP), FRINTA escalar S/D (o mesmo `s_fround` do vetor, que trata
  empate e zero com sinal) e FMADD/FMSUB/FNMADD/FNMSUB de S **sem FMA3 no host** (o Nehalem do `qemu-mac.sh` e o
  Rosetta padrão não têm): o produto em double é exato, a soma vai com arredondamento para ímpar (RZ e o bit baixo
  ligado se inexata) e só então para float em RN, o que dá o mesmo resultado de um arredondamento só porque
  53 >= 24 + 2 (Boldo e Melquiond, 2008). O FMADD de D sem FMA3 entrou depois (rodada da tarde, abaixo).
- **Testes com o hash do processador.** `jit_fixgpr` (ponto fixo, RBIT, CLZ, CLS), `jit_frinta` (FRINT escalar) e
  `jit_fmas` (FMA de S, com vetores em que a soma fica a 2^-70 do meio de dois floats) compilam também nativos no
  macOS; o hash do M5 está no fonte e os dois motores têm que chegar nele. Cada caminho novo foi sabotado numa cópia
  (constante de 2^fbits, máscara do RBIT, `63 - bsr`, o modo do FRINTA, o RZ e o bit de ímpar do FMA) e o hash do
  JIT mudou em todos; o interpretador continuou no do hardware. Sem o bit de ímpar o `jit_fmas` só falha nos
  vetores construídos, não nos aleatórios.
- Placar: `a64host-testes.sh` **66/66** nos dois modos de CPU do Rosetta (inclui os testes de outras sessões que
  entraram no meio); `a64fuzz_host` interp × JIT sem divergência em `dp.1src` e `fp.fixed` (40 mil casos, com
  `A64JIT_LZCNT` 0 e 1), `fp.1src`/`fp.2src`/`fp.3src` (40 mil), `simds.2misc`/`simdv.2misc` (30 mil), `todos`
  (1000 casos K=1 e 300 K=8). O fuzzer acerta poucas palavras válidas desses grupos (1,4 mil de 40 mil no
  `fp.fixed`), por isso os testes dirigidos. O `a64rt.mos` compila com o comando do `tools/build.sh` sem aviso.
  Fora: VM do mOS, apps reais e medição de tempo (o benefício em MIPS não foi medido).

Rodada de 2026-12-14, madrugada (o `brk #0` do VS Code arm64 em Electron Framework+0xEAC368, achado pela frente de
compat no QEMU/TCG com o JIT; com o interpretador o app passava do ponto):
- **Causa: o CLZ do JIT com `lzcnt` sem CPUID, executado como `bsr` no Nehalem do TCG** (o erro de cima, já
  corrigido no `emit_clz`). O `a64rt.mos` da imagem em que o erro foi medido (`build/frentes/compat/out/esp` e
  `build/esp`, de 13 dez. 23:14; a `vm-vscode/mOS.img` é de 14 dez. 01:08) é anterior à correção, que entrou no
  30106988 (02:26): o `llvm-objdump` dele só tem `cpuid` das folhas 1, 7, 0 e 0x15, sem a 0x80000001 que o
  `jit_cpuid` de hoje lê. O CHECK é o do índice de balde do PartitionAlloc: com o CLZ trocado por `bsr`, todo
  tamanho acima de 0x100 dá o balde 0x6f (o valor do `csel` de limite). O `jit_bucket_clz_ror` não pegava o erro no
  Mac porque o Rosetta executa `lzcnt` de verdade.
- **Teste:** `tools/a64tests/jit_bucket_prelude.c` refaz o trecho do binário num bloco só (`ldr q2,[x20,#0x20]`,
  `stp q1,q2,[x19,#0x90]`, `str q0,[x19,#0x80]`, `stlur x8,[x19,#0x70]`, três `ldrb`/`strb`, `ldr x8,[x20,#0x10]` e
  o balde com `clz`, `ror` por registrador, `cinc` e `csel`), com 27 tamanhos fixos de alocador e 20 mil aleatórios.
  Confere o balde contra uma referência em C sem a instrução CLZ (tabela de bytes), cada byte das stores de Q, do
  `stlur` e dos `strb`, e que de 0x101 a 0xF0000 o balde fica abaixo de 0x6f. O `A64JIT_LZCNT=bsr` (só no harness)
  faz o JIT emitir o `bsr` cru, como o de antes no TCG: o teste sai com 1 e `balde 0x6f` desde 0x101, e
  `jit_bucket_clz_ror`, `jit_fixgpr` e `int_dpreg` também falham. Sem a sabotagem: saída 0 nos três modos.
- **Hipóteses descartadas, com evidência:** as stores de Q e o `stlur` saem byte a byte iguais nos dois motores e na
  referência do teste (com `A64JIT_LZCNT` 0, 1 e `A64JIT_CPU=nehalem`). A divergência do `a64fuzz_host` K=1
  `simd.ls_uimm` caso 2993 (`str q29,[x26,#0x3830]`) se repete em toda rodada com `todos` (o `--caso` sozinho de um
  grupo gera outra série) e é uma store de Q que cruza o fim do rascunho de 16 KiB: os dois motores dão FAULT no
  mesmo pc, e só o hash do rascunho difere, ou seja, um motor grava a parte mapeada e o outro não (qual dos dois
  não foi conferido; o interpretador grava o `a64_u128` em C e o JIT usa `movdqu`). O ARM deixa esses bytes UNKNOWN quando a store falha (mesmo caso do `jit_fault_pair`), e não é o que o
  VS Code fazia: ele não teve FAULT. Igual no `simd.ls_pair` com `stnp q8,q31,[x23,#0x180]`. A divergência K=8
  `sys.hint` caso 1278 (`ldrsh x11,[x27,w22,uxtw]`) mudou de campo entre rodadas (tipo de saída numa, `x11` na
  outra) e não apareceu com `A64JIT_CPU=nehalem`: o índice de 32 bits chega à janela da pilha do Rosetta
  (descrita acima), ruído do harness no Mac.
- **Auditoria do que o JIT emite sem CPUID:** fora o `lzcnt` (corrigido), nada. Não há `popcnt`, `tzcnt` (o
  `x_tzcnt` existe e não é usado), BMI1/BMI2 (`andn`, `shlx`, `rorx`...), `movbe` nem ADX; o ROR por registrador é
  `ror cl` e o CSEL é `cmov`. Os VEX (FMA3, F16C) dependem de `jit_g.fma`/`jit_g.f16c`, que já exigem OSXSAVE e XCR0;
  AES-NI e PCLMULQDQ de `jit_g.aes`/`jit_g.pclmul`; `crc32` de `jit_g.sse42`; `pshufb`/`pmaddubsw` de SSSE3;
  `roundps`/`pmulld`/`pmovsx`/`pmuldq`/`pcmpeqq` de SSE4.1 e `pcmpgtq` de SSE4.2 (lidos sítio a sítio em
  `jit_simd.h`). O `cmpxchg16b` (`-mcx16`) o Nehalem tem.
- **Harness:** o `a64host-testes.sh` compila o `a64host` com `-DA64_HOST_TOOL` (antes não compilava, então as
  variáveis `A64JIT_*` não tinham efeito no host dele nem no `a64fuzz_host` que usa esse host) e roda cada teste
  três vezes: interpretador, JIT com a CPU do host e JIT com `A64JIT_CPU=nehalem` (sem LZCNT, AES, PCLMUL,
  AVX/FMA/F16C/AVX2, os recursos do `-cpu Nehalem-v2` do `qemu-mac.sh`). O `a64fuzz_host` passa a reconhecer o
  Rosetta pelo `hw.optional.arm64` quando ele mesmo roda nativo (o filho `a64host` é sempre x86_64): antes, com o
  fuzzer nativo, os FAULT com só o NZCV do RFLAGS diferente contavam como divergência (11 numa rodada K=8).
- **Placar (Apple M5 Max, macOS 27.2, Rosetta 2):** `a64host-testes.sh` 66/66 antes; depois **67/67** com a CPU
  padrão do Rosetta, com `ROSETTA_ADVERTISE_AVX=1` e com `A64JIT_LZCNT=0` (cada um com a terceira rodada Nehalem);
  com `A64JIT_LZCNT=bsr`, 63/67 (de propósito). `a64fuzz_host --casos 3000 todos`, antes: K=1 1 divergência (a do
  `str q29`), K=8 1 (`sys.hint`, acima) mais 11 FAULT só com o NZCV do Rosetta; depois: K=1 1 (a mesma `str q29`),
  K=8 1 (`sys.hint`) mais 11; com `A64JIT_CPU=nehalem`, K=1 1 (a mesma) e K=8 0 mais 11. O `a64rt.mos` compila
  com o comando do `tools/build.sh` sem aviso e tem a folha 0x80000001 do CPUID.
- **VM: não executado.** `mosctl.py --nome jit-vscode boot --frio --mem 4096 --smp 2` com a `mOS.img` e o
  `apps.img` de `build/frentes/compat/out/vm-vscode` subiu (o serial mostra o `zz-abrir-app` da imagem), mas o canal
  do `mosctl` não respondeu em 300 s: a imagem de 01:08 não tem o lado do harness, então nem o `abrir` nem o
  `enviar` do `a64rt.mos` novo (compilado à parte, 458 KB) foram possíveis. Uma imagem nova pede o build completo,
  que não foi feito. Falta: abrir o VS Code arm64 com o `a64rt.mos` de agora no QEMU/TCG e conferir que o `brk` em
  Electron Framework+0xEAC368 sumiu.

Rodada de 2026-12-14, tarde (frente tradutor 2; Apple M5 Max, macOS 27.2, harness x86_64 no Rosetta 2):
- **SHA1/SHA256 nunca chegavam aos emissores.** As palavras `0x5Exxxxxx` (op0 = 0101) iam para o
  `s_scalar_simd` e caíam no interpretador; os emissores de SHA256H/H2/SU0 e SHA1H que já existiam em `jit_simd.h`
  eram inalcançáveis (o `A64JIT_FBSTAT=1` do `jit_sha` listava SHA1C/SU0, SHA256H/H2/SU1, SHA1H e SHA256SU0). Agora o
  `tr_simd` despacha essa faixa antes, e entraram SHA1C/SHA1P/SHA1M (as quatro voltas com os registradores trocados
  por renomeação, sem `mov`), SHA1SU0 e SHA1SU1. Depois: nenhuma instrução SHA no FBSTAT. Não há SHA-NI no caminho:
  tudo com instruções inteiras e SSE2, então vale também no Nehalem do `qemu-mac.sh`. SHA512 continua pela chamada
  leve.
- **FMADD/FMSUB/FNMADD/FNMSUB de D sem FMA3.** Produto exato de Dekker (corte de Veltkamp com 2^27 + 1), soma de
  Knuth (TwoSum) do termo alto com o somando, a parte baixa arredondada para ímpar e só então somada em RN
  (Boldo e Melquiond). O ímpar sai do resto exato do TwoSum, sem `ldmxcsr`: a primeira versão trocava o modo para RZ
  e era mais lenta que o interpretador no Rosetta (0,83 s contra 0,68 s no mesmo laço). IXC = resto da soma final
  diferente de zero. Guardas por expoente (sem estouro no produto, no corte nem na soma), FPCR fora do padrão, flag do
  x86 além de PE e resultado minúsculo, inf ou NaN vão ao interpretador. O FMA de S sem FMA3 passou a usar o mesmo
  ímpar sem `ldmxcsr` (antes RZ e volta ao RN).
- **FABD escalar S/D** (é o FSUB do caminho provado com o sinal zerado) e **FCVT H→S/D, FCMP/FCMPE/FCCMP de H sem
  F16C** (conversão por inteiros: normal e inf/NaN pelo expoente, subnormal por `cvtsi2ss/sd` da mantissa vezes
  2^-24, os dois exatos; NaN no FCVT vai ao interpretador). Com F16C continua o `vcvtph2ps`. O FCVT S→H sem F16C
  continua no interpretador (arredonda). Achado no caminho: a primeira versão escrevia 64 bits no FCVT H→S e deixava
  lixo na metade de cima de D; o `jit_f16` pegou, e o `jit_h2f` passou a conferir o registrador inteiro.
- **Testes com o hash do processador** (compilam nativos no macOS; os dois motores têm que chegar no hash do M5):
  `jit_sha1` (SHA-1 e SHA-256 de "abc", da mensagem de 448 bits e de um milhão de "a" contra os valores do FIPS
  180-4, mais 24 formas com estado aleatório e registradores repetidos, e os x8..x15 vivos depois), `jit_fmad` (FMA
  de D nos modos RN/RZ/RP/RM/FZ/DN, especiais, bordas de expoente, cancelamento e somas a um ulp do meio entre dois
  doubles), `jit_fabd` e `jit_h2f` (as 65536 palavras de half nas duas conversões e pares nas três comparações, em
  RN, FZ16, AHP, FZ e RZ). Sabotagens numa cópia, todas mudaram o hash do JIT: rotação de 5 do SHA1 para 4, a de 2
  do SU1 para 3, o deslocamento do W no SU0, o Σ1 do SHA256 de 25 para 24; no FMA de D sem o bit de ímpar, sem o
  termo xl·yl, sem o tl; no de S o +1 e o −1 do ímpar e o IXC; no FABD a máscara do sinal; no h2f o expoente
  normal e a constante 2^-24. Não pegaram (inócuas no caminho medido): o corte com 2^27 em vez de 2^27 + 1 e a guarda
  de expoente baixo afrouxada.
- **Protótipo do FMA de D contra o `fma()` do M5:** 50 milhões de casos (duas sementes) em C nativo com o mesmo
  algoritmo, 0 diferenças de resultado e de IXC; a família perto do meio derruba a variante sem o bit de ímpar
  (573 diferenças). O protótipo do ímpar sem `ldmxcsr` (40 milhões): 0.
- **Placar:** `a64host-testes.sh` **71/71** (cada teste no interpretador, no JIT com a CPU do Rosetta e no JIT com
  `A64JIT_CPU=nehalem`), também com `ROSETTA_ADVERTISE_AVX=1`. `a64fuzz_host` interp × JIT sem divergência em
  `crypto.sha3reg`/`crypto.sha2reg` (20 mil K=1, K=8, Nehalem K=4), `simds.*` (dez grupos, 4 mil), `simds.3same`
  (30 mil, CPU padrão e Nehalem), `fp.3src` (30 mil K=1 e 2 mil K=6 com `fp.2src`/`fp.1src`, nos dois modos) e
  `fp.2src fp.1src fp.3src fp.cmp fp.ccmp` (20 mil K=1, nos dois modos); `todos` com 1000 casos K=1 no Nehalem: 0.
  `a64csuite-host.sh` 7/7 com a CPU padrão e com `A64JIT_CPU=nehalem`. O `a64rt.mos` compila com o comando do
  `tools/build.sh` sem aviso (482 KB).
- **Tempo (Rosetta, `user` do `time`):** `jit_sha` com 2 milhões de voltas 0,19–0,20 s → 0,13 s; `jit_sha1`
  0,05 → 0,03 s (interpretador 0,34 s); laço de FMA de D sem FMA3 0,42–0,43 s → 0,30 s (interpretador 0,67 s); laço
  de FMA de S com `A64JIT_CPU=nehalem` 0,51 s → 0,27 s (interpretador 0,65 s).
- **O que o FBSTAT ainda mostra no `c_fp` -O2** (iguais nos dois modos de CPU): FCVT S↔D, FMADD de D, FCMP, FADD/FMUL
  e afins com operandos especiais (o `c_fp` passa NaN, inf e subnormais de propósito: são os caminhos lentos por
  valor, não falta de emissor), FMOV/FCVTZS de D com registrador geral nos casos fora de faixa, e 3 a 6 FCMP/FMUL de
  H. FCVT S→H sem F16C e SHA512 seguem no interpretador.
- **Fora:** VM do mOS e apps reais não rodaram nesta rodada; nada foi medido no QEMU/TCG.

Rodada de 2026-12-14, noite (frente vscode-spin; o VS Code arm64 parado sem janela, `docs/compat-geral.md`, "Rodada 3"):
- **Onde giravam as threads.** O `rip` 0x40004101f072 das threads 5 e 15 da rodada 3 é `A64RT_BASE + 0x1f072`: fica no
  próprio `a64rt.mos`, não no código traduzido, então não há laço arm64 nem pc do guest a desmontar. No `a64rt.mos` da
  imagem da rodada 3 (`build/frentes/compat-vsc/esp`, 13 dez. 02:50) esse endereço é `a64_jit_run+0x17e2`, o
  `cmpl $0, J+0x4; jne pause` do `lk(&J.lock)` que o despachante toma para o `process_pending` (`J.pending` em J+0x74).
- **Repetição** (QEMU/TCG, `mosctl.py --nome vscode-spin boot --frio --mem 4096 --smp 2`, a `mOS.img` de
  `build/harness/_img/compat-vsc` e o `apps.img` de `build/frentes/compat/out/vm-vscode`): em 6 min, seis threads do
  `Code` (pid 4) ficaram em `a64_jit_run+0x17ac` (`while (J.flush_active) pause`) e a 8 em `+0x15db` (`lk(&J.lock)`),
  somando CPU (a 22 com 138 s, a 8 com 189 s). A thread 25 estava no meio do esvaziamento (`flush_all` dentro do
  `get_block`, `get_block+0x410`), com `J.lock` e `J.flush_active` tomados, **pronta e sem CPU**: 2545 ms em seis
  despejos seguidos (de ~170 s a 354 s). Não houve `thread_suspend` (nenhuma linha `threadctl:` no serial).
- **Causa: inversão de prioridade.** O escalonador (`kernel/proc/sched.c`, `smp_perf.h`) é de prioridade estrita por
  balde, sem envelhecimento: o uso de CPU tira no máximo 16 da base (padrão 31 → 15), e o `SYS_YIELD` só passa a vez a
  quem está no mesmo balde ou acima. Com dois núcleos e mais de duas threads de QoS padrão girando com `pause`, uma
  thread de prioridade menor (o QoS da 25 não foi lido; a de fundo tem base 4) que segura a trava nunca mais roda. É um
  livelock do runtime, não espera num futex/ulock/psynch, não exclusivo (`ldaxr`/`stlxr`) e não erro de tradução.
- **Correção (`d7c5adfd`):** `a64_host_spin(n)` (`a64.h`): no a64rt, 256 `pause`, 64 `SYS_YIELD` e daí em diante
  `SYS_SLEEP` de 1 ms (quem gira sai da fila e quem segura a trava anda); nos harnesses do host, só `pause`. Entra no
  `lk` do JIT (`J.lock`, `J.wplock`), na espera do `flush_active` e do `in_jit`, no cache compartilhado
  (`jit_share.c`), no ticket e no `wait_quiet` do monitor exclusivo e nas travas do runtime (`tlock`, `alock`, o mapa do
  MAP_JIT e os dois leitores do seqlock).
- **Medido depois:** `a64host-testes.sh` **71/71** (Apple M5 Max, Rosetta 2, três rodadas por teste). Na VM, com a
  mesma imagem e o `a64rt.mos` novo mandado por `mosctl.py enviar` antes de abrir o app (o carregador mostra
  `runtime arm64 (a64rt.mos) (1048 KiB)`), em 36 despejos (até 1113 s) nenhuma amostra das threads do `Code` caiu num
  laço de trava: 1055 de 1069 no retorno do `rt_sys` (syscall) e o resto no tradutor (`xmodrm`, `fl_spill`,
  `xmon_post`) ou na arena do JIT. A thread 8, que antes girava em `J.lock`, passou a traduzir (`get_block` →
  `a64_host_jit_wprotect`, ~23 s de CPU a cada 30 s). O app foi além da rodada 3: abriu o `node-compile-cache`,
  subiu os helpers `--type=gpu-process` (pids 7 e 9) e `--type=utility` (pids 8, 10 e 11), e o pid 7 traduziu
  91.917 blocos com 5 esvaziamentos e saiu com exit(0) depois de "Exiting GPU process due to errors during
  initialization" (o ANGLE não conseguiu Metal nem OpenGL: `metallib (AIR) não executável`). **Não abriu janela.**
- **Queda nova, fora da trava (corrigida depois, ver abaixo):** aos ~1113 s o `Code` morreu com SIGSEGV dentro do próprio runtime,
  em `a64_jit_invalidate+0x2bc` (`mov 0x10118(%rax),%rcx`, o `t->cpu` no laço que percorre `J.threads`), chamado de
  `a64_invalidate` depois de um `munmap` do guest (syscall 20, thread 8, pc do guest 0x400000f83234). O guest
  desmapeou 0x417898210000–0x417898234000, e essa faixa cobria o fim de um `jthr` do runtime (alocado pelo
  `rt_alloc` em 0x417898201000, ~64 KiB; `pte 0` em 0x417898211118). Ou seja, uma alocação do runtime e uma do guest
  dividiram a mesma faixa da área de mmap, ou o guest desmapeou além do que era seu. Não foi isolado; a troca das
  esperas não mexe em alocação, mas não há como provar que o tempo novo não a expôs. Log em
  `scratchpad/vscode-spin/serial-r4-correcao.log` (fora do repositório).
- **Causa da queda em `a64_jit_invalidate` (2026-12-14):** o guest soltou memória que não era dele, por arredondamento.
  O runtime e o guest dividem o cursor de mmap do kernel (`mmap_next`, passos de 4 KiB e 4 KiB de guarda depois de
  cada faixa). O `rt_alloc` antigo pedia faixas em 4 KiB: o `jthr` (0x10140 bytes) ficou em
  0x417898201000–0x417898212000, e a faixa seguinte do guest começou depois da guarda, em 0x417898213000, fora de
  16 KiB. O realinhamento do cursor que o libSystem arm64 faz antes de cada `mmap` (`a64_align_cursor`, em
  `a64page.h`) não é atômico, e uma alocação do runtime entre ele e o `mmap` deixa o guest fora de 16 KiB. Ao soltar
  essa faixa, o `mach_vm_deallocate` do libSystem arm64 desce o início até 16 KiB e sobe o fim:
  `[0x417898213000, +0x20000)` vira exatamente `munmap(0x417898210000, 0x24000)`, que leva as duas últimas
  páginas do `jthr`. O kernel aceita porque a faixa é do processo. O `a64_invalidate` seguinte percorre `J.threads` e
  cai lendo `t->cpu` (`jthr+0x10118`) do `jthr` desmapeado. As traduções da faixa liberada não têm nada a ver com
  a queda. Valem as duas hipóteses: o guest desmapeou além do que era seu, e isso só alcançou o runtime porque as
  faixas dele dividiam a arena com limites de 4 KiB.
- **Correção (`8ff4f369`, `userland/a64rt/rtmem.c`):** (1) toda faixa direta do runtime tem início e fim em 16 KiB e
  pelo menos 2 MiB. O kernel alinha a 2 MiB ou mais, e o cursor volta alinhado a 16 KiB depois dela. Pedidos de até
  256 KiB, como o `jthr`, saem de um pool de 2 MiB, sem syscall entre o realinhamento e o `mmap` do guest. Um
  arredondamento a 16 KiB vindo de fora não entra nessas faixas. (2) O `munmap` do guest, também KEEP
  (`MAP_FIXED`) e DISCARD (`madvise`), é recortado contra as faixas registradas do runtime. A trava cobre a syscall,
  e o runtime não aloca no meio do recorte. Um `mmap`/`mprotect` do guest com endereço fixo sobre elas devolve
  `ENOMEM`. As 16 primeiras ocorrências aparecem no serial como `a64rt: munmap do guest ... recortado` ou
  `... recusado`. Nada disso tem código de app.
- **Teste de host:** `tools/a64rt_mem_test.c`, que roda no `a64host-testes.sh` com o nome `a64rt_mem`. Usa um modelo
  do cursor do kernel sobre uma reserva do host, o guest pelas funções do `a64page.h` e o JIT de verdade. Reproduz a
  sequência do caso: `a64_align_cursor`, `jthr` novo, `mmap` de 128 KiB do guest, `mach_vm_deallocate` e
  `a64_invalidate`. Também cobre o munmap por cima do pool e do JIT, o KEEP, o DISCARD, os `mmap` fixos e o
  `rt_free`. São 29 verificações. Com `A64RT_MEM_ANTIGO=1` (alocação antiga e sem recorte), o teste cai no
  `a64_invalidate` lendo `jthr+0x10118`, o mesmo deslocamento do serial, e o script exige essa queda (saída 3).
  `a64host-testes.sh` deu **72/72** (os 71 de antes mais o `a64rt_mem`), no Mac, com o harness x86_64 sob Rosetta 2.
- **Na VM** (QEMU/TCG, `--smp 2 --mem 4096`, a mesma imagem `_img/compat-vsc` com o `apps.img` do caso e o
  `a64rt.mos` novo mandado por `mosctl.py enviar`; o carregador mostrou `(1372 KiB)`), em duas rodadas a frio:
  a queda em `a64_jit_invalidate` **não voltou** e nenhum aviso de recorte ou recusa apareceu. A janela, porém,
  ficou mais curta que os ~1100 s pedidos. Nas duas rodadas, aos ~7 min, o `Code` morreu com SIGSEGV **do guest**:
  `pc=400005c526a0`, endereço `0x41788ca04000`, logo depois de
  `make_memory_entry perm=0x1 size=0x28 offset=0x41788ca06000 ... tam=0x1000`. As duas rodadas deram os mesmos
  endereços, então a queda é determinística nesta imagem. O endereço da falta é o início, em 16 KiB, da página guest
  que contém a entrada de memória. O `mach_vm_map` com objeto e `VM_FLAGS_ANYWHERE` do kernel
  (`kernel/proc/machipc.c`) põe a faixa direto no `mmap_next`, em 4 KiB. A entrada de 0x28 bytes vira 4 KiB, e o
  guest, com página de 16 KiB, conta com a página inteira. Na rodada 4, com o runtime antigo, a mesma rota usou
  entradas em 0x41788c213000 e 0x41788c254000 e não caiu ali. A disposição nova da arena mudou os endereços, e a
  falta apareceu. O caminho é de kernel e libSystem (fora do `a64rt`), e este caso não o corrigiu. Logs:
  `scratchpad/jitinval/serial-r1.log` e `serial-r2.log`, fora do repositório.
- **Não executado (queda do jthr):** a janela de ~1100 s com o runtime novo, porque a falta do `make_memory_entry`
  derruba o app antes. Também ficaram de fora o `a64hostcheck` (só Linux), WHPX/KVM, a corrida entre duas threads
  do guest no `a64_align_cursor` (guest contra guest, não tratada) e uma rodada com o runtime antigo nesta mesma
  data para comparar o ponto dos 7 min.
- **Causa da falta em `0x41788ca04000` (2026-12-14):** a memória Mach do kernel não conhecia a página de 16 KiB.
  `MACH_VM_MAKE_ENTRY`, `MACH_VM_MAP` e a memória OOL de `mach_msg` (`kernel/proc/machipc.c`) mapeiam direto no
  `mmap_next`, sem passar pelo `a64page.h` do libSystem arm64. A entrada de 0x28 bytes virava 4 KiB, ia para o cursor
  em 0x41788ca06000, no meio da página guest 0x41788ca04000, e o `mach_vm_deallocate` do guest, que desce até 16 KiB,
  desmapeava também os 8 KiB de baixo, que eram de outra faixa. O `make_memory_entry perm=0x1 ... tam=0x1000` do log
  é essa entrada.
- **Correção (`11308109`):** a página do processo vem de `macho_page_size` (`kernel/compat/macho.c`: 16 KiB quando o
  link é arm64, `K->arch`, herdado no fork; essa função entrou no `3b725402`, um commit do checkout inteiro), e as contas ficam em `kernel/include/machpage.h`. No processo arm64, a
  entrada nova sobe até 16 KiB, a entrada sobre memória já mapeada cobre as páginas guest do pedido, o `mach_vm_map`
  começa e termina em página guest (`VM_FLAGS_ANYWHERE` arredonda o cursor para cima, endereço fixo fora de 16 KiB
  é `KERN_INVALID_ADDRESS`), e a OOL recebida também começa em 16 KiB. Com 4 KiB as contas são as antigas, então o
  x86_64 não muda. O contrato está em `docs/pagesize-arm64.md`. Nada no libSystem mudou.
- **Teste de host:** `tools/machpage_host.c` (no `tools/build.sh`), **16/16**: compara as contas de 4 KiB com as
  fórmulas antigas numa grade de tamanhos, deslocamentos e objetos, e cobre os casos de 16 KiB, inclusive a entrada
  de 0x28 em 0x41788ca06000 e o `vm_deallocate` do guest ficando dentro do mapeamento.
- **Na VM** (QEMU/TCG, `--smp 2 --mem 4096`, kernel do `build-rapido.sh` sobre a ESP da frente `pend`, o `apps.img` de
  `build/frentes/compat/out/vm-vscode` e o `a64rt.mos` de `build/frentes/jitinval` mandado por `mosctl.py enviar`),
  em duas rodadas a frio, a falta em `0x...a04000` **não voltou**. As 12 entradas de memória de cada rodada saíram em
  múltiplos de 16 KiB (`tam=0x4000` para 0x4 e 0x28 bytes), e a de 0x28 ficou em 0x41788cc58000, alinhada. O VS Code
  passou do ponto dos 7 min: o processo principal chegou ao JavaScript (`mainImpl.js`, um `ERR_MODULE_NOT_FOUND` de
  `@vscode/policy-watcher` no `initServices`) e abriu os helpers `--type=gpu-process` e quatro
  `--type=utility` do `network.mojom.NetworkService`. O serviço de rede morre três vezes e é reiniciado (`Network
  service crashed`), sem linha de sinal no serial. Nenhuma janela do Code apareceu. O fim das duas rodadas foi
  diferente. Na rodada 1, aos ~16 min, o `Code` caiu com `sem pilha para entregar o sinal 11 (rsp 0x400041304869)`,
  um `rsp` ímpar dentro da faixa do runtime (`A64RT_BASE` + 0x304869). Na rodada 2, o processo de GPU recebeu sinal
  15 depois dos avisos do Dawn (`GetDeviceIORegistryPCIInfo failed`), e o `Code` saiu com código 1, aos ~17 min.
  Nenhuma das duas causas foi investigada. Logs: `scratchpad/vmmap16/serial-r1.log` e `serial-r2.log`, fora do
  repositório.
- **x86_64 na mesma VM:** o smoke do `mosctl` no kernel novo deu 49 ok, 1 ok-sem-janela (`captura`) e 1 sem janela
  (`instalador`), o mesmo placar de antes. O `statusbar-demo` (Mach-O x86_64, `/usr/bin`) abriu a janela nas três
  subidas. O `smoke --terceiros` com o `apps.img` da frente `applite` reprovou: SIGBUS em
  `libSystem:cx_define_class+0x92`, endereço 0x400001e65e40. Com o kernel sem esta correção, montado do mesmo checkout
  sobre a mesma ESP, deu o mesmo SIGBUS, no mesmo `rip` e no mesmo endereço. A falha já existia e não vem daqui.
- **Não executado:** uma entrada de 4 KiB vinda de um processo x86_64 para um arm64 (o resto zerado da página guest
  só tem teste de host); a OOL de `mach_msg` recebida por um processo arm64 com conferência de endereço (só passou
  pelo boot do VS Code); a queda com `rsp` ímpar e a saída com código 1 acima; WHPX/KVM; o build completo.
- **A queda com `rsp` ímpar (2026-12-14, frente sinal64).** O `rsp` 0x400041304869 fica 0x4869 bytes **acima** do
  topo da pilha do host da thread principal: `A64RT_BASE` + 1372 KiB, arredondado a `A64RT_HSTACK`, dá a pilha
  0x400041200000-0x400041300000, e acima dela não há página. O kernel (`sig_deliver`, `kernel/proc/process.c`) põe o
  quadro em `rsp - 128`, porque o tratador do host não tem `SA_ONSTACK`, e a cópia falha. Então o `rsp` já estava
  errado antes da falta, e o tratador nunca rodou. O serial não diz o `rip`. Achei o caminho que deixa o `rsp`
  assim lendo o código: o `a64_jit_unwind` (o `rt_host_signal`, `userland/a64rt/sig.c`) volta ao `g_exit` pelo
  `t->saved_rsp`, e esse campo só era zerado no abort e no fork. Depois que o `J.enter` devolvia, o `jit_loop` seguia
  na mesma pilha: sonda do pc, tradução, invalidação, `process_pending` e interpretador. Uma falta ali, com
  `in_guest`, como um desvio para página ausente, desenrolava para um quadro já reusado. O `g_exit` tirava da pilha
  registradores salvos e um endereço de retorno de outras chamadas, e a thread seguia com lixo em `rbx`, `rbp`,
  `r12`-`r15` e no `rip`. Não houve repetição com diagnóstico do `rip` da falta original, então essa ligação com o
  serial do caso é inferida, não medida.
- **Correção (`1aff33db`, `userland/a64/jit_core.c`):** `t->saved_rsp = 0` logo depois do `J.enter`. Fora do código
  gerado, a falta sai pelo `a64_jit_abort` e pelo longjmp do laço (`rt_run_thread`). O guest recebe SIGSEGV com
  pc = alvo, como no interpretador. Uma falta no código gerado ou num helper chamado por ele continua desenrolando.
- **Teste de host:** o `tools/a64host.c` ganhou `A64HOST_UNWIND=1`. Nesse modo, a falta é tratada como no a64rt
  (`a64_jit_unwind`, contexto alterado, `a64_jit_run` devolve STOP), com os 128 bytes abaixo do `rsp` da falta
  sobrescritos. Um desenrolar para baixo do `rsp` da falta sai com 6. O `a64host-testes.sh` roda os testes de FAULT
  (139) uma quarta vez nesse modo e exige a mesma saída do interpretador. Há um teste novo, `jit_pc_ausente`
  (`br` para 0x1000): com o `jit_core.c` anterior, sai 6; com a correção, sai 139, igual ao interpretador.
  `a64host-testes.sh` deu **73/73** no Mac (harness x86_64 no Rosetta 2).
- **Na VM** (QEMU/TCG, `--smp 2 --mem 4096`, a frio; kernel do `build-rapido.sh` sobre a ESP da frente `pend`; o
  `apps.img` de `build/frentes/compat/out/vm-vscode`; o `a64rt.mos` novo mandado por `mosctl.py enviar`), em duas
  rodadas, `sem pilha para entregar` **não apareceu**, e nenhuma linha `a64rt:` saiu no serial. O caminho foi o
  mesmo das rodadas de antes: JavaScript (`ERR_MODULE_NOT_FOUND` de `@vscode/policy-watcher`), GPU e o serviço de
  rede reiniciado. Rodada 1: quatro `Network service crashed` (o quarto aos ~18 min, depois do ponto da queda
  antiga) e os avisos do Dawn (`GetDeviceIORegistryPCIInfo failed`, `Failed to find vendor id`). Aos ~18,5 min, o
  `Code` terminou **sem linha de sinal nem de falta** no serial, e o último helper de rede saiu com `No rendezvous
  client, terminating process (parent died?)`. Rodada 2: kernel com o `3ca24c3f` (abrir `--env`), aberto com
  `VSCODE_ASAR_TRACE=1` e `ELECTRON_ENABLE_LOGGING=1`. Houve três `Network service crashed`, e aos ~19 min o
  `Code Helper (pid 7) encerrado pelo sinal 15` (GPU), depois dos avisos do Dawn. Em seguida o `Code` sumiu, também
  sem linha. Nas duas rodadas nenhuma janela do Code apareceu. Com duas rodadas de cada lado, o fim de agora é o
  mesmo da rodada 2 de antes da correção. Que a queda com `rsp` ímpar acabou, só um número maior de rodadas diria.
  O rastreio do asar, rodada 2:
  `[asar-resolve] tracing enabled (node 24.22.1); resourcesPath=/Volumes/MOS-APPS/Aplicativos/Visual Studio
  Code.app/Contents/Resources/app`, `[asar-resolve] resolve "@vscode/policy-watcher" from "file:///.../Resources/app/out/mainImpl.js"`,
  `[asar-resolve]   default -> <none> (Cannot find package '@vscode/policy-watcher' ...)` e
  `[asar-resolve]   archive: package "@vscode/policy-watcher" NOT in archive -> throw`. Repare que o `resourcesPath`
  termina em `/app`; no macOS ele é `Contents/Resources`. Não investigado. Logs: `scratchpad/sinal64/serial-r1.log` e
  `serial-r2.log`, fora do repositório.
- **Correção da causa (2026-12-14, frente compat): o `ERR_MODULE_NOT_FOUND` era do disco, não do tradutor.**
  - O `apps.img` de `build/frentes/compat/out/vm-vscode` (13 dez., 01:08) não tem o `Contents/Resources/app/node_modules.asar`.
    Na VM, o `listar` mostra `node_modules`, `node_modules.asar.unpacked` e `out`, sem o `.asar`.
  - Esse disco foi gerado antes do 5a317369. Até ele, o `copy_tree_limited` do `tools/stage-image.sh` pulava sem aviso todo
    arquivo acima de 16 MiB, e o `app/` do VS Code (sem `app.asar`) passa por ele. O `node_modules.asar` tem 60 414 040 bytes.
  - O `resourcesPath` terminado em `/app` do rastreio é a variável do próprio `mainImpl.js` (o pai de `out/`), também
    no macOS. Não é o `-[NSBundle resourcePath]`.
  - **Medido:** com um `apps.img` novo, só com o VS Code e o staging do HEAD (`MOS_APPS=vscode tools/build-apps-img.sh
    --out build/frentes/compat`, 1136 MiB), o arquivo está lá. Um teste que faz `realpath`/`stat`/`open`/`fstat`/`pread`
    do cabeçalho do pickle e do JSON, depois `mmap` do arquivo inteiro e `memcmp` com o `pread`, foi rodado em três
    lugares. No host (macOS arm64), ele deu cabeçalho `4 300696 300692 300688`, JSON de 300 688 bytes com o
    `policy-watcher` e FNV-1a do arquivo `5268c83116a7ec4a`. Na VM (QEMU/TCG, `--smp 2`, 1536 MiB, a64rt do HEAD
    `64579a2b`), em arm64, deu os mesmos valores, com 0 blocos diferentes entre o `mmap` e o `pread`. Em x86_64 bateu
    até o `mmap`; o resto da saída não foi capturado.
  - Com esse disco, o `Code` arm64 morreu com sinal 11 aos ~2 min, sem linha `a64rt:` nem `rip` no serial. A VM tinha
    1536 MiB, contra 4096 nas rodadas acima. Não investigado.
  - Quem testar o VS Code precisa de um `apps.img` gerado depois do 5a317369.
- **Não executado:** a comparação em x86_64 do mesmo `require`, porque o bundle do `apps.img` só tem arm64 (o
  carregador escolheu o tradutor sem `arm64 pedido`); a causa da saída silenciosa do `Code` aos ~18-19 min e do
  sinal 15 no processo de GPU; `SA_ONSTACK` com uma pilha de sinal do host no a64rt, que daria o `rip` de uma queda
  como esta; WHPX/KVM; o build completo.
- **Pilha de sinal própria e registro do fim (2026-12-14, frente sinalpilha; código no `6d7637dc`).**
  - O kernel já tinha a sigaltstack (`MOS_SIGOP_ALTSTACK` e o `SA_ONSTACK` do `sig_deliver`, `kernel/proc/process.c`).
    Faltava o a64rt usá-la. Cada thread do runtime registra agora uma pilha de `A64RT_ALTSTACK` (64 KiB) dentro do
    próprio bloco da pilha do host, logo depois do `rt_thread_t` (`a64rt_altstack_lo`, `a64rt_abi.h`). Assim o
    `rt_self()` (rsp & ~(`A64RT_HSTACK`-1)) continua achando a thread no tratador. O `host_install` (`sig.c`) põe
    `MOS_SA_ONSTACK` no tratador do host. Com o rsp do host ruim, o kernel monta o quadro na pilha nova, e o
    `rt_host_signal` roda e escreve o `rip`. Um sinal fora de uma pilha do runtime agora deixa uma linha, em vez
    de voltar calado.
  - Registro do fim de todo processo arm64 no stderr do runtime (o serial): `exit(N)` do guest, com o pc e o lr como
    `imagem+0xdesl` (`SYS_DYLD` `FIND`/`IMAGE`) e até 8 quadros do x29; `kill(pid, sinal)` do guest com sinal que
    encerra; morte por sinal sem tratador do guest (`fim pelo sinal`). Os sinais assíncronos de ação padrão
    "encerrar" (TERM, INT, HUP, ABRT, PIPE...) passam pelo tratador do host. Ele escreve o `si_pid` de quem mandou
    e reenvia o sinal com a ação padrão (o kernel encerra como antes). A pilha de chamadas lê a memória do guest
    pela leitura protegida (`probe`/`pjb`): uma página ausente encerra a pilha, não o processo.
  - **Teste de host:** `tools/a64rt_altstack_test.c`, no `a64host-testes.sh`. O kernel aqui é o do host. O teste
    confere o leiaute do bloco com o `rt_thread_t` de verdade. Numa thread cuja pilha é o bloco, faz uma falta com o
    rsp em 0x1000, em 0xdead0003 (ímpar) e em 0x8000000000000000 (não canônico). Nos três casos o tratador
    `SA_ONSTACK` roda na sigaltstack, o `rt_self()` acha a thread, e o quadro traz o `rip` e o `rsp` da falta.
    Controle: sem sigaltstack o tratador não roda. No Rosetta 2 o filho fica preso na falta, e o pai o encerra.
    15 verificações. `a64host-testes.sh` deu **74/74** no Mac (harness x86_64, Rosetta 2). Não executa o a64rt nem
    o kernel do mOS. O `userland/tests-a64rt/sig_host.c` (só Linux) ganhou o stub `rt_guest_site`, mas não rodou.
  - **Na VM** (QEMU/TCG, `--smp 2 --mem 4096`, a frio; kernel do `build-rapido.sh` sobre a ESP da `pend`, com o
    `a64rt.mos` novo copiado para a ESP da frente e `/Sistema/Biblioteca/log-saida` ligado; `apps.img` novo da compat,
    `build/frentes/compat/apps.img`, 14 dez. 09:16, com o `node_modules.asar`; aberto com `VSCODE_ASAR_TRACE=1` e
    `ELECTRON_ENABLE_LOGGING=1`), uma rodada, das 09:25 às 10:10:
    - Nenhuma linha `sigaltstack do host recusada`: o kernel aceitou a pilha nova em todas as threads.
    - O `require` agora acha os pacotes no asar: `[asar-resolve] ... direct -> .../node_modules.asar/@vscode/policy-watcher/index.js (ACCEPT)`,
      e o mesmo para `@vscode/spdlog` e `@vscode/deviceid`. Não houve `ERR_MODULE_NOT_FOUND`.
    - **O "Network service crashed" não é queda.** Cada processo de rede (pids 8, 10, 11 e 13) saiu por conta própria
      com `exit(0)`, 15 s depois de nascer, com a mensagem `Terminating current process after 15 seconds with no
      connection` (`child_thread_impl.cc:908`). O caminho foi sempre o mesmo, de `libSystem.mos+0x11816e0`, com
      lr `+0x11816c8`, e quadros `Electron Framework+0x1f363d4`, `+0x6c3ef58`, `+0x20b95c`, `+0x25f02c4`,
      `+0x13dd9f8`, `+0x13dd32c`, `+0x1f32df4` e `+0x1bd8e4c`. O processo principal (pid 3) registra a saída como
      `[network process] gone - pid: 11, exitCode: 0, crashed: false`, depois manda `kill(N, 9)` aos que já saíram
      (`libSystem.mos+0x11886f8`) e reinicia o serviço. O helper de rede não recebe a conexão Mojo do pai a tempo.
      Não investiguei por quê.
    - **Marco: primeira janela do Code arm64.** Por volta de 10:09 (~44 min no TCG), o `mosctl janelas` mostrou a
      janela id 2, app `Code`, 1200x800, título vazio. A captura dela só tem o fundo escuro com os botões da barra:
      o conteúdo não foi pintado. O GPU helper (pid 7) estava vivo. Nesta rodada não houve aviso do Dawn nem sinal 15.
    - Até a VM parar, o `Code` não terminou. A saída silenciosa aos ~18-19 min das rodadas `sinal64` **não se
      repetiu** com o disco completo. Naquelas rodadas o disco não tinha o `node_modules.asar`. Que a causa do fim de
      então tenha sido o disco é **inferido, não medido**: o registro de fim de processo não existia nelas.
    - O sinal 11 aos ~2 min que a compat viu (1536 MiB) não apareceu com 4096 MiB. Nenhuma linha `sem pilha para
      entregar` nem `fim pelo sinal`.
  - **Não executado:** o `despejar-threads` do Code e do helper de GPU nesta rodada. O arquivo
    `/Sistema/Biblioteca/despejar-threads` não estava na ESP, e o kernel só o lê uma vez. Sem ele, não sei o que as
    threads faziam com a janela sem pintura. Também não rodaram: o rsp do host ruim de verdade no mOS (o caminho
    `SA_ONSTACK` só foi exercitado no host), a causa do "no connection" do helper de rede, WHPX/KVM e o build
    completo. Logs: `scratchpad/sinalpilha/serial-r3.log` e `code-janela2.png`, fora do repositório.
- **Rendezvous Mach e canal Mojo: o "no connection" do helper de rede (2026-12-14, frente rendezvous).**
  - **O rendezvous não falha.** No serial da rodada `sinalpilha` e na desta, cada helper faz o `look_up` de
    `com.microsoft.VSCode.MachPortRendezvousServer.3`, manda o pedido `'mrzv'` (24 bytes) e recebe a resposta
    `'MRZV'` do pid 3 com 3 portas (84 bytes). O helper de rede roda código do serviço de rede depois disso
    (`address_sorter_posix.cc`), então o canal Mojo também funciona nos dois sentidos.
  - **A causa é o tempo da thread principal do `Code`.** O `child_thread_impl.cc` desarma o prazo de 15 s só em
    `OnChannelConnected`, que roda quando chega a resposta do `ChildProcessHost::Ping`. Quem responde é a thread de
    UI do processo principal, e ela estava ocupada. Medido com um diagnóstico temporário no `machipc_exit` (estado
    das threads do pai quando um filho sai; já tirado, `5db62adf`). Na saída do pid 8, aos 599 s de boot, a thread
    principal (tid 5) estava pronta para rodar, com 410 s de CPU. Na saída do pid 10, aos 1198 s, tinha 726 s: usou
    317 s de CPU em 599 s de relógio, com 2 núcleos divididos com outras threads ocupadas (tids 25, 26 e 27). Não
    estava esperando em mach_msg, futex nem kevent. O mesmo processo registra o fim do helper de rede
    (`Network service crashed or was terminated`) 8 min 39 s depois de ele sair (10:35:28 → 10:44:07). Na `sinalpilha`
    foram 6 min 28 s. No macOS, uma thread de UI presa por mais de 15 s também derruba o helper; aqui é a lentidão
    do TCG com o tradutor. Se a thread principal está fazendo trabalho útil ou girando em algum laço, não foi medido.
  - **Bug achado no caminho: a referência do aviso de nome morto.** No XNU, o `MACH_NOTIFY_DEAD_NAME` carrega uma
    uref do nome: quem tinha 1 envio fica com 2 referências de nome morto. O `ChannelMac` solta a do aviso
    (`mach_port_deallocate` do `not_port`) e o `ScopedMachSendRight` a outra. O mOS dava 1, e o segundo
    `mach_port_deallocate` voltava `KERN_INVALID_NAME`. Era o `ScopedMachSendRight mach_port_deallocate: (os/kern)
    ... (15)` que o `Code` registrava 2 s depois de cada helper sair. Correção em `kernel/proc/machipc.c`
    (`dead_name_notify` e o pedido feito sobre um nome já morto), no `b16fd5c3`. Esse commit também levou o
    diagnóstico temporário, tirado no `5db62adf`. Nesta rodada a linha do erro 15 não apareceu. A correção não muda
    o prazo de 15 s.
  - **Caso mínimo** (`userland/tests-swiftobjc/rendezvous/rzv.c` e `monta.sh`, Mach-O arm64 e x86_64). O pai faz
    `bootstrap_check_in` com o nome do pid, cria o par do canal como o `CreateMachPort` (recepção e envio no mesmo
    nome, `qlimit` LARGE), uma entrada de memória e uma porta extra, e chama `posix_spawn`. O filho faz `look_up`
    com o `getppid()` e pede com `MAKE_SEND_ONCE` da `mig_get_reply_port`. O pai confere `audit_token_to_pid` e
    responde com `MOVE_RECEIVE`, `COPY_SEND` e `MOVE_SEND`, mais chaves e dados extras (84 bytes, como o Code). Depois
    vêm o handshake `'mjhs'` do `ChannelMac` (`COPY_SEND`/`MAKE_SEND`, só o header, trailer de auditoria),
    sem-remetentes e nome morto pedidos, `kevent64(EVFILT_MACHPORT)` por porta como o `MessagePumpKqueue`, e
    ping/pong. No fim, o aviso de nome morto quando o filho sai, com as 2 referências. `RZV_ORDEM=antes` manda o
    handshake antes do rendezvous, e a mensagem viaja na fila da porta. Placar:
    - macOS do host (arm64 nativo e x86_64 no Rosetta 2): **4/4 PASS** (2 arquiteturas × 2 ordens).
    - mOS (QEMU/TCG, `--smp 2 --mem 4096`, kernel do `build-rapido.sh` sobre a ESP da `pend`; o arm64 pelo a64rt) sem
      a correção: rendezvous, handshake e ping/pong passam; reprova em `referências do nome morto (esperado 2)` (kr 1).
    - Com a correção: **4/4 PASS**, antes e depois de tirar o diagnóstico.
  - **Teste de host:** `tools/machipc_deadname_host.c` (no `tools/build.sh`) inclui o `machipc.c` e confere as
    referências do nome morto: 2 com aviso, 3 com um pedido sobre o nome já morto, 1 sem pedido, e
    `KERN_INVALID_NAME` só depois da última. Deu **21/21** no Mac. Com o `machipc.c` de antes da correção dá 4 falhas.
  - **Code na VM** (mesma configuração; `apps.img` de `build/frentes/compat`; `a64rt.mos` de `build/frentes/sinalpilha`
    mandado por `mosctl enviar`; `ELECTRON_ENABLE_LOGGING=1`; com o diagnóstico), uma rodada, das 10:25 às 11:08.
    Os helpers de rede 8, 10 e 11 ainda saíram com `no connection`, cada um 15 s depois de nascer. A janela do
    `Code` apareceu às 11:03 (~37 min). As capturas de 11:05 e 11:08 mostram a janela toda branca, só com os
    botões da barra; antes o fundo era escuro. O primeiro renderer (pid 12) nasceu às 11:06, fez o rendezvous e
    não saiu por `no connection` até a VM parar, ~2,5 min depois. O conteúdo não foi pintado até aí.
  - **Smoke do mosctl** com o kernel final (sem o diagnóstico; mesma VM, depois do rzv): 53 apps, 49 `ok`, 3
    `ok-sem-janela` (Captura de Tela e os dois `Rzv`, que não abrem janela) e 1 `sem-janela`: o Instalar mOS, que só
    funciona no live (`kernel/apps/instalador.c`). Nenhuma linha de `appguard` nem de pânico no serial.
  - **Não executado:** o que a thread principal do `Code` faz nesses minutos (pc do guest ou despejo de threads com
    `rip`). Também não rodaram: o `Code` depois das 11:08, a pintura do renderer, WHPX/KVM, o build completo e o
    teste de host no Linux (o `tools/build.sh` usa `--unresolved-symbols=ignore-all`, sem rodar aqui). Logs:
    `scratchpad/rzv/serial-code.log`, `code-1.png` e `code-2.png`, fora do repositório.
- **Não executado:** teste de host que reproduza a inversão (os harnesses do host têm escalonador justo; o caso só
  aparece no escalonador do mOS); comparação com o interpretador (motor 0) nesta situação, porque o laço não é de código
  do guest; WHPX/KVM; a leitura do QoS da thread que segurava a trava (o despejo não imprime); `a64csuite` e os testes
  na VM (`teste`). O escalonador sem envelhecimento continua valendo para qualquer espera ativa de userland.
- **Perfil por amostragem da thread principal e o cache de código do JIT (2026-12-14, frente perfil64).**
  - **Ferramenta** (`userland/a64rt/perfil.c`). Desligada por padrão. Liga com `MOS_A64_PERFIL=<ms>` (período) e
    `MOS_A64_PERFIL_DUMP=<s>` (relatório periódico), por exemplo `mosctl abrir --env MOS_A64_PERFIL=20 --env
    MOS_A64_PERFIL_DUMP=120 <app>`. Desligada, custa um teste de flag nos helpers do JIT e no `JIT_WP`. Uma thread
    do host (`rt_host_thread`, sem sinais) suspende cada thread do guest (`SYS_THREADCTL`: SUSPEND, STOPPED,
    GETSTATE, RESUME), lê o `rip`/`rsp` do host e classifica com `a64_jit_where`: `jit` (bloco), `despacho`
    (stub), `traducao`, `runtime`, `syscall`, `fora` (fora do guest: espera ou syscall), `nao_parou`. Os
    histogramas guardam o pc do guest (achado pelo último ponto de falha do bloco, ou pela pilha do host quando a
    thread está fora do bloco), o `rip` do runtime e, no `rt_sys`, os dois primeiros chamadores. As amostras de
    tradução não entram no histograma do guest. O relatório sai no serial com o prefixo `a64rt-perfil pid N`:
    contadores do JIT (`a64_jit_counters_get`: blocos, esvaziamentos, invalidações, chamadas ao interpretador,
    ligações), W^X, categorias por thread (total e delta), imagens, pcs, `rip` do runtime e syscalls. O fork
    desliga o perfil no filho.
  - **Medido** (QEMU/TCG no Mac, `--smp 2 --mem 4096`, VM `perfil64` com o kernel do `build-rapido.sh` sobre a ESP
    da `pend`, `apps.img` de `build/frentes/compat`, `ELECTRON_ENABLE_LOGGING=1`, período de 20 ms; máquina com
    load ~22 e outras VMs, uma rodada por configuração). O tempo da janela conta do `mosctl abrir` até a janela do
    `Code` aparecer no `mosctl janelas`:

    | cache de código | janela | esvaziamentos | tradução / JIT / runtime / fora (thread principal) |
    |---|---|---|---|
    | 8 MiB (antes) | **2218 s** | 198 até 2160 s (~1 a cada 10 s) | 56 % / 10 % / 33 % / 0,5 % (90 598 amostras) |
    | 64 MiB | **588 s** | 1 aos 120 s, 5 aos 480 s, 7 aos 720 s | 55 % / 27 % / 16 % / 1,5 % aos 120 s |
    | 256 MiB (fica) | **299 s** | 0 até 480 s | 39 % / 31 % / 28 % / 1,3 % aos 240 s (9105 amostras) |

    Antes, a thread principal estava fora do guest só em 0,5 % das amostras até a janela: ela não esperava, rodava.
    Com 256 MiB, nos 120 s depois da janela, 62 % das amostras são `fora` (a thread passa a esperar). O CPU da
    thread não foi lido do kernel nesta rodada. A medida é a fração de amostras em que ela não estava bloqueada.
    O interpretador quase não aparece: `interp_run=0`, e nenhuma função dele está entre os 30 `rip` mais quentes
    do runtime. As instruções sem emissão nativa vão por `jit_h_interp` (3,5 M chamadas até 2160 s, antes) e
    contam como `jit`. Invalidações antes, até 2160 s: 15 395 chamadas, 1189 blocos invalidados, 55 falhas de
    escrita, 4074 trocas de W^X. `rip` do runtime antes: `rt_sys` 33 167, `xmodrm` 19 065, `x_mov_ri` 5202,
    `emit_exit` 1498, `a64_jit_run` 529 (o codificador x86 e as syscalls por página refeitas a cada esvaziamento).
    Com 256 MiB, aos 120 s, o `rt_sys` vem de `a64_host_spin` em `a64_jit_run` (espera da `J.lock`, 638 de 4824
    amostras, 13 %), de `a64_host_jit_wprotect` em `get_block` (268, 5,5 %) e de `a64_host_ro_file` (4).
  - **Top 20 do guest** (thread principal, 256 MiB, último relatório, sem as amostras de tradução, símbolo
    exportado mais próximo pelo `nm`; o Electron Framework não tem símbolos locais, então a distância ao export é
    grande e a atribuição é aproximada): região sem símbolo em Electron Framework+0x2972d9c (788 de 1364, o
    código dos builtins embutidos do V8, reconhecido pelo padrão `ldr x1,[x26,#...]` com x26 = raiz, x27 = contexto
    e Smi), `cx_class_named` (89), `strcmp` (51), `uv_prepare_start` (46), Electron Framework+0x61ac (39),
    `v8::Object::SetLazyDataProperty` (22), `v8::ValueSerializer::~ValueSerializer` (21), `cx_tlv_bootstrap` (19),
    `llg_validate_grammar` (18), `node::PerIsolatePlatformData::RunForegroundTask` (17), código anônimo do JIT do
    V8 em 0x417801046940 (15), `CFStringCreateWithBytesNoCopy` (13), Electron Framework+0x5fd8 (13), `memset` (11),
    `node::AsyncWrap::EmitTraceEventDestroy` (11), `v8::ScriptCompiler::CompileUnboundInternal` (10),
    `node::inspector::Agent::RequestIoThreadStart` (10), `node::WorkerThreadsTaskRunner::PostTask` (10),
    `v8::CodeEvent::GetScriptColumn` (9) e `render_due` (9). Imagens: Electron Framework 6621, libSystem.mos 757,
    anônima 540, vscode-sqlite3.node 10. Na rodada de 8 MiB, o primeiro lugar era a mesma região dos builtins.
  - **Classificação: custo do tradutor, não laço sem progresso.** O pc do guest anda por milhares de funções do V8,
    do Node e do libSystem. A contagem de blocos cresce sem repetir (3,6 M traduções até 2160 s com 8 MiB; 473 mil
    blocos distintos com 256 MiB e nenhum esvaziamento). Com 8 MiB (`MAX_BLKS` = 64 K), o cache enchia a cada ~10 s
    e o JIT retraduzia tudo, refazendo a proteção de página e a consulta de arquivo somente leitura de cada página.
  - **Correção** (`userland/a64/jit_core.c`): `A64_JIT_CODE_MIB` passa de 8 para 256 MiB em todas as plataformas,
    com dados de 128 MiB e tabela de blocos de 2 M entradas. `HASH_BITS` vai de 16 para 18. No mOS, a reserva é sob
    demanda (`rt_alloc`, SYS_MMAP modo 3), e o `flush_all` não zera as arenas. Assim, um processo só usa a RAM do
    que traduz: o `Code` chegou a 229,5 MiB de código aos 480 s, e os helpers a 24–33 MiB. O processo arm64 que
    traduz muito código agora usa até ~400 MiB a mais que antes. Uma VM pequena (a do harness, 512 MiB) com um
    app desse tamanho não foi testada. O espaço de endereço cabe na arena de mmap (de `USER_MMAP_BASE` até `USER_END`).
  - **Teste de host:** `tools/a64tests/jit_cache_grande.S` roda 120 000 blocos duas vezes e confere x0 = 240 000. O
    `a64host-testes.sh` exige `esvaziamentos=0` no `A64JIT_STATS`. Com o harness compilado com 8 MiB, dá
    `blocos=240478 esvaziamentos=7`, e o teste reprova. Com a correção, dá `blocos=120244 esvaziamentos=0`. O modelo
    do kernel no `tools/a64rt_mem_test.c` subiu de 512 MiB para 2 GiB, porque a reserva do cache (384 MiB) não
    cabia na arena de 512 MiB: o modo antigo não caía mais onde o teste espera. Suíte completa no Mac (harness
    x86_64, Rosetta 2): **75/75** com 64 MiB e com 256 MiB.
  - **O que continua:** os helpers de rede ainda saem por `no connection`. Com 64 MiB, os pids 8, 10 e 11 saíram;
    com 256 MiB, o pid 8 saiu aos ~260 s, antes da janela. A janela abre branca (capturas de 64 MiB aos 588 s e
    aos 720 s). A tradução ainda é 39 % da thread principal sem esvaziamento nenhum: o custo por bloco do
    codificador e a `J.lock` global (13 % das amostras em espera) são os próximos alvos. Não foram mexidos aqui.
  - **Não executado:** WHPX/KVM; o build completo; os testes de host no Linux; a leitura do CPU da thread pelo
    kernel; mais de uma rodada por configuração (a máquina estava carregada, então os tempos têm ruído); captura da
    janela na rodada de 256 MiB; o `Code` depois de 480 s com 256 MiB (o cache pode encher e esvaziar mais tarde);
    um valor intermediário (128 MiB); uma VM de 512 MiB com o cache novo; símbolos por função dos builtins do V8.
    Logs fora do repositório: `scratchpad/perfil64/serial-antes.log`, `serial-depois64.log`, `serial-depois256.log`,
    `antes-janela.png`, `depois64-janela.png` e `depois64-720.png`.

Rodada de 2026-12-15 (Renan; Ubuntu 26.04 x86_64, testes de host, sem VM):
- **Suíte do tradutor no Linux.** `tools/a64host-testes.sh` nunca tinha rodado no Linux. Deu 75/76: o
  `a64rt_mem_test.c` não compilava (`uint64_t` é `unsigned long` no Linux e o `a64rt_u64` é `unsigned long long`).
  Corrigido no próprio teste: **76/76**. O `a64hostcheck` (só Linux) também passou (`a64hostcheck: ok`).
- **Falta no jc sem J.lock** (`userland/a64/jit_core.c`). Antes, toda falta no cache de saltos por thread tomava a
  `J.lock` global, mesmo quando o bloco já existia (traduzido por outra thread ou expulso do jc por colisão). Com uma
  thread traduzindo, as outras giravam na trava: era a espera de 13 % das amostras da thread principal do VS Code
  (perfil64, acima). Agora o despachante procura primeiro na tabela compartilhada sem trava (`hash_find_lf`), com
  `in_jit = 1`, que já impede o esvaziamento de zerar a tabela e reusar a arena. A inserção publica o bloco com
  release e só depois que a página ganhou a proteção de escrita. O `kill_block` grava `dead` com seq_cst antes de
  varrer os jc, e quem achou o bloco sem trava publica no jc, passa por uma barreira e relê `dead`: um dos dois
  sempre vê o outro. O `JX_LINK` não espera mais a trava ocupada (`trylk`): o elo fica para a próxima passagem, e o
  topo do laço acha o destino sem trava. Contadores novos no perfil: `sem_trava` e `elo_adiado`.
- **Teste de host novo:** `tools/a64jit_mt_host.c` (no `a64host-testes.sh` como `a64jit_mt`). Duas threads chamam por
  BLR 8192 funções em passos de 8 bytes (o jc tem 4096 entradas, então quase toda chamada é falta), enquanto uma
  thread invalida faixas aleatórias e outra reescreve uma função (`adr x0, #g`), invalida e só depois publica g. Por
  chamada, cada thread confere que a função devolve pelo menos o g lido antes com LDAR (módulo 2^20), e a soma de
  cada rodada tem de ser exata. Uma primeira versão com `movz` (16 bits) acusou falso positivo nas duas versões do
  JIT: uma thread parada por mais de 2^15 versões. Com 20 bits e um freio de 20 µs nas threads de estresse, passa.
- **Medido** (Linux, `mos-run`, 2 threads, a máquina com outros bots, duas rodadas cada; o "antes" é o
  `jit_core.c` do HEAD compilado ao lado): sem estresse, 2 × 1500 rodadas × 8192 chamadas, **2033 e 2152 ms → 1399
  e 1292 ms**. Com invalidação e SMC, 2 × 200 rodadas, **6356 e 5156 ms → 3611 e 2470 ms**. As duas versões deram
  `ok` na conferência de SMC. `a64host-testes.sh` **77/77**, `a64litmus` ok (JIT e interpretador, 250 mil por teste),
  e o `a64rt.mos` compila com o comando do `tools/build.sh`.
- **Não executado:** a VM (o build e o harness ainda estão sendo preparados neste Linux), o VS Code arm64 com o
  perfil para ver a fração de espera na `J.lock` depois disto, mais de 2 threads (regra de CPU do time) e WHPX/KVM.

Rodada de 2026-12-14, manhã (frente locale64; o `Locale(identifier: "fr_FR")` arm64 preso, suspeita de regressão
do d7c5adfd, 8ff4f369, 1aff33db ou 11308109):
- **Não é regressão.** É o mesmo CLZ sem LZCNT do VS Code (acima), corrigido no 30106988. A frente de compat rodou
  o caso sobre a ESP de `build/frentes/compat/esp` (13 dez. 23:14) com o kernel dela de 07:03. O `a64rt.mos` dessa
  ESP é igual, byte a byte (`cmp`), ao compilado do 6b862133, anterior à correção. Nenhum dos quatro suspeitos
  estava nessa VM. O libSystem arm64 também era o de 13 dez. (38668 KiB montados, contra 44476 da base `pend`).
- **Medido** (QEMU/TCG no Mac, `-cpu Nehalem-v2`, 2 núcleos, VM `locale64` com 1536 MiB, dylibs Swift e libicucore
  universais de `build/frentes/fi/universal`, programa em `userland/tests-swiftobjc/locale-arm64`): na pilha da
  compat (ESP, kernel e a64rt dela), o teste para depois de `passos: 3`. O `despejar-threads` mostra a thread
  principal **rodando**, com 92 s de CPU, rip 0x4001001a1059 (código gerado pelo JIT) e rsp na pilha do runtime.
  Não é uma espera em ulock, psynch, mach_msg ou kevent. A segunda thread do app espera em mach_msg (espera -7)
  com 68 ms de CPU. Na mesma pilha, só com o `a64rt.mos` trocado: 6b862133 e c7cecb6d ficam presos (60 s),
  30106988 passa em 10 s. Com o kernel do HEAD (87a77f6d) e a base `pend`, `fr_FR` passa com o a64rt de antes do
  d7c5adfd, com o do d7c5adfd, com o do 8ff4f369 e com o do HEAD (4 rodadas). Passa também com o a64rt que já
  vem na base (10 a 20 s cada). O kernel do HEAD sem o 11308109 (patch reverso) também passa. Nenhuma linha
  `a64rt: munmap do guest ... recortado/recusado` apareceu no serial. O `foundation-fi` arm64
  (`build/frentes/fi/ffi-arm`, montado às 07:19) deu **44/44 ok** com o kernel e o a64rt do HEAD.
- **mmap de arquivo grande no processo arm64** (pista da coordenação para o `ERR_MODULE_NOT_FOUND` do VS Code):
  `mmapcmp.c`, na mesma pasta, compara o FNV-1a do `read` com o do `mmap` (privado e compartilhado, arquivo inteiro,
  seis janelas em múltiplos de 16 KiB conferidas contra o `pread`) e confere que um deslocamento de 4 KiB dá `EINVAL`.
  Na libicucore (10,8 MB) e no libswiftFoundation (28,4 MB) deu **20/20 ok**, com os hashes do macOS arm64 nativo
  (c6ff85590d2bb65a e cf37f1ba7e8b5693), nas quatro combinações: a64rt d7c5adfd e HEAD com o kernel do HEAD,
  a64rt anterior ao d7c5adfd e HEAD com o kernel sem o 11308109. Nesses casos, o mmap e o pread de arquivo não
  explicam o erro do asar.
- **Teste de host:** o caso já é pego pelo `jit_bucket_prelude` (3ffd4176): com `A64JIT_LZCNT=bsr` sai 1, sem ele
  sai 0. `a64host-testes.sh` deu **73/73** no Mac (harness x86_64, Rosetta 2). Não há correção de código nesta rodada.
- **Não executado:** o guest pc do laço (o despejo só dá o rip do host, e o a64rt não imprime o pc do guest). Por
  isso, qual CLZ da ICU gira não foi identificado. Também não rodaram: o `mmapcmp` com arquivos de mais de 32 MiB e
  com o `node_modules.asar` do VS Code, WHPX/KVM, e o a64rt do 1aff33db isolado (o HEAD o contém).

Testes: `jit_fault_{mid,sub,pair,ldp,q,ld1}` (falha no meio do bloco, STP/LDP/LDP Q/ST1
parciais), `jit_sa0`, `jit_ldar`, `jit_pairs`, `jit_smc` (IC IVAU e só rede de segurança),
`jit_smc_wp`, `jit_v8` (duas funções na mesma página; reescrita parcial), `jit_badpc`, `jit_udf_first`, `jit_atomics`, `jit_xpair`, `jit_fp`, `jit_fcmp`, `jit_cvt`, `jit_fpv`, `jit_fpsr`, `jit_neon`, `jit_neon2`, `jit_neon3`, `jit_neon4`, `jit_ldn`, `jit_crypto`, `jit_sha`, `jit_sha1`, `jit_f16`, `jit_h2f`, `jit_fpv_fma`, `jit_fmas`, `jit_fmad`, `jit_fabd`, `jit_xpair_tam`, `jit_bench_int`, `jit_bench_mem`, `jit_bench_call`.

Desempenho (harness no Windows, instruções contadas pelo interpretador):

| benchmark | instruções | interp | JIT |
|---|---|---|---|
| `jit_bench_int` | 252 M | ~110 MIPS | ~1750 MIPS |
| `jit_bench_mem` | 66 M | ~90 MIPS | ~610 MIPS |
| `jit_bench_call` | 42 M | ~98 MIPS | ~430 MIPS |

Medição de 8/11 (máquina carregada por outras sessões; interp ~75–87 MIPS): inteiros 1457 MIPS, memória 677, chamadas 346. Chamadas: blocos curtos (fib) dominados pela transição entre blocos; próximo passo seria superblocos.

## Estado

| Parte | Estado |
|---|---|
| Contrato (`a64.h`, `a64_mem.h`), laço do interpretador, harness | pronto |
| INT | **pronto** (interpretador). `interp_int.c` (dados imediato/registrador), `interp_int_br.c` (desvios, exceções, sistema), `interp_int_ls.c` (loads/stores, exclusivos, LSE/LSE2, RCpc/RCpc2, LOR, LDRAA/LDRAB), `interp_int.h`. Decodificação pelo ARM ARM, com as escolhas CONSTRAINED UNPREDICTABLE do QEMU (`a64.decode`) documentadas no topo de cada arquivo. EL0 como o XNU configura (`SCTLR_EL1_REQUIRED` em `osfmk/arm64/proc_reg.h`): SA0 = 1 (SP desalinhado num load/store → FAULT com `exit_info` = SP), nAA = 0 (com LSE2: exclusivos, atômicos e acquire/release só falham ao atravessar 16 B), DC CVA*/CIVAC/IC IVAU sondam a linha; PAC "identidade" (PACGA = 0); CTR_EL0 = 0x84448004, DCZID = 4, CNTFRQ = 24 MHz. Testes: `tools/a64tests/int_{dpimm,dpreg,branch,ldst,atomic}.S` com autoverificação, iguais byte a byte ao oráculo EL0 (ignorando `\r`); `int_sys.S` (valores do M1, PAC, contadores: não comparável). Fuzz (`a64fuzz`, 42 grupos INT, build com `-DA64I_ORACLE_COMPAT`, que só desliga as quatro diferenças do QEMU listadas em `interp_int.h`): K=1 210 mil casos e K=4 328 mil casos, **0 divergências atribuíveis ao INT**; nAA = 0 conferido com monitor de nAA = 0 (24 mil casos de excl/rcpc/atomic). Sobras conhecidas, que não são do INT: STXR com base `0xffff…ffff` (o QEMU usa −1 como `exclusive_addr` vazio), endereços que no Windows são do próprio harness, desvios para o rascunho que executam dados (FP/SIMD de outras frentes) e LDLAR/STLLR marcados "deveria_udf" porque o objdump do fuzzer roda sem `+lor` (LOR é obrigatório desde o v8.1). |
| FP | **pronto** (interpretador). Todas as primitivas `a64_fp_*` de `a64.h` em software (`a64_fp.c`, escrito do zero a partir do pseudocódigo do ARM ARM; nenhuma instrução de FP do host) e todos os grupos de FP escalar (`interp_fp.c`: FP↔fixo, FP↔inteiro incl. FMOV D[1] e FJCVTZS, 1 fonte incl. FRINT32/64 e BFCVT, compare, imediato, compare condicional, 2 e 3 fontes, FCSEL; H/S/D). Placar contra QEMU 11.1 `-cpu max` (oráculo próprio `tools/a64tests/fp_oracle/fp_oracle.ps1`: 268 modelos, todas as combinações RMode/FZ/DN/FZ16/AHP, subnormais, NaN com payload, empates, limites de overflow/underflow/conversão, mais palavras aleatórias do grupo para UDF): **~10,8 milhões de vetores, 0 divergências** em resultado, FPSR, NZCV e UDF, incluindo as primitivas usadas só pelo AdvSIMD (FMULX, FRECPE/FRSQRTE/FRECPS/FRSQRTS/FRECPX, FABD, FCM*/FAC*, FCVTXN, half↔int16, URECPE/URSQRTE). Ponta a ponta: `tools/a64tests/fp_escalar.c` igual byte a byte ao oráculo EL0 (`a64cmp`). Diferenças esperadas e documentadas: FEAT_FPRCVT (o QEMU executa, nós UDF: não anunciado) e o FMA "hardfloat" do QEMU para Windows quando o IXC já está ligado (resultado do QEMU errado; zerar FPSR antes de cada instrução fundida nos testes). |
| SIMD | **pronto** (interpretador). `interp_simd.c` (decodificação de C4.1.95/96 + todos os loads/stores com V=1: LDR/STR B/H/S/D/Q em todas as formas, literal, LDP/STP/LDNP/STNP, LDUR/STUR, LD1–LD4/ST1–ST4 múltiplos e de lane, LD1R–LD4R, pós-índice imediato e registrador, regra de reinício), `interp_simd_int.c` (three same/different, two-reg misc, across lanes, pairwise, shift por imediato incl. narrowing/saturação/arredondamento/SRI/SLI, por elemento, copy, modified immediate, ZIP/UZP/TRN, EXT, TBL/TBX 1–4, RDM, DotProd, I8MM), `interp_simd_fp.c` (lanes FP16/32/64 só via `a64_fp_*`, FCVTN/L/XN, BFCVTN, FMLAL/FMLSL e *2 com FPMulAddH exato, BFDOT/BFMMLA com a aritmética "BFloat16 computation behaviors", BFMLALB/T, FCMLA/FCADD), `interp_simd_crypto.c` (AES, SHA1, SHA256, SHA512, EOR3/RAX1/XAR/BCAX, PMULL 8/64). Placar contra QEMU 11.1 `-cpu max` (oráculo diferencial próprio: uma instrução por caso, estado inteiro aleatório com valores FP especiais e todas as combinações de FPCR, compara x0..x30, sp, NZCV, FPSR, v0..v31, UDF e hash da memória): **360 mil casos** cobrindo todas as classes de codificação + palavras aleatórias do espaço SIMD, **0 divergências reais**; as 7 restantes são FMLA/FMLS/FCMLA na lane ≥1 em RN, o bug de FMA "hardfloat" do QEMU para Windows (casos conferidos com `vfmadd` do x86 dão o nosso resultado; com uma lane só, batem). O QEMU executa e nós damos UDF, como esperado, para FEAT_FP8/FP8DOT/FP8FMA, LUT, FAMINMAX, SM3/SM4 e F8F16MM (não anunciados). Ponta a ponta no harness: `tools/a64tests/simd_crypto.c` (FIPS-197, SHA-1/SHA-256 de "abc", PMULL, SHA3), `simd_int.c`, `simd_fp.c` passam. |
| JIT | pronto: toda instrução executa (nativa ou via interpretador); fuzzing de todos os 93 grupos (sementes 11, 23, 71, 72, 131, 132, 171, 201, 221 e 261 (K=8) × 27 900 casos × 6 instruções, mais 3–4 × 1000 por grupo de atômicos, FP e SIMD) e a suíte sem divergência interp × JIT. Nativos: inteiros, loads/stores, desvios, exclusivos/pares/CAS/CASP/LSE com lock e cmpxchg16b, FP escalar (aritmética, fused, FCMP/FCCMP/FCSEL, conversões FP↔int e S↔D) e FP vetorial 4S/2S/2D no caminho provado, Neon inteiro (lógicos, ADD/SUB, CMxx, MAX/MIN, MUL, deslocamentos, USHLL/SXTL, SHRN, XTN, TBL/TBX, ZIP/UZP/TRN/EXT, ADDV/UMAXV, ADDP, 3diff (ADDL/ADDW/SUBL/SUBW/MULL/MLAL/MLSL), por elemento (MUL/MLA/MLS e FMUL/FMLA/FMLS), FADDP, saturantes com QC (SQADD/UQADD/SQSUB/UQSUB em B/H/S/D, SQXTN/UQXTN/SQXTUN, SQDMULH/SQRDMULH em H), arredondados (SRSHR/URSHR/SRSRA/URSRA/RSHRN), ADDHN/SUBHN/RADDHN/RSUBHN, DUP/INS/UMOV, MOVI, LD1..LD4/ST1..ST4 múltiplos e de lane, LD1R..LD4R), cripto (AESE/AESD/AESMC/AESIMC com AES-NI, PMULL de 64 com PCLMULQDQ, EOR3/BCAX/RAX1/XAR), FP half FADD/FSUB/FMUL/FDIV/FSQRT escalar e 4H/8H, FCVT H↔S/D e FCMP H (F16C; H→S/D e FCMP/FCCMP de H também sem F16C), SHA1C/P/M, SHA1SU0/SU1, SHA1H e SHA256H/H2/SU0/SU1 (inteiros e SSE2), FMA de S e de D sem FMA3, FABD escalar, pilha de retorno. Bench: inteiros 1595 MIPS (15×), memória 670 (6,8×), chamadas 432 (4,4×). Pela chamada leve ao interpretador (sem conversão de NZCV nem descarte do cache): SHA512, estimativas FP (FRECPE/FRSQRTE: tabelas do ARM), SQSHL/SQRSHL e afins, FCVT D→H (dois arredondamentos) e o resto do SIMD/FP sem forma nativa |
| TESTES / oráculo | **pronto** (ver [Verificação](#verificação-frente-testes)): oráculo QEMU bare-metal em EL0 (`tools/a64oracle/`, `a64oracle.ps1`, `a64cmp.ps1`), fuzzing diferencial interp × JIT × QEMU por grupo de codificação com validade pelo LLVM, sequências com minimização e regressões (`tools/a64fuzz.c`), suíte diferencial C x86_64 × arm64 -O0/-O2/-O3 (`tools/a64oracle/csuite/`), placar (`tools/a64placar.ps1`, tabela abaixo). Limitações do QEMU para Windows tratadas e documentadas (FMA hardfloat, SA0, STXR, DC/IC sem sonda). |
| RUNTIME | pronto (8 nov. 2026): no QEMU do mOS (WHPX, 4 CPUs) e no machotest, `tests-a64rt` passa 21/21 com o interpretador e com o JIT; binários arm64 reais (slices do Claude.app: `disclaimer` em C e `claude-ssh-askpass` em Go) rodam pelo tradutor; a proteção de página no kernel para a rede de SMC do JIT já existe (`uvm_jit_wprotect`/`PTE_JWP`, `docs/tradutor-arm64-pendencias.md` §2). Em 2026-12-13: `pick_slice` prefere arm64 a arm64e e o `svc #0x80` cru ganhou open/close/lseek/dup/pipe/pread/pwrite/ids (só compilado, não rodou na VM) |
| LIBSYS | **pronto** para C/ObjC/C++ (8 nov. 2026, ver [seção](#libsystem-e-bibliotecas-do-sistema-em-arm64-frente-libsys)): `build/libSystem-arm64.mos` com o triplo `arm64-apple-macos11-elf` (ABI da Apple), IR idêntico ao de `-target aarch64-macos` em 99/99 arquivos; asm arm64 próprio, libunwind do LLVM (também no x86), exceções ObjC de verdade (as duas arquiteturas), compiler-rt, sysctl/páginas do Apple Silicon; libc++/libc++abi, sqlite, ICU, zlib e WebKit universais. `tests-a64libsys` 36/36 (Foundation, AppKit, @try/@catch pelo tradutor) e 6/6 com as dylibs do disco; `tests-a64rt` 0 falhas com este libSystem. Cadeia Swift universal (stdlib, runtime, overlays, Concurrency, Foundation, Combine, SwiftUI, UIKit e frameworks do mOS, 38 binários; `tools/build-swift-arm64.ps1`): `tests-swiftobjc` swift 13/13 e foundation 23/23 no arm64 pelo tradutor. Falta: app SwiftUI arm64 de ponta a ponta |

<!-- placar:inicio -->
### Placar da verificação

Gerado por `tools/a64placar.ps1` em 2026-11-08 16:22 (semente 20261115, 2000 casos por grupo, com JIT). Oráculo: QEMU 11.1 `-cpu max` em EL0 sob `tools/a64oracle/mon.c`. Colunas: **exec** = casos em que a instrução deveria executar (o LLVM com os recursos de `A64_FEATURES` a conhece e o QEMU executa); **impl.** = desses, quantos o interpretador executa; **batem** = estado final igual ao do QEMU; **div.** = executa e diverge; **UDF ind.** = QEMU executa e nós damos UDF; **dev. UDF** = deveria ser UDF (recurso não anunciado, ou o QEMU dá UDF) e executamos; **FMA?** = divergência só em lanes de FMA que o QEMU do Windows calcula errado e que não deu para isolar; **JIT≠** = JIT diferente do interpretador.

| Frente | Grupos | Casos | Exec | Impl. | Batem | Div. | UDF ind. | Dev. UDF | FMA? | JIT≠ |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| INT | 43 | 86000 | 65764 | 65764 (100%) | 65764 (100%) | 0 | 0 | 1 | 0 | 0 |
| FP | 9 | 18000 | 15545 | 15545 (100%) | 15545 (100%) | 0 | 0 | 0 | 0 | 0 |
| SIMD | 41 | 82000 | 72359 | 72359 (100%) | 72357 (100%) | 0 | 0 | 0 | 2 | 0 |

Sequências (K=8 instruções válidas misturadas por caso, divergências minimizadas): 27900 casos, **2 divergentes**, 0 com JIT≠interp.

<details><summary>Por grupo de codificação</summary>

| Grupo | Frente | Casos | Exec | Impl. | Batem | Div. | UDF ind. | Dev. UDF | FMA? | JIT≠ |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| dp.pcrel | INT | 2000 | 2000 | 2000 | 2000 | 0 | 0 | 0 | 0 | 0 |
| dp.addsub_imm | INT | 2000 | 2000 | 2000 | 2000 | 0 | 0 | 0 | 0 | 0 |
| dp.addsub_tags | INT | 2000 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| dp.logic_imm | INT | 2000 | 1906 | 1906 | 1906 | 0 | 0 | 0 | 0 | 0 |
| dp.movewide | INT | 2000 | 1877 | 1877 | 1877 | 0 | 0 | 0 | 0 | 0 |
| dp.bitfield | INT | 2000 | 1775 | 1775 | 1775 | 0 | 0 | 0 | 0 | 0 |
| dp.extract | INT | 2000 | 1717 | 1717 | 1717 | 0 | 0 | 0 | 0 | 0 |
| br.cond | INT | 2000 | 1770 | 1770 | 1770 | 0 | 0 | 0 | 0 | 0 |
| br.exception | INT | 2000 | 1824 | 1824 | 1824 | 0 | 0 | 0 | 0 | 0 |
| sys.hint | INT | 2000 | 2000 | 2000 | 2000 | 0 | 0 | 0 | 0 | 0 |
| sys.barrier | INT | 2000 | 1075 | 1075 | 1075 | 0 | 0 | 0 | 0 | 0 |
| sys.pstate | INT | 2000 | 933 | 933 | 933 | 0 | 0 | 0 | 0 | 0 |
| sys.sysinstr | INT | 2000 | 966 | 966 | 966 | 0 | 0 | 0 | 0 | 0 |
| sys.sysreg | INT | 2000 | 807 | 807 | 807 | 0 | 0 | 0 | 0 | 0 |
| sys.outros | INT | 2000 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| **br.reg** | INT | 2000 | 1613 | 1613 | 1613 | 0 | 0 | 1 | 0 | 0 |
| br.imm | INT | 2000 | 2000 | 2000 | 2000 | 0 | 0 | 0 | 0 | 0 |
| br.cmp | INT | 2000 | 1998 | 1998 | 1998 | 0 | 0 | 0 | 0 | 0 |
| br.test | INT | 2000 | 2000 | 2000 | 2000 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_mult | SIMD | 2000 | 1814 | 1814 | 1814 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_mult_post | SIMD | 2000 | 1839 | 1839 | 1839 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_single | SIMD | 2000 | 1832 | 1832 | 1832 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_single_post | SIMD | 2000 | 1868 | 1868 | 1868 | 0 | 0 | 0 | 0 | 0 |
| ls.excl | INT | 2000 | 1155 | 1155 | 1155 | 0 | 0 | 0 | 0 | 0 |
| ls.rcpc_unscaled | INT | 2000 | 1942 | 1942 | 1942 | 0 | 0 | 0 | 0 | 0 |
| ls.literal | INT | 2000 | 2000 | 2000 | 2000 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_literal | SIMD | 2000 | 1927 | 1927 | 1927 | 0 | 0 | 0 | 0 | 0 |
| ls.pair | INT | 2000 | 1890 | 1890 | 1890 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_pair | SIMD | 2000 | 1936 | 1936 | 1936 | 0 | 0 | 0 | 0 | 0 |
| ls.imm9 | INT | 2000 | 1943 | 1943 | 1943 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_imm9 | SIMD | 2000 | 1837 | 1837 | 1837 | 0 | 0 | 0 | 0 | 0 |
| ls.atomic | INT | 2000 | 1817 | 1817 | 1817 | 0 | 0 | 0 | 0 | 0 |
| ls.regoff | INT | 2000 | 1837 | 1837 | 1837 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_regoff | SIMD | 2000 | 1803 | 1803 | 1803 | 0 | 0 | 0 | 0 | 0 |
| ls.pac | INT | 2000 | 1783 | 1783 | 1783 | 0 | 0 | 0 | 0 | 0 |
| ls.uimm | INT | 2000 | 1967 | 1967 | 1967 | 0 | 0 | 0 | 0 | 0 |
| simd.ls_uimm | SIMD | 2000 | 1898 | 1898 | 1898 | 0 | 0 | 0 | 0 | 0 |
| ls.outros | INT | 2000 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| dp.2src | INT | 2000 | 1748 | 1748 | 1748 | 0 | 0 | 0 | 0 | 0 |
| dp.1src | INT | 2000 | 1799 | 1799 | 1799 | 0 | 0 | 0 | 0 | 0 |
| dp.logic_reg | INT | 2000 | 1924 | 1924 | 1924 | 0 | 0 | 0 | 0 | 0 |
| dp.addsub_shift | INT | 2000 | 1868 | 1868 | 1868 | 0 | 0 | 0 | 0 | 0 |
| dp.addsub_ext | INT | 2000 | 1737 | 1737 | 1737 | 0 | 0 | 0 | 0 | 0 |
| dp.adc | INT | 2000 | 2000 | 2000 | 2000 | 0 | 0 | 0 | 0 | 0 |
| dp.rmif | INT | 2000 | 1722 | 1722 | 1722 | 0 | 0 | 0 | 0 | 0 |
| dp.setf | INT | 2000 | 1691 | 1691 | 1691 | 0 | 0 | 0 | 0 | 0 |
| dp.ccmp_reg | INT | 2000 | 1745 | 1745 | 1745 | 0 | 0 | 0 | 0 | 0 |
| dp.ccmp_imm | INT | 2000 | 1757 | 1757 | 1757 | 0 | 0 | 0 | 0 | 0 |
| dp.csel | INT | 2000 | 1770 | 1770 | 1770 | 0 | 0 | 0 | 0 | 0 |
| dp.3src | INT | 2000 | 1408 | 1408 | 1408 | 0 | 0 | 0 | 0 | 0 |
| dp.outros | INT | 2000 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| fp.fixed | FP | 2000 | 1701 | 1701 | 1701 | 0 | 0 | 0 | 0 | 0 |
| fp.int | FP | 2000 | 1775 | 1775 | 1775 | 0 | 0 | 0 | 0 | 0 |
| fp.1src | FP | 2000 | 1696 | 1696 | 1696 | 0 | 0 | 0 | 0 | 0 |
| fp.cmp | FP | 2000 | 1720 | 1720 | 1720 | 0 | 0 | 0 | 0 | 0 |
| fp.imm | FP | 2000 | 1683 | 1683 | 1683 | 0 | 0 | 0 | 0 | 0 |
| fp.ccmp | FP | 2000 | 1740 | 1740 | 1740 | 0 | 0 | 0 | 0 | 0 |
| fp.2src | FP | 2000 | 1720 | 1720 | 1720 | 0 | 0 | 0 | 0 | 0 |
| fp.csel | FP | 2000 | 1768 | 1768 | 1768 | 0 | 0 | 0 | 0 | 0 |
| fp.3src | FP | 2000 | 1742 | 1742 | 1742 | 0 | 0 | 0 | 0 | 0 |
| crypto.aes | SIMD | 2000 | 1710 | 1710 | 1710 | 0 | 0 | 0 | 0 | 0 |
| crypto.sha3reg | SIMD | 2000 | 1762 | 1762 | 1762 | 0 | 0 | 0 | 0 | 0 |
| crypto.sha2reg | SIMD | 2000 | 1699 | 1699 | 1699 | 0 | 0 | 0 | 0 | 0 |
| crypto.sha512_3 | SIMD | 2000 | 1834 | 1834 | 1834 | 0 | 0 | 0 | 0 | 0 |
| crypto.4reg | SIMD | 2000 | 1866 | 1866 | 1866 | 0 | 0 | 0 | 0 | 0 |
| crypto.xar | SIMD | 2000 | 2000 | 2000 | 2000 | 0 | 0 | 0 | 0 | 0 |
| crypto.sha512_2 | SIMD | 2000 | 1789 | 1789 | 1789 | 0 | 0 | 0 | 0 | 0 |
| simds.copy | SIMD | 2000 | 1687 | 1687 | 1687 | 0 | 0 | 0 | 0 | 0 |
| simds.3same_fp16 | SIMD | 2000 | 1768 | 1768 | 1768 | 0 | 0 | 0 | 0 | 0 |
| simds.2misc_fp16 | SIMD | 2000 | 1754 | 1754 | 1754 | 0 | 0 | 0 | 0 | 0 |
| simds.3same_extra | SIMD | 2000 | 1708 | 1708 | 1708 | 0 | 0 | 0 | 0 | 0 |
| simds.2misc | SIMD | 2000 | 1786 | 1786 | 1786 | 0 | 0 | 0 | 0 | 0 |
| simds.pairwise | SIMD | 2000 | 1743 | 1743 | 1743 | 0 | 0 | 0 | 0 | 0 |
| simds.3diff | SIMD | 2000 | 1711 | 1711 | 1711 | 0 | 0 | 0 | 0 | 0 |
| simds.3same | SIMD | 2000 | 1757 | 1757 | 1757 | 0 | 0 | 0 | 0 | 0 |
| simds.shift | SIMD | 2000 | 1761 | 1761 | 1761 | 0 | 0 | 0 | 0 | 0 |
| simds.indexed | SIMD | 2000 | 1744 | 1744 | 1744 | 0 | 0 | 0 | 0 | 0 |
| simdv.tbl | SIMD | 2000 | 1762 | 1762 | 1762 | 0 | 0 | 0 | 0 | 0 |
| simdv.perm | SIMD | 2000 | 1889 | 1889 | 1889 | 0 | 0 | 0 | 0 | 0 |
| simdv.ext | SIMD | 2000 | 1771 | 1771 | 1771 | 0 | 0 | 0 | 0 | 0 |
| simdv.copy | SIMD | 2000 | 1813 | 1813 | 1813 | 0 | 0 | 0 | 0 | 0 |
| simdv.3same_fp16 | SIMD | 2000 | 1915 | 1915 | 1915 | 0 | 0 | 0 | 0 | 0 |
| simdv.2misc_fp16 | SIMD | 2000 | 1784 | 1784 | 1784 | 0 | 0 | 0 | 0 | 0 |
| simdv.3same_extra | SIMD | 2000 | 1746 | 1746 | 1746 | 0 | 0 | 0 | 0 | 0 |
| simdv.2misc | SIMD | 2000 | 1858 | 1858 | 1858 | 0 | 0 | 0 | 0 | 0 |
| simdv.across | SIMD | 2000 | 1722 | 1722 | 1722 | 0 | 0 | 0 | 0 | 0 |
| simdv.3diff | SIMD | 2000 | 1862 | 1862 | 1862 | 0 | 0 | 0 | 0 | 0 |
| simdv.3same | SIMD | 2000 | 1922 | 1922 | 1922 | 0 | 0 | 0 | 0 | 0 |
| simdv.modimm | SIMD | 2000 | 1865 | 1865 | 1865 | 0 | 0 | 0 | 0 | 0 |
| simdv.shift | SIMD | 2000 | 1778 | 1778 | 1778 | 0 | 0 | 0 | 0 | 0 |
| simdv.indexed | SIMD | 2000 | 1839 | 1839 | 1837 | 0 | 0 | 0 | 2 | 0 |
| simd.outros | SIMD | 2000 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| naoalocado | INT | 2000 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

</details>

Testes ELF (`build/a64tests`, a64test × oráculo): **39 de 39** passam.

Suíte diferencial C (`tools/a64oracle/csuite`: x86_64 nativo × arm64 -O0/-O2/-O3 no a64test e no QEMU): **21 de 21** binários iguais.
<!-- placar:fim -->

