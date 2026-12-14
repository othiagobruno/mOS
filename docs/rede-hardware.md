# Rede no hardware do Thiago — plano e estado (frente do Felipe)

Alvo: o PC do Thiago, que é a mesma máquina deste time. Medido no Linux dele (só leitura, 15 nov.):

| Peça | ID | Situação no Linux | O que isso decide aqui |
|---|---|---|---|
| Wi-Fi RTL8821CE | PCIe `10ec:c821`, BAR2 MMIO | `rtw88_8821ce`, firmware **24.11**, RFE 0, antenas **não compartilhadas** (2 antenas, DPDT, WLG) | Rede de casa é **5 GHz canal 42 (36–48, VHT80)**: o driver precisa de 5 GHz, 80 MHz e VHT, não só 2,4 GHz/legado. O Linux registra `firmware failed to leave lps state` em laço: o LPS "deep" (PG) do 8821CE é instável; aqui o LPS usa só o modo sem PG |
| Bluetooth RTL8821C | USB `0bda:c821` | `btusb` + `rtl8821c_fw` | Sem enlace ativo na medição (coex: `BT status non-conn`) |
| Ethernet RTL8168H | PCIe `10ec:8168` rev 0x15 | `r8169`, sem cabo (`NO-CARRIER`) | Família 8168H (XID 0x541) |

Referência de comportamento: `drivers/net/wireless/realtek/rtw88` do Linux, que a Realtek publica sob
**GPL-2.0 OR BSD-3-Clause**. O mOS usa a opção BSD-3-Clause: as tabelas de BB/RF/AGC/potência e as
sequências de energia do 8821C entram com o aviso de copyright da Realtek no topo do arquivo. A lógica é
reescrita para o mOS (polling, sem mac80211). O firmware `rtw88/rtw8821c_fw.bin` vem do linux-firmware
(licença redistribuível da Realtek ao lado, em `firmware/rtw88/`). Nada do r8169 do Linux (GPL-2.0 só)
é copiado: só endereços e ordem de passos.

## Arquitetura do Wi-Fi

```
kernel/wifi/ieee80211.c   pilha de estação softMAC (scan, auth, assoc, WPA2/WPA3, CCMP, PMF, roaming, PS)
kernel/wifi/rtw88/        driver RTL8821CE que implementa wifi_radio_t
  rtw_reg.h               registradores e bits
  rtw_pci.c               anéis de buffer descriptor TX (BE/MGMT/H2C/BCN) e RX (MPDU), polling
  rtw_mac.c               sequência de energia, eFuse, download do firmware (DDMA), init do MAC, páginas/RQPN
  rtw_phy.c               interpretador das tabelas (condições RFE/pacote), RF por SIPI, troca de canal, TX power
  rtw_fw.c                H2C/C2H: RA (rate adaptation do firmware), media status, LPS, IQK, coex
  rtw_coex.c              coexistência com o BT do combo: PTA, chave de antena, tabela/TDMA
  rtw8821c.c              específico do chip e registro do rádio
  rtw8821c_table.c        tabelas da Realtek (BSD-3-Clause)
```

## O que falta (levantamento de 15 nov.)

### Wi-Fi RTL8821CE — não existia driver (só identificação da placa)
1. [x] Firmware no repositório (`firmware/rtw88/rtw8821c_fw.bin` + licença) e parser do cabeçalho.
2. [x] Energia: sequências carddis→cardemu→act e o caminho inverso; eFuse físico → mapa lógico (MAC, RFE, cristal, potência).
3. [x] Download do firmware (DDMA, `MCUFWDL`, checksum, `WINTINI_RDY`).
4. [x] Init do MAC: TRX, FIFO/páginas, RQPN, LLT, filtros RX, EDCA, `rtw8821c_mac_init`.
5. [x] PCIe: anéis com buffer descriptor (TX 16 B, RX 8 B), descritores TX 48 B / RX 24 B, H2C por anel.
6. [x] PHY: carga das tabelas MAC/BB/AGC/RF com condições; cristal; `set_channel` 2,4/5 GHz, 20/40/80 MHz; potência por taxa.
7. [x] Firmware: H2C (media status, RA, general info, phydm info, IQK), C2H (relatório de TX, RA), LPS sem PG.
8. [x] Coex com o BT: init do PTA, chave de antena por RFE, tabela e TDMA por estado do BT.
9. [x] Testes de host: tabelas contra o estado do chip no Linux, energia contra um chip simulado, TX/RX/H2C.

### Pilha 802.11 (`kernel/wifi/ieee80211.c`)
10. [x] HT/VHT na associação (IEs de capacidade), A-MPDU RX (ADDBA, reordenação), QoS data. Feito em 14 dez. (detalhe na seção "Pilha 802.11: WPA3, PMF, HT/VHT" abaixo). O rádio declara o que sabe em `wifi_radio_t.caps` (o RTL8821CE: HT40, VHT80, SGI, RX STBC, sem LDPC e sem TX STBC, como o rtw88 do Linux).
11. [x] WPA3-SAE (caçar e bicar e H2E sobre P-256, token anti-entupimento, redes de transição com volta ao WPA2) e PMF/802.11w (gestão unicast cifrada com CCMP, BIP-CMAC-128 na difusão, IGTK, SA Query). Ligado na pilha em 14 dez. Também PSK-SHA256 (AKM 6). Fora: SAE em placas de firmware (`fw_connect`, o iwlwifi) e SAE-PK.
12. [~] Roaming. Feito: perda de enlace (8 s sem ouvir o AP, deauth/disassoc com a conexão pronta, SA Query sem resposta) vira nova varredura e entrada no AP de sinal melhor da mesma rede, com a PMK/senha guardadas, até 3 tentativas. Falta: varredura em segundo plano por RSSI antes de cair, reassociação (quadro de reassoc em vez de assoc) e cache de PMKSA.
13. [~] Economia de energia. Feito: 5 s sem tráfego a pilha chama `radio->powersave(true)` (o LPS do firmware no rtw88, já existente) e acorda antes de transmitir; o DTIM do beacon vai para o driver em `wifi_bss_t`. Falta: medir o LPS no RTL8821CE (não rodou no hardware), modo PS sem firmware (bit PM + null data feito pela pilha).
14. [~] Varredura de 5 GHz (canais 36–165, passivo nos DFS) e regulatório. Feito: plano de canais do domínio "mundo" (00) em `kernel/wifi/ieee80211.c` (`wifi_scan_channels`): 1–13, 36–64, 100–144 e 149–165, 38 canais; nos DFS (52–64, 100–144) e no 12/13 não sai probe request, o rádio só escuta beacons por 130 ms (~4,5 s a varredura inteira). Só compilado com as flags do kernel: não rodou no RTL8821CE nem no QEMU. Falta: domínio regulatório pelo país (IE Country do AP / eFuse), 40/80 MHz na associação (item 10), detecção de radar não se aplica (o mOS é só estação).

### Bluetooth (`kernel/bt/`, `kernel/dev/bluetooth.c`)
15. [x] Firmware rtl8821c: os arquivos do repositório são idênticos aos que o Linux carrega neste PC (SHA-256); `tools/btrtl_host.c` 29/29.
16. [x] RPA: o pareamento LE pede a identidade (IRK + endereço); o vínculo passa para a identidade, a IRK fica em `<identidade>.irk`, os anúncios e conexões com RPA são resolvidos e a IRK vai para a lista de resolução do controlador (a reconexão pela lista de aceitação pega o RPA novo). `tools/ble_host.c` 32/32 (hoje 55/55, com os links do item 18a).
17. [x] AVRCP 1.6 (alvo) e servidor SDP (`kernel/bt/avrcp.c`): registros da fonte A2DP e do AVRCP; play/pausa/parar/próxima/anterior/volume/mudo do fone viram teclas de mídia; UNIT/SUBUNIT INFO, GetCapabilities, GetPlayStatus, RegisterNotification. O mOS abre o AVCTP ao abrir o canal de mídia do A2DP. Volume absoluto (papel de controle): GetCapabilities → RegisterNotification(VOLUME_CHANGED) → o volume do fone vira o do sistema, e SetAbsoluteVolume quando o do sistema muda, sem eco. `tools/avrcp_host.c` 26/26.
18. [ ] Coex com o Wi-Fi do lado BT (o firmware BT recebe o estado do Wi-Fi pelo PTA/mailbox).
18a. [x] CoreBluetooth com vários periféricos ao mesmo tempo (14 dez.). Antes o kernel tinha um canal ATT cru só e o `connectPeripheral:` de um segundo periférico falhava. Agora cada conexão do app tem o seu link (`rawl[]` em `kernel/bt/ble.c`, até 4, divididos com o teclado/mouse BLE do sistema): `DEV_BT_CONNECT` devolve o id, e `DISCONNECT`/`ATT_SEND`/`ATT_RECV`/`LINK` recebem o id (ABI em `kernel/include/compat_gui.h`). Cada link tem dono (o pid): outro processo não lê nem escreve nele, e o link de um processo que saiu é derrubado e liberado em até 1 s. A conexão de entrada do papel periférico fica sem dono até o `CBPeripheralManager` pedir `DEV_BT_LINK` com `BT_LINK_ACCEPT`, e o periférico e o central passam a rodar juntos. No `corebluetooth.c` cada periférico tem a sua fila de operações GATT (`g_links[]`). O limite cheio dá `CBErrorConnectionLimitReached` (11), como no macOS (antes era o código 9, que no SDK é `AlreadyAdvertising`). `openL2CAPChannel:`, `publishL2CAPChannelWithEncryption:` e `unpublishL2CAPChannel:` existem e avisam o delegate com `CBErrorOperationNotSupported` (13): o kernel não abre canais LE com crédito (stub).
    - Verificação: `tools/ble_host.c` **55/55** no host (macOS arm64, clang), contra o controlador simulado: dois links ao mesmo tempo, cada PDU no link certo, outro processo recusado, queda de um sem afetar o outro, `DISCONNECT` que libera ao fim do enlace, processo que sai, mesmo aparelho recusado na segunda vez, e conexão de entrada entregue uma vez só pelo `ACCEPT`. O `ble_host` e o `btrtl_host` (29/29) entraram no `tools/build.sh`. O `ble.c` compila com as flags do kernel (`x86_64-uefi-msvc`). O `corebluetooth.c` compila com as flags x86_64 e arm64 do libSystem, sem aviso com `-Wall`.
    - Não executado: o `corebluetooth.c` não tem teste de host e não rodou num app; o QEMU não tem adaptador Bluetooth, então nada disso rodou na VM. No hardware (RTL8821C) também não. O build completo não foi rodado nesta frente.

### Ethernet RTL8168H (`kernel/dev/r8169.c`)
19. [x] Firmware de PHY `rtl_nic/rtl8168h-2.fw` (no repositório com a licença; interpretador próprio das 211 ações; recusa soma errada e saltos fora da lista).
20. [x] Afinação do PHY do 8168H, tabela EPHY e `rtl_hw_start_8168h_1` inteiro; link acompanhado (velocidade/duplex e queda no log). Fora: latência de entrada no ASPM (config PCI 0x70F; ASPM desligado). Teste `tools/r8169_host.c`: 61/61.

## Pilha 802.11: WPA3, PMF, HT/VHT (14 dez.)

O que entrou em `kernel/wifi/ieee80211.c`:

- **Varredura**: lê RSN (AKM 2/6/8, cifras, MFPC/MFPR, BIP), RSNXE (H2E), HT/VHT capacidade e operação, WMM, DTIM. Rede só com AKM 802.1X aparece como empresarial e não suportada; transição WPA2/WPA3 aparece como WPA2 Pessoal (como o macOS). Probe request em 5 GHz só com taxas OFDM (o hostapd ignora probe só com 11b em 5 GHz).
- **Conexão**: prefere SAE quando o AP oferece; se o AP recusa o SAE numa rede de transição, cai no WPA2-PSK. Descritor de chave v2 (HMAC-SHA1), v3 (AES-CMAC, AKM 6) e v0 (AES-CMAC, AKM 8), PTK por PRF-SHA1 ou KDF-SHA256. Senha errada no SAE vira "Senha incorreta".
- **Associação**: HT (40 MHz, SGI 20/40, RX STBC, A-MPDU 64 KiB), VHT (80 MHz, SGI80, MPDU 3895, A-MPDU 1 MiB) e WMM, conforme `radio->caps`. O driver recebe canal primário, centro e largura (`set_chan`) e a BSS (`bss()`: taxas legadas, MCS HT, mapa VHT, SGI, DTIM).
- **Dados**: QoS data (TID 0) com WMM, A-MSDU desmontado, PN por TID contra repetição, duplicados por número de sequência, Block Ack (ADDBA/DELBA/BAR) com reordenação na janela pedida (até 64) e desistência do buraco em 100 ms.
- **PMF**: gestão unicast cifrada (CCMP com o bit de gestão no nonce), BIP-CMAC-128 nos deauth/disassoc de difusão, IGTK pelo KDE 9, deauth em claro com PMF → SA Query (repete a cada 201 ms, desiste em 1 s), resposta às SA Query do AP.
- **Volta à rede e economia de energia**: itens 12 e 13 acima.

Teste de host `tools/ieee80211_host.c` (no `tools/build.sh`): APs simulados escritos à parte da estação, só com as primitivas de `wpa.c`, `sae.c` e `smp_crypto.c`. **123/123** no macOS arm64 (clang do Xcode), limpo com ASan e UBSan. Vetores conferidos no mesmo teste: CCMP do 802.11 (M.6.4) e AES-CMAC da RFC 4493. Comando:
```
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools/ieee80211-stub -I tools -I kernel/include tools/ieee80211_host.c \
    kernel/wifi/ieee80211.c kernel/wifi/sae.c kernel/wifi/wpa.c kernel/bt/p256.c kernel/net/crypto.c \
    kernel/bt/smp_crypto.c -o /tmp/ieee80211_host && /tmp/ieee80211_host
```

O que **não** foi executado: nada disso rodou no RTL8821CE nem contra um roteador de verdade, nem no QEMU (não há Wi-Fi emulado). Os APs do teste são modelos escritos aqui, não o hostapd. O A-MPDU de TX, o 40 MHz em 2,4 GHz no driver e o LPS medido ficam para o teste no hardware. Os arquivos do kernel (`ieee80211.c`, `wifi.c`, `rtw88/rtw8821c.c`) compilam sem aviso com as flags do kernel; o build completo não foi rodado nesta sessão.

## Pronto, com teste

| Peça | Arquivo | Teste de host | Resultado |
|---|---|---|---|
| Firmware 24.11 no repositório + validação do cabeçalho (DMEM/IMEM/EMEM) | `firmware/rtw88/`, `kernel/wifi/rtw88/rtw_core.c` | `tools/rtw88_host.c` | DMEM 0x200000+31984, IMEM 0x30000+63248, EMEM 44176; truncado é recusado |
| Tabelas MAC/BB/AGC/RF/potência/limites (5970 valores, conversão mecânica) | `kernel/wifi/rtw88/rtw8821c_table.c` | idem | MAC 138, BB 1669, AGC 386, RF 586 pares para RFE 0/PCIe |
| Interpretador das tabelas condicionais | `rtw_core.c` | idem, mais o despejo real em `tools/rtw88-fixture/` | **421 de 485** registradores de BB escritos pela tabela iguais aos do chip deste PC com o Linux associado (os outros são canal, DIG e IQK, que mudam depois) |
| Sequências de energia ligar/desligar (PCIe) | `rtw_core.c` | chip simulado | ligar completa; poll preso vira erro |
| eFuse físico → lógico e campos do 8821CE | `rtw_core.c` | mapa sintético | cabeçalhos de 1 e 2 bytes, palavras ausentes, MAC e RFE |

Comando (também roda no `tools/build.sh`):
```
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools -I kernel/include -I kernel/wifi/rtw88 tools/rtw88_host.c \
    kernel/wifi/rtw88/rtw_core.c kernel/wifi/rtw88/rtw8821c_table.c -o /tmp/rtw88_host && \
    /tmp/rtw88_host firmware/rtw88/rtw8821c_fw.bin tools/rtw88-fixture/bb_8821ce_linux.txt
```

### Driver (`kernel/wifi/rtw88/rtw8821c.c`, `rtw_pwr.c`)

`wifi_rtw_probe` acha o 10ec:c821, mapeia o BAR2, desliga o timeout de conclusão do PCIe e sobe o chip:
energia → firmware (só para ler o eFuse) → eFuse → desliga → energia → firmware → filas/LLT/fila de H2C →
MAC → tabelas de BB/AGC/RF → H2C de informação geral e de PHY → coex. Registra o rádio `Realtek RTL8821CE`
na pilha, que passa a usá-lo no lugar do simulado.

- Canal: 2,4 e 5 GHz em 20/40/80 MHz (`set_chan(primário, central, largura)`), com a chave de RF, os filtros
  de CCK do canal 14, o subcanal primário e a potência por taxa recalculada (regulador FCC, o do Brasil).
- TX: filas de gestão, BE, alta (broadcast) e H2C; quadros de gestão a 1/6 Mb/s fixos; dados unicast com a taxa
  escolhida pelo firmware (RA) a partir da máscara da associação (VHT MCS0-9, HT MCS0-7, legado).
- RX: anel de 64 buffers de 11,4 KiB, etiqueta de RX conferida, FCS tirado, RSSI da PHY (OFDM e CCK), C2H do
  firmware (relatório de RA) separado.
- Associação: BSSID/AID/tipo de rede, H2C de mídia e de RA, filtro de dados da própria BSS, canal para o AFH
  do BT, IQK pelo firmware.
- Coex (RFE 0 deste PC, antenas separadas): 5 GHz e 2,4 GHz em "free run"; antena compartilhada (outras
  placas) com a tabela do PTA.
- LPS do firmware sem PG (`powersave`). Se o firmware não sair do LPS (o mesmo `failed to leave lps state` do
  Linux deste PC), o driver limpa o TCR e desliga o LPS na sessão.
- Vigia a cada 2 s: ganho inicial (IGI) pelo RSSI e RSSI para o firmware.

Teste do driver inteiro contra um chip simulado (`tools/rtw88_chip_host.c`, também no `tools/build.sh`):
**32/32** — o firmware chega byte a byte à DMEM/IMEM/EMEM pela fila de beacon + DDMA; MAC e RFE do eFuse;
CR/RCR; H2C pelo anel; canal 42/80 MHz no RF, BB e MAC; potência gravada igual à do Linux neste PC
(OFDM 42/41/39/37, MCS 31, VHT 28); probe request pela fila de gestão com checksum certo; beacon de RX com
RSSI; C2H consumido; associação com RA ARFR1 AC 1SS/80 MHz/SGI; LPS entra, sai e o caso travado.

Só o hardware prova: que o firmware sobe (`rtw88: pronto` no log), a varredura em 5 GHz e a associação.
A pilha ainda chama só `set_channel` (20 MHz) e não chama `bss`/`powersave`: isso entra com o item 10.

DMA de 32 bits: o RTL8821CE só endereça abaixo de 4 GiB e o PC tem 16 GB (2 GB reservados para a GPU,
14 GB visíveis ao sistema). O driver usa `dma_alloc32` (Gustavo, PR #249), alocado na subida do driver.

## Repouso S3 (com a Larissa, `kernel/dev/pm.c`)

O r8169 e o RTL8821CE se registram com `pm_register` e `PM_RESTORES_NET`. No S3 o r8169 para TX/RX e,
na volta, refaz reset, firmware/afinação do PHY, `hw_start_8168h_1` e os anéis (mesma memória); o
RTL8821CE desliga o MAC pela sequência de energia e, na volta, sobe de novo (firmware, MAC, PHY, coex),
volta ao canal e à largura de antes e chama `wifi_radio_lost()`, que refaz autenticação e handshake na
mesma rede com a PMK guardada. O Bluetooth USB é reenumerado pelo xHCI. Testes: `r8169_host` 68/68 e
`rtw88_chip_host` 37/37 com o caso de repouso.

## Páginas reservadas do LPS

Na associação o driver grava na FIFO do chip (páginas do driver, a partir da 460) um PS-Poll com o AID,
um QoS Null e um Null, cada um com descritor de TX, e manda o H2C 0x00 com as posições (1, 3, 2): é com
eles que o firmware avisa o AP ao entrar e sair do LPS. Falha na gravação desliga o LPS na sessão.
Teste: `rtw88_chip_host` 39/39.

## CoreWLAN para os apps (`userland/libsystem/corewlan.c`)

`CWWiFiClient`, `CWInterface` e `CWChannel` com o estado real do Wi-Fi pelo `GUI_DEVICE`/`DEV_WIFI_INFO`
(`kernel/wifi/wifi.c`): SSID, BSSID, RSSI, canal/banda/largura, segurança, modo PHY, MAC e a taxa de TX
que o firmware reporta (relatório de RA: taxa, SGI e largura; tabela 1 fluxo CCK/OFDM/HT/VHT conferida no
host). Ruído e potência de TX vêm 0: o RTL8821CE não os informa ao driver. Fecha a lacuna do Stats no
`docs/lacunas/felipe.md` (`_OBJC_CLASS_$_CWInterface`, `_OBJC_CLASS_$_CWChannel`).

Em 2026-12-13 (`corewlan.c`, mais `DEV_WIFI_NET`/`DEV_WIFI_CTL` em `kernel/include/compat_gui.h`, despachados por
`kernel/bt/ble.c` para `wifi_user_net`/`wifi_user_ctl` de `kernel/wifi/wifi.c`):

- Varredura: `scanForNetworksWithName:error:` / `scanForNetworksWithSSID:error:` (e as variantes `includeHidden:`)
  pedem a varredura ao kernel e esperam o contador de varreduras (`WIFI_CTL_SCANSEQ`) mudar, até 10 s; depois lêem o
  cache (`DEV_WIFI_NET`, um `gui_wifi_net_t` por rede). `cachedScanResults`, `supportedWLANChannels` (o plano do item 14).
- `CWNetwork` com SSID/BSSID/RSSI/canal/segurança (`supportsSecurity:`, `isEqualToNetwork:`, `hash`, cópia);
  `CWNetworkProfile`/`CWMutableNetworkProfile`; `CWConfiguration`/`CWMutableConfiguration` (só a rede atual, sem
  lista de redes preferidas: o mOS não guarda uma); `CWMergeNetworks`.
- `setPower:error:` (`WIFI_CTL_POWER`), `associateToNetwork:password:error:` (`WIFI_CTL_JOIN`, espera até 20 s pelo
  estado conectado ou de falha; a senha passa por `uvm_copy_in` e é zerada no kernel depois do uso), `disassociate`.
  Enterprise, IBSS, WEP, PMK, `setWLANChannel:` e `commitConfiguration:` devolvem `kCWNotSupportedErr`.
- `CWWiFiClient`: `delegate`, `start/stopMonitoringEventWithType:error:` e `stopMonitoringAllEventsAndReturnError:`.
  Um `NSTimer` de 1 s compara o estado (energia, SSID, BSSID, enlace, modo, RSSI/taxa, varredura) e chama os métodos do
  delegate e posta as `CW*DidChangeNotification` (objeto = nome da interface; a de qualidade de enlace leva
  `CWLinkQualityNotificationRSSIKey`/`TransmitRateKey`). Precisa do run loop do app: sem ele não há eventos.
- Senhas no Keychain (`security.c`): `CWKeychainFind/Set/DeleteWiFiPassword` no serviço `AirPort` com a conta = SSID,
  `CWKeychainFind/Set/DeleteWiFiEAPUsernameAndPassword` no serviço `com.apple.network.eap.user.item.wlan.ssid.<ssid>`,
  e as variantes de 10.7. Identidade EAP: `errSecItemNotFound`/`errSecUnimplemented`; `CWKeychainCopyEAPIdentityList`
  devolve lista vazia. As senhas que o Ajustes do mOS usa para conectar não ficam nesse Keychain.
- Verificação: `corewlan.c` compila com as flags x86_64 e arm64 do libSystem; o kernel (`wifi.c`, `ieee80211.c`,
  `ble.c`, `guisys.c`) com as flags do kernel; `tools/ble_host.c` 32/32. Nada disso rodou num app nem na VM.

