/*
 * mOS libSystem — libxslt: funções XSLT do XPath (functions.h), chaves (keys.h), documentos da transformação
 * (documents.h), xsl:number e format-number (numbersInternals.h) e ordenação (xsl:sort).
 */
#include "xslt_onda13.h"

double fabs(double x);

static int espaco(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
#define ERRO_XP(c, e)                                                                                                   \
    do {                                                                                                                \
        L.XPErr((c), (e));                                                                                              \
        return;                                                                                                         \
    } while (0)

/* ================================================================ documentos */
xsltDocumentPtr xsltNewDocument(xsltTransformContextPtr ctxt, xmlDocPtr doc) {
    xsltDocumentPtr d = xml13_malloc(sizeof *d);
    if (!d) {
        xsltTransformError(ctxt, 0, (xmlNodePtr)doc, "xsltNewDocument : malloc failed\n");
        return 0;
    }
    memset(d, 0, sizeof *d);
    d->doc = doc;
    if (ctxt) {
        d->next = ctxt->docList;
        ctxt->docList = d;
    }
    return d;
}
static void livra_lista_docs(xsltDocumentPtr d) {
    while (d) {
        xsltDocumentPtr n = d->next;
        xsltFreeDocumentKeys(d);
        if (!d->main && d->doc) L.FreeDoc(d->doc);
        xml13_free(d);
        d = n;
    }
}
void xsltFreeDocuments(xsltTransformContextPtr ctxt) {
    if (!ctxt) return;
    livra_lista_docs(ctxt->docList);
    livra_lista_docs(ctxt->styleList);
    ctxt->docList = ctxt->styleList = 0;
    ctxt->document = 0;
}
xsltDocumentPtr xsltFindDocument(xsltTransformContextPtr ctxt, xmlDocPtr doc) {
    if (!ctxt || !doc) return 0;
    for (xsltDocumentPtr d = ctxt->docList; d; d = d->next)
        if (d->doc == doc) return d;
    return 0;
}
xsltDocumentPtr xsltLoadDocument(xsltTransformContextPtr ctxt, const xmlChar *URI) {
    if (!ctxt || !URI) return 0;
    if (ctxt->sec) {
        int r = xsltCheckRead(ctxt->sec, ctxt, URI);
        if (r <= 0) {
            if (r == 0) xsltTransformError(ctxt, 0, 0, "xsltLoadDocument: read rights for %s denied\n", URI);
            return 0;
        }
    }
    for (xsltDocumentPtr d = ctxt->docList; d; d = d->next)
        if (d->doc && xslt13_streq(d->doc->URL, URI)) return d;
    xmlDocPtr doc = xsltDocDefaultLoader(URI, ctxt->dict, ctxt->parserOptions, ctxt, XSLT_LOAD_DOCUMENT);
    if (!doc) return 0;
    if (ctxt->xinclude) L.XIncludeProcessFlags(doc, ctxt->parserOptions);
    if (xsltNeedElemSpaceHandling(ctxt)) xsltApplyStripSpaces(ctxt, L.DocGetRootElement(doc));
    if (ctxt->debugStatus == 0) L.XPOrderDocElems(doc);
    xsltDocumentPtr d = xsltNewDocument(ctxt, doc);
    if (!d) L.FreeDoc(doc);
    return d;
}

/* ================================================================ chaves */
static xmlXPathObjectPtr avalia_em(xsltTransformContextPtr ctxt, xmlXPathCompExprPtr comp, xmlNodePtr no,
                                   xmlNsPtr *ns, int nsNr, int pos, int tam) {
    xmlXPathContextPtr xp = ctxt->xpathCtxt;
    int vs = xp->contextSize, vp = xp->proximityPosition;
    xmlNodePtr vno = ctxt->node;
    xp->contextSize = tam;
    xp->proximityPosition = pos;
    ctxt->node = no;
    xmlXPathObjectPtr r = xslt13_avalia(ctxt, comp, no, ns, nsNr);
    ctxt->node = vno;
    xp->contextSize = vs;
    xp->proximityPosition = vp;
    return r;
}
static void tabela_add(xmlHashTablePtr h, const xmlChar *valor, xmlNodePtr n) {
    xmlNodeSetPtr s = L.HashLookup2(h, valor, 0);
    if (!s) {
        s = L.XPNodeSetCreate(0);
        if (!s) return;
        if (L.HashAddEntry2(h, valor, 0, s) < 0) {
            L.XPFreeNodeSet(s);
            return;
        }
    }
    L.XPNodeSetAdd(s, n);
}
static void livra_ns_set(void *p, const xmlChar *n) {
    (void)n;
    L.XPFreeNodeSet(p);
}
/* indexa uma xsl:key num documento; devolve a tabela (nova ou já existente) */
static int indexa(xsltTransformContextPtr ctxt, xmlDocPtr doc, xsltKeyDefPtr k, xmlHashTablePtr h) {
    if (!k->comp || !k->usecomp) return -1;
    xmlNodePtr velho_doc_no = ctxt->xpathCtxt->node;
    xmlXPathObjectPtr m = avalia_em(ctxt, k->comp, (xmlNodePtr)doc, k->nsList, k->nsNr, 1, 1);
    if (!m) return -1;
    int ret = 0;
    if (m->type == XPATH_NODESET && m->nodesetval) {
        xmlNodeSetPtr s = m->nodesetval;
        for (int i = 0; i < s->nodeNr && ctxt->state != XSLT_STATE_STOPPED; i++) {
            xmlNodePtr n = s->nodeTab[i];
            xmlXPathObjectPtr u = avalia_em(ctxt, k->usecomp, n, k->nsList, k->nsNr, i + 1, s->nodeNr);
            if (!u) { ret = -1; break; }
            if (u->type == XPATH_NODESET || u->type == XPATH_XSLT_TREE) {
                for (int j = 0; u->nodesetval && j < u->nodesetval->nodeNr; j++) {
                    xmlChar *v = L.XPCastNodeToString(u->nodesetval->nodeTab[j]);
                    if (v) tabela_add(h, v, n);
                    xml13_free(v);
                }
            } else {
                xmlChar *v = L.XPCastToString(u);
                if (v) tabela_add(h, v, n);
                xml13_free(v);
            }
            L.XPFreeObject(u);
        }
    }
    L.XPFreeObject(m);
    ctxt->xpathCtxt->node = velho_doc_no;
    return ret;
}
int xsltInitCtxtKey(xsltTransformContextPtr ctxt, xsltDocumentPtr idoc, xsltKeyDefPtr keyd) {
    if (!ctxt || !idoc || !keyd || !idoc->doc) return -1;
    xsltKeyTablePtr t;
    for (t = idoc->keys; t; t = t->next)
        if (xslt13_streq(t->name, keyd->name) && xslt13_streq(t->nameURI, keyd->nameURI)) break;
    if (!t) {
        t = xml13_malloc(sizeof *t);
        if (!t) return -1;
        memset(t, 0, sizeof *t);
        t->name = xml13_strdup((const char *)keyd->name);
        t->nameURI = keyd->nameURI ? xml13_strdup((const char *)keyd->nameURI) : 0;
        t->keys = L.HashCreate(16);
        t->next = idoc->keys;
        idoc->keys = t;
    }
    if (!t->keys) return -1;
    xsltDocumentPtr vdoc = ctxt->document;
    ctxt->document = idoc;
    ctxt->keyInitLevel++;
    int r = indexa(ctxt, idoc->doc, keyd, t->keys);
    ctxt->keyInitLevel--;
    ctxt->document = vdoc;
    return r;
}
void xsltInitCtxtKeys(xsltTransformContextPtr ctxt, xsltDocumentPtr idoc) {
    if (!ctxt || !idoc || idoc->nbKeysComputed) return;
    int n = 0;
    idoc->nbKeysComputed = -1;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        for (xsltKeyDefPtr k = s->keys; k; k = k->next) {
            xsltInitCtxtKey(ctxt, idoc, k);
            n++;
        }
    idoc->nbKeysComputed = n ? n : -1;
}
int xsltInitAllDocKeys(xsltTransformContextPtr ctxt) {
    if (!ctxt) return -1;
    if (ctxt->document && !ctxt->document->nbKeysComputed) xsltInitCtxtKeys(ctxt, ctxt->document);
    return 0;
}
static xsltKeyTablePtr tabela_de(xsltDocumentPtr d, const xmlChar *name, const xmlChar *uri) {
    for (xsltKeyTablePtr t = d ? d->keys : 0; t; t = t->next)
        if (xslt13_streq(t->name, name) && xslt13_streq(t->nameURI, uri)) return t;
    return 0;
}
xmlNodeSetPtr xsltGetKey(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *nameURI,
                         const xmlChar *value) {
    if (!ctxt || !name || !value || !ctxt->document) return 0;
    if (!ctxt->document->nbKeysComputed) xsltInitCtxtKeys(ctxt, ctxt->document);
    xsltKeyTablePtr t = tabela_de(ctxt->document, name, nameURI);
    if (!t || !t->keys) return 0;
    return L.HashLookup2(t->keys, value, 0);
}
/* chaves num documento fora da lista (árvore temporária): índice na hora, sem cache */
static xmlNodeSetPtr chave_avulsa(xsltTransformContextPtr ctxt, xmlDocPtr doc, const xmlChar *name, const xmlChar *uri,
                                  const xmlChar *value) {
    xmlHashTablePtr h = L.HashCreate(16);
    if (!h) return 0;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        for (xsltKeyDefPtr k = s->keys; k; k = k->next)
            if (xslt13_streq(k->name, name) && xslt13_streq(k->nameURI, uri)) indexa(ctxt, doc, k, h);
    xmlNodeSetPtr r = 0, s = L.HashLookup2(h, value, 0);
    if (s) r = L.XPNodeSetMerge(0, s);
    L.HashFree(h, livra_ns_set);
    return r;
}

/* ================================================================ apoio às funções */
static const xmlChar *ns_do_contexto(xmlXPathContextPtr c, const xmlChar *pre) {
    if (!pre) return 0;
    if (!strcmp((const char *)pre, "xml")) return XML_XML_NAMESPACE;
    for (int i = 0; c && i < c->nsNr; i++)
        if (c->namespaces[i] && xslt13_streq(c->namespaces[i]->prefix, pre)) return c->namespaces[i]->href;
    return 0;
}
/* QName do argumento: local alocado; *uri do contexto; -1 se o prefixo não estiver ligado */
static int qname_arg(xmlXPathParserContextPtr ctxt, const xmlChar *q, xmlChar **local, const xmlChar **uri) {
    *local = 0;
    *uri = 0;
    while (q && espaco(*q)) q++;
    const char *d = strchr((const char *)q, ':');
    if (!d) {
        *local = xml13_strdup((const char *)q);
        return 0;
    }
    xmlChar *pre = xml13_strndup((const char *)q, (size_t)(d - (const char *)q));
    *uri = ns_do_contexto(ctxt->context, pre);
    int r = *uri ? 0 : -1;
    if (r == 0) *local = xml13_strdup(d + 1);
    else *local = pre, pre = 0;
    xml13_free(pre);
    return r;
}

/* ================================================================ document() */
static void carrega_doc(xmlXPathParserContextPtr ctxt, const xmlChar *URI, xmlNodeSetPtr acum) {
    xsltTransformContextPtr tc = xsltXPathGetTransformContext(ctxt);
    if (!tc || !URI) return;
    xmlChar *u = xml13_strdup((const char *)URI), *frag = 0;
    char *h = strchr((char *)u, '#');
    if (h) {
        frag = xml13_strdup(h + 1);
        *h = 0;
    }
    xmlDocPtr doc = 0;
    if (!u[0] || (tc->style->doc && xslt13_streq(tc->style->doc->URL, u))) doc = tc->style->doc;
    else {
        xsltDocumentPtr d = xsltLoadDocument(tc, u);
        if (d) doc = d->doc;
    }
    if (doc) {
        if (!frag) L.XPNodeSetAdd(acum, (xmlNodePtr)doc);
        else {
            xmlXPathContextPtr xc = L.XPtrNewContext(doc, 0, 0);
            if (xc) {
                xmlXPathObjectPtr r = L.XPtrEval(frag, xc);
                if (r && r->type == XPATH_NODESET && r->nodesetval) {
                    for (int i = 0; i < r->nodesetval->nodeNr; i++) L.XPNodeSetAdd(acum, r->nodesetval->nodeTab[i]);
                } else if (!r) {
                    xsltTransformError(tc, 0, 0, "document() : XPointer evaluation failed\n");
                }
                if (r) L.XPFreeObject(r);
                L.XPFreeContext(xc);
            }
        }
    }
    xml13_free(frag);
    xml13_free(u);
}
void xsltDocumentFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    if (nargs < 1 || nargs > 2) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "document() : invalid number of args %d\n", nargs);
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    if (!ctxt->value) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "document() : invalid arg value\n");
        ctxt->error = XPATH_INVALID_TYPE;
        return;
    }
    xmlXPathObjectPtr obj2 = 0;
    if (nargs == 2) {
        if (ctxt->value->type != XPATH_NODESET) {
            xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "document() : invalid arg expecting a nodeset\n");
            ctxt->error = XPATH_INVALID_TYPE;
            return;
        }
        obj2 = L.valuePop(ctxt);
    }
    xmlXPathObjectPtr obj = L.valuePop(ctxt);
    xmlNodeSetPtr acum = L.XPNodeSetCreate(0);
    xsltTransformContextPtr tc = xsltXPathGetTransformContext(ctxt);
    if (obj->type == XPATH_NODESET || obj->type == XPATH_XSLT_TREE) {
        for (int i = 0; obj->nodesetval && i < obj->nodesetval->nodeNr; i++) {
            xmlNodePtr n = obj->nodesetval->nodeTab[i];
            xmlNodePtr alvo = (obj2 && obj2->nodesetval && obj2->nodesetval->nodeNr) ? obj2->nodesetval->nodeTab[0] : n;
            xmlChar *ref = L.XPCastNodeToString(n);
            xmlChar *base = L.NodeGetBase(alvo->doc, alvo);
            xmlChar *uri = L.BuildURI(ref, base);
            if (uri) carrega_doc(ctxt, uri, acum);
            else if (tc) xsltTransformError(tc, 0, 0, "document() : failed to build URI\n");
            xml13_free(uri); xml13_free(base); xml13_free(ref);
        }
    } else {
        xmlChar *ref = L.XPCastToString(obj);
        xmlNodePtr alvo;
        if (obj2 && obj2->nodesetval && obj2->nodesetval->nodeNr) alvo = obj2->nodesetval->nodeTab[0];
        else if (tc && tc->inst) alvo = tc->inst;
        else alvo = ctxt->context->node;
        xmlChar *base = alvo ? L.NodeGetBase(alvo->doc, alvo) : 0;
        xmlChar *uri = L.BuildURI(ref, base);
        if (uri) carrega_doc(ctxt, uri, acum);
        else if (tc) xsltTransformError(tc, 0, 0, "document() : failed to build URI\n");
        xml13_free(uri); xml13_free(base); xml13_free(ref);
    }
    L.XPFreeObject(obj);
    if (obj2) L.XPFreeObject(obj2);
    L.valuePush(ctxt, L.XPWrapNodeSet(acum));
}

/* ================================================================ key() */
void xsltKeyFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    if (nargs != 2) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "key() : expects two arguments\n");
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    xmlXPathObjectPtr obj2 = L.valuePop(ctxt);
    xmlChar *nome = L.XPPopString(ctxt);
    xsltTransformContextPtr tc = xsltXPathGetTransformContext(ctxt);
    if (!obj2 || !nome || ctxt->error || !tc) {
        if (obj2) L.XPFreeObject(obj2);
        xml13_free(nome);
        ctxt->error = XPATH_INVALID_TYPE;
        return;
    }
    xmlChar *local = 0;
    const xmlChar *uri = 0;
    if (qname_arg(ctxt, nome, &local, &uri) < 0) {
        xsltTransformError(tc, 0, tc->inst, "key() : prefix %s is not bound\n", local);
        xml13_free(local);
        xml13_free(nome);
        L.XPFreeObject(obj2);
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    xmlNodePtr cn = ctxt->context->node;
    xmlDocPtr doc = cn ? (cn->type == XML_DOCUMENT_NODE || cn->type == XML_HTML_DOCUMENT_NODE ? (xmlDocPtr)cn : cn->doc) : 0;
    xsltDocumentPtr idoc = doc ? xsltFindDocument(tc, doc) : 0;
    xmlNodeSetPtr res = L.XPNodeSetCreate(0);
    xmlChar **vals = 0;
    int nv = 0;
    if (obj2->type == XPATH_NODESET || obj2->type == XPATH_XSLT_TREE) {
        int n = obj2->nodesetval ? obj2->nodesetval->nodeNr : 0;
        vals = n ? xml13_malloc((size_t)n * sizeof *vals) : 0;
        for (int i = 0; vals && i < n; i++) vals[nv++] = L.XPCastNodeToString(obj2->nodesetval->nodeTab[i]);
    } else {
        vals = xml13_malloc(sizeof *vals);
        if (vals) vals[nv++] = L.XPCastToString(obj2);
    }
    const xmlChar *dl = xslt13_dict(tc->style, local);
    for (int i = 0; i < nv && res; i++) {
        if (!vals[i]) continue;
        if (idoc) {
            xsltDocumentPtr vd = tc->document;
            tc->document = idoc;
            xmlNodeSetPtr s = xsltGetKey(tc, dl, uri, vals[i]);
            tc->document = vd;
            if (s) res = L.XPNodeSetMerge(res, s);
        } else if (doc) {
            xmlNodeSetPtr s = chave_avulsa(tc, doc, dl, uri, vals[i]);
            if (s) {
                res = L.XPNodeSetMerge(res, s);
                L.XPFreeNodeSet(s);
            }
        }
    }
    for (int i = 0; i < nv; i++) xml13_free(vals[i]);
    xml13_free(vals);
    xml13_free(local);
    xml13_free(nome);
    L.XPFreeObject(obj2);
    if (res) L.XPNodeSetSort(res);
    L.valuePush(ctxt, L.XPWrapNodeSet(res));
}

/* ================================================================ outras funções */
void xsltUnparsedEntityURIFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    if (nargs != 1 || !ctxt->value) {
        xsltGenericError(xsltGenericErrorContext, "unparsed-entity-uri() : expects one string arg\n");
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    xmlChar *nome = L.XPPopString(ctxt);
    xmlEntityPtr e = nome ? L.GetDocEntity(ctxt->context->doc, nome) : 0;
    if (e && e->URI) L.valuePush(ctxt, L.XPNewString(e->URI));
    else L.valuePush(ctxt, L.XPNewString((const xmlChar *)""));
    xml13_free(nome);
}
void xsltFormatNumberFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    xsltTransformContextPtr tc = xsltXPathGetTransformContext(ctxt);
    if (!tc) return;
    if (nargs < 2 || nargs > 3) ERRO_XP(ctxt, XPATH_INVALID_ARITY);
    xmlChar *nome_fmt = nargs == 3 ? L.XPPopString(ctxt) : 0;
    xmlChar *formato = L.XPPopString(ctxt);
    double numero = L.XPPopNumber(ctxt);
    xsltDecimalFormatPtr f = tc->style->decimalFormat;
    if (nome_fmt) {
        xmlChar *local = 0;
        const xmlChar *uri = 0;
        if (qname_arg(ctxt, nome_fmt, &local, &uri) < 0) {
            xsltTransformError(tc, 0, 0, "format-number : could not get namespace for prefix in '%s'\n", nome_fmt);
            f = 0;
        } else {
            f = xsltDecimalFormatGetByQName(tc->style, uri, local);
            if (!f) xsltTransformError(tc, 0, 0, "format-number() : undeclared decimal format '%s'\n", nome_fmt);
        }
        xml13_free(local);
    }
    if (f && formato) {
        xmlChar *r = 0;
        if (xsltFormatNumberConversion(f, formato, numero, &r) == XPATH_EXPRESSION_OK)
            L.valuePush(ctxt, L.XPNewString(r ? r : (const xmlChar *)""));
        xml13_free(r);
    }
    xml13_free(formato);
    xml13_free(nome_fmt);
}
/* id estável por nó durante a transformação */
static unsigned long id_do_no(xsltTransformContextPtr tc, const void *p) {
    xslt13_exec *ex = xslt13_exec_de(tc);
    char chave[32];
    snprintf(chave, sizeof chave, "%p", p);
    if (!ex->ids) ex->ids = L.HashCreate(64);
    if (!ex->ids) return (unsigned long)(uintptr_t)p;
    void *v = L.HashLookup2(ex->ids, (const xmlChar *)chave, 0);
    if (v) return (unsigned long)(uintptr_t)v;
    unsigned long id = ++tc->currentId;
    L.HashAddEntry2(ex->ids, (const xmlChar *)chave, 0, (void *)(uintptr_t)id);
    return id;
}
void xsltGenerateIdFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    xsltTransformContextPtr tc = xsltXPathGetTransformContext(ctxt);
    xmlNodePtr cur = 0;
    if (nargs == 0) cur = ctxt->context->node;
    else if (nargs == 1) {
        if (!ctxt->value || (ctxt->value->type != XPATH_NODESET && ctxt->value->type != XPATH_XSLT_TREE)) {
            ctxt->error = XPATH_INVALID_TYPE;
            xsltTransformError(tc, 0, 0, "generate-id() : invalid arg expecting a node-set\n");
            return;
        }
        xmlXPathObjectPtr o = L.valuePop(ctxt);
        if (!o->nodesetval || !o->nodesetval->nodeNr) {
            L.XPFreeObject(o);
            L.valuePush(ctxt, L.XPNewString((const xmlChar *)""));
            return;
        }
        cur = o->nodesetval->nodeTab[0];
        for (int i = 1; i < o->nodesetval->nodeNr; i++)
            if (L.XPCmpNodes(cur, o->nodesetval->nodeTab[i]) == -1) cur = o->nodesetval->nodeTab[i];
        L.XPFreeObject(o);
    } else {
        xsltTransformError(tc, 0, 0, "generate-id() : invalid number of args %d\n", nargs);
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    if (!cur || !tc) {
        L.valuePush(ctxt, L.XPNewString((const xmlChar *)""));
        return;
    }
    char s[96];
    if (cur->type == XML_NAMESPACE_DECL) {
        xmlNsPtr ns = (xmlNsPtr)cur;
        unsigned long pai = id_do_no(tc, ns->next);
        int n = snprintf(s, sizeof s, "id%luns", pai);
        for (const xmlChar *p = ns->prefix; p && *p && n < (int)sizeof s - 3; p++) n += snprintf(s + n, sizeof s - (size_t)n, "%02x", *p);
    } else snprintf(s, sizeof s, "id%lu", id_do_no(tc, cur));
    L.valuePush(ctxt, L.XPNewString((const xmlChar *)s));
}
void xsltSystemPropertyFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    if (nargs != 1) ERRO_XP(ctxt, XPATH_INVALID_ARITY);
    if (!ctxt->value || ctxt->value->type != XPATH_STRING) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "system-property() : invalid arg expecting a string\n");
        ctxt->error = XPATH_INVALID_TYPE;
        return;
    }
    xmlChar *q = L.XPPopString(ctxt), *local = 0;
    const xmlChar *uri = 0;
    if (qname_arg(ctxt, q, &local, &uri) < 0) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "system-property() : prefix %s is not bound\n", local);
        L.valuePush(ctxt, L.XPNewString((const xmlChar *)""));
    } else if (uri && !strcmp((const char *)uri, (const char *)XSLT_NAMESPACE)) {
        const char *v = "";
        if (!strcmp((const char *)local, "vendor")) v = "libxslt";
        else if (!strcmp((const char *)local, "vendor-url")) v = "http://xmlsoft.org/XSLT/";
        else if (!strcmp((const char *)local, "version")) v = "1.0";
        L.valuePush(ctxt, L.XPNewString((const xmlChar *)v));
    } else L.valuePush(ctxt, L.XPNewString((const xmlChar *)""));
    xml13_free(local);
    xml13_free(q);
}
void xsltElementAvailableFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    if (nargs != 1) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "element-available() : expects one string arg\n");
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    xmlXPathObjectPtr o = L.valuePop(ctxt);
    if (!o || o->type != XPATH_STRING) {
        if (o) L.XPFreeObject(o);
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "element-available() : invalid arg expecting a string\n");
        ctxt->error = XPATH_INVALID_TYPE;
        return;
    }
    xmlChar *local = 0;
    const xmlChar *uri = 0;
    int ok = qname_arg(ctxt, o->stringval, &local, &uri);
    if (ok < 0) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "element-available() : prefix %s is not bound\n", local);
        xml13_free(local);
        L.XPFreeObject(o);
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    xsltTransformContextPtr tc = xsltXPathGetTransformContext(ctxt);
    int r = tc && uri && xsltExtElementLookup(tc, local, uri) != 0;
    L.valuePush(ctxt, L.XPNewBoolean(r));
    xml13_free(local);
    L.XPFreeObject(o);
}
void xsltFunctionAvailableFunction(xmlXPathParserContextPtr ctxt, int nargs) {
    if (nargs != 1) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "function-available() : expects one string arg\n");
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    xmlXPathObjectPtr o = L.valuePop(ctxt);
    if (!o || o->type != XPATH_STRING) {
        if (o) L.XPFreeObject(o);
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "function-available() : invalid arg expecting a string\n");
        ctxt->error = XPATH_INVALID_TYPE;
        return;
    }
    xmlChar *local = 0;
    const xmlChar *uri = 0;
    if (qname_arg(ctxt, o->stringval, &local, &uri) < 0) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "function-available() : prefix %s is not bound\n", local);
        xml13_free(local);
        L.XPFreeObject(o);
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    int r;
    if (!uri) r = L.XPFunctionLookup(ctxt->context, local) != 0;
    else r = xsltXPathFunctionLookup(ctxt->context, local, uri) != 0;
    L.valuePush(ctxt, L.XPNewBoolean(r));
    xml13_free(local);
    L.XPFreeObject(o);
}
static void funcao_current(xmlXPathParserContextPtr ctxt, int nargs) {
    if (nargs != 0) {
        xsltTransformError(xsltXPathGetTransformContext(ctxt), 0, 0, "current() : function uses no argument\n");
        ctxt->error = XPATH_INVALID_ARITY;
        return;
    }
    xsltTransformContextPtr tc = xsltXPathGetTransformContext(ctxt);
    if (!tc) {
        xsltTransformError(0, 0, 0, "current() : internal error tctxt == NULL\n");
        L.valuePush(ctxt, L.XPNewNodeSet(0));
    } else L.valuePush(ctxt, L.XPNewNodeSet(tc->node));
}
void xsltRegisterAllFunctions(xmlXPathContextPtr ctxt) {
    static const struct { const char *n; xmlXPathFunction f; } t[] = {
        {"current", funcao_current}, {"document", xsltDocumentFunction}, {"key", xsltKeyFunction},
        {"unparsed-entity-uri", xsltUnparsedEntityURIFunction}, {"format-number", xsltFormatNumberFunction},
        {"generate-id", xsltGenerateIdFunction}, {"system-property", xsltSystemPropertyFunction},
        {"element-available", xsltElementAvailableFunction}, {"function-available", xsltFunctionAvailableFunction},
    };
    if (!ctxt) return;
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) L.XPRegisterFunc(ctxt, (const xmlChar *)t[i].n, t[i].f);
}

/* ================================================================ xsl:number */
typedef struct {
    int token, width;
    xmlChar *sep;
} num_token;
typedef struct {
    xmlChar *ini, *fim;
    num_token t[1024];
    int n;
} num_formato;
static int u8c(const xmlChar *s, int *len) {
    if (!*s) { *len = 0; return 0; }
    int l = 4;
    int c = L.GetUTF8Char(s, &l);
    if (c < 0) { *len = 1; return *s; }
    *len = l;
    return c;
}
static int eh_letra_ou_digito(int c) {
    if (c >= '0' && c <= '9') return 1;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return 1;
    if (c >= 0xC0 && c != 0xD7 && c != 0xF7) return 1;
    return 0;
}
static int zero_digito(int c) {
    return c == '0' || c == 0x660 || c == 0x6F0 || c == 0x966 || c == 0xFF10;
}
static void tokeniza(const xmlChar *f, num_formato *tk) {
    memset(tk, 0, sizeof *tk);
    int ix = 0, len, v;
    while (f[ix] && !eh_letra_ou_digito(v = u8c(f + ix, &len))) ix += len;
    if (ix > 0) tk->ini = xml13_strndup((const char *)f, (size_t)ix);
    for (tk->n = 0; tk->n < 1024; tk->n++) {
        if (!f[ix]) break;
        if (tk->n > 0) {
            tk->t[tk->n].sep = tk->fim;
            tk->fim = 0;
        }
        v = u8c(f + ix, &len);
        if (zero_digito(v) || zero_digito(v - 1)) {
            tk->t[tk->n].width = 1;
            while (zero_digito(v)) {
                tk->t[tk->n].width++;
                ix += len;
                v = u8c(f + ix, &len);
            }
            if (zero_digito(v - 1)) {
                tk->t[tk->n].token = v - 1;
                ix += len;
                v = u8c(f + ix, &len);
            } else {
                tk->t[tk->n].token = '0';
                tk->t[tk->n].width = 1;
            }
        } else if (v == 'A' || v == 'a' || v == 'I' || v == 'i') {
            tk->t[tk->n].token = v;
            ix += len;
            v = u8c(f + ix, &len);
        } else {
            tk->t[tk->n].token = '0';
            tk->t[tk->n].width = 1;
        }
        while (v && eh_letra_ou_digito(v)) {
            ix += len;
            v = u8c(f + ix, &len);
        }
        int j = ix;
        while (v && !eh_letra_ou_digito(v)) {
            ix += len;
            v = u8c(f + ix, &len);
        }
        if (ix > j) tk->fim = xml13_strndup((const char *)f + j, (size_t)(ix - j));
    }
}
static void tokens_livre(num_formato *tk) {
    xml13_free(tk->ini);
    xml13_free(tk->fim);
    for (int i = 0; i < tk->n; i++) xml13_free(tk->t[i].sep);
}
static void put_u8(xml13_buf *b, int c) {
    char t[4];
    if (c < 0x80) xml13_buf_ch(b, (char)c);
    else if (c < 0x800) { t[0] = (char)(0xC0 | (c >> 6)); t[1] = (char)(0x80 | (c & 0x3F)); xml13_buf_put(b, t, 2); }
    else if (c < 0x10000) {
        t[0] = (char)(0xE0 | (c >> 12)); t[1] = (char)(0x80 | ((c >> 6) & 0x3F)); t[2] = (char)(0x80 | (c & 0x3F));
        xml13_buf_put(b, t, 3);
    } else {
        t[0] = (char)(0xF0 | (c >> 18)); t[1] = (char)(0x80 | ((c >> 12) & 0x3F)); t[2] = (char)(0x80 | ((c >> 6) & 0x3F));
        t[3] = (char)(0x80 | (c & 0x3F));
        xml13_buf_put(b, t, 4);
    }
}
/* decimal com largura mínima e agrupamento, como o xsltNumberFormatDecimal */
static void formata_decimal(xml13_buf *b, double n, int zero, int largura, int por_grupo, int gchar) {
    int dig[400];
    int nd = 0, i = 0;
    int marca[400];
    while (nd < 380) {
        if (i >= largura && fabs(n) < 1.0) break;
        if (i > 0 && gchar && por_grupo > 0 && i % por_grupo == 0) { marca[nd] = 1; dig[nd++] = gchar; }
        marca[nd] = 0;
        dig[nd++] = zero + (int)fmod(n, 10.0);
        n /= 10.0;
        i++;
    }
    for (int k = nd - 1; k >= 0; k--) put_u8(b, dig[k]);
    (void)marca;
}
static void formata_alfa(xsltNumberDataPtr d, xml13_buf *b, double n, int maiusc) {
    if (n < 1.0) {
        formata_decimal(b, n, '0', 1, d->digitsPerGroup, d->groupingCharacter);
        return;
    }
    char t[80];
    int p = (int)sizeof t;
    t[--p] = 0;
    const char *l = maiusc ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ" : "abcdefghijklmnopqrstuvwxyz";
    for (int i = 1; i < (int)sizeof t && p > 0; i++) {
        n--;
        t[--p] = l[(int)fmod(n, 26.0)];
        n /= 26.0;
        if (n < 1.0) break;
    }
    xml13_buf_str(b, t + p);
}
static void formata_romano(xsltNumberDataPtr d, xml13_buf *b, double n, int maiusc) {
    if (n < 1.0 || n > 5000.0) {
        formata_decimal(b, n, '0', 1, d->digitsPerGroup, d->groupingCharacter);
        return;
    }
    static const struct { double v; const char *M, *m; int laco; } t[] = {
        {1000, "M", "m", 1}, {900, "CM", "cm", 0}, {500, "D", "d", 0}, {400, "CD", "cd", 0}, {100, "C", "c", 1},
        {90, "XC", "xc", 0}, {50, "L", "l", 0}, {40, "XL", "xl", 0}, {10, "X", "x", 1}, {9, "IX", "ix", 0},
        {5, "V", "v", 0}, {4, "IV", "iv", 0}, {1, "I", "i", 1},
    };
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
        if (t[i].laco) while (n >= t[i].v) { xml13_buf_str(b, maiusc ? t[i].M : t[i].m); n -= t[i].v; }
        else if (n >= t[i].v) { xml13_buf_str(b, maiusc ? t[i].M : t[i].m); n -= t[i].v; }
    }
}
static void insere_numeros(xsltNumberDataPtr d, double *nums, int max, num_formato *tk, xml13_buf *b) {
    num_token padrao = {'0', 1, 0};
    if (tk->ini) xml13_buf_str(b, (const char *)tk->ini);
    for (int i = 0; i < max; i++) {
        double n = floor(nums[(max - 1) - i] + 0.5);
        num_token *t = i < tk->n ? &tk->t[i] : tk->n > 0 ? &tk->t[tk->n - 1] : &padrao;
        if (i > 0) xml13_buf_str(b, t->sep ? (const char *)t->sep : ".");
        int inf = L.XPIsInf(n);
        if (inf == -1) xml13_buf_str(b, "-Infinity");
        else if (inf == 1) xml13_buf_str(b, "Infinity");
        else if (L.XPIsNaN(n)) xml13_buf_str(b, "NaN");
        else switch (t->token) {
            case 'A': formata_alfa(d, b, n, 1); break;
            case 'a': formata_alfa(d, b, n, 0); break;
            case 'I': formata_romano(d, b, n, 1); break;
            case 'i': formata_romano(d, b, n, 0); break;
            default:
                if (zero_digito(t->token))
                    formata_decimal(b, n, t->token, t->width, d->digitsPerGroup, d->groupingCharacter);
                break;
            }
    }
    if (tk->fim) xml13_buf_str(b, (const char *)tk->fim);
}
static int conta_casa(xsltTransformContextPtr ctxt, xmlNodePtr n, xsltCompMatchPtr pat, xmlNodePtr cur) {
    if (pat) return xsltTestCompMatchList(ctxt, n, pat) > 0;
    if (n->type != cur->type) return 0;
    switch (n->type) {
    case XML_ELEMENT_NODE:
    case XML_ATTRIBUTE_NODE:
        if (!xslt13_streq(n->name, cur->name)) return 0;
        if (!n->ns || !cur->ns) return n->ns == cur->ns || (!n->ns && !cur->ns);
        return xslt13_streq(n->ns->href, cur->ns->href);
    case XML_PI_NODE:
        return xslt13_streq(n->name, cur->name);
    default:
        return 1;
    }
}
static int nivel_multiplo(xsltTransformContextPtr ctxt, xmlNodePtr node, xsltCompMatchPtr cp, xsltCompMatchPtr fp,
                          double *v, int max) {
    int n = 0;
    for (xmlNodePtr a = node; a && a->type != XML_DOCUMENT_NODE && a->type != XML_HTML_DOCUMENT_NODE; a = a->parent) {
        if (fp && xsltTestCompMatchList(ctxt, a, fp) > 0) break;
        if (conta_casa(ctxt, a, cp, node)) {
            int c = 1;
            if (a->type != XML_ATTRIBUTE_NODE)
                for (xmlNodePtr p = a->prev; p; p = p->prev)
                    if (p->type != XML_DTD_NODE && conta_casa(ctxt, p, cp, node)) c++;
            v[n++] = c;
            if (n >= max) break;
        }
    }
    return n;
}
static int nivel_qualquer(xsltTransformContextPtr ctxt, xmlNodePtr node, xsltCompMatchPtr cp, xsltCompMatchPtr fp,
                          double *v) {
    int c = 0;
    xmlNodePtr cur = node;
    while (cur) {
        if (conta_casa(ctxt, cur, cp, node)) c++;
        if (fp && xsltTestCompMatchList(ctxt, cur, fp) > 0) break;
        if (cur->type == XML_DOCUMENT_NODE || cur->type == XML_HTML_DOCUMENT_NODE) break;
        if (cur->type == XML_ATTRIBUTE_NODE) cur = cur->parent;
        else {
            while (cur->prev && (cur->prev->type == XML_DTD_NODE || cur->prev->type == XML_XINCLUDE_START ||
                                 cur->prev->type == XML_XINCLUDE_END))
                cur = cur->prev;
            if (cur->prev) for (cur = cur->prev; cur->last; cur = cur->last) {}
            else cur = cur->parent;
        }
    }
    v[0] = c;
    return 1;
}
void xsltNumberFormat(xsltTransformContextPtr ctxt, xsltNumberDataPtr data, xmlNodePtr node) {
    if (!ctxt || !data || !node) return;
    xmlChar *fmt_aval = 0;
    const xmlChar *fmt = data->format;
    if (!fmt) {
        if (data->has_format) {
            fmt_aval = xsltEvalAttrValueTemplate(ctxt, data->node, (const xmlChar *)"format", XSLT_NAMESPACE);
            if (!fmt_aval) return;
            fmt = fmt_aval;
        } else fmt = (const xmlChar *)"";
    }
    num_formato *tk = xml13_malloc(sizeof *tk);
    if (!tk) { xml13_free(fmt_aval); return; }
    tokeniza(fmt, tk);
    xml13_buf b = {0};
    if (data->value) {
        xmlXPathCompExprPtr c = L.XPCompile(data->value);
        if (c) {
            int nr = 0;
            xmlNsPtr *ns = data->node ? xslt13_ns_lista(data->node, &nr) : 0;
            xmlXPathObjectPtr r = xslt13_avalia(ctxt, c, node, ns, nr);
            xml13_free(ns);
            L.XPFreeCompExpr(c);
            if (r) {
                double n = L.XPCastToNumber(r);
                L.XPFreeObject(r);
                insere_numeros(data, &n, 1, tk, &b);
            }
        }
    } else if (!data->level || !strcmp((const char *)data->level, "single")) {
        double n;
        if (nivel_multiplo(ctxt, node, data->countPat, data->fromPat, &n, 1) == 1) insere_numeros(data, &n, 1, tk, &b);
    } else if (!strcmp((const char *)data->level, "multiple")) {
        double v[1024];
        int a = nivel_multiplo(ctxt, node, data->countPat, data->fromPat, v, 1024);
        if (a >= 0) insere_numeros(data, v, a, tk, &b);
    } else if (!strcmp((const char *)data->level, "any")) {
        double n;
        if (nivel_qualquer(ctxt, node, data->countPat, data->fromPat, &n) > 0) insere_numeros(data, &n, 1, tk, &b);
    }
    xml13_buf_ch(&b, 0);
    if (b.p && b.p[0] && ctxt->insert) xsltCopyTextString(ctxt, ctxt->insert, (const xmlChar *)b.p, 0);
    free(b.p);
    tokens_livre(tk);
    xml13_free(tk);
    xml13_free(fmt_aval);
}
void xsltNumber(xsltTransformContextPtr ctxt, xmlNodePtr node, xmlNodePtr inst, xsltElemPreCompPtr castedComp) {
    xsltStylePreCompPtr comp = (xsltStylePreCompPtr)castedComp;
    if (!comp) {
        xsltTransformError(ctxt, 0, inst, "xsl:number : compilation failed\n");
        return;
    }
    if (!ctxt || !node || !inst) return;
    comp->numdata.doc = inst->doc;
    comp->numdata.node = inst;
    xsltNumberFormat(ctxt, &comp->numdata, node);
}

/* ================================================================ format-number */
static int u8cmp(const xmlChar *a, const xmlChar *b) {
    if (!b) return -1;
    if (!*a) return *b ? -1 : 0;
    int len = 4;
    if (L.GetUTF8Char(a, &len) < 0) len = 1;
    return strncmp((const char *)a, (const char *)b, (size_t)len);
}
static int u8len(const xmlChar *s) {
    if (!*s) return 0;
    int len = 4;
    if (L.GetUTF8Char(s, &len) < 0) return -1;
    return len;
}
static int especial(xsltDecimalFormatPtr f, const xmlChar *c) {
    return !u8cmp(c, f->zeroDigit) || !u8cmp(c, f->digit) || !u8cmp(c, f->decimalPoint) ||
           !u8cmp(c, f->grouping) || !u8cmp(c, f->patternSeparator);
}
static int pre_suf(xsltDecimalFormatPtr f, xmlChar **fmt, xsltFormatNumberInfoPtr info) {
    int n = 0, len;
    for (;;) {
        if (!**fmt) return n;
        if (**fmt == '\'') {
            if (*++(*fmt) == 0) return -1;
        } else if (especial(f, *fmt)) return n;
        else {
            if (!u8cmp(*fmt, f->percent)) {
                if (info->is_multiplier_set) return -1;
                info->multiplier = 100;
                info->is_multiplier_set = 1;
            } else if (!u8cmp(*fmt, f->permille)) {
                if (info->is_multiplier_set) return -1;
                info->multiplier = 1000;
                info->is_multiplier_set = 1;
            }
        }
        if ((len = u8len(*fmt)) < 1) return -1;
        n += len;
        *fmt += len;
    }
}
/* posição (em caracteres) do separador de padrão, ou -1 */
static const xmlChar *acha_sep(const xmlChar *s, const xmlChar *sep) {
    if (!sep || !*sep) return 0;
    while (*s) {
        if (!u8cmp(s, sep)) return s;
        int l = u8len(s);
        s += l > 0 ? l : 1;
    }
    return 0;
}
static void copia_afixo(xml13_buf *b, const xmlChar *p, int n) {
    for (int j = 0; j < n;) {
        if (*p == '\'') p++;
        int len = u8len(p);
        if (len < 1) len = 1;
        xml13_buf_put(b, (const char *)p, (size_t)len);
        p += len;
        j += len;
    }
}
xmlXPathError xsltFormatNumberConversion(xsltDecimalFormatPtr self, xmlChar *format, double number, xmlChar **result) {
    if (!self || !format || !result) return XPATH_EXPRESSION_OK;
    *result = 0;
    int inf = L.XPIsInf(number);
    if (inf) {
        if (inf == -1) *result = xml13_strdup(self->minusSign ? (const char *)self->minusSign : "-");
        *result = xslt13_strcat(*result, self->infinity ? self->infinity : (const xmlChar *)"Infinity");
        return XPATH_EXPRESSION_OK;
    }
    if (L.XPIsNaN(number)) {
        *result = xml13_strdup(self->noNumber ? (const char *)self->noNumber : "NaN");
        return XPATH_EXPRESSION_OK;
    }
    xsltFormatNumberInfo fi;
    memset(&fi, 0, sizeof fi);
    fi.group = -1;
    fi.multiplier = 1;
    int erro = 0, sinal_padrao = 0, adiado = 0, len = 0;
    xmlChar *f = format;
    const xmlChar *prefixo = f, *sufixo = 0;
    int lp = pre_suf(self, &f, &fi), ls = 0;
    if (lp < 0) { erro = 1; goto saida; }
    int lg = self->grouping ? (int)strlen((const char *)self->grouping) : 0;
    while (*f && u8cmp(f, self->decimalPoint) && u8cmp(f, self->patternSeparator)) {
        if (adiado) { fi.multiplier = adiado; fi.is_multiplier_set = 1; }
        adiado = 0;
        if (!u8cmp(f, self->digit)) {
            if (fi.integer_digits > 0) { erro = 1; goto saida; }
            fi.integer_hash++;
            if (fi.group >= 0) fi.group++;
        } else if (!u8cmp(f, self->zeroDigit)) {
            fi.integer_digits++;
            if (fi.group >= 0) fi.group++;
        } else if (lg > 0 && !strncmp((const char *)f, (const char *)self->grouping, (size_t)lg)) {
            fi.group = 0;
            f += lg;
            continue;
        } else if (!u8cmp(f, self->percent)) {
            if (fi.is_multiplier_set) { erro = 1; goto saida; }
            adiado = 100;
        } else if (!u8cmp(f, self->permille)) {
            if (fi.is_multiplier_set) { erro = 1; goto saida; }
            adiado = 1000;
        } else break;
        if ((len = u8len(f)) < 1) { erro = 1; goto saida; }
        f += len;
    }
    if (*f && !u8cmp(f, self->decimalPoint)) {
        fi.add_decimal = 1;
        if ((len = u8len(f)) < 1) { erro = 1; goto saida; }
        f += len;
    }
    while (*f) {
        if (!u8cmp(f, self->zeroDigit)) {
            if (fi.frac_hash != 0) { erro = 1; goto saida; }
            fi.frac_digits++;
        } else if (!u8cmp(f, self->digit)) fi.frac_hash++;
        else if (!u8cmp(f, self->percent) || !u8cmp(f, self->permille)) {
            if (fi.is_multiplier_set) { erro = 1; goto saida; }
            adiado = !u8cmp(f, self->percent) ? 100 : 1000;
            if ((len = u8len(f)) < 1) { erro = 1; goto saida; }
            f += len;
            continue;
        } else if (u8cmp(f, self->grouping)) break;
        if ((len = u8len(f)) < 1) { erro = 1; goto saida; }
        f += len;
        if (adiado) { fi.multiplier = adiado; adiado = 0; fi.is_multiplier_set = 1; }
    }
    if (adiado) { f -= len; adiado = 0; }
    sufixo = f;
    ls = pre_suf(self, &f, &fi);
    if (ls < 0 || (*f && u8cmp(f, self->patternSeparator))) { erro = 1; goto saida; }
    if (number < 0) {
        const xmlChar *sep = acha_sep(format, self->patternSeparator);
        if (!sep) sinal_padrao = 1;
        else {
            f = (xmlChar *)sep + u8len(sep);
            fi.is_negative_pattern = 1;
            fi.is_multiplier_set = 0;
            const xmlChar *np = f, *nsuf = 0;
            int lnp = pre_suf(self, &f, &fi), lns = 0;
            if (lnp < 0) { erro = 1; goto saida; }
            while (*f) {
                if (!u8cmp(f, self->percent) || !u8cmp(f, self->permille)) {
                    if (fi.is_multiplier_set) { erro = 1; goto saida; }
                    fi.is_multiplier_set = 1;
                    adiado = 1;
                } else if (especial(self, f)) adiado = 0;
                else break;
                if ((len = u8len(f)) < 1) { erro = 1; goto saida; }
                f += len;
            }
            if (adiado) { fi.is_multiplier_set = 0; f -= len; }
            if (*f) {
                nsuf = f;
                lns = pre_suf(self, &f, &fi);
                if (lns < 0) { erro = 1; goto saida; }
            }
            if (*f) { erro = 1; goto saida; }
            if (lnp == lp && lns == ls && !strncmp((const char *)np, (const char *)prefixo, (size_t)lp) &&
                (!ls || !strncmp((const char *)nsuf, (const char *)sufixo, (size_t)ls)))
                sinal_padrao = 1;
            else {
                prefixo = np;
                lp = lnp;
                sufixo = nsuf;
                ls = lns;
            }
        }
    }
saida:
    if (erro) {
        xsltTransformError(0, 0, 0, "xsltFormatNumberConversion : error in format string '%s', using default\n", format);
        sinal_padrao = number < 0.0;
        lp = ls = 0;
        fi.integer_hash = 0;
        fi.integer_digits = 1;
        fi.frac_digits = 1;
        fi.frac_hash = 4;
        fi.group = -1;
        fi.multiplier = 1;
        fi.add_decimal = 1;
    }
    xml13_buf b = {0};
    if (sinal_padrao) xml13_buf_put(&b, (const char *)self->minusSign, (size_t)(u8len(self->minusSign) > 0 ? u8len(self->minusSign) : 0));
    copia_afixo(&b, prefixo, lp);
    number = fabs(number) * (double)fi.multiplier;
    double escala = pow(10.0, (double)(fi.frac_digits + fi.frac_hash));
    number = floor(escala * number + 0.5) / escala;
    int gchar = ',';
    if (self->grouping && self->grouping[0]) {
        int l = (int)strlen((const char *)self->grouping);
        gchar = xsltGetUTF8Char(self->grouping, &l);
    }
    formata_decimal(&b, floor(number), self->zeroDigit[0], fi.integer_digits, fi.group, gchar);
    if (fi.integer_digits + fi.integer_hash + fi.frac_digits == 0 && fi.frac_hash > 0) {
        fi.frac_digits++;
        fi.frac_hash--;
    }
    if (floor(number) == 0 && fi.integer_digits + fi.frac_digits == 0)
        xml13_buf_put(&b, (const char *)self->zeroDigit, (size_t)u8len(self->zeroDigit));
    if (fi.frac_digits + fi.frac_hash == 0) {
        if (fi.add_decimal) xml13_buf_put(&b, (const char *)self->decimalPoint, (size_t)u8len(self->decimalPoint));
    } else {
        number -= floor(number);
        if (number != 0 || fi.frac_digits != 0) {
            xml13_buf_put(&b, (const char *)self->decimalPoint, (size_t)u8len(self->decimalPoint));
            number = floor(escala * number + 0.5);
            int j;
            for (j = fi.frac_hash; j > 0; j--) {
                if (fmod(number, 10.0) >= 1.0) break;
                number /= 10.0;
            }
            formata_decimal(&b, floor(number), self->zeroDigit[0], fi.frac_digits + j, 0, 0);
        }
    }
    if (sufixo) copia_afixo(&b, sufixo, ls);
    xml13_buf_ch(&b, 0);
    *result = xml13_strdup(b.p ? b.p : "");
    free(b.p);
    return erro ? XPATH_EXPR_ERROR : XPATH_EXPRESSION_OK;
}

/* ================================================================ ordenação */
xmlXPathObjectPtr *xsltComputeSortResult(xsltTransformContextPtr ctxt, xmlNodePtr sort) {
    if (!ctxt || !sort) return 0;
    xsltStylePreCompPtr comp = sort->psvi;
    if (!comp || (void *)comp == (void *)xsltExtMarker) {
        xsltTransformError(ctxt, 0, sort, "xsl:sort : compilation failed\n");
        return 0;
    }
    if (!comp->comp) return 0;
    xmlNodeSetPtr lista = ctxt->nodeList;
    if (!lista || lista->nodeNr <= 1) return 0;
    int n = lista->nodeNr;
    xmlXPathObjectPtr *res = xml13_malloc((size_t)n * sizeof *res);
    if (!res) return 0;
    xmlNodePtr vinst = ctxt->inst;
    for (int i = 0; i < n; i++) {
        ctxt->inst = sort;
        xmlXPathObjectPtr r = avalia_em(ctxt, comp->comp, lista->nodeTab[i], comp->nsList, comp->nsNr, i + 1, n);
        res[i] = 0;
        if (!r) { ctxt->state = XSLT_STATE_STOPPED; continue; }
        xmlChar *s = L.XPCastToString(r);
        L.XPFreeObject(r);
        if (!s) continue;
        if (comp->number) {
            res[i] = L.XPNewFloat(L.XPCastStringToNumber(s));
            xml13_free(s);
        } else {
            if (comp->locale) {
                xmlChar *x = xsltStrxfrm(comp->locale, s);
                xml13_free(s);
                s = x;
            }
            res[i] = s ? L.XPWrapString(s) : 0;
        }
        if (res[i]) res[i]->index = i;
    }
    ctxt->inst = vinst;
    return res;
}
typedef struct {
    xmlXPathObjectPtr *res;
    int numero, desc;
    xsltLocale locale;
} chave_ord;
static int compara(chave_ord *k, int nk, int a, int b) {
    for (int i = 0; i < nk; i++) {
        xmlXPathObjectPtr x = k[i].res ? k[i].res[a] : 0, y = k[i].res ? k[i].res[b] : 0;
        int t;
        if (!x || !y) t = (!x && !y) ? 0 : !x ? -1 : 1;
        else if (k[i].numero) {
            if (L.XPIsNaN(x->floatval)) t = L.XPIsNaN(y->floatval) ? 0 : -1;
            else if (L.XPIsNaN(y->floatval)) t = 1;
            else t = x->floatval == y->floatval ? 0 : x->floatval > y->floatval ? 1 : -1;
        } else if (k[i].locale) t = xsltLocaleStrcmp(k[i].locale, x->stringval, y->stringval);
        else t = strcmp((const char *)x->stringval, (const char *)y->stringval);
        if (t > 0) t = 1;
        else if (t < 0) t = -1;
        if (k[i].desc) t = -t;
        if (t) return t;
    }
    return a < b ? -1 : a > b ? 1 : 0;
}
void xsltDefaultSortFunction(xsltTransformContextPtr ctxt, xmlNodePtr *sorts, int nbsorts) {
    if (!ctxt || !sorts || nbsorts <= 0 || nbsorts >= 16) return;
    xmlNodeSetPtr lista = ctxt->nodeList;
    if (!lista || lista->nodeNr <= 1) return;
    int n = lista->nodeNr;
    chave_ord k[16];
    memset(k, 0, sizeof k);
    xmlChar *avaliados[32];
    int na = 0;
    for (int i = 0; i < nbsorts; i++) {
        xsltStylePreCompPtr c = sorts[i]->psvi;
        if (!c || (void *)c == (void *)xsltExtMarker) return;
        int numero = c->number, desc = c->descending;
        if (!c->stype && c->has_stype) {
            xmlChar *v = xsltEvalAttrValueTemplate(ctxt, sorts[i], (const xmlChar *)"data-type", XSLT_NAMESPACE);
            if (v) {
                if (!strcmp((const char *)v, "number")) numero = 1;
                else if (!strcmp((const char *)v, "text")) numero = 0;
                else xsltTransformError(ctxt, 0, sorts[i], "xsltDoSortFunction: no support for data-type = %s\n", v);
                avaliados[na++] = v;
            }
        }
        if (!c->order && c->has_order) {
            xmlChar *v = xsltEvalAttrValueTemplate(ctxt, sorts[i], (const xmlChar *)"order", XSLT_NAMESPACE);
            if (v) {
                if (!strcmp((const char *)v, "ascending")) desc = 0;
                else if (!strcmp((const char *)v, "descending")) desc = 1;
                else xsltTransformError(ctxt, 0, sorts[i], "xsltDoSortFunction: invalid value %s for order\n", v);
                avaliados[na++] = v;
            }
        }
        int vnum = c->number;
        c->number = numero;
        k[i].res = xsltComputeSortResult(ctxt, sorts[i]);
        c->number = vnum;
        k[i].numero = numero;
        k[i].desc = desc;
        k[i].locale = c->locale;
    }
    /* ordenação estável por inserção binária dos índices */
    int *idx = xml13_malloc((size_t)n * sizeof *idx);
    if (idx) {
        for (int i = 0; i < n; i++) {
            int lo = 0, hi = i;
            while (lo < hi) {
                int m = (lo + hi) / 2;
                if (compara(k, nbsorts, idx[m], i) <= 0) lo = m + 1;
                else hi = m;
            }
            memmove(idx + lo + 1, idx + lo, (size_t)(i - lo) * sizeof *idx);
            idx[lo] = i;
        }
        xmlNodePtr *nos = xml13_malloc((size_t)n * sizeof *nos);
        if (nos) {
            for (int i = 0; i < n; i++) nos[i] = lista->nodeTab[idx[i]];
            memcpy(lista->nodeTab, nos, (size_t)n * sizeof *nos);
            xml13_free(nos);
        }
        xml13_free(idx);
    }
    for (int i = 0; i < nbsorts; i++) {
        if (!k[i].res) continue;
        for (int j = 0; j < n; j++) if (k[i].res[j]) L.XPFreeObject(k[i].res[j]);
        xml13_free(k[i].res);
    }
    for (int i = 0; i < na; i++) xml13_free(avaliados[i]);
}
void xsltDocumentSortFunction(xmlNodeSetPtr list) {
    if (!list || list->nodeNr <= 1) return;
    L.XPNodeSetSort(list);
}
