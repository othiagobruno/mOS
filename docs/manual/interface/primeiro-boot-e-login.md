# Primeiro boot, assistente e login

O que aparece entre o fim do boot e a mesa vem de dois arquivos:
[kernel/ui/setup.c](../../../kernel/ui/setup.c) (assistente: idioma, teclado, modo de uso, usuário, instalação) e
[kernel/ui/login.c](../../../kernel/ui/login.c) (tela de início de sessão). Os dois desenham por cima da mesa como
sobreposição do desktop e recebem as teclas antes de qualquer janela. As contas ficam em
[kernel/lib/account.c](../../../kernel/lib/account.c); o estado do sistema (Live, persistente, instalado) em
[kernel/fs/persist.c](../../../kernel/fs/persist.c). Instalação e persistência em detalhe: área
[../arquivos/](../arquivos/README.md).

| Item | Estado | Evidência |
|---|---|---|
| Assistente: idioma, teclado, modo, usuário, boas-vindas | implementado | QEMU (é o que abre em toda imagem Live sem o marcador de teste) |
| Instalação pelo assistente (destino, layout, formatação, confirmação digitada, cópia verificada) | implementado | ver [../arquivos/](../arquivos/README.md) |
| Tela de login com várias contas, senha PBKDF2 | implementado | QEMU |
| Textos em português e inglês | implementado só aqui | [idiomas.md](idiomas.md) |
| Bloqueio de tela sem fechar apps | implementado só por `MOS_DESK_LOCK` (apps do macOS) | `deskbridge.c` |

## 1. Do boot à mesa

```mermaid
flowchart TD
    A["desktop_run: tela de progresso, tema, wm, desktop, apps"] --> B["setup_boot()"]
    B --> S{"sysstate()"}
    S -->|PRIMEIRO_BOOT| F1["assistente FL_FIRSTBOOT:<br/>Idioma → Teclado → Usuário → Boas-vindas<br/>(começa em Usuário se as preferências já existem)"]
    S -->|INSTALADO ou LIVE_PERSISTENTE, 0 contas| F1
    S -->|INSTALADO ou LIVE_PERSISTENTE, com contas| L
    S -->|LIVE e marcador de teste| G["sem assistente: sessão do Visitante, sem senha"]
    S -->|LIVE| F2["assistente FL_MEDIUM:<br/>Idioma → Teclado → Modo → (Persistência | Instalação) → Usuário → Boas-vindas"]
    L["login_boot()"] --> LS{"alguma conta com senha,<br/>mais de uma conta ou<br/>Visitante não permitido?"}
    LS -->|sim| LOGIN["tela de login"]
    LS -->|não| MESA["mesa"]
    F1 --> MESA
    F2 --> MESA
    G --> MESA
    LOGIN --> MESA
```

`desktop_run` faz `if (!setup_boot()) login_boot();`: quando o assistente abre, a tela de login **não** aparece nesse
boot; a sessão começa direto com a conta recém-criada. O log serial mostra `setup: estado <LIVE|PRIMEIRO_BOOT|…>, N
conta(s)` e, na imagem de teste, `setup: imagem de teste: assistente pulado, sessão do Visitante`.

A imagem de teste é a que tem `/Sistema/Biblioteca/Preferencias/com.mos.teste.sem-assistente`, posto só pelo overlay
de teste do `mkimg` (`--test-overlay`, usado em `tools/stage-image.sh` e scripts de sonda). O `build/mOS.img` normal
não tem o marcador: ele abre o assistente.

## 2. O assistente

Um painel de 820×560 centralizado sobre o papel de parede desfocado; no rodapé, `mOS <versão> · origem · estado` e os
botões. Cada tela começa com um foco padrão (abaixo). Teclas, em todas as telas (`setup_handle_event`):

| Tecla | Efeito |
|---|---|
| Tab / ⇧Tab | próximo / anterior controle |
| ↑ ↓ (e ← →) | numa lista, muda a seleção; fora dela, move o foco |
| Enter | numa linha de lista: escolhe **e avança**; num campo: vai ao próximo campo, e no último avança; num botão: aciona |
| Espaço | numa linha ou caixa: escolhe sem avançar; num botão: aciona |
| Esc | volta uma tela (não na de boas-vindas nem enquanto cria a conta) |
| Backspace | apaga no campo |

O mouse também funciona: clique num controle dá o foco e aciona (campos só ganham o foco). Num campo, teclas com ⌘ ou
⌃ são ignoradas. A temporização das teclas alimenta o gerador aleatório (`crypto_rng_add_entropy`).

### Telas do Live (`FL_MEDIUM`)

| # | Título (pt) | Conteúdo | Foco inicial | Para avançar |
|---|---|---|---|---|
| 1 | Idioma · Language | Português (Brasil) / English | linha selecionada (Português) | Enter |
| 2 | Teclado | Português (ABNT2) / English (US) e o campo "Teste o teclado" | linha selecionada (ABNT2) | Enter |
| 3 | Como você quer usar o mOS? | Experimentar o mOS (Live) · Live com persistência neste pendrive · Instalar o mOS neste computador | linha do modo selecionado (Live) | Enter |
| 3a | Ativar a persistência neste pendrive | caixa "Entendo e autorizo o mOS a gravar neste pendrive." | a caixa | Espaço marca; depois Tab até "Ativar persistência" e Enter |
| 4 | Crie o seu usuário | Nome completo · Nome do usuário · Senha · Confirmar a senha · botão "Criar usuário" | Nome completo | Enter em cada campo; Enter no último cria |
| 5 | Bem-vindo(a), *nome* | aviso do modo (Live: "nada será gravado em disco") e botão "Começar" | Começar | Enter |

Detalhes de cada uma:

- **Idioma** e **teclado** valem na hora (`g_lang`, `g_kbd_layout`): o teclado muda antes de qualquer senha ser
  digitada. A gravação em `/Sistema/Biblioteca/Preferencias/com.mos.sistema.cfg` acontece ao criar a conta.
- **Modo:** Live está sempre disponível e é o padrão. Persistência exige estar no Live, origem do boot identificada
  com certeza, boot por pendrive USB, gerador de hardware (RDRAND/RDSEED) e disco gravável. Instalar exige Live,
  origem identificada e o pacote de instalação presente. Uma opção indisponível mostra o motivo e Enter não avança.
- **Usuário:** o nome do usuário segue `valid_name` de `account.c` (1 a 31 caracteres, letras, números, `.`, `_`, `-`,
  sem começar por `.` ou `-`, e não pode ser `Shared`, `root` ou `Visitante`). Senha de 8 a 60 caracteres, guardada
  como PBKDF2 (o texto da tela avisa que ela não cifra o disco). A conta é criada no quadro seguinte, depois de mostrar
  "Criando a conta… (isso leva alguns instantes)". Erros: "Informe o nome do usuário.", "As senhas não coincidem.",
  "A senha precisa ter de 8 a 60 caracteres.", "Nome de usuário inválido ou já existente…".
- **Sem gerador de hardware** (`crypto_rng_hw()` falso: sem RDSEED e com menos de 4 de 8 leituras boas de RDRAND), os
  campos de senha **não aparecem**; Enter no "Nome do usuário" já cria a conta. No Live a sessão fica sem senha
  ("Neste modo Live a sessão será criada SEM senha…"). Em primeiro boot de sistema instalado ou persistente, criar
  conta é **bloqueado** ("Não é possível criar o usuário e a senha neste computador…").
- **Boas-vindas:** "Começar" fecha o assistente, mostra a notificação "Bem-vindo(a), *nome*" e toca o som de início.

### Telas da instalação

Depois de "Instalar o mOS neste computador" (ou pelo app **Instalar mOS**, que entra direto na tela de destino):

| Tela | Título | O que se faz |
|---|---|---|
| Destino | Em qual disco instalar o mOS? | escolhe um disco (SATA, NVMe, USB); o foco começa no 1º elegível |
| Layout | O que fazer com este disco? | disco inteiro, particionar (mOS + "Dados" FAT32), espaço livre ou partição; tamanho com − e + ou ← → |
| Formatação | Formatar antes de instalar? | rápida (padrão) ou completa (zeros) |
| Revisão | Apagar o disco e instalar? (ou a partição, ou criar a partição) | lista o que será apagado; é preciso **digitar exatamente** o nome do disco (`install_confirm_phrase`: o nome do disco, mais `p<n>` se for partição) e acionar "Apagar e instalar" |
| Instalação | Instalando o mOS… | progresso; todas as teclas são ignoradas |
| Concluída | A instalação foi concluída | reinicia sozinha em 15 s (`DONE_AUTO_MS`); "Ficar no Live" cancela |
| Falha | Não foi possível instalar o mOS | diz se o destino já foi modificado; Enter volta ao destino |

### Primeiro boot do sistema instalado (`FL_FIRSTBOOT`)

Idioma → Teclado → Usuário ("Primeiro uso do mOS instalado: crie o usuário administrador") → Boas-vindas. Sem a tela
de modo. Se as preferências já vieram do instalador, começa direto em Usuário.

## 3. Tela de login

Aparece no boot (quando `login_boot` decide) e ao encerrar a sessão. Mostra a data e a hora grandes sobre o papel de
parede levemente desfocado, o avatar com as iniciais, o nome e uma cápsula de vidro com "Digite a Senha" / "Tecle
Return para entrar". Embaixo, os botões Reiniciar e Desligar.

| Ação | Efeito |
|---|---|
| digitar | senha |
| Enter, ou clique na seta da cápsula | `account_verify`; errado: "Senha incorreta", a cápsula treme e a senha é apagada |
| ← / → | conta anterior / próxima (com mais de uma) |
| clique em outro avatar | troca de conta |
| Esc | apaga o que foi digitado |
| clique em Reiniciar / Desligar | `acpi_reboot` / `acpi_poweroff` |

Entrar mostra "Bem-vindo(a), *nome*" / "Sessão iniciada." e toca o som de início.

**Encerrar sessão** (menu do logo "Encerrar Sessão de *nome*…", ⇧⌘Q ou ⌃⌘Q, ou o canto ativo 6) chama
`login_logout`: encerra todos os apps abertos (com `on_quit`), fecha as janelas do Arquivos e mostra o login.
**Bloquear** sem fechar nada só existe por `MOS_DESK_LOCK`, pedido por apps do macOS, que chama `login_show`.

## 4. Roteiro para automação no QEMU

Para capturar telas de uma VM nova a partir do `build/mOS.img` normal (sem marcador de teste), com
[tools/qemu-mac.sh](../../../tools/qemu-mac.sh):

- O script usa `-cpu Nehalem-v2,+fsgsbase,-spec-ctrl` por padrão. Essa CPU não tem RDRAND/RDSEED, então
  **nenhuma tela pede senha** e o login não aparece depois. Com `--compat` (`-cpu max`) os campos de senha aparecem
  se o log mostrar o gerador aprovado (`rng: semeado (RDRAND x/8, RDSEED y/4, …)`); não há registro desse caso.
- A imagem entra como disco IDE, não USB: a opção de persistência fica indisponível. Instalar depende da origem e do
  pacote; não é preciso para chegar à mesa.
- Teclado e mouse são `usb-kbd` e `usb-tablet` (posição absoluta, então cliques por coordenada funcionam). No
  `sendkey` do monitor, ⌘ é a tecla Windows (`meta_l`).
- Captura: `MOS_QEMU_EXTRA="-monitor unix:/tmp/m.sock,server,nowait"` e `screendump` pelo socket.

Sequência de teclas, partindo do assistente aberto (esperar o log `setup: estado LIVE, 0 conta(s)` ou a tela de
idioma):

| Passo | Tela | Teclas |
|---|---|---|
| 1 | Idioma | `ret` (Português já está selecionado) |
| 2 | Teclado | `ret` (ABNT2) |
| 3 | Modo | `ret` (Live) |
| 4 | Usuário | digitar o nome completo, `ret`; digitar o nome do usuário (ex.: `teste`), `ret`. Sem RDRAND, isso já cria a conta. Com RDRAND: digitar a senha (8+), `ret`, repetir, `ret` |
| 5 | (espera) | "Criando a conta…": esperar alguns segundos (PBKDF2; mais lento no TCG) |
| 6 | Boas-vindas | `ret` (Começar) |
| 7 | Mesa | pronto: barra de menus e Dock |

Em cada boot da imagem Live o assistente volta (nada foi gravado). Em vez de teclar, também dá para clicar nos
botões do rodapé. O painel é `min(820, W−40) × min(560, H−40)`, centralizado no monitor principal (`setup_draw`); o botão de avançar ("Continuar", "Criar usuário", "Começar") tem 190×34 com o canto em
`(p.x + p.w − 218, p.y + p.h − 58)` e o "Voltar" tem 120×34 em `(p.x + 28, p.y + p.h − 58)`. Numa tela de
1440×900 (o primeiro modo da lista de preferência do `efi_main.c`), o painel fica em (310, 170) e o centro do botão de
avançar em (1007, 689). A resolução real sai no log de boot; confira antes de usar coordenadas fixas.

Para pular o assistente de vez, use uma imagem com o marcador de teste (`tools/stage-image.sh`), que abre direto na
sessão do Visitante.
