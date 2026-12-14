# O que ainda falta para rodar todos os apps de macOS nativamente

Revisto em 13 dez. 2026, 22h. Desde essa data, o alvo é a API do macOS inteira, não uma lista de apps
([compat-geral.md](compat-geral.md)). A medida é o placar por framework de [compat-cobertura.md](compat-cobertura.md).
As seções numeradas mais abaixo são o registro de cada frente da ordem antiga (SwiftUI → WebKit → UDP + AVFoundation →
`.metallib` → arm64), com o que foi medido em cada uma.

## Estado em 13 dez. 2026

**Build.** O merge do `claude/pend-integracao` (`c4691fc7`, 132 commits das frentes) tinha 1.113 `duplicate symbol` no
link do `libSystem.mos`: a mesma API estava no main e numa frente. O `ca29dc14` e o `edc1b4ef` tiraram as duplicatas.
O placar abaixo já inclui o merge.

**Placar** (presença de nome exportado, não execução). Medido às 23h13 no build de `45c39557`, com o merge das frentes. O
`SwiftUI.framework` desse build é das 21h, de antes dos dois lotes da frente SwiftUI, então o número do SwiftUI está
defasado. Os frameworks de `userland/frameworks` também ficaram de fora.

| Medida | Presentes / total |
|---|---:|
| API x86_64 do SDK inteira | 149.565 / 671.995 (22,3%) |
| ... C e ObjC | 74.796 / 245.001 (30,5%) |
| ... Swift | 74.769 / 426.994 (17,5%) |
| O que os 94 binários do corpus importam | 6.802 / 6.802 (100%) |

| Frente | Estado | Verificação |
|---|---|---|
| Runtime Swift real (Core, Concurrency, Darwin, Dispatch, simd, Runtime) | ✅ no build | 100% dos `.tbd` dessas dylibs; `swiftrtteste` 30 ok na VM (QEMU/TCG) |
| Foundation Swift | 🟡 68% dos nomes Swift | `FDN-OK 34/34` na VM |
| SwiftUI (OpenSwiftUI) | 🟡 SwiftUI 20%, SwiftUICore 51% | `swiftuiteste` APROVADO e Postico 2.3.5 abre na VM; o resto só compilou |
| AppKit | 🟡 74% do C/ObjC, 289/701 classes, 36% do Swift | apps reais na VM com defeitos de desenho |
| WebKit / UDP | ✅ | 55/55 e 34/34 no QEMU, resultados antigos ([seção 1](#1-webkit--completo), [2](#2-udp--completo)) |
| Áudio / vídeo | 🟡 | LPCM, MP3, ALAC, AAC e Opus no host; H.264 em software; HEVC é stub; o AVPlayer não produz quadro |
| `.metallib` (AIR) | 🟡 | 17 opcodes no host; nenhum `.metallib` de app conferido |
| arm64 → x86_64 | 🟡 | ver [tradutor-arm64-pendencias.md](tradutor-arm64-pendencias.md); nenhum app SwiftUI arm64 rodou na VM |

## O que falta, em ordem

0. **Rodar o merge na VM**: o autoteste e os apps de teste. Quase tudo das frentes de 13 dez. foi só compilado ou
   testado no host. Medir também o placar com o `SwiftUI.framework` novo e os frameworks de `userland/frameworks`.
1. **SwiftUI**, a maior lacuna em nomes: faltam 22,7 mil do SwiftUICore e 17 mil do SwiftUI. Dos nomes SwiftUI que
   os apps do corpus de 17 nov. pedem, faltam 611 (eram 1.256), contados só no compilado
   ([frente-swiftui-uikit.md](frente-swiftui-uikit.md)). O `238af039` acrescentou `.task(id:)` (com o `_Concurrency`
   real), `ShareLink`, `refreshable` e `symbolEffect`, sobre o CoreTransferable em Swift do `176753d0`. Nada disso
   rodou na VM. Ainda faltam, entre os maiores: `Text(LocalizedStringResource)`, `draggable`/`dropDestination`,
   keyframes, `FileDocument` e `TabViewStyle`.
   - Vários modificadores são stubs que só guardam o valor: `swipeActions`, `MenuBarExtra`, `ColorPicker`,
     `onDrop`/`onDrag` e `fileImporter`.
   - Defeitos vistos na VM: `List` sem o estilo do macOS e janela fixa em 640×480. O double free com muitas views tem
     correção no fonte (`fd242b2d`), não reexecutada na VM.
2. **Frameworks só Swift quase sem nada no mOS**: AppIntents (4,6%, os tipos centrais), WidgetKit (0,1%), Charts (0%),
   CoreTransferable (0,8%), MusicKit, SwiftData, TabularData, CreateML, WeatherKit e FinanceKit. O Charts e o AppIntents
   aparecem nos apps SwiftUI medidos (Usage for Claude, Tailscale).
3. **Overlays Swift dos frameworks em C**: Network 17%, AppKit 36%, CoreMedia 1,8%, CoreGraphics 10,9%, CloudKit 6,9%. ImageIO,
   CoreVideo e VideoToolbox estão em 0% do lado Swift.
4. **C/ObjC quase vazio**:
   - Vision (2,5%; o C/ObjC está em 39,6%), MediaToolbox, CoreTelephony e CoreML (1,7%).
   - HealthKit (5,5%), CoreData (9,8%), CoreMedia (13,9% do C), Intents (13,4%) e CloudKit (14,9%).
   - Classes: AppKit 289/701, Foundation 244/398, Metal 155/326, QuartzCore 39/122.
   - LAPACK está em 75%.
5. **Métodos ObjC** (C2): o placar conta classes, não seletores. Uma classe presente com metade dos métodos passa no
   placar e quebra o app.
6. **Corpus amplo como peso** (C1): os 3 pacotes Electron já estão em 100% e não dizem mais o que priorizar. Os 300
   apps do `tools/corpus/manifest.json` precisam entrar no `sdk-cobertura.py`.
7. **Tirar o código por app** (R): continuam 34 arquivos com nome de app no `userland/libsystem` (14.474 linhas) e 21
   linhas no `kernel/compat/macho.c`.
8. **Mídia e gráficos**: vídeo no AVPlayer, HEVC e `.metallib` real de app. Também WebKit com `<video>`, WebGL e iframes
   ([seções 1, 3 e 4](#1-webkit--completo)).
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
