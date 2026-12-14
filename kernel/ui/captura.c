/* mOS — Captura de Tela (⇧⌘3, ⇧⌘4, ⇧⌘5), no modelo da do macOS.
 *
 * ⇧⌘3 captura a tela inteira. ⇧⌘4 vira mira: arrastar seleciona e soltar captura; Espaço troca para
 * janela (clicar captura a janela inteira, com os cantos transparentes no PNG); Esc cancela. ⇧⌘5 abre a
 * barra de vidro: fechar · tela · janela · seleção | gravar a tela · gravar a seleção | Opções | Capturar.
 * Na barra, a seleção pode ser movida e redimensionada pelas alças; Return captura, Esc fecha.
 * Opções: Salvar em (Mesa, Documentos, Imagens, Pré-Visualização), Temporizador (5 s / 10 s), miniatura
 * flutuante, lembrar a última seleção e ponteiro do mouse na imagem (gravadas em PREFS).
 * A imagem sai em PNG. A miniatura fica 5 s no canto (parada enquanto o mouse está em cima) e, clicada,
 * abre a imagem na Pré-Visualização, onde fica a marcação. A gravação de tela é a do QuickTime
 * (GIF em ~/Filmes); enquanto grava, uma pílula "Parar" fica no alto da tela (ou ⌃⌘Esc).
 *
 * Coordenadas: o desktop chama com as do monitor principal (locais). Para ler a tela, avisar dano e achar
 * janelas, soma-se a origem dele (OX/OY). A parte sem tela fica em captura_motor.h (teste de host). */
#include "ui.h"
#include "vfs.h"
#include "apps.h"
#include "captura_motor.h"

void desktop_close_menus(void);
void wm_compose(void);
u8  *png_encode_rgba(const u8 *rgba, int w, int h, usize *len);   /* kernel/web/canvas.c */
bool quicktime_gravar_tela(rect_t r);                              /* kernel/apps/quicktime.c, global */
u64  quicktime_gravando_tela(void);                                /* 0 = parado; senão, o início */
void quicktime_parar_gravacao(void);

#define PREFS   "/Sistema/Biblioteca/Preferencias/com.mos.captura.cfg"
#define BAR_W   524
#define BAR_H   52
#define OP_W    236
#define OP_ROW  22
#define MINI_MS 5000
#define ALCA    5

enum { B_FECHAR, M_TELA, M_JANELA, M_SELECAO, M_GRAV_TELA, M_GRAV_SEL, B_OPCOES, B_CAPTURAR, NBOT };

static struct {
    bool open, sem_barra, dragging, opcoes, p_lidas, mini_hover;
    int mode, hover, op_hover, alca, ax, ay;
    rect_t sel, sel0, arr;                 /* sel: a da barra; arr: a do ⇧⌘4 (só enquanto arrasta) */
    cm_prefs p;
    u64 timer_fim; int timer_modo; rect_t timer_r; window_t *timer_w; int timer_ult;
    surface_t *mini; char mini_path[256]; u64 mini_t;
    u64 grav_seg;
} C;

static int OX(void) { return display_rect(0).x; }
static int OY(void) { return display_rect(0).y; }
static int SWL(void) { return display_rect(0).w; }
static int SHL(void) { return display_rect(0).h; }
static rect_t glob(rect_t r) { r.x += OX(); r.y += OY(); return r; }
static void dano(rect_t r) { wm_damage(glob(rect_inset(r, -24))); }

/* ------------------------------------------------------------------ preferências */
static void prefs_le(void) {
    if (C.p_lidas) return;
    C.p_lidas = true;
    vnode_t *v = vfs_lookup(PREFS);
    if (v && vfs_paged(v)) vfs_ensure(v);
    if (v && v->data && v->size) cm_prefs_le((const char *)v->data, (int)v->size, &C.p);
    else cm_prefs_padrao(&C.p);
}
static void prefs_grava(void) {
    char b[160];
    int n = cm_prefs_escreve(b, sizeof b, &C.p);
    if (n > 0) vfs_write_file(PREFS, b, (usize)n);
}

/* ------------------------------------------------------------------ geometria da barra e do menu Opções */
static rect_t bar(void) { return rect_make((SWL() - BAR_W) / 2, SHL() - 150, BAR_W, BAR_H); }
static rect_t bot(int i) {
    rect_t b = bar();
    if (i == B_FECHAR) return rect_make(b.x + 10, b.y + 10, 32, 32);
    if (i <= M_SELECAO) return rect_make(b.x + 54 + (i - M_TELA) * 46, b.y + 8, 40, 36);
    if (i <= M_GRAV_SEL) return rect_make(b.x + 54 + 3 * 46 + 14 + (i - M_GRAV_TELA) * 46, b.y + 8, 40, 36);
    if (i == B_OPCOES) return rect_make(b.x + 54 + 5 * 46 + 28, b.y + 10, 92, 32);
    return rect_make(b.x + b.w - 110, b.y + 10, 100, 32);
}

static const struct { int k; const char *t; } OPC[] = {   /* k: 0 título, 1 destino, 2 temporizador, 3 chave */
    {0, "Salvar em"}, {1, "Mesa"}, {1, "Documentos"}, {1, "Imagens"}, {1, "Pré-Visualização"},
    {0, "Temporizador"}, {2, "Nenhum"}, {2, "5 Segundos"}, {2, "10 Segundos"},
    {0, "Opções"}, {3, "Mostrar Miniatura Flutuante"}, {3, "Lembrar Última Seleção"}, {3, "Mostrar Ponteiro do Mouse"},
};
#define NOPC ((int)(sizeof OPC / sizeof OPC[0]))
static rect_t op_rect(void) {
    rect_t o = bot(B_OPCOES);
    int h = NOPC * OP_ROW + 12;
    return rect_make(o.x + o.w / 2 - OP_W / 2, bar().y - h - 8, OP_W, h);
}
static rect_t op_row(int i) { rect_t r = op_rect(); return rect_make(r.x + 6, r.y + 6 + i * OP_ROW, r.w - 12, OP_ROW); }
static bool op_marcado(int i) {
    switch (OPC[i].k) {
    case 1: return C.p.destino == i - 1;
    case 2: return C.p.timer == i - 6;
    case 3: return i == 10 ? C.p.miniatura : i == 11 ? C.p.lembrar : C.p.ponteiro;
    }
    return false;
}
static void op_clica(int i) {
    switch (OPC[i].k) {
    case 1: C.p.destino = i - 1; break;
    case 2: C.p.timer = i - 6; break;
    case 3: if (i == 10) C.p.miniatura = !C.p.miniatura; else if (i == 11) C.p.lembrar = !C.p.lembrar; else C.p.ponteiro = !C.p.ponteiro; break;
    default: return;
    }
    prefs_grava();
}

static rect_t parar_rect(void) { return rect_make(SWL() / 2 - 70, MENUBAR_H + 8, 140, 28); }
static rect_t timer_rect(void) { return rect_make(SWL() / 2 - 48, SHL() / 2 - 48, 96, 96); }
static rect_t mini_rect(void) {
    if (!C.mini) return rect_make(0, 0, 0, 0);
    int w = C.mini->w + 8, h = C.mini->h + 8;
    return rect_make(SWL() - w - 24, SHL() - h - 120, w, h);    /* acima do Dock, no canto direito */
}

/* alças da seleção: 0 sup-esq, 1 sup, 2 sup-dir, 3 dir, 4 inf-dir, 5 inf, 6 inf-esq, 7 esq */
static void alca_pos(rect_t r, int i, int *x, int *y) {
    static const signed char fx[8] = {0, 1, 2, 2, 2, 1, 0, 0}, fy[8] = {0, 0, 0, 1, 2, 2, 2, 1};
    *x = r.x + r.w * fx[i] / 2;
    *y = r.y + r.h * fy[i] / 2;
}
static int alca_em(int x, int y) {      /* 0..7 alça, 8 dentro (mover), -1 fora */
    for (int i = 0; i < 8; i++) {
        int ax, ay;
        alca_pos(C.sel, i, &ax, &ay);
        if (ABS_DIFF(x, ax) <= ALCA + 3 && ABS_DIFF(y, ay) <= ALCA + 3) return i;
    }
    return rect_contains(C.sel, x, y) ? 8 : -1;
}

/* ------------------------------------------------------------------ miniatura flutuante */
static void mini_fecha(void) {
    if (!C.mini) return;
    dano(mini_rect());
    surface_free(C.mini);
    C.mini = NULL;
    C.mini_hover = false;
}
static void mini_cria(const u8 *rgba, int w, int h, const char *path) {
    mini_fecha();
    int tw, th;
    cm_mini_tam(w, h, 200, 130, &tw, &th);
    surface_t *m = surface_new(tw, th);
    if (!m) return;
    for (int y = 0; y < th; y++)
        for (int x = 0; x < tw; x++) {
            const u8 *p = rgba + ((usize)(y * h / th) * w + (usize)(x * w / tw)) * 4;
            int a = p[3];   /* cantos transparentes da janela: sobre branco, como a moldura */
            m->px[(usize)y * m->stride + x] = RGB((p[0] * a + 255 * (255 - a)) / 255, (p[1] * a + 255 * (255 - a)) / 255,
                                                 (p[2] * a + 255 * (255 - a)) / 255);
        }
    C.mini = m;
    snprintf(C.mini_path, sizeof C.mini_path, "%s", path);
    C.mini_t = timer_ticks();
    dano(mini_rect());
}

/* ------------------------------------------------------------------ captura */
static bool janela_viva(window_t *w) {
    for (int i = 0;; i++) {
        window_t *x = wm_window_at(i);
        if (!x) return false;
        if (x == w) return !w->closing && !w->minimized;
    }
}
static bool caminho(char *out, int cap) {
    const char *sub = C.p.destino == CM_MESA ? "/Mesa" : C.p.destino == CM_DOCUMENTOS ? "/Documentos" : "/Imagens";
    char dir[200];
    snprintf(dir, sizeof dir, "%s", home_sub(sub));
    vfs_mkdir(dir);
    datetime_t dt;
    rtc_now(&dt);
    for (int n = 1; n < 100; n++) {
        char nome[128];
        cm_nome(nome, sizeof nome, "Captura de Tela", dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second, n, "png");
        snprintf(out, cap, "%s/%s", dir, nome);
        if (!vfs_lookup_meta(out)) return true;
    }
    return false;
}
/* copia o retângulo r (local) da tela já composta (sem o cursor), grava o PNG e mostra a miniatura;
 * cur/cx/cy: o cursor de antes de escondê-lo, para a opção "Mostrar Ponteiro do Mouse" */
static void salvar(rect_t r, bool janela, surface_t *cur, int cx, int cy) {
    surface_t *g = g_screen;
    if (!g || !g->px) return;
    cm_rect c = cm_recorta((cm_rect){r.x + OX(), r.y + OY(), r.w, r.h}, g->w, g->h);
    if (!c.w) return;
    bool inteira = janela && c.w == r.w && c.h == r.h;     /* cantos só quando a janela coube toda na tela */
    u8 *rgba = kmalloc((usize)c.w * c.h * 4);
    if (!rgba) { notify("Não foi possível salvar a captura", "Falta memória para a imagem."); return; }
    for (int y = 0; y < c.h; y++) {
        const u32 *row = g->px + (usize)(c.y + y) * g->stride + c.x;
        u8 *o = rgba + (usize)y * c.w * 4;
        for (int x = 0; x < c.w; x++, o += 4) {
            u32 p = row[x];
            o[0] = (u8)C_R(p); o[1] = (u8)C_G(p); o[2] = (u8)C_B(p);
            o[3] = inteira ? (u8)cm_canto_alpha(x, y, c.w, c.h, (int)WIN_RADIUS) : 255;
        }
    }
    if (C.p.ponteiro) {                                     /* o cursor foi tirado da composição: volta por cima */
        for (int y = 0; cur && y < cur->h; y++)
            for (int x = 0; x < cur->w; x++) {
                int dx = cx + x - c.x, dy = cy + y - c.y;
                if (dx < 0 || dy < 0 || dx >= c.w || dy >= c.h) continue;
                u32 p = cur->px[(usize)y * cur->stride + x];
                int a = (int)C_A(p);
                if (!a) continue;
                u8 *o = rgba + ((usize)dy * c.w + dx) * 4;
                o[0] = (u8)((C_R(p) * a + o[0] * (255 - a)) / 255);
                o[1] = (u8)((C_G(p) * a + o[1] * (255 - a)) / 255);
                o[2] = (u8)((C_B(p) * a + o[2] * (255 - a)) / 255);
                if (o[3] < a) o[3] = (u8)a;
            }
    }
    usize n = 0;
    u8 *png = png_encode_rgba(rgba, c.w, c.h, &n);
    char path[256];
    bool ok = png && n && caminho(path, sizeof path) && vfs_write_file(path, png, n) != NULL;
    if (png) kfree(png);
    if (ok) {
        gfx_fill(g, c.x, c.y, c.w, c.h, RGBA(255, 255, 255, 150));     /* clarão */
        fb_flush(rect_make(c.x, c.y, c.w, c.h));
        sleep_ms(90);
        kprintf("captura de tela: %s (%dx%d)\n", path, c.w, c.h);
        if (C.p.destino == CM_PREVIEW) viewer_open_file(path);
        else if (C.p.miniatura) mini_cria(rgba, c.w, c.h, path);
        else { const char *nm = strrchr(path, '/'); notify("Captura de Tela", nm ? nm + 1 : path); }
    } else notify("Não foi possível salvar a captura", "Verifique o espaço na pasta de destino.");
    kfree(rgba);
    wm_damage_all();
}

static void fecha(void) {
    C.open = C.opcoes = C.dragging = false;
    C.hover = -1;
    wm_set_cursor(CURSOR_ARROW);
    wm_damage_all();
}
static rect_t tela_toda(void) { return rect_make(0, 0, SWL(), SHL()); }

static void disparar(int modo, rect_t r, window_t *w) {
    C.timer_fim = 0;
    if (modo == M_GRAV_TELA || modo == M_GRAV_SEL) {
        if (!quicktime_gravar_tela(glob(r))) notify("Gravação de Tela", "Já há uma gravação em andamento.");
        C.grav_seg = 0;
        wm_damage_all();
        return;
    }
    if (modo == M_JANELA) {
        if (!w || !janela_viva(w)) { wm_damage_all(); return; }
        wm_focus(w);                                        /* na frente, sem nada por cima */
        r = rect_make(w->x - OX(), w->y - OY(), w->w, w->h);
    }
    mini_fecha();                                           /* a miniatura anterior não entra na nova */
    int cx, cy;
    surface_t *cur = wm_cursor_image(&cx, &cy);             /* o compositor desenha o cursor no g_screen: */
    wm_set_cursor(CURSOR_NONE);                             /* some durante a composição da captura */
    wm_damage_all();
    wm_compose();
    salvar(r, modo == M_JANELA, cur, cx, cy);
    wm_set_cursor(CURSOR_ARROW);
}
static void executar(int modo, rect_t r, window_t *w) {
    bool mira = C.sem_barra;
    fecha();
    int t = cm_timer_s[C.p.timer];
    if (t > 0 && !mira) {                                   /* o temporizador vale para a barra (⇧⌘5) */
        C.timer_fim = timer_ticks() + (u64)t * 1000;
        C.timer_modo = modo; C.timer_r = r; C.timer_w = w; C.timer_ult = -1;
        return;
    }
    disparar(modo, r, w);
}
static void executar_barra(void) {
    switch (C.mode) {
    case M_TELA: executar(M_TELA, tela_toda(), NULL); break;
    case M_JANELA: { window_t *w = wm_focused(); if (w) executar(M_JANELA, rect_make(0, 0, 0, 0), w); break; }
    case M_SELECAO: executar(M_SELECAO, C.sel, NULL); break;
    case M_GRAV_TELA: executar(M_GRAV_TELA, tela_toda(), NULL); break;
    case M_GRAV_SEL: executar(M_GRAV_SEL, C.sel, NULL); break;
    }
}

/* ------------------------------------------------------------------ API para o desktop */
void captura_abrir(int modo) {
    prefs_le();
    if (quicktime_gravando_tela()) { quicktime_parar_gravacao(); wm_damage_all(); return; }   /* ⇧⌘5 gravando: para */
    desktop_close_menus();
    C.timer_fim = 0;
    C.open = true;
    C.sem_barra = C.opcoes = C.dragging = false;
    C.hover = C.op_hover = -1;
    C.mode = modo >= M_TELA && modo <= M_GRAV_SEL ? modo : C.p.modo;
    if (!C.p.lembrar || C.sel.w <= 4 || C.sel.h <= 4) C.sel = rect_make(SWL() / 2 - 300, SHL() / 2 - 200, 600, 400);
    wm_damage_all();
}

bool captura_tecla(input_event_t *e) {
    int m = e->mods, k = e->key;
    bool cs = (m & MOD_CMD) && (m & MOD_SHIFT);
    if ((m & MOD_CMD) && (m & MOD_CTRL) && k == KEY_ESC && quicktime_gravando_tela()) {
        quicktime_parar_gravacao();
        wm_damage_all();
        return true;
    }
    if (C.timer_fim && k == KEY_ESC) { C.timer_fim = 0; wm_damage_all(); return true; }
    if (C.open) {
        if (k == KEY_ESC) { if (C.opcoes) C.opcoes = false; else fecha(); }
        else if (k == KEY_ENTER && !C.sem_barra) executar_barra();
        else if (k == ' ' && C.sem_barra && !C.dragging && (C.mode == M_SELECAO || C.mode == M_JANELA)) {
            C.mode = C.mode == M_SELECAO ? M_JANELA : M_SELECAO;   /* ⇧⌘4 + Espaço: mira ↔ janela */
            wm_set_cursor(C.mode == M_SELECAO ? CURSOR_CROSS : CURSOR_ARROW);
        }
        wm_damage_all();
        return true;
    }
    if (cs && (k == '3' || k == '#')) { prefs_le(); disparar(M_TELA, tela_toda(), NULL); return true; }
    if (cs && (k == '4' || k == '$')) {
        captura_abrir(M_SELECAO);
        if (C.open) { C.sem_barra = true; C.arr = rect_make(0, 0, 0, 0); wm_set_cursor(CURSOR_CROSS); }
        return true;
    }
    if (cs && (k == '5' || k == '%')) { captura_abrir(0); return true; }
    return false;
}

static void mouse_selecao(int x, int y, bool lp, bool lr, int buttons) {
    int sw = SWL(), sh = SHL();
    if (C.sem_barra) {                                      /* ⇧⌘4: arrastar e soltar */
        if (lp) { C.dragging = true; C.ax = x; C.ay = y; C.arr = rect_make(x, y, 1, 1); }
        if (C.dragging && (buttons & 1)) { cm_rect a = cm_normaliza(C.ax, C.ay, x, y); C.arr = rect_make(a.x, a.y, a.w, a.h); }
        if (lr && C.dragging) {
            C.dragging = false;
            if (C.arr.w > 4 && C.arr.h > 4) {
                if (C.p.lembrar) C.sel = C.arr;
                executar(M_SELECAO, C.arr, NULL);
            } else fecha();
        }
        return;
    }
    if (!C.dragging) {
        int a = alca_em(x, y);
        wm_set_cursor(a == 8 ? CURSOR_MOVE : a >= 0 ? (a == 1 || a == 5 ? CURSOR_RESIZE_V : a == 3 || a == 7 ? CURSOR_RESIZE_H : CURSOR_RESIZE_D)
                                            : CURSOR_CROSS);
    }
    if (lp) {
        C.alca = alca_em(x, y);
        C.dragging = true;
        C.ax = x; C.ay = y;
        C.sel0 = C.sel;
        if (C.alca < 0) C.sel = rect_make(x, y, 1, 1);
    }
    if (C.dragging && (buttons & 1)) {
        rect_t s0 = C.sel0;
        int dx = x - C.ax, dy = y - C.ay;
        if (C.alca == 8) {
            C.sel = rect_make(CLAMP(s0.x + dx, 0, MAX(0, sw - s0.w)), CLAMP(s0.y + dy, 0, MAX(0, sh - s0.h)), s0.w, s0.h);
        } else if (C.alca < 0) {
            cm_rect a = cm_normaliza(C.ax, C.ay, x, y);
            C.sel = rect_make(a.x, a.y, a.w, a.h);
        } else {
            int x0 = s0.x, y0 = s0.y, x1 = s0.x + s0.w, y1 = s0.y + s0.h;
            int i = C.alca;
            if (i == 0 || i == 6 || i == 7) x0 += dx;
            if (i == 2 || i == 3 || i == 4) x1 += dx;
            if (i == 0 || i == 1 || i == 2) y0 += dy;
            if (i == 4 || i == 5 || i == 6) y1 += dy;
            cm_rect a = cm_normaliza(x0, y0, x1, y1);
            cm_rect b = cm_recorta(a, sw, sh);
            if (b.w > 0) C.sel = rect_make(b.x, b.y, b.w, b.h);
        }
    }
    if (lr && C.dragging) {
        C.dragging = false;
        if (C.sel.w < 8 || C.sel.h < 8) C.sel = C.sel0;    /* clique solto não apaga a seleção */
    }
}

bool captura_mouse(int x, int y, bool lp, bool lr, int buttons) {
    if (quicktime_gravando_tela() && rect_contains(parar_rect(), x, y)) {
        if (lp) { quicktime_parar_gravacao(); wm_damage_all(); }
        return true;
    }
    if (C.mini && !C.open) {
        rect_t mr = mini_rect();
        bool in = rect_contains(mr, x, y);
        if (in != C.mini_hover) { C.mini_hover = in; C.mini_t = timer_ticks(); dano(mr); }
        if (in && lp) {                                     /* abre na Pré-Visualização (marcação) */
            char p[256];
            snprintf(p, sizeof p, "%s", C.mini_path);
            mini_fecha();
            viewer_open_file(p);
            return true;
        }
        if (in) return true;
    }
    if (!C.open) return false;
    if (C.opcoes) {
        int h = -1;
        for (int i = 0; i < NOPC; i++) if (OPC[i].k && rect_contains(op_row(i), x, y)) h = i;
        if (h != C.op_hover) { C.op_hover = h; dano(op_rect()); }
        if (lp) {
            if (h >= 0) op_clica(h);
            else if (!rect_contains(op_rect(), x, y)) C.opcoes = false;
            wm_damage_all();
        }
        wm_set_cursor(CURSOR_ARROW);
        return true;
    }
    if (!C.sem_barra) {
        int h = -1;
        for (int i = 0; i < NBOT; i++) if (rect_contains(bot(i), x, y)) h = i;
        if (h != C.hover) { C.hover = h; dano(bar()); }
        if (lp && h >= 0) {
            if (h == B_FECHAR) fecha();
            else if (h <= M_GRAV_SEL) { C.mode = h; C.p.modo = h; prefs_grava(); }
            else if (h == B_OPCOES) { C.opcoes = true; C.op_hover = -1; }
            else executar_barra();
            wm_damage_all();
            return true;
        }
        if (rect_contains(bar(), x, y)) { wm_set_cursor(CURSOR_ARROW); return true; }
    }
    switch (C.mode) {
    case M_TELA: case M_GRAV_TELA:
        wm_set_cursor(CURSOR_ARROW);
        if (lp) executar(C.mode, tela_toda(), NULL);
        break;
    case M_JANELA:
        wm_set_cursor(CURSOR_ARROW);
        if (lp) {
            window_t *w = wm_window_at_point(x + OX(), y + OY());
            if (w) executar(M_JANELA, rect_make(0, 0, 0, 0), w);
            else if (C.sem_barra) fecha();
        }
        break;
    default:
        mouse_selecao(x, y, lp, lr, buttons);
    }
    wm_damage_all();
    return true;
}

void captura_tick(void) {
    u64 now = timer_ticks();
    if (C.timer_fim) {
        if (now >= C.timer_fim) disparar(C.timer_modo, C.timer_r, C.timer_w);
        else {
            int rest = (int)((C.timer_fim - now + 999) / 1000);
            if (rest != C.timer_ult) { C.timer_ult = rest; dano(timer_rect()); }
        }
    }
    if (C.mini && !C.mini_hover && now - C.mini_t > MINI_MS) mini_fecha();
    u64 g0 = quicktime_gravando_tela();
    if (g0) {
        u64 s = (now - g0) / 1000 + 1;
        if (s != C.grav_seg) { C.grav_seg = s; dano(parar_rect()); }
    } else if (C.grav_seg) { C.grav_seg = 0; dano(parar_rect()); }
}

/* regiões de vidro (o compositor recompõe o fundo delas por inteiro) */
int captura_vidro(rect_t *out, int max) {
    int n = 0;
    if (C.open && !C.sem_barra && n < max) out[n++] = bar();
    if (C.open && C.opcoes && n < max) out[n++] = op_rect();
    if (quicktime_gravando_tela() && n < max) out[n++] = parar_rect();
    if (C.timer_fim && n < max) out[n++] = timer_rect();
    return n;
}

/* ------------------------------------------------------------------ desenho */
static void glifo(surface_t *s, int modo, int cx, int cy, u32 c) {
    bool grav = modo == M_GRAV_TELA || modo == M_GRAV_SEL;
    if (modo == M_TELA || modo == M_GRAV_TELA) {
        gfx_round_rect_stroke(s, cx - 11, cy - 8, 22, 16, 2.5f, 1.4f, c);
        gfx_fill(s, cx - 4, cy + 10, 8, 1, c);
    } else if (modo == M_JANELA) {
        gfx_round_rect_stroke(s, cx - 10, cy - 7, 20, 14, 3, 1.4f, c);
        gfx_fill(s, cx - 10, cy - 3, 20, 1, c);
    } else {
        for (int x = -10; x < 10; x += 4) { gfx_fill(s, cx + x, cy - 7, 2, 1, c); gfx_fill(s, cx + x, cy + 7, 2, 1, c); }
        for (int y = -7; y < 7; y += 4) { gfx_fill(s, cx - 10, cy + y, 1, 2, c); gfx_fill(s, cx + 10, cy + y, 1, 2, c); }
    }
    if (grav) {                                             /* bolinha de gravação no canto */
        gfx_circle(s, cx + 9, cy + 6, 5.5f, T.dark ? RGB(40, 40, 44) : RGB(250, 250, 250));
        gfx_circle(s, cx + 9, cy + 6, 4, c);
    }
}
static void marca(surface_t *s, int x, int y, u32 c) {     /* ✓ */
    gfx_line(s, x, y + 5, x + 3, y + 8, 1.6f, c);
    gfx_line(s, x + 3, y + 8, x + 9, y, 1.6f, c);
}
static void desenha_selecao(surface_t *s, rect_t r, bool alcas) {
    int sw = SWL(), sh = SHL();
    u32 sombra = RGBA(0, 0, 0, 90);
    gfx_fill(s, 0, 0, sw, r.y, sombra);
    gfx_fill(s, 0, r.y + r.h, sw, sh - r.y - r.h, sombra);
    gfx_fill(s, 0, r.y, r.x, r.h, sombra);
    gfx_fill(s, r.x + r.w, r.y, sw - r.x - r.w, r.h, sombra);
    for (int x = r.x; x < r.x + r.w; x += 8) { gfx_fill(s, x, r.y, 4, 1, RGB(255, 255, 255)); gfx_fill(s, x, r.y + r.h - 1, 4, 1, RGB(255, 255, 255)); }
    for (int y = r.y; y < r.y + r.h; y += 8) { gfx_fill(s, r.x, y, 1, 4, RGB(255, 255, 255)); gfx_fill(s, r.x + r.w - 1, y, 1, 4, RGB(255, 255, 255)); }
    if (alcas)
        for (int i = 0; i < 8; i++) {
            int ax, ay;
            alca_pos(r, i, &ax, &ay);
            gfx_circle(s, ax, ay, ALCA + 0.5f, RGBA(0, 0, 0, 80));
            gfx_circle(s, ax, ay, ALCA, RGB(255, 255, 255));
        }
    char dim[32];
    snprintf(dim, sizeof dim, "%d × %d", r.w, r.h);
    font_t *f = font_get(FONT_MEDIUM);
    int tw = text_width(f, 12, dim) + 16, ty = r.y + r.h + 10;
    if (ty + 22 > sh) ty = r.y + r.h - 30;
    rect_t lr = rect_make(r.x + r.w / 2 - tw / 2, ty, tw, 22);
    gfx_round_rect(s, lr.x, lr.y, lr.w, lr.h, 6, RGBA(0, 0, 0, 150));
    text_draw_center(s, f, 12, lr, RGB(255, 255, 255), dim);
}
static void desenha_mira(surface_t *s) {                    /* ⇧⌘4 antes de arrastar: coordenadas ao lado do cursor */
    int mx = wm_mouse_x() - OX(), my = wm_mouse_y() - OY();
    char t[32];
    snprintf(t, sizeof t, "%d  %d", mx, my);
    font_t *f = font_get(FONT_MEDIUM);
    int tw = text_width(f, 11, t) + 10;
    gfx_round_rect(s, mx + 14, my + 14, tw, 18, 5, RGBA(0, 0, 0, 140));
    text_draw_center(s, f, 11, rect_make(mx + 14, my + 14, tw, 18), RGB(255, 255, 255), t);
}

void captura_desenhar(surface_t *s) {
    int sw = SWL(), sh = SHL();
    font_t *fm = font_get(FONT_MEDIUM), *fs = font_get(FONT_SEMIBOLD);
    u32 tc = T.glass_text;

    if (C.timer_fim) {                                      /* contagem do temporizador */
        rect_t tr = timer_rect();
        int rest = (int)((C.timer_fim - MIN(C.timer_fim, timer_ticks()) + 999) / 1000);
        char n[8];
        snprintf(n, sizeof n, "%d", rest);
        glass_panel(s, tr.x, tr.y, tr.w, tr.h, tr.w / 2.0f, GLASS_REGULAR);
        text_draw_center(s, fs, 40, tr, tc, n);
    }
    u64 g0 = quicktime_gravando_tela();
    if (g0) {                                               /* pílula de parar a gravação */
        rect_t pr = parar_rect();
        u64 seg = (timer_ticks() - g0) / 1000;
        char t[32];
        snprintf(t, sizeof t, "Parar  %d:%02d", (int)(seg / 60), (int)(seg % 60));
        glass_panel(s, pr.x, pr.y, pr.w, pr.h, pr.h / 2.0f, GLASS_REGULAR);
        gfx_round_rect(s, pr.x + 12, pr.y + 9, 10, 10, 2, RGB(235, 60, 50));
        text_draw_center(s, fm, 12, rect_make(pr.x + 24, pr.y, pr.w - 28, pr.h), tc, t);
    }
    if (C.mini) {                                           /* miniatura flutuante */
        rect_t mr = mini_rect();
        gfx_shadow(s, mr.x, mr.y, mr.w, mr.h, 8, 14, T.dark ? 120 : 60, 4);
        gfx_round_rect(s, mr.x, mr.y, mr.w, mr.h, 8, RGB(255, 255, 255));
        gfx_blit(s, C.mini, mr.x + 4, mr.y + 4);
        if (C.mini_hover) gfx_round_rect_stroke(s, mr.x, mr.y, mr.w, mr.h, 8, 2, T.accent);
    }
    if (!C.open) return;

    switch (C.mode) {
    case M_SELECAO: case M_GRAV_SEL:
        if (C.sem_barra) { if (C.dragging) desenha_selecao(s, C.arr, false); else desenha_mira(s); }
        else desenha_selecao(s, C.sel, true);
        break;
    case M_JANELA: {
        window_t *w = wm_window_at_point(wm_mouse_x(), wm_mouse_y());
        bool na_barra = !C.sem_barra && rect_contains(bar(), wm_mouse_x() - OX(), wm_mouse_y() - OY());
        if (C.sem_barra) gfx_fill(s, 0, 0, sw, sh, RGBA(0, 0, 0, 40));
        if (w && !na_barra) gfx_round_rect(s, w->x - OX(), w->y - OY(), w->w, w->h, WIN_RADIUS, WITH_ALPHA(T.accent, 70));
        break;
    }
    default:
        gfx_fill(s, 0, 0, sw, sh, RGBA(255, 255, 255, 18));
    }
    if (C.sem_barra) return;

    rect_t b = bar();
    glass_panel(s, b.x, b.y, b.w, b.h, b.h / 2.0f, GLASS_REGULAR);
    u32 hov = T.dark ? RGBA(255, 255, 255, 20) : RGBA(0, 0, 0, 10), sel = T.dark ? RGBA(255, 255, 255, 40) : RGBA(0, 0, 0, 22);
    u32 sep = T.dark ? RGBA(255, 255, 255, 40) : RGBA(0, 0, 0, 30);
    rect_t xr = bot(B_FECHAR);
    if (C.hover == B_FECHAR) gfx_circle(s, xr.x + 16, xr.y + 16, 15, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 16));
    gfx_line(s, xr.x + 11, xr.y + 11, xr.x + 21, xr.y + 21, 1.6f, tc);
    gfx_line(s, xr.x + 21, xr.y + 11, xr.x + 11, xr.y + 21, 1.6f, tc);
    for (int i = M_TELA; i <= M_GRAV_SEL; i++) {
        rect_t r = bot(i);
        if (C.mode == i) gfx_round_rect(s, r.x, r.y, r.w, r.h, 10, sel);
        else if (C.hover == i) gfx_round_rect(s, r.x, r.y, r.w, r.h, 10, hov);
        glifo(s, i, r.x + r.w / 2 - (i >= M_GRAV_TELA ? 2 : 0), r.y + r.h / 2, tc);
    }
    gfx_fill(s, b.x + 54 + 3 * 46 + 4, b.y + 12, 1, b.h - 24, sep);
    gfx_fill(s, b.x + 54 + 5 * 46 + 18, b.y + 12, 1, b.h - 24, sep);
    rect_t orr = bot(B_OPCOES);
    if (C.opcoes || C.hover == B_OPCOES) gfx_round_rect(s, orr.x, orr.y, orr.w, orr.h, 8, C.opcoes ? sel : hov);
    text_draw_center(s, fm, 13, rect_make(orr.x, orr.y, orr.w - 12, orr.h), tc, "Opções");
    gfx_line(s, orr.x + orr.w - 20, orr.y + 14, orr.x + orr.w - 16, orr.y + 18, 1.3f, tc);
    gfx_line(s, orr.x + orr.w - 16, orr.y + 18, orr.x + orr.w - 12, orr.y + 14, 1.3f, tc);
    rect_t cb = bot(B_CAPTURAR);
    gfx_round_rect(s, cb.x, cb.y, cb.w, cb.h, cb.h / 2.0f, C.hover == B_CAPTURAR ? color_lighten(T.accent, 15) : T.accent);
    text_draw_center(s, fs, 13, cb, RGB(255, 255, 255), C.mode >= M_GRAV_TELA ? "Gravar" : "Capturar");

    if (C.opcoes) {
        rect_t o = op_rect();
        glass_panel(s, o.x, o.y, o.w, o.h, 12, GLASS_REGULAR);
        for (int i = 0; i < NOPC; i++) {
            rect_t r = op_row(i);
            if (!OPC[i].k) {
                if (i) gfx_fill(s, r.x + 6, r.y + 2, r.w - 12, 1, sep);
                text_draw(s, fs, 11, r.x + 10, r.y + 16, T.glass_text2, OPC[i].t);
                continue;
            }
            bool h = C.op_hover == i;
            if (h) gfx_round_rect(s, r.x, r.y, r.w, r.h, 6, T.accent);
            u32 c = h ? RGB(255, 255, 255) : tc;
            if (op_marcado(i)) marca(s, r.x + 9, r.y + 7, c);
            text_draw(s, fm, 13, r.x + 26, r.y + 16, c, OPC[i].t);
        }
    }
}
