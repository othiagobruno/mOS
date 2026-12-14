# Runtime C/C++ do mOS (frente do Leonardo)

Escopo: libc++ completa, libc++abi, libunwind (`unw_*`, `_Unwind_*`, `-O1`/`-O2`), exceções C++ e ObjC, e o resto de
libc/libm/libSystem C que ainda é stub. Não entram aqui: Swift/Dispatch (Fernanda), Network/`nw_*` (Patricia),
CommonCrypto/Security (Natalia), `CF*`/`NS*` (Eduardo), arquivos e `getfsent` (Vinicius), mach/xpc (Renata).

Este documento separa o que está pronto e testado do que falta. "Teste de host" = roda no host (Linux ou macOS, como
cada script diz), sem o kernel.

## Estado (15 nov. 2026)

| Peça | Como está | Teste |
|---|---|---|
| **libm** (double, float, long double) | **Pronto.** musl 1.2.5 (MIT) em `userland/third_party/musl`, compilado à parte por `tools/build-libm-musl.sh` (Linux) e pelos dois `.ps1`, ligado no `libSystem.mos` e no `libSystem-arm64.mos`. Substitui a libm antiga (fsin sem redução, `log1p = log(1+x)`, `asin` por `atan2`, `round` errado em 0.49999999999999994, todo `*l` reduzido a double, 21 stubs vazios de `acosl`…`tgammal`). Nomes só da Apple em `mos/apple.c`: `__fpclassifyd`, `__isnand`…, `__sinpi/__cospi/__tanpi` (redução exata, < 1 ULP), `__sincos_stret`, `__sincospi_stret`, `__exp10`. FP_* com os valores da Apple. | `tools/libm_hosttest.sh`: **137/137**, 20 mil entradas por função contra a glibc em long double. Também roda dentro do `tools/build.sh`. |
| **fenv** | **Pronto.** `userland/libsystem/fenv.c` com o `fenv_t` da Apple (x86_64: x87 + MXCSR juntos; arm64: FPSR/FPCR), `_FE_DFL_ENV`, `fegetenv/fesetenv/feholdexcept/feupdateenv`, flags e arredondamento. | No mesmo teste (x86_64). arm64: só `-fsyntax-only`. |
| **libc++ / libc++abi** | A do LLVM 22.1.8 (a do zig), `build/libcxx/libc++.1.dylib`, instalada em `/usr/lib` e escolhida pelo carregador (`kernel/compat/macho.c`). Os 163 imports dela resolvem no `libSystem.mos` (machocheck, 15 nov.). | `tools/libcxx-host-test.cpp` no `build-libcxx.sh`. |
| **Unwind x86_64** | Motor próprio em `cxx_unwind.c` (DWARF CFI + compact unwind, `_Unwind_*`, `unw_*`, personality). | `tools/unw_hosttest.c`, `tools/cxx_unwind_host.sh`. |
| **Unwind arm64** | libunwind do LLVM no blob (`build-libsystem-arm64.ps1`). | `tests-a64libsys`. |

## O que falta (ordem de trabalho)

1. **Locale de verdade.** **Parte feita** (14 dez. 2026): `userland/libsystem/libc_locale.c` com `setlocale` por
   categoria, `localeconv`, `nl_langinfo`, `newlocale`/`duplocale`/`freelocale`/`uselocale` (por thread, no slot 10
   do TSD como o `__PTK_LIBC_LOCALE_KEY` do macOS)/`querylocale`, `localeconv_l` e `nl_langinfo_l`. Os dados
   (LC_NUMERIC, LC_MONETARY, LC_TIME, LC_MESSAGES) dos 82 locales UTF-8 do macOS ficam em `libc_locale_tab.inc`,
   gerado por `tools/gen-locale-tab.c` no Mac. O processo começa em "C" (antes começava em "pt_BR.UTF-8", com a vírgula
   decimal no `localeconv` sem ninguém chamar `setlocale`). Segue o macOS em: `setlocale(cat, "")` (LC_ALL, depois
   LC_<cat>, depois LANG), nome composto `a/b/c/d/e/f` de ida e volta, nome desconhecido devolve NULL sem mudar nada,
   nome sem caixa (`pt_br.utf-8`), `CODESET` como foi escrito no nome, base NULL de `newlocale`/`duplocale` = locale da
   thread. `tools/locale_hosttest.sh` (no `build.sh`, só macOS): **149912/149912** no Mac arm64 contra a libc do
   macOS (387 nomes, todos os campos do `localeconv` e `nl_langinfo(0..57)`, compostos, ambiente, xlocale, outra
   thread e 30 mil `setlocale` sorteados). Diferenças assumidas: só UTF-8 (outra codificação, como
   `pt_BR.ISO8859-1`, é recusada; `pt_BR` sem sufixo decodifica UTF-8 e dá CODESET "UTF-8", no macOS é ISO8859-1).
   **LC_NUMERIC e LC_TIME ligados** (14 dez. 2026, `8d84f496`):
   - `stdio.c`: `%f/%e/%g/%a` com o `decimal_point` do locale da thread (de vários bytes também, como o U+066B do
     `fa_IR`); a flag `'` agrupa `%d/%i/%u` e, como no macOS, `%o` (o `0` do `%#o` entra no agrupamento:
     `0.361.100`), mais a parte inteira de `%f/%F/%g/%G`, com `thousands_sep`/`grouping` (último grupo repete,
     CHAR_MAX encerra) e largura e precisão contadas em bytes com os separadores. De quebra, a precisão de inteiro
     (`%.100d`) não estoura mais o buffer de 24 bytes. O `%f/%e/%g/%a/%F/%A` do `scanf` passou ao `parsefloat` da
     BSD (inf, infinity, nan(...), hexadecimal, radix do locale, devolve o que passou do último número completo);
     como o macOS, só o primeiro byte de um radix de vários bytes conta no `scanf`.
   - `strtod_musl.c`: `strtod`/`strtof`/`strtold`/`atof`/`wcstod*` leem o radix do locale (em `pt_BR`, "1,5" dá
     1,5 e "1.5" para no ponto).
   - `libc_strftime.c` (novo; sai o strftime de uma dúzia de conversões em inglês do `libc.c`): o strftime da BSD
     que o macOS usa, com todas as conversões, `%E`/`%O` (`%OB` = mês no nominativo), `-`/`_`/`0`, `?` fora da faixa,
     retorno 0 quando não cabe, `strftime_l`, `wcsftime`/`wcsftime_l`. Nomes, `%c/%x/%X/%r/%p` e `%+` vêm do locale;
     a tabela ganhou `date_fmt`, `alt_month` e o am/pm/ampm_fmt crus do arquivo `LC_TIME` (o `nl_langinfo` troca os
     vazios pelos do "C", o strftime não). `asctime`/`asctime_r` continuam em inglês em qualquer locale.
   - `libc_locale_l.c`: todas as `_l` que dependem do LC_NUMERIC (`printf_l`, `snprintf_l`, `asprintf_l`,
     `dprintf_l`, `sscanf_l`, `fscanf_l`, `strtod_l`, `strtof_l`, `strtold_l`, `atof_l`, `wcstod_l`, `swprintf_l`,
     `wprintf_l`, `swscanf_l`…) num lugar só (saíram de `darwin.c`, `openbot_libc.c`, `libc_bsd.c`,
     `foundationsys.c`, `swiftsupport.c`, `libc_corpus4.c`, `vscode_libc.c`): trocam o locale da thread pelo do
     argumento (`cx_locale_push`/`pop`, NULL = "C", `LC_GLOBAL_LOCALE` = global) durante a chamada.
   - Testes de host contra a libc do macOS, nos 83 locales: `tools/numlocale_hosttest.sh` **937155/937155** (Mac
     arm64 nativo e x86_64 pelo Rosetta) e `tools/strftime_hosttest.sh` **1812969/1812969** (arm64, TZ=UTC). Os
     antigos continuam passando: `printf_fp` 906587 e `strtod` 799460 (arm64 e x86_64), `locale` 149912, `wprintf`
     200078, `wstdio` 400047. Diferenças assumidas: o `%z` é sempre `+0000` (o mOS só tem UTC; o macOS também ignora o
     `tm_gmtoff` e usa o fuso do processo); com radix ou separador de vários bytes o `swprintf` do macOS escreve só o
     primeiro byte como caractere largo (U+00C2 no lugar do U+00A0), o do mOS escreve o caractere inteiro (o teste
     compara com o `snprintf_l` do macOS passado a largo).
   **Falta**: `strptime` localizado (`%a/%b/%p` do locale), LC_COLLATE (`strcoll`/`strxfrm`/`wcscoll` continuam por
   código; no macOS eles seguem a tabela de colação do locale, `strcoll("a","B") < 0` em `pt_BR`), o resto do
   `scanf` (só o `%f` foi refeito; `%d`/`%x`/`%[` seguem o subconjunto antigo, sem `%n` nem posicionais), e as `_l`
   de caractere (`__maskrune_l`, `toupper_l`, `isw*_l`), que ignoram o locale porque o mOS só tem um LC_CTYPE.
   A libc++ do disco usa as `_l` do LC_NUMERIC/LC_TIME para `num_put`/`num_get`/`time_put`: agora elas recebem o
   locale, mas não rodou um `std::locale("pt_BR.UTF-8")` de ponta a ponta. Não rodou: link do `libSystem.mos`
   completo (só cada arquivo compilado para x86_64 e arm64 com o zig do build), QEMU.
2. **Caracteres largos e multibyte.** Núcleo UTF-8 **feito** (`userland/libsystem/multibyte.c`,
   `tools/multibyte_hosttest.sh` 2074/2074): `mbrtowc`/`mbtowc`/`mblen`/`mbrlen`/`wctomb`/`wcrtomb`/`mbsinit`
   restartáveis e estritos (rejeitam codificação longa demais, substitutos e > U+10FFFF; guardam a sequência pela
   metade no `mbstate_t`). Classes/caixa de caractere largo **feitas** (`userland/libsystem/wctype_wide.c` com as
   tabelas Unicode do musl, `tools/wctype_hosttest.sh` 35/35): `iswalpha`/…/`towupper`/`towlower`/`wcwidth`/`wctype`/
   `iswctype` e os nomes extendidos da Apple `___runetype`/`___tolower`/`___toupper` (e `_l`), antes só ASCII.
   `wcstod`/`wcstof`/`wcstold` **feitos** (item 3). Printf largo **feito** (14 dez. 2026): `userland/libsystem/libc_wprintf.c`
   (`swprintf`/`vswprintf`/`fwprintf`/`vfwprintf`/`wprintf`/`vwprintf`) lê o formato em largo, com argumentos
   posicionais, `%s`/`%ls`/`%c`/`%lc` contados em caracteres, e as regras do macOS (estouro do `swprintf` copia n-1 +
   NUL e dá -1/EOVERFLOW; sequência inválida EILSEQ, incompleta -1 sem mexer no errno; o `vfwprintf` não escreve nada
   quando um argumento falha). `getwc`/`fgetwc`/`ungetwc`/`fputwc`/`fputws` acima de ASCII em
   `userland/libsystem/libc_wstdio.c` (EILSEQ com `ferror` e sem consumir os bytes, como o macOS); o `FILE` de
   `stdio.c` ganhou uma pilha de devolução de 32 bytes, então `ungetwc` de caractere de vários bytes e vários
   `ungetwc` seguidos funcionam. O `mbrtowc` do `multibyte.c` passou a recusar cedo como o macOS (byte inicial C0, C1,
   F5..FF e segundo byte fora da faixa de E0/ED/F0/F4). Testes de host contra o macOS (no `build.sh`):
   `tools/wprintf_hosttest.sh` **200078/200078** e `tools/wstdio_hosttest.sh` **400047/400047**, os dois só no Mac
   arm64 (x86_64/Rosetta não rodou). Falta: `swscanf`/`fwscanf` em largo (hoje convertem para estreito,
   `libc_corpus4.c`), `fgetws`/`getwchar`/`putwchar` revisados contra o macOS.
3. **Conversão de ponto flutuante.** **Feito** (13 dez. 2026). `strtod`/`strtof`/`strtold`/`atof`/`wcstod`/`wcstof`/
   `wcstold` em `userland/libsystem/strtod_musl.c`, com o `__floatscan` do musl
   (`userland/third_party/musl/src/internal/floatscan.c`, MIT): arredondamento correto, hexadecimal, `nan(...)`,
   `strtold` com o long double inteiro (80 bits no x86_64), `wcstod` sem o buffer estreito de 128 bytes (antes em
   `swiftsupport.c`), `strtof_l` sem passar por double. O errno segue a libc do macOS, não o musl: ERANGE no estouro,
   no subnormal inexato e no zero por subfluxo, e nada (o musl põe EINVAL) quando não há conversão. O `%f`/`%e`/`%g`/
   `%a` de `stdio.c` usa o `fmt_fp` do musl (`userland/third_party/musl/src/stdio/fmt_fp.c`): dígitos exatos em
   qualquer precisão (o teto de 40 saiu) e `%Lf` sem converter para double. Dois ajustes para igualar o macOS: NaN sai
   sem sinal (nem com `+`/espaço) e o `%.Na` de double segue a regra de corte do `__hdtoa` de lá (arredonda para cima
   só se o primeiro dígito cortado passa de 8, ou é 8 e o seguinte é ímpar; o vai-um não renormaliza, `0x2.000p+1023`).
   Teste: `tools/strtod_hosttest.sh` **799460/799460** e `tools/printf_fp_hosttest.sh` **906587/906587**, os dois contra
   a libc do macOS, rodados **só em arm64 nativo** (Mac arm64, 13 dez.). O caminho x86_64 e o long double de 80 bits
   (`%Lf`, `%La`, `strtold`) só foram compilados com o `zig cc` do build: o Rosetta travou na máquina antes desses
   testes rodarem. Os scripts tentam x86_64 pelo Rosetta sozinhos (ou `MOS_HT_ARCHS="x86_64 arm64"`). Falta conferir
   o `%La` de 80 bits, que no macOS pode sair com o primeiro dígito de 4 bits (`0x8p-3`) e não `0x1p+0` como no musl.
   O `fmt_fp` usa ~7 KiB de pilha no x86_64 (o vetor de dígitos do long double), como no musl.
4. **Stubs C de `sys_zerados.c` desta frente.** **Feito** (`userland/libsystem/libc_bsd.c` + `swiftsupport.c`,
   teste `tools/libc_bsd_hosttest.sh` 37/37): o gerador `random`/`srandom`/`initstate`/`setstate` da BSD (porte do
   musl, substitui o atalho para `rand()`), `ffs`/`ffsl`/`ffsll`/`fls`/`flsl`/`flsll`, `lldiv`, `timingsafe_bcmp`,
   `NXGetArchInfoFromCpuType`/`NXGetLocalArchInfo`, `backtrace_from_fp`/`backtrace_async` (e o `backtrace` de
   `commoncrypto.c`, que devolvia 0, agora anda pelos ponteiros de frame), `syscall`, `sys_nerr`, `vasprintf_l`,
   `strtoll_l`/`strtoull_l`, `open_dprotected_np`, `xattr_name_with_flags`, os `*_np` de pthread/posix_spawn, os
   ganchos `malloc_logger`/`__syscall_logger`, e `__ashlti3`/`__lshrti3`/`__ashrti3`. Falta ainda: `matrix_identity_*`
   e `__invert_f*` (SIMD; mais perto da Accelerate). Os de `getfsent`/`vm_read`/`mach_*` vão aos donos.
5. **libc++ fallback.** `libcxx.c`/`cxxabi.c` só valem sem a dylib no disco; o `__cxa_throw` de lá ainda aborta.
   Plano: com a dylib sempre na imagem, tirar o caminho de reserva ou fazê-lo chamar o motor de exceção real.
6. **Unwind `-O1`/`-O2`.** Núcleo **provado** no host x86_64 (`tools/cxx_unwind_host.sh`, passa em `-O0`/`-O1`/`-O2`
   com `-fomit-frame-pointer`): throw através de frames, destrutores, `catch(...)`, callee-saved (rbx/r12-r15) e XMM
   vivos no catch, `current_exception`/`rethrow_exception`, rethrow aninhado e `throw;`; mais o compact unwind
   (immediate/indirect/rbp/DWARF) e `backtrace`. Falta cobrir, com teste: catch através de um frame C, `alloca`,
   tail call, `std::nested_exception`/`throw_with_nested`, catch por classe base (RTTI), e a bateria no **arm64** e em
   **Mach-O real** (hoje só host x86_64). ObjC↔C++ tem `tools/objc_eh_hosttest.c` à parte.
7. ~~`qsort_r` O(n²)~~ — já resolvido: `qsort`/`qsort_r`/`heapsort`/`mergesort`/`psort` são O(n log n) (`libc.c`,
   `sortb.c`). A nota de `docs/libsys-pendencias.md` §3 está desatualizada.
8. **libc++ de ponta a ponta**: `iostream`, `filesystem`, `regex`, `thread`, `atomic` (`__ulock_wait/wake`), `locale`
   rodando num Mach-O de teste pelo `machotest`, além do teste de host.

## Lacunas de símbolo fechadas (13 dez. 2026)

Conferidas uma a uma contra o código antes (a lista de `docs/lacunas/leonardo.md` é de 17 nov. e muita coisa já tinha
entrado). Todas compilam com o `zig cc` do build para x86_64 e arm64; o link completo do `libSystem.mos` e o QEMU não
rodaram nesta rodada.

| O quê | Onde | Como está | Teste |
|---|---|---|---|
| libmacho: os `swap_*` do `<mach-o/swap.h>` que faltavam (com os campos de bits de `relocation_info`, `dylib_reference`, `twolevel_hint`), `get_etext`/`get_edata`/`get_end`, `NSVersionOfLinkTimeLibrary`/`NSVersionOfRunTimeLibrary` | `macho_swap.c` | Real. O `swap_encryption_command_64` e o `swap_version_min_command` copiam o que o libmacho do macOS faz de fato (o primeiro grava em `cryptid` o `pad` trocado; o segundo não troca o `sdk`). `NSVersionOfRunTimeLibrary` cai na versão de link para as bibliotecas que o libSystem atende. | `tools/macho_swap_hosttest.sh` **19209/19209** contra o libmacho (arm64) |
| SPI de blocos: `_Block_signature`, `_Block_has_signature`, `Block_size` (sem `_`, como o libsystem_blocks exporta), `_Block_layout`, `_Block_extended_layout`, `_Block_use_stret`, `_Block_isDeallocating`, `_Block_tryRetain`, `_Block_use_RR2`, `_NSConcreteAutoBlock`/`FinalizingBlock`/`WeakBlockVariable` | `blocks_spi.c` | Real; `_Block_use_RR2` só guarda os callbacks (o `objc.c` já trata blocos). | `tools/blocks_spi_hosttest.sh` **75/75** contra o libclosure (arm64) |
| libkeymgr: `_keymgr_get_and_lock_processwide_ptr(_2)`, `_set_and_unlock_`, `_unlock_`, `_set_lockmode`/`_get_lockmode`/`_get_lock_count_`, `_init_keymgr` | `keymgr.c` | Real (lista por chave, dono e recursão, EDEADLK/EPERM como o original). | só compilação |
| compiler-rt `__int128` ↔ ponto flutuante: `__fixdfti`, `__fixsfti`, `__fixunsdfti`, `__fixunssfti`, `__floattisf`, `__floatuntisf`; no x86_64 também `__fixxfti`, `__fixunsxfti`, `__floattixf` | `int128_fp.c` | Real, satura como o compiler-rt. | `tools/int128_fp_hosttest.sh` **15025710/15025710** (x86_64 pelo Rosetta, antes de ele travar) |
| `_Unwind_Find_FDE` | `cxx_unwind.c` | Real (x86_64; no arm64 é o libunwind do LLVM). | `tools/cxx_unwind_host.sh` no macOS: só o caso de backtrace/Find_FDE, `-O0`/`-O1`/`-O2` |
| `lstatx_np`, `chmodx_np`/`fchmodx_np` (modo e dono; a ACL não é aplicada), `filesec_query_property`, `dirstat_np`/`dirstatat_np` (`DIRSTAT_FAST_ONLY` dá ENOTSUP), `__opendir2`, `arc4random_stir` (nada a fazer) | `libc_x_np.c` | Real, menos a ACL. | só compilação |
| `ftw` (e `FTW_DEPTH` com o valor do macOS, 4; link quebrado como `FTW_SLN` no `nftw`) | `openbot_libc.c` | Real. | só compilação |
| `getopt`, `getopt_long`, `getopt_long_only`, `optreset` | `getopt_bsd.c` (sai do `chrome.c` e do `posixmore.c`) | Real: permutação, `+`/`-`/`:` no optstring, `POSIXLY_CORRECT`, abreviação de nome longo, ambiguidade, `-W nome`, `optind = 0`, mensagens com os textos do macOS. | `tools/getopt_hosttest.sh` **924/924** contra a libc do macOS (arm64) |
| `_qtn_proc_*` (os nomes com `_` do libquarantine) | `quarantine.c` | Real (envolve os `qtn_proc_*` que já existiam). | só compilação |
| `os_state_add_handler`/`remove_handler`, `_os_feature_enabled_impl`/`_simple_impl`, `cache_simulate_memory_warning_event`, `si_module_*`/`si_item_*`/`si_async_*` do Libinfo | `darwin_spi_misc.c` | **Stub honesto**: o handler de estado nunca roda (ninguém pede o estado), toda feature flag vale o padrão desligado, não há cache para esvaziar, e o `si_async_call` devolve `MACH_PORT_NULL` (o chamador usa a chamada síncrona). | só compilação |

Fica de fora desta frente (outras dylibs do sistema, não o libSystem): o ABI antigo de `std::string` COW do
libstdc++.6 (`_ZNSs*`, `_Rb_tree_*`, `ios_base::Init`), libzstd, libpcap, libsasl2, libxslt/libexslt, libxar,
libsandbox, libpam, `BZ2_bzerror`, `cupsRaster*`, `libiconv_set_relocation_prefix`, `es_*` e `IOReportCopyAllChannels`.

## Limites conhecidos da libm

- `powl` (long double) é o algoritmo do Cephes: até 5 ULPs na faixa comum e ~20 perto do overflow. Em double e float o
  `pow` fica abaixo de 1 ULP.
- `tgamma` até 9 ULPs (o mesmo limite que a glibc documenta), `sinh`/`tanh`/`asinh`/`atanh`/`atan2` até 2, `erfc` até 3.
- Três correções no musl 1.2.5, marcadas com "mOS:" no fonte: sinal de `tgammal` para x < -13 com fração > 1/2,
  sinal de `powl` no overflow/underflow com base negativa e expoente ímpar, e precisão do `expm1l` (e por ele
  `sinhl`, `coshl`, `tanhl`) para |x| > ln 2.

## Como testar

```bash
tools/libm_hosttest.sh                 # libm + fenv x86_64 contra a glibc
tools/build-libm-musl.sh "$(command -v zig)" aarch64 /tmp/libm-a64 2   # confere que a libm arm64 compila
# só no macOS (comparam com a libc/libmacho/libclosure do sistema; em outro host avisam e saem com 0):
tools/strtod_hosttest.sh; tools/printf_fp_hosttest.sh   # x86_64 pelo Rosetta e arm64 (MOS_HT_ARCHS escolhe)
tools/getopt_hosttest.sh; tools/macho_swap_hosttest.sh; tools/blocks_spi_hosttest.sh
tools/int128_fp_hosttest.sh   # Linux (cc) ou macOS (clang -arch x86_64 pelo Rosetta)
tools/wprintf_hosttest.sh; tools/wstdio_hosttest.sh; tools/locale_hosttest.sh   # só macOS (Mac arm64 nativo)
tools/numlocale_hosttest.sh; tools/strftime_hosttest.sh   # só macOS (MOS_HT_ARCHS=x86_64 usa o Rosetta)
```

Todos entram no `tools/build.sh` (helper `ht`).
