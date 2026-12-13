# A imagem de disco: `mkimg`

[tools/mkimg.c](../../../tools/mkimg.c) gera a imagem gravável num pendrive (`build/mOS.img`) e o disco de dados
(`build/apps.img`). É C portátil (POSIX e Windows), compilado pelo próprio build. Não monta nada nem precisa de root: escreve
GPT, FAT32 e diretórios direto no arquivo.

## Uso

```
mkimg <saida.img> <dir> <MiB> [--live-overlay <dir>] [--test-overlay <dir>] [--key <semente>] [--manifest-out <arquivo>] [--versao <texto>]
mkimg <saida.img> <dir> <MiB> --dados <RÓTULO>
```

| Opção | Efeito |
|---|---|
| `<dir>` | o staging: a raiz da futura partição (`EFI/`, `mOS/`). No build, `build/esp` |
| `<MiB>` | tamanho total da imagem |
| `--live-overlay <dir>` | acrescenta arquivos que só podem estar em `/mOS/Users` (no build, [root-live/](../../../root-live/)). Ficam fora do manifesto |
| `--test-overlay <dir>` | como o anterior, mas aceita também `/mOS/Sistema/Biblioteca/Preferencias` (marcador `com.mos.teste.sem-assistente`). **Só para imagens de teste** |
| `--key <semente>` | semente Ed25519 de 32 bytes. Se o arquivo não existe, cria uma nova com `/dev/urandom` (ou `BCryptGenRandom`) e avisa |
| `--manifest-out <arquivo>` | grava uma cópia do manifesto no host e, ao lado, `chave-atualizacao.pub` (o servidor de atualização usa) |
| `--versao <texto>` | uma palavra de até 70 caracteres, gravada no 4º campo do cabeçalho do manifesto |
| `--dados <RÓTULO>` | disco de dados: partição Microsoft basic data, rótulo de 1 a 11 caracteres `[A-Z0-9_-]`. Não aceita overlay, chave nem manifesto, e recusa um staging com `mOS/` na raiz |

## Leiaute

```mermaid
flowchart LR
    subgraph IMG["mOS.img (tamanho = MiB)"]
        direction LR
        L0["LBA 0<br/>MBR protetor<br/>tipo 0xEE"]
        L1["LBA 1<br/>GPT primária<br/>cabeçalho"]
        L2["LBA 2–33<br/>128 entradas<br/>de 128 bytes"]
        GAP["LBA 34–2047<br/>vazio"]
        P["LBA 2048 … fim − 34<br/>partição 'mOS'<br/>tipo ESP (ou basic data com --dados)"]
        B1["fim − 33 … fim − 2<br/>entradas<br/>de backup"]
        B2["último LBA<br/>GPT de backup<br/>cabeçalho"]
        L0 --- L1 --- L2 --- GAP --- P --- B1 --- B2
    end
    subgraph FAT["dentro da partição: FAT32 rótulo 'MOS'"]
        direction LR
        F0["setor 0<br/>boot sector"]
        F1["setor 1<br/>FSInfo"]
        F6["setores 6–7<br/>cópia do boot<br/>e do FSInfo"]
        FT["setor 32 …<br/>FAT 1 e FAT 2"]
        D["dados<br/>clusters de 1 KiB<br/>(2 setores)"]
        F0 --- F1 --- F6 --- FT --- D
    end
    P --> FAT
```

Detalhes conferidos no código:

- partição única, do LBA 2048 até `total − 34`, com nome GPT "mOS" (ou o rótulo de `--dados`) e GUIDs aleatórios;
- FAT32 com 512 bytes por setor, 2 setores por cluster (`SPC 2`), 32 setores reservados, 2 FATs, boot sector de backup no
  setor 6, rótulo `MOS` (ou o de `--dados`), OEM `MOS 0.1`;
- nomes longos em LFN, convertidos de UTF-8 para UTF-16. O teste [tools/mkimg-nomes-teste.sh](../../../tools/mkimg-nomes-teste.sh)
  registra 13/13 (acentos, CJK, emoji, 80 caracteres) no doc antigo [../../dual-boot.md](../../dual-boot.md). Antes da correção,
  a imagem gravava cada byte de UTF-8 como uma unidade UTF-16;
- a imagem é escrita por deslocamento num arquivo esparso. Nunca fica inteira na RAM.

## O que entra

1. **Staging** (`<dir>`), lido inteiro. `canon_fw_links` reescreve para `#mOS-link:<alvo>` os textos curtos que são só um
   caminho dentro de `.framework` (o formato que um checkout no Windows deixa no lugar do symlink, ver
   [vfs.md](vfs.md#links)).
2. `validate_staging` **recusa** as áreas pessoais e de estado: `/mOS/Users`, `/mOS/Sistema/Biblioteca/{Usuarios, Logs,
   Preferencias, estado-sistema}`, `/mOS/Sistema/Instalacao`, `/mOS/Sistema/Atualizacao`, `/mOS/tmp`, `/mOS/Volumes`,
   `.conta`, `.log`, `.Lixeira`, `.DS_Store`, `Thumbs.db`, caminhos com `..`, `\` ou `//`. A lista é a mesma de
   `install_path_allowed` do instalador.
3. Com `--key`: a chave pública vai para `/mOS/Sistema/Biblioteca/chave-atualizacao.pub` (erro se o staging já tiver uma).
4. **Manifesto** `/mOS/Sistema/Instalacao/manifesto.txt`: todos os arquivos do staging, ordenados por caminho, com
   SHA-256 e tamanho, inclusive `/EFI/BOOT/BOOTX64.EFI` (obrigatório: sem ele, erro) e a chave pública. Depois vem
   `ASSINATURA-SHA256` e, com chave, `ASSINATURA-ED25519`. A assinatura é verificada logo depois de feita. Formato em
   [live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md#o-instalador-kernelfsinstallc-installh).
5. `/mOS/Sistema/Biblioteca/estado-sistema` com `LIVE`, fora do manifesto.
6. Overlays: Live (`/mOS/Users` apenas) e de teste (`/mOS/Users` e `Preferencias`). Ficam fora do manifesto. Um arquivo
   do overlay que colide com o payload é erro.

Por isso o instalador nunca copia o conteúdo dos overlays, e a imagem de release não pode ter o marcador de teste.

## Segurança da geração

- O `mkimg` apaga a `<saida>` antiga **antes** de começar (fail-closed): se o build falhar, não sobra uma imagem velha para
  ser gravada por engano.
- Escreve em `<saida>.parcial` e só renomeia no fim. Morte por sinal (OOM, timeout) remove o parcial (`atexit`).

### A semente versionada

O comentário de `load_key` diz que a semente fica "num arquivo FORA do repositório". **Hoje ela está no repositório:**
`tools/chave-atualizacao.semente` (32 bytes) é versionada e é o padrão do [tools/build.sh](../../../tools/build.sh)
(`KEY=${MOS_CHAVE_ATUALIZACAO:-$ROOT/tools/chave-atualizacao.semente}`) e do `build.ps1`. Quem tem o repositório pode
assinar atualizações aceitas por todo sistema gerado com a chave padrão ([atualizacao.md](atualizacao.md#a-chave)).

## Como o build chama

No fim do [tools/build.sh](../../../tools/build.sh):

```sh
VER="0.1-$(date +%Y%m%d.%H%M)-<commit curto>"
MIB = (bytes de build/esp + bytes de root-live) × 5/4, arredondado para cima em MiB, mínimo 128, múltiplo de 16
mkimg build/mOS.img build/esp $MIB --live-overlay root-live --key $KEY --manifest-out build/manifesto.txt --versao $VER
```

A soma de bytes usa `find -printf`, que é do GNU findutils. Depois o build roda `tools/verificar-imagem-apps.py` e
`tools/verificar-imagem-arm64.py`. O segundo faz o build falhar se reprovar.

O disco de apps sai de `tools/build-apps-img.sh` com `mkimg build/apps.img <árvore> <MiB> --dados MOS-APPS`
([volumes-externos.md](volumes-externos.md#o-disco-de-apps-appsimg)).

## Testes

| Teste | Estado |
|---|---|
| [tools/mkimg-nomes-teste.sh](../../../tools/mkimg-nomes-teste.sh) | 13/13 segundo [../../dual-boot.md](../../dual-boot.md); precisa de `mtools`, não rodado aqui |
| [tools/test-mkimg-ls.sh](../../../tools/test-mkimg-ls.sh) (imagem + Launch Services) | não rodado nesta revisão |
| `instalar-dual-boot-teste.sh` lê uma imagem real do `mkimg` pelo `mtools` | 23/23 segundo o doc antigo |
