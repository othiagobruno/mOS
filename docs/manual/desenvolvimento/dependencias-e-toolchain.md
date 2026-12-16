# Dependências e toolchain

O mOS compila quase tudo com um compilador só, o Zig 0.17.1 usado como `zig cc`. As bibliotecas de terceiros que vão para a imagem são compiladas do fonte pelos scripts de `tools/`. Nenhuma vem pronta de um gerenciador de pacotes. Esta página diz o que cada uma é, de onde vem, onde fica em cache e onde sai.

## Zig 0.17.1

O build pede o Zig 0.17.1 (CLAUDE.md). O zig faz o papel de `cc`, `c++`, `clang` e linker para todos os alvos:

| Alvo | Para quê |
|---|---|
| `x86_64-uefi-msvc` | o kernel (`BOOTX64.EFI`, um PE) |
| `x86_64-freestanding-none` | o `libSystem.mos` e os programas de `userland/*.c` (ELF freestanding) |
| `x86_64-macos` e `aarch64-macos` | os dylibs, frameworks e programas Mach-O (`userland/cli-macos`, libc++, ICU, curl...) |

### Como o build escolhe o zig

A função `pick_zig` do [tools/build.sh](../../../tools/build.sh) lê os 4 primeiros bytes de cada candidato e só aceita o formato do host:

- Linux: ELF;
- Darwin: Mach-O;
- MINGW, MSYS e CYGWIN: PE.

A ordem de busca:

1. **`MOS_ZIG`.** Se for do formato certo, ganha na hora.
2. **`zig` no `PATH`.**
3. **`.tools/zig-*/zig` e `.tools/zig-*/zig.exe`.**

Entre os candidatos 2 e 3, ganha a maior versão (`zig version`). Um binário de outro sistema gera `aviso: <arquivo> é <formato>; este host precisa de <formato>` e é ignorado. Se nenhum servir, o build para com `zig ELF não encontrado. MOS_ZIG, PATH ou .tools/zig-* (binário ELF, não a primeira pasta).` Essa mensagem fala em ELF também no Mac.

Depois de escolher, o build procura a `lib/` do zig ao lado do binário real, resolvendo links. Ela precisa ter:

- `lib/libunwind`;
- `lib/libc/include/any-darwin-any` ou `lib/libc/include/any-macos-any`.

Sem a segunda, ele para com `libunwind: falta any-darwin-any e any-macos-any em <dir>`. No Mac, o Homebrew guarda essa pasta em `lib/zig`. Por isso o [tools/build-mac.sh](../../../tools/build-mac.sh) copia o binário para `build/zig-mac/zig` e cria `build/zig-mac/lib` apontando para a `lib/zig` do Homebrew.

No Windows, a função `Resolve-MosZig` de [tools/stage-host.ps1](../../../tools/stage-host.ps1) faz a mesma escolha: `MOS_ZIG`, `PATH` e depois `.tools\zig-*`.

Onde obter o zig:

- **No Mac:** `brew install zig`. Em 2026-12-13, o Homebrew estava no 0.17.1.
- **No Linux e no Windows:** baixe o pacote oficial do 0.17.1 em ziglang.org e extraia em `.tools/zig-<algo>/`, ou ponha o binário no `PATH`. O [tools/stage-zig.ps1](../../../tools/stage-zig.ps1) cita a URL do pacote macOS: `https://ziglang.org/download/0.17.1/zig-x86_64-macos-0.17.1.tar.xz`.

## Swift 6.4.2

O runtime Swift real (`libswiftCore` e companhia), o Combine, o Foundation Swift e o SwiftUI usam o fonte 6.4.2. Sem as dependências, as `libswift*` da imagem são stubs (marcador `STUB mOS libswift`) e o build continua.

| Host | De onde vem o `swift-frontend` |
|---|---|
| macOS | o do Xcode, se `xcrun --sdk macosx swift-frontend -version` indicar 6.4.x. O `build-mac.sh` exporta `SWIFTC` nesse caso |
| Linux | `.tools/swift-6.4.2`: o toolchain oficial `swift-6.4.2-RELEASE` para Ubuntu 24.04, baixado por [tools/fetch-swift-toolchain.sh](../../../tools/fetch-swift-toolchain.sh) |
| Windows | `.tools\swift\...`: o `build.ps1` só compila o CryptoKit se achar o toolchain lá |

O fonte (`.tools/swift-src`, tag `swift-6.4.2-RELEASE` do GitHub) é sempre necessário. O `fetch-swift-toolchain.sh` baixa os dois com SHA-256 fixado. Com `SWIFTC` definido, baixa só o fonte. Quando o build chama esse script: [etapas-do-build.md](etapas-do-build.md#download-do-swift-na-etapa-18).

Scripts da cadeia Swift, na ordem em que o `build.sh` os chama:

1. [tools/build-libswift-real.sh](../../../tools/build-libswift-real.sh): runtime e stdlib. Aceita `MOS_SWIFT_REBUILD=1` e `MOS_ARCH=arm64`. Sem zig, frontend ou fonte, avisa e sai 0.
2. [tools/build-frameworks-objc.sh](../../../tools/build-frameworks-objc.sh): frameworks ObjC do mOS (UIKit do Catalyst, CoreData, ImageIO...).
3. [tools/build-swift-combine.sh](../../../tools/build-swift-combine.sh): OpenCombine 0.14.0 como módulo `Combine`, em `.tools/openswiftui/deps/`.
4. [tools/build-swift-foundation-objc.sh](../../../tools/build-swift-foundation-objc.sh): o swift-foundation.
5. [tools/build-swift-overlays-sdk.sh](../../../tools/build-swift-overlays-sdk.sh) compila os overlays do SDK. O build prepara CryptoKit logo após Foundation para que AppleArchive encontre `SymmetricKey` e `P256` nas duas arquiteturas.
6. [tools/build-swift-uikit-objc.sh](../../../tools/build-swift-uikit-objc.sh): o overlay do UIKit.
7. [tools/build-swiftui-objc.py](../../../tools/build-swiftui-objc.py): OpenSwiftUI e dependências fixados por commit e SHA-256, em `.tools/osui-src`.
8. [tools/stage-libswift.sh](../../../tools/stage-libswift.sh): stubs para o que faltar.

## Bibliotecas de terceiros compiladas do fonte

Todos os downloads passam por [tools/baixar.sh](../../../tools/baixar.sh). Ele usa `curl`, `wget` ou `python3`, nessa ordem, e confere o SHA-256 com `sha256sum` ou `shasum`. Os arquivos ficam em `.tools/` (ignorado pelo git), e o segundo build não baixa de novo.

| Componente | Versão | Script | Fonte em | Saída |
|---|---|---|---|---|
| libc++ (LLVM) | a do zig | [tools/build-libcxx.sh](../../../tools/build-libcxx.sh) | o próprio zig | `build/libcxx`, `build/libcxx-arm64` |
| zlib | 1.3.2 | [tools/build-libz.sh](../../../tools/build-libz.sh) | `.tools/zlib-dl` | `build/zlib-x86_64`, `build/zlib-arm64` |
| SQLite | 3500400 (3.50.4) | [tools/build-sqlite.sh](../../../tools/build-sqlite.sh) | `.tools/sqlite-dl` | `build/sqlite`, `build/sqlite-arm64` |
| libcurl + mbed TLS | 8.23.0 + 3.6.4 | [tools/build-libcurl.sh](../../../tools/build-libcurl.sh) | `.tools/curl-dl`, `.tools/mbedtls-dl` | `build/curl-x86_64`, `build/curl-arm64` (`libcurl.4.dylib`, `certs/cacert.pem`, licenças). Verificação de certificado ligada; sem LDAP, HTTP/2, HTTP/3, SSH, brotli, zstd, libidn e psl. `MOS_JOBS` tem 2 como padrão |
| ICU4C | 74.2 | [tools/build-icu.sh](../../../tools/build-icu.sh) `[--force] [--jobs N]` | `.tools/icu-dl` (ou `MOS_ICU_TGZ`) | `build/icu`, `build/icu-arm64` (`libicucore.A.dylib` e `icudt74l.dat`) |
| expat | 2.6.4 | [tools/build-expat.sh](../../../tools/build-expat.sh) | `.tools/dl`, `.tools/expat-2.6.4` (`tar xJf`) | `build/expat`, `build/expat-arm64` |
| libxml2 | 2.13.8 | [tools/build-libxml2.sh](../../../tools/build-libxml2.sh) | `.tools/libxml2-2.13.8` (`tar xJf`, `./configure` cruzado) | `build/libxml2`, `build/libxml2-arm64` |
| git | 2.56.1 | [tools/build-git.sh](../../../tools/build-git.sh) | `.tools/git-dl` | `build/git-x86_64/mos` (5,0 MiB em 2026-12-13). Usa o `make` do host ou compila o GNU make 4.4.1. `MOS_JOBS` no máximo 2 |
| libm | musl 1.2.5 | [tools/build-libm-musl.sh](../../../tools/build-libm-musl.sh) | `userland/third_party/musl` | `build/libm-x86`, `build/libm-arm64` |
| mídia | libopus 1.5.2, FDK AAC 2.0.3, OpenH264 2.6.0, stb_vorbis | [tools/build-midia.sh](../../../tools/build-midia.sh) `<saída> <zig> <zigdir> [jobs] [x86_64\|aarch64]` | `userland/third_party` | `build/midia-x86_64` (323 objetos em 2026-12-13), `build/midia-aarch64` |

O código de terceiros que vem dentro do repositório fica em [userland/third_party](../../../userland/third_party):

- alac, brotli, fdk-aac, lz4, lzfse, minimp3, musl, openh264, opus, sqlite, stb_vorbis, swift-unicode, xz e zlib;
- e a configuração da expat.

GPL foi recusado antes (FAAD2). Confira a licença antes de trazer uma dependência nova (CLAUDE.md).

### No Windows

Os `.ps1` equivalentes são estes: `tools\build-libcxx.ps1`, `build-sqlite.ps1`, `build-icu.ps1`, `build-zlib.ps1`, `build-libcurl.ps1` e `build-libcompression.ps1`.

- zlib e curl baixam sozinhos.
- O ICU precisa do `icu4c-74_2-src.tgz` extraído à mão em `.tools\icu-dl\icu`.
- O SQLite precisa do amálgama extraído à mão em `.tools\sqlite-dl\sqlite-amalgamation-*`.
- Sem esses dois fontes, os scripts avisam e saem 0.

## O que fica em `.tools/`

Em 2026-12-13, depois de um build no Mac, `.tools/` tinha:

- `curl-dl`, `dl`, `expat-2.6.4`, `git-dl`, `icu-dl`, `libxml2-2.13.8`, `mbedtls-dl`, `sqlite-dl`, `zlib-dl`;
- `openswiftui`, `osui-src`, `swift-src` e `swift-overlays-525`.

No Linux, entra também `swift-6.4.2` (o toolchain). Se você usar a opção do zig, entra `zig-*`. Apagar `.tools/` força baixar tudo de novo. Apagar `build/` força recompilar tudo.

## Variáveis de ambiente

| Variável | Quem lê | Efeito |
|---|---|---|
| `MOS_ZIG` | `build.sh`, `build.ps1`, quase todo script | o zig a usar |
| `ZIG` | scripts de teste (`ZIG=$MOS_ZIG bash tools/<x>_test.sh`) | o zig a usar no teste |
| `SWIFTC` | `fetch-swift-toolchain.sh`, `build-libswift-real.sh` | o `swift-frontend` 6.4.2 |
| `MOS_SWIFT_FETCH` | `build.sh` | `1` força o download do Swift, `0` desliga |
| `CI` | `build.sh` | com `CI` definido e `MOS_SWIFT_FETCH` vazio, não baixa o Swift |
| `MOS_SWIFT_REBUILD` | `build-libswift-real.sh` | `1` refaz o runtime |
| `MOS_ARCH` | scripts de biblioteca | `arm64` gera a fatia arm64 |
| `MOS_JOBS` | `build-libcurl.sh`, `build-git.sh` | paralelismo |
| `MOS_ICU_TGZ` | `build-icu.sh` | tarball do ICU já baixado |
| `MOS_CHAVE_ATUALIZACAO` | `build.sh`, `stage-image.sh` | semente Ed25519 no lugar de `tools/chave-atualizacao.semente` |
| `MOS_HOST_MAC` | `build.sh` (definida pelo `build-mac.sh`) | marca o host macOS |
| `MOS_QEMU_EXTRA` | `qemu-mac.sh` | argumentos a mais para o QEMU ([rodar-no-qemu.md](rodar-no-qemu.md)) |
| `MOS_QEMU_ACCEL`, `MOS_QEMU_LOG` | `run.ps1` | acelerador padrão; `-d cpu_reset,guest_errors -D <arquivo>` |
| `MOS_COM_SWIFT` | `build.ps1` | o mesmo que `-ComSwift` |
