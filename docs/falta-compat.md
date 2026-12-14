# O que ainda falta para rodar todos os apps de macOS nativamente

Atualizado em 14 dez. 2026. O alvo é a [API do macOS inteira](compat-geral.md). As seções numeradas preservam
o histórico de cada frente. Os resultados abaixo separam cobertura de símbolos e execução.

## Estado em 14 dez. 2026

**Imagem incremental x86_64.** Sobre a ESP de `build/frentes/compat`, foram recompilados o kernel, o libSystem e o
SwiftUI na árvore de trabalho de `cf6a3aff`. No QEMU/TCG, SwiftUI passou em 65/65 e rolagem em 55/55. A fatia arm64
do SwiftUI compilou e ligou, sem execução nesta rodada.

**Build.** O build completo da main fecha. Na cópia congelada de `357b8921` (rodada 5 das pendências): `exit=0`,
`verificar-imagem-apps` ok, `verificar-imagem-arm64` com 123 bibliotecas e 0 problemas, e o runtime Swift x86_64 real
(`libswiftCore` com 16.204 exports). No build da frente compat de 14 dez., 11h10–11h44 (depois do `67305640`, que deu a
fatia arm64 ao `_StoreKit_SwiftUI`): `verificar-imagem-arm64` com 157 bibliotecas e 0 problemas, em 34 min 12 s, com o
runtime Swift do cache. O mOS agora informa o macOS 27.2 (Darwin 27.2.0, build 26B118: `d25278aa`). Ficou para trás o
"build Swift da main não fecha" da revisão anterior.

**[Placar atualizado](compat-cobertura.md)** para macOS 27.2. A cobertura mede nomes exportados.

| Medida | Presentes | Total | Cobertura |
|---|---:|---:|---:|
| SDK x86_64 | 252.452 | 671.995 | 37,6% |
| C e Objective-C | 91.829 | 245.001 | 37,5% |
| Swift | 160.623 | 426.994 | 37,6% |
| Imports do SDK nos 94 binários de Claude, OpenBot e VS Code | 6.802 | 6.802 | 100% |

Restam 419.543 nomes do SDK, entre eles 266.371 de Swift. Os 154 nomes classificados como corpos vazios
já entram na conta dos ausentes. O levantamento de apps instalados abaixo usa outro conjunto de binários.

**Ausentes reais nos apps deste Mac** (`f7ef1417`, `machocheck --disco-todo` em 84 bundles, contra o SDK 27.2): 64.828
imports ausentes somados. 56.180 são de frameworks privados, fora do SDK. 8.648 são públicos, em 6.237 símbolos
distintos, e 671 deles (590 símbolos) são novos no 27. 17 bundles não têm ausente, entre eles Applite, Postico,
ChatGPT e Cursor. A lista está em [ausentes-27-por-app.tsv](ausentes-27-por-app.tsv).

**O que rodou na VM desde a revisão anterior** (QEMU/TCG do Mac, pelo harness `tools/mosctl.py`):

- **Apps do sistema:** com o build 27.2, `smoke` de 50 ok e 1 ok sem janela, de 51, sem appguard, pânico nem SIGSEGV
  (`d25278aa`).
- **SwiftUI** passou em 120 testes nas duas suítes x86_64. A [API pública](frente-swiftui-uikit.md#estado)
  chegou a 95,1%. Em rodadas anteriores, `swiftui-compat` passou em 18/18 e Desenho e Abas responderam a cliques
  (`d25278aa`, `cf6ac2be`).

- **Foundation Swift:** o FoundationInternationalization sobre o `libicucore` (`b25da48c`, atrás de `MOS_FI=1`), 23/23
  na VM em arm64 pelo tradutor (`10f821cb`) e 44/44 depois (`e0147e15`).
- **Applite x86_64** (`--smp 1`, 2 GiB): a janela abre em 15 s, "Installed" responde em 6–9 s e "Updates" abre. Depois
  de "Updates", a seleção da barra lateral não muda mais, e o App Migration cai em `Text+View.swift:943`
  ("Unimplemented for this platform yet") ([coordenacao-quadro.md](coordenacao-quadro.md)). O Applite arm64 sobe pelo
  tradutor e não abre janela em 600 s.
- **Apps Electron** (2 núcleos, 4 GiB, sem login): Claude, Cursor, OpenBot e Grok Bot abrem e mostram a primeira tela
  (capturas no [README](../README.md), `7753acc3`). O WhatsApp sobe sem cair e não abre janela. O ChatGPT não foi
  reexecutado.
- **VS Code arm64:** a janela do `Code` aparece em 299 s com o cache do JIT de 256 MiB (eram 2.218 s com 8 MiB:
  `ec5f5edf`, uma rodada), mas abre branca. Os helpers de rede saem por `no connection`, porque a thread principal fica
  ocupada (39% em tradução, 13% esperando a `J.lock`) ([tradutor-arm64.md](tradutor-arm64.md)).
- **Núcleo:** uma falha do kernel dentro de uma syscall encerra só o processo (`6744bfa1`). O `timer_ticks` lê o
  relógio calibrado (`8f4bf1ac`). O NVMe e o AHCI têm trava entre núcleos (`27a8be59`, `65667a8d`).

**O que entrou e só foi testado no host ou compilado** (cada frente detalha na própria doc):

- **Ondas 6 a 14 da cobertura:** Carbon/HIToolbox, ncurses, Tcl, Tk, Ruby, GLUT, APR, net-snmp, libedit em C;
  overlays Swift de Charts, SwiftData, TabularData, CreateML, AppIntents, WidgetKit, MusicKit, WeatherKit, FinanceKit,
  RealityKit, CoreML, CoreMedia, CoreVideo, Vision, Network, CloudKit, StoreKit, CoreMIDI, CoreLocation, Intents e
  outros. O placar inclui os módulos presentes na imagem. Falta testar o comportamento de cada overlay na VM.
- **Foundation em C:** KVO completo (caminhos de vários níveis, proxies de coleção, 290/290 no host), `#Predicate` com
  conversão para `NSPredicate` (33/33 contra o macOS), `NSTask` sobre o `posix_spawn`.
- **Runtime C:** locale de verdade, `LC_NUMERIC` no printf/scanf/strtod (937.155/937.155 nos 83 locales), printf largo.
- **Segurança:** a cadeia CMS da assinatura, os recursos selados e a linguagem de requisitos (`secreqtest` 193/193).
  `/usr/bin/codesign` Mach-O igual byte a byte ao da Apple em 120 binários.
- **Tradutor:** SHA1/SHA256, FMA e half nativos no JIT sem FMA3/F16C no host; `a64host-testes` 75/75 no Rosetta 2.
- **Motor web:** Shadow DOM, CSSOM, `getComputedStyle` com cascata, seletores do Selectors 4, documentos XML, popover,
  custom elements, Intl e Proxy no JS. Placar do WPT no host de 315 para 1.940 de 3.107 reftests.
- **Mídia e texto:** shaping do árabe e marcas no CTLine, `AVAudioMix`, HDA e AC'97 com testes de host. O leitor AIR
  traduz um módulo de bitcode por função do `.metallib` (`02292d43`).

| Frente | Estado | Verificação |
|---|---|---|
| Runtime Swift real (Core, Concurrency, Darwin, Dispatch, simd, Runtime, os) | ✅ no build | `libswiftCore` 16.204 exports no build de `357b8921`; `swiftrtteste` na VM |
| Foundation Swift | 🟡 80,6% dos símbolos Swift de Foundation | `FDN-OK 34/34` e FI 44/44 (arm64) na VM; `#Predicate` e KVO só no host |
| SwiftUI (OpenSwiftUI) | 🟡 95,1% da API pública conjunta | SwiftUI 65/65 e rolagem 55/55 na VM x86_64 |
| AppKit | 🟡 73,8% do C/ObjC, 289/701 classes | Applite e Postico na VM com defeitos de desenho e de seleção |
| WebKit / motor web | ✅ | 55/55 e 34/34 no QEMU (antigos); WPT 1.940/3.107 no host |
| Áudio / vídeo | 🟡 | LPCM, MP3, ALAC, AAC e Opus no host; H.264 em software; HEVC é stub; o AVPlayer não produz quadro |
| `.metallib` (AIR) | 🟡 | módulo por função traduzido no host; nenhum `.metallib` de app conferido na VM |
| arm64 → x86_64 | 🟡 | 75/75 no Rosetta 2; VS Code arm64 abre janela branca; Applite arm64 sem janela |
| Electron | 🟡 | Claude, Cursor, OpenBot e Grok Bot mostram a primeira tela na VM; GPU process desligado (`--disable-gpu`) |

## O que falta, em ordem

0. **Repetir o autoteste geral num build completo** e comparar com a imagem incremental. Rodar também as duas
   suítes SwiftUI em arm64 e ampliar o corpus do SDK além dos três pacotes Electron.

1. **Comportamento do SwiftUI e do AppKit em apps reais**, não nomes:
   - O Applite trava a seleção da barra lateral depois de "Updates", com a thread principal redesenhando sem parar
     (~330 ms por quadro em `mos_path_fill`/`mos_canvas`).
   - `Text+View.swift:943` "Unimplemented for this platform yet" no OpenSwiftUI.
   - `onScrollPhaseChange` nunca é chamado; falta o estilo de `List` do macOS; na aba Ajustes do teste Abas, o conteúdo
     fica colado na barra.
   - Testar um app Catalyst com `UIViewRepresentable` ou `UIHostingController`.
2. **Tradutor arm64 com apps grandes:**
   - Custo por bloco do codificador e a `J.lock` global (VS Code: 39% da thread principal em tradução).
   - Janela branca do VS Code e helpers de rede saindo por `no connection`.
   - Applite arm64 sem janela em 600 s, sem sinal no serial.
   - Uma VM de 512 MiB com o cache de 256 MiB não foi testada.
3. **Electron:** o conteúdo das janelas depende do GPU process, que hoje sai com `--disable-gpu` (`996c1f05`) porque o
   ANGLE não inicializa Metal nem OpenGL. Falta também o sandbox do helper. WhatsApp sem janela.
4. **Os 8.648 ausentes públicos dos apps deste Mac**, a começar pelos 671 novos no 27 (Weather, Xcode, Freeform e
   Podcasts são os que mais pedem). As APIs do 26 e do 27 que os apps tomam por `#available` não são medidas: o mOS
   não registra o ramo tomado.
5. **Métodos ObjC** (C2): o placar conta classes, não seletores. O libSystem ganhou o diagnóstico de método faltando
   (`f620cba8`, `01a5669c`), mas ninguém mediu com ele ainda.
6. **Corpus amplo como peso** (C1): os 300 apps do `tools/corpus/manifest.json` (ou os 84 bundles do
   `--disco-todo`) precisam entrar no `sdk-cobertura.py`.
7. **Tirar o código por app** (R): não andou. Uma busca por nome de app em `userland/libsystem` acha 27 arquivos
   (`vscode_*`, `openbot_*`, `appkit_postico.c`, `appkit_electron.*`, `chrome.c`, `slack_frameworks.c`,
   `swift_rt_grok.c`...), e o `kernel/compat/macho.c` tem 17 linhas que citam Electron, VS Code, OpenBot e outros.
   O critério da contagem antiga (33 arquivos) não está escrito, então os números não se comparam.
8. **Mídia e gráficos:** vídeo no AVPlayer, HEVC, `.metallib` real de app na VM, `<video>`, WebGL e iframes com
   conteúdo no WebKit.
9. **Aberto sem dono:** o redesenho contínuo das decorações no compositor (`kernel/gfx`). O pânico no `kfree` do
   `link_keep` ao abrir o VS Code arm64 era o `envc` menor que o `envs[]` do carregador e foi corrigido no `6b85453a`
   (medido no QEMU/TCG, 2 de 2: [compat-geral.md](compat-geral.md)). O `munmap` do guest sobre o `jthr` saiu no
   `8ff4f369`.
10. **Fora do escopo**: FairPlay/DRM, iCloud/CloudKit de servidor, APNs, Sign in with Apple e App Store.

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

## 6. SwiftUI — OpenSwiftUI rodando na VM

A [rodada de 14 dez.](frente-swiftui-uikit.md#estado) usou dois núcleos. Os resultados com quatro núcleos abaixo são de 13 dez.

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
- No conjunto público faltam 363 símbolos de SwiftUICore e 710 de SwiftUI. Os arquivos `.tbd` também listam
  APIs internas e dão outra medida, com 27.837/46.072 e 12.519/21.337 presentes, respectivamente.
- Na lista separada de 390 imports de apps, 33 continuam ausentes. Parte depende de UIKit e de outros módulos.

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
