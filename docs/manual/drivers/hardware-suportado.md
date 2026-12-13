# Hardware suportado

Esta página separa os drivers pelo nível de evidência que cada um tem. Ela não diz o que "funciona". Diz o que foi executado, onde, e com que resultado registrado.

| Nível | O que conta como evidência |
|---|---|
| **Hardware real** | O mOS rodou numa máquina física e há log guardado (serial, `boot.log` ou doc com o resultado) |
| **QEMU** | O mOS rodou numa VM e um doc ou commit registra o resultado. Quando o dispositivo está em toda VM mas nenhum doc guarda a saída dele, a página diz "sem log" |
| **Só teste de host** | Um programa em `tools/` compilou o fonte do driver com `-DMOS_HOST_TEST` e o exercitou contra um chip simulado, uma tabela ACPI gravada ou um despejo de registradores. Prova a lógica, não o hardware |
| **Só código** | Compila e está no kernel, mas não há registro de execução (no máximo `zig cc -fsyntax-only`) |

## Hardware real: nada até 13 dez. 2026

Nenhum driver desta área tem registro de execução do mOS numa máquina física. Os documentos que poderiam ter esse registro dizem o contrário:

- O [README da raiz](../../../README.md#limitações-conhecidas) diz que som, USB, Bluetooth, SATA, NVMe e rede "foram ensaiados no QEMU/OVMF, não numa máquina física".
- [roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md) avisa que "não é evidência de uma execução".
- [plataforma-amd.md](../../plataforma-amd.md) marca cada item de plataforma como "✅ código; ⬜ hardware".
- [gpu-amd.md](../../gpu-amd.md) diz "Nada aqui foi executado no hardware pelo mOS ainda".

Os números de hardware que aparecem no manual vêm de **leituras feitas no Linux do PC de referência**, só leitura, em 15 e 16 nov. 2026:

- `lspci -nn`;
- as tabelas ACPI (DSDT, SSDT1..6, FACP, APIC, IVRS, HPET, MCFG). Elas não entram no repositório, porque são do fabricante;
- registradores da GPU pelo debugfs do `amdgpu`;
- o EDID do monitor (`tools/testdata/amdgpu/edid-hdmi-thiago.bin`);
- o despejo de BB do Wi-Fi (`tools/rtw88-fixture/bb_8821ce_linux.txt`);
- os descritores HID do teclado e do mouse (`tools/hidcc/*.rd`).

Essas leituras alimentam os testes de host. Elas não são execução do mOS.

O primeiro boot no PC já tem o caminho pronto, e esse caminho só foi exercitado na VM. Num boot `PRIMEIRO_BOOT`, o kernel chama `storage_seal()` ([storage.c](../../../kernel/dev/storage.c)) e só grava as faixas do `\EFI\mOS\boot.log`. O `tools/ler-boot-log.py` lê esse log depois, no Ubuntu. Isso rodou em 2 boots seguidos no KVM com uma ESP de dual boot falsa ([instalar-no-pc.md](../../instalar-no-pc.md#testes)). As linhas de log que o primeiro boot real deve mostrar estão em [plataforma-amd.md](../../plataforma-amd.md#o-que-só-o-hardware-responde) e em [roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md#5-o-que-só-a-máquina-física-responde).

## O PC de referência, peça por peça

O alvo de hardware do projeto é um Ryzen Embedded R2544 (APU Raven2/Picasso, FCH 51/61) com SSD SATA Kingspec KY281. Os IDs abaixo vêm de [plataforma-amd.md](../../plataforma-amd.md), [rede-hardware.md](../../rede-hardware.md), [gpu-amd.md](../../gpu-amd.md) e [dual-boot.md](../../dual-boot.md). Para cada peça existe código específico no mOS, e nenhuma delas rodou.

| Peça | ID | Driver | Melhor evidência |
|---|---|---|---|
| CPU: P-states 3350/2000/1600 MHz | `_PSS` do SSDT2 | [cpufreq.c](../../../kernel/dev/cpufreq.c) | host (harness AML com as tabelas reais) |
| Firmware ACPI: DSDT + 6 SSDT, `\_S3`, `\_S5`, EC, zona térmica | — | [acpi.c](../../../kernel/dev/acpi.c), [aml.c](../../../kernel/dev/aml.c), [pm.c](../../../kernel/dev/pm.c) | host: 2084 nós, 0 erros de AML |
| IOMMU AMD-Vi | 1022:15d1 | [iommu.c](../../../kernel/dev/iommu.c) | host (`iommu_host` com a IVRS real) |
| SATA (FCH) | 1022:7901 | [ahci.c](../../../kernel/dev/ahci.c) | host (`disktest`); o AHCI do QEMU é outro chip (ICH9) |
| USB xHCI | 1022:15e0, 1022:15e1 | [xhci.c](../../../kernel/dev/xhci.c) | só código para este chip; o xHCI do QEMU é o `qemu-xhci` |
| Hubs Genesys USB 2 / USB 3 | 05e3:0610, 05e3:0626 | [usb_hub.c](../../../kernel/dev/usb_hub.c) | só sintaxe |
| Teclado Satechi e mouse Sunplus | USB HID | [usb_hid.c](../../../kernel/dev/usb_hid.c), [hid_cc.c](../../../kernel/dev/hid_cc.c) | host (`hidcc_host` com os descritores reais) |
| GPU Vega da APU (Picasso) | 1002:15d8 | [amdgpu/](../../../kernel/dev/amdgpu) | host (`amdgpu_hw_host` 429/429 e mais 7 testes) |
| Monitor 5120x1440 no HDMI | EDID gravado | [amdgpu/edid.c](../../../kernel/dev/amdgpu/edid.c) | host (`amdgpu_host`) |
| Áudio HDMI/DP da GPU | 1002:15de, codec 1002:aa01 | [hda_hdmi.c](../../../kernel/dev/hda_hdmi.c), [amdgpu/audio.c](../../../kernel/dev/amdgpu/audio.c) | lado da GPU no host; codec: nada |
| HD Audio do FCH, codec ALC269VC | 1022:15e3 | [hda.c](../../../kernel/dev/hda.c) | só código para este chip (o caminho genérico rodou no QEMU) |
| ACP (coprocessador de áudio) | 1022:15e2 | [acp.c](../../../kernel/dev/acp.c) | host (harness AML: "0 dispositivos filhos", vai para D3hot) |
| Ethernet RTL8168H (XID 0x541) | 10ec:8168 rev 0x15 | [r8169.c](../../../kernel/dev/r8169.c) | host (`r8169_host` 68/68) |
| Wi-Fi RTL8821CE | 10ec:c821 | [rtw88/](../../../kernel/wifi/rtw88) | host (`rtw88_host`, `rtw88_chip_host`; 421 de 485 registradores de BB batem com o despejo do Linux) |
| Bluetooth RTL8821C (USB, combo do Wi-Fi) | 0bda:c821 | [bluetooth.c](../../../kernel/dev/bluetooth.c), [btrtl.c](../../../kernel/bt/btrtl.c), [ble.c](../../../kernel/bt/ble.c) | host (`btrtl_host` 29 ok, `ble_host` 32 ok); o transporte USB: nada |

## QEMU

Os dois scripts de VM ligam conjuntos diferentes de dispositivos. Isso decide o que cada sessão de QEMU pode ter exercitado.

| Dispositivo emulado | [tools/qemu-mac.sh](../../../tools/qemu-mac.sh) | [run.ps1](../../../run.ps1) | Driver |
|---|---|---|---|
| Máquina `q35` com OVMF | sim | sim | [pci.c](../../../kernel/dev/pci.c), [acpi.c](../../../kernel/dev/acpi.c) |
| Disco de boot por `if=ide` (vira AHCI ICH9 no q35) | sim | sim (padrão) | [ahci.c](../../../kernel/dev/ahci.c) |
| NVMe | sim, o `apps.img`, se existir | `-BootNvme`, `-NvmeDisk` | [nvme.c](../../../kernel/dev/nvme.c) |
| `qemu-xhci` | sim | sim | [xhci.c](../../../kernel/dev/xhci.c) |
| `usb-kbd`, `usb-tablet` | sim | só com `-UsbInput` (com `usb-mouse` e `usb-storage`) | [usb_hid.c](../../../kernel/dev/usb_hid.c) |
| `usb-storage` | não | `-BootUsb` ou `-UsbInput` | [usb_msc.c](../../../kernel/dev/usb_msc.c) |
| Teclado e mouse PS/2 | sim (o q35 sempre tem i8042) | sim, é a entrada padrão | [input.c](../../../kernel/dev/input.c) |
| `e1000` (82540EM, 8086:100E) | sim (`-nic user,model=e1000`) | sim (sem `-NoNet`) | [e1000.c](../../../kernel/dev/e1000.c) |
| `intel-hda` + `hda-duplex` | **não** | sim | [hda.c](../../../kernel/dev/hda.c) |
| `-vga std` | sim | sim (padrão) | GOP + [gpu.c](../../../kernel/dev/gpu.c) |
| `virtio-vga` | não | `-Vga virtio`, `-Monitores N` | [virtio_gpu.c](../../../kernel/dev/virtio_gpu.c) |

Sem o `-nic none`, o QEMU q35 põe uma e1000e (8086:10D3) por padrão. O `run.ps1` evita isso de propósito. O ID está na tabela do [e1000.c](../../../kernel/dev/e1000.c), mas não há execução registrada com ele.

O que tem resultado registrado no QEMU:

| Componente | Resultado | Fonte |
|---|---|---|
| Boot até o desktop (PCI, ACPI, AHCI, xHCI, GOP, serial) | autoteste com 443 ok; desktop pronto em 1,35 s (TCG, `-cpu Nehalem-v2`, 4 núcleos) | commit `657e3b07` |
| AHCI + page cache + política de escrita | `unit: RESUMO: 160 verificações ok, 0 FALHA(S)` (QEMU/KVM, 15 nov.) | [README da raiz](../../../README.md) |
| NVMe (fila recriada depois do SMP) | o Postico sobe lendo 34 imagens Mach-O do `apps.img` | commit `1a68153c` |
| `boot.log` do modo seguro | 2 boots no KVM; o sha256 da imagem fora do `boot.log` não muda | [instalar-no-pc.md](../../instalar-no-pc.md#testes) |
| e1000 + TCP | nettest 16/16 | [compat-apps.md](../../compat-apps.md) |
| e1000 + IPv6 | net6test 11/11 (7 nov.) | [ipv6.md](../../ipv6.md) |
| e1000 + UDP | udptest 34/34 | [falta-compat.md](../../falta-compat.md) |
| TLS (SecureTransport) | tlstest 16/16 | [compat-apps.md](../../compat-apps.md) |
| HD Audio + mixer | AudioTest 42/42, com o WAV conferido no host. **Resultado antigo, não reexecutado** | [falta-compat.md](../../falta-compat.md) |
| Vsync pela porta VGA `0x3DA` | a medição do boot reprova (o VGA do QEMU alterna o bit a cada leitura) e a cópia segue sem esperar | [README da raiz](../../../README.md#limitações-conhecidas) |

Componentes que estão em toda VM, mas sem log de resultado guardado: PS/2, `usb-kbd`/`usb-tablet` pelo xHCI, leitura do RTC. Componentes que dá para ligar, mas sem resultado registrado: virtio-gpu (2D e 3D), `usb-storage`, rádio Wi-Fi simulado ([sim.c](../../../kernel/wifi/sim.c)). No QEMU, o IOMMU e o cpufreq se desligam sozinhos (sem IVRS, sem `_PSS`), e o repouso é sempre s2idle: o VGA padrão e o e1000 não declaram `PM_RESTORES_*` ([energia.md](energia.md)).

O QEMU não emula: RTL8168, RTL8821CE, adaptador Bluetooth, GPU AMD, ACP, AC'97 neste projeto (nenhum script o liga), câmera UVC e áudio USB.

## Só teste de host

| Componente | Teste | Placar | No `tools/build.sh` |
|---|---|---|---|
| Interpretador AML, `_PRT`, métodos de S3/S5/térmica, `_PSS` | `tools/aml_host.c` + `tools/aml_tests/teste.asl` | `aml-teste: ok` (52 verificações), `aml-real: ok` com as tabelas do PC | não |
| Tabela do IOMMU com a IVRS real | `tools/iommu_host.c` | `iommu: ok` | não |
| NCQ, TRIM, PRP/SGL | `tools/disktest.c` | `disktest: ok` | não |
| TRIM do FAT, page cache | `tools/fattrim_test.c`, `tools/pcache_hosttest.c` | ver [armazenamento.md](armazenamento.md#testes-e-onde-rodou) | não |
| Teclas de mídia HID | `tools/hidcc_host.c` | `hidcc: ok` | não |
| Contas do USB isócrono | `tools/usb_iso_host.c` | `usb-iso: ok` | não |
| Núcleo UVC | `tools/uvc_core_test.sh` | sem placar guardado; o commit `cc0ee6dc` cita o teste ([entrada-e-usb.md](entrada-e-usb.md#testes-e-onde-rodou)) | não |
| Núcleo do áudio USB | `tools/uac_core_test.sh` | `uac_core: ok` | não |
| RTL8168H (chip simulado) | `tools/r8169_host.c` | 68/68 | sim |
| GPU AMD inteira (8 testes) | `tools/amdgpu_*_host.c` | hw 429/429, amdgpu 753/753, pm4 33/33, atom 27/27, vbios 14/14, dml1 34/34, dcnbw 67/67, dcn 21/21 | sim |
| ABI `SYS_GPU` | `tools/gpu_abi_test.c` | `gpu abi ok` | não |
| TLS com ALPN e certificado de cliente | `tools/tls_local_test.c` | 31/31 | não |
| RTL8821CE (núcleo e chip simulado) | `tools/rtw88_host.c`, `tools/rtw88_chip_host.c` | 21 ok, 36 ok | sim |
| Criptografia WPA2 (PRF, PTK, MIC, CCMP) | `tools/wifitest.c` | 16 ok | não |
| WPA3-SAE | `tools/sae_host.c` | 16 ok | sim |
| Leitura do firmware Intel | `tools/iwltest.c` | lê o `.ucode` | não |
| Firmware Bluetooth Realtek | `tools/btrtl_host.c` | 29 ok | não |
| BLE: SMP, GATT, HOGP, RPA | `tools/ble_host.c`, `tools/bttest.c` | 32 ok, 17 ok | não |
| SDP + AVRCP | `tools/avrcp_host.c` | 26 ok | sim |

Na escrita deste manual (13 dez. 2026), os testes desta tabela foram reexecutados no macOS com o clang do Xcode, com saída fora de `build/`. As exceções são estas:

- `aml_host` só compilou: falta o `iasl` e as tabelas não estão no repositório;
- `disktest`, `hidcc_host` e `usb_iso_host`: o placar vem de [plataforma-amd.md](../../plataforma-amd.md);
- `tls_local_test`: o placar vem de [rede-apps.md](../../rede-apps.md);
- `fattrim_test`, `pcache_hosttest` e o `uvc_core_test.sh`: o placar está nas páginas de cada área.

## Só código, ou nada

| Componente | Situação |
|---|---|
| Repouso s2idle, escrita e alarme do RTC | só `zig cc -fsyntax-only` ([plataforma-amd.md](../../plataforma-amd.md) A6, R1) |
| Caminhos de CPU e PCI do S3; S3 do AHCI, xHCI, HDA, r8169 e RTL8821CE | nunca executaram (só os métodos AML no host) |
| Escrita do MSR de P-state; `program()` do IOMMU; EC, GPE e SCI em hardware | nunca executaram |
| Hubs USB 2/3, USB mass storage, controles de jogo (HID, XInput), driver UVC no kernel | sem registro |
| GPU Intel (detecção, vsync pelo pipe, troca de superfície), virtio-gpu | sem registro |
| `hda_hdmi.c`, AC'97, áudio USB isócrono | sem registro |
| RTL8139, os outros 76 IDs do e1000 | sem registro |
| Transporte Bluetooth HCI USB, Bluetooth clássico (A2DP, HID), envio de firmware do Bluetooth Intel | sem registro; o Intel nem acha o arquivo (ver [README](README.md#achados-de-código-não-são-divergência-de-doc)) |
| Wi-Fi Intel, da etapa 3 em diante | o próprio [iwl_gen3.c](../../../kernel/wifi/iwl_gen3.c) diz "Ainda NÃO validado em hardware" |

## O que não existe

Não há driver para:

- discos: IDE/PATA, virtio-blk, UAS;
- USB: EHCI, OHCI, UHCI (um dispositivo USB só aparece atrás de um xHCI);
- vídeo: NVIDIA, AMD fora da família Raven, troca de modo na Intel;
- rede: virtio-net, rede USB (CDC-ECM/NCM, RNDIS);
- Wi-Fi: Ralink/MediaTek (o `wifi_rt2800_probe` é uma função fraca que devolve `false`);
- plataforma: Intel VT-d, IOAPIC, ventoinha, bateria ACPI;
- áudio: I2S/PDM do ACP.

Todos os detalhes por área estão nas páginas listadas no [README](README.md).
