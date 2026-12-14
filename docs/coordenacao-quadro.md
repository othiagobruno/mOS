# Quadro das frentes

As regras estão em [coordenacao-sessoes.md](coordenacao-sessoes.md). Pegue a sua linha antes de começar e atualize quando terminar. Estados possíveis: `ativa`, `pausada`, `pronto (<hash>)`.

## Frentes ativas

| Sessão | Frente | Arquivos / área | Estado |
|---|---|---|---|
| Coordenação de sessões para main | coordenação, merges e este quadro | `docs/coordenacao-*.md`, merges na main | ativa |
| Navegador Safari completo e funcional | navegador: o Horizonte (app "Safari" do mOS) e o motor web/WebKit | `kernel/apps/horizonte.c`, `kernel/web/**`, `userland/frameworks/WebKit/**`, `userland/frameworks/JavaScriptCore/**`, fallback de fontes em `kernel/gfx/font.c`, `docs/webkit.md` | ativa (busca ⌘F, código-fonte, histórico, favoritos e downloads em `45c39557`; ⌘L em `eaf9e18e`; os dois medidos no QEMU/TCG) |
| Compatibilidade geral com aplicativos macOS | compat geral: Swift completo (overlays), Postico | `userland/sdk/swift-objc/{os,Dispatch,sdk/module.modulemap,sdk/os}`, `userland/third_party/swift-oslog`, `tools/build-libswift-real.sh`, `tools/build-swift-combine.sh`, `userland/libsystem/appkit{,_controls,_nib}.*`, `nsurl.c`, `docs/compat-geral.md` | ativa |
| SwiftUI implementation completion | SwiftUI, CoreTransferable, Symbols | `userland/sdk/swift-objc/SwiftUI/**`, `userland/sdk/openswiftui/**`, `userland/frameworks/{CoreTransferable,Symbols}`, `tools/build-swiftui-objc.py`, `docs/frente-swiftui-uikit.md` | ativa (último: 0626d9b1; faltam 540 nomes pedidos ao SwiftUI; também o MOS_SWIFT_BUILD no build.sh) |
| Tela de settings completa | Ajustes do Sistema | `kernel/apps/prefs.c`, `kernel/apps/prefs_mais.inc`, `kernel/apps/prefs_glifos.inc`, `kernel/ui/ajustes.c`, `kernel/include/ajustes.h`; ganchos pequenos em `kernel/dev/input.c` (input_pop), `kernel/ui/wm.c` (step_animations), `kernel/ui/theme.c` (contraste), `kernel/ui/login.c` (relógio/mensagem), `kernel/ui/desktop.c` (barra de menus, Busca, desktop_tick) | pronto (4d0ab2b3; código também em 45c39557, 694e3c03, eaf9e18e, bc6b0242, 56b410df) |
| 20 agentes implementação pendências | rodada 2 das pendências: 8 subagentes no checkout principal, sem worktree | Foundation em C (`fdn_*`; o overlay Swift `userland/sdk/swift-objc/Foundation` é da cobertura, só combinado), mídia (`av*`, `cm_*`, `vt*`, `audio*`, `docs/midia-plano.md`), gráficos (`cg_*`, `imageio*.c` exceto `*_sdk`, `ct_*`), serviços/segurança (`sec*`, `cloudkit*`, `appintents*`), OpenGL/Metal/OpenCL (`gl_*`, `metal*`, `opencl*`), BSD/Mach/XPC (`xpc*`, `notify*`, `sandbox*`, `dyld_spi.c`), tradutor (`userland/a64*`), arquivos (`libarchive_mos.c`, `compression*`, `diskarb*`, `netfs*`, `fsevents*`). Fora: `*_sdk.c`, SwiftUI, WebKit, Dispatch/os, AppKit, rede, `tools/build.sh` só com edição curta | ativa |
| Cobertura compatibility gaps | lacunas da cobertura do SDK (ondas de API do SDK, placar) | `userland/libsystem/*_sdk.c`, `*_chaves_sdk.c`, `classes_sdk_tab.*`, `accelerate_{lapackref,blasref,vforce,vdsp_resto,linearalgebra}*`, `healthkit_*`, `vision_{geom,req2,core3}*`, `userland/sdk/swift-objc/Network/**`, `userland/frameworks/AppKit/*.swift`, `userland/sdk/swift-objc/SwiftUI/{Core/MOS{ColorEffects,ShapeTransforms,PreferenceReading},UI/MOS{Table,TableRender,Gauge,ListOutline}}.swift`, lista `libsystem_dylib_ok` em `kernel/compat/macho.c`, `docs/compat-cobertura.md` | ativa: onda 5 com 10 agentes em arquivos novos `userland/libsystem/*_onda5.*` e `userland/sdk/swift-objc/{CoreMedia,CoreGraphics,QuartzCore,Security,HealthKit}/*Onda5*.swift` (Intents, CoreMedia C, Network C, CG/CA, LAPACK, Security/IOKit, CarbonCore/HIToolbox/CF, HealthKit/NetworkExtension, Swift CM/CG/Security, Swift HealthKit). Divisão com a rodada 2 dos "20 agentes": a cobertura só mexe em `*_sdk.c`, `*_chaves_sdk.c`, `classes_sdk_tab.*`, nos overlays Swift de CoreMedia/CoreGraphics/QuartzCore/Security/HealthKit e em arquivos novos `*_onda5*`; os `cg_*`, `cm_*`, `sec*`, `av*`, `vt*`, `imageio*`, `ct_*` sem `_sdk` são da rodada 2 (mudança cruzada, combinar antes). Onda 4 na main; placar `4156075d` no `a4c7731a`: SDK 22,4%, C/ObjC 30,5%; parte Swift do build esperando o isolamento `MOS_SWIFT_BUILD`) |
| Performance, conectividade, usabilidade, compatibilidade | rede e desempenho | `kernel/net/{tls,dns,dhcp,tcp,http}.c`, `kernel/apps/terminal.c`, `tools/{tls_local,dns_host,tcp_host}_test.c`, `tools/http_keepalive_host.c`, `tools/qemu-mac.sh` | pronto (`0869906b` keep-alive; antes #713, #715). Medido: keep-alive 37/37 e URL longa 12/12 no host e no build completo; no QEMU, dois `curl https` seguidos com um handshake só e vencimento após 20 s. Fora: ganho de tempo no Horizonte e hardware real |
| Apps novos do sistema | Planilha, PDF na Pré-Visualização, Photo Booth, Máquina do Tempo, Podcasts | novos: `kernel/apps/{planilha,pdfview,photobooth,maquinatempo,podcasts}.c`, `kernel/apps/pdf_kernel.c`; ganchos curtos em `kernel/apps/preview.c`, `kernel/apps/registry.c`, `kernel/include/apps.h`, `kernel/compat/launchsvc.c` (claims de csv/pdf), `kernel/dev/uvc.c` (API de câmera para apps do kernel), `userland/libsystem/pdf_core.c` (modo kernel), `docs/apps-sistema.md`; build em `build/frentes/apps` | ativa |
| Ícones nativos do mOS | glifos dos controles (botões, campos, menus, barra lateral, barra de menus): motor de glifos por SDF e redesenho | novo `kernel/ui/glifos.c`; glifos em `kernel/ui/icons.c`, `kernel/ui/widgets.c` (só o desenho dos símbolos), `kernel/ui/desktop.c` (só as funções `glyph_*`), declarações em `kernel/include/ui.h`; teste de host `tools/glifos_host*`; build em `build/frentes/icones` | pronto (8d89f9ed, db403e9c, e1fc60e7, 746a8e4b, 27f96a22): harness `tools/glifos_host.sh` no host (x86_64-macos pelo Rosetta) gera 59 glifos e os controles, claro e escuro; QEMU/TCG: barra de menus, busca e barra do Horizonte conferidas na tela. Fora: build completo não passou aqui (libm arm64 compartilhado e `audio_layout.c` de outra frente), imagem montada à mão com o kernel da frente |
| Documentação do mOS pendente | docs | *a preencher pela sessão* | ativa |
| Análise do que falta e placar | o que falta (visão geral) e placar do SDK | `docs/falta-compat.md` (topo "Estado" e "O que falta"); em `docs/compat-geral.md`, só "Onde estamos" (o resto é da frente compat geral). O `docs/compat-cobertura.md` é da frente de cobertura: não gero mais o placar sem combinar. Não mexe em código nem em build | pausada (último: `eaf9e18e`, placar de `45c39557` às 23h13, sem o SwiftUI novo e sem `userland/frameworks`) |

## Trabalho fora da main (a migrar)

Em 2026-12-13, todos os branches `claude/*` já estavam na main. O `claude/pend-integracao` entrou no `12fad1ef`. A coordenadora removeu, depois de cada dono confirmar, os worktrees `wf_1513732a-*` (com os branches `claude/pend-*` e `worktree-wf_*`), `mOS-integracao`, `mOS-build-onda1`, `mOS-swiftui`, `mOS-rede` e `mOS-dns`.

Os três worktrees que ainda tinham mudança sem commit viraram PRs sobre a main atual. Os worktrees ficam até o merge:

| Worktree | PR | Estado |
|---|---|---|
| `../mOS-openbot` | [#717](https://github.com/othiagobruno/mOS/pull/717): reinício de syscall, `_tlv_atexit`, modo dos arquivos | aberto. A parte de `/dev/urandom` e das travas ficou de fora, porque a main já tinha o mesmo conserto |
| `../mOS-compat` | [#718](https://github.com/othiagobruno/mOS/pull/718): diagnóstico de apps na VM, `kernel-rapido.sh` | aberto |
| `../mOS-vsc` | [#719](https://github.com/othiagobruno/mOS/pull/719): logs temporários de dfs/pcache | rascunho |

O `scratchpad/hzwt` era do navegador, e o `horizonte.c` dele já está na main.

## Pedidos

Trabalho achado que não é da sua frente: descreva aqui em uma linha, e a coordenadora distribui.

- 
