# Armazenamento: AHCI, NVMe, USB mass storage e a política de escrita

Esta página cobre os três drivers de disco do kernel e a camada comum que os registra e decide o que pode ser gravado:

| Arquivo | O que faz |
|---|---|
| [kernel/dev/ahci.c](../../../kernel/dev/ahci.c) | SATA por AHCI: IDENTIFY, NCQ com até 32 tags, READ/WRITE DMA EXT sem NCQ, FLUSH CACHE EXT, TRIM, S3 |
| [kernel/dev/ahci_ncq.c](../../../kernel/dev/ahci_ncq.c) + [ahci_ncq.h](../../../kernel/include/ahci_ncq.h) | Contas do NCQ sem MMIO: tags, FIS FPDMA, lote em voo, faixas do TRIM (testável no host) |
| [kernel/dev/nvme.c](../../../kernel/dev/nvme.c) | NVMe: fila de admin, filas de E/S por núcleo, PRP/SGL, MSI-X/MSI/polling, FLUSH |
| [kernel/dev/nvme_xfer.c](../../../kernel/dev/nvme_xfer.c) + [nvme_xfer.h](../../../kernel/include/nvme_xfer.h) | Contas do NVMe sem MMIO: PRP, SGL, fila por CPU, mensagem MSI, janela de comandos (testável no host) |
| [kernel/dev/usb_msc.c](../../../kernel/dev/usb_msc.c) | Pendrive/HD USB: Bulk-Only Transport + SCSI |
| [kernel/dev/storage.c](../../../kernel/dev/storage.c) + [storage.h](../../../kernel/include/storage.h) | Registro de discos físicos, identidade física, política de escrita, modo seguro, `blk_discard` |

Não existe driver de IDE/ATA legado (portas 0x1F0), de virtio-blk nem de SD/eMMC: nenhum arquivo do kernel fala com esses
controladores. O [docs/disco-de-apps.md](../../disco-de-apps.md) já registra "virtio não". No QEMU `q35` isso não atrapalha,
porque `if=ide` liga o disco no controlador AHCI ICH9 embutido da máquina (ver [Testes](#testes-e-onde-rodou)).

## O contrato: `blkdev_t`

Todo disco, partição, imagem `.dmg` ou disco em RAM é um `blkdev_t` ([kernel/include/fs.h](../../../kernel/include/fs.h)):

| Campo | Uso |
|---|---|
| `size` | bytes |
| `read(d, off, buf, len)` / `write(...)` | deslocamento e tamanho em **bytes**, qualquer alinhamento. `write == NULL` = só leitura no hardware |
| `flush(d)` | opcional: esvazia o cache de escrita do dispositivo |
| `discard(d, off, len)` | opcional: TRIM/UNMAP. Só o AHCI preenche |
| `release(d)` | opcional |
| `ctx` | estado do driver |
| `base`, `parent` | partição: deslocamento dentro do pai ([kernel/fs/blkdev.c](../../../kernel/fs/blkdev.c), `blk_slice`) |
| `lbs` | tamanho do bloco lógico do hardware (0 = 512) |

Os drivers aceitam pedidos desalinhados: o AHCI (`disk_read`/`disk_write`), o NVMe (`ns_read`/`ns_write`) e o USB
(`disk_read`/`disk_write` de `usb_msc.c`) leem o setor inteiro e copiam o trecho, ou fazem ler-modificar-gravar.

### Como um disco se registra

1. O driver acha o controlador pela classe PCI (`pci_find_class`, em [kernel/dev/pci.c](../../../kernel/dev/pci.c)): AHCI é
   `01/06` com prog-if `01` (`ahci_init`), NVMe é `01/08` com prog-if `02` (`nvme_init`). O USB MSC é reivindicado pela pilha USB
   (classe de interface `08`, `msc_probe`).
2. Liga bus master (`pci_enable_bus_master`), mapeia o BAR (`vmm_map_mmio`) e aloca a memória de DMA com `dma_alloc`, que
   devolve o virtual e o físico (o kernel mapeia memória em identidade, por isso os drivers podem fazer DMA direto no buffer de
   quem chamou quando `pmm_is_ram()` confirma que é RAM).
3. Preenche o `blkdev_t` e chama `storage_register(dev, nome, descrição)`. Os nomes são `sata<porta>`, `nvme<c>n<nsid>` e
   `usb<slot>`. O limite é `MAX_DISKS` = 16.
4. Logo depois, `storage_set_phys()` grava a identidade física (`diskphys_t`: cadeia PCI da raiz até o controlador, porta SATA,
   NSID ou caminho de portas USB). O [kernel/fs/origin.c](../../../kernel/fs/origin.c) compara isso com o caminho de
   dispositivo UEFI para saber de qual disco o sistema subiu.
5. `storage_mount_all()` (chamado em [kernel/main.c](../../../kernel/main.c) depois do VFS) tenta montar os volumes de cada
   disco em `/Volumes`.

A ordem no boot ([kernel/main.c](../../../kernel/main.c)): `ps2_init`, `usb_init` (o pendrive precisa estar enumerado antes da
persistência), `ahci_init`, `nvme_init`, VFS, `storage_mount_all`; depois do `smp_init`, `nvme_smp_ready` e `ahci_smp_ready`
trocam o polling por interrupção.

## Caminho de um bloco

```mermaid
flowchart TD
    A[VFS / FAT / HFS+ / persist] -->|blk_read / blk_write| B["page cache<br/>kernel/fs/pcache.c<br/>páginas de 4 KiB, readahead, writeback"]
    P["partição: blk_slice<br/>kernel/fs/blkdev.c<br/>(base + parent)"] -->|slice_read/slice_write somam base| B
    A --> P
    B -->|"blk_write: policy_ok → storage_write_ok"| S{{"política de escrita<br/>kernel/dev/storage.c"}}
    B -->|"miss / writeback / blk_flush"| D["disco físico (blkdev raiz)<br/>read / write / flush"]
    D --> AH["ahci.c rw_sectors<br/>storage_write_ok de novo"]
    D --> NV["nvme.c rw_blocks<br/>storage_write_ok de novo"]
    D --> UM["usb_msc.c xfer<br/>storage_write_ok de novo"]
    AH -->|"PRD + FIS em CI/SACT"| DMA1[(DMA do HBA)]
    NV -->|"SQE com PRP/SGL, campainha"| DMA2[(DMA do controlador)]
    UM -->|"CBW / dados / CSW em bulk"| DMA3[(xHCI)]
    DMA1 -->|"PxCI | PxSACT caem, MSI ou leitura"| C1[ahci_reap]
    DMA2 -->|"fase do CQE, MSI-X/MSI ou polling"| C2[reap_q]
    DMA3 -->|"evento de transferência (polling)"| C3[usb_bulk volta]
```

O page cache ([kernel/fs/pcache.c](../../../kernel/fs/pcache.c)) é um só, indexado pelo disco físico (a raiz da cadeia de
partições). Páginas de 4 KiB, até `MAX_PAGES` = 256 em cache, readahead que dobra a janela até 32 páginas em leitura sequencial
e não passa do fim do dispositivo que pediu. A escrita é writeback: `blk_write` só suja a página; o disco muda em `blk_flush`,
`pcache_tick` ou `fsync`. Por isso a política de escrita é checada **na entrada** do cache (`policy_ok` em `blk_write`): se a
recusa viesse só no writeback, quem gravou não veria erro e a página ficaria suja para sempre. `blk_flush` grava as páginas sujas
da faixa e chama o `flush` do disco raiz (FLUSH CACHE EXT, NVMe Flush ou SYNCHRONIZE CACHE).

## Política de escrita (`storage.c`)

Regra: **nenhum disco físico é gravável por padrão.** Cada driver chama `storage_write_ok(root, off, len)` no ponto mais baixo,
o único lugar onde emite o comando de escrita (`rw_sectors` no AHCI, `rw_blocks` no NVMe, `xfer` no USB, e também o
`disk_discard` do TRIM). Nenhum caminho do kernel contorna isso.

| Função | O que faz |
|---|---|
| `storage_grant_write(disk, off, len)` | libera uma faixa em bytes absolutos de um disco registrado. Até `MAX_GRANTS` = 8 faixas |
| `storage_revoke_write(disk, off, len)` | dá `blk_flush` e revoga a faixa liberada exatamente assim |
| `storage_revoke_all()` | revoga todas |
| `storage_write_ok(root, off, len)` | o driver pergunta; aceita se a faixa cabe numa liberação ou numa faixa de log. As 8 primeiras recusas vão ao log serial ("ESCRITA RECUSADA") e todas entram em `storage_denied_writes()` |
| `blk_policy_allows(d)` | usado por `blk_writable()`: um dispositivo "aceita escrita" se alguma faixa liberada o cobre. Imagem/RAM (não registrado) não passa pela política |
| `storage_seal()` | modo seguro: revoga o que havia e faz `storage_grant_write` recusar tudo até o fim do boot |
| `storage_allow_log(disk, off, len)` | registra as faixas do `boot.log` (setores inteiros, até 8); aceitas mesmo com a política lacrada |

Quem libera faixas: [kernel/fs/persist.c](../../../kernel/fs/persist.c) (partição do sistema instalado, pendrive Live depois do
consentimento), [kernel/fs/vfs_bridge.c](../../../kernel/fs/vfs_bridge.c) (`vol_enable_write`: um volume de `/Volumes` depois do
consentimento por volume), [kernel/fs/install.c](../../../kernel/fs/install.c) (alvo da instalação depois da confirmação digitada)
e o teste de unidade em [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c).

**Modo `PRIMEIRO_BOOT`.** Quando o estado do sistema é `SYS_FIRSTBOOT`, o `persist.c` chama `storage_seal()` antes de qualquer
outra coisa. O [kernel/fs/bootlog.c](../../../kernel/fs/bootlog.c) acha os clusters do `\EFI\mOS\boot.log` pela FAT só lendo,
registra as faixas com `storage_allow_log` e grava direto no driver, em setores inteiros, sem page cache. O procedimento está em
[docs/instalar-no-pc.md](../../instalar-no-pc.md).

Nenhum driver tem autoteste de escrita: os antigos (AHCI por "assinatura" no setor 0, USB MSC no fim do disco) foram removidos
porque gravavam em qualquer disco que casasse (comentários no fim de `ahci.c` e `usb_msc.c`).

## AHCI (SATA)

Fonte: [kernel/dev/ahci.c](../../../kernel/dev/ahci.c). A sequência de inicialização e de recuperação de porta foi adaptada do
`RavynAHCIPort` do ravynOS, licença MIT (o aviso está no topo do arquivo).

**Descoberta.** `ahci_init` pega o **primeiro** controlador de classe `01/06/01` (o `abar` é global; o laço tem `break`). Toma o
HBA do firmware (`take_ownership`, BIOS/OS handoff por `BOHC`), liga `GHC.AE` e começa com `GHC.IE` desligado. Para cada porta
em `PI` com `SSTS.DET = 3`: assinatura `0x00000101` vira disco; `0xFFFFFFFF` (disco que o UEFI não inicializou) recebe COMRESET
para mandar a assinatura; qualquer outra (ATAPI, multiplicador de porta) é ignorada com log. Até 8 discos.

**Por porta** (`setup_port`): página de controle de 16 KiB (lista de comandos, FIS recebido, 32 tabelas de comando de 256 bytes)
e um bounce de DMA de 128 KiB. Sem `CAP.S64A`, recusa memória de DMA acima de 4 GiB. `identify` lê modelo, série, firmware,
LBA48 (disco sem LBA48 é ignorado), NCQ (palavra 76 bit 8) e profundidade da fila (palavra 75), TRIM (169 bit 0; 69 bit 5 = lê
zero depois), blocos de faixas por comando (105) e setor lógico maior que 512 (106/117-118).

**E/S** (`rw_sectors`). Com LBA48, pedido de 8 KiB ou mais, buffer par e em RAM (e abaixo de 4 GiB sem S64A), o DMA vai direto
no buffer de quem chamou, até 4 MiB (`DIRECT_MAX`) por PRD. Senão passa pelo bounce, dividido entre as tags da janela. Com NCQ,
até `ntags` comandos READ/WRITE FPDMA QUEUED (`0x60`/`0x61`) entram antes de esperar (`stage_at` grava `PxSACT` e `PxCI`); sem
NCQ, um READ/WRITE DMA EXT (`0x25`/`0x35`) por vez.

**Conclusão do NCQ: `PxCI | PxSACT`.** No NCQ o bit de `PxCI` cai quando o disco *aceita* o comando; os dados só estão no buffer
quando o bit de `PxSACT` cai (Set Device Bits). `ahci_reap` considera ativa a tag com qualquer dos dois bits, e `stage_at` só
reusa uma tag com os dois limpos. Antes de 15 nov. só `PxCI` era olhado e a leitura voltava com o conteúdo anterior do buffer
(commit `c80c00a8`; o sintoma está nas Limitações do [README](../../../README.md)).

**Interrupção.** Até o SMP, conclusão por leitura dos registradores. `ahci_smp_ready` compõe a mensagem com
`nvme_msi_compose` (base do LAPIC do MADT, APIC ID do BSP, vetor `0xE0`), arma a MSI do HBA (`arm_hba_msi`), liga `GHC.IE` e
`PxIE` (DHRS, PSS, DSS, SDBS, TFES) e registra `ahci_on_irq` com `msi_set_handler`. Sem capability MSI, segue lendo `CI`. Com
MSI, `wait_batch` faz `hlt` até a interrupção.

**Erros.** Timeout de 5 s por comando (`CMD_TIMEOUT_MS`); `IS.TFES` ou timeout chamam `recover_port` (para o motor, COMRESET).

**FLUSH e TRIM.** `disk_flush` = FLUSH CACHE EXT (`0xEA`). `disk_discard` = DATA SET MANAGEMENT (`0x06`, feature 1): só setores
inteiros dentro da faixa, `ahci_dsm_pack` monta entradas de LBA 48 bits + até 65535 setores, 64 por bloco de 512 bytes, até 8
blocos por comando. A faixa passa por `storage_write_ok` antes. `blk_discard` ([storage.c](../../../kernel/dev/storage.c)) sobe
pelos pais somando `base` e devolve `false` se o disco não tem `discard` (TRIM é só dica). Quem chama: o FAT no `fat_sync` e o
HFS+ no fim do `tx_commit` ([docs/volumes-graveis.md](../../volumes-graveis.md), seção TRIM).

**Repouso** (`ahci_pm_suspend`/`ahci_pm_resume`, registrados com `pm_register`): s2idle e S3 dão FLUSH; S3 também STANDBY
IMMEDIATE e para os motores; na volta, refaz CLB/FB, COMRESET, espera o disco e reinicia tags e lote. Ver [energia.md](energia.md).

## NVMe

Fonte: [kernel/dev/nvme.c](../../../kernel/dev/nvme.c) e as contas em [nvme_xfer.c](../../../kernel/dev/nvme_xfer.c).

**Descoberta** (`nvme_init` → `setup`): classe `01/08/02`, até 4 controladores (`MAX_CTRL`) e 4 namespaces cada (`MAX_NS`).
Recusa controlador sem o conjunto de comandos NVM ou sem páginas de 4 KiB (`CAP.CSS` bit 37, `MPSMIN`). Desliga e religa o
controlador, cria a fila de admin com profundidade `min(32, MQES)`, IDENTIFY do controlador (modelo, série, firmware, `MDTS`,
número de namespaces, `SGLS`). Namespaces ativos por IDENTIFY CNS 2 (NVMe ≥ 1.1) ou 1..NN. Namespace com metadados separados é
ignorado.

**Filas por núcleo, e por que a fila é recriada.** O `setup` roda antes do `smp_init`, quando o LAPIC ainda não foi mapeado: cria
**uma** fila de E/S em polling e pergunta quantas filas o controlador concede (Set Features `0x07`, teto `NVME_MAX_IOQ` = 8).
`nvme_smp_ready`, depois do SMP, arma MSI-X (`arm_msix`) ou MSI (`arm_msi`); se armou e não há comando em voo, apaga a fila do
boot e cria `min(núcleos, concedidas, 8)` filas (`nvme_ioq_count`) com interrupção. Cada núcleo usa a sua
(`nvme_q_for_cpu(this_cpu(), nio)`). Sem MSI/MSI-X, fica uma fila em polling da fase do CQE.

A fila recriada na mesma memória precisa começar zerada: a CQ guardava as conclusões do boot com fase 1, e o `reap_q` as tomava
como novas, adiantava o head além do controlador e a fila parava. `create_ioq` zera SQ e CQ antes de recriar (commit `1a68153c`,
PR #667).

**DMA.** Até 8 comandos por toque de campainha (`NVME_WIN`), cada um de até 8 KiB para caber em PRP1+PRP2 sem dividir a lista
de PRP. Buffer de quem chamou em RAM, alinhado a 4 bytes e de pelo menos 4 KiB vai direto (até 1 MiB por comando, limitado pelo
`MDTS`); com `SGLS` anunciado e endereço fora de início de página, usa um descritor SGL Data Block (`set_sgl`); senão PRP. O resto
passa por um bounce de 128 KiB. A janela de comandos em voo (`nvme_flights_t`) casa conclusões fora de ordem por `cid`+fila, até
`qd − 1` = 31. Timeouts: admin 5 s, E/S 10 s; `CSTS.CFS` (falha fatal) aborta.

**Escrita, FLUSH, o que falta.** `rw_blocks` passa pela política; `ns_flush` manda o Flush (`0x00`). **Não há** Dataset Management
(Deallocate): o namespace não preenche `discard`, então `blk_discard` devolve `false` num SSD NVMe. `nvme.c` também **não**
registra `pm_register`: não há suspensão/retomada própria do NVMe.

## USB mass storage

Fonte: [kernel/dev/usb_msc.c](../../../kernel/dev/usb_msc.c), driver de classe `usb_msc_driver` da pilha USB
([entrada-e-usb.md](entrada-e-usb.md)).

- **Só Bulk-Only Transport** (protocolo `0x50`) com subclasses SCSI transparente (`06`), SFF-8020i (`02`) e SFF-8070i (`05`).
  **UAS (protocolo `0x62`) não existe**: a interface é marcada como armazenamento e recusada com log.
- Comandos: INQUIRY, TEST UNIT READY (espera a mídia até ~5 s), REQUEST SENSE, READ CAPACITY(10) e (16), READ/WRITE(10) e, acima
  de 2³² blocos, (16), MODE SENSE(6) para o bit de proteção contra escrita, SYNCHRONIZE CACHE(10) como `flush` (ILLEGAL REQUEST
  conta como ok). Recuperação: Bulk-Only Mass Storage Reset + CLEAR_HALT nos dois endpoints.
- Até 8 unidades (`MAX_MSC`), 64 KiB por comando, blocos de 512 a 4096 bytes. **Só o LUN 0** é usado (o GET MAX LUN é lido e
  logado, mas `m->lun` fica em 0).
- Mídia protegida contra escrita vira `write = NULL`. Na remoção (`msc_detach`) o `blkdev_t` continua válido e as operações
  passam a falhar; os buffers de DMA ficam para a próxima unidade.
- As transferências são síncronas, por polling do xHCI. Não podem ser chamadas de dentro de callback USB.
- O S3 é recusado com pendrive ligado (`xhci_pm_can_s3`), porque a reenumeração na volta derrubaria o volume montado.

## Testes e onde rodou

| Teste | Onde | O que cobre | Resultado registrado |
|---|---|---|---|
| [tools/disktest.c](../../../tools/disktest.c) | host, manual (comando em [docs/plataforma-amd.md](../../plataforma-amd.md)) | NCQ (tags, FIS, lote), faixas do TRIM, PRP/SGL e janela do NVMe contra um "dispositivo" em RAM, sem MMIO | `disktest: ok` no doc. **Não** está no `tools/build.sh` |
| [tools/fattrim_test.c](../../../tools/fattrim_test.c) | host, manual (comando no topo) | o FAT só descarta cluster livre, depois de gravar a FAT nova | [docs/volumes-graveis.md](../../volumes-graveis.md) |
| [tools/pcache_hosttest.c](../../../tools/pcache_hosttest.c), [tools/pcache_pread_host.c](../../../tools/pcache_pread_host.c) | host, manual | page cache, writeback e aio; 200 mil leituras contra `pread` | commit `c80c00a8` |
| `kernel/fs/unit_tests.c` (`-DMOS_UNIT_TESTS`) | QEMU | política de escrita **no driver real**: escrita sem liberação recusada, dentro da faixa aceita, fora recusada, revogação | `unit: RESUMO: 160 verificações ok` no QEMU/KVM do Linux, 15 nov. ([README](../../../README.md)) |
| boot com `nvme` (`apps.img`) | QEMU/KVM | leitura NVMe com filas recriadas depois do SMP | commit `1a68153c`: o Postico sobe com 34 imagens Mach-O lidas do NVMe |
| boot com `boot.log` | QEMU/KVM | escrita só nas faixas do log com a política lacrada | [docs/instalar-no-pc.md](../../instalar-no-pc.md): sha256 da imagem igual fora do `boot.log` em 2 boots |

Discos que os scripts do QEMU montam:

- [tools/qemu-mac.sh](../../../tools/qemu-mac.sh): `mOS.img` com `if=ide` na `q35` (portanto no AHCI ICH9) e, se existir,
  `build/apps.img` como `-device nvme`.
- [run.ps1](../../../run.ps1): `mOS.img` em `if=ide` (AHCI) por padrão; `-BootNvme` (sistema no NVMe), `-NvmeDisk` (NVMe extra),
  `-ExtraDisk` (segundo SATA em `ide.1`), `-BootUsb` (sistema como `usb-storage` no xHCI) e `-UsbInput` (pendrive de 16 MiB com
  assinatura MBR). Nenhum doc guarda o log de uma sessão com `-BootUsb` ou `-UsbInput`: o USB MSC não tem resultado registrado no
  QEMU.

**Hardware real: nada registrado.** O alvo é o PC do Thiago (AHCI do FCH AMD `1022:7901`, SSD SATA Kingspec KY281 em
[docs/dual-boot.md](../../dual-boot.md)); TRIM e NCQ nesse disco estão como "✅ código; ⬜ hardware" em
[docs/plataforma-amd.md](../../plataforma-amd.md) (item S1). A linha esperada no log é `ahci: porta N: TRIM`.

## Resumo de estado

| Peça | Implementado | Testado | Não existe |
|---|---|---|---|
| AHCI | IDENTIFY, NCQ 32 tags, DMA direto/bounce, MSI depois do SMP, FLUSH, TRIM, S3, recuperação de porta | contas no host (`disktest`); leitura/escrita e política no QEMU (AHCI ICH9) | multiplicador de porta, ATAPI, hot-plug de SATA, mais de um HBA |
| NVMe | admin + até 8 filas de E/S, PRP/SGL, MSI-X/MSI/polling, FLUSH, vários namespaces | contas no host; leitura no QEMU/KVM | Deallocate/TRIM, suspensão S3 própria, metadados separados |
| USB MSC | BOT + SCSI, READ/WRITE 10/16, proteção contra escrita, SYNCHRONIZE CACHE | nenhum registro encontrado | UAS, LUN ≠ 0, TRIM/UNMAP |
| Política (`storage.c`) | faixas liberadas, contagem de recusas, modo seguro, faixas de log | teste de unidade no QEMU; boot.log no QEMU/KVM | — |
| IDE legado, virtio-blk, SD | — | — | os três |
