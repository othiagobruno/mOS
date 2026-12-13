# Memória e página de 16 KiB

[← índice](README.md)

## Endereço do guest = endereço do host

O tradutor não tem MMU de software. Um ponteiro do guest é usado direto pelo interpretador e pelo código gerado
([a64_mem.h](../../../userland/a64/a64_mem.h)). O processo arm64 tem o mesmo espaço de endereços de um processo
x86_64 do mOS; o runtime e o JIT moram nele, em faixas fixas (mapa completo em
[arquitetura.md](arquitetura.md#mapa-de-memória-do-processo-arm64)).

Consequências:

- uma página ausente vira uma exceção do host (SIGSEGV), que o runtime traduz num sinal do guest
  ([syscalls-e-sinais.md](syscalls-e-sinais.md));
- o guest consegue, em tese, escrever na memória do runtime. Não há isolamento entre os dois: o processo é um só;
- toda escrita que o **kernel** faz na memória do guest (o `read` num buffer, por exemplo) não passa pela proteção de
  página do JIT e precisa ser avisada ao cache de tradução (abaixo).

## A página que o guest vê

O kernel do mOS pagina tudo em 4 KiB. Um processo arm64 traduzido vê 16 KiB, que é o que o dyld, o malloc e o
PartitionAlloc de um app arm64 da Apple esperam. A constante única é `A64_GUEST_PAGE` = 16384
(`A64_GUEST_PAGE_SHIFT` = 14) em [a64rt_abi.h](../../../userland/a64rt/a64rt_abi.h), linha 162. O libSystem arm64
inclui [userland/libsystem/a64page.h](../../../userland/libsystem/a64page.h), que só entra no build `aarch64`.

| Quem pergunta | x86_64 | arm64 traduzido |
|---|---|---|
| `hw.pagesize` (8 bytes) | 4096 ([sysctl.c](../../../userland/libsystem/sysctl.c), linha 291) | 16384 (`A64_GUEST_PAGE`, tabela em `a64rt_abi.h`, linha 151) |
| `hw.pagesize32`, MIB `{CTL_HW, HW_PAGESIZE}` = `{6, 7}` | 4096 | 16384 |
| `vm.pagesize` | não está na tabela x86 | 16384 |
| `vm_page_size`, `vm_page_mask`, `vm_kernel_page_size`, `vm_kernel_page_mask` | 4096 / 4095 | 16384 / 16383 |
| `vm_page_shift`, `vm_kernel_page_shift` | 12 | 14 |
| `getpagesize`, `sysconf(_SC_PAGESIZE)` | 4096 | 16384 |
| `host_page_size`, `TASK_VM_INFO.page_size` | 4096 | 16384 |

A tabela segue [pagesize-arm64.md](../../pagesize-arm64.md), com uma correção: o doc diz que o valor x86_64 vem de
`darwin.c`, mas a tabela do sysctl hoje está em `sysctl.c` (ver as divergências no [README](README.md)).

## Regras do libSystem arm64

O libSystem arm64 conversa com o kernel em páginas de 4 KiB, mas só em páginas guest inteiras:

- `mmap` com comprimento 0, `MAP_FIXED` fora de 16 KiB ou arquivo com deslocamento fora de 16 KiB: `EINVAL`. O
  comprimento sobe até fechar a página guest.
- `munmap`, `mprotect`, `madvise`: endereço fora de 16 KiB é `EINVAL`; comprimento 0 é sucesso; o comprimento sobe.
- `PROT_NONE` na arena de `mmap` desmapeia as páginas de 4 KiB (`MOS_MUNMAP_KEEP`), para a guarda faltar de verdade.
  Outra proteção grava a PTE do span (sem execução, a página fica NX).
- `mach_vm_deallocate` segue o Mach (início desce, fim sobe); `mach_vm_protect` desalinhado devolve
  `KERN_INVALID_ADDRESS`.
- `mach_vm_region` numa faixa sem registro, que o kernel responde como página sintética de 4 KiB, vira a página guest
  de 16 KiB.
- Cada `mmap` novo realinha o cursor `mmap_next` a 16 KiB. Um buraco de menos de 16 KiB abaixo do cursor só volta por
  `MAP_FIXED`.
- `pthread_create` reserva uma página guest de guarda no começo da pilha; `pthread_attr_setguardsize(0)` tira a guarda.
- Um `mmap` feito com `svc` direto, sem o libSystem, continua em 4 KiB.

## Carregador

O carregador é o kernel ([kernel/compat/macho.c](../../../kernel/compat/macho.c)). Quando o link em andamento é arm64
(`ls_cur`), ele estende a imagem até o fim da página guest do último byte, sem mudar o `vmaddr` dos segmentos nem o
`vmsize` gravado; a proteção registrada sobe junto sem invadir o segmento seguinte. `IMAGE_BASE` (`USER_BASE` +
64 MiB) é múltiplo de 16 KiB e as imagens andam de 64 KiB, então os bytes a mais cabem.

Não há commpage arm64: `0xFFFFFC000` cai no mapa de identidade do kernel, abaixo de `USER_BASE`. Nada no libSystem
arm64 a lê.

## Escritas do kernel e o cache de tradução

[writes.c](../../../userland/a64rt/writes.c) (`a64rt_guest_writes`) diz, para cada syscall, que faixas da memória do
guest o kernel (ou o próprio runtime, nas syscalls emuladas) acabou de escrever. A fonte são os `uvm_copy_out` do
kernel. Cobre 25 rótulos de syscall (`READ`, `PREAD`, `READFILE`, `READDIR`, `PIPE`, `GETCWD`, `FDPATH`, `WAITPID`,
`WAITANY`, `PROCLIST`, `IMGATTACH`, `NET`, `SIG`, `TTY`, `DYLD`, `LS`, `MACH_PORT`, `MACH_BOOTSTRAP`, `MACH_VM`,
`MACH_MSG` com descritores OOL, `THREADCTL`, `WEB`, `UNIX` e outros), mais as famílias de dispositivo, fonte e GUI.

O fluxo depois de cada syscall do guest (`touch_writes` em [rt.c](../../../userland/a64rt/rt.c)):

```mermaid
flowchart LR
    S["syscall volta"] --> W["a64rt_guest_writes<br/>(até 16 faixas)"]
    W -- "lista estourou (-1)" --> ALL["a64_invalidate(0, tudo)"]
    W -- "faixas" --> HC{"a64_jit_has_code?"}
    HC -- não --> FIM["nada (caso comum,<br/>sem tomar a trava do JIT)"]
    HC -- sim --> INV["a64_invalidate(faixa)"]
```

O comentário no topo do arquivo resume a regra: uma faixa a mais só descarta tradução; uma a menos deixa código velho
executável. Quem acrescenta uma syscall que grava na memória do usuário precisa acrescentá-la aqui. `munmap` invalida a
faixa à parte, em `rt.c`.

## Teste que rodei

`tools/a64page_test.c` modela a política de `a64page.h` contra um cursor de `SYS_MMAP`/`SYS_MUNMAP`, sem o kernel.
Rodei em 2026-12-13 no macOS (Apple clang 21.0.0), em
`/private/tmp/claude-501/s/964979236529/scratchpad/tradutor/`, com
`clang -std=c11 -Wall -Wextra -Werror -O2 -o a64page_test tools/a64page_test.c`:

- 32 verificações ok;
- 1 falha: `FALHA hw.pagesize do x86_64 no darwin.c continua 4096`. É uma verificação textual que procura o valor em
  `userland/libsystem/darwin.c`; a tabela mudou para `sysctl.c`, que continua com 4096. O comportamento está certo, o
  teste está desatualizado. Não alterei o teste (está fora desta pasta).

O teste dentro do mOS é `userland/tests-a64rt/main.cpp pagina` ([testes-e-oraculo.md](testes-e-oraculo.md)).
