# Energia: desligar, reiniciar, repouso, P-states e térmica

| Arquivo | O que faz |
|---|---|
| [kernel/dev/acpi.c](../../../kernel/dev/acpi.c) | S5 (`acpi_poweroff`), reinício (`acpi_reboot`), preparação e volta do sono (`acpi_prepare_sleep`, `acpi_finish_wake`), temperatura crítica |
| [kernel/dev/pm.c](../../../kernel/dev/pm.c) + [pm.h](../../../kernel/include/pm.h) | Escolha entre S3 e s2idle, registro dos drivers (`pm_register`), salvamento da CPU e do PCI |
| [kernel/dev/cpufreq.c](../../../kernel/dev/cpufreq.c) | P-states por `_PSS`/`_PCT`/`_PPC` e limite térmico passivo |
| [kernel/dev/power.c](../../../kernel/dev/power.c) + [power.h](../../../kernel/include/power.h) | Estado da bateria para a barra de menus (só a bateria simulada existe) |

O interpretador AML e o SCI que estes arquivos usam estão em [barramentos-e-acpi.md](barramentos-e-acpi.md).

## Estado

| Recurso | Código | Teste registrado |
|---|---|---|
| Desligar (S5) | `acpi_poweroff`: `_TTS(5)`, `_PTS(5)`, `\_SI._SST(0)`, `SLP_TYP` do `\_S5` | Harness AML: `_PTS(5)` sem erro com o firmware real ([plataforma-amd.md](../../plataforma-amd.md), A3). No QEMU o desligamento acontece, mas nenhum registro diz se foi pelo `\_S5` ou pela porta `0x604` de reserva. PC real: não |
| Reiniciar | `acpi_reboot`: registrador de reset da FADT, `0xCF9`, `0x64`, triple fault | Sem registro dedicado. PC real: não |
| S3 (suspend to RAM) | `enter_s3` em [pm.c](../../../kernel/dev/pm.c) | Harness AML: `_TTS/_PTS(3)/_SST(3)`, `_DSW/_PSW` e `_WAK(3)` sem erro (A5). O caminho da CPU e do PCI nunca rodou: nem no QEMU (lá o S3 fica bloqueado, ver abaixo) nem no PC |
| s2idle | `enter_s2idle` | Só sintaxe (A6) |
| P-states | `cpufreq_init` / `cpufreq_poll` / `cpufreq_ap_tick` | Harness AML: `_PCT[0]` FFixedHW `0xC0010062`, `_PSS` 3350/2000/1600 MHz (A8). Escrita de MSR: não executada (no QEMU o driver nem liga, ver abaixo) |
| Desligamento por temperatura crítica | `acpi_poll` a cada 5 s | Harness: `_TMP/_CRT/_PSV/_TC1/_TC2/_TSP` avaliados (A7). PC real: não |
| Limite térmico passivo | `cpufreq_poll` | Idem |
| Bateria | só a simulada (`sim_read`) | Usada nas imagens de teste com `/Sistema/Biblioteca/bateria-simulada` |
| C-states (`_CST`), CPPC (`_CPC`), S4 (hibernar), S1/S2, ventoinha (`_FAN`), bateria ACPI (`_BST`/`_BIF`) | **não existem** | — |

Nada disto rodou no PC-alvo. O roteiro do que olhar no primeiro boot real está no fim de
[plataforma-amd.md](../../plataforma-amd.md).

## Repouso: quem decide S3 ou s2idle

`acpi_sleep()` ([pm.c](../../../kernel/dev/pm.c)) é chamado pelo menu do desktop
([kernel/ui/desktop.c](../../../kernel/ui/desktop.c)) e pela tecla de repouso (`KEY_SLEEP` em
[input.c](../../../kernel/dev/input.c)). Ele faz `persist_sync()` e pergunta a `s3_blocker()`. O S3 só é usado quando
**todas** estas condições valem, nesta ordem:

1. O firmware tem `\_S3` (`acpi_sleep_type(3, ...)`).
2. A FACS existe (o vetor de despertar vai nela).
3. Com mais de um núcleo, há um `pm_cpu_hotplug_t` registrado. O [kernel/arch/smp.c](../../../kernel/arch/smp.c)
   registra `smp_hotplug` no `smp_init`, então esta condição já é satisfeita depois do boot.
4. Se existe algum dispositivo PCI de classe `0x03` (vídeo), algum driver registrado declarou `PM_RESTORES_DISPLAY`.
   Hoje só a GPU AMD declara, e só quando o VBIOS foi lido (`a->vbios_ok`,
   [amdgpu/pm.c](../../../kernel/dev/amdgpu/pm.c)).
5. Se existe algum dispositivo de classe `0x02` (rede, inclusive Wi-Fi `02:80`), algum driver declarou
   `PM_RESTORES_NET`. Declaram: [r8169.c](../../../kernel/dev/r8169.c) e o RTL8821CE
   ([rtw8821c.c](../../../kernel/wifi/rtw88/rtw8821c.c)). A conferência é "pelo menos um driver de rede sabe voltar",
   não "cada placa de rede presente sabe voltar".
6. Nenhum `can_s3()` de driver recusa. O do xHCI recusa com armazenamento USB ligado
   (`xhci_pm_can_s3`: "há armazenamento USB ligado").

Se qualquer uma falhar, o log diz `pm: S3 indisponível (<motivo>); usando s2idle`. Se o S3 for tentado e um driver
recusar no `suspend(3)`, os que já suspenderam são retomados e cai no s2idle.

Consequência prática: **no QEMU o repouso é sempre s2idle.** O `-vga std` é classe `0x03` sem driver que declare
`PM_RESTORES_DISPLAY`, e o e1000 é classe `0x02` sem `PM_RESTORES_NET` (o [e1000.c](../../../kernel/dev/e1000.c) não
chama `pm_register`). Numa máquina com GPU Intel ou NVIDIA também, pelo mesmo motivo.

`pm_status()` devolve o texto do estado (`Repouso: S3` ou `Repouso: s2idle (motivo)`, contadores e o número de
drivers), e `pm_s3_blocker()` só o motivo.

## O contrato do driver: `pm_register`

```c
typedef struct {
    const char *name;
    u32 flags;                       /* PM_RESTORES_DISPLAY (1), PM_RESTORES_NET (2) */
    int  (*suspend)(int state);      /* 3 = S3, 0 = s2idle. 0 = ok; outro = recusa */
    void (*resume)(int state);
    const char *(*can_s3)(void);     /* NULL = pode; texto = por que não */
} pm_ops_t;
```

- Até 24 drivers (`MAX_OPS`). O `suspend` roda na **ordem inversa** do registro, o `resume` na ordem do registro.
- `state == 0` (s2idle): o dispositivo continua alimentado; o driver só o deixa quieto (o AHCI faz `FLUSH CACHE EXT`,
  o áudio fica mudo).
- `state == 3`: o dispositivo perde energia. O driver precisa guardar o que o espaço de configuração PCI não guarda
  (o `pm.c` já salva e restaura os 64 primeiros bytes de configuração de todas as funções, MSI e o controle do MSI-X)
  e reprogramar a placa no `resume(3)`.
- Quem registra hoje (`grep pm_register`): AHCI (`"ahci"`), xHCI, HDA (`"áudio HD"`), ACP, r8169, RTL8821CE e
  GPU AMD. Só os dois de rede e a GPU AMD (com VBIOS) passam flag.

## Sequência do S3

`enter_s3`, como está no código:

```mermaid
sequenceDiagram
    participant PM as pm.c
    participant D as drivers (pm_ops)
    participant SMP as smp.c
    participant ACPI as acpi.c / AML
    participant HW as chipset
    PM->>D: suspend(3) na ordem inversa
    PM->>SMP: offline() (APs em cli/hlt)
    PM->>ACPI: acpi_prepare_sleep(3): _TTS(3), _PTS(3), _SI._SST(3), _DSW/_PSW, só GPEs de _PRW, PWRBTN_EN|RTC_EN
    PM->>PM: cpu_save (CR0/3/4, EFER, XCR0, GDT/IDT/TR, MSRs, MTRR, ELCR, 8259, HPET) + pci_save
    PM->>PM: setup_wake_vector (trampolim dos APs numa página < 0x9F000; FACS.Firmware_Waking_Vector)
    PM->>HW: __builtin_setjmp; acpi_enter_sleep_regs(3) (wbinvd, SLP_TYP|SLP_EN)
    HW-->>PM: firmware salta no vetor; trampolim → modo longo → s3_wake → longjmp
    PM->>PM: platform_resume: 8259, PIT, ELCR, LAPIC, HPET (contador continua), pci_restore (pontes antes), iommu_resume
    PM->>ACPI: acpi_finish_wake(3): _WAK(3), _DSW/_PSW off, _TTS(0), GPEs de execução
    PM->>SMP: online() (INIT-SIPI)
    PM->>D: resume(3) na ordem de registro
```

Se o chipset não dormir (a escrita em `SLP_EN` volta), o código espera ~4 milhões de `pause`, registra
`pm: o chipset não entrou em S3` e segue pela mesma volta. O vetor de despertar é o de 32 bits: o
`X_Firmware_Waking_Vector` é zerado. O S3 também é recusado se a PML4 do kernel estiver acima de 4 GiB
(`C.cr3 >> 32`), porque o trampolim carrega o CR3 em modo protegido.

## s2idle

`enter_s2idle`: `suspend(0)` em todos, `\_SI._SST(3)` (luz de repouso), P-state mais baixo
(`cpufreq_force_lowest(true)`), esvazia a fila de entrada e entra num laço de `hlt`. A cada 20 ms chama `usb_poll()` e
`acpi_poll()`, porque teclado e mouse USB são consultados, não interrompem. Sai com `pm_wake_request()` (botão de
energia, tecla de repouso) ou com qualquer evento de entrada (tecla, clique, movimento). Depois, `resume(0)` em todos.

## P-states (cpufreq)

`cpufreq_init` (chamado no fim de `acpi_init`):

1. Procura o primeiro `Processor` ou `ACPI0007` com `_PSS` e lê até 8 estados (MHz, mW, valor de controle), o
   registrador do `_PCT` e o `_PPC`.
2. Sem `_PSS`, num AMD Zen lê os P-states direto dos MSRs `0xC0010064..` (FID × 200 / DID; bit 63 = habilitado).
3. Só aceita `_PCT` em FFixedHW **num AMD família 17h ou mais nova** (escreve o índice no MSR `0xC0010062`) ou em
   SystemIO (escreve o valor na porta). FFixedHW em Intel é recusado (`cpufreq: _PCT FFixedHW fora de um Zen: não
   mexo`): não há suporte a `IA32_PERF_CTL`.
4. Sob hipervisor (CPUID.1:ECX bit 31) os MSRs não são usados, porque dão `#GP` no QEMU. No QEMU, sem `_PSS`, o log
   esperado é `cpufreq: sem P-states`.

Política em `cpufreq_poll` (pelo `acpi_poll`, a cada 50 ms): a maior carga entre os núcleos decide. A carga vem de
MPERF contra TSC, medida no BSP e em cada AP no tique de 1 ms do LAPIC (`cpufreq_ap_tick`, vetor `0xF0`). Com carga
≥ 70 % vai ao P0; com ≤ 30 % desce um estado. O índice mínimo é o maior entre `_PPC` (relido a cada 1 s) e o teto
térmico. Cada AP aplica o alvo no próprio MSR no seu tique. Sem APERF/MPERF a carga é tratada como 100 %.

## Térmica

- Temperatura da CPU (`acpi_cpu_temp_dC`): num Zen, o Tctl pelo SMN `0x00059800` lido pela janela `0x60`/`0x64` do
  `00:00.0` (0,125 °C por unidade, −49 °C na faixa estendida). Sem isso, o `_TMP` da primeira zona térmica.
- Crítico (em `acpi_poll`, a cada 5 s): uma zona com `_TMP >= _CRT`, ou Tctl acima de 105 °C. Faz `persist_sync()` e
  `acpi_poweroff()`.
- Passivo (em `cpufreq_poll`, a cada `_TSP`, padrão 2 s): na primeira zona com `_PSV`,
  `ΔP = _TC1·(Tn − Tn−1) + _TC2·(Tn − Tpsv)`; acima do `_PSV` com ΔP > 0 o teto desce um P-state, abaixo (ou ΔP < 0)
  sobe um.
- Não há controle de ventoinha. No PC-alvo não existe `_FAN` e a ventoinha é do SMU
  ([plataforma-amd.md](../../plataforma-amd.md), seção "Ventoinha").

## Bateria

[power.c](../../../kernel/dev/power.c) expõe `battery_register` para um driver de bateria, mas nenhum driver chama
essa função. A única fonte é a bateria simulada: se `/Sistema/Biblioteca/bateria-simulada` existir, a carga começa no
valor do arquivo, cai 1 % a cada 2 min até 19 % e depois "carrega" até 100 %. Sem o arquivo, `present = false` e a
interface esconde o ícone.
