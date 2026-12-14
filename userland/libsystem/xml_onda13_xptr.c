/*
 * mOS libSystem — a parte do xpointer.h da libxml2 2.9.13 do macOS que a 2.13 tirou (LIBXML_XPTR_LOCS): pontos,
 * intervalos (ranges) e conjuntos de locais (location sets) como objetos XPath XPATH_POINT/RANGE/LOCATIONSET,
 * o predicado sobre location sets, a montagem da lista de nós de um intervalo e o range-to() obsoleto; e o
 * xmlmodule.h (a 2.13 do mOS foi compilada --without-modules), por cima do dlopen do libSystem.
 * Os objetos são alocados com o xmlMalloc da dylib, então o xmlXPathFreeObject dela os libera.
 */
#include "xml_onda13.h"

static xmlXPathObjectPtr obj_novo(int tipo) {
    xmlXPathObjectPtr o = xml13_malloc(sizeof *o);
    if (!o) { xml13_erro("allocating range\n"); return 0; }
    memset(o, 0, sizeof *o);
    o->type = tipo;
    o->index = o->index2 = -1;
    return o;
}
static void obj_livre(xmlXPathObjectPtr o) {
    if (!o) return;
    if (o->type == XPATH_LOCATIONSET) {
        xmlLocationSetPtr s = o->user;
        void xmlXPtrFreeLocationSet(xmlLocationSetPtr);
        if (s) xmlXPtrFreeLocationSet(s);
        xml13_free(o);
        return;
    }
    void (*f)(xmlXPathObjectPtr) = XF(void (*)(xmlXPathObjectPtr), xmlXPathFreeObject);
    if (f) f(o);
}

/* ---------------------------------------------------------------- comparação e ordem */
static int iguais(xmlXPathObjectPtr a, xmlXPathObjectPtr b) {
    if (a == b) return 1;
    if (!a || !b || a->type != b->type) return 0;
    switch (a->type) {
    case XPATH_POINT: return a->user == b->user && a->index == b->index;
    case XPATH_RANGE:
        return a->user == b->user && a->index == b->index && a->user2 == b->user2 && a->index2 == b->index2;
    default: return 0;
    }
}
static int cmp_pontos(xmlNodePtr n1, int i1, xmlNodePtr n2, int i2) {
    if (!n1 || !n2) return -2;
    if (n1 == n2) return i1 < i2 ? 1 : i1 > i2 ? -1 : 0;
    int (*cmp)(xmlNodePtr, xmlNodePtr) = XF(int (*)(xmlNodePtr, xmlNodePtr), xmlXPathCmpNodes);
    return cmp ? cmp(n1, n2) : -2;
}
static void ordena(xmlXPathObjectPtr r) {
    if (!r || r->type != XPATH_RANGE || !r->user2) return;
    if (cmp_pontos(r->user, r->index, r->user2, r->index2) == -1) {
        void *t = r->user; r->user = r->user2; r->user2 = t;
        int i = r->index; r->index = r->index2; r->index2 = i;
    }
}
static xmlXPathObjectPtr intervalo(xmlNodePtr ini, int ii, xmlNodePtr fim, int fi) {
    xmlXPathObjectPtr r = obj_novo(XPATH_RANGE);
    if (!r) return 0;
    r->user = ini; r->index = ii;
    r->user2 = fim; r->index2 = fi;
    ordena(r);
    return r;
}

/* ---------------------------------------------------------------- location sets */
xmlLocationSetPtr xmlXPtrLocationSetCreate(xmlXPathObjectPtr val) {
    xmlLocationSetPtr s = xml13_malloc(sizeof *s);
    if (!s) { xml13_erro("allocating locationset\n"); return 0; }
    memset(s, 0, sizeof *s);
    if (val) {
        s->locTab = xml13_malloc(10 * sizeof *s->locTab);
        if (!s->locTab) { xml13_free(s); return 0; }
        memset(s->locTab, 0, 10 * sizeof *s->locTab);
        s->locMax = 10;
        s->locTab[s->locNr++] = val;
    }
    return s;
}
void xmlXPtrLocationSetAdd(xmlLocationSetPtr cur, xmlXPathObjectPtr val) {
    if (!cur || !val) return;
    for (int i = 0; i < cur->locNr; i++)
        if (iguais(cur->locTab[i], val)) { obj_livre(val); return; }
    if (cur->locNr >= cur->locMax) {
        int novo = cur->locMax ? cur->locMax * 2 : 10;
        void *(**pre)(void *, size_t) = XF(void *(**)(void *, size_t), xmlRealloc);
        xmlXPathObjectPtr *t = pre && *pre ? (*pre)(cur->locTab, (size_t)novo * sizeof *t) : 0;
        if (!t) { xml13_erro("growing locationset\n"); return; }
        cur->locTab = t;
        cur->locMax = novo;
    }
    cur->locTab[cur->locNr++] = val;
}
xmlLocationSetPtr xmlXPtrLocationSetMerge(xmlLocationSetPtr val1, xmlLocationSetPtr val2) {
    if (!val1) return 0;
    if (!val2) return val1;
    for (int i = 0; i < val2->locNr; i++) xmlXPtrLocationSetAdd(val1, val2->locTab[i]);
    return val1;
}
void xmlXPtrLocationSetDel(xmlLocationSetPtr cur, xmlXPathObjectPtr val) {
    if (!cur || !val) return;
    int i;
    for (i = 0; i < cur->locNr; i++) if (cur->locTab[i] == val) break;
    if (i >= cur->locNr) return;
    cur->locNr--;
    for (; i < cur->locNr; i++) cur->locTab[i] = cur->locTab[i + 1];
    cur->locTab[cur->locNr] = 0;
}
void xmlXPtrLocationSetRemove(xmlLocationSetPtr cur, int val) {
    if (!cur || val < 0 || val >= cur->locNr) return;
    cur->locNr--;
    for (; val < cur->locNr; val++) cur->locTab[val] = cur->locTab[val + 1];
    cur->locTab[cur->locNr] = 0;
}
void xmlXPtrFreeLocationSet(xmlLocationSetPtr obj) {
    if (!obj) return;
    if (obj->locTab) {
        for (int i = 0; i < obj->locNr; i++) obj_livre(obj->locTab[i]);
        xml13_free(obj->locTab);
    }
    xml13_free(obj);
}
xmlXPathObjectPtr xmlXPtrWrapLocationSet(xmlLocationSetPtr val) {
    xmlXPathObjectPtr o = obj_novo(XPATH_LOCATIONSET);
    if (o) { o->user = val; o->index = o->index2 = 0; }
    return o;
}

/* ---------------------------------------------------------------- construtores de intervalos */
xmlXPathObjectPtr xmlXPtrNewRange(xmlNodePtr start, int startindex, xmlNodePtr end, int endindex) {
    if (!start || !end || startindex < 0 || endindex < 0) return 0;
    return intervalo(start, startindex, end, endindex);
}
xmlXPathObjectPtr xmlXPtrNewRangePoints(xmlXPathObjectPtr start, xmlXPathObjectPtr end) {
    if (!start || !end || start->type != XPATH_POINT || end->type != XPATH_POINT) return 0;
    return intervalo(start->user, start->index, end->user, end->index);
}
xmlXPathObjectPtr xmlXPtrNewRangePointNode(xmlXPathObjectPtr start, xmlNodePtr end) {
    if (!start || !end || start->type != XPATH_POINT) return 0;
    return intervalo(start->user, start->index, end, -1);
}
xmlXPathObjectPtr xmlXPtrNewRangeNodePoint(xmlNodePtr start, xmlXPathObjectPtr end) {
    if (!start || !end || end->type != XPATH_POINT) return 0;
    return intervalo(start, -1, end->user, end->index);
}
xmlXPathObjectPtr xmlXPtrNewRangeNodes(xmlNodePtr start, xmlNodePtr end) {
    if (!start || !end) return 0;
    return intervalo(start, -1, end, -1);
}
xmlXPathObjectPtr xmlXPtrNewCollapsedRange(xmlNodePtr start) {
    if (!start) return 0;
    return intervalo(start, -1, 0, -1);
}
xmlXPathObjectPtr xmlXPtrNewRangeNodeObject(xmlNodePtr start, xmlXPathObjectPtr end) {
    if (!start || !end) return 0;
    xmlNodePtr fn;
    int fi;
    switch (end->type) {
    case XPATH_POINT: fn = end->user; fi = end->index; break;
    case XPATH_RANGE: fn = end->user2; fi = end->index2; break;
    case XPATH_NODESET:
        if (!end->nodesetval || end->nodesetval->nodeNr <= 0) return 0;
        fn = end->nodesetval->nodeTab[end->nodesetval->nodeNr - 1];
        fi = -1;
        break;
    default: return 0;
    }
    return intervalo(start, -1, fn, fi);
}
xmlXPathObjectPtr xmlXPtrNewLocationSetNodes(xmlNodePtr start, xmlNodePtr end) {
    xmlXPathObjectPtr o = obj_novo(XPATH_LOCATIONSET);
    if (!o) return 0;
    o->index = o->index2 = 0;
    o->user = xmlXPtrLocationSetCreate(end ? xmlXPtrNewRangeNodes(start, end) : xmlXPtrNewCollapsedRange(start));
    return o;
}
xmlXPathObjectPtr xmlXPtrNewLocationSetNodeSet(xmlNodeSetPtr set) {
    xmlXPathObjectPtr o = obj_novo(XPATH_LOCATIONSET);
    if (!o) return 0;
    o->index = o->index2 = 0;
    xmlLocationSetPtr s = xmlXPtrLocationSetCreate(0);
    if (set && s)
        for (int i = 0; i < set->nodeNr; i++) xmlXPtrLocationSetAdd(s, xmlXPtrNewCollapsedRange(set->nodeTab[i]));
    o->user = s;
    return o;
}

/* ---------------------------------------------------------------- range-to() e o predicado */
void xmlXPtrRangeToFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    (void)nargs;
    /* na 2.9 range-to já não é uma função: o avaliador trata o passo, a chamada direta é erro */
    void (*err)(xmlXPathParserContextPtr, int) = XF(void (*)(xmlXPathParserContextPtr, int), xmlXPathErr);
    if (err) err(ctxt, XPATH_EXPR_ERROR);
}

static void xp_err(xmlXPathParserContextPtr c, int code) {
    void (*err)(xmlXPathParserContextPtr, int) = XF(void (*)(xmlXPathParserContextPtr, int), xmlXPathErr);
    if (err) err(c, code);
    else if (c) c->error = code;
}
static void pula_brancos(xmlXPathParserContextPtr c) {
    while (*c->cur == ' ' || *c->cur == '\t' || *c->cur == '\n' || *c->cur == '\r') c->cur++;
}
static xmlXPathObjectPtr copia_local(xmlXPathObjectPtr o) {
    if (!o) return 0;
    if (o->type == XPATH_POINT || o->type == XPATH_RANGE) {
        xmlXPathObjectPtr r = obj_novo(o->type);
        if (r) memcpy(r, o, sizeof *r);
        return r;
    }
    xmlXPathObjectPtr (*cp)(xmlXPathObjectPtr) = XF(xmlXPathObjectPtr (*)(xmlXPathObjectPtr), xmlXPathObjectCopy);
    return cp ? cp(o) : 0;
}
void xmlXPtrEvalRangePredicate(xmlXPathParserContextPtr ctxt) {
    if (!ctxt || !ctxt->context) return;
    xmlXPathObjectPtr (*pop)(xmlXPathParserContextPtr) = XF(xmlXPathObjectPtr (*)(xmlXPathParserContextPtr), valuePop);
    int (*push)(xmlXPathParserContextPtr, xmlXPathObjectPtr) =
        XF(int (*)(xmlXPathParserContextPtr, xmlXPathObjectPtr), valuePush);
    void (*eval)(xmlXPathParserContextPtr) = XF(void (*)(xmlXPathParserContextPtr), xmlXPathEvalExpr);
    int (*pred)(xmlXPathParserContextPtr, xmlXPathObjectPtr) =
        XF(int (*)(xmlXPathParserContextPtr, xmlXPathObjectPtr), xmlXPathEvaluatePredicateResult);
    xmlXPathObjectPtr (*nns)(xmlNodePtr) = XF(xmlXPathObjectPtr (*)(xmlNodePtr), xmlXPathNewNodeSet);
    if (!pop || !push || !eval || !pred || !nns) return;
    pula_brancos(ctxt);
    if (*ctxt->cur != '[') { xp_err(ctxt, XPATH_INVALID_PREDICATE_ERROR); return; }
    ctxt->cur++;
    pula_brancos(ctxt);
    if (!ctxt->value || ctxt->value->type != XPATH_LOCATIONSET) { xp_err(ctxt, XPATH_INVALID_TYPE); return; }
    xmlXPathObjectPtr obj = pop(ctxt);
    xmlLocationSetPtr velho = obj->user;
    const xmlChar *expr = ctxt->cur;
    ctxt->context->node = 0;
    if (!velho || velho->locNr == 0) {
        ctxt->context->contextSize = 0;
        ctxt->context->proximityPosition = 0;
        eval(ctxt);
        xmlXPathObjectPtr r = pop(ctxt);
        if (r) obj_livre(r);
        push(ctxt, obj);
        if (ctxt->error) return;
    } else {
        xmlLocationSetPtr novo = xmlXPtrLocationSetCreate(0);
        const xmlChar *depois = expr;
        for (int i = 0; i < velho->locNr; i++) {
            ctxt->cur = expr;
            xmlXPathObjectPtr tmp = nns(velho->locTab[i]->user);
            push(ctxt, tmp);
            ctxt->context->contextSize = velho->locNr;
            ctxt->context->proximityPosition = i + 1;
            eval(ctxt);
            if (ctxt->error) { xmlXPtrFreeLocationSet(novo); obj_livre(obj); return; }
            depois = ctxt->cur;
            xmlXPathObjectPtr r = pop(ctxt);
            if (pred(ctxt, r)) xmlXPtrLocationSetAdd(novo, copia_local(velho->locTab[i]));
            if (r) obj_livre(r);
            if (ctxt->value == tmp) obj_livre(pop(ctxt));
            ctxt->context->node = 0;
        }
        ctxt->cur = depois;
        obj_livre(obj);
        ctxt->context->node = 0;
        ctxt->context->contextSize = -1;
        ctxt->context->proximityPosition = -1;
        push(ctxt, xmlXPtrWrapLocationSet(novo));
    }
    pula_brancos(ctxt);
    if (*ctxt->cur != ']') { xp_err(ctxt, XPATH_INVALID_PREDICATE_ERROR); return; }
    ctxt->cur++;
    pula_brancos(ctxt);
}

/* ---------------------------------------------------------------- lista de nós de um local */
typedef struct { xmlNodePtr no; int idx; } borda;

static int eh_texto(xmlNodePtr n) { return n->type == XML_TEXT_NODE || n->type == XML_CDATA_SECTION_NODE; }
static xmlNodePtr enesimo_elem(xmlNodePtr n, int k) {
    int i = 0;
    for (xmlNodePtr c = n->children; c; c = c->next)
        if (c->type == XML_ELEMENT_NODE || c->type == XML_DOCUMENT_NODE || c->type == XML_HTML_DOCUMENT_NODE)
            if (++i == k) return c;
    return 0;
}
static int descende(xmlNodePtr d, xmlNodePtr a) { for (; d; d = d->parent) if (d == a) return 1; return 0; }
static xmlNodePtr filho_que_contem(xmlNodePtr n, xmlNodePtr d) {
    for (; d && d->parent != n; d = d->parent) {}
    return d;
}

static xmlNodePtr copia_entre(xmlNodePtr n, const borda *s, const borda *e) {
    xmlNodePtr (*cpn)(xmlNodePtr, int) = XF(xmlNodePtr (*)(xmlNodePtr, int), xmlCopyNode);
    xmlNodePtr (*ntl)(const xmlChar *, int) = XF(xmlNodePtr (*)(const xmlChar *, int), xmlNewTextLen);
    xmlNodePtr (*add)(xmlNodePtr, xmlNodePtr) = XF(xmlNodePtr (*)(xmlNodePtr, xmlNodePtr), xmlAddChild);
    if (!cpn || !ntl || !add) return 0;
    if (eh_texto(n)) {
        const xmlChar *c = n->content;
        int len = c ? (int)strlen((const char *)c) : 0;
        int de = s && s->no == n && s->idx > 1 ? s->idx - 1 : 0;
        int ate = e && e->no == n && e->idx >= 0 ? e->idx : len;
        if (de > len) de = len;
        if (ate > len) ate = len;
        if (ate < de) ate = de;
        return ntl(c ? c + de : 0, ate - de);
    }
    if (!s && !e) return cpn(n, 1);
    switch (n->type) {
    case XML_ATTRIBUTE_NODE: case XML_NAMESPACE_DECL: case XML_DTD_NODE: case XML_ELEMENT_DECL:
    case XML_ATTRIBUTE_DECL: case XML_ENTITY_DECL: case XML_ENTITY_NODE:
        return 0;
    default: break;
    }
    xmlNodePtr r = cpn(n, 2);
    if (!r) return 0;
    xmlNodePtr pri = n->children, ult = 0;
    if (s) pri = s->no == n ? (s->idx > 1 ? enesimo_elem(n, s->idx - 1) : n->children) : filho_que_contem(n, s->no);
    if (e) ult = e->no == n ? (e->idx > 1 ? enesimo_elem(n, e->idx - 1) : 0) : filho_que_contem(n, e->no);
    for (xmlNodePtr c = pri; c; c = c->next) {
        const borda *s2 = s && s->no != n && c == pri ? s : 0;
        const borda *e2 = e && e->no != n && c == ult ? e : 0;
        xmlNodePtr sub = copia_entre(c, s2, e2);
        if (sub) add(r, sub);
        if (c == ult) break;
    }
    return r;
}
static xmlNodePtr lista_intervalo(xmlXPathObjectPtr r) {
    xmlNodePtr (*cpn)(xmlNodePtr, int) = XF(xmlNodePtr (*)(xmlNodePtr, int), xmlCopyNode);
    xmlNodePtr (*sib)(xmlNodePtr, xmlNodePtr) = XF(xmlNodePtr (*)(xmlNodePtr, xmlNodePtr), xmlAddNextSibling);
    xmlNodePtr ini = r->user, fim = r->user2;
    if (!ini || !cpn || !sib) return 0;
    if (!fim) return cpn(ini, 1);
    borda S = {ini, r->index}, E = {fim, r->index2};
    if (ini == fim || descende(fim, ini)) return copia_entre(ini, &S, &E);
    if (descende(ini, fim)) return copia_entre(fim, &S, &E);
    xmlNodePtr a = ini->parent;
    while (a && !descende(fim, a)) a = a->parent;
    if (!a) return 0;
    xmlNodePtr cs = filho_que_contem(a, ini), ce = filho_que_contem(a, fim);
    xmlNodePtr lista = 0, ultimo = 0;
    for (xmlNodePtr c = cs; c; c = c->next) {
        xmlNodePtr sub = copia_entre(c, c == cs ? &S : 0, c == ce ? &E : 0);
        if (sub) {
            if (!lista) lista = ultimo = sub;
            else { xmlNodePtr x = sib(ultimo, sub); if (x) ultimo = x; }
        }
        if (c == ce) break;
    }
    return lista;
}
xmlNodePtr xmlXPtrBuildNodeList(xmlXPathObjectPtr obj) {
    if (!obj) return 0;
    xmlNodePtr (*cpn)(xmlNodePtr, int) = XF(xmlNodePtr (*)(xmlNodePtr, int), xmlCopyNode);
    xmlNodePtr (*sib)(xmlNodePtr, xmlNodePtr) = XF(xmlNodePtr (*)(xmlNodePtr, xmlNodePtr), xmlAddNextSibling);
    if (!cpn || !sib) return 0;
    xmlNodePtr lista = 0, ultimo = 0;
    switch (obj->type) {
    case XPATH_NODESET: {
        xmlNodeSetPtr s = obj->nodesetval;
        if (!s) return 0;
        for (int i = 0; i < s->nodeNr; i++) {
            xmlNodePtr n = s->nodeTab[i];
            if (!n) continue;
            switch (n->type) {
            case XML_ATTRIBUTE_NODE: case XML_NAMESPACE_DECL: case XML_DOCUMENT_TYPE_NODE:
            case XML_DOCUMENT_FRAG_NODE: case XML_NOTATION_NODE: case XML_DTD_NODE: case XML_ELEMENT_DECL:
            case XML_ATTRIBUTE_DECL: case XML_ENTITY_DECL:
                continue;
            default: break;
            }
            xmlNodePtr c = cpn(n, 1);
            if (!c) continue;
            if (!ultimo) lista = ultimo = c;
            else { sib(ultimo, c); if (ultimo->next) ultimo = ultimo->next; }
        }
        break;
    }
    case XPATH_LOCATIONSET: {
        xmlLocationSetPtr s = obj->user;
        if (!s) return 0;
        for (int i = 0; i < s->locNr; i++) {
            xmlNodePtr t = xmlXPtrBuildNodeList(s->locTab[i]);
            if (!t) continue;
            if (!ultimo) lista = ultimo = t;
            else sib(ultimo, t);
            while (ultimo->next) ultimo = ultimo->next;
        }
        break;
    }
    case XPATH_RANGE: return lista_intervalo(obj);
    case XPATH_POINT: return obj->user ? cpn(obj->user, 0) : 0;
    default: break;
    }
    return lista;
}

/* ================================================================ xmlmodule.h */
typedef struct _xmlModule { xmlChar *name; void *handle; } xmlModule, *xmlModulePtr;
enum { XML_MODULE_LAZY = 1, XML_MODULE_LOCAL = 2 };

xmlModulePtr xmlModuleOpen(const char *name, int options) {
    if (!name) return 0;
    xmlModulePtr m = xml13_malloc(sizeof *m);
    if (!m) { xml13_erro("creating module\n"); return 0; }
    memset(m, 0, sizeof *m);
    /* RTLD_LAZY 1 / RTLD_NOW 2, RTLD_GLOBAL 8 (a 2.9 abre sempre global) */
    m->handle = dlopen(name, (options & XML_MODULE_LAZY ? 1 : 2) | 8);
    if (!m->handle) {
        xml13_free(m);
        xml13_erro("failed to open %s\n", name);
        return 0;
    }
    m->name = xml13_strdup(name);
    return m;
}
int xmlModuleSymbol(xmlModulePtr module, const char *name, void **symbol) {
    if (!module || !symbol || !name) { xml13_erro("null parameter\n"); return -1; }
    *symbol = dlsym(module->handle, name);
    if (!*symbol) { xml13_erro("failed to find symbol: %s\n", name); return -1; }
    return 0;
}
int xmlModuleFree(xmlModulePtr module) {
    if (!module) { xml13_erro("null module pointer\n"); return -1; }
    xml13_free(module->name);
    xml13_free(module);
    return 0;
}
int xmlModuleClose(xmlModulePtr module) {
    if (!module) { xml13_erro("null module pointer\n"); return -1; }
    if (!module->handle) return -1;
    int r = dlclose(module->handle);
    if (r) { xml13_erro("failed to close: %s\n", module->name ? (const char *)module->name : ""); return -2; }
    xmlModuleFree(module);
    return 0;
}
