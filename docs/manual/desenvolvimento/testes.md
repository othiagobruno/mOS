# Testes

O mOS tem três níveis de teste e duas ferramentas de medição de compatibilidade. Nenhum nível substitui o outro (CLAUDE.md):

| Nível | Onde roda | Como dispara | Onde está o resultado |
|---|---|---|---|
| [Testes de host](#testes-de-host) | no seu computador, sem subir o kernel | `tools/build.sh` (uma parte), ou cada um à mão | saída do terminal |
| [Autoteste na VM](#autoteste-na-vm) | dentro do mOS, no boot | arquivo `/Sistema/Programas/.autoteste` na ESP | log serial |
| [Testes de unidade do kernel](#testes-de-unidade-do-kernel) | dentro do kernel, no boot, antes do SMP | kernel compilado com `-DMOS_UNIT_TESTS` | log serial (`unit: ...`) |
| [machocheck e machotest](#machocheck-e-machotest) | no host | à mão | relatório, saída |

Ao relatar um resultado, diga onde rodou (host, QEMU/TCG, WHPX, KVM, hardware), com que placar e o que ficou de fora. Não diga que um teste "passa" sem tê-lo rodado (CLAUDE.md, "Afirme só o que foi medido").

## Testes de host

São programas C em `tools/*_host.c` e `tools/*test*.c`, e scripts `tools/*_test.sh`, `*_hosttest.sh`, `*-teste.sh`, `test-*.sh` e `*.py`. Eles compilam o fonte real do kernel ou do libSystem para o host. Em geral usam `-DMOS_HOST_TEST`; alguns usam `-DMOS_LIBSYS_SYSCALL` com um kernel falso. O catálogo inteiro (383 arquivos em 2026-12-13, agrupados por área e com o comando de cada grupo) está em [catalogo-de-testes-de-host.md](catalogo-de-testes-de-host.md).

Desses 383 arquivos:

- 199 são chamados ou citados por algum script; 70 deles pelo [tools/build.sh](../../../tools/build.sh);
- 184 não aparecem em script nenhum. Para esses, o comando fica no comentário do topo do arquivo, quando existe.

### Os testes do build.sh

O `build.sh` roda os testes de host **antes** do kernel. Como ele tem `set -euo pipefail`, um teste que falha para o build. Eles aparecem em três lugares:

1. no começo do script, sem `==>`: 35 testes em `gcc`. Os binários ficam em `/tmp/<nome>`;
2. espalhados pelas etapas: `unw_hosttest`, os de libdispatch, blocos, ObjC e Unicode, o runtime Swift do Grok, overlay Darwin, `dispatch_block`/`swift_task`, Foundation sobre a ICU e compositor;
3. dentro da etapa `==> libSystem.mos`, pelo helper `ht`: libm, libc BSD, multibyte, wctype, rand48, libc de apps, quatro corpora de libc, funopen, readline/CUPS, serviços, Accelerate, libffi, NaturalLanguage, libresolv, libarchive, bzip2, GLU, expat e gethostby.

Placares de um `tools/build-mac.sh` em 2026-12-13 (Mac Apple silicon, log do build):

- **Núcleo e drivers:**
  - `cred_host`, `resto_host`, `vmpolicy_host`, `futexq_host` e `vmcomp_host`: ok;
  - `wmlevel: todos os testes passaram`; `agentes_host` 39/39;
  - `r8169_host` 68/68; `rtw88`, `rtw88-chip`, `avrcp` e `sae`: ok.
- **GPU AMD:** `amdgpu-host` 753/753, `amdgpu-pm4-host` 33/33, `amdws` 18/18, `amdisa` 19/19, `amdgpu-atom-host` 27/27, `amdgpu-vbios-host` 14/14, `amdgpu-dml1-host` 34/34, `amdgpu-dcnbw-host` 67/67, `amdgpu-dcn-host` 21/21 e `amdgpu-hw-host` 429/429.
- **Serviços Darwin:** `procinfo` 50/50, `kqueue` 33/33, `launchdata` 14/14, `sandbox` 11/11, `machports` 15/15 e `osactivity` 10/10.
- **Rede, AX e gráficos:** `http_url_longa` 12/12, `axremote` 15/15, `cgpid` 19/19 (o log imprime só `12/12 ok`, `15/15 ok` e `19/19 ok`) e `gl_host` 203/203.
- **Runtimes:** `dispatch_hosttest` 47 de 47, `blocks_hosttest` 3 de 3, `objcrt_hosttest` 12 de 12, `swiftrt_hosttest` 15 de 15; `swift-rt-grok`, `xdarwin overlay` e `runtime bloco/task`: ok.
- **libc e bibliotecas do libSystem:** `libc-corpus4` 34/34, `readline-cups` 25/25, `services-corpus` 18/18, `libarchive-mos` 12/12, `bzip2_enc` 31/31 e `glu_mos` 8/8.
- **Accelerate e outros:** `accelerate_vimage` 16/16, `accelerate-corpus` 16/16, `accelerate_corpus2` 24/24, `ffi-mos` 17/17, `naturallanguage` 7/7 e `resolv-ns` 10/10.
- **Foundation:** `fdn_astr` 19/19 e `fdn_dec` 50/50. O resto do `fdn-i18n` foi pulado: `sem ICU no host`.

### O que o build.sh pula no macOS

| Teste | Motivo impresso |
|---|---|
| `sysctl_host` | `pulado (host arm64, o teste lê o cpuid do x86)` |
| `sysv_ipc_host`, `oslock_host` | `pulados (usam o futex(2) do Linux)` |
| `unw_hosttest` | `pulado (host arm64; o desenrolador testado é o do x86_64)` |
| `compression no ELF` | `pulado (host Darwin arm64; os objetos são ELF x86_64)` |
| `compositor_bench_host` | `pulado (host arm64; o gfx.c usa SSE)` |
| `libm_hosttest.sh`, `libc_bsd_hosttest.sh`, `multibyte_hosttest.sh`, `wctype_hosttest.sh`, `rand48_hosttest.sh`, `libc_apps_hosttest.sh`, `libc_corpus_hosttest.sh`, `libc_corpus2_hosttest.sh`, `funopen_hosttest.sh`, `libc_corpus3_hosttest.sh`, `expat_hosttest.sh`, `gethostby_hosttest.sh` | `pulado no macOS (o script ainda só tem o caminho do Linux x86_64)`: o `ht` pula todo script que não tem a palavra `Darwin` no texto |
| `fdn-i18n-teste.sh` (parte ICU) | `sem ICU no host, testes pulados` |

Os testes "pulados" seguem a mesma regra num Linux arm64. O `ffi_mos_test.sh` (só roda em macOS arm64) e o `naturallanguage_host_test.sh` (só roda em macOS) fazem o contrário: no Linux, avisam e saem 0. O `build.sh` não imprime um resumo dos pulados no fim. Eles ficam no meio da saída.

### Rodar um teste de host sozinho

- **Teste do build.sh:** copie a linha `gcc ...` dele de [tools/build.sh](../../../tools/build.sh) e rode da raiz do repositório. Exemplo, copiado do script:

  ```bash
  gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/r8169_host.c kernel/dev/r8169.c \
      -o /tmp/r8169_host
  /tmp/r8169_host
  ```

- **Script:** o `build.sh` chama com `ZIG=<zig> bash <script> <pasta de saída>`. À mão:

  ```bash
  ZIG=$MOS_ZIG bash tools/libc_corpus4_hosttest.sh /tmp/libc-corpus4
  ```

  No Mac, `MOS_ZIG` é `build/zig-mac/zig` depois do primeiro `build-mac.sh`.
- **Arquivo sem script:** use o comando do comentário do topo. Exemplo, de [tools/tcctest.c](../../../tools/tcctest.c):

  ```bash
  gcc -std=c11 -Wall -Wextra -O1 tools/tcctest.c -o /tmp/tcctest && /tmp/tcctest
  ```

- **Sanitizadores:** vários scripts aceitam `XCFLAGS="-fsanitize=address,undefined"`, por exemplo [tools/web_host.sh](../../../tools/web_host.sh) e [tools/jsc_host.sh](../../../tools/jsc_host.sh). O [tools/bootlog_test.sh](../../../tools/bootlog_test.sh) já compila com ASan e UBSan.

Os comentários de alguns scripts pesados ([tools/h264_test.sh](../../../tools/h264_test.sh), [tools/dltest.sh](../../../tools/dltest.sh) e outros) pedem para rodar com prioridade baixa (`nice -n 10`), um de cada vez.

### Harnesses `tools/test-*.sh`

São 22 scripts. A maioria leva um binário da Apple (Mach-O compilado do fonte de teste) até o `build/machotest`, com o `build/libSystem.mos` e uma raiz de VFS própria. Eles precisam do [machotest](#machotest) e, por isso, de Linux x86_64.

| Grupo | Scripts | Pré-requisito |
|---|---|---|
| Mach e POSIX | [test-machsem.sh](../../../tools/test-machsem.sh), [test-machtraps.sh](../../../tools/test-machtraps.sh), [test-posixipc.sh](../../../tools/test-posixipc.sh) | `build/machotest`, `build/libSystem.mos`. Placares `machsem: N/N ok` etc. O mesmo binário roda no Darling para comparar |
| Catalyst e Swift | [test-catalyst.sh](../../../tools/test-catalyst.sh), [test-swiftui.sh](../../../tools/test-swiftui.sh), [test-uikit-swift.sh](../../../tools/test-uikit-swift.sh), [test-combine-foundation.sh](../../../tools/test-combine-foundation.sh), [test-scanner-swift.sh](../../../tools/test-scanner-swift.sh), [test-photosui.sh](../../../tools/test-photosui.sh), [test-frameworks-swift.sh](../../../tools/test-frameworks-swift.sh) `<Framework>...`, [test-openswiftui-deps.sh](../../../tools/test-openswiftui-deps.sh), [test-openswiftui-path.sh](../../../tools/test-openswiftui-path.sh) | as dylibs de `build/swift/objc/dylib` (runtime Swift real) e o toolchain Swift |
| Apps e ferramentas | [test-electron-janela.sh](../../../tools/test-electron-janela.sh) `<libSystem.mos> <machotest> <App.app> [segundos]`, [test-electron-m3.sh](../../../tools/test-electron-m3.sh) `<libSystem.mos> <machotest>`, [test-git-image.sh](../../../tools/test-git-image.sh) `<libSystem.mos> <machotest> <bottles>`, [test-security-cli.sh](../../../tools/test-security-cli.sh) `<libSystem.mos> <machotest>` | os argumentos indicados |
| Frameworks sem machotest | [test-coreimage-filtros.sh](../../../tools/test-coreimage-filtros.sh), [test-coreimage-disco.sh](../../../tools/test-coreimage-disco.sh), [test-qrgen.sh](../../../tools/test-qrgen.sh), [test-qrread.sh](../../../tools/test-qrread.sh), [test-vz.sh](../../../tools/test-vz.sh) | `test-qrgen.sh` precisa de um Python com o pacote `qrcode` (`QR_PY`); `test-coreimage-disco.sh` precisa de zig e de `build/libSystem.mos` |
| Imagem | [test-mkimg-ls.sh](../../../tools/test-mkimg-ls.sh) | `mkimg` em streaming e o Launch Services; usa o `time` do GNU |

Registros em [docs/testes-linux.md](../../testes-linux.md), por exemplo `catalyst` 33/33 e `test-machsem` 41/41.

## Autoteste na VM

Quando existem `/Sistema/Programas/teste` e `/Sistema/Programas/.autoteste` na ESP, o `proc_init` de [kernel/proc/process.c](../../../kernel/proc/process.c) faz o seguinte no boot:

1. roda o `account_selftest`;
2. sobe `/Sistema/Programas/teste` ([userland/teste.c](../../../userland/teste.c)) com o argumento `autoteste`;
3. abre a sessão `sh_test`, que digita comandos no `sh` e imprime `teste-sh: OK` ou `teste-sh: FALHOU (n/13 trechos, código de saída 7)`;
4. roda o `smpteste`, se existir.

Sem o `teste`, mas com `.autoteste` e `unixipc`, roda só o `unixipc`.

O `teste` confere, na ordem:

- `brk`, sinais, `fork`, `execve`/`waitpid` e script `#!`;
- um filho que sai com 42, um que cai com -11, `spin` e `kill`;
- depois chama, se estiverem na imagem: `posixteste`, `dispatchteste`, `sinaisteste`, `machsemteste`, `excportsteste`, `machtrapsteste`, `posixipcteste`, `darwinmiscteste`, `darwincxxteste`, `darwinobjcteste`, `corpusteste`, `unixipc`, `swapteste`, `mmshared`, `orfaoteste`, `parateste` e `limiteteste`.

Cada linha sai no serial como `  ok  <caso>` ou `  FALHOU  <caso>`. O fim é `teste: TODOS OS TESTES OK` ou `teste: N FALHA(S)`. Com `.autoteste`, o desktop também imprime `bench: quadro em tela cheia WxH: ... us com 1 núcleo, ... us com N núcleos (x.yx)` ([kernel/ui/desktop.c](../../../kernel/ui/desktop.c)).

### Como gerar a imagem com o autoteste

- **Windows:** `.\build.ps1 -Tests`. O script grava `.autoteste` com o texto `teste` e compila os Mach-O que o `teste` chama.
- **macOS e Linux:** o `tools/build.sh` **não** cria o `.autoteste` nem esses Mach-O. Os programas ELF (`teste`, `unixipc`, `mmshared`, `smpteste`...) já estão na ESP, porque saem de `userland/*.c`.

Receita para macOS e Linux, montada com as linhas do `build.ps1 -Tests`, sem os `2>&1 | ForEach-Object` do PowerShell. **Não foi executada nesta documentação.** Ela copia a ESP para fora de `build/`:

```bash
T=/tmp/mos-autoteste
rm -rf "$T"; mkdir -p "$T"; cp -a build/esp "$T/esp"
P="$T/esp/mOS/Sistema/Programas"
printf 'teste\r\n' > "$P/.autoteste"        # o build.ps1 grava "teste" (Set-Content, ascii)
Z=$MOS_ZIG
$Z cc -target x86_64-macos -O1 userland/tests-posix/main.c -o "$P/posixteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 userland/tests-dispatch/main.c -o "$P/dispatchteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 userland/tests-signals/main.c -o "$P/sinaisteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 userland/tests-machsem/main.c -o "$P/machsemteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 -Wno-deprecated-declarations userland/tests-machtraps/main.c -o "$P/machtrapsteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 -Wno-deprecated-declarations userland/tests-excports/main.c -o "$P/excportsteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 -Wno-deprecated-declarations userland/tests-posixipc/main.c -o "$P/posixipcteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 userland/tests-darwinmisc/main.c -o "$P/darwinmiscteste" -Wl,-undefined,dynamic_lookup
$Z c++ -target x86_64-macos -O1 -std=c++17 userland/tests-darwincxx/main.cpp -o "$P/darwincxxteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 -x objective-c -Wno-deprecated-declarations -Iuserland/sdk/include userland/tests-darwinobjc/main.m -o "$P/darwinobjcteste" -Wl,-undefined,dynamic_lookup
$Z cc -target x86_64-macos -O1 -x objective-c -Wno-objc-root-class -Iuserland/sdk/include userland/tests-corpus/main.m -o "$P/corpusteste" -Wl,-undefined,dynamic_lookup
build/mkimg "$T/mOS.img" "$T/esp" 512 --key tools/chave-atualizacao.semente
tools/qemu-mac.sh --img "$T/mOS.img" --sem-janela     # no Mac; serial em $T/mOS.serial.log
```

- O `Set-Content -Encoding ascii` do PowerShell termina a linha com CRLF. O kernel só testa se o arquivo existe (`vfs_lookup`), então o conteúdo não importa.
- O tamanho 512 MiB é um valor de exemplo. Para a conta do `build.sh`, veja [rodar-no-qemu.md](rodar-no-qemu.md#imagem-de-teste-sem-o-assistente).
- Outra opção, que o [docs/kernel-auditoria.md](../../kernel-auditoria.md) registrou no Linux, é dar a pasta direto ao QEMU como disco FAT virtual, sem `mkimg`: `-drive file=fat:rw:esp,format=raw,if=ide,index=0`.

O autoteste termina, mas a VM continua de pé. Encerre o QEMU quando a linha `teste: ...` aparecer no serial. O `qemu-mac.sh` usa `-no-reboot`, mas o mOS não desliga sozinho depois do teste.

### Resultados registrados

| Data e fonte | Onde | Resultado |
|---|---|---|
| 2026-11-22, [docs/lacunas-rodada-2026-11-22.md](../../lacunas-rodada-2026-11-22.md) | QEMU 11, q35, TCG, 4 CPUs; imagem mínima com autoteste | 443 ok; falha `darwinobjcteste` (o `@try` precisa da libc++abi de disco, que a imagem mínima não tem); `corpusteste` 35/35; `smpteste: FALHOU` também na imagem do `HEAD` (no TCG os núcleos não rodam em paralelo) |
| commit 657e3b07, comentário de [tools/qemu-mac.sh](../../../tools/qemu-mac.sh) | Mac M-series, TCG, 4 núcleos | autoteste em 58 s com `Nehalem-v2,+fsgsbase` e 79 s com `-cpu max`, os mesmos 443 ok |

## Testes de unidade do kernel

Compilado com `-DMOS_UNIT_TESTS`, o [kernel/main.c](../../../kernel/main.c) chama `unit_tests_run()` antes do `smp_init`. Os casos ficam em:

- [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c), com os grupos crypto, entropy, partscan, gpt_layout, origin, policy, accounts, payload_policy, no_hw_rng e launch_runtime;
- [kernel/fs/ls_open_tests.c](../../../kernel/fs/ls_open_tests.c);
- [kernel/ui/appguard.c](../../../kernel/ui/appguard.c).

[kernel/compat/launchsvc.c](../../../kernel/compat/launchsvc.c) e [kernel/net/crypto.c](../../../kernel/net/crypto.c) também mudam com o define. Os testes só usam discos em RAM. O serial imprime:

```
unit: RESUMO: N verificações ok, M FALHA(S) — APROVADO
```

Com alguma falha, a palavra final é `REPROVADO`.

- **Windows:** `.\build.ps1 -UnitTests` (dá para juntar com `-Run`).
- **macOS e Linux:** não há opção no `build.sh`. A receita é recompilar só o kernel com as flags do `build.sh` mais o define e trocar o `BOOTX64.EFI` numa cópia da ESP. **Não foi executada nesta documentação**:

  ```bash
  T=/tmp/mos-unit; rm -rf "$T"; mkdir -p "$T"; cp -a build/esp "$T/esp"
  $MOS_ZIG cc -target x86_64-uefi-msvc -O2 -g0 -ffreestanding -fno-stack-protector -fno-stack-check -mno-stack-arg-probe \
      -mno-red-zone -fshort-wchar -fno-sanitize=all -fno-strict-aliasing -nostdlib -Ikernel/include -I. -std=gnu11 \
      -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-sign-compare \
      -Wno-missing-field-initializers -Wno-unused-command-line-argument -DMOS_UNIT_TESTS \
      $(find kernel -type f \( -name '*.c' -o -name '*.S' \) | sort) -o "$T/esp/EFI/BOOT/BOOTX64.EFI"
  build/mkimg "$T/mOS.img" "$T/esp" 512 --key tools/chave-atualizacao.semente
  ```

  Os caminhos de `kernel/` não têm espaço (257 arquivos em 2026-12-13), então o `$(find ...)` funciona sem `mapfile`.

Registros: 146 verificações no PR #19 e 160 em 15 nov. 2026, no QEMU/KVM (README).

## machocheck e machotest

### machocheck

O [tools/machocheck.c](../../../tools/machocheck.c) mede quantos imports de um app não existem no `libSystem.mos` nem no bundle. É a métrica de compatibilidade por app usada nos docs. Ele só lê o Mach-O e roda em qualquer host.

```bash
gcc -O2 -o machocheck tools/machocheck.c
./machocheck build/libSystem.mos <Pasta.app> relatorio.txt
```

Uso completo:

```
machocheck [--arch x86_64|arm64] [--disco-todo] [--resolvidos ARQ] [--disco DIR]... <libSystem.mos> <Pasta.app> [relatorio.txt]
machocheck --calls|--sym|--refs <img> <hex>
```

No Windows: `zig cc -O2 -target x86_64-windows-gnu`.

A métrica **geral** é outra: o [tools/sdk-cobertura.py](../../../tools/sdk-cobertura.py) compara os exports do mOS com os `.tbd` do MacOSX.sdk, framework por framework, e pesa os ausentes por um corpus de apps. O placar fica em [docs/compat-cobertura.md](../../compat-cobertura.md).

### machotest

O [tools/machotest.c](../../../tools/machotest.c) carrega e roda um Mach-O no host com o carregador real ([kernel/compat/macho.c](../../../kernel/compat/macho.c)) e o `libSystem.mos`, sem o kernel. As syscalls são interceptadas por seccomp + SIGSYS no Linux x86_64, ou por VEH no Windows. **Não roda em Mac arm64.**

```
machotest <libSystem.mos> <raiz> <mach-o> [args]
machotest --report <libSystem.mos> <executável>
```

Comando de build no Linux (topo do `machotest.c` e [docs/testes-linux.md](../../testes-linux.md)):

```bash
zig cc -target x86_64-linux-gnu -O2 -std=gnu11 -DMOS_HOST_TEST -fno-strict-aliasing -Ikernel/include -Itools \
  tools/machotest.c tools/host_unix.c tools/host_gpu.c tools/host_qos.c tools/host_id.c tools/host_bootstrap.c \
  tools/host_enter.S kernel/compat/macho.c -o build/machotest -pthread
```

Variáveis de ambiente lidas por ele: `MACHOTEST_TOLERANT`, `MACHOTEST_MAP`, `MACHOTEST_STUB_LOG`, `MACHOTEST_PATH`, `MACHOTEST_WATCHDOG` e `MACHOTEST_FRAMES`.

Harnesses que usam o machotest, além dos `test-*.sh`:

- [tools/carga-erros.sh](../../../tools/carga-erros.sh), [tools/weakdef.sh](../../../tools/weakdef.sh) e [tools/dltest.sh](../../../tools/dltest.sh) `[x86_64|arm64|ambos]`: o carregador nos dois slices;
- [tools/a64rt-testes.sh](../../../tools/a64rt-testes.sh): o processo arm64 de ponta a ponta;
- [tools/codex-cli-harness.sh](../../../tools/codex-cli-harness.sh) `<libSystem.mos> [binário]`;
- [tools/medir-imagens.py](../../../tools/medir-imagens.py).
