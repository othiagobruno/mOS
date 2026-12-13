# O libSystem.mos

No macOS, `libSystem.B.dylib` é um guarda-chuva que reexporta umas 40 bibliotecas de `/usr/lib/system`. No mOS, `libSystem.mos` é **um único binário ELF** que faz esse papel e mais: além da libc, tem os runtimes de C++, Objective-C, Swift e dispatch, e versões em C de boa parte dos frameworks (Foundation, CoreFoundation, AppKit, CoreGraphics, Security...). Todo processo Mach-O recebe uma cópia mapeada em `0x400000100000`, e os imports do app são ligados aos exports dele (veja [carregador-mach-o.md](carregador-mach-o.md)).

Os frameworks que existem como dylib Mach-O real (em `userland/frameworks`) ficam fora deste binário e são documentados em [../frameworks/](../frameworks/).

## Números (medidos em 13/12/2026)

Sobre o `build/libSystem.mos` de 13/12/2026 17:33, contando como o carregador conta (GLOBAL, definido, tipo NOTYPE/OBJECT/FUNC):

| | x86_64 | arm64 |
|---|---:|---:|
| Tamanho do arquivo | 17,2 MiB | 17,1 MiB |
| Span mapeado (limite 63 MiB) | 30,2 MiB | 29,1 MiB |
| Exports | **23.345** | **23.506** |
| Classes ObjC (`OBJC_CLASS_$_`) | 1562 | 1562 |
| Metaclasses (`OBJC_METACLASS_$_`) | 1484 | 1484 |
| Nomes internos `cx_` | 969 | 968 |
| Swift (`$s...`) | 785 | 687 |
| C++ (`_Z...`) | 445 | 446 |
| Resto (C, CF, constantes) | 18.100 | 18.359 |

O `tools/machocheck` dá o mesmo total x86_64 (`libSystem.mos: 23345 simbolos exportados`). Os docs de 10/11/2026 falam em 6975; a contagem mais que triplicou desde então.

Exportado quer dizer que o nome existe, não que funciona. Para a cobertura contra a API real do macOS, use [tools/sdk-cobertura.py](../../../tools/sdk-cobertura.py): ele compara os exports com os `.tbd` do SDK e grava [../../compat-cobertura.md](../../compat-cobertura.md). Na medição de 13/12/2026 o libSystem cobria 2,9% de toda a API x86_64 do SDK (7,9% de C e ObjC, 0,1% de Swift) e 65,2% do que os 94 binários do corpus importam.

## O código

`userland/libsystem` tem 670 arquivos, 471 deles `.c` (13/12/2026). Não há subpastas por biblioteca: o nome do arquivo diz a área. Os prefixos mais comuns:

| Prefixo | Arquivos `.c` | Área |
|---|---:|---|
| `appkit` | 79 | AppKit em C |
| `fdn` | 42 | Foundation (NSString, NSData, coleções...) |
| `gl` | 18 | OpenGL |
| `mnet` | 17 | rede |
| `pdf` | 12 | PDFKit/CGPDF |
| `iio` | 12 | ImageIO |
| `libc` | 10 | libc |
| `wa` | 9 | WebAssembly / JavaScriptCore |
| `objc` | 9 | runtime ObjC |
| `cg` | 9 | CoreGraphics |

Arquivos centrais: [libc.c](../../../userland/libsystem/libc.c) (partida, `cx_unresolved`, sinais), [sys.h](../../../userland/libsystem/sys.h) (ABI de syscalls), [objc.c](../../../userland/libsystem/objc.c), [dispatch.c](../../../userland/libsystem/dispatch.c), [cxx_unwind.c](../../../userland/libsystem/cxx_unwind.c), [dlfcn.c](../../../userland/libsystem/dlfcn.c), [mach.c](../../../userland/libsystem/mach.c), [xpc.c](../../../userland/libsystem/xpc.c).

Há arquivos antigos com nome de app (`vscode_*.c`, `openbot_vt.c`, `postico_cf.c`, `compat_agentes.c`...). Eles são anteriores à regra de 13/12/2026 ("compatibilidade é geral, nunca por app"). Não crie arquivos novos assim; veja [como-adicionar-um-simbolo.md](como-adicionar-um-simbolo.md).

### `kshim/`: os headers

O libSystem é compilado sem a libc de ninguém (`-ffreestanding -nostdlib`). Os headers que o código inclui estão em [userland/libsystem/kshim](../../../userland/libsystem/kshim): `assert.h`, `ctype.h`, `errno.h`, `inttypes.h`, `limits.h`, `math.h`, `memory.h`, `signal.h`, `stddef.h`, `stdint.h`, `stdio.h`, `stdlib.h`, `string.h`, `time.h`, mais `crypto.h`, `gfx.h`, `web.h`, `x509.h`, `tls_shim.h` e `xz-config`. São declarações mínimas; as funções que eles declaram são as do próprio libSystem. `fsinc/` tem os headers de sistema de arquivos, e `kernel/include` entra para a ABI com o kernel.

### A ABI com o kernel (`sys.h`)

- x86_64: `cx_syscall(n, a, b, c, d, e)` faz `int $0x80`.
- arm64: `svc #0x4d4f`, número em `x8`, argumentos em `x0`..`x4`, resultado em `x0` (o runtime do tradutor atende).
- Os números de syscall e as flags `O_*` são os do mOS, que usa os valores do Linux. O libSystem traduz os `O_*` do macOS na entrada (`open`, `fcntl`...). O mesmo vale para os números de sinal (veja [interface-xnu-mach-bsd.md](interface-xnu-mach-bsd.md)).

## Como é compilado (`tools/build.sh`, seção `==> libSystem.mos`)

```mermaid
flowchart LR
    A["userland/libsystem/*.c e *.S<br/>(menos sqlite3_mos.c)"] --> L["zig cc ... -static -no-pie -fpie<br/>--image-base=0x400000100000<br/>-e cx_start --no-gc-sections"]
    B["sqlite3_mos.c, audiodec.c<br/>(compilados à parte)"] --> L
    C["mídia: opus, fdk-aac"] --> L
    D["compressão: lz4, lzfse, liblzma, brotli"] --> L
    E["libm do musl<br/>(tools/build-libm-musl.sh, 234 fontes)"] --> L
    L --> P["tools/patch-ehframe.py"]
    P --> H["sha256 → 1ª linha de<br/>kernel/compat/libsystem_blob.S"]
    H --> K["kernel: .incbin build/libSystem.mos"]
```

1. Todo `.c` e `.S` de `userland/libsystem` entra, menos `sqlite3_mos.c`, que é compilado com outro `-I` (o SQLite inclui `assert.h`/`stdio.h` do shim de áudio). `audiodec.c`, os objetos de mídia ([tools/build-midia.sh](../../../tools/build-midia.sh)), os de compressão e a libm do musl 1.2.5 ([tools/build-libm-musl.sh](../../../tools/build-libm-musl.sh)) entram como objetos.
2. O link é um só:
   ```
   zig cc -target x86_64-freestanding-none -O2 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib \
       -static -no-pie -fpie -mno-red-zone -I kshim -I fsinc -I kernel/include \
       -Wl,--image-base=0x400000100000 -Wl,-e,cx_start -Wl,--no-gc-sections  ...  -o libSystem.mos
   ```
   O resultado é um ELF static-pie (`e_type` 3) com as relocações RELATIVE que o carregador aplica. `--no-gc-sections` garante que nada exportado some só porque ninguém dentro do libSystem chama.
3. [tools/patch-ehframe.py](../../../tools/patch-ehframe.py) grava o endereço e o tamanho do `.eh_frame` em `cx_ls_ehframe` (para o desenrolador de exceções achar os quadros do próprio libSystem) e promove a GLOBAL os aliases `unw_*`/`_Unwind_*`, que saem WEAK. O carregador só indexa GLOBAL.
4. Os primeiros 16 dígitos hex do sha256 vão para a 1ª linha de [kernel/compat/libsystem_blob.S](../../../kernel/compat/libsystem_blob.S) (`/* libSystem.mos sha256: ... */`). Esse arquivo faz `.incbin "build/libSystem.mos"` em `.rdata`, entre os símbolos `libsystem_mos` e `libsystem_mos_end`. A linha do hash existe para forçar a recompilação do kernel quando o blob muda ([CLAUDE.md](../../../CLAUDE.md)); por isso todo PR que muda o libSystem traz o bump desse arquivo.

O libunwind do LLVM (o que vem com o zig) é compilado em `build/libunwind-x86` para o teste `unw_hosttest`, mas **não entra no link x86_64**: `cxx_unwind.c` tem o próprio desenrolador e as funções `_Unwind_*`. Veja [c-e-cxx.md](c-e-cxx.md).

### Como o kernel usa o blob

`map_libsystem` ([macho.c](../../../kernel/compat/macho.c)) usa `libsystem_mos`..`libsystem_mos_end` para processos x86_64. Para arm64 lê o arquivo do disco em `A64RT_LIBSYSTEM`; sem ele, recusa com `app só para Apple Silicon (arm64) e o libSystem arm64 do tradutor (...) não está instalado`. A imagem é montada uma vez e entra em cada processo em cópia na escrita.

### arm64

[tools/build-libsystem-arm64.sh](../../../tools/build-libsystem-arm64.sh) compila os mesmos fontes com o triplo `arm64-apple-macos11-elf`, liga o compiler-rt e o libunwind do zig com `ld.lld` e grava `build/libSystem-arm64.mos`. O `build.sh` copia para `ESP/mOS/Sistema/Biblioteca/a64/libSystem.mos`. Aqui o libunwind do LLVM **é** ligado. O libSystem arm64 não é embutido no kernel.

### Checagem antes do PR

[tools/libsystem-symcheck.sh](../../../tools/libsystem-symcheck.sh) compila cada `.c` em objeto (com cache) sem montar o libSystem e sai com 1 se houver símbolo forte duplicado entre dois `.c` (quebra o link) ou indefinido nos arquivos passados. Já houve PRs que quebraram o link por duplicata (2114807c, b30c050a).

```
flock /tmp/mos-pesado.lock nice -n 10 tools/libsystem-symcheck.sh userland/libsystem/meu_arquivo.c
```

## Como um símbolo vira export

Qualquer função ou variável global **não `static`** de `userland/libsystem` vira export. O nome Mach-O tem um `_` na frente (`_open`); o carregador tira o `_` antes de procurar, então no C o nome é o mesmo da API (`open`).

Nomes que o C não aceita vão por `__asm__`:

```c
/* classe ObjC: a classe e a metaclasse, NUNCA static */
cx_class_t NSFoo_c __asm__("OBJC_CLASS_$_NSFoo");
cx_class_t NSFoo_m __asm__("OBJC_METACLASS_$_NSFoo");

/* nome Swift mangled */
ck_resp ck_acc_p256(size_t req) __asm__("$s9CryptoKit4P256OMa");
```

As classes são preenchidas em tempo de execução por `cx_define_class` ([objc.c](../../../userland/libsystem/objc.c)), chamado 379 vezes em 13/12/2026. Uma classe declarada `static` compila, mas não é exportada, e o app que a importa recebe NSObject no lugar. O commit 5b286fd2 corrigiu oito classes nessa situação.

Variantes com `$` (`_fopen$DARWIN_EXTSN`, `_close$NOCANCEL`, `_open$NOCANCEL`) não precisam de export próprio: o carregador tenta o nome antes do `$`.

Uma função cujo corpo é só `ret` (ou `push rbp; mov rbp,rsp; pop rbp; ret`) é marcada como vazia pelo carregador e aparece no relatório. [userland/libsystem/sys_zerados.c](../../../userland/libsystem/sys_zerados.c) reúne esses corpos vazios, e o `sdk-cobertura.py` os conta como **ausentes**.

## Testado onde

- Cada área tem testes de host em `tools/*_hosttest.sh` que compilam o `.c` do libSystem para o host e o comparam com a libc do host (padrão descrito em [como-adicionar-um-simbolo.md](como-adicionar-um-simbolo.md)). Os placares estão nos docs de cada área, por exemplo [../../darwin-bsd-mach.md](../../darwin-bsd-mach.md).
- A carga de apps inteiros contra o libSystem roda no `machotest` (host) e no QEMU; registros em [../../compat-apps.md](../../compat-apps.md).
