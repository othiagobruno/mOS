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

## Rodada 2 (14 dez. 2026): 8 frentes na `main`, sem worktree

Pelas regras de [coordenacao-sessoes.md](coordenacao-sessoes.md), os agentes trabalharam no checkout principal e cada
um commitou só os próprios arquivos. O detalhe de cada frente está no doc dela:

| Frente | Doc | Entrou | Teste (host macOS 27.2, arm64) |
|---|---|---|---|
| Foundation | [foundation-plano](foundation-plano.md) | NSPredicate/NSExpression completos (`fdn_pred_core.c`), operadores de coleção do KVC, NSSortDescriptor | `fdn_pred_hosttest.sh`: 437/437 iguais à Foundation do macOS |
| mídia | [midia-plano](midia-plano.md) | 12 constantes de VT/MP que a limpeza de duplicatas tinha apagado, layouts de canal do AudioToolbox (`audio_layout.c`), AVAudioChannelLayout | `audio_layout_test`: 2.996.643 respostas iguais ao AudioToolbox; `avaudio_layout_test` 66/66 |
| gráficos | [graficos-texto-imagens](graficos-texto-imagens.md) | orientação e propriedades do CGImage, `CGPathIntersectsRect`, shaping com GSUB/kerning (`ct_shape.c`) | `ct_shape_host` 23 ok; `cg_pathbool_host` 37 ok |
| serviços | [servicos-seguranca-plano](servicos-seguranca-plano.md) | StoreKit 2, AppIntents, CKSyncEngine, assinatura de código lida de verdade | `storekit2test` 91 ok; `seccodetest` 108/108 contra o `codesign` |
| GL/Metal | [metal](metal.md), [opengl-metal-ca-plano](opengl-metal-ca-plano.md) | filtros do MPS, derivadas no fragmento, CAOpenGLLayer | `mps_filters_host` 32, `metal_deriv_host` 15, `metal_msaa_host` 18/18 |
| BSD/XPC | [darwin-bsd-mach](darwin-bsd-mach.md) | `xpc_shmem` real, shmem e fd no fio, `xpc_connection_cancel`, `xpc_activity` | `xpc_host` 55/55 sobre o Mach do XNU |
| tradutor | [tradutor-arm64](tradutor-arm64.md) | testes do tradutor no Rosetta 2, dois bugs corrigidos | 62/62; fuzz sem divergência |
| arquivos | [arquivos-volumes-plano](arquivos-volumes-plano.md) | libarchive com zstd, `.Z`, lzip, uu e leitor de 7-zip; testes do FSEvents no build | `libarchive_mos_test` 677/677; `fseventstest` 42 ok |

Também entraram os ganchos da onda 5 da cobertura nos arquivos destas áreas (`0e83611c`): o gstate de fonte e a
ParentTree/IDTree do CGPDFContext, e os transforms próprios do SecTransform. Eles foram só compilados, porque nenhum
teste os exercita.

O que foi medido na `main` (`6d5ccf43`, `build/frentes/pend`):
- **Símbolos repetidos:** os 786 `.c` do libSystem compilados um a um e `llvm-nm` em todos. Nenhum símbolo global
  repetido.
- **Build completo:** `tools/build-mac.sh` terminou com `exit=0`. Passaram os testes de host, o libSystem, o
  Dispatch+Combine, o SwiftUI e o kernel. O `verificar-imagem-apps` deu ok, e o `verificar-imagem-arm64` deu 106
  bibliotecas e 0 problemas.
- **QEMU/TCG** (5 min): boot em 523 ms, desktop pronto em 1774 ms, DHCP de pé, o `statusbar-demo` (Mach-O) subiu,
  sem pânico.
- **Não rodou:** o glue ObjC novo do Foundation e da mídia (só compilado), nenhum app de terceiros e os testes dentro
  da VM.
- **Commits de outras sessões:** alguns commits amplos de outras sessões e do Cursor (`27f96a22`, `a4eb739c`,
  `fa59a4f6`) levaram versões intermediárias de arquivos desta rodada. O estado final entrou por cima, sem reescrever
  o histórico.
- **Mudança de comportamento:** o `SecCodeCheckValidity` agora confere a assinatura de verdade. Requisitos com
  `anchor apple` ou Developer ID reprovam, como está no doc de serviços.

## Rodada 3 (14 dez. 2026): mais 8 frentes na `main`

| Frente | Doc | Entrou | Teste (host macOS 27.2) |
|---|---|---|---|
| Foundation Swift | [foundation-plano](foundation-plano.md) | `#Predicate` com a conversão para NSPredicate/NSExpression, KVO do Swift (`observe`, will/didChange, `changes(for:)`) | `fdn_predconv_hosttest`: 33/33 iguais à Apple; cliente de teste com 85/85 imports do Foundation definidos (antes faltavam 27) |
| runtime C | [runtime-c-cxx](runtime-c-cxx.md) | `wprintf`/`swprintf` e E/S larga (`libc_wprintf.c`, `libc_wstdio.c`), `setlocale` de verdade (`libc_locale.c`) | `wprintf_hosttest` 200078/200078 e `wstdio_hosttest` 400047/400047 contra a libc do macOS |
| libSystem | [libsys-pendencias](libsys-pendencias.md) | API nativa do libedit (`libedit_mos.c`: `history`, `el_*`) | saída igual à do `-ledit` do sistema, também com ASan/UBSan |
| núcleo | [nucleo-plano](nucleo-plano.md) | `kmalloc` recusa pedidos acima de 1 TiB; `kcalloc` detecta o estouro de `n*sz` | `kheap_host` 30/30 (com o `memory.c` antigo, SIGSEGV) |
| plataforma | [plataforma-amd](plataforma-amd.md) | USB MSC com vários LUNs e poll de mídia removível, CMOS com lixo no RTC | `usb_host` 61 ok; `rtc_host` 100 ok |
| Wi-Fi | [rede-hardware](rede-hardware.md) | WPA3-SAE (H2E, anti-clogging), PSK-SHA256, descritor v0 com AES-CMAC | `ieee80211_host` 123/123, com os vetores do 802.11 M.6.4 e da RFC 4493 |
| portes | [pkg-instalador](pkg-instalador.md) | regex, `new`, protótipos e `instanceof` no JavaScript da Distribution (`minire.c`, `minijs.c`) | `minijs_test` 190 ok (esperado tirado do JavaScriptCore); `installer_test` 49 ok |
| segurança 2 | [servicos-seguranca-plano](servicos-seguranca-plano.md) | requisitos de assinatura avaliados com a cadeia do próprio binário (`anchor apple`, Developer ID, `certificate leaf[...]`) e a linguagem completa | `secreqtest` 193/193, com os mesmos bytes do `csreq -b` |

O que foi medido na `main` (`19a48cc0`, `build/frentes/pend`):
- **Símbolos repetidos:** os 790 `.c` do libSystem compilados um a um e `llvm-nm` em todos. Nenhum símbolo repetido.
- **Arquivos de outras frentes:** nenhum commit da rodada mexeu em `kernel/dev/uvc.c`, `serial.c` ou `input.c`.
- **Build completo:** a primeira tentativa caiu no overlay Foundation (`cannot find type 'NSDateInterval'`). A causa
  foi o `2f6b6e6f`, que entrou no meio do build. Com a `main` já atualizada, o overlay compilou sozinho, e o build
  completo seguinte terminou com `exit=0`. O `verificar-imagem-apps` deu ok, e o `verificar-imagem-arm64` deu 106
  bibliotecas e 0 problemas.
- **VM pelo harness** (`tools/mosctl.py`, QEMU/TCG, snapshot): `smoke` com 51 apps do sistema, 48 abriram janela.
  Pré-Visualização, Instalar mOS e Captura de Tela não abriram janela no prazo. Depois, abri os três um a um
  na VM do harness, e nenhum é falha do app; o `smoke` é que espera uma janela própria. A Pré-Visualização sem
  documento abre o Arquivos na pasta Imagens, que está vazia na imagem de teste (`kernel/apps/preview.c:391`). O
  Instalar mOS fora da mídia Live só mostra uma notificação (`kernel/ui/setup.c:1320`). A Captura de Tela mostra a
  barra de captura e sai, sem janela (`kernel/apps/utilitarios.c:8`). O serial
  não teve linha de appguard, pânico nem SIGSEGV.
- **Não rodou:** o KVO Swift, o libedit, o locale e os requisitos de assinatura dentro da VM ou num app de terceiros;
  o overlay arm64 com o `#Predicate`.
- **Commits de outras sessões:** de novo, a maior parte do código entrou por commits amplos do Cursor (`926efd6e`,
  `2ba7e777`, `db20356c`, `e0d487f3`), com mensagens de outras áreas. O estado final está certo na `main`.

## Rodada 4 (14 dez. 2026): mais 8 frentes na `main`

| Frente | Doc | Entrou | Teste (host macOS 27.2) |
|---|---|---|---|
| KVO em C | [foundation-plano](foundation-plano.md) | will/didChange com índices e com mutação de conjunto, chaves dependentes, `automaticallyNotifiesObserversForKey:`; saíram 13 vazios do `sys_zerados.c` | `kvo_hosttest` 62/62 iguais à Foundation do macOS |
| tradutor | [tradutor-arm64](tradutor-arm64.md) | suíte C com o arm64 nativo como oráculo; CLZ sem `lzcnt` quando o host não tem; `rbit`, ponto fixo, `frinta` e `fma` de S nativos no JIT | `a64host-testes` 67/67, também com `A64JIT_CPU=nehalem`; `a64csuite` 7/7 |
| FS | [fs-plano](fs-plano.md) | drivers conferidos com o macOS como oráculo; nomes do HFS+ gravado pelo mOS | `fs_macos_oracle_test` 33 ok; 496/496 entradas iguais |
| Bluetooth | [rede-hardware](rede-hardware.md) | vários canais ATT crus no CoreBluetooth | `ble_host` 55 ok |
| áudio do kernel | [midia-plano](midia-plano.md) | consulta dos jacks e volume por porta no HDA | `hda_host` 102 verificações |
| Core Data | [foundation-plano](foundation-plano.md) | mudanças pendentes até o save | `coredata_dylib_hosttest` 44/44 (ObjC) e 20/20 (Swift) |
| mídia 2 | [midia-plano](midia-plano.md) | AVAudioMix e parâmetros de verdade, AVAssetReader | `avaudiomix_test` 191026/191026 |
| gráficos 2 | [graficos-texto-imagens](graficos-texto-imagens.md) | junção do árabe, substituição múltipla e marcas (GPOS mark/mkmk) | `ct_shape_host` 74 ok |

**Bug do JIT no VS Code arm64.** O caso veio da compat geral: `brk #0` no CHECK do PartitionAlloc. A causa era um
`a64rt.mos` antigo na imagem, de antes do `30106988`, que emitia `lzcnt` sem checar o CPUID; no Nehalem do TCG, ele
roda como `bsr`. Os commits `3ffd4176` e `9b93845f` trouxeram o teste `jit_bucket_prelude` e a rodada Nehalem no
`a64host-testes`. A compat confirmou no QEMU/TCG: com a ESP `7d963cba`, o VS Code passa do PartitionAlloc pelo JIT.

O que foi medido na `main` (`build/frentes/pend`):
- **Símbolos repetidos:** 807 objetos do libSystem, nenhum símbolo repetido. O `cf_onda6_xml.c` e o
  `hitoolbox_onda6_views.c`, da cobertura e em edição, não compilaram no momento.
- **Linha de diagnóstico:** a linha "DIAG agentes" do `oslog.c`, de dono desconhecido, foi desfeita.
- **Build completo:** terminou com `exit=1`. Os testes de host passaram, com os desta rodada, e o libSystem e o
  `verificar-imagem-apps` também. O `verificar-imagem-arm64` deu 109 bibliotecas e 3 problemas: AppIntents,
  FoundationModels e Network sem fatia arm64. As causas:
  - AppIntents: `AppIntentsOnda6Sistema.swift:223`, `Progress?`, pelo `init()` IUO do NSObject no SDK do mOS;
  - FoundationModels: `FoundationModelsOnda7Prompt.swift` redeclara o `PromptRepresentable`;
  - Network: o compilador caiu com saída 139.
  Nenhum dos três é desta rodada; eles foram passados à cobertura e à coordenação. A VM não foi testada com este
  build.

## Rodada 5 (14 dez. 2026): mais 8 frentes, sobre as pendências das rodadas 1 a 4

| Frente | Doc | Entrou | Teste (host macOS 27.2) |
|---|---|---|---|
| KVO 2 | [foundation-plano](foundation-plano.md) | caminhos `a.b.c` de vários níveis, dependências de vários níveis, setter com struct, pilha por thread; proxies `mutableArrayValueForKey:`/`mutableSetValueForKey:`/`mutableOrderedSetValueForKey:` (`kvo_colecao.c`, novo) | `kvo_hosttest` 290/290 em arm64 e em x86_64 pelo Rosetta |
| Foundation Swift 2 | [foundation-plano](foundation-plano.md) | `#Predicate` no `.ps1`; overlay arm64 com `MOS_PREDICATE`; `NSKeyValueObservingCustomization` ligado ao kvo.c | `fdn_kvocustom_hosttest` 12/12; arm64 com os mesmos símbolos do x86_64 |
| runtime C | [runtime-c-cxx](runtime-c-cxx.md) | `LC_NUMERIC` no printf/scanf/strtod (separador decimal e flag `'`) | `numlocale_hosttest` 937155/937155 nos 83 locales UTF-8 |
| arquivos 2 | [arquivos-volumes-plano](arquivos-volumes-plano.md) | xar (leitura e escrita), ISO 9660 com Rock Ridge e Joliet | `libarchive_mos_test` 724/724 |
| segurança 3 | [servicos-seguranca-plano](servicos-seguranca-plano.md) | recursos selados de `_CodeSignature/CodeResources` (files2, regras) | só no host |
| tradutor 2 | [tradutor-arm64](tradutor-arm64.md) | SHA1 e SHA256 nativos no JIT | `a64host-testes` no Rosetta |
| portes 2 | [porte-brew](porte-brew.md) | `/usr/bin/codesign` Mach-O com assinatura ad hoc, `-d`, `-v` | `codesign_test` 444 ok, assinatura byte a byte igual à da Apple em 120 binários |
| núcleo 2 | [nucleo-plano](nucleo-plano.md) | `timer_ticks` lê o relógio calibrado (HPET/TSC), em vez de contar interrupções | QEMU/TCG pelo harness: antes, 0,62 do tempo real |

Fora das frentes, e corrigido nesta rodada:
- **AHCI:** trava entre núcleos e espera sem `sti`+`hlt` (`65667a8d`), o mesmo caso do `27a8be59` no nvme.
- **Diagnóstico:** saiu o diagnóstico temporário do dfs e do page cache (`87301377`).
- **Testes de host que falhavam só dentro do build:** o do Core Data reaproveitava a loja SQLite da rodada anterior
  (`c9a2cf89`); o do libarchive chamava `stat -f` com o stat do GNU na frente do PATH (`357b8921`).

O que foi medido (build numa cópia congelada do HEAD `357b8921`, feita com `git archive`):
- **Build completo:** `exit=0`. O `verificar-imagem-apps` deu ok, e o `verificar-imagem-arm64` deu 123 bibliotecas e
  **0 problemas**. O runtime Swift x86_64 é o real, com `libswiftCore` de 16204 exports e `libswiftCoreGraphics` de
  391.
- **VM pelo harness** (QEMU/TCG, `--smp 2`, boot a frio): o primeiro `smoke` deu `erro-abrir` em 48 apps. Logo
  depois, os mesmos apps abriram um a um, e um segundo `smoke` completo na mesma VM deu 49 ok, 1 ok-sem-janela
  (Captura de Tela) e 1 sem-janela, o Instalar mOS, que fora da mídia Live só mostra uma notificação. A causa dos 48
  erros da primeira passada não foi achada: não se repetiu, e o serial não teve appguard nem pânico.
- **Não rodou:** o KVO, os proxies, o `codesign` e o locale numérico dentro da VM ou num app de terceiros.
- **Diagnóstico de outra sessão:** ficou no checkout, sem commit, em `kernel/mm/lazy.c` e `kernel/proc/process.c`.
  Ele foi passado à coordenação.
