# Arquivos e volumes — plano da frente (dono: Vinicius)

Frente 6 do `TIME.md`: VFS completo, APFS leitura+escrita, HFS+ escrita, `.dmg` (UDIF/UDZO/ULFO/APFS) leitura e
escrita, instalador `.pkg` (xar, payload, scripts), xattr/ACL/flags, FSEvents, permissões, aliases/bookmarks e
quarentena. Este arquivo diz o que existe, o que falta e em que ordem entra. Cada fase só é marcada ✅ com teste
de host passando (o build do projeto fica para o fim, pela fila `build-final.sh`).

## Estado encontrado (15/nov/2026)

| Área | Onde | Como estava |
|---|---|---|
| VFS | `kernel/lib/vfs.c`, `vfs.h` | árvore em RAM; o disco do sistema (FAT32, `\mOS\`) é lido inteiro no boot (`fs/persist.c`). Sem inode, dono, flags, datas reais (só `mtime` em ms desde o boot), xattr. Links simbólicos = arquivo `#mOS-link:`. |
| stat | `proc/process.c` `fill_stat`, `libsystem/libc.c` | `mos_stat_t` com tamanho, tipo, mtime em s e modo. `st_ino` = hash do caminho, dono 501:20 fixo, as 4 datas iguais. O modo do `chmod` some no reboot. |
| xattr | `libsystem/foundationsys.c` | `getxattr`/`setxattr`/`listxattr`/`removexattr` stub (ENOATTR/ENOTSUP). `chflags`, `chown`, `utimes`, `futimes`, `utimensat` não fazem nada. |
| ACL | `libsystem/posixmore.c` | `acl_get_file` devolve ACL vazia; nada guarda ACE. |
| FSEvents | `libsystem/fsevents.c` | varredura com `lstat` a cada 15 ms em userland (`docs/fsevents.md`); kernel não avisa nada. |
| HFS+ | `fs/hfsplus.c`, `hfsplus_wr.c` | leitura; escrita com journal (`docs/volumes-graveis.md`). Falta criar xattr, hard links, links simbólicos, gravar modo/dono/flags/datas. |
| APFS | `fs/apfs.c` | só leitura, sem snapshots/clones/criptografia; sem escrita. |
| .dmg | `fs/dmg.c` | UDIF só leitura (raw, zero, ADC, zlib, bzip2, LZFSE, LZMA). Sem UDRW gravável, sparseimage/sparsebundle, criptografia, `hdiutil create/convert`. |
| .pkg | `apps/pkgextract.c` (removido na fase 8), `tools/pkgtest.c` | xar + Payload (cpio gzip/pbzx) + Bom; scripts NÃO rodam; sem recibos, `pkgutil`, `installer`. |
| Bookmarks/alias | `libsystem/sys_zerados.c` | símbolos zerados. |
| Quarentena | `libsystem/darwin.c`, `chrome.c` | só as constantes CF. |

## Fases

1. **Metadados do VFS** (este turno) — `vnode_t` ganha inode estável, dono/grupo, flags BSD (`UF_*`/`SF_*`),
   4 datas em ns (acesso, modificação, mudança, criação) e lista de xattrs. Syscall `SYS_FSMETA` (106): `statx`,
   get/set/list/remove xattr, chflags, chown, utimes/settimes, readdir com inode. `uchg`/`schg` (imutável) e
   `uappnd` respeitados no open/unlink/rename/chmod. Persistência no disco do sistema em `\mOS\.vfsmeta`
   (registro único com CRC, troca atômica `fat_replace`), então modo, dono, flags, datas e xattrs sobrevivem ao
   reboot. libSystem: stat/lstat/fstat reais, xattr, chflags/chown/utimes/futimes/utimensat/futimens,
   `copyfile` com xattrs (`COPYFILE_XATTR`). Teste: `tools/vfsmeta_test.c`.
2. **Permissões e ACL** — checagem de acesso no kernel (dono/grupo/outros, root, sticky em `/tmp`, setuid/setgid
   no exec junto com a Renata), `access`/`faccessat` reais, umask no kernel. ACL no formato `kauth_filesec`
   guardada no xattr `com.apple.system.Security`; `acl_*` completos no libSystem, `chmod +a`, `ls -le`.
3. **FSEvents e EVFILT_VNODE** — fila de eventos no VFS (criar, apagar, renomear com par, modificar, metadados,
   xattr, dono) com ids crescentes e journal por volume; `FSEventStream*` passa a ler a fila (latência real,
   `IgnoreSelf`, `UseExtendedData`, `HistoryDone`, eventos desde um id). Entrega para o `kevent` da Renata.
4. **getattrlist/setattrlist/getattrlistbulk/searchfs** completos (ATTR_CMN_*, ATTR_FILE_*, ATTR_DIR_*, ATTR_VOL_*),
   `fsctl`, `statfs` por volume, `clonefile`/`fclonefileat`, `exchangedata`, `renamex_np` (`RENAME_SWAP`,
   `RENAME_EXCL`), hard links reais (nlink), `F_FULLFSYNC`, `F_PREALLOCATE`.
5. **HFS+ completo** — xattr (árvore de atributos crescendo, inline e fork), hard links (arquivo e pasta),
   links simbólicos, modo/dono/flags/datas gravados, FinderInfo, resource fork, compressão decmpfs na escrita.
6. **APFS leitura completa e escrita** — snapshots, clones, xattrs, links, compressão, sealed volume; escrita com
   B-tree COW, spaceman, checkpoints, `fsck` próprio no `tools/volimg.c`.
7. **.dmg leitura e escrita** — UDRW gravável (o volume grava de volta no arquivo), UDSP (sparseimage) e
   sparsebundle, ULFO/ULMO/UDZO/UDBZ, APFS dentro do dmg, conferência de checksums, criptografia AES (senha),
   `hdiutil create/convert/attach/detach/info/verify/resize`.
8. **Instalador .pkg** — xar completo (TOC, checksums, assinatura conferida), Distribution (choices,
   `installation-check`/`volume-check` em JavaScript), scripts preinstall/postinstall rodando com o ambiente do
   Installer, recibos em `/var/db/receipts`, `pkgutil`, `installer -pkg -target`, Instalador.app com progresso.
9. **Bookmarks, aliases e quarentena** — `CFURLCreateBookmarkData`/`CFURLCreateByResolvingBookmarkData`
   (formato `book` do macOS), arquivos de alias, `NSURL` bookmark/`fileReferenceURL` (`/.file/id=`), security
   scoped bookmarks aceitos; `com.apple.quarantine` gravado nos downloads (Safari/curl via LS), lido pelo
   Launch Services (aviso de app baixado, com a Natalia), `xattr -d`.
10. **fd -> vnode com contagem de referência** (repassado pelo Henrique, `docs/kernel-auditoria.md`): hoje o fd
    guarda o caminho, o `SYS_READ` refaz `vfs_lookup` a cada chamada e o fileport do `machipc` guarda uma cópia do
    caminho que não acompanha o rename. Também: `tools/fatcat.c` não compila no host (faltam `blk_read`/`blk_write`).
11. **VFS sob demanda** — tirar o "disco inteiro na RAM": nós carregados por diretório, conteúdo pelo page cache
    (`fs/pcache.c`), com o Gustavo (memória). Hoje o limite é a RAM (14 GB no PC do Thiago).

## Andamento

| Fase | Estado |
|---|---|
| 1 Metadados do VFS | ✅ kernel + libSystem + teste de host (`tools/vfsmeta_test.c`, 78 verificações, ASan/UBSan limpos). Detalhes: `docs/vfs-metadados.md`. Falta no QEMU: só no build final. |
| 2 Permissões e ACL | ✅ kernel (`vfsperm.c`) + `acl.c` + testes de host (115 + 26). |
| 3 FSEvents | ✅ journal no kernel (`vfsevents.c`) + FSEventStream sobre ele (`docs/fsevents.md`); testes 130 + 23 + 42. EVFILT_VNODE: o journal está pronto, o `kevent` é da Renata. |
| 4 getattrlist e operações | ✅ `attrlist.c` + `vfsops.c`; testes 147 + 50. Hard links ficam com a fase 10. |
| 9 Bookmarks, alias e quarentena | ✅ `bookmark.c`, `quarantine.c`, `/usr/bin/xattr` (`docs/bookmarks-quarentena.md`); teste 71. File Manager do Carbon (FSRef, catálogo, forks, iteradores, `FSFindFolder`): `filemgr.c` (`docs/file-manager-carbon.md`), teste 91. |
| 8 Instalador .pkg | ✅ `/usr/sbin/installer`, `/usr/sbin/pkgutil`, motor `userland/pkg/pkgengine.c` (`docs/pkg-instalador.md`); teste 30 + pacote real. |
| 7 .dmg e hdiutil | 🟡 `/usr/bin/hdiutil` Mach-O + `userland/pkg/udif.c` (leitor e escritor UDIF) + `volfmt.c` (HFS+/HFSX/FAT32); teste 52 (`tools/hdiutil_test.sh`). Falta UDRW gravável no kernel (`create -srcfolder`), UDSP/sparsebundle, AES, compact. |
| 5, 6, 10, 11 | a fazer (desenho abaixo). Leitura conferida pelo macOS (14/dez/2026): HFS+/HFSX/APFS/FAT32 feitos pelo macOS e HFS+/FAT gravados pelo mOS batem com o que o macOS mostra (`tools/fs_macos_oracle_test.sh`, 33/33 no macOS arm64; detalhes em `docs/volumes-graveis.md`). |
| Bibliotecas de arquivo | ✅ libarchive, libcompression, DiskArbitration, NetFS e FSEventStreamShow (13/dez/2026); filtros zstd/compress/lzip/uu e leitor 7-Zip no libarchive (14/dez/2026). Seção abaixo. |

## Bibliotecas de arquivo (13/dez/2026)

O que entrou, e onde cada parte foi medida. Nada disto rodou no QEMU: só compilação com as flags do libSystem e
testes de host no macOS arm64.

| Biblioteca | Arquivo | O que faz | Medido |
|---|---|---|---|
| libarchive.2.dylib | `userland/libsystem/libarchive_mos.c` | os 427 símbolos do `.tbd` do SDK. Leitura em fluxo de tar (ustar/pax/GNU), zip (diretório central ou cabeçalhos locais sem seek), cpio newc/odc, ar e raw, com filtros gzip/bzip2/xz/lzma/lz4/zstd/compress (.Z)/lzip/uu (uuencode e begin-base64) em pilha. Leitura de 7-Zip (`libarchive_7z.inc`) e de ISO 9660 (`libarchive_iso.inc`), leitura e escrita de xar (`libarchive_xar.inc`). Escrita dos mesmos formatos (menos 7-Zip e ISO 9660) e filtros, mais b64encode. `archive_write_disk` (modo, datas, dono, flags, xattr, quarentena, AppleDouble, SECURE_*), `archive_read_disk`, `archive_match` | `tools/libarchive_mos_test.sh`: **724/724** no macOS arm64 (14/dez/2026; eram 677 antes do xar e do ISO 9660), com a matriz formato × filtro nos quatro sentidos contra o `/usr/lib/libarchive.2.dylib` e com tar/zip/unzip/ditto/cpio/ar/compress/uuencode/zstd/bsdtar/xar/hdiutil do host; 13 combinações puladas porque o libarchive do sistema não escreve lz4/b64encode/zstd. No Linux só compilou (não ligou nem rodou) |
| libcompression | `userland/frameworks/libcompression/compression.c` | LZ4 no quadro `bv41` da Apple, stream em pedaços, retorno com dst pequeno igual ao do macOS | `tools/compression_mac_test.sh`: **208/208** contra o `/usr/lib/libcompression.dylib` |
| DiskArbitration | `userland/libsystem/diskarb.c` | todos os símbolos do `.tbd`: variantes com bloco, Idle/DiskListComplete, `DACopyAllDiskDescriptions`, `DADissenterGetProcessID`, as constantes novas com os textos do macOS (lidos no DiskArbitration do host) | `tools/diskarb_test.sh`: **32/32** no host (CF e volumes falsos) |
| NetFS | `userland/libsystem/netfs.c` | stub honesto: sem SMB/AFP/NFS/WebDAV no mOS, `NetFSMountURLSync/Async` devolvem ENOTSUP e não chamam o bloco; `NetFSGetSupportedSchemes` é a lista vazia | só compilação; o carregador passou a aceitar `NetFS.framework` (`kernel/compat/macho.c`) |
| FSEvents | `userland/libsystem/fsevents_core.inc` | `FSEventStreamShow` (o estado do stream no stderr) | `tools/fseventstest.c` **42** verificações, `tools/fsevents_kernel_test.sh` **23/23**, no macOS arm64 (14/dez/2026). Os três testes (com o do DiskArbitration) entraram no `tools/build.sh` |

### Rodada de 14/dez/2026 no libarchive

- **zstd** (`libarchive_zstd.inc`, RFC 8878 próprio, sem biblioteca de terceiros): leitura com FSE, Huffman,
  offsets repetidos, quadros pulados (skippable), vários quadros seguidos e checksum XXH64; janela até 128 MiB,
  sem dicionário. Escrita com um LZ77 simples (literais crus e tabelas FSE predefinidas): comprime, mas pouco
  (texto de 2 097 138 bytes vira 702 165; o `zstd -1` do host dá 385 656). Medido: o mOS lê o que o `zstd` do host
  escreve em `-1`, `-3`, `-9`, `-19`, `--fast=3`, `--no-check -5`, `-3 --long=24` e `-19 -B65536` sobre três
  entradas, e o `zstd -d` do host lê o que o mOS escreve.
- **compress (.Z)**, **uu/begin-base64** e **lzip** (`libarchive_filtros.inc`): leitura e escrita. O .Z foi
  conferido com o `compress`/`uncompress` do host, inclusive um arquivo de 4 MB com 21 CLEARs; o uu com
  `uuencode`/`uudecode` (os dois modos); o lzip só contra o libarchive do sistema (o host não tem `lzip`).
- **7-Zip, só leitura** (`libarchive_7z.inc`): cabeçalho normal e comprimido, pastas sólidas com CRC por
  subfluxo, nomes UTF-16, tempos, atributos com o modo Unix no alto, pastas, arquivos vazios e links simbólicos.
  Métodos Copy, LZMA, LZMA2, Deflate e BZip2; os filtros BCJ (x86, PPC, IA64, ARM, ARMT, SPARC, ARM64) e Delta
  vão pelo liblzma cru. Fonte buscável lê o cabeçalho com seek; pipe ou .7z dentro de outro filtro junta o fluxo
  na memória. Medido: arquivos do `bsdtar` do host em store/deflate/bzip2/lzma1/lzma2, abertos pelo caminho e
  por callback sem seek, e um byte trocado acusado pelo CRC. **Não exercitados**: BCJ e Delta (o `bsdtar` não os
  escreve), cabeçalho não comprimido além do modo store, arquivos do 7-Zip/p7zip. PPMd, BCJ2 e AES falham com
  mensagem.
- **xar, leitura e escrita** (`libarchive_xar.inc`): cabeçalho de 28 bytes, TOC em XML comprimido com zlib e o
  checksum dele (sha1 ou md5) conferido no começo do heap; dados em zlib, bzip2, xz/lzma ou crus; modo, dono,
  nomes de usuário e grupo, datas, flags, inode, links simbólicos, dispositivos, hard links pelo id e xattrs
  (`<ea>`). Se o heap está em ordem (dados e eas na ordem dos arquivos), lê em fluxo; senão junta o heap na
  memória. A escrita guarda os dados de cada entrada em zlib com o sha1 arquivado e extraído, os xattrs como
  `<ea>`, os hard links como `<type link="id">`, e o heap inteiro na memória até o `close`. Medido: o mOS lê os
  xar do `xar(1)` do host em gzip, bzip2 e sem compressão (pelo caminho e por callback) e os do `bsdtar
  --format xar`; o `xar -x` e o `bsdtar -x` do host extraem o que o mOS escreve (dados, link simbólico, xattr,
  modo; o `bsdtar` também o hard link); um byte trocado no TOC é recusado. Na matriz contra o libarchive do
  sistema entram pastas, links, xattrs e dono. **De fora ou não exercitado**: o `xar -x` não recria o hard link
  do mOS (e também falha nos xar do próprio `bsdtar`); no modo em fluxo o checksum dos dados não é conferido (só
  no modo na memória); assinaturas (`<signature>`) são ignoradas; o leitor de xar do libarchive do sistema
  devolve 4 bytes a mais (o adler32) no fim dos arquivos, e o teste corta no tamanho para ele.
- **ISO 9660, só leitura** (`libarchive_iso.inc`): descritores de volume, diretórios, Rock Ridge (PX, PN, SL, NM,
  TF curto e longo, CE, CL/RE, SP com salto) e Joliet (UCS-2 com pares substitutos). Joliet com Rock Ridge
  ganha do primário; sem Rock Ridge, o Joliet; sem os dois, os nomes ISO sem o `;1`. Os metadados ficam na
  memória até o último diretório e os dados saem em fluxo depois; arquivos com o mesmo extent viram hard links,
  como no libarchive. Medido: ISOs do `bsdtar --format iso9660` com Rock Ridge e só Joliet (pelo caminho e por
  callback), um nome de 240 caracteres que passa para a área CE, e um ISO híbrido do `hdiutil makehybrid -iso
  -joliet` (Joliet com Rock Ridge: modo da pasta e tipo do link conferidos). **De fora**: zisofs (ZF), arquivos
  em vários extents e setor lógico diferente de 2048 dão erro com mensagem; El Torito e UDF são ignorados; CL/RE
  e PN não foram exercitados (os gravadores do host não os geram nesse teste).

Ficam de fora, com falha explícita: os formatos rar/rar5/cab/lha/warc/mtree/shar, a escrita de ISO 9660 e de
7-Zip, os filtros lzop/lrzip/grzip/rpm/program no libarchive, zip criptografado e `archive_seek_data`; os callbacks de aprovação,
peek e saída do DiskArbitration (não há `diskarbitrationd`, então ninguém pede aprovação); o probe e o FSKit
(`DADiskProbeWithBlock`/`DADiskSetFSKitAdditions` devolvem `kDAReturnUnsupported`). As classes e o protocolo
Swift do FSKit.framework (`FSUnaryFileSystem`, `FSVolume`...) não existem: um módulo FSKit precisa do
`fskitd` e de extensões, que o mOS não tem.

## O que falta, em detalhe

- **5 HFS+ completo** (`kernel/fs/hfsplus_wr.c`): xattr inline e em fork, FinderInfo e resource fork, árvore criada
  quando falta, modo/dono/flags/datas e links simbólicos: ✅ (`docs/volumes-graveis.md`). Falta: hard links (arquivo e pasta), links simbólicos de verdade, modo/dono/flags/
  datas do vnode no catálogo, FinderInfo, resource fork, decmpfs na escrita. TRIM do HFS+ e do FAT: ✅ (descarte
  depois do commit, `docs/volumes-graveis.md`); falta o do APFS (fase 6). Nomes em NFD canônico completo na
  gravação e NFC na leitura (14/dez/2026). Na leitura, hard link já mostra os atributos do inode e o FinderInfo sai
  como no xnu.
- **FAT**: FSInfo com os livres, hora local, `UF_HIDDEN`/`UF_IMMUTABLE` e xattrs lidos do AppleDouble `._`
  (14/dez/2026). Falta gravar o `._` (setxattr no FAT ainda é `ENOTSUP`) e levá-lo junto no rename/unlink.
- **6 APFS** (leitura já tem xattrs, dono, flags e as quatro datas, conferidos pelo macOS em 14/dez/2026): leitura completa (snapshots, clones, xattrs, links, compressão, volume selado) e escrita (B-tree COW,
  spaceman, checkpoints) com verificador próprio em `tools/volimg.c`.
- **7 .dmg e hdiutil** — feito: `hdiutil attach [-plist]/detach/info [-plist]/imageinfo [-plist|-format]/verify/
  create -size -fs HFS+|JHFS+|HFSX|JHFSX|MS-DOS -volname -format UDRW|UDRO|UDZO|ULFO|ULMO|UDTO -layout GPTSPUD|NONE
  -ov/convert`, escritor UDIF (koly, plist `blkx`, `mish`, CRC32, blocos de zero como `ZERO`), GPT com partição
  única no LBA 40, formatador `volfmt.c` conferido pelo `volimg check`. Os scripts `brew-shims/hdiutil`, `xattr` e
  `pkgutil` saíram (o `stage-brew.ps1` copiava por cima dos Mach-O). Falta: UDRW gravável no kernel (blkdev com `write` sobre o vnode da imagem, gravado pelo persist;
  o HFS+ do volume monta com `hfsplus_wr`, sem o consentimento de disco físico, porque é um arquivo do usuário);
  e com ele `create -srcfolder` e `compact`; sparseimage (UDSP) e sparsebundle; criptografia AES (senha) por último.
- **10 fd -> vnode** (repassado pelo Henrique): o fd guardar o vnode com contagem de referência (o `SYS_READ` sem
  `vfs_lookup` por chamada, fileport do `machipc` acompanhando o rename), separar nome e inode no VFS (hard links
  reais com `nlink`), e `tools/fatcat.c` voltando a compilar no host.
- **11 VFS sob demanda**: nós por diretório e conteúdo pelo `fs/pcache.c` em vez do disco inteiro na RAM (com o
  Gustavo).
