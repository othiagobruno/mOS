# Live, Live com persistência e instalação

Esta página tem duas partes. A primeira é para quem só quer gravar o pendrive e usar ou instalar o mOS. A segunda explica,
para quem desenvolve, como o sistema decide onde pode gravar e como o instalador funciona.

## Parte 1: gravar o pendrive e instalar

### Antes de começar

- O mOS roda em PCs x86_64 com firmware **UEFI**. O carregador não é assinado: **desligue o Secure Boot**.
- Discos que o mOS enxerga: SATA (AHCI), NVMe e USB mass storage. Outros controladores (virtio, por exemplo) não aparecem.
- A senha da conta **não cifra o disco**. Quem tira o disco e o lê em outro computador lê seus arquivos.
- Instalar **apaga o destino escolhido**. Faça backup antes.
- A instalação pelo assistente foi testada em QEMU (SATA → NVMe, com o disco instalado dando boot sozinho, segundo
  [../../gap-ravynos.md](../../gap-ravynos.md)), antes do modo seguro do primeiro boot descrito abaixo. O roteiro para hardware
  real está em [../../roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md) e não traz registro de instalação
  completa. Trate o hardware real como experimental.

### 1. Gravar o pendrive

O build (`tools/build.sh` ou `build.ps1`) gera `build/mOS.img` e `build/esp/`.

**Opção A, a imagem (recomendada).** Grave `build/mOS.img` no pendrive inteiro com o Rufus em **modo DD**, com o
balenaEtcher ou, no macOS/Linux, com `dd`:

```sh
# confira o dispositivo com "diskutil list" (macOS) ou "lsblk" (Linux): o pendrive inteiro será apagado
sudo dd if=build/mOS.img of=/dev/rdiskN bs=4m      # macOS (Linux: of=/dev/sdX bs=4M status=progress)
```

Só a opção A leva o manifesto de instalação, a chave de atualização e os arquivos de exemplo da sessão Live. **Sem a
imagem, o modo "Instalar" fica indisponível.**

**Opção B, copiar arquivos.** Formate o pendrive em FAT32 (GPT ou MBR) e copie o conteúdo de `build/esp/` (as pastas `EFI`
e `mOS`) para a raiz. Dá boot e permite Live e Live com persistência, mas não instalar: o `build/esp/` não tem
`/mOS/Sistema/Instalacao/manifesto.txt`, que só o `mkimg` grava dentro da imagem.

### 2. Dar boot

No menu de boot do firmware (F12, F11, F9 ou Esc, conforme o fabricante), escolha o pendrive em modo UEFI.

O assistente abre antes do login: idioma (Português ou English), teclado (ABNT2 ou US) e o modo.

### 3. Escolher o modo

| Modo | O que grava | Quando aparece |
|---|---|---|
| **Live** | nada. A conta e os arquivos ficam na RAM e somem ao desligar | sempre |
| **Live com persistência** | contas, preferências e arquivos **na própria partição do pendrive** | pendrive USB, origem identificada com segurança, gerador aleatório de hardware (RDRAND/RDSEED), pendrive gravável |
| **Instalar** | o sistema no disco escolhido | origem identificada com segurança e mídia com manifesto válido (opção A) |

Se um modo aparece desabilitado, o assistente diz o motivo. O mais comum: o firmware não entregou um caminho de boot que o
mOS consiga amarrar a um disco ("a origem não foi identificada com segurança"). Nesse caso, só o Live funciona.

Sem RDRAND/RDSEED, o Live efêmero entra sem senha. Nos outros modos, a criação da conta é bloqueada, porque o mOS não cria
uma senha sem um gerador aleatório confiável.

A senha precisa ter de 8 a 60 caracteres. O nome de usuário aceita de 1 a 31 caracteres entre `A-Z a-z 0-9 . _ -`, e não
pode ser `root`, `Shared` nem `Visitante`.

### 4. Instalar

As telas: **Destino → Layout → Formatar antes? → Revisão → Instalação → Concluída**. O mesmo fluxo abre pelo app
"Instalar mOS" (ou Ajustes > Geral > Disco de Inicialização > "Instalar o mOS em outro disco"), mas só quando o sistema está rodando do pendrive
(Live ou Live com persistência).

| Destino | O que acontece |
|---|---|
| **Disco inteiro** | o disco é apagado e recebe uma GPT nova. Opcionalmente, uma parte vira a partição do mOS e o resto vira uma partição FAT32 "DADOS" (mínimo 64 MiB), que aparece em `/Volumes/DADOS` |
| **Espaço livre** | uma partição nova é criada num espaço livre de um disco GPT válido. As outras partições não mudam |
| **Partição existente** | só serve uma partição do tipo EFI **dedicada**: vazia, ou só com `EFI/BOOT/BOOTX64.EFI` e `mOS/` de uma instalação anterior. Uma ESP com Windows ou Ubuntu é recusada |

"Formatar antes" grava zeros em todo o destino. É lento; sem isso, os dados antigos só deixam de aparecer.

**Antes da primeira gravação, você precisa digitar o identificador do destino**, exatamente como o assistente mostra:

- disco inteiro ou espaço livre: o nome do disco, como `sata0`, `nvme0n1` ou `usb0`;
- partição existente: o disco e a partição, como `sata0p2`.

Tamanho mínimo da partição do mOS: o maior entre 64 MiB e (tamanho do sistema + 25% + 32 MiB). Máximo: 2 TiB − 64 MiB.
O instalador não redimensiona partições e não mexe na NVRAM do firmware. Depois de instalar, escolha o disco no menu de
boot, ou ajuste a ordem de boot no firmware. No fim, o assistente reinicia sozinho em 15 s.

> **Limite conhecido (ver "Primeiro boot do sistema instalado" abaixo):** com o código atual, um disco instalado pelo
> assistente sobe no modo seguro do primeiro boot e **não grava nada**: a conta criada nesse boot fica só na RAM, e o
> estado não avança sozinho para `INSTALADO`. Para uso contínuo hoje, prefira o **Live com persistência** ou o dual boot com
> `--concluir` (abaixo).

### 5. Dual boot com Linux (sem apagar nada)

Para ter o mOS ao lado de um Ubuntu, na ESP que já existe, sem criar nem apagar partições, use
[tools/instalar-dual-boot.py](../../../tools/instalar-dual-boot.py) no próprio Linux ([../../dual-boot.md](../../dual-boot.md)):

```sh
tools/instalar-dual-boot.py --imagem build/mOS.img                                 # simulação: não grava nada
sudo tools/instalar-dual-boot.py --imagem build/mOS.img --gravar --proximo-boot   # instala; pede para digitar o nome da partição (ex.: sda1)
sudo tools/instalar-dual-boot.py --concluir --gravar                              # depois de um 1º boot bom: PRIMEIRO_BOOT -> INSTALADO
sudo tools/instalar-dual-boot.py --imagem build/mOS.img --gravar --atualizar       # troca o sistema e mantém as contas
sudo tools/instalar-dual-boot.py --desinstalar --gravar                            # remove \mOS e \EFI\mOS
```

O script grava só em `\mOS\` e `\EFI\mOS\BOOTX64.EFI` da ESP, põe uma entrada `mOS` **no fim** da BootOrder (o Ubuntu continua
padrão), adiciona `/etc/grub.d/42_mos` e salva antes um backup de `efibootmgr -v` e da lista de arquivos da ESP em
`/var/backups/mos-dual-boot/<data>/`. Ele lê a imagem com o `mtools`, que precisa estar instalado. O teste
[tools/instalar-dual-boot-teste.sh](../../../tools/instalar-dual-boot-teste.sh) registra 23/23 no doc antigo (não rodado
nesta revisão: o Mac usado não tem `mtools`).

---

## Parte 2: como funciona

### Estados do sistema

O arquivo `/Sistema/Biblioteca/estado-sistema` (no disco, `\mOS\Sistema\Biblioteca\estado-sistema`) guarda o estado.
Código: [kernel/fs/persist.c](../../../kernel/fs/persist.c), [kernel/include/sysstate.h](../../../kernel/include/sysstate.h).

| Texto no arquivo | Constante | Quem grava | Gravação no disco do sistema |
|---|---|---|---|
| `LIVE` (ou ausente, ou outro texto) | `SYS_EPHEMERAL` | `mkimg` | desligada |
| `LIVE_PERSISTENTE` | `SYS_LIVE_PERSIST` | `persist_consent_live`, depois do consentimento | ligada |
| `INSTALANDO` | `SYS_INCOMPLETE` | instalador, logo depois de formatar | desligada |
| `PRIMEIRO_BOOT` | `SYS_FIRSTBOOT` | instalador e `instalar-dual-boot.py`, antes de ativar o carregador | **lacrada** (`storage_seal`) |
| `INSTALADO` | `SYS_INSTALLED` | `persist_set_state` no assistente, `instalar-dual-boot.py --concluir`, `updimg instalar` | ligada |

### Origem confiável

Nada grava no disco do sistema se o kernel não souber, com certeza, de que partição veio. `origin_resolve`
([kernel/fs/origin.c](../../../kernel/fs/origin.c), [origin.h](../../../kernel/include/origin.h)) roda uma vez, depois dos
drivers de disco e antes do `vfs_init`. O resultado é `TRUSTED` só se **tudo** isto vale:

1. o *device path* do executável (`boot_dp`) é o mesmo de onde `\mOS\` foi lido (`files_dp`);
2. o *device path* é bem formado, com nó de disco rígido (HD) e assinatura MBR ou GPT;
3. exatamente um disco registrado casa com a identidade física: cadeia PCI mais porta SATA, namespace NVMe ou portas USB
   (o firmware numera as portas USB a partir de 0 e o kernel a partir de 1, `USB_PORT_BIAS`);
4. o disco tem setor lógico de 512 bytes;
5. exatamente uma partição desse disco casa em número, LBA inicial, tamanho e GUID/assinatura;
6. nenhum outro disco tem a mesma assinatura (um clone).

Qualquer dúvida dá `AMBIGUOUS`, com o motivo em `origin_t.why` e no log serial. A sessão fica só na RAM, a persistência e a
instalação ficam bloqueadas e nenhum volume de `/Volumes` pode ser liberado para escrita. Os nós não reconhecidos (ATAPI,
SCSI) marcam `unsupported`. Teste dentro do kernel: `test_origin` em [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c).

`origin_loader_path()` ([loaderpath.c](../../../kernel/fs/loaderpath.c)) lê o caminho do executável no
`LoadedImage->FilePath`. Só aceita `/EFI/<pasta>/<nome>.EFI` em ASCII, sem `..`. Qualquer outra coisa volta ao padrão
`/EFI/BOOT/BOOTX64.EFI`. É esse arquivo que a atualização troca: numa ESP compartilhada com o Ubuntu, o `\EFI\BOOT\BOOTX64.EFI`
é o *shim* dele e não pode ser sobrescrito. Teste: [tools/loaderpath_host.c](../../../tools/loaderpath_host.c), **13/13 no Mac**
nesta revisão.

### Política de escrita

Nenhum disco físico é gravável por padrão. Os drivers AHCI, NVMe e USB conferem `storage_write_ok` no próprio comando de
escrita, e o page cache confere na entrada. Até 8 faixas podem estar liberadas (`MAX_GRANTS`). Detalhes em
[../drivers/armazenamento.md](../drivers/armazenamento.md).

| Quem libera | Faixa |
|---|---|
| `persist` (`authorize`) | só a partição de origem, e só com `INSTALADO` ou `LIVE_PERSISTENTE` |
| Consentimento por volume | só a partição daquele volume ([volumes-externos.md](volumes-externos.md)) |
| Instalador | só as faixas do destino, depois de conferir toda a origem |
| `storage_allow_log` | só os clusters já alocados de `\EFI\mOS\boot.log` |

### Carga do sistema (`persist_load`)

1. Abre só a partição de origem `TRUSTED`, e ela precisa ser FAT com `\mOS\`.
2. Lê `estado-sistema`. **Com `PRIMEIRO_BOOT`, chama `storage_seal()`**: revoga tudo e recusa novas liberações até o fim
   do boot.
3. `bootlog_start` e `fat_set_system`.
4. Com `INSTALADO` ou `LIVE_PERSISTENTE` e uma atualização pendente (`PRONTA`/`APLICANDO`), aplica a atualização
   (`update_boot_apply`) antes de carregar a árvore. Se o carregador foi trocado, reinicia (`acpi_reboot`).
5. `meta_preload` (lê o `.vfsmeta`).
6. `load_tree`: cria os vnodes. Fora de `/Aplicativos`, arquivos de até 1 MiB são lidos já. `/Aplicativos` é carregado por
   último.
7. `meta_apply`.

Se `persist_load` falha, o `vfs_init` usa os arquivos que o carregador UEFI copiou (até 64 entradas).

### Gravação

`persist_enable` (fim do `vfs_init`) só liga a gravação com `INSTALADO` ou `LIVE_PERSISTENTE`. Ligada:

- pastas criadas vão para o disco na hora;
- arquivos alterados são gravados **inteiros** 1,5 s depois da última mudança (`SYNC_DELAY_MS`, `persist_tick`), ou no
  `persist_sync` (desligar e reiniciar);
- `/Volumes`, `/tmp`, `/Sistema/Atualizacao` e o `.vfsmeta` ficam de fora do laço normal (`tracked_path`);
- `persist_tick` também chama `bootlog_tick`, `pcache_tick`, `update_poll`, `vol_tick` e `save_klog`, que regrava
  `/Sistema/Biblioteca/Logs/kernel.log` a cada 5 s.

**Live com persistência** (`persist_consent_live`) exige origem `TRUSTED`, barramento USB (`PHYS_USB`), estado `LIVE` e
`crypto_rng_hw()`. Grava `LIVE_PERSISTENTE`, depois chama `persist_capture_existing` (marca o que foi criado na RAM antes do
consentimento: nós com `mtime != 0` ou sujos) e `persist_sync`. **Não há criptografia.**

### Log de boot

[kernel/fs/bootlog.c](../../../kernel/fs/bootlog.c) grava o log do kernel em `\EFI\mOS\boot.log`, um arquivo de 4 MiB com
2 slots de 2 MiB que se alternam a cada boot. Só reescreve os clusters que já existem: não aloca, não muda tamanho, não
toca em FAT nem diretório. Grava direto no driver, em setores inteiros, cerca de uma vez por segundo e no pânico. Ao encher
o slot, para com `...[cortado]`. Quem cria o arquivo é o `instalar-dual-boot.py`. **O instalador do kernel não cria o
`boot.log`**. Teste: [tools/bootlog_test.sh](../../../tools/bootlog_test.sh), **ok no Mac** nesta revisão ("3 boots, slots
alternados, corte em 2 MiB, nada fora do boot.log"). O log é lido no Linux por `tools/ler-boot-log.py`.

### O instalador ([kernel/fs/install.c](../../../kernel/fs/install.c), [install.h](../../../kernel/include/install.h))

**Payload.** O instalador copia **só** os arquivos listados em `/mOS/Sistema/Instalacao/manifesto.txt`, gerado pelo `mkimg`:

```
mOS-MANIFESTO-1 <n> <bytes> [<versão>]
<sha256> <tamanho> <caminho>        (uma linha por arquivo, ordenadas)
...
ASSINATURA-SHA256 <hash de tudo acima>
ASSINATURA-ED25519 <assinatura>    (lida pela atualização; o instalador só lê a do SHA-256)
```

`install_payload` confere o hash geral, a ordem, a contagem, o total de bytes, a política de caminhos
(`install_path_allowed`, ver [hierarquia-do-sistema.md](hierarquia-do-sistema.md#o-que-o-payload-de-instalação-pode-conter)) e
a presença de `/EFI/BOOT/BOOTX64.EFI`. **Contas, senhas, preferências pessoais e logs nunca são copiados.**

**Recusas antes de qualquer escrita** (`IR_*`): origem não confiável, payload inválido, destino igual à origem, disco
protegido contra gravação, setor lógico diferente de 512, destino pequeno ou grande demais, tabela inconsistente
(`PT_BAD`), GPT sem backup válido, partição que não é ESP, partição não dedicada, espaço que não é livre. A confirmação
digitada precisa ser idêntica a `install_confirm_phrase`. A tabela é relida e comparada com o `snap` (SHA-256 dos
metadados) tirado quando o usuário escolheu o destino. Se o disco mudou, a instalação para sem gravar.

```mermaid
flowchart TD
    A["install_begin<br/>confirmação digitada = install_confirm_phrase<br/>snap da tabela igual"] --> PRE["PRECHECK<br/>confere TODA a origem por SHA-256<br/>só então storage_grant_write das faixas do alvo"]
    PRE -->|"disco inteiro"| Z1{"formatar antes?"}
    Z1 -->|sim| ZERO1["ZERO<br/>zeros no disco todo, fatias de 4 MiB"] --> PART1["PART<br/>gpt_create: ESP 'mOS' (+ 'DADOS')"]
    Z1 -->|não| PART1
    PRE -->|"espaço livre"| PART2["PART<br/>gpt_add_partition"] --> Z2{"formatar antes?"}
    Z2 -->|sim| ZERO2["ZERO<br/>só a partição nova"] --> FMT
    Z2 -->|não| FMT
    PRE -->|"partição existente"| Z3{"formatar antes?"}
    Z3 -->|sim| ZERO3["ZERO<br/>só a partição"] --> FMT
    Z3 -->|não| FMT
    PART1 --> FMT["FORMAT<br/>fat_format FAT32 'MOS' (e 'DADOS')<br/>estado = INSTALANDO"]
    FMT --> COPY["COPY<br/>cada arquivo do manifesto, conferido<br/>(o carregador fica para o fim)"]
    COPY --> PREFS["PREFS<br/>com.mos.sistema.cfg (idioma, teclado)"]
    PREFS --> SYNC["SYNC"]
    SYNC --> VER["VERIFY<br/>relê cada arquivo do destino e confere o SHA-256"]
    VER --> LDR["LOADER<br/>MOSNEW.TMP gravado e conferido<br/>Atualizacao/instalado.txt = manifesto<br/>estado = PRIMEIRO_BOOT<br/>fat_rename para /EFI/BOOT/BOOTX64.EFI<br/>(o único passo que torna o disco inicializável)"]
    LDR --> FIN["FINISH<br/>revoga as liberações"]
```

Uma queda de energia em qualquer ponto antes do `fat_rename` deixa um disco que **não dá boot**, em vez de um sistema
incompleto que pareça completo. `install_status_t.wrote` diz se o erro aconteceu antes de qualquer escrita. O instalador
registra uma linha `install: fase <nome>` por fase no log serial, usada nos testes de queda de energia.

### Primeiro boot do sistema instalado

O que o código faz hoje:

1. O instalador grava `PRIMEIRO_BOOT` ([install.c](../../../kernel/fs/install.c), fase LOADER).
2. No boot do disco instalado, `persist_load` vê `PRIMEIRO_BOOT` e chama `storage_seal()`. A partir daí só a faixa do
   `boot.log` pode ser gravada, e o instalador do kernel não criou esse arquivo.
3. `persist_enable` não liga a gravação nesse estado (o comentário diz "PRIMEIRO_BOOT: modo seguro").
4. O assistente abre no fluxo `FL_FIRSTBOOT` (Usuário → Boas-vindas). `do_create_user` cria a conta na RAM e chama
   `persist_set_state(SYS_INSTALLED)`, que devolve `false` porque a gravação está desligada.
5. No boot seguinte, o estado continua `PRIMEIRO_BOOT` e a conta não existe.

O lacre entrou no commit `5a1198d4` (17 nov. 2026, "Modo seguro do primeiro boot no PC") para o dual boot, em que o
`instalar-dual-boot.py --concluir`, rodado no Linux depois de ler o `boot.log`, troca o estado para `INSTALADO`
([../../instalar-no-pc.md](../../instalar-no-pc.md)). Para um disco instalado pelo assistente do mOS, não existe hoje um
passo equivalente. Os comentários de [install.h](../../../kernel/include/install.h) e [sysstate.h](../../../kernel/include/sysstate.h)
ainda dizem que a conta é criada no primeiro boot. Os testes de atualização contornam isso com `updimg instalar`, que grava
`INSTALADO` direto numa imagem ([atualizacao.md](atualizacao.md)). Essa análise vem da leitura do código. Não foi
reproduzida em QEMU nesta revisão.

### O assistente ([kernel/ui/setup.c](../../../kernel/ui/setup.c))

| Fluxo | Quando | Telas |
|---|---|---|
| `FL_MEDIUM` | estado `LIVE` | Idioma → Teclado → Modo → (Persistência) → Usuário → Boas-vindas, ou → Destino → Layout → Formatar → Revisão → Instalação → Concluída/Falha |
| `FL_FIRSTBOOT` | `PRIMEIRO_BOOT`, ou `INSTALADO`/`LIVE_PERSISTENTE` sem nenhuma conta | (Idioma → Teclado, se não há preferências) → Usuário → Boas-vindas |
| `FL_INSTALLER` | app "Instalar mOS", só em `LIVE` ou `LIVE_PERSISTENTE` com origem `TRUSTED` | Destino → Layout → Formatar → Revisão → Instalação |

`mode_enabled` libera a persistência só com estado `LIVE`, origem `TRUSTED`, USB, RNG de hardware e disco gravável, e a
instalação só com payload válido. Com o marcador `/Sistema/Biblioteca/Preferencias/com.mos.teste.sem-assistente` (posto pelo
overlay de teste do `mkimg`), o Live efêmero pula o assistente e entra como Visitante. A imagem de release não pode ter esse
arquivo: o `mkimg` recusa `Preferencias` no staging e no overlay Live.

### Testes

| Teste | Onde | Estado |
|---|---|---|
| `test_origin`, `test_policy`, `test_payload_policy`, `test_partscan`, `test_gpt_layout`, `test_no_hw_rng` em [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c) | dentro do kernel, `-DMOS_UNIT_TESTS` | não rodados nesta revisão |
| [tools/loaderpath_host.c](../../../tools/loaderpath_host.c) | host | 13/13 no Mac, 13 dez. 2026 |
| [tools/bootlog_test.sh](../../../tools/bootlog_test.sh) | host | ok no Mac, 13 dez. 2026 |
| [tools/instalar-dual-boot-teste.sh](../../../tools/instalar-dual-boot-teste.sh) | host Linux com `mtools` | 23/23 segundo [../../dual-boot.md](../../dual-boot.md); não rodado aqui |
| Instalação pelo assistente | QEMU | SATA → NVMe, disco instalado dá boot sozinho ([../../gap-ravynos.md](../../gap-ravynos.md)), antes do lacre de 17 nov.; hardware real sem registro de instalação completa |
