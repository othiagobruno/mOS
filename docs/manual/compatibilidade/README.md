# Compatibilidade com binários de macOS

Esta área explica como um executável Mach-O compilado para macOS entra no mOS e roda sem ser recompilado. Ela cobre o carregador (o "dyld" do mOS), o `libSystem.mos`, a interface com o XNU e os runtimes de C, C++, Objective-C, Swift e libdispatch.

Os frameworks de alto nível (AppKit, Foundation, WebKit, Electron etc.) estão em [../frameworks/](../frameworks/). O tradutor de binários arm64 está em [../tradutor/](../tradutor/README.md).

## As camadas

```mermaid
flowchart TB
    APP["App Mach-O de macOS<br/>(x86_64, ou arm64 pelo tradutor)"]
    DYLD["dyld do mOS<br/>kernel/compat/macho.c<br/>fat, LC_*, binds, chained fixups, dlopen"]
    LS["libSystem.mos<br/>ELF static-pie, 23.345 exports (x86_64, 13/12/2026)<br/>libc, libm, C++, ObjC, Swift, dispatch, Mach, BSD"]
    DISCO["dylibs reais do disco<br/>libc++, libswift*, frameworks de userland/frameworks"]
    TRAP["int 0x80 (x86_64)<br/>svc #0x4d4f (arm64)"]
    K["kernel do mOS<br/>processos, VM, VFS, portas Mach, bootstrap, GUI"]
    APP -->|"imports _nome"| DYLD
    DYLD -->|"resolve contra os exports"| LS
    DYLD -->|"carrega se existir"| DISCO
    DISCO --> LS
    LS -->|"cx_syscall"| TRAP
    TRAP --> K
```

O app nunca fala com o kernel diretamente. Cada import do Mach-O (`_open`, `_objc_msgSend`, `_dispatch_async`...) é ligado a um export do `libSystem.mos` ou de uma dylib Mach-O real do disco. Só o `libSystem.mos` faz syscalls, pela ABI própria do mOS (`int 0x80`). Não há a tabela de syscalls do XNU (`0x2000000 + n`): veja [interface-xnu-mach-bsd.md](interface-xnu-mach-bsd.md).

## Páginas

| Página | Assunto |
|---|---|
| [carregador-mach-o.md](carregador-mach-o.md) | Fat/universal, LC_* aceitos, layout do processo, resolução de símbolos, binds, chained fixups, dlopen, limites e mensagens de recusa |
| [libsystem.md](libsystem.md) | Como o `libSystem.mos` é compilado, o `kshim/`, como os exports saem, prefixos, o embutimento no kernel e o arm64 |
| [interface-xnu-mach-bsd.md](interface-xnu-mach-bsd.md) | Syscalls BSD, traps Mach, portas, commpage, TSD/TLS, pthread, sinais, kqueue, fork/spawn |
| [ipc-xpc-launchd.md](ipc-xpc-launchd.md) | Bootstrap, launchd, XPC, Launch Services e Gatekeeper |
| [c-e-cxx.md](c-e-cxx.md) | A partida (`cx_start`), libc, libm do musl, malloc, TLV, C++ (`new`, RTTI, exceções, libc++) |
| [runtime-objc.md](runtime-objc.md) | Runtime Objective-C: classes, `objc_msgSend`, memória, exceções, limites |
| [runtime-swift.md](runtime-swift.md) | Os quatro caminhos do Swift: runtime real, runtime em C, stubs e Embedded |
| [dispatch-e-blocos.md](dispatch-e-blocos.md) | libdispatch, blocos, `os_unfair_lock`, `os_log` |
| [versoes-e-retrocompatibilidade.md](versoes-e-retrocompatibilidade.md) | A versão de macOS que o mOS informa, LC_BUILD_VERSION, binários antigos, i386, FairPlay |
| [como-adicionar-um-simbolo.md](como-adicionar-um-simbolo.md) | Passo a passo: do símbolo ausente achado pelo `machocheck` até o export e o teste |

## Estado em uma tabela

Legenda: **implementado e testado** (com o teste e onde roda), **parcial** (existe mas com limites conhecidos), **não existe**.

| Peça | Estado | Evidência |
|---|---|---|
| Mach-O 64 bits thin e fat, x86_64 | implementado e testado | `machotest` no host; apps no QEMU ([../../compat-apps.md](../../compat-apps.md)) |
| Chained fixups (formatos 1, 2, 6, 9, 12) | implementado e testado | [tools/chained_ptr_test.c](../../../tools/chained_ptr_test.c): 41/41 ok (rodado em 13/12/2026) |
| Fixups do cache compartilhado (formato 13) | não existe (recusado) | `run_chained` em [macho.c](../../../kernel/compat/macho.c) |
| Lazy bind | parcial: resolvido na carga, não na 1ª chamada | `run_bind(..., lazy=true)` |
| `dlopen`/`dlsym` | implementado | `SYS_DYLD` em `macho.c`, [dlfcn.c](../../../userland/libsystem/dlfcn.c) |
| `dlclose` | parcial: nunca descarrega a imagem | `MOS_DYLD_CLOSE` em `macho.c` só decrementa `refs` |
| i386 e binários de 32 bits | não existe (recusado) | `pick_slice` e `parse` em `macho.c` |
| Executáveis anteriores ao macOS 10.8 (sem `LC_MAIN`) | parcial: só se exportarem `_main` | tratamento de `LC_UNIXTHREAD` |
| Checagem de versão mínima (`minos`) | não existe (só exibida) | `LC_BUILD_VERSION` em `macho.c`; `LSMinimumSystemVersion` em [bundle.c](../../../kernel/compat/bundle.c) |
| Portas Mach entre processos | implementado e testado | `machtest: PASS` no QEMU ([../../porte-vscode.md](../../porte-vscode.md)); `machsem` 41/41 no `machotest` ([../../testes-linux.md](../../testes-linux.md)) |
| XPC entre processos do mOS | implementado e testado | `xpctest` 24/24 no machotest ([../../compat-apps.md](../../compat-apps.md)) |
| Instrução `syscall` crua do XNU | não existe | sem `LSTAR`; veja [interface-xnu-mach-bsd.md](interface-xnu-mach-bsd.md) |
| Commpage | parcial: só arm64 | [kernel/mm/memory.c](../../../kernel/mm/memory.c) |
| Runtime ObjC | implementado, com limites | `tests-objcrt` 25/25 ([../../swift-objc-runtime.md](../../swift-objc-runtime.md), 7/11/2026) |
| `@synchronized` (`objc_sync_enter`) | stub: não trava | [objc.c](../../../userland/libsystem/objc.c) |
| Swift com o runtime real | implementado, mas sai stub no build do Mac | `/usr/lib/swift` da imagem de 13/12/2026: 24 dylibs com a marca `STUB mOS libswift` |
| Exceções C++ | implementado; no fallback do x86_64, uma exceção ativa por processo | `cxx_unwind.c`, libc++abi do disco; `@throw/@catch/@finally` em `tests-a64libsys` 36/36 (arm64, [../../tradutor-arm64.md](../../tradutor-arm64.md)) |
| libdispatch | implementado e testado | `dispatch_hosttest` 41/41 (host); `tests-dispatch` 19/19 no QEMU ([../../swift-objc-runtime.md](../../swift-objc-runtime.md)) |
| FairPlay / apps criptografados da App Store | não existe, e não vai existir | `ls_install_app` recusa `SC_Info` ([launchsvc.c](../../../kernel/compat/launchsvc.c)) |

## A regra geral

Desde o commit 0dd748d2 (13/12/2026), vale a regra do [CLAUDE.md](../../../CLAUDE.md): **compatibilidade é geral, nunca por app.** Nada em `userland/libsystem`, `userland/frameworks` ou `kernel/compat` pode ter nome ou bundle id de app em arquivo, função ou `if`. O código vai no arquivo do framework ou da biblioteca que o macOS tem. A métrica de progresso é [tools/sdk-cobertura.py](../../../tools/sdk-cobertura.py) (exports contra os `.tbd` do SDK). O placar está em [../../compat-cobertura.md](../../compat-cobertura.md) e o plano em [../../compat-geral.md](../../compat-geral.md).

## Divergências encontradas

Pontos em que um documento antigo, ou um comentário, não bate com o código de 13/12/2026 (HEAD 0dd748d2; o commit 33b5ec6e entrou durante a escrita e não foi medido). Nesses casos vale o código.

**Contagens**
- Os docs de 10/11/2026 dão 6975 e 6977 exports para o libSystem. O `build/libSystem.mos` de 13/12/2026 17:33 tem **23.345** (x86_64) e **23.506** (arm64), com a regra do carregador (GLOBAL, definido, tipo ≤ 2). O `machocheck` dá o mesmo total x86_64.
- [../../swift-runtime-real.md](../../swift-runtime-real.md) fala em "209 `swift_*`" no libSystem. O grep em `userland/libsystem` acha 92 definições `swift_*`.
- [../../foundation-swift-187.md](../../foundation-swift-187.md): o título diz 187, mas o total do documento é 118. O `fitest` citado não é chamado no build.
- [../../stubs.md](../../stubs.md): as contagens mudaram (553 → 523 etc.), o arquivo `swiftui_imports.c` não existe, as exceções C++ estão em `cxx_unwind.c`, e Unicode e compressão já são reais. [../../compat-geral.md](../../compat-geral.md) e o próprio `tools/sdk-cobertura.py` também citam `swiftui_imports.c`.
- [tools/libswift_image_test.c](../../../tools/libswift_image_test.c) espera 12 entradas `libswift*`, mas [kernel/include/libswift_image.h](../../../kernel/include/libswift_image.h) tem 26. Resultado em 13/12/2026: 141/142. O teste não roda no `build.sh`.

**Interface XNU**
- [../../darwin-bsd-mach.md](../../darwin-bsd-mach.md) diz que task e thread são só nomes fixos. O kernel tem objetos `KP_TASK` e `KP_THREAD` ([kernel/proc/machipc.c](../../../kernel/proc/machipc.c)).
- O mesmo doc lista como faltando `getattrlistbulk`, `setattrlist`, `fsgetpath`, SysV IPC, `pid_suspend`, `launch_data`, `vproc`, `os_sync_wait_on_address`, `os_unfair_recursive`, `semop` e `bootstrap_parent`. Todos existem no libSystem. A tabela "Hoje" está superada.
- O mesmo doc afirma que a instrução `syscall` dá `#UD`, sem a ressalva de que depende do `EFER.SCE` deixado pelo firmware.
- [../../sinais.md](../../sinais.md) diz que o kernel numera os sinais "como o Linux" onde o macOS difere. É verdade para USR1 10, USR2 12 e CHLD 17, mas não para STOP 20 e BUS 30 (no Linux são 19 e 7; `SIG_STOP` 20 em [kernel/proc/cred.c](../../../kernel/proc/cred.c)). O app não vê esses números: o libSystem traduz (`cx_sig_to_mos`). O doc também omite que a falta vira exceção Mach antes de virar sinal.
- "Não há commpage" aparece em [../../pagesize-arm64.md](../../pagesize-arm64.md), [../../tradutor-arm64-pendencias.md](../../tradutor-arm64-pendencias.md), [../../tradutor-arm64-runtime-falta.md](../../tradutor-arm64-runtime-falta.md), [../../tradutor-arm64.md](../../tradutor-arm64.md) e num comentário de `a64rt/rt.c`. A commpage arm64 existe em 0xFFFFFC000 (`kernel/mm/memory.c`). A de x86_64 é que não existe.

**IPC**
- [../../compat-apps.md](../../compat-apps.md) diz que o XPC é "sem serviço". Há conexões reais entre processos, pelo bootstrap do kernel.

**Swift e ObjC**
- [../../swift-runtime-real.md](../../swift-runtime-real.md) diz que o `build-libswift-real.sh` não refaz a cadeia e que só há Linux. O cabeçalho do script refaz a cadeia com `MOS_SWIFT_REBUILD=1`. O doc também diz que falta o porte do SwiftUI; o script `.py` dele existe. [../../compat-geral.md](../../compat-geral.md) repete o "não a refaz".
- [../../swift-objc-runtime.md](../../swift-objc-runtime.md) fala em `.a` estático, "falta pôr dylibs na imagem", "overlay como imagem extra" (o carregador já puxa `libswiftFoundation` junto da Foundation), "isa OS_* falta" e "`_dispatchPreconditionTest` sempre verdadeiro". Os títulos 38/38 e 30/30 não batem com as tabelas, que dão 14/14 e 9/9.
- [../../swift-runtime-frente.md](../../swift-runtime-frente.md), item 7: o executor global (`mos_executor.cpp`) não usa `dispatch_async_swift_job`; tem 4 threads próprias.
- [../../checklist-compat.md](../../checklist-compat.md) linha 17: `_objc_msgForward` e `raise:format:` já existem.

**C e C++**
- [../../runtime-c-cxx.md](../../runtime-c-cxx.md): `getwc`, `swprintf`, `wcstod`, `matrix_identity`, `newlocale` e "`__cxa_throw` aborta em `libcxx.c`" estão superados.
- [../../libsys-pendencias.md](../../libsys-pendencias.md): `long double`, NSInvocation na pilha e `qsort_r` O(n²) estão superados.
- [../../testes-linux.md](../../testes-linux.md) linha 9: o patch do `.eh_frame` já roda dentro do `tools/build.sh`.
- [../../gap-ravynos.md](../../gap-ravynos.md) é muito antigo (loader parcial, runtime ObjC ausente, 31 syscalls).

**Comentários no código** (não alterados; ficam registrados aqui)
- `userland/libsystem/mach.c` linha 4 diz que o mOS "não tem portas Mach". Tem.
- `kernel/compat/libsystem_blob.S` diz que o libSystem é "compilado por tools/build-libsystem.ps1". Esse script (Windows) existe, mas no Mac e no Linux quem compila é o `tools/build.sh`, que também grava o hash na 1ª linha do `.S`.
- `userland/libsystem/xpc.c` (cabeçalho) e `userland/sdk/swift-objc/Concurrency/mos_executor.cpp` (cabeçalho) dizem que a libdispatch do mOS roda o trabalho na hora, na thread de quem chama. Hoje `dispatch.c` tem pool de threads por QoS (veja [dispatch-e-blocos.md](dispatch-e-blocos.md)).
- `userland/libsystem/objc_exc.c` diz que o `__cxa_throw` desenrola pelo "libunwind do LLVM"; no x86_64 os `_Unwind_*` são os de `cxx_unwind.c`, e o libunwind do LLVM não é ligado.
- Comentários desatualizados também em `extra.c` linha 2 e `unwind_ls.c` linhas 2–3.

**Inconsistência dentro do código**
- `uname()` ([extra.c](../../../userland/libsystem/extra.c)) informa release **24.0.0**, mas `kern.osrelease` ([sysctl.c](../../../userland/libsystem/sysctl.c)) dá **23.0.0** e `kern.osproductversion` dá **14.0**. O Darwin 24 corresponde ao macOS 15. Veja [versoes-e-retrocompatibilidade.md](versoes-e-retrocompatibilidade.md).
- Os shims do Homebrew (`tools/brew-shims/sw_vers` e `SystemVersion.plist`) dizem macOS **14.7.6** (23H626), enquanto o libSystem diz 14.0 (23A344). Só o `tools/stage-brew.ps1` os instala.
- O `machocheck` conta símbolos WEAK do libSystem como presentes; o carregador só indexa GLOBAL. Hoje isso não muda o total, porque o `patch-ehframe.py` promove os `unw_*`/`_Unwind_*` WEAK a GLOBAL, mas os dois podem divergir se aparecer outro WEAK.
