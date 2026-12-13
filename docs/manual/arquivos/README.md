# Arquivos, armazenamento lógico, instalação e sistema base

Esta área cobre tudo o que fica entre o driver de disco e o processo: a árvore de arquivos do kernel (VFS), os sistemas de
arquivos, o page cache, a hierarquia `/Sistema` + `/Users`, os volumes de `/Volumes`, o Live e a instalação, as contas e
o Keychain, a atualização, a imagem gerada pelo `mkimg` e os serviços que o `launchd` do mOS sobe.

Os drivers de disco (AHCI, NVMe, USB) e a política de escrita no nível do hardware estão em
[../drivers/armazenamento.md](../drivers/armazenamento.md). O boot UEFI e a cópia de `\mOS\` para a RAM estão em
[../nucleo/boot.md](../nucleo/boot.md).

**Quem só quer gravar o pendrive e instalar:** comece por [live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md),
Parte 1.

## Páginas

| Página | O que cobre |
|---|---|
| [vfs.md](vfs.md) | A árvore de `vnode_t`, camadas, sob demanda, links, xattrs, ACL, `SYS_FSMETA`, `.vfsmeta`, FSEvents |
| [sistemas-de-arquivos.md](sistemas-de-arquivos.md) | FAT, HFS+ (com escrita e journal), APFS (só leitura), `.dmg`, GPT/APM/MBR, `partscan` |
| [page-cache.md](page-cache.md) | Cache de 1 MiB por disco físico, readahead, writeback, despejo, AIO |
| [hierarquia-do-sistema.md](hierarquia-do-sistema.md) | `/Sistema`, `/System`, `/usr`, `/etc`, `/Users`, de onde vem cada parte, o que persiste, o que o payload aceita |
| [launch-services.md](launch-services.md) | Banco de tipos e apps, abrir, quarentena, aviso de app baixado, bookmarks |
| [volumes-externos.md](volumes-externos.md) | `/Volumes`, consentimento de escrita por volume, ejetar, `.dmg` gravável, `hdiutil`, `apps.img` |
| [live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md) | Gravar o pendrive, modos, instalar, dual boot; estados, origem confiável, `persist`, instalador, primeiro boot |
| [contas-e-seguranca.md](contas-e-seguranca.md) | Contas e PBKDF2, uid 501, Keychain, assinatura, Authorization, preferências, limites |
| [atualizacao.md](atualizacao.md) | Pacote assinado (SHA-256 + Ed25519), fluxo, queda de energia, servidor, chave versionada |
| [imagem-mkimg.md](imagem-mkimg.md) | Uso, leiaute GPT/FAT32, manifesto, overlays, como o build chama |
| [servicos-de-userland.md](servicos-de-userland.md) | `launchd` (`init.c`), `.servico` e plist, `KeepAlive`, itens de início, `notifyd`, `logd`, `configd` |

## Mapa do código

| Caminho | Papel |
|---|---|
| [kernel/lib/vfs.c](../../../kernel/lib/vfs.c), [vfs.h](../../../kernel/include/vfs.h) | VFS em RAM |
| [kernel/lib/vfsmeta.c](../../../kernel/lib/vfsmeta.c), [vfsperm.c](../../../kernel/lib/vfsperm.c), [vfsops.c](../../../kernel/lib/vfsops.c), [vfsevents.c](../../../kernel/lib/vfsevents.c) | xattrs, permissões e ACL, operações do macOS, FSEvents |
| [kernel/fs/persist.c](../../../kernel/fs/persist.c) | volume do sistema: carga, estados, gravação, `.vfsmeta`, `kernel.log` |
| [kernel/fs/origin.c](../../../kernel/fs/origin.c), [loaderpath.c](../../../kernel/fs/loaderpath.c) | de que partição o sistema subiu; caminho do carregador |
| [kernel/fs/vfs_bridge.c](../../../kernel/fs/vfs_bridge.c), [dfs.c](../../../kernel/fs/dfs.c) | volumes em `/Volumes`, consentimento, imagens |
| [kernel/fs/fat.c](../../../kernel/fs/fat.c), [hfsplus.c](../../../kernel/fs/hfsplus.c), [hfsplus_wr.c](../../../kernel/fs/hfsplus_wr.c), [apfs.c](../../../kernel/fs/apfs.c), [dmg.c](../../../kernel/fs/dmg.c) | sistemas de arquivos e imagens |
| [kernel/fs/gpt.c](../../../kernel/fs/gpt.c), [partscan.c](../../../kernel/fs/partscan.c) | escrita e leitura crítica de tabelas de partição |
| [kernel/fs/pcache.c](../../../kernel/fs/pcache.c) | page cache e AIO |
| [kernel/fs/bootlog.c](../../../kernel/fs/bootlog.c) | log de boot em `\EFI\mOS\boot.log` |
| [kernel/fs/install.c](../../../kernel/fs/install.c), [kernel/ui/setup.c](../../../kernel/ui/setup.c) | instalador e assistente |
| [kernel/fs/update.c](../../../kernel/fs/update.c) | atualização |
| [kernel/lib/account.c](../../../kernel/lib/account.c), [kernel/proc/cred.c](../../../kernel/proc/cred.c) | contas, credenciais de processo |
| [kernel/compat/launchsvc.c](../../../kernel/compat/launchsvc.c), [gatekeeper.c](../../../kernel/compat/gatekeeper.c), [bundlereg.c](../../../kernel/compat/bundlereg.c) | Launch Services, aviso de app baixado, XPC de bundles |
| [userland/libsystem/security.c](../../../userland/libsystem/security.c), [quarantine.c](../../../userland/libsystem/quarantine.c), [bookmark.c](../../../userland/libsystem/bookmark.c) | Keychain, quarentena, bookmarks |
| [userland/init.c](../../../userland/init.c), [notifyd.c](../../../userland/notifyd.c), [logd.c](../../../userland/logd.c), [configd.c](../../../userland/configd.c) | launchd e daemons |
| [tools/mkimg.c](../../../tools/mkimg.c), [tools/build.sh](../../../tools/build.sh) | imagem e montagem do `build/esp` |
| [root/mOS/](../../../root/mOS/), [root-live/mOS/](../../../root-live/mOS/) | arquivos fixos do sistema; exemplos da sessão Live |

## Estado em uma tabela

| Recurso | Estado | Teste ou registro que cobre (resultados em "Testes da área") |
|---|---|---|
| VFS, xattrs, ACL, flags, `renamex`, `clonefile`, FSEvents | implementado | host (`vfsmeta_test`, 147/0 nesta revisão) |
| FAT leitura e escrita, `fat_replace` | implementado | `updimg trocar`, `voltest` (host); o volume do sistema em todo boot no QEMU |
| HFS+ leitura e escrita com journal | implementado | `voltest`, `hfsxattr_test.sh` (host; não rodados nesta revisão) |
| APFS | **só leitura**; volumes cifrados ignorados | `voltest` (host; não rodado nesta revisão) |
| `.dmg` UDIF; UDRW/cru gravável | implementado; comprimidos só leitura | `dmgrw_test.sh` (host; não rodado nesta revisão) |
| Page cache, readahead, writeback, AIO | implementado | host (`pcache_hosttest`, `pcache_pread_host`, ok nesta revisão) |
| Volumes externos com consentimento por volume | implementado | política em `unit_tests.c`; consentimento sem teste automatizado |
| Live | implementado | QEMU (a imagem do build sobe em Live) |
| Live com persistência (só pendrive USB) | implementado | sem registro de teste encontrado nesta revisão; o `run.ps1` tem `-BootUsb` para exercitar |
| Instalação (disco, espaço livre, partição dedicada) | implementado | QEMU (SATA → NVMe), antes do lacre do primeiro boot |
| Primeiro boot do disco instalado pelo assistente | **não conclui sozinho**: estado preso em `PRIMEIRO_BOOT`, nada grava | leitura do código ([live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md#primeiro-boot-do-sistema-instalado)) |
| Dual boot com Ubuntu na ESP existente | implementado (`instalar-dual-boot.py`) | host Linux (23/23 no doc antigo) |
| Atualização assinada | implementado | QEMU/WHPX, 8 nov. 2026; hardware não |
| Contas PBKDF2 | implementado | `test_accounts` dentro do kernel (não rodado nesta revisão) |
| Keychain | arquivo cifrado com chave **no mesmo disco** | `keychain-hosttest.sh` (host Linux; não linka no Mac) |
| Criptografia de disco, assinatura de código, notarização, sandbox, elevação de privilégio | **não existem** | — |
| launchd, notifyd, logd, configd, itens de início | implementado | host (`launchjobtest` 51/0, `loginitemtest` 25/25 nesta revisão); QEMU (`LaunchdTeste.app`) |

## Testes da área

Testes de host em [tools/](../../../tools/). "Nesta revisão" = rodado no Mac arm64 (Apple clang 21 como `gcc`), em 13 dez.
2026, com os binários no scratchpad e sem tocar em `build/`.

| Teste | Resultado nesta revisão |
|---|---|
| [vfsmeta_test.c](../../../tools/vfsmeta_test.c) | **147 verificações, 0 falhas** (com um arquivo de stubs para `account_home` e `macho_is_macho`, ver [vfs.md](vfs.md#testes)) |
| [pcache_hosttest.c](../../../tools/pcache_hosttest.c) | **ok** |
| [pcache_pread_host.c](../../../tools/pcache_pread_host.c) | **ok: 200000 leituras iguais ao pread** (imagem aleatória de 64 MiB) |
| [loaderpath_host.c](../../../tools/loaderpath_host.c) | **13/13** |
| [bootlog_test.sh](../../../tools/bootlog_test.sh) | **ok** |
| [gatekeepertest.c](../../../tools/gatekeepertest.c) | **11/11** |
| [launchjobtest.c](../../../tools/launchjobtest.c) | **51 checagens, 0 falhas** |
| [loginitemtest.c](../../../tools/loginitemtest.c) | **25/25 PASS** |
| [fsevents_kernel_test.sh](../../../tools/fsevents_kernel_test.sh), [attrlist_test.sh](../../../tools/attrlist_test.sh), [volxattr_test.sh](../../../tools/volxattr_test.sh), [hfsxattr_test.sh](../../../tools/hfsxattr_test.sh), [keychain-hosttest.sh](../../../tools/keychain-hosttest.sh) | **não linkam no macOS**: símbolos fracos indefinidos e símbolos de outros arquivos do kernel que o linker do Mac exige. Escritos para Linux/gcc |
| [dmgrw_test.sh](../../../tools/dmgrw_test.sh) | **não compila no Mac sem ajuste**: `lzma.h` do Homebrew fica fora do caminho padrão |
| [voltest.c](../../../tools/voltest.c), [updimg.c](../../../tools/updimg.c), [fattrim_test.c](../../../tools/fattrim_test.c), [smlogintest.c](../../../tools/smlogintest.c), [ls_lista_host.c](../../../tools/ls_lista_host.c), [test-mkimg-ls.sh](../../../tools/test-mkimg-ls.sh), [diskarb_test.sh](../../../tools/diskarb_test.sh), [installer_test.sh](../../../tools/installer_test.sh), [hdiutil_test.sh](../../../tools/hdiutil_test.sh), [lsregistertest.sh](../../../tools/lsregistertest.sh) | não rodados |
| [mkimg-nomes-teste.sh](../../../tools/mkimg-nomes-teste.sh), [instalar-dual-boot-teste.sh](../../../tools/instalar-dual-boot-teste.sh) | não rodados (precisam de `mtools`); o doc antigo registra 13/13 e 23/23 |
| [cred_host.c](../../../tools/cred_host.c) | roda dentro do `tools/build.sh` |

Testes dentro do kernel ([kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c), [ls_open_tests.c](../../../kernel/fs/ls_open_tests.c)),
só com `-DMOS_UNIT_TESTS` (`build.ps1 -UnitTests`): `test_crypto`, `test_entropy`, `test_partscan`, `test_gpt_layout`,
`test_origin`, `test_policy`, `test_accounts`, `test_payload_policy`, `test_no_hw_rng`, `test_launch_runtime`. Não foram
rodados nesta revisão.

## Divergências encontradas

O código vence. Cada item diz o que o documento afirma e o que o código faz.

1. **[README.md](../../../README.md) da raiz, tabela de áreas ("HFS+/APFS só leitura em `.dmg`") e limites ("Volumes `.dmg` são
   só leitura").** O kernel monta `.dmg` crua e UDRW **graváveis** (`vfs_mount_file_ex`, `dmg_open_rw`, `image_sink` em
   [vfs_bridge.c](../../../kernel/fs/vfs_bridge.c)), e o HFS+ tem escrita com journal ([hfsplus_wr.c](../../../kernel/fs/hfsplus_wr.c)).
   Só os formatos comprimidos e o APFS são só leitura.
2. **[../../arquivos-volumes-plano.md](../../arquivos-volumes-plano.md)** diz "Falta UDRW gravável no kernel" e "Sem UDRW
   gravável". Já existe (item 1). O mesmo doc lista como "a fazer" a fase 10 (fd → vnode com contagem de referência) e a
   fase 11 (VFS sob demanda). As duas existem: `vfs_ref`/`unlinked`/`/tmp/.orfaos` e `dclus`/`VFS_PAGED_MIN`/LRU de 48 MiB.
3. **README da raiz, "Keychain e preferências gravam arquivo sem criptografia".** O Keychain v2 é cifrado
   ([security.c](../../../userland/libsystem/security.c)). Na prática a proteção em repouso é nula, porque a chave aleatória
   fica em `mos-keychain.key`, no mesmo disco. As preferências são, de fato, plist sem cifra.
4. **[../../userspace-sistemas.md](../../userspace-sistemas.md)** diz que a chave do Keychain é o HMAC-SHA256 do nome de login.
   Hoje a chave são 32 bytes de RDSEED/RDRAND em `mos-keychain.key`. A chave derivada do login só aparece no caminho de
   migração de arquivos antigos.
5. **[../../servicos.md](../../servicos.md)** diz que `KeepAlive` é booleano e que "um dicionário de condições conta como
   ligado", e que um bplist "é recusado". O launchd interpreta `SuccessfulExit` e `Crashed`, `ThrottleInterval` e
   `StartInterval` ([launchjob.inc](../../../kernel/include/launchjob.inc)), e o leitor [plistmini.h](../../../userland/plistmini.h)
   aceita `bplist00`.
6. **[../../bookmarks-quarentena.md](../../bookmarks-quarentena.md)** diz que quem decide o aviso de app baixado é "o Launch
   Services/Gatekeeper (frente da Natalia)", como trabalho de outra frente. O aviso já está implementado em
   [kernel/compat/gatekeeper.c](../../../kernel/compat/gatekeeper.c) (teste 11/11).
7. **[../../vfs-metadados.md](../../vfs-metadados.md)** dá um comando de teste com só `vfs.c`, `vfsmeta.c` e `cred.c`. Hoje o
   `vfsmeta_test` precisa também de `vfsperm.c`, `vfsevents.c` e `vfsops.c` (o comentário do topo do teste já lista), e no
   macOS de definições para `account_home` e `macho_is_macho`.
8. **Comentário de `load_key` em [tools/mkimg.c](../../../tools/mkimg.c)** diz que a semente de assinatura fica "num arquivo FORA
   do repositório". `tools/chave-atualizacao.semente` está versionada e é o padrão do `build.sh` e do `build.ps1`.
   [../../atualizacao.md](../../atualizacao.md) está correto sobre isso.
9. **Comentário do topo de [kernel/fs/persist.c](../../../kernel/fs/persist.c)** diz "se algum disco SATA tiver uma partição
   FAT32 com `\mOS\`". O código só abre a partição de origem `TRUSTED`, em qualquer barramento (SATA, NVMe, USB).
10. **[kernel/include/install.h](../../../kernel/include/install.h) e [sysstate.h](../../../kernel/include/sysstate.h)** dizem que
    a conta é criada no primeiro boot do sistema instalado. Desde o commit `5a1198d4` (17 nov. 2026), `persist_load` lacra o
    armazenamento em `PRIMEIRO_BOOT` e `persist_set_state(SYS_INSTALLED)` falha, então a conta fica na RAM e o estado não
    avança. Só o `instalar-dual-boot.py --concluir` (no Linux) ou o `updimg instalar` (testes) tiram o sistema desse estado.
    Leitura do código, não reproduzida em QEMU nesta revisão.
11. **Comentário do topo de [userland/configd.c](../../../userland/configd.c)** diz que o plist do configd tem `KeepAlive`. O
    arquivo [com.apple.configd.plist](../../../root/mOS/Sistema/Biblioteca/LaunchDaemons/com.apple.configd.plist) não tem:
    o configd sobe sob demanda, como o notifyd e o logd.
