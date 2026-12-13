# Launch Services, quarentena, aviso de app baixado e bookmarks

O Launch Services do mOS mora no kernel ([kernel/compat/launchsvc.c](../../../kernel/compat/launchsvc.c),
[kernel/include/launchsvc.h](../../../kernel/include/launchsvc.h)). Ele mantém o banco de tipos (UTIs), de apps e das escolhas
do usuário, e faz a abertura. Os apps de macOS falam com ele pela syscall `SYS_LS` (57), por meio de
[userland/libsystem/openurl.c](../../../userland/libsystem/openurl.c) (`LS*`, `UTType*`, `NSWorkspace`).

O documento antigo [../../launch-services.md](../../launch-services.md) traz a lista completa de APIs cobertas, os apps de
exemplo e os testes feitos na VM. Esta página resume o modelo e acrescenta a parte de segurança.

## O banco

| Parte | Detalhe |
|---|---|
| Tipos | cerca de 130 tipos do sistema (`public.*`, `com.apple.*`, com extensões, MIME e conformidade) + os `UTExportedTypeDeclarations`/`UTImportedTypeDeclarations` dos apps. Extensão desconhecida vira `dyn.*`, conforme a `public.data`. Até 512 tipos dinâmicos (`MAX_DYN_TYPES`) |
| Apps | os do sistema (com identificadores do macOS, como `com.apple.TextEdit`) + cada `.app` de `/Aplicativos`, `/Aplicativos/Utilitários`, `/Applications` e `/Applications/Utilities` (`app_dirs`). Até 256 (`MAX_APPS`) |
| Lido do `Info.plist` | `CFBundleDocumentTypes` (`LSItemContentTypes`, extensões, MIME, papel, `LSHandlerRank`, nome, ícone) e `CFBundleURLTypes`. XML e `bplist00` ([kernel/compat/plist.c](../../../kernel/compat/plist.c)) |
| Escolhas do usuário | `~/Library/Preferences/com.apple.LaunchServices/com.apple.launchservices.secure.plist`, no formato `LSHandlers` do macOS. O "Abrir com" de um arquivo isolado fica na chave `MOSOpenWith` do mesmo arquivo (no macOS seria um xattr) |

**Quem é o padrão:** a escolha do usuário. Sem ela, o maior `LSHandlerRank` (Owner > Default > Alternate), depois a
declaração mais específica (o tipo exato antes do tipo pai), depois o app do sistema, depois o registrado primeiro. Uma
entrada com `CFBundleTypeOSTypes = ****` ao lado de extensões não vale como "qualquer tipo" (o VS Code e o Cursor fazem
isso, e sem essa regra virariam o app de tudo).

**Vigia:** `ls_tick` roda no laço principal e, a cada 1500 ms, compara um carimbo de cada `.app` (nome, mtime, amostra do
`Info.plist` e de `Contents/MacOS`). Um app novo é registrado e aparece no Launchpad. Um app apagado sai do banco. O plist
de escolhas é relido quando o carimbo dele muda.

## Abrir

`ls_open()`:

- pasta → app Arquivos;
- `.app` → abre, ou traz para a frente;
- documento ou URL → o app padrão ou o escolhido.

Apps do sistema abrem direto. Um app de macOS recebe uma mensagem Mach no serviço `com.mos.abrir-url.<CFBundleIdentifier>`,
que o processo principal registra no bootstrap ao terminar de abrir. Se o app está fechado, ele é iniciado e a mensagem
espera o serviço aparecer por até 2 minutos. Um navegador fechado recebe a URL web no argv. No app, `file://` vira o Apple
Event `odoc` (ou `application:openURLs:`/`openFiles:`), e as outras URLs viram `GURL`.

O navegador do sistema é o Horizonte. Quando `/Sistema/Biblioteca/Horizonte/Chromium.app` existe (`HORIZONTE_MOTOR`), ele
é o motor do Horizonte, fica fora de `/Aplicativos` e não é registrado como app.

### Instalar um app arrastado

`ls_install_app(src)` copia um `.app` para `/Aplicativos` (usado pelo DiskImageMounter,
[kernel/apps/coreservices.c](../../../kernel/apps/coreservices.c)). Retorno: `1` copiou, `0` já existia (não sobrescreve),
`−1` erro, `−2` o bundle tem `SC_Info` (FairPlay, app da App Store cifrado) e não é copiado.

### XPC e plugins de autorização

O leitor comum é [kernel/include/bundlereg.inc](../../../kernel/include/bundlereg.inc): ele acha os serviços XPC
(`Contents/XPCServices`, também dentro de frameworks do bundle) e os plugins de autorização (`SecurityAgentPlugins`) de um
`.app`. No kernel, [kernel/compat/bundlereg.c](../../../kernel/compat/bundlereg.c) só os anuncia no log quando o Launch Services
registra o app. Quem dá vida aos serviços XPC é o launchd: ele os registra como jobs sob demanda, com o nome Mach igual ao
`CFBundleIdentifier` ([servicos-de-userland.md](servicos-de-userland.md#onde-procura-jobs)). **O plugin de autorização não é
carregado e não recebe privilégio**: só aparece no log.

## Quarentena

O xattr `com.apple.quarantine` é real, no formato do macOS: `"<flags hex>;<hora Unix hex>;<agente>;<UUID>"`.

Quem grava:

| Quem | Como |
|---|---|
| Qualquer processo que chamou `qtn_proc_apply_to_self` | o `open(O_CREAT)` da libSystem chama `cx_qtn_on_create` ([libc.c](../../../userland/libsystem/libc.c), [quarantine.c](../../../userland/libsystem/quarantine.c)) e o arquivo novo nasce em quarentena |
| A libquarantine (`qtn_file_*`) | [userland/libsystem/quarantine.c](../../../userland/libsystem/quarantine.c) |
| `/usr/bin/xattr` | [userland/cli-macos/xattr.c](../../../userland/cli-macos/xattr.c), com as opções do macOS (`-l -p -w -d -c -r -s -v -x`) |

**O navegador Horizonte do kernel não grava quarentena** nos downloads. Um app baixado por ele abre sem aviso. Um app
baixado por um navegador de macOS que chama a libquarantine (como o Chrome) é marcado.

## Aviso de app baixado (o "Gatekeeper")

[kernel/compat/gatekeeper.c](../../../kernel/compat/gatekeeper.c), chamado por `macos_run_args`
([kernel/apps/registry.c](../../../kernel/apps/registry.c)):

- Um `.app` ou executável com `com.apple.quarantine` **sem** a marca `0x0040` (aprovado pelo usuário) abre o alerta
  "“X” é um app baixado da Internet. Tem certeza de que deseja abri-lo?", com o agente e a hora gravados.
- **Abrir** grava a marca `0x0040` no xattr, e as próximas aberturas são diretas. **Cancelar** não abre.
- **Não confere assinatura de código nem notarização.** O aviso é só sobre a origem do arquivo. Quem tira o xattr
  (`xattr -d com.apple.quarantine`) tira o aviso.
- Teste: [tools/gatekeepertest.c](../../../tools/gatekeepertest.c), o parser do valor. **11/11 ok** no Mac nesta revisão
  (`gcc -std=gnu11 tools/gatekeepertest.c -o /tmp/gk && /tmp/gk`).

## Bookmarks e URLs de referência

[userland/libsystem/bookmark.c](../../../userland/libsystem/bookmark.c) implementa o formato `book` do macOS
(`CFURLCreateBookmarkData`, `NSURL bookmarkDataWithOptions:...`). Ao resolver, confere o inode. Um arquivo movido ou
renomeado é achado pelo inode (`fsgetpath`) e volta com `isStale = YES`. Como os inodes do mOS vão no `.vfsmeta`, um
bookmark resolve depois do reboot. Escopo de segurança (`startAccessingSecurityScopedResource`) sempre é permitido: não há
sandbox.

`fileReferenceURL` é `file:///.file/id=<volume>.<inode>/`. Qualquer caminho que comece por `/.file/id=` é resolvido no
`cx_path` da libSystem antes de chegar ao kernel ([libc.c](../../../userland/libsystem/libc.c)).

Arquivo de alias do Finder: o bookmark no conteúdo + `com.apple.FinderInfo` com tipo `alis`, criador `MACS` e `kIsAlias`.

Detalhes e lista de APIs: [../../bookmarks-quarentena.md](../../bookmarks-quarentena.md).

## Linha de comando

`/usr/bin/lsregister` ([userland/cli-macos/lsregister.c](../../../userland/cli-macos/lsregister.c)) registra, relê
(`-f`, `-R`), desregistra (`-u`) e lista (`-dump`) apps, falando com o banco do kernel pela SPI `cx_ls_raw` da libSystem.
Teste de host: [tools/lsregistertest.sh](../../../tools/lsregistertest.sh) (não rodado nesta revisão). `/usr/bin/open`
([open.c](../../../userland/cli-macos/open.c)) abre arquivos e URLs pelo mesmo caminho.

## Testes

| Teste | Onde roda | Estado |
|---|---|---|
| `test_launch_runtime` em [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c) e [ls_open_tests.c](../../../kernel/fs/ls_open_tests.c) | dentro do kernel, só com `-DMOS_UNIT_TESTS` (`build.ps1 -UnitTests`) | não rodado nesta revisão |
| [tools/ls_lista_host.c](../../../tools/ls_lista_host.c), [tools/test-mkimg-ls.sh](../../../tools/test-mkimg-ls.sh) | host | não rodado nesta revisão |
| [tools/attrlist_test.sh](../../../tools/attrlist_test.sh) (bookmarks, alias, quarentena; o doc antigo registra 71 verificações) | host Linux | não linka no Mac arm64 (símbolos fracos) |
| [tools/gatekeepertest.c](../../../tools/gatekeepertest.c) | host | 11/11 no Mac, 13 dez. 2026 |
| Abrir com, padrões, apps de exemplo (`userland/samples`) | VM | registrado em [../../launch-services.md](../../launch-services.md) |

## O que não existe

- Assinatura de código e notarização: toda consulta de assinatura devolve `errSecCSUnsigned`
  ([contas-e-seguranca.md](contas-e-seguranca.md#assinatura-de-código-e-authorization)).
- Sandbox de app e escopo de segurança que restrinja algo.
- Ícones `.icns` só em JPEG 2000 (ficam com o ícone genérico).
