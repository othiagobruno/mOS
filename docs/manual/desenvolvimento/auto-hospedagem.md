# Auto-hospedagem

A meta é editar este repositório dentro de um mOS instalado, compilar o sistema lá mesmo, instalar o resultado e testá-lo sem depender de outro sistema operacional. O plano completo, com as seis fases, está em [docs/auto-hospedagem.md](../../auto-hospedagem.md). Esta página diz o que já foi medido, como repetir e o que mudou no repositório desde então.

## Por que é viável

O build inteiro usa um único compilador, o `zig cc` 0.17.1, com alvos `x86_64-uefi-msvc` (kernel), `x86_64-freestanding-none` (libSystem e programas) e `x86_64-macos` (frameworks, `/usr/bin`, testes). Ver [dependencias-e-toolchain.md](dependencias-e-toolchain.md).

O Zig publica uma versão `x86_64-macos`. Ela é um executável Mach-O ligado só ao libSystem, o tipo de binário que o mOS carrega. Fazer esse zig rodar dentro do mOS resolve a maior parte do caminho.

## Fase 1: o zig dentro do mOS (feita)

Registro de [docs/auto-hospedagem.md](../../auto-hospedagem.md), de 8 nov. 2026, em QEMU/WHPX com 3 GB e 4 CPUs. Dentro do mOS, o zig 0.17.1 para macOS gerou o libSystem (112 fontes mais a libunwind) e o kernel (164 fontes, na época) **byte a byte iguais** aos do Windows.

### Como repetir (Windows)

```powershell
.\build.ps1 -OutDir build-zig
.\tools\stage-zig.ps1 -OutDir build-zig [-DegrauMin N] [-Degrau N] [-RastrearZig]
.\run.ps1 -Headless -Image build-zig/mOS.img -Serial build-zig/serial.log -Memory 3072 -Port 4471 -Accel whpx
```

O [tools/stage-zig.ps1](../../../tools/stage-zig.ps1) faz o seguinte:

- **Parâmetros:** `-OutDir` (padrão `build-zig`), `-Zig` (padrão `.tools\macos-zig-dl\zig-x86_64-macos-0.17.1`), `-Degrau` (padrão 8), `-DegrauMin` (padrão 1), `-RastrearZig`, `-SizeMiB` (padrão 1024) e `-Bottles` (padrão `build\brew\shell`).
- **O zig:** vem de `https://ziglang.org/download/0.17.1/zig-x86_64-macos-0.17.1.tar.xz`, com o SHA-256 conferido, extraído à mão em `.tools\macos-zig-dl`. O nome da pasta não começa com `zig-` de propósito: assim o `pick_zig` e o `Resolve-MosZig` não o confundem com o compilador do host.
- **O que vai para a imagem:** o zig em `/usr/local/zig`, sem as libcs de outros sistemas (só a do Darwin fica), e o código do mOS que a escada compila em `/mos-src`.
- **Rastreio:** `-RastrearZig` cria o marcador `/Sistema/Biblioteca/rastrear-arquivos-zig`, e o kernel passa a registrar na serial as syscalls de escrita em arquivo dos processos `zig` ([kernel/proc/process.c](../../../kernel/proc/process.c)).
- **Kernel de referência:** o kernel do host é compilado com `-g0 -s '-Wl,/Brepro'`. Sem `/Brepro`, o link PE leva data, hora e o GUID do PDB, e dois links nunca dão o mesmo SHA-256. Nem o `build.ps1` nem o `build.sh` usam essas flags. Por isso o `BOOTX64.EFI` normal não serve para essa comparação.

O roteiro que roda no boot é [tools/testdata/zig-escada.sh](../../../tools/testdata/zig-escada.sh). Cada linha sai na serial com o prefixo `zig:`, no formato `degrau <n> (<nome>): inicio` e `... rc=<código> em <tempo>`. Quando um degrau falha, vem `parou no degrau <n>`.

| Degrau | O que faz | Tempo medido em 8 nov. 2026 |
|---|---|---|
| 1 | `zig version` | 2 a 7 s |
| 2 | hello para macOS, ligado e rodado | 150 a 250 s (inclui `compiler_rt` e `ubsan_rt` na primeira vez) |
| 3 | `libc.c` do libSystem | 3 a 11 s |
| 4 | libSystem inteiro, com libunwind | 37 a 62 s |
| 5 | kernel | 47 a 70 s |
| 6 | os objetos do libSystem, um a um, contra os do host | 85 a 96 s, nenhum diferente |
| 7 | base64 de um objeto | sem registro |
| 8 | "onde o conteúdo some" | sem registro |

Os degraus 7 e 8 existem no script, mas o documento antigo não os mede. Pela descrição, servem para diagnosticar o problema do `mmap MAP_SHARED`, já consertado.

### O que precisou ser consertado

Resumo da lista de [docs/auto-hospedagem.md](../../auto-hospedagem.md):

- **Kernel, `copy_user_vec`:** o spawn aceitava 384 argumentos, e o `zig clang -cc1` passa mais. O limite subiu para 4096.
- **Kernel, `rename`:** um fd aberto numa pasta renomeada dava `ENOENT`. Agora `rename_fix_fds` atualiza o caminho dos fds.
- **libSystem, `mmap` de arquivo `MAP_SHARED` com escrita:** era uma cópia sem volta, e o `msync` era stub. Agora o dado volta ao arquivo por `pwrite` no `msync` e no `munmap` (`shm_track`/`shm_flush`).
- **Funções que entraram:** `posix_spawn_file_actions_addfchdir_np`, `fetestexcept` e `malloc_zone_statistics`.

## Fases seguintes (planejadas)

| Fase | Conteúdo | Situação no repositório em 2026-12-13 |
|---|---|---|
| 2. Build sem PowerShell | um `build.sh` com o núcleo do build | **existe e vai além do plano**: [tools/build.sh](../../../tools/build.sh) faz o build completo no Linux e, por [tools/build-mac.sh](../../../tools/build-mac.sh), no macOS, incluindo libc++, ICU, SQLite, curl, git e o Swift. O critério de pronto da fase (mesmo `manifesto.txt` que o `build.ps1`, a menos da versão) não tem registro |
| 3. Imagem de desenvolvedor | um `tools/stage-dev.ps1` com bash, coreutils, git, zig, VS Code e Claude Code | o script **não existe** |
| 4. Instalar e testar o que foi compilado | atualizar a partir de uma pasta local, voltar ao kernel anterior, carregar um libSystem de desenvolvimento sem reiniciar | o comando `atualizar procurar <origem>` existe no Terminal do sistema ([kernel/apps/terminal.c](../../../kernel/apps/terminal.c)). Nem `EFI/mOS/anterior.efi` nem `/usr/lib/dev/libSystem.mos` aparecem no código |
| 5. Ferramentas de trabalho | Claude Code com sessão real, VS Code, `git push`, estabilidade | ver o estado dos apps em [../frameworks/estado-dos-apps.md](../frameworks/estado-dos-apps.md) |
| 6. Depois | toolchain Swift dentro do mOS; libc++, ICU e SQLite recompilados lá; testes de host rodando no mOS | sem registro |

A ordem que o documento antigo propõe continua valendo. A fase 2 pode avançar em qualquer host. A volta automática da fase 4 tem de existir antes de alguém usar o mOS como máquina principal: hoje um kernel que não boota só se recupera pelo pendrive.

## Divergências com o documento antigo

- **O `build.sh`:** [docs/auto-hospedagem.md](../../auto-hospedagem.md) recomenda criar um, "POSIX sh", para rodar no bash do mOS e no Git Bash. O [tools/build.sh](../../../tools/build.sh) já existe, é bash (`set -euo pipefail`, arrays) e foi escrito para Linux e macOS. Não há registro de ele rodar no Git Bash nem dentro do mOS.
- **O que só existe no Windows:** o documento diz que libc++, ICU, SQLite e os apps Swift ficam só no `build.ps1`. Hoje o `build.sh` compila libc++, ICU e SQLite (`tools/build-libcxx.sh`, `build-icu.sh`, `build-sqlite.sh`) e o runtime Swift real (`tools/build-libswift-real.sh`).
- **O tamanho do git:** o documento fala em cerca de 619 MiB de bottles. O `tools/build-git.sh` compila o git 2.56.1 do fonte, e o resultado é bem menor ([dependencias-e-toolchain.md](dependencias-e-toolchain.md)).
- **O `mkimg`:** a fase 2 pede para trocar o `-lbcrypt` por `arc4random_buf`/`getentropy` fora do Windows. O `build.sh` já compila o `mkimg` com o `cc` do host, sem `-lbcrypt`.
- **O `stage-dev.ps1`:** citado na fase 3, não existe.
