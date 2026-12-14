# Áudio

Esta página cobre o som do kernel: os drivers de controlador (HD Audio analógico, HD Audio do HDMI/DP da AMD,
AC'97, co-processador ACP da AMD), o mixer por software de [kernel/dev/sound.c](../../../kernel/dev/sound.c), a
interface com o CoreAudio dos apps e o áudio USB (UAC 1.0/2.0). O lado da GPU do áudio HDMI (endpoint AZ do DCN) está
em [amdgpu.md](amdgpu.md). O fone Bluetooth A2DP, que pega a mesma mistura, está em [bluetooth.md](bluetooth.md).

Resumo do estado:

| Componente | Código | Estado | Evidência |
|---|---|---|---|
| HD Audio analógico (classe PCI 04/03) | [hda.c](../../../kernel/dev/hda.c) | Saída, captura e troca pelos jacks implementadas | Host: `tools/hda_host.c` (controlador e codec emulados), `hda: ok (102 verificações)`. QEMU/TCG do harness com `intel-hda` + `hda-duplex` (14 dez. 2026): sonda, saída e captura com DMA andando; os pinos do QEMU não têm detecção de presença. Teste antigo `AudioTest` 42/42 do `run.ps1`, **não reexecutado**. Hardware real: nada |
| HDMI/DP da GPU AMD (1002:15de, codec ATI 1002:aa01) | [hda_hdmi.c](../../../kernel/dev/hda_hdmi.c) | Saída implementada | Nenhum teste executado. Codecs conferidos no `/proc/asound` do Linux do PC ([plataforma-amd.md](../../plataforma-amd.md), H1) |
| AC'97 (classe 04/01) | [ac97.c](../../../kernel/dev/ac97.c) | Saída, captura e repouso (s2idle e S3) implementados | Host: `tools/ac97_host.c` (controlador emulado nas portas de E/S), `ac97: ok (29 verificações)`. Nenhum script do repositório liga `-device AC97` no QEMU |
| ACP da AMD (1022:15e2) | [acp.c](../../../kernel/dev/acp.c) | Só gerência de energia (D3hot); não há driver I2S/PDM | Harness de host do AML com o DSDT real: `ACP _ADR 0x5, 0 dispositivos filhos` ([plataforma-amd.md](../../plataforma-amd.md), H2) |
| Mixer, streams dos apps, captura | [sound.c](../../../kernel/dev/sound.c) | Implementado, com um volume por saída | Host: `tools/sound_host.c`, `sound: ok (35 verificações)`. Mesmo `AudioTest` 42/42 antigo no QEMU. O anel de captura não foi exercitado em VM nem hardware ([falta-compat.md](../../falta-compat.md) §3) |
| Áudio USB, entrada e saída (UAC 1.0/2.0) | [uac.c](../../../kernel/dev/uac.c), [uac_core.c](../../../kernel/dev/uac_core.c) | Implementado | Só o núcleo puro passou no host: `tools/uac_core_test.sh` → `uac_core: ok`. O driver isócrono nunca rodou com um dispositivo |

Nenhum componente desta página rodou em hardware real. O "ensaiado no QEMU/OVMF" do [README](../../../README.md)
para som vale só para o HD Audio emulado do `run.ps1`.

## Arquitetura

O som não usa interrupção em nenhum controlador. O laço do desktop chama `audio_poll()`
([kernel/ui/desktop.c](../../../kernel/ui/desktop.c)), que chama o `*_service()` do backend escolhido no boot. O
serviço lê a posição do DMA e pede ao mixer as amostras que faltam para manter uma folga à frente dele.

O formato é um só em todo o caminho: **48 kHz, 16 bits, estéreo intercalado** (`RATE` em `sound.c`, `FMT_48K_16_2` em
`hda.c`, `FMT` em `hda_hdmi.c`, VRA fixado em 48000 no AC'97). Não há troca de taxa no hardware; o áudio USB é
reamostrado para 48 kHz em `uac_core.c`.

```mermaid
flowchart LR
  subgraph app["Processo (libSystem)"]
    CA["AudioQueue / AudioUnit / AVAudioPlayer<br/>userland/libsystem/coreaudio.c"]
  end
  CA -- "DEV_AUDIO_WRITE (int 0x80)" --> GS["gamepad_syscall()<br/>kernel/dev/gamepad.c"]
  GS --> SW["audio_stream_write()<br/>anel de 0,5 s por stream"]
  subgraph mixer["kernel/dev/sound.c"]
    SW --> MB["mix_block(): streams_mix + vozes do sintetizador<br/>+ fila audio_play + monitor do microfone<br/>ganho mestre, soft_clip"]
    MB --> SR["snd_render()"]
    SR --> SYS["sys_push(): anel de 1 s<br/>(ScreenCaptureKit)"]
    SR --> USB["audio_usb_sink → uac.c"]
    SR --> BT["audio_tap → kernel/bt/classic.c (A2DP)"]
  end
  LOOP["desktop: audio_poll()"] --> HS["hda_service()<br/>lê SD_LPIB"]
  HS -- "pede quadros" --> SR
  SR -- "escreve no anel" --> RING["anel DMA 65536 quadros<br/>BDL de 4 × 16384"]
  RING -- "DMA, stream tag 1" --> DAC["DAC(s) do codec → pino<br/>(line-out / alto-falante / fone)"]
  HS -- "hdmi_audio_mirror()" --> HR["anel HDMI 32768 quadros<br/>clflush"] -- "DMA, tag 3" --> HDMI["codec 1002:aa01 → pino digital"]
```

### Ordem de escolha do dispositivo de saída

`audio_init()` (chamada em [kernel/main.c](../../../kernel/main.c)) decide uma vez, no boot:

1. `hda_probe()`: primeiro chama `acp_init()`. Depois percorre os controladores de classe 04/03 na ordem do
   `pci_find_class()`, **pulando os do fabricante 0x1002** (são do `hda_hdmi.c`). O primeiro controlador cujo codec dê
   um caminho até um DAC vira a saída. Se ele subir, o HDMI da AMD entra como espelho (`hdmi_audio_probe(false)`).
2. Se nenhum controlador analógico serviu, `hdmi_audio_probe(true)`: o HDMI/DP da AMD vira a saída principal e pede
   amostras direto ao mixer (`hdmi_audio_service()`).
3. Se não há HD Audio, `ac97_probe()` (primeiro dispositivo de classe 04/01).
4. Sem nada: `"Nenhum dispositivo"`. O mixer continua existindo: com fone Bluetooth (`audio_tap`) ou áudio USB
   (`audio_usb_sink`) ligado, o `audio_poll()` usa o `timer_ticks()` como relógio; sem nenhum deles,
   `streams_drain_clock()` consome os anéis dos apps no ritmo do relógio, para que um app que espera o áudio tocar
   não trave.

Em tempo de execução há duas trocas, ambas no `snd_render()`: com um alto-falante USB ligado, a saída interna recebe
silêncio; com fone Bluetooth e `audio_route_bluetooth`, também.

## HD Audio analógico — [kernel/dev/hda.c](../../../kernel/dev/hda.c)

### Controladores

O driver é genérico por classe PCI 04/03. Há ajustes por fabricante só no espaço de configuração
(`probe_controller()`):

| Fabricante | Ajuste | Motivo no código |
|---|---|---|
| AMD (0x1022, FCH como o 15e3 do Raven) | Bits 16..18 do registrador 0x40 (o byte 0x42) = 2 | Snoop do cache pelo FCH |
| Intel (0x8086) | TCSEL (reg. 0x44, bits 0..2) = TC0 | "como o Linux faz" |
| AMD GPU (0x1002) | Pulado | Vai para o `hda_hdmi.c` |
| NVIDIA, VIA, ULi, SiS | Só o nome no log (`ctrl_vendor()`) | — |

Exige BAR0 de memória (mapeia 0x4000 bytes com `vmm_map_mmio`) e liga o bus master. Se o GCAP não diz 64 bits, recusa
buffers de DMA acima de 4 GiB.

### Comandos ao codec

`controller_reset()` para todos os streams e o CORB, baixa e sobe o CRST e espera os codecs se anunciarem em
`STATESTS`. `corb_setup()` monta CORB (1 KiB) e RIRB (2 KiB) numa página de DMA. `hda_cmd()` usa o anel; se o anel
não responder em ~25 ms, cai de vez para a interface imediata (ICOI/ICII). Se nem ela responde, o codec é marcado
`dead` e as esperas seguintes saem na hora. Toda espera tem tempo limite: um controlador mudo não para o boot.

### Descoberta de widgets e escolha do caminho

`codec_probe()` acha o grupo de função de áudio (AFG, tipo 1), põe o AFG em D0 e lê de cada widget as capacidades
(`P_WCAPS`), o tipo, a capacidade de pino, a configuração padrão (`V_GET_CFGDEF`) e a lista de conexões
(`read_conn_list()`). Os limites são fixos: `MAX_NID` 128 widgets, 16 conexões por widget, 4 DACs, caminho de até 8
saltos.

Saída (`build_paths()`): os pinos são classificados por `pin_rank()` a partir da configuração padrão:
line-out (3) > alto-falante (2) > fone (1). Pinos sem conexão física (conn = 1) e **pinos digitais (HDMI/DP/S-PDIF)
são descartados**. Para cada pino, `dfs()` procura pelas listas de conexão um DAC analógico, tentando primeiro um DAC
já escolhido para compartilhar. `setup_path()` liga a energia, desmuta os amplificadores de saída em 0 dB, num
misturador desmuta só a entrada do caminho (evita loopback do microfone), seleciona a conexão nos seletores e no pino
liga a saída, o amplificador de fone (se o pino for de fone e tiver a capacidade) e o EAPD. Se nenhum pino passar na
classificação estrita, tenta de novo com qualquer pino analógico de saída. Todos os DACs escolhidos recebem o mesmo
stream; quem decide qual pino toca são os jacks (abaixo).

### Jacks

Como no macOS, uma saída toca de cada vez quando o codec sabe o que está plugado. São consultados os pinos de conector
(não fixos) com detecção de presença (PinCap bit 2) e sem o "jack detect override" (bit 0 do campo Misc da
configuração padrão). `jack_setup()` lê todos na sonda, então um boot com o fone já plugado começa com o alto-falante
desligado. Depois, `jack_poll()` roda no `hda_service()` a cada `JACK_POLL_MS` (250 ms): sem interrupções, não há
respostas não solicitadas. Pinos com Trigger Required recebem o Execute Pin Sense (`0x709`) antes da leitura. Uma
mudança só vale com a mesma leitura em duas consultas seguidas.

- Fone presente: alto-falantes e saída de linha com pinctl 0; o fone nunca é desligado.
- Saída de linha presente (sem fone): alto-falantes com pinctl 0.
- Entrada: os candidatos são os pinos de entrada que chegam a um ADC de 48 kHz com o mesmo número de canais do
  escolhido no boot. O de maior `pin_in_rank()` (jack com presença soma 3) vira a entrada: `capture_switch()` desliga
  o pino velho, refaz o caminho e, se o ADC for outro, tira o velho do stream 2 e põe o novo com o mesmo formato.
- Três consultas seguidas sem resposta ao pin sense desligam a consulta (`jack_off`), sem marcar o codec como morto.

`hda_output_port()` devolve a saída ativa (`HDA_PORT_*`) e `hda_output_port_name()` o nome: "Alto-falantes
internos", "Fones de ouvido", "Saída de linha", "HDMI/DisplayPort" (HDMI como saída principal), "Alto-falantes"
(alto-falante de conector) ou "Saída". O `sound.c` segue essa saída (abaixo). O mudo (`hda_set_mute()`) é pelos
amplificadores e não depende dos jacks.

Não há tabela de quirks por codec. O ALC269VC do PC alvo é tratado por esse caminho genérico; o "fone 0x15 com
HP+EAPD, microfone 0x18" de [plataforma-amd.md](../../plataforma-amd.md) descreve o que o caminho genérico deve achar
nesse codec, não código específico.

Captura (`capture_setup()`): `pin_in_rank()` prefere microfone de placa (5) > microfone (4) > entrada de linha (3) >
aux (2), e soma 3 a um jack com presença detectada (`V_GET_SENSE`), então um microfone plugado passa na frente do
interno. `dfs_cap()` segue quem lista cada widget até um ADC, sem reprogramar widgets que já estão no caminho de saída
(`on_play[]`), e acha primeiro o caminho mais curto (aprofundamento iterativo): no ALC269 o microfone vai direto ao
misturador do ADC, sem passar pelo misturador de loopback analógico. `setup_capture_path()` põe +20 dB de boost (`amp_boost()`) no primeiro estágio do caminho que tiver amplificador de entrada (o próprio pino, se tiver) e, num pino de microfone, o VREF de eletreto (`mic_vref()`: 80%, 100% ou 50%, o que o pino suportar). O stream de entrada é
o primeiro de entrada, senão um bidirecional livre (`pick_input_sd()`), mono ou estéreo conforme o ADC. Sem pino ou
sem stream de entrada, a saída segue sozinha.

### DMA e buffers

| | Saída | Entrada |
|---|---|---|
| Stream | 1º de saída (senão 1º bidirecional), tag 1 | `pick_input_sd()`, tag 2 |
| BDL | 4 entradas × 16384 quadros, sem IOC | idem |
| Anel | 65536 quadros = 1,37 s (256 KiB) | 65536 quadros |
| Folga à frente do DMA | 200 ms, +100 ms a cada underrun, até 600 ms | lê até 48 quadros atrás do DMA |
| Posição | `SD_LPIB` | buffer de posição (DPLBASE) se não vier zerado, senão `SD_LPIB` |

`hda_service()` mantém meia volta do anel à frente da escrita em silêncio (`ring_zero()`): se o laço principal
travar, o DMA toca silêncio em vez de repetir áudio velho. Sons novos do sintetizador (cliques, alertas) não esperam a
folga: `snd_render_late()` soma essas vozes sobre o trecho já escrito a partir de 10 ms à frente do DMA (`LATE_GAP`).
O espelho HDMI recebe só os quadros anteriores a esse ponto, que o mixer não mexe mais.

Os buffers de DMA saem de `hda_dma()`, que guarda até 12 blocos (`dcache`) para que a retomada do S3 refaça a sonda
na mesma ordem com a mesma memória física.

## HDMI/DP da GPU AMD — [kernel/dev/hda_hdmi.c](../../../kernel/dev/hda_hdmi.c)

Controlador HD Audio próprio da GPU (1002:15de no PC alvo; se não achar esse ID, usa qualquer 04/03 do fabricante
0x1002), com o codec ATI 1002:aa01. Diferenças em relação ao `hda.c`:

- **Sem snoop**: zera os bits do byte 0x42 e faz `clflush` de todo buffer de DMA depois de escrever (`flush()`); o
  RIRB é invalidado antes da leitura. O comentário do arquivo registra que o Linux marca esse controlador "NS".
- **Escolha do pino** (`codec_setup()`): percorre os pinos digitais com saída, dispara o pin sense (`0x709`) e fica com
  o primeiro com monitor presente (bit 31) e ELD válida (bit 30); senão com monitor; senão o primeiro pino. O
  conversor é a primeira entrada da lista de conexões do pino. Liga DigEn como PCM, 2 canais, alocação de canais FL/FR
  (verbo ATI `0x771`).
- **ELD** (`read_eld()`): nome do monitor e número de descritores de áudio, só para o log e para
  `hdmi_audio_name()`. O formato não é negociado: sempre 48 kHz/16 bits/2 canais.
- **Buffers**: anel de 32768 quadros (0,68 s, BDL 4 × 8192), 50 ms à frente do DMA, stream tag 3.
- **Dados**: espelho do anel analógico (`hdmi_audio_mirror()`) quando há analógico; senão saída principal pedindo ao
  mixer (`hdmi_audio_service()`).

O controlador só entrega bytes ao codec. O endpoint AZ, o DTO de relógio de áudio, ACR (N/CTS) do HDMI e o SDP do DP
são programados pelo driver da GPU ([kernel/dev/amdgpu/audio.c](../../../kernel/dev/amdgpu/audio.c), `amdgpu_audio_on()`
e `amdgpu_audio_off()`); veja [amdgpu.md](amdgpu.md). Esse lado passou no teste de host `tools/amdgpu_hw_host.c`
(LPCM 2 canais do EDID real no endpoint 1; DTO0 = 4811400/240000, igual ao lido no hardware vivo pelo Linux,
segundo [gpu-amd.md](../../gpu-amd.md), F4b-8). O caminho completo, GPU + controlador + codec, não rodou.

## AC'97 — [kernel/dev/ac97.c](../../../kernel/dev/ac97.c)

Fallback para quando não há HD Audio: o primeiro dispositivo de classe 04/01 (o comentário cita o ICH 8086:2415).
Usa as portas de E/S NAM (BAR0, mixer do codec) e NABM (BAR1, bus master). `ac97_probe()` reseta o codec, põe Master,
Headphone e PCM Out em 0 dB, fixa 48 kHz se o codec tem VRA e monta uma BDL de 32 entradas × 2048 quadros (65536
quadros, 1,37 s) como anel. `ac97_service()` empurra o LVI para trás do índice atual a cada volta, então o DMA não
para, e reinicia a caixa se ela parar (DCH). Captura (`capture_open()`): seletor no microfone nos dois canais, +20 dB
de boost. Exige buffers abaixo de 4 GiB. O gancho de repouso (`ac97_pm`) está na tabela de Repouso abaixo.

Nenhum registro de execução: os scripts de QEMU do repositório usam HD Audio (`run.ps1`) ou nenhum áudio
(`tools/qemu-mac.sh`).

## ACP da AMD — [kernel/dev/acp.c](../../../kernel/dev/acp.c)

O co-processador de áudio do Raven (1022:15e2, revisão 0x00, ACP3x) só serve áudio por I2S ou microfone PDM quando
o firmware descreve um codec como filho do nó ACPI do ACP ou com um HID de máquina AMD (`AMDI0040`, `AMDI1019`,
`AMDI5682`, `AMDI1015`, `AMDI0030`). `acp_init()` acha o nó do ACP pelo `_ADR` debaixo da ponte certa, varre o
namespace com `aml_walk()` e:

- sem codec descrito: põe o ACP em **D3hot** pela capacidade de gerência de energia do PCI e registra um gancho que
  refaz o D3hot depois do S3;
- com codec descrito: deixa em D0 e escreve no log qual nó achou. **Não existe driver I2S/PDM**: nesse caso o ACP fica
  ligado e sem uso.

No PC alvo o nó `\_SB.PCI0.GP17.ACP` só tem `_ADR` (harness de host com o DSDT real, [plataforma-amd.md](../../plataforma-amd.md)).

## Mixer e interface com os apps — [kernel/dev/sound.c](../../../kernel/dev/sound.c)

### O que entra na mistura

`mix_block()` soma, em blocos de 32 quadros e inteiros de 32 bits:

- até **16 vozes** do sintetizador do sistema (`synth_note()`, `sound_click()`, `sound_alert()`,
  `sound_startup_chime()`): tabelas de onda em ponto fixo, envelope ADSR e filtros calculados por bloco;
- até **32 streams de apps** (`NSTREAMS`), cada um um anel de 0,5 s (`STREAM_CAP` = 24000 quadros) do processo dono,
  com ganho de 0 a 4× e pausa (`audio_stream_ctl()`), abaixáveis pelo `AudioDeviceDuck` de outro processo
  (`audio_duck()`);
- a fila de PCM avulso (`audio_play()`, até 32 buffers e ~20 s);
- o monitor do microfone, se ligado (`audio_set_input_monitor()`).

Depois aplica o ganho mestre com rampa (~5 ms, sem estalo) e um limitador suave acima de 0,75 da escala
(`soft_clip()`). A curva de volume (`vol_curve()`) é em dB: 100% = 0 dB, 50% = −18 dB, 1% ≈ −36 dB, 0 = mudo.

Volume por saída (`port_follow()`, chamado pelo `audio_poll()` com o HD Audio): como o macOS guarda um volume para os
alto-falantes e outro para os fones, a troca de saída pelo jack guarda o volume da saída que sai e devolve o da que
entra (na primeira vez a saída nova herda o volume atual). Passar por 0% muta ou desmuta o codec, como no
`audio_set_volume()`. O nome da entrada (`audio_input_name()`) também acompanha o jack; com um microfone USB ligado,
o nome novo do codec só aparece quando o USB sai. `audio_output_port()` / `audio_output_port_name()` expõem a saída
ativa; nenhum app ou painel chama essas funções ainda.

### Syscalls

A interface com o libSystem é a família `DEV_AUDIO_*` de [kernel/include/compat_gui.h](../../../kernel/include/compat_gui.h).
A maioria é atendida por `gamepad_syscall()` em [kernel/dev/gamepad.c](../../../kernel/dev/gamepad.c) (o roteamento
está em `kernel/compat/guisys.c`); não é um dispositivo de arquivo.

| Operação | Número | Faz |
|---|---|---|
| `DEV_AUDIO_PLAY` | 2 | Copia até 12000 quadros para a fila `audio_play()` (CoreHaptics) |
| `DEV_AUDIO_OPEN` | 5 | `audio_stream_open()`; `-EMFILE` com os 32 ocupados |
| `DEV_AUDIO_WRITE` | 6 | `audio_stream_write()`, até 12000 quadros por chamada; devolve os aceitos (0 = anel cheio) |
| `DEV_AUDIO_CLOSE` | 7 | Fecha o stream. A saída do processo fecha todos (`audio_stream_proc_exit()`) |
| `DEV_AUDIO_STATE` | 17 | Na fila, tocados, underruns, taxa 48000, 2 canais, volume, nome do dispositivo |
| `DEV_AUDIO_CTL` | 18 | Ganho, pausa, descartar |
| `DEV_AUDIO_INFO` | 19 | 1 se há saída de verdade (`audio_available()`) |
| `DEV_AUDIO_READ` | 21 | `audio_capture_read()`: até 12000 quadros da captura; 0 = sem entrada ou anel vazio |
| `DEV_AUDIO_SYSTEM` | 34 | Mistura final do sistema (ScreenCaptureKit), via `kernel/compat/sccapture.c` → `audio_system_read()` |
| `DEV_AUDIO_DUCK` | 35 | `audio_duck()` |

O app se ritma pelo `queued`/`played` do `DEV_AUDIO_STATE`, como faria pelo IOProc do HAL. Um anel vazio toca
silêncio e conta um underrun; o mixer não espera.

### Microfone e TCC

A captura chega por `snd_capture()` (codec HDA ou AC'97) ou `snd_capture_ext()` (microfone USB) e vai para um anel de
32768 quadros (~0,68 s) com ganho de entrada (`audio_set_input_volume()`). Quando um microfone USB está ligado
(`audio_input_attach()`), ele substitui a entrada do codec até sair (`audio_input_detach()`).

O portão de TCC (`kTCCServiceMicrophone`) está **no libSystem**, não no kernel: `AudioQueueNewInput` e o barramento de
entrada do `AudioUnitRender` em [userland/libsystem/coreaudio.c](../../../userland/libsystem/coreaudio.c) só chamam
`DEV_AUDIO_READ` se `cx_media_tcc()` devolver 1. O `DEV_AUDIO_READ` no kernel não confere permissão: um processo que
faça a syscall direto lê o microfone. Segundo [falta-compat.md](../../falta-compat.md) §3, o anel de captura não foi
exercitado em VM nem em hardware.

### Teclas de volume

`input_media_poll()` em [kernel/dev/input.c](../../../kernel/dev/input.c) trata `KEY_VOL_UP`/`KEY_VOL_DOWN` em passos de
6% e `KEY_MUTE` guardando o volume anterior. As teclas vêm das páginas HID Consumer
(`kernel/dev/hid_cc.c`, ver [entrada-e-usb.md](entrada-e-usb.md)) ou do PS/2 E0. `audio_set_volume()` muda o ganho
mestre do mixer; só a passagem por 0% chega ao hardware (`hda_set_mute()` desmuta/muta os amplificadores dos pinos e
DACs e o pino HDMI; `ac97_set_mute()` usa os bits de mudo de Master e Headphone). Não há controle de volume no
amplificador do codec.

## Áudio USB — [kernel/dev/uac.c](../../../kernel/dev/uac.c) e [kernel/dev/uac_core.c](../../../kernel/dev/uac_core.c)

`usb_uac_driver` está na lista fixa de drivers de classe de [kernel/dev/usb.c](../../../kernel/dev/usb.c). Ele
reivindica interfaces AudioStreaming (classe 1, subclasse 2) com endpoint isócrono, até 4 (`MAX_UAC`; um headset
ocupa duas, entrada e saída).

- `uac_probe()`: lê a versão (UAC 1.0 ou 2.0) e o id do relógio da AudioControl (`uac_parse_ac()`), e os formatos PCM
  Tipo I de cada alternate (`uac_parse_as()`).
- `uac_start()`: no UAC2 pede as faixas de taxa ao relógio (GET RANGE, `uac_parse_ranges()`); escolhe a alternate com
  `uac_score()`/`uac_pick_rate()` (48 kHz, 16 bits, até 2 canais); a saída só aceita 48 kHz. Fixa a taxa (UAC1 no
  endpoint, UAC2 no relógio), chama `usb_set_interface()` e `usb_iso_start()` (8 pacotes, 8 transferências) do
  [xHCI](entrada-e-usb.md).
- Entrada: cada pacote vira 48 kHz estéreo 16 bits com reamostragem linear (`uac_convert()`) e vai para
  `snd_capture_ext()`.
- Saída: `audio_usb_sink` copia a mistura final para um anel de 8192 quadros (~170 ms); cada intervalo leva
  taxa × duração quadros (`uac_frames_for()`) no formato do dispositivo (`uac_pack()`). Não usa o endpoint de
  feedback: o relógio do mixer e o do dispositivo podem escorregar; o anel absorve e, vazio, sai silêncio. Uma saída
  USB por vez.

O `uac_core.c` não depende do kernel. Teste de host: `bash tools/uac_core_test.sh` (o script compila com `gcc`); não está no
`tools/build.sh`. Recompilado com o clang do Xcode no macOS para esta página: `uac_core: ok`
(20 chamadas de `CHECK` em [tools/uac_core_test.c](../../../tools/uac_core_test.c)). O `uac.c` em si (isócrono com dispositivo)
não tem registro de execução, e o isócrono do xHCI só passou no teste de host `tools/usb_iso_host.c`.

## Repouso

| Driver | Gancho | s2idle (`state` 0) | S3 |
|---|---|---|---|
| `hda.c` | `hda_pm_register()` → `pm_register(&hda_pm)` | Muta e desmuta | Para o DMA de saída e entrada e o CORB; na volta refaz `probe_controller()` no mesmo dispositivo com os mesmos buffers e o espelho HDMI |
| `hda_hdmi.c` | Pelo gancho do `hda.c` | Muta | Refeito pelo `hda.c` quando é espelho. Quando é a saída principal, `hda_pm_resume()` só desmuta: o controlador HDMI não é refeito depois do S3 |
| `acp.c` | `pm_register(&acp_pm)` | — | Refaz o D3hot |
| `ac97.c` | `pm_register(&ac97_pm)` | Muta e desmuta | Para as caixas PCM Out e PCM In; na volta reseta o codec, refaz mixer, 48 kHz e as caixas com os mesmos buffers (anel zerado) e devolve o mudo de antes. Codec que não fica pronto: driver parado, com aviso |
| `uac.c` | Nenhum | — | — |

O ciclo de repouso inteiro está em [energia.md](energia.md). Nada disso rodou em hardware.

## Testes e evidências

| Teste | Onde roda | Resultado registrado |
|---|---|---|
| `tools/build-audiotest.ps1` (`userland/tests-audio/main.m`: CoreAudio, AudioUnit, AudioQueue, AVFoundation) | QEMU do Windows com `run.ps1` (`-device intel-hda -device hda-duplex`; `-WavOut` grava a saída) | 42/42 e WAV conferido no host, resultado antigo **não reexecutado** ([falta-compat.md](../../falta-compat.md) §3, [README](../../../README.md)) |
| `tools/uac_core_test.sh` | Host | `uac_core: ok` (rodado de novo para esta página no macOS) |
| `tools/hda_host.c` | Host, no `tools/build.sh` | `hda: ok (102 verificações)`: caminhos de saída e captura, stream, folga do anel e underrun, mudo, jacks (fone, microfone, desktop com linha e fone, sem detecção, boot plugado, volta do S3, pin sense mudo), nos modos CORB e imediato. A árvore do codec é montada à mão no estilo do ALC269, não é um dump |
| `tools/ac97_host.c` | Host, no `tools/build.sh` | `ac97: ok (29 verificações)`: mixer, caixas de DMA, folga, captura, mudo, s2idle e S3 |
| `tools/sound_host.c` | Host, no `tools/build.sh` | `sound: ok (35 verificações)`: curva e rampa do volume, streams, duck, limitador, captura, mistura do sistema, volume por saída e nome da entrada |
| Harness QEMU/TCG com `MOS_QEMU_EXTRA="-audiodev none,id=snd0 -device intel-hda -device hda-duplex,audiodev=snd0"` | QEMU do Mac, boot a frio | 14 dez. 2026: codec 1af4:0022, linha 0x03 -> DAC 0x02, captura 0x05 -> ADC 0x04, DMA de saída e de entrada andando. Sem jacks: o codec do QEMU não anuncia detecção de presença |
| `tools/amdgpu_hw_host.c` (lado GPU do HDMI) | Host, no `tools/build.sh` | Ver [amdgpu.md](amdgpu.md) |
| `tools/audiodec_test.c`, `tools/midia_audio_test.sh` | Host | Decodificadores do libSystem (MP3, ALAC, AAC, Opus), não drivers: [falta-compat.md](../../falta-compat.md), [midia-licencas.md](../../midia-licencas.md) |

O `tools/qemu-mac.sh` não liga dispositivo de áudio: no QEMU do Mac o log mostra `Áudio: nenhum dispositivo de saída
encontrado` e os streams andam no relógio.

## O que não existe

- Interrupções de áudio (tudo por consulta no laço do desktop).
- Taxas e formatos além de 48 kHz/16 bits/estéreo no hardware; multicanal, passthrough comprimido no HDMI.
- Troca pelos jacks medida num codec de verdade (só no codec emulado do teste de host) e troca de saída no HDMI.
- A saída ativa nos Ajustes ou no CoreAudio dos apps (a função do kernel existe, ninguém chama).
- Mais de um controlador analógico ou mais de um codec ativo.
- Driver I2S/PDM para o ACP.
- Endpoint de feedback no UAC; mais de uma saída USB ao mesmo tempo.
- Volume no amplificador do codec (o volume é só digital, no mixer).
