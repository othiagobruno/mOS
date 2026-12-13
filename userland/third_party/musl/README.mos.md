# libm do musl no mOS

Fonte: musl 1.2.5 (`https://musl.libc.org/releases/musl-1.2.5.tar.gz`, sha256
`a9a118bbe84d8764da0ea0d28b3ab3fae8477fc7e4085d90102b8596fc7c75e4`), licença MIT (`COPYRIGHT`).

Copiado sem mudança: `src/math` (genérico, `x86_64/` e `aarch64/`), `src/internal/libm.h`, `arch/generic/fp_arch.h` e
`arch/aarch64/fp_arch.h`. Mudanças marcadas com "mOS:" no fonte: `src/math/tgammal.c`, `src/math/powl.c` e
`src/math/x86_64/exp2l.s` (ver `docs/runtime-c-cxx.md`).

Do mOS (`mos/`): cabeçalhos mínimos (`include/`: `math.h` do musl com os FP_* da Apple, `fenv.h` com as constantes da
Apple, `features.h`, `endian.h`, `bits/alltypes.h`, `atomic.h`), `aliases.c` (os `weak_alias` como funções, porque o
triplo do Darwin não tem alias), `apple.c` (nomes que só a libm da Apple exporta) e `srcs.sh` (lista de fontes por
arquitetura). As funções de `<fenv.h>` estão em `userland/libsystem/fenv.c`.

Tabelas de ctype largo (`src/ctype/alpha.h`, `nonspacing.h`, `wide.h`, `punct.h`, `casemap.h`): só os dados do musl
(MIT). A lógica (`iswalpha`, `towupper`, `wcwidth`, `___runetype`...) está em `userland/libsystem/wctype_wide.c`;
teste `tools/wctype_hosttest.sh`.

Compilação da libm: `tools/build-libm-musl.sh`; teste: `tools/libm_hosttest.sh`.

Conversão de ponto flutuante do libSystem (`docs/runtime-c-cxx.md`), copiada da árvore do musl que vem com o zig
0.17.1 (`lib/libc/musl`):

- `src/internal/floatscan.c`: sem mudança, só os `#include` do começo saíram (marcado "mOS:"). Quem inclui é
  `userland/libsystem/strtod_musl.c`, que define os tipos, as constantes e o leitor de string (strtod, strtof,
  strtold, wcstod, wcstof, wcstold).
- `src/stdio/fmt_fp.c`: `xdigits`, `fmt_u` e `fmt_fp` extraídos de `src/stdio/vfprintf.c`, sem mudança (marcado
  "mOS:"). Quem inclui é `userland/libsystem/stdio.c` (%f, %e, %g e o %a de long double).

Testes: `tools/strtod_hosttest.sh` e `tools/printf_fp_hosttest.sh` (contra a libc do macOS).

