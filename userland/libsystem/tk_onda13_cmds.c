/*
 * mOS libSystem — Tk 8.5 (onda 13): os comandos Tcl do núcleo do Tk e o widget frame/toplevel.
 *   bind, bindtags, event, option, winfo, destroy, focus, grab, raise, lower, bell, tk, frame, toplevel,
 *   além de font (tk_onda13_fonte.c), image (tk_onda13_imagem.c), wm (tk_onda13_wm.c) e place
 *   (tk_onda13_geom.c). As mensagens e as listas de opções seguem o Tk 8.5 do macOS medido com o tkinter.
 *   A janela "." é um toplevel da classe Tk, como no Tk (Initialize cria o frame principal).
 *   Toplevel sem -width/-height pede 200x200, frame pede 1x1 (medido).
 */
#include "tk_onda13_int.h"

static int janela_de(Tcl_Interp *interp, Tcl_Obj *o, Tk_Window main, Tk_Window *saida) {
    Tk_Window w = Tk_NameToWindow(interp, Tcl_GetString(o), main);
    if (!w) return TCL_ERROR;
    *saida = w;
    return TCL_OK;
}
static void resultado_int(Tcl_Interp *interp, long v) { Tcl_SetObjResult(interp, Tcl_NewIntObj((int)v)); }
static void resultado_str(Tcl_Interp *interp, const char *s) { Tcl_SetObjResult(interp, Tcl_NewStringObj(s ? s : "", -1)); }

/* ================================================================ bind */
static ClientData objeto_bind(Tcl_Interp *interp, const char *nome, Tk_Window main) {
    if (nome[0] == '.') {
        Tk_Window w = Tk_NameToWindow(interp, nome, main);
        if (!w) return 0;
        return (ClientData)Tk_GetUid(Tk_PathName(w));
    }
    return (ClientData)Tk_GetUid(nome);
}
static int cmd_bind(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd;
    if (objc < 2 || objc > 4) {
        Tcl_WrongNumArgs(interp, 1, objv, "window ?pattern? ?command?");
        return TCL_ERROR;
    }
    ClientData obj = objeto_bind(interp, Tcl_GetString(objv[1]), main);
    if (!obj) return TCL_ERROR;
    Tk_BindingTable tab = TKW(main)->mainPtr->bindingTable;
    if (objc == 2) {
        Tk_GetAllBindings(interp, tab, obj);
        return TCL_OK;
    }
    const char *seq = Tcl_GetString(objv[2]);
    if (objc == 3) {
        const char *s = Tk_GetBinding(interp, tab, obj, seq);
        if (!s) {
            Tcl_ResetResult(interp);
            return TCL_OK;
        }
        resultado_str(interp, s);
        return TCL_OK;
    }
    const char *script = Tcl_GetString(objv[3]);
    if (!*script) return Tk_DeleteBinding(interp, tab, obj, seq);
    int junta = 0;
    if (script[0] == '+') {
        script++;
        junta = 1;
    }
    unsigned long m = Tk_CreateBinding(interp, tab, obj, seq, script, junta);
    return m ? TCL_OK : TCL_ERROR;
}

/* ================================================================ bindtags */
static int cmd_bindtags(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd, tkwin;
    if (objc < 2 || objc > 3) {
        Tcl_WrongNumArgs(interp, 1, objv, "window ?taglist?");
        return TCL_ERROR;
    }
    if (janela_de(interp, objv[1], main, &tkwin) != TCL_OK) return TCL_ERROR;
    TkWindow *w = TKW(tkwin);
    if (objc == 2) {
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        if (w->numTags && w->tagPtr)
            for (int i = 0; i < w->numTags; i++)
                Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj((const char *)w->tagPtr[i], -1));
        else {
            Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(w->pathName, -1));
            Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(w->classUid, -1));
            TkWindow *t = mos_tk13_topo_de(w);
            if (t && t != w) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(t->pathName, -1));
            Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj("all", -1));
        }
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    int n;
    Tcl_Obj **el;
    if (Tcl_ListObjGetElements(interp, objv[2], &n, &el) != TCL_OK) return TCL_ERROR;
    TkFreeBindingTags(w);
    if (n == 0) {
        /* lista vazia volta às tags padrão */
        Tk_Uid pad[4];
        int k = 0;
        pad[k++] = Tk_GetUid(w->pathName);
        pad[k++] = w->classUid;
        TkWindow *t = mos_tk13_topo_de(w);
        if (t && t != w) pad[k++] = Tk_GetUid(t->pathName);
        pad[k++] = Tk_GetUid("all");
        w->tagPtr = mos_tk13_alloc(sizeof(ClientData) * (size_t)k);
        for (int i = 0; i < k; i++) w->tagPtr[i] = (ClientData)pad[i];
        w->numTags = k;
        return TCL_OK;
    }
    w->tagPtr = mos_tk13_alloc(sizeof(ClientData) * (size_t)n);
    for (int i = 0; i < n; i++) w->tagPtr[i] = (ClientData)Tk_GetUid(Tcl_GetString(el[i]));
    w->numTags = n;
    return TCL_OK;
}

/* ================================================================ event */
static const char *const opcoes_gen[] = {"-when", "-above", "-borderwidth", "-button", "-count", "-data", "-delta",
                                         "-detail", "-focus", "-height", "-keycode", "-keysym", "-mode",
                                         "-override", "-place", "-root", "-rootx", "-rooty", "-sendevent",
                                         "-serial", "-state", "-subwindow", "-time", "-warp", "-width", "-window",
                                         "-x", "-y", 0};
enum {
    G_WHEN, G_ABOVE, G_BW, G_BUTTON, G_COUNT, G_DATA, G_DELTA, G_DETAIL, G_FOCUS, G_HEIGHT, G_KEYCODE, G_KEYSYM,
    G_MODE, G_OVERRIDE, G_PLACE, G_ROOT, G_ROOTX, G_ROOTY, G_SENDEVENT, G_SERIAL, G_STATE, G_SUBWINDOW, G_TIME,
    G_WARP, G_WIDTH, G_WINDOW, G_X, G_Y
};
/* famílias de evento para as opções que só valem em algumas */
#define F_KEY (1 << 0)
#define F_BUTTON (1 << 1)
#define F_MOTION (1 << 2)
#define F_CROSSING (1 << 3)
#define F_FOCUS (1 << 4)
#define F_EXPOSE (1 << 5)
#define F_CONFIG (1 << 6)
#define F_VIRTUAL (1 << 7)
#define F_WHEEL (1 << 8)
#define F_MAP (1 << 9)
#define F_REPARENT (1 << 10)
#define F_GRAVITY (1 << 11)
#define F_CIRC (1 << 12)
#define F_PROP (1 << 13)
#define F_CREATE (1 << 14)
#define F_CONFREQ (1 << 15)
#define F_VIS (1 << 16)
static int familia(int tipo) {
    switch (tipo) {
    case KeyPress:
    case KeyRelease: return F_KEY;
    case ButtonPress:
    case ButtonRelease: return F_BUTTON;
    case MotionNotify: return F_MOTION;
    case EnterNotify:
    case LeaveNotify: return F_CROSSING;
    case FocusIn:
    case FocusOut: return F_FOCUS;
    case Expose:
    case GraphicsExpose: return F_EXPOSE;
    case ConfigureNotify: return F_CONFIG;
    case ConfigureRequest: return F_CONFREQ;
    case VirtualEvent: return F_VIRTUAL;
    case MouseWheelEvent: return F_WHEEL;
    case MapNotify:
    case UnmapNotify: return F_MAP;
    case ReparentNotify: return F_REPARENT;
    case GravityNotify: return F_GRAVITY;
    case CirculateNotify:
    case CirculateRequest: return F_CIRC;
    case PropertyNotify: return F_PROP;
    case CreateNotify: return F_CREATE;
    case VisibilityNotify: return F_VIS;
    }
    return 0;
}
#define F_PONTO (F_KEY | F_BUTTON | F_MOTION | F_CROSSING | F_VIRTUAL | F_WHEEL)
static const int familias_da_opcao[] = {
    [G_WHEN] = -1,
    [G_ABOVE] = F_CONFIG | F_CONFREQ,
    [G_BW] = F_CONFIG | F_CONFREQ | F_CREATE,
    [G_BUTTON] = F_BUTTON,
    [G_COUNT] = F_EXPOSE,
    [G_DATA] = F_VIRTUAL,
    [G_DELTA] = F_WHEEL,
    [G_DETAIL] = F_CROSSING | F_FOCUS | F_CONFREQ,
    [G_FOCUS] = F_CROSSING,
    [G_HEIGHT] = F_EXPOSE | F_CONFIG | F_CONFREQ | F_CREATE,
    [G_KEYCODE] = F_KEY,
    [G_KEYSYM] = F_KEY,
    [G_MODE] = F_CROSSING | F_FOCUS,
    [G_OVERRIDE] = F_MAP | F_REPARENT | F_CONFIG | F_CREATE,
    [G_PLACE] = F_CIRC,
    [G_ROOT] = F_PONTO,
    [G_ROOTX] = F_PONTO,
    [G_ROOTY] = F_PONTO,
    [G_SENDEVENT] = -1,
    [G_SERIAL] = -1,
    [G_STATE] = F_PONTO | F_VIS,
    [G_SUBWINDOW] = F_PONTO,
    [G_TIME] = F_PONTO | F_PROP,
    [G_WARP] = -1,
    [G_WIDTH] = F_EXPOSE | F_CONFIG | F_CONFREQ | F_CREATE,
    [G_WINDOW] = F_CONFIG | F_MAP | F_REPARENT | F_GRAVITY | F_CIRC | F_CONFREQ | F_CREATE,
    [G_X] = F_PONTO | F_EXPOSE | F_CONFIG | F_CONFREQ | F_GRAVITY | F_REPARENT | F_CREATE,
    [G_Y] = F_PONTO | F_EXPOSE | F_CONFIG | F_CONFREQ | F_GRAVITY | F_REPARENT | F_CREATE,
};
static int tabela_valor(Tcl_Interp *interp, Tcl_Obj *o, const char *const *nomes, const char *opcao, int *v) {
    const char *s = Tcl_GetString(o);
    for (int i = 0; nomes[i]; i++)
        if (!strcmp(s, nomes[i])) {
            *v = i;
            return TCL_OK;
        }
    if (Tcl_GetInt(0, s, v) == TCL_OK) return TCL_OK;
    Tcl_Obj *m = Tcl_NewStringObj("", 0);
    char b[200];
    snprintf(b, sizeof b, "bad %s value \"%s\": must be ", opcao, s);
    Tcl_AppendToObj(m, b, -1);
    int n = 0;
    while (nomes[n]) n++;
    for (int i = 0; i < n; i++) {
        if (i) Tcl_AppendToObj(m, n > 2 ? (i == n - 1 ? ", or " : ", ") : " or ", -1);
        Tcl_AppendToObj(m, nomes[i], -1);
    }
    Tcl_SetObjResult(interp, m);
    return TCL_ERROR;
}
static const char *const modos_notify[] = {"NotifyNormal", "NotifyGrab", "NotifyUngrab", "NotifyWhileGrabbed", 0};
static const char *const detalhes_notify[] = {"NotifyAncestor", "NotifyVirtual", "NotifyInferior", "NotifyNonlinear",
                                              "NotifyNonlinearVirtual", "NotifyPointer", "NotifyPointerRoot",
                                              "NotifyDetailNone", 0};
static const char *const lugares[] = {"PlaceOnTop", "PlaceOnBottom", 0};
static int janela_ou_id(Tcl_Interp *interp, Tcl_Obj *o, Tk_Window main, Window *id) {
    const char *s = Tcl_GetString(o);
    if (s[0] == '.') {
        Tk_Window w = Tk_NameToWindow(interp, s, main);
        if (!w) return TCL_ERROR;
        Tk_MakeWindowExist(w);
        *id = Tk_WindowId(w);
        return TCL_OK;
    }
    char *fim;
    unsigned long v = strtoul(s, &fim, 0);
    if (!*s || *fim) {
        mos_tk13_erro(interp, "bad window name/identifier \"%s\"", s);
        return TCL_ERROR;
    }
    *id = (Window)v;
    return TCL_OK;
}
static int event_generate(Tcl_Interp *interp, Tk_Window main, int objc, Tcl_Obj *const objv[]) {
    /* objv[0] = janela, objv[1] = evento, depois pares opção valor */
    Tk_Window tkwin = 0;
    const char *jn = Tcl_GetString(objv[0]);
    if (jn[0] == '.') {
        if (janela_de(interp, objv[0], main, &tkwin) != TCL_OK) return TCL_ERROR;
    } else {
        char *fim;
        unsigned long id = strtoul(jn, &fim, 0);
        if (*jn && !*fim) tkwin = Tk_IdToWindow(Tk_Display(main), (Window)id);
        if (!tkwin) {
            mos_tk13_erro(interp, "bad window name/identifier \"%s\"", jn);
            return TCL_ERROR;
        }
    }
    int tipo, conta;
    unsigned long detalhe;
    unsigned mods;
    if (mos_tk13_ev_parse_um(interp, Tcl_GetString(objv[1]), &tipo, &detalhe, &mods, &conta) != TCL_OK)
        return TCL_ERROR;
    if (conta > 1) {
        mos_tk13_erro(interp, "Double or Triple modifier not allowed");
        return TCL_ERROR;
    }
    Tk_MakeWindowExist(tkwin);
    union {
        XEvent e;
        XVirtualEvent v;
    } u;
    memset(&u, 0, sizeof u);
    XEvent *e = &u.e;
    e->xany.type = tipo;
    e->xany.serial = NextRequest(Tk_Display(tkwin));
    e->xany.send_event = False;
    e->xany.display = Tk_Display(tkwin);
    e->xany.window = Tk_WindowId(tkwin);
    int fam = familia(tipo);
    if (fam & (F_KEY | F_BUTTON | F_MOTION | F_CROSSING | F_VIRTUAL | F_WHEEL)) {
        e->xkey.root = RootWindow(Tk_Display(tkwin), Tk_ScreenNumber(tkwin));
        e->xkey.subwindow = None;
        e->xkey.time = (Time)TkpGetMS();
        e->xkey.x = e->xkey.y = e->xkey.x_root = e->xkey.y_root = -1;
        e->xkey.state = mods;
        e->xkey.same_screen = True;
    }
    if (fam == F_CROSSING) {
        e->xcrossing.detail = NotifyAncestor;
        e->xcrossing.mode = NotifyNormal;
    }
    if (fam == F_FOCUS) {
        e->xfocus.detail = NotifyAncestor;
        e->xfocus.mode = NotifyNormal;
    }
    if (fam == F_KEY) {
        e->xkey.keycode = 0;
        if (detalhe) TkpSetKeycodeAndState(tkwin, (KeySym)detalhe, e);
        e->xkey.state |= mods;
    } else if (fam == F_BUTTON)
        e->xbutton.button = (unsigned)detalhe;
    else if (fam == F_VIRTUAL)
        u.v.name = (Tk_Uid)detalhe;
    if (fam == F_CONFIG) {
        e->xconfigure.event = e->xany.window;
        e->xconfigure.window = e->xany.window;
    }
    if (fam & (F_MAP | F_REPARENT | F_GRAVITY | F_CIRC)) e->xmap.event = e->xany.window;
    if (tipo == DestroyNotify) e->xdestroywindow.event = e->xdestroywindow.window = e->xany.window;
    int quando = TCL_QUEUE_TAIL, imediato = 1, warp = 0;
    Tcl_Obj *dados = 0;
    for (int i = 2; i < objc; i += 2) {
        int op;
        if (Tcl_GetIndexFromObj(interp, objv[i], (const char **)opcoes_gen, "option", 0, &op) != TCL_OK) return TCL_ERROR;
        if (i + 1 >= objc) {
            mos_tk13_erro(interp, "value for \"%s\" missing", Tcl_GetString(objv[i]));
            return TCL_ERROR;
        }
        Tcl_Obj *val = objv[i + 1];
        int ok = familias_da_opcao[op];
        if (ok != -1 && !(ok & fam)) {
            mos_tk13_erro(interp, "%s event doesn't accept \"%s\" option", Tcl_GetString(objv[1]), opcoes_gen[op]);
            return TCL_ERROR;
        }
        int n;
        Window id;
        switch (op) {
        case G_WHEN: {
            static const char *const quandos[] = {"now", "head", "mark", "tail", 0};
            int q;
            const char *s = Tcl_GetString(val);
            q = -1;
            for (int k = 0; quandos[k]; k++)
                if (!strcmp(s, quandos[k])) q = k;
            if (q < 0) {
                mos_tk13_erro(interp, "bad -when value \"%s\": must be now, head, mark, or tail", s);
                return TCL_ERROR;
            }
            imediato = q == 0;
            quando = q == 1 ? TCL_QUEUE_HEAD : q == 2 ? TCL_QUEUE_MARK : TCL_QUEUE_TAIL;
            if (q == 0) imediato = 1;
            else imediato = 0;
            break;
        }
        case G_ABOVE:
            if (janela_ou_id(interp, val, main, &id) != TCL_OK) return TCL_ERROR;
            e->xconfigure.above = id;
            break;
        case G_BW:
            if (Tk_GetPixelsFromObj(interp, tkwin, val, &n) != TCL_OK) return TCL_ERROR;
            e->xconfigure.border_width = n;
            break;
        case G_BUTTON:
            if (Tcl_GetIntFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            e->xbutton.button = (unsigned)n;
            break;
        case G_COUNT:
            if (Tcl_GetIntFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            e->xexpose.count = n;
            break;
        case G_DATA: dados = val; break;
        case G_DELTA:
            if (Tcl_GetIntFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            e->xkey.keycode = (unsigned)n;
            break;
        case G_DETAIL:
            if (tabela_valor(interp, val, detalhes_notify, "-detail", &n) != TCL_OK) return TCL_ERROR;
            if (fam == F_FOCUS) e->xfocus.detail = n;
            else if (fam == F_CROSSING) e->xcrossing.detail = n;
            else e->xconfigurerequest.detail = n;
            break;
        case G_FOCUS:
            if (Tcl_GetBooleanFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            e->xcrossing.focus = n;
            break;
        case G_HEIGHT:
            if (Tk_GetPixelsFromObj(interp, tkwin, val, &n) != TCL_OK) return TCL_ERROR;
            if (fam == F_EXPOSE) e->xexpose.height = n;
            else e->xconfigure.height = n;
            break;
        case G_KEYCODE:
            if (Tcl_GetIntFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            e->xkey.keycode = (unsigned)n;
            break;
        case G_KEYSYM: {
            KeySym ks = TkStringToKeysym(Tcl_GetString(val));
            if (ks == NoSymbol) {
                mos_tk13_erro(interp, "unknown keysym \"%s\"", Tcl_GetString(val));
                return TCL_ERROR;
            }
            TkpSetKeycodeAndState(tkwin, ks, e);
            e->xkey.state |= mods;
            break;
        }
        case G_MODE:
            if (tabela_valor(interp, val, modos_notify, "-mode", &n) != TCL_OK) return TCL_ERROR;
            if (fam == F_FOCUS) e->xfocus.mode = n;
            else e->xcrossing.mode = n;
            break;
        case G_OVERRIDE:
            if (Tcl_GetBooleanFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            if (fam == F_MAP) e->xmap.override_redirect = n;
            else if (fam == F_REPARENT) e->xreparent.override_redirect = n;
            else if (fam == F_CREATE) e->xcreatewindow.override_redirect = n;
            else e->xconfigure.override_redirect = n;
            break;
        case G_PLACE:
            if (tabela_valor(interp, val, lugares, "-place", &n) != TCL_OK) return TCL_ERROR;
            e->xcirculate.place = n;
            break;
        case G_ROOT:
            if (janela_ou_id(interp, val, main, &id) != TCL_OK) return TCL_ERROR;
            e->xkey.root = id;
            break;
        case G_ROOTX:
            if (Tk_GetPixelsFromObj(interp, tkwin, val, &n) != TCL_OK) return TCL_ERROR;
            e->xkey.x_root = n;
            break;
        case G_ROOTY:
            if (Tk_GetPixelsFromObj(interp, tkwin, val, &n) != TCL_OK) return TCL_ERROR;
            e->xkey.y_root = n;
            break;
        case G_SENDEVENT: {
            const char *s = Tcl_GetString(val);
            int b;
            if (Tcl_GetBoolean(0, s, &b) == TCL_OK) n = b;
            else if (Tcl_GetIntFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            e->xany.send_event = n;
            break;
        }
        case G_SERIAL:
            if (Tcl_GetIntFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            e->xany.serial = (unsigned long)n;
            break;
        case G_STATE:
            if (fam == F_VIS) {
                static const char *const vis[] = {"VisibilityUnobscured", "VisibilityPartiallyObscured",
                                                  "VisibilityFullyObscured", 0};
                if (tabela_valor(interp, val, vis, "-state", &n) != TCL_OK) return TCL_ERROR;
                e->xvisibility.state = n;
            } else {
                if (Tcl_GetIntFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
                e->xkey.state = (unsigned)n;
            }
            break;
        case G_SUBWINDOW:
            if (janela_ou_id(interp, val, main, &id) != TCL_OK) return TCL_ERROR;
            e->xkey.subwindow = id;
            break;
        case G_TIME:
            if (Tcl_GetIntFromObj(interp, val, &n) != TCL_OK) return TCL_ERROR;
            if (fam == F_PROP) e->xproperty.time = (Time)n;
            else e->xkey.time = (Time)n;
            break;
        case G_WARP:
            if (Tcl_GetBooleanFromObj(interp, val, &warp) != TCL_OK) return TCL_ERROR;
            break;
        case G_WIDTH:
            if (Tk_GetPixelsFromObj(interp, tkwin, val, &n) != TCL_OK) return TCL_ERROR;
            if (fam == F_EXPOSE) e->xexpose.width = n;
            else e->xconfigure.width = n;
            break;
        case G_WINDOW:
            if (janela_ou_id(interp, val, main, &id) != TCL_OK) return TCL_ERROR;
            e->xconfigure.window = id;
            break;
        case G_X:
            if (Tk_GetPixelsFromObj(interp, tkwin, val, &n) != TCL_OK) return TCL_ERROR;
            if (fam & F_PONTO) {
                e->xkey.x = n;
                if (e->xkey.x_root == -1) {
                    int rx, ry;
                    Tk_GetRootCoords(tkwin, &rx, &ry);
                    e->xkey.x_root = rx + n;
                }
            } else if (fam == F_EXPOSE) e->xexpose.x = n;
            else e->xconfigure.x = n;
            break;
        case G_Y:
            if (Tk_GetPixelsFromObj(interp, tkwin, val, &n) != TCL_OK) return TCL_ERROR;
            if (fam & F_PONTO) {
                e->xkey.y = n;
                if (e->xkey.y_root == -1) {
                    int rx, ry;
                    Tk_GetRootCoords(tkwin, &rx, &ry);
                    e->xkey.y_root = ry + n;
                }
            } else if (fam == F_EXPOSE) e->xexpose.y = n;
            else e->xconfigure.y = n;
            break;
        }
    }
    if (fam == F_VIRTUAL && dados) {
        u.v.user_data = dados;
        Tcl_IncrRefCount(dados);
    }
    if (warp && (fam & F_PONTO)) {
        int rx, ry;
        Tk_GetRootCoords(tkwin, &rx, &ry);
        XWarpPointer(Tk_Display(tkwin), None, Tk_WindowId(tkwin), 0, 0, 0, 0, e->xkey.x, e->xkey.y);
    }
    if (imediato)
        Tk_HandleEvent(e);
    else
        Tk_QueueWindowEvent(e, (Tcl_QueuePosition)quando);
    if (imediato && fam == F_VIRTUAL && dados) Tcl_DecrRefCount(dados);
    Tcl_ResetResult(interp);
    return TCL_OK;
}
static int cmd_event(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd;
    static const char *const subs[] = {"add", "delete", "generate", "info", 0};
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "option ?arg?");
        return TCL_ERROR;
    }
    int s;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &s) != TCL_OK) return TCL_ERROR;
    TkMainInfo *m = TKW(main)->mainPtr;
    switch (s) {
    case 0:
        if (objc < 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "virtual sequence ?sequence ...?");
            return TCL_ERROR;
        }
        return mos_tk13_ev_add(interp, m, Tcl_GetString(objv[2]), objc - 3, objv + 3);
    case 1:
        if (objc < 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "virtual ?sequence sequence ...?");
            return TCL_ERROR;
        }
        return mos_tk13_ev_delete(interp, m, Tcl_GetString(objv[2]), objc - 3, objv + 3);
    case 2:
        if (objc < 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "window event ?options?");
            return TCL_ERROR;
        }
        return event_generate(interp, main, objc - 2, objv + 2);
    case 3:
        if (objc > 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "?virtual?");
            return TCL_ERROR;
        }
        return mos_tk13_ev_info(interp, m, objc == 3 ? Tcl_GetString(objv[2]) : 0);
    }
    return TCL_OK;
}

/* ================================================================ option */
static int prioridade(Tcl_Interp *interp, Tcl_Obj *o, int *p) {
    const char *s = Tcl_GetString(o);
    size_t n = strlen(s);
    if (n && !strncmp(s, "widgetDefault", n)) *p = TK_WIDGET_DEFAULT_PRIO;
    else if (n && !strncmp(s, "startupFile", n)) *p = TK_STARTUP_FILE_PRIO;
    else if (n && !strncmp(s, "userDefault", n)) *p = TK_USER_DEFAULT_PRIO;
    else if (n && !strncmp(s, "interactive", n)) *p = TK_INTERACTIVE_PRIO;
    else {
        int v;
        if (Tcl_GetInt(0, s, &v) != TCL_OK || v < 0 || v > 100) {
            mos_tk13_erro(interp,
                          "bad priority level \"%s\": must be widgetDefault, startupFile, userDefault, interactive, "
                          "or a number between 0 and 100",
                          s);
            return TCL_ERROR;
        }
        *p = v;
    }
    return TCL_OK;
}
/* lê um arquivo de recursos do X: "padrão: valor", '!' e '#' comentam, '\' no fim de linha continua */
static int le_recursos(Tcl_Interp *interp, Tk_Window tkwin, const char *texto, int prio) {
    int linha = 1, r = TCL_OK;
    const char *p = texto;
    while (*p) {
        /* pula espaços do começo da linha */
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '!' || *p == '#' || *p == '\n' || !*p) {
            while (*p && *p != '\n') p++;
            if (*p == '\n') {
                p++;
                linha++;
            }
            continue;
        }
        Tcl_DString nome, valor;
        Tcl_DStringInit(&nome);
        Tcl_DStringInit(&valor);
        while (*p && *p != ':' && *p != '\n' && *p != ' ' && *p != '\t') {
            Tcl_DStringAppend(&nome, p, 1);
            p++;
        }
        while (*p == ' ' || *p == '\t') p++;
        if (*p != ':') {
            Tcl_DStringFree(&nome);
            Tcl_DStringFree(&valor);
            char b[64];
            snprintf(b, sizeof b, "missing colon on line %d", linha);
            resultado_str(interp, b);
            r = TCL_ERROR;
            break;
        }
        p++;
        while (*p == ' ' || *p == '\t') p++;
        while (*p && *p != '\n') {
            if (p[0] == '\\' && p[1] == '\n') {
                p += 2;
                linha++;
                continue;
            }
            if (p[0] == '\\' && p[1] == 'n') {
                Tcl_DStringAppend(&valor, "\n", 1);
                p += 2;
                continue;
            }
            Tcl_DStringAppend(&valor, p, 1);
            p++;
        }
        /* espaços do fim do valor somem */
        int lv = Tcl_DStringLength(&valor);
        const char *vs = Tcl_DStringValue(&valor);
        while (lv > 0 && (vs[lv - 1] == ' ' || vs[lv - 1] == '\t')) lv--;
        Tcl_DStringSetLength(&valor, lv);
        /* cada linha entra assim que é lida: um erro adiante não desfaz as anteriores (medido) */
        Tk_AddOption(tkwin, Tcl_DStringValue(&nome), Tcl_DStringValue(&valor), prio);
        Tcl_DStringFree(&nome);
        Tcl_DStringFree(&valor);
        if (*p == '\n') {
            p++;
            linha++;
        }
    }
    return r;
}
static int cmd_option(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd;
    static const char *const subs[] = {"add", "clear", "get", "readfile", 0};
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "cmd arg ?arg ...?");
        return TCL_ERROR;
    }
    int s, prio = TK_INTERACTIVE_PRIO;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &s) != TCL_OK) return TCL_ERROR;
    switch (s) {
    case 0:
        if (objc != 4 && objc != 5) {
            Tcl_WrongNumArgs(interp, 2, objv, "pattern value ?priority?");
            return TCL_ERROR;
        }
        if (objc == 5 && prioridade(interp, objv[4], &prio) != TCL_OK) return TCL_ERROR;
        Tk_AddOption(main, Tcl_GetString(objv[2]), Tcl_GetString(objv[3]), prio);
        return TCL_OK;
    case 1:
        if (objc != 2) {
            Tcl_WrongNumArgs(interp, 2, objv, 0);
            return TCL_ERROR;
        }
        mos_tk13_opcao_limpa(TKW(main)->mainPtr);
        return TCL_OK;
    case 2: {
        if (objc != 5) {
            Tcl_WrongNumArgs(interp, 2, objv, "window name class");
            return TCL_ERROR;
        }
        Tk_Window w;
        if (janela_de(interp, objv[2], main, &w) != TCL_OK) return TCL_ERROR;
        Tk_Uid v = Tk_GetOption(w, Tcl_GetString(objv[3]), Tcl_GetString(objv[4]));
        if (v) resultado_str(interp, v);
        return TCL_OK;
    }
    case 3: {
        if (objc != 3 && objc != 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "fileName ?priority?");
            return TCL_ERROR;
        }
        if (objc == 4 && prioridade(interp, objv[3], &prio) != TCL_OK) return TCL_ERROR;
        const char *arq = Tcl_GetString(objv[2]);
        Tcl_DString nat;
        const char *real = Tcl_TranslateFileName(interp, arq, &nat);
        if (!real) return TCL_ERROR;
        Tcl_Channel ch = Tcl_OpenFileChannel(interp, real, "r", 0);
        Tcl_DStringFree(&nat);
        if (!ch) {
            Tcl_ResetResult(interp);
            mos_tk13_erro(interp, "couldn't open \"%s\": %s", arq, Tcl_PosixError(interp));
            return TCL_ERROR;
        }
        Tcl_Obj *buf = Tcl_NewObj();
        Tcl_IncrRefCount(buf);
        if (Tcl_ReadChars(ch, buf, -1, 0) < 0) {
            Tcl_Close(0, ch);
            Tcl_DecrRefCount(buf);
            mos_tk13_erro(interp, "error reading file \"%s\": %s", arq, Tcl_PosixError(interp));
            return TCL_ERROR;
        }
        Tcl_Close(0, ch);
        int r = le_recursos(interp, main, Tcl_GetString(buf), prio);
        Tcl_DecrRefCount(buf);
        return r;
    }
    }
    return TCL_OK;
}

/* ================================================================ winfo */
static const char *const winfo_subs[] = {
    "cells", "children", "class", "colormapfull", "depth", "geometry", "height", "id", "ismapped", "manager",
    "name", "parent", "pointerx", "pointery", "pointerxy", "reqheight", "reqwidth", "rootx", "rooty", "screen",
    "screencells", "screendepth", "screenheight", "screenwidth", "screenmmheight", "screenmmwidth",
    "screenvisual", "server", "toplevel", "viewable", "visual", "visualid", "vrootheight", "vrootwidth", "vrootx",
    "vrooty", "width", "x", "y", "atom", "atomname", "containing", "interps", "pathname", "exists", "fpixels",
    "pixels", "rgb", "visualsavailable", 0};
enum {
    W_CELLS, W_CHILDREN, W_CLASS, W_CMAPFULL, W_DEPTH, W_GEOMETRY, W_HEIGHT, W_ID, W_ISMAPPED, W_MANAGER, W_NAME,
    W_PARENT, W_POINTERX, W_POINTERY, W_POINTERXY, W_REQHEIGHT, W_REQWIDTH, W_ROOTX, W_ROOTY, W_SCREEN,
    W_SCREENCELLS, W_SCREENDEPTH, W_SCREENHEIGHT, W_SCREENWIDTH, W_SCREENMMHEIGHT, W_SCREENMMWIDTH,
    W_SCREENVISUAL, W_SERVER, W_TOPLEVEL, W_VIEWABLE, W_VISUAL, W_VISUALID, W_VROOTHEIGHT, W_VROOTWIDTH,
    W_VROOTX, W_VROOTY, W_WIDTH, W_X, W_Y, W_ATOM, W_ATOMNAME, W_CONTAINING, W_INTERPS, W_PATHNAME, W_EXISTS,
    W_FPIXELS, W_PIXELS, W_RGB, W_VISUALSAVAILABLE
};
static const char *nome_visual(int c) {
    switch (c) {
    case StaticGray: return "staticgray";
    case GrayScale: return "grayscale";
    case StaticColor: return "staticcolor";
    case PseudoColor: return "pseudocolor";
    case TrueColor: return "truecolor";
    case DirectColor: return "directcolor";
    }
    return "unknown";
}
static int cmd_winfo(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd, tkwin;
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "option ?arg?");
        return TCL_ERROR;
    }
    int s;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)winfo_subs, "option", 0, &s) != TCL_OK) return TCL_ERROR;
    char b[200];
    if (s < W_ATOM) {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "window");
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
        TkWindow *w = TKW(tkwin);
        Screen *scr = Tk_Screen(tkwin);
        switch (s) {
        case W_CELLS: resultado_int(interp, Tk_Visual(tkwin)->map_entries); return TCL_OK;
        case W_CHILDREN: {
            Tcl_Obj *l = Tcl_NewListObj(0, 0);
            for (TkWindow *c = w->childList; c; c = c->nextPtr)
                if (!(c->flags & TK_ANONYMOUS_WINDOW) && c->pathName)
                    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(c->pathName, -1));
            Tcl_SetObjResult(interp, l);
            return TCL_OK;
        }
        case W_CLASS: resultado_str(interp, Tk_Class(tkwin)); return TCL_OK;
        case W_CMAPFULL: resultado_int(interp, TkpCmapStressed(tkwin, Tk_Colormap(tkwin))); return TCL_OK;
        case W_DEPTH: resultado_int(interp, Tk_Depth(tkwin)); return TCL_OK;
        case W_GEOMETRY:
            snprintf(b, sizeof b, "%dx%d+%d+%d", Tk_Width(tkwin), Tk_Height(tkwin), Tk_X(tkwin), Tk_Y(tkwin));
            resultado_str(interp, b);
            return TCL_OK;
        case W_HEIGHT: resultado_int(interp, Tk_Height(tkwin)); return TCL_OK;
        case W_ID:
            Tk_MakeWindowExist(tkwin);
            snprintf(b, sizeof b, "0x%lx", (unsigned long)Tk_WindowId(tkwin));
            resultado_str(interp, b);
            return TCL_OK;
        case W_ISMAPPED: resultado_int(interp, Tk_IsMapped(tkwin) ? 1 : 0); return TCL_OK;
        case W_MANAGER:
            if (w->geomMgrPtr) resultado_str(interp, w->geomMgrPtr->name);
            else if (w->flags & TK_TOP_LEVEL) resultado_str(interp, "wm");
            return TCL_OK;
        case W_NAME: resultado_str(interp, Tk_Name(tkwin)); return TCL_OK;
        case W_PARENT:
            if (w->parentPtr && !(w->flags & TK_TOP_HIERARCHY && !w->parentPtr->pathName))
                resultado_str(interp, w->parentPtr->pathName);
            return TCL_OK;
        case W_POINTERX:
        case W_POINTERY:
        case W_POINTERXY: {
            int x, y;
            TkGetPointerCoords(tkwin, &x, &y);
            if (s == W_POINTERXY) {
                snprintf(b, sizeof b, "%d %d", x, y);
                resultado_str(interp, b);
            } else
                resultado_int(interp, s == W_POINTERX ? x : y);
            return TCL_OK;
        }
        case W_REQHEIGHT: resultado_int(interp, Tk_ReqHeight(tkwin)); return TCL_OK;
        case W_REQWIDTH: resultado_int(interp, Tk_ReqWidth(tkwin)); return TCL_OK;
        case W_ROOTX:
        case W_ROOTY: {
            int x, y;
            Tk_GetRootCoords(tkwin, &x, &y);
            resultado_int(interp, s == W_ROOTX ? x : y);
            return TCL_OK;
        }
        case W_SCREEN:
            snprintf(b, sizeof b, "%s.%d", Tk_DisplayName(tkwin), Tk_ScreenNumber(tkwin));
            resultado_str(interp, b);
            return TCL_OK;
        case W_SCREENCELLS: resultado_int(interp, CellsOfScreen(scr)); return TCL_OK;
        case W_SCREENDEPTH: resultado_int(interp, DefaultDepthOfScreen(scr)); return TCL_OK;
        case W_SCREENHEIGHT: resultado_int(interp, HeightOfScreen(scr)); return TCL_OK;
        case W_SCREENWIDTH: resultado_int(interp, WidthOfScreen(scr)); return TCL_OK;
        case W_SCREENMMHEIGHT: resultado_int(interp, HeightMMOfScreen(scr)); return TCL_OK;
        case W_SCREENMMWIDTH: resultado_int(interp, WidthMMOfScreen(scr)); return TCL_OK;
        case W_SCREENVISUAL: resultado_str(interp, nome_visual(DefaultVisualOfScreen(scr)->class)); return TCL_OK;
        case W_SERVER: {
            Display *d = Tk_Display(tkwin);
            snprintf(b, sizeof b, "CG%d.%d %s AppKit RR %d Mac OS X %x", ProtocolVersion(d), ProtocolRevision(d),
                     ServerVendor(d), VendorRelease(d), VendorRelease(d));
            resultado_str(interp, b);
            return TCL_OK;
        }
        case W_TOPLEVEL: {
            TkWindow *t = mos_tk13_topo_de(w);
            if (t) resultado_str(interp, t->pathName);
            return TCL_OK;
        }
        case W_VIEWABLE: {
            int v = 1;
            for (TkWindow *p = w; p; p = p->parentPtr) {
                if (!(p->flags & TK_MAPPED)) {
                    v = 0;
                    break;
                }
                if (p->flags & TK_TOP_HIERARCHY) break;
            }
            resultado_int(interp, v);
            return TCL_OK;
        }
        case W_VISUAL: resultado_str(interp, nome_visual(Tk_Visual(tkwin)->class)); return TCL_OK;
        case W_VISUALID:
            snprintf(b, sizeof b, "0x%lx", (unsigned long)XVisualIDFromVisual(Tk_Visual(tkwin)));
            resultado_str(interp, b);
            return TCL_OK;
        case W_VROOTHEIGHT:
        case W_VROOTWIDTH:
        case W_VROOTX:
        case W_VROOTY: {
            int x, y, wd, ht;
            Tk_GetVRootGeometry(tkwin, &x, &y, &wd, &ht);
            resultado_int(interp, s == W_VROOTHEIGHT ? ht : s == W_VROOTWIDTH ? wd : s == W_VROOTX ? x : y);
            return TCL_OK;
        }
        case W_WIDTH: resultado_int(interp, Tk_Width(tkwin)); return TCL_OK;
        case W_X: resultado_int(interp, Tk_X(tkwin)); return TCL_OK;
        case W_Y: resultado_int(interp, Tk_Y(tkwin)); return TCL_OK;
        }
        return TCL_OK;
    }
    /* subcomandos com -displayof opcional */
    tkwin = main;
    int k = 2;
    if (s == W_ATOM || s == W_ATOMNAME || s == W_CONTAINING || s == W_INTERPS || s == W_PATHNAME) {
        int r = TkGetDisplayOf(interp, objc - 2, objv + 2, &tkwin);
        if (r < 0) return TCL_ERROR;
        k += r;
    }
    switch (s) {
    case W_ATOM:
        if (objc - k != 1) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window? name");
            return TCL_ERROR;
        }
        resultado_int(interp, (long)Tk_InternAtom(tkwin, Tcl_GetString(objv[k])));
        return TCL_OK;
    case W_ATOMNAME: {
        if (objc - k != 1) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window? id");
            return TCL_ERROR;
        }
        int id;
        if (Tcl_GetIntFromObj(interp, objv[k], &id) != TCL_OK) return TCL_ERROR;
        const char *nome = Tk_GetAtomName(tkwin, (Atom)id);
        if (!nome || !strcmp(nome, "?bad atom?")) {
            mos_tk13_erro(interp, "no atom exists with id \"%s\"", Tcl_GetString(objv[k]));
            return TCL_ERROR;
        }
        resultado_str(interp, nome);
        return TCL_OK;
    }
    case W_CONTAINING: {
        if (objc - k != 2) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window? rootX rootY");
            return TCL_ERROR;
        }
        int x, y;
        if (Tk_GetPixelsFromObj(interp, tkwin, objv[k], &x) != TCL_OK ||
            Tk_GetPixelsFromObj(interp, tkwin, objv[k + 1], &y) != TCL_OK)
            return TCL_ERROR;
        Tk_Window c = Tk_CoordsToWindow(x, y, tkwin);
        if (c) resultado_str(interp, Tk_PathName(c));
        return TCL_OK;
    }
    case W_INTERPS:
        if (objc - k != 0) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window?");
            return TCL_ERROR;
        }
        return TkGetInterpNames(interp, tkwin);
    case W_PATHNAME: {
        if (objc - k != 1) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window? id");
            return TCL_ERROR;
        }
        const char *str = Tcl_GetString(objv[k]);
        char *fim;
        unsigned long id = strtoul(str, &fim, 0);
        if (!*str || *fim) {
            mos_tk13_erro(interp, "expected integer but got \"%s\"", str);
            return TCL_ERROR;
        }
        Tk_Window w = Tk_IdToWindow(Tk_Display(tkwin), (Window)id);
        if (!w || TKW(w)->mainPtr != TKW(tkwin)->mainPtr) {
            mos_tk13_erro(interp, "window id \"%s\" doesn't exist in this application", str);
            return TCL_ERROR;
        }
        resultado_str(interp, Tk_PathName(w));
        return TCL_OK;
    }
    case W_EXISTS: {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "window");
            return TCL_ERROR;
        }
        Tk_Window w = Tk_NameToWindow(interp, Tcl_GetString(objv[2]), main);
        Tcl_ResetResult(interp);
        resultado_int(interp, w && !(TKW(w)->flags & TK_ALREADY_DEAD));
        return TCL_OK;
    }
    case W_FPIXELS:
    case W_PIXELS: {
        if (objc != 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "window number");
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
        if (s == W_PIXELS) {
            int px;
            if (Tk_GetPixelsFromObj(interp, tkwin, objv[3], &px) != TCL_OK) return TCL_ERROR;
            resultado_int(interp, px);
        } else {
            double mm;
            if (Tk_GetScreenMM(interp, tkwin, Tcl_GetString(objv[3]), &mm) != TCL_OK) return TCL_ERROR;
            double px = mm * WidthOfScreen(Tk_Screen(tkwin)) / WidthMMOfScreen(Tk_Screen(tkwin));
            Tcl_SetObjResult(interp, Tcl_NewDoubleObj(px));
        }
        return TCL_OK;
    }
    case W_RGB: {
        if (objc != 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "window colorName");
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
        /* o valor sai sem arredondar para 8 bits ("#123" dá 4097 8194 12291, medido); as cores do sistema
           (systemWindowBody...) só o Tk_GetColor conhece */
        XColor xc;
        if (XParseColor(Tk_Display(tkwin), Tk_Colormap(tkwin), Tcl_GetString(objv[3]), &xc)) {
            snprintf(b, sizeof b, "%d %d %d", xc.red, xc.green, xc.blue);
        } else {
            XColor *c = Tk_GetColor(interp, tkwin, Tk_GetUid(Tcl_GetString(objv[3])));
            if (!c) return TCL_ERROR;
            snprintf(b, sizeof b, "%d %d %d", c->red, c->green, c->blue);
            Tk_FreeColor(c);
        }
        resultado_str(interp, b);
        return TCL_OK;
    }
    case W_VISUALSAVAILABLE: {
        if (objc != 3 && objc != 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "window ?includeids?");
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
        int ids = 0;
        if (objc == 4) {
            if (strcmp(Tcl_GetString(objv[3]), "includeids")) {
                mos_tk13_erro(interp, "bad argument \"%s\": must be includeids", Tcl_GetString(objv[3]));
                return TCL_ERROR;
            }
            ids = 1;
        }
        Visual *v = Tk_Visual(tkwin);
        if (ids)
            snprintf(b, sizeof b, "{%s %d 0x%lx}", nome_visual(v->class), Tk_Depth(tkwin),
                     (unsigned long)XVisualIDFromVisual(v));
        else
            snprintf(b, sizeof b, "{%s %d}", nome_visual(v->class), Tk_Depth(tkwin));
        resultado_str(interp, b);
        return TCL_OK;
    }
    }
    return TCL_OK;
}

/* ================================================================ destroy, focus, grab, raise, lower, bell */
static int cmd_destroy(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd;
    for (int i = 1; i < objc; i++) {
        Tk_Window w = Tk_NameToWindow(interp, Tcl_GetString(objv[i]), main);
        if (!w) {
            Tcl_ResetResult(interp);
            continue;
        }
        Tk_DestroyWindow(w);
        if (w == main) break;
    }
    return TCL_OK;
}
static int cmd_focus(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd, tkwin;
    if (objc == 1) {
        TkWindow *f = TkGetFocusWin(TKW(main));
        if (f && f->mainPtr == TKW(main)->mainPtr) resultado_str(interp, f->pathName);
        return TCL_OK;
    }
    const char *a = Tcl_GetString(objv[1]);
    if (objc == 2 && a[0] != '-') {
        if (!*a) return TCL_OK;
        if (janela_de(interp, objv[1], main, &tkwin) != TCL_OK) return TCL_ERROR;
        if (!(TKW(tkwin)->flags & TK_ALREADY_DEAD)) TkSetFocusWin(TKW(tkwin), 0);
        return TCL_OK;
    }
    static const char *const opcoes[] = {"-displayof", "-force", "-lastfor", 0};
    int op;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)opcoes, "option", 0, &op) != TCL_OK) return TCL_ERROR;
    if (objc != 3) {
        Tcl_WrongNumArgs(interp, 2, objv, "window");
        return TCL_ERROR;
    }
    if (op == 1 && !*Tcl_GetString(objv[2])) return TCL_OK;
    if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
    TkWindow *w = TKW(tkwin);
    if (op == 0) {
        TkWindow *f = TkGetFocusWin(w);
        if (f && f->mainPtr == w->mainPtr) resultado_str(interp, f->pathName);
    } else if (op == 1)
        TkSetFocusWin(w, 1);
    else {
        TkWindow *ultimo = mos_tk13_foco_ultimo(w);
        if (ultimo) resultado_str(interp, ultimo->pathName);
    }
    return TCL_OK;
}
static int cmd_grab(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd, tkwin;
    if (objc < 2) {
        mos_tk13_erro(interp, "wrong # args: should be \"%s ?-global? window\" or \"%s option ?arg arg ...?\"",
                      Tcl_GetString(objv[0]), Tcl_GetString(objv[0]));
        return TCL_ERROR;
    }
    const char *a = Tcl_GetString(objv[1]);
    if (a[0] == '.') {
        if (objc != 2) {
            mos_tk13_erro(interp, "wrong # args: should be \"%s ?-global? window\"", Tcl_GetString(objv[0]));
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[1], main, &tkwin) != TCL_OK) return TCL_ERROR;
        return Tk_Grab(interp, tkwin, 0);
    }
    if (!strcmp(a, "-global")) {
        if (objc != 3) {
            mos_tk13_erro(interp, "wrong # args: should be \"%s ?-global? window\"", Tcl_GetString(objv[0]));
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
        return Tk_Grab(interp, tkwin, 1);
    }
    static const char *const subs[] = {"current", "release", "set", "status", 0};
    int s;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &s) != TCL_OK) return TCL_ERROR;
    switch (s) {
    case 0: {
        if (objc > 3) {
            Tcl_WrongNumArgs(interp, 1, objv, "current ?window?");
            return TCL_ERROR;
        }
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        if (objc == 3) {
            if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
            TkWindow *g = TKW(tkwin)->dispPtr->grabWinPtr;
            if (g) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(g->pathName, -1));
        } else
            for (TkDisplay *d = TkGetDisplayList(); d; d = d->nextPtr)
                if (d->grabWinPtr) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(d->grabWinPtr->pathName, -1));
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    case 1:
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 1, objv, "release window");
            return TCL_ERROR;
        }
        tkwin = Tk_NameToWindow(interp, Tcl_GetString(objv[2]), main);
        if (!tkwin) Tcl_ResetResult(interp);
        else Tk_Ungrab(tkwin);
        return TCL_OK;
    case 2: {
        int global = 0, k = 2;
        if (objc == 4 && !strcmp(Tcl_GetString(objv[2]), "-global")) {
            global = 1;
            k = 3;
        } else if (objc != 3) {
            Tcl_WrongNumArgs(interp, 1, objv, "set ?-global? window");
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[k], main, &tkwin) != TCL_OK) return TCL_ERROR;
        return Tk_Grab(interp, tkwin, global);
    }
    case 3: {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 1, objv, "status window");
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
        /* no Aqua todo grab é global (medido: "grab .f" dá status global) */
        resultado_str(interp, TKW(tkwin)->dispPtr->grabWinPtr == TKW(tkwin) ? "global" : "none");
        return TCL_OK;
    }
    }
    return TCL_OK;
}
static int empilha(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int acima) {
    Tk_Window main = (Tk_Window)cd, tkwin, outra = 0;
    if (objc != 2 && objc != 3) {
        Tcl_WrongNumArgs(interp, 1, objv, acima ? "window ?aboveThis?" : "window ?belowThis?");
        return TCL_ERROR;
    }
    if (janela_de(interp, objv[1], main, &tkwin) != TCL_OK) return TCL_ERROR;
    if (objc == 3 && janela_de(interp, objv[2], main, &outra) != TCL_OK) return TCL_ERROR;
    if (Tk_RestackWindow(tkwin, acima ? Above : Below, outra) != TCL_OK) {
        mos_tk13_erro(interp, "can't %s \"%s\" %s \"%s\"", acima ? "raise" : "lower", Tcl_GetString(objv[1]),
                      acima ? "above" : "below", objc == 3 ? Tcl_GetString(objv[2]) : "");
        return TCL_ERROR;
    }
    return TCL_OK;
}
static int cmd_raise(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    return empilha(cd, interp, objc, objv, 1);
}
static int cmd_lower(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    return empilha(cd, interp, objc, objv, 0);
}
static int cmd_bell(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window tkwin = (Tk_Window)cd;
    static const char *const opcoes[] = {"-displayof", "-nice", 0};
    int nice = 0;
    for (int i = 1; i < objc; i++) {
        int op;
        if (Tcl_GetIndexFromObj(interp, objv[i], (const char **)opcoes, "option", 0, &op) != TCL_OK) return TCL_ERROR;
        if (op == 0) {
            if (++i >= objc) {
                Tcl_WrongNumArgs(interp, 1, objv, "?-displayof window? ?-nice?");
                return TCL_ERROR;
            }
            if (janela_de(interp, objv[i], (Tk_Window)cd, &tkwin) != TCL_OK) return TCL_ERROR;
        } else
            nice = 1;
    }
    XBell(Tk_Display(tkwin), 0);
    if (!nice) XForceScreenSaver(Tk_Display(tkwin), ScreenSaverReset);
    XFlush(Tk_Display(tkwin));
    return TCL_OK;
}

/* ================================================================ tk */
static int usa_metodos_entrada;
static int cmd_tk(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd, tkwin = main;
    static const char *const subs[] = {"appname", "caret", "scaling", "useinputmethods", "windowingsystem",
                                       "inactive", 0};
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "option ?arg?");
        return TCL_ERROR;
    }
    int s;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &s) != TCL_OK) return TCL_ERROR;
    char b[200];
    switch (s) {
    case 0:
        if (Tcl_IsSafe(interp)) {
            mos_tk13_erro(interp, "appname not accessible in a safe interpreter");
            return TCL_ERROR;
        }
        if (objc > 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "?newName?");
            return TCL_ERROR;
        }
        if (objc == 3) Tk_SetAppName(main, Tcl_GetString(objv[2]));
        resultado_str(interp, Tk_Name(main));
        return TCL_OK;
    case 1: {
        if (objc < 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "window ?-x x? ?-y y? ?-height height?");
            return TCL_ERROR;
        }
        if (janela_de(interp, objv[2], main, &tkwin) != TCL_OK) return TCL_ERROR;
        if (objc == 3) {
            snprintf(b, sizeof b, "-height %d -x %d -y %d", mos_tk13_g.caret_h, mos_tk13_g.caret_x,
                     mos_tk13_g.caret_y);
            resultado_str(interp, b);
            return TCL_OK;
        }
        static const char *const cop[] = {"-x", "-y", "-height", 0};
        int x = mos_tk13_g.caret_x, y = mos_tk13_g.caret_y, h = mos_tk13_g.caret_h, rx, ry;
        Tk_GetRootCoords(tkwin, &rx, &ry);
        x -= rx;
        y -= ry;
        if (objc == 4) {
            int op;
            if (Tcl_GetIndexFromObj(interp, objv[3], (const char **)cop, "caret option", 0, &op) != TCL_OK) return TCL_ERROR;
            resultado_int(interp, op == 0 ? mos_tk13_g.caret_x : op == 1 ? mos_tk13_g.caret_y : mos_tk13_g.caret_h);
            return TCL_OK;
        }
        if (!(objc & 1)) {
            Tcl_WrongNumArgs(interp, 2, objv, "window ?-x x? ?-y y? ?-height height?");
            return TCL_ERROR;
        }
        for (int i = 3; i < objc; i += 2) {
            int op, v;
            if (Tcl_GetIndexFromObj(interp, objv[i], (const char **)cop, "caret option", 0, &op) != TCL_OK) return TCL_ERROR;
            if (Tk_GetPixelsFromObj(interp, tkwin, objv[i + 1], &v) != TCL_OK) return TCL_ERROR;
            if (op == 0) x = v;
            else if (op == 1) y = v;
            else h = v;
        }
        Tk_SetCaretPos(tkwin, x, y, h);
        return TCL_OK;
    }
    case 2: {
        int k = 2, r = TkGetDisplayOf(interp, objc - 2, objv + 2, &tkwin);
        if (r < 0) return TCL_ERROR;
        k += r;
        Screen *scr = Tk_Screen(tkwin);
        if (objc - k == 0) {
            double d = WidthOfScreen(scr) / (double)WidthMMOfScreen(scr) * 25.4 / 72.0;
            Tcl_SetObjResult(interp, Tcl_NewDoubleObj(d));
            return TCL_OK;
        }
        if (objc - k != 1) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window? ?factor?");
            return TCL_ERROR;
        }
        if (Tcl_IsSafe(interp)) {
            mos_tk13_erro(interp, "setting the scaling not accessible in a safe interpreter");
            return TCL_ERROR;
        }
        double d;
        if (Tcl_GetDoubleFromObj(interp, objv[k], &d) != TCL_OK) return TCL_ERROR;
        if (d < 0.0001) d = 0.0001;
        d = 25.4 / 72 / d;
        int mw = (int)(d * WidthOfScreen(scr) + 0.5), mh = (int)(d * HeightOfScreen(scr) + 0.5);
        scr->mwidth = mw > 0 ? mw : 1;
        scr->mheight = mh > 0 ? mh : 1;
        return TCL_OK;
    }
    case 3: {
        int k = 2, r = TkGetDisplayOf(interp, objc - 2, objv + 2, &tkwin);
        if (r < 0) return TCL_ERROR;
        k += r;
        if (objc - k == 1) {
            if (Tcl_IsSafe(interp)) {
                mos_tk13_erro(interp, "useinputmethods not accessible in a safe interpreter");
                return TCL_ERROR;
            }
            int v;
            if (Tcl_GetBooleanFromObj(interp, objv[k], &v) != TCL_OK) return TCL_ERROR;
            /* o mOS não tem métodos de entrada do X: fica desligado, como no Aqua */
            usa_metodos_entrada = 0;
            (void)v;
        } else if (objc - k != 0) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window? ?boolean?");
            return TCL_ERROR;
        }
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(usa_metodos_entrada));
        return TCL_OK;
    }
    case 4:
        if (objc != 2) {
            Tcl_WrongNumArgs(interp, 2, objv, 0);
            return TCL_ERROR;
        }
        resultado_str(interp, "aqua");
        return TCL_OK;
    case 5: {
        int k = 2, r = TkGetDisplayOf(interp, objc - 2, objv + 2, &tkwin);
        if (r < 0) return TCL_ERROR;
        k += r;
        if (objc - k == 0) {
            long t = Tk_GetUserInactiveTime(Tk_Display(tkwin));
            Tcl_SetObjResult(interp, Tcl_NewLongObj(t));
            return TCL_OK;
        }
        if (objc - k == 1) {
            if (strcmp(Tcl_GetString(objv[k]), "reset")) {
                mos_tk13_erro(interp, "bad option \"%s\": must be reset", Tcl_GetString(objv[k]));
                return TCL_ERROR;
            }
            if (Tcl_IsSafe(interp)) {
                mos_tk13_erro(interp, "resetting the user inactivity timer is not allowed in a safe interpreter");
                return TCL_ERROR;
            }
            Tk_ResetUserInactiveTime(Tk_Display(tkwin));
            Tcl_ResetResult(interp);
            return TCL_OK;
        }
        Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window? ?reset?");
        return TCL_ERROR;
    }
    }
    return TCL_OK;
}

/* ================================================================ frame e toplevel */
typedef struct frame {
    Tk_Window tkwin;
    Display *display;
    Tcl_Interp *interp;
    Tcl_Command cmd;
    Tk_OptionTable tabela;
    int topo;
    char *classe, *menu, *screen, *use, *colormap, *visual, *takefocus;
    int container;
    Tk_3DBorder fundo;
    int bd, relief, hl, padx, pady, largura, altura;
    XColor *hl_fundo, *hl_cor;
    Tk_Cursor cursor;
    int flags;
} frame;
#define FR_REDESENHO 1
#define FR_FOCO 2
#define FR_MORTO 4
#define DEF_COR "systemWindowBody"
static const Tk_OptionSpec specs_frame[] = {
    {TK_OPTION_SYNONYM, "-bd", 0, 0, 0, 0, -1, 0, (ClientData) "-borderwidth", 0},
    {TK_OPTION_PIXELS, "-borderwidth", "borderWidth", "BorderWidth", "0", -1, offsetof(frame, bd), 0, 0, 0},
    {TK_OPTION_STRING, "-class", "class", "Class", "Frame", -1, offsetof(frame, classe), 0, 0, 0},
    {TK_OPTION_RELIEF, "-relief", "relief", "Relief", "flat", -1, offsetof(frame, relief), 0, 0, 0},
    {TK_OPTION_BORDER, "-background", "background", "Background", DEF_COR, -1, offsetof(frame, fundo), 0,
     (ClientData) "white", 0},
    {TK_OPTION_SYNONYM, "-bg", 0, 0, 0, 0, -1, 0, (ClientData) "-background", 0},
    {TK_OPTION_STRING, "-colormap", "colormap", "Colormap", "", -1, offsetof(frame, colormap), TK_OPTION_NULL_OK,
     0, 0},
    {TK_OPTION_BOOLEAN, "-container", "container", "Container", "0", -1, offsetof(frame, container), 0, 0, 0},
    {TK_OPTION_CURSOR, "-cursor", "cursor", "Cursor", "", -1, offsetof(frame, cursor), TK_OPTION_NULL_OK, 0, 0},
    {TK_OPTION_PIXELS, "-height", "height", "Height", "0", -1, offsetof(frame, altura), 0, 0, 0},
    {TK_OPTION_COLOR, "-highlightbackground", "highlightBackground", "HighlightBackground", DEF_COR, -1,
     offsetof(frame, hl_fundo), 0, 0, 0},
    {TK_OPTION_COLOR, "-highlightcolor", "highlightColor", "HighlightColor", "Black", -1, offsetof(frame, hl_cor),
     0, 0, 0},
    {TK_OPTION_PIXELS, "-highlightthickness", "highlightThickness", "HighlightThickness", "0", -1,
     offsetof(frame, hl), 0, 0, 0},
    {TK_OPTION_PIXELS, "-padx", "padX", "Pad", "0", -1, offsetof(frame, padx), 0, 0, 0},
    {TK_OPTION_PIXELS, "-pady", "padY", "Pad", "0", -1, offsetof(frame, pady), 0, 0, 0},
    {TK_OPTION_STRING, "-takefocus", "takeFocus", "TakeFocus", "0", -1, offsetof(frame, takefocus),
     TK_OPTION_NULL_OK, 0, 0},
    {TK_OPTION_STRING, "-visual", "visual", "Visual", "", -1, offsetof(frame, visual), TK_OPTION_NULL_OK, 0, 0},
    {TK_OPTION_PIXELS, "-width", "width", "Width", "0", -1, offsetof(frame, largura), 0, 0, 0},
    {TK_OPTION_END, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
static const Tk_OptionSpec specs_toplevel[] = {
    {TK_OPTION_SYNONYM, "-bd", 0, 0, 0, 0, -1, 0, (ClientData) "-borderwidth", 0},
    {TK_OPTION_PIXELS, "-borderwidth", "borderWidth", "BorderWidth", "0", -1, offsetof(frame, bd), 0, 0, 0},
    {TK_OPTION_STRING, "-class", "class", "Class", "Toplevel", -1, offsetof(frame, classe), 0, 0, 0},
    {TK_OPTION_STRING, "-menu", "menu", "Menu", "", -1, offsetof(frame, menu), TK_OPTION_NULL_OK, 0, 0},
    {TK_OPTION_RELIEF, "-relief", "relief", "Relief", "flat", -1, offsetof(frame, relief), 0, 0, 0},
    {TK_OPTION_STRING, "-screen", "screen", "Screen", "", -1, offsetof(frame, screen), TK_OPTION_NULL_OK, 0, 0},
    {TK_OPTION_STRING, "-use", "use", "Use", "", -1, offsetof(frame, use), TK_OPTION_NULL_OK, 0, 0},
    {TK_OPTION_END, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
/* o toplevel herda o resto das opções do frame, como o Tk faz (TK_OPTION_END com clientData = próxima tabela) */
static Tk_OptionSpec specs_toplevel_cadeia[sizeof specs_toplevel / sizeof specs_toplevel[0]];
static const Tk_OptionSpec *specs_frame_resto(void) { return specs_frame + 4; }

static void frame_desenha(ClientData cd) {
    frame *f = cd;
    f->flags &= ~FR_REDESENHO;
    Tk_Window tkwin = f->tkwin;
    if (!tkwin || !Tk_IsMapped(tkwin) || (f->flags & FR_MORTO)) return;
    if (f->container) return;
    Drawable d = Tk_WindowId(tkwin);
    int hl = f->hl;
    Tk_Fill3DRectangle(tkwin, d, f->fundo, hl, hl, Tk_Width(tkwin) - 2 * hl, Tk_Height(tkwin) - 2 * hl, f->bd,
                       f->relief);
    if (hl > 0) {
        GC fg = Tk_GCForColor((f->flags & FR_FOCO) ? f->hl_cor : f->hl_fundo, d);
        GC bg = Tk_GCForColor(f->hl_fundo, d);
        TkpDrawHighlightBorder(tkwin, fg, bg, hl, d);
    }
}
static void frame_agenda(frame *f) {
    if (!(f->flags & (FR_REDESENHO | FR_MORTO))) {
        f->flags |= FR_REDESENHO;
        Tcl_DoWhenIdle(frame_desenha, (ClientData)f);
    }
}
static void frame_geometria(frame *f) {
    Tk_SetInternalBorderEx(f->tkwin, f->bd + f->hl + f->padx, f->bd + f->hl + f->padx, f->bd + f->hl + f->pady,
                           f->bd + f->hl + f->pady);
    if (f->largura > 0 || f->altura > 0) Tk_GeometryRequest(f->tkwin, f->largura, f->altura);
    frame_agenda(f);
}
static void frame_libera(char *p) {
    frame *f = (frame *)p;
    Tk_FreeConfigOptions((char *)f, f->tabela, f->tkwin);
    free(f);
}
static void mapeia_topo(ClientData cd) {
    Tk_Window w = cd;
    if (!(TKW(w)->flags & TK_ALREADY_DEAD)) Tk_MapWindow(w);
}
static void frame_eventos(ClientData cd, XEvent *e) {
    frame *f = cd;
    switch (e->type) {
    case Expose:
        if (e->xexpose.count == 0) frame_agenda(f);
        break;
    case ConfigureNotify: frame_agenda(f); break;
    case FocusIn:
    case FocusOut:
        if (e->xfocus.detail != NotifyInferior) {
            if (e->type == FocusIn) f->flags |= FR_FOCO;
            else f->flags &= ~FR_FOCO;
            if (f->hl > 0) frame_agenda(f);
        }
        break;
    case DestroyNotify:
        if (f->flags & FR_MORTO) break;
        f->flags |= FR_MORTO;
        if (f->menu) TkSetWindowMenuBar(f->interp, f->tkwin, f->menu, 0);
        if (f->cmd) Tcl_DeleteCommandFromToken(f->interp, f->cmd);
        f->cmd = 0;
        if (f->flags & FR_REDESENHO) Tcl_CancelIdleCall(frame_desenha, (ClientData)f);
        Tcl_CancelIdleCall(mapeia_topo, (ClientData)f->tkwin);
        f->flags &= ~FR_REDESENHO;
        Tcl_EventuallyFree((ClientData)f, frame_libera);
        break;
    }
}
static void frame_cmd_morto(ClientData cd) {
    frame *f = cd;
    f->cmd = 0;
    if (!(f->flags & FR_MORTO) && f->tkwin) Tk_DestroyWindow(f->tkwin);
}
static int frame_configura(Tcl_Interp *interp, frame *f, int objc, Tcl_Obj *const objv[]) {
    Tk_SavedOptions salvo;
    char *menu_velho = f->menu ? mos_tk13_strdup(f->menu) : 0;
    if (Tk_SetOptions(interp, (char *)f, f->tabela, objc, objv, f->tkwin, &salvo, 0) != TCL_OK) {
        free(menu_velho);
        return TCL_ERROR;
    }
    Tk_FreeSavedOptions(&salvo);
    if (f->topo && ((menu_velho == 0) != (f->menu == 0) || (menu_velho && f->menu && strcmp(menu_velho, f->menu))))
        TkSetWindowMenuBar(interp, f->tkwin, menu_velho, f->menu && *f->menu ? f->menu : 0);
    free(menu_velho);
    if (f->fundo) Tk_SetBackgroundFromBorder(f->tkwin, f->fundo);
    if (f->cursor) Tk_DefineCursor(f->tkwin, f->cursor);
    else Tk_UndefineCursor(f->tkwin);
    frame_geometria(f);
    return TCL_OK;
}
static int frame_cmd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    frame *f = cd;
    static const char *const subs[] = {"cget", "configure", 0};
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "option ?arg ...?");
        return TCL_ERROR;
    }
    int s;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &s) != TCL_OK) return TCL_ERROR;
    Tcl_Preserve((ClientData)f);
    int r = TCL_OK;
    if (s == 0) {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "option");
            r = TCL_ERROR;
        } else {
            Tcl_Obj *o = Tk_GetOptionValue(interp, (char *)f, f->tabela, objv[2], f->tkwin);
            if (!o) r = TCL_ERROR;
            else Tcl_SetObjResult(interp, o);
        }
    } else if (objc <= 3) {
        Tcl_Obj *o = Tk_GetOptionInfo(interp, (char *)f, f->tabela, objc == 3 ? objv[2] : 0, f->tkwin);
        if (!o) r = TCL_ERROR;
        else Tcl_SetObjResult(interp, o);
    } else {
        /* opções só de criação */
        static const char *const fixas[] = {"-class", "-colormap", "-container", "-screen", "-use", "-visual", 0};
        for (int i = 2; i < objc && r == TCL_OK; i += 2) {
            int n;
            const char *op = Tcl_GetStringFromObj(objv[i], &n);
            for (int k = 0; fixas[k]; k++)
                if (n > 2 && !strncmp(op, fixas[k], (size_t)n) && (f->topo || (k != 3 && k != 4))) {
                    mos_tk13_erro(interp, "can't modify %s option after widget is created", fixas[k]);
                    r = TCL_ERROR;
                    break;
                }
        }
        if (r == TCL_OK) r = frame_configura(interp, f, objc - 2, objv + 2);
    }
    Tcl_Release((ClientData)f);
    return r;
}
static void monta_tabela_toplevel(void) {
    if (specs_toplevel_cadeia[0].type || specs_toplevel_cadeia[0].optionName) return;
    for (size_t i = 0; i < sizeof specs_toplevel / sizeof specs_toplevel[0]; i++)
        specs_toplevel_cadeia[i] = specs_toplevel[i];
    specs_toplevel_cadeia[sizeof specs_toplevel / sizeof specs_toplevel[0] - 1].clientData =
        (ClientData)specs_frame_resto();
}
/* procura uma opção só de criação nos argumentos (aceita abreviações, como o Tk) */
static const char *opcao_inicial(int objc, Tcl_Obj *const objv[], const char *nome) {
    const char *r = 0;
    for (int i = 0; i + 1 < objc; i += 2) {
        int n;
        const char *op = Tcl_GetStringFromObj(objv[i], &n);
        if (n > 2 && !strncmp(op, nome, (size_t)n)) r = Tcl_GetString(objv[i + 1]);
    }
    return r;
}
int mos_tk13_cria_frame(Tcl_Interp *interp, Tk_Window pai, const char *caminho, int topo, int objc,
                        Tcl_Obj *const objv[], Tk_Window *saida) {
    monta_tabela_toplevel();
    const char *classe = opcao_inicial(objc, objv, "-class");
    const char *tela = topo ? opcao_inicial(objc, objv, "-screen") : 0;
    const char *usar = topo ? opcao_inicial(objc, objv, "-use") : 0;
    Tk_Window tkwin;
    if (saida && *saida)
        tkwin = *saida; /* a janela principal já existe */
    else {
        tkwin = Tk_CreateWindowFromPath(interp, pai, caminho, topo ? (tela ? tela : "") : 0);
        if (!tkwin) return TCL_ERROR;
    }
    if (!classe) classe = Tk_GetOption(tkwin, "class", "Class");
    if (!classe) classe = topo ? (TKW(tkwin)->flags & TK_TOP_HIERARCHY && TKW(tkwin)->mainPtr &&
                                          TKW(tkwin)->mainPtr->winPtr == TKW(tkwin)
                                      ? "Tk"
                                      : "Toplevel")
                               : "Frame";
    if (!(saida && *saida)) Tk_SetClass(tkwin, classe);
    if (usar && *usar && TkpUseWindow(interp, tkwin, usar) != TCL_OK) {
        Tk_DestroyWindow(tkwin);
        return TCL_ERROR;
    }
    frame *f = mos_tk13_alloc(sizeof *f);
    memset(f, 0, sizeof *f);
    f->tkwin = tkwin;
    f->display = Tk_Display(tkwin);
    f->interp = interp;
    f->topo = topo;
    f->relief = TK_RELIEF_FLAT;
    f->tabela = Tk_CreateOptionTable(interp, topo ? specs_toplevel_cadeia : specs_frame);
    if (Tk_InitOptions(interp, (char *)f, f->tabela, tkwin) != TCL_OK) {
        free(f);
        Tk_DestroyWindow(tkwin);
        return TCL_ERROR;
    }
    /* o -class guardado é o da janela (pode ter vindo do banco de opções ou ser "Tk") */
    Tk_Uid cu = Tk_Class(tkwin);
    if (cu && (!f->classe || strcmp(f->classe, cu))) {
        Tcl_Obj *o[2] = {Tcl_NewStringObj("-class", -1), Tcl_NewStringObj(cu, -1)};
        Tcl_IncrRefCount(o[0]);
        Tcl_IncrRefCount(o[1]);
        Tk_SetOptions(interp, (char *)f, f->tabela, 2, o, tkwin, 0, 0);
        Tcl_DecrRefCount(o[0]);
        Tcl_DecrRefCount(o[1]);
    }
    if (topo && Tk_ReqWidth(tkwin) <= 1 && Tk_ReqHeight(tkwin) <= 1) {
        /* toplevel sem tamanho pedido: 200x200 (medido no Tk do macOS) */
        TKW(tkwin)->reqWidth = 200;
        TKW(tkwin)->reqHeight = 200;
    }
    Tk_CreateEventHandler(tkwin, ExposureMask | StructureNotifyMask | FocusChangeMask, frame_eventos, (ClientData)f);
    f->cmd = Tcl_CreateObjCommand(interp, Tk_PathName(tkwin), frame_cmd, (ClientData)f, frame_cmd_morto);
    if (frame_configura(interp, f, objc, objv) != TCL_OK) {
        Tk_DestroyWindow(tkwin);
        return TCL_ERROR;
    }
    if (f->container) {
        if (usar && *usar) {
            mos_tk13_erro(interp, "windows cannot have both the -use and the -container option set");
            Tk_DestroyWindow(tkwin);
            return TCL_ERROR;
        }
        TkpMakeContainer(tkwin);
    }
    if (topo && !(TKW(tkwin)->mainPtr && TKW(tkwin)->mainPtr->winPtr == TKW(tkwin)))
        Tcl_DoWhenIdle(mapeia_topo, (ClientData)tkwin);
    if (saida) *saida = tkwin;
    Tcl_SetObjResult(interp, Tcl_NewStringObj(Tk_PathName(tkwin), -1));
    return TCL_OK;
}
static int cria_frame_cmd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int topo) {
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "pathName ?options?");
        return TCL_ERROR;
    }
    Tk_Window w = 0;
    return mos_tk13_cria_frame(interp, (Tk_Window)cd, Tcl_GetString(objv[1]), topo, objc - 2, objv + 2, &w);
}
static int cmd_frame(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    return cria_frame_cmd(cd, interp, objc, objv, 0);
}
static int cmd_toplevel(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    return cria_frame_cmd(cd, interp, objc, objv, 1);
}
int TkCreateFrame(ClientData clientData, Tcl_Interp *interp, int argc, char **argv, int toplevel, char *appName) {
    /* argv[0] = comando, argv[1] = caminho, depois as opções; appName != NULL: a janela é a principal */
    (void)appName;
    if (argc < 2) {
        mos_tk13_erro(interp, "wrong # args: should be \"%s pathName ?options?\"", argc ? argv[0] : "frame");
        return TCL_ERROR;
    }
    Tk_Window pai = clientData ? (Tk_Window)clientData : Tk_MainWindow(interp);
    if (!pai) return TCL_ERROR;
    Tcl_Obj **o = mos_tk13_alloc(sizeof(Tcl_Obj *) * (size_t)(argc > 2 ? argc - 2 : 1));
    for (int i = 2; i < argc; i++) {
        o[i - 2] = Tcl_NewStringObj(argv[i], -1);
        Tcl_IncrRefCount(o[i - 2]);
    }
    Tk_Window w = 0;
    if (appName && !strcmp(argv[1], ".")) w = pai;
    int r = mos_tk13_cria_frame(interp, pai, argv[1], toplevel, argc - 2, o, &w);
    for (int i = 2; i < argc; i++) Tcl_DecrRefCount(o[i - 2]);
    free(o);
    return r;
}
/* teste do widget de texto do Tk: o mOS não tem o widget text */
int TkpTesttextCmd(ClientData dummy, Tcl_Interp *interp, int argc, const char **argv) {
    (void)dummy;
    if (argc < 3) {
        mos_tk13_erro(interp, "wrong # args: should be \"%s window option ?arg ...?\"", argc ? argv[0] : "testtext");
        return TCL_ERROR;
    }
    Tcl_CmdInfo info;
    if (!Tcl_GetCommandInfo(interp, argv[1], &info)) {
        mos_tk13_erro(interp, "invalid command name \"%s\"", argv[1]);
        return TCL_ERROR;
    }
    mos_tk13_erro(interp, "\"%s\" isn't a text widget", argv[1]);
    return TCL_ERROR;
}

/* ================================================================ registro */
int mos_tk13_cmds_init(Tcl_Interp *interp, TkMainInfo *m) {
    static const struct {
        const char *nome;
        Tcl_ObjCmdProc *proc;
    } cmds[] = {
        {"bell", cmd_bell},         {"bind", cmd_bind},         {"bindtags", cmd_bindtags},
        {"destroy", cmd_destroy},   {"event", cmd_event},       {"focus", cmd_focus},
        {"font", mos_tk13_cmd_font}, {"frame", cmd_frame},      {"grab", cmd_grab},
        {"image", mos_tk13_cmd_image}, {"lower", cmd_lower},    {"option", cmd_option},
        {"place", mos_tk13_cmd_place}, {"raise", cmd_raise},    {"tk", cmd_tk},
        {"toplevel", cmd_toplevel}, {"winfo", cmd_winfo},       {"wm", mos_tk13_cmd_wm},
    };
    Tk_Window main = (Tk_Window)m->winPtr;
    for (size_t i = 0; i < sizeof cmds / sizeof cmds[0]; i++)
        Tcl_CreateObjCommand(interp, cmds[i].nome, cmds[i].proc, (ClientData)main, 0);
    /* "." é um toplevel (classe Tk) com o comando de widget dele */
    Tk_Window w = main;
    if (mos_tk13_cria_frame(interp, 0, ".", 1, 0, 0, &w) != TCL_OK) return TCL_ERROR;
    Tcl_ResetResult(interp);
    return TCL_OK;
}
