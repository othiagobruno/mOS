# Etapas do build

Esta página segue o [tools/build.sh](../../../tools/build.sh) de cima para baixo, na ordem em que as etapas rodam. Cada `==>` abaixo é uma linha que o script imprime. O script tem `set -euo pipefail`: qualquer comando sem `|| echo aviso` que falhe derruba o build. No fim há a comparação com o [build.ps1](../../../build.ps1) do Windows.

Uso: `tools/build.sh [--out DIR] [--jobs N]`. `OUT` tem `build/` como padrão e `JOBS` tem `nproc` (ou 4). No macOS, `tools/build-mac.sh [--out DIR] [--jobs N]` prepara o ambiente e faz `exec bash tools/build.sh --jobs $(sysctl -n hw.ncpu) "$@"` ([primeiros-passos.md](primeiros-passos.md#macos-apple-silicon-ou-intel)).

## Ordem e saídas

| # | Etapa (linha `==>` ou bloco) | O que faz | O que fica |
|---|---|---|---|
| 1 | testes de host em `gcc` (sem `==>`) | 35 programas de teste compilados e rodados antes de tudo: credenciais, memória, futex, window server, Realtek, Wi-Fi, Bluetooth, GPU AMD, sysctl, libproc, IPC System V, kqueue, launchd, sandbox, portas Mach, HTTP, AX, OpenGL ([catalogo-de-testes-de-host.md](catalogo-de-testes-de-host.md)) | binários em `/tmp/*_host`, logs em `/tmp/*.log` |
| 2 | `pick_zig` | escolhe o `zig` ([dependencias-e-toolchain.md](dependencias-e-toolchain.md#como-o-build-escolhe-o-zig)) | — |
| 3 | `==> libc++ (LLVM, dylib Mach-O)` | [tools/build-libcxx.sh](../../../tools/build-libcxx.sh) com o fonte que vem no zig | `build/libcxx/` |
| 4 | `==> libunwind` | compila a libunwind do zig. Sonda o alvo `x86_64-apple-macos11-elf` e cai para `x86_64-unknown-none-elf` se ele não servir | `$OUT/libunwind-x86/`, `$OUT/libunwind-alvo-erro.txt` |
| 5 | `==> unw_hosttest` | API pública da libunwind no host (só host x86_64) | `$OUT/unw_hosttest` |
| 6 | `==> libdispatch, runtime de blocos e Unicode do libSystem` | `dispatch_hosttest.sh`, `blocks_hosttest.sh`, `objcrt_hosttest.sh`, `swiftrt_hosttest` | `$OUT/swiftrt_hosttest` |
| 7 | `==> runtime Swift do Grok` | [tools/swift-rt-grok-teste.sh](../../../tools/swift-rt-grok-teste.sh) | `$OUT/swift-rt-grok/` |
| 8 | `==> libSystem.mos` | compila `userland/libsystem` como um ELF freestanding (`-target x86_64-freestanding-none`). Junta mídia ([tools/build-midia.sh](../../../tools/build-midia.sh): Opus, FDK AAC, OpenH264, stb_vorbis), SQLite, compressão (zlib, lz4, lzfse, xz, brotli), libm do musl ([tools/build-libm-musl.sh](../../../tools/build-libm-musl.sh)), Accelerate e outros. Roda os testes de host de cada pedaço (`ht ...`). Liga com base `0x400000100000` e entrada `cx_start`, depois roda `tools/patch-ehframe.py` | `$OUT/libSystem.mos` e uma cópia em `build/libSystem.mos` (sempre em `build/`, mesmo com `--out`); `$OUT/midia-x86_64/`, `$OUT/libm-x86/`, `*.o`, pastas `*-hosttest/` |
| 8a | reescrita do hash | troca a linha `/* libSystem.mos sha256: <16 hex> */` de [kernel/compat/libsystem_blob.S](../../../kernel/compat/libsystem_blob.S) pelos 16 primeiros caracteres do SHA-256 do libSystem novo | o diff em `libsystem_blob.S` ([contribuindo.md](contribuindo.md#a-linha-de-hash-do-libsystem_blobs)) |
| 9 | `==> overlay Darwin`, `==> dispatch_block e swift_task`, `==> Foundation sobre a ICU` | três testes de host de runtime | `$OUT/darwin-swift/`, `$OUT/runtime-block-task/`, `$OUT/fdn-i18n/` |
| 10 | `==> compositor` | `compositor_bench_host 10` com o `kernel/gfx/gfx.c` real (só host x86_64: o `gfx.c` usa SSE) | `$OUT/compositor_bench_host` |
| 11 | `==> kernel` | `find kernel -name '*.c' -o -name '*.S' \| sort` (257 arquivos em 2026-12-13), um único `zig cc -target x86_64-uefi-msvc` | `$OUT/BOOTX64.EFI` (26,6 MB em 2026-12-13, no Mac) e `$OUT/BOOTX64.pdb` |
| 12 | `==> mkimg` | `cc -O2 tools/mkimg.c` | `$OUT/mkimg` |
| 13 | `==> programas de usuário` | apaga e recria `$OUT/esp` (detalhe abaixo) | `esp/EFI/BOOT/BOOTX64.EFI`, `esp/mOS/...` |
| 14 | `==> a64rt` | o tradutor arm64, base `0x400041000000` | `esp/mOS/Sistema/Biblioteca/a64/a64rt.mos` |
| 15 | `==> libSystem arm64` | [tools/build-libsystem-arm64.sh](../../../tools/build-libsystem-arm64.sh) | `build/libsystem-arm64/`, `esp/mOS/Sistema/Biblioteca/a64/libSystem.mos` |
| 16 | `==> /usr/lib` | libc++, zlib, SQLite, libcurl + mbed TLS (obrigatórios), libxml2 e expat (opcionais: só aviso), licenças em `usr/share`, `cacert` em `usr/share/curl`. A ICU (`--jobs 2`) é obrigatória: se falhar, o build sai com 1 | `build/zlib-x86_64/`, `build/sqlite/`, `build/curl-x86_64/`, `build/icu/`, `build/expat/`, `build/libxml2/`; na ESP, `usr/lib/*.dylib`, `usr/share/icu/icudt74l.dat` |
| 17 | `==> git` | [tools/build-git.sh](../../../tools/build-git.sh) (no máximo 2 jobs), git 2.56.1 do fonte com a zlib e a libcurl acima | `build/git-x86_64/mos/`, copiado para `esp/mOS` (`/usr/bin/git`, `/usr/libexec/git-core`) |
| 18 | `==> libswift` | baixa o Swift se for preciso (abaixo); [tools/build-libswift-real.sh](../../../tools/build-libswift-real.sh); [tools/build-frameworks-objc.sh](../../../tools/build-frameworks-objc.sh); Combine; Foundation Swift; segunda passada com `DeveloperToolsSupport` e os frameworks que têm `swift-needs`; overlay do UIKit; SwiftUI ([tools/build-swiftui-objc.py](../../../tools/build-swiftui-objc.py)); terceira passada com `swiftui-needs`; [tools/stage-libswift.sh](../../../tools/stage-libswift.sh) | `build/swift/objc/dylib/`, `build/universal-swift/` (se houver runtime real); copiados para `esp/mOS`; stubs em `esp/mOS/usr/lib/swift` para o que faltar |
| 19 | `==> Virtualization.framework` ... `==> CryptoKit.framework` | Virtualization (fatias x86_64 e arm64 juntadas em Python), StoreKit (obrigatório), CoreImage ([tools/build-coreimage.sh](../../../tools/build-coreimage.sh)), WebKit, JavaScriptCore (obrigatório), SafariServices. O CryptoKit só é conferido: se não saiu da etapa 18, o build avisa | `esp/mOS/System/Library/Frameworks/*.framework`, `$OUT/vz/`, `build/storekit/` |
| 20 | (sem `==>`) | `rm -rf esp/mOS/Aplicativos`: nenhum app vai na imagem | — |
| 21 | `==> /usr/lib universal (x86_64 + arm64)` | fatias arm64 (`MOS_ARCH=arm64`) de zlib, SQLite, curl, ICU, expat e libxml2, juntadas por [tools/lipo-mos.py](../../../tools/lipo-mos.py) | `build/*-arm64/`; os `usr/lib/*.dylib` da ESP passam a ser universais |
| 22 | `==> frameworks universais (x86_64 + arm64)` | os frameworks arm64 em `build/swift/objc-arm64/dylib`, juntados com `lipo-mos.py --arvore`; `libswift` vazias arm64 para os stubs | frameworks universais na ESP |
| 23 | `==> imagem <N> MiB` | `mkimg` com o overlay Live, a chave, o manifesto e a versão; depois [tools/verificar-imagem-apps.py](../../../tools/verificar-imagem-apps.py) e [tools/verificar-imagem-arm64.py](../../../tools/verificar-imagem-arm64.py). O segundo reprova o build | `$OUT/mOS.img`, `$OUT/manifesto.txt` |

### A ESP (etapa 13)

`==> programas de usuário` monta a árvore assim:

```
esp/
  EFI/BOOT/BOOTX64.EFI          o kernel
  mOS/                          cópia de root/mOS (cp -a)
    Sistema/Firmware/           cópia de firmware/
    Sistema/Programas/<nome>    cada userland/*.c, ELF freestanding, base 0x400000000000, -mcmodel=large
    usr/bin/<nome>              cada userland/cli-macos/*.c, Mach-O x86_64
    usr/sbin/installer, pkgutil
```

Um `userland/*.c` que não compila só gera um aviso e fica fora da imagem.

### A imagem (etapa 23)

O tamanho em MiB é a soma dos bytes de `esp/` e `root-live/`, vezes 5/4. O mínimo é 128 MiB, arredondado para múltiplo de 16. A versão é `0.1-<AAAAMMDD.HHMM>-<git rev-parse --short HEAD>`. O comando, copiado do script:

```bash
"$OUT/mkimg" "$OUT/mOS.img" "$ESP" "$MIB" --live-overlay "$ROOT/root-live" --key "$KEY" \
    --manifest-out "$OUT/manifesto.txt" --versao "$VER"
```

`KEY` é `MOS_CHAVE_ATUALIZACAO`, ou, se ela não estiver definida, `tools/chave-atualizacao.semente`: a semente Ed25519 que assina o manifesto. O [tools/mkimg.c](../../../tools/mkimg.c):

- grava primeiro em `<saída>.parcial` e só renomeia no fim;
- usa `/dev/urandom` fora do Windows e o bcrypt no Windows;
- **recusa** um staging com áreas pessoais ou de sessão: `/mOS/Users`, `Sistema/Biblioteca/Usuarios`, `Logs`, `Preferencias`, `Instalacao`, `tmp`, `Volumes`, `estado-sistema`, `Atualizacao` e arquivos `.conta`. O motivo: o payload que o instalador copia é só o sistema;
- só aceita no overlay Live o que fica em `/mOS/Users/`;
- deixa o overlay de teste (`--test-overlay`) e o overlay Live fora do manifesto.

Uso completo do `mkimg`:

```
mkimg <saida.img> <dir> <MiB> [--live-overlay <dir>] [--test-overlay <dir>] [--key <semente>] [--manifest-out <arquivo>] [--versao <texto>]
mkimg <saida.img> <dir> <MiB> --dados <RÓTULO>
```

## Download do Swift na etapa 18

O `build.sh` roda [tools/fetch-swift-toolchain.sh](../../../tools/fetch-swift-toolchain.sh) quando:

- `MOS_SWIFT_FETCH=1`; ou
- `MOS_SWIFT_FETCH` não está definido e `CI` também não.

`MOS_SWIFT_FETCH=0` desliga o download. Com `SWIFTC` definido (no Mac, o `build-mac.sh` define quando o Xcode tem Swift 6.4.x), o script baixa só o fonte (`.tools/swift-src`), não o toolchain do Linux. Sem toolchain e sem fonte, o [tools/build-libswift-real.sh](../../../tools/build-libswift-real.sh) avisa `sem zig, swift-frontend 6.4.2 ou fonte swift-6.4.2. As libswift* que faltarem continuam stub` e sai 0. `MOS_SWIFT_REBUILD=1` força refazer o runtime.

## O `--out` não muda tudo

O `--out DIR` redireciona `BOOTX64.EFI`, `mkimg`, `esp/`, `mOS.img`, `manifesto.txt` e as pastas dos testes de host. Os scripts de dependência gravam sempre em `build/` na raiz do repositório:

- `build/libcxx`, `build/zlib-*`, `build/sqlite*`, `build/curl-*`, `build/icu*`, `build/expat*`, `build/libxml2*` e `build/git-x86_64`;
- `build/swift/...`, `build/universal-swift`, `build/libsystem-arm64`;
- e a cópia `build/libSystem.mos`, que o [kernel/compat/libsystem_blob.S](../../../kernel/compat/libsystem_blob.S) inclui com `.incbin "build/libSystem.mos"`.

## Tempos medidos

Medição de 2026-12-13, num Mac Apple silicon com 18 núcleos, rodando `tools/build-mac.sh`. Os horários vêm das datas dos arquivos em `build/` e do log desse build. O build **não era limpo**: `build/` e o cache do zig já existiam, e outros builds rodavam em paralelo na mesma máquina. Os números servem de ordem de grandeza, não de referência.

| Horário | Marco |
|---|---|
| 17:32:54 | início |
| 17:33:53 | `libSystem.mos` pronto (testes de host + libc++ + libunwind + libSystem em ~1 min) |
| 17:33:55 | `BOOTX64.EFI` pronto |
| 17:33:59 | `a64rt` |
| 17:35:31 | `libSystem` arm64 |
| 17:39:45 | baixando o fonte do Swift |
| 17:41:20 | ICU arm64, na etapa `/usr/lib universal` |
| depois de 17:43 | compilando a stdlib Swift e o OpenSwiftUI na etapa `frameworks universais` |
| 17:51:36 | `==> imagem 208 MiB`: `mkimg: manifesto do payload: 416 arquivos, 164358223 bytes (... Ed25519)`, `overlay Live (...): 10 arquivos`, `OK: .../build/mOS.img` |
| logo depois | `verificar-imagem-apps: ok`; `verificar-imagem-arm64: 51 biblioteca(s), 5 problema(s)` e `imagem sem o runtime arm64 completo (lista acima)`; o script saiu com código 1 |

Ou seja, esse build **deixou um `build/mOS.img` de 208 MiB e mesmo assim falhou**: a última conferência roda depois do `mkimg`. Os cinco problemas eram dependências arm64 que não entraram na imagem, `libswift_RegexParser.dylib` e `libswiftSynchronization.dylib`, pedidas por `libswiftFoundation`, `libswiftUniformTypeIdentifiers` e `libswift_StringProcessing`. A causa provável, que não verifiquei, é o Swift real não ter baixado (aviso abaixo): as `libswift*` ficaram stub, e essas duas não estão na lista de stubs. O `build/apps.img` não faz parte desse build: só o `tools/build-apps-img.sh` o gera. O boot dessa imagem não foi testado. Quem precisa do runtime arm64 completo tem de refazer o build com o download do Swift funcionando.

Avisos que esse build imprimiu e que não derrubam o build:

- `ExtensionKit: FALHOU`, `FoundationModels: FALHOU`;
- `aviso: algum framework ObjC não compilou`;
- `aviso: CryptoKit.framework não saiu de tools/build-frameworks-objc.sh (falta o Foundation Swift real?)`;
- `aviso: toolchain Swift 6.4.2 não baixou; as libswift* continuam stub`. O primeiro download do fonte do Swift falhou na conferência do `.partial`.

## O build.ps1 do Windows

O [build.ps1](../../../build.ps1) chega a uma imagem equivalente por outro caminho. A ordem dele é esta:

1. `tools\build-libsystem.ps1`;
2. o kernel. Com `-UnitTests`, ele entra com `-DMOS_UNIT_TESTS`. O script apaga o `BOOTX64.pdb`;
3. a ESP: preserva `esp\mOS\Aplicativos`, `usr\lib\swift`, SwiftUI e Combine, apaga o resto e falha se não conseguir apagar;
4. copia `root\mOS` e `firmware`;
5. as bibliotecas: `build-libcxx.ps1`, `build-sqlite.ps1`, `build-icu.ps1`, `build-zlib.ps1`, `build-libcurl.ps1` e `build-libcompression.ps1`;
6. o CryptoKit, só se houver toolchain Swift em `.tools\swift\...`;
7. os frameworks: JavaScriptCore, SafariServices, WebKit e Virtualization;
8. o arm64: `build-a64rt.ps1`, `build-libsystem-arm64.ps1` e `build-libs-arm64.ps1`;
9. com `-ComSwift`, `build-swift-arm64.ps1 -SoJuntar`;
10. o Swift: de `universal-swift` ou de `swift\objc\dylib`, com os stubs do `gen-libswift-stubs`;
11. os programas: `cli-macos` e `userland\*.c`;
12. os apps: `build-samples.ps1` e `build-swift-apps.ps1`, em `\mOS\Aplicativos`;
13. com `-Tests`, o `.autoteste` e os testes Mach-O, além do arquivo `wifi-simulado` com o conteúdo `mOS-Teste`;
14. com `-MonitorExtra`, o arquivo `monitor-extra`;
15. o `mkimg`, com `--live-overlay`, `--key`, `--manifest-out` e `--versao`;
16. com `-Run`, o `run.ps1`.

Diferenças que pesam:

- o `build.ps1` não roda a bateria de testes de host;
- não compila o git;
- não compila o Swift real (só junta o que já existe);
- deixa apps de exemplo em `Aplicativos`, que o `build.sh` apaga.

## Outros scripts de build

- [tools/zig-link.sh](../../../tools/zig-link.sh). Define `zig_link <zig> <cc|c++> -target ... -shared -o <saída> ...`. No macOS, se o link do zig falhar, repete com `xcrun clang -arch <x86_64|arm64> -mmacosx-version-min=11 -w -Wl,-not_for_dyld_shared_cache`, porque o linker Mach-O do zig 0.17.1 cai com SIGSEGV nos overlays Swift grandes. Se os dois falharem, apaga a saída: um dylib vazio seria lido como TBD. É usado por [tools/build-libswift-real.sh](../../../tools/build-libswift-real.sh) e outros.
- [tools/build-apps-img.sh](../../../tools/build-apps-img.sh) `[--out build]`. Gera o disco de apps `build/apps.img` ([rodar-no-qemu.md](rodar-no-qemu.md#disco-de-apps)).
- [tools/stage-image.sh](../../../tools/stage-image.sh). Monta uma imagem de teste com um app (`--app <App.app>` é obrigatório) e o overlay `com.mos.teste.sem-assistente`, no Linux ([docs/staging-linux.md](../../staging-linux.md)). Outras opções: `--tracepoints`, `--com-app`, `--abrir-url`, `--efi`, `--size`, `--out`.
