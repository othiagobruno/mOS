# Estado dos apps de terceiros

Esta página junta, app por app, o que os registros do projeto dizem sobre os apps de macOS de terceiros que o mOS
tenta rodar: o que foi **medido**, o que foi **executado** e onde, o que é **stub** e o que **não foi testado**. Ela
não explica o mecanismo. O carregador Mach-O, o libSystem, a interface XNU, os runtimes e o tradutor ARM64 estão em
[../compatibilidade/README.md](../compatibilidade/README.md) e [../tradutor/README.md](../tradutor/README.md). O
caminho do Electron e do Chromium está em [electron.md](electron.md), o WebKit em [webkit.md](webkit.md), o SwiftUI em
[swiftui-e-uikit.md](swiftui-e-uikit.md), as janelas em [appkit-e-janelas.md](appkit-e-janelas.md) e a automação de
tela em [computer-use.md](computer-use.md). Para repetir um teste, use [como-testar-um-app.md](como-testar-um-app.md).
A medição em massa (300 apps) fica em [corpus-e-lacunas.md](corpus-e-lacunas.md).

Levantado em 13 dez. 2026 no `main` (`0dd748d2`). O registro de execução mais recente é o commit `657e3b07`, de
22 nov. 2026. Desde 13 dez. o alvo do projeto é a API do macOS inteira, não uma lista de apps
([compat-geral.md](../../compat-geral.md)). Os apps desta página continuam como testes de regressão, e nenhum código
do mOS pode ter nome ou bundle id de app ([CLAUDE.md](../../../CLAUDE.md)).

Os binários dos apps não estão no repositório. Os scripts baixam o pacote oficial do autor e conferem o SHA-256. Apps
da Mac App Store vêm cifrados com FairPlay e ficam fora: não há descriptografia, e o instalador recusa bundles com
`Contents/SC_Info`. "Mac" e "macOS" são marcas da Apple. O mOS não é afiliado à Apple nem aos autores dos apps.

## Como ler

- **Medido**: o `machocheck` ([tools/machocheck.c](../../../tools/machocheck.c)) contou os imports do app que não
  existem no bundle, no `libSystem.mos` nem nos dylibs passados por `--disco`. O número depende do libSystem daquele
  dia e do `--disco` usado. Números de datas diferentes não se comparam direto. "Ausente" quer dizer que o nome não
  existe, não que o app quebra: um import pode estar presente e ser um corpo vazio.
- **Executado (onde)**: um registro (doc com data, ou commit) diz o que o app fez e em qual ambiente:
  - **host Windows**: `machotest` com VEH ([tools/machotest.c](../../../tools/machotest.c)), sem o kernel;
  - **host Linux**: o mesmo `machotest` com seccomp ([testes-linux.md](../../testes-linux.md));
  - **QEMU/WHPX**: VM no Windows com aceleração, por [run.ps1](../../../run.ps1) ou
    [tools/vscode-teste.ps1](../../../tools/vscode-teste.ps1). O `run.ps1 -Accel whpx` tira o AVX do CPU;
  - **QEMU/TCG no Mac**: VM emulada por [tools/qemu-mac.sh](../../../tools/qemu-mac.sh), com os apps no segundo disco
    `apps.img`.
- **Stub**: existe o nome, mas o comportamento não é o do macOS (corpo vazio, valor fixo, só em memória).
- **Não testado**: nenhum registro cobre. Login em conta real quase nunca foi feito: o login é do dono da conta, e os
  testes param na tela de login ou na resposta do servidor.

O `machotest` não lança processos filhos (o Helper do Electron não sobe), não tem `fork` nem rede, e no Windows não
cria `socketpair`. Um app que "para no renderer" no host está parado nesse limite, não num bug do app.

## O registro mais recente: 22 nov. 2026 (`657e3b07`)

O commit `657e3b07` ("build no macOS, VM mais rápida no Mac e os primeiros apps de terceiros abrindo") é o primeiro
teste de apps de terceiros no Mac. O build saiu de [tools/build-mac.sh](../../../tools/build-mac.sh), a VM foi o
[tools/qemu-mac.sh](../../../tools/qemu-mac.sh) (TCG, `thread=multi`) e os apps estavam no disco `build/apps.img` de
[tools/build-apps-img.sh](../../../tools/build-apps-img.sh), abertos "pelo `/usr/bin/open` no boot".

O disco é montado por [tools/stage-apps-oficiais.sh](../../../tools/stage-apps-oficiais.sh). Esta é a lista que o script
baixa hoje (ele não mudou depois do commit):

| App | Versão | Pacote baixado | Como entra no disco |
|---|---|---|---|
| Claude | 4.23118.1 | zip universal | `stage-image.sh --sem-imagem` |
| Cursor | 3.29.15 | zip darwin-arm64 | `stage-image.sh --sem-imagem --cursor-extras` |
| Slack | 4.53.287 | dmg x64 | `stage-image.sh --sem-imagem` |
| Grok Bot | 0.79.4 | dmg x64 | `stage-image.sh --sem-imagem` |
| ChatGPT | 26.1103.60933 | zip darwin-arm64 | `stage-image.sh --sem-imagem` |
| VS Code | 1.145.3 | zip darwin-arm64 | `stage-image.sh --sem-imagem` |
| WhatsApp | 2.26.45.13 | zip universal | bundle inteiro |
| Codex CLI | 0.167.0 | binário aarch64 | `/Aplicativos/Codex CLI/codex` |
| OpenBot | 0.66.0 | zip x64 | `stage-image.sh --sem-imagem` |
| Antigravity | 2.31.0 | dmg x64 | `stage-image.sh --sem-imagem` |
| Postico 2 | 2.3.5 | dmg universal | bundle inteiro |
| Setapp | 4.0.0 (165) | zip universal | bundle inteiro |

O que o commit registra:

- **Postico abre.** A causa era o `+[NSImage imageNamed:]` sem cache: o Postico decodificava o `Assets.car` a cada
  `drawRect:` e a janela nunca terminava de pintar.
- **ChatGPT e VS Code caem com SIGTRAP.** **Claude** cai com proteção geral. **Setapp** cai com falha de
  segmentação. **WhatsApp** ainda não chega à janela.
- Correções que vieram junto: executáveis de até 1 GiB na memória (o comentário em `vfs_bridge.c` cita WhatsApp
  469 MB, Codex Framework 280 MB e Codex CLI 270 MB), até 256 imagens por processo (o Setapp passava de 96),
  `dlopen` de `X.framework/Versions/<v>/X` cai em `Versions/A`, o stage copia a versão real de um framework cujo
  `Current` não é `A` (o Codex Framework do ChatGPT), e SIGTRAP/SIGILL sem tratador passam a registrar o `rip` na
  serial.

O que o commit **não** registra: Cursor, Slack, Grok Bot, OpenBot, Antigravity e Codex CLI (estavam no disco, mas o
commit não diz o que aconteceu com eles), o perfil de CPU (`--compat` ou o padrão sem AVX), a memória da VM, qual
`.servico` chamou o `open`, a fatia executada dos pacotes arm64 (pelo tradutor ou não) e os endereços das quedas.

## Apps Electron

### Visual Studio Code

- **Versões nos registros**: 1.145.2 (6–10 nov.), 1.145.3 (10 nov. no host Linux, x64; e o pacote arm64 do
  `apps.img`), 1.146.0 no corpus de 21 nov.
- **Medido**:
  - 6 nov.: 2166 → 690 imports sem implementação ([checklist-compat.md](../../checklist-compat.md)).
  - 10 nov., 1.145.2: 70 imagens, 31362 imports. Sem `--disco`, 330 símbolos distintos ausentes (sistema 64,
    libc++ 194, Swift 53, unwind 19). Com `--disco`, 117 distintos (131 imports) ([compat-open-usage.md](../../compat-open-usage.md)).
  - 21 nov., 1.146.0: 3 distintos, todos do dono `leonardo` (runtime C/C++) ([lacunas-por-dono.md](../../lacunas-por-dono.md)).
- **Executado**:
  - 6 nov., QEMU/WHPX: primeira janela ([porte-vscode.md](../../porte-vscode.md)).
  - 7 nov., QEMU/WHPX: terminal integrado com `bash-5.3$`, `ls` e `stty` (`vscode-teste.ps1 -ComBash`)
    ([porte-vscode.md](../../porte-vscode.md)).
  - 8 nov., QEMU/WHPX: regressão chega ao workbench e à aba "Welcome to VS Code" em 7 min ([compat-apps.md](../../compat-apps.md)).
  - 10 nov., host Linux, 1.145.3 x64: janela "Visual Studio Code" 1200x800, para no renderer ([testes-linux.md](../../testes-linux.md)).
  - 22 nov., QEMU/TCG no Mac, pacote arm64: cai com SIGTRAP (`657e3b07`).
- **Não testado**: login em conta (GitHub ou Microsoft), extensões do marketplace, o pacote x64 1.145.3 ou 1.146.0
  na VM.

### Cursor

- **Versões**: 3.29.9 (6–8 nov.), 3.29.15 (10 nov. no host Linux, x64; pacote arm64 no `apps.img`), 3.30.14 no corpus.
- **Medido**: 2378 → 2089 ausentes no inventário de 6–7 nov. ([compat-apps.md](../../compat-apps.md)). 21 nov., 3.30.14:
  2 distintos (`leonardo`).
- **Executado**:
  - 7–8 nov., QEMU/WHPX, 3.29.9: tela de login, Extension Host ativa (quatro causas corrigidas: VFS de 16 para 64
    níveis, zlib, `dup` de kqueue e memória ≥ 3400 MiB). `api2.cursor.sh` responde `[unauthenticated]`. Em 8 nov., o
    clique em "Log In" abre `cursor.com` no navegador ([compat-agentes.md](../../compat-agentes.md)).
  - 10 nov., host Linux, 3.29.15 x64: janela "Cursor Agents" 1280x800, para no renderer ([testes-linux.md](../../testes-linux.md)).
- **Stub ou pendente** (10 nov.): o Cursor chama `/usr/bin/security` (o mOS tem um, com 118 raízes, testado por
  `test-security-cli.sh`) e `git` (`build-git.sh`, testado por `test-git-image.sh`)
  ([pendencias-apps-agentes.md](../../pendencias-apps-agentes.md)).
- **Não testado**: login completo, a 3.29.15 ou a 3.30.14 na VM, o pacote arm64 (`657e3b07` não registra o Cursor).

### Slack

- **Versões**: 4.53.280 (6–7 nov.), 4.53.287 (10 nov. em diante, x64; também no corpus).
- **Medido**: 1709 → 1534 → 32 ausentes até 7 nov., 4.53.280 ([compat-apps.md](../../compat-apps.md)). 10 nov., 4.53.287:
  7345 imports, 2 sem implementação (`__assoc_sub_state` da libc++) ([l22-qemu-arm64.md](../../l22-qemu-arm64.md)).
  21 nov.: 2 distintos (`leonardo`).
- **Executado**:
  - 7 nov., QEMU/WHPX, 4.53.280: tela de boas-vindas (fonte CFF), "Sign In" abre o navegador e o `slack://` volta ao
    app. Com o Chromium instalado como navegador, o motor abre a página real. Slack + Chrome rodaram com 2816 MB
    ([compat-apps.md](../../compat-apps.md)).
  - 10 nov., host Linux, 4.53.287: os menus (6) aparecem e o processo espera o renderer ([testes-linux.md](../../testes-linux.md)).
    No mesmo dia, outro ensaio no host carrega 7 imagens e para no sinal 5 ([l22-qemu-arm64.md](../../l22-qemu-arm64.md)).
- **Não testado**: login com workspace, a 4.53.287 na VM.

### Claude (desktop)

- **Versões**: 4.23118.0 (6–7 nov.), 4.23118.1 universal (`apps.img`), 5.11492.5 no corpus.
- **Medido**: 4279 → 4040 ausentes no inventário de 6–7 nov. ([compat-apps.md](../../compat-apps.md)). 21 nov., 5.11492.5:
  551 distintos (547 do dono `ricardo`, SwiftUI/Combine). A rodada de 22 nov. mostrou que parte dos ausentes de
  21 nov. era artefato do disco de medição, que não tinha `WebKit.framework` nem `libicucore`
  ([lacunas-rodada-2026-11-22.md](../../lacunas-rodada-2026-11-22.md)). Não há número do Claude depois disso.
- **Executado**:
  - 7 nov., QEMU/WHPX, 4.23118.0: chega ao "Sign In". "Continue with Google" abre o navegador. Com o Chrome e 3584 MB,
    a página do Google carrega. Depois rodou com 2816 MB e 543–773 MiB livres ([compat-apps.md](../../compat-apps.md)).
  - 22 nov., QEMU/TCG no Mac, 4.23118.1: proteção geral (`657e3b07`).
- **Não testado**: login completo, a 5.x.

### Grok Bot

- **Versões**: 0.79.2 (7–8 nov.), 0.79.3 (10 nov., só a varredura de WebKit), 0.79.4 x64 (10 nov. no host e no
  `apps.img`). Não está no corpus.
- **Medido**: 2562 → 2393 no inventário de 6–7 nov. ([compat-apps.md](../../compat-apps.md)). O helper
  `CUGrokBotService` foi de 79 para 0 ([compat-agentes.md](../../compat-agentes.md)). 10 nov., 0.79.4: 7940 imports,
  13 sem implementação (ImageIO) ([l22-qemu-arm64.md](../../l22-qemu-arm64.md)).
- **Executado**:
  - 7–8 nov., QEMU/WHPX, 0.79.2: tela de login em pt-BR, com `-Memory 3400` e `-MaxModuloMiB 200`
    ([compat-agentes.md](../../compat-agentes.md)).
  - 10 nov., host, 0.79.4: para no mesmo ponto do Slack (sinal 5) ([l22-qemu-arm64.md](../../l22-qemu-arm64.md)).
- **Não testado**: login, o helper de Computer Use rodando (o teste de clique de 8 nov. foi o `cgevent-teste` na
  Calculadora, não o helper; ver [computer-use.md](computer-use.md)), a 0.79.4 na VM.

### OpenBot

- **Versão**: 0.66.0 (`app.openbot.desktop`, Electron 44.9.3, licença PolyForm Noncommercial). Não está no corpus.
- **Medido** (10 nov., [compat-open-usage.md](../../compat-open-usage.md)): 25 imagens x86_64, 16495 imports, 1344 sem
  implementação, 844 distintos. Seguindo os symlinks, 43 imagens, 29399 imports, 1352 sem implementação, 844 distintos
  (sistema 248, libc++ 366, Swift 230). Com `--disco` da libc++, 491 imports e 478 distintos (sistema 248, Swift 230).
  O libSystem tinha 7188 exports com a libunwind (7144 sem).
- **Executado**: nenhum registro. Em 10 nov., o `stage-electron.ps1` no Linux falhou no `mkimg`. O app estava no
  `apps.img` de 22 nov., mas o commit não registra o resultado.

### Antigravity

- **Versões**: 2.29.0 (7–8 nov.), 2.31.0 x64 (`apps.img`), 2.32.1 no corpus (há também `antigravity-ide` no corpus).
- **Medido**: o `language_server` foi de 260 para 0 ausentes ([compat-agentes.md](../../compat-agentes.md)). 21 nov.,
  2.32.1: 2 distintos (`leonardo`); `antigravity-ide`: 10.
- **Executado**: 7–8 nov., QEMU/WHPX, 2.29.0: tela "Welcome" com o `language_server` rodando (`-Memory 3400`). O
  `language_server` é Go não-PIE, com 955.502 ponteiros deslizados pelo carregador. O erro `invalid_scope` do login
  foi corrigido no host em 10 nov. (URL de até 8 KiB, `tools/http_url_longa_host.c`), sem teste na VM depois
  ([pendencias-apps-agentes.md](../../pendencias-apps-agentes.md)).
- **Não testado**: login, a 2.31.0 ou a 2.32.1 na VM.

## Chromium sem Electron

### ChatGPT desktop e o Codex desktop

O ChatGPT desktop é o Codex desktop atualizado: o mesmo bundle `com.openai.codex` ([compat-apps.md](../../compat-apps.md),
10 nov.). O app anterior passou a se chamar ChatGPT Classic.

- **Codex desktop 26.623.141536** (Chromium 149 com `Codex Framework.framework`, sem Electron):
  - Medido: Framework e helpers de 1374 para 7 e para 0 ausentes ([compat-agentes.md](../../compat-agentes.md)).
  - Executado, 7–8 nov., QEMU/WHPX: tela "Get started with Codex", com o `codex app-server` 0.142.5. Em 8 nov., um
    clique por hit-test em "Sign in with ChatGPT" manda `account/login/start` e abre `auth.openai.com` no navegador
    Horizonte, que fica em branco. O renderer caiu com #GP em `Codex Framework+0x21bf566`, e o `thread_suspend` falhou
    3 de 3 vezes sob WHPX ([compat-agentes.md](../../compat-agentes.md), [compat-apps.md](../../compat-apps.md)).
- **ChatGPT desktop 26.1103.60933** (build 25894): uma casca Electron própria (`owl`, com `app.asar`) sobre o
  `Codex Framework` 157.0.8103.39. Não há `Electron Framework.framework`.
  - Medido, 10 nov.: o zip x64 foi lido por HTTP range (5141 entradas, `Info.plist`), sem instalar
    ([compat-apps.md](../../compat-apps.md)). A varredura de WebKit achou `WebArchive`/`WebResource` no
    `CUALockScreenGuardian`, que foram implementados ([webkit-apis-alvo.md](../../webkit-apis-alvo.md)). 21 nov., corpus
    26.1111.21308: 476 distintos (`ricardo` 441, `fernanda` 24, `fabio` 9, `leonardo` 2), com o mesmo artefato de disco
    do Claude.
  - Executado, 22 nov., QEMU/TCG no Mac, pacote darwin-arm64: cai com SIGTRAP (`657e3b07`).
- **ChatGPT Classic** 1.2026.184: só arm64, nunca aberto ([compat-apps.md](../../compat-apps.md)).
- **Não testado**: login, a conversa com o servidor, o helper `Codex Computer Use.app`.

### Google Chrome e Chromium

- **Versão**: Google Chrome 157.0.8103.39 universal, cerca de 270 MiB ([porte-chrome.md](../../porte-chrome.md)).
- **Executado**, 7 nov., QEMU no Windows (a seção não diz o acelerador; as rodadas vizinhas do doc são WHPX): aberto
  sem flags e sem o modo experimental, pelo Launchpad. Abre a Wikipédia, HTTPS, texto em árabe,
  hebraico e CJK. O processo de GPU sai 5 vezes e o Chrome passa a compor por software. Há queda intermitente ligada
  ao `fileport` ([porte-chrome.md](../../porte-chrome.md)). O Chromium serviu de navegador para o login do Slack e do
  Claude no mesmo dia.
- **Corpus**: `google-chrome` falhou na medição de 21 nov. (SHA-256 do download mudou). `ungoogled-chromium`: 2
  distintos.
- **Não testado**: o Chrome no Mac (TCG), contas Google sincronizadas.

## Apps nativos (AppKit e Swift)

### Postico 2

- **Versão**: 2.3.5 (`postico-9817.dmg`, universal). Não está no corpus.
- **Medido**: 139 distintos ausentes em 8 nov. ([postico-whatsapp-pendencias.md](../../postico-whatsapp-pendencias.md)).
  10 nov., machocheck no Linux: 0.
- **Executado**:
  - 8 nov., host Windows (`machotest`): 33 imagens, Sparkle, janela 950×500, o nib de favoritos.
  - 10 nov., host Linux: 26 imagens, cai em `Optional<URL>` (o símbolo `$s10Foundation3URLVMn` era stub em
    `sys_zerados.c`).
  - 17 nov.: `NSTableColumn` para o Postico (#677, `2f259856`). 18 nov.: `NSNib` embutido. Antes, o Postico morria com
    SIGILL num force-unwrap. O `FavoritesListViewController.nib` tem 5 protótipos (`8128eab5`).
  - 22 nov., QEMU/TCG no Mac: **abre** (`657e3b07`).
- **Não testado**: conexão a um servidor PostgreSQL, uso além da janela inicial.

### WhatsApp

- **Versões**: 2.26.44.21 (6–7 nov.), 2.26.45.13 universal (`apps.img`), 26.45.23 no corpus.
- **Medido**: 8922 → … → 3105 ausentes até 7 nov. ([compat-apps.md](../../compat-apps.md)). 10 nov., Linux: 809 → 556
  (1641 sem os frameworks do bundle) ([postico-whatsapp-pendencias.md](../../postico-whatsapp-pendencias.md)). 21 nov.,
  corpus: 1671 distintos (`ricardo` 1373, `natalia` 220, `isabela` 25, `eduardo` 21, `fabio` 19, `fernanda` 8,
  `patricia` 3, `larissa` 2), com o artefato de disco descrito no Claude.
- **Executado**: 7 nov., host Windows (`machotest`, `MACHOTEST_TOLERANT`): 33 → 32 imagens, SQLite 3.54.1, o log do
  próprio app até o `app-group-preparer`, um laço no `props-store`, heap corrompido numa das rodadas, data em 1970
  ([compat-apps.md](../../compat-apps.md)). 22 nov., QEMU/TCG no Mac: o executável de 469 MB carrega, mas o app não chega
  à janela (`657e3b07`).
- **Stub**: CallKit (12 símbolos), CoreTelephony (15), CoreLocation (8) e BackgroundTasks (4) guardam estado local,
  testados no host por `waframeworks_hosttest.c` ([wa-frameworks.md](../../wa-frameworks.md)). Em 10 nov., dos símbolos
  de formatação, 17 tinham miolo e 187 eram vazios; 136 eram SwiftUI.
- **Não testado**: pareamento por QR code, mensagens, chamadas.

### Setapp

- **Versão**: 4.0.0 (165), 338 Mach-O universais, sem `LC_ENCRYPTION_INFO`, Sparkle 2.6.4 ([compat-setapp.md](../../compat-setapp.md)).
- **Medido**, 10 nov.: 992 imagens x86_64, 261783 imports, 7378 sem implementação, 802 distintos (sistema 566, dos
  quais 418 Swift de overlays; Swift 236; libc++ 0; unwind 0). Por imagem: Setapp 139, SetappHTTPSServer 133,
  SetappAgent 103. Em 11 nov. entrou o Combine, sem número novo.
- **Executado**: 22 nov., QEMU/TCG no Mac: falha de segmentação, depois de subir o limite de 96 para 256 imagens por
  processo (`657e3b07`).
- **Stub ou parcial**: o Setapp sobe os helpers com `/bin/launchctl load` por `NSTask`, com plists binários. O
  launchd e o `SMJob*` existem, testados no host por `launchjobtest` e `smjobtest`. O `SMJobBless` falha.
- **Não testado**: login (é no navegador, com código por e-mail), instalar um app pelo catálogo.

## Linha de comando

### Codex CLI

- **Versão**: 0.167.0. Os testes de 7–10 nov. usaram o binário x86_64. O `apps.img` leva o aarch64.
- **Medido**, 10 nov.: 630 imports, 0 distintos ausentes, com o libSystem de 6975 exports; as 13 bibliotecas do
  sistema `[ok]` ([compat-apps.md](../../compat-apps.md)). O histórico foi 271 → 90 → 0.
- **Executado**:
  - QEMU (1,5 GB, `stage-codex-cli.ps1`): `codex --version` imprime `codex-cli 0.167.0` (código 0) e `codex login status`
    imprime `Not logged in`. `codex login --device-auth` negocia TLS 1.3 com `auth.openai.com` e recebe o código
    ([compat-apps.md](../../compat-apps.md)).
  - 10 nov., host: `codex-cli-harness.sh` passa as 13 linhas (`codex-cli-harness: tudo ok`). A `main` antiga falha 6 de
    6 ([compat-codex-cli.md](../../compat-codex-cli.md)). No mesmo período passaram TLS 16/16, TCP 16/16, XPC 24/24 e
    `sectest` 26/26.
- **Não testado**: login concluído, uma sessão de agente com o servidor, o binário aarch64 (estava no `apps.img`
  de 22 nov. sem resultado registrado).

### Claude Code CLI

- **Versão**: 2.1.311, executável Bun de 274 MB ([compat-apps.md](../../compat-apps.md)).
- **Medido**: 356 ausentes (`libicucore` 184, `libSystem` 87, libc++ 82). O `libicucore` real do disco (721 imports)
  tem 0 ausentes.
- **Executado**:
  - 7 nov.: `--version` em WHPX e em TCG. `--help` só em TCG.
  - 8 nov., TCG: `claude -p oi` responde "Not logged in · Please run /login" com código 1, em cerca de 30 s. O modo
    interativo, por PtyRun, mostra a tela de boas-vindas, a escolha de tema e "Select login method". SIGWINCH funciona e
    SIGINT sai com 130.
  - Instável: SIGSEGV intermitente em 3 de cerca de 12 rodadas com 4 CPUs. O Bun exige AVX (no TCG do Mac, use
    `qemu-mac.sh --compat`). O `__TEXT` fica em `0x400001000000`.
- **Não testado**: login, uma conversa.

## Ferramentas de desenvolvimento dentro do mOS

- **Homebrew**: 7 nov., QEMU/WHPX: `brew install tree` e `brew install jq`, com o `portable-ruby` 4.0.9
  ([porte-brew.md](../../porte-brew.md)).
- **git**: compilado por `build-git.sh` (27 MiB, contra 619 MiB do bottle) e testado por `test-git-image.sh`
  ([pendencias-apps-agentes.md](../../pendencias-apps-agentes.md), 10 nov.).
- **zig**: 8 nov., QEMU/WHPX, 3 GB, 4 CPUs: o zig 0.17.1 dentro do mOS gera o libSystem (112 fontes mais a libunwind) e o
  kernel (164 fontes) byte a byte iguais aos do host ([auto-hospedagem.md](../../auto-hospedagem.md)).
- **bash**: 5.3, usado no terminal integrado do VS Code (7 nov.).

## Fora do alcance ou sem pacote

- **Usage for Claude & ChatGPT**: só na Mac App Store (id 6755173244, 31,4 MB), cifrado com FairPlay. Fica fora
  ([compat-apps.md](../../compat-apps.md), 10 nov.).
- **Usagebar**: pago (US$ 9). Não há pacote para medir ([compat-open-usage.md](../../compat-open-usage.md)).
- **ChatGPT Classic**: só arm64, não aberto (ver acima).

## Tabela-resumo

| App | medido | executado (onde, quando) | não testado |
|---|---|---|---|
| VS Code | 3 distintos (1.146.0, 21 nov.); 117 com `--disco` (1.145.2, 10 nov.) | WHPX: workbench e terminal (6–8 nov.); host Linux: janela (10 nov.); TCG Mac: SIGTRAP (22 nov.) | login, extensões |
| Cursor | 2 distintos (3.30.14, 21 nov.) | WHPX 3.29.9: login e Extension Host (7–8 nov.); host Linux: janela (10 nov.) | login, 3.29.15+ na VM |
| Slack | 2 sem impl. (4.53.287, 10 e 21 nov.) | WHPX 4.53.280: boas-vindas e Sign In (7 nov.); host: menus/sinal 5 (10 nov.) | login, 4.53.287 na VM |
| Claude (desktop) | 551 distintos (5.11492.5, 21 nov., com artefato) | WHPX: Sign In e Google (7 nov.); TCG Mac: proteção geral (22 nov.) | login |
| Grok Bot | 13 sem impl. (0.79.4, 10 nov.) | WHPX 0.79.2: login pt-BR (7–8 nov.); host: sinal 5 (10 nov.) | login, 0.79.4 na VM |
| OpenBot | 844 distintos; 478 com `--disco` (10 nov.) | nenhum registro | tudo além da medição |
| Antigravity | 2 distintos (2.32.1, 21 nov.) | WHPX 2.29.0: Welcome (7–8 nov.) | login, 2.31+ na VM |
| ChatGPT desktop | 476 distintos (26.1111, 21 nov., com artefato) | TCG Mac, arm64: SIGTRAP (22 nov.) | login, conversa |
| Codex desktop 26.623 | 0 (Framework e helpers, 7–8 nov.) | WHPX: Get started e Sign in (7–8 nov.) | login concluído |
| Chrome | ungoogled-chromium 2 (21 nov.) | QEMU no Windows: Launchpad, HTTPS, páginas reais (7 nov.) | Chrome no Mac |
| Postico 2 | 0 (10 nov., Linux) | host Windows: janela (8 nov.); TCG Mac: abre (22 nov.) | conexão ao PostgreSQL |
| WhatsApp | 1671 distintos (21 nov., com artefato); 556 (10 nov.) | host Windows: até o props-store (7 nov.); TCG Mac: sem janela (22 nov.) | QR code, mensagens |
| Setapp | 802 distintos (10 nov.) | TCG Mac: falha de segmentação (22 nov.) | login, instalar app |
| Codex CLI | 0 distintos (10 nov.) | QEMU: `--version`, `login status`, device-auth (7–10 nov.); host: harness 13/13 (10 nov.) | login concluído, aarch64 |
| Claude Code CLI | 356 (7 nov.) | WHPX e TCG: `--version`, `-p`, modo interativo até o login (7–8 nov.) | login |
| Homebrew, git, zig | — | WHPX: `brew install`, zig byte a byte (7–8 nov.) | — |
| Usage for Claude & ChatGPT | — | fora (FairPlay) | — |
| Usagebar | sem pacote | — | — |

## Divergências encontradas

- **Postico**: o [README.md](../../../README.md) diz 139 ausentes e "Não houve VM" × o
  [postico-whatsapp-pendencias.md](../../postico-whatsapp-pendencias.md) (0 em 10 nov., Linux) e o `657e3b07` ("O Postico
  abre", 22 nov.). Seguido: os dois mais recentes.
- **Setapp**: o README diz que não há total de `machocheck` do cliente × o [compat-setapp.md](../../compat-setapp.md)
  (802 distintos em 10 nov.). Seguido: o `compat-setapp.md`.
- **Claude Code CLI**: o README diz "modo interativo e login não testados" × o [compat-apps.md](../../compat-apps.md)
  (modo interativo testado até "Select login method" em 8 nov.). Seguido: o `compat-apps.md`; o login segue não testado.
- **Slack**: o README diz 32 ausentes (4.53.280, 7 nov.) × o [l22-qemu-arm64.md](../../l22-qemu-arm64.md) e o corpus
  (2, versão 4.53.287, 10 e 21 nov.). Seguido: os mais recentes, com a versão anotada.
- **Slack no host em 10 nov.**: o [testes-linux.md](../../testes-linux.md) registra os 6 menus e a espera pelo renderer ×
  o `l22-qemu-arm64.md` registra 7 imagens e o sinal 5. São ensaios diferentes do mesmo dia; os dois ficam registrados.
- **WhatsApp**: o README diz 3105 (7 nov.) × 556 (10 nov., Linux) × 1671 (21 nov., corpus com disco sem WebKit e ICU).
  Os métodos diferem; os três ficam registrados com o método.
- **VS Code**: o README cita 690 (de 6 nov.) × 117 distintos com `--disco` (10 nov.) × 3 (21 nov.). Seguido: o mais
  recente, com os anteriores como histórico.
- **Cursor, Grok Bot e ChatGPT "não executados"**: o `compat-apps.md` de 10 nov. diz que nenhum foi executado × o
  [compat-agentes.md](../../compat-agentes.md) e o [pendencias-apps-agentes.md](../../pendencias-apps-agentes.md) registram
  Cursor 3.29.9, Grok 0.79.2 e o Codex desktop na VM em 7–8 nov. A frase de 10 nov. vale para as versões novas
  (3.29.15, 0.79.3, 26.1103). Seguido: as duas, separadas por versão.
- **ChatGPT desktop**: o `compat-apps.md` de 10 nov. diz que o zip não foi instalado × o `657e3b07` executou o pacote
  arm64 em 22 nov. Seguido: o commit.
- **Open Bot**: o `compat-apps.md` de 10 nov. diz que o "Open Bot" não foi identificado × o
  [compat-open-usage.md](../../compat-open-usage.md) mede o OpenBot 0.66.0 no mesmo dia. Seguido: o `compat-open-usage.md`.
- **Usagebar**: o `compat-apps.md` cita o preço (US$ 9) × o `compat-open-usage.md` diz que não há pacote. Não se
  contradizem: é pago e ninguém mediu.
- **Versões**: o README e o [meta-compat.md](../../meta-compat.md) citam VS Code 1.145.x, Claude 4.23118.x e Cursor
  3.29.x × o manifesto do corpus mediu VS Code 1.146.0, Claude 5.11492.5, Cursor 3.30.14, ChatGPT 26.1111.21308 e
  WhatsApp 26.45.23. Os números desta página levam a versão ao lado.
- **Placar N0–N4**: o `meta-compat.md` aponta `docs/meta-placar.md`, que não existe no repositório. A docstring de
  [tools/meta/placar.py](../../../tools/meta/placar.py) diz que o stage não lista Antigravity, Postico e Setapp × o
  [tools/stage-apps-oficiais.sh](../../../tools/stage-apps-oficiais.sh) já lista os três. Seguido: o script.
