# O que ainda falta para rodar todos os apps de macOS nativamente

Revisto em 14 dez. 2026, 00h35 (main em `bc339cbe`, 187 commits depois do placar de `45c39557`). Desde 13 dez., o
alvo é a API do macOS inteira, não uma lista de apps ([compat-geral.md](compat-geral.md)). A medida é o placar por
framework de [compat-cobertura.md](compat-cobertura.md), que é da frente de cobertura. As seções numeradas mais abaixo
são o registro de cada frente da ordem antiga (SwiftUI → WebKit → UDP + AVFoundation → `.metallib` → arm64).

## Estado em 14 dez. 2026

**Build.** As 1.113 duplicatas do merge `c4691fc7` saíram (`ca29dc14`, `edc1b4ef`), e o `tools/libsystem-dupcheck.sh`
(`e7dd2f60`) agora acusa um `.c` novo que repete um símbolo. No `a4c7731a` (frente de cobertura, 13 dez. 23h40) o
build passou pelos testes de host, pelo `libSystem.mos` x86_64 e arm64, pelo kernel e pelo `verificar-imagem-apps`. A
parte Swift desse build não fechou (`cannot load underlying module for CoreTransferable`). Num build da frente compat, a
cadeia Swift inteira fechou no host, e o SwiftUI x86_64 ligou. O SwiftUI arm64 ainda não ligou num build da main.

**Placar** do `a4c7731a`, 13 dez. 23h40 (presença de nome exportado, não execução). O Swift do AppKit aparece com 0%
porque os overlays não compilaram nesse build (era 36% no `98f4c5bf`). O SwiftUI deste placar ainda é de antes das
fatias de ABI.

| Medida | Presentes / total |
|---|---:|
| API x86_64 do SDK inteira | 150.305 / 671.995 (22,4%) |
| ... C e ObjC | 74.675 / 245.001 (30,5%) |
| ... Swift | 75.630 / 426.994 (17,7%) |
| O que os 94 binários do corpus importam | 6.802 / 6.802 (100%) |

O SwiftUI tem números mais novos, medidos pela frente SwiftUI nos dylibs do build dela
([frente-swiftui-uikit.md](frente-swiftui-uikit.md)): SwiftUI 30,1% e SwiftUICore 53,0%. Dos 4.394 nomes SwiftUI que os
apps do corpus pedem, faltavam 379 no `74b2ccb8` (eram 611, e antes 1.256). As fatias 2, 3 e 8 da compat geral
(`5280029d`, `f082c176`, `a65cda22`, `bc339cbe`) entraram depois dessa conta, e ninguém recontou.

**O que entrou desde 13 dez., 23h** (e onde foi medido):

- **VM.** Imagem da main depois dos merges no QEMU/TCG (`1a2184c2`): boot em 524 ms, desktop em 1589 ms, 6 de 6
  núcleos, DHCP de pé, um Mach-O (`statusbar-demo`) carregou o `libicucore` com 0 símbolos ausentes, e não houve
  pânico. Os apps de terceiros e o autoteste não rodaram nessa imagem.
- **SwiftUI**: arrastar e soltar de verdade (`f2205833`), `FileDocument` e `fileExporter` (`ea25885c`), tabelas
  ordenáveis (`a6060621`), fase de rolagem, `containerBackground` e `presentationSizing` (`74b2ccb8`), e as fatias de
  ABI 2, 3 e 8 (`MeshGradient`, `EditActions`, `Edge.Corner`, `PasteButton`...). Tudo isso só compilou.
- **Swift `os`**: o OSLog com o layout do SDK, o `Logger` e o `OSMetric` (`f84971c0`). O `libswiftDispatch` tem
  749/749 nomes no host. Nada disso rodou na VM.
- **Foundation**: `NSPredicate`/`NSExpression`, KVC de coleção (`2e2aa383`, teste de host `fdn_pred_hosttest.sh`) e
  `NSSortDescriptor` completo (`7c17a725`).
- **Segurança e serviços**: assinatura de código lida de verdade (`6f6ce222`, `seccodetest.sh` 108/108 contra o
  `codesign`), StoreKit 2 em Swift (teste de host), `CKSyncEngine`, AppIntents e `SecTask`.
- **XPC**: listener, session, activity e shmem/fd no fio, 55/55 no macOS pelo `xpc_host.c`.
- **Mídia e gráficos**: layout de canal no AudioToolbox e no AVFAudio, constantes do CoreMedia e do VideoToolbox, o
  `CTFontShapeGlyphs` com GSUB e kerning, filtros do MPS, derivadas no Metal e o `CAOpenGLLayer`. Tudo no host.
- **libarchive**: zstd, compress, lzip, uu e o leitor 7-zip. **arm64**: o `a64host-testes.sh` deu 62/62 no Rosetta 2
  de um M5 Max, e o fuzz não divergiu ([tradutor-arm64.md](tradutor-arm64.md)).
- **Frente R**: o kerberos de `vscode_media` saiu (`e7e8f68a`). Agora são 33 arquivos com nome de app
  (13.749 linhas) e 16 linhas no `macho.c`.

| Frente | Estado | Verificação |
|---|---|---|
| Runtime Swift real (Core, Concurrency, Darwin, Dispatch, simd, Runtime, os) | ✅ no build | Core 98%, Dispatch 749/749 no host; `swiftrtteste` na VM (QEMU/TCG) |
| Foundation Swift | 🟡 69% (C/ObjC 77%) | `FDN-OK 34/34` na VM; NSPredicate e o resto da rodada de 14 dez. só no host |
| SwiftUI (OpenSwiftUI) | 🟡 SwiftUI 30%, SwiftUICore 53% | `swiftuiteste` e o Postico na VM em 13 dez.; o resto só compilou |
| AppKit | 🟡 74% do C/ObjC, 289/701 classes, Swift a remedir | apps reais na VM com defeitos de desenho |
| WebKit / UDP | ✅ | 55/55 e 34/34 no QEMU, resultados antigos; o motor web ganhou flexbox, grid, `var()` e `position` |
| Áudio / vídeo | 🟡 | LPCM, MP3, ALAC, AAC e Opus no host; H.264 em software; HEVC é stub; o AVPlayer não produz quadro |
| `.metallib` (AIR) | 🟡 | 17 opcodes no host; nenhum `.metallib` de app conferido |
| arm64 → x86_64 | 🟡 | 62/62 no Rosetta 2; nenhum app SwiftUI arm64 rodou na VM, e o SwiftUI arm64 não ligou na main |

## O que falta, em ordem

0. **Fechar o build Swift da main e rodar na VM.**
   - Um build da main em que o SwiftUI x86_64 e arm64 e os overlays liguem juntos.
   - Rodar nele o autoteste e os apps de teste. Quase tudo o que entrou desde 13 dez. só compilou ou rodou no host.
   - Regerar o placar com esse build. Esse passo é da frente de cobertura.
1. **SwiftUI.** Faltam ~15 mil nomes do SwiftUI e ~21,7 mil do SwiftUICore (metadados de tipo, getters, inits e
   conformidades), e os 379 que o corpus pede menos o que as fatias já cobriram.
   - Dos que o corpus pede, ainda faltam: `SceneStorage` (é `@frozen`), `WindowGroup(for:)`, `Shader`/`ShaderLibrary`
     e `Tab`/`DefaultTabLabel`. `UIViewRepresentable` e `Color(uiColor:)` são do iOS.
   - Comportamento: o `onScrollPhaseChange` nunca é chamado, porque a ScrollView não informa fases. Faltam ainda o
     estilo de `List` do macOS e a janela fixa em 640×480. O double free com muitas views tem correção no fonte
     (`fd242b2d`), não reexecutada.
2. **Frameworks só Swift quase sem nada**:
   - AppIntents (4,6%), WidgetKit (0,1%), Charts (0%), SwiftData (0%), MusicKit, TabularData, CreateML, WeatherKit e
     FinanceKit.
   - O CoreTransferable está em 96%. O StoreKit Swift (3,2% no placar) ganhou o StoreKit 2 depois do placar.
3. **Overlays Swift dos frameworks em C**:
   - Network 17%, CoreMedia 1,8%, CoreGraphics 15%, CloudKit 6,9%, HealthKit e AVFAudio 0%.
   - ImageIO, CoreVideo e VideoToolbox também estão em 0% do lado Swift.
   - O AppKit Swift precisa ser remedido num build em que ele compile.
4. **C/ObjC quase vazio**:
   - Vision, MediaToolbox, CoreTelephony e CoreML (10% do C).
   - HealthKit (16% do C), CoreData (51% do C, mas com Swift em 0,1%), CoreMedia (13,7%), Intents e CloudKit (37,6%).
   - Classes: AppKit 289/701, Foundation 244/398, Metal 155/326, HealthKit 109/684, CloudKit 89/419.
5. **Métodos ObjC** (C2): o placar conta classes, não seletores. Uma classe presente com metade dos métodos passa no
   placar e quebra o app.
6. **Corpus amplo como peso** (C1): os 3 pacotes Electron estão em 100% e não dizem mais o que priorizar. Os 300 apps
   do `tools/corpus/manifest.json` precisam entrar no `sdk-cobertura.py`.
7. **Tirar o código por app** (R): 33 arquivos com nome de app no `userland/libsystem` (13.749 linhas) e 16 linhas no
   `kernel/compat/macho.c`.
8. **Mídia e gráficos**: vídeo no AVPlayer, HEVC, `.metallib` real de app, `<video>`/WebGL/iframes no WebKit. A
   assinatura de código ainda não tem a cadeia do CMS, os recursos selados nem a linguagem de requisitos.
9. **Fora do escopo**: FairPlay/DRM, iCloud/CloudKit de servidor, APNs, Sign in with Apple e App Store.

## 1. WebKit — completo

`WKWebView` sobre o motor web do sistema (SYS_WEB, `kernel/web/webview.c`), `userland/frameworks/WebKit/WebKit.m`,
no `build.ps1`. Testes: `tools/build-webkittest.ps1` (55/55). **Falta (fora de escopo imediato):** iframes, vídeo/
áudio no `<video>`/`<audio>`, WebGL/canvas 3D, SVG, WebP/AVIF, PDF/impressão; diálogos JS não bloqueiam a página;
esquemas próprios só servem a navegação principal. Ver [webkit.md](webkit.md).

## 2. UDP — completo

`kernel/net/userudp.c` + `userland/libsystem/sockets_udp.inc`. IPv4/IPv6 dual-stack, laço local, connect, poll/kqueue,
truncamento, SO_RCVTIMEO, DNS real. Teste: `tools/build-udptest.ps1` (34/34). **Falta (fora de escopo):** UDP multicast
de entrada por grupo (join), e o microfone (entrada de áudio) para os apps.

## 3. AVFoundation + CoreAudio — áudio LPCM completo; comprimido e captura parciais

Streams de áudio por processo no mixer (`kernel/dev/sound.c`, DEV_AUDIO_*), `userland/libsystem/coreaudio.c` e
`avfaudio.c`: HAL, AudioUnit, AudioQueue, AudioConverter, AudioFile/ExtAudioFile (WAV/AIFF/CAF), AudioServices,
AVAudioPlayer/Engine/Session, NSSound, AVPlayer (áudio local). Teste antigo: `tools/build-audiotest.ps1` (42/42) + WAV da
saída do QEMU conferido no host. Esse teste de VM **não foi reexecutado** nesta entrega.

**Funciona (host, `tools/audiodec_test.c`):**
- MP3 (minimp3, CC0) e ALAC de 16 bits em CAF e M4A (decodificador de referência da Apple, Apache-2.0). O ALAC bate
  bit a bit com o ffmpeg. O MP3, depois do atraso do lame, teve correlação 1 no seno de teste. Ver
  [midia-licencas.md](midia-licencas.md). O CoreAudio troca o arquivo por esse PCM e o AVPlayer toca o áudio.

**AAC e Opus (host, `tools/midia_audio_test.sh`, 9/9 contra o ffmpeg):** FDK AAC 2.0.3 e libopus 1.5.2 em
  ADTS, M4A/MP4/MOV, CAF (Opus) e Ogg, pelo demuxer próprio `mp4demux.c`. Ver [midia-plano.md](midia-plano.md).

**Microfone:** `DEV_AUDIO_READ` lê `audio_capture_read` (48 kHz estéreo i16). `AudioQueueNewInput` e
`AudioUnitRender` no barramento de entrada só seguem se `cx_tcc_request("kTCCServiceMicrophone")` devolver 1.
Sem o símbolo, ou com negação, a API devolve erro e não captura. 0 quadros da captura viram silêncio marcado, não
um sinal inventado. Não houve teste em VM nem em hardware: o anel de captura não foi exercitado.

**Vídeo:** o AVPlayer não produz quadro. `AVCaptureSession` tem o portão de TCC (câmera/microfone) e lista de
dispositivos vazia; `startRunning` com câmera concedida fica `isRunning` sem quadro. Sem FairPlay.
`AVCaptureScreenInput` só muda o portão para `kTCCServiceScreenCapture`; não fabrica quadro.
A captura contínua (`SCStream`, `CGDisplayStream`) lê `DEV_SCREEN_CAPTURE` depois de `cx_tcc_preflight` e
embrulha o ARGB em IOSurface, CVPixelBuffer e CMSampleBuffer. H.264 no VideoToolbox é software
(decodificador Baseline/Main/High via OpenH264 corrigido, ordem de decodificação ou de exibição, pts por quadro, saída 420v/420f/BGRA com a cor do VUI; codificador H.264 do OpenH264 com bitrate/fps/intervalo de IDR/perfil, ForceKeyFrame e VUI de cor). HEVC continua stub, -12906/-12908. `VTPixelTransferSession` copia o buffer quando formato e tamanho coincidem.

## 4. `.metallib` (AIR) — opcodes emitidos e conferidos no host contra o fonte

Objetivo: executar os `.metallib` pré-compilados (AIR = bitcode LLVM) no Metal por software, já que muitos apps não
trazem o fonte `.metal`. Ver [metallib-air.md](metallib-air.md) e a memória [[metallib-air-parser]].

**Pronto e validado (host, sem VM):**
- parser do contêiner MTLB (`userland/libsystem/mtlair.c`);
- parser do módulo de bitcode LLVM (`mtlair_bc.inc` bitstream + `mtlair_mod.inc` tipos/funções/metadados/corpos);
- base do lowering (`mtlair_lower.inc`): modelo de valores SSA, mapa de tipos LLVM→`mtlint.h`, tabela de intrínsecos
  `air.*`, passo de cobertura;
- ferramenta de host `tools/airdump.c` (`-h` histograma de opcodes, `-i` despeja instruções, `-c` cobertura);
- lê **os 14 `.metallib` reais do WhatsApp** sem erro, com nomes, tipos, metadados e corpos (2–220 instruções).

**Conjunto de opcodes medido** (17 distintos; as `CALL` são os intrínsecos `air.*`): BINOP, CALL, EXTRACTELT,
INSERTELT, GEP, BR, PHI, RET, LOAD, SHUFFLEVEC, CMP2, CAST, EXTRACTVAL, STORE, VSELECT, INSERTVAL, ALLOCA.

**Feito nesta entrega (host, sem VM):** emissão dos 17 opcodes, intrínsecos `air.*`/`llvm.*` conhecidos, binds
explícitos e o fallback de ponteiro para `[[buffer]]`, e `metal.c` chamando `mtlair_lower`. O teste
`tools/airlower_test.c` compara o bitcode do clang com o shader compilado do fonte (0 falhas). Detalhe em
[metallib-air.md](metallib-air.md).

**Ainda não conferido:** um `.metallib` real de app. Função com `double`, `icmp` vetorial sem sinal, atômico,
`fcmp` não ordenado ou pack/unpack é omitida. Textura/sampler e `thread_position_in_grid` dependem de metadado ou
de bind explícito; sem isso o tid fica 0.

## 5. arm64 → x86_64 — em andamento (outra sessão)

Tradutor binário (nível Rosetta 2) para rodar os apps só-arm64, que são cada vez mais. É um projeto grande, dividido
em frentes paralelas por outra(s) sessão(ões) — ver as memórias [[tradutor-arm64]] (processo todo arm64, contrato em
`userland/a64/a64.h`, 7 frentes), [[tradutor-arm64-runtime]] (`a64rt.mos` + libSystem arm64; testes no machotest e no
QEMU), [[libsystem-arm64-triplo-elf]] (triplo `arm64-apple-macos11-elf`, darwinpcs/variádicos) e
[[qemu-windows-fma-bug]] (FMA do mingw erra 1 ulp).

**Falta (em alto nível):** cobrir o conjunto de instruções arm64 inteiro (inclusive NEON/SIMD), o modelo de memória
(ordenação arm64 vs x86), código gerado em tempo de execução (JIT dos apps), e amarrar tudo ao carregador Mach-O e ao
libSystem arm64. Não se conclui numa sessão.

## 6. SwiftUI — OpenSwiftUI rodando na VM (revisto em 13 dez. 2026)

O `SwiftUI.framework` agora é o OpenSwiftUI compilado com interop ObjC (`tools/build-swiftui-objc.py`), com o
AttributeGraph do Compute, sobre o runtime Swift real e o Foundation Swift. O detalhe e os logs estão em
[compat-geral.md](compat-geral.md#foundation-swift-e-swiftui-na-vm-13-dez-2026-qemutcg---smp-4). Medido no QEMU/TCG do
Mac, `--smp 4`:

- `swiftuiteste` (App, `WindowGroup`, `@StateObject`/`@Published`, `@State`, pilhas, `List`, `Button`, `onAppear`):
  `swiftui: APROVADO` no autoteste. Numa sessão do Visitante a janela desenha, e dois cliques no botão levam a
  contagem de 2 a 4.
- Postico 2.3.5 abre com a barra de menus e a janela "Servers". Saem errados o item da lista (cortado ao meio), os
  três botões do pé da coluna (sobrepostos) e um texto truncado. A conexão com um servidor não foi testada.

**Falta:**
- Nomes: no placar de `98f4c5bf`, 4.299 de 21.337 do `SwiftUI.tbd` (20,1%) e 23.338 de 46.072 do `SwiftUICore.tbd`
  (50,7%). É a maior lacuna da pilha Swift. Os dois lotes da frente (`claude/pend-ricardo`) não entram nesse placar. Em apps reais faltam 85 nomes ao Usage for Claude e 82 ao
  Tailscale (que também pede AppIntents e Charts, que o mOS não tem).
- O caso de `@Published` assíncrono com muitas views derrubava o app (double free de
  `_ContiguousArrayStorage<DisplayList.Item>`). A causa achada é o `util::vector` do Compute, que destruía duas vezes
  as entradas do buffer inline. A correção está no `COMPUTE_PATCHES` do `tools/build-swiftui-objc.py` (`fd242b2d`). O
  caso **não foi reexecutado na VM** depois dela.
- Diferenças visíveis: `List` sai como texto empilhado, sem o estilo do macOS, e a janela abre em 640×480 fixos.
- Nada de SwiftUI arm64 rodou na VM.
- O `swiftui_*.c`/`swiftui_imports.c` em C ainda está no libSystem. Sai quando o OpenSwiftUI cobrir o que ele cobre
  (frente S4 do compat-geral).

## Além desta ordem (contexto)

Barreiras que seguem valendo para "todos os apps", fora das seis frentes acima:
- **WebKit só carrega áudio/web, não vídeo**; **sem CoreML/Vision com modelos da Apple**; **AppKit/CoreText/CoreGraphics
  parciais**; **assinatura de código sempre "não assinada"**.
- **iCloud/CloudKit, APNs, Sign in with Apple nativo, App Store** dependem de servidores e atestação da Apple — não
  implementáveis localmente.
