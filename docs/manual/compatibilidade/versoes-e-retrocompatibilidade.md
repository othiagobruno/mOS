# Versões de macOS e retrocompatibilidade

Esta página responde duas perguntas: que versão de macOS o mOS diz ser, e que binários ele aceita (antigos, novos, de 32 bits, criptografados).

## A versão que o mOS informa

Quase todos os caminhos dizem **macOS 14.0 (Sonoma)**, mas não todos:

| Caminho | Valor | Onde |
|---|---|---|
| `sysctl kern.osproductversion` (e `...compat`) | `14.0` | [sysctl.c](../../../userland/libsystem/sysctl.c) |
| `sysctl kern.osrelease` | `23.0.0` (Darwin 23 = macOS 14) | `sysctl.c` |
| `sysctl kern.osversion` | `23A344` | `sysctl.c` |
| `sysctl kern.iossupportversion` | `17.0` (Mac Catalyst do macOS 14) | `sysctl.c` |
| `uname().release` | **`24.0.0`** (Darwin 24 = macOS 15) | [extra.c](../../../userland/libsystem/extra.c), função `uname` |
| `uname().sysname` / `version` | `Darwin` / `mOS Nucleo (compatibilidade Darwin)` | `extra.c` |
| `NSProcessInfo.operatingSystemVersion` | `{14, 0, 0}` | [nsurl.c](../../../userland/libsystem/nsurl.c) |
| `NSProcessInfo.operatingSystemVersionString` | `Versão 14.0 (mOS)` | `nsurl.c` |
| `os_system_version_get_current_version` | 14.0.0 | [objc.c](../../../userland/libsystem/objc.c) |
| `__isPlatformVersionAtLeast`, `__isOSVersionAtLeast`, `_availability_version_check` (o que `@available` e `#available` chamam) | compara com 14.0.0 | `objc.c` |
| `_swift_stdlib_operatingSystemVersion` | 14.0.0 | [swift_rt_grok.c](../../../userland/libsystem/swift_rt_grok.c) |
| `_CFCopySystemVersionDictionary` | os valores do sysctl | [cf_sysversion.c](../../../userland/libsystem/cf_sysversion.c) |
| `sw_vers` dos shims do Homebrew | `14.7.6` / `23H626` | [tools/brew-shims/sw_vers](../../../tools/brew-shims/sw_vers), instalado só pelo `tools/stage-brew.ps1` |

O `uname` com 24.0.0 contradiz o `kern.osrelease` com 23.0.0. Software que deduz a versão do macOS pelo Darwin (`uname -r`, `os.release()` do Node, `platform.release()` do Python) acha que está no macOS 15. Isso está registrado em [README.md](README.md#divergências-encontradas).

### Consequências para `@available` e `#available`

- Os testes comparam com 14.0.0. `if #available(macOS 15, *)` dá **falso**, e o app segue pelo caminho antigo. `@available(macOS 13, *)` dá verdadeiro.
- `__isPlatformVersionAtLeast` e `_availability_version_check` só respondem pela plataforma 1 (macOS). Para qualquer outra (o iOS de um app Mac Catalyst, por exemplo), a resposta é falso.
- Um app compilado com `minos` 15 ou 26 **carrega** (o carregador não confere `minos`), mas toda a API protegida por `#available(macOS 15, *)` fica desligada nele. Se o app não tem caminho alternativo, ele chama a API nova sem proteção, e o que acontece depende de o símbolo existir no libSystem.

### Consultas de versão do dyld

[dyld_version.c](../../../userland/libsystem/dyld_version.c) implementa `dyld_program_sdk_at_least`, `dyld_program_minos_at_least`, `dyld_sdk_at_least`, `dyld_minos_at_least`, `dyld_get_active_platform`, `dyld_get_base_platform` e `dyld_is_simulator_platform`. Elas leem o `LC_BUILD_VERSION` (ou `LC_VERSION_MIN_MACOSX`) do cabeçalho Mach-O da imagem e conhecem os "version sets" (`dyld_fall_2020_os_versions`...) até **fall 2026 = macOS 27.0**. Ou seja, o SDK e o `minos` que o app declara são respondidos com fidelidade; é a versão do sistema que fica fixa em 14.0.

## O que o carregador faz com a versão do binário

- `LC_VERSION_MIN_MACOSX` e `LC_BUILD_VERSION` são lidos e o `minos` aparece no relatório (`macOS mínimo: x.y`). **Nenhuma decisão de carga depende dele.** Um binário de macOS 10.6 e um de macOS 27 passam pelo mesmo caminho.
- `LC_BUILD_VERSION` com plataforma 0 é tratado como Mac Catalyst (6) ([kernel/include/macho_buildver.h](../../../kernel/include/macho_buildver.h)). Caminhos de `/System/iOSSupport` têm o prefixo tirado na resolução de dependências.
- `LSMinimumSystemVersion` do Info.plist é só exibido ([bundle.c](../../../kernel/compat/bundle.c)), nunca aplicado.

## Binários antigos

| Caso | Resultado | Motivo |
|---|---|---|
| Executável sem `LC_MAIN` (alvo anterior ao macOS 10.8), que exporta `_main` | carrega | o carregador entra por `_main`, como o `crt1` faria; as cópias de `NXArgc`/`environ` do `crt1` dentro do executável ficam sem valor |
| Executável sem `LC_MAIN` e sem `_main` exportado | recusado: `sem LC_MAIN (executáveis anteriores ao macOS 10.8 não são suportados)` | |
| Sem `MH_PIE`, com `dyld_info` | carrega com a heurística `nonpie_slide` | casos de Go e cgo |
| Sem `MH_PIE` e sem `dyld_info` | recusado: `executável sem informações de relocação (não é PIE)` | |
| Só opcodes de `dyld_info` (sem chained fixups) | carrega | os dois formatos são suportados |
| Fixups do cache compartilhado (formato 13) | recusado | só existe dentro do `dyld_shared_cache` |
| Biblioteca com inicializadores thread-local (`0x15`) | recusado | não implementado |
| APIs removidas pela Apple (Carbon, QuickTime antigo, GC do ObjC) | depende do símbolo | o carregador não sabe o que é "removido"; vale se o libSystem exporta |

## 32 bits e outras arquiteturas

- **i386** (`0xFEEDFACE`), ppc, ppc64 e arm de 32 bits: **recusados**. Num fat sem fatia x86_64 nem arm64 a mensagem é `sem versão x86_64 (só i386, ppc)`; num thin de 32 bits, `não é um executável Mach-O de 64 bits`.
- **arm64** (inclusive arm64e, com PAC tratado como identidade): roda pelo tradutor, com o libSystem arm64. Veja [../tradutor/](../tradutor/README.md).
- Num fat com x86_64 e arm64, o x86_64 ganha, a menos que se peça arm64 (`MOS_ARCH=arm64` ou o arquivo `preferir-arm64`).

## Binários de versão nova

O que costuma quebrar num app compilado para um macOS mais novo que 14:

1. **Símbolos novos**: funções e classes introduzidas no macOS 15, 26 ou 27. O carregador as resolve como ausentes (stub que mata o processo na chamada, ou NSObject no lugar da classe). O relatório (`machotest --report` ou o veredito do Finder) lista quais são.
2. **`#available` falso**: o app desliga recursos novos, o que em geral é inofensivo.
3. **Dylibs novas**: uma dependência que não está em `libsystem_dylib_ok` nem no disco recusa o processo (veja [carregador-mach-o.md](carregador-mach-o.md)).
4. **Formatos novos do linker**: chained fixups nos formatos 1, 2, 6, 9 e 12 estão cobertos; um formato novo de ponteiro seria recusado com `formato de ponteiro encadeado N não suportado`.

O caminho para tratar isso é sempre o mesmo e está em [como-adicionar-um-simbolo.md](como-adicionar-um-simbolo.md).

## Apps criptografados (FairPlay)

Apps da Mac App Store vêm com o `__TEXT` cifrado por FairPlay (`LC_ENCRYPTION_INFO_64` com `cryptid` ≠ 0) e a pasta `Contents/SC_Info`. **O mOS não descriptografa e não vai descriptografar**: isso é contornar DRM.

- `ls_install_app` ([launchsvc.c](../../../kernel/compat/launchsvc.c)) recusa a instalação de um bundle com `SC_Info`: devolve −2 e registra `traz SC_Info (App Store / FairPlay); o mOS não copia nem contorna`. Caso de teste em [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c).
- O carregador não lê `LC_ENCRYPTION_INFO`. Um binário cifrado que chegue a ele por outro caminho é mapeado com o texto cifrado e cai na primeira instrução.

Apps distribuídos fora da App Store (DMG, ZIP, Homebrew) não têm FairPlay e seguem o caminho normal.
