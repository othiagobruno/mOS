# GPU AMD nativa (família Raven: Raven, Picasso, Raven2)

Código em [kernel/dev/amdgpu/](../../../kernel/dev/amdgpu/) (~12,4 mil linhas). Alvo: a APU do PC de referência do
projeto, Ryzen Embedded R2544, `1002:15d8` (Picasso). Registro de fases e dos valores do hardware:
[docs/gpu-amd.md](../../gpu-amd.md).

**Estado em uma frase:** o driver inteiro (display, motores, VM por processo, ABI revisão 3, troca de modo, áudio
HDMI/DP, S3) passou só em testes de host contra modelos simulados do chip e contra valores lidos do hardware pelo
Linux. O mOS ainda não rodou numa GPU AMD: o [docs/gpu-amd.md](../../gpu-amd.md) diz "Nada aqui foi executado no
hardware pelo mOS ainda", e o QEMU não emula essa GPU.

Visão geral de onde cada peça está e como foi testada:

| Bloco | Arquivo | Teste de host (placar nesta revisão) |
|---|---|---|
| Probe, OTG, planos, vsync, troca no vblank, buffer duplo, alocador de VRAM | [amdgpu.c](../../../kernel/dev/amdgpu/amdgpu.c) | `amdgpu_hw_host` |
| Cabeçalhos de microcódigo, variante, nome do RLC | [ucode.c](../../../kernel/dev/amdgpu/ucode.c) | `amdgpu_host` (23 blobs reais de `firmware/amdgpu`) |
| EDID 1.3/1.4, CTA-861, DisplayID, DMT, CVT | [edid.c](../../../kernel/dev/amdgpu/edid.c) | `amdgpu_host` (EDID real do monitor do PC) |
| VBIOS pela VFCT e interpretador ATOM | [vbios.c](../../../kernel/dev/amdgpu/vbios.c), [atom.c](../../../kernel/dev/amdgpu/atom.c) | `amdgpu_vbios_host`, `amdgpu_atom_host` |
| SMU 10, GMC (MMHUB/GFXHUB), GART, SDMA 4.1, S3 | [engine.c](../../../kernel/dev/amdgpu/engine.c) | `amdgpu_hw_host` |
| IH (anel de interrupções), MSI, HPD, vblank | [irq.c](../../../kernel/dev/amdgpu/irq.c) | `amdgpu_hw_host` |
| GFX9: RLC, CP (PFP/CE/ME), anel GFX | [gfx.c](../../../kernel/dev/amdgpu/gfx.c) | `amdgpu_hw_host` (CP simulado que executa PM4) |
| Compute: MEC1 pipe 0 fila 0 | [compute.c](../../../kernel/dev/amdgpu/compute.c) | `amdgpu_hw_host` (MEC simulado) |
| GFXOFF e power gating | [gfxoff.c](../../../kernel/dev/amdgpu/gfxoff.c) | `amdgpu_hw_host` |
| VM por processo (VMID 1..15) | [vm.c](../../../kernel/dev/amdgpu/vm.c) | `amdgpu_hw_host` |
| ABI revisão 3 (lado AMD) | [abi.c](../../../kernel/dev/amdgpu/abi.c) | `amdgpu_hw_host` |
| Validador de PM4 | [pm4check.c](../../../kernel/dev/amdgpu/pm4check.c) | `amdgpu_pm4_host` |
| DDC/I2C, DDC/CI, AUX do DP | [ddc.c](../../../kernel/dev/amdgpu/ddc.c), [aux.c](../../../kernel/dev/amdgpu/aux.c) | `amdgpu_hw_host` |
| DCN 1.0: pipes, banda, DML1, troca de modo, telas | [dcn.c](../../../kernel/dev/amdgpu/dcn.c), [dcnbw.c](../../../kernel/dev/amdgpu/dcnbw.c), [dcnbw_auto.c](../../../kernel/dev/amdgpu/dcnbw_auto.c), [dml1.c](../../../kernel/dev/amdgpu/dml1.c), [modeset.c](../../../kernel/dev/amdgpu/modeset.c), [display.c](../../../kernel/dev/amdgpu/display.c) | `amdgpu_dcn_host`, `amdgpu_dcnbw_host`, `amdgpu_dml1_host`, `amdgpu_hw_host` |
| Áudio pela saída de vídeo (endpoint AZ) | [audio.c](../../../kernel/dev/amdgpu/audio.c) | `amdgpu_hw_host` |
| Registro na gerência de energia | [pm.c](../../../kernel/dev/amdgpu/pm.c) | `amdgpu_hw_host` |

## Identificação

- `gpu_init` ([kernel/dev/gpu.c](../../../kernel/dev/gpu.c)) só chama `amdgpu_probe` para `1002:15D8` e `1002:15DD`.
  As outras AMD (Renoir, Rembrandt, Navi...) são só nomeadas no log.
- `amd_raven_variant` ([ucode.c](../../../kernel/dev/amdgpu/ucode.c)): `rev_id` do NBIO (strap
  `RCC_DEV0_EPF0_STRAP0`) ≥ 8 → Raven2; senão `15D8` → Picasso; senão Raven. O prefixo do firmware sai daí
  (`raven2_`, `picasso_`, `raven_`).
- `amd_raven_rlc_name`: Picasso AM4 (rev PCI `C8..CF` ou `D8..DF`) usa `picasso_rlc_am4.bin`; Raven com SMU ≥
  `0x41E2B` usa `raven_kicker_rlc.bin`.
- Endereços de registrador: constantes em [regs.h](../../../kernel/dev/amdgpu/regs.h) e
  [dcn_regs.h](../../../kernel/dev/amdgpu/dcn_regs.h), tiradas da tabela de descoberta de IP do Picasso do PC (valores
  em [docs/gpu-amd.md](../../gpu-amd.md)). O driver **não** lê a tabela de descoberta de IP em tempo de execução; vale
  para a família Raven, que tem os mesmos deslocamentos. Tudo cabe nos 512 KiB do BAR5 (`AMD_MMIO_SIZE`).

## Sequência de inicialização

São duas fases. A primeira roda cedo, só com PCI e o framebuffer do GOP; a segunda espera o VFS, porque o
microcódigo vem de arquivo.

```mermaid
sequenceDiagram
    participant M as kernel/main.c
    participant G as gpu.c
    participant P as amdgpu_probe (amdgpu.c)
    participant E as amdgpu_engines_init (engine.c)
    participant X as gfx.c / compute.c / gfxoff.c
    M->>G: gpu_init()
    G->>P: amd_probe → amdgpu_probe(fb do GOP)
    P->>P: BAR0 (VRAM) e BAR5 (MMIO), strap → variante
    P->>P: MC_VM_FB_LOCATION → faixa da VRAM (recusa > 4 GiB)
    P->>P: lê os 4 OTGs e planos (HUBP), acha o que mostra o GOP (inclusive dividido em pipes)
    P->>P: HPD, alocador de VRAM (WC), measure_refresh → vsync_ok
    G->>G: amdgpu_set_main (AMD é dona da tela)
    Note over M: ps2, usb, ahci, nvme, vfs_init, áudio, rede, Wi-Fi, Bluetooth
    M->>G: gpu_late_init()
    G->>E: amdgpu_engines_init
    E->>E: amdgpu_vbios_load (VFCT do ACPI → ATOM, saídas, DDC/HPD)
    E->>E: amdgpu_pm_register (PM_RESTORES_DISPLAY só com VBIOS)
    E->>E: smu_init (SMU 10, PowerUpSdma)
    E->>E: gmc_init (MMHUB + GFXHUB, GART de 256 MiB)
    E->>E: amdgpu_smu_dpm_clocks, amdgpu_ih_init (IH + MSI 0xE0)
    E->>E: sdma_init (raven*/picasso_sdma.bin)
    E->>X: amdgpu_gfx_init: golden, RLC, CP, teste de anel e de IB
    X->>X: amdgpu_compute_init (MEC1/pipe 0/fila 0)
    X->>X: amdgpu_gfx_pg_enable (GFXOFF por último)
```

Cada etapa que falha desliga só o que depende dela e deixa um log `amdgpu: ...`: sem SMU os motores não sobem
("motores da GPU ficam desligados"), sem IH as fences vão por polling, sem GFX "tela e SDMA seguem". Em nenhum caso a
tela sai do framebuffer do GOP por causa de uma falha de motor.

### Fase 1: `amdgpu_probe` (display sem trocar o modo)

- A UEFI já fez o ASIC init e deixou a saída acesa. O driver não repete o ASIC init.
- Lê o timing de cada OTG (`amd_otg_decode`) e o plano de cada HUBP (`read_plane`). O pipe da tela é o plano que
  aponta para o endereço MC do framebuffer do GOP. Uma tela larga pode estar dividida em vários HUBPs lado a lado
  com a mesma superfície (no 5120×1440 do PC: HUBP0 com x 0..2559 e HUBP3 com 2560..5119); o probe soma as larguras e
  guarda `split_mask`.
- VRAM alocável: do fim do framebuffer do GOP até 16 MiB antes do topo dos 256 MiB visíveis, em blocos de 64 KiB
  (`AMD_VRAM_CHUNK`), mapeada write-combining (`vmm_map_wc`).
- `measure_refresh` conta quadros do OTG em 100 ms; 20..250 Hz liga `vsync_ok`.

A partir daí:

- `gpu_vsync_wait` → `amdgpu_vblank_wait`: com IH e MSI e vblanks chegando, dorme (`hlt`, só se as interrupções
  estiverem ligadas) até o contador de VSTARTUP andar; sem interrupção em 40 ms, volta a ler `OTG_STATUS` e a posição.
- `gpu_present` → `amdgpu_present`: buffer duplo da tela do compositor na VRAM. O primeiro quadro copia a tela
  inteira para um buffer novo e troca (`amdgpu_flip`, trava do OTG, confirmação por `EARLIEST_INUSE`); os seguintes
  copiam a área suja deste quadro e a do anterior para o buffer de trás e trocam. Se a troca não terminar em
  2 000 000 voltas, `scr_disable` devolve a frente ao GOP (pelo SDMA, senão pela CPU) e o compositor volta à cópia
  direta. Exige pitch do GOP alinhado a 256 bytes.

### Fase 2: motores

| Motor | Função | O que liga |
|---|---|---|
| SMU 10 (MP1) | `smu_init`, `amdgpu_smu_send` | caixa de mensagens (`C2PMSG` 66/82/90), versão, `PowerUpSdma`; depois `PowerUpGfx`, `DisableGfxOff`/`EnableGfxOff` |
| GMC | `gmc_init` | MMHUB 1.0 e GFXHUB 1.0: abertura do sistema na VRAM, AGP desligado, TLB L1, L2, contexto 0 com GART plana de 256 MiB |
| IH | `amdgpu_ih_init` | anel de 64 KiB na RAM com endereço de barramento e snoop, MSI no vetor `0xE0` do LAPIC do BSP; trap do SDMA, EOP do GFX/compute, HPD1..6, VSTARTUP e FLIP |
| SDMA 4.1 | `sdma_init` | microcódigo direto nos registradores, anel na VRAM, `COPY_LINEAR`, cópia de retângulo, `CONST_FILL`, fences |
| GFX9 | `amdgpu_gfx_init` | golden registers (`gc_9_1` + rv1/rv2 + comum), constantes por VMID, RLC (`rlc_resume`), CP PFP/CE/ME (`cp_resume`), teste por `SCRATCH_REG0` e por IB (`gfx_tests`), fences `RELEASE_MEM` com EOP |
| Compute | `amdgpu_compute_init` | MEC1/pipe 0/fila 0 programada direto (sem KIQ), MQD na VRAM, doorbell de 64 bits no BAR2 |
| GFXOFF | `amdgpu_gfx_pg_enable` | anel GFX por doorbell, tabela de saltos para o RLC, PG do GFX/CP; todo acesso a registrador do GC passa por `amdgpu_gfxoff_get/put` |

A família Raven carrega microcódigo direto nos registradores `*_UCODE_ADDR/DATA` (sem PSP). Não há filas de usuário
nem MEC2.

### Firmware

`amdgpu_fw_load` ([engine.c](../../../kernel/dev/amdgpu/engine.c)) lê `/Sistema/Firmware/amdgpu/<nome>` do VFS. O
[tools/build.sh](../../../tools/build.sh) copia a pasta [firmware/](../../../firmware/) inteira para
`mOS/Sistema/Firmware` na ESP. Em `firmware/amdgpu` há 23 arquivos (`raven_*` 8, `picasso_*` 8, `raven2_*` 7: PFP, ME,
CE, MEC, RLC, SDMA, `gpu_info`, mais `picasso_rlc_am4` e `raven_kicker_rlc`), do linux-firmware, licença
"Redistributable-amdgpu" em [firmware/amdgpu/LICENSE.amdgpu](../../../firmware/amdgpu/LICENSE.amdgpu): só
redistribuição binária. Detalhes em [firmware.md](firmware.md).

## Telas: DCN 1.0

Porte das sequências do `display/dc` da AMD (MIT) para um plano por tela, sem escala, em 1 ou 2 pipes:

- [vbios.c](../../../kernel/dev/amdgpu/vbios.c): imagem do VBIOS pela tabela ACPI `VFCT` (`amdgpu_vbios_load` →
  `acpi_find_table("VFCT")`), tabelas atomfirmware `dce_info`, `display_object_info` v1.4 e `gpio_pin_lut` (conector,
  UNIPHY, linha DDC e pino HPD de cada saída).
- [atom.c](../../../kernel/dev/amdgpu/atom.c): interpretador do bytecode ATOM (as tabelas de comando `SetPixelClock`,
  `DIGxEncoderControl`, `UNIPHYTransmitterControl`). Diferenças de propósito em relação ao do Linux: toda leitura é
  conferida contra o tamanho da imagem, laço preso é cortado por orçamento de instruções, `CALL_TABLE` tem limite de
  profundidade.
- [ddc.c](../../../kernel/dev/amdgpu/ddc.c): motor de I2C do DCN com arbitragem com o DMCU; EDID ao vivo
  (`amdgpu_ddc_read_edid`, segmentos E-DDC) e DDC/CI (`amdgpu_ddcci_get_vcp`/`set_vcp`). [aux.c](../../../kernel/dev/amdgpu/aux.c):
  AUX do DisplayPort (`amdgpu_aux_xfer`, `amdgpu_aux_read_edid`), até 16 bytes por transação, novas tentativas em
  DEFER.
- [dcnbw_auto.c](../../../kernel/dev/amdgpu/dcnbw_auto.c) é cópia literal do `dcn_calc_auto.c` da AMD (só as quatro
  funções ganharam o prefixo `amd_dcnbw_`); [dcnbw.c](../../../kernel/dev/amdgpu/dcnbw.c) faz o papel do
  `dcn_validate_bandwidth` com a política do Linux no Raven. [dml1.c](../../../kernel/dev/amdgpu/dml1.c) calcula RQ e
  DLG/TTU do HUBP.
- [dcn.c](../../../kernel/dev/amdgpu/dcn.c): HUBBUB, HUBP, DPP, MPC, OPP, OTG. [modeset.c](../../../kernel/dev/amdgpu/modeset.c)
  (`amdgpu_modeset`): relógios (dispclk, DPREFCLK), PLL do PHY, encoder DIG, HDMI (AVI, SCDC do HDMI 2.0), DP
  (treino 8b/10b pelo AUX).
- [display.c](../../../kernel/dev/amdgpu/display.c): `amd_pick_mode` escolhe o modo pelo EDID; `amdgpu_dcn_init_hw`;
  `amdgpu_display_set` troca o modo de uma saída mantendo as outras; `amdgpu_display_save`/`amdgpu_display_restore`
  para o S3.

Quem chama a troca de modo: só `gpu_kms_set` (de `MOS_GPU_KMS_SET`, ver [video-e-gpu.md](video-e-gpu.md)) quando o
tamanho pedido difere do OTG atual. Não achei chamador de `MOS_GPU_KMS_SET` no kernel nem no libSystem; o painel
Monitores de [kernel/apps/prefs.c](../../../kernel/apps/prefs.c) muda o arranjo (`display_set_layout`), não o modo.
O driver AMD também não registra monitores extras no compositor (`display_add`): o desktop mostra só a saída que a
UEFI ligou.

## Áudio pela saída de vídeo

[audio.c](../../../kernel/dev/amdgpu/audio.c) é o lado da GPU do áudio HDMI/DP (porte de `dce_audio.c` e
`dcn10_stream_encoder.c`, MIT):

- `amdgpu_audio_init` (no `dcn10_init_hw`): endpoints AZ, que são os "pinos" que o controlador HDA `1002:15de` enxerga.
- `amdgpu_audio_on(otg)` / `amdgpu_audio_off(otg)`, chamados por `amdgpu_modeset`: descritores SAD do EDID, alocação
  de alto-falantes, nome do monitor, latências, HBR; DTO do relógio de áudio no DCCG (HDMI: DTO0 no relógio de pixel;
  DP: DTO1 no DPREFCLK); HDMI com ACR N/CTS e canal 60958; DP com SDP de áudio.

O controlador HDA e a mistura ficam em [kernel/dev/hda_hdmi.c](../../../kernel/dev/hda_hdmi.c), descrito em
[audio.md](audio.md). Teste: `amdgpu_hw_host` confere LPCM 2 canais do EDID real no endpoint 1 e o DTO0 =
4811400/240000, igual ao lido no hardware pelo Linux ([docs/gpu-amd.md](../../gpu-amd.md), F4b-8).

## VM por processo e ABI revisão 3

[vm.c](../../../kernel/dev/amdgpu/vm.c) e [abi.c](../../../kernel/dev/amdgpu/abi.c), atrás de
[kernel/dev/gpu_abi.c](../../../kernel/dev/gpu_abi.c):

- Cada processo que cria um BO num contexto `MOS_GPU_CTX_AMD` ganha um VMID (1..15, `NPROC` = 15) com tabelas de 4
  níveis (48 bits de VA) na VRAM, nas duas hubs. VA dos BOs a partir de `0x1_0000_0000`, com 64 KiB de buraco entre
  eles. PTE para VRAM (físico do carve-out) ou RAM (`SYSTEM | SNOOPED`); só BOs com `MOS_GPU_BO_EXEC` recebem o bit de
  execução.
- `amdgpu_abi_submit`: o lote (até 16 IBs, 256 BOs, 4096 bytes) é **copiado** para um pool de 1 MiB por processo na
  VRAM, mapeado só leitura num VA reservado (`0x7FFF_0000_0000`), e validado na cópia. Assim o processo não troca o IB
  depois da validação. Os `INDIRECT_BUFFER` de IB2 são reescritos para a cópia. O kernel põe o preâmbulo e a fence
  (`RELEASE_MEM`/EOP); o IH sinaliza a fence por `gpu_fence_from_irq`.
- Falha de página da GPU no VMID marca o contexto como perdido: os envios seguintes dão `-MOS_EIO`.
- `amdgpu_abi_proc_exit` (pela `gpu_proc_exit`) espera a GPU terminar o que é do processo e devolve VM e pool.

### O validador de PM4

`amd_pm4_check` em [pm4check.c](../../../kernel/dev/amdgpu/pm4check.c) é lógica pura. A VM já impede acesso à memória
de outro processo; o validador cuida do resto:

- só pacotes tipo 3; passam desenho, dispatch, índices, `NUM_INSTANCES`, `ACQUIRE_MEM`, `PFP_SYNC_ME`, `NOP`,
  `CONTEXT_CONTROL`, `CLEAR_STATE`, `SET_BASE` de desenho/dispatch indireto;
- `SET_CONTEXT_REG`, `SET_SH_REG` e `SET_UCONFIG_REG` só nas faixas de usuário (UCONFIG a partir de `0x201`);
- `WRITE_DATA`/`COPY_DATA` só com destino em memória dentro dos BOs do lote; `WAIT_REG_MEM` só esperando memória;
  `RELEASE_MEM` sem interrupção; `EVENT_WRITE` com endereço conferido;
- `INDIRECT_BUFFER` só como IB2, sem VMID, para BO da lista; `SET_CONFIG_REG`, pacotes de fila, `DMA_DATA` e
  `SET_BASE` do CE são recusados.

O consumidor previsto é [userland/libsystem/amdws.c](../../../userland/libsystem/amdws.c) (gerador de PM4 GFX9) com o
montador [amdisa.c](../../../userland/libsystem/amdisa.c). Os dois têm teste de host no `tools/build.sh`
(`amdws_host`, `amdisa_host`), mas nenhum outro arquivo do userland chama o `amdws` ainda.

## Energia

[pm.c](../../../kernel/dev/amdgpu/pm.c) registra a GPU em `kernel/dev/pm.c` ([energia.md](energia.md)) dentro de
`amdgpu_engines_init`. Com VBIOS carregado, o registro declara `PM_RESTORES_DISPLAY` (o S3 pode ser escolhido); sem
VBIOS, flag 0 (fica no s2idle).

- s2idle (`state` 0): `dpms` para o OTG (o monitor dorme) e o liga de volta.
- S3 (`amdgpu_suspend`): espera as fences em voo de SDMA, GFX e compute (`-MOS_EBUSY` se não terminam), desliga o
  GFXOFF, para MEC, CP, RLC, SDMA e IH, salva a saída da UEFI (`amdgpu_display_save`).
- Volta (`amdgpu_resume`): `smu_init`, `gmc_init`, IH, SDMA, GFX (reaproveitando anéis, tabelas e BOs: a VRAM da APU
  sobrevive) e `amdgpu_display_restore` (DCN do zero e as telas de antes).

Também não rodou em hardware: o teste é o `amdgpu_hw_host` com o chip simulado apagado entre suspend e resume.

## Testes de host

Todos compilam o fonte do kernel com `-DMOS_HOST_TEST` contra um modelo de registradores (`amd_host_rreg`/`wreg`) e,
nos motores, simuladores que executam os pacotes (SDMA, CP, MEC, IH, motor de I2C, sink DP). Os comandos estão no
[tools/build.sh](../../../tools/build.sh) (linhas 76–110 e 158–162), que os roda antes do kernel e para o build se um
falhar. Placar obtido nesta revisão do manual (13 dez. 2026), compilando com o clang do Xcode no macOS, numa pasta
temporária:

| Teste | Fontes | Resultado |
|---|---|---|
| [tools/amdgpu_host.c](../../../tools/amdgpu_host.c) | `edid.c`, `ucode.c` | `amdgpu-host: 753/753 ok` |
| [tools/amdgpu_pm4_host.c](../../../tools/amdgpu_pm4_host.c) | `pm4check.c` | `amdgpu-pm4-host: 33/33 ok` |
| [tools/amdgpu_atom_host.c](../../../tools/amdgpu_atom_host.c) | `atom.c` | `amdgpu-atom-host: 27/27 ok` |
| [tools/amdgpu_vbios_host.c](../../../tools/amdgpu_vbios_host.c) | `vbios.c`, `atom.c` (VBIOS sintético; com `MOS_VFCT=` confere o real) | `amdgpu-vbios-host: 14/14 ok` |
| [tools/amdgpu_dml1_host.c](../../../tools/amdgpu_dml1_host.c) | `dml1.c` | `amdgpu-dml1-host: 34/34 ok` |
| [tools/amdgpu_dcnbw_host.c](../../../tools/amdgpu_dcnbw_host.c) | `dcnbw.c`, `dcnbw_auto.c`, `dml1.c` | `amdgpu-dcnbw-host: 67/67 ok` |
| [tools/amdgpu_dcn_host.c](../../../tools/amdgpu_dcn_host.c) | `dcn.c` + banda | `amdgpu-dcn-host: 21/21 ok` |
| [tools/amdgpu_hw_host.c](../../../tools/amdgpu_hw_host.c) | os 22 `.c` do driver | `amdgpu-hw-host: 429/429 ok` |

O que dá força a esses testes, segundo o [docs/gpu-amd.md](../../gpu-amd.md): o microcódigo real é conferido palavra
por palavra; o EDID é o do monitor do PC (`tools/testdata/amdgpu/edid-hdmi-thiago.bin`, 34 modos, preferido
5120×1440@60 como no Linux); o DML1 reproduz o `REQ_SIZE_CONFIG` e 25 campos DLG/TTU lidos do Picasso rodando o
desktop do Linux; há um retrato de 452 registradores do DCN nesse modo em
`tools/testdata/amdgpu/dcn-live-5120x1440.json`. Esses valores foram lidos pelo Linux, sem root, via debugfs: são
referência, não execução do mOS.

O que esses testes não respondem: se a sequência de registradores funciona no silício (tempos, ordem, erratas que
o modelo não tem), se o MSI chega pelo IOMMU, e se a troca de modo acende o monitor. Isso só o primeiro boot no PC diz
(roteiro em [docs/roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md) e
[docs/instalar-no-pc.md](../../instalar-no-pc.md)). Linhas a procurar no serial: `amdgpu: picasso ...`,
`amdgpu: tela no OTG...`, `amdgpu: SMU ...`, `amdgpu: GFX 9 no ar: N CUs`.

## Licenças

Registradores (`regs.h`, `dcn_regs.h`) gerados dos headers `asic_reg` do amdgpu (MIT, aviso mantido); sequências
portadas do `display/dc` e do `gfx_v9_0.c`/`gmc_v9_0.c` (MIT); `dcnbw_auto.c` é cópia do original MIT. Nada GPL no
kernel. Microcódigo: "Redistributable-amdgpu".
