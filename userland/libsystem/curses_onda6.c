/*
 * mOS libSystem — ncurses, parte 2 (onda 6 da cobertura do SDK): o resto da API pública de curses.h / term.h que o
 * curses_mos.c não tinha. Código original do mOS (MIT).
 *   - as formas sobre a stdscr (addch, printw, getch, refresh...) e as mv / mvw de todas as rotinas;
 *   - printw / scanw (vw_printw, vw_scanw), as leituras de linha larga (get_wstr), in*str, ins*str;
 *   - as rotinas de caractere largo com cchar_t (add_wchnstr, border_set, hline_set, bkgrnd, in_wchnstr...);
 *   - consultas da janela (is_pad, is_subwin, wgetparent, wgetscrreg, wgetdelay...), mouse_trafo;
 *   - soft labels (slk_*) e ripoffline: as linhas são reservadas no initscr (gancho curses_onda6_initscr);
 *   - vidattr / vid_puts / mvcur / mcprint em sequências do xterm, scr_dump / scr_restore pelo formato do putwin;
 *   - tabela de teclas (define_key, key_defined, keybound, keyok) e os vetores boolcodes / numfnames / strcodes...
 * O WINDOW abaixo é o mesmo struct de curses_mos.c (mesma ordem de campos): os dois arquivos têm de mudar juntos.
 * Diferença do ncurses: ripoffline e slk_init encolhem a stdscr, mas o LINES continua com a altura do terminal, porque
 * o doupdate do curses_mos.c dimensiona a tela física por ele.
 */
#include "sys.h"
#include <stdarg.h>

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strdup(const char *s);
int ioctl(int fd, unsigned long req, ...);
char *getenv(const char *n);
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
int snprintf(char *b, size_t n, const char *f, ...);
int vsscanf(const char *s, const char *f, va_list ap);
long write(int fd, const void *b, unsigned long n);
typedef void FILE;
FILE *fopen(const char *path, const char *mode);
int fclose(FILE *f);

typedef unsigned int chtype;
typedef chtype attr_t;
typedef int wchar_t_;               /* wchar_t do macOS: 32 bits */
typedef int wint_t_;
#define OK 0
#define ERR (-1)
#define A_CHARTEXT 0x000000ffu
#define A_COLOR 0x0000ff00u
#define A_STANDOUT (1u << 16)
#define A_UNDERLINE (1u << 17)
#define A_REVERSE (1u << 18)
#define A_BLINK (1u << 19)
#define A_DIM (1u << 20)
#define A_BOLD (1u << 21)
#define A_ALTCHARSET (1u << 22)
#define A_INVIS (1u << 23)
#define A_ATTRS 0xffffff00u
#define PAIR_OF(a) (((a) & A_COLOR) >> 8)
#define KEY_CODE_YES 0400
#define KEY_BACKSPACE 0407
#define KEY_ENTER 0527

/* o mesmo struct de curses_mos.c */
typedef struct _win_st {
    short _cury, _curx, _maxy, _maxx, _begy, _begx;
    short _flags;
    attr_t _attrs;
    chtype _bkgd;
    unsigned char _notimeout, _clear, _leaveok, _scroll, _idlok, _idcok, _immed, _sync, _use_keypad;
    int _delay;
    void *_line;
    short _regtop, _regbottom;
    int _parx, _pary;
    struct _win_st *_parent;
    chtype *cell;
    unsigned *wide;
    unsigned char *touched;
    int pad, own, stride;
    void *userptr;
} WINDOW;
typedef struct { attr_t attr; int chars[5]; int ext_color; } cchar_t;
#define W(w, y, x) ((w)->cell[(size_t)(y) * (size_t)(w)->stride + (size_t)(x)])
#define WW(w, y, x) ((w)->wide[(size_t)(y) * (size_t)(w)->stride + (size_t)(x)])

/* de curses_mos.c */
extern WINDOW *stdscr, *curscr, *newscr;
extern int LINES, COLS, COLORS, ESCDELAY;
extern chtype acs_map[128];
WINDOW *newwin(int h, int w, int y, int x);
int delwin(WINDOW *w);
int wresize(WINDOW *w, int h, int nw);
int waddch(WINDOW *w, chtype ch);
int waddnstr(WINDOW *w, const char *s, int n);
int waddnwstr(WINDOW *w, const int *s, int n);
int wadd_wch(WINDOW *w, const cchar_t *c);
int win_wch(WINDOW *w, cchar_t *c);
chtype winch(WINDOW *w);
int winnstr(WINDOW *w, char *s, int n);
int winsch(WINDOW *w, chtype ch);
int winsnstr(WINDOW *w, const char *s, int n);
int wins_wch(WINDOW *w, const cchar_t *c);
int wins_nwstr(WINDOW *w, const int *s, int n);
int wdelch(WINDOW *w);
int wmove(WINDOW *w, int y, int x);
int wclrtoeol(WINDOW *w);
int wclrtobot(WINDOW *w);
int wclear(WINDOW *w);
int wscrl(WINDOW *w, int n);
int wsetscrreg(WINDOW *w, int top, int bot);
int winsdelln(WINDOW *w, int n);
int wborder(WINDOW *w, chtype ls, chtype rs, chtype ts, chtype bs, chtype tl, chtype tr, chtype bl, chtype br);
int whline(WINDOW *w, chtype ch, int n);
int wvline(WINDOW *w, chtype ch, int n);
int wchgat(WINDOW *w, int n, attr_t a, short pair, const void *opts);
int wattrset(WINDOW *w, int a);
int wattron(WINDOW *w, int a);
int wattroff(WINDOW *w, int a);
int wattr_on(WINDOW *w, attr_t a, void *o);
int wattr_off(WINDOW *w, attr_t a, void *o);
int wstandout(WINDOW *w);
int wstandend(WINDOW *w);
void wbkgdset(WINDOW *w, chtype c);
int wbkgd(WINDOW *w, chtype c);
int wtouchln(WINDOW *w, int y, int n, int changed);
int wnoutrefresh(WINDOW *w);
int doupdate(void);
int wrefresh(WINDOW *w);
void wtimeout(WINDOW *w, int ms);
int wgetch(WINDOW *w);
int wget_wch(WINDOW *w, int *wc);
int wgetnstr(WINDOW *w, char *s, int n);
int setcchar(cchar_t *c, const int *wch, attr_t a, short pair, const void *opts);
int getcchar(const cchar_t *c, int *wch, attr_t *a, short *pair, void *opts);
char *unctrl(chtype c);
char erasechar(void);
char killchar(void);
attr_t termattrs(void);
int pair_content(short p, short *fg, short *bg);
int putp(const char *s);
char *tparm(const char *s, long p1, long p2, long p3, long p4, long p5, long p6, long p7, long p8, long p9);
int putwin(WINDOW *w, FILE *f);
WINDOW *getwin(FILE *f);
int copywin(const WINDOW *s, WINDOW *d, int sy, int sx, int dy0, int dx0, int dy1, int dx1, int over);
int prefresh(WINDOW *p, int py, int px, int sy0, int sx0, int sy1, int sx1);

static void toca(WINDOW *w, int y) {
    if (y >= 0 && y <= w->_maxy) w->touched[y] = 1;
    for (WINDOW *p = w->_parent; p; y += w->_pary, w = p, p = p->_parent)
        if (y + w->_pary <= p->_maxy) p->touched[y + w->_pary] = 1;
}
/* o mesmo cálculo de atributo/fundo do render() de curses_mos.c */
static chtype com_fundo(WINDOW *w, chtype ch) {
    chtype a = (ch & A_ATTRS) | w->_attrs;
    if (!(a & A_COLOR)) a |= w->_bkgd & A_COLOR;
    a |= w->_bkgd & (A_ATTRS & ~A_COLOR);
    if ((ch & A_CHARTEXT) == ' ' && (w->_bkgd & A_CHARTEXT) != ' ') ch = (ch & ~A_CHARTEXT) | (w->_bkgd & A_CHARTEXT);
    return (ch & A_CHARTEXT) | a;
}
/* cchar_t -> célula: o caractere de 8 bits vai no chtype e o ponto de código largo à parte */
static void cel_de_cchar(const cchar_t *c, chtype *ch, unsigned *wd) {
    unsigned u = (unsigned)c->chars[0];
    *ch = (u < 0x80 ? u : '?') | (c->attr & A_ATTRS);
    *wd = u < 0x80 ? 0 : u;
}
static void cchar_de_cel(WINDOW *w, int y, int x, cchar_t *c) {
    memset(c, 0, sizeof *c);
    chtype v = W(w, y, x);
    unsigned wd = WW(w, y, x);
    c->chars[0] = (int)(wd ? wd : (v & A_CHARTEXT));
    c->attr = v & A_ATTRS;
    c->ext_color = (int)PAIR_OF(v);
}

/* ---------------------------------------------------------------- escrita sem mover o cursor */
int waddchnstr(WINDOW *w, const chtype *s, int n) {
    if (!w || !s) return ERR;
    int y = w->_cury;
    for (int i = 0, x = w->_curx; x <= w->_maxx && s[i] && (n < 0 || i < n); i++, x++) { W(w, y, x) = s[i]; WW(w, y, x) = 0; }
    toca(w, y);
    return OK;
}
int waddchstr(WINDOW *w, const chtype *s) { return waddchnstr(w, s, -1); }
int wadd_wchnstr(WINDOW *w, const cchar_t *s, int n) {
    if (!w || !s) return ERR;
    int y = w->_cury;
    for (int i = 0, x = w->_curx; x <= w->_maxx && s[i].chars[0] && (n < 0 || i < n); i++, x++) {
        chtype ch; unsigned wd;
        cel_de_cchar(&s[i], &ch, &wd);
        W(w, y, x) = ch; WW(w, y, x) = wd;
    }
    toca(w, y);
    return OK;
}
int wadd_wchstr(WINDOW *w, const cchar_t *s) { return wadd_wchnstr(w, s, -1); }
int waddwstr(WINDOW *w, const wchar_t_ *s) { return waddnwstr(w, s, -1); }
int wecho_wchar(WINDOW *w, const cchar_t *c) { int r = wadd_wch(w, c); wrefresh(w); return r; }
int pecho_wchar(WINDOW *p, const cchar_t *c) { return wadd_wch(p, c); }

/* ---------------------------------------------------------------- leitura das células */
int winchnstr(WINDOW *w, chtype *s, int n) {
    if (!w || !s) return ERR;
    int k = 0;
    for (int x = w->_curx; x <= w->_maxx && (n < 0 || k < n); x++) s[k++] = W(w, w->_cury, x);
    s[k] = 0;
    return k;
}
int winchstr(WINDOW *w, chtype *s) { return winchnstr(w, s, -1); }
int winstr(WINDOW *w, char *s) { return winnstr(w, s, -1); }
int win_wchnstr(WINDOW *w, cchar_t *s, int n) {
    if (!w || !s) return ERR;
    int k = 0;
    for (int x = w->_curx; x <= w->_maxx && (n < 0 || k < n); x++) cchar_de_cel(w, w->_cury, x, &s[k++]);
    memset(&s[k], 0, sizeof s[k]);
    return OK;
}
int win_wchstr(WINDOW *w, cchar_t *s) { return win_wchnstr(w, s, -1); }
int winnwstr(WINDOW *w, wchar_t_ *s, int n) {
    if (!w || !s) return ERR;
    int k = 0;
    for (int x = w->_curx; x <= w->_maxx && (n < 0 || k < n); x++) {
        unsigned wd = WW(w, w->_cury, x);
        s[k++] = (wchar_t_)(wd ? wd : (W(w, w->_cury, x) & A_CHARTEXT));
    }
    s[k] = 0;
    return k;
}
int winwstr(WINDOW *w, wchar_t_ *s) { return winnwstr(w, s, -1) == ERR ? ERR : OK; }

/* ---------------------------------------------------------------- inserção e linhas */
int winsstr(WINDOW *w, const char *s) { return winsnstr(w, s, -1); }
int wins_wstr(WINDOW *w, const wchar_t_ *s) { return wins_nwstr(w, s, -1); }
int winsertln(WINDOW *w) { return winsdelln(w, 1); }
int wdeleteln(WINDOW *w) { return winsdelln(w, -1); }

/* ---------------------------------------------------------------- atributos, fundo largo, bordas largas */
int wattr_get(WINDOW *w, attr_t *a, short *pair, void *o) {
    (void)o;
    if (!w) return ERR;
    if (a) *a = w->_attrs;
    if (pair) *pair = (short)PAIR_OF(w->_attrs);
    return OK;
}
int wattr_set(WINDOW *w, attr_t a, short pair, void *o) {
    (void)o;
    if (!w) return ERR;
    w->_attrs = (a & ~A_COLOR) | ((attr_t)(pair & 0xff) << 8);
    return OK;
}
int wcolor_set(WINDOW *w, short pair, void *o) {
    (void)o;
    if (!w || pair < 0) return ERR;
    w->_attrs = (w->_attrs & ~A_COLOR) | ((attr_t)(pair & 0xff) << 8);
    return OK;
}
static chtype chtype_de_cchar(const cchar_t *c) {
    unsigned u = (unsigned)c->chars[0];
    return (u && u < 0x80 ? u : ' ') | (c->attr & A_ATTRS);
}
void wbkgrndset(WINDOW *w, const cchar_t *c) { if (w && c) wbkgdset(w, chtype_de_cchar(c)); }
int wbkgrnd(WINDOW *w, const cchar_t *c) { return w && c ? wbkgd(w, chtype_de_cchar(c)) : ERR; }
int wgetbkgrnd(WINDOW *w, cchar_t *c) {
    if (!w || !c) return ERR;
    memset(c, 0, sizeof *c);
    c->chars[0] = (int)(w->_bkgd & A_CHARTEXT);
    c->attr = w->_bkgd & A_ATTRS;
    c->ext_color = (int)PAIR_OF(w->_bkgd);
    return OK;
}
static void cel_larga(WINDOW *w, int y, int x, const cchar_t *c) {
    chtype ch; unsigned wd;
    cel_de_cchar(c, &ch, &wd);
    W(w, y, x) = com_fundo(w, ch);
    WW(w, y, x) = wd;
}
int whline_set(WINDOW *w, const cchar_t *c, int n) {
    if (!w) return ERR;
    if (!c) return whline(w, 0, n);
    for (int x = w->_curx; x <= w->_maxx && n-- > 0; x++) cel_larga(w, w->_cury, x, c);
    toca(w, w->_cury);
    return OK;
}
int wvline_set(WINDOW *w, const cchar_t *c, int n) {
    if (!w) return ERR;
    if (!c) return wvline(w, 0, n);
    for (int y = w->_cury; y <= w->_maxy && n-- > 0; y++) { cel_larga(w, y, w->_curx, c); toca(w, y); }
    return OK;
}
int wborder_set(WINDOW *w, const cchar_t *ls, const cchar_t *rs, const cchar_t *ts, const cchar_t *bs,
                const cchar_t *tl, const cchar_t *tr, const cchar_t *bl, const cchar_t *br) {
    if (!w) return ERR;
    wborder(w, 0, 0, 0, 0, 0, 0, 0, 0);                  /* os lados nulos ficam com o traço do ACS */
    int H = w->_maxy, X = w->_maxx;
    for (int x = 1; x < X; x++) { if (ts) cel_larga(w, 0, x, ts); if (bs) cel_larga(w, H, x, bs); }
    for (int y = 1; y < H; y++) { if (ls) cel_larga(w, y, 0, ls); if (rs) cel_larga(w, y, X, rs); }
    if (tl) cel_larga(w, 0, 0, tl);
    if (tr) cel_larga(w, 0, X, tr);
    if (bl) cel_larga(w, H, 0, bl);
    if (br) cel_larga(w, H, X, br);
    for (int y = 0; y <= H; y++) toca(w, y);
    return OK;
}
int box(WINDOW *w, chtype v, chtype h) { return wborder(w, v, v, h, h, 0, 0, 0, 0); }
int box_set(WINDOW *w, const cchar_t *v, const cchar_t *h) { return wborder_set(w, v, v, h, h, 0, 0, 0, 0); }
wchar_t_ *wunctrl(cchar_t *c) {
    static wchar_t_ b[8];
    if (!c) return 0;
    unsigned u = (unsigned)c->chars[0];
    if (u < 0x80) {
        const char *s = unctrl(u);
        int i = 0;
        for (; s && s[i] && i < 7; i++) b[i] = (unsigned char)s[i];
        b[i] = 0;
    } else { b[0] = (wchar_t_)u; b[1] = 0; }
    return b;
}

/* ---------------------------------------------------------------- consultas da janela */
unsigned char is_cleared(const WINDOW *w) { return w && w->_clear; }
unsigned char is_idcok(const WINDOW *w) { return w && w->_idcok; }
unsigned char is_idlok(const WINDOW *w) { return w && w->_idlok; }
unsigned char is_immedok(const WINDOW *w) { return w && w->_immed; }
unsigned char is_keypad(const WINDOW *w) { return w && w->_use_keypad; }
unsigned char is_nodelay(const WINDOW *w) { return w && w->_delay == 0; }
unsigned char is_notimeout(const WINDOW *w) { return w && w->_notimeout; }
unsigned char is_pad(const WINDOW *w) { return w && w->pad; }
unsigned char is_scrollok(const WINDOW *w) { return w && w->_scroll; }
unsigned char is_subwin(const WINDOW *w) { return w && w->_parent; }
unsigned char is_syncok(const WINDOW *w) { return w && w->_sync; }
WINDOW *wgetparent(const WINDOW *w) { return w ? w->_parent : 0; }
int wgetscrreg(const WINDOW *w, int *top, int *bot) {
    if (!w) return ERR;
    if (top) *top = w->_regtop;
    if (bot) *bot = w->_regbottom;
    return OK;
}
int wgetdelay(const WINDOW *w) { return w ? w->_delay : 0; }
int touchwin(WINDOW *w) { return w ? wtouchln(w, 0, w->_maxy + 1, 1) : ERR; }
int touchline(WINDOW *w, int y, int n) { return wtouchln(w, y, n, 1); }
int untouchwin(WINDOW *w) { return w ? wtouchln(w, 0, w->_maxy + 1, 0) : ERR; }
int scroll(WINDOW *w) { return wscrl(w, 1); }
/* coordenadas do terminal <-> da janela */
unsigned char wmouse_trafo(const WINDOW *w, int *y, int *x, unsigned char to_screen) {
    if (!w || !y || !x) return 0;
    int yy = *y, xx = *x;
    if (to_screen) {
        yy += w->_begy; xx += w->_begx;
        if (yy < 0 || xx < 0 || yy >= LINES || xx >= COLS) return 0;
    } else {
        yy -= w->_begy; xx -= w->_begx;
        if (yy < 0 || xx < 0 || yy > w->_maxy || xx > w->_maxx) return 0;
    }
    *y = yy; *x = xx;
    return 1;
}
unsigned char mouse_trafo(int *y, int *x, unsigned char to_screen) { return wmouse_trafo(stdscr, y, x, to_screen); }
unsigned char has_mouse(void) { return 0; }          /* o terminal do mOS não manda eventos de mouse (mousemask devolve 0) */
int get_escdelay(void) { return ESCDELAY; }

/* ---------------------------------------------------------------- printw / scanw */
int vw_printw(WINDOW *w, const char *fmt, va_list ap) {
    if (!w || !fmt) return ERR;
    char pilha[512];
    va_list c;
    va_copy(c, ap);
    int n = vsnprintf(pilha, sizeof pilha, fmt, c);
    va_end(c);
    if (n < 0) return ERR;
    if ((size_t)n < sizeof pilha) return waddnstr(w, pilha, n);
    char *b = malloc((size_t)n + 1);
    if (!b) return ERR;
    vsnprintf(b, (size_t)n + 1, fmt, ap);
    int r = waddnstr(w, b, n);
    free(b);
    return r;
}
int vwprintw(WINDOW *w, const char *fmt, va_list ap) { return vw_printw(w, fmt, ap); }
int wprintw(WINDOW *w, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vw_printw(w, fmt, ap); va_end(ap); return r; }
int printw(const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vw_printw(stdscr, fmt, ap); va_end(ap); return r; }
int mvwprintw(WINDOW *w, int y, int x, const char *fmt, ...) {
    if (wmove(w, y, x) == ERR) return ERR;
    va_list ap; va_start(ap, fmt); int r = vw_printw(w, fmt, ap); va_end(ap); return r;
}
int mvprintw(int y, int x, const char *fmt, ...) {
    if (wmove(stdscr, y, x) == ERR) return ERR;
    va_list ap; va_start(ap, fmt); int r = vw_printw(stdscr, fmt, ap); va_end(ap); return r;
}
int vw_scanw(WINDOW *w, const char *fmt, va_list ap) {
    if (!w || !fmt) return ERR;
    char b[512];
    if (wgetnstr(w, b, (int)sizeof b - 1) == ERR) return ERR;
    int r = vsscanf(b, fmt, ap);
    return r < 0 ? ERR : r;
}
int vwscanw(WINDOW *w, const char *fmt, va_list ap) { return vw_scanw(w, fmt, ap); }
int wscanw(WINDOW *w, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vw_scanw(w, fmt, ap); va_end(ap); return r; }
int scanw(const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vw_scanw(stdscr, fmt, ap); va_end(ap); return r; }
int mvwscanw(WINDOW *w, int y, int x, const char *fmt, ...) {
    if (wmove(w, y, x) == ERR) return ERR;
    va_list ap; va_start(ap, fmt); int r = vw_scanw(w, fmt, ap); va_end(ap); return r;
}
int mvscanw(int y, int x, const char *fmt, ...) {
    if (wmove(stdscr, y, x) == ERR) return ERR;
    va_list ap; va_start(ap, fmt); int r = vw_scanw(stdscr, fmt, ap); va_end(ap); return r;
}

/* ---------------------------------------------------------------- leitura de linha */
int wgetstr(WINDOW *w, char *s) { return wgetnstr(w, s, -1); }
int wgetn_wstr(WINDOW *w, wint_t_ *s, int n) {
    if (!w || !s) return ERR;
    int k = 0;
    wchar_t_ er = (unsigned char)erasechar(), kl = (unsigned char)killchar();
    for (;;) {
        int c = 0, r = wget_wch(w, &c);
        if (r == ERR) { if (w->_delay >= 0) break; continue; }
        if (r == KEY_CODE_YES) {
            if (c == KEY_ENTER) break;
            if (c == KEY_BACKSPACE && k) k--;
            continue;
        }
        if (c == '\n' || c == '\r') break;
        if ((c == er || c == 8 || c == 127) && k) { k--; continue; }
        if (c == kl) { k = 0; continue; }
        if (n < 0 || k < n) s[k++] = c;
    }
    s[k] = 0;
    return OK;
}
int wget_wstr(WINDOW *w, wint_t_ *s) { return wgetn_wstr(w, s, -1); }
int erasewchar(wchar_t_ *c) { if (!c) return ERR; *c = (unsigned char)erasechar(); return OK; }
int killwchar(wchar_t_ *c) { if (!c) return ERR; *c = (unsigned char)killchar(); return OK; }
const char *key_name(wchar_t_ c) {
    static char b[8];
    unsigned u = (unsigned)c;
    if (u < 32) { b[0] = '^'; b[1] = (char)(u + 64); b[2] = 0; return b; }
    if (u == 127) return "^?";
    if (u < 0x80) { b[0] = (char)u; b[1] = 0; return b; }
    if (u < 0x800) { b[0] = (char)(0xC0 | u >> 6); b[1] = (char)(0x80 | (u & 63)); b[2] = 0; return b; }
    if (u < 0x10000) { b[0] = (char)(0xE0 | u >> 12); b[1] = (char)(0x80 | ((u >> 6) & 63)); b[2] = (char)(0x80 | (u & 63)); b[3] = 0; return b; }
    if (u < 0x110000) { b[0] = (char)(0xF0 | u >> 18); b[1] = (char)(0x80 | ((u >> 12) & 63)); b[2] = (char)(0x80 | ((u >> 6) & 63)); b[3] = (char)(0x80 | (u & 63)); b[4] = 0; return b; }
    return 0;
}

/* ---------------------------------------------------------------- formas sobre a stdscr */
int addch(chtype c) { return waddch(stdscr, c); }
int addchnstr(const chtype *s, int n) { return waddchnstr(stdscr, s, n); }
int addchstr(const chtype *s) { return waddchnstr(stdscr, s, -1); }
int addnstr(const char *s, int n) { return waddnstr(stdscr, s, n); }
int addstr(const char *s) { return waddnstr(stdscr, s, -1); }
int addnwstr(const wchar_t_ *s, int n) { return waddnwstr(stdscr, s, n); }
int addwstr(const wchar_t_ *s) { return waddnwstr(stdscr, s, -1); }
int add_wch(const cchar_t *c) { return wadd_wch(stdscr, c); }
int add_wchnstr(const cchar_t *s, int n) { return wadd_wchnstr(stdscr, s, n); }
int add_wchstr(const cchar_t *s) { return wadd_wchnstr(stdscr, s, -1); }
int attr_get(attr_t *a, short *p, void *o) { return wattr_get(stdscr, a, p, o); }
int attr_off(attr_t a, void *o) { return wattr_off(stdscr, a, o); }
int attr_on(attr_t a, void *o) { return wattr_on(stdscr, a, o); }
int attr_set(attr_t a, short p, void *o) { return wattr_set(stdscr, a, p, o); }
int attroff(int a) { return wattroff(stdscr, a); }
int attron(int a) { return wattron(stdscr, a); }
int attrset(int a) { return wattrset(stdscr, a); }
int bkgd(chtype c) { return wbkgd(stdscr, c); }
void bkgdset(chtype c) { wbkgdset(stdscr, c); }
int bkgrnd(const cchar_t *c) { return wbkgrnd(stdscr, c); }
void bkgrndset(const cchar_t *c) { wbkgrndset(stdscr, c); }
int getbkgrnd(cchar_t *c) { return wgetbkgrnd(stdscr, c); }
int border(chtype ls, chtype rs, chtype ts, chtype bs, chtype tl, chtype tr, chtype bl, chtype br) { return wborder(stdscr, ls, rs, ts, bs, tl, tr, bl, br); }
int border_set(const cchar_t *ls, const cchar_t *rs, const cchar_t *ts, const cchar_t *bs, const cchar_t *tl, const cchar_t *tr,
               const cchar_t *bl, const cchar_t *br) { return wborder_set(stdscr, ls, rs, ts, bs, tl, tr, bl, br); }
int chgat(int n, attr_t a, short p, const void *o) { return wchgat(stdscr, n, a, p, o); }
int clear(void) { return wclear(stdscr); }
int clrtobot(void) { return wclrtobot(stdscr); }
int clrtoeol(void) { return wclrtoeol(stdscr); }
int color_set(short p, void *o) { return wcolor_set(stdscr, p, o); }
int delch(void) { return wdelch(stdscr); }
int deleteln(void) { return winsdelln(stdscr, -1); }
int echochar(chtype c) { int r = waddch(stdscr, c); wrefresh(stdscr); return r; }
int echo_wchar(const cchar_t *c) { return wecho_wchar(stdscr, c); }
int getch(void) { return wgetch(stdscr); }
int get_wch(wint_t_ *c) { return wget_wch(stdscr, c); }
int getnstr(char *s, int n) { return wgetnstr(stdscr, s, n); }
int getstr(char *s) { return wgetnstr(stdscr, s, -1); }
int getn_wstr(wint_t_ *s, int n) { return wgetn_wstr(stdscr, s, n); }
int get_wstr(wint_t_ *s) { return wgetn_wstr(stdscr, s, -1); }
int hline(chtype c, int n) { return whline(stdscr, c, n); }
int hline_set(const cchar_t *c, int n) { return whline_set(stdscr, c, n); }
int vline(chtype c, int n) { return wvline(stdscr, c, n); }
int vline_set(const cchar_t *c, int n) { return wvline_set(stdscr, c, n); }
int in_wch(cchar_t *c) { return win_wch(stdscr, c); }
int in_wchnstr(cchar_t *s, int n) { return win_wchnstr(stdscr, s, n); }
int in_wchstr(cchar_t *s) { return win_wchnstr(stdscr, s, -1); }
chtype inch(void) { return winch(stdscr); }
int inchnstr(chtype *s, int n) { return winchnstr(stdscr, s, n); }
int inchstr(chtype *s) { return winchnstr(stdscr, s, -1); }
int innstr(char *s, int n) { return winnstr(stdscr, s, n); }
int instr(char *s) { return winnstr(stdscr, s, -1); }
int innwstr(wchar_t_ *s, int n) { return winnwstr(stdscr, s, n); }
int inwstr(wchar_t_ *s) { return winwstr(stdscr, s); }
int ins_nwstr(const wchar_t_ *s, int n) { return wins_nwstr(stdscr, s, n); }
int ins_wch(const cchar_t *c) { return wins_wch(stdscr, c); }
int ins_wstr(const wchar_t_ *s) { return wins_nwstr(stdscr, s, -1); }
int insch(chtype c) { return winsch(stdscr, c); }
int insdelln(int n) { return winsdelln(stdscr, n); }
int insertln(void) { return winsdelln(stdscr, 1); }
int insnstr(const char *s, int n) { return winsnstr(stdscr, s, n); }
int insstr(const char *s) { return winsnstr(stdscr, s, -1); }
int move(int y, int x) { return wmove(stdscr, y, x); }
int refresh(void) { return wrefresh(stdscr); }
int scrl(int n) { return wscrl(stdscr, n); }
int setscrreg(int t, int b) { return wsetscrreg(stdscr, t, b); }
int standend(void) { return wstandend(stdscr); }
int standout(void) { return wstandout(stdscr); }
void timeout(int ms) { wtimeout(stdscr, ms); }

/* ---------------------------------------------------------------- mv e mvw */
#define MVW(w, y, x) if (wmove((w), (y), (x)) == ERR) return ERR
int mvwaddch(WINDOW *w, int y, int x, chtype c) { MVW(w, y, x); return waddch(w, c); }
int mvwaddchnstr(WINDOW *w, int y, int x, const chtype *s, int n) { MVW(w, y, x); return waddchnstr(w, s, n); }
int mvwaddchstr(WINDOW *w, int y, int x, const chtype *s) { MVW(w, y, x); return waddchnstr(w, s, -1); }
int mvwaddnwstr(WINDOW *w, int y, int x, const wchar_t_ *s, int n) { MVW(w, y, x); return waddnwstr(w, s, n); }
int mvwaddwstr(WINDOW *w, int y, int x, const wchar_t_ *s) { MVW(w, y, x); return waddnwstr(w, s, -1); }
int mvwadd_wch(WINDOW *w, int y, int x, const cchar_t *c) { MVW(w, y, x); return wadd_wch(w, c); }
int mvwadd_wchnstr(WINDOW *w, int y, int x, const cchar_t *s, int n) { MVW(w, y, x); return wadd_wchnstr(w, s, n); }
int mvwadd_wchstr(WINDOW *w, int y, int x, const cchar_t *s) { MVW(w, y, x); return wadd_wchnstr(w, s, -1); }
int mvwchgat(WINDOW *w, int y, int x, int n, attr_t a, short p, const void *o) { MVW(w, y, x); return wchgat(w, n, a, p, o); }
int mvwdelch(WINDOW *w, int y, int x) { MVW(w, y, x); return wdelch(w); }
int mvwgetch(WINDOW *w, int y, int x) { MVW(w, y, x); return wgetch(w); }
int mvwget_wch(WINDOW *w, int y, int x, wint_t_ *c) { MVW(w, y, x); return wget_wch(w, c); }
int mvwgetnstr(WINDOW *w, int y, int x, char *s, int n) { MVW(w, y, x); return wgetnstr(w, s, n); }
int mvwgetstr(WINDOW *w, int y, int x, char *s) { MVW(w, y, x); return wgetnstr(w, s, -1); }
int mvwgetn_wstr(WINDOW *w, int y, int x, wint_t_ *s, int n) { MVW(w, y, x); return wgetn_wstr(w, s, n); }
int mvwget_wstr(WINDOW *w, int y, int x, wint_t_ *s) { MVW(w, y, x); return wgetn_wstr(w, s, -1); }
int mvwhline(WINDOW *w, int y, int x, chtype c, int n) { MVW(w, y, x); return whline(w, c, n); }
int mvwhline_set(WINDOW *w, int y, int x, const cchar_t *c, int n) { MVW(w, y, x); return whline_set(w, c, n); }
int mvwvline(WINDOW *w, int y, int x, chtype c, int n) { MVW(w, y, x); return wvline(w, c, n); }
int mvwvline_set(WINDOW *w, int y, int x, const cchar_t *c, int n) { MVW(w, y, x); return wvline_set(w, c, n); }
chtype mvwinch(WINDOW *w, int y, int x) { if (wmove(w, y, x) == ERR) return (chtype)ERR; return winch(w); }
int mvwinchnstr(WINDOW *w, int y, int x, chtype *s, int n) { MVW(w, y, x); return winchnstr(w, s, n); }
int mvwinchstr(WINDOW *w, int y, int x, chtype *s) { MVW(w, y, x); return winchnstr(w, s, -1); }
int mvwinnstr(WINDOW *w, int y, int x, char *s, int n) { MVW(w, y, x); return winnstr(w, s, n); }
int mvwinstr(WINDOW *w, int y, int x, char *s) { MVW(w, y, x); return winnstr(w, s, -1); }
int mvwin_wch(WINDOW *w, int y, int x, cchar_t *c) { MVW(w, y, x); return win_wch(w, c); }
int mvwin_wchnstr(WINDOW *w, int y, int x, cchar_t *s, int n) { MVW(w, y, x); return win_wchnstr(w, s, n); }
int mvwin_wchstr(WINDOW *w, int y, int x, cchar_t *s) { MVW(w, y, x); return win_wchnstr(w, s, -1); }
int mvwinnwstr(WINDOW *w, int y, int x, wchar_t_ *s, int n) { MVW(w, y, x); return winnwstr(w, s, n); }
int mvwinwstr(WINDOW *w, int y, int x, wchar_t_ *s) { MVW(w, y, x); return winwstr(w, s); }
int mvwinsch(WINDOW *w, int y, int x, chtype c) { MVW(w, y, x); return winsch(w, c); }
int mvwinsnstr(WINDOW *w, int y, int x, const char *s, int n) { MVW(w, y, x); return winsnstr(w, s, n); }
int mvwinsstr(WINDOW *w, int y, int x, const char *s) { MVW(w, y, x); return winsnstr(w, s, -1); }
int mvwins_nwstr(WINDOW *w, int y, int x, const wchar_t_ *s, int n) { MVW(w, y, x); return wins_nwstr(w, s, n); }
int mvwins_wch(WINDOW *w, int y, int x, const cchar_t *c) { MVW(w, y, x); return wins_wch(w, c); }
int mvwins_wstr(WINDOW *w, int y, int x, const wchar_t_ *s) { MVW(w, y, x); return wins_nwstr(w, s, -1); }
int mvaddch(int y, int x, chtype c) { return mvwaddch(stdscr, y, x, c); }
int mvaddchnstr(int y, int x, const chtype *s, int n) { return mvwaddchnstr(stdscr, y, x, s, n); }
int mvaddchstr(int y, int x, const chtype *s) { return mvwaddchnstr(stdscr, y, x, s, -1); }
int mvaddnstr(int y, int x, const char *s, int n) { MVW(stdscr, y, x); return waddnstr(stdscr, s, n); }
int mvaddstr(int y, int x, const char *s) { MVW(stdscr, y, x); return waddnstr(stdscr, s, -1); }
int mvaddnwstr(int y, int x, const wchar_t_ *s, int n) { return mvwaddnwstr(stdscr, y, x, s, n); }
int mvaddwstr(int y, int x, const wchar_t_ *s) { return mvwaddnwstr(stdscr, y, x, s, -1); }
int mvadd_wch(int y, int x, const cchar_t *c) { return mvwadd_wch(stdscr, y, x, c); }
int mvadd_wchnstr(int y, int x, const cchar_t *s, int n) { return mvwadd_wchnstr(stdscr, y, x, s, n); }
int mvadd_wchstr(int y, int x, const cchar_t *s) { return mvwadd_wchnstr(stdscr, y, x, s, -1); }
int mvchgat(int y, int x, int n, attr_t a, short p, const void *o) { return mvwchgat(stdscr, y, x, n, a, p, o); }
int mvdelch(int y, int x) { return mvwdelch(stdscr, y, x); }
int mvgetch(int y, int x) { return mvwgetch(stdscr, y, x); }
int mvget_wch(int y, int x, wint_t_ *c) { return mvwget_wch(stdscr, y, x, c); }
int mvgetnstr(int y, int x, char *s, int n) { return mvwgetnstr(stdscr, y, x, s, n); }
int mvgetstr(int y, int x, char *s) { return mvwgetnstr(stdscr, y, x, s, -1); }
int mvgetn_wstr(int y, int x, wint_t_ *s, int n) { return mvwgetn_wstr(stdscr, y, x, s, n); }
int mvget_wstr(int y, int x, wint_t_ *s) { return mvwgetn_wstr(stdscr, y, x, s, -1); }
int mvhline(int y, int x, chtype c, int n) { return mvwhline(stdscr, y, x, c, n); }
int mvhline_set(int y, int x, const cchar_t *c, int n) { return mvwhline_set(stdscr, y, x, c, n); }
int mvvline(int y, int x, chtype c, int n) { return mvwvline(stdscr, y, x, c, n); }
int mvvline_set(int y, int x, const cchar_t *c, int n) { return mvwvline_set(stdscr, y, x, c, n); }
chtype mvinch(int y, int x) { return mvwinch(stdscr, y, x); }
int mvinchnstr(int y, int x, chtype *s, int n) { return mvwinchnstr(stdscr, y, x, s, n); }
int mvinchstr(int y, int x, chtype *s) { return mvwinchnstr(stdscr, y, x, s, -1); }
int mvinnstr(int y, int x, char *s, int n) { return mvwinnstr(stdscr, y, x, s, n); }
int mvinstr(int y, int x, char *s) { return mvwinnstr(stdscr, y, x, s, -1); }
int mvin_wch(int y, int x, cchar_t *c) { return mvwin_wch(stdscr, y, x, c); }
int mvin_wchnstr(int y, int x, cchar_t *s, int n) { return mvwin_wchnstr(stdscr, y, x, s, n); }
int mvin_wchstr(int y, int x, cchar_t *s) { return mvwin_wchnstr(stdscr, y, x, s, -1); }
int mvinnwstr(int y, int x, wchar_t_ *s, int n) { return mvwinnwstr(stdscr, y, x, s, n); }
int mvinwstr(int y, int x, wchar_t_ *s) { return mvwinwstr(stdscr, y, x, s); }
int mvinsch(int y, int x, chtype c) { return mvwinsch(stdscr, y, x, c); }
int mvinsnstr(int y, int x, const char *s, int n) { return mvwinsnstr(stdscr, y, x, s, n); }
int mvinsstr(int y, int x, const char *s) { return mvwinsnstr(stdscr, y, x, s, -1); }
int mvins_nwstr(int y, int x, const wchar_t_ *s, int n) { return mvwins_nwstr(stdscr, y, x, s, n); }
int mvins_wch(int y, int x, const cchar_t *c) { return mvwins_wch(stdscr, y, x, c); }
int mvins_wstr(int y, int x, const wchar_t_ *s) { return mvwins_nwstr(stdscr, y, x, s, -1); }
#undef MVW

/* ---------------------------------------------------------------- vídeo e cursor */
static int saida_padrao(int c) { char ch = (char)c; return write(1, &ch, 1) == 1 ? c : -1; }
/* SGR do xterm para os atributos e o par de cor */
static void monta_sgr(char *b, size_t n, attr_t a, short pair) {
    size_t o = 0;
    o += (size_t)snprintf(b + o, n - o, "\x1b[0");
    if (a & (A_BOLD | A_STANDOUT)) o += (size_t)snprintf(b + o, n - o, ";1");
    if (a & A_DIM) o += (size_t)snprintf(b + o, n - o, ";2");
    if (a & A_UNDERLINE) o += (size_t)snprintf(b + o, n - o, ";4");
    if (a & A_BLINK) o += (size_t)snprintf(b + o, n - o, ";5");
    if (a & (A_REVERSE | A_STANDOUT)) o += (size_t)snprintf(b + o, n - o, ";7");
    if (a & A_INVIS) o += (size_t)snprintf(b + o, n - o, ";8");
    short fg = -1, bg = -1;
    if (pair > 0 && COLORS && pair_content(pair, &fg, &bg) == OK) {
        if (fg >= 0) o += (size_t)snprintf(b + o, n - o, fg < 8 ? ";%d" : fg < 16 ? ";%d" : ";38;5;%d", fg < 8 ? 30 + fg : fg < 16 ? 90 + fg - 8 : fg);
        if (bg >= 0) o += (size_t)snprintf(b + o, n - o, bg < 8 ? ";%d" : bg < 16 ? ";%d" : ";48;5;%d", bg < 8 ? 40 + bg : bg < 16 ? 100 + bg - 8 : bg);
    }
    snprintf(b + o, n - o, "m%s", (a & A_ALTCHARSET) ? "\x1b(0" : "\x1b(B");
}
int vid_puts(attr_t a, short pair, void *o, int (*saida)(int)) {
    (void)o;
    char b[96];
    monta_sgr(b, sizeof b, a, pair);
    if (!saida) saida = saida_padrao;
    for (const char *p = b; *p; p++) saida((unsigned char)*p);
    return OK;
}
int vid_attr(attr_t a, short pair, void *o) { return vid_puts(a, pair, o, 0); }
int vidputs(chtype a, int (*saida)(int)) { return vid_puts(a & A_ATTRS & ~A_COLOR, (short)PAIR_OF(a), 0, saida); }
int vidattr(chtype a) { return vidputs(a, 0); }
attr_t term_attrs(void) { return termattrs(); }
int mvcur(int oy, int ox, int ny, int nx) {
    (void)oy; (void)ox;
    if (ny < 0 || nx < 0 || ny >= LINES || nx >= COLS) return ERR;
    char b[32];
    snprintf(b, sizeof b, "\x1b[%d;%dH", ny + 1, nx + 1);
    return putp(b);
}
/* impressora do terminal: mc5 (liga) e mc4 (desliga) do xterm */
int mcprint(char *dados, int n) {
    if (!dados || n < 0) return ERR;
    putp("\x1b[5i");
    long k = n ? write(1, dados, (unsigned long)n) : 0;
    putp("\x1b[4i");
    return k < 0 ? ERR : (int)k;
}
/* tiparm_s: a máscara diz quais parâmetros são cadeias (no x86_64 e no arm64 ambos ocupam 8 bytes no va_list) */
char *tiparm_s(int esperados, int mascara, const char *s, ...) {
    if (!s || esperados < 0 || esperados > 9) return 0;
    long p[9] = {0};
    va_list ap;
    va_start(ap, s);
    for (int i = 0; i < esperados; i++) p[i] = (mascara & (1 << i)) ? (long)(uintptr_t)va_arg(ap, char *) : va_arg(ap, long);
    va_end(ap);
    return tparm(s, p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]);
}

/* ---------------------------------------------------------------- tela em arquivo (formato do putwin) */
static int dump_de(WINDOW *w, const char *arq) {
    if (!w || !arq) return ERR;
    FILE *f = fopen(arq, "wb");
    if (!f) return ERR;
    int r = putwin(w, f);
    fclose(f);
    return r;
}
static int le_para(WINDOW *d, const char *arq) {
    if (!d || !arq) return ERR;
    FILE *f = fopen(arq, "rb");
    if (!f) return ERR;
    WINDOW *w = getwin(f);
    fclose(f);
    if (!w) return ERR;
    int y1 = w->_maxy < d->_maxy ? w->_maxy : d->_maxy, x1 = w->_maxx < d->_maxx ? w->_maxx : d->_maxx;
    int r = copywin(w, d, 0, 0, 0, 0, y1, x1, 0);
    delwin(w);
    return r;
}
int scr_dump(const char *arq) { return dump_de(curscr ? curscr : newscr, arq); }
int scr_restore(const char *arq) { int r = le_para(newscr, arq); if (r == OK && newscr) newscr->_clear = 1; return r; }
int scr_init(const char *arq) { return le_para(curscr, arq); }
int scr_set(const char *arq) { int r = scr_init(arq); return r == OK ? scr_restore(arq) : r; }

/* ---------------------------------------------------------------- opções globais */
static int g_nomes_ext = 1, g_legado, g_tioctl;
int use_extended_names(unsigned char b) { int o = g_nomes_ext; g_nomes_ext = b ? 1 : 0; return o; }
int use_legacy_coding(int nivel) { if (nivel < 0 || nivel > 2) return ERR; int o = g_legado; g_legado = nivel; return o; }
void use_tioctl(unsigned char b) { g_tioctl = b ? 1 : 0; }
typedef int (*cb_tela_t)(void *, void *);
typedef int (*cb_janela_t)(WINDOW *, void *);
int use_screen(void *tela, cb_tela_t f, void *dados) { return f ? f(tela, dados) : ERR; }
int use_window(WINDOW *w, cb_janela_t f, void *dados) { return f ? f(w, dados) : ERR; }
/* nofilter desfaz o filter(): volta a altura do terminal (TIOCGWINSZ / LINES do ambiente) */
void nofilter(void) {
    struct { unsigned short row, col, x, y; } ws = {0, 0, 0, 0};
    int l = 24;
    if (ioctl(1, 0x40087468, &ws) == 0 && ws.row) l = ws.row;
    const char *e = getenv("LINES");
    if (e && *e) { int v = 0; for (; *e >= '0' && *e <= '9'; e++) v = v * 10 + (*e - '0'); if (v) l = v; }
    LINES = l;
}
char ttytype[256] = "xterm-256color|xterm with 256 colors";

/* ---------------------------------------------------------------- tabela de teclas */
typedef struct { char *seq; int codigo; unsigned char ativo; } tecla_t;
static tecla_t g_teclas[160];
static int g_nteclas, g_teclas_ok;
static void teclas_base(void) {
    if (g_teclas_ok) return;
    g_teclas_ok = 1;
    static const struct { const char *s; int c; } base[] = {
        {"\x1bOA", 0403}, {"\x1b[A", 0403}, {"\x1bOB", 0402}, {"\x1b[B", 0402}, {"\x1bOD", 0404}, {"\x1b[D", 0404},
        {"\x1bOC", 0405}, {"\x1b[C", 0405}, {"\x1bOH", 0406}, {"\x1b[H", 0406}, {"\x1b[1~", 0406}, {"\x1bOF", 0550},
        {"\x1b[F", 0550}, {"\x1b[4~", 0550}, {"\x7f", 0407}, {"\x1b[3~", 0512}, {"\x1b[2~", 0513}, {"\x1b[6~", 0522},
        {"\x1b[5~", 0523}, {"\x1b[Z", 0541}, {"\x1bOP", 0411}, {"\x1bOQ", 0412}, {"\x1bOR", 0413}, {"\x1bOS", 0414},
        {"\x1b[15~", 0415}, {"\x1b[17~", 0416}, {"\x1b[18~", 0417}, {"\x1b[19~", 0420}, {"\x1b[20~", 0421},
        {"\x1b[21~", 0422}, {"\x1b[23~", 0423}, {"\x1b[24~", 0424}, {0, 0}};
    for (int i = 0; base[i].s && g_nteclas < 160; i++) {
        g_teclas[g_nteclas].seq = strdup(base[i].s);
        g_teclas[g_nteclas].codigo = base[i].c;
        g_teclas[g_nteclas].ativo = 1;
        g_nteclas++;
    }
}
int key_defined(const char *seq) {
    teclas_base();
    if (!seq || !*seq) return ERR;
    size_t n = strlen(seq);
    int prefixo = 0;
    for (int i = 0; i < g_nteclas; i++) {
        if (!g_teclas[i].seq || !g_teclas[i].ativo) continue;
        if (!strcmp(g_teclas[i].seq, seq)) return g_teclas[i].codigo;
        if (!strncmp(g_teclas[i].seq, seq, n)) prefixo = 1;
    }
    return prefixo ? -1 : 0;                         /* -1: a sequência é prefixo de outra */
}
int define_key(const char *seq, int codigo) {
    teclas_base();
    if (codigo <= 0 && !seq) return ERR;
    if (!seq) {                                       /* remove todas as definições do código */
        for (int i = 0; i < g_nteclas; i++) if (g_teclas[i].codigo == codigo) { free(g_teclas[i].seq); g_teclas[i].seq = 0; }
        return OK;
    }
    for (int i = 0; i < g_nteclas; i++)
        if (g_teclas[i].seq && !strcmp(g_teclas[i].seq, seq)) {
            if (codigo <= 0) { free(g_teclas[i].seq); g_teclas[i].seq = 0; }
            else { g_teclas[i].codigo = codigo; g_teclas[i].ativo = 1; }
            return OK;
        }
    if (codigo <= 0) return ERR;
    int livre = -1;
    for (int i = 0; i < g_nteclas; i++) if (!g_teclas[i].seq) { livre = i; break; }
    if (livre < 0) { if (g_nteclas >= 160) return ERR; livre = g_nteclas++; }
    g_teclas[livre].seq = strdup(seq);
    if (!g_teclas[livre].seq) return ERR;
    g_teclas[livre].codigo = codigo;
    g_teclas[livre].ativo = 1;
    return OK;
}
char *keybound(int codigo, int qual) {
    teclas_base();
    for (int i = 0; i < g_nteclas; i++)
        if (g_teclas[i].seq && g_teclas[i].codigo == codigo && qual-- == 0) return strdup(g_teclas[i].seq);
    return 0;
}
int keyok(int codigo, unsigned char ativo) {
    teclas_base();
    int achou = 0;
    for (int i = 0; i < g_nteclas; i++) if (g_teclas[i].seq && g_teclas[i].codigo == codigo) { g_teclas[i].ativo = ativo ? 1 : 0; achou = 1; }
    return achou ? OK : ERR;
}

/* ---------------------------------------------------------------- nomes do terminfo (mesma ordem dos vetores de curses_mos.c) */
char *const boolcodes[] = {"bw", "am", "xb", "xs", "xn", "eo", "gn", "hc", "km", "hs", "in", "da", "db", "mi", "ms", "os",
                           "es", "xt", "hz", "ul", "xo", "nx", "5i", "HC", "NR", "NP", "ND", "cc", "ut", "hl", "YA", "YB",
                           "YC", "YD", "YE", "YF", "YG", 0};
char *const boolfnames[] = {"auto_left_margin", "auto_right_margin", "no_esc_ctlc", "ceol_standout_glitch", "eat_newline_glitch",
                            "erase_overstrike", "generic_type", "hard_copy", "has_meta_key", "has_status_line",
                            "insert_null_glitch", "memory_above", "memory_below", "move_insert_mode", "move_standout_mode",
                            "over_strike", "status_line_esc_ok", "dest_tabs_magic_smso", "tilde_glitch",
                            "transparent_underline", "xon_xoff", "needs_xon_xoff", "prtr_silent", "hard_cursor",
                            "non_rev_rmcup", "no_pad_char", "non_dest_scroll_region", "can_change", "back_color_erase",
                            "hue_lightness_saturation", "col_addr_glitch", "cr_cancels_micro_mode", "has_print_wheel",
                            "row_addr_glitch", "semi_auto_right_margin", "cpi_changes_res", "lpi_changes_res", 0};
char *const numcodes[] = {"co", "it", "li", "lm", "sg", "pb", "vt", "ws", "Nl", "lh", "lw", "ma", "MW", "Co", "pa", "NC", 0};
char *const numfnames[] = {"columns", "init_tabs", "lines", "lines_of_memory", "magic_cookie_glitch", "padding_baud_rate",
                           "virtual_terminal", "width_status_line", "num_labels", "label_height", "label_width",
                           "max_attributes", "maximum_windows", "max_colors", "max_pairs", "no_color_video", 0};
char *const strcodes[] = {"bt", "bl", "cr", "cs", "ct", "cl", "ce", "cd", "ch", "CC", "cm", "do", "ho", "vi", "le", "CM",
                          "ve", "nd", "ll", "up", "vs", "dc", "dl", "ds", "hd", "as", "mb", "md", "ti", "dm", "mh", "im",
                          "mk", "mp", "mr", "so", "us", "ec", "ae", "me", "te", "ed", "ei", "se", "ue", "vb", "ff", "fs",
                          "i1", "is", "i3", "if", "ic", "al", "ip", "kb", 0};
char *const strfnames[] = {"back_tab", "bell", "carriage_return", "change_scroll_region", "clear_all_tabs", "clear_screen",
                           "clr_eol", "clr_eos", "column_address", "command_character", "cursor_address", "cursor_down",
                           "cursor_home", "cursor_invisible", "cursor_left", "cursor_mem_address", "cursor_normal",
                           "cursor_right", "cursor_to_ll", "cursor_up", "cursor_visible", "delete_character", "delete_line",
                           "dis_status_line", "down_half_line", "enter_alt_charset_mode", "enter_blink_mode",
                           "enter_bold_mode", "enter_ca_mode", "enter_delete_mode", "enter_dim_mode", "enter_insert_mode",
                           "enter_secure_mode", "enter_protected_mode", "enter_reverse_mode", "enter_standout_mode",
                           "enter_underline_mode", "erase_chars", "exit_alt_charset_mode", "exit_attribute_mode",
                           "exit_ca_mode", "exit_delete_mode", "exit_insert_mode", "exit_standout_mode",
                           "exit_underline_mode", "flash_screen", "form_feed", "from_status_line", "init_1string",
                           "init_2string", "init_3string", "init_file", "insert_character", "insert_line",
                           "insert_padding", "key_backspace", 0};

/* ---------------------------------------------------------------- ripoffline e soft labels */
typedef int (*init_linha_t)(WINDOW *, int);
static struct { int linha; init_linha_t f; } g_rip[5];
static int g_nrip;
int ripoffline(int linha, init_linha_t f) {
    if (stdscr || !f) return ERR;                    /* só antes do initscr, como no ncurses */
    if (linha == 0) return OK;
    if (g_nrip >= 5) return ERR;
    g_rip[g_nrip].linha = linha; g_rip[g_nrip].f = f;
    g_nrip++;
    return OK;
}
#define SLK_MAX 12
static int g_slk_fmt = -1, g_slk_n, g_slk_larg = 8, g_slk_oculto;
static char g_slk_txt[SLK_MAX][32];
static int g_slk_just[SLK_MAX];
static attr_t g_slk_attr = A_STANDOUT;
static WINDOW *g_slk_win;
int slk_init(int fmt) {
    if (stdscr || fmt < 0 || fmt > 3) return ERR;
    g_slk_fmt = fmt;
    g_slk_n = fmt >= 2 ? 12 : 8;
    g_slk_larg = fmt >= 2 ? 5 : 8;
    return OK;
}
/* chamado pelo initscr de curses_mos.c depois de criar as janelas: tira as linhas pedidas da stdscr */
void curses_onda6_initscr(void) {
    if (!stdscr) return;
    int topo = 0, baixo = 0;
    for (int i = 0; i < g_nrip; i++) { if (g_rip[i].linha > 0) topo++; else baixo++; }
    int slk_linhas = g_slk_fmt < 0 ? 0 : g_slk_fmt == 3 ? 2 : 1;
    int alt = (stdscr->_maxy + 1) - topo - baixo - slk_linhas;
    if (alt < 1) return;
    if (topo + baixo + slk_linhas) {
        wresize(stdscr, alt, COLS);
        stdscr->_begy = (short)topo;
    }
    int t = 0, b = 0;
    for (int i = 0; i < g_nrip; i++) {
        int y = g_rip[i].linha > 0 ? t++ : (stdscr->_begy + alt + slk_linhas + baixo - 1 - b++);
        WINDOW *w = newwin(1, COLS, y, 0);
        g_rip[i].f(w, COLS);
    }
    if (slk_linhas) g_slk_win = newwin(slk_linhas, COLS, topo + alt, 0);
}
/* posição da etiqueta i conforme o formato: 3-2-3, 4-4 ou 4-4-4 */
static int slk_pos(int i) {
    int L = g_slk_larg + 1, c = COLS;
    if (g_slk_fmt == 0) {
        if (i < 3) return i * L;
        if (i < 5) return (c - 2 * L) / 2 + (i - 3) * L;
        return c - (8 - i) * L + 1;
    }
    if (g_slk_fmt == 1) return i < 4 ? i * L : c - (8 - i) * L + 1;
    if (i < 4) return i * L;
    if (i < 8) return (c - 4 * L) / 2 + (i - 4) * L;
    return c - (12 - i) * L + 1;
}
static void slk_desenha(void) {
    WINDOW *w = g_slk_win;
    int y = w->_maxy;
    for (int x = 0; x <= w->_maxx; x++) for (int l = 0; l <= y; l++) { W(w, l, x) = ' '; WW(w, l, x) = 0; }
    if (!g_slk_oculto)
        for (int i = 0; i < g_slk_n; i++) {
            int x0 = slk_pos(i), n = (int)strlen(g_slk_txt[i]), pad = 0;
            if (n > g_slk_larg) n = g_slk_larg;
            if (g_slk_just[i] == 1) pad = (g_slk_larg - n) / 2;
            else if (g_slk_just[i] == 2) pad = g_slk_larg - n;
            for (int k = 0; k < g_slk_larg; k++) {
                int x = x0 + k;
                if (x < 0 || x > w->_maxx) continue;
                char ch = k >= pad && k < pad + n ? g_slk_txt[i][k - pad] : ' ';
                W(w, y, x) = (unsigned char)ch | g_slk_attr;
            }
            if (y > 0) {                              /* linha de índice do formato 3 */
                char num[4];
                snprintf(num, sizeof num, "F%d", i + 1);
                for (int k = 0; num[k] && x0 + k <= w->_maxx; k++) if (x0 + k >= 0) W(w, 0, x0 + k) = (unsigned char)num[k];
            }
        }
    for (int l = 0; l <= y; l++) w->touched[l] = 1;
}
int slk_set(int i, const char *txt, int just) {
    if (!g_slk_win || i < 1 || i > g_slk_n || just < 0 || just > 2) return ERR;
    const char *s = txt ? txt : "";
    while (*s == ' ') s++;
    snprintf(g_slk_txt[i - 1], sizeof g_slk_txt[i - 1], "%s", s);
    g_slk_just[i - 1] = just;
    return OK;
}
int slk_wset(int i, const wchar_t_ *txt, int just) {
    char b[32];
    int k = 0;
    for (; txt && txt[k] && k < 31; k++) b[k] = txt[k] > 0 && txt[k] < 0x80 ? (char)txt[k] : '?';
    b[k] = 0;
    return slk_set(i, b, just);
}
char *slk_label(int i) { return g_slk_win && i >= 1 && i <= g_slk_n ? g_slk_txt[i - 1] : 0; }
int slk_noutrefresh(void) { if (!g_slk_win) return ERR; slk_desenha(); return wnoutrefresh(g_slk_win); }
int slk_refresh(void) { return slk_noutrefresh() == ERR ? ERR : doupdate(); }
int slk_clear(void) { if (!g_slk_win) return ERR; g_slk_oculto = 1; return slk_refresh(); }
int slk_restore(void) { if (!g_slk_win) return ERR; g_slk_oculto = 0; return slk_refresh(); }
int slk_touch(void) { if (!g_slk_win) return ERR; return wtouchln(g_slk_win, 0, g_slk_win->_maxy + 1, 1); }
attr_t slk_attr(void) { return g_slk_attr; }
int slk_attrset(chtype a) { if (!g_slk_win) return ERR; g_slk_attr = a & A_ATTRS; return OK; }
int slk_attron(chtype a) { if (!g_slk_win) return ERR; if (a & A_COLOR) g_slk_attr &= ~A_COLOR; g_slk_attr |= a & A_ATTRS; return OK; }
int slk_attroff(chtype a) { if (!g_slk_win) return ERR; g_slk_attr &= ~(a & A_ATTRS); return OK; }
int slk_attr_set(attr_t a, short pair, void *o) {
    (void)o;
    if (!g_slk_win) return ERR;
    g_slk_attr = (a & A_ATTRS & ~A_COLOR) | ((attr_t)(pair & 0xff) << 8);
    return OK;
}
int slk_attr_on(attr_t a, void *o) { (void)o; return slk_attron(a); }
int slk_attr_off(attr_t a, void *o) { (void)o; return slk_attroff(a); }
int slk_color(short pair) {
    if (!g_slk_win || pair < 0) return ERR;
    g_slk_attr = (g_slk_attr & ~A_COLOR) | ((attr_t)(pair & 0xff) << 8);
    return OK;
}
