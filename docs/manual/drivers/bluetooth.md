# Bluetooth (`kernel/dev/bluetooth.c` e `kernel/bt`)

O Bluetooth do mOS é um host HCI próprio sobre USB: transporte em [kernel/dev/bluetooth.c](../../../kernel/dev/bluetooth.c),
carga de firmware por fabricante, uma pilha LE de **central** (GATT e HID sobre GATT para mouse e teclado), uma
pilha clássica (A2DP fonte para fones, HID clássico, SDP e AVRCP) e um canal ATT cru para o CoreBluetooth dos apps.

| Peça | Estado | Evidência |
|---|---|---|
| Transporte HCI USB (classe `E0/01/01`) | Implementado | Nenhum teste. O QEMU não emula adaptador; nunca rodou num adaptador |
| Firmware Realtek RTL8821C (`btrtl.c`) | Implementado | `tools/btrtl_host.c`: 29 `ok`, 0 falhas (rodado nesta redação, macOS, 13 dez. 2026) |
| Firmware Intel (`btintel.c`) | Implementado, mas **não acha o arquivo na imagem** (ver "Divergências") | Só o despacho Intel/Realtek é conferido no `btrtl_host`; o envio do `.sfi` não tem teste |
| LE central: SMP (legado e Secure Connections), RPA, GATT, HOGP, até 4 enlaces | Implementado | `tools/ble_host.c`: 32 `ok`, 0 falhas (idem) |
| Funções de cripto do SMP e interpretador HID | Implementado | `tools/bttest.c`: 17 `ok`, `TUDO OK` (idem) |
| Clássico: SSP Just Works, L2CAP, A2DP fonte com SBC, HID clássico | Implementado | **Nenhum teste** de `classic.c` |
| SDP e AVRCP 1.6 (alvo e volume absoluto) | Implementado | `tools/avrcp_host.c`: 26 `ok`, `avrcp: ok` (idem; também no `tools/build.sh`) |
| Codificador SBC | Implementado | `tools/sbctest.c` gera arquivos para o ffmpeg decodificar; sem placar registrado |
| Coexistência do lado do BT com o Wi-Fi do combo | Não existe | Item 18 em aberto em [docs/rede-hardware.md](../../rede-hardware.md) |

O README da raiz registra: "Bluetooth LE/clássico não rodou num adaptador: o QEMU não emula um."

## Camadas

```mermaid
flowchart TD
    XHCI["kernel/dev/xhci.c + usb.c<br/>(usb_driver_t)"] --> HCI["kernel/dev/bluetooth.c<br/>comandos por controle, eventos por interrupt IN, ACL por bulk"]
    HCI -- "bt_vendor_setup (antes do HCI_Reset)" --> VEN["kernel/bt/vendor.c"]
    VEN --> RTL["btrtl.c<br/>patch 0xFC20"]
    VEN --> INTEL["btintel.c<br/>secure send 0xFC09"]
    HCI -- "bt_on_event / bt_on_acl" --> BLE["kernel/bt/ble.c<br/>fila, LE central, SMP, GATT, HOGP"]
    BLE --> CL["kernel/bt/classic.c<br/>BR/EDR: L2CAP, A2DP, HIDP"]
    CL --> AV["avrcp.c<br/>SDP + AVRCP"]
    CL --> SBC["sbc.c"]
    BLE --> HID["hid_parse.c"] --> IN["input (teclado/mouse)"]
    BLE --> CRY["smp_crypto.c + p256.c<br/>(AES de wifi/wpa.c)"]
    BLE -- "bt_user_syscall: DEV_BT_*" --> APP["CoreBluetooth dos apps"]
```

## Transporte (`kernel/dev/bluetooth.c`)

- É um `usb_driver_t` (`usb_bt_driver`: `bt_probe`, `bt_start`, `bt_detach`, `bt_drv_poll`). `bt_probe` aceita
  **qualquer** interface de classe `E0`/subclasse `01`/protocolo `01` que tenha endpoint interrupt IN, de qualquer
  fabricante. Um segundo adaptador é ignorado.
- Comandos HCI saem por requisição de controle de classe (`bmRequestType 0x20`); eventos chegam pelo interrupt IN e
  são remontados pelo tamanho do cabeçalho; ACL vai por bulk IN/OUT. Todo comando tem timeout
  (`hci_cmd`), para o boot não travar com um adaptador mudo.
- Se o adaptador enumerar antes do VFS, a configuração espera o `bt_init()` (chamado de [kernel/main.c](../../../kernel/main.c)),
  porque o firmware vem de `/Sistema/Firmware`.
- `bt_bringup()`: `bt_vendor_setup(vid, pid)` → `HCI_Reset` → Read Local Version, BD_ADDR, nome local, features
  (LE?) → Set Event Mask → Write Inquiry Mode (EIR) → nome "mOS" → Write Scan Enable → `bt_stack_init()`.
- `bt_scan()` faz Inquiry clássico (e varredura LE se o controlador tiver LE); nomes clássicos vêm por Remote Name
  Request, um por vez. `bt_poll()` roda pelo `poll` do driver USB e chama `bt_stack_poll()`.

API para a pilha de cima em [kernel/include/bluetooth.h](../../../kernel/include/bluetooth.h): `bt_hci_cmd`,
`bt_hci_cmd_resp`, `bt_hci_cmd_async`, `bt_wait_event` (só dentro do setup do fabricante), `bt_acl_send`,
`bt_on_event`, `bt_on_acl`.

## Firmware por fabricante (`vendor.c`, `btrtl.c`, `btintel.c`)

[vendor.c](../../../kernel/bt/vendor.c) `bt_vendor_setup`: VID `8087` vai para `btintel_setup`; todo o resto para
`btrtl_setup`, que só age se o VID for de módulo Realtek e o fabricante HCI for 93.

**Realtek** ([btrtl.c](../../../kernel/bt/btrtl.c)): Read Local Version identifica o chip ainda na ROM
(`lmp_subver 0x8821`, `hci_rev 0x000c` = RTL8821C; outro `lmp_subver` = patch já carregado). Lê a versão da ROM
(`0xFC6D`), abre `rtl_bt/rtl8821c_fw.bin` (epatch v1, assinatura "Realtech"), confere a extensão `51 04 fd 77` e
o ID do projeto (10), escolhe o patch com `chip_id == ROM + 1`, cola o `rtl8821c_config.bin` e envia por `0xFC20`
em blocos de 252 bytes. Só o RTL8821C tem entrada na tabela `ics[]`; outro chip Realtek segue sem patch.

**Intel** ([btintel.c](../../../kernel/bt/btintel.c)): Intel Read Version (`0xFC05`, TLV) → se for bootloader, monta
o nome `ibt-<cnvi>-<cnvr>.sfi`, envia cabeçalho CSS, chave pública, assinatura e corpo pelo secure send (`0xFC09`;
RSA ou ECDSA), espera `0xFF/0x06`, Intel Reset (`0xFC01`) com o endereço de boot, espera `0xFF/0x02`, aplica o
`.ddc` (`0xFC8B`). Só a geração com versão em TLV; o esquema antigo (`ibt-19-0-4`) não é gerado.

| VID USB | Fabricante | Caminho |
|---|---|---|
| `0bda`, `13d3`, `0489`, `04ca`, `04c5`, `0cb8`, `0cb5`, `2ff8`, `2357`, `2550`, `7392`, `2b89`, `35f5` | Realtek e OEMs com módulo Realtek | `btrtl_setup` (patch só para o RTL8821C) |
| `8087` | Intel | `btintel_setup` |
| outros com classe `E0/01/01` | qualquer | Sem setup; segue para o `HCI_Reset` |

Adaptador-alvo do projeto: `0bda:c821`, o Bluetooth do combo RTL8821CE do PC do Thiago
([docs/bluetooth-realtek.md](../../bluetooth-realtek.md)).

## LE central (`kernel/bt/ble.c`)

Fluxo descrito no topo do arquivo: varre → conecta → (vínculo salvo? cifra com a LTK : pareia) → MTU → serviço HID
`0x1812` → Report Map → liga as notificações → cada notificação vira evento de mouse/teclado
(`hid_parse.c`, `input_hid_keyboard`). Limites do código: `MAXC 4` enlaces simultâneos, `MAX_DEVS 24` aparelhos na
lista.

- **Pareamento (SMP)**: IO "só tela" (`SMP_IOCAP 0x00`), sem exigir MITM. Mouse sem E/S → Just Works; teclado que
  exige MITM → passkey de 6 dígitos mostrada por `notify` e digitada no teclado. LE Secure Connections (P-256 ECDH,
  `f4`/`f5`/`f6`, 20 rodadas de passkey) e legado (`c1`/`s1`). Nonces, chave privada e passkey vêm do
  `crypto_random` (DRBG ChaCha20 de [kernel/net/crypto.c](../../../kernel/net/crypto.c)).
- **RPA**: o pareamento pede a identidade (IRK + endereço); a IRK fica em `<identidade>.irk`, os anúncios com RPA
  são resolvidos por `smp_ah` (`rpa_resolve`) e a lista de resolução do controlador é sincronizada (`rl_sync`).
- **Reconexão**: os vinculados vão para a lista de aceitação e uma única conexão pendente (filtro 1) pega o primeiro
  que anunciar. Nos primeiros 60 s do boot (30 s se já há vínculo) o mOS pareia sozinho mouse/teclado em modo de
  pareamento, até 3 tentativas por aparelho.
- **Vínculos**: `/Sistema/Biblioteca/Bluetooth/<endereço>.vinculo` (endereço, tipo, LTK, Rand, EDIV, nome). No Live
  sem persistência isso vive só na RAM.
- **CoreBluetooth**: `bt_user_syscall` atende `DEV_BT_STATE`, `SCAN`, `DEVICE`, `CONNECT`, `ADVERTISE` (anúncio
  conectável, papel periférico), `DISCONNECT`, `ATT_SEND`, `ATT_RECV` e `LINK`: o app fala ATT cru e, se receber
  "autenticação/cifra insuficiente", o kernel pareia e o app repete. Cada conexão do app é um link (`rawl[]`, até
  `MAXC`, com fila própria de 32 PDUs e dono por pid): `CONNECT` devolve o id, os outros recebem o id, e `LINK` com
  `BT_LINK_ACCEPT` entrega a conexão de entrada do papel periférico. O link de um processo que saiu é derrubado em até 1 s. A mesma função também atende `DEV_WIFI_INFO`.

[p256.c](../../../kernel/bt/p256.c) avisa: a curva "não é de tempo constante: usado só no pareamento, com chaves
efêmeras" (o SAE do Wi-Fi usa a parte de tempo constante acrescentada depois).

## Clássico (`kernel/bt/classic.c`, `avrcp.c`, `sbc.c`)

- Inquiry com EIR, uma conexão ACL por vez, L2CAP com canais dinâmicos (`MAXCH 6`).
- Pareamento: SSP com IO "sem E/S" e confirmação automática (Just Works); PIN legado fixo `0000`. A chave de enlace
  vai para `/Sistema/Biblioteca/Bluetooth/<endereço>.chave`.
- **A2DP fonte**: AVDTP (discover, caps, setconf, open, start) + RTP + SBC fixo em 48 kHz, estéreo conjunto,
  loudness, bitpool 51. O áudio do sistema entra por um `audio_tap`; `bt_a2dp_test_tone()` gera um tom de teste.
- **HID clássico**: HIDP nos PSM `0x11`/`0x13`, protocolo boot.
- **SDP + AVRCP** ([avrcp.c](../../../kernel/bt/avrcp.c)): três registros (fonte A2DP, alvo e controle AVRCP).
  Botões do fone (PASS THROUGH) viram teclas de mídia; GetCapabilities, GetPlayStatus, RegisterNotification;
  volume absoluto como controle (`VOLUME_CHANGED` → volume do sistema, `SetAbsoluteVolume` na volta).
- **SBC** ([sbc.c](../../../kernel/bt/sbc.c)): 8 sub-bandas, 4–16 blocos, mono/estéreo/conjunto, SNR ou loudness.

## Testes

```bash
gcc -O1 -I kernel/include tools/ble_host.c kernel/bt/ble.c kernel/bt/smp_crypto.c kernel/bt/p256.c \
    kernel/bt/hid_parse.c kernel/wifi/wpa.c -o /tmp/ble_host && /tmp/ble_host            # ble_host: ok (55 ok, 0 falhas)
gcc -O2 -I kernel/include tools/btrtl_host.c kernel/bt/btrtl.c kernel/bt/vendor.c kernel/bt/btintel.c \
    -o /tmp/btrtl_host && /tmp/btrtl_host firmware                                          # btrtl_host: ok (29 ok, 0 falhas)
gcc -O1 -DMOS_HOST_TEST -I tools -I kernel/include tools/avrcp_host.c kernel/bt/avrcp.c -o /tmp/avrcp_host && /tmp/avrcp_host
gcc -O1 -DMOS_HOST_TEST -I tools -I kernel/include tools/bttest.c kernel/bt/smp_crypto.c kernel/bt/hid_parse.c \
    kernel/wifi/wpa.c kernel/bt/p256.c -o /tmp/bttest && /tmp/bttest                       # TUDO OK
```

- `ble_host` simula um controlador, um mouse (SC, Just Works, endereço aleatório) e um teclado com MITM (passkey):
  pareamento dos dois ao mesmo tempo, HOGP até a entrada chegar, passkey errada, legado com passkey, reconexão pela
  lista de aceitação, queda e volta, vínculo esquecido. E os links crus do CoreBluetooth: dois ao mesmo tempo, PDU
  no link certo, dono por processo, queda, processo que sai e conexão de entrada. O próprio arquivo avisa que o periférico simulado segue a
  especificação escrita ali, e que o comportamento dos aparelhos reais só o hardware prova.
- `btrtl_host` remonta o que chegou pelo `0xFC20` e compara com o patch montado à parte a partir do firmware real
  (ROM v0: 19486 bytes em 78 blocos; ROM v1: 34926 bytes).
- `avrcp_host`, `ble_host` e `btrtl_host` estão no [tools/build.sh](../../../tools/build.sh) (os dois últimos desde 14 dez.). Antes, `ble_host` e `btrtl_host` estavam no CI do
  GitHub Actions (commit `f3bbd80d`), que foi removido do repositório; hoje rodam à mão.

## O que só o hardware responde

O que [docs/bluetooth-realtek.md](../../bluetooth-realtek.md) lista: que o RTL8821C aceita o patch e volta com o
`lmp_subver` novo; o comportamento real dos aparelhos (MITM, passkey, RPA); a coexistência com o Wi-Fi na mesma
antena. Somo: qualquer coisa do clássico (A2DP, HID clássico), que não tem nem teste de host.

## Divergências encontradas

- **Firmware Intel fora do caminho que o código procura.** O build copia `firmware/` inteiro para
  `/Sistema/Firmware` ([tools/build.sh](../../../tools/build.sh), [build.ps1](../../../build.ps1)), então os
  arquivos ficam em `/Sistema/Firmware/intel/ibt-*.sfi`. O `load_file` de [btintel.c](../../../kernel/bt/btintel.c)
  abre `FW_DIR "/%s"` com o nome `ibt-%04x-%04x.sfi`, isto é, `/Sistema/Firmware/ibt-….sfi`, sem `intel/`. Pelo
  código, um adaptador Intel em modo bootloader termina em "firmware … não encontrado". O Wi-Fi Intel
  ([iwlwifi.c](../../../kernel/wifi/iwlwifi.c)) tenta `intel/` primeiro e não tem esse problema.
- **`ibt-19-0-4.sfi/.ddc` não casa com nenhum nome gerado.** `btintel_setup` só monta `ibt-<cnvi>-<cnvr>`; o par
  `ibt-19-0-4` (esquema antigo, sem TLV) está no repositório sem leitor.
- **[docs/bluetooth-realtek.md](../../bluetooth-realtek.md) está atrás do código** em dois pontos: diz que "RPA não
  é resolvido: o mOS não pede a IRK", e `ble.c` tem `irk_add`, `irk_load_all`, `rpa_resolve` e `rl_sync` (o
  [docs/rede-hardware.md](../../rede-hardware.md) item 16 já registra o RPA pronto, com `ble_host` 32/32); e diz que
  "o driver Wi-Fi ainda não existe", e o `rtw88` existe desde o PR #279.
- O comentário de [sbctest.c](../../../tools/sbctest.c) manda comparar com `tools/sbctest.ps1`, que não existe no
  repositório (há um `tools/sbccmp.c`). O teste grava em `build-ahci/`.
