# ABI arm64 da Apple (Darwin PCS)

[← índice](README.md)

O tradutor executa código compilado para macOS arm64. Esse código segue o **Darwin PCS**, a variante da Apple do
AAPCS64. O motor em si não depende da ABI (ele executa instruções); a ABI importa em três lugares:

1. no **libSystem arm64**, que é compilado pelo mOS e precisa falar a mesma ABI que os apps e as dylibs da Apple;
2. no **assembly à mão** do libSystem (`objc_msgSend`, trampolins, `setjmp`, TLV, chamadas genéricas);
3. no **runtime**, onde ele monta quadros de sinal, chama o `_sigtramp` e cria threads.

## Diferenças do AAPCS64 que importam

| Assunto | AAPCS64 (Linux) | Darwin PCS (Apple) | Onde aparece no mOS |
|---|---|---|---|
| x18 | Registrador de plataforma, pode ser usado | Reservado: o código nunca toca | `-ffixed-x18` no build do libSystem; o motor guarda x18 como qualquer outro |
| Variádicos | Seguem a convenção dos fixos (registradores, depois pilha) | **Todos na pilha**, cada um num slot de 8 bytes | `objc_msgSend` não precisa copiar nada: os variádicos já estão na pilha do chamador |
| `va_list` | Struct com 5 campos (`__stack`, `__gr_top`, ...) | `char*` | Qualquer `vprintf` do libSystem |
| Argumentos pequenos (i8, i16) | O chamado estende | **O chamador** estende (signext/zeroext) | Conferido no IR por `check-abi-arm64.ps1` |
| Argumentos na pilha | Slots de 8 bytes | Empacotados pelo **tamanho natural** (um `char` ocupa 1 byte) | idem |
| `long double` | 128 bits (quad) | = `double` | Sem FP de 128 bits no libSystem |
| `char` | Sem sinal | **Com sinal** | `-fsigned-char` |
| Red zone | Nenhuma garantida | 128 bytes abaixo do `sp` | O runtime pula 128 bytes antes do quadro de sinal ([syscalls-e-sinais.md](syscalls-e-sinais.md)) |
| TLS do sistema | `TPIDR_EL0` | TSD em **`TPIDRRO_EL0`**, lido com `& ~7` | `extra.c`, linha 34; o runtime grava pela syscall 0x4D00 ou pelo `platform_syscall` (`x3` = 2) |
| Retorno de struct grande | x8 | x8 (igual) | Não há `objc_msgSend_stret` em arm64; o libSystem o mantém como sinônimo |
| HFA/HVA | v0..v3 | v0..v3 (igual) | `ffi_arm64.S` |
| `thread_local` | TLS do ELF | Descritor `{thunk, key, offset}`: `*(desc)` com x0 = descritor; o thunk preserva x1..x28, fp, lr e q0..q31 inteiros (`CSR_AArch64_TLS_Darwin`) | `tlv_arm64.S` |
| Swift (`swiftcc`) | | `self` em x20, erro em x21, resultado indireto em x8 | Vem das bibliotecas Swift arm64 reais; o libSystem arm64 exclui o Swift escrito à mão para x86 (abaixo) |
| `jmp_buf` | | 48 ints (192 bytes; `sigjmp_buf` 49): x19..x28, fp/lr, sp, d8..d15, máscara | `sigjmp_arm64.S`. A Apple embaralha fp/lr/sp com um segredo do processo; o mOS não |

## Como o libSystem arm64 fica com essa ABI

O libSystem arm64 é um ELF (o carregador do mOS só lê ELF static-pie para o libSystem), mas a ABI tem de ser a do
Mach-O. A solução está em [tools/build-libsystem-arm64.sh](../../../tools/build-libsystem-arm64.sh):

- **Triplo `arm64-apple-macos11-elf`**. O clang e o LLVM decidem a ABI pelo SO do triplo (Darwin) e o contêiner pelo
  ambiente (`-elf`). O código sai igual ao de `-target aarch64-macos`.
- Flags: `-mcpu=apple-m1 -fPIC -ffixed-x18 -fsigned-char -funwind-tables -ffreestanding -fno-builtin
  -fno-stack-protector -fno-common`.
- O caminho óbvio, ELF puro com `-target-abi darwinpcs`, **não serve**: o `va_list` e o `va_start` continuam os do
  AAPCS e os variádicos saem errados (registro em [tradutor-arm64.md](../../tradutor-arm64.md), conferido no assembly).

### Verificação

`tools/check-abi-arm64.ps1` compila cada `.c` do `userland/libsystem` (e `tools/a64tests/libsys_abi*.c`) das duas
formas, Mach-O e ELF, até o IR do LLVM, e compara. A ABI de C (classificação de argumentos, HFA, sret, byval,
signext/zeroext, layout de structs) fica escrita no IR; o backend escolhe a convenção pelo SO, que é o mesmo. Diferenças
aceitas: triplo e datalayout (`m:o` × `m:e`), alinhamento *preferido* de i8/i16 em globais e locais,
`llvm.used` × `llvm.compiler.used`.

| Registro | Resultado |
|---|---|
| [tradutor-arm64.md](../../tradutor-arm64.md) (8 nov. 2026) | 99/99 arquivos iguais, 8040 funções |
| [libsys-pendencias.md](../../libsys-pendencias.md) | 101/101 arquivos |

O script é PowerShell e eu não o rodei. O `userland/libsystem` tem hoje 475 arquivos `.c`, então os dois números são de
uma árvore mais antiga; um placar atual precisa ser rodado de novo (ver as divergências no [README](README.md)).

## Assembly arm64 próprio do libSystem

O build pula as versões x86 (`objc_msg.S`, `objc_tramp.S`, `sigjmp.S`, `start.S`, `tlv.S`) e usa:

| Arquivo | O que faz |
|---|---|
| [objc_msg_arm64.S](../../../userland/libsystem/objc_msg_arm64.S) | `objc_msgSend` e variantes: guarda x0..x8 e q0..q7, busca o IMP em C (`cx_msg_lookup`, cache por classe) e salta com os argumentos intactos |
| [objc_tramp_arm64.S](../../../userland/libsystem/objc_tramp_arm64.S) | Trampolins de `imp_implementationWithBlock`: 4096 entradas de 32 bytes; só usa x16/x17 |
| [sigjmp_arm64.S](../../../userland/libsystem/sigjmp_arm64.S) | `setjmp`/`longjmp`/`sigsetjmp`/`siglongjmp` com o `jmp_buf` do Darwin |
| [tlv_arm64.S](../../../userland/libsystem/tlv_arm64.S) | `_tlv_bootstrap`, `___chkstk_darwin` |
| [libc_arm64.S](../../../userland/libsystem/libc_arm64.S) | `memcpy`, `memmove`, `memset`, `sys_icache_invalidate` (DC CVAU por linha, DSB, IC IVAU por linha: o motor vê o IC IVAU e invalida o JIT) e `pthread_jit_write_protect_np` (syscall 0x4D02) |
| [ffi_arm64.S](../../../userland/libsystem/ffi_arm64.S) | `cx_a64_call`: chamada genérica com o quadro montado em C (NSInvocation) |

### Fontes que ficam de fora

`X86_SWIFTCC='combine_link.c combine_meta.c combine_meta.S'`: têm a convenção Swift do x86_64 escrita à mão (self em
r13, erro em r12). No processo arm64 esses tipos vêm das bibliotecas Swift arm64 de verdade. `PORTAVEIS='swiftui_geom.c'`
é C puro e entra.

## Para quem escreve assembly arm64 no mOS

- Não use x18.
- Não presuma que variádicos chegam em registradores.
- Preserve x19..x28, fp, sp e d8..d15 (como no AAPCS64).
- x16 e x17 são livres para trampolins (IP0/IP1).
- O símbolo C no ELF do mOS não tem `_`; num teste de host Mach-O, tem. `ffi_arm64.S` resolve com
  `__USER_LABEL_PREFIX__`.
