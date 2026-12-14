# Quadro das frentes

As regras estão em [coordenacao-sessoes.md](coordenacao-sessoes.md). Pegue a sua linha antes de começar e atualize quando terminar. Estados possíveis: `ativa`, `pausada`, `pronto (<hash>)`.

## Frentes ativas

| Sessão | Frente | Arquivos / área | Estado |
|---|---|---|---|
| Coordenação de sessões para main | coordenação, merges e este quadro | `docs/coordenacao-*.md`, merges na main | ativa |
| Navegador Safari completo e funcional | navegador | *a preencher pela sessão* | ativa |
| Compatibilidade geral com aplicativos macOS | compat geral: Swift completo (overlays), Postico | `userland/sdk/swift-objc/{os,Dispatch,sdk/module.modulemap,sdk/os}`, `userland/third_party/swift-oslog`, `tools/build-libswift-real.sh`, `tools/build-swift-combine.sh`, `userland/libsystem/appkit{,_controls,_nib}.*`, `nsurl.c`, `docs/compat-geral.md` | ativa |
| SwiftUI implementation completion | SwiftUI, CoreTransferable, Symbols | `userland/sdk/swift-objc/SwiftUI/**`, `userland/sdk/openswiftui/**`, `userland/frameworks/{CoreTransferable,Symbols}`, `tools/build-swiftui-objc.py`, `docs/frente-swiftui-uikit.md` | ativa (último: `238af039`; faltam 611 nomes pedidos ao SwiftUI) |
| Tela de settings completa | Ajustes do Sistema | `kernel/apps/prefs.c`, `kernel/apps/prefs_mais.inc`, `kernel/apps/prefs_glifos.inc`, `kernel/ui/ajustes.c`, `kernel/include/ajustes.h`; ganchos pequenos em `kernel/dev/input.c` (input_pop), `kernel/ui/wm.c` (step_animations), `kernel/ui/theme.c` (contraste), `kernel/ui/login.c` (relógio/mensagem), `kernel/ui/desktop.c` (barra de menus, Busca, desktop_tick) | ativa (código já na main: 45c39557, 694e3c03, eaf9e18e; build/QEMU em andamento) |
| 20 agentes implementação pendências | pendências (`claude/pend-*`) e o conserto do merge | `userland/sdk/swift-objc/Foundation/{StringExtras,Sorting}.swift`, `docs/rodada-pendencias-2026-12-13.md`; duplicatas do libSystem já resolvidas (na main desde `12fad1ef`) | ativa (build em `build/frentes/pend`) |
| Cobertura compatibility gaps | lacunas da cobertura do SDK (ondas de API do SDK, placar) | `userland/libsystem/*_sdk.c`, `*_chaves_sdk.c`, `classes_sdk_tab.*`, `accelerate_{lapackref,blasref,vforce,vdsp_resto,linearalgebra}*`, `healthkit_*`, `vision_{geom,req2,core3}*`, `userland/sdk/swift-objc/{Foundation,Network}/**`, `userland/frameworks/AppKit/*.swift`, `userland/sdk/swift-objc/SwiftUI/{Core/MOS{ColorEffects,ShapeTransforms,PreferenceReading},UI/MOS{Table,TableRender,Gauge,ListOutline}}.swift`, lista `libsystem_dylib_ok` em `kernel/compat/macho.c`, `docs/compat-cobertura.md` | ativa (onda 4 na main; build em `build/frentes/cobertura`) |
| Performance, conectividade, usabilidade, compatibilidade | rede e desempenho | `kernel/net/{tls,dns,dhcp,tcp,http}.c`, `kernel/apps/terminal.c` (curl/ping/nslookup), `tools/{tls_local,dns_host,tcp_host}_test.c`, `tools/qemu-mac.sh`, link arm64 do `tools/build-swiftui-objc.py` | pronto (`22cfe0d8` #713, `3b60bbd8` #715). Medido: build completo no Mac ok, testes de host TLS 44/44, DNS 33/33, TCP 23/23, HTTP 12/12, `verificar-imagem-arm64` com 0 problemas; boot no QEMU com retomada TLS por ticket, download HTTPS e as mensagens de DNS no Terminal. Fora: nenhum teste em hardware real nem em rede com perda de verdade |
| Documentação do mOS pendente | docs | *a preencher pela sessão* | ativa |
| Análise do que falta e placar | o que falta (visão geral) e placar do SDK | `docs/falta-compat.md` (topo "Estado" e "O que falta"); em `docs/compat-geral.md`, só "Onde estamos" (o resto é da frente compat geral). O `docs/compat-cobertura.md` é da frente de cobertura: não gero mais o placar sem combinar. Não mexe em código nem em build | pausada (último: `eaf9e18e`, placar de `45c39557` às 23h13, sem o SwiftUI novo e sem `userland/frameworks`) |

## Trabalho fora da main (a migrar)

Em 2026-12-13, todos os branches `claude/*` já estavam na main. O `claude/pend-integracao` entrou no `12fad1ef`. A coordenadora removeu, depois de cada dono confirmar, os worktrees `wf_1513732a-*` (com os branches `claude/pend-*` e `worktree-wf_*`), `mOS-integracao`, `mOS-build-onda1`, `mOS-swiftui`, `mOS-rede` e `mOS-dns`.

Sobram estes worktrees, com mudanças **sem commit** e sem dono identificado. Se for seu, commite no branch dele e avise a coordenadora:

| Worktree | Branch | Arquivos sujos |
|---|---|---|
| `../mOS-openbot` | `claude/openbot-100` | 11 (kernel/proc, macho.c, syscall.h, libsystem) |
| `../mOS-compat` | `claude/compat-apps-terceiros` | 4 (macho.c, process.c, `tools/kernel-rapido.sh`) |
| `../mOS-vsc` | `claude/vscode-claude` | 2 (`kernel/fs/dfs.c`, `pcache.c`) |
| `scratchpad/hzwt` | (detached) | `kernel/apps/horizonte.c` (navegador?) |

## Pedidos

Trabalho achado que não é da sua frente: descreva aqui em uma linha, e a coordenadora distribui.

- 
