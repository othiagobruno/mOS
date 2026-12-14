# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

O repositório inteiro é em português (pt-BR): código, comentários, docs e mensagens de commit. Escreva no mesmo idioma.

## O que é

Kernel x86_64 com boot UEFI direto (`BOOTX64.EFI`, sem GRUB), desktop próprio no estilo do Mac e uma camada que carrega apps de macOS: Mach-O x86_64 nativo e Mach-O ARM64 pelo tradutor `a64rt` (interpretador + JIT). A fronteira entre o processo e o kernel é a syscall `int 0x80` (ABI em `kernel/include/syscall.h`: número em `rax`, argumentos em `rdi, rsi, rdx, r10, r8`, erro = `-errno`).

## Build

Toolchain: Zig 0.17.1 como `zig cc` (via `MOS_ZIG`, `PATH` ou `.tools/zig-*`). Saída em `build/` (ignorado pelo git).

```bash
tools/build-mac.sh [--out DIR] [--jobs N]   # macOS: ajeita PATH (GNU tools do Homebrew), zig e swift-frontend 6.4.2 do Xcode, depois roda tools/build.sh
tools/build.sh     [--out DIR] [--jobs N]   # Linux: build completo + testes de host
tools/build-rapido.sh [--out DIR] [--base build]   # só o kernel (~3 s) sobre a ESP de um build completo + imagem do harness
tools/qemu-mac.sh  [--compat] [--img X] [--apps X] [--smp N] [--mem MiB] [--sem-janela]   # boot no QEMU do Mac (TCG)
```

No Windows: `.\build.ps1` (`-Run`, `-Tests`, `-UnitTests`) e `.\run.ps1 [-Headless] [-Accel whpx]`. O `build.ps1` só funciona de verdade no PowerShell do Windows. Fora dele, use `tools/build.sh`.

Pré-requisitos no Mac: `brew install zig coreutils findutils gnu-sed gnu-tar qemu python` e o Xcode CLT. O `tools/build.sh` usa a sintaxe do GNU (`sed -i`, `stat -c`, `readlink -f`, `mapfile`). Por isso, no Mac, entre sempre pelo `build-mac.sh`: o `/bin/bash` do macOS é o 3.2 e não tem `mapfile`.

- O `tools/build.sh` roda os testes de host **antes** do kernel, e um teste que falha para o build (`set -e`). No macOS (`MOS_HOST_MAC=1`), o helper `ht` pula com aviso os scripts de teste que não têm um ramo `Darwin`.
- O `tools/zig-link.sh` repete com o clang do Xcode os links de dylib Mach-O em que o linker do zig 0.17.1 cai com SIGSEGV no macOS (overlays Swift grandes).
- `kernel/compat/libsystem_blob.S` faz `.incbin "build/libSystem.mos"`. O build reescreve a linha `/* libSystem.mos sha256: ... */` nesse arquivo a cada libSystem novo, para forçar a recompilação do kernel. Esse diff é esperado. Ele entra no commit quando o libSystem mudou de fato.
- Os apps de terceiros não vão no `mOS.img`. O `tools/build-apps-img.sh` gera o `build/apps.img`, um segundo disco NVMe que aparece em `/Volumes/MOS-APPS/Aplicativos`. O `qemu-mac.sh` liga esse disco sozinho se o arquivo existir.
- O log serial da VM fica em `<img>.serial.log` (no Mac, `build/mOS.serial.log`).
- **Build rápido primeiro.** O build completo leva ~20 min (o runtime Swift é recompilado duas vezes, sem cache) e a máquina é compartilhada por várias sessões. Mexeu só em `kernel/**`? Use `tools/build-rapido.sh --out build/frentes/<frente>` (kernel em ~1 s, imagem pronta em ~3 s, medido no Mac) e teste com `tools/mosctl.py snapshot`/`boot --nome <frente>`. O build completo só quando mudar libSystem, frameworks, Swift ou programas de userland, e um por vez.
- O runtime Swift (`tools/build-libswift-real.sh`, x86_64 e arm64) tem cache compartilhado em `build/cache/swift-rt/<arch>-<hash das entradas>`: uma frente nova copia por clone do APFS em vez de recompilar (~2 min por arquitetura → 0 s, medido no Mac). `MOS_SWIFT_CACHE=0` desliga.
- A VM do harness sobe enxuta: 2 núcleos, 512 MiB, cache do TCG de 256 MiB (~590 MiB de RSS, contra 2,4 GiB do perfil interativo do `qemu-mac.sh`). Ajuste com `MOS_HARNESS_SMP`/`MOS_HARNESS_MEM`/`MOS_HARNESS_TB`. Pare a sua VM (`mosctl.py parar`) quando terminar.

## Testes

Há três níveis. Nenhum deles é o outro:

1. **Testes de host**: programas C em `tools/*_host.c`, `tools/*test*.c` e scripts `tools/*_test.sh` / `*_hosttest.sh` / `*.py`. Eles compilam o fonte do kernel ou do libSystem com `-DMOS_HOST_TEST` e rodam no host, sem subir o kernel. Para rodar um só, copie a linha de `gcc ...` dele de `tools/build.sh`, ou o comando que fica no topo do arquivo de teste. Para um script, use `ZIG=$MOS_ZIG bash tools/<x>_test.sh <dir-de-saída>`.
2. **Na VM**: o kernel roda `/Sistema/Programas/teste` (`userland/teste.c`) no boot quando existe o `/Sistema/Programas/.autoteste` na ESP. O `build.ps1 -Tests` cria esse arquivo e compila os testes Mach-O que o `teste` chama. O `tools/build.sh` não cria. As linhas `ok`/`bench:` saem no serial.
3. **Testes de unidade do kernel**: `-DMOS_UNIT_TESTS` (`build.ps1 -UnitTests`). Os casos ficam em `kernel/fs/unit_tests.c`, `kernel/fs/ls_open_tests.c` e `kernel/ui/appguard.c`. O serial imprime `unit: RESUMO: N verificações ok, 0 FALHA(S) — APROVADO`.

Para testar o desktop e os apps na VM, use o harness: as ferramentas `mos_*` do servidor MCP `mos-harness` (`.mcp.json`, skill `mos-vm`) ou `tools/mosctl.py` ([docs/harness-ia.md](docs/harness-ia.md)): `preparar`, `snapshot` e `boot --nome <sua-frente>` (desktop pronto em ~1 s), depois `abrir`, `janelas`, `esperar`, `clicar <id> x y`, `tecla`, `texto` e `captura --janela <id>`. Ele dá as janelas por id e quadro, em vez de coordenadas adivinhadas numa captura, e substitui o `qmp-passos.py` e o `abrir-app-vm.sh` para testes novos. Para iterar, `recarregar`/`vigiar` (hot reload: build do host, envio pelo disco de troca e reabertura do app em < 1 s, sem reboot). O hook `tools/hooks/harness-guard.py` (`.claude/settings.json`) recusa QEMU direto, os scripts antigos e build completo sem `MOS_BUILD_COMPLETO=1` ou com outro build completo rodando.

A métrica de compatibilidade **geral** é o `tools/sdk-cobertura.py`: compara os exports do mOS com os `.tbd` do MacOSX.sdk, framework por framework, e pesa os ausentes por um corpus de apps. O placar fica em [docs/compat-cobertura.md](docs/compat-cobertura.md) e o plano em [docs/compat-geral.md](docs/compat-geral.md).

O `machocheck` (`gcc -O2 -o machocheck tools/machocheck.c && ./machocheck build/libSystem.mos <app> relatorio.txt`) mede quantos imports de um app não existem no `libSystem.mos` nem no bundle. É a métrica de compatibilidade usada nos docs. O `tools/machotest.c` carrega Mach-O no host (Windows, ou Linux com seccomp), sem o kernel ([docs/testes-linux.md](docs/testes-linux.md)).

## Arquitetura

| Camada | Onde |
|---|---|
| Boot UEFI (GOP, ACPI, copia `\mOS\` para a RAM, `ExitBootServices`) | `kernel/boot/efi_main.c` |
| Núcleo: GDT/IDT, paginação, ring 3, SMP, escalonador, ELF64, IPC Mach | `kernel/arch`, `kernel/mm`, `kernel/proc` |
| Drivers, rede (TCP/IP, TLS 1.2/1.3), Wi-Fi, Bluetooth | `kernel/dev`, `kernel/net`, `kernel/wifi`, `kernel/bt` |
| Compositor, window server, desktop | `kernel/gfx`, `kernel/ui` |
| Apps do próprio sistema (Calculadora, Notas, navegador Horizonte...) | `kernel/apps`, registrados em `kernel/apps/registry.c` |
| FS: FAT, GPT, HFS+/APFS só leitura em `.dmg`, page cache, Launch Services | `kernel/fs` |
| Carregador Mach-O, bundles, Gatekeeper, plist | `kernel/compat` |
| libSystem + AppKit/Foundation/CoreGraphics/... em C | `userland/libsystem` |
| Frameworks separados (UIKit, WebKit, CryptoKit, SwiftUI...) | `userland/frameworks`, `userland/sdk` |
| Tradutor ARM64 | `userland/a64`, `userland/a64rt` |
| Árvore copiada para a imagem / overlay só do modo Live | `root/mOS`, `root-live/mOS` |

Pontos que pedem leitura de vários arquivos para entender:

- **Os apps nativos do desktop rodam no ring 0**, dentro do kernel, não como processos. Uma exceção ou um laço infinito num callback deles é pego pelo `kernel/ui/appguard.c`, que encerra só aquele app. Um travamento dentro de uma seção crítica do kernel vira pânico.
- **O libSystem é um único binário ELF freestanding** (`build/libSystem.mos`, `-target x86_64-freestanding-none`, sem libc do host, com headers mínimos em `userland/libsystem/kshim`). Ele vai embutido no kernel e o carregador Mach-O resolve os imports dos apps contra os exports dele. Quase todos os frameworks da Apple (AppKit, Foundation, CoreGraphics, Metal, Accelerate...) são arquivos C dentro de `userland/libsystem`, agrupados pelo prefixo do nome (`appkit_*`, `fdn_*`, `cg_*`, `gl_*`...). Há uma segunda build ARM64 (`tools/build-libsystem-arm64.sh`) para os processos traduzidos.
- **Os programas de userland** (`userland/*.c`) são ELF freestanding com base fixa e vão para `/Sistema/Programas`. Os utilitários de linha de comando de `userland/cli-macos` são Mach-O (`-target x86_64-macos`) e vão para `/usr/bin`. Um `.c` que não compila só gera um aviso e fica fora da imagem. Ele não derruba o build.
- **O processo ARM64 é inteiro ARM64**: o `a64rt` traduz e o libSystem arm64 atende. O contrato está em [docs/tradutor-arm64.md](docs/tradutor-arm64.md). A página do convidado é de 16 KiB ([docs/pagesize-arm64.md](docs/pagesize-arm64.md)).
- **A imagem**: o `tools/mkimg.c` monta o `mOS.img` (GPT + FAT32) a partir de `build/esp/`, com o overlay Live e um manifesto SHA-256 do payload de instalação. Depois, o `tools/verificar-imagem-apps.py` e o `tools/verificar-imagem-arm64.py` conferem a árvore. Se o segundo reprovar, o build falha.

O inventário dos apps do sistema está em [docs/apps-sistema.md](docs/apps-sistema.md). Os planos e as pendências de cada área ficam em `docs/` (por exemplo `nucleo-plano.md`, `compat-apps.md`, `falta-compat.md`, `lacunas-*.md`).

## Várias sessões ao mesmo tempo

Várias sessões do Claude trabalham juntas neste repositório. Antes de mexer em qualquer coisa, leia [docs/coordenacao-sessoes.md](docs/coordenacao-sessoes.md) e pegue a sua frente em [docs/coordenacao-quadro.md](docs/coordenacao-quadro.md). Em resumo: sempre na `main`, no checkout principal, sem worktree e sem branch. Commite só os seus arquivos, com caminhos explícitos no `git add`. Nunca use `stash`, `reset --hard` nem `clean`. Compile com `--out build/frentes/<frente>`.

## Convenções

- **Afirme só o que foi medido.** README e docs separam sempre o que um teste registrou (onde, como, com que placar), o que é stub e o que não foi executado. Em doc, PR ou commit, não diga que um app "abre" ou que um teste "passa" sem ter rodado. Diga onde rodou (host, QEMU/TCG, WHPX) e o que ficou de fora.
- **Compatibilidade é geral, nunca por app.** Não crie arquivo, função ou `if` com nome ou bundle id de app em `userland/libsystem`, `userland/frameworks` ou `kernel/compat`. O código vai para o arquivo do framework que implementa a API, com o comportamento do macOS para todo mundo ([docs/compat-geral.md](docs/compat-geral.md)). Os apps servem de teste, não de alvo.
- **Pode copiar material da Apple.** Fontes, imagens, textos, ícones e código da Apple entram no projeto quando fizerem falta. Não há descriptografia de FairPlay/DRM: o instalador recusa bundles com `Contents/SC_Info`.
- **Licenças de terceiros**: o código fica em `userland/third_party`. GPL foi recusado antes (FAAD2). Confira a licença antes de trazer uma dependência.
- **Mensagens de commit** no formato `área: o que mudou`, em minúsculas e em português (ex.: `corpus: lacunas de 3+ ...`, `ícones: tira do git ...`).
- **Não commitar `assets/icones/png/`.** Esses PNGs são gerados por `tools/exportar-icones.py` a partir de `assets/icones/originais`. O histórico foi reescrito em 2026-12-13 para tirá-los do git. Um branch baseado no `main` antigo (`f7e1c99f` ou anterior) precisa de `git rebase --onto origin/main f7e1c99f <branch>` antes do push.
- `.ps1` usa CRLF, todo o resto usa LF (`.gitattributes`).
- As skills do projeto ficam em `.claude/skills/` (C/kernel, Mach-O, Swift/SwiftUI/AppKit). O inventário está em `.claude/skills/README.md`.
