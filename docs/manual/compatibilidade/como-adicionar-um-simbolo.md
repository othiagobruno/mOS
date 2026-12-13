# Como adicionar um símbolo

Este é o caminho completo, do símbolo que falta até ele aparecer como export do `libSystem.mos` e ter teste. Segue o formato dos PRs de lacunas, como o commit 8691006d (22/11/2026): implementação em `userland/libsystem`, teste de host registrado no `tools/build.sh`, teste Mach-O dentro do mOS e registro em doc. A diferença é a regra nova de 13/12/2026, explicada no passo 0.

```mermaid
flowchart TD
    A["0. a regra: geral, nunca por app"] --> B["1. medir: machocheck ou machotest --report"]
    B --> C["2. achar o dono no .tbd do SDK"]
    C --> D{"a biblioteca é aceita<br/>pelo carregador?"}
    D -->|não| E["3. aceitar o install name<br/>(macho.c e machocheck.c)"]
    D -->|sim| F["4. escrever o símbolo<br/>no arquivo da biblioteca"]
    E --> F
    F --> G["5. symcheck: duplicata e indefinido"]
    G --> H["6. teste de host + linha no build.sh"]
    H --> I["7. build, bump do libsystem_blob.S,<br/>machocheck de novo, sdk-cobertura"]
    I --> J["8. commit"]
```

## 0. A regra

Desde o commit 0dd748d2, o [CLAUDE.md](../../../CLAUDE.md) diz: **compatibilidade é geral, nunca por app.** Nenhum arquivo, função ou `if` com nome ou bundle id de app em `userland/libsystem`, `userland/frameworks` ou `kernel/compat`. O código vai no arquivo do framework ou da biblioteca que o macOS tem.

Na prática:

- O app que revelou a lacuna serve só para **achar** o símbolo. O commit e o código falam da API (`humanize_number`, da libutil), não do app.
- Existem arquivos antigos com nome de app (`vscode_libc.c`, `openbot_vt.c`, `postico_cf.c`...). O próprio 8691006d criou alguns. Não acrescente nada neles nem crie outros assim; ao mexer num símbolo que mora lá, o certo é movê-lo para o arquivo da biblioteca.
- A prioridade vem do peso geral: quantos binários do corpus importam o nome ([tools/sdk-cobertura.py](../../../tools/sdk-cobertura.py) com `--apps`).

## 1. Medir o que falta

Compile o `machocheck` (não precisa do build do mOS, só de um `libSystem.mos` já gerado):

```sh
cc -O2 -o /tmp/machocheck tools/machocheck.c
/tmp/machocheck build/libSystem.mos /caminho/da/pasta-ou/App.app /tmp/relatorio.txt
```

Ele varre o bundle inteiro, lê os imports de cada imagem x86_64 e resolve como o carregador resolveria. Com `--disco DIR` ele soma os exports das dylibs reais do mOS (libc++, `libswift*`, frameworks de `userland/frameworks`).

Exemplo real, rodado em 13/12/2026 sobre o `/bin/ls` do macOS 27.2 (fatia x86_64) contra o `libSystem.mos` do mesmo dia:

```
libSystem.mos: 23345 simbolos exportados
exec         0.0 MiB  imports     91  ausentes      7  /ls

Bibliotecas do sistema exigidas (3):
  [falta] /usr/lib/libutil.dylib
  [falta] /usr/lib/libncurses.5.4.dylib
  [ok   ] /usr/lib/libSystem.B.dylib

Imports por biblioteca de origem (total / sem implementacao):
  libSystem.B.dylib                             86 /       6
  libutil.dylib                                  1 /       1   (biblioteca inexistente no mOS)
  libncurses.5.4.dylib                           4 /       0   (biblioteca inexistente no mOS)
```

O relatório lista os sete: `_compat_mode`, `_fflagstostr`, `_getbsize`, `_group_from_gid`, `_user_from_uid`, `_mbr_identifier_translate` (todos da `libSystem.B`) e `_humanize_number` (da `libutil`).

Repare nas duas camadas:

- **Biblioteca.** `[falta] /usr/lib/libutil.dylib` quer dizer que o carregador **recusaria o processo inteiro** (`requer /usr/lib/libutil.dylib, que o mOS ainda não tem`) antes mesmo de olhar os símbolos. O mesmo vale para `libncurses.5.4.dylib`: os quatro símbolos dela existem no libSystem ([curses_mos.c](../../../userland/libsystem/curses_mos.c)), mas o install name só é aceito pelo alias para um ncurses do Homebrew no disco.
- **Símbolo.** Os seis ausentes da `libSystem.B` não impedem a carga: viram stubs que matam o processo na primeira chamada.

Alternativa com o carregador de verdade, no host: `machotest --report build/libSystem.mos <executável>` imprime o relatório do `macho.c` com o veredito (veja [carregador-mach-o.md](carregador-mach-o.md)).

## 2. Achar o dono

O `.tbd` do SDK diz de qual biblioteca é o símbolo:

```sh
SDK=$(xcrun --show-sdk-path)
grep -l '_humanize_number' "$SDK"/usr/lib/*.tbd
# .../usr/lib/libutil.tbd
```

Para frameworks, procure em `$SDK/System/Library/Frameworks/*.framework/*.tbd`. Classes ObjC aparecem nos `.tbd` como `objc-classes`.

Com o dono, escolha o arquivo:

- Biblioteca já coberta: o arquivo do libSystem que já tem os vizinhos do símbolo. Exemplos: `user_from_uid` e `group_from_gid` (pwcache) ao lado de `getpwuid` em [extra.c](../../../userland/libsystem/extra.c); `mbr_identifier_translate` ao lado de `mbr_uid_to_uuid` em [acl.c](../../../userland/libsystem/acl.c).
- Biblioteca nova: um arquivo com o nome dela, por exemplo `userland/libsystem/libutil.c`.
- Framework que existe como dylib Mach-O real em `userland/frameworks`: o código vai lá, não no libSystem (veja [../frameworks/](../frameworks/)).

## 3. Aceitar o install name (só se a biblioteca é nova)

Se a biblioteca inteira não é aceita, há duas saídas no [kernel/compat/macho.c](../../../kernel/compat/macho.c):

- **Coberta pelo libSystem:** acrescente o install name na lista `ok[]` de `libsystem_dylib_ok` (ou um prefixo em `fw[]`, para framework), com um comentário dizendo qual arquivo implementa. Exemplo do que já existe: `"/usr/lib/libbz2.1.0.dylib", /* bzip2.c ... */`.
- **Dylib real no disco:** uma linha em `usrlib_alias` (`link_abs_dep`) apontando para o arquivo que a imagem instala.

Faça a mesma mudança em `sys_ok` do [tools/machocheck.c](../../../tools/machocheck.c), senão o `machocheck` continua marcando `[falta]`. As duas listas são independentes. Essa é uma mudança no kernel: o `machotest` compila o mesmo `macho.c`, então ela é testável no host.

## 4. Escrever o símbolo

Regras de export (detalhes em [libsystem.md](libsystem.md#como-um-símbolo-vira-export)):

- Função ou variável global **não `static`**. O nome C é o nome Mach-O sem o `_` inicial.
- Variantes `$` (`$DARWIN_EXTSN`, `$NOCANCEL`, `$UNIX2003`) não precisam de export próprio.
- Classes ObjC: `cx_class_t X_c __asm__("OBJC_CLASS_$_X")` e a metaclasse, nunca `static`, registradas em `cx_objc_boot` com `cx_define_class`. Uma classe `static` compila mas não é exportada (o commit 5b286fd2 corrigiu oito assim).
- Nomes Swift mangled: `__asm__("$s...")`, como em [ck_p256_swift.c](../../../userland/libsystem/ck_p256_swift.c).
- O libSystem é freestanding: inclua só os headers de `kshim/`, `fsinc/` e `kernel/include`, e declare localmente os protótipos de outras partes do libSystem, como os arquivos vizinhos fazem.
- **Não deixe corpo vazio.** Uma função que é só `ret` é marcada como vazia pelo carregador, e o `sdk-cobertura.py` conta como ausente o que está em `sys_zerados.c`. Se o comportamento não dá para implementar, devolva o erro que o macOS devolveria (`-1` com `errno = ENOSYS`, `NULL`, `kern_return_t` de falha) e documente.

Esboço para dois dos ausentes do `ls`, ao lado de `getpwuid` em `extra.c` (ilustrativo; não está no repositório):

```c
/* pwcache(3): nome do usuário; sem usuário, o número em texto (ou NULL se nouser != 0) */
char *user_from_uid(unsigned uid, int nouser) {
    static char num[16];
    mac_passwd_t *pw = getpwuid(uid);
    if (pw) return pw->pw_name;
    if (nouser) return 0;
    snprintf(num, sizeof num, "%u", uid);
    return num;
}
```

## 5. Conferir duplicata e indefinido

Dois `.c` com o mesmo símbolo forte quebram o link do libSystem (já aconteceu: 2114807c, b30c050a). Antes do build:

```sh
flock /tmp/mos-pesado.lock nice -n 10 tools/libsystem-symcheck.sh userland/libsystem/extra.c userland/libsystem/libutil.c
```

Ele compila cada `.c` em objeto, com cache, e sai com 1 se houver duplicata no libSystem todo ou símbolo indefinido nos arquivos passados.

## 6. Teste de host

O padrão dos testes de host (por exemplo [tools/bzip2_enc_hosttest.sh](../../../tools/bzip2_enc_hosttest.sh)):

1. compila o `.c` do libSystem como objeto freestanding (no Linux, ELF x86_64; no macOS, o alvo do host);
2. renomeia todos os símbolos definidos para `mos_<nome>` com `objcopy --redefine-syms` (no macOS, `llvm-objcopy`, com o `_` do Mach-O);
3. liga com um `tools/X_test.c` que chama `mos_user_from_uid(...)` e compara com o `user_from_uid(...)` da libc do host, ou com valores esperados.

O nome `mos_` evita a colisão com a libc do host. Crie o par `tools/X_hosttest.sh` + `tools/X_hosttest.c` e registre no [tools/build.sh](../../../tools/build.sh), junto dos outros:

```sh
echo "==> pwcache e libutil (teste de host)"
ht "$ROOT/tools/pwcache_hosttest.sh" ht_bash "$OUT/pwcache-hosttest"
```

A função `ht` **pula o teste no macOS se o script não contém a palavra `Darwin`** (ele precisa ter o caminho do macOS, como o `bzip2_enc_hosttest.sh` tem). Um teste sem esse caminho só roda no Linux.

Se o que muda é o carregador (passo 3), o teste natural é o `machotest` com um binário pequeno que importa a biblioteca.

## 7. Teste dentro do mOS (opcional, mas é o que fecha)

O 8691006d acrescentou casos em [userland/tests-corpus/main.m](../../../userland/tests-corpus/main.m), um Mach-O x86_64 que roda pelo carregador e pelo libSystem de verdade. O `teste` nativo ([userland/teste.c](../../../userland/teste.c)) chama `/Sistema/Programas/corpusteste` se ele existe. Ele é compilado pelo `build.ps1 -Tests`; o `tools/build.sh` não o compila. Naquele commit o resultado foi `corpusteste` 35/35 dentro do mOS.

Rodar o QEMU é parte da verificação do PR, mas não deste passo a passo de documentação. Veja [../desenvolvimento/etapas-do-build.md](../desenvolvimento/etapas-do-build.md) e [../desenvolvimento/rodar-no-qemu.md](../desenvolvimento/rodar-no-qemu.md).

## 8. Build, verificação e commit

1. `tools/build.sh` refaz o `libSystem.mos`, roda o `patch-ehframe.py` e reescreve a 1ª linha de [kernel/compat/libsystem_blob.S](../../../kernel/compat/libsystem_blob.S) com o novo sha256. Esse diff entra no commit.
2. O libSystem arm64 também tem de ligar ([tools/build-libsystem-arm64.sh](../../../tools/build-libsystem-arm64.sh)); um símbolo que usa assembly x86 precisa da versão arm64 ou de um `#if`.
3. Rode o `machocheck` de novo: o símbolo sai da lista de ausentes.
4. Rode o `sdk-cobertura.py` para atualizar [../../compat-cobertura.md](../../compat-cobertura.md) (o arquivo é gerado; não edite à mão).
5. Commit no formato `área: o que mudou`, em pt-BR. O corpo diz o que foi verificado, como no 8691006d: "testes de host novos registrados no tools/build.sh; libSystem x86_64 e arm64 ligam; imagem mínima no QEMU com 443 ok (o mesmo do HEAD...); corpusteste 35/35 dentro do mOS".

## Resumo

| Passo | Arquivo |
|---|---|
| Medir | [tools/machocheck.c](../../../tools/machocheck.c), `machotest --report` |
| Prioridade | [tools/sdk-cobertura.py](../../../tools/sdk-cobertura.py) |
| Aceitar a biblioteca | `libsystem_dylib_ok` / `usrlib_alias` em [macho.c](../../../kernel/compat/macho.c), `sys_ok` em [machocheck.c](../../../tools/machocheck.c) |
| Implementar | o arquivo da biblioteca em [userland/libsystem](../../../userland/libsystem) |
| Duplicatas | [tools/libsystem-symcheck.sh](../../../tools/libsystem-symcheck.sh) |
| Teste de host | `tools/X_hosttest.sh` + `.c`, linha `ht` no [tools/build.sh](../../../tools/build.sh) |
| Teste no mOS | [userland/tests-corpus/main.m](../../../userland/tests-corpus/main.m) |
| Bump | [kernel/compat/libsystem_blob.S](../../../kernel/compat/libsystem_blob.S) |
