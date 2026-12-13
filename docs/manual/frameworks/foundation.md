# Foundation e CoreFoundation

Este capítulo mostra como o mOS atende o Foundation e o CoreFoundation que um app de macOS importa. Vale para o lado ObjC/C, para o lado Swift (`URL`, `Data`, `JSONDecoder`...) e para os serviços de sistema que um app enxerga pelo Foundation: preferências, bookmarks, quarentena, FSEvents, notificações ao usuário, apps em execução e a abertura de URLs pelo Launch Services.

Fora daqui:

- O carregador Mach-O, o libSystem como binário, os runtimes ObjC/Swift/C++, a libdispatch e a interface XNU: [../compatibilidade/README.md](../compatibilidade/README.md).
- `NSURLSession`/`URLSession`, CFNetwork (`CFHTTP*`, `CFStream` de rede, `CFHost`, proxy/PAC), `NSXPCConnection`, TCC, Gatekeeper e Keychain: [rede-e-seguranca.md](rede-e-seguranca.md).
- O banco do Launch Services no kernel: [../arquivos/launch-services.md](../arquivos/launch-services.md). O journal de FSEvents no VFS: [../arquivos/vfs.md](../arquivos/vfs.md).
- `NSAttributedString` desenhado, `NSTextStorage`, run loop do `NSApplication`: [appkit-e-janelas.md](appkit-e-janelas.md). Combine e SwiftUI: [swiftui-e-uikit.md](swiftui-e-uikit.md). UserNotifications aparece também no inventário de [outros-frameworks.md](outros-frameworks.md).
- Como cada app real se comporta: [estado-dos-apps.md](estado-dos-apps.md).

Convenção de estado: **implementado** (com o arquivo), **testado** (onde, com placar, fonte e data), **stub** (o que devolve), **não testado** (escrito e compilado, sem execução registrada). Os placares com data de 13 dez. 2026 foram rodados para este capítulo no Mac, com o clang do Xcode, a partir do comando que fica no topo de cada teste. Os outros vêm do documento ou do commit citado.

## Mapa rápido

| Parte | Código | Estado em uma frase |
|---|---|---|
| Runtime ObjC que tudo usa | [objc.c](../../../userland/libsystem/objc.c) | Detalhado em [../compatibilidade/README.md](../compatibilidade/README.md). Aqui só importa que as classes do Foundation são registradas em C no boot dele |
| Classes base (`NSObject`, `NSString`, `NSArray`, `NSDictionary`, `NSNumber`, `NSData`, `NSDate`, `NSUserDefaults`, `NSBundle`, `NSFileManager`, `NSProcessInfo`...) | [foundation.c](../../../userland/libsystem/foundation.c), [foundation.h](../../../userland/libsystem/foundation.h) | Reais. Os arquivos `fdn_*.c` completam cada classe por cima |
| Texto (`NSString` em UTF-16, codificações, `NSCharacterSet`, `NSScanner`, `NSAttributedString`) | [fdn_string.c](../../../userland/libsystem/fdn_string.c), [fdn_string_enc.c](../../../userland/libsystem/fdn_string_enc.c), [fdn_text_core.c](../../../userland/libsystem/fdn_text_core.c), [fdn_charset.c](../../../userland/libsystem/fdn_charset.c), [fdn_scanner.c](../../../userland/libsystem/fdn_scanner.c), [fdn_astr.c](../../../userland/libsystem/fdn_astr.c) | Reais sobre a ICU. Os núcleos foram testados no host com a ICU do Linux (16 nov.) |
| Locale, fuso, calendário, formatadores | [fdn_i18n.c](../../../userland/libsystem/fdn_i18n.c), [fdn_i18n_core.c](../../../userland/libsystem/fdn_i18n_core.c), [fdn_formatters.c](../../../userland/libsystem/fdn_formatters.c), [fdn_fmt_core.c](../../../userland/libsystem/fdn_fmt_core.c), [fdn_units.c](../../../userland/libsystem/fdn_units.c), [fdn_icu.c](../../../userland/libsystem/fdn_icu.c) | Reais sobre a ICU 74.2 (`/usr/lib/libicucore.A.dylib`). Host 81/81 e 54/54 contra a ICU do Linux |
| Coleções, números, `NSDecimal`, `NSIndexSet`, `NSOrderedSet`, `NSSet` | [fdn_coll.c](../../../userland/libsystem/fdn_coll.c), [fdn_set.c](../../../userland/libsystem/fdn_set.c), [fdn_indexset.c](../../../userland/libsystem/fdn_indexset.c), [fdn_orderedset.c](../../../userland/libsystem/fdn_orderedset.c), [fdn_decimal.c](../../../userland/libsystem/fdn_decimal.c) | Reais. `NSDecimal` 50/50 no host (13 dez.) |
| Property list, JSON, arquivamento | [plist.c](../../../userland/libsystem/plist.c), [foundation_more.c](../../../userland/libsystem/foundation_more.c), [cf_public.c](../../../userland/libsystem/cf_public.c) | Lê XML e `bplist00`. O lado NS grava só XML, o CF grava binário quando pedido |
| KVO / KVC | [kvo.c](../../../userland/libsystem/kvo.c) | Real para a chave simples. O caminho `a.b` só intercepta o primeiro componente |
| Preferências (`CFPreferences`, `NSUserDefaults`) | [prefs.c](../../../userland/libsystem/prefs.c), [prefs_core.inc](../../../userland/libsystem/prefs_core.inc) | Reais em `~/Library/Preferences`, sem `cfprefsd`. Host 110/110 (13 dez.) |
| `NSURL`, `NSFileManager`, `NSBundle`, `NSProcessInfo` | [nsurl.c](../../../userland/libsystem/nsurl.c), [fdn_filemanager.c](../../../userland/libsystem/fdn_filemanager.c), [fdn_bundle.c](../../../userland/libsystem/fdn_bundle.c), [foundationsys.c](../../../userland/libsystem/foundationsys.c) | Reais sobre o VFS do mOS. `NSURL` é simples: guarda caminho ou texto. `NSProcessInfo` diz macOS 14.0 |
| CoreFoundation em C | [cf_public.c](../../../userland/libsystem/cf_public.c), [cf_rest.c](../../../userland/libsystem/cf_rest.c), [cfcollections.c](../../../userland/libsystem/cfcollections.c), [cfdata.c](../../../userland/libsystem/cfdata.c), [fdn_cfstring.c](../../../userland/libsystem/fdn_cfstring.c), [fdn_cfextra.c](../../../userland/libsystem/fdn_cfextra.c), [fdn_cfsocket.c](../../../userland/libsystem/fdn_cfsocket.c) | CF e NS são o mesmo objeto (ponte toll-free por construção). Núcleo 40 ok no host (13 dez.) |
| `CFRunLoop`, `CFNotificationCenter` | [cfrunloop.c](../../../userland/libsystem/cfrunloop.c), [cfnotify.c](../../../userland/libsystem/cfnotify.c) | Reais. Os modos são ignorados, a central distribuída fica no próprio processo. `cfnotify` 15/15 (13 dez.) |
| Literais e objetos constantes | [literals.c](../../../userland/libsystem/literals.c), [constobjs.c](../../../userland/libsystem/constobjs.c), [fdn_consts.c](../../../userland/libsystem/fdn_consts.c) | Reais. `@{}`, `@[]`, `@42`, `CFSTR()`. Constantes 21/21 (13 dez.) |
| Formatação sem ICU e os nomes Swift do WhatsApp | [fmt.c](../../../userland/libsystem/fmt.c), [fmt_core.inc](../../../userland/libsystem/fmt_core.inc), [fi_swift.c](../../../userland/libsystem/fi_swift.c), [fi_thunks.c](../../../userland/libsystem/fi_thunks.c), [fi_exports.c](../../../userland/libsystem/fi_exports.c) | 118 thunks x86_64 (104 reais, 14 stubs). No arm64 são `ret`. `fmttest` 94/94 (13 dez.) |
| Foundation do Swift | `/usr/lib/swift/libswiftFoundation.dylib` ([tools/build-swift-foundation-objc.sh](../../../tools/build-swift-foundation-objc.sh)), [userland/sdk/swift-objc/Foundation](../../../userland/sdk/swift-objc/Foundation) | swift-foundation real (FoundationEssentials) mais 17 fontes do mOS. Não tem FoundationInternationalization. 146 nomes ainda são stub em [sys_zerados.c](../../../userland/libsystem/sys_zerados.c) |
| Bookmarks, alias, quarentena | [bookmark.c](../../../userland/libsystem/bookmark.c), [quarantine.c](../../../userland/libsystem/quarantine.c) | Formato `book` e libquarantine reais sobre xattrs. Host 71 verificações ([bookmarks-quarentena.md](../../bookmarks-quarentena.md)) |
| FSEvents (API) | [fsevents.c](../../../userland/libsystem/fsevents.c), [fsevents_core.inc](../../../userland/libsystem/fsevents_core.inc) | Real sobre o journal do kernel. O callback roda no fio do stream, não no run loop nem na fila |
| Notificações ao usuário | [usernotifications.c](../../../userland/libsystem/usernotifications.c), [nsusernotification.c](../../../userland/libsystem/nsusernotification.c), [un_center.c](../../../userland/libsystem/un_center.c) | Centro local com banner da Interface e TCC, sem APNs. Host 49/49 sob ASan (13 dez.) |
| `NSRunningApplication`, `NSWorkspace` (lista de apps) | [nsrunningapp.c](../../../userland/libsystem/nsrunningapp.c) | Real pela lista de processos e pelo window server. Sem teste registrado |
| Launch Services do lado do app, UTIs, `openURL:` | [openurl.c](../../../userland/libsystem/openurl.c), [vscode_media.c](../../../userland/libsystem/vscode_media.c) (`UTType`) | Real sobre `SYS_LS`. Os testes ficam no kernel ([launch-services.md](../../launch-services.md)) |

## A estratégia

### Classes ObjC escritas em C

O Foundation do mOS não é o swift-corelibs-foundation nem um porte do GNUstep. Cada classe é um objeto estático em C, exportado com o nome do ABI da Apple. Assim um app liga em `_OBJC_CLASS_$_NSString` como no macOS ([foundation.c](../../../userland/libsystem/foundation.c)):

```c
#define CLASS(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
```

Os métodos entram no boot do runtime com `cx_define_class`, `cx_add_method` e `cx_add_cmethod`. A busca de método em [objc.c](../../../userland/libsystem/objc.c) percorre a lista do fim para o começo, então **o último registro de um seletor vence**. A ordem de boot (em `objc.c`, por volta da linha 1199) é o que define quem vale:

1. `cx_foundation_init` ([foundation.c](../../../userland/libsystem/foundation.c)): o básico. Depois vêm `NSAttributedString`, formatadores, `NSOperation`, `NSUndoManager`, `NSScanner`, unidades, `CFSocket`, `NSDecimalNumber`, `NSIndexSet` e `NSOrderedSet`.
2. `cx_appkit_init`, e então `cx_darwin_init` ([nsurl.c](../../../userland/libsystem/nsurl.c)). Este último chama `cx_foundation_more_init` ([foundation_more.c](../../../userland/libsystem/foundation_more.c)), a `NSURLSession`, o `openurl` e os bookmarks.
3. Por cima de tudo: `cx_fdn_filemanager_init`, `cx_fdn_bundle_init`, `cx_fdn_coll_init`, `cx_cfcoll_init`, `cx_fdn_cfextra_init`, `cx_fdn_charset_init`, `cx_fdn_string_init` e `cx_fdn_string_enc_init`.
4. Por último, `cx_corpus_classes_init` ([classes_corpus.c](../../../userland/libsystem/classes_corpus.c)). Ele cria as fachadas de classes que o mOS não implementa, com a superclasse da Apple.

Consequência prática: antes de mexer num método, procure o seletor em todo o `userland/libsystem` (`grep -n '"seletor:"'`). A versão de `foundation.c` costuma estar sobrescrita por um `fdn_*.c` registrado depois. Todos os métodos registrados por C recebem a codificação genérica `"@@:"`.

Quando falta alguma coisa:

| Caso | O que acontece | Onde |
|---|---|---|
| Seletor que a classe não tem | O stderr recebe `objc[mOS]: -[Classe seletor] ainda não implementado no mOS (devolvendo nil)` e a chamada devolve nil/0. Uma struct grande volta zerada | `missing_imp` em [objc.c](../../../userland/libsystem/objc.c) |
| Classe que nenhum arquivo define | O carregador liga o símbolo em `NSObject`. Subclasses continuam válidas | `resolve()` em [kernel/compat/macho.c](../../../kernel/compat/macho.c) |
| Constante ausente | Aponta para uma área zerada: lê 0/nil | idem |
| Função ausente | Vira um stub que encerra o processo dizendo o nome | idem, [../compatibilidade/README.md](../compatibilidade/README.md) |
| Função listada em `sys_zerados.c` | Existe e não faz nada (`void nome(void) {}`): o retorno é lixo de registrador | [sys_zerados.c](../../../userland/libsystem/sys_zerados.c) |

### Ponte toll-free: o mesmo objeto, não uma ponte

No macOS, `CFStringRef` e `NSString *` são intercambiáveis porque o CF e o Foundation conhecem as classes um do outro. No mOS isso vale por construção: **o tipo CF é o próprio objeto ObjC do mOS**.

- `CFStringRef` é um `NSString` do mOS, com o layout do `__cfstring` do compilador: `{isa, flags, char *s, u64 n}` ([foundation.h](../../../userland/libsystem/foundation.h)). `CFDictionaryRef` é `NSDictionary`, `CFArrayRef` é `NSArray`, `CFNumberRef`/`CFBooleanRef` são `NSNumber`, `CFDataRef` é `NSData`, `CFDateRef` é `NSDate`, `CFURLRef` é `NSURL` e `CFBundleRef` é `NSBundle` ([cfcollections.c](../../../userland/libsystem/cfcollections.c), [cfdata.c](../../../userland/libsystem/cfdata.c), [fdn_bundle.c](../../../userland/libsystem/fdn_bundle.c)). `CFLocale`, `CFTimeZone` e `CFCalendar` são os objetos de [fdn_i18n.c](../../../userland/libsystem/fdn_i18n.c).
- `CFRetain`/`CFRelease` chamam `objc_retain`/`objc_release` ([darwin.c](../../../userland/libsystem/darwin.c)). `CFGetTypeID` responde pela classe do objeto, com os mesmos números do CF da Apple (`CFString` 7, `CFDictionary` 18, `CFArray` 19, `CFData` 20...). Tipos de outros frameworks respondem a `-_cfTypeID` ([cfcollections.c](../../../userland/libsystem/cfcollections.c)).
- O texto é guardado em **UTF-8**. As operações em UTF-16 (`length`, `characterAtIndex:`, busca, comparação) são calculadas sobre a ICU ([fdn_string.c](../../../userland/libsystem/fdn_string.c), [fdn_cfstring.c](../../../userland/libsystem/fdn_cfstring.c)). Por isso `CFStringGetCharactersPtr` devolve sempre NULL, que é uma resposta válida do CF. `CFStringGetCStringPtr` só devolve ponteiro para UTF-8, ou para ASCII/MacRoman/Latin-1/Windows-1252 quando o texto é ASCII ([fdn_string_enc.c](../../../userland/libsystem/fdn_string_enc.c)).
- Os callbacks de `CFArray`/`CFDictionary` são respeitados. Com callbacks NULL, os valores são ponteiros crus, sem retain nem `isEqual:` ([cfcollections.c](../../../userland/libsystem/cfcollections.c)).

A ponte do **Swift** é outra coisa. `String` → `NSString`, `Array` → `NSArray` etc. **criam um objeto do Foundation do mOS (cópia)**, em vez de embrulhar o armazenamento Swift numa subclasse de `NSString` como a Apple faz. O motivo: os métodos em C leem a representação interna dos objetos deles ([Bridging.swift](../../../userland/sdk/swift-objc/Foundation/Bridging.swift), [swift-objc-runtime.md](../../swift-objc-runtime.md)).

### Literais e constantes

- `@"..."` do compilador usa `__CFConstantStringClassReference`, a mesma classe das strings constantes (`flags` 0x7c8). O `CFSTR()` de quem compila sem constantes de compilador passa por `__CFStringMakeConstantString` em [fdn_consts.c](../../../userland/libsystem/fdn_consts.c), que interna o texto: o mesmo texto dá sempre o mesmo objeto, imortal.
- Os literais `@{}`, `@[]`, `@42` e `@1.5` do Xcode 15+ vêm prontos nas seções `__objc_dictobj`/`arrayobj`/`intobj`/`doubleobj`/`floatobj`. O carregador as passa ao runtime, e [literals.c](../../../userland/libsystem/literals.c) converte os objetos no lugar antes de registrar as classes.
- `NSConstantArray`/`NSConstantDictionary` que o app importa como classe (o Chromium faz isso) ficam em [constobjs.c](../../../userland/libsystem/constobjs.c). Cada método da superclasse ganha um trampolim que troca `self` por uma cópia real em cache.
- As constantes `NS*`/`kCF*` (chaves de `NSURL`, `NSLocale`, transformações etc.) estão em [fdn_consts.c](../../../userland/libsystem/fdn_consts.c), [darwin.c](../../../userland/libsystem/darwin.c) e outros. Constante que nenhum arquivo define vira ponteiro para a área zerada do carregador.

### ICU

Texto, locale, fuso, calendário e formatadores do lado ObjC/CF usam a ICU4C 74.2. Ela é compilada por `tools/build-icu.sh` como `/usr/lib/libicucore.A.dylib`, com os dados em `/usr/share/icu` (o `tools/build.sh` falha se ela não compilar). [fdn_icu.c](../../../userland/libsystem/fdn_icu.c) faz `dlopen` dela e `dlsym` com o nome sem sufixo de versão, como na `libicucore` da Apple. Se o app já carregou a mesma dylib, é a mesma imagem. Sem a ICU, o comportamento é mínimo. Por exemplo, o identificador de locale só troca `-` por `_` ([fdn_i18n_core.c](../../../userland/libsystem/fdn_i18n_core.c)), e o número sai com vírgulas fixas ([fdn_fmt_core.c](../../../userland/libsystem/fdn_fmt_core.c)).

### As duas metades do Foundation para um app Swift

```mermaid
flowchart TD
    A["App Swift<br/>URL, Data, JSONDecoder, Date.FormatStyle"] -->|"$s10Foundation…"| B["/usr/lib/swift/libswiftFoundation.dylib<br/>swift-foundation (FoundationEssentials)<br/>+ userland/sdk/swift-objc/Foundation"]
    A2["App ObjC<br/>NSString, NSFileManager, CFPreferences"] -->|"OBJC_CLASS_$_NS…, CF…"| C
    B -->|"pontes e extensões: NSString, NSURL,<br/>NSUserDefaults, KVO, NSScanner"| C["libSystem.mos<br/>classes ObjC e CoreFoundation em C<br/>(foundation.c, fdn_*.c, cf*.c)"]
    B -.->|"nome que o dylib não exporta"| Z["sys_zerados.c<br/>146 stubs vazios"]
    C -->|dlopen| I["/usr/lib/libicucore.A.dylib<br/>ICU 74.2"]
    C -->|"int 0x80"| K["kernel: VFS, xattrs, journal FSEvents,<br/>SYS_LS, window server"]
```

Quando uma imagem depende de `/System/Library/Frameworks/Foundation.framework/`, o carregador põe `/usr/lib/swift/libswiftFoundation.dylib` no lugar daquela dependência, se o arquivo existir ([kernel/compat/macho.c](../../../kernel/compat/macho.c), perto do comentário "Foundation.framework é do libSystem"). Os imports com ordinal do Foundation procuram primeiro no dylib e depois no libSystem. Por isso uma classe `NS*` sai do libSystem e um nome `$s10Foundation…` sai do dylib. A busca plana tem outra ordem: o libSystem vem antes das dylibs. Foi por isso que os 798 stubs `$s10Foundation…` que o dylib já exporta saíram de `sys_zerados.c` ([foundation-plano.md](../../foundation-plano.md)).

## CoreFoundation

| Área | Arquivos | Estado |
|---|---|---|
| `CFString` (busca, comparação com as opções `kCFCompare*`, caixa, normalização, transformações, codificações) | [fdn_cfstring.c](../../../userland/libsystem/fdn_cfstring.c), [fdn_string_enc.c](../../../userland/libsystem/fdn_string_enc.c), [fdn_encoding_core.c](../../../userland/libsystem/fdn_encoding_core.c) | Real. UTF-8/16/32 estritos, NonLossyASCII e 70 tabelas da ICU (commit `37229976`, host `fdn_encoding` 52/52, 16 nov.) |
| `CFArray`, `CFDictionary`, `CFSet`, `CFBag`, `CFNumber`, `CFBoolean`, `CFNull` | [cfcollections.c](../../../userland/libsystem/cfcollections.c), [fdn_set.c](../../../userland/libsystem/fdn_set.c), [cf_public.c](../../../userland/libsystem/cf_public.c) | Real, com callbacks |
| `CFData`, `CFDate`, `CFAbsoluteTime` | [cfdata.c](../../../userland/libsystem/cfdata.c), [cfrunloop.c](../../../userland/libsystem/cfrunloop.c) | Real. `CFDataCreateWithBytesNoCopy` copia, porque o `NSData` do mOS não guarda quem libera o bloco |
| `CFLocale`, `CFTimeZone`, `CFCalendar`, `CFDateFormatter`, `CFNumberFormatter` | [fdn_i18n.c](../../../userland/libsystem/fdn_i18n.c), [fdn_formatters.c](../../../userland/libsystem/fdn_formatters.c) | Real sobre a ICU. Fuso do sistema por `TZ`, `/etc/localtime` ou `fuso=` de `com.mos.sistema.cfg` |
| `CFURL` (caminho, partes, escapes, relativo, bookmarks) | [nsurl.c](../../../userland/libsystem/nsurl.c), [fdn_cfextra.c](../../../userland/libsystem/fdn_cfextra.c), [bookmark.c](../../../userland/libsystem/bookmark.c) | Real para arquivo. Para rede, as partes saem do texto |
| `CFBundle`, `CFPlugIn` | [fdn_bundle.c](../../../userland/libsystem/fdn_bundle.c), [fdn_cfextra.c](../../../userland/libsystem/fdn_cfextra.c) | Real. `CFPlugIn` lê `CFPlugInFactories`/`CFPlugInTypes` e chama a fábrica |
| `CFPropertyList` | [cf_public.c](../../../userland/libsystem/cf_public.c), [plist.c](../../../userland/libsystem/plist.c) | Lê XML e `bplist00`. Grava XML ou binário (formato 200) |
| `CFPreferences` | [prefs.c](../../../userland/libsystem/prefs.c) | Real (seção própria abaixo) |
| `CFRunLoop` | [cfrunloop.c](../../../userland/libsystem/cfrunloop.c) | Um run loop por thread, fontes versão 0, timers com repetição e observadores. A espera é um futex acordado por `CFRunLoopWakeUp`/`SourceSignal`, com teto de 128 ms. **Os modos são aceitos e ignorados**: tudo roda em todos os modos. `CFRunLoopAddCommonMode` é vazio |
| `CFSocket`, `CFFileDescriptor`, `CFMachPort` | [fdn_cfsocket.c](../../../userland/libsystem/fdn_cfsocket.c), [fdn_cfextra.c](../../../userland/libsystem/fdn_cfextra.c) | Real. Uma thread gerente faz `poll()` e sinaliza a fonte versão 0. `CFMachPort` usa uma thread por porta |
| `CFNotificationCenter` | [cfnotify.c](../../../userland/libsystem/cfnotify.c) | Local = `NSNotificationCenter`. Darwin = entrega no processo e `notify_post`. **Distributed fica só no processo** (não há `distnoted`). A suspensão é aceita, mas a entrega é sempre síncrona. No máximo 128 observadores por post |
| `CFStream` de rede, `CFHTTP*`, `CFHost`, proxy | ver [rede-e-seguranca.md](rede-e-seguranca.md) | — |
| Versão do sistema (`_CFCopySystemVersionDictionary`) | [cf_sysversion.c](../../../userland/libsystem/cf_sysversion.c) | Sai do `sysctl` (`kern.osproductversion` = `14.0` em [sysctl.c](../../../userland/libsystem/sysctl.c)). Não há `SystemVersion.plist` |

## Foundation (ObjC)

### Texto

- `NSString`/`NSMutableString` ([fdn_string.c](../../../userland/libsystem/fdn_string.c)): pares substitutos, comparação com collation do locale (`ucol`), `rangeOfString:options:range:locale:` (caixa, acentos, largura, âncora, para trás, regex), caixa pela ICU (ß → SS, i turco), NFC/NFD/NFKC/NFKD, `NSStringTransform*` e enumeração por linha, parágrafo, grafema, palavra e frase. Teste de host `fdn_text` 71/71 com a ICU do Linux (commit `12056c42`, 16 nov.).
- `NSCharacterSet`/`CFCharacterSet` ([fdn_charset.c](../../../userland/libsystem/fdn_charset.c)): sobre a ICU, `fdn_charset_test` 28/28 (commit `928e829a`).
- `NSScanner` ([fdn_scanner.c](../../../userland/libsystem/fdn_scanner.c)): `scanLocation` em UTF-16, `charactersToBeSkipped`, `caseSensitive`, inteiros com saturação, hexadecimal, ponto flutuante e `Decimal`. Host `fdn_scanner` 67/67 (commit `f5e638a7`, 16 nov.).
- `NSAttributedString` ([fdn_astr.c](../../../userland/libsystem/fdn_astr.c), [fdn_astr_core.c](../../../userland/libsystem/fdn_astr_core.c)): atributos por trecho e um cluster de quatro primitivas (`string`, `attributesAtIndex:effectiveRange:`, `replaceCharactersInRange:withString:`, `setAttributes:range:`). O resto chama as primitivas por mensagem, então o `NSTextStorage` do AppKit só sobrescreve as quatro. Host `fdn_astr` 19/19 (13 dez.).
- `NSRegularExpression` ([foundation_more.c](../../../userland/libsystem/foundation_more.c), seção "expressão regular (retrocesso)"): **motor próprio de retrocesso, não o da ICU**. Tem `matchesInString:`, `numberOfMatches…` e `stringByReplacingMatches…withTemplate:`. As classes `[...]` comparam bytes, e a caixa só é ignorada em ASCII. Sem teste registrado.

### Coleções, números e datas

- `NSArray`/`NSDictionary` e as mutáveis: o básico está em [foundation.c](../../../userland/libsystem/foundation.c). [fdn_coll.c](../../../userland/libsystem/fdn_coll.c) completa os métodos públicos só pelas primitivas (`count`, `objectAtIndex:`, `objectForKey:`), então valem também para subclasses de fora. Também há `NSSet`/`NSCountedSet` ([fdn_set.c](../../../userland/libsystem/fdn_set.c)), `NSIndexSet` ([fdn_indexset.c](../../../userland/libsystem/fdn_indexset.c)) e `NSOrderedSet` ([fdn_orderedset.c](../../../userland/libsystem/fdn_orderedset.c)). `NSMapTable`, `NSHashTable`, `NSPointerArray` e `NSCache` ficam em [foundation_extra.c](../../../userland/libsystem/foundation_extra.c), [foundation_more.c](../../../userland/libsystem/foundation_more.c) e [fdn_cfextra.c](../../../userland/libsystem/fdn_cfextra.c).
- `NSDecimalNumber` sobre os 20 bytes de `NSDecimal`, com `NSDecimalNumberHandler` ([fdn_decimal.c](../../../userland/libsystem/fdn_decimal.c), [fdn_decimal_core.c](../../../userland/libsystem/fdn_decimal_core.c)). Host 50/50 (13 dez.).
- `NSLocale`, `NSTimeZone`, `NSCalendar`, `NSDateComponents` ([fdn_i18n.c](../../../userland/libsystem/fdn_i18n.c)): identificador real, nomes localizados, tzdata da ICU com horário de verão por data, todos os calendários da ICU. Host 81/81 contra a ICU do Linux ([foundation-plano.md](../../foundation-plano.md), item 4).
- Formatadores ([fdn_formatters.c](../../../userland/libsystem/fdn_formatters.c)): `NSDateFormatter`, `NSISO8601DateFormatter`, `NSNumberFormatter`, `NSByteCountFormatter`, `NSDateComponentsFormatter`, `NSRelativeDateTimeFormatter`, `NSListFormatter`, `NSDateIntervalFormatter` e `NSPersonNameComponentsFormatter`. As unidades `NSUnit`/`NSMeasurement`/`NSMeasurementFormatter` (22 dimensões, formatação por `unumf`) estão em [fdn_units.c](../../../userland/libsystem/fdn_units.c). Host `fdn_fmt` 54/54 com os textos do macOS ([foundation-plano.md](../../foundation-plano.md), item 5).

### Property list, JSON e arquivamento

- [plist.c](../../../userland/libsystem/plist.c) lê XML e `bplist00` para objetos. É usado por `NSBundle` (Info.plist), `…WithContentsOfFile:`, `NSPropertyListSerialization` e storyboards. O kernel tem um leitor próprio para o Launch Services ([kernel/compat/plist.c](../../../kernel/compat/plist.c)).
- `NSPropertyListSerialization dataWithPropertyList:format:options:error:` **ignora o formato e grava sempre XML** (`pls_write` em [foundation_more.c](../../../userland/libsystem/foundation_more.c)). `CFPropertyListCreateData` grava binário quando o formato é 200 ([cf_public.c](../../../userland/libsystem/cf_public.c)).
- `NSJSONSerialization`: parser e gerador próprios ([foundation_more.c](../../../userland/libsystem/foundation_more.c), seção "JSON"). Erro 3840 em `NSCocoaErrorDomain`, como na Apple. **`isValidJSONObject:` devolve sempre YES.**
- `NSKeyedArchiver`/`NSKeyedUnarchiver`: o formato `$archiver`/`$top`/`$objects` com `CF$UID`. O arquivo sai como plist XML pelo mesmo `plist_data`. Na leitura, o binário de um Mac também é aceito, porque passa pelo `plist.c`. `NSArchiver`/`NSUnarchiver` antigos fazem ida e volta pelo keyed ([foundation_corpus.c](../../../userland/libsystem/foundation_corpus.c)). O plano marca o keyed completo e o `NSSecureCoding` como pendentes ([foundation-plano.md](../../foundation-plano.md), item 12).
- `NSPredicate`: parser próprio de um subconjunto, com comparações, `AND`/`OR`/`NOT`, `IN`, `CONTAINS`, `BEGINSWITH`, `ENDSWITH`, `LIKE`, `MATCHES` e `%@ %K %d %f`. Só há `predicateWithFormat:`, `predicateWithValue:` e `evaluateWithObject:`. `NSExpression` e o `#Predicate` do Swift estão no item 8 do plano, pendente.

### KVO e KVC

[kvo.c](../../../userland/libsystem/kvo.c): `addObserver:forKeyPath:options:context:` troca o IMP do setter (`setValor:`) na classe que o define por um trampolim. O trampolim chama `willChangeValueForKey:`/`didChangeValueForKey:` em volta do original. É o efeito do `NSKVONotifying_*` da Apple, **sem trocar o isa**, porque uma subclasse criada em tempo de execução não teria a vtable de uma classe Swift. As opções New/Old/Initial/Prior funcionam, e `will`/`didChange` manuais também notificam. Limites, todos no comentário do arquivo:

- Num caminho `a.b`, só o primeiro componente é interceptado.
- Setter cujo argumento é struct (`CGRect`) não é interceptado: só notifica por `will`/`did`.
- Observador e observado não são retidos.

O KVO do Swift (`observe(_:options:changeHandler:)`, `NSKeyValueObservation`) está em [KVO.swift](../../../userland/sdk/swift-objc/Foundation/KVO.swift). Teste: `foundation2` 19/19 no `machotest` (7 nov., [swift-objc-runtime.md](../../swift-objc-runtime.md)).

### Preferências: `CFPreferences` e `NSUserDefaults`

[prefs.c](../../../userland/libsystem/prefs.c) e o núcleo sem ObjC [prefs_core.inc](../../../userland/libsystem/prefs_core.inc), que o teste de host inclui:

| Domínio | Arquivo |
|---|---|
| Do app, usuário atual | `NSHomeDirectory()/Library/Preferences/<domínio>.plist` |
| ByHost (`kCFPreferencesCurrentHost`) | `Library/Preferences/ByHost/<domínio>.<host>.plist` |
| Qualquer usuário | `/Library/Preferences/<domínio>.plist` |
| `NSGlobalDomain`, `kCFPreferencesAnyApplication`, `.GlobalPreferences` | o mesmo arquivo |
| Registro (`registerDefaults:`) | só em memória |

- A leitura aceita XML e `bplist00`, e a gravação é sempre em XML. Um `bplist` ilegível não é sobrescrito. `synchronize` devolve falha real se a escrita falhar.
- A mudança de outro processo aparece pelo **hash do conteúdo** do arquivo, não pelo mtime.
- Não há `cfprefsd` nem MDM. `CFPreferencesAppValueIsForced`/`objectIsForcedForKey:` devolvem 0. Um tipo que não é property list é recusado sem exceção. O container devolvido é cópia: mudar o objeto no lugar não grava.
- `NSUserDefaults` ([foundation.c](../../../userland/libsystem/foundation.c), por volta da linha 1843) tem os getters e setters tipados, `initWithSuiteName:`, `addSuiteNamed:`, os domínios persistentes, `NSUserDefaultsDidChangeNotification` e KVO por chave, que entrega o valor atual na hora com a opção Initial.
- Testado: `tools/prefstest.c` **110/110** no host (13 dez.). No Mac ele só compila com `-D_DARWIN_C_SOURCE`, por causa do `mkdtemp`.

### Arquivos, bundle e processo

- **`NSURL`** ([nsurl.c](../../../userland/libsystem/nsurl.c)) guarda `{path, string, file}`. As partes de uma URL de rede (`scheme`, `host`, `port`, `user`, `password`, `query`, `fragment`) saem do texto. `URLByStandardizingPath`, `URLByResolvingSymlinksInPath` e `absoluteURL` **devolvem o próprio objeto**, sem resolver links. `relativeString` é igual a `absoluteString`, e não há `URLWithString:relativeToURL:` registrado. `NSURLComponents` ([foundation_more.c](../../../userland/libsystem/foundation_more.c)) dá esquema, host, caminho, porta e `queryItems`. `getResourceValue:forKey:error:`/`resourceValuesForKeys:error:` entram por [electron_compat.c](../../../userland/libsystem/electron_compat.c).
- **`NSFileManager`** ([fdn_filemanager.c](../../../userland/libsystem/fdn_filemanager.c)) fica sobre o VFS. `stat`/`lstat` trazem as quatro datas e o dono reais ([fsmeta.c](../../../userland/libsystem/fsmeta.c)). Há também `statfs`, `copyfile` recursivo com xattrs, `rename`, links simbólicos, `chmod`/`chown`/`chflags`/`utimes`, lixeira em `~/.Trash` e os erros Cocoa com o `errno` real em `NSUnderlyingError`. iCloud responde como um Mac sem conta: `URLForUbiquityContainerIdentifier:` devolve nil, e as operações ubíquas falham com `NSFeatureUnsupportedError` (3328). Hard links ainda viram cópia ([foundationsys.c](../../../userland/libsystem/foundationsys.c)).
- **`NSBundle`/`CFBundle`** ([fdn_bundle.c](../../../userland/libsystem/fdn_bundle.c)): um objeto por caminho, `bundleForClass:` pela imagem (`dladdr`), `allBundles`/`allFrameworks`, as pastas do bundle e recursos com localização na ordem do macOS (pasta de recursos, `<idioma>.lproj` dos idiomas preferidos, `Base.lproj`, idioma de desenvolvimento).
- **Diretórios do usuário**: `NSHomeDirectory()` devolve sempre `/Users/Visitante` ([foundation.c](../../../userland/libsystem/foundation.c)). É o mesmo `HOME` que o carregador põe no ambiente de todo processo Mach-O ([kernel/compat/macho.c](../../../kernel/compat/macho.c)). `NSUserName()` devolve `visitante`. `NSTemporaryDirectory()` devolve `/tmp/`.
- **`NSProcessInfo`**: argumentos, ambiente, pid, número de CPUs, memória, `thermalState` e `isLowPowerModeEnabled` ([foundation.c](../../../userland/libsystem/foundation.c), [nsurl.c](../../../userland/libsystem/nsurl.c)). `operatingSystemVersion` é **14.0.0**, fixo em `pi_os_version`. Bate com o `sysctl` e com o `_swift_stdlib_operatingSystemVersion` de [swift_rt_grok.c](../../../userland/libsystem/swift_rt_grok.c). `operatingSystemVersionString` devolve `"Versão 14.0 (mOS)"`.
- **`NSTask`/`NSPipe`/`NSFileHandle`** ([foundation_more.c](../../../userland/libsystem/foundation_more.c)): `launch`, `waitUntilExit`, `terminationStatus`, `terminate` e redirecionamento da saída e da entrada. **`NSFileCoordinator`** chama o bloco direto, sem coordenar.

### Run loop, timers, threads e operações

- `NSRunLoop` e `NSTimer` ([foundation.c](../../../userland/libsystem/foundation.c)) rodam dentro do `CFRunLoop` ([cfrunloop.c](../../../userland/libsystem/cfrunloop.c)), herdando a regra de que o modo é ignorado.
- `NSThread` tem `isMainThread`, `threadDictionary`, `detachNewThreadSelector:…` e `performSelectorOnMainThread:…` ([nsurl.c](../../../userland/libsystem/nsurl.c)).
- `NSOperation`/`NSOperationQueue` ficam sobre a libdispatch ([fdn_operation.c](../../../userland/libsystem/fdn_operation.c)): `maxConcurrentOperationCount`, dependências, prioridade, `mainQueue`, `underlyingQueue` e operações assíncronas que terminam por KVO em `isFinished`.
- `NSUndoManager` ([fdn_undo.c](../../../userland/libsystem/fdn_undo.c)) é completo. Inclui `groupsByEvent` no fim da volta do run loop e `prepareWithInvocationTarget:`.

### Notificações dentro do app

`NSNotificationCenter` e `NSNotification` ([foundation.c](../../../userland/libsystem/foundation.c)): a notificação retém nome, objeto e `userInfo`, como no macOS. `NSNotificationQueue` e `NSDistributedNotificationCenter` estão em [nsurl.c](../../../userland/libsystem/nsurl.c). A central distribuída é uma subclasse da local e **não atravessa processos**.

### Classes de fachada

[foundation_corpus.c](../../../userland/libsystem/foundation_corpus.c), [fdn_classes2.c](../../../userland/libsystem/fdn_classes2.c) e [classes_corpus.c](../../../userland/libsystem/classes_corpus.c) dão classes que os apps do corpus só referenciam ou de que herdam. Elas se comportam como o serviço ausente num Mac:

- Distributed Objects: `NSConnection connectionWithRegisteredName:` devolve nil.
- `NSURLDownload` chama `download:didFailWithError:`.
- `NSScriptSuiteRegistry` é um registro vazio.

`NSFileWrapper`, `NSBackgroundActivityScheduler` e `NSExtensionItem` são reais.

## Formatação sem ICU: `fmt_core.inc` e `fi_swift.c`

Há um segundo núcleo de formatação, em C puro, para os nomes Swift que o WhatsApp 2.26.45.13 importa e que o `libswiftFoundation` do mOS não exporta: `Date.FormatStyle`, `ListFormatStyle`, `NSDecimal.FormatStyle`, `PersonNameComponents`, `Measurement` e `AttributedString` de Markdown. Todos pertencem ao FoundationInternationalization, que o mOS não porta.

- [fmt_core.inc](../../../userland/libsystem/fmt_core.inc) faz número, data gregoriana, lista, medida (comprimento e massa), decimal e um Markdown mínimo, para `en`, `pt`, `de` e `fr`. Um locale desconhecido cai em `en`. O separador de milhar do francês é o espaço comum, não o estreito da ICU. A API C é [fmt.c](../../../userland/libsystem/fmt.c).
- [fi_thunks.c](../../../userland/libsystem/fi_thunks.c) é gerado por `tools/gen_fi_thunks.py` a partir de `tools/fi_swift_187.txt`, menos os 69 nomes de `tools/fi_swift_real.txt`, que agora saem do dylib real. São **118 thunks swiftcc x86_64: 104 reais e 14 stubs** ([foundation-swift-187.md](../../foundation-swift-187.md)). Os stubs são descritores de conformidade `Mc` cuja ordem de requisitos não foi conferida (a testemunha devolve 0), mais quatro pontes para classes ObjC que não existem.
- Os 17 nomes com miolo antigo ficam em [fi_swift.c](../../../userland/libsystem/fi_swift.c). No **arm64**, [fi_exports.c](../../../userland/libsystem/fi_exports.c) ainda é só `ret` para todos.
- Testado: `tools/fmttest.c` **94/94** no host (13 dez.). `tools/fitest.c` não compila no Mac arm64 (os thunks são assembly x86_64) e não foi rodado para este capítulo.

## Foundation do Swift

O `URL`, o `Data` e o `JSONDecoder` de um binário Swift da Apple vêm de `/usr/lib/swift/libswiftFoundation.dylib`, um Mach-O compilado do **swift-foundation** (Apache 2.0) por [tools/build-swift-foundation-objc.sh](../../../tools/build-swift-foundation-objc.sh):

- Fontes fixadas por commit e SHA-256: swift-foundation `d53ce9ce`, swift-collections 1.7.3, swift-experimental-string-processing 6.4.2, OpenObservation e swift-system 1.9.0. Os fontes não vão para o git.
- O FoundationEssentials é compilado com `-module-abi-name Foundation`, library evolution e `-D DATA_LEGACY_ABI` (a representação de `Data` do ABI da Apple). Os 17 fontes de [userland/sdk/swift-objc/Foundation](../../../userland/sdk/swift-objc/Foundation) (3.018 linhas) entram **no mesmo módulo**: pontes (`Bridging.swift`, `ValueBridging.swift`, `MoreBridging.swift`), erros (`NSError.swift`), `IndexSet`, `Notification`, `URLRequest`, `URLResourceValues` e bookmarks (`URLResources.swift`), KVO, `StringProtocol` sobre `NSString` (`StringAPI.swift`), `Scanner`, `Coders.swift` e os publishers do Combine.
- O `tools/build.sh` chama o script depois do Combine e segue com um aviso se ele falhar ("continua o stub"). No build do Mac de 13 dez. o dylib x86_64 tinha 9.989.032 bytes. Há também uma passada arm64.
- Testes no `machotest` (harness de host, sem o kernel), todos de 7 nov. ([swift-objc-runtime.md](../../swift-objc-runtime.md)): `foundation` 23/23, `essentials` 21/21, `foundation2` 19/19 e `foundation3` 35/35. `tools/test-combine-foundation.sh` deu 17/17 em 16 nov. ([swiftui-e-uikit.md](swiftui-e-uikit.md)). O `tools/test-scanner-swift.sh` existe, mas não há placar dele registrado.

Limites que um contribuidor precisa saber:

- **Sem FoundationInternationalization.** No Swift, `Locale` cai em `en_001` (por desenho do pacote, [swift-objc-runtime.md](../../swift-objc-runtime.md)). Os nomes de dias e meses de `Calendar` vêm de duas tabelas, pt e en ([CalendarLocale.swift](../../../userland/sdk/swift-objc/Foundation/CalendarLocale.swift)). O lado ObjC (`NSLocale`, `NSDateFormatter`) usa a ICU de verdade. Um app que formata pelo `Date.FormatStyle` do Swift não passa pelo mesmo caminho de um que usa `NSDateFormatter`.
- **146 nomes `$s10Foundation…` ainda são `void nome(void) {}`** em [sys_zerados.c](../../../userland/libsystem/sys_zerados.c) (contados em 13 dez., batem com [foundation-stubs.md](../../foundation-stubs.md)). Os maiores grupos: extensões 23, `NSURLSession` 14, `NSNotificationCenter` 12, `PredicateExpressions` 9, `FloatingPointFormatStyle` 9, `NSRunLoop` 7, `NSURLSessionWebSocketTask` 6. O inventário se regenera com `tools/fdn-inventario.py`. Um stub só sai de lá quando o dylib passa a exportar o nome. A API que falta entra como fonte Swift em `userland/sdk/swift-objc/Foundation`, não como C ou assembly à mão ([foundation-plano.md](../../foundation-plano.md)).
- `applyingTransform` e a normalização Unicode do `StringProtocol` Swift devolvem o texto como está ([swift-objc-runtime.md](../../swift-objc-runtime.md), marco C).
- O CryptoKit em C cria e lê `Data` pelas funções públicas do dylib (`Data(bytes:count:)`, `_bridgeToObjectiveC()`), em [fdn_data_bridge.c](../../../userland/libsystem/fdn_data_bridge.c). O layout de `__DataStorage` nunca é montado à mão.

## Serviços de sistema vistos pelo Foundation

### Bookmarks, alias e URL de referência

[bookmark.c](../../../userland/libsystem/bookmark.c) escreve e lê o formato `book` do macOS, feito do zero a partir da descrição pública. Tem cabeçalho de 48 bytes, itens tipados e TOC com as chaves da Apple, inclusive a extensão de escopo de segurança (0xf080).

- Para resolver, o código procura pelo caminho e confere o inode. Se o arquivo foi movido ou renomeado, ele é achado pelo inode (`fsgetpath`) e o bookmark fica `isStale`. Os inodes do mOS são estáveis (`.vfsmeta`), então um bookmark resolve depois do reboot.
- Funções: `CFURLCreateBookmarkData`, `CFURLCreateByResolvingBookmarkData`, os de arquivo e os de propriedades, e no `NSURL` `bookmarkDataWithOptions:…`, `URLByResolvingBookmarkData:…`, `URLByResolvingAliasFileAtURL:…` e `fileReferenceURL` (`file:///.file/id=<volume>.<inode>/`, resolvido em `cx_path`).
- `start/stopAccessingSecurityScopedResource` sempre permitem, porque não há sandbox. `CFURLCreateBookmarkDataFromAliasRecord` devolve NULL.
- Testado: `sh tools/attrlist_test.sh`, 71 verificações no host Linux ([bookmarks-quarentena.md](../../bookmarks-quarentena.md)). No Mac o link falha, por isso não foi reexecutado para este capítulo.

### Quarentena

[quarantine.c](../../../userland/libsystem/quarantine.c) implementa a libquarantine (`qtn_file_*`, `qtn_proc_*`, com e sem `_`) sobre o xattr `com.apple.quarantine` real, no formato `"<flags>;<hora hex>;<agente>;<UUID>"`. Com `qtn_proc_apply_to_self`, os arquivos que o processo cria já nascem em quarentena. O `/usr/bin/xattr` ([userland/cli-macos/xattr.c](../../../userland/cli-macos/xattr.c)) tira o atributo como no macOS. Quem lê o atributo para avisar "baixado da Internet" é o Gatekeeper: ver [rede-e-seguranca.md](rede-e-seguranca.md).

### FSEvents (a API)

[fsevents_core.inc](../../../userland/libsystem/fsevents_core.inc) implementa `FSEventStreamCreate`, `Start`, `Stop`, `FlushSync`/`FlushAsync`, `SetExclusionPaths`, `CopyPathsBeingWatched`, `GetLatestEventId` etc. Ele lê o journal do kernel (`SYS_FSMETA`/`MOS_FSM_EVENTS`) a partir do último id visto, sem varrer a árvore. As flags são as da Apple (`ItemCreated`, `ItemRenamed` em par, `ItemXattrMod`, `RootChanged`, `HistoryDone`...), com `IgnoreSelf`/`MarkSelf`, `UseCFTypes` e `UseExtendedData`. O lado do kernel está em [../arquivos/vfs.md](../arquivos/vfs.md) e [fsevents.md](../../fsevents.md).

- **`FSEventStreamScheduleWithRunLoop` e `FSEventStreamSetDispatchQueue` só guardam o ponteiro**: o callback roda no fio do próprio stream, ou em quem chamou `Start`/`FlushSync`. Um app que conta com o callback no fio principal precisa tomar cuidado.
- `FSEventsCopyUUIDForDevice` devolve vazio, e `FSEventsPurgeEventsForDeviceUpToEventId` não apaga nada.
- Testado no host Linux: `tools/fsevents_kernel_test.sh` (23 verificações) e `tools/fseventstest.c` (42, modo varredura) ([fsevents.md](../../fsevents.md)). No Mac o `fseventstest` não compila (`st_mtim`), e nenhum dos dois foi reexecutado para este capítulo.

### Notificações ao usuário

- **UserNotifications** ([usernotifications.c](../../../userland/libsystem/usernotifications.c) sobre [un_center.c](../../../userland/libsystem/un_center.c)) tem `UNUserNotificationCenter`, conteúdo, pedidos, gatilhos de intervalo e calendário, categorias e ações (até 4, com resposta em texto), anexos validados e `UNNotificationSettings`. A autorização é o serviço `userNotifications` do TCC, e `.provisional` autoriza sem perguntar. Pedidos e entregues ficam em `~/Library/Application Support/com.mos.usernotifications/<bundle>.txt`: o que venceu com o app fechado é entregue quando ele abre. O banner é o da Interface (`SYS_DESKTOP`/`MOS_DESK_BANNER_EX`). **Não há APNs**: `registerForRemoteNotifications` falha com `UNErrorDomain`.
- **`NSUserNotification`** ([nsusernotification.c](../../../userland/libsystem/nsusernotification.c)) é a API antiga, ainda usada pelo Electron antigo, e usa o mesmo centro. `deliverNotification:`, `scheduleNotification:` com `deliveryRepeatInterval`, botões e resposta chegam a `didActivateNotification:`. Sem `shouldPresentNotification:` do delegate, a notificação não aparece com o app em primeiro plano.
- Testado: `userland/tests-appkit/un_host.c` **49/49** sob ASan no host (13 dez.; antes, 16 nov. em [servicos-seguranca-plano.md](../../servicos-seguranca-plano.md)). Nenhuma execução registrada na VM.

### Apps em execução

[nsrunningapp.c](../../../userland/libsystem/nsrunningapp.c): `NSWorkspace.runningApplications` sai de `SYS_PROCLIST`. O nome e o `.app` saem do window server quando a janela existe. `activateWithOptions:` foca uma janela daquele pid, e `isActive` compara com o pid da janela em foco. Não há captura de tela nem teste registrado.

### Abrir URLs e documentos (Launch Services do lado do app)

[openurl.c](../../../userland/libsystem/openurl.c) dá as APIs `LS*` (`LSCopyDefaultHandlerForURLScheme`, `LSSetDefaultRoleHandlerForContentType`...), `UTTypeCreatePreferredIdentifierForTag` e o `NSWorkspace` (`openURL:`, `URLForApplicationToOpenContentType:`, `setDefaultApplicationAtURL:…`). Tudo é pedido ao banco do kernel pela syscall `SYS_LS` ([kernel/compat/launchsvc.c](../../../kernel/compat/launchsvc.c)). A classe `UTType` fica em [vscode_media.c](../../../userland/libsystem/vscode_media.c).

A chegada de URLs e documentos ao app funciona assim:

1. Ao terminar de abrir (`-[NSApplication finishLaunching]`), o processo principal registra no bootstrap o serviço `com.mos.abrir-url.<CFBundleIdentifier>`. Os helpers do Chromium, com `--type=`, ficam de fora.
2. Uma thread espera mensagens nesse serviço. Um `file://` é documento: vai ao tratador `aevt`/`odoc` ou a `application:openURLs:`/`openFiles:`/`openFile:`.
3. As outras URLs viram o evento `GURL` para o tratador do `NSAppleEventManager`, que é por onde chega o `open-url` do Electron. Sem tratador, vão a `application:openURLs:`.
4. O log mostra só o esquema e o host, porque a URL de volta do login leva um token.

Testes: os do banco rodam só com `-DMOS_UNIT_TESTS` (`kernel/fs/unit_tests.c`, `kernel/fs/ls_open_tests.c`), e `tools/lsregistertest.sh` deu 11/11 em 16 nov. ([servicos-seguranca-plano.md](../../servicos-seguranca-plano.md)). A verificação na VM está descrita em [launch-services.md](../../launch-services.md) e em [../arquivos/launch-services.md](../arquivos/launch-services.md).

## O que é stub ou parcial

| API | O que devolve / faz | Onde |
|---|---|---|
| 146 nomes Swift `$s10Foundation…` | Função vazia: retorno indefinido | [sys_zerados.c](../../../userland/libsystem/sys_zerados.c), [foundation-stubs.md](../../foundation-stubs.md) |
| 14 thunks do WhatsApp (`Mc`, pontes `NSDecimal`/`PersonNameComponents`) | Testemunha 0, ponte vazia | [fi_thunks.c](../../../userland/libsystem/fi_thunks.c), [foundation-swift-187.md](../../foundation-swift-187.md) |
| Os 204 nomes do WhatsApp no arm64 | `ret` | [fi_exports.c](../../../userland/libsystem/fi_exports.c) |
| Modos do run loop | Ignorados. `CFRunLoopAddCommonMode` vazio | [cfrunloop.c](../../../userland/libsystem/cfrunloop.c) |
| `NSDistributedNotificationCenter`, `CFNotificationCenterGetDistributedCenter` | Entrega só no próprio processo | [nsurl.c](../../../userland/libsystem/nsurl.c), [cfnotify.c](../../../userland/libsystem/cfnotify.c) |
| `NSPropertyListSerialization` com formato binário | Grava XML | [foundation_more.c](../../../userland/libsystem/foundation_more.c) |
| `NSJSONSerialization isValidJSONObject:` | Sempre YES | idem |
| `NSFileCoordinator` | Chama o bloco, sem coordenação | idem |
| `NSURL URLByResolvingSymlinksInPath`/`URLByStandardizingPath`/`absoluteURL` | O próprio objeto | [nsurl.c](../../../userland/libsystem/nsurl.c) |
| `CFStringGetCharactersPtr` | NULL (permitido pelo CF) | [fdn_cfstring.c](../../../userland/libsystem/fdn_cfstring.c) |
| `CFPreferencesAppValueIsForced`, `objectIsForcedForKey:` | 0 (não há MDM) | [prefs.c](../../../userland/libsystem/prefs.c) |
| iCloud no `NSFileManager` | nil / `NSFeatureUnsupportedError` | [fdn_filemanager.c](../../../userland/libsystem/fdn_filemanager.c) |
| `FSEventStreamScheduleWithRunLoop`/`SetDispatchQueue` | Guardam o ponteiro, sem efeito na entrega | [fsevents_core.inc](../../../userland/libsystem/fsevents_core.inc) |
| `FSEventsCopyUUIDForDevice`, `FSEventsPurgeEventsForDeviceUpToEventId` | Vazio / nada | idem |
| Security-scoped bookmarks | Sempre acessíveis (sem sandbox) | [bookmark.c](../../../userland/libsystem/bookmark.c) |
| `CFURLCreateBookmarkDataFromAliasRecord` | NULL | idem |
| APNs (`registerForRemoteNotifications`) | Erro `UNErrorDomain` | [usernotifications.c](../../../userland/libsystem/usernotifications.c) |
| Distributed Objects, `NSURLDownload`, `NSScriptSuiteRegistry` | nil, falha, registro vazio | [foundation_corpus.c](../../../userland/libsystem/foundation_corpus.c) |
| Classes de [classes_corpus.c](../../../userland/libsystem/classes_corpus.c) | Existem com a superclasse da Apple. Todo seletor devolve nil/0 | — |

## Testes

| Teste | O que cobre | Onde rodou | Placar, fonte e data |
|---|---|---|---|
| `tools/fdn_consts_test.c` | Constantes e `__CFStringMakeConstantString` | host (Mac) | 21/21, 13 dez. |
| `tools/cftest.c` | Núcleo CF (`cf_public_core.inc`): calendário, fuso, UUID, bag, NFC, URL, XML, número, stream, versão de bundle | host (Mac) | 40 ok, 0 falhas, 13 dez. |
| `tools/cfnotifytest.c` | `CFNotificationCenter` | host (Mac) | 15/15, 13 dez. |
| `tools/prefstest.c` | `CFPreferences`/`NSUserDefaults` (núcleo) | host (Mac, `-D_DARWIN_C_SOURCE`) | 110/110, 13 dez. |
| `tools/fmttest.c` | `fmt_core.inc` | host (Mac) | 94/94, 13 dez. |
| `tools/fdn_dec_test.c` | `NSDecimal` | host (Mac) | 50/50, 13 dez. |
| `tools/fdn_astr_test.c` | Trechos de atributos | host (Mac) | 19/19, 13 dez. |
| `userland/tests-appkit/un_host.c` | Centro de notificações | host (Mac, ASan) | 49/49, 13 dez. |
| `tools/fdn_i18n_test.c` | Locale, fuso, calendário | host Linux com ICU | 81/81 ([foundation-plano.md](../../foundation-plano.md), nov.) |
| `tools/fdn_fmt_test.c` | Formatadores | host Linux com ICU | 54/54 (idem). No Mac: 8/54, porque a ICU do Linux não carrega |
| `tools/fdn_text_test.c`, `fdn_scanner_test.c`, `fdn_charset_test.c`, `fdn_encoding_test.c` | `NSString`, `NSScanner`, `NSCharacterSet`, codificações | host Linux com ICU | 71/71, 67/67, 28/28, 52/52 (commits de 16 nov.) |
| `tools/fdn_set_test.c`, `fdn_indexset_test.c` | Hash do `NSSet`, faixas do `NSIndexSet` | host (cabeçalhos do libSystem + include do zig) | Sem placar registrado |
| `tools/attrlist_test.sh` | Bookmarks, alias, quarentena (mais `getattrlist`) | host Linux | 71 verificações ([bookmarks-quarentena.md](../../bookmarks-quarentena.md)) |
| `tools/fsevents_kernel_test.sh`, `tools/fseventstest.c` | FSEvents | host Linux | 23 e 42 verificações ([fsevents.md](../../fsevents.md)) |
| `userland/tests-swiftobjc/{foundation,essentials,foundation2,foundation3}` | Foundation Swift e pontes | `machotest` | 23/23, 21/21, 19/19, 35/35 (7 nov., [swift-objc-runtime.md](../../swift-objc-runtime.md)) |
| `tools/test-combine-foundation.sh` | Publishers do Foundation | `machotest` (Linux) | 17/17 (16 nov., [swiftui-e-uikit.md](swiftui-e-uikit.md)) |
| `userland/tests-darwinobjc/main.m` | Casos ObjC/CF do Darling (`cfbridge`, `cfurl_fm_basic`...) | Mach-O de teste | Sem placar registrado para este capítulo |

Só o `tools/fdn-i18n-teste.sh` está ligado ao `tools/build.sh` (linha 523). Fora do Linux, a parte com ICU desse script é pulada com aviso. Os outros testes da tabela rodam à mão, pelo comando no topo de cada arquivo. Nenhum teste da Foundation em C roda na VM. O que roda no QEMU são os apps reais: ver [estado-dos-apps.md](estado-dos-apps.md).

## Como contribuir

1. Meça antes: o `machocheck` mostra o que o app importa e não existe ([../compatibilidade/README.md](../compatibilidade/README.md)). Na execução, o stderr mostra `ainda não implementado no mOS` com a classe e o seletor.
2. Procure o seletor em todo o `userland/libsystem`. O registro que vale é o do `init` chamado por último (ordem na seção [Classes ObjC escritas em C](#classes-objc-escritas-em-c)).
3. Escreva o núcleo sem ObjC num `*_core.c`/`*.inc` e o teste de host em `tools/fdn_<x>_test.c`, com o comando no topo, como em `prefs_core.inc` + `prefstest.c` e `fdn_i18n_core.c` + `fdn_i18n_test.c`. O arquivo ObjC só traduz entre objetos e o núcleo.
4. Para o lado Swift, escreva em `userland/sdk/swift-objc/Foundation`, confira a ordem dos requisitos de protocolo com o `swift-frontend` (`-emit-ir`) e regenere [foundation-stubs.md](../../foundation-stubs.md) com `tools/fdn-inventario.py`.

## Divergências encontradas

1. **Comentário × código, `foundation_extra.c`:** o topo diz "NSTimeZone (UTC, como o resto do mOS), NSCalendar/NSDateComponents (gregoriano)". As versões de hoje são as de `fdn_i18n.c`, sobre a ICU, e o próprio arquivo diz isso na linha 113.
2. **Comentário × código, `cfrunloop.c`:** o topo diz que a espera "dorme em fatias de 1 ms". O código espera num futex, com teto de 128 ms, e o comentário de dentro explica que o 1 ms fixo foi abandonado.
3. **Comentário × código, `nsurl.c`:** o topo diz "URLs que não são de arquivo guardam só o texto; rede fica para depois". Hoje há `scheme`/`host`/`port`/`user`/`password`/`query`/`fragment` lidos do texto, e a rede está em `nsurlsession.c`.
4. **Comentário × código, `fi_swift.c` e `fi_thunks.c`:** os dois falam em "187" thunks em `fi_thunks.c`. Desde a remoção dos 69 nomes que o dylib real exporta, são 118 (`tools/fi_swift_187.txt` menos `tools/fi_swift_real.txt`), como diz [foundation-swift-187.md](../../foundation-swift-187.md).
5. **Comentário × código, `cf_sysversion.c`:** o comentário diz que o `NSProcessInfo` usa os valores do `sysctl`. O `pi_os_version` de `nsurl.c` tem 14.0.0 escrito no código. O valor coincide, mas mudar o `sysctl` não muda o `NSProcessInfo`. No mesmo processo, `foundation.c` registra `operatingSystemVersionString` = "mOS (compatível com macOS 15)", e o `nsurl.c` sobrescreve depois com "Versão 14.0 (mOS)".
6. **Doc × doc × código, contagem de stubs:** [foundation-plano.md](../../foundation-plano.md) diz "Restam 155". [foundation-stubs.md](../../foundation-stubs.md) diz 146, e o código (13 dez.) tem 146. [stubs.md](../../stubs.md) diz 553 funções vazias em `sys_zerados.c` e 124 de Foundation. Hoje são 523 linhas `void nome(void) {}` e 146 com `10Foundation`. O arquivo mudou em 22 nov., depois dos dois docs (16 nov.).
7. **Doc × código, [foundation-plano.md](../../foundation-plano.md):** a tabela "Onde fica cada parte" ainda lista `fdn_tipos.c`, `fdn_meta.S`, `fdn_url.c`, `foundation_swift_data.c` e `string_fdn.c`. A seção seguinte do mesmo documento diz que eles saíram, e eles não existem mais. O item 1 registra `fdn_consts_test` 14/14, e hoje são 21/21.
8. **Doc × código, [compat-apps.md](../../compat-apps.md) (linha 452):** diz que o FSEvents "entrega criar/editar/apagar por varredura". Hoje a entrega vem do journal do kernel. A varredura só existe no modo de teste `FSE_HOST`.
9. **Código × código:** `NSPropertyListSerialization` ignora o formato e grava XML, e `CFPropertyListCreateData` grava binário. Os dois caminhos da mesma API dão bytes diferentes.
