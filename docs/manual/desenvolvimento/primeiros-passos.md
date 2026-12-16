# Primeiros passos: do clone ao desktop na tela

Este roteiro leva um clone limpo até o desktop do mOS aberto numa VM. Há três caminhos. No macOS e no Linux, o build é o [tools/build.sh](../../../tools/build.sh); no Mac você entra por [tools/build-mac.sh](../../../tools/build-mac.sh). No Windows, o build é o [build.ps1](../../../build.ps1). Os detalhes de cada etapa estão em [etapas-do-build.md](etapas-do-build.md).

O que você tem no fim:

- `build/BOOTX64.EFI`: o kernel, um executável UEFI;
- `build/esp/`: a árvore da partição EFI;
- `build/mOS.img`: o disco GPT + FAT32 com o sistema, que dá boot no QEMU e pode ser gravado num pendrive.

## Antes de começar

- **Espaço e rede.** O build baixa e compila do fonte a libc++, zlib, SQLite, libcurl com mbed TLS, ICU, expat, libxml2, git, codecs de mídia e o runtime Swift 6.4.2. Cada download é conferido por SHA-256 em [tools/baixar.sh](../../../tools/baixar.sh) e guardado em `.tools/`, de modo que o segundo build não baixa de novo. O toolchain Swift do Linux tem ~1,1 GB baixado e ~4 GB extraído, segundo o comentário de [tools/fetch-swift-toolchain.sh](../../../tools/fetch-swift-toolchain.sh). Sem rede, o build não fecha a imagem.
- **Toolchain.** O build pede o Zig 0.17.1 e, para o runtime Swift real, o Swift 6.4.2 no Linux ou 6.4.x no Xcode ([dependencias-e-toolchain.md](dependencias-e-toolchain.md)).
- **Os apps de terceiros não vão no `mOS.img`.** Eles ficam num segundo disco, o `build/apps.img`, gerado à parte por [tools/build-apps-img.sh](../../../tools/build-apps-img.sh) ([rodar-no-qemu.md](rodar-no-qemu.md#disco-de-apps)).

## macOS (Apple silicon ou Intel)

### Pré-requisitos

1. Xcode Command Line Tools, que dão o `cc`/`gcc` do host.
2. Homebrew, com o pacote que o [tools/build-mac.sh](../../../tools/build-mac.sh) pede:

   ```bash
   brew install zig coreutils findutils gnu-sed gnu-tar qemu python
   ```

   O `brew install grep` é opcional. Os scripts que extraem `.tar.xz` (expat, libxml2, git) usam o GNU tar, que chama o `xz` externo. Se o `xz` faltar, instale com `brew install xz`. O `build-mac.sh` não confere o `xz`.
3. Para gerar as bibliotecas Swift reais, instale o Xcode com Swift 6.4.x. Confira com
   `xcrun --sdk macosx swift-frontend -version`. O build aceita `SWIFTC` explícito. Sem frontend compatível,
   ele avisa e pode gerar bibliotecas vazias. Ao mudar de Xcode, recompile também os frameworks e apps.

Por que tudo isso: o `build.sh` usa sintaxe do GNU (`sed -i`, `stat -c`, `readlink -f`, `mapfile`, `find -printf`). O `/bin/bash` do macOS é o 3.2, que não tem `mapfile`. O `build-mac.sh` cuida disso:

- põe os `gnubin` do Homebrew na frente do `PATH`;
- copia o `zig` do Homebrew para `build/zig-mac/zig`, com a `lib/` ao lado;
- exporta `MOS_ZIG`, `MOS_HOST_MAC=1` e `--jobs $(sysctl -n hw.ncpu)`;
- roda `bash tools/build.sh`.

Se faltar alguma ferramenta, ele para com `build-mac: faltam ... Instale: brew install zig coreutils findutils gnu-sed gnu-tar qemu python`.

### Compilar e abrir

```bash
git clone <url-do-repositório> mOS
cd mOS
tools/build-mac.sh
tools/qemu-mac.sh
```

O [tools/qemu-mac.sh](../../../tools/qemu-mac.sh) abre uma janela Cocoa com o `build/mOS.img` e grava o log serial em `build/mOS.serial.log`. O perfil padrão é TCG multithread com `-cpu Nehalem-v2,+fsgsbase,-spec-ctrl`. Segundo o comentário do script (Mac M-series, 4 núcleos), o desktop fica pronto em 1,35 s com esse perfil, contra 4,5 s com `-cpu max`. Opções e o que fazer com a VM: [rodar-no-qemu.md](rodar-no-qemu.md).

No macOS, o `build.sh` pula alguns testes de host. Os que dependem do Linux (`sysv_ipc_host`, `oslock_host`) ou do x86_64 (`sysctl_host`, `unw_hosttest`, `compositor_bench_host`, `compression no ELF`) saem com `pulado`. O helper `ht` pula os scripts de teste que não têm um ramo `Darwin` (a lista está em [testes.md](testes.md#o-que-o-buildsh-pula-no-macos)).

## Linux x86_64

### Pré-requisitos

Não há script que instale dependências no Linux. A lista abaixo é o que o [tools/build.sh](../../../tools/build.sh) e os scripts que ele chama executam. Ela foi lida no código, não testada numa máquina limpa.

| Ferramenta | Para quê |
|---|---|
| `bash` 4 ou mais novo, coreutils (`timeout`, `sha256sum`, `nproc`), findutils, GNU sed, GNU tar, `xz` | o próprio `build.sh` e a extração dos `.tar.xz` |
| `gcc` e `cc` | os testes de host e o `tools/mkimg.c` |
| `python3` | `patch-ehframe.py`, `lipo-mos.py`, os verificadores da imagem e vários passos dos scripts |
| `curl` ou `wget` | downloads (o [tools/baixar.sh](../../../tools/baixar.sh) cai para o `python3` se faltarem os dois) |
| `make` | o build do git; sem `make`/`gmake`, o [tools/build-git.sh](../../../tools/build-git.sh) compila o GNU make 4.4.1 |
| `git` | o clone e a versão gravada na imagem (`git rev-parse --short HEAD`; sem git, a versão leva `local`) |
| bibliotecas de desenvolvimento `libbz2` e `zlib` | os testes de host do compressor bzip2 e da libarchive ligam com `-lbz2` e `-lz` |
| ICU do sistema (`libicui18n`, `libicuuc`) | opcional: sem ela, o [tools/fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) avisa e sai 0 |
| Zig 0.17.1 (ELF) | o compilador de tudo; vale `MOS_ZIG`, o `PATH` ou `.tools/zig-*/zig` |
| `qemu-system-x86_64` e o OVMF | rodar a imagem |

O toolchain Swift 6.4.2 baixado por [tools/fetch-swift-toolchain.sh](../../../tools/fetch-swift-toolchain.sh) é o de Ubuntu 24.04. Em outra distribuição, ele pode não rodar. Nesse caso, as `libswift*` saem stub e o build continua.

### Compilar

```bash
git clone <url-do-repositório> mOS
cd mOS
tools/build.sh            # ou: tools/build.sh --out /tmp/mos-linux-build --jobs 8
```

`--jobs` tem `nproc` como padrão. O `--out` muda só parte da saída (ver [etapas-do-build.md](etapas-do-build.md#o---out-não-muda-tudo)).

### Abrir no QEMU

Não há um `qemu-linux.sh`. O comando abaixo é o que [docs/staging-linux.md](../../staging-linux.md) registrou com KVM e OVMF 4M do Ubuntu. Lá, o QEMU rodou com `sudo -n`, porque o usuário da VM não tinha acesso ao KVM. Sem esse acesso, o QEMU responde `Could not access KVM kernel module: Permission denied`, e o caminho é `-accel tcg`.

```bash
cp /usr/share/OVMF/OVMF_VARS_4M.fd /tmp/OVMF_VARS.fd
sudo -n qemu-system-x86_64 -machine q35 -m 512 -cpu max -smp 1 -accel kvm \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
  -drive if=pflash,format=raw,file=/tmp/OVMF_VARS.fd \
  -drive format=raw,file=/tmp/mos-linux-build/mOS.img,if=ide,index=0 \
  -display none -serial file:/tmp/mos-serial.log -snapshot -no-reboot -net none
```

- **Ver a tela.** Tire o `-display none`; o QEMU abre a janela padrão dele.
- **Mais memória.** O `qemu-mac.sh` usa 4096 MiB, que é um bom ponto de partida para o desktop.
- **Cuidado com o KVM.** O [docs/kernel-auditoria.md](../../kernel-auditoria.md) registra que, numa máquina Ryzen R2544 com o OVMF do Ubuntu, `-accel kvm` travou antes do `BdsDxe` em 3 de 3 partidas. Se acontecer com você, use `-accel tcg`.

## Windows

### Pré-requisitos

- **PowerShell do Windows.** O [build.ps1](../../../build.ps1) só funciona de verdade no PowerShell do Windows (CLAUDE.md).
- **Zig 0.17.1 para Windows.** A função `Resolve-MosZig` de [tools/stage-host.ps1](../../../tools/stage-host.ps1) procura nesta ordem: `MOS_ZIG`, `zig`/`zig.exe` no `PATH` e `.tools\zig-*\zig.exe`.
- **QEMU em `C:\Program Files\qemu`.** O [run.ps1](../../../run.ps1) usa o `qemu-system-x86_64.exe` dessa pasta, ou do `PATH`, e o firmware `share\edk2-x86_64-code.fd`.
- **Fontes do ICU e do SQLite colocados à mão.**
  - O ICU vai em `.tools\icu-dl\icu`: é o `icu4c-74_2-src.tgz` do GitHub `unicode-org/icu`.
  - O SQLite vai em `.tools\sqlite-dl\sqlite-amalgamation-*`.
  - Sem eles, [tools/build-icu.ps1](../../../tools/build-icu.ps1) e [tools/build-sqlite.ps1](../../../tools/build-sqlite.ps1) só avisam (saem 0), e a imagem fica sem essas bibliotecas.
  - zlib e curl baixam sozinhos.

### Compilar e abrir

```powershell
git clone <url-do-repositório> mOS
cd mOS
.\build.ps1 -Run
```

Parâmetros do `build.ps1` (linha `param` do script):

| Parâmetro | Efeito |
|---|---|
| `-Run` | Depois do build, chama `.\run.ps1 -Image <OutDir>\mOS.img` |
| `-Clean` | Apaga `<OutDir>` e sai |
| `-Debug` | Kernel com `-O1` no lugar de `-O2` |
| `-OutDir <dir>` | Pasta de saída (padrão `build`) |
| `-Tests` | Grava `Sistema\Programas\.autoteste` e compila os testes Mach-O que o autoteste chama ([testes.md](testes.md#autoteste-na-vm)) |
| `-UnitTests` | Kernel com `-DMOS_UNIT_TESTS` ([testes.md](testes.md#testes-de-unidade-do-kernel)) |
| `-MonitorExtra WxH` | Grava o arquivo `monitor-extra` (segundo monitor) |
| `-ComSwift` | O mesmo que `MOS_COM_SWIFT=1`: roda `tools\build-swift-arm64.ps1 -SoJuntar` |

O `run.ps1` abre a janela SDL e grava o serial em `build\serial.log`. As opções dele (`-Headless`, `-Accel whpx` e as outras) estão em [rodar-no-qemu.md](rodar-no-qemu.md#windows-runps1).

## O que aparece na tela

A imagem do `build.sh` e a do `build.ps1` abrem o assistente antes do login. Ele pede idioma (pt-BR ou English) e teclado (ABNT2 ou US) e oferece três modos: Live, Live com persistência no pendrive e Instalar (README).

Para pular o assistente numa VM de teste, monte uma imagem de teste com o marcador `com.mos.teste.sem-assistente`. A receita está em [rodar-no-qemu.md](rodar-no-qemu.md#imagem-de-teste-sem-o-assistente). Com o marcador, o live entra direto na sessão do Visitante, e o serial imprime `setup: imagem de teste: assistente pulado, sessão do Visitante` ([kernel/ui/setup.c](../../../kernel/ui/setup.c)).

Duas linhas do serial mostram que o boot chegou ao fim:

```
Boot concluído em <N> ms, heap <N> KiB
Desktop pronto em <N> ms
```

A segunda vem de [kernel/ui/desktop.c](../../../kernel/ui/desktop.c).

## Problemas comuns

| Sintoma | Causa e saída |
|---|---|
| `build-mac: faltam ...` | Falta pacote do Homebrew; rode o `brew install` acima |
| `mapfile: command not found` no Mac | Você chamou `tools/build.sh` direto. Entre por `tools/build-mac.sh` |
| `aviso: ... é macho; este host precisa de elf` (ou o contrário) | Um `zig` de outro sistema em `MOS_ZIG` ou em `.tools/zig-*`. O `pick_zig` lê a magia do binário e descarta o que não serve ([dependencias-e-toolchain.md](dependencias-e-toolchain.md#como-o-build-escolhe-o-zig)) |
| O build parou num teste de host | O `build.sh` tem `set -euo pipefail` e roda os testes de host antes do kernel; um teste que falha derruba o build. Rode o teste sozinho ([testes.md](testes.md#rodar-um-teste-de-host-sozinho)) |
| `imagem sem o runtime arm64 completo (lista acima)` | O [tools/verificar-imagem-arm64.py](../../../tools/verificar-imagem-arm64.py) reprovou a árvore e o build falha de propósito. Essa conferência roda **depois** do `mkimg`, então o `build/mOS.img` já existe; o que falta nele é parte do runtime arm64. Não testei o boot de uma imagem nesse estado. Em 2026-12-13 isso aconteceu no Mac, num build em que o download do Swift 6.4.2 também tinha falhado ([etapas-do-build.md](etapas-do-build.md#tempos-medidos)) |
| `git diff` mostra `kernel/compat/libsystem_blob.S` mudado | Esperado: o build reescreve a linha do hash do libSystem ([contribuindo.md](contribuindo.md#a-linha-de-hash-do-libsystem_blobs)) |
| `qemu-mac: falta build/mOS.img` | O build não chegou à etapa da imagem; veja o fim da saída do build |
