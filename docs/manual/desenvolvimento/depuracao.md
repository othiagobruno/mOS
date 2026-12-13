# Depuração

A ferramenta principal é o log do kernel. Na VM ele sai pela porta serial, no PC sem serial vai para um arquivo da ESP. Esta página explica onde ler esse log, como traduzir um pânico em nome de função e como ligar os rastreios por processo: syscalls, mensagens Mach, tracepoints e despejo de threads. Não há receita de GDB ou LLDB no repositório; a última seção diz o que dá para tentar.

## O log do kernel

- **Saída:** `kprintf` ([kernel/lib/printf.c](../../../kernel/lib/printf.c)) escreve cada caractere em três lugares:
  - na serial COM1 (porta `0x3F8`, 115200 baud, [kernel/dev/serial.c](../../../kernel/dev/serial.c)), com `\r` antes de cada `\n`;
  - no `klog_buf`, um buffer de 32 KiB na memória (`KLOG_SIZE 32768`); quando enche, a metade mais antiga é descartada;
  - no `bootlog_putc`, a cópia para o log de boot no disco (seção [Log de boot no disco](#log-de-boot-no-disco)).
- **Dentro do mOS:** o comando `dmesg` do Terminal do sistema ([kernel/apps/terminal.c](../../../kernel/apps/terminal.c)) mostra as 40 últimas linhas do `klog_buf`.
- **No disco, com a persistência ligada:** [kernel/fs/persist.c](../../../kernel/fs/persist.c) regrava `/Sistema/Biblioteca/Logs/kernel.log` a cada 5 s, quando o log mudou. Serve para hardware real sem porta serial.

Onde fica o arquivo da serial em cada host:

| Host | Arquivo |
|---|---|
| macOS (`tools/qemu-mac.sh`) | `<imagem sem .img>.serial.log`; com a imagem padrão, `build/mOS.serial.log` |
| Windows (`run.ps1`) | `build/serial.log` com janela; `build/serial-test.log` com `-Headless`. O parâmetro `-Serial` troca o caminho |
| Linux | o arquivo passado em `-serial file:...` ([rodar-no-qemu.md](rodar-no-qemu.md)) |

Para acompanhar ao vivo no Mac: `tail -f build/mOS.serial.log`. As linhas que marcam o boot (`Boot concluído em`, `Desktop pronto em`) estão em [primeiros-passos.md](primeiros-passos.md).

### A saída dos programas na serial

Por padrão, o `stderr` dos programas de usuário não vai para a serial. Há quatro chaves, todas arquivos vazios ou com `1` em `/Sistema/Biblioteca/`. O código só confere se o arquivo existe:

| Arquivo | Efeito | Onde é lido |
|---|---|---|
| `stderr-serial` | a saída dos programas também vai para o log serial | [kernel/proc/process.c](../../../kernel/proc/process.c) |
| `despejar-threads` | a cada 30 s, para cada thread de usuário: estado, `rip`/`rsp` salvos e os endereços de código na pilha. Serve para achar onde um app parou sem falhar. Também manda para a serial as primeiras entregas de sinal (até 400 linhas) | `kernel/proc/process.c` (`dump_threads_maybe`, `sig_diag`) |
| `dyld-registrar` | o carregador liga os símbolos que faltam a uma função que avisa uma vez por nome e devolve 0 | [kernel/compat/macho.c](../../../kernel/compat/macho.c), [userland/libsystem/darwin.c](../../../userland/libsystem/darwin.c) |
| `ca-log` | linhas `[ca] ...` no `stderr` com o caminho de cada quadro do Core Animation | [userland/libsystem/quartzcore.c](../../../userland/libsystem/quartzcore.c) |

O `tools/stage-image.sh --diagnostico` grava as três primeiras de uma vez; `--ca-log` grava a última. Vários `tools/build-*test*.ps1` gravam o `stderr-serial` na ESP de teste.

### Ligar as chaves numa imagem sem mexer em `build/`

O `mkimg` só aceita no `--test-overlay` as áreas `/mOS/Users/` e `/mOS/Sistema/Biblioteca/Preferencias/` ([tools/mkimg.c](../../../tools/mkimg.c), `TEST_ALLOW`). As chaves de diagnóstico ficam em `/mOS/Sistema/Biblioteca/`, fora dessas áreas, então precisam ir na árvore da ESP. Para não tocar em `build/esp`, copie a ESP. A receita abaixo não foi executada; o cálculo do tamanho é o mesmo de [rodar-no-qemu.md](rodar-no-qemu.md#imagem-de-teste-sem-o-assistente):

```sh
T=/tmp/mos-diag
rm -rf "$T" && mkdir -p "$T" && cp -a build/esp "$T/esp"
printf '1\n' > "$T/esp/mOS/Sistema/Biblioteca/stderr-serial"
printf 'Finder\n' > "$T/esp/mOS/Sistema/Biblioteca/diag-xtrace"      # opcional: xtrace só do processo "Finder"
MIB=$(( ( $(du -smc "$T/esp" root-live | tail -1 | cut -f1) * 5 / 4 + 15 ) / 16 * 16 ))
[ "$MIB" -lt 128 ] && MIB=128
build/mkimg "$T/mOS.img" "$T/esp" "$MIB" --live-overlay root-live --key tools/chave-atualizacao.semente
tools/qemu-mac.sh --img "$T/mOS.img"          # log em /tmp/mos-diag/mOS.serial.log
```

Nenhuma das quatro chaves nem `diag-xtrace`/`diag-tracepoints` está na lista de recusa do `mkimg` (`DENY_PREFIX` e `deny_reason`). Já `/mOS/Sistema/Biblioteca/Logs` e qualquer `*.log` são recusados: o build falha com `staging CONTAMINADO`.

## Pânico do kernel

Uma exceção no kernel cai em `exc_panic` ([kernel/arch/cpu.c](../../../kernel/arch/cpu.c)), que imprime na serial:

```
*** EXCEÇÃO: <nome> (vetor N, erro 0x..) em RIP=0x.. CR2=0x.. [núcleo N]
*** kernel em 0x<base> (RIP-base = 0x<deslocamento>) rax=.. rbx=.. rcx=.. rdx=.. rsi=.. rdi=..
*** XSAVE em rsp: ...                     (só em #GP com rsp alinhado a 64, o caso do XRSTOR)
***   [rsp+N] base+0x..                   (até 16 endereços do kernel achados na pilha)
```

A segunda linha e as seguintes não saem quando a falha foi na página de guarda da pilha do kernel. Depois disso vêm a tela de pânico (`panic_screen`) e a gravação do log de boot no disco (`bootlog_panic`). Então a CPU para com `cli; hlt`.

### Traduzir `RIP-base` em função

O `BOOTX64.EFI` é um PE com ImageBase 0, então `RIP-base` e cada `base+0x..` são RVAs. O `build.sh` deixa o `build/BOOTX64.pdb` ao lado do `.EFI`; o `build.ps1` apaga esse arquivo.

- **macOS ou Linux, com o LLVM completo.** Verificado no Mac em 2026-12-13, com `brew install llvm`:

  ```sh
  /opt/homebrew/opt/llvm/bin/llvm-symbolizer --obj=build/BOOTX64.EFI 0x1a8510
  ```

  A resposta foi `kprintf`, sem arquivo nem linha (`??:0:0`): o kernel é compilado sem informação de linha. O `xcrun` do Xcode não tem `llvm-symbolizer`. Também dá para listar os símbolos públicos com `/opt/homebrew/opt/llvm/bin/llvm-pdbutil dump --publics build/BOOTX64.pdb`; os endereços saem como `seção:deslocamento`, e a `.text` começa no RVA `0x1000`.
- **Windows, com função e linha.** [tools/kernel-map.ps1](../../../tools/kernel-map.ps1) recompila só o kernel com `-g` no lugar de `-g0` (mesmas flags do `build.ps1`) e traduz pelo `dbghelp.dll`:

  ```powershell
  .\build.ps1 -OutDir build-exec ; .\tools\kernel-map.ps1 -OutDir build-exec     # kernel com PDB no esp
  .\tools\kernel-map.ps1 -OutDir build-exec -Addr 0x1234,0x5678                   # os RIP-base do log
  ```

  O primeiro passo copia o novo `BOOTX64.EFI` para `build-exec\esp\EFI\BOOT\`. A imagem só muda quando o stage ou o `mkimg` roda de novo.

### Triple fault sem nada na serial

Com `-no-reboot` (o `qemu-mac.sh` e o `run.ps1` passam), um triple fault fecha o QEMU sem deixar linha na serial. No Windows, `MOS_QEMU_LOG=<arquivo>` faz o [run.ps1](../../../run.ps1) acrescentar `-d cpu_reset,guest_errors -D <arquivo>`, e o QEMU grava os registradores de cada reset. No Mac, o mesmo vale pelo `MOS_QEMU_EXTRA` (não testado):

```sh
MOS_QEMU_EXTRA="-d cpu_reset,guest_errors -D /tmp/mos-qemu.log" tools/qemu-mac.sh
```

## Falha de um processo de usuário

`proc_fault` ([kernel/proc/process.c](../../../kernel/proc/process.c)) primeiro dá ao processo a chance de tratar a falha: exceção Mach (`machipc_raise`) e depois sinal (`SIGSEGV`, `SIGBUS`, `SIGFPE`, `SIGILL`, `SIGTRAP`). Quando nada trata, o processo é encerrado e a serial recebe:

```
proc: <nome> (pid N): <falha> em 0x<rip>, endereço 0x<cr2> (erro ..) — processo encerrado     (page fault)
proc: <nome> (pid N): <falha> (vetor V) em 0x<rip> — processo encerrado                        (outras)
proc:   thread N, rsp 0x.., rax 0x.., rbx 0x.., rdi 0x.., rsi 0x..
proc:   pte de 0x<cr2>: 0x..                (só em page fault)
proc:   pilha: ...
proc:   texto [rsp+N] <endereço>: "..."      (strings achadas na pilha)
proc:   chamadas: ...
```

Um processo que termina por `EXC_CRASH` deixa `proc: <nome> (pid N) encerrado depois do EXC_CRASH (código C)`.

O `rip` é um endereço virtual do processo. Para chegar à função, subtraia a base de carga da imagem e some o `vmaddr` do segmento, que é o endereço que o `llvm-objdump` mostra. Com isso dá para usar `xcrun llvm-objdump -d --start-address=... <imagem>` no Mac (o `llvm-objdump` existe no `xcrun`).

## xtrace: syscalls por processo

[kernel/proc/xtrace.c](../../../kernel/proc/xtrace.c) segue a ideia do xtrace do Darling.

- **Ligar:** criar `/Sistema/Biblioteca/diag-xtrace` (na ESP, `esp/mOS/Sistema/Biblioteca/diag-xtrace`). Cada linha é uma parte do nome do processo; arquivo vazio rastreia todos. Sem o arquivo, nada é rastreado.
- **Saída na serial:**

  ```
  xtrace <processo> <pid>:<tid> <syscall>(0xa, 0xb, 0xc) = <resultado>
  xtrace <processo> <pid>:<tid> <syscall>(0xa, 0xb, 0xc) = (bloqueou)
  ```

  `(bloqueou)` aparece quando a syscall bloqueou e trocou de thread; o resultado chega quando a thread volta.
- **Nomes:** os nomes das syscalls vêm de `kernel/proc/xtrace_nomes.inc`, gerado a partir do enum de `kernel/include/syscall.h` por `python3 tools/gerar-xtrace-nomes.py`. Rode de novo ao acrescentar uma syscall.
- **Lado Mach:** fica no libSystem. [userland/libsystem/mach.c](../../../userland/libsystem/mach.c) imprime no `stderr` `[xtrace-mach pid:tid] envio|recebeu id=<n> <rotina>` para cada `mach_msg`. A tabela de rotinas MIG (`mig_nomes.inc`) sai de `tools/gerar-mig-nomes.py <osfmk>`. Para essas linhas chegarem à serial, ligue também o `stderr-serial`.

## tracepoint: pontos de parada sem depurador

[kernel/proc/tracepoint.c](../../../kernel/proc/tracepoint.c) serve para binários sem símbolos e nasceu no porte do VS Code.

- **Ligar:** criar `/Sistema/Biblioteca/diag-tracepoints`, com uma linha por grupo:

  ```
  <parte do nome do processo>|<nome do arquivo da imagem>|<deslocamento hex>[,<deslocamento hex>...]
  Renderer|Electron Framework|0x1ced5c8,0x1ced5f5,0x2017084@r14
  ```

  - `@<registrador>` depois de um deslocamento despeja também 128 bytes a partir do endereço nesse registrador;
  - `@pilha` imprime até 24 endereços de retorno, seguindo a cadeia de `rbp`;
  - `*N` faz o ponto disparar N vezes; sem isso, cada ponto dispara uma vez.

  O limite é 256 pontos (`TP_MAX`).
- **Como funciona:** quando o carregador Mach-O monta um processo cujo nome contém o primeiro campo, cada imagem com o nome do segundo campo recebe um `int3` em `base + (deslocamento - vmin)`. O deslocamento é o endereço que o `llvm-objdump` mostra na imagem. No ring 3, o `int3` vira `#GP`, porque a porta 3 da IDT tem DPL 0. `proc_fault` consulta `tp_hit`: se o `rip` é um ponto armado, os registradores vão para a serial, o byte original volta e a instrução roda normalmente.
- **Gravar na imagem de teste do Linux:** `tools/stage-image.sh --tracepoints "linha1;linha2"`. O `;` separa as linhas, e sem a opção o arquivo é apagado.
- **Achar os deslocamentos:** use [tools/riprefs.c](../../../tools/riprefs.c), com a sintaxe `riprefs <arquivo> <texto_ini> <texto_fim> <alvo1> [alvo2...]`. Ele procura instruções com operando relativo ao `rip` cujo alvo é um dos endereços dados, e com o prefixo `p:` acha também ponteiros de 8 bytes.
  - O uso típico, descrito no próprio arquivo: ache o deslocamento de uma string conhecida com `grep -boa "<texto>" <arquivo>`. O `riprefs` mostra quem carrega essa string. O `push rbp; mov rbp,rsp` anterior é o início da função, que vira tracepoint.
  - No Windows ele é compilado com `zig cc -target x86_64-windows-gnu -O2 tools\riprefs.c -o build\riprefs.exe`.
  - O `tools\vscode-teste.ps1 -Tracepoints` grava os pontos na imagem do porte do VS Code.

## Log de boot no disco

Num PC instalado por [tools/instalar-dual-boot.py](../../../tools/instalar-dual-boot.py) ([gravar-e-instalar-no-pc.md](gravar-e-instalar-no-pc.md)), o mOS grava o texto do console em `\EFI\mOS\boot.log` da ESP ([kernel/fs/bootlog.c](../../../kernel/fs/bootlog.c)). É o caminho para ver um boot que travou numa máquina sem porta serial.

- **Formato:**
  - o instalador deixa o arquivo já alocado com 4 MiB, em 2 slots de 2 MiB;
  - o boot N usa o slot `N mod 2`. A primeira linha é `mOS boot <N> <versão>`, depois vem o texto do console e um zero no fim. N é o maior N dos dois slots mais 1;
  - quando o slot enche, a gravação para com `...[cortado]`, sem dar a volta.
- **Escrita:**
  - só o conteúdo dos clusters que o arquivo já tem é reescrito, direto no driver de disco e em setores inteiros. FAT, diretório, tamanho e data não mudam;
  - `bootlog_tick` grava cerca de uma vez por segundo, e `bootlog_panic` grava o resto depois da tela de pânico;
  - sem `boot.log` alocado, nada é gravado: não é um PC instalado pelo instalador.
- **Ler no Linux da mesma máquina:**

  ```sh
  tools/ler-boot-log.py                          # /boot/efi/EFI/mOS/boot.log; pode precisar de sudo
  tools/ler-boot-log.py --todos caminho/boot.log # também o boot anterior
  ```

- **Teste:** `sh tools/bootlog_test.sh` imprimiu em 2026-12-13, no Mac, `bootlog: 3 boots, slots alternados, corte em 2 MiB, nada fora do boot.log: ok`. O script também tenta o `mcopy`; sem o mtools, o `which mcopy` final sai com código 1 mesmo com o teste ok.

## GDB e LLDB

O repositório não tem receita de depurador ligado ao QEMU, e nada aqui foi testado. O QEMU tem servidor gdb embutido (`-s` abre a porta 1234; `-S` deixa a CPU parada até o depurador continuar). No Mac dá para passar pelo `MOS_QEMU_EXTRA`:

```sh
MOS_QEMU_EXTRA="-s -S" tools/qemu-mac.sh
lldb                                            # em outro terminal
(lldb) gdb-remote localhost:1234
```

O macOS traz o `/usr/bin/lldb`; o `gdb` não vem instalado. Para ver símbolos, falta o depurador carregar o PDB na base certa. A base aparece na linha `*** kernel em 0x...` de um pânico, ou dá para calcular pelo mapa de memória do UEFI. Na prática, o mOS se depura pelo log: `kprintf`, xtrace, tracepoints, `despejar-threads` e a tradução de `RIP-base`.

## Ver também

- [testes.md](testes.md): autoteste na VM, testes de unidade do kernel e `machotest`, que roda um Mach-O no host e dá o primeiro diagnóstico de uma camada de compatibilidade antes de subir a VM.
- [rodar-no-qemu.md](rodar-no-qemu.md#controlar-a-vm-por-qmp-macos-e-linux): QMP, `screendump` e entrada simulada.
