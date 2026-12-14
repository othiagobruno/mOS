# Página de 16 KiB do processo arm64

O kernel do mOS pagina tudo em **4 KiB** (PTE, `SYS_MMAP`, `SYS_MUNMAP`, copy-on-write). Um processo **x86_64** continua vendo 4 KiB em todas as APIs. Um processo **arm64 traduzido** vê **16 KiB**, que é o que o dyld, o malloc e o V8/PartitionAlloc de um app macOS arm64 usam para alinhar `mmap`, `mprotect`, guard pages e segmentos Mach-O.

Isto não é um kernel ARM64 e não é execução nativa. O tradutor (`userland/a64`, `userland/a64rt`) continua em x86_64. A granularidade de 16 KiB mora no libSystem arm64 e no carregador, e vira várias páginas de 4 KiB no kernel.

## Onde cada valor aparece

| Quem pergunta | x86_64 | arm64 traduzido |
|---|---|---|
| `hw.pagesize` (sysctl por nome, 8 bytes) | 4096 (`darwin.c`) | 16384 (`A64_GUEST_PAGE`) |
| `hw.pagesize32` e o MIB `{CTL_HW, HW_PAGESIZE}` = `{6, 7}` (4 bytes) | 4096 | 16384 |
| `vm.pagesize` (4 bytes) | não está na tabela x86 | 16384 |
| `vm_page_size`, `vm_page_mask`, `vm_kernel_page_size`, `vm_kernel_page_mask` | 4096 / 4095 | 16384 / 16383 |
| `vm_page_shift`, `vm_kernel_page_shift` | 12 | 14 |
| `getpagesize`, `sysconf(_SC_PAGESIZE)` (`_SC_PAGESIZE` = 29) | `vm_page_size` | 16384 |
| `host_page_size`, `task_info` `TASK_VM_INFO.page_size` | 4096 | 16384 |

Não existe sysctl de `hw.pagesize` no kernel: a tabela é do libSystem. Não existe commpage arm64 (os endereços baixos não são memória de usuário). O dyld da Apple não carrega o processo; quem mapeia os segmentos é `kernel/compat/macho.c`.

A constante única é `A64_GUEST_PAGE` em `userland/a64rt/a64rt_abi.h`. O libSystem arm64 inclui `userland/libsystem/a64page.h`, que só entra no build `aarch64`.

## O que o guest arm64 faz com 16 KiB

`mmap`, `munmap`, `mprotect` e `madvise` do libSystem arm64 falam com o kernel em páginas de 4 KiB, mas só em páginas guest inteiras.

- `mmap` com comprimento 0 devolve `EINVAL`. `MAP_FIXED` com endereço fora de 16 KiB devolve `EINVAL`. Arquivo com deslocamento fora de 16 KiB devolve `EINVAL` (`MAP_ANON` ignora o deslocamento). O comprimento sobe até fechar a página guest.
- `munmap` / `mprotect` / `madvise` (`MADV_DONTNEED`, `MADV_FREE`, `MADV_FREE_REUSABLE`): endereço fora de 16 KiB é `EINVAL`; comprimento 0 é sucesso; o comprimento sobe até a página guest.
- `PROT_NONE` na arena de `mmap` (`USER_MMAP_BASE` para cima) **desmapeia** as páginas de 4 KiB da página guest (`MOS_MUNMAP_KEEP` no `mprotect`, para a faixa continuar do processo). É o que faz uma guarda faltar de verdade. Com outro prot, `b = 7` grava a PTE do span inteiro: sem execução a página fica NX (`docs/mm-shared.md`). No x86 a página presente continua legível.
- `MAP_FIXED|MAP_ANON` troca as páginas guest inteiras. Com `PROT_NONE`, o trecho fica sem páginas.
- `mach_vm_deallocate` / `vm_deallocate` seguem o Mach, não o POSIX: o início desce até a página guest e o fim sobe. `mach_vm_protect` com endereço desalinhado devolve `KERN_INVALID_ADDRESS` e o tamanho sobe até a página guest.
- `mach_vm_region` numa faixa que o kernel responde como uma página sintética de 4 KiB com proteção 7 (nada registrado) vira a página guest de 16 KiB que contém o endereço. Faixa registrada passa como está. Isto só é seguro porque o libSystem e o carregador arm64 registram múltiplos de 16 KiB.

O `mmap_next` do processo é um cursor só, em passos de 4 KiB, e o `rt_alloc` do tradutor também anda nele. As faixas do `rt_alloc` têm início e fim em 16 KiB e pelo menos 2 MiB (pedidos pequenos saem de um pool), e o `munmap` do guest é recortado contra elas (`userland/a64rt/rtmem.h`): o arredondamento a 16 KiB de uma faixa do guest não alcança o runtime. Cada `mmap` novo do guest realinha o cursor a 16 KiB (uma sonda de 28 KiB, abaixo do alinhamento de 2 MiB do kernel) e devolve os 4 KiB que o kernel soma depois da faixa. Um buraco de menos de 16 KiB abaixo do cursor não volta para o próximo `mmap`; só `MAP_FIXED` o reaproveita. Faixas a partir de 2 MiB continuam com o alinhamento de potência de 2 do kernel, que já é múltiplo de 16 KiB.

### Memória Mach no kernel (`mach_make_memory_entry`, `mach_vm_map`, OOL)

Estes caminhos mapeiam direto no cursor do kernel, sem passar pelo `a64page.h`, então o arredondamento é do kernel (`kernel/proc/machipc.c`). A página vem de `macho_page_size(p)` (`kernel/compat/macho.c`): 16 KiB quando o link do processo é arm64 (`K->arch`, que o fork copia), 4 KiB no resto. As contas ficam em `kernel/include/machpage.h`. Com 4 KiB, elas são as mesmas de antes, e o x86_64 não muda.

- `mach_make_memory_entry` com `MAP_MEM_NAMED_CREATE`: o tamanho sobe até 16 KiB, e o objeto tem as 4 páginas de 4 KiB. O `*size` devolvido é o arredondado, como no Mach. Uma entrada de 0x28 bytes vale 0x4000.
- `mach_make_memory_entry` sobre memória já mapeada: o objeto são as páginas guest inteiras de `[offset, offset + size)`, a partir da página guest de `offset`. O deslocamento dentro dela fica na entrada (`moff`), e a entrada vai até o fim da última página guest.
- `mach_vm_map` com objeto: o mapeamento começa na página guest do byte pedido e cobre páginas guest inteiras. O endereço devolvido é a base mais o deslocamento. Com `VM_FLAGS_ANYWHERE`, a base é o cursor arredondado para cima até 16 KiB. Sem ele, um endereço fora de 16 KiB devolve `KERN_INVALID_ADDRESS`. Se o objeto acaba antes do fim da página guest (uma entrada de 4 KiB vinda de um processo x86_64), o resto sai zerado e privado.
- Memória OOL e vetor de portas OOL de um `mach_msg` recebido: começam em 16 KiB, e o resto da página guest sai zerado.

Sem isto, uma entrada pequena ficava em 4 KiB no meio de uma página guest, e o `mach_vm_deallocate` do guest, que desce até 16 KiB, desmapeava o vizinho de baixo (o caso do VS Code em `docs/tradutor-arm64.md`).

`pthread_create` arm64 reserva a pilha mais uma guarda no começo da faixa. A guarda padrão é uma página guest. `pthread_attr_setguardsize(0)` pede pilha sem guarda; qualquer outro tamanho sobe até 16 KiB. `pthread_get_stacksize_np` não inclui a guarda. A pilha principal do processo fica abaixo de `USER_MMAP_BASE`: o kernel recusa `munmap` ali, então um `MAP_FIXED` sobre ela devolve o endereço e **não** cria uma guarda que falte.

## Carregador

`macho.c` só estende a imagem quando o processo é arm64 (`ls_cur`). O `vmaddr` dos segmentos não muda (fixups e slide continuam iguais). O `vmax` da imagem sobe até o fim da página guest do último byte, e a proteção registrada de cada segmento sobe do mesmo jeito sem entrar no segmento seguinte. `__PAGEZERO` não entra. O `vmsize` gravado no segmento, inclusive o do `__TEXT` usado pelo cache de tradução, não muda.

Os segmentos arm64 da Apple já nascem alinhados a 16 KiB entre si. A base da imagem (`IMAGE_BASE`, hoje `USER_BASE + 64 MiB`) também é. O slide preserva o alinhamento. O espaço até a próxima imagem já anda de 64 KiB, então os bytes a mais da última página cabem nesse intervalo.

## O que este contrato não faz

- Não muda a página do kernel nem a de um processo x86_64.
- Não cria commpage. O endereço do Darwin arm64 (`_COMM_PAGE64_BASE_ADDRESS`, `0xFFFFFC000`) fica no mapa de identidade do kernel, abaixo de `USER_BASE`. Mapear uma página de usuário ali colide com o kernel. O carregador é o `macho.c`, não o dyld da Apple, e nada neste contrato lê a commpage.
- `MAP_FIXED` de arquivo (`SYS_MMAP` b = 8 privado, b = 9 compartilhado) e `mach_vm_map` sem `VM_FLAGS_ANYWHERE` devolvem o endereço pedido (no `mach_vm_map` arm64, só um endereço múltiplo de 16 KiB). O de arquivo traz o conteúdo e o deslocamento; o `mach_vm_map` devolve `KERN_NO_SPACE` se a faixa está ocupada e não veio `VM_FLAGS_OVERWRITE` (`0x4000`). Pelo libSystem o endereço e o comprimento continuam em 16 KiB. Um `svc` direto segue em 4 KiB.
- A pilha principal não ganha guarda que falte. A das threads criadas por `pthread_create`, sim.
- `PROT_NONE` na arena de `mmap` é o que tira o acesso de verdade. RW contra RX, quando o prot pede, vai para a PTE (NX e o bit de escrita). `mach_vm_region` continua lendo a proteção registrada, não o bit da PTE.
- Um `mmap` feito pelo binário com `svc` direto, sem o libSystem, continua em 4 KiB. Os apps passam pelo libSystem.
- `pthread_attr_setstacksize` abaixo de 64 KiB ainda cai na pilha padrão de 512 KiB (regra antiga do libSystem, independente da página).

## Testes

No Linux, sem o kernel, a política de `a64page.h` roda contra um modelo do cursor de `SYS_MMAP` / `SYS_MUNMAP`:

```
gcc -std=c11 -Wall -Wextra -Werror -O2 -o /tmp/a64page_test tools/a64page_test.c
/tmp/a64page_test
```

As contas da memória Mach (`machpage.h`), com 4 KiB contra as fórmulas antigas e com 16 KiB, incluindo o caso da entrada de 0x28 bytes, rodam no `tools/build.sh`:

```
gcc -O2 -Wall -Wextra -Werror -I kernel/include tools/machpage_host.c -o /tmp/machpage_host
/tmp/machpage_host
```

Dentro do mOS (build PowerShell/zig, não roda nesta VM Linux): `userland/tests-a64rt/main.cpp`, argumento `pagina`. Cobre os valores de cada API, `mmap` alinhado, `MAP_FIXED`, `mprotect` parcial, `munmap`, `mach_vm_deallocate` e a guarda da pilha de uma thread. O `build.ps1` + `tools/build-a64rt-teste.ps1` colocam esse binário na imagem.
