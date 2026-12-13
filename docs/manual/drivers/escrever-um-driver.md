# Como um driver do mOS é feito (e como escrever um novo)

Esta página descreve o padrão que os drivers de [kernel/dev](../../../kernel/dev), [kernel/wifi](../../../kernel/wifi)
e [kernel/bt](../../../kernel/bt) seguem hoje, tirado do código. Não é uma especificação nova: onde os drivers
divergem entre si, o texto diz. As peças de base (PCI, MSI, ACPI, IOMMU) estão em
[barramentos-e-acpi.md](barramentos-e-acpi.md); o repouso, em [energia.md](energia.md).

## O ambiente em que um driver roda

- **Sem módulos.** Todo `.c` e `.S` debaixo de `kernel/` entra no kernel: o [tools/build.sh](../../../tools/build.sh)
  faz `find "$ROOT/kernel" -name '*.c' -o -name '*.S'` e o [build.ps1](../../../build.ps1) usa
  `Get-ChildItem kernel -Recurse`. Criar o arquivo basta para ele compilar; para ele **rodar**, alguém precisa chamar o
  `probe`/`init` dele (abaixo).
- **Ring 0, mapa de identidade.** O kernel mapeia toda a RAM e todo o espaço abaixo de 4 GiB com virtual = físico, em
  páginas de 2 MiB (`paging_init` em [kernel/mm/memory.c](../../../kernel/mm/memory.c)). RAM é cacheável; o que não é
  RAM abaixo de 4 GiB é UC; o framebuffer do GOP é WC. Um ponteiro do kernel **é** o endereço físico que se entrega ao
  dispositivo.
- **Trava grande (BKL).** O laço do desktop segura a trava grande o tempo todo e só a solta no `hlt`
  ([kernel.h](../../../kernel/include/kernel.h), comentário do SMP). Tudo que o driver faz a partir de
  `probe`/`init` e do laço principal roda com ela. Os tratadores do 8259 rodam sem ela, só no BSP.
- **Sem threads de driver.** Não há fila de trabalho nem thread de kernel por dispositivo. O trabalho periódico entra
  no laço principal (`net_poll`, `wifi_poll`, `usb_poll`, `acpi_poll`, `audio_poll` em
  [kernel/ui/desktop.c](../../../kernel/ui/desktop.c)) ou no `poll` de um driver de classe USB.
- **Firmware vem do VFS.** O [tools/build.sh](../../../tools/build.sh) copia [firmware/](../../../firmware) para
  `/Sistema/Firmware` na imagem; um driver lê com `vfs_lookup` (ver `r8169_firmware` em
  [r8169.c](../../../kernel/dev/r8169.c)). Por isso quem precisa de firmware só pode iniciar depois do `vfs_init`.

## Onde e em que ordem os drivers sobem

O `kmain` ([kernel/main.c](../../../kernel/main.c)) chama os `*_init` em sequência fixa. Não há tabela de drivers nem
casamento automático por ID PCI: cada subsistema chama o `probe` dos seus drivers.

```mermaid
flowchart TD
    A[serial_init] --> B[gdt_init / idt_init / fpu_init / pic_init]
    B --> C[pmm_init / paging_init / heap_init / pit_init 1000 Hz / sti]
    C --> D["acpi_init<br/>(AML, SCI, GPE, EC; no fim: cpufreq_init, iommu_init)"]
    D --> E[pci_init]
    E --> F["gpu_init<br/>(Intel/AMD só leitura, virtio_gpu_probe, amdgpu_probe)"]
    F --> G[ps2_init]
    G --> H["usb_init<br/>(xhci_init_all, xhci_pm_register)"]
    H --> I["ahci_init → nvme_init"]
    I --> J["origin_resolve → vfs_init → dfs_mount_all → storage_mount_all"]
    J --> K["audio_init<br/>(hda_probe → acp_init; senão ac97_probe)"]
    K --> L["net_init<br/>(e1000_probe, r8169_probe, rtl8139_probe se não houver Intel)"]
    L --> M["wifi_init<br/>(iwl, rtw, rt2800; senão rádio simulado)"]
    M --> N[bt_init]
    N --> O["gpu_late_init<br/>(AMD: SMU, GART, SDMA; firmware do VFS)"]
    O --> P["smp_init<br/>(LAPIC, HPET, APs; pm_register_cpu_hotplug)"]
    P --> Q["nvme_smp_ready → ahci_smp_ready<br/>(MSI no LAPIC real)"]
    Q --> R[proc_init → vm_pageout_start → desktop_run]
```

Três consequências:

1. **MSI só depois do `smp_init`.** O LAPIC é mapeado ali. Um driver que quer MSI faz o `probe` em modo de consulta e
   liga a interrupção num gancho `*_smp_ready` chamado depois (como NVMe e AHCI).
2. **Disco antes do VFS, rede depois.** USB, AHCI e NVMe sobem antes do `vfs_init` porque o disco do sistema pode
   fornecer a árvore. Rede, Wi-Fi, Bluetooth e o motor da GPU AMD sobem depois, porque leem firmware do VFS.
3. **Ordem dentro do subsistema importa.** `net_init` só tenta o `rtl8139_probe` se o `e1000_probe` não achou nada;
   `audio_init` usa o HDA e só cai no AC'97 se não houver HDA.

## As peças, uma por uma

### 1. Achar o dispositivo

Funções de [pci.c](../../../kernel/dev/pci.c), declaradas em [kernel.h](../../../kernel/include/kernel.h):

- ID fixo: `pci_find(0x10EC, 0x8139)` (RTL8139).
- Classe: `pci_find_class(0x01, 0x08, n)` (o n-ésimo NVMe).
- Lista de IDs: laço em `pci_count()` / `pci_get(i)` comparando `vendor`/`device`, como fazem
  [r8169.c](../../../kernel/dev/r8169.c) e [e1000.c](../../../kernel/dev/e1000.c).

A tabela PCI tem no máximo 64 funções e só o espaço de configuração de 256 bytes (sem ECAM). Capacidades (MSI, MSI-X,
PM) precisam ser procuradas pelo próprio driver: não há função comum (copie `pci_find_cap` de
[nvme.c](../../../kernel/dev/nvme.c)).

### 2. Ligar e mapear o BAR

- `pci_enable_bus_master(d)` liga E/S, memória e bus master. Ela também **limpa** o bit 10 (INTx habilitado). O
  RTL8139, o e1000 e o r8169 (por consulta) e o virtio-gpu (quando usa MSI) ligam o bit 10 de volta logo depois,
  para deixar o INTx desligado.
- `pci_bar_addr(d, i)` dá o endereço. BAR de E/S: use `inb/outb/inw/outw/inl/outl` com ele. BAR de memória: chame
  `vmm_map_mmio(phys, tamanho)` antes do primeiro acesso. Abaixo de 4 GiB o mapa de identidade já cobre a faixa (UC),
  mas os drivers chamam assim mesmo, e acima de 4 GiB é obrigatório. `vmm_map_mmio` mapeia em páginas de 2 MiB, UC
  (`PCD|PWT`), e recarrega o CR3.
- Para VRAM use `vmm_map_wc` (write-combining; também tira a faixa do alocador de páginas).
- Acesso: `mmio_r32/mmio_w32` (e as de 8/16 bits) de [kernel.h](../../../kernel/include/kernel.h). São `volatile`
  simples; barreiras (`mfence`, `sfence`) ficam a cargo do driver onde a ordem importa (ex.: `cmd_push` em
  [iommu.c](../../../kernel/dev/iommu.c)).

### 3. Memória para DMA

| Função | Garante |
|---|---|
| `dma_alloc(bytes, &phys)` | Bloco contíguo, alinhado a 4 KiB, zerado; `phys` = endereço físico (= ponteiro) |
| `dma_alloc32(bytes, &phys)` | Idem, com o bloco inteiro abaixo de 4 GiB (placas de 32 bits, ex.: RTL8821CE). `NULL` se não houver |
| `pmm_free(phys, páginas)` | Devolve. Não existe `dma_free` |
| `pmm_is_ram(addr, len)` | O buffer de quem chamou é RAM do mapa identidade e pode ir direto ao DMA, sem cópia |

Regras que o código atual segue:

- **Coerência.** A RAM é mapeada cacheável e o x86 faz snoop no DMA, então os drivers não fazem `clflush`. A exceção é
  o controlador HDMI/DP da AMD, que não faz snoop de forma confiável: [hda_hdmi.c](../../../kernel/dev/hda_hdmi.c)
  desliga o snoop no registrador `0x42` e faz `clflush` em todo buffer. Se o seu dispositivo é "non-snoop", siga
  esse modelo.
- **Endereço de 32 bits.** O RTL8139 só aceita endereço de 32 bits; o `rtl8139_probe` confere `phys + tamanho` e
  desiste se passar de 4 GiB. Prefira `dma_alloc32` nesse caso.
- **IOMMU.** Com o AMD-Vi ligado, a tradução é identidade sobre a memória do mapa UEFI. Um DMA para dentro da RAM
  funciona igual; para fora (BAR de outro dispositivo, endereço lixo) vira `IO_PAGE_FAULT` no log (`iommu_poll`).

### 4. Interrupção ou consulta

Hoje a maioria dos drivers é por **consulta**:

| Modo | Quem usa | Como |
|---|---|---|
| Consulta no laço principal | e1000, RTL8139, r8169, Wi-Fi, xHCI (e todo USB), HDA/AC'97 (`audio_poll`) | Função chamada pelo laço do desktop ou pelo subsistema (`net_poll` chama o `recv` do `netdev_t`) |
| MSI/MSI-X, vetor `0xE0` | AHCI, NVMe, virtio-gpu, GPU AMD | Escreva endereço e dado montados por `nvme_msi_compose(smp_lapic_base(), smp_apic_id(0), smp_x2apic(), 0xE0, ...)` na capacidade; registre com `msi_set_handler`/`msi_add_handler` |
| IRQ do 8259 | PIT, PS/2, SCI, virtio-gpu em INTx | `irq_install(irq, h)`, com `irq` de `pci_dev_t.irq` |

Cuidados:

- O vetor MSI é **compartilhado**: `msi_dispatch` chama os até 4 tratadores registrados a cada interrupção. O seu
  precisa ler o status do próprio dispositivo e voltar se não houver nada.
- Toda MSI vai para o LAPIC do BSP (APIC ID do núcleo 0).
- `irq_install` guarda um tratador por linha; não há compartilhamento de IRQ do 8259.
- O `_PRT` (`acpi_pci_irq`) existe e foi testado no host, mas nenhum driver o usa ainda. Se o seu driver depender de
  INTx numa máquina real, considere chamá-lo em vez de confiar no *Interrupt Line* do firmware.
- No tratador, faça o mínimo (ler e limpar status, marcar pendência) e deixe o resto para o laço principal, como
  `sci_irq` / `acpi_poll` em [acpi.c](../../../kernel/dev/acpi.c).

### 5. Registrar no subsistema

| Subsistema | Registro | Arquivo |
|---|---|---|
| Rede com fio | `net_register_device(netdev_t *)` com `name`, `send`, `recv`, `link_up`, `mac`; o `probe` entra em `net_init` | [kernel/include/net.h](../../../kernel/include/net.h), [kernel/net/net.c](../../../kernel/net/net.c) |
| Wi-Fi | `wifi_register_radio(wifi_radio_t *)`; o `probe` entra na cadeia de `wifi_init` | [kernel/include/wifi.h](../../../kernel/include/wifi.h), [kernel/wifi/wifi.c](../../../kernel/wifi/wifi.c) |
| Disco | `storage_register(blkdev_t *, "nvme0n1", desc)` e `storage_set_phys` (cadeia PCI por `pci_chain`). No caminho de escrita, `storage_write_ok(dev, off, len)` **antes** de mandar o comando | [kernel/include/storage.h](../../../kernel/include/storage.h), [kernel/include/fs.h](../../../kernel/include/fs.h) |
| USB (classe) | `usb_register_driver(usb_driver_t *)` com `probe`, `start`, `detach`, `poll`; dispositivos já ligados são oferecidos na hora | [kernel/include/usb.h](../../../kernel/include/usb.h) |
| Entrada | `input_push(input_event_t *)`; teclado PS/2-like por `input_kbd_scancode`; teclas de mídia por `input_media_usage` | [kernel/include/kernel.h](../../../kernel/include/kernel.h) |
| Áudio | Sem registro: `audio_init` chama `hda_probe` e `ac97_probe` direto; o USB entra pelo gancho `audio_usb_sink` e o Bluetooth por `audio_tap` | [kernel/dev/sound.c](../../../kernel/dev/sound.c) |
| Vídeo | Sem registro: `gpu_init` chama `virtio_gpu_probe` e `amdgpu_probe` direto | [kernel/dev/gpu.c](../../../kernel/dev/gpu.c) |
| Repouso | `pm_register(pm_ops_t *)`; `PM_RESTORES_NET`/`PM_RESTORES_DISPLAY` se o driver souber voltar do S3 | [kernel/include/pm.h](../../../kernel/include/pm.h), [energia.md](energia.md) |

Um detalhe do disco: todo disco físico começa **sem** permissão de escrita. O driver não decide isso; ele só consulta
`storage_write_ok` no ponto mais baixo (comando de escrita), como fazem [ahci.c](../../../kernel/dev/ahci.c),
[nvme.c](../../../kernel/dev/nvme.c) e [usb_msc.c](../../../kernel/dev/usb_msc.c).

Outro, do repouso: se o seu dispositivo é de vídeo (classe `0x03`) ou de rede (classe `0x02`) e não registra a flag
correspondente, a máquina inteira deixa de usar o S3 (ver [energia.md](energia.md)).

## Exemplo comentado: o RTL8139

[kernel/dev/rtl8139.c](../../../kernel/dev/rtl8139.c) tem 125 linhas e mostra o esqueleto inteiro:

```c
bool rtl8139_probe(void) {
    pci_dev_t *pd = pci_find(0x10EC, 0x8139);          /* 1. descoberta por ID */
    if (!pd || !(pd->bar[0] & 1)) return false;          /*    BAR0 tem de ser de E/S */
    R.io = (u16)pci_bar_addr(pd, 0);
    pci_enable_bus_master(pd);                           /* 2. E/S + memória + bus master */
    pci_write(pd, 0x04, pci_read(pd, 0x04) | (1u << 10)); /*   e INTx desligado: o driver é por consulta */

    u64 phys;
    R.rx = dma_alloc(RX_ALLOC, &phys);                   /* 3. anel de RX contíguo, físico = ponteiro */
    u8 *txp = dma_alloc(TX_SIZE * TX_SLOTS, NULL);
    if (... phys + RX_ALLOC > 0xFFFFFFFFull ...) { ...; return false; }   /* o chip só endereça 32 bits */

    outb(R.io + R_CR, CR_RST);                           /* 4. reset com tempo-limite */
    for (int i = 0; i < 1000 && (inb(R.io + R_CR) & CR_RST); i++) sleep_ms(1);
    outl(R.io + R_RBSTART, (u32)phys);                   /*    o endereço físico vai ao chip */
    outw(R.io + R_IMR, 0);                               /*    nenhuma interrupção */
    ...
    rtl_dev.send = rtl_send;                             /* 5. registro no subsistema */
    rtl_dev.recv = rtl_recv;                             /*    net_poll chama recv a cada volta do laço */
    rtl_dev.link_up = rtl_link_up;
    net_register_device(&rtl_dev);
    return true;
}
```

O que ele **não** faz, e um driver para hardware real normalmente precisa: `pm_register` (sem ele o S3 fica bloqueado
numa máquina com essa placa), tratamento de remoção, e um teste de host. Para um exemplo completo com tudo isso, leia
[r8169.c](../../../kernel/dev/r8169.c): lista de IDs, BAR de memória de 64 bits mapeado por `vmm_map_mmio`, firmware
do PHY lido do VFS, `pm_register` com `PM_RESTORES_NET` e um teste de host que simula o chip.

## Teste de host

Há dois estilos no repositório. Os dois compilam fonte do kernel com `-DMOS_HOST_TEST` e rodam no host, sem subir o
kernel.

**a) O driver inteiro contra um chip simulado.** O driver troca os includes do kernel por um shim quando
`MOS_HOST_TEST` está definido:

```c
#ifdef MOS_HOST_TEST
#include "r8169_shim.h"      /* tools/r8169_shim.h: tipos, pci_dev_t, netdev_t e os protótipos */
#else
#include "kernel.h"
#include "kernel/net/netpriv.h"
#include "pm.h"
#endif
```

O teste ([tools/r8169_host.c](../../../tools/r8169_host.c)) implementa `mmio_r8..mmio_w32`, `pci_read`, `dma_alloc`,
`sleep_ms` e afins sobre um "arquivo de registradores" de 4 KiB com os efeitos colaterais que o driver espera (reset
que se apaga sozinho, ERI/OCP/PHY com bit de pronto, status W1C). Ele conta acessos fora do BAR e escritas em
registradores travados. Nesta revisão, `cc -O2 -DMOS_HOST_TEST -I kernel/include -I tools tools/r8169_host.c
kernel/dev/r8169.c` no macOS imprimiu `r8169_host: 68/68 ok`. Seguem o mesmo estilo
`tools/rtw88_chip_host.c` (RTL8821CE) e `tools/amdgpu_hw_host.c` (GPU AMD).

**b) A lógica pura num arquivo à parte.** O que não toca registrador (montagem de comandos, parsing de tabelas,
cálculo) vai para um `.c` sem dependência do kernel, e o driver o inclui na compilação normal:
[nvme_xfer.c](../../../kernel/dev/nvme_xfer.c) (PRP/SGL, MSI, filas), [ahci_ncq.c](../../../kernel/dev/ahci_ncq.c)
(NCQ, faixas de TRIM), [iommu_pt.c](../../../kernel/dev/iommu_pt.c) (tabela de páginas e IVRS),
[aml.c](../../../kernel/dev/aml.c) (o ambiente entra pelas funções `aml_os_*`), [hid_cc.c](../../../kernel/dev/hid_cc.c),
[uac_core.c](../../../kernel/dev/uac_core.c), [uvc_core.c](../../../kernel/dev/uvc_core.c).

Para o teste bloquear o build, acrescente a linha de `gcc` em [tools/build.sh](../../../tools/build.sh) junto das que
já estão lá (r8169, rtw88, SAE, AVRCP, GPU AMD). Muitos testes de driver **não** estão no build e só rodam à mão com o
comando do topo do arquivo: `aml_host`, `iommu_host`, `hidcc_host`, `disktest`, `usb_iso_host`, `ble_host`,
`btrtl_host`, entre outros.

## Checklist

- [ ] `probe` chamado do `*_init` do subsistema certo, na posição certa do boot (precisa de firmware? depois do
      `vfs_init`; precisa de MSI? gancho depois do `smp_init`).
- [ ] Achou o dispositivo por ID ou classe; recusa BAR do tipo errado.
- [ ] `pci_enable_bus_master`; decidiu o bit 10 (INTx) de propósito.
- [ ] `vmm_map_mmio` em todo BAR de memória antes do primeiro acesso.
- [ ] Anéis e buffers por `dma_alloc`/`dma_alloc32`; conferiu o limite de endereço do chip.
- [ ] Todo laço de espera por hardware tem tempo-limite (`sleep_ms`, `timer_ticks()`) e mensagem no log.
- [ ] Interrupção: tratador curto, confere o próprio status (o vetor `0xE0` é compartilhado). Ou consulta no laço.
- [ ] Registrou no subsistema (`net_register_device`, `storage_register`, `usb_register_driver`...).
- [ ] Disco: `storage_write_ok` antes de todo comando de escrita.
- [ ] `pm_register` com `suspend`/`resume`; flag `PM_RESTORES_*` só se o `resume(3)` reprograma a placa de verdade.
- [ ] Uma linha de `kprintf` no `probe` com ID, BAR e estado (é o que se lê no `*.serial.log` ou no `boot.log`).
- [ ] Teste de host (estilo a ou b) e, se ele for estável, a linha no `tools/build.sh`.
- [ ] Na documentação: onde rodou (host, QEMU, hardware real) e o que ficou de fora.
