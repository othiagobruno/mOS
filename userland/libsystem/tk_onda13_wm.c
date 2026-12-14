/*
 * mOS libSystem — Tk 8.5 (onda 13): o gerente de janelas (wm) das janelas de topo, o comando "wm", a geometria
 * mantida entre janelas que não são mãe e filha (Tk_MaintainGeometry), as janelas embutidas (-container/-use) e as
 * funções da camada Mac do Tk que, no Tk do macOS, falam com o Carbon/Cocoa.
 *   As listas, os nomes e as mensagens do comando "wm" foram medidos no Tk 8.5 do macOS: subcomandos, atributos
 *   (-alpha -fullscreen -modified -notify -titlepath -topmost -transparent), estados (normal, iconic, withdrawn,
 *   zoomed), "bad geometry specifier", "isn't a top-level window", "wm manage is not yet supported", o protocolo e a
 *   mensagem do -use ("The window ID ... does not correspond to a valid Tk Window.").
 *   A posição padrão de uma janela de topo nova (sem "wm geometry +x+y") não foi medida: aqui o conteúdo fica abaixo
 *   da barra de menus e da barra de título (y = 44), em cascata de 22 pixels.
 */
#include "tk_onda13_int.h"

#define TK_LOCATION_CHANGED 1
#define TK_SIZE_CHANGED 2
#define TOPO_Y 44
#define MIN_W 72
#define MIN_H 15

static TkWmInfo *wm_de(TkWindow *w) {
    if (!w) return 0;
    return (TkWmInfo *)w->wmInfoPtr;
}
TkWmInfo *mos_tk13_wm(TkWindow *w) {
    if (!w) return 0;
    if (!(w->flags & TK_TOP_LEVEL)) w = mos_tk13_topo_de(w);
    return wm_de(w);
}
static void tela(int *w, int *h) {
    *w = 1440;
    *h = 900;
    if (!mos_tk13_ns_tela(w, h)) {
        *w = 1440;
        *h = 900;
    }
}

/* ================================================================ criação e morte */
void TkWmNewWindow(TkWindow *winPtr) {
    TkWmInfo *wm = mos_tk13_alloc(sizeof *wm);
    wm->winPtr = winPtr;
    wm->estado = NormalState;
    wm->min_w = MIN_W;
    wm->min_h = MIN_H;
    int sw, sh;
    tela(&sw, &sh);
    wm->max_w = sw;
    wm->max_h = sh;
    wm->redim_x = wm->redim_y = 1;
    wm->alfa = 1.0;
    wm->w = wm->h = -1;
    winPtr->wmInfoPtr = (struct TkWmInfo *)wm;
    winPtr->flags |= TK_WIN_MANAGED | TK_TOP_HIERARCHY;
    /* a lista do display vai da janela de baixo para a de cima */
    TkDisplay *d = winPtr->dispPtr;
    TkWmInfo **pp = (TkWmInfo **)&d->firstWmPtr;
    while (*pp) pp = &(*pp)->prox;
    *pp = wm;
}
static void tira_da_lista(TkWmInfo *wm) {
    TkDisplay *d = wm->winPtr->dispPtr;
    for (TkWmInfo **pp = (TkWmInfo **)&d->firstWmPtr; *pp; pp = &(*pp)->prox)
        if (*pp == wm) {
            *pp = wm->prox;
            break;
        }
    if ((TkWmInfo *)d->foregroundWmPtr == wm) d->foregroundWmPtr = 0;
    wm->prox = 0;
}
static void geom_ocioso(ClientData cd);
static void extra_morre(TkWindow *w);
void TkWmDeadWindow(TkWindow *winPtr) {
    TkWmInfo *wm = wm_de(winPtr);
    if (!wm) return;
    extra_morre(winPtr);
    if (wm->geom_pendente) Tcl_CancelIdleCall(geom_ocioso, (ClientData)winPtr);
    tira_da_lista(wm);
    /* as janelas transitórias dela perdem o mestre */
    for (TkWmInfo *o = (TkWmInfo *)winPtr->dispPtr->firstWmPtr; o; o = o->prox)
        if (o->mestre == winPtr) o->mestre = 0;
    for (int i = 0; i < wm->n_protocolos; i++) free(wm->protocolos[i]);
    free(wm->protocolos);
    free(wm->titulo);
    free(wm->icone_nome);
    free(wm->classe_cmd);
    free(wm->menu);
    free(wm->cmap);
    free(wm);
    winPtr->wmInfoPtr = 0;
}
void TkWmSetClass(TkWindow *winPtr) {
    /* WM_CLASS: "nome\0Classe\0", como o Tk do X guarda */
    if (!winPtr->window || !winPtr->nameUid || !winPtr->classUid) return;
    size_t a = strlen(winPtr->nameUid), b = strlen(winPtr->classUid);
    char *v = malloc(a + b + 2);
    if (!v) return;
    memcpy(v, winPtr->nameUid, a + 1);
    memcpy(v + a + 1, winPtr->classUid, b + 1);
    XChangeProperty(winPtr->display, winPtr->window, Tk_InternAtom((Tk_Window)winPtr, "WM_CLASS"), XA_STRING, 8,
                    PropModeReplace, (unsigned char *)v, (int)(a + b + 2));
    free(v);
}

/* ================================================================ geometria */
static int largura_natural(TkWindow *w, TkWmInfo *wm) {
    if (wm->tem_tam && wm->w > 0) return wm->w;
    return w->reqWidth > 0 ? w->reqWidth : 1;
}
static int altura_natural(TkWindow *w, TkWmInfo *wm) {
    if (wm->tem_tam && wm->h > 0) return wm->h;
    return w->reqHeight > 0 ? w->reqHeight : 1;
}
/* com grade, wm->w/h guardam unidades da grade */
static void tamanho(TkWindow *w, TkWmInfo *wm, int *pw, int *ph) {
    int lw, lh;
    if (wm->grade && wm->tem_tam) {
        lw = w->reqWidth + (wm->w - wm->base_w) * wm->inc_w;
        lh = w->reqHeight + (wm->h - wm->base_h) * wm->inc_h;
    } else {
        lw = largura_natural(w, wm);
        lh = altura_natural(w, wm);
    }
    int minw = wm->min_w, minh = wm->min_h, maxw = wm->max_w, maxh = wm->max_h;
    if (wm->grade) {
        minw = w->reqWidth + (minw - wm->base_w) * wm->inc_w;
        minh = w->reqHeight + (minh - wm->base_h) * wm->inc_h;
        maxw = w->reqWidth + (maxw - wm->base_w) * wm->inc_w;
        maxh = w->reqHeight + (maxh - wm->base_h) * wm->inc_h;
    }
    if (!wm->redim_x) minw = maxw = lw;
    if (!wm->redim_y) minh = maxh = lh;
    if (lw < minw) lw = minw;
    if (lh < minh) lh = minh;
    if (maxw > 0 && lw > maxw) lw = maxw;
    if (maxh > 0 && lh > maxh) lh = maxh;
    if (lw < 1) lw = 1;
    if (lh < 1) lh = 1;
    *pw = lw;
    *ph = lh;
}
static int cascata;
static void aplica_geometria(TkWindow *w) {
    TkWmInfo *wm = wm_de(w);
    if (!wm || (w->flags & TK_ALREADY_DEAD)) return;
    wm->geom_pendente = 0;
    if (wm->container) {
        /* embutida: ocupa o contêiner todo */
        TkWindow *c = wm->container;
        Tk_MoveResizeWindow((Tk_Window)w, 0, 0, c->changes.width, c->changes.height);
        return;
    }
    int lw, lh;
    tamanho(w, wm, &lw, &lh);
    int x = w->changes.x, y = w->changes.y;
    if (wm->tem_pos) {
        int sw, sh;
        tela(&sw, &sh);
        x = wm->x;
        y = wm->y;
        /* posições negativas: a partir da borda direita/de baixo */
        if (wm->tem_pos & 2) x = sw - lw + wm->x;
        if (wm->tem_pos & 4) y = sh - lh + wm->y;
    } else if (!wm->ja_mapeada && !wm->override) {
        x = 22 * (cascata % 10);
        y = TOPO_Y + 22 * (cascata % 10);
    }
    if (x != w->changes.x || y != w->changes.y || lw != w->changes.width || lh != w->changes.height)
        Tk_MoveResizeWindow((Tk_Window)w, x, y, lw, lh);
}
static void geom_ocioso(ClientData cd) { aplica_geometria(TKW(cd)); }
void mos_tk13_wm_geometria(TkWindow *w) {
    TkWmInfo *wm = wm_de(w);
    if (!wm || wm->geom_pendente || (w->flags & TK_ALREADY_DEAD)) return;
    wm->geom_pendente = 1;
    Tcl_DoWhenIdle(geom_ocioso, (ClientData)w);
}
static const char *titulo_de(TkWindow *w, TkWmInfo *wm) { return wm->titulo ? wm->titulo : w->nameUid; }

/* ================================================================ mapear */
void TkWmMapWindow(TkWindow *winPtr) {
    TkWmInfo *wm = wm_de(winPtr);
    if (!wm) return;
    if (wm->estado == WithdrawnState) return;
    if (wm->geom_pendente) {
        Tcl_CancelIdleCall(geom_ocioso, (ClientData)winPtr);
        wm->geom_pendente = 0;
    }
    if (winPtr->window == None) Tk_MakeWindowExist((Tk_Window)winPtr);
    aplica_geometria(winPtr);
    if (!wm->ja_mapeada && !wm->tem_pos && !wm->override && !wm->container) cascata++;
    wm->ja_mapeada = 1;
    MacDrawable *md = winPtr->privatePtr;
    if (md && !md->nswin && !wm->container)
        mos_tk13_ns_cria(md, winPtr->changes.x, winPtr->changes.y, winPtr->changes.width, winPtr->changes.height,
                         titulo_de(winPtr, wm));
    if (wm->estado == IconicState) {
        /* iconificada: existe no Dock, mas para o Tk fica desmapeada */
        if (md && md->nswin) {
            mos_tk13_ns_mostra(md, 1);
            mos_tk13_ns_iconifica(md, 1);
        }
        return;
    }
    if (md && md->nswin) mos_tk13_ns_mostra(md, 1);
    mos_tk13_mapeia_topo(winPtr, 1);
}
void TkWmUnmapWindow(TkWindow *winPtr) {
    MacDrawable *md = winPtr->privatePtr;
    if (md && md->nswin) mos_tk13_ns_mostra(md, 0);
    mos_tk13_mapeia_topo(winPtr, 0);
}
void mos_tk13_topo_iconificado(TkWindow *topo, int sim) {
    TkWmInfo *wm = wm_de(topo);
    if (!wm) return;
    wm->estado = sim ? IconicState : NormalState;
    mos_tk13_mapeia_topo(topo, !sim);
}
void TkpWmSetState(TkWindow *winPtr, int state) {
    TkWmInfo *wm = wm_de(winPtr);
    if (!wm) return;
    MacDrawable *md = winPtr->privatePtr;
    int velho = wm->estado;
    wm->estado = state;
    switch (state) {
    case NormalState:
        if (velho == IconicState && md && md->nswin) {
            mos_tk13_ns_iconifica(md, 0);
            mos_tk13_mapeia_topo(winPtr, 1);
        } else
            Tk_MapWindow((Tk_Window)winPtr);
        break;
    case IconicState:
        if (!(winPtr->flags & TK_MAPPED) && !(md && md->nswin)) {
            TkWmMapWindow(winPtr);
        } else {
            if (md && md->nswin) mos_tk13_ns_iconifica(md, 1);
            mos_tk13_mapeia_topo(winPtr, 0);
        }
        break;
    case WithdrawnState:
        if (md && md->nswin) mos_tk13_ns_mostra(md, 0);
        mos_tk13_mapeia_topo(winPtr, 0);
        break;
    }
}

/* ================================================================ eventos do wm */
void TkGenWMConfigureEvent(Tk_Window tkwin, int x, int y, int width, int height, int flags) {
    TkWindow *w = TKW(tkwin);
    TkWmInfo *wm = wm_de(w);
    if (!(flags & TK_LOCATION_CHANGED)) {
        x = w->changes.x;
        y = w->changes.y;
    }
    if (!(flags & TK_SIZE_CHANGED)) {
        width = w->changes.width;
        height = w->changes.height;
    }
    if (wm && (flags & TK_SIZE_CHANGED)
        && (width != w->changes.width || height != w->changes.height)) {
        /* mudança feita pelo usuário: o tamanho fica como se fosse "wm geometry" */
        wm->tem_tam = 1;
        if (wm->grade && wm->inc_w > 0 && wm->inc_h > 0) {
            wm->w = wm->base_w + (width - w->reqWidth) / wm->inc_w;
            wm->h = wm->base_h + (height - w->reqHeight) / wm->inc_h;
        } else {
            wm->w = width;
            wm->h = height;
        }
    }
    if (wm && (flags & TK_LOCATION_CHANGED) && (x != w->changes.x || y != w->changes.y)) {
        wm->x = x;
        wm->y = y;
        wm->tem_pos = 1;
    }
    Tk_MoveResizeWindow(tkwin, x, y, width, height);
}
void mos_tk13_topo_moveu(TkWindow *topo, int x, int y, int w, int h) {
    TkGenWMConfigureEvent((Tk_Window)topo, x, y, w, h, TK_LOCATION_CHANGED | TK_SIZE_CHANGED);
}
static void manda_protocolo(TkWindow *w, const char *protocolo) {
    if (!w->window) Tk_MakeWindowExist((Tk_Window)w);
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xclient.type = ClientMessage;
    e.xclient.serial = LastKnownRequestProcessed(w->display);
    e.xclient.send_event = True;
    e.xclient.display = w->display;
    e.xclient.window = w->window;
    e.xclient.message_type = Tk_InternAtom((Tk_Window)w, "WM_PROTOCOLS");
    e.xclient.format = 32;
    e.xclient.data.l[0] = (long)Tk_InternAtom((Tk_Window)w, protocolo);
    e.xclient.data.l[1] = (long)mos_tk13_ms();
    Tk_QueueWindowEvent(&e, TCL_QUEUE_TAIL);
}
void TkGenWMDestroyEvent(Tk_Window tkwin) { manda_protocolo(TKW(tkwin), "WM_DELETE_WINDOW"); }
void mos_tk13_fecha_topo(TkWindow *topo) {
    if (topo && !(topo->flags & TK_ALREADY_DEAD)) TkGenWMDestroyEvent((Tk_Window)topo);
}
static const char *protocolo_de(TkWmInfo *wm, const char *nome) {
    for (int i = 0; i < wm->n_protocolos; i++)
        if (!strcmp(wm->protocolos[2 * i], nome)) return wm->protocolos[2 * i + 1];
    return 0;
}
void TkWmProtocolEventProc(TkWindow *winPtr, XEvent *eventPtr) {
    TkWmInfo *wm = wm_de(winPtr);
    if (!wm || eventPtr->xclient.message_type != Tk_InternAtom((Tk_Window)winPtr, "WM_PROTOCOLS")) return;
    const char *nome = Tk_GetAtomName((Tk_Window)winPtr, (Atom)eventPtr->xclient.data.l[0]);
    if (!nome) return;
    const char *script = protocolo_de(wm, nome);
    if (script) {
        Tcl_Interp *interp = winPtr->mainPtr->interp;
        Tcl_Preserve((ClientData)interp);
        char *copia = mos_tk13_strdup(script);
        int r = Tcl_EvalEx(interp, copia, -1, TCL_EVAL_GLOBAL);
        free(copia);
        if (r != TCL_OK) {
            Tcl_AddErrorInfo(interp, "\n    (command for \"");
            Tcl_AddErrorInfo(interp, nome);
            Tcl_AddErrorInfo(interp, "\" window manager protocol)");
            Tcl_BackgroundError(interp);
        }
        Tcl_Release((ClientData)interp);
    } else if (!strcmp(nome, "WM_DELETE_WINDOW")) {
        Tk_DestroyWindow((Tk_Window)winPtr);
    }
}
void TkSetWMName(TkWindow *winPtr, Tk_Uid titleUid) {
    TkWmInfo *wm = wm_de(winPtr);
    if (!wm) return;
    free(wm->titulo);
    wm->titulo = mos_tk13_strdup(titleUid ? titleUid : "");
    MacDrawable *md = winPtr->privatePtr;
    if (md && md->nswin) mos_tk13_ns_titulo(md, wm->titulo);
}
Window TkGetTransientMaster(TkWindow *winPtr) {
    TkWmInfo *wm = wm_de(winPtr);
    return wm && wm->mestre ? wm->mestre->window : None;
}

/* ================================================================ foco, empilhamento */
TkWindow *TkWmFocusToplevel(TkWindow *winPtr) {
    if (!(winPtr->flags & TK_TOP_LEVEL) || !wm_de(winPtr)) return 0;
    return winPtr;
}
void TkWmRestackToplevel(TkWindow *winPtr, int aboveBelow, TkWindow *otherPtr) {
    TkWmInfo *wm = wm_de(winPtr), *o = otherPtr ? wm_de(otherPtr) : 0;
    if (!wm) return;
    tira_da_lista(wm);
    TkWmInfo **pp = (TkWmInfo **)&winPtr->dispPtr->firstWmPtr;
    if (o) {
        while (*pp && *pp != o) pp = &(*pp)->prox;
        if (*pp && aboveBelow == Above) pp = &(*pp)->prox;
    } else if (aboveBelow == Above) {
        while (*pp) pp = &(*pp)->prox;
    }
    wm->prox = *pp;
    *pp = wm;
    MacDrawable *md = winPtr->privatePtr;
    if (md && md->nswin && aboveBelow == Above && (!o || !o->prox || o->prox == wm)) mos_tk13_ns_frente(md);
}
TkWindow **TkWmStackorderToplevel(TkWindow *parentPtr) {
    int n = 0;
    for (TkWmInfo *wm = (TkWmInfo *)parentPtr->dispPtr->firstWmPtr; wm; wm = wm->prox) n++;
    TkWindow **v = (TkWindow **)Tcl_Alloc((unsigned)(sizeof(TkWindow *) * (size_t)(n + 1)));
    int k = 0;
    for (TkWmInfo *wm = (TkWmInfo *)parentPtr->dispPtr->firstWmPtr; wm; wm = wm->prox) {
        TkWindow *t = wm->winPtr;
        if (t->mainPtr != parentPtr->mainPtr || !(t->flags & TK_MAPPED)) continue;
        /* a própria janela e as de topo descendentes dela */
        TkWindow *p = t;
        while (p && p != parentPtr) p = p->parentPtr;
        if (p) v[k++] = t;
    }
    v[k] = 0;
    return v;
}

/* ================================================================ colormaps */
void TkWmAddToColormapWindows(TkWindow *winPtr) {
    TkWindow *t = mos_tk13_topo_de(winPtr);
    TkWmInfo *wm = wm_de(t);
    if (!wm || t == winPtr) return;
    for (int i = 0; i < wm->n_cmap; i++)
        if (wm->cmap[i] == winPtr) return;
    wm->cmap = realloc(wm->cmap, sizeof(TkWindow *) * (size_t)(wm->n_cmap + 1));
    wm->cmap[wm->n_cmap++] = winPtr;
    winPtr->flags |= TK_WM_COLORMAP_WINDOW;
}
void TkWmRemoveFromColormapWindows(TkWindow *winPtr) {
    TkWindow *t = mos_tk13_topo_de(winPtr);
    TkWmInfo *wm = wm_de(t);
    winPtr->flags &= ~TK_WM_COLORMAP_WINDOW;
    if (!wm) return;
    for (int i = 0; i < wm->n_cmap; i++)
        if (wm->cmap[i] == winPtr) {
            memmove(wm->cmap + i, wm->cmap + i + 1, sizeof(TkWindow *) * (size_t)(wm->n_cmap - i - 1));
            wm->n_cmap--;
            return;
        }
}

/* ================================================================ grade, mover */
void Tk_SetGrid(Tk_Window tkwin, int reqWidth, int reqHeight, int gridWidth, int gridHeight) {
    TkWindow *t = mos_tk13_topo_de(TKW(tkwin));
    TkWmInfo *wm = wm_de(t);
    if (!wm || gridWidth <= 0 || gridHeight <= 0) return;
    if (wm->grade && wm->base_w == reqWidth && wm->base_h == reqHeight && wm->inc_w == gridWidth
        && wm->inc_h == gridHeight)
        return;
    if (!wm->grade) {
        /* um tamanho já pedido em pixels passa para unidades da grade */
        wm->tem_tam = 0;
    }
    wm->grade = 1;
    wm->base_w = reqWidth;
    wm->base_h = reqHeight;
    wm->inc_w = gridWidth;
    wm->inc_h = gridHeight;
    wm->grade_w = reqWidth;
    wm->grade_h = reqHeight;
    mos_tk13_wm_geometria(t);
}
void Tk_UnsetGrid(Tk_Window tkwin) {
    TkWindow *t = mos_tk13_topo_de(TKW(tkwin));
    TkWmInfo *wm = wm_de(t);
    if (!wm || !wm->grade) return;
    wm->grade = 0;
    wm->tem_tam = 0;
    wm->base_w = wm->base_h = wm->inc_w = wm->inc_h = 0;
    mos_tk13_wm_geometria(t);
}
void Tk_MoveToplevelWindow(Tk_Window tkwin, int x, int y) {
    TkWindow *w = TKW(tkwin);
    TkWmInfo *wm = wm_de(w);
    if (!(w->flags & TK_TOP_LEVEL) || !wm) Tcl_Panic("Tk_MoveToplevelWindow called with non-toplevel window");
    wm->x = x;
    wm->y = y;
    wm->tem_pos = 1;
    if (w->flags & TK_MAPPED) aplica_geometria(w);
    else mos_tk13_wm_geometria(w);
}

/* ================================================================ Tk_MaintainGeometry */
typedef struct mantida {
    Tk_Window escrava, mestre;
    int x, y, w, h;
    struct mantida *prox;
} mantida;
static mantida *mantidas;
static void mant_evento(ClientData cd, XEvent *e);
static void mant_aplica(mantida *m) {
    TkWindow *s = TKW(m->escrava), *pai = s->parentPtr;
    int x = m->x, y = m->y;
    for (TkWindow *p = TKW(m->mestre); p && p != pai; p = p->parentPtr) {
        x += p->changes.x + p->changes.border_width;
        y += p->changes.y + p->changes.border_width;
        if (p->flags & TK_TOP_LEVEL) break;
    }
    if (x != s->changes.x || y != s->changes.y || m->w != s->changes.width || m->h != s->changes.height)
        Tk_MoveResizeWindow(m->escrava, x, y, m->w, m->h);
    if (Tk_IsMapped(m->mestre)) Tk_MapWindow(m->escrava);
    else Tk_UnmapWindow(m->escrava);
}
static void mant_ganchos(mantida *m, int pos) {
    TkWindow *pai = TKW(m->escrava)->parentPtr;
    for (TkWindow *p = TKW(m->mestre); p && p != pai; p = p->parentPtr) {
        if (pos) Tk_CreateEventHandler((Tk_Window)p, StructureNotifyMask, mant_evento, (ClientData)m->mestre);
        else Tk_DeleteEventHandler((Tk_Window)p, StructureNotifyMask, mant_evento, (ClientData)m->mestre);
        if (p->flags & TK_TOP_LEVEL) break;
    }
}
static void mant_evento(ClientData cd, XEvent *e) {
    Tk_Window mestre = (Tk_Window)cd;
    if (e->type == DestroyNotify && (Window)e->xdestroywindow.window == Tk_WindowId(mestre)) {
        for (mantida *m = mantidas, *n; m; m = n) {
            n = m->prox;
            if (m->mestre == mestre) Tk_UnmaintainGeometry(m->escrava, mestre);
        }
        return;
    }
    if (e->type != ConfigureNotify && e->type != MapNotify && e->type != UnmapNotify) return;
    for (mantida *m = mantidas; m; m = m->prox)
        if (m->mestre == mestre) mant_aplica(m);
}
void Tk_MaintainGeometry(Tk_Window slave, Tk_Window master, int x, int y, int width, int height) {
    if (master == Tk_Parent(slave)) {
        Tk_MoveResizeWindow(slave, x, y, width, height);
        return;
    }
    mantida *m = 0;
    for (mantida *k = mantidas; k; k = k->prox)
        if (k->escrava == slave && k->mestre == master) m = k;
    if (!m) {
        m = mos_tk13_alloc(sizeof *m);
        m->escrava = slave;
        m->mestre = master;
        int ja = 0;
        for (mantida *k = mantidas; k; k = k->prox)
            if (k->mestre == master) ja = 1;
        m->prox = mantidas;
        mantidas = m;
        if (!ja) mant_ganchos(m, 1);
    }
    m->x = x;
    m->y = y;
    m->w = width;
    m->h = height;
    mant_aplica(m);
}
void Tk_UnmaintainGeometry(Tk_Window slave, Tk_Window master) {
    if (master == Tk_Parent(slave)) return;
    if (!(TKW(slave)->flags & TK_ALREADY_DEAD)) Tk_UnmapWindow(slave);
    for (mantida **pp = &mantidas; *pp; pp = &(*pp)->prox)
        if ((*pp)->escrava == slave && (*pp)->mestre == master) {
            mantida *m = *pp;
            *pp = m->prox;
            int resta = 0;
            for (mantida *k = mantidas; k; k = k->prox)
                if (k->mestre == master) resta = 1;
            if (!resta) mant_ganchos(m, 0);
            free(m);
            return;
        }
}

/* ================================================================ janelas embutidas */
typedef struct embutida {
    TkWindow *container, *dentro;
    struct embutida *prox;
} embutida;
static embutida *embutidas;
static Tk_MacOSXEmbedRegisterWinProc *emb_registra;
static Tk_MacOSXEmbedGetGrafPortProc *emb_porta;
static Tk_MacOSXEmbedMakeContainerExistProc *emb_existe;
static Tk_MacOSXEmbedGetClipProc *emb_recorte;
static Tk_MacOSXEmbedGetOffsetInParentProc *emb_deslocamento;
static embutida *emb_de_container(TkWindow *c) {
    for (embutida *e = embutidas; e; e = e->prox)
        if (e->container == c) return e;
    return 0;
}
static embutida *emb_de_dentro(TkWindow *d) {
    for (embutida *e = embutidas; e; e = e->prox)
        if (e->dentro == d) return e;
    return 0;
}
static void container_evento(ClientData cd, XEvent *ev) {
    TkWindow *c = TKW(cd);
    embutida *e = emb_de_container(c);
    if (!e) return;
    if (ev->type == DestroyNotify) {
        TkWindow *d = e->dentro;
        for (embutida **pp = &embutidas; *pp; pp = &(*pp)->prox)
            if (*pp == e) {
                *pp = e->prox;
                break;
            }
        free(e);
        if (d && !(d->flags & TK_ALREADY_DEAD)) Tk_DestroyWindow((Tk_Window)d);
        return;
    }
    if (ev->type == ConfigureNotify && e->dentro) {
        MacDrawable *cm = c->privatePtr, *dm = e->dentro->privatePtr;
        if (dm && cm) {
            dm->toplevel = cm->toplevel;
            dm->xOff = cm->xOff;
            dm->yOff = cm->yOff;
        }
        aplica_geometria(e->dentro);
    }
}
void TkpMakeContainer(Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    if (emb_de_container(w)) return;
    Tk_MakeWindowExist(tkwin);
    w->flags |= TK_CONTAINER;
    embutida *e = mos_tk13_alloc(sizeof *e);
    e->container = w;
    e->prox = embutidas;
    embutidas = e;
    Tk_CreateEventHandler(tkwin, StructureNotifyMask, container_evento, (ClientData)w);
    if (emb_existe) emb_existe(tkwin);
}
int TkpUseWindow(Tcl_Interp *interp, Tk_Window tkwin, const char *string) {
    TkWindow *w = TKW(tkwin);
    int id;
    if (Tcl_GetInt(interp, string, &id) != TCL_OK) return TCL_ERROR;
    /* os ids do Tk são ponteiros; o inteiro do Tcl traz os 32 bits de baixo */
    TkWindow *c = 0;
    for (embutida *e = embutidas; e; e = e->prox)
        if ((unsigned int)(uintptr_t)e->container->window == (unsigned int)id) c = e->container;
    embutida *e = c ? emb_de_container(c) : 0;
    if (!c || !(c->flags & TK_MAPPED) || !e || e->dentro) {
        if (emb_registra && emb_registra((long)id, tkwin)) {
            w->flags |= TK_EMBEDDED;
            return TCL_OK;
        }
        mos_tk13_erro(interp, "The window ID %s does not correspond to a valid Tk Window.", string);
        return TCL_ERROR;
    }
    e->dentro = w;
    w->flags |= TK_EMBEDDED;
    TkWmInfo *wm = wm_de(w);
    if (wm) wm->container = c;
    MacDrawable *md = w->privatePtr;
    if (!md) {
        Tk_MakeWindowExist(tkwin);
        md = w->privatePtr;
    }
    MacDrawable *cm = c->privatePtr;
    if (md && cm) {
        free(md->pix);
        md->pix = 0;
        md->toplevel = cm->toplevel;
        md->xOff = cm->xOff;
        md->yOff = cm->yOff;
    }
    return TCL_OK;
}
TkWindow *TkpGetOtherWindow(TkWindow *winPtr) {
    embutida *e = emb_de_container(winPtr);
    if (e) return e->dentro;
    e = emb_de_dentro(winPtr);
    return e ? e->container : 0;
}
MacDrawable *TkMacOSXContainerId(TkWindow *winPtr) {
    embutida *e = emb_de_dentro(winPtr);
    return e && e->container ? e->container->privatePtr : 0;
}
MacDrawable *TkMacOSXGetHostToplevel(TkWindow *winPtr) {
    TkWindow *t = mos_tk13_topo_de(winPtr);
    embutida *e;
    while (t && (t->flags & TK_EMBEDDED) && (e = emb_de_dentro(t)) && e->container) t = mos_tk13_topo_de(e->container);
    return t ? t->privatePtr : 0;
}
void Tk_MacOSXSetEmbedHandler(Tk_MacOSXEmbedRegisterWinProc *registerWinProcPtr,
                              Tk_MacOSXEmbedGetGrafPortProc *getPortProcPtr,
                              Tk_MacOSXEmbedMakeContainerExistProc *containerExistProcPtr,
                              Tk_MacOSXEmbedGetClipProc *getClipProc, Tk_MacOSXEmbedGetOffsetInParentProc *getOffsetProc) {
    emb_registra = registerWinProcPtr;
    emb_porta = getPortProcPtr;
    emb_existe = containerExistProcPtr;
    emb_recorte = getClipProc;
    emb_deslocamento = getOffsetProc;
}
int TkpTestembedCmd(ClientData clientData, Tcl_Interp *interp, int argc, const char **argv) {
    (void)clientData;
    int todas = argc > 1 && !strcmp(argv[1], "all");
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    for (embutida *e = embutidas; e; e = e->prox) {
        if (!todas && e->container && e->container->mainPtr != (Tk_MainWindow(interp) ? TKW(Tk_MainWindow(interp))->mainPtr : 0))
            continue;
        Tcl_DStringStartSublist(&ds);
        Tcl_DStringAppendElement(&ds, e->container ? e->container->pathName : "");
        Tcl_DStringAppendElement(&ds, e->dentro ? e->dentro->pathName : "");
        Tcl_DStringEndSublist(&ds);
    }
    Tcl_DStringResult(interp, &ds);
    return TCL_OK;
}
TkWindow *TkpGetWrapperWindow(TkWindow *winPtr) {
    /* no Mac a janela de topo não tem janela de embrulho separada: o NSWindow é dela mesma */
    return (winPtr->flags & TK_TOP_LEVEL) ? winPtr : 0;
}
int TkpIsWindowFloating(void *window) {
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr)
        for (TkWmInfo *wm = (TkWmInfo *)d->firstWmPtr; wm; wm = wm->prox) {
            MacDrawable *md = wm->winPtr->privatePtr;
            if (md && md->nswin == window) return wm->topo_sempre;
        }
    return 0;
}

/* ================================================================ camada Mac: portas, recorte, janelas */
void *TkMacOSXGetDrawablePort(Drawable drawable) {
    MacDrawable *md = mos_tk13_md(drawable);
    if (!md) return 0;
    if (md->winPtr && (md->winPtr->flags & TK_EMBEDDED) && emb_porta && !TkMacOSXContainerId(md->winPtr))
        return emb_porta((Tk_Window)md->winPtr);
    /* a "porta" de desenho é o buffer do topo (o contexto CG sobre ele é criado sob demanda) */
    return md->toplevel ? (void *)md->toplevel->pix : (void *)md->pix;
}
void *TkMacOSXGetRootControl(Drawable drawable) {
    MacDrawable *md = mos_tk13_md(drawable);
    return md && md->toplevel ? md->toplevel->nsview : 0;
}
Window TkMacOSXGetXWindow(void *macWinPtr) {
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr)
        for (TkWmInfo *wm = (TkWmInfo *)d->firstWmPtr; wm; wm = wm->prox) {
            MacDrawable *md = wm->winPtr->privatePtr;
            if (md && (md->nswin == macWinPtr || md->nsview == macWinPtr)) return wm->winPtr->window;
        }
    return None;
}
static TkWindow *topo_do_ns(void *ns) {
    Window w = TkMacOSXGetXWindow(ns);
    if (!w) return 0;
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr) {
        Tk_Window t = Tk_IdToWindow(d->display, w);
        if (t) return TKW(t);
    }
    return 0;
}
int TkMacOSXGrowToplevel(void *whichWindow, XPoint start) {
    /* o redimensionar pela borda é do AppKit; aqui só diz se a janela aceita */
    (void)start;
    TkWindow *t = topo_do_ns(whichWindow);
    return t ? TkMacOSXResizable(t) : 0;
}
int TkMacOSXResizable(TkWindow *winPtr) {
    TkWmInfo *wm = mos_tk13_wm(winPtr);
    return wm && (wm->redim_x || wm->redim_y);
}
int TkMacOSXZoomToplevel(void *whichWindow, short zoomPart) {
    /* zoomPart: inZoomIn = 7 (volta ao tamanho do usuário), inZoomOut = 8 (ocupa a tela) */
    TkWindow *t = topo_do_ns(whichWindow);
    TkWmInfo *wm = t ? wm_de(t) : 0;
    if (!wm || !TkMacOSXResizable(t)) return 0;
    int sw, sh;
    tela(&sw, &sh);
    if (zoomPart == 8) TkGenWMConfigureEvent((Tk_Window)t, 0, TOPO_Y, sw, sh - TOPO_Y, TK_LOCATION_CHANGED | TK_SIZE_CHANGED);
    else if (zoomPart == 7) {
        wm->tem_tam = 0;
        aplica_geometria(t);
    } else
        return 0;
    return 1;
}
void TkMacOSXWinBounds(TkWindow *winPtr, void *geometry) {
    /* Rect do QuickDraw: top, left, bottom, right (short) */
    short *r = geometry;
    if (!r) return;
    r[0] = (short)winPtr->changes.y;
    r[1] = (short)winPtr->changes.x;
    r[2] = (short)(winPtr->changes.y + winPtr->changes.height);
    r[3] = (short)(winPtr->changes.x + winPtr->changes.width);
}
void TkMacOSXWindowOffset(void *wRef, int *xOffset, int *yOffset) {
    /* deslocamento da área de conteúdo dentro do quadro do NSWindow: a barra de título */
    TkWindow *t = topo_do_ns(wRef);
    *xOffset = 0;
    *yOffset = t && !t->atts.override_redirect ? 22 : 0;
}
void TkMacOSXMakeRealWindowExist(TkWindow *winPtr) {
    TkWmInfo *wm = wm_de(winPtr);
    if (!wm) Tcl_Panic("TkMacOSXMakeRealWindowExist called incorrectly");
    if (winPtr->window == None) Tk_MakeWindowExist((Tk_Window)winPtr);
    MacDrawable *md = winPtr->privatePtr;
    if (md && !md->nswin && !(winPtr->flags & TK_EMBEDDED))
        mos_tk13_ns_cria(md, winPtr->changes.x, winPtr->changes.y, winPtr->changes.width, winPtr->changes.height,
                         titulo_de(winPtr, wm));
}
void TkMacOSXInvalidateWindow(MacDrawable *macWin, int flag) {
    /* flag TK_WINDOW_ONLY (0) ou TK_PARENT_WINDOW (1): pede o redesenho da área */
    if (!macWin || !macWin->winPtr) return;
    TkWindow *w = macWin->winPtr;
    if (flag && w->parentPtr && !(w->flags & TK_TOP_LEVEL)) w = w->parentPtr;
    if (w->flags & TK_MAPPED) mos_tk13_expose(w, 0, 0, w->changes.width, w->changes.height);
}
void TkMacOSXRegisterOffScreenWindow(Window window, void *portPtr) {
    /* um Pixmap usado como janela: o buffer dele passa a ser a "porta" */
    MacDrawable *md = mos_tk13_md((Drawable)window);
    if (md && portPtr && !md->pix) md->pix = portPtr;
}
void TkMacOSXUnregisterMacWindow(void *portPtr) {
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr)
        for (TkWmInfo *wm = (TkWmInfo *)d->firstWmPtr; wm; wm = wm->prox) {
            MacDrawable *md = wm->winPtr->privatePtr;
            if (md && (md->nswin == portPtr || md->nsview == portPtr)) mos_tk13_ns_destroi(md);
        }
}
/* recorte: a parte visível da janela, sem as filhas mapeadas nem as janelas de topo filhas */
TkRegion TkMacOSXVisableClipRgn(TkWindow *winPtr) {
    TkRegion r = TkCreateRegion();
    MacDrawable *md = winPtr->privatePtr;
    XRectangle vis;
    unsigned int *pix;
    int bw, bh, ox, oy;
    if (md && mos_tk13_md_buffer(md, &pix, &bw, &bh, &ox, &oy, &vis)) {
        XRectangle rr = {(short)(vis.x - ox), (short)(vis.y - oy), vis.width, vis.height};
        TkUnionRectWithRegion(&rr, r, r);
        for (TkWindow *c = winPtr->childList; c; c = c->nextPtr) {
            if ((c->flags & TK_TOP_LEVEL) || !(c->flags & TK_MAPPED)) continue;
            TkRegion cr = TkCreateRegion();
            XRectangle q = {(short)c->changes.x, (short)c->changes.y,
                            (unsigned short)(c->changes.width + 2 * c->changes.border_width),
                            (unsigned short)(c->changes.height + 2 * c->changes.border_width)};
            TkUnionRectWithRegion(&q, cr, cr);
            TkSubtractRegion(r, cr, r);
            TkDestroyRegion(cr);
        }
    }
    if (emb_recorte && (winPtr->flags & TK_EMBEDDED) && !TkMacOSXContainerId(winPtr)) emb_recorte((Tk_Window)winPtr, r);
    return r;
}
static void invalida_arvore(TkWindow *w) {
    MacDrawable *md = w->privatePtr;
    if (md && !(w->flags & TK_TOP_LEVEL)) mos_tk13_recalcula_offsets(w);
    for (TkWindow *c = w->childList; c; c = c->nextPtr)
        if (!(c->flags & TK_TOP_LEVEL)) invalida_arvore(c);
}
void TkMacOSXInvalClipRgns(Tk_Window tkwin) { invalida_arvore(TKW(tkwin)); }
void TkMacOSXUpdateClipRgn(TkWindow *winPtr) {
    if (winPtr->flags & TK_TOP_LEVEL) mos_tk13_recalcula_offsets(winPtr);
    else invalida_arvore(winPtr);
}
void TkMacOSXSetUpClippingRgn(Drawable drawable) {
    MacDrawable *md = mos_tk13_md(drawable);
    if (md && md->winPtr) TkMacOSXUpdateClipRgn(md->winPtr);
    if (md) mos_tk13_cg_solta(md->toplevel ? md->toplevel : md);
}
void TkMacOSXSetUpGraphicsPort(GC gc, void *destPort) {
    /* no Tk do Carbon escolhia a cor e o padrão da porta; aqui as primitivas leem o GC direto, e o contexto
     * CG de texto da porta é refeito no próximo uso */
    (void)gc;
    for (TkDisplay *d = mos_tk13_g.displays; d; d = d->nextPtr)
        for (TkWmInfo *wm = (TkWmInfo *)d->firstWmPtr; wm; wm = wm->prox) {
            MacDrawable *md = wm->winPtr->privatePtr;
            if (md && md->pix == destPort) mos_tk13_cg_solta(md);
        }
}
void TkMacOSXSetScrollbarGrow(TkWindow *winPtr, int flag) {
    /* flag: a barra de rolagem fica no canto da alça de redimensionar (deixa o espaço dela) */
    TkWindow *t = mos_tk13_topo_de(winPtr);
    TkWmInfo *wm = wm_de(t);
    if (!wm) return;
    if (flag) wm->barra_alca = winPtr;
    else if (wm->barra_alca == winPtr) wm->barra_alca = 0;
}

/* ================================================================ menus e Apple Events */
static Tcl_Interp *interp_eventos;
static int menubar_ativa;
static char *menubar_atual;
static unsigned char ids_menu[4096 / 8];
static int ajuda_itens;
void TkMacOSXInitAppleEvents(Tcl_Interp *interp) { interp_eventos = interp; }
static int chama_se_existe(Tcl_Interp *interp, const char *proc, const char *args) {
    Tcl_CmdInfo ci;
    if (!interp || !Tcl_GetCommandInfo(interp, proc, &ci)) return 0;
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    Tcl_DStringAppend(&ds, proc, -1);
    if (args) {
        Tcl_DStringAppend(&ds, " ", 1);
        Tcl_DStringAppend(&ds, args, -1);
    }
    int r = Tcl_EvalEx(interp, Tcl_DStringValue(&ds), -1, TCL_EVAL_GLOBAL);
    Tcl_DStringFree(&ds);
    if (r != TCL_OK) Tcl_BackgroundError(interp);
    return 1;
}
/* o evento de alto nível chega como NSAppleEventDescriptor: classe e id ('aevt' 'oapp', 'odoc', 'pdoc', 'quit',
 * 'rapp'; 'misc' 'dosc') */
typedef void *aoid;
void objc_msgSend(void);
void *sel_registerName(const char *n);
static unsigned int ae_u32(aoid o, const char *sel) {
    return ((unsigned int (*)(aoid, void *))objc_msgSend)(o, sel_registerName(sel));
}
static void ae_arquivos(aoid ev, Tcl_DString *ds) {
    /* keyDirectObject '----': lista de URLs de arquivo */
    aoid lista = ((aoid(*)(aoid, void *, unsigned int))objc_msgSend)(ev, sel_registerName("paramDescriptorForKeyword:"),
                                                                    0x2d2d2d2du);
    long n = lista ? ((long (*)(aoid, void *))objc_msgSend)(lista, sel_registerName("numberOfItems")) : 0;
    for (long i = 1; i <= n; i++) {
        aoid it = ((aoid(*)(aoid, void *, long))objc_msgSend)(lista, sel_registerName("descriptorAtIndex:"), i);
        aoid s = it ? ((aoid(*)(aoid, void *))objc_msgSend)(it, sel_registerName("stringValue")) : 0;
        const char *u = s ? ((const char *(*)(aoid, void *))objc_msgSend)(s, sel_registerName("UTF8String")) : 0;
        if (!u) continue;
        if (!strncmp(u, "file://", 7)) {
            u += 7;
            if (!strncmp(u, "localhost", 9)) u += 9;
        }
        /* %XX das URLs */
        char buf[1024];
        size_t k = 0;
        for (const char *p = u; *p && k + 1 < sizeof buf; p++) {
            if (p[0] == '%' && p[1] && p[2]) {
                char h[3] = {p[1], p[2], 0};
                buf[k++] = (char)strtol(h, 0, 16);
                p += 2;
            } else
                buf[k++] = *p;
        }
        buf[k] = 0;
        Tcl_DStringAppendElement(ds, buf);
    }
}
int TkMacOSXDoHLEvent(void *theEvent) {
    if (!theEvent || !interp_eventos) return 0;
    unsigned int cls = ae_u32(theEvent, "eventClass"), id = ae_u32(theEvent, "eventID");
    Tcl_Interp *interp = interp_eventos;
    if (cls == 0x61657674u) {                       /* 'aevt' */
        switch (id) {
        case 0x6f617070u: chama_se_existe(interp, "::tk::mac::OpenApplication", 0); return 1;   /* oapp */
        case 0x72617070u: chama_se_existe(interp, "::tk::mac::ReopenApplication", 0); return 1; /* rapp */
        case 0x70726566u: chama_se_existe(interp, "::tk::mac::ShowPreferences", 0); return 1;   /* pref */
        case 0x6f646f63u:                                                                        /* odoc */
        case 0x70646f63u: {                                                                      /* pdoc */
            Tcl_DString ds;
            Tcl_DStringInit(&ds);
            ae_arquivos(theEvent, &ds);
            chama_se_existe(interp, id == 0x6f646f63u ? "::tk::mac::OpenDocument" : "::tk::mac::PrintDocument",
                            Tcl_DStringValue(&ds));
            Tcl_DStringFree(&ds);
            return 1;
        }
        case 0x71756974u:                                                                        /* quit */
            if (!chama_se_existe(interp, "::tk::mac::Quit", 0)) Tcl_GlobalEval(interp, "exit");
            return 1;
        }
    } else if (cls == 0x6d697363u && id == 0x646f7363u) {   /* 'misc' 'dosc' */
        aoid d = ((aoid(*)(aoid, void *, unsigned int))objc_msgSend)(theEvent, sel_registerName("paramDescriptorForKeyword:"),
                                                                    0x2d2d2d2du);
        aoid s = d ? ((aoid(*)(aoid, void *))objc_msgSend)(d, sel_registerName("stringValue")) : 0;
        const char *u = s ? ((const char *(*)(aoid, void *))objc_msgSend)(s, sel_registerName("UTF8String")) : 0;
        if (u && Tcl_GlobalEval(interp, u) != TCL_OK) Tcl_BackgroundError(interp);
        return 1;
    }
    return 0;
}
void TkMacOSXInitMenus(Tcl_Interp *interp) {
    (void)interp;
    memset(ids_menu, 0, sizeof ids_menu);
    /* ids reservados pelo Tk do Mac: 256 = maçã, 257 = Arquivo, 258 = Editar */
    for (int i = 256; i <= 258; i++) ids_menu[i / 8] |= (unsigned char)(1 << (i % 8));
}
int TkMacOSXUseMenuID(short macID) {
    if (macID < 0 || macID >= 4096) return TCL_ERROR;
    if (ids_menu[macID / 8] & (1 << (macID % 8))) return TCL_ERROR;
    ids_menu[macID / 8] |= (unsigned char)(1 << (macID % 8));
    return TCL_OK;
}
void TkMacOSXClearMenubarActive(void) { menubar_ativa = 0; }
void TkMacOSXMenuClick(void) { menubar_ativa = 1; }
void TkMacOSXPreprocessMenu(void) {
    /* antes de abrir a barra de menus: o Tk roda o postcommand dos menus; aqui avisa o script */
    if (menubar_atual && interp_eventos) {
        Tcl_DString ds;
        Tcl_DStringInit(&ds);
        Tcl_DStringAppendElement(&ds, "event");
        Tcl_DStringAppendElement(&ds, "generate");
        Tcl_DStringAppendElement(&ds, menubar_atual);
        Tcl_DStringAppendElement(&ds, "<<MenuSelect>>");
        Tcl_CmdInfo ci;
        if (Tcl_GetCommandInfo(interp_eventos, menubar_atual, &ci)
            && Tcl_GlobalEval(interp_eventos, Tcl_DStringValue(&ds)) != TCL_OK)
            Tcl_ResetResult(interp_eventos);
        Tcl_DStringFree(&ds);
    }
    menubar_ativa = 1;
}
int TkMacOSXDispatchMenuEvent(int menuID, int index) {
    /* menu 256 (maçã) item 1 = "Sobre" */
    menubar_ativa = 0;
    if (menuID == 256 && index == 1) {
        if (!interp_eventos || !chama_se_existe(interp_eventos, "tkAboutDialog", 0)) TkAboutDlg();
        return TCL_OK;
    }
    if (!menubar_atual || !interp_eventos) return TCL_ERROR;
    char b[64];
    snprintf(b, sizeof b, "%d", index - 1);
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    Tcl_DStringAppendElement(&ds, menubar_atual);
    Tcl_DStringAppendElement(&ds, "invoke");
    Tcl_DStringAppendElement(&ds, b);
    Tcl_CmdInfo ci;
    int r = Tcl_GetCommandInfo(interp_eventos, menubar_atual, &ci)
                ? Tcl_GlobalEval(interp_eventos, Tcl_DStringValue(&ds))
                : TCL_ERROR;
    Tcl_DStringFree(&ds);
    if (r == TCL_ERROR) Tcl_BackgroundError(interp_eventos);
    return r;
}
void TkMacOSXHandleMenuSelect(short theMenu, unsigned short theItem, int optionKeyPressed) {
    (void)optionKeyPressed;
    if (theMenu == 0) {
        TkMacOSXClearMenubarActive();
        return;
    }
    TkMacOSXDispatchMenuEvent(theMenu, theItem);
}
void TkMacOSXHandleTearoffMenu(void) { menubar_ativa = 0; }
void TkMacOSXSetHelpMenuItemCount(void) {
    /* itens que o sistema põe no menu Ajuda: o campo de busca */
    ajuda_itens = 1;
}
void Tk_MacOSXTurnOffMenus(void) { mos_tk13_g.sem_menus = 1; }
int Tk_MacOSXIsAppInFront(void) { return mos_tk13_ns_frente_app(); }
void TkAboutDlg(void) { mos_tk13_ns_sobre(); }
void TkpSetMainMenubar(Tcl_Interp *interp, Tk_Window tkwin, char *menuName) {
    (void)interp; (void)tkwin;
    if (mos_tk13_g.sem_menus) return;
    free(menubar_atual);
    menubar_atual = menuName && *menuName ? mos_tk13_strdup(menuName) : 0;
}
void TkSetWindowMenuBar(Tcl_Interp *interp, Tk_Window tkwin, char *oldMenuName, char *menuName) {
    (void)oldMenuName;
    TkWindow *t = mos_tk13_topo_de(TKW(tkwin));
    TkWmInfo *wm = wm_de(t);
    if (!wm) return;
    free(wm->menu);
    wm->menu = menuName && *menuName ? mos_tk13_strdup(menuName) : 0;
    /* a barra de menus do Mac é a da janela de topo com o foco */
    TkWindow *f = t->dispPtr ? t->dispPtr->focusPtr : 0;
    if (!f || mos_tk13_topo_de(f) == t) TkpSetMainMenubar(interp, tkwin, wm->menu);
}
void TkInstallFrameMenu(Tk_Window tkwin) {
    TkWindow *w = TKW(tkwin);
    TkWmInfo *wm = mos_tk13_wm(w);
    if (wm && w->mainPtr) TkpSetMainMenubar(w->mainPtr->interp, tkwin, wm->menu);
}
void TkpMakeMenuWindow(Tk_Window tkwin, int transient) {
    /* menus suspensos: janela de topo sem moldura, acima das outras */
    TkWindow *w = TKW(tkwin);
    if (!transient) return;
    XSetWindowAttributes a;
    a.override_redirect = True;
    a.save_under = True;
    Tk_ChangeWindowAttributes(tkwin, CWOverrideRedirect | CWSaveUnder, &a);
    TkWmInfo *wm = wm_de(w);
    if (wm) {
        wm->override = 1;
        wm->topo_sempre = 1;
    }
}
void TkpMenuNotifyToplevelCreate(Tcl_Interp *interp1, char *menuName) {
    /* um toplevel novo com -menu: se ele está à frente, a barra é a dele */
    if (!menuName) return;
    for (TkMainInfo *m = mos_tk13_g.mains; m; m = m->nextPtr) {
        if (m->interp != interp1) continue;
        for (TkWmInfo *wm = (TkWmInfo *)m->winPtr->dispPtr->firstWmPtr; wm; wm = wm->prox)
            if (wm->menu && !strcmp(wm->menu, menuName)) {
                TkWindow *f = wm->winPtr->dispPtr->focusPtr;
                if (f && mos_tk13_topo_de(f) == wm->winPtr) TkpSetMainMenubar(interp1, (Tk_Window)wm->winPtr, wm->menu);
            }
    }
}
void TkpMenuThreadInit(void) {
    /* estado dos menus por thread: o desta thread começa vazio */
    menubar_ativa = 0;
    ajuda_itens = 0;
}
void TkpInitializeMenuBindings(Tcl_Interp *interp, Tk_BindingTable bindingTable) {
    /* no Mac o atalho do teclado para a barra de menus é do sistema; o Tk só liga o <<MenuSelect>> do "all" */
    Tk_CreateBinding(interp, bindingTable, (ClientData)Tk_GetUid("all"), "<<MenuSelect>>", "", 0);
}

/* ================================================================ diversos */
long Tk_GetUserInactiveTime(Display *dpy) {
    (void)dpy;
    if (!mos_tk13_g.ultimo_evento_ms) mos_tk13_g.ultimo_evento_ms = (long)mos_tk13_ms();
    long d = (long)mos_tk13_ms() - mos_tk13_g.ultimo_evento_ms;
    return d < 0 ? 0 : d;
}
void Tk_ResetUserInactiveTime(Display *dpy) {
    (void)dpy;
    mos_tk13_g.ultimo_evento_ms = (long)mos_tk13_ms();
}
void Tk_SetCaretPos(Tk_Window tkwin, int x, int y, int height) {
    int rx = 0, ry = 0;
    if (tkwin) Tk_GetRootCoords(tkwin, &rx, &ry);
    mos_tk13_g.caret_x = rx + x;
    mos_tk13_g.caret_y = ry + y;
    mos_tk13_g.caret_h = height;
}
void TkpDisplayWarning(const char *msg, const char *title) {
    Tcl_Channel c = Tcl_GetStdChannel(TCL_STDERR);
    if (!c) return;
    Tcl_WriteChars(c, title, -1);
    Tcl_WriteChars(c, ": ", 2);
    Tcl_WriteChars(c, msg, -1);
    Tcl_WriteChars(c, "\n", 1);
}
Tcl_Obj *TkpGetSystemDefault(Tk_Window tkwin, const char *dbName, const char *className) {
    /* o Tk do Mac 8.5 não tem padrões do sistema além do banco de opções */
    (void)tkwin; (void)dbName; (void)className;
    return 0;
}

/* ================================================================ comando "wm" */
static const char *const subcmds[] = {
    "aspect", "attributes", "client", "colormapwindows", "command", "deiconify", "focusmodel", "forget",
    "frame", "geometry", "grid", "group", "iconbitmap", "iconify", "iconmask", "iconname", "iconphoto",
    "iconposition", "iconwindow", "manage", "maxsize", "minsize", "overrideredirect", "positionfrom",
    "protocol", "resizable", "sizefrom", "stackorder", "state", "title", "transient", "withdraw", 0};
enum { W_ASPECT, W_ATTR, W_CLIENT, W_CMAPW, W_COMMAND, W_DEICON, W_FOCUSM, W_FORGET, W_FRAME, W_GEOM, W_GRID,
       W_GROUP, W_IBITMAP, W_ICONIFY, W_IMASK, W_INAME, W_IPHOTO, W_IPOS, W_IWIN, W_MANAGE, W_MAXS, W_MINS,
       W_OVERRIDE, W_POSFROM, W_PROTO, W_RESIZ, W_SIZEFROM, W_STACK, W_STATE, W_TITLE, W_TRANS, W_WITHDRAW };
typedef struct extra_wm {
    TkWindow *w;
    int aspecto[4], tem_aspecto;
    int focus_ativo, modificado, notifica, tela_cheia, transparente, zoom;
    char *titlepath, *cliente, *comando, *pos_de, *tam_de, *iconpos, *grupo;
    struct extra_wm *prox;
} extra_wm;
static extra_wm *extras;
static extra_wm *extra(TkWindow *w) {
    for (extra_wm *e = extras; e; e = e->prox)
        if (e->w == w) return e;
    extra_wm *e = mos_tk13_alloc(sizeof *e);
    e->w = w;
    e->pos_de = mos_tk13_strdup("user");
    e->prox = extras;
    extras = e;
    return e;
}
static void extra_morre(TkWindow *w) {
    for (extra_wm **pp = &extras; *pp; pp = &(*pp)->prox)
        if ((*pp)->w == w) {
            extra_wm *e = *pp;
            *pp = e->prox;
            free(e->titlepath);
            free(e->cliente);
            free(e->comando);
            free(e->pos_de);
            free(e->tam_de);
            free(e->iconpos);
            free(e->grupo);
            free(e);
            return;
        }
}
static void troca_str(char **dst, const char *v) {
    free(*dst);
    *dst = v && *v ? mos_tk13_strdup(v) : 0;
}
static int le_geometria(Tcl_Interp *interp, TkWindow *w, TkWmInfo *wm, const char *s) {
    const char *p = s;
    if (!*p) {
        wm->tem_tam = 0;
        wm->tem_pos = 0;
        wm->w = wm->h = -1;
        mos_tk13_wm_geometria(w);
        return TCL_OK;
    }
    if (*p == '=') p++;
    int lw = -1, lh = -1, x = 0, y = 0, tp = 0, tt = 0;
    char *f;
    if (*p >= '0' && *p <= '9') {
        lw = (int)strtol(p, &f, 10);
        if (*f != 'x') goto ruim;
        p = f + 1;
        if (!(*p >= '0' && *p <= '9')) goto ruim;
        lh = (int)strtol(p, &f, 10);
        p = f;
        tt = 1;
    }
    if (*p == '+' || *p == '-') {
        int negx = *p == '-';
        p++;
        if (*p == '-') {
            /* "+-10": coordenada negativa a partir da borda esquerda */
            x = -(int)strtol(p + 1, &f, 10);
            if (f == p + 1) goto ruim;
        } else {
            x = (int)strtol(p, &f, 10);
            if (f == p) goto ruim;
        }
        p = f;
        if (*p != '+' && *p != '-') goto ruim;
        int negy = *p == '-';
        p++;
        if (*p == '-') {
            y = -(int)strtol(p + 1, &f, 10);
            if (f == p + 1) goto ruim;
        } else {
            y = (int)strtol(p, &f, 10);
            if (f == p) goto ruim;
        }
        p = f;
        tp = 1 | (negx ? 2 : 0) | (negy ? 4 : 0);
        if (negx) x = -x;
        if (negy) y = -y;
    }
    if (*p) goto ruim;
    if (tt) {
        wm->w = lw;
        wm->h = lh;
        wm->tem_tam = 1;
    }
    if (tp) {
        wm->x = x;
        wm->y = y;
        wm->tem_pos = tp;
        troca_str(&extra(w)->pos_de, "user");
    }
    if (w->flags & TK_MAPPED) aplica_geometria(w);
    else mos_tk13_wm_geometria(w);
    return TCL_OK;
ruim:
    mos_tk13_erro(interp, "bad geometry specifier \"%s\"", s);
    return TCL_ERROR;
}
static Tcl_Obj *str_ou_vazio(const char *s) { return Tcl_NewStringObj(s ? s : "", -1); }
static int cmd_atributos(Tcl_Interp *interp, TkWindow *w, TkWmInfo *wm, int objc, Tcl_Obj *const objv[]) {
    static const char *const nomes[] = {"-alpha", "-fullscreen", "-modified", "-notify", "-titlepath", "-topmost",
                                        "-transparent", 0};
    extra_wm *x = extra(w);
    char b[TCL_DOUBLE_SPACE];
    if (objc == 3) {
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        for (int i = 0; nomes[i]; i++) {
            Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(nomes[i], -1));
            switch (i) {
            case 0: Tcl_PrintDouble(0, wm->alfa, b); Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(b, -1)); break;
            case 1: Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(x->tela_cheia)); break;
            case 2: Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(x->modificado)); break;
            case 3: Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(x->notifica)); break;
            case 4: Tcl_ListObjAppendElement(0, l, str_ou_vazio(x->titlepath)); break;
            case 5: Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(wm->topo_sempre)); break;
            case 6: Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(x->transparente)); break;
            }
        }
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    for (int i = 3; i < objc; i += 2) {
        int k;
        const char *a = Tcl_GetString(objv[i]);
        size_t n = strlen(a);
        k = -1;
        for (int j = 0; nomes[j]; j++)
            if (n > 1 && !strncmp(nomes[j], a, n)) {
                if (k >= 0) {
                    k = -2;
                    break;
                }
                k = j;
            }
        if (k < 0) {
            mos_tk13_erro(interp, "bad attribute \"%s\": must be -alpha, -fullscreen, -modified, -notify, -titlepath, "
                                  "-topmost, or -transparent", a);
            return TCL_ERROR;
        }
        if (i + 1 >= objc) {
            if (objc != 4) {
                mos_tk13_erro(interp, "wrong # args: should be \"wm attributes window ?-attribute ?value ...??\"");
                return TCL_ERROR;
            }
            switch (k) {
            case 0: Tcl_PrintDouble(0, wm->alfa, b); Tcl_SetObjResult(interp, Tcl_NewStringObj(b, -1)); break;
            case 1: Tcl_SetObjResult(interp, Tcl_NewIntObj(x->tela_cheia)); break;
            case 2: Tcl_SetObjResult(interp, Tcl_NewIntObj(x->modificado)); break;
            case 3: Tcl_SetObjResult(interp, Tcl_NewIntObj(x->notifica)); break;
            case 4: Tcl_SetObjResult(interp, str_ou_vazio(x->titlepath)); break;
            case 5: Tcl_SetObjResult(interp, Tcl_NewIntObj(wm->topo_sempre)); break;
            case 6: Tcl_SetObjResult(interp, Tcl_NewIntObj(x->transparente)); break;
            }
            return TCL_OK;
        }
        Tcl_Obj *v = objv[i + 1];
        int bv;
        double d;
        switch (k) {
        case 0:
            if (Tcl_GetDoubleFromObj(interp, v, &d) != TCL_OK) return TCL_ERROR;
            wm->alfa = d < 0 ? 0 : d > 1 ? 1 : d;
            break;
        case 4: troca_str(&x->titlepath, Tcl_GetString(v)); break;
        default:
            if (Tcl_GetBooleanFromObj(interp, v, &bv) != TCL_OK) return TCL_ERROR;
            if (k == 1) {
                x->tela_cheia = bv;
                int sw, sh;
                tela(&sw, &sh);
                if (bv) TkGenWMConfigureEvent((Tk_Window)w, 0, 0, sw, sh, TK_LOCATION_CHANGED | TK_SIZE_CHANGED);
                else {
                    wm->tem_tam = 0;
                    mos_tk13_wm_geometria(w);
                }
            } else if (k == 2) x->modificado = bv;
            else if (k == 3) {
                x->notifica = bv;
                if (bv) mos_tk13_ns_beep();
            } else if (k == 5) wm->topo_sempre = bv;
            else x->transparente = bv;
        }
    }
    MacDrawable *md = w->privatePtr;
    if (md && md->nswin) mos_tk13_ns_atributos(md, x->transparente ? (wm->alfa < 1 ? wm->alfa : 1) : wm->alfa, wm->topo_sempre);
    return TCL_OK;
}
static int dois_ints(Tcl_Interp *interp, Tcl_Obj *const objv[], int *a, int *b) {
    if (Tcl_GetIntFromObj(interp, objv[0], a) != TCL_OK || Tcl_GetIntFromObj(interp, objv[1], b) != TCL_OK)
        return TCL_ERROR;
    return TCL_OK;
}
static Tcl_Obj *par(int a, int b) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(a));
    Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(b));
    return l;
}
static int erro_args(Tcl_Interp *interp, Tcl_Obj *const objv[], const char *uso) {
    Tcl_WrongNumArgs(interp, 2, objv, uso);
    return TCL_ERROR;
}
int mos_tk13_cmd_wm(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window principal = (Tk_Window)cd;
    if (objc < 2) {
    uso:
        Tcl_WrongNumArgs(interp, 1, objv, "option window ?arg ...?");
        return TCL_ERROR;
    }
    int idx;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subcmds, "option", 0, &idx) != TCL_OK) return TCL_ERROR;
    if (objc < 3) goto uso;
    Tk_Window tkwin = Tk_NameToWindow(interp, Tcl_GetString(objv[2]), principal);
    if (!tkwin) return TCL_ERROR;
    TkWindow *w = TKW(tkwin);
    if (idx == W_MANAGE || idx == W_FORGET) {
        mos_tk13_erro(interp, "wm %s is not yet supported", subcmds[idx]);
        return TCL_ERROR;
    }
    TkWmInfo *wm = wm_de(w);
    if (!(w->flags & TK_TOP_LEVEL) || !wm) {
        mos_tk13_erro(interp, "window \"%s\" isn't a top-level window", w->pathName);
        return TCL_ERROR;
    }
    extra_wm *x = extra(w);
    switch (idx) {
    case W_ASPECT:
        if (objc != 3 && objc != 7) return erro_args(interp, objv, "window ?minNumer minDenom maxNumer maxDenom?");
        if (objc == 3) {
            if (x->tem_aspecto) {
                Tcl_Obj *l = Tcl_NewListObj(0, 0);
                for (int i = 0; i < 4; i++) Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(x->aspecto[i]));
                Tcl_SetObjResult(interp, l);
            }
            return TCL_OK;
        }
        if (!*Tcl_GetString(objv[3])) {
            x->tem_aspecto = 0;
            return TCL_OK;
        }
        for (int i = 0; i < 4; i++) {
            if (Tcl_GetIntFromObj(interp, objv[3 + i], &x->aspecto[i]) != TCL_OK) return TCL_ERROR;
            if (x->aspecto[i] <= 0) {
                mos_tk13_erro(interp, "aspect number can't be <= 0");
                return TCL_ERROR;
            }
        }
        x->tem_aspecto = 1;
        return TCL_OK;
    case W_ATTR: return cmd_atributos(interp, w, wm, objc, objv);
    case W_CLIENT:
    case W_COMMAND:
    case W_GROUP: {
        char **alvo = idx == W_CLIENT ? &x->cliente : idx == W_COMMAND ? &x->comando : &x->grupo;
        if (objc > 4) return erro_args(interp, objv, idx == W_GROUP ? "window ?pathName?" : idx == W_CLIENT ? "window ?name?" : "window ?value?");
        if (objc == 3) {
            Tcl_SetObjResult(interp, str_ou_vazio(*alvo));
            return TCL_OK;
        }
        if (idx == W_GROUP && *Tcl_GetString(objv[3]) && !Tk_NameToWindow(interp, Tcl_GetString(objv[3]), tkwin))
            return TCL_ERROR;
        if (idx == W_COMMAND && *Tcl_GetString(objv[3])) {
            int n;
            const char **v;
            if (Tcl_SplitList(interp, Tcl_GetString(objv[3]), &n, &v) != TCL_OK) return TCL_ERROR;
            Tcl_Free((char *)v);
        }
        troca_str(alvo, Tcl_GetString(objv[3]));
        return TCL_OK;
    }
    case W_CMAPW: {
        if (objc > 4) return erro_args(interp, objv, "window ?windowList?");
        if (objc == 3) {
            Tcl_Obj *l = Tcl_NewListObj(0, 0);
            for (int i = 0; i < wm->n_cmap; i++)
                Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(wm->cmap[i]->pathName, -1));
            Tcl_SetObjResult(interp, l);
            return TCL_OK;
        }
        int n;
        Tcl_Obj **v;
        if (Tcl_ListObjGetElements(interp, objv[3], &n, &v) != TCL_OK) return TCL_ERROR;
        TkWindow **nova = mos_tk13_alloc(sizeof(TkWindow *) * (size_t)(n + 1));
        for (int i = 0; i < n; i++) {
            Tk_Window c = Tk_NameToWindow(interp, Tcl_GetString(v[i]), tkwin);
            if (!c) {
                free(nova);
                return TCL_ERROR;
            }
            nova[i] = TKW(c);
            nova[i]->flags |= TK_WM_COLORMAP_WINDOW;
        }
        free(wm->cmap);
        wm->cmap = nova;
        wm->n_cmap = n;
        return TCL_OK;
    }
    case W_DEICON:
        if (objc != 3) return erro_args(interp, objv, "window");
        x->zoom = 0;
        TkpWmSetState(w, NormalState);
        if (w->flags & TK_MAPPED) {
            MacDrawable *md = w->privatePtr;
            if (md && md->nswin) mos_tk13_ns_frente(md);
        }
        return TCL_OK;
    case W_FOCUSM: {
        if (objc > 4) return erro_args(interp, objv, "window ?active|passive?");
        if (objc == 3) {
            Tcl_SetObjResult(interp, Tcl_NewStringObj(x->focus_ativo ? "active" : "passive", -1));
            return TCL_OK;
        }
        static const char *const fm[] = {"active", "passive", 0};
        int k;
        if (Tcl_GetIndexFromObj(interp, objv[3], (const char **)fm, "argument", 0, &k) != TCL_OK) return TCL_ERROR;
        x->focus_ativo = k == 0;
        return TCL_OK;
    }
    case W_FRAME: {
        if (objc != 3) return erro_args(interp, objv, "window");
        char b[32];
        Tk_MakeWindowExist(tkwin);
        MacDrawable *md = w->privatePtr;
        void *id = md && md->nswin ? md->nswin : (void *)(uintptr_t)w->window;
        snprintf(b, sizeof b, "0x%x", (unsigned int)(uintptr_t)id);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(b, -1));
        return TCL_OK;
    }
    case W_GEOM: {
        if (objc > 4) return erro_args(interp, objv, "window ?newGeometry?");
        if (objc == 3) {
            char b[96];
            int lw = w->changes.width, lh = w->changes.height;
            /* antes de mapear, o "wm geometry" já mostra a posição pedida; o "winfo x" continua 0 (medido) */
            int gx = w->changes.x, gy = w->changes.y;
            if (!(w->flags & TK_MAPPED) && wm->tem_pos) {
                gx = wm->x;
                gy = wm->y;
            }
            if (wm->grade && wm->inc_w > 0 && wm->inc_h > 0) {
                lw = wm->base_w + (lw - w->reqWidth) / wm->inc_w;
                lh = wm->base_h + (lh - w->reqHeight) / wm->inc_h;
            }
            snprintf(b, sizeof b, "%dx%d%c%d%c%d", lw, lh, gx < 0 ? '-' : '+', gx < 0 ? -gx : gx, gy < 0 ? '-' : '+',
                     gy < 0 ? -gy : gy);
            Tcl_SetObjResult(interp, Tcl_NewStringObj(b, -1));
            return TCL_OK;
        }
        return le_geometria(interp, w, wm, Tcl_GetString(objv[3]));
    }
    case W_GRID: {
        if (objc != 3 && objc != 7) return erro_args(interp, objv, "window ?baseWidth baseHeight widthInc heightInc?");
        if (objc == 3) {
            if (wm->grade) {
                Tcl_Obj *l = Tcl_NewListObj(0, 0);
                int v[4] = {wm->base_w, wm->base_h, wm->inc_w, wm->inc_h};
                for (int i = 0; i < 4; i++) Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(v[i]));
                Tcl_SetObjResult(interp, l);
            }
            return TCL_OK;
        }
        if (!*Tcl_GetString(objv[3])) {
            Tk_UnsetGrid(tkwin);
            return TCL_OK;
        }
        int v[4];
        for (int i = 0; i < 4; i++)
            if (Tcl_GetIntFromObj(interp, objv[3 + i], &v[i]) != TCL_OK) return TCL_ERROR;
        if (v[0] < 0 || v[1] < 0) {
            mos_tk13_erro(interp, v[0] < 0 ? "baseWidth can't be < 0" : "baseHeight can't be < 0");
            return TCL_ERROR;
        }
        if (v[2] <= 0 || v[3] <= 0) {
            mos_tk13_erro(interp, v[2] <= 0 ? "widthInc can't be <= 0" : "heightInc can't be <= 0");
            return TCL_ERROR;
        }
        Tk_SetGrid(tkwin, v[0], v[1], v[2], v[3]);
        return TCL_OK;
    }
    case W_IBITMAP:
    case W_IMASK:
    case W_IWIN:
    case W_IPHOTO:
        /* no Mac o ícone é o do aplicativo: o Tk só aceita e guarda o valor (iconbitmap valida o nome) */
        if (objc > 5) return erro_args(interp, objv, "window ?bitmap?");
        if (objc >= 4 && idx == W_IBITMAP && *Tcl_GetString(objv[objc - 1])) {
            Pixmap p = Tk_GetBitmap(interp, tkwin, Tcl_GetString(objv[objc - 1]));
            if (p == None) return TCL_ERROR;
            Tk_FreeBitmap(Tk_Display(tkwin), p);
        }
        if (objc >= 4 && idx == W_IWIN && *Tcl_GetString(objv[3])
            && !Tk_NameToWindow(interp, Tcl_GetString(objv[3]), tkwin))
            return TCL_ERROR;
        return TCL_OK;
    case W_ICONIFY:
        if (objc != 3) return erro_args(interp, objv, "window");
        if (wm->mestre) {
            mos_tk13_erro(interp, "can't iconify \"%s\": it is a transient", w->pathName);
            return TCL_ERROR;
        }
        if (wm->override) {
            mos_tk13_erro(interp, "can't iconify \"%s\": override-redirect flag is set", w->pathName);
            return TCL_ERROR;
        }
        TkpWmSetState(w, IconicState);
        return TCL_OK;
    case W_INAME:
        if (objc > 4) return erro_args(interp, objv, "window ?newName?");
        if (objc == 3) Tcl_SetObjResult(interp, str_ou_vazio(wm->icone_nome));
        else troca_str(&wm->icone_nome, Tcl_GetString(objv[3]));
        return TCL_OK;
    case W_IPOS:
        if (objc != 3 && objc != 5) return erro_args(interp, objv, "window ?x y?");
        if (objc == 3) Tcl_SetObjResult(interp, str_ou_vazio(x->iconpos));
        else if (!*Tcl_GetString(objv[3])) troca_str(&x->iconpos, 0);
        else {
            int a, b;
            if (dois_ints(interp, objv + 3, &a, &b) != TCL_OK) return TCL_ERROR;
            char s[48];
            snprintf(s, sizeof s, "%d %d", a, b);
            troca_str(&x->iconpos, s);
        }
        return TCL_OK;
    case W_MAXS:
    case W_MINS: {
        if (objc != 3 && objc != 5) return erro_args(interp, objv, "window ?width height?");
        int *a = idx == W_MAXS ? &wm->max_w : &wm->min_w, *b = idx == W_MAXS ? &wm->max_h : &wm->min_h;
        if (objc == 3) {
            /* o Aqua não deixa o mínimo abaixo de 72x15 (medido: "wm minsize .t 50 60" lê "72 60") */
            if (idx == W_MINS) Tcl_SetObjResult(interp, par(*a < 72 ? 72 : *a, *b < 15 ? 15 : *b));
            else Tcl_SetObjResult(interp, par(*a, *b));
            return TCL_OK;
        }
        int va, vb;
        if (dois_ints(interp, objv + 3, &va, &vb) != TCL_OK) return TCL_ERROR;
        *a = va;
        *b = vb;
        mos_tk13_wm_geometria(w);
        return TCL_OK;
    }
    case W_OVERRIDE: {
        if (objc > 4) return erro_args(interp, objv, "window ?boolean?");
        if (objc == 3) {
            Tcl_SetObjResult(interp, Tcl_NewBooleanObj(wm->override));
            return TCL_OK;
        }
        int bv;
        if (Tcl_GetBooleanFromObj(interp, objv[3], &bv) != TCL_OK) return TCL_ERROR;
        wm->override = bv;
        XSetWindowAttributes at;
        at.override_redirect = bv ? True : False;
        Tk_ChangeWindowAttributes(tkwin, CWOverrideRedirect, &at);
        /* a moldura do NSWindow é escolhida ao criar: refaz a janela nativa */
        MacDrawable *md = w->privatePtr;
        if (md && md->nswin) {
            int mapeada = (w->flags & TK_MAPPED) != 0;
            mos_tk13_ns_destroi(md);
            mos_tk13_ns_cria(md, w->changes.x, w->changes.y, w->changes.width, w->changes.height, titulo_de(w, wm));
            if (mapeada) mos_tk13_ns_mostra(md, 1);
        }
        return TCL_OK;
    }
    case W_POSFROM:
    case W_SIZEFROM: {
        if (objc > 4) return erro_args(interp, objv, "window ?user/program?");
        char **alvo = idx == W_POSFROM ? &x->pos_de : &x->tam_de;
        if (objc == 3) {
            Tcl_SetObjResult(interp, str_ou_vazio(*alvo));
            return TCL_OK;
        }
        const char *v = Tcl_GetString(objv[3]);
        size_t n = strlen(v);
        if (!n) troca_str(alvo, 0);
        else if (!strncmp(v, "user", n)) troca_str(alvo, "user");
        else if (!strncmp(v, "program", n)) troca_str(alvo, "program");
        else {
            mos_tk13_erro(interp, "bad argument \"%s\": must be program or user", v);
            return TCL_ERROR;
        }
        return TCL_OK;
    }
    case W_PROTO: {
        if (objc > 5) return erro_args(interp, objv, "window ?name? ?command?");
        if (objc == 3) {
            Tcl_Obj *l = Tcl_NewListObj(0, 0);
            for (int i = 0; i < wm->n_protocolos; i++)
                Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(wm->protocolos[2 * i], -1));
            Tcl_SetObjResult(interp, l);
            return TCL_OK;
        }
        const char *nome = Tcl_GetString(objv[3]);
        if (objc == 4) {
            const char *s = protocolo_de(wm, nome);
            if (s) Tcl_SetObjResult(interp, Tcl_NewStringObj(s, -1));
            return TCL_OK;
        }
        for (int i = 0; i < wm->n_protocolos; i++)
            if (!strcmp(wm->protocolos[2 * i], nome)) {
                free(wm->protocolos[2 * i]);
                free(wm->protocolos[2 * i + 1]);
                memmove(wm->protocolos + 2 * i, wm->protocolos + 2 * i + 2,
                        sizeof(char *) * (size_t)(2 * (wm->n_protocolos - i - 1)));
                wm->n_protocolos--;
                break;
            }
        const char *s = Tcl_GetString(objv[4]);
        if (*s) {
            wm->protocolos = realloc(wm->protocolos, sizeof(char *) * (size_t)(2 * (wm->n_protocolos + 1)));
            /* o mais novo fica primeiro na lista, como no Tk */
            memmove(wm->protocolos + 2, wm->protocolos, sizeof(char *) * (size_t)(2 * wm->n_protocolos));
            wm->protocolos[0] = mos_tk13_strdup(nome);
            wm->protocolos[1] = mos_tk13_strdup(s);
            wm->n_protocolos++;
        }
        return TCL_OK;
    }
    case W_RESIZ: {
        if (objc != 3 && objc != 5) return erro_args(interp, objv, "window ?width height?");
        if (objc == 3) {
            /* antes da janela nativa existir o Aqua informa "1 1" (medido); o pedido vale quando ela nasce */
            if (!wm->ja_mapeada) Tcl_SetObjResult(interp, par(1, 1));
            else Tcl_SetObjResult(interp, par(wm->redim_x, wm->redim_y));
            return TCL_OK;
        }
        int a, b;
        if (Tcl_GetBooleanFromObj(interp, objv[3], &a) != TCL_OK || Tcl_GetBooleanFromObj(interp, objv[4], &b) != TCL_OK)
            return TCL_ERROR;
        wm->redim_x = a;
        wm->redim_y = b;
        mos_tk13_wm_geometria(w);
        return TCL_OK;
    }
    case W_STACK: {
        if (objc != 3 && objc != 5) return erro_args(interp, objv, "window ?isabove|isbelow window?");
        TkWindow **v = TkWmStackorderToplevel(w);
        if (objc == 3) {
            Tcl_Obj *l = Tcl_NewListObj(0, 0);
            for (int i = 0; v[i]; i++) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(v[i]->pathName, -1));
            Tcl_Free((char *)v);
            Tcl_SetObjResult(interp, l);
            return TCL_OK;
        }
        Tcl_Free((char *)v);
        Tk_Window o = Tk_NameToWindow(interp, Tcl_GetString(objv[4]), tkwin);
        if (!o) return TCL_ERROR;
        if (!(TKW(o)->flags & TK_TOP_LEVEL)) {
            mos_tk13_erro(interp, "window \"%s\" isn't a top-level window", TKW(o)->pathName);
            return TCL_ERROR;
        }
        if (!(w->flags & TK_MAPPED)) {
            mos_tk13_erro(interp, "window \"%s\" isn't mapped", w->pathName);
            return TCL_ERROR;
        }
        if (!(TKW(o)->flags & TK_MAPPED)) {
            mos_tk13_erro(interp, "window \"%s\" isn't mapped", TKW(o)->pathName);
            return TCL_ERROR;
        }
        static const char *const ops[] = {"isabove", "isbelow", 0};
        int k;
        if (Tcl_GetIndexFromObj(interp, objv[3], (const char **)ops, "argument", 0, &k) != TCL_OK) return TCL_ERROR;
        int pw = -1, po = -1, i = 0;
        for (TkWmInfo *q = (TkWmInfo *)w->dispPtr->firstWmPtr; q; q = q->prox, i++) {
            if (q == wm) pw = i;
            if (q == wm_de(TKW(o))) po = i;
        }
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(k == 0 ? pw > po : pw < po));
        return TCL_OK;
    }
    case W_STATE: {
        if (objc > 4) return erro_args(interp, objv, "window ?state?");
        if (objc == 3) {
            const char *s = x->zoom && wm->estado == NormalState && (w->flags & TK_MAPPED) ? "zoomed"
                            : wm->estado == IconicState         ? "iconic"
                            : wm->estado == WithdrawnState      ? "withdrawn"
                                                                : "normal";
            Tcl_SetObjResult(interp, Tcl_NewStringObj(s, -1));
            return TCL_OK;
        }
        static const char *const est[] = {"normal", "iconic", "withdrawn", "zoomed", 0};
        int k;
        if (Tcl_GetIndexFromObj(interp, objv[3], (const char **)est, "argument", 0, &k) != TCL_OK) return TCL_ERROR;
        if (k == 1 && (wm->mestre || wm->override)) {
            mos_tk13_erro(interp, wm->mestre ? "can't iconify \"%s\": it is a transient"
                                             : "can't iconify \"%s\": override-redirect flag is set", w->pathName);
            return TCL_ERROR;
        }
        int era_retirada = wm->estado == WithdrawnState;
        x->zoom = 0;
        if (k == 0) TkpWmSetState(w, NormalState);
        else if (k == 1) TkpWmSetState(w, IconicState);
        else if (k == 2) TkpWmSetState(w, WithdrawnState);
        else {
            TkpWmSetState(w, NormalState);
            int sw, sh;
            tela(&sw, &sh);
            /* janela retirada volta como "normal", sem zoom (medido) */
            if (!era_retirada && TkMacOSXResizable(w)) {
                TkGenWMConfigureEvent(tkwin, 0, TOPO_Y, sw, sh - TOPO_Y, TK_LOCATION_CHANGED | TK_SIZE_CHANGED);
                x->zoom = 1;
            }
        }
        return TCL_OK;
    }
    case W_TITLE:
        if (objc > 4) return erro_args(interp, objv, "window ?newTitle?");
        if (objc == 3) Tcl_SetObjResult(interp, Tcl_NewStringObj(titulo_de(w, wm), -1));
        else TkSetWMName(w, Tk_GetUid(Tcl_GetString(objv[3])));
        return TCL_OK;
    case W_TRANS: {
        if (objc > 4) return erro_args(interp, objv, "window ?master?");
        if (objc == 3) {
            if (wm->mestre) Tcl_SetObjResult(interp, Tcl_NewStringObj(wm->mestre->pathName, -1));
            return TCL_OK;
        }
        const char *m = Tcl_GetString(objv[3]);
        if (!*m) {
            wm->mestre = 0;
            return TCL_OK;
        }
        Tk_Window mt = Tk_NameToWindow(interp, m, tkwin);
        if (!mt) return TCL_ERROR;
        TkWindow *mw = TKW(mt);
        while (mw && !(mw->flags & TK_TOP_LEVEL)) mw = mw->parentPtr;
        if (mw == w) {
            mos_tk13_erro(interp, "can't make \"%s\" its own master", w->pathName);
            return TCL_ERROR;
        }
        if (wm->estado == IconicState) {
            mos_tk13_erro(interp, "can't make \"%s\" a transient: it is an icon", w->pathName);
            return TCL_ERROR;
        }
        wm->mestre = mw;
        return TCL_OK;
    }
    case W_WITHDRAW:
        if (objc != 3) return erro_args(interp, objv, "window");
        TkpWmSetState(w, WithdrawnState);
        return TCL_OK;
    }
    return TCL_OK;
}
