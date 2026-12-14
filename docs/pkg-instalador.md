# Instalador de pacotes (.pkg / .mpkg)

Fase 8 de `docs/arquivos-volumes-plano.md`. `/usr/sbin/installer` e `/usr/sbin/pkgutil` são Mach-O do mOS
(`userland/cli-macos/installer.c`, `pkgutil.c`), sobre o motor `userland/pkg/pkgengine.c`. O Arquivos, ao abrir um
`.pkg`, roda `installer -pkg <arquivo> -target /` e mostra um banner no fim (`kernel/apps/coreservices.c`). O extrator
antigo dentro do kernel (`kernel/apps/pkgextract.c`) saiu.

## O que o motor faz

- **xar**: cabeçalho, TOC em zlib, checksum do TOC (SHA-1, SHA-256 ou MD5 no começo do heap), e para cada membro os
  checksums arquivado e extraído; codificações gzip/zlib, bzip2, xz e cru. Assinatura: detecta e conta os
  certificados (`pkgutil --check-signature`); a cadeia não é conferida (frente da Natalia, Security).
- **Product archive**: `Distribution` (título, `pkg-ref` → membro `#nome.pkg`, `choice` com `start_selected`/`selected`,
  `-applyChoiceChangesXML`, `-showChoicesXML`). Pacote de componente: o próprio xar.
- **PackageInfo**: `identifier`, `version`, `install-location`, `auth`, `payload`, `scripts` (nomes dos scripts),
  `bundle-version`.
- **Scripts**: o membro `Scripts` (cpio em gzip) vai para `$TMPDIR/PKInstallSandbox.<pid>/Scripts/<id>`; `preinstall`
  roda antes da carga e `postinstall` depois, com `$1` = pacote (`arquivo#membro` no product archive), `$2` = destino
  (volume + install-location), `$3` = volume, `$4` = volume, e o ambiente `PACKAGE_PATH`, `DSTROOT`, `DSTVOLUME`,
  `INSTALLER_TEMP`, `TMPDIR`, `SCRIPT_NAME`, `COMMAND_LINE_INSTALL=1`, `INSTALL_PKG_SESSION_ID`, `PATH`, `HOME`,
  `USER`, `LOGNAME`, com a pasta dos scripts como atual. Código de saída diferente de 0 cancela a instalação.
- **Payload**: gzip (ISIZE com mais de 4 GiB tratado), pbzx (blocos xz ou crus), bzip2, xz ou cru; cpio odc
  (070707) e newc (070701/070702); pastas, arquivos (modo e data do cpio), links simbólicos; dono do cpio só quando
  o instalador roda como root. Caminho com `..` recusa.
- **Formato antigo** (pasta `.pkg`/`.mpkg`): `Contents/Info.plist` (`CFBundleIdentifier`,
  `CFBundleShortVersionString`, `IFPkgFlagDefaultLocation`), `Contents/Archive.pax.gz`, `Contents/Archive.bom`,
  scripts em `Contents/Resources` (preflight, preinstall, postinstall, postflight); `.mpkg` com `Contents/Packages`.
- **Recibos**: `<volume>/var/db/receipts/<id>.plist` (InstallDate, InstallPrefixPath, InstallProcessName,
  PackageFileName, PackageIdentifier, PackageVersion) e `<id>.bom` (o Bom do pacote).
- **Bom**: leitor do `BOMStore` (índice de blocos, variável `Paths`, folhas da árvore com pai e nome); conferido
  contra um Bom real feito pelas ferramentas da Apple (o pacote público do Outset): mesma lista do Payload.

## Distribution com JavaScript (13 dez. 2026)

O Installer da Apple roda JavaScript na Distribution. O mOS agora também roda, com um interpretador próprio e pequeno
(`userland/pkg/minijs.c`) e os objetos do Installer (`userland/pkg/distcheck.c`, incluído só pelo `installer`):

- **Linguagem**: funções (declaração com hoisting, expressão, closure, `arguments`, `this` em chamada de método),
  `var`/`let`/`const`, `if`/`else`, `for`, `for-in`, `while`, `do-while`, `switch` com queda, `try`/`catch`/`finally`,
  `throw`, `return`/`break`/`continue`, operadores (aritméticos, comparação solta e estrita, lógicos com curto-circuito,
  ternário, `typeof`, `in`, `delete`, `++`/`--`, atribuições compostas, bits), literais de objeto e de array, métodos de
  String (`indexOf`, `split`, `substring`, `substr`, `slice`, `toLowerCase`... ) e de Array (`push`, `join`, `indexOf`,
  `slice`, `concat`...), `Math`, `parseInt`/`parseFloat`, `Object.keys`, `Array.isArray`. Limite de 2 milhões de passos e
  200 chamadas aninhadas. Desde 14 dez. 2026 também (ver a seção abaixo): regex, `new` com protótipos e `instanceof`,
  arrow functions, template strings, `Error`/`Date`/`RegExp` e os métodos de Array com função. **Fora**: classes,
  getters/setters, desestruturação, spread, parâmetros com valor padrão e generators; um script com isso dá
  `SyntaxError` e a instalação é recusada (como um script quebrado no macOS).
- **Objetos do Installer**: `system.version` (do `kern.osproductversion`/`kern.osversion`, os mesmos do resto do
  sistema), `system.compareVersions`, `system.sysctl` (string ou número, pelo `sysctlbyname`), `system.log` (com
  `-verbose`), `system.env`, `system.files.fileExistsAtPath`/`bundleAtPath`/`plistAtPath`, `system.localizedString`,
  `system.localizedStringWithFormat`/`localizedStandardStringWithFormat` (`%@`, `%d`, `%1$@`), `system.run`/`runOnce`
  (só com `<options allow-external-scripts="yes">`; devolve o código de saída), `my.target` (`mountpoint`,
  `systemVersion`, `availableKilobytes`, `receiptForIdentifier`), `my.result` (`type`, `title`, `message`),
  `my.choice` e `choices.<id>` (`selected`, `enabled`, `visible`, `packageUpgradeAction`: `clean`, `installed`,
  `upgrade`, `downgrade` ou `mixed`, pelos recibos do volume).
- **Checagens**: os `<script>` rodam primeiro. `<options hostArchitectures>` (com `i386` valendo para Intel) e
  `rootVolumeOnly`, `<domains>` para `CurrentUserHomeDirectory`, `<installation-check script>` com `<ram min-gb>`,
  `<volume-check script>` com `<allowed-os-versions><os-version min before>`. Falso com `my.result.type` `Fatal`
  (o padrão) recusa a instalação com a mensagem do script; `Warning` só avisa. O `systemVersion` de `/` é o sistema em
  execução; o de outro volume vem do `System/Library/CoreServices/SystemVersion.plist` dele (sem o arquivo, é `null` e
  `allowed-os-versions` recusa).
- **Escolhas**: `start_selected`/`start_enabled`/`start_visible` dão o estado inicial e `selected`/`enabled`/`visible`
  o final, cada um literal ou JavaScript; `pkg-ref active` desliga um pacote. Um pacote citado por escolhas vai se
  alguma delas está marcada; um pacote que nenhuma escolha cita vai sempre. O `-applyChoiceChangesXML` não muda uma
  escolha desabilitada, e o `-showChoicesXML` mostra o estado avaliado.
- **Stubs honestos**: `system.ioregistry.*` devolve vazio; de um plist binário,
  `plistAtPath`/`bundleAtPath` só leem o dicionário de cima com valores simples.
- **Textos**: `system.localizedString` e os `...WithFormat` procuram a chave no
  `Resources/<idioma>.lproj/Localizable.strings` do pacote (o idioma do `LANG`, depois `pt_BR`, `pt`, `en`,
  `English`, `Base`), em UTF-8 ou UTF-16 com BOM; sem a chave, devolvem a própria chave.

## JavaScript mais novo e system.applications (14 dez. 2026)

- **Regex** (`userland/pkg/minire.c`, motor próprio por retrocesso): literal `/.../flags` (o léxico separa regex de
  divisão pelo token anterior) e `RegExp(padrão, flags)`, com `.`, classes com faixas e negação (`[]` e `[^]` como no
  JavaScript), `\d \w \s \b` e negações, âncoras, grupos com e sem captura, grupos nomeados, alternância,
  quantificadores gulosos e preguiçosos, `\1` e `\k<nome>`, lookahead, flags `g i m s y`. Métodos: `test`, `exec`
  (com `index`, `input`, `groups` e `lastIndex`), `match`, `replace`/`replaceAll` (`$$`, `$&`, `$1`, `$<nome>`, `` $` ``, `$'` e função),
  `search` e `split` com o algoritmo do ECMAScript (capturas entram no resultado). Limites: o casamento é por byte
  (um caractere UTF-8 de vários bytes conta como vários), não há lookbehind nem `\p{...}`, e um padrão que passa de
  4 milhões de passos ou 6.000 níveis de recursão lança `RangeError` (o JavaScriptCore responderia; o installer recusa
  o pacote em vez de travar ou responder errado).
- **`new`**: `F.prototype` criado na primeira leitura, cadeia de protótipos na leitura de propriedade, `constructor`,
  construtor que devolve objeto, `instanceof` (próprios e nativos), `call`/`apply`. Nativos: `RegExp`, `Array(n)`,
  `Object`, `Error`/`TypeError`/`RangeError`/`SyntaxError`/`ReferenceError` (`name`, `message`, `String(e)`) e `Date`
  (`now`, `getTime`, os `get*` locais e `getUTC*` de ano/mês/dia, `getTimezoneOffset`, `toISOString`, subtração).
  Os erros que o próprio interpretador lança (TypeError, ReferenceError...) agora são objetos `Error`, como no
  JavaScriptCore: `e instanceof TypeError` e `e.message` funcionam, e `e.indexOf` não (era string antes).
- **Arrow functions** com corpo de expressão ou bloco e `this`/`arguments` de fora; **template strings**, desmontadas
  no léxico em `("texto" + (expr) + "texto")`, com `${}` aninhado.
- **Array**: `forEach`, `map`, `filter`, `some`, `every`, `find`, `findIndex`, `reduce`, `sort` (estável, com ou sem
  comparador), `reverse`, `unshift`, `lastIndexOf`, `splice`. **String**: `repeat`, `padStart`, `padEnd`.
- **`system.applications`**: `fromIdentifier(id)` devolve a lista dos aplicativos em execução com aquele bundle id
  (vazia se nenhum), `fromPID(pid)` o dicionário ou `null`, `all()` todos. Os processos vêm de
  `proc_listpids`/`proc_pidpath`; um processo é aplicativo quando o executável está em `X.app/Contents/MacOS/`, e o
  dicionário traz `pid`, `processIdentifier`, `bundleIdentifier`, `CFBundleIdentifier`, `CFBundleName`, `bundlePath`
  e `executablePath`. A Apple não documenta as chaves além de `pid` (as listas de discussão do installer-dev mostram
  `lista[0].pid`); o resto é escolha do mOS.
- Diferença conhecida: `this` no nível de cima (fora de função) é `undefined`, não o objeto global.

## Bundles relocáveis e plist binário (13 dez. 2026)

- **`<relocate>`** do PackageInfo (o `pkgbuild` grava `BundleIsRelocatable` verdadeiro por padrão): para cada
  `<relocate><bundle id>` com o `<bundle id path>` correspondente, o installer procura no volume de destino um bundle
  com aquele `CFBundleIdentifier` (`Applications`, `Aplicativos`, `Users/*/Applications`, até três níveis, sem entrar
  em bundles). Achando em outro lugar (o usuário moveu o app para uma subpasta), as entradas do Payload dentro do
  bundle vão para lá; o resto do Payload continua no `install-location`.
- **Info.plist binário** (`bplist00`, o que o Xcode grava): o motor lê o dicionário de cima (strings ASCII e UTF-16,
  inteiros, reais, booleanos) para a relocação, para o pacote em pasta do formato antigo e para o
  `bundleAtPath`/`plistAtPath`/`systemVersion` da Distribution.

## installer

`-pkg`, `-target` (`/`, `LocalSystem`, `CurrentUserHomeDirectory`, `/Volumes/X` ou uma pasta), `-pkginfo`,
`-volinfo`, `-showChoicesXML`, `-applyChoiceChangesXML`, `-query RestartAction`, `-verbose`, `-dumplog`,
`-allowUntrusted`. Saída como a da Apple (`installer: Package name is …`, `The install was successful.`).

## pkgutil

`--pkgs[=regex]`, `--pkg-info`, `--pkg-info-plist`/`--export-plist`, `--files` (com `--only-files`/`--only-dirs`),
`--forget`, `--expand`, `--payload-files`, `--check-signature`, `--file-info`, `--volume`.

## lsbom e mkbom (14 dez. 2026)

O `/usr/bin/lsbom` lê o `<id>.bom` que o `installer` grava no recibo (`lsbom -fls /var/db/receipts/<id>.bom`, o
que os scripts de desinstalação usam), e o `/usr/bin/mkbom` cria um Bom de uma pasta ou de uma lista. O leitor e o
gravador ficam em `userland/pkg/bom.c`, à parte do leitor do `pkgengine.c`. O teste de host `tools/bom_test.sh` usa
o `lsbom` e o `mkbom` do macOS como oráculo: 895 ok, 0 falhas no macOS 27, com os 57 recibos do sistema. Os limites
e o que não rodou na VM estão em [porte-brew.md](porte-brew.md#assinatura-bom-e-ditto-14-dez-2026).

## O que não faz

- O JavaScript da Distribution tem os limites listados acima (sem classes, desestruturação e spread; regex por byte,
  sem lookbehind; `system.ioregistry` vazio).
- Sem root de verdade no mOS (a conta é 501), o dono dos arquivos do Payload fica com quem instala, e um script que
  exige root (chown, launchctl de sistema) pode falhar; quem resolve privilégios é a frente da Renata/Natalia.
- A relocação só procura o bundle em `Applications`, `Aplicativos` e `Users/*/Applications` do volume, até três
  níveis (o macOS usa o Spotlight no volume inteiro).

## Testes

14 dez. 2026, no macOS do host (clang da Apple, ASan/UBSan): `tools/minijs_test.c` com 190 casos, 190 ok. Os 100 casos
novos (regex, `new`, arrow functions, template strings, `Date`, métodos de Array) têm o esperado tirado do `jsc` do
próprio macOS (`JavaScriptCore.framework/.../Helpers/jsc`), não escrito à mão. `sh tools/installer_test.sh`: 49/49.
Os 4 novos: uma Distribution com regex, arrow function, template string, `new` e `instanceof` no `volume-check` recusa
um volume 13.5 contra o mínimo 14.0 (com a mensagem montada no template) e aceita contra 13.0; e um `.app` de teste em
execução faz um `installation-check` com `system.applications.fromIdentifier`/`fromPID`/`all` recusar, e fechado
deixa instalar (esse par só roda em macOS: no Linux o `libproc` não existe e `system.applications` devolve lista vazia).
O `installer` compila com o `zig cc -target x86_64-macos` do build e todos os imports dele (`nm -u`, inclusive
`clock_gettime`, `localtime_r`, `gmtime_r`, `mktime`, `strftime`, `proc_listpids`, `proc_pidpath`) existem no
`build/libSystem.mos` local (o `machocheck` não lê os imports desse binário e mostrou 0, por isso a conferência
foi com `nm`). Não rodou na VM; `system.applications` no mOS depende do `proc_listpids`/`proc_pidpath` do libSystem,
que não foi medido aqui.

`sh tools/installer_test.sh` (45 verificações, ASan/UBSan; 13 dez. 2026 no macOS do host, clang da Apple: 45/45).
Os 11 casos novos cobrem a Distribution com JavaScript: `installation-check` falso recusa com a mensagem do script e
verdadeiro instala; `start_selected` com `packageUpgradeAction` (a reinstalação pula a escolha); `hostArchitectures`
que não é a da máquina recusa; `allowed-os-versions` recusa um volume com `SystemVersion.plist` 13.5 contra `min=14.0`
e aceita contra `13.0`–`14`, junto com um `volume-check` em script; volume sem `SystemVersion.plist` recusado;
`pkg-ref active` falso, escolha desabilitada que o `-applyChoiceChangesXML` não muda e `Warning` que só avisa;
`SyntaxError` recusa. Mais três: o pacote relocável segue o bundle que está em `Applications/Utils` (Info.plist
binário com UTF-16), sem bundle anterior instala no `install-location`, e o pacote em pasta com Info.plist binário.
E o `localizedStringWithFormat` com um `Localizable.strings` em UTF-16. O interpretador tem o próprio teste: `cc -std=gnu11 -O1 -fsanitize=address,undefined
tools/minijs_test.c -o /tmp/minijs_test -lm && /tmp/minijs_test` (90 casos, 90 ok no host). O `installer` e o
`pkgutil` compilam com o `zig cc -target x86_64-macos` do `tools/build.sh`, e o `machocheck` dá 0 imports ausentes
no `libSystem.mos` de referência; não rodaram na VM.

Antes: `sh tools/installer_test.sh` (30 verificações, ASan/UBSan): pacote de componente com gzip, scripts com argumentos e
ambiente e na ordem certa, modo/data/link do cpio, recibo, `pkgutil --pkgs/--pkg-info/regex`; product archive com
Distribution, pbzx e escolha desligada; recusas (script com erro, caminho com `..`, checksum errado, pacote
inexistente) sem deixar nada; `--forget`, `--expand`, `--payload-files`, `--check-signature`; formato antigo com
preflight/postflight. Pacote real (Outset, assinado): `-pkginfo`, `-showChoicesXML`, `--check-signature`,
`--payload-files` e o Bom conferidos à mão.
