# Boot: do firmware UEFI ao laço do desktop

O mOS não tem bootloader separado. O kernel inteiro é um único executável PE/UEFI (`EFI/BOOT/BOOTX64.EFI`),
compilado com `zig cc -target x86_64-uefi-msvc`. O firmware carrega esse arquivo e chama `EfiMain`; o mesmo
binário, depois de `ExitBootServices`, vira o kernel. Por isso o kernel inteiro usa a convenção de chamada
Microsoft x64 (argumentos em `rcx`, `rdx`, `r8`, `r9`, 32 bytes de *shadow space*), e não a System V: quem
escreve assembly que chama C (por exemplo [kernel/arch/x86.S](../../../kernel/arch/x86.S)) precisa seguir a ABI
do Windows.

## Visão geral

```mermaid
flowchart TD
    FW["Firmware UEFI carrega BOOTX64.EFI"] --> EM["EfiMain<br/>kernel/boot/efi_main.c"]
    EM --> WD["SetWatchdogTimer(0): desliga o watchdog do firmware"]
    WD --> VID["setup_video: escolhe modo GOP"]
    VID --> ACPI["find_acpi: RSDP (ACPI 2.0 antes de 1.0)"]
    ACPI --> LF["load_files: copia a pasta mOS do volume para a RAM"]
    LF --> STK["AllocatePages: pilha de 1 MiB"]
    STK --> EBS["GetMemoryMap + ExitBootServices<br/>até 8 tentativas"]
    EBS --> MAP["Converte o mapa de memória em regions[]"]
    MAP --> SW["boot_switch_stack(topo - 64, kmain)"]
    SW --> KM["kmain<br/>kernel/main.c"]
    KM --> DR["desktop_run: o BSP vira o laço do desktop"]
```

## Fase 1: com o firmware ainda ativo ([kernel/boot/efi_main.c](../../../kernel/boot/efi_main.c))

Tudo o que precisa do firmware acontece aqui, porque depois de `ExitBootServices` não há mais serviços de boot.
O resultado é uma estrutura `boot_info_t` (declarada em [kernel/include/kernel.h](../../../kernel/include/kernel.h),
global `g_boot`) que o resto do kernel lê.

### Vídeo (`setup_video`)

Usa o GOP (Graphics Output Protocol). Percorre os modos e escolhe o primeiro, nesta ordem de preferência, que o
firmware oferece: 1440×900, 1680×1050, 1280×800, 1920×1080, 1920×1200, 1366×768, 1280×1024, 1024×768. Só aceita
modos com `PixelFormat ≤ 1` (RGB ou BGR de 32 bits; o modo só-*blt* e as máscaras arbitrárias são recusados). Se
nenhum da lista existe, pega o de maior área com largura ≤ 1920. O endereço e o *stride* do framebuffer vão para
`g_boot->fb`. Esse framebuffer é o que o desktop desenha até um driver de GPU assumir.

### ACPI (`find_acpi`)

Procura nas tabelas de configuração do sistema o GUID da ACPI 2.0; a 1.0 só é usada se a 2.0 não aparecer. O
ponteiro do RSDP fica em `g_boot->rsdp`; quem interpreta as tabelas é `acpi_init` (MADT e HPET são lidas depois
por [kernel/arch/smp.c](../../../kernel/arch/smp.c)).

### Arquivos do sistema (`load_files`, `load_dir`)

O mOS não lê o disco durante o boot inicial: copia para a RAM tudo o que está em `\mOS\` no volume FAT e entrega a
lista ao VFS. A busca do volume tem três tentativas, em ordem:

1. o volume do próprio executável (`EFI_LOADED_IMAGE_PROTOCOL.DeviceHandle`). O comentário no topo do arquivo
   registra que o GUID desse protocolo estava errado antes, e o passo sempre falhava;
2. qualquer volume com `SIMPLE_FILE_SYSTEM` que tenha a pasta `\mOS`;
3. `LocateProtocol` sem handle (origem desconhecida).

A mensagem `mOS: volume encontrado, N entradas carregadas de \mOS` (ou `NAO encontrado`) sai no console do
firmware. Além dos arquivos, guarda três *device paths* (`boot_dp`, `files_dp`, `loader_fp`, até 256 bytes cada),
que `origin_resolve` usa depois para descobrir de que disco o sistema veio.

| Limite do carregador | Valor | Onde |
|---|---|---|
| Entradas (arquivos + diretórios) | 64 (`MAX_BOOT_FILES`); as excedentes são ignoradas sem aviso | `kernel.h`, `load_dir` |
| Tamanho de um arquivo | < 512 MiB; maiores são pulados | `load_dir` |
| Profundidade de subpastas | 6 níveis | `load_dir` (`depth > 6`) |
| Regiões do mapa de memória | 512 (`regions[512]`), já fundidas | `kernel.h`, `EfiMain` |
| Pilha inicial do kernel | 1 MiB (256 páginas, `EfiLoaderData`) | `EfiMain` |

Cada arquivo vai para páginas `EfiLoaderData` alocadas pelo firmware. Diretórios também entram na lista, com
`size = ~0`, para que o VFS recrie a árvore.

### Saída do firmware

`GetMemoryMap` e `ExitBootServices` são repetidos até 8 vezes: alocar o buffer do mapa muda o mapa, e o firmware
recusa a saída se a chave (`key`) estiver velha. Se as 8 falham, a tela mostra `mOS: falha em ExitBootServices`
e a CPU fica em `hlt`.

O mapa é convertido em `regions[]` (função `map_type`), fundindo descritores contíguos do mesmo tipo:

| Tipo UEFI | Tipo do mOS |
|---|---|
| `EfiConventionalMemory` | `MEM_FREE` |
| `EfiBootServicesCode/Data` | `MEM_BOOTSVC` (devolvida ao alocador por `pmm_reclaim_boot`) |
| `EfiLoaderCode/Data` (kernel, pilha, arquivos de `\mOS`) | `MEM_KERNEL` |
| `EfiACPIReclaimMemory`, `EfiACPIMemoryNVS` | `MEM_ACPI` |
| `EfiMemoryMappedIO(PortSpace)` | `MEM_MMIO` |
| demais | `MEM_RESERVED` |

Por fim `boot_switch_stack` ([kernel/arch/x86.S](../../../kernel/arch/x86.S)) troca `rsp` para o topo da pilha
nova (menos 64 bytes) e chama `kmain`. O firmware usa a identidade física=virtual, e o kernel continua com ela
(ver [memoria.md](memoria.md)); por isso nada precisa ser relocado.

## Fase 2: `kmain` ([kernel/main.c](../../../kernel/main.c))

A ordem das chamadas é a ordem das dependências. A tabela mostra o que cada etapa do núcleo exige da anterior;
as etapas de dispositivos estão resumidas.

| # | Chamada | Por que neste ponto |
|---|---|---|
| 1 | `serial_init` | COM1 a 115200 baud: tudo o que vem depois já pode logar ([depuracao.md](depuracao.md)) |
| 2 | `kprintf` do banner | versão `MOS_VERSION` (`0.1 "Dunas"` em `kernel.h`) |
| 3 | `gdt_init`, `idt_init` | sem IDT uma exceção vira *triple fault* ([arquitetura-x86.md](arquitetura-x86.md)) |
| 4 | `fpu_init` | define FXSAVE ou XSAVE antes de qualquer troca de contexto |
| 5 | `pic_init` | remapeia o 8259 para 32..47, tudo mascarado menos a cascata |
| 6 | `pmm_init`, `paging_init` | bitmap de páginas físicas e tabelas próprias (sai das tabelas do firmware) |
| 7 | `pmm_reclaim_boot` | devolve a memória `MEM_BOOTSVC`, agora que as tabelas do firmware não são usadas |
| 8 | `swap_init`, `heap_init` | piso de memória e zona do compressor; `kmalloc` passa a existir |
| 9 | `pit_init(1000)`, `sti` | tique de 1 ms; `timer_ticks()` começa a andar |
| 10 | `srand32(rdtsc)`, `acpi_init`, `pci_init` | ACPI antes do PCI (roteamento, MCFG) |
| 11 | `gpu_init`, `ps2_init`, `usb_init`, `ahci_init`, `nvme_init` | discos antes do VFS |
| 12 | `origin_resolve`, `vfs_init`, `dfs_mount_all`, `storage_mount_all` | árvore de arquivos montada a partir dos arquivos do boot e dos discos |
| 13 | `audio_init`, `net_init`, `wifi_init`, `bt_init`, `gpu_late_init` | firmware da GPU vem do VFS |
| 14 | `unit_tests_run` | só com `-DMOS_UNIT_TESTS` (`build.ps1 -UnitTests`), [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c) |
| 15 | `smp_init` | LAPIC, HPET e núcleos extras ([smp.md](smp.md)); antes disso o sistema é monoprocessado |
| 16 | `nvme_smp_ready`, `ahci_smp_ready` | filas por CPU e MSI no LAPIC recém-mapeado |
| 17 | `proc_init` | escalonador e o primeiro processo (`/Sistema/Programas/init`) |
| 18 | `vm_pageout_start` | thread do relógio de páginas e do compressor ([compressor-e-limites.md](compressor-e-limites.md)) |
| 19 | `kprintf("Boot concluído em %llu ms…")` | o número é `timer_ticks()`, contado desde o `pit_init` (não inclui o firmware) |
| 20 | `desktop_run` | não retorna: o BSP vira a thread 0, "desktop" |

Duas consequências dessa ordem que confundem quem chega:

- **Todo o boot até `smp_init` roda num núcleo só**, e até `proc_init` não existe processo nem escalonador. Código
  de driver que dorme (`sleep_ms`) nessa fase usa `hlt` à espera do tique do PIT ([kernel/arch/cpu.c](../../../kernel/arch/cpu.c)).
- **O desktop não é um processo.** Ele é a thread 0 do BSP e roda no ring 0; os processos de usuário só andam
  quando o desktop cede a CPU (ver [processos-e-escalonador.md](processos-e-escalonador.md)).

## O que está testado

| Item | Evidência |
|---|---|
| Boot completo até o desktop no QEMU/OVMF | é o caminho de todos os autotestes de VM (`run.ps1`, `userland/teste.c`); a suíte registrada em [../../kernel-auditoria.md](../../kernel-auditoria.md) passou sob TCG `-smp 4` |
| Boot em PC real | o procedimento está em [../../instalar-no-pc.md](../../instalar-no-pc.md) e o log fica em `\EFI\mOS\boot.log` ([depuracao.md](depuracao.md)); o README da raiz diz que dispositivos e instalação só foram ensaiados no QEMU/OVMF. Não há registro de resultado do núcleo em hardware real no repositório |
| Escolha de modo GOP, 8 tentativas de `ExitBootServices` | sem teste dedicado; só exercitado pelo OVMF |
