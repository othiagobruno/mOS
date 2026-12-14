/*
 * mOS libSystem — libxslt: compilação do stylesheet. Patterns (pattern.h), AVTs (attrvt.c), precomputação das
 * instruções (preproc.h), parse do stylesheet com import/include e a sintaxe simplificada (xslt.h, imports.h),
 * templates, chaves (keys.h), formatos decimais, conjuntos de atributos (attributes.h), aliases de namespace
 * (namespaces.h), documentos do stylesheet (documents.h) e variáveis globais (variables.h).
 */
#include "xslt_onda13.h"

/* ================================================================ apoio */
int xslt13_streq(const xmlChar *a, const xmlChar *b) {
    if (a == b) return 1;
    if (!a || !b) return 0;
    return !strcmp((const char *)a, (const char *)b);
}
xslt13_priv *xslt13_priv_de(xsltStylesheetPtr style) {
    if (!style) return 0;
    if (!style->attVTs) {
        xslt13_priv *p = xml13_malloc(sizeof *p);
        if (!p) return 0;
        memset(p, 0, sizeof *p);
        style->attVTs = p;
    }
    return style->attVTs;
}
static int eh_xslt_ns(const xmlNs *ns) {
    return ns && ns->href && !strcmp((const char *)ns->href, (const char *)XSLT_NAMESPACE);
}
static int espaco(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static void erro_comp(xsltStylesheetPtr style) { if (style) style->errors++; }
static xmlNsPtr *copia_ns(xmlNodePtr n, int *nr) { return xslt13_ns_lista(n, nr); }

/* ================================================================ patterns */
/* separa as alternativas no nível de cima (fora de [], () e aspas) */
static int proxima_alt(const xmlChar *s, const xmlChar **fim) {
    int prof = 0;
    xmlChar q = 0;
    const xmlChar *p = s;
    for (; *p; p++) {
        if (q) { if (*p == q) q = 0; continue; }
        if (*p == '"' || *p == '\'') q = *p;
        else if (*p == '[' || *p == '(') prof++;
        else if (*p == ']' || *p == ')') prof--;
        else if (*p == '|' && prof == 0) break;
    }
    *fim = p;
    return (int)(p - s);
}
static const xmlChar *ns_href_de(xmlNsPtr *l, int nr, const xmlChar *pre, size_t n) {
    for (int i = 0; i < nr; i++)
        if (l[i]->prefix && strlen((const char *)l[i]->prefix) == n && !strncmp((const char *)l[i]->prefix, (const char *)pre, n))
            return l[i]->href;
    if (n == 3 && !strncmp((const char *)pre, "xml", 3)) return XML_XML_NAMESPACE;
    return 0;
}
/* analisa uma alternativa; 0 = ok */
static int analisa_alt(xsltCompMatchPtr a, xsltStylesheetPtr style, xmlNodePtr node) {
    const xmlChar *s = a->pattern;
    size_t n = strlen((const char *)s);
    if (!n) return -1;
    a->absoluto = s[0] == '/' || !strncmp((const char *)s, "id(", 3) || !strncmp((const char *)s, "id (", 4) ||
                  !strncmp((const char *)s, "key(", 4) || !strncmp((const char *)s, "key (", 5);
    /* passos de nível de cima */
    int prof = 0, passos = 1, desc = 0;
    xmlChar q = 0;
    const xmlChar *ult = s;
    for (const xmlChar *p = s; *p; p++) {
        if (q) { if (*p == q) q = 0; continue; }
        if (*p == '"' || *p == '\'') q = *p;
        else if (*p == '[' || *p == '(') prof++;
        else if (*p == ']' || *p == ')') prof--;
        else if (*p == '/' && prof == 0) {
            if (p[1] == '/') { desc = 1; p++; }
            if (p != s && !(p == s + 1 && s[0] == '/')) passos++;
            ult = p + 1;
            /* passo vazio no meio */
            if (p[1] == '/' || (!p[1] && p != s)) return -1;
        } else if (*p == ':' && p[1] == ':' && prof == 0) {
            /* eixo: só child e attribute */
            const xmlChar *ini = p;
            while (ini > ult && !espaco(ini[-1])) ini--;
            size_t la = (size_t)(p - ini);
            if (!((la == 5 && !strncmp((const char *)ini, "child", 5)) || (la == 9 && !strncmp((const char *)ini, "attribute", 9))))
                return -1;
            p++;
        }
    }
    if (prof != 0 || q) return -1;
    if (s[0] == '/' && s[1] == 0) {
        a->kind = XSLT13_K_RAIZ;
        a->priority = 0.5f;
        return 0;
    }
    a->passos = passos;
    a->desc = desc;
    /* último passo */
    while (*ult && espaco(*ult)) ult++;
    const xmlChar *pred = 0;
    q = 0;
    prof = 0;
    for (const xmlChar *p = ult; *p; p++) {
        if (q) { if (*p == q) q = 0; continue; }
        if (*p == '"' || *p == '\'') q = *p;
        else if (*p == '(') prof++;
        else if (*p == ')') prof--;
        else if (*p == '[' && prof == 0) { pred = p; break; }
    }
    size_t lt = pred ? (size_t)(pred - ult) : strlen((const char *)ult);
    while (lt && espaco(ult[lt - 1])) lt--;
    char t[512];
    if (lt >= sizeof t) lt = sizeof t - 1;
    memcpy(t, ult, lt);
    t[lt] = 0;
    if (!strcmp(t, ".") || !strcmp(t, "..")) {
        xsltTransformError(0, 0, 0, "xsltCompileStepPattern : Name expected\n");
        return -1;
    }
    char *teste = t;
    int attr = 0;
    if (!strncmp(teste, "child::", 7)) teste += 7;
    else if (!strncmp(teste, "attribute::", 11)) { teste += 11; attr = 1; }
    else if (teste[0] == '@') { teste++; attr = 1; }
    while (espaco(*teste)) teste++;
    int simples_ok = !pred && passos == 1 && !a->absoluto;
    float pri = 0.5f;
    a->uri_qualquer = 0;
    if (!strncmp(teste, "id(", 3) || !strncmp(teste, "key(", 4)) {
        a->kind = XSLT13_K_QUALQUER;
        simples_ok = 0;
    } else if (!strcmp(teste, "node()")) {
        a->kind = attr ? XSLT13_K_ATTR : XSLT13_K_NO;
        a->uri_qualquer = 1;
        pri = -0.5f;
    } else if (!strcmp(teste, "text()")) {
        a->kind = attr ? XSLT13_K_QUALQUER : XSLT13_K_TEXTO;
        pri = -0.5f;
        if (attr) simples_ok = 0;
    } else if (!strcmp(teste, "comment()")) {
        a->kind = attr ? XSLT13_K_QUALQUER : XSLT13_K_COMENT;
        pri = -0.5f;
        if (attr) simples_ok = 0;
    } else if (!strncmp(teste, "processing-instruction", 22)) {
        a->kind = XSLT13_K_PI;
        char *ab = strchr(teste, '(');
        char *lit = ab ? strpbrk(ab, "\"'") : 0;
        if (lit) {
            char *fimlit = strchr(lit + 1, *lit);
            if (fimlit) a->local = xml13_strndup(lit + 1, (size_t)(fimlit - lit - 1));
            pri = 0.0f;
        } else pri = -0.5f;
        if (attr) { a->kind = XSLT13_K_QUALQUER; simples_ok = 0; }
    } else {
        a->kind = attr ? XSLT13_K_ATTR : XSLT13_K_ELEM;
        char *dp = strchr(teste, ':');
        if (!strcmp(teste, "*")) { a->uri_qualquer = 1; pri = -0.5f; }
        else if (dp && !strcmp(dp + 1, "*")) {
            const xmlChar *h = ns_href_de(a->nsList, a->nsNr, (const xmlChar *)teste, (size_t)(dp - teste));
            if (!h) {
                xsltTransformError(0, style, node, "xsltCompilePattern : no namespace bound to prefix %.*s\n",
                                   (int)(dp - teste), teste);
                return -2;
            }
            a->uri = xslt13_dict(style, h);
            pri = -0.25f;
        } else {
            unsigned char c0 = (unsigned char)teste[0];
            if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_' || c0 >= 0x80)) {
                xsltTransformError(0, 0, 0, "xsltCompileStepPattern : Name expected\n");
                return -1;
            }
            for (char *c = teste; *c; c++)
                if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_' ||
                      *c == '-' || *c == '.' || *c == ':' || (unsigned char)*c >= 0x80))
                    return -1;
            if (dp) {
                const xmlChar *h = ns_href_de(a->nsList, a->nsNr, (const xmlChar *)teste, (size_t)(dp - teste));
                if (!h) {
                    xsltTransformError(0, style, node, "xsltCompilePattern : no namespace bound to prefix %.*s\n",
                                       (int)(dp - teste), teste);
                    return -2;
                }
                a->uri = xslt13_dict(style, h);
                a->local = xml13_strdup(dp + 1);
            } else a->local = xml13_strdup(teste);
            pri = 0.0f;
        }
    }
    a->simples = simples_ok;
    a->priority = (!pred && passos == 1 && !a->absoluto) ? pri : 0.5f;
    return 0;
}
void xsltFreeCompMatchList(xsltCompMatchPtr comp) {
    while (comp) {
        xsltCompMatchPtr n = comp->next;
        xml13_free(comp->pattern);
        xml13_free(comp->local);
        if (comp->comp) L.XPFreeCompExpr(comp->comp);
        xml13_free(comp->nsList);
        if (comp->cache_set) L.XPFreeNodeSet(comp->cache_set);
        xml13_free(comp);
        comp = n;
    }
}
xsltCompMatchPtr xsltCompilePattern(const xmlChar *pattern, xmlDocPtr doc, xmlNodePtr node, xsltStylesheetPtr style,
                                    xsltTransformContextPtr runtime) {
    (void)runtime;
    if (!pattern) {
        xsltTransformError(0, 0, node, "xsltCompilePattern : NULL pattern\n");
        return 0;
    }
    xsltCompMatchPtr lista = 0, *ult = &lista;
    const xmlChar *p = pattern;
    for (;;) {
        const xmlChar *fim;
        int n = proxima_alt(p, &fim);
        const xmlChar *ini = p;
        while (n > 0 && espaco(*ini)) { ini++; n--; }
        while (n > 0 && espaco(ini[n - 1])) n--;
        xsltCompMatchPtr a = xml13_malloc(sizeof *a);
        if (!a) break;
        memset(a, 0, sizeof *a);
        a->pattern = xml13_strndup((const char *)ini, (size_t)n);
        a->nsList = node ? copia_ns(node, &a->nsNr) : 0;
        (void)doc;
        int r = n > 0 ? analisa_alt(a, style, node) : -1;
        if (r == 0) {
            a->comp = L.XPCompile(a->pattern);
            if (!a->comp) r = -1;
        }
        if (r != 0) {
            if (r == -1) xsltTransformError(0, style, node, "xsltCompilePattern : failed to compile '%s'\n", pattern);
            erro_comp(style);
            xsltFreeCompMatchList(a);
            xsltFreeCompMatchList(lista);
            return 0;
        }
        *ult = a;
        ult = &a->next;
        if (!*fim) break;
        p = fim + 1;
    }
    return lista;
}

static xmlNodePtr ancestral(xmlNodePtr n, int k) {
    while (n && k > 0) {
        n = n->parent;
        k--;
    }
    return n;
}
static int no_em(xmlNodeSetPtr s, xmlNodePtr n) {
    if (!s) return 0;
    for (int i = 0; i < s->nodeNr; i++) if (s->nodeTab[i] == n) return 1;
    return 0;
}
static int tipo_ok(xsltCompMatchPtr a, xmlNodePtr n) {
    switch (a->kind) {
    case XSLT13_K_RAIZ: return n->type == XML_DOCUMENT_NODE || n->type == XML_HTML_DOCUMENT_NODE;
    case XSLT13_K_ELEM: return n->type == XML_ELEMENT_NODE;
    case XSLT13_K_ATTR: return n->type == XML_ATTRIBUTE_NODE;
    case XSLT13_K_TEXTO: return n->type == XML_TEXT_NODE || n->type == XML_CDATA_SECTION_NODE;
    case XSLT13_K_COMENT: return n->type == XML_COMMENT_NODE;
    case XSLT13_K_PI: return n->type == XML_PI_NODE;
    case XSLT13_K_NO:
        return n->type == XML_ELEMENT_NODE || n->type == XML_TEXT_NODE || n->type == XML_CDATA_SECTION_NODE ||
               n->type == XML_COMMENT_NODE || n->type == XML_PI_NODE;
    }
    return 1;
}
/* o nó casa com a alternativa? 1 sim, 0 não, -1 erro */
int xslt13_casa(xsltTransformContextPtr ctxt, xsltCompMatchPtr a, xmlNodePtr n) {
    if (!a || !n) return 0;
    if (!tipo_ok(a, n)) return 0;
    if (a->kind == XSLT13_K_RAIZ) return 1;
    if (a->local && (a->kind == XSLT13_K_ELEM || a->kind == XSLT13_K_ATTR || a->kind == XSLT13_K_PI) &&
        strcmp((const char *)a->local, (const char *)n->name))
        return 0;
    if (a->simples) {
        if (n->type == XML_ELEMENT_NODE || n->type == XML_ATTRIBUTE_NODE) {
            if (!a->uri_qualquer) {
                const xmlChar *h = n->ns ? n->ns->href : 0;
                if (!xslt13_streq(h, a->uri)) return 0;
            }
        }
        /* eixo child: o pai tem de ser elemento ou documento */
        if (n->type != XML_ATTRIBUTE_NODE && !n->parent) return 0;
        return 1;
    }
    if (!ctxt || !ctxt->xpathCtxt) return -1;
    xmlNodePtr velho = ctxt->node;
    ctxt->node = n;
    int r = 0;
    if (a->absoluto) {
        xmlDocPtr d = n->doc;
        if (!d) { ctxt->node = velho; return 0; }
        if (a->cache_doc == d && a->cache_set) r = no_em(a->cache_set, n);
        else {
            xmlXPathObjectPtr o = xslt13_avalia(ctxt, a->comp, (xmlNodePtr)d, a->nsList, a->nsNr);
            if (o && o->type == XPATH_NODESET) {
                r = no_em(o->nodesetval, n);
                if (xsltFindDocument(ctxt, d)) {
                    if (a->cache_set) L.XPFreeNodeSet(a->cache_set);
                    a->cache_set = o->nodesetval;
                    a->cache_doc = d;
                    o->nodesetval = 0;
                }
            } else if (!o) r = -1;
            if (o) L.XPFreeObject(o);
        }
    } else {
        int k = a->passos;
        for (xmlNodePtr x = ancestral(n, k); x; x = a->desc ? x->parent : 0) {
            xmlXPathObjectPtr o = xslt13_avalia(ctxt, a->comp, x, a->nsList, a->nsNr);
            if (!o) { r = -1; break; }
            if (o->type == XPATH_NODESET) r = no_em(o->nodesetval, n);
            L.XPFreeObject(o);
            if (r) break;
        }
    }
    ctxt->node = velho;
    return r;
}
int xsltTestCompMatchList(xsltTransformContextPtr ctxt, xmlNodePtr node, xsltCompMatchPtr comp) {
    if (!node || !comp) return -1;
    for (; comp; comp = comp->next) {
        int r = xslt13_casa(ctxt, comp, node);
        if (r) return r;
    }
    return 0;
}
void xsltCompMatchClearCache(xsltTransformContextPtr ctxt, xsltCompMatchPtr comp) {
    (void)ctxt;
    for (; comp; comp = comp->next) {
        if (comp->cache_set) L.XPFreeNodeSet(comp->cache_set);
        comp->cache_set = 0;
        comp->cache_doc = 0;
    }
}
/* callback de hash scan: garante que as alternativas da lista estão compiladas e sem cache velho */
void xsltNormalizeCompSteps(void *payload, void *data, const xmlChar *name) {
    (void)name;
    xsltStylesheetPtr style = data;
    (void)style;
    for (xsltCompMatchPtr c = payload; c; c = c->next) {
        if (!c->comp && c->pattern) c->comp = L.XPCompile(c->pattern);
        if (c->cache_set) { L.XPFreeNodeSet(c->cache_set); c->cache_set = 0; c->cache_doc = 0; }
    }
}
void xsltCleanupTemplates(xsltStylesheetPtr style) {
    for (xsltStylesheetPtr s = style; s; s = xsltNextImport(s)) {
        xslt13_priv *p = s->attVTs;
        if (!p) continue;
        for (xsltCompMatchPtr c = p->regras; c; c = c->ordem) xsltCompMatchClearCache(0, c);
    }
}

/* ================================================================ templates */
xsltStylesheetPtr xsltNextImport(xsltStylesheetPtr cur) {
    if (!cur) return 0;
    if (cur->imports) return cur->imports;
    if (cur->next) return cur->next;
    do {
        cur = cur->parent;
        if (!cur) break;
        if (cur->next) return cur->next;
    } while (cur);
    return cur;
}
int xsltAddTemplate(xsltStylesheetPtr style, xsltTemplatePtr cur, const xmlChar *mode, const xmlChar *modeURI) {
    if (!style || !cur || !cur->match) return -1;
    xslt13_priv *p = xslt13_priv_de(style);
    if (!p) return -1;
    xsltCompMatchPtr pat = xsltCompilePattern(cur->match, style->doc, cur->elem, style, 0);
    if (!pat) return -1;
    int pos = ++p->ntempl;
    cur->position = pos;
    while (pat) {
        xsltCompMatchPtr a = pat;
        pat = pat->next;
        a->next = 0;
        a->templ = cur;
        a->mode = mode;
        a->modeURI = modeURI;
        a->position = pos;
        if (cur->priority != XSLT_PAT_NO_PRIORITY) a->priority = cur->priority;
        xsltCompMatchPtr *pp = &p->regras;
        while (*pp && ((*pp)->priority > a->priority || ((*pp)->priority == a->priority && (*pp)->position > pos)))
            pp = &(*pp)->ordem;
        a->ordem = *pp;
        *pp = a;
    }
    return 0;
}
static int modo_igual(xsltCompMatchPtr a, xsltTransformContextPtr ctxt) {
    return xslt13_streq(a->mode, ctxt->mode) && xslt13_streq(a->modeURI, ctxt->modeURI);
}
xsltTemplatePtr xsltGetTemplate(xsltTransformContextPtr ctxt, xmlNodePtr node, xsltStylesheetPtr style) {
    if (!ctxt || !node) return 0;
    xsltStylesheetPtr s = style ? xsltNextImport(style) : ctxt->style;
    for (; s; s = xsltNextImport(s)) {
        xslt13_priv *p = s->attVTs;
        if (!p) continue;
        for (xsltCompMatchPtr a = p->regras; a; a = a->ordem) {
            if (!modo_igual(a, ctxt)) continue;
            int r = xslt13_casa(ctxt, a, node);
            if (r > 0) return a->templ;
            if (r < 0 && ctxt->state == XSLT_STATE_STOPPED) return 0;
        }
    }
    return 0;
}
xsltTemplatePtr xsltFindTemplate(xsltTransformContextPtr ctxt, const xmlChar *name, const xmlChar *nameURI) {
    if (!ctxt || !name) return 0;
    for (xsltStylesheetPtr s = ctxt->style; s; s = xsltNextImport(s))
        if (s->namedTemplates) {
            xsltTemplatePtr t = L.HashLookup2(s->namedTemplates, name, nameURI);
            if (t) return t;
        }
    return 0;
}
static void templ_livre(xsltTemplatePtr t) {
    while (t) {
        xsltTemplatePtr n = t->next;
        xml13_free(t->match);
        xml13_free(t->inheritedNs);
        xml13_free(t->templCalledTab);
        xml13_free(t->templCountTab);
        xml13_free(t);
        t = n;
    }
}
void xsltFreeTemplateHashes(xsltStylesheetPtr style) {
    if (!style) return;
    if (style->templatesHash) L.HashFree(style->templatesHash, 0);
    if (style->namedTemplates) L.HashFree(style->namedTemplates, 0);
    style->templatesHash = style->namedTemplates = 0;
    xslt13_priv *p = style->attVTs;
    if (p) {
        xsltCompMatchPtr a = p->regras;
        while (a) { xsltCompMatchPtr n = a->ordem; a->next = 0; xsltFreeCompMatchList(a); a = n; }
        p->regras = 0;
    }
}

/* ================================================================ AVT */
void xsltFreeAVTList(void *avt) {
    xslt13_avt *a = avt;
    while (a) {
        xslt13_avt *n = a->next;
        for (int i = 0; i < a->n; i++) {
            xml13_free(a->partes[i]);
            if (a->comps[i]) L.XPFreeCompExpr(a->comps[i]);
        }
        xml13_free(a->partes);
        xml13_free(a->comps);
        xml13_free(a->nsList);
        xml13_free(a);
        a = n;
    }
}
/* divide um AVT em partes; NULL se não houver expressão */
static xslt13_avt *avt_compila(xsltStylesheetPtr style, const xmlChar *v, xmlNodePtr host) {
    if (!v || !strchr((const char *)v, '{')) return 0;
    xslt13_avt *a = xml13_malloc(sizeof *a);
    if (!a) return 0;
    memset(a, 0, sizeof *a);
    int cap = 8;
    a->partes = xml13_malloc((size_t)cap * sizeof *a->partes);
    a->comps = xml13_malloc((size_t)cap * sizeof *a->comps);
    xml13_buf lit = {0};
    const xmlChar *p = v;
    while (*p) {
        if (*p == '{' && p[1] == '{') { xml13_buf_ch(&lit, '{'); p += 2; continue; }
        if (*p == '}' && p[1] == '}') { xml13_buf_ch(&lit, '}'); p += 2; continue; }
        if (*p == '{') {
            const xmlChar *e = p + 1;
            xmlChar q = 0;
            while (*e && (q || *e != '}')) {
                if (q) { if (*e == q) q = 0; }
                else if (*e == '"' || *e == '\'') q = *e;
                e++;
            }
            if (!*e) {
                xsltTransformError(0, style, host, "Attribute '%s': The AVT has an unmatched '{'.\n", v);
                erro_comp(style);
                break;
            }
            if (a->n + 2 > cap) {
                cap *= 2;
                a->partes = xml13_realloc_seguro(a->partes, (size_t)cap * sizeof *a->partes);
                a->comps = xml13_realloc_seguro(a->comps, (size_t)cap * sizeof *a->comps);
            }
            if (lit.n) {
                a->partes[a->n] = xml13_strndup(lit.p, lit.n);
                a->comps[a->n++] = 0;
                lit.n = 0;
            }
            xmlChar *ex = xml13_strndup((const char *)p + 1, (size_t)(e - p - 1));
            xmlXPathCompExprPtr c = L.XPCompile(ex);
            if (!c) {
                xsltTransformError(0, style, host, "Failed to compile the expression '%s' in an AVT.\n", ex);
                erro_comp(style);
            }
            a->partes[a->n] = ex;
            a->comps[a->n++] = c;
            p = e + 1;
            continue;
        }
        xml13_buf_ch(&lit, (char)*p);
        p++;
    }
    if (lit.n) {
        if (a->n + 1 > cap) {
            cap++;
            a->partes = xml13_realloc_seguro(a->partes, (size_t)cap * sizeof *a->partes);
            a->comps = xml13_realloc_seguro(a->comps, (size_t)cap * sizeof *a->comps);
        }
        a->partes[a->n] = xml13_strndup(lit.p, lit.n);
        a->comps[a->n++] = 0;
    }
    free(lit.p);
    a->nsList = host ? copia_ns(host, &a->nsNr) : 0;
    xslt13_priv *pv = xslt13_priv_de(style);
    if (pv) { a->next = pv->avts; pv->avts = a; }
    return a;
}
void xsltCompileAttr(xsltStylesheetPtr style, xmlAttrPtr attr) {
    if (!style || !attr || !attr->children || attr->psvi) return;
    xmlChar *v = L.NodeListGetString(attr->doc, attr->children, 1);
    if (!v) return;
    attr->psvi = avt_compila(style, v, attr->parent);
    xml13_free(v);
}

/* ================================================================ precomputação */
static void precomp_livre(xsltElemPreCompPtr c) {
    if (!c) return;
    if (c->type == 0) {
        xslt13_lre *l = (xslt13_lre *)c;
        xml13_free(l->ns);
        xml13_free(l->usar_conjuntos);
        xml13_free(l);
        return;
    }
    if (c->type == XSLT_FUNC_EXTENSION) { xml13_free(c); return; }
    xsltStylePreCompPtr s = (xsltStylePreCompPtr)c;
    if (s->comp) L.XPFreeCompExpr(s->comp);
    if (s->numdata.countPat) xsltFreeCompMatchList(s->numdata.countPat);
    if (s->numdata.fromPat) xsltFreeCompMatchList(s->numdata.fromPat);
    if (s->locale) xsltFreeLocale(s->locale);
    xml13_free(s->nsList);
    xml13_free(s);
}
void xsltFreeStylePreComps(xsltStylesheetPtr style) {
    if (!style) return;
    xsltElemPreCompPtr c = style->preComps;
    while (c) {
        xsltElemPreCompPtr n = c->next;
        if (c->type == XSLT_FUNC_EXTENSION && c->free) c->free(c);
        else precomp_livre(c);
        c = n;
    }
    style->preComps = 0;
}
/* QName do XML Namespaces (versão compacta: sem os caracteres proibidos e sem começo numérico) */
static int qname_valido(const xmlChar *q) {
    if (!q || !*q || *q == ':') return 0;
    if ((*q >= '0' && *q <= '9') || *q == '-' || *q == '.') return 0;
    int dp = 0;
    for (const xmlChar *p = q; *p; p++) {
        if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '{' || *p == '}' || *p == '/' || *p == '"' ||
            *p == '\'' || *p == '<' || *p == '>' || *p == '=' || *p == '&')
            return 0;
        if (*p == ':') {
            if (dp || !p[1] || (p[1] >= '0' && p[1] <= '9') || p[1] == '-' || p[1] == '.') return 0;
            dp = 1;
        }
    }
    return 1;
}
static xsltStylePreCompPtr nova_precomp(xsltStylesheetPtr style, xmlNodePtr inst, xsltStyleType t,
                                        xsltTransformFunction f) {
    xsltStylePreCompPtr c = xml13_malloc(sizeof *c);
    if (!c) { xsltTransformError(0, style, inst, "xsltNewStylePreComp : malloc failed\n"); erro_comp(style); return 0; }
    memset(c, 0, sizeof *c);
    c->type = t;
    c->func = f;
    c->inst = inst;
    c->nsList = copia_ns(inst, &c->nsNr);
    c->next = style->preComps;
    style->preComps = (xsltElemPreCompPtr)c;
    inst->psvi = c;
    return c;
}
/* atributo estático: dict, ou NULL (com *avt=1) quando tem { */
static const xmlChar *estatico(xsltStylesheetPtr style, xmlNodePtr inst, const char *nome, int *tem, int *avt) {
    int f = 0;
    const xmlChar *v = xsltEvalStaticAttrValueTemplate(style, inst, (const xmlChar *)nome, 0, &f);
    if (tem) *tem = f;
    if (avt) *avt = f && !v;
    return v;
}
static xmlXPathCompExprPtr compila_attr(xsltStylesheetPtr style, xmlNodePtr inst, const char *nome,
                                        const xmlChar **texto, int obrigatorio) {
    xmlChar *v = xslt13_attr(inst, nome);
    if (!v) {
        if (obrigatorio) {
            xsltTransformError(0, style, inst, "xsl:%s : %s is missing\n", inst->name, nome);
            erro_comp(style);
        }
        if (texto) *texto = 0;
        return 0;
    }
    if (texto) *texto = xslt13_dict(style, v);
    xmlXPathCompExprPtr c = xsltXPathCompile(style, v);
    if (!c) {
        xsltTransformError(0, style, inst, "xsl:%s : could not compile %s expression '%s'\n", inst->name, nome, v);
        erro_comp(style);
    }
    xml13_free(v);
    return c;
}
static void nome_qname(xsltStylesheetPtr style, xmlNodePtr inst, const char *attr, const xmlChar **nome,
                       const xmlChar **uri, int obrigatorio) {
    xmlChar *v = xslt13_attr(inst, attr);
    *nome = 0;
    if (uri) *uri = 0;
    if (!v) {
        if (obrigatorio) {
            xsltTransformError(0, style, inst, "xsl:%s : %s attribute missing\n", inst->name, attr);
            erro_comp(style);
        }
        return;
    }
    const xmlChar *u = 0;
    xmlChar *loc = xslt13_qname(style, inst, v, &u);
    *nome = xslt13_dict(style, loc);
    if (uri) *uri = u;
    xml13_free(loc);
    xml13_free(v);
}

void xsltStylePreCompute(xsltStylesheetPtr style, xmlNodePtr inst) {
    if (!style || !inst || inst->type != XML_ELEMENT_NODE) return;
    if (!eh_xslt_ns(inst->ns)) {
        xsltElemPreCompPtr e = xsltPreComputeExtModuleElement(style, inst);
        inst->psvi = e ? (void *)e : (void *)xsltExtMarker;
        return;
    }
    const char *n = (const char *)inst->name;
    xsltStylePreCompPtr c = 0;
    int avt = 0, tem = 0;
    if (!strcmp(n, "apply-templates")) {
        c = nova_precomp(style, inst, XSLT_FUNC_APPLYTEMPLATES, xsltApplyTemplates);
        if (!c) return;
        c->comp = compila_attr(style, inst, "select", &c->select, 0);
        nome_qname(style, inst, "mode", &c->mode, &c->modeURI, 0);
    } else if (!strcmp(n, "apply-imports")) {
        c = nova_precomp(style, inst, XSLT_FUNC_APPLYIMPORTS, xsltApplyImports);
    } else if (!strcmp(n, "call-template")) {
        c = nova_precomp(style, inst, XSLT_FUNC_CALLTEMPLATE, xsltCallTemplate);
        if (!c) return;
        nome_qname(style, inst, "name", &c->name, &c->ns, 1);
        c->has_name = c->name != 0;
        c->has_ns = c->ns != 0;
    } else if (!strcmp(n, "value-of")) {
        c = nova_precomp(style, inst, XSLT_FUNC_VALUEOF, xsltValueOf);
        if (!c) return;
        c->comp = compila_attr(style, inst, "select", &c->select, 1);
        xmlChar *d = xslt13_attr(inst, "disable-output-escaping");
        if (d) {
            if (!strcmp((const char *)d, "yes")) c->noescape = 1;
            else if (strcmp((const char *)d, "no")) {
                xsltTransformError(0, style, inst, "xsl:value-of : disable-output-escaping allows only yes or no\n");
                style->warnings++;
            }
            xml13_free(d);
        }
    } else if (!strcmp(n, "copy-of")) {
        c = nova_precomp(style, inst, XSLT_FUNC_COPYOF, xsltCopyOf);
        if (!c) return;
        c->comp = compila_attr(style, inst, "select", &c->select, 1);
    } else if (!strcmp(n, "for-each")) {
        c = nova_precomp(style, inst, XSLT_FUNC_FOREACH, xsltForEach);
        if (!c) return;
        c->comp = compila_attr(style, inst, "select", &c->select, 1);
    } else if (!strcmp(n, "if") || !strcmp(n, "when")) {
        int eh_if = n[0] == 'i';
        c = nova_precomp(style, inst, eh_if ? XSLT_FUNC_IF : XSLT_FUNC_WHEN, eh_if ? xsltIf : 0);
        if (!c) return;
        c->comp = compila_attr(style, inst, "test", &c->test, 1);
    } else if (!strcmp(n, "choose")) {
        c = nova_precomp(style, inst, XSLT_FUNC_CHOOSE, xsltChoose);
    } else if (!strcmp(n, "copy")) {
        c = nova_precomp(style, inst, XSLT_FUNC_COPY, xsltCopy);
        if (!c) return;
        c->use = xsltGetCNsProp(style, inst, (const xmlChar *)"use-attribute-sets", 0);
        c->has_use = c->use != 0;
    } else if (!strcmp(n, "text")) {
        c = nova_precomp(style, inst, XSLT_FUNC_TEXT, xsltText);
        if (!c) return;
        xmlChar *d = xslt13_attr(inst, "disable-output-escaping");
        if (d) {
            if (!strcmp((const char *)d, "yes")) c->noescape = 1;
            else if (strcmp((const char *)d, "no")) {
                xsltTransformError(0, style, inst, "xsl:text: disable-output-escaping allows only yes or no\n");
                style->warnings++;
            }
            xml13_free(d);
        }
    } else if (!strcmp(n, "element") || !strcmp(n, "attribute")) {
        int el = n[0] == 'e';
        c = nova_precomp(style, inst, el ? XSLT_FUNC_ELEMENT : XSLT_FUNC_ATTRIBUTE, el ? xsltElement : xsltAttribute);
        if (!c) return;
        c->name = estatico(style, inst, "name", &tem, &avt);
        c->has_name = tem;
        if (!tem) {
            xsltTransformError(0, style, inst, "xsl:%s : name is missing\n", n);
            erro_comp(style);
        }
        c->ns = estatico(style, inst, "namespace", &tem, &avt);
        c->has_ns = tem;
        if (c->name && !qname_valido(c->name)) {
            xsltTransformError(0, style, inst, "xsl:%s: The value '%s' of the attribute 'name' is not a valid QName.\n", n,
                               c->name);
            erro_comp(style);
        } else if (c->name && !c->has_ns) {
            const char *dp = strchr((const char *)c->name, ':');
            if (dp) {
                xmlChar *pre = xml13_strndup((const char *)c->name, (size_t)(dp - (const char *)c->name));
                if (!L.SearchNs(inst->doc, inst, pre)) {
                    xsltTransformError(0, style, inst,
                                       "xsl:%s: The prefixed QName '%s' has no namespace binding in scope in the stylesheet; this is an error, since the namespace was not specified by the instruction itself.\n",
                                       n, c->name);
                    erro_comp(style);
                }
                xml13_free(pre);
            }
        }
        if (el) {
            c->use = xsltGetCNsProp(style, inst, (const xmlChar *)"use-attribute-sets", 0);
            c->has_use = c->use != 0;
        }
    } else if (!strcmp(n, "comment")) {
        c = nova_precomp(style, inst, XSLT_FUNC_COMMENT, xsltComment);
    } else if (!strcmp(n, "processing-instruction")) {
        c = nova_precomp(style, inst, XSLT_FUNC_PI, xsltProcessingInstruction);
        if (!c) return;
        c->name = estatico(style, inst, "name", &tem, &avt);
        c->has_name = tem;
        if (!tem) {
            xsltTransformError(0, style, inst, "xsl:processing-instruction : name is missing\n");
            erro_comp(style);
        }
    } else if (!strcmp(n, "number")) {
        c = nova_precomp(style, inst, XSLT_FUNC_NUMBER, xsltNumber);
        if (!c) return;
        c->numdata.doc = inst->doc;
        c->numdata.node = inst;
        c->numdata.value = xsltGetCNsProp(style, inst, (const xmlChar *)"value", 0);
        if (c->numdata.value) c->comp = xsltXPathCompile(style, c->numdata.value);
        c->numdata.format = estatico(style, inst, "format", &c->numdata.has_format, &avt);
        if (c->numdata.has_format && !c->numdata.format) c->numdata.format = 0;
        c->numdata.count = xsltGetCNsProp(style, inst, (const xmlChar *)"count", 0);
        if (c->numdata.count) c->numdata.countPat = xsltCompilePattern(c->numdata.count, inst->doc, inst, style, 0);
        c->numdata.from = xsltGetCNsProp(style, inst, (const xmlChar *)"from", 0);
        if (c->numdata.from) c->numdata.fromPat = xsltCompilePattern(c->numdata.from, inst->doc, inst, style, 0);
        const xmlChar *lv = xsltGetCNsProp(style, inst, (const xmlChar *)"level", 0);
        if (lv && strcmp((const char *)lv, "single") && strcmp((const char *)lv, "multiple") && strcmp((const char *)lv, "any")) {
            xsltTransformError(0, style, inst, "xsl:number : invalid value %s for level\n", lv);
            style->warnings++;
            lv = 0;
        }
        c->numdata.level = lv;
        const xmlChar *gs = xsltGetCNsProp(style, inst, (const xmlChar *)"grouping-separator", 0);
        const xmlChar *gz = xsltGetCNsProp(style, inst, (const xmlChar *)"grouping-size", 0);
        if (gs && gz) {
            int len = (int)strlen((const char *)gs);
            c->numdata.groupingCharacter = xsltGetUTF8Char(gs, &len);
            c->numdata.groupingCharacterLen = len;
            c->numdata.digitsPerGroup = atoi((const char *)gz);
            if (c->numdata.groupingCharacter < 0) c->numdata.groupingCharacter = 0;
        }
    } else if (!strcmp(n, "sort")) {
        c = nova_precomp(style, inst, XSLT_FUNC_SORT, xsltSort);
        if (!c) return;
        c->comp = compila_attr(style, inst, "select", &c->select, 0);
        if (!c->select) {
            c->select = xslt13_dict(style, (const xmlChar *)".");
            c->comp = L.XPCompile((const xmlChar *)".");
        }
        c->stype = estatico(style, inst, "data-type", &c->has_stype, &avt);
        if (c->stype) {
            if (!strcmp((const char *)c->stype, "number")) c->number = 1;
            else if (strcmp((const char *)c->stype, "text")) {
                xsltTransformError(0, style, inst, "xsltSortComp: no support for data-type = %s\n", c->stype);
                style->warnings++;
            }
        }
        c->order = estatico(style, inst, "order", &c->has_order, &avt);
        if (c->order) {
            if (!strcmp((const char *)c->order, "descending")) c->descending = 1;
            else if (strcmp((const char *)c->order, "ascending")) {
                xsltTransformError(0, style, inst, "xsltSortComp: invalid value %s for order\n", c->order);
                style->warnings++;
            }
        }
        c->case_order = estatico(style, inst, "case-order", &tem, &avt);
        if (c->case_order && !strcmp((const char *)c->case_order, "lower-first")) c->lower_first = 1;
        c->lang = estatico(style, inst, "lang", &c->has_lang, &avt);
        if (c->lang) c->locale = xsltNewLocale(c->lang);
    } else if (!strcmp(n, "variable") || !strcmp(n, "param") || !strcmp(n, "with-param")) {
        xsltStyleType t = n[0] == 'v' ? XSLT_FUNC_VARIABLE : n[0] == 'p' ? XSLT_FUNC_PARAM : XSLT_FUNC_WITHPARAM;
        c = nova_precomp(style, inst, t, 0);
        if (!c) return;
        nome_qname(style, inst, "name", &c->name, &c->ns, 1);
        c->has_name = c->name != 0;
        c->has_ns = c->ns != 0;
        c->comp = compila_attr(style, inst, "select", &c->select, 0);
        if (c->select && inst->children) {
            xsltTransformError(0, style, inst, "XSLT-variable: The attribute 'select' of xsl:%s and the content are mutually exclusive.\n", n);
            style->warnings++;
        }
    } else if (!strcmp(n, "message")) {
        /* sem precomputação: os atributos são lidos na execução, como no libxslt */
        inst->psvi = 0;
    } else if (!strcmp(n, "document")) {
        xsltElemPreCompPtr d = xsltDocumentComp(style, inst, xsltDocumentElem);
        inst->psvi = d;
    } else if (!strcmp(n, "otherwise") || !strcmp(n, "fallback")) {
        inst->psvi = 0;
    } else {
        inst->psvi = 0;
        if (!style->forwards_compatible) {
            xsltTransformError(0, style, inst, "xsltStylePreCompute: unknown xsl:%s\n", inst->name);
            style->warnings++;
        }
    }
}

xsltElemPreCompPtr xsltDocumentComp(xsltStylesheetPtr style, xmlNodePtr inst, xsltTransformFunction function) {
    if (!style || !inst) return 0;
    xsltStylePreCompPtr c = xml13_malloc(sizeof *c);
    if (!c) return 0;
    memset(c, 0, sizeof *c);
    c->type = XSLT_FUNC_DOCUMENT;
    c->func = function;
    c->inst = inst;
    c->nsList = copia_ns(inst, &c->nsNr);
    c->ver11 = eh_xslt_ns(inst->ns);
    int tem = 0, avt = 0;
    if (inst->ns && inst->ns->href && !strcmp((const char *)inst->ns->href, (const char *)XSLT_XALAN_NAMESPACE)) {
        /* xalan:redirect usa select (XPath) ou file */
        c->comp = compila_attr(style, inst, "select", &c->select, 0);
        if (!c->comp) c->filename = estatico(style, inst, "file", &tem, &avt);
    } else {
        c->filename = estatico(style, inst, "href", &tem, &avt);
        if (!tem) c->filename = estatico(style, inst, "file", &tem, &avt);
    }
    c->has_filename = tem || c->comp;
    if (!c->has_filename) {
        xsltTransformError(0, style, inst, "xsltDocumentComp: href/URI-Reference not found\n");
        style->warnings++;
    }
    c->next = style->preComps;
    style->preComps = (xsltElemPreCompPtr)c;
    return (xsltElemPreCompPtr)c;
}

/* prefixos excluídos/extensão de um elemento (atributos xsl:* num LRE, sem ns no xsl:stylesheet) */
static int lista_tem_href(xmlNodePtr el, const char *attr, int no_xsl, const xmlChar *href) {
    xmlChar *v = no_xsl ? xslt13_attr(el, attr) : xsltGetNsProp(el, (const xmlChar *)attr, XSLT_NAMESPACE);
    if (!v) return 0;
    int r = 0;
    char *p = (char *)v;
    while (*p && !r) {
        while (espaco(*p)) p++;
        char *ini = p;
        while (*p && !espaco(*p)) p++;
        if (p == ini) break;
        char sv = *p;
        *p = 0;
        xmlNsPtr ns = L.SearchNs(el->doc, el, strcmp(ini, "#default") ? (const xmlChar *)ini : 0);
        if (ns && xslt13_streq(ns->href, href)) r = 1;
        *p = sv;
    }
    xml13_free(v);
    return r;
}
int xslt13_eh_ext(xsltStylesheetPtr style, xmlNodePtr inst) {
    if (!inst || !inst->ns || !inst->ns->href || eh_xslt_ns(inst->ns)) return 0;
    const xmlChar *h = inst->ns->href;
    for (xsltStylesheetPtr s = style; s; s = s->parent) if (xsltCheckExtURI(s, h)) return 1;
    for (xmlNodePtr e = inst; e && e->type == XML_ELEMENT_NODE; e = e->parent) {
        if (xslt13_eh_xsl(e, "stylesheet") || xslt13_eh_xsl(e, "transform")) break;
        if (!eh_xslt_ns(e->ns) && lista_tem_href(e, "extension-element-prefixes", 0, h)) return 1;
    }
    return 0;
}
int xslt13_excluido(xsltStylesheetPtr style, xmlNodePtr lre, const xmlChar *href) {
    if (!href) return 0;
    if (!strcmp((const char *)href, (const char *)XSLT_NAMESPACE)) return 1;
    for (xsltStylesheetPtr s = style; s; s = s->parent) {
        for (int i = 0; i < s->exclPrefixNr; i++) if (xslt13_streq(s->exclPrefixTab[i], href)) return 1;
        if (xsltCheckExtURI(s, href)) return 1;
    }
    for (xmlNodePtr e = lre; e && e->type == XML_ELEMENT_NODE; e = e->parent) {
        if (xslt13_eh_xsl(e, "stylesheet") || xslt13_eh_xsl(e, "transform")) break;
        if (eh_xslt_ns(e->ns)) continue;
        if (lista_tem_href(e, "exclude-result-prefixes", 0, href) || lista_tem_href(e, "extension-element-prefixes", 0, href))
            return 1;
    }
    return 0;
}
static void lre_precomp(xsltStylesheetPtr style, xmlNodePtr el) {
    xslt13_lre *l = xml13_malloc(sizeof *l);
    if (!l) return;
    memset(l, 0, sizeof *l);
    l->inst = el;
    l->free = precomp_livre;
    int nr = 0;
    xmlNsPtr *todos = copia_ns(el, &nr);
    if (todos) {
        l->ns = xml13_malloc((size_t)(nr + 1) * sizeof *l->ns);
        for (int i = 0; i < nr; i++)
            if (l->ns && !xslt13_excluido(style, el, todos[i]->href)) l->ns[l->nns++] = todos[i];
        xml13_free(todos);
    }
    l->usar_conjuntos = xsltGetNsProp(el, (const xmlChar *)"use-attribute-sets", XSLT_NAMESPACE);
    l->next = style->preComps;
    style->preComps = (xsltElemPreCompPtr)l;
    el->psvi = l;
    for (xmlAttrPtr a = el->properties; a; a = a->next) {
        a->psvi = 0;
        if (!eh_xslt_ns(a->ns)) xsltCompileAttr(style, a);
    }
}
static void precomputa_arvore(xsltStylesheetPtr style, xmlNodePtr cur) {
    for (; cur; cur = cur->next) {
        if (cur->type != XML_ELEMENT_NODE) continue;
        cur->psvi = 0;
        if (eh_xslt_ns(cur->ns)) {
            xsltStylePreCompute(style, cur);
            if (strcmp((const char *)cur->name, "text")) precomputa_arvore(style, cur->children);
        } else if (xslt13_eh_ext(style, cur)) {
            xsltStylePreCompute(style, cur);
            precomputa_arvore(style, cur->children);
        } else {
            lre_precomp(style, cur);
            precomputa_arvore(style, cur->children);
        }
    }
}
void xsltParseTemplateContent(xsltStylesheetPtr style, xmlNodePtr templ) {
    if (!style || !templ) return;
    precomputa_arvore(style, templ->children);
}

/* limpa os psvi de um documento que volta ao chamador */
static void limpa_psvi(xmlNodePtr n) {
    for (; n; n = n->next) {
        if (n->type == XML_ELEMENT_NODE) {
            n->psvi = 0;
            for (xmlAttrPtr a = n->properties; a; a = a->next) a->psvi = 0;
            limpa_psvi(n->children);
        }
    }
}

/* ================================================================ pré-processamento do stylesheet */
static int preserva(xmlNodePtr el) {
    for (; el && el->type == XML_ELEMENT_NODE; el = el->parent)
        for (xmlAttrPtr a = el->properties; a; a = a->next)
            if (a->ns && xslt13_streq(a->ns->href, XML_XML_NAMESPACE) && !strcmp((const char *)a->name, "space")) {
                xmlChar *v = L.NodeListGetString(el->doc, a->children, 1);
                int r = v && !strcmp((const char *)v, "preserve");
                xml13_free(v);
                return r;
            }
    return 0;
}
static void preprocessa(xmlNodePtr cur) {
    while (cur) {
        xmlNodePtr prox = cur->next;
        if (cur->type == XML_COMMENT_NODE || cur->type == XML_PI_NODE) {
            L.UnlinkNode(cur);
            L.FreeNode(cur);
        } else if (cur->type == XML_TEXT_NODE || cur->type == XML_CDATA_SECTION_NODE) {
            xmlNodePtr pai = cur->parent;
            if (xslt13_whitespace(cur->content) && pai && !xslt13_eh_xsl(pai, "text") && !preserva(pai)) {
                L.UnlinkNode(cur);
                L.FreeNode(cur);
            }
        } else if (cur->type == XML_ELEMENT_NODE) {
            preprocessa(cur->children);
        }
        cur = prox;
    }
}

/* ================================================================ stylesheet */
static xsltDecimalFormatPtr novo_formato(const xmlChar *nsUri, xmlChar *name) {
    xsltDecimalFormatPtr f = xml13_malloc(sizeof *f);
    if (!f) return 0;
    memset(f, 0, sizeof *f);
    f->name = name;
    f->nsUri = nsUri;
    f->digit = xml13_strdup("#");
    f->patternSeparator = xml13_strdup(";");
    f->minusSign = xml13_strdup("-");
    f->infinity = xml13_strdup("Infinity");
    f->noNumber = xml13_strdup("NaN");
    f->decimalPoint = xml13_strdup(".");
    f->grouping = xml13_strdup(",");
    f->percent = xml13_strdup("%");
    f->permille = xml13_strdup("\xe2\x80\xb0");
    f->zeroDigit = xml13_strdup("0");
    return f;
}
static void formatos_livre(xsltDecimalFormatPtr f) {
    while (f) {
        xsltDecimalFormatPtr n = f->next;
        xml13_free(f->name); xml13_free(f->digit); xml13_free(f->patternSeparator); xml13_free(f->minusSign);
        xml13_free(f->infinity); xml13_free(f->noNumber); xml13_free(f->decimalPoint); xml13_free(f->grouping);
        xml13_free(f->percent); xml13_free(f->permille); xml13_free(f->zeroDigit);
        xml13_free(f);
        f = n;
    }
}
xsltStylesheetPtr xsltNewStylesheet(void) {
    xsltInitGlobals();
    xsltStylesheetPtr s = xml13_malloc(sizeof *s);
    if (!s) { xsltTransformError(0, 0, 0, "xsltNewStylesheet : malloc failed\n"); return 0; }
    memset(s, 0, sizeof *s);
    s->omitXmlDeclaration = -1;
    s->standalone = -1;
    s->indent = -1;
    s->decimalFormat = novo_formato(0, 0);
    s->internalized = 1;
    s->dict = L.DictCreate();
    xslt13_priv_de(s);
    xsltInit();
    return s;
}
int xsltAllocateExtra(xsltStylesheetPtr style) { return style ? style->extrasNr++ : -1; }

static void livra_lista_estilos(xsltStylesheetPtr s) {
    while (s) {
        xsltStylesheetPtr n = s->next;
        xsltFreeStylesheet(s);
        s = n;
    }
}
static void livra_aset(void *p, const xmlChar *n) {
    (void)n;
    xslt13_aset *a = p;
    if (!a) return;
    xml13_free(a->attrs);
    xml13_free(a->usos);
    xml13_free(a);
}
void xsltFreeAttributeSetsHashes(xsltStylesheetPtr style) {
    if (!style || !style->attributeSets) return;
    L.HashFree(style->attributeSets, livra_aset);
    style->attributeSets = 0;
}
void xsltFreeNamespaceAliasHashes(xsltStylesheetPtr style) {
    if (!style || !style->nsAliases) return;
    L.HashFree(style->nsAliases, 0);
    style->nsAliases = 0;
}
void xsltFreeKeys(xsltStylesheetPtr style) {
    if (!style) return;
    xsltKeyDefPtr k = style->keys;
    while (k) {
        xsltKeyDefPtr n = k->next;
        xml13_free(k->name); xml13_free(k->nameURI); xml13_free(k->match); xml13_free(k->use);
        if (k->comp) L.XPFreeCompExpr(k->comp);
        if (k->usecomp) L.XPFreeCompExpr(k->usecomp);
        xml13_free(k->nsList);
        xml13_free(k);
        k = n;
    }
    style->keys = 0;
}
void xsltFreeDocumentKeys(xsltDocumentPtr doc) {
    if (!doc) return;
    xsltKeyTablePtr t = doc->keys;
    while (t) {
        xsltKeyTablePtr n = t->next;
        xml13_free(t->name);
        xml13_free(t->nameURI);
        if (t->keys) L.HashFree(t->keys, (void (*)(void *, const xmlChar *))(void *)L.XPFreeNodeSet);
        xml13_free(t);
        t = n;
    }
    doc->keys = 0;
    doc->nbKeysComputed = 0;
}
void xsltFreeStyleDocuments(xsltStylesheetPtr style) {
    if (!style) return;
    xsltDocumentPtr d = style->docList;
    while (d) {
        xsltDocumentPtr n = d->next;
        xsltFreeDocumentKeys(d);
        if (!d->main && d->doc) L.FreeDoc(d->doc);
        xml13_free(d);
        d = n;
    }
    style->docList = 0;
}
xsltDocumentPtr xsltNewStyleDocument(xsltStylesheetPtr style, xmlDocPtr doc) {
    xsltDocumentPtr d = xml13_malloc(sizeof *d);
    if (!d) { xsltTransformError(0, style, (xmlNodePtr)doc, "xsltNewStyleDocument : malloc failed\n"); return 0; }
    memset(d, 0, sizeof *d);
    d->doc = doc;
    if (style) { d->next = style->docList; style->docList = d; }
    return d;
}
xsltDocumentPtr xsltLoadStyleDocument(xsltStylesheetPtr style, const xmlChar *URI) {
    if (!style || !URI) return 0;
    xsltSecurityPrefsPtr sec = xsltGetDefaultSecurityPrefs();
    if (sec && !xsltCheckRead(sec, 0, URI)) {
        xsltTransformError(0, 0, 0, "xsltLoadStyleDocument: read rights for %s denied\n", URI);
        return 0;
    }
    for (xsltDocumentPtr d = style->docList; d; d = d->next)
        if (d->doc && xslt13_streq(d->doc->URL, URI)) return d;
    xmlDocPtr doc = xsltDocDefaultLoader(URI, style->dict, XSLT_PARSE_OPTIONS, style, XSLT_LOAD_STYLESHEET);
    if (!doc) return 0;
    return xsltNewStyleDocument(style, doc);
}

void xsltFreeStylesheet(xsltStylesheetPtr style) {
    if (!style) return;
    xsltFreeKeys(style);
    xsltShutdownExts(style);
    xsltFreeExts(style);
    xsltFreeTemplateHashes(style);
    formatos_livre(style->decimalFormat);
    templ_livre(style->templates);
    xsltFreeAttributeSetsHashes(style);
    xsltFreeNamespaceAliasHashes(style);
    xsltFreeStylePreComps(style);
    xsltFreeStyleDocuments(style);
    if (style->variables) xsltFreeStackElemList(style->variables);
    if (style->cdataSection) L.HashFree(style->cdataSection, 0);
    if (style->stripSpaces) L.HashFree(style->stripSpaces, 0);
    if (style->nsHash) L.HashFree(style->nsHash, 0);
    xml13_free(style->exclPrefixTab);
    xml13_free(style->method); xml13_free(style->methodURI); xml13_free(style->version); xml13_free(style->encoding);
    xml13_free(style->doctypePublic); xml13_free(style->doctypeSystem); xml13_free(style->mediaType);
    if (style->doc) L.FreeDoc(style->doc);
    livra_lista_estilos(style->imports);
    xslt13_priv *p = style->attVTs;
    if (p) {
        xsltFreeAVTList(p->avts);
        xml13_free(p);
    }
    if (style->dict) L.DictFree(style->dict);
    memset(style, 0, sizeof *style);
    xml13_free(style);
}

/* ---- xsl:output (e as mesmas propriedades no xsl:document) */
static void troca(xmlChar **campo, xmlChar *v) { xml13_free(*campo); *campo = v; }
static int sim_nao(xsltStylesheetPtr style, xmlNodePtr cur, const char *nome, int *campo) {
    xmlChar *v = xslt13_attr(cur, nome);
    if (!v) return 0;
    if (!strcmp((const char *)v, "yes")) *campo = 1;
    else if (!strcmp((const char *)v, "no")) *campo = 0;
    else {
        xsltTransformError(0, style, cur, "invalid value for %s: %s\n", nome, v);
        if (style) style->errors++;
    }
    xml13_free(v);
    return 1;
}
void xslt13_saida_props(xsltStylesheetPtr style, xmlNodePtr cur) {
    xmlChar *v;
    if ((v = xslt13_attr(cur, "version"))) troca(&style->version, v);
    if ((v = xslt13_attr(cur, "encoding"))) troca(&style->encoding, v);
    if ((v = xslt13_attr(cur, "method"))) {
        const xmlChar *uri = 0;
        xmlChar *loc = xslt13_qname(style, cur, v, &uri);
        xml13_free(v);
        troca(&style->methodURI, uri ? xml13_strdup((const char *)uri) : 0);
        if (!uri && loc && strcmp((const char *)loc, "xml") && strcmp((const char *)loc, "html") &&
            strcmp((const char *)loc, "xhtml") && strcmp((const char *)loc, "text")) {
            xsltTransformError(0, style, cur, "invalid value for method: %s\n", loc);
            style->errors++;
            xml13_free(loc);
        } else troca(&style->method, loc);
    }
    if ((v = xslt13_attr(cur, "doctype-system"))) troca(&style->doctypeSystem, v);
    if ((v = xslt13_attr(cur, "doctype-public"))) troca(&style->doctypePublic, v);
    sim_nao(style, cur, "standalone", &style->standalone);
    sim_nao(style, cur, "indent", &style->indent);
    sim_nao(style, cur, "omit-xml-declaration", &style->omitXmlDeclaration);
    if ((v = xslt13_attr(cur, "media-type"))) troca(&style->mediaType, v);
    if ((v = xslt13_attr(cur, "cdata-section-elements"))) {
        if (!style->cdataSection) style->cdataSection = L.HashCreate(10);
        char *p = (char *)v;
        while (*p && style->cdataSection) {
            while (espaco(*p)) p++;
            char *ini = p;
            while (*p && !espaco(*p)) p++;
            if (p == ini) break;
            char sv = *p;
            *p = 0;
            const xmlChar *uri = 0;
            xmlChar *loc = xslt13_qname(style, cur, (const xmlChar *)ini, &uri);
            if (!uri) {
                xmlNsPtr dn = L.SearchNs(cur->doc, cur, 0);
                if (dn) uri = xslt13_dict(style, dn->href);
            }
            if (loc) L.HashAddEntry2(style->cdataSection, loc, uri, (void *)"cdata");
            xml13_free(loc);
            *p = sv;
        }
        xml13_free(v);
    }
}
void xsltParseStylesheetOutput(xsltStylesheetPtr style, xmlNodePtr cur) {
    if (!style || !cur) return;
    xslt13_saida_props(style, cur);
}

/* ---- strip-space / preserve-space */
static void espacos(xsltStylesheetPtr style, xmlNodePtr cur, const char *valor) {
    xmlChar *v = xslt13_attr(cur, "elements");
    if (!v) {
        xsltTransformError(0, style, cur, "xsltParseStylesheetStripSpace: missing elements attribute\n");
        style->warnings++;
        return;
    }
    if (!style->stripSpaces) style->stripSpaces = L.HashCreate(10);
    char *p = (char *)v;
    while (*p && style->stripSpaces) {
        while (espaco(*p)) p++;
        char *ini = p;
        while (*p && !espaco(*p)) p++;
        if (p == ini) break;
        char sv = *p;
        *p = 0;
        if (!strcmp(ini, "*")) style->stripAll = valor[0] == 's' ? 1 : -1;
        else {
            const xmlChar *uri = 0;
            xmlChar *loc = xslt13_qname(style, cur, (const xmlChar *)ini, &uri);
            if (loc) L.HashUpdateEntry2(style->stripSpaces, xslt13_dict(style, loc), uri, (void *)valor, 0);
            xml13_free(loc);
        }
        *p = sv;
    }
    xml13_free(v);
}

/* ---- xsl:key */
int xsltAddKey(xsltStylesheetPtr style, const xmlChar *name, const xmlChar *nameURI, const xmlChar *match,
               const xmlChar *use, xmlNodePtr inst) {
    if (!style || !name || !match || !use) return -1;
    xsltKeyDefPtr k = xml13_malloc(sizeof *k);
    if (!k) return -1;
    memset(k, 0, sizeof *k);
    k->name = xml13_strdup((const char *)name);
    k->nameURI = nameURI ? xml13_strdup((const char *)nameURI) : 0;
    k->match = xml13_strdup((const char *)match);
    k->use = xml13_strdup((const char *)use);
    k->inst = inst;
    k->nsList = inst ? copia_ns(inst, &k->nsNr) : 0;
    /* o pattern vira //alt1 | //alt2 ... avaliado a partir da raiz */
    xml13_buf b = {0};
    const xmlChar *p = match;
    for (;;) {
        const xmlChar *fim;
        int n = proxima_alt(p, &fim);
        const xmlChar *ini = p;
        while (n > 0 && espaco(*ini)) { ini++; n--; }
        if (b.n) xml13_buf_str(&b, " | ");
        if (n > 0 && !(ini[0] == '/' || !strncmp((const char *)ini, "id(", 3) || !strncmp((const char *)ini, "key(", 4)))
            xml13_buf_str(&b, "//");
        xml13_buf_put(&b, (const char *)ini, (size_t)n);
        if (!*fim) break;
        p = fim + 1;
    }
    xml13_buf_ch(&b, 0);
    k->comp = b.p ? L.XPCompile((const xmlChar *)b.p) : 0;
    free(b.p);
    k->usecomp = L.XPCompile(use);
    if (!k->comp || !k->usecomp) {
        xsltTransformError(0, style, inst, "xsl:key : XPath compilation failed for key %s\n", name);
        style->errors++;
    }
    xsltKeyDefPtr *pp = (xsltKeyDefPtr *)&style->keys;
    while (*pp) pp = &(*pp)->next;
    *pp = k;
    return 0;
}
static void chave_parse(xsltStylesheetPtr style, xmlNodePtr cur) {
    xmlChar *nome = xslt13_attr(cur, "name"), *match = xslt13_attr(cur, "match"), *use = xslt13_attr(cur, "use");
    if (!nome || !match || !use) {
        xsltTransformError(0, style, cur, "xsl:key : %s is missing\n", !nome ? "name" : !match ? "match" : "use");
        style->errors++;
    } else {
        const xmlChar *uri = 0;
        xmlChar *loc = xslt13_qname(style, cur, nome, &uri);
        xsltAddKey(style, loc, uri, match, use, cur);
        xml13_free(loc);
    }
    xml13_free(nome); xml13_free(match); xml13_free(use);
}

/* ---- xsl:decimal-format */
static void formato_parse(xsltStylesheetPtr style, xmlNodePtr cur) {
    xsltDecimalFormatPtr f = 0;
    xmlChar *nome = xslt13_attr(cur, "name");
    if (!nome) f = style->decimalFormat;
    else {
        const xmlChar *uri = 0;
        xmlChar *loc = xslt13_qname(style, cur, nome, &uri);
        xml13_free(nome);
        if (xsltDecimalFormatGetByQName(style, uri, loc)) {
            xsltTransformError(0, style, cur, "xsltParseStylestyleDecimalFormat: %s already exists\n", loc);
            style->warnings++;
            xml13_free(loc);
            return;
        }
        f = novo_formato(uri, loc);
        if (!f) return;
        f->next = style->decimalFormat->next;
        style->decimalFormat->next = f;
    }
    static const char *const nomes[] = {"decimal-separator", "grouping-separator", "infinity", "minus-sign", "NaN",
                                        "percent", "per-mille", "zero-digit", "digit", "pattern-separator"};
    xmlChar **campos[] = {&f->decimalPoint, &f->grouping, &f->infinity, &f->minusSign, &f->noNumber, &f->percent,
                          &f->permille, &f->zeroDigit, &f->digit, &f->patternSeparator};
    for (int i = 0; i < 10; i++) {
        xmlChar *v = xslt13_attr(cur, nomes[i]);
        if (v) troca(campos[i], v);
    }
}
xsltDecimalFormatPtr xsltDecimalFormatGetByName(xsltStylesheetPtr style, xmlChar *name) {
    if (!style) return 0;
    if (!name) return style->decimalFormat;
    for (xsltStylesheetPtr s = style; s; s = xsltNextImport(s))
        for (xsltDecimalFormatPtr f = s->decimalFormat ? s->decimalFormat->next : 0; f; f = f->next)
            if (f->name && !f->nsUri && !strcmp((const char *)f->name, (const char *)name)) return f;
    return 0;
}
xsltDecimalFormatPtr xsltDecimalFormatGetByQName(xsltStylesheetPtr style, const xmlChar *nsUri, const xmlChar *name) {
    if (!style) return 0;
    if (!name) return style->decimalFormat;
    for (xsltStylesheetPtr s = style; s; s = xsltNextImport(s))
        for (xsltDecimalFormatPtr f = s->decimalFormat ? s->decimalFormat->next : 0; f; f = f->next)
            if (f->name && xslt13_streq(f->name, name) && xslt13_streq(f->nsUri, nsUri)) return f;
    return 0;
}

/* ---- xsl:attribute-set */
static void aset_add(xmlNodePtr **v, int *n, int *cap, xmlNodePtr x) {
    if (*n >= *cap) {
        *cap = *cap ? *cap * 2 : 4;
        *v = xml13_realloc_seguro(*v, (size_t)*cap * sizeof **v);
        if (!*v) { *n = *cap = 0; return; }
    }
    (*v)[(*n)++] = x;
}
void xsltParseStylesheetAttributeSet(xsltStylesheetPtr style, xmlNodePtr cur) {
    if (!style || !cur) return;
    xmlChar *nome = xslt13_attr(cur, "name");
    if (!nome) {
        xsltTransformError(0, style, cur, "xsl:attribute-set : name is missing\n");
        style->errors++;
        return;
    }
    const xmlChar *uri = 0;
    xmlChar *loc = xslt13_qname(style, cur, nome, &uri);
    xml13_free(nome);
    if (!style->attributeSets) style->attributeSets = L.HashCreate(10);
    const xmlChar *dl = xslt13_dict(style, loc);
    xml13_free(loc);
    xslt13_aset *a = style->attributeSets ? L.HashLookup2(style->attributeSets, dl, uri) : 0;
    if (!a) {
        a = xml13_malloc(sizeof *a);
        if (!a) return;
        memset(a, 0, sizeof *a);
        if (style->attributeSets) L.HashAddEntry2(style->attributeSets, dl, uri, a);
    }
    xmlChar *usa = xslt13_attr(cur, "use-attribute-sets");
    if (usa) { aset_add(&a->usos, &a->nusos, &a->capusos, cur); xml13_free(usa); }
    for (xmlNodePtr c = cur->children; c; c = c->next) {
        if (c->type != XML_ELEMENT_NODE) continue;
        if (!xslt13_eh_xsl(c, "attribute")) {
            xsltTransformError(0, style, c, "xsl:attribute-set : unexpected child %s\n", c->name);
            style->errors++;
            continue;
        }
        c->psvi = 0;
        xsltStylePreCompute(style, c);
        precomputa_arvore(style, c->children);
        aset_add(&a->attrs, &a->n, &a->cap, c);
    }
}
xslt13_aset *xslt13_conjunto(xsltStylesheetPtr style, const xmlChar *nome, const xmlChar *uri) {
    if (!style || !style->attributeSets || !nome) return 0;
    return L.HashLookup2(style->attributeSets, nome, uri);
}
/* detecção de ciclos em use-attribute-sets */
static int aset_ciclo(xsltStylesheetPtr princ, const xmlChar *nome, const xmlChar *uri, int prof);
static int usos_ciclo(xsltStylesheetPtr princ, xslt13_aset *a, int prof) {
    for (int i = 0; i < a->nusos; i++) {
        xmlNodePtr el = a->usos[i];
        xmlChar *v = xslt13_attr(el, "use-attribute-sets");
        char *p = (char *)v;
        int r = 0;
        while (p && *p && !r) {
            while (espaco(*p)) p++;
            char *ini = p;
            while (*p && !espaco(*p)) p++;
            if (p == ini) break;
            char sv = *p;
            *p = 0;
            const xmlChar *u = 0;
            xmlChar *loc = xslt13_qname(princ, el, (const xmlChar *)ini, &u);
            r = aset_ciclo(princ, xslt13_dict(princ, loc), u, prof + 1);
            xml13_free(loc);
            *p = sv;
        }
        xml13_free(v);
        if (r) return r;
    }
    return 0;
}
static int aset_ciclo(xsltStylesheetPtr princ, const xmlChar *nome, const xmlChar *uri, int prof) {
    if (prof > 64) return 1;
    for (xsltStylesheetPtr s = princ; s; s = xsltNextImport(s)) {
        xslt13_aset *a = xslt13_conjunto(s, nome, uri);
        if (!a) continue;
        if (a->visitando) return 1;
        a->visitando = 1;
        int r = usos_ciclo(princ, a, prof);
        a->visitando = 0;
        if (r) return r;
    }
    return 0;
}
typedef struct { xsltStylesheetPtr princ; } res_scan;
static void resolve_um(void *payload, void *data, const xmlChar *n1, const xmlChar *n2, const xmlChar *n3) {
    (void)payload; (void)n3;
    res_scan *r = data;
    if (aset_ciclo(r->princ, n1, n2, 0)) {
        xsltGenericError(xsltGenericErrorContext, "xsl:attribute-set : use-attribute-sets recursion detected on %s\n", n1);
        r->princ->errors++;
    }
}
void xsltResolveStylesheetAttributeSet(xsltStylesheetPtr style) {
    if (!style) return;
    res_scan r = {style};
    for (xsltStylesheetPtr s = style; s; s = xsltNextImport(s))
        if (s->attributeSets) L.HashScanFull(s->attributeSets, resolve_um, &r);
}

/* ---- xsl:namespace-alias */
static xmlNs g_sem_ns;
void xsltNamespaceAlias(xsltStylesheetPtr style, xmlNodePtr node) {
    if (!style || !node) return;
    xmlChar *sp = xslt13_attr(node, "stylesheet-prefix"), *rp = xslt13_attr(node, "result-prefix");
    if (!sp) {
        xsltTransformError(0, style, node, "namespace-alias: stylesheet-prefix attribute missing\n");
        style->errors++;
        xml13_free(rp);
        return;
    }
    if (!rp) {
        xsltTransformError(0, style, node, "namespace-alias: result-prefix attribute missing\n");
        style->errors++;
        xml13_free(sp);
        return;
    }
    xmlNsPtr lit = L.SearchNs(node->doc, node, strcmp((const char *)sp, "#default") ? sp : 0);
    xmlNsPtr alvo = L.SearchNs(node->doc, node, strcmp((const char *)rp, "#default") ? rp : 0);
    const xmlChar *lhref = lit ? lit->href : 0;
    if (!lit && strcmp((const char *)sp, "#default")) {
        xsltTransformError(0, style, node, "namespace-alias: prefix %s not bound to any namespace\n", sp);
        style->warnings++;
    } else if (!alvo && strcmp((const char *)rp, "#default")) {
        xsltTransformError(0, style, node, "namespace-alias: prefix %s not bound to any namespace\n", rp);
        style->warnings++;
    } else {
        if (!style->nsAliases) style->nsAliases = L.HashCreate(10);
        if (style->nsAliases)
            L.HashUpdateEntry2(style->nsAliases, lhref ? lhref : (const xmlChar *)"", 0, alvo ? (void *)alvo : (void *)&g_sem_ns, 0);
    }
    xml13_free(sp);
    xml13_free(rp);
}
xmlNsPtr xslt13_alias(xsltStylesheetPtr style, const xmlChar *href, int *sem_ns) {
    if (sem_ns) *sem_ns = 0;
    for (xsltStylesheetPtr s = style; s; s = xsltNextImport(s))
        if (s->nsAliases) {
            xmlNsPtr a = L.HashLookup2(s->nsAliases, href ? href : (const xmlChar *)"", 0);
            if (a) {
                if (a == &g_sem_ns) { if (sem_ns) *sem_ns = 1; return 0; }
                return a;
            }
        }
    return 0;
}

/* ---- variáveis globais e parâmetros */
static void global_parse(xsltStylesheetPtr style, xmlNodePtr cur, xsltStyleType t) {
    cur->psvi = 0;
    xsltStylePreCompute(style, cur);
    xsltStylePreCompPtr c = cur->psvi;
    if (!c) return;
    precomputa_arvore(style, cur->children);
    if (!c->name) return;
    for (xsltStackElemPtr e = style->variables; e; e = e->next)
        if (xslt13_streq(e->name, c->name) && xslt13_streq(e->nameURI, c->ns)) {
            xsltTransformError(0, style, cur, "Global variable %s already defined\n", c->name);
            style->errors++;
            return;
        }
    xsltStackElemPtr e = xml13_malloc(sizeof *e);
    if (!e) return;
    memset(e, 0, sizeof *e);
    e->comp = c;
    e->name = c->name;
    e->nameURI = c->ns;
    e->select = c->select;
    e->tree = cur;
    (void)t;
    xsltStackElemPtr *pp = &style->variables;
    while (*pp) pp = &(*pp)->next;
    *pp = e;
}
void xsltParseGlobalVariable(xsltStylesheetPtr style, xmlNodePtr cur) {
    if (style && cur) global_parse(style, cur, XSLT_FUNC_VARIABLE);
}
void xsltParseGlobalParam(xsltStylesheetPtr style, xmlNodePtr cur) {
    if (style && cur) global_parse(style, cur, XSLT_FUNC_PARAM);
}

/* ---- template */
static void template_parse(xsltStylesheetPtr style, xmlNodePtr cur) {
    xsltTemplatePtr t = xml13_malloc(sizeof *t);
    if (!t) return;
    memset(t, 0, sizeof *t);
    t->style = style;
    t->elem = cur;
    t->priority = XSLT_PAT_NO_PRIORITY;
    t->next = style->templates;
    style->templates = t;
    t->inheritedNs = copia_ns(cur, &t->inheritedNsNr);
    xmlChar *v;
    if ((v = xslt13_attr(cur, "mode"))) {
        const xmlChar *uri = 0;
        xmlChar *loc = xslt13_qname(style, cur, v, &uri);
        t->mode = xslt13_dict(style, loc);
        t->modeURI = uri;
        xml13_free(loc);
        xml13_free(v);
    }
    t->match = xslt13_attr(cur, "match");
    if ((v = xslt13_attr(cur, "priority"))) {
        t->priority = (float)L.XPCastStringToNumber(v);
        xml13_free(v);
    }
    if ((v = xslt13_attr(cur, "name"))) {
        const xmlChar *uri = 0;
        xmlChar *loc = xslt13_qname(style, cur, v, &uri);
        t->name = xslt13_dict(style, loc);
        t->nameURI = uri;
        xml13_free(loc);
        xml13_free(v);
    }
    precomputa_arvore(style, cur->children);
    t->content = cur->children;
    if (t->name) {
        if (!style->namedTemplates) style->namedTemplates = L.HashCreate(10);
        if (style->namedTemplates && L.HashAddEntry2(style->namedTemplates, t->name, t->nameURI, t) < 0) {
            xsltTransformError(0, style, cur, "xsl:template: error duplicate name '%s'\n", t->name);
            style->errors++;
        }
    }
    if (t->match) xsltAddTemplate(style, t, t->mode, t->modeURI);
    else if (!t->name) {
        xsltTransformError(0, style, cur, "xsl:template: need to specify match or name attribute\n");
        style->errors++;
    }
}

/* ---- import / include */
static int url_em_uso(xsltStylesheetPtr style, const xmlChar *uri) {
    for (xsltStylesheetPtr s = style; s; s = s->parent) {
        if (s->doc && xslt13_streq(s->doc->URL, uri)) return 1;
        for (xsltDocumentPtr d = s->includes; d; d = d->includes) if (d->doc && xslt13_streq(d->doc->URL, uri)) return 1;
    }
    return 0;
}
static xmlChar *href_uri(xsltStylesheetPtr style, xmlNodePtr cur, const char *quem) {
    xmlChar *href = xslt13_attr(cur, "href");
    if (!href) {
        xsltTransformError(0, style, cur, "xsl:%s : missing href attribute\n", quem);
        return 0;
    }
    xmlChar *base = L.NodeGetBase(cur->doc, cur);
    xmlChar *uri = L.BuildURI(href, base);
    xml13_free(base);
    if (!uri) {
        xsltTransformError(0, style, cur, "xsl:%s : invalid URI reference %s\n", quem, href);
    }
    xml13_free(href);
    return uri;
}
int xsltParseStylesheetImport(xsltStylesheetPtr style, xmlNodePtr cur) {
    if (!style || !cur) return -1;
    int ret = -1;
    xmlChar *uri = href_uri(style, cur, "import");
    if (!uri) goto fim;
    if (url_em_uso(style, uri)) {
        xsltTransformError(0, style, cur, "xsl:import : recursion detected on imported URL %s\n", uri);
        goto fim;
    }
    xsltSecurityPrefsPtr sec = xsltGetDefaultSecurityPrefs();
    if (sec && !xsltCheckRead(sec, 0, uri)) {
        xsltTransformError(0, 0, cur, "xsl:import: read rights for %s denied\n", uri);
        goto fim;
    }
    xmlDocPtr d = xsltDocDefaultLoader(uri, style->dict, XSLT_PARSE_OPTIONS, style, XSLT_LOAD_STYLESHEET);
    if (!d) {
        xsltTransformError(0, style, cur, "xsl:import : unable to load %s\n", uri);
        goto fim;
    }
    xsltStylesheetPtr res = xsltParseStylesheetImportedDoc(d, style);
    if (res) {
        res->next = style->imports;
        style->imports = res;
        ret = 0;
    } else L.FreeDoc(d);
fim:
    if (ret) style->errors++;
    xml13_free(uri);
    return ret;
}
static int processa_topo(xsltStylesheetPtr style, xmlNodePtr root);
int xsltParseStylesheetInclude(xsltStylesheetPtr style, xmlNodePtr cur) {
    if (!style || !cur) return -1;
    int ret = -1;
    xmlChar *uri = href_uri(style, cur, "include");
    if (!uri) goto fim;
    if (url_em_uso(style, uri)) {
        xsltTransformError(0, style, cur, "xsl:include : recursion detected on included URL %s\n", uri);
        goto fim;
    }
    xsltDocumentPtr inc = xsltLoadStyleDocument(style, uri);
    if (!inc) {
        xsltTransformError(0, style, cur, "xsl:include : unable to load %s\n", uri);
        goto fim;
    }
    xmlDocPtr velho = style->doc;
    style->doc = inc->doc;
    inc->includes = style->includes;
    style->includes = inc;
    xmlNodePtr root = L.DocGetRootElement(inc->doc);
    if (root && !inc->preproc) preprocessa(root);
    inc->preproc = 1;
    ret = root ? processa_topo(style, root) : -1;
    style->includes = inc->includes;
    inc->includes = 0;
    style->doc = velho;
fim:
    if (ret) style->errors++;
    xml13_free(uri);
    return ret;
}

/* ---- topo do stylesheet */
static void prefixos_attr(xsltStylesheetPtr style, xmlNodePtr cur, const char *nome, int ext) {
    xmlChar *v = xslt13_attr(cur, nome);
    if (!v) return;
    char *p = (char *)v;
    while (*p) {
        while (espaco(*p)) p++;
        char *ini = p;
        while (*p && !espaco(*p)) p++;
        if (p == ini) break;
        char sv = *p;
        *p = 0;
        int def = !strcmp(ini, "#default");
        xmlNsPtr ns = L.SearchNs(cur->doc, cur, def ? 0 : (const xmlChar *)ini);
        if (!ns) {
            xsltTransformError(0, style, cur, "xsl:%s : undefined namespace %s\n", nome, ini);
            style->warnings++;
        } else if (ext) {
            xsltRegisterExtPrefix(style, def ? 0 : (const xmlChar *)ini, ns->href);
        } else {
            if (style->exclPrefixNr >= style->exclPrefixMax) {
                style->exclPrefixMax = style->exclPrefixMax ? style->exclPrefixMax * 2 : 4;
                style->exclPrefixTab = xml13_realloc_seguro(style->exclPrefixTab, (size_t)style->exclPrefixMax * sizeof(xmlChar *));
            }
            if (style->exclPrefixTab) {
                style->exclPrefixTab[style->exclPrefixNr++] = (xmlChar *)xslt13_dict(style, ns->href);
                style->exclPrefix = style->exclPrefixTab[style->exclPrefixNr - 1];
            }
        }
        *p = sv;
    }
    xml13_free(v);
}
static int processa_topo(xsltStylesheetPtr style, xmlNodePtr root) {
    if (xslt13_eh_xsl(root, "stylesheet") || xslt13_eh_xsl(root, "transform")) {
        xmlChar *ver = xslt13_attr(root, "version");
        if (!ver) {
            xsltTransformError(0, style, root, "xsl:version is missing: document may not be a stylesheet\n");
            style->warnings++;
        } else {
            if (strcmp((const char *)ver, "1.0") && strcmp((const char *)ver, "1.1")) {
                xsltTransformError(0, style, root, "xsl:version: only 1.1 features are supported\n");
                style->forwards_compatible = 1;
                style->warnings++;
            }
            xml13_free(ver);
        }
        prefixos_attr(style, root, "extension-element-prefixes", 1);
        prefixos_attr(style, root, "exclude-result-prefixes", 0);
        int outros = 0;
        for (xmlNodePtr cur = root->children; cur; cur = cur->next) {
            if (cur->type == XML_TEXT_NODE && !xslt13_whitespace(cur->content)) {
                xsltTransformError(0, style, cur, "misplaced text node: '%s'\n", cur->content);
                style->errors++;
                continue;
            }
            if (cur->type != XML_ELEMENT_NODE) continue;
            if (!eh_xslt_ns(cur->ns)) {
                if (!cur->ns) {
                    xsltTransformError(0, style, cur, "xsltParseStylesheetTop : found foreign element %s\n", cur->name);
                    style->warnings++;
                } else {
                    xsltTopLevelFunction f = xsltExtModuleTopLevelLookup(cur->name, cur->ns->href);
                    if (f) f(style, cur);
                }
                continue;
            }
            const char *n = (const char *)cur->name;
            if (!strcmp(n, "import")) {
                if (outros) {
                    xsltTransformError(0, style, cur, "xsltParseStylesheetTop: ignoring misplaced import element\n");
                    style->errors++;
                } else xsltParseStylesheetImport(style, cur);
                continue;
            }
            outros = 1;
            if (!strcmp(n, "include")) xsltParseStylesheetInclude(style, cur);
            else if (!strcmp(n, "strip-space")) espacos(style, cur, "strip");
            else if (!strcmp(n, "preserve-space")) espacos(style, cur, "preserve");
            else if (!strcmp(n, "output")) xsltParseStylesheetOutput(style, cur);
            else if (!strcmp(n, "key")) chave_parse(style, cur);
            else if (!strcmp(n, "decimal-format")) formato_parse(style, cur);
            else if (!strcmp(n, "attribute-set")) xsltParseStylesheetAttributeSet(style, cur);
            else if (!strcmp(n, "variable")) xsltParseGlobalVariable(style, cur);
            else if (!strcmp(n, "param")) xsltParseGlobalParam(style, cur);
            else if (!strcmp(n, "template")) template_parse(style, cur);
            else if (!strcmp(n, "namespace-alias")) xsltNamespaceAlias(style, cur);
            else if (!style->forwards_compatible) {
                xsltTransformError(0, style, cur, "xsltParseStylesheetTop: unknown %s element\n", cur->name);
                style->errors++;
            }
        }
        return 0;
    }
    xmlChar *ver = xsltGetNsProp(root, (const xmlChar *)"version", XSLT_NAMESPACE);
    if (!ver) {
        xsltTransformError(0, style, root, "xsltParseStylesheetProcess : document is not a stylesheet\n");
        return -1;
    }
    xml13_free(ver);
    /* sintaxe simplificada: o elemento raiz é o template de "/" */
    xsltTemplatePtr t = xml13_malloc(sizeof *t);
    if (!t) return -1;
    memset(t, 0, sizeof *t);
    t->style = style;
    t->elem = root;
    t->match = xml13_strdup("/");
    t->priority = XSLT_PAT_NO_PRIORITY;
    t->next = style->templates;
    style->templates = t;
    precomputa_arvore(style, root);
    t->content = root;
    style->literal_result = 1;
    xsltAddTemplate(style, t, 0, 0);
    return 0;
}
xsltStylesheetPtr xsltParseStylesheetProcess(xsltStylesheetPtr ret, xmlDocPtr doc) {
    if (!ret || !doc) return 0;
    xmlNodePtr root = L.DocGetRootElement(doc);
    if (!root) {
        xsltTransformError(0, ret, (xmlNodePtr)doc, "xsltParseStylesheetProcess : empty stylesheet\n");
        return 0;
    }
    if (!ret->nopreproc) preprocessa(root);
    if (processa_topo(ret, root) < 0) return 0;
    return ret;
}
static int parse_em(xsltStylesheetPtr ret, xmlDocPtr doc, xsltStylesheetPtr pai) {
    ret->doc = doc;
    if (pai) {
        ret->parent = pai;
        ret->principal = pai->principal ? pai->principal : pai;
        if (ret->dict) L.DictFree(ret->dict);
        ret->dict = pai->dict;
        L.DictReference(ret->dict);
    } else ret->principal = ret;
    if (!xsltParseStylesheetProcess(ret, doc)) return -1;
    if (ret->errors) return -1;
    if (!pai) xsltResolveStylesheetAttributeSet(ret);
    return ret->errors ? -1 : 0;
}
static void devolve_doc(xsltStylesheetPtr s, xmlDocPtr doc) {
    limpa_psvi(doc->children);
    s->doc = 0;
}
xsltStylesheetPtr xsltParseStylesheetImportedDoc(xmlDocPtr doc, xsltStylesheetPtr parentStyle) {
    if (!doc) return 0;
    xsltStylesheetPtr ret = xsltNewStylesheet();
    if (!ret) return 0;
    if (parse_em(ret, doc, parentStyle) < 0) {
        if (parentStyle) parentStyle->errors += ret->errors ? 0 : 1;
        devolve_doc(ret, doc);
        xsltFreeStylesheet(ret);
        return 0;
    }
    return ret;
}
int xsltParseStylesheetUser(xsltStylesheetPtr style, xmlDocPtr doc) {
    if (!style || !doc) return -1;
    if (parse_em(style, doc, 0) < 0) {
        devolve_doc(style, doc);
        return -1;
    }
    return 0;
}
xsltStylesheetPtr xsltParseStylesheetDoc(xmlDocPtr doc) {
    xsltInitGlobals();
    return xsltParseStylesheetImportedDoc(doc, 0);
}
xsltStylesheetPtr xsltParseStylesheetFile(const xmlChar *filename) {
    xsltInitGlobals();
    if (!filename) return 0;
    xsltSecurityPrefsPtr sec = xsltGetDefaultSecurityPrefs();
    if (sec && !xsltCheckRead(sec, 0, filename)) {
        xsltTransformError(0, 0, 0, "xsltParseStylesheetFile: read rights for %s denied\n", filename);
        return 0;
    }
    xmlDocPtr doc = xsltDocDefaultLoader(filename, 0, XSLT_PARSE_OPTIONS, 0, XSLT_LOAD_START);
    if (!doc) {
        xsltTransformError(0, 0, 0, "xsltParseStylesheetFile : cannot parse %s\n", filename);
        return 0;
    }
    xsltStylesheetPtr ret = xsltParseStylesheetDoc(doc);
    if (!ret) L.FreeDoc(doc);
    return ret;
}
/* pseudo-atributo de <?xml-stylesheet?> */
static xmlChar *pseudo(const xmlChar *s, const char *nome) {
    size_t ln = strlen(nome);
    const xmlChar *p = s;
    while (p && *p) {
        while (espaco(*p)) p++;
        if (!strncmp((const char *)p, nome, ln)) {
            const xmlChar *q = p + ln;
            while (espaco(*q)) q++;
            if (*q == '=') {
                q++;
                while (espaco(*q)) q++;
                if (*q == '"' || *q == '\'') {
                    const xmlChar *f = (const xmlChar *)strchr((const char *)q + 1, *q);
                    if (f) return xml13_strndup((const char *)q + 1, (size_t)(f - q - 1));
                }
                return 0;
            }
        }
        while (*p && !espaco(*p)) p++;
    }
    return 0;
}
xsltStylesheetPtr xsltLoadStylesheetPI(xmlDocPtr doc) {
    if (!doc) return 0;
    xmlChar *href = 0;
    xmlNodePtr pi = 0;
    for (xmlNodePtr c = doc->children; c && c->type != XML_ELEMENT_NODE; c = c->next) {
        if (c->type != XML_PI_NODE || strcmp((const char *)c->name, "xml-stylesheet") || !c->content) continue;
        xmlChar *tipo = pseudo(c->content, "type");
        int ok = tipo && (!strcmp((const char *)tipo, "text/xml") || !strcmp((const char *)tipo, "text/xsl"));
        xml13_free(tipo);
        if (!ok) continue;
        href = pseudo(c->content, "href");
        if (href) { pi = c; break; }
    }
    if (!href) return 0;
    xsltStylesheetPtr ret = 0;
    if (href[0] == '#') {
        xmlAttrPtr (*getid)(xmlDocPtr, const xmlChar *) = XF(xmlAttrPtr (*)(xmlDocPtr, const xmlChar *), xmlGetID);
        xmlAttrPtr id = getid ? getid(doc, href + 1) : 0;
        if (!id) {
            xsltTransformError(0, 0, (xmlNodePtr)doc, "xml-stylesheet : no ID %s found\n", href + 1);
        } else {
            xmlNodePtr sub = id->parent;
            xmlDocPtr fake = L.NewDoc(0);
            if (fake && sub) {
                L.AddChild((xmlNodePtr)fake, L.DocCopyNode(sub, fake, 1));
                fake->URL = L.NodeGetBase(doc, sub->parent);
                ret = xsltParseStylesheetDoc(fake);
                if (!ret) L.FreeDoc(fake);
            }
        }
    } else {
        xmlChar *base = L.NodeGetBase(doc, pi);
        xmlChar *uri = L.BuildURI(href, base);
        if (uri) ret = xsltParseStylesheetFile(uri);
        else xsltTransformError(0, 0, (xmlNodePtr)doc, "xml-stylesheet : href %s is not valid\n", href);
        xml13_free(uri);
        xml13_free(base);
    }
    xml13_free(href);
    return ret;
}
