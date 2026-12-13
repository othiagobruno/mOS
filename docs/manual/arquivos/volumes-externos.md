# Volumes externos, `/Volumes` e imagens de disco

Todo disco que não é o de origem do sistema, e toda imagem `.dmg`/`.img` aberta, aparece em `/Volumes/<rótulo>`. O código
fica em [kernel/fs/dfs.c](../../../kernel/fs/dfs.c) (detecção e montagem) e
[kernel/fs/vfs_bridge.c](../../../kernel/fs/vfs_bridge.c) (espelho no VFS, escrita, consentimento, ejetar).

## Montagem

| Quando | Quem | O que monta |
|---|---|---|
| Boot, depois do `vfs_init` | `dfs_mount_all` ([vfs_bridge.c](../../../kernel/fs/vfs_bridge.c)) | toda `.dmg`/`.img` achada na árvore do sistema, até profundidade 8, **só leitura** (`dfs_mount_memory`) |
| Boot, em seguida | `storage_mount_all` ([kernel/dev/storage.c](../../../kernel/dev/storage.c)) | cada partição de cada disco registrado (AHCI, NVMe, USB), via `dfs_mount_disk` |
| Duplo clique numa imagem, `hdiutil attach` | `vfs_mount_file_ex`, `SYS_IMGATTACH` (54) | a imagem, gravável ou não (abaixo) |

O volume de origem do sistema não aparece em `/Volumes` (`fat_set_system`). Ele já é `/`. Discos virtio não são vistos:
o kernel só tem AHCI, NVMe e USB mass storage ([../drivers/armazenamento.md](../drivers/armazenamento.md)).

O conteúdo do volume é espelhado sob demanda: `vfs_lookup` cria os nós das pastas que alguém abre e carrega os arquivos
pequenos. Acima de 16 MiB o arquivo fica paginado. O conteúdo carregado entra numa LRU de 32 MiB (`CACHE_BUDGET`), e o
maior arquivo carregado inteiro tem 1 GiB (`MAX_FILE_LOAD`). Ver [vfs.md](vfs.md#sob-demanda).

## Escrita: negada por padrão, liberada por volume

Um volume de disco físico monta **só leitura**, também no Live. Para gravar, o usuário pede no app Arquivos e confirma o
alerta "Permitir que o mOS grave em “X”?" ([kernel/apps/arquivos.c](../../../kernel/apps/arquivos.c), `ask_volume_write`).
O texto do alerta avisa que não há criptografia nem como desfazer.

`vol_enable_write` ([vfs_bridge.c](../../../kernel/fs/vfs_bridge.c)) recusa, nesta ordem, com a mensagem no log serial:

1. não é um volume;
2. o formato não tem `enable_write` (APFS, imagens comprimidas): "este formato de volume só pode ser lido";
3. não é disco físico registrado;
4. **a origem do sistema não é `TRUSTED`**: nenhum volume é liberado ([live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md#origem-confiável));
5. o disco é o de origem do sistema ("use a persistência do assistente");
6. o hardware é protegido contra gravação;
7. já há 8 volumes liberados (`MAX_CONSENTS`);
8. a política de armazenamento recusa a faixa (por exemplo, no modo seguro do primeiro boot, `storage_seal`);
9. o driver não consegue abrir para escrita: partição EFI, journal HFS+ pendente, formato sem suporte.

Liberado, o volume recebe `storage_grant_write` **só da faixa da partição dele**, nunca do disco inteiro. Ejetar revoga a
faixa (`consent_revoke`). A liberação não sobrevive ao reboot.

### Como as mudanças chegam ao disco

O VFS continua sendo a cópia de trabalho em RAM. Os ganchos do `persist` chamam `vol_mark`, `vol_delete` e `vol_move`:

- pastas criadas, apagadas e movidas vão para o disco na hora;
- arquivos alterados ficam sujos e são gravados inteiros cerca de 1,5 s depois da última mudança (`VOL_SYNC_DELAY_MS`,
  `vol_tick`), ao ejetar ou no `persist_sync` (desligar, reiniciar);
- mover um arquivo para fora do volume carrega o conteúdo inteiro na RAM antes.

Formatos graváveis: FAT ([fat.c](../../../kernel/fs/fat.c)) e HFS+ com journal ([hfsplus_wr.c](../../../kernel/fs/hfsplus_wr.c)).

### Ejetar

`vfs_eject` grava o pendente (`vol_flush`). **Se a gravação falha, o volume não é ejetado.** Depois tira os nós da LRU,
remove a pasta de `/Volumes`, gera o evento de desmontagem (FSEvents), revoga o consentimento e desmonta. O app Arquivos
fecha antes as janelas e o diretório atual do Terminal que estejam dentro do volume (`eject_volume`). `SYS_IMGDETACH` (55),
`hdiutil detach` e `DADiskUnmount` usam o mesmo caminho. O volume do sistema dá `kDAReturnNotPermitted`.

## Imagens `.dmg` e `.img`

`vfs_mount_file_ex(f, readonly)`:

- Monta **gravável** uma imagem crua ou UDRW, como o macOS, **salvo** com `readonly` (`hdiutil attach -readonly`,
  `MOS_IMG_RDONLY`) ou quando o `.dmg` está dentro de um volume só leitura.
- Formatos comprimidos (UDZO, UDBZ, ULFO, ULMO) montam só leitura.
- A imagem montada é uma cópia na RAM. Um `.dmg` dentro de outro volume é lido até 512 MiB.
- Ao gravar, o [dmg.c](../../../kernel/fs/dmg.c) entrega a imagem inteira, com os CRC32 corrigidos, a `image_sink`. Ela
  substitui o conteúdo do arquivo `.dmg` no VFS e chama `persist_mark`. A partir daí o `.dmg` segue o caminho normal:
  vai para o disco se estiver num volume liberado ou no sistema com persistência ligada. **No Live efêmero, as mudanças
  num `.dmg` ficam só na RAM.**

`/usr/bin/hdiutil` ([userland/cli-macos/hdiutil.c](../../../userland/cli-macos/hdiutil.c)) faz `attach`, `detach`, `info`
pelo kernel e `imageinfo`, `verify`, `create` (HFS+, JHFS+, HFSX, FAT32; formatos UDRW, UDRO, UDZO, ULFO, ULMO, UDTO) e
`convert` no próprio processo ([userland/pkg/udif.c](../../../userland/pkg/udif.c), `volfmt.c`). Os discos de `/Volumes`
aparecem como `/dev/disk<N>s1` (N ≥ 2), na ordem do `getfsstat`. O DiskArbitration da libSystem
([userland/libsystem/diskarb.c](../../../userland/libsystem/diskarb.c)) usa os mesmos nomes.

## O disco de apps (`apps.img`)

`build/apps.img` é um disco de dados com GPT, uma partição Microsoft basic data e FAT32 rotulado `MOS-APPS`
(`mkimg --dados MOS-APPS`, [imagem-mkimg.md](imagem-mkimg.md)). Não tem `\mOS\`, manifesto nem chave, então o kernel
nunca o trata como disco de sistema. No QEMU ele entra como NVMe:

```
-drive file=build/apps.img,format=raw,if=none,id=apps -device nvme,drive=apps,serial=apps
```

e os apps aparecem em `/Volumes/MOS-APPS/Aplicativos` ([../../disco-de-apps.md](../../disco-de-apps.md)).

## Testes

| Teste | Cobre | Estado nesta revisão |
|---|---|---|
| [tools/voltest.c](../../../tools/voltest.c) + [volimg.c](../../../tools/volimg.c) | montar, ler e gravar FAT/HFS+/APFS | não rodado (comentário de uso para `zig cc` Windows) |
| [tools/volxattr_test.sh](../../../tools/volxattr_test.sh) | xattrs pela ponte | não linka no Mac arm64 |
| [tools/dmgrw_test.sh](../../../tools/dmgrw_test.sh) | `.dmg` gravável e CRC32 | no Mac, falta o caminho do `lzma.h` do Homebrew |
| [tools/hdiutil_test.sh](../../../tools/hdiutil_test.sh), [diskarb_test.sh](../../../tools/diskarb_test.sh) | `hdiutil` e DiskArbitration | não rodados |

A política que o consentimento usa (escrita recusada sem liberação, aceita só dentro da faixa, recusada de novo depois de
revogar) tem teste dentro do kernel: `test_policy` em [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c), só com
`-DMOS_UNIT_TESTS`. O `vol_enable_write` em si não tem teste automatizado.

## O que não existe

- Escrita em APFS.
- Volumes APFS criptografados (são ignorados).
- Montar em outro ponto que não `/Volumes/<rótulo>`: o `hdiutil` aceita `-mountpoint` e ignora o valor.
- Lembrar o consentimento entre boots.
