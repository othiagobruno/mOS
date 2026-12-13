# O carregador Mach-O (o "dyld" do mOS)

No macOS, quem carrega um executável é o `dyld`, um programa de userland. No mOS esse papel é do kernel: [kernel/compat/macho.c](../../../kernel/compat/macho.c) (3201 linhas em 13/12/2026) lê o Mach-O, mapeia o executável e as dylibs, aplica rebases e binds, resolve cada import e entra no processo. Não existe processo `dyld`, nem cache compartilhado (`dyld_shared_cache`).

O mesmo arquivo compila também no host, com `-DMOS_HOST_TEST`, dentro do [tools/machotest.c](../../../tools/machotest.c). É assim que um app é testado sem QEMU: o `machotest` monta o processo nos mesmos endereços do mOS e trata cada `int 0x80` como syscall. Veja [como-adicionar-um-simbolo.md](como-adicionar-um-simbolo.md).

Arquivos vizinhos:

| Arquivo | Papel |
|---|---|
| [macho.c](../../../kernel/compat/macho.c) | Carregador, resolução, dlopen, relatório de compatibilidade |
| [chained_ptr.h](../../../kernel/compat/chained_ptr.h) | Decodificação dos ponteiros de chained fixups |
| [macho_buildver.h](../../../kernel/include/macho_buildver.h) | Leitura do `LC_BUILD_VERSION` |
| [bundle.c](../../../kernel/compat/bundle.c) | `.app`: Info.plist, executável em `Contents/MacOS`, ícones; `macho_spawn` |
| [plist.c](../../../kernel/compat/plist.c) | Árvore de plist XML e binária (`pl_parse`) |
| [bundlereg.c](../../../kernel/compat/bundlereg.c) | Registro de XPC services e plugins no Launch Services |
| [gatekeeper.c](../../../kernel/compat/gatekeeper.c) | Quarentena e alerta de app baixado (veja [ipc-xpc-launchd.md](ipc-xpc-launchd.md)) |
| [guisys.c](../../../kernel/compat/guisys.c) | Ponte de janelas para os apps (`SYS_GUI`); usada pelos frameworks em [../frameworks/](../frameworks/) |

## Do arquivo ao processo

```mermaid
flowchart TD
    A["arquivo"] --> B{"magic"}
    B -->|"CAFEBABE / CAFEBABF"| C["pick_slice: escolhe a fatia de LS_CPU"]
    B -->|"FEEDFACF"| D["thin 64 bits"]
    B -->|"outro (inclui FEEDFACE, i386)"| X1["recusa: não é Mach-O de 64 bits"]
    C --> E["parse: LC_*, segmentos, seções"]
    D --> E
    E --> F["link_add: o executável e, em recursão, cada LC_LOAD_DYLIB"]
    F --> G["map_libsystem: mapeia o libSystem.mos (COW)"]
    G --> H["rebase, bind, weak bind, lazy bind ou chained fixups"]
    H --> I["área de stubs: ausentes, TLV, inits, seções ObjC"]
    I --> J["pilha: argv, envp, apple, cx_start_t"]
    J --> K["entra em cx_start do libSystem"]
```

### Fat/universal e arquitetura

- `pick_slice` aceita `0xCAFEBABE` e `0xCAFEBABF` (fat de 64 bits) com até 32 arquiteturas, e escolhe a de `LS_CPU` (x86_64, ou arm64 num processo do tradutor). Sem ela, a recusa lista o que há: `sem versão x86_64 (só i386, ppc)`.
- Um thin só é aceito com `0xFEEDFACF`. O resto, inclusive o i386 thin (`0xFEEDFACE`), dá `não é um executável Mach-O de 64 bits`.
- `parse` recusa um CPU diferente do processo: `arquitetura %s não suportada (o processo é %s)`.
- O executável principal tem de ser `MH_EXECUTE`. As dependências, `MH_DYLIB` ou `MH_BUNDLE`.
- `choose_arch` decide a arquitetura do processo novo. x86_64 ganha sempre que existir. arm64 só se for a única, ou se pedirem: `MOS_ARCH=arm64` no ambiente, ou o arquivo `preferir-arm64` em `A64RT_DIR`. O processo arm64 usa o libSystem arm64 (`A64RT_LIBSYSTEM`) e o runtime do tradutor `a64rt.mos` em `A64RT_BASE` = 0x400041000000. O resto está em [../tradutor/](../tradutor/README.md).

### Comandos de carga aceitos (`parse`)

| Comando | O que o carregador faz |
|---|---|
| `LC_SEGMENT_64` | Segmentos e seções. Até 16 segmentos (`MAX_SEGS`); acima: `segmentos demais` |
| `LC_LOAD_DYLIB`, `LC_LOAD_WEAK_DYLIB`, `LC_REEXPORT_DYLIB`, `LC_LAZY_LOAD_DYLIB`, `LC_LOAD_UPWARD_DYLIB` | Viram uma lista só de dependências. Só o `WEAK` marca a dependência como opcional. Até 160 por imagem (`MAX_DYLIBS`); as excedentes são ignoradas sem aviso |
| `LC_DYLD_INFO`, `LC_DYLD_INFO_ONLY` | Rebase, bind, weak bind e lazy bind por opcodes |
| `LC_DYLD_EXPORTS_TRIE` | Trie de exports da imagem |
| `LC_DYLD_CHAINED_FIXUPS` | Chained fixups (abaixo) |
| `LC_RPATH` | Até 8 por imagem (`MAX_RPATHS`) |
| `LC_FUNCTION_STARTS` (0x26) | Usado só pela heurística de executável não-PIE |
| `LC_MAIN` | Ponto de entrada |
| `LC_UNIXTHREAD` | Executáveis anteriores ao macOS 10.8. Aceito só com o flavor certo (4 no x86_64, 6 no arm64), e só se a imagem exportar `_main`: o carregador entra por ele, como o `crt1` faria. Sem `_main`: `sem LC_MAIN (executáveis anteriores ao macOS 10.8 não são suportados)` |
| `LC_VERSION_MIN_MACOSX`, `LC_BUILD_VERSION` | Guardam `minos`, que só aparece no relatório (`macOS mínimo: x.y`). **Não há checagem de versão.** Veja [versoes-e-retrocompatibilidade.md](versoes-e-retrocompatibilidade.md) |

Os outros comandos são ignorados. Dois deles importam:

- `LC_ENCRYPTION_INFO_64` não é lido em lugar nenhum, nem no `machocheck`. Um binário com `cryptid` ≠ 0 é mapeado com o texto cifrado e cai na primeira instrução. O mOS não descriptografa FairPlay, e o Launch Services recusa instalar pacotes com `SC_Info` (veja [versoes-e-retrocompatibilidade.md](versoes-e-retrocompatibilidade.md)).
- `LC_CODE_SIGNATURE` também é ignorado: não há verificação de assinatura.

Uma seção do tipo `S_THREAD_LOCAL_INIT_FUNCTION_POINTERS` (0x15) faz a imagem ser recusada: `usa inicializadores thread-local, ainda não suportados`. As variáveis TLV comuns (`__thread_vars`) funcionam (veja [c-e-cxx.md](c-e-cxx.md)).

## O espaço de endereçamento

Tudo é relativo a `USER_BASE` = 0x400000000000.

| Região | Endereço | Observação |
|---|---|---|
| `libSystem.mos` | `LIBSYSTEM_BASE` = base + 0x100000 | Até 63 MiB (`LIBSYSTEM_MAXSPAN`). Em 13/12/2026 o span é 30,2 MiB (x86_64) |
| Executável e dylibs do link inicial | `IMAGE_BASE` = base + 0x4000000 | Uma após a outra |
| Área de stubs, depois o `brk` | logo após a última imagem | `brk` começa em `stub_base + área + 64 KiB` |
| Pilha | topo em `USER_STACK_TOP` = base + 1 GiB | `USER_STACK_SIZE` 2 MiB |
| Imagens do `dlopen` e `mmap` | `USER_MMAP_BASE` = base + 4 GiB | até `USER_END` = base + 4 TiB |

`IMAGE_LIMIT` é `USER_STACK_TOP − USER_STACK_SIZE − 2 MiB`. Se o fim do link inicial passa de `IMAGE_LIMIT − 1 MiB`, a carga é recusada: `o app não cabe no espaço de um processo do mOS (N MiB)`. Pela conta dos endereços, sobram uns 955 MiB para o executável somado às dylibs do link inicial (cálculo deste manual, não medido). As imagens do `dlopen` vão para a região de mmap e não entram nesse teto.

## O índice do libSystem

`libsystem_index` lê a `.symtab` do ELF `libSystem.mos` e guarda cada símbolo GLOBAL, definido, de tipo NOTYPE, OBJECT ou FUNC. WEAK não entra (o build promove os `unw_*`/`_Unwind_*` a GLOBAL; veja [libsystem.md](libsystem.md)). Uma FUNC é marcada como **vazia** se começa com `C3 CC` (`ret; int3`) ou é `push rbp; mov rbp,rsp; pop rbp; ret`. Isso alimenta o relatório ("só com ret").

`ls_lookup(nome)`:

1. tira o `_` inicial do nome Mach-O (`_open` → `open`);
2. procura o nome exato;
3. se não achou e o nome tem `$` (variantes como `_fopen$DARWIN_EXTSN`, `_close$NOCANCEL`), procura o prefixo antes do `$`.

A busca é linear sobre todos os símbolos (23.345 no x86_64 em 13/12/2026).

`map_elf` aplica as relocações RELATIVE do ELF (tipo 8 no x86_64, 1027 no arm64). O libSystem é montado uma vez em páginas do kernel (`kmalloc_pages`) e entra em cada processo em cópia na escrita.

## Dependências: o que o carregador aceita (`link_add`)

Para cada nome de `LC_LOAD_DYLIB`, nesta ordem:

```mermaid
flowchart TD
    N["nome da dylib"] --> R{"começa com @?"}
    R -->|sim| R1["@rpath (rpaths da imagem e do executável), @executable_path, @loader_path"]
    R1 -->|achou| OK1["carrega do bundle"]
    R1 -->|não achou, não weak| E1["erro: X não está dentro do app"]
    R -->|não| C{"libc++ / libc++abi?"}
    C -->|sim| C1["/usr/lib/libc++.1.dylib do disco; senão o libSystem"]
    C -->|não| I{"libicucore.A?"}
    I -->|sim| I1["do disco"]
    I -->|não| F{"framework_has_libsystem_fallback?"}
    F -->|sim| F1["o framework do disco ganha; senão o libSystem"]
    F -->|não| L{"libsystem_dylib_ok?"}
    L -->|sim| L1["coberto pelo libSystem (sem arquivo)"]
    L -->|não| A["link_abs_dep: Homebrew, usrlib_alias, libswift*"]
    A -->|achou| OK2["carrega do disco"]
    A -->|não| W{"weak? libswift*? libz/libcurl/libcompression/libsqlite3/libxml2?"}
    W -->|sim| OK3["aceita sem arquivo"]
    W -->|não| E2["note_absent → recusa: requer X, que o mOS ainda não tem"]
```

Detalhes:

- **`libsystem_dylib_ok`** cobre uma lista fixa (`libSystem.B`, `libc`, `libm`, `libdl`, `libpthread`, `libinfo`, `libgcc_s`, `libiconv`, `libresolv`, `libicucore`, `libcurl`, `libbz2`, `libxar`, `libc++`, `libc++abi`), mais de 100 prefixos de framework e tudo sob `/usr/lib/system/`. Caminhos sob `/System/iOSSupport` (Mac Catalyst) têm o prefixo tirado. Quando a dependência é a Foundation ou o AppKit, o carregador puxa junto `/usr/lib/swift/libswiftFoundation.dylib` e `libswiftAppKit.dylib`, se existirem.
- **`framework_has_libsystem_fallback`** lista uns 64 frameworks que têm versão Mach-O real em `userland/frameworks` e também uma versão no libSystem. Se o arquivo está no disco, ele ganha.
- **`link_abs_dep`** procura no disco: Homebrew (`@@HOMEBREW_PREFIX@@`, e `Cellar/...` vira `opt/...`), a tabela `usrlib_alias` (ncurses, libz, libffi, libcurl, expat, libcompression) e as `libswift*` de [kernel/include/libswift_image.h](../../../kernel/include/libswift_image.h).
- **`syslib_provided_by_libsystem`**: `libz`, `libcompression` e `libunwind` contam como presentes no relatório mesmo sem arquivo.
- **`locate`** tenta as variantes `X.framework/Versions/A` e `Current`, segue links de framework gravados como texto ([kernel/include/fwlink.h](../../../kernel/include/fwlink.h)) e troca `Versions/<v>` por `Versions/A`.
- O total de imagens no processo, somando o link inicial e os `dlopen`, é 256 (`MAX_IMAGES`): `bibliotecas demais no bundle (máximo 256)`.

Uma biblioteca de sistema fora de todas essas listas entra em `note_absent`, e o processo é recusado com `requer X, que o mOS ainda não tem` (o resumo cita no máximo as quatro primeiras). Exemplo real, medido em 13/12/2026 com o `machocheck` sobre o `/bin/ls` do macOS 27.2: ele importa `/usr/lib/libutil.dylib`, que não está em nenhuma lista. O passo a passo para esse caso está em [como-adicionar-um-simbolo.md](como-adicionar-um-simbolo.md).

### Modos de diagnóstico

| Arquivo na imagem | Efeito |
|---|---|
| `/Sistema/Biblioteca/dyld-experimental` (no host: `MACHOTEST_TOLERANT`) | Biblioteca ausente não recusa o processo. O relatório diz "modo experimental" |
| `/Sistema/Biblioteca/dyld-registrar` | Símbolo ausente não mata o processo: o stub chama `cx_unresolved_log`, que imprime `dyld[mOS]: ausente (seguindo com 0)` e devolve 0 |

## Resolução de um import (`resolve`)

Cada bind tem um ordinal de biblioteca e um nome.

1. `__tlv_bootstrap` vira `cx_tlv_bootstrap` do libSystem.
2. Ordinal −3 (`BIND_SPECIAL_DYLIB_WEAK_LOOKUP`): resolve pela regra de símbolo coalescido (abaixo).
3. Ordinal > 0: procura nos exports da dependência daquele ordinal. Ordinal 0: a própria imagem. −1: o executável.
4. Não achou: procura no libSystem (`ls_lookup`).
5. Não achou: busca plana em todas as imagens carregadas. É isso que cobre os `LC_REEXPORT_DYLIB` e os símbolos que mudaram de dylib.
6. Import weak (`BIND_SYMBOL_FLAGS_WEAK_IMPORT`) que não existe vale 0.
7. O resto vai para `missing_stub`.

`missing_stub` nunca devolve 0 para um import forte:

- `_OBJC_CLASS_$_X` e `_OBJC_METACLASS_$_X` ausentes viram a classe e a metaclasse de `NSObject`. A mensagem para um seletor que NSObject não tem sai depois, no runtime (veja [runtime-objc.md](runtime-objc.md)).
- Nomes com cara de constante (`data_like`: `k` seguido de maiúscula, `OBJC_IVAR_$_`, `OBJC_EHTYPE_$_`, prefixos como `NSAccessibility`, `CGRectZero`, ou maiúscula inicial com sufixo `Key`, `Notification`, `Domain`, `Exception`, `Identifier` etc., desde que não pareçam função como `CFBundleGetValueForInfoDictionaryKey`) apontam para a página zerada: quem lê vê 0/nil.
- O resto vira um stub de código de 32 bytes na área de stubs. No x86_64: `movabs rdi, nome; movabs rax, cx_unresolved; jmp rax`. No arm64: `ldr x0`/`ldr x16`/`br x16`. `cx_unresolved` ([libc.c](../../../userland/libsystem/libc.c)) imprime `dyld[mOS]: símbolo não implementado no libSystem do mOS: NOME` e sai com `_exit(127)`.

Ou seja: um app com símbolos ausentes **carrega** e só morre se chamar um deles. O relatório (`macho_report_image`) avisa isso antes.

### Símbolos weak e coalescidos

`coalesced_export` implementa a regra de definição única do C++ entre imagens que têm `MH_WEAK_DEFINES` ou `MH_BINDS_TO_WEAK`: em ordem de carga, a primeira definição forte ganha; sem nenhuma forte, a primeira weak. `run_weak_bind` usa isso para religar as referências.

### Rebase, bind e lazy bind (opcodes de `LC_DYLD_INFO`)

- `run_rebase` soma o slide. Um valor que cai fora da imagem não recebe slide. Valores com o byte alto marcado também deslizam.
- `run_bind` resolve os binds normais.
- **Lazy binds são resolvidos na carga**, todos, pelo mesmo `run_bind` com `lazy=true`. Não há resolução na primeira chamada. `dyld_stub_binder` existe só por segurança e chama `cx_unresolved`.

### Chained fixups (`run_chained`)

- `imports_format` 1, 2 e 3 (`DYLD_CHAINED_IMPORT`, `_ADDEND`, `_ADDEND64`).
- Formatos de ponteiro em [chained_ptr.h](../../../kernel/compat/chained_ptr.h):

| Formato | Nome | Passo | Estado |
|---|---|---|---|
| 1 | `ARM64E` | 8 | aceito |
| 2 | `64` (endereço virtual) | 4 | aceito |
| 6 | `64_OFFSET` | 4 | aceito |
| 9 | `ARM64E_USERLAND` | 8 | aceito |
| 12 | `ARM64E_USERLAND24` | 8 | aceito |
| 13 | `ARM64E_SHARED_CACHE` | | recusado: `formato de ponteiro encadeado 13 não suportado (só existe no cache compartilhado)` |
| 3, 4, 5, 7, 8, 10, 11 | formatos de kernel/firmware | | recusados |

- Ponteiros autenticados (PAC) viram ponteiros puros: no tradutor o PAC é a identidade.
- Um alvo de rebase fora da imagem não recebe slide (é o que o linker do zig emite para endereços absolutos).
- Há um limite de 100.000 elos por página, contra cadeias em laço.
- Teste: [tools/chained_ptr_test.c](../../../tools/chained_ptr_test.c), `cc tools/chained_ptr_test.c && ./a.out` → `chained-ptr: 41/41 ok` (13/12/2026).

### Executável sem PIE

`nonpie_slide` é uma heurística para executáveis sem `MH_PIE` que ainda têm `dyld_info` (casos de Go e cgo): varre as seções de dados com a ajuda do `LC_FUNCTION_STARTS` para achar ponteiros a deslizar. Sem `dyld_info` e sem PIE: `executável sem informações de relocação (não é PIE)`.

## A área de stubs e a partida

Logo depois da última imagem, o carregador monta uma área própria:

| Deslocamento | Conteúdo |
|---|---|
| `[0, 64)` | zeros (a página "lê 0" dos dados ausentes) |
| `64 + i*32` | registros TLV `{modelo, init, total, índice}` (até 8 descritores) |
| resto da 1ª página | `int3` (0xCC) no x86_64, 0x00 no arm64 |
| depois | stubs de 32 bytes, nomes dos ausentes, lista de inicializadores, lista de seções ObjC `{addr, size, kind}` |

As seções ObjC entram numa tabela de até 128 seções no total (`MAX_OBJC`) e 24 por imagem. O excesso é descartado sem aviso.

Na pilha vão as strings de argv, envp e apple em ordem crescente de endereço, como no XNU (o `setproctitle` da libuv depende disso). `apple[0]` é `executable_path=...`. O ambiente padrão tem `HOME=/Users/Visitante`, `USER=visitante`, `PATH`, `TERM`, `LANG` (pt_BR ou en_US), `PWD` e `SHELL` (o bash do Homebrew se existir, senão `/bin/msh`). A pilha inicial reserva 800 KiB para caber o argv do Electron.

O carregador monta um `cx_start_t` de 12 palavras (`main`, `inits`, `ninits`, `init_offsets`, `n`, `image_base`, `argc`, `argv`, `envp`, `apple`, `objc_sects`, `n`), alinha `rsp` em 16n − 8 e entra em `cx_start` do libSystem. O que acontece dali em diante está em [c-e-cxx.md](c-e-cxx.md).

## Imagens grandes compartilhadas

- **icache**: imagens a partir de 16 MiB (`ICACHE_MIN`), 6 entradas. Dois processos com o mesmo link (chave FNV) compartilham as páginas em cópia na escrita.
- **tcache**: 6 entradas. O `__TEXT` é compartilhado entre links diferentes.
- Imagens grandes são montadas direto nas páginas do processo, com o CR3 dele emprestado.
- `segs_prot` guarda o `initprot` de cada segmento para o `mach_vm_region` responder certo. A proteção da PTE não muda por isso.
- No `fork`, `macho_dyld_clone` copia o grafo de imagens.

## dlopen, dlsym, dlclose

A syscall `SYS_DYLD` (42) tem as operações `MOS_DYLD_OPEN`, `SYM`, `CLOSE`, `COUNT`, `IMAGE`, `FIND` e `ERROR`. O lado de userland é [dlfcn.c](../../../userland/libsystem/dlfcn.c) e [dyldimg.c](../../../userland/libsystem/dyldimg.c).

- `dlopen` decide como o `link_add`. Um nome coberto pelo libSystem devolve o handle especial `DYLD_H_LIBSYSTEM` (0x10000). Uma imagem nova vai para a região de mmap. Depois do kernel, o `dlfcn.c` registra as seções ObjC (`cx_objc_boot`), chama os callbacks de `_dyld_register_func_for_add_image` e roda os inicializadores.
- `RTLD_NOLOAD` (0x10) é respeitado. Handles especiais: `RTLD_NEXT` −1, `RTLD_DEFAULT` −2, `RTLD_SELF` −3, `RTLD_MAIN_ONLY` −5.
- `dlsym` acrescenta o `_`. Com handle, faz busca em largura pelas dependências da imagem; não achando, cai no libSystem.
- `dlclose` **nunca descarrega**: só decrementa `refs`. Na última referência devolve 1, e o `dlfcn.c` remove a imagem da lista de `_dyld_image_count` se ela não tem seção `__objc_` nem `__swift`.
- Mensagens de `dlerror`: `X: biblioteca do sistema que o mOS ainda não tem`, `arquivo não encontrado`.
- `dlopen_preflight` só faz `stat`.
- `_dyld_shared_cache_contains_path` responde verdadeiro para caminhos sob `/usr/lib/` e `/System/Library/` (o app acha que estão no cache e não procura o arquivo).
- `dlfcn.c` tem `_dyld_image_count`, `_dyld_get_image_header`, `_dyld_get_image_vmaddr_slide` e `_dyld_find_unwind_sections`. `dyldimg.c` tem `getsectiondata`, `getsegmentdata`, `getsegbyname` e `_dyld_register_func_for_add_image`/`remove_image`.

## O relatório de compatibilidade

`macho_report_image` roda o link inteiro sem executar e imprime as bibliotecas (`[ok]` ou `[falta]`), os símbolos ausentes e um veredito na última linha:

| Veredito | Quando |
|---|---|
| `compatível — roda no mOS` | nada ausente |
| `roda, mas para se chamar um dos símbolos acima` | há símbolos ausentes |
| `modo experimental — carrega, mas para na primeira chamada...` | há bibliotecas ausentes e o modo tolerante está ligado |
| `formato antigo (sem LC_MAIN)` | `LC_UNIXTHREAD` sem `_main` |
| `precisa de X, que o mOS ainda não tem` | biblioteca de sistema ausente |
| `não carrega (erro)` | qualquer recusa acima |

`macho_spawn` ([bundle.c](../../../kernel/compat/bundle.c)) consulta esse relatório antes do `proc_spawn`. No host, o mesmo relatório sai com `machotest --report <libSystem.mos> <executável>`.

## Testado onde

| O quê | Teste | Resultado |
|---|---|---|
| Decodificação de chained fixups | [tools/chained_ptr_test.c](../../../tools/chained_ptr_test.c) (host) | 41/41 ok, 13/12/2026 |
| Gatekeeper | [tools/gatekeepertest.c](../../../tools/gatekeepertest.c) (host) | 11/11 ok, 13/12/2026 |
| Tabela das `libswift*` | [tools/libswift_image_test.c](../../../tools/libswift_image_test.c) (host) | 141/142: o teste espera 12 entradas, o header tem 26. Teste desatualizado, fora do `build.sh` |
| Carga de apps reais | `machotest` (host) e QEMU | registros em [../../compat-apps.md](../../compat-apps.md) |
| Imports de binários do macOS 27.2 contra o libSystem de 13/12/2026 | `machocheck` (host) | `/bin/cat`: 40 imports, 0 ausentes. `/bin/ls`: 91, 7 ausentes. `/usr/bin/plutil`: 307, 205 ausentes (Swift e Foundation) |

## O que não existe

- Cache compartilhado do dyld, e o formato de chained fixup 13 que só aparece nele.
- Lazy binding de verdade (tudo é resolvido na carga).
- Descarregar imagens no `dlclose`.
- Mach-O de 32 bits (i386, ppc, arm de 32 bits).
- `S_THREAD_LOCAL_INIT_FUNCTION_POINTERS`.
- Verificação de assinatura de código e de `LC_ENCRYPTION_INFO`.
- Checagem de `minos`.
- `DYLD_INSERT_LIBRARIES`, `DYLD_LIBRARY_PATH` e as demais variáveis `DYLD_*`: nenhuma é lida pelo `macho.c`.
