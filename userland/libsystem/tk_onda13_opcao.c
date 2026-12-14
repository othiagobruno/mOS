/*
 * mOS libSystem — Tk 8.5 (onda 13): banco de opções (option add/get), configuração de widgets nas duas
 * APIs do Tk (Tk_ConfigSpec com argv e Tk_OptionSpec com Tcl_Obj e opções salvas), distâncias de tela,
 * âncoras, justificação, relevo, estilos de ponta e junção, os ParseProc/PrintProc genéricos, os mapas
 * de estado, Tk_ParseArgv e Tk_GetScrollInfo.
 *   Mensagens de erro medidas no Tk 8.5 do macOS ("bad relief", "ambiguous relief", "bad anchor",
 *   "bad justification", "bad screen distance", "unknown option", "value for ... missing", "bad cap style",
 *   "bad join style", as do xview/yview e a regra de prioridade do banco de opções).
 */
#include "tk_onda13_int.h"

#define INT_MIN_TK (-2147483647 - 1)

/* ================================================================ banco de opções */
typedef struct elem {
    int solto;                      /* '*' antes do elemento */
    Tk_Uid nome;
} elem;
typedef struct entrada {
    elem *e;
    int n;
    Tk_Uid valor;
    int prioridade;
    long serie;
    TkMainInfo *main;
    struct entrada *prox;
} entrada;
static entrada *entradas;
static long serie;
/* cache: (janela, nome, classe) -> valor; invalidado por option add, troca de classe e morte da janela */
typedef struct cache_op {
    TkWindow *w;
    Tk_Uid nome, classe, valor;
    struct cache_op *prox;
} cache_op;
static cache_op *cache;
static void cache_limpa(TkWindow *so) {
    for (cache_op **pp = &cache; *pp;) {
        if (!so || (*pp)->w == so) {
            cache_op *c = *pp;
            *pp = c->prox;
            free(c);
        } else pp = &(*pp)->prox;
    }
}
static int parse_padrao(const char *s, elem **out) {
    int cap = 8, n = 0;
    elem *e = mos_tk13_alloc(sizeof(elem) * (size_t)cap);
    const char *p = s;
    while (*p) {
        int solto = 0;
        while (*p == '.' || *p == '*') {
            if (*p == '*') solto = 1;
            p++;
        }
        const char *ini = p;
        while (*p && *p != '.' && *p != '*') p++;
        if (p == ini) break;
        char buf[256];
        size_t k = (size_t)(p - ini) < sizeof buf - 1 ? (size_t)(p - ini) : sizeof buf - 1;
        memcpy(buf, ini, k);
        buf[k] = 0;
        if (n == cap) {
            cap *= 2;
            e = realloc(e, sizeof(elem) * (size_t)cap);
        }
        e[n].solto = solto;
        e[n].nome = Tk_GetUid(buf);
        n++;
    }
    *out = e;
    return n;
}
void Tk_AddOption(Tk_Window tkwin, const char *name, const char *value, int priority) {
    entrada *en = mos_tk13_alloc(sizeof *en);
    en->n = parse_padrao(name, &en->e);
    if (en->n == 0) {
        free(en->e);
        free(en);
        return;
    }
    en->valor = Tk_GetUid(value);
    if (priority < 0) priority = 0;
    if (priority > 100) priority = 100;
    en->prioridade = priority;
    en->serie = ++serie;
    en->main = tkwin ? TKW(tkwin)->mainPtr : 0;
    en->prox = entradas;
    entradas = en;
    cache_limpa(0);
}
/* níveis da janela: [0] = janela principal (nome da aplicação e classe) ... [n-1] = a janela */
static int niveis(TkWindow *w, Tk_Uid *nomes, Tk_Uid *classes, int max) {
    TkWindow *pilha[128];
    int n = 0;
    for (TkWindow *p = w; p && n < 128; p = p->parentPtr) {
        pilha[n++] = p;
        if (p->mainPtr && p == p->mainPtr->winPtr) break;
    }
    int k = 0;
    for (int i = n - 1; i >= 0 && k < max; i--, k++) {
        TkWindow *p = pilha[i];
        nomes[k] = p->nameUid;
        classes[k] = p->classUid;
    }
    return k;
}
static int casa_nivel(Tk_Uid e, Tk_Uid nome, Tk_Uid classe) { return e == nome || e == classe; }
static int casa(const entrada *en, int i, Tk_Uid *nomes, Tk_Uid *classes, int nn, int j, Tk_Uid nome_op, Tk_Uid classe_op) {
    if (i == en->n - 1) {
        /* último elemento: o nome ou a classe da opção, depois de consumir todos os níveis */
        if (!casa_nivel(en->e[i].nome, nome_op, classe_op)) return 0;
        return j == nn || (en->e[i].solto && j <= nn);
    }
    if (j >= nn) return 0;
    if (casa_nivel(en->e[i].nome, nomes[j], classes[j]) && casa(en, i + 1, nomes, classes, nn, j + 1, nome_op, classe_op)) return 1;
    if (en->e[i].solto) return casa(en, i, nomes, classes, nn, j + 1, nome_op, classe_op);
    return 0;
}
static int casa_entrada(const entrada *en, Tk_Uid *nomes, Tk_Uid *classes, int nn, Tk_Uid nome_op, Tk_Uid classe_op) {
    /* o primeiro elemento sem '*' é preso à janela principal */
    if (en->e[0].solto || en->n == 1) {
        if (en->n == 1) return casa_nivel(en->e[0].nome, nome_op, classe_op) && (en->e[0].solto || nn == 0);
        for (int j = 0; j <= nn; j++)
            if (casa(en, 0, nomes, classes, nn, j, nome_op, classe_op)) return 1;
        return 0;
    }
    return casa(en, 0, nomes, classes, nn, 0, nome_op, classe_op);
}
Tk_Uid Tk_GetOption(Tk_Window tkwin, const char *name, const char *className) {
    TkWindow *w = TKW(tkwin);
    Tk_Uid n = Tk_GetUid(name), c = className ? Tk_GetUid(className) : 0;
    for (cache_op *k = cache; k; k = k->prox)
        if (k->w == w && k->nome == n && k->classe == c) return k->valor;
    Tk_Uid nomes[128], classes[128];
    int nn = niveis(w, nomes, classes, 128);
    entrada *melhor = 0;
    for (entrada *en = entradas; en; en = en->prox) {
        if (en->main && w->mainPtr && en->main != w->mainPtr) continue;
        if (!casa_entrada(en, nomes, classes, nn, n, c ? c : n)) continue;
        if (!melhor || en->prioridade > melhor->prioridade
            || (en->prioridade == melhor->prioridade && en->serie > melhor->serie))
            melhor = en;
    }
    cache_op *k = mos_tk13_alloc(sizeof *k);
    k->w = w;
    k->nome = n;
    k->classe = c;
    k->valor = melhor ? melhor->valor : 0;
    k->prox = cache;
    cache = k;
    return k->valor;
}
const char *mos_tk13_opcao_db(TkWindow *w, const char *nome, const char *classe) {
    return Tk_GetOption((Tk_Window)w, nome, classe);
}
static void limpa_subarvore(TkWindow *w) {
    cache_limpa(w);
    for (TkWindow *c = w->childList; c; c = c->nextPtr) limpa_subarvore(c);
}
void TkOptionClassChanged(TkWindow *winPtr) { limpa_subarvore(winPtr); }
void TkOptionDeadWindow(TkWindow *winPtr) {
    cache_limpa(winPtr);
    /* a janela principal leva junto as opções da aplicação */
    if (winPtr->mainPtr && winPtr->mainPtr->winPtr == winPtr)
        for (entrada **pp = &entradas; *pp;) {
            if ((*pp)->main == winPtr->mainPtr) {
                entrada *e = *pp;
                *pp = e->prox;
                free(e->e);
                free(e);
            } else pp = &(*pp)->prox;
        }
}
/* usados pelo comando "option" (tk_onda13_cmds.c) */
void mos_tk13_opcao_limpa(TkMainInfo *m) {
    for (entrada **pp = &entradas; *pp;) {
        if (!m || (*pp)->main == m || !(*pp)->main) {
            entrada *e = *pp;
            *pp = e->prox;
            free(e->e);
            free(e);
        } else pp = &(*pp)->prox;
    }
    cache_limpa(0);
}

/* ================================================================ distâncias de tela */
static double px_por_mm(Tk_Window tkwin) {
    Screen *s = Tk_Screen(tkwin);
    if (!s || WidthMMOfScreen(s) <= 0) return 72.0 / 25.4;
    return (double)WidthOfScreen(s) / (double)WidthMMOfScreen(s);
}
/* número com sufixo opcional c, i, m ou p; *mm recebe milímetros (sem sufixo: pixels convertidos) */
static int distancia(const char *s, Tk_Window tkwin, double *px) {
    char *fim;
    double d = strtod(s, &fim);
    if (fim == s) return 0;
    while (*fim == ' ' || *fim == '\t') fim++;
    double mm;
    switch (*fim) {
    case 0: *px = d; return 1;
    case 'c': mm = d * 10; fim++; break;
    case 'i': mm = d * 25.4; fim++; break;
    case 'm': mm = d; fim++; break;
    case 'p': mm = d * 25.4 / 72.0; fim++; break;
    default: return 0;
    }
    while (*fim == ' ' || *fim == '\t') fim++;
    if (*fim) return 0;
    *px = mm * px_por_mm(tkwin);
    return 1;
}
static int erro_distancia(Tcl_Interp *interp, const char *s) {
    if (interp) mos_tk13_erro(interp, "bad screen distance \"%s\"", s);
    return TCL_ERROR;
}
static int arredonda(double d) { return (int)(d < 0 ? d - 0.5 : d + 0.5); }
int Tk_GetPixels(Tcl_Interp *interp, Tk_Window tkwin, const char *str, int *intPtr) {
    double d;
    if (!distancia(str, tkwin, &d)) return erro_distancia(interp, str);
    *intPtr = arredonda(d);
    return TCL_OK;
}
int Tk_GetPixelsFromObj(Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr, int *intPtr) {
    return Tk_GetPixels(interp, tkwin, Tcl_GetString(objPtr), intPtr);
}
int mos_tk13_pixels_double(Tcl_Interp *interp, Tk_Window tkwin, const char *str, double *d) {
    if (!distancia(str, tkwin, d)) return erro_distancia(interp, str);
    return TCL_OK;
}
int Tk_GetScreenMM(Tcl_Interp *interp, Tk_Window tkwin, const char *str, double *doublePtr) {
    double px;
    if (!distancia(str, tkwin, &px)) return erro_distancia(interp, str);
    *doublePtr = px / px_por_mm(tkwin);
    return TCL_OK;
}
int Tk_GetMMFromObj(Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr, double *doublePtr) {
    return Tk_GetScreenMM(interp, tkwin, Tcl_GetString(objPtr), doublePtr);
}

/* ================================================================ tabelas de nomes */
static int por_prefixo(Tcl_Interp *interp, const char *s, const char *const *nomes, const char *oque, const char *lista,
                       int *idx) {
    size_t n = strlen(s);
    int achou = -1, k = 0;
    for (int i = 0; nomes[i]; i++) {
        if (!strcmp(s, nomes[i])) {
            *idx = i;
            return TCL_OK;
        }
        if (n && !strncmp(s, nomes[i], n)) {
            achou = i;
            k++;
        }
    }
    if (k == 1) {
        *idx = achou;
        return TCL_OK;
    }
    if (interp) mos_tk13_erro(interp, "%s %s \"%s\": must be %s", k > 1 ? "ambiguous" : "bad", oque, s, lista);
    return TCL_ERROR;
}
static const char *const nomes_relevo[] = {"flat", "groove", "raised", "ridge", "solid", "sunken", 0};
static const int val_relevo[] = {TK_RELIEF_FLAT, TK_RELIEF_GROOVE, TK_RELIEF_RAISED, TK_RELIEF_RIDGE, TK_RELIEF_SOLID,
                                 TK_RELIEF_SUNKEN};
int Tk_GetRelief(Tcl_Interp *interp, const char *name, int *reliefPtr) {
    int i;
    if (por_prefixo(interp, name, nomes_relevo, "relief", "flat, groove, raised, ridge, solid, or sunken", &i) != TCL_OK)
        return TCL_ERROR;
    *reliefPtr = val_relevo[i];
    return TCL_OK;
}
int Tk_GetReliefFromObj(Tcl_Interp *interp, Tcl_Obj *objPtr, int *resultPtr) {
    return Tk_GetRelief(interp, Tcl_GetString(objPtr), resultPtr);
}
const char *Tk_NameOfRelief(int relief) {
    for (int i = 0; nomes_relevo[i]; i++)
        if (val_relevo[i] == relief) return nomes_relevo[i];
    if (relief == TK_RELIEF_NULL) return "";
    return "unknown relief";
}
static const char *const nomes_ancora[] = {"n", "ne", "e", "se", "s", "sw", "w", "nw", "center", 0};
int Tk_GetAnchor(Tcl_Interp *interp, const char *str, Tk_Anchor *anchorPtr) {
    for (int i = 0; nomes_ancora[i]; i++)
        if (!strcmp(str, nomes_ancora[i]) || (i == 8 && str[0] == 'c' && !strncmp(str, "center", strlen(str)))) {
            *anchorPtr = (Tk_Anchor)i;
            return TCL_OK;
        }
    if (interp) mos_tk13_erro(interp, "bad anchor \"%s\": must be n, ne, e, se, s, sw, w, nw, or center", str);
    return TCL_ERROR;
}
int Tk_GetAnchorFromObj(Tcl_Interp *interp, Tcl_Obj *objPtr, Tk_Anchor *anchorPtr) {
    return Tk_GetAnchor(interp, Tcl_GetString(objPtr), anchorPtr);
}
const char *Tk_NameOfAnchor(Tk_Anchor anchor) {
    if ((int)anchor >= 0 && (int)anchor <= 8) return nomes_ancora[anchor];
    return "unknown anchor position";
}
static const char *const nomes_just[] = {"left", "right", "center", 0};
int Tk_GetJustify(Tcl_Interp *interp, const char *str, Tk_Justify *justifyPtr) {
    size_t n = strlen(str);
    for (int i = 0; nomes_just[i]; i++)
        if (n && !strncmp(str, nomes_just[i], n)) {
            *justifyPtr = (Tk_Justify)i;
            return TCL_OK;
        }
    if (interp) mos_tk13_erro(interp, "bad justification \"%s\": must be left, right, or center", str);
    return TCL_ERROR;
}
int Tk_GetJustifyFromObj(Tcl_Interp *interp, Tcl_Obj *objPtr, Tk_Justify *justifyPtr) {
    return Tk_GetJustify(interp, Tcl_GetString(objPtr), justifyPtr);
}
const char *Tk_NameOfJustify(Tk_Justify justify) {
    if ((int)justify >= 0 && (int)justify <= 2) return nomes_just[justify];
    return "unknown justification style";
}
int Tk_GetCapStyle(Tcl_Interp *interp, const char *str, int *capPtr) {
    size_t n = strlen(str);
    if (n && !strncmp(str, "butt", n)) *capPtr = CapButt;
    else if (n && !strncmp(str, "projecting", n)) *capPtr = CapProjecting;
    else if (n && !strncmp(str, "round", n)) *capPtr = CapRound;
    else {
        if (interp) mos_tk13_erro(interp, "bad cap style \"%s\": must be butt, projecting, or round", str);
        return TCL_ERROR;
    }
    return TCL_OK;
}
const char *Tk_NameOfCapStyle(int cap) {
    switch (cap) {
    case CapButt: return "butt";
    case CapProjecting: return "projecting";
    case CapRound: return "round";
    }
    return "unknown cap style";
}
int Tk_GetJoinStyle(Tcl_Interp *interp, const char *str, int *joinPtr) {
    size_t n = strlen(str);
    if (n && !strncmp(str, "bevel", n)) *joinPtr = JoinBevel;
    else if (n && !strncmp(str, "miter", n)) *joinPtr = JoinMiter;
    else if (n && !strncmp(str, "round", n)) *joinPtr = JoinRound;
    else {
        if (interp) mos_tk13_erro(interp, "bad join style \"%s\": must be bevel, miter, or round", str);
        return TCL_ERROR;
    }
    return TCL_OK;
}
const char *Tk_NameOfJoinStyle(int join) {
    switch (join) {
    case JoinBevel: return "bevel";
    case JoinMiter: return "miter";
    case JoinRound: return "round";
    }
    return "unknown join style";
}

/* ================================================================ mapas de estado */
int TkFindStateNum(Tcl_Interp *interp, const char *option, const TkStateMap *mapPtr, const char *strKey) {
    const TkStateMap *m;
    for (m = mapPtr; m->strKey; m++)
        if (!strcmp(strKey, m->strKey)) return m->numKey;
    if (interp) {
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "bad ", option, " value \"", strKey, "\": must be ", mapPtr->strKey, (char *)0);
        for (m = mapPtr + 1; m->strKey; m++)
            Tcl_AppendResult(interp, m[1].strKey ? ", " : ", or ", m->strKey, (char *)0);
    }
    return m->numKey;
}
int TkFindStateNumObj(Tcl_Interp *interp, Tcl_Obj *optionPtr, const TkStateMap *mapPtr, Tcl_Obj *keyPtr) {
    return TkFindStateNum(interp, Tcl_GetString(optionPtr), mapPtr, Tcl_GetString(keyPtr));
}
char *TkFindStateString(const TkStateMap *mapPtr, int numKey) {
    for (; mapPtr->strKey; mapPtr++)
        if (mapPtr->numKey == numKey) return (char *)mapPtr->strKey;
    return 0;
}

/* ================================================================ ParseProc / PrintProc */
int TkStateParseProc(ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec,
                     int offset) {
    (void)tkwin;
    int flags = (int)(intptr_t)clientData;
    Tk_State *st = (Tk_State *)(widgRec + offset);
    size_t n = value ? strlen(value) : 0;
    if (!n) {
        *st = TK_STATE_NULL;
        return TCL_OK;
    }
    if (value[0] == 'a' && (flags & 1) && !strncmp(value, "active", n)) *st = TK_STATE_ACTIVE;
    else if (value[0] == 'd' && !strncmp(value, "disabled", n)) *st = TK_STATE_DISABLED;
    else if (value[0] == 'h' && (flags & 2) && !strncmp(value, "hidden", n)) *st = TK_STATE_HIDDEN;
    else if (value[0] == 'n' && !strncmp(value, "normal", n)) *st = TK_STATE_NORMAL;
    else {
        Tcl_AppendResult(interp, "bad ", (flags & 4) ? "-default" : "state", " value \"", value, "\": must be ",
                         (char *)0);
        if (flags & 1) Tcl_AppendResult(interp, "active, ", (char *)0);
        Tcl_AppendResult(interp, "disabled, ", (char *)0);
        if (flags & 2) Tcl_AppendResult(interp, "hidden, ", (char *)0);
        Tcl_AppendResult(interp, (flags & 3) ? "or normal" : "or normal", (char *)0);
        *st = TK_STATE_NORMAL;
        return TCL_ERROR;
    }
    return TCL_OK;
}
char *TkStatePrintProc(ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr) {
    (void)clientData; (void)tkwin;
    *freeProcPtr = 0;
    switch (*(Tk_State *)(widgRec + offset)) {
    case TK_STATE_NORMAL: return "normal";
    case TK_STATE_DISABLED: return "disabled";
    case TK_STATE_HIDDEN: return "hidden";
    case TK_STATE_ACTIVE: return "active";
    default: return "";
    }
}
int TkOrientParseProc(ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec,
                      int offset) {
    (void)clientData; (void)tkwin;
    int *o = (int *)(widgRec + offset);
    size_t n = value ? strlen(value) : 0;
    if (!n) {
        *o = 0;
        return TCL_OK;
    }
    if (!strncmp(value, "horizontal", n)) *o = 0;
    else if (!strncmp(value, "vertical", n)) *o = 1;
    else {
        Tcl_AppendResult(interp, "bad orientation \"", value, "\": must be vertical or horizontal", (char *)0);
        *o = 0;
        return TCL_ERROR;
    }
    return TCL_OK;
}
char *TkOrientPrintProc(ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr) {
    (void)clientData; (void)tkwin;
    *freeProcPtr = 0;
    return *(int *)(widgRec + offset) ? "vertical" : "horizontal";
}
static const struct { const char *n; int f; } ancoras_off[] = {
    {"n", TK_OFFSET_CENTER | TK_OFFSET_TOP}, {"ne", TK_OFFSET_RIGHT | TK_OFFSET_TOP},
    {"e", TK_OFFSET_RIGHT | TK_OFFSET_MIDDLE}, {"se", TK_OFFSET_RIGHT | TK_OFFSET_BOTTOM},
    {"s", TK_OFFSET_CENTER | TK_OFFSET_BOTTOM}, {"sw", TK_OFFSET_LEFT | TK_OFFSET_BOTTOM},
    {"w", TK_OFFSET_LEFT | TK_OFFSET_MIDDLE}, {"nw", TK_OFFSET_LEFT | TK_OFFSET_TOP},
    {"center", TK_OFFSET_CENTER | TK_OFFSET_MIDDLE}, {0, 0}};
int TkOffsetParseProc(ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec,
                      int offset) {
    int cf = (int)(intptr_t)clientData;
    Tk_TSOffset ts = {0, 0, 0}, *dst = (Tk_TSOffset *)(widgRec + offset);
    if (!value || !*value) {
        ts.flags = TK_OFFSET_CENTER | TK_OFFSET_MIDDLE;
        *dst = ts;
        return TCL_OK;
    }
    const char *p = value;
    if (*p == '#') {
        if (!(cf & TK_OFFSET_RELATIVE)) goto ruim;
        ts.flags = TK_OFFSET_RELATIVE;
        p++;
    } else
        for (int i = 0; ancoras_off[i].n; i++)
            if (!strcmp(p, ancoras_off[i].n)) {
                ts.flags = ancoras_off[i].f;
                *dst = ts;
                return TCL_OK;
            }
    const char *virg = strchr(p, ',');
    if (!virg) {
        if (cf & TK_OFFSET_INDEX) {
            char *fim;
            long v = strtol(p, &fim, 0);
            if (fim == p || *fim) {
                if (!strcmp(p, "end")) v = 2147483647L;
                else goto ruim;
            }
            ts.flags = (int)v | TK_OFFSET_INDEX;
            *dst = ts;
            return TCL_OK;
        }
        goto ruim;
    }
    char xs[64];
    size_t k = (size_t)(virg - p) < sizeof xs - 1 ? (size_t)(virg - p) : sizeof xs - 1;
    memcpy(xs, p, k);
    xs[k] = 0;
    if (Tk_GetPixels(interp, tkwin, xs, &ts.xoffset) != TCL_OK) return TCL_ERROR;
    if (Tk_GetPixels(interp, tkwin, virg + 1, &ts.yoffset) != TCL_OK) return TCL_ERROR;
    *dst = ts;
    return TCL_OK;
ruim:
    Tcl_ResetResult(interp);
    Tcl_AppendResult(interp, "bad offset \"", value, "\": expected \"x,y\"", (char *)0);
    if (cf & TK_OFFSET_RELATIVE) Tcl_AppendResult(interp, ", \"#x,y\"", (char *)0);
    if (cf & TK_OFFSET_INDEX) Tcl_AppendResult(interp, ", <index>", (char *)0);
    Tcl_AppendResult(interp, ", n, ne, e, se, s, sw, w, nw, or center", (char *)0);
    return TCL_ERROR;
}
char *TkOffsetPrintProc(ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr) {
    (void)clientData; (void)tkwin;
    Tk_TSOffset *ts = (Tk_TSOffset *)(widgRec + offset);
    *freeProcPtr = 0;
    if (ts->flags & TK_OFFSET_INDEX) {
        if (ts->flags >= 2147483647) return "end";
        char *b = Tcl_Alloc(32);
        snprintf(b, 32, "%d", ts->flags & ~TK_OFFSET_INDEX);
        *freeProcPtr = TCL_DYNAMIC;
        return b;
    }
    int f = ts->flags & ~TK_OFFSET_RELATIVE;
    for (int i = 0; ancoras_off[i].n; i++)
        if (f == ancoras_off[i].f && !(ts->flags & TK_OFFSET_RELATIVE)) return (char *)ancoras_off[i].n;
    char *b = Tcl_Alloc(64);
    snprintf(b, 64, "%s%d,%d", (ts->flags & TK_OFFSET_RELATIVE) ? "#" : "", ts->xoffset, ts->yoffset);
    *freeProcPtr = TCL_DYNAMIC;
    return b;
}
int TkPixelParseProc(ClientData clientData, Tcl_Interp *interp, Tk_Window tkwin, const char *value, char *widgRec,
                     int offset) {
    double *d = (double *)(widgRec + offset);
    if (mos_tk13_pixels_double(interp, tkwin, value, d) != TCL_OK) return TCL_ERROR;
    if (!clientData && *d < 0.0) {
        Tcl_ResetResult(interp);
        return erro_distancia(interp, value);
    }
    return TCL_OK;
}
char *TkPixelPrintProc(ClientData clientData, Tk_Window tkwin, char *widgRec, int offset, Tcl_FreeProc **freeProcPtr) {
    (void)clientData; (void)tkwin;
    char *b = Tcl_Alloc(TCL_DOUBLE_SPACE);
    Tcl_PrintDouble(0, *(double *)(widgRec + offset), b);
    *freeProcPtr = TCL_DYNAMIC;
    return b;
}

/* ================================================================ Tk_ConfigSpec (API antiga, argv) */
static int casa_argv(const char *dado, const char *nome) {
    size_t n = strlen(dado);
    return n > 0 && !strncmp(dado, nome, n);
}
static Tk_ConfigSpec *acha_spec(Tcl_Interp *interp, Tk_ConfigSpec *specs, const char *nome, int need, int hate) {
    Tk_ConfigSpec *achou = 0;
    for (Tk_ConfigSpec *s = specs; s->type != TK_CONFIG_END; s++) {
        if (!s->argvName || (s->specFlags & need) != need || (s->specFlags & hate)) continue;
        if (!strcmp(s->argvName, nome)) {
            achou = s;
            break;
        }
        if (casa_argv(nome, s->argvName)) {
            if (achou) {
                if (interp) mos_tk13_erro(interp, "ambiguous option \"%s\"", nome);
                return 0;
            }
            achou = s;
        }
    }
    if (!achou) {
        if (interp) mos_tk13_erro(interp, "unknown option \"%s\"", nome);
        return 0;
    }
    if (achou->type == TK_CONFIG_SYNONYM) {
        for (Tk_ConfigSpec *s = specs; s->type != TK_CONFIG_END; s++)
            if (s->type != TK_CONFIG_SYNONYM && s->dbName == achou->dbName && s->dbName && achou->dbName
                && (s->specFlags & need) == need && !(s->specFlags & hate))
                return s;
        for (Tk_ConfigSpec *s = specs; s->type != TK_CONFIG_END; s++)
            if (s->type != TK_CONFIG_SYNONYM && s->dbName && achou->dbName && !strcmp(s->dbName, achou->dbName)) return s;
        if (interp) mos_tk13_erro(interp, "couldn't find synonym for option \"%s\"", nome);
        return 0;
    }
    return achou;
}
static int poe_valor(Tcl_Interp *interp, Tk_Window tkwin, Tk_ConfigSpec *s, const char *v, char *rec, int pega_uid) {
    char *p = rec + s->offset;
    int nulo = (s->specFlags & TK_CONFIG_NULL_OK) && (!v || !*v);
    (void)pega_uid;
    switch (s->type) {
    case TK_CONFIG_BOOLEAN: return Tcl_GetBoolean(interp, v, (int *)p);
    case TK_CONFIG_INT: return Tcl_GetInt(interp, v, (int *)p);
    case TK_CONFIG_DOUBLE: return Tcl_GetDouble(interp, v, (double *)p);
    case TK_CONFIG_STRING: {
        char *velho = *(char **)p, *novo = nulo ? 0 : Tcl_Alloc((unsigned)strlen(v) + 1);
        if (novo) memcpy(novo, v, strlen(v) + 1);
        if (velho) Tcl_Free(velho);
        *(char **)p = novo;
        return TCL_OK;
    }
    case TK_CONFIG_UID: *(Tk_Uid *)p = nulo ? 0 : Tk_GetUid(v); return TCL_OK;
    case TK_CONFIG_COLOR: {
        XColor *n = 0;
        if (!nulo && !(n = Tk_GetColor(interp, tkwin, Tk_GetUid(v)))) return TCL_ERROR;
        if (*(XColor **)p) Tk_FreeColor(*(XColor **)p);
        *(XColor **)p = n;
        return TCL_OK;
    }
    case TK_CONFIG_FONT: {
        Tk_Font n = 0;
        if (!nulo && !(n = Tk_GetFont(interp, tkwin, v))) return TCL_ERROR;
        if (*(Tk_Font *)p) Tk_FreeFont(*(Tk_Font *)p);
        *(Tk_Font *)p = n;
        return TCL_OK;
    }
    case TK_CONFIG_BITMAP: {
        Pixmap n = None;
        if (!nulo && (n = Tk_GetBitmap(interp, tkwin, v)) == None) return TCL_ERROR;
        if (*(Pixmap *)p != None) Tk_FreeBitmap(Tk_Display(tkwin), *(Pixmap *)p);
        *(Pixmap *)p = n;
        return TCL_OK;
    }
    case TK_CONFIG_BORDER: {
        Tk_3DBorder n = 0;
        if (!nulo && !(n = Tk_Get3DBorder(interp, tkwin, Tk_GetUid(v)))) return TCL_ERROR;
        if (*(Tk_3DBorder *)p) Tk_Free3DBorder(*(Tk_3DBorder *)p);
        *(Tk_3DBorder *)p = n;
        return TCL_OK;
    }
    case TK_CONFIG_RELIEF:
        if (nulo) {
            *(int *)p = TK_RELIEF_NULL;
            return TCL_OK;
        }
        return Tk_GetRelief(interp, v, (int *)p);
    case TK_CONFIG_CURSOR:
    case TK_CONFIG_ACTIVE_CURSOR: {
        Tk_Cursor n = None;
        if (!nulo && (n = Tk_GetCursor(interp, tkwin, Tk_GetUid(v))) == None) return TCL_ERROR;
        if (*(Tk_Cursor *)p != None) Tk_FreeCursor(Tk_Display(tkwin), *(Tk_Cursor *)p);
        *(Tk_Cursor *)p = n;
        if (s->type == TK_CONFIG_ACTIVE_CURSOR) {
            if (n != None) Tk_DefineCursor(tkwin, n);
            else Tk_UndefineCursor(tkwin);
        }
        return TCL_OK;
    }
    case TK_CONFIG_JUSTIFY: return Tk_GetJustify(interp, v, (Tk_Justify *)p);
    case TK_CONFIG_ANCHOR: return Tk_GetAnchor(interp, v, (Tk_Anchor *)p);
    case TK_CONFIG_CAP_STYLE: return Tk_GetCapStyle(interp, v, (int *)p);
    case TK_CONFIG_JOIN_STYLE: return Tk_GetJoinStyle(interp, v, (int *)p);
    case TK_CONFIG_PIXELS:
        if (nulo) {
            *(int *)p = 0;
            return TCL_OK;
        }
        return Tk_GetPixels(interp, tkwin, v, (int *)p);
    case TK_CONFIG_MM: return Tk_GetScreenMM(interp, tkwin, v, (double *)p);
    case TK_CONFIG_WINDOW: {
        Tk_Window n = 0;
        if (!nulo && !(n = Tk_NameToWindow(interp, v, tkwin))) return TCL_ERROR;
        *(Tk_Window *)p = n;
        return TCL_OK;
    }
    case TK_CONFIG_CUSTOM:
        return s->customPtr->parseProc(s->customPtr->clientData, interp, tkwin, v, rec, s->offset);
    default:
        if (interp) mos_tk13_erro(interp, "bad config table: unknown type %d", s->type);
        return TCL_ERROR;
    }
}
static void contexto_erro(Tcl_Interp *interp, const char *opcao) {
    char b[128];
    snprintf(b, sizeof b, "\n    (processing \"%.40s\" option)", opcao);
    Tcl_AddErrorInfo(interp, b);
}
static int hate_flags(Tk_Window tkwin) {
    return (tkwin && Tk_Depth(tkwin) <= 1) ? TK_CONFIG_COLOR_ONLY : TK_CONFIG_MONO_ONLY;
}
int Tk_ConfigureWidget(Tcl_Interp *interp, Tk_Window tkwin, Tk_ConfigSpec *specs, int argc, const char **argv,
                       char *widgRec, int flags) {
    int need = flags & ~(TK_CONFIG_USER_BIT - 1), hate = hate_flags(tkwin);
    if (!tkwin) hate = TK_CONFIG_MONO_ONLY;
    for (Tk_ConfigSpec *s = specs; s->type != TK_CONFIG_END; s++) {
        if (s->dbName) s->dbName = Tk_GetUid(s->dbName);
        if (s->dbClass) s->dbClass = Tk_GetUid(s->dbClass);
        if (s->defValue) s->defValue = Tk_GetUid(s->defValue);
        s->specFlags &= ~TK_CONFIG_OPTION_SPECIFIED;
    }
    for (int i = 0; i < argc; i += 2) {
        Tk_ConfigSpec *s = acha_spec(interp, specs, argv[i], need, hate);
        if (!s) return TCL_ERROR;
        if (i + 1 >= argc) {
            mos_tk13_erro(interp, "value for \"%s\" missing", argv[i]);
            return TCL_ERROR;
        }
        if (poe_valor(interp, tkwin, s, argv[i + 1], widgRec, 0) != TCL_OK) {
            contexto_erro(interp, s->argvName);
            return TCL_ERROR;
        }
        s->specFlags |= TK_CONFIG_OPTION_SPECIFIED;
    }
    if (!(flags & TK_CONFIG_ARGV_ONLY))
        for (Tk_ConfigSpec *s = specs; s->type != TK_CONFIG_END; s++) {
            if ((s->specFlags & TK_CONFIG_OPTION_SPECIFIED) || !s->argvName || s->type == TK_CONFIG_SYNONYM) continue;
            if ((s->specFlags & need) != need || (s->specFlags & hate)) continue;
            const char *v = 0;
            if (s->dbName && tkwin) v = Tk_GetOption(tkwin, s->dbName, s->dbClass);
            if (v) {
                if (poe_valor(interp, tkwin, s, v, widgRec, 0) != TCL_OK) {
                    char b[200];
                    snprintf(b, sizeof b, "\n    (%s \"%.50s\" in widget \"%.50s\")", "database entry for", s->dbName,
                             Tk_PathName(tkwin));
                    Tcl_AddErrorInfo(interp, b);
                    return TCL_ERROR;
                }
            } else if (s->defValue && !(s->specFlags & TK_CONFIG_DONT_SET_DEFAULT)) {
                if (poe_valor(interp, tkwin, s, s->defValue, widgRec, 0) != TCL_OK) {
                    char b[200];
                    snprintf(b, sizeof b, "\n    (%s \"%.50s\" in widget \"%.50s\")", "default value for",
                             s->dbName ? s->dbName : s->argvName, Tk_PathName(tkwin));
                    Tcl_AddErrorInfo(interp, b);
                    return TCL_ERROR;
                }
            }
        }
    return TCL_OK;
}
/* valor atual em texto; *liberar diz se o chamador libera com Tcl_Free */
static const char *valor_texto(Tk_Window tkwin, Tk_ConfigSpec *s, char *rec, char *buf, Tcl_FreeProc **fp) {
    char *p = rec + s->offset;
    *fp = 0;
    switch (s->type) {
    case TK_CONFIG_BOOLEAN: return *(int *)p ? "1" : "0";
    case TK_CONFIG_INT: snprintf(buf, 200, "%d", *(int *)p); return buf;
    case TK_CONFIG_DOUBLE: Tcl_PrintDouble(0, *(double *)p, buf); return buf;
    case TK_CONFIG_STRING: return *(char **)p ? *(char **)p : "";
    case TK_CONFIG_UID: return *(Tk_Uid *)p ? *(Tk_Uid *)p : "";
    case TK_CONFIG_COLOR: return *(XColor **)p ? Tk_NameOfColor(*(XColor **)p) : "";
    case TK_CONFIG_FONT: return *(Tk_Font *)p ? Tk_NameOfFont(*(Tk_Font *)p) : "";
    case TK_CONFIG_BITMAP: return *(Pixmap *)p != None ? Tk_NameOfBitmap(Tk_Display(tkwin), *(Pixmap *)p) : "";
    case TK_CONFIG_BORDER: return *(Tk_3DBorder *)p ? Tk_NameOf3DBorder(*(Tk_3DBorder *)p) : "";
    case TK_CONFIG_RELIEF: return Tk_NameOfRelief(*(int *)p);
    case TK_CONFIG_CURSOR:
    case TK_CONFIG_ACTIVE_CURSOR: return *(Tk_Cursor *)p != None ? Tk_NameOfCursor(Tk_Display(tkwin), *(Tk_Cursor *)p) : "";
    case TK_CONFIG_JUSTIFY: return Tk_NameOfJustify(*(Tk_Justify *)p);
    case TK_CONFIG_ANCHOR: return Tk_NameOfAnchor(*(Tk_Anchor *)p);
    case TK_CONFIG_CAP_STYLE: return Tk_NameOfCapStyle(*(int *)p);
    case TK_CONFIG_JOIN_STYLE: return Tk_NameOfJoinStyle(*(int *)p);
    case TK_CONFIG_PIXELS: snprintf(buf, 200, "%d", *(int *)p); return buf;
    case TK_CONFIG_MM: Tcl_PrintDouble(0, *(double *)p, buf); return buf;
    case TK_CONFIG_WINDOW: return *(Tk_Window *)p ? Tk_PathName(*(Tk_Window *)p) : "";
    case TK_CONFIG_CUSTOM: {
        char *r = s->customPtr->printProc(s->customPtr->clientData, tkwin, rec, s->offset, fp);
        return r ? r : "";
    }
    }
    return "?? unknown type ??";
}
static void libera_texto(const char *s, Tcl_FreeProc *fp) {
    if (!fp) return;
    if (fp == TCL_DYNAMIC || fp == (Tcl_FreeProc *)free) Tcl_Free((char *)s);
    else if (fp != TCL_STATIC && fp != TCL_VOLATILE) fp((char *)s);
}
static Tcl_Obj *info_spec(Tk_Window tkwin, Tk_ConfigSpec *s, char *rec) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(s->argvName, -1));
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(s->dbName ? s->dbName : "", -1));
    if (s->type == TK_CONFIG_SYNONYM) return l;
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(s->dbClass ? s->dbClass : "", -1));
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(s->defValue ? s->defValue : "", -1));
    char buf[200];
    Tcl_FreeProc *fp;
    const char *v = valor_texto(tkwin, s, rec, buf, &fp);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(v, -1));
    libera_texto(v, fp);
    return l;
}
int Tk_ConfigureInfo(Tcl_Interp *interp, Tk_Window tkwin, Tk_ConfigSpec *specs, char *widgRec, const char *argvName,
                     int flags) {
    int need = flags & ~(TK_CONFIG_USER_BIT - 1), hate = hate_flags(tkwin);
    if (argvName) {
        /* o sinônimo mostra a própria entrada (nome curto e dbName) */
        Tk_ConfigSpec *achou = 0;
        for (Tk_ConfigSpec *s = specs; s->type != TK_CONFIG_END; s++)
            if (s->argvName && !strcmp(s->argvName, argvName)) achou = s;
        Tk_ConfigSpec *s = achou && achou->type != TK_CONFIG_SYNONYM ? achou : acha_spec(interp, specs, argvName, need, hate);
        if (!s) return TCL_ERROR;
        Tcl_SetObjResult(interp, info_spec(tkwin, s, widgRec));
        return TCL_OK;
    }
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    for (Tk_ConfigSpec *s = specs; s->type != TK_CONFIG_END; s++) {
        if (!s->argvName || (s->specFlags & need) != need || (s->specFlags & hate)) continue;
        Tcl_ListObjAppendElement(0, l, info_spec(tkwin, s, widgRec));
    }
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}
int Tk_ConfigureValue(Tcl_Interp *interp, Tk_Window tkwin, Tk_ConfigSpec *specs, char *widgRec, const char *argvName,
                      int flags) {
    int need = flags & ~(TK_CONFIG_USER_BIT - 1);
    Tk_ConfigSpec *s = acha_spec(interp, specs, argvName, need, hate_flags(tkwin));
    if (!s) return TCL_ERROR;
    char buf[200];
    Tcl_FreeProc *fp;
    const char *v = valor_texto(tkwin, s, widgRec, buf, &fp);
    Tcl_SetObjResult(interp, Tcl_NewStringObj(v, -1));
    libera_texto(v, fp);
    return TCL_OK;
}
void Tk_FreeOptions(Tk_ConfigSpec *specs, char *widgRec, Display *display, int needFlags) {
    for (Tk_ConfigSpec *s = specs; s->type != TK_CONFIG_END; s++) {
        if ((s->specFlags & needFlags) != needFlags) continue;
        char *p = widgRec + s->offset;
        switch (s->type) {
        case TK_CONFIG_STRING:
            if (*(char **)p) Tcl_Free(*(char **)p);
            *(char **)p = 0;
            break;
        case TK_CONFIG_COLOR:
            if (*(XColor **)p) Tk_FreeColor(*(XColor **)p);
            *(XColor **)p = 0;
            break;
        case TK_CONFIG_FONT:
            if (*(Tk_Font *)p) Tk_FreeFont(*(Tk_Font *)p);
            *(Tk_Font *)p = 0;
            break;
        case TK_CONFIG_BITMAP:
            if (*(Pixmap *)p != None) Tk_FreeBitmap(display, *(Pixmap *)p);
            *(Pixmap *)p = None;
            break;
        case TK_CONFIG_BORDER:
            if (*(Tk_3DBorder *)p) Tk_Free3DBorder(*(Tk_3DBorder *)p);
            *(Tk_3DBorder *)p = 0;
            break;
        case TK_CONFIG_CURSOR:
        case TK_CONFIG_ACTIVE_CURSOR:
            if (*(Tk_Cursor *)p != None) Tk_FreeCursor(display, *(Tk_Cursor *)p);
            *(Tk_Cursor *)p = None;
            break;
        default: break;
        }
    }
}

/* ================================================================ Tk_OptionSpec (API de objetos) */
typedef struct opcao {
    const Tk_OptionSpec *spec;
    Tk_Uid dbName, dbClass;
    Tcl_Obj *padrao;
    struct opcao *sinonimo;
    const Tk_ObjCustomOption *custom;
} opcao;
typedef struct tabela {
    int refs;
    const Tk_OptionSpec *modelo;
    Tcl_Interp *interp;
    struct tabela *prox_cadeia;     /* modelo encadeado pelo clientData do TK_OPTION_END */
    int n;
    opcao *op;
    struct tabela *prox;
} tabela;
static tabela *tabelas;
Tk_OptionTable Tk_CreateOptionTable(Tcl_Interp *interp, const Tk_OptionSpec *templatePtr) {
    for (tabela *t = tabelas; t; t = t->prox)
        if (t->modelo == templatePtr && t->interp == interp) {
            t->refs++;
            return (Tk_OptionTable)t;
        }
    tabela *t = mos_tk13_alloc(sizeof *t);
    t->refs = 1;
    t->modelo = templatePtr;
    t->interp = interp;
    int n = 0;
    while (templatePtr[n].type != TK_OPTION_END) n++;
    t->n = n;
    t->op = mos_tk13_alloc(sizeof(opcao) * (size_t)(n ? n : 1));
    for (int i = 0; i < n; i++) {
        opcao *o = &t->op[i];
        o->spec = &templatePtr[i];
        o->dbName = templatePtr[i].dbName ? Tk_GetUid(templatePtr[i].dbName) : 0;
        o->dbClass = templatePtr[i].dbClass ? Tk_GetUid(templatePtr[i].dbClass) : 0;
        if (templatePtr[i].defValue) {
            o->padrao = Tcl_NewStringObj(templatePtr[i].defValue, -1);
            Tcl_IncrRefCount(o->padrao);
        }
        if (templatePtr[i].type == TK_OPTION_CUSTOM) o->custom = templatePtr[i].clientData;
    }
    for (int i = 0; i < n; i++)
        if (templatePtr[i].type == TK_OPTION_SYNONYM) {
            const char *alvo = templatePtr[i].clientData;
            for (int j = 0; j < n; j++)
                if (j != i && alvo && t->op[j].spec->optionName && !strcmp(t->op[j].spec->optionName, alvo)) {
                    t->op[i].sinonimo = &t->op[j];
                    break;
                }
            if (!t->op[i].sinonimo) Tcl_Panic("Tk_CreateOptionTable couldn't find synonym");
        }
    if (templatePtr[n].clientData) t->prox_cadeia = (tabela *)Tk_CreateOptionTable(interp, templatePtr[n].clientData);
    t->prox = tabelas;
    tabelas = t;
    return (Tk_OptionTable)t;
}
void Tk_DeleteOptionTable(Tk_OptionTable optionTable) {
    tabela *t = (tabela *)optionTable;
    if (!t || --t->refs > 0) return;
    for (tabela **pp = &tabelas; *pp; pp = &(*pp)->prox)
        if (*pp == t) {
            *pp = t->prox;
            break;
        }
    for (int i = 0; i < t->n; i++)
        if (t->op[i].padrao) Tcl_DecrRefCount(t->op[i].padrao);
    if (t->prox_cadeia) Tk_DeleteOptionTable((Tk_OptionTable)t->prox_cadeia);
    free(t->op);
    free(t);
}
static opcao *acha_opcao(const char *nome, tabela *t) {
    opcao *achou = 0;
    size_t n = strlen(nome);
    int amb = 0;
    for (tabela *c = t; c; c = c->prox_cadeia)
        for (int i = 0; i < c->n; i++) {
            const char *on = c->op[i].spec->optionName;
            if (!on) continue;
            if (!strcmp(on, nome)) return &c->op[i];
            if (n > 1 && !strncmp(on, nome, n)) {
                if (achou) amb = 1;
                achou = &c->op[i];
            }
        }
    return amb ? 0 : achou;
}
static opcao *acha_opcao_erro(Tcl_Interp *interp, const char *nome, tabela *t) {
    opcao *o = acha_opcao(nome, t);
    if (!o && interp) mos_tk13_erro(interp, "unknown option \"%s\"", nome);
    return o;
}
const Tk_OptionSpec *TkGetOptionSpec(const char *name, Tk_OptionTable optionTable) {
    opcao *o = acha_opcao(name, (tabela *)optionTable);
    return o ? o->spec : 0;
}
/* tamanho da forma interna de cada tipo */
static size_t tam_interno(const opcao *o) {
    switch (o->spec->type) {
    case TK_OPTION_BOOLEAN:
    case TK_OPTION_INT:
    case TK_OPTION_STRING_TABLE:
    case TK_OPTION_RELIEF:
    case TK_OPTION_JUSTIFY:
    case TK_OPTION_ANCHOR:
    case TK_OPTION_PIXELS: return sizeof(int);
    case TK_OPTION_DOUBLE: return sizeof(double);
    case TK_OPTION_STRING: return sizeof(char *);
    case TK_OPTION_COLOR: return sizeof(XColor *);
    case TK_OPTION_FONT: return sizeof(Tk_Font);
    case TK_OPTION_STYLE: return sizeof(Tk_Style);
    case TK_OPTION_BITMAP: return sizeof(Pixmap);
    case TK_OPTION_BORDER: return sizeof(Tk_3DBorder);
    case TK_OPTION_CURSOR: return sizeof(Tk_Cursor);
    case TK_OPTION_WINDOW: return sizeof(Tk_Window);
    case TK_OPTION_CUSTOM: return sizeof(double);
    default: return 0;
    }
}
static void libera_interno(const opcao *o, char *p, Tk_Window tkwin) {
    switch (o->spec->type) {
    case TK_OPTION_STRING:
        if (*(char **)p) Tcl_Free(*(char **)p);
        *(char **)p = 0;
        break;
    case TK_OPTION_COLOR:
        if (*(XColor **)p) Tk_FreeColor(*(XColor **)p);
        *(XColor **)p = 0;
        break;
    case TK_OPTION_FONT:
        if (*(Tk_Font *)p) Tk_FreeFont(*(Tk_Font *)p);
        *(Tk_Font *)p = 0;
        break;
    case TK_OPTION_STYLE:
        if (*(Tk_Style *)p) Tk_FreeStyle(*(Tk_Style *)p);
        *(Tk_Style *)p = 0;
        break;
    case TK_OPTION_BITMAP:
        if (*(Pixmap *)p != None && tkwin) Tk_FreeBitmap(Tk_Display(tkwin), *(Pixmap *)p);
        *(Pixmap *)p = None;
        break;
    case TK_OPTION_BORDER:
        if (*(Tk_3DBorder *)p) Tk_Free3DBorder(*(Tk_3DBorder *)p);
        *(Tk_3DBorder *)p = 0;
        break;
    case TK_OPTION_CURSOR:
        if (*(Tk_Cursor *)p != None && tkwin) Tk_FreeCursor(Tk_Display(tkwin), *(Tk_Cursor *)p);
        *(Tk_Cursor *)p = None;
        break;
    case TK_OPTION_CUSTOM:
        if (o->custom && o->custom->freeProc) o->custom->freeProc(o->custom->clientData, tkwin, p);
        break;
    default: break;
    }
}
static int vazio(Tcl_Obj *v) {
    int n;
    Tcl_GetStringFromObj(v, &n);
    return n == 0;
}
/* aplica valuePtr à opção; com salvo, guarda o objeto e a forma interna antigos */
static int faz_config(Tcl_Interp *interp, char *rec, opcao *o, Tcl_Obj *v, Tk_Window tkwin, Tk_SavedOption *salvo) {
    const Tk_OptionSpec *s = o->spec;
    Tcl_Obj **slot = s->objOffset >= 0 ? (Tcl_Obj **)(rec + s->objOffset) : 0;
    char *in = s->internalOffset >= 0 ? rec + s->internalOffset : 0;
    int nulo = (s->flags & TK_OPTION_NULL_OK) && vazio(v);
    union { int i; double d; char *s; void *p; Pixmap px; } novo;
    memset(&novo, 0, sizeof novo);
    switch (s->type) {
    case TK_OPTION_BOOLEAN:
        if (Tcl_GetBooleanFromObj(interp, v, &novo.i) != TCL_OK) return TCL_ERROR;
        break;
    case TK_OPTION_INT:
        if (Tcl_GetIntFromObj(interp, v, &novo.i) != TCL_OK) return TCL_ERROR;
        break;
    case TK_OPTION_DOUBLE:
        if (nulo) novo.d = 0;
        else if (Tcl_GetDoubleFromObj(interp, v, &novo.d) != TCL_OK) return TCL_ERROR;
        break;
    case TK_OPTION_STRING:
        if (!nulo && in) {
            int n;
            const char *t = Tcl_GetStringFromObj(v, &n);
            novo.s = Tcl_Alloc((unsigned)n + 1);
            memcpy(novo.s, t, (size_t)n + 1);
        }
        break;
    case TK_OPTION_STRING_TABLE:
        if (nulo) novo.i = -1;
        else if (Tcl_GetIndexFromObj(interp, v, (const char **)s->clientData, s->optionName + 1, 0, &novo.i) != TCL_OK)
            return TCL_ERROR;
        break;
    case TK_OPTION_COLOR:
        if (!nulo && !(novo.p = Tk_AllocColorFromObj(interp, tkwin, v))) return TCL_ERROR;
        break;
    case TK_OPTION_FONT:
        if (!nulo && !(novo.p = Tk_AllocFontFromObj(interp, tkwin, v))) return TCL_ERROR;
        break;
    case TK_OPTION_STYLE:
        if (!nulo && !(novo.p = Tk_AllocStyleFromObj(interp, v))) return TCL_ERROR;
        break;
    case TK_OPTION_BITMAP:
        if (!nulo && (novo.px = Tk_AllocBitmapFromObj(interp, tkwin, v)) == None) return TCL_ERROR;
        break;
    case TK_OPTION_BORDER:
        if (!nulo && !(novo.p = Tk_Alloc3DBorderFromObj(interp, tkwin, v))) return TCL_ERROR;
        break;
    case TK_OPTION_RELIEF:
        if (nulo) novo.i = TK_RELIEF_NULL;
        else if (Tk_GetReliefFromObj(interp, v, &novo.i) != TCL_OK) return TCL_ERROR;
        break;
    case TK_OPTION_CURSOR:
        if (!nulo && !(novo.p = (void *)Tk_AllocCursorFromObj(interp, tkwin, v))) return TCL_ERROR;
        if (novo.p) Tk_DefineCursor(tkwin, (Tk_Cursor)novo.p);
        else Tk_UndefineCursor(tkwin);
        break;
    case TK_OPTION_JUSTIFY:
        if (nulo) novo.i = -1;
        else if (Tk_GetJustifyFromObj(interp, v, (Tk_Justify *)&novo.i) != TCL_OK) return TCL_ERROR;
        break;
    case TK_OPTION_ANCHOR:
        if (nulo) novo.i = -1;
        else if (Tk_GetAnchorFromObj(interp, v, (Tk_Anchor *)&novo.i) != TCL_OK) return TCL_ERROR;
        break;
    case TK_OPTION_PIXELS:
        if (nulo) novo.i = INT_MIN_TK;
        else if (Tk_GetPixelsFromObj(interp, tkwin, v, &novo.i) != TCL_OK) return TCL_ERROR;
        break;
    case TK_OPTION_WINDOW:
        if (!nulo && !(novo.p = Tk_NameToWindow(interp, Tcl_GetString(v), tkwin))) return TCL_ERROR;
        break;
    case TK_OPTION_CUSTOM: {
        Tcl_Obj *vv = v;
        char *salva_in = salvo ? (char *)&salvo->internalForm : 0;
        double lixo;
        if (!salva_in) salva_in = (char *)&lixo;
        if (o->custom->setProc(o->custom->clientData, interp, tkwin, &vv, rec, s->internalOffset, salva_in, s->flags)
            != TCL_OK)
            return TCL_ERROR;
        if (slot) {
            if (salvo) salvo->valuePtr = *slot;
            else if (*slot) Tcl_DecrRefCount(*slot);
            *slot = vv;
            if (vv) Tcl_IncrRefCount(vv);
        } else if (salvo) salvo->valuePtr = 0;
        if (salvo) salvo->optionPtr = (struct TkOption *)o;
        if (!salvo && o->custom->freeProc) o->custom->freeProc(o->custom->clientData, tkwin, (char *)&lixo);
        return TCL_OK;
    }
    default:
        mos_tk13_erro(interp, "bad config table: unknown type %d", (int)s->type);
        return TCL_ERROR;
    }
    if (salvo) {
        salvo->optionPtr = (struct TkOption *)o;
        salvo->valuePtr = slot ? *slot : 0;
        if (in) memcpy(&salvo->internalForm, in, tam_interno(o));
    } else {
        if (slot && *slot) Tcl_DecrRefCount(*slot);
        if (in) libera_interno(o, in, tkwin);
    }
    if (slot) {
        *slot = nulo && s->type != TK_OPTION_STRING ? 0 : v;
        if (*slot) Tcl_IncrRefCount(*slot);
        if (nulo && s->type == TK_OPTION_STRING) *slot = 0;
    }
    if (in) memcpy(in, &novo, tam_interno(o));
    return TCL_OK;
}
int Tk_InitOptions(Tcl_Interp *interp, char *recordPtr, Tk_OptionTable optionToken, Tk_Window tkwin) {
    for (tabela *t = (tabela *)optionToken; t; t = t->prox_cadeia)
        for (int i = 0; i < t->n; i++) {
            opcao *o = &t->op[i];
            if (o->spec->type == TK_OPTION_SYNONYM || (o->spec->flags & TK_OPTION_DONT_SET_DEFAULT)) continue;
            Tcl_Obj *v = 0;
            const char *origem = "default value";
            if (tkwin && o->dbName) {
                Tk_Uid u = Tk_GetOption(tkwin, o->dbName, o->dbClass);
                if (u) {
                    v = Tcl_NewStringObj(u, -1);
                    origem = "database entry";
                } else {
                    Tcl_Obj *sd = TkpGetSystemDefault(tkwin, o->dbName, o->dbClass);
                    if (sd) {
                        v = sd;
                        origem = "system default";
                    }
                }
            }
            if (!v) v = o->padrao;
            if (!v) continue;
            Tcl_IncrRefCount(v);
            int r = faz_config(interp, recordPtr, o, v, tkwin, 0);
            Tcl_DecrRefCount(v);
            if (r != TCL_OK) {
                if (interp) {
                    char b[256];
                    snprintf(b, sizeof b, "\n    (%s for \"%s\")", origem, o->spec->optionName);
                    Tcl_AddErrorInfo(interp, b);
                }
                return TCL_ERROR;
            }
        }
    return TCL_OK;
}
int Tk_SetOptions(Tcl_Interp *interp, char *recordPtr, Tk_OptionTable optionTable, int objc, Tcl_Obj *const objv[],
                  Tk_Window tkwin, Tk_SavedOptions *savePtr, int *maskPtr) {
    tabela *t = (tabela *)optionTable;
    Tk_SavedOptions *atual = savePtr;
    int mask = 0;
    if (savePtr) {
        savePtr->recordPtr = recordPtr;
        savePtr->tkwin = tkwin;
        savePtr->numItems = 0;
        savePtr->nextPtr = 0;
    }
    for (int i = 0; i < objc; i += 2) {
        const char *nome = Tcl_GetString(objv[i]);
        opcao *o = acha_opcao_erro(interp, nome, t);
        if (!o) goto erro;
        if (o->sinonimo) o = o->sinonimo;
        if (i + 1 >= objc) {
            if (interp) mos_tk13_erro(interp, "value for \"%s\" missing", nome);
            goto erro;
        }
        Tk_SavedOption *salvo = 0;
        if (atual) {
            if (atual->numItems >= TK_NUM_SAVED_OPTIONS) {
                Tk_SavedOptions *n = mos_tk13_alloc(sizeof *n);
                n->recordPtr = recordPtr;
                n->tkwin = tkwin;
                atual->nextPtr = n;
                atual = n;
            }
            salvo = &atual->items[atual->numItems];
        }
        if (faz_config(interp, recordPtr, o, objv[i + 1], tkwin, salvo) != TCL_OK) {
            if (interp) contexto_erro(interp, Tcl_GetString(objv[i]));
            goto erro;
        }
        if (atual) atual->numItems++;
        mask |= o->spec->typeMask;
    }
    if (maskPtr) *maskPtr = mask;
    return TCL_OK;
erro:
    if (savePtr) Tk_RestoreSavedOptions(savePtr);
    return TCL_ERROR;
}
void Tk_RestoreSavedOptions(Tk_SavedOptions *savePtr) {
    if (savePtr->nextPtr) {
        Tk_RestoreSavedOptions(savePtr->nextPtr);
        free(savePtr->nextPtr);
        savePtr->nextPtr = 0;
    }
    for (int i = savePtr->numItems - 1; i >= 0; i--) {
        Tk_SavedOption *it = &savePtr->items[i];
        opcao *o = (opcao *)it->optionPtr;
        const Tk_OptionSpec *s = o->spec;
        char *rec = savePtr->recordPtr;
        if (s->objOffset >= 0) {
            Tcl_Obj **slot = (Tcl_Obj **)(rec + s->objOffset);
            if (*slot) Tcl_DecrRefCount(*slot);
            *slot = it->valuePtr;
        }
        if (s->internalOffset >= 0) {
            char *in = rec + s->internalOffset;
            if (s->type == TK_OPTION_CUSTOM) {
                if (o->custom->restoreProc) o->custom->restoreProc(o->custom->clientData, savePtr->tkwin, in, (char *)&it->internalForm);
            } else {
                libera_interno(o, in, savePtr->tkwin);
                memcpy(in, &it->internalForm, tam_interno(o));
            }
        }
        if (s->type == TK_OPTION_CURSOR && savePtr->tkwin && s->internalOffset >= 0) {
            Tk_Cursor c = *(Tk_Cursor *)(rec + s->internalOffset);
            if (c != None) Tk_DefineCursor(savePtr->tkwin, c);
            else Tk_UndefineCursor(savePtr->tkwin);
        }
    }
    savePtr->numItems = 0;
}
void Tk_FreeSavedOptions(Tk_SavedOptions *savePtr) {
    if (savePtr->nextPtr) {
        Tk_FreeSavedOptions(savePtr->nextPtr);
        free(savePtr->nextPtr);
        savePtr->nextPtr = 0;
    }
    for (int i = savePtr->numItems - 1; i >= 0; i--) {
        Tk_SavedOption *it = &savePtr->items[i];
        opcao *o = (opcao *)it->optionPtr;
        if (o->spec->internalOffset >= 0) libera_interno(o, (char *)&it->internalForm, savePtr->tkwin);
        if (it->valuePtr) Tcl_DecrRefCount(it->valuePtr);
    }
    savePtr->numItems = 0;
}
void Tk_FreeConfigOptions(char *recordPtr, Tk_OptionTable optionToken, Tk_Window tkwin) {
    for (tabela *t = (tabela *)optionToken; t; t = t->prox_cadeia)
        for (int i = 0; i < t->n; i++) {
            opcao *o = &t->op[i];
            const Tk_OptionSpec *s = o->spec;
            if (s->type == TK_OPTION_SYNONYM) continue;
            if (s->objOffset >= 0) {
                Tcl_Obj **slot = (Tcl_Obj **)(recordPtr + s->objOffset);
                if (*slot) Tcl_DecrRefCount(*slot);
                *slot = 0;
            }
            if (s->internalOffset >= 0) libera_interno(o, recordPtr + s->internalOffset, tkwin);
        }
}
/* valor atual como objeto */
static Tcl_Obj *valor_obj(opcao *o, char *rec, Tk_Window tkwin) {
    const Tk_OptionSpec *s = o->spec;
    if (s->objOffset >= 0) {
        Tcl_Obj *v = *(Tcl_Obj **)(rec + s->objOffset);
        return v ? v : Tcl_NewObj();
    }
    if (s->internalOffset < 0) return Tcl_NewObj();
    char *p = rec + s->internalOffset;
    char buf[TCL_DOUBLE_SPACE + 8];
    switch (s->type) {
    case TK_OPTION_BOOLEAN:
    case TK_OPTION_INT: return Tcl_NewIntObj(*(int *)p);
    case TK_OPTION_DOUBLE: return Tcl_NewDoubleObj(*(double *)p);
    case TK_OPTION_STRING: return Tcl_NewStringObj(*(char **)p ? *(char **)p : "", -1);
    case TK_OPTION_STRING_TABLE: {
        int i = *(int *)p;
        const char *const *tab = s->clientData;
        return Tcl_NewStringObj(i >= 0 && tab ? tab[i] : "", -1);
    }
    case TK_OPTION_COLOR: return Tcl_NewStringObj(*(XColor **)p ? Tk_NameOfColor(*(XColor **)p) : "", -1);
    case TK_OPTION_FONT: return Tcl_NewStringObj(*(Tk_Font *)p ? Tk_NameOfFont(*(Tk_Font *)p) : "", -1);
    case TK_OPTION_STYLE: return Tcl_NewStringObj(*(Tk_Style *)p ? Tk_NameOfStyle(*(Tk_Style *)p) : "", -1);
    case TK_OPTION_BITMAP:
        return Tcl_NewStringObj(*(Pixmap *)p != None ? Tk_NameOfBitmap(Tk_Display(tkwin), *(Pixmap *)p) : "", -1);
    case TK_OPTION_BORDER: return Tcl_NewStringObj(*(Tk_3DBorder *)p ? Tk_NameOf3DBorder(*(Tk_3DBorder *)p) : "", -1);
    case TK_OPTION_RELIEF: return Tcl_NewStringObj(Tk_NameOfRelief(*(int *)p), -1);
    case TK_OPTION_CURSOR:
        return Tcl_NewStringObj(*(Tk_Cursor *)p != None ? Tk_NameOfCursor(Tk_Display(tkwin), *(Tk_Cursor *)p) : "", -1);
    case TK_OPTION_JUSTIFY: return Tcl_NewStringObj(*(int *)p < 0 ? "" : Tk_NameOfJustify(*(Tk_Justify *)p), -1);
    case TK_OPTION_ANCHOR: return Tcl_NewStringObj(*(int *)p < 0 ? "" : Tk_NameOfAnchor(*(Tk_Anchor *)p), -1);
    case TK_OPTION_PIXELS:
        if (*(int *)p == INT_MIN_TK) return Tcl_NewObj();
        return Tcl_NewIntObj(*(int *)p);
    case TK_OPTION_WINDOW: return Tcl_NewStringObj(*(Tk_Window *)p ? Tk_PathName(*(Tk_Window *)p) : "", -1);
    case TK_OPTION_CUSTOM: return o->custom->getProc(o->custom->clientData, tkwin, rec, s->internalOffset);
    default: break;
    }
    (void)buf;
    return Tcl_NewObj();
}
static Tcl_Obj *info_opcao(opcao *o, char *rec, Tk_Window tkwin) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(o->spec->optionName, -1));
    if (o->spec->type == TK_OPTION_SYNONYM) {
        Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(o->sinonimo->spec->optionName, -1));
        return l;
    }
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(o->dbName ? o->dbName : "", -1));
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(o->dbClass ? o->dbClass : "", -1));
    Tcl_ListObjAppendElement(0, l, o->padrao ? o->padrao : Tcl_NewObj());
    Tcl_ListObjAppendElement(0, l, valor_obj(o, rec, tkwin));
    return l;
}
Tcl_Obj *Tk_GetOptionInfo(Tcl_Interp *interp, char *recordPtr, Tk_OptionTable optionTable, Tcl_Obj *namePtr,
                          Tk_Window tkwin) {
    tabela *t = (tabela *)optionTable;
    if (namePtr) {
        opcao *o = acha_opcao_erro(interp, Tcl_GetString(namePtr), t);
        if (!o) return 0;
        return info_opcao(o, recordPtr, tkwin);
    }
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    for (tabela *c = t; c; c = c->prox_cadeia)
        for (int i = 0; i < c->n; i++) Tcl_ListObjAppendElement(0, l, info_opcao(&c->op[i], recordPtr, tkwin));
    return l;
}
Tcl_Obj *Tk_GetOptionValue(Tcl_Interp *interp, char *recordPtr, Tk_OptionTable optionTable, Tcl_Obj *namePtr,
                           Tk_Window tkwin) {
    opcao *o = acha_opcao_erro(interp, Tcl_GetString(namePtr), (tabela *)optionTable);
    if (!o) return 0;
    if (o->sinonimo) o = o->sinonimo;
    return valor_obj(o, recordPtr, tkwin);
}
Tcl_Obj *TkDebugConfig(Tcl_Interp *interp, Tk_OptionTable table) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    for (tabela *t = tabelas; t; t = t->prox) {
        if (table ? (Tk_OptionTable)t != table : t->interp != interp) continue;
        Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(t->refs));
        Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(t->n));
        Tcl_ListObjAppendElement(0, l, t->n && t->op[0].padrao ? t->op[0].padrao : Tcl_NewObj());
    }
    return l;
}

/* ================================================================ Tk_ParseArgv */
static void ajuda(Tcl_Interp *interp, Tk_ArgvInfo *tab, int flags) {
    Tcl_AppendResult(interp, "Command-specific options:", (char *)0);
    int largura = 4;
    for (Tk_ArgvInfo *a = tab; a->type != TK_ARGV_END; a++)
        if (a->key && (int)strlen(a->key) > largura) largura = (int)strlen(a->key);
    for (int fase = 0; fase < 2; fase++) {
        Tk_ArgvInfo *t = fase == 0 ? tab : 0;
        if (fase == 1) {
            if (flags & TK_ARGV_NO_DEFAULTS) break;
            static Tk_ArgvInfo padrao[] = {{"-help", TK_ARGV_HELP, 0, 0, "Print summary of command-line options and abort"},
                                           {0, TK_ARGV_END, 0, 0, 0}};
            t = padrao;
        }
        for (Tk_ArgvInfo *a = t; a->type != TK_ARGV_END; a++) {
            if (a->type == TK_ARGV_HELP && fase == 0 && !a->key) {
                Tcl_AppendResult(interp, "\n", a->help ? a->help : "", (char *)0);
                continue;
            }
            char b[512];
            snprintf(b, sizeof b, "\n %s:%*s%s", a->key ? a->key : "", largura + 1 - (int)strlen(a->key ? a->key : ""), "",
                     a->help ? a->help : "");
            Tcl_AppendResult(interp, b, (char *)0);
            switch (a->type) {
            case TK_ARGV_INT: snprintf(b, sizeof b, "\n\t\tDefault value: %d", *(int *)a->dst); break;
            case TK_ARGV_FLOAT: snprintf(b, sizeof b, "\n\t\tDefault value: %g", *(double *)a->dst); break;
            case TK_ARGV_STRING:
            case TK_ARGV_UID: {
                const char *s = *(char **)a->dst;
                snprintf(b, sizeof b, "\n\t\tDefault value: \"%s\"", s ? s : "");
                break;
            }
            default: b[0] = 0;
            }
            if (b[0]) Tcl_AppendResult(interp, b, (char *)0);
        }
    }
}
int Tk_ParseArgv(Tcl_Interp *interp, Tk_Window tkwin, int *argcPtr, const char **argv, Tk_ArgvInfo *argTable, int flags) {
    int src = (flags & TK_ARGV_DONT_SKIP_FIRST_ARG) ? 0 : 1, dst = src;
    int argc = *argcPtr - src;
    while (argc > 0) {
        const char *cur = argv[src++];
        argc--;
        size_t len = strlen(cur);
        Tk_ArgvInfo *match = 0;
        int ambig = 0;
        if (len > 0 && cur[0] == '-') {
            static Tk_ArgvInfo padrao[] = {{"-help", TK_ARGV_HELP, 0, 0, 0}, {0, TK_ARGV_END, 0, 0, 0}};
            for (int fase = 0; fase < 2 && !match; fase++) {
                Tk_ArgvInfo *t = fase == 0 ? argTable : ((flags & TK_ARGV_NO_DEFAULTS) ? 0 : padrao);
                for (Tk_ArgvInfo *a = t; a && a->type != TK_ARGV_END; a++) {
                    if (!a->key) continue;
                    if (!strcmp(a->key, cur)) {
                        match = a;
                        ambig = 0;
                        break;
                    }
                    if (!(flags & TK_ARGV_NO_ABBREV) && !strncmp(a->key, cur, len) && len > 1) {
                        if (match) ambig = 1;
                        match = a;
                    }
                }
            }
        }
        if (ambig) {
            Tcl_AppendResult(interp, "ambiguous option \"", cur, "\"", (char *)0);
            return TCL_ERROR;
        }
        if (!match) {
            if (flags & TK_ARGV_NO_LEFTOVERS) {
                Tcl_AppendResult(interp, "unrecognized argument \"", cur, "\"", (char *)0);
                return TCL_ERROR;
            }
            argv[dst++] = cur;
            continue;
        }
        switch (match->type) {
        case TK_ARGV_CONSTANT: *(int *)match->dst = (int)(intptr_t)match->src; break;
        case TK_ARGV_INT:
        case TK_ARGV_FLOAT:
        case TK_ARGV_STRING:
        case TK_ARGV_UID:
        case TK_ARGV_OPTION_VALUE:
            if (argc == 0) goto falta;
            if (match->type == TK_ARGV_INT) {
                char *fim;
                long v = strtol(argv[src], &fim, 0);
                if (fim == argv[src] || *fim) {
                    Tcl_AppendResult(interp, "expected integer argument for \"", match->key, "\" but got \"", argv[src], "\"", (char *)0);
                    return TCL_ERROR;
                }
                *(int *)match->dst = (int)v;
            } else if (match->type == TK_ARGV_FLOAT) {
                char *fim;
                double v = strtod(argv[src], &fim);
                if (fim == argv[src] || *fim) {
                    Tcl_AppendResult(interp, "expected floating-point argument for \"", match->key, "\" but got \"", argv[src], "\"", (char *)0);
                    return TCL_ERROR;
                }
                *(double *)match->dst = v;
            } else if (match->type == TK_ARGV_STRING) *(const char **)match->dst = argv[src];
            else if (match->type == TK_ARGV_UID) *(Tk_Uid *)match->dst = Tk_GetUid(argv[src]);
            else {
                if (!tkwin) {
                    Tcl_AppendResult(interp, "can't set \"", match->key, "\" option without a window", (char *)0);
                    return TCL_ERROR;
                }
                Tk_AddOption(tkwin, match->dst, argv[src], TK_INTERACTIVE_PRIO);
            }
            src++;
            argc--;
            break;
        case TK_ARGV_REST:
            *(int *)match->dst = dst;
            goto fim;
        case TK_ARGV_FUNC: {
            int (*h)(char *, char *, const char *) = (int (*)(char *, char *, const char *))(void *)match->src;
            if (h(match->dst, (char *)match->key, argc ? argv[src] : 0)) {
                src++;
                argc--;
            }
            break;
        }
        case TK_ARGV_GENFUNC: {
            int (*h)(char *, Tcl_Interp *, char *, int, const char **) =
                (int (*)(char *, Tcl_Interp *, char *, int, const char **))(void *)match->src;
            argc = h(match->dst, interp, (char *)match->key, argc, argv + src);
            if (argc < 0) return TCL_ERROR;
            break;
        }
        case TK_ARGV_HELP:
            ajuda(interp, argTable, flags);
            return TCL_ERROR;
        case TK_ARGV_CONST_OPTION:
            if (!tkwin) return TCL_ERROR;
            Tk_AddOption(tkwin, match->dst, match->src, TK_INTERACTIVE_PRIO);
            break;
        case TK_ARGV_OPTION_NAME_VALUE:
            if (argc < 2) {
                Tcl_AppendResult(interp, "\"", cur, "\" option requires two following arguments", (char *)0);
                return TCL_ERROR;
            }
            if (!tkwin) return TCL_ERROR;
            Tk_AddOption(tkwin, argv[src], argv[src + 1], TK_INTERACTIVE_PRIO);
            src += 2;
            argc -= 2;
            break;
        default:
            mos_tk13_erro(interp, "bad argument type %d in Tk_ArgvInfo", match->type);
            return TCL_ERROR;
        }
        continue;
    falta:
        Tcl_AppendResult(interp, "\"", cur, "\" option requires an additional argument", (char *)0);
        return TCL_ERROR;
    }
fim:
    while (argc > 0) {
        argv[dst++] = argv[src++];
        argc--;
    }
    argv[dst] = 0;
    *argcPtr = dst;
    return TCL_OK;
}

/* ================================================================ xview / yview */
static int scroll_info(Tcl_Interp *interp, int argc, const char *const *argv, double *dblPtr, int *intPtr) {
    size_t n = strlen(argv[2]);
    if (argv[2][0] == 'm' && !strncmp(argv[2], "moveto", n)) {
        if (argc != 4) {
            Tcl_AppendResult(interp, "wrong # args: should be \"", argv[0], " ", argv[1], " moveto fraction\"", (char *)0);
            return TK_SCROLL_ERROR;
        }
        if (Tcl_GetDouble(interp, argv[3], dblPtr) != TCL_OK) return TK_SCROLL_ERROR;
        return TK_SCROLL_MOVETO;
    }
    if (argv[2][0] == 's' && !strncmp(argv[2], "scroll", n)) {
        if (argc != 5) {
            Tcl_AppendResult(interp, "wrong # args: should be \"", argv[0], " ", argv[1], " scroll number units|pages\"",
                             (char *)0);
            return TK_SCROLL_ERROR;
        }
        if (Tcl_GetInt(interp, argv[3], intPtr) != TCL_OK) return TK_SCROLL_ERROR;
        size_t k = strlen(argv[4]);
        if (k && argv[4][0] == 'p' && !strncmp(argv[4], "pages", k)) return TK_SCROLL_PAGES;
        if (k && argv[4][0] == 'u' && !strncmp(argv[4], "units", k)) return TK_SCROLL_UNITS;
        Tcl_AppendResult(interp, "bad argument \"", argv[4], "\": must be units or pages", (char *)0);
        return TK_SCROLL_ERROR;
    }
    Tcl_AppendResult(interp, "unknown option \"", argv[2], "\": must be moveto or scroll", (char *)0);
    return TK_SCROLL_ERROR;
}
int Tk_GetScrollInfo(Tcl_Interp *interp, int argc, const char **argv, double *dblPtr, int *intPtr) {
    if (argc < 3) {
        Tcl_AppendResult(interp, "wrong # args: should be \"", argv[0], " ", argc > 1 ? argv[1] : "", " moveto|scroll ...\"",
                         (char *)0);
        return TK_SCROLL_ERROR;
    }
    return scroll_info(interp, argc, argv, dblPtr, intPtr);
}
int Tk_GetScrollInfoObj(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], double *dblPtr, int *intPtr) {
    const char *argv[6];
    if (objc < 3) {
        Tcl_WrongNumArgs(interp, objc > 1 ? 2 : 1, objv, "moveto|scroll ...");
        return TK_SCROLL_ERROR;
    }
    int n = objc < 6 ? objc : 6;
    for (int i = 0; i < n; i++) argv[i] = Tcl_GetString(objv[i]);
    if (objc > 5) n = objc;   /* número errado de argumentos cai na mensagem de cada forma */
    return scroll_info(interp, n, argv, dblPtr, intPtr);
}
