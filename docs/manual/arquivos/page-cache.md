# Page cache e I/O assíncrono

Arquivo: [kernel/fs/pcache.c](../../../kernel/fs/pcache.c). Interface em [kernel/include/fs.h](../../../kernel/include/fs.h)
(`blk_read`, `blk_write`, `blk_flush`, `pcache_*`, `blk_aio_*`, `aio_*`).

Toda leitura e escrita de bloco do kernel (FAT, HFS+, APFS, `.dmg`, `persist`, instalador) passa por `blk_read` e
`blk_write`. Não há caminho que fale direto com o driver, exceto o log de boot ([bootlog.c](../../../kernel/fs/bootlog.c)),
que grava setores inteiros sem cache de propósito.

## Organização

| Parâmetro | Valor | Nome no código |
|---|---|---|
| Tamanho da página | 4 KiB | `PG` |
| Baldes da tabela hash | 1024 | `HT` |
| Páginas no total | **256 (1 MiB)** | `MAX_PAGES` |
| Janela máxima de readahead | 32 páginas (128 KiB) | `RA_MAX` |
| Páginas sujas gravadas por `pcache_tick` | até 32 | `pcache_tick` |

O cache é **um só, indexado pelo disco físico**: uma partição sobe pelos pais (`root_of`) somando `base`, e a página é
guardada pelo deslocamento absoluto no disco. Duas partições do mesmo disco compartilham o cache sem duplicar páginas.

O cache é pequeno (1 MiB) porque o conteúdo dos arquivos já fica na RAM do VFS (orçamentos de 48 MiB no sistema e 32 MiB em
`/Volumes`, ver [vfs.md](vfs.md#sob-demanda)). Aqui ficam principalmente metadados: FAT, B-trees, diretórios.

## Leitura

- `blk_read` confere a faixa contra o tamanho do dispositivo que pediu e nunca passa do fim dele. A partição vizinha não
  entra no readahead.
- **Readahead adaptativo** por disco: na 2ª leitura sequencial (a que começa onde a anterior terminou), a janela vale 1
  página. A cada leitura sequencial seguinte ela dobra, até 32. Uma leitura fora de sequência zera a janela.
- Páginas que faltam em sequência são lidas num pedido só ao driver (`load_run`), e o laço para no primeiro "buraco" já
  quente.

## Escrita (writeback)

- `blk_write` copia para a página e a marca suja. **O disco só muda** em `blk_flush` (do dispositivo inteiro), em
  `pcache_tick` (até 32 páginas por chamada, chamado pelo `persist_tick`) ou em `aio_fsync`.
- **A política de escrita é conferida na entrada** (`policy_ok` → `storage_write_ok`), não só no driver. Com writeback, uma
  recusa só no driver apareceria no flush, sem erro para quem gravou, e a página ficaria suja para sempre. Dispositivos que
  não são disco físico registrado (imagem em RAM, `.dmg` aberto como arquivo) não passam pela política
  (`storage_disk_index(root) < 0`). A política está em [../drivers/armazenamento.md](../drivers/armazenamento.md).
- `blk_flush` grava as páginas sujas daquele dispositivo (a página que cruza a fronteira com o vizinho entra) e chama o
  `flush` do driver (FLUSH CACHE no AHCI, Flush no NVMe).

## Despejo

`evict_one` escolhe a página **limpa e válida** com o `stamp` mais antigo (LRU por relógio lógico). Se todas estão sujas,
grava a suja mais antiga e a despeja. Uma página com `valid == 0` está sendo carregada agora e nunca sai. Essa regra entrou
no commit `c80c00a8` ("page cache sem despejo da página em carga").

`pcache_drop` grava as páginas sujas de um disco raiz e as libera. É chamado por `blk_release` quando um dispositivo sem
pai (um disco ou uma imagem aberta) é liberado.

## I/O assíncrono

Três tipos de tarefa (`job_t.kind`):

1. **bloco** (`blk_aio_submit`, `blk_aio_error`, `blk_aio_return`), para o kernel;
2. **POSIX sobre dispositivo** (`aio_read`, `aio_write`, `aio_fsync`, `aio_error`, `aio_return`, `aio_suspend`), com o fd
   amarrado ao dispositivo por `aio_bind` (até 32 amarrações);
3. **memória**, usado pela syscall `SYS_AIO` (96) para o `aio_*` dos processos (`aio_mem_submit`, `aio_mem_poll`,
   `aio_mem_take`, `aio_mem_fsync`).

Submeter e consultar não bloqueiam. Quem completa as tarefas é `aio_pump`, chamado no fim de cada `pcache_tick`.
`aio_suspend` espera em fatias de 1 ms e respeita sinal e timeout.

`pcache_stats` devolve acertos, faltas, páginas de readahead e leituras/bytes no dispositivo.

## Testes

| Teste | O que faz | Resultado nesta revisão (Mac arm64, Apple clang 21, 13 dez. 2026) |
|---|---|---|
| [tools/pcache_hosttest.c](../../../tools/pcache_hosttest.c) | cache, writeback e aio sobre arquivos temporários | `ok` (64 leituras/256 KiB antes; 5 leituras depois; hits 64, misses 72, ra 1887) |
| [tools/pcache_pread_host.c](../../../tools/pcache_pread_host.c) | 200 mil leituras de tamanhos e padrões variados, pelo disco e por uma partição filha com base 1 MiB, comparadas com `pread` | `ok: 200000 leituras iguais ao pread`, sobre uma imagem aleatória de 64 MiB |

Comandos (da raiz do repositório; o segundo exige um arquivo de imagem como argumento):

```sh
gcc -std=gnu11 -O1 -w -DMOS_HOST_TEST -Itools -Ikernel/include -I. tools/pcache_hosttest.c kernel/fs/pcache.c -o /tmp/pch && /tmp/pch
gcc -std=gnu11 -O1 -w -DMOS_HOST_TEST -Itools -Ikernel/include -I. tools/pcache_pread_host.c kernel/fs/pcache.c -o /tmp/pcpr
dd if=/dev/urandom of=/tmp/rand.img bs=1m count=64 && /tmp/pcpr /tmp/rand.img
```

Sem o argumento, o `pcache_pread_host` abre o fd −1 e imprime `blk_read falhou`: não é um defeito do cache.
