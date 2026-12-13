# Rodar no QEMU

O mOS dá boot no QEMU com o firmware UEFI do edk2 (OVMF), na máquina `q35`. Cada sistema tem o seu script de partida:

| Sistema | Script |
|---|---|
| macOS | [tools/qemu-mac.sh](../../../tools/qemu-mac.sh) |
| Windows | [run.ps1](../../../run.ps1), mais [tools/qemu-test.ps1](../../../tools/qemu-test.ps1) e [tools/qmp-passos.ps1](../../../tools/qmp-passos.ps1) para automação |
| Linux | nenhum: só o comando registrado em [docs/staging-linux.md](../../staging-linux.md) ([primeiros-passos.md](primeiros-passos.md#abrir-no-qemu)) |

## macOS: `tools/qemu-mac.sh`

```
tools/qemu-mac.sh [--compat] [--img X] [--apps X] [--smp N] [--mem MiB] [--sem-janela]
```

| Opção | Padrão | Efeito |
|---|---|---|
| `--img X` | `build/mOS.img` | imagem de boot (IDE, índice 0) |
| `--apps X` | `build/apps.img` | disco de apps em NVMe, se o arquivo existir |
| `--smp N` | `hw.perflevel0.physicalcpu`, limitado a 2..8 | núcleos |
| `--mem MiB` | 4096 | memória |
| `--compat` | desligado | `-cpu max` (AVX, AVX2, AVX-512) no lugar de `Nehalem-v2,+fsgsbase,-spec-ctrl`, para apps que usam AVX sem olhar o CPUID. Mais lento |
| `--sem-janela` | janela Cocoa | `-display none` |

O comando que o script executa (`exec`, o processo vira o QEMU):

```bash
qemu-system-x86_64 -name mOS -machine q35 -accel tcg,thread=multi,tb-size=2048 -cpu "$CPU" -smp "$SMP" -m "$MEM" \
    -drive "if=pflash,format=raw,readonly=on,file=$CODE" -drive "if=pflash,format=raw,file=$VARS" \
    -drive "file=$IMG,format=raw,if=ide,index=0" "${EXTRA[@]}" \
    -vga std "${DISPLAY_ARGS[@]}" -device qemu-xhci -device usb-tablet -device usb-kbd -nic user,model=e1000 \
    -serial "file:${IMG%.img}.serial.log" -no-reboot
```

### Arquivos e dispositivos

- **Firmware de código:** `$(brew --prefix)/share/qemu/edk2-x86_64-code.fd`, somente leitura.
- **Variáveis da UEFI:** `<img sem .img>.vars.fd`, copiado de `edk2-i386-vars.fd` na primeira vez. Para `build/mOS.img`, é `build/mOS.vars.fd`. Apagar esse arquivo zera a NVRAM.
- **Log serial:** `<img sem .img>.serial.log`. Para `build/mOS.img`, é `build/mOS.serial.log`.
- **Mouse:** `usb-tablet`, absoluto. O cursor do mOS segue a posição do host sem aceleração.
- **Teclado:** `usb-kbd`.
- **Rede:** e1000 com NAT do QEMU (`-nic user`).
- **Sem `-snapshot`:** o que a VM grava no disco fica na imagem. Para voltar ao estado do build, rode o build de novo ou guarde uma cópia da imagem.
- **`-no-reboot`:** um reset ou triple fault fecha o QEMU em vez de reiniciar.
- **`MOS_QEMU_EXTRA`:** argumentos a mais, lidos com `read -r -a`, ou seja, separados por espaço. O próprio script dá o exemplo `-monitor unix:/tmp/m.sock,server,nowait` para `screendump`.

### Desempenho no TCG

O Mac não tem KVM: o QEMU emula a CPU x86_64 pelo TCG. O comentário do script registra uma medição (commit 657e3b07, 2026-11-22, Mac M-series, 4 núcleos):

| CPU | desktop pronto | autoteste | resultado |
|---|---|---|---|
| `Nehalem-v2,+fsgsbase` | 1,35 s | 58 s | 443 ok |
| `-cpu max` | 4,5 s | 79 s | 443 ok |

O motivo, segundo o mesmo comentário: sem AVX, o kernel salva a FPU com FXSAVE em vez de XSAVE a cada interrupção, e nada roda AVX emulado.

## Disco de apps

Os apps de terceiros não entram no `mOS.img`. O [tools/build-apps-img.sh](../../../tools/build-apps-img.sh) `[--out build]` monta um segundo disco:

1. confere que existe `build/esp` (saída do `build.sh`) e compila o `mkimg` se faltar;
2. baixa os apps com [tools/stage-apps-oficiais.sh](../../../tools/stage-apps-oficiais.sh) para `build/apps-dl`;
3. confere com `verificar-imagem-apps.py --apps`;
4. grava com `mkimg --dados MOS-APPS`.

Dentro do mOS, o disco aparece em `/Volumes/MOS-APPS/Aplicativos`. O `qemu-mac.sh` liga o `build/apps.img` sozinho, se existir, com:

```
-drive file=build/apps.img,format=raw,if=none,id=apps -device nvme,drive=apps,serial=apps
```

O kernel enxerga NVMe, SATA e USB; virtio não. Em [docs/disco-de-apps.md](../../disco-de-apps.md), o sistema tem ~190 MB, a imagem ~240 MiB e os apps ~6,7 GB.

## Imagem de teste sem o assistente

A imagem do `build.sh` abre o assistente de idioma e teclado no boot. Para testes e capturas de tela, o kernel tem um atalho ([kernel/ui/setup.c](../../../kernel/ui/setup.c), linha 889). Se o sistema está no live efêmero e existe `/Sistema/Biblioteca/Preferencias/com.mos.teste.sem-assistente`, o assistente é pulado e a sessão abre no Visitante. O serial então registra:

```
setup: imagem de teste: assistente pulado, sessão do Visitante
```

O marcador entra por `mkimg --test-overlay <dir>`, como faz o [tools/stage-image.sh](../../../tools/stage-image.sh) (linhas 275-311). O `mkimg` recusa `Preferencias` no staging normal (o payload de release não pode ter preferências). O overlay de teste fica fora do payload e do manifesto.

Receita para o Mac, montada com as linhas do `stage-image.sh` e do `build.sh`. **Não foi executada nesta documentação.** Ela usa a `build/esp` de um build completo e não altera `build/`:

```bash
T=/tmp/mos-teste                                   # qualquer pasta fora de build/
mkdir -p "$T/overlay-teste/mOS/Sistema/Biblioteca/Preferencias"
printf '%s\n' 'imagem de teste: o live abre na sessao do Visitante, sem o assistente' \
    > "$T/overlay-teste/mOS/Sistema/Biblioteca/Preferencias/com.mos.teste.sem-assistente"
MIB=$(( ( $(du -smc build/esp root-live | tail -1 | cut -f1) * 5 / 4 + 15 ) / 16 * 16 ))   # a conta do build.sh
[ "$MIB" -lt 128 ] && MIB=128
build/mkimg "$T/mOS.img" build/esp "$MIB" --live-overlay root-live --test-overlay "$T/overlay-teste" \
    --key tools/chave-atualizacao.semente
tools/qemu-mac.sh --img "$T/mOS.img"               # serial em $T/mOS.serial.log, NVRAM em $T/mOS.vars.fd
```

Para também rodar o autoteste nessa imagem, veja [testes.md](testes.md#autoteste-na-vm).

## Controlar a VM por QMP (macOS e Linux)

O QMP é o protocolo JSON de controle do QEMU. Os scripts do Windows já o usam:

- o `run.ps1 -Headless` abre `-qmp tcp:127.0.0.1:<porta>,server,nowait`;
- o `qemu-test.ps1` manda os passos.

No Mac, ligue o QMP num socket Unix com `MOS_QEMU_EXTRA`. Os comandos JSON abaixo são os mesmos que o [tools/qemu-test.ps1](../../../tools/qemu-test.ps1) envia, linha por linha do script. O `qemu-test.ps1` roda no Windows com mouse PS/2 relativo, mas o Mac tem `usb-tablet`, e por isso aqui o movimento é absoluto (o passo `amove` do script).

### Subir com QMP

```bash
MOS_QEMU_EXTRA="-qmp unix:/tmp/mos-qmp.sock,server,nowait" tools/qemu-mac.sh --img /tmp/mos-teste/mOS.img --sem-janela &
```

- `--sem-janela` é opcional: o `screendump` funciona com e sem janela, porque lê o quadro da `-vga std`.
- O QMP atende **um cliente por vez**, como diz o [tools/qmp-passos.ps1](../../../tools/qmp-passos.ps1). Mantenha uma conexão aberta ou feche antes de abrir outra.
- Com o QMP no lugar de `-monitor`, não há monitor HMP.

### Sequência de comandos

Cada comando é uma linha JSON. O QEMU responde `{"return": ...}` e pode intercalar eventos assíncronos (`{"event": ...}`). Ignore os eventos e espere o `return` ou o `error`.

1. Logo depois de conectar: `{"execute":"qmp_capabilities"}`.
2. Captura de tela, em PNG (QEMU 7.1 ou mais novo; o do Homebrew em 2026-12-13 é o 11.1.3, ligado à libpng):

   ```json
   {"execute":"screendump","arguments":{"filename":"/tmp/mos-teste/tela.png","format":"png"}}
   ```

   O caminho é o do host, absoluto. Com mais de uma saída de vídeo, o `qemu-test.ps1` passa também `"device":"vga0","head":N`.
3. Mover o mouse, em coordenadas absolutas. O tablet vai de 0 a 32767 em cada eixo. A conversão do `qemu-test.ps1` é `ax = min(32767, x * 32767 / (largura - 1))` (o mesmo para y, com a altura):

   ```json
   {"execute":"input-send-event","arguments":{"events":[{"type":"abs","data":{"axis":"x","value":16383}},{"type":"abs","data":{"axis":"y","value":16383}}]}}
   ```

4. Clicar: botão abaixado, ~60 ms, botão solto. Os botões são `left`, `right`, `wheel-up` e `wheel-down`. A rolagem é um par baixa/solta de `wheel-*` por passo.

   ```json
   {"execute":"input-send-event","arguments":{"events":[{"type":"btn","data":{"down":true,"button":"left"}}]}}
   {"execute":"input-send-event","arguments":{"events":[{"type":"btn","data":{"down":false,"button":"left"}}]}}
   ```

5. Tecla ou combinação (qcodes do QEMU, separados como lista):

   ```json
   {"execute":"send-key","arguments":{"keys":[{"type":"qcode","data":"meta_l"},{"type":"qcode","data":"q"}]}}
   ```

6. Segurar e soltar uma tecla (o `kdown`/`kup` do `qemu-test.ps1`; por exemplo, `meta_l` segurado para ⌘Tab):

   ```json
   {"execute":"input-send-event","arguments":{"events":[{"type":"key","data":{"down":true,"key":{"type":"qcode","data":"meta_l"}}}]}}
   ```

7. Encerrar: `{"execute":"quit"}`.

### Digitar texto (teclado ABNT2)

O teclado padrão do mOS é ABNT2, e o qcode é a posição da tecla, não o caractere. O passo `type:` do `qemu-test.ps1` digita uma letra por vez, com 40 ms entre elas:

- as letras minúsculas e os dígitos são o próprio qcode;
- a maiúscula vira `shift` + a letra minúscula;
- o resto segue esta tabela (copiada do script):

| Caractere | qcodes | Caractere | qcodes |
|---|---|---|---|
| espaço | `spc` | `!` | `shift`+`1` |
| `.` | `dot` | `@` | `shift`+`2` |
| `,` | `comma` | `#` | `shift`+`3` |
| `/` | `ro` | `$` | `shift`+`4` |
| `?` | `shift`+`ro` | `%` | `shift`+`5` |
| `-` | `minus` | `&` | `shift`+`7` |
| `_` | `shift`+`minus` | `*` | `shift`+`8` |
| `=` | `equal` | `(` | `shift`+`9` |
| `+` | `shift`+`equal` | `)` | `shift`+`0` |
| `:` | `shift`+`slash` | `[` | `bracket_right` |
| `;` | `slash` | `]` | `backslash` |
| `>` | `shift`+`dot` | `{` | `shift`+`bracket_right` |
| `<` | `shift`+`comma` | `}` | `shift`+`backslash` |
| `\` | `less` | `'` | `grave_accent` |
| `\|` | `shift`+`less` | `"` | `shift`+`grave_accent` |

Num teclado US (escolhido no assistente), a tabela é outra: `/` é `slash` e `;` é `semicolon`.

### Quando capturar

- **Desktop no ar.** Espere a linha `Desktop pronto em <N> ms` no serial (`<img>.serial.log`) antes da primeira captura. Na imagem de teste, ela vem depois de `setup: imagem de teste: assistente pulado, sessão do Visitante`.
- **Resolução.** O kernel pede ao GOP, nesta ordem: 1440×900, 1680×1050, 1280×800, 1920×1080, 1920×1200, 1366×768, 1280×1024 e 1024×768 ([kernel/boot/efi_main.c](../../../kernel/boot/efi_main.c)). Fica a primeira que o firmware oferecer. Leia a largura e a altura do PNG da primeira captura (bytes 16 a 23 do arquivo, cabeçalho IHDR, big-endian) e use esses valores na conversão do mouse.
- **Depois de um clique.** O `qemu-test.ps1` espera com `wait:<ms>`; não há sinal no serial para "a janela terminou de desenhar".

### Exemplo em Python

Este exemplo implementa os passos acima com a biblioteca padrão, sem pacotes extras. **Não foi executado nesta documentação**, porque o QEMU não podia ser rodado durante a escrita.

```python
import json, socket, struct, time

class QMP:
    def __init__(self, caminho):
        self.s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.s.connect(caminho)
        self.f = self.s.makefile('rwb')
        self.f.readline()                      # saudação {"QMP": ...}
        self.cmd('qmp_capabilities')

    def cmd(self, execute, **args):
        msg = {'execute': execute}
        if args:
            msg['arguments'] = args
        self.f.write((json.dumps(msg) + '\n').encode()); self.f.flush()
        while True:
            r = json.loads(self.f.readline())
            if 'return' in r or 'error' in r:
                return r                       # eventos ({"event": ...}) são ignorados

    def tela(self, png):
        self.cmd('screendump', filename=png, format='png')
        with open(png, 'rb') as f:
            self.w, self.h = struct.unpack('>II', f.read(24)[16:24])

    def mover(self, x, y):
        ax = min(32767, x * 32767 // (self.w - 1)); ay = min(32767, y * 32767 // (self.h - 1))
        self.cmd('input-send-event', events=[{'type': 'abs', 'data': {'axis': 'x', 'value': ax}},
                                             {'type': 'abs', 'data': {'axis': 'y', 'value': ay}}])

    def clicar(self, botao='left'):
        for down in (True, False):
            self.cmd('input-send-event', events=[{'type': 'btn', 'data': {'down': down, 'button': botao}}])
            time.sleep(0.06)

    def teclas(self, *qcodes):
        self.cmd('send-key', keys=[{'type': 'qcode', 'data': q} for q in qcodes])

q = QMP('/tmp/mos-qmp.sock')
q.tela('/tmp/mos-teste/01-desktop.png')       # mede w e h
q.mover(720, 450); q.clicar(); time.sleep(2)
q.tela('/tmp/mos-teste/02-depois-do-clique.png')
```

## Windows: `run.ps1`

```
.\run.ps1 [-Headless] [-Memory 1024] [-Image build/mOS.img] [-Port 4444] [-Serial build/serial-test.log]
          [-ExtraDisk <arq>] [-Persist] [-UsbInput] [-NvmeDisk <arq>] [-BootNvme] [-BootUsb] [-WavOut <arq>]
          [-NoNet] [-Cpus 4] [-Vga std] [-Monitores 1] [-Accel <acelerador>]
```

- **Base:** `-machine q35 -cpu max`, o firmware `share\edk2-x86_64-code.fd` só como pflash de código (sem arquivo de variáveis), `intel-hda`, `qemu-xhci`, e1000 e `-no-reboot`.
- **`-Headless`:** acrescenta `-display none -qmp tcp:127.0.0.1:<Port>,server,nowait -serial file:<Serial>` e `-snapshot`. O `-snapshot` sai se você passar `-Persist`.
- **Com janela:** `-display sdl`, serial em `build/serial.log` e áudio `dsound`.
- **`-Accel whpx`** (ou `MOS_QEMU_ACCEL=whpx`): usa o hipervisor do Windows e troca a CPU por `max,-vmx,-svm,-avx,-avx2,-fma,-f16c,-avx512f`. O comentário do script explica os motivos: sem VMX/SVM porque o OVMF dá #GP no WHPX, e sem AVX porque o estado do XSAVE não vem.
- **`-UsbInput`:** acrescenta `usb-kbd`, `usb-mouse`, `usb-tablet` e um `usb-storage` de 16 MiB (`build\usb-stick.img`). Sem ele, o mouse é o PS/2 relativo.
- **`-NoNet`:** troca a e1000 por `-nic none`, e o Wi-Fi simulado das imagens `-Tests` vira a interface ativa.
- **`-Vga virtio`:** usa `virtio-vga`, e com `-Monitores N` dá N saídas.
- **`MOS_QEMU_LOG=<arquivo>`:** acrescenta `-d cpu_reset,guest_errors -D <arquivo>`. Com `-no-reboot`, é o que mostra onde foi um triple fault.

### `tools/qemu-test.ps1`: passos automáticos

```powershell
.\tools\qemu-test.ps1 -Steps 'wait:6000;shot:screen' [-Memory] [-KeepRunning] [-OutDir build] [-Port 0] [-Persist]
                      [-NvmeDisk] [-ExtraDisk] [-BootNvme] [-UsbInput] [-BootUsb] [-NoNet] [-Vga] [-Monitores]
```

- Sobe o `run.ps1 -Headless`. Com `-Port 0`, escolhe uma porta livre.
- Executa os passos separados por `;` e grava as capturas em `<OutDir>\shots\<nome>.png`.
- No fim, manda `quit` (a menos que haja `-KeepRunning`) e mostra as últimas 60 linhas do serial.

| Passo | Efeito |
|---|---|
| `wait:<ms>` | espera |
| `shot:<nome>` | `screendump` em PNG |
| `shothead:<head>,<nome>` | captura de uma saída (`device vga0`) |
| `home` | leva o cursor ao canto (0,0) |
| `move:<x>,<y>` | posição pelo mouse PS/2 relativo: vai ao canto e anda compensando a aceleração do mOS (deslocamentos com \|d\| > 6 valem 1,5×) |
| `amove:<x>,<y>`, `amovew:<w>,<h>` | posição absoluta pelo tablet (exige `-UsbInput`); `amovew` muda a tela de referência (padrão 1440×900) |
| `rel:<dx>,<dy>` | movimento relativo em passos pequenos, sem aceleração, mantendo o hover |
| `click`, `rclick`, `down`, `up`, `drag:<dx>,<dy>` | botões |
| `scroll:<n>` | roda (n < 0 sobe) |
| `key:<qcode>[+<qcode>...]` | combinação por `send-key` |
| `kdown:<qcode>`, `kup:<qcode>` | segura e solta |
| `type:<texto>` | digita no mapa ABNT2 acima |

### `tools/qmp-passos.ps1`: passos numa VM que já está rodando

```powershell
.\tools\qmp-passos.ps1 -Port 5917 -Passos "move:1070,719;click;wait:3000;shot:depois"   # exemplo do topo do script
```

- Usa a mesma linguagem, mais `dclick`.
- Não tem `amove`, `shothead`, `home` nem `drag`.
- Grava em `<OutDir>\shots\<nome>.png` (padrão de `-OutDir`: `build-vscode`), e cada `shot` chama [tools/analisa-tela.ps1](../../../tools/analisa-tela.ps1).
