# Gravar no pendrive e instalar num PC

O `build/mOS.img` é um disco inteiro: GPT, uma partição FAT32 com `EFI/BOOT/BOOTX64.EFI` e `mOS/`, mais o overlay Live e o manifesto. Ele pode ir direto para um pendrive ([tools/mkimg.c](../../../tools/mkimg.c), cabeçalho: "Rufus modo DD, balenaEtcher, dd"). Para pôr o mOS num PC que já tem Ubuntu, sem apagar nada, há o [tools/instalar-dual-boot.py](../../../tools/instalar-dual-boot.py).

O que o assistente faz no primeiro boot (Live, Live com persistência, Instalar) e como funciona a instalação pelo próprio mOS está na área de arquivos do manual: [../arquivos/live-persistencia-e-instalacao.md](../arquivos/live-persistencia-e-instalacao.md).

## Gravar o pendrive

As duas formas abaixo apagam o pendrive. Confira três vezes o dispositivo de destino.

### A imagem inteira (recomendado)

- **Windows:** Rufus em modo DD, ou balenaEtcher, com `build\mOS.img` (README).
- **macOS e Linux:** balenaEtcher, ou `dd`. O repositório não tem script para isso. Os comandos abaixo são os do próprio sistema, não de um script do mOS:

  ```bash
  # macOS: ache o pendrive (ex.: /dev/disk4), desmonte e grave no dispositivo "raw"
  diskutil list
  diskutil unmountDisk /dev/diskN
  sudo dd if=build/mOS.img of=/dev/rdiskN bs=4m

  # Linux: ache o pendrive (ex.: /dev/sdb, o disco, não a partição)
  lsblk
  sudo dd if=build/mOS.img of=/dev/sdX bs=4M conv=fsync status=progress
  ```

### Só os arquivos

Formate o pendrive em FAT32 (GPT ou MBR) e copie o conteúdo de `build/esp/` (as pastas `EFI` e `mOS`) para a raiz (README). Assim não entram o overlay Live nem o manifesto assinado, que o `mkimg` só grava na imagem.

### No firmware do PC

- Boot em modo **UEFI**: o kernel é o próprio `BOOTX64.EFI`, sem GRUB nem carregador de BIOS.
- **Secure Boot desligado**, como pede o README.
- Escolha o pendrive no menu de boot da placa.

O README diz ainda que, se o firmware não entregar um caminho de boot que o mOS consiga amarrar ao disco, a sessão fica só na RAM e a instalação fica bloqueada. Sem RDRAND/RDSEED, o mOS não cria senha.

## Dual boot com o Ubuntu: `tools/instalar-dual-boot.py`

O script roda **no Ubuntu já instalado** e põe o mOS na partição EFI que o Ubuntu usa:

- não cria, move, redimensiona nem formata partição, e não toca na tabela GPT;
- só aparecem duas pastas novas na ESP: `\mOS\`, o sistema, e `\EFI\mOS\`, com o `BOOTX64.EFI` e o `boot.log` de 4 MiB;
- `\EFI\BOOT`, `\EFI\ubuntu` e o resto da ESP não são alterados.

Por padrão o script **só simula**: mostra o plano e não grava nada. Para gravar, é preciso `--gravar` e digitar o nome da partição (ex.: `sda1`). O `--confirmo <nome>` substitui essa digitação.

Comandos (copiados da docstring do script):

```bash
sudo tools/instalar-dual-boot.py --imagem build/mOS.img                 # simulação
sudo tools/instalar-dual-boot.py --imagem build/mOS.img --gravar        # instala (pede o nome da partição)
sudo tools/instalar-dual-boot.py --imagem build/mOS.img --gravar --atualizar   # troca o sistema, mantém as contas
sudo tools/instalar-dual-boot.py --desinstalar --gravar                 # tira o mOS da ESP, da NVRAM e do GRUB
sudo tools/instalar-dual-boot.py --concluir --gravar                    # depois do 1º boot: libera a persistência
```

Outras opções do `argparse`:

| Opção | Efeito |
|---|---|
| `--origem <dir>` | árvore já montada da imagem, no lugar de `--imagem` |
| `--esp <dir>` | ponto de montagem da ESP (padrão `/boot/efi`) |
| `--proximo-boot` | grava BootNext: só o próximo boot vai para o mOS |
| `--sem-nvram` | não cria a entrada na NVRAM (só GRUB) |
| `--sem-grub` | não cria a entrada no GRUB (só NVRAM) |
| `--idioma <pt>` | idioma gravado nas preferências (padrão `pt`) |
| `--teclado <abnt2>` | teclado gravado nas preferências (padrão `abnt2`) |

Para ler a imagem sem montá-la, o script usa o **mtools**. Sem ele, recusa com `falta o mtools (sudo apt install mtools) para ler a imagem sem montá-la`.

### Ordem de gravação e entradas de boot

A ordem de escrita é a mesma do instalador do kernel ([kernel/fs/install.c](../../../kernel/fs/install.c)):

1. estado `INSTALANDO`;
2. cópia de cada arquivo (temporário, fsync, renomear);
3. releitura de todos com SHA-256;
4. preferências e manifesto instalado;
5. carregador gravado como `MOSNEW.TMP` e conferido;
6. estado `PRIMEIRO_BOOT`;
7. por último, o carregador renomeado para `BOOTX64.EFI`.

Uma queda de energia no meio deixa a ESP sem um mOS que dê boot, e o Ubuntu continua bootando.

Entradas de boot:

- **NVRAM.** Uma entrada "mOS" no **fim** da BootOrder, criada com `efibootmgr`. O Ubuntu continua sendo o padrão.
- **GRUB.** Uma entrada "mOS" em `/etc/grub.d/42_mos`, com `update-grub`.

### Primeiro boot em modo seguro

Enquanto o estado for `PRIMEIRO_BOOT`, o kernel não escreve em partição nenhuma do disco: a sessão roda só em RAM. A única escrita é o log, dentro do `\EFI\mOS\boot.log` que o instalador deixou alocado ([docs/instalar-no-pc.md](../../instalar-no-pc.md)). Depois do boot, no Ubuntu:

```bash
sudo python3 tools/ler-boot-log.py            # o boot mais novo
sudo python3 tools/ler-boot-log.py --todos    # e o anterior
sudo python3 tools/instalar-dual-boot.py --concluir --gravar   # só quando o primeiro boot estiver bom: PRIMEIRO_BOOT -> INSTALADO
```

O formato do `boot.log` está em [depuracao.md](depuracao.md#log-de-boot-no-disco).

### Testes do instalador

| Teste | O que confere | Resultado registrado |
|---|---|---|
| [tools/instalar-dual-boot-teste.sh](../../../tools/instalar-dual-boot-teste.sh) | ESP falsa em `/tmp` com os arquivos do Ubuntu; `findmnt`, `lsblk`, `efibootmgr` e `update-grub` são stubs; instala, confere a BootOrder, `--concluir`, atualiza e desinstala | 29/29 em [docs/instalar-no-pc.md](../../instalar-no-pc.md); 23/23 em [docs/dual-boot.md](../../dual-boot.md) (versão mais antiga do teste). **26/29 no Mac em 2026-12-13**, nesta documentação: os 3 casos de "imagem do mkimg" falham porque o Mac não tinha mtools |
| [tools/bootlog_test.sh](../../../tools/bootlog_test.sh) | 3 boots num disco falso, lidos pelo `ler-boot-log.py` | `bootlog: 3 boots, slots alternados, corte em 2 MiB, nada fora do boot.log: ok` no Mac em 2026-12-13 |
| [tools/mkimg-nomes-teste.sh](../../../tools/mkimg-nomes-teste.sh) | nomes longos (acento, CJK, emoji, 80 caracteres) saem iguais pelo mtools | 13/13 em [docs/dual-boot.md](../../dual-boot.md). Precisa de `cc` e mtools |
| [tools/loaderpath_host.c](../../../tools/loaderpath_host.c) | caminho do carregador EFI ([kernel/fs/loaderpath.c](../../../kernel/fs/loaderpath.c)) | 13/13 em [docs/dual-boot.md](../../dual-boot.md) |
