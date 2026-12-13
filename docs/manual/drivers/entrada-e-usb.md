# Entrada e USB: PS/2, xHCI, hubs, HID, controles de jogo e câmera UVC

| Arquivo | O que faz |
|---|---|
| [kernel/dev/input.c](../../../kernel/dev/input.c) | fila global de eventos de entrada, controlador PS/2 (i8042), layouts ABNT2/US, teclas mortas, teclas de mídia |
| [kernel/dev/kbd_mod.h](../../../kernel/dev/kbd_mod.h) | códigos e máscaras dos modificadores (Shift, Ctrl, Option, Command) usados pelo window server |
| [kernel/dev/xhci.c](../../../kernel/dev/xhci.c) | controlador xHCI (USB 1.1/2.0/3.x): anéis, contextos, controle, bulk, interrupt IN, isócrono, S3 |
| [kernel/include/usb_iso.h](../../../kernel/include/usb_iso.h) | contas do TD isócrono do xHCI, sem MMIO (testável no host) |
| [kernel/dev/usb.c](../../../kernel/dev/usb.c) + [kernel/include/usb.h](../../../kernel/include/usb.h) | núcleo USB: enumeração, tabela de dispositivos, despacho para drivers de classe, `SET_INTERFACE` |
| [kernel/dev/usb_hub.c](../../../kernel/dev/usb_hub.c) | hubs USB 1.1/2.0 e 3.x, em cascata |
| [kernel/dev/usb_hid.c](../../../kernel/dev/usb_hid.c) | teclado (boot protocol), mouse/tablet (report protocol), controle de jogo HID, teclas de mídia |
| [kernel/dev/hid_cc.c](../../../kernel/dev/hid_cc.c) + [kernel/include/hid_cc.h](../../../kernel/include/hid_cc.h) | parser de Consumer Control e System Control (testável no host) |
| [kernel/dev/gamepad.c](../../../kernel/dev/gamepad.c) | registro de controles para o GameController.framework e driver XInput (Xbox 360 e Xbox One/Series) |
| [kernel/dev/uvc.c](../../../kernel/dev/uvc.c) + [uvc_core.c](../../../kernel/dev/uvc_core.c)/[uvc_core.h](../../../kernel/dev/uvc_core.h) | câmera USB Video Class 1.0/1.1/1.5 |

O áudio USB (UAC 1.0/2.0, `usb_uac_driver`) usa a mesma pilha e o mesmo isócrono; está em [audio.md](audio.md). O Bluetooth
por USB (`usb_bt_driver`, [kernel/dev/bluetooth.c](../../../kernel/dev/bluetooth.c)) está em [bluetooth.md](bluetooth.md); os
teclados e mouses Bluetooth entram na mesma fila de eventos descrita abaixo (`input_push` em
[kernel/bt/classic.c](../../../kernel/bt/classic.c) e [kernel/bt/ble.c](../../../kernel/bt/ble.c)). O pendrive
(`usb_msc_driver`) está em [armazenamento.md](armazenamento.md).

## A fila de eventos

Tudo o que é teclado ou apontador vira `input_event_t` ([kernel/include/kernel.h](../../../kernel/include/kernel.h)):

| Campo | Conteúdo |
|---|---|
| `type` | `EV_KEY_DOWN`, `EV_KEY_UP`, `EV_MOUSE` (relativo), `EV_MOUSE_ABS` (posição absoluta de tela em `dx`/`dy`) |
| `buttons` | bit 0 esquerdo, bit 1 direito, bit 2 meio |
| `mods` | `MOD_SHIFT`, `MOD_CTRL`, `MOD_ALT`, `MOD_CMD`, `MOD_CAPS` |
| `key` | caractere (já com layout e tecla morta aplicados) ou `KEY_*` (setas, F1–F12, modificadores, teclas de mídia) |
| `dx`, `dy`, `dz`, `dw` | movimento, roda vertical e rolagem horizontal (AC Pan) |

`input_push` (em [input.c](../../../kernel/dev/input.c)) põe o evento num anel de 512 posições com `irq_save`, então pode ser
chamada de IRQ. Movimentos relativos seguidos com os mesmos botões são somados; posições absolutas seguidas ficam só com a última.
Anel cheio descarta o evento novo. O consumidor é o laço do desktop ([kernel/ui/desktop.c](../../../kernel/ui/desktop.c),
até 64 eventos por volta com `input_pop`); o s2idle de [kernel/dev/pm.c](../../../kernel/dev/pm.c) também lê a fila para
acordar.

Todo teclado, PS/2 ou não, entra pelo mesmo tradutor: scancode set 1 (o bit `0x100` marca o prefixo `E0`). O USB HID converte
o uso HID para scancode (`hid2sc` em `usb_hid.c`) e chama `input_kbd_scancode`. O layout padrão é ABNT2 (`g_kbd_layout = 0`;
1 = US), com teclas mortas (agudo, circunflexo etc.) compostas em `compose`.

**Teclas de mídia.** `input_media_usage(página << 16 | uso)` mapeia Consumer Control (volume `0xE9/0xEA`, mudo `0xE2`,
play/pause, próxima, anterior, parar, brilho, ejetar, busca, Launchpad) e System Control (energia `0x81`, repouso `0x82`) para
`KEY_VOL_UP` … `KEY_LAUNCHPAD`. O PS/2 multimídia (`E0` + código) cai no mesmo lugar. O evento sai na hora; a ação do sistema
vai para uma fila curta que o laço principal executa em `input_media_poll`: volume em passos de 6 (16 passos), mudo com
lembrança do volume, energia abre o diálogo de desligar, repouso chama `acpi_sleep`.

## PS/2 (i8042)

`ps2_init` em [input.c](../../../kernel/dev/input.c), chamada primeiro no boot ([kernel/main.c](../../../kernel/main.c)):

- desliga as duas portas, esvazia o buffer, liga IRQ1 e IRQ12 e a tradução para scancode set 1 no byte de configuração;
- mouse: padrões (`F6`) e a sequência IntelliMouse (taxa 200, 100, 80); se o ID volta 3 ou 4, pacotes de 4 bytes com roda,
  senão 3 botões sem roda;
- `irq_install(1, …)` e `irq_install(12, …)`: um só tratador lê a porta `0x60` enquanto o bit 0 de `0x64` estiver aceso e separa
  mouse de teclado pelo bit `0x20` do status.

Não há detecção de presença do controlador (o código não consulta o `IAPC_BOOT_ARCH` da FADT) nem tratamento de hot-plug de
PS/2. Num PC sem i8042 os comandos só esgotam as esperas (`ps2_wait_*`, 100000 voltas).

## xHCI

Fonte: [kernel/dev/xhci.c](../../../kernel/dev/xhci.c). Não há driver de EHCI, OHCI nem UHCI: dispositivos USB 1.1/2.0 só
funcionam atrás de um xHCI (que tem as portas USB 2 dele). `intel_route_ports` passa as portas compartilhadas do EHCI para o
xHCI nos chipsets Intel `1E31`, `8C31`, `9C31`, `9CB1`, `8CB1` e `8D31`.

**Descoberta** (`xhci_init_all` → `hc_init`): toda função PCI de classe `0C/03` com prog-if `30`, até 4 controladores
(`MAX_HC`). Liga memória e bus master e **desliga INTx**. Lê as capacidades, faz o handoff do firmware (`bios_handoff`,
USBLEGSUP, com SMIs desligados), anota o protocolo de cada porta (USB 2 ou 3) pela capability de protocolo, reseta o controlador,
monta DCBAA, scratchpads, anel de comandos e **um** anel de eventos de 256 TRBs, e liga `RS`.

**Polling, sem interrupção.** O interruptor 0 é programado com `IMAN.IE` desligado. Os eventos são consumidos por
`xhci_poll`/`xhci_process_events`, chamados pelo `usb_poll` no laço principal e de dentro das esperas síncronas. A cada segundo,
`xhci_poll` também varre as portas raiz atrás de mudança perdida e recupera endpoints interrupt IN que ficaram em erro (até 20
tentativas). Essa escolha é deliberada ([docs/plataforma-amd.md](../../plataforma-amd.md), item U1): o teclado é lido a cada
volta do laço e o s2idle consulta a cada 20 ms.

**Enumeração** (`port_attach` → `usb_attach` em [usb.c](../../../kernel/dev/usb.c)):

1. Porta USB 2 é sempre resetada; porta USB 3 só se o link não subiu sozinho (espera até 300 ms em Polling). Link USB 3 em
   SS.Inactive ou Compliance leva warm reset (`port_reset`).
2. `xhci_address_device` (Enable Slot + Address Device), descritor do dispositivo em 8 bytes para descobrir `bMaxPacketSize0`
   (Evaluate Context se mudou), descritor completo, configuração 0 (até 4096 bytes), strings de fabricante e produto.
3. `parse_config` monta as interfaces, todas as alternate settings (`alts[]`, até 12) e o companion SuperSpeed de cada endpoint
   (burst, mult, `wBytesPerInterval`).
4. Cada interface é oferecida aos drivers em ordem; o primeiro `probe` que devolve `true` fica com ela e registra os endpoints
   com `usb_add_ep`. Depois vem **um** Configure Endpoint (`xhci_commit_endpoints`), `SET_CONFIGURATION` e o `start` de cada driver.

Cada endpoint tem um anel de 256 TRBs. Controle e bulk são síncronos com timeout (`xhci_control`, `xhci_bulk`). Interrupt IN é
assíncrono: até 32 transferências na fila por endpoint (`ASYNC_N`), callback de dentro do processamento de eventos.

**Regra para quem escreve driver USB:** o callback de interrupt IN e o isócrono rodam dentro do processamento de eventos e **não
podem** fazer transferência síncrona. Marque uma flag e faça o trabalho no `poll` do driver (é o que o hub, a vibração dos
controles e o UVC bulk fazem). O comentário de topo de [usb.h](../../../kernel/include/usb.h) diz a mesma coisa.

**Isócrono** (`xhci_iso_start`/`xhci_iso_stop`, base para UVC e UAC). Isoch TRB com SIA (o controlador escolhe o quadro),
TBC/TLBPC/TDPC calculados por [usb_iso.h](../../../kernel/include/usb_iso.h) (`⌈len/mps⌉` pacotes; em SuperSpeed os bursts),
`Mult` e `wBytesPerInterval` do SS. Cada buffer tem `npkts` intervalos e `nbufs` buffers giram (`npkts·nbufs ≤ 240`). IN entrega
o tamanho e o status de cada intervalo (`USB_TIMEOUT` = intervalo perdido); OUT pede ao driver para preencher antes de cada envio
(`USB_ISO_FILL`). `usb_set_interface` troca de alternate setting tirando os endpoints da atual e pondo os da nova num único
Configure Endpoint (drop + add).

**Repouso** (`xhci_pm_suspend`/`xhci_pm_resume`): no S3 para o controlador, guarda os registradores operacionais e do
interruptor 0 e pede Save State; na volta pede Restore State. Se o controlador acusar SRE (estado perdido), `reset_resume`
solta os dispositivos, reseta com os mesmos anéis e reenumera. `xhci_pm_can_s3` recusa o S3 com armazenamento USB ligado. No
s2idle nada muda. Ver [energia.md](energia.md).

Limites do núcleo: 32 dispositivos (`USB_MAX_DEVS`), 8 interfaces, 6 endpoints por alternate setting, 64 slots por controlador,
hubs encadeados até profundidade 5.

### Como um driver de classe se pluga

```c
typedef struct {
    const char *name;
    bool (*probe)(usb_dev_t *d, usb_iface_t *it);   /* reivindica a interface; chama usb_add_ep */
    void (*start)(usb_dev_t *d, usb_iface_t *it);   /* depois do SET_CONFIGURATION */
    void (*detach)(usb_dev_t *d, usb_iface_t *it);  /* remoção (recursiva a partir do hub) */
    void (*poll)(void);                             /* laço principal: aqui pode haver transferência síncrona */
} usb_driver_t;
```

Os drivers embutidos estão numa tabela fixa em [usb.c](../../../kernel/dev/usb.c), nesta ordem de probe: hub, HID, MSC,
Bluetooth, XInput, UVC, UAC. `usb_register_driver()` acrescenta um driver depois desses (até 16) e oferece a ele, na hora, as
interfaces livres dos dispositivos já configurados (probe, Configure Endpoint, start). Hoje nenhum arquivo do kernel chama
`usb_register_driver`: UVC e UAC também estão na tabela fixa. Estado privado do driver vai em `it->priv`.

## Hubs

[kernel/dev/usb_hub.c](../../../kernel/dev/usb_hub.c), até 8 hubs de até 15 portas. O endpoint de status (interrupt IN) só
marca quais portas mudaram; GET_STATUS, reset e enumeração ficam em `hub_poll`. Um hub USB 3 aparece duas vezes: a metade
SuperSpeed (descritor `0x2A`, `SET_HUB_DEPTH`, bits de porta do USB 3.2, warm reset por `BH_PORT_RESET` para link Inactive ou
Compliance) e a metade USB 2, enumerada noutra porta do controlador. Dispositivo LS/FS atrás de hub HS usa o Transaction
Translator do hub HS mais próximo (`tt_slot`/`tt_port` em `usb_attach`). O contexto de hub é atualizado com `mtt = false`:
multi-TT não é usado.

## HID USB

[kernel/dev/usb_hid.c](../../../kernel/dev/usb_hid.c), até 12 interfaces HID (`MAX_HID`). `hid_probe` aceita classe `03` com
interrupt IN. `hid_start` decide o tipo:

| Caso | Como é lido | Resultado |
|---|---|---|
| subclasse 1, protocolo 1 (teclado boot) | `SET_PROTOCOL(boot)`, `SET_IDLE(100 ms)`, LEDs por `SET_REPORT` | relatório de 8 bytes → `input_kbd_scancode`; repetição por software 500 ms / 33 ms; a repetição para se nenhum relatório chega em 600 ms |
| report descriptor com eixos de controle | `parse_gamepad` (testado antes do mouse, porque o controle também tem X/Y) | até 8 eixos, direcional e até 16 botões → `gamepad_report` |
| report descriptor com X/Y | `parse_report`; `SET_PROTOCOL(report)` se for interface boot | mouse (relativo) ou tablet (absoluto, `EV_MOUSE_ABS`), roda e AC Pan (`dw`) |
| report descriptor só com Consumer/System Control | `hidcc_parse` ([hid_cc.c](../../../kernel/dev/hid_cc.c)), campos em array ou variável, com ou sem Report ID | `input_media_usage` ao apertar e soltar |
| subclasse 1, protocolo 2 sem descriptor útil | boot protocol | mouse de 3 bytes |
| resto | — | interface ignorada com log |

Limitações que o código mostra: o teclado é sempre lido em boot protocol, então teclas de mídia só funcionam quando vêm numa
**outra** interface (é o caso do Satechi do PC do Thiago, interface 1). Não há saída HID além dos LEDs do teclado e da vibração
dos controles Sony; não há suporte a Feature reports nem a dispositivos HID genéricos para apps (IOHIDManager fica no libSystem).

## Controles de jogo

[kernel/dev/gamepad.c](../../../kernel/dev/gamepad.c) mantém até 4 controles (`MAX_PADS`) no layout do GameController
(A/B/X/Y, ombros, gatilhos 0–1, analógicos −1–1, direcional). Os apps leem pelo `GUI_DEVICE` (`DEV_PAD_GET`, `DEV_PAD_RUMBLE`,
despachados por [kernel/compat/guisys.c](../../../kernel/compat/guisys.c) para `gamepad_syscall`). A vibração é aplicada no
`gamepad_poll`, fora dos callbacks.

| Fonte | Como é reconhecido | Vibração |
|---|---|---|
| HID genérico (DualShock 4, DualSense, 8BitDo, Logitech, "DirectInput") | report descriptor, `usb_hid.c` | só Sony `054C:05C4` e `054C:09CC` (DualShock 4), por relatório de saída `0x05` (`ds4_rumble`) |
| Xbox 360 com fio | interface `FF/5D/01` (`x_probe`) | sim, se houver interrupt OUT; acende o anel do jogador |
| Xbox One/Series (GIP) | interface `FF/47/D0` | sim; manda o pacote GIP de ligar |

Nenhum desses caminhos tem teste de host nem registro de execução.

## Câmera UVC

[kernel/dev/uvc.c](../../../kernel/dev/uvc.c) reivindica a interface VideoStreaming (classe `0E`, subclasse 2), até 4 câmeras.
[uvc_core.c](../../../kernel/dev/uvc_core.c) não depende do kernel: lê os descritores VS (formatos **YUY2, NV12 e MJPEG**; o
resto vira `UVC_FMT_OTHER`), monta PROBE/COMMIT nos tamanhos de 1.0 (26 bytes), 1.1 (34) e 1.5 (48), escolhe a alternate setting
pela banda que a câmera pediu (`dwMaxPayloadTransferSize`, `uvc_pick_alt`) e remonta o quadro a partir dos cabeçalhos de payload
(FID, EOF, ERR). Também decodifica Camera Terminal e Processing Unit para os controles (brilho, contraste, matiz, saturação,
nitidez, gama, balanço de branco, ganho, frequência da rede, exposição, foco, zoom).

Dois modos de transporte: isócrono (a maioria das webcams), com o callback remontando e copiando o quadro para o buffer "pronto";
e bulk (algumas câmeras USB 3), em que o `DEV_CAMERA_READ` puxa os payloads na thread de quem lê. O app sempre recebe o quadro
mais novo; quadro não lido a tempo é substituído. Interface com o userland: `DEV_CAMERA_INFO/OPEN/READ/CLOSE` e
`DEV_CAMERA_CTRL` (GET_MIN/MAX/RES/DEF/CUR, SET_CUR), via `uvc_syscall`; `uvc_proc_exit` solta a câmera de um processo que
morreu. Quem consome é o AVFoundation/CoreMediaIO do libSystem.

## Testes e onde rodou

| Teste | Onde | O que cobre | Resultado registrado |
|---|---|---|---|
| [tools/hidcc_host.c](../../../tools/hidcc_host.c) | host, manual (comando no topo) | parser de teclas de mídia com os report descriptors reais do teclado Satechi `0c45:7016` e do mouse Sunplus `1bcf:0005` ([tools/hidcc/](../../../tools/hidcc)) | `hidcc: ok` ([docs/plataforma-amd.md](../../plataforma-amd.md), item U3) |
| [tools/usb_iso_host.c](../../../tools/usb_iso_host.c) | host, manual | contas do TD isócrono: HS alta banda, SS burst+Mult, FS áudio, TD vazio, bits do TRB | `usb-iso: ok` (item U4) |
| [tools/uvc_core_test.sh](../../../tools/uvc_core_test.sh) | host, manual | descritores VS, PROBE/COMMIT, escolha de alt, remontagem, controles | o commit `cc0ee6dc` cita este teste e o `tools/avcapture_test.sh` (38/38, camada AVFoundation) |
| QEMU, [tools/qemu-mac.sh](../../../tools/qemu-mac.sh) | QEMU/TCG no Mac | liga `qemu-xhci` + `usb-tablet` + `usb-kbd` em toda sessão | o autoteste dessa configuração ("443 ok", commit `657e3b07`) não é um teste de entrada; nenhum doc guarda as linhas `USB HID:` |
| QEMU, [run.ps1](../../../run.ps1) | QEMU no Windows | `qemu-xhci` sempre; sem `-UsbInput` não há dispositivo USB, e teclado e mouse são o PS/2 da `q35`. `-UsbInput` acrescenta `usb-kbd`, `usb-mouse`, `usb-tablet` e um `usb-storage` | sem log registrado de uma sessão `-UsbInput` |

Nenhum desses testes está no `tools/build.sh`. Hubs, HID por report descriptor de mouse/teclado, controles de jogo, XInput, UVC
no kernel e o S3 do xHCI só passaram em sintaxe ou nem isso; não há câmera, hub, controle nem dispositivo isócrono emulado nos
scripts do QEMU.

**Hardware real: nada registrado.** O alvo é o PC do Thiago: xHCI AMD `15e0`/`15e1`, hub Genesys `05e3:0610` (USB 2) e
`05e3:0626` (USB 3), teclado Satechi e mouse Sunplus. A tabela de [docs/plataforma-amd.md](../../plataforma-amd.md) marca U1 e U2
como "✅ código; ⬜ hardware" e diz que o teclado boot e o mouse Sunplus "já funcionavam", sem log anexado. A linha esperada no
primeiro boot é `USB HID: teclas de mídia na interface 1`.

## Dispositivos e classes reconhecidos

| Classe / ID | Driver | Estado |
|---|---|---|
| PCI `0C/03/30` (xHCI) | [xhci.c](../../../kernel/dev/xhci.c) | implementado, polling; ligado em toda VM do `qemu-mac.sh` |
| PCI `0C/03/20`, `10`, `00` (EHCI, OHCI, UHCI) | — | não existe |
| i8042 (portas `0x60`/`0x64`, IRQ 1 e 12) | [input.c](../../../kernel/dev/input.c) | implementado; é a entrada padrão do `run.ps1` |
| USB classe `09` (hub), USB 2 e 3 | [usb_hub.c](../../../kernel/dev/usb_hub.c) | implementado, sem multi-TT |
| USB `03/01/01` teclado boot | [usb_hid.c](../../../kernel/dev/usb_hid.c) | implementado; `usb-kbd` no QEMU do Mac |
| USB `03/xx/xx` mouse e tablet por report descriptor; `03/01/02` mouse boot | [usb_hid.c](../../../kernel/dev/usb_hid.c) | implementado; `usb-tablet` no QEMU do Mac |
| USB `03` Consumer/System Control | [usb_hid.c](../../../kernel/dev/usb_hid.c) + [hid_cc.c](../../../kernel/dev/hid_cc.c) | parser testado no host com descritores reais |
| USB `03` controle de jogo; Sony `054C:05C4`/`09CC` com vibração | [usb_hid.c](../../../kernel/dev/usb_hid.c), [gamepad.c](../../../kernel/dev/gamepad.c) | implementado, sem teste |
| USB `FF/5D/01` (Xbox 360), `FF/47/D0` (Xbox One/Series) | [gamepad.c](../../../kernel/dev/gamepad.c) | implementado, sem teste |
| USB `0E/02` VideoStreaming (YUY2, NV12, MJPEG) | [uvc.c](../../../kernel/dev/uvc.c) | núcleo testado no host; driver sem execução registrada |
| USB `08/06,02,05/50` (BOT) | [usb_msc.c](../../../kernel/dev/usb_msc.c) | ver [armazenamento.md](armazenamento.md) |
| USB `01/02` AudioStreaming (UAC) | `usb_uac_driver` ([uac.c](../../../kernel/dev/uac.c)) | ver [audio.md](audio.md) |
| USB Bluetooth | [bluetooth.c](../../../kernel/dev/bluetooth.c) | ver [bluetooth.md](bluetooth.md) |
