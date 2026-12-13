# Testes e oráculo

[← índice](README.md)

A verificação tem três camadas, cada uma verificando a seguinte:

```mermaid
flowchart LR
    Q["QEMU aarch64 -cpu max<br/>em EL0 (mon.c)"] -- "oráculo" --> I["interpretador"]
    I -- "oráculo interno" --> J["JIT"]
    J --> P["processo arm64 inteiro<br/>(machotest, VM do mOS)"]
    I --> P
```

1. **Instrução**: o interpretador é comparado com um ARM de referência (QEMU em EL0, sob um monitor próprio).
2. **Motor**: o JIT é comparado com o interpretador, caso a caso, com o mesmo estado inicial.
3. **Processo**: binários Mach-O arm64 rodam com o carregador do kernel, o `a64rt` e o libSystem arm64, no harness
   Linux (`machotest`) ou na VM do mOS.

## Ferramentas

### Instrução e motor

| Ferramenta | Plataforma | O que compara |
|---|---|---|
| [tools/a64test.c](../../../tools/a64test.c) | Windows | Harness: roda um ELF64 AArch64 estático (endereços fixos de `tools/a64oracle/fz.h`) ou um lote do fuzzer. Syscalls de teste: `svc #0x80` com x16 = 1 exit, 4 write, 20 getpid, 0x4000 dump; `svc #0x4001` dump, `#0x4002` exit(0). UDF sai com 132, BRK com 133 |
| [tools/a64oracle/mon.c](../../../tools/a64oracle/mon.c) | QEMU `-M virt` | Monitor bare-metal em EL1 que roda o **mesmo** programa em EL0 e imprime exatamente o que o `a64test` imprimiria (mesmos endereços, syscalls, dump e códigos) |
| [tools/a64oracle.ps1](../../../tools/a64oracle.ps1) | Windows | Roda um ELF no QEMU sob o `mon.c` |
| [tools/a64cmp.ps1](../../../tools/a64cmp.ps1) | Windows | `a64test` (interpretador e, com `-Jit`, o JIT) × oráculo num ELF: stdout, stderr e código de saída |
| [tools/a64fuzz.c](../../../tools/a64fuzz.c) | Windows | Fuzz diferencial interpretador × JIT × QEMU por grupo de codificação (máscara/valor da árvore C4.1 do ARM ARM), com K instruções por caso, estado inicial aleatório (inteiros, FP especiais, ponteiros para o rascunho) e estado final completo comparado (x, sp, NZCV, FPCR, FPSR, DIT/SSBS, `tpidr_el0`, v0..v31, hash do rascunho) |
| [tools/a64placar.ps1](../../../tools/a64placar.ps1) | Windows | Roda tudo (fuzz K=1, sequências, ELF × oráculo, suíte C) e reescreve a tabela "Placar da verificação" de [tradutor-arm64.md](../../tradutor-arm64.md) |
| `tools/a64oracle/csuite` | Windows | Suíte diferencial C: x86_64 nativo × arm64 -O0/-O2/-O3 no `a64test` e no QEMU |
| `tools/a64tests/fp_oracle/fp_oracle.ps1` | Windows | Oráculo dedicado de FP escalar ([simd-e-ponto-flutuante.md](simd-e-ponto-flutuante.md)) |
| [tools/a64host.c](../../../tools/a64host.c) | Linux | O mesmo contrato do `a64test` (ELF ou lote), mais `--count` (instruções) e `--tempo` |
| [tools/a64-linux.sh](../../../tools/a64-linux.sh) | Linux | `build`, `cmp` (interp × JIT × QEMU por ELF), `oracle`, `fuzz` (mesmos argumentos do `a64fuzz.c`), `litmus`, `jitcache` (cache de 16 KiB: estouro e esvaziamento). Trabalho pesado entra na trava `/tmp/mos-pesado.lock` com `nice 10` e espera 3000 MB livres |
| [tools/a64host-testes.sh](../../../tools/a64host-testes.sh) | Linux | Todos os ELF de `tools/a64tests` nos dois motores; exige a mesma saída e o código esperado (0, ou 139/132 nos testes de FAULT/UDF). Sem QEMU. `jit_bench_*` só com `BENCH=1` |
| [tools/a64fuzz_host.c](../../../tools/a64fuzz_host.c) | Linux | Fuzz interpretador × JIT sem oráculo (os grupos do `a64fuzz.c` menos os que leem contadores) |
| [tools/a64simd_chk.c](../../../tools/a64simd_chk.c) | Linux | JIT de AdvSIMD/FP × interpretador, uma instrução por caso |
| [tools/a64xmon_host.c](../../../tools/a64xmon_host.c) | Linux, macOS x86_64 | Monitor exclusivo, barreiras e LSE ([atomicos-e-monitor-exclusivo.md](atomicos-e-monitor-exclusivo.md)) |
| [tools/a64litmus_host.c](../../../tools/a64litmus_host.c) | Linux, macOS x86_64 | SB/MP com duas threads |
| [tools/a64hostcheck.c](../../../tools/a64hostcheck.c) | Linux | Faixas que uma syscall grava no guest (`writes.c`), plano da pilha do host, recuperação de falta no JIT, invalidação seguida de reexecução. Usa `uc_mcontext.gregs`: não compila no macOS |
| [tools/a64page_test.c](../../../tools/a64page_test.c) | qualquer | Política de página de 16 KiB contra um modelo do cursor de `mmap` |
| [tools/jit-medida.sh](../../../tools/jit-medida.sh) | Linux | Mediana, MAD, mínimo e máximo de `jit_bench_{call,int,mem,leaf,br}` em MIPS (11 repetições, `taskset` se houver) |

### Processo

| Ferramenta | O que roda |
|---|---|
| [tools/a64rt-testes.sh](../../../tools/a64rt-testes.sh) | No Linux, sem VM: `tools/machotest.c` (o carregador do kernel compilado para o host) monta o processo, o `a64rt.mos` traduz e o libSystem arm64 atende. Roda `tests-a64libsys/abi.mm` (critério) e `tests-a64rt` (informativo: o machotest não emula `alarm`, `fork`, SIGPIPE nem porta Mach) com `MOS_A64_ENGINE=interp` e `=jit` |
| [tools/a64rt-teste-vm.sh](../../../tools/a64rt-teste-vm.sh) | A ESP do `tools/build.sh` sem `/Aplicativos`, no QEMU do mOS (KVM se `/dev/kvm` abre, senão TCG), jobs do launchd no boot: `tests-a64rt` e `abi.mm` nos dois motores; opcionalmente um binário arm64 real com `MOS_ARCH=arm64` |
| [tools/arm64-imagem-teste.sh](../../../tools/arm64-imagem-teste.sh) | `lipo-mos.py` e `verificar-imagem-arm64.py` com dylibs reais ([libsystem-arm64-e-universais.md](libsystem-arm64-e-universais.md)) |
| `tools/build-a64rt-teste.ps1`, `tools/build-a64test.ps1` | Equivalentes no Windows |

Programas de teste:

- [tools/a64tests/](../../../tools/a64tests): 69 arquivos; a maioria `jit_*` (50), mais `int_*` (8), `simd_*` (3),
  `fp_*`, `regress*`, `hello.S`. O teste se autoverifica (sai 0) ou bate byte a byte com o oráculo. A marca
  `a64cmp: nao-comparavel` (valores do M1, contadores) só exige o mesmo resultado nos dois motores.
- [userland/tests-a64rt/main.cpp](../../../userland/tests-a64rt/main.cpp): seções `threads`, `mutex`, `sinais`,
  `sistema`, `pagina`, `smc`, `fork`, `spawn`, `svc`, `fixo`, `cxx` (thread_local, raise, máscara, pendentes,
  `pthread_kill`, SIGSEGV com far/esr e mcontext alterado, brk, udf, sigaltstack, exceções C++, `posix_spawn`
  arm64→x86_64 e arm64→arm64).
- [userland/tests-a64libsys/](../../../userland/tests-a64libsys): `abi.mm` (Foundation, AppKit, `@try/@catch` pelo
  tradutor) e `dylibs.cpp` (dylibs do disco).

## O oráculo: o que ele é e o que não é

O `mon.c` configura EL0 como o XNU, para que o QEMU se comporte como um processo macOS:

- MMU de 4 KiB, VA de 48 bits, TBI0 = 0 (sem tag no endereço);
- `SCTLR_EL1` do XNU: SA0 = 1 (o QEMU não implementa a checagem), nAA = 0, UCI = 1; DC ZVA e CTR_EL0 caem no
  monitor e são emulados com os valores do M1; WFI/WFE continuam;
- EnIA/EnIB/EnDA/EnDB = 0: PAC "identidade", igual ao tradutor;
- SVE/SME com trap (UDF); MOPS desligado; CNTVCT/CNTPCT legíveis.

Limites que todo resultado do oráculo carrega:

| Limite | Efeito |
|---|---|
| QEMU `-cpu max` anuncia mais do que o mOS | Instrução de recurso não anunciado: o QEMU executa e o mOS dá UDF. O fuzzer trata isso na coluna "UDF ind."/"dev. UDF" |
| QEMU não implementa SA0 nem nAA = 0, e alinha o STXR depois do monitor | Build com `A64I_ORACLE_COMPAT` troca essas escolhas ([decodificador-e-interpretador.md](decodificador-e-interpretador.md#escolhas-documentadas)) |
| O exclusivo do QEMU é CAS do valor | `int_xmon` diverge por definição; o monitor é testado pelo `a64xmon_host.c` |
| FMA do QEMU para Windows arredonda duas vezes com IXC ligado | Coluna "FMA?" |
| Oráculo é o QEMU, não um M1 | Valores do hardware (CTR_EL0, contadores, estimativas FRECPE) são conferidos contra o ARM ARM e registros do M1, não contra silício |

## Placares registrados

### Windows, placar completo (`a64placar.ps1`)

2026-11-08 16:22, semente 20261115, 2000 casos por grupo, com JIT. Oráculo: QEMU 11.1 `-cpu max` em EL0 sob `mon.c`.
Fonte: [tradutor-arm64.md](../../tradutor-arm64.md), seção "Placar da verificação".

| Frente | Grupos | Casos | Exec | Batem | Div. | UDF ind. | Dev. UDF | FMA? | JIT≠ |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| INT | 43 | 86000 | 65764 | 65764 | 0 | 0 | 1 | 0 | 0 |
| FP | 9 | 18000 | 15545 | 15545 | 0 | 0 | 0 | 0 | 0 |
| SIMD | 41 | 82000 | 72359 | 72357 | 0 | 0 | 0 | 2 | 0 |

- Sequências K=8: 27900 casos, 2 divergentes, 0 JIT≠interpretador.
- ELF × oráculo: 39 de 39. Suíte C: 21 de 21.

**Reclassificação posterior** ([tradutor-arm64-pendencias.md](../../tradutor-arm64-pendencias.md), PR #28, 10 nov.,
QEMU 11.1.0 no Linux, LLVM 23.1.5): o "dev. UDF" de `br.reg` era um `ret x11` que caía num STLXP do rascunho atravessando 16 bytes: o mOS dá FAULT (o ARM manda conferir o alinhamento antes do monitor), o QEMU devolve status 1 sem acessar, que é IMPLEMENTATION DEFINED; as duas
sequências divergentes eram CMPBR (`cbge`/`cbeq`), que o mOS não anuncia; os 2 "FMA?" batem no QEMU do Linux. Com o
fuzzer ajustado, a mesma semente dá 0 divergências nos 186000 casos de uma instrução e nas 27900 sequências. **O JIT
não entrou nessas rodadas.**

### Linux

| Data | O que | Resultado | Fonte |
|---|---|---|---|
| 15 nov. 2026 | `a64host-testes.sh` | 55/55 | [tradutor-arm64.md](../../tradutor-arm64.md) |
| 15 nov. 2026 | `a64fuzz_host` (interp × JIT) | 87 grupos K=1 (sementes 11 e 23, 3000 casos) e 88 com K=6/K=8: 0 divergências, depois de três correções em `jit_simd.h` | idem |
| 16 nov. 2026 | Placar completo × QEMU 10.2 | Semente 20261116, 139500 casos K=1; semente 20261117, 18600 sequências K=8: 0 divergências, 0 JIT≠ | [tradutor-arm64-isa-jit-plano.md](../../tradutor-arm64-isa-jit-plano.md) |
| 16 nov. 2026 | ELF × QEMU 10.2 | 62 iguais | idem |
| 16 nov. 2026 | Litmus, 500000 iterações por teste | 0 proibidos; controle 57285 reordenações | idem |
| registro sem data | Oráculo de FP | ~10,8 milhões de vetores, 0 divergências | [tradutor-arm64.md](../../tradutor-arm64.md) |
| registro sem data | Oráculo de SIMD | 360 mil casos, 0 divergências reais | idem |

### Processo

| Data | Onde | Resultado | Fonte |
|---|---|---|---|
| 8 nov. 2026 | QEMU do mOS (WHPX, 4 CPUs) e machotest | `tests-a64rt` 21/21 nos dois motores (antes dos testes de SMC) | [tradutor-arm64-runtime-falta.md](../../tradutor-arm64-runtime-falta.md) |
| 8 nov. 2026 | VM | `tests-a64libsys` 36/36 no arm64, `dylibs.cpp` 6/6 (outro doc registra 37/37) | [tradutor-arm64.md](../../tradutor-arm64.md), [libsys-pendencias.md](../../libsys-pendencias.md) |
| 15 nov. 2026 | VM a partir do Linux, KVM (`a64rt-teste-vm.sh`) | `tests-a64rt` 0 falhas e `abi.mm` 0 falhas, interpretador e JIT | [tradutor-arm64.md](../../tradutor-arm64.md) |
| 15 nov. 2026 | machotest | `abi.mm`: 40 verificações, 0 falhas, nos dois motores | idem |
| 15 nov. 2026 | machotest | Codex CLI 0.167.0 arm64: `codex --version` sai 0; `codex login status` imprime "Not logged in" | idem |
| registro | VM | Swift arm64: `tests-swiftobjc` swift 13/13 e foundation 23/23 | idem |

### O que rodei para este manual (2026-12-13)

No macOS 27.2, Apple M5 Max, Apple clang 21.0.0, binários x86_64 no Rosetta 2, em
`/private/tmp/claude-501/s/964979236529/scratchpad/tradutor/`:

| Teste | Resultado |
|---|---|
| `a64xmon_host.c` com JIT | `a64xmon: ok`, código 0 |
| `a64litmus_host.c`, 200000 × 5 | 0 proibidos nos dois motores; controle: 41253 (JIT) e 20587 (interp.) em 1000000; código 0 |
| `a64page_test.c` | 32 ok, 1 falha de verificação textual desatualizada (`darwin.c` → `sysctl.c`); código 1 |
| `arm64-imagem-teste.sh` (cópia com `ROOT` e diretório temporário trocados; zig 0.17.1) | 14 ok, código 0 |

Não rodei nada que use QEMU, nem os scripts PowerShell, nem o build.

## Estado: testado, parcial, ausente

| Área | Testado (onde) | Parcial | Ausente |
|---|---|---|---|
| Semântica das instruções | Interpretador × QEMU, todas as frentes (Windows 8 nov.; Linux 16 nov.) | Valores que só o silício dá (CTR_EL0, contadores) | Comparação com um M1 de verdade |
| JIT × interpretador | Fuzz K=1 e K=8 (Linux 15–16 nov.), `a64host-testes` 55/55 | As reclassificações de 10 nov. não rodaram o JIT | |
| Monitor exclusivo | `a64xmon_host.c`, litmus | | `int_xmon` contra o QEMU (diverge por definição) |
| Rede de SMC com PTE real | machotest; `tests-a64rt smc` | | Registro explícito do `smc` no QEMU do mOS (o 21/21 de 8 nov. é anterior a ele) |
| Cache compartilhado entre processos (`jit_share.c`) | | | Nenhum teste; bug provável ([jit.md](jit.md#cache-compartilhado-entre-processos)) |
| W^X por thread em MAP_JIT | `tests-a64rt` usa `pthread_jit_write_protect_np` | Página MAP_JIT sem tradução continua gravável com a janela fechada | |
| Apps reais arm64 | `disclaimer`, `claude-ssh-askpass`, Codex CLI (machotest) | WhatsApp arm64 no machotest | Claude, Cursor, Slack, Grok, Codex desktop e VS Code arm64 na VM: pendentes; o Claude arm64 caiu depois de ~15 min na VM ([tradutor-arm64-runtime-falta.md](../../tradutor-arm64-runtime-falta.md)) |
| Build | `verificar-imagem-arm64.py` no fim do `build.sh` | | O `build.sh` não roda nenhum teste de host do tradutor |
