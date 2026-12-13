# Runtime para apps Electron e Chromium

Esta página explica como o mOS roda apps feitos com Electron (VS Code, Slack, Cursor, Claude, Grok Bot, Open Bot) e os
navegadores baseados no Chromium (Google Chrome, Chromium, o Codex desktop). Não existe um "runtime Electron" separado
no mOS. O app traz o próprio `Electron Framework` (o Chromium inteiro mais o Node.js), e o mOS roda esse binário sem
modificação. O que o mOS fornece é o resto do macOS que o Chromium espera encontrar: o carregador Mach-O, as portas
Mach entre processos, o IOSurface e o CoreAnimation, o Keychain, e milhares de funções de sistema.

O estado de cada app (se abre, onde cai) está em [estado-dos-apps.md](estado-dos-apps.md). Esta página cuida do
mecanismo. O carregador, o libSystem como binário e os runtimes ObjC/C++ são de [../compatibilidade/README.md](../compatibilidade/README.md).

Levantado em 13 dez. 2026 no `main` (`fed955d2`). Quase todo o trabalho desta área é de 6 a 10 nov. 2026, feito e
testado no Windows com QEMU/WHPX. Desde 22 nov. o build também sai no macOS, e lá a VM roda em TCG.

## O caminho de um app Electron

```mermaid
flowchart TB
    L["Launch Services / open<br/>kernel/compat/launchsvc.c"] --> M["processo principal<br/>Contents/MacOS/&lt;App&gt;"]
    M -->|"@rpath, carregador Mach-O"| F["Electron Framework<br/>(Chromium + Node.js)"]
    F -->|"posix_spawn"| R["&lt;App&gt; Helper (Renderer)"]
    F -->|"posix_spawn"| G["&lt;App&gt; Helper (GPU)"]
    F -->|"posix_spawn"| P["&lt;App&gt; Helper (Plugin)<br/>pty host, extension host"]
    R & G & P -->|"bootstrap_look_up<br/>MachPortRendezvousServer.&lt;ppid&gt;"| K["portas Mach no kernel<br/>kernel/proc/machipc.c"]
    K --> M
    G -->|"IOSurface por entrada de memória Mach"| C["CALayer / CALayerHost<br/>quartzcore.c, iosurface.c"]
    C -->|"achatado em ARGB, GC_IMAGE"| W["NSWindow do AppKit do mOS<br/>window server"]
```

### 1. Carregar

O executável do app liga o `Electron Framework.framework` por `@rpath` (no Chrome e no Codex, o executável faz
`dlopen` do framework e pula para `ChromeMain`). O carregador está em [kernel/compat/macho.c](../../../kernel/compat/macho.c)
e é documentado em [../compatibilidade/README.md](../compatibilidade/README.md). Três detalhes dele importam para o
Chromium:

- **Imagens grandes.** O `Electron Framework` tem cerca de 215 MiB e o `Chromium Framework` cerca de 307 MiB
  ([navegador-chromium.md](../../navegador-chromium.md)). Imagens a partir de 16 MiB são montadas direto nas páginas do
  processo, sem uma cópia contígua no kernel.
- **`__TEXT` compartilhado entre processos (`tcache`).** O processo principal e os helpers carregam o mesmo framework em
  endereços diferentes. Quando nenhuma página do `__TEXT` tem chained fixups, a primeira montagem guarda essas páginas
  em cópia-na-escrita e as seguintes as reaproveitam. Medido em 7 nov. numa VM de 2 GiB: com o Slack aberto, a memória
  livre foi de 433 para 841 MiB.
- **Limites.** Desde 22 nov. (commit `657e3b07`) o kernel aceita executáveis de até 1 GiB na memória e até 256 imagens
  por processo.

### 2. Processos auxiliares e IPC Mach

O Electron abre os helpers `<App> Helper (GPU|Renderer|Plugin).app` com `posix_spawn`. Cada helper procura o serviço
`com.<bundle>.MachPortRendezvousServer.<ppid>` no bootstrap e troca `mach_msg` com o processo principal para receber as
portas dele. Os utility processes do VS Code (shared process, pty host, file watcher, extension host) usam o helper
`(Plugin)`.

- **Kernel:** [kernel/proc/machipc.c](../../../kernel/proc/machipc.c) tem as portas Mach entre processos: espaço de
  nomes por processo, `mach_msg` com descritores de porta e memória out-of-line, trailer com `audit_token` (o
  rendezvous lê o pid de quem enviou), bootstrap global, entradas de memória compartilhada (`mach_make_memory_entry_64`,
  `mach_vm_map`) e herança da porta de bootstrap no `posix_spawn`/`fork`. Syscalls 80 a 95.
- **libSystem:** [userland/libsystem/mach.c](../../../userland/libsystem/mach.c) delega `mach_msg`, `mach_port_*` e
  `bootstrap_*` a essas syscalls. O servidor do rendezvous escuta com `DISPATCH_SOURCE_TYPE_MACH_RECV`, e a fonte
  `DISPATCH_SOURCE_TYPE_PROC` avisa quando um filho morre antes do rendezvous
  ([userland/libsystem/dispatch.c](../../../userland/libsystem/dispatch.c)).
- **Teste:** `userland/machtest.c` (programa nativo) imprime `machtest: PASS` no QEMU: rendezvous entre processos,
  mensagem complexa e memória compartilhada ([porte-vscode.md](../../porte-vscode.md), seção "IPC Mach").

### 3. Sandbox

O mOS não restringe nada. As funções do Seatbelt em [userland/libsystem/darwin.c](../../../userland/libsystem/darwin.c)
aceitam o perfil e lembram que um foi aplicado:

| Função | O que devolve |
|---|---|
| `sandbox_init`, `sandbox_init_with_parameters`, `sandbox_apply` | 0 (sucesso), marcam "aplicado" |
| `sandbox_create_params`, `sandbox_compile_string` | uma struct `sandbox_profile` real com um bytecode marcador. Antes era uma struct de 8 bytes, e o Chrome lia o campo `size` da memória vizinha |
| `sandbox_check(pid, NULL, 0)` | "sim, em sandbox" depois de um perfil aplicado, ou num helper com `--type=` sem `--no-sandbox`, porque o renderer faz `CHECK` disso |
| operações específicas | permitidas |

O VS Code acrescenta `--no-sandbox` e `--disable-gpu-sandbox` sozinho (`src/mainImpl.ts`). Os outros apps Electron
sandboxam os renderers por padrão, e por isso as funções acima precisam responder "sucesso" ([compat-apps.md](../../compat-apps.md)).

### 4. GPU e composição

O mOS não tem GPU para o Chromium. `MTLCreateSystemDefaultDevice` devolve `nil` e `CGLChoosePixelFormat` devolve erro
([userland/libsystem/corevideo.c](../../../userland/libsystem/corevideo.c)), e o Chromium cai para composição por
software. Sem flags, o processo de GPU do Chrome sobe e sai cinco vezes ("Exiting GPU process due to errors during
initialization") antes de o navegador compor por software. Custa cerca de 10 s na partida e deixa a página sem WebGL
([porte-chrome.md](../../porte-chrome.md), 7 nov.).

O quadro do compositor chega à janela assim (detalhes em [porte-vscode.md](../../porte-vscode.md), seção
"CoreAnimation e IOSurface"):

- [userland/libsystem/iosurface.c](../../../userland/libsystem/iosurface.c): `IOSurface` com cabeçalho e pixels.
  `IOSurfaceCreateMachPort` cria uma entrada de memória Mach, e `IOSurfaceLookupFromMachPort` no outro processo mapeia
  os **mesmos** pixels.
- [userland/libsystem/quartzcore.c](../../../userland/libsystem/quartzcore.c): `CALayer`, `CALayerHost` e `CAContext`.
  A árvore de layers de uma `NSView` é achatada num buffer ARGB e vai ao window server em faixas `GC_IMAGE`. Entre
  processos, o dono publica a árvore achatada (`MACH_VM_CA_PUBLISH`) e o host a desenha. Não há animação de layer.
- [userland/libsystem/corevideo.c](../../../userland/libsystem/corevideo.c): `CVDisplayLink` numa thread a 60 Hz.

Teste: `userland/testes/CamadaIOSurface` no QEMU (captura `docs/img-camada-iosurface.png`, 6 nov.).

O Chromium que serve de motor ao Horizonte recebe `--no-sandbox --in-process-gpu --disable-gpu --no-first-run
--no-default-browser-check --disable-component-update --disable-features=SpareRendererForSitePerProcess`, pela tabela `default_args` de
[kernel/apps/registry.c](../../../kernel/apps/registry.c). Os apps Electron não recebem argumento nenhum por padrão.
O arquivo `/Sistema/Biblioteca/Preferencias/com.mos.argumentos.cfg` (gravado por `stage-electron.ps1 -ArgumentosApp`)
acrescenta argumentos por `CFBundleIdentifier`.

### 5. Fuses e integridade do `app.asar`

O Electron grava os fuses como um fio de `'0'`/`'1'` logo depois da marca `dL7pKGdnNz796PbbjQWNKmHXBZaB9tsX` no
`Electron Framework`, na ordem RunAsNode, CookieEncryption, NODE_OPTIONS, Inspect, AsarIntegrity, OnlyLoadAppFromAsar,
V8Snapshot, FileProtocol, WasmTrap. A tabela medida em 6 nov. está em [compat-apps.md](../../compat-apps.md):

| App | Fuses | O que o mOS precisa atender |
|---|---|---|
| VS Code, Cursor | `101100011` | nada de especial: sem integridade de asar e sem cookies cifrados |
| Claude, Grok Bot | `010011011` | integridade do asar, cookies cifrados, só carrega de `app.asar` |
| Slack | `010011001` | idem |

O mOS não lê nem muda os fuses. Ele só faz as APIs que eles exigem responderem como no macOS:

- **AsarIntegrity.** O Electron lê `ElectronAsarIntegrity` do `Info.plist` do **app de fora** com
  `objectForInfoDictionaryKey:`. É um dicionário `Resources/app.asar → {algorithm = SHA256, hash}`. Sem ele, ou com hash
  diferente, dá `LOG(FATAL)`. Dois pontos em [userland/libsystem/foundation.c](../../../userland/libsystem/foundation.c):
  - `b_outer_info`: o helper (`Code Helper.app`, dentro de `Contents/Frameworks`) não traz a chave, então o `NSBundle`
    sobe pelas pastas até achar o `Info.plist` do `.app` de fora e procura a chave lá.
  - `compare:options:`: o Electron 44 ordena as chaves do dicionário com `NSLiteralSearch` antes de conferir o SHA-256.
    Com o comparador `nil` de antes, o heapsort trocava as chaves, o hash mudava e o app caía com "Failed to get
    integrity for validatable asar archive".
- **CookieEncryption.** Na partida, o app busca a chave "&lt;App&gt; Safe Storage" no Keychain. O Keychain de senhas é
  real e fica num arquivo cifrado em `$HOME/Library/Keychains/mos-keychain.txt`
  ([userland/libsystem/security.c](../../../userland/libsystem/security.c), assunto de [rede-e-seguranca.md](rede-e-seguranca.md)).
- **Assinatura de código.** Todo código é "não assinado" (`errSecCSUnsigned`). O rendezvous Mach só valida o par, não
  bloqueia.

## O que cada arquivo do libSystem faz

Os arquivos abaixo foram escritos a partir do relatório do `tools/machocheck.c` de cada app: cada um fecha os imports
que um app pedia e o mOS não tinha. Os nomes dizem qual app motivou o arquivo, mas o código vale para qualquer
processo.

| Arquivo | Linhas | Primeiro commit | O que faz |
|---|---:|---|---|
| [electron_compat.c](../../../userland/libsystem/electron_compat.c) | 546 | 7 nov. | Métodos de Foundation/AppKit que o Electron chama: KVC com validação (o Mantle do Squirrel, o autoUpdater, valida cada chave), `performSelector:afterDelay:` e o cancelamento, `-[NSApplication postEvent:atStart:]` (só acorda o run loop), `NSURL getResourceValue:`... |
| [vscode_libc.c](../../../userland/libsystem/vscode_libc.c) | 923 | 7 nov. | 186 símbolos do `libSystem.B.dylib`. Onde o mOS não tem o recurso (exceções Mach por thread, suspender threads alheias, fileports), devolve o erro de um ambiente restrito, que o Chromium já trata |
| [vscode_frameworks.c](../../../userland/libsystem/vscode_frameworks.c) | 611 | 7 nov. | AX, impressão (PM), HID/IOKit, energia, CG de janelas e captura, Carbon/HIToolbox, Apple Events, SystemConfiguration, Keychain antigo. Responde como um Mac sem permissão de acessibilidade, sem impressora, na tomada, com teclado ABNT2 |
| [vscode_media.c](../../../userland/libsystem/vscode_media.c) | 1.311 | 7 nov. | vDSP de verdade (o WebAudio usa FFT e biquad), CMTime, VideoToolbox H.264 por software, CUPS sem impressora, GSS/Kerberos sem credencial, UTType, ServiceManagement |
| [vscode_fwclasses.c](../../../userland/libsystem/vscode_fwclasses.c) | 212 | 7 nov. | 95 classes de frameworks que o mOS não tem (AVFoundation, UserNotifications, WebKit, Bluetooth, CoreML...), na superclasse certa, para o app poder subclassificar. Mensagem sem implementação devolve `nil`/0. As de WebKit cedem ao [WebKit.framework](webkit.md) quando ele carrega |
| [vscode_cf.c](../../../userland/libsystem/vscode_cf.c) | 614 | 7 nov. | CoreFoundation: locale, CFSet, CFCharacterSet, CFBinaryHeap, CFString em UTF-16, os singletons `@[]`/`@{}` |
| `vscode_consts.c`, `vscode_consts2.c` | 458 | 7 nov. | Constantes CFString/NSString de AppKit, CF, SystemConfiguration, CG, HIToolbox, Security e LaunchServices, geradas por script |
| [chrome.c](../../../userland/libsystem/chrome.c) | 368 | 6 nov. | O que só o Google Chrome pede, mais as classes privadas `_NSServiceEntry` e `_NSServicesMenuUpdater` do swizzle do menu Serviços. Regra: recurso ausente devolve o erro documentado, nunca 0 |
| [slack_frameworks.c](../../../userland/libsystem/slack_frameworks.c) | 438 | 7 nov. | O que o Slack importava: CFPreferences por domínio, CFFileSecurity, UTTypeConformsTo, SMAppService (em memória), CoreSpotlight (índice local em memória), `NSHapticFeedbackManager` (nada vibra), `CGEventPost` de teclado |
| [openbot_cm.c](../../../userland/libsystem/openbot_cm.c), [openbot_vt.c](../../../userland/libsystem/openbot_vt.c), [openbot_audiotap.c](../../../userland/libsystem/openbot_audiotap.c), [openbot_libc.c](../../../userland/libsystem/openbot_libc.c), [openbot_swift.c](../../../userland/libsystem/openbot_swift.c), `openbot_gap.c` | 1.714 | 10 nov. | O que o Open Bot (e os módulos nativos dele, como o onnxruntime e o cua-driver) importa: CoreMedia com bytes e timing guardados, sessões do VideoToolbox, o tap de áudio do processo, nomes pequenos da libc, as partes de `libswiftDispatch` e `libswift_Concurrency` sobre o dispatch, e stubs que devolvem 0 |

`cursor_core.c` **não** é do app Cursor: são as imagens 32×32 das formas de `NSCursor` que o window server não desenha.

## Portes e o que foi medido

### VS Code

[porte-vscode.md](../../porte-vscode.md) registra o porte do VS Code 1.145.2 (x64), passo a passo. Os marcos com registro:

- 6 nov. 2026, 20:31: a `ElectronNSWindow` do VS Code aparece na tela (QEMU), ainda sem o workbench.
- 7 nov.: terminal integrado no QEMU com WHPX (`tools\vscode-teste.ps1 -ComBash`). O `bash -l` abre num
  pseudoterminal ([kernel/proc/pty.c](../../../kernel/proc/pty.c)), `ls /` lista a raiz e `^C` interrompe um `sleep`.
  A JetBrains Mono passou a fazer o papel do Menlo, porque o xterm.js mede a célula pela letra W.
- 8 nov.: [auto-hospedagem.md](../../auto-hospedagem.md) dá o VS Code com terminal integrado como funcionando no mOS. No
  mesmo dia, dentro de uma VM QEMU/WHPX com 3 GB e 4 CPUs, o zig 0.17.1 para macOS gerou o libSystem (112 fontes +
  libunwind) e o kernel (164 fontes) byte a byte iguais aos gerados no Windows. Isso é o zig rodando no mOS, não o
  VS Code compilando.
- 22 nov. (commit `657e3b07`): com o build feito no macOS e os apps abertos pelo `/usr/bin/open` a partir do
  `build/apps.img`, a mensagem do commit diz "ChatGPT e VS Code caem com SIGTRAP, Claude com proteção geral, Setapp com
  falha de segmentação". Não achei um registro posterior de abertura do VS Code.

As duas medições não são da mesma configuração: a de 7–8 nov. usou o build do Windows, imagens montadas por
`stage-vscode.ps1`/`vscode-teste.ps1` e WHPX; a de 22 nov. usou o build do macOS, o `apps.img` e TCG. Não há registro
que diga qual diferença causou a queda.

### Google Chrome e Chromium

[porte-chrome.md](../../porte-chrome.md) é o porte do Chrome 157.0.8103.39 (x64). O `.dmg` abre com o leitor de DMG do
próprio mOS (HFS+ com chunks LZMA). As seis capturas, todas de 7 nov. 2026, em 1440×900 no QEMU:

| Captura | Seção do porte | O que mostra |
|---|---|---|
| [img-chrome-nova-guia.png](../../img-chrome-nova-guia.png) | "A janela desenha" (8h) | a Nova Guia inteira, com `--no-sandbox --in-process-gpu --disable-gpu --no-first-run` |
| [img-chrome-https.png](../../img-chrome-https.png) | "Navega, digita, abas e HTTPS" (9h45) | `https://example.com` carregado com o TLS do BoringSSL do Chrome |
| [img-chrome-pagina-local.png](../../img-chrome-pagina-local.png) | mesma seção | uma página `file://` com acentos, flexbox, gradiente, SVG, `<canvas>`, tabela e JS |
| [img-chrome-wikipedia.png](../../img-chrome-wikipedia.png) | "Sem flags, aberto pelo Launchpad" (tarde) | `pt.wikipedia.org` sem nenhuma flag e sem o modo experimental do carregador |
| [img-chrome-escritas.png](../../img-chrome-escritas.png) | "Árabe, hebraico e CJK" (15h30) | uma página local com árabe, hebraico, chinês, japonês e coreano, com as fontes Noto |
| [img-chrome-example-com.png](../../img-chrome-example-com.png) | mesma seção | `example.com` com árabe e chinês junto do latim, o caso que antes saía em caixinhas |

O Chromium de código aberto (snapshot 1717346, o mesmo código do Chrome 157) virou o motor do Horizonte em 7 nov.
([navegador-chromium.md](../../navegador-chromium.md)). Ele mora em `/Sistema/Biblioteca/Horizonte/Chromium.app`, fora
de `/Aplicativos`, e o Dock e a barra de menus mostram as janelas dele como do Horizonte. As rodadas 6 a 9 desse doc
(WHPX, 2 núcleos, 2048 a 2304 MB) mostram o login do Slack aberto no motor e o volta `slack://` entregue ao Slack. Mostram
também o limite de memória: três abas da página do Slack não couberam em 2048 MB.

O Codex desktop usa o layout do Chrome (framework em `Versions/<versão>`, helpers dentro dele) e entra pelo
`stage-chromeapp.ps1`.

## Montar uma imagem de teste

Os scripts de staging só existem em PowerShell e copiam o app para uma imagem de teste. A VM guarda o sistema de
arquivos inteiro na RAM, então cada script copia só o necessário (a fatia x86_64, as traduções en e pt_BR, e do
`Resources` só o `app.asar`).

| Script | Para quê |
|---|---|
| [tools/stage-vscode.ps1](../../../tools/stage-vscode.ps1) | o VS Code; também liga o `dyld-experimental` (funções ausentes viram stubs que encerram dizendo o nome) |
| [tools/stage-electron.ps1](../../../tools/stage-electron.ps1) | qualquer app Electron (Slack, Cursor...). `-CaLog` registra cada IOSurface e quadro composto no serial; `-SubstituirApp` troca o `Resources/app` por um teste (`tools/testdata/electron-wcv`); `-MotorHorizonte` põe o Chromium como motor; `-ArgumentosApp` grava o `com.mos.argumentos.cfg` |
| [tools/stage-chrome.ps1](../../../tools/stage-chrome.ps1) | o Google Chrome (`-KernelTeste` sobe o limite de arquivo carregado no boot para 512 MiB) |
| [tools/stage-chromeapp.ps1](../../../tools/stage-chromeapp.ps1) | apps com o layout do Chrome, como o Codex desktop |
| [tools/stage-chromium.ps1](../../../tools/stage-chromium.ps1) | baixa o Chromium, confere o SHA-256 e monta o motor do Horizonte (348,5 MiB) |

No macOS e no Linux o caminho é outro: o `tools/build-apps-img.sh` gera o `build/apps.img`, um segundo disco que
aparece em `/Volumes/MOS-APPS/Aplicativos`, e o `tools/qemu-mac.sh` o liga sozinho. Os passos para testar um app estão
em [como-testar-um-app.md](como-testar-um-app.md).

## Apps de linha de comando: Homebrew

O Homebrew não é Electron, mas usa a mesma base (`fork`/`execve`, pipes, TLS, `posix_spawn`) e foi portado junto
([porte-brew.md](../../porte-brew.md)). Em 7 nov. 2026, no QEMU com WHPX, rodaram com código 0: `brew --version`,
`brew config`, `brew install tree`, `brew install jq` (com a dependência `oniguruma`), `brew list` e
`brew uninstall`. Para isso o `tools/stage-brew.ps1` cria um `sw_vers`, um `sysctl`, um `pkgutil`, um `xcode-select` e
"Command Line Tools" de mentira, porque o brew os exige mesmo para bottles. Só fórmulas que ainda têm bottle Intel
`.sonoma` instalam assim. O bash 5.3, os coreutils, o git e o curl vêm de bottles Intel antigos.

## O que falta

- **GPU.** Não há WebGL nem aceleração. O ANGLE não tenta o Vulkan/SwiftShader que vem no bundle
  ([porte-chrome.md](../../porte-chrome.md)).
- **Sandbox de verdade.** Hoje o perfil é aceito e não restringe nada. O caminho sem `--no-sandbox` só foi testado no
  Chrome.
- **Memória.** Um app Electron com o motor do Horizonte precisou de 2304 MB na VM; páginas pesadas em várias abas
  esgotam 2048 MB ([navegador-chromium.md](../../navegador-chromium.md)).
- **Quedas de 22 nov.** As quedas que o commit `657e3b07` registra no build do macOS não têm causa descrita.
- **Diagnóstico.** O relatório de um `CHECK` do Chromium cai sempre em `Chromium Framework+0x838290a`, provavelmente
  porque o `backtrace()` do libSystem devolve 0 quadros, e a mensagem do `CHECK` não chega ao log.

## Divergências encontradas

- **[auto-hospedagem.md](../../auto-hospedagem.md) (8 nov.)** diz que o VS Code com terminal funciona no mOS. O commit
  `657e3b07` (22 nov.) diz que o VS Code cai com SIGTRAP ao abrir pelo `apps.img` no build do macOS. Os dois registros
  são de configurações diferentes e nenhum doc diz se a queda vale também para o build do Windows.
- **[porte-chrome.md](../../porte-chrome.md)** ainda abre com a tabela de 6 nov. ("bloqueio atual: o `dlopen` devolve
  NULL") e termina com "Próximo passo: `dlopen` em tempo de execução". O próprio doc, nas seções de 7 nov., mostra o
  `dlopen` funcionando e o Chrome navegando.
- **[porte-vscode.md](../../porte-vscode.md)** abre com "Onde estamos (6 nov. 2026)" e o veredito "para na primeira
  chamada a uma das 2076 funções ausentes". As seções seguintes (7 nov.) já descrevem o terminal integrado funcionando.
  Leia o doc de baixo para cima nas seções datadas.
