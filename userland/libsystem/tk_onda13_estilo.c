/*
 * mOS libSystem — Tk 8.5 (onda 13): o motor de estilos (Tk_RegisterStyleEngine, Tk_CreateStyle, elementos com
 * estilo e os objetos Tcl de estilo).
 *   Modelo do Tk 8.5: um motor tem um nome e um pai (o motor padrão, sem nome, é o pai de todos); um elemento tem
 *   um nome hierárquico ("Button.border" deriva de "border"); um estilo liga um nome a um motor e a um clientData.
 *   Para achar a implementação de um elemento, procura-se o próprio elemento em todos os motores da cadeia, depois
 *   o elemento genérico, e assim por diante. As opções que o elemento pede são casadas pelo nome com a tabela de
 *   opções do widget (uma vez por tabela) e entregues às funções do elemento.
 */
#include "tk_onda13_int.h"

typedef struct elem_global {
    char *nome;
    int generico;  /* id do elemento genérico ou -1 */
    int criado;    /* 1 se alguém registrou uma implementação dele em algum motor */
} elem_global;

typedef struct widget_spec {
    Tk_OptionTable tabela;
    const Tk_OptionSpec **opcoes;
    struct elem_estilo *dono;
    struct widget_spec *prox;
} widget_spec;

typedef struct elem_estilo {
    Tk_ElementSpec *spec;  /* cópia do modelo; NULL = não implementado neste motor */
    widget_spec *specs;
} elem_estilo;

typedef struct motor {
    char *nome;           /* NULL = padrão */
    struct motor *pai;
    elem_estilo *elems;   /* indexado pelo id do elemento */
    int n_elems;
    struct motor *prox;
} motor;

typedef struct estilo {
    char *nome;
    motor *motor;
    ClientData cd;
    struct estilo *prox;
} estilo;

static struct {
    int iniciado;
    motor *motores, *padrao;
    estilo *estilos, *estilo_padrao;
    elem_global *elems;
    int n_elems, cap_elems;
} E;

/* ---------------------------------------------------------------- elementos */
static int acha_elem(const char *nome) {
    for (int i = 0; i < E.n_elems; i++)
        if (!strcmp(E.elems[i].nome, nome)) return i;
    return -1;
}
static void garante_elems(motor *m) {
    if (m->n_elems >= E.n_elems) return;
    m->elems = realloc(m->elems, sizeof(elem_estilo) * (size_t)E.n_elems);
    memset(m->elems + m->n_elems, 0, sizeof(elem_estilo) * (size_t)(E.n_elems - m->n_elems));
    m->n_elems = E.n_elems;
}
static int cria_elem(const char *nome, int criar) {
    int id = acha_elem(nome);
    if (id >= 0) {
        if (criar) E.elems[id].criado = 1;
        return id;
    }
    /* o genérico: o nome sem o primeiro componente ("Button.border" -> "border") */
    const char *ponto = strchr(nome, '.');
    int gen = -1;
    if (ponto) {
        gen = cria_elem(ponto + 1, 0);
        if (gen < 0 && !criar) return -1;
    } else if (!criar)
        return -1;
    if (E.n_elems == E.cap_elems) {
        E.cap_elems = E.cap_elems ? 2 * E.cap_elems : 32;
        E.elems = realloc(E.elems, sizeof(elem_global) * (size_t)E.cap_elems);
    }
    id = E.n_elems++;
    E.elems[id].nome = mos_tk13_strdup(nome);
    E.elems[id].generico = gen;
    E.elems[id].criado = criar;
    for (motor *m = E.motores; m; m = m->prox) garante_elems(m);
    return id;
}
int Tk_GetElementId(const char *name) {
    if (!E.iniciado || !name) return -1;
    return cria_elem(name, 0);
}

/* ---------------------------------------------------------------- motores */
static motor *novo_motor(const char *nome, motor *pai) {
    motor *m = mos_tk13_alloc(sizeof *m);
    m->nome = nome ? mos_tk13_strdup(nome) : 0;
    m->pai = pai;
    m->prox = E.motores;
    E.motores = m;
    garante_elems(m);
    return m;
}
Tk_StyleEngine Tk_RegisterStyleEngine(const char *name, Tk_StyleEngine parent) {
    if (!E.iniciado) return 0;
    for (motor *m = E.motores; m; m = m->prox)
        if ((!name && !m->nome) || (name && m->nome && !strcmp(name, m->nome))) return 0;
    motor *pai = (motor *)parent;
    if (!pai) pai = E.padrao;
    return (Tk_StyleEngine)novo_motor(name, pai);
}
Tk_StyleEngine Tk_GetStyleEngine(const char *name) {
    if (!E.iniciado) return 0;
    if (!name) return (Tk_StyleEngine)E.padrao;
    for (motor *m = E.motores; m; m = m->prox)
        if (m->nome && !strcmp(m->nome, name)) return (Tk_StyleEngine)m;
    return 0;
}
static void solta_specs(elem_estilo *e) {
    for (widget_spec *w = e->specs, *n; w; w = n) {
        n = w->prox;
        free(w->opcoes);
        free(w);
    }
    e->specs = 0;
}
static void solta_spec(Tk_ElementSpec *s) {
    if (!s) return;
    if (s->options) {
        for (Tk_ElementOptionSpec *o = s->options; o->name; o++) free(o->name);
        free(s->options);
    }
    free(s->name);
    free(s);
}
int Tk_RegisterStyledElement(Tk_StyleEngine engine, Tk_ElementSpec *templatePtr) {
    if (!E.iniciado || !templatePtr || templatePtr->version != TK_STYLE_VERSION_1 || !templatePtr->name) return -1;
    motor *m = engine ? (motor *)engine : E.padrao;
    int id = cria_elem(templatePtr->name, 1);
    garante_elems(m);
    elem_estilo *e = &m->elems[id];
    solta_specs(e);
    solta_spec(e->spec);
    Tk_ElementSpec *c = mos_tk13_alloc(sizeof *c);
    *c = *templatePtr;
    c->name = mos_tk13_strdup(templatePtr->name);
    int n = 0;
    if (templatePtr->options)
        while (templatePtr->options[n].name) n++;
    c->options = mos_tk13_alloc(sizeof(Tk_ElementOptionSpec) * (size_t)(n + 1));
    for (int i = 0; i < n; i++) {
        c->options[i].name = mos_tk13_strdup(templatePtr->options[i].name);
        c->options[i].type = templatePtr->options[i].type;
    }
    c->options[n].name = 0;
    c->options[n].type = TK_OPTION_END;
    e->spec = c;
    return id;
}

/* ---------------------------------------------------------------- estilos */
Tk_Style Tk_CreateStyle(const char *name, Tk_StyleEngine engine, ClientData clientData) {
    if (!E.iniciado) return 0;
    const char *n = name ? name : "";
    for (estilo *s = E.estilos; s; s = s->prox)
        if (!strcmp(s->nome, n)) return 0;
    estilo *s = mos_tk13_alloc(sizeof *s);
    s->nome = mos_tk13_strdup(n);
    s->motor = engine ? (motor *)engine : E.padrao;
    s->cd = clientData;
    s->prox = E.estilos;
    E.estilos = s;
    return (Tk_Style)s;
}
static estilo *acha_estilo(const char *nome) {
    if (!E.iniciado) return 0;
    if (!nome || !*nome) return E.estilo_padrao;
    for (estilo *s = E.estilos; s; s = s->prox)
        if (!strcmp(s->nome, nome)) return s;
    return 0;
}
Tk_Style Tk_GetStyle(Tcl_Interp *interp, const char *name) {
    estilo *s = acha_estilo(name);
    if (!s && interp) mos_tk13_erro(interp, "style \"%s\" doesn't exist", name);
    return (Tk_Style)s;
}
void Tk_FreeStyle(Tk_Style style) {
    /* os estilos do Tk 8.5 vivem até o fim do pacote (TkStylePkgFree): nada a soltar aqui */
    (void)style;
}
const char *Tk_NameOfStyle(Tk_Style style) {
    estilo *s = (estilo *)style;
    return s ? s->nome : "";
}

/* ---------------------------------------------------------------- objeto Tcl "style" */
static void estilo_obj_solta(Tcl_Obj *o) {
    o->internalRep.otherValuePtr = 0;
    o->typePtr = 0;
}
static void estilo_obj_dup(Tcl_Obj *src, Tcl_Obj *dst) {
    dst->internalRep.otherValuePtr = src->internalRep.otherValuePtr;
    dst->typePtr = src->typePtr;
}
static int estilo_obj_set(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType tipo_estilo = {"style", estilo_obj_solta, estilo_obj_dup, 0, estilo_obj_set};
static int estilo_obj_set(Tcl_Interp *interp, Tcl_Obj *o) {
    estilo *s = (estilo *)Tk_GetStyle(interp, Tcl_GetString(o));
    if (!s) return TCL_ERROR;
    if (o->typePtr && o->typePtr->freeIntRepProc) o->typePtr->freeIntRepProc(o);
    o->typePtr = &tipo_estilo;
    o->internalRep.otherValuePtr = s;
    return TCL_OK;
}
Tk_Style Tk_AllocStyleFromObj(Tcl_Interp *interp, Tcl_Obj *objPtr) {
    if (objPtr->typePtr != &tipo_estilo && estilo_obj_set(interp, objPtr) != TCL_OK) return 0;
    return (Tk_Style)objPtr->internalRep.otherValuePtr;
}
Tk_Style Tk_GetStyleFromObj(Tcl_Obj *objPtr) {
    if (objPtr->typePtr != &tipo_estilo && estilo_obj_set(0, objPtr) != TCL_OK) return 0;
    return (Tk_Style)objPtr->internalRep.otherValuePtr;
}
void Tk_FreeStyleFromObj(Tcl_Obj *objPtr) {
    if (objPtr->typePtr == &tipo_estilo) estilo_obj_solta(objPtr);
}

/* ---------------------------------------------------------------- elementos com estilo */
static elem_estilo *acha_impl(motor *m0, int id) {
    while (id >= 0 && id < E.n_elems) {
        for (motor *m = m0; m; m = m->pai) {
            garante_elems(m);
            if (m->elems[id].spec) return &m->elems[id];
        }
        id = E.elems[id].generico;
    }
    return 0;
}
Tk_StyledElement Tk_GetStyledElement(Tk_Style style, int elementId, Tk_OptionTable optionTable) {
    estilo *s = style ? (estilo *)style : E.estilo_padrao;
    if (!s || elementId < 0 || elementId >= E.n_elems) return 0;
    elem_estilo *e = acha_impl(s->motor, elementId);
    if (!e) return 0;
    for (widget_spec *w = e->specs; w; w = w->prox)
        if (w->tabela == optionTable) return (Tk_StyledElement)w;
    int n = 0;
    while (e->spec->options[n].name) n++;
    widget_spec *w = mos_tk13_alloc(sizeof *w);
    w->tabela = optionTable;
    w->dono = e;
    w->opcoes = mos_tk13_alloc(sizeof(Tk_OptionSpec *) * (size_t)(n + 1));
    for (int i = 0; i < n; i++) {
        const Tk_OptionSpec *o = TkGetOptionSpec(e->spec->options[i].name, optionTable);
        /* um tipo pedido diferente do da tabela: a opção não serve ao elemento */
        if (o && e->spec->options[i].type != TK_OPTION_END && o->type != e->spec->options[i].type) o = 0;
        w->opcoes[i] = o;
    }
    w->opcoes[n] = 0;
    w->prox = e->specs;
    e->specs = w;
    return (Tk_StyledElement)w;
}
static ClientData cd_de(Tk_Style style) {
    estilo *s = style ? (estilo *)style : E.estilo_padrao;
    return s ? s->cd : 0;
}
void Tk_GetElementSize(Tk_Style style, Tk_StyledElement element, char *recordPtr, Tk_Window tkwin, int width,
                       int height, int inner, int *widthPtr, int *heightPtr) {
    widget_spec *w = (widget_spec *)element;
    if (!w || !w->dono->spec->getSize) {
        *widthPtr = width;
        *heightPtr = height;
        return;
    }
    w->dono->spec->getSize(cd_de(style), recordPtr, w->opcoes, tkwin, width, height, inner, widthPtr, heightPtr);
}
void Tk_GetElementBox(Tk_Style style, Tk_StyledElement element, char *recordPtr, Tk_Window tkwin, int x, int y,
                      int width, int height, int inner, int *xPtr, int *yPtr, int *widthPtr, int *heightPtr) {
    widget_spec *w = (widget_spec *)element;
    if (!w || !w->dono->spec->getBox) {
        *xPtr = x;
        *yPtr = y;
        *widthPtr = width;
        *heightPtr = height;
        return;
    }
    w->dono->spec->getBox(cd_de(style), recordPtr, w->opcoes, tkwin, x, y, width, height, inner, xPtr, yPtr, widthPtr,
                          heightPtr);
}
int Tk_GetElementBorderWidth(Tk_Style style, Tk_StyledElement element, char *recordPtr, Tk_Window tkwin) {
    widget_spec *w = (widget_spec *)element;
    if (!w || !w->dono->spec->getBorderWidth) return 0;
    return w->dono->spec->getBorderWidth(cd_de(style), recordPtr, w->opcoes, tkwin);
}
void Tk_DrawElement(Tk_Style style, Tk_StyledElement element, char *recordPtr, Tk_Window tkwin, Drawable d, int x,
                    int y, int width, int height, int state) {
    widget_spec *w = (widget_spec *)element;
    if (!w || !w->dono->spec->draw) return;
    w->dono->spec->draw(cd_de(style), recordPtr, w->opcoes, tkwin, d, x, y, width, height, state);
}

/* ---------------------------------------------------------------- pacote */
void TkStylePkgInit(TkMainInfo *mainPtr) {
    (void)mainPtr;
    if (E.iniciado++) return;
    E.padrao = novo_motor(0, 0);
    E.estilo_padrao = (estilo *)Tk_CreateStyle("", (Tk_StyleEngine)E.padrao, 0);
}
void TkStylePkgFree(TkMainInfo *mainPtr) {
    (void)mainPtr;
    if (E.iniciado <= 0 || --E.iniciado) return;
    for (estilo *s = E.estilos, *n; s; s = n) {
        n = s->prox;
        free(s->nome);
        free(s);
    }
    for (motor *m = E.motores, *n; m; m = n) {
        n = m->prox;
        for (int i = 0; i < m->n_elems; i++) {
            solta_specs(&m->elems[i]);
            solta_spec(m->elems[i].spec);
        }
        free(m->elems);
        free(m->nome);
        free(m);
    }
    for (int i = 0; i < E.n_elems; i++) free(E.elems[i].nome);
    free(E.elems);
    memset(&E, 0, sizeof E);
}
