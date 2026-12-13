# Tradutor arm64, frente RUNTIME: o que ainda falta (8 nov. 2026)

Visão geral, arquitetura e estado das frentes: [tradutor-arm64.md](tradutor-arm64.md). Este arquivo lista só as
pendências da frente RUNTIME (`userland/a64rt`, partes arm64 de `kernel/compat/macho.c`, harness `tools/machotest.c`).

## Já feito (resumo)
- Processo Mach-O arm64 de ponta a ponta no kernel e no machotest, com o interpretador e com o JIT.
- `userland/tests-a64rt` passa nos dois motores. No QEMU passou 21/21, antes de entrarem os testes de código que se
  reescreve (SMC); no machotest passa também o de SMC.
- Proteção de página real para a rede de SMC do JIT (`MACH_VM_JIT_WPROTECT`), testada no machotest.
- Binários arm64 reais rodam: `disclaimer` e `claude-ssh-askpass` do Claude.app, e o Codex CLI. O Codex CLI vai até o
  mesmo ponto do x86 no harness.

## Falta

### 1. Aceitação nos apps da meta (tabela app × ponto alcançado ainda não está no doc)
Executor do harness: `build/a64rt-test/apps.sh`. Raízes em `build/a64rt-test/roots/<app>-<arch>`, logs em
`build/a64rt-test/logs`. Os apps arm64 baixados estão em `build/apps/x-arm64/`.

| App | machotest x86_64 | machotest arm64 | VM x86_64 (referência) | VM arm64 |
|---|---|---|---|---|
| Claude | FATAL `mach_port_construct` (harness) | o mesmo | tela "Sign In" | **pendente**: 1ª rodada sem janela em 15 min e caiu (ver item 2) |
| Cursor | o mesmo FATAL | o mesmo | tela de login | pendente |
| Slack | o mesmo FATAL | o mesmo | tela de boas-vindas/login | pendente |
| Grok Bot | o mesmo FATAL | o mesmo | tela de login | pendente |
| Codex desktop | o mesmo FATAL | o mesmo | tela de login | pendente |
| VS Code | o mesmo FATAL | **não carrega**: os symlinks do framework viraram arquivos de texto na extração (item 3) | usável | pendente |
| WhatsApp | roda até o watchdog (100 s) | parava em `_bsearch_b` (a LIBSYS já acrescentou) | só no harness | pendente |
| Codex CLI | `failed to create UnixStream` (harness) | o mesmo | até "Not logged in" | pendente |

- Rodar de novo o WhatsApp arm64 no machotest com o `_bsearch_b` novo e repassar à LIBSYS o próximo símbolo que faltar.
- Na VM, quando for a vez da RUNTIME (a VM está com a LIBSYS; uma por vez, o host tem 7,8 GB): um app arm64 por vez com
  `tools\stage-electron.ps1 -Fatia arm64` sobre `build-a64e`. Para o WhatsApp, imagem com `.\build.ps1 -ComSwift`.
  Para o Codex desktop, o stage do Chrome (`stage-chromeapp`).
- Escrever a tabela final (machotest / VM, arm64 vs x86_64) em `docs/tradutor-arm64.md`.

### 2. Claude arm64 caiu na VM depois de ~15 min
- Falta no `a64_jit_recover` de uma thread nova: o estado por thread do JIT estava numa página que sumiu.
- Hipótese principal: buracos deixados pelo `munmap` das sobras da pilha do host (`alloc_hstack`).
- Caminho feliz, já feito e ainda não confirmado na VM: `SYS_MMAP` sob demanda de 2 MiB, sem `munmap` da sobra.
- Caminho de falha (tabela de threads cheia, ou mmap sem o modo 3, alinhado a 4 KiB): solta o bloco inteiro a
  partir da base crua (`a64rt_hstack_plan` em `userland/a64rt/writes.c`, usado por `alloc_hstack`). Antes o
  `rt_free` ia no ponteiro alinhado, que pode ser o meio da faixa. O harness Linux cobre o plano; a VM não.
- 15 nov., achados no host que podem pesar nessa rodada (nenhum confirmado na VM): (a) os gates do monitor exclusivo
  não voltavam no fim da thread; depois de 4096 threads criadas, todo `STXR` da thread nova falhava para sempre. Corrigido
  com `a64_xmon_release` no `thread_exit` (`tools/a64xmon_host.c`, `test_thread_churn`). (b) O `build.ps1` só copiava um
  `build\libSystem-arm64.mos` que já existisse e o build arm64 não compilava na `main`; uma imagem nova levava um
  libSystem arm64 velho. Agora o `build.ps1` e o `tools/build.sh` compilam o libSystem arm64.
- Mesmo antes de cair, o app não abriu janela em 15 min. Medir onde gasta o tempo:
  - estatísticas do JIT na saída (`/Sistema/Biblioteca/a64/depurar` já está na imagem `build-a64e`);
  - volume de SIGBUS da rede de SMC; o JIT já passou a marcar páginas voláteis depois de 2 invalidações.

### 3. VS Code arm64: extração
O `Expand-Archive` gravou os symlinks do `.framework` como arquivos de texto. Extrair de novo de um jeito que resolva
os links: copiar o alvo por cima de cada arquivo-link. A primeira tentativa (varredura com `find`) foi interrompida.

### 4. fbstat do Electron na VM
Mandar à frente JIT (`local_2e0c6d48-0a9b-4c21-ade6-75fa7a3596bb`) a lista de instruções que caem no interpretador,
colhida no Electron arm64 rodando de verdade na VM. As listas do machotest já estão na pasta de notas, em
`jit-fbstat-<app>.txt`.

### 5. Testes que faltam confirmar no QEMU
- O teste `smc` (código reescrito com e sem `sys_icache_invalidate`) no kernel com `MACH_VM_JIT_WPROTECT`.
- O fork arm64 com `a64_jit_fork_child`: falta um teste com fork de verdade no `tests-a64rt` (hoje só há
  `posix_spawn`).
- O `read()` que escreve sobre código traduzido. No host Linux, `tools/a64hostcheck` cobre a invalidação e a
  reexecução (sem invalidate o bloco velho continua; com `a64_invalidate` o valor novo vale). Falta a mesma
  prova no QEMU / na VM, com a PTE de verdade.

### 6. Limites conhecidos (documentar ou resolver)
- Escritas do kernel em memória do usuário não passam pela PTE. `userland/a64rt/writes.c` lista o que
  `mos_svc` (e o `read` cru do `svc #0x80`) invalida, e `a64rt_invalidate_range` é o único ponto que
  descarta a tradução. Além de read/pread/readfile, fstat/stat, readdir, pipe, getcwd, fdpath,
  waitpid/waitany, proclist, imgattach, rede, sinais, tty, dyld, launchd (`SYS_LS`), mach port/bootstrap/vm/msg
  e `GETSTATE`, entram também GUI (evento, métricas, janela, tela, imagem, fonte), web (paint, info, eval,
  takemsg, texto, result, history), BLE, gamepad/áudio/captura/lista de janelas e o payload OOL do mach
  (página inteira, porque o kernel zera o resto). Se a lista de faixas não cabe, a syscall invalida tudo.
  O corpo da imagem do `DYLD_OPEN` é um VA novo (não há tradução velha). `mmap` com modo 2 ou 3 em endereço
  já reservado não cobre página existente. `GUI_DRAG` e `GUI_IME` chamam funções que não estão neste
  repositório, então não há copy-out para registrar. Uma thread que já está dentro do bloco vê a
  invalidação no próximo desvio para trás: o elo remendado é zerado e, na aresta interna do laço sem
  memória e no retorno ao início do traço, o código confere o bit alto de `reserved[15]` antes de saltar
  direto. Salto indireto e RET conferem o mesmo registrador. Um desvio para a frente já encadeado não
  confere; essa cadeia pode acabar o bloco corrente (até 64 instruções, sem cruzar página) e os blocos
  seguintes até um desvio para trás. O host Linux (`tools/a64hostcheck`) cobre a reexecução por GUI e por
  OOL e o laço. Falta a mesma prova no QEMU.
- Não há commpage arm64: a região baixa não é memória do usuário no mOS. O tamanho de página do processo arm64 não depende dela (`docs/pagesize-arm64.md`).
- O `build.ps1` liga o a64rt sem `-Parcial`. O interruptor continua em `tools/build-a64rt.ps1` só para
  iterar uma frente com símbolo ainda ausente; a imagem oficial não pode cair num stub.
- ~~O harness (machotest) não emula portas Mach, `socketpair` nem `futex`.~~ Conferido no código em 2026-12-13
  (leitura, sem rodar): o `tools/machotest.c` já emula threads, pipes, `socketpair`, `futex`
  (`SYS_FUTEX_WAIT/WAKE`) e portas Mach, igual no Windows e no Linux. Se o Electron ainda para no mesmo ponto
  nas duas arquiteturas não foi medido de novo; a comparação real continua sendo na VM.

### 7. Fechamento
- Atualizar a linha RUNTIME do Estado em `docs/tradutor-arm64.md` com o resultado dos apps.
- Commit com pathspec, só dos arquivos da frente e só se o usuário pedir.
