/*
 * mOS libSystem — debugXML da libxml2 2.9.13 do macOS (a 2.13 do mOS foi compilada --without-debug): os dumps da
 * árvore (xmlDebugDump*), a checagem do documento, o "ls" de nós, o dump de objetos e expressões XPath compiladas
 * e o shell interativo (xmlShell e os comandos xmlShell*). Andam direto nas structs públicas (tree.h/xpath.h); o
 * XPath, o parse e a gravação vêm da dylib.
 */
#include "xml_onda13.h"

/* ---------------------------------------------------------------- contexto do dump */
typedef struct {
    FILE *out;
    int depth;
    int check;     /* só confere, sem imprimir a árvore */
    int errors;
    xmlDocPtr doc;
    xmlDictPtr dict;
} dctx;

static void d_ini(dctx *c, FILE *out) {
    memset(c, 0, sizeof *c);
    c->out = xml13_saida(out);
}
static void d_spaces(dctx *c) {
    if (c->check) return;
    int n = c->depth > 25 ? 25 : c->depth;
    for (int i = 0; i < n; i++) fputs("  ", c->out);
}
static void d_err(dctx *c, const char *msg, const char *extra) {
    c->errors++;
    fprintf(c->out, "ERROR %d : ", c->errors);
    fprintf(c->out, msg, extra ? extra : "");
}
static int is_blank(int ch) { return ch == 0x20 || ch == 0x9 || ch == 0xA || ch == 0xD; }

static void d_string(FILE *out, const xmlChar *s) {
    if (!s) { fputs("(NULL)", out); return; }
    int i;
    for (i = 0; i < 40; i++) {
        if (!s[i]) return;
        if (is_blank(s[i])) fputc(' ', out);
        else if (s[i] >= 0x80) fprintf(out, "#%X", s[i]);
        else fputc(s[i], out);
    }
    fputs("...", out);
}
void xmlDebugDumpString(FILE *output, const xmlChar *str) { d_string(xml13_saida(output), str); }

/* UTF-8 bem formado (a checagem do debugXML reclama de nomes e textos inválidos) */
static int utf8_ok(const xmlChar *s) {
    while (s && *s) {
        int n = *s < 0x80 ? 0 : (*s & 0xE0) == 0xC0 ? 1 : (*s & 0xF0) == 0xE0 ? 2 : (*s & 0xF8) == 0xF0 ? 3 : -1;
        if (n < 0) return 0;
        s++;
        for (int i = 0; i < n; i++, s++) if ((*s & 0xC0) != 0x80) return 0;
    }
    return 1;
}

static void d_generic_checks(dctx *c, xmlNodePtr n) {
    if (!n->parent && n->type != XML_DOCUMENT_NODE && n->type != XML_HTML_DOCUMENT_NODE && n->type != XML_DTD_NODE &&
        !c->check)
        { /* nó solto: não é erro no dump */ }
    if (n->parent && n->doc != n->parent->doc && n->type != XML_NAMESPACE_DECL && n->parent->type != XML_DTD_NODE)
        d_err(c, "Node doc differs from parent's one\n", 0);
    if (n->prev && n->prev->next != n) d_err(c, "Node prev->next : back link wrong\n", 0);
    if (!n->prev && n->parent && n->type != XML_ATTRIBUTE_NODE && n->parent->children != n &&
        n->parent->type != XML_DTD_NODE && n->type != XML_NAMESPACE_DECL)
        d_err(c, "Node has no prev and not first of parent list\n", 0);
    if (n->next && n->next->prev != n) d_err(c, "Node next->prev : forward link wrong\n", 0);
    if (!n->next && n->parent && n->type != XML_ATTRIBUTE_NODE && n->parent->last != n &&
        n->parent->type == XML_ELEMENT_NODE)
        d_err(c, "Node has no next and not last of parent list\n", 0);
    if (n->type == XML_ELEMENT_NODE) {
        if (n->ns) {
            int achou = 0;
            for (xmlNodePtr p = n; p && !achou; p = p->parent)
                if (p->type == XML_ELEMENT_NODE)
                    for (xmlNsPtr d = p->nsDef; d; d = d->next) if (d == n->ns) { achou = 1; break; }
            if (!achou && n->doc && n->doc->oldNs) for (xmlNsPtr d = n->doc->oldNs; d; d = d->next) if (d == n->ns) achou = 1;
            if (!achou && n->ns->prefix && strcmp((const char *)n->ns->prefix, "xml"))
                d_err(c, "Reference to namespace '%s' not in scope\n", (const char *)n->ns->prefix);
        }
        if (n->name && !utf8_ok(n->name)) d_err(c, "Name is not an UTF-8 string\n", 0);
    }
    if ((n->type == XML_TEXT_NODE || n->type == XML_COMMENT_NODE || n->type == XML_CDATA_SECTION_NODE) && n->content &&
        !utf8_ok(n->content))
        d_err(c, "Content is not an UTF-8 string\n", 0);
}

static void d_ns(dctx *c, xmlNsPtr ns) {
    if (!ns) { if (!c->check) { d_spaces(c); fputs("namespace node is NULL\n", c->out); } return; }
    if (ns->type != XML_NAMESPACE_DECL) { d_err(c, "Node is not a namespace declaration", 0); return; }
    if (!ns->href) {
        if (ns->prefix) d_err(c, "Incomplete namespace %s href=NULL\n", (const char *)ns->prefix);
        else d_err(c, "Incomplete default namespace href=NULL\n", 0);
        return;
    }
    if (c->check) return;
    d_spaces(c);
    if (ns->prefix) fprintf(c->out, "namespace %s href=", ns->prefix);
    else fputs("default namespace href=", c->out);
    d_string(c->out, ns->href);
    fputc('\n', c->out);
}
static void d_nslist(dctx *c, xmlNsPtr ns) { for (; ns; ns = ns->next) d_ns(c, ns); }

static void d_nodelist(dctx *c, xmlNodePtr n);
static void d_attrlist(dctx *c, xmlAttrPtr a);

static void d_attr(dctx *c, xmlAttrPtr a) {
    if (!c->check) d_spaces(c);
    if (!a) { if (!c->check) fputs("Attr is NULL", c->out); return; }
    if (!c->check) {
        fputs("ATTRIBUTE ", c->out);
        d_string(c->out, a->name);
        fputc('\n', c->out);
        if (a->children) { c->depth++; d_nodelist(c, a->children); c->depth--; }
    }
    if (!a->name) d_err(c, "Attribute has no name", 0);
    d_generic_checks(c, (xmlNodePtr)a);
}
static void d_attrlist(dctx *c, xmlAttrPtr a) { for (; a; a = a->next) d_attr(c, a); }

static void d_entity_decl(dctx *c, xmlEntityPtr e) {
    if (c->check) return;
    d_spaces(c);
    fprintf(c->out, "ENTITYDECL(");
    d_string(c->out, e->name);
    fputs(")", c->out);
    switch (e->etype) {
    case 1: fputs(", internal\n", c->out); break;
    case 2: fputs(", external parsed\n", c->out); break;
    case 3: fputs(", unparsed\n", c->out); break;
    case 4: fputs(", parameter\n", c->out); break;
    case 5: fputs(", external parameter\n", c->out); break;
    case 6: fputs(", predefined\n", c->out); break;
    default: fputc('\n', c->out);
    }
    if (e->ExternalID) { d_spaces(c); fprintf(c->out, " ExternalID=%s\n", e->ExternalID); }
    if (e->SystemID) { d_spaces(c); fprintf(c->out, " SystemID=%s\n", e->SystemID); }
    if (e->URI) { d_spaces(c); fprintf(c->out, " URI=%s\n", e->URI); }
    if (e->content) { d_spaces(c); fputs(" content=", c->out); d_string(c->out, e->content); fputc('\n', c->out); }
}

static void d_one(dctx *c, xmlNodePtr n) {
    if (!n) { if (!c->check) { d_spaces(c); fputs("node is NULL\n", c->out); } return; }
    c->doc = n->doc;
    switch (n->type) {
    case XML_ELEMENT_NODE:
        if (!c->check) {
            d_spaces(c);
            fputs("ELEMENT ", c->out);
            if (n->ns && n->ns->prefix) { d_string(c->out, n->ns->prefix); fputc(':', c->out); }
            d_string(c->out, n->name);
            fputc('\n', c->out);
        }
        break;
    case XML_ATTRIBUTE_NODE:
        if (!c->check) d_spaces(c);
        fputs("Error, ATTRIBUTE found here\n", c->out);
        d_generic_checks(c, n);
        return;
    case XML_TEXT_NODE:
        if (!c->check) {
            d_spaces(c);
            if (n->name && !strcmp((const char *)n->name, "textnoenc")) fputs("TEXT no enc", c->out);
            else fputs("TEXT", c->out);
            if (n->content == (xmlChar *)&n->properties) fputs(" compact\n", c->out);
            else fputc('\n', c->out);
        }
        break;
    case XML_CDATA_SECTION_NODE: if (!c->check) { d_spaces(c); fputs("CDATA_SECTION\n", c->out); } break;
    case XML_ENTITY_REF_NODE:
        if (!c->check) { d_spaces(c); fprintf(c->out, "ENTITY_REF(%s)\n", n->name ? (const char *)n->name : "(null)"); }
        break;
    case XML_ENTITY_NODE: if (!c->check) { d_spaces(c); fputs("ENTITY\n", c->out); } break;
    case XML_PI_NODE: if (!c->check) { d_spaces(c); fprintf(c->out, "PI %s\n", n->name ? (const char *)n->name : "(null)"); } break;
    case XML_COMMENT_NODE: if (!c->check) { d_spaces(c); fputs("COMMENT\n", c->out); } break;
    case XML_DOCUMENT_NODE: case XML_HTML_DOCUMENT_NODE:
        if (!c->check) d_spaces(c);
        fputs("Error, DOCUMENT found here\n", c->out);
        d_generic_checks(c, n);
        return;
    case XML_DOCUMENT_TYPE_NODE: if (!c->check) { d_spaces(c); fputs("DOCUMENT_TYPE\n", c->out); } break;
    case XML_DOCUMENT_FRAG_NODE: if (!c->check) { d_spaces(c); fputs("DOCUMENT_FRAG\n", c->out); } break;
    case XML_NOTATION_NODE: if (!c->check) { d_spaces(c); fputs("NOTATION\n", c->out); } break;
    case XML_DTD_NODE: {
        xmlDtdPtr d = (xmlDtdPtr)n;
        if (!c->check) {
            d_spaces(c);
            fprintf(c->out, "DTD(%s)", d->name ? (const char *)d->name : "(null)");
            if (d->ExternalID) fprintf(c->out, ", PUBLIC %s", d->ExternalID);
            if (d->SystemID) fprintf(c->out, ", SYSTEM %s", d->SystemID);
            fputc('\n', c->out);
        }
        d_generic_checks(c, n);
        return;
    }
    case XML_ELEMENT_DECL: {
        xmlElementPtr e = (xmlElementPtr)n;
        if (!c->check) {
            d_spaces(c);
            fputs("ELEMDECL(", c->out);
            d_string(c->out, e->name);
            fputs(")", c->out);
            static const char *const t[] = {"", ", UNDEFINED", ", EMPTY", ", ANY", ", MIXED ", ", MIXED "};
            if (e->etype >= 1 && e->etype <= 4) fputs(t[e->etype], c->out);
            fputc('\n', c->out);
        }
        d_generic_checks(c, n);
        return;
    }
    case XML_ATTRIBUTE_DECL: {
        xmlAttributePtr a = (xmlAttributePtr)n;
        if (!c->check) {
            d_spaces(c);
            fputs("ATTRDECL(", c->out);
            d_string(c->out, a->name);
            fputs(")", c->out);
            if (a->elem) { fputs(" for ", c->out); d_string(c->out, a->elem); }
            static const char *const t[] = {"", " CDATA", " ID", " IDREF", " IDREFS", " ENTITY", " ENTITIES",
                                            " NMTOKEN", " NMTOKENS", " ENUMERATION", " NOTATION "};
            if (a->atype >= 1 && a->atype <= 10) fputs(t[a->atype], c->out);
            if (a->tree) {
                int i = 0;
                for (xmlEnumerationPtr e = a->tree; e && i < 5; e = e->next, i++)
                    fprintf(c->out, i ? "|%s" : " (%s", e->name);
                fputs(a->tree && i == 5 ? "...)" : ")", c->out);
            }
            static const char *const d[] = {"", "", " REQUIRED", " IMPLIED", " FIXED"};
            if (a->def >= 2 && a->def <= 4) fputs(d[a->def], c->out);
            if (a->defaultValue) { fputc(' ', c->out); d_string(c->out, a->defaultValue); }
            fputc('\n', c->out);
        }
        d_generic_checks(c, n);
        return;
    }
    case XML_ENTITY_DECL: d_entity_decl(c, (xmlEntityPtr)n); d_generic_checks(c, n); return;
    case XML_NAMESPACE_DECL: d_ns(c, (xmlNsPtr)n); return;
    case XML_XINCLUDE_START: if (!c->check) { d_spaces(c); fputs("INCLUDE START\n", c->out); } return;
    case XML_XINCLUDE_END: if (!c->check) { d_spaces(c); fputs("INCLUDE END\n", c->out); } return;
    default:
        if (!c->check) d_spaces(c);
        fprintf(c->out, "Unknown node type %d\n", n->type);
        c->errors++;
        return;
    }
    if (!n->doc && !c->check) { d_spaces(c); fputs("PBM: doc == NULL !!!\n", c->out); }
    c->depth++;
    if (n->type == XML_ELEMENT_NODE && n->nsDef) d_nslist(c, n->nsDef);
    if (n->type == XML_ELEMENT_NODE && n->properties) d_attrlist(c, n->properties);
    if (n->type != XML_ENTITY_REF_NODE && n->type != XML_ELEMENT_NODE && n->content && !c->check) {
        d_spaces(c);
        fputs("content=", c->out);
        d_string(c->out, n->content);
        fputc('\n', c->out);
    }
    c->depth--;
    d_generic_checks(c, n);
}

static void d_node(dctx *c, xmlNodePtr n) {
    if (!n) { if (!c->check) { d_spaces(c); fputs("node is NULL\n", c->out); } return; }
    d_one(c, n);
    if (n->type != XML_NAMESPACE_DECL && n->children && n->type != XML_ENTITY_REF_NODE) {
        c->depth++;
        d_nodelist(c, n->children);
        c->depth--;
    }
}
static void d_nodelist(dctx *c, xmlNodePtr n) { for (; n; n = n->next) d_node(c, n); }

static void d_dochead(dctx *c, xmlDocPtr doc) {
    if (!doc) { if (!c->check) fputs("DOCUMENT == NULL !\n", c->out); return; }
    c->doc = doc;
    switch (doc->type) {
    case XML_DOCUMENT_NODE: if (!c->check) fputs("DOCUMENT\n", c->out); break;
    case XML_HTML_DOCUMENT_NODE: if (!c->check) fputs("HTML DOCUMENT\n", c->out); break;
    case XML_ELEMENT_NODE: d_err(c, "Misplaced ELEMENT node\n", 0); break;
    default: d_err(c, "Node is not a document\n", 0); break;
    }
    if (c->check) return;
    if (doc->name) { fputs("name=", c->out); d_string(c->out, (const xmlChar *)doc->name); fputc('\n', c->out); }
    if (doc->version) { fputs("version=", c->out); d_string(c->out, doc->version); fputc('\n', c->out); }
    if (doc->encoding) { fputs("encoding=", c->out); d_string(c->out, doc->encoding); fputc('\n', c->out); }
    if (doc->URL) { fputs("URL=", c->out); d_string(c->out, doc->URL); fputc('\n', c->out); }
    if (doc->standalone) fputs("standalone=true\n", c->out);
    if (doc->oldNs) d_nslist(c, doc->oldNs);
}
static void d_document(dctx *c, xmlDocPtr doc) {
    d_dochead(c, doc);
    if (doc && doc->children) {
        c->depth++;
        d_nodelist(c, doc->children);
        c->depth--;
    }
}

void xmlDebugDumpAttr(FILE *output, xmlAttrPtr attr, int depth) {
    dctx c; d_ini(&c, output); c.depth = depth; d_attr(&c, attr);
}
void xmlDebugDumpAttrList(FILE *output, xmlAttrPtr attr, int depth) {
    dctx c; d_ini(&c, output); c.depth = depth; d_attrlist(&c, attr);
}
void xmlDebugDumpOneNode(FILE *output, xmlNodePtr node, int depth) {
    dctx c; d_ini(&c, output); c.depth = depth; d_one(&c, node);
}
void xmlDebugDumpNode(FILE *output, xmlNodePtr node, int depth) {
    dctx c; d_ini(&c, output); c.depth = depth; d_node(&c, node);
}
void xmlDebugDumpNodeList(FILE *output, xmlNodePtr node, int depth) {
    dctx c; d_ini(&c, output); c.depth = depth; d_nodelist(&c, node);
}
void xmlDebugDumpDocumentHead(FILE *output, xmlDocPtr doc) {
    dctx c; d_ini(&c, output); d_dochead(&c, doc);
}
void xmlDebugDumpDocument(FILE *output, xmlDocPtr doc) {
    dctx c; d_ini(&c, output); d_document(&c, doc);
}
void xmlDebugDumpDTD(FILE *output, xmlDtdPtr dtd) {
    dctx c; d_ini(&c, output);
    if (!dtd) { fputs("DTD is NULL\n", c.out); return; }
    if (dtd->type != XML_DTD_NODE) { d_err(&c, "Node is not a DTD", 0); return; }
    fputs("DTD", c.out);
    if (dtd->name) fprintf(c.out, "(%s)", dtd->name);
    if (dtd->ExternalID) fprintf(c.out, ", PUBLIC %s", dtd->ExternalID);
    if (dtd->SystemID) fprintf(c.out, ", SYSTEM %s", dtd->SystemID);
    fputc('\n', c.out);
    if (dtd->children) { c.depth++; d_nodelist(&c, dtd->children); }
}
int xmlDebugCheckDocument(FILE *output, xmlDocPtr doc) {
    dctx c; d_ini(&c, output);
    c.check = 1;
    d_document(&c, doc);
    return c.errors;
}

/* entidades: xmlHashScan sobre a tabela do subconjunto */
static void d_entity_cb(void *payload, void *data, const xmlChar *name) {
    (void)name;
    dctx *c = data;
    xmlEntityPtr e = payload;
    if (!e || c->check) return;
    fprintf(c->out, "%s : ", e->name);
    switch (e->etype) {
    case 1: fputs("INTERNAL GENERAL, ", c->out); break;
    case 2: fputs("EXTERNAL PARSED, ", c->out); break;
    case 3: fputs("EXTERNAL UNPARSED, ", c->out); break;
    case 4: fputs("INTERNAL PARAMETER, ", c->out); break;
    case 5: fputs("EXTERNAL PARAMETER, ", c->out); break;
    default: fprintf(c->out, "ENTITY_%d ! ", e->etype);
    }
    if (e->ExternalID) fprintf(c->out, "ID \"%s\"", e->ExternalID);
    if (e->SystemID) fprintf(c->out, "SYSTEM \"%s\"", e->SystemID);
    if (e->orig) fprintf(c->out, "\n orig \"%s\"", e->orig);
    if (e->type != XML_ELEMENT_NODE && e->content) fprintf(c->out, "\n content \"%s\"", e->content);
    fputc('\n', c->out);
}
void xmlDebugDumpEntities(FILE *output, xmlDocPtr doc) {
    dctx c; d_ini(&c, output);
    if (!doc) return;
    d_dochead(&c, doc);
    void (*scan)(void *, void (*)(void *, void *, const xmlChar *), void *) =
        XF(void (*)(void *, void (*)(void *, void *, const xmlChar *), void *), xmlHashScan);
    if (doc->intSubset && doc->intSubset->entities && scan) {
        fputs("Entities in internal subset\n", c.out);
        scan(doc->intSubset->entities, d_entity_cb, &c);
    } else fputs("No entities in internal subset\n", c.out);
    if (doc->extSubset && doc->extSubset->entities && scan) {
        fputs("Entities in external subset\n", c.out);
        scan(doc->extSubset->entities, d_entity_cb, &c);
    } else fputs("No entities in external subset\n", c.out);
}

/* ---------------------------------------------------------------- ls */
int xmlLsCountNode(xmlNodePtr node) {
    int ret = 0;
    xmlNodePtr list = 0;
    if (!node) return 0;
    switch (node->type) {
    case XML_ELEMENT_NODE: list = node->children; break;
    case XML_DOCUMENT_NODE: case XML_HTML_DOCUMENT_NODE: list = ((xmlDocPtr)node)->children; break;
    case XML_ATTRIBUTE_NODE: list = ((xmlAttrPtr)node)->children; break;
    case XML_TEXT_NODE: case XML_CDATA_SECTION_NODE: case XML_PI_NODE: case XML_COMMENT_NODE:
        if (node->content) ret = (int)strlen((const char *)node->content);
        break;
    case XML_ENTITY_REF_NODE: case XML_DOCUMENT_TYPE_NODE: case XML_ENTITY_NODE: case XML_DOCUMENT_FRAG_NODE:
    case XML_NOTATION_NODE: case XML_DTD_NODE: case XML_ELEMENT_DECL: case XML_ATTRIBUTE_DECL:
    case XML_ENTITY_DECL: case XML_NAMESPACE_DECL: case XML_XINCLUDE_START: case XML_XINCLUDE_END:
        ret = 1;
        break;
    default: break;
    }
    for (; list; list = list->next) ret++;
    return ret;
}
void xmlLsOneNode(FILE *output, xmlNodePtr node) {
    FILE *o = xml13_saida(output);
    if (!node) { fputs("NULL\n", o); return; }
    static const char tipos[] = "?-atCeEpcdTFNh???n";
    int t = node->type;
    fputc(t >= 1 && t <= 13 ? tipos[t] : t == XML_NAMESPACE_DECL ? 'n' : '?', o);
    if (t != XML_NAMESPACE_DECL) {
        fputc(node->properties && t == XML_ELEMENT_NODE ? 'a' : '-', o);
        fputc(node->nsDef && t == XML_ELEMENT_NODE ? 'n' : '-', o);
    }
    fprintf(o, " %8d ", xmlLsCountNode(node));
    switch (t) {
    case XML_ELEMENT_NODE:
        if (node->ns && node->ns->prefix) fprintf(o, "%s:", node->ns->prefix);
        fprintf(o, "%s", node->name ? (const char *)node->name : "");
        break;
    case XML_ATTRIBUTE_NODE: if (node->name) fprintf(o, "%s", node->name); break;
    case XML_TEXT_NODE: if (node->content) d_string(o, node->content); break;
    case XML_ENTITY_REF_NODE: case XML_ENTITY_NODE: case XML_PI_NODE:
        if (node->name) fprintf(o, "%s", node->name);
        break;
    case XML_NAMESPACE_DECL: {
        xmlNsPtr ns = (xmlNsPtr)node;
        if (!ns->prefix) fprintf(o, "default -> %s", ns->href ? (const char *)ns->href : "");
        else fprintf(o, "%s -> %s", ns->prefix, ns->href ? (const char *)ns->href : "");
        break;
    }
    default:
        if (node->name) fprintf(o, "%s", node->name);
    }
    fputc('\n', o);
}

const char *xmlBoolToText(int boolval) { return boolval ? "True" : "False"; }

/* ---------------------------------------------------------------- dump de objetos XPath */
static void x_shift(FILE *o, int depth) { for (int i = 0; i < depth && i < 25; i++) fputs("  ", o); }

static void x_node(FILE *o, xmlNodePtr cur, int depth) {
    if (!cur) { x_shift(o, depth); fputs("Node is NULL !\n", o); return; }
    if (cur->type == XML_DOCUMENT_NODE || cur->type == XML_HTML_DOCUMENT_NODE) { x_shift(o, depth); fputs(" /\n", o); }
    else if (cur->type == XML_ATTRIBUTE_NODE) xmlDebugDumpAttr(o, (xmlAttrPtr)cur, depth);
    else xmlDebugDumpOneNode(o, cur, depth);
}
static void x_nodeset(FILE *o, xmlNodeSetPtr s, int depth) {
    if (!s) { x_shift(o, depth); fputs("NodeSet is NULL !\n", o); return; }
    x_shift(o, depth);
    fprintf(o, "Set contains %d nodes:\n", s->nodeNr);
    for (int i = 0; i < s->nodeNr; i++) {
        x_shift(o, depth);
        fprintf(o, "%d", i + 1);
        x_node(o, s->nodeTab[i], depth + 1);
    }
}
static int x_isinf(double v) { return v == v && v - v != v - v ? (v > 0 ? 1 : -1) : 0; }

void xmlXPathDebugDumpObject(FILE *output, xmlXPathObjectPtr cur, int depth) {
    FILE *o = xml13_saida(output);
    x_shift(o, depth);
    if (!cur) { fputs("Object is empty (NULL)\n", o); return; }
    switch (cur->type) {
    case XPATH_UNDEFINED: fputs("Object is uninitialized\n", o); break;
    case XPATH_NODESET: fputs("Object is a Node Set :\n", o); x_nodeset(o, cur->nodesetval, depth); break;
    case XPATH_XSLT_TREE:
        fputs("Object is an XSLT value tree :\n", o);
        if (!cur->nodesetval || cur->nodesetval->nodeNr <= 0) { x_shift(o, depth); fputs("Value Tree is NULL !\n", o); }
        else {
            x_shift(o, depth + 1);
            xmlDebugDumpNodeList(o, cur->nodesetval->nodeTab[0]->children, depth + 1);
        }
        break;
    case XPATH_BOOLEAN: fputs("Object is a Boolean : ", o); fputs(cur->boolval ? "true\n" : "false\n", o); break;
    case XPATH_NUMBER: {
        fputs("Object is a number : ", o);
        int inf = x_isinf(cur->floatval);
        if (inf > 0) fputs("Infinity\n", o);
        else if (inf < 0) fputs("-Infinity\n", o);
        else if (cur->floatval != cur->floatval) fputs("NaN\n", o);
        else if (cur->floatval == 0) fputs("0\n", o);
        else fprintf(o, "%0g\n", cur->floatval);
        break;
    }
    case XPATH_STRING: fputs("Object is a string : ", o); d_string(o, cur->stringval); fputc('\n', o); break;
    case XPATH_POINT:
        fprintf(o, "Object is a point : index %d in node", cur->index);
        x_node(o, (xmlNodePtr)cur->user, depth + 1);
        fputc('\n', o);
        break;
    case XPATH_RANGE:
        if (!cur->user2 || (cur->user2 == cur->user && cur->index == cur->index2)) {
            fputs("Object is a collapsed range :\n", o);
            x_shift(o, depth);
            if (cur->index >= 0) fprintf(o, "index %d in ", cur->index);
            fputs("node\n", o);
            x_node(o, (xmlNodePtr)cur->user, depth + 1);
        } else {
            fputs("Object is a range :\n", o);
            x_shift(o, depth);
            fputs("From ", o);
            if (cur->index >= 0) fprintf(o, "index %d in ", cur->index);
            fputs("node\n", o);
            x_node(o, (xmlNodePtr)cur->user, depth + 1);
            x_shift(o, depth);
            fputs("To ", o);
            if (cur->index2 >= 0) fprintf(o, "index %d in ", cur->index2);
            fputs("node\n", o);
            x_node(o, (xmlNodePtr)cur->user2, depth + 1);
            fputc('\n', o);
        }
        break;
    case XPATH_LOCATIONSET: {
        fputs("Object is a Location Set:\n", o);
        xmlLocationSetPtr ls = cur->user;
        if (!ls) { x_shift(o, depth); fputs("LocationSet is NULL !\n", o); break; }
        for (int i = 0; i < ls->locNr; i++) {
            x_shift(o, depth);
            fprintf(o, "%d : ", i + 1);
            xmlXPathDebugDumpObject(o, ls->locTab[i], depth + 1);
        }
        break;
    }
    case XPATH_USERS: fputs("Object is user defined\n", o); break;
    }
}

/* expressão compilada: os passos do xpath.c (xmlXPathCompExpr/xmlXPathStepOp, iguais na 2.9 e na 2.13) */
typedef struct { int op, ch1, ch2, value, value2, value3; void *value4, *value5; void *cache, *cacheURI; } xstep;
typedef struct { int nbStep, maxStep; xstep *steps; int last; xmlChar *expr; void *dict; } xcomp;

static void x_step(FILE *o, xcomp *comp, xstep *op, int depth) {
    x_shift(o, depth);
    if (!op) { fputs("Step is NULL\n", o); return; }
    switch (op->op) {
    case 0: fputs("END", o); break;
    case 1: fputs("AND", o); break;
    case 2: fputs("OR", o); break;
    case 3: fputs(op->value ? "EQUAL =" : "EQUAL !=", o); break;
    case 4: fputs(op->value ? "CMP <" : "CMP >", o); if (!op->value2) fputc('=', o); break;
    case 5:
        fputs(op->value == 0 ? "PLUS -" : op->value == 1 ? "PLUS +" : op->value == 2 ? "PLUS unary -" : "PLUS unary - -", o);
        break;
    case 6: fputs(op->value == 0 ? "MULT *" : op->value == 1 ? "MULT div" : "MULT mod", o); break;
    case 7: fputs("UNION", o); break;
    case 8: fputs("ROOT", o); break;
    case 9: fputs("NODE", o); break;
    case 17: fputs("SORT", o); break;
    case 10: {
        static const char *const eixo[] = {"", " 'ancestors' ", " 'ancestors-or-self' ", " 'attributes' ",
            " 'child' ", " 'descendant' ", " 'descendant-or-self' ", " 'following' ", " 'following-siblings' ",
            " 'namespace' ", " 'parent' ", " 'preceding' ", " 'preceding-sibling' ", " 'self' "};
        static const char *const teste[] = {"'none' ", "'type' ", "'PI' ", "'all' ", "'namespace' ", "'name' "};
        fputs("COLLECT ", o);
        if (op->value >= 1 && op->value <= 13) fputs(eixo[op->value], o);
        if (op->value2 >= 0 && op->value2 <= 5) fputs(teste[op->value2], o);
        switch (op->value3) {
        case 0: fputs("'node' ", o); break;
        case XML_COMMENT_NODE: fputs("'comment' ", o); break;
        case XML_TEXT_NODE: fputs("'text' ", o); break;
        case XML_PI_NODE: fputs("'PI' ", o); break;
        }
        if (op->value4) fprintf(o, "%s:", (const char *)op->value4);
        if (op->value5) fprintf(o, "%s", (const char *)op->value5);
        break;
    }
    case 11:
        fputs("ELEM ", o);
        xmlXPathDebugDumpObject(o, (xmlXPathObjectPtr)op->value4, 0);
        goto filhos;
    case 12:
        if (op->value5) fprintf(o, "VARIABLE %s:%s", (const char *)op->value5, (const char *)op->value4);
        else fprintf(o, "VARIABLE %s", (const char *)op->value4);
        break;
    case 13:
        if (op->value5) fprintf(o, "FUNCTION %s:%s(%d args)", (const char *)op->value5, (const char *)op->value4, op->value);
        else fprintf(o, "FUNCTION %s(%d args)", (const char *)op->value4, op->value);
        break;
    case 14: fputs("ARG", o); break;
    case 15: fputs("PREDICATE", o); break;
    case 16: fputs("FILTER", o); break;
    case 18: fputs("RANGETO", o); break;
    default: fprintf(o, "UNKNOWN %d\n", op->op); return;
    }
    fputc('\n', o);
filhos:
    if (op->ch1 >= 0 && op->ch1 < comp->nbStep) x_step(o, comp, &comp->steps[op->ch1], depth + 1);
    if (op->ch2 >= 0 && op->ch2 < comp->nbStep) x_step(o, comp, &comp->steps[op->ch2], depth + 1);
}
void xmlXPathDebugDumpCompExpr(FILE *output, xmlXPathCompExprPtr comp, int depth) {
    FILE *o = xml13_saida(output);
    x_shift(o, depth);
    xcomp *c = (xcomp *)comp;
    if (!c) { fputs("Compiled Expression is NULL\n", o); return; }
    fprintf(o, "Compiled Expression : %d elements\n", c->nbStep);
    if (c->last >= 0 && c->last < c->nbStep) x_step(o, c, &c->steps[c->last], depth + 1);
}

/* ---------------------------------------------------------------- shell */
#define XS(t, n) XF(t, n)
void xmlShellPrintXPathError(int errorType, const char *arg) {
    const char *f = "%s is user-defined\n";
    if (!arg) arg = "NULL";
    switch (errorType) {
    case XPATH_UNDEFINED: f = "%s: no such node\n"; break;
    case XPATH_BOOLEAN: f = "%s is a Boolean\n"; break;
    case XPATH_NUMBER: f = "%s is a number\n"; break;
    case XPATH_STRING: f = "%s is a string\n"; break;
    case XPATH_POINT: f = "%s is a point\n"; break;
    case XPATH_RANGE: case XPATH_LOCATIONSET: f = "%s is a range\n"; break;
    case XPATH_XSLT_TREE: f = "%s is an XSLT value tree\n"; break;
    }
    xml13_erro(f, arg);
}

static void sh_dump(FILE *o, xmlDocPtr doc, xmlNodePtr node) {
    if (node && (node->type == XML_DOCUMENT_NODE || node->type == XML_HTML_DOCUMENT_NODE)) {
        int (*dd)(FILE *, xmlDocPtr) = XS(int (*)(FILE *, xmlDocPtr), xmlDocDump);
        if (dd) dd(o, (xmlDocPtr)node);
    } else if (node && node->type == XML_ATTRIBUTE_NODE) {
        xmlDebugDumpAttrList(o, (xmlAttrPtr)node, 0);
    } else if (node) {
        void (*ed)(FILE *, xmlDocPtr, xmlNodePtr) = XS(void (*)(FILE *, xmlDocPtr, xmlNodePtr), xmlElemDump);
        if (ed) ed(o, doc ? doc : node->doc, node);
    }
}
void xmlShellPrintNode(xmlNodePtr node) {
    if (!node) return;
    sh_dump(__stdoutp, node->doc, node);
    fputc('\n', __stdoutp);
}
void xmlShellPrintXPathResult(xmlXPathObjectPtr list) {
    if (!list) return;
    switch (list->type) {
    case XPATH_NODESET:
        if (list->nodesetval)
            for (int i = 0; i < list->nodesetval->nodeNr; i++) xmlShellPrintNode(list->nodesetval->nodeTab[i]);
        else xml13_erro("Empty node set\n");
        break;
    case XPATH_BOOLEAN: xml13_erro("Is a Boolean:%s\n", xmlBoolToText(list->boolval)); break;
    case XPATH_NUMBER: xml13_erro("Is a number:%0g\n", list->floatval); break;
    case XPATH_STRING: xml13_erro("Is a string:%s\n", list->stringval ? (const char *)list->stringval : ""); break;
    default: xmlShellPrintXPathError(list->type, 0);
    }
}

int xmlShellList(xmlShellCtxtPtr ctxt, char *arg, xmlNodePtr node, xmlNodePtr node2) {
    (void)arg; (void)node2;
    if (!ctxt) return 0;
    FILE *o = xml13_saida(ctxt->output);
    if (!node) { fputs("NULL\n", o); return 0; }
    xmlNodePtr cur;
    if (node->type == XML_DOCUMENT_NODE || node->type == XML_HTML_DOCUMENT_NODE) cur = ((xmlDocPtr)node)->children;
    else if (node->type == XML_NAMESPACE_DECL) { xmlLsOneNode(o, node); return 0; }
    else if (node->children) cur = node->children;
    else { xmlLsOneNode(o, node); return 0; }
    for (; cur; cur = cur->next) xmlLsOneNode(o, cur);
    return 0;
}
int xmlShellBase(xmlShellCtxtPtr ctxt, char *arg, xmlNodePtr node, xmlNodePtr node2) {
    (void)arg; (void)node2;
    if (!ctxt) return 0;
    FILE *o = xml13_saida(ctxt->output);
    if (!node) { fputs("NULL\n", o); return 0; }
    xmlChar *(*gb)(const xmlDoc *, const xmlNode *) = XS(xmlChar *(*)(const xmlDoc *, const xmlNode *), xmlNodeGetBase);
    xmlChar *base = gb ? gb(node->doc, node) : 0;
    if (!base) fputs(" No base found !!!\n", o);
    else { fprintf(o, "%s\n", base); xml13_free(base); }
    return 0;
}
int xmlShellDir(xmlShellCtxtPtr ctxt, char *arg, xmlNodePtr node, xmlNodePtr node2) {
    (void)arg; (void)node2;
    if (!ctxt) return 0;
    FILE *o = xml13_saida(ctxt->output);
    if (!node) { fputs("NULL\n", o); return 0; }
    if (node->type == XML_DOCUMENT_NODE || node->type == XML_HTML_DOCUMENT_NODE) xmlDebugDumpDocumentHead(o, (xmlDocPtr)node);
    else if (node->type == XML_ATTRIBUTE_NODE) xmlDebugDumpAttr(o, (xmlAttrPtr)node, 0);
    else xmlDebugDumpOneNode(o, node, 0);
    return 0;
}
int xmlShellCat(xmlShellCtxtPtr ctxt, char *arg, xmlNodePtr node, xmlNodePtr node2) {
    (void)arg; (void)node2;
    if (!ctxt) return 0;
    FILE *o = xml13_saida(ctxt->output);
    if (!node) { fputs("NULL\n", o); return 0; }
    if (ctxt->doc && ctxt->doc->type == XML_HTML_DOCUMENT_NODE) {
        if (node->type == XML_HTML_DOCUMENT_NODE) {
            int (*hd)(FILE *, xmlDocPtr) = XS(int (*)(FILE *, xmlDocPtr), htmlDocDump);
            if (hd) hd(o, (xmlDocPtr)node);
        } else {
            void (*hn)(FILE *, xmlDocPtr, xmlNodePtr) = XS(void (*)(FILE *, xmlDocPtr, xmlNodePtr), htmlNodeDumpFile);
            if (hn) hn(o, ctxt->doc, node);
        }
    } else sh_dump(o, ctxt->doc, node);
    fputc('\n', o);
    return 0;
}
int xmlShellLoad(xmlShellCtxtPtr ctxt, char *filename, xmlNodePtr node, xmlNodePtr node2) {
    (void)node; (void)node2;
    if (!ctxt || !filename) return -1;
    xmlDocPtr doc;
    if (ctxt->doc && ctxt->doc->type == XML_HTML_DOCUMENT_NODE) {
        xmlDocPtr (*hp)(const char *, const char *) = XS(xmlDocPtr (*)(const char *, const char *), htmlParseFile);
        doc = hp ? hp(filename, 0) : 0;
    } else {
        xmlDocPtr (*rf)(const char *, const char *, int) = XS(xmlDocPtr (*)(const char *, const char *, int), xmlReadFile);
        doc = rf ? rf(filename, 0, 0) : 0;
    }
    if (!doc) return -1;
    void (*fd)(xmlDocPtr) = XS(void (*)(xmlDocPtr), xmlFreeDoc);
    void (*fc)(xmlXPathContextPtr) = XS(void (*)(xmlXPathContextPtr), xmlXPathFreeContext);
    xmlXPathContextPtr (*nc)(xmlDocPtr) = XS(xmlXPathContextPtr (*)(xmlDocPtr), xmlXPathNewContext);
    xmlChar *(*canon)(const xmlChar *) = XS(xmlChar *(*)(const xmlChar *), xmlCanonicPath);
    if (ctxt->loaded == 1 && ctxt->doc && fd) fd(ctxt->doc);
    ctxt->loaded = 1;
    if (ctxt->pctxt && fc) fc(ctxt->pctxt);
    xml13_free(ctxt->filename);
    ctxt->doc = doc;
    ctxt->node = (xmlNodePtr)doc;
    ctxt->pctxt = nc ? nc(doc) : 0;
    ctxt->filename = canon ? (char *)canon((const xmlChar *)filename) : (char *)xml13_strdup(filename);
    return 0;
}
int xmlShellWrite(xmlShellCtxtPtr ctxt, char *filename, xmlNodePtr node, xmlNodePtr node2) {
    (void)node2;
    if (!node) return -1;
    if (!filename || !filename[0]) return -1;
    switch (node->type) {
    case XML_DOCUMENT_NODE: {
        int (*sf)(const char *, xmlDocPtr) = XS(int (*)(const char *, xmlDocPtr), xmlSaveFile);
        if (!sf || sf(filename, ctxt ? ctxt->doc : (xmlDocPtr)node) < -1) { xml13_erro("Failed to write to %s\n", filename); return -1; }
        break;
    }
    case XML_HTML_DOCUMENT_NODE: {
        int (*hs)(const char *, xmlDocPtr) = XS(int (*)(const char *, xmlDocPtr), htmlSaveFile);
        if (!hs || hs(filename, ctxt ? ctxt->doc : (xmlDocPtr)node) < 0) { xml13_erro("Failed to write to %s\n", filename); return -1; }
        break;
    }
    default: {
        FILE *f = fopen(filename, "w");
        if (!f) { xml13_erro("Failed to write to %s\n", filename); return -1; }
        sh_dump(f, ctxt ? ctxt->doc : node->doc, node);
        fclose(f);
    }
    }
    return 0;
}
int xmlShellSave(xmlShellCtxtPtr ctxt, char *filename, xmlNodePtr node, xmlNodePtr node2) {
    (void)node; (void)node2;
    if (!ctxt || !ctxt->doc) return -1;
    if (!filename || !filename[0]) filename = ctxt->filename;
    if (!filename) return -1;
    switch (ctxt->doc->type) {
    case XML_DOCUMENT_NODE: {
        int (*sf)(const char *, xmlDocPtr) = XS(int (*)(const char *, xmlDocPtr), xmlSaveFile);
        if (!sf || sf(filename, ctxt->doc) < 0) { xml13_erro("Failed to save to %s\n", filename); return -1; }
        break;
    }
    case XML_HTML_DOCUMENT_NODE: {
        int (*hs)(const char *, xmlDocPtr) = XS(int (*)(const char *, xmlDocPtr), htmlSaveFile);
        if (!hs || hs(filename, ctxt->doc) < 0) { xml13_erro("Failed to save to %s\n", filename); return -1; }
        break;
    }
    default:
        xml13_erro("To save to subparts of a document use the 'write' command\n");
        return -1;
    }
    return 0;
}
int xmlShellValidate(xmlShellCtxtPtr ctxt, char *dtd, xmlNodePtr node, xmlNodePtr node2) {
    (void)node; (void)node2;
    if (!ctxt || !ctxt->doc) return -1;
    void *(*nv)(void) = XS(void *(*)(void), xmlNewValidCtxt);
    void (*fv)(void *) = XS(void (*)(void *), xmlFreeValidCtxt);
    void *vc = nv ? nv() : 0;
    if (!vc) return -1;
    int res = -1;
    if (!dtd || !dtd[0]) {
        int (*vd)(void *, xmlDocPtr) = XS(int (*)(void *, xmlDocPtr), xmlValidateDocument);
        if (vd) res = vd(vc, ctxt->doc);
    } else {
        xmlDtdPtr (*pd)(const xmlChar *, const xmlChar *) = XS(xmlDtdPtr (*)(const xmlChar *, const xmlChar *), xmlParseDTD);
        int (*vt)(void *, xmlDocPtr, xmlDtdPtr) = XS(int (*)(void *, xmlDocPtr, xmlDtdPtr), xmlValidateDtd);
        void (*ft)(xmlDtdPtr) = XS(void (*)(xmlDtdPtr), xmlFreeDtd);
        xmlDtdPtr sub = pd ? pd(0, (const xmlChar *)dtd) : 0;
        if (sub && vt) { res = vt(vc, ctxt->doc, sub); if (ft) ft(sub); }
    }
    if (fv) fv(vc);
    return res;
}
int xmlShellDu(xmlShellCtxtPtr ctxt, char *arg, xmlNodePtr tree, xmlNodePtr node2) {
    (void)arg; (void)node2;
    if (!ctxt) return -1;
    if (!tree) return -1;
    FILE *o = xml13_saida(ctxt->output);
    xmlNodePtr node = tree;
    int indent = 0;
    while (node) {
        if (node->type == XML_DOCUMENT_NODE || node->type == XML_HTML_DOCUMENT_NODE) fputs("/\n", o);
        else if (node->type == XML_ELEMENT_NODE) {
            for (int i = 0; i < indent; i++) fputs("  ", o);
            if (node->ns && node->ns->prefix) fprintf(o, "%s:", node->ns->prefix);
            fprintf(o, "%s\n", node->name);
        }
        if (node->type == XML_DOCUMENT_NODE || node->type == XML_HTML_DOCUMENT_NODE) node = ((xmlDocPtr)node)->children;
        else if (node->children && node->type != XML_ENTITY_REF_NODE) { node = node->children; indent++; }
        else if (node != tree && node->next) node = node->next;
        else if (node != tree) {
            while (node != tree) {
                if (node->parent) { node = node->parent; indent--; }
                if (node != tree && node->next) { node = node->next; break; }
                if (!node->parent) { node = 0; break; }
                if (node == tree) { node = 0; break; }
            }
            if (node == tree) node = 0;
        } else node = 0;
    }
    return 0;
}
int xmlShellPwd(xmlShellCtxtPtr ctxt, char *buffer, xmlNodePtr node, xmlNodePtr node2) {
    (void)ctxt; (void)node2;
    if (!node || !buffer) return -1;
    xmlChar *p = xml13_caminho(node);
    if (!p) return -1;
    snprintf(buffer, 500, "%s", (const char *)p);
    xml13_free(p);
    return 0;
}

/* o laço do shell */
static xmlXPathObjectPtr sh_eval(xmlShellCtxtPtr c, const char *arg) {
    xmlXPathObjectPtr (*ev)(const xmlChar *, xmlXPathContextPtr) =
        XS(xmlXPathObjectPtr (*)(const xmlChar *, xmlXPathContextPtr), xmlXPathEval);
    if (!ev || !c->pctxt) return 0;
    c->pctxt->node = c->node;
    return ev((const xmlChar *)arg, c->pctxt);
}
static void sh_free_obj(xmlXPathObjectPtr o) {
    void (*f)(xmlXPathObjectPtr) = XS(void (*)(xmlXPathObjectPtr), xmlXPathFreeObject);
    if (o && f) f(o);
}
typedef int (*sh_cmd)(xmlShellCtxtPtr, char *, xmlNodePtr, xmlNodePtr);
static void sh_em_cada(xmlShellCtxtPtr c, const char *arg, sh_cmd f) {
    if (!arg[0]) { f(c, 0, c->node, 0); return; }
    xmlXPathObjectPtr r = sh_eval(c, arg);
    if (!r) { xml13_erro("%s: no such node\n", arg); return; }
    if (r->type == XPATH_NODESET) {
        if (r->nodesetval) for (int i = 0; i < r->nodesetval->nodeNr; i++) f(c, 0, r->nodesetval->nodeTab[i], 0);
    } else xmlShellPrintXPathError(r->type, arg);
    sh_free_obj(r);
}

static void sh_help(FILE *o) {
    fputs("\tbase         display XML base of the node\n"
          "\tsetbase URI  change the XML base of the node\n"
          "\tbye          leave shell\n"
          "\tcat [node]   display node or current node\n"
          "\tcd [path]    change directory to path or to root\n"
          "\tdir [path]   dumps information about the node (namespace, attributes, content)\n"
          "\tdu [path]    show the structure of the subtree under path or the current node\n"
          "\texit         leave shell\n"
          "\thelp         display this help\n"
          "\tfree         display memory usage\n"
          "\tload [name]  load a new document with name\n"
          "\tls [path]    list contents of path or the current directory\n"
          "\tset xml_fragment replace the current node content with the fragment parsed in context\n"
          "\txpath expr   evaluate the XPath expression in that context and print the result\n"
          "\tsetns nsreg  register a namespace to a prefix in the XPath evaluation context\n"
          "\t             format for nsreg is: prefix=[nsuri] (i.e. prefix= unsets a prefix)\n"
          "\tsetrootns    register all namespace found on the root element\n"
          "\t             the default namespace if any uses 'defaultns' prefix\n"
          "\tpwd          display current working directory\n"
          "\twhereis      display absolute path of [path] or current working directory\n"
          "\tquit         leave shell\n"
          "\tsave [name]  save this document to name or the original name\n"
          "\twrite [name] write the current node to the filename\n"
          "\tvalidate     check the document for errors\n", o);
}

static void sh_setns(xmlShellCtxtPtr c, char *arg) {
    int (*reg)(xmlXPathContextPtr, const xmlChar *, const xmlChar *) =
        XS(int (*)(xmlXPathContextPtr, const xmlChar *, const xmlChar *), xmlXPathRegisterNs);
    char *p = arg;
    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char *pre = p;
        while (*p && *p != '=') p++;
        if (*p != '=') { xml13_erro("setns: prefix=[nsuri] required\n"); return; }
        *p++ = 0;
        char *href = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        if (*p) *p++ = 0;
        if (reg && reg(c->pctxt, (const xmlChar *)pre, *href ? (const xmlChar *)href : 0) != 0) {
            xml13_erro("Error: unable to register NS with prefix=\"%s\" and href=\"%s\"\n", pre, href);
            return;
        }
    }
}
static void sh_setrootns(xmlShellCtxtPtr c) {
    int (*reg)(xmlXPathContextPtr, const xmlChar *, const xmlChar *) =
        XS(int (*)(xmlXPathContextPtr, const xmlChar *, const xmlChar *), xmlXPathRegisterNs);
    xmlNodePtr root = 0;
    for (xmlNodePtr n = c->doc ? c->doc->children : 0; n; n = n->next) if (n->type == XML_ELEMENT_NODE) { root = n; break; }
    if (!root || !reg) return;
    for (xmlNsPtr ns = root->nsDef; ns; ns = ns->next)
        reg(c->pctxt, ns->prefix ? ns->prefix : (const xmlChar *)"defaultns", ns->href);
}

void xmlShell(xmlDocPtr doc, char *filename, xmlShellReadlineFunc input, FILE *output) {
    if (!doc || !filename || !input) return;
    FILE *o = xml13_saida(output);
    xmlShellCtxt c;
    memset(&c, 0, sizeof c);
    c.loaded = 0;
    c.doc = doc;
    c.input = input;
    c.output = o;
    c.filename = (char *)xml13_strdup(filename);
    c.node = (xmlNodePtr)doc;
    xmlXPathContextPtr (*nc)(xmlDocPtr) = XS(xmlXPathContextPtr (*)(xmlDocPtr), xmlXPathNewContext);
    c.pctxt = nc ? nc(doc) : 0;
    if (!c.pctxt) { xml13_free(c.filename); return; }
    char prompt[500], pwd[500];
    for (;;) {
        if (c.node == (xmlNodePtr)c.doc) snprintf(prompt, sizeof prompt, "%s > ", "/");
        else if (c.node && c.node->name && c.node->ns && c.node->ns->prefix)
            snprintf(prompt, sizeof prompt, "%s:%s > ", c.node->ns->prefix, c.node->name);
        else if (c.node && c.node->name) snprintf(prompt, sizeof prompt, "%s > ", c.node->name);
        else snprintf(prompt, sizeof prompt, "? > ");
        prompt[sizeof prompt - 1] = 0;
        char *linha = c.input(prompt);
        if (!linha) break;
        char cmd[100], arg[400];
        const char *p = linha;
        while (*p == ' ' || *p == '\t') p++;
        int i = 0;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && i < 99) cmd[i++] = *p++;
        cmd[i] = 0;
        while (*p == ' ' || *p == '\t') p++;
        i = 0;
        while (*p && *p != '\n' && *p != '\r' && i < 399) arg[i++] = *p++;
        arg[i] = 0;
        while (i > 0 && (arg[i - 1] == ' ' || arg[i - 1] == '\t')) arg[--i] = 0;
        free(linha);
        if (!cmd[0]) continue;
        if (!strcmp(cmd, "exit") || !strcmp(cmd, "quit") || !strcmp(cmd, "bye")) break;
        if (!strcmp(cmd, "help")) sh_help(o);
        else if (!strcmp(cmd, "validate")) xmlShellValidate(&c, arg, 0, 0);
        else if (!strcmp(cmd, "load")) xmlShellLoad(&c, arg, 0, 0);
        else if (!strcmp(cmd, "save")) xmlShellSave(&c, arg, 0, 0);
        else if (!strcmp(cmd, "write")) {
            if (!arg[0]) xml13_erro("Write command requires a filename argument\n");
            else xmlShellWrite(&c, arg, c.node, 0);
        } else if (!strcmp(cmd, "base")) xmlShellBase(&c, 0, c.node, 0);
        else if (!strcmp(cmd, "setbase")) {
            void (*sb)(xmlNodePtr, const xmlChar *) = XS(void (*)(xmlNodePtr, const xmlChar *), xmlNodeSetBase);
            if (sb) sb(c.node, (const xmlChar *)arg);
        } else if (!strcmp(cmd, "setns")) {
            if (!arg[0]) xml13_erro("setns: prefix=[nsuri] required\n");
            else sh_setns(&c, arg);
        } else if (!strcmp(cmd, "setrootns")) sh_setrootns(&c);
        else if (!strcmp(cmd, "xpath")) {
            if (!arg[0]) xml13_erro("xpath: expression required\n");
            else { xmlXPathObjectPtr r = sh_eval(&c, arg); xmlXPathDebugDumpObject(o, r, 0); sh_free_obj(r); }
        } else if (!strcmp(cmd, "pwd")) {
            if (!xmlShellPwd(&c, pwd, c.node, 0)) fprintf(o, "%s\n", pwd);
        } else if (!strcmp(cmd, "du")) sh_em_cada(&c, arg, xmlShellDu);
        else if (!strcmp(cmd, "ls") || !strcmp(cmd, "dir")) sh_em_cada(&c, arg, !strcmp(cmd, "ls") ? xmlShellList : xmlShellDir);
        else if (!strcmp(cmd, "whereis")) {
            if (!arg[0]) { if (!xmlShellPwd(&c, pwd, c.node, 0)) fprintf(o, "%s\n", pwd); }
            else {
                xmlXPathObjectPtr r = sh_eval(&c, arg);
                if (r && r->type == XPATH_NODESET && r->nodesetval)
                    for (int k = 0; k < r->nodesetval->nodeNr; k++)
                        if (!xmlShellPwd(&c, pwd, r->nodesetval->nodeTab[k], 0)) fprintf(o, "%s\n", pwd);
                if (!r) xml13_erro("%s: no such node\n", arg);
                else if (r->type != XPATH_NODESET) xmlShellPrintXPathError(r->type, arg);
                sh_free_obj(r);
            }
        } else if (!strcmp(cmd, "cd")) {
            if (!arg[0]) { c.node = (xmlNodePtr)c.doc; continue; }
            size_t l = strlen(arg);
            if (l >= 2 && arg[l - 1] == '/') arg[l - 1] = 0;
            xmlXPathObjectPtr r = sh_eval(&c, arg);
            if (!r) xml13_erro("%s: no such node\n", arg);
            else if (r->type == XPATH_NODESET) {
                if (!r->nodesetval || r->nodesetval->nodeNr == 0) xml13_erro("%s is an empty Node Set\n", arg);
                else if (r->nodesetval->nodeNr == 1) {
                    c.node = r->nodesetval->nodeTab[0];
                    if (c.node && c.node->type == XML_NAMESPACE_DECL) { xml13_erro("cannot cd to namespace\n"); c.node = 0; }
                } else xml13_erro("%s is a %d Node Set\n", arg, r->nodesetval->nodeNr);
            } else xmlShellPrintXPathError(r->type, arg);
            sh_free_obj(r);
        } else if (!strcmp(cmd, "cat")) {
            if (!arg[0]) xmlShellCat(&c, 0, c.node, 0);
            else {
                xmlXPathObjectPtr r = sh_eval(&c, arg);
                if (r && r->type == XPATH_NODESET && r->nodesetval)
                    for (int k = 0; k < r->nodesetval->nodeNr; k++) {
                        if (r->nodesetval->nodeTab[k]->type == XML_NAMESPACE_DECL) xml13_erro("cannot cat namespace\n");
                        else { fputs(" -------\n", o); xmlShellCat(&c, 0, r->nodesetval->nodeTab[k], 0); }
                    }
                if (!r) xml13_erro("%s: no such node\n", arg);
                else if (r->type != XPATH_NODESET) xmlShellPrintXPathError(r->type, arg);
                sh_free_obj(r);
            }
        } else if (!strcmp(cmd, "set")) {
            xmlNodePtr (*pf)(xmlNodePtr, const char *, int, int, xmlNodePtr *) = 0;
            int (*pic)(xmlNodePtr, const char *, int, int, xmlNodePtr *) =
                XS(int (*)(xmlNodePtr, const char *, int, int, xmlNodePtr *), xmlParseInNodeContext);
            (void)pf;
            xmlNodePtr lista = 0;
            if (pic && c.node && pic(c.node, arg, (int)strlen(arg), 0, &lista) == 0) {
                void (*ul)(xmlNodePtr) = XS(void (*)(xmlNodePtr), xmlUnlinkNode);
                void (*fl)(xmlNodePtr) = XS(void (*)(xmlNodePtr), xmlFreeNodeList);
                xmlNodePtr (*ac)(xmlNodePtr, xmlNodePtr) = XS(xmlNodePtr (*)(xmlNodePtr, xmlNodePtr), xmlAddChildList);
                if (c.node->children && ul && fl) {
                    xmlNodePtr k = c.node->children;
                    while (k) { xmlNodePtr nx = k->next; ul(k); fl(k); k = nx; }
                }
                if (ac) ac(c.node, lista);
            } else xml13_erro("failed to parse content\n");
        } else if (!strcmp(cmd, "free")) {
            int (*mu)(void) = XS(int (*)(void), xmlMemUsed);
            fprintf(o, "%d\n", mu ? mu() : 0);
        } else xml13_erro("Unknown command %s\n", cmd);
    }
    void (*fc)(xmlXPathContextPtr) = XS(void (*)(xmlXPathContextPtr), xmlXPathFreeContext);
    if (fc) fc(c.pctxt);
    if (c.loaded) { void (*fd)(xmlDocPtr) = XS(void (*)(xmlDocPtr), xmlFreeDoc); if (fd) fd(c.doc); }
    xml13_free(c.filename);
}
