# Idiomas, teclado e métodos de entrada

O mOS é em português do Brasil. Há um sistema de tradução pequeno, só para as telas que aparecem antes de existir
uma sessão (assistente, instalador e login), e dois layouts de teclado. O resto da interface e todos os apps nativos
têm o texto em português direto no código.

| Item | Estado | Onde |
|---|---|---|
| Português e inglês no assistente, instalador e login | implementado | [kernel/include/i18n.h](../../../kernel/include/i18n.h), [kernel/include/i18n_strings.h](../../../kernel/include/i18n_strings.h), [kernel/lib/i18n.c](../../../kernel/lib/i18n.c) |
| Tradução do desktop, menus e apps | **não existe** | — |
| Teclado ABNT2 com teclas mortas, e US | implementado | [kernel/dev/input.c](../../../kernel/dev/input.c) |
| Preferências de idioma e teclado gravadas | implementado | `/Sistema/Biblioteca/Preferencias/com.mos.sistema.cfg` |
| Fontes de entrada japonês, chinês e coreano | só para apps do macOS | [kernel/compat/guisys_dragime.inc](../../../kernel/compat/guisys_dragime.inc) |
| Formatos de data e número por região | **não existe**: fixos em pt-BR | `kit_fmt_num`, datas em [kernel/apps/kit.h](../../../kernel/apps/kit.h) |

## 1. Textos traduzidos

`i18n_strings.h` é uma lista X-macro com 142 entradas `X(S_ID, "português", "inglês")`. `i18n.h` gera o `enum` dos
IDs e declara:

- `tr(S_ID)`: o texto no idioma atual (`g_lang`, `LANG_PT` ou `LANG_EN`);
- `tr_lang(S_ID, idioma)`;
- `i18n_weekday(0..6)`, `i18n_month(1..12)`: usados pela data grande da tela de login.

Hoje só [kernel/ui/setup.c](../../../kernel/ui/setup.c) e [kernel/ui/login.c](../../../kernel/ui/login.c) chamam `tr`.
O próprio assistente avisa: "Só o assistente e a tela de login são traduzidos por enquanto; o restante do sistema
ainda está em português." O título da primeira tela é fixo nos dois idiomas: "Idioma · Language".

Para acrescentar um texto: uma linha `X(S_NOVO, "…", "…")` em `i18n_strings.h` e `tr(S_NOVO)` no código. Não há
arquivo de tradução externo nem terceiro idioma; acrescentar um exigiria mudar a macro e `tr_lang`.

## 2. Preferências do sistema

`sysprefs_load`/`sysprefs_save` leem e gravam `/Sistema/Biblioteca/Preferencias/com.mos.sistema.cfg`:

```
idioma=pt
teclado=abnt2
```

(`en` e `us` são as outras opções.) O arquivo vai para o VFS; só chega ao disco quando a persistência está ligada
([../arquivos/](../arquivos/README.md)). O instalador grava o arquivo no destino com o que foi escolhido no
assistente, e por isso o primeiro boot do sistema instalado pode pular as telas de idioma e teclado
(`sysprefs_present`).

Quem muda: o assistente (telas Idioma e Teclado) e Ajustes do Sistema > **Idioma e Região** (Idioma principal,
Teclado) e > **Teclado** (Layout), em [kernel/apps/prefs.c](../../../kernel/apps/prefs.c). O comentário do código ao
mudar o idioma: "vale para o assistente e o login; o resto segue em português". As linhas "Região" (Brasil) e
"Formatos" (data e números) desse painel são texto fixo, não opções.

Aparência (clara/escura) e cor de destaque não estão nesse arquivo ([temas-e-icones.md](temas-e-icones.md)).

## 3. Teclado

`g_kbd_layout` (0 = ABNT2, 1 = US) decide como o *scancode* vira caractere em `input.c`. No ABNT2 há teclas mortas
para agudo, grave, til, circunflexo e trema (`DEAD_ACUTE` … `DEAD_DIAER`, combinadas por `compose`); uma tecla morta
seguida de outra que não combina emite o acento sozinho e depois a tecla. No US não há teclas mortas.

Modificadores ([kernel/dev/kbd_mod.h](../../../kernel/dev/kbd_mod.h)):

| No mOS | Tecla física de PC | Máscara |
|---|---|---|
| ⌘ (Command) | Windows (scancode `E0 5B` / `E0 5C`) | `MOD_CMD` |
| ⌥ (Option) | Alt (esquerdo e direito) | `MOD_ALT` |
| ⌃ (Control) | Ctrl | `MOD_CTRL` |
| ⇧ | Shift | `MOD_SHIFT` |

Cada modificador sozinho também gera evento, para os apps do macOS receberem `flagsChanged:`. Testado no host em
`userland/tests-appkit/statusbar_host.c` ("modificador sozinho").

## 4. Fontes de entrada (CJK)

⌃Espaço avança e ⌃⌥Espaço volta entre quatro fontes: "Teclado (ABNT2)", "Japonês – Romaji", "Chinês Simplificado –
Pinyin" e "Coreano – 2-Set" (`compat_ime_cycle`). A troca aparece numa notificação "Fonte de entrada".

A composição e a escolha de candidatos acontecem **dentro do processo do app do macOS** (`NSTextInputContext` do
libSystem); o kernel só guarda a fonte escolhida, avisa os apps (`GEV_INPUT_SOURCE`) e desenha a janelinha de
candidatos perto do cursor de texto (`ime_draw`). Os apps nativos do mOS não usam esse caminho: neles ⌃Espaço troca a
fonte, mas o texto digitado continua o do teclado. O rótulo "Teclado (ABNT2)" é fixo, mesmo com o layout US.

Glifos CJK na tela dependem da fonte de reserva estar na imagem ([texto-e-fontes.md](texto-e-fontes.md), seção 4).
