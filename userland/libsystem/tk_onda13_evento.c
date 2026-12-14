/*
 * mOS libSystem — Tk 8.5 (onda 13): eventos (handlers, Tk_HandleEvent, fila do Tcl, restrição, colapso de
 * movimento), fonte de eventos do Tcl sobre o AppKit, ponteiro (Enter/Leave, botões, grab implícito), foco,
 * grab, átomos, propriedades, seleção e área de transferência, tratadores de erro do X.
 */
#include "tk_onda13_int.h"

/* ================================================================ máscaras */
static const unsigned long mascara_do_tipo[TK_LASTEVENT] = {
    0, 0,
    KeyPressMask, KeyReleaseMask, ButtonPressMask, ButtonReleaseMask,
    PointerMotionMask | PointerMotionHintMask | ButtonMotionMask | Button1MotionMask | Button2MotionMask
        | Button3MotionMask | Button4MotionMask | Button5MotionMask,
    EnterWindowMask, LeaveWindowMask, FocusChangeMask, FocusChangeMask, KeymapStateMask,
    ExposureMask, ExposureMask, ExposureMask, VisibilityChangeMask,
    SubstructureNotifyMask, StructureNotifyMask, StructureNotifyMask, StructureNotifyMask,
    SubstructureRedirectMask, StructureNotifyMask, StructureNotifyMask, SubstructureRedirectMask,
    StructureNotifyMask, ResizeRedirectMask, StructureNotifyMask, SubstructureRedirectMask,
    PropertyChangeMask, 0, 0, 0, ColormapChangeMask, 0, 0,
    VirtualEventMask, ActivateMask, ActivateMask, MouseWheelMask,
};
static unsigned long mascara(XEvent *e) {
    int t = e->type;
    if (t < 0 || t >= TK_LASTEVENT) return 0;
    unsigned long m = mascara_do_tipo[t];
    if (t == DestroyNotify || t == UnmapNotify || t == MapNotify || t == ReparentNotify || t == ConfigureNotify
        || t == GravityNotify || t == CirculateNotify) {
        /* com event != window o evento é da subestrutura do pai */
        if (e->xmap.event != e->xmap.window) m = SubstructureNotifyMask;
    }
    return m;
}

/* ================================================================ handlers */
typedef struct mos_tk13_generico {
    Tk_GenericProc *proc;
    ClientData cd;
    int morto;
    struct mos_tk13_generico *prox;
} mos_tk13_generico;
typedef struct mos_tk13_cliente {
    Tk_ClientMessageProc *proc;
    int morto;
    struct mos_tk13_cliente *prox;
} mos_tk13_cliente;
/* handlers em execução: se um some no meio, o laço pula para o seguinte */
typedef struct em_curso {
    TkEventHandler *prox;
    struct em_curso *ant;
} em_curso;
static em_curso *pilha_curso;
static int generico_ativo;

void Tk_CreateEventHandler(Tk_Window token, unsigned long mask, Tk_EventProc *proc, ClientData clientData) {
    TkWindow *w = TKW(token);
    TkEventHandler *h, *ult = 0;
    for (h = w->handlerList; h; ult = h, h = h->nextPtr)
        if (h->proc == proc && h->clientData == clientData) {
            h->mask = mask;
            return;
        }
    h = mos_tk13_alloc(sizeof *h);
    h->mask = mask;
    h->proc = proc;
    h->clientData = clientData;
    if (ult) ult->nextPtr = h;
    else w->handlerList = h;
}
void Tk_DeleteEventHandler(Tk_Window token, unsigned long mask, Tk_EventProc *proc, ClientData clientData) {
    TkWindow *w = TKW(token);
    TkEventHandler *ant = 0;
    for (TkEventHandler *h = w->handlerList; h; ant = h, h = h->nextPtr)
        if (h->mask == mask && h->proc == proc && h->clientData == clientData) {
            for (em_curso *c = pilha_curso; c; c = c->ant)
                if (c->prox == h) c->prox = h->nextPtr;
            if (ant) ant->nextPtr = h->nextPtr;
            else w->handlerList = h->nextPtr;
            free(h);
            return;
        }
}
void TkEventDeadWindow(TkWindow *winPtr) {
    while (winPtr->handlerList) {
        TkEventHandler *h = winPtr->handlerList;
        winPtr->handlerList = h->nextPtr;
        for (em_curso *c = pilha_curso; c; c = c->ant)
            if (c->prox == h) c->prox = 0;
        free(h);
    }
}
void Tk_CreateGenericHandler(Tk_GenericProc *proc, ClientData clientData) {
    mos_tk13_generico *g = mos_tk13_alloc(sizeof *g), **pp = &mos_tk13_g.genericos;
    g->proc = proc;
    g->cd = clientData;
    while (*pp) pp = &(*pp)->prox;
    *pp = g;
}
void Tk_DeleteGenericHandler(Tk_GenericProc *proc, ClientData clientData) {
    for (mos_tk13_generico *g = mos_tk13_g.genericos; g; g = g->prox)
        if (g->proc == proc && g->cd == clientData) g->morto = 1;
}
void Tk_CreateClientMessageHandler(Tk_ClientMessageProc *proc) {
    mos_tk13_cliente *c = mos_tk13_alloc(sizeof *c), **pp = &mos_tk13_g.clientes;
    c->proc = proc;
    while (*pp) pp = &(*pp)->prox;
    *pp = c;
}
void Tk_DeleteClientMessageHandler(Tk_ClientMessageProc *proc) {
    for (mos_tk13_cliente *c = mos_tk13_g.clientes; c; c = c->prox)
        if (c->proc == proc) c->morto = 1;
}
static void limpa_genericos(void) {
    if (generico_ativo) return;
    for (mos_tk13_generico **pp = &mos_tk13_g.genericos; *pp;) {
        if ((*pp)->morto) {
            mos_tk13_generico *m = *pp;
            *pp = m->prox;
            free(m);
        } else pp = &(*pp)->prox;
    }
    for (mos_tk13_cliente **pp = &mos_tk13_g.clientes; *pp;) {
        if ((*pp)->morto) {
            mos_tk13_cliente *m = *pp;
            *pp = m->prox;
            free(m);
        } else pp = &(*pp)->prox;
    }
}

/* ================================================================ Tk_HandleEvent */
static Time tempo_do_evento(XEvent *e) {
    switch (e->type) {
    case KeyPress: case KeyRelease: return e->xkey.time;
    case ButtonPress: case ButtonRelease: return e->xbutton.time;
    case MotionNotify: return e->xmotion.time;
    case EnterNotify: case LeaveNotify: return e->xcrossing.time;
    case PropertyNotify: return e->xproperty.time;
    default: return 0;
    }
}
void Tk_HandleEvent(XEvent *e) {
    /* handlers genéricos primeiro: qualquer um que devolva != 0 consome o evento */
    if (mos_tk13_g.genericos) {
        generico_ativo++;
        for (mos_tk13_generico *g = mos_tk13_g.genericos; g; g = g->prox)
            if (!g->morto && g->proc(g->cd, e)) {
                generico_ativo--;
                limpa_genericos();
                return;
            }
        generico_ativo--;
        limpa_genericos();
    }
    TkDisplay *d = TkGetDisplay(e->xany.display);
    Time t = tempo_do_evento(e);
    if (d && t) d->lastEventTime = t;
    if (e->type == MappingNotify) {
        XRefreshKeyboardMapping(&e->xmapping);
        return;
    }
    TkWindow *w = TKW(Tk_IdToWindow(e->xany.display, e->xany.window));
    if (!w) {
        if (e->type == PropertyNotify) TkSelPropProc(e);
        return;
    }
    if (e->type == ClientMessage) {
        for (mos_tk13_cliente *c = mos_tk13_g.clientes; c; c = c->prox)
            if (!c->morto && c->proc((Tk_Window)w, e)) return;
    }
    /* teclas vão para a janela com o foco */
    if (e->type == KeyPress || e->type == KeyRelease) {
        w = TkFocusKeyEvent(w, e);
        if (!w) return;
    }
    if (e->type == FocusIn || e->type == FocusOut) {
        if (!TkFocusFilterEvent(w, e)) return;
    }
    unsigned long m = mascara(e);
    if (m & (ButtonPressMask | ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask)) {
        if (!TkPointerEvent(e, w)) return;
    }
    if (e->type == ButtonPress || e->type == ButtonRelease || e->type == MotionNotify) {
        /* a janela pode ter morrido num handler anterior do mesmo evento */
        if (w->flags & TK_ALREADY_DEAD) return;
    }
    if (e->type == ClientMessage) {
        TkDisplay *dd = w->dispPtr;
        (void)dd;
        TkWmProtocolEventProc(w, e);
    }
    if (e->type == SelectionClear || e->type == SelectionRequest || e->type == SelectionNotify) {
        TkSelEventProc((Tk_Window)w, e);
        m = 0;
    }
    Tcl_Preserve((ClientData)w);
    em_curso c;
    c.ant = pilha_curso;
    pilha_curso = &c;
    for (TkEventHandler *h = w->handlerList; h;) {
        c.prox = h->nextPtr;
        if (h->mask & m) h->proc(h->clientData, e);
        h = c.prox;
    }
    pilha_curso = c.ant;
    /* bindings (não para Expose/estrutura de janelas mortas) */
    if (w->mainPtr && w->mainPtr->bindingTable && !(w->flags & TK_ALREADY_DEAD && e->type != DestroyNotify)
        && w->pathName) {
        if (m || e->type == VirtualEvent || e->type == ActivateNotify || e->type == DeactivateNotify
            || e->type == MouseWheelEvent)
            TkBindEventProc(w, e);
    }
    Tcl_Release((ClientData)w);
}

/* ================================================================ fila */
typedef struct TkWindowEvent {
    Tcl_Event header;
    XEvent event;
} TkWindowEvent;
static TkWindowEvent *ultimo_movimento;
static int colapsa_movimento = 1;
static int processa_evento_janela(Tcl_Event *ev, int flags) {
    TkWindowEvent *we = (TkWindowEvent *)ev;
    if (!(flags & TCL_WINDOW_EVENTS)) return 0;
    if (mos_tk13_g.restrict_proc) {
        Tk_RestrictAction r = mos_tk13_g.restrict_proc(mos_tk13_g.restrict_arg, &we->event);
        if (r == TK_DEFER_EVENT) return 0;
        if (r == TK_DISCARD_EVENT) {
            if (we == ultimo_movimento) ultimo_movimento = 0;
            return 1;
        }
    }
    if (we == ultimo_movimento) ultimo_movimento = 0;
    Tk_HandleEvent(&we->event);
    return 1;
}
void Tk_QueueWindowEvent(XEvent *eventPtr, Tcl_QueuePosition position) {
    if (eventPtr->type == MotionNotify && colapsa_movimento && ultimo_movimento && position == TCL_QUEUE_TAIL) {
        XEvent *u = &ultimo_movimento->event;
        if (u->xmotion.window == eventPtr->xmotion.window && u->xmotion.state == eventPtr->xmotion.state
            && u->xany.display == eventPtr->xany.display) {
            *u = *eventPtr;             /* o movimento pendente vira o novo */
            return;
        }
    }
    TkWindowEvent *we = (TkWindowEvent *)Tcl_Alloc(sizeof(TkWindowEvent));
    we->header.proc = processa_evento_janela;
    we->header.nextPtr = 0;
    we->event = *eventPtr;
    if (eventPtr->xany.display) eventPtr->xany.display->request++;
    Tcl_QueueEvent(&we->header, position);
    if (eventPtr->type == MotionNotify && position == TCL_QUEUE_TAIL) ultimo_movimento = we;
    else if (position == TCL_QUEUE_TAIL) ultimo_movimento = 0;
}
int Tk_CollapseMotionEvents(Display *display, int collapse) {
    (void)display;
    int ant = colapsa_movimento;
    colapsa_movimento = collapse;
    return ant;
}
Tk_RestrictProc *Tk_RestrictEvents(Tk_RestrictProc *proc, ClientData arg, ClientData *prevArgPtr) {
    Tk_RestrictProc *ant = mos_tk13_g.restrict_proc;
    *prevArgPtr = mos_tk13_g.restrict_arg;
    mos_tk13_g.restrict_proc = proc;
    mos_tk13_g.restrict_arg = arg;
    return ant;
}
void TkChangeEventWindow(XEvent *eventPtr, TkWindow *winPtr) {
    int x, y, sx, sy;
    if (eventPtr->xany.window == winPtr->window) return;
    Tk_GetRootCoords((Tk_Window)winPtr, &x, &y);
    switch (eventPtr->type) {
    case KeyPress: case KeyRelease: case ButtonPress: case ButtonRelease: case MotionNotify:
        sx = eventPtr->xkey.x_root;
        sy = eventPtr->xkey.y_root;
        eventPtr->xkey.x = sx - x;
        eventPtr->xkey.y = sy - y;
        eventPtr->xkey.subwindow = None;
        if (eventPtr->xkey.x < 0 || eventPtr->xkey.y < 0 || eventPtr->xkey.x >= Tk_Width(winPtr)
            || eventPtr->xkey.y >= Tk_Height(winPtr))
            eventPtr->xkey.same_screen = eventPtr->xkey.same_screen;
        break;
    case EnterNotify: case LeaveNotify:
        eventPtr->xcrossing.x = eventPtr->xcrossing.x_root - x;
        eventPtr->xcrossing.y = eventPtr->xcrossing.y_root - y;
        break;
    default: break;
    }
    eventPtr->xany.window = winPtr->window;
}

/* ================================================================ fonte de eventos do Tcl */
static int fonte_ok;
static void exibe_tudo(void) {
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr)
        for (TkWmInfo *wm = (TkWmInfo *)d->firstWmPtr; wm; wm = wm->prox) {
            TkWindow *t = wm->winPtr;
            MacDrawable *md = t ? t->privatePtr : 0;
            if (md && md->sujo && md->nswin && (t->flags & TK_MAPPED)) {
                md->sujo = 0;
                mos_tk13_ns_exibe(md);
            }
        }
}
static void fonte_setup(ClientData cd, int flags) {
    (void)cd;
    if (!(flags & TCL_WINDOW_EVENTS) || !mos_tk13_g.n_mains) return;
    Tcl_Time t = {0, 10000};
    Tcl_SetMaxBlockTime(&t);
}
static void fonte_check(ClientData cd, int flags) {
    (void)cd;
    if (!(flags & TCL_WINDOW_EVENTS)) return;
    exibe_tudo();
    mos_tk13_ns_processa(0);
}
static void fonte_saida(ClientData cd) {
    (void)cd;
    Tcl_DeleteEventSource(fonte_setup, fonte_check, 0);
    fonte_ok = 0;
}
void mos_tk13_eventos_init(void) {
    if (fonte_ok) return;
    fonte_ok = 1;
    Tcl_CreateEventSource(fonte_setup, fonte_check, 0);
    Tcl_CreateExitHandler(fonte_saida, 0);
}
void Tk_MacOSXSetupTkNotifier(void) { mos_tk13_eventos_init(); }
int XSync(Display *display, int flag) {
    (void)flag;
    exibe_tudo();
    if (display) display->request++;
    return 0;
}

/* ================================================================ ponteiro */
#define BOTOES (Button1Mask | Button2Mask | Button3Mask | Button4Mask | Button5Mask)
static void preenche_cruzamento(XEvent *e, int tipo, TkWindow *w, int detalhe, XEvent *modelo) {
    memset(e, 0, sizeof *e);
    e->xcrossing.type = tipo;
    e->xcrossing.serial = LastKnownRequestProcessed(w->display);
    e->xcrossing.display = w->display;
    e->xcrossing.window = w->window;
    e->xcrossing.root = XRootWindow(w->display, w->screenNum);
    e->xcrossing.time = modelo ? modelo->xcrossing.time : TkCurrentTime(w->dispPtr);
    e->xcrossing.x_root = modelo ? modelo->xcrossing.x_root : mos_tk13_g.ponteiro_x;
    e->xcrossing.y_root = modelo ? modelo->xcrossing.y_root : mos_tk13_g.ponteiro_y;
    int rx, ry;
    Tk_GetRootCoords((Tk_Window)w, &rx, &ry);
    e->xcrossing.x = e->xcrossing.x_root - rx;
    e->xcrossing.y = e->xcrossing.y_root - ry;
    e->xcrossing.mode = modelo ? modelo->xcrossing.mode : NotifyNormal;
    e->xcrossing.detail = detalhe;
    e->xcrossing.same_screen = True;
    e->xcrossing.focus = False;
    e->xcrossing.state = modelo ? modelo->xcrossing.state : mos_tk13_g.botoes | mos_tk13_g.mods;
}
static void manda(XEvent *e, Tcl_QueuePosition pos) {
    if (pos == TCL_QUEUE_TAIL + 100) Tk_HandleEvent(e);
    else Tk_QueueWindowEvent(e, pos);
}
void TkInOutEvents(XEvent *eventPtr, TkWindow *sourcePtr, TkWindow *destPtr, int leaveType, int enterType,
                   Tcl_QueuePosition position) {
    if (sourcePtr == destPtr) return;
    /* profundidade e ancestral comum */
    TkWindow *a, *b;
    int da = 0, db = 0;
    for (a = sourcePtr; a; a = a->parentPtr) { da++; if (a->flags & TK_TOP_LEVEL) break; }
    for (b = destPtr; b; b = b->parentPtr) { db++; if (b->flags & TK_TOP_LEVEL) break; }
    TkWindow *comum = 0;
    if (sourcePtr && destPtr && mos_tk13_topo_de(sourcePtr) == mos_tk13_topo_de(destPtr)) {
        a = sourcePtr;
        b = destPtr;
        int ia = da, ib = db;
        while (ia > ib) { a = a->parentPtr; ia--; }
        while (ib > ia) { b = b->parentPtr; ib--; }
        while (a != b) { a = a->parentPtr; b = b->parentPtr; }
        comum = a;
    }
    XEvent e;
    if (sourcePtr && leaveType) {
        if (comum == sourcePtr) {
            /* o destino é inferior à origem */
            preenche_cruzamento(&e, leaveType, sourcePtr, NotifyInferior, eventPtr);
            manda(&e, position);
        } else {
            preenche_cruzamento(&e, leaveType, sourcePtr, comum == destPtr ? NotifyAncestor
                                                         : (comum ? NotifyNonlinear : NotifyNonlinear), eventPtr);
            if (comum == destPtr) e.xcrossing.detail = NotifyAncestor;
            manda(&e, position);
            for (TkWindow *p = sourcePtr->parentPtr; p && p != comum; p = p->parentPtr) {
                preenche_cruzamento(&e, leaveType, p, comum == destPtr ? NotifyVirtual : NotifyNonlinearVirtual,
                                    eventPtr);
                manda(&e, position);
                if (p->flags & TK_TOP_LEVEL) break;
            }
        }
    }
    if (destPtr && enterType) {
        if (comum == destPtr) {
            preenche_cruzamento(&e, enterType, destPtr, NotifyInferior, eventPtr);
            manda(&e, position);
        } else {
            /* ancestrais primeiro, de cima para baixo */
            TkWindow *cam[64];
            int n = 0;
            for (TkWindow *p = destPtr->parentPtr; p && p != comum && n < 64; p = p->parentPtr) {
                cam[n++] = p;
                if (p->flags & TK_TOP_LEVEL) break;
            }
            while (n > 0) {
                preenche_cruzamento(&e, enterType, cam[--n], comum == sourcePtr ? NotifyVirtual : NotifyNonlinearVirtual,
                                    eventPtr);
                manda(&e, position);
            }
            preenche_cruzamento(&e, enterType, destPtr, comum == sourcePtr ? NotifyAncestor : NotifyNonlinear, eventPtr);
            manda(&e, position);
        }
    }
}
static TkWindow *alvo_ponteiro(TkWindow *w) {
    TkDisplay *d = w ? w->dispPtr : 0;
    if (d && d->buttonWinPtr && (mos_tk13_g.botoes & BOTOES)) return d->buttonWinPtr;   /* grab implícito */
    return w;
}
static void evento_botao(TkWindow *w, int tipo, int botao, int x_root, int y_root, unsigned int estado) {
    XEvent e;
    memset(&e, 0, sizeof e);
    if (!w->window) Tk_MakeWindowExist((Tk_Window)w);
    int rx, ry;
    Tk_GetRootCoords((Tk_Window)w, &rx, &ry);
    e.xbutton.type = tipo;
    e.xbutton.serial = LastKnownRequestProcessed(w->display);
    e.xbutton.display = w->display;
    e.xbutton.window = w->window;
    e.xbutton.root = XRootWindow(w->display, w->screenNum);
    e.xbutton.time = TkCurrentTime(w->dispPtr) + 1;
    w->dispPtr->lastEventTime = (Time)mos_tk13_ms();
    e.xbutton.time = w->dispPtr->lastEventTime;
    e.xbutton.x = x_root - rx;
    e.xbutton.y = y_root - ry;
    e.xbutton.x_root = x_root;
    e.xbutton.y_root = y_root;
    e.xbutton.state = estado;
    e.xbutton.button = (unsigned)botao;
    e.xbutton.same_screen = True;
    Tk_QueueWindowEvent(&e, TCL_QUEUE_TAIL);
}
void Tk_UpdatePointer(Tk_Window tkwin, int x, int y, int state) {
    TkWindow *w = TKW(tkwin);
    TkWindow *ant = mos_tk13_g.ponteiro_win;
    unsigned int velho = mos_tk13_g.botoes;
    mos_tk13_g.ponteiro_x = x;
    mos_tk13_g.ponteiro_y = y;
    /* entrada e saída só quando nenhum botão está preso (ou quando o grab implícito acaba) */
    if (w != ant && !(velho & BOTOES)) {
        XEvent m;
        memset(&m, 0, sizeof m);
        m.xcrossing.x_root = x;
        m.xcrossing.y_root = y;
        m.xcrossing.state = (unsigned)state;
        m.xcrossing.time = (Time)mos_tk13_ms();
        TkInOutEvents(&m, ant, w, LeaveNotify, EnterNotify, TCL_QUEUE_TAIL);
        mos_tk13_g.ponteiro_win = w;
        if (w) TkpSetCursor((TkpCursor)w->atts.cursor);
    }
    unsigned int mudou = (velho ^ (unsigned)state) & BOTOES;
    for (int b = 1; b <= 5; b++) {
        unsigned int bit = (unsigned)Button1Mask << (b - 1);
        if (!(mudou & bit)) continue;
        if (state & (int)bit) {
            TkWindow *alvo = (velho & BOTOES) ? alvo_ponteiro(ant ? ant : w) : w;
            if (!(velho & BOTOES) && w) {
                w->dispPtr->buttonWinPtr = w;
                alvo = w;
            }
            if (alvo) evento_botao(alvo, ButtonPress, b, x, y, (velho & ~BOTOES) | (velho & BOTOES) | mos_tk13_g.mods);
            velho |= bit;
        } else {
            TkWindow *alvo = alvo_ponteiro(w);
            if (alvo) evento_botao(alvo, ButtonRelease, b, x, y, velho | mos_tk13_g.mods);
            velho &= ~bit;
        }
    }
    int moveu = 1;
    mos_tk13_g.botoes = (unsigned)state & BOTOES;
    if (!mudou && moveu && w) {
        TkWindow *alvo = (mos_tk13_g.botoes && w->dispPtr->buttonWinPtr) ? w->dispPtr->buttonWinPtr : w;
        if (!alvo->window) Tk_MakeWindowExist((Tk_Window)alvo);
        XEvent e;
        memset(&e, 0, sizeof e);
        int rx, ry;
        Tk_GetRootCoords((Tk_Window)alvo, &rx, &ry);
        e.xmotion.type = MotionNotify;
        e.xmotion.serial = LastKnownRequestProcessed(alvo->display);
        e.xmotion.display = alvo->display;
        e.xmotion.window = alvo->window;
        e.xmotion.root = XRootWindow(alvo->display, alvo->screenNum);
        e.xmotion.time = (Time)mos_tk13_ms();
        e.xmotion.x = x - rx;
        e.xmotion.y = y - ry;
        e.xmotion.x_root = x;
        e.xmotion.y_root = y;
        e.xmotion.state = mos_tk13_g.botoes | mos_tk13_g.mods;
        e.xmotion.is_hint = NotifyNormal;
        e.xmotion.same_screen = True;
        Tk_QueueWindowEvent(&e, TCL_QUEUE_TAIL);
    }
    if (!(mos_tk13_g.botoes & BOTOES) && w && (velho != (unsigned)state) && mudou) {
        TkDisplay *d = w->dispPtr;
        TkWindow *b = d->buttonWinPtr;
        d->buttonWinPtr = 0;
        /* fim do grab implícito: o ponteiro pode estar sobre outra janela */
        if (b != w && b) {
            XEvent m;
            memset(&m, 0, sizeof m);
            m.xcrossing.x_root = x;
            m.xcrossing.y_root = y;
            m.xcrossing.state = (unsigned)state;
            m.xcrossing.time = (Time)mos_tk13_ms();
            m.xcrossing.mode = NotifyUngrab;
            TkInOutEvents(&m, b, w, LeaveNotify, EnterNotify, TCL_QUEUE_TAIL);
        }
        mos_tk13_g.ponteiro_win = w;
    }
}
int TkGenerateButtonEvent(int x, int y, Window window, unsigned int state) {
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr) {
        Tk_Window w = Tk_IdToWindow(d->display, window);
        if (w) {
            int rx, ry;
            Tk_GetRootCoords(w, &rx, &ry);
            Tk_UpdatePointer(w, x + rx, y + ry, (int)state);
            return 1;
        }
    }
    return 0;
}
/* mouse vindo do AppKit, em coordenadas do buffer da janela de topo */
void mos_tk13_mouse(TkWindow *topo, int tipo, int x, int y, int botao, unsigned int estado, int raiz_x, int raiz_y) {
    if (!topo || (topo->flags & TK_ALREADY_DEAD)) return;
    TkWindow *w = mos_tk13_janela_em(topo, x, y);
    if (x < 0 || y < 0 || x >= topo->changes.width || y >= topo->changes.height)
        w = (mos_tk13_g.botoes & BOTOES) ? w : 0;
    if (TkMacOSXGetCapture()) w = TKW(TkMacOSXGetCapture());
    mos_tk13_g.mods = estado & ~BOTOES;
    unsigned int b = mos_tk13_g.botoes;
    if (tipo == ButtonPress) b |= (unsigned)Button1Mask << (botao - 1);
    else if (tipo == ButtonRelease) b &= ~((unsigned)Button1Mask << (botao - 1));
    if (tipo == MouseWheelEvent) {
        TkWindow *f = w ? w : topo;
        if (!f->window) Tk_MakeWindowExist((Tk_Window)f);
        XEvent e;
        memset(&e, 0, sizeof e);
        e.xkey.type = MouseWheelEvent;
        e.xkey.serial = LastKnownRequestProcessed(f->display);
        e.xkey.display = f->display;
        e.xkey.window = f->window;
        e.xkey.root = XRootWindow(f->display, f->screenNum);
        e.xkey.time = (Time)mos_tk13_ms();
        e.xkey.x_root = raiz_x;
        e.xkey.y_root = raiz_y;
        int rx, ry;
        Tk_GetRootCoords((Tk_Window)f, &rx, &ry);
        e.xkey.x = raiz_x - rx;
        e.xkey.y = raiz_y - ry;
        e.xkey.state = mos_tk13_g.botoes | mos_tk13_g.mods;
        e.xkey.keycode = (unsigned)botao;   /* delta, como o Tk do macOS manda */
        e.xkey.same_screen = True;
        Tk_QueueWindowEvent(&e, TCL_QUEUE_TAIL);
        return;
    }
    Tk_UpdatePointer((Tk_Window)w, raiz_x, raiz_y, (int)(b | mos_tk13_g.mods));
}
void TkGetPointerCoords(Tk_Window tkwin, int *xPtr, int *yPtr) {
    int x, y;
    mos_tk13_ns_ponteiro(&x, &y);
    if (x < 0 && y < 0) { x = mos_tk13_g.ponteiro_x; y = mos_tk13_g.ponteiro_y; }
    if (tkwin) {
        int rx, ry;
        Tk_GetRootCoords(tkwin, &rx, &ry);
        x -= rx;
        y -= ry;
        if (x < 0 || y < 0 || x >= Tk_Width(tkwin) || y >= Tk_Height(tkwin)) x = y = -1;
    }
    *xPtr = x;
    *yPtr = y;
}
int XQueryPointer(Display *d, Window w1, Window *root, Window *child, int *rx, int *ry, int *wx, int *wy,
                  unsigned int *mask) {
    int x, y;
    mos_tk13_ns_ponteiro(&x, &y);
    if (x < 0 && y < 0) { x = mos_tk13_g.ponteiro_x; y = mos_tk13_g.ponteiro_y; }
    if (root) *root = XRootWindow(d, 0);
    if (rx) *rx = x;
    if (ry) *ry = y;
    int ox = 0, oy = 0;
    Tk_Window tw = Tk_IdToWindow(d, w1);
    if (tw) Tk_GetRootCoords(tw, &ox, &oy);
    if (wx) *wx = x - ox;
    if (wy) *wy = y - oy;
    if (child) *child = None;
    if (mask) *mask = mos_tk13_g.botoes | mos_tk13_g.mods;
    return True;
}
void TkPointerDeadWindow(TkWindow *winPtr) {
    if (mos_tk13_g.ponteiro_win == winPtr) mos_tk13_g.ponteiro_win = 0;
    if (winPtr->dispPtr->buttonWinPtr == winPtr) winPtr->dispPtr->buttonWinPtr = 0;
    if (winPtr->dispPtr->serverWinPtr == winPtr) winPtr->dispPtr->serverWinPtr = 0;
    if (TKW(mos_tk13_g.capture) == winPtr) mos_tk13_g.capture = 0;
}
void XWarpPointer(Display *display, Window src_w, Window dest_w, int src_x, int src_y, unsigned int src_width,
                  unsigned int src_height, int dest_x, int dest_y) {
    (void)src_w; (void)src_x; (void)src_y; (void)src_width; (void)src_height;
    int ox = 0, oy = 0;
    Tk_Window w = dest_w ? Tk_IdToWindow(display, dest_w) : 0;
    if (w) Tk_GetRootCoords(w, &ox, &oy);
    mos_tk13_g.ponteiro_x = ox + dest_x;
    mos_tk13_g.ponteiro_y = oy + dest_y;
    TkDisplay *d = TkGetDisplay(display);
    if (d) {
        d->warpWindow = dest_w;
        d->warpX = dest_x;
        d->warpY = dest_y;
    }
}
void TkpSetCapture(TkWindow *winPtr) { mos_tk13_g.capture = (Tk_Window)winPtr; }
Tk_Window TkMacOSXGetCapture(void) { return mos_tk13_g.capture; }
unsigned int TkMacOSXButtonKeyState(void) { return mos_tk13_g.botoes | mos_tk13_g.mods; }

/* ================================================================ teclado */
void mos_tk13_tecla(TkWindow *topo, int press, KeySym ks, const char *chars, unsigned int estado, int keycode) {
    if (!topo || (topo->flags & TK_ALREADY_DEAD)) return;
    TkDisplay *d = topo->dispPtr;
    TkWindow *w = d->focusPtr && d->focusPtr->mainPtr == topo->mainPtr ? d->focusPtr : topo;
    if (!w->window) Tk_MakeWindowExist((Tk_Window)w);
    mos_tk13_g.mods = estado & ~BOTOES;
    TkKeyEvent ke;
    memset(&ke, 0, sizeof ke);
    XKeyEvent *e = &ke.keyEvent;
    e->type = press ? KeyPress : KeyRelease;
    e->serial = LastKnownRequestProcessed(w->display);
    e->display = w->display;
    e->window = w->window;
    e->root = XRootWindow(w->display, w->screenNum);
    e->time = (Time)mos_tk13_ms();
    e->x_root = mos_tk13_g.ponteiro_x;
    e->y_root = mos_tk13_g.ponteiro_y;
    int rx, ry;
    Tk_GetRootCoords((Tk_Window)w, &rx, &ry);
    e->x = e->x_root - rx;
    e->y = e->y_root - ry;
    e->state = estado | mos_tk13_g.botoes;
    e->same_screen = True;
    /* o keycode carrega o keysym (até 16 bits) como no Tk do macOS; os caracteres ficam no trans_chars */
    e->keycode = keycode ? (unsigned)keycode : (unsigned)(ks & 0xffff);
    char *tc = ((XEvent *)e)->xkey.trans_chars;
    size_t n = chars ? strlen(chars) : 0;
    if (n >= XMaxTransChars) n = XMaxTransChars - 1;
    if (n) memcpy(tc, chars, n);
    tc[n] = 0;
    ((XEvent *)e)->xkey.nbytes = (char)n;
    /* guarda o keysym para o TkpGetKeySym (keycode alto = keysym) */
    if (ks) e->keycode = (unsigned)ks;
    Tk_QueueWindowEvent((XEvent *)e, TCL_QUEUE_TAIL);
}

/* ================================================================ foco */
typedef struct TkToplevelFocusInfo {
    TkWindow *topo, *foco;
    struct TkToplevelFocusInfo *prox;
} TkToplevelFocusInfo;
typedef struct TkDisplayFocusInfo {
    TkDisplay *d;
    TkWindow *focusWinPtr;          /* topo que tem o foco do sistema */
    TkWindow *focusOnMapPtr;
    int forceFocus;
    struct TkDisplayFocusInfo *prox;
} TkDisplayFocusInfo;
#define FOCO_GERADO 0x547   /* send_event dos FocusIn/Out gerados pelo Tk */
/* "focus -lastfor": a última janela com foco no topo de w (o próprio topo se nenhuma) */
TkWindow *mos_tk13_foco_ultimo(TkWindow *w) {
    TkWindow *t = mos_tk13_topo_de(w);
    if (!t || !w->mainPtr) return t;
    for (TkToplevelFocusInfo *tf = w->mainPtr->tlFocusPtr; tf; tf = tf->prox)
        if (tf->topo == t) return tf->foco ? tf->foco : t;
    return t;
}
static TkDisplayFocusInfo *foco_disp(TkMainInfo *m, TkDisplay *d) {
    for (TkDisplayFocusInfo *f = m->displayFocusPtr; f; f = f->prox)
        if (f->d == d) return f;
    TkDisplayFocusInfo *f = mos_tk13_alloc(sizeof *f);
    f->d = d;
    f->prox = m->displayFocusPtr;
    m->displayFocusPtr = f;
    return f;
}
static void manda_foco(TkWindow *w, int tipo, int detalhe) {
    if (!w || (w->flags & TK_ALREADY_DEAD) || !w->pathName) return;
    if (!w->window) Tk_MakeWindowExist((Tk_Window)w);
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xfocus.type = tipo;
    e.xfocus.serial = LastKnownRequestProcessed(w->display);
    e.xfocus.send_event = FOCO_GERADO;
    e.xfocus.display = w->display;
    e.xfocus.window = w->window;
    e.xfocus.mode = NotifyNormal;
    e.xfocus.detail = detalhe;
    Tk_HandleEvent(&e);
}
/* passa o foco de old para new com FocusOut/FocusIn nas janelas do caminho */
static void move_foco(TkWindow *velho, TkWindow *novo) {
    if (velho == novo) return;
    if (velho) {
        manda_foco(velho, FocusOut, NotifyAncestor);
        for (TkWindow *p = velho->parentPtr; p && !(velho->flags & TK_TOP_LEVEL); p = p->parentPtr) {
            int contem = 0;
            for (TkWindow *q = novo; q; q = q->parentPtr) if (q == p) { contem = 1; break; }
            if (contem) break;
            manda_foco(p, FocusOut, NotifyVirtual);
            if (p->flags & TK_TOP_LEVEL) break;
        }
    }
    if (novo) {
        TkWindow *cam[64];
        int n = 0;
        if (!(novo->flags & TK_TOP_LEVEL))
            for (TkWindow *p = novo->parentPtr; p && n < 64; p = p->parentPtr) {
                int contem = 0;
                for (TkWindow *q = velho; q; q = q->parentPtr) if (q == p) { contem = 1; break; }
                if (contem) break;
                cam[n++] = p;
                if (p->flags & TK_TOP_LEVEL) break;
            }
        while (n > 0) manda_foco(cam[--n], FocusIn, NotifyVirtual);
        manda_foco(novo, FocusIn, NotifyAncestor);
    }
}
static void foco_ao_mapear(ClientData cd, XEvent *e) {
    TkWindow *w = cd;
    if (e->type != MapNotify || !w->mainPtr) return;
    TkDisplayFocusInfo *df = foco_disp(w->mainPtr, w->dispPtr);
    Tk_DeleteEventHandler((Tk_Window)w, StructureNotifyMask, foco_ao_mapear, cd);
    if (df->focusOnMapPtr != w) return;
    df->focusOnMapPtr = 0;
    TkSetFocusWin(w, df->forceFocus);
}
void TkSetFocusWin(TkWindow *winPtr, int force) {
    if (!winPtr || (winPtr->flags & TK_ALREADY_DEAD) || !winPtr->mainPtr) return;
    TkDisplay *d = winPtr->dispPtr;
    TkMainInfo *m = winPtr->mainPtr;
    /* janela (ou ancestral até o topo) ainda não mapeada: o foco espera o MapNotify, como no Tk */
    int todas = 1;
    for (TkWindow *p = winPtr;; p = p->parentPtr) {
        if (!p) return;
        if (!(p->flags & TK_MAPPED)) todas = 0;
        if (p->flags & TK_TOP_HIERARCHY) break;
    }
    if (!todas) {
        TkDisplayFocusInfo *df0 = foco_disp(m, d);
        if (df0->focusOnMapPtr)
            Tk_DeleteEventHandler((Tk_Window)df0->focusOnMapPtr, StructureNotifyMask, foco_ao_mapear,
                                  (ClientData)df0->focusOnMapPtr);
        df0->focusOnMapPtr = winPtr;
        df0->forceFocus = force;
        Tk_CreateEventHandler((Tk_Window)winPtr, StructureNotifyMask, foco_ao_mapear, (ClientData)winPtr);
        return;
    }
    TkWindow *topo = TkWmFocusToplevel(winPtr);
    if (!topo) topo = mos_tk13_topo_de(winPtr);
    TkToplevelFocusInfo *tf;
    for (tf = m->tlFocusPtr; tf; tf = tf->prox)
        if (tf->topo == topo) break;
    if (!tf) {
        tf = mos_tk13_alloc(sizeof *tf);
        tf->topo = topo;
        tf->prox = m->tlFocusPtr;
        m->tlFocusPtr = tf;
    }
    tf->foco = winPtr;
    TkDisplayFocusInfo *df = foco_disp(m, d);
    /* o foco só muda de fato se o topo é o ativo (ou se force) */
    if (df->focusWinPtr == topo || force || !df->focusWinPtr) {
        if (force && df->focusWinPtr != topo) {
            TkpClaimFocus(topo, force);
            df->focusWinPtr = topo;
        }
        if (!df->focusWinPtr) df->focusWinPtr = topo;
        TkWindow *velho = d->focusPtr;
        d->focusPtr = winPtr;
        move_foco(velho, winPtr);
    }
}
TkWindow *TkGetFocusWin(TkWindow *winPtr) {
    if (!winPtr) return 0;
    TkDisplay *d = winPtr->dispPtr;
    TkWindow *f = d->focusPtr;
    if (f && f->mainPtr == winPtr->mainPtr && !(f->flags & TK_ALREADY_DEAD)) return f;
    return 0;
}
TkWindow *TkFocusKeyEvent(TkWindow *winPtr, XEvent *eventPtr) {
    TkDisplay *d = winPtr->dispPtr;
    TkWindow *f = d->focusPtr;
    if (!f || f->mainPtr != winPtr->mainPtr || (f->flags & TK_ALREADY_DEAD)) {
        /* sem foco: a tecla vai para o topo da janela de onde veio, se ela for da aplicação */
        return winPtr->mainPtr ? winPtr : 0;
    }
    if (f != winPtr) TkChangeEventWindow(eventPtr, f);
    return f;
}
int TkFocusFilterEvent(TkWindow *winPtr, XEvent *eventPtr) {
    /* os FocusIn/Out do sistema (ativar/desativar uma janela) chegam por mos_tk13_ativa_topo; os gerados aqui
       passam direto */
    (void)winPtr;
    return eventPtr->xfocus.send_event == FOCO_GERADO || eventPtr->xfocus.send_event == True;
}
void TkFocusDeadWindow(TkWindow *winPtr) {
    TkMainInfo *m = winPtr->mainPtr;
    TkDisplay *d = winPtr->dispPtr;
    if (m) {
        for (TkToplevelFocusInfo **pp = &m->tlFocusPtr; *pp;) {
            TkToplevelFocusInfo *t = *pp;
            if (t->topo == winPtr) {
                *pp = t->prox;
                free(t);
                continue;
            }
            if (t->foco == winPtr) t->foco = t->topo;
            pp = &t->prox;
        }
        for (TkDisplayFocusInfo *f = m->displayFocusPtr; f; f = f->prox) {
            if (f->focusWinPtr == winPtr) f->focusWinPtr = 0;
            if (f->focusOnMapPtr == winPtr) f->focusOnMapPtr = 0;
        }
    }
    if (d->focusPtr == winPtr) {
        /* o foco volta para o topo da janela (se ele não está morrendo também) */
        TkWindow *t = mos_tk13_topo_de(winPtr);
        d->focusPtr = (t && t != winPtr && !(t->flags & TK_ALREADY_DEAD)) ? t : 0;
    }
    if (d->implicitWinPtr == winPtr) d->implicitWinPtr = 0;
}
void TkFocusFree(TkMainInfo *mainPtr) {
    if (!mainPtr) return;
    while (mainPtr->tlFocusPtr) {
        TkToplevelFocusInfo *t = mainPtr->tlFocusPtr;
        mainPtr->tlFocusPtr = t->prox;
        free(t);
    }
    while (mainPtr->displayFocusPtr) {
        TkDisplayFocusInfo *f = mainPtr->displayFocusPtr;
        mainPtr->displayFocusPtr = f->prox;
        free(f);
    }
}
int TkpChangeFocus(TkWindow *winPtr, int force) {
    TkWindow *t = mos_tk13_topo_de(winPtr);
    if (t && (force || mos_tk13_ns_frente_app())) TkpClaimFocus(t, force);
    return (int)LastKnownRequestProcessed(winPtr->display);
}
void TkpClaimFocus(TkWindow *topLevelPtr, int force) {
    (void)force;
    MacDrawable *md = topLevelPtr ? topLevelPtr->privatePtr : 0;
    if (md && md->nswin) mos_tk13_ns_frente(md);
}
void XSetInputFocus(Display *d, Window w, int i, Time t) {
    (void)i; (void)t;
    Tk_Window tw = Tk_IdToWindow(d, w);
    if (tw) TkSetFocusWin(TKW(tw), 1);
}
/* ativar/desativar uma janela de topo (vem do AppKit) */
void mos_tk13_ativa_topo(TkWindow *topo, int ativo) {
    if (!topo || !topo->mainPtr || (topo->flags & TK_ALREADY_DEAD)) return;
    TkMainInfo *m = topo->mainPtr;
    TkDisplay *d = topo->dispPtr;
    TkDisplayFocusInfo *df = foco_disp(m, d);
    TkGenerateActivateEvents(topo, ativo);
    if (ativo) {
        df->focusWinPtr = topo;
        TkWindow *alvo = topo;
        for (TkToplevelFocusInfo *t = m->tlFocusPtr; t; t = t->prox)
            if (t->topo == topo && t->foco && !(t->foco->flags & TK_ALREADY_DEAD)) alvo = t->foco;
        TkWindow *velho = d->focusPtr;
        d->focusPtr = alvo;
        move_foco(velho && velho->mainPtr == m ? velho : 0, alvo);
    } else {
        if (df->focusWinPtr == topo) df->focusWinPtr = 0;
        TkWindow *velho = d->focusPtr;
        if (velho && mos_tk13_topo_de(velho) == topo) {
            move_foco(velho, 0);
            d->focusPtr = 0;
        }
        TkSuspendClipboard();
    }
}
void TkGenerateActivateEvents(TkWindow *winPtr, int active) {
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xany.type = active ? ActivateNotify : DeactivateNotify;
    e.xany.serial = LastKnownRequestProcessed(winPtr->display);
    e.xany.send_event = False;
    e.xany.display = winPtr->display;
    e.xany.window = winPtr->window;
    TkQueueEventForAllChildren(winPtr, &e);
}

/* ================================================================ grab */
int Tk_Grab(Tcl_Interp *interp, Tk_Window tkwin, int grabGlobal) {
    TkWindow *w = TKW(tkwin);
    TkDisplay *d = w->dispPtr;
    if (d->grabWinPtr && d->grabWinPtr != w && d->grabWinPtr->mainPtr != w->mainPtr && !grabGlobal) {
        /* outra aplicação do processo tem um grab global */
        if (d->grabFlags & 1) {
            mos_tk13_erro(interp, "grab failed: another application has grab");
            return TCL_ERROR;
        }
    }
    if (d->grabWinPtr == w && ((d->grabFlags & 1) != 0) == (grabGlobal != 0)) return TCL_OK;
    if (d->grabWinPtr) Tk_Ungrab((Tk_Window)d->grabWinPtr);
    if (!w->window) Tk_MakeWindowExist(tkwin);
    d->grabWinPtr = w;
    d->grabFlags = grabGlobal ? 1 : 0;
    w->flags |= TK_GRAB_FLAG;
    /* o ponteiro que estava fora da árvore sai das janelas excluídas */
    TkWindow *p = mos_tk13_g.ponteiro_win;
    if (p && TkPositionInTree(p, w) == TK_GRAB_EXCLUDED) {
        XEvent m;
        memset(&m, 0, sizeof m);
        m.xcrossing.x_root = mos_tk13_g.ponteiro_x;
        m.xcrossing.y_root = mos_tk13_g.ponteiro_y;
        m.xcrossing.mode = NotifyGrab;
        m.xcrossing.time = (Time)mos_tk13_ms();
        TkInOutEvents(&m, p, w, LeaveNotify, EnterNotify, TCL_QUEUE_MARK);
    }
    return TCL_OK;
}
void Tk_Ungrab(Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    TkDisplay *d = w->dispPtr;
    if (d->grabWinPtr != w) return;
    d->grabWinPtr = 0;
    d->grabFlags = 0;
    d->eventualGrabWinPtr = 0;
    w->flags &= ~TK_GRAB_FLAG;
    TkWindow *p = mos_tk13_g.ponteiro_win;
    if (p && p != w && TkPositionInTree(p, w) == TK_GRAB_EXCLUDED) {
        XEvent m;
        memset(&m, 0, sizeof m);
        m.xcrossing.x_root = mos_tk13_g.ponteiro_x;
        m.xcrossing.y_root = mos_tk13_g.ponteiro_y;
        m.xcrossing.mode = NotifyUngrab;
        m.xcrossing.time = (Time)mos_tk13_ms();
        TkInOutEvents(&m, w, p, LeaveNotify, EnterNotify, TCL_QUEUE_MARK);
    }
}
int TkGrabState(TkWindow *winPtr) {
    TkWindow *g = winPtr->dispPtr->grabWinPtr;
    if (!g) return TK_GRAB_NONE;
    if ((winPtr->mainPtr != g->mainPtr) && !(winPtr->dispPtr->grabFlags & 1)) return TK_GRAB_NONE;
    for (TkWindow *p = winPtr; p; p = p->parentPtr) {
        if (p == g) return TK_GRAB_IN_TREE;
        if (p->flags & TK_TOP_LEVEL) break;
    }
    for (TkWindow *p = g; p; p = p->parentPtr) {
        if (p == winPtr) return TK_GRAB_ANCESTOR;
        if (p->flags & TK_TOP_LEVEL) break;
    }
    return TK_GRAB_EXCLUDED;
}
int TkPointerEvent(XEvent *eventPtr, TkWindow *winPtr) {
    TkDisplay *d = winPtr->dispPtr;
    if (!d->grabWinPtr) return 1;
    int s = TkGrabState(winPtr);
    switch (eventPtr->type) {
    case EnterNotify: case LeaveNotify:
        if (eventPtr->xcrossing.mode == NotifyGrab || eventPtr->xcrossing.mode == NotifyUngrab) return 1;
        return s == TK_GRAB_IN_TREE || s == TK_GRAB_NONE || s == TK_GRAB_ANCESTOR;
    case ButtonPress: case ButtonRelease: case MotionNotify:
        if (s == TK_GRAB_EXCLUDED || s == TK_GRAB_ANCESTOR) {
            /* fora da árvore do grab: o evento vai para a janela do grab (sem as bindings da de fora) */
            XEvent e = *eventPtr;
            TkChangeEventWindow(&e, d->grabWinPtr);
            if (d->grabWinPtr != winPtr) {
                Tk_HandleEvent(&e);
                return 0;
            }
        }
        return 1;
    default: return 1;
    }
}
void TkGrabDeadWindow(TkWindow *winPtr) {
    TkDisplay *d = winPtr->dispPtr;
    if (d->grabWinPtr == winPtr) {
        d->grabWinPtr = 0;
        d->grabFlags = 0;
    }
    if (d->eventualGrabWinPtr == winPtr) d->eventualGrabWinPtr = 0;
}
int XGrabPointer(Display *d, Window w1, int b, unsigned int ui, int i1, int i2, Window w2, XCursor c, Time t) {
    (void)b; (void)ui; (void)i1; (void)i2; (void)w2; (void)c; (void)t;
    Tk_Window w = Tk_IdToWindow(d, w1);
    if (w) TkpSetCapture(TKW(w));
    return GrabSuccess;
}
void XUngrabPointer(Display *d, Time t) { (void)d; (void)t; TkpSetCapture(0); }
static Window teclado_preso;
int XGrabKeyboard(Display *d, Window w, int b, int i1, int i2, Time t) {
    (void)d; (void)b; (void)i1; (void)i2; (void)t;
    teclado_preso = w;
    return GrabSuccess;
}
void XUngrabKeyboard(Display *d, Time t) { (void)d; (void)t; teclado_preso = None; }

/* ================================================================ átomos */
static const char *const atomos_x[] = {
    0, "PRIMARY", "SECONDARY", "ARC", "ATOM", "BITMAP", "CARDINAL", "COLORMAP", "CURSOR", "CUT_BUFFER0",
    "CUT_BUFFER1", "CUT_BUFFER2", "CUT_BUFFER3", "CUT_BUFFER4", "CUT_BUFFER5", "CUT_BUFFER6", "CUT_BUFFER7",
    "DRAWABLE", "FONT", "INTEGER", "PIXMAP", "POINT", "RECTANGLE", "RESOURCE_MANAGER", "RGB_COLOR_MAP",
    "RGB_BEST_MAP", "RGB_BLUE_MAP", "RGB_DEFAULT_MAP", "RGB_GRAY_MAP", "RGB_GREEN_MAP", "RGB_RED_MAP", "STRING",
    "VISUALID", "WINDOW", "WM_COMMAND", "WM_HINTS", "WM_CLIENT_MACHINE", "WM_ICON_NAME", "WM_ICON_SIZE",
    "WM_NAME", "WM_NORMAL_HINTS", "WM_SIZE_HINTS", "WM_ZOOM_HINTS", "MIN_SPACE", "NORM_SPACE", "MAX_SPACE",
    "END_SPACE", "SUPERSCRIPT_X", "SUPERSCRIPT_Y", "SUBSCRIPT_X", "SUBSCRIPT_Y", "UNDERLINE_POSITION",
    "UNDERLINE_THICKNESS", "STRIKEOUT_ASCENT", "STRIKEOUT_DESCENT", "ITALIC_ANGLE", "X_HEIGHT", "QUAD_WIDTH",
    "WEIGHT", "POINT_SIZE", "RESOLUTION", "COPYRIGHT", "NOTICE", "FONT_NAME", "FAMILY_NAME", "FULL_NAME",
    "CAP_HEIGHT", "WM_CLASS", "WM_TRANSIENT_FOR",
};
#define N_ATOMOS_X ((int)(sizeof atomos_x / sizeof atomos_x[0]))
static void atomos_init(TkDisplay *d) {
    if (d->atomInit) return;
    d->atomInit = 1;
    Tcl_InitHashTable(&d->nameTable, TCL_STRING_KEYS);
    Tcl_InitHashTable(&d->atomTable, TCL_ONE_WORD_KEYS);
    for (int i = 1; i < N_ATOMOS_X; i++) {
        int novo;
        Tcl_HashEntry *n = Tcl_CreateHashEntry(&d->nameTable, atomos_x[i], &novo);
        Tcl_SetHashValue(n, (ClientData)(uintptr_t)i);
        Tcl_HashEntry *a = Tcl_CreateHashEntry(&d->atomTable, (char *)(uintptr_t)i, &novo);
        Tcl_SetHashValue(a, Tcl_GetHashKey(&d->nameTable, n));
    }
    if (!mos_tk13_g.prox_atomo) mos_tk13_g.prox_atomo = XA_LAST_PREDEFINED + 1;
}
Atom XInternAtom(Display *display, const char *atom_name, int only_if_exists) {
    TkDisplay *d = TkGetDisplay(display);
    if (!d || !atom_name) return None;
    atomos_init(d);
    Tcl_HashEntry *h = Tcl_FindHashEntry(&d->nameTable, atom_name);
    if (h) return (Atom)(uintptr_t)Tcl_GetHashValue(h);
    if (only_if_exists) return None;
    int novo;
    Atom a = mos_tk13_g.prox_atomo++;
    h = Tcl_CreateHashEntry(&d->nameTable, atom_name, &novo);
    Tcl_SetHashValue(h, (ClientData)(uintptr_t)a);
    Tcl_HashEntry *r = Tcl_CreateHashEntry(&d->atomTable, (char *)(uintptr_t)a, &novo);
    Tcl_SetHashValue(r, Tcl_GetHashKey(&d->nameTable, h));
    return a;
}
static const char *nome_atomo(TkDisplay *d, Atom a) {
    if (!d) return 0;
    atomos_init(d);
    Tcl_HashEntry *h = Tcl_FindHashEntry(&d->atomTable, (char *)(uintptr_t)a);
    return h ? (const char *)Tcl_GetHashValue(h) : 0;
}
Atom Tk_InternAtom(Tk_Window tkwin, const char *name) { return XInternAtom(Tk_Display(tkwin), name, False); }
const char *Tk_GetAtomName(Tk_Window tkwin, Atom atom) {
    const char *n = nome_atomo(TKW(tkwin)->dispPtr, atom);
    return n ? n : "?bad atom?";
}
char *XGetAtomName(Display *d, Atom a) {
    const char *n = nome_atomo(TkGetDisplay(d), a);
    return n ? mos_tk13_strdup(n) : 0;
}

/* ================================================================ propriedades (guardadas por janela) */
typedef struct mos_tk13_prop {
    Window w;
    Atom nome, tipo;
    int formato;
    unsigned char *dados;
    int n;                          /* itens */
    struct mos_tk13_prop *prox;
} mos_tk13_prop;
static mos_tk13_prop *props;
static int tam_item(int formato) { return formato == 32 ? (int)sizeof(long) : formato == 16 ? 2 : 1; }
void XChangeProperty(Display *d, Window w, Atom a1, Atom a2, int i1, int i2, const unsigned char *c, int i3) {
    mos_tk13_prop *p;
    for (p = props; p; p = p->prox)
        if (p->w == w && p->nome == a1) break;
    if (!p) {
        p = mos_tk13_alloc(sizeof *p);
        p->w = w;
        p->nome = a1;
        p->prox = props;
        props = p;
        i2 = PropModeReplace;
    }
    int ti = tam_item(i1);
    if (i2 == PropModeReplace || p->formato != i1 || p->tipo != a2) {
        free(p->dados);
        p->dados = mos_tk13_alloc((size_t)(i3 * ti) + 1);
        if (i3) memcpy(p->dados, c, (size_t)(i3 * ti));
        p->n = i3;
    } else {
        unsigned char *n = mos_tk13_alloc((size_t)((p->n + i3) * ti) + 1);
        if (i2 == PropModeAppend) {
            memcpy(n, p->dados, (size_t)(p->n * ti));
            memcpy(n + p->n * ti, c, (size_t)(i3 * ti));
        } else {
            memcpy(n, c, (size_t)(i3 * ti));
            memcpy(n + i3 * ti, p->dados, (size_t)(p->n * ti));
        }
        free(p->dados);
        p->dados = n;
        p->n += i3;
    }
    p->tipo = a2;
    p->formato = i1;
    Tk_Window tw = Tk_IdToWindow(d, w);
    if (tw && (TKW(tw)->atts.event_mask & PropertyChangeMask)) {
        XEvent e;
        memset(&e, 0, sizeof e);
        e.xproperty.type = PropertyNotify;
        e.xproperty.display = d;
        e.xproperty.window = w;
        e.xproperty.atom = a1;
        e.xproperty.time = (Time)mos_tk13_ms();
        e.xproperty.state = PropertyNewValue;
        Tk_QueueWindowEvent(&e, TCL_QUEUE_TAIL);
    }
}
int XGetWindowProperty(Display *d, Window w, Atom a1, long l1, long l2, int b, Atom a2, Atom *ap, int *ip,
                       unsigned long *ulp1, unsigned long *ulp2, unsigned char **cpp) {
    (void)d;
    mos_tk13_prop *p, **pp = &props;
    for (p = props; p; pp = &p->prox, p = p->prox)
        if (p->w == w && p->nome == a1) break;
    *cpp = 0;
    if (!p) {
        *ap = None;
        *ip = 0;
        *ulp1 = *ulp2 = 0;
        return Success;
    }
    *ap = p->tipo;
    *ip = p->formato;
    if (a2 != AnyPropertyType && a2 != p->tipo) {
        *ulp1 = 0;
        *ulp2 = (unsigned long)(p->n * tam_item(p->formato));
        return Success;
    }
    int ti = tam_item(p->formato);
    long ini = l1 * 4, tot = (long)p->n * ti;
    if (ini > tot) return BadValue;
    long len = l2 * 4;
    if (len > tot - ini) len = tot - ini;
    *cpp = mos_tk13_alloc((size_t)len + 1);
    memcpy(*cpp, p->dados + ini, (size_t)len);
    *ulp1 = (unsigned long)(len / ti);
    *ulp2 = (unsigned long)(tot - ini - len);
    if (b && *ulp2 == 0) {
        *pp = p->prox;
        free(p->dados);
        free(p);
    }
    return Success;
}
static void props_da_janela_somem(Window w) {
    for (mos_tk13_prop **pp = &props; *pp;) {
        if ((*pp)->w == w) {
            mos_tk13_prop *p = *pp;
            *pp = p->prox;
            free(p->dados);
            free(p);
        } else pp = &(*pp)->prox;
    }
}
void TkSelPropProc(XEvent *eventPtr) { (void)eventPtr; /* INCR entre processos não existe: tudo é local */ }

/* ================================================================ seleção */
#define TK_SEL_BYTES_AT_ONCE 4000
typedef struct TkSelectionInfo {
    Atom selection;
    Tk_Window owner;
    int serial;
    Time time;
    Tk_LostSelProc *clearProc;
    ClientData clearData;
    struct TkSelectionInfo *nextPtr;
} TkSelectionInfo;
typedef struct TkClipboardBuffer {
    char *buffer;
    long length;
    struct TkClipboardBuffer *nextPtr;
} TkClipboardBuffer;
typedef struct TkClipboardTarget {
    Atom type, format;
    TkClipboardBuffer *firstBufferPtr, *lastBufferPtr;
    struct TkClipboardTarget *nextPtr;
} TkClipboardTarget;
void TkSelInit(Tk_Window tkwin) {
    TkDisplay *d = TKW(tkwin)->dispPtr;
    if (!d->multipleAtom) {
        d->multipleAtom = Tk_InternAtom(tkwin, "MULTIPLE");
        d->incrAtom = Tk_InternAtom(tkwin, "INCR");
        d->targetsAtom = Tk_InternAtom(tkwin, "TARGETS");
        d->timestampAtom = Tk_InternAtom(tkwin, "TIMESTAMP");
        d->textAtom = Tk_InternAtom(tkwin, "TEXT");
        d->compoundTextAtom = Tk_InternAtom(tkwin, "COMPOUND_TEXT");
        d->applicationAtom = Tk_InternAtom(tkwin, "TK_APPLICATION");
        d->windowAtom = Tk_InternAtom(tkwin, "TK_WINDOW");
        d->clipboardAtom = Tk_InternAtom(tkwin, "CLIPBOARD");
        d->utf8Atom = Tk_InternAtom(tkwin, "UTF8_STRING");
    }
}
void Tk_CreateSelHandler(Tk_Window tkwin, Atom selection, Atom target, Tk_SelectionProc *proc,
                         ClientData clientData, Atom format) {
    TkWindow *w = TKW(tkwin);
    TkSelHandler *h;
    for (h = w->selHandlerList; h; h = h->nextPtr)
        if (h->selection == selection && h->target == target) break;
    if (!h) {
        h = mos_tk13_alloc(sizeof *h);
        h->nextPtr = w->selHandlerList;
        w->selHandlerList = h;
    }
    h->selection = selection;
    h->target = target;
    h->format = format;
    h->proc = proc;
    h->clientData = clientData;
    h->size = format == XA_STRING ? 8 : 32;
    /* STRING também responde por UTF8_STRING (como o Tk faz) */
    if (target == XA_STRING && format == XA_STRING) {
        Atom u = Tk_InternAtom(tkwin, "UTF8_STRING");
        TkSelHandler *k;
        for (k = w->selHandlerList; k; k = k->nextPtr)
            if (k->selection == selection && k->target == u) break;
        if (!k) {
            k = mos_tk13_alloc(sizeof *k);
            k->nextPtr = w->selHandlerList;
            w->selHandlerList = k;
            k->selection = selection;
            k->target = u;
            k->format = u;
            k->proc = proc;
            k->clientData = clientData;
            k->size = 8;
        }
    }
}
void Tk_DeleteSelHandler(Tk_Window tkwin, Atom selection, Atom target) {
    TkWindow *w = TKW(tkwin);
    for (TkSelHandler **pp = &w->selHandlerList; *pp;) {
        TkSelHandler *h = *pp;
        if (h->selection == selection && h->target == target) {
            *pp = h->nextPtr;
            free(h);
        } else pp = &h->nextPtr;
    }
}
static TkSelectionInfo *info_sel(TkDisplay *d, Atom sel) {
    for (TkSelectionInfo *i = d->selectionInfoPtr; i; i = i->nextPtr)
        if (i->selection == sel) return i;
    return 0;
}
void Tk_OwnSelection(Tk_Window tkwin, Atom selection, Tk_LostSelProc *proc, ClientData clientData) {
    TkWindow *w = TKW(tkwin);
    TkDisplay *d = w->dispPtr;
    TkSelInit(tkwin);
    TkSelectionInfo *i = info_sel(d, selection);
    if (!i) {
        i = mos_tk13_alloc(sizeof *i);
        i->selection = selection;
        i->nextPtr = d->selectionInfoPtr;
        d->selectionInfoPtr = i;
    } else if (i->clearProc && (i->owner != tkwin || i->clearProc != proc || i->clearData != clientData)) {
        Tk_LostSelProc *cp = i->clearProc;
        ClientData cd = i->clearData;
        i->clearProc = 0;
        cp(cd);
    }
    i->owner = tkwin;
    i->serial = (int)NextRequest(w->display);
    i->time = TkCurrentTime(d);
    i->clearProc = proc;
    i->clearData = clientData;
}
void Tk_ClearSelection(Tk_Window tkwin, Atom selection) {
    TkDisplay *d = TKW(tkwin)->dispPtr;
    for (TkSelectionInfo **pp = &d->selectionInfoPtr; *pp; pp = &(*pp)->nextPtr) {
        TkSelectionInfo *i = *pp;
        if (i->selection != selection) continue;
        *pp = i->nextPtr;
        if (i->clearProc) i->clearProc(i->clearData);
        free(i);
        return;
    }
}
static void limpa_clip(TkDisplay *d) {
    while (d->clipTargetPtr) {
        TkClipboardTarget *t = d->clipTargetPtr;
        d->clipTargetPtr = t->nextPtr;
        while (t->firstBufferPtr) {
            TkClipboardBuffer *b = t->firstBufferPtr;
            t->firstBufferPtr = b->nextPtr;
            free(b->buffer);
            free(b);
        }
        free(t);
    }
}
static int proc_clip(ClientData cd, int offset, char *buffer, int maxBytes) {
    TkClipboardTarget *t = cd;
    long total = 0;
    for (TkClipboardBuffer *b = t->firstBufferPtr; b; b = b->nextPtr) total += b->length;
    if (offset >= total) return 0;
    int n = 0;
    long pos = 0;
    for (TkClipboardBuffer *b = t->firstBufferPtr; b && n < maxBytes; b = b->nextPtr) {
        if (pos + b->length <= offset) { pos += b->length; continue; }
        long ini = offset > pos ? offset - pos : 0;
        long q = b->length - ini;
        if (q > maxBytes - n) q = maxBytes - n;
        memcpy(buffer + n, b->buffer + ini, (size_t)q);
        n += (int)q;
        pos += b->length;
        offset = (int)pos;
    }
    buffer[n] = 0;
    return n;
}
static void perdeu_clip(ClientData cd) {
    TkDisplay *d = cd;
    d->clipboardActive = 0;
    limpa_clip(d);
}
int TkClipInit(Tcl_Interp *interp, TkDisplay *dispPtr) {
    (void)interp;
    dispPtr->clipTargetPtr = 0;
    dispPtr->clipboardActive = 0;
    dispPtr->clipboardAppPtr = 0;
    return TCL_OK;
}
void TkClipCleanup(TkDisplay *dispPtr) {
    limpa_clip(dispPtr);
    if (dispPtr->clipWindow) {
        Tk_DeleteSelHandler(dispPtr->clipWindow, dispPtr->clipboardAtom, dispPtr->applicationAtom);
        Tk_DeleteSelHandler(dispPtr->clipWindow, dispPtr->clipboardAtom, dispPtr->windowAtom);
        dispPtr->clipWindow = 0;
    }
}
int Tk_ClipboardClear(Tcl_Interp *interp, Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    TkDisplay *d = w->dispPtr;
    TkSelInit(tkwin);
    if (!d->clipWindow) d->clipWindow = (Tk_Window)w->mainPtr->winPtr;
    limpa_clip(d);
    if (d->clipboardAppPtr != w->mainPtr) d->clipboardAppPtr = w->mainPtr;
    Tk_OwnSelection(d->clipWindow, d->clipboardAtom, perdeu_clip, d);
    d->clipboardActive = 1;
    mos_tk13_ns_copia("");
    (void)interp;
    return TCL_OK;
}
static void clip_para_sistema(TkDisplay *d) {
    for (TkClipboardTarget *t = d->clipTargetPtr; t; t = t->nextPtr)
        if (t->type == XA_STRING || t->type == d->utf8Atom) {
            Tcl_DString ds;
            Tcl_DStringInit(&ds);
            for (TkClipboardBuffer *b = t->firstBufferPtr; b; b = b->nextPtr)
                Tcl_DStringAppend(&ds, b->buffer, (int)b->length);
            mos_tk13_ns_copia(Tcl_DStringValue(&ds));
            Tcl_DStringFree(&ds);
            return;
        }
}
int Tk_ClipboardAppend(Tcl_Interp *interp, Tk_Window tkwin, Atom target, Atom format, char *buffer) {
    TkWindow *w = TKW(tkwin);
    TkDisplay *d = w->dispPtr;
    if (d->clipboardAppPtr != w->mainPtr || !d->clipboardActive) Tk_ClipboardClear(interp, tkwin);
    TkClipboardTarget *t;
    for (t = d->clipTargetPtr; t; t = t->nextPtr)
        if (t->type == target) break;
    if (!t) {
        t = mos_tk13_alloc(sizeof *t);
        t->type = target;
        t->format = format;
        t->nextPtr = d->clipTargetPtr;
        d->clipTargetPtr = t;
        Tk_CreateSelHandler(d->clipWindow, d->clipboardAtom, target, proc_clip, t, format);
    } else if (t->format != format) {
        mos_tk13_erro(interp, "format \"%s\" does not match current format \"%s\" for %s", Tk_GetAtomName(tkwin, format),
                      Tk_GetAtomName(tkwin, t->format), Tk_GetAtomName(tkwin, target));
        return TCL_ERROR;
    }
    TkClipboardBuffer *b = mos_tk13_alloc(sizeof *b);
    b->length = (long)strlen(buffer);
    b->buffer = mos_tk13_strdup(buffer);
    if (t->lastBufferPtr) t->lastBufferPtr->nextPtr = b;
    else t->firstBufferPtr = b;
    t->lastBufferPtr = b;
    clip_para_sistema(d);
    return TCL_OK;
}
void TkSuspendClipboard(void) {
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr)
        if (d->clipboardActive) clip_para_sistema(d);
}
int Tk_GetSelection(Tcl_Interp *interp, Tk_Window tkwin, Atom selection, Atom target, Tk_GetSelProc *proc,
                    ClientData clientData) {
    TkWindow *w = TKW(tkwin);
    TkDisplay *d = w->dispPtr;
    TkSelInit(tkwin);
    TkSelectionInfo *i = info_sel(d, selection);
    if (i && i->owner) {
        TkWindow *dono = TKW(i->owner);
        if (target == d->timestampAtom) {
            char buf[32];
            snprintf(buf, sizeof buf, "0x%x", (unsigned)i->time);
            return proc(clientData, interp, buf);
        }
        if (target == d->targetsAtom) {
            Tcl_DString ds;
            Tcl_DStringInit(&ds);
            Tcl_DStringAppendElement(&ds, "MULTIPLE");
            Tcl_DStringAppendElement(&ds, "TARGETS");
            Tcl_DStringAppendElement(&ds, "TIMESTAMP");
            Tcl_DStringAppendElement(&ds, "TK_APPLICATION");
            Tcl_DStringAppendElement(&ds, "TK_WINDOW");
            for (TkSelHandler *h = dono->selHandlerList; h; h = h->nextPtr)
                if (h->selection == selection) Tcl_DStringAppendElement(&ds, Tk_GetAtomName(tkwin, h->target));
            int r = proc(clientData, interp, Tcl_DStringValue(&ds));
            Tcl_DStringFree(&ds);
            return r;
        }
        if (target == d->applicationAtom) return proc(clientData, interp, (char *)dono->mainPtr->winPtr->nameUid);
        if (target == d->windowAtom) return proc(clientData, interp, dono->pathName ? dono->pathName : ".");
        Atom alvo = (target == d->textAtom || target == d->utf8Atom) ? XA_STRING : target;
        TkSelHandler *h;
        for (h = dono->selHandlerList; h; h = h->nextPtr)
            if (h->selection == selection && (h->target == target || h->target == alvo)) break;
        if (h) {
            char buf[TK_SEL_BYTES_AT_ONCE + 1];
            int off = 0;
            Tcl_DString ds;
            Tcl_DStringInit(&ds);
            for (;;) {
                Tcl_Preserve(h->clientData);
                int n = h->proc(h->clientData, off, buf, TK_SEL_BYTES_AT_ONCE);
                Tcl_Release(h->clientData);
                if (n < 0) {
                    Tcl_DStringFree(&ds);
                    goto nao_ha;
                }
                if (n > TK_SEL_BYTES_AT_ONCE) n = TK_SEL_BYTES_AT_ONCE;
                buf[n] = 0;
                Tcl_DStringAppend(&ds, buf, n);
                if (n < TK_SEL_BYTES_AT_ONCE) break;
                off += n;
            }
            int r = proc(clientData, interp, Tcl_DStringValue(&ds));
            Tcl_DStringFree(&ds);
            return r;
        }
        goto nao_ha;
    }
    if (selection == d->clipboardAtom && (target == XA_STRING || target == d->utf8Atom || target == d->textAtom)) {
        /* área de transferência do sistema */
        int cap = 1 << 16;
        char *buf = mos_tk13_alloc((size_t)cap + 1);
        int n = mos_tk13_ns_area_copia(buf, cap);
        if (n >= 0) {
            buf[n] = 0;
            int r = proc(clientData, interp, buf);
            free(buf);
            return r;
        }
        free(buf);
    }
nao_ha:
    mos_tk13_erro(interp, "%s selection doesn't exist or form \"%s\" not defined", Tk_GetAtomName(tkwin, selection),
                  Tk_GetAtomName(tkwin, target));
    return TCL_ERROR;
}
void TkSelDeadWindow(TkWindow *winPtr) {
    while (winPtr->selHandlerList) {
        TkSelHandler *h = winPtr->selHandlerList;
        winPtr->selHandlerList = h->nextPtr;
        free(h);
    }
    TkDisplay *d = winPtr->dispPtr;
    for (TkSelectionInfo **pp = &d->selectionInfoPtr; *pp;) {
        TkSelectionInfo *i = *pp;
        if (TKW(i->owner) == winPtr) {
            *pp = i->nextPtr;
            if (i->clearProc && i->clearProc != perdeu_clip) i->clearProc(i->clearData);
            if (i->clearProc == perdeu_clip) perdeu_clip(i->clearData);
            free(i);
        } else pp = &i->nextPtr;
    }
    if (TKW(d->clipWindow) == winPtr) d->clipWindow = 0;
    props_da_janela_somem(winPtr->window);
}
void TkSelEventProc(Tk_Window tkwin, XEvent *eventPtr) {
    TkWindow *w = TKW(tkwin);
    TkDisplay *d = w->dispPtr;
    if (eventPtr->type == SelectionClear) {
        TkSelectionInfo *i = info_sel(d, eventPtr->xselectionclear.selection);
        if (i && TKW(i->owner) == w) Tk_ClearSelection(tkwin, i->selection);
    } else if (eventPtr->type == SelectionRequest) {
        /* responde gravando a propriedade pedida e manda o SelectionNotify */
        XSelectionRequestEvent *r = &eventPtr->xselectionrequest;
        Atom prop = r->property ? r->property : r->target;
        TkSelHandler *h;
        for (h = w->selHandlerList; h; h = h->nextPtr)
            if (h->selection == r->selection && h->target == r->target) break;
        XEvent n;
        memset(&n, 0, sizeof n);
        n.xselection.type = SelectionNotify;
        n.xselection.display = r->display;
        n.xselection.requestor = r->requestor;
        n.xselection.selection = r->selection;
        n.xselection.target = r->target;
        n.xselection.time = r->time;
        n.xselection.property = None;
        if (h) {
            char buf[TK_SEL_BYTES_AT_ONCE + 1];
            int k = h->proc(h->clientData, 0, buf, TK_SEL_BYTES_AT_ONCE);
            if (k >= 0) {
                XChangeProperty(r->display, r->requestor, prop, h->format, 8, PropModeReplace, (unsigned char *)buf, k);
                n.xselection.property = prop;
            }
        }
        XSendEvent(r->display, r->requestor, False, 0, &n);
    }
}
void XSetSelectionOwner(Display *d, Atom a, Window w, Time t) {
    Tk_Window tw = Tk_IdToWindow(d, w);
    TkDisplay *td = TkGetDisplay(d);
    if (!td) return;
    TkSelectionInfo *i = info_sel(td, a);
    if (tw) {
        if (!i) {
            i = mos_tk13_alloc(sizeof *i);
            i->selection = a;
            i->nextPtr = td->selectionInfoPtr;
            td->selectionInfoPtr = i;
        }
        i->owner = tw;
        i->time = t;
    } else if (i) {
        if (i->clearProc) i->clearProc(i->clearData);
        i->clearProc = 0;
        i->owner = 0;
    }
}
int XSendEvent(Display *d, Window w, int b, long l, XEvent *x) {
    (void)b; (void)l;
    x->xany.send_event = True;
    x->xany.display = d;
    if (w != PointerWindow && w != InputFocus) x->xany.window = w;
    Tk_QueueWindowEvent(x, TCL_QUEUE_TAIL);
    return Success;
}

/* ================================================================ erros do X */
Tk_ErrorHandler Tk_CreateErrorHandler(Display *display, int errNum, int request, int minorCode,
                                      Tk_ErrorProc *errorProc, ClientData clientData) {
    TkDisplay *d = TkGetDisplay(display);
    if (!d) Tcl_Panic("Unknown display passed to Tk_CreateErrorHandler");
    TkErrorHandler *e = mos_tk13_alloc(sizeof *e);
    e->dispPtr = d;
    e->firstRequest = NextRequest(display);
    e->lastRequest = (unsigned long)-1;
    e->error = errNum;
    e->request = request;
    e->minorCode = minorCode;
    e->errorProc = errorProc;
    e->clientData = clientData;
    e->nextPtr = d->errorPtr;
    d->errorPtr = e;
    return (Tk_ErrorHandler)e;
}
void Tk_DeleteErrorHandler(Tk_ErrorHandler handler) {
    TkErrorHandler *e = (TkErrorHandler *)handler;
    e->lastRequest = NextRequest(e->dispPtr->display) - 1;
    /* sai da lista quando não pode mais casar (no X isso espera o servidor; aqui as respostas são imediatas) */
    TkDisplay *d = e->dispPtr;
    for (TkErrorHandler **pp = &d->errorPtr; *pp; pp = &(*pp)->nextPtr)
        if (*pp == e) {
            *pp = e->nextPtr;
            free(e);
            return;
        }
}
static XErrorHandler tratador_x;
XErrorHandler XSetErrorHandler(XErrorHandler x) {
    XErrorHandler ant = tratador_x;
    tratador_x = x;
    return ant;
}
/* erro de uma requisição do Xlib emulado: passa pelos handlers do Tk e depois pelo XSetErrorHandler */
void mos_tk13_erro_x(Display *display, int codigo, int pedido, XID recurso) {
    TkDisplay *d = TkGetDisplay(display);
    XErrorEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.type = 0;
    ev.display = display;
    ev.resourceid = recurso;
    ev.serial = LastKnownRequestProcessed(display);
    ev.error_code = (unsigned char)codigo;
    ev.request_code = (unsigned char)pedido;
    if (d)
        for (TkErrorHandler *e = d->errorPtr; e; e = e->nextPtr) {
            if ((e->error != -1 && e->error != codigo) || (e->request != -1 && e->request != pedido)) continue;
            if (!e->errorProc || e->errorProc(e->clientData, &ev) == 0) return;
        }
    if (tratador_x) tratador_x(display, &ev);
}
