# Harness de testes para agentes (mosctl)

O `tools/qmp-passos.py` move o mouse e tira capturas pelo QMP, mas quem o usa trabalha às cegas: precisa de uma captura
para achar cada botão e só pode esperar um tempo fixo. O **mosctl** dá a um agente (ou a um script) a visão que o window
server tem: a lista de janelas com id, app, título, quadro e foco. Com ela, o agente abre apps por nome, clica em
coordenadas relativas ao conteúdo de uma janela e espera uma janela aparecer ou sumir.

Fases prontas: 1 (canal de controle e `mosctl.py`), 2 (snapshot do desktop pronto, boot em ~1 s), 3 (servidor MCP e a
skill `mos-vm`) e 4 (árvore de controles `ax`, `tocar` por rótulo e smoke test dos apps do sistema).

## Peças

| Lado | Arquivo | O que faz |
|---|---|---|
| mOS | `kernel/ui/mosctl.c` | lê comandos de linha na COM2 e responde uma linha JSON por comando; avisa quando janelas abrem, fecham, mudam de título ou de foco |
| mOS | `kernel/dev/serial.c` | `serial2_init/getc/putc`: COM2 por sondagem, sem IRQ |
| host | `tools/mosctl.py` | monta a imagem de teste, sobe a VM, fala com o canal e com o QMP (capturas), lê o serial |
| host | `tools/mosctl_mcp.py`, `.mcp.json` | servidor MCP `mos-harness` (stdio): as mesmas operações como ferramentas `mos_*` |
| host | `.claude/skills/mos-vm/` | skill com o fluxo e os cuidados, para os agentes acharem o harness sozinhos |
| host | `tools/qemu-mac.sh` | opções `--ctl SOCK` (COM2 num socket unix), `--qmp SOCK`, `--snapshot` e `--log ARQ` |

O canal roda no laço do desktop (`desktop_run`), no mesmo fio do window server, por isso não precisa de trava. A entrada
sintética entra na mesma fila do teclado e do mouse (`input_push`), em eventos com hora marcada: um clique é mover,
apertar e soltar em quadros diferentes, como um mouse de verdade.

## Segurança

O canal controla a sessão inteira. Ele só liga quando as duas condições valem:

1. existe o arquivo `/Sistema/Biblioteca/Preferencias/com.mos.teste.mosctl`. Esse arquivo só chega pelo overlay de teste
   do `mkimg` (`--test-overlay`), e o `mkimg` recusa `Sistema/Biblioteca/Preferencias` no payload. O build de release não
   passa overlay de teste;
2. existe uma COM2 (`inb(0x2FD) != 0xFF`).

Sem isso, `mosctl_init` volta sem fazer nada, e `mosctl_poll` custa um `if` por giro do laço.

## Uso

```bash
tools/build-mac.sh                       # ou --out build/frentes/<frente>
```

```bash
tools/mosctl.py preparar                 # build/harness/mOS.img, uma vez por build (--out <pasta do build>)
```

```bash
tools/mosctl.py snapshot                 # uma vez por imagem: boot, espera o desktop acalmar, savevm (~25 s)
```

```bash
tools/mosctl.py boot                     # do snapshot em ~1 s (sem ele, boot do zero); --janela mostra a tela
```

```bash
tools/mosctl.py janelas
```

```bash
tools/mosctl.py abrir Calculadora && tools/mosctl.py esperar --app Calculadora
```

```bash
tools/mosctl.py captura build/harness/calc.png --janela 7
```

```bash
tools/mosctl.py parar
```

Cada VM tem nome (`--nome N` em qualquer posição, ou `MOS_HARNESS_NOME`) e pasta própria em `build/harness/<nome>/`:
`ctl.sock`, `qmp.sock`, `pid`, `serial.log` e `qemu.log`. Nada grava na imagem, e várias sessões podem subir VMs da mesma
imagem ao mesmo tempo, cada uma com o seu nome. **Use um nome seu** (o da sua frente): o `padrao` é de todo mundo.

### Snapshot do desktop pronto

O `snapshot` sobe a imagem sobre arquivos qcow2 em `build/harness/snapshot/` (`desktop.qcow2` por cima do `mOS.img`,
`vars.qcow2` da UEFI e `apps.qcow2` por cima do disco de apps), espera a lista de janelas ficar parada por `--calmo`
segundos (padrão 6), roda `savevm desktop` e desliga. O `savevm` exige todos os discos graváveis em qcow2; por isso o
`qemu-mac.sh` trata como qcow2 todo disco e `--vars` terminado em `.qcow2`.

O `boot` usa o snapshot quando ele casa com a imagem e com o disco de apps (caminho, tamanho e data, em `info.json`).
Ele clona os três arquivos para a pasta da VM com `cp -c` (APFS: cópia por referência, instantânea), sobe com
`--loadvm desktop` e grava só na cópia. O `parar` apaga as cópias. `--frio` força o boot do zero. O `preparar` apaga o
snapshot, porque a imagem mudou. O snapshot guarda `--smp` e `--mem` da hora em que foi feito, e o `boot` usa os
mesmos.

O estado salvo é o da hora do snapshot: as janelas abertas (ex.: a "Status" do `statusbar-demo`, que fica listada em
`info.json`), o relógio do convidado e a rede. Um teste que depende da hora certa ou de uma conexão já aberta precisa do
boot do zero.

Toda saída é uma linha JSON. O código de saída é 1 quando o mOS responde `"ok": false` ou quando o tempo de `esperar`
acaba.

### Comandos do mOS

Qualquer comando que não é do harness vai direto para o mOS (`tools/mosctl.py ajuda` mostra a lista).

| Comando | Resposta |
|---|---|
| `ping` | `ms` desde o boot |
| `estado` | tamanho da tela, mouse, janela com foco, app ativo, número de janelas, entrada ainda na fila |
| `janelas` | do topo para o fundo: `id`, `app`, `exec`, `titulo`, `quadro` e `conteudo` (`x y w h` em pixels de tela), `foco`, `visivel`, `minimizada`, `tela_cheia`, `nivel`, `aba_oculta` |
| `apps` | o registro de apps (`apps_get`): `exec`, `nome`, `rodando`, `janelas`. As janelas de um app do macOS aparecem com `exec` `macapp` |
| `abrir <exec\|nome\|caminho\|url>` | abre pelo registro (`app_launch`); um caminho ou URL vai pelo Launch Services (`ls_open`) |
| `abrir --env K=V [--env K=V ...] <caminho>` | idem, com variáveis de ambiente para o processo lançado de dentro do caminho (`.app` ou executável): vão na frente do ambiente padrão do `macho.c`, valem uma vez e por 60 s, e os helpers herdam pelo ambiente do pai. Sem espaços no valor; até 16 e 2 KiB. No MCP, `mos_abrir(app, env=[...])` |
| `sair <app\|id>`, `forcar-sair <app\|id>` | `app_quit`, `app_force_quit`; com o id de uma janela, o app dela (um app do macOS tem um app próprio por processo, com exec `macapp`, e é assim que se fecha) |
| `listar <pasta>` | entradas da pasta (`nome`, `pasta`); as de `/Volumes` são lidas sob demanda (`vfs_ensure`) |
| `fechar <id>`, `focar <id>` | `wm_close`, `wm_focus` (e traz o app para a frente) |
| `mover <id> <x> <y>` | mouse até o ponto |
| `clicar <id> <x> <y> [direito\|duplo]` | clique; a resposta traz o ponto em coordenadas de tela |
| `arrastar <id> <x1> <y1> <x2> <y2>` | aperta, move em 10 passos e solta |
| `rolar <id> <x> <y> <n>` | roda do mouse no ponto (`dz = n`) |
| `tecla <combo>` | ex.: `cmd+q`, `cmd+shift+n`, `ret`, `esc`, `tab`, `bs`, `cima`, `f3`, `a` |
| `texto <utf-8>` | digita cada caractere pelo código Unicode, sem passar pelo leiaute do teclado (`ç` e acentos saem certos) |
| `ocioso` | `true` quando toda a entrada enfileirada já foi entregue e passaram 80 ms (alguns quadros) desde o último evento, para a captura já mostrar o efeito |
| `ax <id>` | árvore de controles da janela, lida numa pintura: `controles` (id do widget, x, y, w, h e o texto desenhado dentro) e `textos` soltos com a posição, no mesmo espaço do `clicar` |

Nas coordenadas, `id` 0 quer dizer tela inteira. Com o id de uma janela, `x` e `y` são relativos ao canto superior
esquerdo do retângulo `conteudo` dela (o `wm_content_rect`). Numa janela com barra de ferramentas unificada (a
Calculadora, por exemplo) o conteúdo começa no topo do quadro; o `ax` já devolve os controles nesse espaço.

**Como o `ax` lê os controles.** Os widgets do mOS são de modo imediato: não existe árvore guardada. O `ax` aponta
`g_ax_surf` para a superfície da janela e pede uma pintura. Durante ela, `text_draw_n` (`kernel/gfx/font.c`) anota cada
texto e `behave` (`kernel/ui/widgets.c`) anota cada controle clicável. A resposta sai no laço seguinte. Fora do comando,
o ponteiro é nulo e o custo nos dois ganchos é uma comparação. O texto que cai dentro de um controle vira o rótulo dele.
Controles desabilitados não passam pelo `behave` e não aparecem. Apps do macOS (Mach-O) desenham pelo libSystem, não
pelo `ui_t`: deles o `ax` só pega o texto que chega ao `text_draw_n` do kernel.

### Comandos do harness

| Comando | O que faz |
|---|---|
| `esperar [--app A] [--titulo T] [--sumir] [--timeout S]` | repete `janelas` a cada 50 ms até uma janela bater (app ou exec igual, título contendo T) ou, com `--sumir`, até nenhuma bater |
| `captura ARQ.png [--janela ID] [--espera MS]` | espera a entrada esvaziar, faz `screendump` pelo QMP e grava PNG; com `--janela`, recorta o quadro dela. Apps SwiftUI pintam num timer de 16 ms depois do evento e no TCG a troca pode levar 1 a 4 s: use `--espera` ou confira pelo `ax` |
| `serial [-n N] [--grep RE]` | o fim do log serial da VM (procure `appguard:`, `pânico`, `SIGSEGV`) |
| `tocar <id> <texto> [--direito\|--duplo]` | faz o `ax` e clica no centro do controle cujo rótulo é o texto (igual primeiro, depois contendo; sem controle, um texto solto) |
| `smoke [--apps a,b] [--pular a,b] [--timeout S] [--capturas DIR]` | abre cada app do registro que não está rodando, espera a janela nova, faz o `ax`, procura `appguard`/pânico/`SIGSEGV` no serial que entrou nesse intervalo e fecha (força se precisar). Uma linha por app no stderr; no fim, o placar |
| `smoke --terceiros [PASTA] ...` | o mesmo para cada `.app` da pasta (padrão `/Volumes/MOS-APPS/Aplicativos`): abre pelo Launch Services, espera qualquer janela nova (timeout padrão 120 s), guarda também as linhas de `dyld`/símbolo do serial e fecha pela janela |
| `roteiro ARQ` | um passo por linha (comandos do mOS e do harness, `dormir <ms>`, `ocioso`); para no primeiro que falha |
| `enviar LOCAL /CAMINHO` | manda um arquivo do host para a VM de pé, sem reboot: grava no disco de troca (`drop.raw`, NVMe só leitura, ignorado pelo `savevm`) e o mOS lê, confere o FNV-1a e grava com `vfs_write_file`. Sem o disco, cai para a COM2 em base64 (~110 KiB/s) |
| `recarregar [--build CMD] [--enviar L:/R ...] [--app A] [--captura PNG] [--kernel]` | um ciclo de hot reload: roda o build do host, manda os arquivos, fecha a janela do app (a da última recarga, ou a do exec/nome), abre de novo, espera a janela nova e captura. `--kernel`: `build-rapido.sh` na `build/frentes/<nome>` e boot a frio, porque o kernel não troca a quente |
| `vigiar --fontes P [--fontes P ...] [mesmas opções]` | observa arquivos e pastas (mtime a cada 0,3 s) e roda um `recarregar` a cada mudança, uma linha JSON por ciclo, até Ctrl-C. Mudou algo em `kernel/`: o ciclo vai com `--kernel` sozinho |

### Hot reload

O caminho normal de uma mudança em app ou framework é editar, compilar só o que mudou e mandar o binário para a VM
que já está de pé:

```bash
tools/mosctl.py --nome minha-frente vigiar --fontes userland/apps/meuapp \
  --build 'make -C userland/apps/meuapp' \
  --enviar build/meuapp/MeuApp:/Aplicativos/MeuApp.app/Contents/MacOS/MeuApp \
  --app /Aplicativos/MeuApp.app --captura /tmp/meuapp.png
```

No MCP: `mos_enviar` e `mos_recarregar` (o `vigiar` é um laço e fica só na linha de comando).

### Imagem e snapshot por frente

Cada `--nome` tem a sua imagem (`build/harness/_img/<nome>/mOS.img`) e o seu snapshot ao lado. Uma sessão que roda
`preparar` não apaga mais o snapshot de outra. O `tools/build-rapido.sh --out build/frentes/<frente>` já chama o
`preparar --nome <frente>` (o nome vem da pasta, ou de `MOS_HARNESS_NOME`); depois, `snapshot` e `boot` com o mesmo nome.

### O hook que obriga o harness

O `.claude/settings.json` do projeto liga o `tools/hooks/harness-guard.py` antes de todo comando Bash das sessões do
Claude Code. Ele recusa, com o caminho certo na mensagem:

- QEMU direto (`qemu-system-*`, `tools/qemu-mac.sh`, `run.ps1`): use `mosctl.py boot`. Escape para depurar o próprio
  harness: `MOS_HARNESS_LIVRE=1` no comando.
- `qmp-passos.py` e `abrir-app-vm.sh`: substituídos pelo `mosctl.py`.
- Build completo (`tools/build-mac.sh`, `tools/build.sh`, `build.ps1`) sem `MOS_BUILD_COMPLETO=1` no comando: o recado
  aponta o `build-rapido.sh` e o `recarregar`. Com a variável, passa, desde que nenhum outro build completo esteja
  rodando na máquina; havendo um, recusa sempre e mostra o pid.

O hook olha só o programa de cada comando simples e pula o corpo dos heredocs: `grep ... tools/qemu-mac.sh`,
`cat tools/build.sh` e `git add` passam. Os casos ficam em `tools/hooks/harness_guard_test.sh`.

### Exemplo de roteiro

```
abrir Calculadora
esperar --app Calculadora --timeout 20
captura build/harness/calc-antes.png
tecla cmd+q
esperar --app Calculadora --sumir
```

Para clicar num botão, o agente lê o `conteudo` da janela em `janelas`, tira uma captura recortada com `--janela` e
clica com o mesmo id: a coordenada na captura recortada menos a altura da barra de título (`conteudo.y - quadro.y`) é a
coordenada do `clicar`.

### Pelo MCP (fase 3)

O `.mcp.json` do projeto registra o servidor `mos-harness` (`python3 tools/mosctl_mcp.py`). Na primeira vez, o Claude
Code pede para aprovar o servidor do projeto; depois disso, toda sessão aberta no repositório tem as ferramentas:

| Ferramenta | Equivale a |
|---|---|
| `mos_preparar`, `mos_snapshot`, `mos_boot`, `mos_parar` | `preparar`, `snapshot`, `boot`, `parar` |
| `mos_estado`, `mos_janelas`, `mos_apps` | os comandos de mesmo nome |
| `mos_abrir`, `mos_esperar` | `abrir`, `esperar` |
| `mos_clicar`, `mos_arrastar`, `mos_rolar`, `mos_tecla`, `mos_texto` | os comandos de entrada |
| `mos_janela_acao` | `fechar`, `focar`, `sair`, `forcar-sair` |
| `mos_captura` | `captura`, e devolve a imagem PNG na própria resposta (além do arquivo em `build/harness/capturas/`) |
| `mos_ax`, `mos_tocar`, `mos_smoke` | `ax`, `tocar`, `smoke` |
| `mos_serial`, `mos_roteiro` | `serial`, `roteiro` (os passos vão no argumento, um por linha) |

O servidor reaproveita a conexão com a VM entre as chamadas (os eventos não se perdem entre elas) e a refaz quando uma
chamada falha ou a VM para.

Cada processo do servidor (uma sessão) usa a VM `mcp-<pid>`, a não ser que a chamada passe `nome`. O servidor só usa a
biblioteca padrão do Python e fala o protocolo com o handshake `initialize` (versões até 2025-11-25); um cliente das
versões sem `initialize` sonda com `server/discover`, recebe "método desconhecido" e volta ao `initialize`, como manda a
especificação 2026-07-28.

### Em Python

```python
import sys; sys.path.insert(0, "tools")
from mosctl import Mos
m = Mos("padrao").conectar()
m.cmd("abrir Notas")
w = m.esperar(app="Notas")["janela"]
m.cmd(f"clicar {w['id']} 200 120")
m.cmd("texto Olá, mundo")
m.ocioso()
```

## O que foi medido

**Fase 5** (2026-12-14, mesmo Mac, QEMU/TCG, VM enxuta de 2 núcleos e 512 MiB, kernel desta rodada pelo
`build-rapido.sh`): `enviar` pelo disco de troca levou 0,01 s para 100 KB, 0,15 s para 2 MB e 1,49 s para 20 MB
(~13 MB/s), com o FNV-1a conferido do lado do mOS; pela COM2, ~110 KiB/s. `recarregar --app calculadora --captura`
fechou e reabriu a Calculadora em 0,26 s (0,02 s até a janela nova); com `--enviar` de 2 MB, 0,16 s. Pelo MCP,
`mos_recarregar` com envio e captura respondeu em 0,26 s com o PNG. Com mudança no kernel, o ciclo deu 10,8 s: 1,6 s de
`build-rapido`, 9,1 s de boot a frio e 0,14 s até a janela. O `vigiar` não foi medido num ciclo de edição real, só
os ciclos acima chamados direto. O hook barrou `abrir-app-vm.sh` numa sessão do Claude Code, os 20 casos de
`harness_guard_test.sh` deram o esperado, e ele recusou um build completo porque o da coordenação estava rodando.
O `smoke` passou a aceitar a janela de outro app acionado pelo app testado (`delegou`, ex.: a Pré-Visualização sem
documento abre o Arquivos) e a marcar `ok-sem-janela` o app que termina sozinho sem janela (a Captura de Tela só mostra
a barra; o smoke manda `esc` depois). Nessa VM, o smoke dos 51 apps deu 49 bons em 115 s: o Instalar mOS continua
`sem-janela`, porque fora da mídia Live ele fica rodando e só mostra uma notificação, que o canal ainda não lê, e o
Photo Booth deu `sem-pintura` três vezes seguidas, sem nada no serial. Na fase 4 ele passava; a causa não foi apurada.

**Fase 4** (2026-12-14, mesmo Mac, QEMU/TCG, kernel compilado sozinho sobre o `build/esp` de 12-13): pelo servidor MCP,
`mos_tocar` em `9`, `×`, `9`, `=` na Calculadora achou os quatro botões pelo rótulo e o `mos_ax` seguinte leu `9×9` e
`81` no visor (cada `tocar` levou 0,25 a 0,58 s; o `ax` sozinho, 0,15 a 0,56 s, quase tudo a pintura no TCG).
`mos_smoke` passou pelos 50 apps do registro que não rodam no boot em 139 s: 47 abriram janela, pintaram (o `ax` deu
controles e textos), não deixaram `appguard`/pânico/`SIGSEGV` no serial e fecharam sem `forcar-sair`; 3 deram
`sem-janela` (ver "O que ainda não faz"). A abertura domina: 1,2 s por app em média. Outras medidas: captura da tela
inteira em 0,04 s (o QEMU grava o PNG), recortada por janela em 0,013 s; `mos_parar` em 0,11 s (antes 5,7 s dentro do
servidor, porque o QEMU filho virava zumbi). Fora: os apps de terceiros (`/Volumes/MOS-APPS`) e as `NSView` dos apps do
macOS no `ax`.

**Fase 3** (2026-12-14, mesmo Mac): o servidor conversado por stdin/stdout num script, como um cliente faria.
`server/discover` deu -32601, `initialize` negociou 2025-11-25, `tools/list` deu as 18 ferramentas, e a sequência
`mos_boot` (1,0 s, do snapshot), `mos_abrir`, `mos_esperar`, `mos_texto`, `mos_captura` (PNG de 260x420 na resposta),
`mos_roteiro` e `mos_parar` respondeu sem erro; `mos_janela_acao` numa janela que não existe voltou com `isError`.
`claude mcp get mos-harness` reconhece o servidor do `.mcp.json` ("Pending approval"). Uma sessão do Claude usando as
ferramentas depois de aprovar não foi testada. O `parar` passou a mandar `quit` pelo QMP: de 4,1 s para 0,09 s.

**Fase 2** (2026-12-14, QEMU/TCG no Mac M-series, 6 núcleos, 4 GiB, sem disco de apps): `snapshot` em 22,8 s, dos
quais 0,5 s de `savevm` (269 MiB de estado). Depois dele, `boot` até a primeira resposta do canal em 0,84 s e 0,97 s,
contra 8,6 s do boot do zero. Duas VMs do mesmo snapshot ao mesmo tempo (`padrao` e `b`) ficaram independentes: a
Calculadora aberta em `b` não apareceu nas janelas de `padrao`. Numa VM restaurada, abrir a Calculadora, digitar `7*6` e
capturar funcionou (prévia `42` na captura). O snapshot com o disco de apps ligado não foi medido. Com a tela bloqueada (`tecla ctrl+cmd+q`), o canal continua respondendo (`ping`, `estado`, `captura`): a tela de bloqueio roda dentro do laço do desktop.

**Fase 1**: em 2026-12-14, no QEMU/TCG do Mac (M-series, `qemu-mac.sh` padrão, 1440x900), com o kernel deste commit compilado à parte
e a ESP do build da main da véspera (o build completo com `tools/build-mac.sh` não terminou a tempo):

- `boot` até a primeira resposta do canal: 8,6 s (o `Desktop pronto` sai em ~1,7 s do kernel).
- `apps` listou 52 apps. `abrir Calculadora` + `esperar --app Calculadora` devolveu a janela com quadro e conteúdo.
- Calculadora: `texto 12+30=` mostrou `12+30` (a tecla `=` não fecha a conta nesse app); `clicar 1 225 357` no botão
  "=" deu `42`, conferido na captura recortada da janela.
- `tecla cmd+q` fechou a Calculadora e `esperar --sumir` viu a janela sumir. Um roteiro de 6 passos (fechar, abrir
  Notas, esperar, digitar, capturar) rodou em 2,5 s.
- Notas: depois de `clicar` na área do texto, `texto Olá, mOS ç!` e `tecla x` saíram completos na captura feita logo em
  seguida.

Observações dessas rodadas, ainda não explicadas:

- A imagem de teste sobe um app de exemplo do macOS (`statusbar-demo`, serviço `com.mos.statusbar`) que abre a janela
  "Status" alguns segundos depois do desktop e toma o foco. Um roteiro deve esperar por ela (`esperar --titulo Status`) e
  fechá-la, ou focar a janela certa antes de digitar.
- No Notas, um clique abaixo do texto seguido de `texto " Olá"` começa uma linha nova e o espaço inicial não aparece;
  espaços no meio do texto e `tecla espaco` aparecem. Não se sabe se é do app ou do harness.

## O que ainda não faz

- **Modificadores**: o `tecla` põe os modificadores em `input_event_t.mods`, que é o que o window server e os atalhos de
  menu leem. As poucas leituras de `input_mods()` (estado físico do teclado, ex.: ⌥-clique no botão verde) não veem o
  modificador sintético.
- **Árvore dos apps do macOS**: o `ax` vê os widgets do `ui_t` (apps nativos). As `NSView` dos apps Mach-O não passam
  pelo `behave`; deles só aparece o texto que chega ao `text_draw_n` do kernel, se chegar.
- **Apps sem janela no smoke**: Pré-Visualização sem arquivo, Instalar mOS (só no modo Live) e Captura de Tela (barra
  de captura, não janela) dão `sem-janela`. É o comportamento deles, não uma falha.
- **Apps de terceiros no smoke**: o `smoke` percorre o registro de apps do sistema; os `.app` de `/Volumes/MOS-APPS`
  ainda se abrem um a um com `abrir <caminho>`.
- **Vários monitores**: a captura é do monitor do QEMU; com um monitor só, as coordenadas de `janelas` são as da captura.
- **Serial depois do snapshot**: numa VM restaurada, o `serial.log` começa vazio. As mensagens do boot (ex.: `mosctl:
  canal de controle na COM2`) ficaram no log de quando o snapshot foi feito.
- **Eventos perdidos**: os eventos (`janela-aberta`, ...) só chegam a quem está conectado na hora. O `esperar` não
  depende deles: ele repete `janelas`.

## Próximas fases

1. ~~canal de controle e `mosctl.py`~~ (este documento)
2. ~~snapshot do desktop pronto~~ (acima)
3. ~~servidor MCP e skill~~ (acima)
4. ~~árvore de controles, `tocar` e smoke test dos apps do sistema~~ (acima)
5. smoke dos `.app` de `/Volumes/MOS-APPS` e árvore das `NSView` (apps do macOS)
