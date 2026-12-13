# Barramentos, ACPI, IOMMU, RTC e serial

Esta página cobre a base que todo driver usa: o barramento PCI, as interrupções (8259, MSI), o ACPI com o
interpretador AML, o roteamento `_PRT`, o IOMMU AMD-Vi, o relógio CMOS e a porta serial. A gerência de energia
(S3, s2idle, P-states, térmica) está em [energia.md](energia.md). O padrão para escrever um driver novo está em
[escrever-um-driver.md](escrever-um-driver.md).

| Arquivo | Linhas | O que faz |
|---|---:|---|
| [kernel/dev/pci.c](../../../kernel/dev/pci.c) | 118 | Enumeração PCI pelo mecanismo #1 (portas `0xCF8`/`0xCFC`) |
| [kernel/dev/acpi.c](../../../kernel/dev/acpi.c) | 749 | Tabelas, FADT, SCI, GPE, EC, botão de energia, S5, reinício, temperatura |
| [kernel/dev/aml.c](../../../kernel/dev/aml.c) + [aml.h](../../../kernel/include/aml.h) | 2047 | Interpretador AML (DSDT/SSDT) |
| [kernel/dev/acpi_prt.c](../../../kernel/dev/acpi_prt.c) | 157 | INTx de um dispositivo PCI pelo `_PRT` em modo PIC |
| [kernel/dev/iommu.c](../../../kernel/dev/iommu.c) + [iommu_pt.c](../../../kernel/dev/iommu_pt.c) + [iommu.h](../../../kernel/include/iommu.h) | 203 + 118 | AMD-Vi pela IVRS, tabela identidade |
| [kernel/dev/rtc.c](../../../kernel/dev/rtc.c) | 125 | Relógio CMOS (MC146818), escrita e alarme |
| [kernel/dev/serial.c](../../../kernel/dev/serial.c) | 24 | COM1 a 115200, só saída (log) |

O estado de teste de cada peça, resumido (detalhes nas seções):

| Peça | Implementado | Onde foi exercitado |
|---|---|---|
| PCI (CF8, pontes, BARs) | sim | Roda em todo boot do QEMU: é o que acha o AHCI do q35, o NVMe do `apps.img`, o `qemu-xhci`, o e1000 e o VGA que o [tools/qemu-mac.sh](../../../tools/qemu-mac.sh) liga. Sem teste de host próprio |
| ACPI: FADT, S5, reinício | sim | Boot no QEMU (`acpi_init` roda sempre). O caminho do `\_S5` no PC real não foi executado |
| Interpretador AML | sim | Teste de host `tools/aml_host.c` com `teste.asl` e com as tabelas reais do PC (registro em [plataforma-amd.md](../../plataforma-amd.md)); nesta revisão só compilado |
| `_PRT` em modo PIC | sim | Harness de host com o DSDT real ([plataforma-amd.md](../../plataforma-amd.md), item A9). **Nenhum driver chama** `acpi_pci_irq` hoje |
| SCI, GPE, EC, botão de energia | sim | Só harness (avaliação dos `_Lxx`) e sintaxe. Hardware: não |
| IOMMU AMD-Vi | sim | `tools/iommu_host.c` (tabela identidade; com a IVRS real do PC no registro). No QEMU q35 não há IVRS: o driver se desliga |
| RTC leitura | sim | Todo boot (relógio da barra de menus) no QEMU |
| RTC escrita e alarme | sim | Só sintaxe ([plataforma-amd.md](../../plataforma-amd.md), item R1) |
| Serial COM1 | sim | É o log `*.serial.log` de toda sessão de QEMU |

Nada desta página rodou numa máquina física sob o mOS. O PC-alvo (Ryzen Embedded R2544) só forneceu tabelas ACPI e
valores de registradores lidos no Linux ([plataforma-amd.md](../../plataforma-amd.md)).

## PCI

### Enumeração

[`pci_init`](../../../kernel/dev/pci.c) varre o barramento 0 (32 dispositivos × até 8 funções, `multi` pelo bit 7 do
header type) e, para cada ponte PCI-PCI (classe `06`, subclasse `04`), varre recursivamente o barramento secundário
lido do registrador `0x18` (`scan_fn`). Todo acesso de configuração usa o **mecanismo #1** (`cfg_read`/`cfg_write`
escrevem o endereço em `0xCF8` e leem/escrevem em `0xCFC`).

Limites que valem para qualquer driver:

- **Sem ECAM/MCFG.** O kernel não lê a tabela MCFG. Só existe o espaço de configuração de 256 bytes; o espaço
  estendido (`0x100`–`0xFFF`: AER, ASPM L1 sub-states, SR-IOV) não é acessível. O [r8169.c](../../../kernel/dev/r8169.c)
  registra isso no cabeçalho: a latência de ASPM do 8168H (config `0x70F`) fica de fora por esse motivo.
- **Só segmento 0.** `aml_os_pci` recusa `seg != 0`.
- **Tabela fixa de 64 funções** (`devs[64]`). Uma máquina com mais funções perde as excedentes sem aviso.
- **BARs lidos como o firmware deixou.** O `pci_dev_t` guarda os 6 BARs crus (só para header type 0). Não há
  medição de tamanho (escrever `0xFFFFFFFF`), nem realocação de BAR. `pci_bar_addr` junta a metade alta de um BAR
  de memória de 64 bits e tira os bits de tipo.
- `irq` é o *Interrupt Line* (`0x3C`) que o firmware gravou. É ele que os drivers com INTx usam
  (por exemplo [virtio_gpu.c](../../../kernel/dev/virtio_gpu.c)), não o `_PRT` (abaixo).
- Pontes CardBus e ponte raiz em barramento diferente de 0 não são tratadas (`pci_chain` devolve `npci = 0`).

### API

Declarada em [kernel/include/kernel.h](../../../kernel/include/kernel.h):

| Função | Uso |
|---|---|
| `pci_find(vendor, device)` | Primeiro dispositivo com o ID; `device = 0xFFFF` casa qualquer um do fabricante |
| `pci_find_class(cls, sub, nth)` | O n-ésimo da classe/subclasse (AHCI = `01:06`, NVMe = `01:08`, xHCI = `0C:03`...) |
| `pci_count()` / `pci_get(i)` | Iterar a tabela inteira (drivers com lista de IDs fazem isso) |
| `pci_read(d, off)` / `pci_write(d, off, v)` | Configuração em palavras de 32 bits (`off & 0xFC`) |
| `pci_enable_bus_master(d)` | Liga E/S, memória e bus master e **limpa** o bit 10 (INTx habilitado) |
| `pci_bar_addr(d, i)` | Endereço do BAR `i` (porta de E/S ou físico de memória) |
| `pci_chain(d, p)` | Cadeia de pontes até o dispositivo, comparada ao caminho UEFI de boot ([fs/origin.c](../../../kernel/fs/origin.c)) |

Não existe um caminhador de *capabilities* comum. Cada driver tem o seu: `pci_find_cap` em
[nvme.c](../../../kernel/dev/nvme.c), `find_cap` em [pm.c](../../../kernel/dev/pm.c), `pm_cap` em
[acp.c](../../../kernel/dev/acp.c), o de MSI em [ahci.c](../../../kernel/dev/ahci.c).

## Interrupções

O mOS não usa o IOAPIC (não há código que o programe). Há dois caminhos:

1. **8259 (PIC) para IRQs legadas.** `irq_install(irq, h)` ([kernel/arch/cpu.c](../../../kernel/arch/cpu.c)) guarda
   **um** tratador por IRQ 0–16 e desmascara a linha; uma segunda chamada na mesma IRQ substitui a primeira. Usam
   isso o PIT (IRQ 0), o PS/2 (1 e 12), o SCI do ACPI e o virtio-gpu em INTx. Os tratadores do PIC só chegam ao
   BSP e rodam sem a trava grande.
2. **MSI/MSI-X num vetor único, `0xE0`, entregue ao LAPIC do BSP.** A mensagem é montada por `nvme_msi_compose`
   ([nvme_xfer.c](../../../kernel/dev/nvme_xfer.c)) com a base do LAPIC lida do MADT (`smp_lapic_base()`), o APIC ID
   do núcleo 0 e o modo x2APIC. `msi_set_handler`/`msi_add_handler` registram até **4** funções; `msi_dispatch`
   chama **todas** a cada interrupção no `0xE0` e manda o EOI. Cada tratador precisa, portanto, olhar o próprio
   registrador de status e sair cedo se não for com ele. Usuários hoje: AHCI, NVMe, virtio-gpu e a GPU AMD.

MSI só fica disponível depois do `smp_init` (o LAPIC é mapeado ali): por isso existem `nvme_smp_ready` e
`ahci_smp_ready` em [kernel/main.c](../../../kernel/main.c). Antes disso, e nos drivers de rede, Wi-Fi, USB e áudio,
o modo é **consulta** (polling) pelo laço do desktop.

## ACPI

### Boot (`acpi_init`)

`acpi_init` roda antes do `pci_init` ([kernel/main.c](../../../kernel/main.c)):

1. Acha a FADT (`FACP`) pela XSDT (ou RSDT se a revisão do RSDP for < 2). `parse_fadt` lê SCI, `SMI_CMD`, blocos
   PM1a/PM1b/PM_TMR/GPE0/GPE1 (com os campos `X_` de 64 bits por cima dos de 32), FACS, DSDT, o registrador de reset
   (GAS) e o índice CMOS do século.
2. `acpi_enable_mode`: se `SCI_EN` estiver desligado, escreve `ACPI_ENABLE` em `SMI_CMD` e espera até 3 s.
3. `aml_init` e `aml_load_table` da DSDT e de **todas** as SSDT.
4. `\_PIC(0)` (modo 8259), `_REG` das regiões Memory/IO/PCI/CMOS, varredura do namespace (`scan_cb`: zonas
   térmicas, EC `PNP0C09`, botão `PNP0C0C`, dispositivos com `_PRW`), `setup_ec`, `_REG` do EC, `aml_init_devices`
   (`_STA`/`_INI`) e os tipos de sono `\_S0`..`\_S5` (`read_sleep_types`). Sem AML utilizável, `scan_s5_raw` procura
   o `_S5_` direto nos bytes da DSDT.
5. SCI: limpa o PM1, liga os GPEs de tempo de execução (`enable_runtime_gpes`), o botão de energia fixo e põe a IRQ
   do SCI em nível no ELCR (`0x4D0`/`0x4D1`) antes do `irq_install`.
6. `cpufreq_init` e `iommu_init`.
7. Uma linha de log: `ACPI: N tabelas AML, N nós, N erros; SCI ..., S3 ok|não, S5 ok|não, reset ...`.

### SCI, GPE e EC

O tratador `sci_irq` roda na IRQ e só faz o mínimo: lê e limpa o status do PM1 (botão de energia, de repouso, RTC,
GBL, TMR), mascara os GPEs que dispararam e marca pendência. O trabalho de AML (`_Lxx`, `_Exx`, `_Qxx` do EC) roda em
`acpi_poll`, chamado pelo laço principal do desktop ([kernel/ui/desktop.c](../../../kernel/ui/desktop.c)) com a trava
grande. A política:

- GPEs com método `_Lxx` (nível) ou `_Exx` (borda) em `\_GPE` são ligados, **exceto** os que aparecem no `_PRW` de
  algum dispositivo (esses só servem para acordar). Até 32 bytes de GPE (256 GPEs).
- EC: portas pela ECDT, senão pelo `_CRS` do `PNP0C09` (padrão `0x62`/`0x66`); GPE pelo `_GPE` do nó (ou da ECDT).
  O EC atende `OperationRegion(EmbeddedControl)` por `ec_read`/`ec_write` (comandos `0x80`/`0x81`) e as consultas
  `_Qxx` por `ec_query` (comando `0x84`, até 8 por rodada).
- Botão de energia: `acpi_poll` abre `desktop_shutdown_dialog`, com 800 ms de antirrepique. O `Notify(PWRB, 0x80)`
  do botão de controle chega ao mesmo caminho (`aml_os_notify`).
- Trava global da FACS: `aml_os_global_lock`, usada quando o AML faz `Acquire(\_GL)`.
- `acpi_poll` também chama `input_media_poll`, `iommu_poll` e `cpufreq_poll`, e a cada 5 s confere a temperatura
  crítica (ver [energia.md](energia.md)).

### Desligar e reiniciar

`acpi_poweroff`: `_TTS(5)`, `_PTS(5)`, `\_SI._SST(0)`, desliga PM1_EN e todos os GPEs e escreve `SLP_TYP|SLP_EN`
(`acpi_enter_sleep_regs`, com `wbinvd`). Se a máquina não desligar, tenta as portas de VM (`0x604`, `0xB004`,
`0x4004`) e para em `hlt`. `acpi_reboot`: `_TTS(5)`, registrador de reset da FADT (E/S, memória ou PCI, se o flag
`RESET_REG_SUP` estiver ligado), depois `0xCF9`, depois o controlador de teclado (`0xFE` em `0x64`) e, por último,
uma IDT nula com `int3` (triple fault).

### Interpretador AML

[kernel/dev/aml.c](../../../kernel/dev/aml.c) executa o bytecode direto da tabela, sem árvore intermediária. É
independente do kernel: tudo que toca hardware passa pelas funções `aml_os_*` declaradas em
[aml.h](../../../kernel/include/aml.h). O kernel as implementa em [acpi.c](../../../kernel/dev/acpi.c); o harness de
host [tools/aml_host.c](../../../tools/aml_host.c) as implementa com memória esparsa e vetores de E/S simulados.

O que existe, conferido no código:

- Namespace com `\_GPE`, `\_PR_`, `\_SB_`, `\_SI_`, `\_TZ_`, `_GL_`; `Name`, `Method` (8 `Local`, 7 `Arg`; nomes
  criados no método somem no retorno), `Device`, `Processor`, `ThermalZone`, `PowerResource`, `Alias`, `Scope`.
- Strings, Buffers e Packages com contagem de referências; `Index`, `CreateField` e afins enxergam o objeto real.
- `Field`, `IndexField`, `BankField`, `DataTableRegion`; `OperationRegion` em SystemMemory, SystemIO, PCI_Config,
  EmbeddedControl e SystemCMOS.
- `Mutex`/`Acquire`/`Release`, `Event`/`Signal`/`Wait`/`Reset`, `Notify`, `Load`/`LoadTable`, `Timer`,
  `FromBCD`/`ToBCD`, `Fatal` (só registra), `Concatenate`, `ConcatenateResTemplate`, `Mid`.
- `_OSI` responde verdadeiro para `"Windows 2000"` até `"Windows 2022"` e algumas capacidades
  (`"3.0 Thermal Model"`, `"Processor Aggregator Device"`...); `_OS` = `"Microsoft Windows NT"`; `_REV` = 2.
- Inteiros de 32 bits quando a DSDT tem revisão < 2.
- Decodificador de recursos `_CRS` (`aml_res_walk`: IRQ, E/S, memória, DMA, GPIO, endereço).

Limites e simplificações (do código):

| Item | Comportamento |
|---|---|
| Recursão de métodos | `MAX_DEPTH` 48; acima disso, `AML_EDEPTH` |
| `While` | aborta após `LOOP_MAX` (2^22) voltas |
| `Sleep` | o kernel limita cada chamada a 2 s (`aml_os_sleep_ms`) |
| `Stall` | limitado a 100 µs |
| `Wait(Event, t)` sem sinal | dorme no máximo 10 ms e devolve "estourou" |
| `Unload` | lê o alvo e não faz nada |
| Regiões SMBus, IPMI, GPIO, GenericSerialBus, PCC, PCI_BAR_Target | `aml_os_region_other`: leitura devolve 0, escrita é descartada, aviso único no log |
| Concorrência | um executor por vez; quem chama serializa |

Teste: [plataforma-amd.md](../../plataforma-amd.md) registra `aml-teste: ok` (52 verificações de
[tools/aml_tests/teste.asl](../../../tools/aml_tests/teste.asl), ASan+UBSan) e `aml-real: ok` com a DSDT e as 6 SSDT do
PC (2084 nós, 0 erros; `_PSS` 3350/2000/1600 MHz; `PCI0._PRT` 12 entradas; 42 `_CRS`). As tabelas reais não estão
no repositório. O teste **não** está no [tools/build.sh](../../../tools/build.sh): roda-se à mão com o comando do topo
do arquivo. Nesta revisão o harness só foi compilado (`cc -DAML_HOST`, sem erros); faltou o `iasl` para gerar o
`.aml` do `--teste`.

### `_PRT` em modo PIC

[`acpi_pci_irq_cfg`](../../../kernel/dev/acpi_prt.c) devolve a IRQ do 8259 (0–15) de um pino INTA..INTD:

- barramento 0: `_PRT` da ponte raiz (`PNP0A08`/`PNP0A03`);
- atrás de pontes: `_PRT` da própria ponte (achada pelo `_ADR` sob a raiz) ou a rotação `(pino + dispositivo) % 4`
  até um `_PRT` acima;
- fonte = *link device* (`PNP0C0F`): IRQ atual do `_CRS`; se desligado, escolhe no `_PRS` pela menor penalidade
  (as IRQs do ISA quase nunca, o SCI evita) e grava com `_SRS`. Depois relê o `_CRS`; se a IRQ não pegou, registra
  "firmware com defeito", chama `_DIS` e devolve -1. No PC-alvo, o harness achou esse defeito nos links `LNKE`..
  (o comentário do código diz `LNKE`..`LNKH`).

`acpi_pci_irq(bus, dev, fn, pin)` é a entrada do kernel. Hoje nenhum driver a chama: os que usam INTx leem
`pci_dev_t.irq`.

## IOMMU AMD-Vi

[kernel/dev/iommu.c](../../../kernel/dev/iommu.c) liga o IOMMU da AMD a partir da tabela IVRS:

1. `iommu_ivrs_parse` ([iommu_pt.c](../../../kernel/dev/iommu_pt.c)) escolhe o IVHD mais novo (`0x40` > `0x11` >
   `0x10`) e chama `set_dev` para cada requisitante (faixas, apelidos, entradas especiais de IOAPIC/HPET).
2. `iommu_build_identity` monta uma tabela de 3 níveis (Mode 3, até 512 GiB) com páginas de **2 MiB** que cobrem as
   regiões do mapa UEFI que não são `MEM_MMIO` (RAM, ACPI, reservada). IOVA = endereço físico, então nenhum driver
   muda: o kernel já dá endereços físicos aos dispositivos (mapa de identidade).
3. Cada requisitante recebe um DTE no domínio 1 com leitura e escrita; `IV = 0`: as interrupções passam sem remapear.
4. `program`: buffer de comandos e log de eventos de 4 KiB (256 entradas), `COMPLETION_WAIT` para confirmar,
   `INVALIDATE_IOMMU_ALL` (se o EFR anunciar) ou invalidação de DTE + páginas. Se um `COMPLETION_WAIT` não voltar em
   100 ms, o IOMMU é desligado e o boot segue sem proteção de DMA.
5. `iommu_poll` (pelo `acpi_poll`) imprime até 32 eventos (`IO_PAGE_FAULT` etc.) e reinicia o log se estourar.
   `iommu_resume` reprograma depois do S3.

Consequência para quem escreve driver: um DMA para um BAR de outro dispositivo ou para fora da memória vira
`IO_PAGE_FAULT` no log, em vez de corromper algo. Como a granularidade é 2 MiB, um trecho de MMIO que divida uma
página de 2 MiB com RAM fica mapeado.

Não existe suporte a Intel VT-d (a tabela DMAR não é lida). No QEMU q35 sem `-device amd-iommu` não há IVRS e o log
diz `IOMMU: sem IVRS (AMD-Vi desligado)`.

Teste: `tools/iommu_host.c` compila `iommu_pt.c` no host. Sem argumento ele confere a tabela identidade contra faixas
que imitam o mapa UEFI do PC; nesta revisão rodou no macOS (`cc -fsanitize=address,undefined -DMOS_HOST_TEST`) e
imprimiu `iommu: ok`. Com a IVRS real como argumento, o registro em [plataforma-amd.md](../../plataforma-amd.md) dá
IVHD `0x40` em `0xFEB80000` e EFR `0x004F77EF22294ADA`. A programação dos registradores (`program`) nunca rodou em
hardware.

## RTC

[kernel/dev/rtc.c](../../../kernel/dev/rtc.c), MC146818 nas portas `0x70`/`0x71` (o NMI fica mascarado só durante o
acesso):

- `rtc_now` / `rtc_now_utc`: espera o fim do ciclo de atualização (registrador A bit 7) e repete até duas leituras
  iguais; trata BCD/binário e 12/24 h pelo registrador B; o século vem do índice CMOS que a FADT informa
  (`acpi_rtc_century`), com 20 como padrão.
- O CMOS é tratado como UTC (`g_rtc_is_utc = true`) e o fuso padrão é UTC-3 (`g_tz_offset_min = -180`).
- `rtc_set_utc`: grava com o bit SET do registrador B, dentro de `irq_save`.
- `rtc_alarm_set_utc`: alarme diário (registradores 1/3/5 e AIE). O despertar de S3/S5 depende de o PM1 ter
  `RTC_EN`, que `acpi_prepare_sleep(3)` liga.

Escrita e alarme só passaram em `zig cc -fsyntax-only` (item R1 de [plataforma-amd.md](../../plataforma-amd.md)).

## Serial

[kernel/dev/serial.c](../../../kernel/dev/serial.c): COM1 (`0x3F8`), 115200 baud, 8N1, FIFO ligado. `serial_init` é a
primeira chamada do `kmain`; se o registrador de status ler `0xFF` (porta ausente), `serial_putc` vira no-op. Só há
saída: o kernel não lê a serial. Todo `kprintf` passa por ela; no QEMU é o arquivo `<img>.serial.log`. No PC real o
log de boot vai para `\EFI\mOS\boot.log` ([instalar-no-pc.md](../../instalar-no-pc.md)), não pela serial.
