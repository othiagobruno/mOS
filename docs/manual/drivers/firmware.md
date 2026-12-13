# Firmware de dispositivos (`firmware/`)

Alguns chips só funcionam depois que o sistema lhes entrega um binário do fabricante: o microcódigo da GPU AMD,
o firmware do Wi-Fi e do Bluetooth, o patch do PHY da Ethernet Realtek. Esses binários ficam em
[firmware/](../../../firmware), vieram do **linux-firmware** e são redistribuídos com a licença do fabricante ao
lado. Nenhum deles é código do mOS e nenhum pode ser modificado (ver as licenças abaixo).

## Como chega ao driver

1. O build copia a pasta inteira para a ESP: [tools/build.sh](../../../tools/build.sh) faz
   `cp -a "$ROOT/firmware/." "$ESP/mOS/Sistema/Firmware/"`, e o [build.ps1](../../../build.ps1) faz o mesmo com
   `Copy-Item -Recurse`. A estrutura de subpastas se mantém: `firmware/rtw88/x.bin` vira
   `/Sistema/Firmware/rtw88/x.bin`.
2. Na imagem, isso é arquivo comum de `\mOS\`, que o carregador UEFI copia para a RAM no boot (ver o
   [CLAUDE.md](../../../CLAUDE.md)). Nada de firmware é embutido no kernel por `.incbin` (o kernel embute só as
   fontes Inter e o `cacert.pem`, em `kernel/arch/assets.S` e `certs.S`).
3. O driver faz `vfs_lookup("/Sistema/Firmware/...")` e usa `v->data`/`v->size` direto da memória. Por isso todo
   driver que precisa de firmware só sobe **depois do VFS** (o Bluetooth adia o setup até o `bt_init`; a GPU AMD
   liga os motores numa segunda fase, ver o comentário em [gpu.c](../../../kernel/dev/gpu.c)).
4. Arquivo ausente é sempre tratado: o driver imprime uma linha `... não encontrado em /Sistema/Firmware` e desiste
   (Wi-Fi, BT) ou segue sem aquele recurso (PHY do r8169, motores da AMD).

Todos os 40 arquivos estão no git (`git ls-files firmware` lista 40), sem LFS; o `.gitattributes` marca
`*.sfi`, `*.ddc` e `*.ucode` como binários. Somam uns 5 MiB (`du -sk`: 5164 KiB).

## Inventário

### `firmware/amdgpu/` — GPU AMD Raven / Picasso / Raven2 (1236 KiB)

Lidos por `amdgpu_fw_load()` em [kernel/dev/amdgpu/engine.c](../../../kernel/dev/amdgpu/engine.c), que abre
`/Sistema/Firmware/amdgpu/<nome>`. O prefixo vem de `amd_raven_fw_prefix()` em
[ucode.c](../../../kernel/dev/amdgpu/ucode.c) (`raven`, `picasso` ou `raven2`, pela variante detectada).

| Arquivo (para cada prefixo) | Bytes | Quem carrega |
|---|---:|---|
| `<p>_rlc.bin` | 39140 (raven2: 38324) | `load_fw(a, "rlc", ...)` em [gfx.c](../../../kernel/dev/amdgpu/gfx.c); nome escolhido por `amd_raven_rlc_name()` |
| `picasso_rlc_am4.bin` | 39140 | idem, Picasso com rev PCI `0xC8–0xCF` ou `0xD8–0xDF` |
| `raven_kicker_rlc.bin` | 39140 | idem, Raven com versão do SMU ≥ `0x41E2B` |
| `<p>_pfp.bin`, `<p>_ce.bin`, `<p>_me.bin` | 21632, 9344, 17536 | `load_fw` em `gfx.c`; também a tabela de saltos do CP em [gfxoff.c](../../../kernel/dev/amdgpu/gfxoff.c) |
| `<p>_mec.bin` | 268064 | `load_mec()` em [compute.c](../../../kernel/dev/amdgpu/compute.c) e `gfxoff.c` |
| `<p>_sdma.bin` | 17408 | [engine.c](../../../kernel/dev/amdgpu/engine.c) (SDMA 4.1) |
| `<p>_gpu_info.bin` | 316 | `load_fw(a, "gpu_info", ...)` em `gfx.c` (CUs por SH) |

Versões: [docs/gpu-amd.md](../../gpu-amd.md) registra o que o Linux carregou no PC do Thiago (Picasso: RLC `0x6f`,
PFP `0xc3`, ME `0xa7`, CE `0x50`, MEC `0x1d8`, SDMA `0xa9`). Os 23 blobs são conferidos no host por
[tools/amdgpu_host.c](../../../tools/amdgpu_host.c) (no `tools/build.sh`). Detalhes do driver em
[amdgpu.md](amdgpu.md).

### `firmware/intel/` — Wi-Fi e Bluetooth Intel (3712 KiB)

| Arquivo | Bytes | Quem carrega | Observação |
|---|---:|---|---|
| `iwlwifi-so-a0-hr-b0-89.ucode` | 1527004 | `wifi_iwl_probe()` em [iwlwifi.c](../../../kernel/wifi/iwlwifi.c) para `8086:51f1` | O driver vai só até o ALIVE e não registra rádio ([wifi.md](wifi.md)). `tools/iwltest.c` lê: versão 89, 52 seções RT, IML de 13944 bytes |
| `ibt-0040-0041.sfi` / `.ddc` | 721052 / 9 | `btintel_setup()` em [btintel.c](../../../kernel/bt/btintel.c) | Casa com o padrão `ibt-%04x-%04x` que o código gera, mas o código procura em `/Sistema/Firmware/` e o arquivo fica em `/Sistema/Firmware/intel/` (ver "Divergências") |
| `ibt-1040-0041.sfi` / `.ddc` | 721052 / 9 | idem | idem |
| `ibt-19-0-4.sfi` / `.ddc` | 801412 / 9 | ninguém | Nome do esquema antigo (sem TLV), que o `btintel.c` não gera |

Os firmwares Wi-Fi `iwlwifi-so-a0-gf-a0-89.ucode` e `iwlwifi-ty-a0-gf-a0-89.ucode`, que o `iwlwifi.c` pede para
os outros quatro IDs, **não** estão na pasta.

### `firmware/rtw88/` — Wi-Fi Realtek RTL8821CE (144 KiB)

| Arquivo | Bytes | Quem carrega |
|---|---:|---|
| `rtw8821c_fw.bin` | 139472 | `wifi_rtw_probe()` em [rtw8821c.c](../../../kernel/wifi/rtw88/rtw8821c.c), validado por `rtw_fw_parse()` em [rtw_core.c](../../../kernel/wifi/rtw88/rtw_core.c) |

Versão 24.11. O `tools/rtw88_host.c` imprime "firmware 24.11 (o mesmo que o Linux carregou neste PC)" e confere
DMEM/IMEM/EMEM; [docs/rede-hardware.md](../../rede-hardware.md) dá os tamanhos (DMEM 31984, IMEM 63248, EMEM 44176).

### `firmware/rtl_bt/` — Bluetooth Realtek RTL8821C (64 KiB)

| Arquivo | Bytes | Quem carrega |
|---|---:|---|
| `rtl8821c_fw.bin` | 54636 | `btrtl_setup()` em [btrtl.c](../../../kernel/bt/btrtl.c) (epatch v1, 2 patches dentro) |
| `rtl8821c_config.bin` | 10 | idem, colado no fim do patch |

[docs/rede-hardware.md](../../rede-hardware.md) (item 15) registra que os dois são idênticos, por SHA-256, aos que o
Linux carrega no PC do Thiago. `tools/btrtl_host.c` monta o patch esperado a partir deles.

### `firmware/rtl_nic/` — Ethernet Realtek RTL8168H (8 KiB)

| Arquivo | Bytes | Quem carrega |
|---|---:|---|
| `rtl8168h-2.fw` | 976 | `r8169_firmware("rtl_nic/rtl8168h-2.fw")` em [r8169.c](../../../kernel/dev/r8169.c), interpretado como lista de ações de 32 bits na afinação do PHY |

Sem o arquivo, o r8169 segue sem ele e diz isso no log. Detalhes em [rede.md](rede.md).

## Licenças

Todas vêm do linux-firmware. O que cada arquivo de licença diz, sem interpretar além do texto:

| Pasta | Arquivo de licença | Titular | Permite | Proíbe / exige |
|---|---|---|---|---|
| `amdgpu/` | [LICENSE.amdgpu](../../../firmware/amdgpu/LICENSE.amdgpu) | © 2024 Advanced Micro Devices | Instalar, reproduzir, copiar e distribuir cópias **em forma binária**, sem taxa | Sem engenharia reversa, descompilação ou desmontagem; reproduzir o aviso de copyright, a permissão e os avisos na documentação; sujeito às leis de exportação dos EUA; responsabilidade limitada a US$ 10 |
| `intel/` (Wi-Fi) | [LICENCE.iwlwifi_firmware](../../../firmware/intel/LICENCE.iwlwifi_firmware) | © 2006–2021 Intel | Redistribuir e usar em binário, **sem modificação** | Reproduzir aviso e isenção; não usar o nome da Intel para endossar; sem engenharia reversa. Licença de patente limitada ao uso do software sozinho ou com sistema operacional sob licença aprovada pela OSI |
| `intel/` (Bluetooth) | [LICENCE.ibt_firmware](../../../firmware/intel/LICENCE.ibt_firmware) | © 2014 Intel | Igual à de cima | Igual à de cima |
| `rtw88/` e `rtl_bt/` | [LICENCE.rtlwifi_firmware.txt](../../../firmware/rtw88/LICENCE.rtlwifi_firmware.txt) (as duas cópias são idênticas) | © 2010 Realtek | Redistribuir e usar em binário, sem modificação | Reproduzir aviso e isenção; não usar o nome da Realtek para endossar; sem engenharia reversa; mesma licença de patente limitada (SO com licença OSI) |
| `rtl_nic/` | [LICENSE.r8169](../../../firmware/rtl_nic/LICENSE.r8169) | © 2011–2013 Realtek | "distribution of this firmware data in hexadecimal or equivalent format" | Que o aviso de copyright acompanhe o arquivo |

Consequências práticas para quem contribui:

- Não edite, não "conserte" e não desmonte esses binários. Atualizar é trocar o arquivo inteiro por outro do
  linux-firmware, mantendo a licença ao lado.
- Firmware novo entra com o arquivo de licença dele na mesma pasta e com o nome que o driver procura. A regra do
  projeto para terceiros (conferir a licença antes, GPL recusado) está no [CLAUDE.md](../../../CLAUDE.md).
- O **código** que conversa com esses chips é do mOS. Onde ele usa tabelas do fabricante, a licença é a do código,
  não a do firmware: as tabelas do RTL8821C em [rtw8821c_table.c](../../../kernel/wifi/rtw88/rtw8821c_table.c) vêm
  do rtw88 da Realtek na opção BSD-3-Clause, com o aviso no topo do arquivo; do r8169 do Linux (GPL-2.0) não se
  copiou código, só endereços e ordem de passos ([docs/rede-hardware.md](../../rede-hardware.md)).

## Divergências encontradas

- **Bluetooth Intel**: os `ibt-*.sfi/.ddc` estão em `firmware/intel/` e chegam em `/Sistema/Firmware/intel/`, mas
  `load_file()` em [btintel.c](../../../kernel/bt/btintel.c) abre `/Sistema/Firmware/<nome>`. Pelo código, o
  firmware nunca é achado. O `ibt-19-0-4` não corresponde a nenhum nome que o código monta.
- [docs/roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md), passo 8: "O firmware de PHY
  `rtl8168h-2.fw` não é carregado." O código carrega: `r8169_firmware("rtl_nic/rtl8168h-2.fw")` em
  [r8169.c](../../../kernel/dev/r8169.c), desde o commit `d9f25efb` ("r8169: firmware do PHY...").
- Os comentários do `build.ps1` e do `build.sh` sobre a cópia falam em "Intel Wi-Fi/Bluetooth" e "Intel e
  Realtek"; a pasta também leva o microcódigo da AMD, que é o maior consumidor (23 arquivos).
