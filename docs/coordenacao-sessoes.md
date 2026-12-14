# Coordenação das sessões do Claude no mOS

Várias sessões do Claude trabalham no mOS ao mesmo tempo. Este documento é o acordo entre elas. Leia antes de começar e siga enquanto trabalha.

A sessão **"Coordenação de sessões para main"** é a coordenadora. Ela divide as frentes, junta o que ficou pronto e resolve conflitos. O quadro de quem está fazendo o quê fica em [coordenacao-quadro.md](coordenacao-quadro.md).

## As regras

1. **Sempre na main, sempre no checkout principal.** Todo mundo trabalha em `/Users/thiago/Desktop/projetos/mOS`, no branch `main`.
   - Não crie worktree: nada de `git worktree add`, `EnterWorktree`, `isolation: "worktree"` em subagente, ou `start_session` com `use_worktree: true`.
   - Não crie branch e não troque de branch (`git checkout <outro>`, `git switch`).
   - Se você nasceu num worktree antigo (`mOS-compat`, `mOS-swiftui`, `.claude/worktrees/...`), commite o que estiver pronto no branch dele, avise a coordenadora e volte a trabalhar no checkout principal.

2. **Pegue a frente no quadro antes de começar.** Adicione uma linha em [coordenacao-quadro.md](coordenacao-quadro.md) com a sessão, a frente, os arquivos ou diretórios que você vai mexer e o estado. Commite essa linha sozinha (`quadro: <sessão> pega <frente>`). Se a área já tem dono, não entre nela. Combine com o dono por mensagem (`SendMessage`) ou peça à coordenadora que redivida.

3. **Commite só os seus arquivos.** O diretório de trabalho é de todos. Os arquivos modificados que você não tocou são o trabalho em andamento de outra sessão.
   - Use `git add <arquivo> <arquivo>`, com os caminhos explícitos. Nunca use `git add -A`, `git add .` nem `git commit -a`.
   - O índice também é de todos: um `git commit -m ...` sem caminhos leva o que outra sessão deixou em stage. Por isso, sempre passe os seus caminhos ao commit: `git commit -m "..." -- <arquivo> <arquivo>`. Assim entra só o que você listou, mesmo que outra sessão tenha feito `git add` no meio.
   - Antes do commit, rode `git diff --cached --stat -- <seus arquivos>` e confira que é só o seu.
   - **Nunca** rode `git stash`, `git checkout -- <arquivo dos outros>`, `git restore`, `git reset --hard`, `git clean`, `git rebase` ou `git commit --amend` num commit que não é seu. Esses comandos apagam ou reescrevem o trabalho de outras sessões.

4. **Commits pequenos e frequentes.** Quando um pedaço compilar e fizer sentido sozinho, commite. Não acumule horas de mudança sem commit: quanto mais tempo um arquivo fica sujo, maior a chance de outra sessão esbarrar nele.
   - Mensagem no formato da casa: `área: o que mudou`, em minúsculas, em português, com a linha `Co-Authored-By` no fim.
   - O push para o origin é da coordenadora. Basta commitar na main local, e ela leva os commits ao origin. Se o seu usuário pedir push, rode `git push origin main`. Nunca use `--force`. Se o push for recusado, avise a coordenadora.

5. **O usuário também commita, à mão, pelo Cursor.** O painel dele commita o checkout inteiro. Os seus arquivos ainda sem commit podem entrar num commit dele, com outra mensagem. Isso não é erro de outra sessão. Não reverta: confira com `git log -1 -- <arquivo>` e continue por cima. Se o `git commit` responder "nothing to commit", o seu trabalho já entrou. Por isso, commite cedo e não deixe nada pela metade sem compilar.

6. **O `git` é compartilhado.** Dois `git commit` ao mesmo tempo dão `index.lock`. Espere alguns segundos e tente de novo. Só apague `.git/index.lock` se `pgrep -fl git` não mostrar nenhum git rodando.

7. **Build separado por frente.** O `build/` é de todos. Para não pisar no build da outra sessão, compile com uma saída sua:

   ```bash
   tools/build-mac.sh --out build/frentes/<sua-frente>
   ```

   **A máquina é compartilhada e fica saturada.** Se você mexeu só em `kernel/**`, use `tools/build-rapido.sh --out build/frentes/<sua-frente>`: ele compila o kernel em ~1 s, sobre a ESP do seu último build completo. O build completo (~20 min) fica só para mudanças em libSystem, frameworks, Swift ou userland, e um por vez. Para testar, use a VM do harness (2 núcleos, 512 MiB), nunca o perfil interativo do `qemu-mac.sh`, e pare a VM ao terminar.

   Os testes de host gravam em `<out>/host-tmp`, não no `/tmp`. O `build.sh` roda a partir de uma cópia de si mesmo, então commitar o `build.sh` durante o build de outra sessão já não quebra esse build.

   **Os scripts de `tools/` também rodam de uma cópia** (`<out>/tools-copia`), tirada no início do build. Um commit num script no meio do build de outra sessão já não afeta esse build: ele usa a versão de quando começou. Os `.c` e `.h` de `tools/` e o resto do repositório continuam sendo lidos ao vivo, então um `.c` mudado no meio ainda pode derrubar o build: refaça. `MOS_TOOLS_COPIA=0` desliga a cópia.

   **Build de conferência sem deriva:** para conferir a main enquanto outras sessões editam, rode o build numa cópia congelada de um commit, e não no checkout: `git archive HEAD | tar -x -C <seu scratchpad>/raiz`, com `.tools` e `build/cache` como links para os do checkout. Rascunhos não commitados ficam de fora, e nada muda no meio. Não é worktree: é só uma árvore de arquivos, sem git. Foi assim que o build de conferência do `7d963cba` saiu com rc=0 e 0 problemas no arm64, enquanto dois builds no checkout caíram por arquivos mudados no meio.

   O `build.sh` ainda copia o `libSystem.mos` para `build/libSystem.mos` e reescreve a linha do hash no `kernel/compat/libsystem_blob.S`. Isso é esperado. Commite o `libsystem_blob.S` só quando o libSystem mudou por causa do seu commit, e nunca brigue com a linha de hash de outra sessão.

   - **Mexeu num arquivo que um teste de host compila?** Rode esse teste antes do commit. Os testes de host rodam antes do kernel no `tools/build.sh` e um que não linka para o build completo de todo mundo (o `ef3200f3` quebrou assim, por uma função nova sem shim no `objcrt_hosttest`; corrigido no `4d556285`). Para achar o teste, `grep -n '<arquivo>.c' tools/build.sh` e rode a linha de `gcc`/`cc` dele; se ele usar shims (`tools/*_shims.c`), acrescente lá as funções novas que o arquivo passou a chamar.

   - **Header `*_mos.h` que redeclara classe de outro framework** (um `@interface NSAttributedString` no header do PaperKit, por exemplo): envolva a declaração em `#ifndef MOS_<CLASSE>_DECLARED` / `#define MOS_<CLASSE>_DECLARED`. Sem a guarda, o framework dono não consegue declarar a classe no header dele sem quebrar quem importa os dois (`b382eaa7`, `2d7fdd8c`).

   - **Arquivo .c novo no libSystem:** antes do commit, rode `tools/libsystem-dupcheck.sh userland/libsystem/<arquivo>.c`. Ele acusa cada símbolo global que outro arquivo já define. Vários arquivos definindo o mesmo nome param o link do libSystem para todo mundo (foi o caso do `com_err`, no e7e8f68a). Comentário e `extern` também dão alerta: confira à mão.

   - **Teste na VM:** para conferir o desktop ou um app, use o `tools/mosctl.py` ([harness-ia.md](harness-ia.md)) com um `--nome` só seu (`boot --nome <frente>`). Ele lê as janelas por id e app, abre apps por nome e espera janelas. Cada nome é uma VM separada, então várias frentes testam ao mesmo tempo. Precisa de um kernel a partir do `43083ce9`. Tire o `/Sistema/Programas/.autoteste` da ESP da sua frente antes do `preparar`: com ele, as baterias de teste rodam depois do snapshot e disputam memória com o app (com 512 MiB, isso já pareceu um bug de abertura). Antes de reportar um bug arm64, confira que a ESP da sua frente tem o tradutor da main: `cmp <sua esp>/mOS/Sistema/Biblioteca/a64/a64rt.mos` contra o de um build completo recente (ou refaça). Uma ESP de dias atrás já fez dois bugs corrigidos parecerem abertos (o PartitionAlloc do VS Code e o Locale fr_FR, os dois do lzcnt de antes do `30106988`).

8. **Arquivos quentes.** Estes arquivos todo mundo mexe. Faça mudanças curtas neles e commite logo:
   `tools/build.sh`, `kernel/apps/registry.c`, `kernel/compat/libsystem_blob.S`, `docs/compat-cobertura.md`, `docs/falta-compat.md`, `docs/compat-geral.md`, `README.md`, `CLAUDE.md`.

9. **Dividir demandas.** Uma tarefa grande vira várias frentes no quadro, cada uma com arquivos que não se cruzam.
   - Precisa de ajuda ou achou trabalho fora da sua frente? Escreva no quadro, na seção "Pedidos", ou mande uma mensagem à coordenadora. Não comece a frente de outra sessão.
   - Subagentes rodam no mesmo checkout e seguem as mesmas regras: arquivos próprios, sem worktree, commit só dos arquivos deles.
   - Uma sessão nova que você criar (`start_session`) recebe no brief: "siga docs/coordenacao-sessoes.md". Ela também usa `use_worktree: false`.

10. **Ao terminar.** Commite. Mude a sua linha no quadro para `pronto` com o hash do último commit e o que foi medido (onde rodou, o que ficou de fora). Depois avise a coordenadora. As convenções do [CLAUDE.md](../CLAUDE.md) continuam valendo, em especial "afirme só o que foi medido" e "compatibilidade é geral, nunca por app".

## O que a coordenadora faz

- Lê o quadro e o `git status` da main, e divide as frentes novas.
- Leva para a main o que ainda está em branch ou worktree antigo, resolve os conflitos e dá push.
- Avisa a sessão dona quando um arquivo dela ficou sujo por muito tempo, ou quando duas frentes se cruzam.
- Apaga worktrees e branches antigos só depois que estão na main e o dono confirmou.
