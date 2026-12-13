# APIs legadas e retrocompatibilidade

Este arquivo cobre as APIs obsoletas que o mOS mantém por causa dos apps antigos: Carbon, CarbonCore, Apple Events e OSA, CSSM, DirectoryService, launchd e InputMethodKit. Cobre também como o sistema trata um binário feito para um macOS antigo ou para um macOS mais novo do que o que ele anuncia.

O carregador Mach-O, o libSystem como binário, os runtimes ObjC, Swift e C++ e a interface XNU estão em [../compatibilidade/README.md](../compatibilidade/README.md). A parte do carregador que trata de versões tem página própria em [../compatibilidade/versoes-e-retrocompatibilidade.md](../compatibilidade/versoes-e-retrocompatibilidade.md). Apps ARM64 passam pelo tradutor: [../tradutor/README.md](../tradutor/README.md). O NSOpenGL e a CGL estão em [metal-e-opengl.md](metal-e-opengl.md). O Keychain, o SecTrust e a assinatura de código estão em [rede-e-seguranca.md](rede-e-seguranca.md).

## Como ler

- **Implementado**: o arquivo e o que ele faz de fato.
- **Stub**: o que a função devolve quando o recurso não existe no mOS.
- **Teste**: o placar e de onde ele vem. As fontes são de três tipos:
  - **R**: rodado por quem escreveu este manual em 2026-12-13, no host macOS arm64 com Apple clang 21.0.0, na árvore `0dd748d2`. A saída ficou em `/private/tmp/claude-501/s/964979236529/scratchpad/frameworks/carbon/`. É teste de host, não a VM. Quando o teste precisou de ajuste para rodar no macOS, o ajuste está descrito e o arquivo do repositório não foi mudado.
  - **commit** ou **doc**: o placar registrado numa mensagem de commit ou num documento antigo, citado.
  - **build.sh**: o teste roda dentro do [tools/build.sh](../../../tools/build.sh).
- Linhas contadas com `wc -l` em 2026-12-13. As datas vêm de `git log --date=short`.
- Nenhuma dessas APIs foi exercitada por um app de terceiros na VM com registro. Onde não houver teste, a linha diz.

## Resumo

| Área | Código | Estado | Teste |
|---|---|---|---|
| Carbon Event Manager e HIShape | [carbon_events.c](../../../userland/libsystem/carbon_events.c), [carbon_shape.c](../../../userland/libsystem/carbon_shape.c), [carbon_core.c](../../../userland/libsystem/carbon_core.c) | Real: eventos com parâmetros, tratadores, fila, laço, atalhos | [carbon_host.c](../../../userland/tests-appkit/carbon_host.c) 31/31 (R) |
| HIToolbox avulso (Pasteboard, TIS, Process Manager, HITheme) | [appkit_carbon.c](../../../userland/libsystem/appkit_carbon.c), [appkit_carbon2.c](../../../userland/libsystem/appkit_carbon2.c) | Real, por cima do AppKit do mOS | não há |
| Window, Menu e Control Manager, HIView, Navigation Services | — | Não existe | — |
| QuickDraw, ATSUI, Font Manager | — | Não existe | — |
| File Manager (FSRef) | [filemgr.c](../../../userland/libsystem/filemgr.c), [cs_ls_legacy.c](../../../userland/libsystem/cs_ls_legacy.c) | Real, sobre o VFS | [filemgr_test.sh](../../../tools/filemgr_test.sh) 91/0 (R, com ajuste de link) |
| Resource Manager | [resmgr.c](../../../userland/libsystem/resmgr.c) | Real: lê e grava o formato do Mac | [carbon-legacy-hosttest.py](../../../tools/carbon-legacy-hosttest.py) ok (R, com ajustes) |
| Component Manager | [component.c](../../../userland/libsystem/component.c) | Real; as unidades de áudio são componentes | o mesmo |
| Multiprocessing Services | [mpservices.c](../../../userland/libsystem/mpservices.c) | Real, sobre pthreads | o mesmo |
| CoreServices antigo (UCCollator, TEC, Memory Manager, Gestalt, Script Manager) | [cs_legacy.c](../../../userland/libsystem/cs_legacy.c), [cs_legacy_core.inc](../../../userland/libsystem/cs_legacy_core.inc) | Real; o Script Manager só conhece o romano | [cs-legacy-hosttest.sh](../../../tools/cs-legacy-hosttest.sh) 24/24 (commit `d2f5a873`, Linux) |
| Dictionary Services | [dcs.c](../../../userland/libsystem/dcs.c) | Real, pelo Wikcionário (precisa de rede) | não há |
| Apple Events | [appleevents.c](../../../userland/libsystem/appleevents.c), [ae_core.inc](../../../userland/libsystem/ae_core.inc), [ae_capi.inc](../../../userland/libsystem/ae_capi.inc), [ae_build.inc](../../../userland/libsystem/ae_build.inc) | Real, entre processos, com o portão do TCC | [astest.c](../../../tools/astest.c) 142/142 (R) |
| AppleScript e `osascript` | [applescript.c](../../../userland/libsystem/applescript.c), [as_interp.inc](../../../userland/libsystem/as_interp.inc) | Interpretador próprio de um subconjunto | `astest.c` (acima), [osascripttest.sh](../../../tools/osascripttest.sh) 18/18 (R) |
| OSA e OSAKit | [carbon_osa.c](../../../userland/libsystem/carbon_osa.c), [fw_small.c](../../../userland/libsystem/fw_small.c) | Real sobre o NSAppleScript; `.scpt` binário não é lido | não há |
| ScriptingBridge | [agentes_classes.c](../../../userland/libsystem/agentes_classes.c) | Stub: `SBApplication` existe, `isRunning` = NÃO | não há |
| InputMethodKit | [imk.c](../../../userland/libsystem/imk.c) | Real, entre processos por Apple Events privados | não há |
| launchd (liblaunch) | [launchdata.c](../../../userland/libsystem/launchdata.c) | Real: `launch_data_*`, `CheckIn`, `GetJob`, `vproc_*` | [launchdata_host.c](../../../tools/launchdata_host.c) 14/14 (build.sh; placar do [darwin-bsd-mach.md](../../darwin-bsd-mach.md)) |
| DirectoryService | [dirservice.c](../../../userland/libsystem/dirservice.c) | Real sobre as contas do sistema; o carregador não aceita o framework (ver abaixo) | [dirservice-hosttest.sh](../../../tools/dirservice-hosttest.sh) ok (R, com ajuste) |
| CSSM (CDSA) | [cssm.c](../../../userland/libsystem/cssm.c) | CSP e CL reais; não há TP nem DL | [cssm-hosttest.py](../../../tools/cssm-hosttest.py) 26/26 (commit `fe0cec71`); não rodou aqui |
| Assinatura de código | [security.c](../../../userland/libsystem/security.c), [darwin.c](../../../userland/libsystem/darwin.c) | Tudo "não assinado" | ver [rede-e-seguranca.md](rede-e-seguranca.md) |

O placar de cobertura de nomes de [compat-cobertura.md](../../compat-cobertura.md) diz quanto de cada framework existe como nome exportado. Ele foi gerado em 2026-12-13 contra o SDK do macOS 27.2 e ainda não está no git. Algumas linhas: CarbonCore 246 de 1909, HIToolbox 172 de 1200, AE 80 de 248, OpenScripting 15 de 127, OSAKit 9 de 118, DirectoryService 41 de 112, InputMethodKit 3 de 470, QD 0 de 178, ATSUI 0 de 146, QTKit 1 de 875. Um nome presente não garante que a implementação esteja completa.

## Carbon (HIToolbox)

O Carbon de 64 bits que os apps ainda ligam é quase todo "infraestrutura": eventos, teclado, área de transferência, processos e o desenho dos controles pelo tema. Isso existe. A interface Carbon propriamente dita (janelas, menus e controles criados pelo Carbon) não existe. O `Carbon.framework` está na lista de frameworks que o libSystem substitui (`libsystem_dylib_ok` em [kernel/compat/macho.c](../../../kernel/compat/macho.c)), então um app que o liga não é recusado pelo carregador.

**Carbon Event Manager** ([carbon_events.c](../../../userland/libsystem/carbon_events.c), 394 linhas, 2026-11-17, `dfe2c672`). Antes desse commit, `InstallEventHandler` não guardava nada e `GetEventParameter` sempre falhava. Agora há `EventRef` com parâmetros e tempo, alvos (aplicação, despachante e monitor) com tratadores, `CallNextEventHandler`, `SendEventToEventTarget` com propagação do despachante para a aplicação, a fila principal (`PostEventToQueue`, `ReceiveNextEvent`, `FindSpecificEventInQueue`, `Flush*`), `RunApplicationEventLoop`, `InstallEventLoopTimer` e `RegisterEventHotKey`. O AppKit repassa as teclas do app (`cx_carbon_key`). Um atalho registrado vira `kEventHotKeyPressed`/`Released`, e as teclas viram `kEventRawKey*` no alvo do monitor.

- Limite: o atalho global só dispara com o app na frente. O window server ainda não avisa um app de fundo.
- O núcleo sem ObjC ([carbon_core.c](../../../userland/libsystem/carbon_core.c), 277 linhas) tem o teste [carbon_host.c](../../../userland/tests-appkit/carbon_host.c). O commit `dfe2c672` registrou 22/22 e o `a5729869`, 31/31 (o segundo inclui os ícones `.icns`). Rodado de novo para este manual: **31/31** (R).

**HIShape** ([carbon_shape.c](../../../userland/libsystem/carbon_shape.c), 133 linhas): região como lista de retângulos disjuntos, imutável ou mutável, com união, interseção, diferença, xor, deslocamento, inset, teste de ponto, enumeração e caminho num `CGContext`. `HIShapeRef` é um objeto CF.

**O resto do HIToolbox e do ApplicationServices** ([appkit_carbon.c](../../../userland/libsystem/appkit_carbon.c), 611 linhas, e [appkit_carbon2.c](../../../userland/libsystem/appkit_carbon2.c), 666 linhas, 2026-11-16 e 2026-11-17). Entraram pelo corpus (Firefox, Krita, MuseScore, OBS, LibreOffice, iTerm2, alt-tab):

- Pasteboard Manager sobre o `NSPasteboard`, com promessas.
- Text Input Sources: lista, seleção e propriedades das fontes de entrada, inclusive métodos de entrada de terceiros em `/Library/Input Methods` e `~/Library/Input Methods`. A escolha fica em `com.apple.HIToolbox`.
- Process Manager (`GetCurrentProcess`, `GetNextProcess`, `GetFrontProcess`, `SetFrontProcess`, `ProcessInformationCopyDictionary`, `KillProcess`, `LaunchApplication`) sobre o `NSRunningApplication`.
- HITheme: botões, trilhas (rolagem, slider, progresso), abas, molduras, menus, fontes, cores e medidas do tema, desenhados pelo tema do mOS.
- Apple Help (`AHGotoPage`, `AHLookupAnchor`), Internet Config (`ICStart`, `ICGetPref`, `ICMapFilename`), `SetSystemUIMode`, `GetMenuTrackingData`, `HISearchWindowShow` (abre a busca do sistema).
- Impressão Carbon (`PM*`) está em [appkit_print.c](../../../userland/libsystem/appkit_print.c). A CUPS está em [outros-frameworks.md](outros-frameworks.md).

Não há teste para esses dois arquivos.

**O que não existe.** Procurei por nome no `userland/libsystem` em 2026-12-13. `CreateNewWindow`, `ShowWindow`, `GetWindowPort`, `NewMenu`, `SetMenuItemText`, `HIViewCreate`, `HIObjectCreate`, `CreatePushButtonControl`, `CreateStandardAlert`, `CreateNibReference`, `NavCreateGetFileDialog`, `FMGetFontFamilyFromName`, `ATSFontActivateFromFileReference`, `ATSUCreateStyle` e `NewGWorld` não aparecem em nenhum arquivo. Não há QuickDraw: nenhuma função de `QD` está presente, e o placar dá 0 de 178. Um app cuja interface é feita em Carbon não abre a janela dele. Se o símbolo não for weak, a chamada cai no stub do carregador, e o processo sai com 127 e a mensagem `dyld[mOS]: símbolo não implementado` ([libc.c](../../../userland/libsystem/libc.c), `cx_unresolved`).

## CarbonCore e CoreServices antigo

### File Manager (FSRef)

[filemgr.c](../../../userland/libsystem/filemgr.c) (1036 linhas, 2026-11-16, `79d9c27e`) já tem documento próprio, [file-manager-carbon.md](../../file-manager-carbon.md). O código confere com ele:

- O `FSRef` (80 bytes) guarda `"mOSf"`, o fsid do volume e o inode de 64 bits. O inode do mOS não muda com rename nem move, então o `FSRef` acompanha o arquivo como no HFS+.
- O resource fork é o xattr `com.apple.ResourceFork`, e o FinderInfo é o `com.apple.FinderInfo`.
- O `/` do Carbon é o `:` do POSIX, como no HFS+.
- Funcionam o catálogo, os forks, os iteradores e o Folder Manager (`FSFindFolder`).
- O `FSSpec` não existe no x86_64 moderno: os parâmetros dele são zerados. `FSMakeFSSpec` e `FSpMakeFSRef` não estão no libSystem.

[cs_ls_legacy.c](../../../userland/libsystem/cs_ls_legacy.c) (699 linhas, 2026-11-17, `d4d4f4f9`) completa o lado antigo:

- O Launch Services por `FSRef`: `LSGetApplicationForItem`, `LSCopyItemInfoForRef`, `LSOpenFSRef` e o resto do `LSSharedFileList`.
- Aliases: um `AliasHandle` é um registro `"mOSa"` com um bookmark de [bookmark.c](../../../userland/libsystem/bookmark.c), e `FSResolveAliasFile` segue cadeias de alias e links.
- `FSCopyObjectSync`, volumes (`FSGetVolumeInfo`, `FSEjectVolumeSync`), `FNNotify*`, `CSBackup*` e as conversões `UCConvert*`.
- `NewAlias`, da API antiga anterior ao `FSNewAlias`, não existe.

Teste: [filemgr_test.sh](../../../tools/filemgr_test.sh), sobre o VFS real do kernel com ASan e UBSan. O commit e o doc registram 91 verificações. Rodado para este manual: **91 verificações, 0 falha** (R). No macOS o link do script falha, porque `account_home` e `macho_is_macho` são weak no [kernel/lib/vfs.c](../../../kernel/lib/vfs.c) e o ld da Apple não aceita weak indefinido sem `-Wl,-undefined,dynamic_lookup`. A cópia usada aqui só acrescentou essa opção, a pasta temporária e o `cd` para a raiz.

### Resource Manager

[resmgr.c](../../../userland/libsystem/resmgr.c) (595 linhas, 2026-11-18, `8bf880ca`; `GetNextFOND` em `fa9d8c13`).

- Lê e grava o formato do Mac: cabeçalho, dados e mapa com as listas de tipos, de referências e de nomes, tudo big-endian.
- O arquivo pode estar no resource fork (o mesmo xattr do File Manager) ou no data fork, como um `.rsrc`.
- A cadeia de arquivos é a do Mac. O mais novo fica no topo, `GetResource` busca do arquivo atual para baixo e `Get1Resource` só no atual. Cada recurso carregado é um `Handle` do Memory Manager, o mesmo a cada pedido até `ReleaseResource`.
- Escrita: `AddResource`, `ChangedResource`, `RemoveResource`, `SetResInfo`, `SetResAttrs`, `WriteResource` e `UpdateResFile`. `CloseResFile` grava o que mudou. Há também `DetachResourceFile`, `InsertResourceFile`, `SetResourceSize` e `SetResPurge` (`86549192`).
- **Não há arquivo de recursos do sistema.** A cadeia só tem o que o app abriu. Um recurso que um app antigo esperava achar no System (um `STR#` negativo, um `FOND` de fonte do sistema) não é encontrado (`resNotFound`, -192). `GetNextFOND` anda só pelos `FOND` dos arquivos que o app abriu.

### Component Manager

[component.c](../../../userland/libsystem/component.c) (290 linhas, 2026-11-18, `8bf880ca`). A mesma lista guarda dois tipos de componente:

- os que o app registra com `RegisterComponent`. A rotina de entrada recebe Open (-1), Close (-2), CanDo, Version, Register e Target, e o app fala com ela por `CallComponentDispatch`.
- as unidades de áudio do [coreaudio.c](../../../userland/libsystem/coreaudio.c). Como no macOS atual, `OpenAComponent` de uma unidade devolve a `AudioComponentInstance`, que vai direto para `AudioUnitSetProperty`.

O layout de `ComponentParameters` no 64 bits está descrito no topo do arquivo. Não há componentes do sistema além das unidades de áudio. Não existem codecs de QuickTime nem importadores de imagem.

### Multiprocessing Services

[mpservices.c](../../../userland/libsystem/mpservices.c) (438 linhas, 2026-11-18, `8bf880ca`), sobre pthreads.

- Tarefas: no fim, o resultado vai para a fila de aviso.
- Filas de três ponteiros, semáforos com valor máximo, regiões críticas reentrantes e eventos (bits com OR).
- A `Duration` segue a regra do Mac: 0 não espera, `0x7FFFFFFF` espera sempre, um valor positivo são milissegundos e um negativo, microssegundos.
- `MPTerminateTask` pede o cancelamento, que só tem efeito no próximo ponto de cancelamento, e já avisa a fila.
- Um ID inválido dá `kMPInvalidIDErr`.

### Teste dos três: `tools/carbon-legacy-hosttest.py`

O [carbon-legacy-hosttest.py](../../../tools/carbon-legacy-hosttest.py), com [carbon_legacy_host.c](../../../tools/carbon_legacy_host.c), compila `resmgr.c`, `component.c` e `mpservices.c` no host. O Python monta um arquivo de recursos no formato do Mac, o programa C o abre como resource fork, lê, altera, apaga, acrescenta e grava, e um parser independente em Python confere o que foi gravado. Ao todo são 69 `CHECK` no C e 4 no Python:

- Resource Manager: abrir duas vezes dá o mesmo refnum, contagens de tipos e de recursos, mesmo handle a cada `Get1Resource`, nome, atributos, `resNotFound`, escrita, `Detach`/`Insert`, data fork vazio e parâmetro inválido.
- Component Manager: registrar, achar por máscara, abrir, despachar, versão, `ComponentFunctionImplemented`, recusa de `UnregisterComponent` com instância aberta, e uma unidade de áudio vista como componente.
- MP: tarefa com resultado na fila, tempo esgotado em ms e µs, semáforo com máximo, esperador acordado com "apagado", região crítica com 4000 incrementos, peso de tarefa e fila apagada.

Não há registro de placar no repositório: o commit `8bf880ca` só diz que o teste existe, e o script não roda no `tools/build.sh`. **Rodado para este manual em 2026-12-13 (R): `carbon: ok` e `carbon-legacy: ok`.** O script, como está, não roda no macOS, por dois motivos:

1. O Apple clang com `_FORTIFY_SOURCE` transforma `snprintf` em macro, e a declaração própria do `resmgr.c` deixa de compilar. A cópia usada aqui passou `-D_FORTIFY_SOURCE=0`.
2. O `FSRef` falso do [carbon_legacy_host.c](../../../tools/carbon_legacy_host.c) guarda o caminho dentro dos 80 bytes. Com um caminho temporário longo (o do scratchpad tem mais de 80 caracteres), o programa cai com SIGSEGV (código 139). A cópia rodou o binário com caminhos relativos, dentro da pasta temporária.

O arquivo do repositório não foi mudado.

### CoreServices antigo

[cs_legacy.c](../../../userland/libsystem/cs_legacy.c) (2026-11-17, `d2f5a873`; acréscimos em `fa9d8c13` e `8691006d`), com o núcleo sem CF em [cs_legacy_core.inc](../../../userland/libsystem/cs_legacy_core.inc) (304 linhas). O prefixo `cs_` aqui quer dizer CoreServices, não assinatura de código.

- **UTI antigo**: 56 `kUTType*`, `kUTTag*`, `UTGetOSTypeFromString`, `UTTypeCopyAllTagsWithClass`, `UTTypeCopyDeclaration`.
- **UCCollator** e `LocaleRef` sobre a collation da ICU. As opções do Carbon viram força e atributos da ICU, e a chave de collation é a sort key da ICU.
- **Text Encoding Conversion** (`TextToUnicodeInfo`, `UnicodeToTextInfo`, `TEC*`) sobre o `fdn_encoding_core`. O `TextEncoding` do Carbon usa a mesma numeração do `CFStringEncoding`. Um caractere partido entre duas chamadas, uma saída cheia e o fallback são tratados.
- **Memory Manager**: `Handle` e `Ptr` com tamanho e estado, `HLock`, `PtrToHand` e `MemError`.
- **Gestalt**: `sysv`, `sys1`, `sys2`, `sys3` saem do `kern.osproductversion` (14.0). O `sysv` dá `0x1099`, como o macOS faz do 10.10 em diante, e `sys1` dá 14. `ram ` e `lram` vêm do `hw.memsize`. `pclk`, `proc` e `cput` dão `gestaltUndefSelectorErr`.
- **Script Manager** (`fa9d8c13`): `GetScriptManagerVariable` conhece só o script romano. `smVersion` é 7.1, `smEnabled` é 1 e `smRegionCode` vem do locale. `SetScriptManagerVariable` aceita e ignora.
- **`UCGetCharProperty`** (`fa9d8c13`): categoria geral, classe de combinação e categoria bidi pela ICU, convertidas para a numeração `kUCGenlCat*`/`kUCBidiCat*` da Apple (a da ICU é outra).
- `CSCopyMachineName` e `CSCopyUserName`, relógios (`TickCount`, `Microseconds`, `UpTime`), `GetMacOSStatusErrorString` e `IconRef`.

Teste: [cs-legacy-hosttest.sh](../../../tools/cs-legacy-hosttest.sh), com UCCollator, TEC e Memory Manager. O commit `d2f5a873` registrou **24/24** com a ICU do Linux. Ele carrega `libicui18n.so.N` por `dlopen` e não roda no macOS, por isso não rodou aqui. `Gestalt`, o Script Manager e `UCGetCharProperty` não têm teste.

A Identity Services (`CSIdentity*`, [csidentity.c](../../../userland/libsystem/csidentity.c), 2026-11-17) fica sobre as mesmas contas que o DirectoryService usa (ver abaixo).

### Dictionary Services

[dcs.c](../../../userland/libsystem/dcs.c) (199 linhas, 2026-11-17, `b8f0dc6a`). Os dicionários são os do app Dicionário do mOS ([kernel/apps/referencia.c](../../../kernel/apps/referencia.c)): o Wikcionário em português e em inglês, pela API REST dele. Sem rede ou sem verbete, `DCSCopyTextDefinition` devolve NULL, como o macOS quando a palavra não está no dicionário. `DCSGetTermRangeInString` acha a palavra em volta da posição. Não há teste.

## Apple Events, AppleScript e OSA

**Apple Event Manager** ([appleevents.c](../../../userland/libsystem/appleevents.c), 789 linhas, 2026-11-16, `5b185530`). Os descritores, as listas, os registros, as coerções e o formato de fio estão em [ae_core.inc](../../../userland/libsystem/ae_core.inc). A API C (`AEDesc` com o layout da Apple, 12 bytes com `#pragma pack(2)`) está em [ae_capi.inc](../../../userland/libsystem/ae_capi.inc). `AEBuild`, `AEPrint`, `AEStream` e a Object Support Library (`AEResolve`) estão em [ae_build.inc](../../../userland/libsystem/ae_build.inc). O `NSAppleEventDescriptor` usa a mesma árvore de descritores.

- **Entre processos de verdade.** Cada app atende o serviço Mach `com.mos.ae.<CFBundleIdentifier>` e `com.mos.ae.pid.<pid>` a partir de `-[NSApplication finishLaunching]`. O tratador roda no fio principal, como no macOS. O fio é próprio do mOS, porque os dois lados são este libSystem: um Apple Event de um Mac de verdade não chega aqui.
- Sem tratador, valem os padrões do AppKit: `oapp`, `rapp`, `actv`, `quit`, `odoc` e `GURL`.
- Com o alvo fechado, o `AESend` abre o app pelo Launch Services e espera o serviço por até 60 s. A exceção é o `quit`.
- **Automação (TCC)**: mandar evento a outro app pede `kTCCServiceAppleEvents` para o bundle do alvo. O diálogo "“A” gostaria de controlar “B”" abre e o `AESend` espera a resposta. Com `kAENeverInteract`, a resposta é -1744 na hora. Negado, -1743.

**AppleScript** ([applescript.c](../../../userland/libsystem/applescript.c), 907 linhas, e o interpretador [as_interp.inc](../../../userland/libsystem/as_interp.inc), 1735 linhas). O interpretador é próprio e cobre o subconjunto que scripts e apps usam. A lista completa da linguagem está no topo do `as_interp.inc`.

- `tell application "X"` vira Apple Event de verdade.
- `display dialog` e `choose from list` são um `NSAlert`, e `display notification` é o banner da Interface.
- `do shell script` roda `/bin/sh -c`.
- `keystroke` e `key code` são CGEvents e pedem Acessibilidade.
- Fora `activate`, `quit`, `launch`, `run`, `open` e `open location`, os comandos de um `tell` dão -1708 ("não entende"). Não há dicionário de scripting (`.sdef`) dos apps.

**OSA** ([carbon_osa.c](../../../userland/libsystem/carbon_osa.c), 386 linhas, 2026-11-17, `a5729869`) e **OSAKit** (`OSAScript` e `OSALanguage` em [fw_small.c](../../../userland/libsystem/fw_small.c)), sobre o `NSAppleScript` do mOS.

- A forma "compilada" do mOS é o próprio texto do script. Um `.scpt` binário da Apple não é lido (`errOSABadStorageType`).
- `OSASetSendProc` e `OSASetActiveProc` funcionam: cada Apple Event que o script manda passa pelo procedimento do app.
- Não há teste.

**ScriptingBridge**: só as classes, em [agentes_classes.c](../../../userland/libsystem/agentes_classes.c). `+applicationWithBundleIdentifier:` devolve um objeto, e `isRunning` é sempre NÃO. O comentário do arquivo diz que "não há outro app no mOS", mas o caminho de Apple Events entre apps existe. Ligar o `SBApplication` ao `appleevents.c` é trabalho a fazer.

Testes:

- [astest.c](../../../tools/astest.c) (interpretador, descritores e API C). O [servicos-seguranca-plano.md](../../servicos-seguranca-plano.md) registrou 118/118 sob ASan em 16 nov. Rodado para este manual sem ASan: **142/142** (R).
- [osascripttest.sh](../../../tools/osascripttest.sh) (o `/usr/bin/osascript` sobre o interpretador real): **18/18** (R), o mesmo placar do doc.
- Nenhum dos dois roda no `tools/build.sh`. A troca de eventos entre dois processos não tem teste de host. A automação na VM não tem registro.

## InputMethodKit

[imk.c](../../../userland/libsystem/imk.c) (781 linhas, 2026-11-17, `3b2638a7`). O método de entrada é um app à parte, como no macOS. O app em foco manda a tecla e uma foto do texto (o trecho em volta da seleção, a composição e o retângulo do cursor) por um Apple Event síncrono da classe privada `'mOSi'`. A resposta traz "handled" e as operações no texto, que o app aplica no `NSTextInputClient`. O método manda `'ops '` para o que faz fora de uma tecla. `IMKCandidates` é um painel numerado perto do cursor. A classe `'mOSi'` não passa pelo portão de automação: escolher a fonte de entrada já é o consentimento. Não há teste. O inventário está também em [outros-frameworks.md](outros-frameworks.md).

## launchd (API cliente)

[launchdata.c](../../../userland/libsystem/launchdata.c) (283 linhas, 2026-11-15, `bf1b6ebc`; fase F9 do [darwin-bsd-mach.md](../../darwin-bsd-mach.md)). `launch_data_*` está completo. `launch_msg` atende `"CheckIn"`, que devolve o dicionário do job com as portas dos `MachServices`, e `"GetJob"` do próprio job. Os outros pedidos (`SubmitJob`, `RemoveJob`...) respondem `EPERM`, como o launchd da Apple responde a um processo sem privilégio. Também há `launch_activate_socket` e `vproc_*`. O launchd do mOS é o [userland/init.c](../../../userland/init.c), que passa `XPC_SERVICE_NAME` e `MOS_LAUNCHD_MACHSERVICES` ao job. Teste: [launchdata_host.c](../../../tools/launchdata_host.c), **14/14** pelo `darwin-bsd-mach.md`, e roda no `tools/build.sh`.

## DirectoryService

[dirservice.c](../../../userland/libsystem/dirservice.c) (565 linhas, 2026-11-18, `0bc4eb2d`): a API `dsXxx` sobre as contas do sistema (`SYS_ACCOUNT`).

- Um nó local, `/Local/Default`, que também responde como `/Search`.
- Registros de usuário (as contas) e de grupo (`staff`, `admin`, `everyone`) com os atributos padrão: `RecordName`, `RealName`, `UniqueID`, `PrimaryGroupID`, `NFSHomeDirectory`, `UserShell`, `GeneratedUID` e, nos grupos, `GroupMembership`.
- `dsDoDirNodeAuth` confere a senha no kernel, pelos métodos `dsAuthNodeNativeCanUseClearText`, `dsAuthNodeNativeCannotUseClearText` e `dsAuthClearText`. A trava de 30 s depois de 5 erros é a do kernel.
- O resultado vem numa leva só: `continueData` volta sempre 0. Não há diretório de rede nem LDAP.

Teste: [dirservice-hosttest.sh](../../../tools/dirservice-hosttest.sh), com o fluxo de autenticação do VirtualBox e contas falsas (23 `CHECK`). Não há placar registrado. **Rodado para este manual: `dirservice: ok` (R).** Como o teste do Resource Manager, ele não compila com o Apple clang por causa do `_FORTIFY_SOURCE`. A cópia usada aqui só acrescentou `-D_FORTIFY_SOURCE=0` e a pasta temporária.

**O carregador não aceita o framework.** `DirectoryService.framework` não está em `libsystem_dylib_ok` nem em `framework_has_libsystem_fallback` ([kernel/compat/macho.c](../../../kernel/compat/macho.c)). Também não há arquivo do framework na imagem. Pela leitura do código, um binário que liga o framework com `LC_LOAD_DYLIB` (não weak) cai em `note_absent`, e o `exec` falha com "requer DirectoryService, que o mOS ainda não tem". A exceção é o modo experimental, quando existe o arquivo `/Sistema/Biblioteca/dyld-experimental`. O mesmo vale para `InputMethodKit.framework` e `OSAKit.framework`. As funções existem no libSystem, mas um app que as liga pelo framework não chega a elas. Não foi conferido na VM.

## Security antigo: CSSM e as APIs da era do CDSA

[cssm.c](../../../userland/libsystem/cssm.c) (1209 linhas, 2026-11-17, `fe0cec71`): o CDSA/CSSM sobre o `SecKey` de [seckey.c](../../../userland/libsystem/seckey.c), as chaves simétricas de [sectransform.c](../../../userland/libsystem/sectransform.c) e o CommonCrypto.

- **CSP**: `SecKeyGetCSSMKey` dá uma `CSSM_KEY` de referência ligada ao `SecKey`, e o CSP aceita chaves cruas que o app monta (PKCS#1, SPKI, PKCS#8, octetos EC e simétricos). Contextos:
  - assinatura: RSA PKCS#1 v1.5 e ECDSA em DER;
  - simétricos: AES, DES, 3DES, RC2, RC4 e Blowfish, em ECB, CBC, CFB ou OFB, com ou sem PKCS#5/7;
  - assimétricos: RSA PKCS#1, OAEP-SHA1 e bruto;
  - derivação: PBKDF2-HMAC-SHA1 e ECDH.

  Há `Sign`, `Verify`, `Encrypt` e `Decrypt` diretos e em etapas, além de `DeriveKey`, `WrapKey`/`UnwrapKey` e `FreeKey`. `CSSM_Init`, `CSSM_ModuleLoad` e `CSSM_ModuleAttach` aceitam os GUIDs dos módulos da Apple.
- **CL**: `CSSM_CL_CertCache` e `CertGetFirst(Cached)FieldValue` para versão, serial, algoritmos, assinatura, validade, nomes, chave pública e extensões. `KeyUsage`, `ExtendedKeyUsage`, `BasicConstraints` e `SubjectKeyIdentifier` vêm interpretadas, e as outras em BER.
- **Não existe**: nenhuma função `CSSM_TP_*` (Trust Policy) nem `CSSM_DL_*` (Data Library). O `SecTrustGetResult` de [security.c](../../../userland/libsystem/security.c) monta o `CSSM_TP_APPLE_EVIDENCE_INFO` por conta própria.

Teste: [cssm-hosttest.py](../../../tools/cssm-hosttest.py) com [cssm_host.c](../../../tools/cssm_host.c), que confere o CL num certificado gerado na hora e o CSP simétrico e o PBKDF2 contra a `cryptography` e o `hashlib` do Python. O commit `fe0cec71` registrou **26/26**. Não rodou para este manual. O host não tem o módulo `cryptography`, e o script compila o CommonCrypto para `x86_64-freestanding` e o liga com o `gcc` do host. Por isso ele só roda num host x86_64, e este Mac é arm64.

**Outras APIs antigas do Security** que os apps ainda ligam:

- `SecKeychainFindGenericPassword`, `SecKeychainAddInternetPassword`, `SecKeychainSearchCreateFromAttributes` e `SecIdentitySearchCreate` são reais, sobre o mesmo arquivo do Keychain do `SecItem`. `SecKeychainOpen`, `SecKeychainCreate` e `SecKeychainUnlock` ([vscode_frameworks.c](../../../userland/libsystem/vscode_frameworks.c)) devolvem sucesso com um token: não há keychains em arquivos separados.
- `AuthorizationCopyRights` devolve `errAuthorizationDenied`. O mesmo vale para `AuthorizationExecuteWithPrivileges` ([chrome.c](../../../userland/libsystem/chrome.c)), removida no macOS mais recente mas ainda pedida por instaladores antigos.
- `SecAccessCreate` devolve `errSecUnimplemented`.
- O detalhe do Keychain está em [rede-e-seguranca.md](rede-e-seguranca.md).

**Assinatura de código.** Não há uma camada "legada" separada. `SecCode*`, `SecStaticCode*` e `SecRequirement*` ([security.c](../../../userland/libsystem/security.c)) e `csops` ([darwin.c](../../../userland/libsystem/darwin.c)) respondem que todo código é "não assinado" (`errSecCSUnsigned`, -67062). `csops` dá `ADHOC | GET_TASK_ALLOW | DEBUGGED | DEV_CODE`. O detalhe está em [rede-e-seguranca.md](rede-e-seguranca.md). Os arquivos `cs_legacy.c` e `cs_ls_legacy.c` são CoreServices e não têm nada de assinatura.

## Versões do macOS

### O que o mOS anuncia

O mOS se apresenta como **macOS 14.0 (Sonoma), build 23A344, Darwin 23.0.0**. Esses números estão fixos no código:

| Fonte | Valor | Onde |
|---|---|---|
| `kern.osproductversion` | `14.0` | [sysctl.c](../../../userland/libsystem/sysctl.c) |
| `kern.osproductversioncompat` | `14.0` (o macOS dá `10.16` a apps que pedem a versão de compatibilidade) | idem |
| `kern.osversion` | `23A344` | idem |
| `kern.osrelease`, `kern.version` | `23.0.0` | idem |
| `kern.iossupportversion` | `17.0` (Mac Catalyst) | idem |
| `uname().release` | **`24.0.0`** (o Darwin 24 é o macOS 15) | [extra.c](../../../userland/libsystem/extra.c) |
| `-[NSProcessInfo operatingSystemVersion]` | `{14, 0, 0}`; `isOperatingSystemAtLeastVersion:` compara com 14.0.0 | [nsurl.c](../../../userland/libsystem/nsurl.c) |
| `-[NSProcessInfo operatingSystemVersionString]` | `"Versão 14.0 (mOS)"` | `nsurl.c`, que substitui o `"mOS (compatível com macOS 15)"` de [foundation.c](../../../userland/libsystem/foundation.c), porque o runtime procura o método mais novo primeiro |
| `#available` / `@available` (`__isPlatformVersionAtLeast`, `_availability_version_check`, `os_system_version_get_current_version`) | 14.0.0; só a plataforma 1 (macOS) responde sim | [objc.c](../../../userland/libsystem/objc.c) |
| `_swift_stdlib_operatingSystemVersion` | 14.0.0 | [swift_rt_grok.c](../../../userland/libsystem/swift_rt_grok.c) |
| `Gestalt('sysv')`, `sys1..3` | `0x1099`, 14, 0, 0 | [cs_legacy.c](../../../userland/libsystem/cs_legacy.c) |
| `NSAppKitVersionNumber`, `NSFoundationVersionNumber`, `kCFCoreFoundationVersionNumber` | 2487.0, 2048.0, 2048.0 | [appkit.c](../../../userland/libsystem/appkit.c), [fdn_misc.c](../../../userland/libsystem/fdn_misc.c), [compat_agentes.c](../../../userland/libsystem/compat_agentes.c) |
| `SystemVersion.plist` | **não existe** no disco. Nenhum arquivo em `root/` nem em `root-live/` tem esse nome | — |

O `/System/Library/CoreServices/SystemVersion.plist` não existe. Um app que lê o arquivo direto, com `NSDictionary` ou `fopen`, não acha nada. Há um [cf_sysversion.c](../../../userland/libsystem/cf_sysversion.c) que responde a SPI `_CFCopySystemVersionDictionary` com os mesmos valores do sysctl, mas em 2026-12-13 esse arquivo ainda não estava no git (aparece como novo na árvore de trabalho).

Não há variável `SYSTEM_VERSION_COMPAT` nem resposta diferente por SDK do app. Um app antigo que espera ver `10.x` recebe 14.0.

### O que o carregador faz com `minos` e `sdk`

[kernel/compat/macho.c](../../../kernel/compat/macho.c) lê `LC_VERSION_MIN_MACOSX` (0x24) e `LC_BUILD_VERSION` (0x32). Guarda o `minos` e a plataforma (0 vira Mac Catalyst, por [macho_buildver.h](../../../kernel/include/macho_buildver.h)). O `minos` só aparece no relatório (`macOS mínimo: x.y`). O `sdk` não é lido pelo kernel. O `LSMinimumSystemVersion` do `Info.plist` é lido por [bundle.c](../../../kernel/compat/bundle.c) e também só aparece no relatório. **Não há checagem de versão**: um app que pede macOS 15 ou 26 é carregado do mesmo jeito que um que pede 10.13.

Em tempo de execução, [dyld_version.c](../../../userland/libsystem/dyld_version.c) (161 linhas, 2026-11-16, `d49ade52`) relê os mesmos comandos do cabeçalho do executável. Ele responde `dyld_program_sdk_at_least`, `dyld_program_minos_at_least`, `dyld_get_active_platform`, os version tokens e as APIs antigas `dyld_get_program_sdk_version` e `dyld_get_program_min_os_version`. A tabela de "version sets" vai do outono de 2019 (10.15) ao outono de 2026 (27.0). O SwiftUI do mOS usa isso para escolher o comportamento pelo SDK do app ("linked on or after"). Assim, um app feito com um SDK novo vê o comportamento novo dos frameworks que perguntam, embora o sistema diga 14.0.

### `@available` e símbolos weak

Um app feito com SDK novo e alvo antigo marca como weak os símbolos que só existem em versões novas e os protege com `if #available` ou `@available`. No mOS:

- `#available(macOS 15, *)` é falso, porque o sistema diz 14.0. O app segue pelo caminho antigo. `#available(macOS 14, *)` e abaixo são verdadeiros.
- Um import weak que não existe resolve para 0 (`resolve` em `macho.c`), e um `if (&simbolo)` do app funciona. Uma dylib inteira carregada com `LC_LOAD_WEAK_DYLIB` que não existe também não recusa o app.
- Um import forte que não existe não recusa o carregamento. Se for função, aponta para um stub, e a chamada termina o processo com 127 (`cx_unresolved`). Se for constante, lê 0 ou nil. Se for classe ObjC, vira `NSObject`.
- O `machocheck` ([tools/machocheck.c](../../../tools/machocheck.c)) não conta como ausente um import weak, nem um import de dylib weak. Por isso o número dele é o de imports fortes que faltam.

Há um descompasso. Um app com `minos` 15 ou mais novo não marca como weak as APIs do macOS 15, porque para ele elas sempre existem. Se o mOS não as tiver, esses imports são fortes e ausentes, e a primeira chamada encerra o app.

### Variantes de símbolo (`$INODE64`, `$UNIX2003`, `$DARWIN_EXTSN`, `$NOCANCEL`, `$1050`)

`ls_lookup` ([kernel/compat/macho.c](../../../kernel/compat/macho.c)) procura primeiro o nome exato. Se não acha, corta no primeiro `$` e procura o nome base. O `machocheck` faz a mesma coisa. Por isso `_fopen$DARWIN_EXTSN`, `_close$UNIX2003`, `_readdir$INODE64` e `_select$1050` caem na mesma função do libSystem que o nome sem sufixo. Há algumas exportações explícitas: `select$1050` e `select$DARWIN_EXTSN` em [posixmore.c](../../../userland/libsystem/posixmore.c), e `syslog$DARWIN_EXTSN` em [oslog.c](../../../userland/libsystem/oslog.c).

Consequência: o libSystem tem **um layout só** para `stat`, `dirent` e `statfs`, o de `$INODE64` (144 bytes no `stat`, 1048 no `dirent`, 2168 no `statfs`; ver [libc.c](../../../userland/libsystem/libc.c) e [misc_corpus.c](../../../userland/libsystem/misc_corpus.c)). Um binário x86_64 com alvo 10.5 ou anterior, que chama `_stat` sem sufixo esperando o `struct stat` de inode de 32 bits, recebe o layout novo e lê os campos errados. Não há implementação do layout antigo. `$NOCANCEL` cai na versão que aceita cancelamento.

### Gerações de binário

| Binário | O que acontece | Onde |
|---|---|---|
| i386, ppc, ppc64 (Mach-O de 32 bits ou só essas fatias) | Recusado: "não é um executável Mach-O de 64 bits" ou "sem versão x86_64 (só i386, ppc)" | `pick_slice` em [macho.c](../../../kernel/compat/macho.c) |
| Universal com x86_64 | Usa a fatia x86_64 | idem |
| Só arm64 ou arm64e | Vai para o tradutor ([../tradutor/README.md](../tradutor/README.md)) | `choose_arch` |
| Executável sem `LC_MAIN` (alvo anterior ao 10.8, com `LC_UNIXTHREAD`) | Aceito se exportar `_main`: entra por ele, e as cópias de `NXArgc`/`environ` do crt1 ficam sem valor. Sem `_main` exportado, recusa com "executáveis anteriores ao macOS 10.8 não são suportados" | `macho_load_locked` (2026-11-07, `706bb849`, pelo `spawn-helper` do VS Code) |
| Executável sem `MH_PIE` | Carrega com slide; os ponteiros das seções de dados são ajustados por heurística | `nonpie_slide` (2026-11-07, `b8b5277a`) |
| Sem `LC_DYLD_INFO` nem chained fixups (ligação clássica por `LC_DYSYMTAB`, anterior ao 10.6) | Executável sem PIE: recusado ("executável sem informações de relocação"). Nos outros casos nada é ligado e os imports ficam sem valor | `apply_dyld_info` |
| `LC_DYLD_INFO` (10.6 a 10.15) e chained fixups (11+) | Os dois formatos são suportados | `apply_dyld_info`, `run_chained` |

A coleta de lixo do Objective-C (apps de 10.5 a 10.7 com GC obrigatório) não tem tratamento: não há referência a `SUPPORTS_GC` ou `REQUIRES_GC` no carregador nem no runtime. Um app desses não foi testado.

### Swift: ABI estável e back-deploy

- **Swift 5.0 ou mais novo (ABI estável)**: o app liga `/usr/lib/swift/libswift*.dylib`. O carregador manda qualquer `libswift*.dylib` pedida pelo basename para `/usr/lib/swift` ([libswift_image.h](../../../kernel/include/libswift_image.h)). O runtime real e o que ainda falta estão em [swift-runtime-real.md](../../swift-runtime-real.md) e em [../compatibilidade/README.md](../compatibilidade/README.md).
- **Swift anterior ao 5.0**: o app leva o próprio `libswiftCore.dylib` em `Contents/Frameworks`, ligado por `@rpath`. O `link_dep` resolve `@rpath` pelos `LC_RPATH` em ordem e carrega a cópia do bundle quando a acha. O caminho para `/usr/lib/swift` só entra se nada for achado. A cópia antiga do runtime seria carregada sobre o runtime ObjC do mOS. Isso não foi testado, e não há registro de nenhum app desses.
- **Swift Concurrency com back-deploy** (alvo 10.15 ou 11): o app leva o `libswift_Concurrency.dylib` e o liga por `@rpath`, normalmente com `/usr/lib/swift` como primeiro `LC_RPATH`. Nesse caso vale a cópia da imagem, que está em `mos_libswift_image`. Se o bundle vier antes na ordem, vale a do bundle. Não há teste com um app desses.

### APIs removidas que apps antigos ainda pedem

| Pedido | No mOS |
|---|---|
| QuickDraw, ATSUI, Font Manager | Não existe (0 de 178 nomes de QD, 0 de 146 de ATSUI, pelo [compat-cobertura.md](../../compat-cobertura.md)) |
| QTKit / QuickTime | Não existe. O placar dá 1 de 875 nomes do QTKit: só a classe `QTMovieModernizer`, em [classes_corpus.c](../../../userland/libsystem/classes_corpus.c). Nenhum dos dois frameworks está na lista do carregador |
| Interface Carbon (janelas, menus, controles, Navigation Services) | Não existe (ver Carbon) |
| `FSSpec` | Não existe, como no macOS x86_64 |
| `/usr/lib/libstdc++.6.dylib` (apps feitos com Xcode até o 9) | Não está na lista do carregador (`libcxx_name` só aceita a libc++). Sem o arquivo no disco, o app é recusado fora do modo experimental |
| `AuthorizationExecuteWithPrivileges` | Existe e devolve `errAuthorizationDenied` |
| OpenGL, CGL, NSOpenGL (obsoletos desde o 10.14) | Existem, por software: [metal-e-opengl.md](metal-e-opengl.md) |
| Apple Events entre apps sem permissão (antes do 10.14) | O portão do TCC vale para todos, como no macOS atual |

## Divergências encontradas

- **Frameworks implementados que o carregador não aceita.** `dirservice.c`, `imk.c` e o OSAKit de `fw_small.c` existem, mas `DirectoryService.framework`, `InputMethodKit.framework` e `OSAKit.framework` não estão em `libsystem_dylib_ok` nem em `framework_has_libsystem_fallback`. Um app que os liga (o método de entrada liga sempre o `InputMethodKit.framework`) é recusado fora do modo experimental. Isso vem da leitura do código e não foi conferido na VM. O `machocheck` também os marca como "biblioteca inexistente".
- **Versão de Darwin.** `uname().release` dá `24.0.0` (macOS 15), e `kern.osrelease` dá `23.0.0` (macOS 14). O `foundation.c` ainda tem `"mOS (compatível com macOS 15)"` no `operatingSystemVersionString`, mas esse método é substituído pelo de `nsurl.c` (`"Versão 14.0 (mOS)"`). Também está ligado em [../compatibilidade/README.md](../compatibilidade/README.md).
- **`kern.osproductversioncompat`** dá `14.0`, e não `10.16` como no macOS.
- **ScriptingBridge.** O comentário de `agentes_classes.c` diz que "não há outro app no mOS" e deixa `isRunning` = NÃO, mas o `appleevents.c` fala com outros apps de verdade desde 2026-11-16.
- **`darwin-bsd-mach.md`**: a tabela de lacunas ainda diz "`launch_data_*` ausente", enquanto o mesmo arquivo marca a F9 parte 1 como pronta (15 nov.) e o `launchdata.c` existe.
- **`servicos-seguranca-plano.md`** registra `astest` 118/118. O teste hoje tem 142 casos, e todos passaram (R).
- **Testes de host que não rodam no macOS como estão**:
  - `carbon-legacy-hosttest.py` e `dirservice-hosttest.sh`: `snprintf` com `_FORTIFY_SOURCE`.
  - `carbon_legacy_host.c`: SIGSEGV com caminho temporário de mais de 79 bytes, porque o `FSRef` falso guarda o caminho em 80 bytes.
  - `filemgr_test.sh`: weak indefinido no link.
  - `cssm-hosttest.py`: só host x86_64, e precisa da `cryptography`.
  - `cs-legacy-hosttest.sh`: precisa da ICU do Linux.

  Nenhum deles, nem o `astest` e o `osascripttest`, está no `tools/build.sh`. Dos testes desta área, só o `launchdata_host` está lá.
- **Nome enganoso.** A pista "`cs_*` = assinatura de código legada" não vale: `cs_legacy.c` e `cs_ls_legacy.c` são CoreServices. A assinatura de código fica em `security.c` e `darwin.c`.
- **Arquivo fora do git.** `cf_sysversion.c` (a SPI do `SystemVersion.plist`) e o [compat-cobertura.md](../../compat-cobertura.md) estavam na árvore de trabalho e não no git em 2026-12-13. O que este texto diz deles vale para essa cópia.
