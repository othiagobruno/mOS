# Guarda de apps

Os apps nativos rodam no ring 0, no laço do desktop, no núcleo 0. Sem proteção, um ponteiro ruim num `paint`
derrubaria o sistema inteiro em `exc_panic`. [kernel/ui/appguard.c](../../../kernel/ui/appguard.c) faz com que uma
exceção de CPU ou um laço infinito dentro de um app encerre **só aquele app**.

| Item | Estado | Evidência |
|---|---|---|
| Exceção de CPU no app encerra só o app | implementado e testado | 15 verificações sob `MOS_UNIT_TESTS` no próprio `appguard.c`; README: `unit: RESUMO: 160 verificações ok, 0 FALHA(S) — APROVADO` no QEMU/KVM do Linux, 15 nov. |
| Laço infinito encerrado depois de 10 s | implementado e testado | mesmo teste (com limite de 300 ms) e patch local na Calculadora registrado no [README](../../../README.md) |
| Laço infinito com interrupções desligadas (NMI de um AP) | implementado | README: log "com as interrupções desligadas (NMI)" com o patch na Calculadora |
| Travado dentro de seção crítica do kernel | **não recupera**: tela de pânico com o nome do app | código (`app_guard_nmi`) |
| Liberar a memória do app que caiu | **não faz**: o vazamento é aceito | comentário do topo do arquivo |

## 1. Como funciona

`app_guard_run(app, fn, ctx)` marca um ponto de retorno com `kjmp_set` (um *setjmp* de
`kernel/arch/kjmp.S` que salva todos os registradores preservados do ABI Win64, inclusive `xmm6..15`) e chama `fn`.

```mermaid
flowchart TD
    A["desktop / wm chama app_guard_paint, _tick, _key, _menu, _launch, _quit, _close"] --> B["app_guard_run: kjmp_set e marca a guarda atual"]
    B --> C["código do app"]
    C -->|volta normal| D["devolve true"]
    C -->|exceção de CPU| E["isr_dispatch → app_guard_fault"]
    C -->|passou de 10 s, IF=1| F["tique do PIT → app_guard_watchdog"]
    C -->|passou de 13 s, IF=0| G["AP vigia pelo HPET (app_guard_ap_tick) → NMI → app_guard_nmi"]
    E --> H{"seguro desfazer?"}
    F --> H
    G --> H
    H -->|sim| I["troca o RIP do frame por guard_trampoline; o iret cai nele; kjmp_go volta à guarda"]
    I --> J["log 'appguard: …', conta a falha, marca o app como morto; devolve false"]
    H -->|não, NMI dentro de seção crítica| P["panic_screen com o nome do app"]
    H -->|não, exceção comum| Q["exc_panic (como antes)"]
    J --> K["topo do laço: app_guard_reap"]
    K --> L["janelas perdem paint/on_key/on_close_request; wm_close_app roda o on_close de cada uma (protegido)"]
    L --> M["running = false; notificação 'App encerrado'"]
```

**Quando é seguro desfazer a pilha** (todas as condições):

- núcleo 0 e código do kernel (CPL 0);
- nenhuma seção `irq_save` aberta no núcleo 0 (`g_irqoff[0] == 0`). Como todo spinlock do kernel passa por
  `irq_save`, isso garante que nenhum lock está preso nem nenhuma estrutura protegida está pela metade;
- exceção e PIT exigem também interrupções ligadas (IF=1); o NMI aceita IF=0 e religa na volta se estavam ligadas na
  entrada;
- fora de `par_for` (`par_busy()`): o trabalho está na pilha do núcleo 0 e os outros núcleos ainda podem lê-lo;
- vetores aceitos: 0 (#DE), 5 (#BR), 6 (#UD), 7 (#NM), 13 (#GP), 14 (#PF), 16 (#MF), 17 (#AC), 19 (#XM). #DF, #MC e
  NMI de hardware continuam em pânico.

**Tempos:** 10 s (`hang_ms`) pelo PIT. Com as interrupções desligadas o PIT não chega; um AP confere pelo HPET e,
passados 10 s + 3 s, manda um NMI ao núcleo 0.

**Guardas aninhadas** funcionam: um app dentro de outra guarda (por exemplo um popover chamado durante o `paint`)
derruba só a guarda de dentro.

## 2. O que acontece com o app

No `app_guard_reap` (topo do laço do desktop, fora da pilha do app):

- todas as janelas do app perdem `paint`, `on_key` e `on_close_request` e são fechadas; o `on_close` de cada uma
  **roda**, protegido, para o app soltar ponteiros que guarda para a janela (sem isso o próximo `launch` usaria
  memória liberada);
- o `on_quit` **não roda**: o estado pode estar corrompido e não deve ser gravado;
- `running = false`; a bolinha some do Dock;
- notificação "App encerrado" com "*app* parou de funcionar e foi encerrado. O resto do sistema continua." ou
  "*app* não respondeu por 10 s e foi encerrado. O resto do sistema continua.";
- contagem de falhas por app (até 32 apps acompanhados): na 2ª, `always_tick` é desligado; na 3ª, `tick = NULL` até
  reiniciar. Assim um alarme que cai em loop não fica derrubando o app em segundo plano.

Enquanto o app está marcado e o reap não rodou, nenhuma outra chamada dele executa (`is_dead`). O usuário pode abrir o
app de novo depois.

Apps do macOS (`exec` começando com `mac`) não são desfeitos assim: são processos de usuário, e o reap só pede
`app_force_quit`.

## 3. Os casos de teste

Com `MOS_UNIT_TESTS` (`.\build.ps1 -UnitTests`), `appguard.c` roda 15 verificações e imprime `unit: ok …` ou
`unit: FALHA …` no log serial:

1. chamada normal volta `true`;
2. ponteiro não canônico (#GP) volta `false`;
3. o app que caiu fica marcado;
4. app marcado não roda mais;
5. falha de página (#PF);
6. #UD;
7. divisão por zero (#DE);
8. guarda aninhada pega só o app de dentro;
9. laço infinito interrompido pelo watchdog (limite de 300 ms no teste);
10. o watchdog age depois do limite, não antes (entre 300 ms e 2 s);
11. o motivo fica registrado como "não respondeu";
12. app que mexe no x87 e cai volta `false`;
13. a palavra de controle do x87 é restaurada;
14. nenhuma guarda fica pendurada;
15. contagem de falhas por app = 6.

O [README](../../../README.md) fala em "13 casos da guarda" no registro de 15 nov.; o arquivo hoje tem 15 `CHK`.
O teste com o NMI (interrupções desligadas) não está entre eles: foi visto só com o patch manual na Calculadora.

## 4. Para quem escreve app

- Não precisa fazer nada para ter a guarda: todo gancho do `app_t` e da janela já passa por ela.
- Não confie nela para lógica: ela é para não derrubar o sistema, não para o app se recuperar. O estado do app que
  caiu é descartado sem `kfree`.
- Código seu chamado de dentro de um `par_for` não é protegido (o desfazer é recusado ali).
- Desligar interrupções (`cli`) ou pegar spinlock do kernel dentro de um callback e travar ali vira tela de pânico.
