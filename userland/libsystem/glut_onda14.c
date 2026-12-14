/*
 * mOS libSystem — GLUT.framework (GLUT 3.7 da Apple, GLUT_MACOSX_IMPLEMENTATION 4): janelas, laço, callbacks,
 * menus, temporizadores e consultas, sobre o AppKit e o NSOpenGL do libSystem.
 *  - glutInit tira da linha de comando as opções do GLUT (-display, -geometry, -direct, -indirect, -iconic, -gldebug,
 *    -sync), liga o NSApplication (política regular, menu do app com Sair) e, num bundle .app, muda o diretório atual
 *    para Contents/Resources, como o GLUT do macOS;
 *  - cada janela é um NSWindow com uma view de classe GLUTView (subclasse do NSOpenGLView criada em tempo de execução
 *    com objc_allocateClassPair, sem gancho de init) e o pixel format montado do modo de exibição (glutInitDisplayMode
 *    ou glutInitDisplayString); subjanelas são GLUTViews dentro da view da janela-mãe;
 *  - o laço (glutMainLoop, glutCheckLoop) tira os eventos do NSApp, entrega mouse/teclado/entrada às callbacks com a
 *    janela e o contexto da janela correntes, chama reshape e display quando o tamanho muda ou há redesenho pedido,
 *    acompanha a visibilidade (glutWindowStatusFunc/glutVisibilityFunc), dispara os temporizadores e chama o idle;
 *  - menus GLUT viram NSMenu na hora do clique do botão a que estão presos, com glutMenuStatusFunc antes e depois;
 *  - ⌃clique é o botão direito e ⌥clique o do meio (a emulação padrão do GLUT do macOS);
 *  - erros e avisos com o texto do GLUT ("GLUT: Fatal Error in <prog>: ..." e saída 1; "GLUT: Warning in ...").
 * O que o macOS não tem para o GLUT dá o resultado que o GLUT dá sem o recurso: sem sobreposição (overlay), sem
 * índice de cor, sem redimensionamento de vídeo, sem spaceball, mesa de botões, tablete e joystick (as callbacks são
 * guardadas e nunca chamadas); o modo de jogo é uma janela sem moldura na tela inteira, na resolução atual.
 */
#include "foundation.h"
#include "glut_onda14.h"

extern id NSApp;
id objc_msgSend_stret(id self, SEL op, ...);
void *objc_allocateClassPair(void *super, const char *name, size_t extra);
void objc_registerClassPair(void *cls);
void *objc_getClass(const char *name);
BOOL class_addMethod(void *cls, SEL name, IMP imp, const char *types);
id objc_retain(id o);
void objc_release(id o);
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *p);
void *dlsym(void *h, const char *name);
void exit(int code);
int chdir(const char *p);
double CFAbsoluteTimeGetCurrent(void);
u32 CGMainDisplayID(void);
const u8 *gluErrorString(GLenum e);
int cx_fdprintf(int fd, const char *fmt, ...);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);

typedef struct { double x, y; } p2_t;
typedef struct { double w, h; } s2_t;
typedef struct { p2_t o; s2_t s; } r4_t;
s2_t CGDisplayScreenSize(u32 display);
int CGWarpMouseCursorPosition(p2_t p);
#define MSGR(T, obj, sel) ((T (*)(id, SEL))objc_msgSend_stret)((id)(obj), sel_registerName(sel))
#define MSGR1(T, obj, sel, a) ((T (*)(id, SEL, __typeof__(a)))objc_msgSend_stret)((id)(obj), sel_registerName(sel), a)

/* ---- constantes do glut.h */
enum {
    GLUT_RGB = 0, GLUT_INDEX = 1, GLUT_DOUBLE = 2, GLUT_ACCUM = 4, GLUT_ALPHA = 8, GLUT_DEPTH = 16, GLUT_STENCIL = 32,
    GLUT_MULTISAMPLE = 128, GLUT_STEREO = 256, GLUT_LUMINANCE = 512, GLUT_NO_RECOVERY = 1024, GLUT_3_2_CORE_PROFILE = 2048,
};
enum { GLUT_LEFT_BUTTON = 0, GLUT_MIDDLE_BUTTON = 1, GLUT_RIGHT_BUTTON = 2, GLUT_DOWN = 0, GLUT_UP = 1 };
enum { GLUT_LEFT = 0, GLUT_ENTERED = 1, GLUT_MENU_NOT_IN_USE = 0, GLUT_MENU_IN_USE = 1, GLUT_NOT_VISIBLE = 0, GLUT_VISIBLE = 1 };
enum { GLUT_HIDDEN = 0, GLUT_FULLY_RETAINED = 1, GLUT_PARTIALLY_RETAINED = 2, GLUT_FULLY_COVERED = 3 };
enum { GLUT_NORMAL = 0, GLUT_OVERLAY = 1 };
enum { GLUT_ACTIVE_SHIFT = 1, GLUT_ACTIVE_CTRL = 2, GLUT_ACTIVE_ALT = 4 };
enum { GLUT_KEY_REPEAT_OFF = 0, GLUT_KEY_REPEAT_ON = 1, GLUT_KEY_REPEAT_DEFAULT = 2 };
enum {
    GLUT_KEY_F1 = 1, GLUT_KEY_LEFT = 100, GLUT_KEY_UP = 101, GLUT_KEY_RIGHT = 102, GLUT_KEY_DOWN = 103,
    GLUT_KEY_PAGE_UP = 104, GLUT_KEY_PAGE_DOWN = 105, GLUT_KEY_HOME = 106, GLUT_KEY_END = 107, GLUT_KEY_INSERT = 108,
};
enum { GLUT_CURSOR_RIGHT_ARROW = 0, GLUT_CURSOR_INHERIT = 100, GLUT_CURSOR_NONE = 101, GLUT_CURSOR_FULL_CROSSHAIR = 102 };

/* NSOpenGLPFA* */
enum {
    PFA_DOUBLE = 5, PFA_STEREO = 6, PFA_COLOR = 8, PFA_ALPHA = 11, PFA_DEPTH = 12, PFA_STENCIL = 13, PFA_ACCUM = 14,
    PFA_SAMPLE_BUFFERS = 55, PFA_SAMPLES = 56, PFA_MULTISAMPLE = 59, PFA_NO_RECOVERY = 72, PFA_PROFILE = 99,
};
#define NSGL_PROFILE_3_2_CORE 0x3200

/* ---- estado */
typedef struct gmenu {
    int id;
    void (*cb)(int);
    void *fcb;
    int n, cap;
    struct gitem { char *rotulo; int valor, sub; } *it;
} gmenu_t;

typedef struct gwin {
    int id;
    struct gwin *pai;
    id janela, view, ctx, pf, delegado;
    u32 modo;
    int x, y, w, h;                 /* último tamanho entregue ao reshape */
    int redesenhar, reformatar, dano;
    int estado_vis;                 /* -1 = ainda não entregue */
    int dentro, botoes, botao_de[3];
    int ignora_repeticao, cursor, cursor_oculto, cheia;
    int menu[3];
    void (*display)(void), (*reshape)(int, int), (*keyboard)(unsigned char, int, int), (*keyboard_up)(unsigned char, int, int);
    void (*mouse)(int, int, int, int), (*motion)(int, int), (*passive)(int, int), (*entry)(int), (*visibility)(int);
    void (*status)(int), (*special)(int, int, int), (*special_up)(int, int, int), (*wmclose)(void), (*overlay_display)(void);
    void (*sb_motion)(int, int, int), (*sb_rotate)(int, int, int), (*sb_button)(int, int), (*buttonbox)(int, int);
    void (*dials)(int, int), (*tablet_motion)(int, int), (*tablet_button)(int, int, int, int);
    void (*joystick)(unsigned int, int, int, int);
    int joy_intervalo;
    void *fcb[21], *fcb_overlay;
} gwin_t;

typedef struct gtimer { double quando; void (*fn)(int); int valor; struct gtimer *prox; } gtimer_t;

static int g_iniciado;
static const char *g_prog = "(unamed)";
static double g_t0;
static gwin_t **g_jan;
static int g_njan;
static gwin_t *g_cur;
static gmenu_t **g_menus;
static int g_nmenus;
static gmenu_t *g_menu_cur;
static int g_ini_x = -1, g_ini_y = -1, g_ini_w = 300, g_ini_h = 300;
static u32 g_modo = GLUT_RGB;                 /* GLUT_RGB | GLUT_SINGLE */
static int g_ds_profund, g_ds_amostras, g_ds_ativo;      /* glutInitDisplayString: mínimos pedidos */
static int g_iconico;
static void (*g_idle)(void);
static void (*g_menu_status)(int, int, int);
static void (*g_menu_state)(int);
static void *g_fcb_timer, *g_fcb_idle, *g_fcb_menu_status, *g_fcb_menu_state;
static gtimer_t *g_timers;
static int g_mods = -1;                 /* só vale dentro das callbacks de entrada */
static int g_repeticao = GLUT_KEY_REPEAT_DEFAULT;
static int g_nivel_menu;
static gwin_t *g_jogo;
static int g_jogo_w, g_jogo_h, g_jogo_bpp, g_jogo_hz;
static void *g_cls_view, *g_cls_alvo, *g_cls_deleg;
static id g_alvo;

/* ---- mensagens do GLUT */
static void __attribute__((noreturn)) fatal(const char *fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    cx_fdprintf(2, "GLUT: Fatal Error in %s: %s\n", g_prog, b);
    exit(1);
    for (;;) {}
}
static void aviso(const char *fmt, ...) {
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    cx_fdprintf(2, "GLUT: Warning in %s: %s\n", g_prog, b);
}

/* ---- objc */
static id cls(const char *n) { return (id)objc_getClass(n); }
static int responde(id o, const char *sel) { return o && cx_responds(object_getClass(o), sel_registerName(sel)); }
static void se_responde0(id o, const char *sel) { if (responde(o, sel)) MSG0(void, o, sel); }

static double agora(void) { return CFAbsoluteTimeGetCurrent(); }

/* ---- janelas: busca e corrente */
static gwin_t *janela_id(int id) { return id >= 1 && id <= g_njan ? g_jan[id - 1] : 0; }
static gwin_t *janela_da_view(id v) {
    for (int i = 0; i < g_njan; i++) if (g_jan[i] && g_jan[i]->view == v) return g_jan[i];
    return 0;
}
static gwin_t *janela_da_nsjanela(id w) {
    for (int i = 0; i < g_njan; i++) if (g_jan[i] && !g_jan[i]->pai && g_jan[i]->janela == w) return g_jan[i];
    return 0;
}
static void tornar_corrente(gwin_t *w) {
    g_cur = w;
    if (w && w->ctx) MSG0(void, w->ctx, "makeCurrentContext");
}
static gwin_t *corrente(const char *quem) {
    if (!g_cur) aviso("%s: no current window.", quem);
    return g_cur;
}
static id nsjanela(const gwin_t *w) {
    while (w && w->pai) w = w->pai;
    return w ? w->janela : 0;
}
static r4_t tela(void) {
    id s = MSG0(id, cls("NSScreen"), "mainScreen");
    r4_t r = {{0, 0}, {1024, 768}};
    if (s) r = MSGR(r4_t, s, "frame");
    return r;
}
static s2_t tamanho_view(const gwin_t *w) {
    r4_t b = MSGR(r4_t, w->view, "bounds");
    return b.s;
}

/* ---- pixel format pelo modo */
static id pixel_format(u32 modo) {
    u32 a[40];
    int n = 0;
    if (modo & GLUT_DOUBLE) a[n++] = PFA_DOUBLE;
    if (modo & GLUT_STEREO) a[n++] = PFA_STEREO;
    a[n++] = PFA_COLOR; a[n++] = 24;
    if (modo & GLUT_ALPHA) { a[n++] = PFA_ALPHA; a[n++] = 8; }
    if (modo & GLUT_DEPTH) { a[n++] = PFA_DEPTH; a[n++] = (u32)(g_ds_ativo && g_ds_profund > 0 ? g_ds_profund : 24); }
    if (modo & GLUT_STENCIL) { a[n++] = PFA_STENCIL; a[n++] = 8; }
    if (modo & GLUT_ACCUM) { a[n++] = PFA_ACCUM; a[n++] = (modo & GLUT_ALPHA) ? 64 : 48; }
    if (modo & GLUT_MULTISAMPLE) {
        a[n++] = PFA_MULTISAMPLE;
        a[n++] = PFA_SAMPLE_BUFFERS; a[n++] = 1;
        a[n++] = PFA_SAMPLES; a[n++] = (u32)(g_ds_ativo && g_ds_amostras > 0 ? g_ds_amostras : 4);
    }
    if (modo & GLUT_NO_RECOVERY) a[n++] = PFA_NO_RECOVERY;
    if (modo & GLUT_3_2_CORE_PROFILE) { a[n++] = PFA_PROFILE; a[n++] = NSGL_PROFILE_3_2_CORE; }
    a[n] = 0;
    id k = cls("NSOpenGLPixelFormat");
    return k ? MSG(id, MSG0(id, k, "alloc"), "initWithAttributes:", (const u32 *)a) : 0;
}
static int pf_valor(const gwin_t *w, int attr) {
    int v = 0;
    if (w && w->pf) MSG(void, w->pf, "getValues:forAttribute:forVirtualScreen:", &v, (u32)attr, (int)0);
    return v;
}

/* ---- coordenadas: do evento para a view, origem no alto à esquerda */
static void pos_evento(gwin_t *w, id ev, int *x, int *y) {
    p2_t l = ((p2_t (*)(id, SEL))objc_msgSend)(ev, sel_registerName("locationInWindow"));
    p2_t p = ((p2_t (*)(id, SEL, p2_t, id))objc_msgSend)(w->view, sel_registerName("convertPoint:fromView:"), l, (id)0);
    s2_t z = tamanho_view(w);
    *x = (int)floor(p.x);
    *y = (int)floor(z.h - p.y);
}
static int mods_de(id ev) {
    u64 f = MSG0(u64, ev, "modifierFlags");
    int m = 0;
    if (f & (1ULL << 17)) m |= GLUT_ACTIVE_SHIFT;
    if (f & (1ULL << 18)) m |= GLUT_ACTIVE_CTRL;
    if (f & (1ULL << 19)) m |= GLUT_ACTIVE_ALT;
    return m;
}

/* ================================================================ menus */
static gmenu_t *menu_id(int id) { return id >= 1 && id <= g_nmenus ? g_menus[id - 1] : 0; }
int glutCreateMenu(void (*func)(int)) {
    gmenu_t *m = calloc(1, sizeof *m);
    if (!m) fatal("out of memory.");
    gmenu_t **t = realloc(g_menus, (size_t)(g_nmenus + 1) * sizeof *t);
    if (!t) fatal("out of memory.");
    g_menus = t;
    int id = 0;
    for (int i = 0; i < g_nmenus; i++) if (!g_menus[i]) { id = i + 1; break; }
    if (!id) { g_menus[g_nmenus++] = 0; id = g_nmenus; }
    m->id = id;
    m->cb = func;
    g_menus[id - 1] = m;
    g_menu_cur = m;
    return id;
}
void glutDestroyMenu(int menu) {
    gmenu_t *m = menu_id(menu);
    if (!m) { aviso("glutDestroyMenu attempted on bogus menu."); return; }
    for (int i = 0; i < g_njan; i++)
        if (g_jan[i]) for (int b = 0; b < 3; b++) if (g_jan[i]->menu[b] == menu) g_jan[i]->menu[b] = 0;
    for (int i = 0; i < m->n; i++) free(m->it[i].rotulo);
    free(m->it);
    if (g_menu_cur == m) g_menu_cur = 0;
    g_menus[menu - 1] = 0;
    free(m);
}
int glutGetMenu(void) { return g_menu_cur ? g_menu_cur->id : 0; }
void glutSetMenu(int menu) {
    gmenu_t *m = menu_id(menu);
    if (!m) { aviso("glutSetMenu attempted on bogus menu."); return; }
    g_menu_cur = m;
}
static gmenu_t *menu_corrente(const char *quem) {
    if (!g_menu_cur) aviso("%s: no current menu.", quem);
    return g_menu_cur;
}
static void menu_por(gmenu_t *m, int pos, const char *rotulo, int valor, int sub) {
    if (pos < 0) {
        if (m->n == m->cap) {
            int c = m->cap ? m->cap * 2 : 8;
            struct gitem *t = realloc(m->it, (size_t)c * sizeof *t);
            if (!t) fatal("out of memory.");
            m->it = t; m->cap = c;
        }
        pos = m->n++;
    } else free(m->it[pos].rotulo);
    m->it[pos].rotulo = strdup(rotulo ? rotulo : "");
    m->it[pos].valor = valor;
    m->it[pos].sub = sub;
}
void glutAddMenuEntry(const char *label, int value) {
    gmenu_t *m = menu_corrente("glutAddMenuEntry");
    if (m) menu_por(m, -1, label, value, 0);
}
void glutAddSubMenu(const char *label, int submenu) {
    gmenu_t *m = menu_corrente("glutAddSubMenu");
    if (!m) return;
    if (!menu_id(submenu)) { aviso("glutAddSubMenu: bogus submenu."); return; }
    menu_por(m, -1, label, 0, submenu);
}
void glutChangeToMenuEntry(int item, const char *label, int value) {
    gmenu_t *m = menu_corrente("glutChangeToMenuEntry");
    if (!m) return;
    if (item < 1 || item > m->n) { aviso("Current menu has no %d item.", item); return; }
    menu_por(m, item - 1, label, value, 0);
}
void glutChangeToSubMenu(int item, const char *label, int submenu) {
    gmenu_t *m = menu_corrente("glutChangeToSubMenu");
    if (!m) return;
    if (item < 1 || item > m->n) { aviso("Current menu has no %d item.", item); return; }
    if (!menu_id(submenu)) { aviso("glutChangeToSubMenu: bogus submenu."); return; }
    menu_por(m, item - 1, label, 0, submenu);
}
void glutRemoveMenuItem(int item) {
    gmenu_t *m = menu_corrente("glutRemoveMenuItem");
    if (!m) return;
    if (item < 1 || item > m->n) { aviso("Current menu has no %d item.", item); return; }
    free(m->it[item - 1].rotulo);
    memmove(&m->it[item - 1], &m->it[item], (size_t)(m->n - item) * sizeof *m->it);
    m->n--;
}
void glutAttachMenu(int button) {
    gwin_t *w = corrente("glutAttachMenu");
    gmenu_t *m = menu_corrente("glutAttachMenu");
    if (w && m && button >= 0 && button < 3) w->menu[button] = m->id;
}
void glutDetachMenu(int button) {
    gwin_t *w = corrente("glutDetachMenu");
    if (w && button >= 0 && button < 3) w->menu[button] = 0;
}

/* tabela das escolhas do menu aberto: o tag do NSMenuItem é o índice */
static struct { int menu, valor; } *g_esc;
static int g_nesc, g_capesc;
static gwin_t *g_menu_janela;
static id montar_nsmenu(gmenu_t *m, int prof) {
    id menu = MSG(id, MSG0(id, cls("NSMenu"), "alloc"), "initWithTitle:", cx_str(""));
    if (!menu) return 0;
    if (responde(menu, "setAutoenablesItems:")) MSG(void, menu, "setAutoenablesItems:", (BOOL)NO);
    for (int i = 0; i < m->n; i++) {
        struct gitem *it = &m->it[i];
        gmenu_t *sub = it->sub ? menu_id(it->sub) : 0;
        id item = MSG(id, MSG0(id, cls("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:",
                      cx_str(it->rotulo), sub ? (SEL)0 : sel_registerName("glutEscolha:"), cx_str(""));
        if (!item) continue;
        if (sub && prof < 16) {
            id sm = montar_nsmenu(sub, prof + 1);
            if (sm) { MSG(void, item, "setSubmenu:", sm); objc_release(sm); }
        } else if (!sub) {
            if (g_nesc == g_capesc) {
                int c = g_capesc ? g_capesc * 2 : 32;
                void *t = realloc(g_esc, (size_t)c * sizeof *g_esc);
                if (!t) { objc_release(item); continue; }
                g_esc = t; g_capesc = c;
            }
            g_esc[g_nesc].menu = m->id;
            g_esc[g_nesc].valor = it->valor;
            MSG(void, item, "setTarget:", g_alvo);
            MSG(void, item, "setTag:", (i64)g_nesc);
            g_nesc++;
        }
        MSG(void, menu, "addItem:", item);
        objc_release(item);
    }
    return menu;
}
static void menu_estado(gwin_t *w, int em_uso, int x, int y) {
    if (!g_menu_status && !g_menu_state) return;
    tornar_corrente(w);
    if (g_menu_status) g_menu_status(em_uso, x, y);
    else g_menu_state(em_uso);
}
static void abrir_menu(gwin_t *w, int mid, id ev) {
    gmenu_t *m = menu_id(mid);
    if (!m || g_nivel_menu) return;
    int x, y;
    pos_evento(w, ev, &x, &y);
    g_nivel_menu = 1;
    g_nesc = 0;
    g_menu_janela = w;
    gmenu_t *antes = g_menu_cur;
    g_menu_cur = m;
    menu_estado(w, GLUT_MENU_IN_USE, x, y);
    id nm = montar_nsmenu(m, 0);
    if (nm) {
        MSG(void, cls("NSMenu"), "popUpContextMenu:withEvent:forView:", nm, ev, w->view);
        objc_release(nm);
    }
    menu_estado(w, GLUT_MENU_NOT_IN_USE, x, y);
    if (g_menu_cur == m) g_menu_cur = antes ? antes : m;
    g_nivel_menu = 0;
}
static void alvo_escolha(id self, SEL c, id item) {
    (void)self; (void)c;
    i64 i = MSG0(i64, item, "tag");
    if (i < 0 || i >= g_nesc) return;
    gmenu_t *m = menu_id(g_esc[i].menu);
    if (!m) return;
    g_menu_cur = m;
    if (g_menu_janela) tornar_corrente(g_menu_janela);
    if (m->cb) m->cb(g_esc[i].valor);
}

/* ================================================================ a view: eventos */
static void entregar_mouse(gwin_t *w, id ev, int botao, int estado) {
    int x, y;
    pos_evento(w, ev, &x, &y);
    tornar_corrente(w);
    if (!w->mouse) return;
    g_mods = mods_de(ev);
    w->mouse(botao, estado, x, y);
    g_mods = -1;
}
static void apertou(id self, id ev, int botao) {
    gwin_t *w = janela_da_view(self);
    if (!w) return;
    int fisico = botao;
    if (botao == GLUT_LEFT_BUTTON) {                 /* emulação do GLUT do macOS */
        int m = mods_de(ev);
        if (m & GLUT_ACTIVE_CTRL) botao = GLUT_RIGHT_BUTTON;
        else if (m & GLUT_ACTIVE_ALT) botao = GLUT_MIDDLE_BUTTON;
    }
    if (w->menu[botao]) { abrir_menu(w, w->menu[botao], ev); return; }
    w->botao_de[fisico] = botao;
    w->botoes |= 1 << fisico;
    entregar_mouse(w, ev, botao, GLUT_DOWN);
}
static void soltou(id self, id ev, int fisico) {
    gwin_t *w = janela_da_view(self);
    if (!w) return;
    if (!(w->botoes & (1 << fisico))) {              /* o botão direito chega como mouseUp: no mOS */
        int achou = -1;
        for (int b = 0; b < 3; b++) if (w->botoes & (1 << b)) { achou = b; break; }
        if (achou < 0) return;
        fisico = achou;
    }
    w->botoes &= ~(1 << fisico);
    entregar_mouse(w, ev, w->botao_de[fisico], GLUT_UP);
}
static void v_down(id s, SEL c, id e) { (void)c; apertou(s, e, GLUT_LEFT_BUTTON); }
static void v_up(id s, SEL c, id e) { (void)c; soltou(s, e, GLUT_LEFT_BUTTON); }
static void v_rdown(id s, SEL c, id e) { (void)c; apertou(s, e, GLUT_RIGHT_BUTTON); }
static void v_rup(id s, SEL c, id e) { (void)c; soltou(s, e, GLUT_RIGHT_BUTTON); }
static void v_odown(id s, SEL c, id e) { (void)c; apertou(s, e, GLUT_MIDDLE_BUTTON); }
static void v_oup(id s, SEL c, id e) { (void)c; soltou(s, e, GLUT_MIDDLE_BUTTON); }
static void aplicar_cursor(gwin_t *w);
static void moveu(id self, id ev, int arrastando) {
    gwin_t *w = janela_da_view(self);
    if (!w) return;
    int x, y;
    pos_evento(w, ev, &x, &y);
    tornar_corrente(w);
    if (arrastando || w->botoes) { if (w->motion) w->motion(x, y); }
    else {
        if (!w->dentro) { w->dentro = 1; aplicar_cursor(w); if (w->entry) w->entry(GLUT_ENTERED); }
        if (w->passive) w->passive(x, y);
    }
}
static void v_drag(id s, SEL c, id e) { (void)c; moveu(s, e, 1); }
static void v_move(id s, SEL c, id e) { (void)c; moveu(s, e, 0); }
static void v_entrou(id s, SEL c, id e) {
    (void)c; (void)e;
    gwin_t *w = janela_da_view(s);
    if (!w || w->dentro) return;
    w->dentro = 1;
    aplicar_cursor(w);
    tornar_corrente(w);
    if (w->entry) w->entry(GLUT_ENTERED);
}
static void v_saiu(id s, SEL c, id e) {
    (void)c; (void)e;
    gwin_t *w = janela_da_view(s);
    if (!w || !w->dentro) return;
    w->dentro = 0;
    if (w->cursor_oculto) { MSG0(void, cls("NSCursor"), "unhide"); w->cursor_oculto = 0; }
    tornar_corrente(w);
    if (w->entry) w->entry(GLUT_LEFT);
}
/* teclas de função do NSEvent → GLUT_KEY_* (0 = tecla comum) */
static int tecla_especial(u16 ch) {
    if (ch >= 0xF704 && ch <= 0xF70F) return GLUT_KEY_F1 + (ch - 0xF704);
    switch (ch) {
    case 0xF700: return GLUT_KEY_UP;
    case 0xF701: return GLUT_KEY_DOWN;
    case 0xF702: return GLUT_KEY_LEFT;
    case 0xF703: return GLUT_KEY_RIGHT;
    case 0xF727: return GLUT_KEY_INSERT;
    case 0xF729: return GLUT_KEY_HOME;
    case 0xF72B: return GLUT_KEY_END;
    case 0xF72C: return GLUT_KEY_PAGE_UP;
    case 0xF72D: return GLUT_KEY_PAGE_DOWN;
    }
    return 0;
}
static void tecla(id self, id ev, int solta) {
    gwin_t *w = janela_da_view(self);
    if (!w) return;
    BOOL rep = responde(ev, "isARepeat") ? MSG0(BOOL, ev, "isARepeat") : NO;
    if (rep && (w->ignora_repeticao || g_repeticao == GLUT_KEY_REPEAT_OFF)) return;
    id cs = MSG0(id, ev, "characters"), ci = responde(ev, "charactersIgnoringModifiers") ? MSG0(id, ev, "charactersIgnoringModifiers") : cs;
    if (!cs || !MSG0(u64, cs, "length")) return;
    u16 c = MSG(u16, cs, "characterAtIndex:", (u64)0), c0 = ci && MSG0(u64, ci, "length") ? MSG(u16, ci, "characterAtIndex:", (u64)0) : c;
    int x = 0, y = 0;
    /* a posição do mouse na hora da tecla */
    id win = nsjanela(w);
    if (win && responde(win, "mouseLocationOutsideOfEventStream")) {
        p2_t l = ((p2_t (*)(id, SEL))objc_msgSend)(win, sel_registerName("mouseLocationOutsideOfEventStream"));
        p2_t p = ((p2_t (*)(id, SEL, p2_t, id))objc_msgSend)(w->view, sel_registerName("convertPoint:fromView:"), l, (id)0);
        x = (int)floor(p.x); y = (int)floor(tamanho_view(w).h - p.y);
    }
    tornar_corrente(w);
    g_mods = mods_de(ev);
    int esp = tecla_especial(c0);
    if (esp) {
        void (*f)(int, int, int) = solta ? w->special_up : w->special;
        if (f) f(esp, x, y);
    } else if (c0 == 0xF728) {                         /* apagar para a frente: DEL */
        void (*f)(unsigned char, int, int) = solta ? w->keyboard_up : w->keyboard;
        if (f) f(127, x, y);
    } else if (c < 0x100) {
        void (*f)(unsigned char, int, int) = solta ? w->keyboard_up : w->keyboard;
        if (f) f((unsigned char)c, x, y);
    }
    g_mods = -1;
}
static void v_key(id s, SEL c, id e) { (void)c; tecla(s, e, 0); }
static void v_keyup(id s, SEL c, id e) { (void)c; tecla(s, e, 1); }
static void v_flags(id s, SEL c, id e) { (void)s; (void)c; (void)e; }
static BOOL v_sim(id s, SEL c) { (void)s; (void)c; return YES; }
static BOOL v_nao(id s, SEL c) { (void)s; (void)c; return NO; }
/* dano: o AppKit pediu desenho; o GLUT entrega como display no laço */
static void v_draw(id s, SEL c, r4_t r) {
    (void)c; (void)r;
    gwin_t *w = janela_da_view(s);
    if (w) { w->redesenhar = 1; w->dano = 1; }
}
static void v_reshape(id s, SEL c) {
    (void)c;
    gwin_t *w = janela_da_view(s);
    if (w) { if (w->ctx) MSG0(void, w->ctx, "update"); w->reformatar = 1; }
}
/* delegado do NSWindow: fechar pelo gerenciador de janelas */
static void destruir(gwin_t *w);
static BOOL d_fechar(id s, SEL c, id win) {
    (void)s; (void)c;
    gwin_t *w = janela_da_nsjanela(win);
    if (!w) return YES;
    if (w->wmclose) {
        tornar_corrente(w);
        w->wmclose();
        if (janela_da_nsjanela(win) == w) destruir(w);
        return NO;
    }
    exit(0);
    return NO;
}
static void classes(void) {
    if (g_cls_view) return;
    void *gl = objc_getClass("NSOpenGLView"), *ob = objc_getClass("NSObject");
    if (!gl || !ob) fatal("OpenGL is not available.");
    void *v = objc_getClass("GLUTView");
    if (!v && (v = objc_allocateClassPair(gl, "GLUTView", 0))) {
        static const struct { const char *sel; void *imp; const char *t; } m[] = {
            {"mouseDown:", (void *)v_down, "v@:@"}, {"mouseUp:", (void *)v_up, "v@:@"},
            {"rightMouseDown:", (void *)v_rdown, "v@:@"}, {"rightMouseUp:", (void *)v_rup, "v@:@"},
            {"otherMouseDown:", (void *)v_odown, "v@:@"}, {"otherMouseUp:", (void *)v_oup, "v@:@"},
            {"mouseDragged:", (void *)v_drag, "v@:@"}, {"rightMouseDragged:", (void *)v_drag, "v@:@"},
            {"otherMouseDragged:", (void *)v_drag, "v@:@"}, {"mouseMoved:", (void *)v_move, "v@:@"},
            {"mouseEntered:", (void *)v_entrou, "v@:@"}, {"mouseExited:", (void *)v_saiu, "v@:@"},
            {"keyDown:", (void *)v_key, "v@:@"}, {"keyUp:", (void *)v_keyup, "v@:@"},
            {"flagsChanged:", (void *)v_flags, "v@:@"}, {"acceptsFirstResponder", (void *)v_sim, "c@:"},
            {"isOpaque", (void *)v_sim, "c@:"}, {"isFlipped", (void *)v_nao, "c@:"},
            {"drawRect:", (void *)v_draw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}"}, {"reshape", (void *)v_reshape, "v@:"},
        };
        for (unsigned i = 0; i < sizeof m / sizeof *m; i++) class_addMethod(v, sel_registerName(m[i].sel), (IMP)m[i].imp, m[i].t);
        objc_registerClassPair(v);
    }
    void *a = objc_getClass("GLUTMenuTarget");
    if (!a && (a = objc_allocateClassPair(ob, "GLUTMenuTarget", 0))) {
        class_addMethod(a, sel_registerName("glutEscolha:"), (IMP)alvo_escolha, "v@:@");
        objc_registerClassPair(a);
    }
    void *d = objc_getClass("GLUTWindowDelegate");
    if (!d && (d = objc_allocateClassPair(ob, "GLUTWindowDelegate", 0))) {
        class_addMethod(d, sel_registerName("windowShouldClose:"), (IMP)d_fechar, "c@:@");
        objc_registerClassPair(d);
    }
    g_cls_view = v; g_cls_alvo = a; g_cls_deleg = d;
    if (!g_alvo && a) g_alvo = MSG0(id, MSG0(id, (id)a, "alloc"), "init");
}

/* ================================================================ inicialização */
static void menu_do_app(void) {
    if (!NSApp || !responde(NSApp, "setMainMenu:")) return;
    if (responde(NSApp, "mainMenu") && MSG0(id, NSApp, "mainMenu")) return;
    id barra = MSG(id, MSG0(id, cls("NSMenu"), "alloc"), "initWithTitle:", cx_str(""));
    id app = MSG(id, MSG0(id, cls("NSMenu"), "alloc"), "initWithTitle:", cx_str(""));
    id raiz = MSG(id, MSG0(id, cls("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:", cx_str(""), (SEL)0, cx_str(""));
    const char *nome = g_prog, *b = strrchr(nome, '/');
    if (b) nome = b + 1;
    char t[256];
    snprintf(t, sizeof t, "Quit %s", nome);
    id sair = MSG(id, MSG0(id, cls("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:", cx_str(t),
                  sel_registerName("terminate:"), cx_str("q"));
    if (!barra || !app || !raiz || !sair) return;
    MSG(void, app, "addItem:", sair);
    MSG(void, raiz, "setSubmenu:", app);
    MSG(void, barra, "addItem:", raiz);
    MSG(void, NSApp, "setMainMenu:", barra);
    objc_release(sair); objc_release(raiz); objc_release(app); objc_release(barra);
}
static void dir_do_bundle(void) {
    id b = MSG0(id, cls("NSBundle"), "mainBundle");
    if (!b) return;
    id bp = MSG0(id, b, "bundlePath"), rp = MSG0(id, b, "resourcePath");
    const char *p = bp ? cx_cstr(bp) : 0, *r = rp ? cx_cstr(rp) : 0;
    if (!p || !r || !*r) return;
    size_t n = strlen(p);
    if (n >= 4 && !strcmp(p + n - 4, ".app")) chdir(r);
}
static void iniciar_app(void) {
    id k = cls("NSApplication");
    if (k) MSG0(id, k, "sharedApplication");
    if (NSApp && responde(NSApp, "setActivationPolicy:")) MSG(void, NSApp, "setActivationPolicy:", (i64)0);
    menu_do_app();
    se_responde0(NSApp, "finishLaunching");
    dir_do_bundle();
    classes();
}
/* -geometry WxH+X+Y (cada parte opcional) */
static void geometria(const char *s) {
    char *e;
    if (*s != '+' && *s != '-') {
        long w = strtol(s, &e, 10);
        if (e != s && w > 0) g_ini_w = (int)w;
        s = e;
        if (*s == 'x' || *s == 'X') {
            s++;
            long h = strtol(s, &e, 10);
            if (e != s && h > 0) g_ini_h = (int)h;
            s = e;
        }
    }
    if (*s == '+' || *s == '-') {
        long x = strtol(s, &e, 10);
        if (e != s) { g_ini_x = (int)x; s = e; }
        if (*s == '+' || *s == '-') { long y = strtol(s, &e, 10); if (e != s) g_ini_y = (int)y; }
    }
}
void glutInit(int *argcp, char **argv) {
    if (g_iniciado) fatal("illegal glutInit reinitialization attempt");
    g_iniciado = 1;
    g_t0 = agora();
    if (argv && argcp && *argcp > 0 && argv[0]) g_prog = argv[0];
    if (argcp && argv) {
        int n = *argcp, o = 1;
        for (int i = 1; i < n; i++) {
            const char *a = argv[i];
            if (!strcmp(a, "-display")) {
                if (++i >= n) fatal("follow -display option with X display name.");
            } else if (!strcmp(a, "-geometry")) {
                if (++i >= n) fatal("follow -geometry option with geometry parameter.");
                geometria(argv[i]);
            } else if (!strcmp(a, "-direct") || !strcmp(a, "-indirect") || !strcmp(a, "-gldebug") || !strcmp(a, "-sync")) {
                /* sem efeito no macOS: o contexto é sempre direto e não há servidor X */
            } else if (!strcmp(a, "-iconic")) {
                g_iconico = 1;
            } else argv[o++] = argv[i];
        }
        if (o < n) argv[o] = 0;
        *argcp = o;
    }
    iniciar_app();
}
static void garantir_init(void) {
    if (g_iniciado) return;
    int argc = 0;
    glutInit(&argc, 0);
}
void glutInitDisplayMode(unsigned int mode) { g_modo = mode; g_ds_ativo = 0; }
void glutInitWindowPosition(int x, int y) { g_ini_x = x; g_ini_y = y; }
void glutInitWindowSize(int width, int height) { g_ini_w = width; g_ini_h = height; }
/* glutInitDisplayString: palavras "nome[op valor]" separadas por espaço; o modo sai das capacidades pedidas */
void glutInitDisplayString(const char *string) {
    u32 modo = 0;
    int profund = 0, amostras = 0;
    if (!string) { g_ds_ativo = 0; return; }
    const char *p = string;
    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char w[64];
        int n = 0;
        while (p[n] && p[n] != ' ' && p[n] != '\t' && n < 63) { w[n] = p[n]; n++; }
        w[n] = 0;
        p += n;
        while (*p && *p != ' ' && *p != '\t') p++;
        int k = 0;
        while (w[k] && ((w[k] >= 'a' && w[k] <= 'z') || (w[k] >= '0' && w[k] <= '9' && k > 0))) k++;
        char nome[64];
        memcpy(nome, w, (size_t)k);
        nome[k] = 0;
        const char *op = w + k;
        while (*op && (*op == '=' || *op == '!' || *op == '<' || *op == '>' || *op == '~')) op++;
        int val = *op ? atoi(op) : -1;
        if (!strcmp(nome, "rgba") || !strcmp(nome, "rgb")) modo |= GLUT_RGB;
        else if (!strcmp(nome, "index")) modo |= GLUT_INDEX;
        else if (!strcmp(nome, "luminance")) modo |= GLUT_LUMINANCE;
        else if (!strcmp(nome, "double")) modo |= GLUT_DOUBLE;
        else if (!strcmp(nome, "single")) modo &= ~(u32)GLUT_DOUBLE;
        else if (!strcmp(nome, "alpha")) modo |= GLUT_ALPHA;
        else if (!strcmp(nome, "depth")) { modo |= GLUT_DEPTH; if (val > 0) profund = val; }
        else if (!strcmp(nome, "stencil")) modo |= GLUT_STENCIL;
        else if (!strcmp(nome, "acc")) modo |= GLUT_ACCUM;
        else if (!strcmp(nome, "acca")) modo |= GLUT_ACCUM | GLUT_ALPHA;
        else if (!strcmp(nome, "samples")) { modo |= GLUT_MULTISAMPLE; if (val > 0) amostras = val; }
        else if (!strcmp(nome, "stereo")) modo |= GLUT_STEREO;
        else if (!strcmp(nome, "red") || !strcmp(nome, "green") || !strcmp(nome, "blue") || !strcmp(nome, "buffer") ||
                 !strcmp(nome, "conformant") || !strcmp(nome, "num") || !strcmp(nome, "slow") || !strcmp(nome, "xvisual") ||
                 !strncmp(nome, "x", 1) || !strcmp(nome, "win32pfd")) {
            /* critérios de escolha do visual X/Win32: o renderizador do macOS atende com o formato padrão */
        } else aviso("Unrecognized display string word: %s (ignoring)", w);
    }
    g_modo = modo;
    g_ds_profund = profund;
    g_ds_amostras = amostras;
    g_ds_ativo = 1;
}

/* ================================================================ criação e destruição */
static gwin_t *nova_janela(void) {
    gwin_t *w = calloc(1, sizeof *w);
    if (!w) fatal("out of memory.");
    int id = 0;
    for (int i = 0; i < g_njan; i++) if (!g_jan[i]) { id = i + 1; break; }
    if (!id) {
        gwin_t **t = realloc(g_jan, (size_t)(g_njan + 1) * sizeof *t);
        if (!t) fatal("out of memory.");
        g_jan = t;
        g_jan[g_njan++] = 0;
        id = g_njan;
    }
    w->id = id;
    w->estado_vis = -1;
    w->cursor = GLUT_CURSOR_INHERIT;
    g_jan[id - 1] = w;
    return w;
}
static void preparar_view(gwin_t *w, r4_t quadro) {
    classes();
    if (g_modo & (GLUT_INDEX | GLUT_LUMINANCE)) fatal("visual with necessary capabilities not found.");
    w->modo = g_modo;
    w->pf = pixel_format(g_modo);
    if (!w->pf) fatal("pixel format with necessary capabilities not found.");
    w->view = MSG(id, MSG0(id, (id)g_cls_view, "alloc"), "initWithFrame:pixelFormat:", quadro, w->pf);
    if (!w->view) fatal("unable to create OpenGL view.");
    w->ctx = MSG0(id, w->view, "openGLContext");
    if (!w->ctx) fatal("unable to create OpenGL rendering context.");
    w->reformatar = 1;
    w->redesenhar = 1;
}
static r4_t quadro_conteudo(int x, int y, int ww, int hh) {
    r4_t t = tela();
    r4_t r = {{t.o.x + x, t.o.y + t.s.h - y - hh}, {ww, hh}};
    return r;
}
int glutCreateWindow(const char *title) {
    garantir_init();
    gwin_t *w = nova_janela();
    int ww = g_ini_w > 0 ? g_ini_w : 300, hh = g_ini_h > 0 ? g_ini_h : 300;
    int posicionada = g_ini_x >= 0 && g_ini_y >= 0;
    r4_t cr = quadro_conteudo(posicionada ? g_ini_x : 0, posicionada ? g_ini_y : 0, ww, hh);
    w->janela = MSG(id, MSG0(id, cls("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:", cr,
                    (u64)(1 | 2 | 4 | 8), (u64)2, (BOOL)NO);
    if (!w->janela) fatal("unable to create window.");
    r4_t q = {{0, 0}, {ww, hh}};
    preparar_view(w, q);
    MSG(void, w->janela, "setContentView:", w->view);
    if (responde(w->janela, "setReleasedWhenClosed:")) MSG(void, w->janela, "setReleasedWhenClosed:", (BOOL)NO);
    MSG(void, w->janela, "setTitle:", cx_str(title ? title : ""));
    if (g_cls_deleg) { w->delegado = MSG0(id, MSG0(id, (id)g_cls_deleg, "alloc"), "init"); MSG(void, w->janela, "setDelegate:", w->delegado); }
    if (responde(w->janela, "setAcceptsMouseMovedEvents:")) MSG(void, w->janela, "setAcceptsMouseMovedEvents:", (BOOL)YES);
    if (!posicionada) {
        static p2_t cascata;
        static int primeira = 1;
        if (primeira) { se_responde0(w->janela, "center"); primeira = 0; }
        if (responde(w->janela, "cascadeTopLeftFromPoint:"))
            cascata = ((p2_t (*)(id, SEL, p2_t))objc_msgSend)(w->janela, sel_registerName("cascadeTopLeftFromPoint:"), cascata);
    }
    MSG(void, w->janela, "makeKeyAndOrderFront:", (id)0);
    MSG(void, w->janela, "makeFirstResponder:", w->view);
    if (g_iconico) se_responde0(w->janela, "miniaturize:");
    tornar_corrente(w);
    return w->id;
}
int glutCreateSubWindow(int win, int x, int y, int width, int height) {
    garantir_init();
    gwin_t *pai = janela_id(win);
    if (!pai) fatal("glutCreateSubWindow: bogus window %d", win);
    gwin_t *w = nova_janela();
    w->pai = pai;
    s2_t zp = tamanho_view(pai);
    r4_t q = {{x, zp.h - y - height}, {width, height}};
    preparar_view(w, q);
    MSG(void, pai->view, "addSubview:", w->view);
    w->x = x; w->y = y;
    tornar_corrente(w);
    return w->id;
}
static void destruir(gwin_t *w) {
    for (int i = 0; i < g_njan; i++) if (g_jan[i] && g_jan[i]->pai == w) destruir(g_jan[i]);
    if (w->cursor_oculto) MSG0(void, cls("NSCursor"), "unhide");
    if (g_cur == w) { g_cur = 0; MSG0(void, cls("NSOpenGLContext"), "clearCurrentContext"); }
    if (g_jogo == w) g_jogo = 0;
    if (w->ctx) se_responde0(w->ctx, "clearDrawable");
    if (w->pai) MSG0(void, w->view, "removeFromSuperview");
    else if (w->janela) {
        MSG(void, w->janela, "setDelegate:", (id)0);
        MSG(void, w->janela, "orderOut:", (id)0);
        MSG0(void, w->janela, "close");
        objc_release(w->janela);
    }
    if (w->view) objc_release(w->view);
    if (w->pf) objc_release(w->pf);
    if (w->delegado) objc_release(w->delegado);
    g_jan[w->id - 1] = 0;
    free(w);
}
void glutDestroyWindow(int win) {
    gwin_t *w = janela_id(win);
    if (!w) { aviso("glutDestroyWindow attempted on bogus window."); return; }
    destruir(w);
}
int glutGetWindow(void) { return g_cur ? g_cur->id : 0; }
void glutSetWindow(int win) {
    gwin_t *w = janela_id(win);
    if (!w) { aviso("glutSetWindow attempted on bogus window."); return; }
    tornar_corrente(w);
}
void glutSetWindowTitle(const char *title) {
    gwin_t *w = corrente("glutSetWindowTitle");
    if (w && !w->pai) MSG(void, w->janela, "setTitle:", cx_str(title ? title : ""));
}
void glutSetIconTitle(const char *title) {
    gwin_t *w = corrente("glutSetIconTitle");
    if (w && !w->pai && responde(w->janela, "setMiniwindowTitle:")) MSG(void, w->janela, "setMiniwindowTitle:", cx_str(title ? title : ""));
}
static void sair_da_tela_cheia(gwin_t *w) {
    if (!w->cheia) return;
    w->cheia = 0;
    if (responde(w->janela, "setStyleMask:")) MSG(void, w->janela, "setStyleMask:", (u64)(1 | 2 | 4 | 8));
}
void glutPositionWindow(int x, int y) {
    gwin_t *w = corrente("glutPositionWindow");
    if (!w) return;
    if (w->pai) {
        s2_t zp = tamanho_view(w->pai), z = tamanho_view(w);
        p2_t o = {x, zp.h - y - z.h};
        MSG(void, w->view, "setFrameOrigin:", o);
        w->x = x; w->y = y;
        return;
    }
    sair_da_tela_cheia(w);
    r4_t t = tela();
    p2_t tl = {t.o.x + x, t.o.y + t.s.h - y};
    /* o GLUT posiciona a área de desenho: soma a barra de título */
    r4_t f = MSGR(r4_t, w->janela, "frame"), c = MSGR1(r4_t, w->janela, "contentRectForFrameRect:", f);
    tl.y += (f.o.y + f.s.h) - (c.o.y + c.s.h);
    MSG(void, w->janela, "setFrameTopLeftPoint:", tl);
}
void glutReshapeWindow(int width, int height) {
    gwin_t *w = corrente("glutReshapeWindow");
    if (!w) return;
    if (width <= 0 || height <= 0) { aviso("glutReshapeWindow: non-positive width or height not allowed"); return; }
    s2_t z = {width, height};
    if (w->pai) {
        s2_t zp = tamanho_view(w->pai);
        MSG(void, w->view, "setFrameSize:", z);
        p2_t o = {w->x, zp.h - w->y - height};
        MSG(void, w->view, "setFrameOrigin:", o);
    } else {
        sair_da_tela_cheia(w);
        r4_t f = MSGR(r4_t, w->janela, "frame");
        double topo = f.o.y + f.s.h;
        MSG(void, w->janela, "setContentSize:", z);
        f = MSGR(r4_t, w->janela, "frame");
        p2_t tl = {f.o.x, topo};                      /* mantém o canto de cima no lugar, como no X */
        MSG(void, w->janela, "setFrameTopLeftPoint:", tl);
    }
    w->reformatar = 1;
}
void glutFullScreen(void) {
    gwin_t *w = corrente("glutFullScreen");
    if (!w) return;
    if (w->pai) { aviso("glutFullScreen: cannot be applied to a subwindow."); return; }
    r4_t t = tela();
    if (responde(w->janela, "setStyleMask:")) MSG(void, w->janela, "setStyleMask:", (u64)0);
    MSG(void, w->janela, "setFrame:display:", t, (BOOL)YES);
    w->cheia = 1;
    w->reformatar = 1;
}
void glutPopWindow(void) {
    gwin_t *w = corrente("glutPopWindow");
    if (!w) return;
    if (w->pai) {                                  /* subjanela: vai para cima das irmãs */
        id pv = w->pai->view;
        objc_retain(w->view);
        MSG0(void, w->view, "removeFromSuperview");
        MSG(void, pv, "addSubview:", w->view);
        objc_release(w->view);
    } else MSG(void, w->janela, "orderFront:", (id)0);
}
void glutPushWindow(void) {
    gwin_t *w = corrente("glutPushWindow");
    if (!w) return;
    if (w->pai) {
        id pv = w->pai->view;
        objc_retain(w->view);
        MSG0(void, w->view, "removeFromSuperview");
        if (responde(pv, "addSubview:positioned:relativeTo:")) MSG(void, pv, "addSubview:positioned:relativeTo:", w->view, (i64)-1, (id)0);
        else MSG(void, pv, "addSubview:", w->view);
        objc_release(w->view);
    } else if (responde(w->janela, "orderBack:")) MSG(void, w->janela, "orderBack:", (id)0);
    else if (responde(w->janela, "orderWindow:relativeTo:")) MSG(void, w->janela, "orderWindow:relativeTo:", (i64)-1, (i64)0);
}
void glutShowWindow(void) {
    gwin_t *w = corrente("glutShowWindow");
    if (!w) return;
    if (w->pai) MSG(void, w->view, "setHidden:", (BOOL)NO);
    else {
        if (responde(w->janela, "isMiniaturized") && MSG0(BOOL, w->janela, "isMiniaturized")) se_responde0(w->janela, "deminiaturize:");
        MSG(void, w->janela, "makeKeyAndOrderFront:", (id)0);
    }
}
void glutHideWindow(void) {
    gwin_t *w = corrente("glutHideWindow");
    if (!w) return;
    if (w->pai) MSG(void, w->view, "setHidden:", (BOOL)YES);
    else MSG(void, w->janela, "orderOut:", (id)0);
}
void glutIconifyWindow(void) {
    gwin_t *w = corrente("glutIconifyWindow");
    if (!w) return;
    if (w->pai) { aviso("glutIconifyWindow: cannot be applied to a subwindow."); return; }
    if (responde(w->janela, "miniaturize:")) MSG(void, w->janela, "miniaturize:", (id)0);
}
void glutPostRedisplay(void) { gwin_t *w = corrente("glutPostRedisplay"); if (w) w->redesenhar = 1; }
void glutPostWindowRedisplay(int win) {
    gwin_t *w = janela_id(win);
    if (!w) { aviso("glutPostWindowRedisplay attempted on bogus window."); return; }
    w->redesenhar = 1;
}
void glutSwapBuffers(void) {
    gwin_t *w = corrente("glutSwapBuffers");
    if (w && w->ctx) MSG0(void, w->ctx, "flushBuffer");
}

/* ---- cursor */
static id ns_cursor(int c) {
    const char *s;
    switch (c) {
    case 2: s = "pointingHandCursor"; break;                   /* GLUT_CURSOR_INFO */
    case 3: s = "operationNotAllowedCursor"; break;            /* DESTROY */
    case 6: case 9: case 16: case 17: case 18: case 19: case GLUT_CURSOR_FULL_CROSSHAIR: s = "crosshairCursor"; break;
    case 8: s = "IBeamCursor"; break;                          /* TEXT */
    case 10: s = "resizeUpDownCursor"; break;
    case 11: s = "resizeLeftRightCursor"; break;
    case 12: s = "resizeUpCursor"; break;
    case 13: s = "resizeDownCursor"; break;
    case 14: s = "resizeLeftCursor"; break;
    case 15: s = "resizeRightCursor"; break;
    default: s = "arrowCursor"; break;                         /* setas, ajuda, ciclo, espera */
    }
    id k = cls("NSCursor");
    if (!k) return 0;
    if (!cx_responds(object_getClass(k), sel_registerName(s))) s = "arrowCursor";
    return MSG0(id, k, s);
}
static void aplicar_cursor(gwin_t *w) {
    int c = w->cursor;
    for (gwin_t *p = w; c == GLUT_CURSOR_INHERIT && p; p = p->pai) c = p->cursor;
    if (c == GLUT_CURSOR_INHERIT) c = GLUT_CURSOR_RIGHT_ARROW;
    if (c == GLUT_CURSOR_NONE) {
        if (!w->cursor_oculto) { MSG0(void, cls("NSCursor"), "hide"); w->cursor_oculto = 1; }
        return;
    }
    if (w->cursor_oculto) { MSG0(void, cls("NSCursor"), "unhide"); w->cursor_oculto = 0; }
    id k = ns_cursor(c);
    if (k) MSG0(void, k, "set");
}
void glutSetCursor(int cursor) {
    gwin_t *w = corrente("glutSetCursor");
    if (!w) return;
    w->cursor = cursor;
    if (w->dentro) aplicar_cursor(w);
}
void glutWarpPointer(int x, int y) {
    gwin_t *w = corrente("glutWarpPointer");
    if (!w) return;
    s2_t z = tamanho_view(w);
    p2_t pv = {x, z.h - y};
    p2_t pj = ((p2_t (*)(id, SEL, p2_t, id))objc_msgSend)(w->view, sel_registerName("convertPoint:toView:"), pv, (id)0);
    id win = nsjanela(w);
    r4_t f = MSGR(r4_t, win, "frame"), t = tela();
    /* coordenadas globais do CoreGraphics: origem no alto à esquerda da tela principal */
    p2_t g = {f.o.x + pj.x, t.s.h - (f.o.y + pj.y)};
    CGWarpMouseCursorPosition(g);
}

/* ================================================================ callbacks */
#define CB(nome, campo, tipo)                                       \
    void nome(tipo func) {                                          \
        gwin_t *w = corrente(#nome);                                \
        if (w) w->campo = func;                                     \
    }
void glutDisplayFunc(void (*func)(void)) {
    if (!func) fatal("glutDisplayFunc: NULL display callback not allowed in GLUT 3.0; update your code.");
    gwin_t *w = corrente("glutDisplayFunc");
    if (w) w->display = func;
}
typedef void (*cb_ii)(int, int);
typedef void (*cb_iii)(int, int, int);
typedef void (*cb_iiii)(int, int, int, int);
typedef void (*cb_kii)(unsigned char, int, int);
typedef void (*cb_i)(int);
typedef void (*cb_v)(void);
CB(glutReshapeFunc, reshape, cb_ii)
CB(glutKeyboardFunc, keyboard, cb_kii)
CB(glutKeyboardUpFunc, keyboard_up, cb_kii)
CB(glutMouseFunc, mouse, cb_iiii)
CB(glutMotionFunc, motion, cb_ii)
CB(glutPassiveMotionFunc, passive, cb_ii)
CB(glutEntryFunc, entry, cb_i)
CB(glutSpecialFunc, special, cb_iii)
CB(glutSpecialUpFunc, special_up, cb_iii)
CB(glutWMCloseFunc, wmclose, cb_v)
CB(glutOverlayDisplayFunc, overlay_display, cb_v)
CB(glutSpaceballMotionFunc, sb_motion, cb_iii)
CB(glutSpaceballRotateFunc, sb_rotate, cb_iii)
CB(glutSpaceballButtonFunc, sb_button, cb_ii)
CB(glutButtonBoxFunc, buttonbox, cb_ii)
CB(glutDialsFunc, dials, cb_ii)
CB(glutTabletMotionFunc, tablet_motion, cb_ii)
CB(glutTabletButtonFunc, tablet_button, cb_iiii)
void glutWindowStatusFunc(void (*func)(int state)) {
    gwin_t *w = corrente("glutWindowStatusFunc");
    if (!w) return;
    w->status = func;
    w->visibility = 0;
    w->estado_vis = -1;                              /* entrega o estado atual na próxima volta */
}
/* glutVisibilityFunc é a de estado com VISIBLE/NOT_VISIBLE */
void glutVisibilityFunc(void (*func)(int state)) {
    gwin_t *w = corrente("glutVisibilityFunc");
    if (!w) return;
    w->visibility = func;
    w->status = 0;
    w->estado_vis = -1;
}
void glutJoystickFunc(void (*func)(unsigned int buttonMask, int x, int y, int z), int pollInterval) {
    gwin_t *w = corrente("glutJoystickFunc");
    if (!w) return;
    w->joystick = func;
    w->joy_intervalo = pollInterval;
}
/* sem joystick no sistema: não há estado para entregar */
void glutForceJoystickFunc(void) { (void)corrente("glutForceJoystickFunc"); }
void glutIdleFunc(void (*func)(void)) { g_idle = func; }
void glutMenuStatusFunc(void (*func)(int status, int x, int y)) { g_menu_status = func; g_menu_state = 0; }
void glutMenuStateFunc(void (*func)(int state)) { g_menu_state = func; g_menu_status = 0; }
void glutTimerFunc(unsigned int millis, void (*func)(int value), int value) {
    if (!func) return;
    gtimer_t *t = malloc(sizeof *t);
    if (!t) fatal("out of memory.");
    t->quando = agora() + millis / 1000.0;
    t->fn = func;
    t->valor = value;
    gtimer_t **p = &g_timers;                        /* em ordem de disparo; empate vai depois (ordem de registro) */
    while (*p && (*p)->quando <= t->quando) p = &(*p)->prox;
    t->prox = *p;
    *p = t;
}
void glutIgnoreKeyRepeat(int ignore) { gwin_t *w = corrente("glutIgnoreKeyRepeat"); if (w) w->ignora_repeticao = ignore != 0; }
void glutSetKeyRepeat(int repeatMode) {
    if (repeatMode != GLUT_KEY_REPEAT_OFF && repeatMode != GLUT_KEY_REPEAT_ON && repeatMode != GLUT_KEY_REPEAT_DEFAULT) {
        aviso("glutSetKeyRepeat: Invalid repeat mode: %d", repeatMode);
        return;
    }
    g_repeticao = repeatMode;
}

/* interface f90 (glutf90.h): ponteiros das callbacks Fortran, guardados por janela */
void *__glutGetFCB(int which) {
    switch (which) {
    case 102: return g_fcb_timer;
    case 101: return g_menu_cur ? g_menu_cur->fcb : 0;
    case 103: return g_fcb_idle;
    case 104: return g_fcb_menu_state;
    case 105: return g_fcb_menu_status;
    }
    if (!g_cur) return 0;
    if (which == 100) return g_cur->fcb_overlay;
    return which >= 0 && which <= 20 ? g_cur->fcb[which] : 0;
}
void __glutSetFCB(int which, void *func) {
    switch (which) {
    case 102: g_fcb_timer = func; return;
    case 101: if (g_menu_cur) g_menu_cur->fcb = func; return;
    case 103: g_fcb_idle = func; return;
    case 104: g_fcb_menu_state = func; return;
    case 105: g_fcb_menu_status = func; return;
    }
    if (!g_cur) return;
    if (which == 100) g_cur->fcb_overlay = func;
    else if (which >= 0 && which <= 20) g_cur->fcb[which] = func;
}

/* ================================================================ o laço */
static void reformatar(gwin_t *w) {
    s2_t z = tamanho_view(w);
    int ww = (int)z.w, hh = (int)z.h;
    if (!w->reformatar && ww == w->w && hh == w->h) return;
    w->reformatar = 0;
    w->w = ww; w->h = hh;
    tornar_corrente(w);
    if (w->ctx) MSG0(void, w->ctx, "update");
    if (w->reshape) w->reshape(ww, hh);
    else glViewport(0, 0, ww, hh);
    w->redesenhar = 1;
}
static int visivel(gwin_t *w) {
    for (gwin_t *p = w; p; p = p->pai) {
        if (p->pai) { if (responde(p->view, "isHidden") && MSG0(BOOL, p->view, "isHidden")) return 0; continue; }
        if (!MSG0(BOOL, p->janela, "isVisible")) return 0;
        if (responde(p->janela, "isMiniaturized") && MSG0(BOOL, p->janela, "isMiniaturized")) return 0;
    }
    return 1;
}
static void acompanhar(gwin_t *w) {
    int v = visivel(w);
    int est = v ? GLUT_FULLY_RETAINED : GLUT_HIDDEN;
    if (est == w->estado_vis) return;
    w->estado_vis = est;
    if (w->status) { tornar_corrente(w); w->status(est); }
    else if (w->visibility) { tornar_corrente(w); w->visibility(v ? GLUT_VISIBLE : GLUT_NOT_VISIBLE); }
    if (v) w->redesenhar = 1;
}
static void desenhar(gwin_t *w) {
    if (!w->redesenhar || w->estado_vis == GLUT_HIDDEN) return;
    w->redesenhar = 0;
    if (!w->display) fatal("redisplay needed for window %d, but no display callback.", w->id);
    tornar_corrente(w);
    w->display();
    w->dano = 0;
    /* janela de buffer simples: o que foi desenhado vai para a tela no fim do display */
    if (!(w->modo & GLUT_DOUBLE) && w->ctx) MSG0(void, w->ctx, "flushBuffer");
}
static void disparar_timers(void) {
    double t = agora();
    while (g_timers && g_timers->quando <= t) {
        gtimer_t *x = g_timers;
        g_timers = x->prox;
        void (*fn)(int) = x->fn;
        int v = x->valor;
        free(x);
        fn(v);
    }
}
static int ha_pendencia(void) {
    for (int i = 0; i < g_njan; i++) {
        gwin_t *w = g_jan[i];
        if (w && (w->redesenhar || w->reformatar)) return 1;
    }
    return 0;
}
static void uma_volta(int bloquear) {
    void *pool = objc_autoreleasePoolPush();
    double espera = 0;
    if (bloquear && !g_idle && !ha_pendencia()) {
        espera = 0.05;                               /* acorda para a visibilidade e o tamanho */
        if (g_timers) { double d = g_timers->quando - agora(); if (d < espera) espera = d > 0 ? d : 0; }
    }
    id data = MSG(id, cls("NSDate"), "dateWithTimeIntervalSinceNow:", espera);
    id modo = cx_str("kCFRunLoopDefaultMode");
    int eventos = 0;
    for (int i = 0; i < 64; i++) {
        id ev = MSG(id, NSApp, "nextEventMatchingMask:untilDate:inMode:dequeue:", (u64)~0ULL, data, modo, (BOOL)YES);
        if (!ev) break;
        MSG(void, NSApp, "sendEvent:", ev);
        eventos++;
        data = MSG0(id, cls("NSDate"), "distantPast");
    }
    for (int i = 0; i < g_njan; i++) if (g_jan[i]) acompanhar(g_jan[i]);
    for (int i = 0; i < g_njan; i++) if (g_jan[i] && g_jan[i]->estado_vis != GLUT_HIDDEN) reformatar(g_jan[i]);
    disparar_timers();
    for (int i = 0; i < g_njan; i++) if (g_jan[i]) desenhar(g_jan[i]);
    if (g_idle && !eventos) g_idle();
    objc_autoreleasePoolPop(pool);
}
void glutMainLoop(void) {
    garantir_init();
    int n = 0;
    for (int i = 0; i < g_njan; i++) if (g_jan[i]) n++;
    if (!n) fatal("glutMainLoop called with no windows created.");
    se_responde0(NSApp, "activateIgnoringOtherApps:");
    for (;;) uma_volta(1);
}
void glutCheckLoop(void) {
    garantir_init();
    uma_volta(0);
}

/* ================================================================ consultas */
static int tamanho_mm(int px, int largura) {
    s2_t mm = CGDisplayScreenSize(CGMainDisplayID());
    double v = largura ? mm.w : mm.h;
    if (v > 0) return (int)(v + 0.5);
    return (int)(px * 25.4 / 72 + 0.5);              /* sem o tamanho físico: 72 pontos por polegada */
}
static int modo_possivel(u32 modo) {
    if (modo & (GLUT_INDEX | GLUT_LUMINANCE)) return 0;
    id pf = pixel_format(modo);
    if (!pf) return 0;
    objc_release(pf);
    return 1;
}
int glutGet(GLenum type) {
    gwin_t *w = g_cur;
    switch (type) {
    case 100: case 101: {                              /* GLUT_WINDOW_X/Y */
        if (!w) return 0;
        if (w->pai) {
            r4_t f = MSGR(r4_t, w->view, "frame");
            s2_t zp = tamanho_view(w->pai);
            return type == 100 ? (int)f.o.x : (int)(zp.h - f.o.y - f.s.h);
        }
        r4_t f = MSGR(r4_t, w->janela, "frame"), c = MSGR1(r4_t, w->janela, "contentRectForFrameRect:", f), t = tela();
        return type == 100 ? (int)(c.o.x - t.o.x) : (int)(t.o.y + t.s.h - (c.o.y + c.s.h));
    }
    case 102: return w ? (int)tamanho_view(w).w : 0;   /* GLUT_WINDOW_WIDTH */
    case 103: return w ? (int)tamanho_view(w).h : 0;
    case 104: {                                        /* GLUT_WINDOW_BUFFER_SIZE */
        if (!w) return 0;
        int c = pf_valor(w, PFA_COLOR), a = pf_valor(w, PFA_ALPHA);
        return (c >= 32 ? 24 : c) + a;
    }
    case 105: return pf_valor(w, PFA_STENCIL);
    case 106: return pf_valor(w, PFA_DEPTH);
    case 107: case 108: case 109: { int c = pf_valor(w, PFA_COLOR); return w ? (c >= 24 ? 8 : c / 3) : 0; }
    case 110: return pf_valor(w, PFA_ALPHA);
    case 111: case 112: case 113: case 114: {
        int a = pf_valor(w, PFA_ACCUM);
        if (type == 114) return (w && (w->modo & GLUT_ALPHA)) ? a / 4 : 0;
        return (w && (w->modo & GLUT_ALPHA)) ? a / 4 : a / 3;
    }
    case 115: return pf_valor(w, PFA_DOUBLE) ? 1 : (w && (w->modo & GLUT_DOUBLE) ? 1 : 0);
    case 116: return w ? 1 : 0;                        /* GLUT_WINDOW_RGBA: o macOS só tem RGBA */
    case 117: return w && w->pai ? w->pai->id : 0;
    case 118: { int n = 0; if (w) for (int i = 0; i < g_njan; i++) if (g_jan[i] && g_jan[i]->pai == w) n++; return n; }
    case 119: return 0;                                /* GLUT_WINDOW_COLORMAP_SIZE */
    case 120: return pf_valor(w, PFA_SAMPLES);
    case 121: return pf_valor(w, PFA_STEREO) ? 1 : 0;
    case 122: return w ? w->cursor : 0;
    case 123: return 0;                                /* GLUT_WINDOW_FORMAT_ID */
    case 200: return (int)tela().s.w;
    case 201: return (int)tela().s.h;
    case 202: return tamanho_mm((int)tela().s.w, 1);
    case 203: return tamanho_mm((int)tela().s.h, 0);
    case 300: return g_menu_cur ? g_menu_cur->n : 0;   /* GLUT_MENU_NUM_ITEMS */
    case 400: return modo_possivel(g_modo);
    case 500: return g_ini_x;
    case 501: return g_ini_y;
    case 502: return g_ini_w;
    case 503: return g_ini_h;
    case 504: return (int)g_modo;
    case 700:                                          /* GLUT_ELAPSED_TIME */
        if (!g_t0) g_t0 = agora();
        return (int)((agora() - g_t0) * 1000);
    }
    aviso("glutGet(): missing enum handle %d", (int)type);
    return -1;
}
int glutDeviceGet(GLenum type) {
    switch (type) {
    case 600: return 1;                                /* GLUT_HAS_KEYBOARD */
    case 601: return 1;                                /* GLUT_HAS_MOUSE */
    case 602: case 603: case 604: return 0;            /* spaceball, mesa de botões, tablete */
    case 605: return 3;                                /* GLUT_NUM_MOUSE_BUTTONS (com a emulação de ⌃ e ⌥) */
    case 606: case 607: case 608: case 609: return 0;
    case 610: return g_cur ? g_cur->ignora_repeticao : 0;
    case 611: return g_repeticao == GLUT_KEY_REPEAT_OFF ? GLUT_KEY_REPEAT_OFF : GLUT_KEY_REPEAT_ON;
    case 612: case 613: case 614: case 615: return 0;  /* sem joystick */
    case 616: return g_cur ? g_cur->joy_intervalo : 0;
    }
    aviso("glutDeviceGet: invalid GLUT device get parameter: %d", (int)type);
    return -1;
}
int glutLayerGet(GLenum type) {
    switch (type) {
    case 800: return 0;                                /* GLUT_OVERLAY_POSSIBLE */
    case 801: return GLUT_NORMAL;                      /* GLUT_LAYER_IN_USE */
    case 802: return 0;                                /* GLUT_HAS_OVERLAY */
    case 803: return -1;                               /* GLUT_TRANSPARENT_INDEX sem overlay */
    case 804: return g_cur ? g_cur->dano : 0;          /* GLUT_NORMAL_DAMAGED */
    case 805: return -1;                               /* GLUT_OVERLAY_DAMAGED sem overlay */
    }
    aviso("glutLayerGet: invalid layer parameter: %d", (int)type);
    return -1;
}
int glutGetModifiers(void) {
    if (g_mods < 0) {
        aviso("glutCurrentModifiers: do not call outside core input callback.");
        return 0;
    }
    return g_mods;
}
int glutExtensionSupported(const char *name) {
    if (!name || !*name || strchr(name, ' ')) return 0;
    const char *ext = (const char *)glGetString(GL_EXTENSIONS);
    if (!ext) return 0;
    size_t n = strlen(name);
    for (const char *p = ext; (p = strstr(p, name)); p += n)
        if ((p == ext || p[-1] == ' ') && (p[n] == ' ' || p[n] == 0)) return 1;
    return 0;
}
void *glutGetProcAddress(const char *procName) {
    if (!procName) return 0;
    return dlsym((void *)-2, procName);               /* RTLD_DEFAULT: o gl* e o glut* do próprio processo */
}
void glutReportErrors(void) {
    GLenum e;
    while ((e = glGetError()) != GL_NO_ERROR) aviso("GL error: %s", (const char *)gluErrorString(e));
}

/* ---- índice de cor: o macOS só tem janelas RGBA */
void glutSetColor(int ndx, GLfloat red, GLfloat green, GLfloat blue) {
    (void)ndx; (void)red; (void)green; (void)blue;
    if (corrente("glutSetColor")) aviso("glutSetColor: current window is RGBA");
}
GLfloat glutGetColor(int ndx, int component) {
    (void)ndx; (void)component;
    if (corrente("glutGetColor")) aviso("glutGetColor: current window is RGBA");
    return -1.0f;
}
void glutCopyColormap(int win) {
    if (!janela_id(win)) { aviso("glutCopyColormap: bogus window %d", win); return; }
    /* janela RGBA: não há mapa de cores para copiar */
    (void)corrente("glutCopyColormap");
}

/* ---- sobreposição: o macOS não tem planos de overlay */
void glutEstablishOverlay(void) { fatal("glutEstablishOverlay: overlays not supported."); }
void glutRemoveOverlay(void) { (void)corrente("glutRemoveOverlay"); }
void glutUseLayer(GLenum layer) {
    if (layer != GLUT_NORMAL && layer != GLUT_OVERLAY) { aviso("glutUseLayer: unknown layer, %d.", (int)layer); return; }
    if (layer == GLUT_OVERLAY) aviso("glutUseLayer: no overlay has been established.");
}
void glutPostOverlayRedisplay(void) { if (corrente("glutPostOverlayRedisplay")) aviso("glutPostOverlayRedisplay: window has no overlay"); }
void glutPostWindowOverlayRedisplay(int win) { if (janela_id(win)) aviso("glutPostWindowOverlayRedisplay: window has no overlay"); }
void glutShowOverlay(void) { if (corrente("glutShowOverlay")) aviso("glutShowOverlay: window has no overlay"); }
void glutHideOverlay(void) { if (corrente("glutHideOverlay")) aviso("glutHideOverlay: window has no overlay"); }

/* ---- redimensionamento de vídeo: indisponível; o GLUT devolve 0 em toda consulta */
int glutVideoResizeGet(GLenum param) { (void)param; return 0; }
void glutSetupVideoResizing(void) { fatal("glutEstablishVideoResizing: video resizing not possible."); }
void glutStopVideoResizing(void) { /* nunca está em uso */ }
void glutVideoResize(int x, int y, int width, int height) { (void)x; (void)y; (void)width; (void)height; }
void glutVideoPan(int x, int y, int width, int height) { (void)x; (void)y; (void)width; (void)height; }

/* ---- textura com o conteúdo de outra janela (extensão do macOS) */
void glutSurfaceTexture(GLenum target, GLenum internalformat, int surfacewin) {
    gwin_t *dst = corrente("glutSurfaceTexture"), *src = janela_id(surfacewin);
    if (!dst) return;
    if (!src) { aviso("glutSurfaceTexture: bogus window %d", surfacewin); return; }
    s2_t z = tamanho_view(src);
    int w = (int)z.w, h = (int)z.h;
    if (w <= 0 || h <= 0) return;
    u8 *px = malloc((size_t)w * h * 4);
    if (!px) return;
    MSG0(void, src->ctx, "makeCurrentContext");
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    MSG0(void, dst->ctx, "makeCurrentContext");
    glTexImage2D(target, 0, (GLint)internalformat, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    free(px);
}

/* ================================================================ modo de jogo */
static char g_jogo_texto[128];
void glutGameModeString(const char *string) {
    g_jogo_w = g_jogo_h = g_jogo_bpp = g_jogo_hz = 0;
    if (!string) return;
    strlcpy(g_jogo_texto, string, sizeof g_jogo_texto);
    const char *p = string;
    char *e;
    long v = strtol(p, &e, 10);
    if (e != p && (*e == 'x' || *e == 'X')) {
        g_jogo_w = (int)v;
        p = e + 1;
        v = strtol(p, &e, 10);
        if (e != p) g_jogo_h = (int)v;
        p = e;
    }
    if (*p == ':') { v = strtol(p + 1, &e, 10); if (e != p + 1) g_jogo_bpp = (int)v; p = e; }
    if (*p == '@') { v = strtol(p + 1, &e, 10); if (e != p + 1) g_jogo_hz = (int)v; }
}
/* o mOS só tem o modo atual da tela: possível se o pedido é ele (ou não diz tamanho) */
static int jogo_possivel(void) {
    r4_t t = tela();
    if (g_jogo_w && g_jogo_w != (int)t.s.w) return 0;
    if (g_jogo_h && g_jogo_h != (int)t.s.h) return 0;
    if (g_jogo_bpp && g_jogo_bpp != 32 && g_jogo_bpp != 24) return 0;
    if (g_jogo_hz && g_jogo_hz != 60) return 0;
    return 1;
}
int glutEnterGameMode(void) {
    garantir_init();
    if (!jogo_possivel()) { aviso("glutEnterGameMode: display mode not possible"); return 0; }
    if (g_jogo) destruir(g_jogo);
    r4_t t = tela();
    gwin_t *w = nova_janela();
    w->janela = MSG(id, MSG0(id, cls("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:", t, (u64)0, (u64)2, (BOOL)NO);
    if (!w->janela) fatal("unable to create window.");
    r4_t q = {{0, 0}, t.s};
    preparar_view(w, q);
    MSG(void, w->janela, "setContentView:", w->view);
    if (responde(w->janela, "setReleasedWhenClosed:")) MSG(void, w->janela, "setReleasedWhenClosed:", (BOOL)NO);
    if (responde(w->janela, "setLevel:")) MSG(void, w->janela, "setLevel:", (i64)1000);   /* acima do resto */
    if (responde(w->janela, "setAcceptsMouseMovedEvents:")) MSG(void, w->janela, "setAcceptsMouseMovedEvents:", (BOOL)YES);
    MSG(void, w->janela, "makeKeyAndOrderFront:", (id)0);
    MSG(void, w->janela, "makeFirstResponder:", w->view);
    w->cheia = 1;
    g_jogo = w;
    tornar_corrente(w);
    return w->id;
}
void glutLeaveGameMode(void) {
    if (!g_jogo) { aviso("glutLeaveGameMode: not in game mode"); return; }
    destruir(g_jogo);
    g_jogo = 0;
}
int glutGameModeGet(GLenum mode) {
    r4_t t = tela();
    switch (mode) {
    case 0: return g_jogo != 0;                                   /* GLUT_GAME_MODE_ACTIVE */
    case 1: return jogo_possivel();                               /* POSSIBLE */
    case 2: return g_jogo ? (int)t.s.w : (g_jogo_w ? g_jogo_w : -1);
    case 3: return g_jogo ? (int)t.s.h : (g_jogo_h ? g_jogo_h : -1);
    case 4: return g_jogo ? 32 : (g_jogo_bpp ? g_jogo_bpp : -1);
    case 5: return g_jogo ? 60 : (g_jogo_hz ? g_jogo_hz : -1);
    case 6: return 0;                                             /* DISPLAY_CHANGED: o modo da tela não muda */
    }
    aviso("glutGameModeGet: invalid mode %d", (int)mode);
    return -1;
}
