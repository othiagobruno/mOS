---
name: mos-vm
description: Testar o mOS na VM (QEMU) com o harness mosctl — subir o desktop em ~1 s, abrir apps, ler as janelas por id, clicar, digitar, capturar a tela e ler o serial. Use quando precisar ver ou conferir na VM um app, uma janela, o desktop, a tela de bloqueio ou um app do macOS, em vez de qmp-passos.py ou abrir-app-vm.sh.
---

# Testar o mOS na VM com o harness

Guia completo: `docs/harness-ia.md`. Lado do mOS: `kernel/ui/mosctl.c` (canal na COM2, só em imagem de teste).

## Ferramentas

Se as ferramentas `mos_*` do servidor MCP `mos-harness` (`.mcp.json`) estiverem carregadas, use-as: cada sessão tem a
sua VM (`mcp-<pid>`). Se não, use a linha de comando `tools/mosctl.py` com um `--nome` seu (o da sua frente; o
`padrao` é de todo mundo). As duas fazem a mesma coisa.

## Fluxo

1. Imagem de teste, uma vez por build: `mos_preparar` (`tools/mosctl.py preparar --out <pasta do build>`). O kernel
   precisa ser do `43083ce9` em diante.
2. Snapshot do desktop pronto, uma vez por imagem: `mos_snapshot` (~25 s). Sem ele o boot leva ~9 s; com ele, ~1 s.
3. `mos_boot`, e no fim `mos_parar`. Nada grava na imagem; várias VMs rodam ao mesmo tempo.
4. `mos_abrir` (exec ou nome do app; caminho ou URL vai pelo Launch Services), depois `mos_esperar` com o app ou o
   título. Não espere tempo fixo.
5. Para achar um botão, use `mos_ax` (controles com rótulo e retângulo, textos soltos) ou clique direto pelo rótulo com
   `mos_tocar(janela, "OK")`. Use a captura só para conferir o visual. Para uma passada por todos os apps do sistema,
   `mos_smoke` (~2,8 s por app no TCG).
6. `mos_janelas` dá id, quadro e conteúdo. `mos_clicar` usa coordenadas relativas ao **conteúdo** da janela (abaixo da
   barra de título). Numa captura recortada com `mos_captura(janela)`, o ponto da imagem vira
   `(x, y - (conteudo.y - quadro.y))`.
7. `mos_texto` digita na janela com foco: clique no campo antes. `mos_tecla` faz atalhos (`cmd+q`, `ctrl+cmd+q`, `ret`).
8. `mos_captura` espera a entrada chegar à tela antes de capturar. Recorte pela janela sempre que der: a imagem fica
   menor.
9. `mos_serial` com `grep` (`appguard`, `pânico`, `SIGSEGV`, `dyld`) para ver falhas. Numa VM restaurada do snapshot o
   log começa vazio: só aparece o que aconteceu depois do boot.

## Hot reload

- Mudou um app, framework ou programa de userland: compile só ele e use `mos_recarregar(build=..., enviar="local:/remoto",
  app=..., captura=true)` na VM de pé (< 1 s). Arquivo solto: `mos_enviar`. Na linha de comando, `vigiar --fontes <pasta>`
  repete o ciclo a cada gravação.
- Mudou `kernel/**`: `mos_recarregar(kernel=true, app=...)` roda o `build-rapido.sh` e o boot a frio (~11 s).
- O hook do projeto (`tools/hooks/harness-guard.py`) recusa QEMU direto, `qmp-passos.py`, `abrir-app-vm.sh` e build
  completo sem `MOS_BUILD_COMPLETO=1`. Não tente contornar: o recado dele diz o caminho.

## Cuidados

- A imagem de teste abre sozinha a janela "Status" do `statusbar-demo`, que toma o foco. Feche-a
  (`mos_janela_acao fechar <id>`) ou foque a janela certa antes de digitar.
- Afirme só o que mediu: diga que rodou no QEMU/TCG, com que build e o que ficou de fora.
- Um build novo exige `mos_preparar` de novo (ou o `build-rapido.sh`, que já chama), e o `preparar` apaga o snapshot
  daquele nome. Cada nome tem a sua imagem e o seu snapshot.
