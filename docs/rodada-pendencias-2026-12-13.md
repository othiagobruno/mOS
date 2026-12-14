# Rodada de pendências dos docs — 13 dez. 2026

Vinte agentes trabalharam ao mesmo tempo, cada um numa frente (um worktree e um branch `claude/pend-<frente>`, todos a
partir do `c4ef4e08`). Cada frente pegou as pendências do próprio doc em `docs/` e de `docs/lacunas/<dono>.md`. Depois
tudo foi integrado no `claude/pend-integracao` e levado para a `main`. O detalhe de cada frente fica no doc dela, que
o agente da frente atualizou: o que entrou, onde foi verificado, o que é stub e o que não foi executado. Este arquivo
é o índice da rodada e o registro da integração.

## As frentes

| Frente | Commits | Docs atualizados | Resumo |
|---|---:|---|---|
| beatriz | 5 | [appkit-plano](appkit-plano.md), [lacunas/beatriz](lacunas/beatriz.md) | escopos AppKit (fonte, cursor, sublinhado), Accessibility, `AXChartDescriptor` e família (`ax_chart.c`) |
| camila | 7 | [apps-sistema](apps-sistema.md), [interface-i19-i23](interface-i19-i23.md), [lacunas/camila](lacunas/camila.md) | `-[NSDockTile display]`, `UNNotificationSettings`, k19 pelo `dk_icon` |
| eduardo | 6 | [foundation-plano](foundation-plano.md), [foundation-stubs](foundation-stubs.md), [foundation-swift-187](foundation-swift-187.md) | overlay Swift do Foundation: `Duration.UnitsFormatStyle`/`TimeFormatStyle`, `AttributedString(markdown:)` |
| fabio | 5 | [webkit](webkit.md), [webkit-apis-alvo](webkit-apis-alvo.md), [web-electron-plano](web-electron-plano.md) | overlay `libswiftWebKit`, SafariServices (`SFSafariWindow`/`Tab`/`Page`...) |
| felipe-thais | 7 | [gpu-amd](gpu-amd.md), [rede-hardware](rede-hardware.md), [lacunas/felipe](lacunas/felipe.md), [lacunas/thais](lacunas/thais.md) | CoreWLAN, DisplayServices, CoreBrightness, ParavirtualizedGraphics, varredura Wi-Fi de 5 GHz (36–165, DFS passivo) |
| fernanda | 6 | [swift-runtime-frente](swift-runtime-frente.md), [swift-objc-runtime](swift-objc-runtime.md) | Swift `System`, `os`, `Compression`, `XPC` (sessões), `simd` |
| igor | 7 | [igor-frente](igor-frente.md), [libsys-pendencias](libsys-pendencias.md), [checklist-compat](checklist-compat.md), [stubs](stubs.md) | `_objc_msgForward_stret`, tabela de serviços, utmpx do boot e da sessão |
| isabela | 6 | [midia-plano](midia-plano.md) | AudioQueue offline, `CMSetAttachments`, VideoToolbox, 107 símbolos Swift de mídia |
| larissa | 10 | [plataforma-amd](plataforma-amd.md), [lacunas/larissa](lacunas/larissa.md) | RTC com teste de host (CMOS emulado), chaves do IOUSBHost |
| leonardo | 4 | [runtime-c-cxx](runtime-c-cxx.md) | `strtod`/`strtof`/`strtold`/`wcstod` e `%f/%e/%g/%a` exatos, `getopt`/`getopt_long` como no macOS |
| mariana | 9 | [graficos-texto-imagens](graficos-texto-imagens.md) | CoreGraphics (caixas PDF, ColorSync, tags PDF), overlay Swift, SPI |
| natalia | 7 | [servicos-seguranca-plano](servicos-seguranca-plano.md), [lacunas/natalia](lacunas/natalia.md) | AppIntents (protocolos centrais), API async do CloudKit |
| nucleo | 3 | [nucleo-plano](nucleo-plano.md), [kernel-auditoria](kernel-auditoria.md), [mm-shared](mm-shared.md), [smp](smp.md) | swap de segundo nível em arquivo cifrado, `mach_absolute_time`/`clock_gettime` em ns |
| otavio | 7 | [opengl](opengl.md), [metal](metal.md), [opengl-metal-ca-plano](opengl-metal-ca-plano.md), [lacunas/otavio](lacunas/otavio.md) | OpenCL (`clCompileProgram`, `clLinkProgram`...), Metal (listas e ranges dos encoders), ponte `CATransform3D`↔`NSValue` |
| patricia | 5 | [rede-apps](rede-apps.md), [ipv6](ipv6.md) | overlay Swift do Network, `nw_framer`, CFURLRequest/Response/Cache/CookieStorage |
| portes | 5 | [porte-brew](porte-brew.md), [pkg-instalador](pkg-instalador.md), [instalacao-runtime](instalacao-runtime.md) | launchd com até 192 jobs, `Localizable.strings` no JavaScript da Distribution do `.pkg` |
| renata | 6 | [darwin-bsd-mach](darwin-bsd-mach.md), [af-unix](af-unix.md), [sinais](sinais.md), [lacunas/renata](lacunas/renata.md) | `getpeereid` pela xucred do kernel, SPI do dyld, `notify`, sandbox |
| ricardo | 12 | [frente-swiftui-uikit](frente-swiftui-uikit.md) | SwiftUI: dois lotes de API (ausentes 889 → 673, medido pela frente) |
| tradutor | 6 | [tradutor-arm64](tradutor-arm64.md), [tradutor-arm64-pendencias](tradutor-arm64-pendencias.md), [jit-pendencias](jit-pendencias.md), [runtime-arm64-plano](runtime-arm64-plano.md) | oráculo `a64hw_host` que compara o interpretador com o Apple Silicon, `a64page_test` |
| vinicius | 6 | [arquivos-volumes-plano](arquivos-volumes-plano.md), [catálogo de testes de host](manual/desenvolvimento/catalogo-de-testes-de-host.md) | libarchive, libcompression, DiskArbitration, NetFS (recusa com `ENOTSUP`), FSEvents |

## A integração

Os 20 branches entraram no `claude/pend-integracao`. Na mesma época, a `main` recebeu trabalho em paralelo, que
implementou parte das mesmas APIs em outros arquivos: as tabelas geradas do SDK (`*_consts_sdk.c`, `*_chaves_sdk.c`,
`classes_sdk_tab.inc`, `imageio_chaves.c`, `accelerate_blasref.c`...). O libSystem é um ELF só, então cada símbolo
repetido derruba o link. A regra usada foi esta: fica **uma** definição de cada símbolo, a mais completa ou a mais fiel
ao SDK. Um arquivo que repetia o outro inteiro saiu do git, e o teste de host passou a ligar o arquivo que ficou.

- Saíram por inteiro: `imageio_keys.c`, `imagekit.c`, `modelio.c`, `accelerate_blas_ref.c`, `accelerate_la.c` (ficou
  o `accelerate_linearalgebra.c`) e `cg_pub.inc`. Os da `main` cobriam o mesmo conteúdo.
- Constantes repetidas saíram de um dos lados em ColorSync, PDFKit, CoreVideo, CoreWLAN, DiskArbitration, CoreML,
  IOSurface, AVFAudio, QuartzCore (`ca_spi_consts`), IOUSBHost, VideoToolbox, CoreMedia, MediaPlayer e
  ParavirtualizedGraphics.
- `AXChart*` ficou só no `ax_chart.c`, com o comportamento do macOS, e saiu do `classes_sdk_tab.inc`.
- `NSVersionOf*Library` ficou só no `macho_swap.c`. O `dyld_spi_host` testa por ele (44 ok).
- Swift: `String.StandardComparator`/`String.Comparator` ficaram só no `Sorting.swift`. `ReferenceConvertible` e
  `IndexSet.integerLessThan`/`integerGreaterThan` ficaram só no overlay Foundation, e saíram do `MOSFoundationExtras`
  do SwiftUI.
- `la_matrix_to_*_buffer` na precisão errada devolve -1003 e não escreve nada. Isso foi medido no Accelerate de um
  macOS 27 real. O `accelerate_la_test` dá 14/14 no host macOS.

Os símbolos repetidos foram conferidos assim: os ~760 `.c` do libSystem compilados um a um num diretório limpo, e
`llvm-nm -g --defined-only` em todos. Depois do último merge com a `main`, o resultado foi **nenhum símbolo global
definido duas vezes**. A verificação pelo cache do zig não serve para isso, porque ele guarda objetos velhos.

## O que foi medido e o que não foi

- **Build completo** (`tools/build-mac.sh`, macOS, Apple Silicon): passou com os 20 branches integrados, antes dos
  merges com a `main`. Os testes de host passaram, e o `verificar-imagem-apps` e o `verificar-imagem-arm64` deram 0
  problemas. O `claude/pend-integracao` entrou na `main` no `12fad1ef`. No build da `main` depois dos merges
  (`--out build/frentes/pend`, 13 dez., 23h) o libSystem ligou e os testes de host passaram, inclusive o libarchive
  (420/420; a falha anterior era o `--out` relativo, corrigido no `f4f26b2b`/`e0f45f98`). Também passaram o
  `Dispatch+Combine`, o SwiftUI x86_64 e o kernel (`BOOTX64.EFI`), e o `verificar-imagem-apps` deu ok. O build só não
  fechou no SwiftUI arm64: a frente SwiftUI estava fazendo commits durante o build, e o `build/swift` é compartilhado.
  O `verificar-imagem-arm64` contou 7 problemas, todos de frameworks que dependem do SwiftUI e ficaram sem a fatia
  arm64.
- **QEMU/TCG** (`tools/qemu-mac.sh --sem-janela`, 6 núcleos, 4 GiB). No build integrado antes dos merges: 7 minutos de
  boot, desktop pronto em 1453 ms, DHCP de pé, um processo Mach-O rodou, sem pânico. Na imagem da `main` depois dos
  merges (`build/frentes/pend/mOS.img`, 13 dez., 23h40), 5 minutos: boot concluído em 524 ms, desktop pronto em
  1589 ms, 6 de 6 núcleos, DHCP com 10.0.2.15, o `statusbar-demo` (Mach-O, pid 3) subiu e carregou o `libicucore`
  com 0 símbolos ausentes, sem pânico no serial.
- **Não executado**: os testes na VM (`.autoteste`), os testes de unidade do kernel (`-DMOS_UNIT_TESTS`) e qualquer
  app de terceiros. Nenhuma frente afirma que um app abre. Os placares de símbolos ausentes de cada frente são
  medições estáticas (`machocheck`/`llvm-nm`), feitas pela frente no próprio branch.
- O placar geral ([compat-cobertura](compat-cobertura.md), `tools/sdk-cobertura.py`) foi regerado pela frente de
  cobertura às 23h40 de 13 dez. (build de `a4c7731a`, já com esta rodada). O [lacunas-por-dono](lacunas-por-dono.md),
  gerado pelo `harness.py donos`, **não foi regerado**: os números dele são da medição de 17 nov.
