/*
 * mOS libSystem — Tk 8.5 (onda 13): a API de suporte dos itens do canvas (Tk_Canvas*, contornos e tracejados,
 * curvas suaves, geometria de pontos e áreas, PostScript) e o registro de tipos de item.
 *   O Tk_Canvas é um mos_tk13_canvas (origem da rolagem, origem do drawable, área a redesenhar, texto selecionado,
 *   estado do PostScript); o widget canvas que o criaria ainda não existe no mOS.
 *   A geometria segue as definições do Tk: TkLineToArea/TkPolygonToArea/TkOvalToArea devolvem 1 (dentro), 0
 *   (cruza) e -1 (fora); TkPolygonToPoint dá 0 dentro do polígono; as curvas "true" (Bézier com pontos de
 *   controle a 1/6 e 5/6 de cada segmento, fechada quando o primeiro ponto repete no fim) e "raw" (cada grupo de
 *   três pontos é um segmento cúbico); o tracejado em caracteres ". , - _ espaço" vira traços de 2, 4, 6 e 8
 *   larguras com intervalos de 4 larguras; uma lista de tracejado só aceita inteiros de 1 a 255.
 */
#include "tk_onda13_int.h"
#include "tk_onda13_canvas.h"

/* ================================================================ acessores do canvas */
#define CV(c) ((mos_tk13_canvas *)(c))
Tk_Window Tk_CanvasTkwin(Tk_Canvas canvas) { return CV(canvas)->tkwin; }
Tk_CanvasTextInfo *Tk_CanvasGetTextInfo(Tk_Canvas canvas) { return &CV(canvas)->texto; }
static short arredonda_short(double t) {
    t = t > 0 ? t + 0.5 : t - 0.5;
    if (t > 32767) t = 32767;
    if (t < -32768) t = -32768;
    return (short)t;
}
void Tk_CanvasDrawableCoords(Tk_Canvas canvas, double x, double y, short *drawableXPtr, short *drawableYPtr) {
    *drawableXPtr = arredonda_short(x - CV(canvas)->dx_origem);
    *drawableYPtr = arredonda_short(y - CV(canvas)->dy_origem);
}
void Tk_CanvasWindowCoords(Tk_Canvas canvas, double x, double y, short *screenXPtr, short *screenYPtr) {
    *screenXPtr = arredonda_short(x - CV(canvas)->x_origem);
    *screenYPtr = arredonda_short(y - CV(canvas)->y_origem);
}
int Tk_CanvasGetCoord(Tcl_Interp *interp, Tk_Canvas canvas, const char *str, double *doublePtr) {
    return mos_tk13_pixels_double(interp, CV(canvas)->tkwin, str, doublePtr);
}
int Tk_CanvasGetCoordFromObj(Tcl_Interp *interp, Tk_Canvas canvas, Tcl_Obj *obj, double *doublePtr) {
    return mos_tk13_pixels_double(interp, CV(canvas)->tkwin, Tcl_GetString(obj), doublePtr);
}
void Tk_CanvasEventuallyRedraw(Tk_Canvas canvas, int x1, int y1, int x2, int y2) {
    mos_tk13_canvas *c = CV(canvas);
    if (!c->tkwin || !Tk_IsMapped(c->tkwin)) return;
    if (x1 >= x2 || y1 >= y2) return;
    int w = Tk_Width(c->tkwin), h = Tk_Height(c->tkwin);
    if (x2 <= c->x_origem || y2 <= c->y_origem || x1 >= c->x_origem + w || y1 >= c->y_origem + h) return;
    if (c->tem_area) {
        if (x1 < c->rx1) c->rx1 = x1;
        if (y1 < c->ry1) c->ry1 = y1;
        if (x2 > c->rx2) c->rx2 = x2;
        if (y2 > c->ry2) c->ry2 = y2;
    } else {
        c->rx1 = x1;
        c->ry1 = y1;
        c->rx2 = x2;
        c->ry2 = y2;
        c->tem_area = 1;
    }
    if (c->redesenha && !c->redesenho_pendente) {
        c->redesenho_pendente = 1;
        Tcl_DoWhenIdle(c->redesenha, (ClientData)c);
    }
}
void Tk_CanvasSetStippleOrigin(Tk_Canvas canvas, GC gc) {
    mos_tk13_canvas *c = CV(canvas);
    XSetTSOrigin(Tk_Display(c->tkwin), gc, -c->dx_origem, -c->dy_origem);
}
void Tk_SetTSOrigin(Tk_Window tkwin, GC gc, int x, int y) {
    while (!Tk_TopWinHierarchy(tkwin)) {
        x -= Tk_X(tkwin) + Tk_Changes(tkwin)->border_width;
        y -= Tk_Y(tkwin) + Tk_Changes(tkwin)->border_width;
        tkwin = Tk_Parent(tkwin);
    }
    XSetTSOrigin(Tk_Display(tkwin), gc, x, y);
}
void Tk_CanvasSetOffset(Tk_Canvas canvas, GC gc, Tk_TSOffset *offset) {
    mos_tk13_canvas *c = CV(canvas);
    int flags = 0, x = -c->dx_origem, y = -c->dy_origem;
    if (offset) {
        flags = offset->flags;
        x += offset->xoffset;
        y += offset->yoffset;
    }
    if ((flags & TK_OFFSET_RELATIVE) && !(flags & TK_OFFSET_INDEX))
        Tk_SetTSOrigin(c->tkwin, gc, x - c->x_origem, y - c->y_origem);
    else
        XSetTSOrigin(Tk_Display(c->tkwin), gc, x, y);
}

/* ================================================================ tipos de item */
void Tk_CreateItemType(Tk_ItemType *typePtr) {
    for (Tk_ItemType **pp = &mos_tk13_g.tipos_item; *pp; pp = &(*pp)->nextPtr)
        if (!strcmp((*pp)->name, typePtr->name)) {
            *pp = (*pp)->nextPtr;
            break;
        }
    typePtr->nextPtr = mos_tk13_g.tipos_item;
    mos_tk13_g.tipos_item = typePtr;
}
Tk_ItemType *Tk_GetItemTypes(void) {
    /* os tipos registrados por Tk_CreateItemType (o mOS ainda não traz os tipos embutidos do widget canvas) */
    return mos_tk13_g.tipos_item;
}
void TkIncludePoint(Tk_Item *itemPtr, double *pointPtr) {
    int t = (int)(pointPtr[0] + 0.5);
    if (t < itemPtr->x1) itemPtr->x1 = t;
    if (t > itemPtr->x2) itemPtr->x2 = t;
    t = (int)(pointPtr[1] + 0.5);
    if (t < itemPtr->y1) itemPtr->y1 = t;
    if (t > itemPtr->y2) itemPtr->y2 = t;
}

/* ================================================================ opções -tags, -dash, -smooth */
int Tk_CanvasTagsParseProc(ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec,
                           int offset) {
    (void)clientData; (void)tkwin; (void)offset;
    Tk_Item *it = (Tk_Item *)widgRec;
    int argc;
    const char **argv;
    if (Tcl_SplitList(interp, value, &argc, &argv) != TCL_OK) return TCL_ERROR;
    if (argc > it->tagSpace) {
        Tk_Uid *n = (Tk_Uid *)Tcl_Alloc((unsigned)(sizeof(Tk_Uid) * (size_t)argc));
        for (int i = 0; i < it->numTags; i++) n[i] = it->tagPtr[i];
        if (it->tagPtr != it->staticTagSpace) Tcl_Free((char *)it->tagPtr);
        it->tagPtr = n;
        it->tagSpace = argc;
    }
    it->numTags = argc;
    for (int i = 0; i < argc; i++) it->tagPtr[i] = Tk_GetUid(argv[i]);
    Tcl_Free((char *)argv);
    return TCL_OK;
}
char *Tk_CanvasTagsPrintProc(ClientData clientData, Tk_Window tkwin, char *widgRec, int offset,
                             Tcl_FreeProc **freeProcPtr) {
    (void)clientData; (void)tkwin; (void)offset;
    Tk_Item *it = (Tk_Item *)widgRec;
    if (it->numTags == 0) {
        *freeProcPtr = 0;
        return "";
    }
    if (it->numTags == 1) {
        *freeProcPtr = 0;
        return (char *)it->tagPtr[0];
    }
    *freeProcPtr = TCL_DYNAMIC;
    return Tcl_Merge(it->numTags, (const char *const *)it->tagPtr);
}
static char *dash_padrao(Tk_Dash *d) {
    int n = d->number < 0 ? -d->number : d->number;
    return n > (int)sizeof(char *) ? d->pattern.pt : d->pattern.array;
}
int Tk_GetDash(Tcl_Interp *interp, const char *value, Tk_Dash *dash) {
    int n = dash->number < 0 ? -dash->number : dash->number;
    if (n > (int)sizeof(char *)) Tcl_Free(dash->pattern.pt);
    dash->number = 0;
    if (!value || !*value) return TCL_OK;
    if (strchr(".,-_ ", *value)) {
        int len = (int)strlen(value);
        for (const char *p = value; *p; p++)
            if (!strchr(".,-_ ", *p)) goto ruim;
        char *pt = len > (int)sizeof(char *) ? (dash->pattern.pt = Tcl_Alloc((unsigned)len)) : dash->pattern.array;
        memcpy(pt, value, (size_t)len);
        dash->number = -len;
        return TCL_OK;
    }
    int argc;
    const char **argv;
    if (Tcl_SplitList(interp, value, &argc, &argv) != TCL_OK) {
        Tcl_ResetResult(interp);
        goto ruim;
    }
    char *pt = argc > (int)sizeof(char *) ? (dash->pattern.pt = Tcl_Alloc((unsigned)argc)) : dash->pattern.array;
    for (int i = 0; i < argc; i++) {
        int v;
        if (Tcl_GetInt(interp, argv[i], &v) != TCL_OK || v < 1 || v > 255) {
            if (argc > (int)sizeof(char *)) Tcl_Free(dash->pattern.pt);
            Tcl_Free((char *)argv);
            Tcl_ResetResult(interp);
            goto ruim;
        }
        pt[i] = (char)v;
    }
    dash->number = argc;
    Tcl_Free((char *)argv);
    return TCL_OK;
ruim:
    dash->number = 0;
    if (interp) mos_tk13_erro(interp, "bad dash list \"%s\": must be a list of integers or a format like \"-..\"", value);
    return TCL_ERROR;
}
int TkCanvasDashParseProc(ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value,
                          char *widgRec, int offset) {
    (void)clientData; (void)tkwin;
    return Tk_GetDash(interp, value, (Tk_Dash *)(widgRec + offset));
}
char *TkCanvasDashPrintProc(ClientData clientData, Tk_Window tkwin, char *widgRec, int offset,
                            Tcl_FreeProc **freeProcPtr) {
    (void)clientData; (void)tkwin;
    Tk_Dash *d = (Tk_Dash *)(widgRec + offset);
    int n = d->number < 0 ? -d->number : d->number;
    char *p = dash_padrao(d);
    char *b = Tcl_Alloc((unsigned)(n * 4 + 1));
    *freeProcPtr = TCL_DYNAMIC;
    if (d->number < 0) {
        memcpy(b, p, (size_t)n);
        b[n] = 0;
        return b;
    }
    b[0] = 0;
    char *q = b;
    for (int i = 0; i < n; i++) q += snprintf(q, 5, i ? " %d" : "%d", (unsigned char)p[i]);
    return b;
}

/* ---------------------------------------------------------------- métodos de suavização */
static void ps_bezier_m(Tcl_Interp *interp, Tk_Canvas c, double *p, int n, int passos) {
    (void)passos;
    TkMakeBezierPostscript(interp, c, p, n);
}
static void ps_raw_m(Tcl_Interp *interp, Tk_Canvas c, double *p, int n, int passos) {
    (void)passos;
    TkMakeRawCurvePostscript(interp, c, p, n);
}
static Tk_SmoothMethod suave_bezier = {"true", TkMakeBezierCurve, ps_bezier_m};
static Tk_SmoothMethod suave_raw = {"raw", TkMakeRawCurve, ps_raw_m};
typedef struct metodo_reg {
    Tcl_Interp *interp;
    Tk_SmoothMethod m;
    struct metodo_reg *prox;
} metodo_reg;
static metodo_reg *metodos;
void Tk_CreateSmoothMethod(Tcl_Interp *interp, Tk_SmoothMethod *method) {
    for (metodo_reg **pp = &metodos; *pp; pp = &(*pp)->prox)
        if ((*pp)->interp == interp && !strcmp((*pp)->m.name, method->name)) {
            metodo_reg *v = *pp;
            *pp = v->prox;
            free(v->m.name);
            free(v);
            break;
        }
    metodo_reg *r = mos_tk13_alloc(sizeof *r);
    r->interp = interp;
    r->m = *method;
    r->m.name = mos_tk13_strdup(method->name);
    r->prox = metodos;
    metodos = r;
}
int TkSmoothParseProc(ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec,
                      int offset) {
    (void)clientData; (void)tkwin;
    Tk_SmoothMethod **sp = (Tk_SmoothMethod **)(widgRec + offset);
    if (!value || !*value) {
        *sp = 0;
        return TCL_OK;
    }
    size_t n = strlen(value);
    Tk_SmoothMethod *achou = 0;
    for (metodo_reg *r = metodos; r; r = r->prox) {
        if (r->interp != interp || strncmp(value, r->m.name, n)) continue;
        if (achou) {
            mos_tk13_erro(interp, "ambigeous smooth method \"%s\"", value);
            return TCL_ERROR;
        }
        achou = &r->m;
    }
    if (achou) {
        *sp = achou;
        return TCL_OK;
    }
    if (!strncmp(value, suave_raw.name, n)) {
        *sp = &suave_raw;
        return TCL_OK;
    }
    if (!strncmp(value, suave_bezier.name, n)) {
        *sp = &suave_bezier;
        return TCL_OK;
    }
    int b;
    if (Tcl_GetBoolean(interp, value, &b) != TCL_OK) return TCL_ERROR;
    *sp = b ? &suave_bezier : 0;
    return TCL_OK;
}
char *TkSmoothPrintProc(ClientData clientData, Tk_Window tkwin, char *widgRec, int offset,
                        Tcl_FreeProc **freeProcPtr) {
    (void)clientData; (void)tkwin;
    Tk_SmoothMethod *s = *(Tk_SmoothMethod **)(widgRec + offset);
    *freeProcPtr = 0;
    return s ? s->name : "0";
}

/* ================================================================ contornos */
void Tk_CreateOutline(Tk_Outline *outline) { memset(outline, 0, sizeof *outline); }
static void solta_dash(Tk_Dash *d) {
    int n = d->number < 0 ? -d->number : d->number;
    if (n > (int)sizeof(char *)) Tcl_Free(d->pattern.pt);
    d->number = 0;
}
void Tk_DeleteOutline(Display *display, Tk_Outline *o) {
    if (o->gc) Tk_FreeGC(display, o->gc);
    solta_dash(&o->dash);
    solta_dash(&o->activeDash);
    solta_dash(&o->disabledDash);
    if (o->color) Tk_FreeColor(o->color);
    if (o->activeColor) Tk_FreeColor(o->activeColor);
    if (o->disabledColor) Tk_FreeColor(o->disabledColor);
    if (o->stipple) Tk_FreeBitmap(display, o->stipple);
    if (o->activeStipple) Tk_FreeBitmap(display, o->activeStipple);
    if (o->disabledStipple) Tk_FreeBitmap(display, o->disabledStipple);
    o->gc = 0;
    o->color = o->activeColor = o->disabledColor = 0;
    o->stipple = o->activeStipple = o->disabledStipple = None;
}
/* largura, tracejado, cor e stipple do contorno conforme o estado do item */
static void contorno_atual(Tk_Canvas canvas, Tk_Item *item, Tk_Outline *o, double *w, Tk_Dash **d, XColor **cor,
                           Pixmap *st) {
    mos_tk13_canvas *c = CV(canvas);
    Tk_State estado = item->state == TK_STATE_NULL ? c->estado : item->state;
    *w = o->width;
    *d = &o->dash;
    *cor = o->color;
    *st = o->stipple;
    if (c->atual == item) {
        if (o->activeWidth > *w) *w = o->activeWidth;
        if (o->activeDash.number) *d = &o->activeDash;
        if (o->activeColor) *cor = o->activeColor;
        if (o->activeStipple) *st = o->activeStipple;
    } else if (estado == TK_STATE_DISABLED) {
        if (o->disabledWidth > 0) *w = o->disabledWidth;
        if (o->disabledDash.number) *d = &o->disabledDash;
        if (o->disabledColor) *cor = o->disabledColor;
        if (o->disabledStipple) *st = o->disabledStipple;
    }
    if (*w < 1.0) *w = 1.0;
}
/* tracejado em caracteres -> lista de comprimentos (em pixels); devolve o tamanho */
static int dash_converte(char *l, const char *p, int n, double largura) {
    int lw = (int)(largura + 0.5), r = 0;
    if (lw < 1) lw = 1;
    for (int i = 0; i < n; i++) {
        int tam;
        switch (p[i]) {
        case ' ':
            if (!r) return 0;
            if (l) l[-1] = (char)(l[-1] + lw + 1);
            continue;
        case '_': tam = 8; break;
        case '-': tam = 6; break;
        case ',': tam = 4; break;
        case '.': tam = 2; break;
        default: return 0;
        }
        if (l) {
            *l++ = (char)(tam * lw);
            *l++ = (char)(4 * lw);
        }
        r += 2;
    }
    return r;
}
int Tk_ConfigOutlineGC(XGCValues *gcValues, Tk_Canvas canvas, Tk_Item *item, Tk_Outline *outline) {
    double w;
    Tk_Dash *d;
    XColor *cor;
    Pixmap st;
    contorno_atual(canvas, item, outline, &w, &d, &cor, &st);
    if (!cor) return 0;
    int mask = GCForeground | GCLineWidth;
    gcValues->line_width = (int)(w + 0.5);
    gcValues->foreground = cor->pixel;
    if (st != None) {
        gcValues->stipple = st;
        gcValues->fill_style = FillStippled;
        mask |= GCStipple | GCFillStyle;
    }
    if (d->number) {
        gcValues->line_style = LineOnOffDash;
        gcValues->dash_offset = outline->offset;
        gcValues->dashes = d->number > 0 ? dash_padrao(d)[0] : (char)(4 * w);
        mask |= GCLineStyle | GCDashList | GCDashOffset;
    }
    return mask;
}
int Tk_ChangeOutlineGC(Tk_Canvas canvas, Tk_Item *item, Tk_Outline *outline) {
    double w;
    Tk_Dash *d;
    XColor *cor;
    Pixmap st;
    contorno_atual(canvas, item, outline, &w, &d, &cor, &st);
    if (!cor || !outline->gc) return 0;
    Display *dpy = Tk_Display(CV(canvas)->tkwin);
    if (d->number < -1 || d->number > 2 || (d->number == 2 && dash_padrao(d)[0] != dash_padrao(d)[1])) {
        char l[512];
        int n;
        if (d->number < 0) {
            n = dash_converte(0, dash_padrao(d), -d->number, w);
            if (n > (int)sizeof l) n = 0;
            if (n) dash_converte(l, dash_padrao(d), -d->number, w);
        } else {
            n = d->number;
            memcpy(l, dash_padrao(d), (size_t)n);
        }
        if (n) XSetDashes(dpy, outline->gc, outline->offset, l, n);
    }
    if (st != None) {
        Tk_TSOffset *tso = &outline->tsoffset;
        int flags = tso->flags;
        if (!(flags & TK_OFFSET_INDEX) && (flags & (TK_OFFSET_CENTER | TK_OFFSET_MIDDLE))) {
            int bw, bh;
            Tk_SizeOfBitmap(dpy, st, &bw, &bh);
            Tk_TSOffset t = *tso;
            if (flags & TK_OFFSET_CENTER) t.xoffset += bw / 2;
            if (flags & TK_OFFSET_MIDDLE) t.yoffset += bh / 2;
            Tk_CanvasSetOffset(canvas, outline->gc, &t);
        } else
            Tk_CanvasSetOffset(canvas, outline->gc, tso);
        return 1;
    }
    return 0;
}
int Tk_ResetOutlineGC(Tk_Canvas canvas, Tk_Item *item, Tk_Outline *outline) {
    double w;
    Tk_Dash *d;
    XColor *cor;
    Pixmap st;
    contorno_atual(canvas, item, outline, &w, &d, &cor, &st);
    if (!cor || !outline->gc) return 0;
    Display *dpy = Tk_Display(CV(canvas)->tkwin);
    if (d->number > 2 || d->number < -1 || (d->number == 2 && dash_padrao(d)[0] != dash_padrao(d)[1]) ||
        (d->number == -1 && dash_padrao(d)[0] != ',')) {
        char v = d->number > 0 ? dash_padrao(d)[0] : (char)(4 * w);
        XSetDashes(dpy, outline->gc, outline->offset, &v, 1);
    }
    if (st != None) {
        XSetTSOrigin(dpy, outline->gc, 0, 0);
        return 1;
    }
    return 0;
}

/* ================================================================ geometria */
double TkLineToPoint(double end1Ptr[], double end2Ptr[], double pointPtr[]) {
    double dx = end2Ptr[0] - end1Ptr[0], dy = end2Ptr[1] - end1Ptr[1];
    double l2 = dx * dx + dy * dy, t = 0;
    if (l2 > 0) {
        t = ((pointPtr[0] - end1Ptr[0]) * dx + (pointPtr[1] - end1Ptr[1]) * dy) / l2;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
    }
    return hypot(end1Ptr[0] + t * dx - pointPtr[0], end1Ptr[1] + t * dy - pointPtr[1]);
}
static int dentro_rect(const double *p, const double *r) {
    return p[0] >= r[0] && p[0] <= r[2] && p[1] >= r[1] && p[1] <= r[3];
}
/* o segmento a-b cruza o segmento c-d? */
static int cruza(const double *a, const double *b, double cx, double cy, double dx, double dy) {
    double d1x = b[0] - a[0], d1y = b[1] - a[1], d2x = dx - cx, d2y = dy - cy;
    double den = d1x * d2y - d1y * d2x;
    if (den == 0) return 0;
    double t = ((cx - a[0]) * d2y - (cy - a[1]) * d2x) / den;
    double u = ((cx - a[0]) * d1y - (cy - a[1]) * d1x) / den;
    return t >= 0 && t <= 1 && u >= 0 && u <= 1;
}
int TkLineToArea(double end1Ptr[], double end2Ptr[], double rectPtr[]) {
    int i1 = dentro_rect(end1Ptr, rectPtr), i2 = dentro_rect(end2Ptr, rectPtr);
    if (i1 != i2) return 0;
    if (i1) return 1;
    const double *r = rectPtr;
    if (cruza(end1Ptr, end2Ptr, r[0], r[1], r[2], r[1]) || cruza(end1Ptr, end2Ptr, r[2], r[1], r[2], r[3]) ||
        cruza(end1Ptr, end2Ptr, r[2], r[3], r[0], r[3]) || cruza(end1Ptr, end2Ptr, r[0], r[3], r[0], r[1]))
        return 0;
    return -1;
}
double TkPolygonToPoint(double *polyPtr, int numPoints, double *pointPtr) {
    double melhor = 1.0e36;
    int cruzamentos = 0;
    for (int i = 0; i + 1 < numPoints; i++) {
        double *a = polyPtr + 2 * i, *b = a + 2;
        double d = TkLineToPoint(a, b, pointPtr);
        if (d < melhor) melhor = d;
        /* raio para baixo a partir do ponto (y cresce para baixo) */
        double x0 = a[0], x1 = b[0];
        if ((x0 <= pointPtr[0] && pointPtr[0] < x1) || (x1 <= pointPtr[0] && pointPtr[0] < x0)) {
            double y = a[1] + (pointPtr[0] - x0) * (b[1] - a[1]) / (x1 - x0);
            if (y > pointPtr[1]) cruzamentos++;
        }
    }
    if (cruzamentos & 1) return 0.0;
    return melhor;
}
int TkPolygonToArea(double *polyPtr, int numPoints, double *rectPtr) {
    if (numPoints < 2) {
        if (numPoints == 1) return dentro_rect(polyPtr, rectPtr) ? 1 : -1;
        return -1;
    }
    int estado = TkLineToArea(polyPtr, polyPtr + 2, rectPtr);
    if (estado == 0) return 0;
    for (int i = 1; i + 1 < numPoints; i++)
        if (TkLineToArea(polyPtr + 2 * i, polyPtr + 2 * i + 2, rectPtr) != estado) return 0;
    if (estado == 1) return 1;
    /* tudo fora: o retângulo pode estar dentro do polígono */
    if (TkPolygonToPoint(polyPtr, numPoints, rectPtr) == 0.0) return 0;
    return -1;
}
double TkOvalToPoint(double ovalPtr[], double width, int filled, double pointPtr[]) {
    double cx = (ovalPtr[0] + ovalPtr[2]) / 2, cy = (ovalPtr[1] + ovalPtr[3]) / 2;
    double dx = pointPtr[0] - cx, dy = pointPtr[1] - cy, centro = hypot(dx, dy);
    double ra = (ovalPtr[2] - ovalPtr[0] + width) / 2, rb = (ovalPtr[3] - ovalPtr[1] + width) / 2;
    double esc = (ra > 0 && rb > 0) ? hypot(dx / ra, dy / rb) : 1.0e36;
    if (esc > 1.0) return esc > 1.0e30 ? centro : (centro / esc) * (esc - 1.0);
    if (filled) return 0.0;
    double ia = (ovalPtr[2] - ovalPtr[0] - width) / 2, ib = (ovalPtr[3] - ovalPtr[1] - width) / 2;
    if (ia <= 0 || ib <= 0) return 0.0;
    double ei = hypot(dx / ia, dy / ib);
    if (ei >= 1.0) return 0.0;
    if (ei < 1.0e-10) return ia < ib ? ia : ib;
    return (centro / ei) * (1.0 - ei);
}
int TkOvalToArea(double *ovalPtr, double *rectPtr) {
    if (rectPtr[0] <= ovalPtr[0] && rectPtr[2] >= ovalPtr[2] && rectPtr[1] <= ovalPtr[1] && rectPtr[3] >= ovalPtr[3])
        return 1;
    if (rectPtr[2] < ovalPtr[0] || rectPtr[0] > ovalPtr[2] || rectPtr[3] < ovalPtr[1] || rectPtr[1] > ovalPtr[3])
        return -1;
    double cx = (ovalPtr[0] + ovalPtr[2]) / 2, cy = (ovalPtr[1] + ovalPtr[3]) / 2;
    double ra = (ovalPtr[2] - ovalPtr[0]) / 2, rb = (ovalPtr[3] - ovalPtr[1]) / 2;
    if (ra <= 0 || rb <= 0) return 0;
    /* ponto do retângulo mais perto do centro, no espaço em que o oval é o círculo unitário */
    double x1 = (rectPtr[0] - cx) / ra, x2 = (rectPtr[2] - cx) / ra;
    double y1 = (rectPtr[1] - cy) / rb, y2 = (rectPtr[3] - cy) / rb;
    double px = 0 < x1 ? x1 : 0 > x2 ? x2 : 0, py = 0 < y1 ? y1 : 0 > y2 ? y2 : 0;
    return px * px + py * py <= 1.0 ? 0 : -1;
}
void TkGetButtPoints(double p1[], double p2[], double width, int project, double m1[], double m2[]) {
    double w2 = width / 2, dx = p1[0] - p2[0], dy = p1[1] - p2[1], l = hypot(dx, dy);
    if (l == 0.0) {
        m1[0] = m2[0] = p2[0];
        m1[1] = m2[1] = p2[1];
        return;
    }
    dx *= w2 / l;
    dy *= w2 / l;
    m1[0] = p2[0] + dy;
    m2[0] = p2[0] - dy;
    m1[1] = p2[1] - dx;
    m2[1] = p2[1] + dx;
    if (project) {
        m1[0] -= dx;
        m2[0] -= dx;
        m1[1] -= dy;
        m2[1] -= dy;
    }
}
int TkGetMiterPoints(double p1[], double p2[], double p3[], double width, double m1[], double m2[]) {
    double ax = p2[0] - p1[0], ay = p2[1] - p1[1], bx = p3[0] - p2[0], by = p3[1] - p2[1];
    double la = hypot(ax, ay), lb = hypot(bx, by);
    if (la == 0 || lb == 0) return 0;
    ax /= la;
    ay /= la;
    bx /= lb;
    by /= lb;
    /* ângulo entre as duas retas menor que 11 graus: o vértice da junção ficaria longe demais */
    if (-(ax * bx + ay * by) > 0.98162718344766398) return 0;
    double n1x = ay, n1y = -ax, n2x = by, n2y = -bx;   /* mesma face que o m1 de TkGetButtPoints */
    double den = 1.0 + n1x * n2x + n1y * n2y;
    if (den < 1.0e-9) return 0;
    double vx = (n1x + n2x) * (width / 2) / den, vy = (n1y + n2y) * (width / 2) / den;
    m1[0] = p2[0] - vx;
    m1[1] = p2[1] - vy;
    m2[0] = p2[0] + vx;
    m2[1] = p2[1] + vy;
    return 1;
}
/* combina o resultado de uma parte com o acumulado: 1 = tudo dentro, -1 = tudo fora, 0 = cruza */
static int junta(int acum, int parte, int *primeiro) {
    if (*primeiro) {
        *primeiro = 0;
        return parte;
    }
    return acum == parte ? acum : 0;
}
int TkThickPolyLineToArea(double *coordPtr, int numPoints, double width, int capStyle, int joinStyle,
                          double *rectPtr) {
    if (numPoints <= 0) return -1;
    int r = -1, primeiro = 1;
    double rad = width / 2;
    if (numPoints == 1) {
        double o[4] = {coordPtr[0] - rad, coordPtr[1] - rad, coordPtr[0] + rad, coordPtr[1] + rad};
        return TkOvalToArea(o, rectPtr);
    }
    for (int i = 0; i + 1 < numPoints; i++) {
        double *a = coordPtr + 2 * i, *b = a + 2, poly[10];
        int proj0 = (i == 0 && capStyle == CapProjecting), proj1 = (i + 2 == numPoints && capStyle == CapProjecting);
        TkGetButtPoints(b, a, width, proj0, poly, poly + 2);
        TkGetButtPoints(a, b, width, proj1, poly + 4, poly + 6);
        poly[8] = poly[0];
        poly[9] = poly[1];
        r = junta(r, TkPolygonToArea(poly, 5, rectPtr), &primeiro);
        if (!r) return 0;
        /* junções e pontas redondas */
        int redondo = (i > 0 && joinStyle == JoinRound) || (i == 0 && capStyle == CapRound);
        if (redondo) {
            double o[4] = {a[0] - rad, a[1] - rad, a[0] + rad, a[1] + rad};
            r = junta(r, TkOvalToArea(o, rectPtr), &primeiro);
            if (!r) return 0;
        }
        if (i + 2 == numPoints && capStyle == CapRound) {
            double o[4] = {b[0] - rad, b[1] - rad, b[0] + rad, b[1] + rad};
            r = junta(r, TkOvalToArea(o, rectPtr), &primeiro);
            if (!r) return 0;
        }
        if (i > 0 && joinStyle == JoinMiter) {
            double m[10];
            if (TkGetMiterPoints(a - 2, a, b, width, m, m + 2)) {
                /* o triângulo da quina: ponto da quina e as bordas dos dois segmentos */
                double q[10];
                TkGetButtPoints(a - 2, a, width, 0, q, q + 2);
                TkGetButtPoints(b, a, width, 0, q + 4, q + 6);
                double tri[10] = {m[0], m[1], q[0], q[1], a[0], a[1], q[6], q[7], m[0], m[1]};
                r = junta(r, TkPolygonToArea(tri, 5, rectPtr), &primeiro);
                if (!r) return 0;
                double tri2[10] = {m[2], m[3], q[2], q[3], a[0], a[1], q[4], q[5], m[2], m[3]};
                r = junta(r, TkPolygonToArea(tri2, 5, rectPtr), &primeiro);
                if (!r) return 0;
            }
        }
    }
    return r;
}

/* ================================================================ curvas */
static void bezier_em(const double c[], double t, double *x, double *y) {
    double u = 1 - t, u3 = u * u * u, t3 = t * t * t, a = 3 * t * u * u, b = 3 * t * t * u;
    *x = c[0] * u3 + c[2] * a + c[4] * b + c[6] * t3;
    *y = c[1] * u3 + c[3] * a + c[5] * b + c[7] * t3;
}
void TkBezierPoints(double control[], int numSteps, double *coordPtr) {
    for (int i = 1; i <= numSteps; i++, coordPtr += 2) bezier_em(control, (double)i / numSteps, coordPtr, coordPtr + 1);
}
void TkBezierScreenPoints(Tk_Canvas canvas, double control[], int numSteps, XPoint *xPointPtr) {
    for (int i = 1; i <= numSteps; i++, xPointPtr++) {
        double x, y;
        bezier_em(control, (double)i / numSteps, &x, &y);
        Tk_CanvasDrawableCoords(canvas, x, y, &xPointPtr->x, &xPointPtr->y);
    }
}
typedef struct curva_saida {
    Tk_Canvas c;
    XPoint *xp;
    double *dp;
    int n;
} curva_saida;
static void cs_ponto(curva_saida *s, double x, double y) {
    if (s->xp) Tk_CanvasDrawableCoords(s->c, x, y, &s->xp[s->n].x, &s->xp[s->n].y);
    if (s->dp) {
        s->dp[2 * s->n] = x;
        s->dp[2 * s->n + 1] = y;
    }
    s->n++;
}
static void cs_bezier(curva_saida *s, const double c[], int passos) {
    if (s->xp) TkBezierScreenPoints(s->c, (double *)c, passos, s->xp + s->n);
    if (s->dp) TkBezierPoints((double *)c, passos, s->dp + 2 * s->n);
    s->n += passos;
}
/* pontos de controle do segmento i da curva "true" (p aponta para o ponto do meio) */
static void controle_true(const double *p, double c[8]) {
    c[0] = 0.5 * p[-2] + 0.5 * p[0];
    c[1] = 0.5 * p[-1] + 0.5 * p[1];
    c[2] = 0.167 * p[-2] + 0.833 * p[0];
    c[3] = 0.167 * p[-1] + 0.833 * p[1];
    c[4] = 0.833 * p[0] + 0.167 * p[2];
    c[5] = 0.833 * p[1] + 0.167 * p[3];
    c[6] = 0.5 * p[0] + 0.5 * p[2];
    c[7] = 0.5 * p[1] + 0.5 * p[3];
}
int TkMakeBezierCurve(Tk_Canvas canvas, double *pointPtr, int numPoints, int numSteps, XPoint xPoints[],
                      double dblPoints[]) {
    if (!pointPtr) return 1 + numPoints * numSteps;
    curva_saida s = {canvas, xPoints, dblPoints, 0};
    int nc = 2 * numPoints, fechada = numPoints > 2 && pointPtr[0] == pointPtr[nc - 2] && pointPtr[1] == pointPtr[nc - 1];
    double c[8];
    if (fechada) {
        double viz[6] = {pointPtr[nc - 4], pointPtr[nc - 3], pointPtr[0], pointPtr[1], pointPtr[2], pointPtr[3]};
        controle_true(viz + 2, c);
        cs_ponto(&s, c[0], c[1]);
        cs_bezier(&s, c, numSteps);
    } else
        cs_ponto(&s, pointPtr[0], pointPtr[1]);
    for (int i = 2; i < numPoints; i++) {
        double *p = pointPtr + 2 * (i - 1);
        controle_true(p, c);
        if (i == 2 && !fechada) {
            c[0] = p[-2];
            c[1] = p[-1];
        }
        if (i == numPoints - 1 && !fechada) {
            c[6] = p[2];
            c[7] = p[3];
        }
        if ((c[0] == c[2] && c[1] == c[3]) || (c[6] == c[4] && c[7] == c[5])) {
            cs_ponto(&s, c[6], c[7]);
            continue;
        }
        cs_bezier(&s, c, numSteps);
    }
    if (numPoints == 2 && !fechada) cs_ponto(&s, pointPtr[2], pointPtr[3]);
    return s.n;
}
static void ps_curva(Tcl_Interp *interp, Tk_Canvas canvas, const double c[8]) {
    char b[300];
    snprintf(b, sizeof b, "%.15g %.15g %.15g %.15g %.15g %.15g curveto\n", c[2], Tk_CanvasPsY(canvas, c[3]), c[4],
             Tk_CanvasPsY(canvas, c[5]), c[6], Tk_CanvasPsY(canvas, c[7]));
    Tcl_AppendResult(interp, b, (char *)0);
}
static void ps_para(Tcl_Interp *interp, Tk_Canvas canvas, double x, double y, const char *op) {
    char b[100];
    snprintf(b, sizeof b, "%.15g %.15g %s\n", x, Tk_CanvasPsY(canvas, y), op);
    Tcl_AppendResult(interp, b, (char *)0);
}
void TkMakeBezierPostscript(Tcl_Interp *interp, Tk_Canvas canvas, double *pointPtr, int numPoints) {
    int nc = 2 * numPoints, fechada = numPoints > 2 && pointPtr[0] == pointPtr[nc - 2] && pointPtr[1] == pointPtr[nc - 1];
    double c[8];
    if (fechada) {
        double viz[6] = {pointPtr[nc - 4], pointPtr[nc - 3], pointPtr[0], pointPtr[1], pointPtr[2], pointPtr[3]};
        controle_true(viz + 2, c);
        ps_para(interp, canvas, c[0], c[1], "moveto");
        ps_curva(interp, canvas, c);
    } else
        ps_para(interp, canvas, pointPtr[0], pointPtr[1], "moveto");
    for (int i = 2; i < numPoints; i++) {
        double *p = pointPtr + 2 * (i - 1);
        controle_true(p, c);
        if (i == 2 && !fechada) {
            c[0] = p[-2];
            c[1] = p[-1];
        }
        if (i == numPoints - 1 && !fechada) {
            c[6] = p[2];
            c[7] = p[3];
        }
        ps_curva(interp, canvas, c);
    }
    if (numPoints == 2 && !fechada) ps_para(interp, canvas, pointPtr[2], pointPtr[3], "lineto");
}
int TkMakeRawCurve(Tk_Canvas canvas, double *pointPtr, int numPoints, int numSteps, XPoint xPoints[],
                   double dblPoints[]) {
    if (!pointPtr) return 1 + numPoints * numSteps;
    curva_saida s = {canvas, xPoints, dblPoints, 0};
    cs_ponto(&s, pointPtr[0], pointPtr[1]);
    double *seg = pointPtr;
    int i;
    for (i = numPoints; i >= 4; i -= 3, seg += 6) {
        if (seg[0] == seg[2] && seg[1] == seg[3] && seg[4] == seg[6] && seg[5] == seg[7]) cs_ponto(&s, seg[6], seg[7]);
        else cs_bezier(&s, seg, numSteps);
    }
    /* sobra: um ponto vira reta; dois pontos de controle fecham a curva no primeiro ponto */
    if (i == 2) cs_ponto(&s, seg[2], seg[3]);
    else if (i == 3) {
        double c[8] = {seg[0], seg[1], seg[2], seg[3], seg[4], seg[5], pointPtr[0], pointPtr[1]};
        cs_bezier(&s, c, numSteps);
    }
    return s.n;
}
void TkMakeRawCurvePostscript(Tcl_Interp *interp, Tk_Canvas canvas, double *pointPtr, int numPoints) {
    ps_para(interp, canvas, pointPtr[0], pointPtr[1], "moveto");
    double *seg = pointPtr;
    int i;
    for (i = numPoints; i >= 4; i -= 3, seg += 6) {
        if (seg[0] == seg[2] && seg[1] == seg[3] && seg[4] == seg[6] && seg[5] == seg[7])
            ps_para(interp, canvas, seg[6], seg[7], "lineto");
        else
            ps_curva(interp, canvas, seg);
    }
    if (i == 2) ps_para(interp, canvas, seg[2], seg[3], "lineto");
    else if (i == 3) {
        double c[8] = {seg[0], seg[1], seg[2], seg[3], seg[4], seg[5], pointPtr[0], pointPtr[1]};
        ps_curva(interp, canvas, c);
    }
}
void TkFillPolygon(Tk_Canvas canvas, double *coordPtr, int numPoints, Display *display, Drawable drawable, GC gc,
                   GC outlineGC) {
    XPoint pilha[100], *p = numPoints <= 100 ? pilha : (XPoint *)Tcl_Alloc((unsigned)(sizeof(XPoint) * (size_t)numPoints));
    for (int i = 0; i < numPoints; i++) Tk_CanvasDrawableCoords(canvas, coordPtr[2 * i], coordPtr[2 * i + 1], &p[i].x, &p[i].y);
    if (gc && numPoints > 3) XFillPolygon(display, drawable, gc, p, numPoints, Complex, CoordModeOrigin);
    if (outlineGC) XDrawLines(display, drawable, outlineGC, p, numPoints, CoordModeOrigin);
    if (p != pilha) Tcl_Free((char *)p);
}

/* ================================================================ PostScript */
#define PS(p) ((mos_tk13_psinfo *)(p))
static void ps_txt(Tcl_Interp *interp, const char *s) { Tcl_AppendResult(interp, s, (char *)0); }
double Tk_PostscriptY(double y, Tk_PostscriptInfo psInfo) { return PS(psInfo)->y2 - y; }
double Tk_CanvasPsY(Tk_Canvas canvas, double y) { return CV(canvas)->ps ? CV(canvas)->ps->y2 - y : -y; }
int Tk_PostscriptColor(Tcl_Interp *interp, Tk_PostscriptInfo psInfo, XColor *colorPtr) {
    mos_tk13_psinfo *ps = PS(psInfo);
    if (ps->prepass) return TCL_OK;
    char b[120];
    if (ps->colorVar) {
        const char *v = Tcl_GetVar2(interp, ps->colorVar, Tk_NameOfColor(colorPtr), 0);
        if (v) {
            ps_txt(interp, v);
            ps_txt(interp, "\n");
            return TCL_OK;
        }
    }
    double r = (colorPtr->red >> 8) / 255.0, g = (colorPtr->green >> 8) / 255.0, bl = (colorPtr->blue >> 8) / 255.0;
    /* o modo cinza/mono é resolvido pelo AdjustColor do prólogo, como no Tk */
    snprintf(b, sizeof b, "%.3f %.3f %.3f setrgbcolor AdjustColor\n", r, g, bl);
    ps_txt(interp, b);
    return TCL_OK;
}
int Tk_PostscriptFont(Tcl_Interp *interp, Tk_PostscriptInfo psInfo, Tk_Font font) {
    mos_tk13_psinfo *ps = PS(psInfo);
    char b[300];
    if (ps->fontVar) {
        const char *v = Tcl_GetVar2(interp, ps->fontVar, Tk_NameOfFont(font), 0);
        if (v) {
            int argc;
            const char **argv;
            double tam;
            if (Tcl_SplitList(interp, v, &argc, &argv) != TCL_OK) return TCL_ERROR;
            if (argc != 2 || Tcl_GetDouble(interp, argv[1], &tam) != TCL_OK) {
                Tcl_Free((char *)argv);
                mos_tk13_erro(interp, "bad font map entry for \"%s\": \"%s\"", Tk_NameOfFont(font), v);
                return TCL_ERROR;
            }
            snprintf(b, sizeof b, "/%s findfont %d scalefont%s setfont\n", argv[0], (int)tam,
                     strncasecmp(argv[0], "Symbol", 7) ? " ISOEncode" : "");
            Tcl_Free((char *)argv);
            ps_txt(interp, b);
            return TCL_OK;
        }
    }
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    int pontos = Tk_PostscriptFontName(font, &ds);
    snprintf(b, sizeof b, "/%s findfont %d scalefont%s setfont\n", Tcl_DStringValue(&ds),
             (int)(pontos * ps->escala_fonte + 0.5), strncasecmp(Tcl_DStringValue(&ds), "Symbol", 7) ? " ISOEncode" : "");
    if (ps->prepass && ps->fontes) {
        int novo;
        Tcl_CreateHashEntry(ps->fontes, Tcl_DStringValue(&ds), &novo);
    }
    Tcl_DStringFree(&ds);
    if (!ps->prepass) ps_txt(interp, b);
    return TCL_OK;
}
int Tk_PostscriptBitmap(Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psInfo, Pixmap bitmap, int startX,
                        int startY, int width, int height) {
    (void)tkwin;
    if (PS(psInfo)->prepass) return TCL_OK;
    MacDrawable *md = mos_tk13_md(bitmap);
    char b[8];
    ps_txt(interp, "<");
    int n = 0;
    for (int y = startY + height - 1; y >= startY; y--) {
        int v = 0, k = 0;
        for (int x = startX; x < startX + width; x++) {
            int bit = md && md->pix && x >= 0 && y >= 0 && x < md->w && y < md->h && md->pix[y * md->w + x] != 0;
            v = (v << 1) | bit;
            if (++k == 8) {
                if (n >= 60) {
                    ps_txt(interp, "\n");
                    n = 0;
                }
                snprintf(b, sizeof b, "%02x", v);
                ps_txt(interp, b);
                n += 2;
                v = k = 0;
            }
        }
        if (k) {
            if (n >= 60) {
                ps_txt(interp, "\n");
                n = 0;
            }
            snprintf(b, sizeof b, "%02x", (v << (8 - k)) & 0xff);
            ps_txt(interp, b);
            n += 2;
        }
    }
    ps_txt(interp, ">");
    return TCL_OK;
}
int Tk_PostscriptStipple(Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psInfo, Pixmap bitmap) {
    if (PS(psInfo)->prepass) return TCL_OK;
    int w, h;
    Tk_SizeOfBitmap(Tk_Display(tkwin), bitmap, &w, &h);
    char b[64];
    snprintf(b, sizeof b, "%d %d ", w, h);
    ps_txt(interp, b);
    if (Tk_PostscriptBitmap(interp, tkwin, psInfo, bitmap, 0, 0, w, h) != TCL_OK) return TCL_ERROR;
    ps_txt(interp, " StippleFill\n");
    return TCL_OK;
}
void Tk_PostscriptPath(Tcl_Interp *interp, Tk_PostscriptInfo psInfo, double *coordPtr, int numPoints) {
    if (PS(psInfo)->prepass) return;
    char b[100];
    for (int i = 0; i < numPoints; i++) {
        snprintf(b, sizeof b, "%.15g %.15g %s\n", coordPtr[2 * i], Tk_PostscriptY(coordPtr[2 * i + 1], psInfo),
                 i ? "lineto" : "moveto");
        ps_txt(interp, b);
    }
}
int Tk_PostscriptPhoto(Tcl_Interp *interp, Tk_PhotoImageBlock *blockPtr, Tk_PostscriptInfo psInfo, int width,
                       int height) {
    mos_tk13_psinfo *ps = PS(psInfo);
    if (ps->prepass || width <= 0 || height <= 0) return TCL_OK;
    int modo = ps->colorMode;
    char b[200];
    snprintf(b, sizeof b, "%d %d scale\n%d %d %d [%d 0 0 %d 0 %d] {<\n", width, height, width, height, modo == 2 ? 1 : 8,
             width, -height, height);
    ps_txt(interp, b);
    int n = 0;
    for (int y = 0; y < height; y++) {
        int v = 0, k = 0;
        for (int x = 0; x < width; x++) {
            const unsigned char *p = blockPtr->pixelPtr + (size_t)y * blockPtr->pitch + (size_t)x * blockPtr->pixelSize;
            int r = p[blockPtr->offset[0]], g = p[blockPtr->offset[1]], bl = p[blockPtr->offset[2]];
            int ao = blockPtr->offset[3];
            if (ao >= 0 && ao < blockPtr->pixelSize && ao != blockPtr->offset[0] && p[ao] < 255) {
                /* transparente: mistura com o branco do papel */
                int a = p[ao];
                r = (r * a + 255 * (255 - a)) / 255;
                g = (g * a + 255 * (255 - a)) / 255;
                bl = (bl * a + 255 * (255 - a)) / 255;
            }
            if (modo == 0) {
                snprintf(b, sizeof b, "%02x%02x%02x", r, g, bl);
                n += 6;
            } else {
                int cinza = (r * 77 + g * 151 + bl * 28) >> 8;
                if (modo == 2) {
                    v = (v << 1) | (cinza > 127);
                    if (++k < 8 && x + 1 < width) continue;
                    snprintf(b, sizeof b, "%02x", (v << (8 - k)) & 0xff);
                    v = k = 0;
                } else
                    snprintf(b, sizeof b, "%02x", cinza);
                n += 2;
            }
            ps_txt(interp, b);
            if (n >= 60) {
                ps_txt(interp, "\n");
                n = 0;
            }
        }
    }
    ps_txt(interp, modo == 0 ? "\n>} false 3 colorimage\n" : "\n>} image\n");
    return TCL_OK;
}
int Tk_CanvasPsColor(Tcl_Interp *interp, Tk_Canvas canvas, XColor *colorPtr) {
    return Tk_PostscriptColor(interp, (Tk_PostscriptInfo)CV(canvas)->ps, colorPtr);
}
int Tk_CanvasPsFont(Tcl_Interp *interp, Tk_Canvas canvas, Tk_Font font) {
    return Tk_PostscriptFont(interp, (Tk_PostscriptInfo)CV(canvas)->ps, font);
}
int Tk_CanvasPsBitmap(Tcl_Interp *interp, Tk_Canvas canvas, Pixmap bitmap, int x, int y, int width, int height) {
    return Tk_PostscriptBitmap(interp, CV(canvas)->tkwin, (Tk_PostscriptInfo)CV(canvas)->ps, bitmap, x, y, width,
                               height);
}
int Tk_CanvasPsStipple(Tcl_Interp *interp, Tk_Canvas canvas, Pixmap bitmap) {
    return Tk_PostscriptStipple(interp, CV(canvas)->tkwin, (Tk_PostscriptInfo)CV(canvas)->ps, bitmap);
}
void Tk_CanvasPsPath(Tcl_Interp *interp, Tk_Canvas canvas, double *coordPtr, int numPoints) {
    Tk_PostscriptPath(interp, (Tk_PostscriptInfo)CV(canvas)->ps, coordPtr, numPoints);
}
int Tk_CanvasPsOutline(Tk_Canvas canvas, Tk_Item *item, Tk_Outline *outline) {
    mos_tk13_canvas *c = CV(canvas);
    Tcl_Interp *interp = c->interp;
    double w;
    Tk_Dash *d;
    XColor *cor;
    Pixmap st;
    contorno_atual(canvas, item, outline, &w, &d, &cor, &st);
    char b[200];
    snprintf(b, sizeof b, "%.15g setlinewidth\n", w);
    ps_txt(interp, b);
    if (d->number > 0) {
        ps_txt(interp, "[");
        char *p = dash_padrao(d);
        for (int i = 0; i < d->number; i++) {
            snprintf(b, sizeof b, i ? " %d" : "%d", (unsigned char)p[i]);
            ps_txt(interp, b);
        }
        snprintf(b, sizeof b, "] %d setdash\n", outline->offset);
        ps_txt(interp, b);
    } else if (d->number < 0) {
        char l[512];
        int n = dash_converte(0, dash_padrao(d), -d->number, w);
        if (n > 0 && n <= (int)sizeof l) {
            dash_converte(l, dash_padrao(d), -d->number, w);
            ps_txt(interp, "[");
            for (int i = 0; i < n; i++) {
                snprintf(b, sizeof b, i ? " %d" : "%d", (unsigned char)l[i]);
                ps_txt(interp, b);
            }
            snprintf(b, sizeof b, "] %d setdash\n", outline->offset);
            ps_txt(interp, b);
        } else
            ps_txt(interp, "[] 0 setdash\n");
    } else
        ps_txt(interp, "[] 0 setdash\n");
    if (cor && Tk_CanvasPsColor(interp, canvas, cor) != TCL_OK) return TCL_ERROR;
    if (st != None) {
        ps_txt(interp, "StrokeClip ");
        if (Tk_CanvasPsStipple(interp, canvas, st) != TCL_OK) return TCL_ERROR;
    } else
        ps_txt(interp, "stroke\n");
    return TCL_OK;
}
