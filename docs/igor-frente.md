# Frente 20 — integração, compatibilidade e release (Igor)

Dono: Igor (`igor`, `TIME.md`). Este arquivo é o plano e o estado honesto da frente. Atualizado a cada PR.

## Escopo

1. Corpus de apps (`tools/corpus`) ampliado de 61 para os **300** apps de macOS fora da App Store mais usados.
2. Relatório de lacunas por app e por dono, e repasse de cada lista ao dono da frente.
3. Instalador do mOS no SSD do Thiago em **dual boot** com o Ubuntu, sem apagar o Ubuntu.
4. Imagem final e acompanhamento da fila do build final (`build-final.sh`).

## Levantamento (15 nov. 2026)

| Item | Estado encontrado | O que faltava |
|---|---|---|
| Corpus | 61 apps escolhidos à mão; harness exigia `tools/build.sh` para ter o libSystem; `.pkg` recusado; só x86_64; 7z do sistema obrigatório (o Ubuntu daqui não tem) | ranking real de uso, `.pkg`, apps só-arm64, casks `no_check`, medir sem rodar o build, apagar o binário depois de medir (o disco tem ~40 GB livres) |
| Lacunas | `docs/compat-gaps.md` por símbolo e framework | nenhum mapa símbolo → dono; nenhum repasse |
| Disco do Thiago | `sda` 256 GB: `sda1` ESP FAT32 1 GiB (6 MiB usados), `sda2` ext4 237 GiB com o Ubuntu montado em `/`; **sem espaço livre** na GPT; Secure Boot desligado; NVRAM `0000 Ubuntu`, `0002`, `0001` | o instalador do mOS só aceitava disco inteiro, partição dedicada ou espaço livre: nenhum serve sem apagar ou encolher o Ubuntu |
| Atualização | `kernel/fs/update.c` trocava sempre `\EFI\BOOT\BOOTX64.EFI` | numa ESP compartilhada esse arquivo é o shim do Ubuntu: a atualização do mOS o sobrescreveria |

## Decisões

- **Ranking**: instalações de 365 dias do Homebrew Cask (`formulae.brew.sh`). Todo cask é distribuído fora da Mac App Store.
  Entram casks com artefato `app` ou `pkg`; deprecados e variantes `nome@canal` ficam de fora. URL Intel quando existe.
  Licença: não declarada no cask; o binário só é baixado para medir e não é redistribuído.
- **Dual boot sem encolher o ext4**: o mOS vai para a ESP que já existe (`\mOS\` e `\EFI\mOS\BOOTX64.EFI`). Encolher o `sda2`
  exigiria desmontar a raiz do Ubuntu (live USB) e é o único passo com risco real ao Ubuntu; fica fora.
  Limite: o sistema e os dados do mOS dividem ~1 GiB. Quando faltar espaço, a opção é uma partição de dados criada pelo
  Thiago com o Ubuntu desligado; o instalador do mOS já sabe usar espaço livre (`INST_NEWPART`).
- **Entrada de boot pelo Ubuntu**: `efibootmgr` (entrada no fim da BootOrder; o Ubuntu continua padrão) e GRUB
  (`/etc/grub.d/42_mos`). O kernel do mOS não chama os runtime services da UEFI, então não cria a entrada sozinho.

## Entregas e testes

| Entrega | Onde | Teste | Resultado |
|---|---|---|---|
| Manifesto com 300 apps | `tools/corpus/gerar-manifesto.py`, `manifest.json` | 300 ids únicos, 13 sem hash (fixados na medição) | ok |
| Medir sem build, `.pkg`, arm64, hash fixado, binário apagado | `tools/corpus/harness.py scan --lib ... --limpar --fixar` | `harness.py hosttest` | ok |
| Varredura um app por vez na trava de RAM | `tools/corpus/varrer-tudo.sh` | em andamento | ver `docs/lacunas-por-dono.md` |
| Lacunas por dono | `harness.py donos` → `docs/lacunas-por-dono.md`, `docs/lacunas/<dono>.md` | `hosttest donos` (mapa de frentes) | ok; números saem da varredura |
| Caminho do carregador EFI | `kernel/fs/loaderpath.c`, `origin_loader_path()`, `boot_info_t.loader_fp` | `tools/loaderpath_host.c` 13/13 | ok no host; boot não rodou (build proibido até o fim) |
| Atualização troca o carregador certo | `kernel/fs/update.c` | `clang -fsyntax-only` | sintaxe ok; sem VM |
| Instalador dual boot (Ubuntu) | `tools/instalar-dual-boot.py`, doc `docs/dual-boot.md` | `tools/instalar-dual-boot-teste.sh` 23/23 (ESP simulada, stubs de efibootmgr/GRUB, imagem real do mkimg lida pelo mtools sem root) | ok no host; **nada gravado no disco do Thiago** |
| Nomes longos da imagem em UTF-16 | `tools/mkimg.c` (`name_utf16`) | `tools/mkimg-nomes-teste.sh` 13/13 (antes 4/13) | ok |

## Pendências gerais do libSystem (13 dez. 2026, branch `claude/pend-igor`)

As lacunas de `docs/lacunas/igor.md` são de 17 nov. 2026. Elas foram conferidas uma a uma contra os exports do
`build/libSystem.mos` de referência. A maior parte dos símbolos de framework da Apple que o arquivo lista já é
exportada. O resto do arquivo vem de frameworks privados dos próprios apps (OfficeArt, `mso*`, Qt3D). Esses não são
lacunas do mOS.

| Entrega | Onde | Teste | Resultado |
|---|---|---|---|
| O carregador aceita os frameworks e as `/usr/lib/*.dylib` que o libSystem já implementa. Antes recusava o processo com "requer X" | `kernel/compat/macho.c` (`fw_corpus`, `usrlib`), espelho em `tools/machocheck.c` | `macho.c` compilado com as flags do kernel e do teste de host; `machocheck` nos binários x86_64 de `/usr/bin` do host (less, top, bc, nano, vim) | compila. Os `libncurses.5.4` (51/0 ausentes) e `libpanel` (7/0) resolvem. O `libedit` nativo (`el_*`, `history*`) ainda falta |
| DataDetectorsCore: links, e-mails e telefones | `userland/libsystem/datadetectors.c` | `tools/datadetectors_hosttest.c`, no host macOS | 35/35. Endereço, data e evento não são detectados |
| FontServices: faces de sfnt/OTTO/ttcf com checagem de limites | `userland/libsystem/fontservices.c` | `tools/fontservices_hosttest.c` com Inter, Noto Sans JP e uma ttcf montada no teste | 18/18. WOFF/WOFF2 dão array vazio |
| MobileDevice | `userland/libsystem/mobiledevice.c` | só compilação (x86_64 e arm64) | **stub honesto**: sem usbmuxd, nenhum aparelho aparece. A assinatura de notificação dá sucesso e o callback nunca vem |
| `MDLVertexAttribute*`, `APSEnvironment*`, `NSFileProviderInitialPageSortedBy*` | `modelio_consts_sdk.c`, `applepush.c`, `fileprovider.c` | só compilação | são constantes com os valores do macOS. As páginas do FileProvider são NSData estáticos com bytes próprios do mOS |
| `getservent`/`getservbyname`/`getservbyport` | `posixmore.c` (os stubs de `vscode_libc.c` saíram) | trecho extraído e comparado com o `getservbyname` do macOS para 13 serviços | ok, 65 entradas |
| utmpx: `BOOT_TIME` e `USER_PROCESS` do console, `getutxid`, `getutxline`, `pututxline` (EPERM) | `posixmore.c` | trecho extraído, com os offsets e o `sizeof` comparados com o `<utmpx.h>` do macOS | ok. O wtmp continua vazio |
| `_objc_msgForward_stret` encaminha. Antes zerava 32 bytes | `objc_forward.S`, `objc_forward.c` | caso novo em `tools/nsexc_forward_hosttest.c`, ramo x86_64 | compila e liga com `clang -arch x86_64`. **Não executado**: o Rosetta deste Mac travou até num hello world. Roda no `tools/build.sh` do Linux |

Nenhum item acima rodou na VM, e o build completo não foi feito.

### libedit nativo (14 dez. 2026, commit `a4c145bd`)

| Entrega | Onde | Teste | Resultado |
|---|---|---|---|
| API nativa do libedit: `history*` (todas as operações `H_*` menos `H_FUNC`, com `H_LOAD`/`H_SAVE` no formato `_HiStOrY_V2_` com `vis`), `tok_*` (aspas, barra e `cc`/`co` no cursor), `el_*` (`el_init`, `el_gets`, `el_getc`, `el_push`, `el_set`, `el_get`, `el_parse`, `el_source`, `el_line`, `el_insertstr`, `el_deletestr`, `el_resize`, `el_end`...), as variantes largas (`*_w*`) e `_el_fn_complete` | `userland/libsystem/libedit_mos.c` | `tools/libedit_hosttest.sh` (no `tools/build.sh`): o mesmo programa roda contra o `-ledit` do macOS 26 (oráculo) e contra o arquivo do mOS com `-DMOS_HOST_TEST` | as duas saídas são iguais, 223/223 linhas (`tools/libedit_hosttest.esperado`), também com `-fsanitize=address,undefined` e com `CC=gcc`. Compila freestanding x86_64 e arm64 com `-Wall -Wextra` |
| Cobertura de imports | — | `nm` dos binários de `/usr/bin` e `/usr/sbin` do host que ligam `libedit.3.dylib` (bc, dc, sqlite3, dscl, tftp, units, scutil, nslookup, nsupdate, klist, kadmin, osascript e outros) e do `readline.cpython-39/314-darwin.so` do Python | todos os símbolos que eles importam existem em `libedit_mos.o` + `readline_mos.o` |

O que não é igual ao macOS, de propósito ou por falta: o editor é de linha simples. Não há teclas de edição (setas,
`^R`, `bind` só devolve 0), nem `H_FUNC`. Fora de um tty, ou em `EL_UNBUFFERED`, o `el_gets` lê com `read(2)` sem
prompt, como o libedit faz. O `history size N` do `el_parse` aplica o tamanho; o libedit do macOS 26 devolve 1 e não
muda nada, por isso o caso saiu do teste. Faltam 24 exports do readline do `.tbd` (`history_expand`,
`history_tokenize`, `tilde_expand`, `rl_getc_function`, `rl_read_key`...), que nenhum dos binários medidos importa.
**Não executado**: VM, build completo e `machocheck` contra um `libSystem.mos` novo.

## Falta

- Terminar a varredura dos 300 (a trava pesada é compartilhada; um app por vez) e refazer as que falharam.
- Mandar a cada dono a lista dele (`docs/lacunas/<dono>.md`).
- Build final pela fila, uma vez, com a frente pronta; depois a simulação do instalador contra o `build/mOS.img` real e,
  só com a confirmação do Thiago, a gravação na ESP.
- libSystem: edição de linha interativa no `el_gets` (teclas, `bind`, `H_FUNC`) e os 24 exports do readline que
  ainda faltam (`history_expand`, `tilde_expand`...). A API nativa do libedit entrou em 14 dez. (acima).
- libSystem: `sync()` continua vazio. O kernel não tem um flush global exposto ao processo.
