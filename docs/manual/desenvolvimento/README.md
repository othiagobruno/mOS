# Desenvolvimento: compilar, rodar, testar e depurar

Esta parte do manual trata do trabalho no repositório: montar o `mOS.img` a partir do fonte, subir a imagem no QEMU ou num PC, rodar os testes, ler o log quando algo falha e mandar a mudança de volta. Os comandos foram copiados dos scripts. Quando um resultado é citado, a página diz onde e quando ele foi medido.

## Páginas

| Página | Conteúdo |
|---|---|
| [primeiros-passos.md](primeiros-passos.md) | pré-requisitos por plataforma (macOS, Linux, Windows), clone, primeiro build, primeiro boot, assistente de configuração e problemas comuns |
| [etapas-do-build.md](etapas-do-build.md) | as 23 etapas do `tools/build.sh` na ordem e o que cada uma deixa em `build/` e `build/esp/`; `build-mac.sh`, `zig-link.sh`, `build.ps1`, `build-apps-img.sh`, `stage-image.sh`; tempos e avisos de um build de 2026-12-13 |
| [dependencias-e-toolchain.md](dependencias-e-toolchain.md) | Zig 0.17.1, Swift 6.4.2, `.tools/`, as bibliotecas compiladas do fonte (libc++, zlib, SQLite, curl e mbedTLS, ICU, expat, libxml2, git, mídia), `userland/third_party` e as variáveis de ambiente |
| [rodar-no-qemu.md](rodar-no-qemu.md) | `tools/qemu-mac.sh`, OVMF, `apps.img`, `MOS_QEMU_EXTRA`, imagem de teste sem o assistente, controle por QMP (`screendump`, mouse, teclado ABNT2), `run.ps1`, `qemu-test.ps1`, `qmp-passos.ps1` |
| [gravar-e-instalar-no-pc.md](gravar-e-instalar-no-pc.md) | gravar o pendrive, firmware UEFI, `tools/instalar-dual-boot.py` ao lado do Ubuntu e o teste dele |
| [testes.md](testes.md) | os níveis de teste: testes de host, autoteste na VM, testes de unidade do kernel (`-DMOS_UNIT_TESTS`), `machocheck`, `machotest` e os harnesses `tools/test-*.sh` |
| [catalogo-de-testes-de-host.md](catalogo-de-testes-de-host.md) | os 383 arquivos de teste de host em 23 grupos por área, com o que cada um testa, quem o roda e o comando de cada grupo |
| [depuracao.md](depuracao.md) | log serial e `kprintf`, pânico e tradução de `RIP-base`, falha de processo, xtrace, tracepoints, chaves de diagnóstico, log de boot no disco, GDB/LLDB |
| [auto-hospedagem.md](auto-hospedagem.md) | compilar o mOS dentro do mOS: a fase 1 (zig dentro da VM, saída byte a byte igual) e o estado das fases seguintes |
| [contribuindo.md](contribuindo.md) | commits, branches, a reescrita do histórico em 2026-12-13, o que não commitar, a linha de hash do `libsystem_blob.S`, regras de conteúdo, checklist do PR |

## Caminho mínimo

No macOS (Apple silicon ou Intel):

```sh
brew install zig coreutils findutils gnu-sed gnu-tar qemu python
tools/build-mac.sh          # build completo; os testes de host rodam antes do kernel
tools/qemu-mac.sh           # sobe build/mOS.img; serial em build/mOS.serial.log
```

No Linux, `tools/build.sh` e o QEMU com OVMF. No Windows, `.\build.ps1 -Run`. Os detalhes e o que falta instalar estão em [primeiros-passos.md](primeiros-passos.md).

## Divergências encontradas

Pontos em que um documento antigo contradiz o script ou o código. As páginas desta pasta seguem o script.

1. **Qual é o fluxo completo.** O [README.md](../../../README.md) diz que "o fluxo que gera a imagem completa é o do Windows" e que o `tools/build.sh` "segue a mesma ordem do `build.ps1`". Hoje a ordem é outra ([etapas-do-build.md](etapas-do-build.md#o-buildps1-do-windows)), e o `build.sh` faz mais que o `build.ps1`: roda os testes de host, compila o git e baixa e compila o runtime Swift real.
2. **O compositor no `build.sh`.** O README diz que o `build.sh` roda o teste do compositor (`tools/compositor_bench_host.c`). No Mac arm64 (`MOS_HOST_MAC=1`) ele é pulado, junto com vários outros ([testes.md](testes.md#o-que-o-buildsh-pula-no-macos)).
3. **[docs/testes-linux.md](../../testes-linux.md).** Pede "Zig 0.14 ou mais novo", e o build pede 0.17.1. Diz também que o `patch-ehframe` é só PowerShell, mas hoje existe [tools/patch-ehframe.py](../../../tools/patch-ehframe.py), que o `build.sh` chama logo depois de ligar o `libSystem.mos`.
4. **Rede no build.** O item 7 de [docs/kernel-auditoria.md](../../kernel-auditoria.md) diz que o `build.sh` baixa o `Claude.zip` e para sem rede. Isso não vale mais: os apps de terceiros saíram para o `tools/build-apps-img.sh`. O `build.sh` continua precisando de rede no primeiro build, para os fontes das dependências e o Swift.
5. **[docs/auto-hospedagem.md](../../auto-hospedagem.md).** Pede para criar um `build.sh` POSIX, que já existe (em bash). Diz que libc++, ICU e SQLite ficam só no Windows, mas o `build.sh` os compila. Estima o git em cerca de 619 MiB de bottles, e o `build-git.sh` compila o git do fonte em 5,0 MiB. Cita o `tools/stage-dev.ps1`, que não existe ([auto-hospedagem.md](auto-hospedagem.md#divergências-com-o-documento-antigo)).
6. **Placar do teste do instalador.** `tools/instalar-dual-boot-teste.sh` aparece com 29/29 em [docs/instalar-no-pc.md](../../instalar-no-pc.md) e com 23/23 em [docs/dual-boot.md](../../dual-boot.md). No Mac, em 2026-12-13, deu `26/29 ok`: as 3 falhas são da parte "imagem do mkimg", por falta do mtools ([gravar-e-instalar-no-pc.md](gravar-e-instalar-no-pc.md)).
7. **Onde o `machotest` roda.** O README chama o `tools/machotest.c` de "harness Windows (`ExitProcess`)". O código também tem um caminho para Linux x86_64 (seccomp + SIGSYS, `#ifdef __linux__`), e os `tools/test-*.sh` o usam no Linux. O que ele não faz é rodar em Mac arm64 ([testes.md](testes.md#machotest)).
8. **Comando do `machotest` no Windows.** O comando de [docs/porte-vscode.md](../../porte-vscode.md) não lista os `host_*.c` que o comando do Linux inclui. Não verifiquei se o do Windows ainda liga.
9. **Pré-requisitos do Mac.** O [CLAUDE.md](../../../CLAUDE.md) não lista o `xz` nem o LLVM completo. O `build-mac.sh` não confere o `xz`, que o download do Swift usa. O LLVM do Homebrew só é preciso para o `llvm-symbolizer` ([depuracao.md](depuracao.md#traduzir-rip-base-em-função)).
10. **Convenção de commit.** O CLAUDE.md pede `área: o que mudou` em minúsculas e em português. Os commits mais recentes estão em inglês, e vários usam área com maiúscula ([contribuindo.md](contribuindo.md#idioma-e-mensagens-de-commit)).
11. **Comentário do `libsystem_blob.S`.** Diz que o libSystem é "compilado por tools/build-libsystem.ps1". No Mac e no Linux quem compila é o `tools/build.sh`. Os dois scripts gravam o hash com caixa diferente ([contribuindo.md](contribuindo.md#a-linha-de-hash-do-libsystem_blobs)).
12. **Tamanhos em [docs/staging-linux.md](../../staging-linux.md).** Registram um EFI de 11 MiB e uma imagem de 128 MiB. Em 2026-12-13, o `BOOTX64.EFI` tinha 26,6 MB e o `mOS.img` do build completo no Mac, 208 MiB. O registro antigo é datado e não está errado para a época.
13. **O PDB.** O `build.ps1` apaga o `BOOTX64.pdb`, e o `build.sh` o mantém. Só no Mac ou no Linux dá para traduzir um `RIP-base` direto do build normal. No Windows é preciso o `tools/kernel-map.ps1` ([depuracao.md](depuracao.md#traduzir-rip-base-em-função)).
14. **Um build "OK" que falha.** O `build.sh` imprime `OK: .../mOS.img` antes das duas conferências da imagem. Em 2026-12-13, no Mac, o `verificar-imagem-arm64.py` reprovou a imagem depois desse `OK`, e o script saiu com código 1 ([etapas-do-build.md](etapas-do-build.md#tempos-medidos)). Nenhum documento antigo avisa disso.
