# Atualização do sistema

Um mOS instalado, ou um pendrive Live com persistência, se atualiza no lugar: baixa só os arquivos que mudaram, confere cada
um e troca tudo no próximo reinício. Código: [kernel/fs/update.c](../../../kernel/fs/update.c),
[kernel/include/update.h](../../../kernel/include/update.h). O documento antigo [../../atualizacao.md](../../atualizacao.md)
traz o registro do teste em QEMU e os comandos para Windows. Esta página resume e acrescenta os limites.

## Quando funciona

`update_supported` só aceita os estados `INSTALADO` e `LIVE_PERSISTENTE`, com a gravação do sistema ligada. No Live
efêmero, no `PRIMEIRO_BOOT` e com a origem `AMBIGUOUS`, não há atualização
([live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md#estados-do-sistema)).

## Interface

- **Ajustes > Geral > Atualização de Software**: Procurar → Atualizar Agora → Reiniciar Agora. A origem fica em
  `/Sistema/Biblioteca/Preferencias/com.mos.atualizacao.cfg` (`origem=...`).
- **Terminal** (msh): `atualizar procurar <origem>`, `atualizar baixar`, `atualizar` (estado), `atualizar cancelar`.

A origem é `http://host[:porta][/base]`, `https://...` (se o servidor tiver certificado válido para o kernel) ou uma pasta do
VFS, como `/Volumes/MOS` (um pendrive ou imagem do mOS montado).

## O pacote

O pacote tem o mesmo leiaute do payload de instalação: `/mOS/Sistema/Instalacao/manifesto.txt` mais os arquivos nos mesmos
caminhos. O manifesto precisa de duas assinaturas:

- `ASSINATURA-SHA256`: hash de tudo o que vem antes;
- `ASSINATURA-ED25519`: assinatura de tudo até a linha anterior, conferida contra a chave pública que o sistema já tem em
  `/Sistema/Biblioteca/chave-atualizacao.pub`.

O cabeçalho traz a versão no 4º campo: `mOS-MANIFESTO-1 <n> <bytes> 0.1-AAAAMMDD.HHMM-<commit>`. A verificação Ed25519
([kernel/include/ed25519_impl.h](../../../kernel/include/ed25519_impl.h), no estilo do TweetNaCl) recusa `S >= L`. O doc antigo
registra que ela foi conferida byte a byte contra o `crypto` do Node.

### A chave

O `mkimg` recebe a semente Ed25519 por `--key` e põe a chave pública no payload ([imagem-mkimg.md](imagem-mkimg.md)). O
`tools/build.sh` e o `build.ps1` usam `MOS_CHAVE_ATUALIZACAO` ou, por padrão, `tools/chave-atualizacao.semente`, **que está
versionada no repositório**. Consequência: **qualquer pessoa com acesso ao repositório consegue assinar um pacote que os
sistemas instalados com a chave padrão aceitam.** Para um sistema que deva aceitar só pacotes seus, gere a imagem com outra
semente fora do repositório (`MOS_CHAVE_ATUALIZACAO=/caminho/semente`). Trocar a semente faz os sistemas instalados com a
antiga recusarem os pacotes novos. Um pacote assinado pode trazer outra chave pública (rotação).

## Fluxo

```mermaid
flowchart TD
    P["Procurar<br/>baixa o manifesto, confere SHA-256 + Ed25519<br/>install_path_allowed em cada caminho<br/>exige o carregador EFI e a chave"] --> C["Comparar<br/>com Atualizacao/instalado.txt e com o conteúdo atual<br/>(SHA-256 em fatias de 25 ms)"]
    C --> B["Baixar<br/>cada arquivo novo: tamanho + SHA-256<br/>gravado em Atualizacao/novos/&lt;i&gt; e relido<br/>plano.txt, manifesto-novo.txt, estado PRONTA"]
    B --> R{"Reiniciar ou desligar<br/>(desktop.c → update_on_shutdown)"}
    R --> A["Aplicar<br/>estado APLICANDO<br/>fat_replace de cada arquivo<br/>carregador EFI por último (origin_loader_path)<br/>remoções, instalado.txt, ultima.txt<br/>apaga a área de trabalho"]
    B -.->|"queda de energia"| BOOT["Próximo boot<br/>persist_load vê PRONTA/APLICANDO<br/>termina antes de carregar a árvore<br/>reinicia se o carregador mudou"]
```

A área de trabalho é `/mOS/Sistema/Atualizacao/`:

| Arquivo | Conteúdo |
|---|---|
| `estado` | `BAIXANDO`, `PRONTA` ou `APLICANDO` |
| `novos/<i>` | cada arquivo baixado, já conferido |
| `plano.txt` | `S <i> <caminho>` (trocar), `D <caminho>` (apagar), `FIM` |
| `manifesto-novo.txt` | o manifesto do pacote |
| `instalado.txt` | o manifesto do que está instalado (gravado pelo instalador e por cada atualização) |
| `ultima.txt` | a versão aplicada por último |

Essa pasta fica fora do VFS: o `persist` não a carrega nem grava, e o payload não pode contê-la (`mkimg` e instalador
recusam). Contas, preferências, pastas pessoais e logs nunca são tocados, porque a mesma política de caminhos do instalador
vale para o pacote.

### Queda de energia

- `fat_replace` troca um arquivo regravando só a entrada de diretório; chamar de novo depois de uma queda termina a troca
  ([sistemas-de-arquivos.md](sistemas-de-arquivos.md#fat-fatc)).
- O plano é gravado antes da primeira troca, e cada linha pode ser repetida.
- Custo conhecido: uma queda entre a troca e o sync da FAT deixa clusters perdidos da versão antiga (espaço, não conteúdo).

## Servir uma atualização

Só existe servidor para Windows: [tools/servir-atualizacao.ps1](../../../tools/servir-atualizacao.ps1). Ele entrega
`build\manifesto.txt` em `/mOS/Sistema/Instalacao/manifesto.txt`, `build\chave-atualizacao.pub` em
`/mOS/Sistema/Biblioteca/chave-atualizacao.pub` e o resto de `build\esp\`. Escuta em `127.0.0.1:8080` (no QEMU, o host é
`http://10.0.2.2:8080`), ou em todas as interfaces com `-Rede`. É HTTP simples, um pedido por vez, só GET, sem TLS.

No macOS e no Linux não há script equivalente no repositório. A alternativa é montar no mOS um pendrive ou uma imagem
nova (`build/mOS.img`) e usar a origem `/Volumes/MOS`.

## Limites

- O conteúdo trafega sem TLS por padrão. A autenticidade vem da assinatura, não do canal.
- Cada arquivo é baixado inteiro na memória (o cliente HTTP aceita, nesses pedidos, exatamente o tamanho do manifesto).
- Não há volta automática para a versão anterior. Um kernel novo que não dá boot precisa do pendrive.
- Sistemas instalados antes do atualizador não têm a chave nem o código e precisam ser reinstalados uma vez.

## Testes

| Teste | Estado |
|---|---|
| QEMU/WHPX, 8 nov. 2026 ([../../atualizacao.md](../../atualizacao.md)): V1 → V2 com kernel alterado, arquivo novo, modificado e removido; VM morta com `PRONTA` e aplicação no boot seguinte; pacote de outra chave recusado; V3 pelo Reiniciar normal | registrado no doc antigo |
| [tools/updimg.c](../../../tools/updimg.c) `trocar`: corta as escritas depois da k-ésima, para todo k, no meio de duas trocas, remonta e confere | não rodado nesta revisão (o comentário de uso é para `zig cc` com alvo Windows) |
| `updimg instalar <img>`: converte uma imagem Live em "instalada" (estado `INSTALADO`, conta `teste` sem senha), só para testes | ferramenta, não teste |
| Hardware real, pendrive Live persistente como alvo, origem `/Volumes/...`, arquivos de centenas de MB | **não testado** |
