# Foundation e CoreFoundation — plano da frente (Eduardo)

Dono: Eduardo (`eduardo/*`). Frente 10 de `TIME.md`: os símbolos Swift do Foundation que ainda são stub e todos os
`NS*`/`CF*` que faltam. Este arquivo diz o que está pronto (com teste de host), o que está em andamento e o que falta.
Atualizado a cada PR da frente.

## Ferramentas

- `tools/fdn-inventario.py SWIFT_DEMANGLE > docs/foundation-stubs.md`: inventário dos stubs da frente em
  `userland/libsystem/sys_zerados.c`, com o nome demanglado. O `swift-demangle` vem de qualquer toolchain Swift
  (o de Linux 6.0.3 serve; fica fora do repositório).
- O mesmo toolchain confere a ordem dos requisitos de protocolo (`-emit-ir` de uma conformidade de teste) antes de
  montar uma tabela de testemunhas à mão. É o que faltou aos `Mc` "stub" de `docs/foundation-swift-187.md`.
- Testes de host por arquivo em `tools/fdn_*_test.c`, com o comando no topo de cada um. Nada aqui roda o build.

## Onde fica cada parte

| Parte | Arquivos |
|---|---|
| Overlay Swift (tipos-valor, metadata, testemunhas) | `fdn_tipos.c`, `fdn_meta.S`, `fdn_url.c`, `fdn_urlcomp.c`, `fdn_local.c`, `fdn_cset.c`, `fdn_valores.c`, `foundation_swift_data.c`, `fi_*.c/inc` |
| Constantes `NS*`/`kCF*` e `__CFStringMakeConstantString` | `fdn_consts.c` (este plano), `darwin.c`, `vscode_consts.c` |
| Classes ObjC da Foundation | `foundation.c`, `foundation_extra.c`, `foundation_more.c`, `kvo.c`, `plist.c`, `prefs.c`, `nsurl.c`, `string_fdn.c`, `fmt.c` |
| CoreFoundation em C | `cf_public.c`, `cf_rest.c`, `cfcollections.c`, `cfdata.c`, `cfencoding.c`, `cfrunloop.c`, `cfnotify.c` |
| ICU | `/usr/lib/libicucore.A.dylib` no disco (`tools/build-icu.ps1`, ICU4C 74.2). A Foundation chama por `dlsym` quando está carregada |

## Estado de partida (main `97c611b`, 15 nov.)

- **954** stubs da frente em `sys_zerados.c` (lista em [foundation-stubs.md](foundation-stubs.md)):
  949 Swift com módulo Foundation, 5 de `CoreFoundation._CFObject`. Mais 32 constantes C que eram ponteiro nulo
  ou função vazia (resolvidas no primeiro PR, abaixo).
- Por tipo de símbolo: 133 descritores de conformidade, 68 descritores de tipo, 56 acessores de metadata,
  52 casos de enum, 30 thunks de despacho, 59 estáticos, o resto funções e propriedades.
- Os maiores grupos: `PredicateExpressions` 98, `Data` 71, `Calendar` 61, `JSONEncoder` 40 + `JSONDecoder` 30,
  `IndexSet` 32, `URLResourceValues` 30, `DateComponents` 29, `URL` 26, `URLRequest` 25, erros bridged 18+11+10.
- Lado ObjC: as classes existem pelo nome, mas várias só têm o caminho que um app já pediu. Exemplo:
  `+[NSLocale localeWithLocaleIdentifier:]` ignora o identificador e devolve o locale atual.

## Caminho do lado Swift (depois do PR #232)

O `libswiftFoundation.dylib` real (swift-foundation, Apache 2.0, `tools/build-swift-foundation-objc.sh`) mais os fontes
de `userland/sdk/swift-objc/Foundation` dão os nomes mangled da Apple; o carregador os prefere aos stubs de
`sys_zerados.c`. Então a API Swift que falta entra como fonte Swift nessa pasta (não como C/assembly à mão), e um stub
só sai de `sys_zerados.c` quando o dylib exporta o nome. A medida por app é a dos "stubs alcançados" de
`tools/meta/placar.py`. O lado ObjC (`NS*` em C no libSystem) continua sendo o que esse Swift chama por baixo.
Compilar o dylib é trabalho pesado: só dentro de `flock /tmp/mos-pesado.lock` (`mos-regras-de-ram.md`).

## Sem sombra sobre o Foundation real (PR desta leva)

Na busca plana do carregador (`resolve()` em `kernel/compat/macho.c`) o libSystem vem antes das dylibs, então tudo o
que o libSystem define com nome `$s10Foundation…` escondia o `libswiftFoundation` real e duplicava a metadata dos tipos.
Saíram: os 798 stubs de Foundation/UTType de `sys_zerados.c` que o dylib exporta; o overlay escrito à mão
(`fdn_tipos.c`, `fdn_meta.S`, `fdn_url.c`, `fdn_urlcomp.c`, `fdn_cset.c`, `fdn_local.c`, `fdn_valores.c`,
`fdn_codigos.inc`, `fdn_tipos_ns.c`, `foundation_swift_data.c`, `string_fdn.c`) com os testes de host dele; e dos
thunks do WhatsApp (`fi_*`, `tools/gen_fi_thunks.py`) os 69 nomes de `tools/fi_swift_real.txt`, mais 2 em `fi_swift.c`
e 71 do bloco arm64 de `fi_exports.c`. O CryptoKit lê e cria `Data` por `fdn_data_bridge.c`, que chama
`Data(bytes:count:)` e `_bridgeToObjectiveC()` do dylib real (convenção conferida com o `swiftc -emit-ir`).
Restam **155** stubs da frente em `sys_zerados.c` ([foundation-stubs.md](foundation-stubs.md)).

## API Swift que faltava aos apps (leva de dez. 2026, branch `claude/pend-eduardo`)

Ponto de partida: os 553 nomes `$s…Foundation…` que `docs/lacunas/eduardo.md` (machocheck de 17 nov.) lista e o
overlay não exportava. Depois desta leva o `Foundation.o` compilado isolado define **158** deles; nenhum deles fica
mais em `sys_zerados.c` nem nos thunks `fi_*` (conferido por nome contra os dois). Restam **88** stubs da frente em
`sys_zerados.c` ([foundation-stubs.md](foundation-stubs.md)).

| Item | Onde | Verificado |
|---|---|---|
| `String.LocalizationValue` (interpolação), `String(localized:…)`, `LocalizedStringResource`, `CustomLocalizedStringResourceConvertible`, `AttributedString(localized:)` | `Foundation/Localization.swift` | compilação do módulo e nomes mangled |
| `Locale.Language` (partes, `maximalIdentifier`/`minimalIdentifier`, direção, `parent`, equivalência), `Locale.Components(identifier:)`, listas ISO, código Windows, `TimeZone.localizedName(for:locale:)` | `Foundation/LocaleLanguage.swift` sobre `fdn_loc_likely`/`fdn_loc_lcid` (ICU) | `tools/fdn_i18n_test.c` 89/89 (ICU 79 do Homebrew) |
| O resto da API de `NSString` em `StringProtocol`, `String.StandardComparator`, `String.Comparator`, `.localizedStandard` | `Foundation/StringExtras.swift` | compilação e nomes mangled |
| `AttributedString(markdown:)` (String, Data, URL, com escopo), `MarkdownParsingOptions`, `PresentationIntent`, `InlinePresentationIntent`, os atributos do `FoundationAttributes` | `Foundation/Markdown.swift` (analisador CommonMark/GFM do mOS) | `tools/markdown_hosttest.sh`: 43/43 casos iguais ao `AttributedString(markdown:)` do macOS, run a run |
| `Duration.UnitsFormatStyle`, `Duration.TimeFormatStyle`, `Attributed`, `DiscreteFormatStyle`, `.units`/`.time`, `Duration.formatted()`, `NumberFormatStyleConfiguration.Grouping` | `Foundation/DurationFormat.swift` sobre `fdn_skeleton_format` e `fdn_list_format` (ICU) | `tools/duration_hosttest.sh`: 495/495 iguais ao macOS em en_US e fr_FR; em pt_BR e de_DE, 71 textos diferem por dados do CLDR da ICU do host ("5 s" × "5 seg", estreito "2 Min." × "2min", lista com "und") |

Como foi verificado: o módulo Foundation (swift-foundation + `userland/sdk/swift-objc/Foundation`) compilado sozinho com
o `swift-frontend` 6.4.2 do Xcode e as flags do `build/swift/objc/overlays/Foundation.rsp`; os nomes exportados
conferidos com o `.swiftinterface` do SDK; os `.c` do libSystem compilados com as flags freestanding do `build.sh`.
O `-typecheck` do `OpenSwiftUICore` contra o Foundation novo deu 11 erros novos (tipos e membros ambíguos com as
cópias do `MOSFoundationExtras` e do shim de texto); com as cópias tiradas, o resultado volta aos mesmos 52 erros que a
base do branch já dá nesse mesmo arranjo isolado (pontes `String`/`NSString` com os cabeçalhos do branch sobre os
módulos de `build/` do checkout principal). Não rodou: o build completo, a VM, nenhum app, o `tools/fitest.c` (não
compila no Mac) e o libSystem arm64.

Não feito, por peso: a API de `NSDecimal` (o `Decimal` do swift-foundation é struct Swift, não o `__C.NSDecimal` da
Apple; mudar é desenho de ABI), `AttributedString(NSAttributedString)` (o `NSAttributedString` mora no
`MOSFoundationExtras`/UIKit), `Date.FormatStyle` e o resto do `NumberFormatStyleConfiguration` (`Precision`),
`ByteCountFormatStyle`, `URLResourceValues` de volume, `Measurement`, `AffineTransform` e as variantes async de
`URLSession`. O `Attributed` dos estilos de `Duration` devolve o texto sem os atributos de campo.

## Fora da frente (combinado com o dono)

- `kCFNetwork*`, `kCFStream*` (proxy, SOCKS, socket nativo), `NSURLSession`/`URLSession` async, WebSocket: Patricia.
- Bookmarks e aliases (`CFURLCreateBookmarkData`, resolução), xattrs reais e FSEvents: Vinicius. `NSFileManager` e
  `URLResourceValues` usam o que ele expor.
- Símbolos de outros módulos que só citam Foundation no tipo (UIKit, Combine, CloudKit): Ricardo e Natalia.
- `swift_*`, stdlib, Dispatch: Fernanda. XPC C (`xpc_*`): Renata; `NSXPCConnection` em cima dele é desta frente.

## Ordem de trabalho

Cada item sai com teste de host e PR próprio. Ao fechar um, o inventário é regerado.

1. ✅ Constantes C (`NSLocale*`, `NSURL*Key`, `NSStringTransform*`, `kCFURL*`, `kCFErrorLocalizedFailureReasonKey`,
   `NSMallocException`, `NSPresentationIntentAttributeName`, `NSStreamFileCurrentOffsetKey`) e
   `__CFStringMakeConstantString` com internação. Teste: `tools/fdn_consts_test.c` (14/14).
2. Erros bridged: conformidades `Error`, `_BridgedStoredNSError`, `_ErrorCodeProtocol`, `CustomNSError`,
   `LocalizedError` de `CocoaError`, `URLError`, `POSIXError`, com a ordem dos requisitos conferida no toolchain.
3. `Data` completa (71) + `__DataStorage`, `DataProtocol`, `ContiguousBytes`; `IndexSet` (32), `IndexPath` (12).
4. ✅ ICU no build de Linux: `tools/build-icu.sh` (porte do `.ps1`, ICU4C 74.2 com SHA-256 fixado, 2 jobs) gera
   `/usr/lib/libicucore.A.dylib` (nomes sem versão, como a da Apple) e `/usr/share/icu/icudt74l.dat`; o `tools/build.sh`
   o chama e falha se não compilar. Conferido: 445 fontes, dylib de 5 MiB ligada à `libc++` e ao `libSystem`.
   ✅ Lado ObjC/CF de locale, fuso e calendário (`fdn_icu.c`, `fdn_i18n_core.c`, `fdn_i18n.c`): `NSLocale` com o
   identificador de verdade (partes, nomes localizados, separadores, moeda, aspas, sistema métrico, direção, listas ISO),
   `NSTimeZone` com o tzdata da ICU (desvio e horário de verão por data, abreviação, nomes localizados, transições,
   fuso do sistema por `TZ`, `/etc/localtime` ou `fuso=` em `com.mos.sistema.cfg`), `NSCalendar` com todos os
   calendários da ICU (componentes, montagem, soma com e sem wrap, diferença, faixas, ordinalidade, intervalos,
   fim de semana, busca de próxima data, símbolos) e `NSDateComponents` completo; `CFLocale*`, `CFTimeZone*`,
   `CFCalendar*` (com o descritor de componentes variádico) e `CFGregorianDate`/`CFAbsoluteTime*` sobre os mesmos
   objetos. As cópias antigas em `nsurl.c`, `foundation_extra.c`, `cf_public.c`, `cf_rest.c`, `cli.c`,
   `compat_agentes.c` e `vscode_cf.c` saíram. Teste: `tools/fdn_i18n_test.c` 81/81 contra a ICU do host.
   Falta do lado Swift: `Calendar`/`Locale`/`TimeZone` vêm do `libswiftFoundation` real (item 14).
5. ✅ Formatters (`fdn_fmt_core.c`, `fdn_formatters.c`): `NSDateFormatter` (estilos, formato, template, relativo,
   leniente, século de dois dígitos, símbolos), `NSISO8601DateFormatter` (todas as opções), `NSNumberFormatter`
   (todos os estilos, padrões, símbolos, prefixos, dígitos, arredondamento, multiplicador, mínimo/máximo, decimal),
   `NSByteCountFormatter`, `NSDateComponentsFormatter` (os seis estilos, regras de zero, contagem máxima, frases),
   `NSRelativeDateTimeFormatter`, `NSListFormatter`, `NSDateIntervalFormatter`, `NSPersonNameComponentsFormatter`,
   as classes `NSDateInterval` e `NSPersonNameComponents`, e `CFDateFormatter*`/`CFNumberFormatter*` com as chaves.
   Teste: `tools/fdn_fmt_test.c` 54/54 (textos do macOS). `NSMeasurementFormatter` entra com `NSUnit`/`NSMeasurement`.
6. Codable: `JSONEncoder`/`JSONDecoder` (70) e `PropertyListEncoder`/`Decoder` com os containers keyed/unkeyed/
   single-value e as estratégias de data, dados, chave e ponto flutuante.
7. `URL` (26), `URLComponents`, `URLQueryItem`, `URLRequest` (25), `URLResourceValues` (30), `URLError`.
8. Lado ObjC ✅ (ver "NSPredicate, NSExpression e KVC de coleção", abaixo): `NSPredicate`/`NSExpression`/
   `NSComparisonPredicate`/`NSCompoundPredicate` e `NSSortDescriptor`. `#Predicate` Swift ✅ em parte (ver
   "#Predicate e KVO do Swift", abaixo): avaliação, descrição, `Predicate(all:)`/`(any:)`, as comparações de String,
   `NSPredicate(_:)`/`NSExpression(_:)`, `NSExpression(format:_:)` e `(forKeyPath:)`. Falta o arquivamento Codable.
9. Operadores de coleção do KVC ✅ (mesma seção). KVO do Swift ✅ em parte (mesma seção nova): `observe` com
   `kind`/`indexes`/`isPrior`, `willChange`/`didChange` por KeyPath (simples, de índice e de conjunto),
   `changes(for:options:)`, `NSKeyValueObservingCustomization` ligado ao KVO (seção "Rodada 5", abaixo). Falta
   `NSUserDefaults` com KVO por chave.
10. `NSString`/`CFString` completos (UTF-16 de verdade, comparação com locale, `rangeOfString:options:`, normalização,
    transformações pelo ICU), `NSScanner` (10), `NSAttributedString`/`AttributedString` e `AttributeScopes`.
11. `NSFileManager` (enumeração, cópia/movimento, atributos, `URLsForDirectory`), `NSFileHandle` (9), `NSTask`/`NSPipe`,
    `NSProgress` (5), `NSRunLoop` (8), `NSTimer` (5), `NSNotificationCenter` Swift (13, inclusive `notifications(named:)`).
12. `NSKeyedArchiver`/`NSKeyedUnarchiver`, `NSCoder` Swift (5), `NSSecureCoding`.
13. `NSXPCConnection`/`NSXPCListener`/`NSXPCInterface` sobre o `xpc_*` da Renata.
14. O resto do inventário (pontes `_ObjectiveCBridgeable` de `NSArray`/`NSDictionary`/`NSSet`/`NSNumber`/`NSString`,
    `_NSRange`, `KeyPathComparator`, `SortOrder`, `AsyncLineSequence`, `NSUndoManager`) até `foundation-stubs.md` zerar.
15. Build final uma vez pela fila (`build-final.sh`), corrigir o que quebrar.

## NSPredicate, NSExpression e KVC de coleção (leva de 14 dez. 2026)

Entrou (commits `2e2aa383`, `7c17a725`, `cd1969cb`; os primeiros cortes do núcleo, do teste e do oráculo foram
levados sem querer nos commits de outras sessões `a4eb739c`, `fa59a4f6` e `92e06dee`):

- Núcleo sem ObjC `userland/libsystem/fdn_pred_core.c` (+ `.h`): a gramática inteira do formato (OR < AND < NOT,
  `&&`/`||`/`!`, cadeias do mesmo tipo achatadas como o macOS faz, `NOT NOT` some, `NONE` vira `NOT ANY`, `SOME` = `ANY`;
  todos os operadores com `[cdnl]`, `BETWEEN`, `IN`, `CONTAINS`, `UTI-*`; aritmética `+ - * / **` com a associatividade
  da Apple, menos unário, `[FIRST]`/`[LAST]`/`[SIZE]`/`[n]`/`["chave"]`, `SUBQUERY`, `TERNARY`, `CAST` resolvido na
  análise, `FUNCTION`, `UNION`/`INTERSECT`/`MINUS`, agregados, `$variável`, `%@ %K %d %i %ld %lu %lld %u %f %g %s %c`,
  as 38 funções do `_NSPredicateUtilities` e recusa das outras, `#` nas palavras reservadas do caminho); o texto de
  `predicateFormat`/`description` como o macOS escreve; avaliação com as regras do macOS (nil × NSNull, coleções em
  `ANY`/`ALL`, `[cd]`, inteiro × real, erros e o nome da exceção de cada um); substituição de variáveis (a que falta
  fica e só dá erro ao avaliar); igualdade e hash.
- `fdn_kvc_core.c`: `valueForKey:` de array (nil vira NSNull), set e ordered set (nil some), `valueForKeyPath:` com
  `@count`, `@sum`/`@avg` em NSDecimal (o `@avg` corta os dígitos que sobram, como o macOS), `@min`/`@max`,
  `@unionOfObjects`, `@distinctUnionOfObjects`, `@unionOfArrays`, `@distinctUnionOfArrays`, `@distinctUnionOfSets`.
- Glue ObjC: `fdn_kvc.c` (tabela `cx_fv_ops` sobre os objetos; `NSArray`/`NSSet`/`NSOrderedSet` ganham
  `valueForKey:`, `valueForKeyPath:` e `setValue:forKey:` — antes o `NSArray` caía no `NSObject` e não mapeava;
  `NSObject valueForKeyPath:` passa o resto do caminho ao objeto do meio; `NSDictionary valueForKey:` com a regra do
  `@`; `NSNull valueForKey:` devolve o NSNull), `fdn_predicate.c` (os métodos públicos das quatro classes por cima das
  de `foundation_more.c`, inclusive `predicateWithFormat:arguments:`, `predicateWithBlock:`, os acessores de
  `NSComparisonPredicate`/`NSCompoundPredicate` e as 16 fábricas de `NSExpression`) e `fdn_sortdesc.c`
  (`NSSortDescriptor` com caminho de chave, seletor, comparador, `reversedSortDescriptor`, nil/NSNull primeiro).
  Os três são chamados do fim de `cx_fdn_coll_init`.

Medido:

- Teste de host `tools/fdn_pred_hosttest.sh` (no `tools/build.sh` desde `cd1969cb`): 437 casos de
  `tools/fdn_pred_casos.txt` (predicados, expressões, substituição, filtro e caminhos com operadores). No macOS o
  oráculo `tools/fdn_pred_oraculo.m` roda os casos na Foundation do sistema e a saída tem de bater com
  `tools/fdn_pred_esperado.txt`; o núcleo deu **437/437 iguais ao macOS** (host macOS, Darwin 27.2, clang do Xcode),
  também sem erro com `-fsanitize=address,undefined`.
- Os cinco `.c` novos compilam com o `zig cc -target x86_64-freestanding-none` do libSystem; `tools/libsystem-dupcheck.sh`
  não acusa definição dupla e todos os símbolos de que eles precisam existem no `build/libSystem.mos` atual.

Não executado: o glue ObjC (`fdn_kvc.c`, `fdn_predicate.c`, `fdn_sortdesc.c`) não rodou — nem na VM nem em app
(sem build completo nesta leva); o libSystem arm64 não foi compilado; o `NSSortDescriptor` só foi conferido contra o
macOS à mão (`compareObject:toObject:`, description, nil primeiro), sem teste automático. Ficam de fora
(nesta leva; o `#Predicate` Swift e os dois `NSExpression` do overlay entraram depois, ver a seção seguinte):
`UTI-CONFORMS-TO` de verdade (hoje compara por igualdade), `MATCHES` usa o
`rangeOfString:options:` com `NSRegularExpressionSearch` do `fdn_string.c` (no teste de host o regex é o POSIX do
host, com padrões em que os dois concordam) e o código velho de predicado em `foundation_more.c`, que ficou sem uso
(os métodos novos valem por cima) e pode sair numa limpeza da frente.

## #Predicate e KVO do Swift (overlay Foundation, 14 dez. 2026)

Entrou (os arquivos foram levados pelos commits manuais `926efd6e`, `e0d487f3`, `2ba7e777`, `db20356c` e `1638df8f`,
junto com trabalho de outras frentes; o `tools/build.sh` com o teste novo é o `4ad106ee`):

- `tools/build-swift-foundation-objc.sh`: o preparo do swift-foundation abre os blocos `#if FOUNDATION_FRAMEWORK` de
  `PredicateEvaluation.swift` (`PredicateEvaluate`, o `#Predicate` dentro de outro), `StringComparison.swift`
  (`caseInsensitiveCompare`), `Predicate.swift` (`Predicate(all:)`/`Predicate(any:)`) e `Predicate+Description.swift`,
  e traz `FoundationInternationalization/Predicate/LocalizedString.swift` (`localizedCompare`,
  `localizedStandardContains`), com `-D MOS_PREDICATE`. O código é o do swift-foundation (Apache 2.0).
- `Foundation/PredicateMOS.swift`: `Predicate: Codable` e `Expression: Codable` (pedidos pelo `PredicateEvaluate`),
  `NSExpression(format:_:)` com `CVarArg` (o mesmo `_mosPredicateArguments` do `NSPredicate(format:_:)`) e
  `NSExpression(forKeyPath:)` com KeyPath `@objc`.
- `Foundation/PredicateNSConversion.swift`: `NSPredicate(_: Predicate<T>)` e `NSExpression(_: Expression<T, U>)`, a
  conversão com as regras do macOS: entrada = `SELF`, laços em `SUBQUERY` com `$_local_N`, `count`/`isEmpty`/
  `first`/`last` em `@count`/`length`/`[FIRST]`/`[LAST]`, operadores, `BETWEEN`/`IN`, funções aritméticas,
  `TERNARY` para `?:`/`??`/`flatMap`, as comparações de String com `[c]`/`[l]`/`[cdl]`, pedaço sem conversão avaliado
  como constante se o valor for de um tipo aceito, e `nil` quando nada serve. A árvore sai das fábricas ObjC do
  `fdn_predicate.c` pelo `objc_msgSend`.
- `Foundation/KVO.swift`: `NSKeyValueObservedChange` com `kind`, `indexes` e `isPrior`; a observação guarda o objeto
  fraco e o bloco recebe o objeto que o KVO manda; `invalidate()` `@objc`; `willChangeValue(for:)`/`didChangeValue(for:)`,
  `willChange(_:valuesAt:for:)`/`didChange` e `willChangeValue(for:withSetMutation:using:)`/`didChange...` pelos
  métodos ObjC do mesmo nome (cai no `willChangeValueForKey:` se o objeto não tem a variante); `changes(for:options:)`
  (`NSObject.KeyValueObservedChanges`, `AsyncSequence` com buffer sem limite); o protocolo
  `NSKeyValueObservingCustomization`. `Foundation.h` do overlay ganhou `NSKeyValueChange`, `NSKeyValueSetMutationKind`,
  `NSExpression` e `-[NSPredicate predicateFormat]`/`evaluateWithObject:substitutionVariables:`.

Medido (host macOS, Darwin 27.2, Xcode com swift-frontend 6.4.2; overlay compilado só com
`tools/build-swift-foundation-objc.sh Foundation` em `build/frentes/fdn-swift`, 0 erros, `libswiftFoundation` ligado):

- `tools/fdn_predconv_hosttest.sh` (no `tools/build.sh`; só roda no macOS): o `PredicateNSConversion.swift` compilado
  contra o Foundation do sistema, 33 `#Predicate` convertidos pelo nosso código e pelo `NSPredicate(_:)` da Apple, com
  o `predicateFormat` igual e a mesma avaliação em 3 objetos: **33/33**. Dois achados do oráculo: no macOS 26/27 o
  `NSPredicate(_:)` aborta com "Array index out of range" para `first`/`last` de coleção (o caso compara com o
  `NSPredicate(format:)` do mesmo texto), e `(1..<20).contains(x)` vira `BETWEEN {1, ..., 19}`, que lança ao avaliar
  (o nosso faz o mesmo; o caso só compara o texto).
- Símbolos contra o `Foundation.tbd` do MacOSX.sdk (`llvm-nm` do `Foundation.o`): ausentes com `Predicate` no nome
  249 → 159 (de 1175), com `Expression` 226 → 136 (de 1122), com `KeyValue` 37 → 4 (de 77). Os 13 símbolos de
  `PredicateExpressions`, `_KeyValueCodingAndObserving` e `NSExpression` que estão vazios em `sys_zerados.c` agora são
  definidos pelo overlay.
- Cliente: um `.swift` com `#Predicate` (capturas, `localizedStandardContains`, `caseInsensitiveCompare`, `#Predicate`
  aninhado, `Predicate(all:)`/`(any:)`), `NSPredicate(p)`, `NSExpression(format:)`/`(forKeyPath:)`, `#Expression` →
  `NSExpression`, e KVO (`observe` com `.prior`/`.initial`, as seis variantes de will/didChange) compilado pelo SDK da
  Apple (`-target x86_64-apple-macos27`) importa 85 símbolos do Foundation: **85/85 definidos** no nosso
  `Foundation.o` (antes desta leva faltavam 27). O mesmo cliente compila contra o `Foundation.swiftmodule` do mOS
  (com o plugin `FoundationMacros` do Xcode) e os 89 imports dele também estão todos definidos.

Stub ou parcial: `Predicate`/`Expression` `Codable` lançam `EncodingError`/`DecodingError` (o arquivamento de verdade
pede o `PredicateCodableConfiguration`, que depende do módulo privado `ReflectionInternal`; faltam os símbolos de
`EncodableWithConfiguration`/`DecodableWithConfiguration`); `NSKeyValueObservingCustomization` só é declarado (o
`kvo.c` não consulta); `CocoaError.Code.KeyValueValidationError` falta. (As variantes de índice e de conjunto do
will/didChange já não caem no `willChangeValueForKey:`: o `kvo.c` as tem desde o `fc8d5753`, ver a seção "KVO em C".) A maior parte do que ainda falta em
`Predicate`/`Expression` são witness tables `WP` de conformidades condicionais, que o nosso compilador emite como
padrão (`Wp`).

Não executado: nada rodou na VM nem em app; o KVO não tem teste que execute (só compilação e símbolos); o overlay arm64
não foi compilado; o `tools/build-swift-foundation-objc.ps1` (Windows) não ganhou o mesmo preparo do `#Predicate`; os 13 stubs de `sys_zerados.c` continuam
lá (são de outra frente; não foi conferido se o carregador prefere o stub do libSystem ao símbolo do dylib). Saíram
depois, no `feacd493` (seção "KVO em C").

## Rodada 5 do overlay Swift (14 dez. 2026)

Entrou:

- `47ced3e9`: o `tools/build-swift-foundation-objc.ps1` ganhou o mesmo preparo do `#Predicate` do `.sh`: a lista
  `pred_blocks` (os mesmos 5 arquivos e o mesmo bloco de cada um), o `LocalizedString.swift` do
  `FoundationInternationalization`, a troca do `#if !FOUNDATION_FRAMEWORK` do `Bundle+Stub.swift` e `-D MOS_PREDICATE`.
- `5ff986e2`: `Foundation/KVOCustomization.swift` liga o `NSKeyValueObservingCustomization` ao `kvo.c`, como a
  `_KVOKeyPathBridgeMachinery` da Apple. O `_mosKVCPath` (usado por `observe`, `will/didChangeValue(for:)` e pelas
  variantes) registra cada KeyPath numa tabela global caminho → `AnyKeyPath`. No primeiro uso, os IMPs de
  `+keyPathsForValuesAffectingValueForKey:` e `+automaticallyNotifiesObserversForKey:` do `NSObject` são trocados por
  uma ponte (`class_replaceMethod` na metaclasse, com o IMP de antes guardado). Se a classe adota o protocolo e a chave
  está na tabela, vale o método Swift, e só ele: `+keyPathsForValuesAffecting<Chave>` e
  `+automaticallyNotifiesObserversOf<Chave>` deixam de ser consultados. Senão, vale o IMP de antes (o do `kvo.c`). O
  `kvo.c` não mudou: ele já chama os dois métodos pelo `objc_msgSend` na classe do objeto. O protocolo e o `_mosKVCPath`
  saíram do `KVO.swift`.

Medido (host macOS, Darwin 27.2, Xcode com swift-frontend 6.4.2):

- `tools/fdn_kvocustom_hosttest.sh` (no `tools/build.sh`; só roda no macOS): o `KVOCustomization.swift` compilado contra
  o Foundation do sistema, com o protocolo do módulo de teste escondendo o da Apple. O mesmo cenário roda duas vezes,
  uma com o protocolo e o `observe` da Apple e outra com a ponte do overlay. O cenário tem dependente por KeyPath,
  dependente transitivo por um `+keyPathsForValuesAffecting<Chave>` intermediário, automático desligado pelo protocolo,
  um protocolo que vence os dois métodos ObjC, chaves só por String e will/did manual. Resultado: **12/12 notificações
  iguais** linha a linha (chave, kind, new, prior).
- Overlay compilado só com `MOS_SWIFT_BUILD=build/frentes/r5-fdnswift/swift tools/build-swift-foundation-objc.sh
  Foundation`, em x86_64 e em arm64 (`MOS_ARCH=arm64`, primeira vez com `-D MOS_PREDICATE`): 0 erros nos dois,
  `libswiftFoundation.dylib` ligado nos dois (o zig cai no clang++ do Xcode, como já acontecia).
- Símbolos contra o `Foundation.tbd` do MacOSX.sdk (`llvm-nm -gU` do `Foundation.o`): x86_64 e arm64 dão os mesmos
  números: ausentes com `Predicate` no nome 159 de 1175, com `Expression` 136 de 1122, com `KeyValue` 3 de 76 (os 3 são
  `protocol requirements base descriptor` dos protocolos vazios `_KeyValueCodingAndObserving*`). No arm64 eram
  249/226/36 no `build/swift/objc-arm64` anterior (sem `MOS_PREDICATE`). Os nomes com `Predicate`, `Expression` ou
  `KeyValue` definidos são os mesmos nos dois `.o` (`comm`: 0 diferenças).
- Cliente com `NSKeyValueObservingCustomization`, `observe(.prior)` e `will/didChangeValue(for:)`, compilado pelo SDK da
  Apple para `x86_64-apple-macos27` e `arm64-apple-macos27`: **9/9 imports do Foundation definidos** no `Foundation.o`
  de cada arquitetura. Os 11 nomes de `PredicateExpressions`/`_KeyValueCodingAndObserving`/`NSExpression` que o
  `feacd493` tirou do `sys_zerados.c` estão definidos no `libswiftFoundation.dylib` arm64.

Stub ou parcial: `Predicate`/`Expression` `Codable` continuam lançando erro. O arquivamento de verdade é o código de
`Predicate/Archiving` do swift-foundation (`PredicateCodableConfiguration`, `PredicateExpressionConstruction`,
`EncodingContainers+PredicateExpression`, ~950 linhas), e ele pede o módulo privado `ReflectionInternal`: `Type`,
`PartialType`, `GenericArguments` e a montagem de um tipo genérico a partir do descritor e dos argumentos. Pede também
os blocos `FOUNDATION_FRAMEWORK` do `_ThreadLocal[.predicateArchivingState]` em `PredicateExpressions.Variable` e
`.KeyPath`. Escrever esse módulo de reflexão por cima dos metadados do runtime Swift não coube nesta rodada. Na tabela da
ponte do KVO, a chave é só o caminho, então dois tipos com uma propriedade de mesmo nome dividem a entrada, como na
Apple.

Não executado: nada rodou na VM nem num app. O `.ps1` não rodou (não há PowerShell neste Mac). A ponte do KVO só rodou
sobre o KVO da Apple, no host; sobre o `kvo.c` do mOS ela não foi executada (só compilada no overlay das duas
arquiteturas). O `libswiftFoundation.dylib` arm64 não foi carregado por um processo traduzido.

## KVO em C (`kvo.c`, 14 dez. 2026)

Entrou (`fc8d5753`, teste em `0e08fc90`):

- `willChange:valuesAtIndexes:forKey:` / `didChange:valuesAtIndexes:forKey:`: `NSKeyValueChangeKindKey` 2/3/4
  (inserção, remoção, troca) com `NSKeyValueChangeIndexesKey`; o velho vai só na remoção e na troca, o novo só na
  inserção e na troca, como `NSArray` dos objetos nos índices (`objectsAtIndexes:` do valor da chave). A notificação
  prévia leva o `kind`, os índices e o velho.
- `willChangeValueForKey:withSetMutation:usingObjects:` / `didChange...`: união = kind 2 com o novo = objetos que ainda
  não estavam; menos = kind 3 com o velho = os objetos que estavam; interseção = kind 3 com os que não estão nos
  objetos; troca do conjunto = kind 4 com os que saíram (velho) e os que entraram (novo), em `NSSet`.
- `+keyPathsForValuesAffectingValueForKey:` (padrão: `+keyPathsForValuesAffecting<Chave>`, senão o conjunto vazio),
  transitivo e sem repetir notificação; vale também quando a classe sobrescreve o método genérico. O setter das chaves
  de que a observada depende também é interceptado. O dependente recebe kind 1 com o valor do caminho dele, inclusive
  quando a mudança de origem é de índice ou de conjunto.
- `+automaticallyNotifiesObserversForKey:` (padrão: `+automaticallyNotifiesObserversOf<Chave>`, senão `YES`) desliga a
  notificação do setter interceptado, inclusive para os dependentes daquela chave; will/did manuais notificam sempre.
- Ordem do Cocoa: no will os observadores são chamados na ordem de registro, no did na ordem inversa.
  `removeObserver:forKeyPath:` sem contexto tira só o registro mais recente (antes tirava todos). `Initial` sem `New`
  manda só `{kind = 1}`.

Medido (host macOS, Darwin 27.2, arm64, clang do Xcode): `tools/kvo_hosttest.sh` (no `tools/build.sh`; só roda no
macOS) compila o `kvo.c` com os cabeçalhos do libSystem, liga com a Foundation do sistema (os `cx_*` em
`tools/kvo_hosttest_shims.m`) e roda o mesmo programa duas vezes: com o KVO da Foundation e com o do `kvo.c` trocado
no `NSObject`. As 15 situações (setter de objeto e de `double`, `Prior`, `Initial`, dependentes direto, transitivo e
pelo método genérico, `automaticallyNotifiesObservers*`, índices, as quatro mutações de conjunto, dependente de chave
com índice, contextos, ordem, remoção) dão **62/62 notificações iguais** linha a linha (ordem, `kind`, `new`, `old`,
`indexes`, `notificationIsPrior`, contexto). O `kvo.c` compila para `x86_64-freestanding-none` e
`aarch64-freestanding-none` com os flags do libSystem.

`sys_zerados.c` (`feacd493`): saíram os 13 vazios de `PredicateExpressions` (9), `_KeyValueCodingAndObserving` (2) e
`NSExpression` (2). Conferido no `kernel/compat/macho.c` (`resolve`): com o ordinal de uma dylib carregada a busca vai
primeiro na dylib (o `libswiftFoundation.dylib` entra no lugar do `Foundation.framework`), mas na busca plana (ordinal
-2, ou dylib ausente) o libSystem vem antes das dylibs, e o stub esconderia o símbolo do overlay. Os 13 estão
definidos no `libswiftFoundation.dylib` x86_64 de `build/frentes/pend` e de `build/frentes/fdn-swift` (`nm -gU`). Sem o
overlay no disco, o import cai no `missing_stub` do carregador (função que volta na hora; nome com cara de dado lê 0)
e entra na lista de ausentes.
`docs/foundation-stubs.md` foi regerado pelo `tools/fdn-inventario.py`: 67 stubs (os outros 8 a menos em relação aos 88
já tinham saído do `sys_zerados.c` em commits de outras frentes).

Stub ou parcial (até a rodada 4; o que a rodada 5 resolveu está na subseção abaixo): só o primeiro componente de um
caminho `a.b` era observado; caminho de vários níveis em `keyPathsForValuesAffecting<Chave>` valia só pelo primeiro
componente; setter com struct não era interceptado; não havia proxy `mutableArrayValueForKey:`/`mutableSetValueForKey:`
no libSystem; a pilha de mudanças em curso era global. `NSKeyValueObservingCustomization` do overlay Swift passa pelo
`kvo.c` desde a rodada 5 (seção acima); o KVO por chave do `NSUserDefaults` (`foundation.c`) é outro código e não ganhou
nada disto.

Não executado: nada rodou na VM nem num app; o libSystem inteiro não foi ligado com o `kvo.c` novo (só o objeto
compilado; o `tools/libsystem-dupcheck.sh` não acusou definição nova duplicada); o `libsystem_blob.S` não foi
recompilado; o overlay arm64 não existe e o caminho desses 13 símbolos num processo ARM64 não foi conferido.

### KVO em C, rodada 5 (`c532a1f5`, `5d2a10a3`)

Entrou:

- **Caminhos `a.b.c` de vários níveis** (`kvo.c`): um registro virou uma árvore de nós. A raiz observa `a` no objeto; o
  resto do caminho vira um nó no valor de `a`, e assim por diante. Quando `a` muda, os nós de baixo são refeitos no
  valor novo (o valor velho deixa de notificar). Mudança no meio ou no fim chega a quem observa `a.b.c` com kind 1 e o
  valor do caminho inteiro (`<null>` quando um objeto do meio é `nil`); mudança de índice no último componente
  (`willChange:valuesAtIndexes:forKey:` no objeto do meio) chega com o kind e os índices dela, como no Cocoa.
- **`keyPathsForValuesAffecting<Chave>` com caminho de vários níveis**: o caminho vira um elo do nó, refeito quando o
  primeiro componente muda; o dependente recebe kind 1.
- **Setter com struct**: até 16 bytes (`NSRange`, `CGPoint`, `CGSize`) e, no arm64, os agregados homogêneos de ponto
  flutuante (`CGRect` em d0..d3) vão pelo trampolim comum, que agora repassa 4 inteiros e 4 doubles; struct maior que
  16 bytes (`CGRect` no x86_64, que vai na pilha; struct não homogênea no arm64, que vai por referência) passa por um
  trampolim do tamanho dela, de 24 a 64 bytes. Tamanho pelo `NSGetSizeAndAlignment`; alinhamento acima de 8, união e
  vetor não são interceptados.
- **Pilha de mudanças por thread**: cada entrada guarda o `pthread_self()`, e o did casa com o topo da mesma thread;
  a pilha passou a ser mexida sob a trava.
- **Métodos de mutação de coleção interceptados** (`kvo.c`, como o `NSKVONotifying_*`): `insertObject:in<Chave>AtIndex:`,
  `insert<Chave>:atIndexes:`, `removeObjectFrom<Chave>AtIndex:`, `remove<Chave>AtIndexes:`,
  `replaceObjectIn<Chave>AtIndex:withObject:`, `replace<Chave>AtIndexes:with<Chave>:` mandam will/did de índice;
  `add<Chave>Object:`, `add<Chave>:`, `remove<Chave>Object:`, `remove<Chave>:`, `intersect<Chave>:` mandam will/did de
  conjunto. Respeitam `automaticallyNotifiesObserversForKey:`.
- **Proxies** (`kvo_colecao.c`, novo): `mutableArrayValueForKey:`, `mutableSetValueForKey:`,
  `mutableOrderedSetValueForKey:` e as três `...ForKeyPath:` no `NSObject` (antes não existiam no libSystem). O proxy
  responde `isKindOfClass:` da coleção, lê o valor atual da chave (o resto vai por `forwardingTargetForSelector:`) e
  escreve pelo caminho do Cocoa: métodos de mutação do objeto; senão `set<Chave>:` com cópia mutável; senão a coleção
  da variável de instância, no lugar. Nos três caminhos o proxy manda uma notificação de índice ou de conjunto por
  operação e chama o acessor original sem a interceptação (`cx_kvo_original_imp`), como o Cocoa chama o da classe
  original: o observador recebe kind 2/3/4 mesmo quando a escrita vai pelo setter. Medido no macOS e copiado:
  `addObjectsFromArray:`, `removeAllObjects` (de trás para a frente), `removeObject:`/`removeObjectsInArray:` e
  `removeObjectsInRange:` (o primeiro do intervalo, `len` vezes) dão uma notificação por objeto;
  `insertObjects:atIndexes:` dá uma só; no conjunto ordenado, objeto repetido dá inserção com índices vazios; no
  conjunto, `setSet:` dá um kind 4 só e `removeAllObjects` um kind 3 só.

Medido (host macOS, Darwin 27.2, arm64, clang do Xcode, e x86_64 pelo Rosetta): `tools/kvo_hosttest.sh` agora compila
`kvo.c` e `kvo_colecao.c` e roda nas duas arquiteturas. Os cenários 16 a 26 do `tools/kvo_hosttest.m` (caminho de dois
e de três níveis com troca do objeto do meio, `nil` no meio e remoção; índices no fim do caminho; dependência de vários
níveis com `Prior`; setter com `NSRange`, `NSRect`, `NSPoint`, `NSSize` e struct de 24 bytes; duas threads com
will/did intercalados na mesma chave; os três proxies pelos três caminhos; `mutableArrayValueForKeyPath:` num caminho
observado) somam-se aos 15 antigos: **290/290 notificações iguais** à Foundation do macOS em arm64 e **290/290** em
x86_64, linha a linha. `kvo.c` e `kvo_colecao.c` compilam sem aviso (`-Wall`) para `x86_64-freestanding-none` e
`aarch64-freestanding-none` com os flags do libSystem; o `tools/libsystem-dupcheck.sh` não acusou definição duplicada.

Stub ou parcial: o proxy não implementa toda a API da coleção mutável (`sortUsingSelector:`, `exchangeObjectAtIndex:`,
`filterUsingPredicate:`... vão para a coleção atual por `forwardingTargetForSelector:` e mudam sem notificação; no modo
setter a coleção atual é imutável e essas chamadas falham); `setArray:` é `removeAllObjects` + `addObjectsFromArray:`
(igual ao macOS nos cenários 21 a 23, com uma notificação por objeto); sem acessor, sem setter e sem variável mutável o proxy não
escreve nada (o Cocoa lança `valueForUndefinedKey:`). Os elos de um caminho só são refeitos quando a própria chave do
meio muda, não quando muda uma chave de que ela depende. Trampolim de setter numa subclasse que chama `[super set...]`
de um setter também interceptado na superclasse entra em laço (o `hook_for` acha o gancho da subclasse de novo); isso
já valia antes e não foi tratado. A busca de interceptação por nome pode pegar um método que não é de coleção
(`add<Chave>:` com uma chave que coincide com outro método), como no Cocoa.

Não executado: nada rodou na VM nem num app; o libSystem inteiro não foi ligado com os dois arquivos (só os objetos);
o KVC do próprio libSystem (`valueForKey:` de variável de instância, `mutableCopy` das coleções do mOS) não entrou no
teste, que usa o KVC e as coleções da Foundation do macOS.
