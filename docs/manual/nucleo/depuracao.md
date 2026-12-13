# Depuração e testes do núcleo

Arquivos: [kernel/dev/serial.c](../../../kernel/dev/serial.c), [kernel/lib/printf.c](../../../kernel/lib/printf.c)
(`kprintf`, `panic`, buffer do log), [kernel/arch/cpu.c](../../../kernel/arch/cpu.c) (`exc_panic`),
[kernel/fs/bootlog.c](../../../kernel/fs/bootlog.c), [kernel/proc/xtrace.c](../../../kernel/proc/xtrace.c),
[kernel/proc/tracepoint.c](../../../kernel/proc/tracepoint.c), [kernel/ui/appguard.c](../../../kernel/ui/appguard.c).
Ferramentas: [tools/kernel-map.ps1](../../../tools/kernel-map.ps1), [tools/ler-boot-log.py](../../../tools/ler-boot-log.py).

## Para onde vai o log

`kprintf` formata até 512 bytes, desliga as interrupções e escreve cada caractere em três lugares:

| Destino | Detalhe |
|---|---|
| Porta serial COM1 (`0x3F8`) | 115200 baud, 8N1, FIFO ligado; `\n` vira `\r\n`. Se a porta não existe (`inb(COM1+5) == 0xFF`), a escrita é ignorada. Cada caractere espera até 100000 leituras pelo transmissor vazio |
| `klog_buf` (32 KiB) | buffer na RAM que o app Console mostra (`dmesg`); ao encher, descarta a metade mais velha |
| `\EFI\mOS\boot.log` | só num PC instalado pelo instalador (ver abaixo) |

No QEMU a serial é o meio principal: os autotestes imprimem nela e os scripts de teste a leem. Como `kprintf`
desliga as interrupções e a serial é síncrona, **log em excesso deixa o sistema lento**; os diagnósticos caros
ficam atrás de arquivos-chave (tabela mais abaixo) e muitos avisos têm contador (`avisos < 10`).

## Pânico

Há dois caminhos, e ambos terminam em `cli; hlt` para sempre:

- `panic(fmt, …)`: erro detectado pelo próprio código (por exemplo `PMM: sem espaço para o bitmap`,
  `pilha do kernel estourou: thread …`). Imprime `*** PANIC: <mensagem>`.
- `exc_panic(frame)`: exceção de CPU no ring 0 que nenhum mecanismo recuperou ([arquitetura-x86.md](arquitetura-x86.md)).
  Imprime:

```text
*** EXCEÇÃO: <nome> (vetor V, erro 0xE) em RIP=0x… CR2=0x… [núcleo N]
*** kernel em 0x<base> (RIP-base = 0x<rva>) rax=… rbx=… rcx=… rdx=… rsi=… rdi=…
***   [rsp+K] base+0x<rva>          (até 16 endereços do kernel achados na pilha)
*** XSAVE em rsp: XSTATE_BV … XCOMP_BV …   (só em #GP com a pilha alinhada a 64)
```

Se a falta foi na página de guarda de uma pilha do kernel (`sched_kstack_guard_hit`), o despejo da pilha é pulado:
ela está estourada.

Depois do texto, `panic_screen` (em `kernel/ui/desktop.c`) desenha a tela de pânico e `bootlog_panic` grava o que
falta do log no disco, **nessa ordem**: se o disco travar, a mensagem já está na tela.

### Traduzir um RIP em função

O kernel é PE com base de carga variável. Use o `RIP-base` (o *RVA*) do log:

```powershell
.\build.ps1 -OutDir build-exec ; .\tools\kernel-map.ps1 -OutDir build-exec      # kernel com PDB
.\tools\kernel-map.ps1 -OutDir build-exec -Addr 0x1234,0x5678                     # traduz RVAs
```

`kernel-map.ps1` recompila com `-g` e usa o `dbghelp.dll` do Windows (`SymFromAddr`), então essa tradução só existe
no host Windows. O mesmo formato `base+0x…` aparece em `kfree: ponteiro inválido … (chamado de base+0x…)`.

## Log de boot no PC (`bootlog.c`)

No PC instalado, o instalador deixa `\EFI\mOS\boot.log` pré-alocado com 4 MiB: 2 slots de 2 MiB. O boot N usa o slot
`N mod 2`, começa com `mOS boot <N> <versão>`, copia o que já estava no `klog_buf` e segue com o texto do console.
Ao encher, para com `...[cortado]` (não dá a volta). A gravação vai direto ao driver do disco, em setores inteiros,
só nos clusters que o arquivo já tem: nada de FAT, diretório, tamanho ou data muda. `bootlog_tick` grava os setores
novos cerca de 1 vez por segundo. No primeiro boot em modo seguro, é a única escrita do boot inteiro. Para ler no
Linux: `tools/ler-boot-log.py` ([../../instalar-no-pc.md](../../instalar-no-pc.md)). Se a gravação falha uma vez, o
log de disco é desligado naquele boot (`bootlog: falha ao gravar o log de boot; desligado neste boot`).

## Contenção de falhas dos apps do sistema (`appguard.c`)

Os apps do próprio desktop rodam no ring 0, no laço do BSP. `app_guard_run` os protege:

- **Exceção** (#DE, #BR, #UD, #NM, #GP, #PF, #MF, #AC, #XM) dentro do app: `app_guard_fault` desvia para um
  trampolim que faz `kjmp_go` de volta; só o app é encerrado (as janelas fecham, `on_quit` não roda). #DF, #MC e NMI
  de hardware continuam em pânico.
- **Travamento com interrupções ligadas**: o tique do PIT tira o app depois de 10 s (`hang_ms`).
- **Travamento com interrupções desligadas**: o PIT não chega. Um AP lê o HPET no próprio tique (`app_guard_ap_tick`)
  e, passados 10 s + 3 s da entrada, manda um NMI ao núcleo 0. Se o app desligou as interrupções por conta própria,
  ele é desfeito; se está dentro de uma seção crítica do kernel (`g_irqoff[0] != 0`), não há como desfazer e a tela
  de pânico mostra o nome do app em vez de congelar mudo.

Só se recupera no núcleo 0, em código CPL 0, fora de `par_for` e sem `irq_save` aberto. A memória do app que caiu
vaza de propósito: o estado dele é descartado, não liberado.

## Diagnósticos por arquivo-chave

Criar o arquivo (vazio ou com conteúdo, conforme a linha) na imagem liga o diagnóstico. O kernel consulta o VFS uma
vez e guarda o resultado, então o arquivo precisa estar lá no boot.

| Arquivo | Efeito | Onde |
|---|---|---|
| `/Sistema/Biblioteca/diag-xtrace` | rastreia syscalls: `xtrace <proc> <pid>:<tid> <syscall>(a, b, c) = <res>` ou `= (bloqueou)`. Uma parte do nome do processo por linha; vazio = todos | `xtrace.c` |
| `/Sistema/Biblioteca/diag-tracepoints` | pontos de parada de uma vez em binários sem símbolos (abaixo) | `tracepoint.c` |
| `/Sistema/Biblioteca/log-saida` | loga cada término de processo e cada syscall desconhecida | `process.c` |
| `/Sistema/Biblioteca/stderr-serial` | a saída dos programas também vai para a serial | `process.c` |
| `/Sistema/Biblioteca/despejar-threads` | a cada 30 s, despeja as threads; também liga os logs de sinal (até 400 linhas) e o despejo de pilha no `exit` dos helpers do VS Code | `process.c` |
| `/Sistema/Biblioteca/despejar-falta` | registradores e memória apontada nas 2 primeiras faltas na área de mmap | `sig_fault` |
| `/Sistema/Biblioteca/rastrear-munmap` | cada `mmap`/`munmap` com faixa e topo | `process.c` (`rastrear_mm`) |
| `/Sistema/Biblioteca/rastrear-arquivos-zig` | syscalls de arquivo do processo `zig` | `process.c` |

### Tracepoints

Formato de cada linha de `diag-tracepoints`:

```text
<parte do nome do processo>|<nome da imagem>|<desl>[*N][@reg|@pilha][,<desl>...]
Renderer|Electron Framework|0x1ced5c8,0x1ced5f5,0x2017084@r14
```

Quando o carregador Mach-O monta um processo com aquele nome, cada imagem com aquele nome recebe um `int3` (`0xCC`)
em `base + (desl − vmin)`, onde `desl` é o endereço que o `llvm-objdump` mostra. No ring 3 o `int3` chega como #GP
(a porta 3 da IDT tem DPL 0). `proc_fault_` pergunta a `tp_hit`: se é um ponto armado, os registradores vão para a
serial (`@reg` despeja 128 bytes a partir do registrador; `@pilha` imprime até 24 endereços pela cadeia de `rbp`), o
byte original volta e a instrução roda. `*N` dispara N vezes, rearmando com passo único (TF e #DB). Até 256 pontos.

### Falta de página não tratada

Quando um processo morre por falta sem tratador, a serial recebe a PTE da página, as palavras da pilha, strings
próximas e a cadeia de `rbp` (`proc_fault_`), antes de `EXC_CRASH`. Recusas de memória aparecem como
`mmap ENOMEM: pid … len … b … c … next …`.

## Mensagens da serial que indicam problema no núcleo

| Mensagem | Significado |
|---|---|
| `smp: o núcleo APIC N não respondeu (parou no estágio S do trampolim)` | AP não subiu; S = 1, 2 ou 3 diz onde parou ([smp.md](smp.md)) |
| `smp: núcleo N não respondeu ao IPI (pendente P)` | shootdown ou kick esperou 200 milhões de voltas e desistiu |
| `sched: thread T "nome" pronta fora da fila (resgatada)` | `sweep_ready` achou thread pronta fora da fila (só a primeira vez é logada): algum caminho escreveu `TH_READY` sem `sched_wake` |
| `swap: slot N inválido ou corrompido na volta` | slot do compressor estragado |
| `jetsam: memória crítica …` / `memorystatus: … passou do limite` | processo morto por memória ([compressor-e-limites.md](compressor-e-limites.md)) |
| `kfree: ponteiro inválido …` | `kfree` de bloco que não é do heap (ou já liberado) |
| `proc: <nome> (pid P): sem pilha para entregar o sinal S` | quadro de sinal não coube na pilha |

## Testes do núcleo e onde rodam

| Tipo | Onde | Quais |
|---|---|---|
| Host (gcc, no `tools/build.sh`, antes do kernel) | Mac/Linux | `cred_host`, `resto_host` (cred, fdshare, fileport, commpage, swap, vmcomp), `vmcomp_host`, `futexq_host`, `vmpolicy_host`, `procinfo_host`, `machports_host`; `sysctl_host` só em host x86_64 |
| Host, fora do build | à mão | `smpperf_host` (QoS, faixas, máscara de shootdown) |
| Unidade no boot | VM, `build.ps1 -UnitTests` (`-DMOS_UNIT_TESTS`) | `unit_tests_run` em `kernel/fs/unit_tests.c`, autoteste de `appguard`; resultados na serial como `unit:` |
| Autoteste na VM | QEMU, `run.ps1` (`-smp 4`), imagem gerada com `build.ps1 -Tests` (traz `/Sistema/Programas/.autoteste`) | `userland/teste.c` dispara `smpteste`, `swapteste`, `mmshared`, `orfaoteste`, `parateste`, `limiteteste`, `unixipc`, `sinaisteste` e outros; `proc_init` também roda `account_selftest`, o autoteste do shell (espera `teste-sh: OK (13/13 trechos, código 7)`) e `smpteste` |
| Hardware real | PC | sem registro de resultado do núcleo no repositório; o README da raiz diz que dispositivos e instalação foram ensaiados só no QEMU/OVMF |

A última suíte completa registrada (TCG, `-smp 4`, [../../kernel-auditoria.md](../../kernel-auditoria.md)): `posixteste`,
`sinaisteste`, `unixipc`, `mmshared`, `parateste` TODOS OK; `dispatchteste` 30/30; `smpteste` OK; 193 linhas `ok` no
`teste`; sem pânico nem pilha estourada. Falharam `sleep 100 ms` e trechos do `teste-sh`, que dependem do relógio e
também falham na `main` sob TCG com o host carregado (o `sleep` mediu 101 ms no KVM e de 1440 a 30754 ms no TCG).
