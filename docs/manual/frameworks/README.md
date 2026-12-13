# Frameworks de macOS e apps de terceiros

Esta área explica as bibliotecas de alto nível que o mOS oferece aos apps de macOS (AppKit, Foundation, CoreGraphics,
rede, segurança, mídia, Metal, WebKit, SwiftUI e as APIs legadas) e o estado registrado de cada app de terceiros que o
projeto usa como teste. O caminho anterior a isso fica em outras áreas:

- carregador Mach-O, `libSystem.mos` como binário, runtimes de C, C++, Objective-C e Swift, libdispatch e a interface
  com o XNU: [../compatibilidade/README.md](../compatibilidade/README.md);
- tradutor ARM64 (`a64rt`): [../tradutor/README.md](../tradutor/README.md);
- window server, compositor e navegador Horizonte vistos pelo lado do desktop: [../interface/README.md](../interface/README.md);
- drivers de áudio, vídeo e o TLS do kernel: [../drivers/README.md](../drivers/README.md).

O levantamento foi feito em 13 dez. 2026 sobre o `main` (`fed955d2` a `33b5ec6e`). Os placares marcados como
"13 dez." foram rodados nesse dia em testes de host, num Mac arm64, durante a escrita destas páginas. Os outros vêm
do doc ou do commit citado ao lado. Nenhuma página desta área subiu a VM.

"Mac" e "macOS" são marcas da Apple Inc. O mOS não é afiliado nem endossado pela Apple. O projeto não inclui
ícones, fontes ou imagens da Apple; quanto a código, veja a divergência 1 no fim desta página. Não há descriptografia
de FairPlay nem de outro DRM: o instalador recusa bundles com `Contents/SC_Info`.

## Como os frameworks chegam ao app

```mermaid
flowchart TB
    APP["App de macOS (Mach-O x86_64,<br/>ou arm64 pelo tradutor)"]
    subgraph LS["libSystem.mos (ELF freestanding, embutido no kernel)"]
        C["AppKit, Foundation, CoreFoundation, CoreGraphics, CoreText,<br/>ImageIO, QuartzCore, Metal, OpenGL, AVFoundation, CoreAudio,<br/>Security, Network, CFNetwork, Carbon... (userland/libsystem)"]
    end
    subgraph FW["Mach-O próprios do disco"]
        F["WebKit, JavaScriptCore, UIKit, SwiftUI (OpenSwiftUI),<br/>CryptoKit, CoreImage, CoreData, StoreKit...<br/>(userland/frameworks, userland/sdk)"]
    end
    K["kernel: window server (GUI_* 64..79), motor web (SYS_WEB),<br/>TCP/IP + TLS, mixer de áudio (DEV_AUDIO_*), portas Mach"]
    APP -->|"imports resolvidos pelo carregador"| C
    APP --> F
    F --> C
    C -->|"int 0x80"| K
```

Quase todos os frameworks da Apple são arquivos C dentro de [userland/libsystem](../../../userland/libsystem), agrupados
pelo prefixo do nome (`appkit_*`, `fdn_*`, `cg_*`, `gl_*`, `mnet_*`...). Em 13 dez. eram cerca de 680 arquivos, 481
deles `.c` (contados na árvore de trabalho). Eles saem num único `libSystem.mos`. Os frameworks que precisam ser Mach-O de
verdade (Swift, ou um bundle `.framework` que o app procura no disco) ficam em
[userland/frameworks](../../../userland/frameworks) (28 diretórios) e em [userland/sdk](../../../userland/sdk).
Esses vão para `/System/Library/Frameworks` da imagem.

Nada disso usa GPU. A janela de um app não é um buffer compartilhado: o AppKit manda um lote de comandos de desenho
(`GUI_DRAW`, até 512 KiB) e o kernel rasteriza na CPU ([appkit-e-janelas.md](appkit-e-janelas.md)).

## Páginas

| Página | Assunto |
|---|---|
| [appkit-e-janelas.md](appkit-e-janelas.md) | `NSApplication`, `NSWindow`/`NSView` até o window server, eventos, menus, status item, Dock, nib, `Assets.car`, aparência |
| [graficos-coregraphics-coretext.md](graficos-coregraphics-coretext.md) | CoreGraphics, CoreText e fontes, ImageIO, QuartzCore/CoreAnimation, IOSurface, PDF/PDFKit, CoreImage, QuickLook, CoreVideo, ColorSync |
| [foundation.md](foundation.md) | Foundation e CoreFoundation em C, o Foundation do Swift, preferências, FSEvents, notificações, Launch Services do lado do app |
| [rede-e-seguranca.md](rede-e-seguranca.md) | Sockets, CFNetwork, `URLSession`, Network.framework, TLS pelo SecureTransport, Security, Keychain, CommonCrypto, CryptoKit, TCC, assinatura, sandbox, XPC |
| [midia.md](midia.md) | CoreAudio, AudioToolbox, AVFoundation, CoreMedia, VideoToolbox, decodificadores, câmera e microfone, licenças |
| [metal-e-opengl.md](metal-e-opengl.md) | Metal na CPU, `.metallib`/AIR, OpenGL e GLU, código da GPU AMD, Accelerate, CoreML, Vision |
| [webkit.md](webkit.md) | `WKWebView` sobre o motor do Horizonte, JavaScriptCore, SafariServices |
| [electron.md](electron.md) | O que o mOS dá aos apps Electron e ao Chromium: IPC Mach, IOSurface, fuses, asar, portes do VS Code e do Chrome |
| [swiftui-e-uikit.md](swiftui-e-uikit.md) | SwiftUI pelo OpenSwiftUI, UIKit/Catalyst, Combine, TipKit e os frameworks Swift recentes |
| [computer-use.md](computer-use.md) | CGEvent, ScreenCaptureKit, CGWindowList, acessibilidade (AX) local e entre processos, TCC |
| [retrocompatibilidade.md](retrocompatibilidade.md) | Carbon, File Manager, Resource Manager, Apple Events, CSSM, assinatura antiga, versão de macOS anunciada, sufixos `$INODE64`/`$UNIX2003` |
| [outros-frameworks.md](outros-frameworks.md) | StoreKit, CloudKit, Contacts, CoreData, Spotlight, MapKit, CoreBluetooth, IOKit, Virtualization, PassKit, os_log, compressão e os demais |
| [estado-dos-apps.md](estado-dos-apps.md) | App por app: medido, executado (onde e quando), stub, não testado |
| [corpus-e-lacunas.md](corpus-e-lacunas.md) | O corpus de 300 apps, o `machocheck` em massa, as lacunas por dono e como uma lacuna se fecha |
| [como-testar-um-app.md](como-testar-um-app.md) | O fluxo real: `machocheck` → disco de apps ou imagem de teste → QEMU → log serial → registro no doc |

## Como ler o estado

Todas as páginas usam a mesma separação, a do README da raiz:

- **implementado**: existe no código, com o arquivo citado;
- **testado**: um teste registrou o resultado, e a página diz onde (host, `machotest`, QEMU/TCG, QEMU/WHPX), com que
  placar e de que fonte;
- **stub**: o nome existe, mas o comportamento não é o do macOS (a página diz o que ele devolve);
- **não testado**: nenhum registro cobre.

Um nome exportado não quer dizer que a função está certa. Um app medido pelo `machocheck` com 0 ausentes não quer
dizer que ele abre.

## Os frameworks em uma tabela

Os caminhos são relativos a `userland/libsystem`, salvo indicação. O estado resume a página do tópico, que tem o
detalhe e a fonte de cada número.

### Interface e gráficos

| Framework | Código | Estado |
|---|---|---|
| AppKit | [appkit*.c](../../../userland/libsystem/appkit.c) (cerca de 58 arquivos), nib em [nibarchive.c](../../../userland/libsystem/nibarchive.c); overlay Swift em [userland/frameworks/AppKit](../../../userland/frameworks/AppKit) | Implementado; 27 testes de host passaram em 13 dez. (tabela 89/89, status item 48/48). Na VM, o único registro é o do Postico abrindo (22 nov., `657e3b07`) |
| CoreGraphics | [coregraphics.c](../../../userland/libsystem/coregraphics.c), `coregraphics_*.inc`, `cg_*.c` | Completo no `CGBitmapContext`. No `CGContext` de um `drawRect:`, imagem, CTM, gradiente e glifos não desenham |
| CoreText | [coretext.c](../../../userland/libsystem/coretext.c), `ct_*.c`, [fontmono.c](../../../userland/libsystem/fontmono.c) | Layout, bidi e frames; pinta só em bitmap ou PDF. A fonte é a Inter do kernel, com Noto de reserva para árabe, hebraico e CJK |
| ImageIO | [imageio.c](../../../userland/libsystem/imageio.c), `iio_*.c` | Lê PNG, JPEG, GIF, TIFF, BMP, ICO, CUR e WebP e grava os cinco primeiros. Não lê HEIC, AVIF nem JPEG 2000 |
| QuartzCore / CoreAnimation | [quartzcore.c](../../../userland/libsystem/quartzcore.c), [coreanimation.c](../../../userland/libsystem/coreanimation.c), `caemit.c`, `caconstraint.c` | Composição na CPU com 3D, réplicas, partículas e tiles, e animações explícitas a 60 Hz. Sem animações implícitas |
| IOSurface | [iosurface.c](../../../userland/libsystem/iosurface.c) | Pixels mapeados, ID global, porta Mach e XPC. Sem teste de host |
| PDF (CGPDF) e PDFKit | `cgpdf*.c`, `pdf_*.c`, [pdfkit.c](../../../userland/libsystem/pdfkit.c) | Leitura, desenho e gravação testados no host (16 nov.). O `PDFView` só compila |
| CoreImage | [userland/frameworks/CoreImage](../../../userland/frameworks/CoreImage) | 49 filtros na CPU e QR real. Os detectores de rosto, retângulo e texto não acham nada. Sem `CIKernel` |
| QuickLook / QuickLookUI | [quicklook_fw.c](../../../userland/libsystem/quicklook_fw.c), [userland/frameworks/QuickLookUI](../../../userland/frameworks/QuickLookUI) | Painel, view, `.appex` e `.qlgenerator` implementados, sem teste |
| CoreVideo | [corevideo.c](../../../userland/libsystem/corevideo.c) | `CVDisplayLink` a 60 Hz e `CVPixelBuffer` sobre `IOSurface` |
| ColorSync | [colorsync.c](../../../userland/libsystem/colorsync.c), [cms.c](../../../userland/libsystem/cms.c) | Lê ICC v2/v4 e grava v2. No host, a pior diferença contra o LittleCMS foi 1,23/255 |

### Foundation, rede e segurança

| Framework | Código | Estado |
|---|---|---|
| Foundation (ObjC) | [foundation.c](../../../userland/libsystem/foundation.c), `fdn_*.c`, [kvo.c](../../../userland/libsystem/kvo.c), [plist.c](../../../userland/libsystem/plist.c), [nsurl.c](../../../userland/libsystem/nsurl.c) | Classes ObjC escritas em C. Texto, locale e formatadores usam a ICU 74.2. `NSRegularExpression` e `NSPredicate` têm motor próprio e parcial |
| CoreFoundation | [cf_public.c](../../../userland/libsystem/cf_public.c), [cfrunloop.c](../../../userland/libsystem/cfrunloop.c), [cfnotify.c](../../../userland/libsystem/cfnotify.c) e vizinhos | O objeto CF é o próprio objeto ObjC (toll-free por construção). O `CFRunLoop` ignora modos |
| Foundation (Swift) | `libswiftFoundation.dylib` de [tools/build-swift-foundation-objc.sh](../../../tools/build-swift-foundation-objc.sh), [userland/sdk/swift-objc/Foundation](../../../userland/sdk/swift-objc/Foundation) | swift-foundation real (FoundationEssentials) mais fontes do mOS, sem FoundationInternationalization. 146 nomes ainda vazios em `sys_zerados.c` (13 dez.) |
| Preferências (`NSUserDefaults`, `CFPreferences`) | [prefs.c](../../../userland/libsystem/prefs.c) | Arquivos em `~/Library/Preferences`, sem `cfprefsd`. Host 110/110 (13 dez.) |
| FSEvents | [fsevents.c](../../../userland/libsystem/fsevents.c) | Sobre o journal do kernel. O callback roda na thread do stream |
| UserNotifications / `NSUserNotification` | [usernotifications.c](../../../userland/libsystem/usernotifications.c), [nsusernotification.c](../../../userland/libsystem/nsusernotification.c) | Centro local com banner e TCC, sem APNs. Host 49/49 (13 dez.) |
| Launch Services (lado do app) | [openurl.c](../../../userland/libsystem/openurl.c) → `kernel/compat/launchsvc.c` | `LS*` e `NSWorkspace` sobre `SYS_LS` |
| Bookmarks e quarentena | [bookmark.c](../../../userland/libsystem/bookmark.c), [quarantine.c](../../../userland/libsystem/quarantine.c) | Formato `book` e libquarantine sobre xattrs; 71 verificações no host Linux |
| Sockets BSD e resolvedor | `sockets*.c`, [resolv.c](../../../userland/libsystem/resolv.c) | Sobre a pilha do kernel: TCP 16/16, IPv6 11/11 e UDP 34/34 no QEMU (nov.). `gethostbyname` real (PR #692) |
| SecureTransport (TLS) | [securetransport.c](../../../userland/libsystem/securetransport.c) → `kernel/net/tls.c` | Cliente TLS 1.3/1.2 do kernel, com ALPN e certificado de cliente. Sem lado servidor e sem retomada de sessão |
| CFNetwork | [cfhttp.c](../../../userland/libsystem/cfhttp.c), [cfhost.c](../../../userland/libsystem/cfhost.c), [cfpac.c](../../../userland/libsystem/cfpac.c), `mnet_*.c` | Sobre o motor `mnet`, testado no host. PAC pelo JavaScriptCore |
| `NSURLSession` / `URLSession` | [nsurlsession.c](../../../userland/libsystem/nsurlsession.c), [urlsession_io.c](../../../userland/libsystem/urlsession_io.c) | HTTP/1.1, HTTP/2, WebSocket, cookies, cache e proxy. Motor testado no host; as classes não têm execução registrada |
| Network.framework | [nwnet.c](../../../userland/libsystem/nwnet.c) | 177 funções `nw_*` e 27 `sec_protocol_*`. Não tem `nw_browser` nem `nw_framer`. O módulo Swift `Network` é stub |
| SystemConfiguration | [sysconfig.c](../../../userland/libsystem/sysconfig.c), [scnetwork.c](../../../userland/libsystem/scnetwork.c) | `SCDynamicStore` sobre o `configd`. A reachability responde sempre "alcançável" |
| libcurl | [libcurl.c](../../../userland/libsystem/libcurl.c), [tools/build-libcurl.sh](../../../tools/build-libcurl.sh) | A curl 8.23.0 com mbed TLS do disco tem precedência; sem ela, vale a do libSystem sobre o `mnet` |
| Security / Keychain | [security.c](../../../userland/libsystem/security.c), [seckey.c](../../../userland/libsystem/seckey.c), [seccert.c](../../../userland/libsystem/seccert.c), [sectrust.c](../../../userland/libsystem/sectrust.c) | Keychain, SecKey, certificados, SecTrust e PKCS#12 reais (231/231 e 59/59 contra o OpenSSL). O Keychain é cifrado, mas a chave fica ao lado do arquivo, sem senha |
| CommonCrypto | `commoncrypto*.c` | Simétrico 512/512 contra o OpenSSL. `CCRSA*`/`CCEC*`/HKDF (de `657e3b07`) sem teste |
| CryptoKit | [userland/frameworks/CryptoKit](../../../userland/frameworks/CryptoKit), [cryptokit.c](../../../userland/libsystem/cryptokit.c) | API Swift sobre o cripto do kernel, com HPKE. 38/38 no host. Sem Secure Enclave |
| TCC | [tcc.c](../../../userland/libsystem/tcc.c), `kernel/ui/tcc_prompt*.c` | Arquivo de decisões e diálogo para 26 serviços. É consentimento, não barreira: o kernel não confere |
| Assinatura de código e sandbox | `security.c`, [darwin.c](../../../userland/libsystem/darwin.c) | Tudo é `errSecCSUnsigned`. `sandbox_*` e `sandbox-exec` respondem sucesso e não confinam |
| Gatekeeper / FairPlay | `kernel/compat/gatekeeper.c`, `launchsvc.c` | Avisa sobre app baixado (xattr de quarentena), sem checar assinatura. Bundle com `Contents/SC_Info` é recusado |
| ServiceManagement | [smjob.c](../../../userland/libsystem/smjob.c), [smlogin.c](../../../userland/libsystem/smlogin.c), [userland/frameworks/ServiceManagement](../../../userland/frameworks/ServiceManagement) | `SMJobSubmit`, `SMAppService` e login items sobre o launchd do mOS. `SMJobBless` falha |
| XPC | [xpc.c](../../../userland/libsystem/xpc.c) | Objetos e conexões Mach reais com o launchd do mOS e `NSXPCConnection`. Não fala com daemons da Apple |
| AuthenticationServices / LocalAuthentication | [webauth.c](../../../userland/libsystem/webauth.c), [fw_intents_auth.c](../../../userland/libsystem/fw_intents_auth.c), [la_fw.c](../../../userland/libsystem/la_fw.c) | `ASWebAuthenticationSession` real pelo navegador externo. Passkeys, Sign in with Apple e biometria respondem "indisponível" |

### Mídia, GPU e computação

| Framework | Código | Estado |
|---|---|---|
| CoreAudio | [coreaudio.c](../../../userland/libsystem/coreaudio.c) | HAL com 1 saída, AudioUnits, AUGraph e mixer sobre `DEV_AUDIO_*`. O `AudioTest` 42/42 na VM é antigo e não foi reexecutado |
| AudioToolbox | `coreaudio.c`, [audioread.c](../../../userland/libsystem/audioread.c), [audiofilestream.c](../../../userland/libsystem/audiofilestream.c), [auv3.c](../../../userland/libsystem/auv3.c) | AudioQueue só LPCM; AudioConverter decodifica AAC, MP3, Opus e ALAC; AudioFile grava só WAV. [userland/frameworks/AudioToolbox](../../../userland/frameworks/AudioToolbox) não é usado pelo carregador |
| AVFoundation / AVKit | [avfaudio.c](../../../userland/libsystem/avfaudio.c), [avplayervideo.c](../../../userland/libsystem/avplayervideo.c), [avwriter.c](../../../userland/libsystem/avwriter.c), [avcapture.c](../../../userland/libsystem/avcapture.c), [avkit.c](../../../userland/libsystem/avkit.c) | Áudio, vídeo H.264 de MP4/MOV local, writer, export e captura atrás do TCC. Só testado no host; nenhum app tocou mídia na VM |
| CoreMedia | [cmtime.c](../../../userland/libsystem/cmtime.c) | `CMTime`, filas, sample e block buffers. Não decodifica |
| VideoToolbox | [h264sw.c](../../../userland/libsystem/h264sw.c) e a seção VideoToolbox de [vscode_media.c](../../../userland/libsystem/vscode_media.c) | H.264 em software pelo OpenH264 (44/44 no host, 16 nov.). HEVC devolve -12906/-12908 |
| CoreMIDI | [coremidi.c](../../../userland/libsystem/coremidi.c) | Só endpoints virtuais do próprio processo. `MIDIGetNumberOfDevices` = 0 |
| OpenAL | [openal.c](../../../userland/libsystem/openal.c) | OpenAL 1.1 próprio, só saída. 11/11 no host |
| Metal | [metal.c](../../../userland/libsystem/metal.c), [metalexec.c](../../../userland/libsystem/metalexec.c), [mtlshader.c](../../../userland/libsystem/mtlshader.c), `mtlair*.c` | Roda na CPU: render, compute, blit, MSAA, MSL do fonte e `.metallib` com 17 opcodes AIR. Nenhum app de terceiros registrado |
| OpenGL / CGL / GLU | `gl_*.c`, [appkit_nsopengl.c](../../../userland/libsystem/appkit_nsopengl.c), [glu_mos.c](../../../userland/libsystem/glu_mos.c) | 2.1 compat e 4.1 core por software; 203/203 no host (13 dez.). A CGL recusa o Chromium de propósito |
| Accelerate | `accelerate_*.c`, [bnns_matmul.c](../../../userland/libsystem/bnns_matmul.c) | vDSP, vImage, vForce, BLAS, LAPACK e vBigNum em C escalar, só o que o corpus pediu. BNNS só `BroadcastMatMul` |
| CoreML | [coreml.c](../../../userland/libsystem/coreml.c) | `MLModel` sem carga de modelo nem inferência |
| Vision | [vision.c](../../../userland/libsystem/vision.c) | Só algoritmos sem modelo (QR, códigos de barra, retângulos, contornos). Rosto, texto e classificação voltam vazios |
| Quartz Event Services (`CGEvent`) | [cgevent.c](../../../userland/libsystem/cgevent.c), [cgpid.c](../../../userland/libsystem/cgpid.c), [cgtap.c](../../../userland/libsystem/cgtap.c) | `CGEventPost` e `CGEventPostToPid` atrás do TCC. Os taps só veem eventos sintéticos. 19/19 no host |
| ScreenCaptureKit / CGWindowList | [screencapturekit.c](../../../userland/libsystem/screencapturekit.c), [sck_core.c](../../../userland/libsystem/sck_core.c), [cgdisplaystream.c](../../../userland/libsystem/cgdisplaystream.c) | Captura, `SCStream` contínuo e lista de até 48 janelas. Só testado no host |
| Acessibilidade (AX) | [appkit_ax.c](../../../userland/libsystem/appkit_ax.c), [axremote.c](../../../userland/libsystem/axremote.c), [axserver.c](../../../userland/libsystem/axserver.c), [axobserver.c](../../../userland/libsystem/axobserver.c) | AX local e entre processos por IPC, atrás do TCC; 15/15 no host. Sem teste com app real |

### Web, Electron e Swift

| Framework | Código | Estado |
|---|---|---|
| WebKit | [userland/frameworks/WebKit](../../../userland/frameworks/WebKit) + motor do kernel em `kernel/web` (`SYS_WEB`) | API ampla sobre o motor do Horizonte, sem vídeo nem WebGL. 55/55 no QEMU (8 nov.); os casos acrescentados no PR #24 nunca rodaram na VM |
| JavaScriptCore | [userland/frameworks/JavaScriptCore](../../../userland/frameworks/JavaScriptCore) | O mesmo motor JS, dentro do processo do app, com API C e ObjC. 34/34 no host; 14/14 na VM pelo tradutor arm64 (16 nov.) |
| SafariServices | [userland/frameworks/SafariServices](../../../userland/frameworks/SafariServices) | Responde como um Mac sem Safari. Sem teste |
| Runtime para Electron/Chromium | [electron_compat.c](../../../userland/libsystem/electron_compat.c), [chrome.c](../../../userland/libsystem/chrome.c), `vscode_*.c`, [iosurface.c](../../../userland/libsystem/iosurface.c) | Não há Electron próprio: o mOS dá IPC Mach, IOSurface/CA, Keychain e o Seatbelt aceito sem restringir. Estado por app em [estado-dos-apps.md](estado-dos-apps.md) |
| SwiftUI | [userland/sdk/swift-objc/SwiftUI](../../../userland/sdk/swift-objc/SwiftUI), [userland/sdk/openswiftui](../../../userland/sdk/openswiftui) | OpenSwiftUI fixado, com `NSHostingView` subclasse real de `NSView`. 17/18 no host (16 nov.) |
| UIKit / Mac Catalyst | [userland/frameworks/UIKit](../../../userland/frameworks/UIKit) | Cena, eventos, controles, Auto Layout e modais. Host: catalyst 55/55 (10 nov.), uikit 28/28 (15 nov.) |
| Combine | OpenCombine 0.14.0 ([tools/build-swift-combine.sh](../../../tools/build-swift-combine.sh)), `combine_*.c` de reserva | Ponte com o Foundation 17/17 no host (16 nov.) |
| TipKit | [userland/frameworks/TipKit](../../../userland/frameworks/TipKit) | Estado das dicas num JSON em disco. 14/14 no host (18 nov.) |
| FoundationModels, Translation | [FoundationModels](../../../userland/frameworks/FoundationModels), [Translation](../../../userland/frameworks/Translation) | Respondem "indisponível"/"não suportado", como um Mac sem o recurso. 11/11 cada, no host |
| ExtensionFoundation / ExtensionKit | [ExtensionFoundation](../../../userland/frameworks/ExtensionFoundation), [ExtensionKit](../../../userland/frameworks/ExtensionKit) | O EF acha os `.appex` no disco (11/11 no host). O EK só compila |
| DeveloperToolsSupport, Accessibility (Swift) | [DeveloperToolsSupport](../../../userland/frameworks/DeveloperToolsSupport), [Accessibility](../../../userland/frameworks/Accessibility) | Só verificação de tipos |

### APIs legadas e outros

| Framework | Código | Estado |
|---|---|---|
| Carbon (eventos, HIShape, Process Manager) | [carbon_events.c](../../../userland/libsystem/carbon_events.c), [carbon_shape.c](../../../userland/libsystem/carbon_shape.c), [carbon_core.c](../../../userland/libsystem/carbon_core.c) | Event Manager e HIShape reais (31/31 no host, 13 dez.). Não há janelas, menus nem controles Carbon, nem QuickDraw |
| File Manager | [filemgr.c](../../../userland/libsystem/filemgr.c) | `FSRef` por inode sobre o VFS, com forks, aliases e `FSFindFolder`. Não há `FSSpec` |
| Resource, Component Manager e Multiprocessing Services | [resmgr.c](../../../userland/libsystem/resmgr.c), [component.c](../../../userland/libsystem/component.c), [mpservices.c](../../../userland/libsystem/mpservices.c) | Reais (`carbon-legacy: ok` no host, 13 dez., com ajustes de compilação) |
| CoreServices antigo (UCCollator, TEC, Gestalt, Script Manager) | [cs_legacy.c](../../../userland/libsystem/cs_legacy.c) | Sobre a ICU; o Script Manager só conhece o romano. 24/24 no Linux |
| Apple Events / AppleScript / OSA | [appleevents.c](../../../userland/libsystem/appleevents.c), [applescript.c](../../../userland/libsystem/applescript.c) | Eventos entre processos com o portão do TCC (`astest` 142/142, 13 dez.). Não lê `.scpt` binário |
| CSSM | [cssm.c](../../../userland/libsystem/cssm.c) | CSP e CL reais, sem TP nem DL. 26/26 registrado no commit `fe0cec71` |
| DirectoryService, InputMethodKit, liblaunch | [dirservice.c](../../../userland/libsystem/dirservice.c), [imk.c](../../../userland/libsystem/imk.c), [launchdata.c](../../../userland/libsystem/launchdata.c) | Funções reais. O carregador não aceita os bundles DirectoryService e InputMethodKit (divergência 9) |
| StoreKit 1 e 2 | [storekit_fw.c](../../../userland/libsystem/storekit_fw.c), [userland/frameworks/StoreKit](../../../userland/frameworks/StoreKit) | Toda compra termina em falha; `cx_storekit_verify_receipt` devolve -1. Não fala com a Apple |
| CloudKit / iCloud | [userland/frameworks/CloudKit](../../../userland/frameworks/CloudKit), [icloud.c](../../../userland/libsystem/icloud.c) | Objetos locais; a conta responde `NoAccount` |
| Contacts / AddressBook | [contacts_fw.c](../../../userland/libsystem/contacts_fw.c), [addressbook_fw.c](../../../userland/libsystem/addressbook_fw.c) | Agenda local com TCC (23/23 no host) |
| Core Data | [userland/frameworks/CoreData](../../../userland/frameworks/CoreData) | Grava SQLite de verdade, mas não lê `.momd` |
| MapKit | [mapkit.c](../../../userland/libsystem/mapkit.c) | Geometria real; não desenha mapa e a busca dá erro |
| CoreBluetooth | [corebluetooth.c](../../../userland/libsystem/corebluetooth.c) | GATT sobre o BLE do kernel, sem teste |
| Virtualization | [userland/frameworks/Virtualization](../../../userland/frameworks/Virtualization) | `isSupported` = NÃO |
| PassKit | [fw_intents_auth.c](../../../userland/libsystem/fw_intents_auth.c) | `canMakePayments` = NÃO; `PKPass` lê o `pass.json` |
| Photos / PhotosUI | [userland/frameworks/Photos](../../../userland/frameworks/Photos), [userland/frameworks/PhotosUI](../../../userland/frameworks/PhotosUI) | Indexa `~/Imagens` com TCC; o PhotosUI é só Catalyst |

Os demais (Spotlight, IOKit, DiskArbitration, CoreWLAN, GameController, Speech, NaturalLanguage, FinderSync,
SecurityInterface, Collaboration, LinkPresentation, os_log, libcompression, libarchive, readline, curses, CUPS e os
arquivos com nome de app) estão em [outros-frameworks.md](outros-frameworks.md).

## A medida geral: cobertura da API do SDK

Desde 13 dez. ([CLAUDE.md](../../../CLAUDE.md), commit `0dd748d2`) o alvo é a API do macOS inteira, não uma lista de
apps. Os apps servem de teste. A métrica é o [tools/sdk-cobertura.py](../../../tools/sdk-cobertura.py), que compara os
exports do mOS com os `.tbd` do MacOSX.sdk, e o placar fica em [compat-cobertura.md](../../compat-cobertura.md). O
plano está em [compat-geral.md](../../compat-geral.md).

O placar gerado em 13 dez. (no Mac, `main` `ac9eda02`, SDK do macOS 27.2, alvo `x86_64-macos`):

| Medida | Presentes | Total | % |
|---|---:|---:|---:|
| Toda a API x86_64 do SDK | 19625 | 671995 | 2,9% |
| Só C e ObjC | 19353 | 245001 | 7,9% |
| Só Swift | 272 | 426994 | 0,1% |
| Só o que os 94 binários do corpus importam | 4433 | 6802 | 65,2% |

O próprio placar lista os limites: aquele build não tinha o `libswiftCore` real nem os frameworks de
`userland/frameworks` no disco, então Swift, SwiftUI e CoreImage saem mais baixos do que num build completo. O corpus
de peso eram só 3 pacotes Electron. "Presente" quer dizer que o nome existe, não que a função está certa. Classes ObjC
contam a classe, não os métodos.

## Testes da área

Quase todo teste desta área é de host: um programa C em `tools/` ou em `userland/tests-*` que compila o fonte do
framework com `-DMOS_HOST_TEST`. A maioria **não** está no `tools/build.sh` e roda à mão, com o comando no topo do
arquivo. O catálogo está em [../desenvolvimento/catalogo-de-testes-de-host.md](../desenvolvimento/catalogo-de-testes-de-host.md).
Os testes que rodam na VM (`userland/tests-webkit`, `tests-net`, `tests-tls`, `tests-udp`, `tests-audio`...) são
montados por scripts do Windows (`tools/build-webkittest.ps1`, `build-nettest.ps1`, `build-audiotest.ps1` e
vizinhos), e o `corpusteste` entra pelo `build.ps1 -Tests`. Não há equivalente deles no `tools/build.sh`. Parte dos testes de host só monta no Linux x86_64, por
causa da ICU do sistema ou de assembly x86. Cada página diz qual.

## Divergências encontradas

Doc × código e doc × doc. Em todos os casos as páginas seguem o código, ou o registro mais recente. A lista completa
está no fim de cada página. Estas são as que mudam o que um leitor do README da raiz ou dos docs antigos entenderia:

1. **Código da Apple no repositório.** O [CLAUDE.md](../../../CLAUDE.md) diz "sem código da Apple". Os fontes do
   decodificador ALAC em [userland/third_party/alac](../../../userland/third_party/alac) são o ALAC aberto da Apple:
   os cabeçalhos dizem Apache-2.0 e o `APPLE_LICENSE.txt` do diretório é a APSL 2.0. Os mantenedores precisam
   decidir se mantêm e como documentam ([midia.md](midia.md)).
2. **Computer use** (README da raiz, seção de 10 nov.): diz que o AX de outro processo é stub (-25204), que não há
   `SCStream` contínuo, que a janela âncora não filtra e que `CGEventPostToPid` ignora o pid. O código de hoje tem AX
   entre processos (`axremote.c`, `axserver.c`), `SCStream` e `CGDisplayStream` contínuos, filtro por janela e pid
   respeitado. Também não diz que `CGEventPost` exige o TCC. O kernel não confere o TCC em nenhuma das 8 operações de
   computer use, e o `cmio.c` abre a câmera sem passar pelo TCC ([computer-use.md](computer-use.md)).
3. **AAC e Opus** (README da raiz): "reconhecidos e não viram PCM" e "fdk-aac e libopus não foram incluídos". Os dois
   decodificam desde `a70f280f` (15 nov.), com o FDK AAC 2.0.3 e a libopus em `userland/third_party`. O FDK não dá
   licença de patente ([midia.md](midia.md)).
4. **Postico** (README da raiz): 139 ausentes e "não houve VM". Há medição com 0 ausentes (10 nov.) e o registro de
   que ele abre no QEMU/TCG do Mac (22 nov., `657e3b07`) ([estado-dos-apps.md](estado-dos-apps.md)).
5. **VS Code**: [auto-hospedagem.md](../../auto-hospedagem.md) registra o editor com terminal no QEMU/WHPX (8 nov.).
   O `657e3b07` registra SIGTRAP no QEMU/TCG do Mac com o pacote arm64 (22 nov.). São ambientes e pacotes
   diferentes, e nenhum doc liga os dois. A página registra os dois ([estado-dos-apps.md](estado-dos-apps.md)).
6. **Setapp e ChatGPT** (README da raiz e [compat-apps.md](../../compat-apps.md)): "não há total de `machocheck`" e
   "o zip não foi instalado". [compat-setapp.md](../../compat-setapp.md) mede 802 distintos (10 nov.), e o `657e3b07`
   executou os dois (22 nov.).
7. **TLS e Keychain** (README da raiz, "Limitações conhecidas"): o SecureTransport "sem ALPN e sem certificado de
   cliente" e o Keychain "sem criptografia". O código tem ALPN e certificado de cliente. O Keychain é cifrado, mas a
   chave aleatória fica ao lado (`mos-keychain.key`, modo 0600, sem senha), então quem lê o disco ainda lê a senha
   ([rede-e-seguranca.md](rede-e-seguranca.md)).
8. **Versão de macOS anunciada**: `sysctl`, `NSProcessInfo` e `CFCopySystemVersionDictionary` dão 14.0 (build
   23A344), mas `uname().release` dá 24.0.0 (o Darwin do macOS 15) e `kern.osrelease` dá 23.0.0. O comentário de
   `foundation.c` ainda fala em "compatível com macOS 15". O `minos` do binário não é conferido
   ([retrocompatibilidade.md](retrocompatibilidade.md)).
9. **Frameworks que o carregador recusa**: `DirectoryService.framework`, `InputMethodKit.framework` e
   `OSAKit.framework` não estão nas listas de `kernel/compat/macho.c`, embora as funções existam no libSystem. Pela
   leitura do código, um app que os liga é recusado fora do modo experimental. Não foi conferido na VM
   ([retrocompatibilidade.md](retrocompatibilidade.md)).
10. **CGContext da janela**: nenhum doc antigo registra que `CGContextDrawImage`, as funções de CTM, os gradientes e
    os glifos CG não desenham no contexto que um `drawRect:` recebe (eles exigem `CGBitmapContext`)
    ([appkit-e-janelas.md](appkit-e-janelas.md)).
11. **Contagens envelhecidas**: tabela do AppKit 70/70 nos docs, 89/89 hoje; status item 38/38 no README, 48/48 hoje;
    OpenGL 132 verificações nos docs, 203/203 hoje; `astest` 118/118 nos docs, 142/142 hoje; stubs do Foundation 155
    ([foundation-plano.md](../../foundation-plano.md)), 146 ([foundation-stubs.md](../../foundation-stubs.md), bate com
    o código) e 124 ([stubs.md](../../stubs.md)).
12. **Recursos dados como ausentes que existem**: `compression_decode_buffer` "devolve 0" em [stubs.md](../../stubs.md),
    mas decodifica zlib, LZ4, LZFSE, LZMA e Brotli. Iframes, SVG e WebP "faltam" em
    [falta-compat.md](../../falta-compat.md), mas existem. ICB, argument encoders e binary archives "devolvem nil" em
    [metal.md](../../metal.md), mas existem, sem teste. O `SwiftUI.framework` "não entra no build de Linux" em
    [frente-swiftui-uikit.md](../../frente-swiftui-uikit.md), mas entra desde 16 nov. 3D, réplicas, partículas e
    `CARenderer` estão como ausentes em [opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md), mas existem.
13. **ABI da GPU**: o código define `MOS_GPU_ABI 3u`, e [gpu-abi.md](../../gpu-abi.md) diz 2. O código da GPU AMD
    (montador, driver de usuário, compilador Metal→GCN) tem testes de host, mas o `metal.c` não o chama
    ([metal-e-opengl.md](metal-e-opengl.md)).
14. **Medição em massa de 21 nov.**: o `harness.py` do corpus só passa `--disco-todo` quando existe `<disco>/Frameworks`,
    mas o build põe os frameworks em `System/Library/Frameworks`. É a causa provável de WebKit, ICU e expat aparecerem
    como ausentes em [compat-gaps.md](../../compat-gaps.md) e em [docs/lacunas/](../../lacunas/). A rodada de 22 nov.
    já trata isso como artefato ([corpus-e-lacunas.md](corpus-e-lacunas.md)).
15. **Hash que não existe**: [compat-gaps.md](../../compat-gaps.md) e [lacunas-por-dono.md](../../lacunas-por-dono.md)
    citam o libSystem de `4c39ade2`, que saiu do git com a reescrita do histórico de 13 dez. A página usa `3f6c15e1`,
    citado pelo `4da247a6`.
16. **`--out` não isola o build**: o `tools/build.sh`, mesmo com `--out DIR`, grava `build/libSystem.mos` e reescreve
    `kernel/compat/libsystem_blob.S`. Dois builds ao mesmo tempo se atrapalham
    ([como-testar-um-app.md](como-testar-um-app.md)).
17. **Código com nome de app**: a regra nova do [CLAUDE.md](../../../CLAUDE.md) proíbe arquivos com nome de app, mas
    `userland/libsystem` ainda tem `vscode_*.c`, `postico_cf.c`, `slack_frameworks.c`, `wa_*.c`, `openbot_*.c` e
    `agentes_*.c`. O plano de [compat-geral.md](../../compat-geral.md) prevê movê-los. Vale para código novo.
18. **Código morto e testes quebrados**: [userland/frameworks/AudioToolbox](../../../userland/frameworks/AudioToolbox)
    não é usado (o carregador manda o AudioToolbox para o libSystem); `tools/midia_audio_test.sh` não liga desde
    `c4905291`; `userland/tests-appkit/cuadriver_host.c` dá 7/11 por usar a numeração antiga dos modos de blend.
19. **Window server** ([../interface/window-server.md](../interface/window-server.md)): "fila de 256 por janela". No
    código a fila de eventos é por processo e descarta o evento novo quando enche.

Ainda não existem dois arquivos que outra área anunciou e para os quais estas páginas já apontam:
`../compatibilidade/como-adicionar-um-simbolo.md` e `../compatibilidade/versoes-e-retrocompatibilidade.md`.
