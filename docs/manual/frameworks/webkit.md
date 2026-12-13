# WebKit, JavaScriptCore e SafariServices

Esta página cobre o `WebKit.framework` que os apps de macOS ligam (o `WKWebView`, o `WebView` legado e o
`WebArchive`), o `JavaScriptCore.framework` e o `SafariServices.framework`. Os três foram escritos do zero sobre o
motor web próprio do mOS, o mesmo do navegador Horizonte. Não há código do WebKit da Apple.

Levantado em 13 dez. 2026 no `main` (`fed955d2`). Quando um doc antigo de `docs/` discorda do código, vale o código, e
a diferença vai para [Divergências encontradas](#divergências-encontradas).

| Framework | Código | Onde roda o motor |
|---|---|---|
| WebKit | [userland/frameworks/WebKit/WebKit.m](../../../userland/frameworks/WebKit/WebKit.m) (2.661 linhas) | **no kernel**, pela syscall `SYS_WEB` |
| JavaScriptCore | [userland/frameworks/JavaScriptCore](../../../userland/frameworks/JavaScriptCore) (`jsc_api.c`, `JSC.m`) | **no processo do app** |
| SafariServices | [userland/frameworks/SafariServices/SafariServices.m](../../../userland/frameworks/SafariServices/SafariServices.m) (71 linhas) | não há motor: responde como um Mac sem o Safari |

O motor web fica em [kernel/web](../../../kernel/web) (cerca de 41 mil linhas de C em 13 dez.): HTML, CSS, layout,
imagens, SVG, canvas 2D e o JavaScript "Brisa" (`js_*.c`). O Horizonte ([kernel/apps/horizonte.c](../../../kernel/apps/horizonte.c))
usa esse motor dentro do kernel, mas, desde 7 nov. 2026, só como reserva: com o Chromium instalado, o Horizonte abre as
páginas nele ([navegador-chromium.md](../../navegador-chromium.md)). O `WKWebView` **nunca** usa o Chromium. Ele usa
sempre o motor próprio. A interface do Horizonte é assunto de [../interface/README.md](../interface/README.md).

## Como um `WKWebView` chega ao motor

O motor **não** roda no processo do app. Cada `WKWebView` pede ao kernel uma "vista": uma aba sem janela, com
documento, folhas de estilo, imagens, JavaScript, histórico e controles de formulário, pintada num `surface_t` BGRA do
tamanho da vista ([kernel/web/webview.c](../../../kernel/web/webview.c)). O framework fala com ela pela syscall
`SYS_WEB` (número 59). As operações `MOS_WEB_*` e os bits de evento `MOS_WEB_EV_*` estão em
[kernel/include/syscall.h](../../../kernel/include/syscall.h).

```mermaid
flowchart LR
    subgraph app["processo do app (ring 3)"]
        A["WKWebView / WebView<br/>delegates, KVO"] -->|"NSTimer 1/60 s"| P["MOS_WEB_PUMP"]
        A -->|"mouse, roda, teclado"| I["MOS_WEB_INPUT"]
        A -->|"evaluateJavaScript"| E["MOS_WEB_EVAL"]
        B["buffer BGRA do app"] --> D["drawRect:<br/>cx_gfx_image_px (appkit.c)"]
    end
    subgraph k["kernel"]
        V["vista (webview.c)<br/>uma por WKWebView"] --> M["kernel/web<br/>html, css, layout, js_*"]
        M --> S["surface_t BGRA"]
    end
    P -->|"int 0x80 / svc"| V
    I --> V
    E --> V
    S -->|"MOS_WEB_PAINT"| B
    D --> W["window server e compositor<br/>(kernel/ui, kernel/gfx)"]
```

- **Ida e volta sem bloquear.** Um `NSTimer` de 1/60 s chama `MOS_WEB_PUMP`. Ele avança a rede, as folhas externas, as
  imagens, os temporizadores e os scripts da página, e devolve os eventos acumulados (`START`, `COMMIT`, `FINISH`,
  `FAIL`, `TITLE`, `URL`, `MSG`, `NAVREQ`, `DIALOG`...). O framework transforma cada bit numa chamada de delegate ou
  numa notificação KVO.
- **Pintura.** `MOS_WEB_PAINT` copia o surface para um buffer do app só quando algo mudou. O `drawRect:` compõe esse
  buffer na janela. Com `drawsBackground = NO`, o kernel desfaz a pré-multiplicação.
- **Entrada.** Os eventos de `NSView` (`mouseDown:`, `scrollWheel:`, `keyDown:`...) viram `MOS_WEB_INPUT`, que devolve
  o cursor (seta, I ou mão). Os controles de formulário são os widgets do kernel (`ui_textfield`, `ui_button`...).
- **Dono e vida.** A vista é do processo que a criou. `webview_user_exit` a libera quando o processo sai.
- **Concorrência e pilha.** Toda syscall roda com a trava grande, então o estado global do motor nunca é tocado por
  dois núcleos ao mesmo tempo. O motor JS aceita até 600 KiB de recursão e a pilha de kernel de uma thread de usuário
  tem 32 KiB. Por isso a `SYS_WEB` roda numa pilha própria de 1,5 MiB.
- **ARM64.** O `WebKit.m` tem os dois caminhos de syscall: `int 0x80` no x86_64 e `svc #0x4d4f` (número em `x8`) na
  fatia arm64, que o processo traduzido usa ([../tradutor/README.md](../tradutor/README.md)). O `tools/build.sh` monta
  as duas fatias. Não achei registro de teste da fatia arm64 do WebKit.

O framework vai para `/System/Library/Frameworks/WebKit.framework/Versions/A/WebKit` ([tools/build.sh](../../../tools/build.sh),
seção `==> WebKit.framework`). O libSystem ainda tem classes de fachada `WKWebView`, `WKWebViewConfiguration` e
`WKWebsiteDataStore` em [userland/libsystem/vscode_fwclasses.c](../../../userland/libsystem/vscode_fwclasses.c), para
apps que só referenciam o WebKit. Elas são marcadas com `cx_mark_stub_class`, e `NSClassFromString` prefere a classe do
framework quando ele carrega (o teste confere isso).

## O que a API cobre

Tudo abaixo está em `WebKit.m`. A coluna "teste" diz se `userland/tests-webkit/main.m` tem um caso para isso; o placar
desse teste está em [Testes](#testes).

| Área | O que existe | Teste |
|---|---|---|
| Carregar | `loadRequest:` (GET e POST), `loadHTMLString:baseURL:`, `loadData:MIMEType:characterEncodingName:baseURL:`, `loadFileURL:allowingReadAccessToURL:` e `loadFileRequest:` (viram `loadRequest:`; o diretório de leitura é ignorado), `loadSimulatedRequest:` (vira `loadHTMLString`/`loadData`); esquemas `about:`, `file:`, `data:`, `http(s):` | sim (`loadHTMLString`, `loadData` `text/plain`, URL inválida) |
| Navegação | `goBack`, `goForward`, `goToBackForwardListItem:`, `reload`, `stopLoading`, `canGoBack`/`canGoForward`, `WKBackForwardList`. O histórico guarda o HTML de `loadHTMLString`/`loadData`, então voltar mostra a página de novo | sim |
| `WKNavigationDelegate` | `decidePolicyForNavigationAction` (toda navegação passa por ela, inclusive as de iframe: `_reqSubframe` no `WebKit.m`, `wv_frame_policy` no `webview.c`), `decidePolicyForNavigationResponse` (chamado **depois** do commit; "cancelar" volta à página anterior), `didStartProvisional…`, `didReceiveServerRedirect…`, `didCommit…`, `didFinish…`, `didFailProvisional…`/`didFail…` com `NSURLErrorDomain`, `shouldGoToBackForwardListItem:willUseInstantBack:` (sempre com `NO`) | sim, exceto redirect e resposta |
| `WKUIDelegate` | `createWebViewWithConfiguration:…` (`target=_blank`, ⌘-clique, `window.open`), `runJavaScriptAlert/Confirm/TextInputPanel…`, `webViewDidClose:` | `alert`, `confirm`/`prompt` (caso 14b) |
| JavaScript | `evaluateJavaScript:` (as duas formas; `inContentWorld:` aceita e ignora o mundo) devolve NSString, NSNumber, NSNull, NSDictionary, NSArray ou NSDate, sempre de forma assíncrona, ou `WKErrorJavaScriptExceptionOccurred`/`…ResultTypeIsUnsupported`; `callAsyncJavaScript:arguments:…` espera promessas | sim |
| Mensagens | `WKUserContentController`, `addScriptMessageHandler:name:` → `window.webkit.messageHandlers.<nome>.postMessage(x)` → `userContentController:didReceiveScriptMessage:`; `addScriptMessageHandlerWithReply:` (a promessa do JS resolve ou rejeita com a resposta do app); `WKScriptMessage.frameInfo.isMainFrame` real | sim (com e sem resposta) |
| Scripts injetados | `WKUserScript` `AtDocumentStart` e `AtDocumentEnd`; `forMainFrameOnly:NO` roda nos iframes | sim (quadro principal) |
| Esquemas próprios | `setURLSchemeHandler:forURLScheme:` e `WKURLSchemeTask`, só para o documento principal | sim |
| KVO | `title`, `URL`, `loading`, `estimatedProgress`, `canGoBack`, `canGoForward`, `hasOnlySecureContent` | `title`, `loading`/`estimatedProgress` |
| Outros | `findString:withConfiguration:`, `takeSnapshotWithConfiguration:`, `pageZoom`, `magnification`, `drawsBackground`, `customUserAgent`, `WKWebsiteDataStore`, `WKHTTPCookieStore` (sobre o `NSHTTPCookieStorage`), `WKProcessPool`, `WKPreferences`, `WKWebpagePreferences` | `findString` |
| WebKit1 | `WebView` (subclasse do `WKWebView`), `WebFrame` (com `loadData:…completionHandler:`, que o Sparkle usa), `WebDataSource`, `WebPreferences`, `stringByEvaluatingJavaScriptFromString:`, `frameLoadDelegate`, `policyDelegate`, `WebUIDelegate` síncrono, constantes `WebAction*Key`, e `DOMNode`/`DOMElement`/`DOMDocument` e família rodando no JS da vista (`window.__mosDom`) | `WebView`, `WebFrame loadData` |
| Arquivo web | `WebArchive` e `WebResource` com as chaves do plist da Apple (`WebMainResource`, `WebSubresources`, `WebSubframeArchives`...). `data` grava plist XML; `initWithData:` lê XML e bplist; lixo devolve `nil`. Não é um `.webarchive` binário idêntico ao da Apple | sim (7 casos) |

### O que é stub ou não acontece

O framework não inventa eventos que o motor não produz. Nestes casos o método existe e responde, mas sem efeito real:

| Chamada | O que devolve ou faz |
|---|---|
| `WKContentWorld` (`pageWorld`, `defaultClientWorld`, `worldWithName:`) | objetos com nome; todo script roda no mundo da página |
| `WKContentRuleListStore` | `compileContentRuleListForIdentifier:` valida o JSON (precisa ser um array) e guarda a lista; `lookUp`/`remove`/`getAvailable…` funcionam. **Nenhuma regra é aplicada**: o motor não bloqueia conteúdo |
| `createPDFWithConfiguration:` | `nil` + erro `WKErrorUnknown` ("PDF não é suportado pelo motor web do mOS") |
| `createWebArchiveDataWithCompletionHandler:` | `nil` + erro. A classe `WebArchive` funciona; o que falta é o `WKWebView` gerar um arquivo da página aberta |
| `printOperationWithPrintInfo:` | `nil` |
| `startDownloadUsingRequest:`, `resumeDownloadFromResumeData:` | o bloco recebe `nil`. Não há `WKDownload` |
| `pauseAllMediaPlayback…`, `requestMediaPlaybackState…`, `setCameraCaptureState:`, `setMicrophoneCaptureState:` | chamam o bloco; o estado de mídia é sempre 0 |
| Desafio de autenticação, `didBecomeDownload:`, painel de arquivo, permissão de mídia, geolocalização e tela cheia, `willSubmitForm:` | o delegate nunca é chamado. A lista de quem implementa cada um está em [webkit-apis-alvo.md](../../webkit-apis-alvo.md) |

## Diálogos JS: o script para, o app não

Até 16 nov. 2026, `alert`, `confirm` e `prompt` não paravam o script. Desde o commit `85ecf42f` (16 nov.) eles param.
Cada chamada `SYS_WEB` roda numa corrotina com pilha própria ([kernel/web/costack.c](../../../kernel/web/costack.c)). O
diálogo guarda o estado de execução do motor (`js_exec_suspend` em `js_core.c`), cede, e a syscall volta com
`MOS_WEB_EV_DIALOG`. O framework lê o diálogo (`MOS_WEB_DIALOG` GET), chama o `WKUIDelegate` e responde quando o
`completionHandler` roda (REPLY). O script continua do ponto exato.

O que isso quer dizer para quem escreve app:

- **A thread do app não bloqueia.** O `completionHandler` pode ser chamado mais tarde, de outro ponto do run loop.
- Com o diálogo aberto, a vista só aceita leituras: `PUMP` não avança e `PAINT` mostra o último quadro. `LOAD`, `GO`,
  `EVAL`, `DECIDE` e `INPUT` recebem `-MOS_EBUSY`, e o framework os adia para quando o diálogo fecha. As outras vistas
  seguem rodando JS, e o coletor varre a pilha suspensa.
- O `evaluateJavaScript` que abriu o diálogo recebe `-MOS_EINPROGRESS` e o resultado chega depois, por
  `MOS_WEB_EV_EVALDONE`.
- Sem delegate, as respostas são as do WebKit: `alert` segue, `confirm` é `false`, `prompt` é `null`.
- A `WebView` legada usa o `WebUIDelegate` síncrono, e `stringByEvaluatingJavaScriptFromString:` atende o diálogo na
  hora.

Teste de host: `tools/web_host_dialog.c` (4 casos), dentro de `tools/web_host.sh`, que deu 215/215 no commit. Na VM só
existe o caso 14b do `tests-webkit`, que nunca rodou (ver [Testes](#testes)).

## Tetos do motor

O motor é o mesmo para o `WKWebView` e para o Horizonte em modo de reserva. Medido no código em 13 dez.:

| Recurso | Estado | Onde |
|---|---|---|
| HTML, CSS, layout, formulários | implementado | `html.c`, `css.c`, `layout.c` |
| Imagens PNG, JPEG, GIF, BMP | implementado (GIF e WebP animados mostram só o 1º quadro) | `image.c` |
| WebP | implementado: VP8L, VP8, alfa, VP8X, ANMF (1º quadro). Bate bit a bit com o libwebp em 13 arquivos (`tools/web_host_webp.c`, host Linux) | `webp.c` |
| `<picture>`, `srcset` | implementado; tipo sem decodificador (AVIF, JPEG XL) cai no candidato seguinte | `layout.c` |
| SVG | inline, em `<img>` e em `data:`: formas, `path`, gradientes, `clipPath`, `<mask>`, `<pattern>`, `<marker>`, `<textPath>` e parte dos filtros; filhos do `<svg>` no DOM do JS | `svg.c` |
| Iframes | implementado: `src`, `srcdoc`, `sandbox`, `allow`, `window[i]`, `postMessage`, `WindowProxy` entre origens, histórico próprio, formulários, `WKFrameInfo` | `frame.c` |
| Canvas 2D, `OffscreenCanvas` | implementado | `canvas.c`, `canvas_js.c` |
| WebGL | **não existe.** `getContext("webgl")`/`"webgl2"` devolve `null` | `canvas_js.c` |
| `<video>`, `<audio>` | **não existe**: o parser conhece os nomes, mas não há reprodução | `html.c` |
| AVIF, PDF, impressão | **não existe** | — |
| Fetch, XHR, Streams, Workers, `crypto.subtle`, observadores, History API | implementado | `web_*.c`, `js_dom.c` |

A lista completa, com o teste de host de cada item, está em [web-electron-plano.md](../../web-electron-plano.md). O
último placar registrado do harness de host do motor é `host 746/746, jsc 34/34` (commit `e55b0914`, 16 nov. 2026,
Linux). O `tools/web_host.sh` não tem ramo `Darwin` e não é chamado pelo `tools/build.sh`: ele não roda no build
comum.

## JavaScriptCore

O `JavaScriptCore.framework` compila o mesmo motor Brisa (`kernel/web/js_*.c` sem `js_dom.c`, mais `util.c`) **para o
userland** e o liga ao processo do app. Não há syscall: um `JSContext` é um reino do motor dentro do processo, atrás de
uma trava recursiva, como uma `JSVirtualMachine`.

- **API C** ([jsc_api.c](../../../userland/frameworks/JavaScriptCore/jsc_api.c), commit `cf1a2328`, 16 nov.): grupos e
  contextos, `JSEvaluateScript` (com `this` próprio e microtarefas), `JSCheckScriptSyntax`, `JSGarbageCollect`, todo o
  `JSValue*`, `JSString*` em UTF-16, `JSObject*`, `JSClass` com estáticos e callbacks, typed arrays (inclusive
  `…WithBytesNoCopy`). Um `JSValueRef` é o valor do motor (NaN-boxing) com XOR, para o número `+0.0` não virar `NULL`.
  O coletor varre a pilha da thread inteira, então valores em variáveis locais continuam vivos.
- **API Objective-C** ([JSC.m](../../../userland/frameworks/JavaScriptCore/JSC.m), commit `6a1462dd`, 16 nov.):
  `JSVirtualMachine`, `JSContext`, `JSValue`, `JSManagedValue`, `JSExport` (com `JSExportAs`), blocos como funções JS.
  As chamadas nativas usam um protótipo fixo de 6 inteiros + 8 doubles, que vale na System V e no AAPCS64.
- **Não existe:** `hasInstance` e `convertToType` dos `JSClass`, structs por valor (CGRect, NSRange) nas conversões
  ObjC (lançam `TypeError` no JS), `JSScript` e módulos.
- **Build:** `jsc_build` no `tools/build.sh`, nas fatias `x86_64-macos` e `aarch64-macos`.

Testes:

| Teste | Onde | Placar registrado |
|---|---|---|
| `tools/jsc_host.sh` (`tools/jsc_host_test.c`) | host Linux | 34/34 (commits de 16 nov., o último `e55b0914`) |
| `userland/tests-jsc/main.m` (`tools/build-jsctest.sh`), fatia arm64 | VM, pelo tradutor | 14/14 (commit `60963c13`, 16 nov.) |
| o mesmo teste, x86_64 | VM | não achei registro de execução |

## SafariServices

O mOS não tem Safari. O `SafariServices.framework` (commit `6c42a6ee`, 16 nov.) existe para os apps que trazem uma
extensão do Safari ligarem e não caírem:

- `SFSafariApplication openWindowWithURL:` abre a URL no navegador padrão do mOS (`NSWorkspace openURL:`) e chama o
  bloco com `nil`.
- `getActiveWindow…` devolve `nil`; `getAllWindows…` devolve um array vazio.
- `showPreferencesForExtension…`, `dispatchMessageWithName:…` e `SFSafariExtensionManager getStateOfSafariExtension…`
  devolvem um erro do `SFErrorDomain` (`SFErrorNoExtensionFound`, "O Safari não está instalado neste sistema").
- `SFSafariExtensionHandler` existe com os métodos vazios, para a subclasse do app ligar. Ninguém a instancia.

Não há teste. Compila para `x86_64-macos` (mensagem do commit).

## Testes

`userland/tests-webkit/main.m` é um app AppKit com um `WKWebView` numa janela. Ele imprime `webkit: ok <nome>` ou
`webkit: FALHA <nome>` no serial e termina com `webkit: N/M ok`. Monta-se com `tools/build-webkittest.ps1`, que só existe
em PowerShell: não há versão `.sh`, então ele não roda no build de Linux nem no de macOS.

| Registro | Data | Onde | Placar |
|---|---|---|---|
| último registro de VM | 8 nov. 2026 ([falta-compat.md](../../falta-compat.md)) | QEMU | **55/55** |
| PR #24 (`b0246c35`, merge `e5b590e2`) acrescentou os casos de `WebArchive`, recusa do histórico e `WebFrame loadData:completionHandler:` | 10 nov. | **não rodou na VM** (a descrição do PR diz: "Build completo e VM: não rodaram") | — |
| `85ecf42f` acrescentou o caso 14b (`confirm`/`prompt` com resposta assíncrona) | 16 nov. | "para o build final"; sem registro de execução | — |

Confirmado: o 55/55 é anterior ao PR #24, como já diz [web-electron-plano.md](../../web-electron-plano.md), e nenhum
registro posterior roda o teste na VM. O fonte de hoje tem 51 chamadas a `check()`. O total `M` impresso não é fixo,
porque o helper `eval:` registra também uma verificação de assincronia a cada chamada. Os casos acrescentados depois de
8 nov. estão **não testados na VM**.

Para rodar (Windows, do cabeçalho do teste):

```powershell
.\build.ps1 -OutDir build-wk
.\tools\build-webkittest.ps1 -OutDir build-wk
.\run.ps1 -Headless -Image build-wk\mOS.img -Serial build-wk\serial.log    # procure "webkit:" no log
```

Os testes do motor que valem para os dois (WebKit e Horizonte) são de host: `tools/web_host.sh` e os
`tools/web_host_*.c`. O scanner `tools/webkit_api_scan.py` (6 testes em `tools/webkit_api_scan_test.py`) mede quais
classes e seletores do WebKit cada app importa.

## Quais apps usam

A varredura de 10 nov. 2026 ([webkit-apis-alvo.md](../../webkit-apis-alvo.md)) mostrou que o WebKit pesa menos do que
parece: os apps Electron (VS Code, Slack, Cursor, Claude, Grok Bot) não ligam o WebKit no executável. Eles só o importam
em bibliotecas de login da Microsoft (MSAL, OneAuth), e o Sparkle das atualizações traz o `WebView` legado. Quem liga
o WebKit no executável são o WhatsApp, o Setapp e o Postico. O `CUALockScreenGuardian` do ChatGPT importava
`WebArchive`/`WebResource` como import forte, e foi por isso que essas classes surgiram. O estado de cada app fica em
[estado-dos-apps.md](estado-dos-apps.md).

## Divergências encontradas

- **[falta-compat.md](../../falta-compat.md) (8 nov.)** diz que faltam iframes, SVG e WebP e que os diálogos JS não
  bloqueiam. O código de hoje tem os três (`frame.c`, `svg.c`, `webp.c`) e diálogos que param o script (`85ecf42f`,
  16 nov.). O "WebKit completo, 55/55" desse doc também não cobre os casos acrescentados depois.
- **[webkit.md](../../webkit.md)** diz que os iframes ficam "sem `sandbox` nem `WKFrameInfo`". O commit `f9f8ca24`
  (16 nov.) implementou os dois, e o próprio doc já tinha trocado o texto dos diálogos.
- **[web-electron-plano.md](../../web-electron-plano.md)** lista como "falta" a política de navegação dos iframes,
  `SharedWorker`, `OffscreenCanvas` e `filter`. O código já tem a política (`wv_frame_policy` no `webview.c`, `_reqSubframe`
  no `WebKit.m`), o `SharedWorker` (`e6743716`), o `OffscreenCanvas` (`oc_getcontext` em `canvas_js.c`) e a propriedade
  `filter` do contexto 2D (mesmo arquivo; não conferi quais filtros ela aplica). A tabela de
  "ponto de partida" desse doc fala em `WebKit.m` de 2.257 linhas e em "JavaScriptCore não existe": era o estado de
  15 nov.
- **[webkit.md](../../webkit.md)** diz que o `build.ps1` compila o framework. Hoje o `tools/build.sh` também compila,
  com fatia arm64. Só o teste (`build-webkittest.ps1`) continua restrito ao Windows.
- **`createWebArchiveDataWithCompletionHandler:`** devolve erro, mas os docs falam do `WebArchive` como "funcional" sem
  fazer essa separação. A classe funciona; o `WKWebView` não gera arquivo da página aberta.
