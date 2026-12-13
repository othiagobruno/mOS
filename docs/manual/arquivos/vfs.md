# VFS: a árvore de arquivos do kernel

O VFS do mOS é uma árvore de `vnode_t` mantida na RAM ([kernel/lib/vfs.c](../../../kernel/lib/vfs.c),
[kernel/include/vfs.h](../../../kernel/include/vfs.h)). Todo caminho que um processo usa (`open`, `stat`, `readdir`, o app
Arquivos, o carregador Mach-O) passa por ela. O conteúdo de cada nó vem de um destes lugares:

- da própria RAM (`data`/`size`/`cap`);
- do volume do sistema, pelo cluster FAT ainda no disco (`dclus`, lido por [persist.c](../../../kernel/fs/persist.c));
- de um volume montado em `/Volumes`, pelo dnode do driver (`ext`, lido por [vfs_bridge.c](../../../kernel/fs/vfs_bridge.c)).

Não existe camada de "vnode operations" por sistema de arquivos como no BSD. O VFS é um só, e a ponte para os
drivers é feita por ganchos (`vfs_ext_read`, `vfs_ext_writable`, `vfs_ensure`).

## Camadas

```mermaid
flowchart TD
    P["Processo (ELF do mOS ou Mach-O)"] -->|"open/read/write/stat<br/>SYS_FSMETA (106), SYS_AIO"| SC["syscalls<br/>kernel/proc/process.c, darwin.c"]
    APPS["Apps do kernel<br/>(Arquivos, Ajustes, Terminal)"] --> V
    SC --> V["VFS em RAM<br/>kernel/lib/vfs.c<br/>vfsmeta.c · vfsperm.c · vfsops.c · vfsevents.c"]
    V -->|"nós do sistema (dclus, dirty)"| PS["persist.c<br/>pasta mOS do volume de origem"]
    V -->|"nós com ext (/Volumes)"| BR["vfs_bridge.c<br/>espelho sob demanda, consentimento"]
    PS --> FAT["fat.c"]
    BR --> DFS["dfs.c → dfs_ops<br/>fat · hfsplus(+_wr) · apfs · dmg"]
    FAT --> PC["page cache<br/>kernel/fs/pcache.c"]
    DFS --> PC
    PC -->|"blk_write: policy_ok"| ST{{"política de escrita<br/>kernel/dev/storage.c"}}
    ST --> DRV["ahci.c · nvme.c · usb_msc.c<br/>(storage_write_ok de novo)"]
```

A política de escrita e os drivers estão em [../drivers/armazenamento.md](../drivers/armazenamento.md). O page cache está
em [page-cache.md](page-cache.md).

## Ordem de inicialização

Em [kernel/main.c](../../../kernel/main.c): `usb_init` → `ahci_init` → `nvme_init` → `origin_resolve` → `vfs_init` →
`dfs_mount_all` → `storage_mount_all`. Depois vêm rede, SMP, `proc_init` e `desktop_run`. O primeiro processo é
`proc_spawn("/Sistema/Programas/init")` ([process.c](../../../kernel/proc/process.c)).

`vfs_init` faz, nesta ordem:

1. cria `/Aplicativos`, `/Sistema/Biblioteca`, `/Users/Visitante/{Mesa,Documentos,Downloads,Imagens,Música}`,
   `/Users/Visitante/.Lixeira` e `/tmp` (modo 1777, dono root);
2. chama `account_ensure_dirs` para a pasta pessoal;
3. tenta `persist_load()` (árvore lida do volume de origem, ver [live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md));
   se falhar, usa os arquivos que o carregador UEFI copiou para a RAM (`g_boot->files`);
4. grava `/Sistema/Biblioteca/versao.txt`;
5. chama `persist_enable()` e liga `vfs_meta_live`.

O carregador UEFI entrega no máximo 64 entradas (`MAX_BOOT_FILES`, [kernel.h](../../../kernel/include/kernel.h)), até 6
níveis de pasta, arquivos menores que 512 MiB e nomes cortados em 60 caracteres sem acento (ver
[../nucleo/boot.md](../nucleo/boot.md)). Por isso um sistema completo só aparece quando `persist_load` lê o volume. Os 64
arquivos são o caminho de reserva.

## O nó

Campos de `vnode_t` que importam para quem mexe no VFS:

| Campo | Uso |
|---|---|
| `name[256]` | nome do componente (UTF-8) |
| `data`, `size`, `cap` | conteúdo na RAM |
| `ext` | dnode do driver de volume (nó de `/Volumes`) |
| `dclus` | primeiro cluster FAT do arquivo no volume do sistema, para ler sob demanda |
| `dirty` | o conteúdo mudou e o `persist` ainda não gravou |
| `meta` | xattrs, ACL, flags BSD, datas extras |
| `ino`, `uid`, `gid`, `flags` | identidade e permissões |
| 4 datas em ns | acesso, modificação, mudança de estado, criação |
| `refs`, `unlinked` | contagem de fds abertos e marca de "apagado com fd aberto" |

O processo nasce com `uid = euid = suid = 501` ([process.c](../../../kernel/proc/process.c), em `proc_spawn_in`). Arquivos sem
modo próprio aparecem como 0644 e pastas como 0755, dono 501:20 (`mode_stat` em [cred.c](../../../kernel/proc/cred.c)).

### Sob demanda

- Arquivos de volume maiores que `VFS_PAGED_MIN` (16 MiB) ficam **paginados**: `data == NULL` e `size > 0`. O conteúdo é
  lido em pedaços por `vfs_read_at`, que busca em `data`, em `ext` (`vfs_ext_read`) ou em `dclus` (`persist_read_at`).
  Quem precisa do arquivo inteiro na RAM chama `vfs_ensure`.
- No volume do sistema, o `persist` só carrega já no boot os arquivos de até 1 MiB (`EAGER_MAX`) fora de `/Aplicativos`.
  O resto mantém só o `dclus`. O conteúdo lido entra num orçamento de 48 MiB (`SYS_CACHE_BUDGET`) com LRU (`blru_*`), e os
  8 mais recentes (`SYS_KEEP_RECENT`) não saem. Um arquivo só é carregado inteiro se couber em `MAX_LOAD` (512 MiB) e
  sobrarem 64 MiB livres (`LOAD_RESERVE`).
- Nos volumes de `/Volumes`, o orçamento é de 32 MiB (`CACHE_BUDGET` em `vfs_bridge.c`) e o maior arquivo carregado inteiro
  tem 1 GiB (`MAX_FILE_LOAD`).

### fd e arquivo apagado

Os fds seguram o `vnode` por contagem de referência (`vfs_ref`). Apagar um arquivo aberto o move para
`/tmp/.orfaos/N` com `unlinked`. O conteúdo some quando o último fd fecha, como no POSIX.

### Links

- **Links simbólicos** são arquivos cujo conteúdo é `#mOS-link:<alvo>`. Eles são seguidos nos componentes do meio do
  caminho e no último, conforme a chamada (`lstat` não segue).
- **Dentro de `.framework`**, um arquivo de texto curto que é só um caminho (`A`, `Versions/Current/...`) também é tratado
  como link ([kernel/include/fwlink.h](../../../kernel/include/fwlink.h)). É o formato que um checkout no Windows deixa no
  lugar do symlink. O `mkimg` reescreve esses textos para `#mOS-link:` (ver [imagem-mkimg.md](imagem-mkimg.md)).
- **Hard links não existem** no VFS. `nlink` é 1 para arquivo e 2 + número de subpastas para pasta. (O HFS+ e o APFS
  resolvem os hard links do próprio disco na leitura, ver [sistemas-de-arquivos.md](sistemas-de-arquivos.md).)

### Só leitura

`read_only()` sobe a árvore até o ancestral mais próximo com `ext`. Quem decide é `vfs_ext_writable` daquele volume. Nós
do sistema sem `ext` são graváveis na RAM. Se o disco recebe ou não a mudança é decisão do `persist`.

## Metadados

### xattrs ([kernel/lib/vfsmeta.c](../../../kernel/lib/vfsmeta.c))

Semântica do xnu: `XATTR_CREATE` e `XATTR_REPLACE`, `position` aceito só em `com.apple.ResourceFork`, `com.apple.FinderInfo`
com exatamente 32 bytes, flags `UF_IMMUTABLE`/`SF_IMMUTABLE` e `UF_APPEND`/`SF_APPEND` respeitadas.

| Limite | Valor |
|---|---|
| Nome de xattr | até 127 bytes |
| Valor de um xattr | até 64 MiB |
| Soma dos xattrs de um nó | 128 MiB |

### `SYS_FSMETA` (106)

Uma syscall com subcódigo `MOS_FSM_*` cobre o que a libSystem precisa para `getattrlist`, `fgetxattr`, `chflags` e afins:
STATX, GET/SET/LIST/REMOVEXATTR, CHFLAGS, CHOWN, SETTIMES, READDIR, ACCESS, GETACL, SETACL, EVENTS, EVENTID, STATFS,
RENAMEX, CLONE, EXCHANGE, FSGETPATH.

- [vfsperm.c](../../../kernel/lib/vfsperm.c): bits POSIX, root, sticky bit e ACL no formato `kauth_filesec`, guardada no
  xattr `com.apple.system.Security`, com herança de ACEs para filhos novos.
- [vfsops.c](../../../kernel/lib/vfsops.c): `statfs`, `renamex_np` (SWAP/EXCL), `clonefile` (cópia inteira, sem COW),
  `exchangedata`, `fsgetpath`.

### `.vfsmeta` (persistência dos metadados)

Os metadados do volume do sistema ficam num arquivo próprio na raiz de `\mOS\`:

```
"MOSVMETA"  u32 versão (1)  u32 registros  u64 próximo-inode
<registros>
CRC-32
```

Ele é regravado inteiro em `.vfsmeta.new` e trocado por `fat_replace` (troca atômica, ver
[sistemas-de-arquivos.md](sistemas-de-arquivos.md)). Volumes de `/Volumes` não entram: os metadados deles ficam no
próprio formato do disco (xattrs do HFS+, por exemplo).

## FSEvents ([kernel/lib/vfsevents.c](../../../kernel/lib/vfsevents.c))

- Anel de `VFSEV_CAP` = 8192 eventos. Modificações seguidas do mesmo caminho são juntadas.
- Os ids continuam depois do reboot: o último id vai no `.vfsmeta`.
- Quem pede um id que já saiu do anel recebe `KernelDropped | MustScanSubDirs`, como no macOS.
- Montar e ejetar volumes gera eventos.
- A libSystem expõe `FSEventStream*` por cima de `MOS_FSM_EVENTS`/`EVENTID` (doc antigo: [../../fsevents.md](../../fsevents.md)).

## Testes

| Teste | O que cobre | Resultado |
|---|---|---|
| [tools/vfsmeta_test.c](../../../tools/vfsmeta_test.c) | xattrs, flags, ACL, statx, renamex, clone, eventos | **147 verificações, 0 falhas** no host (Mac arm64, Apple clang 21, 13 dez. 2026). No macOS precisa de um arquivo extra com `account_home` e `macho_is_macho` falsos (ver abaixo) |
| [tools/fsevents_kernel_test.sh](../../../tools/fsevents_kernel_test.sh) | FSEvents de ponta a ponta (kernel + libSystem) | não linka no macOS (mesmo problema de símbolo fraco); escrito para Linux/gcc |
| [tools/attrlist_test.sh](../../../tools/attrlist_test.sh) | `getattrlist`, bookmarks e quarentena da libSystem sobre o VFS | não linka no macOS (idem) |
| [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c) | `test_policy`, `test_origin`, `test_payload_policy` etc. | só com `-DMOS_UNIT_TESTS`, dentro do kernel |

Comando que rodou no Mac (da raiz do repositório):

```sh
cat > /tmp/stubs_vfs.c <<'EOF'
#include <stdbool.h>
#include <stddef.h>
const char *account_home(void) { return "/Users/Visitante"; }
bool macho_is_macho(const unsigned char *d, size_t n) { (void)d; (void)n; return false; }
EOF
gcc -O1 -g -w -DMOS_HOST_TEST -Itools/vfsmeta_host -Ikernel/include -Itools tools/vfsmeta_test.c \
  kernel/lib/vfs.c kernel/lib/vfsmeta.c kernel/lib/vfsperm.c kernel/lib/vfsevents.c kernel/lib/vfsops.c \
  kernel/proc/cred.c /tmp/stubs_vfs.c -o /tmp/vfsmeta_test && /tmp/vfsmeta_test
```

No Linux, o `account_home` fraco resolve sozinho. O linker do macOS não aceita símbolo fraco indefinido sem
`-undefined dynamic_lookup`, por isso o arquivo extra.

## O que não existe

- Hard links no VFS, COW no `clonefile`, cotas de disco.
- Um cache de nomes separado: a busca anda pela árvore.
- Montar um sistema de arquivos em outro ponto que não `/Volumes/<rótulo>`.
