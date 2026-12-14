/*
 * mOS libSystem — Tk 8.5 (onda 13): a ponte com o AppKit.
 *   Cada janela de topo do Tk mapeada vira um NSWindow cuja view de conteúdo (classe MOSTkView, subclasse de NSView
 *   criada na primeira janela com objc_allocateClassPair, sem gancho de inicialização) desenha o buffer 0xAARRGGBB
 *   do topo com CGBitmapContextCreateImage + CGContextDrawImage. O delegate (MOSTkJanelaDelegate) traduz o fechar,
 *   o ganhar/perder o foco, o redimensionar e o miniaturizar do AppKit para o wm do Tk.
 *   mos_tk13_ns_processa drena a fila do NSApplication sem bloquear (data nil) e converte os NSEvent de mouse,
 *   teclado, modificadores e roda em XEvents, como o Tk Aqua 8.5: botão direito = Button-2, botão do meio = 3,
 *   Command = Mod1, Option = Mod2, a roda manda o delta no keycode (horizontal com Shift).
 *   Coordenadas: o AppKit tem a origem embaixo à esquerda da tela; o Tk, em cima à esquerda.
 */
#include "tk_onda13_int.h"

/* ---------------------------------------------------------------- runtime ObjC (objc.c) */
typedef void *oid;
typedef void *osel;
void objc_msgSend(void);
#if defined(__x86_64__)
void objc_msgSend_stret(void);
#endif
osel sel_registerName(const char *nome);
oid objc_getClass(const char *nome);
oid objc_allocateClassPair(oid super, const char *nome, unsigned long extra);
void objc_registerClassPair(oid cls);
signed char class_addMethod(oid cls, osel s, void *imp, const char *tipos);
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *p);
void objc_release(oid o);
extern oid NSApp;
extern const void *NSDefaultRunLoopMode;
extern oid NSPasteboardTypeString;
void NSBeep(void);

/* CoreGraphics */
typedef struct { double x, y, w, h; } ns_ret;
typedef struct { double x, y; } ns_pt;
void *CGColorSpaceCreateDeviceRGB(void);
void CGColorSpaceRelease(void *s);
void *CGBitmapContextCreate(void *data, size_t w, size_t h, size_t bpc, size_t bpr, void *space, unsigned int info);
void *CGBitmapContextCreateImage(void *c);
void CGContextDrawImage(void *c, ns_ret r, void *img);
void CGContextRelease(void *c);
void CGImageRelease(void *i);

#define S(n) sel_registerName(n)
#define M0(T, o, s) ((T(*)(oid, osel))objc_msgSend)((oid)(o), S(s))
#define M1(T, o, s, A, a) ((T(*)(oid, osel, A))objc_msgSend)((oid)(o), S(s), a)
#define M2(T, o, s, A, a, B, b) ((T(*)(oid, osel, A, B))objc_msgSend)((oid)(o), S(s), a, b)
#define C(n) objc_getClass(n)

static ns_ret ret_de(oid o, const char *sel) {
#if defined(__x86_64__)
    return ((ns_ret(*)(oid, osel))objc_msgSend_stret)(o, S(sel));
#else
    return ((ns_ret(*)(oid, osel))objc_msgSend)(o, S(sel));
#endif
}
static ns_ret ret_de1(oid o, const char *sel, ns_ret r) {
#if defined(__x86_64__)
    return ((ns_ret(*)(oid, osel, ns_ret))objc_msgSend_stret)(o, S(sel), r);
#else
    return ((ns_ret(*)(oid, osel, ns_ret))objc_msgSend)(o, S(sel), r);
#endif
}
static oid nsstr(const char *s) { return M1(oid, C("NSString"), "stringWithUTF8String:", const char *, s ? s : ""); }

/* ---------------------------------------------------------------- estado */
typedef struct janela_ns {
    MacDrawable *md;
    oid win, view;
    struct janela_ns *prox;
} janela_ns;
static janela_ns *janelas;
static int ajustando;               /* o próprio Tk mexendo no quadro: não devolve o evento */
static unsigned int ultimos_flags;  /* modifierFlags do último FlagsChanged */
static oid cls_view, cls_delegate, delegado;

static janela_ns *por_win(oid w) {
    for (janela_ns *j = janelas; j; j = j->prox)
        if (j->win == w) return j;
    return 0;
}
static janela_ns *por_view(oid v) {
    for (janela_ns *j = janelas; j; j = j->prox)
        if (j->view == v) return j;
    return 0;
}
static double altura_tela(void) {
    oid scr = M0(oid, C("NSScreen"), "mainScreen");
    if (!scr) return 900;
    ns_ret f = ret_de(scr, "frame");
    return f.h > 0 ? f.h : 900;
}
/* quadro de conteúdo do NSWindow em coordenadas do Tk */
static void quadro_tk(oid win, int *x, int *y, int *w, int *h) {
    ns_ret f = ret_de(win, "frame");
    ns_ret c = ret_de1(win, "contentRectForFrameRect:", f);
    double ht = altura_tela();
    *x = (int)(c.x + 0.5);
    *y = (int)(ht - (c.y + c.h) + 0.5);
    *w = (int)(c.w + 0.5);
    *h = (int)(c.h + 0.5);
}
static void app(void) {
    static int pronto;
    if (pronto) return;
    pronto = 1;
    oid a = M0(oid, C("NSApplication"), "sharedApplication");
    if (a) {
        M1(void, a, "setActivationPolicy:", long, 0);
        M0(void, a, "finishLaunching");
    }
}

/* ---------------------------------------------------------------- view e delegate */
static void v_draw(oid self, osel c, ns_ret r) {
    (void)c; (void)r;
    janela_ns *j = por_view(self);
    MacDrawable *md = j ? j->md : 0;
    if (!md || !md->pix || md->w <= 0 || md->h <= 0) return;
    oid gc = M0(oid, C("NSGraphicsContext"), "currentContext");
    void *cg = gc ? M0(void *, gc, "CGContext") : 0;
    if (!cg) return;
    void *esp = CGColorSpaceCreateDeviceRGB();
    /* 0xAARRGGBB em palavras little-endian: alfa primeiro, ordem de bytes 32 little */
    void *bm = CGBitmapContextCreate(md->pix, (size_t)md->w, (size_t)md->h, 8, (size_t)md->w * 4, esp, 2u | (2u << 12));
    CGColorSpaceRelease(esp);
    if (!bm) return;
    void *img = CGBitmapContextCreateImage(bm);
    CGContextRelease(bm);
    if (!img) return;
    ns_ret dst = {0, 0, md->w, md->h};
    CGContextDrawImage(cg, dst, img);
    CGImageRelease(img);
}
static signed char v_sim(oid self, osel c) { (void)self; (void)c; return 1; }
static signed char v_nao(oid self, osel c) { (void)self; (void)c; return 0; }
static signed char d_fecha(oid self, osel c, oid win) {
    (void)self; (void)c;
    janela_ns *j = por_win(win);
    if (j && j->md && j->md->winPtr) mos_tk13_fecha_topo(j->md->winPtr);
    return 0;                       /* quem destrói é o Tk (WM_DELETE_WINDOW) */
}
static void confere_quadro(janela_ns *j) {
    if (ajustando || !j->md || !j->md->winPtr) return;
    TkWindow *t = j->md->winPtr;
    int x, y, w, h;
    quadro_tk(j->win, &x, &y, &w, &h);
    if (x != t->changes.x || y != t->changes.y || w != t->changes.width || h != t->changes.height)
        mos_tk13_topo_moveu(t, x, y, w, h);
}
static void d_mudou(oid self, osel c, oid nota) {
    (void)self; (void)c;
    janela_ns *j = por_win(nota ? M0(oid, nota, "object") : 0);
    if (j) confere_quadro(j);
}
static void d_chave(oid self, osel c, oid nota) {
    (void)self; (void)c;
    janela_ns *j = por_win(nota ? M0(oid, nota, "object") : 0);
    if (j && j->md && j->md->winPtr) mos_tk13_ativa_topo(j->md->winPtr, 1);
}
static void d_perde(oid self, osel c, oid nota) {
    (void)self; (void)c;
    janela_ns *j = por_win(nota ? M0(oid, nota, "object") : 0);
    if (j && j->md && j->md->winPtr) mos_tk13_ativa_topo(j->md->winPtr, 0);
}
static void d_mini(oid self, osel c, oid nota) {
    (void)self; (void)c;
    janela_ns *j = por_win(nota ? M0(oid, nota, "object") : 0);
    if (j && j->md && j->md->winPtr) mos_tk13_topo_iconificado(j->md->winPtr, 1);
}
static void d_desmini(oid self, osel c, oid nota) {
    (void)self; (void)c;
    janela_ns *j = por_win(nota ? M0(oid, nota, "object") : 0);
    if (j && j->md && j->md->winPtr) mos_tk13_topo_iconificado(j->md->winPtr, 0);
}
static void classes(void) {
    if (cls_view) return;
    oid nsview = C("NSView"), nsobj = C("NSObject");
    cls_view = objc_allocateClassPair(nsview, "MOSTkView", 0);
    if (!cls_view) cls_view = C("MOSTkView");
    else {
        class_addMethod(cls_view, S("drawRect:"), (void *)v_draw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
        class_addMethod(cls_view, S("isFlipped"), (void *)v_nao, "c@:");
        class_addMethod(cls_view, S("isOpaque"), (void *)v_sim, "c@:");
        class_addMethod(cls_view, S("acceptsFirstResponder"), (void *)v_sim, "c@:");
        class_addMethod(cls_view, S("acceptsFirstMouse:"), (void *)v_sim, "c@:@");
        objc_registerClassPair(cls_view);
    }
    cls_delegate = objc_allocateClassPair(nsobj, "MOSTkJanelaDelegate", 0);
    if (!cls_delegate) cls_delegate = C("MOSTkJanelaDelegate");
    else {
        class_addMethod(cls_delegate, S("windowShouldClose:"), (void *)d_fecha, "c@:@");
        class_addMethod(cls_delegate, S("windowDidResize:"), (void *)d_mudou, "v@:@");
        class_addMethod(cls_delegate, S("windowDidMove:"), (void *)d_mudou, "v@:@");
        class_addMethod(cls_delegate, S("windowDidBecomeKey:"), (void *)d_chave, "v@:@");
        class_addMethod(cls_delegate, S("windowDidResignKey:"), (void *)d_perde, "v@:@");
        class_addMethod(cls_delegate, S("windowDidMiniaturize:"), (void *)d_mini, "v@:@");
        class_addMethod(cls_delegate, S("windowDidDeminiaturize:"), (void *)d_desmini, "v@:@");
        objc_registerClassPair(cls_delegate);
    }
    if (cls_delegate) delegado = M0(oid, M0(oid, cls_delegate, "alloc"), "init");
}

/* ---------------------------------------------------------------- janelas */
#define ST_TITULO 1
#define ST_FECHAR 2
#define ST_MINI 4
#define ST_REDIM 8
static ns_ret rect_cocoa(int x, int y, int w, int h) {
    ns_ret r = {x, altura_tela() - y - h, w > 0 ? w : 1, h > 0 ? h : 1};
    return r;
}
void mos_tk13_ns_cria(MacDrawable *md, int x, int y, int w, int h, const char *titulo) {
    if (!md || md->nswin) return;
    app();
    classes();
    TkWindow *t = md->winPtr;
    int sem_moldura = t && t->atts.override_redirect;
    TkWmInfo *wm = t ? mos_tk13_wm(t) : 0;
    unsigned long estilo = sem_moldura ? 0 : (ST_TITULO | ST_FECHAR | ST_MINI);
    if (!sem_moldura && (!wm || wm->redim_x || wm->redim_y)) estilo |= ST_REDIM;
    oid a = M0(oid, C("NSWindow"), "alloc");
    oid win = a ? ((oid(*)(oid, osel, ns_ret, unsigned long, unsigned long, signed char))objc_msgSend)(
                      a, S("initWithContentRect:styleMask:backing:defer:"), rect_cocoa(x, y, w, h), estilo, 2ul, 1)
                : 0;
    if (!win) return;
    M1(void, win, "setReleasedWhenClosed:", signed char, 0);
    ns_ret vr = {0, 0, w > 0 ? w : 1, h > 0 ? h : 1};
    oid view = cls_view ? ((oid(*)(oid, osel, ns_ret))objc_msgSend)(M0(oid, cls_view, "alloc"), S("initWithFrame:"), vr) : 0;
    if (view) {
        M1(void, win, "setContentView:", oid, view);
        objc_release(view);
    }
    if (delegado) M1(void, win, "setDelegate:", oid, delegado);
    M1(void, win, "setAcceptsMouseMovedEvents:", signed char, 1);
    M1(void, win, "setTitle:", oid, nsstr(titulo));
    janela_ns *j = mos_tk13_alloc(sizeof *j);
    j->md = md;
    j->win = win;
    j->view = view;
    j->prox = janelas;
    janelas = j;
    md->nswin = win;
    md->nsview = view;
    if (wm) mos_tk13_ns_atributos(md, wm->alfa, wm->topo_sempre);
}
void mos_tk13_ns_mostra(MacDrawable *md, int sim) {
    if (!md || !md->nswin) return;
    ajustando++;
    if (sim) M1(void, md->nswin, "makeKeyAndOrderFront:", oid, 0);
    else M1(void, md->nswin, "orderOut:", oid, 0);
    ajustando--;
}
void mos_tk13_ns_quadro(MacDrawable *md, int x, int y, int w, int h) {
    if (!md || !md->nswin) return;
    ns_ret c = rect_cocoa(x, y, w, h);
    ns_ret f = ret_de1(md->nswin, "frameRectForContentRect:", c);
    ajustando++;
    ((void (*)(oid, osel, ns_ret, signed char))objc_msgSend)(md->nswin, S("setFrame:display:"), f, 1);
    if (md->nsview) {
        ns_ret vr = {0, 0, c.w, c.h};
        ((void (*)(oid, osel, ns_ret))objc_msgSend)(md->nsview, S("setFrame:"), vr);
    }
    ajustando--;
}
void mos_tk13_ns_titulo(MacDrawable *md, const char *titulo) {
    if (md && md->nswin) M1(void, md->nswin, "setTitle:", oid, nsstr(titulo));
}
void mos_tk13_ns_destroi(MacDrawable *md) {
    if (!md || !md->nswin) return;
    for (janela_ns **pp = &janelas; *pp; pp = &(*pp)->prox)
        if ((*pp)->md == md) {
            janela_ns *j = *pp;
            *pp = j->prox;
            free(j);
            break;
        }
    oid win = md->nswin;
    md->nswin = md->nsview = 0;
    ajustando++;
    M1(void, win, "setDelegate:", oid, 0);
    M1(void, win, "orderOut:", oid, 0);
    M0(void, win, "close");
    ajustando--;
    objc_release(win);
}
void mos_tk13_ns_exibe(MacDrawable *md) {
    if (!md || !md->nsview) return;
    M1(void, md->nsview, "setNeedsDisplay:", signed char, 1);
}
void mos_tk13_ns_frente(MacDrawable *md) {
    if (!md || !md->nswin) return;
    ajustando++;
    M1(void, md->nswin, "makeKeyAndOrderFront:", oid, 0);
    if (NSApp) M1(void, NSApp, "activateIgnoringOtherApps:", signed char, 1);
    ajustando--;
}
void mos_tk13_ns_iconifica(MacDrawable *md, int sim) {
    if (!md || !md->nswin) return;
    M1(void, md->nswin, sim ? "miniaturize:" : "deminiaturize:", oid, 0);
}
void mos_tk13_ns_atributos(MacDrawable *md, double alfa, int topo_sempre) {
    if (!md || !md->nswin) return;
    if (alfa < 0) alfa = 0;
    if (alfa > 1) alfa = 1;
    M1(void, md->nswin, "setAlphaValue:", double, alfa);
    M1(void, md->nswin, "setOpaque:", signed char, alfa >= 1.0);
    M1(void, md->nswin, "setLevel:", long, topo_sempre ? 3L : 0L);   /* NSFloatingWindowLevel = 3 */
}
void mos_tk13_ns_sobre(void) {
    app();
    if (NSApp) M1(void, NSApp, "orderFrontStandardAboutPanel:", oid, 0);
}
void mos_tk13_ns_beep(void) { NSBeep(); }
int mos_tk13_ns_tela(int *w, int *h) {
    oid scr = M0(oid, C("NSScreen"), "mainScreen");
    if (!scr) return 0;
    ns_ret f = ret_de(scr, "frame");
    if (f.w <= 0 || f.h <= 0) return 0;
    *w = (int)f.w;
    *h = (int)f.h;
    return 1;
}
int mos_tk13_ns_frente_app(void) { return NSApp ? M0(signed char, NSApp, "isActive") != 0 : 0; }
void mos_tk13_ns_ponteiro(int *x, int *y) {
    ns_pt p = ((ns_pt(*)(oid, osel))objc_msgSend)(C("NSEvent"), S("mouseLocation"));
    *x = (int)p.x;
    *y = (int)(altura_tela() - p.y);
}
void mos_tk13_ns_cursor(const char *nome) {
    oid k = C("NSCursor");
    if (!k || !nome) return;
    if (!M1(signed char, k, "respondsToSelector:", osel, S(nome))) nome = "arrowCursor";
    oid cur = M0(oid, k, nome);
    if (cur) M0(void, cur, "set");
}
int mos_tk13_ns_area_copia(char *buf, int cap) {
    oid pb = M0(oid, C("NSPasteboard"), "generalPasteboard");
    oid s = pb ? M1(oid, pb, "stringForType:", oid, NSPasteboardTypeString) : 0;
    const char *u = s ? M0(const char *, s, "UTF8String") : 0;
    if (!u) return -1;
    int n = (int)strlen(u);
    if (buf && cap > 0) {
        int k = n < cap - 1 ? n : cap - 1;
        memcpy(buf, u, (size_t)k);
        buf[k] = 0;
    }
    return n;
}
void mos_tk13_ns_copia(const char *texto) {
    oid pb = M0(oid, C("NSPasteboard"), "generalPasteboard");
    if (!pb) return;
    M0(long, pb, "clearContents");
    if (texto && *texto) M2(signed char, pb, "setString:forType:", oid, nsstr(texto), oid, NSPasteboardTypeString);
}

/* ---------------------------------------------------------------- eventos */
#define F_CAPS (1u << 16)
#define F_SHIFT (1u << 17)
#define F_CTRL (1u << 18)
#define F_OPT (1u << 19)
#define F_CMD (1u << 20)
static unsigned int estado_x(unsigned long f) {
    unsigned int s = 0;
    if (f & F_SHIFT) s |= ShiftMask;
    if (f & F_CAPS) s |= LockMask;
    if (f & F_CTRL) s |= ControlMask;
    if (f & F_CMD) s |= Mod1Mask;
    if (f & F_OPT) s |= Mod2Mask;
    return s;
}
/* teclas sem caractere: código virtual do teclado do Mac -> keysym */
static KeySym ks_especial(unsigned short kc) {
    static const struct { unsigned short kc; KeySym ks; } t[] = {
        {36, 0xff0d}, {48, 0xff09}, {51, 0xff08}, {53, 0xff1b}, {117, 0xffff}, {123, 0xff51}, {124, 0xff53},
        {125, 0xff54}, {126, 0xff52}, {115, 0xff50}, {119, 0xff57}, {116, 0xff55}, {121, 0xff56}, {114, 0xff6a},
        {76, 0xff8d}, {71, 0xff0b}, {122, 0xffbe}, {120, 0xffbf}, {99, 0xffc0}, {118, 0xffc1}, {96, 0xffc2},
        {97, 0xffc3}, {98, 0xffc4}, {100, 0xffc5}, {101, 0xffc6}, {109, 0xffc7}, {103, 0xffc8}, {111, 0xffc9},
        {105, 0xffca}, {107, 0xffcb}, {113, 0xffcc}, {106, 0xffcd}, {64, 0xffce}, {79, 0xffcf}, {80, 0xffd0},
        {0, 0}};
    for (int i = 0; t[i].kc || t[i].ks; i++)
        if (t[i].kc == kc) return t[i].ks;
    return NoSymbol;
}
static void utf8_cp(const char *s, unsigned int *cp) {
    const unsigned char *u = (const unsigned char *)s;
    *cp = 0;
    if (!u || !u[0]) return;
    if (u[0] < 0x80) *cp = u[0];
    else if ((u[0] & 0xe0) == 0xc0 && u[1]) *cp = (unsigned)(u[0] & 0x1f) << 6 | (u[1] & 0x3f);
    else if ((u[0] & 0xf0) == 0xe0 && u[1] && u[2])
        *cp = (unsigned)(u[0] & 0x0f) << 12 | (unsigned)(u[1] & 0x3f) << 6 | (u[2] & 0x3f);
    else if ((u[0] & 0xf8) == 0xf0 && u[1] && u[2] && u[3])
        *cp = (unsigned)(u[0] & 0x07) << 18 | (unsigned)(u[1] & 0x3f) << 12 | (unsigned)(u[2] & 0x3f) << 6 | (u[3] & 0x3f);
}
static void tecla(janela_ns *j, oid ev, int press) {
    TkWindow *t = j->md->winPtr;
    unsigned long f = M0(unsigned long, ev, "modifierFlags");
    unsigned short kc = M0(unsigned short, ev, "keyCode");
    oid sc = M0(oid, ev, "characters"), sb = M0(oid, ev, "charactersIgnoringModifiers");
    const char *chars = sc ? M0(const char *, sc, "UTF8String") : 0;
    const char *base = sb ? M0(const char *, sb, "UTF8String") : 0;
    KeySym ks = ks_especial(kc);
    if (ks == NoSymbol) {
        unsigned cp;
        utf8_cp(base && *base ? base : chars, &cp);
        /* as teclas de função do AppKit (U+F700...) sem mapeamento ficam sem keysym */
        if (cp >= 0xf700 && cp <= 0xf8ff) cp = 0;
        if (cp) {
            ks = mos_tk13_unicode_para_ks(cp);
            /* com Shift o keysym é o da letra maiúscula, como no Tk */
            if ((f & F_SHIFT) && cp >= 'a' && cp <= 'z') ks = cp - 32;
        }
    }
    unsigned cp0;
    utf8_cp(chars, &cp0);
    if (cp0 >= 0xf700 && cp0 <= 0xf8ff) chars = "";
    if (ks == 0xff0d && (!chars || !*chars)) chars = "\r";
    mos_tk13_tecla(t, press, ks, chars ? chars : "", estado_x(f), 0);
}
static void modificadores(janela_ns *j, oid ev) {
    unsigned long f = M0(unsigned long, ev, "modifierFlags");
    unsigned short kc = M0(unsigned short, ev, "keyCode");
    static const struct { unsigned short kc; KeySym ks; unsigned bit; } t[] = {
        {56, 0xffe1, F_SHIFT}, {60, 0xffe2, F_SHIFT}, {59, 0xffe3, F_CTRL}, {62, 0xffe4, F_CTRL},
        {58, 0xffe9, F_OPT},   {61, 0xffea, F_OPT},   {55, 0xffe7, F_CMD},  {54, 0xffe8, F_CMD},
        {57, 0xffe5, F_CAPS},  {0, 0, 0}};
    for (int i = 0; t[i].ks; i++)
        if (t[i].kc == kc) {
            int press = (f & t[i].bit) != 0;
            /* o estado de um KeyPress do modificador é o de antes, como no X */
            mos_tk13_tecla(j->md->winPtr, press, t[i].ks, "", estado_x(press ? ultimos_flags : f), 0);
            break;
        }
    ultimos_flags = (unsigned)f;
}
static void mouse(janela_ns *j, oid ev, long tipo) {
    TkWindow *t = j->md->winPtr;
    ns_pt p = ((ns_pt(*)(oid, osel))objc_msgSend)(ev, S("locationInWindow"));
    if (j->view)
        p = ((ns_pt(*)(oid, osel, ns_pt, oid))objc_msgSend)(j->view, S("convertPoint:fromView:"), p, (oid)0);
    int x = (int)floor(p.x), y = (int)floor(t->changes.height - p.y);
    int rx = t->changes.x + x, ry = t->changes.y + y;
    unsigned int st = estado_x(M0(unsigned long, ev, "modifierFlags"));
    switch (tipo) {
    case 1: mos_tk13_mouse(t, ButtonPress, x, y, 1, st, rx, ry); break;
    case 2: mos_tk13_mouse(t, ButtonRelease, x, y, 1, st, rx, ry); break;
    case 3: mos_tk13_mouse(t, ButtonPress, x, y, 2, st, rx, ry); break;
    case 4: mos_tk13_mouse(t, ButtonRelease, x, y, 2, st, rx, ry); break;
    case 25:
    case 26: {
        long b = M0(long, ev, "buttonNumber");
        int tb = b == 2 ? 3 : (int)b + 1;   /* do meio = 3 */
        if (tb > 5) tb = 5;
        mos_tk13_mouse(t, tipo == 25 ? ButtonPress : ButtonRelease, x, y, tb, st, rx, ry);
        break;
    }
    case 5:
    case 6:
    case 7:
    case 27: mos_tk13_mouse(t, MotionNotify, x, y, 0, st, rx, ry); break;
    case 22: {
        double dy = M0(double, ev, "deltaY"), dx = M0(double, ev, "deltaX");
        if (dy != 0) {
            int d = (int)(dy > 0 ? ceil(dy) : floor(dy));
            mos_tk13_mouse(t, MouseWheelEvent, x, y, d, st, rx, ry);
        }
        if (dx != 0) {
            int d = (int)(dx > 0 ? ceil(dx) : floor(dx));
            mos_tk13_mouse(t, MouseWheelEvent, x, y, d, st | ShiftMask, rx, ry);
        }
        break;
    }
    }
}
int mos_tk13_ns_processa(int esperar_ms) {
    if (!NSApp) return 0;
    int tratou = 0;
    void *pool = objc_autoreleasePoolPush();
    oid prazo = esperar_ms > 0 ? M1(oid, C("NSDate"), "dateWithTimeIntervalSinceNow:", double, esperar_ms / 1000.0) : 0;
    for (int volta = 0; volta < 256; volta++) {
        oid ev = ((oid(*)(oid, osel, unsigned long long, oid, const void *, signed char))objc_msgSend)(
            NSApp, S("nextEventMatchingMask:untilDate:inMode:dequeue:"), ~0ULL, volta ? (oid)0 : prazo,
            NSDefaultRunLoopMode, 1);
        if (!ev) break;
        tratou = 1;
        long tipo = M0(long, ev, "type");
        janela_ns *j = por_win(M0(oid, ev, "window"));
        int engole = 0;
        if (j && j->md && j->md->winPtr && !(j->md->winPtr->flags & TK_ALREADY_DEAD)) {
            switch (tipo) {
            case 10:
            case 11:
                tecla(j, ev, tipo == 10);
                engole = 1;         /* a view não tem campo de texto: o AppKit só daria o bipe */
                break;
            case 12: modificadores(j, ev); break;
            case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 22: case 25: case 26: case 27:
                mouse(j, ev, tipo);
                break;
            }
            if (tipo != 5 && tipo != 8 && tipo != 9) mos_tk13_g.ultimo_evento_ms = (long)mos_tk13_ms();
        }
        if (!engole) M1(void, NSApp, "sendEvent:", oid, ev);
    }
    M0(void, NSApp, "updateWindows");
    for (janela_ns *j = janelas; j; j = j->prox) confere_quadro(j);
    objc_autoreleasePoolPop(pool);
    return tratou;
}
