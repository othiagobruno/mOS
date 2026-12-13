# Wi-Fi (`kernel/wifi`)

O Wi-Fi do mOS é uma pilha de estação **softMAC**: o kernel monta os quadros 802.11, faz o handshake WPA2 e
cifra com CCMP. O driver de cada chip só liga o rádio, troca de canal e move quadros. A interface sai para a
pilha IP como mais uma placa de rede (`netdev_t` "Wi-Fi (wlan0)"), igual a uma placa com fio.

Resumo do estado, antes dos detalhes:

| Peça | Estado | Evidência |
|---|---|---|
| Pilha de estação: varredura, autenticação aberta, associação, WPA2-PSK, CCMP | Implementada | Rádio simulado com autoteste no boot ([sim.c](../../../kernel/wifi/sim.c)). Não achei registro de uma execução com placar no QEMU |
| Criptografia WPA2 (SHA-1, PBKDF2, PRF, MIC, AES, Key Wrap, CCM) | Implementada e testada | `tools/wifitest.c`: 16 `ok`, `TUDO OK` (rodado nesta redação, macOS, 13 dez. 2026) |
| WPA3-SAE (grupo 19, caçar-e-bicar e H2E) | Só a criptografia. **Não é usada na conexão** | `tools/sae_host.c`: 16 `ok`, `sae: ok` (idem) |
| Driver RTL8821CE (rtw88) | Implementado | Só teste de host: `rtw88_host` 21 `ok` e `rtw88_chip_host` 36 `ok`, 0 falhas (idem; os dois rodam no `tools/build.sh`). Nunca subiu num chip de verdade |
| Driver Intel AX210/"So" | Parcial: para depois de carregar o firmware; não registra rádio | `tools/iwltest.c` só lê o `.ucode` (`TUDO OK`). O próprio fonte diz "Ainda NÃO validado em hardware" |
| Ralink/MediaTek USB (`rt2800`) | Não existe | Só a função fraca `wifi_rt2800_probe` em [wifi.c](../../../kernel/wifi/wifi.c), que devolve `false`; o `rt2800usb.c` citado no comentário não está no repositório |

O QEMU não emula placa Wi-Fi. Nenhum caminho daqui rodou num rádio físico sob o mOS.

## Camadas

```mermaid
flowchart TD
    UI["Ajustes / CoreWLAN<br/>(wifi_scan, wifi_connect, DEV_WIFI_INFO)"] --> API["kernel/wifi/ieee80211.c<br/>MLME de estação, EAPOL-Key, CCMP"]
    API -- "wifi_radio_t: set_channel, tx, rx, poll" --> RTW["rtw88/rtw8821c.c<br/>RTL8821CE (PCIe 10ec:c821)"]
    API --> SIM["sim.c<br/>rádio + AP simulados"]
    API -. "fw_connect (fullMAC)" .-> IWL["iwlwifi.c + iwl_gen3.c<br/>Intel (não registra rádio)"]
    API -- "netdev_t wlan0: send / recv / link_up" --> NET["kernel/net/net.c<br/>DHCP, ARP, IPv4/IPv6, TCP"]
    WPA["wpa.c<br/>SHA-1, PBKDF2, PRF, AES, CCM"] --> API
    SAE["sae.c (WPA3-SAE)"] -. "sem chamador na pilha" .-> API
```

## A API (`kernel/include/wifi.h`)

Para a interface e o resto do kernel ([wifi.h](../../../kernel/include/wifi.h)):

- `wifi_init()` ([wifi.c](../../../kernel/wifi/wifi.c)), chamado por [kernel/main.c](../../../kernel/main.c): percorre o PCI e identifica a placa
  por uma tabela de 46 pares vendor:device (Intel, Realtek, MediaTek, Qualcomm/Atheros, Broadcom). Essa tabela
  só dá nome à placa ("placa X encontrada, mas o driver dela ainda não existe no mOS"). Em seguida tenta, em
  ordem, `wifi_iwl_probe()`, `wifi_rtw_probe()`, `wifi_rt2800_probe()` e, sem nenhum deles, `wifi_sim_init()`.
  Os três probes são declarados `__attribute__((weak))` em `wifi.c`: o driver que existir substitui o fraco.
- `wifi_scan()`, `wifi_networks()`, `wifi_connect(ssid, senha)`, `wifi_disconnect()`, `wifi_status()`,
  `wifi_set_enabled()`: em [ieee80211.c](../../../kernel/wifi/ieee80211.c). Estados `WIFI_OFF`, `IDLE`, `SCANNING`,
  `AUTHENTICATING`, `ASSOCIATING`, `HANDSHAKE`, `CONNECTED`, `FAILED`. O motivo de falha vai em português em
  `wifi_status_t.error` ("Senha incorreta (o roteador recusou a chave).", "Redes só WPA3 ainda não são suportadas.").
- `wifi_poll()`: chamado por `nd_recv` do `wlan0`, ou seja, a cada volta do `net_poll`. Roda no máximo uma vez
  por milissegundo, lê até 64 quadros do rádio por volta e cuida dos tempos (600 ms por passo, 3 tentativas).
- `wifi_user_info()` ([wifi.c](../../../kernel/wifi/wifi.c)): o `DEV_WIFI_INFO` que o CoreWLAN do libSystem lê
  (SSID, BSSID, RSSI, canal, banda, largura, segurança, modo PHY, taxa de TX pelo `link_info` do driver).
- `wifi_radio_lost()`: o driver avisa que o enlace caiu por baixo (volta do S3). A pilha refaz autenticação e
  handshake na mesma rede com a PMK guardada.

Para um driver novo ("interface dos drivers de rádio" em `wifi.h`): preencha um `wifi_radio_t` e chame
`wifi_register_radio()`. Obrigatórios: `mac`, `set_channel`, `tx` (quadro 802.11 completo, sem FCS) e `rx`
(devolve 0 quando não há nada, sem FCS, com o RSSI em dBm). Opcionais: `poll`, `set_chan` (canal com largura),
`bss` (estado da associação para rate adaptation e filtros), `powersave`, `link_info` e `fw_connect` (firmware
com MLME próprio). `wifi_register_radio` aceita um rádio só; o segundo é ignorado. Ele registra o `wlan0` com
`net_register_device`, que só vira a interface ativa se não houver cabo.

**Importante para quem for mexer na pilha:** hoje `ieee80211.c` só chama `set_channel` (20 MHz), `tx`, `rx`,
`poll` e `fw_connect`. Os ganchos `set_chan`, `bss` e `powersave` existem no RTL8821CE, mas nenhum código da pilha
os chama (confirmado por busca no fonte). Por isso a associação com VHT/80 MHz, a máscara de taxa do firmware e o
LPS só rodam no teste de host do driver. O próprio [docs/rede-hardware.md](../../rede-hardware.md) registra isso
("A pilha ainda chama só `set_channel` (20 MHz) e não chama `bss`/`powersave`").

## O caminho de uma conexão

```mermaid
sequenceDiagram
    participant UI as Ajustes
    participant S as ieee80211.c
    participant R as rádio (driver)
    participant AP as roteador
    UI->>S: wifi_scan()
    loop 21 canais (1–13 e 36,40,44,48,149,153,157,161), 110 ms cada
        S->>R: set_channel(c)
        S->>AP: Probe Request (SSID curinga)
        AP-->>S: Beacon / Probe Response → note_bss(): SSID, canal, RSN
    end
    UI->>S: wifi_connect(ssid, senha)
    S->>S: wpa_psk(): PBKDF2-SHA1, 4096 voltas → PMK
    S->>AP: Authentication (aberta, seq 1)
    AP-->>S: Authentication (seq 2, status 0)
    S->>AP: Association Request (taxas legadas + RSN IE CCMP/PSK)
    AP-->>S: Association Response (AID)
    AP-->>S: EAPOL-Key 1/4 (ANonce)
    S->>S: wpa_ptk() → KCK, KEK, TK
    S->>AP: EAPOL-Key 2/4 (SNonce, MIC, RSN IE)
    AP-->>S: EAPOL-Key 3/4 (MIC, GTK cifrada)
    S->>S: confere MIC, wpa_key_unwrap() da GTK
    S->>AP: EAPOL-Key 4/4
    Note over S: WIFI_CONNECTED; dados com CCMP (TK unicast, GTK grupo)
    S->>S: netdev wlan0 → net.c: DHCP, ARP, IP
```

Detalhes que o código fixa e que um contribuidor precisa saber:

- **Varredura** (`wifi_scan`, `scan_next`): ativa, 21 canais, 110 ms por canal (≈ 2,3 s). Não há varredura
  passiva nem tratamento de DFS. Rede oculta (SSID vazio) é ignorada. No máximo 32 BSS guardados;
  `wifi_networks()` ordena por RSSI e mostra um item por SSID.
- **Classificação da segurança** (`parse_security`): AKM 2 ou 6 → `WIFI_SEC_WPA2_PSK`; AKM 8 sem PSK →
  `WIFI_SEC_WPA3_SAE`; RSN sem esses AKMs → `WIFI_SEC_ENTERPRISE`; bit de privacidade sem RSN → `WIFI_SEC_WEP`.
  Só `OPEN` e `WPA2_PSK` ficam com `supported = true`. Rede mista WPA2/WPA3 (AKM 2 e 8) entra como WPA2.
- **Limites do handshake** (`handle_eapol`): o EAPOL-Key precisa ser da versão de descritor 2 (HMAC-SHA1 + AES).
  Um AP que só oferece PSK-SHA256 (AKM 6, descritor 3) é classificado como suportado, mas o handshake cai em
  "A rede usa um tipo de chave não suportado.". O RSN IE que a estação manda anuncia só CCMP e AKM 2; a suíte de
  grupo do AP não é conferida. Há troca de chave de grupo (mensagem 1/2 de grupo) e proteção de repetição pelo
  contador do EAPOL e pelo PN do CCMP (unicast e grupo separados).
- **Quadros de dados**: TX sai como dado não-QoS, ToDS, com LLC/SNAP; RX aceita QoS e não-QoS FromDS da BSS
  atual. Depois das chaves, quadro em claro só passa se for EAPOL. Fila de RX de 32 quadros já convertidos
  para Ethernet.
- **Associação**: só taxas legadas (1–54 Mb/s). Não há IEs de HT/VHT, QoS/WMM, A-MPDU, PMF (802.11w), roaming
  nem bit de economia de energia na pilha.

## Criptografia

### WPA2 (`wpa.c`)

[wpa.c](../../../kernel/wifi/wpa.c) é autocontido: SHA-1, HMAC-SHA1, `wpa_psk` (PBKDF2-SHA1), `wpa_prf`,
`wpa_ptk`, `wpa_eapol_mic`, AES-128 (`wpa_aes_setkey/encrypt/decrypt`), `wpa_key_wrap`/`wpa_key_unwrap`
(RFC 3394) e AES-CCM (`wpa_ccm_encrypt/decrypt`). O enquadramento CCMP (AAD, nonce, cabeçalho de 8 bytes com o
PN) está em `ccmp_encrypt_frame`/`ccmp_decrypt_frame` de [ieee80211.c](../../../kernel/wifi/ieee80211.c).
Só CCMP-128: não há TKIP, WEP nem GCMP. O AES daqui também é usado pelo SMP do Bluetooth
([smp_crypto.c](../../../kernel/bt/smp_crypto.c)).

Teste: [tools/wifitest.c](../../../tools/wifitest.c), contra RFC 3174, RFC 2202, IEEE 802.11i H.4, RFC 3394 e
RFC 3610. Comando usado nesta redação:

```bash
gcc -O1 -DMOS_HOST_TEST -I tools -I kernel/include tools/wifitest.c kernel/wifi/wpa.c -o /tmp/wifitest && /tmp/wifitest
```

Não está no `tools/build.sh`.

### WPA3-SAE (`sae.c`)

[sae.c](../../../kernel/wifi/sae.c) implementa o SAE do 802.11-2020 §12.4 no grupo 19 (P-256): `sae_pwe_hnp`
(caçar-e-bicar com 40 voltas fixas), `sae_derive_pt` + `sae_pwe_h2e` (hash-to-element, SSWU), `sae_commit`,
`sae_process_commit`, `sae_confirm`, `sae_check_confirm`, e o `wpa_kdf_sha256`. Usa o P-256 de
[kernel/bt/p256.c](../../../kernel/bt/p256.c) e o HMAC/HKDF de [kernel/net/crypto.c](../../../kernel/net/crypto.c).

Nenhuma função `sae_*` é chamada fora do próprio arquivo e do teste. A pilha recusa redes só WPA3 em
`wifi_connect` com "Redes só WPA3 ainda não são suportadas.". O que falta para ligar: os quadros de
autenticação SAE (algoritmo 3) no lugar da autenticação aberta, o AKM 8 no RSN IE, PMF obrigatório (BIP-CMAC,
SA Query) e o descritor de chave do AKM 8.

Teste: [tools/sae_host.c](../../../tools/sae_host.c), com os vetores do anexo J.10 (roda no `tools/build.sh`).

## O rádio simulado (`sim.c`)

[sim.c](../../../kernel/wifi/sim.c) é um rádio e um "ar" falsos. Só liga quando não há placa real e existe o
arquivo `/Sistema/Biblioteca/wifi-simulado`, que o `build.ps1 -Tests` cria (o `tools/build.sh` não cria).
Simula três redes: "Cafe Aberto" (canal 1, aberta, só beacons), "mOS-Teste" (canal 6, WPA2-PSK, senha
`senha-do-teste`, com o lado autenticador do handshake, CCMP e um mini-roteador com ARP, DHCP `192.168.77.10/24`
e ping para `192.168.77.1`) e "Vizinho WPA3" (canal 11, só SAE). O lado do AP usa só as primitivas de `wpa.c`
e foi escrito à parte da estação.

Com ele ligado, `wifi_selftest_poll()` em [wifi.c](../../../kernel/wifi/wifi.c) roda no boot e imprime no serial
linhas `wifi-teste: ok ...` / `wifi-teste: FALHOU ...`: as 3 redes com a segurança certa, ordem por sinal, senha
errada recusada, conexão WPA2, DHCP pela rede cifrada e ping. Se houver cabo ativo, o DHCP/ping é pulado (o
comentário do `build.ps1` manda rodar com `run.ps1 -NoNet`). Não encontrei nos docs nem no histórico um log
com esse placar.

## RTL8821CE (`kernel/wifi/rtw88/`)

É o Wi-Fi do PC-alvo do projeto (Ryzen R2544, ver [docs/rede-hardware.md](../../rede-hardware.md) e
[docs/plataforma-amd.md](../../plataforma-amd.md)). Arquivos reais:

| Arquivo | O que faz |
|---|---|
| [rtw.h](../../../kernel/wifi/rtw88/rtw.h) | Tipos comuns. Todo acesso a registrador passa por `rtw_io_t`, para o mesmo código rodar com MMIO no kernel e contra um chip simulado no host |
| [rtw_core.c](../../../kernel/wifi/rtw88/rtw_core.c) | `rtw_parse_cond_table` (tabelas condicionais por RFE/interface/pacote/corte), `rtw_pwr_seq` (sequências de energia), `rtw_efuse_logical` (eFuse físico → lógico), `rtw8821c_efuse_parse`, `rtw_fw_parse` |
| [rtw_pwr.c](../../../kernel/wifi/rtw88/rtw_pwr.c) | Potência de TX por taxa e limites regulatórios (`rtw_pwr_init`, `rtw_pwr_index`) |
| [rtw8821c.c](../../../kernel/wifi/rtw88/rtw8821c.c) | O driver: PCI, anéis de DMA, download do firmware, MAC, PHY, canal, H2C/C2H, coex, LPS, S3 |
| [rtw8821c_table.c](../../../kernel/wifi/rtw88/rtw8821c_table.c) | Dados da Realtek (MAC/BB/AGC/RF/potência/limites), opção BSD-3-Clause do rtw88 |

Como sobe (`wifi_rtw_probe` → `rtw8821c_attach`):

1. `pci_find(0x10EC, 0xC821)`; lê `/Sistema/Firmware/rtw88/rtw8821c_fw.bin` do VFS e valida o cabeçalho
   (`rtw_fw_parse`). Sem firmware, o driver desiste com log.
2. BAR2 (MMIO, 64 KiB mapeados com `vmm_map_mmio`), memória e bus master ligados, timeout de conclusão do PCIe
   desligado (`pcie_disable_comp_timeout`, DEVCTL2 bit 4). MMIO lendo `0xFFFFFFFF` = placa não responde.
3. Anéis de TX (gestão, BE, alta, H2C, beacon) e um de RX de 64 buffers com `ring_alloc`, abaixo de 4 GiB
   (o chip só endereça 32 bits).
4. Energia → firmware só para ler o eFuse (MAC, RFE, cristal, país, antena do BT) → desliga → `chip_start()`:
   energia, `download_fw` (DDMA, checksum), `mac_init`, tabelas de BB/AGC/RF (`phy_set_param`), H2C de
   informação geral e de PHY, `coex_init`. Todas as interrupções do chip ficam mascaradas: **o driver é por
   polling** (`r_rx` lê o índice do anel; `r_poll` faz o ganho inicial a cada 2 s).
5. `wifi_register_radio()` e `pm_register(&rtw_pm)` com `PM_RESTORES_NET`. No S3, `rtw_suspend` para o firmware
   e desliga o MAC; `rtw_resume` refaz `chip_start`, volta ao canal e chama `wifi_radio_lost()`.

O driver ainda sabe (testado só no host): canal 2,4/5 GHz em 20/40/80 MHz (`set_chan`), potência por taxa com
o regulador FCC, RA do firmware a partir da máscara da associação (`r_bss`), páginas reservadas do LPS
(PS-Poll, Null, QoS Null) e LPS sem power gating (`r_powersave`), que se desliga na sessão se o firmware não
sair do LPS. Como dito acima, a pilha não chama `set_chan`, `bss` nem `powersave`.

Testes (os dois no [tools/build.sh](../../../tools/build.sh)):

- [tools/rtw88_host.c](../../../tools/rtw88_host.c): cabeçalho do firmware 24.11, tabelas (BB 1669 pares para
  RFE 0/PCIe), energia contra chip simulado, eFuse. Confere o despejo real de BB do chip com o Linux associado
  (`tools/rtw88-fixture/bb_8821ce_linux.txt`): "421 de 485 registradores escritos pela tabela iguais ao chip no
  Linux". Nesta redação: 21 `ok`, `rtw88: ok`.
- [tools/rtw88_chip_host.c](../../../tools/rtw88_chip_host.c): o driver inteiro (`rtw8821c.c`) contra um chip
  simulado: firmware chegando à DMEM/IMEM/EMEM, H2C, canal 42/80 MHz, potência, probe pela fila de gestão, RX
  com RSSI, associação, LPS (inclusive o caso travado) e S3. Nesta redação: 36 `ok`, 0 `FALHA`,
  `rtw88-chip: ok`.

## Intel (`iwlwifi.c`, `iwl_fw.c`, `iwl_gen3.c`)

O comentário de [iwlwifi.c](../../../kernel/wifi/iwlwifi.c) divide o driver em 5 etapas; existem as 3 primeiras:

1. [iwl_fw.c](../../../kernel/wifi/iwl_fw.c) `iwl_fw_parse`: lê o `.ucode` TLV (seções RT/INIT, IML, versão,
   capacidades, paginação).
2. `wifi_iwl_probe`: acha a placa, mapeia o BAR0, faz `NIC_READY` e liga o relógio do MAC, imprime HW_REV/RF_ID.
3. [iwl_gen3.c](../../../kernel/wifi/iwl_gen3.c) `iwl_gen3_load`: monta o "context info gen3" (seções na DRAM,
   anéis de comando e RX, IML), dá o boot e espera o `ALIVE` por 3 s. O arquivo diz "Ainda NÃO validado em
   hardware: cada passo grava diagnóstico no log do kernel".

As etapas 4 (NVM/MAC, varredura UMAC) e 5 (associação) não existem. `wifi_iwl_probe` **sempre devolve `false`**
e não registra rádio: a placa aparece como "placa detectada, sem driver" e o probe seguinte é tentado.

| ID PCI | Nome no código | Firmware pedido | Está em `firmware/intel/`? |
|---|---|---|---|
| `8086:51F1` | Intel Wi-Fi 6 AX203/AX211 | `iwlwifi-so-a0-hr-b0-89.ucode` | sim |
| `8086:51F0`, `8086:54F0`, `8086:7A70` | Intel Wi-Fi 6E AX211 | `iwlwifi-so-a0-gf-a0-89.ucode` | não |
| `8086:2725` | Intel Wi-Fi 6E AX210 | `iwlwifi-ty-a0-gf-a0-89.ucode` | não |

O firmware é procurado em `/Sistema/Firmware/intel/<nome>` e depois em `/Sistema/Firmware/<nome>`.
Teste: [tools/iwltest.c](../../../tools/iwltest.c) com o `.ucode` real. Nesta redação: "versão 89.2987248927,
212 TLVs, 52 seções RT (1442 KiB), 0 INIT, IML 13944 bytes, 2 CPU(s)", `TUDO OK`. Não está no `tools/build.sh`.

## Chips e IDs

| Chip | ID | Driver | Estado |
|---|---|---|---|
| Realtek RTL8821CE | PCIe `10ec:c821` | [rtw8821c.c](../../../kernel/wifi/rtw88/rtw8821c.c) | Completo para estação legada; só testado no host |
| Intel AX203/AX211 (hr) | PCIe `8086:51f1` | [iwlwifi.c](../../../kernel/wifi/iwlwifi.c) | Até o ALIVE do firmware, sem rádio; sem teste em hardware |
| Intel AX211 (gf) / AX210 | `8086:51f0`, `54f0`, `7a70`, `2725` | idem | Igual, e o firmware não está no repositório |
| Outros 40 IDs da tabela `known[]` (Intel 7265–BE200, Realtek 8723/8822/8852, MediaTek MT7921/7922, Qualcomm, Broadcom) | vários | nenhum | Só identificados pelo nome no log e na interface |
| Rádio simulado | — | [sim.c](../../../kernel/wifi/sim.c) | Usado no autoteste de boot da imagem de testes |

## Como testar

```bash
# no host (os dois primeiros também rodam no tools/build.sh)
gcc -O1 -DMOS_HOST_TEST -I tools -I kernel/include -I kernel/wifi/rtw88 tools/rtw88_host.c \
    kernel/wifi/rtw88/rtw_core.c kernel/wifi/rtw88/rtw_pwr.c kernel/wifi/rtw88/rtw8821c_table.c -o /tmp/rtw88_host
/tmp/rtw88_host firmware/rtw88/rtw8821c_fw.bin tools/rtw88-fixture/bb_8821ce_linux.txt
gcc -O1 -DMOS_HOST_TEST -I tools -I kernel/include -I kernel/wifi/rtw88 tools/rtw88_chip_host.c \
    kernel/wifi/rtw88/rtw8821c.c kernel/wifi/rtw88/rtw_core.c kernel/wifi/rtw88/rtw_pwr.c \
    kernel/wifi/rtw88/rtw8821c_table.c -o /tmp/rtw88_chip && /tmp/rtw88_chip firmware/rtw88/rtw8821c_fw.bin
gcc -O1 -DMOS_HOST_TEST -I tools -I kernel/include tools/sae_host.c kernel/wifi/sae.c kernel/bt/p256.c \
    kernel/net/crypto.c kernel/bt/smp_crypto.c kernel/wifi/wpa.c -o /tmp/sae_host && /tmp/sae_host
gcc -O1 -DMOS_HOST_TEST -I tools -I kernel/include tools/iwltest.c kernel/wifi/iwl_fw.c -o /tmp/iwltest && /tmp/iwltest
```

Na VM: imagem do `build.ps1 -Tests` (cria `wifi-simulado`), boot com `run.ps1 -NoNet`, procurar `wifi-teste:` no
serial. No hardware: no log, `rtw88: firmware 24.11`, `rtw88: pronto` e `wifi: rádio "Realtek RTL8821CE"`.

## O que falta

Pela ordem do que o código já pede: chamar `set_chan`/`bss`/`powersave` a partir da pilha e anunciar HT/VHT na
associação; QoS/WMM e A-MPDU; ligar o SAE (autenticação algoritmo 3, AKM 8, PMF); descritor 3 (PSK-SHA256);
rede oculta; roaming; etapas 4 e 5 do Intel e os firmwares `gf`; interrupção (MSI) no lugar do polling.

## Divergências encontradas

- [docs/rede-hardware.md](../../rede-hardware.md), "Arquitetura do Wi-Fi", descreve `ieee80211.c` com "WPA2/WPA3,
  CCMP, PMF, roaming, PS" e um `rtw88/` com `rtw_reg.h`, `rtw_pci.c`, `rtw_mac.c`, `rtw_phy.c`, `rtw_fw.c` e
  `rtw_coex.c`. No código não há WPA3 na conexão, PMF, roaming nem economia de energia na pilha, e o `rtw88/` tem só
  `rtw.h`, `rtw_core.c`, `rtw_pwr.c`, `rtw8821c.c` e `rtw8821c_table.c` (o resto está dentro do `rtw8821c.c`). A
  lista "O que falta" do mesmo doc está certa (itens 10–14 abertos).
- O mesmo doc dá para o `rtw88_chip_host` placares de 32/32, 37/37 e 39/39 em seções diferentes. Rodado nesta
  redação: 36 linhas `ok`, 0 `FALHA`.
- O cabeçalho de [sae.c](../../../kernel/wifi/sae.c) diz que os vetores do anexo J.10 estão em
  `tools/wifi_stack_host.c`. O arquivo não existe; o teste é `tools/sae_host.c`.
- [wifi.c](../../../kernel/wifi/wifi.c) declara `wifi_rt2800_probe` com o comentário `wifi/rt2800usb.c`. Esse
  arquivo não existe.
- O cabeçalho de [iwlwifi.c](../../../kernel/wifi/iwlwifi.c) fala em "etapas testadas no hardware real"; o de
  [iwl_gen3.c](../../../kernel/wifi/iwl_gen3.c) diz "Ainda NÃO validado em hardware", e não há log de hardware no
  repositório. Este manual segue o segundo.
