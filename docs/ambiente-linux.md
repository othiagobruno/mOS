# Ambiente Linux (Ubuntu 26.04 no próprio R2544)

Roteiro do que foi preciso para o build completo, o build rápido e o harness rodarem no PC do Thiago
(Ryzen Embedded R2544, Ubuntu 26.04.1, kernel 7.0, gcc 15.2, glibc 2.42, QEMU 10.2). Medido em 15 dez. 2026.
O caminho do repositório tem espaço (`~/Área de trabalho/projetos/mos/mOS`); isso é suportado.

## Pacotes

```bash
sudo apt install build-essential clang lld qemu-system-x86 qemu-utils ovmf mtools python3 \
    libbz2-dev liblzma-dev zlib1g-dev libssl-dev libarchive-dev libarchive-tools libzstd-dev
```

- zig 0.17.1 em `~/.local/bin/zig` (tarball oficial `zig-x86_64-linux-0.17.1`), ou `MOS_ZIG`.
- `clang`: os testes de host de blocos (`-fblocks`), do `ext_vector_type` (libc_corpus4) e do libedit.
- Swift: não instalar à mão. O `tools/build.sh` chama o `tools/fetch-swift-toolchain.sh`, que baixa para `.tools/`
  o toolchain swift-6.4.2-RELEASE do Ubuntu 24.04 (roda no 26.04), o fonte 6.4.2 e os overlays 5.2.5 (~1,1 GB,
  SHA-256 conferido). O build cria um `swift-frontend` com `-Xcc -nostdlibinc` (`tools/swift-fe-linux.sh`) e exporta
  `SWIFTC`: sem isso o clang do Swift achava o `tgmath.h` da glibc e o módulo Darwin não compilava.
- KVM: o usuário precisa de leitura e escrita em `/dev/kvm` (aqui por ACL do logind). Sem isso o harness usa TCG.

## Comandos

Neste PC os comandos pesados vão com `mos-run` (teto de CPU e RAM do time, `Shared/mos-time/REGRAS.md`).

```bash
MOS_BUILD_COMPLETO=1 mos-run tools/build.sh --jobs 2 --out build/frentes/<frente>   # um por vez no time (lock)
mos-run tools/build-rapido.sh --out build/frentes/<frente>                          # só o kernel + imagem do harness
mos-run python3 tools/mosctl.py --nome <frente> snapshot
mos-run python3 tools/mosctl.py --nome <frente> boot
python3 tools/mosctl.py --nome <frente> parar
```

## O que mudou no repositório para o Linux

| Problema | Conserto |
|---|---|
| Espaço em "Área de trabalho" quebrava o `build.sh` (variáveis sem aspas) | o `build.sh` se reexecuta de um link sem espaço (`tools/raiz-sem-espaco.sh`, `~/.cache/mos-raiz/<hash>`) |
| `kheap_host`: o `mmap` do Linux dá endereço alto e o bitmap do PMM não cabia | o teste pede a faixa a partir de 1 GiB (`MAP_FIXED_NOREPLACE`) |
| glibc 2.42: `fsqrt` em `<math.h>`; `int64_t` long; `dn_expand` na libc; `-nan` | shims e testes ajustados (sound_host, `sys.h`, resolv_ns, fdn_pred) |
| `__error`, `funopen`, `_Block_copy`, `CC_SHA1_*`, `bootstrap_look_up` vinham da libSystem do macOS | stubs ou equivalentes da glibc/libcrypto só fora do `__APPLE__` |
| umask 002 do Ubuntu (arquivos 664) | `umask(022)` no teste do libarchive |
| `mirrors.edge.kernel.org` sem o git 2.56.1 | `tools/build-git.sh` tenta cdn, www e edge (mesmo SHA) |
| `-reexport_library` não existe no linker do zig | `libswiftDarwin` ligado com as dependências e `tools/macho-reexport.py` |
| Harness pedia o edk2 do Homebrew e `cp -c` | `qemu-mac.sh`/`mosctl.py` acham o OVMF do pacote, usam KVM e `cp --reflink=auto` |
| QEMU 10.2 recusa `savevm` com NVMe | fora do macOS o disco de troca do harness vai como `usb-storage` (`MOS_QEMU_DROP_BUS=nvme` volta) |
| O linker do zig cai (SIGSEGV) lendo dylib com reexport sem achar a reexportada | `zig_link` põe a pasta de cada `.dylib` no `-L`; o SwiftUI ganha `-L` do runtime e links `lib<Nome>.dylib` das reexportadas |
| Link que falhava deixava `.dylib` vazio ("NotLibStub" nos links seguintes) | `zig_link` apaga a saída quebrada também fora do macOS |
| Overlay do AppKit ligava na própria saída (`import AppKit`) | a saída sai da lista do `swift_rt` |
| Estimativa da imagem ignorava os links dos frameworks | `find -L`, 1 KiB por arquivo e nova tentativa com +50% |

## Medido aqui (KVM, 2 núcleos, 512 MiB)

- `build-rapido.sh`: 6 s com o cache quente (56 s na primeira vez, com o teto de 3 núcleos do `mos.slice`).
- `snapshot`: boot e calma 9,5 s, `savevm` 0,4 s. `boot` pelo snapshot: 0,47 s.
- `abrir Calculadora`, `janelas`, `captura` e `enviar` (3 MB pelo disco de troca em 0,4 s): ok.
- Boot frio com o disco de troca em NVMe: `nvme0` com MSI-X e 2 filas de E/S.
- Runtime Swift real: `build-libswift-real.sh` rc=0 em x86_64 e arm64.
- Build completo (`e8809791`, `--jobs 2`, teto de 3 núcleos): rc=0 em 95 min, sem aviso e sem link falho; Swift
  real em x86_64 e arm64 (Foundation, SwiftUI, Combine, overlays); `verificar-imagem-apps: ok`,
  `verificar-imagem-arm64: 178 biblioteca(s), 0 problema(s)`; imagem de ~944 MiB.
- Harness sobre essa imagem: snapshot (boot e calma 11,9 s), boot 0,62 s, abrir Notas ok.
