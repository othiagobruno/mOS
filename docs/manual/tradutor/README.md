# Tradutor ARM64 do mOS: manual técnico

O mOS é x86_64, mas carrega apps de macOS feitos só para Apple Silicon. Quem faz isso é o tradutor: um interpretador
e um JIT que transformam instruções A64 (modo usuário, EL0) em x86_64 dentro do próprio processo. O processo
traduzido é **inteiro arm64**: o executável, as dylibs do app e o libSystem são arm64. A única fronteira com o lado
x86_64 é a syscall.

Este manual é para quem vai mexer no código. Cada página diz o que o código faz, onde isso está e o que foi testado
(onde, quando, com que resultado). O contrato formal continua em [docs/tradutor-arm64.md](../../tradutor-arm64.md).
Quando um doc antigo e o código discordam, este manual segue o código. As discordâncias estão listadas no fim.

## Como um processo arm64 sobe

O carregador do kernel monta o processo inteiro, inclusive a imagem do app e o libSystem arm64. Só depois a thread
entra no runtime `a64rt.mos`, que roda o código guest.

```mermaid
flowchart TD
    A["execve / posix_spawn de um Mach-O"] --> B{"kernel/compat/macho.c<br/>choose_arch()"}
    B -- "tem fatia x86_64<br/>(e ninguém pediu arm64)" --> X["processo x86_64 nativo<br/>libSystem.mos embutido no kernel"]
    B -- "só arm64/arm64e, ou MOS_ARCH=arm64,<br/>ou /Sistema/Biblioteca/a64/preferir-arm64" --> C["ls_cur = 1<br/>libSystem arm64 lido do disco<br/>(/Sistema/Biblioteca/a64/libSystem.mos)<br/>em LIBSYSTEM_BASE = USER_BASE + 1 MiB"]
    C --> D["pick_slice() escolhe a fatia arm64<br/>do executável e de cada dylib;<br/>chained fixups, stubs de ausentes,<br/>segmentos estendidos à página de 16 KiB"]
    D --> E["map_a64rt(): a64rt.mos (ELF x86_64)<br/>em A64RT_BASE = 0x400041000000,<br/>pilha do host de 1 MiB, a64rt_boot_t"]
    E --> F["thread começa em _start (start.S)<br/>rdi = a64rt_boot_t*"]
    F --> G["rt_main() (rt.c): a64_cpu na base da pilha,<br/>escolhe o motor, instala os sinais;<br/>pc = cx_start arm64, x0 = cx_start_t*"]
    G --> H["rt_run_thread(): a64_run()"]
    H --> I{"motor"}
    I -- "JIT (padrão)" --> J["jit_loop: cache de saltos → hash<br/>→ traduz o bloco → executa x86_64"]
    I -- "interp" --> K["a64_interp_run: decodifica e<br/>executa uma instrução por vez"]
    J --> L{"saída do motor"}
    K --> L
    L -- "svc #0x4d4f" --> M["mos_svc(): repassa 1:1 ao int 0x80<br/>(algumas emuladas no runtime)"]
    L -- "svc com outro imediato" --> N["darwin_svc(): número em x16,<br/>erro no bit C"]
    L -- "BRK / UDF / HLT / FAULT" --> O["sinal arm64 entregue ao guest<br/>(quadro Darwin na pilha do guest)"]
    M --> H
    N --> H
    O --> H
```

## Páginas

| Página | Assunto |
|---|---|
| [arquitetura.md](arquitetura.md) | Por que o processo é todo arm64, mapa de memória, peças e quem chama quem, o contrato de `a64.h`, como o `a64rt.mos` é compilado |
| [decodificador-e-interpretador.md](decodificador-e-interpretador.md) | Decodificação de primeiro nível, os grupos do ARM ARM, regra de reinício, escolhas CONSTRAINED UNPREDICTABLE, registradores de sistema |
| [jit.md](jit.md) | Tradução de blocos, traço, cache de registradores, flags preguiçosas, chamada ao interpretador, encadeamento, pilha de retorno, invalidação, SMC, W^X, recuperação de falha, cache compartilhado |
| [memoria-e-pagina-16k.md](memoria-e-pagina-16k.md) | Endereço do guest = endereço do host, página guest de 16 KiB sobre o kernel de 4 KiB, escritas do kernel que o JIT precisa ver |
| [atomicos-e-monitor-exclusivo.md](atomicos-e-monitor-exclusivo.md) | Modelo de memória ARM sobre TSO, barreiras, LDXR/STXR por época, LSE, LSE2, preempção |
| [simd-e-ponto-flutuante.md](simd-e-ponto-flutuante.md) | Primitivas `a64_fp_*` em software, AdvSIMD no interpretador, o que o JIT emite em SSE/AVX e com que condição |
| [syscalls-e-sinais.md](syscalls-e-sinais.md) | A fronteira com o kernel: `svc #0x4d4f`, `svc #0x80`, threads, fork/exec/spawn, sinais com `ucontext` arm64, faltas, ESR |
| [abi-arm64-da-apple.md](abi-arm64-da-apple.md) | O PCS arm64 da Apple e onde ele difere do AAPCS64 (x18, variádicos, `char`, `long double`, extensão de argumentos, TSD) |
| [libsystem-arm64-e-universais.md](libsystem-arm64-e-universais.md) | Build do libSystem arm64, o triplo `arm64-apple-macos11-elf`, asm próprio, bibliotecas universais, `lipo-mos.py`, `verificar-imagem-arm64.py` |
| [testes-e-oraculo.md](testes-e-oraculo.md) | Harnesses (Windows e Linux), oráculo QEMU, fuzzing diferencial, placares com data e semente, testes de processo e de VM |
| [cobertura-da-isa.md](cobertura-da-isa.md) | Tabela do que está e do que não está implementado, por recurso, com o registrador de ID correspondente |

## Por onde começar a ler o código

1. [userland/a64/a64.h](../../../userland/a64/a64.h): o contrato. Estado da CPU, códigos de saída, regra de reinício,
   primitivas de FP, serviços do hospedeiro, lista `A64_FEATURES`.
2. [userland/a64/interp.c](../../../userland/a64/interp.c) (59 linhas): o laço e a decodificação de primeiro nível.
3. [userland/a64rt/rt.c](../../../userland/a64rt/rt.c): `rt_main` e `rt_run_thread`, o laço que liga o motor ao
   resto do sistema.
4. [userland/a64/jit_core.c](../../../userland/a64/jit_core.c) e [jit_tr.c](../../../userland/a64/jit_tr.c), depois
   de entender o interpretador.

## Estado em poucas linhas

- **Interpretador**: cobre os 34 recursos de `A64_FEATURES`. O placar contra o QEMU (2026-11-08, semente 20261115,
  2000 casos por grupo, QEMU 11.1 `-cpu max` no Windows) teve 0 divergências em 153 668 execuções de uma instrução,
  mais 2 casos na coluna "FMA?" (erro de arredondamento do QEMU para Windows, que não bate no Linux). Detalhes em
  [testes-e-oraculo.md](testes-e-oraculo.md).
- **JIT**: toda instrução executa, nativa ou pelo interpretador. No placar acima, 0 casos com JIT diferente do
  interpretador. Rodadas no Linux em 15 e 16 nov. também deram 0.
- **Processo**: `userland/tests-a64rt` passou 21/21 nos dois motores no QEMU do mOS (WHPX, 8 nov.). Na VM a partir do
  Linux (KVM, 15 nov.), `tests-a64rt` e `abi.mm` deram 0 falhas nos dois motores. O Codex CLI arm64 0.167.0 imprimiu
  a versão no `machotest` do Linux (15 nov.).
- **Falta**: um app GUI arm64 de verdade (Electron, SwiftUI) de ponta a ponta na VM. A coluna "VM arm64" de
  [docs/tradutor-arm64-runtime-falta.md](../../tradutor-arm64-runtime-falta.md) está toda pendente.

## O que rodei para escrever este manual

Em 2026-12-13, num Mac (macOS 27.2, Apple M5 Max, `Apple clang 21.0.0`), em
`/private/tmp/claude-501/s/964979236529/scratchpad/tradutor/`:

- `tools/a64xmon_host.c` compilado com `clang -arch x86_64 -O2 -pthread -mcx16 -DA64_HAVE_JIT` junto com todos os
  `userland/a64/*.c`, rodando no Rosetta 2. Resultado: `a64xmon: ok` (código 0), com a linha informativa
  `dmb st: 139 resultados relaxados em 8000`. Não achei registro anterior desse teste num host macOS; os outros são de
  hosts Linux x86_64.
- `tools/a64litmus_host.c` (mesmas condições), 200000 iterações × 5 rodadas: 0 resultados proibidos no JIT e no
  interpretador; o controle sem barreira mostrou 41253 (JIT) e 20587 (interpretador) reordenações em 1000000. Código 0.
  Detalhes e ressalva sobre o Rosetta em [atomicos-e-monitor-exclusivo.md](atomicos-e-monitor-exclusivo.md#o-que-rodei).
- `tools/a64page_test.c` com `clang -std=c11 -Wall -Wextra -Werror -O2`. Resultado: 32 verificações `ok` e 1 `FALHA`
  (código 1). A falha é do próprio teste: ele procura o texto `{"hw.pagesize", 8, 4096, 0}` em
  `userland/libsystem/darwin.c`, mas a tabela de sysctl do x86 foi para
  [userland/libsystem/sysctl.c](../../../userland/libsystem/sysctl.c) (linha 291, valor 4096). O comportamento que o
  teste quer proteger está certo; a verificação textual ficou velha.
- `tools/arm64-imagem-teste.sh`, numa cópia com `ROOT` e o diretório temporário trocados (zig 0.17.1, GNU bash 5.3):
  14 verificações `ok`, código 0.
- Uma sondagem do interpretador com 31 palavras (`udf_probe.c`, conferidas com `llvm-mc` do LLVM 23.1.6): todas as dos
  recursos não anunciados (CMPBR, CSSC, HBC, LSE128, MOPS, MTE, LRCPC3, LS64, WFxT, RNDR, XS, SM4, FAMINMAX, LUT,
  SVE, MRS de registrador de ID) dão UDF; os controles anunciados executam. Tabela em
  [cobertura-da-isa.md](cobertura-da-isa.md#sondagem-que-rodei).

Não rodei o build, o QEMU, os scripts PowerShell (`a64placar.ps1`, `check-abi-arm64.ps1`...) nem os harnesses que só
compilam no Linux (`a64host.c`, `a64hostcheck.c`, que usam `uc_mcontext.gregs`). Nada fora de `docs/manual/tradutor/`
foi alterado.

## Divergências encontradas

Entre os docs antigos (e comentários) e o código, em 2026-12-13. O código vence em todas.

| # | Onde está escrito | O que diz | O que o código faz |
|---|---|---|---|
| 1 | Pedido deste manual; [tradutor-arm64.md](../../tradutor-arm64.md), "Arquitetura" | O `a64rt` mapeia o binário e o libSystem arm64 | Quem mapeia o executável, as dylibs e o libSystem arm64 é o kernel (`macho_load_locked` em [kernel/compat/macho.c](../../../kernel/compat/macho.c)). O `map_a64rt` só entra no fim e o runtime recebe tudo pronto no `a64rt_boot_t` |
| 2 | [tradutor-arm64.md](../../tradutor-arm64.md) "Limites"; [tradutor-arm64-runtime-falta.md](../../tradutor-arm64-runtime-falta.md) §7; comentário de [a64rt_abi.h](../../../userland/a64rt/a64rt_abi.h) | `svc #0x80` cru só trata exit/read/write/getpid/kill/thread_selfid/TSD; o resto é SIGSYS | `darwin_svc` em [rt.c](../../../userland/a64rt/rt.c) também trata fork (2), vfork (66), execve (59), posix_spawn (244, com file actions do XNU), socket/socketpair/bind/listen/accept/connect/shutdown/getsockname/getpeername/setsockopt/getsockopt/recvmsg/sendmsg/recvfrom/sendto. E qualquer imediato diferente de `0x4d4f` cai em `darwin_svc`, não só `#0x80` |
| 3 | [tradutor-arm64.md](../../tradutor-arm64.md), JIT, "Invalidação" | A página vira volátil depois de 4 invalidações | `VOLATILE_AFTER 2` em [jit_core.c](../../../userland/a64/jit_core.c) (o runtime-falta já diz 2) |
| 4 | [tradutor-arm64.md](../../tradutor-arm64.md), linha JIT do "Estado"; [jit-pendencias.md](../../jit-pendencias.md) §3 | Exclusivos e pares (LDXP/STXP) são nativos no JIT | `tr_excl` e `tr_xpair` em [jit_atom.h](../../../userland/a64/jit_atom.h) devolvem 0 para LDXR/STXR/LDXP/STXP: vão ao interpretador (monitor por época). CAS, CASP e o LSE é que são nativos. A seção "Exclusivos e LSE" do mesmo doc já diz isso |
| 5 | [tradutor-arm64.md](../../tradutor-arm64.md), JIT, "Bloco" | Duas passadas de emissão | `jit_translate` faz uma passada de descoberta, até 4 de ponto fixo do mapa de registradores (traço sem memória) e a definitiva. E o traço inclui a folha reta de um `BL` (até 16 instruções, sem X30, terminando em `RET`) |
| 6 | Nenhum doc | — | Existe um cache de blocos compartilhado entre processos ([jit_share.c](../../../userland/a64/jit_share.c), 64 KiB em `0x400044000000`, mapeado pelo kernel em todo processo, `jitshare_map` em [process.c](../../../kernel/proc/process.c)). Ver o item 7 |
| 7 | — (achado de leitura, **não executado**) | — | `install_shared` em `jit_core.c` copia os bytes x86 de outro processo sem relocar. O código gerado usa `jmp`/`jcc` rel32 para os stubs e `call [rip+...]` para os helpers ([jit_x86.h](../../../userland/a64/jit_x86.h), linhas 148 a 158), e o bloco instalado fica com `nfp = 0` (sem pontos de falha). Pela leitura, um bloco copiado para um endereço diferente do original salta para o lugar errado, e uma falta dentro dele não reconstrói os registradores sujos. A tabela é gravável por qualquer processo de usuário e o único controle é o hash dos bytes guest. Nenhum harness exercita esse caminho: `a64_host_ro_file` é fraco e devolve 0 fora do mOS |
| 8 | [tradutor-arm64-runtime-falta.md](../../tradutor-arm64-runtime-falta.md) §5 | Falta um teste com fork de verdade em `tests-a64rt` | `teste_fork` em [userland/tests-a64rt/main.cpp](../../../userland/tests-a64rt/main.cpp) chama `fork()` três vezes (inclusive depois do código aquecido). Não achei registro de rodada com ele |
| 9 | [tradutor-arm64.md](../../tradutor-arm64.md) LIBSYS; [runtime-arm64-plano.md](../../runtime-arm64-plano.md) tabela | `swiftui_*.c`, `string_fdn.c`, `foundation_swift_data.c`, `combine_link.c`, `combine_meta.*` ficam fora do libSystem arm64 | `X86_SWIFTCC` em [build-libsystem-arm64.sh](../../../tools/build-libsystem-arm64.sh) tem só `combine_link.c combine_meta.c combine_meta.S`. `string_fdn.c` e `foundation_swift_data.c` não existem mais em `userland/libsystem`; dos `swiftui_*` sobrou `swiftui_geom.c`, que entra no arm64 (`PORTAVEIS`) |
| 10 | [pagesize-arm64.md](../../pagesize-arm64.md); [darwin_arm64.c](../../../userland/libsystem/darwin_arm64.c) (comentário) | `hw.pagesize` do x86 está no `darwin.c`; "darwin.c consulta esta tabela" | A tabela de sysctl está em [sysctl.c](../../../userland/libsystem/sysctl.c) (linha 291 para `hw.pagesize`; linhas 818 e 828 chamam `cx_sysctl_arm64`). O `tools/a64page_test.c` falha por isso (ver acima) |
| 11 | [runtime-arm64-plano.md](../../runtime-arm64-plano.md), "Achados no carregador" | `pick_slice` fica com a última fatia arm64/arm64e; deveria preferir arm64 | Continua assim: o laço de `pick_slice` sobrescreve `found` a cada fatia com `cpu == LS_CPU`, e arm64e tem o mesmo `cputype`. Pendência ainda aberta |
| 12 | [tradutor-arm64.md](../../tradutor-arm64.md), JIT, "Bloco" | O bloco nunca cruza página de 4 KiB | O traço nunca cruza (`on_page` em `trace_gather`), mas `get_block` registra o bloco em duas páginas quando `end - 1` cai na seguinte. Isso só acontece com `pc` desalinhado, que vira um bloco de uma instrução |
| 13 | [tradutor-arm64-runtime-falta.md](../../tradutor-arm64-runtime-falta.md) §2 | "o JIT já passou a marcar páginas voláteis depois de 2 invalidações" | Confere (`VOLATILE_AFTER 2`). Listado só para fechar o item 3 |
| 14 | [a64rt_abi.h](../../../userland/a64rt/a64rt_abi.h), sysctl | — | `hw.optional.arm.caps` vale 0. No macOS real é um bitmap de recursos; um app que leia só essa chave vê "nenhum recurso". Não é divergência de doc, mas nenhum doc menciona |
| 15 | [tradutor-arm64.md](../../tradutor-arm64.md) (99/99, 8040 funções); [libsys-pendencias.md](../../libsys-pendencias.md) (101/101) | Placar do `check-abi-arm64.ps1` | Os dois registros discordam entre si, e o `userland/libsystem` tem hoje 475 arquivos `.c` (o script compara todos). Nenhum dos dois números descreve a árvore atual; não rodei o script (PowerShell). O mesmo par de docs dá `tests-a64libsys` 36/36 e 37/37 |
| 16 | [runtime-arm64-plano.md](../../runtime-arm64-plano.md), tabela | `arm64-imagem-teste.sh`: 11 verificações ok | O script faz 14 hoje, e passou nas 14 quando o rodei |
| 17 | [tradutor-arm64.md](../../tradutor-arm64.md) LIBSYS ("o script confere no fim") | O build do libSystem arm64 confere que só há `R_AARCH64_RELATIVE` e nenhum indefinido | A conferência em [build-libsystem-arm64.sh](../../../tools/build-libsystem-arm64.sh) só roda se `llvm-readobj` e `llvm-nm` estão no PATH; sem eles é pulada sem aviso |
| 18 | Nenhum doc | — | No [build.sh](../../../tools/build.sh) o `verificar-imagem-arm64.py` roda depois do `mkimg` (linha 924): se falhar, o build sai 1, mas o `mOS.img` já foi escrito. A syscall `0x4D01` (`ICACHE_INVAL`) não tem chamador no repositório: o `sys_icache_invalidate` do libSystem arm64 usa DC CVAU + IC IVAU. O JIT acompanha páginas de 4 KiB (`JIT_PAGE`), não a página guest de 16 KiB |
