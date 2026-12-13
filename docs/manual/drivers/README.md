# Drivers e hardware

Esta área cobre o que fica entre o hardware e o resto do kernel:

- [kernel/dev](../../../kernel/dev): barramentos, ACPI, energia, discos, vídeo, entrada, USB, áudio e rede com fio;
- [kernel/net](../../../kernel/net): a pilha TCP/IP e o TLS;
- [kernel/wifi](../../../kernel/wifi): 802.11;
- [kernel/bt](../../../kernel/bt): Bluetooth;
- [firmware/](../../../firmware): os binários de terceiros que alguns chips exigem.

A regra de leitura é a mesma do resto do manual. Cada linha diz o que está implementado e onde foi testado (teste de host, QEMU ou hardware real), o que é parcial e o que não existe. **Até 13 dez. 2026, nenhum driver desta área tem registro de execução do mOS numa máquina física.** O PC de referência do projeto (Ryzen Embedded R2544) só foi lido pelo Linux dele. Os números de hardware que aparecem nos docs (registradores, EDID, tabelas ACPI, despejo de BB do Wi-Fi) vêm dessa leitura, não do mOS. O detalhe está em [hardware-suportado.md](hardware-suportado.md).

## Páginas

| Página | O que cobre |
|---|---|
| [hardware-suportado.md](hardware-suportado.md) | O que rodou em hardware real, no QEMU, só em teste de host e o que nunca executou; o PC de referência peça por peça |
| [escrever-um-driver.md](escrever-um-driver.md) | O padrão de um driver: ordem de init, descoberta PCI, BAR, DMA, IRQ/MSI ou consulta, registro no subsistema, teste de host, checklist |
| [barramentos-e-acpi.md](barramentos-e-acpi.md) | PCI, interrupções (8259, MSI/MSI-X), ACPI, interpretador AML, `_PRT`, IOMMU AMD-Vi, RTC, serial |
| [energia.md](energia.md) | Desligar, reiniciar, S3, s2idle, `pm_register`, P-states, térmica, bateria simulada |
| [armazenamento.md](armazenamento.md) | `blkdev_t`, AHCI com NCQ e TRIM, NVMe, USB mass storage, política de escrita, caminho de um bloco |
| [entrada-e-usb.md](entrada-e-usb.md) | Fila de eventos, PS/2, xHCI, hubs, HID, teclas de mídia, controles de jogo, câmera UVC |
| [video-e-gpu.md](video-e-gpu.md) | Framebuffer do GOP, `gpu.c` (Intel, vsync), virtio-gpu, a ABI `SYS_GPU` |
| [amdgpu.md](amdgpu.md) | O driver nativo da GPU AMD Raven/Picasso/Raven2 (display DCN 1.0, motores, VM por processo, PM4, áudio HDMI) |
| [audio.md](audio.md) | HD Audio, HDMI/DP, AC'97, ACP, mixer e syscalls de áudio, áudio USB |
| [rede.md](rede.md) | e1000, RTL8139, r8169, registro de placa, pilha IPv4/IPv6/TCP/UDP, DHCP, DNS, sockets dos apps, AF_UNIX |
| [tls.md](tls.md) | TLS 1.2/1.3, X.509 e raízes da Mozilla, primitivas, entropia, API |
| [wifi.md](wifi.md) | Pilha 802.11 de estação, WPA2, WPA3-SAE, rádio simulado, RTL8821CE (rtw88), Intel (iwlwifi) |
| [bluetooth.md](bluetooth.md) | HCI USB, firmware Realtek e Intel, LE central (SMP, GATT, HOGP), clássico (A2DP/SBC, HID, AVRCP) |
| [firmware.md](firmware.md) | Os 40 arquivos de `firmware/`, quem carrega cada um, como chegam ao kernel, licenças |

## Como as peças se encaixam

```mermaid
flowchart TB
    subgraph HW["Hardware (ou QEMU)"]
        PCI["PCI: CF8/CFC"]
        ACPIT["Tabelas ACPI do UEFI"]
        GOP["Framebuffer GOP"]
    end
    subgraph DEV["kernel/dev"]
        pci["pci.c<br/>pci_init, pci_find_*"]
        acpi["acpi.c + aml.c<br/>SCI, GPE, EC, S3/S5"]
        disk["ahci.c, nvme.c, usb_msc.c"]
        usb["xhci.c + usb.c<br/>hid, hub, msc, uvc, uac, bt"]
        snd["hda.c, hda_hdmi.c, ac97.c"]
        nic["e1000.c, rtl8139.c, r8169.c"]
        gpu["gpu.c, virtio_gpu.c, amdgpu/"]
        pm["pm.c<br/>pm_register"]
    end
    subgraph SUB["Subsistemas"]
        storage["storage.c<br/>blkdev_t + política de escrita"]
        net["kernel/net<br/>netdev_t, TCP/IP, TLS"]
        wifi["kernel/wifi"]
        bt["kernel/bt"]
        sound["sound.c<br/>mixer"]
        input["input.c<br/>fila input_event_t"]
        gpuabi["gpu_abi.c<br/>SYS_GPU"]
    end
    PCI --> pci
    ACPIT --> acpi
    GOP --> gpu
    pci --> disk & usb & snd & nic & gpu
    disk --> storage
    nic --> net
    wifi --> net
    usb --> input & storage & sound & bt
    snd --> sound
    gpu --> gpuabi
    disk & usb & snd & nic & gpu & wifi -. "pm_register" .-> pm
    storage --> FS["kernel/fs: GPT, FAT, page cache"]
    net & sound & input & gpuabi --> APPS["desktop e apps (syscalls)"]
```

A ordem de inicialização, função por função, está em [escrever-um-driver.md](escrever-um-driver.md#onde-e-em-que-ordem-os-drivers-sobem). Resumindo: `acpi_init` → `pci_init` → `gpu_init` → `ps2_init` → `usb_init` → `ahci_init` → `nvme_init` → montagem dos discos → `audio_init` → `net_init` → `wifi_init` → `bt_init` → `gpu_late_init` → `smp_init`, e depois `nvme_smp_ready`/`ahci_smp_ready`.

### Quatro decisões que valem para a área toda

1. **Consulta antes de interrupção.** A rede (`net_poll`), o xHCI (`usb_poll`), o áudio (`audio_poll`), o Wi-Fi e o ACPI (`acpi_poll`) são chamados pelo laço do desktop. Só o AHCI e o NVMe armam MSI/MSI-X, e só depois do SMP. Nenhuma placa de rede usa IRQ.
2. **Um vetor só para MSI.** Toda MSI/MSI-X cai no vetor `0xE0`, no LAPIC do BSP ([kernel/arch/cpu.c](../../../kernel/arch/cpu.c), `msi_dispatch`). O IOAPIC não é usado e o legado vai pelo 8259. O roteamento pelo `_PRT` existe ([acpi_prt.c](../../../kernel/dev/acpi_prt.c)), mas nenhum driver o chama.
3. **Disco físico não aceita escrita por padrão.** AHCI, NVMe e USB MSC conferem `storage_write_ok` em cada escrita. Só passam as faixas liberadas por consentimento ou as do `boot.log` ([armazenamento.md](armazenamento.md#política-de-escrita-storagec)).
4. **Firmware vem do VFS.** O build copia `firmware/` para `/Sistema/Firmware`, e os drivers leem dali na hora do probe ([firmware.md](firmware.md)).

## Dispositivo → driver → estado → onde foi testado

Legenda da última coluna:

- **host**: teste em `tools/` compilado com `-DMOS_HOST_TEST`, contra um chip simulado ou uma tabela gravada;
- **QEMU**: boot do mOS numa VM;
- **hardware**: máquina física (nenhuma linha tem);
- **nada**: só o código existe.

"Sem log" quer dizer que o dispositivo está em toda VM dos scripts, mas nenhum doc guarda a saída dele.

### Barramentos, plataforma e energia

| Dispositivo | Driver | Estado | Onde foi testado |
|---|---|---|---|
| Barramento PCI (mecanismo #1, pontes, até 64 funções) | [pci.c](../../../kernel/dev/pci.c) | Implementado. Sem ECAM/MCFG, só 256 B de configuração; os BARs ficam como o firmware deixou | QEMU (todo boot) |
| MSI/MSI-X (vetor 0xE0) e 8259 | [arch/cpu.c](../../../kernel/arch/cpu.c), [nvme_xfer.c](../../../kernel/dev/nvme_xfer.c) | Implementado; sem IOAPIC | QEMU (AHCI/NVMe) |
| ACPI: FADT, SCI, GPE, EC, botão de energia | [acpi.c](../../../kernel/dev/acpi.c) | Implementado | QEMU (boot); host com o DSDT real |
| Interpretador AML (DSDT + SSDT) | [aml.c](../../../kernel/dev/aml.c) | Implementado. OpRegions SMBus/GPIO/GSBus/PCC/IPMI leem 0 | host: `tools/aml_host.c` (52 verificações e as tabelas reais do PC: 2084 nós, 0 erros, segundo [plataforma-amd.md](../../plataforma-amd.md)) |
| Roteamento INTx pelo `_PRT` (modo PIC) | [acpi_prt.c](../../../kernel/dev/acpi_prt.c) | Implementado, sem chamador | host, com o DSDT real |
| IOMMU AMD-Vi (IVRS, tabela identidade em páginas de 2 MiB) | [iommu.c](../../../kernel/dev/iommu.c), [iommu_pt.c](../../../kernel/dev/iommu_pt.c) | Implementado; sem Intel VT-d | host: `tools/iommu_host.c`. No QEMU q35 se desliga (não há IVRS) |
| Desligar (S5) e reiniciar | [acpi.c](../../../kernel/dev/acpi.c) | Implementado | host (`_PTS(5)` no harness); o QEMU desliga, mas não há registro de que foi pelo `\_S5` |
| Repouso S3 / s2idle | [pm.c](../../../kernel/dev/pm.c) | Implementado. No QEMU a escolha é sempre s2idle | S3: só os métodos AML no host. s2idle: só sintaxe |
| P-states (`_PSS`/`_PCT`/`_PPC`, MSR do Zen) | [cpufreq.c](../../../kernel/dev/cpufreq.c) | Só AMD Zen ou `_PCT` em SystemIO. Sem Intel, sem C-states | host (`_PSS` 3350/2000/1600 MHz); a escrita de MSR nunca rodou |
| Térmica (crítico e passivo) | [acpi.c](../../../kernel/dev/acpi.c), [cpufreq.c](../../../kernel/dev/cpufreq.c) | Implementado; sem controle de ventoinha | host (harness AML) |
| Bateria | [power.c](../../../kernel/dev/power.c) | Só a bateria simulada; não há driver ACPI de bateria | imagens de teste com o arquivo simulado |
| RTC CMOS | [rtc.c](../../../kernel/dev/rtc.c) | Leitura, escrita e alarme | leitura: QEMU. Escrita e alarme: só sintaxe |
| Serial COM1 115200 (só saída) | [serial.c](../../../kernel/dev/serial.c) | Implementado | QEMU (é o `serial.log`) |

### Armazenamento

| Dispositivo | Driver | Estado | Onde foi testado |
|---|---|---|---|
| Disco SATA (AHCI, classe 01/06/01) | [ahci.c](../../../kernel/dev/ahci.c), [ahci_ncq.c](../../../kernel/dev/ahci_ncq.c) | NCQ com 32 tags, MSI depois do SMP, FLUSH, TRIM, S3 | host (`tools/disktest.c`); QEMU q35 (AHCI ICH9 por `if=ide`; teste de unidade da política de escrita, 160 ok) |
| SSD NVMe (classe 01/08/02) | [nvme.c](../../../kernel/dev/nvme.c), [nvme_xfer.c](../../../kernel/dev/nvme_xfer.c) | Até 8 filas de E/S, PRP/SGL, MSI-X/MSI/consulta, FLUSH. Sem TRIM e sem S3 | host (`disktest`); QEMU/KVM (`apps.img`, commit `1a68153c`) |
| Pendrive/HD USB (Bulk-Only) | [usb_msc.c](../../../kernel/dev/usb_msc.c) | SCSI READ/WRITE 10/16, só o LUN 0; sem UAS | nada registrado (o `run.ps1 -BootUsb` e o `-UsbInput` existem) |
| Registro de discos e política de escrita | [storage.c](../../../kernel/dev/storage.c) | Faixas liberadas, modo `PRIMEIRO_BOOT`, faixas do `boot.log` | QEMU (unidade); QEMU/KVM (`boot.log`, 2 boots, [instalar-no-pc.md](../../instalar-no-pc.md)) |
| IDE legado, virtio-blk | — | Não existe | — |

### Entrada e USB

| Dispositivo | Driver | Estado | Onde foi testado |
|---|---|---|---|
| Teclado e mouse PS/2 (i8042) | [input.c](../../../kernel/dev/input.c) | IRQ 1/12, scancode set 1, roda IntelliMouse, ABNT2/US | QEMU (entrada padrão do `run.ps1`), sem log |
| Controlador USB xHCI (0C/03/30) | [xhci.c](../../../kernel/dev/xhci.c), [usb.c](../../../kernel/dev/usb.c) | Só por consulta, sem MSI; isócrono; S3 com Save/Restore State | QEMU (`qemu-xhci` em toda VM), sem log; contas do isócrono no host (`tools/usb_iso_host.c`) |
| Hubs USB 2/3 | [usb_hub.c](../../../kernel/dev/usb_hub.c) | Cascata; SuperSpeed com warm reset; sem multi-TT | só sintaxe |
| Teclado/mouse/tablet USB HID | [usb_hid.c](../../../kernel/dev/usb_hid.c) | Teclado boot; apontador pelo report descriptor | QEMU (`usb-kbd`/`usb-tablet`), sem log |
| Teclas de mídia (Consumer/System Control) | [hid_cc.c](../../../kernel/dev/hid_cc.c) | Implementado | host (`tools/hidcc_host.c`, com os descritores reais do Satechi e do Sunplus) |
| Controles de jogo (HID, Xbox 360, Xbox One) | [gamepad.c](../../../kernel/dev/gamepad.c), [usb_hid.c](../../../kernel/dev/usb_hid.c) | Até 4; vibração no DS4 e no Xbox | nada |
| Câmera USB (UVC 1.0/1.1/1.5) | [uvc.c](../../../kernel/dev/uvc.c), [uvc_core.c](../../../kernel/dev/uvc_core.c) | YUY2/NV12/MJPEG, isócrono e bulk, controles | host (`tools/uvc_core_test.sh`, só o núcleo) |
| EHCI, OHCI, UHCI | — | Não existe | — |

### Vídeo e GPU

| Dispositivo | Driver | Estado | Onde foi testado |
|---|---|---|---|
| Framebuffer do GOP (UEFI), cópia pela CPU | [efi_main.c](../../../kernel/boot/efi_main.c), [gfx.c](../../../kernel/gfx/gfx.c) | Implementado; é o caminho padrão | QEMU (todo boot, `-vga std`) |
| Vsync pela porta VGA `0x3DA` | [gpu.c](../../../kernel/dev/gpu.c) | Implementado, com medição no boot | QEMU: a medição reprova e a cópia não espera (registrado no README da raiz) |
| GPU Intel Gen7.5–Xe2: detecção, pipes, portas, HPD, vsync, troca de superfície Gen9+ | [gpu.c](../../../kernel/dev/gpu.c) | Lê pipes e portas e não liga porta nenhuma; vsync por `PIPEDSL`/`PIPE_FRMCOUNT` | nada |
| virtio-gpu 2D (sem cópia, vários monitores) | [virtio_gpu.c](../../../kernel/dev/virtio_gpu.c) | Implementado | nenhum log de boot encontrado (existe `run.ps1 -Vga virtio`) |
| virtio-gpu 3D (virgl/venus) | [virtio_gpu.c](../../../kernel/dev/virtio_gpu.c) | Implementado; o kernel não lê os shaders | host, só pelo contrato da ABI |
| ABI de GPU `SYS_GPU`, revisão 3 | [gpu_abi.c](../../../kernel/dev/gpu_abi.c) | Implementado (22 operações) | host: `tools/gpu_abi_test.c` (`gpu abi ok`) |
| AMD Raven/Picasso/Raven2 (1002:15d8/15dd): display, vsync pelo OTG, buffer duplo | [amdgpu/](../../../kernel/dev/amdgpu) | Implementado | host: `amdgpu_hw_host` 429/429 |
| AMD: SMU, GMC/GART, IH/MSI, SDMA, GFX9, compute, GFXOFF, VM por processo, PM4 validado | [amdgpu/](../../../kernel/dev/amdgpu) | Implementado | host (simuladores): pm4 33/33, hw 429/429 |
| AMD: troca de modo DCN 1.0, DDC/AUX/EDID, DDC/CI | [amdgpu/](../../../kernel/dev/amdgpu) | Implementado; nenhuma tela de Ajustes chama | host: dcn 21/21, dcnbw 67/67, dml1 34/34, vbios 14/14, atom 27/27 |
| Outras AMD, NVIDIA, demais | [gpu.c](../../../kernel/dev/gpu.c) | Só identificação ("sem driver"); fica o framebuffer do GOP | — |

### Áudio

| Dispositivo | Driver | Estado | Onde foi testado |
|---|---|---|---|
| HD Audio analógico (classe 04/03; FCH AMD 1022:15e3 com ALC269VC no PC alvo) | [hda.c](../../../kernel/dev/hda.c) | Saída 48 kHz/16 bits/estéreo e captura; caminho genérico, sem quirks por codec | QEMU (`intel-hda` + `hda-duplex`, só no `run.ps1`): AudioTest 42/42, resultado antigo e não reexecutado |
| HDMI/DP da GPU AMD (1002:15de, codec ATI 1002:aa01) | [hda_hdmi.c](../../../kernel/dev/hda_hdmi.c), [amdgpu/audio.c](../../../kernel/dev/amdgpu/audio.c) | Saída (espelho ou principal), sem snoop e com `clflush` | nada no codec; o lado da GPU só no host (`amdgpu_hw_host`) |
| AC'97 (classe 04/01, ICH 8086:2415) | [ac97.c](../../../kernel/dev/ac97.c) | Saída e captura; sem S3 | nada (nenhum script liga AC'97) |
| ACP da AMD (1022:15e2) | [acp.c](../../../kernel/dev/acp.c) | Só confere o namespace e põe em D3hot; não há driver I2S/PDM | host (harness AML com o DSDT real) |
| Mixer, streams dos apps, captura | [sound.c](../../../kernel/dev/sound.c) | 16 vozes, 32 streams | QEMU: 42/42 antigo; o anel de captura nunca foi exercitado |
| Áudio USB (UAC 1.0/2.0) | [uac.c](../../../kernel/dev/uac.c), [uac_core.c](../../../kernel/dev/uac_core.c) | Implementado | host: `tools/uac_core_test.sh` (só o núcleo); o isócrono nunca rodou |

### Rede com fio e pilha

| Dispositivo | Driver | Estado | Onde foi testado |
|---|---|---|---|
| Intel PRO/1000 82540EM (8086:100E, a placa do QEMU) | [e1000.c](../../../kernel/dev/e1000.c) | Implementado, por consulta | QEMU (testes dos apps: TCP 16/16, IPv6 11/11, UDP 34/34, TLS 16/16) |
| Intel 82574L, 8257x, I217/I218/I219 (os outros 76 IDs) | [e1000.c](../../../kernel/dev/e1000.c) | Na tabela; sem afinação de PHY das PCH e sem S3 | nada |
| Realtek RTL8139 (10EC:8139) | [rtl8139.c](../../../kernel/dev/rtl8139.c) | Implementado, por consulta, DMA abaixo de 4 GiB | nada |
| Realtek RTL8111/8168H e família (10EC:8168/8161/8136) | [r8169.c](../../../kernel/dev/r8169.c) | Implementado, com firmware de PHY e S3 | host: `tools/r8169_host.c` 68/68 (chip simulado; está no `tools/build.sh`) |
| IPv4, ARP, ICMP, UDP, DHCP, DNS | [net.c](../../../kernel/net/net.c), [dhcp.c](../../../kernel/net/dhcp.c), [dns.c](../../../kernel/net/dns.c) | Implementado; sem fragmentação e sem IP estático | QEMU (user-net) |
| IPv6 (NDP, SLAAC, RDNSS) | [ipv6.c](../../../kernel/net/ipv6.c) | Implementado; sem DHCPv6, MLD e fragmentação | QEMU (net6test 11/11, 7 nov.) |
| TCP | [tcp.c](../../../kernel/net/tcp.c) | Janela de 64 KiB sem escala, sem SACK; segmento fora de ordem é descartado | QEMU (nettest 16/16) |
| Sockets dos apps (TCP/UDP/ICMP) | [usersock.c](../../../kernel/net/usersock.c), [userudp.c](../../../kernel/net/userudp.c) | Implementado | QEMU (TCP 16/16, UDP 34/34) |
| AF_UNIX | [unix.c](../../../kernel/net/unix.c) | Implementado, com os stubs listados em [af-unix.md](../../af-unix.md) | ver [af-unix.md](../../af-unix.md) |
| TLS 1.3/1.2 + X.509 (kernel e SecureTransport) | [tls.c](../../../kernel/net/tls.c), [x509.c](../../../kernel/net/x509.c) | Cliente com ALPN e certificado de cliente; sem retomada de sessão e sem lado servidor | host (`tls_local_test` 31/31); QEMU (tlstest 16/16) |
| virtio-net, rede USB (CDC-ECM/NCM, RNDIS) | — | Não existe | — |

### Wi-Fi e Bluetooth

| Dispositivo | Driver | Estado | Onde foi testado |
|---|---|---|---|
| Wi-Fi Realtek RTL8821CE (PCIe 10ec:c821) | [rtw88/](../../../kernel/wifi/rtw88) | Implementado, por consulta; a pilha só usa canal de 20 MHz | host: `rtw88_host` 21 ok e `rtw88_chip_host` 36 ok (chip simulado + despejo de BB do Linux; os dois no `tools/build.sh`) |
| Wi-Fi Intel AX203/AX211/AX210 (8086:51f1, 51f0, 54f0, 7a70, 2725) | [iwlwifi.c](../../../kernel/wifi/iwlwifi.c), [iwl_gen3.c](../../../kernel/wifi/iwl_gen3.c) | Parcial: chega ao ALIVE e não registra rádio; só o firmware do 51f1 está no repositório | host: `tools/iwltest.c` lê o `.ucode` |
| Pilha 802.11 de estação (aberta, WPA2-PSK, CCMP-128) | [ieee80211.c](../../../kernel/wifi/ieee80211.c), [wpa.c](../../../kernel/wifi/wpa.c) | Implementada; sem HT/VHT, PMF, roaming e rede oculta | host: `tools/wifitest.c` 16 ok |
| WPA3-SAE (grupo 19, caçar-e-bicar, H2E) | [sae.c](../../../kernel/wifi/sae.c) | Só a criptografia; a conexão não chama | host: `tools/sae_host.c` 16 ok (vetores do anexo J.10; no `tools/build.sh`) |
| Rádio Wi-Fi simulado | [sim.c](../../../kernel/wifi/sim.c) | Implementado; liga com o arquivo `wifi-simulado` do `build.ps1 -Tests` | pode rodar no QEMU; não há placar registrado |
| Transporte Bluetooth HCI USB (classe E0/01/01) | [bluetooth.c](../../../kernel/dev/bluetooth.c) | Implementado | nada; o QEMU não emula adaptador |
| Firmware Bluetooth Realtek RTL8821C (0bda:c821 e 12 VIDs de OEM) | [btrtl.c](../../../kernel/bt/btrtl.c) | Implementado | host: `tools/btrtl_host.c` 29 ok |
| Firmware Bluetooth Intel (8087) | [btintel.c](../../../kernel/bt/btintel.c) | Implementado, mas procura o arquivo no caminho errado (ver divergências) | nada |
| Bluetooth LE central (SMP SC e legado, RPA, GATT, HOGP, 4 enlaces) | [ble.c](../../../kernel/bt/ble.c) | Implementado | host: `tools/ble_host.c` 32 ok; `tools/bttest.c` 17 ok |
| Bluetooth clássico (SSP, L2CAP, A2DP com SBC, HID) | [classic.c](../../../kernel/bt/classic.c), [sbc.c](../../../kernel/bt/sbc.c) | Implementado | nada |
| SDP + AVRCP 1.6 | [avrcp.c](../../../kernel/bt/avrcp.c) | Implementado | host: `tools/avrcp_host.c` 26 ok (no `tools/build.sh`) |
| Firmware de dispositivos (40 arquivos) | [firmware/](../../../firmware) | Copiado para `/Sistema/Firmware` e lido pelo VFS | não se aplica |

## Testes de host da área

Os testes abaixo compilam o fonte do driver no host com `-DMOS_HOST_TEST`, contra um chip simulado ou dados gravados. Só uma parte está no [tools/build.sh](../../../tools/build.sh). O resto se roda à mão, com o comando que fica no topo de cada arquivo ou em [plataforma-amd.md](../../plataforma-amd.md#testes-de-host-rodam-no-linux-sem-build).

| Teste | No `build.sh` | Placar |
|---|---|---|
| `r8169_host` | sim | 68/68 |
| `rtw88_host`, `rtw88_chip_host` | sim | 21 ok, 36 ok |
| `sae_host`, `avrcp_host` | sim | 16 ok, 26 ok |
| `amdgpu_host`, `amdgpu_pm4_host`, `amdgpu_atom_host`, `amdgpu_vbios_host`, `amdgpu_dml1_host`, `amdgpu_dcnbw_host`, `amdgpu_dcn_host`, `amdgpu_hw_host` | sim | 753/753, 33/33, 27/27, 14/14, 34/34, 67/67, 21/21, 429/429 |
| `aml_host` | não | `aml-teste: ok` (52 verificações) e `aml-real: ok`, registrados em [plataforma-amd.md](../../plataforma-amd.md); precisa do `iasl` e das tabelas, que não estão no repositório |
| `iommu_host` | não | `iommu: ok` |
| `disktest`, `hidcc_host`, `usb_iso_host` | não | `disktest: ok`, `hidcc: ok`, `usb-iso: ok` |
| `uac_core_test.sh` | não | `uac_core: ok` |
| `uvc_core_test.sh` | não | sem placar guardado; o commit `cc0ee6dc` cita o teste |
| `ble_host`, `btrtl_host`, `bttest`, `wifitest`, `iwltest` | não | 32 ok, 29 ok, 17 ok, 16 ok, lê o `.ucode` |
| `gpu_abi_test` | não | `gpu abi ok` |
| `tls_local_test` | não | 31/31 (registro em [rede-apps.md](../../rede-apps.md)) |

Na escrita deste manual (13 dez. 2026, macOS, clang do Xcode, saída fora de `build/`), foram reexecutados:

- `r8169_host`, `iommu_host` (sem IVRS) e `gpu_abi_test`;
- os oito `amdgpu_*_host`;
- `uac_core_test.sh`;
- os testes de Wi-Fi e Bluetooth da tabela.

Todos passaram com o placar acima. O `aml_host` só compilou: falta o `iasl` e as tabelas reais não estão no repositório. Os placares que não foram reexecutados vêm do doc citado.

## Divergências encontradas

Docs antigos que contradizem o código. Nestes casos o manual segue o código.

| Doc | O que diz | O que o código faz |
|---|---|---|
| [README.md](../../../README.md), "Limitações conhecidas" | "O vsync dos chips de display da AMD (DCN) não é lido" e "Sem GPU" | `amdgpu_probe` ([amdgpu.c](../../../kernel/dev/amdgpu/amdgpu.c)) mede o OTG (`measure_refresh`, `vsync_ok`), e `gpu_vsync_wait` ([gpu.c](../../../kernel/dev/gpu.c)) chama `amdgpu_vblank_wait` para 15D8/15DD. Existe um driver AMD nativo, que só passou em teste de host |
| [README.md](../../../README.md), "Limitações conhecidas"; [compat-apps.md](../../compat-apps.md); comentário do topo de `userland/libsystem/securetransport.c` | SecureTransport "sem ALPN e sem certificado de cliente" | `tls_set_alpn` e `tls_set_client_identity` em [tls.c](../../../kernel/net/tls.c), `MOS_NET_TLS_ALPN`/`MOS_NET_TLS_IDENTITY` em [usersock.c](../../../kernel/net/usersock.c), `SSLSetALPNProtocols`/`SSLSetCertificate` no SecureTransport. [rede-apps.md](../../rede-apps.md) registra 31/31, mas a linha 82 dele ainda diz "falta certificado de cliente". O comentário do topo de `tls.c` ("respondemos com Certificate vazio") também ficou velho |
| [README.md](../../../README.md), "Limitações conhecidas" | "WPA3 não entra" | Confere com o efeito, não com o código. O SAE está implementado e passa nos vetores ([sae.c](../../../kernel/wifi/sae.c), `sae_host` 16 ok), mas nenhuma função `sae_*` é chamada pela conexão em [ieee80211.c](../../../kernel/wifi/ieee80211.c) |
| [README.md](../../../README.md), roadmap item 6 e linha "Áudio" | AAC e Opus sem decodificador; fdk-aac e libopus não incluídos | `userland/third_party/fdk-aac` e `userland/third_party/opus` existem e o [tools/build-midia.sh](../../../tools/build-midia.sh) os compila (FDK AAC 2.0.3, libopus 1.5.2); [falta-compat.md](../../falta-compat.md) e [midia-licencas.md](../../midia-licencas.md) registram 9/9 no host. Fica fora desta área, mas apareceu na leitura do áudio |
| [README.md](../../../README.md), microfone e câmera | "o portão de TCC existe" | Existe só no libSystem (`userland/libsystem/coreaudio.c`). No kernel, `DEV_AUDIO_READ` em `gamepad_syscall` ([gamepad.c](../../../kernel/dev/gamepad.c)) entrega a captura sem conferir permissão |
| [roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md), §5 item 8 | O firmware de PHY `rtl8168h-2.fw` "não é carregado" | `phy_config_8168h` chama `r8169_firmware("rtl_nic/rtl8168h-2.fw")` em [r8169.c](../../../kernel/dev/r8169.c) desde o commit `d9f25efb`, lendo de `/Sistema/Firmware`. [rede-hardware.md](../../rede-hardware.md), item 19, concorda com o código |
| [plataforma-amd.md](../../plataforma-amd.md), A5 e "O que só o hardware responde" | O S3 espera o vídeo (`PM_RESTORES_DISPLAY`, "pendente") e hoje é "s2idle até os ganchos de CPU, vídeo e rede existirem" | Os três ganchos existem. `amdgpu_pm_register` ([amdgpu/pm.c](../../../kernel/dev/amdgpu/pm.c)) declara `PM_RESTORES_DISPLAY` quando o VBIOS carrega, e `smp_init` ([kernel/arch/smp.c](../../../kernel/arch/smp.c)) registra o hotplug de CPU |
| [plataforma-amd.md](../../plataforma-amd.md), A9 | O `_PRT` aparece como pronto, como se roteasse os dispositivos | `acpi_pci_irq` não tem chamador. Os drivers com INTx usam `pci_dev_t.irq`, o registrador 0x3C (por exemplo [virtio_gpu.c](../../../kernel/dev/virtio_gpu.c)) |
| [plataforma-amd.md](../../plataforma-amd.md), A9 | A BIOS tem `LNKE._SRS` lendo `PIRE` | O comentário em `link_irq` ([acpi_prt.c](../../../kernel/dev/acpi_prt.c)) fala em LNKE..LNKH. Um dos dois está impreciso |
| [plataforma-amd.md](../../plataforma-amd.md), I1 | IOMMU com "MMIO e BARs bloqueados" | `iommu_build_identity` ([iommu_pt.c](../../../kernel/dev/iommu_pt.c)) arredonda as faixas para 2 MiB. MMIO que divide uma página de 2 MiB com a RAM fica mapeado |
| [plataforma-amd.md](../../plataforma-amd.md), U4 | `usb_register_driver()` atende os drivers de classe de outros módulos (UVC, áudio USB) | Ninguém chama `usb_register_driver`. `usb_uvc_driver` e `usb_uac_driver` estão na tabela fixa `drivers[]` de [usb.c](../../../kernel/dev/usb.c). O comentário do topo de [usb.h](../../../kernel/include/usb.h) também lista só hid, hub, msc e bluetooth |
| [plataforma-amd.md](../../plataforma-amd.md), H1 | Tratamento do ALC269VC (fone 0x15 com HP+EAPD, microfone 0x18) | Não há código por codec. `codec_probe`, `build_paths`, `pin_rank` e `setup_path` em [hda.c](../../../kernel/dev/hda.c) são genéricos e escolhem os pinos pela configuração padrão |
| [plataforma-amd.md](../../plataforma-amd.md), A5 | No S3, o HDA/HDMI "refaz codec e streams" | Só quando o HDMI é espelho do analógico. Com o HDMI como saída principal, `hda_pm_resume` só desmuta e o controlador HDMI não é refeito |
| [gpu-abi.md](../../gpu-abi.md) (abertura) e [metal-gpu-needs.md](../../metal-gpu-needs.md) | `MOS_GPU_ABI` vale 2 | [mos_gpu.h](../../../kernel/include/mos_gpu.h) define 3. O próprio `gpu-abi.md` tem uma seção "Revisão 3" mais abaixo |
| [gpu-amd.md](../../gpu-amd.md), "O que já roda no boot" | O driver não chama `pm_register`; `KMS_SET` com outro tamanho devolve `-MOS_EINVAL`; os BOs ficam presos quando o processo sai | `amdgpu_engines_init` → `amdgpu_pm_register`; `gpu_kms_set` chama `amdgpu_display_set`, que troca o modo; `gpu_proc_exit` ([gpu_abi.c](../../../kernel/dev/gpu_abi.c)) libera os BOs na saída e no exec |
| [gpu-amd.md](../../gpu-amd.md), tabela de fases | F4b ⬜ com F4b-1..8 ✅; F10 ⬜ com a integração já em `gpu.c`; E1 "sem `PM_RESTORES_DISPLAY`"; F6 "falta vblank por IRQ" com F6b ✅ | Contradição interna do doc. O código está no estado das subfases marcadas ✅ |
| [gap-ravynos.md](../../gap-ravynos.md), linhas 42 e 44 | AHCI e NVMe "(polling…)", AHCI só LBA48 | `ahci_smp_ready` arma MSI e `nvme_smp_ready` arma MSI-X/MSI. O AHCI também tem NCQ e TRIM |
| [gap-ravynos.md](../../gap-ravynos.md), linha 121 | IOHIDFamily "para quando o xHCI existir" | [xhci.c](../../../kernel/dev/xhci.c) existe |
| [gap-ravynos.md](../../gap-ravynos.md) | RTL8139 ✅ | Não há registro de execução em doc nem em script |
| [ipv6.md](../../ipv6.md), "Falta" | O mOS "ainda não tem UDP para os apps" | [userudp.c](../../../kernel/net/userudp.c) existe e [falta-compat.md](../../falta-compat.md) registra 34/34 no QEMU |
| [bluetooth-realtek.md](../../bluetooth-realtek.md) | "RPA não é resolvido: o mOS não pede a IRK"; "o driver Wi-Fi ainda não existe" | [ble.c](../../../kernel/bt/ble.c) tem `irk_add`, `rpa_resolve` e `rl_sync`, e o rtw88 existe desde o PR #279 |
| [rede-hardware.md](../../rede-hardware.md), "Arquitetura do Wi-Fi" | WPA3, PMF, roaming e economia de energia em `ieee80211.c`; arquivos `rtw_reg.h`, `rtw_pci.c`, `rtw_mac.c`, `rtw_phy.c`, `rtw_fw.c`, `rtw_coex.c`; `rtw88_chip_host` com 32/32, 37/37 e 39/39 | Nada disso está no `ieee80211.c`. Os arquivos reais são `rtw.h`, `rtw_core.c`, `rtw_pwr.c`, `rtw8821c.c` e `rtw8821c_table.c`. O placar de hoje é 36 ok e 0 falhas |
| `kernel/wifi/iwlwifi.c` × `iwl_gen3.c` (comentários) | O primeiro diz "etapas testadas no hardware real"; o segundo, "Ainda NÃO validado em hardware" | Não há log de hardware no repositório. O manual segue o segundo |
| Commit `f3bbd80d` | `ble_host` e `btrtl_host` "no CI" | Não há workflow no repositório, e nenhum dos dois está no `tools/build.sh` |
| Comentários de código | `sae.c` cita `tools/wifi_stack_host.c`; `wifi.c` cita `wifi/rt2800usb.c`; `tools/sbctest.c` cita `tools/sbctest.ps1`; `net.h` dá virtio-net como exemplo de `netdev_t`; `tools/build.sh` diz que copia firmware "Intel e Realtek" | Nenhum desses arquivos ou drivers existe (o `wifi_rt2800_probe` é uma função fraca que devolve `false`). O `build.sh` copia a pasta `firmware/` inteira, `amdgpu/` incluída |

### Achados de código (não são divergência de doc)

Coisas que a leitura encontrou e que um contribuidor deve conhecer. Nenhuma foi corrigida aqui, porque esta tarefa só escreve no manual.

- **Bluetooth Intel não acha o firmware.** O build põe os `ibt-*.sfi` em `/Sistema/Firmware/intel/`. Já `load_file` em [btintel.c](../../../kernel/bt/btintel.c) abre `/Sistema/Firmware/ibt-%04x-%04x.sfi`, sem o `intel/`. O par `ibt-19-0-4.*` não casa com nenhum nome que o código monta.
- **`ieee80211.c` não chama os ganchos opcionais do driver de rádio** (`set_chan`, `bss`, `powersave`). VHT/80 MHz, a escolha de taxa pelo firmware e o LPS do rtw88 só rodam no teste de host.
- **Escolha do S3.** `s3_blocker` em [pm.c](../../../kernel/dev/pm.c) aceita o S3 se pelo menos um driver de rede declarou `PM_RESTORES_NET`, sem conferir cada placa presente.
- **Gerador do ISS do TCP.** O número de sequência inicial (`tcb_new` em [tcp.c](../../../kernel/net/tcp.c)), o id do DNS e a porta efêmera usam um xorshift semeado pelo `rdtsc` (`rand32`), não o CSPRNG de [crypto.c](../../../kernel/net/crypto.c).
- **`MOS_GPU_KMS_GET` do conector 1.** Antes de o conector 1 receber um `KMS_SET`, a chamada devolve os dados do conector 0 ([gpu_abi.c](../../../kernel/dev/gpu_abi.c)).
- **Aviso de várias saídas da AMD.** `gpu_init` manda o usuário a "Ajustes > Monitores" para trocar o modo. O painel ([kernel/apps/prefs.c](../../../kernel/apps/prefs.c)) só chama `display_set_layout`, e nada fora de `gpu_abi.c`/`gpu.c` chama `amdgpu_display_set`.
