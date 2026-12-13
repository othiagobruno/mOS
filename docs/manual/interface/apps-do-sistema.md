# Apps do sistema

Os apps nativos do mOS são código C dentro do kernel, em [kernel/apps/](../../../kernel/apps/). Cada um é um
`app_t` ([kernel/include/ui.h](../../../kernel/include/ui.h)) listado em `all_apps[]` de
[kernel/apps/registry.c](../../../kernel/apps/registry.c). São **48** registrados. Os apps do macOS instalados em
`/Aplicativos` entram na mesma lista em tempo de execução (seção 3).

Como fazer um app novo: [como-escrever-um-app-nativo.md](como-escrever-um-app-nativo.md).

## 1. Estado e evidência

Nenhum app nativo tem teste automático da própria interface. O que existe:

- todos abrem e desenham no QEMU durante o uso normal; o roteiro de teste por passos é o `tools/qemu-test.ps1`
  (exemplo em [../../apps-sistema.md](../../apps-sistema.md): abrir Lembretes pela Busca e tirar captura);
- a sessão do QEMU com Lembretes e Calculadora deu 0 pixels de diferença contra a `main` depois do cache de sombra
  ([README](../../../README.md));
- a guarda de apps foi verificada com um patch local na Calculadora ([guarda-de-apps.md](guarda-de-apps.md));
- partes isoladas têm teste de host: MP3 progressivo da Música e do QuickTime (`tools/audiostream_host.c`), ícones
  (`tools/verificar-icones.py`), o motor web do Horizonte ([navegador-horizonte.md](navegador-horizonte.md)).

O inventário por app, com o que cada um faz e onde grava, foi escrito em [../../apps-sistema.md](../../apps-sistema.md);
a tabela abaixo confere com o código (nome, `exec`, arquivo, bandeiras) e com o comentário do topo de cada arquivo.

## 2. Os 48 apps registrados

Na ordem de `all_apps[]`. **Dock** = fixo no Dock de fábrica (`.pinned`). **Fechado** = `always_tick`: o `tick` roda
mesmo sem janela aberta.

| Nome | `exec` | Arquivo | Dock | Fechado | O que faz | Dados |
|---|---|---|---|---|---|---|
| Arquivos | `arquivos` | [arquivos.c](../../../kernel/apps/arquivos.c) | sim | — | Gerenciador de arquivos; abre no boot e não pode ser encerrado | — |
| Horizonte | `horizonte` | [horizonte.c](../../../kernel/apps/horizonte.c) | sim | — | Navegador web com abas, histórico e formulários; usa o Chromium como motor quando instalado | ver [navegador-horizonte.md](navegador-horizonte.md) |
| Terminal | `terminal` | [terminal.c](../../../kernel/apps/terminal.c) | sim | — | Terminal com o shell `msh` | — |
| Notas | `notas` | [notas.c](../../../kernel/apps/notas.c) | sim | — | Pastas, notas fixadas, busca em todas, listas de verificação, Apagadas Recentemente | `~/Documentos/Notas/*.txt` |
| Editor de Texto | `editor` | [editor.c](../../../kernel/apps/editor.c) | sim | — | Texto simples multilinha com quebra automática, desfazer, abrir/salvar | arquivos do usuário |
| Calculadora | `calculadora` | [calc.c](../../../kernel/apps/calc.c) | sim | — | Modos Básica, Científica e Programador; expressão com precedência, memória, histórico | — |
| Calendário | `calendario` | [calendario.c](../../../kernel/apps/calendario.c) | sim | sim | Dia/Semana/Mês/Ano, eventos com repetição e alerta, feriados do Brasil, aniversários dos Contatos | `~/Biblioteca/Calendário/eventos.ics` |
| Música | `musica` | [musica.c](../../../kernel/apps/musica.c) | sim | sim | Biblioteca WAV e MP3 de `~/Música`, playlists, aleatório/repetir, toca com a janela fechada | `~/Biblioteca/Música/playlists.tsv` |
| Campo Minado | `minas` | [utils.c](../../../kernel/apps/utils.c) | sim | — | O jogo de campo minado | — |
| Pré-Visualização | `visualizador` | [preview.c](../../../kernel/apps/preview.c) | — | — | Abre PNG, JPEG, GIF, BMP e PPM; zoom, girar, espelhar, marcação, exportar BMP | — |
| Monitor de Atividade | `atividade` | [utils.c](../../../kernel/apps/utils.c) | — | — | Processos e uso de CPU/memória | — |
| Console | `console` | [utils.c](../../../kernel/apps/utils.c) | — | — | Log do kernel | — |
| Ajustes do Sistema | `preferencias` | [prefs.c](../../../kernel/apps/prefs.c) | sim | — | Painéis: Usuários e Grupos, Wi-Fi, Bluetooth, Rede, Notificações, Som, Geral, Aparência, Mesa e Dock, Monitores, Papel de Parede, Privacidade e Segurança, Teclado, Sobre, Atualização de Software, Armazenamento, Data e Hora, Idioma e Região, Disco de Inicialização, Itens de Início | vários |
| Sobre este mOS | `sobre` | [sobre.c](../../../kernel/apps/sobre.c) | — | — | Janela com versão, hardware e energia | — |
| Componentes | `componentes` | [componentes.c](../../../kernel/apps/componentes.c) | — | — | Galeria dos widgets do kit de interface (útil para quem mexe em `widgets.c`) | — |
| Instalar mOS | `instalador` | [instalador.c](../../../kernel/apps/instalador.c) | — | — | Abre o assistente de instalação já na escolha do disco; só no Live com origem confiável | ver [primeiro-boot-e-login.md](primeiro-boot-e-login.md) |
| Lembretes | `lembretes` | [lembretes.c](../../../kernel/apps/lembretes.c) | sim | sim | Listas inteligentes e próprias, data/hora com aviso, sinalização, prioridade, busca, selo no Dock | `~/Biblioteca/Lembretes/dados.tsv` |
| Contatos | `contatos` | [contatos.c](../../../kernel/apps/contatos.c) | sim | sim | Lista com busca, grupos, cartão editável, aniversários, vCard 3.0 | `~/Biblioteca/Contatos/contatos.vcf` |
| Captura de Imagem | `imagecapture` | [automator.c](../../../kernel/apps/automator.c) | — | — | Importa fotos de câmeras e cartões montados como disco (pasta DCIM em `/Volumes`) ou de uma pasta, para Imagens | — |
| Automator | `automator` | [automator.c](../../../kernel/apps/automator.c) | — | — | Fluxos com arquivos: obter, filtrar, renomear em sequência, copiar, mover, criar pasta, redimensionar, converter para BMP, notificar | `~/Biblioteca/Automator/fluxo.tsv` |
| QuickTime Player | `quicktime` | [quicktime.c](../../../kernel/apps/quicktime.c) | — | sim | Gravação de tela (GIF), gravação de áudio (WAV), reprodução de WAV, GIF e MP3 | `~/Filmes` |
| Livros | `livros` | [livros.c](../../../kernel/apps/livros.c) | — | — | EPUB e TXT, duas colunas, temas, sumário, marcador | `~/Livros`, `~/Biblioteca/Livros` |
| Mail | `mail` | [mail.c](../../../kernel/apps/mail.c) | sim | — | Contas IMAP/SMTP de qualquer provedor com TLS, pastas, MIME, responder, encaminhar; abre `mailto:` | `~/Biblioteca/Mail` |
| Atalhos | `atalhos` | [atalhos.c](../../../kernel/apps/atalhos.c) | — | sim | Galeria e editor de ações (abrir app/site, notificação, esperar, volume, aparência, nota, lembrete, copiar, som, captura) | `~/Biblioteca/Atalhos/atalhos.tsv` |
| Jogos | `jogos` | [jogos.c](../../../kernel/apps/jogos.c) | — | — | Biblioteca dos jogos do sistema com recordes | — |
| Paciência | `paciencia` | [jogos.c](../../../kernel/apps/jogos.c) | — | — | Klondike (virar 1 ou 3, arrastar, desfazer, pontuação) | — |
| Configuração de Áudio e MIDI | `audiomidi` | [referencia.c](../../../kernel/apps/referencia.c) | — | — | Dispositivos de entrada e saída, volume, monitoração e teste | — |
| Acesso às Chaves | `chaves` | [referencia.c](../../../kernel/apps/referencia.c) | — | — | Certificados raiz confiáveis do sistema, com validade, chave e uso | — |
| Dicionário | `dicionario` | [referencia.c](../../../kernel/apps/referencia.c) | — | — | Definições do Wikcionário (pt e en), resumo da Wikipédia, histórico | — |
| Senhas | `senhas` | [scripts.c](../../../kernel/apps/scripts.c) | — | — | Cofre cifrado (ChaCha20-Poly1305, chave derivada da senha), TOTP, gerador | `~/Biblioteca/Senhas/cofre.bin` |
| Editor de Script | `script` | [scripts.c](../../../kernel/apps/scripts.c) | — | — | Executa JavaScript no motor do sistema (o do Horizonte), com resultado e console | `~/Documentos/Scripts` |
| Bolsa | `bolsa` | [bolsa.c](../../../kernel/apps/bolsa.c) | — | — | Lista de ações, gráfico com períodos, estatísticas; cotações do Stooq (Yahoo como alternativa) | `~/Biblioteca/Bolsa/lista.tsv` |
| Mapas | `mapas` | [mapas.c](../../../kernel/apps/mapas.c) | sim | — | Tiles do OpenStreetMap, busca (Nominatim), favoritos, rotas (OSRM) | `~/Biblioteca/Mapas/favoritos.tsv` |
| Tempo | `tempo` | [tempo.c](../../../kernel/apps/tempo.c) | — | — | Previsão do Open-Meteo: atual, por hora, 10 dias, busca de cidades | `~/Biblioteca/Tempo/locais.tsv` |
| Freeform | `freeform` | [freeform.c](../../../kernel/apps/freeform.c) | sim | — | Quadros com notas, formas, texto, desenho à mão e linhas | `~/Biblioteca/Freeform/*.freeform` |
| Dicas | `dicas` | [diario.c](../../../kernel/apps/diario.c) | — | — | Coleções de dicas do sistema com botão para experimentar | — |
| Diário | `diario` | [diario.c](../../../kernel/apps/diario.c) | — | — | Entradas com data, foto e marcador, sugestões de escrita, busca | `~/Biblioteca/Diário/entradas.tsv` |
| Fotos | `fotos` | [fotos.c](../../../kernel/apps/fotos.c) | sim | — | Biblioteca de Imagens, Mesa e Downloads; favoritos, álbuns, edição | `~/Biblioteca/Fotos/dados.tsv` |
| Gravador | `gravador` | [gravador.c](../../../kernel/apps/gravador.c) | — | — | Grava do microfone a 48 kHz, forma de onda, ±15 s, normalizar | `~/Música/Gravações/*.wav` |
| Grapher | `grapher` | [utilitarios.c](../../../kernel/apps/utilitarios.c) | — | — | Até 6 funções `y = f(x)` com arrastar e zoom | — |
| Livro de Fontes | `fontes` | [utilitarios.c](../../../kernel/apps/utilitarios.c) | — | — | Amostra, repertório de glifos e métricas das fontes | — |
| Medidor de Cor Digital | `medidor` | [utilitarios.c](../../../kernel/apps/utilitarios.c) | — | — | Cor do pixel sob o cursor | — |
| Captura de Tela | `captura` | [utilitarios.c](../../../kernel/apps/utilitarios.c) | — | — | Não abre janela: chama o painel de captura do sistema (`desktop_screenshot_ui`, o mesmo do ⌘⇧5) | `~/Imagens` |
| Utilitário de Disco | `disco` | [sistema.c](../../../kernel/apps/sistema.c) | — | — | Discos SATA/NVMe/USB, volumes, uso de espaço, imagens `.dmg`, Primeiros Socorros, ejetar | — |
| Informações do Sistema | `sysinfo` | [sistema.c](../../../kernel/apps/sistema.c) | — | — | Relatório do hardware e do software, exportável | — |
| Xadrez | `xadrez` | [xadrez.c](../../../kernel/apps/xadrez.c) | — | — | Regras completas, computador com alfa-beta, desfazer | — |
| Notas Autoadesivas | `stickies` | [stickies.c](../../../kernel/apps/stickies.c) | — | — | Notas coloridas soltas na mesa; posição, cor e texto voltam ao abrir | `~/Biblioteca/Notas Autoadesivas/notas.tsv` |
| Relógio | `relogio` | [relogio.c](../../../kernel/apps/relogio.c) | — | sim | Relógio Mundial, Alarmes (tocam com o app fechado), Cronômetro, Timer | `~/Biblioteca/Relógio/dados.tsv` |

Além desses, o Dock tem o **Launchpad** (`exec` `launchpad`, um `app_t` interno do `desktop.c`), **Downloads** e
**Lixeira**.

Dois `app_t` existem em [kernel/apps/coreservices.c](../../../kernel/apps/coreservices.c) mas **não** estão em
`all_apps[]`: "Utilitário de Compactação" (`compactacao`) e "DiskImageMounter" (`dimounter`). Eles só abrem
documentos pelo Launch Services (o primeiro descompacta `.zip`; o segundo monta `.dmg`/`.img`/`.iso` em `/Volumes`
e passa `.pkg` ao `/usr/sbin/installer`) e não aparecem no Launchpad.

Serviços de rede usados pelos apps, todos públicos e sem conta: Open-Meteo, OpenStreetMap (tiles e Nominatim), OSRM,
Stooq/Yahoo Finance, Wikimedia.

## 3. Apps do macOS na mesma lista

`scan_mac_apps` (em `registry.c`) varre `/Aplicativos`: cada `*.app` com `Contents`, ou pasta com um único Mach-O,
vira um `app_t` com `exec = "mac:<caminho>"`, até 96 (`MAX_MAC_APPS`). Eles aparecem no Launchpad e na Busca, podem
ir para o Dock e são reavaliados quando a pasta muda (`apps_sync_mac`). Abrir um deles passa por
`macos_run_args` → `gatekeeper_allow` → `macho_report` → `macho_spawn`. Argumentos extras por app ficam em
`/Sistema/Biblioteca/Preferencias/com.mos.argumentos.cfg`; o Chromium (`org.chromium.Chromium`) tem argumentos
padrão no código. Se um processo desses termina sozinho, `watch_tick` avisa "… fechou inesperadamente". O que
acontece dentro do processo está em [../frameworks/README.md](../frameworks/README.md).

## 4. Abertura de apps e documentos

- `app_launch(a)`: se o app já está aberto, traz as janelas dele em vez de chamar `launch` de novo. Exceções que
  sempre chamam `launch` (para abrir janela nova): Arquivos, Horizonte, Terminal e Editor de Texto.
- `open_path(caminho)`: pasta vai para o Arquivos; arquivo vai para o app que o Launch Services (`ls_open`) indicar;
  sem nenhum, notificação "Não há um aplicativo definido…".
- Outros pontos de entrada públicos, em [kernel/include/apps.h](../../../kernel/include/apps.h): `editor_open_file`,
  `browser_open_url`, `prefs_open_pane`.
