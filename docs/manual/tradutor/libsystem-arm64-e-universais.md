# libSystem arm64 e bibliotecas universais

[← índice](README.md)

Um processo arm64 traduzido é inteiro arm64 ([arquitetura.md](arquitetura.md#o-processo-inteiro-é-arm64)). Ele não
pode ligar com uma biblioteca que só tem fatia x86_64. Por isso a imagem do mOS leva:

- um **libSystem arm64** próprio (`/Sistema/Biblioteca/a64/libSystem.mos`), irmão do libSystem x86_64;
- o **runtime** `a64rt.mos` (x86_64) na mesma pasta;
- cada dylib e framework do sistema como **universal** (x86_64 + arm64); o carregador do kernel escolhe a fatia.

```mermaid
flowchart LR
    subgraph build["tools/build.sh"]
      A["userland/a64 + userland/a64rt"] -- "zig cc x86_64-freestanding,<br/>image-base 0x400041000000" --> RT["a64rt.mos"]
      L["userland/libsystem + compiler-rt + libunwind<br/>+ libm do musl + mídia"] -- "build-libsystem-arm64.sh<br/>(arm64-apple-macos11-elf)" --> LS["libSystem-arm64.mos"]
      X["dylibs x86_64<br/>(libc++, libz, sqlite, curl, ICU, expat, libxml2)"] --> LP["lipo-mos.py -o"]
      Y["as mesmas com MOS_ARCH=arm64"] --> LP
      FW["frameworks e Swift arm64<br/>(build/swift/objc-arm64/dylib)"] -- "lipo-mos.py --arvore" --> ESP
      LP --> ESP["ESP: /usr/lib, /Sistema/..."]
      RT --> ESP
      LS --> ESP
      ESP --> IMG["mkimg: mOS.img"]
      IMG --> V["verificar-imagem-arm64.py<br/>(falha = build sai 1)"]
    end
    subgraph kernel["kernel/compat/macho.c"]
      PS["pick_slice: fatia da<br/>arquitetura do processo"]
    end
    ESP -. "em tempo de execução" .-> PS
```

## O libSystem arm64

[tools/build-libsystem-arm64.sh](../../../tools/build-libsystem-arm64.sh) (179 linhas; a versão PowerShell é
`tools/build-libsystem-arm64.ps1`) gera `build/libSystem-arm64.mos`.

| Passo | Detalhe |
|---|---|
| Fontes | Todos os `.c` e `.S` de `userland/libsystem`, menos as versões x86 do asm (`objc_msg.S`, `objc_tramp.S`, `sigjmp.S`, `start.S`, `tlv.S`) e o Swift escrito à mão para x86 (`X86_SWIFTCC`); mais SQLite (com shim), `audiodec.c`, libcompression, lz4, lzfse, xz/liblzma, brotli |
| Compilação | `zig clang --target=arm64-apple-macos11-elf -mcpu=apple-m1 -O2 -fPIC -ffixed-x18 -fsigned-char -funwind-tables -ffreestanding`, em paralelo (padrão 2 jobs, regra de RAM do time). Nomes de `.o` repetidos são erro |
| compiler-rt | `compiler_rt.zig` do zig para `aarch64-macos.11.0`, recompilado com o triplo ELF; símbolos hidden viram default |
| libunwind | A do zig (`libunwind.cpp`, `UnwindLevel1*.c`, `UnwindRegisters*.S`) |
| libm e mídia | `tools/build-libm-musl.sh` e `tools/build-midia.sh`, na versão `aarch64` |
| Ligação | `zig ld.lld -m aarch64elf -pie --no-dynamic-linker -e cx_start -z max-page-size=0x4000` |
| Pós-processo | Símbolos fracos viram GLOBAL (o carregador só indexa GLOBAL); o deslocamento e o tamanho do `.eh_frame` são gravados no marcador `cx_ls_ehframe` |
| Conferência | Só `R_AARCH64_RELATIVE` e 0 símbolos indefinidos fortes (fracos indefinidos valem 0). **Só roda se `llvm-readobj` e `llvm-nm` estão no PATH**; sem eles o passo é pulado sem aviso |

O resultado tem o mesmo formato do libSystem x86_64 (ELF64 static-pie ligado em 0, só relocações RELATIVE, entrada
`cx_start`), com `e_machine = EM_AARCH64`. O kernel o mapeia em `LIBSYSTEM_BASE` antes do executável. A ABI está em
[abi-arm64-da-apple.md](abi-arm64-da-apple.md).

O código arm64 específico fica atrás de `#if defined(__aarch64__)`: `darwin_arm64.c` (sysctl de hardware arm64, ver
[cobertura-da-isa.md](cobertura-da-isa.md)), `extra.c` (TSD em `TPIDRRO_EL0`), `sys.h` (syscalls por `svc #0x4d4f`),
`a64page.h` (página de 16 KiB, ver [memoria-e-pagina-16k.md](memoria-e-pagina-16k.md)) e os `*_arm64.S`.

## O runtime `a64rt.mos`

Em [tools/build.sh](../../../tools/build.sh), linhas 586–597: todos os `.c` e `.S` de `userland/a64` e `userland/a64rt`
com `zig cc -target x86_64-freestanding-none -O2 -nostdlib -static -fpie -mcx16 -DA64_RUNTIME_MOS -DA64_HAVE_JIT`,
`--image-base=0x400041000000` e entrada `_start`. Vai para `/Sistema/Biblioteca/a64/a64rt.mos`, junto com o
`libSystem.mos` arm64.

## Universais: `tools/lipo-mos.py`

[tools/lipo-mos.py](../../../tools/lipo-mos.py) é o `lipo` do mOS (há também `tools/lipo-mos.ps1` com o mesmo formato).

| Uso | O que faz |
|---|---|
| `lipo-mos.py -o saída entrada1 entrada2 ...` | Cria o universal; entradas finas ou universais; fatia repetida é erro |
| `--info arquivo` | Lista as fatias |
| `--archs arquivo` | Só os nomes |
| `--thin arm64 -o saída arquivo` | Extrai uma fatia |
| `--arvore <raiz> <árvore-arm64>` | Cada Mach-O da árvore arm64 entra como fatia no arquivo de mesmo caminho em `<raiz>`, que precisa existir e ser Mach-O |

Alinhamento das fatias: 2^14 para arm64 (página de 16 KiB) e 2^12 para x86_64, como o lipo da Apple. O subtipo 2 de
arm64 é reconhecido como `arm64e`.

### O que o `build.sh` junta

Linhas 851–924:

- `/usr/lib`: `libc++.1.dylib`, `libz.1.dylib`, `libsqlite3.dylib`, `libcurl.4.dylib`, `libicucore.A.dylib` e, se
  existirem, `libexpat.1.dylib` e `libxml2.2.dylib`. A fatia arm64 sai do mesmo script com `MOS_ARCH=arm64`.
- Frameworks do mOS, runtime Swift, overlays, Foundation Swift, Combine, SwiftUI.framework, UIKit do Catalyst,
  JavaScriptCore e CoreImage compilados com `MOS_ARCH=arm64` em `build/swift/objc-arm64/dylib` e unidos com `--arvore`.
  Cada etapa que falha só imprime um aviso; quem pega o que faltou é o verificador.
- `libswift*.dylib` sem nenhum símbolo exportado (existem só para o `LC_LOAD_DYLIB` achar o arquivo) ganham uma fatia
  arm64 vazia com o mesmo `install_name`.

## Escolha da fatia no kernel

`pick_slice` e `choose_arch` em [kernel/compat/macho.c](../../../kernel/compat/macho.c):

- o processo é x86_64 sempre que o executável tem fatia x86_64;
- é arm64 se só há arm64/arm64e, ou se `MOS_ARCH=arm64` está no ambiente, ou se existe
  `/Sistema/Biblioteca/a64/preferir-arm64`;
- para cada dylib, a fatia escolhida é a da arquitetura do processo. Entre arm64 e arm64e, `pick_slice` fica com a
  última que casa, sem preferir uma à outra (ponto aberto, registrado no README);
- fixups encadeados de arm64e são aplicados com o PAC autenticado tirado (o tradutor executa PAC como identidade).

## Verificação da imagem: `tools/verificar-imagem-arm64.py`

[tools/verificar-imagem-arm64.py](../../../tools/verificar-imagem-arm64.py) confere, sem QEMU:

1. `/Sistema/Biblioteca/a64/a64rt.mos` é ELF x86_64 e `/Sistema/Biblioteca/a64/libSystem.mos` é ELF AArch64;
2. toda biblioteca Mach-O (`MH_DYLIB`, `MH_BUNDLE`) fora de `/Aplicativos` e `/Users` tem fatia arm64 (executáveis não
   entram: um executável só x86_64 roda como processo x86_64);
3. cada `LC_LOAD_DYLIB` não fraco da fatia arm64 resolve, ou para um nome do libSystem (a lista `libsystem_dylib_ok`
   é lida do próprio `macho.c`) ou para um arquivo da ESP que também tem fatia arm64.

`--relatorio` só lista e sai 0. No `build.sh` o verificador roda **depois** do `mkimg` (linha 924): se falhar, o build
sai com 1, mas o `mOS.img` já foi escrito.

### Teste das duas ferramentas

[tools/arm64-imagem-teste.sh](../../../tools/arm64-imagem-teste.sh) compila dylibs Mach-O reais com o zig (x86_64 e
aarch64), junta com o `lipo-mos.py`, monta uma ESP mínima e confere que o verificador acusa exatamente o que falta.

**Rodei** em 2026-12-13, no macOS 27.2 (Apple M5 Max), zig 0.17.1, GNU bash 5.3. Usei uma cópia do script em
`/private/tmp/claude-501/s/964979236529/scratchpad/tradutor/arm64-imagem-teste.sh`, mudando só `ROOT` e o diretório
temporário (o original usa `mktemp -d /tmp/...`). Resultado: 14 verificações `ok`, `arm64-imagem-teste: tudo ok`,
código de saída 0. O [runtime-arm64-plano.md](../../runtime-arm64-plano.md) registra 11 verificações; o script
faz 14 hoje.
