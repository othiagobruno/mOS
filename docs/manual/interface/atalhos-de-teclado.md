# Atalhos de teclado e navegação por teclado

Lista dos atalhos que o código trata, com a função que os trata. ⌘ é a tecla Windows, ⌥ é Alt, ⌃ é Ctrl
([idiomas.md](idiomas.md), seção 3). A ordem de tratamento é: window server (`wm_handle_event` em
[kernel/ui/wm.c](../../../kernel/ui/wm.c)), depois desktop (`desktop_handle_event_local` em
[kernel/ui/desktop.c](../../../kernel/ui/desktop.c)), depois o app em foco. Um atalho tratado antes não chega ao app.

## 1. Janelas e espaços (window server)

| Atalho | Efeito |
|---|---|
| ⌃↑ ou F9 | Mission Control (dentro dele: Esc sai, Enter foca a janela sob o mouse) |
| ⌃← / ⌃→ | Space anterior / próximo |
| ⌃Tab / ⌃⇧Tab | próxima / anterior aba (só se a janela tem abas) |
| ⌃⌘F | entrar ou sair da tela cheia |
| ⌃⌘← / ⌃⌘→ | encaixar na metade esquerda / direita |
| ⌃⌘↑ | preencher a tela |
| ⌃⌘↓ | voltar ao tamanho anterior (se a janela estava ampliada) |

## 2. Sistema (desktop)

| Atalho | Efeito |
|---|---|
| ⌘Espaço | Busca |
| ⌃Espaço / ⌃⌥Espaço | próxima / anterior fonte de entrada (CJK, só para apps do macOS) |
| F4, ou ⌘L fora de apps do macOS | Launchpad |
| F3 | Central de Controle (Esc fecha) |
| ⌘Tab / ⌘⇧Tab | alternador de apps; soltar ⌘ troca, Esc cancela |
| ⌘Q | encerrar o app ativo (não vale para o Arquivos) |
| ⌘W | se o menu do app tem ⌘W, ele vale; senão fecha a janela |
| ⌘M | minimizar |
| ⌘H | ocultar o app (minimiza todas as janelas dele) |
| ⌘, | Ajustes do Sistema |
| ⌥⌘Esc | forçar o encerramento do app ativo |
| ⇧⌘Q ou ⌃⌘Q | encerrar a sessão (fecha os apps e mostra o login) |
| ⇧⌘3 | captura da tela inteira, gravada em Imagens |
| ⇧⌘4 | captura de seleção |
| ⇧⌘5 | painel de captura (Enter captura, Esc fecha) |
| Esc | fecha a Central de Notificações |
| teclas de mídia | volume, mudo (HUD na tela), tocar/próxima/anterior/parar (para a Música se aberta), busca, Launchpad, energia |

Num alerta do sistema, Enter aciona o último botão e Esc o primeiro. Nos menus abertos, setas, Enter e Esc navegam.

Qualquer outro ⌘ vai para `dispatch_menu_shortcut`: se um item dos menus do app ativo tem aquele atalho escrito
(`"⌘N"`, `"⇧⌘S"`…), o item é acionado.

## 3. Campos de texto e Editor

- Campos (`ui_textfield` em [kernel/ui/widgets.c](../../../kernel/ui/widgets.c)): ⌘A (ou ⌃A) seleciona tudo, ⌘C,
  ⌘X, ⌘V, ⌘Z; ⇧ com setas, Home e End estende a seleção.
- Área de texto do Editor (`textarea_*`, usada também por Notas Autoadesivas e outros): ⌘A, ⌘S, ⌘C, ⌘X, ⌘V, ⌘Z.
- Cada app lista os próprios atalhos nos menus; os do Horizonte estão em
  [navegador-horizonte.md](navegador-horizonte.md).

## 4. Assistente e login

Ver [primeiro-boot-e-login.md](primeiro-boot-e-login.md): no assistente, Tab/⇧Tab, setas, Enter, Espaço, Esc;
no login, Enter entra, ←/→ troca de conta, Esc apaga a senha.

## 5. Navegação por teclado e acessibilidade

O que existe:

- **Tab / ⇧Tab** percorre os controles de qualquer janela nativa; Espaço aciona o controle com foco; um anel na cor de
  destaque mostra o foco (`ui_focus_navigate`, `ui_focus_draw`; os controles se registram a cada quadro em
  `ui_t.fl_ids`). O assistente e a tela de login funcionam só com teclado.
- **Opacidade do vidro**: a barra "Vidro (transparente → opaco)" da Central de Controle; no máximo equivale a
  "reduzir transparência" ([temas-e-icones.md](temas-e-icones.md)).
- **Ampliação** na Central de Controle é a ampliação do Dock, não uma lupa de tela.
- Aparência escura e oito cores de destaque.

O que **não existe** no código: leitor de tela, painel de Acessibilidade nos Ajustes, zoom de tela, alto contraste,
redução de movimento, tamanho de texto do sistema, teclas de aderência. O serviço de acessibilidade do TCC aparece em
Privacidade e Segurança só como permissão para apps do macOS.

## 6. Divergência

O [README](../../../README.md) diz "Tecla Windows + Espaço, ou Ctrl + Espaço = Busca". No código, Ctrl + Espaço troca a
fonte de entrada (`compat_ime_cycle`) e só ⌘Espaço (tecla Windows + Espaço) abre a Busca;
[../../apps-sistema.md](../../apps-sistema.md) já descreve assim.
