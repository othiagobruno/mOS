# Corpus de apps e lacunas

O corpus é uma lista de 300 apps de macOS gratuitos ou de código aberto. O projeto mede cada um com o `machocheck`
para saber quais símbolos os apps reais importam e o mOS não exporta. Cada símbolo ausente vira uma **lacuna** com
dono, e a lacuna fecha com uma implementação e um teste. Esta página explica de onde vem o corpus, como ele é medido,
como uma lacuna vira tarefa e como ela fecha, com os números mais recentes e a data de cada um.

O estado app por app (o que abriu e onde) está em [estado-dos-apps.md](estado-dos-apps.md). O passo a passo para
testar um app está em [como-testar-um-app.md](como-testar-um-app.md). Como um símbolo é exportado pelo libSystem e
resolvido pelo carregador está em [../compatibilidade/README.md](../compatibilidade/README.md) e
[../compatibilidade/como-adicionar-um-simbolo.md](../compatibilidade/como-adicionar-um-simbolo.md).

Levantado em 13 dez. 2026 no `main` (`0dd748d2`). A última varredura do corpus é de 21 nov. 2026 (`4da247a6`) e a
última rodada de fechamento de lacunas é de 22 nov. (`8691006d`).

## A medida é estática

O `machocheck` lê os imports de cada imagem Mach-O do app e procura cada nome no bundle, no `libSystem.mos` e nos
dylibs do disco. Ele não roda nada. Um símbolo "presente" quer dizer que o nome existe, não que a função faz o que o
macOS faz: pode ser um corpo vazio de `sys_zerados.c` ou uma classe de fachada. Um app com 0 ausentes pode não abrir.
O "abre" só sai de um teste na VM ([estado-dos-apps.md](estado-dos-apps.md)).

Desde 13 dez. 2026, o alvo é a API do macOS inteira, não um app ([compat-geral.md](../../compat-geral.md)). O corpus
continua dizendo quais APIs os apps reais usam mais. O código que fecha uma lacuna vai para o arquivo do framework
dono da API, com o comportamento do macOS para todo mundo. Não se cria arquivo, função ou `if` com nome de app
([CLAUDE.md](../../../CLAUDE.md)).

## De onde vem o corpus

O manifesto é [tools/corpus/manifest.json](../../../tools/corpus/manifest.json). Ele é gerado por
[tools/corpus/gerar-manifesto.py](../../../tools/corpus/gerar-manifesto.py) (`--total 300` por padrão):

- **Fonte do ranking**: as estatísticas públicas de instalação de casks do Homebrew em 365 dias
  (`formulae.brew.sh/api/analytics/cask-install/365d.json`).
- **Filtro**: casks com artefato `app` ou `pkg`, sem os deprecados. Quando o cask tem as duas arquiteturas, entra o
  download Intel.
- **Fora**: apps da Mac App Store, que vêm cifrados com FairPlay. O mOS não descriptografa nada.
- **Hash**: cada entrada tem `url` e `sha256`. Casks marcados `no_check` (sem hash no Homebrew) entram com `sha256`
  nulo e são fixados na primeira medição (`--fixar`), com a data em `sha256_fixado_em`.

Campos de cada app: `id`, `nome`, `licenca`, `url`, `sha256`, `cask`, `rank_brew_365d`, `instalacoes_365d`, `versao`,
`homepage`, `tipo`, e quando existem `url_arm64`, `sha256_arm64`, `sha256_fixado_em`, `url_brew_404` e
`url_x86_64_404`.

No manifesto de 13 dez.: 300 apps, 44 do tipo `pkg`, 100 com URL arm64 separada. Licenças: 239 sem licença
declarada no cask (o campo diz "download público do autor, usado só para medir (não redistribuído)"), MIT 18,
GPL-2.0 13, GPL-3.0 13, MPL-2.0 7, Apache-2.0 5, BSD-3-Clause 2, AGPL 1. Os binários não entram no git: o harness
baixa para `build/corpus`, que é ignorado.

O **gate** usa cinco apps fixos (`gate_ids`): `rectangle`, `keepingyouawake`, `hiddenbar`, `mos` (o app de rolagem
"Mos", não o mOS) e `alt-tab`.

## Como se mede

```mermaid
flowchart LR
    M["manifest.json<br/>300 apps"] --> B["harness.py baixar / fetch<br/>confere sha256"]
    B --> E["extração<br/>zip, dmg, pkg"]
    E --> C["machocheck --disco<br/>por app"]
    C --> R["build/corpus/&lt;id&gt;/<br/>machocheck.txt, relatorio.txt"]
    R --> G["harness.py gaps<br/>docs/compat-gaps.md"]
    R --> D["harness.py donos<br/>docs/lacunas/&lt;dono&gt;.md"]
    R --> T["harness.py gate<br/>baseline.json"]
```

### O harness

[tools/corpus/harness.py](../../../tools/corpus/harness.py) tem estes subcomandos:

| Subcomando | O que faz |
|---|---|
| `baixar [--fixar] ids...` | baixa e confere o hash |
| `fetch [ids...]` | baixa todos (ou os ids dados) |
| `scan [opções] [ids...]` | baixa, extrai e roda o `machocheck`; opções abaixo |
| `gate [--lib X] [--disco X]...` | mede os cinco `gate_ids` e falha se algum subir em relação ao `baseline.json` |
| `gaps [--out docs/compat-gaps.md]` | escreve o relatório por símbolo e por app |
| `donos [--dir docs/lacunas]` | escreve um arquivo de lacunas por dono |
| `hosttest --lib X --disco X` | teste do próprio harness: o alias do dmg do Rectangle, a lógica do gate, o mapa de donos e um símbolo inventado (`mos_corpus_ausente`) que tem de aparecer como ausente |

Opções do `scan`: `--gate`, `--summary ARQ`, `--lib libSystem.mos`, `--disco DIR` (repetível), `--lib-arm64`,
`--disco-arm64` (para apps sem fatia x86_64), `--fixar`, `--limpar` (apaga download e extração, ficam
`machocheck.txt`, `relatorio.txt` e `medido.sha256`), `--continuar` (pula o app já medido com o mesmo hash) e
`--tolerante` (registra a falha em `build/corpus/falhas.json` e segue).

Sem `--lib`, o `scan` roda o `tools/build.sh` inteiro para ter um `build/libSystem.mos`. O harness compila o
`machocheck` em `build/machocheck` e guarda tudo em `build/corpus`. Ele baixa com o User-Agent `mOS-corpus-harness`,
respeita o teto `MOS_CORPUS_MAX_MB` e confere o espaço livre antes de extrair.

### A varredura

[tools/corpus/varrer-tudo.sh](../../../tools/corpus/varrer-tudo.sh) mede o corpus um app por vez, chamando
[tools/corpus/medir-um.sh](../../../tools/corpus/medir-um.sh), que é:

```bash
timeout 1800 python3 tools/corpus/harness.py scan --tolerante --limpar --fixar --continuar <libs...> \
    --summary build/corpus/<id>.summary.json <id>
```

- Não roda o build: usa o `build/libSystem.mos` que já existe.
- O disco é `build/esp/mOS` quando ele tem `usr/lib/swift` (a árvore da imagem, com os frameworks do mOS, o Swift e
  `/usr/lib`). Sem ela, usa `build/disco-x86`. A origem fica em `build/libSystem.origem`.
- Recusa `build/esp/mOS` se a árvore tiver `/Aplicativos`, porque apps de terceiros contariam como sistema.
- Quando o hash do libSystem muda, apaga as medidas antigas e refaz tudo.
- Mede em lotes (`LOTE=20`, sai com código 3 quando ainda falta). `PEQUENOS=1` mede só os downloads menores que
  200 MB. Os grandes ficam em `build/corpus/grandes.txt`.
- Foi escrito para a máquina Linux de medição: exige 4000 MB de RAM livre (`free -m`), usa `flock` numa trava
  global e passa os arquivos de 200 MB ou mais por um limitador de memória local. No Mac ele não roda como está.

O workflow de CI do corpus (`compat-corpus.yml`) foi removido em 16 nov. (`88018cb1`). A medição hoje é manual.

### O que o `machocheck` conta

As opções e a saída do [tools/machocheck.c](../../../tools/machocheck.c) estão em
[como-testar-um-app.md](como-testar-um-app.md#2-medir-com-o-machocheck). Para o corpus importa:

- **Ausente**: o import não está no bundle, no `libSystem.mos` nem num dylib do `--disco`, e não é weak (bind weak
  ou `LC_LOAD_WEAK_DYLIB`).
- **Baldes por origem**: sistema, libc++, Swift e unwind. Os baldes libc++ e Swift só contam o que nenhum dylib do
  disco exporta.
- **Sem `--disco`** o número sobe muito, porque a libc++, o Swift, o ICU e a zlib reais são dylibs no disco do mOS, não
  o libSystem. O VS Code 1.145.2 foi de 330 para 117 distintos só com o `--disco` (10 nov.,
  [compat-open-usage.md](../../compat-open-usage.md)).

## Os relatórios

- **[docs/compat-gaps.md](../../compat-gaps.md)** (`harness.py gaps`): os símbolos que faltam em mais apps e o total por
  app, com os baldes.
- **[docs/lacunas-por-dono.md](../../lacunas-por-dono.md)** e **[docs/lacunas/](../../lacunas/)** (`harness.py donos`): um
  arquivo por dono. Cada um começa com `# Lacunas de <dono>`, diz o total de símbolos distintos e traz a tabela
  `| biblioteca | símbolo | apps | exemplos |`, ordenada pelo número de apps.

Os dois são gerados. Não edite à mão: rode o harness de novo.

## Como uma lacuna vira tarefa com dono

O harness atribui cada símbolo a um dono pela biblioteca que o app importa (tabela `FW_DONO` e prefixos em
`harness.py`). O dono é uma frente de trabalho:

| Dono | Frente |
|---|---|
| `leonardo` | runtime C/C++ (libc, libc++, libunwind) |
| `fernanda` | runtime Swift, Dispatch |
| `eduardo` | Foundation, CoreFoundation |
| `beatriz` | AppKit |
| `ricardo` | SwiftUI, Combine, UIKit |
| `mariana` | CoreGraphics, Core Text, ImageIO, PDFKit |
| `otavio` | OpenGL, Metal, Core Animation |
| `isabela` | mídia |
| `fabio` | WebKit, Electron |
| `natalia` | serviços e segurança |
| `patricia` | rede para apps |
| `renata` | BSD, Mach, XPC |
| `vinicius` | arquivos e volumes |
| `larissa` | plataforma (IOKit, USB, áudio de hardware) |
| `sergio` | runtime arm64 |
| `thais` | GPU |
| `camila` | desktop e window server |
| `felipe` | Wi-Fi e Bluetooth |
| `igor` | sem dono claro: triagem |
| `plugin` | não é lacuna: o símbolo vem do app que carrega o plugin (flat lookup) |
| `app` | não é lacuna do mOS: a biblioteca é do próprio app (Qt, R...) e o bundle não a resolveu |

O fluxo de uma tarefa:

1. Pegue um símbolo em `docs/lacunas/<dono>.md`, de cima para baixo (mais apps primeiro).
2. Abra um branch com o dono no nome. Os merges recentes seguem esse padrão, por exemplo `igor/lacunas-2026-11-21-1500`
   (#708).
3. Implemente no arquivo do framework dono da API (próxima seção).
4. Rode o teste de host e, quando der, o `corpusteste` na VM.
5. Meça de novo: `harness.py scan` nos apps que pediam o símbolo, depois `gaps` e `donos`.

## Como uma lacuna fecha

**A implementação.** O código vai para `userland/libsystem` ou `userland/frameworks`, no arquivo do framework a que o
símbolo pertence. A rodada de 22 nov. pôs em arquivos `*_corpus*.c` o que não tinha casa clara: `libc_corpus.c` a
`libc_corpus4.c`, `accelerate_corpus.c` e `accelerate_corpus2.c`, `cg_corpus.c`, `classes_corpus.c`, `corpus2.c`,
`cups_corpus.c`, `foundation_corpus.c`, `misc_corpus.c` e `services_corpus.c`. Classes que só existem para o app
carregar (fachadas) são marcadas com `cx_mark_stub_class`: contam como presentes, mas são **stub**.

**O teste de host.** Cada família de API ganha um teste que roda no host, sem o kernel. O padrão é
[tools/libc_corpus3_hosttest.sh](../../../tools/libc_corpus3_hosttest.sh): compila o `.c` do libSystem com `zig cc`
freestanding, renomeia os símbolos para `mos_*` com `llvm-nm` e `objcopy --redefine-syms`, e liga com um teste que
compara com a libc do host. O teste entra no [tools/build.sh](../../../tools/build.sh) pela função `ht`:

```bash
ht "$ROOT/tools/libc_corpus3_hosttest.sh" ht_bash "$OUT/libc-corpus3-hosttest"
```

No macOS, o `ht` pula (com aviso) os scripts que não têm um ramo `Darwin`.

**O teste na VM.** O [userland/tests-corpus/main.m](../../../userland/tests-corpus/main.m) é o `corpusteste`: um Mach-O
x86_64 que o carregador do mOS roda dentro da VM, chamado pelo [userland/teste.c](../../../userland/teste.c) no
autoteste. Ele cobre o que o host não consegue (a libffi na ABI x86_64 num host arm64, o bzip2 dentro do mOS, as
fachadas). Só o `build.ps1 -Tests` compila esse teste.

**A conferência.** A rodada de 22 nov. contou o que fechou com `llvm-nm` nos objetos compilados, não com `grep` no
fonte. Uma lacuna só fecha de verdade quando a próxima varredura não a acusa mais.

## Números mais recentes

Em 14 dez. 2026, o [placar do SDK](../../compat-cobertura.md) encontrou 6.802/6.802 símbolos importados por
94 binários de três pacotes Electron. O [recorte SwiftUI](../../frente-swiftui-uikit.md#estado) mede outra lista,
com 357/390 nomes presentes. Os dois conjuntos diferem do catálogo de 300 apps do `machocheck`.

### Varredura de 21 nov. 2026 (`4da247a6`)

Fonte: [lacunas-por-dono.md](../../lacunas-por-dono.md) e [compat-gaps.md](../../compat-gaps.md).

- **300** apps no manifesto, **294** medidos com Mach-O x86_64, **6** falharam: `devin-desktop` (404),
  `google-chrome` (SHA-256), `google-gemini` (SHA-256), `libndi` (SHA-256), `mullvad-browser` (404), `spotify`
  (SHA-256).
- Pela tabela por app: 12 apps com 0 ausentes, 85 com 10 ou menos, mediana de 34,5 distintos, 3 medidos em arm64.
- Maior total: `microsoft-office`, com 12973 distintos.

| Dono | Símbolos distintos | Apps afetados |
|---|---:|---:|
| `igor` (triagem) | 11063 | 15 |
| `leonardo` | 8652 | 205 |
| `ricardo` | 5936 | 83 |
| `plugin` (não é lacuna) | 2418 | 24 |
| `isabela` | 2100 | 76 |
| `natalia` | 1085 | 56 |
| `eduardo` | 1047 | 136 |
| `patricia` | 696 | 81 |
| `fernanda` | 637 | 36 |
| `app` (não é lacuna) | 572 | 4 |
| `otavio` | 280 | 38 |
| `larissa` | 275 | 105 |
| `mariana` | 242 | 73 |
| `camila` | 221 | 148 |
| `fabio` | 190 | 125 |
| `beatriz` | 187 | 16 |
| `vinicius` | 76 | 11 |
| `renata` | 51 | 24 |
| `felipe` | 16 | 6 |
| `thais` | 13 | 2 |

Símbolos que faltavam em mais apps em 21 nov.: `WKUserScript` 106, `WebView` 102, `WKUserContentController` 96,
`vswprintf` 88, `WebPreferences` 87, `swprintf` 86, e um grupo de SwiftUI (`View`, `Text`, `ModifiedContent`...) em 69.

### A correção de 22 nov. (`8691006d`)

A [rodada de 22 nov.](../../lacunas-rodada-2026-11-22.md) mostrou que a varredura de 21 nov. contava errado:

- **Artefato**: as classes do WebKit (100+ apps), os 69 de SwiftUI, a API do ICU e a do expat apareciam como
  ausentes porque o disco da varredura não tinha `WebKit.framework`, `libicucore.A.dylib` nem `libexpat.1.dylib`. O
  mOS exporta esses nomes. A próxima varredura precisa do `build/esp/mOS` completo como disco.
- **Provável causa no código** (conferida lendo o código, não medida): sem `--disco-todo`, o `machocheck` só aceita do
  disco a libc++, as `libswift*`, a libunwind, a libz, a libcurl, a libcompression, a libsqlite3, a libxml2, o
  CryptoKit e o CoreImage. O `harness.py` só passa `--disco-todo` quando existe `<disco>/Frameworks`, e o
  `tools/build.sh` põe os frameworks do mOS em `esp/mOS/System/Library/Frameworks`. Com `--disco build/esp/mOS`, o
  WebKit, o `libicucore` e o `libexpat` ficam de fora. O `cd3553bd` (17 nov.) registra que o `machocheck` via só
  "CryptoKit/CoreImage (2 arquivos)", o que bate com isso.
- **Lacuna real**: `swprintf` e `vswprintf` (88 apps). Dois commits do mesmo dia tinham tirado as duas cópias.

Descontado o artefato, a rodada fechou os símbolos C/ObjC reais:

| Pedidos por | Antes | Depois |
|---|---:|---:|
| 5 apps ou mais | 460 | 0 |
| 3 apps ou mais | 969 | 73 (todos de Tcl/Tk, o `tkinter` do Python embutido) |
| exatamente 2 apps | 496 | 59 (bibliotecas do próprio app, como `libmimerapi` e `libX11`) |
| total | 6747 | 5000 |

Testes de host da rodada: `libc_corpus3` 11/11, `libc_corpus4` 34/34, libffi 17/17, `services_corpus` 18/18,
readline e CUPS 25/25, `accelerate_corpus` 16/16, `resolv_ns` 10/10, `libarchive` 12/12, compressor bzip2 31/31,
`accelerate_corpus2` 24/24, GLU 8/8, NaturalLanguage 7/7. Na VM (QEMU 11, q35, TCG, 4 CPUs, imagem mínima): o
autoteste deu 443 ok contra 442 do `HEAD` anterior, e o `corpusteste` deu 35/35. O `darwinobjcteste` falha nas duas
imagens (a imagem mínima não tem a libc++abi do disco).

Não houve varredura do corpus depois de 22 nov. Os arquivos `docs/lacunas/*.md` e o `compat-gaps.md` ainda são os de
21 nov., com o artefato dentro.

### O gate

O [tools/corpus/baseline.json](../../../tools/corpus/baseline.json) (21 nov.) guarda os distintos de cada `gate_id`:
`rectangle` 349, `keepingyouawake` 4, `hiddenbar` 0, `mos` 32, `alt-tab` 41. O `harness.py gate` falha se algum
subir.

### Histórico de cobertura

| Data | Commit | Apps medidos |
|---|---|---:|
| 10 nov. | `73a9f38d` | primeira medição do corpus |
| 16 nov. | `4f2a5bf6`, `e77984d2`, `7b6a3db2` | 106, 126, 182 |
| 16–17 nov. | `ac49d6a7`, `dbb5485b` | 250 |
| 21 nov. | `4da247a6` | 294 de 300 |

### Outras métricas

- **Níveis por app** ([meta-compat.md](../../meta-compat.md)): N0 instala, N1 liga (0 ausentes e nenhum stub vazio de
  `sys_zerados.c` ou `swiftui_imports.c`), N2 abre (10 min na VM), N3 cumpre um roteiro, N4 estável. Valem para os
  12 apps de regressão. O placar é do [tools/meta/placar.py](../../../tools/meta/placar.py).
- **Cobertura da API do SDK**: o [tools/sdk-cobertura.py](../../../tools/sdk-cobertura.py) compara os exports do mOS
  com os `.tbd` do SDK do macOS, framework por framework, e usa um corpus de apps só como peso. É a métrica geral desde
  13 dez. ([compat-geral.md](../../compat-geral.md), placar em [compat-cobertura.md](../../compat-cobertura.md)). É
  trabalho em andamento e esta página não repete os números dele.

## O que falta

- Uma varredura nova com o `build/esp/mOS` completo como disco e com `--disco-todo` ligado, para tirar o artefato de
  21 nov. Ela precisa baixar os apps de novo.
- Tcl/Tk (73 símbolos, 3 a 4 apps).
- Os 4867 símbolos pedidos por um app só.
- O que existe mas só devolve erro: processador XSLT, filtros BPF além do vazio, OpenCL, CGPSConverter, SASL,
  Multitouch e IOReport.
- Abrir os apps: símbolo resolvido não quer dizer que o app funciona.

## Divergências encontradas

- **libSystem medido**: o `compat-gaps.md` e o `lacunas-por-dono.md` dizem "build final 4c39ade2 2026-11-17" × a
  mensagem do `4da247a6` diz libSystem `3f6c15e1`. O `4c39ade2` não existe no git atual (o histórico foi reescrito em
  13 dez.). O `3f6c15e1` existe: é o merge #690, de 17 nov. Seguido: `3f6c15e1`, com a data de 17 nov. que os dois
  lados citam. O mesmo vale para o `b810bfc7` citado na rodada de 22 nov.
- **Baseline do Rectangle**: o `cd3553bd` (17 nov.) registra 199 → 88 ausentes ao medir contra `build/esp/mOS` × o
  `4da247a6` (21 nov.) subiu o `baseline.json` de 199 para 349. Os 349 vêm da varredura com o disco incompleto. Seguido:
  o `baseline.json` como está (é o que o gate usa), com esta ressalva.
- **Artefato de 21 nov.**: o `compat-gaps.md` e os `docs/lacunas/*.md` acusam WebKit, SwiftUI, ICU e expat × a rodada
  de 22 nov. diz que esses nomes existem e eram artefato do disco. Seguido: a rodada de 22 nov.
- **Disco da varredura**: o comentário do `varrer-tudo.sh` diz que o disco `build/esp/mOS` traz "os frameworks do
  mOS como CryptoKit, CoreImage e CloudKit" × o `harness.py` só liga `--disco-todo` se existir `<disco>/Frameworks`, que
  o `build.sh` não cria (os frameworks vão para `System/Library/Frameworks`). Seguido: o código; os números de 21 nov.
  ficam com a ressalva.
- **`TIME.md`**: o `harness.py` e cada `docs/lacunas/<dono>.md` citam um `TIME.md` com as frentes × o arquivo não existe
  no repositório. Seguido: a tabela `DONOS` do `harness.py`.
- **`sergio`**: existe na tabela `DONOS` × não há `docs/lacunas/sergio.md` (20 arquivos). Não há lacuna atribuída a
  ele na varredura de 21 nov.
- **`corpusteste`**: o cabeçalho do `userland/tests-corpus/main.m` diz que ele é compilado por "tools/build.sh /
  build.ps1 -Tests" × só o `build.ps1 -Tests` o compila; o `tools/build.sh` não. Seguido: o código.
- **Corpus amplo**: o [compat-geral.md](../../compat-geral.md) (13 dez.) diz que o peso vem hoje de 3 pacotes Electron e
  planeja um corpus de dezenas de apps (C1) × o `tools/corpus/manifest.json` já tem 300 apps com URL e SHA-256. As
  duas medidas são de ferramentas diferentes (`sdk-cobertura.py` × `harness.py`). Registrado, sem escolher.
- **Código por app**: a regra do [CLAUDE.md](../../../CLAUDE.md) de 13 dez. proíbe arquivo com nome de app ×
  `userland/libsystem` ainda tem `vscode_*.c`, `slack_frameworks.c`, `postico_cf.c`, `appkit_postico.c`, `chrome.c`
  e outros. O `compat-geral.md` lista 34 desses arquivos e o plano R1 para movê-los. Seguido: a regra, para código
  novo.
- **`sdk-cobertura.py`**: a tarefa deste manual o tratava como trabalho não rastreado × ele entrou no `0dd748d2`
  (13 dez.), com o `compat-cobertura.md` e o `compat-geral.md`. Seguido: citado como trabalho em andamento, sem os
  números.
