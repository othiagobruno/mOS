# Apps do sistema (equivalentes aos do macOS Tahoe)

Os apps nativos do mOS são escritos em C dentro do kernel (`kernel/apps/`), com o toolkit Cupertino
(`kernel/ui/`) e utilidades comuns em [`kernel/apps/kit.h`](../kernel/apps/kit.h): datas, arquivos TSV em
`~/Biblioteca/<App>`, leitor de JSON, base64, BMP, WAV e a área de texto reutilizável (`textarea_*`, o motor do
Editor de Texto). O objetivo é cobrir todos os apps do macOS que **não exigem conta Apple**, com a aparência do Tahoe:
janelas unificadas, barra lateral de vidro, cápsulas, folhas, popovers e modo escuro.

Para registrar um app: acrescente `&app_x` em `all_apps[]` ([registry.c](../kernel/apps/registry.c)) e o `extern` em
[apps.h](../kernel/include/apps.h). `app_t.always_tick` faz o `tick` rodar com o app fechado (alarmes, lembretes,
alertas do Calendário, Mail).

Os callbacks de um app (`paint`, `tick`, `on_key`, `on_menu`, `launch`, `on_quit`, `on_close`) são chamados pelo
desktop através de [`ui/appguard.c`](../kernel/ui/appguard.c). Uma exceção de CPU dentro deles encerra só aquele app:
as janelas fecham (o `on_close` roda, protegido, para o app soltar os ponteiros), o `on_quit` não roda e aparece o aviso
"App encerrado". Um `tick` com o app fechado que cai duas vezes deixa de rodar com o app fechado; na terceira, deixa de
rodar até reiniciar. Um callback que passa de 10 s sem voltar (laço infinito) é encerrado do mesmo jeito, com o aviso
"não respondeu". Com as interrupções desligadas, um AP vigia pelo HPET e manda um NMI ao núcleo 0 (o app é encerrado do
mesmo jeito); travado dentro de uma seção crítica do kernel, vira tela de pânico com o nome do app.

Notificações dos apps (UNUserNotificationCenter, `SYS_DESKTOP` em `kernel/ui/deskbridge.c`): `MOS_DESK_BANNER_EX` traz
subtítulo, até 4 ações (destrutiva, com campo de texto, abre o app) e as opções avisar ao fechar / sem som;
`MOS_DESK_TAKE_EX` devolve clique no corpo (-1), fechado (-2) ou o botão (0..3) com o texto digitado; `MOS_DESK_REMOVE`
tira as do app do banner e da Central. Os botões, o campo de resposta e o fechar funcionam no banner e na Central.

Ajustes > Geral > Itens de Início: "Abrir ao iniciar sessão" (`~/Library/Preferences/com.mos.loginitems`, formato do
`kernel/include/loginitem.inc`; + escolhe entre os apps instalados, − remove) e "Permitir em segundo plano" (os `.plist`
de `~/Library/LaunchAgents`, `/Library/LaunchAgents` e `/Library/LaunchDaemons`, com o app dono e um interruptor que grava
ou tira `Disabled` no plist XML; plist binário aparece sem interruptor). A URL `x-apple.systempreferences:<painel>` abre os
Ajustes no painel (`com.apple.LoginItems-Settings.extension` → Itens de Início; também privacidade, notificações etc.).

Ajustes > Privacidade e Segurança > Permissões dos apps: lê o registro do TCC (`decisions.txt`, via
`kernel/ui/tcc_prompt_core.inc`) e mostra, por serviço (câmera, microfone, contatos, arquivos, automação, notificações,
gravação de tela, acessibilidade…), cada app com um interruptor concedido/negado e "Remover" (apaga a linha, como o
`tccutil reset`). O libSystem relê o arquivo a cada consulta, então a mudança vale na hora.

Teclas de mídia (`KEY_VOL_*`, `KEY_MUTE`, `KEY_PLAY`…, kernel.h): o kernel muda o volume e trata energia/repouso; o
desktop mostra o HUD de volume, manda play/próxima/anterior/parar para a Música quando ela está aberta (senão a tecla vai
para a janela em foco), e Busca/Launchpad abrem os painéis. "Repouso" está no menu do logo e no alerta de desligar
(`acpi_sleep`); o Sobre mostra o `pm_status()` na linha Energia.

## Inventário

| macOS | mOS | O que funciona | Dados |
|---|---|---|---|
| Finder | Arquivos | (existente) | — |
| Safari | Horizonte | (existente) | — |
| Terminal | Terminal | (existente) | — |
| TextEdit | Editor de Texto | texto simples, desfazer, salvar | arquivos do usuário |
| Notas | Notas | pastas, fixar, busca em todas, listas (○/●, ⇧⌘L, ⇧⌘U), Apagadas Recentemente, salvamento automático | `~/Documentos/Notas/*.txt` |
| Lembretes | Lembretes | listas com cor, listas inteligentes (Hoje, Agendados, Todos, Sinalizados, Concluídos), data/hora com aviso, prioridade, notas, busca, selo no Dock | `~/Biblioteca/Lembretes/dados.tsv` |
| Calendário | Calendário | Dia/Semana/Mês/Ano, eventos com repetição e alerta, vários calendários, feriados do Brasil (inclusive móveis), aniversários dos Contatos, busca, iCalendar | `~/Biblioteca/Calendário/eventos.ics` |
| Contatos | Contatos | grupos, busca, cartão com edição, aniversário, exportar/importar vCard 3.0 | `~/Biblioteca/Contatos/contatos.vcf` |
| Relógio | Relógio | Relógio Mundial (36 cidades), Alarmes (tocam com o app fechado, adiar), Cronômetro com voltas, Timer | `~/Biblioteca/Relógio/dados.tsv` |
| Calculadora | Calculadora | Básica, Científica (graus/rad, 2nd, memória), Programador (bases, bits), histórico | — |
| Mail | Mail | IMAP com TLS (993), SMTP 465/587 (STARTTLS), pastas, MIME (multipart, base64, QP, RFC 2047, charsets), responder, encaminhar, apagar, cache local | `~/Biblioteca/Mail` |
| Mapas | Mapas | tiles do OpenStreetMap, busca (Nominatim), favoritos, rotas de carro/a pé/bicicleta (OSRM) | `~/Biblioteca/Mapas/favoritos.tsv` |
| Tempo | Tempo | Open-Meteo: atual, por hora, 10 dias, detalhes, busca de cidades | `~/Biblioteca/Tempo/locais.tsv` |
| Bolsa | Bolsa | cotações diárias (Stooq, Yahoo como alternativa), gráfico com períodos, estatísticas | `~/Biblioteca/Bolsa/lista.tsv` |
| Fotos | Fotos | biblioteca (Imagens, Mesa, Downloads), favoritos, álbuns, visualizador, edição (luz, contraste, cor, filtros, girar) | `~/Biblioteca/Fotos/dados.tsv` |
| Pré-Visualização | Pré-Visualização | PNG/JPEG/GIF/BMP/PPM, miniaturas da pasta, zoom, girar, espelhar, marcação, ajustar tamanho, exportar BMP; PDF (`kernel/apps/pdfview.c` sobre o leitor `pdf_core.c` do libSystem): páginas contínuas, miniaturas, zoom, busca, copiar texto, senha, informações | — |
| Música | Música | biblioteca WAV e MP3 de `~/Música` (álbuns por pasta), playlists, aleatório/repetir, toca com a janela fechada; faixas de demonstração sintetizadas | `~/Biblioteca/Música/playlists.tsv` |
| Gravador | Gravador | grava do microfone, forma de onda, ±15 s, renomear, melhorar (normalizar) | `~/Música/Gravações/*.wav` |
| QuickTime Player | QuickTime Player | gravação de tela (GIF animado), gravação de áudio (WAV), reprodução de GIF, WAV e MP3 | `~/Filmes` |
| Livros | Livros | EPUB (ZIP + OPF + XHTML) e TXT, duas colunas, temas, tamanho de fonte, sumário, posição lembrada | `~/Livros`, `~/Biblioteca/Livros` |
| Freeform | Freeform | quadros com notas, formas, texto, caneta e setas; mover, redimensionar, cores, zoom | `~/Biblioteca/Freeform/*.freeform` |
| Diário | Diário | entradas, sugestões de escrita, marcadores, busca, resumo (sequência, palavras) | `~/Biblioteca/Diário/entradas.tsv` |
| Notas Autoadesivas | Notas Autoadesivas | notas coloridas soltas na mesa, posição e cor lembradas | `~/Biblioteca/Notas Autoadesivas/notas.tsv` |
| Senhas | Senhas | cofre ChaCha20-Poly1305 com chave derivada da senha da conta, códigos TOTP, gerador, alertas de senhas fracas/repetidas; o login abre o cofre da sessão (`kernel/include/senhas.h`) e o Horizonte oferece salvar o login enviado e preenche o salvo ao focar o campo | `~/Biblioteca/Senhas/cofre.bin` |
| Atalhos | Atalhos | galeria, editor de ações (abrir app/URL, notificação, esperar, volume, aparência, nota, lembrete, copiar, som, captura) | `~/Biblioteca/Atalhos/atalhos.tsv` |
| Dicas | Dicas | coleções com "Experimentar" | — |
| Dicionário | Dicionário | Wikcionário (pt/en) e Wikipédia, histórico | — |
| Xadrez | Xadrez | regras completas, IA alfa-beta em 3 níveis, notação algébrica, desfazer | — |
| Jogos | Jogos, Paciência | biblioteca de jogos; Paciência Klondike (virar 1/3, desfazer, pontos) | — |
| Livro de Fontes | Livro de Fontes | amostra, repertório de glifos, texto personalizado, métricas | — |
| Grapher | Grapher | até 6 funções y = f(x), arrastar, zoom, coordenadas sob o cursor | — |
| Editor de Script | Editor de Script | JavaScript no motor do sistema, resultado e mensagens | `~/Documentos/Scripts` |
| Planilha | Planilha | grade com fórmulas (SOMA, MÉDIA, SE, PROCV, SOMASE… em pt-BR e inglês), referências relativas/absolutas, formatos (R$, %, data), negrito, alinhamento, cor, ordenar, desfazer, CSV/TSV (`;` ou `,`, vírgula decimal) e formato `.planilha` | `~/Documentos/*.planilha` |
| Photo Booth | Photo Booth | prévia espelhada da câmera UVC (YUY2, NV12, MJPEG), contagem 3-2-1, flash, sequência de 4 em 2×2, nove efeitos ao vivo, tira de fotos | `~/Imagens/Photo Booth/*.png` |
| Máquina do Tempo | Máquina do Tempo | backup por hora da pasta pessoal num volume de `/Volumes` (objetos por SHA-256, instantâneos com manifesto), retenção 24 h/dia/semana, exclusões, restauração com linha do tempo e "Manter Ambos" | `/Volumes/<disco>/Backups.mosbackup` |
| Podcasts | Podcasts | assinar por RSS ou pela busca do iTunes, Novos/Baixados, download de MP3, reprodução em fluxo com ±15/30 s e posição lembrada, atualização a cada 4 h | `~/Biblioteca/Podcasts`, `~/Música/Podcasts` |
| Utilitário de Compactação | Utilitário de Compactação | expande ZIP (stored/deflate), tar, gz, tgz, bz2, xz; "Comprimir" no menu do Arquivos | — |
| Utilitários | Monitor de Atividade, Console, Informações do Sistema, Utilitário de Disco, Medidor de Cor Digital, Captura de Tela, Acesso às Chaves, Configuração de Áudio e MIDI | dados reais do hardware, do log do kernel, dos discos e das 118 raízes confiáveis do TLS | — |

Serviços de rede usados (todos públicos, sem conta): Open-Meteo, OpenStreetMap (tiles e Nominatim), OSRM,
Stooq/Yahoo Finance e Wikimedia (Wikcionário/Wikipédia). Os apps mostram a atribuição exigida por cada um.
O Podcasts usa a busca pública do iTunes (`itunes.apple.com/search`, sem conta) e os servidores de cada feed, capa e MP3.

Testes de host dos apps novos (macOS, `tools/build.sh`): `planilha_host` 125 ok, `maquinatempo_host` 425 ok,
`podcasts_host` 68 ok, `photobooth_host` 82 ok (inclui as tabelas Huffman do MJPEG conferidas contra o libjpeg),
`senhas_host` 23 ok (regras de site do preenchimento), `captura_host` 39 ok (seleção, recorte, nome do arquivo,
miniatura, cantos da janela, passo da gravação e preferências da Captura de Tela).
A Captura de Tela (`kernel/ui/captura.c`) foi vista na VM (QEMU/TCG, `tools/mosctl.py`, build limpo de e67472ef):
⇧⌘3 gravou um PNG 1440×900 na Mesa com a miniatura no canto; ⇧⌘5 mostrou a barra e o menu Opções; Return capturou a
seleção (600×400); clicar na miniatura abriu a imagem na Pré-Visualização; ⇧⌘4 + Espaço + clique capturou a janela
inteira (640×528, o quadro dela); gravar a seleção mostrou a pílula "Parar" e, parada, gravou o GIF em Filmes; sem
`appguard` no serial. O compositor desenha o cursor no `g_screen`; a captura o esconde enquanto compõe, e uma seleção
⇧⌘4 solta com o cursor dentro dela saiu sem ele (kernel do build rápido sobre a árvore de 02:00). Na mesma VM foram vistos
ainda: as alças (240×160 virou 272×176 puxando o canto, e arrastar por dentro moveu a seleção), o temporizador de 5 s
(contagem no centro, PNG salvo no fim), o destino Imagens (`/Users/Visitante/Imagens/…`), o destino Pré-Visualização
(abre o PNG direto), o destino Documentos (`/Users/Visitante/Documentos/…`, 600x400) e "Mostrar Ponteiro do Mouse"
(a seta aparece no PNG).

Senhas no Horizonte, na mesma VM, com uma página de login servida pelo host (`http://10.0.2.2:8765`): enviar o
formulário mostra a barra "Salvar a senha…", "Salvar Senha" grava no cofre (o app Senhas lista 10.0.2.2 · maria) e, ao
voltar à página, focar o campo preenche usuário e senha. Esse preenchimento falhava antes: a marca "já preenchido" era o
ponteiro do documento, e o documento novo reaproveitava o mesmo endereço; agora é um campo da aba, zerado a cada
documento. Photo Booth: o QEMU 11.1.3 do Mac não tem dispositivo de câmera USB (`-device help` não lista nenhum), então a imagem
do harness ganhou uma câmera de teste no `kernel/dev/uvc.c` (só com a marca `com.mos.teste.mosctl`, 640x480 YUY2 com
barras de cor e um quadrado que anda, atrás das câmeras reais na API `uvc_k_*`). Com ela, na VM: a imagem ao vivo aparece
espelhada, o obturador tira a foto e ela entra na tira (que é lida da pasta depois de gravar o PNG). Uma webcam USB real
não foi testada. O
caminho depois do quadro (YUY2/NV12/MJPEG → RGB espelhado, os nove efeitos, MJPEG conferido com o `djpeg`) passa no
`photobooth_host` (82 verificações, macOS).
O leitor de PDF segue no `tools/pdf_host.py`; o interpretador de páginas do `pdfview.c` não tem teste de host.

## Fora do escopo ou com limitação

- **Exigem conta Apple**: App Store, FaceTime, Mensagens (iMessage), Buscar, Casa, TV, News, Espelhamento do iPhone,
  Telefone, Image Playground. Não serão feitos.
- **Photo Booth**: usa o driver UVC (`kernel/dev/uvc.c`) pela API de kernel `kernel/include/uvc_k.h`. Nunca rodou com
  câmera de verdade: o QEMU do Mac não tem webcam. Não há driver de scanner.
- **PDF**: as fontes embutidas não são desenhadas (os glifos são os da Inter, nas posições das larguras do PDF);
  sombreados, padrões, transparência de grupo, anotações e imagens JPX/JBIG2/CCITT ficam de fora.
- **Planilha**: uma folha por documento, sem gráficos nem formatação condicional; o CSV grava os valores.
- **Máquina do Tempo**: o espaço livre do volume não é conhecido (o driver informa 0), então o disco cheio só aparece
  quando a gravação falha; o que é gravado fica também na RAM do vnode.
- **Podcasts**: só MP3 (o minimp3 do `audiostream.c`, decodificado em fluxo); episódios AAC/M4A são recusados com
  aviso. As teclas de mídia ainda vão só para a Música.
- **Automator**: coberto pelo Atalhos.
- No QEMU (TCG) o sistema roda abaixo do tempo real; a gravação de tela usa 1/4 da resolução a 2 quadros/s.

## Como testar

```powershell
.\build.ps1 -OutDir build-apps
.\tools\qemu-test.ps1 -OutDir build-apps -Steps "wait:24000;key:meta_l+spc;wait:800;type:Lembretes;key:ret;wait:2500;shot:lembretes"
```

A Busca é ⌘Espaço (`key:meta_l+spc`); `ctrl+spc` troca a fonte de entrada. O estado dos apps fica gravado no
`mOS.img`: recrie a imagem (`build-apps\mkimg.exe build-apps\mOS.img build-apps\esp 128`) para começar do zero.
