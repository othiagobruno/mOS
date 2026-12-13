# Vários núcleos: partida dos APs, travas, IPIs, TLB e `par_for`

Arquivos: [kernel/arch/smp.c](../../../kernel/arch/smp.c) (MADT, LAPIC, partida, `par_for`, S3),
[kernel/arch/smp_tramp.S](../../../kernel/arch/smp_tramp.S) (trampolim de 16 bits),
[kernel/proc/sched.c](../../../kernel/proc/sched.c) (trava grande, trava do escalonador, IPIs de TLB),
[kernel/include/smp_perf.h](../../../kernel/include/smp_perf.h) (cálculos puros testáveis no host).
Doc anterior: [../../smp.md](../../smp.md) (desatualizado em pontos listados no [README](README.md#divergências-encontradas)).

## Quem roda onde

| Núcleo | O que roda |
|---|---|
| BSP (núcleo 0) | o laço do desktop (thread 0, ring 0), as IRQs do PIC (PIT, PS/2), as threads do kernel (rede, USB, áudio, `vm_pageout`) e, quando o desktop fica ocioso, threads de usuário |
| APs (1..63) | só threads de usuário; quando não há nenhuma, a thread ociosa do núcleo atende trabalhos de `par_for` |

Threads do kernel são presas ao BSP pela função `admit` em `sched.c` (`!t->proc && cpu != 0` recusa). Até 64
núcleos (`MAX_CPUS`, [kernel/include/kernel.h](../../../kernel/include/kernel.h)).

## Partida dos APs (`smp_init`)

```mermaid
sequenceDiagram
    participant BSP
    participant AP
    BSP->>BSP: cpu_pcid_init, hpet_init, lê a MADT (APIC)
    BSP->>BSP: mapeia o LAPIC, calibra o temporizador contra o PIT (50 ms)
    BSP->>BSP: escolhe página livre entre 0x8000 e 0x9F000, copia o trampolim
    loop cada AP da MADT
        BSP->>BSP: kmalloc 64 KiB de pilha, grava em tramp+0xF38
        BSP->>AP: INIT (ICR 0x4500), espera 10 ms
        BSP->>AP: STARTUP (0x4600 | página), até 2 vezes, 200 µs
        AP->>AP: modo real → protegido (estágio 1, 2) → longo (estágio 3)
        AP->>AP: ap_entry: GDT/IDT, CR0/CR4/EFER/XCR0/PAT do BSP, TSS, LAPIC 1 ms
        AP-->>BSP: ncpus_online++
        BSP->>BSP: espera até 200 ms
    end
    AP->>AP: ap_loop (ocioso + par_for)
```

Detalhes que restringem o hardware suportado:

- O SIPI só aponta para memória abaixo de 1 MiB. O PMM nunca entrega o primeiro MiB ([memoria.md](memoria.md)),
  então qualquer página livre ali, segundo o mapa do UEFI, pode ser o trampolim (`low_page`).
- O trampolim carrega `CR3` em 32 bits: se as tabelas do kernel estão acima de 4 GiB, `smp_init` desiste e o
  sistema fica só com o BSP (`smp: sem página baixa para o trampolim, só o BSP`).
- Os dados do trampolim ficam em deslocamentos fixos da página: GDT temporária em `0xF00`, GDTR em `0xF20`, CR3 em
  `0xF30`, pilha em `0xF38`, entrada C em `0xF40`, alvos dos saltos longos em `0xF48`/`0xF50`, contador em `0xF58`
  e o estágio alcançado em `0xF5C`. Um AP que não responde é logado com o estágio em que parou.
- `ap_entry` copia `CR0` e `CR4` do BSP (liga `FSGSBASE` se a CPU tem, nunca muda `LA57`), `EFER.NXE`/`SCE`,
  `XCR0` e o mesmo PAT (`0x0007010600070106`). O AP ganha uma pilha IST de 16 KiB e um TSS próprios.
- O LAPIC é usado por MMIO. O bit x2APIC do MSR `0x1B` é só lido (`smp_x2apic`).

## As duas travas

O kernel nasceu monoprocessado. Em vez de travas finas em cada subsistema, ele tem uma **trava grande** (BKL) que
serializa quase todo código do kernel, e uma **trava do escalonador** menor, que permite escalonar e atender
algumas syscalls sem a grande.

### Trava grande (`bkl_owner`)

- Toda syscall e toda falta vinda do ring 3 esperam por ela (`sched_klock`). No BSP, a espera abre as interrupções
  entre tentativas, para o PIT e o PS/2 não pararem; essas interrupções aninhadas fazem só o mínimo
  (`sched_nested`).
- Os temporizadores só **tentam** pegá-la (`sched_ktry`). Se está ocupada, um AP escalona assim mesmo, só com a
  trava do escalonador (`sched_irq_exit_nobkl`), sem `reap` nem sinais.
- O BSP nasce com ela e **o desktop a segura enquanto roda**. Ele só a solta dentro de `cpu_idle`, no `hlt` que o
  laço do desktop faz quando não tem o que desenhar. Consequência importante para quem depura desempenho: uma
  syscall de um AP só anda quando o desktop está ocioso, ou quando outro núcleo larga a trava.
- Ela só é solta em `sched_post`, chamada por `isr_common` já na pilha da thread que vai rodar
  ([arquitetura-x86.md](arquitetura-x86.md)). Soltar antes deixaria outro núcleo pegar a thread anterior enquanto
  este ainda usa a pilha dela.

### Trava do escalonador (`sched_lk`)

Protege as filas, os estados de thread, a lista de threads, os prazos e as filas de futex. É reentrante no mesmo
núcleo (contador `sl_depth`), sempre com `IF = 0`, e a ordem é fixa: **a grande antes desta, nunca o contrário**.
Quem troca de thread segurando-a não a solta: `sched_defer` marca e `sched_post` solta na pilha nova.

### Caminho sem trava grande

`proc_syscall_fast` em [kernel/proc/process.c](../../../kernel/proc/process.c) atende sem a trava grande:
`SYS_TIME`, `SYS_GETPID`, `SYS_GETTID`, `SYS_GETUID`, `SYS_GETEUID`, `SYS_GETGID`, `SYS_GETEGID` e `SYS_CPUS`; e,
**só nos APs**, `SYS_FUTEX_WAIT`, `SYS_FUTEX_WAKE` e `SYS_YIELD` (via `futex_fast`, sob a trava do escalonador).
Enquanto um núcleo está nesse caminho e ainda lê memória do processo, ele marca `in_nobkl`, e o shootdown de TLB
espera por ele.

## IPIs e o protocolo `pending` / `in_user`

Cada núcleo tem em `pcpu_t` dois campos lidos por outros núcleos: `pending` (bits `PEND_FLUSH = 1`, recarregar a
tradução; `PEND_RESCHED = 2`, a thread atual pode ter morrido) e `in_user` (1 = rodando ou a caminho do ring 3).
O protocolo é o de Dekker com `seq_cst` dos dois lados: o alvo publica `in_user = 1` e só então relê `pending` antes
de voltar ao usuário; quem pede marca `pending` e só então olha `in_user`. Se o alvo está no kernel, verá a marca
na volta (`sched_kexit`); se está no ring 3, recebe o IPI `0xF2`.

| Operação | Função | O que faz |
|---|---|---|
| Thread nova na fila de um núcleo ocioso | `rq_put` | manda `0xF2`; o AP escalona na hora, não no próximo tique de 1 ms |
| Mudança de PTE (munmap, COW, W^X do JIT) | `smp_tlb_shootdown(cr3)` | calcula a máscara (`smp_shoot_mask`: núcleos com aquele CR3 ativo ou com o PCID dele em cache), marca todos, dispara os IPIs em lote, espera |
| Processo morrendo ou em `execve` | `smp_kick_proc(p)` | tira as threads dele dos outros núcleos antes de a memória ser liberada |

`smp_send_ipi` faz `mfence` antes de escrever no ICR, para a PTE nova estar visível antes da interrupção. Se um
alvo não responde depois de 200 milhões de voltas de espera, a serial mostra
`smp: núcleo N não respondeu ao IPI (pendente P)` e a espera é abandonada.

### PCID

Se a CPU tem PCID, `cpu_pcid_init` liga `CR4.PCIDE`, e cada processo recebe um identificador de
`sched_alloc_pcid` (1 a 4095). A troca de `CR3` então não descarta o TLB. Cada núcleo guarda num bitmap de 4096
bits (`pcid_cached`) quais PCIDs já carregou, e o shootdown inclui núcleos que só têm o PCID em cache. A
invalidação usa `INVPCID` tipo 2 (um contexto) quando existe; senão recarrega `CR3` e esquece o cache todo.

`sched_alloc_pcid` não recicla: depois do processo 4094, todos os seguintes recebem o PCID 4095. Isso continua
correto (o shootdown por PCID cobre todos que o compartilham), mas perde a vantagem do PCID para esses processos.

## `par_for`: os APs como operários do desktop

```c
void par_for(int n, int grain, par_fn_t fn, void *ctx);   /* fn(ctx, begin, end, cpu) */
```

O compositor, o desfoque, o vidro, as sombras e as cópias para o framebuffer dividem o trabalho em faixas e chamam
`par_for`. O BSP publica o trabalho em `cur_job`, acorda os APs adormecidos com o IPI `0xF1` (entrada mínima
`isr_wake`, que só faz EOI e não passa pelo escalonador), roda a sua parte e espera `ap_busy` chegar a zero. Cada
participante pega faixas com `fetch_add` em `next` até acabar.

Regras para quem escreve um `fn` (comentário de `par_for` em `kernel.h`):

- não pode alocar, imprimir nem chamar `par_for` de dentro. Um `par_for` aninhado ou concorrente não falha:
  `par_lock` já está ocupado e o chamador roda tudo serial;
- só APs **ociosos** participam. Um AP rodando thread de usuário não pega trabalho até voltar ao `ap_loop`;
- depois de um trabalho, o AP gira `AP_SPIN = 20000` voltas antes de dormir em `sti; hlt`, porque o compositor
  dispara vários `par_for` seguidos por quadro.

`par_set_enabled(false)` força tudo no BSP (para medições); `par_cpus()` diz quantos índices `cpu` podem chegar.

## Repouso S3 com vários núcleos

Registrado no `smp_init` por `pm_register_cpu_hotplug`. `smp_cpus_offline` pede cada AP fora de linha
(`sched_cpu_offline_begin` migra a fila), acorda todos e espera até 1 s que estacionem em `cli; hlt` com o
temporizador mascarado (`ap_maybe_park`). Se algum não estaciona, desfaz e devolve `false`
(`smp: algum núcleo não estacionou em 1 s; repouso sem S3`). `smp_cpus_online` religa cada AP por INIT-SIPI, um
por vez, com o mesmo índice, pilha e IST; o trampolim é reescrito antes, porque o firmware pode usar a memória
baixa no S3.

## Estado de teste

| Item | Evidência |
|---|---|
| Partida de APs, escalonamento em vários núcleos, shootdown | `userland/smpteste.c` na VM com `-smp 4`: exige ≥ 1,3× com 3 operários; [../../smp.md](../../smp.md) registra 1,6× sob TCG e `smpteste: OK`; a suíte TCG de [../../kernel-auditoria.md](../../kernel-auditoria.md) passou |
| Máscara do shootdown, QoS, decaimento | [tools/smpperf_host.c](../../../tools/smpperf_host.c) testa `smp_perf.h` no host; **não é chamado por `tools/build.sh`** (roda só à mão) |
| Futex sem trava grande | [tools/futexq_host.c](../../../tools/futexq_host.c), roda no `tools/build.sh`; [../../nucleo-plano.md](../../nucleo-plano.md) registra 99657 wakes iguais |
| S3 com vários núcleos | código pronto; sem registro de execução de S3 real no repositório |
| Hardware real | sem registro no repositório |
