# Sistemas de arquivos, tabelas de partição e imagens de disco

Os drivers ficam em [kernel/fs/](../../../kernel/fs/). Cada um implementa um `dfs_ops` (abrir volume, listar, ler e,
quando dá, gravar). Quem escolhe o driver e monta em `/Volumes` é [dfs.c](../../../kernel/fs/dfs.c). Quem espelha o volume
na árvore do VFS é [vfs_bridge.c](../../../kernel/fs/vfs_bridge.c) (ver [volumes-externos.md](volumes-externos.md)).

## Resumo

| Formato | Arquivo | Leitura | Escrita | Testado onde |
|---|---|---|---|---|
| FAT12/16/32 + LFN | [fat.c](../../../kernel/fs/fat.c) | sim | sim (partição EFI só leitura) | host (`voltest`, `fattrim_test`, `updimg`), QEMU (volume do sistema em todo boot) |
| HFS+ / HFSX | [hfsplus.c](../../../kernel/fs/hfsplus.c), [hfsplus_wr.c](../../../kernel/fs/hfsplus_wr.c) | sim | sim, com journal | host (`voltest`, `hfsxattr_test.sh`) |
| APFS | [apfs.c](../../../kernel/fs/apfs.c) | sim | **não** | host (`voltest`) |
| UDIF `.dmg` e imagem crua | [dmg.c](../../../kernel/fs/dmg.c) | sim | crua e UDRW | host (`dmgrw_test.sh`) |
| GPT, APM, MBR | [dfs.c](../../../kernel/fs/dfs.c) (`probe_disk`), [gpt.c](../../../kernel/fs/gpt.c), [partscan.c](../../../kernel/fs/partscan.c) | sim | GPT (só o instalador) | `unit_tests.c` (`test_partscan`, `test_gpt_layout`) |

Os resultados dos testes de host estão em [README.md](README.md#testes-da-área). Nenhum deles foi reexecutado no Mac nesta
revisão do manual, salvo onde a tabela do README diz.

## Detecção

`probe_disk` lê a tabela de partições nesta ordem:

1. **GPT**, até 128 entradas;
2. **APM** (Apple Partition Map, discos e `.dmg` antigos do Mac);
3. **MBR**, as 4 primárias.

Para cada partição, `probe_volume` tenta **APFS**, depois **HFS+**, depois **FAT**. O primeiro que reconhece o superbloco
fica. Um disco sem tabela é tratado como um volume só.

## FAT ([fat.c](../../../kernel/fs/fat.c))

- FAT12, FAT16 e FAT32, nomes longos (LFN em UTF-16) e nomes 8.3.
- **`fat_replace`**: troca o conteúdo de um arquivo sem copiar dados. O único passo que muda o destino é regravar a entrada
  de diretório dele com a cadeia e o tamanho da cópia nova. Depois a entrada da cópia sai e a cadeia antiga é liberada. Uma
  queda entre os dois passos deixa duas entradas na mesma cadeia, e chamar de novo reconhece e termina. É o que o
  `.vfsmeta`, a atualização e o `persist` usam.
- Partições do tipo EFI System montadas em `/Volumes` ficam só leitura.
- `fat_set_system`: o volume de onde o sistema subiu não aparece em `/Volumes`. Ele já é a própria árvore `/`.
- `fat_format`: formata FAT32 em partições de 33 MB a 2 TB (o instalador usa).
- TRIM: os clusters liberados vão para `blk_discard` ([fattrim_test.c](../../../tools/fattrim_test.c)).

## HFS+ ([hfsplus.c](../../../kernel/fs/hfsplus.c), [hfsplus_wr.c](../../../kernel/fs/hfsplus_wr.c))

Leitura:

- HFS+ e HFSX (sensível a maiúsculas), inclusive dentro do *wrapper* HFS antigo;
- arquivos comprimidos por `decmpfs` (zlib, LZVN e LZFSE, no xattr ou no resource fork);
- hard links de arquivo (os nós `iNode` da pasta privada).

Escrita (`hfsplus_wr.c`):

- transações com journal no formato do xnu, B-trees do catálogo, das extensões e dos atributos, xattrs;
- só em disco gravável, e só depois do consentimento por volume ([volumes-externos.md](volumes-externos.md));
- um journal pendente que não dá para reproduzir faz o `enable_write` falhar, e o volume fica só leitura.

## APFS ([apfs.c](../../../kernel/fs/apfs.c))

Só leitura. Lê o container, o volume e a árvore de objetos. Suporta hard links, links simbólicos, xattrs e arquivos
comprimidos por `decmpfs`. **Volumes criptografados são ignorados**: não montam e não pedem senha. Não há snapshots,
clones de arquivo nem escrita.

## `.dmg` ([dmg.c](../../../kernel/fs/dmg.c))

- **UDIF** (o `.dmg` comum): blocos crus, zerados, ADC, zlib, bzip2, LZFSE e LZMA/xz.
- **`dmg_open_rw`**: imagem crua (`.img`, `.dmg` UDRW) aberta para escrita. Os CRC32 do UDIF são recalculados ao gravar.
- Formatos comprimidos (UDZO, UDBZ, ULFO, ULMO) são só leitura.
- Como a imagem vira um volume montável está em [volumes-externos.md](volumes-externos.md#imagens-dmg-e-img).

## Partições

### Leitura crítica: [partscan.c](../../../kernel/fs/partscan.c)

É o leitor que o instalador e o assistente usam. É só leitura, e qualquer coisa fora do padrão vira `PT_BAD`: CRC da GPT,
cópia de backup diferente, entradas sobrepostas, partição fora do disco. Ele identifica o sistema de arquivos de cada
partição (`FSK_*`), calcula os espaços livres alinhados a 1 MiB e guarda um `snap`: o SHA-256 dos metadados lidos. Antes de
gravar, o instalador relê e compara o `snap`. Se o disco mudou entre a escolha e a gravação, a instalação para.

### Escrita: [gpt.c](../../../kernel/fs/gpt.c)

| Função | O que faz |
|---|---|
| `gpt_create` | cria uma GPT nova com 1 a 4 partições. Apaga a tabela anterior |
| `gpt_add_partition` | acrescenta uma partição num espaço livre de uma GPT válida, com o backup correto |
| `gpt_create_single_esp` | GPT com uma ESP só |

Não existe redimensionar, mover nem apagar uma partição isolada.

## Testes

Scripts e programas de host em [tools/](../../../tools/):

- [voltest.c](../../../tools/voltest.c) + [volimg.c](../../../tools/volimg.c): `volimg` cria discos de teste (`mkdisk`) e confere
  a consistência (`check`); `voltest` monta FAT, HFS+ e APFS e lê/grava. O comentário de uso é para `zig cc` com alvo
  Windows.
- [hfsxattr_test.sh](../../../tools/hfsxattr_test.sh), [volxattr_test.sh](../../../tools/volxattr_test.sh): xattrs gravados em
  HFS+ e pela ponte.
- [dmgrw_test.sh](../../../tools/dmgrw_test.sh): `.dmg` gravável, CRC32 e remontagem.
- [fattrim_test.c](../../../tools/fattrim_test.c): TRIM dos clusters liberados.
- [updimg.c](../../../tools/updimg.c) `trocar`: corta as escritas depois da k-ésima, para todo k, no meio de duas
  `fat_replace`, remonta e confere que cada arquivo é a versão velha ou a nova inteira
  ([../../atualizacao.md](../../atualizacao.md)).

Nesta revisão, no Mac arm64: `hfsxattr_test.sh` e `volxattr_test.sh` não linkam (símbolos fracos que o linker do macOS não
aceita sem definição), e `dmgrw_test.sh` não acha `lzma.h` (o liblzma do Homebrew fica em `/opt/homebrew`, fora do caminho
padrão). Os scripts foram escritos para Linux/gcc.
