# Auditoria do núcleo (kernel/proc, kernel/mm), novembro de 2026

O que foi corrigido neste ramo, como foi testado, e os pontos abertos que a leitura achou, por prioridade.
Ambiente: Linux, zig 0.17.1 ELF, QEMU 8 com OVMF 4M, TCG `-cpu max -smp 4`. Não houve Windows nem máquina física.

## Corrigido

### 1. Proteção máxima da memória compartilhada

Antes, três caminhos davam escrita a uma página que o processo só podia ler:

| Caminho | Efeito antes |
|---|---|
| `mprotect(PROT_WRITE)` (`SYS_MMAP b = 7`) num `MAP_SHARED` de fd `O_RDONLY` | `uvm_protect` ligava `PTE_RW`; o `munmap` gravava a página de volta no arquivo (`lazy_sync`) |
| `read()` (ou qualquer `uvm_copy_out`) com destino num mapa só-leitura | o kernel escrevia na página física compartilhada; só o COW era respeitado |
| `mach_vm_map` de uma entrada criada só-leitura, depois `mprotect` ou `read()` | a memória do outro processo mudava; o `KERN_INVALID_RIGHT` do `machipc.c` só valia na hora do mapa |
| `MACH_VM_REMAP` sem cópia de uma página assim | o apelido nascia gravável |

O Chromium confere que uma região só-leitura é mesmo só-leitura (comentário em `machipc.c`, `CheckPlatformHandlePermissionsCorrespondToMode`); essa garantia não valia.

Agora:

- `PTE_NOW` (bit 53, ignorado pelo hardware numa PTE presente; o 52 é a marca de swap numa PTE ausente) marca a página compartilhada cuja proteção máxima não tem escrita.
- `uvm_map_shared` põe `PTE_NOW` quando o prot não tem escrita nem `UVM_PROT_MAYW` (8). `lazy_add_shared_file` recebe `MAYW` só se o fd tem `O_WRONLY|O_RDWR`; a anônima compartilhada sempre tem.
- `uvm_map_phys(p, va, phys, UVM_PHYS_W | UVM_PHYS_MAYW)`: o `mach_vm_map` passa `MAYW` só se a entrada (`mprot`) permite escrita.
- `lazy_protect` devolve `-EACCES` se a faixa compartilhada não tem `MAYW`; `uvm_protect` recusa ligar `PTE_RW` com `PTE_NOW`.
- `uvm_copy_out` devolve falso (EFAULT) numa página sem `PTE_RW` que seja `PTE_SHARED`, `PTE_NOW` ou com mais de um dono. Só-leitura privada (texto, JWP) continua aceitando: o carregador e o `tracepoint.c` escrevem nela.
- O apelido do `MACH_VM_REMAP` herda o `PTE_NOW`.

Teste: `userland/mmshared.c`, oito checagens novas no fim. Mesmo teste nos dois kernels, mesma ESP:

| | `main` (eafefae) | este ramo |
|---|---|---|
| `mprotect(PROT_WRITE)` sem escrita no fd | 0 (FALHOU) | `-EACCES` |
| escrita na página depois disso | o filho escreve (FALHOU) | SIGBUS |
| `read()` para o mapa só-leitura | 16 bytes gravados, arquivo vira `W` (FALHOU) | `-EFAULT`, arquivo intacto |
| fd `O_RDWR`, mapa `PROT_READ`, `mprotect` RW | ok | ok (controle) |
| entrada Mach só-leitura: `mprotect` / `read()` | 0 / 8 bytes no original (FALHOU) | `-EACCES` / `-EFAULT` |
| `mmshared` inteiro | 6 FALHA(S) | TODOS OS TESTES OK |

### 2. Pilha do kernel

`clang -fstack-usage` em todo o `kernel/`: `proc_syscall_` tinha frame de **14 152 bytes** numa pilha de 32 KiB (`KSTACK_SIZE`, bloco de `kmalloc` sem página de guarda). O vetor `mos_spawn_fa_t acts[48]` (13 KiB) do `SYS_SPAWNVEC` entrava no frame de toda syscall. Agora vai para o heap: o frame caiu para **1 928 bytes**. O `path` de cada ação, que vem do ring 3, passa a terminar em NUL.

`kstack_check` (sched.c): duas palavras de marca no fundo de cada pilha do kernel, conferidas em toda troca de thread. Um estouro vira `panic("pilha do kernel estourou: thread N ...")` em vez de corromper o cabeçalho do heap e aparecer longe dali.

Teste: `userland/parateste.c` ganhou um `SYS_SPAWNVEC` com 48 ações (47 `CLOSE` com `path` sem NUL e um `OPEN` de stdout para arquivo).

### 3. Menores

- `copy_str_in` copiava um byte por `uvm_copy_in` (quatro níveis de tabela por byte de caminho). Agora copia por trecho de página.
- `tools/build.sh`, `tools/build-libcxx.sh` e `tools/swift-rt-grok-teste.sh`: a pasta do zig sai do binário real (`readlink -f`). Com `~/.local/bin/zig` como link, procuravam `lib/` em `~/.local` e paravam em "libunwind: falta any-darwin-any" / "libcxx do zig ausente".
- `ahci.c:stage_at`: com NCQ, o tag só é reusado com PxCI e PxSACT limpos (mesma regra do `ahci_reap` do PR #231). Hoje o reuso já é protegido pelo lote e pelo `recover_port` nos caminhos de erro; é uma defesa a mais.

### 4. Heap e PMM: tamanhos que estouram (dez. 2026)

| Chamada | Antes | Agora |
|---|---|---|
| `kmalloc(n)` com `n` perto de 2^64 | `n + cabeçalho` dava a volta e voltava um bloco de 32 bytes | `NULL` e uma linha no log com o chamador (teto de 1 TiB por pedido) |
| `kcalloc(n, sz)` com `n * sz` acima de 2^64 | o produto truncado alocava pouco, e o `memset` e quem chamou escreviam `n * sz` bytes | `NULL`, como o `calloc` |
| `kmalloc_pages(n)` enorme | `pages` dava a volta e o ponteiro devolvido ficava depois do bloco | `NULL` |
| `krealloc(p, n)` com `p` já liberado ou `n` enorme | lia o tamanho do cabeçalho velho e copiava lixo | `NULL`, e o bloco antigo fica intacto |
| `pmm_free` fora da RAM | escrevia depois do fim do bitmap | ignora o que passa do topo e avisa no log |

Teste: `tools/kheap_host.c` (no `tools/build.sh`) roda o `kernel/mm/memory.c` sem mudança num processo x86_64 do host. No Mac arm64 deste repositório ele roda pelo Rosetta: o `cli`/`sti` do `irq_save` vira SIGSEGV, e o tratador pula a instrução. São 30 verificações: PMM (contagem, liberação dupla, `pmm_alloc_below`, liberação fora da RAM), heap (pequeno, médio, grande, alinhado à página, `kcalloc`, `krealloc`), os sete pedidos que estouram e 20 000 operações aleatórias com o padrão de cada bloco conferido e `kheap_check` no fim. Resultado no host macOS: 30 de 30. Com o `memory.c` anterior (HEAD `ef495686`), o teste cai com SIGSEGV no `pmm_free` fora da RAM. Sem esse trecho, ele cai logo depois do `kmalloc(~0)`, que devolveu um bloco. O `memory.c` novo também compila com as flags do kernel (`x86_64-uefi-msvc`, sem aviso). Não rodou em QEMU.

### 5. Mach: OOL em memória não mapeada (dez. 2026)

Antes, o `ool_copyin` ignorava a falha do `uvm_copy_in`. A mensagem seguia com zeros no lugar do OOL, e o OOL de portas seguia com nomes zerados. Um `kcalloc` sem memória deixava um ponteiro nulo nos itens. O macOS deste host serviu de oráculo (programa C com `mach_msg` no próprio processo):

| Caso | macOS do host (Darwin 27.2) | mOS agora |
|---|---|---|
| OOL de 8 KiB em `0x10` | `0x1000000c` (`MACH_SEND_INVALID_MEMORY`) | igual |
| OOL de tamanho 0 em `0x10` | sucesso | igual (nenhuma página para copiar) |
| OOL de portas com `count = 4` em `0x10` | `0x1000000c` | igual. Os nomes são copiados antes de mover qualquer direito |
| `MOVE_SEND` no cabeçalho com o OOL inválido | erro, e o direito some (urefs 2 → 1) | a mensagem é destruída com os direitos já copiados (`kmsg_abort` → `kmsg_free`) |
| sem memória para os itens, as páginas ou a lista de portas | — | `0x1000000d` (`MACH_SEND_NO_BUFFER`) |

`kernel/proc/machipc.c` compila com as flags do kernel, sem aviso. Não rodou no mOS: nem QEMU nem teste Mach-O na VM.

### Revisão do PR #231 (disco), depois do merge

`ahci_reap` com `PxCI | PxSACT`, página do `pcache` nascendo com `stamp`, `evict_one` pulando `valid == 0`, política no `blk_write` e `blk_flush` no `storage_revoke_write`: corretos. Os caminhos de falha e de prazo do NCQ (`wait_batch`) passam por `recover_port`, que limpa PxCI e PxSACT antes de o tag voltar. Única sobra: página criada por um `load_run` cuja leitura falhou fica com `valid == 0` e agora não sai mais pelo `evict_one`; é reaproveitada na próxima leitura do mesmo deslocamento, então o custo é no máximo uma janela de leitura antecipada por erro de disco.

### 6. Falha do kernel a serviço de um processo (dez. 2026)

Antes, toda exceção de CPL 0 fora do appguard era tela de pânico, inclusive dentro de uma syscall cujo erro só atinge quem chamou. Agora `isr_dispatch` (`kernel/arch/cpu.c`) roda o `proc_syscall` e o `proc_fault` dentro de uma guarda (`sysguard_run`, `kjmp_set`). Numa exceção de CPL 0, `sysguard_fault` desvia para a guarda quando:

- a guarda é da thread atual e a falta caiu na pilha do kernel dela, abaixo do ponto da guarda e a mais de 6 KiB do fundo (a página de guarda continua em pânico);
- `g_irqoff` igual ao da entrada (nenhum spinlock novo aberto), a trava grande com este núcleo, e nenhum `par_for` postado por este núcleo em curso (`par_busy_here`, novo em `arch/smp.c`);
- o vetor é #DE, #BR, #UD, #NM, #GP, #PF, #MF, #AC ou #XM.

A guarda escreve no serial `*** kernel: <exceção> (vetor N) em RIP=base+0x... CR2=... na syscall 0x... de <processo> (pid P), thread T: o processo é encerrado, o sistema segue` e chama `proc_kill`: o processo sai com -9 e o núcleo troca de thread. Uma syscall que liga as interrupções pode ser preemptada e voltar em outro núcleo; por isso a guarda guarda a thread dona e só desvia para ela. Se não bate, segue o pânico de antes.

O XNU entra em pânico nesses casos. A troca aqui é a mesma do appguard: o que a syscall deixou pela metade nas estruturas do processo morre com ele, mas uma estrutura global no meio de uma alteração (sem spinlock, só com a trava grande) continua um risco.

Teste: `userland/kfalhateste.c`. Num kernel com `-DMOS_TESTE_FALHA_KERNEL` (ou `-DMOS_UNIT_TESTS`), as syscalls `0x6B66616C` e `0x6B66616D` fazem o kernel dar #GP (endereço não canônico) e #UD (`ud2`) um quadro abaixo da guarda. No QEMU/TCG (mosctl, 2 núcleos, o teste no lugar do `teste` com `.autoteste`), as três falhas deram código -9 no filho, todas no núcleo 1, e o filho normal seguinte saiu com 7: `kfalhateste: TODOS OK`, e o desktop seguiu respondendo. Sem o gancho, a syscall não existe e o teste diz "pulado". O kernel normal passou no smoke do mosctl (51 apps: 49 ok, o instalador sem janela, como antes). Não medido: falha no núcleo 0, falha real (não provocada) e hardware real.

### 7. Relógio do kernel (dez. 2026)

O `timer_ticks()` contava as interrupções do PIT. Sob carga, e sempre que o BSP fica muito tempo com IF=0, duas interrupções viram uma e o relógio atrasa. No QEMU/TCG, o ms do kernel andava a 0,62 do tempo real com a VM parada e a 0,64 abrindo 5 apps (o `ping` do mosctl contra o relógio do host, janela de 15 s). Pode ser parte do `sleep 100 ms` instável da seção abaixo, mas 0,62 sozinho não dá os 1440 ms medidos lá; não foi conferido. Agora o `timer_ticks()` lê o relógio calibrado de `kernel/arch/clock.c` (`clock_ms`: TSC invariante ou HPET de 64 bits, monotônico entre núcleos), e o PIT só conta antes da calibração e em máquina sem HPET. Medido depois: 1,00 parado e 1,02 abrindo os 5 apps. Também no `hpet_ns`: a metade de cima é relida até não mudar (antes, a virada da de baixo no meio dava um salto de 2^32 tiques, 43 s a 100 MHz), e o HPET de 32 bits fica só para a calibração. A suíte `teste` completa não foi rodada de novo com o relógio novo.

## Suíte completa na VM (TCG, este ramo rebaseado em 7e3d471)

ESP mínima com o kernel e o libSystem do `tools/build.sh`, os ELF de `userland/` e os três Mach-O do `-Tests`:
`posixteste` TODOS OK, `sinaisteste` TODOS OK, `dispatchteste` 30/30, `unixipc` TODOS OK, `mmshared` TODOS OK,
`smpteste` OK, `parateste` TODOS OK (rodado à parte depois de acertar o teste de spawn: o ELF não recebe `argv[1]`
pelo `SYS_SPAWNVEC`), 193 linhas `ok` no `teste`. Sem `panic` nem marca de pilha estourada.

Falham `sleep 100 ms` e trechos do `teste-sh` (Ctrl+C no `spin`): dependem de prazo de relógio e falham também na
`main` sob TCG com o host carregado (variam de rodada para rodada: `sleep` 101 ms no KVM, 1440 a 30754 ms no TCG).
Em dez. 2026 o relógio do kernel deixou de contar interrupções do PIT (seção 7); essa suíte não foi rodada de novo.

## Exceções Mach, outras tasks e outras threads (crashpad, profiler, hang watcher)

Antes, o libSystem aceitava `task_set_exception_ports` e esquecia; `task_threads` devolvia só a thread atual; `thread_set_state`, `thread_abort` e `thread_terminate` de outra thread davam `KERN_NOT_SUPPORTED`; e a memória de outra task não era legível. O `0x103` (a task) mandado numa mensagem virava um objeto do kernel sem identidade. O crashpad de todo Electron nunca via um crash.

Agora (`kernel/proc/machipc.c`, `kernel/proc/process.c`):

- **Portas com identidade:** `KP_TASK` (pid) e `KP_THREAD` (tid). O `0x103` e o `0x1000 + tid`, quando vão numa mensagem, viram essas portas. Quem tem a porta da task opera nela, como no XNU.
- **`SYS_MACH_VM` novas (`syscall.h`):** `MACH_VM_TASK_RW` (`mach_vm_read`, `mach_vm_read_overwrite`, `mach_vm_write`), `MACH_VM_TASK_REGION`, `MACH_VM_TASK_PID` (`pid_for_task`), `MACH_VM_TASK_THREADS` e `MACH_VM_TASK_SUSPEND`. `MACH_VM_THREAD_CTL` aplica `MOS_THR_*` numa thread de outra task.
- **`MOS_THR_*` novas:** `MOS_THR_SETSTATE` (`thread_set_state`), `MOS_THR_TERMINATE` (outra thread; a principal leva o processo) e `MOS_THR_ABORT` (a espera em curso termina com EINTR ou MACH_RCV_INTERRUPTED). A lógica comum está em `proc_threadctl`. GETSTATE e SETSTATE valem para thread suspensa e também para thread presa numa exceção.
- **Portas de exceção:** `MACH_VM_EXC_SET` e `MACH_VM_EXC_GET` guardam a porta por task (`mspace_t.texc`) e por thread (`thexc`), com behavior e flavor. O kernel guarda um direito de envio.
- **Entrega na falta (`proc_fault`, antes do sinal):** `machipc_raise` monta `exception_raise` ou `mach_exception_raise` (2401/2405), as variantes `_state` e `_state_identity` (x86_THREAD_STATE64, x86_THREAD_STATE e x86_EXCEPTION_STATE64), com um send-once para uma porta `KP_EXCREPLY`. A thread espera (`wait_pid -13`), e os sinais ficam pendentes enquanto isso.
  - Resposta `KERN_SUCCESS`: a thread retoma, com o estado novo se a variante for state.
  - Resposta com outro valor, ou o tratador soltou o direito ou saiu: a mesma instrução falta de novo com `exc_skip` e segue para o sinal.
  - `int3` (que chega como #GP) é visto com o rip depois da instrução, como no XNU.
- **`EXC_CRASH`:** na morte por sinal que gera core (SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT, SIGQUIT, SIGSYS), tanto no `proc_signal_check` quanto na falta sem tratador, a task para inteira. A mensagem vai à porta da task com `code[0] = sinal << 24 | exceção << 20`. O processo só morre na resposta, ou quando o tratador some.

Teste: `userland/tests-excports/main.c` (Mach-O; ligado ao `build.ps1 -Tests` e ao `teste`).

## Pontos abertos, por prioridade

1. ~~**fd guarda só o caminho**~~ — resolvido sem trocar o fd por vnode: arquivo apagado (ou substituído por `rename`) enquanto um fd ou um `mmap` o usa vai para `/tmp/.orfaos/N`; fds e faixas do `lazy.c` passam a apontar para lá e `orphan_gc` apaga no último `close`/`munmap`/saída. `rename` também atualiza as faixas mapeadas. Teste: `userland/orfaoteste.c` (main: 6 FALHA(S), inclusive `mmap` lendo zeros; agora TODOS OK). Sobra (revisto em dez. 2026, lendo o código): o `SYS_READ` não refaz mais `vfs_lookup` por chamada (o fd guarda o vnode, `fd_vnode`; só fd antigo ou de `/dev` cai no caminho). Continua aberto: a cópia do fd no fileport (`proc_fd_snapshot`, machipc) segura o vnode por `vfs_ref`, mas o caminho guardado não acompanha `rename`/órfão, e o `fd_path_open` não olha o snapshot.
2. **Trava grande (BKL)** e varreduras O(threads) sob ela: `sweep_ready` em todo `next_ready`, `wake_sleepers` a cada tique, `SYS_FUTEX_WAKE` percorre todas as threads do sistema. Com Electron (centenas de threads) isso é custo por troca de contexto. Próximo passo medido: fila de futex por (processo, endereço) e lista de dormentes ordenada por prazo.
3. ~~**Futex só privado**~~ — resolvido: numa página compartilhada de verdade (`PTE_SHARED`, ou sem COW e com mais de um dono) a chave do futex inclui o endereço físico. Teste em `mmshared.c` (main: wake 0 e o filho sai por ETIMEDOUT; agora acorda).
4. **Outros frames grandes no kernel** (`-fstack-usage`): `pkgextract.c:add_component` 32 936 bytes (roda na thread do desktop, pilha de boot de 1 MiB; numa thread do kernel estouraria), `launchsvc.c` 6 KiB em quatro funções, `web/layout.c:layout_block` 6,4 KiB com recursão.
5. **Página anônima nasce RWX** (`SYS_MMAP b = 3` sem prot). Só o `mprotect` liga o NX. Revisto em dez. 2026 lendo o código, mitigado: o `mmap` do libSystem (`userland/libsystem/extra.c`) aplica o `prot` pedido logo depois do `b = 3` (`cx_pte_prot`), e o `lazy.c` guarda uma faixa de proteção (`pov_t`) que vale na falta da página ainda não tocada. Ainda fica uma janela entre as duas syscalls, e um processo que chama a syscall crua continua recebendo RWX.
5b. **persist carrega o disco inteiro na RAM**: com `-m 512` e a ESP completa (464 MB) falta memória para o `app.asar` de 130 MB. O log agora diz "sem memória" com o tamanho e o livre; carregar sob demanda continua aberto.
6. **KVM nesta máquina**: com `-accel kvm` o OVMF 4M trava antes do `BdsDxe` na maioria das partidas (3 de 3 com 80 s); quando passa, o mOS sobe em 2 s e o autoteste passa. É do ambiente (Ryzen R2544, OVMF do Ubuntu), não do kernel, mas impede rodar a suíte rápida aqui.
7. `tools/build.sh` não fecha a imagem sem rede: depois do kernel ele baixa o `Claude.zip` (`downloads.claude.ai`) e para se o download falha. O kernel e o libSystem saem antes disso.

## Como repetir

```bash
# kernel (libSystem já em build/): flags do build.ps1
zig cc -target x86_64-uefi-msvc -O2 ... $(find kernel -name '*.c' -o -name '*.S') -o BOOTX64.EFI
# ESP mínima: EFI/BOOT/BOOTX64.EFI, root/mOS, userland/*.c como ELF em Sistema/Programas, .autoteste = "teste",
# e os três Mach-O do -Tests (posixteste, dispatchteste, sinaisteste)
qemu-system-x86_64 -machine q35 -m 1024 -cpu max -smp 4 \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
  -drive if=pflash,format=raw,file=vars.fd \
  -drive file=fat:rw:esp,format=raw,if=ide,index=0 \
  -vga std -display none -serial file:serial.log -nic none -no-reboot -monitor none
```
