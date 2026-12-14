# Volumes graváveis em `/Volumes` (FAT e HFS+)

Volumes FAT12/16/32 e HFS+/HFSX de discos graváveis (SATA/AHCI, NVMe, pendrive USB) aparecem em
`/Volumes/<nome>` e aceitam escrita: o msh, os apps do macOS (pelo libSystem) e o Finder criam, gravam,
renomeiam, movem e apagam arquivos e pastas lá como em qualquer pasta. Imagens `.dmg`/`.img` e APFS
continuam só leitura.

## Como funciona

```
processo / Finder / msh
   │  open/write/rename/unlink/mkdir (SYS_*)      ← kernel/proc/process.c (sem mudança)
   ▼
VFS em RAM (kernel/lib/vfs.c)
   │  persist_mark / persist_delete / persist_move ← os mesmos ganchos do disco do sistema
   ▼
kernel/fs/vfs_bridge.c  vol_mark / vol_delete / vol_move / vol_flush
   │  caminho relativo ao volume ("/a/b.txt")
   ▼
dfs_ops_t.write_file / mkdir / remove / rename / sync   (kernel/include/fs.h)
   ├── FAT:  kernel/fs/fat.c         (fat_write_file, fat_mkdir, fat_remove, fat_rename, fat_sync)
   └── HFS+: kernel/fs/hfsplus_wr.c  (transações, journal, B-trees, bitmap)
```

- `dmount_t.writable` diz se o volume aceita escrita; `vfs_is_read_only()` passa a perguntar ao volume
  (`vfs_ext_writable`), então o Finder habilita "Nova Pasta", apagar e arrastar normalmente.
- **Quando grava**: pastas criadas, apagadas, renomeadas ou movidas vão para o disco na hora. Arquivos
  alterados ficam "sujos" e são gravados inteiros ~1,5 s depois da última alteração (`vol_tick`, chamado
  por `persist_tick`), ao ejetar (`vfs_eject` grava o pendente antes; se falhar, não ejeta) e em
  `persist_sync` (desligar/reiniciar).
- Um arquivo alterado deixa de apontar para o nó do volume (`vnode->ext = NULL`): a cópia em RAM passa
  a ser a verdadeira e a LRU de conteúdo da ponte nunca a descarta.
- **Mover entre volumes** (ou entre um volume e a pasta pessoal): a subárvore é carregada inteira para
  a RAM ("materializada"), apagada da origem e marcada como nova no destino.
- A raiz de um volume não pode ser apagada nem movida pelo VFS (só ejetada).

## FAT12/16/32

O driver `kernel/fs/fat.c` já gravava (é o mesmo do disco do sistema); a novidade é montar em
`/Volumes` com escrita ligada quando o dispositivo aceita escrita. Nomes longos (LFN, UTF-16),
datas de criação/modificação, crescimento de diretórios, raiz fixa do FAT12/16, duas cópias da FAT e
FSInfo. Detalhes:
- **Partições EFI** (pasta `/EFI` na raiz e rótulo `EFI`/`SYSTEM`/`ESP`/vazio, ou `/EFI/Microsoft`,
  `/EFI/APPLE`) ficam só leitura, para não estragar o boot de outro sistema.
- Substituir um arquivo grave primeiro os clusters novos e só depois solta os antigos; com o disco
  cheio, solta antes (para caber).
- `fat_rename` recusa mover uma pasta para dentro dela mesma.
- **FSInfo** com a contagem exata de clusters livres (conta a FAT uma vez por montagem e acompanha cada
  `fat_set`); antes ia `0xFFFFFFFF` e o `fsck_msdos` do macOS avisava "Free space in FSInfo block is unset".
- **Hora local**: as datas FAT são locais (como no macOS/Windows); o driver converte com o fuso do sistema
  (`g_tz_offset_min` de `kernel/dev/rtc.c`). Antes saíam deslocadas pelo fuso (3 h em UTC−3).
- **Flags**: `ATTR_HIDDEN` vira `UF_HIDDEN` e `ATTR_READONLY` vira `UF_IMMUTABLE` no `stat`, como o msdosfs do macOS.
- **AppleDouble** (só leitura): o `._nome` ao lado do arquivo dá os xattrs, o `com.apple.FinderInfo` e o
  `com.apple.ResourceFork` (`getxattr`/`listxattr`), como o macOS mostra num volume FAT; o fork de recurso vazio
  de 286 bytes que o macOS cria fica oculto. Gravar xattr em FAT ainda devolve `ENOTSUP` (não cria `._`).

## HFS+/HFSX

`kernel/fs/hfsplus_wr.c` (escrito do zero; o HFS do ravynOS/xnu foi só referência de formato):

- **Transações**: cada operação (gravar arquivo inteiro, criar pasta, apagar recursivo, renomear) junta
  os nós de B-tree alterados (cache por operação), as páginas do bitmap e o cabeçalho do volume e grava
  tudo de uma vez no fim. Se a operação falhar no meio, nada de metadados vai para o disco.
  O conteúdo dos arquivos vai direto para blocos recém-alocados antes dos metadados, então um arquivo
  substituído nunca fica pela metade.
- **Journal** (volumes com `kHFSVolumeJournaledBit`, journal no próprio volume):
  - *replay ao montar*: transações pendentes (lista de blocos com checksum, formato do xnu, little ou
    big-endian) são repetidas antes de ler qualquer estrutura;
  - *escrita journaled*: os blocos de metadados de cada transação vão primeiro para o journal; o
    cabeçalho do journal avança, os blocos vão para o lugar e o journal é esvaziado (checkpoint
    imediato). Uma queda em qualquer ponto deixa o volume na versão anterior ou na nova, nunca no meio;
    o macOS também repete esse journal (o volume é marcado `lastMountedVersion = 'HFSJ'`).
  - Sem disco gravável, journal em outro dispositivo, cabeçalho de journal inválido ou falha no replay:
    o volume monta só leitura.
- **B-trees** (catálogo, extents overflow, atributos): busca binária nos nós, inserção com divisão de
  nós e nova raiz, remoção que libera nós vazios, religa irmãos e encolhe a raiz; chaves de índice
  sempre iguais à 1ª chave do filho (variáveis ou de tamanho fixo, conforme o cabeçalho da árvore).
  Árvores crescem dobrando de tamanho (no mínimo o clump size), em um extent contíguo; cabem 8
  extents no cabeçalho do volume, então a árvore pode crescer 256 vezes.
- **Alocação**: bitmap inteiro em RAM (até 64 MB, ou seja volumes de até ~2 TB com blocos de 4 KB);
  primeiro procura um trecho contíguo a partir de `nextAllocation`, senão junta trechos. Arquivos com
  mais de 8 extents ganham registros na árvore de extents overflow.
- **Catálogo**: registros de arquivo/pasta e threads, valência e `folderCount` (quando a raiz usa
  `kHFSHasFolderCountMask`), contadores e `nextCatalogID` do cabeçalho, datas (UTC desde 1904),
  permissões `_unknown` (99) como os volumes externos do macOS. Nomes vão para o disco na decomposição
  canônica (NFD do Unicode 17, fora as faixas U+2000–2FFF, U+F900–FAFF e U+2F800–2FAFF, como na TN1150; hangul
  em jamos; marcas em ordem canônica; tabela `kernel/fs/nfd_tab.inc`) e `:` do VFS volta a ser `/`. Na leitura,
  `utf8_compose` (`dfs.c`) faz a composição canônica (UAX #15, com as exclusões; `nfc_tab.inc`). As duas tabelas
  saem de `tools/gen-nfc-tab.py`. Até 14/dez/2026 só 54 acentos latinos eram decompostos: um nome com dakuten,
  hangul, vietnamita ou `ş ğ č` gravado pelo mOS aparecia na listagem do macOS, mas não abria (nem `lstat`).
  Comparação de nomes: binária no HFSX case-sensitive (`kHFSBinaryCompare`); sem diferenciar
  maiúsculas no HFS+, com a dobra de caixa do HFS+ escrita para latim, grego, cirílico e largura total.
- Sobrescrever um arquivo comprimido (decmpfs) o descomprime: tira a flag `UF_COMPRESSED`, o atributo
  `com.apple.decmpfs` e o resource fork. Apagar remove também os atributos estendidos do arquivo.
- **Estado "desmontado"**: o bit `kHFSVolumeUnmountedBit` fica ligado enquanto não há operação em
  andamento (cada sync em repouso liga; a 1ª operação seguinte desliga na mesma transação). Assim um
  desligamento sem ejetar não pede fsck. Um volume sem journal que não foi desmontado direito (ou
  marcado inconsistente/travado) monta só leitura.

Limitações conhecidas:
- Hard links: gravar num link grava no inode; apagar um link que faz parte de uma cadeia de links
  (`kHFSHasLinkChainMask`) é recusado. Hard links de pasta não são tratados.
- Volumes dentro de um wrapper HFS (discos muito antigos) ficam só leitura.
- Arquivos especiais (catálogo etc.) não usam extents overflow ao crescer.
- O VFS do mOS compara nomes com diferença de maiúsculas e o FAT/HFS+ sem: criar `A.txt` ao lado de
  `a.txt` pelo VFS substitui o mesmo arquivo no disco.

## Atributos estendidos no HFS+

- O driver grava e lê xattrs na árvore de atributos (`hfsplus_wr.c`: `hfs_wr_setxattr`/`hfs_wr_removexattr`;
  `hfsplus.c`: `getxattr`/`listxattr` das `dfs_ops`): inline (0x10) quando cabe em meio nó, senão em blocos próprios
  (0x20, com registros 0x30 para extents além de 8); nomes UTF-8 em UTF-16; o catálogo marca
  `kHFSHasAttributesMask` (e `kHFSHasSecurityMask` para a ACL em `com.apple.system.Security`).
- Volume sem árvore de atributos: ela é criada na mesma transação (nós de 8 KiB, como o newfs_hfs).
- `com.apple.FinderInfo` são os 32 bytes do registro do catálogo e `com.apple.ResourceFork` é o fork de recurso,
  como no macOS; `com.apple.decmpfs` não aparece no `listxattr`.
- O VFS lê os xattrs do volume no primeiro uso do vnode e grava pelo driver antes de mudar a RAM
  (`vfs_bridge.c`: `vfs_xattr_load`, `vol_xattr_write`); arquivo novo ainda pendente vai ao disco antes do atributo.
  Gravar em FAT devolve `ENOTSUP`; a leitura vem do AppleDouble `._` (ver FAT acima).
- Leitura como o xnu (`hfs_zero_hidden_fields`): o `com.apple.FinderInfo` sai sem `document_id`, `date_added` e
  `write_gen_counter` (bytes 16–23 e 28–31), o de link simbólico sem tipo/criador, e um FinderInfo todo zero é
  ausente (`ENOATTR`). Hard link (`hlnk`/`hfs+` apontando para `iNode<N>`) mostra o modo, o dono, as flags, as datas
  e o FinderInfo do inode, não os do registro do link.
- APFS (só leitura) passou a ter `getxattr`/`listxattr` (embutidos e em stream), dono, flags e as quatro datas do
  inode; `com.apple.decmpfs`, `com.apple.fs.symlink` e o fork de recurso de arquivo comprimido ou vazio ficam ocultos.
- Testes: `sh tools/hfsxattr_test.sh` (79: inline, 300 KiB em fork, nome com acento, substituir, pasta, raiz,
  FinderInfo, ResourceFork, remover, remontar e reler, volume sem a árvore, `volimg check` limpo) e
  `sh tools/volxattr_test.sh` (10: VFS + ponte + driver; FAT recusa; arquivo pendente).

## Modo, dono, flags, datas e links simbólicos no HFS+

- Leitura: o `dnode` traz dono, `st_flags` (ownerFlags | adminFlags << 16; `UF_HIDDEN` = `kIsInvisible` do
  FinderInfo) e as datas de criação, mudança de atributos e acesso; a ponte copia tudo para o vnode ao espelhar
  (dono 99, o `_unknown` dos volumes externos, aparece como o usuário do mOS).
- Gravação: chmod, chown, chflags e utimes num volume gravam no catálogo pelo driver (`hfs_wr_setattr`, numa
  transação) antes de a RAM mudar; arquivo ainda pendente vai ao disco antes.
- Links: um link do mOS (`#mOS-link:<alvo>`) gravado num volume HFS+ vira link simbólico de verdade (tipo `slnk`,
  criador `rhap`, modo 0120755, alvo no fork de dados), que o macOS lê como link.
- Testes: `sh tools/hfsxattr_test.sh` (99) e `sh tools/volxattr_test.sh` (19).

## TRIM (blk_discard)

Blocos soltos (apagar, truncar, substituir) viram `blk_discard()` no SSD (`kernel/dev/storage.c`, ATA DATA SET
MANAGEMENT no AHCI), juntando faixas contíguas. Nunca antes da hora: o FAT anota os clusters em `free_chain` e só
descarta em `fat_sync`, depois que a FAT nova foi gravada e só os que continuam livres; o HFS+ anota em
`blocks_mark` e descarta no fim do `tx_commit` (journal, bitmap e B-trees já no lugar), só o que o bitmap ainda dá
como livre; `tx_abort` esquece a lista. Uma queda antes do flush nunca deixa arquivo apontando para bloco zerado.
Teste: `tools/fattrim_test.c` (FAT: descarte só de cluster livre na FAT do disco, depois da FAT gravada, vizinhos e
reaproveitados intactos) e o `voltest` com o descarte zerando os bytes (210 verificações + `volimg check` + a queda
simulada em 29 pontos).

## Testes

Ferramentas no host (Windows, sem WSL/fsck; também no Linux com gcc, ver abaixo): `tools/volimg.c` é independente dos drivers do kernel
(formata, verifica e lê); `tools/voltest.c` roda os drivers reais (`dfs` + `fat.c` + `hfsplus*.c`).

```
zig cc -O2 -target x86_64-windows-gnu tools/volimg.c -o build/volimg.exe -lshell32
zig cc -target x86_64-windows-gnu -O1 -DMOS_HOST_TEST -Ikernel/include -Itools tools/voltest.c kernel/fs/{apfs,blkdev,bzip2,dfs,dmg,hfsplus,hfsplus_wr,inflate,lzfse,xz,fat}.c -o build/voltest.exe

volimg mkdisk t.img 160 fat32:MOSFAT:40 fat16:CARTAO:20 fat12:DISQUETE:4 hfs:Mac:30 hfsx:Caixa:30 hfsj:Jornal:30
voltest t.img                 # 209 verificações: criar, substituir, truncar, acentos, 300 arquivos, mover,
                              # renomear, rm -r, remontar e reler, arquivo fragmentado com extents overflow
volimg check t.img            # fsck independente: B-trees (ordem, índices, irmãos, mapa de nós), catálogo
                              # (threads, valência, folderCount, contadores), extents x bitmap, journal, FAT
                              # (cadeias, cruzados, perdidos, LFN, ".", "..", cópias da FAT)
volimg jinject j.img 1 /seed.txt "JOURNAL REPETIDO."   # transação pendente no journal (queda simulada)
voltest j.img --mount         # o mount repete o journal: seed.txt mostra o texto novo
voltest c.img --crash build/volimg.exe   # corta a energia depois de k escritas (k = 1..29) no meio de
                              # gravar+renomear; a cada k remonta, confere atomicidade e roda o check
volimg ls t.img 4 | volimg cat t.img 4 "/caminho"
```

No Linux:

```
S="kernel/fs/apfs.c kernel/fs/blkdev.c kernel/fs/bzip2.c kernel/fs/dfs.c kernel/fs/dmg.c kernel/fs/hfsplus.c kernel/fs/hfsplus_wr.c kernel/fs/inflate.c kernel/fs/lzfse.c kernel/fs/xz.c kernel/fs/fat.c"
gcc -O1 -D_FILE_OFFSET_BITS=64 tools/volimg.c -o /tmp/volimg
gcc -O1 -D_FILE_OFFSET_BITS=64 -DMOS_HOST_TEST -Ikernel/include -Itools tools/voltest.c $S -o /tmp/voltest
gcc -O1 -DMOS_HOST_TEST -Ikernel/include -Itools tools/fattrim_test.c $S -o /tmp/fattrim
gcc -O1 -D_FILE_OFFSET_BITS=64 -DMOS_HOST_TEST -Ikernel/include -Itools tools/fatcat.c kernel/fs/fat.c -o /tmp/fatcat
```

O `voltest`, o `fatcat` e o `fattrim_test` usam `blk_read`/`blk_write` diretos (sem o `fs/pcache.c`).

No QEMU (`run.ps1`/`qemu-test.ps1` sem `-Persist` usam `-snapshot`: as escritas não chegam ao arquivo):

```
volimg mkdisk build-vol\dados.img 200 fat32:MOSFAT:50 fat16:CARTAO:30 hfs:MacHD:50 hfsj:Jornal:50
tools\qemu-test.ps1 -OutDir build-vol -Persist -NvmeDisk <caminho>\dados.img -Steps "wait:45000;shot:x"
volimg check build-vol\dados.img
```

> **Mudança posterior (assistente de instalação).** O kernel não tem mais o autoteste `vol_selftest` (nem o `install_selftest`
> nem o autoteste de escrita do AHCI por "assinatura"): eles gravavam em qualquer volume/disco que os acionasse. Além disso,
> **nenhum disco físico é gravável por padrão**: `kernel/dev/storage.c` só deixa os drivers (AHCI, NVMe, USB MSC) emitirem
> comandos de escrita dentro de faixas liberadas explicitamente (`storage_grant_write`): a partição do sistema instalado, o
> pendrive Live depois do consentimento do usuário, ou o alvo de uma instalação depois da confirmação digitada. Por isso, no
> estado atual, volumes de OUTROS discos aparecem em `/Volumes` **somente leitura** até o usuário consentir **por volume** (cadeado
> no app Arquivos; `vol_enable_write` em `vfs_bridge.c`): só a faixa daquele volume é liberada, até ejetá-lo; partições EFI, o disco do
> sistema, HFS+ com journal pendente e qualquer caso com origem não identificada são recusados. O texto abaixo descreve o comportamento e os testes da época em que os volumes eram graváveis.

O autoteste (`vol_selftest`, removido) gravava pelo VFS — o mesmo caminho do msh e dos apps —:
pasta, nome com acentos, 60 arquivos, 1 MB truncado para 300 KB, append, renomear, mover pasta,
apagar pasta com conteúdo, mover da pasta pessoal para o volume e de volta, e um arquivo pendente na
hora de ejetar. Resultado em 7/nov/2026: 4 volumes OK, ejeção OK, `volimg check` com 0 erros, conteúdo
conferido byte a byte. Também pelo Terminal (msh, via QMP): `echo > arquivo`, `mkdir`, `mv`, `rm` e
`cat` em `/Volumes/...`, desligando o QEMU sem ejetar: 0 erros e 0 avisos no `volimg check`.

### O macOS como oráculo (`tools/fs_macos_oracle_test.sh`, só no Mac)

Desde 14/dez/2026 o macOS confere os drivers, sem depender do `volimg check` (que foi escrito junto com o driver).
`bash tools/fs_macos_oracle_test.sh <dir>` (ou `MOS_FS_ORACULO=1` no `tools/build.sh`; ~2 min, anexa imagens com o
`hdiutil` e desanexa no fim):

1. **mOS grava, macOS confere.** `volimg mkdisk` + `voltest` (FAT32, FAT16, HFS+, HFSX, HFS+J); `fsck_msdos -n` nos dois
   FAT e `fsck_hfs -fn` nos três HFS; depois monta só leitura e compara a árvore que o macOS vê com a que o `tools/fsoracle.c`
   (os drivers do kernel no host) lê: caminho, modo, tamanho, CRC32, mtime, flags, alvo de link e cada xattr.
2. **macOS grava, mOS lê.** Uma árvore com acentos, japonês, coreano, vietnamita, emoji, nome de 255 bytes, 30 níveis,
   400 arquivos, hard link, links simbólicos (um quebrado), modos 755/600, xattrs pequenos e de 20000 bytes,
   FinderInfo, ResourceFork, `chflags hidden`, `touch -t`, arquivo esparso e arquivo fragmentado vai para HFS+, HFSX,
   APFS e APFS case-sensitive (`hdiutil -srcfolder`, mais `ditto --hfsCompression` e um clone `cp -c` alterado no APFS)
   e para FAT32 (`cp -X`, `xattr -w`, `chflags hidden`/`uchg`). Cada imagem é comparada em RAW, UDZO, UDBZ, ULFO e ULMO.
   No FAT o modo e o mtime ficam fora (`--sem-modo --sem-mtime`: o msdosfs mostra a máscara da montagem e arredonda a hora).
3. O manifesto (`tools/fs_oracle_manifest.py`) também abre cada nome pela forma NFC, como um app faria. Um nome que
   o macOS lista mas não abre vira uma linha `!` e conta como diferença.

Placar medido em 14/dez/2026 (host macOS arm64, Darwin 27.2): **33 ok, 0 falha(s)**. FAT gravado pelo mOS: 330/330
entradas iguais; HFS gravado pelo mOS: 496/496; os `fsck` limpos. Feitos pelo macOS: HFS+ e HFSX com 928 entradas, APFS e
APFS case-sensitive com 930 e FAT32 com 1370, 0 diferenças em cada um dos 5 formatos de imagem. Com o `hfsplus_wr.c`
anterior a essa data, o macOS não abria 3 dos 5 nomes de `/Nomes` gravados pelo `voltest`.

Também no host: `bash tools/nfc_compose_test.sh <dir>` compara o `utf8_compose` com o `unicodedata.normalize('NFC')` do
Python: todos os caracteres com decomposição canônica, as 11 172 sílabas hangul e 40 000 nomes aleatórios em NFD e NFC.
Resultado: 64 431 nomes, 0 falhas (Unicode 17.0.0). `voltest` com os nomes novos: 232 verificações, 0 falhas.

Não verificado: leitura pelo Windows/Linux; os mesmos volumes dentro da VM (o oráculo roda os drivers no host,
sem o `pcache.c`, o `vfs_bridge.c` e o NVMe; nada disso rodou no QEMU nesta rodada); APFS comprimido com
LZFSE/LZVN além do que o `ditto` gerou; AppleDouble gravado pelo mOS; renomear ou apagar um arquivo no FAT não leva junto o
`._` dele. A busca do inode de cada hard link do HFS+ percorre a pasta privada inteira (O(n) por link).
