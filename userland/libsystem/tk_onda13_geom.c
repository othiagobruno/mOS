/*
 * mOS libSystem — Tk 8.5 (onda 13): o gerenciador de geometria "place" e a limpeza de geometria quando uma
 * janela morre (mos_tk13_geom_morreu, chamado por Tk_DestroyWindow).
 *   Posição = x + relx * largura do mestre (e o mesmo em y); tamanho = -width + -relwidth * largura do mestre,
 *   ou o tamanho pedido da janela; -anchor desloca a partir desse ponto; -bordermode inside desconta a borda
 *   interna do mestre, outside soma a borda do escravo, ignore usa a área toda.
 *   "place info" usa %.4g nos rel*, "place configure" lista as opções em ordem alfabética (medido no Tk 8.5).
 *   Um mestre que não é o pai do escravo é seguido por Tk_MaintainGeometry.
 */
#include "tk_onda13_int.h"

typedef struct escravo escravo;
typedef struct mestre {
    Tk_Window tkwin;
    escravo *escravos;
    int pendente;
    struct mestre *prox;
} mestre;
struct escravo {
    Tk_Window tkwin, in;
    mestre *m;
    int x, y, w, h;               /* -x -y -width -height */
    double relx, rely, relw, relh;
    int tem_w, tem_h, tem_relw, tem_relh;
    Tk_Anchor anchor;
    int borda;                    /* 0 inside, 1 outside, 2 ignore */
    escravo *prox_irmao;
    escravo *prox;
};
static escravo *escravos;
static mestre *mestres;
static const char *const modos_borda[] = {"inside", "outside", "ignore", 0};

static escravo *acha_escravo(Tk_Window w) {
    for (escravo *e = escravos; e; e = e->prox)
        if (e->tkwin == w) return e;
    return 0;
}
static mestre *acha_mestre(Tk_Window w, int cria) {
    for (mestre *m = mestres; m; m = m->prox)
        if (m->tkwin == w) return m;
    if (!cria) return 0;
    mestre *m = mos_tk13_alloc(sizeof *m);
    memset(m, 0, sizeof *m);
    m->tkwin = w;
    m->prox = mestres;
    mestres = m;
    return m;
}
static void recalcula(ClientData cd);
static void agenda(mestre *m) {
    if (!m->pendente) {
        m->pendente = 1;
        Tcl_DoWhenIdle(recalcula, (ClientData)m);
    }
}
static void mestre_eventos(ClientData cd, XEvent *e);
static void escravo_eventos(ClientData cd, XEvent *e);
static void pedido(ClientData cd, Tk_Window tkwin) {
    escravo *e = cd;
    (void)tkwin;
    if (e->m) agenda(e->m);
}
static void perdeu(ClientData cd, Tk_Window tkwin);
static const Tk_GeomMgr gerente = {"place", pedido, perdeu};

static void solta_do_mestre(escravo *e) {
    mestre *m = e->m;
    if (!m) return;
    for (escravo **pp = &m->escravos; *pp; pp = &(*pp)->prox_irmao)
        if (*pp == e) {
            *pp = e->prox_irmao;
            break;
        }
    if (m->tkwin != Tk_Parent(e->tkwin)) Tk_UnmaintainGeometry(e->tkwin, m->tkwin);
    e->m = 0;
    e->prox_irmao = 0;
    if (!m->escravos) {
        /* mestre sem escravos deixa de ser seguido */
        Tk_DeleteEventHandler(m->tkwin, StructureNotifyMask, mestre_eventos, (ClientData)m);
        if (m->pendente) Tcl_CancelIdleCall(recalcula, (ClientData)m);
        for (mestre **pp = &mestres; *pp; pp = &(*pp)->prox)
            if (*pp == m) {
                *pp = m->prox;
                break;
            }
        free(m);
    }
}
static void esquece(escravo *e) {
    TkWindow *w = TKW(e->tkwin);
    if (w->geomMgrPtr == &gerente && w->geomData == (ClientData)e) {
        w->geomMgrPtr = 0;
        w->geomData = 0;
    }
    solta_do_mestre(e);
    for (escravo **pp = &escravos; *pp; pp = &(*pp)->prox)
        if (*pp == e) {
            *pp = e->prox;
            break;
        }
    Tk_DeleteEventHandler(e->tkwin, StructureNotifyMask, escravo_eventos, (ClientData)e);
    free(e);
}
static void perdeu(ClientData cd, Tk_Window tkwin) {
    escravo *e = cd;
    if (e->m && e->m->tkwin != Tk_Parent(tkwin)) Tk_UnmaintainGeometry(tkwin, e->m->tkwin);
    Tk_UnmapWindow(tkwin);
    esquece(e);
}
static void escravo_eventos(ClientData cd, XEvent *ev) {
    escravo *e = cd;
    if (ev->type == DestroyNotify) {
        /* o mOS chama mos_tk13_geom_morreu antes; aqui só por segurança */
        if (acha_escravo(e->tkwin) == e) esquece(e);
    }
}
static void mestre_eventos(ClientData cd, XEvent *ev) {
    mestre *m = cd;
    if (ev->type == ConfigureNotify) {
        if (m->escravos) agenda(m);
    } else if (ev->type == DestroyNotify) {
        Tk_Window mt = m->tkwin;
        mestre *x;
        while ((x = acha_mestre(mt, 0)) && x->escravos) {
            escravo *e = x->escravos;
            Tk_ManageGeometry(e->tkwin, 0, 0);
            Tk_UnmapWindow(e->tkwin);
            esquece(e);
        }
        return;
    } else if (ev->type == MapNotify) {
        if (m->escravos) agenda(m);
    } else if (ev->type == UnmapNotify) {
        for (escravo *e = m->escravos; e; e = e->prox_irmao) Tk_UnmapWindow(e->tkwin);
    }
}
static void recalcula(ClientData cd) {
    mestre *m = cd;
    m->pendente = 0;
    Tk_Window mt = m->tkwin;
    for (escravo *e = m->escravos; e; e = e->prox_irmao) {
        Tk_Window st = e->tkwin;
        int mx = 0, my = 0, mw = Tk_Width(mt), mh = Tk_Height(mt);
        if (e->borda == 0) {
            mx = Tk_InternalBorderLeft(mt);
            my = Tk_InternalBorderTop(mt);
            mw -= Tk_InternalBorderLeft(mt) + Tk_InternalBorderRight(mt);
            mh -= Tk_InternalBorderTop(mt) + Tk_InternalBorderBottom(mt);
        } else if (e->borda == 1) {
            int b = Tk_Changes(mt)->border_width;
            mx = my = -b;
            mw += 2 * b;
            mh += 2 * b;
        }
        double x1 = e->x + mx + e->relx * mw, y1 = e->y + my + e->rely * mh;
        int x = (int)(x1 + (x1 > 0 ? 0.5 : -0.5)), y = (int)(y1 + (y1 > 0 ? 0.5 : -0.5));
        int w, h;
        if (e->tem_w || e->tem_relw) {
            double t = (e->tem_w ? e->w : 0) + (e->tem_relw ? e->relw * mw : 0);
            w = (int)(t + 0.5);
        } else
            w = Tk_ReqWidth(st) + (e->borda == 1 ? 2 * Tk_Changes(st)->border_width : 0);
        if (e->tem_h || e->tem_relh) {
            double t = (e->tem_h ? e->h : 0) + (e->tem_relh ? e->relh * mh : 0);
            h = (int)(t + 0.5);
        } else
            h = Tk_ReqHeight(st) + (e->borda == 1 ? 2 * Tk_Changes(st)->border_width : 0);
        switch (e->anchor) {
        case TK_ANCHOR_N: x -= w / 2; break;
        case TK_ANCHOR_NE: x -= w; break;
        case TK_ANCHOR_E:
            x -= w;
            y -= h / 2;
            break;
        case TK_ANCHOR_SE:
            x -= w;
            y -= h;
            break;
        case TK_ANCHOR_S:
            x -= w / 2;
            y -= h;
            break;
        case TK_ANCHOR_SW: y -= h; break;
        case TK_ANCHOR_W: y -= h / 2; break;
        case TK_ANCHOR_CENTER:
            x -= w / 2;
            y -= h / 2;
            break;
        default: break;
        }
        if (w <= 0 || h <= 0) {
            if (mt != Tk_Parent(st)) Tk_UnmaintainGeometry(st, mt);
            Tk_UnmapWindow(st);
            continue;
        }
        if (mt == Tk_Parent(st)) {
            if (x != Tk_X(st) || y != Tk_Y(st) || w != Tk_Width(st) || h != Tk_Height(st))
                Tk_MoveResizeWindow(st, x, y, w, h);
            if (Tk_IsMapped(mt)) Tk_MapWindow(st);
        } else
            Tk_MaintainGeometry(st, mt, x, y, w, h);
    }
}

/* ---------------------------------------------------------------- configure / info */
static const char *const nomes_op[] = {"-anchor", "-bordermode", "-height", "-in", "-relheight", "-relwidth",
                                       "-relx", "-rely", "-width", "-x", "-y", 0};
enum { O_ANCHOR, O_BORDA, O_HEIGHT, O_IN, O_RELH, O_RELW, O_RELX, O_RELY, O_WIDTH, O_X, O_Y };
static Tcl_Obj *duplo(double d) { return Tcl_NewDoubleObj(d); }
static Tcl_Obj *valor_op(escravo *e, int op) {
    switch (op) {
    case O_ANCHOR: return Tcl_NewStringObj(Tk_NameOfAnchor(e->anchor), -1);
    case O_BORDA: return Tcl_NewStringObj(modos_borda[e->borda], -1);
    case O_HEIGHT: return e->tem_h ? Tcl_NewIntObj(e->h) : Tcl_NewObj();
    case O_IN: return Tcl_NewStringObj(e->m ? Tk_PathName(e->m->tkwin) : "", -1);
    case O_RELH: return e->tem_relh ? duplo(e->relh) : Tcl_NewObj();
    case O_RELW: return e->tem_relw ? duplo(e->relw) : Tcl_NewObj();
    case O_RELX: return duplo(e->relx);
    case O_RELY: return duplo(e->rely);
    case O_WIDTH: return e->tem_w ? Tcl_NewIntObj(e->w) : Tcl_NewObj();
    case O_X: return Tcl_NewIntObj(e->x);
    case O_Y: return Tcl_NewIntObj(e->y);
    }
    return Tcl_NewObj();
}
static const char *const padroes_op[] = {"nw", "inside", "", "", "", "", "0", "0", "", "0", "0"};
static Tcl_Obj *info_op(escravo *e, int op) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(nomes_op[op], -1));
    Tcl_ListObjAppendElement(0, l, Tcl_NewObj());
    Tcl_ListObjAppendElement(0, l, Tcl_NewObj());
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(padroes_op[op], -1));
    Tcl_ListObjAppendElement(0, l, valor_op(e, op));
    return l;
}
static int pode_colocar(Tcl_Interp *interp, Tk_Window st, Tk_Window in) {
    if (in == st) {
        mos_tk13_erro(interp, "can't place %s relative to itself", Tk_PathName(st));
        return TCL_ERROR;
    }
    /* o mestre precisa ser o pai ou descendente do pai, sem cruzar um topo */
    Tk_Window pai = Tk_Parent(st);
    for (Tk_Window a = in;; a = Tk_Parent(a)) {
        if (a == pai) return TCL_OK;
        if (!a || Tk_IsTopLevel(a)) break;
    }
    mos_tk13_erro(interp, "can't place %s relative to %s", Tk_PathName(st), Tk_PathName(in));
    return TCL_ERROR;
}
static int configura(Tcl_Interp *interp, Tk_Window st, int objc, Tcl_Obj *const objv[]) {
    if (Tk_IsTopLevel(st)) {
        mos_tk13_erro(interp, "can't use placer on top-level window \"%s\"; use wm command instead",
                      Tk_PathName(st));
        return TCL_ERROR;
    }
    escravo *e = acha_escravo(st), copia;
    int novo = 0;
    if (!e) {
        e = mos_tk13_alloc(sizeof *e);
        memset(e, 0, sizeof *e);
        e->tkwin = st;
        e->anchor = TK_ANCHOR_NW;
        novo = 1;
    }
    if (objc == 0 && !novo) return TCL_OK;
    if (objc == 1 || (objc == 0 && novo)) {
        /* "place configure .f -x": uma opção; sem opções numa janela nova nada a listar */
        if (objc == 0) {
            free(e);
            return TCL_OK;
        }
    }
    copia = *e;
    Tk_Window in = e->m ? e->m->tkwin : Tk_Parent(st);
    int r = TCL_OK;
    if (objc & 1) {
        mos_tk13_erro(interp, "value for \"%s\" missing", Tcl_GetString(objv[objc - 1]));
        r = TCL_ERROR;
    }
    for (int i = 0; r == TCL_OK && i + 1 < objc; i += 2) {
        int n, op = -1;
        const char *nome = Tcl_GetStringFromObj(objv[i], &n);
        for (int k = 0; nomes_op[k]; k++)
            if (n > 1 && !strncmp(nome, nomes_op[k], (size_t)n)) {
                if (op >= 0 && strcmp(nome, nomes_op[k])) {
                    op = -2;
                    break;
                }
                op = k;
                if (!strcmp(nome, nomes_op[k])) break;
            }
        if (op < 0) {
            mos_tk13_erro(interp, "unknown option \"%s\"", nome);
            r = TCL_ERROR;
            break;
        }
        Tcl_Obj *v = objv[i + 1];
        const char *vs = Tcl_GetString(v);
        switch (op) {
        case O_ANCHOR: r = Tk_GetAnchorFromObj(interp, v, &copia.anchor); break;
        case O_BORDA: {
            size_t l = strlen(vs);
            int b = -1;
            for (int k = 0; modos_borda[k]; k++)
                if (l && !strncmp(vs, modos_borda[k], l)) b = k;
            if (b < 0) {
                mos_tk13_erro(interp, "bad bordermode \"%s\": must be inside, outside, or ignore", vs);
                r = TCL_ERROR;
            } else
                copia.borda = b;
            break;
        }
        case O_HEIGHT:
        case O_WIDTH: {
            if (!*vs) {
                if (op == O_HEIGHT) copia.tem_h = 0;
                else copia.tem_w = 0;
                break;
            }
            int px;
            r = Tk_GetPixelsFromObj(interp, st, v, &px);
            if (r == TCL_OK) {
                if (op == O_HEIGHT) {
                    copia.h = px;
                    copia.tem_h = 1;
                } else {
                    copia.w = px;
                    copia.tem_w = 1;
                }
            }
            break;
        }
        case O_IN: {
            Tk_Window w = Tk_NameToWindow(interp, vs, st);
            if (!w) r = TCL_ERROR;
            else if ((r = pode_colocar(interp, st, w)) == TCL_OK) in = w;
            break;
        }
        case O_RELH:
        case O_RELW:
        case O_RELX:
        case O_RELY: {
            double d;
            if ((op == O_RELH || op == O_RELW) && !*vs) {
                if (op == O_RELH) copia.tem_relh = 0;
                else copia.tem_relw = 0;
                break;
            }
            r = Tcl_GetDoubleFromObj(interp, v, &d);
            if (r != TCL_OK) break;
            if (op == O_RELH) {
                copia.relh = d;
                copia.tem_relh = 1;
            } else if (op == O_RELW) {
                copia.relw = d;
                copia.tem_relw = 1;
            } else if (op == O_RELX)
                copia.relx = d;
            else
                copia.rely = d;
            break;
        }
        case O_X:
        case O_Y: {
            int px;
            r = Tk_GetPixelsFromObj(interp, st, v, &px);
            if (r == TCL_OK) {
                if (op == O_X) copia.x = px;
                else copia.y = px;
            }
            break;
        }
        }
    }
    if (r != TCL_OK) {
        if (novo) free(e);
        return TCL_ERROR;
    }
    copia.m = e->m;
    copia.prox = e->prox;
    copia.prox_irmao = e->prox_irmao;
    *e = copia;
    if (novo) {
        e->prox = escravos;
        escravos = e;
        Tk_CreateEventHandler(st, StructureNotifyMask, escravo_eventos, (ClientData)e);
        Tk_ManageGeometry(st, &gerente, (ClientData)e);
    } else if (TKW(st)->geomMgrPtr != &gerente)
        Tk_ManageGeometry(st, &gerente, (ClientData)e);
    if (!e->m || e->m->tkwin != in) {
        solta_do_mestre(e);
        mestre *m = acha_mestre(in, 1);
        if (!m->escravos)
            Tk_CreateEventHandler(in, StructureNotifyMask, mestre_eventos, (ClientData)m);
        /* o escravo novo vai para o fim da lista do mestre */
        escravo **pp = &m->escravos;
        while (*pp) pp = &(*pp)->prox_irmao;
        *pp = e;
        e->prox_irmao = 0;
        e->m = m;
    }
    agenda(e->m);
    return TCL_OK;
}
int mos_tk13_cmd_place(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window main = (Tk_Window)cd, st;
    if (objc < 3) {
        if (objc == 2 && Tcl_GetString(objv[1])[0] == '.') {
            if (!(st = Tk_NameToWindow(interp, Tcl_GetString(objv[1]), main))) return TCL_ERROR;
            return configura(interp, st, 0, 0);
        }
        Tcl_WrongNumArgs(interp, 1, objv, "option|pathName args");
        return TCL_ERROR;
    }
    const char *a = Tcl_GetString(objv[1]);
    if (a[0] == '.') {
        if (!(st = Tk_NameToWindow(interp, a, main))) return TCL_ERROR;
        return configura(interp, st, objc - 2, objv + 2);
    }
    static const char *const subs[] = {"configure", "forget", "info", "slaves", 0};
    int s;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &s) != TCL_OK) return TCL_ERROR;
    if (!(st = Tk_NameToWindow(interp, Tcl_GetString(objv[2]), main))) return TCL_ERROR;
    escravo *e = acha_escravo(st);
    switch (s) {
    case 0:
        if (objc == 3 || objc == 4) {
            if (!e) return TCL_OK;
            if (objc == 3) {
                Tcl_Obj *l = Tcl_NewListObj(0, 0);
                for (int k = 0; nomes_op[k]; k++) Tcl_ListObjAppendElement(0, l, info_op(e, k));
                Tcl_SetObjResult(interp, l);
                return TCL_OK;
            }
            int n, op = -1;
            const char *nome = Tcl_GetStringFromObj(objv[3], &n);
            for (int k = 0; nomes_op[k]; k++)
                if (n > 1 && !strncmp(nome, nomes_op[k], (size_t)n)) op = k;
            if (op < 0) {
                mos_tk13_erro(interp, "unknown option \"%s\"", nome);
                return TCL_ERROR;
            }
            Tcl_SetObjResult(interp, info_op(e, op));
            return TCL_OK;
        }
        return configura(interp, st, objc - 3, objv + 3);
    case 1:
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "pathName");
            return TCL_ERROR;
        }
        if (!e) return TCL_OK;
        if (e->m && e->m->tkwin != Tk_Parent(st)) Tk_UnmaintainGeometry(st, e->m->tkwin);
        Tk_ManageGeometry(st, 0, 0);
        Tk_UnmapWindow(st);
        if (acha_escravo(st) == e) esquece(e);
        return TCL_OK;
    case 2: {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "pathName");
            return TCL_ERROR;
        }
        if (!e) return TCL_OK;
        char b[600], w[32], h[32], rw[32], rh[32];
        if (e->tem_w) snprintf(w, sizeof w, "%d", e->w);
        else snprintf(w, sizeof w, "{}");
        if (e->tem_h) snprintf(h, sizeof h, "%d", e->h);
        else snprintf(h, sizeof h, "{}");
        if (e->tem_relw) snprintf(rw, sizeof rw, "%.4g", e->relw);
        else snprintf(rw, sizeof rw, "{}");
        if (e->tem_relh) snprintf(rh, sizeof rh, "%.4g", e->relh);
        else snprintf(rh, sizeof rh, "{}");
        snprintf(b, sizeof b,
                 "-in %s -x %d -relx %.4g -y %d -rely %.4g -width %s -relwidth %s -height %s -relheight %s "
                 "-anchor %s -bordermode %s",
                 e->m ? Tk_PathName(e->m->tkwin) : "{}", e->x, e->relx, e->y, e->rely, w, rw, h, rh,
                 Tk_NameOfAnchor(e->anchor), modos_borda[e->borda]);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(b, -1));
        return TCL_OK;
    }
    case 3: {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "pathName");
            return TCL_ERROR;
        }
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        mestre *m = acha_mestre(st, 0);
        if (m)
            for (escravo *x = m->escravos; x; x = x->prox_irmao)
                Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(Tk_PathName(x->tkwin), -1));
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    }
    return TCL_OK;
}

/* janela morrendo: sai do place como escravo e libera os escravos se era mestre */
void mos_tk13_geom_morreu(TkWindow *w) {
    Tk_Window tkwin = (Tk_Window)w;
    escravo *e = acha_escravo(tkwin);
    if (e) esquece(e);
    mestre *m = acha_mestre(tkwin, 0);
    if (m) {
        while ((m = acha_mestre(tkwin, 0)) && m->escravos) {
            escravo *x = m->escravos;
            Tk_ManageGeometry(x->tkwin, 0, 0);
            if (!(TKW(x->tkwin)->flags & TK_ALREADY_DEAD)) Tk_UnmapWindow(x->tkwin);
            esquece(x);
        }
    }
}
