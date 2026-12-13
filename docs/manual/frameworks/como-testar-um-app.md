# Como testar um app de macOS no mOS

Esta página é o caminho real, com os scripts e as flags que existem no repositório, para pegar um app de macOS de
terceiros e ver até onde ele chega no mOS: medir com o `machocheck`, montar o disco, subir a VM, abrir o app, ler o
log e registrar o resultado. O estado de cada app já testado está em [estado-dos-apps.md](estado-dos-apps.md). A
medição em massa está em [corpus-e-lacunas.md](corpus-e-lacunas.md). Quando o teste aponta um símbolo que falta, o
próximo passo é [../compatibilidade/como-adicionar-um-simbolo.md](../compatibilidade/como-adicionar-um-simbolo.md). O
carregador e o resto da camada de compatibilidade estão em [../compatibilidade/README.md](../compatibilidade/README.md).

Levantado em 13 dez. 2026 no `main` (`0dd748d2`). O fluxo do Mac (`build-mac.sh`, `qemu-mac.sh`, `apps.img`) é o do
commit `657e3b07`, de 22 nov. 2026. O fluxo do Windows (QEMU/WHPX) é o de 6 a 10 nov.

O app é o teste, não o alvo. Desde 13 dez. 2026, o código que um teste pede vai para o framework dono da API, com o
comportamento do macOS para todo mundo. Não se cria arquivo, função ou `if` com nome de app
([compat-geral.md](../../compat-geral.md), [CLAUDE.md](../../../CLAUDE.md)).

## Antes de tudo: não divida o `build/` com outro build

> **Não rode estes passos enquanto outro build estiver usando `build/`.** Use `--out DIR` em tudo que aceita, e
> espere o outro build terminar antes de rodar o `tools/build.sh`.

O que cada script escreve:

| Script | Onde escreve |
|---|---|
| `tools/build.sh --out DIR` | `DIR`, mas também copia o `libSystem.mos` para `build/libSystem.mos`, usa e grava `build/libcxx`, `build/icu`, `build/git-x86_64` e outros, e reescreve o hash em `kernel/compat/libsystem_blob.S`. O `--out` **não** isola do `build/`. |
| `tools/build-mac.sh --out DIR` | o mesmo, mais `build/gnubin-mac` e `build/zig-mac` |
| `tools/build-apps-img.sh --out DIR` | só `DIR` (`DIR/apps-stage`, `DIR/apps-dl`, `DIR/apps.img`) |
| `tools/stage-apps-oficiais.sh DIR` | só `DIR` |
| `tools/stage-image.sh --out DIR` | só `DIR` (com `--com-swift`, lê `build/universal-swift`) |
| `tools/corpus/harness.py` | `build/corpus` e `build/machocheck`; sem `--lib`, roda o `tools/build.sh` |
| `tools/qemu-mac.sh --img DIR/mOS.img` | `DIR/mOS.vars.fd` e `DIR/mOS.serial.log` |

Compile o `machocheck` e o `machotest` numa pasta sua, não em `build/`.

## O fluxo

```mermaid
flowchart TB
    A["1. pacote oficial<br/>SHA-256 conferido<br/>sem FairPlay"] --> B["2. machocheck<br/>ausentes por origem"]
    B -->|"ausentes que importam"| L["lacuna<br/>corpus-e-lacunas.md"]
    B --> C{"3. como montar"}
    C -->|"vários apps"| D["build-apps-img.sh --out DIR<br/>DIR/apps.img"]
    C -->|"um app, com diagnóstico"| E["stage-image.sh --out DIR --app X<br/>DIR/mOS.img"]
    D --> F["4. VM<br/>qemu-mac.sh (TCG) ou run.ps1 (WHPX)"]
    E --> F
    F --> G["5. abrir<br/>Terminal: open ...<br/>ou .servico com /usr/bin/open"]
    G --> H["6. log serial<br/>macho: dyld: proc: falta:"]
    H -->|"queda com endereço"| I["machocheck --sym / --calls"]
    H --> J["8. registrar<br/>doc com data, onde, versão"]
    B -.->|"sem VM"| K["7. machotest no host<br/>Windows ou Linux"]
    K --> H
    I --> L
```

## 1. Obter o bundle

- Baixe o pacote **oficial** do autor e confira o SHA-256. O [tools/stage-apps-oficiais.sh](../../../tools/stage-apps-oficiais.sh)
  é o modelo: cada pacote tem URL e hash fixos, baixados por [tools/baixar.sh](../../../tools/baixar.sh) (curl, wget
  ou python3).
- **Nada da Mac App Store.** Os apps da loja vêm cifrados com FairPlay, e o mOS não descriptografa nada. O instalador
  recusa bundles com `Contents/SC_Info`.
- **Arquitetura.** Prefira o pacote x86_64 ou universal. Um pacote só arm64 roda pelo tradutor ARM64
  ([../tradutor/README.md](../tradutor/README.md)), que é outro teste.
- **Extração.** `.zip` sai com `unzip` ou python. O `.dmg` sai com `hdiutil` no Mac; no Linux, o
  `stage-apps-oficiais.sh` compila o leitor de DMG do projeto (`DIR/dmgtest`), e alguns DMG começam com um bloco bzip2
  (UDIF).
- Não ponha o binário no git. O repositório só guarda URL e hash.

## 2. Medir com o `machocheck`

O [tools/machocheck.c](../../../tools/machocheck.c) diz quantos imports do app não existem no bundle, no `libSystem.mos`
nem nos dylibs do disco. Ele não roda o app.

```bash
T=$HOME/mos-teste                           # uma pasta sua, fora de build/
mkdir -p "$T"
cc -O2 -o "$T/machocheck" tools/machocheck.c
"$T/machocheck" --disco DIR/esp/mOS --disco-todo DIR/libSystem.mos "/caminho/App.app" "$T/relatorio.txt"
```

No Windows: `zig cc -target x86_64-windows-gnu -O2 -o machocheck.exe tools/machocheck.c`.

Opções (`machocheck` sem argumentos imprime o uso):

```
machocheck [--arch x86_64|arm64] [--disco-todo] [--resolvidos ARQ] [--disco DIR]... <libSystem.mos> <Pasta.app> [relatorio.txt]
machocheck --calls <imagem> <endereco hex>
machocheck --sym <libSystem.mos> <endereco hex>
machocheck --refs <imagem> <endereco hex>
```

- `--disco DIR` (repetível): diretório ou arquivo com dylibs reais do mOS. Sem `--disco-todo`, só entram a libc++, as
  `libswift*`, a libunwind, a libz, a libcurl, a libcompression, a libsqlite3, a libxml2, o CryptoKit e o CoreImage.
  Um caminho que não existe faz o programa sair com 1.
- `--disco-todo`: todo dylib Mach-O das árvores do `--disco` entra, inclusive os frameworks do mOS em
  `esp/mOS/System/Library/Frameworks` (WebKit, UIKit...) e o `libicucore`. Sem ele, esses nomes aparecem como
  ausentes sem estar.
- `--arch arm64`: mede a fatia arm64, a que o tradutor roda. Use com o `libSystem-arm64.mos`.
- `--resolvidos ARQ`: grava os nomes que só o `libSystem.mos` resolveu.

A saída começa com `libSystem.mos: N simbolos exportados`, lista as imagens Mach-O x86_64 do bundle, as bibliotecas
do sistema exigidas (`[ok]` ou `[falta]`) e termina com:

```
Total: X imports, Y sem implementacao (Z simbolos distintos)
Ausentes por origem (simbolos distintos): sistema ..., libc++ ..., Swift ..., unwind ...
```

O relatório tem uma seção `# ausentes <origem>: N` por balde, com `biblioteca<TAB>símbolo` por linha.

Como ler:

- **Ausente** é um import que não está em lugar nenhum e não é weak (bind weak ou `LC_LOAD_WEAK_DYLIB`). Por padrão,
  o carregador do mOS liga um ausente a um stub. Se ele for chamado, o processo sai com 127 e a serial mostra
  `dyld[mOS]: símbolo não implementado no libSystem do mOS: X` (no modo tolerante, `ausente (seguindo com 0)`). Um
  ausente que nunca é chamado não impede o app de abrir.
- **Presente não é funcionar.** O nome pode ser um corpo vazio (`sys_zerados.c`, `swiftui_imports.c`) ou uma classe de
  fachada.
- **0 ausentes não é abrir.** Só a VM diz isso.
- Compare números só com o mesmo libSystem e o mesmo `--disco`. O VS Code 1.145.2 tinha 330 distintos sem `--disco` e
  117 com ele, no mesmo dia (10 nov., [compat-open-usage.md](../../compat-open-usage.md)).

## 3. Montar o disco

Há dois caminhos. Os dois partem de um build feito com `--out DIR`: `tools/build.sh --out DIR` no Linux,
`tools/build-mac.sh --out DIR` no Mac, `build.ps1 -OutDir DIR` no Windows.

### 3a. O disco de apps (`apps.img`), o caminho de 22 nov.

O [tools/build-apps-img.sh](../../../tools/build-apps-img.sh) baixa e prepara os 12 apps de
[tools/stage-apps-oficiais.sh](../../../tools/stage-apps-oficiais.sh) e grava `DIR/apps.img`: uma partição FAT32
rotulada `MOS-APPS`, com os apps em `/Aplicativos`. O sistema (`DIR/mOS.img`) fica sem apps de terceiros.

```bash
# no Mac, o script usa find -printf e stat -c: as versões GNU precisam vir antes no PATH
BREW=$(brew --prefix)
export PATH="$BREW/opt/coreutils/libexec/gnubin:$BREW/opt/findutils/libexec/gnubin:$PATH"
tools/build-apps-img.sh --out DIR
```

- Precisa de `DIR/esp` e `DIR/BOOTX64.EFI` do build. Compila `DIR/mkimg` se faltar.
- Copia `DIR/esp` para `DIR/apps-stage/esp` (cópia real, porque o stage reescreve arquivos do sistema), roda o
  `stage-apps-oficiais.sh` lá, move só o `/Aplicativos` para o disco, confere com
  [tools/verificar-imagem-apps.py](../../../tools/verificar-imagem-apps.py) e apaga a cópia. Os downloads ficam em
  `DIR/apps-dl`. Os 12 apps somavam cerca de 6,7 GB em 17 nov. ([disco-de-apps.md](../../disco-de-apps.md)).
- Os apps Electron entram pelo `stage-image.sh --sem-imagem` (a lista de arquivos de teste). WhatsApp, Postico e
  Setapp entram com o bundle inteiro. O Codex CLI vai para `/Aplicativos/Codex CLI/codex`.
- No mOS, o disco aparece em `/Volumes/MOS-APPS/Aplicativos`. O kernel monta todo disco extra
  ([kernel/dev/storage.c](../../../kernel/dev/storage.c)) e vê NVMe, SATA/AHCI e USB, não virtio.
- Para outro app, acrescente-o ao `stage-apps-oficiais.sh` com URL e SHA-256, no mesmo padrão. O script não tem flag
  para um app avulso.

As flags de diagnóstico do stage (`--diagnostico` e afins) não chegam à VM por este caminho: elas gravam em
`Sistema/Biblioteca` da cópia descartada. O `DIR/mOS.img` do build não tem o `dyld-experimental`.

### 3b. Uma imagem de teste com um app (`stage-image.sh`)

O [tools/stage-image.sh](../../../tools/stage-image.sh) põe um app em `DIR/esp/mOS/Aplicativos` e gera `DIR/mOS.img`
com um overlay de teste (sem o assistente de primeira execução). É a lista de arquivos do Electron: copia o
executável, os binários dos frameworks, o `app.asar` e o `app.asar.unpacked`, e pula arquivo maior que
`--max-modulo-mib`. Para um app AppKit, que precisa do bundle inteiro, copie o `.app` como o `stage-apps-oficiais.sh`
faz com o Postico.

```bash
tools/stage-image.sh --out DIR --app "/caminho/App.app" --size 2048 --diagnostico \
    --abrir-url "/Aplicativos/App.app" --abrir-apos-ms 60000
```

Flags reais (os padrões entre parênteses):

| Flag | Efeito |
|---|---|
| `--out DIR` (`build-electron`) | pasta da imagem; usa `DIR/esp` se existir, senão semeia de `root/mOS` |
| `--app X` | o `.app` (obrigatória) |
| `--size MiB` (768) | tamanho da imagem |
| `--max-modulo-mib N` (16) | pula arquivos maiores que N MiB (o Grok precisou de 200) |
| `--autostart` | cria `com.mos.electron-teste.servico`, que roda o executável com `--args0` 3 s depois do boot |
| `--args0 "..."` (`--in-process-gpu --disable-gpu --no-sandbox --enable-logging --v=0`) | argumentos do `--autostart` |
| `--abrir-url X`, `--abrir-apos-ms MS` (120000) | cria `com.mos.zz-abrir-url.servico`, que chama `/usr/bin/open X` |
| `--abrir-url2 X`, `--abrir-apos2-ms MS` (180000) | um segundo `open` |
| `--diagnostico` | grava `dyld-registrar`, `stderr-serial` e `despejar-threads` em `Sistema/Biblioteca` |
| `--ca-log`, `--tracepoints` | log do Core Animation; tracepoints de diagnóstico |
| `--com-swift` | leva o runtime Swift de `build/universal-swift` |
| `--com-app X`, `--navegador-padrao`, `--motor-horizonte X` | outro app junto, o navegador padrão, o motor Chromium do Horizonte |
| `--argumentos-app ...` | grava `com.mos.argumentos.cfg` |
| `--cursor-extras`, `--bottles DIR` | `git` e `/usr/bin/security` para o Cursor |
| `--substituir-app DIR` | troca o `Resources/app` |
| `--efi X` | o `BOOTX64.EFI` |
| `--sem-imagem` | só prepara a árvore, sem `mkimg` |

O `--fatia` é aceito, mas o script não o usa. Ele sempre grava `Sistema/Biblioteca/dyld-experimental` com o nome do
app. No Mac, ele também precisa do `stat` GNU no PATH.

Depois deste passo, `DIR/esp/mOS` tem `/Aplicativos` e os arquivos de diagnóstico. Não use esse `DIR` como disco do
corpus: o `varrer-tudo.sh` recusa uma árvore com `/Aplicativos`.

### No Windows

Os scripts `.ps1` fazem o mesmo, e cada um exige um `build.ps1 -OutDir DIR` antes:

- [tools/stage-electron.ps1](../../../tools/stage-electron.ps1) (`-App -OutDir -SizeMiB -Autostart -Diagnostico -CaLog
  -MaxModuloMiB -Args0 -AbrirURL -AbrirAposMs -ComApp -NavegadorPadrao -ArgumentosApp -MotorHorizonte -Fatia
  -CursorExtras -Bottles`). Fora do Windows ele chama o `stage-image.sh`.
- [tools/stage-chromeapp.ps1](../../../tools/stage-chromeapp.ps1) para Chromium sem Electron (o Codex desktop).
- [tools/stage-codex-cli.ps1](../../../tools/stage-codex-cli.ps1) e [tools/stage-claude-code.ps1](../../../tools/stage-claude-code.ps1)
  para as CLIs.
- [tools/vscode-teste.ps1](../../../tools/vscode-teste.ps1): o laço inteiro (build, stage, QEMU, capturas e passos de
  mouse e teclado). Foi o que registrou o VS Code, o Slack e o Claude em 7–8 nov.

## 4. Subir a VM

### No Mac (TCG)

```bash
tools/qemu-mac.sh --img DIR/mOS.img --apps DIR/apps.img
```

| Flag | Efeito |
|---|---|
| `--img X` (`build/mOS.img`) | imagem do sistema |
| `--apps X` (`build/apps.img`) | segundo disco, ligado como NVMe se o arquivo existir |
| `--compat` | `-cpu max` (com AVX). O padrão é `Nehalem-v2,+fsgsbase,-spec-ctrl`, sem AVX |
| `--smp N` | núcleos (padrão: os de performance do Mac, de 2 a 8) |
| `--mem MiB` (4096) | memória |
| `--sem-janela` | sem tela |

- Os padrões `--img` e `--apps` apontam para `build/`. Passe os dois quando usar `--out DIR`.
- O perfil sem AVX deixou o autoteste mais rápido (desktop pronto em 1,35 s contra 4,5 s, autoteste em 58 s contra
  79 s, os mesmos 443 ok; `657e3b07`). Um app que usa AVX sem checar o CPUID cai nele: o Claude Code CLI (Bun) exige
  AVX, então use `--compat`.
- Apps Electron pediram 3400 MiB ou mais na VM em 7–8 nov. ([compat-agentes.md](../../compat-agentes.md)).
- A serial vai para `DIR/mOS.serial.log`. `MOS_QEMU_EXTRA` passa argumentos a mais ao QEMU (por exemplo, um monitor
  para `screendump`).

### No Windows (WHPX)

```powershell
.\run.ps1 -Image DIR\mOS.img -NvmeDisk DIR\apps.img -Memory 3400 -Cpus 4 -Accel whpx -Serial DIR\serial.log
```

`run.ps1` aceita `-Headless`, `-Memory` (1024), `-Image`, `-Port`, `-Serial` (`build/serial-test.log`), `-ExtraDisk`
(SATA), `-NvmeDisk`, `-Cpus` (4) e `-Accel`. Com `-Accel whpx`, o CPU perde AVX, AVX2, FMA, F16C e AVX-512. Ao
encerrar, feche só o QEMU da sua porta: pode haver outro rodando ([pendencias-apps-agentes.md](../../pendencias-apps-agentes.md)).

## 5. Abrir o app

O `657e3b07` diz que os apps foram abertos "pelo `/usr/bin/open` no boot", mas não registra o arquivo usado. O
código oferece dois caminhos.

**Pelo Terminal do mOS.** O Terminal tem o comando `open [-a App | -b identificador] [arquivo ou URL ...]` e aceita
aspas:

```
open "/Volumes/MOS-APPS/Aplicativos/Postico 2.app"
```

**Por um `.servico` no boot.** O init ([userland/init.c](../../../userland/init.c)) lê
`/Sistema/Biblioteca/LaunchDaemons/*.servico`, com as chaves `Programa=`, `Argumentos=`, `AtrasoMs=`, `Entrada=` e
`ManterVivo=sim`. Os argumentos aceitam aspas simples e duplas e barra invertida, até 256 caracteres. É o que o
`stage-image.sh --abrir-url` grava:

```
Programa=/usr/bin/open
Argumentos="/Volumes/MOS-APPS/Aplicativos/Postico 2.app"
AtrasoMs=60000
```

O arquivo tem de estar na árvore do sistema (`DIR/esp/mOS/Sistema/Biblioteca/LaunchDaemons`) antes do `mkimg`.

O [/usr/bin/open](../../../userland/cli-macos/open.c) abre URL, arquivo ou `.app` pelo Launch Services do mOS. Aceita
`-a` (nome, `X.app` ou caminho) e `-b` (bundle id). Ignora `-W -n -g -j -F -R`. Se o app não estava aberto, a URL
chega quando ele termina de abrir, em até 2 min. Sai com 1 se um alvo não abriu.

## 6. Ler o log serial

Tudo que o kernel e o carregador dizem sai na serial. Os prefixos que importam:

| Prefixo | O que diz |
|---|---|
| `macho:` | quantas imagens carregou, `N símbolo(s) ausente(s) no libSystem`, modo experimental, `processo arm64 pelo tradutor`, `__TEXT` mapeado das páginas do arquivo |
| `dyld:` | `dlopen` em tempo de execução e o que faltou nele |
| `dyld[mOS]:` | `símbolo não implementado no libSystem do mOS: X` (o processo sai com 127) ou `ausente (seguindo com 0): X` |
| `proc:` | quedas: `proteção geral (vetor 13) em 0x... — processo encerrado`, `falta de página em ...`, as threads e `proc:   chamadas:` (a cadeia de `rbp`), `chamou exit(N)`. Desde 22 nov., `SIGTRAP`/`SIGILL sem tratador em rip 0x...` |
| `falta:`, `despejo:` | o que faltou e o despejo de threads e memória livre |
| `gatekeeper:`, `jetsam:`, `mm:`, `sinal:`, `threadctl:`, `ls:` | segurança, memória, sinais, threads e Launch Services |

Arquivos que ligam mais log (em `/Sistema/Biblioteca`, gravados pelo stage): `stderr-serial` (o stderr do app vai
para a serial), `despejar-threads`, `dyld-registrar`, `ca-log`, `diag-tracepoints`, `diag-xtrace`,
`abrir-url-completo` e `dyld-experimental`.

Com um endereço da queda em mãos:

```bash
"$T/machocheck" --sym DIR/libSystem.mos 0x...          # função+deslocamento do libSystem que contém o endereço
"$T/machocheck" --calls "App.app/Contents/Frameworks/X.framework/Versions/A/X" 0x...  # chamadas antes dele e o import do stub
"$T/machocheck" --refs "<imagem>" 0x...                # lea/mov rip-relativos que apontam para ele (ex.: um TLV)
```

## 7. Sem VM: o `machotest` no host

O [tools/machotest.c](../../../tools/machotest.c) carrega o Mach-O no host, sem o kernel, e emula as syscalls do mOS.
Roda no Windows (VEH) e no Linux (seccomp com SIGSYS). Não roda no macOS. Compilar no Linux, numa pasta sua
([testes-linux.md](../../testes-linux.md)):

```bash
zig cc -target x86_64-linux-gnu -O2 -std=gnu11 -DMOS_HOST_TEST -fno-strict-aliasing -Ikernel/include -Itools \
    tools/machotest.c tools/host_unix.c tools/host_gpu.c tools/host_qos.c tools/host_id.c tools/host_bootstrap.c \
    tools/host_enter.S kernel/compat/macho.c -o "$T/machotest" -pthread
"$T/machotest" DIR/libSystem.mos <raiz-vfs> "<raiz-vfs>/Aplicativos/App.app/Contents/MacOS/App" [args]
"$T/machotest" --report DIR/libSystem.mos <executável>
```

Variáveis de ambiente: `MACHOTEST_PATH`, `MACHOTEST_WATCHDOG`, `MACHOTEST_STDIN`, `MACHOTEST_DEBUG`, `MACHOTEST_DUMP`,
`MACHOTEST_EVENTS`, `MACHOTEST_FRAMES`, `MACHOTEST_NO_WP`, `MACHOTEST_SIGDIE`, `MACHOTEST_SIGNALS`,
`MACHOTEST_TRACE_FS`, `MACHOTEST_CACERT`, e no carregador `MACHOTEST_TOLERANT` (segue com ausente), `MACHOTEST_STUB_LOG`
e `MACHOTEST_MAP`.

Limites, que explicam onde os apps param no host:

- sem `fork` e sem lançar processos filhos (o Helper do Electron não sobe, então tudo "para no renderer");
- sem rede (`SYS_NET`); no Windows, sem `socketpair` ("failed to create UnixStream");
- portas Mach parciais. Em 7 nov., as syscalls Mach 12, 31, 33, 39, 48, 81 e 83 não eram emuladas; em 10 nov.,
  `SYS_UNIX` (61) e `SYS_GPU` (62) também não.

O `test-electron-janela.sh` usa o `machotest` para conferir que um app Electron chega a `[gui] janela 1`. Em 10 nov.,
VS Code, Cursor e Slack chegaram a janela ou menus assim ([testes-linux.md](../../testes-linux.md)).

## 8. Registrar o resultado

Um resultado só vale com registro. A regra do projeto ([CLAUDE.md](../../../CLAUDE.md)): não diga que um app "abre" ou
que um teste "passa" sem ter rodado, diga onde rodou e o que ficou de fora. Para cada teste, anote:

- **o app**: versão, arquitetura do pacote, SHA-256;
- **o mOS**: commit e hash do `libSystem.mos` (a primeira linha de `kernel/compat/libsystem_blob.S`);
- **onde**: host Windows ou Linux (`machotest`), QEMU/WHPX ou QEMU/TCG; o perfil de CPU (`--compat` ou não), a memória,
  os núcleos;
- **como abriu**: Terminal, `.servico` (qual), `--autostart`;
- **o que se viu**: a tela a que chegou, a linha da serial onde parou, o tempo;
- **o que não foi testado**: login, rede, a outra fatia.

Onde registrar: no doc do app em `docs/` (com a data no título da seção) e na mensagem do commit, no formato
`área: o que mudou`, em minúsculas e em português. Atualize [estado-dos-apps.md](estado-dos-apps.md) quando o estado
mudar. Login em conta real é do dono da conta: os testes param na tela de login ou na resposta do servidor.

## Divergências encontradas

- **`--out` e o `build/`**: esta página e a tarefa pedem `--out DIR` para não pisar no `build/` × o `tools/build.sh`,
  mesmo com `--out`, grava em `build/libSystem.mos`, `build/libcxx`, `build/icu` e outros, e reescreve
  `kernel/compat/libsystem_blob.S`. Seguido: o código; a página manda esperar o outro build.
- **GNU no Mac**: o [disco-de-apps.md](../../disco-de-apps.md) e o cabeçalho do `build-apps-img.sh` não dizem nada sobre
  ferramentas GNU × o script usa `find -printf` e o `stage-image.sh` usa `stat -c`, que o macOS não tem. Seguido: o
  código (PATH com coreutils e findutils do Homebrew).
- **`--fatia`**: o `stage-electron.ps1` documenta `-Fatia arm64` × o `stage-image.sh` aceita `--fatia` e não usa.
  Seguido: o código.
- **Tamanho de `Argumentos=`**: o comentário do `stage-electron.ps1` diz até 128 caracteres × o `userland/init.c` usa um
  buffer de 256. Seguido: o código.
- **Aspas no `.servico`**: o [compat-apps.md](../../compat-apps.md) diz que o init divide nos espaços e tira as aspas ×
  o `split_args` do `init.c` aceita aspas simples, duplas e barra invertida. Seguido: o código.
- **Como o app abriu em 22 nov.**: o `657e3b07` diz "pelo `/usr/bin/open` no boot" × o `build/mOS.img` do build não tem
  `.servico` de teste e o `build-apps-img.sh` descarta a árvore onde o stage grava. O commit não registra o caminho.
  Registrado sem escolher.
- **`corpusteste`**: o cabeçalho do `userland/tests-corpus/main.m` cita o `tools/build.sh` × só o `build.ps1 -Tests`
  compila o teste. Seguido: o código.
