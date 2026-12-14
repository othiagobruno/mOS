/* mOS — "Cupertino": design system, window server e toolkit de widgets */
#pragma once
#include "gfx.h"

/* ============================================================ tema */
typedef struct {
    bool dark;
    u32 accent, accent_hi, selection, focus_ring;
    u32 text, text2, text3, text_inv;
    u32 window_bg, content_bg, alt_row, separator, border;
    u32 title_top, title_bot, title_text, title_inactive;
    u32 control_top, control_bot, control_border, control_text;
    u32 field_bg, field_border;
    u32 sidebar_bg, sidebar_text, sidebar_head;
    u32 menu_bg, menu_text, menu_sep, menubar_tint;
    u32 dock_tint, dock_border;
    u32 scroll_thumb;
    u32 tooltip_bg;
    /* vidro líquido */
    u32 glass_text, glass_text2;     /* texto sobre vidro */
    u32 glass_hairline;              /* contorno externo fino (contraste sobre fundos claros) */
    u32 glass_fill;                  /* preenchimento de controles sobre vidro (botões, blocos) */
    u32 glass_fill_hi;               /* idem, ao passar o mouse */
    u32 glass_sel;                   /* seleção em menus de vidro */
    u32 knob;                        /* botão (thumb) de sliders e switches */
    u32 tool_bg, tool_border;        /* grupos em cápsula da barra de ferramentas */
    u32 sidebar_sel;                 /* seleção na barra lateral */
} theme_t;

/* estilos de vidro */
enum { GLASS_REGULAR, GLASS_CLEAR, GLASS_THICK, GLASS_SIDEBAR, GLASS_CONTROL, GLASS_WIDGET,
       GLASS_THIN, GLASS_ULTRATHIN,   /* materiais Thin e Ultrathin do kit do macOS 27 */
       GLASS_KINDS };
extern glass_t G[GLASS_KINDS];
extern int g_glass_level;   /* opacidade global do vidro 0..100 (50 = padrão); aplicada em theme_set */
/* painel de vidro completo: sombra + vidro + contorno */
void glass_panel(surface_t *s, float x, float y, float w, float h, float r, int kind);
void glass_capsule_fill(surface_t *s, float x, float y, float w, float h, float r, u32 fill, int rim);

extern theme_t T;            /* tema ativo */
extern int g_accent_index;   /* 0..7 */
extern const u32 g_accent_colors[8];
extern const char *g_accent_names[8];
void theme_set(bool dark, int accent);

/* métricas (pontos = pixels; mOS usa escala 1x) */
#define MENUBAR_H   26
#define TITLEBAR_H  31   /* kit macOS 27 (Windows > Title Bar): 840 × 31, padding 8, gap 16 */
#define WIN_RADIUS  16.0f   /* kit macOS 27 (Windows - Component): raio 16 */
#define MENU_RADIUS 12.0f
/* janelas unificadas: cabeçalho de 52 px; o app usa toolbar_h = TOOLBAR_H e centraliza seus controles
 * de altura h na faixa de 36 px do topo do conteúdo com y = TOOLBAR_Y(h) */
#define TOOLBAR_H   44
#define TOOLBAR_Y(h) ((36 - (h)) / 2)
#define CTRL_RADIUS 7.0f
#define FONT_UI     13.0f
#define FONT_SMALL  11.0f
/* escala de tipos do kit do macOS 27 (Text Styles): tamanho / altura de linha, em pt; Headline é o Body em
 * negrito; as versões "Emphasized" usam FONT_BOLD/FONT_SEMIBOLD com o mesmo tamanho */
#define TS_LARGE_TITLE 26.0f
#define TS_LARGE_TITLE_LH 32
#define TS_TITLE1      22.0f
#define TS_TITLE1_LH   26
#define TS_TITLE2      17.0f
#define TS_TITLE2_LH   22
#define TS_TITLE3      15.0f
#define TS_TITLE3_LH   20
#define TS_HEADLINE    13.0f
#define TS_BODY        13.0f
#define TS_BODY_LH     16
#define TS_CALLOUT     12.0f
#define TS_CALLOUT_LH  15
#define TS_SUBHEAD     11.0f
#define TS_SUBHEAD_LH  14
#define TS_FOOTNOTE    10.0f
#define TS_CAPTION     10.0f
#define TS_CAPTION_LH  13

/* ============================================================ menus */
struct menu;
typedef struct {
    const char *label;   /* NULL = separador */
    const char *shortcut; /* ex.: "⌘C", "⇧⌘S", "⌥⌘⎋" — desenhado como "⌘ C" */
    int action;
    bool disabled, checked;
    /* campos novos (opcionais; inicializadores posicionais antigos continuam válidos) */
    void (*icon)(surface_t *, int, int, int, u32); /* símbolo à esquerda do rótulo */
    bool header;                                    /* título de seção (não clicável) */
    struct menu *submenu;                           /* abre um menu em cascata */
} menu_item_t;

typedef struct menu {
    const char *title;
    menu_item_t *items;
    int count;
} menu_t;

/* ícones de barra lateral (traço, desenhados na cor recebida) */
void glyph_sb_recents(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_shared(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_desktop(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_document(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_download(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_cloud(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_home(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_trash(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_photo(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_music(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_apps(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sb_disk(surface_t *s, int x, int y, int sz, u32 c);
void glyph_sidebar_toggle(surface_t *s, int x, int y, int sz, u32 c);

/* símbolos para itens de menu */
void glyph_copy(surface_t *s, int x, int y, int sz, u32 c);
void glyph_globe(surface_t *s, int x, int y, int sz, u32 c);

/* ============================================================ immediate-mode UI */
struct window;
typedef struct ui {
    struct window *win;
    surface_t *s;
    int mx, my;              /* mouse em coordenadas do conteúdo */
    bool inside, down, pressed, released, rpressed, dblclick;
    int wheel;
    int wheel_x;             /* rolagem horizontal deste quadro (input_event_t.dw; positiva = direita) */
    u32 hot, active, focus;
    i32 key;                 /* tecla pressionada neste quadro (0 se nenhuma) */
    u16 mods;
    char text[16];           /* caractere digitado em UTF-8 */
    int cw, ch;              /* tamanho da área de conteúdo */
    u64 now;
    bool clicked_any, repaint, key_used;
    int drag_x, drag_y;      /* posição do mouse ao iniciar o arrasto */
    int cursor;              /* cursor desejado */
    /* estado de campo de texto em foco */
    int caret, sel_anchor;
    u64 caret_blink;
    /* sobreposições adiadas (popover, dica de ferramenta): desenhadas depois do conteúdo da janela;
     * enquanto um popover está aberto, modal_rect bloqueia os cliques nos controles que ficam embaixo */
    void (*overlay_fn)(struct ui *u);
    rect_t modal_rect, modal_next;   /* modal_next é pedido durante o quadro e vira modal_rect no fim dele */
    bool in_overlay;
    char tip[96];
    int tip_x, tip_y;
    bool tip_on;
    /* navegação por teclado: a cada quadro os controles focáveis se registram (em ordem de desenho);
     * Tab/⇧Tab percorre a lista; Espaço aciona o controle com foco (kfocus). Campos de texto usam `focus`. */
    int kfocus;
    rect_t kfocus_rect;
    int fl_ids[128];
    u8 fl_text[128];
    int nfl;
} ui_t;

enum {
    CURSOR_ARROW, CURSOR_IBEAM, CURSOR_HAND, CURSOR_RESIZE_H, CURSOR_RESIZE_V, CURSOR_RESIZE_D, CURSOR_WAIT,
    CURSOR_RESIZE_D2,                       /* diagonal ↗↙ (canto inferior esquerdo) */
    CURSOR_CROSS, CURSOR_MOVE, CURSOR_ZOOM_IN, CURSOR_ZOOM_OUT,
    CURSOR_GRAB, CURSOR_GRABBING, CURSOR_COPY,
    CURSOR_RESIZE_LEFT, CURSOR_RESIZE_RIGHT, CURSOR_RESIZE_UP, CURSOR_RESIZE_DOWN,
    CURSOR_RESIZE_COL, CURSOR_RESIZE_ROW,
    CURSOR_KINDS
};
/* fora da tabela: imagem do app (wm_set_cursor_image) e cursor oculto */
#define CURSOR_CUSTOM 100
#define CURSOR_NONE   101

/* ============================================================ janelas e apps */
enum {
    WIN_RESIZABLE = 1, WIN_NO_TITLE = 2, WIN_UNIFIED = 4, WIN_DIALOG = 8, WIN_NO_MINIMIZE = 16,
    WIN_NO_ZOOM = 32, WIN_DARK_CHROME = 64, WIN_TRANSPARENT = 128, WIN_CENTER = 256,
    WIN_FULLSIZE = 512          /* conteúdo na janela toda, semáforos por cima (apps do macOS, GUI_WF_FULLSIZE) */,
    WIN_OWN_SIDEBAR_BTN = 1024  /* o app desenha o próprio botão da barra lateral na barra de ferramentas (sem o do WM) */,
    WIN_NO_TRAFFIC = 2048       /* sem semáforos (a janela sem moldura do Electron esconde os botões padrão) */,
    WIN_FREE_POS = 4096         /* pode ficar sobre a barra de menus (constrainFrameRect: do app não limita) */
    /* WIN_TRANSPARENT: sem fundo, borda, cantos nem sombra; o alfa do conteúdo do app vale (NSWindow não opaca e
     * com fundo transparente) */
};

struct app;
typedef struct window {
    int id;
    struct app *app;
    char title[96];
    int x, y, w, h;
    int min_w, min_h;
    u32 flags;
    int toolbar_h;              /* altura extra de barra de ferramentas unificada */
    int sidebar_w;              /* largura de barra lateral translúcida (0 = nenhuma) */
    surface_t *surf;
    bool needs_paint, minimized, zoomed, visible, closing;
    rect_t restore;
    void (*paint)(struct window *w, ui_t *u);
    void (*on_close)(struct window *w);
    /* pedido de fechar (botão vermelho, ⌘W, Dock): se devolver true, quem decide é o dono da janela (apps do macOS:
     * performClose:/windowShouldClose:), e wm_close não fecha nada agora */
    bool (*on_close_request)(struct window *w);
    void (*on_key)(struct window *w, input_event_t *e);
    void *data;
    ui_t ui;
    float anim;                 /* animação de abertura/fechamento 0..1 */
    int anim_dir;               /* +1 abrindo, -1 fechando, 2 minimizando */
    u32 bg;                     /* cor de fundo do conteúdo (0 = T.window_bg) */
    int title_x;                /* janelas unificadas: x do título (0 = padrão, -1 = o app desenha) */
    int sidebar_saved;          /* largura da barra lateral quando recolhida (sidebar_w = 0) */
    struct window *next;
    bool fullscreen;            /* tela cheia: a janela vira um Space próprio */
    rect_t fs_restore;
    int tab_group;              /* abas: janelas com o mesmo grupo (≠ 0) dividem um quadro; só uma aparece */
    bool tab_hidden;            /* aba que não é a da frente */
    u32 title_bg;               /* cor própria da barra de título (0 = do tema; ex.: Notas Autoadesivas) */
    struct window *owner;       /* janela dona (apps do macOS: addChildWindow:): esta fica sempre acima dela */
    int max_w, max_h;           /* limite do redimensionamento pelo usuário, em quadro (0 = sem limite) */
    int level;                  /* NSWindowLevel: um nível maior fica sempre acima de um menor (0 = normal) */
} window_t;

typedef struct app {
    const char *name;
    const char *exec;           /* identificador curto */
    void (*draw_icon)(surface_t *s, int x, int y, int size);
    void (*launch)(struct app *a);
    void (*tick)(struct app *a);
    void (*on_menu)(struct app *a, int action);
    void (*on_quit)(struct app *a);
    menu_t *menus;
    int nmenus;
    bool running, pinned;
    int windows;
    float bounce;               /* animação de pulo no Dock */
    surface_t *icon64, *icon128;
    void *state;
    /* Dock */
    int badge;                  /* número no selo vermelho do ícone (0 = sem selo) */
    char badge_label[8];        /* texto do selo; vazio desenha o número */
    bool attention;             /* pula no Dock até o app ficar ativo */
    bool attention_once;        /* pula uma vez, mesmo com janelas abertas (NSInformationalRequest) */
    bool open_at_login;         /* Opções > Abrir ao Iniciar */
    bool always_tick;           /* tick roda mesmo com o app fechado (alarmes, lembretes) */
    int dock_suppressed;        /* o processo pediu para sair do Dock (LSUIElement / prohibited) */
} app_t;

/* window server */
void      wm_init(void);
window_t *wm_create(app_t *app, const char *title, int x, int y, int w, int h, u32 flags);
void      wm_close(window_t *w);
void      wm_invalidate(window_t *w);
void      wm_focus(window_t *w);
bool      wm_begin_move(window_t *w);            /* o botão esquerdo apertado no conteúdo de w passa a mover w */
void      wm_set_hidden(window_t *w, bool hidden);  /* orderOut:/orderFront: de app: esconde ou mostra sem destruir */
/* setFrame: de app: retângulo do conteúdo (x, y do canto superior esquerdo, relativos ao monitor principal, com y contado
 * do topo da tela). w ou h <= 0 mantém o tamanho. */
void      wm_set_content_frame(window_t *w, int x, int y, int cw, int ch);
rect_t    wm_get_content_frame(window_t *w);    /* o mesmo retângulo, lido de volta */
/* setContentMinSize:/setContentMaxSize: (0 = sem limite; o mínimo nunca fica abaixo de min_cw x min_ch) */
void      wm_set_content_limits(window_t *w, int min_cw, int min_ch, int max_cw, int max_ch);
void      wm_set_level(window_t *w, int level); /* setLevel: e refaz a ordem */
void      wm_restack(void);                     /* refaz a ordem por nível (depois de mudar owner) */
window_t *wm_focused(void);
app_t    *wm_active_app(void);
void      wm_set_title(window_t *w, const char *t);
void      wm_minimize(window_t *w);
void      wm_zoom(window_t *w);
void      wm_tile(window_t *w, int zone);        /* 1 metade esquerda, 2 direita, 3 preencher, 4 metade de cima, 5 de baixo,
                                                    6..9 quartos (↖ ↗ ↙ ↘), 10 centralizar */
void      wm_toggle_mission_control(void);
void      wm_fullscreen(window_t *w);            /* entra/sai da tela cheia (Space próprio) */
bool      wm_space_fullscreen(void);             /* o Space atual é uma janela em tela cheia */
void      wm_space_step(int dir);                /* ⌃← / ⌃→: Space anterior/seguinte */
void      wm_merge_tabs(window_t *w);            /* Janela > Mesclar Todas as Janelas (do mesmo app) */
void      wm_tab_detach(window_t *w);            /* Janela > Mover Aba para Nova Janela */
void      wm_tab_step(int dir);                  /* ⌃Tab / ⌃⇧Tab: aba seguinte/anterior */
void      wm_new_tab(window_t *w);               /* ⌘T: o app abre uma janela nova que entra como aba */
void      wm_toggle_stage_manager(void);
extern bool g_stage_manager;
void      wm_damage(rect_t r);
void      wm_damage_all(void);
rect_t    wm_content_rect(window_t *w);   /* em coordenadas de tela */
window_t *wm_window_list(void);
int       wm_window_count(void);
window_t *wm_window_at(int i);          /* 0 = fundo, count-1 = topo; NULL fora da faixa */
void      wm_close_app(app_t *a);
void      wm_bring_app(app_t *a);
int       wm_count_for(app_t *a);
void      wm_compose(void);
bool      wm_handle_event(input_event_t *e);
surface_t *wm_cursor_image(int *x, int *y);   /* cursor atual e o canto dele na tela */
/* copia a imagem ARGB (até 32x32) para o cursor CURSOR_CUSTOM; o ponto quente é limitado a 16 */
void      wm_set_cursor_image(const u32 *argb, int w, int h, int hx, int hy);
int       wm_mouse_x(void);
int       wm_mouse_y(void);
int       wm_mouse_buttons(void);         /* bit 0 esquerdo, bit 1 direito */
window_t *wm_window_at_point(int x, int y);
void      wm_set_cursor(int c);

/* desktop: menubar, dock, wallpaper, notificações, busca */
void desktop_init(void);
void desktop_draw_background(surface_t *s, rect_t r);
void desktop_draw_wallpaper(surface_t *s, rect_t r);   /* só o papel de parede (tela de bloqueio) */
void desktop_draw_overlay(surface_t *s, rect_t r);
bool desktop_handle_event(input_event_t *e);
void desktop_tick(void);
int  desktop_dock_top(void);
rect_t desktop_dock_rect(void);
void desktop_rebuild_wallpaper(void);
void notify(const char *title, const char *body);

/* ui/appguard.c: callbacks de app protegidos. false = o app levantou exceção de CPU e será encerrado no
 * próximo app_guard_reap (o chamador não deve mais usar a janela nem o estado do app neste caminho) */
bool app_guard_run(struct app *a, void (*fn)(void *ctx), void *ctx);
bool app_guard_tick(struct app *a);
bool app_guard_launch(struct app *a);
bool app_guard_quit(struct app *a);
bool app_guard_menu(struct app *a, int act);
bool app_guard_paint(window_t *w, ui_t *u);
bool app_guard_key(window_t *w, input_event_t *e);
bool app_guard_close(window_t *w);
bool app_guard_close_request(window_t *w);
void app_guard_reap(void);
int  app_guard_crashes(struct app *a);
void notify_tagged(const char *title, const char *body, int pid, int token);
/* notificação de app com subtítulo e até 4 ações ("título\topções" por linha; MOS_DESK_ACT_*, MOS_DESK_FLAG_*) */
void notify_tagged_ex(const char *title, const char *subtitle, const char *body, const char *actions, int pid, int token, u32 flags);
int  notify_remove(int pid, int token);   /* token 0 = todas do pid; devolve quantas saíram */
void desk_event_enqueue(int pid, int token, int action, const char *text);   /* deskbridge.c */
void desktop_open_menu(int index);
void desktop_close_menus(void);
bool desktop_menu_open(void);
void desktop_show_about(void);
void desktop_shutdown_dialog(int kind); /* 0 desligar, 1 reiniciar */
void desktop_request_restart(void);    /* reinicia sem perguntar (fim da instalação pelo assistente) */
void desktop_toggle_spotlight(void);
void desktop_spotlight_query(const char *q);
void desktop_toggle_control_center(void);
void desktop_toggle_launcher(void);
void desktop_request_sleep(void);      /* repouso (acpi_sleep) no laço seguinte, depois de o menu ou o alerta sumirem */
int  desktop_glass_rects(rect_t *out, int max); /* regiões de vidro sobrepostas (já com a margem de leitura) */
surface_t *desktop_wallpaper_blur(void);        /* papel de parede inteiro desfocado */
rect_t dock_icon_rect(app_t *a);
rect_t dock_window_rect(window_t *w);           /* destino do gênio: a miniatura da janela no Dock */
void dock_set_badge(app_t *a, int n);           /* selo vermelho com número (0 remove) */
void dock_set_badge_label(app_t *a, const char *label); /* texto; vazio ou "0" remove */
void dock_request_attention(app_t *a);          /* o ícone pula até o app ficar ativo */
void compat_gui_status_open(int pid, unsigned id);          /* GEV_STATUS: o clique abriu o item */
void compat_gui_status_pick(int pid, unsigned id, unsigned action); /* GEV_MENU com a ação do item */
void desktop_status_note(int pid, unsigned id);             /* o pacote do item mudou; redesenha a faixa */
void desktop_tile_popover(window_t *w, int bx, int by); /* menu do botão verde (bx,by = centro do botão na tela) */
bool desktop_tile_popover_open(void);
extern int g_wallpaper_style;
extern bool g_dock_magnify;
extern bool g_dock_autohide;
extern int g_dock_size;

/* registro de apps */
void   apps_register_all(void);
int    apps_count(void);
app_t *apps_get(int i);
app_t *apps_find(const char *exec);
app_t *apps_shortcut_for(app_t *proxy);   /* atalho de /Aplicativos dono das janelas de um processo */
void   app_launch(app_t *a);
void   app_quit(app_t *a);
void   app_force_quit(app_t *a);   /* SIGKILL no processo macOS; apps do kernel seguem o encerrar normal */

/* ícones desenhados vetorialmente */
surface_t *icon_for(app_t *a, int size);
void       icon_forget(app_t *a);          /* descarta os ícones guardados do app (o ícone mudou) */
bool tahoe_icon(const char *exec, surface_t *s, int x, int y, int size);   /* ícone do sistema no estilo Tahoe */
void icon_folder(surface_t *s, int x, int y, int size, u32 tint);
void icon_document(surface_t *s, int x, int y, int size, const char *ext);
void icon_disk(surface_t *s, int x, int y, int size);
void icon_trash(surface_t *s, int x, int y, int size, bool full);
void glyph_mos_logo(surface_t *s, float cx, float cy, float r, u32 c, u32 bg);
void glyph_wifi(surface_t *s, int x, int y, int sz, u32 c, int bars);
void glyph_ethernet(surface_t *s, int x, int y, int sz, u32 c);
void glyph_bluetooth(surface_t *s, int x, int y, int sz, u32 c);
void glyph_speaker(surface_t *s, int x, int y, int sz, u32 c, int level);
void glyph_search(surface_t *s, int x, int y, int sz, u32 c);
void glyph_list(surface_t *s, int x, int y, int sz, u32 c);
void glyph_chevron(surface_t *s, int x, int y, int sz, u32 c, int dir); /* 0 dir,1 esq,2 baixo,3 cima */
void glyph_plus(surface_t *s, int x, int y, int sz, u32 c);
void glyph_reload(surface_t *s, int x, int y, int sz, u32 c);
void glyph_check(surface_t *s, int x, int y, int sz, u32 c);
void glyph_gear(surface_t *s, float cx, float cy, float r, u32 c, u32 hole);
void glyph_grid(surface_t *s, int x, int y, int sz, u32 c);
void glyph_house(surface_t *s, int x, int y, int sz, u32 c);
void glyph_clock(surface_t *s, int x, int y, int sz, u32 c);

/* ============================================================ widgets */
#define UI_ID (__LINE__)
void ui_begin(ui_t *u, surface_t *s);
bool ui_button(ui_t *u, int id, rect_t r, const char *label, bool primary);
bool ui_button_icon(ui_t *u, int id, rect_t r, void (*glyph)(surface_t *, int, int, int, u32), bool enabled);
bool ui_toolbar_button(ui_t *u, int id, rect_t r, const char *label, bool enabled);
bool ui_checkbox(ui_t *u, int id, int x, int y, const char *label, bool *v);
bool ui_radio(ui_t *u, int id, int x, int y, const char *label, bool on);
bool ui_switch(ui_t *u, int id, int x, int y, bool *v);
/* switch em qualquer tamanho (h = altura do trilho, largura 2,25 h); pressionado vira lente de vidro */
bool ui_switch_ex(ui_t *u, int id, int x, int y, int h, bool *v, bool enabled);
/* ------------------------------------------------------------ UI kit: componentes adicionais */
void   ui_tooltip(ui_t *u, int id, rect_t r, const char *text);           /* dica após ~700 ms sobre r */
rect_t ui_popover_frame(ui_t *u, rect_t anchor, int w, int h);           /* painel com seta ancorado */
int    ui_tabview(ui_t *u, int id, rect_t r, const char **labels, int n, int sel); /* painel + abas na borda */
bool   ui_table_header(ui_t *u, int id, rect_t r, const char **cols, const int *xs, int ncols, int *sort_col, bool *asc);
bool   ui_outline_row(ui_t *u, int id, rect_t r, int depth, bool expandable, bool *open, const char *label,
                      void (*icon)(surface_t *, int, int, int, u32), bool selected);
bool   ui_calendar(ui_t *u, int id, rect_t r, int *y, int *m, int *d); /* mês com navegação ‹ › */
bool   ui_date_field(ui_t *u, int id, rect_t r, int *y, int *m, int *d); /* abre o calendário num popover */
bool   ui_color_well(ui_t *u, int id, rect_t r, u32 *color);              /* abre uma paleta num popover */
bool   ui_token_field(ui_t *u, int id, rect_t r, char tokens[][24], int *n, int max, char *buf, int cap);
rect_t ui_sheet(ui_t *u, int w, int h, int top);                         /* folha modal; termine com ui_sheet_end */
void   ui_sheet_end(ui_t *u);

/* animação de widget: devolve o valor atual, que se aproxima de target em ~dur_ms (pede repintura até chegar) */
float ui_anim(ui_t *u, int id, float target, float dur_ms);
/* pré-visualização em galerias: força o estado visual de switch/checkbox (-1 = real) */
extern int ui_force_state, ui_force_key;
/* checkbox com estado 0 desmarcado, 1 marcado, 2 misto (–) e opção de desativado */
bool ui_checkbox_ex(ui_t *u, int id, int x, int y, const char *label, int *state, bool enabled);
bool ui_slider(ui_t *u, int id, rect_t r, float *v, float lo, float hi);
int  ui_segmented(ui_t *u, int id, rect_t r, const char **labels, int n, int sel);
bool ui_textfield(ui_t *u, int id, rect_t r, char *buf, int cap, const char *placeholder);
/* área de transferência do sistema (⌘C/⌘X/⌘V entre apps) */
void clipboard_set(const char *t, int n);   /* n < 0: até o fim da string */
const char *clipboard_get(void);
bool ui_searchfield(ui_t *u, int id, rect_t r, char *buf, int cap);
int  ui_popup(ui_t *u, int id, rect_t r, const char **items, int n, int sel);
void ui_progress(ui_t *u, rect_t r, float v);
/* barra de progresso em cápsula: v em 0..1, ou v < 0 para indeterminado (faixa animada);
 * tinted = azul (ativo), senão cinza (janela inativa / pausado) */
void ui_progress_bar(ui_t *u, rect_t r, float v, bool tinted);
/* progresso circular de diâmetro d: anel fino (d >= 28) ou "pizza" grossa (d < 28) */
void ui_progress_ring(ui_t *u, int cx, int cy, int d, float v, bool tinted);
void ui_spinner(ui_t *u, int cx, int cy, int r);
void ui_label(ui_t *u, int x, int y, const char *t, int weight, float size, u32 color);
void ui_label_center(ui_t *u, rect_t r, const char *t, int weight, float size, u32 color);
void ui_separator(ui_t *u, int x, int y, int w);
void ui_box(ui_t *u, rect_t r, const char *title);
bool ui_list_row(ui_t *u, int id, rect_t r, bool selected, bool alt);
int  ui_scroll(ui_t *u, int id, rect_t view, int content_h, int *offset);
bool ui_sidebar_item(ui_t *u, int id, rect_t r, const char *label, bool selected, void (*icon)(surface_t *, int, int, int, u32));
bool ui_hit(ui_t *u, rect_t r);
bool ui_clicked(ui_t *u, int id, rect_t r);
void ui_focus_ring(ui_t *u, rect_t r, float radius);
void ui_disclosure(ui_t *u, int x, int y, bool open);
void ui_sidebar_header(ui_t *u, rect_t r, const char *label); /* r.h = altura da faixa do título */
/* título (e subtítulo opcional) alinhado à esquerda na barra de ferramentas unificada; y = topo da linha */
void ui_title(ui_t *u, int x, int y, int h, int maxw, const char *title, const char *subtitle);
/* grupo em cápsula da barra de ferramentas (fundo branco com contorno e sombra suave) */
void ui_tool_group(ui_t *u, rect_t r);

/* ------------------------------------------------------------ UI kit: botões com estilo */
typedef void (*glyph_fn)(surface_t *, int, int, int, u32);
enum {
    BTN_GRAY,          /* cinza (padrão) */
    BTN_TINTED,        /* fundo de destaque translúcido, texto na cor de destaque */
    BTN_TINTED_RED,    /* idem, destrutivo */
    BTN_FILLED,        /* preenchido com a cor de destaque (ação principal) */
    BTN_FILLED_RED,    /* preenchido vermelho (ação destrutiva) */
    BTN_PLAIN,         /* sem fundo, só texto na cor de destaque */
    BTN_SUBTLE,        /* fundo de destaque bem claro (botões com ícone, ex.: Favoritar) */
    BTN_GRAY_ACCENT,   /* fundo cinza, texto/ícone na cor de destaque */
    BTN_PLAIN_GRAY,    /* sem fundo, texto secundário (cinza) */
    BTN_STYLE_MASK = 0xFF,
    BTN_SHOW_PRESSED = 0x100,  /* força a aparência pressionada (galerias/documentação) */
    BTN_CAPSULE = 0x200,       /* cantos totalmente arredondados */
    BTN_DEFAULT = 0x400,       /* botão principal: responde a Enter */
};
/* estilo: BTN_* (pode combinar com BTN_SHOW_PRESSED/BTN_CAPSULE); icon opcional à esquerda do rótulo.
 * Em janelas que não estão em foco, os estilos coloridos viram cinza (como no macOS). */
bool ui_button_style(ui_t *u, int id, rect_t r, const char *label, int style, bool enabled, glyph_fn icon);
/* botão circular só com ícone (ex.: seletor ⌃⌄), diâmetro d */
bool ui_circle_button(ui_t *u, int id, int cx, int cy, int d, glyph_fn icon, bool enabled, bool show_pressed);
bool ui_disclosure_button(ui_t *u, int id, int cx, int cy, int d, bool open, bool enabled, bool show_pressed); /* kit: 16/20/24 quadrado, 28/36 círculo */
bool ui_image_well(ui_t *u, int id, rect_t r, bool enabled); /* kit: Image Wells, raio 3, preenchimento quinário */
/* combo box: campo de texto editável + botão de lista embutido; devolve true se o valor mudou pela lista */
bool ui_combobox(ui_t *u, int id, rect_t r, char *buf, int cap, const char **items, int n, bool enabled);
/* desenho puro de um botão estilizado (para superfícies fora de janelas: diálogos do sistema).
 * state: 0 normal, 1 pressionado, 2 desativado */
void ui_draw_button(surface_t *s, rect_t r, const char *label, int style, int state, bool key);

/* ------------------------------------------------------------ UI kit: formulários (inspetor) */
void   ui_group_box(ui_t *u, rect_t r);   /* painel arredondado que agrupa linhas */
/* linha i de um grupo: desenha o rótulo à esquerda e o separador; devolve a área do controle (à direita) */
rect_t ui_form_row(ui_t *u, rect_t group, int i, int row_h, int nrows, const char *label);
enum { DETAIL_NONE, DETAIL_DISCLOSURE, DETAIL_INFO, DETAIL_MENU };
/* valor secundário alinhado à direita, com acessório opcional (›, ⓘ, …); devolve true no clique */
bool ui_detail(ui_t *u, int id, rect_t row, const char *value, int accessory);
/* botão pop-up compacto: rótulo + círculo ⌃⌄ alinhados à direita da linha */
int  ui_popup_inline(ui_t *u, int id, rect_t row, const char **items, int n, int sel);
/* stepper: campo numérico com setas ▲▼ à direita (r inclui as setas) */
bool ui_stepper(ui_t *u, int id, rect_t r, int *v, int lo, int hi);

/* ------------------------------------------------------------ diálogo de salvar (modal do sistema) */
/* button: 0 apagar, 1 cancelar, 2 salvar; dir = pasta escolhida em "Onde" */
typedef void (*save_cb)(int button, const char *dir, const char *name, int format, void *ctx);
void save_dialog_show(const char *title, const char *msg, const char *name, const char **formats, int nformats,
                      bool allow_delete, save_cb cb, void *ctx);
bool save_dialog_open(void);

void glyph_updown(surface_t *s, int x, int y, int sz, u32 c);
void glyph_chevron_down(surface_t *s, int x, int y, int sz, u32 c);
void glyph_heart(surface_t *s, int x, int y, int sz, u32 c);
void glyph_heart_slash(surface_t *s, int x, int y, int sz, u32 c);

/* ============================================================ motor de glifos (kernel/ui/glifos.c)
 * Um glifo é desenhado numa grade de 16 x 16 unidades escalada para sz px. As primitivas (traços, arcos,
 * contornos e preenchimentos) viram distâncias com sinal; a cobertura de cada pixel é a maior entre as
 * primitivas, menos a maior entre os furos, e o pixel recebe um blend só. Por isso as junções não somam
 * alfa, os furos são de verdade (o fundo aparece) e a espessura do traço acompanha o tamanho. */
#define GP_MAXPRIM 48
#define GP_MAXPTS  160
typedef struct { u8 kind, fill, hole; float p[6], w; short at, n; } gpath_prim_t;
typedef struct {
    surface_t *s;
    float ox, oy, k;        /* origem e escala (px por unidade) */
    u32 c;
    float w;                /* espessura do traço, em px */
    bool hole;              /* as próximas primitivas furam */
    int n, npts;
    gpath_prim_t pr[GP_MAXPRIM];
    float pts[GP_MAXPTS];
} gpath_t;
float gp_stroke_px(int sz);                                            /* espessura padrão para o tamanho */
void gp_begin(gpath_t *g, surface_t *s, float x, float y, float sz, u32 c);
void gp_weight(gpath_t *g, float mul);                                    /* multiplica a espessura padrão */
void gp_hole(gpath_t *g, bool on);
void gp_line(gpath_t *g, float x0, float y0, float x1, float y1);
void gp_path(gpath_t *g, const float *xy, int n, bool closed);            /* polilinha com junções redondas */
void gp_arc(gpath_t *g, float cx, float cy, float r, float a0, float a1); /* graus, 0 = direita, sentido horário */
void gp_circle(gpath_t *g, float cx, float cy, float r);
void gp_disc(gpath_t *g, float cx, float cy, float r);
void gp_rrect(gpath_t *g, float x, float y, float w, float h, float r);
void gp_rrect_fill(gpath_t *g, float x, float y, float w, float h, float r);
void gp_poly(gpath_t *g, const float *xy, int n);                         /* preenchido (par-ímpar) */
void gp_end(gpath_t *g);

/* glifos do UI kit (todos na grade de 16) */
void glyph_cross(surface_t *s, int x, int y, int sz, u32 c);
void glyph_cross_circle(surface_t *s, int x, int y, int sz, u32 c);    /* disco com ✕ vazado (limpar campo) */
void glyph_minus(surface_t *s, int x, int y, int sz, u32 c);
void glyph_checkmark(surface_t *s, int x, int y, int sz, u32 c);       /* ✓ encorpado (caixa de seleção) */
void glyph_info(surface_t *s, int x, int y, int sz, u32 c);
void glyph_ellipsis_circle(surface_t *s, int x, int y, int sz, u32 c);
void glyph_calendar(surface_t *s, int x, int y, int sz, u32 c);
void glyph_padlock(surface_t *s, int x, int y, int sz, u32 c);
void glyph_switches(surface_t *s, int x, int y, int sz, u32 c);        /* Central de Controle */
void glyph_moon(surface_t *s, int x, int y, int sz, u32 c);
void glyph_chevron_up(surface_t *s, int x, int y, int sz, u32 c);
void glyph_chevron_right(surface_t *s, int x, int y, int sz, u32 c);
void glyph_chevron_left(surface_t *s, int x, int y, int sz, u32 c);
void glyph_trash(surface_t *s, int x, int y, int sz, u32 c);
void glyph_share(surface_t *s, int x, int y, int sz, u32 c);
void glyph_folder(surface_t *s, int x, int y, int sz, u32 c);
void glyph_person(surface_t *s, int x, int y, int sz, u32 c);
void glyph_star(surface_t *s, int x, int y, int sz, u32 c);
void glyph_bell(surface_t *s, int x, int y, int sz, u32 c);
void glyph_pencil(surface_t *s, int x, int y, int sz, u32 c);
void glyph_play(surface_t *s, int x, int y, int sz, u32 c);
void glyph_pause(surface_t *s, int x, int y, int sz, u32 c);
void glyph_phone(surface_t *s, int x, int y, int sz, u32 c);
void glyph_eye(surface_t *s, int x, int y, int sz, u32 c);
/* seta de disclosure que gira de › (t = 0) para ⌄ (t = 1) */
void glyph_disclosure(surface_t *s, int x, int y, int sz, u32 c, float t);

/* diálogo modal simples (alerta estilo folha) */
typedef void (*alert_cb)(int button, void *ctx);
void alert_show(const char *title, const char *msg, const char **buttons, int nbuttons, alert_cb cb, void *ctx);
