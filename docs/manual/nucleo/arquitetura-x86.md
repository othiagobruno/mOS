# Arquitetura x86-64: segmentos, interrupções, FPU e relógios

Arquivos: [kernel/arch/cpu.c](../../../kernel/arch/cpu.c) (GDT, TSS, IDT, PIC, PIT, exceções, FPU),
[kernel/arch/x86.S](../../../kernel/arch/x86.S) (entradas de interrupção, troca de pilha),
[kernel/arch/kjmp.S](../../../kernel/arch/kjmp.S) (setjmp do kernel), [kernel/arch/smp.c](../../../kernel/arch/smp.c)
(LAPIC e HPET; a partida dos núcleos está em [smp.md](smp.md)).

## GDT e TSS

A GDT é fixa e não tem segmentação de verdade (modo longo): os descritores só definem anel e tipo.

| Seletor | Conteúdo |
|---|---|
| `0x00` | nulo |
| `0x08` | código do kernel, 64 bits |
| `0x10` | dados do kernel |
| `0x18` | código do usuário (DPL 3) |
| `0x20` | dados do usuário (DPL 3) |
| `0x28 + 16·cpu` | TSS do núcleo `cpu` (16 bytes cada; `gdt[5 + 2·MAX_CPUS]`, `MAX_CPUS = 64`) |

Cada núcleo tem o seu TSS, e o kernel usa isso de duas formas:

- `rsp0` do TSS é a pilha do kernel da thread que está rodando naquele núcleo; o escalonador o troca a cada
  troca de contexto (`switch_to` em [kernel/proc/sched.c](../../../kernel/proc/sched.c)).
- `this_cpu()` ([kernel/include/kernel.h](../../../kernel/include/kernel.h)) descobre o índice do núcleo lendo o
  seletor do TSS com `str`: `(sel - 0x28) / 16`. Não há `GS` do kernel para isso, porque `GS_BASE` pertence ao
  usuário (TLS do Darwin) e é trocado por thread.

`IST1` aponta para uma pilha separada de 16 KiB (`ist_stack` no BSP; cada AP ganha a sua). Só o NMI (vetor 2) e a
falta dupla (#DF, vetor 8) usam IST: são as duas que podem chegar com a pilha atual estragada.

## IDT e vetores

`idt_init` instala 49 portas do `isr_table` (vetores 0 a 48: exceções 0–31 e as IRQs do 8259 remapeadas em 32–47)
e mais estas:

| Vetor | Uso | Quem envia |
|---|---|---|
| `0x80` | syscall (`int 0x80`), porta DPL 3 (`type 0xEE`) | processos de usuário ([syscalls.md](syscalls.md)) |
| `0xE0` | MSI/MSI-X; até 4 tratadores registrados (`msi_set_handler`/`msi_add_handler`) | NVMe e outros dispositivos |
| `0xF0` | temporizador do LAPIC, 1 ms, só nos APs | LAPIC local |
| `0xF1` | "acorde para par_for": entrada mínima `isr_wake`, só faz EOI | BSP em `par_for` |
| `0xF2` | "olhe o escalonador": TLB pendente, thread nova na fila, thread morta | `rq_put`, `smp_tlb_shootdown`, `smp_kick_proc` |
| `0xFF` | espúria do LAPIC (sem EOI) | LAPIC |

O PIC 8259 é remapeado para 32 (mestre) e 40 (escravo) e começa com máscara `0xFFFB` (tudo mascarado, menos a
cascata IRQ2). `irq_install(irq, h)` registra um tratador e desmascara a linha. As IRQs do PIC só chegam ao BSP.

## O caminho de uma interrupção

Toda entrada (exceção, IRQ, IPI, syscall) passa por `isr_common` em `x86.S`:

```mermaid
sequenceDiagram
    participant CPU
    participant S as isr_common (x86.S)
    participant D as isr_dispatch (cpu.c)
    participant K as sched_post (sched.c)
    CPU->>S: empilha SS, RSP, RFLAGS, CS, RIP (e código de erro)
    S->>S: salva os registradores gerais
    S->>S: reserva 1024 B alinhados a 64 e faz XSAVE ou FXSAVE
    S->>D: call isr_dispatch(frame)
    D-->>S: devolve o frame a restaurar (pode ser de outra thread)
    S->>S: rsp = frame devolvido
    S->>K: call sched_post (na pilha nova: solta as travas)
    S->>S: XRSTOR/FXRSTOR, restaura registradores
    S->>CPU: iretq
```

O ponto que faz o escalonador funcionar está no retorno: `isr_dispatch` **devolve um ponteiro de frame**. Se for o
mesmo, a interrupção volta para quem foi interrompido; se for outro, `isr_common` troca `rsp` para ele e o `iretq`
cai na outra thread. Não existe função `switch()` separada: toda troca de contexto é uma volta de interrupção.
`sched_post` roda já na pilha nova, e é só ali que a trava grande e a trava do escalonador são soltas (o motivo
está em [smp.md](smp.md)).

A área de FPU (constante `FPU_AREA`, 1024 bytes em [kernel/include/proc.h](../../../kernel/include/proc.h)) vai na
própria pilha do kernel, dentro do frame. Antes do `XSAVE` o cabeçalho XSAVE é zerado, porque `XRSTOR` dá #GP com
cabeçalho lixo; `exc_panic` imprime esse cabeçalho quando o pânico é um #GP com a pilha alinhada a 64, justamente
para diagnosticar esse caso.

### O que `isr_dispatch` faz com cada vetor

- **Aninhada na espera pela trava** (`sched_nested()`): só o mínimo (EOI, MSI, IRQ do PIC); exceção aqui é pânico.
- **`0x80`**: tenta `proc_syscall_fast` (sem trava grande). Se ela não atende, pega a trava (`sched_klock`) e chama
  `proc_syscall`.
- **`0xF0`/`0xF2`**: EOI, vigia de apps travados (`app_guard_ap_tick`, nos APs), `cpufreq_ap_tick` e escalonamento.
  Se a trava grande estiver ocupada, o AP escalona mesmo assim com `sched_irq_exit_nobkl`.
- **Exceção vinda do ring 3**: `proc_fault` decide (falta de página, COW, swap, sinal; ver
  [memoria.md](memoria.md) e [ipc-mach-sinais-e-terminais.md](ipc-mach-sinais-e-terminais.md)). Só o processo morre.
- **Exceção no ring 0, NMI, #DF ou #MC (18)**: se for um app do sistema protegido por `app_guard_run`
  ([kernel/ui/appguard.c](../../../kernel/ui/appguard.c)), só ele cai; senão, `exc_panic`.
- **IRQ 0 (PIT)**: além do tratador, `app_guard_watchdog` interrompe app do sistema que passou de 10 s sem voltar.

As funções do escalonador chamadas aqui estão declaradas `__attribute__((weak))` em `cpu.c`, com versões vazias.
Isso deixa o kernel compilar e rodar sem `kernel/proc/` (um núcleo, sem processos); quem liga um teste mínimo do
kernel pode contar com isso.

## FPU, SSE e AVX (`fpu_init`)

Se a CPU tem XSAVE e AVX e a área necessária (CPUID) fica entre 832 e 1024 bytes, `fpu_init` liga
`XCR0 = 0x7` (x87, SSE, AVX) e o kernel salva com `XSAVE`; senão, usa `FXSAVE` (512 bytes). A variável global
`g_use_xsave` registra a escolha. Há um caminho para o WHPX (Hyper-V como acelerador do QEMU), que anuncia AVX
mas recusa ligá-lo: nesse caso o kernel volta ao FXSAVE.

O estado da FPU é salvo em **toda** entrada de `isr_common` e restaurado na saída; não há salvamento preguiçoso
(`CR0.TS`/#NM). A consequência prática: código do kernel pode usar SSE/AVX em qualquer lugar, inclusive em
tratadores de IRQ, sem estragar os registradores do usuário, e cada interrupção custa um XSAVE/XRSTOR.

## Relógios

| Relógio | Configuração | Uso |
|---|---|---|
| PIT 8254 | `pit_init(1000)`: divisor `1193182 / 1000`, IRQ0 no BSP | `timer_ticks()` em milissegundos (`ticks_ms += 1000/hz`); fatias do BSP; `sleep_ms` com `hlt` |
| LAPIC timer | calibrado contra o PIT por 50 ms, divisor 16; periódico de 1 ms no vetor `0xF0` | tique e fatias dos APs |
| HPET | lido da tabela ACPI `HPET`; contador principal ligado (`ENABLE_CNF`) | `hpet_ns()`: tempo em ns que anda com interrupções desligadas; `udelay` na partida dos APs; vigia do app travado (`app_guard_ap_tick`); ritmo de quadro do desktop |

O HPET é opcional: sem a tabela, `hpet_ns()` devolve 0 e a serial mostra `hpet: ausente`. O LAPIC também: sem
MADT, `smp_init` loga `smp: sem tabela MADT, um núcleo` e o sistema segue só com o PIT.

## setjmp do kernel (`kjmp.S`)

`kjmp_set`/`kjmp_go` salvam e restauram todos os registradores preservados pela ABI Win64, inclusive `xmm6..15`,
`MXCSR` e a palavra de controle do x87, num buffer de 256 bytes. O único usuário é
[kernel/ui/appguard.c](../../../kernel/ui/appguard.c): quando um app do sistema (ring 0, no laço do desktop) dá
#GP, #PF, #UD, #DE, #BR, #NM, #MF, #AC ou #XM, `app_guard_fault` troca o `rip` do frame por um trampolim que faz
`kjmp_go` de volta ao ponto de entrada do app, e o desktop continua. Só vale no núcleo 0, fora de `par_for` e sem
nenhuma seção `irq_save` aberta (`g_irqoff[0] == 0`).

## Estado de teste

| Item | Situação |
|---|---|
| GDT/IDT/TSS por núcleo, FXSAVE/XSAVE | exercitados em todo boot de VM; sem teste unitário próprio |
| `app_guard` (exceção e watchdog) | autoteste de unidade em `appguard.c` (`#ifdef MOS_UNIT_TESTS`): confere que um laço infinito é interrompido entre 300 ms e 2 s com o limite reduzido do teste |
| HPET ausente / MADT ausente | caminhos de recuo existem no código; não há registro de execução nessas condições |
| x2APIC | `smp_init` só lê o bit do MSR `0x1B`; o LAPIC é sempre acessado por MMIO. Modo x2APIC não é usado |
