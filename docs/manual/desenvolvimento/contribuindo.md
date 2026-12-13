# Contribuindo

As regras vêm do [CLAUDE.md](../../../CLAUDE.md), do [.gitignore](../../../.gitignore) e do [.gitattributes](../../../.gitattributes). Quando a prática do histórico difere da regra, esta página diz isso.

## Idioma e mensagens de commit

- O repositório inteiro é em português (pt-BR): código, comentários, docs e mensagens de commit.
- **Formato do commit:** `área: o que mudou`, em minúsculas e em português. O CLAUDE.md dá os exemplos `corpus: lacunas de 3+ ...` e `ícones: tira do git ...`. Exemplos reais do histórico:
  - `carregador: rebase de ponteiro com byte alto marcado também no x86_64`;
  - `corpus: lacunas de 3+ e de 2 apps fechadas, compressor bzip2 e GLU`;
  - `libdispatch: relógio contínuo do dispatch_time_t (...)`.
- **Na prática:** nos 40 últimos commits (até 2026-12-13), parte das áreas está em maiúsculas (`AppKit:`, `SwiftUI:`, `VFS:`), alguns commits não têm área (`build no macOS, VM mais rápida no Mac e ...`) e os mais recentes estão em inglês (`kernel: update libSystem.mos sha256 hash`, `userland: expand CoreML, ...`). Siga a regra, não esses exemplos.

## Branches e pull requests

- O trabalho vai para um branch e entra no `main` por pull request no GitHub. Os merges recentes vêm de branches `claude/<assunto>` e `<nome>/<assunto>` (por exemplo `<nome>/trabalho`).
- Não há CI no repositório (não existe `.github/workflows`). A conferência é o build local, então diga no PR o que rodou e onde.

### O histórico foi reescrito em 2026-12-13

- **O que mudou:** os 672 PNGs exportados em `assets/icones/png/` (cerca de 200 MB) saíram do git e do histórico. Eles são gerados por [tools/exportar-icones.py](../../../tools/exportar-icones.py) a partir de `assets/icones/originais`, e o `.gitignore` tem `/assets/icones/png/` desde o PR #711.
- **Os hashes mudaram:** todos os commits anteriores ganharam hash novo. O `main` antigo, `f7e1c99f`, corresponde ao `252ea12a` de hoje (`Merge pull request #710 ...`).
- **Branch criado antes da reescrita:** um branch baseado no `main` antigo (`f7e1c99f` ou anterior) precisa ser transplantado antes do push. Do contrário, o PR traz de volta o histórico velho, com os PNGs:

  ```sh
  git fetch origin
  git rebase --onto origin/main f7e1c99f <branch>
  ```

## O que não entra no commit

Artefatos gerados ficam fora do git. O `.gitignore` cobre:

- **saídas de build:** `/build/`, `/build-*/`, `/buildsamples/`, `/build-*.txt`, `*.img`, `*.EFI`, `*.efi`;
- **toolchains e downloads:** `/.tools/`;
- **objetos e bibliotecas:** `*.o`, `*.obj`, `*.a`, `*.lib`, `*.exe`, `*.pdb`, `*.ilk`, `*.dll`, `*.so`, `*.dylib`, `a.out`, os caches do zig;
- **logs e capturas:** `*.log`, `qemu.out`, `qemu.err`, `shots/`, `*.wav`;
- **os PNGs:** `/assets/icones/png/`;
- **configuração local:** `.claude/settings.local.json` e `tools/__pycache__/`.

Também não entra no commit nada copiado de fora sem licença conferida (ver [Conteúdo](#conteúdo)).

## A linha de hash do `libsystem_blob.S`

[kernel/compat/libsystem_blob.S](../../../kernel/compat/libsystem_blob.S) embute o libSystem no kernel com `.incbin "build/libSystem.mos"`. O arquivo incluído não entra na chave de cache do zig. Por isso, a cada libSystem novo, o build grava na primeira linha do `.S` os 16 primeiros dígitos hexadecimais do SHA-256:

```
/* libSystem.mos sha256: 1b515c1aac4ec83f */
```

Com o `.S` diferente, o zig recompila o kernel. Quem faz isso:

- [tools/build.sh](../../../tools/build.sh): `sha256sum ... | cut -c1-16`, em minúsculas;
- [tools/build-libsystem.ps1](../../../tools/build-libsystem.ps1): `Get-FileHash ... .Substring(0, 16)`, em maiúsculas, gravado em ASCII.

Regras práticas:

- Depois de um build, o `git status` mostra o `libsystem_blob.S` modificado. **Isso é esperado.**
- **Commitar a linha só quando o libSystem mudou de fato**, ou seja, quando o commit também mexe em `userland/libsystem` ou no que entra nele. Se só o build rodou, `git checkout -- kernel/compat/libsystem_blob.S` desfaz.
- Alternar entre o Mac/Linux e o Windows troca a caixa dos dígitos e gera um diff mesmo com o mesmo libSystem. Também não vale commit.
- O comentário da segunda linha do `.S` ainda diz que o libSystem é "compilado por tools/build-libsystem.ps1". No Mac e no Linux quem compila é o `build.sh`.

## Conteúdo

- **Compatibilidade é geral, nunca por app.** Nada de arquivo, função ou `if` com nome ou bundle id de app em `userland/libsystem`, `userland/frameworks` ou `kernel/compat`. O código vai para o framework que implementa a API, com o comportamento do macOS para todo mundo ([docs/compat-geral.md](../../compat-geral.md)). Os apps servem de teste, não de alvo.
- **Sem código, ícones, fontes ou imagens da Apple.** A arte é original e a fonte da UI é a Inter (SIL OFL). Não há descriptografia de FairPlay ou DRM: o instalador recusa bundles com `Contents/SC_Info`.
- **Licenças de terceiros:** o código de terceiros fica em `userland/third_party`. Uma dependência GPL já foi recusada (FAAD2). Confira a licença antes de trazer qualquer dependência.
- **Afirme só o que foi medido.** Em doc, PR ou commit, não diga que um app "abre" ou que um teste "passa" sem ter rodado. Diga onde rodou (host, QEMU/TCG, WHPX, PC real), com que placar e o que ficou de fora.

## Fim de linha

O `.gitattributes` normaliza tudo para LF (`* text=auto eol=lf`). `*.ps1`, `*.bat` e `*.cmd` ficam em CRLF. Um editor que troca o fim de linha de um `.ps1` gera um diff do arquivo inteiro.

## Antes de abrir o PR

1. Rode o build da sua plataforma (`tools/build-mac.sh`, `tools/build.sh` ou `.\build.ps1`). No Mac e no Linux, os testes de host rodam antes do kernel e derrubam o build se falharem ([testes.md](testes.md)).
2. Se a mudança é no kernel, no libSystem ou num framework, suba a imagem no QEMU ([rodar-no-qemu.md](rodar-no-qemu.md)). Para o que o autoteste cobre, rode o autoteste ([testes.md](testes.md#autoteste-na-vm)).
3. Se o teste de host que cobre a área não está no `build.sh`, rode-o sozinho ([testes.md](testes.md#rodar-um-teste-de-host-sozinho), [catalogo-de-testes-de-host.md](catalogo-de-testes-de-host.md)).
4. Confira o `git status`: nenhum artefato gerado, e a linha de hash do `libsystem_blob.S` só se o libSystem mudou.
5. No PR, diga o que rodou, onde e com que resultado.

## Skills do projeto

[.claude/skills/](../../../.claude/skills/) guarda instruções para assistentes de código sobre C e kernel, Mach-O, Swift, SwiftUI e AppKit. O inventário está em [.claude/skills/README.md](../../../.claude/skills/README.md).
