# C e C++: partida, libc, libm, malloc, TLV e exceções

## A partida (`cx_start`)

O carregador entra em `cx_start` ([libc.c](../../../userland/libsystem/libc.c)) com um `cx_start_t` (veja [carregador-mach-o.md](carregador-mach-o.md)). Em ordem:

1. `environ = envp` e `cx_image_base`.
2. `cx_libc_init()`: malloc e o resto da libc.
3. `cx_tsd()`: cria o TSD da thread principal e aponta o GS para ele. No macOS o processo já nasce com `gs:[0] = pthread_self`, e há runtimes (o Bun, por exemplo) que leem `gs:[0]` antes de qualquer chamada de pthread.
4. `NXArgc`, `NXArgv` e `__progname`.
5. `cx_stdio_init()`.
6. `cx_objc_boot(seções, n)`: registra as classes, categorias e seletores das imagens (veja [runtime-objc.md](runtime-objc.md)).
7. Os inicializadores de `__mod_init_func`, chamados com `(argc, argv, envp, apple, 0)` como no dyld, e depois os de `__init_offsets` (relativos à imagem).
8. `exit(main(argc, argv, envp, apple))`.

## libc

| Peça | Como está | Onde |
|---|---|---|
| `errno` | por thread, no slot TSD 103 | [extra.c](../../../userland/libsystem/extra.c) |
| `atexit` | até 64 entradas (`MAX_ATEXIT`), também usadas por `__cxa_atexit` | `libc.c` |
| `__cxa_finalize` | não existe (nenhuma imagem é descarregada) | |
| `FILE` | começa com um prefixo de 152 bytes no layout do `__sFILE` do macOS, para código que lê campos direto | [stdio.c](../../../userland/libsystem/stdio.c) |
| `printf` | `%Lf` é tratado como `double`; precisão até 40 casas; não há argumentos posicionais (`%1$d`) | `stdio.c` |
| `qsort` | heapsort, O(n log n), sem recursão (não é estável); `qsort_r` e `qsort_b` em `sortb.c` | `libc.c` |
| Locale | `C`, `en` e `pt` | |

### malloc

Próprio, sobre `brk` (`libc.c`):

- Lista livre ordenada por endereço, com coalescência dos vizinhos (first-fit).
- Blocos pequenos (até 1024 bytes com o cabeçalho, `SMALL_MAX`) vão para caixas por tamanho exato, listas LIFO reabastecidas de 32 em 32.
- Cabeçalho de 16 bytes com marca (`MAGIC_USED`), o que pega boa parte dos `free` duplos.
- Uma trava global sobre futex (o mesmo protocolo do `pthread_mutex`).
- Zonas `malloc_zone_*` em [mzone.c](../../../userland/libsystem/mzone.c), até 8.
- `valloc` não alinha à página.

## libm

A libm é a do **musl 1.2.5** (MIT), 234 fontes, compilada por [tools/build-libm-musl.sh](../../../tools/build-libm-musl.sh) e ligada dentro do libSystem. As funções que o clang do macOS gera chamadas sozinho, como `__sincos_stret` e `__exp10`, também são exportadas (conferido no `libSystem.mos` de 13/12/2026).

## Variáveis thread-local (TLV)

- O carregador troca `__tlv_bootstrap` por `cx_tlv_bootstrap` e grava um registro `{modelo, init, total, índice}` por imagem na área de stubs.
- O acesso passa por [tlv.S](../../../userland/libsystem/tlv.S) e `cx_tlv_get` ([darwin.c](../../../userland/libsystem/darwin.c)), com até 128 imagens.
- `_tlv_atexit` (destrutores de TLV) está em [extra.c](../../../userland/libsystem/extra.c).
- Sem FSGSBASE na CPU, o TSD é uma tabela global, e as TLV ficam compartilhadas entre threads.
- Seções `S_THREAD_LOCAL_INIT_FUNCTION_POINTERS` não são suportadas: o carregador recusa a imagem.

## C++

Há duas camadas: o que o libSystem tem dentro e a libc++ real do disco.

```mermaid
flowchart LR
    APP["app C++"] -->|"LC_LOAD_DYLIB libc++.1.dylib"| Q{"/usr/lib/libc++.1.dylib existe?"}
    Q -->|sim| D["libc++ + libc++abi reais do LLVM<br/>(tools/build-libcxx.sh)"]
    Q -->|não| F["fallback no libSystem:<br/>cxxabi.c, libcxx.c"]
    D --> U["_Unwind_* de cxx_unwind.c (x86_64)"]
    F --> U
```

- **libc++ do disco**: [tools/build-libcxx.sh](../../../tools/build-libcxx.sh) compila a libc++ do LLVM como dylib Mach-O para `x86_64-macos.12.0` (e `aarch64-macos.12.0`), com a libc++abi dentro. O carregador a usa sempre que o arquivo existe.
- **Fallback no libSystem**: [cxxabi.c](../../../userland/libsystem/cxxabi.c) tem `operator new`/`delete`, os guards de estáticos locais (`__cxa_guard_*`) e o básico da ABI. [libcxx.c](../../../userland/libsystem/libcxx.c) tem um conjunto pequeno de símbolos da libc++ com RTTI zerada.
- **Desenrolador e exceções** ([cxx_unwind.c](../../../userland/libsystem/cxx_unwind.c)): no x86_64 o libSystem tem o próprio desenrolador. Ele lê o `.eh_frame` (do ELF e o `__eh_frame` do Mach-O) e o `__unwind_info`/`__compact_unwind`, e implementa `_Unwind_RaiseException`, `_Unwind_Resume`, os acessores, `__gxx_personality_v0` (lê a LSDA), `__cxa_throw`, `__cxa_begin_catch`/`end_catch`, `std::current_exception` e `std::rethrow_exception`.
  - Limite do fallback: **uma exceção ativa por processo** (o comentário do arquivo diz que é por falta de TLS no libSystem freestanding), catch sem conversão para classe base, até 128 quadros.
  - O libunwind do LLVM (o do zig) é compilado para o teste de host, mas **não é ligado no x86_64**. No arm64 é ligado e fornece os `_Unwind_*`.
- `tools/patch-ehframe.py` grava o `.eh_frame` do próprio libSystem em `cx_ls_ehframe`, para que uma exceção consiga atravessar quadros do próprio libSystem.
- `@try`/`@catch` do Objective-C usa a libc++abi do disco (veja [runtime-objc.md](runtime-objc.md)).

## Bibliotecas de terceiros dentro do libSystem

| Biblioteca | Versão / licença | Observação |
|---|---|---|
| libm do musl | 1.2.5, MIT | 234 fontes |
| zlib | 1.3.2 | também como `/usr/lib/libz.1.dylib` no disco |
| libcompression | ZLIB, LZ4, LZFSE, LZMA (liblzma 0BSD), Brotli (MIT) | `LZBITMAP` devolve 0 |
| bzip2 | implementação própria (`bzip2.c`, `bzip2_enc.c`) | |
| SQLite | 3.54.1 (`sqlite3_mos.c`) | a `libsqlite3` do disco é 3.50.4 |
| libffi | `ffi_mos.c`, MIT | x86_64 e arm64 (17/17 no arm64) |

## Testado onde

- `libc_*_hosttest.sh`, `funopen_hosttest.sh` e afins: a libc do mOS compilada no host e comparada com a do host (padrão em [como-adicionar-um-simbolo.md](como-adicionar-um-simbolo.md)).
- `unw_hosttest`: a API pública da libunwind no host (`tools/build.sh`, seção `==> unw_hosttest`).
- Exceções C++ em apps reais: registros em [../../compat-apps.md](../../compat-apps.md).

## O que não existe ou é parcial

- `__cxa_finalize`.
- `long double` de 80 bits no `printf` (`%Lf` sai como `double`), argumentos posicionais.
- Mais de uma exceção C++ ativa ao mesmo tempo no fallback do x86_64.
- Locales além de C, en e pt.
- `S_THREAD_LOCAL_INIT_FUNCTION_POINTERS`.
