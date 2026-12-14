/*
 * mOS libSystem — libxslt: execução da transformação (transform.h, variables.h, templates.h, attributes.h,
 * namespaces.h). Contexto, pilha de variáveis, RVTs, construtor de sequência, instruções XSLT 1.0, aplicação
 * de templates com as regras embutidas e as entradas xsltApplyStylesheet/xsltRunStylesheet.
 */
#include "xslt_onda13.h"

static int espaco(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static int eh_xslt_ns(const xmlNs *ns) {
    return ns && ns->href && !strcmp((const char *)ns->href, (const char *)XSLT_NAMESPACE);
}
#define PARADO(c) ((c)->state == XSLT_STATE_STOPPED)

xslt13_exec *xslt13_exec_de(xsltTransformContextPtr ctxt) { return ctxt ? (xslt13_exec *)ctxt->cache : 0; }

/* ================================================================ XPath */
xmlXPathObjectPtr xslt13_avalia(xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp, xmlNodePtr no, xmlNsPtr *ns,
                                int nsNr) {
    if (!ctxt || !comp || !ctxt->xpathCtxt) return 0;
    xmlXPathContextPtr xp = ctxt->xpathCtxt;
    xmlNodePtr vno = xp->node;
    xmlDocPtr vdoc = xp->doc;
    xmlNsPtr *vns = xp->namespaces;
    int vnr = xp->nsNr;
    xp->node = no;
    if (no) xp->doc = (no->type == XML_DOCUMENT_NODE || no->type == XML_HTML_DOCUMENT_NODE) ? (xmlDocPtr)no : no->doc;
    xp->namespaces = ns;
    xp->nsNr = nsNr;
    xmlXPathObjectPtr r = L.XPCompiledEval(comp, xp);
    xp->node = vno;
    xp->doc = vdoc;
    xp->namespaces = vns;
    xp->nsNr = vnr;
    if (!r) {
        xslt13_exec *ex = ctxt->cache ? xslt13_exec_de(ctxt) : 0;
        if (ex && ex->global_msg)
            xsltTransformError(ctxt, 0, ctxt->inst, "Evaluating global variable %s failed\n", ex->global_msg);
        else xsltTransformError(ctxt, 0, ctxt->inst, "XPath evaluation returned no result.\n");
        ctxt->state = XSLT_STATE_STOPPED;
    }
    return r;
}
xmlChar *xsltEvalXPathStringNs(xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp, int nsNr, xmlNsPtr *nsList) {
    if (!ctxt || !comp) return 0;
    xmlXPathObjectPtr r = xslt13_avalia(ctxt, comp, ctxt->node, nsList, nsNr);
    if (!r) return 0;
    xmlChar *s = L.XPCastToString(r);
    L.XPFreeObject(r);
    return s;
}
xmlChar *xsltEvalXPathString(xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp) {
    return xsltEvalXPathStringNs(ctxt, comp, 0, 0);
}
int xsltEvalXPathPredicate(xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp, xmlNsPtr *nsList, int nsNr) {
    if (!ctxt || !comp) return 0;
    xmlXPathObjectPtr r = xslt13_avalia(ctxt, comp, ctxt->node, nsList, nsNr);
    if (!r) return 0;
    int v;
    if (r->type == XPATH_NUMBER) v = r->floatval == (double)ctxt->xpathCtxt->proximityPosition;
    else v = L.XPCastToBoolean(r);
    L.XPFreeObject(r);
    return v;
}

/* ================================================================ AVT */
xmlChar *xsltEvalAVT(xsltTransformContextPtr ctxt, void *avt, xmlNodePtr node) {
    (void)node;
    xslt13_avt *a = avt;
    if (!ctxt || !a) return 0;
    xmlChar *r = 0;
    for (int i = 0; i < a->n; i++) {
        if (!a->comps[i]) {
            r = xslt13_strcat(r, a->partes[i]);
            continue;
        }
        xmlChar *v = xsltEvalXPathStringNs(ctxt, a->comps[i], a->nsNr, a->nsList);
        if (!v) { xml13_free(r); return 0; }
        r = xslt13_strcat(r, v);
        xml13_free(v);
    }
    return r ? r : xml13_strdup("");
}
xmlChar *xsltAttrTemplateValueProcessNode(xsltTransformContextPtr ctxt, const xmlChar *str, xmlNodePtr inst) {
    if (!str) return 0;
    if (!*str) return xml13_strdup("");
    int nr = 0;
    xmlNsPtr *ns = inst ? xslt13_ns_lista(inst, &nr) : 0;
    xmlChar *r = 0;
    const xmlChar *p = str, *lit = str;
    while (*p) {
        if (*p == '{' && p[1] == '{') {
            xmlChar *t = xml13_strndup((const char *)lit, (size_t)(p - lit + 1));
            r = xslt13_strcat(r, t);
            xml13_free(t);
            p += 2;
            lit = p;
            continue;
        }
        if (*p == '}' && p[1] == '}') {
            xmlChar *t = xml13_strndup((const char *)lit, (size_t)(p - lit + 1));
            r = xslt13_strcat(r, t);
            xml13_free(t);
            p += 2;
            lit = p;
            continue;
        }
        if (*p == '{') {
            xmlChar *t = xml13_strndup((const char *)lit, (size_t)(p - lit));
            r = xslt13_strcat(r, t);
            xml13_free(t);
            const xmlChar *e = p + 1;
            xmlChar q = 0;
            while (*e && (q || *e != '}')) {
                if (q) { if (*e == q) q = 0; }
                else if (*e == '"' || *e == '\'') q = *e;
                e++;
            }
            if (!*e) {
                xsltTransformError(ctxt, 0, inst, "xsltAttrTemplateValueProcessNode: unmatched '{'\n");
                r = xslt13_strcat(r, p);
                lit = p + strlen((const char *)p);
                p = lit;
                break;
            }
            xmlChar *ex = xml13_strndup((const char *)p + 1, (size_t)(e - p - 1));
            xmlXPathCompExprPtr c = L.XPCompile(ex);
            xml13_free(ex);
            if (c) {
                xmlChar *v = xsltEvalXPathStringNs(ctxt, c, nr, ns);
                L.XPFreeCompExpr(c);
                if (v) { r = xslt13_strcat(r, v); xml13_free(v); }
            }
            p = e + 1;
            lit = p;
            continue;
        }
        p++;
    }
    if (p > lit) {
        xmlChar *t = xml13_strndup((const char *)lit, (size_t)(p - lit));
        r = xslt13_strcat(r, t);
        xml13_free(t);
    }
    xml13_free(ns);
    return r ? r : xml13_strdup("");
}
xmlChar *xsltAttrTemplateValueProcess(xsltTransformContextPtr ctxt, const xmlChar *attr) {
    return xsltAttrTemplateValueProcessNode(ctxt, attr, ctxt ? ctxt->inst : 0);
}
xmlChar *xsltEvalAttrValueTemplate(xsltTransformContextPtr ctxt, xmlNodePtr inst, const xmlChar *name, const xmlChar *ns) {
    if (!ctxt || !inst || !name) return 0;
    xmlChar *e = xsltGetNsProp(inst, name, ns);
    if (!e) return 0;
    xmlChar *r = xsltAttrTemplateValueProcessNode(ctxt, e, inst);
    xml13_free(e);
    return r;
}
const xmlChar *xsltEvalStaticAttrValueTemplate(xsltStylesheetPtr style, xmlNodePtr inst, const xmlChar *name,
                                               const xmlChar *ns, int *found) {
    if (!style || !inst || !name || !found) return 0;
    xmlChar *e = xsltGetNsProp(inst, name, ns);
    if (!e) { *found = 0; return 0; }
    *found = 1;
    if (strchr((const char *)e, '{')) { xml13_free(e); return 0; }
    const xmlChar *r = xslt13_dict(style, e);
    xml13_free(e);
    return r;
}
xmlNodePtr *xsltTemplateProcess(xsltTransformContextPtr ctxt, xmlNodePtr node) {
    /* como no libxslt 1.1.35: entrada antiga que não gera nós e devolve NULL */
    (void)ctxt;
    (void)node;
    return 0;
}

/* ================================================================ namespaces no resultado */
xmlNsPtr xsltGetSpecialNamespace(xsltTransformContextPtr ctxt, xmlNodePtr invocNode, const xmlChar *nsName,
                                 const xmlChar *nsPrefix, xmlNodePtr target) {
    (void)ctxt; (void)invocNode;
    if (!target || target->type != XML_ELEMENT_NODE) return 0;
    if (!nsName || !*nsName) {
        if (!nsPrefix) {
            /* desdeclara o default se o escopo tiver um */
            xmlNsPtr d = L.SearchNs(target->doc, target, 0);
            if (d && d->href && d->href[0]) {
                int ja = 0;
                for (xmlNsPtr n = target->nsDef; n; n = n->next) if (!n->prefix) ja = 1;
                if (!ja) L.NewNs(target, (const xmlChar *)"", 0);
            }
        }
        return 0;
    }
    if (nsPrefix && !strcmp((const char *)nsPrefix, "xml")) return L.SearchNs(target->doc, target, nsPrefix);
    xmlNsPtr ns = L.SearchNs(target->doc, target, nsPrefix);
    if (ns && xslt13_streq(ns->href, nsName)) return ns;
    /* já declarado neste elemento com outro href: novo prefixo */
    int conflito = 0;
    for (xmlNsPtr n = target->nsDef; n; n = n->next) if (xslt13_streq(n->prefix, nsPrefix)) conflito = 1;
    if (!conflito && !(nsPrefix == 0 && target->ns && !target->ns->prefix && target->ns != ns))
        return L.NewNs(target, nsName, nsPrefix);
    /* procura um prefixo já ligado a esse href */
    for (xmlNsPtr n = target->nsDef; n; n = n->next) if (n->prefix && xslt13_streq(n->href, nsName)) return n;
    char pre[24];
    for (int i = 1; i < 1000; i++) {
        snprintf(pre, sizeof pre, "ns_%d", i);
        xmlNsPtr t = L.SearchNs(target->doc, target, (const xmlChar *)pre);
        if (!t) return L.NewNs(target, nsName, (const xmlChar *)pre);
        if (xslt13_streq(t->href, nsName)) return t;
    }
    return 0;
}
xmlNsPtr xsltGetPlainNamespace(xsltTransformContextPtr ctxt, xmlNodePtr cur, xmlNsPtr ns, xmlNodePtr out) {
    if (!ns || !out) return 0;
    return xsltGetSpecialNamespace(ctxt, cur, ns->href, ns->prefix, out);
}
xmlNsPtr xsltGetNamespace(xsltTransformContextPtr ctxt, xmlNodePtr cur, xmlNsPtr ns, xmlNodePtr out) {
    if (!ns || !out) return 0;
    const xmlChar *href = ns->href, *pre = ns->prefix;
    int sem = 0;
    xmlNsPtr a = ctxt ? xslt13_alias(ctxt->style, href, &sem) : 0;
    if (sem) return xsltGetSpecialNamespace(ctxt, cur, 0, 0, out);
    if (a) href = a->href;
    return xsltGetSpecialNamespace(ctxt, cur, href, pre, out);
}
xmlNsPtr xsltCopyNamespace(xsltTransformContextPtr ctxt, xmlNodePtr elem, xmlNsPtr ns) {
    (void)ctxt;
    if (!ns || ns->type != XML_NAMESPACE_DECL) return 0;
    if (elem && elem->type != XML_ELEMENT_NODE) return L.NewNs(0, ns->href, ns->prefix);
    return L.NewNs(elem, ns->href, ns->prefix);
}
xmlNsPtr xsltCopyNamespaceList(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNsPtr cur) {
    if (!cur || cur->type != XML_NAMESPACE_DECL) return 0;
    if (node && node->type != XML_ELEMENT_NODE) node = 0;
    xmlNsPtr ret = 0, p = 0;
    for (; cur && cur->type == XML_NAMESPACE_DECL; cur = cur->next) {
        if (node) {
            if (node->ns && xslt13_streq(node->ns->prefix, cur->prefix) && xslt13_streq(node->ns->href, cur->href)) continue;
            xmlNsPtr t = L.SearchNs(node->doc, node, cur->prefix);
            if (t && xslt13_streq(t->href, cur->href)) continue;
        }
        if (xslt13_streq(cur->href, XSLT_NAMESPACE)) continue;
        int sem = 0;
        xmlNsPtr a = ctxt ? xslt13_alias(ctxt->style, cur->href, &sem) : 0;
        if (sem) continue;
        xmlNsPtr q = L.NewNs(node, a ? a->href : cur->href, cur->prefix);
        if (!q) continue;
        if (!ret) ret = q;
        if (!node) { if (p) p->next = q; }
        p = q;
    }
    return ret;
}
/* declara uma ns de cópia no elemento se o escopo ainda não a tiver */
static void ns_se_preciso(xmlNodePtr el, const xmlChar *href, const xmlChar *pre) {
    if (pre && !strcmp((const char *)pre, "xml")) return;
    xmlNsPtr t = L.SearchNs(el->doc, el, pre);
    if (t && xslt13_streq(t->href, href)) return;
    if (!t && !pre && (!href || !*href)) return;
    for (xmlNsPtr n = el->nsDef; n; n = n->next) if (xslt13_streq(n->prefix, pre)) return;
    L.NewNs(el, href, pre);
}

/* ================================================================ saída */
static int em_cdata(xsltTransformContextPtr ctxt, xmlNodePtr t) {
    if (!t || t->type != XML_ELEMENT_NODE) return 0;
    const xmlChar *h = t->ns ? t->ns->href : 0;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        if (s->cdataSection && L.HashLookup2(s->cdataSection, t->name, h)) return 1;
    return 0;
}
xmlNodePtr xsltCopyTextString(xsltTransformContextPtr ctxt, xmlNodePtr target, const xmlChar *string, int noescape) {
    if (!ctxt || !target || !string || !*string) return 0;
    if (!noescape && em_cdata(ctxt, target)) {
        if (target->last && target->last->type == XML_CDATA_SECTION_NODE) {
            L.NodeAddContentLen(target->last, string, (int)strlen((const char *)string));
            return target->last;
        }
        xmlNodePtr c = L.NewCDataBlock(ctxt->output, string, (int)strlen((const char *)string));
        if (c) L.AddChild(target, c);
        return c;
    }
    xmlNodePtr t = L.NewDocText(ctxt->output, string);
    if (!t) return 0;
    if (noescape) t->name = L.StringTextNoenc;
    xmlNodePtr r = L.AddChild(target, t);
    return r ? r : target->last;
}
static xmlNodePtr texto_no(xsltTransformContextPtr ctxt, xmlNodePtr target, xmlNodePtr src) {
    int noesc = src->type == XML_TEXT_NODE && src->name == L.StringTextNoenc;
    return xsltCopyTextString(ctxt, target, src->content, noesc);
}
static xmlNodePtr adiciona(xsltTransformContextPtr ctxt, xmlNodePtr n) {
    if (!n) return 0;
    if (!ctxt->insert) { L.FreeNode(n); return 0; }
    return L.AddChild(ctxt->insert, n);
}

/* cópia de nós do fonte para o resultado */
xmlNodePtr xslt13_copia(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr insert, int raso, int topo) {
    if (!node || !insert) return 0;
    switch (node->type) {
    case XML_ELEMENT_NODE: {
        xmlNodePtr c = L.NewDocNode(ctxt->output, 0, node->name, 0);
        if (!c) return 0;
        xmlNodePtr r = L.AddChild(insert, c);
        if (!r) return 0;
        if (topo && !raso) {
            int nr = 0;
            xmlNsPtr *l = xslt13_ns_lista(node, &nr);
            for (int i = 0; i < nr; i++) ns_se_preciso(c, l[i]->href, l[i]->prefix);
            xml13_free(l);
        } else
            for (xmlNsPtr n = node->nsDef; n; n = n->next) ns_se_preciso(c, n->href, n->prefix);
        if (node->ns) c->ns = xsltGetSpecialNamespace(ctxt, node, node->ns->href, node->ns->prefix, c);
        else xsltGetSpecialNamespace(ctxt, node, 0, 0, c);
        if (!raso) {
            for (xmlAttrPtr a = node->properties; a; a = a->next) xslt13_copia(ctxt, (xmlNodePtr)a, c, 0, 0);
            for (xmlNodePtr f = node->children; f; f = f->next) xslt13_copia(ctxt, f, c, 0, 0);
        }
        return c;
    }
    case XML_ATTRIBUTE_NODE: {
        if (insert->type != XML_ELEMENT_NODE) return 0;
        if (insert->children) {
            xsltTransformError(ctxt, 0, ctxt->inst, "Attribute nodes must be added before any child nodes to an element.\n");
            return 0;
        }
        xmlAttrPtr a = (xmlAttrPtr)node;
        xmlNsPtr ns = 0;
        if (a->ns) ns = xsltGetSpecialNamespace(ctxt, node, a->ns->href, a->ns->prefix ? a->ns->prefix : (const xmlChar *)"ns_1", insert);
        xmlChar *v = L.NodeListGetString(a->doc, a->children, 1);
        xmlAttrPtr r = L.SetNsProp(insert, ns, a->name, v ? v : (const xmlChar *)"");
        xml13_free(v);
        return (xmlNodePtr)r;
    }
    case XML_TEXT_NODE:
    case XML_CDATA_SECTION_NODE:
        return texto_no(ctxt, insert, node);
    case XML_COMMENT_NODE: {
        xmlNodePtr c = L.NewDocComment(ctxt->output, node->content);
        return c ? L.AddChild(insert, c) : 0;
    }
    case XML_PI_NODE: {
        xmlNodePtr c = L.NewDocPI(ctxt->output, node->name, node->content);
        return c ? L.AddChild(insert, c) : 0;
    }
    case XML_DOCUMENT_NODE:
    case XML_HTML_DOCUMENT_NODE:
        for (xmlNodePtr f = node->children; f; f = f->next)
            if (f->type != XML_DTD_NODE) xslt13_copia(ctxt, f, insert, raso, 1);
        return insert;
    case XML_NAMESPACE_DECL: {
        xmlNsPtr ns = (xmlNsPtr)node;
        if (insert->type == XML_ELEMENT_NODE && !xslt13_streq(ns->prefix, (const xmlChar *)"xml"))
            ns_se_preciso(insert, ns->href, ns->prefix);
        return 0;
    }
    default:
        return 0;
    }
}

/* ================================================================ RVT */
xmlDocPtr xsltCreateRVT(xsltTransformContextPtr ctxt) {
    if (!ctxt) return 0;
    xmlDocPtr d = L.NewDoc(0);
    if (!d) return 0;
    d->name = (char *)xml13_strdup(" fake node libxslt");
    d->doc = d;
    d->parent = 0;
    if (ctxt->dict && !d->dict) {
        d->dict = ctxt->dict;
        L.DictReference(d->dict);
    }
    return d;
}
static int empilha_rvt(xsltRVTListPtr *lista, xmlDocPtr RVT) {
    xsltRVTListPtr n = xml13_malloc(sizeof *n);
    if (!n) return -1;
    n->RVT = RVT;
    n->next = *lista;
    *lista = n;
    return 0;
}
int xsltRegisterTmpRVT(xsltTransformContextPtr ctxt, xmlDocPtr RVT) {
    if (!ctxt || !RVT) return -1;
    RVT->psvi = XSLT13_RVT_LOCAL;
    return empilha_rvt(&ctxt->tmpRVTList, RVT);
}
int xsltRegisterLocalRVT(xsltTransformContextPtr ctxt, xmlDocPtr RVT) {
    if (!ctxt || !RVT) return -1;
    RVT->psvi = XSLT13_RVT_LOCAL;
    return empilha_rvt(&ctxt->localRVTList, RVT);
}
int xsltRegisterPersistRVT(xsltTransformContextPtr ctxt, xmlDocPtr RVT) {
    if (!ctxt || !RVT) return -1;
    RVT->psvi = XSLT13_RVT_GLOBAL;
    return empilha_rvt(&ctxt->persistRVTList, RVT);
}
void xsltReleaseRVT(xsltTransformContextPtr ctxt, xmlDocPtr RVT) {
    (void)ctxt;
    if (!RVT) return;
    if (RVT->_private) RVT->_private = 0;
    L.FreeDoc(RVT);
}
void xsltReleaseRVTList(xsltTransformContextPtr ctxt, xsltRVTListPtr list) {
    while (list) {
        xsltRVTListPtr n = list->next;
        xsltReleaseRVT(ctxt, list->RVT);
        xml13_free(list);
        list = n;
    }
}
void xsltFreeRVTs(xsltTransformContextPtr ctxt) {
    if (!ctxt) return;
    xsltReleaseRVTList(ctxt, ctxt->tmpRVTList);
    xsltReleaseRVTList(ctxt, ctxt->localRVTList);
    xsltReleaseRVTList(ctxt, ctxt->persistRVTList);
    ctxt->tmpRVTList = ctxt->localRVTList = ctxt->persistRVTList = 0;
}
int xsltFlagRVTs(xsltTransformContextPtr ctxt, xmlXPathObjectPtr obj, intptr_t val) {
    if (!ctxt || !obj) return -1;
    if (obj->type != XPATH_NODESET && obj->type != XPATH_XSLT_TREE) return 0;
    xmlNodeSetPtr s = obj->nodesetval;
    if (!s) return 0;
    for (int i = 0; i < s->nodeNr; i++) {
        xmlNodePtr n = s->nodeTab[i];
        xmlDocPtr d = (n->type == XML_DOCUMENT_NODE) ? (xmlDocPtr)n : n->doc;
        if (d && d->name && d->name[0] == ' ') d->psvi = (void *)val;
    }
    return 0;
}
int xsltExtensionInstructionResultRegister(xsltTransformContextPtr ctxt, xmlXPathObjectPtr obj) {
    /* sem efeito desde o libxslt 1.1.27: os RVTs ficam com a variável que os criou */
    (void)ctxt;
    (void)obj;
    return 0;
}
int xsltExtensionInstructionResultFinalize(xsltTransformContextPtr ctxt) {
    (void)ctxt;
    xsltGenericError(xsltGenericErrorContext,
                     "xsltExtensionInstructionResultFinalize is unsupported in this release of libxslt.\n");
    return -1;
}

/* ================================================================ variáveis */
static void elem_livre(xsltStackElemPtr e) {
    if (!e) return;
    if (e->value) L.XPFreeObject(e->value);
    xsltRVTListPtr f = e->fragment;
    while (f) {
        xsltRVTListPtr n = f->next;
        if (f->RVT) L.FreeDoc(f->RVT);
        xml13_free(f);
        f = n;
    }
    xml13_free(e);
}
void xsltFreeStackElemList(xsltStackElemPtr elem) {
    while (elem) {
        xsltStackElemPtr n = elem->next;
        elem_livre(elem);
        elem = n;
    }
}
static int empilha_var(xsltTransformContextPtr ctxt, xsltStackElemPtr v) {
    if (ctxt->varsNr >= ctxt->maxTemplateVars && ctxt->maxTemplateVars > 0) {
        xsltTransformError(ctxt, 0, 0,
                           "xsltApplySequenceConstructor: A potential infinite template recursion was detected.\n"
                           "You can adjust maxTemplateVars (--maxvars) in order to raise the maximum number of variables/params (currently set to %d).\n",
                           ctxt->maxTemplateVars);
        ctxt->state = XSLT_STATE_STOPPED;
        return -1;
    }
    if (ctxt->varsNr >= ctxt->varsMax) {
        int m = ctxt->varsMax ? ctxt->varsMax * 2 : 10;
        xsltStackElemPtr *t = xml13_realloc_seguro(ctxt->varsTab, (size_t)m * sizeof *t);
        if (!t) return -1;
        ctxt->varsTab = t;
        ctxt->varsMax = m;
    }
    ctxt->varsTab[ctxt->varsNr++] = v;
    ctxt->vars = v;
    return 0;
}
int xsltAddStackElemList(xsltTransformContextPtr ctxt, xsltStackElemPtr elems) {
    if (!ctxt || !elems) return -1;
    for (; elems; elems = elems->next)
        if (empilha_var(ctxt, elems) < 0) return -1;
    return 0;
}
int xsltLocalVariablePush(xsltTransformContextPtr ctxt, xsltStackElemPtr variable, int level) {
    if (!ctxt || !variable) return -1;
    if (empilha_var(ctxt, variable) < 0) return -1;
    variable->level = level;
    return 0;
}
void xsltLocalVariablePop(xsltTransformContextPtr ctxt, int limitNr, int level) {
    if (!ctxt || ctxt->varsNr <= 0) return;
    while (ctxt->varsNr > 0) {
        if (ctxt->varsNr <= limitNr) break;
        xsltStackElemPtr v = ctxt->varsTab[ctxt->varsNr - 1];
        if (v->level <= level) break;
        if (v->level >= 0) xsltFreeStackElemList(v);
        ctxt->varsNr--;
    }
    ctxt->vars = ctxt->varsNr > 0 ? ctxt->varsTab[ctxt->varsNr - 1] : 0;
}
static xsltStackElemPtr procura_local(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *uri) {
    for (int i = ctxt->varsNr; i > ctxt->varsBase && i > 0; i--) {
        xsltStackElemPtr v = ctxt->varsTab[i - 1];
        if (xslt13_streq(v->name, name) && xslt13_streq(v->nameURI, uri)) return v;
    }
    return 0;
}
static xmlXPathObjectPtr valor_var(xsltTransformContextPtr ctxt, xsltStackElemPtr e, xsltStylePreCompPtr c) {
    xmlXPathObjectPtr r = 0;
    xmlNodePtr velho_inst = ctxt->inst;
    if (e->tree) ctxt->inst = e->tree;
    if (c && c->comp) {
        r = xslt13_avalia(ctxt, c->comp, ctxt->node, c->nsList, c->nsNr);
    } else if (e->tree && e->tree->children) {
        xmlDocPtr rvt = xsltCreateRVT(ctxt);
        if (rvt) {
            xsltRVTListPtr f = xml13_malloc(sizeof *f);
            if (f) { f->RVT = rvt; f->next = e->fragment; e->fragment = f; }
            xmlDocPtr vout = ctxt->output;
            xmlNodePtr vins = ctxt->insert;
            ctxt->output = rvt;
            ctxt->insert = (xmlNodePtr)rvt;
            xslt13_seq(ctxt, ctxt->node, e->tree->children);
            ctxt->insert = vins;
            ctxt->output = vout;
            r = L.XPNewValueTree((xmlNodePtr)rvt);
            if (r) r->boolval = 0;
            else r = L.XPNewString((const xmlChar *)"");
            if (!f) L.FreeDoc(rvt);
        }
    } else r = L.XPNewString((const xmlChar *)"");
    ctxt->inst = velho_inst;
    return r;
}
static xsltStackElemPtr nova_var(xsltTransformContextPtr ctxt, xsltStylePreCompPtr c, xmlNodePtr inst) {
    xsltStackElemPtr e = xml13_malloc(sizeof *e);
    if (!e) return 0;
    memset(e, 0, sizeof *e);
    e->comp = c;
    e->name = c ? c->name : 0;
    e->nameURI = c ? c->ns : 0;
    e->select = c ? c->select : 0;
    e->tree = inst;
    e->context = ctxt;
    return e;
}
static xsltStackElemPtr constroi_var(xsltTransformContextPtr ctxt, xsltStylePreCompPtr c, xmlNodePtr inst) {
    xsltStackElemPtr e = nova_var(ctxt, c, inst);
    if (!e) return 0;
    e->value = valor_var(ctxt, e, c);
    e->computed = 1;
    return e;
}
static xsltStylePreCompPtr precomp_de(xmlNodePtr inst) {
    xsltStylePreCompPtr c = inst ? inst->psvi : 0;
    if (!c || (void *)c == (void *)xsltExtMarker) return 0;
    return c;
}
void xsltParseStylesheetVariable(xsltTransformContextPtr ctxt, xmlNodePtr inst) {
    if (!ctxt || !inst) return;
    xsltStylePreCompPtr c = precomp_de(inst);
    if (!c || !c->name) {
        xsltTransformError(ctxt, 0, inst, "Internal error in xsltParseStylesheetVariable(): The XSLT 'variable' instruction was not compiled.\n");
        return;
    }
    if (procura_local(ctxt, c->name, c->ns)) {
        int base = ctxt->varsBase;
        (void)base;
        xsltTransformError(ctxt, 0, inst, "XSLT-variable: Redefinition of variable '%s'.\n", c->name);
    }
    xsltStackElemPtr e = constroi_var(ctxt, c, inst);
    if (e && xsltLocalVariablePush(ctxt, e, xslt13_exec_de(ctxt)->nivel) < 0) elem_livre(e);
}
void xsltParseStylesheetParam(xsltTransformContextPtr ctxt, xmlNodePtr cur) {
    if (!ctxt || !cur) return;
    xsltStylePreCompPtr c = precomp_de(cur);
    if (!c || !c->name) {
        xsltTransformError(ctxt, 0, cur, "Internal error in xsltParseStylesheetParam(): The XSLT 'param' declaration was not compiled correctly.\n");
        return;
    }
    if (procura_local(ctxt, c->name, c->ns)) return;
    xsltStackElemPtr e = constroi_var(ctxt, c, cur);
    if (e && xsltLocalVariablePush(ctxt, e, xslt13_exec_de(ctxt)->nivel) < 0) elem_livre(e);
}
xsltStackElemPtr xsltParseStylesheetCallerParam(xsltTransformContextPtr ctxt, xmlNodePtr inst) {
    if (!ctxt || !inst) return 0;
    xsltStylePreCompPtr c = precomp_de(inst);
    if (!c || !c->name) {
        xsltTransformError(ctxt, 0, inst, "Internal error in xsltParseStylesheetCallerParam(): The XSLT 'with-param' instruction was not compiled.\n");
        return 0;
    }
    return constroi_var(ctxt, c, inst);
}

/* globais */
static xmlXPathObjectPtr avalia_global(xsltTransformContextPtr ctxt, xsltStackElemPtr e) {
    if (e->computed) return e->value;
    if (e->flags & XSLT13_VAR_EM_AVALIACAO) {
        xsltTransformError(ctxt, 0, e->tree, "Recursive definition of %s\n", e->name);
        return 0;
    }
    e->flags |= XSLT13_VAR_EM_AVALIACAO;
    xmlNodePtr vno = ctxt->node, vins = ctxt->insert;
    xmlDocPtr vout = ctxt->output;
    int vsize = ctxt->xpathCtxt->contextSize, vpos = ctxt->xpathCtxt->proximityPosition;
    int vbase = ctxt->varsBase;
    xsltTemplatePtr vtempl = ctxt->templ;
    ctxt->varsBase = ctxt->varsNr;
    ctxt->node = ctxt->initialContextNode ? ctxt->initialContextNode : (xmlNodePtr)ctxt->document->doc;
    ctxt->xpathCtxt->contextSize = 1;
    ctxt->xpathCtxt->proximityPosition = 1;
    ctxt->templ = 0;
    xslt13_exec *ex = xslt13_exec_de(ctxt);
    const char *vmsg = ex->global_msg;
    ex->global_msg = " var/param being computed";
    e->value = valor_var(ctxt, e, e->comp);
    ex->global_msg = vmsg;
    ctxt->templ = vtempl;
    ctxt->varsBase = vbase;
    ctxt->node = vno;
    ctxt->insert = vins;
    ctxt->output = vout;
    ctxt->xpathCtxt->contextSize = vsize;
    ctxt->xpathCtxt->proximityPosition = vpos;
    e->flags &= ~XSLT13_VAR_EM_AVALIACAO;
    e->computed = 1;
    return e->value;
}
static void global_livre(void *p, const xmlChar *n) { (void)n; elem_livre(p); }
void xsltFreeGlobalVariables(xsltTransformContextPtr ctxt) {
    if (!ctxt || !ctxt->globalVars) return;
    L.HashFree(ctxt->globalVars, global_livre);
    ctxt->globalVars = 0;
}
static void avalia_um(void *payload, void *data, const xmlChar *name) {
    (void)name;
    avalia_global(data, payload);
}
int xsltEvalGlobalVariables(xsltTransformContextPtr ctxt) {
    if (!ctxt || !ctxt->document) return -1;
    if (!ctxt->globalVars) ctxt->globalVars = L.HashCreate(20);
    if (!ctxt->globalVars) return -1;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        for (xsltStackElemPtr e = s->variables; e; e = e->next) {
            if (L.HashLookup2(ctxt->globalVars, e->name, e->nameURI)) continue;
            xsltStackElemPtr d = nova_var(ctxt, e->comp, e->tree);
            if (!d) continue;
            if (L.HashAddEntry2(ctxt->globalVars, e->name, e->nameURI, d) < 0) elem_livre(d);
        }
    /* avalia na ordem de declaração */
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        for (xsltStackElemPtr e = s->variables; e; e = e->next) {
            xsltStackElemPtr d = L.HashLookup2(ctxt->globalVars, e->name, e->nameURI);
            if (d && !d->computed) avalia_global(ctxt, d);
        }
    L.HashScan(ctxt->globalVars, avalia_um, ctxt);
    return ctxt->state == XSLT_STATE_OK ? 0 : -1;
}
static int parametro_usuario(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *value, int eval) {
    if (!ctxt || !name || !value) return 0;
    const xmlChar *href = 0, *nc = name;
    if (name[0] == '{') {
        const char *f = strchr((const char *)name, '}');
        if (!f) {
            xsltTransformError(ctxt, 0, 0, "user param : malformed parameter name : %s\n", name);
            return -1;
        }
        xmlChar *h = xml13_strndup((const char *)name + 1, (size_t)(f - (const char *)name - 1));
        href = xslt13_dict(ctxt->style, h);
        xml13_free(h);
        nc = (const xmlChar *)f + 1;
    }
    nc = xslt13_dict(ctxt->style, nc);
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        for (xsltStackElemPtr e = s->variables; e; e = e->next)
            if (e->comp && e->comp->type == XSLT_FUNC_VARIABLE && xslt13_streq(e->name, nc) && xslt13_streq(e->nameURI, href))
                return 0;
    xmlXPathObjectPtr r = 0;
    if (eval) {
        xmlXPathCompExprPtr c = L.XPCompile(value);
        if (c) {
            int vs = ctxt->xpathCtxt->contextSize, vp = ctxt->xpathCtxt->proximityPosition;
            ctxt->xpathCtxt->contextSize = 1;
            ctxt->xpathCtxt->proximityPosition = 1;
            r = L.XPCompiledEval(c, ctxt->xpathCtxt);
            ctxt->xpathCtxt->contextSize = vs;
            ctxt->xpathCtxt->proximityPosition = vp;
            L.XPFreeCompExpr(c);
        }
        if (!r) {
            xsltTransformError(ctxt, 0, 0, "Evaluating user parameter %s failed\n", name);
            ctxt->state = XSLT_STATE_STOPPED;
            return -1;
        }
    }
    if (!ctxt->globalVars) ctxt->globalVars = L.HashCreate(20);
    xsltStackElemPtr e = nova_var(ctxt, 0, 0);
    if (!e) { if (r) L.XPFreeObject(r); return -1; }
    e->name = nc;
    e->nameURI = href;
    e->select = xslt13_dict(ctxt->style, value);
    e->computed = 1;
    e->value = r ? r : L.XPNewString(value);
    if (!ctxt->globalVars || L.HashAddEntry2(ctxt->globalVars, nc, href, e) != 0) {
        elem_livre(e);
        xsltTransformError(ctxt, 0, 0, "Global parameter %s already defined\n", nc);
    }
    return 0;
}
int xsltEvalOneUserParam(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *value) {
    return parametro_usuario(ctxt, name, value, 1);
}
int xsltQuoteOneUserParam(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *value) {
    return parametro_usuario(ctxt, name, value, 0);
}
static int parametros(xsltTransformContextPtr ctxt, const char **params, int eval) {
    if (!ctxt) return -1;
    if (!params) return 0;
    for (int i = 0; params[i]; i += 2) {
        if (!params[i + 1]) break;
        if (parametro_usuario(ctxt, (const xmlChar *)params[i], (const xmlChar *)params[i + 1], eval)) return -1;
    }
    return 0;
}
int xsltEvalUserParams(xsltTransformContextPtr ctxt, const char **params) { return parametros(ctxt, params, 1); }
int xsltQuoteUserParams(xsltTransformContextPtr ctxt, const char **params) { return parametros(ctxt, params, 0); }

xmlXPathObjectPtr xsltVariableLookup(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *ns_uri) {
    if (!ctxt || !name) return 0;
    xsltStackElemPtr e = procura_local(ctxt, name, ns_uri);
    if (!e && ctxt->globalVars) {
        e = L.HashLookup2(ctxt->globalVars, name, ns_uri);
        if (e && !e->computed) avalia_global(ctxt, e);
        if (e && !e->computed) return 0;
    }
    if (!e) return 0;
    if (!e->computed) { e->value = valor_var(ctxt, e, e->comp); e->computed = 1; }
    return e->value ? L.XPObjectCopy(e->value) : 0;
}
xmlXPathObjectPtr xsltXPathVariableLookup(void *ctxt, const xmlChar *name, const xmlChar *ns_uri) {
    xsltTransformContextPtr tc = ctxt;
    if (!tc || !name) return 0;
    xmlXPathObjectPtr r = xsltVariableLookup(tc, name, ns_uri);
    if (!r) {
        if (ns_uri) xsltTransformError(tc, 0, tc->inst, "Variable '{%s}%s' has not been declared.\n", ns_uri, name);
        else xsltTransformError(tc, 0, tc->inst, "Variable '%s' has not been declared.\n", name);
    }
    return r;
}
xmlXPathFunction xsltXPathFunctionLookup(void *vctxt, const xmlChar *name, const xmlChar *ns_uri) {
    xmlXPathContextPtr c = vctxt;
    if (!c || !name || !ns_uri) return 0;
    xmlXPathFunction f = c->funcHash ? (xmlXPathFunction)L.HashLookup2(c->funcHash, name, ns_uri) : 0;
    if (!f) f = xsltExtModuleFunctionLookup(name, ns_uri);
    return f;
}

/* ================================================================ espaços do fonte */
int xsltFindElemSpaceHandling(xsltTransformContextPtr ctxt, xmlNodePtr node) {
    if (!ctxt || !node || node->type != XML_ELEMENT_NODE) return 0;
    const xmlChar *h = node->ns ? node->ns->href : 0;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s)) {
        if (s->stripSpaces) {
            const char *v = L.HashLookup2(s->stripSpaces, node->name, h);
            if (!v) v = L.HashLookup2(s->stripSpaces, (const xmlChar *)"*", h);
            if (v) return v[0] == 's';
        }
        if (s->stripAll == 1) return 1;
        if (s->stripAll == -1) return 0;
    }
    return 0;
}
int xsltNeedElemSpaceHandling(xsltTransformContextPtr ctxt) {
    if (!ctxt) return 0;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        if (s->stripSpaces || s->stripAll) return 1;
    return 0;
}
static void tira_espacos(xsltTransformContextPtr ctxt, xmlNodePtr cur) {
    while (cur) {
        xmlNodePtr prox = cur->next;
        if (cur->type == XML_TEXT_NODE && xslt13_whitespace(cur->content) && cur->parent &&
            cur->parent->type == XML_ELEMENT_NODE && xsltFindElemSpaceHandling(ctxt, cur->parent)) {
            L.UnlinkNode(cur);
            L.FreeNode(cur);
        } else if (cur->type == XML_ELEMENT_NODE) tira_espacos(ctxt, cur->children);
        cur = prox;
    }
}
void xsltApplyStripSpaces(xsltTransformContextPtr ctxt, xmlNodePtr node) {
    if (!ctxt || !node) return;
    if (node->type == XML_ELEMENT_NODE) tira_espacos(ctxt, node->children);
    else tira_espacos(ctxt, node);
}

/* ================================================================ construtor de sequência */
static void elemento_literal(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xslt13_lre *l);
static void extensao(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst);
static int aplica_fallbacks(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst) {
    int achou = 0;
    for (xmlNodePtr c = inst->children; c; c = c->next)
        if (xslt13_eh_xsl(c, "fallback")) { achou = 1; xslt13_seq(ctxt, node, c->children); }
    return achou;
}
static void fallback(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst) {
    int achou = 0;
    for (xmlNodePtr c = inst->children; c; c = c->next)
        if (xslt13_eh_xsl(c, "fallback")) { achou = 1; xslt13_seq(ctxt, node, c->children); }
    if (!achou && !eh_xslt_ns(inst->ns))
        xsltTransformError(ctxt, 0, inst, "xsltApplySequenceConstructor: failed to find extension %s\n", inst->name);
    else if (!achou)
        xsltTransformError(ctxt, 0, inst, "xsltApplySequenceConstructor: unknown XSLT element %s\n", inst->name);
}
void xslt13_seq(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr list) {
    if (!ctxt || !list) return;
    xslt13_exec *ex = xslt13_exec_de(ctxt);
    ex->nivel++;
    int base = ctxt->varsNr;
    xmlNodePtr velho = ctxt->inst;
    for (xmlNodePtr cur = list; cur && !PARADO(ctxt); cur = cur->next) {
        ctxt->inst = cur;
        if (ctxt->debugStatus) xslHandleDebugger(cur, node, ctxt->templ, ctxt);
        switch (cur->type) {
        case XML_TEXT_NODE:
        case XML_CDATA_SECTION_NODE:
            if (ctxt->insert) texto_no(ctxt, ctxt->insert, cur);
            break;
        case XML_ELEMENT_NODE:
            if (eh_xslt_ns(cur->ns)) {
                const char *n = (const char *)cur->name;
                if (!strcmp(n, "variable")) xsltParseStylesheetVariable(ctxt, cur);
                else if (!strcmp(n, "param")) xsltParseStylesheetParam(ctxt, cur);
                else if (!strcmp(n, "message")) xsltMessage(ctxt, node, cur);
                else if (!strcmp(n, "fallback") || !strcmp(n, "sort") || !strcmp(n, "with-param") ||
                         !strcmp(n, "when") || !strcmp(n, "otherwise")) {
                } else {
                    xsltElemPreCompPtr c = cur->psvi;
                    if (c && (void *)c != (void *)xsltExtMarker && c->func) c->func(ctxt, node, cur, c);
                    else if (!aplica_fallbacks(ctxt, node, cur))
                        xsltGenericError(xsltGenericErrorContext, "xsltApplySequenceConstructor: %s was not compiled\n", cur->name);
                }
            } else {
                xsltElemPreCompPtr c = cur->psvi;
                if (c && (void *)c != (void *)xsltExtMarker && c->type == 0)
                    elemento_literal(ctxt, node, cur, (xslt13_lre *)c);
                else extensao(ctxt, node, cur);
            }
            break;
        default:
            break;
        }
    }
    ctxt->inst = velho;
    xsltLocalVariablePop(ctxt, base, -2);
    ex->nivel--;
}
static void extensao(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst) {
    xsltElemPreCompPtr c = inst->psvi;
    if (c && (void *)c != (void *)xsltExtMarker && c->func) {
        c->func(ctxt, node, inst, c);
        return;
    }
    xsltTransformFunction f = inst->ns ? xsltExtElementLookup(ctxt, inst->name, inst->ns->href) : 0;
    if (f) f(ctxt, node, inst, 0);
    else fallback(ctxt, node, inst);
}
static int tem_filhos_nao_attr(xmlNodePtr el) { return el && el->children; }
static void elemento_literal(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xslt13_lre *l) {
    if (!ctxt->insert) return;
    xmlNodePtr c = L.NewDocNode(ctxt->output, 0, inst->name, 0);
    if (!c) return;
    xmlNodePtr r = L.AddChild(ctxt->insert, c);
    if (!r) return;
    for (int i = 0; i < l->nns; i++) {
        xmlNsPtr ns = l->ns[i];
        int sem = 0;
        xmlNsPtr a = xslt13_alias(ctxt->style, ns->href, &sem);
        if (sem) continue;
        ns_se_preciso(c, a ? a->href : ns->href, ns->prefix);
    }
    if (inst->ns) {
        c->ns = xsltGetNamespace(ctxt, inst, inst->ns, c);
        if (!c->ns) xsltGetSpecialNamespace(ctxt, inst, 0, 0, c);
    } else {
        int sem = 0;
        xmlNsPtr a = xslt13_alias(ctxt->style, (const xmlChar *)"", &sem);
        if (a) c->ns = xsltGetSpecialNamespace(ctxt, inst, a->href, a->prefix, c);
        else xsltGetSpecialNamespace(ctxt, inst, 0, 0, c);
    }
    xmlNodePtr vins = ctxt->insert;
    ctxt->insert = c;
    if (l->usar_conjuntos) xsltApplyAttributeSet(ctxt, node, inst, l->usar_conjuntos);
    xsltAttrListTemplateProcess(ctxt, c, inst->properties);
    xslt13_seq(ctxt, node, inst->children);
    ctxt->insert = vins;
    (void)tem_filhos_nao_attr;
}
xmlAttrPtr xsltAttrTemplateProcess(xsltTransformContextPtr ctxt, xmlNodePtr target, xmlAttrPtr attr) {
    if (!ctxt || !attr || !target || target->type != XML_ELEMENT_NODE) return 0;
    if (attr->type != XML_ATTRIBUTE_NODE) return 0;
    if (eh_xslt_ns(attr->ns)) return 0;
    xmlChar *v;
    if (attr->psvi) v = xsltEvalAVT(ctxt, attr->psvi, attr->parent);
    else {
        xmlChar *lit = L.NodeListGetString(attr->doc, attr->children, 1);
        if (lit && strchr((const char *)lit, '{')) {
            v = xsltAttrTemplateValueProcessNode(ctxt, lit, attr->parent);
            xml13_free(lit);
        } else v = lit;
    }
    xmlNsPtr ns = 0;
    if (attr->ns) {
        ns = xsltGetNamespace(ctxt, attr->parent, attr->ns, target);
    }
    xmlAttrPtr r = L.SetNsProp(target, ns, attr->name, v ? v : (const xmlChar *)"");
    xml13_free(v);
    return r;
}
xmlAttrPtr xsltAttrListTemplateProcess(xsltTransformContextPtr ctxt, xmlNodePtr target, xmlAttrPtr cur) {
    if (!ctxt || !target || target->type != XML_ELEMENT_NODE) return 0;
    xmlAttrPtr ret = 0;
    for (; cur; cur = cur->next) {
        if (eh_xslt_ns(cur->ns)) continue;
        xmlAttrPtr r = xsltAttrTemplateProcess(ctxt, target, cur);
        if (!ret) ret = r;
        if (PARADO(ctxt)) break;
    }
    return ret;
}

/* conjuntos de atributos: a lista resolvida segue o libxslt (atributos próprios, depois os conjuntos de
   use-attribute-sets e por fim os de mesmo nome dos imports, sem repetir o mesmo xsl:attribute) */
typedef struct { xmlNodePtr *v; int n, cap; } lista_attrs;
static void lista_add(lista_attrs *l, xmlNodePtr a) {
    for (int i = 0; i < l->n; i++) if (l->v[i] == a) return;
    if (l->n >= l->cap) {
        l->cap = l->cap ? l->cap * 2 : 8;
        l->v = xml13_realloc_seguro(l->v, (size_t)l->cap * sizeof *l->v);
        if (!l->v) { l->n = l->cap = 0; return; }
    }
    l->v[l->n++] = a;
}
static void resolve_cheio(xsltTransformContextPtr ctxt, xsltStylesheetPtr onde, xslt13_aset *a, const xmlChar *nome,
                          const xmlChar *uri, lista_attrs *l, int prof);
static void resolve_usos(xsltTransformContextPtr ctxt, xslt13_aset *a, lista_attrs *l, int prof) {
    for (int k = 0; k < a->nusos; k++) {
        xmlChar *v = xslt13_attr(a->usos[k], "use-attribute-sets");
        char *p = (char *)v;
        while (p && *p) {
            while (espaco(*p)) p++;
            char *ini = p;
            while (*p && !espaco(*p)) p++;
            if (p == ini) break;
            char sv = *p;
            *p = 0;
            const xmlChar *u = 0;
            xmlChar *loc = xslt13_qname(ctxt->style, a->usos[k], (const xmlChar *)ini, &u);
            const xmlChar *dl = loc ? xslt13_dict(ctxt->style, loc) : 0;
            for (xsltStylesheetPtr s = ctxt->style; s && dl; s = xsltNextImport(s)) {
                xslt13_aset *o = xslt13_conjunto(s, dl, u);
                if (o) { resolve_cheio(ctxt, s, o, dl, u, l, prof + 1); break; }
            }
            xml13_free(loc);
            *p = sv;
        }
        xml13_free(v);
    }
}
static void resolve_cheio(xsltTransformContextPtr ctxt, xsltStylesheetPtr onde, xslt13_aset *a, const xmlChar *nome,
                          const xmlChar *uri, lista_attrs *l, int prof) {
    if (prof > 100 || a->visitando) return;
    a->visitando = 1;
    for (int k = 0; k < a->n; k++) lista_add(l, a->attrs[k]);
    resolve_usos(ctxt, a, l, prof);
    for (xsltStylesheetPtr s = xsltNextImport(onde); s; s = xsltNextImport(s)) {
        xslt13_aset *o = xslt13_conjunto(s, nome, uri);
        if (!o || o->visitando) continue;
        o->visitando = 1;
        for (int k = 0; k < o->n; k++) lista_add(l, o->attrs[k]);
        resolve_usos(ctxt, o, l, prof);
        o->visitando = 0;
    }
    a->visitando = 0;
}
void xsltApplyAttributeSet(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, const xmlChar *attributes) {
    if (!ctxt || !attributes) return;
    xmlChar *v = xml13_strdup((const char *)attributes);
    char *p = (char *)v;
    xmlNodePtr vinst = ctxt->inst;
    while (p && *p && !PARADO(ctxt)) {
        while (espaco(*p)) p++;
        char *ini = p;
        while (*p && !espaco(*p)) p++;
        if (p == ini) break;
        char sv = *p;
        *p = 0;
        const xmlChar *u = 0;
        xmlChar *loc = xslt13_qname(ctxt->style, inst, (const xmlChar *)ini, &u);
        const xmlChar *dl = loc ? xslt13_dict(ctxt->style, loc) : 0;
        for (xsltStylesheetPtr s = ctxt->style; s && dl; s = xsltNextImport(s)) {
            xslt13_aset *a = xslt13_conjunto(s, dl, u);
            if (!a) continue;
            lista_attrs l = {0};
            resolve_cheio(ctxt, s, a, dl, u, &l, 0);
            for (int k = 0; k < l.n && !PARADO(ctxt); k++) {
                ctxt->inst = l.v[k];
                xsltAttribute(ctxt, node, l.v[k], l.v[k]->psvi);
            }
            xml13_free(l.v);
            break;
        }
        xml13_free(loc);
        *p = sv;
    }
    ctxt->inst = vinst;
    xml13_free(v);
}

/* ================================================================ templates */
static void processa_filhos(xsltTransformContextPtr ctxt, xmlNodePtr node, xsltStackElemPtr params);
static void aplica_template(xsltTransformContextPtr ctxt, xmlNodePtr node, xsltTemplatePtr t, xsltStackElemPtr params) {
    if (!t || PARADO(ctxt)) return;
    if (ctxt->depth >= ctxt->maxTemplateDepth && ctxt->maxTemplateDepth > 0) {
        xsltTransformError(ctxt, 0, ctxt->inst,
                           "xsltApplySequenceConstructor: A potential infinite template recursion was detected.\n"
                           "You can adjust xsltMaxDepth (--maxdepth) in order to raise the maximum number of nested template calls and variables/params (currently set to %d).\n",
                           ctxt->maxTemplateDepth);
        xsltDebug(ctxt, node, t->content, 0);
        ctxt->state = XSLT_STATE_STOPPED;
        return;
    }
    ctxt->depth++;
    if (ctxt->templNr >= ctxt->templMax) {
        int m = ctxt->templMax ? ctxt->templMax * 2 : 10;
        xsltTemplatePtr *tt = xml13_realloc_seguro(ctxt->templTab, (size_t)m * sizeof *tt);
        if (!tt) { ctxt->depth--; return; }
        ctxt->templTab = tt;
        ctxt->templMax = m;
    }
    ctxt->templTab[ctxt->templNr++] = t;
    xsltTemplatePtr vtempl = ctxt->templ, vregra = ctxt->currentTemplateRule;
    ctxt->templ = t;
    if (t->match) ctxt->currentTemplateRule = t;
    int vbase = ctxt->varsBase, base = ctxt->varsNr;
    ctxt->varsBase = base;
    long ini = ctxt->profile ? xsltTimestamp() : 0;
    xmlNodePtr cur = t->content;
    xmlNodePtr vno = ctxt->node;
    ctxt->node = node;
    for (; cur && xslt13_eh_xsl(cur, "param") && !PARADO(ctxt); cur = cur->next) {
        xsltStylePreCompPtr c = precomp_de(cur);
        if (!c || !c->name) continue;
        xsltStackElemPtr dado = 0;
        for (xsltStackElemPtr p = params; p; p = p->next)
            if (xslt13_streq(p->name, c->name) && xslt13_streq(p->nameURI, c->ns)) { dado = p; break; }
        if (dado) xsltLocalVariablePush(ctxt, dado, -1);
        else {
            xmlNodePtr vi = ctxt->inst;
            ctxt->inst = cur;
            xsltStackElemPtr e = constroi_var(ctxt, c, cur);
            ctxt->inst = vi;
            if (e && xsltLocalVariablePush(ctxt, e, xslt13_exec_de(ctxt)->nivel) < 0) elem_livre(e);
        }
    }
    xslt13_seq(ctxt, node, cur);
    xsltLocalVariablePop(ctxt, base, -2);
    ctxt->node = vno;
    ctxt->varsBase = vbase;
    if (ctxt->profile) {
        long d = xsltTimestamp() - ini;
        t->time += (unsigned long)(d > 0 ? d : 0);
        t->nbCalls++;
    }
    ctxt->templNr--;
    ctxt->templ = vtempl;
    ctxt->currentTemplateRule = vregra;
    ctxt->depth--;
}
void xsltApplyOneTemplate(xsltTransformContextPtr ctxt, xmlNodePtr contextNode, xmlNodePtr list, xsltTemplatePtr templ,
                          xsltStackElemPtr params) {
    (void)templ;
    if (!ctxt || !list || PARADO(ctxt)) return;
    if (params) {
        int vnr = ctxt->varsNr;
        for (; params; params = params->next) xsltLocalVariablePush(ctxt, params, -1);
        xslt13_seq(ctxt, contextNode, list);
        xsltLocalVariablePop(ctxt, vnr, -2);
    } else xslt13_seq(ctxt, contextNode, list);
}
static void regra_embutida(xsltTransformContextPtr ctxt, xmlNodePtr node, xsltStackElemPtr params) {
    switch (node->type) {
    case XML_DOCUMENT_NODE:
    case XML_HTML_DOCUMENT_NODE:
    case XML_ELEMENT_NODE:
        processa_filhos(ctxt, node, params);
        break;
    case XML_TEXT_NODE:
    case XML_CDATA_SECTION_NODE:
        if (ctxt->insert) texto_no(ctxt, ctxt->insert, node);
        break;
    case XML_ATTRIBUTE_NODE: {
        xmlAttrPtr a = (xmlAttrPtr)node;
        if (a->children && ctxt->insert) {
            xmlChar *v = L.NodeListGetString(a->doc, a->children, 1);
            if (v) xsltCopyTextString(ctxt, ctxt->insert, v, 0);
            xml13_free(v);
        }
        break;
    }
    default:
        break;
    }
}
static int filho_util(xmlNodePtr c) {
    return c->type == XML_ELEMENT_NODE || c->type == XML_TEXT_NODE || c->type == XML_CDATA_SECTION_NODE ||
           c->type == XML_COMMENT_NODE || c->type == XML_PI_NODE;
}
static void processa_filhos(xsltTransformContextPtr ctxt, xmlNodePtr node, xsltStackElemPtr params) {
    int n = 0;
    for (xmlNodePtr c = node->children; c; c = c->next) if (filho_util(c)) n++;
    if (!n) return;
    xmlXPathContextPtr xp = ctxt->xpathCtxt;
    int vs = xp->contextSize, vp = xp->proximityPosition;
    xmlNodePtr vno = ctxt->node;
    int i = 0;
    for (xmlNodePtr c = node->children; c && !PARADO(ctxt); c = c->next) {
        if (!filho_util(c)) continue;
        xp->contextSize = n;
        xp->proximityPosition = ++i;
        ctxt->node = c;
        xsltProcessOneNode(ctxt, c, params);
    }
    xp->contextSize = vs;
    xp->proximityPosition = vp;
    ctxt->node = vno;
}
void xsltProcessOneNode(xsltTransformContextPtr ctxt, xmlNodePtr contextNode, xsltStackElemPtr withParams) {
    if (!ctxt || !contextNode || PARADO(ctxt)) return;
    xsltTemplatePtr t = xsltGetTemplate(ctxt, contextNode, 0);
    if (PARADO(ctxt)) return;
    xmlNodePtr vno = ctxt->node;
    ctxt->node = contextNode;
    if (!t) regra_embutida(ctxt, contextNode, withParams);
    else aplica_template(ctxt, contextNode, t, withParams);
    ctxt->node = vno;
}

/* xsl:sort à frente de um for-each/apply-templates */
static int junta_sorts(xmlNodePtr inst, xmlNodePtr *sorts, int max) {
    int n = 0;
    for (xmlNodePtr c = inst->children; c; c = c->next)
        if (xslt13_eh_xsl(c, "sort") && n < max) sorts[n++] = c;
    return n;
}
static xsltStackElemPtr junta_params(xsltTransformContextPtr ctxt, xmlNodePtr inst) {
    xsltStackElemPtr lista = 0, *ult = &lista;
    for (xmlNodePtr c = inst->children; c && !PARADO(ctxt); c = c->next)
        if (xslt13_eh_xsl(c, "with-param")) {
            xmlNodePtr vi = ctxt->inst;
            ctxt->inst = c;
            xsltStackElemPtr e = xsltParseStylesheetCallerParam(ctxt, c);
            ctxt->inst = vi;
            if (e) { *ult = e; ult = &e->next; }
        }
    return lista;
}
static void percorre(xsltTransformContextPtr ctxt, xmlNodePtr inst, xmlNodeSetPtr lista, xmlNodePtr corpo,
                     xsltStackElemPtr params, int aplica) {
    xmlNodePtr sorts[16];
    int ns = junta_sorts(inst, sorts, 16);
    xmlNodeSetPtr vlista = ctxt->nodeList;
    ctxt->nodeList = lista;
    if (ns && lista && lista->nodeNr > 1) xsltDoSortFunction(ctxt, sorts, ns);
    xmlXPathContextPtr xp = ctxt->xpathCtxt;
    int vs = xp->contextSize, vp = xp->proximityPosition;
    xmlNodePtr vno = ctxt->node;
    xsltTemplatePtr vregra = ctxt->currentTemplateRule;
    if (!aplica) ctxt->currentTemplateRule = 0;
    int n = lista ? lista->nodeNr : 0;
    for (int i = 0; i < n && !PARADO(ctxt); i++) {
        xmlNodePtr no = lista->nodeTab[i];
        ctxt->node = no;
        xp->contextSize = n;
        xp->proximityPosition = i + 1;
        if (aplica) xsltProcessOneNode(ctxt, no, params);
        else xslt13_seq(ctxt, no, corpo);
    }
    ctxt->currentTemplateRule = vregra;
    xp->contextSize = vs;
    xp->proximityPosition = vp;
    ctxt->node = vno;
    ctxt->nodeList = vlista;
}

/* ================================================================ instruções */
#define PRECOMP(nome)                                                                                                   \
    xsltStylePreCompPtr c = (xsltStylePreCompPtr)(comp ? comp : (inst ? inst->psvi : 0));                              \
    if (!ctxt || !inst || PARADO(ctxt)) return;                                                                         \
    if (!c || (void *)c == (void *)xsltExtMarker) {                                                                     \
        xsltTransformError(ctxt, 0, inst, "Internal error in " nome "(): The XSLT instruction was not compiled.\n");   \
        return;                                                                                                        \
    }

void xsltApplyTemplates(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltApplyTemplates")
    xmlNodeSetPtr lista = 0;
    xmlXPathObjectPtr r = 0;
    if (c->comp) {
        r = xslt13_avalia(ctxt, c->comp, node, c->nsList, c->nsNr);
        if (!r) return;
        if (r->type != XPATH_NODESET && r->type != XPATH_XSLT_TREE) {
            xsltTransformError(ctxt, 0, inst, "xsltApplyTemplates: The 'select' expression did not evaluate to a node set.\n");
            L.XPFreeObject(r);
            return;
        }
        lista = L.XPNodeSetMerge(0, r->nodesetval);
        L.XPFreeObject(r);
    } else {
        lista = L.XPNodeSetCreate(0);
        if (node && node->type != XML_ATTRIBUTE_NODE)
            for (xmlNodePtr f = node->children; f && lista; f = f->next)
                if (filho_util(f)) L.XPNodeSetAdd(lista, f);
    }
    if (!lista) return;
    xsltStackElemPtr params = junta_params(ctxt, inst);
    const xmlChar *vmodo = ctxt->mode, *vmuri = ctxt->modeURI;
    ctxt->mode = c->mode;
    ctxt->modeURI = c->modeURI;
    percorre(ctxt, inst, lista, 0, params, 1);
    ctxt->mode = vmodo;
    ctxt->modeURI = vmuri;
    xsltFreeStackElemList(params);
    L.XPFreeNodeSet(lista);
}
void xsltApplyImports(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)comp;
    if (!ctxt || !inst || PARADO(ctxt)) return;
    xsltTemplatePtr regra = ctxt->currentTemplateRule;
    if (!regra) {
        xsltTransformError(ctxt, 0, inst, "It is an error to call 'apply-imports' when there's no current template rule.\n");
        return;
    }
    xsltTemplatePtr t = xsltGetTemplate(ctxt, node, regra->style);
    if (t) aplica_template(ctxt, node, t, 0);
    else regra_embutida(ctxt, node, 0);
}
void xsltCallTemplate(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltCallTemplate")
    if (!c->templ) c->templ = xsltFindTemplate(ctxt, c->name, c->ns);
    if (!c->templ) {
        if (c->ns) xsltTransformError(ctxt, 0, inst, "The called template '{%s}%s' was not found.\n", c->ns, c->name);
        else xsltTransformError(ctxt, 0, inst, "The called template '%s' was not found.\n", c->name);
        return;
    }
    xsltStackElemPtr params = junta_params(ctxt, inst);
    aplica_template(ctxt, node, c->templ, params);
    xsltFreeStackElemList(params);
}
void xsltForEach(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltForEach")
    if (!c->comp) return;
    xmlXPathObjectPtr r = xslt13_avalia(ctxt, c->comp, node, c->nsList, c->nsNr);
    if (!r) return;
    if (r->type != XPATH_NODESET && r->type != XPATH_XSLT_TREE) {
        xsltTransformError(ctxt, 0, inst, "The 'select' expression does not evaluate to a node set.\n");
        L.XPFreeObject(r);
        return;
    }
    xmlNodeSetPtr lista = L.XPNodeSetMerge(0, r->nodesetval);
    L.XPFreeObject(r);
    xmlNodePtr corpo = inst->children;
    while (corpo && (xslt13_eh_xsl(corpo, "sort") || corpo->type != XML_ELEMENT_NODE) &&
           !(corpo->type == XML_TEXT_NODE || corpo->type == XML_CDATA_SECTION_NODE))
        corpo = corpo->next;
    if (lista) {
        percorre(ctxt, inst, lista, corpo, 0, 0);
        L.XPFreeNodeSet(lista);
    }
}
void xsltIf(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltIf")
    if (!c->comp) return;
    xmlXPathObjectPtr r = xslt13_avalia(ctxt, c->comp, node, c->nsList, c->nsNr);
    if (!r) return;
    int v = L.XPCastToBoolean(r);
    L.XPFreeObject(r);
    if (v) xslt13_seq(ctxt, node, inst->children);
}
void xsltChoose(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)comp;
    if (!ctxt || !inst || PARADO(ctxt)) return;
    for (xmlNodePtr w = inst->children; w && !PARADO(ctxt); w = w->next) {
        if (w->type != XML_ELEMENT_NODE) continue;
        if (xslt13_eh_xsl(w, "when")) {
            xsltStylePreCompPtr c = precomp_de(w);
            if (!c || !c->comp) {
                xsltTransformError(ctxt, 0, w, "Internal error in xsltChoose(): The XSLT 'when' instruction was not compiled.\n");
                return;
            }
            ctxt->inst = w;
            xmlXPathObjectPtr r = xslt13_avalia(ctxt, c->comp, node, c->nsList, c->nsNr);
            if (!r) return;
            int v = L.XPCastToBoolean(r);
            L.XPFreeObject(r);
            if (v) { xslt13_seq(ctxt, node, w->children); return; }
        } else if (xslt13_eh_xsl(w, "otherwise")) {
            xslt13_seq(ctxt, node, w->children);
            return;
        } else {
            xsltTransformError(ctxt, 0, inst, "xsl:choose: xsl:when or xsl:otherwise expected\n");
            return;
        }
    }
}
void xsltValueOf(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltValueOf")
    if (!c->comp) {
        xsltTransformError(ctxt, 0, inst, "Internal error in xsltValueOf(): The XSLT 'value-of' instruction was not compiled.\n");
        return;
    }
    xmlXPathObjectPtr r = xslt13_avalia(ctxt, c->comp, node, c->nsList, c->nsNr);
    if (!r) return;
    xmlChar *s = L.XPCastToString(r);
    L.XPFreeObject(r);
    if (s && *s && ctxt->insert) xsltCopyTextString(ctxt, ctxt->insert, s, c->noescape);
    xml13_free(s);
}
void xsltCopyOf(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltCopyOf")
    if (!c->comp) return;
    xmlXPathObjectPtr r = xslt13_avalia(ctxt, c->comp, node, c->nsList, c->nsNr);
    if (!r) return;
    if (!ctxt->insert) { L.XPFreeObject(r); return; }
    if (r->type == XPATH_NODESET || r->type == XPATH_XSLT_TREE) {
        xmlNodeSetPtr s = r->nodesetval;
        for (int i = 0; s && i < s->nodeNr && !PARADO(ctxt); i++) {
            xmlNodePtr n = s->nodeTab[i];
            if (n->type == XML_DOCUMENT_NODE || n->type == XML_HTML_DOCUMENT_NODE) {
                for (xmlNodePtr f = n->children; f; f = f->next)
                    if (f->type != XML_DTD_NODE) xslt13_copia(ctxt, f, ctxt->insert, 0, 1);
            } else xslt13_copia(ctxt, n, ctxt->insert, 0, 1);
        }
    } else {
        xmlChar *v = L.XPCastToString(r);
        if (v) xsltCopyTextString(ctxt, ctxt->insert, v, 0);
        xml13_free(v);
    }
    L.XPFreeObject(r);
}
void xsltText(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)node;
    if (!ctxt || !inst || !ctxt->insert || PARADO(ctxt)) return;
    xsltStylePreCompPtr c = (xsltStylePreCompPtr)(comp ? comp : inst->psvi);
    int noesc = c && (void *)c != (void *)xsltExtMarker ? c->noescape : 0;
    for (xmlNodePtr t = inst->children; t; t = t->next) {
        if (t->type != XML_TEXT_NODE && t->type != XML_CDATA_SECTION_NODE) {
            xsltTransformError(ctxt, 0, inst, "xsl:text content problem\n");
            break;
        }
        xsltCopyTextString(ctxt, ctxt->insert, t->content, noesc);
    }
}
static int qname_ok(const xmlChar *s) {
    if (!s || !*s || *s == ':') return 0;
    int dp = 0;
    for (const xmlChar *p = s; *p; p++) {
        if (espaco(*p) || *p == '{' || *p == '}' || *p == '/' || *p == '"' || *p == '\'' || *p == '<' || *p == '>' ||
            *p == '=' || *p == '&')
            return 0;
        if (*p == ':') { if (dp || !p[1]) return 0; dp = 1; }
    }
    if ((*s >= '0' && *s <= '9') || *s == '-' || *s == '.') return 0;
    return 1;
}
static void separa_qname(const xmlChar *q, xmlChar **pre, xmlChar **loc) {
    const char *d = strchr((const char *)q, ':');
    if (d) {
        *pre = xml13_strndup((const char *)q, (size_t)(d - (const char *)q));
        *loc = xml13_strdup(d + 1);
    } else {
        *pre = 0;
        *loc = xml13_strdup((const char *)q);
    }
}
void xsltElement(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltElement")
    if (!ctxt->insert) return;
    xmlChar *nome = c->name ? xml13_strdup((const char *)c->name)
                            : xsltEvalAttrValueTemplate(ctxt, inst, (const xmlChar *)"name", XSLT_NAMESPACE);
    if (!nome) {
        xsltTransformError(ctxt, 0, inst, "xsl:element: The attribute 'name' is missing.\n");
        return;
    }
    if (!qname_ok(nome)) {
        xsltTransformError(ctxt, 0, inst, "xsl:element: The effective name '%s' is not a valid QName.\n", nome);
        xml13_free(nome);
        return;
    }
    xmlChar *pre = 0, *loc = 0;
    separa_qname(nome, &pre, &loc);
    xmlChar *nsn = 0;
    int tem_ns = c->has_ns;
    if (tem_ns) nsn = c->ns ? xml13_strdup((const char *)c->ns)
                            : xsltEvalAttrValueTemplate(ctxt, inst, (const xmlChar *)"namespace", XSLT_NAMESPACE);
    else {
        xmlNsPtr ns = L.SearchNs(inst->doc, inst, pre);
        if (!ns && pre) {
            xsltTransformError(ctxt, 0, inst,
                               "xsl:element: The QName '%s:%s' has no namespace binding in scope in the stylesheet; this is an error, since the namespace was not specified by the instruction itself.\n",
                               pre, loc);
            xml13_free(nome); xml13_free(pre); xml13_free(loc);
            return;
        }
        if (ns) nsn = xml13_strdup((const char *)ns->href);
    }
    if (nsn && !*nsn) { xml13_free(nsn); nsn = 0; xml13_free(pre); pre = 0; }
    xmlNodePtr el = L.NewDocNode(ctxt->output, 0, loc, 0);
    if (el && L.AddChild(ctxt->insert, el)) {
        if (nsn) {
            if (xslt13_streq(nsn, XSLT_NAMESPACE) && !pre) pre = xml13_strdup("xsl");
            el->ns = xsltGetSpecialNamespace(ctxt, inst, nsn, pre, el);
        } else xsltGetSpecialNamespace(ctxt, inst, 0, 0, el);
        xmlNodePtr vins = ctxt->insert;
        ctxt->insert = el;
        if (c->use) xsltApplyAttributeSet(ctxt, node, inst, c->use);
        xslt13_seq(ctxt, node, inst->children);
        ctxt->insert = vins;
    }
    xml13_free(nome); xml13_free(pre); xml13_free(loc); xml13_free(nsn);
}
void xsltAttribute(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltAttribute")
    xmlNodePtr alvo = ctxt->insert;
    if (!alvo || alvo->type != XML_ELEMENT_NODE) return;
    if (alvo->children) {
        xsltTransformError(ctxt, 0, inst,
                           "xsl:attribute: Cannot add attributes to an element if children have been already added to the element.\n");
        return;
    }
    xmlChar *nome = c->name ? xml13_strdup((const char *)c->name)
                            : xsltEvalAttrValueTemplate(ctxt, inst, (const xmlChar *)"name", XSLT_NAMESPACE);
    if (!nome) {
        xsltTransformError(ctxt, 0, inst, "xsl:attribute: The attribute 'name' is missing.\n");
        return;
    }
    if (!qname_ok(nome)) {
        xsltTransformError(ctxt, 0, inst, "xsl:attribute: The effective name '%s' is not a valid QName.\n", nome);
        xml13_free(nome);
        return;
    }
    if (!strcmp((const char *)nome, "xmlns")) {
        xsltTransformError(ctxt, 0, inst, "xsl:attribute: The effective name 'xmlns' is not allowed.\n");
        xml13_free(nome);
        return;
    }
    xmlChar *pre = 0, *loc = 0;
    separa_qname(nome, &pre, &loc);
    if (pre && !strcmp((const char *)pre, "xmlns")) {
        xsltTransformError(ctxt, 0, inst, "xsl:attribute: The effective name '%s' is not allowed.\n", nome);
        xml13_free(nome); xml13_free(pre); xml13_free(loc);
        return;
    }
    xmlChar *nsn = 0;
    if (c->has_ns) nsn = c->ns ? xml13_strdup((const char *)c->ns)
                               : xsltEvalAttrValueTemplate(ctxt, inst, (const xmlChar *)"namespace", XSLT_NAMESPACE);
    else if (pre) {
        xmlNsPtr ns = L.SearchNs(inst->doc, inst, pre);
        if (!ns) {
            xsltTransformError(ctxt, 0, inst,
                               "xsl:attribute: The QName '%s:%s' has no namespace binding in scope in the stylesheet; this is an error, since the namespace was not specified by the instruction itself.\n",
                               pre, loc);
            xml13_free(nome); xml13_free(pre); xml13_free(loc);
            return;
        }
        nsn = xml13_strdup((const char *)ns->href);
    }
    xmlNsPtr ns = 0;
    if (nsn && *nsn) {
        if (!pre) pre = xml13_strdup("ns_1");
        if (!strcmp((const char *)nsn, (const char *)XML_XML_NAMESPACE)) { xml13_free(pre); pre = xml13_strdup("xml"); }
        ns = xsltGetSpecialNamespace(ctxt, inst, nsn, pre, alvo);
    }
    xmlChar *v = xsltEvalTemplateString(ctxt, node, inst);
    L.SetNsProp(alvo, ns, loc, v ? v : (const xmlChar *)"");
    xml13_free(v);
    xml13_free(nome); xml13_free(pre); xml13_free(loc); xml13_free(nsn);
}
xmlChar *xsltEvalTemplateString(xsltTransformContextPtr ctxt, xmlNodePtr contextNode, xmlNodePtr inst) {
    if (!ctxt || !contextNode || !inst || !inst->children) return 0;
    xmlNodePtr tmp = L.NewDocNode(ctxt->output, 0, (const xmlChar *)"fake", 0);
    if (!tmp) return 0;
    xmlNodePtr vins = ctxt->insert;
    ctxt->insert = tmp;
    xslt13_seq(ctxt, contextNode, inst->children);
    ctxt->insert = vins;
    xmlChar *r = L.NodeGetContent(tmp);
    L.FreeNode(tmp);
    return r;
}
void xsltComment(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)comp;
    if (!ctxt || !inst || PARADO(ctxt)) return;
    xmlChar *v = xsltEvalTemplateString(ctxt, node, inst);
    if (v) {
        size_t n = strlen((const char *)v);
        if (strstr((const char *)v, "--") || (n && v[n - 1] == '-'))
            xsltTransformError(ctxt, 0, inst, "xsl:comment : '--' or ending '-' not allowed in comment\n");
    }
    xmlNodePtr c = L.NewDocComment(ctxt->output, v ? v : (const xmlChar *)"");
    adiciona(ctxt, c);
    xml13_free(v);
}
void xsltProcessingInstruction(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    PRECOMP("xsltProcessingInstruction")
    xmlChar *nome = c->name ? xml13_strdup((const char *)c->name)
                            : xsltEvalAttrValueTemplate(ctxt, inst, (const xmlChar *)"name", XSLT_NAMESPACE);
    if (!nome) {
        xsltTransformError(ctxt, 0, inst, "xsl:processing-instruction : name is missing\n");
        return;
    }
    if (!qname_ok(nome) || strchr((const char *)nome, ':')) {
        xsltTransformError(ctxt, 0, inst, "xsl:processing-instruction : invalid name '%s'\n", nome);
        xml13_free(nome);
        return;
    }
    xmlChar *v = xsltEvalTemplateString(ctxt, node, inst);
    if (v && strstr((const char *)v, "?>")) {
        xsltTransformError(ctxt, 0, inst, "xsl:processing-instruction: '?>' not allowed within PI content\n");
        xml13_free(v);
        xml13_free(nome);
        return;
    }
    adiciona(ctxt, L.NewDocPI(ctxt->output, nome, v));
    xml13_free(v);
    xml13_free(nome);
}
void xsltCopy(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    xsltStylePreCompPtr c = (xsltStylePreCompPtr)(comp ? comp : (inst ? inst->psvi : 0));
    if (!ctxt || !inst || !node || PARADO(ctxt) || !ctxt->insert) return;
    switch (node->type) {
    case XML_DOCUMENT_NODE:
    case XML_HTML_DOCUMENT_NODE:
        xslt13_seq(ctxt, node, inst->children);
        break;
    case XML_ELEMENT_NODE: {
        xmlNodePtr cp = xslt13_copia(ctxt, node, ctxt->insert, 1, 0);
        if (!cp) break;
        xmlNodePtr vins = ctxt->insert;
        ctxt->insert = cp;
        if (c && (void *)c != (void *)xsltExtMarker && c->use) xsltApplyAttributeSet(ctxt, node, inst, c->use);
        xslt13_seq(ctxt, node, inst->children);
        ctxt->insert = vins;
        break;
    }
    default:
        xslt13_copia(ctxt, node, ctxt->insert, 1, 0);
        break;
    }
}
void xsltSort(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)node;
    if (!comp) {
        xsltTransformError(ctxt, 0, inst, "xsl:sort : compilation failed\n");
        return;
    }
    xsltTransformError(ctxt, 0, inst, "xsl:sort : improper use this should not be reached\n");
}
void xsltMessage(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst) {
    if (!ctxt || !inst) return;
    xmlGenericErrorFunc err = xsltGenericError;
    void *ectx = xsltGenericErrorContext;
    if (ctxt->error) { err = ctxt->error; ectx = ctxt->errctx; }
    int termina = 0;
    xmlChar *t = xsltGetNsProp(inst, (const xmlChar *)"terminate", XSLT_NAMESPACE);
    if (t) {
        if (!strcmp((const char *)t, "yes")) termina = 1;
        else if (strcmp((const char *)t, "no"))
            xsltTransformError(ctxt, 0, inst, "xsl:message : terminate expecting 'yes' or 'no'\n");
        xml13_free(t);
    }
    xmlChar *m = xsltEvalTemplateString(ctxt, node, inst);
    if (m) {
        size_t n = strlen((const char *)m);
        err(ectx, "%s", (const char *)m);
        if (n && m[n - 1] != '\n') err(ectx, "\n");
        xml13_free(m);
    }
    if (termina) ctxt->state = XSLT_STATE_STOPPED;
}

/* ================================================================ xsl:document / exsl:document */
void xsltDocumentElem(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    xsltStylePreCompPtr c = (xsltStylePreCompPtr)comp;
    if (!ctxt || !inst || PARADO(ctxt)) return;
    if (!c || (void *)c == (void *)xsltExtMarker) {
        xsltTransformError(ctxt, 0, inst, "xsltDocumentElem: Invalid precomputed data\n");
        return;
    }
    xmlChar *arquivo = 0;
    if (c->filename) arquivo = xml13_strdup((const char *)c->filename);
    else if (c->comp) {
        xmlXPathObjectPtr r = xslt13_avalia(ctxt, c->comp, node, c->nsList, c->nsNr);
        if (r) { arquivo = L.XPCastToString(r); L.XPFreeObject(r); }
    } else {
        arquivo = xsltEvalAttrValueTemplate(ctxt, inst, (const xmlChar *)"href", 0);
        if (!arquivo) arquivo = xsltEvalAttrValueTemplate(ctxt, inst, (const xmlChar *)"file", 0);
    }
    if (!arquivo) {
        xsltTransformError(ctxt, 0, inst, "xsltDocumentElem: href/URI-Reference not found\n");
        return;
    }
    xmlChar *url = L.BuildURI(arquivo, (const xmlChar *)ctxt->outputFile);
    if (!url) url = xml13_strdup((const char *)arquivo);
    xml13_free(arquivo);
    if (ctxt->sec && !xsltCheckWrite(ctxt->sec, ctxt, url)) {
        xsltTransformError(ctxt, 0, inst, "xsltDocumentElem: write rights for %s denied\n", url);
        xml13_free(url);
        return;
    }
    xsltStylesheetPtr st = xsltNewStylesheet();
    if (!st) { xml13_free(url); return; }
    xslt13_saida_props(st, inst);
    /* propriedades que faltam vêm do xsl:output principal */
    if (!st->method && ctxt->style->method) st->method = xml13_strdup((const char *)ctxt->style->method);
    if (!st->encoding && ctxt->style->encoding) st->encoding = xml13_strdup((const char *)ctxt->style->encoding);
    if (st->indent == -1) st->indent = ctxt->style->indent;
    if (st->omitXmlDeclaration == -1) st->omitXmlDeclaration = ctxt->style->omitXmlDeclaration;
    xmlDocPtr res;
    if (st->method && !strcmp((const char *)st->method, "html"))
        res = L.htmlNewDocNoDtD(st->doctypeSystem, st->doctypePublic);
    else res = L.NewDoc(st->version ? st->version : (const xmlChar *)"1.0");
    if (!res) { xsltFreeStylesheet(st); xml13_free(url); return; }
    if (st->encoding) res->encoding = xml13_strdup((const char *)st->encoding);
    xmlDocPtr vout = ctxt->output;
    xmlNodePtr vins = ctxt->insert;
    ctxt->output = res;
    ctxt->insert = (xmlNodePtr)res;
    xslt13_seq(ctxt, node, inst->children);
    ctxt->output = vout;
    ctxt->insert = vins;
    xmlNodePtr raiz = L.DocGetRootElement(res);
    if (raiz && res->type != XML_HTML_DOCUMENT_NODE && (st->doctypePublic || st->doctypeSystem))
        L.CreateIntSubset(res, raiz->name, st->doctypePublic, st->doctypeSystem);
    if (xsltSaveResultToFilename((const char *)url, res, st, 0) < 0)
        xsltTransformError(ctxt, 0, inst, "xsltDocumentElem: unable to save to %s\n", url);
    L.FreeDoc(res);
    xsltFreeStylesheet(st);
    xml13_free(url);
}

/* ================================================================ contexto */
static xsltSortFunc g_ordena;
static unsigned long g_trace_ctx = (unsigned long)-1;
void xsltSetSortFunc(xsltSortFunc handler) { g_ordena = handler; }
void xsltSetCtxtSortFunc(xsltTransformContextPtr ctxt, xsltSortFunc handler) {
    if (ctxt) ctxt->sortfunc = handler ? handler : (g_ordena ? g_ordena : xsltDefaultSortFunction);
}
void xsltDoSortFunction(xsltTransformContextPtr ctxt, xmlNodePtr *sorts, int nbsorts) {
    if (!ctxt) return;
    if (ctxt->sortfunc) ctxt->sortfunc(ctxt, sorts, nbsorts);
    else if (g_ordena) g_ordena(ctxt, sorts, nbsorts);
    else xsltDefaultSortFunction(ctxt, sorts, nbsorts);
}
static void elem_debug(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    xsltDebug(ctxt, node, inst, comp);
}
static void var_elem(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)node; (void)comp;
    xsltParseStylesheetVariable(ctxt, inst);
}
static void param_elem(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)node; (void)comp;
    xsltParseStylesheetParam(ctxt, inst);
}
static void msg_elem(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr comp) {
    (void)comp;
    xsltMessage(ctxt, node, inst);
}
void xsltRegisterAllElement(xsltTransformContextPtr ctxt) {
    static const struct { const char *n; xsltTransformFunction f; } t[] = {
        {"apply-templates", xsltApplyTemplates}, {"apply-imports", xsltApplyImports},
        {"call-template", xsltCallTemplate}, {"element", xsltElement}, {"attribute", xsltAttribute},
        {"text", xsltText}, {"processing-instruction", xsltProcessingInstruction}, {"comment", xsltComment},
        {"copy", xsltCopy}, {"value-of", xsltValueOf}, {"number", xsltNumber}, {"for-each", xsltForEach},
        {"if", xsltIf}, {"choose", xsltChoose}, {"sort", xsltSort}, {"copy-of", xsltCopyOf}, {"message", msg_elem},
        {"variable", var_elem}, {"param", param_elem}, {"with-param", elem_debug}, {"decimal-format", elem_debug},
        {"when", elem_debug}, {"otherwise", elem_debug}, {"fallback", elem_debug},
    };
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++)
        xsltRegisterExtElement(ctxt, (const xmlChar *)t[i].n, XSLT_NAMESPACE, t[i].f);
}
int xsltAllocateExtraCtxt(xsltTransformContextPtr ctxt) {
    if (!ctxt) return -1;
    if (ctxt->extrasNr >= ctxt->extrasMax) {
        int m = ctxt->extrasMax ? ctxt->extrasMax * 2 : 20;
        xsltRuntimeExtraPtr e = xml13_realloc_seguro(ctxt->extras, (size_t)m * sizeof *e);
        if (!e) return -1;
        memset(e + ctxt->extrasMax, 0, (size_t)(m - ctxt->extrasMax) * sizeof *e);
        ctxt->extras = e;
        ctxt->extrasMax = m;
    }
    return ctxt->extrasNr++;
}
xsltTransformContextPtr xsltNewTransformContext(xsltStylesheetPtr style, xmlDocPtr doc) {
    xsltInitGlobals();
    xsltTransformContextPtr c = xml13_malloc(sizeof *c);
    if (!c) { xsltTransformError(0, 0, (xmlNodePtr)doc, "xsltNewTransformContext : malloc failed\n"); return 0; }
    memset(c, 0, sizeof *c);
    xslt13_exec *ex = xml13_malloc(sizeof *ex);
    if (!ex) { xml13_free(c); return 0; }
    memset(ex, 0, sizeof *ex);
    c->cache = (xsltTransformCachePtr)ex;
    c->templMax = 10;
    c->templTab = xml13_malloc(10 * sizeof *c->templTab);
    c->varsMax = 10;
    c->varsTab = xml13_malloc(10 * sizeof *c->varsTab);
    c->style = style;
    c->dict = L.DictCreate();
    c->xpathCtxt = L.XPNewContext(doc);
    if (!c->templTab || !c->varsTab || !c->xpathCtxt) {
        xsltTransformError(0, 0, (xmlNodePtr)doc, "xsltNewTransformContext : xmlXPathNewContext failed\n");
        xsltFreeTransformContext(c);
        return 0;
    }
    c->xpathCtxt->extra = c;
    c->xpathCtxt->contextSize = 1;
    c->xpathCtxt->proximityPosition = 1;
    L.XPRegisterVariableLookup(c->xpathCtxt, xsltXPathVariableLookup, c);
    L.XPRegisterFuncLookup(c->xpathCtxt, xsltXPathFunctionLookup, c->xpathCtxt);
    xsltRegisterAllFunctions(c->xpathCtxt);
    c->maxTemplateDepth = xsltMaxDepth;
    c->maxTemplateVars = xsltMaxVars;
    if (style && style->extrasNr > 0) {
        c->extrasMax = style->extrasNr + 100;
        c->extras = xml13_malloc((size_t)c->extrasMax * sizeof *c->extras);
        if (c->extras) memset(c->extras, 0, (size_t)c->extrasMax * sizeof *c->extras);
        c->extrasNr = style->extrasNr;
    }
    if (doc) {
        xsltDocumentPtr d = xsltNewDocument(c, doc);
        if (d) d->main = 1;
        c->document = d;
    }
    c->sec = xsltGetDefaultSecurityPrefs();
    c->debugStatus = xsltGetDebuggerStatus();
    c->traceCode = &g_trace_ctx;
    c->parserOptions = XSLT_PARSE_OPTIONS;
    c->xinclude = xsltGetXIncludeDefault();
    c->sortfunc = g_ordena ? g_ordena : xsltDefaultSortFunction;
    c->initialContextDoc = doc;
    c->initialContextNode = (xmlNodePtr)doc;
    xsltRegisterAllElement(c);
    return c;
}
static void livra_id(void *p, const xmlChar *n) { (void)p; (void)n; }
void xsltFreeTransformContext(xsltTransformContextPtr ctxt) {
    if (!ctxt) return;
    xsltShutdownCtxtExts(ctxt);
    xsltLocalVariablePop(ctxt, 0, -2);
    if (ctxt->xpathCtxt) {
        ctxt->xpathCtxt->nsHash = 0;
        L.XPFreeContext(ctxt->xpathCtxt);
    }
    xml13_free(ctxt->templTab);
    xml13_free(ctxt->varsTab);
    xml13_free(ctxt->profTab);
    for (int i = 0; ctxt->extras && i < ctxt->extrasNr; i++)
        if (ctxt->extras[i].deallocate && ctxt->extras[i].info) ctxt->extras[i].deallocate(ctxt->extras[i].info);
    xml13_free(ctxt->extras);
    xsltFreeGlobalVariables(ctxt);
    xsltFreeDocuments(ctxt);
    xsltFreeCtxtExts(ctxt);
    xsltFreeRVTs(ctxt);
    xslt13_exec *ex = xslt13_exec_de(ctxt);
    if (ex) {
        if (ex->ids) L.HashFree(ex->ids, livra_id);
        xml13_free(ex);
    }
    if (ctxt->dict) L.DictFree(ctxt->dict);
    memset(ctxt, 0, sizeof *ctxt);
    xml13_free(ctxt);
}

/* ================================================================ entrada */
static const xmlChar *imp_str(xsltStylesheetPtr s, size_t off) {
    for (; s; s = xsltNextImport(s)) {
        const xmlChar *v = *(const xmlChar **)((char *)s + off);
        if (v) return v;
    }
    return 0;
}
#define IMP(s, campo) imp_str((s), offsetof(xsltStylesheet, campo))
static xmlDocPtr aplica(xsltStylesheetPtr style, xmlDocPtr doc, const char **params, const char *output, FILE *profile,
                        xsltTransformContextPtr user) {
    if (!style || !doc) return 0;
    xsltTransformContextPtr ctxt = user ? user : xsltNewTransformContext(style, doc);
    if (!ctxt) return 0;
    ctxt->initialContextDoc = doc;
    ctxt->initialContextNode = (xmlNodePtr)doc;
    if (profile) ctxt->profile = 1;
    ctxt->outputFile = output;
    const xmlChar *method = IMP(style, method), *dpub = IMP(style, doctypePublic), *dsys = IMP(style, doctypeSystem),
                  *versao = IMP(style, version), *enc = IMP(style, encoding);
    xmlDocPtr res = 0;
    if (method && !IMP(style, methodURI) && !strcmp((const char *)method, "html")) {
        ctxt->type = XSLT_OUTPUT_HTML;
        res = L.htmlNewDocNoDtD(dsys, dpub);
    } else if (method && !IMP(style, methodURI) && !strcmp((const char *)method, "text")) {
        ctxt->type = XSLT_OUTPUT_TEXT;
        res = L.NewDoc(versao);
    } else {
        ctxt->type = XSLT_OUTPUT_XML;
        res = L.NewDoc(versao);
    }
    if (!res) goto erro;
    res->charset = 1;
    if (enc) res->encoding = xml13_strdup((const char *)enc);
    xsltInitCtxtExts(ctxt);
    L.XPOrderDocElems(doc);
    if (xsltNeedElemSpaceHandling(ctxt)) xsltApplyStripSpaces(ctxt, L.DocGetRootElement(doc));
    ctxt->node = (xmlNodePtr)doc;
    ctxt->output = res;
    ctxt->insert = (xmlNodePtr)res;
    if (!ctxt->globalVars) ctxt->globalVars = L.HashCreate(20);
    if (params && xsltEvalUserParams(ctxt, params) != 0) {
        xsltTransformError(ctxt, 0, 0, "Evaluation of user-provided params failed\n");
        goto erro;
    }
    if (xsltEvalGlobalVariables(ctxt) != 0) goto erro;
    ctxt->node = (xmlNodePtr)doc;
    ctxt->output = res;
    ctxt->insert = (xmlNodePtr)res;
    ctxt->varsBase = ctxt->varsNr;
    ctxt->xpathCtxt->contextSize = 1;
    ctxt->xpathCtxt->proximityPosition = 1;
    xsltProcessOneNode(ctxt, ctxt->node, 0);
    xsltLocalVariablePop(ctxt, 0, -2);
    xsltShutdownCtxtExts(ctxt);
    xsltCleanupTemplates(style);
    if (ctxt->state == XSLT_STATE_ERROR || ctxt->state == XSLT_STATE_STOPPED) goto erro;
    xmlNodePtr raiz = L.DocGetRootElement(res);
    if (raiz) {
        if (!method && !raiz->ns && !strcasecmp((const char *)raiz->name, "html")) {
            xmlNodePtr t = res->children;
            while (t && t != raiz) {
                if (t->type == XML_ELEMENT_NODE) break;
                if (t->type == XML_TEXT_NODE && !xslt13_whitespace(t->content)) break;
                t = t->next;
            }
            if (t == raiz) {
                ctxt->type = XSLT_OUTPUT_HTML;
                res->type = XML_HTML_DOCUMENT_NODE;
                if (dpub || dsys) res->intSubset = L.CreateIntSubset(res, (const xmlChar *)"html", dpub, dsys);
            }
        }
        if (ctxt->type == XSLT_OUTPUT_XML && (dpub || dsys)) {
            xmlChar *nome = 0;
            if (raiz->ns && raiz->ns->prefix) {
                nome = xslt13_strcat(xml13_strdup((const char *)raiz->ns->prefix), (const xmlChar *)":");
                nome = xslt13_strcat(nome, raiz->name);
            }
            res->intSubset = L.CreateIntSubset(res, nome ? nome : raiz->name, dpub, dsys);
            xml13_free(nome);
        }
    }
    if (profile) xsltSaveProfiling(ctxt, profile);
    if (ctxt->state != XSLT_STATE_OK) goto erro;
    if (output) {
        int r = xsltCheckWrite(ctxt->sec, ctxt, (const xmlChar *)output);
        if (r == 0) xsltTransformError(ctxt, 0, 0, "xsltApplyStylesheet: forbidden to save to %s\n", output);
        else if (r < 0) xsltTransformError(ctxt, 0, 0, "xsltApplyStylesheet: saving to %s may not be possible\n", output);
    }
    if (!user) xsltFreeTransformContext(ctxt);
    return res;
erro:
    if (res) L.FreeDoc(res);
    xsltCleanupTemplates(style);
    if (!user) xsltFreeTransformContext(ctxt);
    return 0;
}
xmlDocPtr xsltApplyStylesheet(xsltStylesheetPtr style, xmlDocPtr doc, const char **params) {
    return aplica(style, doc, params, 0, 0, 0);
}
xmlDocPtr xsltApplyStylesheetUser(xsltStylesheetPtr style, xmlDocPtr doc, const char **params, const char *output,
                                  FILE *profile, xsltTransformContextPtr userCtxt) {
    return aplica(style, doc, params, output, profile, userCtxt);
}
xmlDocPtr xsltProfileStylesheet(xsltStylesheetPtr style, xmlDocPtr doc, const char **params, FILE *output) {
    return aplica(style, doc, params, 0, output, 0);
}
int xsltRunStylesheetUser(xsltStylesheetPtr style, xmlDocPtr doc, const char **params, const char *output,
                          xmlSAXHandlerPtr SAX, xmlOutputBufferPtr IObuf, FILE *profile, xsltTransformContextPtr userCtxt) {
    (void)SAX;
    if (!output && !IObuf) return -1;
    xmlDocPtr tmp = aplica(style, doc, params, output, profile, userCtxt);
    if (!tmp) {
        xsltTransformError(0, 0, (xmlNodePtr)doc, "xsltRunStylesheet : run failed\n");
        return -1;
    }
    int r;
    if (IObuf) r = xsltSaveResultTo(IObuf, tmp, style);
    else r = xsltSaveResultToFilename(output, tmp, style, 0);
    L.FreeDoc(tmp);
    return r;
}
int xsltRunStylesheet(xsltStylesheetPtr style, xmlDocPtr doc, const char **params, const char *output,
                      xmlSAXHandlerPtr SAX, xmlOutputBufferPtr IObuf) {
    return xsltRunStylesheetUser(style, doc, params, output, SAX, IObuf, 0, 0);
}
