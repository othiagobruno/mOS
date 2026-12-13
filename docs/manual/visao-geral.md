# Visão geral do mOS

O mOS é um sistema operacional x86_64 que dá boot UEFI direto, sem GRUB, desenha um desktop próprio no estilo do Mac e carrega apps de macOS: Mach-O x86_64 de forma nativa e Mach-O ARM64 por um tradutor com interpretador e JIT. A arte é original e a fonte da interface é a Inter (SIL OFL). "Mac" e "macOS" são marcas da Apple Inc.; o mOS não é afiliado nem endossado pela Apple.

![O desktop do mOS no QEMU, depois do assistente do primeiro boot](site/img/desktop-limpo.webp)

*Capturas desta página: `build/mOS.img` de 13 dez. 2026 (HEAD `0dd748d2` mais o trabalho em andamento), QEMU 11.1.3 com TCG no macOS (Apple silicon), perfil padrão do [tools/qemu-mac.sh](../../tools/qemu-mac.sh) (`-cpu Nehalem-v2`, 8 núcleos, 4 GiB), 1440×900. Roteiro das capturas: [tools/qmp-passos.py](../../tools/qmp-passos.py).*

## As camadas

```mermaid
flowchart TB
    subgraph usuario["Ring 3"]
        app["App de macOS (Mach-O x86_64)"]
        arm["App ARM64 → a64rt (interpretador + JIT)"]
        ls["libSystem.mos: libc, ObjC, Foundation, AppKit, CoreGraphics, Metal, WebKit…"]
        prog["Programas do sistema: init, launchd, msh, logd…"]
    end
    subgraph kernel["Ring 0: BOOTX64.EFI"]
        ui["Desktop, window server e os 48 apps nativos"]
        compat["Carregador Mach-O e Launch Services"]
        nucleo["Processos, escalonador, memória, IPC Mach, syscalls int 0x80"]
        drv["Drivers: disco, vídeo, USB, áudio, rede/TLS, Wi-Fi, Bluetooth"]
        fs["VFS: FAT, GPT, HFS+, APFS (leitura), .dmg, page cache"]
    end
    app --> ls
    arm --> ls
    ls -->|int 0x80| nucleo
    prog -->|int 0x80| nucleo
    compat --> nucleo
    ui --> nucleo
    nucleo --> drv
    nucleo --> fs
```

Três decisões de desenho explicam a maior parte do código:

1. **O desktop vive no kernel.** O compositor, o window server e os apps do próprio sistema (Arquivos, Terminal, Horizonte, Calendário…) rodam no ring 0, na thread 0 do núcleo de boot, num laço só. Uma exceção ou um laço infinito num app nativo é pego pela guarda de apps e encerra só aquele app. Detalhes em [interface/](interface/README.md).
2. **O libSystem é um binário só.** Quase todos os frameworks da Apple que o mOS oferece são arquivos C dentro de `userland/libsystem`, compilados num único ELF freestanding (`libSystem.mos`, 23.345 exports em 13 dez.) que vai embutido no kernel. O carregador resolve os imports de cada app contra esses exports. Detalhes em [compatibilidade/](compatibilidade/README.md).
3. **A fronteira é a syscall `int 0x80`.** O mOS não emula as syscalls do XNU no nível da instrução: o libSystem implementa a API (POSIX, Mach, BSD) e fala com o kernel pela ABI própria de [kernel/include/syscall.h](../../kernel/include/syscall.h). Um processo ARM64 traduzido também é inteiro ARM64; o tradutor só cruza para o kernel na syscall. Detalhes em [nucleo/syscalls.md](nucleo/syscalls.md) e [tradutor/](tradutor/README.md).

## Do boot ao desktop

```mermaid
sequenceDiagram
    participant FW as Firmware UEFI
    participant K as BOOTX64.EFI
    participant D as Desktop (núcleo 0)
    participant U as Processos (APs)
    FW->>K: carrega \EFI\BOOT\BOOTX64.EFI
    K->>K: GOP, ACPI, copia \mOS\ para a RAM, ExitBootServices
    K->>K: GDT/IDT, paginação, PMM, SMP (até 64 núcleos)
    K->>K: PCI, discos, USB, rede, áudio
    K->>U: init e launchd
    K->>D: assistente do primeiro boot ou login
    D->>D: laço de quadros no ritmo do monitor
```

No QEMU do Mac, o serial registrou `Desktop pronto em 1418 ms` nesta sessão. O assistente pergunta o idioma, o teclado e o modo (Live, Live com persistência no pendrive, ou instalar), e cria a conta:

| | |
|---|---|
| ![Idioma](site/img/setup-idioma.webp) | ![Modo de uso](site/img/setup-modo.webp) |

A CPU `Nehalem-v2` do perfil rápido não tem RDRAND/RDSEED. Por isso o assistente avisa que não cria senha e a conta do Live fica sem senha. Isso é comportamento do sistema, não da captura ([arquivos/contas-e-seguranca.md](arquivos/contas-e-seguranca.md)).

## O que roda hoje

O manual inteiro separa o que um teste registrou, o que é stub e o que não foi executado. Um resumo por área, com as fontes nas páginas de cada uma:

| Área | Testado (onde) | Limite principal |
|---|---|---|
| Núcleo | SMP, escalonador, futex, swap comprimido: testes de host e autoteste no QEMU | Nenhum registro em hardware real; uma trava grande serializa quase todo o kernel |
| Drivers | e1000, AHCI, NVMe, xHCI, HDA no QEMU; r8169, rtw88, amdgpu (429/429), WPA3-SAE em teste de host | Nenhum driver tem registro de execução numa máquina física; o Wi-Fi conecta só em rede aberta e WPA2-PSK |
| Interface | 20 dos 48 apps nativos abertos, tema claro e escuro, busca: QEMU, nesta sessão (capturas abaixo); guarda de apps: 15 casos de teste de unidade | Sem GPU: todo desenho é na CPU com SSE2 dividido entre os núcleos |
| Arquivos | FAT32, GPT, page cache, Launch Services, instalador: testes de host e QEMU | Keychain cifrado com a chave no mesmo disco; a senha não cifra o disco |
| Compatibilidade | Carregador, chained fixups (41/41), ObjC, C++, dispatch: host e `machotest` | Só 64 bits; o `minos` não é conferido; `@synchronized` não trava |
| Frameworks | AppKit, Foundation, CoreGraphics, WebKit (55/55 no QEMU), OpenGL (203/203 no host) | 2,9% da API do SDK, 65,2% do que o corpus de 94 binários importa (13 dez.) |
| Tradutor | Interpretador: 0 divergências em 153.668 execuções contra o QEMU 11.1 (8 nov.) | O processo ARM64 completo depende das `libswift*` reais, que saem stub no build do Mac |

Apps de terceiros: o Postico 2.3.5 é o primeiro com abertura registrada no QEMU do Mac (22 nov.). VS Code, Cursor, Slack, Claude Desktop e Grok chegaram a telas de login ou ao editor no QEMU com WHPX no Windows, em 6–8 nov., e vários caem no TCG do Mac. A tabela completa, com datas e documentos de origem, está em [frameworks/estado-dos-apps.md](frameworks/estado-dos-apps.md). O mOS não contorna FairPlay: o instalador recusa bundles da Mac App Store.

## Como rodar

```bash
tools/build-mac.sh                               # macOS: prepara o ambiente e roda tools/build.sh
tools/qemu-mac.sh                                # abre build/mOS.img no QEMU com janela
```

No Linux é `tools/build.sh`; no Windows, `.\build.ps1 -Run`. Pré-requisitos, tempos e o que cada etapa produz estão em [desenvolvimento/primeiros-passos.md](desenvolvimento/primeiros-passos.md).

## Galeria

| | |
|---|---|
| ![Launchpad](site/img/app-launchpad.webp) | ![Arquivos](site/img/app-arquivos.webp) |
| ![Terminal com uname e ps](site/img/app-terminal.webp) | ![Horizonte abrindo a Wikipédia por HTTPS](site/img/app-horizonte-wiki.webp) |
| ![Mapas com OpenStreetMap](site/img/app-mapas.webp) | ![Calendário no tema escuro](site/img/escuro-calendario.webp) |
| ![Sobre este mOS](site/img/app-sobre.webp) | ![Busca](site/img/busca.webp) |

A página [site/index.html](site/index.html) traz todas as capturas e esta visão geral num formato para mostrar a quem não vai ler o código.
